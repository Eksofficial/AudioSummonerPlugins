#pragma once

// Exorcist parameter table, voice types, presets and help.
// Six cards (I THE HUM .. VI THE VOICE) plus the plate (Voice type, Listen) and the gear (Output, Harmonics).

#include "SkParams.h"

namespace exo
{
    enum ParamIndex
    {
        // I THE HUM
        pHumDepth, pHumMains, pHumHarmonics,
        // II THE HISS
        pHissReduce, pHissFloor, pKeepAir,
        // III THE BREATH
        pBreathReduce, pBreathNatural, pMouthClicks,
        // IV THE TEETH
        pDeEss, pDePlosive,
        // V THE ROOM
        pRoomReduce, pRoomMode,
        // VI THE VOICE
        pEvenOut, pCeiling,
        // the plate and the gear
        pVoiceType, pListen, pOutput,
        pStrength,                      // how hard every remover works (2.0.0)
        kNumParams
    };

    inline const char* const kMainsNames[] = { "Auto", "50 Hz", "60 Hz" };
    inline const char* const kRoomModeNames[] = { "Tail", "Early" };
    inline const char* const kVoiceNames[] = { "Warm male", "Bright female", "Child", "Whisper", "Creature", "SFX hits", "SFX beds" };
    constexpr int kNumVoiceTypes = 7;

    // A voice type sets the detectors and bands (not a parameter value of its own).
    struct VoiceType
    {
        const char* name;
        double essHz;        // de-ess centre (band = centre / 1.7 .. centre * 1.7)
        double essThrDb;     // harsh when the S band is this far above the speech level
        double essMul;       // 0 = no de-ess
        double plosHz;       // de-plosive band top (pop band 20 Hz .. this)
        double plosThrDb;    // extra margin a pop must clear
        double breathLo, breathHi;  // breath band
        double breathRelDb;  // a breath is at least this far below the speech level
        bool   breathOn;     // false: breaths are neither found nor removed
        double humBwHz;      // notch bandwidth at the fundamental (wider at higher harmonics)
        double nrBeta;       // over-subtraction
        double nrAlpha;      // decision-directed smoothing (higher = calmer, slower)
        double nrMul;        // scales the reduction (careful voices < 1)
        double clickK;       // click: HF peak this many times the local level
        double voicedThr;    // pitch strength above which a frame is voiced
        double airHz;        // Keep air starts here
    };
    inline const VoiceType kVoiceTypes[kNumVoiceTypes] =
    {
        { "Warm male",     5500.0, -6.0, 1.0, 100.0, 0.0, 250.0, 3000.0,  -6.0, true,  2.5, 1.5, 0.980, 1.00, 10.0, 0.50, 8000.0 },
        { "Bright female", 7000.0, -4.0, 1.0, 150.0, 0.0, 350.0, 4000.0,  -6.0, true,  3.0, 1.5, 0.980, 1.00, 10.0, 0.50, 9000.0 },
        { "Child",         8000.0, -3.0, 1.0, 180.0, 1.0, 400.0, 4500.0,  -6.0, true,  3.5, 1.4, 0.980, 1.00, 11.0, 0.50, 10000.0 },
        { "Whisper",       6000.0, -8.0, 1.0, 120.0, 0.0, 300.0, 4000.0,  -9.0, false, 3.0, 1.0, 0.985, 0.70, 12.0, 0.50, 8000.0 },
        { "Creature",      4500.0, 99.0, 0.0,  80.0, 4.0, 200.0, 2500.0, -14.0, true,  3.0, 1.3, 0.980, 1.00, 16.0, 0.35, 7000.0 },
        // SFX (2.0.0): nothing speaks, so no de-ess and no breaths; the pop band is a rumble guard (high margin, so a boom is kept).
        // Hits: foley, impacts, doors, shots: clicks need a very large spike (the hit itself is one), the noise reduction is a little careful.
        { "SFX hits",      6000.0, 99.0, 0.0,  50.0, 9.0, 300.0, 4000.0, -14.0, false, 3.0, 1.4, 0.975, 0.85, 26.0, 0.50, 12000.0 },
        // Beds: wind, rooms, engines, crowds, a field recording: reduction as strong as it goes, crackle and ticks are found easily.
        { "SFX beds",      6000.0, 99.0, 0.0,  50.0, 9.0, 300.0, 4000.0, -14.0, false, 3.0, 1.6, 0.985, 1.25, 12.0, 0.50, 14000.0 },
    };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont   ("humDepth",     "Hum Depth",       0.0f, 100.0f, 1.0f, 80.0f, 0, "%"),
        sk::choice ("humMains",     "Hum Mains",       kMainsNames, 0),
        sk::cont   ("humHarmonics", "Hum Harmonics",   1.0f, 8.0f, 1.0f, 8.0f, 0, ""),

