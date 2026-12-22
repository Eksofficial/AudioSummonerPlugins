// Fray audit test (2026-12-22): a check for every fault found, and the figures the audit relied on. Synthetic sound only.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console2/Fray/Source plugins/console2/Fray/tests/t_audit.cpp
#include "FrayDsp.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>
using namespace fry;
typedef std::vector<double> Sig; typedef std::vector<std::pair<int, float>> Kv;
static int fails = 0, total = 0;
static char msg[260];
#define SAY(...) std::snprintf (msg, sizeof msg, __VA_ARGS__)
static void check (bool ok) { ++total; std::printf ("%s %s\n", ok ? "ok  " : "FAIL", msg); if (! ok) ++fails; }
static const double TP = 6.283185307179586;
static double dB (double x) { return 20.0 * std::log10 (std::max (1e-12, x)); }
struct Rig
{
    std::unique_ptr<Dsp> d = std::make_unique<Dsp>(); float v[kNumParams]; double out[8] = {}; double sr;
    explicit Rig (const Kv& s, double rate = 48000.0) : sr (rate) { for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; for (auto& k : s) v[k.first] = k.second; d->prepare (sr); d->setParams (v); }
    void set (const Kv& s) { for (auto& k : s) v[k.first] = k.second; d->setParams (v); }
    double go (double l, double r) { const double in[2] = { l, r }; d->processMulti (in, 2, out); return out[0]; }
    double go (double x) { return go (x, x); }
    Sig run (double f, double a, double secs) { Sig o ((size_t) (secs * sr)); for (size_t i = 0; i < o.size(); ++i) o[i] = go (a * std::sin (TP * f * i / sr)); return o; }
};
static double rms (const Sig& x, size_t a, size_t b) { double e = 0; for (size_t i = a; i < b; ++i) e += x[i] * x[i]; return std::sqrt (e / (double) (b - a)); }
static double mean (const Sig& x, size_t a, size_t b) { double e = 0; for (size_t i = a; i < b; ++i) e += x[i]; return e / (double) (b - a); }
// the gain of the chain for a quiet tone
static double gain (const Kv& s, double f, double sr = 48000.0) { Rig r (s, sr); const auto o = r.run (f, 0.002, 0.5); return rms (o, o.size() / 2, o.size()) / (0.002 * 0.70710678); }
static double saw (int i) { return (i % 101) / 50.5 - 1.0; }      // (every hold of 1 to 90 samples ends in a step over 0.015)
static double noise (int i) { return 2.0 * hash01 (i, 77u) - 1.0; }

// the roughness (largest third difference) of a steady tone round a change from a to b, against the same with no change
static double rough (const Kv& a, const Kv& b, bool sw, int n, int c, double f)
{
    Rig r (a); const int T = 33664; double p[3] = {}, in[8], w = 0.0;
    for (int i = 0; i < 40000; ++i)
    {
        if (sw && i == T) r.set (b);
        for (int k = 0; k < 8; ++k) in[k] = 0.4 * std::sin (TP * f * i / 48000.0 + 0.5);
        r.d->processMulti (in, n, r.out); const double y = r.out[c];
        if (i > T - 200) w = std::max (w, std::abs (y - 3.0 * p[0] + 3.0 * p[1] - p[2]));
        p[2] = p[1]; p[1] = p[0]; p[0] = y;
    }
    return w;
}
static void click (const char* name, Kv a, const Kv& more, double limit, int n = 2, int c = 0, double f = 200.0)
{
    Kv b = a; for (auto& k : more) b.push_back (k);
    Kv back = a; for (auto& k : more) { bool in = false; for (auto& q : a) in = in || q.first == k.first; if (! in) back.push_back ({ k.first, kParams[k.first].def }); }
    const double still = std::max (rough (a, b, false, n, c, f), rough (b, back, false, n, c, f)), sw = std::max (rough (a, b, true, n, c, f), rough (b, back, true, n, c, f));
    SAY ("no click: %s (roughness %.4f at the change, %.4f without)", name, sw, still); check (sw < still + limit);
}

