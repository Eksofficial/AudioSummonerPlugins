// Offline test for Apothecary - Mix (ApothecaryDsp.h, ApothecaryAnalysis.h, ApothecaryVerdict.h). No JUCE.
// Build and run from the repo root:
//   g++ -std=c++17 -O2 -I plugins/standalones/Apothecary/Source plugins/standalones/Apothecary/tests/apothecary_test.cpp -o apothecary_test && ./apothecary_test
#include "ApothecaryDsp.h"
#include "ApothecaryVerdict.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <vector>

using namespace apo;
static int failures = 0;
static const double FS = 48000.0;

static void check (bool ok, const char* what, double got, const char* want)
{
    std::printf ("  [%s] %-58s %10.3f  (%s)\n", ok ? " ok " : "FAIL", what, got, want);
    if (! ok) ++failures;
}

using Buf = std::vector<std::vector<float>>;
static Buf makeBuf (int ch, size_t n) { return Buf ((size_t) ch, std::vector<float> (n, 0.0f)); }

struct Rng { uint32_t s; explicit Rng (uint32_t seed) : s (seed * 2654435761u + 12345u) {} double u() { s = s * 1664525u + 1013904223u; return (s >> 8) * (1.0 / 8388608.0) - 1.0; } };

// pink noise (Paul Kellet), roughly unit-free; the caller sets the level
struct Pink
{
    Rng r; double b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
    explicit Pink (uint32_t seed) : r (seed) {}
    double next()
    {
        const double w = r.u();
        b0 = 0.99886 * b0 + w * 0.0555179; b1 = 0.99332 * b1 + w * 0.0750759; b2 = 0.96900 * b2 + w * 0.1538520;
        b3 = 0.86650 * b3 + w * 0.3104856; b4 = 0.55000 * b4 + w * 0.5329522; b5 = -0.7616 * b5 - w * 0.0168980;
        const double o = b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362; b6 = w * 0.115926;
        return o * 0.11;
    }
};

// "balanced" music-like bed: pink, high-passed at 30 Hz, a gentle 1-pole roll-off above 8 kHz
struct Balanced
{
    Pink p; dsp::BQ hp; dsp::BQS hs; double lp = 0, a;
    explicit Balanced (uint32_t seed) : p (seed), hp (dsp::highpass (FS, 30.0, 0.7071)), a (std::exp (-2 * dsp::kPi * 8000.0 / FS)) {}
    double next() { const double x = hs.tick (hp, p.next()); lp = x + (lp - x) * a; return lp * 1.6; }
};

static double dynEnv (size_t i, uint32_t seed) // slow dynamics: phrases +-6 dB and some dips
{
    const double t = (double) i / FS;
    return std::pow (10.0, (4.0 * std::sin (2 * dsp::kPi * 0.13 * t + seed) + 2.5 * std::sin (2 * dsp::kPi * 0.71 * t)) / 20.0);
}

static Buf stereoBed (double seconds, double gainDb, uint32_t seed, bool dynamics = true)
{
    const size_t n = (size_t) (seconds * FS);
    Buf b = makeBuf (2, n);
    Balanced a (seed), c (seed + 7), d (seed + 13);
    const double g = std::pow (10.0, gainDb / 20.0);
    for (size_t i = 0; i < n; ++i)
    {
        const double e = dynamics ? dynEnv (i, seed) : 1.0, cm = c.next();
        b[0][i] = (float) (g * e * (0.8 * a.next() + 0.6 * cm));
        b[1][i] = (float) (g * e * (0.8 * d.next() + 0.6 * cm));
    }
    return b;
}

// a 5.1 / 7.1 film-like bed: correlated fronts, a speaking centre, quieter surrounds, an LFE
static Buf surroundBed (int nCh, double seconds, uint32_t seed, double centreDb = -6.0, double lfeDb = -24.0)
{
    const size_t n = (size_t) (seconds * FS);
    Buf b = makeBuf (nCh, n);
    Balanced fl (seed), fr (seed + 1), fc (seed + 2), sl (seed + 3), sr (seed + 4), rl (seed + 5), rr (seed + 6);
    Pink sp (seed + 9), lf (seed + 11);
    dsp::BQ shp = dsp::highpass (FS, 300.0, 0.7071), slp = dsp::lowpass (FS, 3400.0, 0.7071), llp = dsp::lowpass (FS, 80.0, 0.7071), lhp = dsp::highpass (FS, 20.0, 0.7071);
    dsp::BQS s1, s2, l1, l2, l0;
    const double gc = std::pow (10.0, (centreDb - 4.0) / 20.0) * 0.63, gl = std::pow (10.0, (lfeDb - 4.0) / 20.0), gs = std::pow (10.0, -8.0 / 20.0);
    const double gb = std::pow (10.0, -18.0 / 20.0);
    for (size_t i = 0; i < n; ++i)
    {
        const double t = (double) i / FS, e = dynEnv (i, seed);
        const double syl = std::pow (std::max (0.0, std::sin (2 * dsp::kPi * 3.7 * t)), 2.0) * (std::fmod (t, 2.3) < 1.9 ? 1.0 : 0.05);
        const double cm = fc.next();
        b[0][i] = (float) (gb * e * (0.8 * fl.next() + 0.6 * cm));
        b[1][i] = (float) (gb * e * (0.8 * fr.next() + 0.6 * cm));
        b[2][i] = (float) (gc * 2.5 * syl * s2.tick (slp, s1.tick (shp, sp.next())) * 3.0);
        b[3][i] = (float) (gl * e * l2.tick (llp, l1.tick (llp, l0.tick (lhp, lf.next()))) * 6.0);
        b[4][i] = (float) (gb * gs * e * sl.next());
        b[5][i] = (float) (gb * gs * e * sr.next());
        if (nCh == 8) { b[6][i] = (float) (gb * gs * e * rl.next()); b[7][i] = (float) (gb * gs * e * rr.next()); }
    }
    return b;
}

