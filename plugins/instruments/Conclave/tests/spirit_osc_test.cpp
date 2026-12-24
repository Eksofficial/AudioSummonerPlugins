// Conclave: Codex, Flame, Idol, Witness, offline. Run without arguments for everything, or with parts: sweep fuzz reuse effect robin level pitch alias clicks tables cpu clips=<folder>.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Conclave/Source plugins/instruments/Conclave/tests/spirit_osc_test.cpp -o spirit_osc_test
#include "ConclaveParams.h"
#include "SpiritCodex.h"
#include "SpiritFlame.h"
#include "SpiritIdol.h"
#include "SpiritWitness.h"
#include <chrono>
#include <complex>
#include <cstdlib>
#include <functional>
#include <new>
using namespace cnc;

#if defined (__GNUC__)
 #pragma GCC diagnostic ignored "-Wmismatched-new-delete"
#endif
static bool gCount = false; static long gAllocs = 0;
void* operator new (std::size_t n) { if (gCount) ++gAllocs; if (void* p = std::malloc (n ? n : 1)) return p; throw std::bad_alloc(); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }

static int fails = 0; static void check (bool ok, const char* what, double v = 0) { if (! ok) { ++fails; std::printf ("  FAIL %s (%g)\n", what, v); } }
static const int kEng[4] = { eCodex, eFlame, eIdol, eWitness };
static std::unique_ptr<Spirit> make (int e) { if (e == eCodex) return std::make_unique<SpiritCodex>(); if (e == eFlame) return std::make_unique<SpiritFlame>(); if (e == eIdol) return std::make_unique<SpiritIdol>(); return std::make_unique<SpiritWitness>(); }
static float gRandom = 0; static int gTurn = 0;     // NoteInfo::random and turn for the next notes
static double hzOf (double note) { return 440 * std::pow (2.0, (note - 69) / 12); }
static double dB (double v) { return 20 * std::log10 (std::max (v, 1e-12)); }

struct Rig      // one engine, one note, fixed or moving dials
{
    int e; Spirit& s; double sr, hz; SpiritBlock b; float ph[kBlock], l[kBlock], r[kBlock], fm[kBlock]; int n = 0; double hzNow;
    Rig (int engine, Spirit& sp, double rate, double note, std::uint32_t seed = 5, const LayerData* ld = nullptr, float vel = 100 / 127.0f, int uni = 0, int uniCount = 1) : e (engine), s (sp), sr (rate), hz (hzOf (note)), hzNow (hz)
    {
        for (int d = 0; d < kDials; ++d) b.dial[d] = kDial[e][d].def;
        b.pitchHz = ph; b.outL = l; b.outR = r; NoteInfo ni; ni.note = (int) std::lround (note); ni.velocity = vel; ni.hz = (float) hz; ni.unison = uni; ni.unisonCount = uniCount; ni.random = gRandom; ni.turn = gTurn; gCount = true; s.start (ni, ld, seed); gCount = false;
    }
    void step() { for (float& p : ph) p = (float) hzNow; gCount = true; s.render (b); gCount = false; n += kBlock; }
    float peak() const { float p = 0; for (int i = 0; i < kBlock; ++i) { if (! std::isfinite (l[i]) || ! std::isfinite (r[i])) return 1e9f; p = std::max (p, std::max (std::fabs (l[i]), std::fabs (r[i]))); } return p; }
    std::vector<float> run (int samples, float* pk = nullptr) { std::vector<float> x; x.reserve ((size_t) samples + kBlock); for (int i = 0; i < samples; i += kBlock) { step(); x.insert (x.end(), l, l + kBlock); if (pk) *pk = std::max (*pk, peak()); } return x; }
};

typedef std::complex<double> C;
static void fftD (std::vector<C>& a)
{
    const size_t n = a.size(); for (size_t i = 1, j = 0; i < n; ++i) { size_t b = n >> 1; for (; j & b; b >>= 1) j ^= b; j ^= b; if (i < j) std::swap (a[i], a[j]); }
    for (size_t len = 2; len <= n; len <<= 1) { std::vector<C> w (len / 2); for (size_t k = 0; k < len / 2; ++k) w[k] = std::polar (1.0, -2 * osc::kPi * (double) k / (double) len); for (size_t i = 0; i < n; i += len) for (size_t k = 0; k < len / 2; ++k) { const C u = a[i + k], v = a[i + k + len / 2] * w[k]; a[i + k] = u + v; a[i + k + len / 2] = u - v; } }
}
// 65536 samples under a 7-term Blackman-Harris window (side lobes under -180 dB): the loudest line below 20 kHz that is not on a multiple of f, against the loudest that is.
static double aliasDb (const std::vector<float>& x, double sr, double f)
{
    const size_t N = 65536; std::vector<C> a (N); static const double c[7] = { 0.27105140069342, 0.43329793923448, 0.21812299954311, 0.06592544638803, 0.01081174209837, 0.00077658482522, 0.00001388721735 }; const size_t off = x.size() - N;
    for (size_t i = 0; i < N; ++i) { double w = 0; for (int k = 0; k < 7; ++k) w += (k & 1 ? -1 : 1) * c[k] * std::cos (2 * osc::kPi * k * (double) i / (double) N); a[i] = x[off + i] * w; }
    fftD (a); double top = 1e-12, al = 0; const double bin = sr / (double) N;
    for (size_t i = 8; (double) i * bin < 20000; ++i) { const double hz = (double) i * bin, h = std::round (hz / f), m = std::abs (a[i]); if (h >= 1 && std::fabs (hz - h * f) < 9 * bin) top = std::max (top, m); else al = std::max (al, m); }
    return dB (al / top);
}
// pitch error in cents: the turn of the phase of the strongest of the first partials between two windows
static double cents (const std::vector<float>& x, double sr, double f)
{
    const int N = (int) std::min<double> ((double) x.size() * 0.45, sr * 0.8), off = (int) x.size() - 2 * N; double best = 0, err = 0;
    for (int h = 1; h <= 6 && h * f < 0.4 * sr; ++h)
    {
        C a[2] {}; for (int q = 0; q < 2; ++q) for (int i = 0; i < N; ++i) { const double t = off + q * N + i, w = 0.5 - 0.5 * std::cos (2 * osc::kPi * i / N); a[q] += w * x[(size_t) t] * std::polar (1.0, -2 * osc::kPi * std::fmod (h * f * t / sr, 1.0)); }
        const double m = std::abs (a[0]); if (m <= best * 1.5) continue;
        best = m; const double df = std::arg (a[1] * std::conj (a[0])) / (2 * osc::kPi * N / sr); err = 1200 * std::log2 (1 + df / (h * f));
    }
    return err;
}
static float highPeak (const std::vector<float>& x, size_t a, size_t b)     // 5th difference: a click stands far above a smooth wave
{
    float p = 0; for (size_t i = std::max<size_t> (a, 5); i < std::min (b, x.size()); ++i) p = std::max (p, std::fabs (x[i] - 5 * x[i - 1] + 10 * x[i - 2] - 10 * x[i - 3] + 5 * x[i - 4] - x[i - 5]));
    return p / 32;
}
static std::shared_ptr<Recording> voice (double f0, double seconds, double sr = 44100)     // a sung-like test sound: vibrato, moving formant, stereo
{
    auto r = std::make_shared<Recording>(); r->name = "test voice"; r->sr = sr; r->rootHz = f0; const int n = (int) (seconds * sr); r->L.resize ((size_t) n); r->R.resize ((size_t) n); double ph = 0; osc::Rng g; g.seed (3);
    for (int i = 0; i < n; ++i) { const double t = i / sr, f = f0 * std::pow (2, 0.2 * std::sin (2 * osc::kPi * 5 * t) / 12); ph += f / sr; double y = 0; for (int h = 1; h * f0 < 8000; ++h) { const double q = h * f0, c = 500 + 900 * t / seconds, d = (q - c) / 250; y += (1 / (1 + d * d) + 0.05) / std::sqrt (h) * std::sin (2 * osc::kPi * std::fmod (h * ph, 1.0)); } y = 0.35 * y + 0.01 * g.bi(); r->L[(size_t) i] = (float) y; r->R[(size_t) i] = (float) (0.8 * y); }
    return r;
}
struct Bench                // everything a layer can carry, for the tests that use it all
{
    LayerData ld;
    Bench()
    {
        auto rec = voice (220, 1.5); rec->codexTable = analyseCodex (*rec); auto drum = voice (90, 0.4, 48000); drum->rootHz = 0; ld.sound = rec; ld.slices = { 0, 0.13f, 0.4f, 0.77f };
        for (int k = 0; k < 8; ++k) for (int i = 0; i < 64; ++i) ld.drawn[(size_t) k][(size_t) i] = (float) std::sin (0.1 * i * (k + 1)) * (i < 8 * k ? 1.0f : 0.4f);
        for (int o = 0; o < 4; ++o) { auto& c = ld.opEnv[(size_t) o]; c.n = 4; c.p[0] = { 0, 0, 0.3f }; c.p[1] = { 0.1f + 0.05f * (float) o, 1, -0.5f }; c.p[2] = { 0.3f, 0.4f, 0 }; c.p[3] = { 0.5f, 0, 0 }; }
        ld.zones.push_back ({ rec, 0, 80, 1, 90, 57, 0 }); ld.zones.push_back ({ rec, 0, 80, 1, 127, 50, 1 }); ld.zones.push_back ({ drum, 60, 127, 1, 127, 72, 2 });
        for (int i = 0; i < SpiritCodex::kTables; i += 7) SpiritCodex::buildTable (i);
    }
};

