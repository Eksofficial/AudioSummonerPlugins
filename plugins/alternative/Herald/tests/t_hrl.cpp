// Herald offline test.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Herald/Source plugins/alternative/Herald/tests/t_hrl.cpp -o /tmp/t_hrl && /tmp/t_hrl
#include <chrono>
#include <cstdlib>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <random>
#include <vector>
#include "HeraldDsp.h"

using namespace hrl;
static int fails = 0, checks = 0;
#define CHECK(c, ...) do { ++checks; if (! (c)) { ++fails; printf ("  FAIL: "); printf (__VA_ARGS__); printf ("\n"); } } while (0)
using Sig = std::vector<double>;
static double SR = 48000.0;

static std::vector<float> defaults() { std::vector<float> p (kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def; return p; }
static std::vector<float> with (std::initializer_list<std::pair<int, float>> kv) { auto p = defaults(); for (auto& k : kv) p[(size_t) k.first] = k.second; return p; }
static double db (double x) { return 20.0 * std::log10 (std::max (x, 1e-12)); }

//==============================================================================
// synthetic dialogue
struct LineSpec { double levelDb; int kind; uint32_t seed; };    // kind 0 normal, 1 whisper, 2 shout
struct LineTruth { long a, b; std::vector<std::pair<long, long>> cores; int kind; double levelDb; };
struct Take { Sig x; std::vector<LineTruth> lines; std::vector<std::pair<long, long>> pauses; Sig noise; };

static double blep (double t, double dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.0; }
    if (t > 1.0 - dt) { t = (t - 1.0) / dt; return t * t + t + t + 1.0; }
    return 0.0;
}

static Sig makeLine (int kind, uint32_t seed, std::vector<std::pair<long, long>>& cores, double sr = SR)
{
    std::mt19937 rng (seed);
    auto U = [&] (double a, double b) { return std::uniform_real_distribution<double> (a, b) (rng); };
    std::normal_distribution<double> g (0.0, 1.0);
    const int nsy = 6 + (int) U (0, 4);
    Sig x;
    long pos = 0;
    double phase = 0;
    const double f0base = kind == 2 ? 165.0 : 125.0;
    for (int s = 0; s < nsy; ++s)
    {
        const long len = (long) (U (0.16, 0.30) * sr);
        const double amp = U (0.65, 1.0);
        const double fa = f0base * U (0.92, 1.08), fb = fa * U (0.9, 1.05);
        Bq f1, f2, f3, tilt, tilt2;
        const double F1 = U (500, 750) * (kind == 2 ? 1.15 : 1.0);
        f1.setBp (sr, F1, F1 / 90.0); f2.setBp (sr, U (1100, 1900), 1900.0 / 220.0); f3.setBp (sr, 2700.0, 2700.0 / 300.0);
        tilt.setLp (sr, kind == 2 ? 5200.0 : (kind == 1 ? 4000.0 : 2200.0), 0.6);
        tilt2.setLp (sr, kind == 2 ? 9000.0 : 3500.0, 0.6);
        const long rel = (long) (0.12 * sr);
        x.resize ((size_t) (pos + len + rel + 1), 0.0);
        double env = 0;
        for (long i = 0; i < len + rel; ++i)
        {
            double src;
            if (kind == 1) src = 0.3 * g (rng);
            else
            {
                const double f0 = fa + (fb - fa) * std::min (1.0, (double) i / len);
                const double dt = f0 / sr;
                phase += dt; if (phase >= 1.0) phase -= 1.0;
                src = 2.0 * phase - 1.0 - blep (phase, dt);
            }
            const double t = tilt2.run (tilt.run (src));
            const double v = 1.6 * f1.run (t) + (kind == 2 ? 1.6 : 1.0) * f2.run (t) + (kind == 2 ? 1.1 : 0.5) * f3.run (t);
            const double att = 0.02 * sr;
            if (i < len) env = i < att ? 0.5 - 0.5 * std::cos (kPi * i / att) : 1.0;
            else env *= std::exp (-1.0 / (0.015 * sr));
            x[(size_t) (pos + i)] += amp * env * v;
        }
        cores.push_back ({ pos + (long) (0.03 * sr), pos + len });
        pos += len + (long) (U (0.06, 0.12) * sr);
    }
    x.resize ((size_t) pos + (long) (0.13 * sr), 0.0);
    return x;
}