static Buf bedFor (int nCh, double seconds, uint32_t seed, double gainDb = -14.0)
{
    if (nCh == 1) { Buf s = stereoBed (seconds, gainDb, seed); Buf m = makeBuf (1, s[0].size()); for (size_t i = 0; i < s[0].size(); ++i) m[0][i] = 0.7f * (s[0][i] + s[1][i]); return m; }
    if (nCh == 2) return stereoBed (seconds, gainDb, seed);
    return surroundBed (nCh, seconds, seed);
}

static void filterChannel (std::vector<float>& x, const dsp::BQ& c) { dsp::BQS s; for (auto& v : x) v = (float) s.tick (c, v); }

// process in varying block sizes; returns false on NaN/inf
static bool run (ApothecaryDsp& d, Buf& b, const float* params, size_t from = 0, size_t to = (size_t) -1, int block = 512)
{
    const int nCh = (int) b.size();
    to = std::min (to, b[0].size());
    std::vector<float*> p ((size_t) nCh);
    size_t pos = from; int k = 0;
    while (pos < to)
    {
        const int len = (int) std::min<size_t> (to - pos, (size_t) (block - (k++ % 4) * 61));
        for (int c = 0; c < nCh; ++c) p[(size_t) c] = b[(size_t) c].data() + pos;
        d.setParams (params);
        d.process (p.data(), len);
        pos += (size_t) len;
    }
    for (int c = 0; c < nCh; ++c) for (size_t i = from; i < to; ++i) if (! std::isfinite (b[(size_t) c][i])) return false;
    return true;
}

// independent meters for checks
static double integratedOf (const Buf& b, size_t from, size_t to)
{
    lm::Analyzer an; float w[kMaxCh]; lm::loudnessWeights (Layout::make ((int) b.size()), w);
    an.prepare (FS, (int) b.size(), w, false);
    std::vector<const float*> p (b.size());
    for (size_t c = 0; c < b.size(); ++c) p[c] = b[c].data() + from;
    an.process (p.data(), 0, (int) (to - from));
    return an.integratedLufs();
}
static double maxTruePeakDb (const Buf& b, size_t from)
{
    lm::TruePeak tp; tp.prepare ((int) b.size());
    float m = 0.0f;
    for (size_t i = from; i < b[0].size(); ++i) for (size_t c = 0; c < b.size(); ++c) m = std::max (m, tp.push ((int) c, b[c][i]));
    return 20.0 * std::log10 (std::max (1.0e-9f, m));
}

static void defaults (float* v) { defaultValues (v); }

// ===========================================================================================
static void testTable()
{
    std::printf ("Parameter table and presets\n");
    bool ok = true;
    for (int p = 0; p < kNumParams; ++p)
    {
        const auto& i = kParams[p];
        if (! (i.lo < i.hi) || i.def < i.lo || i.def > i.hi || ! i.help || ! i.help[0]) ok = false;
        for (int q = 0; q < p; ++q) if (std::strcmp (kParams[q].id, i.id) == 0) ok = false;
    }
    check (ok, "ids unique, defaults in range, help text everywhere", kNumParams, "params");
    bool pok = true;
    for (int i = 0; i < kNumPresets; ++i)
        for (int k = 0; k < kPresets[i].n; ++k)
        {
            const auto& e = kPresets[i].v[k];
            if (e.p < 0 || e.p >= kNumParams || e.v < kParams[e.p].lo || e.v > kParams[e.p].hi) pok = false;
            for (int j = 0; j < k; ++j) if (kPresets[i].v[j].p == e.p) pok = false;
        }
    for (int i = 0; i < kNumPresets; ++i) for (int k = kPresets[i].n; k < 28; ++k) if (kPresets[i].v[k].p != 0 || kPresets[i].v[k].v != 0) pok = false;
    check (pok && kNumPresets >= 16, "presets: values in range, no duplicates, counts right", kNumPresets, ">= 16");
}

static void testTransparencyAndLatency()
{
    std::printf ("Default transparency, latency, NaN (1 / 2 / 6 / 8 channels)\n");
    float v[kNumParams]; defaults (v);
    int lat0 = -1;
    for (int nCh : { 1, 2, 6, 8 })
    {
        auto d = std::make_unique<ApothecaryDsp>();
        d->prepare (FS, nCh);
        const int D = d->getLatencySamples();
        if (lat0 < 0) lat0 = D;
        Buf in = bedFor (nCh, 4.0, 3, -10.0);
        Buf out = in;
        const bool fin = run (*d, out, v);
        size_t diff = 0;
        for (int c = 0; c < nCh; ++c) for (size_t i = (size_t) D; i < in[0].size(); ++i) if (out[(size_t) c][i] != in[(size_t) c][i - (size_t) D]) ++diff;
        char what[96]; std::snprintf (what, sizeof what, "%d ch: output == input delayed %d samples, bit for bit", nCh, D);
        check (diff == 0 && fin, what, (double) diff, "differing samples = 0");
        check (D == lat0, "  latency the same for every layout", D, "samples");
    }
    // latency constant over every preset and over toggling the Spec Master
    auto d = std::make_unique<ApothecaryDsp>(); d->prepare (FS, 8);
    const int D = d->getLatencySamples();
    bool same = true;
    for (int i = 0; i < kNumPresets; ++i) { float pv[kNumParams]; presetValues (i, nullptr, pv); d->setParams (pv); if (d->getLatencySamples() != D) same = false; }
    check (same, "latency constant over presets (ms)", D * 1000.0 / FS, "constant");
}