static void sweep()     // every dial at both ends and the middle, notes 12 to 120, four rates
{
    std::puts ("sweep: every dial at min, middle, max; notes 12..120; 44.1, 48, 88.2, 96 kHz; 0.17 s each");
    for (int e : kEng)
    {
        auto s = make (e); float worst = 0; int runs = 0, bad = 0; const char* where = ""; gAllocs = 0;
        for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0 })
        {
            s->prepare (sr, 2);
            for (int note = 12; note <= 120; note += 12) for (int d = 0; d < kDials; ++d) for (int p = 0; p < 3; ++p)
            {
                Rig g (e, *s, sr, note); const auto& di = kDial[e][d]; g.b.dial[d] = warp (0.5f * (float) p, di.lo, di.hi, di.centre); float pk = 0; for (int i = 0; i < (int) (0.17 * sr); i += kBlock) { g.step(); pk = std::max (pk, g.peak()); }
                ++runs; if (pk > 2) ++bad;
                if (pk > worst) { worst = pk; where = di.name; }
            }
        }
        std::printf ("  %-8s %d runs, loudest %.1f dBFS (%s), over +6 dBFS or not finite: %d, allocations in start and render: %ld\n", kEngineName[e], runs, dB (worst), where, bad, gAllocs); check (bad == 0, "sweep"); check (gAllocs == 0, "allocations", (double) gAllocs);
    }
    std::puts ("silence: after the key comes up the oscillators play on for the layer's own envelope; the safety fade ends them");
    for (int e : kEng) for (double sr : { 48000.0, 96000.0 })
    {
        auto s = make (e); s->prepare (sr, 2); Rig g (e, *s, sr, 96); for (int i = 0; i < 100; ++i) g.step();
        s->release(); check (! s->silent(), "silent while it sounds"); int n = 0; while (! s->silent() && n < 80 * sr) { g.step(); n += kBlock; }
        std::printf ("  %-8s %.0f kHz: silent %.2f s after release\n", kEngineName[e], sr / 1000, n / sr); check (s->silent(), "silent");
        Rig q (e, *s, sr, 60); for (int i = 0; i < 200; ++i) q.step();
        s->choke(); for (int i = 0; i < (int) (0.012 * sr / kBlock); ++i) q.step();
        check (q.peak() < 0.001f, "choke shuts", q.peak());
    }
}

static void fuzz (const Bench& bench)      // random dials, options, moving pitch, ties with noise, pulses and rough sine, strikes, chokes, unison; then the same again
{
    std::puts ("fuzz: random dials and options, new ones every 20 ms, ties from noise, pulses and sines, strikes and chokes; each run twice, compared bit for bit");
    for (int e : kEng)
    {
        auto s = make (e); float worst = 0; int differ = 0, bad = 0; const int runs = 260; gAllocs = 0;
        for (int run = 0; run < runs; ++run)
        {
            const double sr = run & 1 ? 48000 : run & 2 ? 96000 : 44100; s->prepare (sr, run % 5 == 0 ? 4 : run % 7 == 0 ? 1 : 2); std::uint64_t h[2] {};
            for (int twice = 0; twice < 2; ++twice)
            {
                osc::Rng r; r.seed ((std::uint32_t) (run * 977 + e)); Rig g (e, *s, sr, 12 + r.uni() * 108, (std::uint32_t) run, run % 3 ? &bench.ld : nullptr, r.uni(), run % 4, 4); const int kind = run % 5; double ph = 0; const double f = 30 + 6000 * r.uni() * r.uni(); std::uint64_t q = 1469598103934665603ull;
                for (int k = 0; k < (int) (0.35 * sr / kBlock); ++k)
                {
                    if (k % (int) (0.02 * sr / kBlock) == 0)
                    {
                        for (int d = 0; d < kDials; ++d) if (r.uni() < 0.5f) { const auto& di = kDial[e][d]; g.b.dial[d] = warp (r.uni(), di.lo, di.hi, di.centre); }
                        if (k == 0 || r.uni() < 0.1f) for (float& o : g.b.opt) { o = std::floor (r.uni() * 9); if (r.uni() < 0.1f) o = std::floor (r.uni() * 101); }
                        g.hzNow = g.hz * std::pow (2, r.bi());
                    }
                    for (int i = 0; i < kBlock; ++i) { ph += f / sr; g.fm[i] = kind == 1 ? r.bi() * 2 : kind == 2 ? (r.uni() < 0.01f ? 4.0f : 0.0f) : kind == 3 ? (std::fmod (ph, 1.0) < 0.5 ? 1.0f : -1.0f) : (float) std::sin (2 * osc::kPi * std::fmod (ph, 1.0)); }
                    g.b.fm = kind == 0 || k < 20 ? nullptr : g.fm; g.b.strikeAt = r.uni() < 0.05f ? (int) (r.next() & 31) : -1; g.b.strikeVel = r.uni(); if (r.uni() < 0.004f) s->choke();
                    if (k == (int) (0.25 * sr / kBlock)) s->release();
                    g.step(); worst = std::max (worst, g.peak()); if (g.peak() > 1e8f) ++bad;
                    for (int i = 0; i < kBlock; ++i) { std::uint32_t a, b; std::memcpy (&a, g.l + i, 4); std::memcpy (&b, g.r + i, 4); q = (q ^ a) * 1099511628211ull; q = (q ^ b) * 1099511628211ull; }
                    if (k % 40 == 0) { SpiritView v; s->view (v); float bd[kBands]; s->bands (bd); bool ok = std::isfinite (v.pos) && std::isfinite (v.level); for (float a : v.a) ok = ok && std::isfinite (a); for (float a : v.b) ok = ok && std::isfinite (a); for (float a : bd) ok = ok && std::isfinite (a); if (! ok) ++bad; }
                }
                h[twice] = q;
            }
            if (h[0] != h[1]) ++differ;
        }
        std::printf ("  %-8s %d runs, loudest %.1f dBFS, not finite: %d, second run different: %d, allocations: %ld\n", kEngineName[e], runs, dB (worst), bad, differ, gAllocs); check (bad == 0, "finite"); check (differ == 0, "repeats", differ); check (worst <= 4.001f, "bounded", worst); check (gAllocs == 0, "allocations", (double) gAllocs);
    }
}

