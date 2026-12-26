// Cabal effects. Usage: fx_test [part ...]   parts: dials eq comp delay reverb clicks grid cost quality   (none = all); clips <folder> writes WAV files.
#include <functional>
#include "CabalFx.h"
#include <chrono>
#include <cstdio>
#include <random>
#include <string>
static thread_local bool gWatch = false; static thread_local int gAllocs = 0;
void* operator new (std::size_t n) { if (gWatch) ++gAllocs; if (void* p = std::malloc (n ? n : 1)) return p; throw std::bad_alloc(); }
void operator delete (void* p) noexcept { std::free (p); } void operator delete (void* p, std::size_t) noexcept { std::free (p); }
using namespace cnc; using Buf = std::vector<std::vector<float>>;
static int tNotchT();
static int fails = 0; static bool check (bool ok, const char* f, double a = 0, double b = 0, double c = 0) { if (! ok) { ++fails; std::printf ("  FAIL "); std::printf (f, a, b, c); std::printf ("\n"); } return ok; }
static const char* const nm[kFx] = { "Drive", "Chorus", "Transient", "EQ", "Compressor", "Tape stop", "Delay", "Grain", "Afterimage", "Reverb" };
struct Rig
{
    Effects fx; std::unique_ptr<State> st { new State }; std::vector<float> h; double sr, bpm = 120, ppq = 0; bool play = true; const Buf* key = nullptr; int keyLayer = 0; int block = 32;
    explicit Rig (double s) : sr (s) { fx.seed (7); fx.prepare (s); clear(); }
    void clear() { st->reset(); for (int i = 0; i < kFx; ++i) st->fxOrder[(size_t) i] = (std::uint8_t) i; st->fxSendAt = { 10, 10 }; st->fxReturnAt = { 10, 10 }; st->fxSolo = -1; st->fxBypass = false; h.resize (kNumParams); for (int i = 0; i < kNumParams; ++i) h[(size_t) i] = control (i).def; fx.reset(); ppq = 0; }
    void on (int f, bool v = true) { h[(size_t) fxOn (f)] = v; } void set (int f, int d, float v) { h[(size_t) fxP (f, d)] = v; } void opt (int f, int k, float v) { st->set (fxS (f, vA + k), v); } void lane (int f, int l) { st->set (fxS (f, vLane), (float) l); }
    void mix (int f, float v) { set (f, kFxDials[f] - 1, v); }
    void go (Buf& x, int from, int n) { float* c[8] = {}; const float *kl[8] = {}, *kr[8] = {}; for (int k = 0; k < (int) x.size(); ++k) c[k] = x[(size_t) k].data() + from; if (key) { kl[keyLayer] = (*key)[0].data() + from; kr[keyLayer] = (*key)[1].data() + from; } fx.process (c, (int) x.size(), kl, kr, *st, h.data(), bpm, ppq, n); if (play) ppq += n * bpm / 60 / sr; }
    void all (Buf& x) { const int N = (int) x[0].size(); for (int i = 0; i < N; i += block) go (x, i, std::min (block, N - i)); }
};
static Buf make (int ch, int n) { return Buf ((size_t) ch, std::vector<float> ((size_t) n, 0.0f)); }
static double peak (const Buf& x, int a = 0, int b = -1) { double p = 0; if (b < 0) b = (int) x[0].size(); for (auto& c : x) for (int i = a; i < b; ++i) { const double v = std::abs (c[(size_t) i]); if (! (v <= p)) p = std::isfinite (v) ? v : 1e30; } return p; }
static double rms (const std::vector<float>& x, int a, int b) { double e = 0; for (int i = a; i < b; ++i) e += (double) x[(size_t) i] * x[(size_t) i]; return std::sqrt (e / std::max (1, b - a)); }
static double dB (double v) { return 20 * std::log10 (std::max (v, 1e-12)); }
static double clockMs() { return std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now().time_since_epoch()).count(); }
static void busySound (Buf& x, double sr, int len) { std::mt19937 r (3); std::uniform_real_distribution<float> u (-1, 1); for (size_t c = 0; c < x.size(); ++c) { double p = 0; for (int i = 0; i < len; ++i) { p += (110.0 + 7 * c) / sr; p -= std::floor (p); const float e = std::exp (-(float) std::fmod (i / sr, 0.125) * 20); x[c][(size_t) i] = (float) ((2 * p - 1) * 0.2 + u (r) * 0.25 * e); } } }

static void dials()
{
    const double rates[4] = { 44100, 48000, 88200, 96000 }; double worst[kFx] = {}; int runs = 0;
    for (double sr : rates)
    {
        Rig R (sr); const int n = (int) (0.42 * sr); Buf in = make (2, n), in8 = make (8, n); busySound (in, sr, n * 2 / 3); busySound (in8, sr, n * 2 / 3);
        auto once = [&] (int f, const char* what, double v, bool wide) { Buf x = wide ? in8 : in; R.all (x); ++runs; const double p = peak (x); worst[f] = std::max (worst[f], p); char t[160]; std::snprintf (t, sizeof t, "%s: %s = %g at %g Hz peaks at %%.1f dBFS", nm[f], what, v, sr); check (p <= 16.0, t, dB (p)); };
        for (int f = 0; f < kFx; ++f)
        {
            for (int d = 0; d < kFxDials[f]; ++d) for (int k = 0; k < 3; ++k) { const auto& c = control (fxP (f, d)); const float v = k == 0 ? c.lo : k == 2 ? c.hi : warp (0.5f, c.lo, c.hi, c.skewCentre); R.clear(); R.on (f); if (f != xDrive) R.mix (f, 100); if (f == xTape) R.opt (f, 0, 1); if (f == xEq && d < 24 && d % 3 != 1) R.set (f, d / 3 * 3 + 1, 12); R.set (f, d, v); once (f, c.id, v, k == 2); }
            static const int top[kFx][3] = { { 9, 2, 1 }, { 2, 0, 0 }, { 3, 0, 5 }, { 2, 8, 0 }, { 8, 0, 0 }, { 1, 3, 32 }, { 3, 1, 1 }, { 1, 0, 0 }, { 1, 0, 0 }, { 4, 0, 0 } };
            for (int o = 0; o < 3; ++o) for (int v = 0; v <= top[f][o]; ++v) { R.clear(); R.on (f); R.mix (f, 100); R.opt (f, o, (float) v); if (f == xTransient) { R.set (f, 0, 15); R.set (f, 1, 15); } if (f == xDrive) { R.set (f, 0, 40); R.set (f, 1, 60); } once (f, o == 0 ? "vA" : o == 1 ? "vB" : "vC", v, v & 1); }
            if (f == xEq) for (int t = 0; t < 6; ++t) for (int c = 0; c < 3; ++c) { R.clear(); R.on (f); for (int b = 0; b < 8; ++b) { R.st->set (sEqType + b, (float) t); R.st->set (sEqType + 8 + b, (float) c); R.set (f, b * 3 + 1, b & 1 ? 18.0f : -18.0f); R.set (f, b * 3 + 2, b & 2 ? 20.0f : 0.1f); } once (f, "type and channel", t * 10 + c, c & 1); }
        }
        // everything at once, at random
        std::mt19937 r (11); for (int k = 0; k < 40; ++k) { R.clear(); for (int f = 0; f < kFx; ++f) { R.on (f, r() % 3 != 0); R.lane (f, (int) (r() % 3)); for (int d = 0; d < kFxDials[f]; ++d) { const auto& c = control (fxP (f, d)); R.set (f, d, warp ((float) (r() % 1001) / 1000.0f, c.lo, c.hi, c.skewCentre)); } R.opt (f, 0, (float) (r() % 9)); R.opt (f, 1, (float) (r() % 3)); R.opt (f, 2, (float) (r() % 2)); } for (int b = 0; b < 8; ++b) if (r() % 2) R.set (xEq, b * 3 + 1, 0); R.h[(size_t) pSendA] = -6; R.h[(size_t) pSendB] = -6; for (int i = 9; i > 0; --i) std::swap (R.st->fxOrder[(size_t) i], R.st->fxOrder[r() % (unsigned) (i + 1)]); Buf x = k & 1 ? in8 : in; R.all (x); ++runs; const double p = peak (x); check (std::isfinite (p) && p < 1000, "a random chain (%g) at %g Hz peaks at %.1f dBFS", k, sr, dB (p)); }
        // broken input
        for (int f = 0; f < kFx; ++f) { R.clear(); R.on (f); Buf x = in; x[0][500] = NAN; x[1][700] = INFINITY; x[0][900] = 1e30f; R.all (x); check (peak (x) < 1000, "broken samples into effect %g: %g", f, peak (x)); }
    }
    std::printf ("dials: %d runs, loudest single-effect peak (input peaks near -7 dBFS):", runs); for (int f = 0; f < kFx; ++f) std::printf (" %s %.1f", nm[f], dB (worst[f])); std::printf ("\n");
}

