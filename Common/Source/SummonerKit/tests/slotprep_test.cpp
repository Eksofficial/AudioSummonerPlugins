// g++ -std=c++17 -O2 -I Common/Source/SummonerKit Common/Source/SummonerKit/tests/slotprep_test.cpp -o t_sp && ./t_sp
#include "SkSlotPrep.h"
#include <cstdio>
static int fails = 0;
#define CHECK(c, m) do { if (! (c)) { std::printf ("FAIL: %s\n", m); ++fails; } } while (0)
int main()
{
    const int cap = 48000, slots = 6; const double SR = 48000.0;
    std::vector<float> a ((size_t) slots * cap, 0.0f), m ((size_t) slots * 3, 0.0f);
    auto put = [&] (int s, int len, auto f) { float pk = 0; for (int i = 0; i < len; ++i) { a[(size_t) s * cap + i] = f (i); pk = std::max (pk, std::abs (a[(size_t) s * cap + i])); } m[(size_t) s * 3] = (float) len; m[(size_t) s * 3 + 1] = pk; m[(size_t) s * 3 + 2] = 1; };
    // slot 0: a loud steady tone; 1: a click-like short hit; 2: a tone with a DC offset and 0.2 s of silence at the head; 3: clipped; 4: very quiet; 5: empty
    put (0, 30000, [&] (int i) { return 0.5f * std::sin (i * 0.1f); });
    put (1, 30000, [&] (int i) { return std::exp (-i / 800.0f) * std::sin (i * 0.3f); });
    put (2, 30000, [&] (int i) { return i < 9600 ? 0.2f : 0.5f * std::sin (i * 0.1f) + 0.2f; });
    put (3, 30000, [&] (int i) { return std::max (-1.0f, std::min (1.0f, 3.0f * std::sin (i * 0.1f))); });
    put (4, 30000, [&] (int i) { return 0.004f * std::sin (i * 0.1f); });
    const int first[1] = { 0 }, count[1] = { 5 };
    sk::SlotPrep sp; sp.prepare (slots, cap, SR);
    int n = 0; for (int k = 0; k < 12; ++k) if (sp.step (a, m, first, count, 1)) ++n;
    std::printf ("analysed %d slots\n", n);
    CHECK (n == 5, "five slots analysed once each");
    CHECK ((sp.get (2).warn & sk::SlotPrep::kDc) != 0, "DC offset found");
    double mean = 0; for (int i = 9700; i < 29000; ++i) mean += a[(size_t) 2 * cap + i]; mean /= 19300;
    CHECK (std::abs (mean) < 0.01, "DC offset removed");
    CHECK (std::abs (sp.get (2).head - 9600.0f) < 64.0f && (sp.get (2).warn & sk::SlotPrep::kHeadTrimmed), "silent head found (9600 samples)");
    CHECK ((sp.get (3).warn & sk::SlotPrep::kClipped) != 0, "clipping found");
    CHECK ((sp.get (4).warn & sk::SlotPrep::kQuiet) != 0, "very quiet sound flagged");
    CHECK ((sp.get (0).warn & sk::SlotPrep::kClipped) == 0, "a clean sound is not flagged");
    CHECK (std::abs (a[(size_t) 0 * cap]) < 1e-6f && std::abs (a[(size_t) 0 * cap + 29999]) < 0.05f, "faded ends: no click at the head");
    std::printf ("gains: steady %.2f, hit %.2f, offset %.2f, clipped %.2f, quiet %.2f\n", sp.gainOf (0), sp.gainOf (1), sp.gainOf (2), sp.gainOf (3), sp.gainOf (4));
    CHECK (sp.gainOf (1) > sp.gainOf (0), "the sharp hit is lifted against the steady tone (equal loudness)");
    CHECK (sp.gainOf (3) < 1.0f, "the clipped (loud, dense) sound is brought down");
    // nothing changes the second time round
    int again = 0; for (int k = 0; k < 12; ++k) if (sp.step (a, m, first, count, 1)) ++again;
    CHECK (again == 0, "an analysed slot is left alone until its content changes");
    // a new sound in a slot is analysed again
    put (0, 20000, [&] (int i) { return 0.3f * std::sin (i * 0.2f); });
    int ch = 0; for (int k = 0; k < 12; ++k) if (sp.step (a, m, first, count, 1)) ++ch;
    CHECK (ch == 1, "a changed slot is analysed again");
    std::printf (fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
