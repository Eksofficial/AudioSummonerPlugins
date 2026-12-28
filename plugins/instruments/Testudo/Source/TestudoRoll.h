#pragma once

// Testudo's side of the dice (SkRoll.h): the lots Cast lots draws, and a whole roll of pattern, pitch, sound and feel. Plain C++, no JUCE.

#include "TestudoParams.h"
#include "SkSongs.h"

namespace tst
{
    inline void lots (sk::roll::Rng& r, sk::roll::Lots& out)
    {
        auto R = [&r] { return r.nextFloat(); }; auto chance = [&R] (float p) { return R() < p; };
        static const int mixed[7] = { palms, hide, hide, shell, bronze, oak, iron }; const int w = r.nextInt (7);   // 6: every shield its own
        const float hands = chance (0.35f) ? 2.0f + (float) r.nextInt (11) : 1.0f, claps = 3.0f + (float) r.nextInt (9), spread = chance (0.3f) ? -60.0f * R() : 70.0f * R(), tune = std::round (14.0f * R() - 7.0f), bend = 100.0f * R(), ring = 30.0f + 35.0f * R();
        for (int i = 0; i < kShields; ++i)
        {
            const int wl = w == 6 ? mixed[r.nextInt (7)] : w; const float v[kNumOne] = { (float) wl, wl == palms ? (chance (0.75f) ? (float) palm : (float) stick) : (float) r.nextInt (kNumWith), wl == palms ? claps : hands, spread, tune, bend, ring };
            for (int k = 0; k < kNumOne; ++k) out.push_back ({ at (i, k), v[k] });
        }
        const float v[][2] = { { pSpot, 100.0f * R() }, { pSmooth, 40.0f + 30.0f * R() }, { pDrive, 50.0f * R() }, { pYard, 90.0f * R() * R() }, { pYardTime, 0.4f + 1.6f * R() }, { pShut, chance (0.25f) ? 35.0f + 35.0f * R() : 0.0f }, { pVary, 5.0f + 35.0f * R() },
                               { pVolume, w == bronze ? -5.0f : w == hide || w == shell ? -3.5f : w == palms ? 2.5f : w == oak ? 1.0f : -2.0f } };
        for (const auto& q : v) out.push_back ({ (int) q[0], q[1] });
    }

    inline void roll (const sk::roll::Choice& c, float* v, sk::steps::Pattern& p)
    {
        using namespace sk::roll; const sk::roll::Band b = sk::roll::band (c.seed); const sk::roll::Groove& g = groove (b.style); constexpr int me = 4;
        if (c.what & kPatterns)
        {
            sk::roll::Rng r = rngOf (c, me, 0); shape (p, c, b); std::array<sk::roll::Lane, kShields> l {};
            for (int i = 0; i < sk::steps::kMax; ++i)
            {
                if (sk::roll::at (g.back, i)) put (l[0], i, i % 4 == 0 ? 114 : 90);
                if (i % 2 == 0 && ! sk::roll::at (g.kick, i) && ! sk::roll::at (g.back, i)) { if (r.chance (0.12f)) put (l[1], i, 88); else if (r.chance (0.08f)) put (l[2], i, 96); }
                if (i % 16 >= 12 && ! sk::roll::at (g.kick, i) && r.chance (0.1f)) put (l[3], i, 92, 75);
            }
            if (r.chance (0.45f)) put (l[4 % kShields], 0, 104);
            for (int s = 0; s < std::min (kShields, p.lanes()); ++s) lay (p, s, l[(std::size_t) s], c, r, false);
            guard (p);
        }
        if (c.what & kPitch)
        {   // all shields together, so that a kit keeps the steps between them
            const float by = keyStep (v[at (0, oTune)], c, b); for (int s = 0; s < kShields; ++s) { const int id = at (s, oTune); set (v, kParams, id, v[id] + by); }
        }
        if (c.what & kSounds)
        {
            sk::roll::Rng r = rngOf (c, me, 2), from = rngOf (c, me, 3); sk::roll::Lots l; lots (from, l);
            std::array<bool, kShields> whole {}; for (auto& q : whole) q = r.chance (0.5f);
            for (const auto& q : l)
            {
                const int id = q.first;
                if (id < kShields * kNumOne)
                {
                    const int w = id % kNumOne; if (w == oTune) continue;
                    if (c.strength == kNew || (c.strength == kVary && whole[(std::size_t) (id / kNumOne)])) set (v, kParams, id, q.second);
                    else if (c.strength == kNudge) turn (v, kParams, id, q.second, c, r, w == oWall || w == oWith || w == oHands);
                }
                else if (! among (id, { pVolume, pWidth, pVary })) turn (v, kParams, id, q.second, c, r, false);
            }
            // the level that goes with the new walls, so that rolls come out about as loud as each other (on Vary, when most shields changed)
            int taken = 0; for (bool q : whole) taken += q ? 1 : 0;
            if (c.strength == kNew || (c.strength == kVary && 2 * taken > kShields)) for (const auto& q : l) if (q.first == pVolume) set (v, kParams, pVolume, q.second);
        }
        if (c.what & kFeel) { sk::roll::Rng r = rngOf (c, me, 4); feel (p, c, b, r); loose (v, kParams, c, r, pVary, pRandom, pRandomEnd - pRandom); }
    }

    // this machine's part of a song (its preset is already loaded)
    inline void playSong (const sk::songs::Song& s, float* v, sk::steps::Pattern& p)
    {
        using sk::roll::set;
        sk::songs::writeAll (p, s.part[3], false, s.swing);
        const float by = sk::roll::intoKey (v[at (0, oTune)], sk::songs::bandOf (s)); for (int i = 0; i < kShields; ++i) set (v, kParams, at (i, oTune), v[at (i, oTune)] + by);
    }
}
