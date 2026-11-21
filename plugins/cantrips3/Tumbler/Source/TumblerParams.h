#pragma once

// Tumbler parameter table and presets: a mechanism made of your own recordings that remembers how it was operated.

#include "SkParams.h"
#include <vector>

namespace tmb
{
    enum ParamIndex
    {
        pTemplate, pParts, pSkill, pWear, pPace, pLoose, pTension,
        pTrigger, pSens, pStart, pPersist, pSeed, pVariations,
        pDry, pOutput, pCeiling,
        kNumParams
    };

    // 0..7 arm the slot (ARM INPUT: the next hit on the track is recorded into it); then the buttons
    enum Command { cmdPick = 10, cmdSolve = 11, cmdWrong = 12, cmdJiggle = 13, cmdReset = 14 };

    constexpr int kSlots = 8;
    enum Role { rClick = 0, rPin, rSpring, rScrape, rCatch, rServo, rJam, rRelease };
    inline const char* const kRoleNames[kSlots] = { "Click", "Pin", "Spring", "Scrape", "Catch", "Servo", "Jam", "Release" };
    inline const char* const kRoleHints[kSlots] = { "a small click or tick", "a pin or tumbler setting", "a spring, tension or ratchet", "a metal scrape or pick dragging", "a wooden or metal catch", "a servo, motor or gear whir", "a jam, clunk or wrong thud", "the release: a latch, a bolt, a door" };
    inline const char* const kTemplateNames[5] = { "Lock", "Safe", "Puzzle Box", "Airlock", "Machine" };
    inline const char* const kTriggerNames[2] = { "Buttons", "Input Hits" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("template", "Mechanism",    kTemplateNames, 0),
        sk::cont   ("parts",    "Parts",        3.0f, 8.0f, 1.0f, 5.0f, 0, ""),
        sk::cont   ("skill",    "Skill",        0.0f, 100.0f, 1.0f, 65.0f, 0, "%"),
        sk::cont   ("wear",     "Wear",         0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("pace",     "Pace",         60.0f, 800.0f, 1.0f, 220.0f, 0, "ms", 250.0f),
        sk::cont   ("loose",    "Looseness",    0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont   ("tension",  "Spring",       0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::choice ("trigger",  "Trigger",      kTriggerNames, 0),
        sk::cont   ("sens",     "Sensitivity",  0.0f, 100.0f, 1.0f, 55.0f, 0, "%"),
        sk::toggle ("start",    "Solve On Play", false),
        sk::cont   ("persist",  "Persistence",  3.0f, 60.0f, 1.0f, 30.0f, 0, ""),
        sk::cont   ("seed",     "Seed",         0.0f, 100.0f, 1.0f, 7.0f, 0, ""),
        sk::cont   ("variations", "Variations", 1.0f, 6.0f, 1.0f, 3.0f, 0, ""),
        sk::cont   ("dry",      "Dry",          0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("output",   "Output",       -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",  "Ceiling",      -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
    };

    inline std::vector<sk::Preset> makePresets()
    {
        using V = std::vector<std::pair<int, float>>;
        std::vector<sk::Preset> ps;
        auto add = [&] (const char* name, V v) { ps.push_back ({ name, v }); };
        add ("Tumbler", {});
        add ("Careful Lockpick",  { { pTemplate, 0 }, { pParts, 5 }, { pSkill, 80 }, { pWear, 20 }, { pPace, 300 }, { pLoose, 30 } });
        add ("Clumsy Lockpick",   { { pTemplate, 0 }, { pParts, 6 }, { pSkill, 35 }, { pWear, 60 }, { pPace, 200 }, { pLoose, 55 } });
        add ("Safe Cracker",      { { pTemplate, 1 }, { pParts, 4 }, { pSkill, 60 }, { pWear, 30 }, { pPace, 380 }, { pLoose, 20 } });
        add ("Puzzle Box",        { { pTemplate, 2 }, { pParts, 5 }, { pSkill, 70 }, { pWear, 35 }, { pPace, 260 } });
        add ("Ancient Door",      { { pTemplate, 2 }, { pParts, 7 }, { pSkill, 55 }, { pWear, 70 }, { pPace, 420 }, { pLoose, 60 }, { pTension, 30 } });
        add ("Airlock Cycle",     { { pTemplate, 3 }, { pParts, 4 }, { pSkill, 90 }, { pWear, 15 }, { pPace, 180 }, { pLoose, 15 } });
        add ("Machine Start-Up",  { { pTemplate, 4 }, { pParts, 6 }, { pSkill, 75 }, { pWear, 30 }, { pPace, 150 } });
        add ("Failing Machine",   { { pTemplate, 4 }, { pParts, 6 }, { pSkill, 40 }, { pWear, 80 }, { pPace, 170 }, { pLoose, 70 } });
        add ("Hurried Escape",    { { pTemplate, 0 }, { pParts, 4 }, { pSkill, 50 }, { pWear, 50 }, { pPace, 90 }, { pLoose, 50 } });
        return ps;
    }
    inline const std::vector<sk::Preset>& presets() { static const std::vector<sk::Preset> p = makePresets(); return p; }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pTemplate: return "What it is: a Lock (pins set one at a time), a Safe (wheels: dial ticks, a catch, a wrong number spins it back), a Puzzle Box (stages that slide and catch), an Airlock (seals that whir and latch) or a Machine (gears that engage). It chooses which of your recordings play at each moment.";
            case pParts:    return "How many pins, wheels, stages, seals or gears it has. Every one has to be set before it opens.";
            case pSkill:    return "How often an attempt works. A low Skill means many failures: slips that unset pins, wrong settings, jams.";
            case pWear:     return "How much each failure wears the mechanism. A worn mechanism fails more often, sounds looser and duller, and its parts drift out of tune.";
            case pPace:     return "The time between one action and the next.";
            case pLoose:    return "How much each sound varies (pitch, level and timing), and more so as it wears. 0 plays your recordings exactly.";
            case pTension:  return "As the parts set, the spring tightens: your clicks and springs rise in pitch with it. 0 keeps them where they were recorded.";
            case pTrigger:  return "Buttons: you work the mechanism with PICK, SOLVE, WRONG and JIGGLE. Input Hits: every sound that gets loud on the track does one action, so a track of taps works the mechanism.";
            case pSens:     return "Input Hits: how loud against its own recent level a sound must get to count.";
            case pStart:    return "Starts a fresh mechanism and solves it automatically each time the song starts.";
            case pPersist:  return "SOLVE gives up after this many attempts and leaves the mechanism as it is (jammed, half set).";
            case pSeed:     return "Which slips and which wrong settings happen: the same seed gives the same attempt every time.";
            case pVariations: return "How many whole sequences the export makes, each with its own seed.";
            case pDry:      return "How much of the track's own sound you hear besides the mechanism (0 = only the mechanism, which is what you want when the track just triggers it).";
            case pOutput:   return "Output level.";
            case pCeiling:  return "Maximum output level (look-ahead limiter).";
            default:        return "";
        }
    }
}
