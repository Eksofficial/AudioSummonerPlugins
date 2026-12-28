// Exorcist offline test.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Exorcist/Source plugins/alternative/Exorcist/tests/t_exo.cpp -o /tmp/t_exo && /tmp/t_exo
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <random>
#include <string>
#include <vector>
#include "ExorcistDsp.h"

using namespace exo;
static int fails = 0, checks = 0;
#define CHECK(c, ...) do { ++checks; if (! (c)) { ++fails; printf ("  FAIL: "); printf (__VA_ARGS__); printf ("\n"); } } while (0)
using Sig = std::vector<double>;
static double SR = 48000.0;

static std::vector<float> defaults() { std::vector<float> p (kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def; return p; }
static std::vector<float> zeros()
{
    auto p = defaults();
    p[pHumDepth] = 0; p[pHissReduce] = 0; p[pBreathReduce] = 0; p[pMouthClicks] = 0; p[pDeEss] = 0; p[pDePlosive] = 0;
    p[pRoomReduce] = 0; p[pEvenOut] = 0; p[pOutput] = 0; p[pCeiling] = 0;
    return p;
}
static std::vector<float> only (std::initializer_list<std::pair<int, float>> kv) { auto p = zeros(); for (auto& k : kv) p[(size_t) k.first] = k.second; return p; }
static double db (double x) { return 20.0 * std::log10 (std::max (x, 1e-12)); }

//==============================================================================
// synthetic speech: polyBLEP saw through three formants, syllable envelopes, phrases
struct Syl { long a, b; double amp; };
struct Take { Sig x; std::vector<Syl> syl; std::vector<std::pair<long, long>> gaps; double vowelRms = 0; };

static double blep (double t, double dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.0; }
    if (t > 1.0 - dt) { t = (t - 1.0) / dt; return t * t + t + t + 1.0; }
    return 0.0;
}

static Take makeVoice (double seconds, double f0base, uint32_t seed, double sr = SR, bool softFricatives = true)
{
    std::mt19937 rng (seed);
    auto U = [&] (double a, double b) { return std::uniform_real_distribution<double> (a, b) (rng); };
    Take tk;
    const long n = (long) (seconds * sr);
    tk.x.assign ((size_t) n, 0.0);
    long pos = (long) (0.6 * sr);
    double phase = 0;
    while (pos < n - (long) (1.0 * sr))
    {
        const int nsy = 4 + (int) U (0, 4);
        for (int s = 0; s < nsy && pos < n - (long) (0.8 * sr); ++s)
        {
            const long len = (long) (U (0.15, 0.32) * sr);
            const double amp = U (0.6, 1.0);
            const double fa = f0base * U (0.9, 1.1), fb = fa * U (0.88, 1.05);
            exo::Bq f1, f2, f3, tilt;
            f1.setBp (sr, U (500, 800), U (500, 800) / 5.0); f2.setBp (sr, U (1000, 2000), 200.0); f3.setBp (sr, 2600.0, 300.0);
            tilt.setLp (sr, 3000.0, 0.6);
            const long rel = (long) (0.12 * sr);
            double env = 0;
            for (long i = 0; i < len + rel && pos + i < n; ++i)
            {
                const double f0 = fa + (fb - fa) * std::min (1.0, (double) i / len);
                const double dt = f0 / sr;
                phase += dt; if (phase >= 1.0) phase -= 1.0;
                const double saw = 2.0 * phase - 1.0 - blep (phase, dt);
                const double src = tilt.run (saw);
                const double v = 1.6 * f1.run (src) + 1.0 * f2.run (src) + 0.5 * f3.run (src);
                const double att = 0.02 * sr;
                if (i < len) env = i < att ? 0.5 - 0.5 * std::cos (kPi * i / att) : 1.0;
                else env *= std::exp (-1.0 / (0.015 * sr));
                tk.x[(size_t) (pos + i)] += amp * env * v;
            }
            tk.syl.push_back ({ pos, pos + len, amp });
            if (softFricatives && U (0, 1) < 0.25)   // a soft 's' (about -22 dB) before some syllables
            {
                exo::Bq hp, lp; hp.setHp (sr, 4500.0); lp.setLp (sr, 9000.0);
                const long fl = (long) (0.07 * sr), st = pos - fl;
                std::mt19937 r2 (seed + (uint32_t) pos);
                std::normal_distribution<double> g (0.0, 1.0);
                for (long i = 0; i < fl; ++i) if (st + i >= 0) tk.x[(size_t) (st + i)] += 0.012 * (0.5 - 0.5 * std::cos (2 * kPi * i / fl)) * lp.run (hp.run (g (r2)));
            }
            pos += len + (long) (U (0.05, 0.12) * sr);
        }
        const long g0 = pos, gl = (long) (U (0.5, 0.75) * sr);
        tk.gaps.push_back ({ g0, g0 + gl });
        pos += gl;
    }
    // normalise to -6 dBFS peak
    double pk = 0; for (double v : tk.x) pk = std::max (pk, std::abs (v));
    for (double& v : tk.x) v *= 0.5 / pk;
    for (auto& s : tk.syl) s.amp *= 0.5 / pk;
    // vowel rms: syllable cores
    double e = 0; long cnt = 0;
    for (auto& s : tk.syl) for (long i = s.a + (long) (0.03 * sr); i < s.b; ++i) { e += tk.x[(size_t) i] * tk.x[(size_t) i]; ++cnt; }
    tk.vowelRms = std::sqrt (e / std::max (1L, cnt));
    return tk;
}

// regions
static bool inSpeech (const Take& tk, long i, double marginS)
{
    const long m = (long) (marginS * SR);
    for (auto& s : tk.syl) if (i >= s.a - m && i < s.b + m) return true;
    return false;
}

