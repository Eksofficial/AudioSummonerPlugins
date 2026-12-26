#pragma once

// Prism 3.0's presets. Groups: '-' Init, 'M' music, 'P' post and mix, 'G' game and design. A lane names the echoes from the first one on.

namespace prm
{
    inline const Bank& bank()
    {
        static const Bank b = []
        {
            const std::vector<Make> all =
            {
                { "Init",               '-', {} },
                // ---- music
                { "Plain Echo",         'M', { { pEchoes, 1 }, { pTime, 380 }, { pFeedback, 45 }, { pColour, cDark }, { pDepth, 20 } } },
                Make ("Ping Pong 1/8", 'M', { { pEchoes, 1 }, { pSync, 1 }, { pDiv, 2 }, { pRouting, rPingPong }, { pFeedback, 55 }, { pDepth, 30 }, { pWidth, 100 } }),
                { "Four On The Floor",  'M', { { pEchoes, 4 }, { pSync, 1 }, { pDiv, 7 }, { pFeedback, 35 }, { pRouting, rPingPong }, { pMix, 38 } } },
                { "Dotted Dream",       'M', { { pEchoes, 3 }, { pSync, 1 }, { pDiv, 6 }, { pFeedback, 55 }, { pDepth, 40 }, { pWobble, 18 }, { pWidth, 90 } } },
                Make ("Stairs Of Fifths", 'M', { { pEchoes, 4 }, { pSync, 1 }, { pDiv, 7 }, { pRouting, rCascade }, { pFeedback, 40 }, { pMix, 40 } }).pitch ({ 0, 7, 7, -14 }),
                Make ("Octave Ladder", 'M', { { pEchoes, 3 }, { pTime, 720 }, { pRouting, rCascade }, { pFeedback, 35 }, { pDepth, 30 }, { pMix, 40 } }).pitch ({ 0, 12, -12 }),
                { "Shimmer Wash",       'M', { { pMode, mShimmer }, { pEchoes, 6 }, { pPattern, 90 }, { pTime, 640 }, { pFeedback, 62 }, { pDepth, 35 }, { pWidth, 100 }, { pMix, 42 } } },
                { "Fifth Shimmer",      'M', { { pMode, mShimmer }, { pInterval, 7 }, { pEchoes, 4 }, { pTime, 540 }, { pFeedback, 55 }, { pDepth, 30 }, { pMix, 40 } } },
                { "Sinking Bells",      'M', { { pMode, mDeShimmer }, { pEchoes, 4 }, { pTime, 800 }, { pFeedback, 60 }, { pColour, cDark }, { pDepth, 35 }, { pMix, 40 } } },
                { "Backwards Choir",    'M', { { pEchoes, 4 }, { pTime, 900 }, { pReverse, 100 }, { pGrain, 260 }, { pFeedback, 55 }, { pDepth, 30 }, { pMix, 45 } } },
                Make ("Every Other Backwards", 'M', { { pEchoes, 4 }, { pSync, 1 }, { pDiv, 7 }, { pReverse, 50 }, { pFeedback, 45 }, { pGrain, 180 } }),
                { "Tape Slap",          'M', { { pEchoes, 1 }, { pMode, mDoppler }, { pTime, 95 }, { pFeedback, 15 }, { pColour, cWarm }, { pDepth, 45 }, { pWobble, 30 }, { pMix, 30 } } },
                { "Worn Tape",          'M', { { pEchoes, 3 }, { pMode, mDoppler }, { pTime, 620 }, { pFeedback, 60 }, { pColour, cWarm }, { pDepth, 55 }, { pWobble, 42 }, { pWobRate, 0.8f } } },
                Make ("Harp Strum", 'M', { { pEchoes, 6 }, { pPattern, 0 }, { pTime, 420 }, { pFeedback, 30 }, { pMix, 40 }, { pWidth, 100 } }).pitch ({ 0, 4, 7, 12, 16, 19 }).level ({ 100, 92, 85, 80, 72, 66 }),
                Make ("Minor Arpeggio", 'M', { { pEchoes, 4 }, { pSync, 1 }, { pDiv, 7 }, { pFeedback, 45 }, { pMix, 42 } }).pitch ({ 3, 7, 12, 0 }),
                Make ("Fading Away", 'M', { { pEchoes, 8 }, { pTime, 900 }, { pFeedback, 20 }, { pWidth, 90 } }).level ({ 100, 90, 80, 70, 60, 50, 40, 30 }).filter ({ 0, -6, -12, -18, -24, -30, -36, -42 }),
                Make ("Swell Into It", 'M', { { pEchoes, 6 }, { pSync, 1 }, { pDiv, 7 }, { pReverse, 100 }, { pGrain, 120 }, { pFeedback, 15 }, { pMix, 40 } }).level ({ 30, 40, 52, 66, 82, 100 }),
                { "Polyrhythm Plucks",  'M', { { pEchoes, 7 }, { pPattern, 100 }, { pSync, 1 }, { pDiv, 8 }, { pFeedback, 40 }, { pColour, cWood }, { pDepth, 40 }, { pWidth, 100 }, { pMix, 42 } } },
                { "Adrift At Night",    'M', { { pEchoes, 6 }, { pPattern, 80 }, { pTime, 1100 }, { pRouting, rAdrift }, { pFeedback, 60 }, { pColour, cDark }, { pDepth, 40 }, { pMix, 42 } } },
                // ---- post and mix
                { "Vocal Throw",        'P', { { pEchoes, 2 }, { pSync, 1 }, { pDiv, 5 }, { pFeedback, 35 }, { pColour, cThin }, { pDepth, 30 }, { pDuck, 60 }, { pMix, 30 } } },
                { "Dialogue Slap Room", 'P', { { pEchoes, 5 }, { pPattern, 100 }, { pTime, 70 }, { pFeedback, 10 }, { pDepth, 30 }, { pMix, 18 }, { pWidth, 60 } } },
                Make ("Doubler", 'P', { { pEchoes, 2 }, { pTime, 38 }, { pFeedback, 0 }, { pWobble, 35 }, { pDepth, 0 }, { pMix, 40 }, { pWidth, 100 } }).pitch ({ -0.1f, 0.1f }),
                { "Ducked Quarter",     'P', { { pEchoes, 1 }, { pSync, 1 }, { pDiv, 5 }, { pFeedback, 50 }, { pDuck, 80 }, { pDepth, 30 } } },
                { "Kick Ducked",        'P', { { pEchoes, 3 }, { pSync, 1 }, { pDiv, 5 }, { pFeedback, 55 }, { pDuck, 85 }, { pDuckKey, 1 }, { pDuckAtk, 2 }, { pDuckRel, 160 }, { pMix, 45 } } },
                { "Keyed By The Voice", 'P', { { pEchoes, 2 }, { pSync, 1 }, { pDiv, 6 }, { pFeedback, 50 }, { pDuck, 90 }, { pDuckKey, 2 }, { pDuckRel, 300 }, { pColour, cDark }, { pDepth, 30 }, { pMix, 45 } } },
                { "Radio Ping",         'P', { { pEchoes, 2 }, { pTime, 260 }, { pFeedback, 48 }, { pColour, cCrush }, { pDepth, 55 }, { pMix, 35 } } },
                { "Trailer Boom",       'P', { { pEchoes, 3 }, { pPattern, 25 }, { pTime, 520 }, { pFeedback, 45 }, { pColour, cDistort }, { pDepth, 25 }, { pDuck, 40 }, { pMix, 36 } } },
                { "Cut With The Song",  'P', { { pEchoes, 4 }, { pSync, 1 }, { pDiv, 7 }, { pFeedback, 55 }, { pTail, 1 } } },
                { "Fade With The Song", 'P', { { pEchoes, 4 }, { pSync, 1 }, { pDiv, 7 }, { pFeedback, 75 }, { pTail, 2 }, { pFade, 3 } } },
                { "Two Bar Repeat",     'P', { { pEchoes, 4 }, { pSync, 1 }, { pDiv, 7 }, { pFeedback, 45 }, { pFrzBars, 2 } } },
                // ---- game and design
                Make ("Canyon", 'G', { { pEchoes, 5 }, { pPattern, 90 }, { pTime, 1400 }, { pFeedback, 40 }, { pDepth, 45 }, { pMix, 38 }, { pWidth, 100 } }).level ({ 100, 80, 70, 55, 45 }),
                { "Stone Well",         'G', { { pEchoes, 8 }, { pPattern, 75 }, { pTime, 480 }, { pFeedback, 55 }, { pColour, cStone }, { pDepth, 65 }, { pMix, 42 } } },
                { "Iron Corridor",      'G', { { pEchoes, 6 }, { pPattern, 40 }, { pTime, 240 }, { pFeedback, 55 }, { pColour, cMetal }, { pDepth, 60 }, { pMix, 40 } } },
                { "Hollow Log",         'G', { { pEchoes, 4 }, { pPattern, 10 }, { pTime, 130 }, { pFeedback, 45 }, { pColour, cWood }, { pDepth, 75 }, { pMix, 45 } } },
                Make ("Ice Cave Drips", 'G', { { pEchoes, 7 }, { pPattern, 100 }, { pTime, 1300 }, { pFeedback, 45 }, { pColour, cIce }, { pDepth, 50 }, { pMix, 40 }, { pWidth, 100 } }).pitch ({ 12, 0, 7, 0, 19, 0, 0 }),
                Make ("Spell Cast", 'G', { { pEchoes, 6 }, { pRouting, rCascade }, { pTime, 600 }, { pFeedback, 30 }, { pPath, 1 }, { pStep, 120 }, { pMix, 45 } }).pitch ({ 2, 2, 2, 2, 2, 2 }),
                Make ("Falling Spiral", 'G', { { pEchoes, 8 }, { pRouting, rCascade }, { pTime, 1000 }, { pFeedback, 45 }, { pPath, 1 }, { pStep, 90 }, { pColour, cDark }, { pDepth, 25 }, { pMix, 45 } }).pitch ({ -1, -1, -1, -1, -1, -1, -1, -1 }),
                Make ("Around Your Head", 'G', { { pEchoes, 8 }, { pTime, 800 }, { pFeedback, 35 }, { pPath, 1 }, { pStep, 45 }, { pMix, 40 }, { pWidth, 100 } }).place ({ 0, 45, 90, 135, 180, -135, -90, -45 }),
                Make ("Behind You", 'G', { { pEchoes, 4 }, { pTime, 520 }, { pFeedback, 40 }, { pWidth, 100 }, { pMix, 38 } }).place ({ 130, -130, 165, -165 }),
                { "Broken Transmission",'G', { { pEchoes, 5 }, { pPattern, 100 }, { pTime, 350 }, { pFeedback, 60 }, { pColour, cCrush }, { pDepth, 70 }, { pReverse, 40 }, { pGrain, 90 }, { pPath, 3 } } },
                { "Folded Sonar",       'G', { { pEchoes, 3 }, { pSync, 0 }, { pTime, 1500 }, { pFeedback, 55 }, { pColour, cFold }, { pDepth, 45 }, { pMix, 36 } } },
                Make ("Ghost In The Vents", 'G', { { pMode, mDeShimmer }, { pInterval, 3 }, { pRouting, rAdrift }, { pEchoes, 6 }, { pTime, 1600 }, { pReverse, 60 }, { pGrain, 320 }, { pFeedback, 65 }, { pDepth, 45 }, { pMix, 50 } }),
                Make ("Footsteps Down A Hall", 'G', { { pEchoes, 5 }, { pPattern, 50 }, { pTime, 700 }, { pFeedback, 15 }, { pMix, 34 } }).level ({ 100, 75, 58, 44, 32 }).filter ({ -5, -12, -20, -30, -42 }).place ({ -20, 20, -30, 30, -40 }),
                { "Robot Stutter",      'G', { { pEchoes, 8 }, { pPattern, 50 }, { pTime, 220 }, { pFeedback, 20 }, { pColour, cDistort }, { pDepth, 20 }, { pMix, 45 }, { pWidth, 40 } } },
            };
            Bank out;
            for (const auto& m : all) { out.presets.push_back (m.p); out.groups += m.group; }
            return out;
        }();
        return b;
    }
}
