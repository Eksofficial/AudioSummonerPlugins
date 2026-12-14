#pragma once

// Starchaser parameter table and presets: a bed of ambience built from your own one-shots, scattered over a day.

#include "SkParams.h"
#include <vector>

namespace stc
{
    constexpr int kSlots = 8;

    // when in the day a slot's sound likes to happen
    inline const char* const kHabitNames[10] = { "All Day", "Dawn", "Morning", "Midday", "Afternoon", "Dusk", "Night", "Daylight", "Twilight", "Midnight" };
    inline const char* const kHabitShort[10] = { "All Day", "Dawn", "Morning", "Midday", "Aftn", "Dusk", "Night", "Daylit", "Twilit", "Midnite" };   // (for the tiles)
    inline const char* const kHabitHint[10]  = { "every hour alike", "a burst at sunrise", "the early day", "the middle of the day", "the late day", "a burst at sunset", "the dark hours", "sunrise to sunset", "sunrise and sunset", "only deep night" };

    enum ParamIndex
    {
        pLength,                                  // how long the bed is (the whole day, or the span, laid out over this)
        pStart, pSpan,                            // the hour it starts at and how many hours it covers
        pDensity,                                 // how busy the sky is (all the rates, together)
        pClump,                                   // the chance an event becomes a flurry
        pGap,                                     // the shortest time between two events of one sound
        pSpread,                                  // pitch spread
        pVary,                                    // level variation
        pWidth,                                   // stereo width of the scatter
        pDepth,                                   // distance: how many are far away
        pRoom,                                    // the room the far ones sit in
        pLoop,                                    // the bed loops without a seam
        pSeed,
        pVariations,                              // export: how many beds
        pAuto,                                    // start with the song
        pDry, pOutput, pCeiling,
        pHabit0,                                  // then, for each slot: Habit, Rate (events a minute at its busiest), Level
        pRate0 = pHabit0 + kSlots,
        pLvl0  = pRate0 + kSlots,
        kNumParams = pLvl0 + kSlots
    };

    // 0..7 arm the slot (ARM INPUT: the next sound on the track goes into it); then the buttons
    enum Command { cmdPlay = 10, cmdScatter = 11, cmdClearStars = 12 };
    // UI events: place a star (a = how far along the bed 0..1, b = slot, c = pitch in semitones), remove the nearest one
    enum UiEvent { evAddStar = 1, evRemoveStar = 2 };


