// The four small rooms with Bass Modes on (SkRoomPresets.h, modeRooms), in Hollow and Masonry: they add bass, stay in range and ring out. Synthetic.
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/standalones/Hollow/Source -I plugins/standalones/Masonry/Source plugins/standalones/Hollow/tests/mode_rooms_test.cpp
#include "HollowDsp.h"
#include "MasonryDsp.h"
#include "SkRoomPresets.h"
#include <cstdio>
#include <memory>
#include <algorithm>
#include <cmath>
#include <vector>
static int fails = 0;
// the impulse response of the front left, dry sound added, and its level at one frequency
template <class E, class P> static std::vector<float> ir (P p, double& peak, double& end)
{
    auto e = std::make_unique<E>(); e->prepare (48000, 256); e->setParams (p); e->reset(); e->setParams (p);
    std::vector<float> in (256), o[8], L; float* op[8]; for (int c = 0; c < 8; ++c) { o[c].resize (256); op[c] = o[c].data(); }
    peak = end = 0;
    for (int i = 0; i < 48000 * 6; i += 256)
    {
        std::fill (in.begin(), in.end(), 0.f); if (i == 0) in[0] = 1.f;
        e->process (in.data(), in.data(), op, 256); L.insert (L.end(), o[0].begin(), o[0].end());
        for (int c = 0; c < 8; ++c) for (float x : o[c]) { if (! std::isfinite (x)) { std::printf ("NaN\n"); std::exit (1); } peak = std::max (peak, (double) std::abs (x)); if (i > 48000 * 5) end = std::max (end, (double) std::abs (x)); }
    }
    return L;
}
static double at (const std::vector<float>& x, double f)
{ double r = 1, m = 0; for (size_t i = 0; i < x.size() / 2; ++i) { const double a = 6.283185307 * f * (double) i / 48000; r += x[i] * std::cos (a); m -= x[i] * std::sin (a); } return 20 * std::log10 (std::hypot (r, m) + 1e-9); }
int main()
{
    for (auto& mr : sk::room::modeRooms())
    {
        hollow::Params h; sk::room::setPresetRoom (h, mr.room); h.preDelayMs = mr.room.preDelayMs; h.onsetMs = mr.room.onsetMs; h.axisAmount = mr.room.axis; h.character = 1;
        masonry::Params m; m.mode = masonry::ModeRoom; m.preDelayMs = 0; sk::room::setPresetRoom (m, mr.room); m.fadeOutMs = std::clamp (80.0f * std::cbrt (mr.room.w * mr.room.d * mr.room.h), 100.0f, 1800.0f); m.reflectPct = 100; m.diffuse = 0.3f; m.character = 1;
        double pk, end; const auto h0 = ir<hollow::Engine> (h, pk, end), m0 = ir<masonry::Engine> (m, pk, end); h.bassModes = m.bassModes = mr.bassModes;
        for (int k = 0; k < 2; ++k)
        {
            const auto b = k ? ir<masonry::Engine> (m, pk, end) : ir<hollow::Engine> (h, pk, end); const auto& a = k ? m0 : h0;
            double up = -99, f0 = 0; for (double f = 25; f < 200; f += 1) { const double d = at (b, f) - at (a, f); if (d > up && at (b, f) > 0) { up = d; f0 = f; } }
            const bool ok = up > 3 && up < 26 && pk < 1.5 && end < 1e-3; fails += ! ok;
            std::printf ("%s %-20s %-8s loudest rise %+5.1f dB at %3.0f Hz, impulse peak %.2f, after 5 s %.1g\n", ok ? "ok  " : "FAIL", mr.room.name, k ? "Masonry" : "Hollow", up, f0, pk, end);
        }
    }
    std::printf (fails ? "%d FAILED\n" : "all ok\n", fails); return fails;
}
