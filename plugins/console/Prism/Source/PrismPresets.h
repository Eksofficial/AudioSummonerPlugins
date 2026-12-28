#pragma once

// Prism's factory presets. A preset is a shape (or a ground), what is drawn over it, and the controls it moves. The first 34 began as
// Hailstone's; the rest use what Prism adds (feedback, backwards echoes, wobble). Menu groups: '-' Init, 'M' music, 'P' post, 'G' game.

#include "PrismParams.h"
#include <functional>

namespace prm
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
            v.push_back (stonePreset ("Skipping Stone", gHills, 3, { { pSurface, 1 }, { pSurfAmt, 45 }, { pBounce, 88 }, { pShape, 40 }, { pLaunch, 2.4f }, { pShatter, 18 }, { pPieces, 3 }, { pHuman, 25 } }));
            v.push_back (stonePreset ("Dropped Coin", gFlat, 1, { { pSurface, 2 }, { pSurfAmt, 70 }, { pSize, 8 }, { pBounce, 95 }, { pShape, 10 }, { pGravity, 1.4f }, { pStartX, 40 }, { pStartY, 55 }, { pLaunch, 0.5f }, { pHuman, 30 } }, [=] (Lanes& l, Roll&) { line (l.semi, 0, 3); }));
            v.push_back (stonePreset ("Boulder On The Stairs", gSteps, 1, { { pSurface, 1 }, { pSurfAmt, 65 }, { pSize, 95 }, { pHard, 62 }, { pBounce, 78 }, { pShape, 70 }, { pGravity, 0.8f }, { pStartX, 4 }, { pStartY, 78 }, { pLaunch, 1.9f }, { pPitch, -7 }, { pShatter, 45 }, { pPieces, 5 }, { pScatter, 220 }, { pShards, 14 }, { pHuman, 35 } }));
            v.push_back (stonePreset ("Bone Dice", gRubble, 5, { { pSurface, 3 }, { pSurfAmt, 80 }, { pSize, 12 }, { pBounce, 92 }, { pShape, 90 }, { pGravity, 2.2f }, { pLaunch, 2.8f }, { pHuman, 60 } }, [=] (Lanes& l, Roll& r) { for (auto& s : l.semi) s = (float) (4 * r.bip()); }));
            v.push_back (stonePreset ("Into The Pit", gPit, 1, { { pSurface, 1 }, { pSurfAmt, 30 }, { pBounce, 92 }, { pShape, 35 }, { pStartX, 8 }, { pStartY, 100 }, { pSize, 60 }, { pLaunch, 1.2f }, { pHard, 60 }, { pRepeat, 25 } }, [=] (Lanes& l, Roll&) { line (l.semi, 0, -14); sweep (l.cut, 17000, 1400); }));
            v.push_back (stonePreset ("Marbles On Ice", gFlat, 2, { { pSurface, 4 }, { pSurfAmt, 75 }, { pSize, 5 }, { pBounce, 95 }, { pShape, 0 }, { pGravity, 2.6f }, { pStartX, 10 }, { pLaunch, 3.2f }, { pShatter, 35 }, { pPieces, 3 }, { pScatter, 160 }, { pShards, 5 }, { pHuman, 45 } }));
            v.push_back (stonePreset ("Moon Rocks", gCanyon, 1, { { pSurface, 1 }, { pSurfAmt, 35 }, { pGravity, 0.17f }, { pBounce, 88 }, { pShape, 50 }, { pStartX, 6 }, { pLaunch, 1.1f }, { pHard, 55 }, { pSize, 70 }, { pPitch, -5 }, { pSpread, 160 }, { pHuman, 20 } }));
            v.push_back (stonePreset ("Pinball Crypt", gCanyon, 2, { { pSurface, 2 }, { pSurfAmt, 50 }, { pSize, 20 }, { pGravity, 0.9f }, { pBounce, 96 }, { pShape, 0 }, { pStartX, 45 }, { pStartY, 60 }, { pLaunch, 9 }, { pAngle, -28 }, { pSet, 4 }, { pHuman, 15 } }, [=] (Lanes& l, Roll& r) { for (auto& s : l.semi) s = (float) (12 * r.uni()); }));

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
            const float level[] = { 0, -1.7f, -0.2f, 0.5f, 0.8f, -1.3f, 4.4f, 2.5f, 1.3f, 13, 6, 7.5f, 2.5f, 1.5f, 11, 7, 10.5f, 0, 9, 7, 6, 4, -6, 2, 1, 1, 0, 0, -2, 3.5f, -7, 5.5f, 1, 12 };
            static_assert (sizeof (level) / sizeof (float) == 34, "a level for every preset");
            for (size_t i = 0; i < v.size() && i < 34; ++i) v[i].values.push_back ({ pEcho, level[i] });

            // ---- what Prism adds: echoes as they come round again
            auto evenly = [] (int n, float fromLevel, float toLevel, float width)
            {
                return [=] (Lanes& l, Roll&)
                {
                    for (int i = 0; i < kEchoes; ++i)
                    {
                        l.time[i] = 100.0f * (float) std::min (i + 1, n) / (float) n; l.dist[i] = 1.0f;
                        l.level[i] = fromLevel + (toLevel - fromLevel) * (n > 1 ? (float) std::min (i, n - 1) / (float) (n - 1) : 0.0f);
                        l.az[i] = i % 2 ? width : -width;
                    }
                };
            };
            auto last = [] (Lanes& l, int n, float semi) { l.semi[n - 1] = semi; };
            v.push_back (drawnPreset ("Plain Echo", sEven, 1, { { pCount, 1 }, { pLength, 380 }, { pFeedback, 45 }, { pFbTone, 6000 }, { pMix, 40 } }, evenly (1, 90, 90, 0)));
            v.push_back (drawnPreset ("Ping Pong Eighths", sEven, 1, { { pCount, 2 }, { pSync, 1 }, { pDiv, 1 }, { pFeedback, 55 }, { pFbTone, 7000 }, { pMix, 40 } }, evenly (2, 100, 80, 80)));
            v.push_back (drawnPreset ("Crystal Stair", sEven, 1, { { pCount, 4 }, { pSync, 1 }, { pDiv, 3 }, { pFeedback, 72 }, { pFbTone, 12000 }, { pMix, 42 } },
                                      [=] (Lanes& l, Roll& r) { evenly (4, 90, 70, 55) (l, r); last (l, 4, 12); }));
            v.push_back (drawnPreset ("Sinking Stair", sEven, 2, { { pCount, 3 }, { pLength, 900 }, { pFeedback, 70 }, { pFbTone, 5000 }, { pMix, 40 } },
                                      [=] (Lanes& l, Roll& r) { evenly (3, 90, 70, 45) (l, r); last (l, 3, -5); }));
            v.push_back (drawnPreset ("Fifths For Ever", sEven, 3, { { pCount, 3 }, { pSync, 1 }, { pDiv, 3 }, { pFeedback, 92 }, { pFeed, 1 }, { pMix, 45 }, { pDuck, 6 } },
                                      [=] (Lanes& l, Roll& r) { evenly (3, 100, 85, 70) (l, r); l.semi[1] = 7; l.semi[2] = 12; }));
            v.push_back (drawnPreset ("Backwards Choir", sEven, 4, { { pCount, 4 }, { pLength, 1800 }, { pReverse, 100 }, { pGrain, 260 }, { pFeedback, 55 }, { pFbTone, 7000 }, { pMix, 45 } }, evenly (4, 100, 70, 60)));
            v.push_back (drawnPreset ("Every Other Backwards", sEven, 4, { { pCount, 4 }, { pSync, 1 }, { pDiv, 5 }, { pReverse, 50 }, { pGrain, 180 }, { pFeedback, 40 } }, evenly (4, 100, 70, 60)));
            v.push_back (drawnPreset ("Worn Tape", sEven, 5, { { pCount, 3 }, { pLength, 960 }, { pWobble, 55 }, { pWobRate, 0.8f }, { pFeedback, 62 }, { pFbTone, 3200 }, { pMix, 38 } }, evenly (3, 90, 55, 30)));
            v.push_back (drawnPreset ("Ducked Quarter", sEven, 6, { { pCount, 1 }, { pSync, 1 }, { pDiv, 1 }, { pFeedback, 55 }, { pFbTone, 6000 }, { pDuck, 14 }, { pDuckRel, 220 }, { pMix, 45 } }, evenly (1, 95, 95, 0)));
            const float more[] = { 4.0f, 0, 1.0f, 2.0f, 0, 0, 0, 3.5f, 6.5f };   // by the same numbers
            for (size_t i = 34, k = 0; i < v.size() && k < sizeof (more) / sizeof (float); ++i, ++k) v[i].values.push_back ({ pEcho, more[k] });
            return v;
        }();
        return list;
    }

    // the preset menu's columns, one letter a preset: '-' Init, 'M' music, 'P' post and mix, 'G' game and design
    inline const char* presetGroups()
    {
        static const std::string g = []
        {
            std::string s ("-");
            s += std::string (8 + 5 + 5 + 8, 'G');    // the ground, shatter, things that fly, magic
            s += std::string (4, 'M'); s += std::string (3, 'P');
            s += std::string (8, 'M'); s += std::string (1, 'P');
            return s;
        }();
        return g.c_str();
    }
}