// An object that has played something quite different must give the same note as one that has never played: output, view and bands, bit for bit.
static void reuse (const Bench& bench)
{
    std::puts ("reuse: a used object against a fresh one, with fm, excite and strike running in both notes, and with each left out");
    for (int e : kEng)
    {
        double worst = 0; int shown = 0, runs = 0;
        for (int note : { 24, 60, 96, 119 }) for (int before = 0; before < 6; ++before) for (int ties = 0; ties < 8; ++ties)
        {
            auto used = make (e), fresh = make (e); const double sr = ties & 1 ? 48000 : 96000; used->prepare (sr, 2); fresh->prepare (sr, 2); float ex[kBlock]; osc::Rng r; r.seed ((std::uint32_t) (note * 100 + before * 10 + ties));
            auto feed = [&] (Rig& g, int k, int t, float fast) { for (int i = 0; i < kBlock; ++i) { g.fm[i] = (float) std::sin ((k * kBlock + i) * 0.05 * fast); ex[i] = (float) std::sin ((k * kBlock + i) * 0.031); } g.b.fm = t & 1 ? g.fm : nullptr; g.b.excite = t & 2 ? ex : nullptr; g.b.strikeAt = (t & 4) && k % 23 == 11 ? k % 32 : -1; g.b.strikeVel = 0.7f; };
            {   // the note before: other pitch, dials, options and ties, left in the middle of whatever it was doing
                Rig g (e, *used, sr, 130 - note, 99, before & 1 ? &bench.ld : nullptr, 0.3f, before % 3, 3); for (int d = 0; d < kDials; ++d) { const auto& di = kDial[e][d]; g.b.dial[d] = warp (r.uni(), di.lo, di.hi, di.centre); } for (float& o : g.b.opt) o = std::floor (r.uni() * 6);
                for (int k = 0; k < 150 + before; ++k) { feed (g, k, before < 3 ? 7 : before, 3); g.step(); }
                if (before == 2) used->release();
                if (before == 4) used->choke();
                g.step(); SpiritView v; used->view (v); float q[kBands]; used->bands (q);
            }
            Rig a (e, *used, sr, note, 7, ties & 2 ? &bench.ld : nullptr), b (e, *fresh, sr, note, 7, ties & 2 ? &bench.ld : nullptr); ++runs;
            for (int k = 0; k < 120; ++k)
            {
                if (k % 40 == 0) { SpiritView va, vb; used->view (va); fresh->view (vb); bool same = va.na == vb.na && va.np == vb.np && va.pos == vb.pos && va.level == vb.level && va.a == vb.a && va.b == vb.b; for (int i = 0; i < 64; ++i) same = same && va.pt[(size_t) i].x == vb.pt[(size_t) i].x && va.pt[(size_t) i].y == vb.pt[(size_t) i].y; float qa[kBands], qb[kBands]; used->bands (qa); fresh->bands (qb); if (! same || std::memcmp (qa, qb, sizeof qa) != 0) ++shown; }
                feed (a, k, ties, 1); a.step(); feed (b, k, ties, 1); b.step(); for (int i = 0; i < kBlock; ++i) worst = std::max (worst, (double) std::max (std::fabs (a.l[i] - b.l[i]), std::fabs (a.r[i] - b.r[i])));
            }
            if (used->silent() != fresh->silent()) ++shown;
        }
        std::printf ("  %-8s %d pairs, largest difference %g, view, bands or silent different: %d\n", kEngineName[e], runs, worst, shown); check (worst == 0, "reuse", worst); check (shown == 0, "reuse, shown", shown);
    }
}