static void eqTest()
{
    double worst = 0, at = 0, odd = 0; int wt = 0; double worstCurve = 0;
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        Rig R (sr); const int n = 65536;
        for (int t = 0; t < 6; ++t) for (float f : { 40.0f, 400.0f, 3000.0f, 9000.0f, 15000.0f }) for (float g : { -15.0f, 6.0f, 18.0f }) for (float q : { 0.4f, 1.0f, 5.0f })
        {
            if (t == tNotchT() && g != 6.0f) continue;
            R.clear(); R.on (xEq); for (int b = 0; b < 8; ++b) { R.st->set (sEqType + b, 2); } R.st->set (sEqType + 3, (float) t); R.set (xEq, 9, f); R.set (xEq, 10, g); R.set (xEq, 11, q); Buf x = make (2, n); x[0][0] = x[1][0] = 1; R.all (x);
            for (double hz = 30; hz < std::min (20000.0, sr * 0.45); hz *= 1.3)
            {
                double re = 0, im = 0; const double w = 2 * fx::kPi * hz / sr; double cr = 1, ci = 0; const double k = std::cos (w), s = std::sin (w); for (int i = 0; i < n; ++i) { re += x[0][(size_t) i] * cr; im -= x[0][(size_t) i] * ci; const double z = cr * k - ci * s; ci = ci * k + cr * s; cr = z; }
                const double got = 10 * std::log10 (re * re + im * im + 1e-20);
                // the analogue formula, written out again here
                const double u = hz / f, A = std::pow (10.0, g / 40.0), Q = q; auto H = [&] (double b2, double b1, double b0, double a2, double a1, double a0) { const double nr = b0 - b2 * u * u, ni = b1 * u, dr = a0 - a2 * u * u, di = a1 * u; return 10 * std::log10 ((nr * nr + ni * ni + 1e-20) / (dr * dr + di * di)); };
                double want = 0; const double S = Q * 0.70710678, rA = std::sqrt (A);
                if (t == 2) want = H (1, A / Q, 1, 1, 1 / (A * Q), 1); else if (t == 3) want = H (1, 0, 1, 1, 1 / Q, 1); else if (t == 1) want = H (A, A * rA / S, A * A, A, rA / S, 1); else if (t == 4) want = H (A * A, A * rA / S, A, 1, rA / S, A);
                else { const int o = Effects::eqSlope (g) / 6; if (o & 1) want += t == 0 ? H (0, 1, 0, 0, 1, 1) : H (0, 0, 1, 0, 1, 1); for (int i = 0; i < o / 2; ++i) { double z = 0.5 / std::cos (fx::kPi * ((o & 1) ? (i + 1.0) / o : (i + 0.5) / o)); if (i == o / 2 - 1) z *= Q; want += t == 0 ? H (1, 0, 0, 1, 1 / z, 1) : H (0, 0, 1, 1, 1 / z, 1); } }
                float hzf = (float) hz, c = 0; Effects::eqResponse (*R.st, R.h.data(), -1, 0, sr, &hzf, &c, 1); if (want > -40) worstCurve = std::max (worstCurve, std::abs (c - got));
                if (want < -40 || hz > 16000) continue; const double e = std::abs (got - want); if (t == 3 && want < -12) continue; if ((t == 1 || t == 4) && q > 2 && f > 0.15 * sr) { odd = std::max (odd, e); continue; } if (e > worst) { worst = e; at = hz; wt = t; } char m[140]; std::snprintf (m, sizeof m, "EQ type %d f %g g %g q %g at %.0f Hz, sr %g: got %%.2f want %%.2f", t, f, g, q, hz, sr); check (e < 1.0, m, got, want);
            }
        }
    }
    std::printf ("eq: worst distance from the analogue curve %.2f dB (type %d at %.0f Hz, up to 16 kHz, down to -40 dB); shelves with Q 5 above 0.15 of the sample rate, left out of that: %.2f dB; the drawn curve and the sound differ by %.3f dB\n", worst, wt, at, odd, worstCurve);
}

