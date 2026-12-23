// Conclave: offline test of Relic, Dust and Choir. Parts run side by side:
//   spirit_spectral_test relic0 | relic1 | relic2 | relic3 | dust | choir | odd | measure | clips <folder>      (no argument: everything but the clips)
#include "ConclaveParams.h"
#include "SpiritChoir.h"
#include "SpiritDust.h"
#include "SpiritRelic.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <functional>

#if defined (__GNUC__) && ! defined (__clang__)
 #pragma GCC diagnostic ignored "-Wmismatched-new-delete"
#endif
static std::atomic<long> news { 0 };
void* operator new (std::size_t n) { ++news; if (void* p = std::malloc (n ? n : 1)) return p; throw std::bad_alloc(); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }

using namespace cnc;
static int failed = 0;
static void check (bool ok, const char* what, const std::string& where = {}) { if (! ok) { ++failed; if (failed < 60) std::printf ("  FAIL %s %s\n", what, where.c_str()); } }
static double seconds() { return std::chrono::duration<double> (std::chrono::steady_clock::now().time_since_epoch()).count(); }
static double noteHz (double n) { return 440 * std::exp2 ((n - 69) / 12); }
static double db (double x) { return 20 * std::log10 (x + 1e-12); }

static std::unique_ptr<Spirit> make (int e) { if (e == eRelic) return std::make_unique<SpiritRelic>(); if (e == eDust) return std::make_unique<SpiritDust>(); return std::make_unique<SpiritChoir>(); }

struct Rig
{
    int engine; double sr; std::unique_ptr<Spirit> s; SpiritBlock b; float hz[32] = {}, L[32] = {}, R[32] = {}; std::vector<float> outL, outR; double pk = 0; bool finite = true, keep = true;
    Rig (int e, double rate) : engine (e), sr (rate), s (make (e)) { s->prepare (rate, 2); b.pitchHz = hz; b.outL = L; b.outR = R; reset(); }
    void reset() { for (int d = 0; d < kDials; ++d) b.dial[d] = kDial[engine][d].def; for (auto& o : b.opt) o = 0; b.fm = b.excite = nullptr; b.strikeAt = -1; }
    void start (double note, std::uint32_t seed = 1, const LayerData* ld = nullptr, float vel = 100 / 127.0f) { NoteInfo n; n.note = (int) note; n.hz = (float) noteHz (note); n.velocity = vel; for (auto& x : hz) x = n.hz; s->start (n, ld, seed); outL.clear(); outR.clear(); pk = 0; finite = true; }
    void block() { s->render (b); for (int i = 0; i < 32; ++i) { if (! std::isfinite (L[i]) || ! std::isfinite (R[i])) finite = false; pk = std::max (pk, (double) std::max (std::abs (L[i]), std::abs (R[i]))); } if (keep) { outL.insert (outL.end(), L, L + 32); outR.insert (outR.end(), R, R + 32); } }
    void run (double sec) { for (int i = 0; i < sec * sr / 32; ++i) block(); }
    double rms (size_t from = 0) const { double e = 0; for (size_t i = from; i < outL.size(); ++i) e += 0.5 * (outL[i] * outL[i] + outR[i] * outR[i]); return std::sqrt (e / std::max ((size_t) 1, outL.size() - from)); }
};
static std::string at (int e, double sr, double note, const char* what, double v) { char c[160]; std::snprintf (c, sizeof c, "[%s sr %.0f note %.0f %s %.3g]", kEngineName[e], sr, note, what, v); return c; }