// Every dial and option, moved away from its start in a setting where it has a job: how far the sound moves, as the difference of third-octave levels and as a plain difference.
static void effect (const Bench& bench)
{
    for (int i : { 1, 2, 3, 8, 9 }) SpiritCodex::buildTable (i);
    std::puts ("effect: change each dial (low, high) and option makes; D = level of the difference against the sound, dB; S = mean change of third-octave levels, dB");
    for (int e : kEng)
    {
        auto s = make (e); s->prepare (48000, 2);
        // the setting: what a control needs before it can do anything (noise for Colour, a second warp for its amount, a high note for Key damp, a loop that is reached ...)
        auto play = [&] (int dial, float v, int opt, float o, int forDial, int forOpt)
        {
            const double note = e == eFlame && forDial == 11 ? 84 : 48; gRandom = 0.7f; gTurn = 1; Rig g (e, *s, 48000, note, 5, e == eWitness ? &bench.ld : nullptr, 0.4f, 0, e == eCodex && forDial == 2 ? 3 : 1); gRandom = 0; gTurn = 0;
            if (e == eFlame) { g.b.dial[2] = g.b.dial[3] = 40; g.b.dial[4] = 50; }
            if (e == eIdol) { g.b.dial[0] = 2.6f; g.b.dial[3] = 60; g.b.dial[4] = 20; if (forDial == 10) g.b.dial[5] = 50; }
            if (e == eCodex) { g.b.dial[6] = 20; g.b.dial[0] = 40; if (forOpt == 1) { g.b.dial[1] = kDial[e][1].hi * 0.5f; g.b.opt[0] = 8; } if (forOpt == 3) g.b.opt[2] = 4; if (forOpt == 6) g.b.opt[2] = 2; }
            if (e == eWitness) { if (forDial >= 3 && forDial <= 5) g.b.opt[2] = 1; if (forDial >= 3 || forOpt == 2) { g.b.dial[3] = 5; g.b.dial[4] = 10; } }
            if (dial >= 0) g.b.dial[dial] = v;
            if (opt >= 0) g.b.opt[opt] = o;
            std::vector<float> x; for (int i = 0; i < 32768; i += kBlock) { if (i == 24000) s->release(); g.step(); x.insert (x.end(), g.l, g.l + kBlock); }
            return x;
        };
        auto bands = [] (const std::vector<float>& x) { std::vector<C> a (32768); for (size_t i = 0; i < a.size(); ++i) a[i] = x[i] * (0.5 - 0.5 * std::cos (2 * osc::kPi * (double) i / 32768)); fftD (a); std::vector<double> q (28, 1e-9); for (size_t i = 20; i < 14000; ++i) { const int b = (int) (3 * std::log2 ((double) i / 20)); if (b < 28) q[(size_t) b] += std::norm (a[i]); } return q; };
        std::vector<float> base; std::vector<double> bb; double eb = 0; auto setBase = [&] (int d, int o) { base = play (-1, 0, -1, 0, d, o); bb = bands (base); eb = 0; for (float v : base) eb += (double) v * v; };
        auto far = [&] (const std::vector<float>& x, double& d, double& sp) { const auto q = bands (x); d = 0; for (size_t i = 0; i < x.size(); ++i) d += ((double) x[i] - base[i]) * ((double) x[i] - base[i]); d = 10 * std::log10 (d / eb + 1e-15); sp = 0; double top = 0; for (double v : bb) top = std::max (top, v); for (size_t i = 0; i < q.size(); ++i) sp += std::fabs (10 * std::log10 ((q[i] + top * 1e-6) / (bb[i] + top * 1e-6))) / (double) q.size(); };
        std::printf ("  %s\n", kEngineName[e]);
        for (int d = 0; d < kDials; ++d) { const auto& di = kDial[e][d]; if (! di.name || ! *di.name) continue; const float hi = di.hi == 360 ? 180 : di.hi; double D[2], S[2]; setBase (d, -1); far (play (d, di.lo, -1, 0, d, -1), D[0], S[0]); far (play (d, hi, -1, 0, d, -1), D[1], S[1]); std::printf ("    %-12s D %6.1f %6.1f   S %5.2f %5.2f\n", di.name, D[0], D[1], S[0], S[1]); check (std::max (D[0], D[1]) > -40, di.name, std::max (D[0], D[1])); }
        const int kinds = e == eCodex ? 7 : e == eFlame ? 10 : 4; for (int o = 0; o < kinds; ++o) { if (e == eFlame && o == 5) continue; double best = -200, sp = 0; setBase (-1, o); for (float v : { 0.0f, 1.0f, 2.0f, 3.0f, o >= 6 || (e == eCodex && o == 4) ? 100.0f : 9.0f }) { double D, S; far (play (-1, 0, o, v, -1, o), D, S); best = std::max (best, D); sp = std::max (sp, S); } std::printf ("    option %d     D %6.1f          S %5.2f\n", o, best, sp); check (best > -40, "option", o); }
    }
}

// Three zones a third apart, told apart by their pitch. Over many notes: off keeps to the first, turn goes round in order, random uses all of them unevenly and never depends on anything but the seed.
static void robin()
{
    std::puts ("robin: three zones in three groups, 300 notes per setting; which zone each note took"); LayerData ld; auto s = make (eWitness); s->prepare (48000, 2); const double hz[3] = { 300, 1200, 4800 };
    for (int z = 0; z < 3; ++z) { auto r = std::make_shared<Recording>(); r->sr = 48000; r->rootHz = hzOf (60); r->L.resize (9600); for (size_t i = 0; i < r->L.size(); ++i) r->L[i] = (float) (0.5 * std::sin (2 * osc::kPi * hz[z] * (double) i / 48000)); ld.zones.push_back ({ r, 0, 127, 1, 127, 60, z }); }
    for (int mode = 0; mode < 3; ++mode)
    {
        int count[3] {}, same = 0, order = 0, last = -1, unsure = 0;
        for (int n = 0; n < 300; ++n)
        {
            gTurn = n; Rig g (eWitness, *s, 48000, 60, (std::uint32_t) (n * 7919 + 11), &ld); gTurn = 0; g.b.opt[3] = (float) mode; const auto x = g.run (1920); int cross = 0; for (size_t i = 481; i < x.size(); ++i) cross += x[i - 1] < 0 && x[i] >= 0;
            const double f = cross * 48000.0 / (double) (x.size() - 480); int z = 0; for (int k = 1; k < 3; ++k) if (std::fabs (std::log (f / hz[k])) < std::fabs (std::log (f / hz[z]))) z = k;
            if (std::fabs (std::log2 (f / hz[z])) > 0.3) ++unsure;
            ++count[z]; same += z == last; order += z == n % 3; last = z;
        }
        std::printf ("  %-7s %3d %3d %3d   same as the one before: %d\n", mode == 0 ? "off" : mode == 1 ? "turn" : "random", count[0], count[1], count[2], same); check (unsure == 0, "robin unsure", unsure);
        if (mode == 0) check (count[0] == 300, "robin off");
        if (mode == 1) check (order == 300, "robin turn", order);
        if (mode == 2) check (count[0] > 70 && count[1] > 70 && count[2] > 70 && same > 60 && same < 140, "robin random", same);
    }
}

static void level()
{
    std::puts ("level: default dials, velocity 100, first second, dBFS (goal -15 to -9)");
    for (int e : kEng) { auto s = make (e); s->prepare (48000, 2); std::printf ("  %-8s", kEngineName[e]); double lo = 99, hi = -99; for (int note = 24; note <= 96; note += 12) { Rig g (e, *s, 48000, note); float pk = 0; g.run (48000, &pk); std::printf (" %3d:%6.1f", note, dB (pk)); lo = std::min (lo, dB (pk)); hi = std::max (hi, dB (pk)); } std::puts (""); check (lo > -15 && hi < -9, "level", lo < -15 ? lo : hi); }
}

static void pitch()
{
    std::puts ("pitch: worst error in cents, C1 to C7 every 3 semitones, three rates");
    for (int e : kEng) for (double sr : { 44100.0, 48000.0, 96000.0 }) { auto s = make (e); s->prepare (sr, 2); double w = 0; for (int note = 24; note <= 96; note += 3) { Rig g (e, *s, sr, note); const auto x = g.run ((int) ((e == eWitness ? (note > 84 ? 0.4 : 1.0) : 2.2) * sr)); const double c = cents (x, sr, g.hz); if (std::fabs (c) > std::fabs (w)) w = c; } std::printf ("  %-8s %.0f kHz: %+.3f\n", kEngineName[e], sr / 1000, w); check (std::fabs (w) < 2, "pitch", w); }
}

