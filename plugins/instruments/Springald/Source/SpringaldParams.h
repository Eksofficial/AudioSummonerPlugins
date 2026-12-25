#pragma once

// Springald's controls, presets and help. The ten dials of the window come first, then its three buttons, then the drawer.

#include "SkParams.h"
#include "SkScatter.h"
#include "SkSteps.h"
#include "SpringaldMachine.h"

namespace spr
{
    enum Param
    {
        pDraw = 0, pSpot, pBuzz, pTwist, pRange, pBright, pBite, pSwoop, pDrive, pYard,      // the dials
        pString, pChord, pLands,                                                              // the buttons, the quivers and the target
        pFilter, pLow, pWidth, pDrift, pGlide, pKnock, pHit, pYardTime,                       // the drawer
        pVelocity, pVary, pTakes, pTune, pVolume,
        pAttack, pEnvTo, pEnvAmt, pEnvTo2, pEnvAmt2, pEnvRise, pEnvFall,                      // (0.2.0; at the end, so that older projects keep theirs)
        pRandom, pRandomEnd = pRandom + 10,                                                    // a random amount for each dial, in the order of kDials
        kNumParams = pRandomEnd
    };
    constexpr int kNumDials = 10;
    inline constexpr int kDials[kNumDials] = { pDraw, pSpot, pBuzz, pTwist, pRange, pBright, pBite, pSwoop, pDrive, pYard };

    inline const char* const kStringNames[] = { "Gut", "Wire", "Sinew", "Skein", "Throat", "Glass",
                                                  "Supersaw", "Sync", "FM, self", "FM, row", "FM, bell", "Horn", "Choir", "Reed", "Beast", "Grille", "Stairs", "Your own" };
    enum { sCircuits = 6, sTables = 11, sOwn = 17, kNumStringNames = 18 };                  // where the groups of the list begin
    inline const char* const kTargetNames[] = { "Off", "Draw", "Spot", "Buzz", "Twist", "Bright", "Bite", "Drive", "Pitch", "Width", "Low note" };
    inline const char* const kChordNames[] = { "Off", "Doubled", "Octave", "Fifths", "Minor", "Major", "Minor 7", "Hanging", "Fourths", "Minor 9" };
    inline const char* const kLandNames[] = { "Never", "In straw", "On oak", "On iron", "On a bell" };
    inline const char* const kFilterNames[] = { "Low", "Band", "High" };
    inline const char* const kTakeNames[] = { "New each shot", "The same", "Eight in turn" };

    inline const sk::ParamInfo kParams[kNumParams] = {
        sk::cont ("draw", "Draw", 0, 100, 1, 70, 0, "%"),
        sk::cont ("spot", "Spot", 0, 100, 1, 22, 0, "%"),
        sk::cont ("buzz", "Buzz", 0, 100, 1, 0, 0, "%"),
        sk::cont ("twist", "Twist", 0, 100, 1, 0, 0, "%"),
        sk::cont ("range", "Range", 0, 100, 1, 62, 0, "%"),
        sk::cont ("bright", "Bright", 0, 100, 1, 55, 0, "%"),
        sk::cont ("bite", "Bite", 0, 100, 1, 10, 0, "%"),
        sk::cont ("swoop", "Swoop", 0, 100, 1, 35, 0, "%"),
        sk::cont ("drive", "Drive", 0, 100, 1, 30, 0, "%"),
        sk::cont ("yard", "Yard", 0, 100, 1, 0, 0, "%"),
        sk::choice ("string", "String", kStringNames, 0),
        sk::choice ("chord", "Chord", kChordNames, 0),
        sk::choice ("lands", "Lands", kLandNames, 0),
        sk::choice ("filter", "Filter", kFilterNames, 0),
        sk::cont ("low", "Low note", 0, 100, 1, 35, 0, "%"),
        sk::cont ("width", "Width", 0, 100, 1, 50, 0, "%"),
        sk::cont ("drift", "Drift", 0, 100, 1, 15, 0, "%"),
        sk::cont ("glide", "Glide", 0, 300, 1, 0, 0, "ms", 60),
        sk::cont ("knock", "Trigger knock", 0, 100, 1, 50, 0, "%"),
        sk::cont ("hit", "Landing", 0, 100, 1, 70, 0, "%"),
        sk::cont ("yardtime", "Yard length", 0.3f, 6, 0.1f, 1, 1, "s", 1.8f),
        sk::cont ("velocity", "Velocity", 0, 100, 1, 80, 0, "%"),
        sk::cont ("vary", "Vary", 0, 100, 1, 20, 0, "%"),
        sk::choice ("takes", "Takes", kTakeNames, 0),
        sk::cont ("tune", "Tune", -24, 24, 0.01f, 0, 2, "st"),
        sk::cont ("volume", "Volume", -24, 12, 0.1f, -2.4f, 1, "dB"),
        sk::cont ("attack", "Attack", 0, 3000, 1, 0, 0, "ms", 300),
        sk::choice ("envto", "Envelope", kTargetNames, 0),
        sk::cont ("envamt", "Envelope depth", -100, 100, 1, 0, 0, "%"),
        sk::choice ("envto2", "Envelope, also to", kTargetNames, 0),
        sk::cont ("envamt2", "Second depth", -100, 100, 1, 0, 0, "%"),
        sk::cont ("envrise", "Envelope rise", 0, 3000, 1, 0, 0, "ms", 300),
        sk::cont ("envfall", "Envelope fall", 10, 8000, 1, 400, 0, "ms", 600),
        sk::scatter::amount ("drawrnd", "Draw random"),
        sk::scatter::amount ("spotrnd", "Spot random"),
        sk::scatter::amount ("buzzrnd", "Buzz random"),
        sk::scatter::amount ("twistrnd", "Twist random"),
        sk::scatter::amount ("rangernd", "Range random"),
        sk::scatter::amount ("brightrnd", "Bright random"),
        sk::scatter::amount ("biternd", "Bite random"),
        sk::scatter::amount ("swooprnd", "Swoop random"),
        sk::scatter::amount ("drivernd", "Drive random"),
        sk::scatter::amount ("yardrnd", "Yard random"),
    };

