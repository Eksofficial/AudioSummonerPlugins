// Offline test: renders every preset in every output mode, checks for NaN, levels, CPU, and that seeds repeat.
#include "ThalassaDsp.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>

static void fillSample (tha::Dsp& d, int slot, double sr)
{
    auto& a = d.memAudio(); auto& m = d.memMeta();
    const int cap = d.memSlotCap(), len = (int) (3.0 * sr);
    for (int i = 0; i < len; ++i)
    {
        const double t = i / sr, env = std::sin (3.14159 * t / 3.0);
        a[(size_t) slot * (size_t) cap + (size_t) i] = (float) (0.6 * env * std::sin (6.2831853 * (180.0 + 40.0 * std::sin (t * 2.0)) * t));
    }
    m[(size_t) (slot * 3)] = (float) len; m[(size_t) (slot * 3 + 1)] = 0.6f; m[(size_t) (slot * 3 + 2)] = 1.0f;
    d.memorySwapped();
}

struct R { double rms = 0, peak = 0; int nans = 0; double cpu = 0; };

static R render (const std::vector<float>& v, int seed, double sr, double seconds, bool input, sk::OutMode mode, int command = -1, bool samples = true)
{
    tha::Dsp d; d.prepare (sr); d.setOutput (mode, 0.0); d.regenerate ((unsigned) seed);
    if (samples) fillSample (d, 0, sr);
    d.setParams (v.data());
    if (command >= 0) d.command (command);
    R r; const long n = (long) (seconds * sr); double sum = 0; double out[8];
    sk::Rng noise; noise.seed (5);
    auto t0 = std::chrono::steady_clock::now();
    for (long i = 0; i < n; ++i)
    {
        double x = 0.0;
        if (input) { const double t = i / sr; x = 0.3 * std::sin (6.2831853 * 220.0 * t) * (std::fmod (t, 1.0) < 0.15 ? 1.0 : 0.0) + 0.02 * noise.bip(); }
        if (i % 64 == 0) d.setParams (v.data());
        d.process (x, x, out);
        for (int c = 0; c < 8; ++c)
        {
            if (! std::isfinite (out[c])) { ++r.nans; out[c] = 0; }
            r.peak = std::max (r.peak, std::abs (out[c]));
            sum += out[c] * out[c];
        }
    }
    r.cpu = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / seconds;
    r.rms = std::sqrt (sum / (double) n / 2.0);
    return r;
}

