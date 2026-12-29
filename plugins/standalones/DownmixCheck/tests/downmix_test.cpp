// Offline test of the Downmix Check engine (no JUCE):
//   g++ -std=c++17 -O2 -I plugins/standalones/DownmixCheck/Source plugins/standalones/DownmixCheck/tests/downmix_test.cpp -o downmix_test && ./downmix_test
// Checks: exact fold math for every listen mode and coefficient set, latency equal in all
// modes, centre -3 dB, phaseCollapse / lfeLost / analysis numbers, LFE ceiling never exceeded,
// LR4 crossover sums flat, click-free switching of every parameter, silence (no NaN),
// determinism, in-place and odd block sizes, at 44.1 / 48 / 96 kHz, plus CPU.
#include "DownmixDsp.h"
#include <chrono>
#include <complex>
#include <cstdio>
#include <functional>
#include <memory>
#include <vector>

using namespace dmx;
static int failures = 0;
#define CHECK(cond, ...) do { if (! (cond)) { ++failures; std::printf ("  FAIL: " __VA_ARGS__); std::printf ("\n"); } } while (0)

struct Lcg { uint32_t s; explicit Lcg (uint32_t seed) : s (seed) {} float bip() { s = s * 1664525u + 1013904223u; return (float) ((s >> 8) * (1.0 / 8388608.0) - 1.0); } };
using Gen = std::function<float (long t, int c)>;
struct Buf { std::vector<float> ch[kNumCh]; long n = 0; void init (long len) { n = len; for (auto& v : ch) v.assign ((size_t) len, 0.0f); } };

static void fill (Buf& b, long len, const Gen& g) { b.init (len); for (long t = 0; t < len; ++t) for (int c = 0; c < kNumCh; ++c) b.ch[c][(size_t) t] = g (t, c); }

// Render with blocks; optional per-block callback to change params.
static void render (Engine& e, const Buf& in, Buf& out, int block = 512, std::function<void (long)> perBlock = nullptr, bool inPlace = false, Lcg* rndBlocks = nullptr)
{
    out.init (in.n);
    if (inPlace) for (int c = 0; c < kNumCh; ++c) out.ch[c] = in.ch[c];
    long t = 0;
    while (t < in.n)
    {
        int len = rndBlocks ? 1 + (int) ((rndBlocks->bip() * 0.5f + 0.5f) * 699) : block;
        len = (int) std::min<long> (len, in.n - t);
        if (perBlock) perBlock (t);
        const float* ip[kNumCh]; float* op[kNumCh];
        for (int c = 0; c < kNumCh; ++c) { op[c] = out.ch[c].data() + t; ip[c] = inPlace ? op[c] : in.ch[c].data() + t; }
        e.process (ip, op, len);
        t += len;
    }
}

static Params base() { Params p; p.lfeCeilingDb = 0.0f; return p; }
static Gen noise (uint32_t seed, float amp)
{
    return [=] (long t, int c) {
        uint32_t h = (uint32_t) t * 2654435761u ^ (uint32_t) (c + 1) * 2246822519u ^ seed * 3266489917u;
        h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; h ^= h >> 16;
        return amp * (float) ((h >> 8) * (1.0 / 8388608.0) - 1.0);
    };
}

