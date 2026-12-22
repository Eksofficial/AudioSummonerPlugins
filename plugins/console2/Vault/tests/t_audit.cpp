// Vault audit test (synthetic sound). g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console2/Vault/Source plugins/console2/Vault/tests/t_audit.cpp
#include "VaultDsp.h"
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <memory>
#include <new>
#include <random>
#include <string>
using namespace vlt;
static int fails = 0, count = 0;
static long allocs = 0;
__attribute__ ((noinline)) void* operator new (std::size_t n) { ++allocs; if (void* p = std::malloc (n ? n : 1)) return p; throw std::bad_alloc(); }
__attribute__ ((noinline)) void operator delete (void* p) noexcept { std::free (p); }
__attribute__ ((noinline)) void operator delete (void* p, std::size_t) noexcept { std::free (p); }
template <class... A> static void check (bool ok, const char* f, A... a) { char s[240]; if constexpr (sizeof... (a) == 0) std::snprintf (s, sizeof s, "%s", f); else std::snprintf (s, sizeof s, f, a...); std::printf ("%s %s\n", ok ? "ok  " : "FAIL", s); ++count; if (! ok) ++fails; }
static const double PI2 = 6.283185307179586;
static double dB (double p) { return 10.0 * std::log10 (p + 1.0e-30); }

using Set = std::vector<std::pair<int, double>>;
struct Rig
{
    std::unique_ptr<Dsp> d = std::make_unique<Dsp>(); float v[kNumParams]; double in[8] {}, o[8] {};
    explicit Rig (double sr = 48000.0, const Set& s = {}) { d->prepare (sr); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; v[pMix] = 100; for (auto& k : s) v[k.first] = (float) k.second; d->setParams (v); }
    void set (int p, double x) { v[p] = (float) x; d->setParams (v); }
    void run (double x, int n = 2) { for (int c = 0; c < 8; ++c) in[c] = c < n ? x : 0.0; d->processMulti (in, n, o); }
};
static std::vector<double> band (const std::vector<double>& x, double sr, double f0, double f1)
{
    sk::Biquad h, l; h.highpass (sr, f0, 0.7071); l.lowpass (sr, f1, 0.7071); auto h2 = h, l2 = l; std::vector<double> y (x.size());
    for (size_t i = 0; i < x.size(); ++i) y[i] = l2.process (h2.process (l.process (h.process (x[i])))); return y;
}
static double t60 (const std::vector<double>& h, double sr)      // -5 to -35 dB, twice
{
    double tot = 0, s = 0; for (double x : h) tot += x * x; int a = -1;
    for (size_t i = 0; i < h.size(); ++i) { s += h[i] * h[i]; const double q = dB ((tot - s) / tot); if (a < 0 && q < -5) a = (int) i; if (q < -35) return 2.0 * ((int) i - a) / sr; }
    return 0.0;
}
static double toneAt (const std::vector<double>& y, double f, double sr)
{
    double a = 0, b = 0; const double n = (double) y.size();
    for (size_t i = 0; i < y.size(); ++i) { const double h = 0.5 - 0.5 * std::cos (PI2 * (double) i / n), w = PI2 * f * (double) i / sr; a += h * y[i] * std::cos (w); b += h * y[i] * std::sin (w); }
    return a * a + b * b;
}