static void compTest()
{
    const double sr = 48000; Rig R (sr); double worst = 0;
    for (float ratio : { 1.0f, 2.0f, 4.0f, 20.0f }) for (float knee : { 0.0f, 12.0f }) for (float hz : { 60.0f, 1000.0f }) for (int lv = -40; lv <= 0; lv += 5)
    { R.clear(); R.on (xComp); R.set (xComp, 0, -20); R.set (xComp, 1, ratio); R.set (xComp, 2, knee); R.set (xComp, 3, 5); R.set (xComp, 4, 200); const int n = 38400; Buf x = make (2, n); for (int i = 0; i < n; ++i) x[0][(size_t) i] = x[1][(size_t) i] = (float) (std::pow (10.0, lv / 20.0) * std::sin (2 * fx::kPi * hz * i / sr)); R.all (x); double p = 0; for (int i = n - 4800; i < n; ++i) p = std::max (p, (double) std::abs (x[0][(size_t) i])); const double want = Effects::compOut ((float) lv, -20, ratio, knee, 0), e = std::abs (dB (p) - want); worst = std::max (worst, e); check (e < 0.5, "comp in %g ratio %g: off by %.2f dB", lv, ratio, e); }
    double wa = 0, wr = 0;
    for (float a : { 1.0f, 12.0f, 100.0f }) for (float r : { 50.0f, 140.0f, 1000.0f })
    {
        R.clear(); R.on (xComp); R.set (xComp, 0, -30); R.set (xComp, 1, 4); R.set (xComp, 2, 0); R.set (xComp, 3, a); R.set (xComp, 4, r); const int n1 = 48000, n = n1 + 144000; Buf x = make (2, n); std::vector<float> in ((size_t) n); for (int i = 0; i < n; ++i) in[(size_t) i] = x[0][(size_t) i] = x[1][(size_t) i] = (float) ((i >= 9600 && i < n1 ? 0.8 : 0.01) * ((i / 6) & 1 ? 1 : -1)); R.all (x);
        const double full = -(dB (0.01) - 0) * 0 + 0.75 * (dB (0.8) + 30); auto red = [&] (int i) { return dB (std::abs (in[(size_t) i])) - dB (std::abs (x[0][(size_t) i])); }; int ta = 0; while (red (9600 + ta) < full * 0.632) ++ta; int tr = 0; const double r0 = red (n1 - 1); while (red (n1 + tr) > r0 * 0.368 && tr < 143000) ++tr;
        const double ea = ta / sr * 1000, er = tr / sr * 1000; wa = std::max (wa, std::abs (ea / a - 1)); wr = std::max (wr, std::abs (er - r)); check (std::abs (ea - a) < 0.1 * a + 0.1, "attack %g ms measures %.2f", a, ea); check (er - r > -0.05 * r && er - r < 12 + 0.05 * r, "release %g ms measures %.1f", r, er);
    }
    // keyed by layer 3: the sound itself is steady
    R.clear(); R.on (xComp); R.set (xComp, 0, -40); R.set (xComp, 1, 10); R.opt (xComp, 0, 3); Buf k = make (2, 48000), x = make (2, 48000); for (int i = 0; i < 48000; ++i) { x[0][(size_t) i] = x[1][(size_t) i] = 0.1f; if (i > 24000) k[0][(size_t) i] = k[1][(size_t) i] = 0.5f * (float) std::sin (i * 0.1); } R.key = &k; R.keyLayer = 2; R.all (x); check (std::abs (x[0][23000] - 0.1f) < 1e-4 && x[0][47000] < 0.03f, "keyed compressor: %g then %g", x[0][23000], x[0][47000]); R.key = nullptr;
    // three bands: flat when nothing is asked of them, each band by itself, the mix in phase, and nothing wild at the extremes
    {
        auto run = [&] (double hz, double lv, std::function<void (Rig&)> more) { R.clear(); R.on (xComp); R.set (xComp, 0, 0); R.set (xComp, 1, 1); R.opt (xComp, 1, 1); more (R); const int n = 48000; Buf x = make (2, n); for (int i = 0; i < n; ++i) x[0][(size_t) i] = x[1][(size_t) i] = (float) (std::pow (10.0, lv / 20.0) * std::sin (2 * fx::kPi * hz * i / sr)); R.all (x); double e = 0; for (int i = n - 24000; i < n; ++i) e += (double) x[0][(size_t) i] * x[0][(size_t) i]; return 10 * std::log10 (2 * e / 24000 + 1e-20) - lv; };
        double flat = 0; for (double hz : { 30.0, 60.0, 150.0, 400.0, 1000.0, 2500.0, 6000.0, 15000.0 }) flat = std::max (flat, std::abs (run (hz, -18, [] (Rig&) {}))); check (flat < 0.15, "three bands untouched: off flat by %.2f dB", flat);
        const double lo = run (40, -18, [] (Rig& r) { r.set (xComp, 11, -24); }), hi = run (8000, -18, [] (Rig& r) { r.set (xComp, 11, -24); }); check (lo < -22 && std::abs (hi) < 0.15, "low level -24: 40 Hz %.2f, 8 kHz %.2f", lo, hi);
        auto squash = [] (Rig& r) { r.set (xComp, 0, -10); r.set (xComp, 1, 8); r.set (xComp, 2, 0); r.set (xComp, 9, -30); };
        const double cl = run (50, -16, squash), ch_ = run (6000, -16, squash); check (cl < -15 && std::abs (ch_) < 0.15, "low threshold -30: 50 Hz %.2f, 6 kHz %.2f", cl, ch_);
        const double dry = run (50, -16, [&] (Rig& r) { squash (r); r.set (xComp, 18, 0); r.set (xComp, 13, 24); }); check (std::abs (dry) < 0.15, "three bands at mix 0: %.2f dB", dry);
        const double dr = run (1000, -30, [] (Rig& r) { r.set (xComp, 13, 24); }); check (dr > 12 && dr < 21, "mid drive 24 dB on a quiet tone: %.2f dB", dr);
        for (double rate : { 44100.0, 96000.0 })
        {
            Rig Q (rate); Q.on (xComp); Q.opt (xComp, 1, 1); Q.set (xComp, 0, -60); Q.set (xComp, 1, 20); Q.set (xComp, 3, 0.1f); Q.set (xComp, 4, 5); for (int d : { 10, 13, 16 }) Q.set (xComp, d, 30); for (int d : { 11, 14, 17 }) Q.set (xComp, d, 12); Q.set (xComp, 7, 800); Q.set (xComp, 8, 800);
            std::mt19937 q (7); Buf x = make (8, 24000); for (auto& c : x) for (auto& v : c) v = (float) ((int) (q() % 2001) - 1000) / 500.0f; Q.all (x); float pk = 0; bool fin = true; for (auto& c : x) for (float v : c) { fin = fin && std::isfinite (v); pk = std::max (pk, std::abs (v)); } check (fin && pk < 40.0f, "three bands, everything up at %.0f Hz: peak %g", rate, pk);
        }
    }

    std::printf ("comp: static curve within %.2f dB; attack within %.0f %%, release at most %.1f ms late (the 8 ms hold); keyed by a layer works\n", worst, wa * 100, wr);
}

static void delayTest()
{
    int bad = 0, n = 0; double loud = 0;
    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0 })
    {
        Rig R (sr); auto echo = [&] (float beats, bool freeT, double bpm, int line, int kind) { R.clear(); R.bpm = bpm; R.on (xDelay); R.mix (xDelay, 100); R.opt (xDelay, 0, (float) kind); R.opt (xDelay, 1, freeT); R.set (xDelay, 1, 0); R.set (xDelay, line * 3, beats); R.set (xDelay, line * 3 + 1, 100); R.set (xDelay, 12, 50); const double want = Effects::delayMs (beats, freeT, bpm) * 0.001 * sr; const int len = (int) (want * 2.2) + 400; Buf x = make (2, len); x[0][100] = x[1][100] = 0.5f; R.all (x); int best = 0; for (int i = 101; i < 100 + (int) (want * 1.5); ++i) if (std::abs (x[0][(size_t) i]) > std::abs (x[0][(size_t) best])) best = i; int second = 100 + (int) (want * 1.5); for (int i = second; i < len; ++i) if (std::abs (x[0][(size_t) i]) > std::abs (x[0][(size_t) second])) second = i; ++n; const bool ok = std::abs (best - 100 - want) <= 1.0 && std::abs (second - 100 - 2 * want) <= 2.0; if (! ok) ++bad; check (ok, "delay %g beats: %g samples, want %.1f", beats, best - 100, want); };
        for (int l = 0; l < 4; ++l) { echo (1, false, 120, l, 0); echo (0.0625f, false, 97, l, 0); echo (0.75f, false, 133.3, l, 0); } echo (8, false, 120, 0, 0); echo (1, true, 90, 0, 0); echo (0.0625f, true, 90, 0, 0); echo (8, true, 90, 0, 0);
        for (int kind = 0; kind < 4; ++kind) for (int pp = 0; pp < 2; ++pp) { R.clear(); R.bpm = 120; R.on (xDelay); R.mix (xDelay, 100); for (int l = 0; l < 4; ++l) { R.set (xDelay, l * 3 + 1, 100); R.set (xDelay, l * 3, 0.25f + 0.2f * (float) l); } R.set (xDelay, 12, 110); R.opt (xDelay, 0, (float) kind); R.opt (xDelay, 2, (float) pp); if (sr > 50000) continue; const int len = (int) (20 * sr); Buf x = make (2, len); busySound (x, sr, (int) sr); R.block = 32; R.all (x); const double p = peak (x), late = peak (x, len - (int) sr); double dc = 0; for (int i = len - (int) sr; i < len; ++i) dc += x[0][(size_t) i]; dc /= sr; loud = std::max (loud, p); check (p < 8 && std::abs (dc) < 0.02, "110 %% for 20 s, kind %g: peak %.2f, dc %.4f", kind, p, dc); if (sr == 48000 && pp == 0) std::printf ("  110 %% feedback, kind %d, four lines: peak %.1f dBFS, after 20 s still %.1f dBFS, DC %.5f\n", kind, dB (p), dB (late), dc); }
    }
    Rig R (48000); R.on (xDelay); R.mix (xDelay, 100); R.set (xDelay, 1, 100); R.opt (xDelay, 2, 1); R.set (xDelay, 12, 80); Buf x = make (2, 48000 * 3); x[0][0] = 0.5f; R.all (x); auto lr = [&] (int beat) { return dB (std::abs (x[0][(size_t) (beat * 24000)])) - dB (std::abs (x[1][(size_t) (beat * 24000)])); }; check (lr (1) > 40 && lr (2) < -40 && lr (3) > 40, "ping-pong sides %g %g %g", lr (1), lr (2), lr (3));
    std::printf ("delay: %d of %d times exact to the sample (synced and free, four rates); loudest at 110 %%: %.1f dBFS; ping-pong alternates\n", n - bad, n, dB (loud));
}

