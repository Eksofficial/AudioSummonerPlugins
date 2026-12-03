// Offline test of Pan71 1.10.0: Hard Output, Keep L/R, Close Brightness, Rear Darkness.
// g++ -std=c++17 -O2 -I plugins/standalones/Pan71/Source plugins/standalones/Pan71/tests/cinema_test.cpp
// Synthetic noise and tones: it shows the numbers are right, not that they sound right.
#include "PanDsp.h"
#include <cmath>
#include <cstdio>
#include <vector>
#include <random>
using namespace pan71;

static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; std::printf ("  FAIL: " __VA_ARGS__); std::printf ("\n"); } } while (0)

struct Out { std::vector<float> c[8]; };
static const double SR = 48000.0;

static Out render (Params p, bool stereo, double hz, double secs, bool noise = false, unsigned seed = 1)
{
    Engine e; e.prepare (SR, 256); e.setParams (p); e.setTransport (120.0, 0.0, true);
    const int n = (int) (SR * secs), B = 256;
    Out o; for (auto& v : o.c) v.assign ((size_t) n, 0.f);
    std::mt19937 rng (seed); std::uniform_real_distribution<float> U (-1.f, 1.f);
    std::vector<float> L (B), R (B);
    for (int pos = 0; pos < n; pos += B)
    {
        const int len = std::min (B, n - pos);
        for (int i = 0; i < len; ++i)
        {
            const float a = noise ? 0.3f * U (rng) : 0.5f * (float) std::sin (2 * 3.14159265358979 * hz * (pos + i) / SR);
            L[(size_t) i] = a;
            R[(size_t) i] = stereo ? (noise ? 0.3f * U (rng) : 0.5f * (float) std::sin (2 * 3.14159265358979 * hz * 1.5 * (pos + i) / SR)) : 0.f;
        }
        float* op[8]; std::vector<float> t[8];
        for (int c = 0; c < 8; ++c) { t[c].assign ((size_t) len, 0.f); op[c] = t[c].data(); }
        e.process (L.data(), stereo ? R.data() : nullptr, op, len);
        for (int c = 0; c < 8; ++c) for (int i = 0; i < len; ++i) o.c[c][(size_t) (pos + i)] = t[c][(size_t) i];
    }
    return o;
}
static double rms (const std::vector<float>& x, size_t a)
{
    double s = 0; size_t n = 0; for (size_t i = a; i < x.size(); ++i) { s += (double) x[i] * x[i]; ++n; } return std::sqrt (s / std::max<size_t> (n, 1));
}
static double hfRatio (const std::vector<float>& x, size_t a)   // energy of the first difference over energy: a crude brightness
{
    double d = 0, e = 0; for (size_t i = a + 1; i < x.size(); ++i) { const double v = x[i] - x[i - 1]; d += v * v; e += (double) x[i] * x[i]; }
    return std::sqrt (d / std::max (e, 1e-20));
}
static bool finite (const Out& o) { for (auto& v : o.c) for (float s : v) if (! std::isfinite (s)) return false; return true; }