static void testFoldExact (double sr)
{
    Engine e; e.prepare (sr);
    const int L = e.getLatencySamples();
    Buf in; fill (in, (long) (0.3 * sr), noise (11, 0.1f));
    struct Set { int id; float c, s, r; } sets[] = { { coefItu, 0.70710678f, 0.70710678f, 0.70710678f },
        { coefLoudSurrounds, 0.70710678f, std::pow (10.f, -1.5f / 20), std::pow (10.f, -1.5f / 20) },
        { coefDolbyStyle, 0.70710678f, 0.5f, 0.70710678f },
        { coefCustom, std::pow (10.f, -4.5f / 20), std::pow (10.f, -2.f / 20), std::pow (10.f, -7.f / 20) } };
    double worst = 0;
    for (auto& st : sets)
        for (int lfeOn = 0; lfeOn < 2; ++lfeOn)
            for (int m = 0; m < kNumModes; ++m)
            {
                Params p = base(); p.listenMode = m; p.coefSet = st.id; p.customCentreDb = -4.5f; p.customSideDb = -2; p.customRearDb = -7;
                p.foldLfe = lfeOn; p.lfeFoldDb = 3.0f;
                const float cl = lfeOn ? std::pow (10.f, 3.f / 20) : 0.f;
                e.reset(); e.setParams (p);
                Buf out; render (e, in, out);
                double err = 0;
                for (long t = 0; t < in.n; ++t)
                {
                    float x[kNumCh] = {};
                    if (t >= L) for (int c = 0; c < kNumCh; ++c) x[c] = in.ch[c][(size_t) (t - L)];
                    float ex[kNumCh] = {};
                    const float ls5 = x[4] + st.r * x[6], rs5 = x[5] + st.r * x[7];
                    const float lo = x[0] + st.c * x[2] + st.s * ls5 + cl * x[3], ro = x[1] + st.c * x[2] + st.s * rs5 + cl * x[3];
                    if (m == 0) for (int c = 0; c < kNumCh; ++c) ex[c] = x[c];
                    if (m == 1) { ex[0] = x[0]; ex[1] = x[1]; ex[2] = x[2]; ex[3] = x[3]; ex[4] = ls5; ex[5] = rs5; }
                    if (m == 2) { ex[0] = lo; ex[1] = ro; }
                    if (m == 3) ex[0] = ex[1] = 0.5f * (lo + ro);
                    if (m == 4) { ex[0] = x[0] + st.c * x[2] + cl * x[3]; ex[1] = x[1] + st.c * x[2] + cl * x[3]; ex[4] = ls5; ex[5] = rs5; }
                    for (int c = 0; c < kNumCh; ++c) err = std::max (err, (double) std::fabs (out.ch[c][(size_t) t] - ex[c]));
                }
                worst = std::max (worst, err);
                CHECK (err < 2e-6, "fold exact sr=%g set=%d mode=%d lfe=%d err=%g", sr, st.id, m, lfeOn, err);
            }
    std::printf ("  fold math vs formulas (4 sets x 5 modes x foldLfe): max err %.2e, latency %d smp\n", worst, L);

    // normalise: stereo ITU fold scaled by 1/(1+c+s(1+r))
    Params p = base(); p.listenMode = listenStereo; p.normalise = 1;
    e.reset(); e.setParams (p);
    Buf out; render (e, in, out);
    const float k = 1.0f / (1 + 0.70710678f + 0.70710678f * 1.70710678f);
    double err = 0;
    for (long t = L; t < in.n; ++t)
    {
        auto X = [&] (int c) { return in.ch[c][(size_t) (t - L)]; };
        const float lo = X (0) + 0.70710678f * X (2) + 0.70710678f * (X (4) + 0.70710678f * X (6));
        err = std::max (err, (double) std::fabs (out.ch[0][(size_t) t] - k * lo));
    }
    CHECK (err < 2e-6, "normalise err %g", err);
}

static double peakAfter (const std::vector<float>& v, long from) { double p = 0; for (size_t i = (size_t) from; i < v.size(); ++i) p = std::max (p, (double) std::fabs (v[i])); return p; }