static void reverbTest()
{
    static const char* const kn[5] = { "hall", "room", "plate", "cave", "spring" }; double worst = 0;
    for (double sr : { 48000.0, 96000.0 })
    {
        Rig R (sr);
        for (int kind = 0; kind < 5; ++kind) for (float dec : { 0.5f, 2.5f, 8.0f }) for (float size : { 6.0f, 25.0f, 70.0f })
        {
            if (sr > 50000 && (size != 25 || dec > 3)) continue;
            R.clear(); R.on (xReverb); R.mix (xReverb, 100); R.opt (xReverb, 0, (float) kind); R.set (xReverb, 0, size); R.set (xReverb, 1, dec); R.set (xReverb, 5, -60); const int burst = (int) (0.3 * sr), n = burst + (int) (std::max (1.0, 0.9 * dec) * sr); Buf x = make (2, n); std::mt19937 r (5); std::uniform_real_distribution<float> u (-0.3f, 0.3f); for (int i = 0; i < burst; ++i) { x[0][(size_t) i] = u (r); x[1][(size_t) i] = u (r); } R.all (x);
            // 800 Hz band, two poles twice, then the slope of the backward sum between -5 and -35 dB
            fx::SvfC a, b; a.set (sr, 1130); b.set (sr, 565); std::vector<double> e ((size_t) n); for (int c = 0; c < 2; ++c) { fx::Svf f1, f2, f3, f4; for (int i = 0; i < n; ++i) { const double v = f4.hp (b, f3.hp (b, f2.lp (a, f1.lp (a, x[(size_t) c][(size_t) i])))); e[(size_t) i] += v * v; } } 
            const int s0 = burst + (int) (0.02 * sr + size / 343 * sr); const double tail = 0; double sum = tail; for (int i = n - 1; i >= 0; --i) { sum += e[(size_t) i]; e[(size_t) i] = sum; } 
            // the part of the tail that was cut off at the end, from the slope itself
            double T = dec; for (int it = 0; it < 6; ++it) { const double miss = e[(size_t) (n - 1)] * 0 + e[(size_t) s0] * std::pow (10.0, -6.0 * (n - s0) / sr / T); auto lv = [&] (int i) { return 10 * std::log10 (e[(size_t) i] + miss); }; int i1 = s0, i2; while (i1 < n - 1 && lv (i1) > lv (s0) - 5) ++i1; i2 = i1; const double down = 30; while (i2 < n - 1 && lv (i2) > lv (s0) - 5 - down) ++i2; T = 60.0 * (i2 - i1) / sr / std::max (1e-9, lv (i1) - lv (i2)); }
            const double want8 = Effects::reverbDecay (800, dec, 1.2f, 0.5f, size), err = T / want8 - 1; worst = std::max (worst, std::abs (err)); char m[120]; std::snprintf (m, sizeof m, "%s, %g m, drawn %%.2f s measures %%.2f s", kn[kind], size); check (std::abs (err) < 0.3, m, want8, T); if (size == 25 && dec == 2.5f && sr == 48000) std::printf ("  %s: level of the wet sound against the dry %.1f dB\n", kn[kind], dB (rms (x[0], burst / 2, burst)) - dB (0.3 / std::sqrt (3.0)));
        }
    }
    // Low and High against the curve the window draws
    double wc = 0; Rig R (48000); for (int kind = 0; kind < 5; ++kind) for (double hz : { 70.0, 3000.0, 9000.0 })
    {
        if (kind == cnc::room::spring && hz > 4000) continue;
        R.clear(); R.on (xReverb); R.mix (xReverb, 100); R.opt (xReverb, 0, (float) kind); R.set (xReverb, 1, 2); R.set (xReverb, 3, 2); R.set (xReverb, 4, 0.4f); R.set (xReverb, 5, -60); const int burst = 24000, n = 48000 * 4; Buf x = make (2, n); std::mt19937 r (6); std::uniform_real_distribution<float> u (-0.3f, 0.3f); for (int i = 0; i < burst; ++i) { x[0][(size_t) i] = u (r); x[1][(size_t) i] = u (r); } R.all (x);
        fx::SvfC a, b; a.set (48000, hz * 1.2); b.set (48000, hz / 1.2); std::vector<double> e ((size_t) n); for (int c = 0; c < 2; ++c) { fx::Svf f[6]; for (int i = 0; i < n; ++i) { double v = x[(size_t) c][(size_t) i]; for (int k = 0; k < 3; ++k) v = f[k + 3].hp (b, f[k].lp (a, v)); e[(size_t) i] += v * v; } } double sum = 0; for (int i = n - 1; i >= 0; --i) { sum += e[(size_t) i]; e[(size_t) i] = sum; }
        const int s0 = burst + 4800; int i1 = s0, i2; auto lv = [&] (int i) { return 10 * std::log10 (e[(size_t) i] / e[(size_t) s0] + 1e-12); }; while (lv (i1) > -3) ++i1; i2 = i1; while (i2 < n - 1 && lv (i2) > -23) ++i2; const double T = 3.0 * (i2 - i1) / 48000, want = Effects::reverbDecay ((float) hz, 2, 2, 0.4f, 25), err = std::abs (T / want - 1); wc = std::max (wc, err); if (err > 0.25) { char m[100]; std::snprintf (m, sizeof m, "%s at %.0f Hz decays in %%.2f s, drawn %%.2f", kn[kind], hz); check (false, m, T, want); }
    }
    std::printf ("reverb: Low x2 and High x0.4 at 70 Hz, 3 kHz, 9 kHz within %.0f %% of the drawn curve\n", wc * 100);
    std::printf ("reverb: decay time at 800 Hz within %.1f %% of the drawn curve (5 kinds, 0.5 to 8 s, 6 to 70 m, 48 and 96 kHz)\n", worst * 100);
}

