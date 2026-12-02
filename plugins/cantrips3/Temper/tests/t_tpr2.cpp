// Temper page-2 test: streams placed in a surround room, stream outputs, reconstruction at both overlaps, share smoothing, mask edge, bleed, frequency smoothing, orbit.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/cantrips3/Temper/Source plugins/cantrips3/Temper/tests/t_tpr2.cpp
#include "TemperDsp.h"
#include <cstdio>
#include <functional>
#include <array>
#include <random>
using namespace tpr;
static int fails = 0, total = 0;
static void check (bool ok, const char* w) { ++total; std::printf ("%s %s\n", ok ? "ok  " : "FAIL", w); if (! ok) ++fails; }
static const double SR = 48000.0;
struct Rig { Dsp d; float v[kNumParams]; Rig() { d.prepare (SR); for (int i = 0; i < kNumParams; ++i) v[i] = kParams[i].def; d.setParams (v); } void set (int p, float x) { v[p] = x; d.setParams (v); } };
static std::vector<std::vector<double>> run (Rig& r, int slots, int n, double amp = 0.3, bool stereoNoise = true)
{
    std::mt19937 rng (11); std::uniform_real_distribution<double> u (-amp, amp); std::vector<std::vector<double>> o (8, std::vector<double> ((size_t) n)); double in[8] = {}, out[8];
    for (int i = 0; i < n; ++i) { const double a = u (rng), b = stereoNoise ? u (rng) : a; for (int k = 0; k < 8; ++k) in[k] = (k & 1) ? b : a; r.d.processMulti (in, slots, out); for (int k = 0; k < 8; ++k) o[(size_t) k][(size_t) i] = out[k]; }
    return o;
}
static double rms (const std::vector<double>& x, size_t a = 0) { double e = 0; for (size_t i = a; i < x.size(); ++i) e += x[i] * x[i]; return std::sqrt (e / std::max<size_t> (1, x.size() - a)); }
static void only (Rig& r, int s) { for (int i = 0; i < 4; ++i) r.set (streamParam (i, fMute), i == s ? 0.0f : 1.0f); }