    inline const char* help (int i)
    {
        switch (i)
        {
            case pDraw:     return "How far the strings are drawn back. Further is brighter and harder, with more snap at the start.";
            case pSpot:     return "Where the string is let go, and what that changes depends on the string: Sinew goes from a saw to a thin pulse, Skein picks the ratio, Throat the vowel, Glass goes from chime to bar.";
            case pBuzz:     return "The bar of nails. Slid up to the strings, it makes them rattle.";
            case pTwist:    return "The ropes that hold the bow, wound tighter: each string pulls on the next. Past about 70 % a chord tears loose from its pitch.";
            case pRange:    return "How long the bolt is in the air, and so the note: from 60 ms to 8 seconds. All the way up, it sounds as long as the key is down.";
            case pBright:   return "The filter. The mod wheel opens it further.";
            case pBite:     return "The filter's edge: it rings at its own note, up to a sour squelch.";
            case pSwoop:    return "How far the shot throws the filter open before it falls back.";
            case pDrive:    return "Saturation: thicker and louder in the middle.";
            case pYard:     return "An open-air tail round the machine.";
            case pString:   return "What the bow is strung with. Gut and Wire are plucked, Sinew is a saw, Skein is FM, Throat sings, Glass chimes. The circuits: seven saws at once, a saw restarted by another, three more kinds of FM. The wavetables: Spot goes along them, Draw throws the shot further along. Your own opens a file.";
            case pChord:    return "One bolt for each string: up to four notes from one key.";
            case pLands:    return "What the bolts go into. The note stops dead with the knock of it. Never: they fly on and the note dies away.";
            case pFilter:   return "Low lets through what is under the Bright dial, High what is over it, Band what is near it.";
            case pLow:      return "A plain low note under the first string.";
            case pWidth:    return "How far apart the strings of a chord stand. One string stays in the middle.";
            case pDrift:    return "How far the strings of a chord are out of tune with each other.";
            case pGlide:    return "One shot at a time, and each slides from the note before it. 0 is off, and up to four notes sound together.";
            case pKnock:    return "The wooden knock of the trigger.";
            case pHit:      return "How loud the bolts land.";
            case pYardTime: return "How long the yard takes to fall silent.";
            case pVelocity: return "How much a key's velocity changes the shot.";
            case pVary:     return "How much one shot differs from the next, in strength, spot and tuning.";
            case pTakes:    return "New each shot: every shot differs. The same: it never does. Eight in turn: eight takes, round and round.";
            case pTune:     return "Tunes the machine, in semitones.";
            case pVolume:   return "Level, before the limiter that keeps the output under 0 dB.";
            case pAttack:   return "How long the note takes to swell. The filter's swoop waits for it.";
            case pEnvTo:    return "Which dial the envelope moves. Each shot has its own: it rises, then falls away.";
            case pEnvAmt:   return "How far the envelope moves that dial, and which way. On Pitch, 100 % is two octaves.";
            case pEnvTo2:   return "A second dial for the same envelope.";
            case pEnvAmt2:  return "How far it moves the second dial, and which way.";
            case pEnvRise:  return "How long the envelope takes to come up.";
            case pEnvFall:  return "How long it takes to fall away again.";
            default:        return "";
        }
    }

    // glide's milliseconds are the time it takes to be two thirds of the way there
    inline double glideOf (double ms) { return ms < 0.5 ? 0.0 : std::max (0.02, std::sqrt (std::max (0.0, ms * 0.001 - .004) / .12)); }

