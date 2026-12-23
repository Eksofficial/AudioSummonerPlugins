#pragma once

// Hailstone's factory presets and hover texts. A preset is a shape (or a ground), what is drawn over it, and the controls it moves.

#include "HailstoneParams.h"
#include <functional>

namespace hail
{
    using PV = std::vector<std::pair<int, float>>;

    inline sk::Preset drawnPreset (const char* name, int shape, uint32_t seed, PV set, const std::function<void (Lanes&, Roll&)>& draw = {})
    {
        Lanes l; shapePattern (shape, seed, l); Roll r (seed + 400u); if (draw) draw (l, r);
        l.toParams (set); return { name, std::move (set) };
    }
    inline sk::Preset stonePreset (const char* name, int ground, uint32_t seed, PV set, const std::function<void (Lanes&, Roll&)>& draw = {})
    {
        set.push_back ({ pSource, 1.0f }); float g[kGround]; shapeGround (ground, seed, g); for (int i = 0; i < kGround; ++i) set.push_back ({ pGround0 + i, g[i] });
        return drawnPreset (name, sBounce, seed, std::move (set), draw);
    }

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> list = []
        {
            std::vector<sk::Preset> v;
            auto line = [] (float* lane, float a, float b) { for (int i = 0; i < kEchoes; ++i) lane[i] = a + (b - a) * (float) i / 15.0f; };
            auto sweep = [] (float* cut, float a, float b) { for (int i = 0; i < kEchoes; ++i) cut[i] = a * std::pow (b / a, (float) i / 15.0f); };
            auto all = [] (float* lane, float x) { for (int i = 0; i < kEchoes; ++i) lane[i] = x; };

            v.push_back (drawnPreset ("Sixteen Stones", sBounce, 1, {}));   // the plugin as it opens

            // ---- the ground
            v.push_back (stonePreset ("Skipping Stone", gHills, 3, { { pSurface, 1 }, { pSurfAmt, 45 }, { pBounce, 80 }, { pLaunch, 2.4f }, { pShatter, 18 }, { pPieces, 3 }, { pHuman, 25 } }));
            v.push_back (stonePreset ("Dropped Coin", gFlat, 1, { { pSurface, 2 }, { pSurfAmt, 70 }, { pSize, 8 }, { pBounce, 83 }, { pGravity, 1.4f }, { pStartX, 40 }, { pStartY, 55 }, { pLaunch, 0.5f }, { pHuman, 30 } }, [=] (Lanes& l, Roll&) { line (l.semi, 0, 3); }));
            v.push_back (stonePreset ("Boulder On The Stairs", gSteps, 1, { { pSurface, 1 }, { pSurfAmt, 65 }, { pSize, 95 }, { pHard, 62 }, { pBounce, 42 }, { pGravity, 0.8f }, { pStartX, 4 }, { pStartY, 78 }, { pLaunch, 1.9f }, { pPitch, -7 }, { pShatter, 45 }, { pPieces, 5 }, { pScatter, 220 }, { pShards, 14 }, { pHuman, 35 } }));
            v.push_back (stonePreset ("Bone Dice", gRubble, 5, { { pSurface, 3 }, { pSurfAmt, 80 }, { pSize, 12 }, { pBounce, 66 }, { pGravity, 2.2f }, { pLaunch, 2.8f }, { pHuman, 60 } }, [=] (Lanes& l, Roll& r) { for (auto& s : l.semi) s = (float) (4 * r.bip()); }));
            v.push_back (stonePreset ("Into The Pit", gPit, 1, { { pSurface, 5 }, { pSurfAmt, 40 }, { pBounce, 74 }, { pStartX, 8 }, { pStartY, 100 }, { pSize, 60 }, { pLaunch, 1.2f }, { pHard, 80 }, { pRepeat, 25 } }, [=] (Lanes& l, Roll&) { line (l.semi, 0, -14); sweep (l.cut, 17000, 1400); }));
            v.push_back (stonePreset ("Marbles On Ice", gFlat, 2, { { pSurface, 4 }, { pSurfAmt, 75 }, { pSize, 5 }, { pBounce, 88 }, { pGravity, 2.6f }, { pStartX, 10 }, { pLaunch, 3.2f }, { pShatter, 35 }, { pPieces, 3 }, { pScatter, 160 }, { pShards, 5 }, { pHuman, 45 } }));
            v.push_back (stonePreset ("Moon Rocks", gCanyon, 1, { { pSurface, 1 }, { pSurfAmt, 35 }, { pGravity, 0.17f }, { pBounce, 70 }, { pStartX, 6 }, { pLaunch, 1.1f }, { pHard, 55 }, { pSize, 70 }, { pPitch, -5 }, { pSpread, 160 }, { pHuman, 20 } }));
            v.push_back (stonePreset ("Pinball Crypt", gCanyon, 2, { { pSurface, 2 }, { pSurfAmt, 50 }, { pSize, 20 }, { pGravity, 0.9f }, { pBounce, 92 }, { pStartX, 45 }, { pStartY, 60 }, { pLaunch, 9 }, { pAngle, -28 }, { pSet, 4 }, { pHuman, 15 } }, [=] (Lanes& l, Roll& r) { for (auto& s : l.semi) s = (float) (12 * r.uni()); }));

            // ---- shatter
            v.push_back (drawnPreset ("Glass Rain", sScatter, 4, { { pLength, 1500 }, { pSurface, 4 }, { pSurfAmt, 55 }, { pSize, 10 }, { pShatter, 80 }, { pPieces, 7 }, { pScatter, 260 }, { pShards, 16 }, { pHuman, 50 }, { pFilter, 0 } }, [=] (Lanes& l, Roll& r) { for (int i = 0; i < kEchoes; ++i) { l.semi[i] = (float) (12 * r.uni()); l.type[i] = 2; l.cut[i] = 500; } }));
            v.push_back (drawnPreset ("Frozen Solid Then Not", sAccel, 2, { { pLength, 900 }, { pSurface, 4 }, { pSurfAmt, 60 }, { pShatter, 100 }, { pPieces, 6 }, { pScatter, 320 }, { pShards, 12 }, { pHuman, 25 } }, [=] (Lanes& l, Roll&) { line (l.semi, -5, 7); }));
            v.push_back (drawnPreset ("Debris Field", sScatter, 9, { { pLength, 1100 }, { pSurface, 1 }, { pSurfAmt, 50 }, { pShatter, 100 }, { pPieces, 8 }, { pScatter, 460 }, { pShards, 11 }, { pSpread, 150 }, { pHuman, 70 } }, [=] (Lanes& l, Roll& r) { for (int i = 0; i < kEchoes; ++i) { l.semi[i] = (float) (-9 + 14 * r.uni()); l.cut[i] = (float) (2500 + 14000 * r.uni()); } }));
            v.push_back (drawnPreset ("Broken Pottery", sSwarm, 6, { { pLength, 520 }, { pSurface, 3 }, { pSurfAmt, 45 }, { pSize, 0 }, { pShatter, 70 }, { pPieces, 5 }, { pScatter, 150 }, { pShards, 8 }, { pHuman, 55 } }, [=] (Lanes& l, Roll& r) { for (auto& s : l.semi) s = (float) (8 * r.bip()); }));
            v.push_back (drawnPreset ("Cavern Collapse", sRicochet, 7, { { pLength, 3600 }, { pSurface, 1 }, { pSurfAmt, 40 }, { pSize, 80 }, { pHard, 70 }, { pShatter, 85 }, { pPieces, 7 }, { pScatter, 600 }, { pShards, 15 }, { pSpread, 160 }, { pRepeat, 35 }, { pHuman, 60 } }, [=] (Lanes& l, Roll& r) { for (int i = 0; i < kEchoes; ++i) { l.semi[i] = (float) (-16 + 10 * r.uni()); l.cut[i] = (float) (900 + 5000 * r.uni()); } }));

            // ---- things that fly
            v.push_back (drawnPreset ("Ricochet", sRicochet, 2, { { pLength, 850 }, { pSurface, 2 }, { pSurfAmt, 35 }, { pSize, 0 }, { pHuman, 40 } }, [=] (Lanes& l, Roll&) { line (l.semi, 9, -10); for (int i = 0; i < kEchoes; ++i) { l.type[i] = 1; l.cut[i] = 4800.0f * std::pow (0.86f, (float) i); l.res[i] = 38; } }));
            v.push_back (drawnPreset ("Arrow Volley", sSwarm, 3, { { pLength, 1300 }, { pSpread, 120 }, { pHuman, 45 }, { pShatter, 15 }, { pPieces, 2 } }, [=] (Lanes& l, Roll& r) { for (int i = 0; i < kEchoes; ++i) { l.semi[i] = (float) (5 * r.bip()); l.dist[i] = (float) (2 + 12 * r.uni()); } }));
            v.push_back (drawnPreset ("Shrapnel", sScatter, 12, { { pLength, 380 }, { pSurface, 2 }, { pSurfAmt, 60 }, { pSize, 10 }, { pShatter, 60 }, { pPieces, 6 }, { pScatter, 200 }, { pShards, 18 }, { pSpread, 170 }, { pHuman, 60 } }, [=] (Lanes& l, Roll& r) { for (int i = 0; i < kEchoes; ++i) { l.semi[i] = (float) (15 * r.uni()); l.type[i] = 2; l.cut[i] = (float) (300 + 2500 * r.uni()); } }));
            v.push_back (drawnPreset ("Meteor Shower", sScatter, 21, { { pLength, 2600 }, { pPitch, -12 }, { pSurface, 1 }, { pSurfAmt, 30 }, { pSize, 90 }, { pShatter, 55 }, { pPieces, 6 }, { pScatter, 340 }, { pShards, 20 }, { pSpread, 180 }, { pHuman, 65 } }, [=] (Lanes& l, Roll& r) { for (int i = 0; i < kEchoes; ++i) l.semi[i] = (float) (7 * r.bip()); }));
            v.push_back (drawnPreset ("Wing Swarm", sSwarm, 8, { { pLength, 420 }, { pRepeat, 62 }, { pSpread, 130 }, { pHuman, 35 } }, [=] (Lanes& l, Roll& r) { for (int i = 0; i < kEchoes; ++i) { l.semi[i] = (float) (3 + 9 * r.uni()); l.type[i] = 1; l.cut[i] = (float) (900 + 3500 * r.uni()); l.res[i] = 22; } }));

            // ---- magic
            v.push_back (drawnPreset ("Falling Stars", sEven, 3, { { pLength, 2200 }, { pSet, 4 }, { pSurface, 4 }, { pSurfAmt, 25 }, { pSize, 0 }, { pRepeat, 25 }, { pDuck, 5 } }, [=] (Lanes& l, Roll&) { line (l.semi, 24, -12); line (l.dist, 7, 1); }));
            v.push_back (drawnPreset ("Spell Trail", sBounce, 5, { { pLength, 1700 }, { pSet, 7 }, { pDuck, 6 }, { pHuman, 20 }, { pShatter, 30 }, { pPieces, 3 }, { pShards, 12 }, { pScatter, 240 } }, [=] (Lanes& l, Roll&) { line (l.semi, 0, 24); sweep (l.cut, 1200, 17000); line (l.res, 45, 10); }));
            v.push_back (drawnPreset ("Rune Chimes", sScatter, 15, { { pLength, 1900 }, { pSet, 4 }, { pSurface, 2 }, { pSurfAmt, 85 }, { pSize, 15 }, { pRepeat, 30 }, { pDuck, 4 } }, [=] (Lanes& l, Roll& r) { for (auto& s : l.semi) s = (float) (-7 + 26 * r.uni()); }));
            v.push_back (drawnPreset ("Summoning Circle", sEven, 1, { { pLength, 2000 }, { pSet, 6 }, { pPitch, -12 }, { pRepeat, 55 }, { pDuck, 5 } }, [=] (Lanes& l, Roll&) { for (int i = 0; i < kEchoes; ++i) { l.az[i] = (float) (-180.0 + 22.5 * i); l.level[i] = 90; l.dist[i] = 1.5f; l.semi[i] = (float) (i % 4 == 3 ? 12 : i % 2 ? 7 : 0); l.cut[i] = 900.0f + 700.0f * (float) (i % 8); l.res[i] = 45; } }));
            v.push_back (drawnPreset ("Portal Charge", sAccel, 5, { { pLength, 2400 }, { pTone, 160 } }, [=] (Lanes& l, Roll&) { line (l.semi, -17, 19); sweep (l.cut, 500, 17000); line (l.res, 55, 10); }));
            v.push_back (drawnPreset ("Arcane Buzz", sEven, 7, { { pLength, 1000 }, { pTighten, 100 }, { pTone, 98 }, { pRepeat, 75 }, { pSpread, 60 } }, [=] (Lanes& l, Roll&) { all (l.level, 94); }));
            v.push_back (drawnPreset ("Plucked From Nothing", sEven, 9, { { pTighten, 100 }, { pTone, 220 }, { pRepeat, 70 }, { pSpread, 40 }, { pTrigger, 1 }, { pHitLen, 60 }, { pSurface, 3 }, { pSurfAmt, 25 } }, [=] (Lanes& l, Roll&) { line (l.level, 100, 82); all (l.dist, 1); }));
            v.push_back (drawnPreset ("Blink Away", sAccel, 9, { { pLength, 700 }, { pTighten, 35 }, { pTone, 300 }, { pDuck, 3 } }, [=] (Lanes& l, Roll&) { line (l.semi, 0, 24); line (l.level, 100, 62); line (l.dist, 1, 18); line (l.az, -20, 150); }));

            // ---- time
            v.push_back (drawnPreset ("Clockwork", sEven, 2, { { pSync, 1 }, { pDiv, 5 }, { pGrid, 5 }, { pSurface, 2 }, { pSurfAmt, 40 }, { pSize, 0 }, { pDuck, 4 } }, [=] (Lanes& l, Roll&) { for (int i = 0; i < kEchoes; ++i) { l.level[i] = i % 4 == 3 ? 100.0f : (i % 2 ? 78.0f : 58.0f); l.semi[i] = i % 4 == 3 ? 0.0f : 5.0f; } }));
            v.push_back (drawnPreset ("Skeleton March", sEven, 5, { { pSync, 1 }, { pDiv, 5 }, { pCount, 12 }, { pSurface, 3 }, { pSurfAmt, 85 }, { pSize, 18 }, { pShatter, 28 }, { pPieces, 4 }, { pScatter, 45 }, { pShards, 4 }, { pHuman, 14 } }, [=] (Lanes& l, Roll&) { const float st[12] = { 12.5f, 25, 31.25f, 37.5f, 50, 62.5f, 68.75f, 75, 87.5f, 93.75f, 96.9f, 100 }; for (int i = 0; i < 12; ++i) { l.time[i] = st[i]; l.level[i] = i % 3 == 2 ? 74.0f : 96.0f; l.semi[i] = (float) ((i * 5) % 7 - 3); } }));
            v.push_back (drawnPreset ("Tumbling Arpeggio", sEven, 4, { { pSync, 1 }, { pDiv, 5 }, { pGrid, 5 }, { pSet, 7 }, { pRepeat, 35 }, { pDuck, 6 } }, [=] (Lanes& l, Roll&) { const float a[8] = { 0, 3, 7, 12, 15, 12, 7, 3 }; for (int i = 0; i < kEchoes; ++i) { l.semi[i] = a[i % 8]; l.cut[i] = 2200.0f + 900.0f * (float) (i % 8); l.res[i] = 30; } }));
            v.push_back (drawnPreset ("War Drums Far And Near", sEven, 6, { { pSync, 1 }, { pDiv, 7 }, { pCount, 10 }, { pPitch, -5 }, { pSurface, 5 }, { pSurfAmt, 22 }, { pHuman, 10 } }, [=] (Lanes& l, Roll&) { const float st[10] = { 12.5f, 18.75f, 25, 37.5f, 50, 62.5f, 68.75f, 75, 93.75f, 100 }; for (int i = 0; i < 10; ++i) { l.time[i] = st[i]; l.level[i] = i % 2 ? 92.0f : 100.0f; l.dist[i] = i % 3 ? 6.0f : 1.5f; l.semi[i] = i % 3 ? -4.0f : 0.0f; } }));

            // ---- close and plain
            v.push_back (drawnPreset ("Dungeon Footfall", sRicochet, 11, { { pLength, 620 }, { pCount, 9 }, { pHard, 72 }, { pSpread, 110 }, { pHuman, 25 }, { pMix, 42 } }, [=] (Lanes& l, Roll&) { sweep (l.cut, 7000, 900); line (l.level, 84, 58); }));
            v.push_back (drawnPreset ("Bigger Impact", sSwarm, 14, { { pLength, 110 }, { pPitch, -4 }, { pSpread, 90 }, { pHuman, 35 }, { pShatter, 30 }, { pPieces, 4 }, { pScatter, 90 }, { pShards, 8 } }, [=] (Lanes& l, Roll& r) { for (int i = 0; i < kEchoes; ++i) { l.semi[i] = (float) (-10 * r.uni()); l.level[i] = 92.0f - 3.0f * (float) i; } }));
            v.push_back (drawnPreset ("Hailstorm", sScatter, 30, { { pLength, 480 }, { pRepeat, 70 }, { pSurface, 4 }, { pSurfAmt, 45 }, { pSize, 0 }, { pShatter, 50 }, { pPieces, 4 }, { pScatter, 300 }, { pShards, 9 }, { pSpread, 180 }, { pHuman, 80 }, { pDuck, 3 } }, [=] (Lanes& l, Roll& r) { for (int i = 0; i < kEchoes; ++i) { l.semi[i] = (float) (12 * r.uni()); l.type[i] = 2; l.cut[i] = 700; } }));

            // Echo Level, so that on hits the echoes carry about as much as the dry sound (measured by tests/t_presets.cpp), in the order above
            const float level[] = { 0, 0.5f, 0.5f, 0.5f, 2, -2.5f, 2, 4.5f, 2, 13, 6, 7.5f, 2.5f, 1.5f, 11, 7, 10.5f, 0, 9, 7, 6, 4, -6, 2, 1, 1, 0, 0, -2, 3.5f, -7, 5.5f, 1, 12 };
            static_assert (sizeof (level) / sizeof (float) == 34, "a level for every preset");
            for (size_t i = 0; i < v.size() && i < 34; ++i) v[i].values.push_back ({ pEcho, level[i] });
            return v;
        }();
        return list;
    }

    inline const char* help (int i)
    {
        if (i >= pGround0 && i < pTime0) return "One point of the ground. Draw the whole ground on the plate in Terrain.";
        if (i >= pTime0 && i < pLevel0) return "When this echo comes, as a share of Length. Drag across the plate in TIME to draw all 16, or drag a stone on the time line.";
        if (i >= pLevel0 && i < pSemi0) return "How loud this echo is: 40 dB from top to bottom, off at the very bottom.";
        if (i >= pSemi0 && i < pCut0) return "This echo's pitch, -24 to +24 semitones. Pitch Set pulls it to a scale or a chord.";
        if (i >= pCut0 && i < pRes0) return "This echo's filter frequency. A low-pass at the top is open: no filter.";
        if (i >= pRes0 && i < pType0) return "This echo's filter resonance.";
        if (i >= pType0 && i < pAz0) return "This echo's filter: low-pass, band-pass or high-pass.";
        if (i >= pAz0 && i < pDist0) return "Which way this echo comes from: 0 in front, 90 right, -90 left, 180 behind.";
        if (i >= pDist0) return "How far away this echo is: quieter and duller with distance.";
        switch (i)
        {
            case pSource:   return "Where the times come from. Drawn: the 16 echoes you draw. Terrain: a stone thrown over the ground you draw; every landing is an echo, its time, level, brightness and place from the real impact. The Pitch and Filter lanes work in both.";
            case pCount:    return "How many echoes, 1 to 16.";
            case pLength:   return "The time of the last echo: stretches or squeezes the drawn pattern. In Terrain it counts only with Tempo Sync, which makes the last landing fall on it.";
            case pSync:     return "The length follows the host's tempo (Synced Length). In Terrain the whole fall is fitted to it.";
            case pDiv:      return "The pattern's length in notes, with Tempo Sync on.";
            case pGrid:     return "Pulls every echo to the nearest of this many equal steps of the length.";
            case pTighten:  return "Squeezes the pattern, whatever its shape, until the echoes stand so close that they fuse into a tone at Tone.";
            case pTone:     return "The pitch the echoes fuse into when Tighten is at 100 %.";
            case pRepeat:   return "Plays the whole pattern again and again, each time quieter by this much. With Tighten up it makes the tone ring longer.";
            case pPitch:    return "Moves all 16 echoes up or down. 0 with nothing drawn costs no CPU.";
            case pPitchAmt: return "How far the drawn pitches reach: 0 flattens them, 200 % doubles them, below 0 turns them upside down.";
            case pSet:      return "Pulls the drawn pitches to a scale or chord (0 = the sound's own pitch).";
            case pFilter:   return "Moves all 16 filter frequencies up or down in octaves.";
            case pStartX:   return "Where the stone is let go, from left to right. Drag the stone on the plate.";
            case pStartY:   return "How high the stone is let go.";
            case pLaunch:   return "How hard the stone is thrown. 0 = dropped. Drag the arrow's tip on the plate.";
            case pAngle:    return "Which way it is thrown: 0 right, 90 up, 180 left, -90 down.";
            case pGravity:  return "How hard the ground pulls: low is slow and floating (the moon is 0.17 g), high is quick and hard.";
            case pBounce:   return "How much of its speed the stone keeps when it lands. High: many landings that speed up into a buzz.";
            case pSize:     return "How big the stone is. Big: the surface rings lower and the landings are duller. Small: high and bright.";
            case pHard:     return "How hard the stone is. Soft stones land dull; in Terrain a slow landing is duller than a fast one.";
            case pWalls:    return "Walls at both ends of the ground, which the stone strikes and bounces off. Off: it leaves over the edge and the echoes end.";
            case pSkip:     return "The sound itself is the first landing, and the echoes are the landings after it. Off: the sound is the throw, and the first echo comes when the stone has fallen.";
            case pSurface:  return "What the echoes land on: it rings with your sound. Works in Drawn and Terrain.";
            case pSurfAmt:  return "How much of the surface's own ring you hear in each echo.";
            case pShatter:  return "Echoes break where they land into smaller, higher, shorter pieces thrown around them. Past 35 % the pieces bounce on; at the top one hit becomes a field of debris.";
            case pPieces:   return "How many pieces each echo breaks into.";
            case pScatter:  return "How long the pieces keep falling after the landing.";
            case pShards:   return "How much higher the pieces sound than the echo they came from.";
            case pSpread:   return "How wide the echoes are placed: 0 all in front, 100 % as drawn, 200 % twice the angle.";
            case pRotate:   return "Turns every echo's place around you.";
            case pDistance: return "How far the drawn distances reach. 0 brings every echo close.";
            case pTrigger:  return "Every Sound: everything on the track is echoed. On Hits: only a piece of each hit (Hit Length) is let into the echoes, so a bed or a tail is not.";
            case pSens:     return "How small a hit still counts, for On Hits, the falling stones, Humanise and pitched attacks.";
            case pHitLen:   return "On Hits: how much of each hit is echoed.";
            case pHuman:    return "Every hit gets its own small changes in time, level, pitch and place; in Terrain each hit is a slightly different throw.";
            case pFreeze:   return "Holds one variation: every hit gets the same one. RE-ROLL finds another.";
            case pDuck:     return "Turns the echoes down while the sound itself is playing.";
            case pMix:      return "Dry to echoes only. At 50 % both are at full level.";
            case pEcho:     return "The level of the echoes alone.";
            case pOutput:   return "The level of everything, before the ceiling.";
            case pCeiling:  return "The look-ahead limiter's ceiling. Presets leave it alone.";
            default:        return "";
        }
    }
}