//---- every dial at both ends and the middle, all notes, all rates; the ties; the ending; repeating
static void sweep (int e, int method)
{
    const double t0 = seconds(); double top = 0; std::string topAt; int runs = 0;
    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0 })
    {
        Rig r (e, sr); r.keep = false;
        for (int note : { 12, 24, 48, 60, 84, 108, 120 }) for (int d = 0; d < kDials; ++d) for (int v = 0; v < 3; ++v)
        {
            const auto& k = kDial[e][d]; r.reset(); if (e == eRelic) r.b.opt[0] = (float) method; r.b.dial[d] = v == 0 ? k.lo : v == 2 ? k.hi : warp (0.5f, k.lo, k.hi, k.centre);
            r.start (note, 3 + (unsigned) d); r.run (0.22); ++runs; const auto w = at (e, sr, note, k.name, r.b.dial[d]); check (r.finite, "not finite", w); check (r.pk < 1.995, "over +6 dBFS", w); check (r.s->silent() == false || e == eRelic, "silent while held", w);
            if (r.pk > top) { top = r.pk; topAt = w; }
        }
        // wild: every dial and option jumps, pitch leaps, all ties at once
        spec::Rng q; q.seed (5); float fm[32], ex[32], in[32], out[32]; r.reset(); double wild = 0;
        for (int round = 0; round < 24; ++round)
        {
            r.start (12 + q.uni() * 108, (unsigned) round); r.b.fm = round % 3 ? fm : nullptr; r.b.excite = round % 2 ? ex : nullptr;
            for (int i = 0; i < 0.3 * sr / 32; ++i)
            {
                for (int d = 0; d < kDials; ++d) if (q.uni() < 0.2f) r.b.dial[d] = kDial[e][d].lo + (kDial[e][d].hi - kDial[e][d].lo) * q.uni();
                if (q.uni() < 0.02f) for (int o = 0; o < 6; ++o) r.b.opt[o] = (float) (int) (q.uni() * (o == 0 ? 4 : o == 1 ? 5 : o == 3 || o == 4 ? 100 : 5));
                if (e == eRelic) r.b.opt[0] = (float) method; if (q.uni() < 0.05f) for (auto& h : r.hz) h = (float) noteHz (q.uni() * 127);
                for (int j = 0; j < 32; ++j) { fm[j] = round % 4 < 2 ? 2 * q.bip() : (float) ((i + j / 16) % 7 == 0) * 2.0f; ex[j] = round % 4 < 2 ? q.bip() : (float) (j == 5); in[j] = q.bip(); }
                r.b.strikeAt = q.uni() < 0.03f ? (int) (q.uni() * 32) : -1; r.b.strikeVel = q.uni(); if (q.uni() < 0.002f) r.s->choke();
                r.block(); if (r.s->accepts() & acBody) { r.s->bodyFilter (in, out, 32); for (float x : out) { if (! std::isfinite (x)) r.finite = false; wild = std::max (wild, (double) std::abs (x)); } }
                float bd[kBands]; r.s->bands (bd); for (float x : bd) if (! std::isfinite (x) || x < 0) r.finite = false; SpiritView vw; if (i % 40 == 0) { r.s->view (vw); check (vw.na <= 256 && vw.np <= 64 && std::isfinite (vw.pos) && std::isfinite (vw.level), "view"); for (int j = 0; j < vw.na; ++j) if (! std::isfinite (vw.a[(size_t) j]) || vw.a[(size_t) j] < 0 || vw.a[(size_t) j] > 1.0001f) r.finite = false; }
            }
            check (r.finite, "wild: not finite", at (e, sr, 0, "round", round)); check (r.pk < 1.995, "wild: over +6 dBFS", at (e, sr, 0, "peak dB", db (r.pk))); top = std::max (top, r.pk);
        }
        r.b.fm = r.b.excite = nullptr; r.b.strikeAt = -1;
        // broken input never sticks
        r.reset(); r.start (60); const float bad = std::nanf (""); for (auto& h : r.hz) h = bad; r.run (0.01); for (auto& h : r.hz) h = 261.6f; r.run (0.05); r.finite = true; r.run (0.05); check (r.finite, "a NaN pitch sticks", at (e, sr, 0, "", 0));
        // ending
        auto until = [&] (double most) { int i = 0; while (! r.s->silent() && i < most * sr / 32) { r.block(); ++i; } return i * 32 / sr; };
        r.reset(); if (e == eRelic) r.b.opt[0] = (float) method; r.start (60); r.run (0.5); r.s->release(); const double soft = until (40); check (r.s->silent(), "never silent after release"); r.start (60); r.run (0.5); r.s->choke(); const double ch = until (5); check (ch < 0.3, "choke is slow");
        if (sr == 48000) std::printf ("  %s %d: silent %.1f s after release, %.2f s after choke\n", kEngineName[e], method, soft, ch);
        if (e == eChoir) for (int stop = 1; stop < 3; ++stop) { r.reset(); r.b.opt[4] = (float) stop; r.start (60); r.run (0.5); r.s->release(); const double t = until (5); check (t < 3, "choir end is slow"); if (sr == 48000) std::printf ("  Choir end %d: silent after %.2f s\n", stop, t); }
        // the same seed again on a used object, and on a new one
        auto song = [&] (Rig& a) { a.reset(); a.keep = true; if (e == eRelic) { a.b.opt[0] = (float) method; a.b.dial[2] = 40; a.b.dial[9] = 30; } a.start (57, 99); spec::Rng z; z.seed (8); for (int i = 0; i < 300; ++i) { a.b.strikeAt = i == 120 ? 7 : -1; a.b.strikeVel = 0.8f; a.block(); } a.keep = false; a.b.strikeAt = -1; return a.outL; };
        const auto a = song (r); Rig fresh (e, sr); const auto b = song (fresh); check (a == b, "the same seed differs", at (e, sr, 57, "", 0)); fresh.keep = true; fresh.start (57, 100); for (int i = 0; i < 300; ++i) fresh.block(); if (method != 2) check (fresh.outL != a, "another seed is the same");
    }
    std::printf ("%s %d: %d runs, highest peak %.1f dBFS %s, %.1f s\n", kEngineName[e], method, runs, db (top), topAt.c_str(), seconds() - t0);
}