static void addWhite (Sig& x, double rmsDb, uint32_t seed)
{
    std::mt19937 r (seed); std::normal_distribution<double> g (0.0, std::pow (10.0, rmsDb / 20.0));
    for (double& v : x) v += g (r);
}
static void addPink (Sig& x, double rmsDb, uint32_t seed)
{
    std::mt19937 r (seed); std::normal_distribution<double> g (0.0, 1.0);
    Sig p (x.size()); double b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0, e = 0;
    for (size_t i = 0; i < x.size(); ++i)
    {
        const double w = g (r);
        b0 = .99886 * b0 + w * .0555179; b1 = .99332 * b1 + w * .0750759; b2 = .969 * b2 + w * .153852;
        b3 = .8665 * b3 + w * .3104856; b4 = .55 * b4 + w * .5329522; b5 = -.7616 * b5 - w * .016898;
        p[i] = b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * .5362; b6 = w * .115926; e += p[i] * p[i];
    }
    const double k = std::pow (10.0, rmsDb / 20.0) / std::sqrt (e / x.size());
    for (size_t i = 0; i < x.size(); ++i) x[i] += k * p[i];
}
static void addHum (Sig& x, double f, double rmsDb, int harmonics, double sr = SR)
{
    // harmonic amplitudes 1, .6, .45, .3, .2, .15, ...
    double amps[8] = { 1, .6, .45, .3, .2, .15, .1, .08 }, e = 0;
    for (int h = 0; h < harmonics; ++h) e += 0.5 * amps[h] * amps[h];
    const double k = std::pow (10.0, rmsDb / 20.0) / std::sqrt (e);
    for (size_t i = 0; i < x.size(); ++i)
    {
        double v = 0; for (int h = 0; h < harmonics; ++h) v += amps[h] * std::sin (2 * kPi * f * (h + 1) * i / sr + h);
        x[i] += k * v;
    }
}
// clicks: short damped HF bursts and single-sample ticks; returns positions
static std::vector<long> addClicks (Sig& x, const Take& tk, int count, uint32_t seed)
{
    std::mt19937 r (seed); std::uniform_real_distribution<double> U (0, 1);
    std::vector<long> pos;
    const long n = (long) x.size();
    while ((int) pos.size() < count)
    {
        const long p = (long) (0.8 * SR + U (r) * (n - 2.0 * SR));
        bool near = false; for (long q : pos) if (std::abs (q - p) < (long) (0.05 * SR)) near = true;
        if (near) continue;
        (void) tk;
        pos.push_back (p);
        const double a = 0.12 + 0.2 * U (r), f = 6000 + 3000 * U (r);
        if (pos.size() % 4 == 0) x[(size_t) p] += a * 1.5;     // digital tick
        else for (int i = 0; i < 24; ++i) x[(size_t) (p + i)] += a * std::exp (-i / 4.0) * std::sin (2 * kPi * f * i / SR);
    }
    std::sort (pos.begin(), pos.end());
    return pos;
}
// breaths in phrase gaps: band noise 400-2500 Hz, 300 ms, relDb under the vowel rms
static std::vector<std::pair<long, long>> addBreaths (Sig& x, const Take& tk, int count, double relDb, uint32_t seed)
{
    std::vector<std::pair<long, long>> b;
    std::mt19937 r (seed); std::normal_distribution<double> g (0.0, 1.0);
    for (size_t i = 0; i < tk.gaps.size() && (int) b.size() < count; i += 1)
    {
        const long a = tk.gaps[i].first + (long) (0.17 * SR), len = (long) (0.30 * SR);
        if (a + len > tk.gaps[i].second - (long) (0.03 * SR)) continue;
        exo::Bq hp, lp, hp2, lp2; hp.setHp (SR, 400); hp2.setHp (SR, 400); lp.setLp (SR, 2500); lp2.setLp (SR, 2500);
        Sig s ((size_t) len); double e = 0;
        for (long k = 0; k < len; ++k) { s[(size_t) k] = lp2.run (lp.run (hp2.run (hp.run (g (r))))) * (0.5 - 0.5 * std::cos (2 * kPi * k / len)); e += s[(size_t) k] * s[(size_t) k]; }
        const double k = tk.vowelRms * std::pow (10.0, relDb / 20.0) / std::sqrt (e / len);
        for (long q = 0; q < len; ++q) x[(size_t) (a + q)] += k * s[(size_t) q];
        b.push_back ({ a, a + len });
    }
    return b;
}
// harsh S: 4.5-10 kHz noise, 100 ms, just before chosen syllables, relDb against the vowel rms
static std::vector<std::pair<long, long>> addEss (Sig& x, const Take& tk, int count, double relDb, uint32_t seed)
{
    std::vector<std::pair<long, long>> out;
    std::mt19937 r (seed); std::normal_distribution<double> g (0.0, 1.0);
    for (size_t i = 1; i < tk.syl.size() && (int) out.size() < count; i += 2)
    {
        const long len = (long) (0.10 * SR), a = tk.syl[i].a - len + (long) (0.01 * SR);
        if (a < tk.syl[i - 1].b + (long) (0.01 * SR)) continue;
        exo::Bq hp, hp2, lp; hp.setHp (SR, 4500); hp2.setHp (SR, 4500); lp.setLp (SR, 10000);
        Sig s ((size_t) len); double e = 0;
        for (long k = 0; k < len; ++k)
        {
            const double env = k < 0.01 * SR ? k / (0.01 * SR) : (k > len - 0.015 * SR ? (len - k) / (0.015 * SR) : 1.0);
            s[(size_t) k] = lp.run (hp2.run (hp.run (g (r)))) * env; e += s[(size_t) k] * s[(size_t) k];
        }
        const double k = tk.vowelRms * std::pow (10.0, relDb / 20.0) / std::sqrt (e / len);
        for (long q = 0; q < len; ++q) x[(size_t) (a + q)] += k * s[(size_t) q];
        out.push_back ({ a, a + len });
    }
    return out;
}
// plosive pops: a 45 Hz thump decaying in 30 ms, 15 ms before chosen syllables
static std::vector<long> addPops (Sig& x, const Take& tk, int count, uint32_t seed)
{
    std::vector<long> out; (void) seed;
    for (size_t i = 2; i < tk.syl.size() && (int) out.size() < count; i += 5)
    {
        const long a = tk.syl[i].a - (long) (0.015 * SR);
        for (long k = 0; k < (long) (0.15 * SR); ++k) x[(size_t) (a + k)] += 0.45 * std::sin (2 * kPi * 45.0 * k / SR) * std::exp (-k / (0.03 * SR));
        out.push_back (a);
    }
    return out;
}
// reverb: direct + exponentially decaying noise tail (RT), tail energy relDb against the direct
static Sig addReverb (const Sig& x, double rt, double relDb, uint32_t seed)
{
    const int L = (int) (1.5 * SR);
    Sig ir ((size_t) L, 0.0);
    std::mt19937 r (seed); std::normal_distribution<double> g (0.0, 1.0);
    double e = 0;
    for (int i = (int) (0.005 * SR); i < L; ++i) { ir[(size_t) i] = g (r) * std::exp (-6.9078 * i / (rt * SR)); e += ir[(size_t) i] * ir[(size_t) i]; }
    const double k = std::pow (10.0, relDb / 20.0) / std::sqrt (e);
    for (auto& v : ir) v *= k;
    ir[0] = 1.0;
    // FFT convolution (overlap-add)
    const int B = 1 << 17, seg = B - L;
    exo::Fft fft; fft.init (B);
    Sig hr (B, 0), hi (B, 0); for (int i = 0; i < L; ++i) hr[(size_t) i] = ir[(size_t) i];
    fft.run (hr.data(), hi.data(), false);
    Sig y (x.size() + L, 0.0);
    for (size_t s = 0; s < x.size(); s += seg)
    {
        Sig ar (B, 0), ai (B, 0);
        for (int i = 0; i < seg && s + i < x.size(); ++i) ar[(size_t) i] = x[s + i];
        fft.run (ar.data(), ai.data(), false);
        for (int i = 0; i < B; ++i) { const double re = ar[i] * hr[i] - ai[i] * hi[i], im = ar[i] * hi[i] + ai[i] * hr[i]; ar[i] = re; ai[i] = im; }
        fft.run (ar.data(), ai.data(), true);
        for (int i = 0; i < B && s + i < y.size(); ++i) y[s + i] += ar[(size_t) i] / B;
    }
    y.resize (x.size());
    return y;
}

//==============================================================================
// running the engine
struct Result { std::vector<Sig> out; bool bad = false; double peak = 0; View view; Verdict verdict; double cpu = 0; int latency = 0; };

static Result run (const std::vector<Sig>& in, const std::vector<float>& p, double sr = SR, int nIn = -1, bool align = true,
                   std::vector<float>* fixP = nullptr)
{
    Result r;
    const int nc = (int) in.size();
    if (nIn < 0) nIn = nc;
    auto d = std::make_unique<Dsp>();
    d->prepare (sr);
    d->setOutput (nc >= 8 ? sk::OutMode::surround71 : (nc >= 6 ? sk::OutMode::surround51 : sk::OutMode::stereo), 0);
    d->setParams (p.data());
    const int lat = d->getLatencySamples();
    r.latency = lat;
    const long n = (long) in[0].size();
    const int outCh = nc == 1 ? 2 : nc;
    r.out.assign ((size_t) outCh, Sig ((size_t) n, 0.0));
    VerdictKeeper keeper;
    const long vstep = (long) (0.1 * sr);
    double x[8], o[8];
    const auto t0 = std::chrono::steady_clock::now();
    const long total = align ? n + lat : n;
    for (long i = 0; i < total; ++i)
    {
        for (int c = 0; c < 8; ++c) x[c] = (c < nc && i < n) ? in[(size_t) c][(size_t) i] : 0.0;
        d->processMulti (x, nIn, o);
        const long j = align ? i - lat : i;
        if (j >= 0)
            for (int c = 0; c < outCh; ++c)
            {
                const double v = o[c];
                if (! std::isfinite (v)) r.bad = true;
                r.peak = std::max (r.peak, std::abs (v));
                r.out[(size_t) c][(size_t) j] = v;
            }
        if (i < n && i % vstep == vstep - 1)
        {
            d->fillView (r.view);
            r.verdict = keeper.update (r.view, p.data(), 0.1);
        }
    }
    r.cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / (total / sr);   // r.view is the one the last verdict saw
    (void) fixP;
    return r;
}
static Result run1 (const Sig& x, const std::vector<float>& p, double sr = SR) { return run ({ x, x }, p, sr); }

