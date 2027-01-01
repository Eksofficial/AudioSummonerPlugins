#pragma once

// Prism's simple main page (4.3.0): five dials. What they stand for follows what makes the echoes (your drawing or the falling stone), Tempo Sync and
// Tighten, so that none of them is a dead knob. idle() is the other half: the controls of the full pages that can change nothing just now, which the
// window greys. The window and tests/t_simple.cpp read the same two functions.

#include "PrismPattern.h"

namespace prm
{
    inline constexpr int kSimpleDials = 5;
    struct SimpleDial { int param; const char* name; const char* says; bool held = false; };   // held: greyed, it can change nothing just now

    inline SimpleDial simpleDial (int slot, const float* p, int stay = -1)     // stay: what the fourth dial goes on showing (staysOn)
    {
        const bool stone = p[pSource] > 0.5f, sync = p[pSync] > 0.5f, fused = p[pTighten] >= 99.9f;
        switch (slot)
        {
            case 0:  return { pCount, "Echoes", "FEW OR MANY" };
            case 1:
                if (fused) return { pTone, "Tone", "THE NOTE THEY MELT INTO" };      // (fully tightened, the length is gone: the echoes stand one Tone period apart)
                if (sync)  return { pDiv, "Length", "IN STEPS WITH THE SONG" };
                return stone ? SimpleDial { pGravity, "Gravity", "SLOW OR FAST FALL" } : SimpleDial { pLength, "Length", "SHORT OR LONG" };
            case 2:  return stone ? SimpleDial { pBounce, "Bounce", "HOW LONG IT BOUNCES" } : SimpleDial { pFilter, "Filter", "DARKER OR BRIGHTER" };
            case 3:
            {   // Feedback sends back the last echo: in a pattern of many that fades out it is hardly heard, so there the dial plays the whole pattern again. Whichever of the two is up is shown.
                const bool feed = stay == pFeedback || (stay != pRepeat && (p[pFeedback] > 0.0f || (p[pRepeat] <= 0.0f && echoCount (p) <= 4))), frozen = p[pHold] > 0.5f;
                if (frozen) return { feed ? (int) pFeedback : (int) pRepeat, feed ? "Feedback" : "Repeat", "NOT WHILE FROZEN", true };
                return feed ? SimpleDial { pFeedback, "Feedback", "FADE SOON OR LATE" } : SimpleDial { pRepeat, "Repeat", "PLAY IT ALL AGAIN" };
            }
            default: return { pPitch, "Pitch", "LOWER OR HIGHER" };
        }
    }

    // The fourth dial does not turn into the other one under the hand: it keeps what it shows while it is held, and while both are at zero (unless the
    // preset or the number of echoes has moved it on). -1: show whichever is up.
    inline int staysOn (const float* p, int shown, bool held, bool movedOn) { return held || (! movedOn && p[pFeedback] <= 0.0f && p[pRepeat] <= 0.0f) ? shown : -1; }

    // Can this control change nothing just now? (it still works, and says so again as soon as it can)
    inline bool idle (int param, const float* p)
    {
        const bool stone = p[pSource] > 0.5f, fused = p[pTighten] >= 99.9f;
        switch (param)
        {
            case pTone:     return p[pTighten] <= 0.0f;
            case pGrid:                                                              // fused, or every echo drawn already stands on every one of the grids
                if (fused || stone) return fused || echoCount (p) == 1;                  // (the stone's one landing is the length)
                for (int i = 0; i < echoCount (p); ++i) for (int g = 1; g < 8; ++g) { const double at = p[pTime0 + i] * 0.01 * kGridSteps[g]; if (p[pLevel0 + i] > 0.0f && std::abs (at - std::round (at)) > 1.0e-4) return false; }
                return true;
            case pSet:                                                               // every drawn pitch already stands on every scale (a scale also holds in Humanise's small changes)
                if (p[pHuman] > 0.0f) return false;
                for (int i = 0; i < echoCount (p); ++i) for (int k = 1; k < 9; ++k) { const double at = p[pSemi0 + i] * p[pPitchAmt] * 0.01; if ((stone || p[pLevel0 + i] > 0.0f) && std::abs (snapSemis (at, k) - at) > 1.0e-3) return false; }
                return true;
            case pPitchAmt:                                                          // no pitch is drawn
                for (int i = 0; i < echoCount (p); ++i) if (std::abs (p[pSemi0 + i]) > 0.005f && (stone || p[pLevel0 + i] > 0.0f)) return false;
                return true;
            case pFeed:     return p[pFeedback] <= 0.0f || echoCount (p) == 1;       // (of one echo, the last is all of them)
            case pFbTone:   return p[pFeedback] <= 0.0f;
            case pSpread:   if (stone || p[pShatter] > 0.0f || p[pHuman] > 0.0f) return false; for (int i = 0; i < echoCount (p); ++i) if (p[pAz0 + i] != 0.0f && p[pLevel0 + i] > 0.0f) return false; return true;
            case pDistance: if (stone) return false; for (int i = 0; i < echoCount (p); ++i) if (std::abs (p[pDist0 + i] - 1.0f) > 1.0e-4f && p[pLevel0 + i] > 0.0f) return false; return true;
            case pGrain:    return p[pReverse] <= 0.0f;
            case pWobRate:  return p[pWobble] <= 0.0f;
            case pLength:   return p[pSync] > 0.5f || fused || stone;
            case pDiv:      return p[pSync] < 0.5f || fused;
            case pShape:    return ! newStone (p);
            case pGravity: case pBounce: case pWalls: case pSkip: case pLaunch: return ! stone;
            case pPieces: case pScatter: case pShards: return p[pShatter] <= 0.0f;
            case pSurfAmt:  return p[pSurface] < 0.5f;
            default:        return false;
        }
    }
}
