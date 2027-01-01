#pragma once

// Vane's plain words and its rule for what is greyed (1.28.0). The window and tests/t_controls.cpp read the same tables, so a control is greyed
// exactly when turning it changes nothing. Plain C++, no JUCE. The parameters keep their own names (OTA, LP, Phase): only the window speaks plainly.

#include "VaneParams.h"
#include "SkMeridian.h"
#include <algorithm>
#include <cmath>
#include <string>

namespace vne
{
    struct Word { const char* big; const char* small; const char* menu; };      // on the cell, the line under it, in the menu
    inline Word kindWord (int kind)
    {
        static const Word w[4] = { { "SMOOTH",  "OTA . CLICK",     "Smooth: a gentle slope (OTA)" },
                                   { "WARM",    "LADDER . CLICK",  "Warm: a steep slope with a bite (Ladder)" },
                                   { "RINGING", "COMB . CLICK",    "Ringing: a tuned pipe (Comb)" },
                                   { "VOWELS",  "FORMANT . CLICK", "Vowels: a mouth that sings A, E, I, O, U (Formant)" } };
        return w[std::clamp (kind, 0, 3)];
    }
    // Mode means three different things: what passes (Smooth, Warm), which harmonics ring (Ringing), whose voice it is (Vowels)
    inline const char* modeTitle (int kind) { return kind == 2 ? "HARMONICS" : kind == 3 ? "VOICE" : "LETS THROUGH"; }
    inline Word modeWord (int kind, int mode)
    {
        static const Word pass[4]  = { { "LOWS",       "LOW-PASS . CLICK",  "The lows (low-pass)" }, { "HIGHS", "HIGH-PASS . CLICK", "The highs (high-pass)" },
                                       { "A BAND",     "BAND-PASS . CLICK", "A band (band-pass)" },  { "ALL BUT A BAND", "NOTCH . CLICK", "All but a band (notch)" } };
        static const Word ring[4]  = { { "ALL",        "CLICK TO CHOOSE",   "All of them" },         { "ODD", "CLICK TO CHOOSE", "Only the odd ones (hollow)" },
                                       { "SOFT",       "CLICK TO CHOOSE",   "All, with a soft top" }, { "CUT OUT", "CLICK TO CHOOSE", "Cut out instead of ringing" } };
        static const Word voice[4] = { { "BASS",       "CLICK TO CHOOSE",   "Bass" },  { "TENOR", "CLICK TO CHOOSE", "Tenor" },
                                       { "ALTO",       "CLICK TO CHOOSE",   "Alto" },  { "SOPRANO", "CLICK TO CHOOSE", "Soprano" } };
        mode = std::clamp (mode, 0, 3);
        return kind == 2 ? ring[mode] : kind == 3 ? voice[mode] : pass[mode];
    }
    inline const char* cutTitle (int kind) { return kind == 2 ? "PITCH" : kind == 3 ? "VOWEL" : "CUTOFF"; }
    // the vowel a cutoff sings: "A", or "A TO E" between two
    inline std::string vowelAt (double hz)
    {
        static const char* const v[5] = { "A", "E", "I", "O", "U" };
        const double p = std::clamp (sk::Meridian::normOf (hz), 0.0, 1.0) * 4.0; const int i = std::min (3, (int) p); const double f = p - i;
        return f < 0.25 ? v[i] : f > 0.75 ? v[i + 1] : std::string (v[i]) + " TO " + v[i + 1];
    }

    // does the wall stand in front of any speaker of this track? (a wall behind you covers nothing on a stereo track, so Occlusion is silent there)
    inline bool wallCovers (float side, float width, int slots)
    {
        static const double deg[8] = { -30.0, 30.0, 0.0, 0.0, -110.0, 110.0, -150.0, 150.0 };
        for (int k = 0; k < std::min (slots, 8); ++k)
        {
            if (k == 3) continue;
            const double a = slots == 1 ? 0.0 : slots >= 8 && (k == 4 || k == 5) ? (k == 4 ? -90.0 : 90.0) : deg[k];
            if (std::abs (std::fmod (a - side + 540.0, 360.0) - 180.0) < 1.15 * std::max (5.0, 0.5 * (double) width)) return true;
        }
        return false;
    }

    // true: turning this control changes nothing just now, so the window greys it. get (i): the parameter's value; slots: the track's channels (1, 2, 6, 8).
    // The fly-by's dials shape the next FIRE, so they only count as idle where a flight could never use them.
    template <typename Get> bool idle (int p, Get get, int slots)
    {
        const auto on = [&] (int i) { return get (i) > 0.5f; };
        const bool still = get (pOrbit) <= 0.005f, pair = on (pStereo), byHand = on (pFly) && ! on (pFlyAuto), lfeIn = slots >= 6 && on (pLfe) && ! on (pLfeMute);
        const bool rearOnly = (int) (get (pFolWho) + 0.5f) == 1, deaf = std::abs (get (pFolAmt)) < 0.005f;
        switch (p)
        {
            case pFrontBack:  return pair && ! lfeIn;                                                 // (a filtered LFE still counts as the front)
            case pResoFB:     return pair;
            case pLeftRight:  return slots == 1 && ! pair;
            case pRate:       return still || on (pOrbHold) || on (pSync);
            case pDiv:        return still || on (pOrbHold) || ! on (pSync);
            case pSync:       return still || on (pOrbHold);
            case pOrbHold: case pPath: return still;
            case pOrbAngle:   return still || ! on (pOrbHold);
            case pPhaseSpread: return still || (slots == 1 && ! pair) || (int) (get (pPath) + 0.5f) == 3;   // the Random path has one spot and no spread
            case pLfe:        return slots < 6 || on (pLfeMute);
            case pLfeMute:    return slots < 6;
            case pLfeFollow:  return ! lfeIn;
            case pFolAmt:     return rearOnly && slots < 6 && ! pair;                                 // it moves the rears, and there are none
            case pFolAtk: case pFolRel: return deaf || (rearOnly && slots < 6 && ! pair);
            case pFolWho:     return deaf || (pair && ! lfeIn);
            case pS3:         return ! lfeIn || on (pLfeFollow);
            case pS0: case pS1: case pS2: case pS4: case pS5: case pS6: case pS7:
                              return p - pS0 >= slots || (p >= pS2 && pair) || (p >= pS4 && byHand);  // a pair has two sides; a source placed by hand is made from the front
            case pOcc:        return ! wallCovers (get (pOccSide), get (pOccWidth), byHand ? std::min (slots, 3) : slots);
            case pOccSide: case pOccWidth: return get (pOcc) < 0.5f;
            case pOccLeak:    return get (pOcc) < 0.5f || ! wallCovers (get (pOccSide), get (pOccWidth), byHand ? std::min (slots, 3) : slots);
            case pFlyTime: case pFlyLoop: return byHand;
            case pFlyPos:     return ! byHand;
            default:          return false;
        }
    }
}
