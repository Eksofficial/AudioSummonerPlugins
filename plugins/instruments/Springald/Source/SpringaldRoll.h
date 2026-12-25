#pragma once

// Springald's side of the dice (SkRoll.h): the lots Cast lots draws, and a whole roll of pattern, pitch, sound and feel. Plain C++, no JUCE.

#include "SpringaldParams.h"
#include "SkSongs.h"

namespace spr
{
    inline void lots (sk::roll::Rng& r, sk::roll::Lots& out)
    {
        auto R = [&r] { return r.nextFloat(); }; auto chance = [&R] (float p) { return R() < p; };
        const int g = r.nextInt (3), kinds[4] = { sinew, skein, throat, glass }, envs[4] = { toSpot, toBright, toDraw, toTwist };                                               // bass, chords, plucks
        const float v[][2] = {
            { pString, (float) (chance (0.5f) ? sCircuits + r.nextInt (sOwn - sCircuits) : g == 1 ? kinds[r.nextInt (4)] : r.nextInt (6)) }, { pChord, g == 1 ? 3.0f + (float) r.nextInt (7) : chance (0.3f) ? 1.0f + (float) r.nextInt (2) : 0.0f }, { pAttack, 0.0f }, { pEnvTo2, 0.0f }, { pEnvTo, chance (0.35f) ? (float) envs[r.nextInt (4)] : 0.0f }, { pEnvAmt, 20.0f + 50.0f * R() }, { pEnvRise, chance (0.3f) ? 250.0f * R() : 0.0f }, { pEnvFall, 100.0f + 900.0f * R() }, { pLands, chance (0.5f) ? 0.0f : 1.0f + (float) r.nextInt (4) }, { pFilter, chance (0.15f) ? 1.0f : 0.0f },
            { pDraw, 30.0f + 60.0f * R() }, { pSpot, 100.0f * R() }, { pBuzz, chance (0.4f) ? 80.0f * R() : 0.0f }, { pTwist, chance (0.3f) ? 60.0f * R() : 0.0f }, { pRange, 25.0f + 45.0f * R() }, { pBright, 38.0f + 42.0f * R() }, { pBite, 85.0f * R() * R() }, { pSwoop, 20.0f + 50.0f * R() }, { pDrive, 50.0f * R() },
            { pYard, chance (0.5f) ? 40.0f * R() : 0.0f }, { pDrift, 10.0f + 50.0f * R() }, { pLow, g ? 0.0f : 45.0f * R() }, { pWidth, 70.0f }, { pGlide, chance (0.15f) && g != 1 ? 25.0f : 0.0f } };
        for (const auto& q : v) out.push_back ({ (int) q[0], q[1] });
    }

    inline void roll (const sk::roll::Choice& c, float* v, sk::steps::Pattern& p)
    {
        using namespace sk::roll; const sk::roll::Band b = sk::roll::band (c.seed); const sk::roll::Groove& g = groove (b.style); constexpr int me = 3;
        if (c.what & kPatterns)
        {
            sk::roll::Rng r = rngOf (c, me, 0); shape (p, c, b); sk::roll::Lane l {};
            for (int i = 0; i < sk::steps::kMax; ++i)
                if (sk::roll::at (g.kick, i)) { if (i % 16 == 0 || r.chance (0.82f)) put (l, i, accent (i)); }
                else if (! sk::roll::at (g.back, i) && i % 2 == 0 && r.chance (b.style == 7 ? 0.1f : 0.24f)) put (l, i, 84);
            for (auto& s : l) s.slide = s.on && r.chance (0.1f);
            l[0].slide = false; put (l, 0, 118); lay (p, 0, l, c, r, false); guard (p);
        }
        if (c.what & kPitch)
        {
            sk::roll::Rng r = rngOf (c, me, 1); std::array<int, sk::steps::kMax> rows {}; static constexpr int pick[12] = { 0, 0, 0, 0, 0, 4, 4, 7, 2, 3, 6, 5 };
            for (auto& q : rows) { q = pick[r.nextInt (12)]; while (q > 0 && q < 7 && ! b.allows (q)) --q; }
            rows[0] = 0; tune (p, c, b, r, p.note.load(), rows);
        }
        if (c.what & kSounds)
        {
            sk::roll::Rng r = rngOf (c, me, 2), from = rngOf (c, me, 3); sk::roll::Lots l; lots (from, l);
            for (const auto& q : l) if (! among (q.first, { pVolume, pWidth })) turn (v, kParams, q.first, q.second, c, r, among (q.first, { pString, pChord, pEnvTo, pEnvTo2, pLands }));
        }
        if (c.what & kFeel) { sk::roll::Rng r = rngOf (c, me, 4); feel (p, c, b, r); loose (v, kParams, c, r, pVary, pRandom, pRandomEnd - pRandom); }
    }

    // this machine's part of a song (its preset is already loaded)
    inline void playSong (const sk::songs::Song& s, float* v, sk::steps::Pattern& p)
    {
        using sk::roll::set;
        sk::songs::writeAll (p, s.part[2], true, s.swing);
        int low = p.note.load(); for (int i = 0; i < kNumPresets; ++i) if (std::string (presets()[(std::size_t) i].name) == s.part[2].preset) low = presetTune (i).key;   // the octave of the song's preset, not of what was there before
        p.note.store (std::clamp (low - low % 12 + s.key, 0, 115)); p.scale.store (sk::songs::bandOf (s).scale()); p.keyChosen.store (true); (void) v;
    }
}