// the largest bend of the wave (second difference) shows a click that the wave's own slope hides
static double bendOf (const Buf& x, int a, int b) { double p = 0; for (auto& c : x) for (int i = std::max (2, a); i < b; ++i) p = std::max (p, (double) std::abs (c[(size_t) i] - 2 * c[(size_t) i - 1] + c[(size_t) i - 2])); return p; }
static void clicksTest()
{
    const double sr = 48000; double worst = 0; int wi = 0, events = 0; std::string which;
    auto tone = [&] (Buf& x) { for (size_t c = 0; c < x.size(); ++c) for (size_t i = 0; i < x[c].size(); ++i) x[c][i] = std::min (1.0f, (float) i / 4800) * (float) (0.12 * std::sin (2 * fx::kPi * 110 * i / sr + c) + 0.08 * std::sin (2 * fx::kPi * 277 * i / sr)); };
    auto trial = [&] (const char* what, int surround, auto setup, auto change) { Rig R (sr); R.fx.seed (5); setup (R); const int n = 96000; Buf x = make (surround ? 8 : 2, n); tone (x); int at = 48000; for (int i = 0; i < n; i += 32) { if (i >= at) change (R, (i - at) / 32); R.go (x, i, 32); } const double before = bendOf (x, 24000, 47990), after = bendOf (x, 47990, n), r = after / std::max (before, 1e-4); ++events; if (r > worst) { worst = r; which = what; } char t[160]; std::snprintf (t, sizeof t, "%s: bend %%.5f against %%.5f before (x %%.1f)", what); if (r > 3 && after > 0.004) {     // under 0.004 (-48 dBFS) nothing sharp is left
            check (false, t, after, before, r); if (std::getenv ("FXDEBUG")) { int shown = 0; for (int i = 47990; i < n && shown < 6; ++i) for (size_t c = 0; c < x.size(); ++c) { const double b = std::abs (x[c][(size_t) i] - 2 * x[c][(size_t) i - 1] + x[c][(size_t) i - 2]); if (b > after * 0.5) { std::printf ("     channel %d, block %d + %d: %.4f\n", (int) c, (i - at) / 32, (i - at) % 32, b); ++shown; break; } } } } };
    char w[100];
    for (int f = 0; f < kFx; ++f) for (int s = 0; s < 2; ++s)
    {
        if (f == xTape) continue;
        std::snprintf (w, sizeof w, "%s on, ch %d", nm[f], s ? 8 : 2); trial (w, s, [&] (Rig&) {}, [&] (Rig& R, int k) { if (! k) { R.on (f); if (f == xEq) R.set (f, 10, 12); } }); std::snprintf (w, sizeof w, "%s off, ch %d", nm[f], s ? 8 : 2); trial (w, s, [&] (Rig& R) { R.on (f); if (f == xEq) R.set (f, 10, 12); }, [&] (Rig& R, int k) { if (! k) R.on (f, false); });
        if (s) continue;
        for (int d = 0; d < kFxDials[f]; ++d) { if (f == xEq && d >= 6 && d < 24) continue; for (int up = 0; up < 2; ++up) { const auto& c = control (fxP (f, d)); std::snprintf (w, sizeof w, "%s jumps to %g", c.id, up ? c.hi : c.lo); const bool level = std::strstr (c.id, "_out") || std::strstr (c.id, "_gain") || std::strstr (c.id, "_amt") || std::strstr (c.id, "trans_"); if (level && up) continue; if (f == xDrive && d == 1) continue; trial (w, 0, [&] (Rig& R) { R.on (f); if (f != xDrive) R.mix (f, 60); if (f == xDelay) { R.set (f, 4, 60); } }, [&] (Rig& R, int k) { if (! k) R.set (f, d, up ? c.hi : c.lo); }); } }
    }
    for (int f = 0; f < kFx; ++f) { static const int top[kFx] = { 9, 2, 3, 2, 1, 0, 3, 1, 1, 4 }; if (f == xDrive) continue; for (int v = 1; v <= top[f]; ++v) { if (f == xDelay && v == 3) continue; /* Crushed: its steps are the sound */ std::snprintf (w, sizeof w, "%s vA to %d", nm[f], v); trial (w, 0, [&] (Rig& R) { R.on (f); }, [&] (Rig& R, int k) { if (! k) R.opt (f, 0, (float) v); }); } }
    std::snprintf (w, sizeof w, "Delay ping-pong"); trial (w, 0, [&] (Rig& R) { R.on (xDelay); }, [&] (Rig& R, int k) { if (! k) R.opt (xDelay, 2, 1); }); trial ("Delay free time", 0, [&] (Rig& R) { R.on (xDelay); }, [&] (Rig& R, int k) { if (! k) { R.opt (xDelay, 1, 1); R.set (xDelay, 0, 0.7f); } });
    for (int v = 1; v < 9; v += 3) trial ("EQ hear band alone", 0, [&] (Rig& R) { R.on (xEq); }, [&] (Rig& R, int k) { if (! k) R.opt (xEq, 1, (float) v); if (k == 300) R.opt (xEq, 1, 0); });
    for (int t = 0; t < 6; ++t) trial ("EQ type", 0, [&] (Rig& R) { R.on (xEq); R.set (xEq, 9, 200); R.set (xEq, 10, 10); }, [&] (Rig& R, int k) { if (! k) { R.st->set (sEqType + 3, (float) t); R.st->set (sEqType + 11, (float) (t % 3)); } });
    std::mt19937 r (21);
    for (int k0 = 0; k0 < 40; ++k0) { const unsigned sd = r(); std::snprintf (w, sizeof w, "random reorder, lanes, sends, solo, toggles %d", k0); trial (w, k0 & 1, [&] (Rig& R) { std::mt19937 q (sd); for (int f : { xChorus, xTransient, xEq, xComp, xDelay, xGrain, xReverb }) R.on (f, q() % 3 != 0); R.set (xEq, 10, 6); R.h[(size_t) pSendA] = -6; R.h[(size_t) pSendB] = -9; R.lane (xReverb, 1); }, [&, q = std::mt19937 (sd + 1)] (Rig& R, int k) mutable { if (k % 60) return; const int m = (int) (q() % 5); if (std::getenv ("FXDEBUG")) std::printf ("  case %d block %d: change %d\n", k0, k, m); if (m < 2) { for (int i = 9; i > 0; --i) std::swap (R.st->fxOrder[(size_t) i], R.st->fxOrder[q() % (unsigned) (i + 1)]); } else if (m == 2) { const int f[4] = { xChorus, xEq, xDelay, xReverb }; R.lane (f[q() % 4], (int) (q() % 3)); } else if (m == 3) { R.st->fxSendAt = { (std::uint8_t) (q() % 11), (std::uint8_t) (q() % 11) }; R.st->fxReturnAt = { (std::uint8_t) (q() % 11), (std::uint8_t) (q() % 11) }; R.st->fxSolo = (std::int8_t) (q() % 3 ? -1 : xEq); } else { const int f[4] = { xChorus, xTransient, xDelay, xGrain }; const int g = f[q() % 4]; R.on (g, R.h[(size_t) fxOn (g)] < 0.5f); R.st->fxBypass = q() % 5 == 0; } }); }
    (void) wi; std::printf ("clicks: %d changes under a steady low chord; the sharpest bend after a change is %.1f times the sound's own (%s)\n", events, worst, which.c_str());
}

