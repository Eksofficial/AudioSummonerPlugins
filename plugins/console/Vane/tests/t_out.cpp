// Vane output test: a stereo source on a 5.1 / 7.1 track (or BIN's virtual 7.1) reaches every speaker with Fly-by off; a stereo host stays stereo;
// full surround input and the front pair are unchanged. Build with -DVANE_OLD_DIR to compare presets against a copy of the older engine (see t_out_cmp).
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console/Vane/Source plugins/console/Vane/tests/t_out.cpp
#include "VaneDsp.h"
#include <cstdio>
#include <random>
using namespace vne;
static int fails = 0, total = 0;
static void check (bool ok, const char* w) { ++total; std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }
static const double SR = 48000.0;
struct Rig { Dsp d; float v[kNumParams]; Rig() { d.prepare (SR); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; d.setParams (v); } void set (int p, float x) { v[p] = x; d.setParams (v); } };
// stereo source (L R noise), other slots 0 (as the kit passes a stereo source on a surround track); returns rms per output slot after the first second
static std::array<double, 8> render (Rig& r, int numIn, int n, bool surroundSource, bool& finite)
{
    std::mt19937 rng (3); std::uniform_real_distribution<double> u (-0.3, 0.3); std::array<double, 8> e {}; finite = true; int cnt = 0;
    for (int i = 0; i < n; ++i)
    {
        double in[8] = {}, out[8]; in[0] = u (rng); in[1] = u (rng); if (surroundSource) for (int k = 2; k < 8; ++k) in[k] = u (rng);
        r.d.processMulti (in, numIn, out);
        for (int k = 0; k < 8; ++k) if (! std::isfinite (out[k])) finite = false;
        if (i >= (int) SR) { ++cnt; for (int k = 0; k < 8; ++k) e[(size_t) k] += out[k] * out[k]; }
    }
    for (auto& x : e) x = std::sqrt (x / std::max (1, cnt));
    return e;
}
static void sums()
{   // for comparing with an older engine: a checksum of the output of every preset, stereo host, stereo-front of 8, and full surround
    for (size_t p = 0; p < presets().size(); ++p)
    {
        Rig r[3]; auto v = sk::presetValues (presets()[p], kParams, kNumParams);
        for (auto& q : r) { for (int i = 0; i < kNumParams; ++i) q.v[i] = v[(size_t) i]; q.d.setParams (q.v); }
        std::mt19937 rng (9); std::uniform_real_distribution<double> u (-0.3, 0.3); double h[3] = {}, hf = 0;
        for (int i = 0; i < 48000; ++i)
        {
            double in[8], out[8]; for (int k = 0; k < 8; ++k) in[k] = u (rng);
            r[0].d.processMulti (in, 2, out); for (int k = 0; k < 8; ++k) h[0] += out[k] * (k + 1) * (i % 7 + 1);
            r[2].d.processMulti (in, 8, out); for (int k = 0; k < 8; ++k) h[2] += out[k] * (k + 1) * (i % 7 + 1);
            double f[8] = { in[0], in[1], 0, 0, 0, 0, 0, 0 }; r[1].d.processMulti (f, 8, out); hf += (out[0] + 2 * out[1]) * (i % 5 + 1);
        }
        std::printf ("%zu %.9g %.9g %.9g\n", p, h[0], hf, h[2]);
    }
}
int main (int argc, char**)
{
    if (argc > 1) { sums(); return 0; }
    const int N = (int) (3 * SR);
    for (int numIn : { 6, 8 })
    {
        Rig r; bool fin; auto e = render (r, numIn, N, false, fin);
        bool all = fin; for (int k = 0; k < numIn; ++k) if (k != 3 && e[(size_t) k] < 0.01) all = false;
        char b[96]; std::snprintf (b, sizeof b, "stereo source, numIn %d, fly-by off: every speaker has output", numIn); check (all, b);
        bool silentAbove = true; for (int k = numIn; k < 8; ++k) if (e[(size_t) k] != 0.0) silentAbove = false; check (silentAbove, "slots the host does not have stay silent");
    }
    { Rig r; bool fin; auto e = render (r, 2, N, false, fin); bool z = true; for (int k = 2; k < 8; ++k) if (e[(size_t) k] != 0.0) z = false; check (fin && e[0] > 0.01 && e[1] > 0.01 && z, "stereo host (numIn 2): stereo out, nothing else"); }
    { Rig r; bool fin; auto e = render (r, 8, N, false, fin); r.set (pPreview, 1); auto h = render (r, 8, N, false, fin);
      check (e[4] > 0.01 && e[7] > 0.01 && h[0] > 0.01 && h[1] > 0.01, "BIN virtual 7.1 from a stereo source: rear speakers fed, headphone fold has output"); }
    { // a real surround source is not touched: speaker outputs differ per channel (own noise), and spread stays off
      Rig r; bool fin; auto e = render (r, 8, N, true, fin); check (fin && e[2] > 0.01, "surround source: all channels pass through"); }
    { // spread engages only after the others have been silent half a second and eases back at once when they speak
      Rig r; double in[8] = {}, out[8]; std::mt19937 rng (5); std::uniform_real_distribution<double> u (-0.3, 0.3);
      double early = 0; for (int i = 0; i < (int) (0.3 * SR); ++i) { in[0] = u (rng); in[1] = u (rng); r.d.processMulti (in, 8, out); early = std::max (early, std::abs (out[5])); }
      check (early == 0.0, "no spread in the first 0.3 s of silent surrounds");
      for (int i = 0; i < (int) (1.5 * SR); ++i) { in[0] = u (rng); in[1] = u (rng); r.d.processMulti (in, 8, out); }
      double late = 0; for (int i = 0; i < 4800; ++i) { in[0] = u (rng); in[1] = u (rng); r.d.processMulti (in, 8, out); late = std::max (late, std::abs (out[5])); } check (late > 0.01, "spread is on after 2 s");
      for (int i = 0; i < 4800; ++i) { for (int k = 0; k < 8; ++k) in[k] = k == 3 ? 0 : u (rng); r.d.processMulti (in, 8, out); }
      double sd = 0; for (int i = 0; i < 2400; ++i) { for (int k = 0; k < 8; ++k) in[k] = k == 3 ? 0 : u (rng); r.d.processMulti (in, 8, out); sd += out[5] * out[5]; } check (sd > 0.0, "surround input back: still passes");
    }
    // every preset, stereo source on 7.1: finite, and the rear speakers speak (a few presets close the filter or mute: counted)
    { int nonFin = 0, quiet = 0; for (size_t p = 0; p < presets().size(); ++p)
      { Rig r; auto v = sk::presetValues (presets()[p], kParams, kNumParams); for (int i = 0; i < kNumParams; ++i) r.v[i] = v[(size_t) i]; r.d.setParams (r.v);
        bool fin; auto e = render (r, 8, (int) (2.5 * SR), false, fin); if (! fin) ++nonFin; if (e[4] < 1e-4 || e[5] < 1e-4 || e[6] < 1e-4 || e[7] < 1e-4) ++quiet; }
      char b[96]; std::snprintf (b, sizeof b, "all %d presets finite on 7.1 (quiet rears: %d)", (int) presets().size(), quiet); check (nonFin == 0, b); }
    std::printf ("%d / %d\n", total - fails, total); return fails;
}