// band energy (dB) of a signal over sample regions, through a band-pass made of biquads
static Sig bandpass (const Sig& x, double lo, double hi, double sr = SR)
{
    Sig y (x.size());
    exo::Bq a, b, c, dd;
    if (lo > 0) { a.setHp (sr, lo, 0.5412); b.setHp (sr, lo, 1.3066); }
    if (hi > 0) { c.setLp (sr, hi, 0.5412); dd.setLp (sr, hi, 1.3066); }
    for (size_t i = 0; i < x.size(); ++i) { double v = x[i]; if (lo > 0) v = b.run (a.run (v)); if (hi > 0) v = dd.run (c.run (v)); y[i] = v; }
    return y;
}
template <class F> static double regionDb (const Sig& x, F pick)
{
    double e = 0; long cnt = 0;
    for (long i = 0; i < (long) x.size(); ++i) if (pick (i)) { e += x[(size_t) i] * x[(size_t) i]; ++cnt; }
    return 10.0 * std::log10 (e / std::max (1L, cnt) + 1e-30);
}
static double toneAmp (const Sig& v, double f, long a, long b)
{
    double c = 0, s = 0;
    for (long i = a; i < b; ++i) { const double ph = 2 * kPi * f * i / SR; c += v[(size_t) i] * std::cos (ph); s += v[(size_t) i] * std::sin (ph); }
    return 2.0 * std::sqrt (c * c + s * s) / (b - a);
}
static void printVerdict (const Verdict& v)
{
    printf ("    verdict: %s (remaining %d, found %d)\n", v.headline, v.remaining, v.found);
    for (int i = 0; i < v.n; ++i) printf ("      - %s  [%s]\n", v.line[i].text, v.line[i].fixLabel);
}
static void printHeard (const View& v)
{
    printf ("    heard:");
    for (int k = 0; k < kNumKinds; ++k) printf (" %s=%d/%d/%d%s", kKindNames[k], v.heard[k].count, v.heard[k].recent, v.heard[k].remain, v.heard[k].found ? "*" : "");
    printf ("\n    hum %d Hz (%.3f) found %d over %.1f dB remain %.1f dB | floor in %.1f out %.1f | speech %.1f | rt in %.2f out %.2f (%d)\n",
            v.humBase, v.humHz, v.humFound, v.humOverDb, v.humRemainDb, v.floorInDb, v.floorOutDb, v.speechDb, v.rtIn, v.rtOut, v.rtSegments);
}