int main()
{
    // 1. the drive's own DC is removed
    for (int m : { 1, 6, 12, 14, 17, 0 })
    {
        Rig r ({ { pMode0, (float) m }, { pDrv0, 60 }, { pBias, m == 0 ? 60.0f : 0.0f } }); const auto o = r.run (300, 0.5, 1.0); const double dc = mean (o, 24000, 48000);
        SAY ("no DC: %s, drive 60, mean %+.4f", kModeNames[m], dc); check (std::abs (dc) < 0.002);
    }
    // 2. Mix: no comb between dry and driven, in one band and in three
    {
        double worst = 0; for (double f : { 100.0, 200.0, 500.0, 1000.0, 3000.0, 5000.0, 8000.0 }) worst = std::min (worst, dB (gain ({ { pBands, 1 }, { pMix, 50 } }, f)));
        SAY ("3 bands, no drive, Mix 50: deepest notch %.1f dB", worst); check (worst > -0.5);
        worst = 0;
        for (double sr : { 44100.0, 48000.0, 96000.0 }) for (double f = 1000.0; f < 10500.0; f += 500.0)
        {
            const Kv full { { pMode0, 4 }, { pDrv0, 1 } }; Kv half = full; half.push_back ({ pMix, 50 }); Kv none = full; none.push_back ({ pMix, 0 });
            worst = std::min (worst, dB (gain (half, f, sr) / (0.5 * (gain (full, f, sr) + gain (none, f, sr)))));
        }
        SAY ("1 band, oversampled, Mix 50: deepest notch %.1f dB", worst); check (worst > -0.7);
        worst = 0; double top = 0;
        for (double f = 1500.0; f < 9000.0; f += 250.0) { const Kv k { { pBands, 1 }, { pMode1, 4 }, { pDrv1, 1 } }; const double g = dB (gain (k, f)); worst = std::min (worst, g); top = std::max (top, g); }
        SAY ("3 bands, only the mid driven: %.1f to %.1f dB", worst, top); check (worst > -0.3 && top < 1.2);
    }
    // 3. Mix 0 is the dry sound, bit for bit, whatever else is on
    {
        double md = 0; for (float nb : { 0.0f, 1.0f }) { Rig r ({ { pBands, nb }, { pMode0, 3 }, { pDrv0, 60 }, { pDrv1, 40 }, { pTone, 40 }, { pMix, 0 } }); for (int i = 0; i < 20000; ++i) { const double x = 0.3 * noise (i); md = std::max (md, std::abs (r.go (x) - x)); } }
        SAY ("Mix 0: the difference from the input is %.1e", md); check (md < 1e-15);
    }
    // 4. Delta Listen: nothing added, nothing heard; the LFE that is left alone is not heard
    {
        Rig r ({ { pMode0, 4 }, { pDrv0, 1 }, { pDelta, 1 } }); const auto o = r.run (7000, 0.01, 0.5); const double e = dB (rms (o, 12000, 24000) / 0.00707);
        SAY ("Delta of a barely driven 7 kHz tone: %.1f dB", e); check (e < -15.0);
        Rig q ({ { pBands, 1 }, { pOrder, 1 }, { pTrDepth, 1 }, { pTrRate, 1 }, { pMode0, 4 }, { pDrv0, 1 }, { pDrv1, 1 }, { pDrv2, 1 }, { pDelta, 1 } }); const auto o2 = q.run (3000, 0.01, 0.5); const double e2 = dB (rms (o2, 12000, 24000) / 0.00707);
        SAY ("the same in 3 bands with the tremolo before the drive: %.1f dB", e2); check (e2 < -15.0);
        Rig l ({ { pDelta, 1 } }); double in[8] = { 0, 0, 0, 0.5, 0, 0 }, pk = 0; for (int i = 0; i < 100; ++i) { l.d->processMulti (in, 6, l.out); pk = std::max (pk, std::abs (l.out[3])); }
        SAY ("Delta: an LFE that is not processed gives %.2f", pk); check (pk == 0.0);
    }
    // 5. Health: there from the first sample, and gone when it is back at 100
    {
        Rig r ({ { pHealth, 0 }, { pHDrive, 0 }, { pHTrem, 0 }, { pHOut, -12 }, { pHGlide, 1000 } }); const auto o = r.run (300, 0.3, 4.0); const double a = dB (rms (o, 0, 2400) / rms (o, 180000, 192000));
        SAY ("Health 0 when playback starts: the first 50 ms are %+.1f dB against later", a); check (std::abs (a) < 0.3);
        Rig q ({ { pMode0, 12 }, { pHealth, 0 } }); q.run (300, 0.3, 0.5); q.set ({ { pHealth, 100 } }); q.run (300, 0.3, 4.0); double md = 0;
        for (int i = 0; i < 4800; ++i) { const double x = 0.3 * noise (i); md = std::max (md, std::abs (q.go (x) - x)); }
        SAY ("Health back at 100 for 4 s: the difference from the input is %.1e", md); check (md < 1e-9);
    }
    // 6. Damage does not take the attack of every render
    {
        double mn = 1; for (int s = 1; s <= 20; ++s) { Rig r ({ { pDamage, 100 }, { pSeed, (float) s } }); Dsp::View w; for (int i = 0; i < 480; ++i) { r.go (0.0); if (i % 24 == 0) { r.d->fillView (w); mn = std::min (mn, (double) w.dropG); } } }
        SAY ("Damage 100, 20 seeds: lowest dropout gain in the first 10 ms %.2f", mn); check (mn > 0.99);
    }
    // 7. the same sound at every sample rate
    {
        auto follow = [] (double sr) { Rig r ({ { pFollow, 100 }, { pDrv0, 40 }, { pMode0, 14 }, { pBias, 0 } }, sr); r.run (300, 0.5, 0.5); const auto o = r.run (300, 0.02, 0.05); return rms (o, 0, o.size()); };
        auto drop = [] (double sr) { Rig r ({ { pDamage, 60 } }, sr); Dsp::View w; double e = 0; const int n = (int) (sr * 4), st = (int) (sr / 1000); int k = 0; for (int i = 0; i < n; ++i) { r.go (0.0); if (i % st == 0) { r.d->fillView (w); e += w.dropG; ++k; } } return e / k; };
        auto held = [] (double sr) { Rig r ({ { pMode0, 21 }, { pDrv0, 80 } }, sr); int ch = 0; double p = 0; const int n = (int) sr; for (int i = 0; i < n; ++i) { const double y = r.go (saw (i)); if (std::abs (y - p) > 0.01) ++ch; p = y; } return (double) ch; };
        for (double sr : { 44100.0, 88200.0, 96000.0, 192000.0 })
        {
            const double f = dB (follow (sr) / follow (48000)), h = held (sr) / held (48000); const double g = drop (sr) - drop (48000);
            SAY ("%.1f kHz against 48: Follow's fall %+.2f dB, Sample Reduce holds a second x %.2f, Damage's mean gain %+.3f", sr / 1000, f, h, g); check (std::abs (f) < 0.3 && std::abs (h - 1.0) < 0.03 && std::abs (g) < 0.015);
        }
    }
    // 8. Sample Reduce holds as long as the drive says, also while Follow moves the drive
    {
        Rig r ({ { pMode0, 21 }, { pDrv0, 60 }, { pTrToDrv, 30 }, { pTrDepth, 1 }, { pTrRate, 3 } }); int len = 0, mx = 0, mn = 9999; double p = 0;     // drive 0.42 to 0.78: 6 to 19 samples
        for (int i = 0; i < 96000; ++i) { const double y = r.go (saw (i)); if (std::abs (y - p) > 0.01) { if (i > 100) { mx = std::max (mx, len); mn = std::min (mn, len); } len = 0; } ++len; p = y; }
        SAY ("Sample Reduce while the drive moves: holds of %d to %d samples (6 to 19 asked)", mn, mx); check (mn >= 5 && mx <= 20);
    }
    // 9. no clicks when something changes while sound plays
    const Kv dr { { pDrv0, 40 } }, tr { { pTrDepth, 80 }, { pTrRate, 1 } }, b3 { { pBands, 1 }, { pDrv0, 30 }, { pDrv1, 30 }, { pDrv2, 30 } };
    click ("Bands", dr, { { pBands, 1 } }, 0.006); click ("mode Tape to Hard Diode", dr, { { pMode0, 6 } }, 0.006); click ("mode Tape to Full Rectify", dr, { { pMode0, 12 } }, 0.006);
    click ("Oversample", { { pDrv0, 40 }, { pMode0, 9 } }, { { pOver, 0 } }, 0.006); click ("Delta", dr, { { pDelta, 1 } }, 0.006);
    click ("Drive LFE", dr, { { pLfe, 1 } }, 0.006, 6, 3); click ("Order", { { pDrv0, 60 }, { pTrDepth, 80 }, { pTrRate, 1 } }, { { pOrder, 1 } }, 0.006);
    click ("tremolo mode", tr, { { pTrMode, 1 } }, 0.006); click ("tremolo Harmonic", tr, { { pTrMode, 6 } }, 0.006); click ("tremolo Sync", tr, { { pTrSync, 1 } }, 0.006); click ("tremolo Depth", tr, { { pTrDepth, 0 } }, 0.006); click ("tremolo Shape", tr, { { pTrShape, 0 } }, 0.006); click ("tremolo Spread", tr, { { pTrSpread, 180 } }, 0.006, 2, 1);
    click ("Drive 0 to 1", {}, { { pDrv0, 1 } }, 0.006); click ("Drive", dr, { { pDrv0, 100 } }, 0.006); click ("Output", {}, { { pOutput, -24 } }, 0.006); click ("Mix", { { pDrv0, 80 } }, { { pMix, 0 } }, 0.006); click ("Tone", {}, { { pTone, -100 } }, 0.012);
    click ("Bias", { { pDrv0, 60 } }, { { pBias, 100 } }, 0.006); click ("Crossover 1", b3, { { pX1, 900 } }, 0.006); click ("Crossover 2", b3, { { pX2, 1000 } }, 0.006); click ("Damage", { { pDrv0, 20 } }, { { pDamage, 5 } }, 0.006);
    click ("Health", { { pHTrMode, 4 }, { pTrRate, 1 }, { pTrDepth, 50 }, { pHGlide, 20 } }, { { pHealth, 0 } }, 0.006); 
    {   // FIRE on a held sound
        double w[2]; for (int k = 0; k < 2; ++k) { Rig r ({ { pHitAmt, 100 }, { pHitThr, 0 }, { pMode0, 0 }, { pHitTime, 200 } }); double p[3] = {}; w[k] = 0; for (int i = 0; i < 48000; ++i) { if (k && i == 20020) r.d->command (0); const double y = r.go (0.1 * std::sin (TP * 200 * i / 48000.0)); if (i > 19000) w[k] = std::max (w[k], std::abs (y - 3 * p[0] + 3 * p[1] - p[2])); p[2] = p[1]; p[1] = p[0]; p[0] = y; } }
        SAY ("no click: FIRE on a held sound (roughness %.4f, %.4f without)", w[1], w[0]); check (w[1] < 0.03);
    }
    for (int m : { 3, 4, 11, 12 })   // the saws' edge, the engine's next stroke, the power coming back
    {
        Rig r ({ { pTrMode, (float) m }, { pTrRate, 5 }, { pTrDepth, 100 } }); double p = 0, w = 0; for (int i = 0; i < 480000; ++i) { r.go (0.5); const double y = r.out[0]; if (i > 10) w = std::max (w, std::abs (y - p) / 0.5); p = y; }
        SAY ("tremolo %s: biggest step in one sample %.3f of full", kTremNames[m], w); check (w < 0.025);
    }
    {   // a drive that comes back does not play what was in its filters
        Rig r ({ { pDrv0, 50 } }); r.run (15000, 1.0, 0.1); r.set ({ { pDrv0, 0 } }); for (int i = 0; i < 24000; ++i) r.go (0.0); r.set ({ { pDrv0, 50 } }); double pk = 0; for (int i = 0; i < 2000; ++i) pk = std::max (pk, std::abs (r.go (0.0)));
        SAY ("drive off, silence, drive on: peak %.1e", pk); check (pk < 1e-9);
    }
    // 10. a broken sample does not stay
    for (double bad : { (double) INFINITY, (double) NAN, 1e30, -1e30 })
    {
        const Kv k { { pBands, 1 }, { pDrv0, 30 }, { pDrv1, 30 }, { pDrv2, 30 }, { pFollow, 80 }, { pTrMode, 10 }, { pTrDepth, 80 }, { pTone, 30 }, { pHitAmt, 80 }, { pHitThr, -40 }, { pHitTime, 100 }, { pBias, 20 } };
        Rig a (k), b (k); double w = 0; bool fin = true; auto x = [] (int i) { return (i % 24000 < 4800 ? 0.4 : 0.01) * std::sin (TP * 200 * i / 48000.0); };
        for (int i = 0; i < 48000 * 4; ++i) { const double p = a.go (x (i)), q = b.go (i == 20000 ? bad : x (i)); fin = fin && std::isfinite (q); if (i > 48000 * 3) w = std::max (w, std::abs (p - q)); }
        SAY ("one sample of %g: finite, and 2.5 s later the difference is %.4f", bad, w); check (fin && w < 0.05);
    }
    // 11. the tremolo before bar 1 and where its count starts again
    {
        double mx = 0; for (double q = -30; q < 0; q += 0.013) { Rig r ({ { pTrMode, 12 }, { pTrSync, 1 }, { pTrDepth, 100 } }); r.d->setTransport (120, q, true); r.go (1.0); mx = std::max (mx, r.out[0]); }
        SAY ("Power Fail before bar 1: highest gain %.2f", mx); check (mx <= 1.0);
        Rig a ({ { pTrMode, 9 }, { pTrSync, 1 }, { pTrNote, 3 }, { pTrDepth, 100 }, { pTrSpread, 90 } }), b ({ { pTrMode, 9 }, { pTrSync, 1 }, { pTrNote, 3 }, { pTrDepth, 100 }, { pTrSpread, 90 } });
        double w = 0; for (int i = 0; i < 48000; ++i) { if (i % 64 == 0) { a.d->setTransport (120, (3839.5 * 0.5) + i / 24000.0, true); b.d->setTransport (120, (-0.5 * 0.5) + i / 24000.0, true); } a.go (1.0); b.go (1.0); w = std::max (w, std::abs (a.out[1] - b.out[1])); }
        SAY ("Smooth Random with Spread over the 3840th cycle: %.1e off the pattern", w); check (w < 1e-6);
    }
    // 12. a reset gives the same render; block size does not matter
    {
        int bad = 0; for (auto& p : presets())
        {
            Kv k (p.values.begin(), p.values.end()); Rig r (k), q (k); Sig a, b, c; auto x = [] (int i) { return 0.4 * std::sin (TP * 150 * i / 48000.0) * (i % 12000 < 3000 ? 1.0 : 0.1) + 0.05 * noise (i); };
            for (int i = 0; i < 24000; ++i) a.push_back (r.go (x (i)));
            r.d->reset(); r.d->setParams (r.v); for (int i = 0; i < 24000; ++i) b.push_back (r.go (x (i)));
            static const int bs[6] = { 1, 17, 64, 480, 512, 2048 }; int j = 0, nx = 0; for (int i = 0; i < 24000; ++i) { if (i == nx) { q.d->setParams (q.v); nx += bs[j++ % 6]; } c.push_back (q.go (x (i))); }
            if (a != b || a != c) { ++bad; std::printf ("     %s differs after a reset\n", p.name); }
        }
        SAY ("every preset: a reset and any block size give the same render (%d do not)", bad); check (bad == 0);
    }
    // 13. presets: ids and values in range, a menu letter each, and the two that name a tremolo get it
    {
        int bad = 0; for (auto& p : presets()) for (auto& k : p.values) if (k.first < 0 || k.first >= kNumParams || k.second < kParams[k.first].lo || k.second > kParams[k.first].hi) ++bad;
        SAY ("presets: %d values out of range, %d menu letters for %d presets", bad, (int) std::strlen (presetGroups()), (int) presets().size()); check (bad == 0 && std::strlen (presetGroups()) == presets().size());
        for (auto& p : presets()) for (auto& q : { std::make_pair ("Engine Idle", 11), std::make_pair ("Power Failing", 12) }) if (! std::strcmp (p.name, q.first))
        { Rig r (Kv (p.values.begin(), p.values.end())); for (int i = 0; i < 96000; ++i) r.go (0.1); Dsp::View w; r.d->fillView (w); SAY ("%s plays the %s tremolo", p.name, kTremNames[w.trModeNow]); check (w.trModeNow == q.second); }
        double mx = 0; bool fin = true; for (double sr : { 44100.0, 96000.0, 192000.0 }) for (auto& p : presets()) { Rig r (Kv (p.values.begin(), p.values.end()), sr); double in[8]; for (int i = 0; i < (int) (sr / 5); ++i) { for (int c = 0; c < 8; ++c) in[c] = 0.5 * std::sin (TP * (90 + 70 * c) * i / sr) + 0.05 * noise (i); r.d->processMulti (in, 8, r.out); for (double o : r.out) { fin = fin && std::isfinite (o); mx = std::max (mx, std::abs (o)); } } }
        SAY ("every preset in 7.1 at 44.1, 96 and 192 kHz: finite, peak %.2f", mx); check (fin && mx < 4.0);
    }
    // 14. latency: the delay the oversampling leaves (0 is reported)
    {
        Rig r ({ { pMode0, 4 }, { pDrv0, 1 } }); double c = 0, s = 0; const double w = TP * 1000 / 48000.0; const auto o = r.run (1000, 0.01, 0.5); for (int i = 12000; i < 24000; ++i) { c += o[(size_t) i] * std::cos (w * i); s += o[(size_t) i] * std::sin (w * i); }
        std::printf ("     the driven sound is %.1f samples late at 1 kHz\n", -std::atan2 (c, s) / w);
    }
    for (double sr : { 48000.0, 96000.0 })   // CPU
    {
        double worst = 0; const char* nm = ""; for (auto& p : presets()) { Rig r (Kv (p.values.begin(), p.values.end()), sr); double in[8]; const int N = (int) (sr / 8); const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < N; ++i) { for (int c = 0; c < 8; ++c) in[c] = 0.3 * noise (i + c); r.d->processMulti (in, 8, r.out); } const double t = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() * 8 * 100; if (t > worst) { worst = t; nm = p.name; } }
        std::printf ("     CPU, 7.1 at %.0f kHz: %.1f %% of one core (%s)\n", sr / 1000, worst, nm);
    }
    std::printf ("%d checks, %d failed\n", total, fails);
    return fails ? 1 : 0;
}
