// Offline test for the Bell of Silence engine (plain C++, no JUCE).
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/BellOfSilence/Source plugins/cantrips3/BellOfSilence/tests/t_bos.cpp -o t_bos && ./t_bos
// SYNTHETIC sounds only (noise-burst footsteps, clinks, a pad): this shows the maths and timing work,
// not how it sounds on real foley in a DAW.

#include "BellOfSilenceDsp.h"
#include <chrono>
#include <cstdio>
#include <vector>

using namespace bos;

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { ++fails; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static std::vector<float> defaults() { std::vector<float> v (kNumParams); for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = kParams[i].def; return v; }
static uint32_t seedV = 777;
static double rnd() { seedV = seedV * 1664525u + 1013904223u; return ((seedV >> 8) / 8388608.0) - 1.0; }

// footsteps: a thump (90 Hz, 60 ms) and a scuff (noise, 25 ms) every 0.5 s; a clink (5 kHz ring, 80 ms) every 0.9 s
static void foley (std::vector<double>& x, double sr, bool steps, bool clinks)
{
    seedV = 777;
    for (size_t i = 0; i < x.size(); ++i)
    {
        const double t = (double) i / sr;
        double y = 0.0;
        if (steps) { const double u = std::fmod (t, 0.5); y += 0.5 * std::sin (6.2832 * 90.0 * u) * std::exp (-u / 0.03) + 0.35 * rnd() * std::exp (-u / 0.012); }
        if (clinks) { const double u = std::fmod (t + 0.2, 0.9); y += 0.3 * std::sin (6.2832 * 5000.0 * u) * std::exp (-u / 0.03); }
        x[i] = y;
    }
}
static void pad (std::vector<double>& x, double sr, double amp)
{
    for (size_t i = 0; i < x.size(); ++i)
    {
        const double t = (double) i / sr;
        x[i] = amp * (std::sin (6.2832 * 220.0 * t) + 0.5 * std::sin (6.2832 * 331.0 * t) + 0.3 * std::sin (6.2832 * 1760.0 * t)) * (0.7 + 0.3 * std::sin (6.2832 * 0.3 * t));
    }
}

static std::vector<double> run (Dsp& d, const std::vector<double>& in, std::vector<float> p, std::vector<double>* outR = nullptr)
{
    d.setParams (p.data());
    std::vector<double> y (in.size()); if (outR) outR->assign (in.size(), 0.0);
    double o[sk::MaxOut];
    for (size_t i = 0; i < in.size(); ++i) { d.process (in[i], in[i], o); y[i] = o[0]; if (outR) (*outR)[i] = o[1]; }
    return y;
}
static double peakDb (const std::vector<double>& x, size_t a, size_t b) { double m = 0; for (size_t i = a; i < b && i < x.size(); ++i) m = std::max (m, std::abs (x[i])); return 20 * std::log10 (m + 1e-9); }
static double rmsDb (const std::vector<double>& x, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b && i < x.size(); ++i) s += x[i] * x[i]; return 10 * std::log10 (s / std::max<size_t> (1, b - a) + 1e-18); }
static bool finite (const std::vector<double>& x) { for (double v : x) if (! std::isfinite (v)) return false; return true; }