int main()
{
    const size_t skip = (size_t) (SR * 0.3);
    const Params def;

    // ---- defaults: the new parameters change nothing
    {
        Params a; a.dist = 0.5f; a.angle = 40.f; a.spread = 0.2f;
        Params b = a; b.closeBright = 0.f; b.rearDark = 0.f; b.hardOut = 0; b.keepLR = 0;
        const auto A = render (a, true, 800, 0.5), B = render (b, true, 800, 0.5);
        double diff = 0; for (int c = 0; c < 8; ++c) for (size_t i = 0; i < A.c[c].size(); ++i) diff = std::max (diff, (double) std::fabs (A.c[c][i] - B.c[c][i]));
        CHECK (diff == 0.0, "defaults not identical (%g)", diff);
    }

    // ---- hard output: where the sound goes
    const int target[6][2] = { {-1,-1}, {OutL,OutR}, {OutC,OutC}, {OutLs,OutRs}, {OutLsr,OutRsr}, {-1,-1} };
    for (int h = 1; h <= 4; ++h)
    {
        for (int stereo = 0; stereo < 2; ++stereo)
        {
            Params p; p.hardOut = h; p.dist = 0.f; p.angle = 120.f; p.spread = 0.4f; p.lfeSend = 0.f; p.air = 0.f;
            const auto o = render (p, stereo != 0, 700, 0.6);
            CHECK (finite (o), "NaN hardOut %d", h);
            double inside = 0, outside = 0;
            for (int c = 0; c < 8; ++c)
            {
                const double r = rms (o.c[c], skip);
                if (c == target[h][0] || c == target[h][1]) inside += r * r; else outside += r * r;
            }
            CHECK (outside < 1e-12, "hardOut %d stereo %d: leak %g", h, stereo, outside);
            CHECK (inside > 0.01, "hardOut %d stereo %d: silent", h, stereo);
            if (stereo && h != 2)
            {   // left input in the left speaker only: right speaker plays the 1.5x tone, so their RMS is the same but they differ
                double dl = 0; for (size_t i = skip; i < o.c[target[h][0]].size(); ++i) dl = std::max (dl, (double) std::fabs (o.c[target[h][0]][i] - o.c[target[h][1]][i]));
                CHECK (dl > 0.1, "hardOut %d: stereo image collapsed", h);
            }
        }
    }
    {   // LFE only: only the LFE plays, full level, after a clean fade
        Params p; p.hardOut = 5; p.dist = 0.f; p.air = 0.f;
        const auto o = render (p, false, 60, 0.8);
        double others = 0; for (int c = 0; c < 8; ++c) if (c != OutLFE) others += rms (o.c[c], skip);
        CHECK (others < 1e-9, "LFE only: other channels %g", others);
        CHECK (rms (o.c[OutLFE], skip) > 0.25, "LFE only: LFE %g", rms (o.c[OutLFE], skip));
        // switching from pan to LFE: no lift of the dying pan gains (peak of the others stays at or under their start level)
        Engine e; e.prepare (SR, 256); Params q; q.dist = 0.f; q.air = 0.f; e.setParams (q); e.setTransport (120, 0, true);
        double pk = 0, pkAfter = 0; const int B = 256; std::vector<float> in (B, 0.f), t[8]; float* op[8];
        for (int c = 0; c < 8; ++c) { t[c].assign (B, 0.f); op[c] = t[c].data(); }
        for (int blk = 0; blk < 400; ++blk)
        {
            if (blk == 100) { q.hardOut = 5; e.setParams (q); }
            for (int i = 0; i < B; ++i) in[(size_t) i] = 0.4f * (float) std::sin (2 * 3.14159265358979 * 200 * (blk * B + i) / SR);
            e.process (in.data(), nullptr, op, B);
            for (int i = 0; i < B; ++i) for (int c = 0; c < 8; ++c) if (c != OutLFE) { double a = std::fabs (t[c][(size_t) i]); (blk < 100 ? pk : pkAfter) = std::max (blk < 100 ? pk : pkAfter, a); }
        }
        CHECK (pkAfter <= pk * 1.01, "LFE fade lifts the pan gains (%g vs %g)", pkAfter, pk);
    }

    // ---- Keep L/R: behind, the left input stays on the listener's left
    {
        for (int keep = 0; keep < 2; ++keep)
        {
            Params p; p.angle = 180.f; p.width = 60.f; p.dist = 0.f; p.air = 0.f; p.keepLR = keep; p.focus = 1.f;
            Engine e; e.prepare (SR, 256); e.setParams (p); e.setTransport (120, 0, true);
            // left-only input
            std::vector<float> L (256), R (256, 0.f), t[8]; float* op[8]; for (int c = 0; c < 8; ++c) { t[c].assign (256, 0.f); op[c] = t[c].data(); }
            double eL = 0, eR = 0;
            for (int blk = 0; blk < 60; ++blk)
            {
                for (int i = 0; i < 256; ++i) L[(size_t) i] = 0.4f * (float) std::sin (2 * 3.14159265358979 * 500 * (blk * 256 + i) / SR);
                e.process (L.data(), R.data(), op, 256);
                if (blk > 30) for (int i = 0; i < 256; ++i) { eL += t[OutLsr][(size_t) i] * t[OutLsr][(size_t) i]; eR += t[OutRsr][(size_t) i] * t[OutRsr][(size_t) i]; }
            }
            if (keep) CHECK (eL > 10 * eR, "keepLR on: left input should sit in the left rear (%g, %g)", eL, eR);
            else      CHECK (eR > 10 * eL, "keepLR off: left input sits in the right rear as before (%g, %g)", eL, eR);
        }
        // in front nothing changes
        Params a; a.angle = 0.f; a.dist = 0.2f; Params b = a; b.keepLR = 1;
        const auto A = render (a, true, 600, 0.4), B = render (b, true, 600, 0.4);
        double diff = 0; for (int c = 0; c < 8; ++c) for (size_t i = 0; i < A.c[c].size(); ++i) diff = std::max (diff, (double) std::fabs (A.c[c][i] - B.c[c][i]));
        CHECK (diff == 0.0, "keepLR changed the front (%g)", diff);
    }

    // ---- Close Brightness: near the same, far darker, never brighter
    {
        auto bright = [&] (float distM, float cb)
        {
            Params p; p.distMaxM = 60.f; p.air = 0.f; p.angle = 0.f; p.closeBright = cb; p.closeM = 3.f;
            // dist01 for the wanted metres
            p.dist = Engine::distFor (distM, p.distMaxM);
            const auto o = render (p, false, 0, 0.8, true);
            double e = 0, d = 0;
            for (int c = 0; c < 7; ++c) { if (c == OutLFE) continue; d += hfRatio (o.c[c], skip) * rms (o.c[c], skip); e += rms (o.c[c], skip); }
            return d / std::max (e, 1e-12);
        };
        const double off2 = bright (2.f, 0.f), on2 = bright (2.f, 1.f);
        const double off30 = bright (30.f, 0.f), on30 = bright (30.f, 1.f), on30half = bright (30.f, 0.5f);
        std::printf ("close brightness (hf ratio): 2 m off %.3f on %.3f | 30 m off %.3f on %.3f half %.3f\n", off2, on2, off30, on30, on30half);
        CHECK (std::fabs (on2 - off2) < 0.01 * off2, "inside the close distance the sound changed (%.3f vs %.3f)", on2, off2);
        CHECK (on30 < 0.5 * off30, "30 m is not darker (%.3f vs %.3f)", on30, off30);
        CHECK (on30half < off30 && on30half > on30, "half amount is not in between");
    }

    // ---- Rear Darkness: only the four surround outputs, rears darker than sides, fronts untouched
    {
        auto run = [&] (float rd) { Params p; p.angle = 180.f; p.dist = 0.f; p.air = 0.f; p.spread = 1.f; p.rearDark = rd; return render (p, false, 0, 0.8, true, 5); };
        const auto A = run (0.f), B = run (1.f), H = run (0.5f);
        for (int c : { (int) OutL, (int) OutR, (int) OutC })
        {
            double diff = 0; for (size_t i = 0; i < A.c[c].size(); ++i) diff = std::max (diff, (double) std::fabs (A.c[c][i] - B.c[c][i]));
            CHECK (diff == 0.0, "front channel %d changed by Rear Darkness (%g)", c, diff);
        }
        const double s0 = hfRatio (A.c[OutLs], skip), s1 = hfRatio (B.c[OutLs], skip), r0 = hfRatio (A.c[OutLsr], skip), r1 = hfRatio (B.c[OutLsr], skip), rh = hfRatio (H.c[OutLsr], skip);
        std::printf ("rear darkness (hf ratio): side %.3f -> %.3f, rear %.3f -> half %.3f -> full %.3f\n", s0, s1, r0, rh, r1);
        CHECK (s1 < 0.7 * s0, "sides did not darken");
        CHECK (r1 < 0.8 * s1, "rears are not darker than sides");
        CHECK (r1 < rh && rh < r0, "rear darkness is not monotonic");
        CHECK (finite (A) && finite (B) && finite (H), "NaN rear darkness");
    }

    // ---- switching on during play: no click (largest sample step stays near the signal's own)
    {
        Engine e; e.prepare (SR, 256); Params p; p.angle = 150.f; p.dist = 0.2f; e.setParams (p); e.setTransport (120, 0, true);
        std::vector<float> in (256), t[8]; float* op[8]; for (int c = 0; c < 8; ++c) { t[c].assign (256, 0.f); op[c] = t[c].data(); }
        double maxStep = 0, prev = 0;
        for (int blk = 0; blk < 200; ++blk)
        {
            if (blk == 80) { p.rearDark = 1.f; p.closeBright = 1.f; e.setParams (p); }
            if (blk == 120) { p.hardOut = 4; e.setParams (p); }
            for (int i = 0; i < 256; ++i) in[(size_t) i] = 0.4f * (float) std::sin (2 * 3.14159265358979 * 300 * (blk * 256 + i) / SR);
            e.process (in.data(), nullptr, op, 256);
            for (int i = 0; i < 256; ++i) { const double v = t[OutLsr][(size_t) i]; if (blk > 2) maxStep = std::max (maxStep, std::fabs (v - prev)); prev = v; }
        }
        std::printf ("largest step on the left rear while switching: %.4f (a 300 Hz tone at 0.4 steps %.4f)\n", maxStep, 0.4 * 2 * 3.14159265 * 300 / SR);
        CHECK (maxStep < 0.12, "click while switching (%.4f)", maxStep);
    }

    std::printf (fails ? "\n%d FAILURE(S)\n" : "\nALL PASSED\n", fails);
    return fails ? 1 : 0;
}