int main()
{
    const double sr = 48000.0;
    int bad = 0;
    // water physics
    for (double m : { 100.0, 1000.0, 10000.0, 100000.0 })
        std::printf ("absorption cutoff at %6.0f m (x6): %7.0f Hz   spread %5.1f dB\n", m, tha::water::absorptionHz (m * 6.0, sr), tha::water::spreadDb (m, 1500));

    const auto& ps = tha::presets();
    for (const auto mode : { sk::OutMode::stereo, sk::OutMode::surround71, sk::OutMode::binaural })
    {
        std::printf ("-- mode %d\n", (int) mode);
        for (size_t i = 0; i < ps.size(); ++i)
        {
            auto v = sk::presetValues (ps[i], tha::kParams, tha::kNumParams);
            const R r = render (v, 1, sr, 24.0, true, mode, tha::cmdCall);
            const bool ok = r.nans == 0 && r.peak <= 1.0 && r.rms > 1e-5;
            if (! ok) ++bad;
            if (mode == sk::OutMode::stereo || ! ok)
                std::printf ("%-20s rms %7.1f dB  peak %5.2f  nan %d  cpu %5.1f%% %s\n", ps[i].name, 20 * std::log10 (r.rms + 1e-9), r.peak, r.nans, r.cpu * 100.0, ok ? "" : "  <-- BAD");
        }
    }
    // seeds repeat, and differ
    {
        auto v = sk::presetValues (ps[14], tha::kParams, tha::kNumParams);
        tha::Dsp a, b, c; double oa[8], ob[8], oc[8]; double diffAB = 0, diffAC = 0;
        a.prepare (sr); b.prepare (sr); c.prepare (sr); a.regenerate (7); b.regenerate (7); c.regenerate (8);
        fillSample (a, 0, sr); fillSample (b, 0, sr); fillSample (c, 0, sr);
        a.setParams (v.data()); b.setParams (v.data()); c.setParams (v.data());
        a.command (tha::cmdCall); b.command (tha::cmdCall); c.command (tha::cmdCall);
        for (long i = 0; i < (long) (8 * sr); ++i) { a.process (0, 0, oa); b.process (0, 0, ob); c.process (0, 0, oc); for (int k = 0; k < 2; ++k) { diffAB += std::abs (oa[k] - ob[k]); diffAC += std::abs (oa[k] - oc[k]); } }
        std::printf ("seed 7 vs 7 diff %.6f (want 0), 7 vs 8 diff %.3f (want > 0)\n", diffAB, diffAC);
        if (diffAB != 0.0 || diffAC == 0.0) ++bad;
    }
    // no input at all, no samples: the bed alone
    {
        auto v = sk::presetValues (ps[4], tha::kParams, tha::kNumParams);
        const R r = render (v, 3, sr, 12.0, false, sk::OutMode::stereo, -1, false);
        std::printf ("bed only (Deep Trench, no samples): rms %.1f dB nan %d\n", 20 * std::log10 (r.rms + 1e-9), r.nans);
        if (r.nans) ++bad;
    }
    // extremes: every parameter at its minimum and maximum
    for (int ext = 0; ext < 2; ++ext)
    {
        std::vector<float> v (tha::kNumParams);
        for (int i = 0; i < tha::kNumParams; ++i) v[(size_t) i] = ext ? tha::kParams[i].hi : tha::kParams[i].lo;
        for (int p = 0; p < 4; ++p) { v[tha::pPerspective] = (float) p; const R r = render (v, 2, sr, 10.0, true, sk::OutMode::stereo, tha::cmdCall); std::printf ("extreme %d persp %d: rms %.1f dB peak %.2f nan %d\n", ext, p, 20 * std::log10 (r.rms + 1e-9), r.peak, r.nans); if (r.nans || r.peak > 1.0) ++bad; }
    }
    // ambience loops: a loaded loop plays all the time, with no click at the join
    {
        tha::Dsp d; d.prepare (sr); d.setOutput (sk::OutMode::stereo, 0.0); d.regenerate (3);
        fillSample (d, 8, sr);
        auto v = sk::presetValues (ps[0], tha::kParams, tha::kNumParams);
        v[tha::pBed] = 0; v[tha::pShip] = 0; v[tha::pCrackle] = 0; v[tha::pBubbles] = 0; v[tha::pInput] = 0; v[tha::pLoops] = 100;
        d.setParams (v.data());
        double o[8], prev = 0, maxStep = 0, e = 0; long n = (long) (14 * sr);
        for (long i = 0; i < n; ++i) { d.process (0, 0, o); const double y = o[0]; if (i > 100) maxStep = std::max (maxStep, std::abs (y - prev)); prev = y; e += y * y; }
        std::printf ("loop: rms %.1f dB, largest sample step %.4f\n", 10 * std::log10 (e / n + 1e-12), maxStep);
        if (e / n < 1e-8 || maxStep > 0.05) ++bad;
    }
    // the bubbles on their own: bursts, not a drizzle
    {
        tha::Dsp d; d.prepare (sr); d.setOutput (sk::OutMode::stereo, 0.0); d.regenerate (5);
        auto v = sk::presetValues (ps[0], tha::kParams, tha::kNumParams);
        v[tha::pBed] = 0; v[tha::pShip] = 0; v[tha::pCrackle] = 0; v[tha::pInput] = 0; v[tha::pBubbles] = 70;
        d.setParams (v.data());
        double o[8]; long n = (long) (30 * sr); int active = 0; double pk = 0, e = 0;
        for (long i = 0; i < n; ++i) { d.process (0, 0, o); pk = std::max (pk, std::abs (o[0])); e += o[0] * o[0]; if (std::abs (o[0]) > 0.003) ++active; }
        std::printf ("bubbles 70%%: rms %.1f dB, peak %.1f dB, audible %.0f %% of the time\n", 10 * std::log10 (e / n + 1e-12), 20 * std::log10 (pk + 1e-9), 100.0 * active / n);
        if (pk > 0.5 || active > n * 0.6) ++bad;
    }
    std::printf (bad ? "FAILED: %d\n" : "all good\n", bad);
    return bad ? 1 : 0;
}
