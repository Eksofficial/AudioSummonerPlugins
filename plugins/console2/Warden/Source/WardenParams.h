#pragma once

// Warden parameter table and presets: a gate / expander, a de-esser and a look-ahead true-peak limiter in one chain.

#include "SkParams.h"
#include <vector>

namespace wdn
{
    inline const char* const kGateNames[3]  = { "Off", "Gate", "Expander" };
    inline const char* const kDeNames[4]    = { "Off", "Split Band", "Wide Band", "Clicks" };
    inline const char* const kCharNames[3]  = { "Clean", "Soft", "Warm" };

    enum ParamIndex
    {
        pGMode, pGThr, pGRange, pGRatio, pGAtk, pGHold, pGRel, pGHyst,
        pDMode, pDFreq, pDWidth, pDThr, pDRatio, pDRange, pDAtk, pDRel, pDListen, pDFind,
        pLOn, pInput, pCeiling, pLRel, pLAuto, pLChar, pLink,
        pGScHP, pGScLP, pClick, pDynLfe, pSafe,                       // page 2
        kNumParams
    };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("gmode",  "Gate Mode",      kGateNames, 0),
        sk::cont   ("gthr",   "Gate Threshold", -90.0f, 0.0f, 0.1f, -50.0f, 1, "dB"),
        sk::cont   ("grange", "Gate Range",     0.0f, 80.0f, 0.5f, 40.0f, 1, "dB"),
        sk::cont   ("gratio", "Expander Ratio", 1.1f, 10.0f, 0.1f, 2.5f, 1, ":1", 3.0f),
        sk::cont   ("gatk",   "Gate Attack",    0.05f, 50.0f, 0.05f, 0.5f, 2, "ms", 2.0f),
        sk::cont   ("ghold",  "Gate Hold",      0.0f, 500.0f, 1.0f, 40.0f, 0, "ms", 80.0f),
        sk::cont   ("grel",   "Gate Release",   5.0f, 2000.0f, 1.0f, 120.0f, 0, "ms", 200.0f),
        sk::cont   ("ghyst",  "Gate Hysteresis", 0.0f, 12.0f, 0.1f, 4.0f, 1, "dB"),
        sk::choice ("dmode",  "De-esser Mode",  kDeNames, 0),
        sk::cont   ("dfreq",  "De-esser Frequency", 2000.0f, 14000.0f, 10.0f, 6500.0f, 0, "Hz", 6000.0f),
        sk::cont   ("dwidth", "De-esser Width", 0.5f, 4.0f, 0.05f, 1.5f, 2, "oct"),
        sk::cont   ("dthr",   "De-esser Threshold", -60.0f, 0.0f, 0.1f, -30.0f, 1, "dB"),
        sk::cont   ("dratio", "De-esser Ratio", 1.5f, 20.0f, 0.1f, 4.0f, 1, ":1", 4.0f),
        sk::cont   ("drange", "De-esser Range", 0.0f, 24.0f, 0.5f, 10.0f, 1, "dB"),
        sk::cont   ("datk",   "De-esser Attack", 0.05f, 10.0f, 0.05f, 0.5f, 2, "ms", 1.0f),
        sk::cont   ("drel",   "De-esser Release", 5.0f, 200.0f, 1.0f, 40.0f, 0, "ms", 40.0f),
        sk::toggle ("dlisten", "Listen to the De-esser", false),
        sk::toggle ("dfind",  "Find the Sibilance", false),
        sk::toggle ("lon",    "Limiter",        true),
        sk::cont   ("input",  "Input",          -12.0f, 24.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling", "Ceiling",       -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::cont   ("lrel",   "Limiter Release", 1.0f, 1000.0f, 1.0f, 100.0f, 0, "ms", 100.0f),
        sk::toggle ("lauto",  "Auto Release",   true),
        sk::choice ("lchar",  "Limiter Character", kCharNames, 0),
        sk::cont   ("link",   "Link",           0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("gschp",  "Gate Sidechain High-pass", 20.0f, 2000.0f, 1.0f, 80.0f, 0, "Hz", 300.0f),
        sk::cont   ("gsclp",  "Gate Sidechain Low-pass", 1000.0f, 20000.0f, 1.0f, 20000.0f, 0, "Hz", 6000.0f),
        sk::cont   ("click",  "Click Sensitivity", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::toggle ("dynlfe", "Gate and De-ess the LFE", false),
        sk::toggle ("safe",   "Safe Export",    false),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init",                  { } },
            { "Safe Export",           { { pLOn, 1 }, { pCeiling, -1 }, { pSafe, 1 }, { pLAuto, 1 }, { pLChar, 0 }, { pLRel, 120 }, { pLink, 100 } } },
            { "Loud and Clean",        { { pInput, 6 }, { pCeiling, -1 }, { pLRel, 120 }, { pLAuto, 1 }, { pLChar, 1 }, { pLink, 100 } } },
            { "Warm Loud",             { { pInput, 5 }, { pCeiling, -1 }, { pLRel, 180 }, { pLAuto, 1 }, { pLChar, 2 }, { pLink, 100 } } },
            { "Footsteps, Clean Room", { { pGMode, 1 }, { pGThr, -42 }, { pGRange, 30 }, { pGAtk, 0.3f }, { pGHold, 60 }, { pGRel, 90 }, { pGHyst, 4 }, { pGScHP, 120 }, { pLOn, 1 }, { pCeiling, -1 }, { pGScLP, 16000 }, { pLChar, 1 }, { pLRel, 120 }, { pLink, 100 } } },
            { "Dialogue Between Lines", { { pGMode, 2 }, { pGThr, -48 }, { pGRange, 18 }, { pGRatio, 2 }, { pGAtk, 1 }, { pGHold, 120 }, { pGRel, 250 }, { pGScHP, 100 }, { pDMode, 1 }, { pDThr, -28 }, { pDRange, 8 }, { pLOn, 1 }, { pCeiling, -1 }, { pGHyst, 3 }, { pGScLP, 16000 }, { pDFreq, 6800 }, { pDWidth, 1.4f }, { pDRatio, 4 }, { pDAtk, 0.3f }, { pDRel, 50 }, { pLChar, 1 }, { pLRel, 120 }, { pLink, 100 } } },
            { "Breath Remover",        { { pGMode, 2 }, { pGThr, -52 }, { pGRange, 24 }, { pGRatio, 3 }, { pGAtk, 2 }, { pGHold, 80 }, { pGRel, 180 }, { pGScHP, 200 }, { pLOn, 0 }, { pGHyst, 3 }, { pGScLP, 16000 } } },
            { "Tame Harsh S",          { { pDMode, 1 }, { pDFreq, 6800 }, { pDWidth, 1.4f }, { pDThr, -30 }, { pDRatio, 5 }, { pDRange, 10 }, { pLOn, 0 }, { pDAtk, 0.2 }, { pDRel, 50 } } },
            { "Find the S",            { { pDMode, 1 }, { pDFind, 1 }, { pDWidth, 1.2f }, { pDThr, -32 }, { pDRatio, 5 }, { pDRange, 12 }, { pLOn, 0 }, { pDAtk, 0.3 }, { pDFreq, 6800 }, { pDRel, 50 } } },
            { "Whole-Voice De-ess",    { { pDMode, 2 }, { pDFreq, 6000 }, { pDThr, -26 }, { pDRatio, 3 }, { pDRange, 6 }, { pDAtk, 0.3f }, { pDRel, 60 }, { pLOn, 0 }, { pDWidth, 1.4f } } },
            { "Mouth Clicks",          { { pDMode, 3 }, { pClick, 60 }, { pLOn, 0 } } },
            { "Hiss Gate",             { { pGMode, 1 }, { pGThr, -58 }, { pGRange, 40 }, { pGAtk, 1 }, { pGHold, 100 }, { pGRel, 300 }, { pGScHP, 1500 }, { pLOn, 0 }, { pGHyst, 3 }, { pGScLP, 16000 } } },
            { "Voice Chain",           { { pGMode, 2 }, { pGThr, -50 }, { pGRange, 16 }, { pGRatio, 2 }, { pGRel, 200 }, { pDMode, 1 }, { pDThr, -28 }, { pDRange, 8 }, { pLOn, 1 }, { pInput, 3 }, { pCeiling, -1 }, { pLChar, 1 }, { pGScHP, 100 }, { pDAtk, 0.4 }, { pGHyst, 3 }, { pGHold, 60 }, { pGAtk, 0.5f }, { pGScLP, 16000 }, { pDFreq, 6800 }, { pDWidth, 1.4f }, { pDRatio, 4 }, { pDRel, 50 }, { pLRel, 120 }, { pLink, 100 } } },
            { "Impact Guard",          { { pLOn, 1 }, { pInput, 4 }, { pCeiling, -0.5f }, { pLRel, 60 }, { pLAuto, 0 }, { pLChar, 1 }, { pLink, 100 } } },
            { "Surround Safe",         { { pLOn, 1 }, { pCeiling, -1 }, { pLink, 100 }, { pSafe, 1 }, { pLChar, 1 }, { pLRel, 120 } } },
            { "Sword Fight Cleanup", { { pGMode, 1 }, { pGThr, -38 }, { pGRange, 24 }, { pGAtk, 0.2f }, { pGHold, 40 }, { pGRel, 70 }, { pGScHP, 300 }, { pLOn, 1 }, { pInput, 2 }, { pCeiling, -1 }, { pLChar, 1 }, { pGHyst, 3 }, { pGScLP, 16000 }, { pLRel, 120 }, { pLink, 100 } } },
            { "Radio Chatter",       { { pGMode, 1 }, { pGThr, -44 }, { pGRange, 50 }, { pGAtk, 0.5f }, { pGHold, 120 }, { pGRel, 150 }, { pGScHP, 400 }, { pGScLP, 5000 }, { pDMode, 2 }, { pDThr, -26 }, { pDRange, 6 }, { pLOn, 1 }, { pCeiling, -1 }, { pGHyst, 3 }, { pDFreq, 6800 }, { pDWidth, 1.4f }, { pDRatio, 4 }, { pDAtk, 0.3f }, { pDRel, 50 }, { pLChar, 1 }, { pLRel, 120 }, { pLink, 100 } } },
            { "Whisper Rider",       { { pGMode, 2 }, { pGThr, -58 }, { pGRange, 14 }, { pGRatio, 1.8f }, { pGAtk, 3 }, { pGHold, 150 }, { pGRel, 350 }, { pDMode, 1 }, { pDFreq, 7500 }, { pDThr, -34 }, { pDRange, 9 }, { pLOn, 0 }, { pGScHP, 120 }, { pGScLP, 12000 }, { pGHyst, 3 }, { pDAtk, 0.8 }, { pDWidth, 1.4f }, { pDRatio, 4 }, { pDRel, 50 } } },
            { "Crowd Room Tone",     { { pGMode, 2 }, { pGThr, -40 }, { pGRange, 10 }, { pGRatio, 1.5f }, { pGAtk, 8 }, { pGHold, 300 }, { pGRel, 800 }, { pGScHP, 150 }, { pLOn, 0 }, { pGHyst, 3 }, { pGScLP, 16000 } } },
            { "Gentle Expander",     { { pGMode, 2 }, { pGThr, -46 }, { pGRange, 8 }, { pGRatio, 1.4f }, { pGAtk, 5 }, { pGHold, 200 }, { pGRel, 500 }, { pLOn, 0 }, { pGHyst, 2 }, { pGScHP, 100 }, { pGScLP, 16000 } } },
            { "Hard Gate for Amps",  { { pGMode, 1 }, { pGThr, -50 }, { pGRange, 70 }, { pGAtk, 0.1f }, { pGHold, 20 }, { pGRel, 60 }, { pGHyst, 6 }, { pGScHP, 250 }, { pLOn, 0 }, { pGScLP, 16000 } } },
            { "Bright Female Voice", { { pDMode, 1 }, { pDFreq, 8200 }, { pDWidth, 1.2f }, { pDThr, -32 }, { pDRatio, 4 }, { pDRange, 8 }, { pLOn, 0 }, { pDAtk, 0.2 }, { pDRel, 50 } } },
            { "Dark Male Voice",     { { pDMode, 1 }, { pDFreq, 5200 }, { pDWidth, 1.6f }, { pDThr, -30 }, { pDRatio, 3 }, { pDRange, 7 }, { pLOn, 0 }, { pDAtk, 0.6 }, { pDRel, 50 } } },
            { "Whistle Tamer",       { { pDMode, 1 }, { pDFreq, 9500 }, { pDWidth, 0.7f }, { pDThr, -36 }, { pDRatio, 8 }, { pDRange, 14 }, { pDAtk, 0.1f }, { pDRel, 30 }, { pLOn, 0 } } },
            { "Cymbal De-harsh",     { { pDMode, 2 }, { pDFreq, 9000 }, { pDThr, -24 }, { pDRatio, 2.5f }, { pDRange, 5 }, { pDAtk, 0.5f }, { pDRel, 80 }, { pLOn, 0 }, { pDWidth, 1.4f } } },
            { "Mix Bus Guard",       { { pLOn, 1 }, { pInput, 3 }, { pCeiling, -1 }, { pLRel, 200 }, { pLAuto, 1 }, { pLChar, 2 }, { pLink, 100 } } },
            { "Streaming Master",    { { pLOn, 1 }, { pInput, 5 }, { pCeiling, -1.5f }, { pLRel, 150 }, { pLAuto, 1 }, { pLChar, 1 }, { pSafe, 1 }, { pLink, 100 } } },
            { "Transparent Ceiling", { { pLOn, 1 }, { pCeiling, -0.3f }, { pLRel, 80 }, { pLAuto, 1 }, { pLChar, 0 }, { pLink, 100 } } },
            { "Gunshot Ceiling",     { { pLOn, 1 }, { pInput, 6 }, { pCeiling, -1 }, { pLRel, 40 }, { pLAuto, 0 }, { pLChar, 1 }, { pLink, 100 } } },
            { "Game Dialogue Pass",  { { pGMode, 2 }, { pGThr, -50 }, { pGRange, 14 }, { pGRatio, 2 }, { pGAtk, 1 }, { pGHold, 100 }, { pGRel, 220 }, { pDMode, 1 }, { pDThr, -28 }, { pDRange, 8 }, { pClick, 40 }, { pLOn, 1 }, { pInput, 3 }, { pCeiling, -1 }, { pLChar, 1 }, { pGScHP, 100 }, { pGHyst, 3 }, { pGScLP, 16000 }, { pDFreq, 6800 }, { pDWidth, 1.4f }, { pDRatio, 4 }, { pDAtk, 0.3f }, { pDRel, 50 }, { pLRel, 120 }, { pLink, 100 } } },
            { "Surround Dialogue",   { { pGMode, 2 }, { pGThr, -48 }, { pGRange, 14 }, { pGRatio, 2 }, { pGRel, 200 }, { pDynLfe, 0 }, { pLOn, 1 }, { pCeiling, -1 }, { pLink, 100 }, { pSafe, 1 }, { pGScHP, 100 }, { pGHyst, 3 }, { pGHold, 60 }, { pGAtk, 0.5f }, { pGScLP, 16000 }, { pLChar, 1 }, { pLRel, 120 } } },
            { "Click Sweep",         { { pDMode, 3 }, { pClick, 85 }, { pGMode, 2 }, { pGThr, -55 }, { pGRange, 10 }, { pGRatio, 1.6f }, { pLOn, 0 }, { pGHyst, 3 }, { pGHold, 60 }, { pGAtk, 0.5f }, { pGRel, 150 }, { pGScHP, 100 }, { pGScLP, 16000 } } },
            // 1.1.0: presets that use Link and the LFE switch
            { "Independent Channels", { { pLOn, 1 }, { pLink, 0 }, { pInput, 4 }, { pCeiling, -1 }, { pLChar, 1 }, { pLRel, 120 } } },
            { "Surround Full Treat", { { pDynLfe, 1 }, { pGMode, 2 }, { pGThr, -55 }, { pGRatio, 2 }, { pDMode, 1 }, { pDThr, -28 }, { pLOn, 1 }, { pGHyst, 3 }, { pGHold, 60 }, { pGAtk, 0.5f }, { pGRel, 150 }, { pGRange, 18 }, { pGScHP, 100 }, { pGScLP, 16000 }, { pDFreq, 6800 }, { pDWidth, 1.4f }, { pDRatio, 4 }, { pDRange, 8 }, { pDAtk, 0.3f }, { pDRel, 50 }, { pLChar, 1 }, { pLRel, 120 }, { pLink, 100 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pGMode:   return "Off: no gate. Gate: closes completely (down to Range) when the sound is under the threshold, like a door. Expander: turns the quiet down gently, the further under the threshold the more (by Ratio), a softer way to clear noise between sounds.";
            case pGThr:    return "The level under which the gate closes. Use Hysteresis so it does not flutter around this level.";
            case pGRange:  return "How far the gate turns the sound down when it is closed (and the most an expander can). 80 dB is nearly silence; a smaller number leaves some of the room in.";
            case pGRatio:  return "Expander only: for every dB the sound falls under the threshold it falls this many dB further (2:1 doubles the drop).";
            case pGAtk:    return "How fast the gate opens when a sound arrives (a 2 ms look-ahead lets it open before the sound).";
            case pGHold:   return "How long the gate stays open after the sound falls under the threshold, so the end of a note is not cut.";
            case pGRel:    return "How fast the gate closes after the hold.";
            case pGHyst:   return "The gate opens at the threshold and closes this many dB lower, so a sound hovering at the threshold does not chatter.";
            case pDMode:   return "Off. Split Band: turns down only the sibilant band (the rest of the voice is not touched). Wide Band: turns down the whole sound when the band is too loud (a stronger, less transparent fix). Clicks: catches the very short bright clicks of a mouth or a cable and softens them; it uses only Click Sensitivity and Range (and may take 6 dB more than Range), each channel by itself.";
            case pDFreq:   return "The middle of the band the de-esser listens to (and turns down in Split Band). Sibilance of most voices sits between 5 and 9 kHz.";
            case pDWidth:  return "How wide the band is, in octaves. Narrow for one hissy peak, wide for a general bright voice.";
            case pDThr:    return "The level of the band above which it is turned down.";
            case pDRatio:  return "How hard the band is turned down above the threshold.";
            case pDRange:  return "The most the de-esser will ever take off.";
            case pDAtk:    return "How fast it turns the band down. Very fast catches a short ess.";
            case pDRel:    return "How fast it lets go.";
            case pDListen: return "Plays the band the de-esser is listening to, to set the frequency and width by ear.";
            case pDFind:   return "The de-esser follows the sibilance by itself: it listens at three places between 4 and 11 kHz and moves its band to where the hiss is strongest. Frequency is ignored while this is on.";
            case pLOn:     return "The limiter at the end of the chain. Off passes the sound through (still delayed, so the chain stays in time).";
            case pInput:   return "Pushes the sound into the limiter. The limiter then turns it down to the ceiling, so this is how much louder it comes out.";
            case pCeiling: return "The highest level that gets out (the true peak, found between samples too, so an export or an MP3 does not clip).";
            case pLRel:    return "How fast the limiter lets go after a peak. Short is loud and can pump; long is smooth. While Auto Release is on this is the base time it works from.";
            case pLAuto:   return "Releases fast after a lone peak and slowly after a long loud passage, so it pumps less. The Release dial sets the middle of its range.";
            case pLChar:   return "Clean: only gain. Soft: the loudest peaks are rounded off first (a soft clip), so the limiter has less to do. Warm: the same with a little even-harmonic colour.";
            case pLink:    return "How much the channels follow each other: 100 % turns every channel down together (the stereo or surround image does not shift), 0 % lets each channel limit alone. The gate and the de-esser follow the same link.";
            case pGScHP:   return "A high-pass on what the gate listens to, so rumble does not hold it open.";
            case pGScLP:   return "A low-pass on what the gate listens to, so hiss does not hold it open (or lower it to gate on the body of a sound).";
            case pClick:   return "Clicks mode: how small a click is caught. High catches more (and may touch a hard consonant).";
            case pDynLfe:  return "On a surround track the gate and the de-esser leave the LFE alone. Turn this on to treat it too. The limiter always counts it.";
            case pSafe:    return "Safe Export: the ceiling can never be set above -1 dB (a safe true peak for games and the web).";
            default: return "";
        }
    }
    // The preset menu's groups, one letter per preset above, in order: '-' at the top (Init), M Music, P Post and mix, G Game and design
    // (SkPresetMenu.h). Add a letter when a preset is added: a string of the wrong length leaves the menu flat.
    inline const char* presetGroups() { return "-PMMPPPPPPPPPGPGGPPMMPPMMMMMGGPPMP"; }
}
