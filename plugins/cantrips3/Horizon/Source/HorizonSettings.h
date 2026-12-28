#pragma once

// What a fall is made with, worked out from the parameters: shared by the kept sound's fall (HorizonDsp.h) and the live one (HorizonLive.h).

#include "SkDsp.h"
#include "HorizonParams.h"
#include <algorithm>
#include <cmath>

namespace hzn
{
    enum Part { partWhole = 0, partFall = 1, partEcho = 2 };
    static constexpr double kSubRef = 0.1;   // (1.2.0) a sound at least this loud (gated rms, -20 dB) gets the full tidal sub

    struct Settings
    {
        double length = 8.0, pull = 2.2, redshift = 0.6, lens = 0.55, decay = 0.45, darkHz = 700.0, disc = 0.4, orbitHz = 2.5, sub = 0.3, after = 4.0;
        double echoG = 1.0, outG = 1.0;
        bool loop = true;
        int beats = 0, back = 0;                 // live only

        static Settings from (const float* p)
        {
            Settings s;
            s.length = p[pLength]; s.pull = std::max (1.0f, p[pPull]); s.redshift = p[pRedshift] * 0.01; s.lens = p[pLens] * 0.01; s.decay = p[pDecay] * 0.01;
            s.darkHz = p[pDark]; s.disc = p[pDisc] * 0.01; s.orbitHz = p[pOrbit]; s.sub = p[pSub] * 0.01; s.after = p[pAfter];
            s.echoG = sk::dbToLin (p[pEchoLvl]); s.outG = sk::dbToLin (p[pOutput]); s.loop = p[pLoop] > 0.5f;
            s.beats = (int) std::lround (p[pFallBeats]); s.back = (int) std::lround (p[pBack]);
            return s;
        }
    };

}
