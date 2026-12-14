#pragma once

// Masquerade parameter table, characters, presets and help.
// NPC variants: one voice actor becomes many background characters. A recorded line is rendered
// into N variant TAKES (pitch, formants, speaking rate, breath, tone, timing and pitch wobble, each
// take a bounded seeded offset of the character), or the character is applied live to the track.
// See docs/MASQUERADE.md.

#include "SkParams.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace mum
{
    constexpr int kMaxTakes = 8;   // 1.8.0: at most 8 takes (was 16)

    enum ParamIndex
    {
        // the character
        pCharacter,
        pPitch, pFormant, pRate,
        pBreath, pTone, pIntonation,
        pJitter, pDrift, pSFollow,
        // the takes
        pVariation, pSeed, pTakes,
        // the output
        pMatch, pOutput, pCeiling,
        // left alone by presets (kKeepFirst .. kKeepLast)
        pLiveTake, pMode,
        pSteady,                  // how steady the pitch marks are (also kept by presets)
        pGlide,                   // how slowly the output pitch may move (kept by presets)
        pTrack,                   // pitch tracking on / off (kept by presets)
        pSibilance, pPlosive,     // S sounds and plosive bursts, softer or sharper (kept by presets)
        pEmotion,                 // 1.6.0: how much the mood below is applied (0 = none; kept by presets)
        pEmPanic, pEmInjured, pEmTired, pEmHostile,   // the mood: Calm - Panicked, Healthy - Injured, Fresh - Exhausted, Friendly - Hostile (kept by presets)
        kNumParams
    };

    // commands (proc.sendCommand)
    enum Command { cmdStop = 0, cmdArm = 1, cmdPlaySource = 2, cmdResetLive = 3, cmdTake0 = 4 /* .. 4 + 15: play take 1..16 */ };

    inline const char* const kModeNames[] = { "Takes", "Live" };
    constexpr int kModeTakes = 0, kModeLive = 1;

    //==========================================================================
    // Characters: what the editor writes when one is picked (characterFix), and what the presets use.
    // All are RELATIVE to the actor's own voice.
    struct Character
    {
        const char* name;
        float pitch, formant, rate, breath, tone, intonation, jitter, drift, sFollow, variation;
        bool creature;   // meant to sound unnatural: the verdict does not call its pitch / formant "processed"
    };
    inline const char* const kCharacterNames[] = { "Old man", "Old woman", "Young man", "Young woman", "Child", "Guard", "Villager",
                                                   "Merchant", "Goblin", "Ogre", "Giant", "Imp", "Ghost-ish", "Robot-ish", "Custom" };
    constexpr int kNumCharacters = 15, kCharCustom = 14;
    inline const Character kCharacters[kNumCharacters] =
    {
        //  name            pitch formant rate  breath tone  inton jitter drift sFol var  creature
        { "Old man",        -1.5f,  -4.0f, 0.86f, 35.0f, -25.0f,  80.0f, 30.0f, 60.0f, 25.0f, 30.0f, false },
        { "Old woman",       1.5f,   4.0f, 0.88f, 40.0f, -15.0f, 120.0f, 30.0f, 55.0f, 25.0f, 30.0f, false },
        { "Young man",       1.0f,   3.0f, 1.08f, 10.0f,  15.0f, 100.0f, 15.0f, 10.0f, 25.0f, 30.0f, false },
        { "Young woman",     4.5f,  14.0f, 1.06f, 25.0f,  20.0f, 115.0f, 15.0f, 10.0f, 25.0f, 30.0f, false },
        { "Child",           6.5f,  22.0f, 1.12f, 15.0f,  25.0f, 125.0f, 20.0f, 15.0f, 20.0f, 35.0f, false },
        { "Guard",          -1.0f,  -6.0f, 0.96f,  5.0f,  10.0f,  70.0f, 10.0f,  5.0f, 25.0f, 25.0f, false },
        { "Villager",        0.0f,   0.0f, 1.00f, 15.0f,   0.0f, 100.0f, 20.0f, 15.0f, 25.0f, 45.0f, false },
        { "Merchant",        1.0f,   2.0f, 1.15f, 10.0f,  15.0f, 130.0f, 20.0f, 10.0f, 25.0f, 35.0f, false },
        { "Goblin",          6.0f,  22.0f, 1.20f, 25.0f,  35.0f, 130.0f, 40.0f, 30.0f, 15.0f, 50.0f, true },
        { "Ogre",           -6.0f, -22.0f, 0.82f, 20.0f, -35.0f,  70.0f, 30.0f, 20.0f, 25.0f, 35.0f, true },
        { "Giant",          -9.0f, -28.0f, 0.75f, 15.0f, -40.0f,  60.0f, 20.0f, 15.0f, 25.0f, 25.0f, true },
        { "Imp",             9.0f,  28.0f, 1.30f, 20.0f,  40.0f, 140.0f, 45.0f, 35.0f, 10.0f, 55.0f, true },
        { "Ghost-ish",      -1.0f,   6.0f, 0.90f, 85.0f, -10.0f,  60.0f, 25.0f, 70.0f, 25.0f, 30.0f, true },
        { "Robot-ish",       0.0f,  -4.0f, 1.00f,  0.0f,  10.0f,  10.0f,  0.0f,  0.0f, 25.0f, 20.0f, true },
        { "Custom",          0.0f,   0.0f, 1.00f,  0.0f,   0.0f, 100.0f,  0.0f,  0.0f, 25.0f, 30.0f, false },
    };

    // Variation ranges at Variation 100 % (each take is offset by up to this, scaled by Variation)
    constexpr float kVarPitchSt = 4.0f, kVarFormantPct = 14.0f, kVarRate = 0.18f, kVarTonePct = 45.0f, kVarBreath = 30.0f;   // 2.0.0: wider (the takes were too alike)

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("character", "Character",   kCharacterNames, kCharCustom),

        sk::cont   ("pitch",     "Pitch",       -12.0f, 12.0f, 0.1f, 0.0f, 1, "st"),
        sk::cont   ("formant",   "Formant",     -30.0f, 30.0f, 0.5f, 0.0f, 1, "%"),
        sk::cont   ("rate",      "Rate",          0.7f, 1.4f, 0.01f, 1.0f, 2, "x"),

        sk::cont   ("breath",    "Breath",        0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("tone",      "Tone",       -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("intonation","Intonation",    0.0f, 150.0f, 1.0f, 100.0f, 0, "%"),

        sk::cont   ("jitter",    "Timing Jitter", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("drift",     "Pitch Drift",   0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("sFollow",   "S Follow",      0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),

        sk::cont   ("variation", "Variation",     0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("seed",      "Seed",          1.0f, 9999.0f, 1.0f, 1.0f, 0, ""),
        sk::cont   ("takes",     "Takes",         1.0f, (float) kMaxTakes, 1.0f, 8.0f, 0, ""),

        sk::toggle ("match",     "Match Loudness", true),
        sk::cont   ("output",    "Output",       -12.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",   "Ceiling",      -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),

        sk::cont   ("liveTake",  "Live Take",     0.0f, (float) kMaxTakes, 1.0f, 0.0f, 0, ""),
        sk::choice ("mode",      "Mode",          kModeNames, kModeTakes),
        sk::cont   ("steady",    "Pitch Steadiness", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("glide",     "Glide",         0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::toggle ("track",     "Pitch Tracking", true),
        sk::cont   ("sibilance", "Sibilance",   -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("plosive",   "Plosives",    -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("emotion",   "Mood Intensity", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),   // 1.8.0: default 100 (was 0, which made the four sliders do nothing until it was raised)
        sk::cont   ("emPanic",   "Calm - Panicked",   -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("emInjured", "Healthy - Injured", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("emTired",   "Fresh - Exhausted", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("emHostile", "Friendly - Hostile", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
    };

    // The parameter values a character writes (editor: one undo step).
    struct FixTarget { int param; float value; };
    constexpr int kCharacterFixCount = 11;
    inline int characterFix (int c, FixTarget* out)
    {
        c = std::clamp (c, 0, kNumCharacters - 1);
        const Character& k = kCharacters[c];
        int n = 0;
        out[n++] = { pCharacter, (float) c };
        if (c == kCharCustom) return n;
        out[n++] = { pPitch, k.pitch };       out[n++] = { pFormant, k.formant }; out[n++] = { pRate, k.rate };
        out[n++] = { pBreath, k.breath };     out[n++] = { pTone, k.tone };       out[n++] = { pIntonation, k.intonation };
        out[n++] = { pJitter, k.jitter };     out[n++] = { pDrift, k.drift };     out[n++] = { pSFollow, k.sFollow };
        out[n++] = { pVariation, k.variation };
        return n;
    }

    // a preset from a character, with a few overrides
    inline sk::Preset charPreset (const char* name, int c, std::vector<std::pair<int, float>> extra = {})
    {
        FixTarget f[kCharacterFixCount];
        const int n = characterFix (c, f);
        sk::Preset p { name, {} };
        for (int i = 0; i < n; ++i) p.values.push_back ({ f[i].param, f[i].value });
        for (auto& e : extra)
        {
            bool done = false;
            for (auto& v : p.values) if (v.first == e.first) { v.second = e.second; done = true; }
            if (! done) p.values.push_back (e);
        }
        return p;
    }

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Masquerade",              {} },
            charPreset ("Old Man",            0, { { pEmTired, 30 }, { pEmotion, 70 }, { pSteady, 60 }, { pSibilance, -15 }, { pPlosive, -10 } }),
            charPreset ("Old Woman",          1, { { pEmTired, 20 }, { pEmotion, 60 }, { pSteady, 55 }, { pSibilance, -10 } }),
            charPreset ("Young Man",          2, { { pSteady, 45 }, { pPlosive, 5 } }),
            charPreset ("Young Woman",        3, { { pSteady, 45 }, { pSibilance, 10 } }),
            charPreset ("Child",              4, { { pEmPanic, 15 }, { pEmotion, 50 }, { pGlide, 10 }, { pSibilance, 15 }, { pPlosive, -15 } }),
            charPreset ("Town Guard",         5, { { pEmHostile, 25 }, { pEmotion, 60 }, { pPlosive, 15 }, { pSibilance, -10 } }),
            charPreset ("Villager",           6, { { pEmTired, 15 }, { pEmotion, 50 }, { pSteady, 50 } }),
            charPreset ("Merchant Patter",    7, { { pEmPanic, -10 }, { pEmotion, 50 }, { pSibilance, 5 }, { pGlide, 10 } }),
            charPreset ("Goblin",             8, { { pEmHostile, 35 }, { pEmotion, 70 }, { pGlide, 15 }, { pSibilance, 10 }, { pPlosive, 10 } }),
            charPreset ("Ogre",               9, { { pEmHostile, 55 }, { pEmTired, 20 }, { pEmotion, 80 }, { pSteady, 65 }, { pPlosive, -20 }, { pSibilance, -25 } }),
            charPreset ("Giant",             10, { { pEmTired, 25 }, { pEmotion, 60 }, { pSteady, 75 }, { pGlide, 30 }, { pPlosive, -30 }, { pSibilance, -25 } }),
            charPreset ("Imp",               11, { { pEmPanic, 25 }, { pEmHostile, 15 }, { pEmotion, 70 }, { pGlide, 10 }, { pSibilance, 20 } }),
            charPreset ("Ghost-ish",         12, { { pEmInjured, 30 }, { pEmotion, 70 }, { pGlide, 40 }, { pSteady, 70 }, { pSibilance, -20 }, { pPlosive, -25 } }),
            charPreset ("Robot-ish",         13, { { pTrack, 0 }, { pSteady, 80 }, { pGlide, 0 }, { pSibilance, 10 } }),
            charPreset ("Tavern Walla 8",     6, { { pTakes, 8 },  { pVariation, 80 }, { pRate, 1.04f }, { pJitter, 35 }, { pSeed, 8 }, { pSteady, 40 }, { pPlosive, -10 } }),
            charPreset ("Tavern Walla Wide",  6, { { pTakes, 8 }, { pVariation, 90 }, { pRate, 1.04f }, { pJitter, 40 }, { pSeed, 16 }, { pSteady, 40 }, { pPlosive, -10 } }),
            charPreset ("Guards Shout",       5, { { pTakes, 6 },  { pVariation, 55 }, { pTone, 25 }, { pRate, 1.0f }, { pJitter, 25 }, { pSeed, 6 }, { pEmHostile, 20 }, { pEmotion, 50 }, { pPlosive, 10 } }),
            charPreset ("Village Gossip",     1, { { pTakes, 8 },  { pVariation, 70 }, { pRate, 1.1f }, { pIntonation, 130 }, { pSeed, 21 }, { pSibilance, 8 }, { pSteady, 45 } }),
            charPreset ("Goblin Horde",       8, { { pTakes, 8 }, { pVariation, 85 }, { pSeed, 66 }, { pEmHostile, 40 }, { pEmotion, 70 }, { pGlide, 15 } }),
            charPreset ("Ogre Grumbles",      9, { { pTakes, 6 },  { pVariation, 50 }, { pRate, 0.78f }, { pSeed, 3 }, { pEmHostile, 40 }, { pEmTired, 20 }, { pEmotion, 70 }, { pPlosive, -25 } }),
            charPreset ("Market Crowd",       7, { { pTakes, 8 }, { pVariation, 90 }, { pPitch, 0.0f }, { pFormant, 0.0f }, { pSeed, 12 }, { pSteady, 40 }, { pPlosive, -10 }, { pEmPanic, 10 }, { pEmotion, 40 } }),
            charPreset ("Soldiers March",     5, { { pTakes, 8 },  { pVariation, 45 }, { pIntonation, 60 }, { pJitter, 20 }, { pSeed, 44 }, { pEmHostile, 15 }, { pEmotion, 40 }, { pPlosive, 10 } }),
            charPreset ("Ghostly Chorus",    12, { { pTakes, 8 },  { pVariation, 60 }, { pSeed, 13 }, { pEmInjured, 25 }, { pEmotion, 60 }, { pGlide, 35 }, { pSibilance, -15 } }),
            charPreset ("Children Playing",   4, { { pTakes, 8 },  { pVariation, 70 }, { pSeed, 7 }, { pEmPanic, 20 }, { pEmotion, 40 }, { pSibilance, 10 } }),
            { "Doubles (Subtle)",    { { pVariation, 25 }, { pTakes, 4 }, { pJitter, 20 }, { pDrift, 15 } } },
            { "Same Voice, New Take",{ { pVariation, 15 }, { pTakes, 8 }, { pJitter, 15 }, { pDrift, 10 }, { pBreath, 5 } } },
            charPreset ("Panicked Villager",  6, { { pEmPanic, 75 }, { pEmotion, 80 }, { pSibilance, 20 }, { pPlosive, -20 }, { pSteady, 60 }, { pTakes, 4 }, { pSeed, 31 } }),
            charPreset ("Wounded Guard",      5, { { pEmInjured, 70 }, { pEmTired, 30 }, { pEmotion, 90 }, { pBreath, 25 }, { pGlide, 30 }, { pTakes, 4 }, { pSeed, 52 } }),
            charPreset ("Exhausted Merchant", 7, { { pEmTired, 80 }, { pEmotion, 85 }, { pSteady, 70 }, { pGlide, 20 }, { pSibilance, -25 }, { pTakes, 4 }, { pSeed, 17 } }),
            charPreset ("Hostile Ogre Boss",  9, { { pEmHostile, 85 }, { pEmotion, 100 }, { pPlosive, 30 }, { pSibilance, -30 }, { pTakes, 4 }, { pSeed, 90 } }),
            charPreset ("Smooth Live Voice",  3, { { pMode, 1 }, { pLiveTake, 0 }, { pSteady, 80 }, { pGlide, 35 }, { pTrack, 1 }, { pSibilance, -15 }, { pPlosive, -25 }, { pMatch, 1 } }),
            charPreset ("Steady Giant Live",  10, { { pMode, 1 }, { pSteady, 75 }, { pGlide, 50 }, { pTrack, 0 }, { pPlosive, -35 }, { pOutput, -1 } }),
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pCharacter: return "Who your voice becomes. Picking one sets Pitch, Formant, Rate, Breath, Tone, Intonation, Jitter, Drift, S Follow and Variation; every change is relative to your own voice. Meant for background and minor characters, barks, crowds and monsters, not hero close-ups.";
            case pPitch: return "Moves the pitch of the voice, keeping its vowels (formants) where they are. About 4 semitones either way stays believable; further sounds processed or like a creature.";
            case pFormant: return "Moves the vocal tract without moving the pitch: down for a bigger, darker throat, up for a smaller one. About 15 % either way stays human.";
            case pRate: return "Speaking rate: 0.7x is slower, 1.4x faster. Pitch stays. Vowels stretch more than consonants, the way people talk. Takes only (live insert keeps the timing).";
            case pBreath: return "Adds breath (shaped noise) in the voiced sounds and softens the upper harmonics: older, tired, whispery.";
            case pTone: return "Tilts the tone: down is darker and duller, up is brighter and thinner.";
            case pIntonation: return "How much of the speech melody is kept: 100 % as spoken, 0 % monotone (robotic), 150 % more sing-song.";
            case pJitter: return "Small, bounded timing wobble (at most 12 ms), different in every take, so takes do not line up.";
            case pDrift: return "A slow, small pitch wander (at most 25 cents), different in every take: shaky, older, less perfect.";
            case pSFollow: return "How far the S and T sounds follow the formant shift. They are never pitch-shifted; 0 % leaves them exactly as recorded, 100 % moves them with the formants.";
            case pVariation: return "How different the takes are from each other: each take gets its own pitch, formant, rate, tone and breath offset, up to 2 st, 8 %, 10 %, 25 % and 15 at 100 %.";
            case pSeed: return "Which set of takes you get. The same seed always gives the same takes, bit for bit.";
            case pTakes: return "How many variant takes to render (1 to 16).";
            case pMatch: return "Keeps the speech loudness of every take (and of the live output) the same as your line.";
            case pOutput: return "Output level, before the ceiling.";
            case pCeiling: return "A look-ahead limiter at the end: the output never goes above this.";
            case pEmotion: return "How much of the mood below is applied to the voice (0 = none, the voice is as it was; 100 by default, so the four sliders work at once). The mood moves the pitch, speed, breath, tone, melody and wobble together the way a feeling does, and adds a tremor and an unevenness of the voice's own pitch. Try Panicked with Intensity 70 on a calm line.";
            case pEmPanic: return "Calm to Panicked: panicked is higher, faster, breathier and shakier, with a tremor in the pitch; calm is a little slower and steadier.";
            case pEmInjured: return "Healthy to Injured: injured is slower and lower, breathy, duller, with a trembling, uneven pitch.";
            case pEmTired: return "Fresh to Exhausted: exhausted is slower, lower, breathy and flat (less speech melody), a little duller.";
            case pEmHostile: return "Friendly to Hostile: hostile is lower, darker in the throat, harder (less breath), flatter and a little rough; friendly is lighter and more melodic.";
            case pLiveTake: return "Which take the live insert plays the character of: 0 is the character itself, 1 to 16 a take's offsets.";
            case pSteady: return "How steadily the voice's pitch is followed. 0 follows every flicker of the pitch detector (the old behaviour, which can warble); higher smooths how fast the pitch marks may change, 100 is rock steady (the melody still moves, just slowly). If a voice sounds wobbly or warbly, turn this up.";
            case pGlide: return "Slows down how fast the pitch of the output can move. 0 follows the voice exactly (every quick jump in the pitch is heard); higher rounds off sudden pitch changes into glides, from about 20 ms at 10 % to almost half a second at 100 %. Turn it up when the pitch jumps unnaturally fast.";
            case pTrack: return "Pitch tracking on or off. Off ignores the quick pitch movements altogether: the output pitch follows only the slow average of the voice (about a second), so there is no fast tracking left to sound wrong. Intonation and Drift still work on top; the voice sounds flatter.";
            case pSibilance: return "The S, SH and F sounds, softer (down to -30 dB, nearly gone) or sharper (up to +6 dB). Below 0 is a de-esser; 0 leaves them as recorded.";
            case pPlosive: return "The plosive bursts of P, T, K and B, softer (down to -12 dB) or harder (up to +6 dB). Below 0 takes the pop out; 0 leaves them as recorded.";
            case pMode: return "Takes: the plugin plays the takes you audition (the track is only used to record a line). Live: the character is applied to the track as it plays (latency about 56 ms, reported to the host); takes you audition play on top.";
            default: return "";
        }
    }
}
