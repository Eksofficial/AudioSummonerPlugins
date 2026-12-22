// The bass resonances (SkRoomModes.h) in Masonry and Hollow. Synthetic.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/standalones/Hollow/Source -I plugins/standalones/Masonry/Source plugins/standalones/Hollow/tests/modes_test.cpp -o /tmp/modes && /tmp/modes
#include "HollowDsp.h"
#include "MasonryDsp.h"
#include <chrono>
#include <cstdio>
#include <memory>
#include <random>
#include <vector>
static int fails = 0;
#define CHECK(c, what) do { if (! (c)) { ++fails; std::printf ("FAIL: %s\n", what); } else std::printf ("ok: %s\n", what); } while (0)

// renders `secs` of a signal through an engine and returns L
template <class E, class P, class F> std::vector<float> render (const P& p, double sr, double secs, F sig, double* peak = nullptr)
{
    auto e = std::make_unique<E>(); e->prepare (sr, 256); e->setParams (p); e->reset(); e->setParams (p);
    std::vector<float> in (256), o[8], L; for (auto& v : o) v.resize (256);
    float* op[8]; for (int c = 0; c < 8; ++c) op[c] = o[c].data();
    for (long long i = 0; i < (long long) (secs * sr); i += 256)
    {
        for (int k = 0; k < 256; ++k) in[(size_t) k] = sig (i + k);
        e->process (in.data(), in.data(), op, 256);
        for (int c = 0; c < 8; ++c) for (float v : o[c]) { if (! std::isfinite (v)) { std::printf ("NaN\n"); std::exit (1); } if (peak) *peak = std::max (*peak, (double) std::abs (v)); }
        L.insert (L.end(), o[0].begin(), o[0].end());
    }
    return L;
}
static double toneDb (const std::vector<float>& x, double f, double sr, double from)
{
    double re = 0, im = 0; size_t n = 0;
    for (size_t i = (size_t) (from * sr); i < x.size(); ++i, ++n) { re += x[i] * std::cos (2 * M_PI * f * i / sr); im += x[i] * std::sin (2 * M_PI * f * i / sr); }
    return 20 * std::log10 (2 * std::hypot (re, im) / n + 1e-12);
}
int main()
{
    const int stone = sk::room::MatStone;
    int mat[6]; for (int& m : mat) m = stone;
    sk::room::Modes md; md.prepare (48000); md.set (5, 4, 2.6, .3, .3, 1, 4.5, 3.5, 1.4, mat, 0, 1);
    CHECK (md.count() > 5 && std::abs (md.frequency (0) - 343.0 / 10.0) < 0.1, "first mode of a 5 m room is c / 2W");
    md.set (50, 40, 20, 1, 1, 1, 20, 20, 1.6, mat, 0, 1);
    CHECK (md.count() <= 48, "never more than 48 modes");

    for (double sr : { 48000.0, 96000.0 })
    {
        hollow::Params h; h.roomW = 5; h.roomD = 4; h.roomH = 2.6f; h.srcX = .3f; h.srcY = .3f; h.srcZ = .3f; h.lisX = 4.6f; h.lisY = 3.6f; h.lisZ = 1.4f;
        for (int& m : h.material) m = stone;
        h.tailLevelDb = -60; h.outsideLevelDb = -60;   // only the resonances
        const double f1 = 34.3;
        auto tone = [&] (double f) { return [f, sr] (long long i) { return (float) (0.25 * std::sin (2 * M_PI * f * i / sr)); }; };
        h.bassModes = 0; double pk0 = 0; render<hollow::Engine> (h, sr, 1.0, tone (f1), &pk0);
        CHECK (pk0 == 0.0, "Hollow: 0 % adds nothing");
        h.bassModes = 1;
        const double on = toneDb (render<hollow::Engine> (h, sr, 6.0, tone (f1)), f1, sr, 4.0), off = toneDb (render<hollow::Engine> (h, sr, 6.0, tone (38.5)), 38.5, sr, 4.0);
        std::printf ("  Hollow %g: at the first mode %.1f dB, between modes %.1f dB (input -12)\n", sr, on, off);
        CHECK (on > off + 6 && on < -12 + 15.5, "Hollow: a mode stands out and stays under +15 dB");
        masonry::Params m; m.roomW = 5; m.roomD = 4; m.roomH = 2.6f; m.srcX = .3f; m.srcY = .3f; m.srcZ = .3f; m.lisX = 4.6f; m.lisY = 3.6f; m.lisZ = 1.4f;
        for (int& x : m.material) x = stone;
        m.reflectPct = 0;
        m.bassModes = 1;
        const double mon = toneDb (render<masonry::Engine> (m, sr, 6.0, tone (f1)), f1, sr, 4.0);
        std::printf ("  Masonry %g: at the first mode %.1f dB\n", sr, mon);
        CHECK (std::abs (mon - on) < 1.0, "both plugins ring the same");
        // ring-out, noise level, CPU
        std::mt19937 r (3); std::uniform_real_distribution<float> u (-0.25f, 0.25f);
        double pk = 0;
        auto burst = render<hollow::Engine> (h, sr, 12.0, [&] (long long i) { return i < (long long) (sr * 2) ? u (r) : 0.f; }, &pk);
        double tail = 0; for (size_t i = burst.size() - 4096; i < burst.size(); ++i) tail = std::max (tail, (double) std::abs (burst[i]));
        std::printf ("  noise in 0.25 peak, out %.3f, after 10 s %.2g\n", pk, tail);
        CHECK (pk < 1.0 && tail < 0.01, "noise stays in range and rings out");
        const auto t0 = std::chrono::steady_clock::now();
        render<hollow::Engine> (h, sr, 10.0, [&] (long long) { return u (r); });
        std::printf ("  CPU at %g: %.2f %% of real time\n", sr, 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 10.0);
    }
    // moving the walls and the control while sounding: no jumps
    {
        hollow::Params h; h.tailLevelDb = -60; h.outsideLevelDb = -60; h.bassModes = 2;
        auto e = std::make_unique<hollow::Engine>(); e->prepare (48000, 256); e->setParams (h);
        std::vector<float> in (256), o[8]; for (auto& v : o) v.resize (256);
        float* op[8]; for (int c = 0; c < 8; ++c) op[c] = o[c].data();
        double step = 0, last = 0, pk = 0;
        for (int b = 0; b < 1500; ++b)
        {
            for (int k = 0; k < 256; ++k) in[(size_t) k] = (float) (0.25 * std::sin (2 * M_PI * 60.0 * (b * 256 + k) / 48000));
            h.roomW = 6.0f + 10.0f * (float) std::abs (std::sin (b * 0.01)); h.bassModes = b > 1000 ? 0.0f : 2.0f; e->setParams (h);
            e->process (in.data(), nullptr, op, 256);
            for (float v : o[0]) { step = std::max (step, std::abs (v - last)); last = v; pk = std::max (pk, (double) std::abs (v)); }
        }
        std::printf ("  dragged: peak %.3f, largest step %.4f\n", pk, step);
        CHECK (std::isfinite (pk) && pk < 4 && step < 0.1 && std::abs (last) < 1e-4, "dragging a wall is smooth, and 0 % falls silent");
    }
    std::printf (fails ? "%d FAILED\n" : "all ok\n", fails);
    return fails != 0;
}
