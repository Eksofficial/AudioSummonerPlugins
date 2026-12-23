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
    int n = 0; for (int k = 0; k < 200; ++k) if (sp.step (a, m, first, count, 1)) ++n;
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
    int again = 0; for (int k = 0; k < 200; ++k) if (sp.step (a, m, first, count, 1)) ++again;
    CHECK (again == 0, "an analysed slot is left alone until its content changes");
    // a new sound in a slot is analysed again
    put (0, 20000, [&] (int i) { return 0.3f * std::sin (i * 0.2f); });
    int ch = 0; for (int k = 0; k < 200; ++k) if (sp.step (a, m, first, count, 1)) ++ch;
    CHECK (ch == 1, "a changed slot is analysed again");
    // a saved session: the sounds come back into a new engine and are measured, not cleaned and faded once more
    {
        const auto a1 = a, m1 = m;
        sk::SlotPrep back; back.prepare (slots, cap, SR); back.finish (a, m, first, count, 1);
        CHECK (a == a1 && m == m1, "a sound that was cleaned before is left as it is");
        bool same = true; for (int s = 0; s < 5; ++s) same = same && back.get (s).valid && std::abs (back.gainOf (s) - sp.gainOf (s)) < 1e-4f && back.get (s).head == sp.get (s).head;
        CHECK (same, "and gets the same level");
        sp.recheck (a, m); bool kept = true; for (int s = 0; s < 5; ++s) kept = kept && sp.get (s).valid;
        CHECK (kept, "a restart keeps what is known about the same sounds");
        put (1, 9000, [&] (int i) { return 0.2f * std::sin (i * 0.15f); }); sp.recheck (a, m);
        CHECK (! sp.get (1).valid && sp.get (0).valid, "only the slot with another sound is forgotten");
    }
    // premix: a steady bed and some hits, each bank to its target loudness (a bed lower than a hit)
    {
        const int cap2 = 144000;
        std::vector<float> b2 ((size_t) 4 * cap2, 0.0f), m2 ((size_t) 4 * 3, 0.0f);
        auto put2 = [&] (int s, int len, auto f) { float pk = 0; for (int i = 0; i < len; ++i) { b2[(size_t) s * cap2 + i] = f (i); pk = std::max (pk, std::abs (b2[(size_t) s * cap2 + i])); } m2[(size_t) s * 3] = (float) len; m2[(size_t) s * 3 + 1] = pk; m2[(size_t) s * 3 + 2] = 1; };
        unsigned r = 12345; auto noise = [&] { r = r * 1664525u + 1013904223u; return ((r >> 8) * (1.0f / 8388608.0f)) - 1.0f; };
        float lp = 0;
        put2 (0, 20000, [&] (int i) { return std::exp (-i / 1500.0f) * std::sin (i * 0.4f); });                  // a hit
        put2 (1, 12000, [&] (int i) { return 0.7f * std::exp (-i / 900.0f) * std::sin (i * 0.25f); });           // another hit
        put2 (2, 144000, [&] (int i) { lp += 0.2f * (noise() - lp); return lp * 3.0f; });                        // a steady bed (3 s of noise)
        put2 (3, 144000, [&] (int i) { lp += 0.05f * (noise() - lp); return lp * 8.0f * (1.0f + 0.3f * std::sin (i * 0.0001f)); });   // another bed, a different level
        const int first2[2] = { 0, 2 }, count2[2] = { 2, 2 };
        const float tg[2] = { -18.0f, -26.0f };
        sk::SlotPrep sp2; sp2.prepare (4, cap2, SR); sp2.setTargets (tg, 2);
        for (int k = 0; k < 200; ++k) sp2.step (b2, m2, first2, count2, 2);
        auto played = [&] (int s) { return sp2.get (s).loudDb + 20.0f * std::log10 (sp2.gainOf (s)); };
        std::printf ("loudness (K-weighted, at unit peak): hits %.1f / %.1f dB, beds %.1f / %.1f dB; played at %.1f / %.1f / %.1f / %.1f dB\n", sp2.get (0).loudDb, sp2.get (1).loudDb, sp2.get (2).loudDb, sp2.get (3).loudDb, played (0), played (1), played (2), played (3));
        CHECK (! sp2.get (0).steady && sp2.get (2).steady && sp2.get (3).steady, "the bed is found to be constant, the hit is not");
        CHECK (std::abs (played (0) + 18.0f) < 1.5f && std::abs (played (1) + 18.0f) < 1.5f, "the hits are brought to the hit target");
        CHECK (std::abs (played (2) + 26.0f) < 1.5f && std::abs (played (3) + 26.0f) < 1.5f, "both beds are brought to the bed target, whatever their level");
        CHECK (played (2) < played (0) - 5.0f, "a bed plays well under a hit");
    }
    std::printf (fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
