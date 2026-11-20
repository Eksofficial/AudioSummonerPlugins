// Offline test for SkRoom.h (no JUCE).
// g++ -std=c++17 -O2 -I Common/Source/SummonerKit -I plugins/standalones/Masonry/Source plugins/standalones/Hollow/tests/room_test.cpp -o /tmp/room_test && /tmp/room_test
#include "SkRoom.h"
#include "MasonryDsp.h"   // test only: the material table must match Masonry's

#include <cmath>
#include <cstdio>
#include <cstring>
#include <random>
#include <string>

using namespace sk::room;

static int failures = 0;
#define CHECK(cond, ...) do { if (! (cond)) { ++failures; std::printf ("  FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static bool same (const RoomData& a, const RoomData& b)
{
    return std::memcmp (&a, &b, sizeof (RoomData)) == 0;
}

int main()
{
    std::printf ("SkRoom test\n");

    // --- material table vs Masonry
    CHECK (numMaterials() == masonry::Engine::numMaterials(), "material count %d vs %d", numMaterials(), masonry::Engine::numMaterials());
    for (int i = 0; i < numMaterials(); ++i)
    {
        CHECK (std::strcmp (materialName (i), masonry::Engine::materialName (i)) == 0, "name %d", i);
        // (the classic reflectance and cutoff in SkRoom are reference only since Masonry has its own classic table; the shared table is alpha7)
        CHECK (materialAlpha (i, 0) == 0.5f * (materialAlpha7 (i, 0) + materialAlpha7 (i, 1)), "low band alpha %d", i);
        CHECK (materialAlpha (i, 1) == (materialAlpha7 (i, 2) + materialAlpha7 (i, 3) + materialAlpha7 (i, 4)) / 3.0f, "mid band alpha %d", i);
        { const auto ps = physicalSurface (i); CHECK (ps.reflectance >= 0.0f && ps.reflectance <= 1.0f && ps.cutoffHz >= 700.0f && ps.hpHz >= 0.0f, "physical surface %d", i); }
        for (int b = 0; b < kAlphaBands; ++b) CHECK (materialAlpha7 (i, b) > 0.0f && materialAlpha7 (i, b) <= 1.0f, "alpha7 %d %d", i, b);
        for (int b = 0; b < 3; ++b)
            CHECK (materialAlpha (i, b) > 0.f && materialAlpha (i, b) <= 1.f, "alpha range %d %d", i, b);
        CHECK (materialIndex (materialName (i)) == i, "index of name %d", i);
    }
    CHECK (materialIndex ("  vaulted STONE ") == MatVaultedStone, "case-insensitive name");
    CHECK (materialIndex ("Lava") == -1, "unknown material");

    // --- round trip (default and random)
    {
        RoomData a, b;
        CHECK (fromText (toText (a), b) && same (a, b), "default round trip");
        std::mt19937 rng (7);
        std::uniform_real_distribution<float> u (0.f, 1.f);
        int bad = 0;
        for (int it = 0; it < 2000; ++it)
        {
            RoomData r;
            r.w = 2 + 58 * u (rng); r.d = 2 + 58 * u (rng); r.h = 2 + 28 * u (rng);
            r.srcX = r.w * u (rng); r.srcY = r.d * u (rng); r.srcZ = r.h * u (rng);
            r.lisX = r.w * u (rng); r.lisY = r.d * u (rng); r.lisZ = r.h * u (rng);
            r.sizeScale = 0.25f + 3.75f * u (rng);
            r.seed = (int) rng();
            for (int& m : r.material) m = (int) (rng() % kNumMaterials);
            r.occupancy = u (rng); r.openness = u (rng);
            RoomData q;
            if (! fromText (toText (r), q) || ! same (r, q)) ++bad;
        }
        CHECK (bad == 0, "random round trips: %d mismatches", bad);
    }

    // --- header handling
    {
        RoomData r; r.w = 33.f;
        const RoomData keep = r;
        CHECK (! fromText ("", r) && same (r, keep), "empty");
        CHECK (! fromText ("width=10\n", r) && same (r, keep), "no header");
        CHECK (! fromText ("AudioSummonerRoomX 1\nwidth=10\n", r) && same (r, keep), "bad header tag");
        CHECK (! fromText ("AudioSummonerRoom one\nwidth=10\n", r) && same (r, keep), "bad version");
        CHECK (! fromText ("AudioSummonerRoom 0\n", r) && same (r, keep), "version 0");
        CHECK (fromText ("\xEF\xBB\xBF\r\n  AudioSummonerRoom 1 \r\nwidth = 10 \r\n", r) && r.w == 10.f, "BOM / CRLF / spaces");
        RoomData r2;
        CHECK (fromText ("AudioSummonerRoom 2\nwidth=20\nfutureKey=whatever\n", r2) && r2.w == 20.f, "newer version, unknown key");
    }

    // --- garbage values keep the previous value, clamping
    {
        RoomData r;
        const char* txt =
            "AudioSummonerRoom 1\n"
            "# comment\n"
            "width=abc\n"           // keep 12
            "depth=1e999\n"         // overflow: keep 9
            "height=nan\n"          // keep 4
            "srcX=inf\n"            // keep
            "lisX=7,5\n"            // comma decimal: keep
            "sizeScale=100\n"       // clamp 4
            "occupancy=-3\n"        // clamp 0
            "openness=2\n"          // clamp 1
            "seed=99999999999\n"    // clamp INT_MAX
            "matWest=Lava\n"        // unknown: keep Plaster
            "matEast=metal\n"       // case-insensitive
            "matFloor=\n"           // empty: keep
            "=5\n"
            "noequals\n"
            "srcY=1e3\n";           // clamp to d
        CHECK (fromText (txt, r), "garbage file with valid header parses");
        CHECK (r.w == 12.f && r.d == 9.f && r.h == 4.f, "bad dims kept (%g %g %g)", r.w, r.d, r.h);
        CHECK (r.srcX == 6.f && r.lisX == 6.f, "bad positions kept");
        CHECK (r.sizeScale == 4.f && r.occupancy == 0.f && r.openness == 1.f, "clamped scalars");
        CHECK (r.seed == INT_MAX, "seed clamp %d", r.seed);
        CHECK (r.material[West] == MatPlaster && r.material[East] == MatMetal && r.material[Floor] == MatFlagstone, "materials");
        CHECK (r.srcY == r.d, "srcY clamped to depth");

        RoomData s;
        fromText ("AudioSummonerRoom 1\nwidth=0.5\ndepth=500\nheight=-1\nlisZ=50\n", s);
        CHECK (s.w == 2.f && s.d == 60.f && s.h == 2.f && s.lisZ == 2.f, "dim/pos clamps %g %g %g %g", s.w, s.d, s.h, s.lisZ);

        // toText clamps hostile structs (NaN, out of range, bad material index)
        RoomData h; h.w = NAN; h.d = 1e9f; h.material[2] = 99; h.material[3] = -5; h.openness = INFINITY;
        RoomData back;
        CHECK (fromText (toText (h), back), "hostile struct writes a valid file");
        CHECK (back.w == 12.f && back.d == 60.f && back.material[2] == kNumMaterials - 1 && back.material[3] == 0 && back.openness == 0.f,
               "hostile struct clamped (%g %g %d %d %g)", back.w, back.d, back.material[2], back.material[3], back.openness);
    }

    // --- random bytes never crash
    {
        std::mt19937 rng (3);
        for (int it = 0; it < 3000; ++it)
        {
            std::string s = (it & 1) ? "AudioSummonerRoom 1\n" : "";
            const int n = (int) (rng() % 400);
            for (int i = 0; i < n; ++i)
            {
                const unsigned k = rng() % 20;
                if (k == 0) s += '\n'; else if (k == 1) s += '='; else s += (char) (rng() % 256);
            }
            RoomData r;
            fromText (s, r);
            CHECK (r.w >= 2.f && r.w <= 60.f && std::isfinite (r.srcX) && r.srcX <= r.w, "random input stays legal");
        }
        std::string big = "AudioSummonerRoom 1\n" + std::string (300000, 'x') + "=" + std::string (300000, '9') + "\n";
        RoomData r;
        CHECK (fromText (big, r) && r.w == 12.f, "huge line");
    }

    std::printf (failures == 0 ? "ALL PASSED\n" : "%d FAILURES\n", failures);
    return failures == 0 ? 0 : 1;
}
