#pragma once

// Caltrop's side of the dice (SkRoll.h): the lots Cast lots draws, and a whole roll of pattern, pitch, sound and feel. Plain C++, no JUCE.

#include "CaltropParams.h"
#include "SkSongs.h"

namespace clt
{
    inline void lots (sk::roll::Rng& r, sk::roll::Lots& out)
    {
        auto R = [&r] { return r.nextFloat(); }; auto chance = [&R] (float p) { return R() < p; };
        const int un = r.nextInt (kNumUnder); const bool hat = isMetal (un) || un == glass || un == voltFirst + vNine, rolls = chance (0.25f);
        const float v[][2] = {
            { pUnder, (float) un }, { pThings, hat && chance (0.35f) ? 0.0f : 1.0f + (float) r.nextInt (5) }, { pRoll, rolls ? 1.0f + (float) r.nextInt (5) : 0.0f }, { pRate, (float) (1 + r.nextInt (5)) },
            { pTip, 35.0f + 60.0f * R() }, { pSpot, hat ? 40.0f + 60.0f * R() : 70.0f * R() }, { pTune, std::round (16.0f * R() - 7.0f) }, { pHexKind, chance (0.25f) ? 1.0f + (float) r.nextInt (4) : 0.0f }, { pHex, 15.0f + 45.0f * R() }, { pCut, 20.0f }, { pReso, 0.0f }, { pBend, un == skin || un >= voltFirst ? 10.0f * R() : 3.0f * R() }, { pWash, 100.0f * R() }, { pRing, 15.0f + 50.0f * R() },
            { pLoose, 30.0f + 70.0f * R() }, { pGap, 20.0f + 70.0f * R() }, { pPress, 70.0f * R() }, { pSmooth, 40.0f + 30.0f * R() }, { pDrive, 45.0f * R() }, { pBody, 30.0f + 30.0f * R() }, { pRattle, 60.0f + 90.0f * R() },
            { pYard, chance (0.5f) ? 0.0f : 50.0f * R() }, { pYardTime, 0.4f + R() }, { pVary, 5.0f + 35.0f * R() }, { pVolume, hat ? -5.5f : -1.0f } };
        for (const auto& q : v) out.push_back ({ (int) q[0], q[1] });
    }

    inline void roll (const sk::roll::Choice& c, float* v, sk::steps::Pattern& p)
    {
        using namespace sk::roll; const sk::roll::Band b = sk::roll::band (c.seed); const sk::roll::Groove& g = groove (b.style); constexpr int me = 2;
        if (c.what & kPatterns)
        {
            sk::roll::Rng r = rngOf (c, me, 0); shape (p, c, b); sk::roll::Lane snare {}, hat {}, rolls {}; const int len = std::clamp (p.length.load(), 1, sk::steps::kMax);
            for (int i = 0; i < sk::steps::kMax; ++i)
            {
                if (sk::roll::at (g.back, i)) put (snare, i, i % 4 == 0 ? 118 : 96);
                else if (i % 2 == 1 && ! sk::roll::at (g.kick, i) && r.chance (0.06f)) put (snare, i, 55, 66);
                if (sk::roll::at (g.hat, i) && r.chance (0.92f)) put (hat, i, i % 4 == 0 ? 108 : i % 2 == 0 ? 92 : 72, r.chance (0.06f) ? 66 : 100, b.style == 1 && r.chance (0.1f) ? 2 + r.nextInt (2) : 1);
                if (i >= len - 4 && i < len && ! sk::roll::at (g.kick, i) && r.chance (0.22f)) put (rolls, i, 70 + 8 * (i % 4), 75, r.chance (0.3f) ? 2 : 1);
            }
            lay (p, 0, snare, c, r, false); lay (p, 1, hat, c, r, false); lay (p, 2, rolls, c, r, false); guard (p);
        }
        if (c.what & kPitch)
        {
            set (v, kParams, pTune, v[pTune] + keyStep (v[pTune], c, b));
        }
        if (c.what & kSounds)
        {
            sk::roll::Rng r = rngOf (c, me, 2), from = rngOf (c, me, 3); sk::roll::Lots l; lots (from, l);
            for (const auto& q : l) if (! among (q.first, { pVolume, pWidth, pVary, pTune })) turn (v, kParams, q.first, q.second, c, r, among (q.first, { pUnder, pThings, pRoll, pRate, pHexKind }));
            // the level that goes with the new source, so that rolls come out about as loud as each other
            if (c.strength != kNudge) { float un = -1.0f, level = v[pVolume]; for (const auto& q : l) if (q.first == pUnder) un = q.second; else if (q.first == pVolume) level = q.second; if (v[pUnder] == un) set (v, kParams, pVolume, level); }
        }
        if (c.what & kFeel) { sk::roll::Rng r = rngOf (c, me, 4); feel (p, c, b, r); loose (v, kParams, c, r, pVary, pRandom, pRandomEnd - pRandom); }
    }

    // this machine's part of a song (its preset is already loaded)
    inline void playSong (const sk::songs::Song& s, float* v, sk::steps::Pattern& p)
    {
        using sk::roll::set;
        sk::songs::writeAll (p, s.part[1], false, s.swing); set (v, kParams, pTune, v[pTune] + sk::roll::intoKey (v[pTune], sk::songs::bandOf (s)));
        // the pad row 1 strikes is the song's preset's, not what was there before
        for (int i = 0; i < kNumPresets; ++i) if (std::string (presets()[(std::size_t) i].name) == s.part[1].preset) { p.note.store (keyOf (presetExtra (i).pad)); p.keyChosen.store (true); }
    }
}
