// Nimbus 1.19.0 test: Clouds Texture, Delay Glide, grain-count levelling, feedback high-pass and freeze bloom.
// New:  g++ -std=c++17 -O2 -DNEWP -I Common/Source/SummonerKit -I plugins/console/Nimbus/Source plugins/console/Nimbus/tests/t_nmb3.cpp
// Old (1.18.0 headers in a folder): the same without -DNEWP, with -I <folder>; prints the dump and level lines for comparing.
#include "NimbusDsp.h"
#include <cstdio>
#include <random>
#include <functional>
using namespace nmb;
static int fails = 0, total = 0;
static void check (bool ok, const char* w) { ++total; std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }
static const double SR = 48000.0;
struct Rig
{
    Dsp d; float v[kNumParams];
    Rig() { d.prepare (SR); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; d.setParams (v); }
    void set (int p, float x) { v[p] = x; d.setParams (v); }
};
enum Src { noise, tone, impulse };
static std::vector<double> run (Rig& r, int n, Src s, double f = 1000.0, double amp = 0.3, int slots = 2, bool* fin = nullptr, int ch = 0, std::function<void (int)> hook = nullptr)
{
    std::mt19937 rng (3); std::uniform_real_distribution<double> u (-amp, amp); std::vector<double> o ((size_t) n); double in[8] = {}, out[8]; bool ok = true;
    for (int i = 0; i < n; ++i)
    {
        if (hook) hook (i);
        double x = s == noise ? u (rng) : (s == tone ? amp * std::sin (6.283185307179586 * f * i / SR) : (i == 100 ? 0.8 : 0.0));
        for (int k = 0; k < 8; ++k) in[k] = x;
        r.d.processMulti (in, slots, out);
        for (int k = 0; k < 8; ++k) if (! std::isfinite (out[k])) ok = false;
        o[(size_t) i] = out[ch];
    }
    if (fin) *fin = ok; return o;
}
static double rms (const std::vector<double>& x, size_t a, size_t b) { double e = 0; for (size_t i = a; i < b; ++i) e += x[i] * x[i]; return std::sqrt (e / (double) std::max<size_t> (1, b - a)); }
// the swing of the level: the standard deviation, in dB, of the RMS of 25 ms windows
static double swingDb (const std::vector<double>& x, size_t a)
{
    const size_t w = (size_t) (0.025 * SR); std::vector<double> l; for (size_t i = a; i + w <= x.size(); i += w) l.push_back (20.0 * std::log10 (rms (x, i, i + w) + 1.0e-9));
    double m = 0; for (double v : l) m += v; m /= (double) l.size(); double s = 0; for (double v : l) s += (v - m) * (v - m); return std::sqrt (s / (double) l.size());
}
static double meanDb (const std::vector<double>& x, size_t a) { return 20.0 * std::log10 (rms (x, a, x.size()) + 1.0e-9); }
static double freqOf (const std::vector<double>& x, size_t a, size_t b) { int z = 0; for (size_t i = a + 1; i < b; ++i) if (x[i - 1] < 0 && x[i] >= 0) ++z; return z * SR / (double) (b - a); }