//---- sounds of every shape: tiny, silent, broken, stereo, other rates, long, unread, read for another engine; and no allocation
static std::shared_ptr<Recording> saw (double hz, double sec, double sr, double air, double vib);
static void odd()
{
    std::vector<std::pair<const char*, std::shared_ptr<Recording>>> all; auto add = [&] (const char* n, std::shared_ptr<Recording> r) { all.push_back ({ n, r }); };
    { auto r = std::make_shared<Recording>(); add ("empty", r); } { auto r = std::make_shared<Recording>(); r->L.assign (100, 0.3f); add ("100 samples", r); } { auto r = std::make_shared<Recording>(); r->L.assign (30000, 0.0f); add ("silence", r); } { auto r = std::make_shared<Recording>(); r->L.assign (30000, 0.5f); add ("DC", r); }
    { auto r = saw (200, 0.5, 48000, 0, 0); r->L[500] = std::nanf (""); r->L[9000] = INFINITY; add ("NaN and inf inside", r); } { auto r = saw (50, 0.06, 48000, 0, 0); add ("60 ms", r); } { auto r = saw (150, 1, 192000, 0.01, 20); r->R = r->L; for (auto& x : r->R) x = -x; add ("192 kHz, right turned over", r); } { auto r = saw (400, 1, 8000, 0, 0); add ("8 kHz", r); } { auto r = saw (90, 40, 44100, 0.05, 40); add ("40 s", r); } { auto r = saw (3000, 0.5, 44100, 0, 0); r->rootHz = 3000; add ("3 kHz", r); }
    for (auto& a : all) for (int kind = 0; kind < 3; ++kind) for (int e : { eRelic, eDust })
    {
        std::atomic<float> prog { 0 }; const double t = seconds(); a.second->analysis = kind == 0 ? analyseRelic (*a.second, &prog) : kind == 1 ? analyseDust (*a.second, &prog) : nullptr; check (kind == 2 || prog.load() >= 0.999f, "progress does not end at 1", a.first); if (e == eRelic && kind < 2 && a.second->L.size() > 1000000) std::printf ("  %s: %s read in %.2f s\n", a.first, kind ? "Dust" : "Relic", seconds() - t);
        LayerData d; d.sound = a.second; for (int n = 0; n < 4; ++n) d.curve.p[(size_t) n] = { n / 3.0f, n & 1 ? 0.9f : 0.2f, 0.5f }; d.curve.n = 4; Rig r (e, 48000); r.keep = false;
        for (int m = 0; m < 4; ++m) for (int note : { 36, 100 })
        {
            const long before = news.load(); r.b.opt[0] = (float) m; r.b.opt[1] = (float) ((m + note / 10) % 4); r.b.opt[4] = (float) m; NoteInfo ni; ni.hz = (float) noteHz (note); for (auto& x : r.hz) x = ni.hz; r.pk = 0; r.s->start (ni, &d, 3); for (int i = 0; i < 400; ++i) { r.b.strikeAt = i == 200 ? 3 : -1; r.b.dial[0] = (float) (i % 100); r.block(); } const bool none = news.load() == before; check (none, "allocates while playing", a.first); check (r.finite, "odd sound: not finite", a.first); check (r.pk < 1.995, "odd sound: over +6 dBFS", a.first);
        }
        if (r.pk <= 0) std::printf ("  %s, kind %d: %s plays nothing\n", a.first, kind, kEngineName[e]);
    }
    { Rig r (eChoir, 48000); r.keep = false; const long before = news.load(); NoteInfo ni; r.s->start (ni, nullptr, 1); for (auto& x : r.hz) x = 200; for (int i = 0; i < 400; ++i) r.block(); check (news.load() == before, "Choir allocates"); }
    // every option of every engine is heard: the change against the plain note, in dB of the difference
    std::printf ("---- what a dial or option changes (difference against the plain note, dB; under -30 is listed)\n");
    auto lines = [] (Rig& r) { std::vector<double> v; for (int w = 0; w < 6; ++w) { auto c = spec::bankFor<24> (48000, 80, 12000); spec::BankState<24> st; st.clear(); const size_t n = r.outL.size() / 6; for (int ch = 0; ch < 2; ++ch) { const float* x = (ch ? r.outR : r.outL).data() + (size_t) w * n; for (int g = 0; g < 24; g += 8) { double p[8] = {}; spec::bankGroup (*c, st, g, (int) n, [&] (int j, float* q) { for (int k = 0; k < 8; ++k) q[k] = x[j]; }, [&] (int, const float* y) { for (int k = 0; k < 8; ++k) p[k] += y[k] * y[k]; }); for (double q : p) v.push_back (10 * std::log10 (q / (double) n + 1e-9)); } } } return v; };
    for (int e : { eRelic, eDust, eChoir }) for (int m = 0; m < (e == eRelic ? 4 : 1); ++m)
    {
        auto base = [&] (Rig& r) { r.reset(); if (e == eRelic) r.b.opt[0] = (float) m; if (e == eChoir) { r.b.opt[1] = 2; } }; auto take = [&] (Rig& r) { r.start (52, 9); r.run (1.2); if (e == eChoir) { r.s->release(); r.run (0.6); } return lines (r); }; Rig r (e, 48000); base (r); const auto plain = take (r);
        auto far = [&] (const std::vector<double>& a) { double d = 0; for (size_t i = 0; i < a.size(); ++i) d = std::max (d, std::abs (a[i] - plain[i])); return d; };
        std::printf ("  %s %d:", kEngineName[e], m); for (int d = 0; d < kDials; ++d) { const auto& k = kDial[e][d]; double q = 0; for (float v : { k.lo, k.hi }) { base (r); r.b.dial[d] = v; q = std::max (q, far (take (r))); } std::printf (" %s %.1f", k.name, q); check (q > 0.7, "a dial does nothing", std::string (kEngineName[e]) + " " + k.name); }
        for (int o = e == eRelic ? 1 : 0; o < 5; ++o) { double q = 0; for (float v : { 1.0f, 2.0f, 3.0f, 60.0f }) { if (e == eRelic && (o == 4 || (o == 1 && v > 3))) continue; if (e == eChoir && v > 4) continue; base (r); if (e == eRelic && o == 1) r.b.dial[1] = 400; const auto was = far (take (r)); r.b.opt[o] = v; q = std::max (q, std::abs (far (take (r)) - (e == eRelic && o == 1 ? was : 0))); } std::printf (" | option %d %.1f", o + 1, q); }
        // the ties an engine takes itself, and Relic's drawn curve
        for (int tie = 0; tie < 3; ++tie)
        {
            const unsigned bit = tie == 0 ? acStrike : tie == 1 ? acExcite : acFM; if (! (r.s->accepts() & bit)) continue;
            base (r); r.start (52, 9); double p = 0; float w[32]; spec::Rng z; z.seed (3);
            for (int i = 0; i < 1800; ++i) { for (float& x : w) { p += 82.0 / 48000; p -= std::floor (p); x = tie == 1 ? 0.5f * z.bip() : (float) std::sin (spec::kTau * p); } r.b.strikeAt = tie == 0 && i % 400 == 399 ? 9 : -1; r.b.strikeVel = 1; r.b.excite = tie == 1 ? w : nullptr; r.b.fm = tie == 2 ? w : nullptr; r.block(); }
            r.b.strikeAt = -1; r.b.excite = r.b.fm = nullptr; if (e == eChoir) { r.s->release(); r.run (0.6); } const double q = far (lines (r)); std::printf (" | tie %s %.1f (peak %.1f)", tie == 0 ? "Strike" : tie == 1 ? "Excite" : "FM", q, db (r.pk)); check (q > 1, "a tie does nothing", kEngineName[e]);
        }
        if (e == eRelic) for (int over = 0; over < 4; ++over)
        {
            LayerData ld; ld.curve.n = 2; ld.curve.p[0] = { 0, 0.5f, 0 }; ld.curve.p[1] = { 1, over == 1 ? 1.0f : 0.0f, 0 }; base (r); r.b.opt[4] = (float) over; r.start (52, 9, &ld); r.run (1.2); const double q = far (lines (r)); std::printf (" | curve %d %.1f", over, q); check (q > 1, "the curve does nothing");
            ld.curve.p[1].y = 0.5f; base (r); r.b.opt[4] = (float) over; r.start (52, 9, &ld); r.run (1.2); check (far (lines (r)) < 0.01, "a flat curve at a half changes the sound");
        }
        std::printf ("\n");
    }
}

