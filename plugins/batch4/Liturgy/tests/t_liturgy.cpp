// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch4/Liturgy/Source plugins/batch4/Liturgy/tests/t_liturgy.cpp -o <out>
#include <cstdio>
#include <chrono>
#include <complex>
#include <memory>
#include "LiturgyDsp.h"
using namespace ltg;
static const double SR = 48000;

static std::vector<float> voice (double sec, double f0 = 120.0)   // harmonic buzz with a syllable envelope and formant-ish tilt
{
    const int n = (int) (sec * SR); std::vector<float> a ((size_t) n);
    double ph = 0; sk::Rng r; r.seed (3);
    for (int i = 0; i < n; ++i)
    {
        const double t = i / SR, syl = std::fmod (t, 0.22) / 0.22;
        const bool talk = std::fmod (t, 1.9) < 1.5;
        const double env = talk ? std::pow (std::sin (3.14159 * syl), 0.8) : 0.0;
        const double f = f0 * (1.0 + 0.1 * std::sin (t * 2.3));
        ph += f / SR; ph -= std::floor (ph);
        double s = 0; for (int h = 1; h < 30; ++h) { const double hf = h * f; s += std::sin (6.2832 * ph * h) / h * (1.0 / (1.0 + std::pow ((hf - 700.0 - 400.0 * std::sin (t * 3)) / 500.0, 2.0))); }
        a[(size_t) i] = (float) (0.25 * env * s + 0.01 * env * r.bip());
    }
    return a;
}
static std::vector<float> noiseIn (double sec) { std::vector<float> a ((size_t) (sec * SR)); sk::Rng r; r.seed (9); for (auto& x : a) x = (float) (0.2 * r.bip()); return a; }
static std::vector<float> toneIn (double sec) { std::vector<float> a ((size_t) (sec * SR)); for (size_t i = 0; i < a.size(); ++i) a[i] = (float) (0.3 * std::sin (6.2832 * 220.0 * i / SR)); return a; }
static std::vector<float> clicksIn (double sec) { std::vector<float> a ((size_t) (sec * SR), 0.0f); for (size_t i = 0; i < a.size(); i += (size_t) (SR * 0.25)) a[i] = 0.8f; return a; }

