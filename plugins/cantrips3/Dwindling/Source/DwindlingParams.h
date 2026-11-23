#pragma once

// Dwindling parameter table and presets: a signal or a machine losing power.

#include "SkParams.h"
#include <vector>

namespace bro
{
    enum ParamIndex
    {
        pMode, pDevice, pHealth, pCourse, pLength, pScar,
        pNoise, pDrop, pGrit, pSag, pDull,
        pFlat, pRunOnPlay, pSeed, pStages,
        pMix, pOutput, pCeiling,
        pNoiseType,               // 1.1.0: what the noise is (added last)
        kNumParams
    };

    enum Command { cmdArm = 0, cmdRun = 1, cmdRepair = 2 };

    inline const char* const kModeNames[2] = { "Radio", "Machine" };
    inline const char* const kDeviceNames[4] = { "Handheld", "Helmet", "Field Phone", "Ship Comms" };
    inline const char* const kNoiseNames[10] = { "Auto", "Static", "Pink Hiss", "Mains Hum", "Buzz", "Crackle", "Whine", "Sparks", "Rattle", "Wind" };
    inline const char* const kCourseNames[5] = { "Hold", "Steady Fade", "Slow Then Sudden", "Intermittent", "Sudden Death" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("mode",     "Mode",         kModeNames, 1),   // 1.1.0: Machine by default
        sk::choice ("device",   "Device",       kDeviceNames, 0),
        sk::cont   ("health",   "Health",       0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::choice ("course",   "Course",       kCourseNames, 0),
        sk::cont   ("length",   "Length",       2.0f, 60.0f, 0.5f, 12.0f, 1, "s", 12.0f),
        sk::cont   ("scar",     "Scar",         0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("noise",    "Noise",        0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("drop",     "Dropouts",     0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("grit",     "Grit",         0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("sag",      "Sag",          0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("dull",     "Dullness",     0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::toggle ("flat",     "Flatline", true),
        sk::toggle ("runonplay", "Run On Play", false),
        sk::cont   ("seed",     "Seed",         0.0f, 100.0f, 1.0f, 7.0f, 0, ""),
        sk::cont   ("stages",   "Stages",       3.0f, 8.0f, 1.0f, 5.0f, 0, ""),
        sk::cont   ("mix",      "Mix",          0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("output",   "Output",       -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",  "Ceiling",      -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::choice ("noiseType", "Noise Type",  kNoiseNames, 0),
    };

    inline std::vector<sk::Preset> makePresets()
    {
        using V = std::vector<std::pair<int, float>>;
        std::vector<sk::Preset> ps;
        auto add = [&] (const char* name, V v) { ps.push_back ({ name, v }); };
        add ("Dwindling", {});
        add ("Dying Battery",     { { pMode, 0 }, { pCourse, 1 }, { pLength, 20 }, { pSag, 80 }, { pNoise, 40 }, { pDrop, 40 } });
        add ("Intermittent Comms", { { pMode, 0 }, { pCourse, 3 }, { pLength, 14 }, { pDrop, 90 }, { pNoise, 70 } });
        add ("Jammed Signal",     { { pMode, 0 }, { pHealth, 35 }, { pNoise, 90 }, { pGrit, 70 }, { pDrop, 50 }, { pDevice, 2 } });
        add ("Helmet Radio Dies", { { pMode, 0 }, { pDevice, 1 }, { pCourse, 4 }, { pLength, 8 } });
        add ("Ship Comms Failing", { { pMode, 0 }, { pDevice, 3 }, { pCourse, 2 }, { pLength, 18 }, { pGrit, 80 } });
        add ("Engine Wearing Out", { { pMode, 1 }, { pCourse, 2 }, { pLength, 24 }, { pSag, 60 }, { pGrit, 70 } });
        add ("Machine Misfires",  { { pMode, 1 }, { pHealth, 45 }, { pDrop, 90 }, { pNoise, 50 } });
        add ("Reactor Meltdown",  { { pMode, 1 }, { pCourse, 2 }, { pLength, 16 }, { pScar, 100 }, { pSag, 90 }, { pNoise, 90 } });
        add ("Power Cut",         { { pMode, 1 }, { pCourse, 4 }, { pLength, 6 }, { pSag, 100 } });
        add ("Repairable Fault",  { { pMode, 1 }, { pCourse, 3 }, { pLength, 12 }, { pScar, 0 } });
        // 1.1.0: the noise types
        add ("Humming Generator", { { pMode, 1 }, { pNoiseType, 3 }, { pNoise, 80 }, { pCourse, 1 }, { pLength, 20 }, { pSag, 70 } });
        add ("Failing Transmitter", { { pMode, 0 }, { pNoiseType, 6 }, { pNoise, 60 }, { pCourse, 2 }, { pLength, 16 }, { pDrop, 50 } });
        add ("Sparking Panel",    { { pMode, 1 }, { pNoiseType, 7 }, { pNoise, 90 }, { pCourse, 3 }, { pLength, 10 }, { pDrop, 70 } });
        add ("Rattling Engine",   { { pMode, 1 }, { pNoiseType, 8 }, { pNoise, 75 }, { pCourse, 2 }, { pLength, 20 }, { pGrit, 80 } });
        add ("Tape Hiss Fading",  { { pMode, 0 }, { pNoiseType, 2 }, { pNoise, 70 }, { pCourse, 1 }, { pLength, 24 }, { pDevice, 0 } });
        add ("Buzzing Reactor",   { { pMode, 1 }, { pNoiseType, 4 }, { pNoise, 85 }, { pCourse, 2 }, { pLength, 18 }, { pScar, 60 } });
        add ("Storm on the Line", { { pMode, 0 }, { pNoiseType, 9 }, { pNoise, 80 }, { pHealth, 50 }, { pDrop, 60 }, { pDevice, 2 } });
        add ("Crackling Field Radio", { { pMode, 0 }, { pNoiseType, 5 }, { pNoise, 90 }, { pHealth, 45 }, { pDevice, 2 } });
        return ps;
    }
    inline const std::vector<sk::Preset>& presets() { static const std::vector<sk::Preset> p = makePresets(); return p; }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pMode:    return "Radio: a voice or signal through a comms device that loses its signal: the band closes in, static and crackle rise, packets drop, the battery sags. Machine: an engine, generator or reactor losing health: wow and a falling speed, a rattle, misfires, electrical crackle, a spin-down.";
            case pDevice:  return "Radio only: the device the voice comes through. Handheld, Helmet (a boxy cavity), Field Phone (narrow, a little saturated), Ship Comms (clean and wide).";
            case pHealth:  return "How healthy it is: 100 is perfect (Machine passes the sound untouched), 0 is dead. Automate it, or drive it from Puppeteer, to tie it to a health value in your game.";
            case pCourse:  return "A run of health over Length, started with RUN: Steady Fade, Slow Then Sudden (a long decline and a cliff), Intermittent (it fails, recovers, fails again, and dies), Sudden Death. Hold uses only the Health dial.";
            case pLength:  return "How long a Course takes from healthy to dead.";
            case pScar:    return "How much damage stays: the worst it got is kept as a floor of this share. At 100 % a reactor that melted stays ruined; at 0 it recovers fully. REPAIR lifts what is not scarred.";
            case pNoise:   return "Radio: static and crackle. Machine: electrical crackle and a flickering hum. Rises as health falls.";
            case pDrop:    return "Radio: lost packets (silence, a repeated scrap, a scramble). Machine: misfires (the sound stutters and dips). More and longer as health falls.";
            case pGrit:    return "Radio: a lower sample rate and fewer bits. Machine: harmonics and a loose rattle. Rises as health falls.";
            case pSag:     return "Radio: the battery sags, the voice droops in pitch. Machine: it loses speed. Rises as health falls.";
            case pDull:    return "Radio: the band closes in (the highs and then the lows go). Machine: the highs go. Rises as health falls.";
            case pFlat:    return "At the very end the sound spins down (pitch falls two octaves, the highs close) and goes silent. Off: it stays at its worst.";
            case pRunOnPlay: return "Starts the Course each time the song starts.";
            case pSeed:    return "Which dropouts and crackles: the same seed gives the same ones.";
            case pStages:  return "How many files the export makes at steps of health, from Clean to Dead (the whole Course is made too).";
            case pNoiseType: return "What the Noise is. Auto: static and crackle for a radio, a flickering hum and crackle for a machine. Static, Pink Hiss (tape), Mains Hum (50 Hz and its harmonics), Buzz (a 100 Hz electrical buzz), Crackle (only pops), Whine (a high squeal that climbs as it fails), Sparks (bursts of arcing), Rattle (a loose chatter), Wind (a slow gusting hiss).";
            case pMix:     return "Original against processed (time aligned).";
            case pOutput:  return "Output level.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            default:       return "";
        }
    }
}