static void testCentreAndAnalysis (double sr)
{
    Engine e; e.prepare (sr);
    Buf in, out;
    fill (in, (long) sr, [&] (long t, int c) { return c == chC ? 0.5f * (float) std::sin (2 * M_PI * 1000 * t / sr) : 0.0f; });
    for (int m : { listenStereo, listenMono })
    {
        Params p = base(); p.listenMode = m; e.reset(); e.setParams (p); render (e, in, out);
        const double dbL = 20 * std::log10 (peakAfter (out.ch[0], (long) (0.1 * sr)) / 0.5), dbR = 20 * std::log10 (peakAfter (out.ch[1], (long) (0.1 * sr)) / 0.5);
        CHECK (std::fabs (dbL + 3.0103) < 0.01 && std::fabs (dbR + 3.0103) < 0.01, "centre mode %d: %.3f / %.3f dB", m, dbL, dbR);
        if (sr == 48000) std::printf ("  centre-only, mode %d: L %.3f dB, R %.3f dB\n", m, dbL, dbR);
    }

    // out-of-phase Ls vs Rs -> phaseCollapse in mono (analysis covers all modes whatever is heard)
    fill (in, (long) sr, [&] (long t, int c) { const float s = 0.3f * (float) std::sin (2 * M_PI * 300 * t / sr); return c == chLs ? s : (c == chRs ? -s : 0.0f); });
    {
        Params p = base(); e.reset(); e.setParams (p); render (e, in, out);
        const Analysis a = e.analysis();
        const auto& mo = a.mode[listenMono];
        CHECK ((mo.flags & flagPhaseCollapse) && (mo.disappearMask == ((1u << chLs) | (1u << chRs))), "mono phaseCollapse flags=%u mask=%u", mo.flags, mo.disappearMask);
        CHECK (! (a.mode[listen71].flags & flagPhaseCollapse) && a.mode[listen71].disappearMask == 0, "7.1 must not flag (flags %u)", a.mode[listen71].flags);
        CHECK (mo.levelLossDb < -60, "mono loss %.1f", mo.levelLossDb);
        if (sr == 48000) std::printf ("  Ls=-Rs: mono flags=%u mask=0x%02x loss %.1f dB | stereo flags=%u corr %.2f | 7.1 flags=%u\n",
                                      mo.flags, mo.disappearMask, mo.levelLossDb, a.mode[2].flags, a.mode[2].correlation, a.mode[0].flags);
    }

    // LFE-only -> lfeLost in stereo/mono, not in 7.1/5.1, not when folded
    fill (in, (long) sr, [&] (long t, int c) { return c == chLFE ? 0.3f * (float) std::sin (2 * M_PI * 50 * t / sr) : 0.0f; });
    for (int fold = 0; fold < 2; ++fold)
    {
        Params p = base(); p.listenMode = listenStereo; p.foldLfe = fold; e.reset(); e.setParams (p); render (e, in, out);
        const Analysis a = e.analysis();
        const bool st = a.mode[2].flags & flagLfeLost, mn = a.mode[3].flags & flagLfeLost, s71 = a.mode[0].flags & flagLfeLost, s51 = a.mode[1].flags & flagLfeLost;
        CHECK (st == ! fold && mn == ! fold && ! s71 && ! s51, "lfeLost fold=%d: st %d mono %d 71 %d 51 %d", fold, st, mn, s71, s51);
        if (sr == 48000) std::printf ("  LFE-only foldLfe=%d: lfeLost stereo %d mono %d 7.1 %d 5.1 %d (LFE %.1f dB RMS)\n", fold, st, mn, s71, s51, a.lfeRmsDb);
    }

    // independent equal noise on all mains: ITU stereo loss = 10log10(4.5/7) = -1.92 dB, corr ~ +0.55 (C shared), mono collapse
    fill (in, (long) (2 * sr), noise (5, 0.1f));
    {
        Params p = base(); e.reset(); e.setParams (p); render (e, in, out);
        const Analysis a = e.analysis();
        const double expL = 10 * std::log10 (4.5 / 7.0);
        // Lo.Ro covariance = 0.5 P (centre), each 2.25 P -> corr 0.2222; collapse: (2.25+2.25+1)/4 / 2.25 -> -2.14 dB
        const double expCorr = 0.5 / 2.25, expColl = 10 * std::log10 ((4.5 + 1.0) / 4.0 / 2.25);
        CHECK (std::fabs (a.mode[2].levelLossDb - expL) < 0.4, "stereo loss %.2f vs %.2f", a.mode[2].levelLossDb, expL);
        CHECK (std::fabs (a.mode[2].correlation - expCorr) < 0.08, "stereo corr %.3f vs %.3f", a.mode[2].correlation, expCorr);
        CHECK (std::fabs (a.mode[2].monoCollapseDb - expColl) < 0.4, "collapse %.2f vs %.2f", a.mode[2].monoCollapseDb, expColl);
        CHECK (std::fabs (a.mode[0].levelLossDb) < 0.05, "7.1 loss %.3f", a.mode[0].levelLossDb);
        CHECK (a.mode[2].flags == flagLfeLost && a.mode[3].flags == flagLfeLost && a.mode[0].flags == 0, "noise flags st %u mono %u", a.mode[2].flags, a.mode[3].flags);
        bool metersOk = true;
        for (int c = 0; c < kNumCh; ++c) metersOk &= std::fabs (a.inRmsDb[c] - 20 * std::log10 (0.1 / std::sqrt (3.0))) < 0.6 && a.inPeakDb[c] > -21 && a.inPeakDb[c] <= -19.99;
        CHECK (metersOk, "input meters");
        if (sr == 48000)
            std::printf ("  noise: loss 7.1 %.2f / 5.1 %.2f / st %.2f (exp %.2f) / mono %.2f dB, st corr %.3f (exp %.3f), collapse %.2f (exp %.2f), inRms %.2f inPk %.2f\n",
                         a.mode[0].levelLossDb, a.mode[1].levelLossDb, a.mode[2].levelLossDb, expL, a.mode[3].levelLossDb, a.mode[2].correlation, expCorr, a.mode[2].monoCollapseDb, expColl, a.inRmsDb[0], a.inPeakDb[0]);
    }
    // clip risk: loud correlated content, stereo fold peaks > 0 dBFS
    fill (in, (long) sr, [&] (long t, int c) { return c == chLFE ? 0.0f : 0.6f * (float) std::sin (2 * M_PI * 200 * t / sr); });
    {
        Params p = base(); e.reset(); e.setParams (p); render (e, in, out);
        const Analysis a = e.analysis();
        CHECK ((a.mode[2].flags & flagClipRisk) && ! (a.mode[0].flags & flagClipRisk), "clipRisk st %u 71 %u", a.mode[2].flags, a.mode[0].flags);
        CHECK (a.mode[2].clipPeakDb > 0.0f && std::fabs (a.mode[2].clipPeakDb - a.mode[2].foldPeakDb) < 0.1f, "clip peak %.2f fold %.2f", a.mode[2].clipPeakDb, a.mode[2].foldPeakDb);
    }
    // 1.16.4: the clip warning is about the sound as it leaves the plugin, so it agrees with the output's own peak for every mode, Normalise and Trim
    for (int set : { coefItu, coefLoudSurrounds, coefDolbyStyle, coefLtRt })
        for (int mode = 0; mode < kNumModes; ++mode)
            for (int norm : { 0, 1 })
                for (float trim : { -12.0f, -3.0f, 0.0f, 12.0f })
                {
                    Params p = base(); p.coefSet = set; p.listenMode = mode; p.normalise = norm; p.outputTrimDb = trim;
                    e.reset(); e.setParams (p); render (e, in, out);
                    float pk = 0.0f; for (auto& v : out.ch) for (size_t t = v.size() / 2; t < v.size(); ++t) pk = std::max (pk, std::fabs (v[t]));   // (the matrix rings a little higher as it starts)
                    const ModeAnalysis& m = e.analysis().mode[mode];
                    CHECK (((m.flags & flagClipRisk) != 0) == (pk > kClipAt), "set %d mode %d norm %d trim %.0f: flag %u, output peak %.3f", set, mode, norm, trim, m.flags & flagClipRisk, pk);
                    CHECK (! (m.flags & flagClipRisk) || std::fabs (m.clipPeakDb - 20.0f * std::log10 (pk)) < 0.1f, "clip peak %.2f, output %.2f dB", m.clipPeakDb, 20.0f * std::log10 (pk));
                }
    {   // full scale on every channel with Normalise: exactly 0 dBFS at the output is no clip; turning Normalise on clears the warning within its one-second hold
        Params p = base(); p.listenMode = listenStereo;
        Buf full; fill (full, (long) (1.5 * sr), [&] (long t, int) { return std::sin (2 * M_PI * 200 * t / sr) >= 0 ? 1.0f : -1.0f; });
        e.reset(); e.setParams (p); render (e, full, out);
        CHECK (e.analysis().mode[2].flags & flagClipRisk, "full scale without Normalise clips");
        p.normalise = 1; e.setParams (p); render (e, full, out);
        CHECK (! (e.analysis().mode[2].flags & flagClipRisk), "still flagged with Normalise on (%.4f dB)", e.analysis().mode[2].outPeakDb);
    }
}

