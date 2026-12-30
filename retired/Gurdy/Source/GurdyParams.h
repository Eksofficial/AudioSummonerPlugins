#pragma once

// Gurdy parameter table, presets and help. Every control of the prototype is a parameter, so hosts can automate
// it; the patterns (0.5.0: up to 64 steps) are engine state of their own (GurdyDsp.h: saved with the session, set by the presets).

#include "SkParams.h"

namespace gdy
{
    enum ParamIndex
    {
        pInst,
        // four shape controls per instrument (inst * 4 + k), all live, like the prototype's
        pMacro0, pMacroLast = pMacro0 + 31,
        // tone
        pKey, pMode, pOctave, pDrone, pDroneLvl,
        // sequencer
        pTempo, pSwing,
        // effects and mix
        pReverb, pSize, pEcho, pRepeats, pConsort, pDrive, pKitPitch, pKitDecay, pKitLevel, pVolume,
        // Bells: damping on note-off (0.2.0)
        pBellDamp,
        // transport and playing (presets leave these alone; the last two are 0.2.0)
        pSync, pPlay, pBendRange, pWheel,
        kNumParams
    };

    inline const char* const kInstNames[] = { "Lute", "Hurdy-gurdy", "Shawm", "Bagpipe", "Recorder", "Herald horn", "Chant", "Bells" };
    inline const char* const kMacroNames[8][4] =
    {
        { "Tone", "Body", "Course", "Ring" },  { "Tone", "Body", "Rasp", "Buzz" },    { "Tone", "Nasal", "Breath", "Growl" }, { "Tone", "Nasal", "Grace", "Drift" },
        { "Tone", "Breath", "Chiff", "Vibrato" }, { "Tone", "Scoop", "Brass", "Vibrato" }, { "Vowel", "Voices", "Breath", "Vibrato" }, { "Tone", "Hum", "Stretch", "Ring" },
    };
    inline const char* const kInstHow[8] =
    {
        "Two slightly detuned plucked strings per note, a pluck position comb and three wooden body resonances.",
        "A bowed string with wheel jitter and rosin noise, body formants and a rattling trompette buzz.",
        "A narrow double-reed pulse through nasal formants, with breath noise and an overblown growl.",
        "A one-voice chanter that never stops between notes and flicks a grace note on each change. Pair it with the drone.",
        "A near-sine pipe with breath noise tuned to the note, an onset chiff and delayed vibrato.",
        "A natural trumpet: brightness rises with loudness, the lips scoop up into the note.",
        "Three voices per note through a morphing vowel formant bank, from a dark oo to a bright ee.",
        "Bell partials (hum, prime, tierce, quint, nominal) with their own decays and a strike click.",
    };
    inline const char* const kKeys[]    = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
    inline const char* const kModesP[]  = { "Dorian", "Phrygian", "Lydian", "Mixolydian", "Aeolian", "Ionian" };
    inline const char* const kOctaves[] = { "Low", "Middle", "High" };
    inline const char* const kSyncs[]   = { "Follow host", "Free run" };
    inline const char* const kWheels[]  = { "Off", "Shape 1", "Shape 2", "Shape 3", "Shape 4" };
    inline const char* const kKitNames[] = { "Frame drum", "Frame slap", "Battle tom", "Tabor", "Tambourine", "Clapper", "Hooves", "Handbell", "Anvil", "Sword clash", "Huzzah", "Dragon" };
    inline const char* const kPunchNames[] = { "Repeat 1/8", "Repeat 1/16", "Repeat 1/32", "Sink", "Rise", "Tape stop", "Cathedral", "Crush" };

    // the prototype's starting shape for each instrument, in % (GurdyEngine.h kDefaultMacros)
    constexpr float kMacroDef[8][4] = { { 50, 60, 50, 50 }, { 50, 50, 30, 30 }, { 60, 50, 30, 20 }, { 60, 50, 50, 30 },
                                        { 40, 40, 50, 50 }, { 60, 50, 30, 30 }, { 40, 50, 20, 40 }, { 50, 50, 30, 50 } };

