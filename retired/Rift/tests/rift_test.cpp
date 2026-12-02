// Offline test of Rift's engine. g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Rift/Source plugins/cantrips3/Rift/tests/rift_test.cpp
#include "RiftDsp.h"
#include <chrono>
#include <memory>
#include <cstdio>
#include <random>

using namespace rft;
static int fails = 0;
static void check (bool ok, const char* what, double a = 0, double b = 0) { std::printf ("%s %s (%.4g, %.4g)\n", ok ? "ok  " : "FAIL", what, a, b); if (! ok) ++fails; }

struct Result { double lRms, rRms, mRms, sRms; bool finite = true; double peak = 0; Dsp::View v; };
// render n samples through a fresh engine; gen fills inL, inR
template <class G> static Result run (const float* p, G gen, int n = 96000, int skip = 24000)
{
    Dsp d; d.prepare (48000.0); d.setParams (p);
    Result r {}; double sl = 0, sr = 0, sm = 0, ss = 0; int cnt = 0;
    const int lat = d.getLatencySamples();
    for (int i = 0; i < n; ++i)
    {
        double a, b; gen (i, a, b);
        double o[sk::MaxOut]; d.process (a, b, o);
        if (! std::isfinite (o[0]) || ! std::isfinite (o[1])) r.finite = false;
        r.peak = std::max (r.peak, std::max (std::abs (o[0]), std::abs (o[1])));
        if (i >= skip) { sl += o[0] * o[0]; sr += o[1] * o[1]; const double m = 0.5 * (o[0] + o[1]), s = 0.5 * (o[0] - o[1]); sm += m * m; ss += s * s; ++cnt; }
    }
    (void) lat;
    r.lRms = std::sqrt (sl / cnt); r.rRms = std::sqrt (sr / cnt); r.mRms = std::sqrt (sm / cnt); r.sRms = std::sqrt (ss / cnt);
    d.fillView (r.v);
    return r;
}
static void defaults (float* p) { for (int i = 0; i < kNumParams; ++i) p[i] = kParams[i].def; p[pMatch] = 0.0f; }   // Match Level is tested on its own below

static const float* kParamsDefaultFlat() { static float f[kNumParams]; for (int i = 0; i < kNumParams; ++i) f[i] = kParams[i].def; f[pMatch] = 0.0f; return f; }

