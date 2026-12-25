#pragma once

// Palisade's side of the dice (SkRoll.h): the lots Cast lots draws, and a whole roll of pattern, pitch, sound and feel. Plain C++, no JUCE.

#include "PalisadeParams.h"
#include "SkSongs.h"

namespace pal
{
    struct Scale { const char* name; int n; std::array<int, 8> step; };
    constexpr Scale kScales[] = { { "Free", 0, {} }, { "Major pentatonic", 5, { 0, 2, 4, 7, 9 } }, { "Minor pentatonic", 5, { 0, 3, 5, 7, 10 } }, { "Major", 7, { 0, 2, 4, 5, 7, 9, 11 } }, { "Minor", 7, { 0, 2, 3, 5, 7, 8, 10 } }, { "Dorian", 7, { 0, 2, 3, 5, 7, 9, 10 } },
                                  { "Hijaz", 7, { 0, 1, 4, 5, 7, 8, 10 } }, { "Hirajoshi", 5, { 0, 2, 3, 7, 8 } }, { "In", 5, { 0, 1, 5, 7, 8 } }, { "Whole tones", 6, { 0, 2, 4, 6, 8, 10 } }, { "Fourths", 1, { 0 } }, { "Half steps", 1, { 0 } } };
    constexpr int kNumScales = (int) (sizeof (kScales) / sizeof (kScales[0]));
    inline int degree (int scale, int i) { const auto& s = kScales[scale]; return scale == kNumScales - 2 ? 5 * i : scale == kNumScales - 1 ? i : 12 * (i / s.n) + s.step[(size_t) (i % s.n)]; }
    inline void lots (sk::roll::Rng& r, sk::roll::Lots& out)
    {
        auto R = [&r] { return r.nextFloat(); }; auto chance = [&R] (float p) { return R() < p; };
        static constexpr float kLow[kNumMaterials] = { 43, 55, 62, 52, 55, 48 }, kLoud[kNumMaterials] = { 0, 0, -6, -3, -2, -4 }; const bool mixedRow = chance (0.6f); const int one = r.nextInt (kNumMaterials), sc = 1 + r.nextInt (8); const float root = 42.0f + (float) r.nextInt (10), shape = R(), ring = 35.0f + 35.0f * R();
        for (int i = 0; i < kStakes; ++i)
        {
            const int m = mixedRow ? (i < 3 && chance (0.6f) ? (int) hide : r.nextInt (kNumMaterials)) : one; float t = (mixedRow ? root : kLow[m] + (float) (r.nextInt (5))) + (float) degree (sc, i); if (mixedRow) while (t < kLow[m]) t += 12.0f;
            const float v[kNumOne] = { (float) m, m == wood || m == iron || m == bamboo ? (chance (0.75f) ? (float) byStick : (float) byMallet) : chance (0.75f) ? (float) byHand : (float) byMallet, std::min (t, 100.0f), std::clamp (ring + 20.0f * R() - 10.0f, 0.0f, 100.0f), 25.0f + 50.0f * R(), mixedRow ? (chance (0.6f) ? 0.0f : 100.0f * R()) : 100.0f * shape, kLoud[m] - 3.0f * R() };
            for (int k = 0; k < kNumOne; ++k) out.push_back ({ at (i, k), v[k] });
        }
        const float v[][2] = { { pBounce, 40.0f + 48.0f * R() }, { pRail, 80.0f * R() }, { pBuzz, chance (0.3f) ? 60.0f * R() : 0.0f }, { pDrive, 40.0f * R() }, { pYard, 55.0f * R() }, { pYardTime, 0.4f + 1.6f * R() }, { pStones, 1.0f + (float) r.nextInt (3) }, { pPath, (float) r.nextInt (kNumPaths) }, { pSnap, chance (0.35f) ? 0.0f : 2.0f + (float) r.nextInt (4) }, { pPace, 0.25f + 0.45f * R() }, { pVary, 5.0f + 35.0f * R() }, { pVolume, -2.5f } };
        for (const auto& q : v) out.push_back ({ (int) q[0], q[1] });
    }