    inline sk::ParamInfo macroParam (int i)
    {
        static const char* const ids[32] = { "m_lute_1", "m_lute_2", "m_lute_3", "m_lute_4", "m_gurdy_1", "m_gurdy_2", "m_gurdy_3", "m_gurdy_4",
                                             "m_shawm_1", "m_shawm_2", "m_shawm_3", "m_shawm_4", "m_pipe_1", "m_pipe_2", "m_pipe_3", "m_pipe_4",
                                             "m_rec_1", "m_rec_2", "m_rec_3", "m_rec_4", "m_horn_1", "m_horn_2", "m_horn_3", "m_horn_4",
                                             "m_chant_1", "m_chant_2", "m_chant_3", "m_chant_4", "m_bell_1", "m_bell_2", "m_bell_3", "m_bell_4" };
        static const char* const names[32] = { "Lute Tone", "Lute Body", "Lute Course", "Lute Ring", "Hurdy-gurdy Tone", "Hurdy-gurdy Body", "Hurdy-gurdy Rasp", "Hurdy-gurdy Buzz",
                                               "Shawm Tone", "Shawm Nasal", "Shawm Breath", "Shawm Growl", "Bagpipe Tone", "Bagpipe Nasal", "Bagpipe Grace", "Bagpipe Drift",
                                               "Recorder Tone", "Recorder Breath", "Recorder Chiff", "Recorder Vibrato", "Horn Tone", "Horn Scoop", "Horn Brass", "Horn Vibrato",
                                               "Chant Vowel", "Chant Voices", "Chant Breath", "Chant Vibrato", "Bells Tone", "Bells Hum", "Bells Stretch", "Bells Ring" };
        return sk::cont (ids[i], names[i], 0.0f, 100.0f, 1.0f, kMacroDef[i / 4][i % 4], 0, "%");
    }

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("inst", "Instrument", kInstNames, 2),
        macroParam (0),  macroParam (1),  macroParam (2),  macroParam (3),  macroParam (4),  macroParam (5),  macroParam (6),  macroParam (7),
        macroParam (8),  macroParam (9),  macroParam (10), macroParam (11), macroParam (12), macroParam (13), macroParam (14), macroParam (15),
        macroParam (16), macroParam (17), macroParam (18), macroParam (19), macroParam (20), macroParam (21), macroParam (22), macroParam (23),
        macroParam (24), macroParam (25), macroParam (26), macroParam (27), macroParam (28), macroParam (29), macroParam (30), macroParam (31),

        sk::choice ("key",     "Key",         kKeys, 2),
        sk::choice ("mode",    "Mode",        kModesP, 0),
        sk::choice ("octave",  "Octave",      kOctaves, 1),
        sk::toggle ("drone",   "Drone",       true),
        sk::cont   ("drone_lvl", "Drone Level", 0.0f, 100.0f, 0.1f, 50.0f, 1, "%"),

        sk::cont   ("tempo",   "Tempo",       40.0f, 220.0f, 1.0f, 126.0f, 0, "bpm"),
        sk::cont   ("swing",   "Swing",       0.0f, 50.0f, 1.0f, 0.0f, 0, "%"),