static void testCeiling (double sr)
{
    Engine e; e.prepare (sr);
    Lcg r (99);
    Buf in, out;
    fill (in, (long) (3 * sr), [&] (long t, int c) {
        if (c != chLFE && c != chL) return 0.0f;
        const double tt = t / sr;
        float v = (float) (2.0 * std::sin (2 * M_PI * 45 * tt) * (std::fmod (tt, 0.5) < 0.25 ? 1.0 : 0.1));
        if (r.bip() > 0.995f) v += 3.0f * r.bip();  // random spikes up to ~ +14 dBFS
        return c == chL ? 0.8f * v : v;
    });
    double worstOver = -100; double maxGr = 0;
    for (float ceilDb : { 0.0f, -3.0f, -6.0f, -12.0f })
        for (int cfg = 0; cfg < 3; ++cfg)
        {
            Params p = base(); p.lfeCeilingDb = ceilDb; p.bassMode = cfg >= 1; p.lfeLowpass = cfg == 2;
            e.reset(); e.setParams (p);
            const uint32_t hits0 = e.limiterSafetyClampHits();
            render (e, in, out);
            const double pk = peakAfter (out.ch[chLFE], 0), cl = std::pow (10.0, ceilDb / 20.0);
            worstOver = std::max (worstOver, 20 * std::log10 (pk / cl));
            CHECK (pk <= cl * (1 + 1e-6), "ceiling %.0f cfg %d: peak %.6f > %.6f", ceilDb, cfg, pk, cl);
            CHECK (e.limiterSafetyClampHits() == hits0, "safety clamp used %u times", e.limiterSafetyClampHits() - hits0);
            maxGr = std::max (maxGr, (double) e.analysis().lfeGainReductionDb);
        }
    // ceiling glide while limiting
    {
        Params p = base(); p.lfeCeilingDb = 0; e.reset(); e.setParams (p);
        int k = 0;
        render (e, in, out, 512, [&] (long) { p.lfeCeilingDb = -(float) ((k++ * 7) % 24); e.setParams (p); });
        CHECK (peakAfter (out.ch[chLFE], 0) <= 1.0 + 1e-6, "glide peak");
    }
    std::printf ("  LFE ceiling @%gk: peak vs ceiling worst %.4f dB (safety clamp unused), GR seen up to %.1f dB\n", sr / 1000, worstOver, maxGr);
}