int main()
{
    std::mt19937 rng (7); std::normal_distribution<double> nd (0.0, 0.25);
    // 1. the decay is what the dial says, at 8 kHz too, in every algorithm, at every rate
    {
        double lo = 9, hi = 0;
        for (double sr : { 44100.0, 48000.0, 96000.0 }) for (int al = 0; al < 3; ++al) for (int sz : { 0, 60 })
        {
            Rig r (sr, { { pEarly, 0 }, { pDamp, 0 }, { pAlgo, al }, { pSize, sz }, { pDecay, 1.5 } }); std::vector<double> h ((size_t) (2.4 * sr));
            for (size_t i = 0; i < h.size(); ++i) { r.run (i == 0); h[i] = r.o[0]; }
            for (double f : { 500.0, 2000.0, 8000.0 }) { const double q = t60 (band (h, sr, f / 1.3, f * 1.3), sr) / 1.5; lo = std::min (lo, q); hi = std::max (hi, q); }
        }
        check (lo > 0.86 && hi < 1.14, "Decay: 500 Hz to 8 kHz ring for the time shown (%.2f to %.2f of it)", lo, hi);
    }
    // 2. Freeze holds level and highs for a minute, with modulation; the same after a restart
    for (int al : { 0, 1 })
    {
        Rig r (48000.0, { { pAlgo, al }, { pSize, 30 }, { pMod, 60 }, { pModRate, 1 }, { pEarly, 0 }, { pShim, 40 } }); sk::Biquad hp; hp.highpass (48000, 4000, 0.7071); double e[2] {}, h[2] {};
        for (int i = 0; i < 61 * 48000; ++i)
        {
            if (i == 48000) r.set (pFreeze, 1);
            if (i > 3 * 48000 && i < 58 * 48000) { r.run (0.0); hp.process (r.o[0]); continue; }
            r.run (i < 48000 ? nd (rng) : 0.0); const double y = hp.process (r.o[0]); const int k = i >= 2 * 48000 && i < 3 * 48000 ? 0 : i >= 60 * 48000 ? 1 : -1; if (k >= 0) { e[k] += r.o[0] * r.o[0]; h[k] += y * y; }
        }
        check (std::abs (dB (e[1] / e[0])) < 1.0 && std::abs (dB (h[1] / h[0])) < 1.5, "Freeze (%s): after a minute %+.1f dB, above 4 kHz %+.1f dB", kAlgoNames[al], dB (e[1] / e[0]), dB (h[1] / h[0]));
    }
    {
        Rig r (48000.0, { { pFreeze, 1 }, { pMod, 70 } }); std::vector<double> x (24000), a; for (auto& q : x) q = nd (rng);
        for (double q : x) { r.run (q); a.push_back (r.o[0]); }
        double md = 0; r.d->prepare (48000.0); r.d->setParams (r.v); for (size_t i = 0; i < x.size(); ++i) { r.run (x[i]); md = std::max (md, std::abs (r.o[0] - a[i])); }
        check (md == 0.0, "a restart with Freeze on renders the same (%.4f)", md);
        Rig q (48000.0, { { pSize, 20 } }); for (int i = 0; i < 4800; ++i) q.run (nd (rng)); q.set (pSize, 90); for (int i = 0; i < 4800; ++i) q.run (nd (rng));
        q.d->reset(); q.d->setParams (q.v); Rig f (48000.0, { { pSize, 90 } }); md = 0; for (double z : x) { q.run (z); f.run (z); md = std::max (md, std::abs (q.o[0] - f.o[0])); }
        check (md == 0.0, "a reset in the middle of a move of Size starts at the dial (%.4f)", md);
    }
    // 3. the shimmer's pitch, and no runaway
    {
        double worst = 1.0;
        for (double sr : { 48000.0, 96000.0 }) for (double f : { 110.0, 440.0 }) for (double ra : kVoiceRatio)
        {
            Shifter s; s.alloc (sr); s.ratio = ra; std::vector<double> y; for (int i = 0; i < (int) (2 * sr); ++i) { const double q = s.process (std::sin (PI2 * f * i / sr)); if (i >= sr) y.push_back (q); }
            double tot = 0, at = 0; for (double g = f * ra - 60; g <= f * ra + 60; g += 1.0) { const double p = toneAt (y, g, sr); tot += p; if (std::abs (g - f * ra) < 2.0) at += p; }
            worst = std::min (worst, at / tot);
        }
        check (worst > 0.9, "Shimmer: a held note comes out at its interval (%.0f %% of the power within 2 Hz, worst voice)", 100 * worst);
        for (auto c : { Set { { pSize, 0 }, { pDecay, 4 } }, Set { { pAlgo, 1 }, { pSize, 100 }, { pDecay, 4 }, { pBass, 100 } }, Set { { pSize, 100 }, { pDecay, 4 }, { pBass, 100 } } })
        {
            c.insert (c.end(), { { pShim, 100 }, { pVoiceUp12, 100 }, { pVoiceUp7, 100 }, { pVoiceDn12, 100 }, { pVoiceDn7, 100 } }); Rig r (48000.0, c); double a = 0, b = 0, pk = 0;
            for (int i = 0; i < 14 * 48000; ++i) { r.run (i < 24000 ? nd (rng) : 0.0); pk = std::max (pk, std::abs (r.o[0])); if (i > 5 * 48000 && i < 6 * 48000) a += r.o[0] * r.o[0]; if (i > 13 * 48000) b += r.o[0] * r.o[0]; }
            check (b < 0.5 * a || b < 1.0e-9, "Shimmer 100 with all four voices dies away (5 s to 13 s: %+.1f dB, peak %.2f)", dB (b / a), pk);
        }
    }
    // 4. nothing clicks: a 150 Hz tone, a jump of one dial, the loudest thing that appears above 5 kHz (the old jumps: 0.01 to 1.2)
    {
        struct J { int p; double a, b; }; const J js[] = { { pMix, 0, 100 }, { pOutput, 0, -24 }, { pWidth, 0, 200 }, { pPre, 0, 201.5 }, { pPlace, 0, 100 }, { pEarly, 0, 100 }, { pShim, 0, 100 }, { pDuck, 0, 100 }, { pDamp, 0, 100 }, { pDecay, 0.2, 30 },
            { pBass, 0, 100 }, { pDiff, 0, 100 }, { pMod, 0, 100 }, { pLowCut, 20, 600 }, { pHighCut, 20000, 1000 }, { pSeed, 1, 500 }, { pAlgo, 0, 2 }, { pWetOnly, 0, 1 }, { pSize, 40, 60 }, { pVoiceUp12, 100, 0 }, { pFreeze, 0, 1 }, { pLfe, 0, 1 } };
        for (const auto& j : js)
        {
            double worst = 0;
            for (int dir = 0; dir < 2; ++dir)
            {
                Rig r (48000.0, { { pMix, 50 }, { pShim, j.p == pVoiceUp12 ? 60 : 0 } }); r.v[j.p] = (float) (dir ? j.b : j.a); r.d->reset(); r.d->setParams (r.v); r.d->prepare (48000.0); r.d->setParams (r.v);
                sk::Biquad h[2][8]; for (auto& q : h) for (auto& z : q) z.highpass (48000, 5000, 0.7071);
                for (int i = 0; i < 60000; ++i)
                {
                    if (i == 48011) r.set (j.p, dir ? j.a : j.b);
                    r.run (0.5 * std::sin (PI2 * 150 * i / 48000.0), 6);
                    for (int c = 0; c < 6; ++c) { const double y = h[1][c].process (h[0][c].process (r.o[c])); if (i > 48000) worst = std::max (worst, std::abs (y)); }
                }
            }
            check (worst < 0.012, "%s jumps without a click (%.4f)", kParams[j.p].name, worst);
        }
    }
    // 5. a broken sample does not stay
    for (double bad : { std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity(), 1.0e30 })
    {
        Rig r (48000.0, { { pShim, 50 } }), q (48000.0, { { pShim, 50 } }); double md = 0; for (int i = 0; i < 9600; ++i) { r.run (i == 4800 ? bad : 0.1); q.run (i == 4800 ? 0.0 : 0.1); const double e = std::abs (r.o[0] - q.o[0]); md = e <= md ? md : e; if (! std::isfinite (e)) md = 1.0e30; }
        check (md == 0.0, "an input sample of %g counts as silence (%.1e)", bad, md);
    }
    // 6. the same speeds at every rate: Size, the Cut; the pre-delay does not dull 44.1 kHz
    {
        double lv[2], ct[2]; int k = 0;
        for (double sr : { 48000.0, 96000.0 })
        {
            Rig r (sr, { { pSize, 0 } }); r.set (pSize, 100); Rig a (sr, { { pGateLen, 100 }, { pDecay, 20 }, { pEarly, 0 } }); double t = 0;
            // the gate: the time from its close to -20 dB
            double e = 0, ref = 0; int n = 0; std::mt19937 g (3); for (int i = 0; i < (int) (3 * sr); ++i) { a.run (i < sr ? 0.5 * std::sin (PI2 * 300 * i / sr) : 0.0); e += (a.o[0] * a.o[0] - e) / (0.005 * sr); if (i == (int) sr) ref = e; if (i > sr && e > 0.01 * ref) n = i; }
            ct[k] = n / sr - 1.0; (void) g;
            // Size: a click sent 0.2 s after the jump comes back out of the longest line at a time that depends on how far it has gone
            double first = 0; for (int i = 0; i < (int) (0.5 * sr); ++i) { r.run (i == (int) (0.1 * sr) ? 1.0 : 0.0); const double w = r.o[0] * r.o[0]; t += w * i / sr; first += w; }
            lv[k++] = t / first;
        }
        check (std::abs (ct[0] / ct[1] - 1.0) < 0.04, "the Cut closes as fast at 96 kHz as at 48 (%.3f s, %.3f s)", ct[1], ct[0]);
        check (std::abs (lv[0] - lv[1]) < 0.004, "Size moves as fast at 96 kHz as at 48 (centre of the echoes %.4f s, %.4f s)", lv[1], lv[0]);
        double top[2]; k = 0;
        for (double pre : { 15.0, 20.0 }) { Rig r (44100.0, { { pPre, pre }, { pMod, 0 }, { pEarly, 0 } }); std::vector<double> h (22050); for (size_t i = 0; i < h.size(); ++i) { r.run (i == 0); h[i] = r.o[0]; } double e = 0; for (double x : band (h, 44100, 10000, 14000)) e += x * x; top[k++] = e; }
        check (std::abs (dB (top[0] / top[1])) < 0.6, "44.1 kHz: a pre-delay of 15 ms is as bright as 20 ms (%+.1f dB at 10 to 14 kHz)", dB (top[0] / top[1]));
    }
    // 7. the LFE: no old sound when its reverb is switched on again; no memory asked for while it runs; the map on the GAME page knows the Plate
    {
        Rig r (48000.0, { { pLfe, 1 }, { pDecay, 0.2 }, { pPre, 250 } }); for (int i = 0; i < 9600; ++i) { r.run (0.0, 6); r.in[3] = 0.5; r.d->processMulti (r.in, 6, r.o); }
        r.set (pLfe, 0); for (int i = 0; i < 96000; ++i) r.run (0.0, 6);
        r.set (pLfe, 1); double e = 0; for (int i = 0; i < 24000; ++i) { r.run (0.0, 6); for (double y : r.o) e = std::max (e, std::abs (y)); }
        check (e < 1.0e-6, "Reverb the LFE, on again after 2 s of silence: silent (%.5f)", e);
        auto d = std::make_unique<Dsp>(); d->prepare (48000.0); const long was = allocs; d->setParams (r.v); double z[8] {}, o[8]; d->processMulti (z, 2, o);
        check (allocs == was, "no memory is asked for on the audio thread (%ld)", allocs - was);
        Rig p (48000.0, { { pAlgo, 1 }, { pDamp, 80 } }); Dsp::View v; p.run (0.0); p.d->fillView (v); check (std::abs (v.rt[3] - v.rtA[3]) < 1.0e-4 && std::abs (v.rt[2] - v.rtA[2]) < 1.0e-4, "Plate: room A's decay is the decay now (%.2f s, %.2f s)", v.rtA[3], v.rt[3]);
    }
    // 8. every preset: finite, not silent, values in range; every rate and layout under the hardest settings
    {
        bool ok = std::string (presetGroups()).size() == presets().size(); double mx = 0;
        for (const auto& p : presets())
        {
            Set s { { pMix, kParams[pMix].def } }; for (auto& kv : p.values) { if (kv.first < 0 || kv.first >= kNumParams || kv.second < kParams[kv.first].lo || kv.second > kParams[kv.first].hi) ok = false; s.push_back ({ kv.first, kv.second }); }
            Rig r (48000.0, s); double e = 0; for (int i = 0; i < 24000; ++i) { r.run (i < 9600 ? nd (rng) : 0.0, 8); for (double y : r.o) { if (! std::isfinite (y)) ok = false; e = std::max (e, std::abs (y)); } } if (e < 0.05) ok = false; mx = std::max (mx, e);
        }
        check (ok, "every preset in 7.1: values in range, finite, sounding (loudest peak %.2f)", mx);
        ok = true;
        for (double sr : { 44100.0, 88200.0, 192000.0 }) for (int n : { 1, 2, 6, 8 }) for (int up = 0; up < 2; ++up)
        {
            Rig r (sr); for (int i = 0; i < kNumParams; ++i) if (i != pOutput) r.v[i] = up ? kParams[i].hi : kParams[i].lo; r.v[pFreeze] = 0; r.v[pMix] = 100; r.v[pOcc] = 0; r.d->setParams (r.v);
            for (int i = 0; i < 9000; ++i) { if (i == 6000) { r.v[pMorph] = up ? 0.0f : 100.0f; r.v[pTravel] = 0.2f; r.d->setParams (r.v); } r.run (nd (rng), n); for (int c = 0; c < 8; ++c) if (! std::isfinite (r.o[c]) || std::abs (r.o[c]) > 60 || (c >= n && r.o[c] != 0.0)) ok = false; }
        }
        check (ok, "every dial at its end, 44.1 to 192 kHz, 1 to 8 channels: finite, unused channels silent");
    }
    std::printf ("%s (%d of %d failed)\n", fails ? "FAILED" : "all passed", fails, count); return fails ? 1 : 0;
}