struct Case { const char* name; int e; std::vector<std::pair<int, float>> d, o; double fmRatio = 0, fmAmt = 0; bool goal = true; };
static void alias()
{
    std::puts ("alias at 2x, 48 kHz: the loudest line under 20 kHz off the harmonic grid, dB under the loudest partial (goal -70). Notes C2, C4, C6, C7.");
    for (int i : { 8, 66, 81 }) SpiritCodex::buildTable (i);
    const std::vector<Case> cs = {
        { "Codex default", eCodex, {}, {} }, { "Codex Torn Saw", eCodex, { { 0, 60 } }, { { 0, 8 } } }, { "Codex Bit Flip", eCodex, { { 0, 60 } }, { { 0, 66 } } }, { "Codex Ash, tilt +12", eCodex, { { 10, 12 } }, { { 0, 81 } } }, { "Codex bend, hard", eCodex, { { 6, 90 } }, { { 5, 1 } } }, { "Codex sync 3.3, hard", eCodex, { { 7, 3.3f } }, { { 5, 1 } } }, { "Codex fold 100, hard", eCodex, { { 8, 100 } }, { { 5, 1 } } }, { "Codex all warps + FM", eCodex, { { 6, 40 }, { 7, 3.7f }, { 8, 60 } }, { { 2, 4 }, { 3, 8 }, { 6, 95 } } }, { "Codex tie FM 1:1 full", eCodex, {}, {}, 1, 1 }, { "Codex tie FM 7:1 full", eCodex, { { 0, 127 } }, {}, 7, 1 },
        { "Flame default", eFlame, {}, {} }, { "Flame depth full", eFlame, { { 1, 100 }, { 4, 100 }, { 11, 0 } }, {} }, { "Flame stack of 4, full", eFlame, { { 1, 100 }, { 2, 100 }, { 3, 100 }, { 4, 100 }, { 11, 0 } }, {} }, { "Flame ratios 2 3 7", eFlame, { { 1, 70 }, { 2, 70 }, { 3, 70 }, { 4, 70 }, { 7, 2 }, { 8, 3 }, { 9, 7 } }, {} }, { "Flame feedback 70", eFlame, { { 1, 0 }, { 5, 70 } }, {} }, { "Flame fb 70 bends r14", eFlame, { { 1, 70 }, { 7, 14 }, { 5, 70 } }, {} }, { "Flame saws", eFlame, { { 1, 60 } }, { { 1, 18 } } }, { "Flame pulses + fb", eFlame, { { 1, 60 }, { 5, 50 } }, { { 1, 63 } } }, { "Flame tie FM 1:1 full", eFlame, {}, {}, 1, 1 }, { "Flame tie FM 7:1 full", eFlame, {}, {}, 7, 1 },
        { "Idol saw", eIdol, {}, {} }, { "Idol square", eIdol, { { 0, 3 } }, {} }, { "Idol pulse 10 %", eIdol, { { 0, 3 }, { 6, 10 } }, {} }, { "Idol triangle, width 20", eIdol, { { 0, 1 }, { 6, 20 } }, {} }, { "Idol hard sync +7.3", eIdol, { { 1, 0 }, { 3, 100 }, { 9, 7.3f } }, { { 0, 1 } } }, { "Idol sync, sine +19.3", eIdol, { { 1, 0 }, { 2, 0 }, { 3, 100 }, { 9, 19.3f } }, { { 0, 1 } } }, { "Idol ring, saw x square", eIdol, { { 2, 3 }, { 9, 12 } }, { { 1, 1 } } }, { "Idol FM 100, sine", eIdol, { { 0, 0 }, { 2, 0 } }, { { 2, 100 } } }, { "Idol FM 100, saw", eIdol, {}, { { 2, 100 } } }, { "Idol tie FM 1:1 full", eIdol, {}, {}, 1, 1 }, { "Idol tie FM 2:1 full", eIdol, {}, {}, 2, 1 },
        { "Idol sq, tie FM 7:1 full", eIdol, { { 0, 3 } }, {}, 7, 1 },
        { "Idol tri, tie FM 3:1 full", eIdol, { { 0, 1 } }, {}, 3, 1 },
        { "Idol tri, tie FM 7:1 full", eIdol, { { 0, 1 } }, {}, 7, 1 },
        { "Idol tri, tie FM 7:1 half", eIdol, { { 0, 1 } }, {}, 7, 0.5f },
        { "Idol sine w20, tie FM 1:1", eIdol, { { 0, 0 }, { 6, 20 } }, {}, 1, 1 },
        { "Idol sine w20, tie FM 5:1", eIdol, { { 0, 0 }, { 6, 20 } }, {}, 5, 1 },
        { "Idol pulse, tie 3:1 at .3", eIdol, { { 0, 3 }, { 6, 10 } }, {}, 3, 0.3f },
        { "Idol sync, tie FM 3:1", eIdol, { { 1, 0 }, { 3, 100 }, { 9, 7 } }, { { 0, 1 } }, 3, 1 },
        { "Idol pulse 10 %, tie 7:1", eIdol, { { 0, 3 }, { 6, 10 } }, {}, 7, 1, false } };
    for (const auto& c : cs)
    {
        std::printf ("  %-26s", c.name); auto s = make (c.e); s->prepare (48000, 2); std::vector<double> bad;
        for (int note : { 36, 60, 84, 96 })
        {
            Rig g (c.e, *s, 48000, note); if (c.e == eIdol) g.b.dial[11] = 0;
            for (auto& p : c.d) g.b.dial[p.first] = p.second;
            for (auto& p : c.o) g.b.opt[p.first] = p.second;
            std::vector<float> x; const float f = (float) g.hz; g.hz = g.hzNow = f; for (int i = 0; i < 65536 + 24576; i += kBlock) { if (c.fmRatio > 0) { for (int k = 0; k < kBlock; ++k) g.fm[k] = (float) (c.fmAmt * std::sin (2 * osc::kPi * std::fmod (c.fmRatio * g.hz * (i + k) / 48000, 1.0))); g.b.fm = g.fm; } g.step(); x.insert (x.end(), g.l, g.l + kBlock); }
            const double a = aliasDb (x, 48000, f); std::printf (" %7.1f", a); if (c.goal && a > -70) bad.push_back (a);
        }
        std::puts (c.goal ? "" : "   (known: not held to the goal)"); for (double a : bad) check (false, "alias", a);
    }
    // Witness: a pure tone near the top of the file, played up, must vanish instead of folding back
    auto r = std::make_shared<Recording>(); r->sr = 48000; r->rootHz = hzOf (60); r->L.resize (48000 * 4); for (size_t i = 0; i < r->L.size(); ++i) r->L[i] = (float) (0.5 * std::sin (2 * osc::kPi * std::fmod (15000.0 * (double) i / 48000, 1.0)));
    for (int with : { 1, 0 }) { r->witnessAux = with ? analyseWitness (*r) : nullptr; LayerData ld; ld.zones.push_back ({ r, 0, 127, 1, 127, 60, 0 }); std::printf ("  Witness, 15 kHz tone up by 12, 19, 24, 36 semitones, %s:", with ? "with halved copies" : "without"); auto s = make (eWitness); s->prepare (48000, 2); for (int up : { 12, 19, 24, 36 }) { Rig g (eWitness, *s, 48000, 60 + up, 5, &ld); g.run (4000); float pk = 0; g.run (9000, &pk); const double q = dB (pk / (0.5 * 0.3 * 0.85)); std::printf (" %.1f", q); check (q < -60, "witness folds", q); } std::puts (" dB"); }
}

