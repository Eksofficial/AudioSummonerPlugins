#pragma once

// Deadfall's side of the dice (SkRoll.h): the lots Cast lots draws, and a whole roll of pattern, pitch, sound and feel. Plain C++, no JUCE.

#include "DeadfallParams.h"
#include "SkSongs.h"

namespace dfl
{
    inline void lots (sk::roll::Rng& r, sk::roll::Lots& out)
    {
        auto R = [&r] { return r.nextFloat(); }; auto chance = [&R] (float p) { return R() < p; };
        static const int hangs[8] = { 0, 0, 1, 1, 2, 3, 4, 5 };
        const float v[][2] = {
            { pHang, (float) hangs[r.nextInt (8)] }, { pOver, (float) r.nextInt (4) }, { pLetGo, chance (0.35f) ? 1.0f + (float) r.nextInt (4) : 0.0f }, { pGrowlKind, (float) r.nextInt (4) },
            { pHammer, 20.0f + 80.0f * R() }, { pDrop, 26.0f * R() }, { pSpring, 80.0f * R() }, { pDecay, 0.2f * std::pow (12.0f, R()) }, { pSettle, 15.0f + 50.0f * R() }, { pHeft, 20.0f + 50.0f * R() },
            { pFloor, chance (0.5f) ? 55.0f + 35.0f * R() : 0.0f }, { pGrowl, chance (0.45f) ? 30.0f + 65.0f * R() : 0.0f }, { pHold, chance (0.22f) ? 40.0f + 50.0f * R() : 0.0f }, { pEcho, chance (0.4f) ? 15.0f + 70.0f * R() : 0.0f },
            { pDrive, 3.0f + 45.0f * R() }, { pFold, chance (0.35f) ? 15.0f + 60.0f * R() : 0.0f }, { pClip, chance (0.3f) ? 20.0f + 60.0f * R() : 0.0f }, { pYard, chance (0.6f) ? 80.0f * R() : 0.0f }, { pYardTime, 1.2f + 1.8f * R() }, { pRubble, 100.0f * R() }, { pFrame, 20.0f + 40.0f * R() } };
        for (const auto& q : v) out.push_back ({ (int) q[0], q[1] });
    }

    inline void roll (const sk::roll::Choice& c, float* v, sk::steps::Pattern& p)
    {
        using namespace sk::roll; const sk::roll::Band b = sk::roll::band (c.seed); const sk::roll::Groove& g = groove (b.style); constexpr int me = 1;
        if (c.what & kPatterns)
        {
            sk::roll::Rng r = rngOf (c, me, 0); shape (p, c, b); sk::roll::Lane l {};
            for (int i = 0; i < sk::steps::kMax; ++i)
                if (sk::roll::at (g.kick, i)) { if (i == 0 || r.chance (0.9f)) put (l, i, accent (i)); }
                else if (i % 2 == 0 && ! sk::roll::at (g.back, i) && r.chance (0.07f)) put (l, i, 62, 75);
            put (l, 0, 122); lay (p, 0, l, c, r, false); guard (p);
        }
        if (c.what & kPitch)
        {
            sk::roll::Rng r = rngOf (c, me, 1); std::array<int, sk::steps::kMax> rows {};
            for (auto& q : rows) { const float u = r.nextFloat(); q = u < 0.78f ? 0 : u < 0.9f ? 4 : u < 0.96f ? 2 : 6; }
            rows[0] = 0; tune (p, c, b, r, 24, rows);
        }
        if (c.what & kSounds)
        {
            sk::roll::Rng r = rngOf (c, me, 2), from = rngOf (c, me, 3); sk::roll::Lots l; lots (from, l);
            for (const auto& q : l) if (! among (q.first, { pVolume, pWidth, pVary })) turn (v, kParams, q.first, q.second, c, r, among (q.first, { pHang, pOver, pLetGo, pGrowlKind }));
        }
        if (c.what & kFeel) { sk::roll::Rng r = rngOf (c, me, 4); feel (p, c, b, r); loose (v, kParams, c, r, pVary, pRandom, pRandomEnd - pRandom); }
    }

    // this machine's part of a song (its preset is already loaded)
    inline void playSong (const sk::songs::Song& s, float* v, sk::steps::Pattern& p)
    {
        using sk::roll::set;
        sk::songs::writeAll (p, s.part[0], true, s.swing); p.note.store (24 + s.key); p.scale.store (sk::songs::bandOf (s).scale()); p.keyChosen.store (true); (void) v;
    }
}
