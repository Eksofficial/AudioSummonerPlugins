// Reckoner 1.23.0 test: the compressor's Look-ahead and the EQ's Phase (Linear, Linear HQ).
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/console/Reckoner/Source plugins/console/Reckoner/tests/t_lin.cpp
#include "ReckonerDsp.h"
#include <chrono>
#include <cstdio>
#include <random>
using namespace rkn;
static int fails = 0, total = 0;
static void check (bool ok, const std::string& w) { ++total; std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w.c_str()); if (! ok) ++fails; }
static const double PI2 = 6.283185307179586;

struct Rig
{
    Multi d; float v[kNumParams]; double sr;
    Rig (double rate = 48000.0) : sr (rate) { d.prepare (sr); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; d.setParams (v); }
    void set (int p, float x) { v[p] = x; d.setParams (v); }
    std::vector<double> run (const std::vector<double>& in) { std::vector<double> o (in.size()); double i2[2], oo[8]; for (size_t i = 0; i < in.size(); ++i) { i2[0] = i2[1] = in[i]; d.processMulti (i2, 2, oo); o[i] = oo[0]; } return o; }
};
static double rmsOf (const std::vector<double>& x, size_t a, size_t b) { double e = 0; for (size_t i = a; i < b; ++i) e += x[i] * x[i]; return std::sqrt (e / (double) (b - a)); }
static std::vector<double> sine (double f, double sr, size_t n, double amp) { std::vector<double> x (n); for (size_t i = 0; i < n; ++i) x[i] = amp * std::sin (PI2 * f * (double) i / sr); return x; }
static std::vector<double> impulse (size_t n, size_t at, double amp) { std::vector<double> x (n, 0.0); x[at] = amp; return x; }
static size_t peakAt (const std::vector<double>& x) { size_t k = 0; for (size_t i = 0; i < x.size(); ++i) if (std::abs (x[i]) > std::abs (x[k])) k = i; return k; }

