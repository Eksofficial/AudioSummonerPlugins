// Thud audit test (2026-12-22): one check or more for every fault found, and the figures the audit relied on. Synthetic sound only.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console2/Thud/Source plugins/console2/Thud/tests/t_audit.cpp
#include "ThudDsp.h"
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <limits>
#include <memory>
#include <random>
#include <string>
#include <vector>
using namespace thd;
typedef std::vector<double> Sig; typedef std::vector<std::pair<int, float>> KV; typedef std::function<double (double)> Fn;
static int fails = 0, total = 0;
static void check (bool ok, const std::string& w) { ++total; std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w.c_str()); if (! ok) ++fails; }
template <class... A> static std::string fmt (const char* f, A... a) { char s[400]; std::snprintf (s, sizeof s, f, a...); return s; }
static const double P2 = 6.283185307179586;
struct Rig
{
    std::unique_ptr<Dsp> d = std::make_unique<Dsp>(); float v[kNumParams]; double sr; long t = 0;
    explicit Rig (double rate = 48000.0, KV k = {}, int preset = 0) : sr (rate)
    {
        d->prepare (sr); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def;
        for (auto& p : presets()[(size_t) preset].values) v[p.first] = p.second;
        set (k);
    }
    void set (KV k) { for (auto& p : k) v[p.first] = p.second; d->setParams (v); }
    Sig run (double sec, Fn f, int n = 2, int c = 0, int block = 64)
    {
        const long N = std::lround (sec * sr); Sig o ((size_t) N); double in[8], out[8];
        for (long i = 0; i < N; ++i, ++t) { if (i % block == 0) d->setParams (v); const double x = f ? f ((double) t / sr) : 0.0; for (int k = 0; k < 8; ++k) in[k] = k < n ? x : 0.0; d->processMulti (in, n, out); o[(size_t) i] = out[c]; }
        return o;
    }
    Dsp::View view() const { Dsp::View w; d->fillView (w); return w; }
};
static double rms (const Sig& x) { double e = 0; for (double y : x) e += y * y; return std::sqrt (e / (double) x.size()); }
static double peak (const Sig& x) { double e = 0; for (double y : x) e = std::max (e, std::abs (y)); return e; }
static double dB (double x) { return 20.0 * std::log10 (x + 1.0e-12); }
static double band (const Sig& x, double sr, double lo, double hi)
{
    sk::Biquad h[2], l[2]; h[0].highpass (sr, lo, 0.5412); h[1].highpass (sr, lo, 1.3066); l[0].lowpass (sr, hi, 0.5412); l[1].lowpass (sr, hi, 1.3066);
    Sig y; for (double q : x) y.push_back (l[1].process (l[0].process (h[1].process (h[0].process (q))))); return rms (y);
}
static double hit (double t, double at, double amp = 0.5) { const double u = t - at; return u >= 0.0 && u < 0.05 ? amp * std::exp (-u / 0.006) * (std::sin (P2 * 1200.0 * u) * 0.7 + 0.3 * std::sin (P2 * 3100.0 * u)) : 0.0; }
static double third (const Sig& x) { double w = 0; for (size_t i = 3; i < x.size(); ++i) w = std::max (w, std::abs (x[i] - 3.0 * x[i - 1] + 3.0 * x[i - 2] - x[i - 3])); return w; }

