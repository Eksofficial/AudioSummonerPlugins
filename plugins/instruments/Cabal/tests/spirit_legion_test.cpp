// Legion on its own: spirit_legion_test <part> [first model] [last model]
// parts: pitch level safe repeat switch ties cpu rates dials gain water gate blend bend clips <folder>
// Every number comes from synthetic notes; how it sounds is for the ear.
#include "CabalEngines.h"
#include "CabalParams.h"
#include <chrono>
#include <cstdio>
#include <functional>
#if defined(__SSE2__)
 #include <immintrin.h>
#endif
using namespace cnc;
static int bad = 0; static void check (bool ok, const char* what, const char* who = "") { if (! ok) { ++bad; std::printf ("  FAIL %s: %s\n", what, who); } }

struct Note
{
    std::unique_ptr<Spirit> own; Spirit* s; double sr; SpiritBlock b; float hz[kBlock], l[kBlock], r[kBlock], fm[kBlock] {}, ex[kBlock] {}; int n = 0;
    Note (double rate, int model, double note, float vel = 100 / 127.0f, std::uint32_t seed = 5, Spirit* use = nullptr) : s (use), sr (rate)
    {
        if (s == nullptr) { own = makeSpirit (eLegion); s = own.get(); s->prepare (sr, 2); }
        for (int d = 0; d < kDials; ++d) b.dial[d] = dialInfo (eLegion, d, model).def;
        b.opt[0] = (float) model; NoteInfo ni; ni.velocity = vel; ni.hz = (float) (440 * std::pow (2.0, (note - 69) / 12)); for (auto& h : hz) h = ni.hz; s->start (ni, nullptr, seed);
    }
    void step() { b.pitchHz = hz; b.outL = l; b.outR = r; s->render (b); ++n; b.strikeAt = -1; }
    std::vector<float> take (double sec, std::function<void (Note&)> f = {}) { std::vector<float> o; for (int k = (int) (sec * sr / kBlock); k-- > 0;) { if (f) f (*this); step(); for (int i = 0; i < kBlock; ++i) o.push_back (0.5f * (l[i] + r[i])); } return o; }
};
static float peakOf (const std::vector<float>& x, size_t a = 0, size_t e = ~(size_t) 0) { float p = 0; for (size_t i = a; i < std::min (e, x.size()); ++i) p = std::max (p, std::fabs (x[i])); return p; }
static double rmsOf (const std::vector<float>& x, size_t a = 0, size_t e = ~(size_t) 0) { double s = 0; e = std::min (e, x.size()); for (size_t i = a; i < e; ++i) s += (double) x[i] * x[i]; return std::sqrt (s / std::max ((size_t) 1, e - a)); }
static double db (double x) { return 20 * std::log10 (x + 1e-12); }
static float wide (Note& n, float) { float d = 0; for (int i = 0; i < kBlock; ++i) d = std::max (d, std::fabs (n.l[i] - n.r[i])); return d; }

// how far the partials near k f0 lie from it, in cents: energy-weighted over the first eight harmonics
static double line (const std::vector<float>& x, double sr, double hz) { double a = 0, b = 0; const size_t N = x.size(); for (size_t i = 0; i < N; ++i) { const double w = 0.5 - 0.5 * std::cos (2 * osc::kPi * i / N), p = 2 * osc::kPi * std::fmod (hz * i / sr, 1.0); a += w * x[i] * std::cos (p); b += w * x[i] * std::sin (p); } return std::hypot (a, b) / N; }
static double centsOff (const std::vector<float>& x, double sr, double f0, double& clear)
{
    double best = 0, at = 0, all = 0; const double res = sr / x.size();
    for (int h = 1; h <= 6; ++h)
    {
        const double f = f0 * h; if (f > sr * 0.42) break; const double span = std::min (f * 0.03, f0 * 0.4); double m = 0, mf = f; const double st = std::max (res * 0.5, span / 12);
        for (double q = f - span; q <= f + span; q += st) { const double v = line (x, sr, q); if (v > m) { m = v; mf = q; } }
        for (double w = st / 2; w > f * 0.00005; w /= 2) for (double q : { mf - w, mf + w }) { const double v = line (x, sr, q); if (v > m) { m = v; mf = q; } }
        all += m * m; if (m > best) { best = m; at = 1200 * std::log2 (mf / f); }
    }
    clear = std::sqrt (all * 8) / (rmsOf (x) + 1e-9) ; return at;
}