static void testPresetsAllLayouts()
{
    std::printf ("Every preset on every layout: NaN, level, determinism\n");
    for (int nCh : { 1, 2, 6, 8 })
    {
        int bad = 0; double worstLvl = 0.0; int nonDet = 0; const char* worstName = "";
        for (int i = 0; i < kNumPresets; ++i)
        {
            float pv[kNumParams]; presetValues (i, nullptr, pv);
            Buf in = bedFor (nCh, 6.0, 5, -16.0);
            Buf a = in, b = in;
            auto d1 = std::make_unique<ApothecaryDsp>(); d1->prepare (FS, nCh);
            auto d2 = std::make_unique<ApothecaryDsp>(); d2->prepare (FS, nCh);
            if (! run (*d1, a, pv)) ++bad;
            run (*d2, b, pv, 0, (size_t) -1, 333);
            for (int c = 0; c < nCh; ++c) if (std::memcmp (a[(size_t) c].data(), b[(size_t) c].data(), a[0].size() * 4) != 0) { ++nonDet; break; }
            const double li = integratedOf (in, 48000, in[0].size()), lo = integratedOf (a, 48000, a[0].size());
            if (std::fabs (lo - li) > std::fabs (worstLvl) && pv[pSpecOn] < 0.5f) { worstLvl = lo - li; worstName = kPresets[i].name; }
            if (pv[pSpecOn] > 0.5f && std::fabs (lo - pv[pTarget]) > 3.0) { std::printf ("    %s: %.1f LUFS vs target %.1f (short clip)\n", kPresets[i].name, lo, pv[pTarget]); }
        }
        char w1[80]; std::snprintf (w1, sizeof w1, "%d ch: all %d presets finite", nCh, kNumPresets);
        check (bad == 0, w1, bad, "0 bad");
        std::snprintf (w1, sizeof w1, "%d ch: same output for different block sizes", nCh);
        check (nonDet == 0, w1, nonDet, "0 differ");
        std::snprintf (w1, sizeof w1, "%d ch: worst loudness change, non-spec presets (%s)", nCh, worstName);
        check (std::fabs (worstLvl) < 4.0, w1, worstLvl, "|x| < 4");
    }
}

static void testRates()
{
    std::printf ("Other sample rates (44.1 / 96 / 192 kHz): transparent at defaults, finite with everything on\n");
    for (double sr : { 44100.0, 96000.0, 192000.0 })
    {
        float v[kNumParams]; defaults (v);
        auto d = std::make_unique<ApothecaryDsp>(); d->prepare (sr, 6);
        const int D = d->getLatencySamples();
        Buf in = surroundBed (6, 3.0, 8), out = in;
        run (*d, out, v);
        size_t diff = 0;
        for (int c = 0; c < 6; ++c) for (size_t i = (size_t) D; i < in[0].size(); ++i) if (out[(size_t) c][i] != in[(size_t) c][i - (size_t) D]) ++diff;
        char w[80]; std::snprintf (w, sizeof w, "%.0f Hz: transparent (latency %d samples)", sr, D);
        check (diff == 0, w, (double) diff, "0 differ");
        presetValues (kNumPresets - 1, nullptr, v);
        v[pWeight] = 80; v[pAir] = 80; v[pDepth] = 80; v[pPunch] = 80;
        v[pRumbleHp] = 30; v[pMonoBass] = 120; v[pBassRedirect] = 80; v[pLfeLowpass] = 120; v[pGlueRatio] = 3; v[pSpecOn] = 1; v[pDlgLift] = 80;
        auto d2 = std::make_unique<ApothecaryDsp>(); d2->prepare (sr, 6);
        Buf b = surroundBed (6, 3.0, 8);
        const bool fin = run (*d2, b, v);
        std::snprintf (w, sizeof w, "%.0f Hz: everything on, finite; output TP (dBTP)", sr);
        check (fin && maxTruePeakDb (b, 0) <= v[pCeiling] + 0.5, w, maxTruePeakDb (b, 0), "finite, under the ceiling");
    }
}

static void testCpu()
{
    std::printf ("CPU (7.1, 48 kHz, 512-sample blocks)\n");
    float pv[kNumParams]; defaults (pv);
    pv[pWeight] = 50; pv[pAir] = 50; pv[pDepth] = 50; pv[pPunch] = 50; pv[pRumbleHp] = 30; pv[pTilt] = 1;
    pv[pGlueRatio] = 2; pv[pGlueLink] = 60; pv[pFrontWidth] = 120; pv[pSurWidth] = 90; pv[pSurBalance] = 1; pv[pMonoBass] = 100;
    pv[pDlgLift] = 60; pv[pLfeLowpass] = 120; pv[pBassRedirect] = 80; pv[pLfeLimit] = 1; pv[pSpecOn] = 1; pv[pTarget] = -16;
    for (int g = 0; g < kNumGroups; ++g) { pv[gp (g, gfLowDb)] = 1; pv[gp (g, gfB1Db)] = -2; pv[gp (g, gfB2Db)] = -1; pv[gp (g, gfHighDb)] = 1; }
    for (int pass = 0; pass < 2; ++pass)
    {
        float v[kNumParams]; if (pass == 0) defaults (v); else std::memcpy (v, pv, sizeof v);
        Buf b = surroundBed (8, 20.0, 9);
        auto d = std::make_unique<ApothecaryDsp>(); d->prepare (FS, 8);
        const auto t0 = std::chrono::steady_clock::now();
        run (*d, b, v, 0, (size_t) -1, 512);
        const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        const double pct = 100.0 * s / 20.0;
        check (pct < 10.0, pass == 0 ? "defaults (analysis only): % of one core" : "everything on: % of one core", pct, "< 10 %");
    }
}

static void testBypass()
{
    std::printf ("Bypass (click-free, exact once settled)\n");
    float pv[kNumParams]; presetValues (8, nullptr, pv); // Weight and Air
    pv[pGlueRatio] = 3; pv[pOutput] = 6; // make the wet clearly different
    auto d = std::make_unique<ApothecaryDsp>(); d->prepare (FS, 2);
    const int D = d->getLatencySamples();
    Buf in = stereoBed (6.0, -18.0, 4, false);
    Buf out = in;
    const size_t sw = (size_t) (3.0 * FS);
    run (*d, out, pv, 0, sw);
    pv[pBypass] = 1;
    run (*d, out, pv, sw, out[0].size());
    size_t diff = 0;
    for (int c = 0; c < 2; ++c) for (size_t i = sw + (size_t) (0.03 * FS); i < out[0].size(); ++i) if (out[(size_t) c][i] != in[(size_t) c][i - (size_t) D]) ++diff;
    check (diff == 0, "bypassed: output == delayed input after 30 ms", (double) diff, "0 differ");
    // click: biggest step around the switch vs the biggest step elsewhere
    double stepSw = 0, stepAll = 0;
    for (size_t i = 1; i < out[0].size(); ++i)
    {
        const double s = std::fabs (out[0][i] - out[0][i - 1]);
        if (i > sw - 200 && i < sw + 2000) stepSw = std::max (stepSw, s); else stepAll = std::max (stepAll, s);
    }
    check (stepSw <= 1.2 * stepAll, "largest step at the switch / largest elsewhere", stepSw / stepAll, "<= 1.2");
}