static void testCrossover (double sr)
{
    double worst = 0, worstLfe = 0;
    for (float fx : { 60.0f, 80.0f, 120.0f })
    {
        Engine e; e.prepare (sr);
        Params p = base(); p.bassMode = bassSpeakers; p.xoverHz = fx; e.setParams (p);
        const long n = (long) (sr * 1.0);
        Buf in, out; fill (in, n, [&] (long t, int c) { return (c == chL && t == 100) ? 1.0f : 0.0f; });
        render (e, in, out);
        auto mag = [&] (const std::vector<float>& a, const std::vector<float>* b, double scaleB, double f) {
            std::complex<double> s = 0;
            for (long t = 0; t < n; ++t) { double v = a[(size_t) t] + (b ? scaleB * (*b)[(size_t) t] : 0.0); if (v != 0) s += v * std::polar (1.0, -2 * M_PI * f * t / sr); }
            return 20 * std::log10 (std::abs (s));
        };
        for (double f = 20; f < sr * 0.45; f *= 1.25)
            worst = std::max (worst, std::fabs (mag (out.ch[chL], &out.ch[chLFE], 1.0 / kBassToLfeGain, f)));
        const double hiAtX = mag (out.ch[chL], nullptr, 0, fx), loAtX = mag (out.ch[chLFE], nullptr, 0, fx) - 20 * std::log10 (kBassToLfeGain);
        CHECK (std::fabs (hiAtX + 6.02) < 0.1 && std::fabs (loAtX + 6.02) < 0.1, "LR4 -6 dB points %g Hz: hi %.2f lo %.2f", fx, hiAtX, loAtX);
        const double hi1k = mag (out.ch[chL], nullptr, 0, 1000), lo1k = mag (out.ch[chLFE], nullptr, 0, 1000) - 20 * std::log10 (kBassToLfeGain);
        CHECK (std::fabs (hi1k) < 0.05 && lo1k < -40, "LR4 at 1k: hi %.3f lo %.1f", hi1k, lo1k);
    }
    // LFE low-pass 120 Hz
    {
        Engine e; e.prepare (sr);
        Params p = base(); p.lfeLowpass = 1; e.setParams (p);
        const long n = (long) sr;
        Buf in, out; fill (in, n, [&] (long t, int c) { return (c == chLFE && t == 100) ? 1.0f : 0.0f; });
        render (e, in, out);
        auto mag = [&] (double f) { std::complex<double> s = 0; for (long t = 0; t < n; ++t) if (out.ch[chLFE][(size_t) t] != 0) s += (double) out.ch[chLFE][(size_t) t] * std::polar (1.0, -2 * M_PI * f * t / sr); return 20 * std::log10 (std::abs (s)); };
        worstLfe = mag (480);
        CHECK (std::fabs (mag (120) + 6.02) < 0.1 && std::fabs (mag (30)) < 0.1 && mag (480) < -45, "LFE LPF: 30 %.2f 120 %.2f 480 %.1f", mag (30), mag (120), mag (480));
    }
    CHECK (worst < 0.01, "LR4 sum ripple %.4f dB", worst);
    std::printf ("  LR4 crossover (60/80/120 Hz): hi + lo sum ripple %.4f dB, -6.02 dB at fc; LFE LPF 120 Hz: %.1f dB at 480 Hz\n", worst, worstLfe);
}

static void testClicks (double sr)
{
    // low sines on every channel: a hard switch would jump by ~0.3..1.0; allowed per-sample step is
    // what the sines themselves can do (sum of A*w over channels).
    const double fr[kNumCh] = { 110, 130, 150, 40, 170, 190, 210, 230 };
    const float A = 0.2f;
    double bound = 0;
    for (double f : fr) bound += A * 2 * M_PI * f / sr;
    Buf in, out; fill (in, (long) (8 * sr), [&] (long t, int c) { return A * (float) std::sin (2 * M_PI * fr[c] * t / sr + c); });
    Engine e; e.prepare (sr);
    Params p = base(); e.setParams (p);
    const long every = (long) (0.1 * sr);
    long next = every; int step = 0;
    render (e, in, out, 64, [&] (long t) {
        if (t < next) return;
        next += every; ++step;
        p.listenMode = step % 4;                         // mode every 100 ms (often mid-fade of the last one? no: 30 ms fades)
        if (step % 3 == 0) p.coefSet = (p.coefSet + 1) % 4;
        if (step % 5 == 0) p.normalise ^= 1;
        if (step % 7 == 0) p.bassMode ^= 1;
        if (step % 11 == 0) p.lfeLowpass ^= 1;
        if (step % 4 == 1) p.lfePolarity ^= 1;
        if (step % 13 == 0) p.lfeMute ^= 1;
        if (step % 6 == 0) p.foldLfe ^= 1;
        if (step % 9 == 0) p.xoverHz = p.xoverHz == 60 ? 120.0f : 60.0f;
        if (step % 8 == 0) p.outputTrimDb = p.outputTrimDb == 0 ? -6.0f : 0.0f;
        e.setParams (p);
    });
    // rapid double switch (mid-fade)
    Buf out2;
    { Engine e2; e2.prepare (sr); Params q = base(); e2.setParams (q); long k = 0;
      render (e2, in, out2, 32, [&] (long) { q.listenMode = (int) ((k++ * 3) % 4); e2.setParams (q); }); }
    double mx = 0, mx2 = 0;
    for (int c = 0; c < kNumCh; ++c)
        for (long t = 1000; t < in.n; ++t)  // skip the sines' own start (they begin at non-zero phase)
        {
            mx = std::max (mx, (double) std::fabs (out.ch[c][(size_t) t] - out.ch[c][(size_t) t - 1]));
            mx2 = std::max (mx2, (double) std::fabs (out2.ch[c][(size_t) t] - out2.ch[c][(size_t) t - 1]));
        }
    CHECK (mx <= bound && mx2 <= bound, "clicks: max step %.4f / %.4f > bound %.4f", mx, mx2, bound);
    std::printf ("  switching every param every 100 ms: max sample step %.4f, mode flips every 32 smp: %.4f (signal bound %.4f, hard switch would be ~0.5)\n", mx, mx2, bound);
}

static bool finiteA (const Analysis& a)
{
    for (auto& m : a.mode) if (! std::isfinite (m.levelLossDb) || ! std::isfinite (m.correlation) || ! std::isfinite (m.monoCollapseDb) || ! std::isfinite (m.foldPeakDb)) return false;
    for (int c = 0; c < kNumCh; ++c) if (! std::isfinite (a.inPeakDb[c]) || ! std::isfinite (a.inRmsDb[c])) return false;
    return std::isfinite (a.lfeRmsDb) && std::isfinite (a.lfeGainReductionDb);
}

