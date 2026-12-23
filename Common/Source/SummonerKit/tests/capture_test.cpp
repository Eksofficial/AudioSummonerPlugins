// ARM INPUT (SkCapture.h): the clean mode (setTidy), and that a recorder without it is bit-identical to the one before.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit Common/Source/SummonerKit/tests/capture_test.cpp
// (with -DOLD_CAPTURE='"path/to/old/SkCapture.h, its namespace renamed to skold"' it also compares with that old header)
#include "SkCapture.h"
#ifdef OLD_CAPTURE
 #include OLD_CAPTURE
#endif
#include <chrono>
#include <cstdio>
#include <functional>
static int fails = 0;
static void check (bool ok, const char* w, double v) { printf ("  %s %s (%.4g)\n", ok ? "ok  " : "FAIL", w, v); if (! ok) ++fails; }
using Fn = std::function<double (double)>;
struct Take { std::vector<float> a; int captures = 0; bool armed = false, rec = false; };
// guard: only fed while armed (how the plugins called it without the clean mode)
template <class C> static Take run (C& c, double sr, double secs, const Fn& x, double armAt, bool guard, double lockFrom = -1, double lockTo = -1)
{
    std::vector<float> a ((size_t) (6 * sr)), m (3);
    for (int i = 0; i < (int) (secs * sr); ++i)
    {
        const double t = i / sr; if (i == (int) (armAt * sr)) c.toggle();
        const double v = x (t); if (guard && ! (c.armed || c.recording)) continue;
        c.process (v, ! (t >= lockFrom && t < lockTo), a.data(), m.data(), (int) a.size());
    }
    Take t; t.a.assign (a.begin(), a.begin() + (int) m[0]); t.captures = c.captures; t.armed = c.armed; t.rec = c.recording; return t;
}
static double edge (const std::vector<float>& a, double sr)   // the loudest thing above 4 kHz in the outer 25 ms, dB under the peak
{
    if (a.empty()) return 99;
    const int w = (int) (0.025 * sr), n = (int) a.size(), pad = (int) (0.005 * sr); const double k = 1.0 - std::exp (-6.283185307179586 * 4000.0 / sr);
    double pk = 1e-12, e = 0, z[4] = {}; for (float x : a) pk = std::max (pk, (double) std::abs (x));
    for (int i = -pad; i < n + pad; ++i) { double x = i >= 0 && i < n ? a[(size_t) i] : 0.0; for (double& q : z) { q += (x - q) * k; x -= q; } if (i < w || i > n - w) e = std::max (e, std::abs (x)); }
    return 20 * std::log10 (e / pk + 1e-12);
}
int main (int argc, char** argv)
{
    const double pi2 = 6.283185307179586; const bool tidy = argc < 2;   // any argument: run the old mode through the same cases
    unsigned s = 1; auto noise = [&s] { s = s * 1664525u + 1013904223u; return (s >> 8) / 8388608.0 - 1.0; };
    auto tone = [&] (double t, double a, double b, double f, double g) { return t >= a && t < b ? g * std::sin (pi2 * f * t) : 0.0; };
    // the same with soft 10 ms ends of its own (a tone that just stops has a corner there)
    auto soft = [&] (double t, double a, double b, double f, double g) { const double e = std::min (1.0, std::max (0.0, std::min (t - a, b - t) / 0.01)); return tone (t, a, b, f, g) * (0.5 - 0.5 * std::cos (0.5 * pi2 * e)); };
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        printf ("%.0f Hz\n", sr);
        auto rec = [&] (double secs, const Fn& x, double arm, double l0 = -1, double l1 = -1) { sk::Capture c; c.prepare (sr, 6.0); c.setTidy (tidy); return run (c, sr, secs, x, arm, ! tidy, l0, l1); };
        { auto t = rec (4, [&] (double x) { return tone (x, 1, 2, 300, 0.5); }, 0.5); check (std::abs (t.a.size() / sr - 1.026) < 0.012, "a 1 s sound: length", t.a.size() / sr); }
        { auto t = rec (4, [&] (double x) { return soft (x, 0.5, 2.0, 110, 0.5); }, 1.0021); check (edge (t.a, sr) < -60, "armed inside a tone: click at the edges, dB", edge (t.a, sr)); check (t.captures == 1 && t.a.size() / sr > 0.9, "  and it records at once: length", t.a.size() / sr); }
        { auto t = rec (9, [&] (double x) { return soft (x, 1, 9, 110, 0.5); }, 0.5); check (edge (t.a, sr) < -60 && t.a.size() / sr > 5.9, "cut at the 6 s limit: click at the edges, dB", edge (t.a, sr)); }
        for (double db : { -60.0, -50.0, -42.0, -36.0 })
        { const double g = std::pow (10, db / 20) * 1.732; auto t = rec (9, [&] (double x) { return g * noise() + tone (x, 4, 5, 300, 0.5); }, 3.0);
          char w[80]; snprintf (w, sizeof w, "a 1 s sound on a track with noise at %.0f dB: length", db); check (std::abs (t.a.size() / sr - 1.026) < 0.012 && t.captures == 1, w, t.a.size() / sr); }
        { const double g = 0.012; auto t = rec (9, [&] (double x) { return x < 2 ? 0.0 : g * noise() + tone (x, 3.5, 4.5, 300, 0.5); }, 1.0); check (std::abs (t.a.size() / sr - 1.026) < 0.02, "noise that starts with the clip, the sound 1.5 s later: length", t.a.size() / sr); }
        { auto t = rec (6, [&] (double x) { return x >= 1 && x < 1.004 ? 0.02 * noise() : tone (x, 2.5, 3.5, 300, 0.5); }, 0.5); check (std::abs (t.a.size() / sr - 1.026) < 0.012 && ! t.armed, "a quiet tick 1.5 s before the sound: length", t.a.size() / sr); }
        { auto t = rec (4, [&] (double x) { return x >= 1 && x < 1.004 ? 0.3 * noise() : 0.0; }, 0.5); check (t.captures == 1 && ! t.armed && t.a.size() / sr < 0.04, "a real short click is a sound: length", t.a.size() / sr); }
        { auto t = rec (6, [&] (double) { return 0.3 * noise(); }, 3.0); check (t.captures == 0 && t.rec, "music that never pauses: recording after 3 s", t.rec); }
        { auto f = [&] (double x) { return x < 1 ? 0.0 : 0.6 * std::cos (pi2 * 200 * (x - 1)) * std::exp (-(x - 1) * 10); }; auto t = rec (4, f, 0.5); const int i0 = (int) std::ceil (sr - 1e-6);
          double err = 1e9; for (size_t o = 0; o < (size_t) (0.02 * sr) && o + (size_t) (0.05 * sr) < t.a.size(); ++o) { double e = 0; for (int i = 0; i < (int) (0.05 * sr); ++i) e = std::max (e, std::abs (t.a[o + (size_t) i] - f ((i0 + i) / sr))); err = std::min (err, e); }
          check (err < 1e-3, "a hard attack is untouched: largest error", err); }
        { auto t = rec (4, [&] (double x) { return tone (x, 1, 2, 300, 0.5); }, 0.5, 1.4, 1.5); check (std::abs (t.a.size() / sr - 1.026) < 0.012, "a save in the middle of a take: length", t.a.size() / sr); }
        { auto t = rec (4, [&] (double x) { return x > 0.1 && x < 0.1001 ? NAN : tone (x, 1, 2, 300, 0.5); }, 0.5); check (std::abs (t.a.size() / sr - 1.026) < 0.012, "a broken sample before the take: length", t.a.size() / sr); }
    }
    { sk::Capture c; c.prepare (48000, 6); c.setTidy (true); std::vector<float> a (288000), m (3); volatile double q = 0; const auto t0 = std::chrono::steady_clock::now();
      for (int i = 0; i < 4800000; ++i) c.process (0.1 * noise(), true, a.data(), m.data(), 288000);
      q = c.progress();
      printf ("always listening costs %.2f %% of a core at 48 kHz\n", std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count()); (void) q; }
   #ifdef OLD_CAPTURE
    {
        bool same = true; int caps = 0;
        for (int it = 0; it < 24; ++it)
        {
            const double sr = it & 1 ? 48000 : 96000, g = 0.002 * it; unsigned z = 77u + (unsigned) it; std::vector<double> x ((size_t) (8 * sr));
            for (size_t i = 0; i < x.size(); ++i) { z = z * 1664525u + 1013904223u; const double t = i / sr; x[i] = g * ((z >> 8) / 8388608.0 - 1) + tone (t, 1 + 0.1 * it, 2 + 0.15 * it, 100 + 40 * it, 0.03 * it); }
            sk::Capture n; skold::Capture o; n.prepare (sr, 3); o.prepare (sr, 3); size_t i = 0, j = 0;
            auto a = run (n, sr, 8, [&] (double) { return x[i++]; }, 0.5, it % 3 != 0, 1.6, 1.7), b = run (o, sr, 8, [&] (double) { return x[j++]; }, 0.5, it % 3 != 0, 1.6, 1.7);
            same = same && a.a == b.a && a.captures == b.captures && a.armed == b.armed; caps += b.captures;
        }
        check (same && caps > 5, "without setTidy: bit-identical to the old recorder (takes compared)", caps);
    }
   #endif
    printf ("\n%d failed\n", fails); return fails ? 1 : 0;
}