//---- the frequency of a partial near `hz`, from the turn of its phase between two windows
static double partial (const std::vector<float>& x, double sr, size_t from, size_t n, double hz)
{
    auto turn = [&] (size_t a, size_t m) { double re = 0, im = 0; for (size_t i = 0; i < m; ++i) { const double w = 0.5 - 0.5 * std::cos (spec::kTau * (double) i / (double) m), p = spec::kTau * std::fmod (hz * (double) (a + i) / sr, 1.0); re += w * x[a + i] * std::cos (p); im -= w * x[a + i] * std::sin (p); } return std::atan2 (im, re); };
    const size_t m = n / 2, step = n / 4; double sum = 0; for (int k = 0; k < 2; ++k) { double d = turn (from + (size_t) (k + 1) * step, m) - turn (from + (size_t) k * step, m); d -= spec::kTau * std::round (d / spec::kTau); sum += d; }
    return hz + sum / 2 / spec::kTau * sr / (double) step;
}
static std::shared_ptr<Recording> saw (double hz, double sec, double sr, double air, double vib)
{
    auto r = std::make_shared<Recording>(); r->name = "saw"; r->sr = sr; spec::Rng q; q.seed (3); const int n = (int) (sec * sr), H = (int) (0.42 * sr / hz); r->L.resize ((size_t) n); double p = 0;
    for (int i = 0; i < n; ++i) { double x = 0; p += hz * std::exp2 (vib * std::sin (spec::kTau * 5.3 * i / sr) / 1200) / sr; p -= std::floor (p); const double c = 2 * std::cos (spec::kTau * p); double s0 = 0, s1 = std::sin (spec::kTau * p); for (int h = 1; h <= H; ++h) { x += s1 / h; const double s2 = c * s1 - s0; s0 = s1; s1 = s2; } r->L[(size_t) i] = (float) (0.25 * x + air * q.bip()); }
    return r;
}
static std::shared_ptr<Recording> saw (double hz, double sec) { return saw (hz, sec, 48000, 0, 0); }
static LayerData layer (std::shared_ptr<Recording> r, bool relic) { LayerData d; r->analysis = relic ? analyseRelic (*r, nullptr) : analyseDust (*r, nullptr); d.sound = r; return d; }

