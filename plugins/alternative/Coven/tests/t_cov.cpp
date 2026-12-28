// Coven offline test: several instances in one process with the real registry, and the sidechain.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/alternative/Coven/Source plugins/alternative/Coven/tests/t_cov.cpp -o /tmp/t_cov && /tmp/t_cov
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <memory>
#include <random>
#include <vector>
#include "CovenDsp.h"

using namespace cov;
static int fails = 0, checks = 0;
#define CHECK(c, ...) do { ++checks; if (! (c)) { ++fails; printf ("  FAIL: "); printf (__VA_ARGS__); printf ("\n"); } } while (0)
using Sig = std::vector<double>;
static double SR = 48000.0;
static double db (double x) { return 10.0 * std::log10 (std::max (x, 1e-30)); }   // power -> dB

static std::vector<float> defaults() { std::vector<float> p (kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def; return p; }
static std::vector<float> withP (std::initializer_list<std::pair<int, float>> kv, std::vector<float> p = defaults()) { for (auto& k : kv) p[(size_t) k.first] = k.second; return p; }

//==============================================================================
// filters for measuring
struct Bi
{
    double b0, b1, b2, a1, a2, z1 = 0, z2 = 0;
    double run (double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
};
static Bi lp (double f, double q, double sr = SR) { const double w = 2 * M_PI * f / sr, al = std::sin (w) / (2 * q), c = std::cos (w), a0 = 1 + al; return { (1 - c) / 2 / a0, (1 - c) / a0, (1 - c) / 2 / a0, -2 * c / a0, (1 - al) / a0 }; }
static Bi hp (double f, double q, double sr = SR) { const double w = 2 * M_PI * f / sr, al = std::sin (w) / (2 * q), c = std::cos (w), a0 = 1 + al; return { (1 + c) / 2 / a0, -(1 + c) / a0, (1 + c) / 2 / a0, -2 * c / a0, (1 - al) / a0 }; }

// band energy (mean square) of x[from..to) through a 4th-order band (lo .. hi; lo = 0: low-pass only)
static double bandE (const Sig& x, long from, long to, double lo, double hi)
{
    Bi h1 = hp (std::max (lo, 1.0), 0.5412), h2 = hp (std::max (lo, 1.0), 1.3066), l1 = lp (hi, 0.5412), l2 = lp (hi, 1.3066);
    double e = 0;
    for (long i = 0; i < (long) x.size() && i < to; ++i)
    {
        double y = x[(size_t) i];
        if (lo > 0) y = h2.run (h1.run (y));
        if (hi < 20000) y = l2.run (l1.run (y));
        if (i >= from) e += y * y;
    }
    return e / std::max (1L, to - from);
}
// K-weighted mean square (BS.1770 at 48 kHz) of a stereo pair
static double kLoud (const Sig& L, const Sig& R, long from, long to)
{
    double e = 0;
    for (int c = 0; c < 2; ++c)
    {
        const Sig& x = c ? R : L;
        Bi s { 1.53512485958697, -2.69169618940638, 1.19839281085285, -1.69065929318241, 0.73248077421585 };
        Bi h { 1.0, -2.0, 1.0, -1.99004745483398, 0.99007225036621 };
        for (long i = 0; i < to && i < (long) x.size(); ++i) { const double y = h.run (s.run (x[(size_t) i])); if (i >= from) e += y * y; }
    }
    return e / std::max (1L, to - from);
}

//==============================================================================
// the synthetic stack: a hit every 1.5 s
struct Layer { Sig L, R; };
enum { LImpact, LBody, LTail, LSub, LAir, kNL };
static const int kRoleOf[kNL] = { rImpact, rBody, rTail, rSub, rAir };
static const char* kLName[kNL] = { "impact", "body", "tail", "sub", "air" };

struct StackOpts { double seconds = 12.0; double impactDelayMs = 0; bool impactInvert = false; bool tailSub = false; double mud = 1.0; uint32_t seed = 7; double hitEvery = 1.5; };

static std::vector<Layer> makeStack (const StackOpts& o, double sr = SR)
{
    const long n = (long) (o.seconds * sr);
    std::vector<Layer> s (kNL);
    for (auto& l : s) { l.L.assign ((size_t) n, 0.0); l.R.assign ((size_t) n, 0.0); }
    std::mt19937 rng (o.seed);
    std::normal_distribution<double> g (0.0, 1.0);
    auto noise = [&] (Bi f1, Bi f2, Bi f3, Bi f4, long len, double amp, double tau, double attack, Sig& L, Sig& R, long at, uint32_t)
    {
        Bi fL[4] = { f1, f2, f3, f4 }, fR[4] = { f1, f2, f3, f4 };
        for (long i = 0; i < len && at + i < n; ++i)
        {
            const double t = i / sr, env = amp * std::exp (-t / tau) * std::min (1.0, t / attack);
            double a = g (rng), b = 0.6 * a + 0.8 * g (rng);
            for (auto& f : fL) a = f.run (a);
            for (auto& f : fR) b = f.run (b);
            L[(size_t) (at + i)] += env * a; R[(size_t) (at + i)] += env * b;
        }
    };
    for (double t0 = 0.5; t0 < o.seconds - 1.2; t0 += o.hitEvery)
    {
        const long at = (long) (t0 * sr);
        // IMPACT: a bright noisy crack, a 90 Hz punch (in phase with the body's) and some mud
        {
            const long ai = at + (long) std::lround (o.impactDelayMs * 0.001 * sr);
            Sig iL ((size_t) n, 0.0), iR ((size_t) n, 0.0);
            noise (hp (1500, 0.7, sr), hp (1500, 0.7, sr), lp (12000, 0.7, sr), lp (12000, 0.7, sr), (long) (0.12 * sr), 0.9, 0.012, 0.0004, iL, iR, ai, 1);
            noise (hp (150, 0.7, sr), hp (150, 0.7, sr), lp (300, 0.7, sr), lp (300, 0.7, sr), (long) (0.3 * sr), 1.1 * o.mud, 0.07, 0.002, iL, iR, ai, 2);
            for (long i = 0; i < (long) (0.25 * sr) && ai + i < n; ++i)
            {
                const double t = i / sr, v = 0.35 * std::sin (2 * M_PI * 90.0 * t) * std::exp (-t / 0.06) * std::min (1.0, t / 0.001);
                iL[(size_t) (ai + i)] += v; iR[(size_t) (ai + i)] += v;
            }
            const double sg = o.impactInvert ? -1.0 : 1.0;
            for (long i = 0; i < n; ++i) { s[LImpact].L[(size_t) i] += sg * iL[(size_t) i]; s[LImpact].R[(size_t) i] += sg * iR[(size_t) i]; }
        }
        // BODY: a 90 Hz thump with a 150-300 Hz mud band
        for (long i = 0; i < (long) (0.9 * sr) && at + i < n; ++i)
        {
            const double t = i / sr, v = 0.5 * std::sin (2 * M_PI * 90.0 * t) * std::exp (-t / 0.22) * std::min (1.0, t / 0.001);
            s[LBody].L[(size_t) (at + i)] += v; s[LBody].R[(size_t) (at + i)] += v;
        }
        noise (hp (150, 0.7, sr), hp (150, 0.7, sr), lp (300, 0.7, sr), lp (300, 0.7, sr), (long) (0.8 * sr), 0.9 * o.mud, 0.20, 0.002, s[LBody].L, s[LBody].R, at, 3);
        // TAIL: decaying mid noise, mud, optionally a 40 Hz rumble
        noise (hp (500, 0.7, sr), hp (500, 0.7, sr), lp (4000, 0.7, sr), lp (4000, 0.7, sr), (long) (1.4 * sr), 0.30, 0.45, 0.02, s[LTail].L, s[LTail].R, at, 4);
        noise (hp (150, 0.7, sr), hp (150, 0.7, sr), lp (300, 0.7, sr), lp (300, 0.7, sr), (long) (1.4 * sr), 0.8 * o.mud, 0.40, 0.02, s[LTail].L, s[LTail].R, at, 5);
        if (o.tailSub)
            for (long i = 0; i < (long) (1.2 * sr) && at + i < n; ++i)
            {
                const double t = i / sr, v = 0.25 * std::sin (2 * M_PI * 40.0 * t + 1.0) * std::exp (-t / 0.5) * std::min (1.0, t / 0.03);
                s[LTail].L[(size_t) (at + i)] += v; s[LTail].R[(size_t) (at + i)] += v;
            }
        // SUB: a 50 Hz sine burst
        for (long i = 0; i < (long) (0.6 * sr) && at + i < n; ++i)
        {
            const double t = i / sr, env = std::min (1.0, t / 0.004) * (t < 0.4 ? 1.0 : std::max (0.0, 1.0 - (t - 0.4) / 0.2));
            const double v = 0.5 * std::sin (2 * M_PI * 50.0 * t) * env;
            s[LSub].L[(size_t) (at + i)] += v; s[LSub].R[(size_t) (at + i)] += v;
        }
        // AIR: high noise
        noise (hp (6000, 0.7, sr), hp (6000, 0.7, sr), lp (18000, 0.7, sr), lp (18000, 0.7, sr), (long) (0.6 * sr), 0.25, 0.15, 0.003, s[LAir].L, s[LAir].R, at, 6);
    }
    return s;
}

//==============================================================================
// instances
struct Inst
{
    std::unique_ptr<Dsp> d;
    std::vector<float> p;
    const Layer* in = nullptr;
    Sig oL, oR;
    bool useSc = false; Layer scIn;   // sidechain feed
    bool valid = true;                // playhead valid
    long long posOffset = 0;          // a different timeline (stress)
    VerdictKeeper keeper; Verdict verdict; View view;
    double nextPoll = 0.1;
};

static std::unique_ptr<Inst> makeInst (const Layer* in, std::vector<float> p, double sr = SR)
{
    auto x = std::make_unique<Inst>();
    x->d = std::make_unique<Dsp>();
    x->d->prepare (sr);
    x->d->setOutput (sk::OutMode::stereo, 0.0);
    x->p = std::move (p);
    x->in = in;
    return x;
}

using BlockFn = std::function<int (long long cycle)>;
using OrderFn = std::function<void (std::vector<int>&, long long cycle)>;

// The host: every cycle, one block for every instance (in the given order); an instance may split
// its block (split > 0). Outputs have n + latency samples.
static void runHost (std::vector<Inst*>& xs, long long n, BlockFn blk, OrderFn ord = nullptr, int split = 0, uint32_t seed = 1, double sr = SR)
{
    std::mt19937 rng (seed);
    const int lat = xs.empty() ? 0 : xs[0]->d->getLatencySamples();
    const long long total = n + lat;
    for (auto* x : xs) { x->oL.assign ((size_t) total, 0.0); x->oR.assign ((size_t) total, 0.0); }
    std::vector<int> order (xs.size());
    for (size_t i = 0; i < xs.size(); ++i) order[i] = (int) i;
    long long pos = 0, cycle = 0;
    double o[sk::MaxOut];
    while (pos < total)
    {
        const int B = (int) std::min<long long> (blk (cycle), total - pos);
        if (ord) ord (order, cycle);
        for (int k : order)
        {
            Inst& x = *xs[(size_t) k];
            int done = 0;
            while (done < B)
            {
                int b = B - done;
                if (split > 0) b = std::min (b, 1 + (int) (rng() % (unsigned) split));
                x.d->setParams (x.p.data());
                x.d->setPlayhead (pos + done + x.posOffset, x.valid);
                for (int i = 0; i < b; ++i)
                {
                    const long long t = pos + done + i;
                    double in[8] = {};
                    if (t < n) { in[0] = x.in->L[(size_t) t]; in[1] = x.in->R[(size_t) t]; }
                    if (x.useSc) { const double sc[2] = { t < n ? x.scIn.L[(size_t) t] : 0.0, t < n ? x.scIn.R[(size_t) t] : 0.0 }; x.d->sidechain (sc, 2); }
                    x.d->processMulti (in, 2, o);
                    x.oL[(size_t) t] = o[0]; x.oR[(size_t) t] = o[1];
                }
                done += b;
            }
        }
        pos += B;
        ++cycle;
        // the editors' timers
        for (auto* x : xs)
            while (pos / sr >= x->nextPoll)
            {
                x->d->fillView (x->view);
                x->verdict = x->keeper.update (x->view, x->p.data(), 0.1);
                x->nextPoll += 0.1;
            }
    }
}
static BlockFn fixedBlock (int b) { return [b] (long long) { return b; }; }

static Layer sumOf (const std::vector<Layer>& s, int except = -1)
{
    Layer r; r.L.assign (s[0].L.size(), 0.0); r.R.assign (s[0].L.size(), 0.0);
    for (int k = 0; k < (int) s.size(); ++k) if (k != except) for (size_t i = 0; i < r.L.size(); ++i) { r.L[i] += s[(size_t) k].L[i]; r.R[i] += s[(size_t) k].R[i]; }
    return r;
}
// mono sum of the instances' outputs (latency removed) / of the inputs
static Sig outMono (const std::vector<Inst*>& xs, long long n, int lat)
{
    Sig m ((size_t) n, 0.0);
    for (auto* x : xs) for (long long i = 0; i < n; ++i) m[(size_t) i] += 0.5 * (x->oL[(size_t) (i + lat)] + x->oR[(size_t) (i + lat)]);
    return m;
}
static Sig inMono (const std::vector<Layer>& s, std::initializer_list<int> which, long long n)
{
    Sig m ((size_t) n, 0.0);
    for (int k : which) for (long long i = 0; i < n; ++i) m[(size_t) i] += 0.5 * (s[(size_t) k].L[(size_t) i] + s[(size_t) k].R[(size_t) i]);
    return m;
}
static bool finite (const Inst& x) { for (size_t i = 0; i < x.oL.size(); ++i) if (! std::isfinite (x.oL[i]) || ! std::isfinite (x.oR[i]) || std::abs (x.oL[i]) > 100) return false; return true; }

struct Stack
{
    std::vector<std::unique_ptr<Inst>> own;
    std::vector<Inst*> xs;
    Inst* master = nullptr;
};
static Stack makeLayers (const std::vector<Layer>& s, std::function<std::vector<float> (int)> pf, bool withMaster = false, const Layer* bus = nullptr)
{
    Stack st;
    for (int k = 0; k < kNL; ++k) { st.own.push_back (makeInst (&s[(size_t) k], pf (k))); st.xs.push_back (st.own.back().get()); }
    if (withMaster) { st.own.push_back (makeInst (bus, withP ({ { pRole, rMaster } }))); st.master = st.own.back().get(); st.xs.push_back (st.master); }
    return st;
}
static int usedSlots() { int u = 0; for (auto& s : link::registry().slot) u += s.used.load(); return u; }

//==============================================================================
#ifndef COV_HOST_ONLY   // (t_master.cpp borrows the host and the layers above)
int main (int argc, char** argv)
{
    const uint32_t seed = argc > 1 ? (uint32_t) atoi (argv[1]) : 7;
    printf ("Coven offline test (seed %u)\n", seed);
    StackOpts base; base.seed = seed;
    const auto clean = makeStack (base);
    const long long n = (long long) clean[0].L.size();
    const long from = (long) (3.5 * SR), to = (long) n;

    //--------------------------------------------------------------------------
    printf ("[latency]\n");
    {
        for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
        {
            Dsp d; d.prepare (sr);
            const int want = sr <= 50000 ? 1024 : (sr <= 100000 ? 2048 : 4096);
            CHECK (d.getLatencySamples() == want, "latency %d at %.0f (want %d)", d.getLatencySamples(), sr, want);
            printf ("  %.1f kHz: %d samples (%.1f ms)\n", sr / 1000, d.getLatencySamples(), 1000.0 * d.getLatencySamples() / sr);
        }
        Layer imp; imp.L.assign (20000, 0.0); imp.R.assign (20000, 0.0); imp.L[100] = imp.R[100] = 1.0;
        auto x = makeInst (&imp, defaults());
        std::vector<Inst*> v { x.get() };
        runHost (v, 20000, fixedBlock (333));
        CHECK (x->oL[100 + 1024] == 1.0 && x->oR[100 + 1024] == 1.0, "impulse at the latency");
        CHECK (x->d->getLatencySamples() == 1024, "latency constant");
    }

    //--------------------------------------------------------------------------
    printf ("[transparent]\n");
    {
        // alone, defaults and every preset: bit exact (nobody visible: carve 0, no low cut, no shift);
        // the presets with a Manual low cut keep it (it is the user's own filter), and the Role Shape
        // (the presets set it; it is the layer's own EQ and compressor) is set to 0 here
        int pi = 0;
        for (const auto& pr : presets())
        {
            if (sk::presetValues (pr, kParams, kNumParams)[pLowEnd] == mManual) continue;
            auto pv = sk::presetValues (pr, kParams, kNumParams); pv[pRoleShape] = 0; pv[pMatch] = pv[pGlue] = 0;   // (Match and Glue: t_master.cpp)
            auto x = makeInst (&clean[LTail], pv);
            std::vector<Inst*> v { x.get() };
            runHost (v, n, fixedBlock (512));
            bool exact = true;
            for (long long i = 0; i < n; ++i) if (x->oL[(size_t) (i + 1024)] != clean[LTail].L[(size_t) i] || x->oR[(size_t) (i + 1024)] != clean[LTail].R[(size_t) i]) { exact = false; break; }
            CHECK (exact, "alone, preset %s: bit exact", pr.name);
            if (pi++ == 0) { x->d->fillView (x->view); CHECK (x->view.transport == tNone && x->view.seen == 1, "alone: sees nobody"); }
        }
        // mono, 5.1, 7.1 alone with defaults
        for (int nc : { 1, 6, 8 })
        {
            Dsp d; d.prepare (SR); d.setOutput (nc == 8 ? sk::OutMode::surround71 : (nc == 6 ? sk::OutMode::surround51 : sk::OutMode::stereo), 0);
            auto p = defaults(); d.setParams (p.data()); d.setPlayhead (0, true);
            std::mt19937 r (3); std::normal_distribution<double> g;
            std::vector<std::vector<double>> in ((size_t) nc, std::vector<double> (30000));
            for (auto& c : in) for (auto& s : c) s = 0.2 * g (r);
            bool exact = true; double o[8];
            for (int i = 0; i < 30000 + 1024; ++i)
            {
                double x[8] = {}; for (int c = 0; c < nc; ++c) x[c] = i < 30000 ? in[(size_t) c][(size_t) i] : 0.0;
                d.processMulti (x, nc, o);
                if (i >= 1024) for (int c = 0; c < (nc == 1 ? 2 : nc); ++c) if (o[c] != in[(size_t) (nc == 1 ? 0 : c)][(size_t) (i - 1024)]) exact = false;
            }
            CHECK (exact, "%d channels alone: bit exact", nc);
        }
        // the whole stack with defaults (every module off): bit exact although they see each other
        auto st = makeLayers (clean, [] (int k) { return withP ({ { pRole, (float) kRoleOf[k] } }); });
        runHost (st.xs, n, fixedBlock (512));
        bool exact = true;
        for (int k = 0; k < kNL; ++k) for (long long i = 0; i < n; ++i) if (st.xs[(size_t) k]->oL[(size_t) (i + 1024)] != clean[(size_t) k].L[(size_t) i]) exact = false;
        st.xs[0]->d->fillView (st.xs[0]->view);
        CHECK (exact, "stack, every module off: bit exact");
        CHECK (st.xs[0]->view.transport == tSame && st.xs[0]->view.seen == 5, "impact sees %d layers by %s", st.xs[0]->view.seen, kTransportNames[st.xs[0]->view.transport]);
        printf ("  impact sees %d layers (%s)\n", st.xs[0]->view.seen, kTransportNames[st.xs[0]->view.transport]);
    }
    CHECK (usedSlots() == 0, "slots released (%d used)", usedSlots());

    //--------------------------------------------------------------------------
    printf ("[carve]\n");
    {
        const Sig inSum = inMono (clean, { 0, 1, 2, 3, 4 }, n);
      for (float maxCut : { 6.0f, 12.0f })
      {
        auto carveP = [maxCut] (int k) { return withP ({ { pRole, (float) kRoleOf[k] }, { pDepth, 100 }, { pMaxCut, maxCut } }); };
        auto st = makeLayers (clean, carveP);
        runHost (st.xs, n, fixedBlock (512));
        const Sig outSum = outMono (st.xs, n, 1024);
        const double mudIn = bandE (inSum, from, to, 150, 300), mudOut = bandE (outSum, from, to, 150, 300);
        // where the layers overlap: the first 0.3 s of every hit
        auto overlapE = [&] (const Sig& x)
        {
            Sig y = x; Bi h1 = hp (150, 0.5412), h2 = hp (150, 1.3066), l1 = lp (300, 0.5412), l2 = lp (300, 1.3066);
            for (auto& v : y) v = l2.run (l1.run (h2.run (h1.run (v))));
            double e = 0;
            for (double t0 = 0.5 + 3 * 1.5; t0 < 12.0 - 1.2; t0 += 1.5) for (long i = (long) (t0 * SR); i < (long) ((t0 + 0.3) * SR); ++i) e += y[(size_t) i] * y[(size_t) i];
            return e;
        };
        const double ovl = db (overlapE (outSum)) - db (overlapE (inSum));
        Layer sIn = sumOf (clean); Layer sOut; sOut.L.assign ((size_t) n, 0.0); sOut.R.assign ((size_t) n, 0.0);
        for (auto* x : st.xs) for (long long i = 0; i < n; ++i) { sOut.L[(size_t) i] += x->oL[(size_t) (i + 1024)]; sOut.R[(size_t) i] += x->oR[(size_t) (i + 1024)]; }
        const double lIn = db (kLoud (sIn.L, sIn.R, from, to)), lOut = db (kLoud (sOut.L, sOut.R, from, to));
        printf ("  Max Cut %.0f dB: sum 150-300 Hz %.2f dB where the layers overlap (first 0.3 s of each hit), %.2f dB overall; sum loudness %+.2f dB\n", maxCut, ovl, db (mudOut) - db (mudIn), lOut - lIn);
        const double want = maxCut > 6 ? -2.2 : -1.4;
        CHECK (ovl <= want, "planted overlap in the sum down %.1f dB or more (%.2f)", -want, ovl);
        CHECK (db (mudOut) - db (mudIn) <= want + 0.3, "mud in the sum down overall (%.2f)", db (mudOut) - db (mudIn));
        CHECK (std::abs (lOut - lIn) <= 1.0, "sum loudness within 1 dB (%+.2f)", lOut - lIn);
        for (int k = 0; k < kNL; ++k)
        {
            Inst& x = *st.xs[(size_t) k];
            Sig oL ((size_t) n), oR ((size_t) n);
            for (long long i = 0; i < n; ++i) { oL[(size_t) i] = x.oL[(size_t) (i + 1024)]; oR[(size_t) i] = x.oR[(size_t) (i + 1024)]; }
            const double d = db (kLoud (oL, oR, from, to)) - db (kLoud (clean[(size_t) k].L, clean[(size_t) k].R, from, to));
            x.d->fillView (x.view);
            double mx = 0; for (int b = 0; b < kBands; ++b) mx = std::min (mx, (double) x.view.carveDb[b]);
            printf ("  %-6s carve 173/231/308/411 Hz: %.1f %.1f %.1f %.1f; level vs others %.1f %.1f %.1f\n", kLName[k], x.view.carveDb[7], x.view.carveDb[8], x.view.carveDb[9], x.view.carveDb[10],
                    x.view.meDb[7] - x.view.othersDb[7], x.view.meDb[8] - x.view.othersDb[8], x.view.meDb[9] - x.view.othersDb[9]);
            printf ("  %-6s loudness %+.2f dB, deepest carve %.1f dB, make-up %+.2f dB, mud %.2f -> %.2f\n", kLName[k], d, mx, x.view.compDb, x.view.mudDb, x.view.mudPostDb);
            CHECK (d > -1.5 && d < 1.0, "%s still there (loudness %+.2f dB)", kLName[k], d);
            CHECK (mx >= -maxCut - 0.01, "%s carve within Max Cut", kLName[k]);
            CHECK (finite (x), "%s finite", kLName[k]);
        }
        // the body owns the mud band: it is not carved there
        st.xs[LBody]->d->fillView (st.xs[LBody]->view);
        CHECK (st.xs[LBody]->view.carveDb[8] > -0.3f, "body keeps 230 Hz (%.2f dB)", st.xs[LBody]->view.carveDb[8]);
        st.xs[LTail]->d->fillView (st.xs[LTail]->view);
        CHECK (st.xs[LTail]->view.carveDb[8] < -2.0f, "tail gives way at 230 Hz (%.2f dB)", st.xs[LTail]->view.carveDb[8]);
      }
    }

    //--------------------------------------------------------------------------
    printf ("[low end]\n");
    {
        StackOpts o = base; o.tailSub = true;
        const auto s = makeStack (o);
        auto st = makeLayers (s, [] (int k) { return withP ({ { pRole, (float) kRoleOf[k] }, { pLowEnd, mAuto } }); });
        runHost (st.xs, n, fixedBlock (512));
        auto subOf = [&] (const Inst& x, const Layer& in, double& before, double& after)
        {
            Sig a ((size_t) n), b ((size_t) n);
            for (long long i = 0; i < n; ++i) { a[(size_t) i] = 0.5 * (in.L[(size_t) i] + in.R[(size_t) i]); b[(size_t) i] = 0.5 * (x.oL[(size_t) (i + 1024)] + x.oR[(size_t) (i + 1024)]); }
            before = db (bandE (a, from, to, 0, 55)); after = db (bandE (b, from, to, 0, 55));
        };
        double b0, a0, b1, a1;
        subOf (*st.xs[LTail], s[LTail], b0, a0);
        subOf (*st.xs[LSub], s[LSub], b1, a1);
        st.xs[LTail]->d->fillView (st.xs[LTail]->view);
        printf ("  tail under 55 Hz %.1f -> %.1f dB (low cut %.0f Hz); sub %.2f -> %.2f dB\n", b0, a0, st.xs[LTail]->view.lowCutHz, b1, a1);
        CHECK (a0 - b0 <= -12.0, "tail's sub removed (%.1f dB)", a0 - b0);
        CHECK (std::abs (a1 - b1) < 0.1, "sub layer keeps its sub (%.2f dB)", a1 - b1);
        CHECK (st.xs[LTail]->view.lowCutHz > 50 && st.xs[LTail]->view.lowCutHz <= 160, "tail corner %.0f Hz", st.xs[LTail]->view.lowCutHz);
        st.xs[LBody]->d->fillView (st.xs[LBody]->view);
        CHECK (st.xs[LBody]->view.lowCutHz == 0, "body keeps its lows");
        // manual
        auto x = makeInst (&s[LAir], withP ({ { pRole, rAir }, { pLowEnd, mManual }, { pLowCut, 300 } }));
        std::vector<Inst*> v { x.get() };
        runHost (v, n, fixedBlock (512));
        x->d->fillView (x->view);
        CHECK (x->view.lowCutHz == 300, "manual corner");
    }

    //--------------------------------------------------------------------------
    printf ("[align]\n");
    {
        StackOpts o = base; o.impactDelayMs = 7.0;
        const auto s = makeStack (o);
        double lowOff = 0, lowOn = 0, found = 0;
        for (int pass = 0; pass < 2; ++pass)
        {
            auto st = makeLayers (s, [pass] (int k) { return withP ({ { pRole, (float) kRoleOf[k] }, { pAlign, pass ? mAuto : mOff } }); });
            runHost (st.xs, n, fixedBlock (512));
            const Sig m = outMono (st.xs, n, 1024);
            (pass ? lowOn : lowOff) = db (bandE (m, from, to, 70, 130));
            st.xs[LImpact]->d->fillView (st.xs[LImpact]->view);
            const View& v = st.xs[LImpact]->view;
            if (pass) found = v.lateMs;
            printf ("  align %s: impact late %.2f ms (conf %.2f), shift %.2f ms, sum 70-130 Hz %.2f dB\n", pass ? "Auto" : "Off ", v.lateMs, v.alignConf, v.shiftMs, pass ? lowOn : lowOff);
            if (pass)
            {
                for (int k = 1; k < kNL; ++k) { st.xs[(size_t) k]->d->fillView (st.xs[(size_t) k]->view); CHECK (std::abs (st.xs[(size_t) k]->view.shiftMs) < 0.3, "%s not moved (%.2f)", kLName[k], st.xs[(size_t) k]->view.shiftMs); }
            }
        }
        CHECK (std::abs (found - 7.0) <= 0.5, "delay found within 0.5 ms (%.2f)", found);
        CHECK (lowOn > lowOff + 0.5, "summed low band improves (%+.2f dB)", lowOn - lowOff);
    }

    //--------------------------------------------------------------------------
    printf ("[polarity]\n");
    {
        StackOpts o = base; o.impactInvert = true;
        const auto s = makeStack (o);
        double lowOff = 0, lowOn = 0;
        for (int pass = 0; pass < 2; ++pass)
        {
            auto st = makeLayers (s, [pass] (int k) { return withP ({ { pRole, (float) kRoleOf[k] }, { pPolarity, pass ? mAuto : mOff } }); });
            runHost (st.xs, n, fixedBlock (512));
            const Sig m = outMono (st.xs, n, 1024);
            (pass ? lowOn : lowOff) = db (bandE (m, from, to, 70, 130));
            st.xs[LImpact]->d->fillView (st.xs[LImpact]->view);
            const View& v = st.xs[LImpact]->view;
            printf ("  polarity %s: impact flip %d, low corr %.2f, sum 70-130 Hz %.2f dB, worst band %.0f Hz %.1f -> %.1f dB\n", pass ? "Auto" : "Off ", v.polarity, v.lowCorr, pass ? lowOn : lowOff, v.cancelHz, v.cancelRawDb, v.cancelPostDb);
            if (pass) CHECK (v.polarity == -1, "impact flipped");
            else CHECK (v.polarity == 1 && v.lowCorr < -0.3, "inverted impact seen (corr %.2f)", v.lowCorr);
            if (pass) { st.xs[LBody]->d->fillView (st.xs[LBody]->view); CHECK (st.xs[LBody]->view.polarity == 1, "body not flipped"); }
        }
        CHECK (lowOn > lowOff + 1.0, "summed low band rises (%+.2f dB)", lowOn - lowOff);
        // a clean stack is never flipped
        auto st = makeLayers (clean, [] (int k) { return withP ({ { pRole, (float) kRoleOf[k] }, { pPolarity, mAuto } }); });
        runHost (st.xs, n, fixedBlock (512));
        int flips = 0; for (auto* x : st.xs) { x->d->fillView (x->view); flips += x->view.polarity < 0; }
        CHECK (flips == 0, "clean stack: no flips (%d)", flips);
    }

    //--------------------------------------------------------------------------
    printf ("[weight]\n");
    {
        Layer sIn = sumOf (clean);
        const double lIn = db (kLoud (sIn.L, sIn.R, from, to));
        for (float w : { 0.0f, 100.0f })
        {
            auto st = makeLayers (clean, [w] (int k) { return withP ({ { pRole, (float) kRoleOf[k] }, { pWeight, w } }); });
            runHost (st.xs, n, fixedBlock (512));
            Layer sOut; sOut.L.assign ((size_t) n, 0.0); sOut.R.assign ((size_t) n, 0.0);
            for (auto* x : st.xs) for (long long i = 0; i < n; ++i) { sOut.L[(size_t) i] += x->oL[(size_t) (i + 1024)]; sOut.R[(size_t) i] += x->oR[(size_t) (i + 1024)]; }
            const double d = db (kLoud (sOut.L, sOut.R, from, to)) - lIn;
            float g[kNL]; for (int k = 0; k < kNL; ++k) { st.xs[(size_t) k]->d->fillView (st.xs[(size_t) k]->view); g[k] = st.xs[(size_t) k]->view.weightDb; }
            printf ("  weight %3.0f%%: sum loudness %+.2f dB; gains impact %+.1f body %+.1f tail %+.1f sub %+.1f air %+.1f\n", w, d, g[0], g[1], g[2], g[3], g[4]);
            CHECK (std::abs (d) <= 1.0, "weight %.0f: sum loudness within 1 dB (%+.2f)", w, d);
            if (w > 50) CHECK (g[LSub] - g[LAir] >= 4.0 && g[LBody] > g[LImpact], "more weight: sub / body forward");
            else CHECK (g[LAir] - g[LSub] >= 4.0 && g[LImpact] > g[LBody], "less weight: air / impact forward");
        }
    }

    //--------------------------------------------------------------------------
    printf ("[transports]\n");
    {
        // the same stack and settings, the impact layer once by registry, once by sidechain
        StackOpts o = base; o.impactDelayMs = 4.0; o.impactInvert = true; o.tailSub = true;
        const auto s = makeStack (o);
        auto full = [] (int k) { return withP ({ { pRole, (float) kRoleOf[k] }, { pDepth, 80 }, { pLowEnd, mAuto }, { pAlign, mAuto }, { pPolarity, mAuto }, { pWeight, 70 } }); };
        for (int test : { LImpact, LTail })
        {
            Sig refL, refR; View refV;
            {
                auto st = makeLayers (s, full);
                runHost (st.xs, n, fixedBlock (512));
                refL = st.xs[(size_t) test]->oL; refR = st.xs[(size_t) test]->oR;
                st.xs[(size_t) test]->d->fillView (refV);
            }
            auto x = makeInst (&s[(size_t) test], full (test));
            x->useSc = true; x->scIn = sumOf (s, test);
            std::vector<Inst*> v { x.get() };
            runHost (v, n, fixedBlock (512));
            View sv; x->d->fillView (sv);
            double e = 0, d = 0;
            for (size_t i = 0; i < refL.size(); ++i) { e += refL[i] * refL[i]; d += (refL[i] - x->oL[i]) * (refL[i] - x->oL[i]); }
            double cd = 0; for (int b = 0; b < kBands; ++b) cd = std::max (cd, (double) std::abs (refV.carveDb[b] - sv.carveDb[b]));
            printf ("  %s: registry vs sidechain null %.1f dB, carve within %.4f dB, shift %.2f / %.2f ms, polarity %d / %d, cut %.0f / %.0f Hz (%s)\n",
                    kLName[test], db (d / e), cd, refV.shiftMs, sv.shiftMs, refV.polarity, sv.polarity, refV.lowCutHz, sv.lowCutHz, kTransportNames[sv.transport]);
            CHECK (sv.transport == tSidechain && refV.transport == tSame, "transports used");
            CHECK (db (d / e) < -60.0, "%s: same result by both transports (null %.1f dB)", kLName[test], db (d / e));
            CHECK (cd < 0.05, "carve curves agree");
            // and with All layers on the sidechain (this layer subtracted)
            auto y = makeInst (&s[(size_t) test], withP ({ { pScHolds, 1 } }, full (test)));
            y->useSc = true; y->scIn = sumOf (s);
            std::vector<Inst*> w { y.get() };
            runHost (w, n, fixedBlock (512));
            double d2 = 0; for (size_t i = 0; i < refL.size(); ++i) d2 += (refL[i] - y->oL[i]) * (refL[i] - y->oL[i]);
            CHECK (db (d2 / e) < -50.0, "%s: sidechain holding all layers gives the same (null %.1f dB)", kLName[test], db (d2 / e));
        }
    }

    //--------------------------------------------------------------------------
    printf ("[deterministic]\n");
    {
        StackOpts o = base; o.impactDelayMs = 3.0; o.tailSub = true;
        const auto s = makeStack (o);
        auto full = [] (int k) { return withP ({ { pRole, (float) kRoleOf[k] }, { pDepth, 80 }, { pLowEnd, mAuto }, { pAlign, mAuto }, { pPolarity, mAuto }, { pWeight, 60 }, { pRoleShape, 70 }, { pMakeup, 1.5f } }); };
        std::vector<Sig> ref;
        {
            auto st = makeLayers (s, full);
            runHost (st.xs, n, fixedBlock (512));
            for (auto* x : st.xs) ref.push_back (x->oL);
        }
        struct Case { const char* name; BlockFn b; OrderFn o; int split; };
        std::mt19937 r (11);
        std::vector<Case> cases =
        {
            { "reverse order, 512", fixedBlock (512), [] (std::vector<int>& v, long long) { std::reverse (v.begin(), v.end()); }, 0 },
            { "random order each block, 64", fixedBlock (64), [&r] (std::vector<int>& v, long long) { std::shuffle (v.begin(), v.end(), r); }, 0 },
            { "block 2048", fixedBlock (2048), nullptr, 0 },
            { "block 1", fixedBlock (1), nullptr, 0 },
            { "random blocks 1..2048, random order, split", [&r] (long long) { return 1 + (int) (r() % 2048); }, [&r] (std::vector<int>& v, long long) { std::shuffle (v.begin(), v.end(), r); }, 300 },
        };
        for (auto& c : cases)
        {
            auto st = makeLayers (s, full);
            runHost (st.xs, n, c.b, c.o, c.split, 5);
            bool same = true;
            for (int k = 0; k < kNL; ++k) if (st.xs[(size_t) k]->oL != ref[(size_t) k]) same = false;
            CHECK (same, "bit-identical: %s", c.name);
            printf ("  %s: %s\n", c.name, same ? "identical" : "DIFFERENT");
        }
        // created in another order (other registry slots)
        {
            Stack st;
            for (int k = kNL - 1; k >= 0; --k) { st.own.push_back (makeInst (&s[(size_t) k], full (k))); }
            std::reverse (st.own.begin(), st.own.end());
            for (auto& u : st.own) st.xs.push_back (u.get());
            runHost (st.xs, n, fixedBlock (256));
            double worst = 0;
            for (int k = 0; k < kNL; ++k) for (size_t i = 0; i < ref[(size_t) k].size(); ++i) worst = std::max (worst, std::abs (st.xs[(size_t) k]->oL[i] - ref[(size_t) k][i]));
            CHECK (worst < 1e-9, "created in reverse order: same (max diff %.2g)", worst);
            printf ("  created in reverse order: max diff %.2g\n", worst);
        }
    }
    CHECK (usedSlots() == 0, "slots released (%d used)", usedSlots());

    //--------------------------------------------------------------------------
    printf ("[registry stress]\n");
    {
        std::mt19937 r (seed * 31 + 1);
        const auto s = makeStack (base);
        std::vector<std::unique_ptr<Inst>> live;
        long long pos = 0; int joins = 0, leaves = 0, jumps = 0; bool ok = true;
        double o[8];
        const long long len = n;
        long long transport = 0;
        for (int cycle = 0; cycle < 4000; ++cycle)
        {
            if (r() % 40 == 0 && live.size() < 12)
            {
                auto x = makeInst (&s[(size_t) (r() % kNL)], withP ({ { pRole, (float) (r() % kNumRoles) }, { pGroup, (float) (1 + r() % 2) }, { pDepth, (float) (r() % 101) },
                                                                       { pLowEnd, (float) (r() % 3) }, { pAlign, (float) (r() % 3) }, { pPolarity, (float) (r() % 3) }, { pWeight, (float) (r() % 101) },
                                                                       { pRoleShape, (float) (r() % 2 ? r() % 101 : 0) }, { pMakeup, (float) ((int) (r() % 25) - 12) } }));
                x->valid = r() % 5 != 0; x->posOffset = r() % 7 == 0 ? (long long) (r() % 100000) : 0;
                live.push_back (std::move (x)); ++joins;
            }
            if (r() % 50 == 0 && ! live.empty()) { live.erase (live.begin() + (long) (r() % live.size())); ++leaves; }
            if (r() % 150 == 0) { transport = (long long) (r() % (unsigned) (len - 10000)); ++jumps; }
            const int B = 16 + (int) (r() % 2000);
            std::vector<size_t> ord (live.size()); for (size_t i = 0; i < ord.size(); ++i) ord[i] = i;
            std::shuffle (ord.begin(), ord.end(), r);
            for (size_t k : ord)
            {
                Inst& x = *live[k];
                if (r() % 60 == 0) { x.p[pRole] = (float) (r() % kNumRoles); x.p[pRoleShape] = (float) (r() % 101); }   // role and shape changes while it plays
                x.d->setParams (x.p.data());
                x.d->setPlayhead (transport + x.posOffset, x.valid);
                for (int i = 0; i < B; ++i)
                {
                    const long long t = (transport + i) % len;
                    double in[8] = { x.in->L[(size_t) t], x.in->R[(size_t) t] };
                    if (r() % 3 == 0) { const double sc[2] = { in[0] * 0.5, in[1] * 0.5 }; x.d->sidechain (sc, 2); }
                    x.d->processMulti (in, 2, o);
                    if (! std::isfinite (o[0]) || ! std::isfinite (o[1]) || std::abs (o[0]) > 50) ok = false;
                }
                if ((cycle & 7) == 0) { View v; x.d->fillView (v); for (int b = 0; b < kBands; ++b) if (! std::isfinite (v.carveDb[b]) || ! std::isfinite (v.meDb[b])) ok = false; }
            }
            pos += B; transport += B;
            if (transport >= len - 3000) transport = 0;
        }
        CHECK (ok, "stress: finite and bounded");
        live.clear();
        printf ("  %d joins, %d leaves, %d jumps, slots in use after: %d\n", joins, leaves, jumps, usedSlots());
        CHECK (usedSlots() == 0, "every slot released");
        // engine copies (the kit's pristine copy and Lock Randomness restart) keep or take no slot
        Dsp a; a.prepare (SR); auto p = defaults(); a.setParams (p.data());
        double in[8] = {}; for (int i = 0; i < 300; ++i) a.processMulti (in, 2, o);
        const int slot = a.registrySlot();
        Dsp b (a); CHECK (b.registrySlot() < 0, "a copy has no slot");
        Dsp pr; pr.prepare (SR); a = pr; CHECK (a.registrySlot() == slot && slot >= 0, "assignment keeps the slot");
    }
    CHECK (usedSlots() == 0, "slots released");

    //--------------------------------------------------------------------------
    printf ("[verdict and fixes]\n");
    {
        StackOpts o = base; o.impactDelayMs = 7.0; o.impactInvert = true; o.tailSub = true;
        const auto s = makeStack (o);
        Layer bus = sumOf (s);
        std::vector<std::vector<float>> P (kNL);
        for (int k = 0; k < kNL; ++k) P[(size_t) k] = withP ({ { pRole, (float) kRoleOf[k] } });
        int foundKinds[kNL] = {}; int stillBefore = 0, stillAfter = 0;
        for (int round = 0; round < 3; ++round)
        {
            auto st = makeLayers (s, [&] (int k) { return P[(size_t) k]; }, true, &bus);
            runHost (st.xs, n, fixedBlock (512));
            int remain = 0, nfixes = 0;
            for (int k = 0; k < kNL; ++k)
            {
                Inst& x = *st.xs[(size_t) k];
                remain += x.verdict.remaining;
                if (round == 0) for (int i = 0; i < x.verdict.n; ++i) foundKinds[k] |= 1 << x.verdict.line[i].kind;
                for (int i = 0; i < x.verdict.n; ++i)
                {
                    printf ("  round %d %-6s %-14s %s%s%s\n", round, kLName[k], x.verdict.headline, x.verdict.line[i].text, x.verdict.line[i].nFix ? "  [" : "", x.verdict.line[i].fixLabel);
                    nfixes += x.verdict.line[i].nFix;
                    applyFix (x.verdict.line[i], P[(size_t) k].data());
                }
                if (x.verdict.n == 0 && round > 0) printf ("  round %d %-6s %s\n", round, kLName[k], x.verdict.headline);
            }
            const Verdict& mv = st.master->verdict;
            printf ("  round %d master: %s (sees %d layers)\n", round, mv.headline, st.master->view.seen);
            for (int i = 0; i < mv.n; ++i) printf ("     %s\n", mv.line[i].text);
            if (round == 0)
            {
                stillBefore = remain;
                CHECK (st.master->view.seen == 5 && st.master->view.nLayers == 5, "master sees 5 layers (%d)", st.master->view.seen);
                CHECK (mv.remaining >= 3, "master lists the problems (%d)", mv.remaining);
                CHECK (nfixes > 0, "fixes offered");
            }
            if (round == 1) { stillAfter = remain; CHECK (nfixes == 0, "fixes idempotent: nothing more to change after one press (%d)", nfixes); CHECK (mv.state == vClean, "master: %s", mv.headline); }
            for (int k = 0; k < kNL; ++k) CHECK (finite (*st.xs[(size_t) k]), "finite");
        }
        CHECK (foundKinds[LImpact] & (1 << kPhase), "impact: phase found");
        CHECK (foundKinds[LImpact] & (1 << kTiming), "impact: timing found");
        CHECK (foundKinds[LTail] & (1 << kLowEnd), "tail: low end found");
        CHECK ((foundKinds[LTail] | foundKinds[LImpact]) & (1 << kMud), "mud found");
        CHECK (stillBefore >= 4 && stillAfter == 0, "problems %d -> %d", stillBefore, stillAfter);
    }

    //--------------------------------------------------------------------------
    printf ("[master capture]\n");
    {
        StackOpts o = base; o.seconds = 6; o.hitEvery = 4;
        const auto one = makeStack (o);
        Layer bus = sumOf (one);
        auto m = makeInst (&bus, withP ({ { pRole, rMaster }, { pMatch, 0 }, { pGlue, 0 } }));
        std::vector<Inst*> v { m.get() };
        m->d->command (Dsp::cmdCapture);
        runHost (v, (long long) (5.0 * SR), fixedBlock (512));
        std::vector<std::vector<float>> cap; double csr = 0;
        const bool ok = m->d->copyCapture (cap, csr);
        CHECK (ok && cap.size() == 2 && cap[0].size() > (size_t) (0.8 * SR) && cap[0].size() < (size_t) (2.0 * SR), "a hit captured (%.2f s)", ok ? cap[0].size() / SR : 0.0);
        if (ok) printf ("  captured %.2f s\n", cap[0].size() / SR);
        bool exact = true; for (long long i = 0; i < (long long) (3.0 * SR) - 2000; ++i) if (m->oL[(size_t) (i + 1024)] != bus.L[(size_t) i]) exact = false;
        CHECK (exact, "master passes the bus through bit exact");
    }

    //--------------------------------------------------------------------------
    printf ("[role shape and make-up]\n");
    {
        // a layer alone (the shape is the layer's own EQ and compressor: it works without the others)
        auto runAlone = [&] (const Layer& in, std::vector<float> p, View* vw = nullptr)
        {
            auto x = makeInst (&in, std::move (p));
            std::vector<Inst*> v { x.get() };
            runHost (v, (long long) in.L.size(), fixedBlock (512));
            if (vw != nullptr) x->d->fillView (*vw);
            Sig m (in.L.size());
            for (size_t i = 0; i < m.size(); ++i) m[i] = 0.5 * (x->oL[i + 1024] + x->oR[i + 1024]);
            return m;
        };
        auto mono = [] (const Layer& l) { Sig m (l.L.size()); for (size_t i = 0; i < m.size(); ++i) m[i] = 0.5 * (l.L[i] + l.R[i]); return m; };
        auto peak = [] (const Sig& x, long a, long b) { double p = 0; for (long i = a; i < b; ++i) p = std::max (p, std::abs (x[(size_t) i])); return p; };
        std::mt19937 rng (seed + 101); std::normal_distribution<double> g;
        // SUB: the 50 Hz bursts with broadband hiss and a 300 Hz-10 kHz layer of junk on top
        Layer sub = clean[LSub];
        {
            Bi h1 = hp (200, 0.7), h2 = hp (200, 0.7), k1 = hp (200, 0.7), k2 = hp (200, 0.7);
            for (size_t i = 0; i < sub.L.size(); ++i) { const double a = 0.06 * g (rng), b = 0.06 * g (rng); sub.L[i] += h2.run (h1.run (a)); sub.R[i] += k2.run (k1.run (b)); }
        }
        const Sig subIn = mono (sub);
        for (float amt : { 100.0f, 60.0f })
        {
            View v; const Sig o = runAlone (sub, withP ({ { pRole, rSub }, { pRoleShape, amt } }), &v);
            const double hiD = db (bandE (o, from, to, 200, 20000)) - db (bandE (subIn, from, to, 200, 20000));
            const double loD = db (bandE (o, from, to, 30, 80)) - db (bandE (subIn, from, to, 30, 80));
            printf ("  sub %.0f %%: over 200 Hz %+.1f dB, 30-80 Hz %+.2f dB; compressor %.1f dB now, lost %.1f (EQ %.1f, comp %.1f), made up %.1f dB\n", amt, hiD, loD, v.shapeGrDb, v.lostDb, v.shapeLostDb, v.shapeCompLostDb, v.madeUpDb);
            if (amt == 100.0f)
            {
                CHECK (hiD <= -20.0, "sub shape: over 200 Hz down 20 dB or more (%+.1f)", hiD);
                CHECK (std::abs (loD) <= 1.0, "sub shape: the sub band within 1 dB (%+.2f)", loD);
                CHECK (v.shapeCompLostDb > 0.5 && std::abs (v.shapeMkDb - v.shapeCompLostDb) < 0.2, "sub shape: the compressor's loss is made up (%.2f / %.2f)", v.shapeCompLostDb, v.shapeMkDb);
                CHECK (v.lostDb > v.madeUpDb && v.shapeLostDb > 1.0, "sub shape: the account shows the EQ's loss (lost %.1f, made up %.1f)", v.lostDb, v.madeUpDb);
            }
            else CHECK (hiD < -6.0 && std::abs (loD) <= 1.0, "sub shape %.0f %%: in between (%+.1f / %+.2f)", amt, hiD, loD);
        }
        {   // Keep Loudness off: nothing made up, the compressor only brings the level down
            View v; const Sig o = runAlone (sub, withP ({ { pRole, rSub }, { pRoleShape, 100 }, { pKeepLoud, 0 } }), &v);
            const double loD = db (bandE (o, from, to, 30, 80)) - db (bandE (subIn, from, to, 30, 80));
            printf ("  sub, Keep Loudness off: 30-80 Hz %+.2f dB, made up %.2f dB\n", loD, v.madeUpDb);
            CHECK (v.madeUpDb == 0.0f && loD < -1.0, "keep loudness off: not made up (%+.2f)", loD);
        }
        // AIR: the air layer with the tail's mids under it
        Layer air = clean[LAir];
        for (size_t i = 0; i < air.L.size(); ++i) { air.L[i] += clean[LTail].L[i]; air.R[i] += clean[LTail].R[i]; }
        {
            const Sig in = mono (air);
            View v; const Sig o = runAlone (air, withP ({ { pRole, rAir }, { pRoleShape, 100 } }), &v);
            const double loD = db (bandE (o, from, to, 0, 2000)) - db (bandE (in, from, to, 0, 2000));
            const double hiD = db (bandE (o, from, to, 7000, 20000)) - db (bandE (in, from, to, 7000, 20000));
            printf ("  air: under 2 kHz %+.1f dB, 7-20 kHz %+.2f dB; lost %.1f, made up %.1f dB\n", loD, hiD, v.lostDb, v.madeUpDb);
            CHECK (loD <= -20.0, "air shape: under 2 kHz down 20 dB or more (%+.1f)", loD);
            CHECK (std::abs (hiD) <= 1.5, "air shape: the air kept within 1.5 dB (%+.2f)", hiD);
        }
        // IMPACT: its transient peak stays, the body after the hit comes down
        {
            const Sig in = mono (clean[LImpact]);
            for (float amt : { 100.0f, 70.0f })
            {
                View v; const Sig o = runAlone (clean[LImpact], withP ({ { pRole, rImpact }, { pRoleShape, amt } }), &v);
                double worst = 0, body = 0, bodyIn = 0; int nh = 0;
                for (double t0 = 0.5 + 2 * 1.5; t0 < 12.0 - 1.2; t0 += 1.5)
                {
                    const long a = (long) (t0 * SR), b = a + (long) (0.010 * SR);
                    worst = std::max (worst, std::abs (20.0 * std::log10 (peak (o, a, b) / peak (in, a, b))));
                    for (long i = a + (long) (0.06 * SR); i < a + (long) (0.25 * SR); ++i) { body += o[(size_t) i] * o[(size_t) i]; bodyIn += in[(size_t) i] * in[(size_t) i]; }
                    ++nh;
                }
                const double sb = db (bandE (o, from, to, 0, 40)) - db (bandE (in, from, to, 0, 40));
                printf ("  impact %.0f %%: transient peak within %.2f dB over %d hits, body after the hit %+.1f dB, under 40 Hz %+.1f dB\n", amt, worst, nh, db (body) - db (bodyIn), sb);
                CHECK (worst <= 1.5, "impact shape %.0f %%: transient peak within 1.5 dB (%.2f)", amt, worst);
                if (amt == 100.0f) CHECK (db (body) - db (bodyIn) < -1.0, "impact shape: the body after the hit comes down (%+.1f)", db (body) - db (bodyIn));
            }
        }
        // the other roles: finite, bounded; Custom and Master have no shape (bit exact)
        for (int role : { rBody, rTail, rTexture, rCustom, rMaster })
        {
            auto x = makeInst (&clean[LTail], withP ({ { pRole, (float) role }, { pRoleShape, 100 }, { pMatch, 0 }, { pGlue, 0 } }));
            std::vector<Inst*> v { x.get() };
            runHost (v, n, fixedBlock (512));
            const double d = db (bandE (mono (clean[LTail]), from, to, 0, 120)) - db (bandE (Sig ([&] { Sig m ((size_t) n); for (long long i = 0; i < n; ++i) m[(size_t) i] = 0.5 * (x->oL[(size_t) (i + 1024)] + x->oR[(size_t) (i + 1024)]); return m; }()), from, to, 0, 120));
            bool exact = true; for (long long i = 0; i < n; ++i) if (x->oL[(size_t) (i + 1024)] != clean[LTail].L[(size_t) i]) { exact = false; break; }
            printf ("  %s shape 100 %% on the tail layer: under 120 Hz %+.1f dB%s\n", kRoles[role].name, -d, exact ? " (bit exact)" : "");
            CHECK (finite (*x), "%s shape finite", kRoles[role].name);
            if (role == rCustom || role == rMaster) CHECK (exact, "%s: no shape, bit exact", kRoles[role].name);
            if (role == rTail) CHECK (-d < -5.0, "tail shape: the lows go (%+.1f)", -d);
        }
        // MAKE-UP adds exactly its dB (alone, everything else off)
        for (float mk : { 6.0f, -3.5f, 12.0f })
        {
            auto x = makeInst (&clean[LTail], withP ({ { pMakeup, mk } }));
            std::vector<Inst*> v { x.get() };
            runHost (v, n, fixedBlock (512));
            const double k = std::pow (10.0, mk / 20.0); double err = 0;
            for (long long i = (long long) (0.5 * SR); i < n; ++i) err = std::max (err, std::abs (x->oL[(size_t) (i + 1024)] - k * clean[LTail].L[(size_t) i]));
            x->d->fillView (x->view);
            printf ("  make-up %+.1f dB: max error %.2g, made up %.1f dB\n", mk, err, x->view.madeUpDb);
            CHECK (err < 1e-9 && std::abs (x->view.madeUpDb - mk) < 1e-4, "make-up %+.1f dB exact (%.2g)", mk, err);
        }
        // Role Shape and Make-up back to 0 while it plays: bit exact again
        {
            auto x = makeInst (&clean[LTail], withP ({ { pRole, rTail }, { pRoleShape, 80 }, { pMakeup, 4 } }));
            std::vector<Inst*> v { x.get() };
            const long long half = n / 2;
            x->oL.assign ((size_t) (n + 1024), 0.0); x->oR.assign ((size_t) (n + 1024), 0.0);
            double o[8]; bool exact = true;
            for (long long t = 0; t < n + 1024; ++t)
            {
                if (t % 512 == 0) { if (t >= half) { x->p[pRoleShape] = 0; x->p[pMakeup] = 0; } x->d->setParams (x->p.data()); x->d->setPlayhead (t, true); }
                double in[8] = {}; if (t < n) { in[0] = clean[LTail].L[(size_t) t]; in[1] = clean[LTail].R[(size_t) t]; }
                x->d->processMulti (in, 2, o);
                if (t >= half + (long long) (0.5 * SR) + 1024 && o[0] != clean[LTail].L[(size_t) (t - 1024)]) exact = false;
            }
            CHECK (exact, "shape and make-up back to 0: bit exact again");
        }
        // the role presets set a Role Shape
        int withShape = 0; for (const auto& pr : presets()) withShape += sk::presetValues (pr, kParams, kNumParams)[pRoleShape] >= 60.0f;
        printf ("  %d presets set a Role Shape of 60 %% or more\n", withShape);
        CHECK (withShape >= 16, "presets with a Role Shape (%d)", withShape);
    }

    //--------------------------------------------------------------------------
    printf ("[presets, rates, layouts]\n");
    {
        for (double sr : { 44100.0, 96000.0 })
        {
            StackOpts o = base; o.seconds = 6; o.impactDelayMs = 5; o.impactInvert = true;
            const auto s = makeStack (o, sr);
            const long long ns = (long long) s[0].L.size();
            Stack st;
            for (int k = 0; k < kNL; ++k) { st.own.push_back (makeInst (&s[(size_t) k], withP ({ { pRole, (float) kRoleOf[k] }, { pDepth, 80 }, { pLowEnd, mAuto }, { pAlign, mAuto }, { pPolarity, mAuto } }), sr)); st.xs.push_back (st.own.back().get()); }
            runHost (st.xs, ns, fixedBlock (512), nullptr, 0, 1, sr);
            bool ok = true; for (auto* x : st.xs) ok = ok && finite (*x);
            st.xs[0]->d->fillView (st.xs[0]->view);
            printf ("  %.1f kHz: impact late %.2f ms, flip %d\n", sr / 1000, st.xs[0]->view.lateMs, st.xs[0]->view.polarity);
            CHECK (ok && std::abs (st.xs[0]->view.lateMs - 5.0) < 0.6 && st.xs[0]->view.polarity == -1, "%.0f Hz works", sr);
        }
        bool ok = true;
        for (const auto& pr : presets())
        {
            auto st = makeLayers (clean, [&] (int k) { auto p = sk::presetValues (pr, kParams, kNumParams); if (pr.values.empty() || p[pRole] == rMaster) p[pRole] = (float) kRoleOf[k]; return p; });
            runHost (st.xs, (long long) (4 * SR), fixedBlock (480));
            for (auto* x : st.xs) ok = ok && finite (*x);
        }
        CHECK (ok, "every preset on the stack: finite");
        CHECK (presets().size() >= 16, "%zu presets", presets().size());
        // 7.1 layers with everything on
        {
            Dsp d[3]; double o[8];
            std::mt19937 r (5); std::normal_distribution<double> g;
            for (auto& x : d) { x.prepare (SR); x.setOutput (sk::OutMode::surround71, 0); }
            auto p = withP ({ { pDepth, 100 }, { pLowEnd, mAuto }, { pAlign, mAuto }, { pPolarity, mAuto }, { pWeight, 80 } });
            bool fin = true;
            for (int blk = 0; blk < 400; ++blk)
                for (int k = 0; k < 3; ++k)
                {
                    p[pRole] = (float) (k == 0 ? rBody : (k == 1 ? rTail : rImpact)); d[k].setParams (p.data()); d[k].setPlayhead (blk * 256LL, true);
                    for (int i = 0; i < 256; ++i) { double x[8]; for (auto& c : x) c = 0.1 * g (r); d[k].processMulti (x, 8, o); for (int c = 0; c < 8; ++c) fin = fin && std::isfinite (o[c]); }
                }
            CHECK (fin, "7.1 finite");
        }
    }

    //--------------------------------------------------------------------------
    printf ("[cpu]\n");
    {
        auto full = [] (int k) { return withP ({ { pRole, (float) kRoleOf[k] }, { pDepth, 100 }, { pLowEnd, mAuto }, { pAlign, mAuto }, { pPolarity, mAuto }, { pWeight, 70 }, { pRoleShape, 100 }, { pMakeup, 2 } }); };
        auto st = makeLayers (clean, full);
        const auto t0 = std::chrono::steady_clock::now();
        runHost (st.xs, n, fixedBlock (512));
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        const double pct = 100.0 * sec / (n / SR) / kNL;
        printf ("  %.2f %% of one core per instance (stereo 48 kHz, 5 layers, every module on)\n", pct);
        CHECK (pct < 4.0, "CPU under 4 %% (%.2f)", pct);
    }

    printf ("%d checks, %d failed\n", checks, fails);
    return fails == 0 ? 0 : 1;
}
#endif
