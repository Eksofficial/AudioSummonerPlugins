// Liturgy 1.7: is it an effect on your voice? Input share, silence, input dependence, preset diversity.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch4/Liturgy/Source plugins/batch4/Liturgy/tests/t_source.cpp -o <out>
#include <cstdio>
#include <chrono>
#include <complex>
#include <memory>
#include <algorithm>
#include "LiturgyDsp.h"
using namespace ltg;
static const double SR = 48000;

// synthetic speech: gliding intonation (f0), moving formants, syllables, short noise consonants, pauses
static std::vector<float> speech (double sec, double f0 = 125.0, double fShift = 1.0, unsigned seed = 3)
{
    const int n = (int) (sec * SR); std::vector<float> a ((size_t) n);
    double ph = 0; sk::Rng r; r.seed (seed);
    sk::Biquad f1, f2, f3, hs; double nz = 0;
    for (int i = 0; i < n; ++i)
    {
        const double t = i / SR, sp = 0.19 + 0.04 * std::sin (t * 0.7);
        const double syl = std::fmod (t, sp) / sp;
        const bool talk = std::fmod (t, 2.3) < 1.8;
        const double env = talk ? std::pow (std::sin (3.14159 * syl), 0.7) : 0.0;
        const double f = f0 * (1.0 + 0.18 * std::sin (t * 1.3) + 0.06 * std::sin (t * 7.1));
        if (i % 64 == 0)
        {
            const double k = std::floor (t / sp);
            const double F1 = (350.0 + 350.0 * (0.5 + 0.5 * std::sin (k * 2.1))) * fShift, F2 = (900.0 + 1200.0 * (0.5 + 0.5 * std::sin (k * 1.37 + 1.0))) * fShift;
            f1.bandpass (SR, F1, 6.0); f2.bandpass (SR, F2, 8.0); f3.bandpass (SR, 2600.0 * fShift, 10.0); hs.bandpass (SR, 5500.0, 1.5);
        }
        ph += f / SR; ph -= std::floor (ph);
        const double src = 2.0 * ph - 1.0;
        const bool cons = syl < 0.12 && ((int) std::floor (t / sp)) % 3 == 0;
        nz = r.bip();
        const double v = (f1.process (src) * 1.0 + f2.process (src) * 0.6 + f3.process (src) * 0.3) * env * (cons ? 0.2 : 1.0);
        const double c = cons && talk ? hs.process (nz) * 0.5 : 0.0;
        a[(size_t) i] = (float) (0.9 * v + c);
    }
    return a;
}

