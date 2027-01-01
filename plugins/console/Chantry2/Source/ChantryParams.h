#pragma once

// Chantry 2: four effects in a row, ten to choose from. Parameter table and help (presets: ChantryPresets.h).
// Every effect owns its five settings (Amount, two dials of its own, Moves and how much), whatever place it stands in, so an automation lane
// always means the same thing and an effect that is swapped out and back comes back as it was. An effect stands in one place at a time.

#include "SkParams.h"
#include <array>
#include <vector>

namespace chy
{
    constexpr int kPlaces = 4, kNumFx = 10, kFxParams = 5;
    enum Fx { fReverb = 0, fShimmer, fEcho, fStutter, fGrains, fDirt, fStrings, fChoir, fSweep, fFilter };
    enum Move { mStill = 0, mBreathes, mFollows, mAnswers };

    inline const char* const kFxNames[kNumFx]      = { "Reverb", "Shimmer", "Echo", "Stutter", "Grains", "Dirt", "Strings", "Choir", "Sweep", "Filter" };
    inline const char* const kPlaceNames[kNumFx + 1] = { "Empty", "Reverb", "Shimmer", "Echo", "Stutter", "Grains", "Dirt", "Strings", "Choir", "Sweep", "Filter" };
    inline const char* const kMoveNames[4]   = { "Still", "Breathes", "Follows the sound", "Answers" };
    inline const char* const kBreathNames[6] = { "1/4", "1/2", "1 Bar", "2 Bars", "4 Bars", "8 Bars" };
    inline constexpr double  kBreathBeats[6] = { 1.0, 2.0, 4.0, 8.0, 16.0, 32.0 };
    inline const char* const kEchoNames[9]   = { "1/16", "1/8T", "1/8", "1/4T", "1/8.", "1/4", "1/2T", "1/4.", "1/2" };
    inline constexpr double  kEchoBeats[9]   = { 0.25, 1.0 / 3.0, 0.5, 2.0 / 3.0, 0.75, 1.0, 4.0 / 3.0, 1.5, 2.0 };
    inline const char* const kStutNames[6]   = { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" };
    inline const char* const kBodyNames[3]   = { "Bell", "Chamber", "Strings" };
    inline const char* const kKindNames[3]   = { "Low-pass", "High-pass", "Band-pass" };
    inline const char* const kJourneyNames[3] = { "Manual", "On Play", "On a Note" };
    inline const char* const kCrowdNames[4]  = { "Whispers", "Chant", "Horde", "Swarm" };
    inline const char* const kKeyNames[12]   = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    inline const char* const kScaleNames[6]  = { "Minor", "Major", "Dorian", "Fifths", "Whole Tone", "Chromatic" };

    enum ParamIndex
    {
        pPlace0 = 0,                                       // 0 = Empty, otherwise Fx + 1
        pOn0 = pPlace0 + kPlaces,
        pFx0 = pOn0 + kPlaces,                             // kFxParams for each effect: Amount, A, B, Moves, How much
        pIntensity = pFx0 + kNumFx * kFxParams,
        pDuck, pKey, pScale, pBreath, pOutput, pCeiling, pGDist,
        pLock0,                                            // the dice leave a locked place alone
        // EXTRAS (2.2.0): the effects' tone and room, the duck's release, the journey. Added at the end, so older settings open as they were
        pLowCut = pLock0 + kPlaces, pHighCut, pEarly, pDiffuse, pRearLvl, pDuckRel, pJMode, pJFrom, pJTo, pJBars, pJCurve,
        // GAME (2.2.0): the crowd and the menace
        pCrowd, pCrowdType, pCrowdLvl, pCrowdScatter, pCrowdDetune, pMenace,
        kNumParams
    };
    enum { oAmount = 0, oA, oB, oMove, oMoveAmt };
    constexpr int fxParam (int fx, int o) { return pFx0 + fx * kFxParams + o; }

    namespace detail
    {
        inline sk::ParamInfo hidden (sk::ParamInfo p) { p.automatable = false; return p; }
        inline std::array<sk::ParamInfo, kNumParams> make()
        {
            using namespace sk;
            std::array<ParamInfo, kNumParams> t {};
            static const char* const pi[4] = { "place1", "place2", "place3", "place4" }, * const pn[4] = { "Place 1", "Place 2", "Place 3", "Place 4" };
            static const char* const oi[4] = { "on1", "on2", "on3", "on4" }, * const on[4] = { "Place 1 On", "Place 2 On", "Place 3 On", "Place 4 On" };
            static const char* const li[4] = { "lock1", "lock2", "lock3", "lock4" }, * const ln[4] = { "Place 1 Lock", "Place 2 Lock", "Place 3 Lock", "Place 4 Lock" };
            static const int start[4] = { fDirt + 1, fChoir + 1, fEcho + 1, fReverb + 1 };
            for (int k = 0; k < kPlaces; ++k) { t[(size_t) (pPlace0 + k)] = choice (pi[k], pn[k], kPlaceNames, start[k]); t[(size_t) (pOn0 + k)] = toggle (oi[k], on[k], true); t[(size_t) (pLock0 + k)] = hidden (toggle (li[k], ln[k], false)); }
            struct Ids { const char* i[5]; const char* n[5]; };
            #define CHY_FX(id, nm, A, B) { { id "Amt", id "A", id "B", id "Move", id "MoveAmt" }, { nm " Amount", nm " " A, nm " " B, nm " Moves", nm " Move Amount" } }
            static const Ids x[kNumFx] = { CHY_FX ("rev", "Reverb", "Length", "Dark"), CHY_FX ("shim", "Shimmer", "Length", "Rise"), CHY_FX ("echo", "Echo", "Time", "Repeats"), CHY_FX ("stut", "Stutter", "Rate", "Pitch Step"),
                                           CHY_FX ("grain", "Grains", "Size", "Pitch"), CHY_FX ("dirt", "Dirt", "Tone", "Bite"), CHY_FX ("str", "Strings", "Ring", "Body"), CHY_FX ("choir", "Choir", "Voices", "Harmony"),
                                           CHY_FX ("sweep", "Sweep", "Rate", "Bite"), CHY_FX ("filt", "Filter", "Cutoff", "Kind") };
            #undef CHY_FX
            static const float amt[kNumFx] = { 45, 45, 45, 50, 50, 45, 50, 50, 60, 60 };
            for (int f = 0; f < kNumFx; ++f)
            {
                t[(size_t) fxParam (f, oAmount)]  = cont (x[f].i[0], x[f].n[0], 0.0f, 100.0f, 0.1f, amt[f], 0, "%");
                t[(size_t) fxParam (f, oMove)]    = choice (x[f].i[3], x[f].n[3], kMoveNames, 0);
                t[(size_t) fxParam (f, oMoveAmt)] = cont (x[f].i[4], x[f].n[4], 0.0f, 100.0f, 1.0f, 50.0f, 0, "%");
            }
            auto A = [&] (int f, ParamInfo p) { t[(size_t) fxParam (f, oA)] = p; };
            auto B = [&] (int f, ParamInfo p) { t[(size_t) fxParam (f, oB)] = p; };
            A (fReverb,  cont (x[0].i[1], x[0].n[1], 0.3f, 20.0f, 0.1f, 3.5f, 1, "s", 3.0f));        B (fReverb,  cont (x[0].i[2], x[0].n[2], 0.0f, 100.0f, 1.0f, 40.0f, 0, "%"));
            A (fShimmer, cont (x[1].i[1], x[1].n[1], 0.6f, 15.0f, 0.1f, 5.0f, 1, "s", 3.0f));        B (fShimmer, cont (x[1].i[2], x[1].n[2], 0.0f, 100.0f, 1.0f, 60.0f, 0, "%"));
            A (fEcho,    choice (x[2].i[1], x[2].n[1], kEchoNames, 4));                              B (fEcho,    cont (x[2].i[2], x[2].n[2], 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"));
            A (fStutter, choice (x[3].i[1], x[3].n[1], kStutNames, 3));                              B (fStutter, cont (x[3].i[2], x[3].n[2], -12.0f, 12.0f, 1.0f, 0.0f, 0, "st"));
            A (fGrains,  cont (x[4].i[1], x[4].n[1], 15.0f, 400.0f, 1.0f, 90.0f, 0, "ms", 90.0f));   B (fGrains,  cont (x[4].i[2], x[4].n[2], -12.0f, 12.0f, 1.0f, 0.0f, 0, "st"));
            A (fDirt,    cont (x[5].i[1], x[5].n[1], 800.0f, 18000.0f, 1.0f, 6000.0f, 0, "Hz", 5000.0f)); B (fDirt, cont (x[5].i[2], x[5].n[2], 0.0f, 100.0f, 1.0f, 40.0f, 0, "%"));
            A (fStrings, cont (x[6].i[1], x[6].n[1], 0.1f, 8.0f, 0.01f, 2.0f, 2, "s", 1.5f));        B (fStrings, choice (x[6].i[2], x[6].n[2], kBodyNames, 2));
            A (fChoir,   cont (x[7].i[1], x[7].n[1], 1.0f, 8.0f, 1.0f, 7.0f, 0, ""));                B (fChoir,   cont (x[7].i[2], x[7].n[2], 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"));
            A (fSweep,   cont (x[8].i[1], x[8].n[1], 0.03f, 8.0f, 0.01f, 0.25f, 2, "Hz", 0.5f));     B (fSweep,   cont (x[8].i[2], x[8].n[2], -100.0f, 100.0f, 1.0f, 60.0f, 0, "%"));
            A (fFilter,  cont (x[9].i[1], x[9].n[1], 60.0f, 12000.0f, 1.0f, 700.0f, 0, "Hz", 800.0f)); B (fFilter, choice (x[9].i[2], x[9].n[2], kKindNames, 0));
            t[pIntensity] = cont ("intensity", "Intensity", 0.0f, 100.0f, 0.1f, 100.0f, 0, "%");
            t[pDuck]      = cont ("duck",      "Duck",      0.0f, 100.0f, 1.0f, 0.0f, 0, "%");
            t[pKey]       = choice ("key",     "Key",       kKeyNames, 0);
            t[pScale]     = choice ("scale",   "Scale",     kScaleNames, 0);
            t[pBreath]    = choice ("breath",  "Breathes Every",    kBreathNames, 3);
            t[pOutput]    = cont ("output",    "Output",    -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB");
            t[pCeiling]   = cont ("ceiling",   "Ceiling",   -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB");
            t[pGDist]     = cont ("gdist",     "Distance",  0.0f, 100.0f, 1.0f, 0.0f, 0, "%");
            t[pLowCut]    = cont ("lowcut",    "Low Cut",   20.0f, 2000.0f, 1.0f, 20.0f, 0, "Hz", 150.0f);
            t[pHighCut]   = cont ("highcut",   "High Cut",  1000.0f, 20000.0f, 1.0f, 20000.0f, 0, "Hz", 6000.0f);
            t[pEarly]     = cont ("early",     "Early Reflections", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%");
            t[pDiffuse]   = cont ("diffuse",   "Diffusion", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%");
            t[pRearLvl]   = cont ("rearlvl",   "Rear Level", -24.0f, 6.0f, 0.1f, 0.0f, 1, "dB");
            t[pDuckRel]   = cont ("duckrel",   "Duck Release", 20.0f, 2000.0f, 1.0f, 120.0f, 0, "ms", 300.0f);
            t[pJMode]     = choice ("jmode",   "Journey",   kJourneyNames, 0);
            t[pJFrom]     = cont ("jfrom",     "Journey From", 0.0f, 100.0f, 0.1f, 5.0f, 1, "%");
            t[pJTo]       = cont ("jto",       "Journey To",   0.0f, 100.0f, 0.1f, 100.0f, 1, "%");
            t[pJBars]     = cont ("jbars",     "Journey Time", 1.0f, 32.0f, 1.0f, 8.0f, 0, "bars");
            t[pJCurve]    = cont ("jcurve",    "Journey Curve", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%");
            t[pCrowd]     = cont ("crowd",     "Crowd",     0.0f, 16.0f, 1.0f, 0.0f, 0, "voices");
            t[pCrowdType] = choice ("crowdtype", "Crowd Type", kCrowdNames, 1);
            t[pCrowdLvl]  = cont ("crowdlvl",  "Crowd Level", -24.0f, 6.0f, 0.1f, -6.0f, 1, "dB");
            t[pCrowdScatter] = cont ("crowdscat", "Scatter", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%");
            t[pCrowdDetune]  = cont ("crowddet",  "Detune",  0.0f, 100.0f, 1.0f, 40.0f, 0, "%");
            t[pMenace]    = cont ("menace",    "Menace",    0.0f, 100.0f, 1.0f, 0.0f, 0, "%");
            return t;
        }
    }
    inline const sk::ParamInfo* params() { static const std::array<sk::ParamInfo, kNumParams> t = detail::make(); return t.data(); }

    // what the two dials of an effect are called on its card
    inline const char* const kDialNames[kNumFx][2] = { { "Length", "Dark" }, { "Length", "Rise" }, { "Time", "Repeats" }, { "Rate", "Pitch Step" }, { "Size", "Pitch" }, { "Tone", "Bite" }, { "Ring", "Body" }, { "Voices", "Harmony" }, { "Rate", "Bite" }, { "Cutoff", "Kind" } };

    inline const char* help (int i)
    {
        if (i >= pPlace0 && i < pPlace0 + kPlaces) return "Which effect stands here. The sound goes through the four places from left to right. An effect stands in one place at a time and remembers its dials.";
        if (i >= pOn0 && i < pOn0 + kPlaces) return "Switches this place off: the sound walks past it.";
        if (i >= pLock0 && i < pLock0 + kPlaces) return "Dice Lock: while it is on, ROLL and NUDGE leave this place as it is. You can still turn its dials yourself.";
        if (i >= pFx0 && i < pFx0 + kNumFx * kFxParams)
        {
            const int f = (i - pFx0) / kFxParams, o = (i - pFx0) % kFxParams;
            if (o == oMove) return "What moves the Amount. Still: nothing. Breathes: a slow wave, in time with the song (BREATHES EVERY on the glass sets its length). Follows the sound: more when your sound is loud. Answers: more when the effect before it is loud; the first effect in the row has none before it, so it follows your sound.";
            if (o == oMoveAmt) return "How far the move takes the Amount down from where you set it.";
            static const char* const a[kNumFx][3] = {
                { "Reverb: from a touch of space to a sound that is mostly its own echo in a big stone room.", "How long the room rings.", "How dark the room is." },
                { "Shimmer: a reverb whose tail climbs in octaves.", "How long the tail rings.", "How much of the tail climbs." },
                { "Echo: repeats that drift and dull a little each time, always in time with the song.", "The time between two repeats, as a note.", "How long the repeats go on: turned up, there are more of them." },
                { "Stutter: catches a moment and repeats it in time with the song.", "How long each repeat is, as a note.", "Moves each repeat up or down by this much, for eight repeats." },
                { "Grains: your sound in small pieces, scattered in time and across the sides. Further up they also play backwards.", "How long a piece is.", "The pitch of the pieces." },
                { "Dirt: folds the sound over on itself, from warm to torn.", "How bright the dirt is.", "How many times it folds." },
                { "Strings: tuned strings, bells or a chamber that ring in your Key and Scale whenever the sound hits them.", "How long they ring.", "What is ringing." },
                { "Choir: up to eight copies of your sound that never quite agree.", "How many voices.", "How much of the choir sings a chord of the Scale around your sound instead of its own pitch." },
                { "Sweep: a flanger that passes through zero, the jet sound.", "How fast it sweeps.", "How sharp it is. Below zero it is hollow." },
                { "Filter: closes toward the Cutoff as the Amount goes up, with more edge the further it goes.", "Where it closes to.", "Low-pass takes the top away, High-pass the bottom, Band-pass both." } };
            return a[f][o];
        }
        switch (i)
        {
            case pIntensity: return "All four Amounts together: 0 is your dry sound, 100 is what the cards say. The one to automate. While a Journey is on (EXTRAS), the Journey moves it and this dial is greyed.";
            case pDuck:      return "The effects step back while your sound plays and come up in the gaps. Keeps a voice clear.";
            case pKey:       return "The key the Strings ring in. Only the Strings use it, so it is greyed while they are not heard.";
            case pScale:     return "The notes the Strings ring at, and the chord of the Choir's Harmony. It is greyed while neither is heard.";
            case pBreath:    return "How long one slow rise and fall takes, for the effects whose MOVE is Breathes. It is greyed while none of them breathes.";
            case pOutput:    return "Output level.";
            case pCeiling:   return "Maximum output level (look-ahead limiter).";
            case pLowCut:    return "Takes the bottom off what the effects add (your dry sound is not touched). At 20 Hz it is off.";
            case pHighCut:   return "Takes the top off what the effects add: darker, further away. At 20 kHz it is off.";
            case pEarly:     return "The first echoes off the walls of a room, heard with your sound.";
            case pDiffuse:   return "Smears what the effects add, so echoes and grains run into each other.";
            case pRearLvl:   return "The level of the effects and the crowd in the rear speakers. It works on a 5.1 or 7.1 track and is greyed on a stereo one.";
            case pDuckRel:   return "How fast the effects come back after the sound that ducked them. It is greyed while Duck, on the MAIN page, is 0.";
            case pJMode:     return "Intensity that moves by itself: Manual leaves it to the Intensity dial; On Play starts a journey when the song starts; On a Note starts one at each new note or hit in the input.";
            case pJFrom: case pJTo: return "Where the journey starts and ends, as Intensity. While a journey is on, the Intensity dial is not used.";
            case pJBars:     return "How long the journey takes, in bars at the song's tempo.";
            case pJCurve:    return "The shape of the journey: below 50 it hurries at the start, above 50 it lingers.";
            case pCrowd:     return "How many voices crowd round you: late, drifting, filtered copies of your sound, each at its own place. 0 is nobody.";
            case pCrowdType: return "What kind of voices: whispers close by, a chant, a horde or a swarm.";
            case pCrowdLvl:  return "How loud the crowd is.";
            case pCrowdScatter: return "How far apart in time the voices are.";
            case pCrowdDetune:  return "How far each voice drifts in pitch.";
            case pMenace:    return "Turns the crowd hostile: darker, rougher, shakier and further behind the beat. The dial for a game to drive. It does nothing while Crowd is 0.";
            case pGDist:     return "How far the sound is from the listener, the same on every console: 0 is untouched, 20 is 2 m, 40 is 4 m, 60 is 8 m, 80 is 16 m, 100 is 32 m. Farther is quieter, duller and has a little more room.";
            default:         return "";
        }
    }
}