static void clicks()
{
    std::puts ("clicks: 5th difference around an event against the same wave left alone, dBFS (a jump of the full wave would read about -18)");
    struct Ev { const char* name; std::function<void (Rig&, int)> f; };
    for (int e : { (int) eCodex, (int) eFlame, (int) eIdol })
    {
        auto s = make (e); s->prepare (48000, 2); SpiritCodex::buildTable (1); SpiritCodex::buildTable (32);
        std::vector<Ev> evs = { { "nothing", [] (Rig&, int) {} }, { "strike", [] (Rig& g, int k) { g.b.strikeAt = k == 0 ? 13 : -1; g.b.strikeVel = 0.8f; } }, { "strikes every 3 ms", [] (Rig& g, int k) { g.b.strikeAt = k >= 0 && k % 4 == 0 && k < 60 ? 7 : -1; g.b.strikeVel = 0.8f; } }, { "choke", [] (Rig& g, int k) { if (k == 0) g.s.choke(); } }, { "FM tie appears", [] (Rig& g, int k) { for (float& v : g.fm) v = 0; g.b.fm = k >= 0 ? g.fm : nullptr; } }, { "FM tie goes", [] (Rig& g, int k) { for (float& v : g.fm) v = 0; g.b.fm = k < 0 ? g.fm : nullptr; } } };
        if (e == eCodex) { evs.push_back ({ "table changes", [] (Rig& g, int k) { g.b.opt[0] = k >= 0 ? 32.0f : 1.0f; } }); evs.push_back ({ "bend moves 20 ms", [] (Rig& g, int k) { g.b.dial[6] = 60 * osc::clampf ((float) k / 30, 0, 1); } }); evs.push_back ({ "phase dial 20 ms", [] (Rig& g, int k) { g.b.dial[9] = 360 * osc::clampf ((float) k / 30, 0, 1); } }); }
        if (e == eFlame) { evs.push_back ({ "algorithm changes", [] (Rig& g, int k) { g.b.opt[0] = k >= 0 ? 10.0f : 0.0f; } }); evs.push_back ({ "wave changes", [] (Rig& g, int k) { g.b.opt[1] = k >= 0 ? 1.0f : 0.0f; } }); evs.push_back ({ "level 2 moves 20 ms", [] (Rig& g, int k) { g.b.dial[1] = 60 * osc::clampf ((float) k / 30, 0, 1); } }); }
        if (e == eIdol) { evs.push_back ({ "sync on", [] (Rig& g, int k) { g.b.opt[0] = k >= 0 ? 1.0f : 0.0f; } }); evs.push_back ({ "ring on", [] (Rig& g, int k) { g.b.opt[1] = k >= 0 ? 1.0f : 0.0f; } }); evs.push_back ({ "tune 1 moves 20 ms", [] (Rig& g, int k) { g.b.dial[7] = 12 * osc::clampf ((float) k / 30, 0, 1); } }); evs.push_back ({ "level 1 moves 20 ms", [] (Rig& g, int k) { g.b.dial[1] = 80 - 60 * osc::clampf ((float) k / 30, 0, 1); } }); }
        for (auto& ev : evs)
        {
            Rig g (e, *s, 48000, 48); if (e == eCodex) { g.b.opt[0] = 1; g.b.dial[0] = 127; } if (e == eFlame) { g.b.dial[1] = 0; g.b.opt[3] = 1; } if (e == eIdol) { g.b.dial[0] = 0; g.b.dial[2] = 0; g.b.dial[11] = 0; }
            std::vector<float> x; for (int k = -200; k < 150; ++k) { ev.f (g, k); g.step(); x.insert (x.end(), g.l, g.l + kBlock); }
            const double q = dB (highPeak (x, 199 * kBlock, x.size())); std::printf ("  %-8s %-20s %7.1f\n", kEngineName[e], ev.name, q); check (q < -55, "click", q);
        }
    }
    auto r = std::make_shared<Recording>(); r->sr = 48000; r->rootHz = hzOf (48); r->L.resize (96000); for (size_t i = 0; i < r->L.size(); ++i) r->L[i] = (float) (0.8 * std::sin (2 * osc::kPi * std::fmod (r->rootHz * (double) i / 48000 + 0.2, 1.0)));
    LayerData ld; ld.zones.push_back ({ r, 0, 127, 1, 127, 48, 0 }); auto s = make (eWitness); s->prepare (48000, 2);
    const std::vector<Ev> evs = { { "nothing", [] (Rig&, int) {} }, { "strike", [] (Rig& g, int k) { g.b.strikeAt = k == 0 ? 13 : -1; g.b.strikeVel = 0.8f; } }, { "choke", [] (Rig& g, int k) { if (k == 0) g.s.choke(); } }, { "loop seam 20 ms", [] (Rig& g, int) { g.b.opt[2] = 1; g.b.dial[3] = 5; g.b.dial[4] = 3.21f; } }, { "loop, reverse", [] (Rig& g, int) { g.b.opt[2] = 1; g.b.opt[1] = 1; g.b.dial[3] = 90; g.b.dial[4] = 5.3f; } }, { "ping-pong loop", [] (Rig& g, int) { g.b.opt[2] = 1; g.b.opt[1] = 2; g.b.dial[3] = 2; g.b.dial[4] = 5.3f; } }, { "ends early", [] (Rig& g, int) { g.b.dial[1] = 8; } }, { "stretch comes on", [] (Rig& g, int k) { g.b.dial[10] = k >= 0 ? 200.0f : 0.0f; } }, { "stretch 300 %", [] (Rig& g, int) { g.b.dial[10] = 300; } }, { "speed turns round", [] (Rig& g, int k) { g.b.dial[2] = 100 - 200 * osc::clampf ((float) k / 60, 0, 1); } }, { "high cut 20 ms", [] (Rig& g, int k) { g.b.dial[8] = k < 0 ? 20000 : 20000 - 19000 * osc::clampf ((float) k / 30, 0, 1); } } };
    for (auto& ev : evs) { Rig g (eWitness, *s, 48000, 48, 5, &ld); std::vector<float> x; for (int k = -200; k < 300; ++k) { ev.f (g, k); g.step(); x.insert (x.end(), g.l, g.l + kBlock); } const double q = dB (highPeak (x, 40 * kBlock, x.size())); std::printf ("  %-8s %-20s %7.1f\n", "Witness", ev.name, q); check (q < -48, "click", q); }
}