        sk::cont   ("hissReduce",   "Hiss Reduce",     0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("hissFloor",    "Floor",           0.0f, 40.0f, 0.5f, 15.0f, 1, "dB"),
        sk::cont   ("keepAir",      "Keep Air",        0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),

        sk::cont   ("breathReduce", "Breath Reduce",   0.0f, 30.0f, 0.5f, 18.0f, 1, "dB"),
        sk::toggle ("breathNatural","Natural",         true),
        sk::cont   ("mouthClicks",  "Mouth Clicks",    0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),

        sk::cont   ("deEss",        "De-ess",          0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont   ("dePlosive",    "De-plosive",      0.0f, 100.0f, 1.0f, 75.0f, 0, "%"),

        sk::cont   ("roomReduce",   "Room Reduce",     0.0f, 100.0f, 1.0f, 20.0f, 0, "%"),
        sk::choice ("roomMode",     "Tail / Early",    kRoomModeNames, 0),

        sk::cont   ("evenOut",      "Level Even-out",  0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("ceiling",      "Ceiling",         -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),

        sk::choice ("voiceType",    "Voice Type",      kVoiceNames, 0),
        sk::toggle ("listen",       "Listen: What I Removed", false),
        sk::cont   ("output",       "Output",          -12.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("strength",     "Strength",        50.0f, 200.0f, 1.0f, 140.0f, 0, "%", 100.0f),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Exorcist",            {} },
            { "Just Listen",         { { pHumDepth, 0 }, { pHissReduce, 0 }, { pBreathReduce, 0 }, { pMouthClicks, 0 }, { pDeEss, 0 }, { pDePlosive, 0 }, { pRoomReduce, 0 }, { pKeepAir, 100 }, { pBreathNatural, 1 }, { pStrength, 100 } } },
            { "Clean Take",          { { pHissReduce, 30 }, { pHissFloor, 10 }, { pBreathReduce, 6 }, { pMouthClicks, 40 }, { pDeEss, 25 }, { pDePlosive, 40 }, { pRoomReduce, 0 }, { pKeepAir, 40 }, { pBreathNatural, 1 }, { pHumDepth, 40 }, { pVoiceType, 0 }, { pCeiling, -1 } } },
            { "Gentle Touch",        { { pHumDepth, 60 }, { pHissReduce, 25 }, { pHissFloor, 8 }, { pBreathReduce, 5 }, { pDeEss, 20 }, { pDePlosive, 30 }, { pRoomReduce, 0 }, { pKeepAir, 50 }, { pBreathNatural, 1 }, { pHumMains, 0 }, { pMouthClicks, 25 }, { pStrength, 100 } } },
            { "Noisy Room Fix",      { { pHissReduce, 75 }, { pHissFloor, 24 }, { pKeepAir, 20 }, { pRoomReduce, 50 }, { pHumDepth, 50 }, { pDeEss, 50 }, { pDePlosive, 50 }, { pRoomMode, 0 }, { pBreathReduce, 12 }, { pStrength, 150 } } },
            { "Mic Hum Fix",         { { pHumDepth, 100 }, { pHumHarmonics, 8 }, { pHissReduce, 30 }, { pHumMains, 0 }, { pKeepAir, 40 }, { pRoomReduce, 0 }, { pStrength, 140 } } },
            { "Hum 50 Hz (Europe)",  { { pHumDepth, 100 }, { pHumMains, 1 }, { pHumHarmonics, 8 }, { pHissReduce, 20 }, { pKeepAir, 40 } } },
            { "Hum 60 Hz (Americas)",{ { pHumDepth, 100 }, { pHumMains, 2 }, { pHumHarmonics, 8 }, { pHissReduce, 20 }, { pKeepAir, 40 } } },
            { "Sibilant Voice",      { { pVoiceType, 1 }, { pDeEss, 75 }, { pKeepAir, 35 }, { pHissReduce, 30 }, { pBreathNatural, 1 }, { pMouthClicks, 40 } } },
            { "Breathy Whisper",     { { pVoiceType, 3 }, { pBreathReduce, 0 }, { pHissReduce, 35 }, { pHissFloor, 10 }, { pKeepAir, 60 }, { pDeEss, 20 }, { pDePlosive, 30 }, { pHumDepth, 40 }, { pBreathNatural, 1 }, { pMouthClicks, 30 }, { pRoomReduce, 10 }, { pStrength, 100 } } },
            { "Creature Mutter",     { { pVoiceType, 4 }, { pHissReduce, 40 }, { pDeEss, 0 }, { pMouthClicks, 20 }, { pDePlosive, 30 }, { pBreathReduce, 4 }, { pKeepAir, 50 }, { pHumDepth, 40 }, { pRoomReduce, 15 }, { pBreathNatural, 1 } } },
            { "Phone Line",          { { pHumDepth, 100 }, { pHissReduce, 85 }, { pHissFloor, 30 }, { pKeepAir, 0 }, { pRoomReduce, 40 }, { pEvenOut, 50 }, { pHumMains, 0 }, { pHumHarmonics, 8 }, { pMouthClicks, 20 }, { pDeEss, 30 }, { pBreathNatural, 0 } } },
            { "Narrator",            { { pHissReduce, 45 }, { pBreathReduce, 14 }, { pMouthClicks, 60 }, { pDeEss, 45 }, { pDePlosive, 60 }, { pRoomReduce, 10 }, { pEvenOut, 40 }, { pKeepAir, 45 }, { pVoiceType, 0 }, { pHumDepth, 50 }, { pBreathNatural, 1 }, { pCeiling, -1 } } },
            { "Game Barks",          { { pBreathReduce, 18 }, { pBreathNatural, 0 }, { pMouthClicks, 70 }, { pDeEss, 50 }, { pEvenOut, 60 }, { pKeepAir, 30 }, { pHissReduce, 40 }, { pHumDepth, 50 }, { pRoomReduce, 30 }, { pDePlosive, 60 }, { pRoomMode, 0 }, { pCeiling, -1.5f } } },
            { "Lip Smack Remover",   { { pMouthClicks, 90 }, { pKeepAir, 50 }, { pHissReduce, 10 }, { pDeEss, 20 }, { pBreathNatural, 1 } } },
            { "Pop Shield",          { { pDePlosive, 90 }, { pKeepAir, 40 }, { pMouthClicks, 20 }, { pBreathReduce, 12 }, { pBreathNatural, 1 } } },
            { "Dry the Room",        { { pRoomReduce, 70 }, { pRoomMode, 0 }, { pKeepAir, 35 }, { pHissReduce, 30 }, { pHumDepth, 50 }, { pBreathNatural, 1 }, { pCeiling, -1.5f } } },
            { "Early Reflections",   { { pRoomReduce, 50 }, { pRoomMode, 1 }, { pKeepAir, 35 }, { pHissReduce, 20 }, { pBreathNatural, 1 }, { pCeiling, -1.5f } } },
            { "Warm Male VO",        { { pVoiceType, 0 }, { pDeEss, 35 }, { pDePlosive, 65 }, { pBreathReduce, 12 }, { pKeepAir, 35 }, { pMouthClicks, 40 }, { pRoomReduce, 10 }, { pHissReduce, 35 }, { pEvenOut, 15 } } },
            { "Bright Female VO",    { { pVoiceType, 1 }, { pDeEss, 55 }, { pBreathReduce, 12 }, { pHissReduce, 50 }, { pKeepAir, 40 }, { pMouthClicks, 45 }, { pRoomReduce, 10 }, { pDePlosive, 60 }, { pEvenOut, 15 } } },
            { "Child Actor",         { { pVoiceType, 2 }, { pDeEss, 50 }, { pBreathReduce, 8 }, { pKeepAir, 40 }, { pHissReduce, 35 }, { pMouthClicks, 30 }, { pRoomReduce, 10 }, { pDePlosive, 50 } } },
            { "Field ADR",           { { pHumDepth, 90 }, { pHissReduce, 70 }, { pHissFloor, 22 }, { pMouthClicks, 60 }, { pRoomReduce, 40 }, { pEvenOut, 30 }, { pHumMains, 0 }, { pKeepAir, 25 }, { pDeEss, 50 }, { pDePlosive, 60 }, { pBreathReduce, 14 }, { pRoomMode, 0 }, { pStrength, 150 } } },
            { "SFX: Clean Hit",         { { pVoiceType, 5 }, { pHissReduce, 70 }, { pHissFloor, 20 }, { pMouthClicks, 30 }, { pRoomReduce, 30 }, { pDePlosive, 0 }, { pHumDepth, 60 }, { pKeepAir, 60 }, { pBreathReduce, 0 }, { pDeEss, 0 }, { pBreathNatural, 1 }, { pRoomMode, 1 }, { pCeiling, -1 } } },
            { "SFX: Field Recording",   { { pVoiceType, 6 }, { pHumDepth, 100 }, { pHissReduce, 90 }, { pHissFloor, 30 }, { pMouthClicks, 70 }, { pRoomReduce, 50 }, { pDePlosive, 40 }, { pHumMains, 0 }, { pHumHarmonics, 8 }, { pKeepAir, 40 }, { pBreathReduce, 0 }, { pDeEss, 0 }, { pRoomMode, 0 }, { pStrength, 150 } } },
            { "SFX: Dry The Room",      { { pVoiceType, 5 }, { pRoomReduce, 90 }, { pHissReduce, 50 }, { pDePlosive, 0 }, { pHumDepth, 50 }, { pKeepAir, 50 }, { pHissFloor, 15 }, { pBreathReduce, 0 }, { pDeEss, 0 }, { pRoomMode, 0 }, { pCeiling, -1 } } },
            { "Full Exorcism",       { { pHumDepth, 100 }, { pHissReduce, 80 }, { pHissFloor, 30 }, { pBreathReduce, 24 }, { pBreathNatural, 0 }, { pMouthClicks, 80 }, { pDeEss, 80 }, { pDePlosive, 85 }, { pRoomReduce, 60 }, { pEvenOut, 50 }, { pKeepAir, 10 }, { pHumMains, 0 }, { pHumHarmonics, 8 }, { pRoomMode, 0 }, { pStrength, 180 }, { pCeiling, -1.5f } } },
            // 2.1: presets that use Strength, Output and Ceiling (Listen stays off)
            { "Strong Hiss And Room",   { { pHissReduce, 85 }, { pHissFloor, 28 }, { pKeepAir, 15 }, { pRoomReduce, 65 }, { pStrength, 180 }, { pDeEss, 30 }, { pOutput, 2 }, { pCeiling, -1.5f }, { pHumDepth, 60 }, { pMouthClicks, 50 }, { pDePlosive, 60 }, { pBreathReduce, 12 }, { pRoomMode, 0 } } },
            { "Light Hum And Clicks",   { { pHumDepth, 70 }, { pMouthClicks, 60 }, { pBreathReduce, 4 }, { pDePlosive, 35 }, { pStrength, 90 }, { pCeiling, -1 }, { pHissReduce, 20 }, { pKeepAir, 45 }, { pDeEss, 30 }, { pRoomReduce, 10 }, { pBreathNatural, 1 }, { pHumMains, 0 } } },
            { "Podcast Booth, Loud",    { { pHissReduce, 40 }, { pHissFloor, 12 }, { pBreathReduce, 8 }, { pDeEss, 35 }, { pDePlosive, 45 }, { pStrength, 140 }, { pOutput, 3 }, { pCeiling, -2 }, { pHumDepth, 50 }, { pKeepAir, 35 }, { pMouthClicks, 50 }, { pRoomReduce, 25 }, { pEvenOut, 25 }, { pBreathNatural, 1 }, { pVoiceType, 0 } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pHumDepth: return "How deep the hum notches go (100% is about 48 dB). The notches only sit on the mains hum Exorcist has found (or on every harmonic when Mains is set by hand), are a few Hz wide and do not touch the voice's low end. 0 is off.";
            case pHumMains: return "Auto finds 50 or 60 Hz hum by itself and follows its drift. 50 Hz or 60 Hz forces the notches onto that mains and every harmonic up to Harmonics.";
            case pHumHarmonics: return "How many harmonics of the hum may be notched (1 = the fundamental only, 8 = up to 400 or 480 Hz).";
            case pHissReduce: return "Spectral noise reduction. Exorcist keeps learning the noise from the quietest parts of the take and takes it away under the voice. 0 is off.";
            case pHissFloor: return "The most the noise reduction may take away. Lower keeps more of the room tone and never sounds underwater.";
            case pKeepAir: return "Leaves part of the noise above about 8 kHz (the voice's air) untouched, so the top does not go dull.";
            case pBreathReduce: return "How much quieter breaths between phrases become. Voiced speech is never touched. 0 is off.";
            case pBreathNatural: return "Keeps a soft trace of every breath (it never drops below about 36 dB under the voice) and fades more slowly, so the read still breathes.";
            case pMouthClicks: return "Finds mouth clicks, lip smacks and digital ticks (short bright spikes) and rebuilds the few milliseconds under each from the sound around it. Higher catches softer clicks. 0 is off.";
            case pDeEss: return "Turns down harsh S and SH sounds only when they jump out above the voice (the band follows the Voice type). 100% brings every S down to the threshold.";
            case pDePlosive: return "Ducks the low thump (below 100 to 180 Hz) of P and B pops, only while a pop lasts.";
            case pRoomReduce: return "Gently takes away the room's reverb in the gaps after words, from the decay Exorcist measures. Dry recordings are left alone. 0 is off.";
            case pRoomMode: return "Tail: only the late reverb (from about 50 ms after each sound). Early: also the early reflections (from about 16 ms), a little more boxy-room removal.";
            case pEvenOut: return "Slowly evens out loud and quiet lines so the read sits at one level (up to 9 dB either way). It only moves while someone speaks, so the noise never pumps up in pauses. 0 is off.";
            case pCeiling: return "A look-ahead limiter at the end: the output never goes above this.";
            case pVoiceType: return "Who is speaking: sets the de-ess band, the breath and pop bands, the hum notch width and how careful the noise reduction is. Whisper never removes breaths (a whisper is breath). Creature relaxes every detector and does no de-essing. SFX hits (impacts, foley, doors, shots) and SFX beds (wind, rooms, engines, field recordings) clean any sound that is not a voice: no de-essing, no breaths, a rumble guard instead of the pop band, and clicks found with a much higher bar on hits.";
            case pListen: return "Plays only what Exorcist takes away (the input minus the output, time-aligned), to check nothing of the voice is being removed.";
            case pStrength: return "How hard every remover works. 100% is the old setting; 140% (the default) takes noise, hum, breaths, clicks and room further; 200% is a heavy clean-up. It scales the dials above: the floor and the breath depth in dB, the hum notches, the amounts of de-ess, pops, clicks and room.";
            case pOutput: return "Output level, before the ceiling.";
            default: return "";
        }
    }
}