static void gridTest()
{
    double worst = 0; int ran = 0;
    for (double sr : { 48000.0, 96000.0 })
    {
        std::mt19937 r (4); for (int k = 0; k < 6; ++k)
        {
            const int nc = k % 3 == 0 ? 2 : k % 3 == 1 ? 6 : 8, n = (int) sr * 3 / 2; Buf in = make (nc, n), ref; busySound (in, sr, n / 2); const unsigned sd = r(); Rig R (sr);
            for (int b : { 32, 1, 17, 64, 441, 1024, 32 })
            {
                if (b == 1 && k > 1) continue;
                R.clear(); std::mt19937 q (sd); for (int f = 0; f < kFx; ++f) { R.on (f, k == 0 || q() % 3 != 0); R.lane (f, (int) (q() % 3)); } R.set (xEq, 10, 9); R.set (xDelay, 0, 0.3f); R.set (xDelay, 4, 50); R.opt (xTape, 1, 1); R.set (xTape, 0, 0.5f); R.h[(size_t) pSendA] = -3; R.h[(size_t) pSendB] = -3; R.st->fxSendAt = { 3, 5 }; R.block = b; Buf x = in; gAllocs = 0; gWatch = true; R.all (x); gWatch = false; check (gAllocs == 0, "%g allocations while playing", gAllocs);
                if (ref.empty()) { ref = x; continue; } ++ran; double e = 0; for (size_t c = 0; c < x.size(); ++c) for (int i = 0; i < n; ++i) e = std::max (e, (double) std::abs (x[c][(size_t) i] - ref[c][(size_t) i])); worst = std::max (worst, e); check (e < 1e-6, "block %g differs by %.1f dB (case %g)", b, dB (e), k);
            }
        }
    }
    { Rig R (48000); Buf out[4]; const unsigned sd[4] = { 7, 8, 7, 8 }; for (int k = 0; k < 4; ++k) { R.fx.seed (sd[k]); gAllocs = 0; gWatch = true; R.fx.reset(); gWatch = false; check (gAllocs == 0, "%g allocations in reset", gAllocs); R.ppq = 0; for (int f : { xChorus, xGrain, xAfter }) { R.on (f); R.mix (f, 100); } out[k] = make (2, 48000); busySound (out[k], 48000, 24000); R.all (out[k]); } auto far = [&] (int a, int b) { double e = 0; for (int i = 0; i < 48000; ++i) e = std::max (e, (double) std::abs (out[a][0][(size_t) i] - out[b][0][(size_t) i])); return e; }; check (far (0, 2) == 0 && far (1, 3) == 0 && far (0, 1) > 0.01, "seeds: same %g %g, other %g", far (0, 2), far (1, 3), far (0, 1)); }
    std::printf ("grid: %d comparisons over blocks 1 to 1024 and repeats; largest difference %.0f dB; no allocation while playing or in reset; a seed repeats exactly, another differs\n", ran, dB (worst));
}

static void costTest()
{
    const double sr = 48000; std::printf ("cost, percent of one core at 48 kHz (this machine, shared):\n  %-12s stereo   7.1\n", "");
    auto time = [&] (Rig& R, int nc, bool silent) { const int n = 48000 * 2; Buf in = make (nc, n); if (! silent) busySound (in, sr, n); double best = 1e9; for (int k = 0; k < 3; ++k) { Buf x = in; const double t = clockMs(); R.all (x); best = std::min (best, clockMs() - t); } return best / 2000 * 100; };
    Rig R (sr); double off[2]; for (int s = 0; s < 2; ++s) { R.clear(); off[s] = time (R, s ? 8 : 2, false); } std::printf ("  %-12s %5.2f   %5.2f\n", "all off", off[0], off[1]);
    for (int f = 0; f < kFx; ++f) { double c[2]; for (int s = 0; s < 2; ++s) { R.clear(); R.on (f); if (f == xEq) for (int b = 0; b < 8; ++b) R.set (f, b * 3 + 1, 3); if (f == xTape) R.opt (f, 1, 1); c[s] = time (R, s ? 8 : 2, false) - off[s]; } std::printf ("  %-12s %5.2f   %5.2f\n", nm[f], c[0], c[1]); }
    { double c[2]; for (int s = 0; s < 2; ++s) { R.clear(); R.on (xChorus); R.set (xChorus, 0, 8); R.on (xDelay); for (int l = 0; l < 4; ++l) R.set (xDelay, l * 3 + 1, 80); R.on (xDrive); R.opt (xDrive, 1, 1); R.on (xGrain); R.set (xGrain, 0, 300); R.set (xGrain, 1, 150); c[s] = time (R, s ? 8 : 2, false) - off[s]; } std::printf ("  %-12s %5.2f   %5.2f   (Drive 8x, Chorus 8 voices, Delay 4 lines, Grain dense)\n", "heavy four", c[0], c[1]); }
    R.clear(); for (int f = 0; f < kFx; ++f) R.on (f); Buf x = make (2, 48000 * 6); busySound (x, sr, 4800); R.set (xReverb, 1, 0.5f); R.set (xAfter, 0, 0.3f); R.set (xDelay, 0, 0.25f); R.all (x); int awake = 0; for (int f = 0; f < kFx; ++f) awake += R.fx.running (f); const double c = time (R, 2, true); std::printf ("  all ten on, silent for 5.9 s: %d awake, %.3f %%\n", awake, c); check (awake == 0, "%g effects still awake in silence", awake);
}