// power away from the harmonics against all of it
static double stray (const std::vector<float>& x, double sr, double hz, size_t from, int N = 32768)
{
    ash::Fft f; f.prepare (N); std::vector<double> re ((size_t) N), im ((size_t) N, 0.0); for (int i = 0; i < N; ++i) { const double t = spec::kTau * i / N; re[(size_t) i] = x[from + (size_t) i] * (0.35875 - 0.48829 * std::cos (t) + 0.14128 * std::cos (2 * t) - 0.01168 * std::cos (3 * t)); }
    f.forward (re.data(), im.data()); double off = 0, all = 0; for (int k = 8; k < N / 2; ++k) { const double p = re[(size_t) k] * re[(size_t) k] + im[(size_t) k] * im[(size_t) k], h = k * sr / N / hz, away = std::abs (h - std::round (h)) * hz * N / sr; all += p; if (away > 9 || h < 0.5) off += p; } return 10 * std::log10 (off / all + 1e-15);
}

static void measure()
{
    std::printf ("---- pitch error in cents, C1 to C7\n");
    const auto hum = saw (110.17, 3); auto humR = layer (std::make_shared<Recording> (*hum), true), humD = layer (std::make_shared<Recording> (*hum), false);
    struct Case { const char* name; int e; std::vector<std::pair<int, float>> dial, opt; const LayerData* ld; };
    const std::vector<Case> cases = { { "Relic Gilded, built in", eRelic, {}, {}, nullptr }, { "Relic Gilded, saw at 110.17 Hz, root unknown", eRelic, {}, {}, &humR }, { "Relic Tapestry, Smooth 100", eRelic, { { 3, 100 } }, { { 0, 1 } }, nullptr }, { "Relic Voice", eRelic, {}, { { 0, 2 } }, nullptr }, { "Relic Mirror, frozen", eRelic, { { 3, 100 }, { 0, 40 } }, { { 0, 3 }, { 1, 3 } }, nullptr },
                                      { "Dust, one grain, built in", eDust, { { 1, 0 }, { 3, 0.5f }, { 6, 1000 }, { 10, 0 } }, { { 3, 60 } }, nullptr }, { "Dust, one grain, saw, root unknown", eDust, { { 1, 0 }, { 3, 0.5f }, { 6, 1000 }, { 10, 0 } }, { { 3, 60 } }, &humD }, { "Choir, one singer, no vibrato or scatter", eChoir, { { 6, 1 }, { 7, 0 }, { 10, 0 } }, {}, nullptr }, { "Choir, all at default", eChoir, {}, {}, nullptr } };
    for (const auto& c : cases)
    {
        std::printf ("%-46s", c.name); double worst = 0;
        for (int note = 24; note <= 96; note += 12)
        {
            Rig r (c.e, 48000); for (auto& d : c.dial) r.b.dial[d.first] = d.second; for (auto& o : c.opt) r.b.opt[o.first] = o.second; r.start (note, 4, c.ld); const bool dust = c.e == eDust, free = std::string (c.name).find ("default") != std::string::npos, thread = r.b.opt[0] == 1 && c.e == eRelic; r.run (dust ? 0.4 : 2.8);
            const double err = 1200 * std::log2 (partial (r.outL, 48000, dust ? 2880 : 19200, dust ? 9600 : 110000, noteHz (note)) / noteHz (note)); std::printf (" %6.2f", err); if (! free) { worst = std::max (worst, std::abs (err)); check (thread ? std::abs (err) * noteHz (note) < 0.5 * 1731 : std::abs (err) < 2, "pitch", c.name); }
        }
        std::printf ("\n");
    }
    std::printf ("---- level at default dials, velocity 100: peak dBFS (rms), left\n");
    for (int e : { eRelic, eDust, eChoir }) for (int m = 0; m < (e == eRelic ? 4 : e == eChoir ? 4 : 1); ++m)
    {
        std::printf ("%-6s %d:", kEngineName[e], m); for (int note : { 36, 48, 60, 72, 84 }) { Rig r (e, 48000); r.b.opt[0] = (float) m; r.start (note, 2); r.run (4); std::printf (" %6.1f (%.1f)", db (r.pk), db (r.rms())); if (m == 0 && note == 60) check (db (r.pk) > -15.5 && db (r.pk) < -8.5, "default level", kEngineName[e]); } std::printf ("\n");
    }
    std::printf ("---- stray power (aliasing, breath off), dB under the sound\n");
    for (int note : { 60, 84, 96 }) { Rig r (eChoir, 48000); r.b.dial[4] = 0; r.b.dial[5] = 100; r.b.dial[6] = 1; r.b.dial[7] = 0; r.b.dial[10] = 0; r.start (note, 1, nullptr, 1); r.run (1.6); std::printf (" Choir %d: %.0f", note, stray (r.outL, 48000, noteHz (note), 30000)); }
    { auto high = layer (saw (440, 8), false); for (int note : { 69, 73, 78, 81, 87, 93, 105 }) { Rig r (eDust, 48000); r.b.dial[1] = 0; r.b.dial[3] = 0.5f; r.b.dial[6] = 1000; r.b.dial[10] = 0; r.b.opt[3] = 90; r.start (note, 1, &high); r.run (1); std::printf (" Dust a 440 Hz saw at %.0f Hz: %.0f", noteHz (note), stray (r.outL, 48000, noteHz (note), 6000)); } }
    std::printf ("\n---- load of one note at 48 kHz, percent of a core\n");
    const auto low = saw (33, 3); const double a0 = seconds(); auto lowR = layer (std::make_shared<Recording> (*low), true); const double a1 = seconds(); const auto* an = static_cast<const relic::Analysis*> (lowR.sound->analysis.get());
    std::printf ("a 33 Hz saw of 3 s: read in %.2f s, up to %d partials at once, root %.3f, %.1f MB\n", a1 - a0, an->stride, an->rootHz, an->bytes() / 1e6);
    auto load = [&] (const char* name, int e, std::vector<std::pair<int, float>> dial, std::vector<std::pair<int, float>> opt, const LayerData* ld, double note) { Rig r (e, 48000); r.keep = false; for (auto& d : dial) r.b.dial[d.first] = d.second; for (auto& o : opt) r.b.opt[o.first] = o.second; r.start (note, 1, ld); r.run (0.1); double best = 1e9; int parts = 0; for (int k = 0; k < 4; ++k) { const double t = seconds(); r.run (0.5); best = std::min (best, seconds() - t); if (e == eRelic) parts = static_cast<SpiritRelic*> (r.s.get())->partialsPlayed(); } std::printf ("  %-44s %.2f", name, best / 0.5 * 100); if (parts > 0) std::printf ("   (%d partials heard)", parts); std::printf ("\n"); };
    for (float c : { 96.0f, 256.0f, 512.0f }) load (("Relic Gilded, Count " + std::to_string ((int) c)).c_str(), eRelic, { { 6, c } }, { { 1, 1 } }, &lowR, 24);
    load ("Relic Gilded, 512, Blur and Tilt", eRelic, { { 6, 512 }, { 9, 50 }, { 7, 3 } }, { { 1, 1 } }, &lowR, 24); load ("Relic Gilded, default, built in, C4", eRelic, {}, {}, nullptr, 60); load ("Relic Tapestry, 512", eRelic, { { 6, 512 } }, { { 0, 1 }, { 1, 1 } }, &lowR, 24); load ("Relic Voice, 512", eRelic, { { 6, 512 } }, { { 0, 2 }, { 1, 1 } }, &lowR, 24); load ("Relic Mirror, 512", eRelic, { { 6, 512 } }, { { 0, 3 }, { 1, 1 } }, &lowR, 24);
    load ("Dust, default", eDust, {}, {}, nullptr, 60); load ("Dust, 400 a second of 1 s (56 grains)", eDust, { { 3, 400 }, { 6, 1000 } }, {}, nullptr, 60); load ("Choir, default", eChoir, {}, {}, nullptr, 60); load ("Choir, 8 singers", eChoir, { { 6, 8 } }, {}, nullptr, 60);
    std::printf ("sizes in bytes: Relic %zu, Dust %zu, Choir %zu\n", sizeof (SpiritRelic), sizeof (SpiritDust), sizeof (SpiritChoir));
    // ---- a dial that glides must not click: the sharpest corner of the wave against the same note held at either end
    std::printf ("---- gliding dials: sharpest corner against a still note (over 3 is worth a look)\n");
    for (int e : { eRelic, eDust, eChoir }) for (int m = 0; m < (e == eRelic ? 4 : 1); ++m) for (int d = 0; d < kDials; ++d)
    {
        auto corner = [&] (int way) { Rig r (e, 48000); r.b.opt[0] = (float) m; if (e == eRelic) { r.b.opt[1] = 3; r.b.dial[10] = 0; } if (e == eChoir) { r.b.dial[4] = 0; r.b.opt[1] = 2; } const auto& k = kDial[e][d]; auto set = [&] (double x) { r.b.dial[d] = warp ((float) x, k.lo, k.hi, k.centre); }; set (way == 1 ? 1 : 0); r.start (48, 6); double s = 0; for (int i = 0; i < 1500; ++i) { if (way == 2) set (0.5 - 0.5 * std::cos (spec::kTau * i / 750.0)); r.block(); } for (size_t i = 9603; i < r.outL.size(); ++i) s = std::max (s, (double) std::abs (r.outL[i] - 3 * r.outL[i - 1] + 3 * r.outL[i - 2] - r.outL[i - 3])); return s; };
        const double q = corner (2) / std::max (1e-9, std::max (corner (0), corner (1))); if (q > 2) std::printf ("  %s %d %s: %.1f\n", kEngineName[e], m, kDial[e][d].name, q);
    }
}