static void testSilenceDeterminism (double sr)
{
    Buf z, out; fill (z, (long) (1 * sr), [] (long, int) { return 0.0f; });
    bool ok = true;
    for (int m = 0; m < kNumModes; ++m)
        for (int all = 0; all < 2; ++all)
        {
            Engine e; e.prepare (sr);
            Params p; p.listenMode = m; if (all) { p.bassMode = 1; p.lfeLowpass = 1; p.foldLfe = 1; p.normalise = 1; p.lfePolarity = 1; p.coefSet = coefCustom; p.customCentreDb = -60; }
            e.setParams (p); render (e, z, out);
            for (auto& v : out.ch) for (float s : v) ok &= s == 0.0f;
            const Analysis a = e.analysis();
            ok &= finiteA (a);
            for (auto& mm : a.mode) ok &= mm.flags == 0;
        }
    CHECK (ok, "silence: non-zero output, NaN or flags");

    Buf in; fill (in, (long) (2 * sr), noise (77, 0.4f));
    Params p; p.listenMode = listenStereo; p.bassMode = 1; p.lfeLowpass = 1; p.lfeCeilingDb = -12; p.foldLfe = 1;
    Buf a, b, c, d;
    { Engine e; e.prepare (sr); e.setParams (p); render (e, in, a); e.reset(); e.setParams (p); render (e, in, b); }
    { Engine e; e.prepare (sr); e.setParams (p); render (e, in, c, 512, nullptr, true); }
    { Engine e; e.prepare (sr); e.setParams (p); Lcg rb (3); render (e, in, d, 0, nullptr, false, &rb); }
    bool same = true, inplace = true, blocks = true, nan = false;
    for (int ch = 0; ch < kNumCh; ++ch)
        for (long t = 0; t < in.n; ++t)
        {
            same &= a.ch[ch][(size_t) t] == b.ch[ch][(size_t) t];
            inplace &= a.ch[ch][(size_t) t] == c.ch[ch][(size_t) t];
            blocks &= a.ch[ch][(size_t) t] == d.ch[ch][(size_t) t];
            nan |= ! std::isfinite (a.ch[ch][(size_t) t]);
        }
    CHECK (same && inplace && blocks && ! nan, "repeat %d in-place %d random-blocks %d nan %d", same, inplace, blocks, nan);
}

static void testLatency (double sr)
{
    Engine e; e.prepare (sr);
    const int L = e.getLatencySamples();
    Buf in, out; fill (in, 4096, [] (long t, int c) { return (t == 1000 && c == chC) ? 1.0f : 0.0f; });
    bool ok = true;
    for (int m = 0; m < kNumModes; ++m)
        for (int bass = 0; bass < 2; ++bass)
        {
            Params p = base(); p.listenMode = m; p.bassMode = bass; e.reset(); e.setParams (p); render (e, in, out);
            const auto& v = out.ch[m <= 1 ? chC : chL];
            long first = -1; for (long t = 0; t < out.n; ++t) if (std::fabs (v[(size_t) t]) > 1e-9) { first = t; break; }
            ok &= first == 1000 + L;
        }
    CHECK (ok, "latency differs between modes");
}

static void cpu()
{
    const double sr = 48000;
    Buf in, out; fill (in, (long) (20 * sr), noise (1, 0.3f));
    Engine e; e.prepare (sr);
    Params p; p.listenMode = listenStereo; p.bassMode = 1; p.lfeLowpass = 1; p.foldLfe = 1; p.normalise = 1;
    e.setParams (p);
    auto t0 = std::chrono::steady_clock::now();
    render (e, in, out, 512);
    const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    std::printf ("CPU: %.2f ms per second of 7.1 audio @48k, all features on (%.2f%% of one core)\n", s / 20 * 1000, s / 20 * 100);
}