// K-weighted power (the test's own BS.1770 filter)
static Sig kweight (const Sig& x, double sr = SR)
{
    Bq s, h; s.setKShelf (sr); h.setKHp (sr);
    Sig y (x.size()); for (size_t i = 0; i < x.size(); ++i) y[i] = h.run (s.run (x[i]));
    return y;
}
// BS.1770 integrated loudness of a region (400 ms blocks, 100 ms step, -70 / -10 gates): what a meter reads on the line
static double loudness (const Sig& kw, long a, long b, long shift = 0)
{
    const long B = (long) (0.4 * SR), st = (long) (0.1 * SR);
    std::vector<double> bp;
    for (long s = a; s + B <= b; s += st)
    {
        double e = 0; for (long i = s; i < s + B; ++i) { const long j = i + shift; if (j >= 0 && j < (long) kw.size()) e += kw[(size_t) j] * kw[(size_t) j]; }
        if (e / B > 1.17e-7) bp.push_back (e / B);
    }
    if (bp.empty()) return -100;
    double tot = 0; for (double p : bp) tot += p;
    const double gate = 0.1 * tot / bp.size();
    double s = 0; int n = 0; for (double p : bp) if (p >= gate) { s += p; ++n; }
    return -0.691 + 10.0 * std::log10 (s / std::max (1, n) + 1e-20);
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

static Take makeTake (const std::vector<LineSpec>& spec, bool bursts, double noiseDb = -62.0, double pauseS = 1.3)
{
    Take tk;
    long pos = (long) (0.8 * SR);
    std::vector<Sig> parts;
    for (auto& ls : spec)
    {
        LineTruth lt; lt.kind = ls.kind; lt.levelDb = ls.levelDb;
        Sig l = makeLine (ls.kind, ls.seed, lt.cores);
        double e = 0; long cnt = 0;
        for (auto& c : lt.cores) for (long i = c.first; i < c.second; ++i) { e += l[(size_t) i] * l[(size_t) i]; ++cnt; }
        const double k = std::pow (10.0, ls.levelDb / 20.0) / std::sqrt (e / cnt);
        for (double& v : l) v *= k;
        for (auto& c : lt.cores) { c.first += pos; c.second += pos; }
        lt.a = pos; lt.b = pos + (long) l.size();
        if (! tk.lines.empty()) tk.pauses.push_back ({ tk.lines.back().b, pos });
        tk.lines.push_back (lt);
        tk.x.resize ((size_t) lt.b, 0.0);
        for (size_t i = 0; i < l.size(); ++i) tk.x[(size_t) pos + i] += l[i];
        pos = lt.b + (long) (pauseS * SR);
    }
    tk.x.resize ((size_t) pos, 0.0);
    if (bursts)
    {
        // a plosive (low thump) and a loud S, inside line 4 (index 3), in syllable gaps
        std::mt19937 r (99); std::normal_distribution<double> g (0.0, 1.0);
        const auto& L = tk.lines[3];
        const long p1 = L.cores[1].second + (long) (0.015 * SR), p2 = L.cores[3].second + (long) (0.01 * SR);
        Bq lp; lp.setLp (SR, 200.0);
        const double amp = std::pow (10.0, (L.levelDb + 10.0) / 20.0);
        for (long i = 0; i < (long) (0.05 * SR); ++i)
        {
            const double env = std::exp (-i / (0.012 * SR));
            tk.x[(size_t) (p1 + i)] += amp * env * (std::sin (2 * kPi * 70.0 * i / SR) + 0.5 * lp.run (g (r)));
        }
        Bq hp, lp2; hp.setHp (SR, 5500.0); lp2.setLp (SR, 10000.0);
        for (long i = 0; i < (long) (0.09 * SR); ++i)
        {
            const double env = 0.5 - 0.5 * std::cos (2 * kPi * i / (0.09 * SR));
            tk.x[(size_t) (p2 + i)] += 2.0 * amp * env * lp2.run (hp.run (g (r)));
        }
    }
    tk.noise.assign (tk.x.size(), 0.0);
    addPink (tk.noise, noiseDb, 5);
    for (size_t i = 0; i < tk.x.size(); ++i) { tk.x[i] += tk.noise[i]; tk.x[i] = (double) (float) tk.x[i]; }
    return tk;
}

//==============================================================================
// running the engine like the kit does: setParams + setPlayhead per block, then per sample
struct Run { std::vector<Sig> out; std::vector<double> gain; double seconds = 0; };
static Run render (Dsp& d, const std::vector<const Sig*>& in, const std::vector<float>& p, int nIn, int blockMax, long long startPos, bool posValid,
                   long extra = -1, uint32_t blockSeed = 0, std::vector<std::pair<long, int>>* paramAt = nullptr, const std::vector<float>* p2 = nullptr)
{
    Run r;
    const long n = (long) in[0]->size();
    const long tot = n + (extra < 0 ? d.getLatencySamples() : extra);
    const int outCh = nIn == 1 ? 2 : nIn;
    d.setOutput (nIn >= 8 ? sk::OutMode::surround71 : (nIn >= 6 ? sk::OutMode::surround51 : sk::OutMode::stereo), 0.0);
    r.out.assign ((size_t) outCh, Sig ((size_t) tot, 0.0));
    r.gain.assign ((size_t) tot, 0.0);
    std::mt19937 bs (blockSeed);
    double x[8], o[8];
    long i = 0;
    const auto t0 = std::chrono::steady_clock::now();
    while (i < tot)
    {
        int b = blockMax;
        if (blockSeed != 0) b = 1 + (int) (bs() % (uint32_t) blockMax);
        b = (int) std::min<long> (b, tot - i);
        const std::vector<float>* pp = &p;
        if (paramAt != nullptr && p2 != nullptr) for (auto& pa : *paramAt) if (i >= pa.first) pp = p2;
        d.setParams (pp->data());
        d.setPlayhead (startPos + i, posValid);
        for (int k = 0; k < b; ++k, ++i)
        {
            for (int c = 0; c < 8; ++c) x[c] = (c < (int) in.size() && i < n) ? (*in[(size_t) c])[(size_t) i] : 0.0;
            d.processMulti (x, nIn, o);
            for (int c = 0; c < outCh; ++c) r.out[(size_t) c][(size_t) i] = o[c];
            r.gain[(size_t) i] = d.nowGain();
        }
    }
    r.seconds = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    return r;
}
// a scan pass then the transport stops (one block with no position)
static void scanPass (Dsp& d, const Sig& x, std::vector<float> p, int block = 512, uint32_t seed = 0)
{
    p[pMode] = kModeScanned; p[pScan] = 1;
    render (d, { &x, &x }, p, 2, block, 0, true, 0, seed);
    Sig z (64, 0.0);
    render (d, { &z, &z }, p, 2, 64, 0, false, 0);
}

// the lines' loudness as a meter reads it: BS.1770 sums the channels' powers
static std::vector<double> lineOutLoud (const Take& tk, const std::vector<const Sig*>& chans, int lat)
{
    std::vector<Sig> kws; for (auto* c : chans) kws.push_back (kweight (*c));
    Sig sum (kws[0].size(), 0.0);
    for (size_t i = 0; i < sum.size(); ++i) { double e = 0; for (auto& k : kws) e += k[i] * k[i]; sum[i] = std::sqrt (e); }
    std::vector<double> r;
    for (auto& l : tk.lines) r.push_back (loudness (sum, l.a, l.b, lat));
    return r;
}
static std::vector<double> lineOutLoud1 (const Take& tk, const Sig& out, int lat) { return lineOutLoud (tk, std::vector<const Sig*> { &out }, lat); }
static std::vector<double> lineInLoud (const Take& tk) { return lineOutLoud (tk, std::vector<const Sig*> { &tk.x, &tk.x }, 0); }
static double stdOf (const std::vector<double>& v)
{
    double m = 0; for (double x : v) m += x; m /= v.size();
    double s = 0; for (double x : v) s += (x - m) * (x - m);
    return std::sqrt (s / v.size());
}
static bool finiteAll (const std::vector<Sig>& o) { for (auto& c : o) for (double v : c) if (! std::isfinite (v)) return false; return true; }
static double peakOf (const std::vector<Sig>& o) { double p = 0; for (auto& c : o) for (double v : c) p = std::max (p, std::abs (v)); return p; }

// the take: 6 normal lines at different levels, a whisper and a shout, background noise
static const std::vector<LineSpec> kSpec =
{
    { -34, 0, 11 }, { -28, 0, 12 }, { -40, 1, 13 }, { -22, 0, 14 }, { -30, 0, 15 }, { -14, 2, 16 }, { -26, 0, 17 }, { -18, 0, 18 },
};
static const int kNormal[6] = { 0, 1, 3, 4, 6, 7 };
static const int kWhisper = 2, kShout = 5;

int main (int argc, char** argv)
{
    (void) argc; (void) argv;
    printf ("Herald offline test\n");
    const Take tk = makeTake (kSpec, false);
    const Take tb = makeTake (kSpec, true);
    const long n = (long) tk.x.size();
    printf ("take: %.1f s, %d lines\n", n / SR, (int) tk.lines.size());
    const auto inL = lineInLoud (tk);
    std::vector<double> inN; for (int i : kNormal) inN.push_back (inL[(size_t) i]);
    printf ("input line loudness:"); for (double v : inL) printf (" %.1f", v); printf ("  (normal std %.2f dB)\n", stdOf (inN));

    //--------------------------------------------------------------------------
    printf ("[latency]\n");
    for (double sr : { 44100.0, 48000.0, 96000.0 })
        for (int li = 0; li < 3; ++li)
        {
            auto d = std::make_unique<Dsp>(); d->prepare (sr);
            auto p = with ({ { pLevel, 0 }, { pRide, 0 }, { pLatency, (float) li } });
            d->setParams (p.data());
            const int lat = d->getLatencySamples();
            const int want = (int) std::lround (kLatencySeconds[li] * sr) + 6 + (int) std::lround (0.002 * sr);
            Sig imp ((size_t) (lat + 2000), 0.0); imp[100] = 0.5;
            const double sv = SR; SR = sr;
            Run r = render (*d, { &imp, &imp }, p, 2, 256, 0, false, 0);
            SR = sv;
            long at = -1; for (long i = 0; i < (long) imp.size(); ++i) if (r.out[0][(size_t) i] != 0.0) { at = i; break; }
            CHECK (lat == want && at == 100 + lat && r.out[0][(size_t) at] == 0.5, "latency %g Hz choice %d: %d (want %d), impulse at %ld", sr, li, lat, want, at - 100);
            CHECK (d->maxLatencySamples() >= lat, "max latency");
            if (sr == 48000.0) printf ("  48 kHz %s: %d samples = %.1f ms\n", kLatencyNames[li], lat, 1000.0 * lat / sr);
        }

    //--------------------------------------------------------------------------
    printf ("[transparent at Level 0, Ride 0]\n");
    for (int nc : { 1, 2, 6, 8 })
    {
        auto d = std::make_unique<Dsp>(); d->prepare (SR);
        auto p = with ({ { pLevel, 0 }, { pRide, 0 } });
        d->setParams (p.data());
        std::vector<Sig> ch ((size_t) nc, tk.x);
        for (int c = 1; c < nc; ++c) for (size_t i = 0; i < ch[(size_t) c].size(); ++i) ch[(size_t) c][i] = (double) (float) (tk.x[i] * (0.5 + 0.05 * c));
        std::vector<const Sig*> in; for (auto& c : ch) in.push_back (&c);
        Run r = render (*d, in, p, nc, 512, 0, false);
        const int lat = d->getLatencySamples();
        long bad = 0;
        if (nc == 1) { for (long i = 0; i < n; ++i) if (r.out[0][(size_t) (i + lat)] != tk.x[(size_t) i] || r.out[1][(size_t) (i + lat)] != tk.x[(size_t) i]) ++bad; }
        else for (int c = 0; c < nc; ++c) for (long i = 0; i < n; ++i) if (r.out[(size_t) c][(size_t) (i + lat)] != ch[(size_t) c][(size_t) i]) ++bad;
        CHECK (bad == 0, "%d ch: %ld samples differ", nc, bad);
    }
    {
        // also in Scanned with a map: Level 0 and Ride 0 give 0 dB everywhere
        auto d = std::make_unique<Dsp>(); d->prepare (SR);
        auto p = with ({ { pLevel, 0 }, { pRide, 0 } });
        scanPass (*d, tk.x, p);
        p[pMode] = kModeScanned;
        Run r = render (*d, { &tk.x, &tk.x }, p, 2, 512, 0, true);
        const int lat = d->getLatencySamples(); long bad = 0;
        for (long i = 0; i < n; ++i) if (r.out[0][(size_t) (i + lat)] != tk.x[(size_t) i]) ++bad;
        CHECK (bad == 0 && d->map().n > 0, "scanned map at Level 0: %ld samples differ (map %d lines)", bad, d->map().n);
    }

    //--------------------------------------------------------------------------
    printf ("[default, Live]\n");
    {
        auto d = std::make_unique<Dsp>(); d->prepare (SR);
        auto p = defaults();
        Run r = render (*d, { &tk.x, &tk.x }, p, 2, 512, 0, false);
        const int lat = d->getLatencySamples();
        const auto o = lineOutLoud (tk, std::vector<const Sig*> { &r.out[0], &r.out[1] }, lat);
        std::vector<double> oN; for (int i : kNormal) oN.push_back (o[(size_t) i]);
        printf ("  out:"); for (double v : o) printf (" %.1f", v); printf ("  normal std %.2f dB (in %.2f)\n", stdOf (oN), stdOf (inN));
        CHECK (stdOf (oN) <= 1.0, "live default spread %.2f dB", stdOf (oN));
        CHECK (finiteAll (r.out), "live NaN");
        double cpu = r.seconds / (r.out[0].size() / SR);
        printf ("  CPU stereo 48 kHz: %.2f %% of a core\n", 100.0 * cpu);
        CHECK (cpu < 0.06, "CPU %.2f %%", 100.0 * cpu);
    }

    //--------------------------------------------------------------------------
    printf ("[default, Scanned]\n");
    std::vector<double> scannedGain;
    {
        auto d = std::make_unique<Dsp>(); d->prepare (SR);
        auto p = defaults();
        scanPass (*d, tk.x, p);
        const MapData& m = d->map();
        printf ("  map: %d lines, %d ride frames, %d stretch(es)\n", m.n, m.nFrames, m.nCover);
        CHECK (m.n == (int) tk.lines.size(), "lines found %d (want %d)", m.n, (int) tk.lines.size());
        for (int i = 0; i < m.n && i < (int) tk.lines.size(); ++i)
        {
            const MapLine& l = m.lines[(size_t) i];
            const auto& t = tk.lines[(size_t) i];
            printf ("   line %d: start %.3f s (true %.3f) len %.2f s  L %.1f  T %.1f  F0 %.0f  pred %+.1f  E %+.1f  G %+.1f %s\n", i + 1, l.start / SR, t.cores.front().first / SR,
                    l.len / SR, l.L, l.T, l.f0lg > 0 ? std::exp2 (l.f0lg) : 0.0, l.pred, l.E, l.G, l.type == ltWhisper ? "whisper" : "");
            CHECK (std::abs (l.start - (t.cores.front().first - (long) (0.03 * SR))) < (long) (0.08 * SR), "line %d start off by %.0f ms", i + 1, 1000.0 * (l.start - t.cores.front().first) / SR);
            CHECK ((l.type == ltWhisper) == (t.kind == 1), "line %d type", i + 1);
        }
        p[pMode] = kModeScanned;
        Run r = render (*d, { &tk.x, &tk.x }, p, 2, 512, 0, true);
        const int lat = d->getLatencySamples();
        const auto o = lineOutLoud (tk, std::vector<const Sig*> { &r.out[0], &r.out[1] }, lat);
        std::vector<double> oN; for (int i : kNormal) oN.push_back (o[(size_t) i]);
        printf ("  out:"); for (double v : o) printf (" %.1f", v); printf ("  normal std %.2f dB\n", stdOf (oN));
        CHECK (stdOf (oN) <= 1.0, "scanned default spread %.2f dB", stdOf (oN));
        double mean = 0; for (double v : oN) mean += v; mean /= oN.size();
        CHECK (std::abs (mean - (-24.0)) < 1.0, "normal lines at %.1f LUFS (target -24)", mean);
        for (int i = 0; i < m.n; ++i) scannedGain.push_back (m.lines[(size_t) i].G);

        // pauses: the gain in the middle of every pause = min (neighbours, Pause lift 0) within 1 dB, never lifted
        const Sig kwI = kweight (tk.noise);
        Sig outNoise ((size_t) n); for (long i = 0; i < n; ++i) outNoise[(size_t) i] = r.out[0][(size_t) (i + lat)];
        const Sig kwO = kweight (outNoise);
        double worst = 0, lift = -99;
        for (size_t k = 0; k < tk.pauses.size(); ++k)
        {
            const long a = tk.pauses[k].first + (long) (0.3 * SR), b = tk.pauses[k].second - (long) (0.3 * SR);
            double ei = 0, eo = 0; for (long i = a; i < b; ++i) { ei += kwI[(size_t) i] * kwI[(size_t) i]; eo += kwO[(size_t) i] * kwO[(size_t) i]; }
            const double gdb = 10.0 * std::log10 (eo / ei);
            const double want = std::min ({ (double) m.lines[k].G, (double) m.lines[k + 1].G, 0.0 });
            worst = std::max (worst, std::abs (gdb - want)); lift = std::max (lift, gdb);
        }
        printf ("  pauses: noise level vs min(neighbours, 0) worst %.2f dB, most lift %+.2f dB\n", worst, lift);
        CHECK (worst <= 1.0 && lift <= 1.0, "scanned pause gain off by %.2f dB, lift %.2f", worst, lift);
    }

    //--------------------------------------------------------------------------
    printf ("[Keep Performance]\n");
    {
        for (float keep : { 100.0f, 0.0f })
        {
            auto d = std::make_unique<Dsp>(); d->prepare (SR);
            auto p = with ({ { pKeep, keep }, { pMaxBoost, 24 }, { pMaxCut, 24 } });
            scanPass (*d, tk.x, p);
            p[pMode] = kModeScanned;
            Run r = render (*d, { &tk.x, &tk.x }, p, 2, 512, 0, true);
            const auto o = lineOutLoud (tk, std::vector<const Sig*> { &r.out[0], &r.out[1] }, d->getLatencySamples());
            printf ("  keep %3.0f %%:", keep); for (double v : o) printf (" %.1f", v); printf ("\n");
            if (keep == 100.0f)
            {
                const double rin = inL[kShout] - inL[kWhisper], rout = o[kShout] - o[kWhisper];
                printf ("   shout - whisper: in %.1f dB, out %.1f dB\n", rin, rout);
                CHECK (std::abs (rout - rin) <= 2.0, "keep 100: shout-whisper %.1f vs %.1f", rout, rin);
                std::vector<double> oN; for (int i : kNormal) oN.push_back (o[(size_t) i]);
                CHECK (stdOf (oN) <= 1.0, "keep 100: normal spread %.2f", stdOf (oN));
            }
            else
            {
                double worst = 0; for (double v : o) worst = std::max (worst, std::abs (v + 24.0));
                printf ("   all lines within %.2f dB of -24\n", worst);
                CHECK (worst <= 1.0, "keep 0: worst %.2f dB from target", worst);
            }
        }
        // live, keep 100: still keeps the shout over the whisper roughly
        auto d = std::make_unique<Dsp>(); d->prepare (SR);
        auto p = with ({ { pKeep, 100 }, { pMaxBoost, 24 }, { pMaxCut, 24 } });
        Run r = render (*d, { &tk.x, &tk.x }, p, 2, 512, 0, false);
        const auto o = lineOutLoud (tk, std::vector<const Sig*> { &r.out[0], &r.out[1] }, d->getLatencySamples());
        printf ("  live keep 100: shout - whisper out %.1f dB (in %.1f)\n", o[kShout] - o[kWhisper], inL[kShout] - inL[kWhisper]);
        CHECK (std::abs ((o[kShout] - o[kWhisper]) - (inL[kShout] - inL[kWhisper])) <= 4.0, "live keep 100 relation");   // Live knows only the lines before
    }

    //--------------------------------------------------------------------------
    printf ("[sibilant and plosive bursts]\n");
    {
        auto d1 = std::make_unique<Dsp>(); d1->prepare (SR);
        auto d2 = std::make_unique<Dsp>(); d2->prepare (SR);
        auto p = defaults();
        scanPass (*d1, tk.x, p); scanPass (*d2, tb.x, p);
        CHECK (d1->map().n == d2->map().n, "bursts changed the line count: %d vs %d", d2->map().n, d1->map().n);
        double worst = 0;
        for (int i = 0; i < std::min (d1->map().n, d2->map().n); ++i) worst = std::max (worst, (double) std::abs (d1->map().lines[(size_t) i].G - d2->map().lines[(size_t) i].G));
        printf ("  map line gains with / without bursts: worst %.2f dB\n", worst);
        if (getenv ("HRL_DEBUG"))
        {
            auto pq = defaults();
            const auto& L = tk.lines[3];
            for (int pass = 0; pass < 2; ++pass)
            {
                Dsp w; w.prepare (SR); w.setParams (pq.data()); w.setOutput (sk::OutMode::stereo, 0);
                const Sig& X = pass ? tb.x : tk.x; double xi[8] = {}, oo[8];
                const long lim = L.cores[4].second;
                for (long i = 0; i < lim; ++i) { xi[0] = xi[1] = X[(size_t) i]; w.processMulti (xi, 2, oo); }
                printf ("   %s:", pass ? "bursts" : "clean ");
                for (long f = L.cores[1].second / 480 - 2; f < L.cores[4].first / 480; ++f) { float kp = 0; const int fl = w.frameFlags (f, &kp); printf (" %02x:%.0f", fl, 10 * std::log10 (kp + 1e-20)); }
                printf ("\n");
            }
        }
        CHECK (worst <= 0.3, "bursts moved a line gain by %.2f dB", worst);
        // live: the line's applied gain
        auto d3 = std::make_unique<Dsp>(); d3->prepare (SR);
        auto d4 = std::make_unique<Dsp>(); d4->prepare (SR);
        auto pr = with ({ { pRide, 0 } });
        Run a = render (*d3, { &tk.x, &tk.x }, pr, 2, 512, 0, false), b = render (*d4, { &tb.x, &tb.x }, pr, 2, 512, 0, false);
        const int lat = d3->getLatencySamples() - 6 - 96;   // the gain is read at the delayed sample (before the limiter)
        const auto& L = tk.lines[3];
        double w2 = 0; for (long i = L.a; i < L.b; ++i) w2 = std::max (w2, std::abs (a.gain[(size_t) (i + lat)] - b.gain[(size_t) (i + lat)]));
        printf ("  live gain over the line with the bursts: worst %.2f dB\n", w2);
        CHECK (w2 <= 0.3, "live: bursts moved the gain by %.2f dB", w2);
        // with Ride on, the bursts do not drive the ride either
        Run c = render (*d3, { &tk.x, &tk.x }, p, 2, 512, 0, false);
        auto d5 = std::make_unique<Dsp>(); d5->prepare (SR);
        auto d6 = std::make_unique<Dsp>(); d6->prepare (SR);
        Run e = render (*d5, { &tk.x, &tk.x }, p, 2, 512, 0, false), f = render (*d6, { &tb.x, &tb.x }, p, 2, 512, 0, false);
        double w3 = 0; for (long i = L.a; i < L.b; ++i) w3 = std::max (w3, std::abs (e.gain[(size_t) (i + lat)] - f.gain[(size_t) (i + lat)]));
        printf ("  live gain with Ride 40 %%: worst %.2f dB\n", w3);
        CHECK (w3 <= 0.5, "live ride: bursts moved the gain by %.2f dB", w3);
        (void) c;
    }

    //--------------------------------------------------------------------------
    printf ("[Live: convergence, no pumping, pauses hold]\n");
    for (int li = 0; li < 3; ++li)
    {
        auto d = std::make_unique<Dsp>(); d->prepare (SR);
        auto p = with ({ { pRide, 0 }, { pLatency, (float) li } });
        Run r = render (*d, { &tk.x, &tk.x }, p, 2, 512, 0, false);
        const int lg = d->getLatencySamples() - 6 - 96;
        double worstConv = 0, worstSlope = 0, worstLift = -99;
        for (size_t k = 0; k < tk.lines.size(); ++k)
        {
            const auto& L = tk.lines[k];
            const double gEnd = r.gain[(size_t) (L.cores.back().second + lg)];
            for (long i = L.cores.front().first + (long) (1.5 * SR); i < L.cores.back().second; ++i) worstConv = std::max (worstConv, std::abs (r.gain[(size_t) (i + lg)] - gEnd));
            // slope inside the line after its first 0.2 s (10 ms steps)
            const long st = (long) (0.01 * SR);
            for (long i = L.cores.front().first + (long) (0.2 * SR); i + st < L.cores.back().second; i += st)
                worstSlope = std::max (worstSlope, std::abs (r.gain[(size_t) (i + st + lg)] - r.gain[(size_t) (i + lg)]) / 0.01);
        }
        // in pauses the gain never rises, until the 0.2 s ramp before the next line
        for (auto& pz : tk.pauses)
        {
            const double g0 = r.gain[(size_t) (pz.first + (long) (0.1 * SR) + lg)];
            for (long i = pz.first + (long) (0.1 * SR); i < pz.second - (long) (0.3 * SR); ++i) worstLift = std::max (worstLift, r.gain[(size_t) (i + lg)] - g0);
        }
        printf ("  %s: after 1.5 s within %.2f dB of the line's final gain, steepest %.1f dB/s, rise in pauses %+.2f dB\n", kLatencyNames[li], worstConv, worstSlope, worstLift);
        CHECK (worstConv <= 1.0, "live %s convergence %.2f dB", kLatencyNames[li], worstConv);
        CHECK (worstSlope <= 12.0, "live %s slope %.1f dB/s", kLatencyNames[li], worstSlope);
        CHECK (worstLift <= 0.05, "live %s gain rose %.2f dB in a pause", kLatencyNames[li], worstLift);
    }

    //--------------------------------------------------------------------------
    printf ("[Scanned: repeatable, block sizes, save / load, jumps and loops]\n");
    {
        auto d = std::make_unique<Dsp>(); d->prepare (SR);
        auto p = defaults();
        scanPass (*d, tk.x, p, 333, 7);
        p[pMode] = kModeScanned;
        const int lat = d->getLatencySamples();
        Run a = render (*d, { &tk.x, &tk.x }, p, 2, 512, 0, true);
        Run b = render (*d, { &tk.x, &tk.x }, p, 2, 2048, 0, true, -1, 12345);   // random blocks 1..2048, after a jump back to 0
        long bad = 0; for (long i = lat; i < n + lat; ++i) if (a.out[0][(size_t) i] != b.out[0][(size_t) i] || a.out[1][(size_t) i] != b.out[1][(size_t) i]) ++bad;
        CHECK (bad == 0, "second pass / other blocks: %ld samples differ", bad);
        printf ("  second pass with random blocks: %ld samples differ\n", bad);

        // save / load into a fresh engine
        const std::string s = d->saveExtra();
        auto e = std::make_unique<Dsp>(); e->prepare (SR);
        CHECK (e->loadExtra (s), "loadExtra");
        e->setParams (p.data());
        CHECK (e->saveExtra() == s, "save after load differs");
        Run c = render (*e, { &tk.x, &tk.x }, p, 2, 777, 0, true);
        bad = 0; for (long i = lat; i < n + lat; ++i) if (a.out[0][(size_t) i] != c.out[0][(size_t) i]) ++bad;
        printf ("  state %zu bytes; after load: %ld samples differ\n", s.size(), bad);
        CHECK (bad == 0, "after load: %ld samples differ", bad);
        // a Lock Randomness style restart keeps the map
        { Dsp f; f.prepare (SR); *e = f; e->setParams (p.data()); CHECK (e->map().n == d->map().n, "map lost by assignment"); }

        // transport jumps and a loop: play 10..15 s, jump to 3 s, play to 8 s, loop 4..6 s twice
        struct Seg { double a, b; };
        const Seg segs[] = { { 10, 15 }, { 3, 8 }, { 4, 6 }, { 4, 6 }, { 12.5, 20 } };
        long badJ = 0, cmp = 0;
        for (const Seg& sg : segs)
        {
            const long A = (long) (sg.a * SR), B = std::min (n, (long) (sg.b * SR));
            Sig part (tk.x.begin() + A, tk.x.begin() + B);
            Run j = render (*d, { &part, &part }, p, 2, 480, A, true, 0);
            // compare from one latency after the jump (before that the old audio is still coming out)
            for (long i = lat; i < (long) part.size(); ++i) { ++cmp; if (j.out[0][(size_t) i] != a.out[0][(size_t) (A + i)]) ++badJ; }
            CHECK (finiteAll (j.out), "jump NaN");
        }
        printf ("  jumps and loops: %ld of %ld samples differ from the straight pass\n", badJ, cmp);
        CHECK (badJ == 0, "jumps: %ld samples differ", badJ);

        // nudge a line by +3 dB: its gain moves by exactly that, the others stay
        const uint32_t id = d->map().lines[2].id; const float g0 = d->map().lines[2].G, g1 = d->map().lines[3].G;
        d->event (Dsp::evNudge, (float) id, 3.0f, 0.0f);
        Run k = render (*d, { &tk.x, &tk.x }, p, 2, 512, 0, true);
        CHECK (std::abs (d->map().lines[2].G - (g0 + 3.0f)) < 1e-4f && d->map().lines[3].G == g1, "nudge: %.2f -> %.2f", g0, d->map().lines[2].G);
        const std::string s2 = d->saveExtra();
        auto e2 = std::make_unique<Dsp>(); e2->prepare (SR); e2->loadExtra (s2); e2->setParams (p.data());
        Run k2 = render (*e2, { &tk.x, &tk.x }, p, 2, 512, 0, true);
        bad = 0; for (long i = lat; i < n + lat; ++i) if (k.out[0][(size_t) i] != k2.out[0][(size_t) i]) ++bad;
        CHECK (bad == 0, "nudge after load: %ld differ", bad);
        // rescanning the same audio replaces the lines (no duplicates), and keeps the nudge
        scanPass (*d, tk.x, defaults());
        if (getenv ("HRL_DEBUG")) for (int i = 0; i < d->map().n; ++i) printf ("   rescan %d: id %u start %.3f len %.2f nudge %.1f\n", i, d->map().lines[(size_t) i].id, d->map().lines[(size_t) i].start / SR, d->map().lines[(size_t) i].len / SR, d->map().lines[(size_t) i].nudge);
        CHECK (d->map().n == (int) tk.lines.size() && d->map().lines[2].nudge == 3.0f, "rescan: %d lines, nudge %.1f", d->map().n, d->map().lines[2].nudge);
        d->command (Dsp::cmdClearMap); d->setParams (p.data());
        Run z = render (*d, { &tk.x, &tk.x }, p, 2, 512, 0, true);
        CHECK (d->map().n == 0 && finiteAll (z.out), "clear map");
    }

    //--------------------------------------------------------------------------
    printf ("[renderTake]\n");
    {
        auto d = std::make_unique<Dsp>(); d->prepare (SR);
        auto p = defaults();
        scanPass (*d, tk.x, p);
        p[pMode] = kModeScanned;
        Run a = render (*d, { &tk.x, &tk.x }, p, 2, 512, 0, true);
        std::vector<std::vector<float>> in (2, std::vector<float> ((size_t) n)), out;
        for (long i = 0; i < n; ++i) in[0][(size_t) i] = in[1][(size_t) i] = (float) tk.x[(size_t) i];
        std::vector<LineInfo> lines;
        const bool ok = renderTake (defaults().data(), in, SR, lines, out);
        const int lat = d->getLatencySamples();
        long bad = 0; double worst = 0;
        for (long i = 0; i < n; ++i) { const double dd = std::abs ((double) out[0][(size_t) i] - (double) (float) a.out[0][(size_t) (i + lat)]); if (dd > 0) ++bad; worst = std::max (worst, dd); }
        printf ("  %d lines; differs from the plugin's scanned pass in %ld samples (max %.3g)\n", (int) lines.size(), bad, worst);
        CHECK (ok && (int) lines.size() == d->map().n && bad == 0, "renderTake: %ld samples differ", bad);
        for (size_t i = 0; i < lines.size() && i < (size_t) d->map().n; ++i) CHECK (lines[i].gainDb == d->map().lines[i].G, "renderTake line %zu gain", i);
    }

    //--------------------------------------------------------------------------
    printf ("[layouts 1 / 2 / 6 / 8, defaults]\n");
    for (int nc : { 1, 2, 6, 8 })
    {
        auto d = std::make_unique<Dsp>(); d->prepare (SR);
        auto p = defaults();
        // the voice in the centre for surround (noise in every channel)
        std::vector<Sig> ch ((size_t) nc);
        for (int c = 0; c < nc; ++c)
        {
            ch[(size_t) c].assign ((size_t) n, 0.0);
            const bool voice = nc < 6 ? true : c == 2;
            for (long i = 0; i < n; ++i) ch[(size_t) c][(size_t) i] = (double) (float) (voice ? tk.x[(size_t) i] : tk.noise[(size_t) ((i + 777 * c) % n)]);
        }
        std::vector<const Sig*> in; for (auto& c : ch) in.push_back (&c);
        Run r = render (*d, in, p, nc, 512, 0, false);
        const int lat = d->getLatencySamples();
        const auto o = nc == 2 ? lineOutLoud (tk, std::vector<const Sig*> { &r.out[0], &r.out[1] }, lat) : lineOutLoud1 (tk, r.out[nc >= 6 ? 2 : 0], lat);
        std::vector<double> oN; for (int i : kNormal) oN.push_back (o[(size_t) i]);
        const double cpu = r.seconds / (r.out[0].size() / SR);
        printf ("  %d ch: normal lines std %.2f dB, peak %.1f dBFS, CPU %.2f %%\n", nc, stdOf (oN), db (peakOf (r.out)), 100.0 * cpu);
        CHECK (finiteAll (r.out) && stdOf (oN) <= 1.0 && peakOf (r.out) <= std::pow (10.0, -1.0 / 20.0) * 1.001, "%d ch: std %.2f, peak %.2f", nc, stdOf (oN), db (peakOf (r.out)));
        // the side channels get the same gain as the centre (linked)
        if (nc >= 6)
        {
            double worst = 0;
            for (long i = (long) SR; i < n; i += 997)
            {
                const double gi = ch[0][(size_t) i], go = r.out[0][(size_t) (i + lat)], gc = ch[2][(size_t) i], oc = r.out[2][(size_t) (i + lat)];
                if (std::abs (gi) > 1e-4 && std::abs (gc) > 1e-3) worst = std::max (worst, std::abs (db (std::abs (go / gi)) - db (std::abs (oc / gc))));
            }
            CHECK (worst < 0.05, "%d ch: linked gain differs by %.3f dB", nc, worst);
        }
    }

    //--------------------------------------------------------------------------
    printf ("[ceiling and true peak]\n");
    {
        auto d = std::make_unique<Dsp>(); d->prepare (SR);
        auto p = with ({ { pTarget, -10 }, { pMaxBoost, 24 }, { pCeiling, -3 } });
        Run r = render (*d, { &tk.x, &tk.x }, p, 2, 512, 0, false);
        // 4x oversampled check of the output peak
        Sig up; const auto& o = r.out[0];
        double tp = 0;
        for (size_t i = 8; i + 8 < o.size(); ++i)
            for (int k = 0; k < 4; ++k)
            {
                double s = 0; for (int j = -8; j <= 8; ++j) { const double dd = j - k / 4.0; const double w = 0.5 + 0.5 * std::cos (kPi * dd / 9.0); s += o[(size_t) ((long) i + j)] * (std::abs (dd) < 1e-12 ? 1.0 : std::sin (kPi * dd) / (kPi * dd)) * w; }
                tp = std::max (tp, std::abs (s));
            }
        printf ("  target -10, ceiling -3: sample peak %.2f dBFS, true peak about %.2f dBTP\n", db (peakOf (r.out)), db (tp));
        CHECK (db (peakOf (r.out)) <= -2.99 && db (tp) <= -2.5, "ceiling: %.2f / %.2f", db (peakOf (r.out)), db (tp));
    }

    //--------------------------------------------------------------------------
    printf ("[determinism]\n");
    {
        auto d1 = std::make_unique<Dsp>(); d1->prepare (SR);
        auto d2 = std::make_unique<Dsp>(); d2->prepare (SR);
        auto p = defaults();
        Run a = render (*d1, { &tk.x, &tk.x }, p, 2, 512, 0, false), b = render (*d2, { &tk.x, &tk.x }, p, 2, 97, 0, false, -1, 99);
        long bad = 0; for (size_t i = 0; i < a.out[0].size(); ++i) if (a.out[0][i] != b.out[0][i]) ++bad;
        CHECK (bad == 0, "live runs differ in %ld samples", bad);
        printf ("  two live runs (different blocks): %ld samples differ\n", bad);
    }

    //--------------------------------------------------------------------------
    printf ("[verdict]\n");
    {
        // a take with a planted quiet line (-46) and a loud one (-12), Max boost 12, Max cut 6
        std::vector<LineSpec> sp = { { -28, 0, 21 }, { -26, 0, 22 }, { -46, 0, 23 }, { -27, 0, 24 }, { -12, 0, 25 }, { -25, 0, 26 }, { -29, 0, 27 } };
        const Take tv = makeTake (sp, false);
        auto d = std::make_unique<Dsp>(); d->prepare (SR);
        auto p = with ({ { pMaxCut, 6 }, { pMode, (float) kModeScanned } });
        scanPass (*d, tv.x, p);
        d->setParams (p.data());
        Sig z (480, 0.0); render (*d, { &z, &z }, p, 2, 480, 0, false, 0);
        auto v = std::make_unique<View>();
        VerdictKeeper keeper;
        Verdict vd;
        d->fillView (*v);
        for (int t = 0; t < 30; ++t) vd = keeper.update (*v, p.data(), 0.1);
        printf ("  planted: %s", vd.headline); for (int i = 0; i < vd.n; ++i) printf (" | %s [%s]", vd.line[i].text, vd.line[i].fixLabel); printf ("\n");
        CHECK (vd.state == vLinesOff && vd.linesOff == 2, "planted: state %d, %d lines off", vd.state, vd.linesOff);
        bool q = false, l = false;
        for (int i = 0; i < vd.n; ++i) { if (vd.line[i].issue == kQuiet && vd.line[i].firstLine == 2) q = true; if (vd.line[i].issue == kLoud && vd.line[i].firstLine == 4) l = true; }
        CHECK (q && l, "planted lines not named (quiet %d loud %d)", (int) q, (int) l);
        for (int i = 0; i < vd.n; ++i) applyFix (vd.line[i], p.data());
        // pressing the fixes again changes nothing (idempotent)
        Verdict again = keeper.update (*v, p.data(), 0.1);
        int more = 0; for (int i = 0; i < again.n; ++i) more += again.line[i].nFix;
        CHECK (more == 0, "fixes not idempotent (%d more)", more);
        d->setParams (p.data());
        render (*d, { &z, &z }, p, 2, 480, 0, false, 0);
        d->fillView (*v);
        for (int t = 0; t < 40; ++t) vd = keeper.update (*v, p.data(), 0.1);
        printf ("  after fixes (Max boost %.1f, Max cut %.1f): %s\n", p[pMaxBoost], p[pMaxCut], vd.headline);
        CHECK (vd.state == vAllEven, "after fixes: %s", vd.headline);

        // noise lifts in pauses (Pause lift 12, a loud room) -> fix -> ALL EVEN
        const Take tn = makeTake ({ { -36, 0, 31 }, { -35, 0, 32 }, { -37, 0, 33 }, { -36, 0, 34 } }, false, -54.0);
        auto dn = std::make_unique<Dsp>(); dn->prepare (SR);
        auto pn = with ({ { pPauseLift, 12 }, { pMode, (float) kModeScanned } });
        scanPass (*dn, tn.x, pn); dn->setParams (pn.data()); render (*dn, { &z, &z }, pn, 2, 480, 0, false, 0);
        VerdictKeeper kn; dn->fillView (*v);
        for (int t = 0; t < 30; ++t) vd = kn.update (*v, pn.data(), 0.1);
        printf ("  loud room, Pause lift 12: %s", vd.headline); for (int i = 0; i < vd.n; ++i) printf (" | %s [%s]", vd.line[i].text, vd.line[i].fixLabel); printf ("\n");
        CHECK (vd.n > 0 && vd.line[0].issue == kNoiseLift, "noise lift not found");
        for (int i = 0; i < vd.n; ++i) applyFix (vd.line[i], pn.data());
        dn->setParams (pn.data()); render (*dn, { &z, &z }, pn, 2, 480, 0, false, 0); dn->fillView (*v);
        for (int t = 0; t < 40; ++t) vd = kn.update (*v, pn.data(), 0.1);
        printf ("  after its fix (Pause lift %.1f): %s\n", pn[pPauseLift], vd.headline);
        CHECK (vd.state == vAllEven, "noise fix: %s", vd.headline);

        // Live: an off line offers 'Level lines now' (Scanned + Scan)
        auto dl = std::make_unique<Dsp>(); dl->prepare (SR);
        auto pl = with ({ { pMaxCut, 6 } });
        render (*dl, { &tv.x, &tv.x }, pl, 2, 512, 0, false);
        VerdictKeeper kl; dl->fillView (*v);
        for (int t = 0; t < 30; ++t) vd = kl.update (*v, pl.data(), 0.1);
        printf ("  live: %s", vd.headline); for (int i = 0; i < vd.n; ++i) printf (" | %s [%s]", vd.line[i].text, vd.line[i].fixLabel); printf ("\n");
        CHECK (vd.state == vLinesOff, "live verdict");

        // MATCH LINE: latches the last line; the Target it asks for keeps that line where it is
        dl->command (Dsp::cmdMatchLine); dl->fillView (*v);
        FixTarget mf[2]; const int nm = matchLineFix (*v, pl.data(), mf);
        printf ("  match line: last line %.1f LUFS -> Target %.1f (%d changes)\n", v->lastLufs, v->matchTarget, nm);
        CHECK (v->matchSerial == 1 && std::abs (v->matchTarget - v->lastLufs) < 0.6f, "match line");
    }

    //--------------------------------------------------------------------------
    printf ("[Auto (default): learns while it plays, replays exactly, learns edits again]\n");
    {
        auto p = defaults();
        CHECK ((int) p[pMode] == kModeAuto, "default mode is not Auto");
        auto stop = [] (Dsp& d, const std::vector<float>& pp) { Sig z (64, 0.0); render (d, { &z, &z }, pp, 2, 64, 0, false, 0); };
        // a Scanned playback of a saved map: what the map says, exactly
        auto scannedRef = [&] (const std::string& st, const Sig& x) { auto e = std::make_unique<Dsp>(); e->prepare (SR); e->loadExtra (st); auto q = p; q[pMode] = kModeScanned; e->setParams (q.data()); return render (*e, { &x, &x }, q, 2, 512, 0, true); };
        auto diffCount = [] (const Run& a, const Run& b, long from, long to) { long c = 0; for (long i = from; i < to; ++i) if (a.out[0][(size_t) i] != b.out[0][(size_t) i] || a.out[1][(size_t) i] != b.out[1][(size_t) i]) ++c; return c; };
        auto staleOf = [] (Dsp& d) { auto v = std::make_unique<View>(); d.fillView (*v); return v->staleCount; };
        auto d = std::make_unique<Dsp>(); d->prepare (SR);
        const int lat = d->getLatencySamples();

        // pass 1: the transport plays: it levels live (the same as Live), and learns every line
        Run a1 = render (*d, { &tk.x, &tk.x }, p, 2, 512, 0, true);
        auto dl = std::make_unique<Dsp>(); dl->prepare (SR);
        auto pl = p; pl[pMode] = kModeLive;
        Run l1 = render (*dl, { &tk.x, &tk.x }, pl, 2, 512, 0, true);
        const long d1 = diffCount (a1, l1, 0, n + lat);
        int prints = 0; for (int i = 0; i < d->map().nFrames; ++i) if (d->map().lev[(size_t) i] != 0) ++prints;
        stop (*d, p);
        printf ("  pass 1: %ld samples differ from Live; learned %d lines (%d of %d frames printed), %d stretch\n", d1, d->map().n, prints, d->map().nFrames, d->map().nCover);
        CHECK (d1 == 0, "pass 1 is not the live levelling (%ld differ)", d1);
        CHECK (d->map().n == (int) tk.lines.size() && prints == d->map().nFrames && d->map().nCover == 1, "pass 1 learned %d lines", d->map().n);
        const std::string s1 = d->saveExtra();

        // pass 2 (a replay from the start): the learned map, exactly
        Run a2 = render (*d, { &tk.x, &tk.x }, p, 2, 512, 0, true, -1, 4242);   // random blocks too
        stop (*d, p);
        Run r2 = scannedRef (s1, tk.x);
        const long d2 = diffCount (a2, r2, lat, n + lat);
        const auto o2 = lineOutLoud (tk, std::vector<const Sig*> { &a2.out[0], &a2.out[1] }, lat);
        std::vector<double> o2N; for (int i : kNormal) o2N.push_back (o2[(size_t) i]);
        printf ("  pass 2: %ld of %ld samples differ from the map's playback; map unchanged %s; dropped %u; normal std %.2f dB\n", d2, n, d->saveExtra() == s1 ? "yes" : "NO", staleOf (*d), stdOf (o2N));
        CHECK (d2 == 0, "pass 2 is not the map (%ld differ)", d2);
        CHECK (d->saveExtra() == s1 && staleOf (*d) == 0, "same audio changed the map");
        CHECK (stdOf (o2N) <= 1.0, "pass 2 spread %.2f", stdOf (o2N));
        // a third straight pass: the same again
        Run a3 = render (*d, { &tk.x, &tk.x }, p, 2, 512, 0, true);
        CHECK (diffCount (a3, a2, lat, n + lat) == 0, "pass 3 differs from pass 2");
        stop (*d, p);

        // the audio changes: line 4 gets +6 dB of clip gain, the shout (line 6) moves 0.4 s later
        Sig x3 = tk.x;
        { const auto& L = tk.lines[3]; for (long i = L.a; i < L.b; ++i) x3[(size_t) i] = (double) (float) (tk.noise[(size_t) i] + 2.0 * (tk.x[(size_t) i] - tk.noise[(size_t) i])); }
        const long mv = (long) (0.4 * SR);
        {
            const auto& L = tk.lines[5];
            for (long i = L.a; i < L.b + mv; ++i) x3[(size_t) i] = tk.noise[(size_t) i];
            for (long i = L.a; i < L.b; ++i) x3[(size_t) (i + mv)] = (double) (float) (tk.noise[(size_t) (i + mv)] + tk.x[(size_t) i] - tk.noise[(size_t) i]);
        }
        Take t3 = tk; t3.x = x3; t3.lines[5].a += mv; t3.lines[5].b += mv;
        std::vector<uint32_t> oldIds; for (int i = 0; i < d->map().n; ++i) oldIds.push_back (d->map().lines[(size_t) i].id);
        const float oldL4 = d->map().lines[3].L; const int64_t oldS6 = d->map().lines[5].start;
        Run a4 = render (*d, { &x3, &x3 }, p, 2, 512, 0, true);
        const uint32_t dropped = staleOf (*d);
        stop (*d, p);
        auto dl3 = std::make_unique<Dsp>(); dl3->prepare (SR);
        Run l3 = render (*dl3, { &x3, &x3 }, pl, 2, 512, 0, true);
        Run r3 = scannedRef (s1, x3);   // what the OLD map would have done
        const auto oA = lineOutLoud (t3, std::vector<const Sig*> { &a4.out[0], &a4.out[1] }, lat);
        const auto oL = lineOutLoud (t3, std::vector<const Sig*> { &l3.out[0], &l3.out[1] }, lat);
        const auto oM = lineOutLoud (t3, std::vector<const Sig*> { &r3.out[0], &r3.out[1] }, lat);
        printf ("  edited audio: dropped %u map lines; line 4 out %.1f (live %.1f, the old map would give %.1f); shout out %.1f (live %.1f, old map %.1f)\n",
                dropped, oA[3], oL[3], oM[3], oA[5], oL[5], oM[5]);
        CHECK (dropped == 2, "dropped %u lines (want 2)", dropped);
        CHECK (std::abs (oA[3] - oL[3]) <= 1.0 && std::abs (oA[5] - oL[5]) <= 1.5, "edited lines not ridden live");
        // the untouched lines still play the map exactly
        long dU = 0, cU = 0;
        for (int k : { 0, 1, 2, 4, 6, 7 }) for (auto& c : tk.lines[(size_t) k].cores) for (long i = c.first; i < c.second; ++i) { ++cU; if (a4.out[0][(size_t) (i + lat)] != r3.out[0][(size_t) (i + lat)]) ++dU; }
        printf ("  untouched lines: %ld of %ld samples differ from the map\n", dU, cU);
        CHECK (dU == 0, "untouched lines left the map (%ld)", dU);
        int kept = 0; for (int i = 0; i < d->map().n; ++i) for (uint32_t id : oldIds) if (d->map().lines[(size_t) i].id == id) ++kept;
        const MapLine& n4 = d->map().lines[3]; const MapLine& n6 = d->map().lines[5];
        printf ("  learned again: line 4 L %.1f -> %.1f, shout start %+.3f s; %d lines, %d kept\n", oldL4, n4.L, (n6.start - oldS6) / SR, d->map().n, kept);
        CHECK (d->map().n == 8 && kept == 6 && std::abs (n4.L - (oldL4 + 6.0f)) < 0.6f && std::abs ((double) (n6.start - oldS6) - mv) < 0.08 * SR, "re-learned map wrong");
        // and the next pass of the edited audio is exact again
        const std::string s3 = d->saveExtra();
        Run a5 = render (*d, { &x3, &x3 }, p, 2, 512, 0, true);
        stop (*d, p);
        Run r5 = scannedRef (s3, x3);
        const long d5 = diffCount (a5, r5, lat, n + lat);
        printf ("  next pass of the edited audio: %ld samples differ from its map\n", d5);
        CHECK (d5 == 0 && d->saveExtra() == s3, "after re-learning: %ld differ", d5);

        // a loop (4 .. 12 s, four times): from the second time round, every loop is the same, and the map's
        auto dq = std::make_unique<Dsp>(); dq->prepare (SR);
        const long A = (long) (4.0 * SR), B = (long) (12.0 * SR);
        Sig part (tk.x.begin() + A, tk.x.begin() + B);
        std::vector<Run> loops;
        for (int k = 0; k < 4; ++k) loops.push_back (render (*dq, { &part, &part }, p, 2, 480, A, true, 0));
        long dL = 0; for (long i = lat; i < (long) part.size(); ++i) if (loops[2].out[0][(size_t) i] != loops[3].out[0][(size_t) i] || loops[1].out[0][(size_t) i] != loops[3].out[0][(size_t) i]) ++dL;
        long dLL = 0; for (long i = lat; i < (long) part.size(); ++i) if (loops[0].out[0][(size_t) i] != loops[1].out[0][(size_t) i]) ++dLL;
        printf ("  loop 4-12 s x4: loops 2-4 differ in %ld samples (loop 1, live, differs from loop 2 in %ld); %d lines learned\n", dL, dLL, dq->map().n);
        CHECK (dL == 0 && dLL > 0, "loops not repeatable (%ld)", dL);

        // transport chaos: 60 random jumps and plays (random blocks), then two straight passes: the second is the map
        auto dj = std::make_unique<Dsp>(); dj->prepare (SR);
        std::mt19937 jr (77);
        bool fin = true; double pk = 0;
        for (int k = 0; k < 60; ++k)
        {
            const long a = (long) (jr() % (uint32_t) n), len = (long) (0.05 * SR) + (long) (jr() % (uint32_t) (4.0 * SR));
            const long b = std::min (n, a + len);
            Sig seg (tk.x.begin() + a, tk.x.begin() + b);
            Run j = render (*dj, { &seg, &seg }, p, 2, 1 + (int) (jr() % 1024), a, (jr() % 5) != 0, 0, jr() | 1);
            fin = fin && finiteAll (j.out); pk = std::max (pk, peakOf (j.out));
        }
        const MapData& mj = dj->map();
        bool sane = mj.n <= kMaxLines; int sumNf = 0; const int nfAll = mj.nFrames, nChaos = mj.n;
        for (int i = 0; i < mj.n; ++i)
        {
            sumNf += mj.lines[(size_t) i].nf;
            if (i > 0 && mj.lines[(size_t) i].start < mj.lines[(size_t) i - 1].start + mj.lines[(size_t) i - 1].len) sane = false;
        }
        for (int i = 0; i < mj.nCover; ++i) if (mj.cover[i][1] <= mj.cover[i][0] || (i > 0 && mj.cover[i][0] <= mj.cover[i - 1][1])) sane = false;
        int cutAfterChaos = 0; for (int i = 0; i < mj.n; ++i) if (mj.lines[(size_t) i].flags & lfCut) ++cutAfterChaos;
        render (*dj, { &tk.x, &tk.x }, p, 2, 512, 0, true); stop (*dj, p);
        int cutLeft = 0; for (int i = 0; i < mj.n; ++i) if (mj.lines[(size_t) i].flags & lfCut) ++cutLeft;
        const std::string sj = dj->saveExtra();
        Run aj = render (*dj, { &tk.x, &tk.x }, p, 2, 512, 0, true); stop (*dj, p);
        Run rj = scannedRef (sj, tk.x);
        const long dJ = diffCount (aj, rj, lat, n + lat);
        printf ("  60 random jumps: finite %s, peak %.1f dBFS, map sane %s (%d lines, %d heard in part); after a straight pass %d in part, next pass differs from the map in %ld samples\n",
                fin ? "yes" : "NO", db (pk), sane ? "yes" : "NO", nChaos, cutAfterChaos, cutLeft, dJ);
        CHECK (fin && pk <= std::pow (10.0, -1.0 / 20.0) * 1.001 && sane && sumNf == nfAll, "jumps: unsafe (peak %.2f, sane %d, frames %d / %d)", db (pk), (int) sane, sumNf, nfAll);
        CHECK (cutLeft == 0 && dJ == 0, "after jumps: %d partial lines, %ld differ", cutLeft, dJ);

        // Line gap changed: the lines are learned again on the next pass, then exact
        auto pg = p; pg[pLineGap] = 0.4f;
        d->setParams (pg.data());
        int rel = 0; for (int i = 0; i < d->map().n; ++i) if (d->map().lines[(size_t) i].flags & lfRelearn) ++rel;
        render (*d, { &x3, &x3 }, pg, 2, 512, 0, true); stop (*d, pg);
        int relLeft = 0; for (int i = 0; i < d->map().n; ++i) if (d->map().lines[(size_t) i].flags & lfRelearn) ++relLeft;
        const std::string sg = d->saveExtra();
        Run ag = render (*d, { &x3, &x3 }, pg, 2, 512, 0, true); stop (*d, pg);
        auto eg = std::make_unique<Dsp>(); eg->prepare (SR); eg->loadExtra (sg); auto qg = pg; qg[pMode] = kModeScanned; eg->setParams (qg.data());
        Run rg = render (*eg, { &x3, &x3 }, qg, 2, 512, 0, true);
        const long dG = diffCount (ag, rg, lat, n + lat);
        printf ("  Line gap 0.6 -> 0.4 s: %d lines marked, %d left after a pass (%d lines); next pass differs in %ld\n", rel, relLeft, d->map().n, dG);
        CHECK (rel == 8 && relLeft == 0 && dG == 0, "line gap relearn");

        // the other Delay choices, and the take with an S and a pop: no line dropped, the replay is the map
        {
            long worst = 0; uint32_t drops = 0;
            for (int li : { 0, 2 })
                for (const Take* t : { &tk, &tb })
                {
                    auto q = p; q[pLatency] = (float) li;
                    auto e = std::make_unique<Dsp>(); e->prepare (SR); e->setParams (q.data());
                    const int lt = e->getLatencySamples();
                    render (*e, { &t->x, &t->x }, q, 2, 512, 0, true); stop (*e, q);
                    const std::string st = e->saveExtra();
                    Run b = render (*e, { &t->x, &t->x }, q, 2, 333, 0, true); stop (*e, q);
                    drops += staleOf (*e);
                    auto f = std::make_unique<Dsp>(); f->prepare (SR); f->loadExtra (st); auto qs = q; qs[pMode] = kModeScanned; f->setParams (qs.data());
                    Run rr = render (*f, { &t->x, &t->x }, qs, 2, 512, 0, true);
                    worst = std::max (worst, diffCount (b, rr, lt, n + lt));
                }
            printf ("  Delay 250 ms / 1.5 s, clean and with bursts: replays differ from the map in %ld samples at most; %u lines dropped\n", worst, drops);
            CHECK (worst == 0 && drops == 0, "replay at other delays: %ld differ, %u dropped", worst, drops);
        }

        // no transport (or Live): nothing is learned
        auto dn = std::make_unique<Dsp>(); dn->prepare (SR);
        render (*dn, { &tk.x, &tk.x }, p, 2, 512, 0, false);
        auto dln = std::make_unique<Dsp>(); dln->prepare (SR);
        render (*dln, { &tk.x, &tk.x }, pl, 2, 512, 0, true); stop (*dln, pl);
        CHECK (dn->map().n == 0 && dln->map().n == 0, "learned without a transport or in Live");
    }

    //--------------------------------------------------------------------------
    printf ("[presets, 44.1 / 96 kHz, parameter jumps]\n");
    {
        int bad = 0;
        for (size_t k = 0; k < presets().size(); ++k)
        {
            auto p = sk::presetValues (presets()[k], kParams, kNumParams);
            auto d = std::make_unique<Dsp>(); d->prepare (SR);
            scanPass (*d, tk.x, p);
            p[pMode] = kModeScanned;
            Run r = render (*d, { &tk.x, &tk.x }, p, 2, 512, 0, true);
            if (! finiteAll (r.out) || peakOf (r.out) > 0.9 || d->map().n < 6) { ++bad; printf ("  preset %s: peak %.2f, %d lines\n", presets()[k].name, peakOf (r.out), d->map().n); }
        }
        CHECK (bad == 0, "%d presets misbehave", bad);
        printf ("  %zu presets render (finite, under the ceiling, lines found)\n", presets().size());
        for (double sr : { 44100.0, 96000.0 })
        {
            const double sv = SR; SR = sr;
            const Take t2 = makeTake (kSpec, false);
            auto d = std::make_unique<Dsp>(); d->prepare (sr);
            auto p = defaults();
            Run r = render (*d, { &t2.x, &t2.x }, p, 2, 512, 0, false);
            const auto o = lineOutLoud (t2, std::vector<const Sig*> { &r.out[0], &r.out[1] }, d->getLatencySamples());
            std::vector<double> oN; for (int i : kNormal) oN.push_back (o[(size_t) i]);
            printf ("  %.1f kHz live: normal std %.2f dB\n", sr / 1000.0, stdOf (oN));
            CHECK (stdOf (oN) <= 1.0 && finiteAll (r.out), "%.0f Hz spread %.2f", sr, stdOf (oN));
            SR = sv;
        }
        // every parameter jumping at random every block
        auto d = std::make_unique<Dsp>(); d->prepare (SR);
        std::mt19937 rr (3);
        double x[8] = {}, o[8];
        bool okJ = true;
        for (long i = 0; i < n; ++i)
        {
            if ((i % 512) == 0)
            {
                std::vector<float> p (kNumParams);
                for (int k = 0; k < kNumParams; ++k) { const auto& pi = kParams[k]; p[(size_t) k] = pi.lo + (pi.hi - pi.lo) * (float) (rr() % 1000) / 999.0f; if (pi.kind != 0) p[(size_t) k] = std::round (p[(size_t) k]); }
                p[pLatency] = 1;
                d->setParams (p.data());
                d->setPlayhead (i, (rr() % 4) != 0);
            }
            x[0] = x[1] = tk.x[(size_t) i];
            d->processMulti (x, 2, o);
            if (! std::isfinite (o[0]) || std::abs (o[0]) > 1.0) okJ = false;
        }
        CHECK (okJ, "parameter jumps: non-finite or over 0 dBFS");
    }

    printf ("\n%d checks, %d failed\n", checks, fails);
    return fails == 0 ? 0 : 1;
}
