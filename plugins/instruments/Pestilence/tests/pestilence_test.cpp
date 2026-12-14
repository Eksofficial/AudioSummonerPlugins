// Pestilence offline test (plain C++, no JUCE):
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Pestilence/Source plugins/instruments/Pestilence/tests/pestilence_test.cpp -o pestilence_test
//   ./pestilence_test        (or: ./pestilence_test quick, 48 kHz only)
// Checks, through the same Dsp the plugin runs:
//  - every kind with every behaviour, and every preset, at 44.1, 48 and 96 kHz: finite, no DC, peaks under 1, not silent
//  - 5.1 and 7.1: the speakers the track does not have are silent, the ones it has carry sound; binaural works
//  - seeds repeat (and differ); the sound does not depend on the host's block size; nothing allocates in process()
//  - MIDI: held notes run the swarm, notes 36 to 39 fire the actions; the actions start and end in silence
//  - the export: the loop's seam, the Agitation ladder rising, variations that differ
//  - CPU per kind at Count 50 and 400
//  - plausibility by measurement: wingbeat fundamentals, stride and contact rates, call pitches
#include "PestilenceRender.h"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <new>
#include <string>
#include <xmmintrin.h>

// ------------------------------------------------------------------ allocation counter (only counts while armed)
static std::atomic<bool> gArmed { false };
static std::atomic<long> gAllocs { 0 };
void* operator new (std::size_t n) { if (gArmed.load()) gAllocs.fetch_add (1); if (void* p = std::malloc (n ? n : 1)) return p; throw std::bad_alloc(); }
void* operator new[] (std::size_t n) { if (gArmed.load()) gAllocs.fetch_add (1); if (void* p = std::malloc (n ? n : 1)) return p; throw std::bad_alloc(); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete[] (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }
void operator delete[] (void* p, std::size_t) noexcept { std::free (p); }

using namespace pst;

static int fails = 0, checks = 0;
static void check (bool ok, const std::string& what) { ++checks; if (! ok) { ++fails; std::printf ("FAIL %s\n", what.c_str()); } }
static double db (double x) { return 20.0 * std::log10 (x + 1.0e-12); }

struct Params { float v[kNumParams]; Params() { for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; v[pRun] = 2; } };
static Params presetParams (int i) { Params p; for (const auto& pv : presets()[(size_t) i].values) p.v[pv.first] = pv.second; return p; }

// ------------------------------------------------------------------ rendering through the Dsp, like the kit
struct Take { std::vector<float> x; long frames = 0; double secs = 0; };   // interleaved 8 slots

// hostBlock 0: an odd changing pattern of block sizes
static Take run (const Params& p, double sr, sk::OutMode mode, double secs, int hostBlock = 512, bool countAllocs = false,
                 std::function<void (Dsp&, long)> atFrame = nullptr)
{
    static Dsp* d = nullptr;           // one engine reused (it is large); prepared again for every take
    if (d == nullptr) d = new Dsp();
    Dsp& dsp = *d;
    dsp.prepare (sr);
    dsp.setOutput (mode, 0.3);
    dsp.reset();
    dsp.setParams (p.v);
    dsp.setTransport (120.0, 0.0, true);
    Take t; t.frames = (long) (secs * sr); t.secs = secs; t.x.assign ((size_t) t.frames * kMaxCh, 0.0f);
    static const int odd[] = { 1, 7, 33, 511, 64, 3, 128, 257, 2, 999, 31, 16 };
    double o[kMaxCh];
    long i = 0; int bi = 0;
    if (countAllocs) gArmed.store (true);
    while (i < t.frames)
    {
        const int n = (int) std::min<long> (t.frames - i, hostBlock > 0 ? hostBlock : odd[bi++ % 12]);
        dsp.setParams (p.v);
        for (int j = 0; j < n; ++j, ++i)
        {
            if (atFrame) atFrame (dsp, i);
            dsp.process (0.0, 0.0, o);
            for (int c = 0; c < kMaxCh; ++c) t.x[(size_t) i * kMaxCh + (size_t) c] = (float) o[c];
        }
    }
    gArmed.store (false);
    return t;
}

struct Stats { double peak = 0, rms = 0, dc = 0; bool finite = true; double chPeak[kMaxCh] {}, chRms[kMaxCh] {}; };
static Stats stats (const Take& t, double skipSecs = 0.0)
{
    Stats s; const long N = t.frames; const long a = std::min (N - 1, (long) (skipSecs * (double) N / t.secs));
    double sum[kMaxCh] {}, sq[kMaxCh] {};
    for (long i = a; i < N; ++i)
        for (int c = 0; c < kMaxCh; ++c)
        {
            const double v = t.x[(size_t) i * kMaxCh + (size_t) c];
            if (! std::isfinite (v)) { s.finite = false; continue; }
            s.chPeak[c] = std::max (s.chPeak[c], std::abs (v)); sum[c] += v; sq[c] += v * v;
        }
    const double n = (double) std::max (1L, N - a);
    for (int c = 0; c < kMaxCh; ++c) { s.peak = std::max (s.peak, s.chPeak[c]); s.dc = std::max (s.dc, std::abs (sum[c] / n)); s.chRms[c] = std::sqrt (sq[c] / n); }
    s.rms = std::sqrt ((sq[0] + sq[1]) / (2.0 * n));
    return s;
}

static double rmsOf (const std::vector<float>& x, size_t a, size_t b)
{
    double s = 0; b = std::min (b, x.size()); if (b <= a) return 0;
    for (size_t i = a; i < b; ++i) s += (double) x[i] * x[i];
    return std::sqrt (s / (double) (b - a));
}

// ------------------------------------------------------------------ measuring a single creature
static std::vector<float> creature (int kind, double ag, double mv, double sz, double secs, double sr, unsigned* contacts = nullptr, unsigned* events = nullptr, int surface = sfStone)
{
    Creature c; c.start (kind, 4321u, sr, 1.0);
    Ctl ct; ct.ag = ag; ct.mv = mv; ct.act = 1.0; ct.sz = sz; ct.surface = surface;
    const long N = (long) (secs * sr);
    std::vector<float> out ((size_t) N); float buf[kBlk];
    for (long i = 0; i < N; i += kBlk) { c.control (ct); c.render (buf, kBlk); for (int j = 0; j < kBlk && i + j < N; ++j) out[(size_t) (i + j)] = buf[j]; }
    if (contacts) *contacts = c.contacts;
    if (events) *events = c.events;
    return out;
}

// the strongest spectral line between lo and hi Hz (Goertzel scan in 0.5 Hz steps, Hann window)
static double peakFreq (const std::vector<float>& x, double sr, double lo, double hi)
{
    const size_t N = std::min (x.size(), (size_t) (4.0 * sr));
    std::vector<double> w (N);
    for (size_t i = 0; i < N; ++i) w[i] = x[i] * (0.5 - 0.5 * std::cos (2.0 * kPi * (double) i / (double) (N - 1)));
    double best = 0, bf = lo;
    for (double f = lo; f <= hi; f += 0.5)
    {
        const double k = 2.0 * std::cos (2.0 * kPi * f / sr); double s1 = 0, s2 = 0;
        for (size_t i = 0; i < N; ++i) { const double s0 = w[i] + k * s1 - s2; s2 = s1; s1 = s0; }
        const double pw = s1 * s1 + s2 * s2 - k * s1 * s2;
        if (pw > best) { best = pw; bf = f; }
    }
    return bf;
}

// the strongest periodicity of the loudness between lo and hi Hz (envelope autocorrelation)
static double envRate (const std::vector<float>& x, double sr, double lo, double hi)
{
    const int dec = (int) (sr / 2000.0);
    std::vector<double> e; double y = 0; const double k = 1.0 - std::exp (-2.0 * kPi * 150.0 / sr);
    for (size_t i = 0; i < x.size(); ++i) { y += (std::abs ((double) x[i]) - y) * k; if (i % (size_t) dec == 0) e.push_back (y); }
    double m = 0; for (double v : e) m += v; m /= (double) e.size(); for (double& v : e) v -= m;
    // a periodic envelope correlates as well at two periods as at one: take the shortest lag whose peak comes within
    // 85 % of the best
    const double fs = sr / dec; const int L0 = (int) (fs / hi), L1 = (int) (fs / lo);
    std::vector<double> r ((size_t) (L1 + 2), 0.0); double best = -1e30;
    for (int L = L0; L <= L1 + 1; ++L)
    {
        double s = 0; for (size_t i = 0; i + (size_t) L < e.size(); ++i) s += e[i] * e[i + (size_t) L];
        r[(size_t) L] = s / (double) (e.size() - (size_t) L);
        if (L <= L1) best = std::max (best, r[(size_t) L]);
    }
    for (int L = L0 + 1; L <= L1; ++L)
        if (r[(size_t) L] >= 0.85 * best && r[(size_t) L] >= r[(size_t) L - 1] && r[(size_t) L] >= r[(size_t) L + 1]) return fs / L;
    return lo;
}

// ------------------------------------------------------------------ the export, measured
struct Seam { double jump, p99, levelDb, levelP95; };
static Seam seamOf (const Clip& c, double sr)
{
    const size_t N = c.L.size();
    std::vector<double> d; d.reserve (N);
    for (size_t i = 1; i < N; ++i) d.push_back (std::abs ((double) c.L[i] - c.L[i - 1]));
    std::sort (d.begin(), d.end());
    const double p99 = d[(size_t) (0.99 * (double) d.size())];
    const double jump = std::max (std::abs ((double) c.L[0] - c.L[N - 1]), std::abs ((double) c.R[0] - c.R[N - 1]));
    const size_t w = (size_t) (0.1 * sr);
    const double before = rmsOf (c.L, N - w, N), after = rmsOf (c.L, 0, w);
    // how much the level changes between neighbouring 100 ms windows inside the loop (sparse kinds jump a lot anyway)
    std::vector<double> ch;
    for (size_t a = w; a + w <= N; a += w) ch.push_back (std::abs (db (rmsOf (c.L, a, a + w)) - db (rmsOf (c.L, a - w, a))));
    std::sort (ch.begin(), ch.end());
    const double p95 = ch.empty() ? 0.0 : ch[(size_t) (0.95 * (double) (ch.size() - 1))];
    return { jump, p99, db (after) - db (before), p95 };
}

int main (int argc, char** argv)
{
    _mm_setcsr (_mm_getcsr() | 0x8040);   // flush denormals to zero, as the plugin does (ScopedNoDenormals)
    const bool quick = argc > 1 && std::strcmp (argv[1], "quick") == 0;
    const double rates[3] = { 44100.0, 48000.0, 96000.0 };
    const auto st = sk::OutMode::stereo;

    // ---------------------------------------------------------------- every kind with every behaviour, three rates
    std::printf ("Every kind x behaviour (Count 60, defaults, Run Always, 4 s, stats after 1 s)\n%-8s %-9s", "kind", "behav");
    for (double r : rates) std::printf ("  %5.1fk pk  rms dB", r / 1000.0);
    std::printf ("\n");
    double worstPeak = 0, worstDc = 0, worstRateDb = 0;
    for (int k = 0; k < kNumKinds; ++k)
        for (int b = 0; b < kNumBehaviours; ++b)
        {
            std::printf ("%-8s %-9s", kindNames()[k], behaviourNames()[b]);
            double lv[3] {}; int ri = 0;
            for (double sr : rates)
            {
                ++ri;
                if (quick && sr != 48000.0) { std::printf ("  %18s", "-"); continue; }
                Params p; p.v[pKindA] = (float) k; p.v[pBehaviour] = (float) b;
                const auto t = run (p, sr, st, 4.0);
                const auto s = stats (t, 1.0);
                worstPeak = std::max (worstPeak, s.peak); worstDc = std::max (worstDc, s.dc);
                std::printf ("  %9.3f %7.1f", s.peak, db (s.rms));
                const std::string id = std::string (kindNames()[k]) + " " + behaviourNames()[b] + " " + std::to_string ((int) sr);
                check (s.finite, "finite " + id); check (s.peak < 1.0, "peak " + id); check (s.dc < 1.0e-3, "dc " + id);
                check (s.rms > 1.0e-4, "not silent " + id);
                lv[ri - 1] = db (s.rms);
            }
            std::printf ("\n");
            if (! quick)
            {
                // the same swarm sits at the same level at every rate (events are random, so within 3 dB)
                const double d = std::max (std::abs (lv[0] - lv[1]), std::abs (lv[2] - lv[1]));
                worstRateDb = std::max (worstRateDb, d);
                check (d < 3.0, std::string ("level the same at 44.1, 48 and 96 kHz ") + kindNames()[k] + " " + behaviourNames()[b]);
            }
        }
    std::printf ("worst peak %.3f, worst DC %.2e, largest level difference between rates %.1f dB\n\n", worstPeak, worstDc, worstRateDb);

    // ---------------------------------------------------------------- every preset, three rates
    std::printf ("Every preset (Run Always, 6 s, stats after 1 s)\n%-26s", "preset");
    for (double r : rates) std::printf ("  %5.1fk pk  rms dB", r / 1000.0);
    std::printf ("\n");
    for (int i = 0; i < (int) presets().size(); ++i)
    {
        std::printf ("%-26s", presets()[(size_t) i].name);
        for (double sr : rates)
        {
            if (quick && sr != 48000.0) { std::printf ("  %18s", "-"); continue; }
            const auto t = run (presetParams (i), sr, st, 6.0);
            const auto s = stats (t, 1.0);
            std::printf ("  %9.3f %7.1f", s.peak, db (s.rms));
            const std::string id = std::string (presets()[(size_t) i].name) + " " + std::to_string ((int) sr);
            check (s.finite, "finite " + id); check (s.peak < 1.0, "peak " + id); check (s.dc < 1.0e-3, "dc " + id); check (s.rms > 1.0e-4, "not silent " + id);
        }
        std::printf ("\n");
    }

    // ---------------------------------------------------------------- surround and binaural
    std::printf ("\nSurround and binaural (48 kHz, 4 s, the pass 24 s): channel RMS dB, L R C LFE Ls Rs Lsr Rsr\n");
    {
        const sk::OutMode modes[3] = { sk::OutMode::surround51, sk::OutMode::surround71, sk::OutMode::binaural };
        const char* mn[3] = { "5.1", "7.1", "binaural" }; const int nch[3] = { 6, 8, 2 };
        for (int pi : { 0, 2, 8 })
            for (int m = 0; m < 3; ++m)
            {
                auto p = presetParams (pi); if (pi == 0) p.v[pBehaviour] = bCircle;
                const double len = pi == 8 ? 24.0 : 4.0;   // a pass takes about 17 s to cross from left to right
                const auto t = run (p, 48000.0, modes[m], len);
                const auto s = stats (t, 1.0);
                std::printf ("%-22s %-8s", presets()[(size_t) pi].name, mn[m]);
                for (int c = 0; c < kMaxCh; ++c) std::printf (" %6.1f", s.chRms[c] > 0 ? db (s.chRms[c]) : -999.0);
                std::printf ("  pk %.3f\n", s.peak);
                const std::string id = std::string (presets()[(size_t) pi].name) + " " + mn[m];
                check (s.finite && s.peak < 1.0, "finite and under 1 " + id);
                for (int c = nch[m]; c < kMaxCh; ++c) check (s.chPeak[c] == 0.0, "unused speaker silent " + id + " ch " + std::to_string (c));
                for (int c = 0; c < nch[m]; ++c) if (c != 3) check (s.chRms[c] > 1.0e-5, "speaker carries sound " + id + " ch " + std::to_string (c));
                if (m < 2) check (s.chRms[3] > 1.0e-6, "LFE send reaches the sub " + id);
            }
    }

    // ---------------------------------------------------------------- seeds, block sizes, allocation
    std::printf ("\nSeeds, block sizes, allocation (48 kHz, 3 s)\n");
    {
        int same = 0, differ = 0, blockOk = 0, allocTakes = 0; long allocs = 0;
        for (int k = 0; k < kNumKinds; ++k)
        {
            Params p; p.v[pKindA] = (float) k; p.v[pKindB] = (float) ((k + 3) % kNumKinds); p.v[pBlend] = 30; p.v[pCount] = 120;
            const auto a = run (p, 48000.0, st, 3.0);
            const auto b = run (p, 48000.0, st, 3.0);
            const auto o = run (p, 48000.0, st, 3.0, 0);
            Params q = p; q.v[pSeed] = 77;
            const auto c = run (q, 48000.0, st, 3.0);
            same += a.x == b.x; differ += ! (a.x == c.x); blockOk += a.x == o.x;
            check (a.x == b.x, std::string ("seed repeats ") + kindNames()[k]);
            check (! (a.x == c.x), std::string ("seeds differ ") + kindNames()[k]);
            check (a.x == o.x, std::string ("block-size independent ") + kindNames()[k]);
            // allocation: a busy take with notes, actions and a seed change in it
            gAllocs.store (0);
            Params r = p; r.v[pRun] = 0; r.v[pCount] = 400;
            run (r, 48000.0, st, 3.0, 0, true, [] (Dsp& d, long i)
            {
                if (i == 1000) d.midiEvent (1, 0, 60, 100);
                if (i == 20000) d.midiEvent (1, 0, kNoteScatter + 0, 120);
                if (i == 40000) d.midiEvent (1, 0, kNoteScatter + 3, 90);
                if (i == 60000) d.event (Dsp::evAction, (float) aPass, 1.0f, 0.0f);
                if (i == 90000) d.midiEvent (2, 0, 60, 0);
                if (i == 100000) d.event (Dsp::evAction, (float) aGather, 1.0f, 0.0f);
            });
            allocs += gAllocs.load(); ++allocTakes;
        }
        std::printf ("seeds repeat %d/8, seeds differ %d/8, odd host blocks match 512-sample blocks %d/8, allocations in process %ld over %d takes\n",
                     same, differ, blockOk, allocs, allocTakes);
        check (allocs == 0, "no allocation in process");
        // a seed change while running: no jump (the dip) and no allocation
        Params p; p.v[pCount] = 200;
        gAllocs.store (0);
        Params p2 = p;
        static Dsp d2; d2.prepare (48000.0); d2.setOutput (st, 0.3); d2.reset(); d2.setParams (p.v); d2.setTransport (120, 0, true);
        double o[kMaxCh], maxStep = 0, prev = 0; gArmed.store (true);
        for (long i = 0; i < 48000 * 3; ++i)
        {
            if (i == 48000) { p2.v[pSeed] = 4242; }
            if (i % 256 == 0) d2.setParams (p2.v);
            d2.process (0, 0, o);
            if (i > 1000) maxStep = std::max (maxStep, std::abs (o[0] - prev));
            prev = o[0];
        }
        gArmed.store (false);
        std::printf ("seed change while running: largest sample step %.3f, allocations %ld\n", maxStep, gAllocs.load());
        check (gAllocs.load() == 0, "no allocation on seed change");
    }

    // ---------------------------------------------------------------- Run and MIDI
    std::printf ("\nRun and MIDI (Rats, 48 kHz)\n");
    {
        Params p; p.v[pRun] = 0;
        auto silent = run (p, 48000.0, st, 2.0);
        const double offRms = stats (silent).rms;
        auto held = run (p, 48000.0, st, 3.0, 512, false, [] (Dsp& d, long i) { if (i == 0) d.midiEvent (1, 0, 60, 100); });
        const double heldRms = stats (held, 1.0).rms;
        auto rel = run (p, 48000.0, st, 6.0, 512, false, [] (Dsp& d, long i) { if (i == 0) d.midiEvent (1, 0, 60, 100); if (i == 96000) d.midiEvent (2, 0, 60, 0); });
        const double relRms = rmsOf (rel.x, (size_t) (5.0 * 48000) * kMaxCh, (size_t) (6.0 * 48000) * kMaxCh);
        std::printf ("Run Off silent: %.1f dB; a held note: %.1f dB; 3 s after release: %.1f dB\n", db (offRms), db (heldRms), db (relRms));
        check (offRms < 1.0e-6, "Run Off is silent without notes");
        check (heldRms > 1.0e-3, "a held note runs the swarm");
        check (db (relRms) < db (heldRms) - 50.0, "the swarm fades more than 50 dB within 4 s of the release");
        for (int a = 0; a < kNumActions; ++a)
        {
            auto t = run (p, 48000.0, st, 6.0, 512, false, [a] (Dsp& d, long i) { if (i == 0) d.midiEvent (1, 0, kNoteScatter + a, 110); });
            const auto s = stats (t);
            std::printf ("note %d (%s): peak %.3f rms %.1f dB\n", kNoteScatter + a, actionNames()[a], s.peak, db (s.rms));
            check (s.finite && s.peak < 1.0 && s.rms > 1.0e-4, std::string ("note fires ") + actionNames()[a]);
        }
    }

    // ---------------------------------------------------------------- the export
    std::printf ("\nSeamless loops (48 kHz, Loop Length 6 s): seam step vs 99th percentile step, level across the seam\n");
    for (int k = 0; k < kNumKinds; ++k)
    {
        Params p; p.v[pKindA] = (float) k; p.v[pCount] = 80;
        Clip c; renderLoop (p.v, 48000.0, 6.0, -1.0, st, c);
        const auto s = seamOf (c, 48000.0);
        std::printf ("%-8s length %.3f s  seam step %.4f  p99 step %.4f  level after/before %+.1f dB (inside the loop, 95%% of 100 ms steps under %.1f dB)\n",
                     kindNames()[k], c.L.size() / 48000.0, s.jump, s.p99, s.levelDb, s.levelP95);
        check (std::abs ((double) c.L.size() - 6.0 * 48000.0) < 1.0, "loop length");
        check (s.jump <= std::max (1.0e-4, 2.0 * s.p99), std::string ("loop seam ") + kindNames()[k]);
        check (std::abs (s.levelDb) <= std::max (3.0, s.levelP95), std::string ("loop level across seam ") + kindNames()[k]);
    }

    for (double len : { 5.0, 30.0 })
    {
        Params p; p.v[pKindA] = kFlies; p.v[pCount] = 200; p.v[pBehaviour] = bCircle;
        Clip c; renderLoop (p.v, 48000.0, len, -1.0, st, c);
        const auto s = seamOf (c, 48000.0);
        std::printf ("Flies circling, Loop Length %.0f s: length %.3f s  seam step %.4f  p99 step %.4f  level after/before %+.1f dB\n", len, c.L.size() / 48000.0, s.jump, s.p99, s.levelDb);
        check (std::abs ((double) c.L.size() - len * 48000.0) < 1.0, "loop length " + std::to_string ((int) len));
        check (s.jump <= std::max (1.0e-4, 2.0 * s.p99) && std::abs (s.levelDb) <= std::max (3.0, s.levelP95), "loop seam " + std::to_string ((int) len));
    }

    std::printf ("\nAgitation ladder (48 kHz, 5 s per step, Count 80): RMS dB at Agitation 0 25 50 75 100\n");
    for (int k = 0; k < kNumKinds; ++k)
    {
        Params p; p.v[pKindA] = (float) k; p.v[pCount] = 80;
        double lv[5];
        std::printf ("%-8s", kindNames()[k]);
        for (int i = 0; i < 5; ++i) { Clip c; renderLoop (p.v, 48000.0, 5.0, kLadder[i], st, c); lv[i] = db (std::sqrt (0.5 * (std::pow (rmsOf (c.L, 0, c.L.size()), 2) + std::pow (rmsOf (c.R, 0, c.R.size()), 2)))); std::printf (" %7.1f", lv[i]); }
        std::printf ("   rise %+.1f dB\n", lv[4] - lv[0]);
        bool rising = true; for (int i = 1; i < 5; ++i) rising = rising && lv[i] > lv[i - 1] - 0.5;
        check (rising, std::string ("ladder rises step by step ") + kindNames()[k]);
        check (lv[4] - lv[0] > 3.0, std::string ("ladder spans more than 3 dB ") + kindNames()[k]);
    }

    std::printf ("\nOne-shot actions (48 kHz, Count 80, two variations): length, peak, start and end level\n");
    for (int k = 0; k < kNumKinds; ++k)
        for (int a = 0; a < kNumActions; ++a)
        {
            Params p; p.v[pKindA] = (float) k; p.v[pCount] = 80;
            Clip c0, c1; renderAction (p.v, 48000.0, a, 0, st, c0); renderAction (p.v, 48000.0, a, 1, st, c1);
            double pk = 0; bool fin = true; for (float v : c0.L) { fin &= std::isfinite (v); pk = std::max (pk, (double) std::abs (v)); }
            const double startL = std::abs (c0.L.front()), endL = std::abs (c0.L.back());
            const double r = rmsOf (c0.L, 0, c0.L.size());
            if (k == 0 || k == 1 || k == 5) std::printf ("%-8s %-8s %.1f s  peak %.3f  rms %6.1f dB  first %.1e  last %.1e  variations differ %s  %s\n", kindNames()[k], actionNames()[a],
                                c0.L.size() / 48000.0, pk, db (r), startL, endL, c0.L == c1.L ? "no" : "yes", actionName (p.v, a, 0).c_str());
            const std::string id = std::string (kindNames()[k]) + " " + actionNames()[a];
            check (fin && pk < 1.0 && r > 1.0e-4, "action sounds " + id);
            check (startL < 1.0e-3 && endL < 1.0e-6, "action starts and ends in silence " + id);
            check (! (c0.L == c1.L), "variations differ " + id);
        }
    {
        Params p; p.v[pKindA] = kRats; p.v[pKindB] = kFlies; p.v[pBlend] = 40;
        std::printf ("names: %s  %s  %s\n", loopName (p.v, 0).c_str(), loopName (p.v, 3).c_str(), actionName (p.v, aBurst, 11).c_str());
        Params q; q.v[pBlend] = 0; check (loopName (q.v, 3) == "Pestilence_Rats_Loop_Agit3.wav", "loop name");
    }

    // ---------------------------------------------------------------- CPU
    std::printf ("\nCPU (48 kHz, 6 s, Run Always, Agitation 35): seconds of work per second of sound\n%-8s %9s %9s %12s %12s\n", "kind", "Count 50", "Count 400", "400 in 7.1", "400 binaural");
    double worstCpu = 0;
    for (int k = 0; k < kNumKinds; ++k)
    {
        double xr[4];
        const int counts[4] = { 50, 400, 400, 400 };
        const sk::OutMode md[4] = { st, st, sk::OutMode::surround71, sk::OutMode::binaural };
        for (int j = 0; j < 4; ++j)
        {
            if (quick && j > 1) { xr[j] = 0; continue; }
            Params p; p.v[pKindA] = (float) k; p.v[pCount] = (float) counts[j];
            const auto t0 = std::chrono::steady_clock::now();
            run (p, 48000.0, md[j], 6.0);
            xr[j] = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 6.0;
            worstCpu = std::max (worstCpu, xr[j]);
        }
        std::printf ("%-8s %9.3f %9.3f %12.3f %12.3f\n", kindNames()[k], xr[0], xr[1], xr[2], xr[3]);
    }
    std::printf ("worst %.3f (one core of this machine; includes copying the take)\n", worstCpu);

    // ---------------------------------------------------------------- plausibility by measurement
    std::printf ("\nPlausibility (one creature at 48 kHz, Size 50, Agitation 35 unless said)\n");
    {
        const double sr = 48000.0;
        auto fly = creature (kFlies, 0.35, 0.5, 1.0, 6.0, sr);
        const double fF = peakFreq (fly, sr, 80.0, 400.0);
        auto beetle = creature (kBeetles, 0.35, 0.5, 1.0, 6.0, sr);
        const double fB = peakFreq (beetle, sr, 30.0, 300.0);
        // Size scales every frequency by 2 to the power (0.5 - Size) * 2: Size 0 doubles them, Size 100 halves them
        const double fS0 = peakFreq (creature (kFlies, 0.35, 0.5, 2.0, 6.0, sr), sr, 40.0, 600.0);
        const double fS100 = peakFreq (creature (kFlies, 0.35, 0.5, 0.5, 6.0, sr), sr, 40.0, 600.0);
        std::printf ("fly wingbeat fundamental %.1f Hz (house flies 150 to 250 Hz); at Size 0 %.1f Hz (gnat-like), at Size 100 %.1f Hz (horse-fly-like)\n", fF, fS0, fS100);
        std::printf ("beetle wingbeat fundamental %.1f Hz (cockchafers and dung beetles about 50 to 120 Hz)\n", fB);
        check (fF >= 150.0 && fF <= 250.0, "fly wingbeat in range");
        check (fB >= 50.0 && fB <= 120.0, "beetle wingbeat in range");

        const double lR = envRate (creature (kLocusts, 0.35, 0.5, 1.0, 6.0, sr), sr, 8.0, 40.0);
        const double bR = envRate (creature (kBats, 0.35, 0.5, 1.0, 6.0, sr), sr, 5.0, 25.0);
        const double mR = envRate (creature (kMoths, 0.35, 0.5, 1.0, 6.0, sr), sr, 10.0, 60.0);
        std::printf ("locust wing strokes %.1f a second (desert locusts about 17 to 20)\n", lR);
        std::printf ("bat wingbeat %.1f a second (small bats about 8 to 15)\n", bR);
        std::printf ("moth wingbeat %.1f a second (large moths about 20 to 40)\n", mR);
        check (lR > 14.0 && lR < 24.0, "locust stroke rate");
        check (bR > 7.0 && bR < 16.0, "bat wingbeat");
        check (mR > 18.0 && mR < 42.0, "moth wingbeat");

        const double bc = peakFreq (creature (kBats, 0.35, 0.5, 1.0, 6.0, sr), sr, 2000.0, 12000.0);
        std::printf ("bat call energy peaks at %.0f Hz (real calls 20 to 100 kHz, brought down into hearing)\n", bc);

        for (double mv : { 0.1, 0.4, 1.0 })
        {
            unsigned ct = 0; creature (kRats, 0.35, mv, 1.0, 8.0, sr, &ct);
            const double fps = ct / 8.0;
            std::printf ("rat moving at %.0f%% of a sprint: %.1f footfalls a second, %.1f strides a second\n", mv * 100.0, fps, fps / 4.0);
            if (mv == 0.1) check (fps / 4.0 > 1.5 && fps / 4.0 < 4.0, "rat walking stride rate");
            if (mv == 1.0) check (fps / 4.0 > 6.0 && fps / 4.0 < 11.0, "rat galloping stride rate");
        }
        for (double ag : { 0.0, 0.35, 1.0 })
        {
            unsigned ct = 0; creature (kSpiders, ag, 0.5, 1.0, 8.0, sr, &ct);
            std::printf ("spider at Agitation %.0f%%: %.0f leg-tip contacts a second\n", ag * 100.0, ct / 8.0);
        }
        for (double ag : { 0.0, 0.35, 1.0 })
        {
            unsigned ev = 0; creature (kMaggots, ag, 0.5, 1.0, 8.0, sr, nullptr, &ev);
            std::printf ("maggots at Agitation %.0f%%: %.0f bubbles and pops a second\n", ag * 100.0, ev / 8.0);
        }
        // how fast the swarm's rats run in the engine, as Agitation rises
        for (double agv : { 0.0, 50.0, 100.0 })
        {
            Params p; p.v[pAgitation] = (float) agv; p.v[pCount] = 100;
            auto e = offlineEngine (p.v, sr, st);
            renderRaw (*e, (long) (3.0 * sr), nullptr, nullptr);
            double sv = 0, sa = 0; int n = 0;
            for (const auto& a : e->ag) if (a.state == 1) { sv += std::sqrt (a.vx * a.vx + a.vy * a.vy + a.vz * a.vz); sa += a.act; ++n; }
            std::printf ("rats in the engine at Agitation %3.0f: mean speed %.2f m/s, %.0f%% moving\n", agv, sv / std::max (1, n), 100.0 * sa / std::max (1, n));
        }
    }

    // ---------------------------------------------------------------- Weight, Smash and Punch (0.4.0)
    {
        std::printf ("\n-- Weight, Smash and Punch (0.4.0)\n");
        auto lowShare = [] (const Take& t, double fs)
        {
            Heft::Bq a, b; a.set (fs, 120, 0.707, false); b.set (fs, 120, 0.707, false); double lo = 0, all = 0;
            for (long i = (long) fs; i < t.frames; ++i) { const double m = 0.5 * (t.x[(size_t) i * kMaxCh] + t.x[(size_t) i * kMaxCh + 1]); const double l = b.run (a.run (m)); lo += l * l; all += m * m; }
            return 10 * std::log10 (lo / (all + 1e-30) + 1e-30);
        };
        double addLow = 0; int n = 0;
        for (int i : { 0, 4, 11, 12 })
        {
            Params p = presetParams (i), z = p; z.v[pHeft] = z.v[pSmash] = z.v[pPunch] = 0;
            const double l1 = lowShare (run (p, 48000.0, sk::OutMode::stereo, 6.0), 48000.0), l0 = lowShare (run (z, 48000.0, sk::OutMode::stereo, 6.0), 48000.0);
            addLow += l1 - l0; ++n;
        }
        addLow /= n;
        check (addLow >= 3.0, "Weight, Smash and Punch at their defaults add low end under the swarm");
        Params f = presetParams (11); f.v[pHeft] = 100; f.v[pSmash] = 100; f.v[pPunch] = 100; f.v[pVolume] = 150; f.v[pCount] = 400; f.v[pAgitation] = 100;
        const Stats st = stats (run (f, 48000.0, sk::OutMode::surround71, 8.0, 0));
        check (st.finite, "everything at full in 7.1: finite");
        check (st.peak <= 1.0, "everything at full in 7.1: peaks under 0 dBFS");
        std::printf ("defaults add %.1f dB under 120 Hz; everything at full in 7.1: peak %.2f dBFS, DC %.5f\n", addLow, db (st.peak), st.dc);
    }

    std::printf ("\n%s (%d checks, %d failures)\n", fails == 0 ? "ALL PASS" : "FAILURES", checks, fails);
    return fails == 0 ? 0 : 1;
}