struct Res { std::vector<float> L, R; bool nan = false; double pk = 0, rms = 0; };
static Res run (const std::vector<float>& in, const std::vector<float>& p, unsigned seed, int extraSilence = 0)
{
    auto d = std::make_unique<Dsp>(); d->prepare (SR); d->regenerate (seed); d->setParams (p.data());
    Res r; double o[8]; double s = 0;
    const size_t N = in.size() + (size_t) extraSilence;
    for (size_t i = 0; i < N; ++i)
    {
        const double x = i < in.size() ? in[i] : 0.0;
        d->process (x, x, o);
        if (! std::isfinite (o[0]) || ! std::isfinite (o[1])) r.nan = true;
        r.L.push_back ((float) o[0]); r.R.push_back ((float) o[1]);
        r.pk = std::max (r.pk, std::max (std::abs (o[0]), std::abs (o[1]))); s += o[0] * o[0];
    }
    r.rms = std::sqrt (s / N);
    return r;
}
static double rmsOf (const std::vector<float>& a, size_t from = 0, size_t to = 0)
{ if (! to) to = a.size(); double s = 0; for (size_t i = from; i < to; ++i) s += (double) a[i] * a[i]; return std::sqrt (s / std::max<size_t> (1, to - from)); }
static std::vector<float> defaults() { std::vector<float> v (kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def; return v; }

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
// magnitude spectrum of a segment (Hann), bin width SR/N
static std::vector<double> spec (const std::vector<float>& x, size_t from, size_t N)
{
    std::vector<std::complex<double>> a (N);
    for (size_t i = 0; i < N; ++i) a[i] = x[from + i] * (0.5 - 0.5 * std::cos (6.2832 * i / N));
    fft (a); std::vector<double> m (N / 2); for (size_t i = 0; i < N / 2; ++i) m[i] = std::abs (a[i]); return m;
}
// strongest peak within +-4% of f, in dB relative to the strongest bin below 2 kHz
static double peakAt (const std::vector<double>& m, size_t N, double f, double& best)
{
    const double bw = SR / N; double mx = 0, at = 0, ref = 0;
    for (size_t i = 1; i < (size_t) (2000 / bw); ++i) ref = std::max (ref, m[i]);
    for (size_t i = (size_t) (f * 0.96 / bw); i <= (size_t) (f * 1.04 / bw); ++i) if (m[i] > mx) { mx = m[i]; at = i * bw; }
    best = at; return 20 * std::log10 (mx / ref + 1e-12);
}
// harmonic-sum f0 estimate between lo and hi
static double f0est (const std::vector<double>& m, size_t N, double lo, double hi)
{
    const double bw = SR / N; double bestS = -1, bestF = 0;
    for (double f = lo; f < hi; f += 0.25)
    {
        double s = 0; for (int h = 1; h <= 16; ++h) { const size_t b = (size_t) std::lround (f * h / bw); if (b + 1 >= m.size()) break; s += std::max (m[b - 1], std::max (m[b], m[b + 1])) / std::sqrt ((double) h); }
        if (s > bestS) { bestS = s; bestF = f; }
    }
    return bestF;
}

int main()
{
    int fails = 0;
    auto chk = [&] (bool ok, const char* what) { if (! ok) { ++fails; printf ("  FAIL: %s\n", what); } };
    auto vin = voice (6.0), nin = noiseIn (4.0), tin = toneIn (4.0), cin = clicksIn (4.0);
    const double inRms = rmsOf (vin);
    printf ("voice input rms %.4f\n", inRms);

    // every preset on every input
    const auto& pre = presets();
    printf ("presets: %zu\n", pre.size());
    for (size_t pi = 0; pi < pre.size(); ++pi)
    {
        auto p = sk::presetValues (pre[pi], kParams, kNumParams);
        struct In { const char* n; const std::vector<float>* v; } ins[4] = { { "voice", &vin }, { "noise", &nin }, { "tone", &tin }, { "click", &cin } };
        double rv = 0; bool bad = false; double pkm = 0;
        for (auto& in : ins) { auto r = run (*in.v, p, 42); if (r.nan) bad = true; pkm = std::max (pkm, r.pk); if (in.v == &vin) rv = r.rms; }
        printf ("  %-22s voice rms %.3f (%.1f dB vs in)  pk<=%.3f %s\n", pre[pi].name, rv, 20 * std::log10 (rv / inRms + 1e-9), pkm, bad ? "NAN" : "ok");
        chk (! bad, "nan preset"); chk (pkm < 1.0, "peak >= 1");
        chk (std::abs (20 * std::log10 (rv / inRms + 1e-9)) < 9.0, "preset level far from input");
    }

    // every scale x carrier x room x sync x octave edge
    for (int sc = 0; sc < 5; ++sc) for (int ca = 0; ca < 4; ++ca) for (int rm = 0; rm < 2; ++rm)
    {
        auto p = defaults(); p[pScale] = sc; p[pCarrier] = ca; p[pRoom] = rm; p[pGlitchSync] = (float) ((sc + ca) % 5); p[pUnison] = 7; p[pAwakening] = 100; p[pGlitch] = 100; p[pCrush] = 70; p[pMetal] = 100; p[pCant] = 100; p[pChoir] = 100;
        p[pOctave] = (float) (1 + (sc + ca) % 4);
        auto r = run (voice (2.0), p, 7);
        chk (! r.nan && r.pk < 1.0, "mode combo nan/peak");
    }
    printf ("mode grid done\n");

    // Awakening 0 is transparent: dry delayed by latency
    {
        auto p = defaults(); p[pAwakening] = 0; p[pOutput] = 0;
        auto d = std::make_unique<Dsp>(); d->prepare (SR); d->setParams (p.data());
        const int lat = d->getLatencySamples(); double o[8], maxErr = 0; double ref = 0;
        for (size_t i = 0; i < vin.size(); ++i)
        {
            d->process (vin[i], vin[i], o);
            if ((int) i >= lat) { maxErr = std::max (maxErr, std::abs (o[0] - vin[i - lat])); ref = std::max (ref, (double) std::abs (vin[i - lat])); }
        }
        printf ("awakening 0: latency %d, max error %.2e (peak %.3f)\n", lat, maxErr, ref);
        chk (maxErr < 1e-4, "awakening 0 not transparent");
    }

    // Delta solo at awakening 0 is silent
    {
        auto p = defaults(); p[pAwakening] = 0; p[pDelta] = 1;
        auto r = run (vin, p, 1);
        const double dr = rmsOf (r.L, 4800);
        printf ("delta solo at awakening 0: rms %.2e\n", dr); chk (dr < 1e-4, "delta not silent");
    }

    // awakening sweep levels
    printf ("awakening sweep (rms dB vs input):");
    for (int a : { 0, 20, 40, 60, 80, 100 }) { auto p = defaults(); p[pAwakening] = (float) a; auto r = run (vin, p, 5); printf (" %d:%.1f", a, 20 * std::log10 (r.rms / inRms)); }
    printf ("\n");

    // output pitch lands on the root (Drone, locked)
    {
        const size_t N = 1 << 17;
        for (int eng = 0; eng < 4; ++eng)
        {
            for (int sc : { 0, 1, 3 })
            {
                auto p = defaults(); p[pScale] = sc; p[pIntone] = 100; p[pAwakening] = 100; p[pGlitch] = 0; p[pChamber] = 0; p[pMetal] = 0; p[pDepth] = 0; p[pCrush] = 0;
                p[pSource] = 100;   // 1.7: the generated stack alone sings on the root (your own voice is hard-tuned instead, tested below)
                p[pVocoder] = eng == 0 || eng == 3 ? 100 : 0; p[pCant] = eng == 1 || eng == 3 ? 100 : 0; p[pChoir] = eng == 2 || eng == 3 ? 100 : 0; p[pRoot] = 2; p[pOctave] = 2;
                const double root = 440.0 * std::pow (2.0, (38 - 69) / 12.0);
                auto sustained = voice (5.0);   // sustained speech-ish
                auto r = run (sustained, p, 11);
                auto m = spec (r.L, 48000 * 2, N);
                double at; const double dB = peakAt (m, N, root, at);
                const double f0 = f0est (m, N, 40, 200);
                const bool ok = std::abs (at - root) / root < 0.03 && dB > (eng == 2 ? -20.0 : -14.0) || std::abs (f0 - root) / root < 0.03 || std::abs (f0 - root / 2) / (root / 2) < 0.03;
                printf ("  %s %-11s root %.1f Hz: peak %.1f Hz (%.1f dB), f0est %.1f %s\n", eng == 0 ? "vocoder" : eng == 1 ? "cant   " : eng == 2 ? "choir  " : "all    ", kScales[sc], root, at, dB, f0, ok ? "ok" : "MISS");
                chk (ok, "pitch not on root");
            }
        }
    }

    // 1.7 hard tune: your voice (120 Hz with a 10 % wobble) comes out steady on the nearest chord note, formants kept
    {
        const size_t N = 1 << 15;
        for (int sc : { 0, 1, 3 })
        {
            auto p = defaults(); p[pSource] = 0; p[pScale] = sc; p[pIntone] = 100; p[pAwakening] = 100; p[pGlitch] = 0; p[pChamber] = 0; p[pMetal] = 0; p[pDepth] = 0;
            p[pVocoder] = 0; p[pCant] = 0; p[pChoir] = 0; p[pRobot] = 0; p[pMix] = 100; p[pRoot] = 2;
            std::vector<float> sus ((size_t) (4 * SR)); double ph = 0;
            for (size_t i = 0; i < sus.size(); ++i) { const double f = 120.0 * (1.0 + 0.1 * std::sin (i / SR * 2.3)); ph += f / SR; ph -= std::floor (ph); double s = 0; for (int h = 1; h < 20; ++h) s += std::sin (6.2832 * ph * h) / h; sus[i] = (float) (0.2 * s); }
            auto r = run (sus, p, 11);
            // pitch in short windows: the input wanders 108..132 Hz; every window should sit on a note of the chord
            const size_t M = 1 << 13; int on = 0, tot = 0; double worst = 0, lo = 1e9, hi = 0;
            for (size_t s0 = 48000; s0 + M < r.L.size(); s0 += 4800)
            {
                auto m = spec (r.L, s0, M); const double f = f0est (m, M, 60, 300);
                const double midi = 69 + 12 * std::log2 (f / 440.0), dev = midi - std::round (midi);
                const int pc = ((int) std::lround (midi) % 12 + 12) % 12;
                bool inSet = false; for (int k = 0; k < kScaleN[sc]; ++k) if ((2 + kScaleInt[sc][k]) % 12 == pc) inSet = true;
                ++tot; if (inSet && std::abs (dev) < 0.35) ++on; else worst = std::max (worst, std::abs (dev));
                lo = std::min (lo, f); hi = std::max (hi, f);
            }
            printf ("  hard tune %-11s output f0 %.1f..%.1f Hz (input 108..132): %d of %d windows on a chord note\n", kScales[sc], lo, hi, on, tot);
            chk (on >= tot * 85 / 100, "hard tune not on a chord note");
        }
    }

    // cant silent when input is silent
    {
        auto p = defaults(); p[pAwakening] = 100; p[pVocoder] = 0; p[pChoir] = 0; p[pDepth] = 0; p[pChamber] = 0; p[pGlitch] = 0; p[pMetal] = 0; p[pCant] = 100;
        auto r = run (vin, p, 3, (int) (2 * SR));
        const size_t s0 = vin.size() + (size_t) (0.7 * SR);
        const double tail = rmsOf (r.L, s0, r.L.size()), talk = rmsOf (r.L, 48000, 96000);
        std::vector<float> z ((size_t) (3 * SR), 0.0f); auto rz = run (z, p, 3);
        printf ("cant: while talking %.4f, 0.7 s after speech %.2e, pure silence in %.2e\n", talk, tail, rmsOf (rz.L));
        chk (tail < 1e-5 && rmsOf (rz.L) < 1e-6 && talk > 0.005, "cant not silent in silence");
        // all engines with silence in
        auto q = defaults(); q[pAwakening] = 100; q[pGlitch] = 100; q[pChamber] = 0; auto rq = run (z, q, 3);
        printf ("all engines, silent input: rms %.2e\n", rmsOf (rq.L)); chk (rmsOf (rq.L) < 1e-5, "silent in, not silent out");
    }

    // seeds repeat, and differ
    {
        auto p = defaults(); p[pAwakening] = 100; p[pGlitch] = 80; p[pGlitchChance] = 90; p[pGlitchRate] = 8;
        auto a = run (vin, p, 1234), b = run (vin, p, 1234), c = run (vin, p, 4321);
        const bool same = a.L == b.L && a.R == b.R, diff = a.L != c.L;
        printf ("seed repeat: %s, other seed differs: %s\n", same ? "identical" : "DIFFERENT", diff ? "yes" : "NO");
        chk (same && diff, "seed behaviour");
    }

    // preset switching / parameter jumps: largest sample step vs. level
    {
        auto d = std::make_unique<Dsp>(); d->prepare (SR); d->regenerate (2);
        double o[8], last = 0, maxStep = 0; size_t k = 0;
        for (size_t i = 0; i < vin.size(); ++i)
        {
            if (i % 12000 == 0) { auto p = sk::presetValues (pre[k++ % pre.size()], kParams, kNumParams); d->setParams (p.data()); }
            d->process (vin[i], vin[i], o);
            if (i > 1000) maxStep = std::max (maxStep, std::abs (o[0] - last));
            last = o[0];
        }
        printf ("preset switching: max sample step %.3f\n", maxStep);
        chk (maxStep < 0.6, "click on preset switch");
    }

    // CPU
    {
        double worst = 0;
        for (int w = 0; w < 2; ++w)
        {
            auto p = defaults(); p[pAwakening] = 100; p[pUnison] = w ? 7 : 3; p[pScale] = w ? 3 : 1; p[pCarrier] = w ? 3 : 0; p[pGlitch] = 60; p[pCrush] = 30; p[pRoom] = (float) w;
            auto d = std::make_unique<Dsp>(); d->prepare (SR); d->setParams (p.data()); double o[8];
            auto t0 = std::chrono::steady_clock::now();
            for (size_t i = 0; i < vin.size(); ++i) d->process (vin[i], vin[i], o);
            const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            const double pct = 100.0 * sec / (vin.size() / SR); worst = std::max (worst, pct);
            printf ("CPU config %d: %.2f %% of one core at 48k\n", w, pct);
        }
        // silence tail (denormals)
        std::vector<float> z ((size_t) (6 * SR), 0.0f); auto p = defaults(); p[pAwakening] = 100;
        auto d = std::make_unique<Dsp>(); d->prepare (SR); d->setParams (p.data()); double o[8];
        for (size_t i = 0; i < vin.size(); ++i) d->process (vin[i], vin[i], o);
        for (int seg = 0; seg < 4; ++seg)
        {
            auto t0 = std::chrono::steady_clock::now();
            for (size_t i = 0; i < z.size() / 2; ++i) d->process (0, 0, o);
            printf ("silent tail %d-%d s CPU: %.2f %%\n", seg * 3, seg * 3 + 3, 100.0 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 3.0);
        }
    }
    printf ("\n%s (%d failures)\n", fails ? "FAILED" : "ALL OK", fails);
    return fails ? 1 : 0;
}
