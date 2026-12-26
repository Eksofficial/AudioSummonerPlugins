// Cabal's toys (CabalToys.h): the eleven engines and the ten effects, each at several sizes and states. Checks that nothing is written outside the picture, that
// the pixels are premultiplied, that nothing touches the border, that each toy moves, and prints the time of one draw.
//   g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/instruments/Cabal/Source plugins/instruments/Cabal/tests/toys_test.cpp -o toys_test
//   ./toys_test [picture-folder]      (with a folder it also writes PPM pictures: phases, states and a contact sheet)
#include "CabalToys.h"
#include "CabalTable.h"
#include "CabalColours.h"
#include <cstdio>
#include <ctime>
#include <string>
#include <vector>

using namespace cnc;

static int fails = 0;
#define CHECK(c, ...) do { if (! (c)) { ++fails; std::printf ("FAIL %s:%d  ", __FILE__, __LINE__); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

constexpr std::uint32_t kTile = 0x0e0f13, kGuard = 0xdeadbeefu;

struct ToySet
{
    const char* what;
    int count;                                                       // toys; index `count` is the empty dais
    const char* const* names;
    const std::uint32_t* accent;                                     // count + 1 of them
    void (*draw) (int, const toys::Live&, std::uint32_t, std::uint32_t*, int, int);
    toys::Grab (*grab) (int);
    toys::Live (*defaults) (int);
};

static toys::Live engineDefaults (int e)
{
    toys::Live l;
    for (int d = 0; d < 6 && e >= 0 && e < kEngines; ++d) { const auto& i = kDial[e][d]; l.dial[d] = unwarp (i.def, i.lo, i.hi, i.centre); }
    return l;
}
static toys::Live fxDefaults (int f)
{
    toys::Live l;
    for (int d = 0; d < 6 && f >= 0 && f < kFx; ++d) { const auto& i = control (fxP (f, d)); l.dial[d] = unwarp (i.def, i.lo, i.hi, i.skewCentre); }
    return l;
}

static std::uint32_t kEngineAccent[kEngines + 1], kFxAccent[kFx + 1];      // the window's own table (CabalColours.h), and grey for the empty dais
static const bool kAccentsSet = [] { for (int i = 0; i <= kEngines; ++i) kEngineAccent[i] = i < kEngines ? cnc::kEngineTint[i] : 0x8890a0;
                                     for (int i = 0; i <= kFx; ++i) kFxAccent[i] = i < kFx ? cnc::kFxTint[i] : 0x8890a0; return true; }();
static const char* const kFxNames[kFx + 1] = { "Drive", "Chorus", "Transient", "EQ", "Compressor", "TapeStop", "Delay", "Grain", "Afterimage", "Reverb", "Empty" };
static const ToySet kEngineToys { "engine", kEngines, kEngineName, kEngineAccent, toys::draw, toys::grab, engineDefaults };
static const ToySet kFxToys { "effect", kFx, kFxNames, kFxAccent, toys::drawFx, toys::grabFx, fxDefaults };