// Lt/Rt (Dolby Surround matrix) and quad, against the published definitions
static void testLtRtAndQuad (double sr)
{
    Engine e; e.prepare (sr);
    const long n = (long) (0.5 * sr); const long skip = (long) (0.25 * sr);
    auto rmsOf = [&] (const Buf& b, int c) { double s = 0; for (long t = skip; t < n; ++t) s += (double) b.ch[c][(size_t) t] * b.ch[c][(size_t) t]; return std::sqrt (s / (double) (n - skip)); };
    for (double f : { 100.0, 1000.0, 8000.0 })
    {
        auto sine = [&] (int only) { return [=] (long t, int c) { return c == only ? (float) std::sin (2.0 * M_PI * f * (double) t / sr) : 0.0f; }; };
        Params p = base(); p.listenMode = listenStereo; p.coefSet = coefLtRt;
        auto run = [&] (int only, Buf& out) { Buf in; fill (in, n, sine (only)); e.reset(); e.setParams (p); render (e, in, out); };
        Buf o;
        run (chC, o);   // centre: -3 dB into both, in phase
        CHECK (std::fabs (rmsOf (o, 0) / (0.70710678 * 0.70710678) - 1.0) < 0.02 && std::fabs (rmsOf (o, 1) - rmsOf (o, 0)) < 0.01 * rmsOf (o, 0), "Lt/Rt centre at %g Hz: %.3f %.3f", f, rmsOf (o, 0), rmsOf (o, 1));
        run (chL, o);   // left only: Lt full, Rt empty
        CHECK (std::fabs (rmsOf (o, 0) / 0.70710678 - 1.0) < 0.02 && rmsOf (o, 1) < 1e-4, "Lt/Rt left at %g Hz", f);
        run (chLs, o);  // left surround: -3 dB x -3 dB (sum) = 0.5 into each, opposite polarity
        CHECK (std::fabs (rmsOf (o, 0) / (0.70710678 * 0.5) - 1.0) < 0.03 && std::fabs (rmsOf (o, 1) / (0.70710678 * 0.5) - 1.0) < 0.03, "Lt/Rt surround level at %g Hz: %.3f %.3f", f, rmsOf (o, 0), rmsOf (o, 1));
        double dot = 0; for (long t = skip; t < n; ++t) dot += (double) o.ch[0][(size_t) t] * o.ch[1][(size_t) t];
        CHECK (dot / ((double) (n - skip) * rmsOf (o, 0) * rmsOf (o, 1)) < -0.97, "Lt/Rt surround Lt and Rt are in opposite phase at %g Hz", f);
        // quadrature: the surround and the left channel add in power, not in amplitude (90 degrees apart)
        Buf in; fill (in, n, [&] (long t, int c) { return (c == chL || c == chLs) ? (float) std::sin (2.0 * M_PI * f * (double) t / sr) : 0.0f; });
        e.reset(); e.setParams (p); render (e, in, o);
        const double pw = rmsOf (o, 0) * rmsOf (o, 0), expect = 0.5 * (1.0 + 0.25);
        CHECK (std::fabs (pw / expect - 1.0) < 0.05, "Lt/Rt surround is 90 degrees from the front at %g Hz (power %.3f, expected %.3f)", f, pw, expect);
        // mono: the surrounds cancel
        Buf sOnly; { Buf i2; fill (i2, n, sine (chLs)); Params pm = p; pm.listenMode = listenMono; e.reset(); e.setParams (pm); render (e, i2, sOnly); }
        CHECK (rmsOf (sOnly, 0) < 0.03 * 0.5, "Lt/Rt mono: a surround-only signal cancels at %g Hz (%.4f)", f, rmsOf (sOnly, 0));
    }
    // quad: centre -3 dB into L and R, surrounds pass at 0 dB, rears fold into them at -3 dB, LFE left out
    Params p = base(); p.listenMode = listenQuad;
    Buf in; fill (in, n, noise (5, 0.2f)); Buf o; e.reset(); e.setParams (p); render (e, in, o);
    const int L = e.getLatencySamples(); double err = 0;
    for (long t = L; t < n; ++t)
    {
        auto x = [&] (int c) { return in.ch[c][(size_t) (t - L)]; };
        err = std::max (err, (double) std::fabs (o.ch[chL][(size_t) t] - (x (chL) + 0.70710678f * x (chC))));
        err = std::max (err, (double) std::fabs (o.ch[chRs][(size_t) t] - (x (chRs) + 0.70710678f * x (chRsr))));
        err = std::max (err, (double) std::fabs (o.ch[chC][(size_t) t])); err = std::max (err, (double) std::fabs (o.ch[chLFE][(size_t) t]));
    }
    CHECK (err < 2e-6, "quad fold math (err %g)", err);
    std::printf ("  Lt/Rt matrix (levels, phase, quadrature, mono cancel at 100 Hz / 1 kHz / 8 kHz) and quad fold: ok if no FAIL above (quad err %.1e)\n", err);
}