int main()
{
    std::mt19937 rng (7); std::normal_distribution<double> nd (0.0, 0.1);
    auto noiseStereo = [&] (int, double& a, double& b) { const double m = nd (rng), s = 0.4 * nd (rng); a = m + s; b = m - s; };
    auto noiseMono = [&] (int, double& a, double& b) { a = b = nd (rng); };

    float p[kNumParams]; defaults (p);

    // 1. flat curve: output equals input (after the limiter's latency); here compare energies and spread
    { Dsp d; d.prepare (48000.0); d.setParams (p); const int lat = d.getLatencySamples();
      std::vector<double> inL, inR, outL, outR; std::mt19937 r2 (3); std::normal_distribution<double> n2 (0.0, 0.1);
      for (int i = 0; i < 48000; ++i) { const double m = n2 (r2), s = 0.4 * n2 (r2); const double a = m + s, b = m - s; inL.push_back (a); inR.push_back (b); double o[sk::MaxOut]; d.process (a, b, o); outL.push_back (o[0]); outR.push_back (o[1]); }
      double err = 0; for (int i = 4800; i < 48000 - lat; ++i) err = std::max (err, std::max (std::abs (outL[(size_t) i + lat] - inL[(size_t) i]), std::abs (outR[(size_t) i + lat] - inR[(size_t) i])));
      check (err < 1.0e-9, "flat curve passes the input exactly (max error)", err); }

    // 1b. the filter bank is flat in level: every band 101 %, tones from 40 Hz to 15 kHz come out at the input level (M path), and L/R stay in step
    { float q[kNumParams]; defaults (q); for (int k = 0; k < kBands; ++k) q[pW0 + k] = 101; q[pWard] = 0; double worst = 0, wf = 0;
      for (double hz = 40; hz < 15000; hz *= 1.12)
      { const auto r = run (q, [&] (int i, double& x, double& y) { x = y = 0.2 * std::sin (6.283185307 * hz * i / 48000.0); }, 48000, 24000);
        const double db = 20.0 * std::log10 (r.mRms / (0.2 / std::sqrt (2.0))); if (std::abs (db) > std::abs (worst)) { worst = db; wf = hz; } }
      check (std::abs (worst) < 0.6, "the bands add back flat (worst error in dB, at Hz)", worst, wf); }

    // 1c. 1.2.0: the width curve widens a mono source (before, it had no sides to scale and did nothing unless Conjure was up)
    { float q[kNumParams]; defaults (q); for (int k = 0; k < kBands; ++k) q[pW0 + k] = 160; q[pAnchor] = 0; q[pConjure] = 0;
      const auto r = run (q, noiseMono, 96000, 24000);
      check (r.sRms > 0.15 * r.mRms, "a mono source gets sides from the width curve (S against M)", r.sRms, r.mRms);
      check (r.finite, "finite");
      float z[kNumParams]; defaults (z); const auto r0 = run (z, noiseMono, 96000, 24000); check (r0.sRms < 0.001 * r0.mRms, "a flat curve leaves a mono source mono", r0.sRms, r0.mRms); }

    // 2. mono curve: width 0 in every band gives S = 0
    { float q[kNumParams]; defaults (q); for (int k = 0; k < kBands; ++k) q[pW0 + k] = 0; q[pWard] = 0;
      const auto r = run (q, noiseStereo); check (r.sRms < 0.002 * r.mRms, "all widths 0 % -> mono", r.sRms, r.mRms); check (r.finite, "finite"); }

    // 3. widening raises S, keeps the mono sum (M) the same
    { float q[kNumParams]; defaults (q); for (int k = 0; k < kBands; ++k) q[pW0 + k] = 200; q[pWard] = 0;
      std::mt19937 a (11); std::normal_distribution<double> nn (0.0, 0.1);
      auto g = [&] (int, double& x, double& y) { const double m = nn (a), s = 0.3 * nn (a); x = m + s; y = m - s; };
      const auto base = run (p, [&] (int i, double& x, double& y) { (void) i; static std::mt19937 b (11); static std::normal_distribution<double> n3 (0.0, 0.1); const double m = n3 (b), s = 0.3 * n3 (b); x = m + s; y = m - s; });
      const auto wide = run (q, g);
      check (wide.sRms > 1.8 * base.sRms && wide.sRms < 2.2 * base.sRms, "200 % doubles the side", wide.sRms / base.sRms, 2.0);
      check (std::abs (wide.mRms / base.mRms - 1.0) < 0.02, "the mono sum is unchanged", wide.mRms, base.mRms); }

    // 4. bass stays mono: a curve with 0 % below 300 Hz does not widen a 80 Hz side, but does widen 4 kHz
    { float q[kNumParams]; defaults (q); q[pW0] = 0; q[pW0 + 1] = 0; for (int k = 2; k < kBands; ++k) q[pW0 + k] = 250; q[pWard] = 0;
      auto tone = [] (double hz) { return [hz] (int i, double& x, double& y) { const double m = 0.2 * std::sin (6.283185307 * 120.0 * i / 48000.0), s = 0.2 * std::sin (6.283185307 * hz * i / 48000.0); x = m + s; y = m - s; }; };
      const auto lo = run (q, [&] (int i, double& x, double& y) { const double s = 0.2 * std::sin (6.283185307 * 80.0 * i / 48000.0); x = s; y = -s; });
      const auto hi = run (q, [&] (int i, double& x, double& y) { const double s = 0.1 * std::sin (6.283185307 * 4000.0 * i / 48000.0); x = s; y = -s; });
      (void) tone;
      check (lo.sRms < 0.05 * (0.2 / std::sqrt (2.0)), "80 Hz side is taken out by a 0 % bass band", lo.sRms, 0.0);
      check (hi.sRms > 2.0 * (0.1 / std::sqrt (2.0)), "4 kHz side is widened 250 %", hi.sRms, 0.25 * 0.1 / std::sqrt (2.0)); }

    // 5. Anchor: a centred voice keeps its image, side-only noise still widens
    { float q[kNumParams]; defaults (q); for (int k = 0; k < kBands; ++k) q[pW0 + k] = 250; q[pWard] = 0;
      std::mt19937 a (5); std::normal_distribution<double> nn (0.0, 0.1);
      auto cen = [&] (int, double& x, double& y) { const double m = nn (a), s = 0.05 * nn (a); x = m + s; y = m - s; };
      const auto free = run (q, cen);
      q[pAnchor] = 100; std::mt19937 b (5); std::normal_distribution<double> n2 (0.0, 0.1);
      const auto anch = run (q, [&] (int, double& x, double& y) { const double m = n2 (b), s = 0.05 * n2 (b); x = m + s; y = m - s; });
      check (anch.sRms < 0.6 * free.sRms, "Anchor 100 % holds a centred sound", anch.sRms, free.sRms);
      std::mt19937 c2 (6); std::normal_distribution<double> n3 (0.0, 0.1);
      const auto wideIn = run (q, [&] (int, double& x, double& y) { const double m = 0.2 * n3 (c2), s = n3 (c2); x = m + s; y = m - s; });
      check (wideIn.sRms > 1.5 * 0.1, "Anchor still widens a sound that is already wide", wideIn.sRms, 0.1); }

    // 6. Conjure: mono in -> side out, mono sum identical, stereo input untouched, bass untouched
    { float q[kNumParams]; defaults (q); q[pConjure] = 100; q[pWard] = 0;
      std::mt19937 a (9); std::normal_distribution<double> nn (0.0, 0.1);
      const auto mono = run (q, [&] (int, double& x, double& y) { x = y = nn (a); });
      check (mono.sRms > 0.3 * mono.mRms, "Conjure makes a side from a mono sound", mono.sRms, mono.mRms);
      check (std::abs (mono.mRms - 0.1) < 0.01, "and the mono sum is the input", mono.mRms, 0.1);
      std::mt19937 b (9); std::normal_distribution<double> n2 (0.0, 0.1);
      const auto st = run (q, [&] (int, double& x, double& y) { const double m = n2 (b), s = 0.8 * n2 (b); x = m + s; y = m - s; });
      std::mt19937 c (9); std::normal_distribution<double> n3 (0.0, 0.1);
      q[pConjure] = 0;
      const auto st0 = run (q, [&] (int, double& x, double& y) { const double m = n3 (c), s = 0.8 * n3 (c); x = m + s; y = m - s; });
      check (std::abs (st.sRms / st0.sRms - 1.0) < 0.02, "a stereo input is left alone by Conjure", st.sRms, st0.sRms);
      const auto bass = run (q, [&] (int i, double& x, double& y) { x = y = 0.3 * std::sin (6.283185307 * 60.0 * i / 48000.0); });
      q[pConjure] = 100;
      const auto bassC = run (q, [&] (int i, double& x, double& y) { x = y = 0.3 * std::sin (6.283185307 * 60.0 * i / 48000.0); });
      check (bassC.sRms < 0.02 * bassC.mRms, "no side is conjured at 60 Hz", bassC.sRms, bassC.mRms); (void) bass; }
    // seeds repeat
    { float q[kNumParams]; defaults (q); q[pConjure] = 100;
      std::mt19937 a (2); std::normal_distribution<double> nn (0.0, 0.1); std::vector<double> src; for (int i = 0; i < 30000; ++i) src.push_back (nn (a));
      auto render = [&] { Dsp d; d.prepare (48000.0); d.setParams (q); double s = 0; for (int i = 0; i < 30000; ++i) { double o[sk::MaxOut]; d.process (src[(size_t) i], src[(size_t) i], o); s += o[0] * (i % 7 + 1); } return s; };
      check (render() == render(), "Conjure repeats exactly", render(), render()); }

    // 7. Ward: wide input widened far keeps the fold-down within the limit (+ its own)
    { float q[kNumParams]; defaults (q); for (int k = 0; k < kBands; ++k) q[pW0 + k] = 300; q[pWardDb] = 2.0f;
      std::mt19937 a (4); std::normal_distribution<double> nn (0.0, 0.1);
      auto gen = [&] (int, double& x, double& y) { const double m = nn (a), s = 0.6 * nn (a); x = m + s; y = m - s; };
      q[pWard] = 0; const auto off = run (q, gen);
      std::mt19937 b (4); std::normal_distribution<double> n2 (0.0, 0.1);
      q[pWard] = 1; const auto on = run (q, [&] (int, double& x, double& y) { const double m = n2 (b), s = 0.6 * n2 (b); x = m + s; y = m - s; });
      auto loss = [] (const Result& r) { return 10.0 * std::log10 ((r.mRms * r.mRms) / (r.mRms * r.mRms + r.sRms * r.sRms)); };
      check (loss (off) < -3.0, "without the Ward, 300 % loses more than 3 dB in the fold-down", loss (off), -3.0);
      check (loss (on) > -3.6 && loss (on) < -3.0, "with a 2 dB Ward the fold-down loses 2 dB more than the input did (-1.3 + -2)", loss (on), -3.3);
      check (std::abs (on.v.foldLossDb + 3.3) < 0.5, "the meter reports it", on.v.foldLossDb, -3.3); }

    // 8. limiter: the ceiling holds with a loud, wide, bassy input, finite, no jumps beyond the ceiling
    { float q[kNumParams]; defaults (q); for (int k = 0; k < kBands; ++k) q[pW0 + k] = 300; q[pOutput] = 12; q[pCeiling] = -1;
      const auto r = run (q, [] (int i, double& x, double& y) { const double b = 0.8 * std::sin (6.283185307 * 45.0 * i / 48000.0), h = 0.5 * std::sin (6.283185307 * 3000.0 * i / 48000.0); x = b + h; y = b - h; });
      check (r.finite && r.peak <= std::pow (10.0, -1.0 / 20.0) + 1.0e-9, "ceiling holds on loud bass", r.peak, std::pow (10.0, -1.0 / 20.0)); }

    // 9. every preset: finite, under the ceiling, and CPU
    { const auto& ps = presets(); int bad = 0; double worst = 0;
      for (const auto& pr : ps)
      {
          float q[kNumParams]; defaults (q); for (const auto& kv : pr.values) q[kv.first] = kv.second;
          std::mt19937 a (1); std::normal_distribution<double> nn (0.0, 0.2);
          const auto r = run (q, [&] (int, double& x, double& y) { const double m = nn (a), s = 0.3 * nn (a); x = m + s; y = m - s; }, 48000, 4800);
          if (! r.finite || r.peak > 1.0) ++bad; worst = std::max (worst, r.peak);
      }
      check (bad == 0, "every preset is finite and within full scale", (double) bad, worst);
      check ((int) ps.size() >= 12, "preset count", (double) ps.size()); }
    { float q[kNumParams]; defaults (q); q[pConjure] = 100; q[pAnchor] = 50; Dsp d; d.prepare (48000.0); d.setParams (q);
      std::mt19937 a (1); std::normal_distribution<double> nn (0.0, 0.2); const int n = 48000 * 20; double acc = 0;
      const auto t0 = std::chrono::steady_clock::now();
      for (int i = 0; i < n; ++i) { double o[sk::MaxOut]; const double x = nn (a); d.process (x, x, o); acc += o[0]; }
      const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
      check (sec / 20.0 < 0.05, "CPU under 5 % of real time (stereo, all on)", 100.0 * sec / 20.0, acc * 0.0); }

    // 10. Match Level: widening 200 % keeps the output power near the input's; without it the power rises
    { float q[kNumParams]; defaults (q); for (int k = 0; k < kBands; ++k) q[pW0 + k] = 200; q[pWard] = 0;
      auto gen = [] (unsigned seed) { auto r = std::make_shared<std::mt19937> (seed); auto n = std::make_shared<std::normal_distribution<double>> (0.0, 0.1);
          return [r, n] (int, double& x, double& y) { const double m = (*n) (*r), s = 0.5 * (*n) (*r); x = m + s; y = m - s; }; };
      const auto off = run (q, gen (21)); q[pMatch] = 1; const auto on = run (q, gen (21)); const auto in = run (kParamsDefaultFlat(), gen (21));
      auto pw = [] (const Result& r) { return 10.0 * std::log10 (r.lRms * r.lRms + r.rRms * r.rRms); };
      check (pw (off) - pw (in) > 1.5, "without Match Level, widening raises the level", pw (off) - pw (in), 1.5);
      check (std::abs (pw (on) - pw (in)) < 0.8, "with Match Level the level stays within 0.8 dB", pw (on) - pw (in), 0.0); }
    // 11. Ward on a sound that is already wide still lets the widening through (up to its limit on top of what it had)
    { float q[kNumParams]; defaults (q); for (int k = 0; k < kBands; ++k) q[pW0 + k] = 200; q[pWard] = 1; q[pWardDb] = 3;
      auto gen = [] (unsigned seed) { auto r = std::make_shared<std::mt19937> (seed); auto n = std::make_shared<std::normal_distribution<double>> (0.0, 0.1);
          return [r, n] (int, double& x, double& y) { const double m = (*n) (*r), s = 1.5 * (*n) (*r); x = m + s; y = m - s; }; };
      const auto in = run (kParamsDefaultFlat(), gen (22)); const auto wide = run (q, gen (22));
      check (wide.sRms > 1.15 * in.sRms, "a wide sound is still widened with the Ward on", wide.sRms, in.sRms);
      auto loss = [] (const Result& r) { return 10.0 * std::log10 ((r.mRms * r.mRms) / (r.mRms * r.mRms + r.sRms * r.sRms)); };
      check (loss (wide) > loss (in) - 3.3, "and the fold-down loses at most 3 dB more", loss (wide), loss (in)); }
    // 12. Conjure on a nearly mono voice (a little side) still adds width
    { float q[kNumParams]; defaults (q); q[pConjure] = 100; q[pWard] = 0;
      auto gen = [] (unsigned seed) { auto r = std::make_shared<std::mt19937> (seed); auto n = std::make_shared<std::normal_distribution<double>> (0.0, 0.1);
          return [r, n] (int, double& x, double& y) { const double m = (*n) (*r), s = 0.12 * (*n) (*r); x = m + s; y = m - s; }; };
      const auto with = run (q, gen (23)); q[pConjure] = 0; const auto without = run (q, gen (23));
      check (with.sRms > 3.0 * without.sRms, "Conjure widens a nearly mono sound", with.sRms, without.sRms); }

    std::printf (fails ? "\n%d FAILED\n" : "\nall ok\n", fails);
    return fails ? 1 : 0;
}