    inline sk::ParamInfo habitParam (int s)
    {
        static const char* const ids[kSlots] = { "habit1", "habit2", "habit3", "habit4", "habit5", "habit6", "habit7", "habit8" };
        static const char* const nm[kSlots]  = { "Habit 1", "Habit 2", "Habit 3", "Habit 4", "Habit 5", "Habit 6", "Habit 7", "Habit 8" };
        static const int def[kSlots] = { 1, 7, 0, 5, 6, 9, 3, 8 };
        return sk::choice (ids[s], nm[s], kHabitNames, def[s]);
    }
    inline sk::ParamInfo rateParam (int s)
    {
        static const char* const ids[kSlots] = { "rate1", "rate2", "rate3", "rate4", "rate5", "rate6", "rate7", "rate8" };
        static const char* const nm[kSlots]  = { "Rate 1", "Rate 2", "Rate 3", "Rate 4", "Rate 5", "Rate 6", "Rate 7", "Rate 8" };
        static const float def[kSlots] = { 30.0f, 20.0f, 12.0f, 24.0f, 12.0f, 6.0f, 12.0f, 8.0f };
        return sk::cont (ids[s], nm[s], 0.0f, 60.0f, 0.1f, def[s], 1, "/min", 8.0f);
    }
    inline sk::ParamInfo lvlParam (int s)
    {
        static const char* const ids[kSlots] = { "lvl1", "lvl2", "lvl3", "lvl4", "lvl5", "lvl6", "lvl7", "lvl8" };
        static const char* const nm[kSlots]  = { "Level 1", "Level 2", "Level 3", "Level 4", "Level 5", "Level 6", "Level 7", "Level 8" };
        return sk::cont (ids[s], nm[s], -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB");
    }

    inline const std::vector<sk::ParamInfo>& paramVec()
    {
        static const std::vector<sk::ParamInfo> v = []
        {
            std::vector<sk::ParamInfo> p =
            {
                sk::cont   ("length",   "Day Length",  10.0f, 600.0f, 1.0f, 240.0f, 0, "s", 120.0f),
                sk::cont   ("start",    "Start Hour",  0.0f, 24.0f, 0.1f, 0.0f, 1, "h"),
                sk::cont   ("span",     "Span",        1.0f, 24.0f, 0.1f, 24.0f, 1, "h", 12.0f),
                sk::cont   ("density",  "Density",     0.0f, 200.0f, 1.0f, 100.0f, 0, "%"),
                sk::cont   ("clump",    "Flurries",    0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
                sk::cont   ("gap",      "Spacing",     0.0f, 8000.0f, 10.0f, 700.0f, 0, "ms", 800.0f),
                sk::cont   ("spread",   "Pitch Spread", 0.0f, 12.0f, 0.1f, 2.0f, 1, "st"),
                sk::cont   ("vary",     "Level Variation", 0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
                sk::cont   ("width",    "Width",       0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
                sk::cont   ("depth",    "Distance",    0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
                sk::cont   ("room",     "Room",        0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
                sk::toggle ("loop",     "Loop",        true),
                sk::cont   ("seed",     "Seed",        0.0f, 999.0f, 1.0f, 7.0f, 0, ""),
                sk::cont   ("variations", "Variations", 1.0f, 6.0f, 1.0f, 3.0f, 0, ""),
                sk::toggle ("auto",     "Play With Song", false),
                sk::cont   ("dry",      "Dry",         0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
                sk::cont   ("output",   "Output",      -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
                sk::cont   ("ceiling",  "Ceiling",     -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
            };
            for (int s = 0; s < kSlots; ++s) p.push_back (habitParam (s));
            for (int s = 0; s < kSlots; ++s) p.push_back (rateParam (s));
            for (int s = 0; s < kSlots; ++s) p.push_back (lvlParam (s));
            return p;
        }();
        return v;
    }
    inline const sk::ParamInfo* paramTable() { return paramVec().data(); }

    inline std::vector<sk::Preset> makePresets()
    {
        using V = std::vector<std::pair<int, float>>;
        std::vector<sk::Preset> ps;
        auto add = [&] (const char* name, V v) { ps.push_back ({ name, v }); };
        add ("Starchaser", {});
        add ("Dawn Chorus",     { { pStart, 4 }, { pSpan, 4 }, { pLength, 120 }, { pDensity, 160 }, { pClump, 45 }, { pSpread, 3 }, { pDepth, 60 }, { pRoom, 30 },
                                   { pHabit0, 1 }, { pRate0, 24 }, { pHabit0 + 1, 1 }, { pRate0 + 1, 14 }, { pHabit0 + 2, 2 }, { pRate0 + 2, 8 }, { pHabit0 + 3, 7 }, { pRate0 + 3, 4 }, { pHabit0 + 4, 1 }, { pRate0 + 4, 10 }, { pHabit0 + 5, 2 }, { pRate0 + 5, 4 }, { pHabit0 + 6, 7 }, { pRate0 + 6, 6 }, { pHabit0 + 7, 1 }, { pRate0 + 7, 5 }, { pLvl0, -1 }, { pLvl0 + 1, -3 }, { pLvl0 + 2, -5 }, { pLvl0 + 3, -6 }, { pSeed, 41 }, { pWidth, 80 }, { pVary, 50 }, { pGap, 400 } });
        add ("Summer Evening",  { { pStart, 17 }, { pSpan, 5 }, { pLength, 150 }, { pDensity, 100 }, { pClump, 30 }, { pDepth, 65 }, { pRoom, 35 },
                                   { pHabit0, 5 }, { pRate0, 10 }, { pHabit0 + 1, 8 }, { pRate0 + 1, 12 }, { pHabit0 + 2, 6 }, { pRate0 + 2, 6 }, { pHabit0 + 3, 8 }, { pRate0 + 3, 5 }, { pHabit0 + 4, 5 }, { pRate0 + 4, 6 }, { pHabit0 + 5, 8 }, { pRate0 + 5, 4 }, { pHabit0 + 6, 6 }, { pRate0 + 6, 3 }, { pHabit0 + 7, 5 }, { pRate0 + 7, 2 }, { pLvl0, -2 }, { pLvl0 + 1, -3 }, { pLvl0 + 2, -6 }, { pSeed, 17 }, { pWidth, 75 } });
        add ("Deep Night",      { { pStart, 22 }, { pSpan, 8 }, { pLength, 180 }, { pDensity, 70 }, { pClump, 10 }, { pGap, 2500 }, { pDepth, 80 }, { pRoom, 45 },
                                   { pHabit0, 6 }, { pRate0, 6 }, { pHabit0 + 1, 9 }, { pRate0 + 1, 3 }, { pHabit0 + 2, 6 }, { pRate0 + 2, 4 }, { pHabit0 + 3, 9 }, { pRate0 + 3, 2 }, { pHabit0 + 4, 6 }, { pRate0 + 4, 3 }, { pHabit0 + 5, 9 }, { pRate0 + 5, 2 }, { pHabit0 + 6, 6 }, { pRate0 + 6, 2 }, { pHabit0 + 7, 9 }, { pRate0 + 7, 1.5 }, { pLvl0, -3 }, { pLvl0 + 1, -6 }, { pLvl0 + 2, -4 }, { pLvl0 + 3, -9 }, { pLvl0 + 4, -9 }, { pSeed, 303 }, { pWidth, 55 }, { pVary, 55 } });
        add ("Whole Day",       { { pLength, 240 }, { pStart, 0 }, { pSpan, 24 }, { pDensity, 100 }, { pHabit0 + 3, 4 }, { pRate0 + 3, 14 }, { pHabit0 + 4, 6 }, { pRate0 + 4, 8 }, { pHabit0 + 5, 9 }, { pRate0 + 5, 3 }, { pHabit0 + 6, 3 }, { pRate0 + 6, 8 }, { pHabit0 + 7, 1 }, { pRate0 + 7, 6 }, { pSeed, 5 }, { pRoom, 30 }, { pWidth, 75 } });
        add ("Busy Market",     { { pLength, 60 }, { pStart, 9 }, { pSpan, 6 }, { pDensity, 200 }, { pClump, 55 }, { pGap, 250 }, { pDepth, 35 }, { pWidth, 85 }, { pSpread, 4 },
                                   { pHabit0, 7 }, { pHabit0 + 1, 3 }, { pHabit0 + 2, 0 }, { pHabit0 + 3, 4 }, { pRate0, 24 }, { pRate0 + 1, 16 }, { pRate0 + 2, 10 }, { pRate0 + 3, 12 }, { pHabit0 + 4, 2 }, { pRate0 + 4, 8 }, { pHabit0 + 5, 4 }, { pRate0 + 5, 6 }, { pHabit0 + 6, 3 }, { pRate0 + 6, 14 }, { pHabit0 + 7, 7 }, { pRate0 + 7, 10 }, { pLvl0, -2 }, { pLvl0 + 1, -4 }, { pLvl0 + 2, -4 }, { pLvl0 + 3, -6 }, { pLvl0 + 4, -8 }, { pLvl0 + 5, -9 }, { pSeed, 88 }, { pVary, 55 }, { pRoom, 20 } });
        add ("Sparse Wilderness", { { pDensity, 45 }, { pGap, 3500 }, { pClump, 8 }, { pDepth, 85 }, { pRoom, 50 }, { pLength, 200 }, { pHabit0 + 4, 6 }, { pRate0 + 4, 3 }, { pHabit0 + 5, 9 }, { pRate0 + 5, 2 }, { pHabit0 + 6, 3 }, { pRate0 + 6, 4 }, { pHabit0 + 7, 8 }, { pRate0 + 7, 3 }, { pLvl0, -2 }, { pLvl0 + 1, -4 }, { pSeed, 9 }, { pWidth, 85 }, { pSpread, 3 }, { pVary, 55 } });
        add ("Rain Of Small Things", { { pLength, 45 }, { pDensity, 200 }, { pClump, 70 }, { pGap, 60 }, { pSpread, 6 }, { pVary, 70 }, { pDepth, 20 }, { pRoom, 15 }, { pStart, 12 }, { pSpan, 2 },
                                   { pHabit0, 0 }, { pHabit0 + 1, 0 }, { pHabit0 + 2, 0 }, { pHabit0 + 3, 0 }, { pHabit0 + 4, 0 }, { pRate0 + 4, 10 }, { pHabit0 + 5, 0 }, { pRate0 + 5, 8 }, { pHabit0 + 6, 0 }, { pRate0 + 6, 10 }, { pHabit0 + 7, 0 }, { pRate0 + 7, 6 }, { pLvl0, -3 }, { pLvl0 + 1, -4 }, { pLvl0 + 2, -5 }, { pLvl0 + 3, -6 }, { pSeed, 61 }, { pWidth, 90 } });
        add ("Distant Bells",   { { pDensity, 40 }, { pGap, 6000 }, { pClump, 0 }, { pSpread, 0.5f }, { pDepth, 95 }, { pRoom, 70 }, { pLength, 120 }, { pVary, 25 }, { pHabit0 + 4, 5 }, { pRate0 + 4, 1.5 }, { pHabit0 + 5, 8 }, { pRate0 + 5, 1 }, { pHabit0 + 6, 2 }, { pRate0 + 6, 1 }, { pHabit0 + 7, 1 }, { pRate0 + 7, 1 }, { pLvl0, -3 }, { pLvl0 + 1, -6 }, { pSeed, 12 }, { pWidth, 85 } });
        add ("Close And Dry",   { { pDepth, 0 }, { pRoom, 0 }, { pWidth, 100 }, { pSpread, 1 }, { pHabit0 + 4, 0 }, { pRate0 + 4, 8 }, { pHabit0 + 5, 0 }, { pRate0 + 5, 4 }, { pHabit0 + 6, 0 }, { pRate0 + 6, 6 }, { pHabit0 + 7, 0 }, { pRate0 + 7, 4 }, { pLvl0, -2 }, { pLvl0 + 1, -3 }, { pSeed, 21 }, { pGap, 500 }, { pVary, 30 }, { pClump, 15 } });
        // 1.2: all eight slots with Habit, Rate and Level, and the loop, seed, variations, auto-start and output settings
        add ("Eight Voices, Wetland Dawn", { { pStart, 4 }, { pSpan, 5 }, { pLength, 150 }, { pDensity, 110 }, { pClump, 35 }, { pGap, 700 }, { pSpread, 2.5f }, { pVary, 45 }, { pWidth, 90 }, { pDepth, 55 }, { pRoom, 40 },
                                   { pLoop, 1 }, { pSeed, 123 }, { pVariations, 4 }, { pHabit0 + 0, 1 }, { pRate0 + 0, 22 }, { pLvl0 + 0, 0 }, { pHabit0 + 1, 1 }, { pRate0 + 1, 12 }, { pLvl0 + 1, -4 }, { pHabit0 + 2, 2 }, { pRate0 + 2, 9 }, { pLvl0 + 2, -6 }, { pHabit0 + 3, 7 }, { pRate0 + 3, 5 }, { pLvl0 + 3, -8 }, { pHabit0 + 4, 5 }, { pRate0 + 4, 6 }, { pLvl0 + 4, -10 }, { pHabit0 + 5, 9 }, { pRate0 + 5, 3 }, { pLvl0 + 5, -12 }, { pHabit0 + 6, 3 }, { pRate0 + 6, 10 }, { pLvl0 + 6, -7 }, { pHabit0 + 7, 8 }, { pRate0 + 7, 4 }, { pLvl0 + 7, -9 }, { pOutput, -1 } });
        add ("Eight Voices, Long Night", { { pStart, 21 }, { pSpan, 9 }, { pLength, 210 }, { pDensity, 80 }, { pClump, 12 }, { pGap, 3000 }, { pSpread, 1.5f }, { pVary, 60 }, { pWidth, 100 }, { pDepth, 85 }, { pRoom, 55 },
                                   { pLoop, 1 }, { pSeed, 808 }, { pVariations, 3 }, { pAuto, 0 }, { pHabit0 + 0, 6 }, { pRate0 + 0, 8 }, { pLvl0 + 0, 0 }, { pHabit0 + 1, 9 }, { pRate0 + 1, 4 }, { pLvl0 + 1, -3 }, { pHabit0 + 2, 6 }, { pRate0 + 2, 5 }, { pLvl0 + 2, -5 }, { pHabit0 + 3, 4 }, { pRate0 + 3, 3 }, { pLvl0 + 3, -8 }, { pHabit0 + 4, 9 }, { pRate0 + 4, 2 }, { pLvl0 + 4, -10 }, { pHabit0 + 5, 6 }, { pRate0 + 5, 6 }, { pLvl0 + 5, -6 }, { pHabit0 + 6, 3 }, { pRate0 + 6, 2 }, { pLvl0 + 6, -12 }, { pHabit0 + 7, 8 }, { pRate0 + 7, 1 }, { pLvl0 + 7, -14 }, { pCeiling, -2 } });
        add ("One-Shot Take, No Loop", { { pLoop, 0 }, { pLength, 40 }, { pStart, 12 }, { pSpan, 2 }, { pDensity, 140 }, { pClump, 40 }, { pGap, 300 }, { pDepth, 30 }, { pRoom, 20 }, { pSeed, 5 }, { pVariations, 6 }, { pDry, 0 },
                                   { pLvl0, 2 }, { pLvl0 + 1, -2 }, { pLvl0 + 2, -4 }, { pLvl0 + 3, 0 } });
        return ps;
    }
    inline const std::vector<sk::Preset>& presets() { static const std::vector<sk::Preset> p = makePresets(); return p; }

    inline const char* help (int i)
    {
        if (i >= pHabit0 && i < pRate0) return "When in the day this sound happens: all day, a burst at dawn or dusk, the daylight hours, night only, and so on.";
        if (i >= pRate0 && i < pLvl0)   return "How many times a minute this sound happens at its busiest hour (the Density dial scales every sound together). 0 mutes it.";
        if (i >= pLvl0 && i < kNumParams) return "Level of this sound in the bed.";
        switch (i)
        {
            case pLength:   return "How long the bed is. The hours (Start Hour, Span) are laid out over this time, so a short bed can hold a whole day.";
            case pStart:    return "The hour of the day the bed starts at (6 is sunrise, 12 noon, 18 sunset).";
            case pSpan:     return "How many hours the bed covers: 24 is a whole day, 4 is one dawn chorus.";
            case pDensity:  return "How busy the sky is. Every rate is scaled by it.";
            case pClump:    return "The chance that a sound becomes a flurry: a few more of the same, close together, drifting across the stereo field.";
            case pGap:      return "The shortest time between two single sounds of one kind (flurries ignore it). Longer keeps a sound from repeating like a machine.";
            case pSpread:   return "How far each play wanders in pitch, up and down. 0 plays every sound as recorded.";
            case pVary:     return "How much the level of each play varies.";
            case pWidth:    return "How widely the sounds are placed across the stereo field.";
            case pDepth:    return "Distance: how many of the sounds are far away. Far ones are quieter, darker and sit more in the room.";
            case pRoom:     return "How much of the far sounds is room (a soft echoing space).";
            case pLoop:     return "On: the bed loops without a seam. Sounds that ring past the end carry over to the start, and the file you drag out loops. Off: it plays once and rings out.";
            case pSeed:     return "Which sky: the same seed always places the same sounds at the same times.";
            case pVariations: return "How many beds the drag-out makes, each from the next seed.";
            case pAuto:     return "Starts the bed when the song starts and stops it when the song stops.";
            case pDry:      return "How much of the track's own sound passes through. 100 leaves the track as it is and lays the bed over it.";
            case pOutput:   return "Output level.";
            case pCeiling:  return "Maximum output level (look-ahead limiter).";
            default:        return "";
        }
    }
}
