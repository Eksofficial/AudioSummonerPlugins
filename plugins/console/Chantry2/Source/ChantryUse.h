#pragma once

// Which controls can change the sound just now (2.3.0), plain C++. The window greys the others and says why; tests/t_use.cpp proves both sides:
// a control that is not greyed changes the sound, a greyed one changes nothing at all. `get (i)` gives the value of setting i.

#include "ChantryParams.h"
#include <cmath>

namespace chy
{
    template <class G> struct Use
    {
        G get;
        int  fxAt (int place) const { const int f = (int) std::lround (get (pPlace0 + place)) - 1; return f >= 0 && f < kNumFx ? f : -1; }
        bool journey() const { return get (pJMode) > 0.5f; }                                                        // it moves Intensity, so the dial is not read
        bool anyIntensity() const { return journey() ? get (pJFrom) > 0.0f || get (pJTo) > 0.0f : get (pIntensity) > 0.0f; }
        bool stands (int place) const { return fxAt (place) >= 0 && get (pOn0 + place) > 0.5f; }                     // an effect is here and on
        bool amount (int place) const { return stands (place) && anyIntensity(); }                                   // its Amount is at work
        bool plays (int place) const { return amount (place) && get (fxParam (fxAt (place), oAmount)) > 0.0f; }      // it is heard, so its other controls are at work
        int  move (int place) const { return (int) std::lround (get (fxParam (fxAt (place), oMove))); }
        bool moves (int place) const { return plays (place) && move (place) != mStill; }
        bool heard (int fx) const { for (int k = 0; k < kPlaces; ++k) if (fxAt (k) == fx && plays (k)) return true; return false; }
        bool anyPlays() const { for (int k = 0; k < kPlaces; ++k) if (plays (k)) return true; return false; }
        bool before (int place) const { for (int k = 0; k < place; ++k) if (stands (k)) return true; return false; }  // Answers has an effect to listen to (without one it hears your sound)

        bool intensity() const { if (journey()) return false; for (int k = 0; k < kPlaces; ++k) if (stands (k) && get (fxParam (fxAt (k), oAmount)) > 0.0f) return true; return false; }
        bool duck() const { return anyPlays() || get (pCrowd) > 0.5f; }
        bool duckRelease() const { return get (pDuck) > 0.0f && duck(); }
        bool tone() const { return anyPlays() || get (pEarly) > 0.0f; }                                               // EXTRAS: the two cuts work on what the effects and the first echoes add
        bool key() const { return heard (fStrings); }
        bool scale() const { return heard (fStrings) || (heard (fChoir) && get (fxParam (fChoir, oB)) > 0.0f); }      // the Choir sings the Scale only with some Harmony
        bool breath() const { for (int k = 0; k < kPlaces; ++k) if (moves (k) && move (k) == mBreathes && get (fxParam (fxAt (k), oMoveAmt)) > 0.0f) return true; return false; }
    };
    template <class G> Use<G> use (G g) { return Use<G> { g }; }
}