static void testSpecMaster()
{
    std::printf ("Spec Master: lands on every target, never over the TP ceiling (60 s pink with dynamics)\n");
    for (int si = 0; si < kNumSpecs; ++si)
        for (int nCh : { 2, 6 })
            for (double inDb : { -28.0, -8.0 })
            {
                float pv[kNumParams]; defaults (pv);
                const Spec& s = kSpecs[si];
                pv[pSpecOn] = 1; pv[pSpec] = (float) si; pv[pTarget] = si == kSpecCustom ? -20.0f : s.target;
                pv[pCeiling] = s.ceiling; pv[pMaxLra] = s.maxLra; pv[pSpecLfeCeil] = s.lfeCeiling;
                Buf b = nCh == 2 ? stereoBed (60.0, inDb, 21) : surroundBed (6, 60.0, 21);
                if (nCh == 6) { const double g = std::pow (10.0, (inDb + 14.0) / 20.0); for (auto& c : b) for (auto& x : c) x = (float) (x * g); }
                const double Iin = integratedOf (b, 0, b[0].size());
                auto d = std::make_unique<ApothecaryDsp>(); d->prepare (FS, nCh);
                run (*d, b, pv);
                const double I = integratedOf (b, (size_t) (30 * FS), b[0].size());
                const double tp = maxTruePeakDb (b, 0);
                Analysis a; d->readAnalysis (a);
                char w[120];
                std::snprintf (w, sizeof w, "%-26s %dch in %5.1f LUFS: I(last 30 s) - target", s.name, nCh, Iin);
                const bool reachable = std::fabs (pv[pTarget] - Iin) < pv[pRiderRange] - 1.5;
                const bool landed = std::fabs (I - pv[pTarget]) <= 1.0;
                if (reachable) check (landed, w, I - pv[pTarget], "+-1 LU");
                else check (landed || a.spec.riderAtLimit || a.spec.headroomNeededDb > 0.0f, w, I - pv[pTarget], landed ? "+-1 LU (edge of range)" : "out of rider range: reported");
                if (! reachable && ! landed) std::printf ("        reported: needs %.1f dB headroom, rider at limit %d, rider %+.1f dB\n", a.spec.headroomNeededDb, (int) a.spec.riderAtLimit, a.spec.riderGainDb);
                std::snprintf (w, sizeof w, "  max true peak - ceiling (dB)");
                check (tp <= pv[pCeiling] + 1.0e-3, w, tp - pv[pCeiling], "<= 0");
            }
    // an impossible target is reported
    {
        float pv[kNumParams]; defaults (pv);
        pv[pSpecOn] = 1; pv[pSpec] = kSpecCustom; pv[pTarget] = -6; pv[pCeiling] = -3;
        Buf b = stereoBed (40.0, -6.0, 22); // about -13.7 LUFS: in the rider's range, but -6 LUFS cannot fit under -3 dBTP
        auto d = std::make_unique<ApothecaryDsp>(); d->prepare (FS, 2);
        run (*d, b, pv);
        Analysis a; d->readAnalysis (a);
        std::printf ("      out %.1f LUFS, rider %+.1f (corr %+.1f), avg GR %.1f, at limit %d\n", a.spec.outLoudness, a.spec.riderGainDb, a.spec.correctionDb, a.spec.avgLimiterGrDb, (int) a.spec.riderAtLimit);
        check (a.spec.headroomNeededDb > 1.0f, "-6 LUFS under -3 dBTP: 'needs N dB more headroom'", a.spec.headroomNeededDb, "> 1 dB");
        check (maxTruePeakDb (b, 0) <= -3.0 + 1.0e-3, "  and still under the ceiling", maxTruePeakDb (b, 0), "<= -3");
    }
}

static void testMacros()
{
    std::printf ("Macros: same loudness at 100 %% (+-1 LU)\n");
    for (int nCh : { 2, 6 })
        for (int m = -1; m < 4; ++m)
        {
            float pv[kNumParams]; defaults (pv);
            if (m < 0) { pv[pWeight] = pv[pAir] = pv[pDepth] = pv[pPunch] = 100; }
            else pv[pWeight + m] = 100;
            Buf in = bedFor (nCh, 20.0, 31, -18.0);
            Buf out = in;
            auto d = std::make_unique<ApothecaryDsp>(); d->prepare (FS, nCh);
            const bool fin = run (*d, out, pv);
            const double li = integratedOf (in, (size_t) (3 * FS), in[0].size()), lo = integratedOf (out, (size_t) (3 * FS), out[0].size());
            // and it does something
            double diff = 0, ref = 0;
            const int D = d->getLatencySamples();
            for (size_t i = (size_t) (3 * FS); i < in[0].size(); ++i) { const double e = out[0][i] - in[0][i - (size_t) D]; diff += e * e; ref += (double) in[0][i] * in[0][i]; }
            char w[96]; std::snprintf (w, sizeof w, "%d ch %-6s 100 %%: loudness change (LU); change energy %.0f dB", nCh, m < 0 ? "all" : kParams[pWeight + m].name, 10 * std::log10 (diff / ref + 1e-12));
            check (fin && std::fabs (lo - li) <= 1.0 && diff / ref > 1.0e-4, w, lo - li, "+-1, and audible");
        }
}

