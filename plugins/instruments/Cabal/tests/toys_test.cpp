// Cabal's engine toys (CabalToys.h): every engine at several sizes and states. Checks that nothing is written outside the picture, that
// the pixels are premultiplied, that nothing touches the border, that each toy moves, and prints the time of one draw.
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Cabal/Source plugins/instruments/Cabal/tests/toys_test.cpp -o toys_test
//   ./toys_test [picture-folder]      (with a folder it also writes PPM pictures: phases, states and a contact sheet)
#include "CabalToys.h"
#include "CabalParams.h"
#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

using namespace cnc;

static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; std::printf ("FAIL %s:%d  ", __FILE__, __LINE__); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static const std::uint32_t kAccent[kEngines + 1] = { 0x62ab85, 0x8ad6bc, 0xe2c04e, 0x5e8ab8, 0xb7ac6c, 0xb08a4e, 0xf0a9c4, 0xb98be0, 0xaec2fc, 0x5fd0f2, 0xd9622e, 0x8890a0 };
constexpr std::uint32_t kTile = 0x0e0f13, kGuard = 0xdeadbeefu;

static toys::Live defaults (int e)
{
    toys::Live l;
    for (int d = 0; d < 6 && e < kEngines; ++d) { const auto& i = kDial[e][d]; l.dial[d] = unwarp (i.def, i.lo, i.hi, i.centre); }
    return l;
}

static std::vector<std::uint32_t> render (int e, const toys::Live& l, int w, int h)
{
    const int guard = w * 4 + 64;
    std::vector<std::uint32_t> buf ((size_t) (w * h + 2 * guard), kGuard);
    std::uint32_t* px = buf.data() + guard;
    toys::draw (e, l, kAccent[e < 0 || e > kEngines ? kEngines : e], px, w, h);
    bool ok = true;
    for (int i = 0; i < guard; ++i) ok = ok && buf[(size_t) i] == kGuard && buf[buf.size() - 1 - (size_t) i] == kGuard;
    CHECK (ok, "engine %d at %dx%d wrote outside the picture", e, w, h);
    return { px, px + w * h };
}

struct Image
{
    int w, h; std::vector<std::uint32_t> p;
    Image (int w_, int h_, std::uint32_t c = kTile) : w (w_), h (h_), p ((size_t) (w_ * h_), c) {}
    void over (const std::vector<std::uint32_t>& s, int sw, int sh, int x, int y)
    {
        for (int j = 0; j < sh; ++j)
            for (int i = 0; i < sw; ++i)
            {
                const std::uint32_t c = s[(size_t) (j * sw + i)], a = c >> 24;
                std::uint32_t& d = p[(size_t) ((y + j) * w + x + i)], out = 0;
                for (int k = 0; k < 24; k += 8) out |= std::min (255u, ((c >> k) & 255) + ((d >> k) & 255) * (255 - a) / 255) << k;
                d = out;
            }
    }
    void write (const std::string& path) const
    {
        if (FILE* f = std::fopen (path.c_str(), "wb"))
        {
            std::fprintf (f, "P6\n%d %d\n255\n", w, h);
            for (std::uint32_t c : p) { const unsigned char b[3] = { (unsigned char) (c >> 16), (unsigned char) (c >> 8), (unsigned char) c }; std::fwrite (b, 1, 3, f); }
            std::fclose (f);
        }
        else CHECK (false, "cannot write %s", path.c_str());
    }
};

// a contact sheet of all eleven and the empty dais, 4 across
template <typename State>
static void sheet (const std::string& path, int w, int h, State state)
{
    Image img (4 * w + 20, 3 * h + 16, 0x16171c);
    for (int e = 0; e <= kEngines; ++e)
    {
        const int x = 4 + (e % 4) * (w + 4), y = 4 + (e / 4) * (h + 4);
        Image tile (w, h);
        tile.over (render (e, state (e), w, h), w, h, 0, 0);
        for (int j = 0; j < h; ++j) for (int i = 0; i < w; ++i) img.p[(size_t) ((y + j) * img.w + x + i)] = tile.p[(size_t) (j * w + i)];
    }
    img.write (path);
}