int main()
{
    const double sr = 48000.0; const size_t N = (size_t) (6 * sr);
    std::vector<double> steps (N), clinks (N), padv (N), both (N);
    foley (steps, sr, true, false); foley (clinks, sr, false, true); pad (padv, sr, 0.25);
    for (size_t i = 0; i < N; ++i) both[i] = steps[i] + clinks[i];

    // 1. defaults swallow footsteps but leave a pad alone
    {
        Dsp d; d.prepare (sr); auto p = defaults(); p[pRadius] = 100; p[pBell] = 0;
        auto y = run (d, steps, p);
        const double before = peakDb (steps, (size_t) (3 * sr), N), after = peakDb (y, (size_t) (3 * sr), N);
        std::printf ("footsteps peak %.1f -> %.1f dBFS (Radius 100)\n", before, after);
        CHECK (after < before - 10.0, "footsteps not swallowed enough (%.1f dB)", before - after);
        Dsp d2; d2.prepare (sr); auto z = run (d2, padv, p);
        const double pb = rmsDb (padv, (size_t) (2 * sr), N), pa = rmsDb (z, (size_t) (2 * sr), N);
        std::printf ("pad rms %.2f -> %.2f dB\n", pb, pa);
        CHECK (std::abs (pa - pb) < 1.0, "pad changed by %.2f dB", pa - pb);
    }
    // 2. Radius: low radius leaves the thump, takes the scuff and the clinks
    {
        auto p = defaults(); p[pRadius] = 5; p[pBell] = 0; p[pMuffle] = 0;
        Dsp d; d.prepare (sr); auto y = run (d, clinks, p);
        const double a = peakDb (clinks, (size_t) (3 * sr), N), b = peakDb (y, (size_t) (3 * sr), N);
        std::printf ("clinks (Radius 5): %.1f -> %.1f\n", a, b);
        CHECK (b < a - 10.0, "clinks not swallowed at low radius");
        std::vector<double> th (N); foley (th, sr, true, false);
        Dsp d2; d2.prepare (sr); auto y2 = run (d2, th, p);
        // low radius: the 90 Hz thump should be (mostly) kept: compare the low-passed energy
        sk::Biquad l1, l2; l1.lowpass (sr, 150, 0.7); l2.lowpass (sr, 150, 0.7);
        double ei = 0, eo = 0; for (size_t i = (size_t) (3 * sr); i < N; ++i) { const double a1 = l1.process (th[i]), b1 = l2.process (y2[i]); ei += a1 * a1; eo += b1 * b1; }
        std::printf ("thump energy kept at Radius 5: %.1f dB\n", 10 * std::log10 (eo / ei));
        CHECK (10 * std::log10 (eo / ei) > -3.0, "thump lost at low radius");
    }
    // 3. Hush 0 is the input, delayed (the latency is reported)
    {
        Dsp d; d.prepare (sr); auto p = defaults(); p[pHush] = 0; p[pBell] = 0; p[pCeiling] = 0;
        auto y = run (d, both, p);
        const int lat = d.getLatencySamples();
        double md = 0; for (size_t i = (size_t) lat + 4800; i < N; ++i) md = std::max (md, std::abs (y[i] - both[i - (size_t) lat]));
        std::printf ("Hush 0: max difference from delayed input %.2e (latency %d)\n", md, lat);
        CHECK (md < 1e-6, "Hush 0 is not transparent");
    }
    // 4. Wearer 0 and no Silence: untouched
    {
        Dsp d; d.prepare (sr); auto p = defaults(); p[pWearer] = 0; p[pBell] = 0; p[pCeiling] = 0;
        auto y = run (d, both, p);
        const int lat = d.getLatencySamples();
        double md = 0; for (size_t i = (size_t) lat + 4800; i < N; ++i) md = std::max (md, std::abs (y[i] - both[i - (size_t) lat]));
        CHECK (md < 1e-6, "Wearer 0 is not transparent (%.2e)", md);
    }
    // 5. Silence: closes over a pad over Close Time, opens again, bell tolls
    {
        Dsp d; d.prepare (sr); auto p = defaults(); p[pClose] = 1.0f; p[pBell] = 0; p[pMuffle] = 0; p[pRadius] = 100; p[pHush] = 100; p[pCeiling] = 0;
        const size_t M = (size_t) (10 * sr); std::vector<double> in (M); pad (in, sr, 0.25);
        std::vector<double> y (M); double o[sk::MaxOut];
        d.setParams (p.data());
        for (size_t i = 0; i < M; ++i)
        {
            if (i == (size_t) (2 * sr)) { p[pSilence] = 1; d.setParams (p.data()); }
            if (i == (size_t) (6 * sr)) { p[pSilence] = 0; d.setParams (p.data()); }
            d.process (in[i], in[i], o); y[i] = o[0];
        }
        const double before = rmsDb (y, (size_t) (1 * sr), (size_t) (2 * sr));
        const double during = rmsDb (y, (size_t) (4 * sr), (size_t) (5.5 * sr));
        const double after = rmsDb (y, (size_t) (8.5 * sr), M) - rmsDb (in, (size_t) (8.5 * sr), M) + rmsDb (in, (size_t) (1 * sr), (size_t) (2 * sr));
        std::printf ("Silence: before %.1f, closed %.1f, reopened (relative to the input) %.1f dB\n", before, during, after);
        CHECK (during < before - 40.0, "silence not deep enough (%.1f dB)", before - during);
        CHECK (std::abs (after - before) < 1.0, "does not reopen");
        for (size_t i = 0; i < M; ++i) CHECK (std::isfinite (y[i]), "NaN");
        Dsp::View v; d.fillView (v); CHECK (v.tolls == 2, "expected 2 tolls, got %d", v.tolls);
    }
    // 6. the bell: level, decay, no clipping, soft start
    {
        Dsp d; d.prepare (sr); auto p = defaults(); p[pBell] = 100; p[pCeiling] = 0; p[pOutput] = 0;
        std::vector<double> sil (N, 0.0);
        d.setParams (p.data()); d.command (0);
        double pk = 0, first = 0; std::vector<double> y (N); double o[sk::MaxOut];
        for (size_t i = 0; i < N; ++i) { d.process (0, 0, o); y[i] = o[0]; pk = std::max (pk, std::abs (o[0])); if (i < 20) first = std::max (first, std::abs (o[0])); }
        std::printf ("bell peak %.1f dBFS, first 20 samples %.4f; rms 0.2-0.7 s %.1f, 3-3.5 s %.1f dB\n", 20 * std::log10 (pk), first, rmsDb (y, (size_t) (0.2 * sr), (size_t) (0.7 * sr)), rmsDb (y, (size_t) (3 * sr), (size_t) (3.5 * sr)));
        CHECK (pk > 0.2 && pk < 0.6, "bell peak out of range (%.3f)", pk);
        CHECK (first < 0.02, "bell start is not soft");
        CHECK (rmsDb (y, (size_t) (5 * sr), N) < -50.0, "bell does not die away");
    }
    // 7. every preset: finite, bounded, repeatable; CPU
    {
        const auto& ps = presets(); double worst = 0;
        for (size_t k = 0; k < ps.size(); ++k)
        {
            auto p = defaults(); for (auto& pv : ps[k].values) p[(size_t) pv.first] = pv.second;
            Dsp a, b; a.prepare (sr); b.prepare (sr);
            auto t0 = std::chrono::steady_clock::now();
            auto ya = run (a, both, p); auto yb = run (b, both, p);
            const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            worst = std::max (worst, sec / 2 / (double) N * sr * 100.0);   // % of one core's real time
            bool same = ya == yb; double pk = 0; for (double v : ya) pk = std::max (pk, std::abs (v));
            CHECK (finite (ya), "preset %s not finite", ps[k].name);
            CHECK (pk <= 1.0 + 1e-9, "preset %s peaks %.3f", ps[k].name, pk);
            CHECK (same, "preset %s not repeatable", ps[k].name);
        }
        std::printf ("%zu presets ok; worst CPU %.2f %% of real time\n", ps.size(), worst);
    }
    // 8. other sample rates
    for (double r : { 44100.0, 96000.0 })
    {
        Dsp d; d.prepare (r); auto p = defaults(); p[pSilence] = 1; std::vector<double> x ((size_t) (2 * r)); foley (x, r, true, true);
        auto y = run (d, x, p); CHECK (finite (y), "not finite at %.0f", r);
    }
    std::printf (fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails ? 1 : 0;
}