static void tables()
{
    std::puts ("tables: all factory tables, how loud, how much they move, how alike"); double ms = 0; size_t bytes = 0; std::vector<std::vector<float>> prints; int still = 0; double lo = 9, hi = 0;
    for (int i = 0; i < SpiritCodex::kTables; ++i)
    {
        const auto t0 = std::chrono::steady_clock::now(); const auto& t = SpiritCodex::buildTable (i); ms = std::max (ms, std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count()); bytes = t.bytes();
        std::vector<float> p, last; double jump = 0;
        for (int f = 0; f < t.frames; ++f)
        {
            double e = 0; std::vector<float> m (48); for (int h = 1; h < 1024; ++h) { const double a = t.a[(size_t) (f * 1024 + h)] * (double) t.gain[(size_t) f], b = t.b[(size_t) (f * 1024 + h)] * (double) t.gain[(size_t) f]; e += 0.5 * (a * a + b * b); if (h <= 48) m[(size_t) h - 1] = (float) std::sqrt (a * a + b * b); }
            const double r = std::sqrt (e); check (r > 0.01, codex::kName[i], f); lo = std::min (lo, r); hi = std::max (hi, r); if (! last.empty()) { double d = 0; for (size_t h = 0; h < 48; ++h) d += (m[h] - last[h]) * (m[h] - last[h]); jump = std::max (jump, std::sqrt (d) / r); }
            last = m; if (f % 31 == 0) for (float v : m) p.push_back ((float) (v / r));
        }
        double move = 0; for (size_t h = 0; h < 48; ++h) move += std::fabs (p[h] - p[p.size() - 48 + h]);
        if (move < 0.15) { ++still; std::printf ("  hardly moves: %s %.3f\n", codex::kName[i], move); }
        if (jump > 0.9) std::printf ("  steps between frames: %s %.2f\n", codex::kName[i], jump);
        prints.push_back (p);
    }
    int twins = 0; for (size_t a = 0; a < prints.size(); ++a) for (size_t b = 0; b < a; ++b) { double d = 0; for (size_t i = 0; i < prints[a].size(); ++i) d += std::fabs (prints[a][i] - prints[b][i]); if (d < 1.0) { ++twins; std::printf ("  much alike: %s / %s %.2f\n", codex::kName[a], codex::kName[b], d); } }
    std::printf ("  %d tables, %.0f KB each, slowest %.0f ms, frame RMS %.3f to %.3f, still %d, pairs much alike %d\n", SpiritCodex::kTables, (double) bytes / 1024.0, ms, lo, hi, still, twins);
    // a table cut from a sound must sound at the note
    auto v = voice (196, 2); auto t0 = std::chrono::steady_clock::now(); LayerData ld; v->codexTable = analyseCodex (*v); const double an = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count(); ld.sound = v; const auto* ct = static_cast<const CodexTable*> (v->codexTable.get()); auto s = make (eCodex); s->prepare (48000, 2);
    { Rig g (eCodex, *s, 48000, 55, 5, &ld); g.b.opt[0] = 100; const auto x = g.run (100000); std::printf ("  cut from a 2 s sound: %d frames, %.0f ms, %.2f cents\n", ct ? ct->frames : 0, an, cents (x, 48000, g.hz)); check (ct && ct->frames > 100, "analyse"); }
    v->rootHz = 0; auto again = analyseCodex (*v); check (again != nullptr, "analyse without a root"); if (again) { v->codexTable = again; Rig q (eCodex, *s, 48000, 55, 5, &ld); q.b.opt[0] = 100; const auto y = q.run (100000); std::printf ("  the same without a known root: %.2f cents\n", cents (y, 48000, q.hz)); check (std::fabs (cents (y, 48000, q.hz)) < 2, "analysed pitch"); }
}

static void cpu()
{
    std::puts ("cpu: percent of one core for one note at 48 kHz, 2x");
    struct K { const char* n; int e; std::vector<std::pair<int, float>> d, o; bool fm = false; int move = -1; double note = 60; };
    for (const auto& k : std::vector<K> { { "Codex default", eCodex, {}, {} }, { "Codex frame moving", eCodex, {}, {}, false, 0 }, { "Codex frame moving, C2", eCodex, {}, {}, false, 0, 36 }, { "Codex bend moving", eCodex, {}, {}, false, 6 }, { "Codex all warps moving, C2", eCodex, { { 7, 3 }, { 8, 50 } }, { { 1, 1 }, { 2, 4 } }, false, 6, 36 }, { "Codex tie FM", eCodex, {}, {}, true }, { "Flame default", eFlame, {}, {} }, { "Flame stack, tie FM", eFlame, { { 2, 60 }, { 3, 60 } }, {}, true }, { "Idol default", eIdol, {}, {} }, { "Idol both, sync, sub, noise", eIdol, { { 3, 80 }, { 4, 50 }, { 5, 50 }, { 9, 7 } }, { { 0, 1 } } }, { "Idol tie FM", eIdol, {}, {}, true }, { "Witness default", eWitness, {}, { { 2, 1 } } }, { "Witness +12", eWitness, {}, { { 2, 1 } }, false, -1, 72 }, { "Witness +36", eWitness, {}, { { 2, 1 } }, false, -1, 96 }, { "Witness stretch, cuts, grit", eWitness, { { 10, 200 }, { 7, 200 }, { 8, 5000 }, { 9, 40 } }, { { 2, 1 } } } })
    {
        auto s = make (k.e); s->prepare (48000, 2); double best = 1e9, slow = 1e9;
        for (int rep = 0; rep < 3; ++rep)
        {
            Rig g (k.e, *s, 48000, k.note); for (auto& p : k.d) g.b.dial[p.first] = p.second;
            for (auto& p : k.o) g.b.opt[p.first] = p.second;
            for (int i = 0; i < kBlock; ++i) g.fm[i] = (float) std::sin (i * 2 * osc::kPi * 4 / kBlock);
            if (k.fm) g.b.fm = g.fm;
            const auto t0 = std::chrono::steady_clock::now(); double wb = 0; for (int i = 0; i < 4500; ++i) { if (k.move >= 0) g.b.dial[k.move] = 40 + 40 * std::sin ((float) i * 0.02f); const auto a = std::chrono::steady_clock::now(); g.step(); wb = std::max (wb, std::chrono::duration<double, std::micro> (std::chrono::steady_clock::now() - a).count()); }
            best = std::min (best, std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / (4500.0 * kBlock / 48000)); slow = std::min (slow, wb);
        }
        std::printf ("  %-30s %.2f %%   slowest block %.0f us\n", k.n, 100 * best, slow);
    }
    std::printf ("  one object: Codex %zu, Flame %zu, Idol %zu, Witness %zu bytes; built-in sound with copies %zu KB\n", sizeof (SpiritCodex), sizeof (SpiritFlame), sizeof (SpiritIdol), sizeof (SpiritWitness), (SpiritWitness::builtIn().L.size() * 8 + static_cast<const WitnessCopies*> (SpiritWitness::builtIn().witnessAux.get())->bytes()) / 1024);
}