static double rmsOf (const std::vector<float>& a, size_t from = 0, size_t to = 0)
{ if (! to) to = a.size(); double s = 0; for (size_t i = from; i < to; ++i) s += (double) a[i] * a[i]; return std::sqrt (s / std::max<size_t> (1, to - from)); }
static std::vector<float> defaults() { std::vector<float> v (kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def; return v; }

struct Res { std::vector<float> L; bool nan = false; double pk = 0; double sec = 0; int lat = 0; };
static double lastAgc = 0;
static Res run (const std::vector<float>& in, const std::vector<float>& p, unsigned seed, int mute = 0, double agc = 0)
{
    auto d = std::make_unique<Dsp>(); d->prepare (SR); d->regenerate (seed); d->setParams (p.data());
#ifdef LTG_HAS_SOURCE
    d->testMute = mute; d->testAgc = agc;
#else
    (void) mute; (void) agc;
#endif
    double agcSum = 0; size_t agcN = 0;
    Res r; r.lat = d->getLatencySamples(); double o[8];
    auto t0 = std::chrono::steady_clock::now();
    for (size_t i = 0; i < in.size(); ++i)
    {
        d->process (in[i], in[i], o);
        if (! std::isfinite (o[0]) || ! std::isfinite (o[1])) r.nan = true;
        r.L.push_back ((float) o[0]); r.pk = std::max (r.pk, std::max (std::abs (o[0]), std::abs (o[1])));
#ifdef LTG_HAS_SOURCE
        if (i > 9600 && std::abs (in[i]) > 1e-3) { agcSum += d->agcGain(); ++agcN; }
#endif
    }
    lastAgc = agcN ? agcSum / agcN : 1.0;
    r.sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    return r;
}

static void fft (std::vector<std::complex<double>>& a)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) { size_t bit = n >> 1; for (; j & bit; bit >>= 1) j ^= bit; j ^= bit; if (i < j) std::swap (a[i], a[j]); }
    for (size_t len = 2; len <= n; len <<= 1)
    {
        const double ang = -6.283185307 / len; std::complex<double> wl (std::cos (ang), std::sin (ang));
        for (size_t i = 0; i < n; i += len) { std::complex<double> w (1); for (size_t j = 0; j < len / 2; ++j) { auto u = a[i + j], v = a[i + j + len / 2] * w; a[i + j] = u + v; a[i + j + len / 2] = u - v; w *= wl; } }
    }
}
// long-term spectrum in 32 log bands (60 Hz to 12 kHz), dB, level-normalised (mean 0)
constexpr int kNB = 32;
static std::vector<double> profile (const std::vector<float>& x, size_t from)
{
    const size_t N = 4096; std::vector<double> e (kNB, 1e-12);
    for (size_t s = from; s + N < x.size(); s += N / 2)
    {
        std::vector<std::complex<double>> a (N);
        for (size_t i = 0; i < N; ++i) a[i] = x[s + i] * (0.5 - 0.5 * std::cos (6.2832 * i / N));
        fft (a);
        for (size_t i = 1; i < N / 2; ++i)
        {
            const double f = i * SR / N; if (f < 60 || f >= 12000) continue;
            const int b = (int) (kNB * std::log (f / 60.0) / std::log (200.0));
            e[(size_t) std::min (kNB - 1, b)] += std::norm (a[i]);
        }
    }
    double m = 0; for (auto& v : e) { v = 10 * std::log10 (v); m += v; } m /= kNB; for (auto& v : e) v -= m;
    return e;
}
// fine spectrum (harmonic structure): 1024 linear bins to 4 kHz, dB, normalised, smoothed lightly
static std::vector<double> fine (const std::vector<float>& x, size_t from)
{
    const size_t N = 8192; const size_t nb = (size_t) (4000.0 / (SR / N)); std::vector<double> e (nb, 1e-12);
    for (size_t s = from; s + N < x.size(); s += N / 2)
    {
        std::vector<std::complex<double>> a (N);
        for (size_t i = 0; i < N; ++i) a[i] = x[s + i] * (0.5 - 0.5 * std::cos (6.2832 * i / N));
        fft (a); for (size_t i = 1; i < nb; ++i) e[i] += std::norm (a[i]);
    }
    double m = 0; for (auto& v : e) { v = 10 * std::log10 (v); m += v; } m /= (double) nb; for (auto& v : e) v = std::max (-40.0, v - m);
    return e;
}
static double dist (const std::vector<double>& a, const std::vector<double>& b)
{ double s = 0; for (size_t i = 0; i < a.size(); ++i) s += (a[i] - b[i]) * (a[i] - b[i]); return std::sqrt (s / a.size()); }
// envelope correlation (10 ms frames) between output and input: does the output follow your voice?
static double envCorr (const std::vector<float>& in, const std::vector<float>& out, int lat)
{
    const size_t F = 480; std::vector<double> a, b;
    for (size_t s = 0; s + F + (size_t) lat < out.size(); s += F) { a.push_back (rmsOf (in, s, s + F)); b.push_back (rmsOf (out, s + (size_t) lat, s + (size_t) lat + F)); }
    double ma = 0, mb = 0; for (size_t i = 0; i < a.size(); ++i) { ma += a[i]; mb += b[i]; } ma /= a.size(); mb /= b.size();
    double sab = 0, saa = 0, sbb = 0; for (size_t i = 0; i < a.size(); ++i) { sab += (a[i] - ma) * (b[i] - mb); saa += (a[i] - ma) * (a[i] - ma); sbb += (b[i] - mb) * (b[i] - mb); }
    return sab / std::sqrt (saa * sbb + 1e-30);
}