// ---- doctor ---------------------------------------------------------------------------------
struct DoctorRun
{
    std::unique_ptr<ApothecaryDsp> d = std::make_unique<ApothecaryDsp>();
    VerdictTracker vt;
    Analysis a;
    float pv[kNumParams];
    explicit DoctorRun (int nCh) { d->prepare (FS, nCh); defaults (pv); }
    // runs the buffer in 100 ms steps, updating the verdict
    const Verdict& play (Buf& b, size_t from, size_t to)
    {
        const size_t step = (size_t) (0.1 * FS);
        for (size_t p = from; p < to; p += step)
        {
            run (*d, b, pv, p, std::min (to, p + step));
            d->readAnalysis (a);
            vt.update (a, pv, 0.1);
        }
        return vt.current();
    }
    const Issue* find (int kind) const { const Verdict& v = vt.current(); for (int i = 0; i < v.n; ++i) if (v.issue[i].kind == kind) return &v.issue[i]; return nullptr; }
    void apply (const Issue& is) { for (int k = 0; k < is.fix.n; ++k) pv[is.fix.ch[k].param] = is.fix.ch[k].value; vt.fixApplied (is.kind); }
};

static float issueMeasure (const Analysis& a, int kind)
{
    switch (kind)
    {
        case kIssueMud: return a.post.bandDevDb[bMud];
        case kIssueHarsh: return a.post.bandDevDb[bHarsh];
        case kIssueSibilance: return a.post.bandDevDb[bSibilance];
        case kIssueFoldCancel: return -a.post.foldStereoDb;
        case kIssueMonoCollapse: return -a.post.foldMonoDb;
        case kIssueLfeHot: return a.post.lfeVsMainsDb;
        case kIssueLfeHighs: return a.post.lfeHighDb;
        case kIssueDialogue: return -a.post.dialogueDb;
        case kIssueDc: return a.post.dcDb;
        case kIssueRumble: return a.post.bandDevDb[bRumble];
        case kIssueOvers: return a.post.truePeakDb;
        case kIssueBoom: return std::max (a.post.bandDevDb[bSub], a.post.bandDevDb[bBass]);
        default: return 0.0f;
    }
}

static void printVerdict (const Verdict& v)
{
    std::printf ("      -> %s", v.headline);
    for (int i = 0; i < v.n; ++i) std::printf (" | %s (sev %.1f%s%s)", v.issue[i].text, v.issue[i].severity, v.issue[i].hasFix ? ", fix: " : "", v.issue[i].hasFix ? v.issue[i].fix.label : "");
    std::printf ("\n");
}

static void doctorCase (const char* name, int nCh, Buf b, int kind, bool fixExpected = true)
{
    DoctorRun r (nCh);
    const size_t half = b[0].size() / 2;
    const Verdict v1 = r.play (b, 0, half);
    const Issue* is = r.find (kind);
    char w[110]; std::snprintf (w, sizeof w, "%s: '%s' found (severity)", name, kRules[kind].name);
    check (is != nullptr, w, is ? is->severity : 0.0, "listed");
    printVerdict (v1);
    if (! is) return;
    const float before = issueMeasure (r.a, kind);
    if (! is->hasFix) { check (! fixExpected, "  no automatic fix offered", 0, fixExpected ? "expected one" : "as designed"); return; }
    const Issue copy = *is;
    r.apply (copy);
    r.apply (copy); // idempotent: twice is the same as once
    const Verdict& v2 = r.play (b, half, b[0].size());
    const float after = issueMeasure (r.a, kind);
    std::snprintf (w, sizeof w, "  after '%s': measure %.1f -> %.1f, still listed", copy.fix.label, before, after);
    const bool better = (kind == kIssueDc || kind == kIssueOvers || kind == kIssueLfeHighs || kind == kIssueLfeHot) ? after < before - 3.0f : after < before - 1.0f;
    const Issue* still = r.find (kind);
    check (better && (still == nullptr || still->severity < 0.6f * copy.severity), w, still ? still->severity : 0.0, "better; severity (0 = gone)");
    printVerdict (v2);
}