int main()
{
    // 1. a stream is placed in the room by its angle
    {
        auto energy = [] (float ang) { Rig r; r.set (pMode, 1); only (r, 0); r.set (pAngle0, ang); auto o = run (r, 8, 60000);
            return std::pair<double, double> (rms (o[0], 20000) + rms (o[1], 20000) + rms (o[2], 20000), rms (o[4], 20000) + rms (o[5], 20000) + rms (o[6], 20000) + rms (o[7], 20000)); };
        auto f = energy (0), b = energy (180);
        check (f.first > 4.0 * f.second && b.second > 4.0 * b.first, "a stream at 0 degrees is in front and one at 180 degrees is behind you (7.1)");
        auto rr = [] (float db) { Rig r; r.set (pMode, 1); only (r, 0); r.set (pAngle0, 180); r.set (pRearLvl, db); auto o = run (r, 8, 60000); return rms (o[6], 20000) + rms (o[7], 20000); };
        check (rr (-24) < 0.2 * rr (0), "Rear Level -24 dB turns the rear speakers down");
    }
    // 2. an output pair
    {
        Rig r; r.set (pMode, 1); only (r, 0); r.set (pDest0, 2);                                   // stream 1 to Out 5-6: the Ls and Rs
        auto o = run (r, 8, 60000);
        check (rms (o[4], 20000) > 0.03 && rms (o[5], 20000) > 0.03 && rms (o[0], 20000) < 1e-6 && rms (o[1], 20000) < 1e-6 && rms (o[2], 20000) < 1e-6 && rms (o[6], 20000) < 1e-6, "a stream sent to Out 5-6 plays on Ls and Rs and nowhere else, and keeps its stereo image");
        double cor = 0, a = 0, b = 0; for (size_t i = 20000; i < o[4].size(); ++i) { cor += o[4][i] * o[5][i]; a += o[4][i] * o[4][i]; b += o[5][i] * o[5][i]; }
        check (std::abs (cor / std::sqrt (a * b)) < 0.3, "(the stereo noise stays uncorrelated between the two)");
    }
    // 3. reconstruction on a stereo track at both overlaps and every quality
    {
        bool ok = true;
        for (int ov : { 0, 1 }) for (int q : { 0, 1, 2 })
        {
            Rig r; r.set (pOverlap, (float) ov); r.set (pQuality, (float) q); r.set (pMode, 1);
            std::mt19937 g (3); std::uniform_real_distribution<double> u (-0.3, 0.3); std::vector<double> in, o; double a[8] = {}, out[8];
            for (int i = 0; i < 40000; ++i) { a[0] = u (g); a[1] = u (g); in.push_back (a[0]); r.d.processMulti (a, 2, out); o.push_back (out[0]); }
            const int lat = r.d.getLatencySamples(); double e = 0, ref = 0; for (size_t i = 20000; i < 30000; ++i) { e += std::pow (o[i] - in[i - (size_t) lat], 2); ref += in[i - (size_t) lat] * in[i - (size_t) lat]; }
            if (std::sqrt (e / ref) > 1.0e-3) ok = false;
        }
        check (ok, "with every stream at 0 dB the output is the input, delayed, at 75 % and 87.5 % overlap and every quality");
    }
    // 4. a 5.1 track: mix 0 passes every channel (delayed)
    {
        Rig r; r.set (pMix, 0); std::mt19937 g (5); std::uniform_real_distribution<double> u (-0.3, 0.3); std::vector<std::vector<double>> in (6), o (6); double a[8] = {}, out[8];
        for (int i = 0; i < 30000; ++i) { for (int k = 0; k < 6; ++k) { a[k] = u (g); in[(size_t) k].push_back (a[k]); } r.d.processMulti (a, 6, out); for (int k = 0; k < 6; ++k) o[(size_t) k].push_back (out[k]); }
        const int lat = r.d.getLatencySamples(); bool ok = true;
        for (int k = 0; k < 6; ++k) { double e = 0; for (size_t i = 12000; i < 20000; ++i) e += std::pow (o[(size_t) k][i] - in[(size_t) k][i - (size_t) lat], 2); if (std::sqrt (e / 8000.0) > 1e-9) ok = false; }
        check (ok, "Mix 0 passes every channel of a 5.1 track (delayed)");
    }
    // 5. share smoothing, mask edge, bleed, frequency smoothing: look at the masks of the Loud split
    {
        auto shares = [] (std::function<void (Rig&)> setup) { Rig r; r.set (pMode, 2); setup (r); std::mt19937 g (2); std::uniform_real_distribution<double> u (-0.3, 0.3); double a[8] = {}, out[8];
            Dsp::View v; double sumDev = 0, var = 0, nd = 0; std::vector<double> series;
            for (int i = 0; i < 96000; ++i) { a[0] = a[1] = u (g) * (0.3 + 0.7 * std::sin (i * 0.00031) * std::sin (i * 0.00031)); r.d.processMulti (a, 2, out); if (i > 24000 && i % 1024 == 0) { r.d.fillView (v); series.push_back (v.share[0][20]); for (int b = 0; b < Dsp::kDisp - 1; ++b) { sumDev += std::abs (v.share[0][(size_t) b] - 0.5); nd += 1.0; var += std::abs (v.share[0][(size_t) b + 1] - v.share[0][(size_t) b]); } } }
            double m = 0; for (double x : series) m += x; m /= series.size(); double sv = 0; for (double x : series) sv += (x - m) * (x - m);
            return std::array<double, 3> { sumDev / nd, var / nd, sv / series.size() }; };
        auto soft = shares ([] (Rig& r) { r.set (pEdge, 1); }), hard = shares ([] (Rig& r) { r.set (pEdge, 0); });
        check (hard[0] >= soft[0] - 1e-9 && hard[0] > 0.0, "Mask Edge Hard pushes the shares closer to 0 and 1 than Soft");
        auto bleed = shares ([] (Rig& r) { r.set (pBleed, 100); });
        check (bleed[0] < 0.2 * soft[0] + 1e-3 || bleed[0] < 0.17, "Bleed 100 gives every stream an even share");
        auto smooth = shares ([] (Rig& r) { r.set (pBinSmooth, 100); });
        check (smooth[1] <= soft[1] + 1e-9, "Frequency Smoothing makes neighbouring frequencies agree");
        auto slow = shares ([] (Rig& r) { r.set (pShareMs, 300); }), fast = shares ([] (Rig& r) { r.set (pShareMs, 1); });
        check (slow[2] <= fast[2] + 1e-9, "a long Share Smoothing lets the shares move less from frame to frame");
    }
    // 6. Orbit: the stream travels from the front to the rear and back
    {
        Rig r; r.set (pMode, 1); only (r, 0); r.set (pAngle0, 0); r.set (pMotion, 1); r.set (pMotionRate, 60); auto o = run (r, 8, 200000);
        double mn = 1e9, mx = 0; for (int q = 0; q < 8; ++q) { const size_t a = 20000 + (size_t) q * 22000, b = a + 20000; double f = 0, e = 0; for (size_t i = a; i < b; ++i) { f += o[0][i] * o[0][i] + o[1][i] * o[1][i]; e += o[6][i] * o[6][i] + o[7][i] * o[7][i]; } const double ra = e / std::max (1e-12, f); mn = std::min (mn, ra); mx = std::max (mx, ra); }
        check (mx > 3.0 * mn, "Orbit moves a stream between the front and the rear");
    }
    // 7. everything at once is finite and bounded on 1, 2, 6 and 8 channels
    {
        bool fin = true, under = true;
        for (int slots : { 1, 2, 6, 8 }) for (int mode = 0; mode < 4; ++mode)
        {
            Rig r; r.set (pMode, (float) mode); r.set (pOverlap, 0); r.set (pEdge, 0); r.set (pBleed, 30); r.set (pBinSmooth, 60); r.set (pShareMs, 1); r.set (pMotion, 1); r.set (pMotionRate, 100); r.set (pDest0 + 1, 1); r.set (pDest0 + 2, 3); r.set (pRearLvl, 6);
            auto o = run (r, slots, 60000, 0.7);
            for (auto& c : o) for (double x : c) { if (! std::isfinite (x)) fin = false; if (std::abs (x) > 8.0) under = false; }
        }
        check (fin && under, "finite and bounded with every page-2 setting on, in every mode, on 1, 2, 6 and 8 channels");
    }
    std::printf ("\n%d checks, %d failed\n", total, fails);
    return fails ? 1 : 0;
}