int main()
{
    int fails = 0;
    auto chk = [&] (bool ok, const char* what) { if (! ok) { ++fails; printf ("  FAIL: %s\n", what); } };
    const auto sA = speech (6.0), sB = speech (6.0, 190.0, 1.25, 7);
    const double inRms = rmsOf (sA);
    printf ("speech input rms %.4f\n", inRms);
    const auto dflt = defaults();

    // 1. how much of the output comes from your input
#ifdef LTG_HAS_SOURCE
    {
        for (float src : { 0.0f, 25.0f, 50.0f, 100.0f })
        {
            auto p = dflt; p[pSource] = src;
            run (sA, p, 42); const double ag = lastAgc;               // the level match of the real render, held for both halves
            auto rI = run (sA, p, 42, 1, ag), rG = run (sA, p, 42, 2, ag);   // 1 = generated muted, 2 = input-derived muted
            const double eI = rmsOf (rI.L, 4800), eG = rmsOf (rG.L, 4800);
            const double share = eI * eI / (eI * eI + eG * eG + 1e-30);
            printf ("Generated %3.0f%%: input-derived %.1f%% of the energy (input/generated %+.1f dB)\n", src, 100 * share, 20 * std::log10 ((eI + 1e-12) / (eG + 1e-12)));
            if (src == 25.0f) chk (share >= 0.85, "default input share below 85%");
            if (src == 0.0f) chk (eG < 1e-6, "Generated 0 still generates");
        }
    }
#else
    {
        // old engine: everything but the dry line is synthesised; the dry line is 1 - Mix * ss(0.05, 0.9, Awakening)
        auto r = run (sA, dflt, 42);
        const double A = dflt[pAwakening] * 0.01, t = std::min (1.0, std::max (0.0, (A - 0.05) / 0.85)), kDry = 1.0 - t * t * (3 - 2 * t);
        double eD = 0, eW = 0;
        for (size_t i = (size_t) r.lat; i < r.L.size(); ++i) { const double d = kDry * sA[i - (size_t) r.lat]; eD += d * d; eW += (r.L[i] - d) * (r.L[i] - d); }
        printf ("default: input-derived (dry) %.1f%% of the energy, generated %.1f%%\n", 100 * eD / (eD + eW), 100 * eW / (eD + eW));
    }
#endif

    // 2. silence in, silence out (default and every preset)
    {
        std::vector<float> z ((size_t) (3 * SR), 0.0f);
        double worst = 0;
        auto r = run (z, dflt, 3); worst = std::max (worst, rmsOf (r.L));
        for (auto& pr : presets()) { auto q = run (z, sk::presetValues (pr, kParams, kNumParams), 3); worst = std::max (worst, rmsOf (q.L)); }
        // and the tail: 1 s after the voice stops, at default
        auto tail = sA; tail.resize (sA.size() + (size_t) (3 * SR), 0.0f);
        auto rt = run (tail, dflt, 3); const double tr = rmsOf (rt.L, sA.size() + (size_t) (2.0 * SR));
        printf ("silent input: worst rms %.2e over default + presets; 2 s after speech %.2e\n", worst, tr);
        chk (worst < 1e-5, "silence in, sound out"); chk (tr < 1e-4, "tail rings > 2 s at default");
    }

    // 3. the output depends on the input: two different speakers give different outputs, the envelope follows
    {
        auto a = run (sA, dflt, 42), b = run (sB, dflt, 42);
        const double dS = dist (fine (a.L, 9600), fine (b.L, 9600));
        const double ec = envCorr (sA, a.L, a.lat);
        printf ("default: speaker A vs B fine-spectrum distance %.2f dB, envelope correlation with input %.2f\n", dS, ec);
#ifdef LTG_HAS_SOURCE
        chk (dS > 4.0, "output barely depends on the speaker"); chk (ec > 0.6, "output does not follow the input envelope");
#endif
    }

    // 3b. the new controls at their extremes: no NaN, no overs, seeds repeat
    {
        bool bad = false; double pk = 0;
        for (float src : { 0.0f, 50.0f, 100.0f }) for (float fo : { -100.0f, 0.0f, 100.0f }) for (float sh : { -400.0f, 0.0f, 400.0f })
        {
            auto p = dflt; p[pSource] = src; p[pFormant] = fo; p[pShift] = sh; p[pRobot] = 100; p[pLead] = 100; p[pUnison] = 7; p[pChoir] = 100; p[pDepth] = 100;
            p[pScale] = (float) ((int) (fo + sh) & 3); p[pOctave] = src > 60 ? 1 : 4;
            auto r = run (speech (2.0, 70.0 + src * 4), p, 5); bad |= r.nan; pk = std::max (pk, r.pk);
        }
        auto a = run (sA, dflt, 77), b = run (sA, dflt, 77);
        printf ("extremes (Generated x Formant x Shift, Robot/Lead/Choir/Depth 100): peak %.3f, %s; seed repeat %s\n", pk, bad ? "NAN" : "no NaN", a.L == b.L ? "identical" : "DIFFERENT");
        chk (! bad && pk < 1.0 && a.L == b.L, "extremes nan / peak / seed");
    }

    // 4. preset diversity on the same speech
    {
        const auto& pre = presets();
        std::vector<std::vector<double>> pc, pf; std::vector<double> lv; double cpu = 0; bool nan = false; double pk = 0;
        for (auto& pr : pre)
        {
            auto r = run (sA, sk::presetValues (pr, kParams, kNumParams), 42);
            nan |= r.nan; pk = std::max (pk, r.pk); cpu = std::max (cpu, 100.0 * r.sec / (sA.size() / SR));
            pc.push_back (profile (r.L, 9600)); pf.push_back (fine (r.L, 9600)); lv.push_back (20 * std::log10 (rmsOf (r.L, 9600) / inRms + 1e-9));
        }
        double minD = 1e9, sum = 0; int cnt = 0; size_t mi = 0, mj = 0;
        for (size_t i = 0; i < pre.size(); ++i) for (size_t j = i + 1; j < pre.size(); ++j)
        {
            const double d = 0.5 * (dist (pc[i], pc[j]) + dist (pf[i], pf[j]));
            sum += d; ++cnt; if (d < minD) { minD = d; mi = i; mj = j; }
        }
        printf ("presets %zu: pairwise spectral distance min %.2f dB (%s / %s), mean %.2f dB; levels %.1f..%.1f dB vs in; peak %.3f; worst CPU %.2f %%; %s\n",
                pre.size(), minD, pre[mi].name, pre[mj].name, sum / cnt, *std::min_element (lv.begin(), lv.end()), *std::max_element (lv.begin(), lv.end()), pk, cpu, nan ? "NAN" : "no NaN");
        for (size_t i = 0; i < pre.size(); ++i)
        {
            double nd = 1e9; size_t nj = 0; for (size_t j = 0; j < pre.size(); ++j) if (j != i) { const double d = 0.5 * (dist (pc[i], pc[j]) + dist (pf[i], pf[j])); if (d < nd) { nd = d; nj = j; } }
#ifdef LTG_HAS_SOURCE
            auto pv = sk::presetValues (pre[i], kParams, kNumParams);
            printf ("  %-22s gen %3.0f%%  level %+5.1f dB  nearest %.2f dB (%s)\n", pre[i].name, pv[pSource], lv[i], nd, pre[nj].name);
#else
            printf ("  %-22s level %+5.1f dB  nearest %.2f dB (%s)\n", pre[i].name, lv[i], nd, pre[nj].name);
#endif
        }
#ifdef LTG_HAS_SOURCE
        int inputHeavy = 0; for (auto& pr : pre) if (sk::presetValues (pr, kParams, kNumParams)[pSource] <= 35.0f) ++inputHeavy;
        printf ("input-heavy presets (Generated <= 35%%): %d of %zu\n", inputHeavy, pre.size());
        chk (inputHeavy * 3 >= (int) pre.size() * 2, "fewer than two thirds of the presets are input-heavy");
        chk (minD > 3.0, "two presets sound too alike");
        chk (! nan && pk < 1.0, "preset nan / peak");
#endif
    }
    printf ("\n%s (%d failures)\n", fails ? "FAILED" : "ALL OK", fails);
    return fails ? 1 : 0;
}