static void testDoctor()
{
    std::printf ("Doctor: verdicts on synthetic problems, fixes reduce them\n");
    const double S = 24.0;
    // well balanced
    for (int nCh : { 2, 6, 8 })
    {
        DoctorRun r (nCh);
        Buf b = nCh == 2 ? stereoBed (S, -14.0, 41) : surroundBed (nCh, S, 41);
        const Verdict& v = r.play (b, 0, b[0].size());
        char w[80]; std::snprintf (w, sizeof w, "%d ch well-balanced bed: ALL CLEAR (level)", nCh);
        check (v.level == 0 && ! v.listening, w, v.level, "0");
        printVerdict (v);
        if (nCh == 6)
        {
            std::printf ("      bands dev:"); for (int k = 0; k < kNumBands; ++k) std::printf (" %+.1f", r.a.post.bandDevDb[k]);
            std::printf ("  dlg %+.1f lfe %+.1f lfeHi %.1f foldS %.1f foldM %.1f crest %.1f\n", r.a.post.dialogueDb, r.a.post.lfeVsMainsDb, r.a.post.lfeHighDb, r.a.post.foldStereoDb, r.a.post.foldMonoDb, r.a.post.crestDb);
        }
    }
    // flicker: the verdict must not change on a steady signal
    {
        DoctorRun r (2);
        Buf b = stereoBed (30.0, -14.0, 42);
        filterChannel (b[0], dsp::peaking (FS, 250, 1.0, 6.0)); filterChannel (b[1], dsp::peaking (FS, 250, 1.0, 6.0));
        int changes = 0, last = -1;
        const size_t step = (size_t) (0.1 * FS);
        for (size_t p = 0; p < b[0].size(); p += step)
        {
            r.play (b, p, std::min (b[0].size(), p + step));
            const int sig = r.vt.current().level * 100 + r.vt.current().n;
            if (p > 10 * FS && sig != last && last >= 0) ++changes;
            if (p > 10 * FS) last = sig;
        }
        check (changes == 0, "borderline mud (+6 dB bell): verdict changes after 10 s", changes, "0");
    }
    auto bell = [] (Buf b, double f, double q, double db) { for (auto& c : b) filterChannel (c, dsp::peaking (FS, f, q, db)); return b; };
    doctorCase ("muddy stereo", 2, bell (stereoBed (S, -14.0, 43), 250, 1.0, 10.0), kIssueMud);
    doctorCase ("harsh stereo", 2, bell (stereoBed (S, -14.0, 44), 3500, 1.2, 10.0), kIssueHarsh);
    doctorCase ("sibilant stereo", 2, bell (stereoBed (S, -14.0, 45), 7000, 2.0, 10.0), kIssueSibilance);
    {
        Buf b = stereoBed (S, -14.0, 46);
        for (auto& c : b) for (auto& x : c) x += 0.02f;
        doctorCase ("DC offset (+0.02)", 2, b, kIssueDc);
    }
    {
        Buf b = stereoBed (S, -14.0, 47);
        Pink rr (99); dsp::BQ lp = dsp::lowpass (FS, 28, 0.7071), hp = dsp::highpass (FS, 12, 0.7071); dsp::BQS s0, s1, s2;
        for (size_t i = 0; i < b[0].size(); ++i) { const float r = (float) (s2.tick (lp, s1.tick (lp, s0.tick (hp, rr.next()))) * 2.0); b[0][i] += r; b[1][i] += r; }
        doctorCase ("rumble", 2, b, kIssueRumble);
    }
    {
        Buf b = stereoBed (S, -14.0, 48);
        for (auto& c : b) for (auto& x : c) { x *= 5.0f; x = std::max (-0.5f, std::min (0.5f, x)); }
        DoctorRun r (2);
        r.play (b, 0, b[0].size());
        const Issue* is = r.find (kIssueInputClipped);
        check (is != nullptr && is->level == 2, "clipped input: 'Input clipped' is a problem (flat tops/s)", r.a.pre.flatTopsPerSec, "listed, level 2");
        printVerdict (r.vt.current());
    }
    {
        Buf b = stereoBed (S, -6.0, 49); // hot: true-peak overs
        for (auto& c : b) for (auto& x : c) x *= 1.6f;
        doctorCase ("overs (peaks over 0 dBTP)", 2, b, kIssueOvers);
    }
    {
        Buf b = surroundBed (6, S, 50);
        for (size_t i = 0; i < b[0].size(); ++i) { b[4][i] = -b[0][i]; b[5][i] = -b[1][i]; }
        doctorCase ("5.1 anti-phase surrounds", 6, b, kIssueFoldCancel);
    }
    {
        Buf b = surroundBed (8, S, 51);
        for (size_t i = 0; i < b[0].size(); ++i) { b[6][i] = -0.9f * b[0][i]; b[7][i] = -0.9f * b[1][i]; }
        doctorCase ("7.1 anti-phase rears", 8, b, kIssueFoldCancel);
    }
    {
        Buf b = stereoBed (S, -14.0, 52);
        dsp::BQ lp = dsp::lowpass (FS, 90, 0.7071);
        // bass in anti-phase between L and R
        Balanced bs (77); dsp::BQS q1, q2;
        for (size_t i = 0; i < b[0].size(); ++i) { const float x = (float) (q2.tick (lp, q1.tick (lp, bs.next())) * 2.5 * 0.2); b[0][i] = 0.3f * b[0][i] + x; b[1][i] = 0.3f * b[1][i] - x; }
        doctorCase ("stereo bass in anti-phase", 2, b, kIssueMonoCollapse);
    }
    doctorCase ("5.1 hot LFE", 6, surroundBed (6, S, 53, -6.0, -10.0), kIssueLfeHot);
    {
        Buf b = surroundBed (6, S, 54);
        Pink wn (5); for (size_t i = 0; i < b[0].size(); ++i) b[3][i] = (float) (wn.next() * 0.05);
        doctorCase ("5.1 full-range LFE", 6, b, kIssueLfeHighs);
    }
    doctorCase ("5.1 buried centre", 6, surroundBed (6, S, 55, -16.0), kIssueDialogue);
}

static void testAuto()
{
    std::printf ("Auto doctor: off by default changes nothing; on, bounded steps\n");
    float pv[kNumParams]; defaults (pv);
    check (pv[pAuto] == 0.0f, "auto is off by default", pv[pAuto], "0");
    DoctorRun r (2);
    Buf b = stereoBed (60.0, -14.0, 61);
    for (auto& c : b) filterChannel (c, dsp::peaking (FS, 250, 1.0, 10.0));
    const size_t step = (size_t) (0.1 * FS);
    float worstStep = 0.0f; int steps = 0;
    for (size_t p = 0, k = 0; p < b[0].size(); p += step, ++k)
    {
        r.play (b, p, std::min (b[0].size(), p + step));
        if (k % 60 == 59)
        {
            ParamChange ch[12]; int kind = -1;
            const int n = autoStep (r.vt.current(), r.pv, ch, 12, &kind);
            for (int i = 0; i < n; ++i)
            {
                if (kParams[ch[i].param].unit[0] == 'd') worstStep = std::max (worstStep, std::fabs (ch[i].value - r.pv[ch[i].param]));
                r.pv[ch[i].param] = ch[i].value;
            }
            if (n > 0) ++steps;
        }
    }
    check (worstStep <= 1.0f && steps > 0, "auto: largest EQ step (dB)", worstStep, "<= 1, and it acted");
    check (r.pv[gp (gFront, gfB1Db)] >= -6.0f, "auto: front low-mid bell stays within the doctor's -6 dB", r.pv[gp (gFront, gfB1Db)], ">= -6");
    check (r.a.post.bandDevDb[bMud] < 4.0f, "auto: mud after 60 s (dB over)", r.a.post.bandDevDb[bMud], "< 4");
}

// ---- doctor 2: contexts, reference, the four new rules, fix checking -------------------------
static void applyChecked (DoctorRun& r, const Issue& is, bool fromAuto = false)
{
    ParamChange rv[12];
    for (int k = 0; k < is.fix.n; ++k) { rv[k].param = is.fix.ch[k].param; rv[k].value = r.pv[is.fix.ch[k].param]; }
    for (int k = 0; k < is.fix.n; ++k) r.pv[is.fix.ch[k].param] = is.fix.ch[k].value;
    r.vt.fixApplied (is.kind, is.amount, rv, is.fix.n, fromAuto);
}

