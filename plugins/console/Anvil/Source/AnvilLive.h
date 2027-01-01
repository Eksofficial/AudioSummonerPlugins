#pragma once

// Which of Anvil's controls change the sound just now (1.23.0). The window greys the others and says why; they still take the mouse. The window and
// tests/t_live.cpp read the same rules. get (i) gives a parameter in its own units.

#include "AnvilParams.h"
#include <algorithm>

namespace anv
{
    struct Live
    {
        bool heard[4] {}, atk[4] {}, sus[4] {}, drv[4] {}, full[4] {}, clean[4] {};      // clean: the colour Velvet, which oversampling does not touch. full: Amount is over 0. The rest: the band has any of it, the Intensity map, Drive All and Busy Mix included
        bool wet = true, sat = true, delta = false, anySolo = false, mapOn = false, moved = false;      // moved: a band's Level is off 0, or a band is silent

        template <class Get> explicit Live (Get&& get)
        {
            delta = get (pDelta) > 0.5f; wet = delta || get (pMix) > 0.0f; sat = get (pSatMix) > 0.0f; mapOn = get (pIntens) > 0.0f;
            for (int b = 0; b < 4; ++b) anySolo = anySolo || get (pSolo0 + b) > 0.5f;
            const int w = std::clamp ((int) (get (pWeapon) + 0.5f), 0, 5); const float in = get (pIntens) * 0.01f;
            for (int b = 0; b < 4; ++b)
            {
                auto cell = [&] (int row) { return in * (w > 0 ? kWeaponGrid[w][row * 4 + b] : (float) get (pIgA0 + row * 4 + b)); };
                heard[b] = wet && (anySolo ? get (pSolo0 + b) > 0.5f : get (pMute0 + b) < 0.5f);
                full[b] = get (pDepth0 + b) > 0.0f; clean[b] = (int) (get (pType0 + b) + 0.5f) == tVelvet;
                moved = moved || std::abs (get (pLvl0 + b)) > 0.04f || ! heard[b];
                atk[b] = std::abs (get (pAtk0 + b) + cell (0)) > 0.01f;
                sus[b] = std::abs (get (pSus0 + b) + cell (1)) > 0.01f || (b < 2 && get (pBusy) > 0.0f);
                moved = moved || std::abs (cell (3)) > 0.01f;
                drv[b] = get (pDrv0 + b) + cell (2) > 0.01f || get (pDrvAll) > 0.0f;
            }
        }

        bool works (int b) const { return heard[b] && full[b]; }                            // the band's Attack, Sustain and Drive reach the output
        bool shaping (int b) const { return works (b) && (atk[b] || sus[b]); }
        bool driven (int b) const { return works (b) && sat && drv[b]; }
        template <class F> static bool any (F&& f) { return f (0) || f (1) || f (2) || f (3); }
        bool anyWorks() const { return any ([this] (int b) { return works (b); }); }
        bool anyShaping() const { return any ([this] (int b) { return shaping (b); }); }
        bool anyDriven() const { return any ([this] (int b) { return driven (b); }); }

        // does turning this control change the sound now?
        bool can (int p) const
        {
            if (p >= pAtk0 && p < pAtk0 + 8) return works ((p - pAtk0) % 4);
            if (p >= pDrv0 && p < pDrv0 + 4) return works (p - pDrv0) && sat;
            if (p >= pLvl0 && p < pLvl0 + 4) return heard[p - pLvl0];
            if (p >= pType0 && p < pType0 + 4) return driven (p - pType0);
            if (p >= pDepth0 && p < pDepth0 + 4) { const int b = p - pDepth0; return heard[b] && (atk[b] || sus[b] || (sat && drv[b])); }
            if (p >= pX1 && p <= pX3) { const int b = p - pX1; return heard[b] || heard[b + 1]; }
            switch (p)
            {
                case pMix:    return ! delta;                                        // lit even with nothing set: a greyed Mix reads as broken
                case pDrvAll: return sat && anyWorks();
                case pSpeed:  case pFast: case pSlow: return anyShaping() || (hitFollow && anyDriven());
                case pRange:  return anyShaping();
                case pFloor:  return any ([this] (int b) { return works (b) && sus[b]; });
                case pHitSat: return anyDriven();
                case pOver:   return any ([this] (int b) { return driven (b) && ! clean[b]; });
                case pStMode: return anyShaping() || anyDriven();
                case pSatPos: return any ([this] (int b) { return shaping (b) && driven (b); });
                case pSatMix: return any ([this] (int b) { return works (b) && drv[b]; });
                case pWeapon: return mapOn && wet;
                case pOutput: case pCeiling: return ! wet || any ([this] (int b) { return heard[b]; });
                default:      return true;
            }
        }
        bool hitFollow = false;                                                             // Drive Follows is off its middle

        // the line in a band's own little screen when it has nothing to show, or nullptr
        const char* bandSays (int b) const
        {
            if (! heard[b]) return ! wet ? "MIX IS 0: NOT HEARD" : (anySolo ? "ANOTHER BAND IS SOLOED" : "MUTED");
            if (! full[b])  return "AMOUNT IS 0: LEFT AS IT IS";
            if (! atk[b] && ! sus[b] && ! (drv[b] && sat)) return "TURN ATTACK, SUSTAIN OR DRIVE";
            return nullptr;
        }
    };

    template <class Get> Live liveNow (Get&& get) { Live l (get); l.hitFollow = std::abs (get (pHitSat)) > 0.0f; return l; }
}