static void wav (const std::string& path, const std::vector<float>& L, const std::vector<float>& R, int sr)
{
    std::FILE* f = std::fopen (path.c_str(), "wb"); if (f == nullptr) { check (false, "cannot write", path); return; } auto u = [&] (std::uint32_t v, int n) { for (int i = 0; i < n; ++i) std::fputc ((int) (v >> (8 * i)) & 255, f); }; const auto n = (std::uint32_t) L.size() * 4;
    std::fwrite ("RIFF", 1, 4, f); u (36 + n, 4); std::fwrite ("WAVEfmt ", 1, 8, f); u (16, 4); u (1, 2); u (2, 2); u ((std::uint32_t) sr, 4); u ((std::uint32_t) sr * 4, 4); u (4, 2); u (16, 2); std::fwrite ("data", 1, 4, f); u (n, 4);
    for (size_t i = 0; i < L.size(); ++i) for (float x : { L[i], R[i] }) u ((std::uint32_t) (std::int16_t) std::lround (std::clamp (x, -1.0f, 1.0f) * 32767), 2); std::fclose (f);
}
static void clips (const std::string& dir)
{
    // a phrase of single notes, then a chord; each voice with a plain 5 ms to 200 ms amp envelope
    auto phrase = [&] (const char* name, int e, std::vector<std::pair<int, float>> dial, std::vector<std::pair<int, float>> opt, std::vector<std::vector<int>> notes, const LayerData* ld = nullptr, double len = 1.3, std::function<void (Rig&, double)> move = {})
    {
        std::vector<float> L ((size_t) (48000 * (len * (double) notes.size() + 1.5))), R = L; unsigned seed = 1;
        for (size_t s = 0; s < notes.size(); ++s) for (int note : notes[s])
        {
            Rig r (e, 48000); for (auto& d : dial) r.b.dial[d.first] = d.second; for (auto& o : opt) r.b.opt[o.first] = o.second; r.start (note, ++seed, ld); for (int i = 0; i < (len + 1.2) * 1500; ++i) { const double t = i / 1500.0; if (i == (int) (len * 1500)) r.s->release(); r.b.strikeAt = -1; if (move) move (r, t); r.block(); }
            const size_t from = (size_t) (48000 * len * (double) s); for (size_t i = 0; i < r.outL.size() && from + i < L.size(); ++i) { const double t = (double) i / 48000; const float g = (float) (std::min (1.0, t / 0.004) * (t > len ? std::exp (-(t - len) / 0.09) : 1) * 0.7 / std::sqrt ((double) notes[s].size())); L[from + i] += r.outL[i] * g; R[from + i] += r.outR[i] * g; }
        }
        wav (dir + "/" + name + ".wav", L, R, 48000);
    };
    const std::vector<std::vector<int>> tune = { { 48 }, { 55 }, { 60 }, { 67 }, { 48, 55, 60, 64 } }, low = { { 36 }, { 43 }, { 48 }, { 36, 43, 51 } };
    phrase ("relic_gilded_default", eRelic, {}, {}, tune); phrase ("relic_tapestry", eRelic, { { 3, 45 } }, { { 0, 1 } }, tune); phrase ("relic_voice", eRelic, {}, { { 0, 2 } }, tune); phrase ("relic_mirror", eRelic, { { 3, 45 }, { 9, 25 } }, { { 0, 3 } }, tune, nullptr, 2.0);
    phrase ("relic_blur_stretch_warmth", eRelic, { { 8, 2.5f }, { 9, 60 }, { 11, 60 } }, {}, tune); phrase ("relic_formant_sweep", eRelic, {}, {}, { { 48 }, { 60 } }, nullptr, 3.0, [] (Rig& r, double t) { r.b.dial[4] = (float) (14 * std::sin (t * 2.1)); });
    { auto v = layer (saw (98, 3, 48000, 0.02, 35), true); phrase ("relic_reads_a_vibrato_saw", eRelic, {}, { { 1, 2 } }, low, &v); }
    phrase ("dust_default", eDust, {}, {}, tune); phrase ("dust_cloud_octaves", eDust, { { 1, 900 }, { 3, 60 }, { 6, 260 }, { 7, 25 }, { 8, 35 }, { 9, 8 }, { 11, 40 }, { 5, 100 } }, {}, tune, nullptr, 2.0); phrase ("dust_plucks", eDust, { { 3, 9 }, { 6, 240 }, { 1, 1500 } }, { { 2, 2 } }, tune, nullptr, 2.0); phrase ("dust_density_sweep", eDust, {}, {}, { { 48 }, { 60 } }, nullptr, 4.0, [] (Rig& r, double t) { r.b.dial[3] = (float) (2 * std::pow (150, std::min (1.0, t / 4))); r.b.dial[6] = (float) (300 * std::pow (0.05, std::min (1.0, t / 4))); });
    phrase ("choir_default_tenor_ah_to_ee", eChoir, {}, { { 0, 1 }, { 1, 2 }, { 2, 0 } }, tune, nullptr, 2.0, [] (Rig& r, double t) { r.b.dial[0] = (float) std::clamp ((t - 0.6) * 100, 0.0, 100.0); }); phrase ("choir_bass_oh_8", eChoir, { { 6, 8 }, { 7, 14 } }, { { 0, 0 }, { 1, 3 }, { 2, 3 } }, { { 36 }, { 43 }, { 41 }, { 36, 43, 48 } }, nullptr, 2.0);
    phrase ("choir_high_one_singer", eChoir, { { 6, 1 }, { 10, 45 } }, { { 0, 3 }, { 1, 2 }, { 2, 3 } }, { { 67 }, { 72 }, { 76 }, { 79 } }, nullptr, 2.0); phrase ("choir_whisper_breath_end", eChoir, { { 4, 85 } }, { { 0, 2 }, { 1, 2 }, { 2, 4 }, { 3, 2 }, { 4, 1 } }, { { 60 }, { 64 }, { 60, 64, 69 } }, nullptr, 1.6); phrase ("choir_strikes", eChoir, {}, { { 0, 1 }, { 1, 2 }, { 2, 1 } }, { { 55 }, { 55, 62 } }, nullptr, 3.0, [] (Rig& r, double t) { if ((int) (t * 1500 + 0.5) % 562 == 0) { r.b.strikeAt = 0; r.b.strikeVel = 0.9f; } });
}

int main (int n, char** a)
{
    const std::string part = n > 1 ? a[1] : ""; const bool all = part.empty();
    for (int m = 0; m < 4; ++m) if (all || part == "relic" + std::to_string (m)) sweep (eRelic, m);
    if (all || part == "dust") sweep (eDust, 0); if (all || part == "choir") sweep (eChoir, 0); if (all || part == "odd") odd(); if (all || part == "measure") measure();
    if (part == "clips" && n > 2) clips (a[2]);
    std::printf ("%s%s\n", part.c_str(), failed == 0 ? " passed" : " FAILED"); return failed == 0 ? 0 : 1;
}