    // the row climbs the key: from the first stake's octave (climb), otherwise each stake moves to the nearest note of the scale
    inline void tuneRow (float* v, const sk::roll::Band& b, bool climb)
    {
        const int from = (int) std::lround (v[at (0, oTune)]); const int root = std::min (from - from % 12 + b.key, 72);
        for (int s = 0; s < kStakes; ++s)
        {
            const int id = at (s, oTune); int to = root + b.degree (s);
            if (! climb)
            {
                const int now = (int) std::lround (v[id]); int best = 1000;
                for (int o = -1; o < 11; ++o) for (int d = 0; d < 7; ++d) { const int n = 12 * o + b.key + b.degree (d); if (std::abs (n - now) < std::abs (best - now)) best = n; }
                to = best;
            }
            while (to > kParams[id].hi) to -= 12;
            while (to < kParams[id].lo) to += 12;
            v[id] = (float) to;
        }
    }

    inline void roll (const sk::roll::Choice& c, float* v, sk::steps::Pattern& p)
    {
        using namespace sk::roll; const sk::roll::Band b = sk::roll::band (c.seed); const sk::roll::Groove& g = groove (b.style); constexpr int me = 5;
        if (c.what & kPatterns)
        {
            sk::roll::Rng r = rngOf (c, me, 0); shape (p, c, b); std::array<sk::roll::Lane, kStakes> l {}; const int players = 2 + r.nextInt (3);
            for (int n = 0; n < players; ++n)
            {
                const int s = r.nextInt (kStakes); const float thick = b.style == 7 ? 0.08f : n == 0 ? 0.35f : 0.16f;
                for (int i = 0; i < sk::steps::kMax; ++i) if (! sk::roll::at (g.kick, i) && r.chance (i % 2 == 0 ? thick : thick * 0.5f))
                {
                    put (l[(std::size_t) s], i, accent (i) - 8, r.chance (0.1f) ? 66 : 100); const float u = r.nextFloat();
                    l[(std::size_t) s][(std::size_t) i].row = u < 0.6f ? open : u < 0.8f ? slap : u < 0.96f ? mute : bass;
                }
            }
            for (int s = 0; s < std::min (kStakes, p.lanes()); ++s) lay (p, s, l[(std::size_t) s], c, r, true);
            guard (p, open);
        }
        if (c.what & kPitch)
        {
            tuneRow (v, b, c.strength == sk::roll::kNew);
        }
        if (c.what & kSounds)
        {
            sk::roll::Rng r = rngOf (c, me, 2), from = rngOf (c, me, 3); sk::roll::Lots l; lots (from, l);
            std::array<bool, kStakes> whole {}; for (auto& q : whole) q = r.chance (0.5f);
            for (const auto& q : l)
            {
                const int id = q.first;
                if (id < kStakes * kNumOne)
                {
                    const int w = id % kNumOne; if (w == oTune) continue;
                    if (c.strength == kNew || (c.strength == kVary && whole[(std::size_t) (id / kNumOne)])) set (v, kParams, id, q.second);
                    else if (c.strength == kNudge) turn (v, kParams, id, q.second, c, r, w == oMat || w == oWith);
                }
                else if (! among (id, { pVolume, pWidth, pVary })) turn (v, kParams, id, q.second, c, r, among (id, { pStones, pPath, pSnap }));
            }
        }
        if (c.what & kFeel) { sk::roll::Rng r = rngOf (c, me, 4); feel (p, c, b, r); loose (v, kParams, c, r, pVary, pRandom, pRandomEnd - pRandom); }
    }

    // this machine's part of a song (its preset is already loaded)
    inline void playSong (const sk::songs::Song& s, float* v, sk::steps::Pattern& p)
    {
        using sk::roll::set;
        const sk::songs::Strokes strokes { open, slap, mute, bass }; sk::songs::writeAll (p, s.part[4], false, s.swing, &strokes); tuneRow (v, sk::songs::bandOf (s), false);
    }
}