int main()
{
    // 1. the FFT filter alone: with no filter it is a delay of exactly N - 1, at every size and rate
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (int mode : { 1, 2 })
        {
            LinEq f; f.prepare (sr); f.setMode (mode);
            const int N = f.size(); std::mt19937 rng (5); std::uniform_real_distribution<double> u (-1, 1);
            std::vector<double> a ((size_t) (N * 3)), b (a.size()), ya (a.size()), yb (a.size());
            for (size_t i = 0; i < a.size(); ++i) { a[i] = u (rng); b[i] = u (rng); }
            for (size_t i = 0; i < a.size(); ++i) { f.push (a[i], b[i]); if (f.due()) { f.beginMag(); f.frame (true, true); } f.pull (ya[i], yb[i]); }
            double err = 0; for (size_t i = (size_t) N; i < a.size(); ++i) err = std::max (err, std::max (std::abs (ya[i] - a[i - (size_t) (N - 1)]), std::abs (yb[i] - b[i - (size_t) (N - 1)])));
            check (err < 1.0e-9 && f.latency() == N - 1, "no filter: both channels come out as they went in, N - 1 late (mode " + std::to_string (mode) + ", " + std::to_string ((int) sr) + " Hz, N " + std::to_string (N) + ", error " + std::to_string (err) + ")");
        }

    // 2. through the engine: the latency is what the host is told, and a flat EQ is only a delay
    for (int ph : { 0, 1, 2 })
    {
        Rig r; r.set (pCompOn, 0); r.set (pPhase, (float) ph);
        const auto o = r.run (impulse (20000, 100, 0.3));
        const int lat = r.d.getLatencySamples();
        check ((int) peakAt (o) == 100 + lat && std::abs (o[100 + (size_t) lat] - 0.3) < 1.0e-6, "flat EQ, Phase " + std::to_string (ph) + ": the impulse comes out " + std::to_string (lat) + " samples late (the latency reported), unchanged");
        check (lat <= r.d.maxLatencySamples(), "latency under the maximum the host is told (" + std::to_string (lat) + " <= " + std::to_string (r.d.maxLatencySamples()) + ")");
    }
    { Rig r; check (r.d.getLatencySamples() == 72, "Phase Minimum, Look-ahead 0: the latency is the limiter's 1.5 ms, as before (72)"); }

    // 3. Linear matches the EQ's magnitude and is linear phase (the impulse response is symmetric about its centre)
    for (int ph : { 1, 2 })
    {
        const double sr = 48000.0;
        for (double f : { 150.0, 400.0, 1000.0, 2500.0, 6000.0, 12000.0 })
        {
            Rig r; r.set (pCompOn, 0); r.set (pPhase, (float) ph);
            r.set (pG (1), -6); r.set (pF (1), 400); r.set (pQ (1), 1.2f); r.set (pG (2), 9); r.set (pF (2), 1000); r.set (pQ (2), 1.0f); r.set (pG (3), 5); r.set (pF (3), 6000); r.set (pQ (3), 2.0f); r.set (pHP, 60); r.set (pLP, 16000);
            const auto o = r.run (sine (f, sr, 48000 * 2, 0.1));
            const double gain = 20.0 * std::log10 (rmsOf (o, 48000, 48000 * 2) / (0.1 / std::sqrt (2.0)));
            float vv[kNumParams]; for (int i = 0; i < kNumParams; ++i) vv[i] = r.v[i];
            Dsp::applyAll (vv);
            const double want = Dsp::responseDb (vv, f, sr);
            check (std::abs (gain - want) < 0.5, "Phase " + std::to_string (ph) + " at " + std::to_string ((int) f) + " Hz: " + std::to_string (gain) + " dB, the EQ says " + std::to_string (want));
        }
        Rig r; r.set (pCompOn, 0); r.set (pPhase, (float) ph); r.set (pG (2), 9); r.set (pF (2), 1000); r.set (pQ (2), 1.0f); r.set (pG (1), -6); r.set (pF (1), 300); r.set (pQ (1), 1.2f);
        const auto h = r.run (impulse (40000, 100, 0.05));
        const size_t c = 100 + (size_t) r.d.getLatencySamples(); double asym = 0, pk = 0;
        for (size_t k = 1; k < 1500; ++k) asym = std::max (asym, std::abs (h[c + k] - h[c - k]));
        for (double x : h) pk = std::max (pk, std::abs (x));
        check (asym < 0.02 * pk, "Phase " + std::to_string (ph) + ": the impulse response is symmetric about the delay (linear phase; asymmetry " + std::to_string (asym / pk) + " of the peak)");
    }

    // 4. Mid / Side with Linear: the channel the EQ leaves alone is delayed the same and unchanged
    {
        Rig r; r.set (pCompOn, 0); r.set (pPhase, 1); r.set (pChMode0, 3); r.set (pG (2), 12); r.set (pF (2), 1000); r.set (pQ (2), 1.0f);   // Side only
        std::vector<double> o (30000); double in[2], out[8]; double eM = 0, eMo = 0, eS = 0, eSo = 0;
        const int lat = r.d.getLatencySamples(); std::vector<double> mIn (o.size());
        for (size_t i = 0; i < o.size(); ++i)
        {
            const double m = 0.2 * std::sin (PI2 * 1000.0 * (double) i / 48000.0), s = 0.2 * std::sin (PI2 * 1000.0 * (double) i / 48000.0 + 1.0);
            in[0] = m + s; in[1] = m - s; mIn[i] = m; r.d.processMulti (in, 2, out);
            if (i > 12000) { const double mo = 0.5 * (out[0] + out[1]), so = 0.5 * (out[0] - out[1]); eMo += mo * mo; eSo += so * so; eM += mIn[i - (size_t) lat] * mIn[i - (size_t) lat]; eS += s * s; }
        }
        check (std::abs (std::sqrt (eMo / eM) - 1.0) < 0.05 && std::sqrt (eSo / eS) > 3.0, "Mode Side: the mid comes out the same (delayed), the side is lifted +12 dB at 1 kHz");
    }

    // 5. a pair switched off is delayed the same as the others (the sound stays aligned)
    {
        Rig r; r.set (pCompOn, 0); r.set (pPhase, 2); r.set (pLook, 5); r.set (pChOn0, 0);
        const auto o = r.run (impulse (30000, 100, 0.3));
        check ((int) peakAt (o) == 100 + r.d.getLatencySamples(), "a pair that is Off comes out as late as an EQ'd one (" + std::to_string (r.d.getLatencySamples()) + " samples: limiter + look-ahead + EQ)");
    }

    // 6. Look-ahead: the latency grows by the look-ahead, a dry impulse is only delayed, and the compressor is already down when a burst arrives
    {
        Rig r; r.set (pCompOn, 0); r.set (pLook, 6);
        const auto o = r.run (impulse (20000, 100, 0.3));
        check (r.d.getLatencySamples() == 72 + 288 && (int) peakAt (o) == 100 + 72 + 288, "Look-ahead 6 ms: latency 72 + 288 samples, the impulse arrives then");
        auto burst = [] (float look)
        {
            Rig r; r.set (pCompThresh, -24); r.set (pRatio, 12); r.set (pAttack, 20); r.set (pRelease, 150); r.set (pAuto, 0); r.set (pLook, look); r.set (pCharacter, 0); r.set (pKnee, 0);
            std::vector<double> in (48000 * 2, 0.0); std::mt19937 rng (4); std::uniform_real_distribution<double> u (-1, 1);
            for (size_t i = 0; i < in.size(); ++i) in[i] = 0.003 * u (rng);
            const size_t on = 48000; for (size_t i = 0; i < 4800; ++i) in[on + i] += 0.8 * std::sin (PI2 * 200.0 * (double) i / 48000.0);
            const auto o = r.run (in); const size_t shift = (size_t) r.d.getLatencySamples();
            double pk = 0; for (size_t i = on + shift - 72; i < on + shift - 72 + 480; ++i) pk = std::max (pk, std::abs (o[i]));      // the first 10 ms of the burst as it comes out
            return pk;
        };
        const double p0 = burst (0), p8 = burst (8);
        check (p8 < 0.7 * p0, "a 20 ms attack lets " + std::to_string (p0) + " through in the first 10 ms of a burst; with 8 ms of look-ahead " + std::to_string (p8));
    }

    // 7. no NaN, no blow-up: every combination, parameters moved while it plays, 7.1 at 96 kHz; and the cost
    {
        Rig r (96000.0); std::mt19937 rng (9); std::uniform_real_distribution<double> u (-1, 1); double in[8], out[8]; bool ok = true; double pk = 0;
        for (size_t i = 0; i < 96000 * 6; ++i)
        {
            if (i % 24000 == 0) { r.set (pPhase, (float) ((i / 24000) % 3)); r.set (pLook, (float) (((i / 24000) * 3) % 11)); r.set (pG (2), (float) (u (rng) * 12.0)); r.set (pD (2), (float) (u (rng) * 100.0)); r.set (pCompThresh, -30.0f); }
            for (int k = 0; k < 8; ++k) in[k] = 0.3 * u (rng);
            r.d.processMulti (in, 8, out);
            for (int k = 0; k < 8; ++k) { if (! std::isfinite (out[k])) ok = false; pk = std::max (pk, std::abs (out[k])); }
        }
        check (ok && pk < 1.0, "7.1 at 96 kHz, Phase and Look-ahead changed while playing: finite, peak " + std::to_string (pk));
        for (int ph : { 0, 1, 2 })
        {
            Rig c (48000.0); c.set (pPhase, (float) ph); c.set (pLook, ph == 0 ? 0.0f : 5.0f); const auto t0 = std::chrono::steady_clock::now();
            for (int i = 0; i < 48000 * 5; ++i) { for (int k = 0; k < 8; ++k) in[k] = 0.3 * u (rng); c.d.processMulti (in, 8, out); }
            const double s = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            std::printf ("     7.1 at 48 kHz, Phase %d: %.2f x real time on one core of this machine\n", ph, s / 5.0);
        }
    }
    std::printf ("\n%s (%d checks, %d failures)\n", fails ? "FAILED" : "ALL PASS", total, fails);
    return fails ? 1 : 0;
}