int main (int argc, char** argv)
{
   #if defined(__SSE2__)
    _mm_setcsr (_mm_getcsr() | 0x8040);
   #endif
    const std::string part = argc > 1 ? argv[1] : "level"; const bool clips = part == "clips"; const int m0 = argc > 2 && ! clips ? std::atoi (argv[2]) : 0, m1 = argc > 3 && ! clips ? std::atoi (argv[3]) : kModels - 1;
    if (part == "gain")                 // what to put in the model table: peaks with the present gains
        for (int m = m0; m <= m1; ++m)
        {
            std::printf ("%d", m); for (int out = 0; out < 2; ++out) for (int note : { 36, 48, 60, 72, 84 }) { float p = 0; for (std::uint32_t s = 1; s < 4; ++s) { Note n (48000, m, note, 100 / 127.0f, s); n.b.dial[3] = out ? 100.0f : 0.0f; p = std::max (p, peakOf (n.take (1.0))); } std::printf (" %.5g", p); } std::puts ("");
        }
    if (part == "gate")     // the low-pass gate (options 1 to 3)
    {
        auto pluck = [] (double sr, int m, int mode, float decay, float colour) { auto n = std::make_unique<Note> (sr, m, 48); n->b.opt[1] = (float) mode; n->b.opt[2] = decay; n->b.opt[3] = colour; return n; };
        auto at = [] (const std::vector<float>& x, double sr, double from, double to) { return db (rmsOf (x, (size_t) (from * sr), (size_t) (to * sr))); };
        auto lasts = [] (const std::vector<float>& x, double sr) { const size_t w = (size_t) (0.01 * sr); double top = 0; size_t end = 0; for (size_t i = 0; i + w < x.size(); i += w) top = std::max (top, rmsOf (x, i, i + w)); for (size_t i = 0; i + w < x.size(); i += w) if (rmsOf (x, i, i + w) > top * 0.0316) end = i + w; return (double) end / sr; };      // seconds until 30 dB down for good
        for (double sr : { 44100.0, 48000.0, 96000.0 })
        {
            const auto p = pluck (sr, 0, 1, 0, 0)->take (6); const auto quick = pluck (sr, 0, 1, -40, 0)->take (6), slow = pluck (sr, 0, 1, 40, 0)->take (12);
            std::printf ("  %.0f Hz: ping lasts %.2f s at 10 %%, %.2f s at 50 %%, %.2f s at 90 %%\n", sr, lasts (quick, sr), lasts (p, sr), lasts (slow, sr));
            check (at (p, sr, 0, 0.1) - at (p, sr, 5, 6) > 40, "a held note on Ping does not fall");
            check (lasts (quick, sr) * 3 < lasts (slow, sr), "Decay hardly changes the length");
        }
        auto hiss = [] (const std::vector<float>& x) { double d = 0, s = 1e-20; for (size_t i = 1; i < 4800; ++i) { d += (double) (x[i] - x[i - 1]) * (x[i] - x[i - 1]); s += (double) x[i] * x[i]; } return std::sqrt (d / s); };
        const double dark = hiss (pluck (48000, 0, 1, 0, -50)->take (0.2)), bright = hiss (pluck (48000, 0, 1, 0, 50)->take (0.2));
        check (bright > 1.3 * dark, "Colour hardly changes the brightness");
        {
            auto n = pluck (48000, 0, 2, -20, 0); const auto held = n->take (2); n->s->release(); const auto after = n->take (4);
            check (std::fabs (at (held, 48000, 0.3, 0.8) - at (held, 48000, 1.5, 2)) < 2, "Held does not hold");
            check (at (held, 48000, 1.5, 2) - at (after, 48000, 3, 4) > 40, "Held does not close after the key");
        }
        {
            auto n = pluck (48000, 0, 1, -20, 0); const auto first = n->take (3); n->b.strikeAt = 0; n->b.strikeVel = 0.9f; const auto again = n->take (0.2);
            check (at (again, 48000, 0, 0.1) - at (first, 48000, 2.8, 3) > 30, "a Strike does not open the gate again");
        }
        for (int m = m0; m <= m1; ++m) for (int mode = 1; mode <= 2; ++mode)
        {
            const auto x = pluck (48000, m, mode, 0, 0)->take (1); bool finite = true; for (float v : x) finite = finite && std::isfinite (v);
            check (finite && peakOf (x) < 1.0f, "gated model is not finite or too loud", kModel[m].name); check (peakOf (x) > 0.003f, "gated model is silent", kModel[m].name);
        }
    }
    if (part == "blend")    // the second output: what Blend does at C4
    {
        std::puts ("rms dBFS at Blend 0 / 50 / 100, and how unlike 0 and 100 are (0 same .. 1 nothing shared)");
        for (int m = m0; m <= m1; ++m)
        {
            std::vector<float> x[3]; for (int k = 0; k < 3; ++k) { Note n (48000, m, 60); n.b.dial[3] = 50.0f * (float) k; x[k] = n.take (1.5); }
            double ab = 0, aa = 1e-20, bb = 1e-20; for (size_t i = 0; i < x[0].size(); ++i) { ab += (double) x[0][i] * x[2][i]; aa += (double) x[0][i] * x[0][i]; bb += (double) x[2][i] * x[2][i]; }
            const double unlike = 1 - std::fabs (ab) / std::sqrt (aa * bb);
            std::printf ("  %-15s %6.1f %6.1f %6.1f   %.2f\n", kModel[m].name, db (rmsOf (x[0])), db (rmsOf (x[1])), db (rmsOf (x[2])), unlike);
            check (unlike > 0.01 || m == 5, "Blend does nothing", kModel[m].name);      // Wave map (5): its second output is the same wave in fewer bits
        }
    }
    if (part == "level") { std::puts ("peak dBFS at C2 C3 C4 C5 C6; at C4 for velocity 20 60 127; aux at C4");
        for (int m = m0; m <= m1; ++m) { std::printf ("  %-15s", kModel[m].name); double lo = 9, hi = -99; for (int note : { 36, 48, 60, 72, 84 }) { const double p = db (peakOf (Note (48000, m, note).take (1.5))); lo = std::min (lo, p); hi = std::max (hi, p); std::printf (" %5.1f", p); } std::printf (" |"); for (int v : { 20, 60, 127 }) std::printf (" %5.1f", db (peakOf (Note (48000, m, 60, (float) v / 127).take (1.5)))); Note a (48000, m, 60); a.b.dial[3] = 100; std::printf (" | %5.1f\n", db (peakOf (a.take (1.5)))); check (lo > -24 && hi < -3, "level", kModel[m].name); } }
    if (part == "pitch") { std::puts ("cents off at C1 .. C7, 48 kHz, then C4 at 44.1, 96, 192 kHz (* = weak pitch, not checked)");
        for (int m = m0; m <= m1; ++m) if (kModel[m].flags & mfPitched)
        {
            std::printf ("  %-15s", kModel[m].name); auto one = [&] (double sr, int note) { Note n (sr, m, note); struct Set { const char* name; float a, b, c; }; static const Set plain[] = { { "Two-tone FM", 50, 0, 0 }, { "Harmonics", 50, 0, 50 }, { "Wave map", 50, 0, 50 }, { "Chords", 0, 0, 50 }, { "String machine", 0, 50, 50 }, { "Saw crowd", 0, 50, 50 }, { "Wandering wave", 50, 50, 0 }, { "Plucked string", 25, 50, 80 }, { "Struck body", 25, 50, 80 }, { "Tower bell", 0, 50, 50 }, { "Bass drum", 0, 0, 90 }, { "Sung vowel", 50, 50, 0 }, { "Six-tone FM", 26, 30, 60 }, { "Chip", 0, 0, 50 }, { "Water rods", 0, 50, 50 } };
                for (const auto& q : plain) if (std::string (q.name) == kModel[m].name) { n.b.dial[0] = q.a; n.b.dial[1] = q.b; n.b.dial[2] = q.c; } n.take (0.15); auto x = n.take (note < 36 ? 1.2 : 0.6); double c; const double off = centsOff (x, sr, n.hz[0], c); std::printf (c < 0.3 ? " %5.1f*" : " %5.1f ", off); const std::string w = kModel[m].name; const double most = w == "String machine" || w == "Chords" ? 5 : w == "Wandering wave" || w == "Brass" ? 4 : w == "Spring web" ? 200 : w == "Water rods" ? 20 : 2;   // a chorus; a random walk, a blown pipe; a wave that turns round, so its partials beat evenly above and below the note
                if (c >= 0.3 && std::fabs (off) > most) { ++bad; std::printf ("!"); } };
            for (int note = 24; note <= 96; note += 12) one (48000, note); std::printf (" |"); for (double sr : { 44100.0, 96000.0, 192000.0 }) one (sr, 60); std::puts (""); std::fflush (stdout);
        } }
    if (part == "safe") { std::puts ("random dials and notes at every rate, 0.35 s each, dials moving: finite, under +4.6 dB (a Strike may add 5), no slow numbers, buffers big enough");
        for (int m = m0; m <= m1; ++m) { float top = 0; for (int k = 0; k < 24; ++k) { osc::Rng r; r.seed ((std::uint32_t) (m * 100 + k)); const double sr = k % 4 == 0 ? 44100 : k % 4 == 1 ? 48000 : k % 4 == 2 ? 96000 : 192000; Note n (sr, m, 12 + r.uni() * 110, r.uni(), (std::uint32_t) k); auto roll = [&] { for (int d = 0; d < kDials; ++d) { const auto& i = dialInfo (eLegion, d, m); const float u = r.uni(); n.b.dial[d] = warp (u < 0.12f ? 0 : u > 0.88f ? 1 : u, i.lo, i.hi, i.centre); } }; roll();
                auto x = n.take (0.35, [&] (Note& q) { if (q.n % 40 == 39) roll(); if (r.uni() < 0.02f) { q.b.strikeAt = (int) (r.uni() * 31); q.b.strikeVel = r.uni(); } if (r.uni() < 0.004f) q.s->choke(); }); bool fine = true; for (float v : x) if (! std::isfinite (v)) fine = false; check (fine, "not a number", kModel[m].name); top = std::max (top, peakOf (x)); const char* f = static_cast<SpiritLegion*> (n.s)->fault(); check (f == nullptr, "buffer", kModel[m].name); }
            check (top < 1.7f, "too loud", kModel[m].name); std::printf ("  %-15s top %5.1f dB\n", kModel[m].name, db (top)); } }
    if (part == "repeat") { auto s = makeSpirit (eLegion); s->prepare (48000, 2); int other = 0;
        for (int m = m0; m <= m1; ++m) { auto a = Note (48000, m, 57, 0.8f, 9, s.get()).take (0.4); Note (48000, (m + 7) % kModels, 40, 0.8f, 3, s.get()).take (0.2); auto c = Note (48000, m, 57, 0.8f, 9, s.get()).take (0.4), e = Note (48000, m, 57, 0.8f, 9).take (0.4); check (a == c, "the same seed gave another note", kModel[m].name); check (a == e, "a fresh object gave another note", kModel[m].name); auto g = Note (48000, m, 57, 0.8f, 10, s.get()).take (0.4); other += a != g; }
        std::printf ("repeat: done; another seed changes %d of %d models\n", other, m1 - m0 + 1); }
    if (part == "switch") { double worst = 0; int wm = 0; for (int m = m0; m <= m1; ++m) { Note n (48000, m, 48); auto x = n.take (0.3); const int to = (m * 7 + 11) % kModels; n.b.opt[0] = (float) to; auto y = n.take (0.02); float jump = 0, was = x.back(), slope = 0; for (size_t i = x.size() - 4000; i + 1 < x.size(); ++i) slope = std::max (slope, std::fabs (x[i + 1] - x[i])); for (size_t i = 0; i < 130; ++i) { jump = std::max (jump, std::fabs (y[i] - was)); was = y[i]; } const double e = db (jump) - std::max (-30.0, db (slope)); if (e > worst) { worst = e; wm = m; } auto z = n.take (0.4); check (rmsOf (z) > 1e-4, "silent after the switch", kModel[to].name); }
        std::printf ("switch: biggest step in the fade against the wave's own (or -30 dB): %+.1f dB (%s)\n", worst, kModel[wm].name); check (worst < 6, "click"); }
    if (part == "dials") { std::puts ("what each dial changes (dB of difference against the note without it, first half second)"); for (int m = m0; m <= m1; ++m) { std::printf ("  %-15s", kModel[m].name); for (int d = 0; d < kDials; ++d) { const auto& i = dialInfo (eLegion, d, m); double most = -99; for (float v : { i.lo, i.hi }) { if (d == 4 && v == 0) continue; Note a (48000, m, 55), c (48000, m, 55); c.b.dial[d] = v; double e = 0, t = 0; for (int k = 0; k < 750; ++k) { a.step(); c.step(); for (int q = 0; q < kBlock; ++q) { e += std::pow (a.l[q] - c.l[q], 2); t += a.l[q] * a.l[q]; } } most = std::max (most, 10 * std::log10 (e / (t + 1e-12) + 1e-9)); } std::printf (" %4.0f", most); if (most < -50 && d != 7) std::printf ("!"); } std::puts (""); } }
    if (part == "bend")     // our own models: the pitch is followed after the note has started, and horns and iron last while the key is down
    {
        for (int m = std::max (m0, kFirstOrganic); m <= m1; ++m)
        {
            const char* w = kModel[m].name; Note a (48000, m, 48), c (48000, m, 48); a.take (0.1); c.take (0.1); for (auto& h : c.hz) h *= 2; const auto x = a.take (0.4), y = c.take (0.4);
            std::vector<float> d (x.size()); for (size_t i = 0; i < x.size(); ++i) d[i] = x[i] - y[i]; const double moved = db (rmsOf (d)) - db (rmsOf (x)); std::printf ("  %-15s bend %+6.1f", w, moved); check (moved > -12, "the pitch is not followed", w);
            if (m == kFirstOrganic + 2 || m == kFirstOrganic + 3) { Note n (48000, m, 48); n.take (0.5); const auto early = n.take (1.0); n.take (6.0); const auto late = n.take (1.0); const double held = db (rmsOf (late)) - db (rmsOf (early)); std::printf ("  held after 7 s %+6.1f", held); check (held > -12, "a held key does not hold", w); }
            std::puts ("");
        }
    }
    if (part == "ties") { std::puts ("Strike: level after against before; FM: change of the loudest band when it starts at 0, at 0.0001 (dB), and the whole at 0.25; Excite: the body fed with a 200 Hz tone");
        for (int m = m0; m <= m1; ++m)
        {
            const char* w = kModel[m].name; const int f = kModel[m].flags; std::printf ("  %-15s", w); { Note n (48000, m, 48), o (48000, m, 48); n.take (1.2); o.take (1.2); n.b.strikeAt = 13; n.b.strikeVel = 0.9f; const double up = db (rmsOf (n.take (0.15))) - db (rmsOf (o.take (0.15))); std::printf (" strike %+6.1f", up); check (up > 0.2, "no strike", w); }
            auto bands = [&] (float amt) { Note a (48000, m, 48), c (48000, m, 48); double most = 0; float p[kBands], q[kBands]; double P[kBands] {}, Q[kBands] {}; for (int k = 0; k < 900; ++k) { for (int i = 0; i < kBlock; ++i) c.fm[i] = amt * (float) std::sin (2 * osc::kPi * 200 * (k * kBlock + i) / 48000.0); if (k > 200) c.b.fm = c.fm; a.step(); c.step(); if (k > 300 && k % 20 == 0) { a.s->bands (p); c.s->bands (q); for (int i = 0; i < kBands; ++i) { P[i] += p[i] * p[i]; Q[i] += q[i] * q[i]; } } } double top = 0; for (double v : P) top = std::max (top, v); for (int i = 0; i < kBands; ++i) if (P[i] > top * 0.001) most = std::max (most, std::fabs (10 * std::log10 (Q[i] / P[i]))); return most; };
            auto diff = [&] (float amt, bool ex) { Note a (48000, m, 48), c (48000, m, 48); double e = 0, t = 0; for (int k = 0; k < 600; ++k) { auto& to = ex ? c.ex : c.fm; for (int i = 0; i < kBlock; ++i) to[i] = amt * (float) std::sin (2 * osc::kPi * 200 * (k * kBlock + i) / 48000.0); (ex ? c.b.excite : c.b.fm) = to; a.step(); c.step(); for (int i = 0; i < kBlock; ++i) { e += std::pow (a.l[i] - c.l[i], 2); t += a.l[i] * a.l[i]; } } return 10 * std::log10 (e / (t + 1e-12) + 1e-12); };
            if (f & mfFm) { const double z = bands (0), s = bands (0.0001f), b = diff (0.25f, false); std::printf (" fm %5.2f %5.2f %6.1f", z, s, b); check (z < 0.6 && s < 0.6, "FM at zero changes the sound", w); check (b > -20, "FM does nothing", w); }
            if (f & mfExcite) { const double b = diff (0.5f, true); std::printf (" excite %6.1f", b); check (diff (0, true) < -100, "Excite at zero jumps", w); check (b > -20, "Excite does nothing", w); } std::puts ("");
        } }
    if (part == "cpu") { std::puts ("one note, % of a core at 48 kHz (best of three)"); std::vector<std::pair<double, int>> all; std::printf ("  one note holds %zu KB\n", (lgn::kObject + lgn::kBuffer + sizeof (SpiritLegion)) / 1024); for (int m = m0; m <= m1; ++m) { double best = 1e9; for (int k = 0; k < 3; ++k) { Note n (48000, m, 48); n.take (0.05); const auto t = std::chrono::steady_clock::now(); for (int q = 0; q < 3000; ++q) n.step(); best = std::min (best, std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count() / 2.0 * 100); } all.push_back ({ best, m }); } std::sort (all.rbegin(), all.rend()); for (auto& a : all) std::printf ("  %.2f %s;", a.first, kModel[a.second].name); std::puts (""); for (double sr : { 44100.0, 96000.0, 192000.0 }) { Note n (sr, 0, 48); const auto t = std::chrono::steady_clock::now(); n.take (2); std::printf ("  Two shapes at %.0f: %.2f %%\n", sr, std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count() * 50); } }
    if (part == "rates") { std::puts ("level and brightness at 44.1, 96, 192 kHz against 48 kHz, dB"); auto bright = [] (const std::vector<float>& x, double sr) { float z = 0, q[4] {}; double s = 0, t = 0; const float k = (float) (1 - std::exp (-2 * osc::kPi * 3000 / sr)), top = (float) (1 - std::exp (-2 * osc::kPi * 8000 / sr)); for (float v : x) { for (float& y : q) v = y += (v - y) * top; z += (v - z) * k; s += (v - z) * (v - z); t += v * v; } return 10 * std::log10 (s / (t + 1e-12) + 1e-9); };
        double wl = 0, wb = 0; for (int m = m0; m <= m1; ++m) { auto ref = Note (48000, m, 48).take (1); for (double sr : { 44100.0, 88200.0, 96000.0, 176400.0, 192000.0 }) { auto x = Note (sr, m, 48).take (1); const double a = db (rmsOf (x)) - db (rmsOf (ref)), c = bright (x, sr) - bright (ref, 48000); wl = std::max (wl, std::fabs (a)); wb = std::max (wb, std::fabs (c)); if (std::fabs (a) > 1 || std::fabs (c) > 1.5) { ++bad; std::printf ("  %s at %.0f: level %+.2f bright %+.2f\n", kModel[m].name, sr, a, c); } } } std::printf ("  most: level %.2f, bright %.2f\n", wl, wb);
        Note n (44100, 2, 100); n.b.dial[0] = n.b.dial[1] = 0; n.take (0.1); auto x = n.take (0.5); const double f = n.hz[0]; double c; std::printf ("  a plain wave at %.0f Hz, 44.1 kHz: %.2f cents\n", f, centsOff (x, 44100, f, c)); }
    if (part == "water")                 // model 41, Water rods
    {
        const int m = 40; check (std::string (kModel[m].name) == "Water rods" && modelGroup (m) == 2, "the model's place");
        auto set = [] (Note& n, float water, float bow, float rods) { n.b.dial[0] = water; n.b.dial[1] = bow; n.b.dial[2] = rods; n.b.dial[4] = 0; };
        double off = 0; for (float bow : { 0.0f, 30.0f, 50.0f, 70.0f }) for (float rods : { 0.0f, 100.0f }) for (int note : { 36, 48, 60, 72, 84 }) { Note n (48000, m, note); set (n, 0, bow, rods); n.take (0.4); auto x = n.take (0.6); double c; const double d = std::fabs (centsOff (x, 48000, n.hz[0], c)); off = std::max (off, d); }
        std::printf ("  pitch at Water 0, soft to hard bow, C2..C6: worst %.1f cents\n", off); check (off < 20, "pitch");
        auto moved = [&] (float water) { Note n (48000, m, 60); set (n, water, 40, 50); n.take (0.8); double lo = 1e9, hi = -1e9; for (int k = 0; k < 24; ++k) { auto x = n.take (0.25); int z = 0; double a = -1, b = 0; float y = 0, was = 0; for (size_t i = 0; i < x.size(); ++i) { y += (x[i] - y) * 0.03f; if (was <= 0 && y > 0) { const double t = i - 1 + was / (was - y); if (a < 0) a = t; else { b = t; ++z; } } was = y; } if (z > 4) { const double c = 1200 * std::log2 (48000.0 * z / (b - a) / n.hz[0]); lo = std::min (lo, c); hi = std::max (hi, c); } } return hi - lo; };
        const double still = moved (0), slosh = moved (100); std::printf ("  the pitch's range over 6 s: %.0f cents still, %.0f at Water 100\n", still, slosh); check (slosh > 100 && slosh > 4 * still, "water does not bend");
        { Note n (48000, m, 48); set (n, 20, 50, 50); n.take (3); auto held = n.take (0.5); n.s->release(); n.take (0.1); auto a = n.take (0.5); n.take (3); auto b = n.take (0.5); std::printf ("  held %.1f dB, after release %.1f, 3.5 s later %.1f\n", db (rmsOf (held)), db (rmsOf (a)), db (rmsOf (b))); check (rmsOf (a) > 0.01 && rmsOf (b) < 0.6 * rmsOf (a), "release does not ring out"); }
        { int late = 0; for (std::uint32_t q = 1; q <= 40; ++q) { Note n (48000, m, 48, 0.3f, q); late += db (rmsOf (n.take (0.1))) < -45; } std::printf ("  soft bow: %d of 40 notes hesitate\n", late); check (late > 3 && late < 40, "the start"); }
        { Note n (48000, m, 60), o (48000, m, 60); set (n, 0, 0, 50); set (o, 0, 0, 50); n.take (6); o.take (6); for (int k = 0; k < 1500; ++k) { for (int i = 0; i < kBlock; ++i) n.ex[i] = 0.7f * (float) std::sin (2 * osc::kPi * n.hz[0] * (k * kBlock + i) / 48000.0); n.b.excite = n.ex; n.step(); o.step(); } auto x = n.take (0.3), y = o.take (0.3); std::printf ("  Excite on a rung-out mallet note: %.1f dB against %.1f without\n", db (rmsOf (x)), db (rmsOf (y))); check (rmsOf (x) > 3 * rmsOf (y) && peakOf (x) < 1.0f, "Excite does not bow"); }
        double best = 1e9; for (int k = 0; k < 3; ++k) { std::vector<std::unique_ptr<Note>> v; for (int q = 0; q < 5; ++q) v.push_back (std::make_unique<Note> (48000, m, 48 + q, 0.9f, (std::uint32_t) q + 1)); for (auto& n : v) { set (*n, 60, 90, 60); n->take (0.3); } const auto t = std::chrono::steady_clock::now(); for (int q = 0; q < 1500; ++q) for (auto& n : v) n->step(); best = std::min (best, std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count() * 100); }
        std::printf ("  five keys at once: %.1f %% of a core\n", best); check (best < 15, "cpu");
    }
    if (clips) for (int m = 0; m < kModels; ++m)
    {
        std::vector<float> o; const int notes[3] = { 36, 48, 60 }; for (int k = 0; k < 3; ++k) { Note n (48000, m, notes[k]); n.b.dial[9] = 40; auto one = [&] (Note& q) { const float t = (float) q.n * kBlock / 48000; q.b.dial[1] = 35 + 40 * t; q.b.dial[2] = 60 - 25 * t; }; for (int q = 0; q < 1500; ++q) { one (n); n.step(); const float g = std::min (1.0f, (1500 - q) / 120.0f); for (int i = 0; i < kBlock; ++i) { o.push_back (n.l[i] * g); o.push_back (n.r[i] * g); } } }
        std::string name = std::string (argc > 2 ? argv[2] : ".") + "/" + (m < 10 ? "0" : "") + std::to_string (m) + "_" + kModel[m].name + ".wav"; for (auto& c : name) if (c == ' ') c = '_'; std::FILE* f = std::fopen (name.c_str(), "wb"); if (f == nullptr) return 1;
        auto u32 = [f] (std::uint32_t v) { std::fwrite (&v, 4, 1, f); }; auto u16 = [f] (std::uint16_t v) { std::fwrite (&v, 2, 1, f); }; const auto bytes = (std::uint32_t) (o.size() * 2); std::fwrite ("RIFF", 1, 4, f); u32 (36 + bytes); std::fwrite ("WAVEfmt ", 1, 8, f); u32 (16); u16 (1); u16 (2); u32 (48000); u32 (192000); u16 (4); u16 (16); std::fwrite ("data", 1, 4, f); u32 (bytes); for (float v : o) u16 ((std::uint16_t) (std::int16_t) (osc::clampf (v, -1, 1) * 32767)); std::fclose (f);
    }
    (void) wide; std::printf ("%s: %s\n", part.c_str(), bad ? "FAILED" : "ok"); return bad != 0;
}