static void wav (const std::string& path, const std::vector<float>& l, const std::vector<float>& r)
{
    FILE* f = std::fopen (path.c_str(), "wb"); if (! f) { check (false, "clip"); return; }
    const std::uint32_t n = (std::uint32_t) l.size() * 6, sr = 48000, br = sr * 6, a = 36 + n, sz = 16; const std::uint16_t v[4] = { 1, 2, 6, 24 }; std::fwrite ("RIFF", 1, 4, f); std::fwrite (&a, 4, 1, f); std::fwrite ("WAVEfmt ", 1, 8, f); std::fwrite (&sz, 4, 1, f); std::fwrite (v, 2, 2, f); std::fwrite (&sr, 4, 1, f); std::fwrite (&br, 4, 1, f); std::fwrite (v + 2, 2, 2, f); std::fwrite ("data", 1, 4, f); std::fwrite (&n, 4, 1, f);
    for (size_t i = 0; i < l.size(); ++i) for (float x : { l[i], r[i] }) { const int q = (int) std::lrint (osc::clampf (x, -1, 1) * 8388607.0f); const unsigned char b[3] = { (unsigned char) q, (unsigned char) (q >> 8), (unsigned char) (q >> 16) }; std::fwrite (b, 1, 3, f); }
    std::fclose (f); float pk = 0; for (float x : l) pk = std::max (pk, std::fabs (x)); std::printf ("  %s  peak %.1f dBFS\n", path.c_str(), dB (pk)); check (pk < 1, "clip too loud", dB (pk));
}
static void clips (const std::string& dir)
{
    std::puts ("clips: chord C2 G3 Eb4 Bb4 C5 with a plain amp envelope"); auto rec = voice (220, 2.5); rec->codexTable = analyseCodex (*rec); LayerData ld; ld.sound = rec; LayerData wl; auto wr = voice (220, 2.5); wr->witnessAux = analyseWitness (*wr); wl.zones.push_back ({ wr, 0, 127, 1, 127, 57, 0 });
    typedef std::function<void (Rig&, double)> Fn; struct Cl { const char* n; int e; const LayerData* ld; Fn f; };
    for (int i : { 8, 16, 50, 80 }) SpiritCodex::buildTable (i);
    auto table = [] (int i) { return [i] (Rig& g, double t) { g.b.opt[0] = (float) i; g.b.dial[0] = (float) (64 - 64 * std::cos (t * 1.2)); }; };
    const std::vector<Cl> cl = {
        { "codex_default", eCodex, nullptr, [] (Rig&, double) {} }, { "codex_torn_saw_scan", eCodex, nullptr, table (8) }, { "codex_vowels_scan", eCodex, nullptr, table (16) }, { "codex_glass_rim_scan", eCodex, nullptr, table (50) }, { "codex_fog_scan", eCodex, nullptr, table (80) }, { "codex_warps", eCodex, nullptr, [] (Rig& g, double t) { g.b.dial[6] = (float) (60 * std::sin (t)); g.b.dial[7] = 1 + (float) t; g.b.dial[8] = (float) std::min (100.0, 25 * t); } }, { "codex_from_sound", eCodex, &ld, [] (Rig& g, double t) { g.b.opt[0] = 100; g.b.dial[0] = (float) std::min (127.0, t * 30); } },
        { "flame_default", eFlame, nullptr, [] (Rig&, double) {} }, { "flame_keys", eFlame, nullptr, [] (Rig& g, double t) { g.b.dial[1] = (float) (70 * std::exp (-t * 2)); g.b.opt[0] = 5; g.b.dial[2] = 60; g.b.dial[3] = (float) (60 * std::exp (-t * 6)); g.b.dial[9] = 14; } }, { "flame_brass_feedback", eFlame, nullptr, [] (Rig& g, double t) { g.b.dial[1] = (float) (70 * (1 - std::exp (-t * 5))); g.b.dial[5] = 55; } }, { "flame_stack_bells", eFlame, nullptr, [] (Rig& g, double t) { g.b.dial[7] = 3.5f; g.b.dial[2] = (float) (50 * std::exp (-t)); g.b.dial[8] = 1.41f; g.b.dial[1] = (float) (60 * std::exp (-t * 0.8)); } },
        { "idol_default", eIdol, nullptr, [] (Rig&, double) {} }, { "idol_shape_sweep", eIdol, nullptr, [] (Rig& g, double t) { g.b.dial[0] = (float) std::min (3.0, t); g.b.dial[3] = 60; g.b.dial[9] = 0.08f; g.b.dial[2] = g.b.dial[0]; } }, { "idol_sync_sweep", eIdol, nullptr, [] (Rig& g, double t) { g.b.opt[0] = 1; g.b.dial[1] = 30; g.b.dial[3] = 80; g.b.dial[9] = (float) std::min (36.0, t * 9); } }, { "idol_pwm_sub_noise", eIdol, nullptr, [] (Rig& g, double t) { g.b.dial[0] = 3; g.b.dial[6] = (float) (50 + 38 * std::sin (t * 3)); g.b.dial[4] = 60; g.b.dial[5] = 25; } }, { "idol_ring_fm", eIdol, nullptr, [] (Rig& g, double t) { g.b.dial[0] = 0; g.b.dial[2] = 0; g.b.dial[9] = 7; g.b.opt[1] = t > 2 ? 1.0f : 0.0f; g.b.opt[2] = (float) std::min (100.0, t * 25); } },
        { "witness_built_in", eWitness, nullptr, [] (Rig&, double) {} }, { "witness_voice_loop", eWitness, &wl, [] (Rig& g, double) { g.b.opt[2] = 1; g.b.dial[3] = 30; g.b.dial[4] = 40; g.b.dial[5] = 200; } }, { "witness_stretch_300", eWitness, &wl, [] (Rig& g, double) { g.b.dial[10] = 300; } }, { "witness_grit_reverse", eWitness, nullptr, [] (Rig& g, double t) { g.b.opt[1] = 1; g.b.dial[9] = (float) std::min (100.0, 20 * t); } } };
    for (const auto& c : cl)
    {
        const int N = 48000 * 5; std::vector<float> L ((size_t) N + kBlock), R (L.size()); int v = 0;
        for (int note : { 36, 55, 63, 70, 72 }) { auto s = make (c.e); s->prepare (48000, 4); Rig g (c.e, *s, 48000, note, (std::uint32_t) ++v, c.ld); for (int i = 0; i < N; i += kBlock) { c.f (g, i / 48000.0); g.step(); for (int k = 0; k < kBlock; ++k) { const double t = (i + k) / 48000.0; const float a = (float) (std::min (1.0, t / 0.004) * std::min (1.0, std::max (0.0, (4.8 - t) / 0.8)) * 0.4); L[(size_t) (i + k)] += a * g.l[k]; R[(size_t) (i + k)] += a * g.r[k]; } } }
        wav (dir + "/" + c.n + ".wav", L, R);
    }
}

int main (int ac, char** av)
{
    std::setvbuf (stdout, nullptr, _IOLBF, 0); auto want = [&] (const char* p) { if (ac < 2) return true; for (int i = 1; i < ac; ++i) if (std::strcmp (av[i], p) == 0) return true; return false; };
    if (want ("robin")) robin();
    if (want ("level")) level();
    if (want ("pitch")) pitch();
    if (want ("alias")) alias();
    if (want ("clicks")) clicks();
    if (want ("tables")) tables();
    if (want ("cpu")) cpu();
    if (want ("sweep")) sweep();
    if (want ("reuse") || want ("fuzz") || want ("effect")) { const Bench bench; if (want ("effect")) effect (bench); if (want ("reuse")) reuse (bench); if (want ("fuzz")) fuzz (bench); }
    for (int i = 1; i < ac; ++i) if (std::strncmp (av[i], "clips=", 6) == 0) clips (av[i] + 6);
    if (fails) std::printf ("%d FAILED\n", fails); else std::puts ("all passed");
    return fails ? 1 : 0;
}