//==============================================================================
int main (int argc, char** argv)
{
    // optional: t_exo <seed> <f0> renders another voice (the defaults are the reported run)
    const uint32_t seed = argc > 1 ? (uint32_t) std::atoi (argv[1]) : 7u;
    const double f0 = argc > 2 ? std::atof (argv[2]) : 125.0;
    printf ("Exorcist offline test (voice seed %u, f0 %.0f Hz)\n", seed, f0);
    const Take tk = makeVoice (24.0, f0, seed);
    const long n = (long) tk.x.size();
    printf ("  voice: %.1f s, %d syllables, %d phrase gaps, vowel rms %.1f dBFS\n", n / SR, (int) tk.syl.size(), (int) tk.gaps.size(), db (tk.vowelRms));
    Sig clean = tk.x; addWhite (clean, -80.0, 11);

    // ---------------------------------------------------------------- 1. transparency
    printf ("[1] everything at 0: bit-exact after the latency, every layout\n");
    {
        Sig mix = clean; addHum (mix, 50.0, -40.0, 6); addWhite (mix, -50.0, 3); addClicks (mix, tk, 10, 5);
        for (int nc : { 1, 2, 6, 8 })
        {
            std::vector<Sig> in ((size_t) nc);
            for (int c = 0; c < nc; ++c) { in[(size_t) c] = c == 2 || nc <= 2 ? mix : clean; for (auto& v : in[(size_t) c]) v *= (1.0 - 0.1 * c); }
            const auto r = run (in, zeros());
            long diff = 0;
            for (int c = 0; c < (int) r.out.size(); ++c)
                for (long i = 0; i < n; ++i) if (r.out[(size_t) c][(size_t) i] != in[(size_t) (nc == 1 ? 0 : c)][(size_t) i]) ++diff;
            CHECK (diff == 0 && ! r.bad, "%d ch: %ld samples differ", nc, diff);
            printf ("    %d ch: %ld samples differ, latency %d\n", nc, diff, r.latency);
        }
    }

    // ---------------------------------------------------------------- 2. latency
    printf ("[2] latency constant and as reported\n");
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        Dsp d; d.prepare (sr); auto p = zeros(); d.setParams (p.data());
        const int lat = d.getLatencySamples();
        double o[8]; long at = -1;
        for (long i = 0; i < lat + 4000; ++i)
        {
            const double x = i == 1000 ? 0.5 : 0.0; const double in[8] = { x, x };
            d.processMulti (in, 2, o);
            if (o[0] == 0.5) at = i - 1000;
        }
        // with the default settings, on speech: correlation peak at the latency
        Dsp e; e.prepare (sr); auto q = defaults(); e.setParams (q.data());
        const Take t2 = makeVoice (4.0, 125.0, 3, sr);
        std::vector<double> out (t2.x.size());
        for (size_t i = 0; i < t2.x.size(); ++i) { const double in[8] = { t2.x[i], t2.x[i] }; e.processMulti (in, 2, o); out[i] = o[0]; }
        int best = 0; double bv = -1e30;
        for (int l = lat - 300; l <= lat + 300; ++l)
        {
            double s = 0; for (size_t i = 20000; i + l < t2.x.size(); i += 3) s += t2.x[i] * out[i + (size_t) l];
            if (s > bv) { bv = s; best = l; }
        }
        CHECK (at == lat, "sr %.0f: impulse at %ld, reported %d", sr, at, lat);
        CHECK (std::abs (best - lat) <= 1, "sr %.0f: speech correlation peak %d vs %d", sr, best, lat);
        printf ("    %.0f Hz: reported %d (%.1f ms, FFT %d), impulse at %ld, speech peak at %d\n", sr, lat, 1000.0 * lat / sr, d.fftSize(), at, best);
    }

    // ---------------------------------------------------------------- the haunted take
    Sig haunted = clean;
    addHum (haunted, 50.0, -42.0, 6);
    addWhite (haunted, -52.0, 21);
    const auto clickPos = addClicks (haunted, tk, 16, 31);
    const auto breaths = addBreaths (haunted, tk, 8, -18.0, 41);
    const auto esses = addEss (haunted, tk, 20, 2.0, 51);
    const auto pops = addPops (haunted, tk, 6, 61);
    printf ("  haunted take: hum 50 Hz -42 dBFS, white -52 dBFS, %d clicks, %d breaths, %d harsh S, %d pops\n",
            (int) clickPos.size(), (int) breaths.size(), (int) esses.size(), (int) pops.size());

    // ---------------------------------------------------------------- 3. determinism + CPU
    printf ("[3] determinism and CPU (stereo, 48 kHz, default)\n");
    {
        const auto a = run1 (haunted, defaults());
        const auto b = run1 (haunted, defaults());
        long diff = 0; for (long i = 0; i < n; ++i) if (a.out[0][(size_t) i] != b.out[0][(size_t) i] || a.out[1][(size_t) i] != b.out[1][(size_t) i]) ++diff;
        CHECK (diff == 0, "two runs differ in %ld samples", diff);
        CHECK (a.cpu < 0.08, "CPU %.1f %% of one core", 100 * a.cpu);
        printf ("    runs identical: %s; CPU %.2f %% of one core\n", diff == 0 ? "yes" : "NO", 100 * std::min (a.cpu, b.cpu));
    }

    // ---------------------------------------------------------------- 4. layouts
    printf ("[4] layouts 1 / 2 / 6 / 8 (default; voice on C for surround)\n");
    for (int nc : { 1, 2, 6, 8 })
    {
        std::vector<Sig> in ((size_t) nc);
        for (int c = 0; c < nc; ++c)
        {
            if (nc <= 2 || c == 2) in[(size_t) c] = haunted;
            else { in[(size_t) c] = Sig ((size_t) n, 0.0); addWhite (in[(size_t) c], -52.0, 100 + c); }
        }
        const auto r = run (in, defaults());
        CHECK (! r.bad, "%d ch: NaN/inf", nc);
        CHECK (r.peak <= std::pow (10.0, -1.0 / 20.0) + 1e-6, "%d ch: peak %.2f dBFS over the ceiling", nc, db (r.peak));
        // noise in the gaps on every output channel
        double worst = 1e9;
        for (int c = 0; c < (int) r.out.size(); ++c)
        {
            const Sig& src = in[(size_t) (nc == 1 ? 0 : c)];
            auto gap = [&] (long i) { return i > 4 * SR && ! inSpeech (tk, i, 0.15); };
            const double red = regionDb (src, gap) - regionDb (r.out[(size_t) c], gap);
            worst = std::min (worst, red);
        }
        bool same = true;
        if (nc == 1) for (long i = 0; i < n; ++i) if (r.out[0][(size_t) i] != r.out[1][(size_t) i]) same = false;
        CHECK (worst > 6.0, "%d ch: gap noise reduced only %.1f dB on some channel", nc, worst);
        if (nc == 1) CHECK (same, "mono: L and R differ");
        printf ("    %d ch: peak %.1f dBFS, gap noise down at least %.1f dB on every channel%s, CPU %.2f %%\n", nc, db (r.peak), worst, nc == 1 ? (same ? ", L = R" : ", L != R") : "", 100 * r.cpu);
        if (nc == 8) CHECK (r.cpu < 0.2, "8 ch CPU %.1f %%", 100 * r.cpu);
    }

    // ---------------------------------------------------------------- 5. hum
    printf ("[5] hum (default settings)\n");
    for (double f : { 50.0, 59.9 })
    {
        Sig x = clean; addHum (x, f, -40.0, 6); addWhite (x, -70.0, 9);
        const auto r = run1 (x, defaults());
        const long a = (long) (8 * SR), b = n - (long) SR;
        double worst = 1e9;
        for (int h = 1; h <= 3; ++h)
        {
            const double in = toneAmp (x, f * h, a, b), out = toneAmp (r.out[0], f * h, a, b);
            worst = std::min (worst, db (in) - db (out));
            printf ("    %.1f Hz x%d: %.1f -> %.1f dBFS (%.1f dB)\n", f, h, db (in), db (out), db (in) - db (out));
        }
        CHECK (worst >= 20.0, "hum %.1f: only %.1f dB at a harmonic", f, worst);
        CHECK (r.view.humBase == (f < 55 ? 50 : 60) && std::abs (r.view.humHz - f) < 0.05, "hum %.1f: found %d Hz at %.3f", f, r.view.humBase, r.view.humHz);
        printf ("    found %d Hz, tracked %.3f Hz, %d harmonics, notching %d\n", r.view.humBase, r.view.humHz, r.view.humFound, r.view.humNotched);
    }

    // ---------------------------------------------------------------- 6. hiss
    printf ("[6] hiss (default settings)\n");
    for (int kind = 0; kind < 3; ++kind)
    {
        Sig x = clean;
        const double lvl = kind == 0 ? -50.0 : (kind == 1 ? -40.0 : -45.0);
        if (kind < 2) addWhite (x, lvl, 13 + kind); else addPink (x, lvl, 15);
        const auto r = run1 (x, defaults());
        auto gap = [&] (long i) { return i > 4 * SR && ! inSpeech (tk, i, 0.15); };
        auto core = [&] (long i) { for (auto& s : tk.syl) if (i >= s.a + (long) (0.03 * SR) && i < s.b) return i > 4 * SR; return false; };
        const double red = regionDb (x, gap) - regionDb (r.out[0], gap);
        const double vchg = regionDb (r.out[0], core) - regionDb (x, core);
        CHECK (red >= 8.0, "%s %.0f: noise down only %.1f dB", kind < 2 ? "white" : "pink", lvl, red);
        CHECK (std::abs (vchg) < 1.0, "voice level changed %.2f dB", vchg);
        printf ("    %s %.0f dBFS: noise in gaps -%.1f dB, voice level %+.2f dB, floor read %.1f dBFS\n", kind < 2 ? "white" : "pink", lvl, red, vchg, r.view.floorInDb);
    }

    // ---------------------------------------------------------------- 7. clicks
    printf ("[7] clicks (Mouth clicks only)\n");
    {
        Sig x = clean; const auto pos = addClicks (x, tk, 20, 77);
        const auto r = run1 (x, only ({ { pMouthClicks, 50 } }));
        // per click: the peak of what differs from the clean voice, before and after (a click is heard by its spike)
        double worstPk = 1e9, ein = 0, eout = 0, gapIn = 0, gapOut = 0;
        for (long p : pos)
        {
            double pi = 0, po = 0, ei = 0, eo = 0;
            for (long i = p - 48; i < p + 72; ++i)
            {
                const double di = x[(size_t) i] - clean[(size_t) i], dO = r.out[0][(size_t) i] - clean[(size_t) i];
                pi = std::max (pi, std::abs (di)); po = std::max (po, std::abs (dO)); ei += di * di; eo += dO * dO;
            }
            worstPk = std::min (worstPk, db (pi) - db (po));
            ein += ei; eout += eo;
            if (! inSpeech (tk, p, 0.12)) { gapIn += ei; gapOut += eo; }
        }
        const double red = 10 * std::log10 (ein / std::max (eout, 1e-30)), redGap = 10 * std::log10 (gapIn / std::max (gapOut, 1e-30));
        const int cnt = r.view.heard[kClicks].count;
        // over speech the click's band is cut (its part under 3 kHz stays): about 11-12 dB at worst
        CHECK (worstPk >= 10.0, "a click's spike is down only %.1f dB", worstPk);
        CHECK (redGap >= 30.0, "clicks in pauses down only %.1f dB", redGap);
        CHECK (std::abs (cnt - 20) <= 2, "clicks counted %d of 20", cnt);
        // and the clean voice gets none
        const auto rc = run1 (clean, only ({ { pMouthClicks, 100 } }));
        CHECK (rc.view.heard[kClicks].count <= 1, "clean voice: %d clicks found", rc.view.heard[kClicks].count);
        printf ("    every click's spike down >= %.1f dB; click energy -%.1f dB overall, -%.1f dB in pauses (over speech its band is cut, what it has under 3 kHz stays); counted %d of 20 (remain %d); clean voice: %d found\n",
                worstPk, red, redGap, cnt, r.view.heard[kClicks].remain, rc.view.heard[kClicks].count);
    }

    // ---------------------------------------------------------------- 8. breaths
    printf ("[8] breaths (default)\n");
    {
        Sig x = clean; addWhite (x, -70.0, 5); const auto br = addBreaths (x, tk, 8, -18.0, 88);
        const auto r = run1 (x, defaults());
        auto inB = [&] (long i) { for (auto& b : br) if (i >= b.first && i < b.second) return true; return false; };
        auto core = [&] (long i) { for (auto& s : tk.syl) if (i >= s.a + (long) (0.03 * SR) && i < s.b) return true; return false; };
        const double red = regionDb (x, inB) - regionDb (r.out[0], inB);
        const double vchg = regionDb (r.out[0], core) - regionDb (x, core);
        CHECK (red >= 6.0, "breaths reduced only %.1f dB", red);
        CHECK (std::abs (r.view.heard[kBreaths].count - (int) br.size()) <= 1, "breaths counted %d of %d", r.view.heard[kBreaths].count, (int) br.size());
        CHECK (std::abs (vchg) < 0.5, "voice changed %.2f dB", vchg);
        auto w = defaults(); w[pVoiceType] = 3;
        const auto rw = run1 (x, w);
        const double redW = regionDb (x, inB) - regionDb (rw.out[0], inB);
        printf ("    breaths -%.1f dB, counted %d of %d (remain %d), voice %+.2f dB; Whisper: breaths -%.1f dB (noise reduction only), counted %d\n",
                red, r.view.heard[kBreaths].count, (int) br.size(), r.view.heard[kBreaths].remain, vchg, redW, rw.view.heard[kBreaths].count);
    }

    // ---------------------------------------------------------------- 9. harsh S
    printf ("[9] harsh S (default)\n");
    {
        Sig x = clean; const auto es = addEss (x, tk, 24, 4.0, 99);
        const auto r = run1 (x, defaults());
        auto inS = [&] (long i) { for (auto& s : es) if (i >= s.first && i < s.second) return true; return false; };
        const Sig bi = bandpass (x, 4500, 10000), bo = bandpass (r.out[0], 4500, 10000);
        const double red = regionDb (bi, inS) - regionDb (bo, inS);
        CHECK (red >= 3.0, "S energy reduced only %.1f dB", red);
        CHECK (std::abs (r.view.heard[kHarshS].count - (int) es.size()) <= 3, "S counted %d of %d", r.view.heard[kHarshS].count, (int) es.size());
        auto cr = defaults(); cr[pVoiceType] = 4;
        const auto rc = run1 (x, cr);
        const double redC = regionDb (bi, inS) - regionDb (bandpass (rc.out[0], 4500, 10000), inS);
        printf ("    S band in the S -%.1f dB, counted %d of %d (remain %d); Creature (no de-ess): -%.1f dB (noise reduction only)\n",
                red, r.view.heard[kHarshS].count, (int) es.size(), r.view.heard[kHarshS].remain, redC);
    }

    // ---------------------------------------------------------------- 10. plosives
    printf ("[10] plosives (default)\n");
    {
        Sig x = clean; const auto pp = addPops (x, tk, 8, 1);
        const auto r = run1 (x, defaults());
        auto inP = [&] (long i) { for (long p : pp) if (i >= p && i < p + (long) (0.1 * SR)) return true; return false; };
        const Sig li = bandpass (x, 0, 100), lo = bandpass (r.out[0], 0, 100);
        const double red = regionDb (li, inP) - regionDb (lo, inP);
        CHECK (red >= 6.0, "pops reduced only %.1f dB", red);
        CHECK (std::abs (r.view.heard[kPlosives].count - (int) pp.size()) <= 1, "pops counted %d of %d", r.view.heard[kPlosives].count, (int) pp.size());
        printf ("    low band in the pops -%.1f dB, counted %d of %d (remain %d)\n", red, r.view.heard[kPlosives].count, (int) pp.size(), r.view.heard[kPlosives].remain);
    }

    // ---------------------------------------------------------------- 11. room
    printf ("[11] room (RT 0.7 s, tail -3 dB against the direct)\n");
    {
        Sig wet = addReverb (tk.x, 0.7, -3.0, 5); addWhite (wet, -80.0, 6);
        auto tail = [&] (long i)
        {
            if (i < 4 * SR) return false;
            for (auto& g : tk.gaps) if (i >= g.first + (long) (0.10 * SR) && i < g.first + (long) (0.40 * SR)) return true;
            return false;
        };
        auto core = [&] (long i) { for (auto& s : tk.syl) if (i >= s.a + (long) (0.03 * SR) && i < s.b) return i > 4 * SR; return false; };
        const auto r0 = run1 (wet, defaults());
        const auto r = run1 (wet, only ({ { pRoomReduce, 60 } }));
        const double red = regionDb (wet, tail) - regionDb (r.out[0], tail);
        const double red0 = regionDb (wet, tail) - regionDb (r0.out[0], tail);
        const double vchg = regionDb (r.out[0], core) - regionDb (wet, core);
        CHECK (red >= 3.0, "tail reduced only %.1f dB", red);
        CHECK (r.view.rtIn > 0.4 && r.view.rtIn < 1.2, "RT read %.2f s (0.7)", r.view.rtIn);
        CHECK (vchg > -2.0, "voice down %.2f dB", vchg);
        // the verdict on the room, and its fix
        bool roomLine = false; for (int i = 0; i < r0.verdict.n; ++i) roomLine |= r0.verdict.line[i].kind == kRoom;
        auto qf = defaults(); for (int i = 0; i < r0.verdict.n; ++i) applyFix (r0.verdict.line[i], qf.data());
        const auto rf = run1 (wet, qf);
        bool roomAfter = false; for (int i = 0; i < rf.verdict.n; ++i) roomAfter |= rf.verdict.line[i].kind == kRoom;
        CHECK (roomLine && ! roomAfter, "room verdict: line %d, after the fix %d", (int) roomLine, (int) roomAfter);
        printf ("    default: %s, RT out %.2f s; after its fix (roomReduce %g): %s, RT out %.2f s\n", r0.verdict.headline, r0.view.rtOut, qf[pRoomReduce], rf.verdict.headline, rf.view.rtOut);
        printVerdict (r0.verdict);
        printHeard (r0.view);
        const auto rd = run1 (clean, only ({ { pRoomReduce, 100 } }));
        double dmax = 0; for (long i = 0; i < n; ++i) dmax = std::max (dmax, std::abs (rd.out[0][(size_t) i] - clean[(size_t) i]));
        CHECK (rd.view.rtIn < 0.35, "dry voice: RT read %.2f", rd.view.rtIn);
        printf ("    Room 60%%: tail -%.1f dB (default 20%%: -%.1f dB), voice %+.2f dB, RT read in %.2f s out %.2f s; dry voice at 100%%: RT %.2f, max change %.1f dBFS\n",
                red, red0, vchg, r.view.rtIn, r.view.rtOut, rd.view.rtIn, db (dmax));
    }

    // ---------------------------------------------------------------- 12. clean voice
    printf ("[12] clean voice through the default preset\n");
    double cleanErrDb = 0;
    {
        const auto r = run1 (clean, defaults());
        double e = 0, s = 0;
        for (long i = (long) SR; i < n; ++i) { const double d = r.out[0][(size_t) i] - clean[(size_t) i]; e += d * d; s += clean[(size_t) i] * clean[(size_t) i]; }
        cleanErrDb = 10 * std::log10 (e / s);
        CHECK (cleanErrDb < -25.0, "clean voice differs by %.1f dB", cleanErrDb);
        CHECK (r.verdict.state == vAllClean, "clean voice verdict: %s", r.verdict.headline);
        int flagged = 0; for (int k = 0; k < kNumKinds; ++k) if (r.view.heard[k].found) ++flagged;
        CHECK (flagged == 0, "clean voice: %d hauntings found", flagged);
        printf ("    difference %.1f dB under the voice; verdict %s; found %d\n", cleanErrDb, r.verdict.headline, flagged);
        printHeard (r.view);
        // other voices
        for (double f0 : { 220.0, 300.0 })
        {
            const Take t2 = makeVoice (16.0, f0, 17); Sig c2 = t2.x; addWhite (c2, -80.0, 2);
            auto p = defaults(); p[pVoiceType] = f0 < 250 ? 1 : 2;
            const auto r2 = run1 (c2, p);
            double e2 = 0, s2 = 0; for (size_t i = (size_t) SR; i < c2.size(); ++i) { const double d = r2.out[0][i] - c2[i]; e2 += d * d; s2 += c2[i] * c2[i]; }
            CHECK (10 * std::log10 (e2 / s2) < -25.0 && r2.verdict.state == vAllClean, "clean f0 %.0f: %.1f dB, %s", f0, 10 * std::log10 (e2 / s2), r2.verdict.headline);
            printf ("    clean f0 %.0f Hz (%s): difference %.1f dB, verdict %s\n", f0, kVoiceNames[(int) p[pVoiceType]], 10 * std::log10 (e2 / s2), r2.verdict.headline);
        }
    }

    // ---------------------------------------------------------------- 13. verdict, counts, fixes
    printf ("[13] verdict on the haunted take, then its fixes\n");
    {
        auto p = defaults();
        p[pHumDepth] = 30; p[pHissReduce] = 20; p[pBreathReduce] = 3; p[pMouthClicks] = 0; p[pDeEss] = 0; p[pDePlosive] = 0;   // a weak start
        const auto r = run1 (haunted, p);
        printHeard (r.view);
        printVerdict (r.verdict);
        const View& v = r.view;
        CHECK (v.humBase == 50, "hum not found");
        // a click inside a loud S is masked (and not heard either): at least 80 % found, none invented
        CHECK (v.heard[kClicks].count >= (int) (0.8 * clickPos.size()) && v.heard[kClicks].count <= (int) clickPos.size() + 1, "clicks %d of %d", v.heard[kClicks].count, (int) clickPos.size());
        CHECK (std::abs (v.heard[kBreaths].count - (int) breaths.size()) <= 1, "breaths %d of %d", v.heard[kBreaths].count, (int) breaths.size());
        CHECK (std::abs (v.heard[kHarshS].count - (int) esses.size()) <= 3, "harsh S %d of %d", v.heard[kHarshS].count, (int) esses.size());
        CHECK (std::abs (v.heard[kPlosives].count - (int) pops.size()) <= 1, "pops %d of %d", v.heard[kPlosives].count, (int) pops.size());
        CHECK (v.floorInDb > -56 && v.floorInDb < -48, "floor read %.1f (white -52)", v.floorInDb);
        CHECK (r.verdict.state == vHaunted || r.verdict.state == vRemain, "verdict %s", r.verdict.headline);
        // fixes: twice (idempotent), then run again
        auto q = p;
        for (int i = 0; i < r.verdict.n; ++i) applyFix (r.verdict.line[i], q.data());
        // idempotent: the same view with the fixed settings asks for nothing more on those lines
        bool idem = true;
        for (int i = 0; i < r.verdict.n; ++i)
        {
            FixTarget ft[3]; char lab[32];
            const int nf = makeFix (r.verdict.line[i].kind, r.view, q.data(), ft, lab, sizeof (lab));
            if (nf != 0) { idem = false; printf ("      %s asks again: %s -> %g\n", kKindNames[r.verdict.line[i].kind], kParams[ft[0].param].id, ft[0].value); }
        }
        CHECK (idem, "fixes are not idempotent");
        printf ("    after the fixes:");
        for (int i = 0; i < kNumParams; ++i) if (q[(size_t) i] != p[(size_t) i]) printf (" %s=%g", kParams[i].id, q[(size_t) i]);
        printf ("\n");
        const auto r2 = run1 (haunted, q);
        printHeard (r2.view);
        printVerdict (r2.verdict);
        CHECK (r2.verdict.remaining < r.verdict.remaining, "fixes did not help: %d -> %d", r.verdict.remaining, r2.verdict.remaining);
        // the default preset on the haunted take
        const auto r3 = run1 (haunted, defaults());
        printf ("    default preset on the haunted take:\n");
        printVerdict (r3.verdict);
        auto q3 = defaults(); for (int i = 0; i < r3.verdict.n; ++i) applyFix (r3.verdict.line[i], q3.data());
        const auto r4 = run1 (haunted, q3);
        printf ("    ... after its fixes:\n");
        printVerdict (r4.verdict);
        CHECK (r4.verdict.remaining <= r3.verdict.remaining, "default fixes made it worse");
    }

    // ---------------------------------------------------------------- 14. listen
    printf ("[14] Listen: what I removed + the output = the input (aligned)\n");
    {
        auto p = defaults(); p[pCeiling] = 0;
        const auto a = run1 (haunted, p);
        p[pListen] = 1;
        const auto b = run1 (haunted, p);
        double err = 0, sig = 0;
        for (long i = (long) SR; i < n; ++i) { const double d = a.out[0][(size_t) i] + b.out[0][(size_t) i] - haunted[(size_t) i]; err = std::max (err, std::abs (d)); sig = std::max (sig, std::abs (b.out[0][(size_t) i])); }
        CHECK (err < 1e-9, "removed + out - in = %.2e", err);
        printf ("    max |removed + out - in| = %.1e, removed peaks at %.1f dBFS\n", err, db (sig));
    }

    // ---------------------------------------------------------------- 15. presets and voice types
    printf ("[15] every preset on the haunted take\n");
    {
        const auto& ps = presets();
        CHECK (ps.size() >= 18, "only %d presets", (int) ps.size());
        for (const auto& pr : ps)
        {
            const auto p = sk::presetValues (pr, kParams, kNumParams);
            const auto r = run1 (haunted, p);
            const double ceil = std::pow (10.0, p[pCeiling] / 20.0);
            auto all = [&] (long i) { return i > 2 * SR; };
            const double lvl = regionDb (r.out[0], all) - regionDb (haunted, all);
            CHECK (! r.bad && r.peak <= ceil + 1e-6 && lvl > -12 && lvl < 6, "%s: bad %d peak %.2f dB level %+.1f", pr.name, (int) r.bad, db (r.peak), lvl);
            printf ("    %-22s level %+5.1f dB peak %5.1f dBFS  %s (%d)\n", pr.name, lvl, db (r.peak), r.verdict.headline, r.verdict.remaining);
        }
    }

    // ---------------------------------------------------------------- 16. other rates, render
    printf ("[16] 44.1 and 96 kHz, and the offline render\n");
    for (double sr : { 44100.0, 96000.0 })
    {
        SR = sr;
        const Take t2 = makeVoice (12.0, 125.0, 7, sr);
        Sig x = t2.x; addWhite (x, -50.0, 3); addHum (x, 60.0, -42.0, 4, sr);
        const auto r = run1 (x, defaults(), sr);
        auto gap = [&] (long i) { return i > 4 * sr && ! inSpeech (t2, i, 0.15); };
        const double red = regionDb (x, gap) - regionDb (r.out[0], gap);
        CHECK (! r.bad && red > 8.0 && r.view.humBase == 60, "%.0f Hz: noise -%.1f dB, hum %d", sr, red, r.view.humBase);
        printf ("    %.0f Hz: noise in gaps -%.1f dB, hum %d Hz, CPU %.2f %%\n", sr, red, r.view.humBase, 100 * r.cpu);
        SR = 48000.0;
    }
    {
        // hum, hiss and clicks (the property: the first pass primes the start)
        Sig take = clean; addHum (take, 50.0, -42.0, 6); addWhite (take, -52.0, 21); addClicks (take, tk, 16, 31);
        std::vector<std::vector<float>> in (2, std::vector<float> ((size_t) n)), out;
        for (long i = 0; i < n; ++i) in[0][(size_t) i] = in[1][(size_t) i] = (float) take[(size_t) i];
        const auto p = defaults();
        const bool ok = renderTake (p.data(), in, 48000.0, false, out);
        // from 0.3 s: the hum notches are only a few Hz wide and take about 0.2 s to build up from silence
        auto early = [&] (long i) { return i > 0.3 * SR && i < 3 * SR && ! inSpeech (tk, i, 0.15); };
        Sig o0 (out[0].begin(), out[0].end());
        const double red = regionDb (take, early) - regionDb (o0, early);
        CHECK (ok && (long) out[0].size() == n && red > 8.0, "render: ok %d, length %ld, early noise -%.1f dB", (int) ok, (long) out[0].size(), red);
        std::vector<std::vector<float>> rem;
        renderTake (p.data(), in, 48000.0, true, rem);
        double e = 0; for (long i = 0; i < n; ++i) e = std::max (e, std::abs ((double) rem[0][(size_t) i] + out[0][(size_t) i] - in[0][(size_t) i]));
        CHECK (e < 1e-5, "render removed + clean != in (%.1e)", e);
        printf ("    renderTake: %ld samples, 0.3 s to 3 s already cleaned (gap noise -%.1f dB); removed + clean = in within %.1e\n", (long) out[0].size(), red, e);
    }

    // ---------------------------------------------------------------- 17. jumps
    printf ("[17] parameter jumps every 0.5 s (every control, Voice type, Listen): no clicks\n");
    {
        Dsp d; d.prepare (SR); auto p = defaults(); d.setParams (p.data());
        std::mt19937 rng (5);
        Sig sm = clean; addHum (sm, 50.0, -42.0, 6); addWhite (sm, -52.0, 21);   // no clicks of its own
        double o[8], prev = 0, worstJump = 0, inJump = 0, prevIn = 0; bool bad = false;
        const int lat = d.getLatencySamples();
        for (long i = 0; i < n; ++i)
        {
            if (i % (long) (0.5 * SR) == 0 && i > 0)
            {
                for (int k = 0; k < kNumParams; ++k)
                {
                    if (k == pCeiling) continue;
                    const auto& pi = kParams[k];
                    float v = pi.lo + (pi.hi - pi.lo) * std::uniform_real_distribution<float> (0, 1) (rng);
                    if (pi.kind != 0) v = std::round (v);
                    p[(size_t) k] = v;
                }
                p[pOutput] = 0; p[pListen] = (i / (long) (0.5 * SR)) % 4 == 3 ? 1.0f : 0.0f;
                d.setParams (p.data());
            }
            const double in[8] = { sm[(size_t) i], sm[(size_t) i] };
            d.processMulti (in, 2, o);
            if (! std::isfinite (o[0])) bad = true;
            if (i > lat + 10) worstJump = std::max (worstJump, std::abs (o[0] - prev));
            if (i > 10) inJump = std::max (inJump, std::abs (sm[(size_t) i] - prevIn));
            prev = o[0]; prevIn = sm[(size_t) i];
        }
        CHECK (! bad && worstJump < 1.2 * inJump, "jumps: bad %d, worst step %.3f (input's %.3f)", (int) bad, worstJump, inJump);
        printf ("    largest sample-to-sample step %.3f (the input's own largest %.3f), no NaN: %s\n", worstJump, inJump, bad ? "NO" : "yes");
    }


    // ---------------------------------------------------------------- 18. Strength and SFX (2.0.0)
    printf ("[18] Strength and the SFX voice types\n");
    {
        Sig x = clean; addWhite (x, -45.0, 31);
        auto gap = [&] (long i) { return i > 4 * SR && ! inSpeech (tk, i, 0.15); };
        double prev = 0.0;
        for (float s : { 100.0f, 140.0f, 200.0f })
        {
            auto p = defaults(); p[pStrength] = s;
            const auto r = run1 (x, p);
            const double red = regionDb (x, gap) - regionDb (r.out[0], gap);
            printf ("    Strength %3.0f%%: noise in gaps -%.1f dB\n", s, red);
            CHECK (red > prev + 2.0 || prev == 0.0, "Strength %.0f took only %.1f dB (%.1f at the step before)", s, red, prev);
            prev = red;
        }
        // an SFX hit over a noise floor: the hit (a thump with a crack) keeps its peak and level, the floor goes down
        Sig h ((size_t) (6.0 * SR), 0.0); std::mt19937 rr (5);
        for (long k = 0; k < 4; ++k)
        {
            const long o = (long) ((0.5 + 1.4 * (double) k) * SR);
            for (long i = 0; i < (long) (0.6 * SR); ++i)
            {
                const double tt = (double) i / SR;
                h[(size_t) (o + i)] += 0.7 * std::sin (6.2831853 * 90.0 * tt) * std::exp (-tt / 0.12) + 0.5 * ((double) (rr() % 20001) / 10000.0 - 1.0) * std::exp (-tt / 0.01);
            }
        }
        Sig hn = h; addWhite (hn, -42.0, 77);
        auto hitRegion = [&] (long i) { for (long k = 0; k < 4; ++k) { const long o = (long) ((0.5 + 1.4 * (double) k) * SR); if (i >= o + (long) (0.02 * SR) && i < o + (long) (0.15 * SR)) return i > 2 * SR; } return false; };
        auto quiet = [&] (long i) { return i > 2 * SR && (i % (long) (1.4 * SR)) > (long) (0.62 * SR + 0.5 * SR) % (long) (1.4 * SR) - 1 && false; };
        (void) quiet;
        auto gap2 = [&] (long i) { for (long k = 0; k < 4; ++k) { const long o = (long) ((0.5 + 1.4 * (double) k) * SR); if (i >= o - (long) (0.4 * SR) && i < o + (long) (0.9 * SR)) return false; } return i > 3 * SR && i < 5.4 * SR; };
        for (int type : { 5, 6 })
        {
            auto p = zeros(); p[pVoiceType] = (float) type; p[pHissReduce] = 70; p[pHissFloor] = 20; p[pMouthClicks] = 60; p[pStrength] = 140;
            const auto r = run1 (hn, p);
            const double floorRed = regionDb (hn, gap2) - regionDb (r.out[0], gap2);
            const double hitChg = regionDb (r.out[0], hitRegion) - regionDb (hn, hitRegion);
            double pkIn = 0, pkOut = 0; for (long i = (long) (1.9 * SR); i < (long) (2.1 * SR); ++i) { pkIn = std::max (pkIn, std::abs (hn[(size_t) i])); pkOut = std::max (pkOut, std::abs (r.out[0][(size_t) i])); }
            printf ("    %s: floor between hits -%.1f dB, the hits %+.2f dB, a hit's peak %.2f -> %.2f\n", kVoiceNames[type], floorRed, hitChg, pkIn, pkOut);
            CHECK (floorRed >= 8.0, "%s: floor down only %.1f dB", kVoiceNames[type], floorRed);
            CHECK (std::abs (hitChg) < 1.5, "%s: the hits changed by %.2f dB", kVoiceNames[type], hitChg);
            CHECK (pkOut > 0.7 * pkIn, "%s: a hit's peak fell from %.2f to %.2f (taken for a click?)", kVoiceNames[type], pkIn, pkOut);
            CHECK (! r.bad, "%s: NaN", kVoiceNames[type]);
        }
    }

    // 2.6.0: how a take starts, silence between clips, Even-out's first seconds, FIX against Strength, odd channel counts
    printf ("[19] starts, gaps, Even-out, FIX and Strength (2.6.0)\n");
    {
        SR = 48000.0;
        auto runE = [] (Dsp& d, const Sig& in)
        {
            const int lat = d.getLatencySamples(); Sig out (in.size(), 0.0); double o[sk::MaxOut];
            for (size_t i = 0; i < in.size() + (size_t) lat; ++i) { const double v = i < in.size() ? in[i] : 0.0; d.process (v, v, o); if ((long) i >= lat) out[i - (size_t) lat] = o[0]; }
            return out;
        };
        auto lev = [] (const Sig& x, double a, double b) { double e = 0; const size_t i0 = (size_t) (a * SR), i1 = std::min (x.size(), (size_t) (b * SR)); for (size_t i = i0; i < i1; ++i) e += x[i] * x[i]; return db (std::sqrt (e / std::max<size_t> (1, i1 - i0))); };
        const auto def = defaults();
        // a clip that starts on a word
        auto tk = makeVoice (9.0, 160.0, 21);
        Sig clip (tk.x.begin() + tk.syl[0].a, tk.x.end()); addPink (clip, -60, 4);
        { auto d = std::make_unique<Dsp>(); d->prepare (SR); d->setParams (def.data()); const auto o = runE (*d, clip);
          const double q1 = lev (o, 0, .25) - lev (clip, 0, .25), q2 = lev (o, .25, .5) - lev (clip, .25, .5);
          printf ("    clip starting on a word: first quarter seconds %.1f, %.1f dB\n", q1, q2); CHECK (q1 > -1.0 && q2 > -1.0, "the first word is turned down (%.1f, %.1f dB)", q1, q2);
          // the host prepares again (a bounce): the noise it learned stays
          d->prepare (SR); d->setParams (def.data()); Sig nz ((size_t) (2 * SR), 0.0); addPink (nz, -60, 9); const auto o2 = runE (*d, nz);
          const double r = lev (o2, .05, .15) - lev (nz, .05, .15); printf ("    prepared again: noise at once %.1f dB\n", r); CHECK (r < -10.0, "forgot the noise on prepare (%.1f dB)", r); }
        // noise, a gap, noise
        for (int g = 0; g < 4; ++g)
        {
            Sig n ((size_t) (14 * SR), 0.0); addPink (n, -48, 5); std::mt19937 rg (3); std::normal_distribution<double> G (0.0, 1.0); std::uniform_real_distribution<double> U (-1.0, 1.0);
            const char* nm[] = { "digital silence", "16-bit dither", "a gate's floor (-80)", "0.3 s cuts" };
            if (g < 3) for (size_t i = (size_t) (4 * SR); i < (size_t) (7 * SR); ++i) n[i] = g == 0 ? 0.0 : (g == 1 ? std::round (U (rg)) / 32768.0 : 1e-4 * G (rg));
            else for (int c = 2; c < 12; c += 2) std::fill (n.begin() + (long) (c * SR), n.begin() + (long) ((c + .3) * SR), 0.0);
            auto d = std::make_unique<Dsp>(); d->prepare (SR); d->setParams (def.data()); const auto o = runE (*d, n);
            const double r = lev (o, 7.5, 7.95) - lev (n, 7.5, 7.95); printf ("    noise after %s: %.1f dB\n", nm[g], r); CHECK (r < -15.0, "hiss came back after %s (%.1f dB)", nm[g], r);
        }
        // noisy sound effects between silences are not noise (SFX hits); a long dither gap, then the noise comes back
        { Sig n ((size_t) (16 * SR), 0.0); std::mt19937 rg (8); std::normal_distribution<double> G (0.0, 0.05); for (int c = 1; c < 15; c += 3) for (size_t i = (size_t) (c * SR); i < (size_t) ((c + 1.2) * SR); ++i) n[i] = G (rg);
          auto p = def; for (const auto& pr : presets()) if (std::string (pr.name) == "SFX: Clean Hit") for (auto& kv : pr.values) p[(size_t) kv.first] = kv.second;
          auto d = std::make_unique<Dsp>(); d->prepare (SR); d->setParams (p.data()); const auto o = runE (*d, n); const double r = lev (o, 7, 8.2) - lev (n, 7, 8.2);
          printf ("    a burst of steam between silences (SFX hits): %.1f dB\n", r); CHECK (r > -2.0, "a noisy effect is taken for noise (%.1f dB)", r); }
        { Sig n ((size_t) (16 * SR), 0.0); addPink (n, -48, 5); std::mt19937 rg (3); std::uniform_real_distribution<double> U (-1.0, 1.0); for (size_t i = (size_t) (4 * SR); i < (size_t) (12 * SR); ++i) n[i] = std::round (U (rg)) / 32768.0;
          auto d = std::make_unique<Dsp>(); d->prepare (SR); d->setParams (def.data()); const auto o = runE (*d, n); const double r = lev (o, 13, 14) - lev (n, 13, 14);
          printf ("    noise after 8 s of dither: %.1f dB\n", r); CHECK (r < -15.0, "hiss came back after a long gap (%.1f dB)", r); }
        // a dropped word with no noise to learn stays as it is, all through
        { auto v = makeVoice (6.0, 160.0, 21); Sig w (v.x.begin() + v.syl[0].a, v.x.begin() + v.syl[0].a + (long) (1.2 * SR)); std::vector<std::vector<float>> in (1, std::vector<float> (w.begin(), w.end())), out; renderTake (def.data(), in, SR, false, out);
          Sig o (out[0].begin(), out[0].end()); double worst = 0; for (double t = 0; t < 1.15; t += .1) worst = std::min (worst, lev (o, t, t + .1) - lev (w, t, t + .1)); printf ("    a dropped 1.2 s phrase: at most %.1f dB\n", worst); CHECK (worst > -4.0, "a short dropped phrase is cut (%.1f dB)", worst); }
        // steady machines are learned too
        for (double f : { 83.0, 180.0 })
        {
            Sig n ((size_t) (6 * SR), 0.0); for (size_t i = 0; i < n.size(); ++i) for (int h = 1; h < 9; ++h) n[i] += 0.01 / h * std::sin (2 * kPi * f * h * (double) i / SR + h); addWhite (n, -65, 2);
            auto p = def; p[pVoiceType] = 6; auto d = std::make_unique<Dsp>(); d->prepare (SR); d->setParams (p.data()); const auto o = runE (*d, n);
            const double r = lev (o, 4, 5.5) - lev (n, 4, 5.5); printf ("    a %.0f Hz drone: %.1f dB\n", f, r); CHECK (r < -12.0, "a steady drone is not learned (%.1f dB)", r);
        }
        // Even-out: the first seconds against the rest
        { auto v = makeVoice (24.0, 125.0, 7); auto p = def; p[pEvenOut] = 60; auto q = def; Sig a, b;
          { auto d = std::make_unique<Dsp>(); d->prepare (SR); d->setParams (p.data()); a = runE (*d, v.x); } { auto d = std::make_unique<Dsp>(); d->prepare (SR); d->setParams (q.data()); b = runE (*d, v.x); }
          const double r = lev (a, .5, 6) - lev (b, .5, 6); printf ("    Even-out 60 %%, first 6 s: %.1f dB\n", r); CHECK (std::abs (r) < 1.5, "Even-out moves the start by %.1f dB", r); }
        // a dropped file that ends in silence is as clean at its start
        { auto v = makeVoice (8.0, 125.0, 9); addPink (v.x, -48, 6); std::fill (v.x.end() - (long) (1.2 * SR), v.x.end(), 0.0);
          std::vector<std::vector<float>> in (1, std::vector<float> (v.x.begin(), v.x.end())), out; renderTake (def.data(), in, SR, false, out);
          Sig o (out[0].begin(), out[0].end()); const double r = lev (o, .1, .5) - lev (v.x, .1, .5); printf ("    dropped file with a silent end: its start %.1f dB\n", r); CHECK (r < -14.0, "the silent end spoiled the start (%.1f dB)", r);
          std::vector<std::vector<float>> four (4, in[0]), o4; const bool ok = renderTake (def.data(), four, SR, false, o4); CHECK (ok && o4.size() == 4 && o4[3].size() == in[0].size(), "4 channels"); }
        // FIX at every Strength: the haunted things are gone after one press each, and the counts are judged again both ways
        for (float st : { 50.0f, 100.0f, 200.0f })
        {
            auto p = only ({ { pStrength, st } }); for (int i : { (int) pMouthClicks, (int) pDeEss, (int) pDePlosive, (int) pBreathReduce, (int) pHissReduce, (int) pHumDepth, (int) pRoomReduce }) p[(size_t) i] = 0;
            View v; v.seconds = 10; v.humBase = 50; v.humFound = v.humTop = 4; v.humOverDb = 29; v.floorInDb = -45; v.sExcessDb = 9; v.plosStrengthDb = 14; v.breathRelDb = -10; v.rtIn = 0.8f;
            for (int k = 0; k < kNumKinds; ++k)
            {
                Line l; auto q = p; l.nFix = makeFix (k, v, p.data(), l.fix, l.fixLabel, sizeof (l.fixLabel)); applyFix (l, q.data());
                const double S = q[pStrength] / 100.0; double got = 0, need = 0;
                if (k == kHum) { got = .48 * q[pHumDepth] * S; need = 37; } if (k == kHiss) { got = q[pHissFloor] * S; need = 18; } if (k == kClicks) { got = q[pMouthClicks] * S; need = 100; }
                if (k == kBreaths) { got = q[pBreathReduce] * S; need = 17; } if (k == kHarshS) { got = q[pDeEss] * S; need = 82; } if (k == kPlosives) { got = q[pDePlosive] * S; need = 61; } if (k == kRoom) { got = q[pRoomReduce] * S; need = 100; }
                CHECK (got >= need - 0.01 && q[pStrength] >= st, "FIX %s at Strength %.0f gives %.1f of %.1f", kKindNames[k], (double) st, got, need);
                Line m; CHECK (makeFix (k, v, q.data(), m.fix, m.fixLabel, sizeof (m.fixLabel)) == 0, "FIX %s twice moves more", kKindNames[k]);
            }
        }
        { Analysis an; an.prepare (.005); for (int i = 0; i < 5; ++i) an.addEvent (kHarshS, true, (float) (2 + 2 * i)); an.rejudge (kHarshS, [] (float x) { return x > 5; }); CHECK (an.v.heard[kHarshS].remain == 3, "judged again, down"); an.rejudge (kHarshS, [] (float) { return true; }); CHECK (an.v.heard[kHarshS].remain == 5, "judged again, up"); }
    }

    printf ("\n%d checks, %d failed\n", checks, fails);
    return fails == 0 ? 0 : 1;
}