static void testDoctor2()
{
    std::printf ("Doctor 2: contexts, reference, new rules, fix checking\n");
    const double S = 20.0;
    // --- contexts move the curve; only the shape counts
    {
        Buf b = stereoBed (S, -14.0, 61);
        Analysis aMix, aDlg, aFilm;
        for (int pass = 0; pass < 3; ++pass)
        {
            DoctorRun r (2); Buf c = b;
            r.pv[pContext] = pass == 0 ? kCtxMix : (pass == 1 ? kCtxDialogue : kCtxFilm);
            r.play (c, 0, c[0].size());
            (pass == 0 ? aMix : (pass == 1 ? aDlg : aFilm)) = r.a;
        }
        auto shapeErr = [&] (const Analysis& x, int ctx)
        {
            double mean = 0, worst = 0; float d[kNumBands];
            for (int k = 0; k < kNumBands; ++k) { d[k] = (x.post.bandDevDb[k] - aMix.post.bandDevDb[k]) + (kContextCurve[ctx][k] - kContextCurve[kCtxMix][k]); mean += d[k] / kNumBands; }
            for (int k = 0; k < kNumBands; ++k) worst = std::max (worst, (double) std::fabs (d[k] - mean));
            return worst;
        };
        check (shapeErr (aDlg, kCtxDialogue) < 0.4, "Dialogue context: deviations shift by the curve difference (dB)", shapeErr (aDlg, kCtxDialogue), "< 0.4");
        check (shapeErr (aFilm, kCtxFilm) < 0.4, "Film context: deviations shift by the curve difference (dB)", shapeErr (aFilm, kCtxFilm), "< 0.4");
        check (std::fabs (aDlg.post.target[0] - kContextCurve[kCtxDialogue][0]) < 1e-4 && std::fabs (aFilm.post.target[9] - kContextCurve[kCtxFilm][9]) < 1e-4, "the analysis reports the curve it used", aDlg.post.target[0], "= context curve");
    }
    // --- a reference curve replaces the target (measured from a track: here the Film curve)
    {
        Buf b = stereoBed (S, -14.0, 62);
        DoctorRun r1 (2), r2 (2); Buf c1 = b, c2 = b;
        r1.pv[pContext] = kCtxFilm; r1.play (c1, 0, c1[0].size());
        r2.pv[pContext] = kCtxReference; r2.d->setReference (kContextCurve[kCtxFilm]); r2.play (c2, 0, c2[0].size());
        double worst = 0; for (int k = 0; k < kNumBands; ++k) worst = std::max (worst, (double) std::fabs (r1.a.post.bandDevDb[k] - r2.a.post.bandDevDb[k]));
        check (worst < 0.05, "Reference = the measured curve gives the same deviations as that curve (dB)", worst, "< 0.05");
        // and a reference measured from the input itself makes that input read flat
        DoctorRun r3 (2); Buf c3 = b;
        r3.play (c3, 0, c3[0].size());
        float ref[kNumBands]; for (int k = 0; k < kNumBands; ++k) ref[k] = r3.a.pre.bandDb[k];
        DoctorRun r4 (2); Buf c4 = b;
        r4.pv[pContext] = kCtxReference; r4.d->setReference (ref); r4.play (c4, 0, c4[0].size());
        double w2 = 0; for (int k = 0; k < kNumBands; ++k) w2 = std::max (w2, (double) std::fabs (r4.a.pre.bandDevDb[k]));
        check (w2 < 0.3, "a reference measured from the input reads flat (dB)", w2, "< 0.3");
    }
    // --- context strictness: a mildly muddy mix is a look in Mix and quiet in Film (tonal scale 1.2)
    {
        Buf b = stereoBed (S, -14.0, 63);
        const dsp::BQ bell = dsp::peaking (FS, 250, 1.0, 10.0);
        filterChannel (b[0], bell); filterChannel (b[1], bell);
        int lv[2] = {};
        for (int pass = 0; pass < 2; ++pass)
        {
            DoctorRun r (2); Buf c = b; r.pv[pContext] = pass == 0 ? kCtxMix : kCtxFilm;
            r.play (c, 0, c[0].size());
            const Issue* is = r.find (kIssueMud); lv[pass] = is ? is->level : 0;
            std::printf ("      %s: Mud measure %.1f -> level %d\n", pass == 0 ? "Mix" : "Film", r.a.post.bandDevDb[bMud], lv[pass]);
        }
        check (lv[0] == 1 && lv[1] == 0, "same 10 dB mud (4.4 over): a look in Mix, quiet in Film (level Mix, Film)", lv[0] * 10 + lv[1], "10");
    }
    // --- stereo imbalance, surround imbalance
    {
        Buf b = stereoBed (S, -14.0, 64);
        for (auto& x : b[1]) x *= 0.5f;   // right 6 dB down
        DoctorRun r (2); r.play (b, 0, b[0].size());
        const Issue* is = r.find (kIssueImbalance);
        check (is != nullptr && is->level == 2, "R 6 dB under L: Stereo imbalance is a problem", is ? is->amount : 0.0, ">= 3 dB");
        if (is) std::printf ("      %s\n", is->text);
        Buf g = stereoBed (S, -14.0, 65); DoctorRun r2 (2); r2.play (g, 0, g[0].size());
        check (r2.find (kIssueImbalance) == nullptr, "balanced bed: no imbalance line", 0, "none");
        Buf s6 = surroundBed (6, S, 66);
        for (auto& x : s6[5]) x *= 0.25f;   // Rs 12 dB down
        DoctorRun r3 (6); r3.play (s6, 0, s6[0].size());
        const Issue* si = r3.find (kIssueSurImbalance);
        check (si != nullptr, "Rs 12 dB under Ls: Surround imbalance listed", si ? si->amount : 0.0, "listed");
        Buf s8 = surroundBed (6, S, 67); DoctorRun r4 (6); r4.play (s8, 0, s8[0].size());
        check (r4.find (kIssueSurImbalance) == nullptr, "balanced 5.1 bed: no surround imbalance", 0, "none");
    }
    // --- pumping: a 2 Hz level swing through a hard glue compressor
    {
        Buf b = stereoBed (S, -14.0, 68);
        for (size_t i = 0; i < b[0].size(); ++i)
        {
            const double ph = std::fmod ((double) i / FS * 2.0, 1.0);
            const float g = (float) (ph < 0.15 ? 1.0 : 0.25);   // a hit on each beat, then the bed
            b[0][i] *= g; b[1][i] *= g;
        }
        DoctorRun r (2); r.pv[pGlueRatio] = 8.0f; r.pv[pGlueThresh] = -30.0f; r.pv[pGlueAttack] = 1.0f; r.pv[pGlueRelease] = 60.0f;
        r.play (b, 0, b[0].size());
        const Issue* is = r.find (kIssuePumping);
        check (is != nullptr, "fast release on a rhythmic bed: Pumping listed", is ? is->amount : 0.0, "listed");
        if (is) { std::printf ("      %s | fix %s\n", is->text, is->hasFix ? is->fix.label : "none"); check (is->hasFix, "  and it offers slower glue", 0, "fix"); }
        DoctorRun r2 (2); Buf g = stereoBed (S, -14.0, 69); r2.pv[pGlueRatio] = 2.0f; r2.pv[pGlueThresh] = -20.0f;
        r2.play (g, 0, g[0].size());
        check (r2.find (kIssuePumping) == nullptr, "steady bed with gentle glue: no pumping", 0, "none");
    }
    // --- loudness jumps: a lasting step is flagged, a decaying hit is not
    {
        Buf b = stereoBed (30.0, -14.0, 70);
        for (size_t i = 0; i < b[0].size(); ++i) if (i < (size_t) (12 * FS)) { b[0][i] *= 0.06f; b[1][i] *= 0.06f; }   // 24 dB lower for 12 s
        DoctorRun r (2); r.play (b, 0, b[0].size());
        const Issue* is = r.find (kIssueJumps);
        check (is != nullptr, "a 24 dB step that holds: Loudness jumps listed", is ? is->amount : 0.0, "listed");
        if (is) std::printf ("      %s\n", is->text);
        Buf h = stereoBed (30.0, -14.0, 71);
        for (size_t i = 0; i < h[0].size(); ++i)
        {
            const double t = (double) i / FS, e = t < 10.0 ? 0.01 : std::exp (-(t - 10.0) / 0.5);
            const float g = (float) std::max (0.01, e);
            h[0][i] *= g; h[1][i] *= g;
        }
        DoctorRun r2 (2); r2.play (h, 0, h[0].size());
        check (r2.find (kIssueJumps) == nullptr, "a loud hit that decays: no Loudness jumps", 0, "none");
    }
    // --- fix checking
    {
        Buf base = stereoBed (40.0, -14.0, 72);
        const dsp::BQ bell = dsp::peaking (FS, 250, 1.0, 10.0);
        filterChannel (base[0], bell); filterChannel (base[1], bell);
        // (a) a fix that works
        {
            DoctorRun r (2); Buf b = base;
            r.play (b, 0, (size_t) (12 * FS));
            const Issue* is = r.find (kIssueMud);
            check (is != nullptr && is->hasFix, "mud found, with a fix", is ? is->amount : 0.0, "fix");
            if (is)
            {
                const Issue copy = *is; applyChecked (r, copy);
                check (r.vt.current().outcome.pending || r.vt.verifying(), "after the fix the doctor is checking it", 0, "pending");
                r.play (b, (size_t) (12 * FS), (size_t) (30 * FS));
                const Outcome& o = r.vt.current().outcome;
                std::printf ("      %s\n", o.text);
                check (o.state == 1 || o.state == 2, "the checked result is fixed or better (state)", o.state, "1 or 2");
                check (o.nRevert > 0 && o.hasBand, "it keeps the old values and the before-spectrum", o.nRevert, "> 0");
            }
        }
        // (b) a fix that did nothing is reported and not offered again
        {
            DoctorRun r (2); Buf b = base;
            r.play (b, 0, (size_t) (12 * FS));
            const Issue* is = r.find (kIssueMud);
            if (is)
            {
                Issue copy = *is; ParamChange none[1] = { { gp (gFront, gfB1Db), 0.0f } };
                r.vt.fixApplied (copy.kind, copy.amount, none, 1, false);   // pretend: nothing was changed
                r.play (b, (size_t) (12 * FS), (size_t) (30 * FS));
                const Outcome& o = r.vt.current().outcome;
                std::printf ("      %s\n", o.text);
                check (o.state == 3, "a fix that changed nothing: reported as unchanged (state)", o.state, "3");
                const Issue* again = r.find (kIssueMud);
                check (again != nullptr && ! again->hasFix, "  and its fix button is withdrawn", 0, "no fix");
            }
        }
        // (c) a fix that creates a new problem: boost the bass while 'fixing' mud
        {
            DoctorRun r (2); Buf b = base;
            r.play (b, 0, (size_t) (12 * FS));
            const Issue* is = r.find (kIssueMud);
            if (is)
            {
                Issue copy = *is;
                applyChecked (r, copy);
                for (int g : { gFront }) { r.pv[gp (g, gfLowDb)] = 11.0f; r.pv[gp (g, gfLowHz)] = 120.0f; }   // the side effect
                r.play (b, (size_t) (12 * FS), (size_t) (32 * FS));
                const Outcome& o = r.vt.current().outcome;
                std::printf ("      %s\n", o.text);
                check (o.state == 4 || o.state == 5, "a fix with a side effect: reported (state 4 or 5)", o.state, "4 or 5");
            }
        }
    }
}

int main()
{
    testTable();
    testTransparencyAndLatency();
    testBypass();
    testPresetsAllLayouts();
    testRates();
    testCpu();
    testMacros();
    testSpecMaster();
    testDoctor();
    testDoctor2();
    testAuto();
    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL PASSED" : "FAILURES", failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