        sk::cont   ("reverb",  "Crypt Reverb",     0.0f, 100.0f, 0.1f, 30.0f, 1, "%"),
        sk::cont   ("size",    "Crypt Size",       0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("echo",    "Well Echo",        0.0f, 100.0f, 0.1f, 15.0f, 1, "%"),
        sk::cont   ("repeats", "Well Repeats",     0.0f, 85.0f, 0.1f, 35.0f, 1, "%"),
        sk::cont   ("consort", "Consort Ensemble", 0.0f, 100.0f, 0.1f, 25.0f, 1, "%"),
        sk::cont   ("drive",   "Hearth Drive",     0.0f, 100.0f, 0.1f, 15.0f, 1, "%"),
        sk::cont   ("kpitch",  "Kit Pitch",        0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("kdecay",  "Kit Decay",        0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("klevel",  "Kit Level",        0.0f, 100.0f, 0.1f, 80.0f, 1, "%"),
        sk::cont   ("volume",  "Volume",           0.0f, 150.0f, 0.1f, 80.0f, 1, "%"),
        sk::cont   ("bell_damp", "Bells Damping",  0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),

        sk::choice ("sync",    "Sequencer Clock",  kSyncs, 0),
        sk::toggle ("play",    "Pattern On",       true),
        sk::cont   ("bend_range", "Pitch Bend Range", 0.0f, 24.0f, 1.0f, 2.0f, 0, "st"),
        sk::choice ("wheel",   "Mod Wheel To",     kWheels, 1),
    };

    // The prototype's patterns. Index = factory preset index; GurdyDsp.h loads the pattern when one is chosen.
    struct PatternPreset { const char* drums[12]; signed char mel[16]; };
    inline const PatternPreset kPatterns[5] =
    {
        // Estampie
        { { "x.....x.x.....x.", "....x.......x...", nullptr, nullptr, "..x...x...x...x.", "...............x" }, { 1, -1, 3, 4, 5, -1, 5, 4, 3, -1, 4, 3, 2, -1, 1, -1 } },
        // Processional
        { { "....x.......x...", nullptr, "x.......x.......", nullptr, "..........x.....", nullptr, nullptr, "x..............." }, { 1, -1, -1, -1, 3, -1, 2, -1, 4, -1, -1, 3, 2, -1, -1, -1 } },
        // Tavern
        { { "x..x..x.x..x..x.", "....x.......x...", nullptr, nullptr, "..x...x...x...x.", ".......x.......x" }, { 5, 3, 1, 3, 5, 6, 5, 3, 4, 2, 7, 2, 4, 5, 4, 2 } },
        // Ride out
        { { nullptr, nullptr, "x.......x.......", "....x.......x.xx", nullptr, nullptr, "x..x..x.x..x..x.", nullptr, nullptr, "............x..." }, { 5, -1, -1, 5, 8, -1, -1, -1, 5, -1, 6, 5, 4, -1, 5, -1 } },
        // Empty
        { {}, {} },
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Estampie",     {} },
            { "Processional", { { pTempo, 76 }, { pInst, 6 } } },
            { "Tavern",       { { pTempo, 148 }, { pSwing, 14 }, { pInst, 0 }, { pKey, 7 }, { pMode, 3 }, { pDrone, 0 } } },
            { "Ride out",     { { pTempo, 112 }, { pInst, 5 }, { pMode, 3 } } },
            { "Empty",        { { pTempo, 120 }, { pInst, 0 }, { pDrone, 0 } } },
            // 0.5.0: songs, four patterns and a chain each (GurdyGen.h kSongs, in this order)
            { "Tavern brawl",     { {pInst,0}, {pKey,7}, {pMode,3}, {pTempo,152}, {pSwing,18}, {pDrone,0}, {pDrive,25} } },
            { "Dungeon crawl",    { {pInst,1}, {pKey,2}, {pMode,1}, {pTempo,92}, {pReverb,55}, {pSize,80} } },
            { "Boss approaches",  { {pInst,5}, {pKey,0}, {pMode,1}, {pTempo,128}, {pDrive,40}, {pKitLevel,90} } },
            { "Village morning",  { {pInst,4}, {pKey,5}, {pMode,5}, {pTempo,104}, {pSwing,10}, {pReverb,35}, {pDrone,0} } },
            { "Dragon's lair",    { {pInst,6}, {pKey,9}, {pMode,4}, {pOctave,0}, {pTempo,80}, {pReverb,70}, {pSize,90}, {pVolume,58} } },
            { "Market square",    { {pInst,2}, {pKey,2}, {pMode,3}, {pTempo,132}, {pSwing,12} } },
            { "Siege engine",     { {pInst,1}, {pKey,4}, {pMode,4}, {pTempo,110}, {pDrive,45} } },
            { "Coronation",       { {pInst,5}, {pKey,2}, {pMode,5}, {pTempo,96}, {pReverb,50} } },
            { "Funeral march",    { {pInst,7}, {pKey,0}, {pMode,4}, {pTempo,64}, {pReverb,60}, {pDrone,0}, {pVolume,105} } },
            { "Night watch",      { {pInst,4}, {pKey,4}, {pMode,0}, {pTempo,88}, {pEcho,40}, {pDrone,0} } },
            { "Goblin chase",     { {pInst,2}, {pKey,11}, {pMode,1}, {pTempo,176}, {pDrive,30} } },
            { "Elven grove",      { {pInst,7}, {pKey,9}, {pMode,2}, {pTempo,100}, {pReverb,65}, {pEcho,35}, {pDrone,0}, {pVolume,64} } },
            { "Harvest dance",    { {pInst,3}, {pKey,7}, {pMode,3}, {pTempo,140}, {pSwing,15} } },
            { "Pirate reel",      { {pInst,1}, {pKey,2}, {pMode,0}, {pTempo,160}, {pSwing,8} } },
            { "Monastery",        { {pInst,6}, {pKey,5}, {pMode,0}, {pTempo,70}, {pReverb,75}, {pSize,90}, {pDroneLvl,60}, {pVolume,58} } },
            { "War drums",        { {pInst,2}, {pKey,0}, {pMode,4}, {pTempo,120}, {pKitLevel,100}, {pDrive,35} } },
            { "Victory fanfare",  { {pInst,5}, {pKey,10}, {pMode,5}, {pTempo,120}, {pReverb,45} } },
            { "Smithy",           { {pInst,0}, {pKey,4}, {pMode,3}, {pTempo,116}, {pKitDecay,35}, {pDrone,0} } },
            { "Crusade",          { {pInst,1}, {pKey,2}, {pMode,0}, {pTempo,108}, {pDrive,25} } },
            { "Witch's hut",      { {pInst,7}, {pKey,6}, {pMode,1}, {pTempo,84}, {pEcho,50}, {pRepeats,60}, {pDrone,0} } },
            { "Caravan",          { {pInst,2}, {pKey,9}, {pMode,1}, {pTempo,98}, {pSwing,20} } },
            { "Throne room",      { {pInst,0}, {pKey,0}, {pMode,2}, {pTempo,90}, {pReverb,50}, {pConsort,45} } },
            { "Jester",           { {pInst,4}, {pKey,7}, {pMode,5}, {pTempo,168}, {pSwing,22}, {pDrone,0} } },
            { "Lullaby",          { {pInst,7}, {pKey,3}, {pMode,5}, {pTempo,72}, {pReverb,55}, {pKitLevel,50}, {pDrone,0}, {pVolume,135} } },
            { "Highland",         { {pInst,3}, {pKey,9}, {pMode,3}, {pTempo,118} } },
            { "Shrine",           { {pInst,6}, {pKey,2}, {pMode,4}, {pTempo,76}, {pReverb,70}, {pVolume,66} } },
            { "Arena",            { {pInst,5}, {pKey,4}, {pMode,1}, {pTempo,138}, {pDrive,35}, {pKitLevel,95} } },
            { "Plague cart",      { {pInst,1}, {pKey,1}, {pMode,1}, {pTempo,86}, {pDrive,30}, {pEcho,30} } },
            { "Bandit camp",      { {pInst,0}, {pKey,11}, {pMode,4}, {pTempo,124}, {pSwing,25}, {pDrone,0} } },
            { "Hall of kings",    { {pInst,2}, {pKey,7}, {pMode,0}, {pTempo,100}, {pConsort,55}, {pReverb,50} } },
            { "Skirmish",         { {pInst,2}, {pKey,2}, {pMode,4}, {pTempo,96}, {pDrive,30} } },
            { "Clockwork tower",  { {pInst,7}, {pKey,9}, {pMode,0}, {pTempo,112}, {pEcho,30}, {pDrone,0} } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        if (p >= pMacro0 && p <= pMacroLast) return "Shapes one instrument's sound. Each instrument keeps its own four, and they change notes that are already sounding.";
        switch (p)
        {
            case pInst:     return "The voice the melody pads, the pattern's melody row and MIDI notes play.";
            case pKey:      return "The key of the melody pads, the pattern and the drone.";
            case pMode:     return "The mode the melody pads and the pattern's melody row are locked to.";
            case pOctave:   return "Moves the melody pads and the pattern's melody an octave down or up.";
            case pDrone:    return "Open-fifth bourdon strings on the key's root.";
            case pDroneLvl: return "How loud the drone is.";
            case pTempo:    return "The pattern's tempo when the clock is Free run. Following the host, the host's tempo is used.";
            case pSwing:    return "Pushes every second sixteenth late.";
            case pReverb:   return "How much of the Crypt, a comb and allpass reverb.";
            case pSize:     return "How long the Crypt rings, and how dark its tail is.";
            case pEcho:     return "How much of the Well, a ping-pong dotted-eighth echo.";
            case pRepeats:  return "How long the Well's repeats last. They darken as they go.";
            case pConsort:  return "A three-voice ensemble on the melodic parts.";
            case pDrive:    return "Hearth: soft-clip drive on the whole mix.";
            case pKitPitch: return "Tunes the whole drum and foley kit.";
            case pKitDecay: return "How long the drums ring.";
            case pKitLevel: return "The level of the drums against the melody.";
            case pVolume:   return "The output level, through a soft limiter.";
            case pSync:     return "Follow host: the pattern plays while the host plays, locked to its tempo and bar. Free run: the pattern plays on its own at Tempo.";
            case pPlay:     return "Turns the pattern on or off. Following the host, it plays only while the host plays. MIDI notes and the pads play either way.";
            case pBellDamp: return "Bells only: how quickly a bell is damped when its note ends. 0 lets every bell ring out, as before.";
            case pBendRange:return "How far MIDI pitch bend moves the instrument, in semitones up and down (0: off).";
            case pWheel:    return "Which of the chosen instrument's four shape controls the MIDI mod wheel pushes towards 100 %.";
            default:        return "";
        }
    }
}