    // ---------- presets ----------
    struct StepNote { int step, row; float strength; };                        // row: up the scale from the key
    struct Tune { int key, scale; std::vector<StepNote> steps; };             // the pattern that shows the preset off

    inline float glideMs (double g) { return (float) std::round (1000.0 * (.004 + .12 * g * g)); }

    // (sixteen are the preview's; each list holds what differs from kPlain)
    struct Made { const char* name; std::vector<std::pair<int, float>> values; Tune tune; };
    inline const std::vector<Made>& made()
    {
        static const std::vector<Made> v = {
            // bass
            { "Gut line",      {},   // (what the controls start at)
                               { 33, 0, { { 0, 0, 1 }, { 3, 0, .6f }, { 4, 2, .9f }, { 6, 0, .7f }, { 8, 4, 1 }, { 10, 3, .7f }, { 11, 2, .6f }, { 14, 7, .9f } } } },
            { "Sour bass",     { { pString, 2 }, { pDraw, 50 }, { pSpot, 0 }, { pRange, 36 }, { pBright, 30 }, { pBite, 82 }, { pSwoop, 62 }, { pDrive, 50 }, { pGlide, glideMs (.35) }, { pKnock, 15 }, { pVolume, 6.9f } },
                               { 33, 2, { { 0, 0, 1 }, { 2, 0, .5f }, { 3, 7, .8f }, { 4, 0, .7f }, { 6, 1, 1 }, { 7, 0, .5f }, { 9, 0, .8f }, { 10, 7, 1 }, { 12, 3, .6f }, { 13, 0, .9f }, { 15, 8, .8f } } } },
            { "Two ropes",     { { pString, 2 }, { pChord, 1 }, { pDraw, 30 }, { pSpot, 10 }, { pRange, 62 }, { pBright, 48 }, { pBite, 15 }, { pSwoop, 22 }, { pDrive, 45 }, { pDrift, 80 }, { pLow, 35 }, { pWidth, 80 }, { pKnock, 10 }, { pVolume, 3.6f } },
                               { 31, 0, { { 0, 0, 1 }, { 3, 0, .9f }, { 6, 3, 1 }, { 10, 2, .9f }, { 12, 0, .8f } } } },
            { "Ox throat",     { { pString, 4 }, { pDraw, 40 }, { pSpot, 30 }, { pBuzz, 55 }, { pRange, 46 }, { pBright, 62 }, { pBite, 10 }, { pSwoop, 70 }, { pDrive, 50 }, { pLow, 30 }, { pLands, 1 }, { pKnock, 10 }, { pVolume, -2.9f } },
                               { 33, 0, { { 0, 0, 1 }, { 4, 0, .8f }, { 7, 2, 1 }, { 8, 0, .9f }, { 11, 4, .7f }, { 12, 3, 1 }, { 14, 0, .8f } } } },
            { "Iron bass",     { { pString, 3 }, { pDraw, 74 }, { pSpot, 14 }, { pRange, 42 }, { pBright, 60 }, { pBite, 0 }, { pSwoop, 50 }, { pDrive, 40 }, { pLow, 45 }, { pKnock, 25 }, { pLands, 2 }, { pHit, 45 }, { pVolume, -3.7f } },
                               { 31, 1, { { 0, 0, 1 }, { 2, 0, .6f }, { 5, 0, .9f }, { 6, 4, .7f }, { 8, 0, 1 }, { 11, 3, .8f }, { 13, 2, .7f }, { 14, 7, 1 } } } },
            { "Log road",      { { pString, 0 }, { pDraw, 35 }, { pSpot, 45 }, { pRange, 34 }, { pBright, 34 }, { pBite, 25 }, { pSwoop, 30 }, { pDrive, 55 }, { pLow, 85 }, { pKnock, 80 }, { pLands, 1 }, { pHit, 60 }, { pVolume, 1.3f } },
                               { 31, 0, { { 0, 0, 1 }, { 3, 0, .7f }, { 6, 0, .9f }, { 7, 1, .6f }, { 10, 3, 1 }, { 13, 2, .8f } } } },
            { "Saw pit",       { { pString, 2 }, { pFilter, 1 }, { pDraw, 55 }, { pSpot, 20 }, { pBuzz, 45 }, { pRange, 38 }, { pBright, 52 }, { pBite, 60 }, { pSwoop, 75 }, { pDrive, 65 }, { pLow, 70 }, { pKnock, 10 }, { pVolume, 5.0f } },
                               { 29, 2, { { 0, 0, 1 }, { 2, 0, .7f }, { 5, 1, .9f }, { 8, 0, 1 }, { 10, 0, .6f }, { 11, 4, .9f }, { 14, 3, .8f } } } },
            { "Sleeping giant", { { pString, 4 }, { pDraw, 20 }, { pSpot, 8 }, { pRange, 100 }, { pBright, 50 }, { pBite, 5 }, { pSwoop, 20 }, { pDrive, 35 }, { pLow, 60 }, { pGlide, 90 }, { pKnock, 0 }, { pYard, 15 }, { pYardTime, 1.8f }, { pVolume, -1.2f } },
                               { 31, 2, { { 0, 0, 1 }, { 1, 0, .9f }, { 2, 0, .9f }, { 3, 0, .8f }, { 6, 1, 1 }, { 7, 1, .9f }, { 8, 0, 1 }, { 9, 0, .9f }, { 12, 4, .9f }, { 13, 3, .9f } } } },
            // chords
            { "Volley",        { { pString, 2 }, { pChord, 4 }, { pDraw, 70 }, { pSpot, 10 }, { pRange, 36 }, { pBright, 50 }, { pBite, 20 }, { pSwoop, 55 }, { pDrive, 30 }, { pDrift, 45 }, { pWidth, 80 }, { pYard, 20 }, { pYardTime, 1.1f }, { pVolume, 7.8f } },
                               { 45, 0, { { 0, 0, 1 }, { 3, 0, .8f }, { 6, 2, 1 }, { 11, 0, .7f }, { 14, 5, .9f } } } },
            { "Bronze doors",  { { pString, 3 }, { pChord, 6 }, { pDraw, 74 }, { pSpot, 36 }, { pRange, 50 }, { pBright, 80 }, { pBite, 0 }, { pSwoop, 45 }, { pDrive, 20 }, { pDrift, 20 }, { pWidth, 70 }, { pYard, 25 }, { pVolume, .8f } },
                               { 45, 0, { { 0, 0, 1 }, { 4, 3, .8f }, { 7, 0, .9f }, { 10, 4, 1 }, { 13, 2, .7f } } } },
            { "Hall keys",     { { pString, 5 }, { pChord, 9 }, { pDraw, 60 }, { pSpot, 4 }, { pRange, 60 }, { pBright, 80 }, { pBite, 0 }, { pSwoop, 30 }, { pDrive, 25 }, { pDrift, 15 }, { pWidth, 60 }, { pYard, 18 }, { pKnock, 20 }, { pVolume, -.7f } },
                               { 45, 1, { { 0, 0, .9f }, { 3, 3, .7f }, { 6, 0, .8f }, { 8, 4, 1 }, { 11, 3, .6f }, { 14, 2, .8f } } } },
            { "Nailed to oak", { { pString, 2 }, { pChord, 7 }, { pDraw, 60 }, { pSpot, 55 }, { pRange, 24 }, { pBright, 62 }, { pBite, 12 }, { pSwoop, 25 }, { pDrive, 35 }, { pDrift, 40 }, { pWidth, 80 }, { pLands, 2 }, { pHit, 90 }, { pVolume, 1.2f } },
                               { 45, 0, { { 0, 0, 1 }, { 3, 4, .9f }, { 6, 3, 1 }, { 8, 0, .8f }, { 11, 5, 1 }, { 14, 2, .9f } } } },
            { "Monks aloft",   { { pString, 4 }, { pChord, 3 }, { pDraw, 15 }, { pSpot, 42 }, { pRange, 62 }, { pBright, 66 }, { pBite, 0 }, { pSwoop, 30 }, { pDrive, 15 }, { pDrift, 50 }, { pWidth, 90 }, { pYard, 50 }, { pYardTime, 2.2f }, { pKnock, 0 }, { pVolume, .5f } },
                               { 45, 0, { { 0, 0, 1 }, { 6, 3, .9f }, { 12, 2, .8f } } } },
            { "Torn banners",  { { pString, 2 }, { pChord, 4 }, { pDraw, 80 }, { pSpot, 20 }, { pTwist, 42 }, { pRange, 40 }, { pBright, 50 }, { pBite, 20 }, { pSwoop, 40 }, { pDrive, 40 }, { pDrift, 30 }, { pWidth, 80 }, { pLands, 3 }, { pHit, 40 }, { pYard, 15 }, { pVolume, -.1f } },
                               { 45, 2, { { 0, 0, 1 }, { 3, 1, .9f }, { 8, 0, 1 }, { 11, 4, .8f }, { 14, 3, .9f } } } },
            { "Far horns",     { { pString, 4 }, { pFilter, 1 }, { pChord, 7 }, { pDraw, 25 }, { pSpot, 62 }, { pRange, 58 }, { pBright, 55 }, { pBite, 20 }, { pSwoop, 45 }, { pDrive, 40 }, { pDrift, 35 }, { pWidth, 70 }, { pKnock, 0 }, { pYard, 55 }, { pYardTime, 2.8f }, { pVolume, -2.3f } },
                               { 45, 1, { { 0, 0, 1 }, { 4, 0, .7f }, { 6, 3, 1 }, { 10, 4, .9f }, { 14, 2, .8f } } } },
            { "Slow siege",    { { pString, 2 }, { pChord, 9 }, { pDraw, 10 }, { pSpot, 12 }, { pRange, 100 }, { pBright, 46 }, { pBite, 12 }, { pSwoop, 35 }, { pDrive, 25 }, { pDrift, 70 }, { pWidth, 100 }, { pKnock, 0 }, { pYard, 45 }, { pYardTime, 3 }, { pVolume, -1.3f } },
                               { 45, 0, { { 0, 0, .9f }, { 1, 0, .8f }, { 2, 0, .8f }, { 3, 0, .8f }, { 4, 0, .8f }, { 5, 0, .7f }, { 8, 5, .9f }, { 9, 5, .8f }, { 10, 5, .8f }, { 11, 5, .8f }, { 12, 4, .8f }, { 13, 4, .7f } } } },
            // plucks and leads
            { "Wire harp",     { { pString, 1 }, { pDraw, 60 }, { pSpot, 30 }, { pRange, 72 }, { pBright, 75 }, { pBite, 0 }, { pSwoop, 30 }, { pDrive, 10 }, { pYard, 25 }, { pYardTime, 1.6f }, { pKnock, 15 }, { pVolume, -3.3f } },
                               { 57, 0, { { 0, 0, 1 }, { 2, 4, .7f }, { 4, 7, .8f }, { 6, 9, .7f }, { 8, 11, 1 }, { 10, 9, .6f }, { 12, 7, .8f }, { 14, 4, .6f } } } },
            { "Buzzing wire",  { { pString, 1 }, { pDraw, 70 }, { pSpot, 16 }, { pBuzz, 62 }, { pRange, 75 }, { pBright, 80 }, { pBite, 0 }, { pSwoop, 20 }, { pDrive, 20 }, { pYard, 20 }, { pKnock, 10 }, { pVolume, 1.1f } },
                               { 45, 2, { { 0, 0, 1 }, { 3, 4, .8f }, { 4, 5, .7f }, { 6, 4, .9f }, { 9, 1, .8f }, { 10, 0, 1 }, { 14, 7, .7f } } } },
            { "Ice shower",    { { pString, 5 }, { pDraw, 50 }, { pSpot, 85 }, { pRange, 55 }, { pBright, 80 }, { pBite, 0 }, { pSwoop, 30 }, { pDrive, 5 }, { pYard, 40 }, { pYardTime, 1.8f }, { pKnock, 10 }, { pVolume, -2.9f } },
                               { 57, 0, { { 0, 7, 1 }, { 1, 9, .5f }, { 3, 11, .8f }, { 4, 14, 1 }, { 6, 9, .6f }, { 8, 7, .9f }, { 10, 4, .6f }, { 11, 2, .7f }, { 13, 4, .8f }, { 15, 11, .5f } } } },
            { "Tolling bolts", { { pString, 0 }, { pDraw, 50 }, { pSpot, 40 }, { pRange, 36 }, { pBright, 60 }, { pBite, 0 }, { pSwoop, 30 }, { pDrive, 15 }, { pLands, 4 }, { pHit, 55 }, { pYard, 30 }, { pYardTime, 1.5f }, { pVolume, -.6f } },
                               { 45, 0, { { 0, 7, 1 }, { 4, 4, .8f }, { 6, 5, .7f }, { 10, 2, .9f }, { 12, 3, .8f } } } },
            { "Whistler",      { { pString, 3 }, { pDraw, 36 }, { pSpot, 25 }, { pBuzz, 10 }, { pTwist, 12 }, { pRange, 50 }, { pBright, 70 }, { pBite, 10 }, { pSwoop, 30 }, { pDrive, 20 }, { pGlide, glideMs (.5) }, { pYard, 30 }, { pKnock, 10 }, { pVolume, -.9f } },
                               { 57, 0, { { 0, 4, 1 }, { 3, 7, .8f }, { 5, 8, .7f }, { 6, 7, .9f }, { 10, 4, .8f }, { 12, 2, .9f }, { 14, 3, .7f } } } },
            { "Bent nails",    { { pString, 1 }, { pFilter, 2 }, { pChord, 1 }, { pDraw, 80 }, { pSpot, 12 }, { pTwist, 45 }, { pRange, 34 }, { pBright, 34 }, { pBite, 45 }, { pSwoop, 30 }, { pDrive, 35 }, { pDrift, 60 }, { pWidth, 90 }, { pLands, 3 }, { pHit, 25 }, { pKnock, 40 }, { pYard, 12 }, { pVolume, 1.3f } },
                               { 57, 2, { { 0, 0, 1 }, { 2, 7, .6f }, { 3, 8, .8f }, { 6, 4, .9f }, { 8, 0, .8f }, { 11, 3, 1 }, { 13, 1, .7f } } } },
            { "Toy trebuchet", { { pString, 3 }, { pDraw, 55 }, { pSpot, 63 }, { pRange, 30 }, { pBright, 82 }, { pBite, 0 }, { pSwoop, 40 }, { pDrive, 8 }, { pLands, 4 }, { pHit, 35 }, { pKnock, 45 }, { pYard, 22 }, { pYardTime, 1.4f }, { pVolume, -4.8f } },
                               { 57, 3, { { 0, 0, 1 }, { 2, 2, .7f }, { 3, 4, .8f }, { 5, 7, .9f }, { 8, 5, 1 }, { 10, 4, .7f }, { 11, 2, .8f }, { 14, 1, .7f } } } },
            { "Splinters",     { { pString, 0 }, { pChord, 2 }, { pDraw, 95 }, { pSpot, 6 }, { pBuzz, 25 }, { pRange, 12 }, { pBright, 78 }, { pBite, 20 }, { pSwoop, 20 }, { pDrive, 30 }, { pWidth, 100 }, { pLands, 2 }, { pHit, 60 }, { pKnock, 60 }, { pVary, 60 }, { pYard, 18 }, { pVolume, 4.2f } },
                               { 57, 4, { { 0, 0, 1 }, { 1, 7, .5f }, { 3, 4, .8f }, { 4, 2, .6f }, { 6, 5, .9f }, { 8, 0, .8f }, { 9, 7, .5f }, { 11, 9, 1 }, { 13, 8, .6f }, { 14, 6, .8f } } } },
            // the circuits and the wavetables (0.2.0)
            { "Hoard at the gate", { { pString, 6 }, { pChord, 4 }, { pDraw, 75 }, { pSpot, 55 }, { pRange, 60 }, { pBright, 62 }, { pBite, 8 }, { pSwoop, 40 }, { pDrive, 18 }, { pDrift, 25 }, { pWidth, 100 }, { pYard, 22 }, { pKnock, 10 }, { pVolume, 1.9f } },
                               { 45, 0, { { 0, 0, 1 }, { 3, 0, .8f }, { 6, 5, 1 }, { 11, 3, .8f }, { 14, 4, .9f } } } },
            { "Dawn over walls", { { pString, 6 }, { pChord, 9 }, { pDraw, 60 }, { pSpot, 70 }, { pRange, 82 }, { pBright, 46 }, { pBite, 6 }, { pSwoop, 20 }, { pDrive, 15 }, { pDrift, 30 }, { pWidth, 100 }, { pKnock, 0 }, { pYard, 45 }, { pYardTime, 3 }, { pAttack, 350 }, { pEnvTo, 5 }, { pEnvAmt, 22 }, { pEnvRise, 900 }, { pEnvFall, 4000 }, { pVolume, 4.4f } },
                               { 45, 0, { { 0, 0, 1 }, { 8, 5, .9f } } } },
            { "Seven oxen", { { pString, 6 }, { pDraw, 70 }, { pSpot, 34 }, { pRange, 44 }, { pBright, 38 }, { pBite, 28 }, { pSwoop, 55 }, { pDrive, 50 }, { pLow, 45 }, { pWidth, 40 }, { pKnock, 20 }, { pVolume, 5.1f } },
                               { 33, 0, { { 0, 0, 1 }, { 2, 0, .6f }, { 4, 0, .9f }, { 7, 2, .8f }, { 8, 0, 1 }, { 11, 4, .7f }, { 14, 3, .9f } } } },
            { "Torn sail", { { pString, 7 }, { pDraw, 85 }, { pSpot, 30 }, { pRange, 56 }, { pBright, 78 }, { pBite, 5 }, { pSwoop, 35 }, { pDrive, 30 }, { pGlide, glideMs (.4) }, { pKnock, 5 }, { pYard, 18 }, { pEnvTo, 2 }, { pEnvAmt, 55 }, { pEnvRise, 0 }, { pEnvFall, 700 }, { pVolume, -0.8f } },
                               { 45, 0, { { 0, 0, 1 }, { 3, 4, .8f }, { 4, 7, .9f }, { 7, 6, .8f }, { 10, 4, 1 }, { 13, 2, .8f } } } },
            { "Ripping chain", { { pString, 7 }, { pDraw, 60 }, { pSpot, 12 }, { pRange, 38 }, { pBright, 54 }, { pBite, 20 }, { pSwoop, 60 }, { pDrive, 55 }, { pLow, 50 }, { pLands, 3 }, { pHit, 30 }, { pKnock, 25 }, { pVolume, -1.0f } },
                               { 33, 2, { { 0, 0, 1 }, { 2, 0, .7f }, { 3, 7, .8f }, { 6, 1, .9f }, { 8, 0, 1 }, { 10, 3, .7f }, { 13, 0, .9f } } } },
            { "Hot anvil", { { pString, 8 }, { pDraw, 66 }, { pSpot, 72 }, { pRange, 40 }, { pBright, 58 }, { pBite, 8 }, { pSwoop, 45 }, { pDrive, 45 }, { pLow, 40 }, { pKnock, 20 }, { pVolume, 4.0f } },
                               { 33, 1, { { 0, 0, 1 }, { 3, 0, .7f }, { 5, 3, .8f }, { 8, 0, 1 }, { 9, 0, .5f }, { 11, 4, .8f }, { 14, 7, .9f } } } },
            { "Three smiths", { { pString, 9 }, { pChord, 7 }, { pDraw, 78 }, { pSpot, 25 }, { pRange, 46 }, { pBright, 76 }, { pBite, 0 }, { pSwoop, 35 }, { pDrive, 20 }, { pDrift, 20 }, { pWidth, 80 }, { pYard, 22 }, { pVolume, 6.2f } },
                               { 45, 0, { { 0, 0, 1 }, { 4, 3, .8f }, { 6, 4, .9f }, { 10, 0, 1 }, { 13, 5, .8f } } } },
            { "Cold chapel", { { pString, 10 }, { pChord, 3 }, { pDraw, 72 }, { pSpot, 48 }, { pRange, 76 }, { pBright, 82 }, { pBite, 0 }, { pSwoop, 20 }, { pDrive, 8 }, { pDrift, 12 }, { pWidth, 80 }, { pYard, 45 }, { pYardTime, 2.6f }, { pKnock, 5 }, { pVolume, -0.8f } },
                               { 57, 0, { { 0, 7, 1 }, { 3, 4, .7f }, { 6, 2, .8f }, { 10, 9, .9f }, { 13, 5, .7f } } } },
            { "Swelling horns", { { pString, 11 }, { pChord, 1 }, { pDraw, 30 }, { pSpot, 12 }, { pRange, 74 }, { pBright, 74 }, { pBite, 0 }, { pSwoop, 10 }, { pDrive, 25 }, { pDrift, 35 }, { pWidth, 70 }, { pYard, 30 }, { pYardTime, 2 }, { pKnock, 0 }, { pAttack, 120 }, { pEnvTo, 2 }, { pEnvAmt, 60 }, { pEnvRise, 350 }, { pEnvFall, 1200 }, { pVolume, 3.0f } },
                               { 45, 1, { { 0, 0, 1 }, { 5, 3, .9f }, { 8, 4, 1 }, { 12, 2, .9f } } } },
            { "Drowned choir", { { pString, 12 }, { pChord, 6 }, { pDraw, 25 }, { pSpot, 30 }, { pRange, 82 }, { pBright, 66 }, { pBite, 0 }, { pSwoop, 10 }, { pDrive, 12 }, { pDrift, 55 }, { pWidth, 100 }, { pYard, 60 }, { pYardTime, 3.5f }, { pKnock, 0 }, { pAttack, 250 }, { pEnvTo, 2 }, { pEnvAmt, 45 }, { pEnvRise, 900 }, { pEnvFall, 3000 }, { pVolume, 6.4f } },
                               { 45, 0, { { 0, 0, 1 }, { 8, 3, .9f } } } },
            { "Reed boats", { { pString, 13 }, { pDraw, 55 }, { pSpot, 20 }, { pRange, 48 }, { pBright, 70 }, { pBite, 10 }, { pSwoop, 35 }, { pDrive, 15 }, { pYard, 25 }, { pKnock, 25 }, { pVolume, 4.9f } },
                               { 57, 0, { { 0, 0, 1 }, { 2, 2, .7f }, { 3, 4, .8f }, { 6, 7, .9f }, { 8, 5, .8f }, { 10, 4, .7f }, { 12, 2, .9f }, { 14, 0, .7f } } } },
            { "Beast below", { { pString, 14 }, { pDraw, 60 }, { pSpot, 10 }, { pRange, 50 }, { pBright, 60 }, { pBite, 18 }, { pSwoop, 30 }, { pDrive, 65 }, { pLow, 55 }, { pKnock, 10 }, { pEnvTo, 2 }, { pEnvAmt, 80 }, { pEnvRise, 180 }, { pEnvFall, 450 }, { pVolume, 3.0f } },
                               { 33, 2, { { 0, 0, 1 }, { 4, 0, .9f }, { 6, 1, .8f }, { 8, 0, 1 }, { 11, 3, .9f }, { 14, 1, .8f } } } },
            { "Iron grille", { { pString, 15 }, { pFilter, 1 }, { pChord, 8 }, { pDraw, 80 }, { pSpot, 25 }, { pRange, 30 }, { pBright, 58 }, { pBite, 25 }, { pSwoop, 45 }, { pDrive, 35 }, { pDrift, 30 }, { pWidth, 90 }, { pLands, 2 }, { pHit, 35 }, { pYard, 15 }, { pVolume, 4.4f } },
                               { 45, 0, { { 0, 0, 1 }, { 3, 0, .8f }, { 6, 3, .9f }, { 8, 0, .7f }, { 11, 4, 1 }, { 14, 2, .8f } } } },
            { "Broken stairs", { { pString, 16 }, { pDraw, 40 }, { pSpot, 55 }, { pRange, 40 }, { pBright, 88 }, { pBite, 0 }, { pSwoop, 20 }, { pDrive, 10 }, { pKnock, 15 }, { pYard, 14 }, { pEnvTo, 8 }, { pEnvAmt, 25 }, { pEnvRise, 0 }, { pEnvFall, 60 }, { pVolume, 5.8f } },
                               { 57, 4, { { 0, 0, 1 }, { 2, 4, .7f }, { 3, 7, .8f }, { 5, 9, .7f }, { 8, 5, 1 }, { 10, 2, .7f }, { 12, 4, .8f }, { 15, 7, .6f } } } },
        };
        return v;
    }
    constexpr int kNumPresets = 38;
    // the plain machine the other presets were made from
    inline constexpr std::pair<int, float> kPlain[] = { { pDraw, 60.0f }, { pSpot, 30.0f }, { pRange, 55.0f }, { pBright, 60.0f }, { pBite, 15.0f }, { pSwoop, 40.0f }, { pDrive, 20.0f }, { pLow, 0.0f }, { pKnock, 30.0f }, { pVolume, 0.0f } };
    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> v = [] { std::vector<sk::Preset> a; for (const auto& m : made()) { a.push_back ({ m.name, m.values }); if (a.size() > 1) for (const auto& b : kPlain) if (std::none_of (m.values.begin(), m.values.end(), [&b] (const auto& q) { return q.first == b.first; })) a.back().values.push_back (b); } return a; }();
        return v;
    }
    inline const Tune& presetTune (int i) { return made()[(size_t) std::clamp (i, 0, kNumPresets - 1)].tune; }
    // a step as it is written into a MIDI file: an accent at full strength, and portamento around a slide so that the key slides without Glide
    inline void midiEdit (sk::steps::Hit& h) { if (h.mark) h.velocity = 127; h.porta = h.slide; }
    // a preset's own pattern, over whatever is there
    inline void showOff (sk::steps::Pattern& p, int preset)
    {
        const auto& t = presetTune (preset); p.clear(); p.length.store (16); p.rate.store (3); p.swing.store (0); p.note.store (t.key); p.scale.store (t.scale); p.keyChosen.store (false);
        for (const auto& s : t.steps) { p.on[s.step].store (1); p.row[s.step].store ((std::uint8_t) s.row); p.velocity[s.step].store ((std::uint8_t) std::clamp ((int) std::lround (s.strength * 127.0f), 1, 127)); }
    }

    // the window's values in the machine's own units
    inline Pars toPars (const float* v)
    {
        auto pick = [v] (int i) { return (int) (v[i] + 0.5f); }; auto pc = [v] (int i) { return v[i] / 100.0; };
        Pars p; { const int s = pick (pString); p.kind = s >= sTables ? (int) table : s; p.wave = s >= sTables ? s - sTables : 0; } p.chord = pick (pChord); p.lands = pick (pLands); p.filter = pick (pFilter);
        p.draw = pc (pDraw); p.spot = pc (pSpot); p.buzz = pc (pBuzz); p.twist = pc (pTwist); p.range = pc (pRange); p.bright = pc (pBright); p.bite = pc (pBite); p.swoop = pc (pSwoop); p.drive = pc (pDrive); p.yard = pc (pYard);
        p.yardT = v[pYardTime]; p.drift = pc (pDrift); p.glide = glideOf (v[pGlide]); p.knock = pc (pKnock); p.hit = pc (pHit); p.wide = pc (pWidth); p.sub = pc (pLow); p.vary = pc (pVary);
        p.attack = v[pAttack] < 1.0f ? 0.0 : v[pAttack] * .001; p.envTo[0] = pick (pEnvTo); p.envTo[1] = pick (pEnvTo2); p.envAmt[0] = pc (pEnvAmt); p.envAmt[1] = pc (pEnvAmt2); p.rise = v[pEnvRise] * .001; p.fall = v[pEnvFall] * .001;
        return p;
    }
}