int main (int argc, char** argv)
{
    const std::string dir = argc > 1 ? argv[1] : "";

    // safety: odd sizes, wild values, every engine and the empty one
    for (int e = -1; e <= kEngines + 1; ++e)
        for (auto size : { std::pair<int, int> { 1, 1 }, { 7, 3 }, { 40, 200 }, { 200, 40 }, { 151, 111 } })
        {
            toys::Live l;
            l.time = 1.0e7 + 0.37; l.level = 7; l.hitAge = -3; l.option = 1000 + e;
            for (int d = 0; d < 6; ++d) l.dial[d] = d % 2 ? -5.0f : 9.0f;
            render (e, l, size.first, size.second);
            l.level = NAN; l.hitAge = NAN; l.time = NAN; l.option = -4;
            for (int d = 0; d < 6; ++d) l.dial[d] = NAN;
            render (e, l, size.first, size.second);
        }

    // every state at both sizes: premultiplied, inside the border, and not empty
    for (int e = 0; e <= kEngines; ++e)
    {
        const toys::Grab g = toys::grab (e);
        CHECK (e == kEngines ? g.dialX < 0 && g.dialY < 0 : g.dialX >= 0 && g.dialX < 6 && g.dialY >= 0 && g.dialY < 6, "grab %d", e);
        for (int size = 0; size < 2; ++size)
        {
            const int w = size ? 420 : 150, h = size ? 300 : 110;
            int border = 0, bad = 0, solid = 0, edges = 0;
            for (int k = 0; k < 60; ++k)
            {
                toys::Live l = defaults (e);
                l.time = k * 0.173; l.level = (k % 3) * 0.5f; l.hitAge = k % 2 ? 1.0e9f : (k % 20) * 0.04f; l.option = (k / 4) % 5;
                for (int d = 0; d < 6 && k >= 40; ++d) l.dial[d] = ((k + d) % 2) ? 1.0f : 0.0f;
                const auto px = render (e, l, w, h);
                solid = 0;
                for (int y = 0; y < h; ++y)
                    for (int x = 0; x < w; ++x)
                    {
                        const std::uint32_t c = px[(size_t) (y * w + x)], a = c >> 24;
                        solid += a == 255;
                        if (((c >> 16) & 255) > a || ((c >> 8) & 255) > a || (c & 255) > a) ++bad;
                        if (a > 0 && (x == 0 || y == 0 || x == w - 1 || y == h - 1)) { ++border; edges |= x == 0 ? 1 : x == w - 1 ? 2 : y == 0 ? 4 : 8; }
                    }
                CHECK (solid > w * h / 8, "engine %d state %d: only %d solid pixels", e, k, solid);
            }
            CHECK (bad == 0, "engine %d: %d pixels not premultiplied", e, bad);
            CHECK (border == 0, "engine %d at %dx%d reaches the border (%d pixels, sides %d)", e, w, h, border, edges);
        }
        // it moves when idle, and a strike changes it
        if (e < kEngines)
        {
            toys::Live a = defaults (e), b = a, s = a;
            a.time = 1.0; b.time = 2.1; s.time = 1.0; s.hitAge = 0.15f;
            const auto pa = render (e, a, 150, 110);
            CHECK (pa != render (e, b, 150, 110), "engine %d does not move when idle", e);
            CHECK (pa != render (e, s, 150, 110), "engine %d does not react to a strike", e);
            CHECK (pa == render (e, a, 150, 110), "engine %d does not repeat", e);
        }
    }

    // time of one draw, warm
    std::printf ("\n          150x110 ms (mean, worst state)     420x300 ms (mean, worst state)\n");
    double total[2] {};
    for (int e = 0; e <= kEngines; ++e)
    {
        std::printf ("%-8s", kEngineName[e]);
        for (int size = 0; size < 2; ++size)
        {
            const int w = size ? 420 : 150, h = size ? 300 : 110, reps = size ? 30 : 100;
            std::vector<std::uint32_t> px ((size_t) (w * h));
            double mean = 0, worst = 0;
            for (int state = 0; state < 3; ++state)
            {
                toys::Live l = defaults (e);
                l.level = state == 0 ? 0.0f : 0.9f;
                l.option = state == 2 ? 1 : 0;
                toys::draw (e, l, kAccent[e], px.data(), w, h);
                double best = 1.0e9;
                for (int pass = 0; pass < 3; ++pass)                       // the best of three: other programs share the machine
                {
                    const auto t0 = std::chrono::steady_clock::now();
                    for (int i = 0; i < reps / 3; ++i) { l.time = i * 0.033; l.hitAge = state == 2 ? i * 0.033f : 1.0e9f; toys::draw (e, l, kAccent[e], px.data(), w, h); }
                    best = std::min (best, std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count() / (reps / 3));
                }
                mean += best / 3; worst = std::max (worst, best);
            }
            total[size] += mean;
            std::printf ("          %6.3f  %6.3f            ", mean, worst);
        }
        std::printf ("\n");
    }
    std::printf ("mean    %15.3f %33.3f\n", total[0] / (kEngines + 1), total[1] / (kEngines + 1));

    if (! dir.empty())
    {
        auto idle = [] (int e) { auto l = defaults (e); l.time = 1.0; return l; };
        auto playing = [] (int e) { auto l = defaults (e); l.time = 2.3; l.level = 0.85f; l.hitAge = 0.35f; if (e == eStrings) l.hitAge = 0.2f; return l; };
        auto struck = [] (int e) { auto l = defaults (e); l.time = 3.1; l.level = 1.0f; l.hitAge = 0.09f; return l; };
        sheet (dir + "/sheet.ppm", 420, 300, idle);
        sheet (dir + "/sheet_playing.ppm", 420, 300, playing);
        sheet (dir + "/sheet_struck.ppm", 420, 300, struck);
        sheet (dir + "/sheet_small.ppm", 150, 110, idle);
        sheet (dir + "/sheet_small_playing.ppm", 150, 110, playing);
        sheet (dir + "/sheet_alt.ppm", 420, 300, [] (int e) { auto l = defaults (e); l.time = 4.4; l.level = 0.7f; l.hitAge = 0.5f; l.option = 1;
                                                              
                                                              for (auto& d : l.dial) d = 1 - d;
                                                              return l; });
        // one strip per engine: eight moments after a strike, then eight idle moments
        for (int e = 0; e < kEngines; ++e)
        {
            Image img (8 * 300, 2 * 220);
            static const float age[8] = { 0.0f, 0.05f, 0.12f, 0.22f, 0.35f, 0.55f, 0.9f, 1.6f };
            for (int k = 0; k < 8; ++k)
            {
                auto l = defaults (e); l.time = 2.0 + age[k]; l.hitAge = age[k]; l.level = 0.8f * std::exp (-age[k]); if (e == eStrings && k >= 5) l.option = 1;
                img.over (render (e, l, 300, 220), 300, 220, k * 300, 0);
                auto i = defaults (e); i.time = k * 0.55;
                img.over (render (e, i, 300, 220), 300, 220, k * 300, 220);
            }
            img.write (dir + "/strip_" + kEngineName[e] + ".ppm");
        }
    }

    std::printf (fails ? "\n%d FAILED\n" : "\nall toy checks passed\n", fails);
    return fails ? 1 : 0;
}