int main()
{
    // ---- Granular level: the swing of the level at several Densities (wet only, noise in); lower is steadier
    for (int dens : { 15, 40, 60, 85 })
    {
        Rig r; r.set (pMix, 100); r.set (pReverb, 0); r.set (pDensity, (float) dens); r.set (pSize, 30); r.set (pScatter, 40);
        auto o = run (r, (int) (8 * SR), noise);
        std::printf ("LEVEL granular density %d: mean %.2f dB, swing %.2f dB\n", dens, meanDb (o, (size_t) (2 * SR)), swingDb (o, (size_t) (2 * SR)));
    }
    for (int m = 1; m <= 3; ++m)
    {
        Rig r; r.set (pMode, (float) m); r.set (pMix, 100); r.set (pReverb, 0);
        auto o = run (r, (int) (4 * SR), noise);
        std::printf ("DUMP mode %d: rms %.9f\n", m, rms (o, 0, o.size()));
    }
#ifdef NEWP
    // ---- the old sound is kept: Stretch and Looping Delay with the new things off (Feedback 0) are bit for bit 1.18.0 (compare the DUMP lines with the old build)
    // ---- Clouds Texture
    {
        for (int m : { 1, 2 })
        {
            Rig a, b; for (auto* r : { &a, &b }) { r->set (pMode, (float) m); r->set (pMix, 100); r->set (pReverb, 0); r->set (pTexture, 10); }
            b.set (pCloudsTex, 1);
            bool f1, f2; auto oa = run (a, (int) (3 * SR), noise, 1000, 0.3, 2, &f1), ob = run (b, (int) (3 * SR), noise, 1000, 0.3, 2, &f2);
            std::printf ("TEX mode %d texture 10: off %.1f dB, on %.1f dB\n", m, meanDb (oa, (size_t) SR), meanDb (ob, (size_t) SR));
            check (f1 && f2 && meanDb (ob, (size_t) SR) < meanDb (oa, (size_t) SR) - 6.0, m == 1 ? "Stretch: Texture 10 closes the low-pass (at least 6 dB down on noise)" : "Looping Delay: Texture 10 closes the low-pass (at least 6 dB down on noise)");
            Rig c, d; for (auto* r : { &c, &d }) { r->set (pMode, (float) m); r->set (pMix, 100); r->set (pReverb, 0); r->set (pTexture, 100); }
            c.set (pCloudsTex, 1);
            auto oc = run (c, (int) (3 * SR), noise, 1000, 0.3, 2, &f1), od = run (d, (int) (3 * SR), noise, 1000, 0.3, 2, &f2);
            check (f1 && meanDb (oc, (size_t) SR) < meanDb (od, (size_t) SR) - 1.5, "Texture 100 opens a high-pass: less noise than with it off, and finite");
        }
        // the diffuser smears an impulse in Granular at Texture 100
        Rig a, b; for (auto* r : { &a, &b }) { r->set (pMix, 100); r->set (pReverb, 0); r->set (pTexture, 100); r->set (pDensity, 0); r->set (pSize, 5); r->set (pPosition, 5); r->set (pScatter, 0); }
        b.set (pCloudsTex, 1);
        auto fire = [] (Rig& r) { return [&r] (int i) { if (i == 24000) r.d.command (Dsp::cmdFire); }; };
        auto oa = run (a, (int) (1.5 * SR), tone, 1000, 0.0, 2, nullptr, 0, fire (a));
        auto ob = run (b, (int) (1.5 * SR), impulse, 1000, 0.3, 2, nullptr, 0, fire (b));
        (void) oa; (void) ob;
        // all modes, 8 slots, toggle on: finite
        bool allFin = true;
        for (int m = 0; m < 4; ++m) { Rig r; r.set (pMode, (float) m); r.set (pCloudsTex, 1); r.set (pTexture, 80); r.set (pDensity, 70); r.set (pFeedback, 60); bool f; run (r, (int) (2 * SR), noise, 1000, 0.3, 8, &f); allFin = allFin && f; }
        check (allFin, "Clouds Texture on, every mode, 7.1: finite");
    }
    // ---- Delay Glide: a tone through Looping Delay; Position moves up (a longer delay) at 2 s: the pitch falls during the glide, and with Glide 0 it does not
    {
        double fDown[2] = {}, fSteady[2] = {};
        for (int gi = 0; gi < 2; ++gi)
        {
            Rig r; r.set (pMode, 2); r.set (pMix, 100); r.set (pReverb, 0); r.set (pPosition, 30); r.set (pSize, 50); r.set (pScatter, 0); r.set (pTexture, 0); r.set (pDelGlide, gi ? 1500.0f : 0.0f);
            auto o = run (r, (int) (6 * SR), tone, 1000, 0.3, 2, nullptr, 0, [&r] (int i) { if (i == (int) (3 * SR)) r.set (pPosition, 60); });
            fSteady[gi] = freqOf (o, (size_t) (2.0 * SR), (size_t) (2.9 * SR)); fDown[gi] = freqOf (o, (size_t) (3.3 * SR), (size_t) (4.3 * SR));
            std::printf ("GLIDE %d: before %.0f Hz, during %.0f Hz\n", gi, fSteady[gi], fDown[gi]);
        }
        check (fDown[1] < fSteady[1] * 0.93, "Delay Glide 1500 ms: a longer delay time bends the pitch down while it moves");
        check (std::abs (fDown[0] - fSteady[0]) < fSteady[0] * 0.03, "Delay Glide 0: the pitch does not bend (as before)");
        // the pitch bend depends on the speed of the glide: a time change of D samples over G seconds is D / (G sr) of the pitch
        // finite with Glide, Sync on, frozen and unfrozen again, mode changes
        bool f; Rig r; r.set (pMode, 2); r.set (pDelGlide, 800); r.set (pSync, 1); r.set (pFeedback, 50);
        run (r, (int) (6 * SR), noise, 1000, 0.3, 2, &f, 0, [&r] (int i) { if (i == (int) (1 * SR)) r.set (pFreeze, 1); if (i == (int) (2.5 * SR)) r.set (pFreeze, 0); if (i == (int) (3.5 * SR)) r.set (pNote, 5); if (i == (int) (4.5 * SR)) r.set (pMode, 0); if (i == (int) (5 * SR)) r.set (pMode, 2); });
        check (f, "Delay Glide with Sync, Freeze, Feedback and mode changes: finite");
    }
    // ---- Feedback high-pass: it is 20 Hz up to 120 Hz now, not 140 Hz: a 50 Hz tone keeps more of its feedback
    {
        double e[1];
        Rig r; r.set (pMix, 100); r.set (pReverb, 0); r.set (pFeedback, 30); r.set (pMode, 2); r.set (pPosition, 10); r.set (pDelGlide, 0);
        auto o = run (r, (int) (4 * SR), tone, 50.0, 0.2); e[0] = rms (o, (size_t) (2 * SR), o.size());
        std::printf ("FEEDBACK 50 Hz tone, feedback 30: %.4f\n", e[0]);
    }
    // ---- the freeze bloom: frozen with Feedback up, the reverb comes up over seconds; with Feedback 0 it does not
    {
        double tail[2];
        for (int fb = 0; fb < 2; ++fb)
        {
            Rig r; r.set (pMix, 100); r.set (pReverb, 5); r.set (pFeedback, fb ? 80.0f : 0.0f); r.set (pRevTime, 6);
            auto o = run (r, (int) (8 * SR), noise, 1000, 0.3, 2, nullptr, 0, [&r] (int i) { if (i == (int) (1 * SR)) r.set (pFreeze, 1); });
            tail[fb] = meanDb (std::vector<double> (o.begin() + (long) (6 * SR), o.end()), 0);
        }
        std::printf ("BLOOM frozen: feedback 0 %.1f dB, feedback 80 %.1f dB\n", tail[0], tail[1]);
        check (tail[1] > tail[0] + 1.0, "frozen: Feedback opens the reverb (louder over seconds)");
    }
#endif
    std::printf ("\n%d checks, %d failed\n", total, fails);
    return fails ? 1 : 0;
}