static double goertzel (const std::vector<float>& x, int a, int n, double hz, double sr) { double re = 0, im = 0; for (int i = 0; i < n; ++i) { const double w = 0.35875 - 0.48829 * std::cos (2 * fx::kPi * i / n) + 0.14128 * std::cos (4 * fx::kPi * i / n) - 0.01168 * std::cos (6 * fx::kPi * i / n), p = 2 * fx::kPi * hz * i / sr; re += x[(size_t) (a + i)] * w * std::cos (p); im += x[(size_t) (a + i)] * w * std::sin (p); } return 2 / 0.35875 * std::sqrt (re * re + im * im) / n; }
static void qualityTest()
{
    const double sr = 48000; Rig R (sr); static const char* const qn[3] = { "4x", "8x", "1x" };
    for (int q = 0; q < 3; ++q) { double w = -200; for (int t : { 0, 3, 4 }) { R.clear(); R.on (xDrive); R.set (xDrive, 0, 24); R.opt (xDrive, 0, (float) t); R.opt (xDrive, 1, (float) q); const int n = 48000; Buf x = make (2, n); const double f = 5003; for (int i = 0; i < n; ++i) x[0][(size_t) i] = x[1][(size_t) i] = 0.25f * (float) std::sin (2 * fx::kPi * f * i / sr); R.all (x); const double fund = goertzel (x[0], 16000, 24000, f, sr); for (int h = 5; h < 40; h += 2) { double a = std::fmod (f * h, sr); if (a > sr / 2) a = sr - a; w = std::max (w, dB (goertzel (x[0], 16000, 24000, a, sr) / fund)); } } std::printf ("  Drive %s, 5 kHz at 24 dB: loudest alias %.0f dB under the tone\n", qn[q], w); }
    // passes flat at Mix 0 and level match
    R.clear(); R.on (xDrive); R.mix (xDrive, 0); double flat = 0; for (double hz : { 100.0, 5000.0, 15000.0, 19000.0 }) { R.fx.reset(); Buf x = make (2, 24000); for (int i = 0; i < 24000; ++i) x[0][(size_t) i] = 0.25f * (float) std::sin (2 * fx::kPi * hz * i / sr); R.all (x); flat = std::max (flat, std::abs (dB (goertzel (x[0], 8000, 12000, hz, sr)) - dB (0.25))); } check (flat < 0.2, "Drive at Mix 0 colours by %.2f dB", flat);
    double lo = 99, hi = -99; for (int t = 0; t < 10; ++t) for (float d : { 0.0f, 12.0f, 40.0f }) { R.clear(); R.on (xDrive); R.set (xDrive, 0, d); R.opt (xDrive, 0, (float) t); Buf x = make (2, 24000); for (int i = 0; i < 24000; ++i) x[0][(size_t) i] = 0.3f * (float) std::sin (2 * fx::kPi * 220 * i / sr); R.all (x); const double g = dB (rms (x[0], 12000, 24000)) - dB (0.3 / std::sqrt (2.0)); if (g > 1.5 || g < -1.5) std::printf ("  Drive type %d at %g dB: %.1f dB louder\n", t, d, g); lo = std::min (lo, g); hi = std::max (hi, g); }
    // quiet and peaky: a plucked burst 25 dB under that sine comes out within a few dB of as loud as it went in, not 15 and more
    double loud = -99; for (int t : { 0, 1, 4, 8 }) for (float d : { 18.0f, 30.0f }) { R.clear(); R.on (xDrive); R.set (xDrive, 0, d); R.opt (xDrive, 0, (float) t); Buf x = make (2, 96000); for (int i = 0; i < 96000; ++i) x[0][(size_t) i] = x[1][(size_t) i] = 0.2f * (float) (std::exp (-(i % 24000) / 1200.0) * std::sin (2 * fx::kPi * 220 * i / sr)); const Buf in = x; R.all (x); loud = std::max (loud, dB (rms (x[0], 24000, 96000)) - dB (rms (in[0], 24000, 96000))); }
    check (loud < 6, "Drive match on a peaky sound: %.1f dB louder", loud); std::printf ("  Drive: a quiet, plucked burst comes out at most %.1f dB louder\n", loud);
    // offset with Bias, and no thump
    double dc = 0, thump = 0; for (int t = 0; t < 10; ++t) { R.clear(); R.on (xDrive); R.set (xDrive, 1, 100); R.set (xDrive, 0, 30); R.opt (xDrive, 0, (float) t); Buf x = make (2, 48000); for (int i = 9600; i < 48000; ++i) x[0][(size_t) i] = 0.25f * (float) std::sin (2 * fx::kPi * 110 * i / sr); R.all (x); thump = std::max (thump, peak (x, 0, 9590)); double m = 0; for (int i = 38400; i < 48000; ++i) m += x[0][(size_t) i] / 9600.0; dc = std::max (dc, std::abs (m)); } check (dc < 0.003 && thump < 1e-4, "Drive bias: DC %.4f, thump %.5f", dc, thump);
    std::printf ("  Drive: Match level keeps a sine at 0.3 within %.1f to %.1f dB over all types and 0 to 40 dB; DC %.5f; Mix 0 flat within %.2f dB\n", lo, hi, dc, flat);
    // Afterimage: pitch, decay
    double ct = 0; for (double hz : { 110.0, 440.0, 1234.0, 5000.0 }) { R.clear(); R.on (xAfter); R.mix (xAfter, 100); R.set (xAfter, 1, 0); R.set (xAfter, 0, 5); const int n = 48000 * 3; Buf x = make (2, n); for (int i = 0; i < 48000; ++i) x[0][(size_t) i] = x[1][(size_t) i] = 0.25f * (float) std::sin (2 * fx::kPi * hz * i / sr); R.all (x); double b = 0, bv = 0; for (double c = -20; c <= 20; c += 0.5) { const double v = goertzel (x[0], 60000, 40000, hz * std::exp2 (c / 1200), sr); if (v > bv) { bv = v; b = c; } } ct = std::max (ct, std::abs (b)); if (hz == 440) { const double a1 = rms (x[0], 60000, 64800), a2 = rms (x[0], 108000, 112800), T = 60.0 / ((dB (a1) - dB (a2)) / 1.0); std::printf ("  Afterimage: Fade 5 s measures %.2f s\n", T); check (std::abs (T / 5 - 1) < 0.1, "Afterimage fade %.2f", T); } } std::printf ("  Afterimage: held tones within %.1f ct\n", ct); check (ct <= 4, "Afterimage pitch off by %.1f ct", ct);
    // Tape stop: silent in Hold, back in line with the live sound
    { R.clear(); R.on (xTape); R.set (xTape, 0, 0.5f); R.set (xTape, 1, 0.25f); R.set (xTape, 2, 0.5f); Buf x = make (2, 72000); for (int i = 0; i < 72000; ++i) x[0][(size_t) i] = x[1][(size_t) i] = 0.25f * (float) std::sin (0.03 * i); const Buf in = x; for (int i = 0; i < 72000; i += 32) { R.opt (xTape, 0, i >= 9600 && i < 9700 ? 1.0f : 0.0f); R.go (x, i, 32); } double early = 0, late = 0, held = 0; for (int i = 0; i < 9000; ++i) early = std::max (early, (double) std::abs (x[0][(size_t) i] - in[0][(size_t) i])); for (int i = 22200; i < 27200; ++i) held = std::max (held, (double) std::abs (x[0][(size_t) i])); for (int i = 40000; i < 72000; ++i) late = std::max (late, (double) std::abs (x[0][(size_t) i] - in[0][(size_t) i])); check (early == 0 && late == 0 && held < 1e-3, "Tape stop: before %g, held %g, after %g", early, held, late); std::printf ("  Tape stop: untouched before and after, silent in Hold (%.5f), sharpest bend %.4f\n", held, bendOf (x, 9000, 45000)); }
    // Reverb: speakers have little in common
    { R.clear(); R.on (xReverb); R.mix (xReverb, 100); Buf x = make (8, 96000); std::mt19937 r (5); std::uniform_real_distribution<float> u (-0.3f, 0.3f); for (int i = 0; i < 40000; ++i) x[0][(size_t) i] = x[1][(size_t) i] = u (r); R.all (x); double w = 0; for (int a = 0; a < 8; ++a) for (int b = 0; b < a; ++b) { if (a == 3 || b == 3) continue; double s = 0, p = 0, q = 0; for (int i = 20000; i < 90000; ++i) { s += (double) x[(size_t) a][(size_t) i] * x[(size_t) b][(size_t) i]; p += (double) x[(size_t) a][(size_t) i] * x[(size_t) a][(size_t) i]; q += (double) x[(size_t) b][(size_t) i] * x[(size_t) b][(size_t) i]; } w = std::max (w, std::abs (s / std::sqrt (p * q + 1e-20))); } check (w < 0.35, "Reverb: two speakers correlate %.2f", w); std::printf ("  Reverb in 7.1: largest correlation between two speakers %.2f\n", w); }
    // sends: an empty lane returns nothing; a return as loud in surround as in stereo
    { R.clear(); R.h[(size_t) pSendA] = 0; Buf x = make (2, 9600); busySound (x, sr, 9600); const Buf in = x; R.all (x); double e = 0; for (int i = 0; i < 9600; ++i) e = std::max (e, (double) std::abs (x[0][(size_t) i] - in[0][(size_t) i])); check (e == 0, "an empty send adds %g", e); double en[2]; for (int s = 0; s < 2; ++s) { R.clear(); R.h[(size_t) pSendA] = 0; R.on (xReverb); R.lane (xReverb, 1); Buf y = make (s ? 8 : 2, 96000); for (int c = 0; c < 2; ++c) for (int i = 0; i < 24000; ++i) y[(size_t) c][(size_t) i] = 0.2f * (float) std::sin (i * i * 1e-5); R.all (y); en[s] = 0; for (auto& c : y) { const double v = rms (c, 24000, 60000); en[s] += v * v; } } check (std::abs (10 * std::log10 (en[1] / en[0])) < 0.5, "a return is %.2f dB louder in 7.1", 10 * std::log10 (en[1] / en[0])); std::printf ("  Sends: an empty lane adds nothing; a return carries %.2f dB more energy in 7.1 than in stereo\n", 10 * std::log10 (en[1] / en[0])); }
}

