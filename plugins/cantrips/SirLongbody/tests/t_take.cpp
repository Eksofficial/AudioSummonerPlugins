// What ARM INPUT leaves in the memory: silence gone at both ends, no clicks at the edges, attacks untouched.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips/SirLongbody/Source plugins/cantrips/SirLongbody/tests/t_take.cpp
#include "SirLongbodyDsp.h"
#include <chrono>
#include <cstdio>
#include <functional>
using namespace slb;
static int fails = 0;
static void check (bool ok, const char* w, double v) { printf ("  %s %s (%.4g)\n", ok ? "ok  " : "FAIL", w, v); if (! ok) ++fails; }

struct Take { std::vector<float> L, R; double finishMs = 0; };
// runs x(t) for secs (armed at armAt; ARM pressed again at stopAt if > 0) and returns the take
static Take record (double sr, double secs, const std::function<double (double)>& x, double armAt = 0.3, double stopAt = 0, double gl = 1, double gr = 1)
{
    Dsp d; d.prepare (sr);
    std::vector<float> p (kNumParams); for (int i = 0; i < kNumParams; ++i) p[(size_t) i] = kParams[i].def;
    d.setParams (p.data());
    double o[8]; Take t; Dsp::View v;
    const int n = (int) (secs * sr), a = (int) (armAt * sr), s = (int) (stopAt * sr);
    for (int i = 0; i < n; ++i)
    {
        if (i == a || (s > 0 && i == s)) d.command (cmdArm);
        const double y = x (i / sr);
        if (s > 0 && i == s)
        {
            const auto t0 = std::chrono::steady_clock::now();
            d.process (y * gl, y * gr, o);
            t.finishMs = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
        }
        else d.process (y * gl, y * gr, o);
    }
    d.fillView (v);
    if (v.recording || v.captures != 1) { printf ("  (captures %d)\n", v.captures); return t; }
    const int len = (int) d.memMeta()[0];
    t.L.assign (d.memAudio().begin(), d.memAudio().begin() + len);
    t.R.assign (d.memAudio().begin() + d.memSlotCap(), d.memAudio().begin() + d.memSlotCap() + len);
    return t;
}
// clicks: the loudest thing above 4 kHz in the outer 30 ms (silence around the file), in dB under the sound's peak
static double edgeClick (const std::vector<float>& a, double sr, bool endOnly = false)
{
    if (a.empty()) return 99;
    const int w = (int) (0.03 * sr), pad = (int) (0.005 * sr), n = (int) a.size();
    const double k = 1.0 - std::exp (-6.283185307179586 * 4000.0 / sr);
    double pk = 1e-12, e = 0, z[4] = {};
    for (float x : a) pk = std::max (pk, (double) std::abs (x));
    for (int i = -pad; i < n + pad; ++i)
    {
        double x = i >= 0 && i < n ? a[(size_t) i] : 0.0;
        for (double& q : z) { q += (x - q) * k; x -= q; }
        if ((i < w && ! endOnly) || i > n - w) e = std::max (e, std::abs (x));
    }
    return 20 * std::log10 (e / pk + 1e-12);
}
int main()
{
    const double pi2 = 6.283185307179586;
    unsigned int s = 1; auto noise = [&s] { s = s * 1664525u + 1013904223u; return (s >> 8) / 8388608.0 - 1.0; };
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        printf ("%.0f Hz\n", sr);
        { const auto t = record (sr, 3, [&] (double x) { return x < 0.8 ? 0.0 : 0.5 * std::sin (pi2 * 110 * x); }, 1.0021, 2.0013);
          const double c = edgeClick (t.L, sr); check (c < -60, "armed and stopped in the middle of a tone: click at the edges, dB", c);
          if (sr < 50000.0 && ! t.L.empty())
              for (double st : { 1.0, 4.0 })   // (4x: the vocoder's window spreads the start a little, about -50; a step is -40 and up)
              {
                  std::atomic<bool> cancel { false }; RenderSettings rs; rs.stretch = st;
                  auto a = analyse (t.L.data(), t.R.data(), (int) t.L.size(), sr, cancel);
                  auto r = renderStretch (t.L.data(), t.R.data(), (int) t.L.size(), sr, *a, rs, cancel);
                  const double e = edgeClick (r->L, sr); check (e < (st > 1 ? -45 : -60), st > 1 ? "  stretched 4x" : "  at 1x", e);
              } }
        { const auto t = record (sr, 5, [&] (double x) { const double u = x - 1; return u < 0 || u > 1 ? 0.0 : 0.5 * std::cos (pi2 * 200 * u) * std::exp (-u * 2); });
          const double len = t.L.size() / sr; check (len > 1.0 && len < 1.035, "hard-edged 1 s sound: length", len);
          double err = 1e9;   // the attack: found again sample for sample
          for (size_t off = 0; off < t.L.size() && off < (size_t) (0.02 * sr); ++off) { double e = 0; for (int i = 0; i < (int) (0.05 * sr); ++i) e = std::max (e, std::abs (t.L[off + (size_t) i] - 0.5 * std::cos (pi2 * 200 * i / sr) * std::exp (-i / sr * 2))); err = std::min (err, e); }
          check (err < 1e-3, "  its attack is untouched: largest error", err); }
        { const auto t = record (sr, 6, [&] (double x) { if (x > 1 && x < 1.004) return 0.01 * noise(); if (x > 1.9 && x < 2.9) return 0.5 * std::sin (pi2 * 220 * x); if (x > 3.7 && x < 3.704) return 0.01 * noise(); return 0.0; });
          const double len = t.L.size() / sr; check (len < 1.05 && len > 1.0, "blips 0.9 s before and 0.8 s after a 1 s sound: length", len); }
        { const auto t = record (sr, 6, [&] (double x) { const bool b = (x > 1 && x < 1.01) || (x > 1.5 && x < 1.51); return b ? 0.2 * noise() : (x > 2 && x < 2.5 ? 0.5 * std::sin (pi2 * 220 * x) : 0.0); });
          const double len = t.L.size() / sr; check (len > 1.5 && len < 1.55, "real clicks (8 dB under the peak) stay: length", len); }
        { const auto t = record (sr, 6, [&] (double x) { return 0.003 * noise() + (x > 2.5 && x < 3.5 ? 0.4 * std::sin (pi2 * 300 * x) : 0.0); }, 2.2);
          const double len = t.L.size() / sr; check (len > 1.0 && len < 1.06, "1 s sound over hiss: length", len); }
        { const auto t = record (sr, 6, [&] (double x) { const double u = x - 1; return u < 0 ? 0.0 : 0.5 * std::exp (-u * 4) * std::sin (pi2 * 250 * u); }, 0.3);
          const double len = t.L.size() / sr; check (len > 1.45 && len < 1.62, "a ring-out keeps its tail to about -54 dB: length", len);
          const double c = edgeClick (t.L, sr, true); check (c < -60, "  and ends without a click, dB", c); }
        { const auto t = record (sr, 5, [&] (double x) { return x > 1 && x < 2 ? 0.5 * std::sin (pi2 * 220 * x) : 0.0; }, 0.3, 0, 0, 1);
          check (t.R.size() / sr > 1.0 && t.R.size() / sr < 1.035, "right channel only: length", t.R.size() / sr); }
        { const auto t = record (sr, 5, [&] (double x) { return x > 1 && x < 1.0008 ? 0.9 : 0.0; });
          check (t.L.size() / sr > 0.005 && t.L.size() / sr < 0.04, "a single tick is kept: length", t.L.size() / sr); }
        { const auto t = record (sr, 29.5, [&] (double x) { return (x > 1 && x < 1.004) ? 0.01 * noise() : (x > 2 ? 0.5 * std::sin (pi2 * 220 * x) : 0.0); }, 0.3, 29.4);
          check (t.L.size() / sr > 27.39 && t.L.size() / sr < 27.43, "a 27 s take with its start trimmed: length", t.L.size() / sr);
          printf ("       the sample that finishes it took %.2f ms\n", t.finishMs); }
    }
    // the start fade of the stretch must not soften a hit: its first 10 ms keep their peak
    for (double at : { 0.0, 0.005, 0.008, 0.012 }) for (double st : { 0.25, 0.5, 2.0, 4.0, 8.0 })
    {
        const double sr = 48000; const int n = (int) (0.8 * sr), h = (int) (at * sr);
        double d = 0.0;
        for (unsigned int sd = 1; sd <= 8; ++sd)   // the mean over eight noise bursts
        {
        s = sd * 7919u;
        std::vector<float> x ((size_t) n, 0.0f);
        for (int i = h; i < n; ++i) { const double u = (i - h) / sr; x[(size_t) i] = (float) (0.6 * std::cos (pi2 * 180 * u) * std::exp (-u * 14) + 0.3 * noise() * std::exp (-u * 120)); }
        std::atomic<bool> cancel { false }; RenderSettings rs; rs.stretch = st; rs.voice = 1;
        auto a = analyse (x.data(), x.data(), n, sr, cancel); auto r = renderStretch (x.data(), x.data(), n, sr, *a, rs, cancel);
        double pi = 0, po = 0; const int w = (int) (0.01 * sr), ow = (int) ((at * std::max (1.0, st) + 0.01) * sr);
        for (int i = 0; i < h + w; ++i) pi = std::max (pi, (double) std::abs (x[(size_t) i]));
        for (int i = 0; i < ow && i < (int) r->L.size(); ++i) po = std::max (po, (double) std::abs (r->L[(size_t) i]));
        d += 20 * std::log10 (po / pi) / 8.0;
        }
        char t[96]; snprintf (t, sizeof t, "a hit %.1f ms in, stretched %.2fx, keeps its peak, dB", at * 1000, st);
        check (d > -4.0, t, d);   // (1.15.2 gave -3.4 at worst with its 12 ms lead-in)
    }
    printf ("\n%d failed\n", fails); return fails ? 1 : 0;
}