static std::vector<std::uint32_t> render (const ToySet& fam, int e, const toys::Live& l, int w, int h)
{
    const int guard = w * 4 + 64;
    std::vector<std::uint32_t> buf ((size_t) (w * h + 2 * guard), kGuard);
    std::uint32_t* px = buf.data() + guard;
    fam.draw (e, l, fam.accent[e < 0 || e > fam.count ? fam.count : e], px, w, h);
    bool ok = true;
    for (int i = 0; i < guard; ++i) ok = ok && buf[(size_t) i] == kGuard && buf[buf.size() - 1 - (size_t) i] == kGuard;
    CHECK (ok, "%s %d at %dx%d wrote outside the picture", fam.what, e, w, h);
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

// a contact sheet of a whole family and its empty dais, 4 across
template <typename State>
static void sheet (const ToySet& fam, const std::string& path, int w, int h, State state)
{
    Image img (4 * w + 20, 3 * h + 16, 0x16171c);
    for (int e = 0; e <= fam.count; ++e)
    {
        const int x = 4 + (e % 4) * (w + 4), y = 4 + (e / 4) * (h + 4);
        Image tile (w, h);
        tile.over (render (fam, e, state (e), w, h), w, h, 0, 0);
        for (int j = 0; j < h; ++j) for (int i = 0; i < w; ++i) img.p[(size_t) ((y + j) * img.w + x + i)] = tile.p[(size_t) (j * w + i)];
    }
    img.write (path);
}

static void run (const ToySet& fam, const std::string& dir)
{
    const int count = fam.count;
    const bool engines = &fam == &kEngineToys;
    const std::string pre = engines ? "" : "fx_";

    // safety: odd sizes, wild values, every toy, the empty one and past both ends
    for (int e = -1; e <= count + 1; ++e)
        for (auto size : { std::pair<int, int> { 1, 1 }, { 7, 3 }, { 40, 200 }, { 200, 40 }, { 151, 111 } })
        {
            toys::Live l;
            l.time = 1.0e7 + 0.37; l.level = 7; l.hitAge = -3; l.option = 1000 + e;
            for (int d = 0; d < 6; ++d) l.dial[d] = d % 2 ? -5.0f : 9.0f;
            render (fam, e, l, size.first, size.second);
            l.level = NAN; l.hitAge = NAN; l.time = NAN; l.option = -4;
            for (int d = 0; d < 6; ++d) l.dial[d] = NAN;
            render (fam, e, l, size.first, size.second);
        }

    // every state at both sizes: premultiplied, inside the border, and not empty
    for (int e = 0; e <= count; ++e)
    {
        const toys::Grab g = fam.grab (e);
        CHECK (e == count ? g.dialX < 0 && g.dialY < 0 : g.dialX >= 0 && g.dialX < 6 && g.dialY >= 0 && g.dialY < 6, "%s grab %d", fam.what, e);
        for (int size = 0; size < 2; ++size)
        {
            const int w = size ? 420 : 150, h = size ? 300 : 110;
            int border = 0, bad = 0, solid = 0, edges = 0;
            for (int k = 0; k < 60; ++k)
            {
                toys::Live l = fam.defaults (e);
                l.time = k * 0.173; l.level = (k % 3) * 0.5f; l.hitAge = k % 2 ? 1.0e9f : (k % 20) * 0.04f; l.option = (k / 4) % (e == 0 ? 10 : 5);
                for (int d = 0; d < 6 && k >= 40; ++d) l.dial[d] = ((k + d) % 2) ? 1.0f : 0.0f;
                const auto px = render (fam, e, l, w, h);
                solid = 0;
                for (int y = 0; y < h; ++y)
                    for (int x = 0; x < w; ++x)
                    {
                        const std::uint32_t c = px[(size_t) (y * w + x)], a = c >> 24;
                        solid += a == 255;
                        if (((c >> 16) & 255) > a || ((c >> 8) & 255) > a || (c & 255) > a) ++bad;
                        if (a > 0 && (x == 0 || y == 0 || x == w - 1 || y == h - 1)) { ++border; edges |= x == 0 ? 1 : x == w - 1 ? 2 : y == 0 ? 4 : 8; }
                    }
                CHECK (solid > w * h / 8, "%s %d state %d: only %d solid pixels", fam.what, e, k, solid);
            }
            CHECK (bad == 0, "%s %d: %d pixels not premultiplied", fam.what, e, bad);
            CHECK (border == 0, "%s %d at %dx%d reaches the border (%d pixels, sides %d)", fam.what, e, w, h, border, edges);
        }
        // every corner of the dials, sounding, struck and quiet, stays inside the frame
        {
            int border = 0;
            for (int corner = 0; corner < 64; ++corner)
                for (float age : { 0.02f, 0.3f, 0.9f, 1.0e9f })
                {
                    toys::Live l = fam.defaults (e);
                    l.time = corner * 0.311; l.level = 1; l.hitAge = age; l.option = corner % 10;
                    for (int d = 0; d < 6; ++d) l.dial[d] = (corner >> d) & 1 ? 1.0f : 0.0f;
                    const auto px = render (fam, e, l, 150, 110);
                    for (int x = 0; x < 150; ++x) border += (px[(size_t) x] >> 24 != 0) + (px[(size_t) (109 * 150 + x)] >> 24 != 0);
                    for (int y = 0; y < 110; ++y) border += (px[(size_t) (y * 150)] >> 24 != 0) + (px[(size_t) (y * 150 + 149)] >> 24 != 0);
                }
            CHECK (border == 0, "%s %d reaches the border at some dial setting (%d pixels)", fam.what, e, border);
        }
        // it moves when idle, and a strike changes it
        if (e < count)
        {
            toys::Live a = fam.defaults (e), b = a, s = a;
            a.time = 1.0; b.time = 2.1; s.time = 1.0; s.hitAge = 0.15f;
            const auto pa = render (fam, e, a, 150, 110);
            CHECK (pa != render (fam, e, b, 150, 110), "%s %d does not move when idle", fam.what, e);
            CHECK (pa != render (fam, e, s, 150, 110), "%s %d does not react to a strike", fam.what, e);
            CHECK (pa == render (fam, e, a, 150, 110), "%s %d does not repeat", fam.what, e);
        }
    }

    // time of one draw, warm
    std::printf ("\n          150x110 ms (mean, worst state)     420x300 ms (mean, worst state)\n");
    double total[2] {};
    for (int e = 0; e <= count; ++e)
    {
        std::printf ("%-10s", fam.names[e]);
        for (int size = 0; size < 2; ++size)
        {
            const int w = size ? 420 : 150, h = size ? 300 : 110, reps = size ? 30 : 100;
            std::vector<std::uint32_t> px ((size_t) (w * h));
            double mean = 0, worst = 0;
            for (int state = 0; state < 3; ++state)
            {
                toys::Live l = fam.defaults (e);
                l.level = state == 0 ? 0.0f : 0.9f;
                l.option = state == 2 ? 1 : 0;
                fam.draw (e, l, fam.accent[e], px.data(), w, h);
                double best = 1.0e9;
                for (int pass = 0; pass < 3; ++pass)                       // the best of three: other programs share the machine
                {
                    const std::clock_t t0 = std::clock();                  // processor time, so a busy machine does not count against it
                    for (int i = 0; i < reps / 3; ++i) { l.time = i * 0.033; l.hitAge = state == 2 ? i * 0.033f : 1.0e9f; fam.draw (e, l, fam.accent[e], px.data(), w, h); }
                    best = std::min (best, 1000.0 * (double) (std::clock() - t0) / CLOCKS_PER_SEC / (reps / 3));
                }
                mean += best / 3; worst = std::max (worst, best);
            }
            total[size] += mean;
            std::printf ("          %6.3f  %6.3f            ", mean, worst);
        }
        std::printf ("\n");
    }
    std::printf ("mean    %15.3f %33.3f\n", total[0] / (count + 1), total[1] / (count + 1));

    if (! dir.empty())
    {
        auto idle = [&] (int e) { auto l = fam.defaults (e); l.time = 1.0; return l; };
        auto playing = [&] (int e) { auto l = fam.defaults (e); l.time = 2.3; l.level = 0.85f; l.hitAge = 0.35f; if (engines && e == eStrings) l.hitAge = 0.2f; return l; };
        auto struck = [&] (int e) { auto l = fam.defaults (e); l.time = 3.1; l.level = 1.0f; l.hitAge = 0.09f; return l; };
        auto turned = [&] (int e) { auto l = fam.defaults (e); l.time = 4.4; l.level = 0.7f; l.hitAge = 0.5f; l.option = engines ? 1 : 3;
                                    for (auto& d : l.dial) d = 1 - d;
                                    return l; };
        sheet (fam, dir + "/" + pre + "sheet.ppm", 420, 300, idle);
        sheet (fam, dir + "/" + pre + "sheet_playing.ppm", 420, 300, playing);
        sheet (fam, dir + "/" + pre + "sheet_struck.ppm", 420, 300, struck);
        sheet (fam, dir + "/" + pre + "sheet_small.ppm", 150, 110, idle);
        sheet (fam, dir + "/" + pre + "sheet_small_playing.ppm", 150, 110, playing);
        sheet (fam, dir + "/" + pre + "sheet_alt.ppm", 420, 300, turned);
        // one strip per toy: eight moments after a strike, then eight idle moments
        for (int e = 0; e < count; ++e)
        {
            Image img (8 * 300, 2 * 220);
            static const float age[8] = { 0.0f, 0.05f, 0.12f, 0.22f, 0.35f, 0.55f, 0.9f, 1.6f };
            for (int k = 0; k < 8; ++k)
            {
                auto l = fam.defaults (e); l.time = 2.0 + age[k]; l.hitAge = age[k]; l.level = 0.8f * std::exp (-age[k]); if (engines && e == eStrings && k >= 5) l.option = 1;
                img.over (render (fam, e, l, 300, 220), 300, 220, k * 300, 0);
                auto i = fam.defaults (e); i.time = k * 0.77;
                img.over (render (fam, e, i, 300, 220), 300, 220, k * 300, 220);
            }
            img.write (dir + "/strip_" + fam.names[e] + ".ppm");
        }
    }
}

int main (int argc, char** argv)
{
    const std::string dir = argc > 1 ? argv[1] : "";
    run (kEngineToys, dir);
    run (kFxToys, dir);

    std::printf (fails ? "\n%d FAILED\n" : "\nall toy checks passed\n", fails);
    return fails ? 1 : 0;
}