static int tNotchT();
static void wav (const std::string& path, const Buf& x, int sr) { FILE* f = std::fopen (path.c_str(), "wb"); if (! f) { std::printf ("cannot write %s\n", path.c_str()); return; } const int n = (int) x[0].size(), ch = (int) x.size(), by = n * ch * 2; auto u4 = [f] (unsigned v) { std::fwrite (&v, 4, 1, f); }; auto u2 = [f] (unsigned short v) { std::fwrite (&v, 2, 1, f); }; std::fwrite ("RIFF", 4, 1, f); u4 (36 + by); std::fwrite ("WAVEfmt ", 8, 1, f); u4 (16); u2 (1); u2 ((unsigned short) ch); u4 (sr); u4 (sr * ch * 2); u2 ((unsigned short) (ch * 2)); u2 (16); std::fwrite ("data", 4, 1, f); u4 (by); for (int i = 0; i < n; ++i) for (auto& c : x) u2 ((unsigned short) (short) std::lround (std::clamp (c[(size_t) i], -1.0f, 1.0f) * 32767)); std::fclose (f); }
static void clips (const std::string& dir)
{
    const double sr = 48000; const int n = 48000 * 9; Buf src = make (2, n); static const int seq[8] = { 45, 57, 60, 64, 43, 55, 59, 62 }; std::mt19937 r (9); std::uniform_real_distribution<float> u (-1, 1);
    for (int k = 0; k < 12; ++k) { const int at = k * 24000; const double hz = 440 * std::exp2 ((seq[k % 8] - 69) / 12.0); double p1 = 0, p2 = 0.3, l1 = 0, l2 = 0; for (int i = 0; i < 72000 && at + i < n; ++i) { p1 += hz * 0.998 / sr; p2 += hz * 1.002 / sr; p1 -= std::floor (p1); p2 -= std::floor (p2); const double t = i / sr, e = std::min (1.0, t / 0.002) * std::exp (-t * 3.5) * (i > 62000 ? (72000 - i) / 10000.0 : 1), c = 0.03 + 0.25 * std::exp (-t * 7); l1 += (2 * p1 - 1 - l1) * c; l2 += (2 * p2 - 1 - l2) * c; const double hit = u (r) * std::exp (-t * 400) * 0.25; src[0][(size_t) (at + i)] += (float) (e * (0.32 * l1 + 0.12 * l2) + hit); src[1][(size_t) (at + i)] += (float) (e * (0.12 * l1 + 0.32 * l2) + hit); } }
    wav (dir + "/00_dry.wav", src, 48000);
    auto one = [&] (const char* name, auto set) { Rig R (sr); set (R); Buf x = src; R.all (x); const double p = peak (x); std::printf ("  %-34s peak %.1f dBFS%s\n", name, dB (p), p > 1 ? "  (clipped in the file)" : ""); wav (dir + "/" + name + ".wav", x, 48000); };
    static const char* const dn[10] = { "tape", "tube", "transformer", "softclip", "hardclip", "diode", "fold", "rectify", "fuzz", "crush" }; for (int t = 0; t < 10; ++t) one ((std::string ("01_drive_") + dn[t]).c_str(), [&] (Rig& R) { R.on (xDrive); R.set (xDrive, 0, 20); R.opt (xDrive, 0, (float) t); });
    static const char* const cn[3] = { "ensemble", "flanger", "comb" }; for (int t = 0; t < 3; ++t) one ((std::string ("02_chorus_") + cn[t]).c_str(), [&] (Rig& R) { R.on (xChorus); R.mix (xChorus, 50); R.opt (xChorus, 0, (float) t); if (t) { R.set (xChorus, 4, t == 1 ? 60 : 88); R.set (xChorus, 0, t == 1 ? 2 : 5); R.set (xChorus, 3, t == 1 ? 1.0f : 7); } });
    one ("03_transient_attack_up", [&] (Rig& R) { R.on (xTransient); R.set (xTransient, 0, 10); R.set (xTransient, 1, -6); }); one ("03_transient_sustain_up", [&] (Rig& R) { R.on (xTransient); R.set (xTransient, 0, -8); R.set (xTransient, 1, 10); });
    one ("04_eq", [&] (Rig& R) { R.on (xEq); R.set (xEq, 4, 5); R.set (xEq, 10, -6); R.set (xEq, 13, 5); R.set (xEq, 19, 6); }); one ("05_compressor", [&] (Rig& R) { R.on (xComp); R.set (xComp, 0, -30); R.set (xComp, 1, 5); R.set (xComp, 6, 8); });
    one ("06_tape_stop", [&] (Rig& R) { R.on (xTape); R.opt (xTape, 1, 1); R.set (xTape, 0, 1.5f); });
    static const char* const en[4] = { "clean", "tape", "dark", "crushed" }; for (int t = 0; t < 4; ++t) one ((std::string ("07_delay_") + en[t]).c_str(), [&] (Rig& R) { R.on (xDelay); R.set (xDelay, 0, 0.75f); R.set (xDelay, 12, 55); R.opt (xDelay, 0, (float) t); R.opt (xDelay, 2, (float) (t & 1)); }); one ("07_delay_110_percent", [&] (Rig& R) { R.on (xDelay); R.set (xDelay, 0, 0.75f); R.set (xDelay, 12, 110); R.opt (xDelay, 0, 1); });
    one ("08_grain", [&] (Rig& R) { R.on (xGrain); R.mix (xGrain, 60); }); one ("08_grain_octaves_reverse", [&] (Rig& R) { R.on (xGrain); R.mix (xGrain, 70); R.set (xGrain, 3, 60); R.set (xGrain, 4, 50); R.set (xGrain, 0, 180); }); one ("09_afterimage", [&] (Rig& R) { R.on (xAfter); R.mix (xAfter, 50); }); one ("09_afterimage_long_bent", [&] (Rig& R) { R.on (xAfter); R.mix (xAfter, 80); R.set (xAfter, 0, 12); R.set (xAfter, 1, 80); R.set (xAfter, 3, -60); });
    static const char* const rn[5] = { "hall", "room", "plate", "cave", "spring" }; for (int t = 0; t < 5; ++t) one ((std::string ("10_reverb_") + rn[t]).c_str(), [&] (Rig& R) { R.on (xReverb); R.mix (xReverb, 40); R.opt (xReverb, 0, (float) t); });
    one ("11_chain_with_send", [&] (Rig& R) { R.on (xDrive); R.set (xDrive, 0, 12); R.on (xChorus); R.on (xDelay); R.on (xReverb); R.on (xComp); R.lane (xDelay, 1); R.lane (xReverb, 1); R.h[(size_t) pSendA] = -9; });
}
static int tNotchT() { return 3; }

int main (int argc, char** argv)
{
    if (argc > 2 && std::string (argv[1]) == "clips") { clips (argv[2]); return 0; }
    struct P { const char* n; void (*f)(); } parts[] = { { "dials", dials }, { "eq", eqTest }, { "comp", compTest }, { "delay", delayTest }, { "reverb", reverbTest }, { "clicks", clicksTest }, { "grid", gridTest }, { "cost", costTest }, { "quality", qualityTest } };
    for (auto& p : parts) { bool go = argc < 2; for (int i = 1; i < argc; ++i) go = go || p.n == std::string (argv[i]); if (! go) continue; const double t = clockMs(); p.f(); std::printf ("  [%s: %.1f s]\n", p.n, (clockMs() - t) / 1000); std::fflush (stdout); }
    std::printf (fails ? "%d FAILED\n" : "all passed\n", fails); return fails ? 1 : 0;
}