int main()
{
    const Fn low = [] (double t) { return 0.4 * std::sin (P2 * 70.0 * t); }, mid = [] (double t) { return 0.4 * std::sin (P2 * 300.0 * t); };
    {   // 1. Click plays whichever way the hit starts
        double p[2];
        for (int k = 0; k < 2; ++k)
        {
            const Fn f = [k] (double t) { const double u = t - 0.1; return u < 0.0 ? 0.0 : (k ? -0.5 : 0.5) * std::exp (-u / 0.02) * std::sin (P2 * 90.0 * u); };
            Rig a (48000.0, { { pClick, 0 } }), b (48000.0, { { pClick, 60 } }); auto x = a.run (0.3, f), y = b.run (0.3, f); for (size_t i = 0; i < x.size(); ++i) y[i] -= x[i]; p[k] = peak (y);
        }
        check (p[0] > 0.05 && p[1] > 0.05, fmt ("Click sounds on a hit that starts upward (%.3f) and one that starts downward (%.3f)", p[0], p[1]));
    }
    for (float pre : { 0.0f, 100.0f, 150.0f, 250.0f })   // 2. a Pre-roll loses no hits
    {
        Rig r (48000.0, { { pMode, 2 }, { pPreroll, pre }, { pRetrig, 80 } }); r.run (2.0, [] (double t) { double s = 0; for (int i = 0; i < 10; ++i) s += hit (t, 0.2 + 0.12 * i); return s; });
        check (r.view().hits == 10, fmt ("10 hits 120 ms apart, Pre-roll %.0f ms: %u thumps", (double) pre, r.view().hits));
    }
    {   // 3. and a thump takes its level from its own hit, not from a louder one that comes while it waits
        double p[2]; for (int k = 0; k < 2; ++k) { Rig r (48000.0, { { pMode, 2 }, { pPreroll, 100 }, { pRetrig, 200 }, { pListen, 1 }, { pSwFloor, -20 }, { pSwTop, 0 } }); p[k] = peak (r.run (0.9, [k] (double t) { return hit (t, 0.3, 0.05) + (k ? hit (t, 0.395) : 0.0); })); }
        check (std::abs (dB (p[1] / p[0])) < 1.0, fmt ("Pre-roll 100 ms: a loud hit 95 ms after a quiet one changes the quiet one's thump by %.1f dB", dB (p[1] / p[0])));
    }
    {   // 4. the switches and dials that clicked
        struct C { const char* n; KV a, b; Fn f; int ch, slots; bool fire; };
        const C cs[] = {
            { "Wet Only on", {}, { { pWetOnly, 1 } }, mid, 0, 2, false }, { "Wet Only off", { { pWetOnly, 1 } }, { { pWetOnly, 0 } }, mid, 0, 2, false },
            { "Listen to Detector", {}, { { pListen, 2 } }, mid, 0, 2, false }, { "Look-ahead 3 to 5 ms", {}, { { pLook, 5 } }, mid, 0, 2, false },
            { "Whoosh to Impact, Pre-roll 81", { { pMode, 1 }, { pPreroll, 81 } }, { { pMode, 0 } }, mid, 0, 2, false }, { "Whoosh to Impact, thump alone", { { pMode, 1 }, { pListen, 1 } }, { { pMode, 0 } }, mid, 0, 2, false },
            { "Super Saw to Sine", { { pMode, 1 }, { pListen, 1 }, { pShape, 4 }, { pSawSpread, 100 } }, { { pShape, 0 } }, mid, 0, 2, false },
            { "Route Front to Centre", { { pListen, 1 }, { pLength, 1000 } }, { { pRoute, 1 } }, nullptr, 0, 6, true }, { "Whoosh Level -24 to 0", { { pMode, 1 }, { pListen, 1 }, { pLevel, -24 } }, { { pLevel, 0 } }, mid, 0, 2, false },
            { "Make Room 0 to 18", { { pMode, 1 }, { pRoom, 0 } }, { { pRoom, 18 } }, low, 0, 2, false }, { "Whoosh Pitch 55 to 120", { { pMode, 1 }, { pListen, 1 } }, { { pPitch, 120 } }, mid, 0, 2, false },
            { "Sub 1 off", { { pS1On, 1 }, { pListen, 1 } }, { { pS1On, 0 } }, low, 0, 2, false }, { "Sub 2 off", { { pS2On, 1 }, { pListen, 1 } }, { { pS2On, 0 } }, low, 0, 2, false },
            { "Sub 1 Gain -6 to 12", { { pS1On, 1 }, { pListen, 1 } }, { { pS1Gain, 12 } }, low, 0, 2, false }, { "Sub 2 Invert", { { pS2On, 1 }, { pListen, 1 } }, { { pS2Inv, 1 } }, low, 0, 2, false },
            { "Tone 100 to 0", { { pListen, 1 }, { pToneAmt, 100 } }, { { pToneAmt, 0 } }, low, 0, 2, false }, { "Stabilise 100 to 0", { { pListen, 1 }, { pStabAmt, 100 } }, { { pStabAmt, 0 } }, low, 0, 2, false },
            { "Swap 0 to 100", {}, { { pSwapAmt, 100 } }, low, 0, 2, false }, { "Swap 100 to 0", { { pSwapAmt, 100 } }, { { pSwapAmt, 0 } }, low, 0, 2, false },
            { "Solo Sub 1", { { pS1On, 1 } }, { { pBassSolo, 1 } }, low, 0, 2, false }, { "Solo off", { { pS1On, 1 }, { pBassSolo, 1 } }, { { pBassSolo, 0 } }, low, 0, 2, false } };
        for (const auto& c : cs)
        {
            double w[2];
            for (int k = 0; k < 2; ++k) { Rig r (48000.0, c.a); r.run (0.957, c.f, c.slots, c.ch); if (c.fire) { r.d->command (Dsp::cmdFireStrong); r.run (0.05, c.f, c.slots, c.ch); } Sig y = r.run (0.01, c.f, c.slots, c.ch); if (k) r.set (c.b); for (double q : r.run (0.4, c.f, c.slots, c.ch)) y.push_back (q); w[k] = third (y); }
            check (w[1] < 0.0062, fmt ("no click: %s (roughness %.5f at the switch, %.5f with none)", c.n, w[1], w[0]));
        }
    }
    {   // 5. leaving a whoosh mode and coming back does not bring the old swell back
        Rig r (48000.0, { { pMode, 1 }, { pListen, 1 } }); r.run (1.0, mid); r.set ({ { pMode, 0 } }); r.run (1.0, nullptr); r.set ({ { pMode, 1 } }); const double p = peak (r.run (0.3, nullptr));
        check (p < 1.0e-4, fmt ("Whoosh, Impact, 1 s of silence, Whoosh: no left-over tone (peak %.5f)", p));
    }
    {   // 6. Low-End Lock works in Whoosh, and follows Pitch and Weight while the tone sounds
        double e[3]; int i = 0; for (float l : { 2.0f, 4.0f, 8.0f }) { Rig r (48000.0, { { pMode, 1 }, { pShape, 4 }, { pLock, l }, { pListen, 1 }, { pDrop, 0 } }); auto o = r.run (1.5, mid); e[i++] = dB (band (o, 48000.0, 250.0, 5000.0) / rms (o)); }
        check (e[0] < e[1] - 6.0 && e[2] > e[1] + 3.0, fmt ("Whoosh: the saw above 250 Hz at Lock 2, 4 and 8: %.1f, %.1f, %.1f dB", e[0], e[1], e[2]));
        double l[2]; for (int k = 0; k < 2; ++k) { Rig r (48000.0, { { pMode, 1 }, { pShape, 1 }, { pListen, 1 }, { pDrop, 0 }, { pPitch, 110 }, { pWeight, k ? 100.0f : 0.0f } }); r.run (1.0, mid); r.set ({ { pWeight, 0 } }); r.run (0.5, mid); l[k] = rms (r.run (1.0, mid)); }
        check (std::abs (dB (l[1] / l[0])) < 0.3, fmt ("Weight 100 to 0 while a whoosh sounds: %.2f dB from one that started at 0", dB (l[1] / l[0])));
    }
    {   // 7. one bad sample: NaN, infinity or a huge number
        for (double bad : { 1.0e30, -3.0e38, (double) std::numeric_limits<float>::quiet_NaN(), (double) std::numeric_limits<float>::infinity() })
        {
            const Fn f = [] (double t) { double s = 0; for (int i = 0; i < 10; ++i) s += hit (t, 0.25 + 0.5 * i); return s; };
            Rig r; r.run (0.1, f); double in[2] = { bad, bad }, o[8]; r.d->processMulti (in, 2, o); const unsigned h0 = r.view().hits; r.run (5.0, f);
            Rig b[2]; double l[2]; for (int k = 0; k < 2; ++k) { b[k].set ({ { pS1On, 1 }, { pS2On, 1 }, { pStabAmt, 100 }, { pToneAmt, 100 }, { pMode, 1 }, { pListen, 1 } }); b[k].run (0.1, low); double z = k ? bad : 0.0, i2[2] = { z, z }; b[k].d->processMulti (i2, 2, o); b[k].run (3.0, low); l[k] = rms (b[k].run (2.0, low)); }
            check (r.view().hits - h0 >= 9 && std::abs (dB (l[1] / l[0])) < 0.5, fmt ("after one sample of %g: %u of 10 hits found, Whoosh and Bass %.2f dB from normal", bad, r.view().hits - h0, dB (l[1] / l[0])));
        }
    }
    {   // 8. the same at every sample rate
        double click[5], air[5], duck[5], lvl[5], sign[5], test[5]; const double rates[5] = { 48000.0, 44100.0, 88200.0, 96000.0, 192000.0 };
        for (int k = 0; k < 5; ++k)
        {
            const double sr = rates[k];
            Rig c (sr, { { pListen, 1 }, { pClick, 100 }, { pLevel, -24 } }); c.d->command (Dsp::cmdFire); click[k] = dB (band (c.run (0.02, nullptr), sr, 1500.0, 16000.0));
            Rig a (sr, { { pListen, 1 }, { pAir, 100 }, { pLevel, -24 }, { pLength, 800 } }); a.d->command (Dsp::cmdFire); air[k] = dB (band (a.run (0.4, nullptr), sr, 500.0, 4000.0));
            Rig d (sr, { { pLength, 100 } }); d.d->command (Dsp::cmdFire); d.run (0.16, nullptr); duck[k] = d.view().duck;
            Rig w (sr, { { pMix, 0 } }); w.d->command (Dsp::cmdWhoosh); test[k] = dB (band (w.run (2.0, nullptr), sr, 300.0, 8000.0));
            Rig h (sr, { { pListen, 1 }, { pDrop, 0 } }); auto o = h.run (0.4, [] (double t) { const double u = t - 0.1; return u < 0.0 || u > 0.05 ? 0.0 : -0.4 * std::sin (P2 * 80.0 * u) * std::exp (-u / 0.02) + 0.4 * std::sin (P2 * 700.0 * u) * std::exp (-u / 0.003); });
            lvl[k] = dB (rms (o)); sign[k] = o[(size_t) (0.11 * sr)];
        }
        double w[5] = {}; bool same = true;
        for (int k = 1; k < 5; ++k) { w[0] = std::max (w[0], std::abs (click[k] - click[0])); w[1] = std::max (w[1], std::abs (air[k] - air[0])); w[2] = std::max (w[2], std::abs (duck[k] - duck[0])); w[3] = std::max (w[3], std::abs (test[k] - test[0])); w[4] = std::max (w[4], std::abs (lvl[k] - lvl[0])); same = same && sign[k] * sign[0] > 0.0; }
        check (w[0] < 3.0, fmt ("44.1 to 192 kHz: Click within %.1f dB of 48 kHz", w[0])); check (w[1] < 0.6, fmt ("Air within %.1f dB", w[1])); check (w[2] < 0.01, fmt ("Make Room 160 ms after a hit within %.3f (it is %.3f)", w[2], duck[0]));
        check (w[3] < 1.5, fmt ("the Whoosh Test's noise within %.1f dB", w[3])); check (w[4] < 0.2 && same, fmt ("the thump within %.2f dB, turned the same way by Phase Align", w[4]));
    }
    {   // 9. Sub 2 does not start a new phrase on the last one's note
        Rig r (48000.0, { { pS2On, 1 }, { pListen, 1 }, { pS2Smooth, 0 } }); const Fn f = [] (double t) { return t < 1.0 ? 0.4 * std::sin (P2 * 110.0 * t) : t > 1.6 ? 0.4 * std::sin (P2 * 65.0 * (t - 1.6)) : 0.0; };
        r.run (1.6, f); double hi = 0; for (int i = 0; i < 15; ++i) { r.run (0.01, f); hi = std::max (hi, (double) r.view().bassF); } check (hi < 75.0 && hi > 60.0, fmt ("after a rest, a 65 Hz note is tracked at %.0f Hz at most (the note before was 110)", hi));
    }
    {   // 10. the whoosh presets follow the sound: Whoosh Top does something
        int dead = 0; std::string names;
        for (size_t k = 0; k < presets().size(); ++k)
        {
            Rig a (48000.0, { { pListen, 1 } }, (int) k), b (48000.0, { { pListen, 1 }, { pSwTop, -40 } }, (int) k); if (a.v[pMode] < 0.5f || a.v[pSwell] >= 40.0f) continue;   // (Game Swell Rider and Distant Swell Rumble set the level by hand)
            const Fn f = [] (double t) { return 0.04 * std::sin (P2 * 700.0 * t); }; a.run (2.0, f); b.run (2.0, f); if (b.view().swellLvl - a.view().swellLvl < 0.05f) { ++dead; names += std::string (" ") + presets()[k].name + ","; }
        }
        check (dead == 0, fmt ("whoosh presets whose Whoosh Top does nothing: %d", dead) + names);
    }
    {   // 11. every control has its help
        int none = 0; for (int i = 0; i < kNumParams; ++i) if (help (i)[0] == 0) ++none; check (none == 0, fmt ("controls without help text: %d", none));
    }
    {   // 12. latency: measured against reported, in every mode and after changes, at three rates
        int bad = 0; for (double sr : { 44100.0, 48000.0, 96000.0 }) for (int m = 0; m < 3; ++m) for (float look : { 1.0f, 3.3f, 5.0f }) for (float pre : { 0.0f, 80.0f, 250.0f }) for (int late = 0; late < 2; ++late)
        {
            Rig r (sr, late ? KV{} : KV { { pMode, (float) m }, { pLook, look }, { pPreroll, pre }, { pMix, 0 } }); r.run (0.02, nullptr); if (late) { r.set ({ { pMode, (float) m }, { pLook, look }, { pPreroll, pre }, { pMix, 0 } }); r.run (0.1, nullptr); }
            const long at = r.t; auto o = r.run (0.3, [&] (double t) { return std::lround (t * sr) == at ? 0.3 : 0.0; }); size_t pk = 0; for (size_t i = 0; i < o.size(); ++i) if (std::abs (o[i]) > std::abs (o[pk])) pk = i;
            if ((int) pk != r.d->getLatencySamples() || r.d->getLatencySamples() > r.d->maxLatencySamples()) ++bad;
        }
        check (bad == 0, fmt ("reported latency is the measured one (%d of 162 wrong)", bad));
    }
    {   // 13. extremes on every layout: finite, under the Ceiling, silent where nothing belongs, left = right; the same again after a reset; block size does not matter
        std::mt19937 g (5); int nonf = 0, over = 0, stray = 0, lean = 0, rep = 0; std::uniform_real_distribution<double> u (0.0, 1.0);
        for (int trial = 0; trial < 60; ++trial)
        {
            const double sr = (const double[]) { 44100.0, 48000.0, 96000.0, 192000.0 }[trial % 4]; const int n = (const int[]) { 2, 6, 8 }[trial % 3];
            KV k; for (int i = 0; i < kNumParams; ++i) { const auto& p = kParams[i]; const double hi = p.numChoices > 0 ? p.numChoices - 1 : p.hi, lo = p.numChoices > 0 ? 0 : p.lo; const double q = u (g); k.push_back ({ i, (float) (q < 0.35 ? lo : q > 0.65 ? hi : std::round (lo + (hi - lo) * u (g))) }); }
            for (auto& p : k) if (p.first == pShape && p.second > 3.5f && trial % 2) p.second = 0.0f;
            Rig a (sr, k), b (sr, k); const double cl = std::pow (10.0, a.v[pCeiling] / 20.0) * 1.0001; double in[8], o[8], o2[8]; std::vector<float> nz ((size_t) (0.25 * sr)); for (auto& x : nz) x = (float) (1.8 * (u (g) - 0.5));
            Sig first; for (int pass = 0; pass < 2; ++pass)
            {
                for (size_t i = 0; i < nz.size(); ++i)
                {
                    if (i % 480 == 0) { a.d->setParams (a.v); } b.d->setParams (b.v);                            // blocks of 480 and of 1
                    const double x = (i / 2000) % 3 == 0 ? nz[i] : 0.0; for (int c = 0; c < 8; ++c) in[c] = c < n ? x : 0.0;
                    a.d->processMulti (in, n, o); b.d->processMulti (in, n, o2);
                    for (int c = 0; c < 8; ++c) { if (! std::isfinite (o[c])) ++nonf; if (std::abs (o[c]) > cl) ++over; if (c >= n && o[c] != 0.0) ++stray; if (o[c] != o2[c]) ++rep; }
                    if (a.v[pShape] < 3.5f && a.v[pSize] <= 0.0f && o[0] != o[1]) ++lean;   // Size's layers are wide on purpose
                    if (pass == 0) first.push_back (o[0]); else if (first[i] != o[0]) ++rep;
                }
                if (pass == 0) { a.d->prepare (sr); b.d->prepare (sr); a.d->setParams (a.v); b.d->setParams (b.v); }
            }
        }
        check (nonf == 0 && over == 0, fmt ("60 extreme settings: %d bad samples, %d over the Ceiling", nonf, over)); check (stray == 0 && lean == 0, fmt ("%d samples on channels the track does not have, %d where left is not right", stray, lean)); check (rep == 0, fmt ("the same after a restart and at blocks of 1 and 480 (%d samples differ)", rep));
    }
    {   // 1.15.0: Click and Air are as loud as the hit and the Level ask; Tube has the octave, Tape has not, and they are about as loud
        for (int which : { (int) pClick, (int) pAir })
        {
            auto added = [&] (double a, float level, float vel)
            {
                const KV k { { pLevel, level }, { pVelocity, vel }, { pSens, 80 }, { pGate, -60 }, { pHuman, 0 } }; const Fn f = [a] (double t) { const double u = t - 0.1; return u < 0.0 ? 0.0 : a * std::exp (-u / 0.05) * std::sin (P2 * 80.0 * u); };
                Rig p (48000.0, k), q (48000.0, k); q.set ({ { which, 60 } }); auto x = p.run (0.35, f), y = q.run (0.35, f); for (size_t i = 0; i < x.size(); ++i) y[i] -= x[i]; return dB (rms (y));
            };
            const double base = added (0.5, 0, 1), quiet = added (0.05, 0, 1), down = added (0.5, -12, 1), fixed = added (0.05, 0, 3); const char* nm = which == pClick ? "Click" : "Air";
            check (std::abs (quiet - base + 20.0) < 1.5 && std::abs (down - base + 12.0) < 0.5 && std::abs (fixed - base) < 1.5, fmt ("%s: a hit 20 dB down %.1f dB, Level -12 %.1f dB, Fixed %.1f dB", nm, quiet - base, down - base, fixed - base));
        }
        double h2[2], all[2];
        for (int k = 0; k < 2; ++k)
        {
            Rig r (48000.0, { { pToneAmt, 60 }, { pToneType, (float) k }, { pBassSolo, 3 }, { pSens, 0 } }); auto y = r.run (2.0, [] (double t) { return 0.4 * std::sin (P2 * 50.0 * t); }); y.erase (y.begin(), y.begin() + 48000);
            double c = 0, q = 0; for (size_t i = 0; i < y.size(); ++i) { c += y[i] * std::cos (P2 * 100.0 * i / 48000.0); q += y[i] * std::sin (P2 * 100.0 * i / 48000.0); } h2[k] = dB (std::hypot (c, q) / 24000.0); all[k] = dB (rms (y));
        }
        check (h2[0] > -32.0 && h2[1] < -80.0 && std::abs (all[0] - all[1]) < 3.0, fmt ("the octave: Tube %.1f dB, Tape %.1f dB; all of it %.1f and %.1f dB", h2[0], h2[1], all[0], all[1]));
    }
    std::printf ("%d checks, %d failed\n", total, fails);
    return fails != 0;
}
