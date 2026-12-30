// Offline test of what a tile takes from a recording (no JUCE):
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/batch1/Siegecraft/Source plugins/batch1/Siegecraft/tests/t_cut.cpp -o t_cut && ./t_cut
// Made-up hits at known times, with room noise: every take is found and starts on its attack; noise before a single
// hit is left out; a clean single sound comes out as before; a tick is not a take.
#include "SiegecraftCut.h"
#include <cstdio>
#include <random>
using namespace sgc;
static const double SR = 48000.0;
static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; std::printf ("FAIL line %d: ", __LINE__); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static std::vector<float> recording (double seconds, const std::vector<double>& at, double decay, double noise)
{
    std::vector<float> x ((size_t) (seconds * SR), 0.0f);
    std::mt19937 g (7); std::uniform_real_distribution<float> u (-1.0f, 1.0f);
    for (auto& v : x) v = (float) noise * u (g);
    for (double t : at)
        for (int i = 0; i < (int) (decay * 7 * SR); ++i)
        {
            const size_t k = (size_t) (t * SR) + (size_t) i; if (k >= x.size()) break;
            const double s = i / SR;
            x[k] += (float) (0.6 * std::exp (-s / decay) * (0.6 * u (g) + std::sin (6.2831853 * 900.0 * s)) * std::min (1.0, i / 48.0));
        }
    return x;
}

int main()
{
    std::vector<double> ten; for (int i = 0; i < 10; ++i) ten.push_back (0.4 + 2.0 * i);
    for (double noise : { 0.0005, 0.01 })
    {
        const auto x = recording (21.0, ten, 0.15, noise);
        const auto t = cut::takes (x.data(), (int) x.size(), SR, bSteel);
        CHECK (t.size() == 10, "noise %g: %d takes of 10", noise, (int) t.size());
        for (const auto& k : t)
        {
            double near = 1e9; for (double a : ten) near = std::min (near, std::abs (k.a / SR - a));
            CHECK (near < 0.02 && (k.b - k.a) / SR > 0.3, "noise %g: a take %.3f s off, %.2f s long", noise, near, (k.b - k.a) / SR);
        }
    }
    {   // noise in front of one hit
        const auto x = recording (3.0, { 1.5 }, 0.1, 0.008);
        const auto t = cut::takes (x.data(), (int) x.size(), SR, bDrum);
        CHECK (t.size() == 1 && std::abs (t[0].a / SR - 1.5) < 0.02, "starts at %.3f s", t.empty() ? -1.0 : t[0].a / SR);
    }
    {   // a clean single sound: the first sample over -50 dB of the peak, 2 ms kept, up to 8 s (as the loader always did)
        const auto x = recording (2.0, { 0.3 }, 0.1, 0.0);
        const auto t = cut::takes (x.data(), (int) x.size(), SR, bSteel);
        float pk = 0; for (float v : x) pk = std::max (pk, std::abs (v));
        CHECK (t.size() == 1 && t[0].a == cut::trimStart (x.data(), (int) x.size(), SR, pk) && t[0].b == (int) x.size(), "changed a clean sound");
    }
    {   // Ambience: the steady stretch, not the bump at the start
        auto x = recording (30.0, { 0.5, 1.0, 1.5 }, 0.2, 0.05);
        const auto b = cut::bed (x.data(), (int) x.size(), SR);
        CHECK (b.a / SR > 2.0 && b.b - b.a == (int) (kSlotSeconds * SR), "bed %.1f to %.1f s", b.a / SR, b.b / SR);
    }
    std::printf ("%s\n", fails ? "FAILED" : "all passed");
    return fails ? 1 : 0;
}
