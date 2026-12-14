// Carrion offline test (no JUCE). Build and run from the repo root:
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Carrion/Source plugins/instruments/Carrion/tests/carrion_test.cpp -o carrion_test
//   ./carrion_test [wav folder]        every check below; writes WAVs of the factory pads when given a folder
//   ./carrion_test calibrate           prints a new calibration table (CarrionModels.h, calGain), measured through the
//                                      current one; paste it in and run it again: the second run should change nothing
// Checks: every body, action and kind at 44.1, 48 and 96 kHz finite, with no DC and its true peak under the ceiling
// (also driven hard into the limiter); the factory pads in stereo, 5.1 and 7.1 (unused speakers silent, the LFE fed,
// within about 6 LU of each other); seeds repeat; the output does not depend on the host's block size; MIDI lands on
// its sample; nothing allocates in process(); the loop exports are seamless; the stroke rate follows the size; voice
// stealing; the release action; the worst case CPU; the pads as text, garbage and all; window edits, undo and redo, a
// bank file; the export renders; the level from one play of a layer to the next.
#include "CarrionDsp.h"
#include "CarrionRender.h"
#include <atomic>
#include <chrono>
#include <clocale>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <xmmintrin.h>
using namespace crn;

// ---------------------------------------------------------------- allocation counter (process() must not allocate)
static std::atomic<long> gAllocs { 0 };
static std::atomic<bool> gCount { false };
void* operator new (std::size_t n) { if (gCount.load (std::memory_order_relaxed)) ++gAllocs; if (void* p = std::malloc (n ? n : 1)) return p; throw std::bad_alloc(); }
void* operator new[] (std::size_t n) { if (gCount.load (std::memory_order_relaxed)) ++gAllocs; if (void* p = std::malloc (n ? n : 1)) return p; throw std::bad_alloc(); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete[] (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }
void operator delete[] (void* p, std::size_t) noexcept { std::free (p); }

static int fails = 0, checks = 0;
static void check (bool ok, const std::string& what) { ++checks; if (! ok) { ++fails; std::printf ("FAIL %s\n", what.c_str()); } }

// ---------------------------------------------------------------- measurement (independent of the engine)
struct KW { double b0, b1, b2, a1, a2, z1 = 0, z2 = 0; double run (double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; } };
static void kweights (double fs, KW& s, KW& h)
{
    { const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196, K = std::tan (kPi * f0 / fs);
      const double Vh = std::pow (10.0, G / 20.0), Vb = std::pow (Vh, 0.4996667741545416), a0 = 1 + K / Q + K * K;
      s.b0 = (Vh + Vb * K / Q + K * K) / a0; s.b1 = 2 * (K * K - Vh) / a0; s.b2 = (Vh - Vb * K / Q + K * K) / a0; s.a1 = 2 * (K * K - 1) / a0; s.a2 = (1 - K / Q + K * K) / a0; }
    { const double f0 = 38.13547087602444, Q = 0.5003270373238773, K = std::tan (kPi * f0 / fs), a0 = 1 + K / Q + K * K;
      h.b0 = 1; h.b1 = -2; h.b2 = 1; h.a1 = 2 * (K * K - 1) / a0; h.a2 = (1 - K / Q + K * K) / a0; }
}
// interleaved 8-channel frames
using Buf = std::vector<float>;
static float at (const Buf& x, long i, int c) { return x[(size_t) i * kMaxCh + (size_t) c]; }
static long frames (const Buf& x) { return (long) (x.size() / kMaxCh); }

// maximum momentary loudness (400 ms, 10 ms hop) over the given channels (the LFE left out), LUFS
static double mmax (const Buf& x, double fs, int nc, int lfe)
{
    const long n = frames (x); std::vector<double> cs ((size_t) n + 1, 0.0), e ((size_t) n, 0.0);
    for (int c = 0; c < nc; ++c)
    {
        if (c == lfe) continue;
        KW s, h; kweights (fs, s, h);
        const double w = c >= 4 ? 1.41 : 1.0;   // BS.1770 surround weights
        for (long i = 0; i < n; ++i) { const double y = h.run (s.run (at (x, i, c))); e[(size_t) i] += w * y * y; }
    }
    for (long i = 0; i < n; ++i) cs[(size_t) i + 1] = cs[(size_t) i] + e[(size_t) i];
    const long blk = (long) (0.4 * fs), hop = (long) (0.01 * fs); double best = 0.0;
    for (long st = 0; st < n; st += hop) { const long en = std::min (n, st + blk); best = std::max (best, (cs[(size_t) en] - cs[(size_t) st]) / blk); }
    return -0.691 + 10.0 * std::log10 (best + 1e-30);
}

// true peak by 8x oversampling with a 48-tap windowed sinc per phase (only near loud samples)
static double truePeak (const Buf& x, int c)
{
    static std::vector<double> h;
    const int R = 8, H = 24;
    if (h.empty())
    {
        h.resize ((size_t) R * 2 * H);
        for (int p = 0; p < R; ++p) for (int k = -H + 1; k <= H; ++k)
        {
            const double t = k - (double) p / R, s = std::abs (t) < 1e-12 ? 1.0 : std::sin (kPi * t) / (kPi * t), w = 0.5 + 0.5 * std::cos (kPi * t / (H + 1));
            h[(size_t) p * 2 * H + (size_t) (k + H - 1)] = s * w;
        }
    }
    const long n = frames (x); double pk = 0.0, mx = 0.0;
    for (long i = 0; i < n; ++i) mx = std::max (mx, (double) std::abs (at (x, i, c)));
    for (long i = 0; i < n; ++i)
    {
        const double a = std::abs (at (x, i, c)); pk = std::max (pk, a);
        double near = 0.0; for (long j = std::max (0L, i - 2); j <= std::min (n - 1, i + 3); ++j) near = std::max (near, (double) std::abs (at (x, j, c)));
        if (near < 0.5 * mx || near < 0.3) continue;
        for (int p = 1; p < R; ++p)
        {
            double s = 0.0;
            for (int k = -H + 1; k <= H; ++k) { const long j = i + k; if (j >= 0 && j < n) s += h[(size_t) p * 2 * H + (size_t) (k + H - 1)] * at (x, j, c); }
            pk = std::max (pk, std::abs (s));
        }
    }
    return pk;
}

struct Stats { bool finite = true; double peak[kMaxCh] {}, mean[kMaxCh] {}, rms[kMaxCh] {}; };
static Stats stats (const Buf& x)
{
    Stats s; const long n = std::max (1L, frames (x));
    for (long i = 0; i < frames (x); ++i) for (int c = 0; c < kMaxCh; ++c)
    {
        const double v = at (x, i, c); if (! std::isfinite (v)) s.finite = false;
        s.peak[c] = std::max (s.peak[c], std::abs (v)); s.mean[c] += v; s.rms[c] += v * v;
    }
    for (int c = 0; c < kMaxCh; ++c) { s.mean[c] /= n; s.rms[c] = std::sqrt (s.rms[c] / n); }
    return s;
}

static void writeWav (const std::string& path, const Buf& x, int nc, double sr)
{
    FILE* f = std::fopen (path.c_str(), "wb"); if (! f) return;
    const long fr = frames (x); const int bps = 2; const unsigned data = (unsigned) (fr * nc * bps);
    auto w32 = [&] (unsigned v) { std::fwrite (&v, 4, 1, f); }; auto w16 = [&] (unsigned short v) { std::fwrite (&v, 2, 1, f); };
    std::fwrite ("RIFF", 1, 4, f); w32 (36 + data); std::fwrite ("WAVEfmt ", 1, 8, f); w32 (16); w16 (1); w16 ((unsigned short) nc);
    w32 ((unsigned) sr); w32 ((unsigned) sr * (unsigned) nc * bps); w16 ((unsigned short) (nc * bps)); w16 (16); std::fwrite ("data", 1, 4, f); w32 (data);
    for (long i = 0; i < fr; ++i) for (int c = 0; c < nc; ++c) { const short s = (short) std::lround (clampv (at (x, i, c), -1.0f, 1.0f) * 32767.0f); std::fwrite (&s, 2, 1, f); }
    std::fclose (f);
}

// ---------------------------------------------------------------- rendering through the engine
// one pad from the engine's bank: held for holdSec (loops), then released; secs in all
static Buf renderEngine (Engine& e, int pad, double vel, std::uint32_t seed, double secs, double holdSec = 1.5)
{
    Buf x; const double sr = e.rate(); const long nb = (long) (secs * sr) / kBlk, rel = (long) (holdSec * sr) / kBlk;
    x.reserve ((size_t) nb * kBlk * kMaxCh);
    e.trigger (pad, vel, seed, 0, 36 + pad);
    for (long b = 0; b < nb; ++b)
    {
        if (b == rel) e.release (36 + pad, 0);
        e.block();
        for (int i = 0; i < kBlk; ++i) for (int c = 0; c < kMaxCh; ++c) x.push_back ((float) e.outBlk[i][c]);
    }
    return x;
}
static void oneLayer (Engine& e, int body, int kind, int action)
{
    Pad& P = e.bank.pads[0]; P.n = 1; P.setName ("Test");
    Layer L; L.body = body; L.kind = kind; L.action = action; L.defaults(); L.lvl = 0.8f; L.dist = 0.2f; L.vary = 0.0f; L.rel = -1;
    P.L[0] = L;
}

// ---------------------------------------------------------------- through the kit's Dsp contract (as the plugin runs it)
struct Midi { long at; int type, d1, d2; };
static Buf renderDsp (double sr, int fmt, const std::vector<Midi>& ev, long n, int hostBlock, const float* params = nullptr, bool countAllocs = false)
{
    auto d = std::make_unique<Dsp>();
    d->prepare (sr); d->regenerate (4321);
    d->setOutput (fmt == 2 ? sk::OutMode::surround71 : fmt == 1 ? sk::OutMode::surround51 : sk::OutMode::stereo, 0.5);
    float p[kNumParams]; for (int i = 0; i < kNumParams; ++i) p[i] = params ? params[i] : kParams[i].def;
    Buf x; x.reserve ((size_t) n * kMaxCh);
    double o[kMaxCh];
    Dsp::View v;
    size_t k = 0;
    for (long i = 0; i < n; ++i)
    {
        if (countAllocs && i == 0) gCount = true;
        if (i % hostBlock == 0) { d->setParams (p); if ((i / hostBlock) % 4 == 0) d->fillView (v); }
        while (k < ev.size() && ev[k].at == i) { d->midiEvent (ev[k].type, 1, ev[k].d1, ev[k].d2); ++k; }
        d->process (0.0, 0.0, o);
        if (countAllocs) gCount = false;
        for (int c = 0; c < kMaxCh; ++c) x.push_back ((float) o[c]);
        if (countAllocs) gCount = true;
    }
    gCount = false;
    return x;
}

// ---------------------------------------------------------------- calibration (prints CarrionModels.h's table)
static int calibrate()
{
    const double sr = 48000.0; auto e = std::make_unique<Engine>(); e->prepare (sr);
    e->p.hall = 0.0; e->p.vol = 0.1; e->p.drive = 0.0;   // well under the limiter, then 20 dB back
    std::printf ("            // body, action, kind (an action or kind a body does not have is 1)\n");
    for (int b = 0; b < kNumBodies; ++b)
    {
        const auto& B = bodyInfo (b);
        std::printf ("            {   // %s\n", B.name);
        for (int a = 0; a < kMaxActions; ++a)
        {
            std::printf ("                { ");
            for (int k = 0; k < kMaxKinds; ++k)
            {
                double g = 1.0;
                if (a < B.nActions && k < B.nKinds)
                {
                    double lsum = 0.0, pk = 0.0; const int nSeeds = 4;
                    for (int s = 0; s < nSeeds; ++s)
                    {
                        oneLayer (*e, b, k, a); e->reset();
                        const Buf x = renderEngine (*e, 0, 1.0, 777u + 31u * (unsigned) s, 3.2, 2.0);
                        lsum += mmax (x, sr, 2, -1) + 20.0; const Stats st = stats (x); pk = std::max (pk, std::max (st.peak[0], st.peak[1]) * 10.0);
                    }
                    const double m = lsum / nSeeds, pkDb = 20.0 * std::log10 (pk + 1e-12);
                    const double gDb = std::min (-23.0 - m, 0.0 - pkDb);
                    g = std::pow (10.0, gDb / 20.0) * calGain (b, a, k);   // measured with the current gain in place
                    std::fprintf (stderr, "%-7s %-12s %-14s M %6.1f pk %6.1f -> %+6.1f dB\n", B.name, B.actions[a], B.kinds[k], m, pkDb, 20 * std::log10 (g));
                }
                std::printf ("%.4f%s", g, k + 1 < kMaxKinds ? ", " : "");
            }
            std::printf (" },   // %s\n", a < B.nActions ? B.actions[a] : "-");
        }
        std::printf ("            },\n");
    }
    return 0;
}

int main (int argc, char** argv)
{
    _mm_setcsr (_mm_getcsr() | 0x8040);   // flush denormals to zero, as the plugin does (ScopedNoDenormals)
    if (argc > 1 && std::strcmp (argv[1], "calibrate") == 0) return calibrate();
    const std::string dir = argc > 1 ? argv[1] : "";
    const double ceilLin = std::pow (10.0, -1.0 / 20.0);
    auto e = std::make_unique<Engine>();

    // ------------------------------------------------ 1. every body, action and kind at three rates
    {
        int n = 0; double worstTp = 0.0, worstDc = 0.0, minLevel = 1e9, maxLevel = -1e9;
        for (double sr : { 44100.0, 48000.0, 96000.0 })
        {
            e->prepare (sr);
            for (int b = 0; b < kNumBodies; ++b)
            {
                const auto& B = bodyInfo (b);
                for (int a = 0; a < B.nActions; ++a)
                    for (int k = 0; k < B.nKinds; ++k)
                    {
                        const std::string nm = std::string (B.name) + " " + B.actions[a] + " " + B.kinds[k] + " @" + std::to_string ((int) sr);
                        // at the defaults, then hard into the limiter (Volume 150, Drive 100, a big effortful creature)
                        for (int loud = 0; loud < 2; ++loud)
                        {
                            e->p = Master();
                            oneLayer (*e, b, k, a);
                            if (loud) { e->p.vol = 1.5; e->p.drive = 1.0; Layer& L = e->bank.pads[0].L[0]; L.size = 1.0f; L.effort = 1.0f; L.weight = 1.0f; L.lvl = 1.5f; L.wet = 1.0f; }
                            e->reset();
                            const Buf x = renderEngine (*e, 0, 1.0, 99u + (unsigned) (a * 7 + k), 5.0, 2.0);   // long enough for every tail to end
                            const Stats s = stats (x);
                            check (s.finite, "finite " + nm);
                            const double tp = std::max (truePeak (x, 0), truePeak (x, 1));
                            worstTp = std::max (worstTp, tp);
                            check (tp <= ceilLin * 1.0001, "true peak " + nm + (loud ? " loud " : " ") + std::to_string (20 * std::log10 (tp)));
                            for (int c = 0; c < 2; ++c)
                            {
                                const double dc = std::abs (s.mean[c]) / std::max (1e-6, s.rms[c]);
                                if (s.rms[c] > 1e-5) worstDc = std::max (worstDc, dc);
                                check (dc < 0.01, "no DC " + nm + " " + std::to_string (dc));
                            }
                            for (int c = 2; c < kMaxCh; ++c) check (s.peak[c] == 0.0, "stereo leaves the other speakers silent " + nm);
                            if (! loud)
                            {
                                check (s.peak[0] > 1e-3, "sounds " + nm);
                                if (sr == 48000.0) { const double m = mmax (x, sr, 2, -1); minLevel = std::min (minLevel, m); maxLevel = std::max (maxLevel, m); }
                            }
                            ++n;
                        }
                    }
            }
        }
        std::printf ("1. %d renders of every body, action and kind (defaults and driven) at 44.1 / 48 / 96 kHz: worst true peak %.2f dBTP, "
                     "worst DC %.4f of RMS, levels at the defaults %.1f to %.1f LUFS (momentary max)\n",
                     n, 20 * std::log10 (worstTp), worstDc, minLevel, maxLevel);
    }

    // ------------------------------------------------ 2. factory pads in stereo, 5.1 and 7.1; loudness spread; sample rates
    {
        const Bank fac = factoryBank();
        const char* fmtName[3] = { "stereo", "5.1", "7.1" }; const int fmtCh[3] = { 2, 6, 8 };
        double lo = 1e9, hi = -1e9, worstTp = 0.0, worstSrDiff = 0.0;
        double lvl48[kPads] {};
        for (double sr : { 48000.0, 44100.0, 96000.0 })
        {
            e->prepare (sr);
            for (int f = 0; f < 3; ++f)
                for (int pad = 0; pad < kPads; ++pad)
                {
                    if (sr != 48000.0 && f != 0) continue;
                    e->bank = fac; e->p = Master(); e->p.lfe = 0.6; e->setFormat (f); e->reset();
                    const Buf x = renderEngine (*e, pad, 1.0, 1234u + (unsigned) pad, 6.0, 2.5);
                    const Stats s = stats (x);
                    const std::string nm = std::string (fac.pads[pad].name) + " " + fmtName[f] + " @" + std::to_string ((int) sr);
                    check (s.finite, "finite " + nm);
                    for (int c = fmtCh[f]; c < kMaxCh; ++c) check (s.peak[c] == 0.0, "unused speaker silent " + nm);
                    if (f == 0) for (int c = 2; c < kMaxCh; ++c) check (s.peak[c] == 0.0, "stereo: only L R " + nm);
                    for (int c = 0; c < fmtCh[f]; ++c) { const double tp = truePeak (x, c); worstTp = std::max (worstTp, tp); check (tp <= ceilLin * 1.0001, "true peak " + nm); }
                    if (f > 0) check (s.peak[3] > 1e-4, "LFE fed " + nm);
                    const double m = mmax (x, sr, fmtCh[f], f > 0 ? 3 : -1);
                    if (f == 0 && sr == 48000.0) { lo = std::min (lo, m); hi = std::max (hi, m); lvl48[pad] = m; std::printf ("   %-22s %6.1f LUFS  peak %.3f\n", fac.pads[pad].name, m, std::max (s.peak[0], s.peak[1])); }
                    if (f == 0 && sr != 48000.0) { worstSrDiff = std::max (worstSrDiff, std::abs (m - lvl48[pad])); check (std::abs (m - lvl48[pad]) < 2.25, "level holds across sample rates " + nm); }   // 2.25 since 0.6.0: Smash and Punch react to level, so the loudest pad moves a little more
                    if (! dir.empty() && sr == 48000.0) writeWav (dir + "/" + std::to_string (pad) + "_" + fmtName[f] + ".wav", x, fmtCh[f], sr);
                }
        }
        check (hi - lo <= 6.5, "factory pads within about 6 LU");
        std::printf ("2. factory pads: stereo / 5.1 / 7.1 at 48 kHz and stereo at 44.1 / 96: momentary maxima %.1f to %.1f LUFS (spread %.1f LU), "
                     "worst true peak %.2f dBTP, level moves at most %.2f dB with the sample rate\n", lo, hi, hi - lo, 20 * std::log10 (worstTp), worstSrDiff);
    }

    // ------------------------------------------------ 3. seeds repeat, other seeds differ
    {
        e->prepare (48000.0); const Bank fac = factoryBank(); int same = 0, differ = 0;
        for (int pad = 0; pad < kPads; ++pad)
        {
            e->bank = fac; e->p = Master(); e->setFormat (0);
            e->reset(); const Buf a = renderEngine (*e, pad, 0.9, 555u, 3.0);
            e->reset(); const Buf b = renderEngine (*e, pad, 0.9, 555u, 3.0);
            e->reset(); const Buf c = renderEngine (*e, pad, 0.9, 556u, 3.0);
            same += a == b; differ += ! (a == c);
            check (a == b, std::string ("seed repeats ") + fac.pads[pad].name);
            check (! (a == c), std::string ("seeds differ ") + fac.pads[pad].name);
        }
        std::printf ("3. seeds: %d of 16 pads repeat bit for bit, %d of 16 differ with another seed\n", same, differ);
    }

    // ------------------------------------------------ 4. host block size, sample-accurate MIDI, no allocation
    {
        const double sr = 48000.0; const long n = (long) (3.0 * sr);
        std::vector<Midi> ev = { { 100, 1, 36, 120 }, { 4000, 1, 44, 90 }, { 7001, 1, 37, 127 }, { 20000, 1, 39, 100 }, { 30011, 1, 45, 110 }, { 70000, 2, 37, 0 }, { 90000, 1, 51, 64 } };
        const Buf ref = renderDsp (sr, 0, ev, n, 512);
        bool allSame = true;
        for (int hb : { 1, 17, 32, 64, 333, 1024 }) { const Buf x = renderDsp (sr, 0, ev, n, hb); allSame &= x == ref; check (x == ref, "block size " + std::to_string (hb)); }
        // a note one sample later comes out one sample later
        // (with the Hall off: its slow wobble runs on the engine's own clock, so a later note meets it at another phase)
        float dry[kNumParams]; for (int i = 0; i < kNumParams; ++i) dry[i] = kParams[i].def;
        dry[pHall] = 0.0f;
        dry[pSmash] = 0.0f;   // (0.6.0) Smash sets its band gains once a control block, on the same clock
        std::vector<Midi> e1 = { { 1000, 1, 42, 127 } }, e2 = { { 1001, 1, 42, 127 } };
        const Buf a = renderDsp (sr, 0, e1, 20000, 256, dry), b = renderDsp (sr, 0, e2, 20000, 256, dry);
        bool shifted = true; for (long i = 0; i + 1 < 20000; ++i) for (int c = 0; c < 2; ++c) if (at (a, i, c) != at (b, i + 1, c)) shifted = false;
        check (shifted, "MIDI lands on its sample");
        long first = -1; for (long i = 0; i < 20000 && first < 0; ++i) if (at (a, i, 0) != 0.0f || at (a, i, 1) != 0.0f) first = i;
        auto d = std::make_unique<Dsp>(); d->prepare (sr);
        std::printf ("4. host blocks of 1 to 1024 samples give the same output: %s; a note one sample later starts one sample later: %s "
                     "(first sound %ld samples after the note, latency reported %d)\n", allSame ? "yes" : "NO", shifted ? "yes" : "NO", first - 1000, d->getLatencySamples());
        check (first - 1000 >= d->getLatencySamples() - 1, "nothing comes out before the reported latency");
        // allocation: a busy session through process() in 7.1, with window events and a restore of the pads
        gAllocs = 0;
        std::vector<Midi> busy;
        for (int i = 0; i < 120; ++i) busy.push_back ({ 50L + i * 1500L, 1, 36 + (i * 7) % 16, 60 + (i * 13) % 67 });
        for (int i = 0; i < 60; ++i) busy.push_back ({ 900L + i * 3000L, 2, 36 + (i * 7) % 16, 0 });
        std::sort (busy.begin(), busy.end(), [] (const Midi& p, const Midi& q) { return p.at < q.at; });
        (void) renderDsp (sr, 2, busy, (long) (4.0 * sr), 256, nullptr, true);
        const long allocs = gAllocs.load();
        auto d2 = std::make_unique<Dsp>(); d2->prepare (sr); d2->setOutput (sk::OutMode::surround71, 0.5);
        float p[kNumParams]; for (int i = 0; i < kNumParams; ++i) p[i] = kParams[i].def;
        const std::string saved = d2->saveExtra(); d2->loadExtra (saved);
        double o[kMaxCh]; Dsp::View v;
        gAllocs = 0; gCount = true;
        for (int i = 0; i < 48000; ++i)
        {
            if (i % 256 == 0) d2->setParams (p);
            if (i == 100) d2->event (Dsp::evPlay, 1, 0.9f, 0);
            if (i == 2000 || i == 3000 || i == 4000 || i == 5000)
            {
                // a window edit happens on the message thread (it may allocate there): not counted
                gCount = false;
                Bank b = d2->uiBank();
                if (i == 2000) Dsp::setField (b.pads[1], 0 * Dsp::kFields + Dsp::fSize, 0.3f);
                if (i == 3000) b = factoryBank();
                if (i == 4000) b.pads[3] = b.pads[2];
                if (i == 5000) Dsp::setLayers (b.pads[3], 4);
                d2->uiEdit (b, true);
                gCount = true;
            }
            if (i == 6000) d2->event (Dsp::evPanic, 0, 0, 0);
            d2->process (0.0, 0.0, o);
            if (i % 1024 == 0) d2->fillView (v);
        }
        gCount = false;
        check (allocs == 0 && gAllocs.load() == 0, "no allocation in process()");
        check (bankToText (d2->engine().bank) == d2->saveExtra(), "the engine plays the window's pads");
        {
            Bank b = d2->uiBank(); const std::string before = bankToText (b);
            Dsp::setField (b.pads[5], 1 * Dsp::kFields + Dsp::fLevel, 0.2f); d2->uiEdit (b, true);
            const bool un = d2->uiUndo() && d2->saveExtra() == before;
            const bool re = d2->uiRedo() && d2->saveExtra() == bankToText (b);
            check (un && re, "undo and redo of a pad edit");
            for (int i = 0; i < 64; ++i) d2->process (0.0, 0.0, o);
            check (bankToText (d2->engine().bank) == bankToText (b), "the engine follows undo and redo");
            check (! d2->uiLoadText ("not a bank") && d2->uiLoadText (bankToText (factoryBank())) && d2->saveExtra() == bankToText (factoryBank()), "a bank file loads, a foreign one is refused");
        }
        std::printf ("   allocations in process(): %ld (MIDI session in 7.1), %ld (window events, a restored bank)\n", allocs, gAllocs.load());
    }

    // ------------------------------------------------ 5. loop exports are seamless
    {
        int nLoops = 0; double worstJump = 0.0, worstStep = 0.0;
        for (double sr : { 48000.0, 44100.0 })
        {
            e->prepare (sr);
            std::vector<std::pair<std::string, Pad>> loops;
            for (int b = 0; b < kNumBodies; ++b)
                for (int a = 0; a < bodyInfo (b).nActions; ++a)
                    if (isLoop (b, a)) { oneLayer (*e, b, 0, a); loops.push_back ({ std::string (bodyInfo (b).name) + " " + bodyInfo (b).actions[a], e->bank.pads[0] }); }
            const Bank fac = factoryBank();
            for (int pad = 0; pad < kPads; ++pad) if (fac.pads[pad].hasLoop()) loops.push_back ({ fac.pads[pad].name, fac.pads[pad] });
            for (auto& [nm, P] : loops)
            {
                std::vector<float> L, R; render::LoopInfo li;
                const bool ok = render::renderLoop (*e, P, Master(), 4242u, 0.9, 4.0, L, R, &li);
                check (ok && L.size() > (size_t) sr, "loop renders " + nm);
                if (! ok || L.size() < 4) continue;
                // the step across the seam against the steps inside the loop (99.9th percentile)
                std::vector<float> steps; steps.reserve (L.size());
                for (size_t i = 1; i < L.size(); ++i) { steps.push_back (std::abs (L[i] - L[i - 1])); steps.push_back (std::abs (R[i] - R[i - 1])); }
                std::nth_element (steps.begin(), steps.begin() + (long) (steps.size() * 0.999), steps.end());
                const double p999 = steps[(size_t) (steps.size() * 0.999)];
                const double jump = std::max (std::abs (L.front() - L.back()), std::abs (R.front() - R.back()));
                // the change of level across the seam (50 ms either side) against the change across every point inside the loop
                const long n = (long) L.size(), w = (long) (0.05 * sr);
                auto energy = [&] (long from) { double s = 1e-12; for (long i = 0; i < w; ++i) { const long j = ((from + i) % n + n) % n; s += L[(size_t) j] * L[(size_t) j] + R[(size_t) j] * R[(size_t) j]; } return s; };
                auto stepAt = [&] (long p) { return std::abs (10.0 * std::log10 (energy (p - w) / energy (p))); };
                const double seamStep = stepAt (0);
                std::vector<double> inner; for (long p = w; p + w < n; p += (long) (0.005 * sr)) inner.push_back (stepAt (p));
                std::sort (inner.begin(), inner.end());
                const double inner99 = inner.empty() ? 0.0 : inner[(size_t) (inner.size() * 0.99)];
                worstJump = std::max (worstJump, jump / std::max (1e-9, p999)); worstStep = std::max (worstStep, seamStep - inner99);
                check (jump <= p999, "loop seam is no bigger than a step inside the loop " + nm);
                check (seamStep <= inner99 + 1.0, "the level changes no more across the seam than inside the loop " + nm);
                for (float v : L) if (! std::isfinite (v) || std::abs (v) > ceilLin + 1e-6) { check (false, "loop finite and under the ceiling " + nm); break; }
                if (li.period > 0.0) check (std::abs (li.length / sr / li.period - std::round (li.length / sr / li.period)) < 0.01, "loop is a whole number of strokes " + nm);
                ++nLoops;
            }
        }
        std::printf ("5. %d loop exports (every loop action, every factory loop pad, 48 and 44.1 kHz): the seam step is at most %.2f of the 99.9th "
                     "percentile step inside the loop; the level change across it is at most %+.1f dB against the 99th percentile change inside the loop\n", nLoops, worstJump, worstStep);
    }

    // ------------------------------------------------ 6. the stroke rate follows the size
    {
        const double sr = 48000.0;
        auto rateOf = [&] (int kind, double size, double effort)
        {
            Hit h; h.body = bWings; h.kind = kind; h.action = Wings::aHover; h.size = size; h.effort = effort; h.weight = 0.5; h.vel = 1.0;
            auto w = std::make_unique<Wings>(); Rng r (5); Noise nz; nz.seed (7); double len = 0; w->init (h, sr, r, len);
            const long N = (long) (6.0 * sr); double y[4];
            for (long t = 0; t < N; ++t) { if ((t & (kCR - 1)) == 0) w->ctl (r); w->tick (r, nz, y); }
            return w->strokes / 6.0;
        };
        const double dragon = rateOf (0, 0.92, 0.65), dragonMax = rateOf (0, 1.0, 1.0), dragonMin = rateOf (0, 0.8, 0.0);
        const double crow = rateOf (3, 0.32, 0.7), crowLo = rateOf (3, 0.4, 0.0), crowHi = rateOf (3, 0.25, 1.0), bat = rateOf (1, 0.22, 0.7), moth = rateOf (4, 0.1, 0.6);
        check (dragon >= 1.0 && dragon <= 2.0 && dragonMax >= 1.0 && dragonMin <= 2.6, "dragon beats about once or twice a second");
        check (crow >= 4.0 && crow <= 6.0 && crowLo >= 3.5 && crowHi <= 7.0, "crow beats four to six times a second");
        double prev = 1e9; bool mono = true;
        for (double s = 0.0; s <= 1.0001; s += 0.1) { const double r = rateOf (0, s, 0.5); mono &= r < prev; prev = r; }
        check (mono, "stroke rate falls as the size grows");
        std::printf ("6. strokes a second (counted from the model over 6 s): dragon size 92 %.2f (size 80 to 100: %.2f to %.2f), crow size 32 %.2f "
                     "(%.2f to %.2f), bat %.2f, moth %.2f; falls with size: %s\n", dragon, dragonMin, dragonMax, crow, crowLo, crowHi, bat, moth, mono ? "yes" : "NO");
    }

    // ------------------------------------------------ 7. voices: stealing, release actions
    {
        e->prepare (48000.0); e->bank = factoryBank(); e->p = Master(); e->setFormat (0); e->reset();
        int maxActive = 0; bool fin = true; double pk = 0.0;
        // 60 hits of three-layer pads in quick succession
        for (int i = 0; i < 60; ++i)
        {
            e->trigger (i % 2 ? 3 : 15, 1.0, 1000u + (unsigned) i, 0, 200 + i);
            for (int b = 0; b < 15; ++b) { e->block(); for (int j = 0; j < kBlk; ++j) for (int c = 0; c < 2; ++c) { fin &= std::isfinite (e->outBlk[j][c]); pk = std::max (pk, std::abs (e->outBlk[j][c])); } }
            maxActive = std::max (maxActive, e->activeCount());
        }
        check (maxActive <= kMaxActive && fin && pk <= ceilLin + 1e-9, "voice limit holds under a burst");
        // a voice that just started is never stolen: 40 layers at once, every one that started still sounds a block later
        e->reset();
        for (int i = 0; i < 14; ++i) e->trigger (15, 1.0, 50u + (unsigned) i, 0, 300 + i);   // 42 layers, the second and third wait on a Delay
        const int startedNow = e->activeCount();
        e->block();
        int body[kSlots], act[kSlots]; const int nv = e->voiceList (body, act, kSlots);
        check (startedNow <= kMaxActive && nv == startedNow, "a voice that just started is not stolen");
        // the release action: Dragon hover held, then let go, lands
        e->reset(); e->trigger (1, 1.0, 9u, 0, 37);
        for (int b = 0; b < (int) (1.5 * 48000.0) / kBlk; ++b) e->block();
        e->release (37, 0);
        bool landed = false;
        for (int b = 0; b < (int) (3.0 * 48000.0) / kBlk && ! landed; ++b) { e->block(); const int m = e->voiceList (body, act, kSlots); for (int i = 0; i < m; ++i) landed |= body[i] == bWings && act[i] == Wings::aLand; }
        check (landed, "Hover let go lands");
        bool ends = false; for (int b = 0; b < (int) (6.0 * 48000.0) / kBlk && ! ends; ++b) { e->block(); ends = e->activeCount() == 0; }
        check (ends, "the landing ends by itself");
        std::printf ("7. a burst of 60 three-layer hits: at most %d voices sounding (limit %d), peak %.3f; 42 layers at once: %d started, none of them stolen; "
                     "Dragon hover let go: lands %s, then ends %s\n", maxActive, kMaxActive, pk, startedNow, landed ? "yes" : "NO", ends ? "yes" : "NO");
    }

    // ------------------------------------------------ 8. worst-case CPU
    {
        const char* fmtName[3] = { "stereo", "5.1", "7.1" };
        for (double sr : { 48000.0, 96000.0 })
            for (int f : { 0, 2 })
            {
                e->prepare (sr); e->bank = factoryBank(); e->p = Master(); e->setFormat (f); e->reset();
                // the heaviest loops held, 32 layers sounding, every one a pass (the movement delay lines in use)
                Bank& B = e->bank;
                const int heavy[4][3] = { { bWings, 2, Wings::aHover }, { bScales, 2, Scales::aSlither }, { bChitin, 3, Chitin::aSkitter }, { bClaws, 3, Claws::aScramble } };
                for (int p = 0; p < 8; ++p)
                {
                    Pad& P = B.pads[p]; P.n = 4;
                    for (int l = 0; l < 4; ++l) { const auto& h = heavy[(p + l) % 4]; Layer L; L.body = h[0]; L.kind = h[1]; L.action = h[2]; L.defaults(); L.move = 6; L.wet = 1.0f; L.size = 0.9f; L.effort = 1.0f; P.L[l] = L; }
                }
                for (int p = 0; p < 8; ++p) e->trigger (p, 1.0, 77u + (unsigned) p, 0, 36 + p);
                for (int b = 0; b < (int) (0.3 * sr) / kBlk; ++b) e->block();
                const int voices = e->activeCount();
                const double secs = 4.0; const long nb = (long) (secs * sr) / kBlk;
                const auto t0 = std::chrono::steady_clock::now();
                for (long b = 0; b < nb; ++b) e->block();
                const double el = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
                std::printf ("8. worst case: %d layers sounding (held loops, each moving), %s at %.0f kHz: %.1f %% of one core (%.2f x real time)\n",
                             voices, fmtName[f], sr / 1000.0, 100.0 * el / secs, el / secs);
                check (el / secs < 1.0, "worst case runs in real time");
            }
        // one pad of each body, for a typical figure
        e->prepare (48000.0); e->bank = factoryBank(); e->setFormat (0);
        double worst = 0.0; int worstPad = 0;
        for (int pad = 0; pad < kPads; ++pad)
        {
            e->reset(); const auto t0 = std::chrono::steady_clock::now();
            (void) renderEngine (*e, pad, 1.0, 3u, 3.0, 2.0);
            const double el = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 3.0;
            if (el > worst) { worst = el; worstPad = pad; }
        }
        std::printf ("   heaviest single factory pad: %s, %.2f %% of one core at 48 kHz\n", factoryBank().pads[worstPad].name, 100.0 * worst);
    }

    // ------------------------------------------------ 9. the pads as text
    {
        const Bank fac = factoryBank(); Bank b;
        check (bankFromText (bankToText (fac), b) && bankToText (b) == bankToText (fac), "bank text round trip");
        // every field at its ends, a name with separators and UTF-8
        Bank odd = fac;
        odd.pads[3].setName ("Wyrm|coil;one,two \xc3\xa9\xc3\xa9");
        Layer& L = odd.pads[3].L[0]; L.size = 1.0f; L.effort = 0.0f; L.lvl = 1.5f; L.pitch = -12.0f; L.dly = 2000.0f; L.az = -179.5f; L.move = kNumMoves - 1;
        Bank back; const bool ok = bankFromText (bankToText (odd), back);
        check (ok && bankToText (back) == bankToText (odd), "round trip at the ends of every range");
        check (std::string (back.pads[3].name).find_first_of ("|;,") == std::string::npos, "separators never reach a name");
        // the text does not depend on the locale
        const std::string before = bankToText (odd);
        const char* loc = std::setlocale (LC_ALL, "de_DE.UTF-8"); if (! loc) loc = std::setlocale (LC_ALL, "fr_FR.UTF-8");
        const std::string after = bankToText (odd); Bank lb; const bool lok = bankFromText (before, lb);
        std::setlocale (LC_ALL, "C");
        check (before == after && lok && bankToText (lb) == before, "text is the same in any locale");
        // garbage: never crashes, never loads out-of-range values; not our text is refused; a cut text keeps the rest factory
        Bank g; check (! bankFromText ("", g) && ! bankFromText ("forged1;abc", g) && ! bankFromText ("Carrion1;", g), "foreign text refused");
        Rng r (2024); int loaded = 0; bool inRange = true;
        const std::string good = bankToText (fac);
        for (int t = 0; t < 4000; ++t)
        {
            std::string s;
            const int mode = t % 4;
            if (mode == 0) { s = "carrion1;"; const int n = (int) (r.next() * 300); for (int i = 0; i < n; ++i) s += (char) (r.next() * 256); }
            else if (mode == 1) { s = good.substr (0, (size_t) (r.next() * good.size())); }
            else if (mode == 2) { s = good; for (int i = 0; i < 20; ++i) s[(size_t) (r.next() * s.size())] = "0123456789-|;,x \xff"[(int) (r.next() * 17)]; }
            else { s = "carrion1;"; for (int i = 0; i < 6; ++i) { s += "N|"; s += std::to_string ((long long) (r.sym() * 1e12)); s += "|"; for (int k = 0; k < 16; ++k) { if (k) s += ','; s += std::to_string ((long long) (r.sym() * 1e15)); } s += ';'; } }
            Bank x;
            if (bankFromText (s, x))
            {
                ++loaded;
                for (auto& P : x.pads)
                {
                    inRange &= P.n >= 1 && P.n <= kLayers && std::strlen (P.name) <= 40;
                    for (int l = 0; l < P.n; ++l)
                    {
                        const Layer& q = P.L[l]; const auto& B = bodyInfo (q.body);
                        inRange &= q.body >= 0 && q.body < kNumBodies && q.kind >= 0 && q.kind < B.nKinds && q.action >= 0 && q.action < B.nActions;
                        inRange &= q.rel == -1 || (q.loop() && q.rel >= 0 && q.rel < B.nActions && ! isLoop (q.body, q.rel));
                        inRange &= q.move >= 0 && q.move < kNumMoves && q.size >= 0 && q.size <= 1 && q.lvl >= 0 && q.lvl <= 1.5f && q.pitch >= -12 && q.pitch <= 12;
                        inRange &= q.dly >= 0 && q.dly <= 2000 && q.az >= -180 && q.az <= 180 && std::isfinite (q.az);
                    }
                }
            }
        }
        check (inRange, "garbage never loads a value out of range");
        // the Dsp: a restore becomes the window's pads at once, a foreign text keeps the pads
        auto d = std::make_unique<Dsp>(); d->prepare (48000.0); float p[kNumParams]; for (int i = 0; i < kNumParams; ++i) p[i] = kParams[i].def;
        d->loadExtra (bankToText (odd)); d->setParams (p);
        check (d->saveExtra() == bankToText (odd), "the engine takes a restored bank");
        d->loadExtra ("not a bank"); d->setParams (p);
        check (d->saveExtra() == bankToText (odd), "a foreign text keeps the pads");
        std::printf ("9. pads as text: factory round trip exact, ends of every range exact, locale-free; 4000 garbage texts: %d taken (in range: %s), none crashed\n",
                     loaded, inRange ? "yes" : "NO");
    }

    // ------------------------------------------------ 10. export renders
    {
        e->prepare (48000.0); const Bank fac = factoryBank();
        std::vector<float> L1, R1, L2, R2, L3, R3;
        const bool a = render::renderShot (*e, fac.pads[0], Master(), 11u, 0.9, 2.0, 12.0, L1, R1);
        const bool b = render::renderShot (*e, fac.pads[0], Master(), 11u, 0.9, 2.0, 12.0, L2, R2);
        const bool c = render::renderShot (*e, fac.pads[0], Master(), 12u, 0.9, 2.0, 12.0, L3, R3);
        check (a && b && c && L1 == L2 && ! (L1 == L3), "variations: same seed same file, next seed another");
        check (L1.size() > 4800 && std::abs (L1.back()) < 1e-3f, "a shot ends faded");
        // the hover pad, held then let go: the file holds the landing
        std::vector<float> Lh, Rh; render::renderShot (*e, fac.pads[1], Master(), 5u, 0.9, 2.0, 12.0, Lh, Rh);
        check (Lh.size() > (size_t) (3.0 * 48000.0), "a loop pad's shot holds its release action");
        // the ladder: Size moves every layer, five steps, the biggest is the lowest stroke rate
        const Pad p0 = render::ladderPad (fac.pads[1], false, 0), p4 = render::ladderPad (fac.pads[1], false, 4);
        check (p0.L[0].size < fac.pads[1].L[0].size && p4.L[0].size >= fac.pads[1].L[0].size && p4.L[0].size <= 1.0f, "ladder steps");
        check (render::fileName ("Dragon takeoff", render::twoDigits (3)) == "Carrion_DragonTakeoff_03.wav" && render::fileName ("Moth at the lantern", "Loop") == "Carrion_MothAtTheLantern_Loop.wav"
               && render::fileName ("|;,", "Size2") == "Carrion_Pad_Size2.wav", "file names");
        std::printf ("10. export: a Dragon takeoff shot %.2f s, a Dragon hover shot with its landing %.2f s; names like %s\n",
                     L1.size() / 48000.0, Lh.size() / 48000.0, render::fileName (fac.pads[0].name, "03").c_str());
    }

    // ------------------------------------------------ 11. the level from one play to the next
    // Every body, action and kind, six seeds each at Variation 0: how far apart the loudest and the quietest play are.
    // (Where a body is struck picks its modes; without evenShapes() a strike near a node came out up to 18 dB quieter.)
    {
        e->prepare (48000.0); e->p = Master(); e->setFormat (fmtStereo);
        double worst = 0.0; std::string worstName; int n = 0;
        for (int b = 0; b < kNumBodies; ++b)
            for (int a = 0; a < bodyInfo (b).nActions; ++a)
                for (int k = 0; k < bodyInfo (b).nKinds; ++k)
                {
                    oneLayer (*e, b, k, a);
                    double lo = 1e9, hi = -1e9;
                    for (int sd = 0; sd < 6; ++sd)
                    {
                        e->reset();
                        const Buf x = renderEngine (*e, 0, 1.0, 99u + (unsigned) (a * 7 + k) + 1000u * (unsigned) sd, 5.0, 2.0);
                        const double m = mmax (x, 48000.0, 2, -1);
                        lo = std::min (lo, m); hi = std::max (hi, m);
                    }
                    ++n;
                    if (hi - lo > worst) { worst = hi - lo; worstName = std::string (bodyInfo (b).name) + " " + bodyInfo (b).actions[a] + " on " + bodyInfo (b).kinds[k]; }
                }
        check (worst <= 10.0, "no play is more than 10 dB louder than another of the same layer");
        std::printf ("11. the level from play to play (%d layers, 6 seeds each, Variation 0): at most %.1f dB between the loudest and the quietest (%s)\n",
                     n, worst, worstName.c_str());
    }

    // ------------------------------------------------ 12. Weight, Smash and Punch (0.6.0)
    // Weight adds low end under every pad without a jump in level; all three at full stay finite and under -1 dBTP in 7.1.
    {
        auto lowShare = [] (const Buf& x, double fs)
        {
            Biq a, b; a.lp (fs, 120, 0.707); b.lp (fs, 120, 0.707); double lo = 0, all = 0;
            for (long i = 0; i < frames (x); ++i) { const double m = 0.5 * (at (x, i, 0) + at (x, i, 1)); const double l = b.run (a.run (m)); lo += l * l; all += m * m; }
            return 10 * std::log10 (lo / (all + 1e-30) + 1e-30);
        };
        const Bank fac = factoryBank();
        double addLow = 0, worstJump = 0, worstTp = 0; bool finite = true;
        for (int pad = 0; pad < kPads; ++pad)
        {
            double lv[2], lw[2];
            for (int k = 0; k < 2; ++k)
            {
                e->prepare (48000.0); e->bank = fac; Master m; m.weight = k ? 0.5 : 0.0; m.smash = 0; m.punch = 0;
                e->p = m; e->setFormat (fmtStereo); e->reset();
                const Buf x = renderEngine (*e, pad, 0.9, 77u + (unsigned) pad, 5.0);
                lv[k] = mmax (x, 48000.0, 2, -1); lw[k] = lowShare (x, 48000.0);
            }
            addLow += (lw[1] - lw[0]) / kPads; worstJump = std::max (worstJump, lv[1] - lv[0]);
            e->prepare (48000.0); e->bank = fac; Master m; m.weight = 1; m.smash = 1; m.punch = 1; m.vol = 1.5; m.drive = 1;
            e->p = m; e->setFormat (fmt71); e->reset();
            const Buf x = renderEngine (*e, pad, 1.0, 5u + (unsigned) pad, 5.0);
            for (float v : x) if (! std::isfinite (v)) finite = false;
            for (int c = 0; c < 8; ++c) worstTp = std::max (worstTp, truePeak (x, c));
        }
        check (addLow >= 2.5, "Weight at 50 % adds low end (on average)");
        check (worstJump <= 4.0, "Weight at 50 % does not jump any pad's level by more than 4 LU");
        check (finite, "Weight, Smash and Punch at full: finite");
        check (worstTp <= std::pow (10.0, -1.0 / 20.0) * 1.0001, "Weight, Smash and Punch at full, Volume at full: under -1 dBTP");
        std::printf ("12. Weight at 50 %%: %.1f dB more under 120 Hz on average, at most %.1f LU louder; everything at full in 7.1: worst true peak %.2f dBTP%s\n",
                     addLow, worstJump, 20 * std::log10 (worstTp + 1e-12), finite ? "" : " (NOT FINITE)");
    }

    std::printf ("%s: %d checks, %d failed\n", fails ? "FAILED" : "ALL PASS", checks, fails);
    return fails ? 1 : 0;
}