// 1.15.0: per-channel polarity, the cancelling pair, the centre's standing, the left / right readings
static void testPairsAndFlip (double sr)
{
    std::printf ("pairs, polarity flip, centre, imbalance @%.0f\n", sr);
    const long N = (long) (4.0 * sr);
    // a 7.1 where Rs is the polarity inverse of Ls (the classic mistake), everything else independent noise
    Buf in; fill (in, N, noise (21, 0.1f));
    for (long t = 0; t < N; ++t) in.ch[chRs][(size_t) t] = -in.ch[chLs][(size_t) t];
    Engine e; e.prepare (sr);
    auto analyse = [&] (const Params& p, const Buf& src, int mode, Analysis& an)
    {
        Params q = p; q.listenMode = mode; e.reset(); e.setParams (q);
        Buf out; render (e, src, out); an = e.analysis();
    };
    Analysis a0, a1;
    Params p = base();
    analyse (p, in, listenMono, a0);
    const ModeAnalysis& m0 = a0.mode[listenMono];
    CHECK ((m0.disappearMask & ((1u << chLs) | (1u << chRs))) == ((1u << chLs) | (1u << chRs)), "Ls / Rs inverse: both in the cancel mask (got %x)", m0.disappearMask);
    CHECK ((m0.pairA == chLs && m0.pairB == chRs) || (m0.pairA == chRs && m0.pairB == chLs), "the worst pair is Ls / Rs (got %d, %d)", m0.pairA, m0.pairB);
    CHECK (m0.pairKeepDb < -20.0f, "the pair keeps almost none of its power (got %.1f dB)", m0.pairKeepDb);
    // inverting Rs repairs it
    p.polMask = 1 << chRs;
    analyse (p, in, listenMono, a1);
    const ModeAnalysis& m1 = a1.mode[listenMono];
    CHECK (m1.disappearMask == 0 && m1.pairA == -1, "after inverting Rs nothing cancels (mask %x, pair %d)", m1.disappearMask, m1.pairA);
    CHECK (m1.monoCollapseDb > m0.monoCollapseDb + 0.5f || m0.monoCollapseDb > -1.0f, "mono collapse is no worse (%.1f -> %.1f dB)", m0.monoCollapseDb, m1.monoCollapseDb);
    // the 7.1 passthrough really inverts that channel and no other
    {
        Params q = base(); q.polMask = 1 << chRs; q.listenMode = listen71; e.reset(); e.setParams (q);
        Buf out; render (e, in, out);
        const int L = e.getLatencySamples(); double err = 0, errOther = 0;
        for (long t = (long) (0.5 * sr); t < N; ++t)
        {
            err = std::max (err, (double) std::fabs (out.ch[chRs][(size_t) t] + in.ch[chRs][(size_t) (t - L)]));
            errOther = std::max (errOther, (double) std::fabs (out.ch[chLs][(size_t) t] - in.ch[chLs][(size_t) (t - L)]));
        }
        CHECK (err < 1e-5 && errOther < 1e-5, "7.1 listen: Rs inverted exactly, Ls untouched (%.2g, %.2g)", err, errOther);
    }
    // default settings: bit for bit the old signal path
    {
        Params q = base(); e.reset(); e.setParams (q);
        Buf out; render (e, in, out);
        const int L = e.getLatencySamples(); double err = 0;
        for (long t = (long) (0.5 * sr); t < N; ++t) for (int c = 0; c < kNumCh; ++c) err = std::max (err, (double) std::fabs (out.ch[c][(size_t) t] - in.ch[c][(size_t) (t - L)]));
        CHECK (err < 1e-6, "polMask 0: the 7.1 passes untouched (%.2g)", err);
    }
    // the centre's standing: -3 dB centre in the stereo fold reads ~0 or better; a -18 dB custom centre reads far below
    {
        Buf c; fill (c, N, noise (23, 0.1f));
        Params q = base(); q.coefSet = coefCustom; q.customCentreDb = -18.0f; q.customSideDb = -3.0f; q.customRearDb = -3.0f;
        Analysis a; analyse (q, c, listenStereo, a);
        CHECK (a.mode[listenStereo].centreRelDb < -6.0f, "custom centre -18 dB: the centre is buried in the stereo fold (got %.1f dB)", a.mode[listenStereo].centreRelDb);
        Params r = base(); Analysis b; analyse (r, c, listenStereo, b);
        CHECK (b.mode[listenStereo].centreRelDb > -3.0f, "ITU: the centre keeps its standing (got %.1f dB)", b.mode[listenStereo].centreRelDb);
        CHECK (b.mode[listen71].centreRelDb > -0.5f && b.mode[listen71].centreRelDb < 0.5f, "7.1 listen: the centre reads 0 (got %.2f)", b.mode[listen71].centreRelDb);
    }
    // left / right readings over 3 s
    {
        Buf c; fill (c, N, noise (24, 0.1f));
        for (long t = 0; t < N; ++t) { c.ch[chR][(size_t) t] *= 0.35f; c.ch[chRs][(size_t) t] *= 0.2f; }   // R -9 dB, Rs -14 dB
        Analysis a; analyse (base(), c, listen71, a);
        CHECK (std::fabs (a.lrImbalanceDb - 9.1f) < 1.0f, "L / R imbalance reads ~9 dB (got %.1f)", a.lrImbalanceDb);
        CHECK (std::fabs (a.surImbalanceDb - 14.0f) < 1.5f, "surround imbalance reads ~14 dB (got %.1f)", a.surImbalanceDb);
        Analysis b; analyse (base(), in, listen71, b);
        CHECK (b.lrImbalanceDb < 1.0f && b.surImbalanceDb < 1.0f, "balanced noise reads about 0 (got %.2f, %.2f)", b.lrImbalanceDb, b.surImbalanceDb);
    }
}

int main()
{
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        std::printf ("== %g Hz\n", sr);
        testFoldExact (sr); testLtRtAndQuad (sr);
        testLatency (sr);
        testCentreAndAnalysis (sr);
        testCeiling (sr);
        testCrossover (sr);
        testClicks (sr);
        testSilenceDeterminism (sr);
        testPairsAndFlip (sr);
    }
    cpu();
    std::printf (failures ? "%d FAILURE(S)\n" : "ALL PASS\n", failures);
    return failures ? 1 : 0;
}
