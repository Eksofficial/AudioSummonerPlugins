#pragma once

// Harbinger parameter table and presets.

#include "SkParams.h"
#include <vector>

namespace hrb
{
    // Editable routes (1.1): the layers that can be steered round the room. Each one has
    // Motion, Start / End angle, Start / End distance and Width. Sub swell and Boom have a Width only.
    constexpr int kRoutes = 8, kRouteFields = 6;
    // Synth layers (1.4): your own sound design in the render. Fields: source, when, level, filter, cutoff start, cutoff end, resonance, pitch start, pitch end, angle, time
    constexpr int kSynths = 4, kSynFields = 11;
    enum SynField { sfSource, sfWhen, sfLevel, sfFilter, sfCut1, sfCut2, sfRes, sfPitch1, sfPitch2, sfAngle, sfTime };
    inline const char* const kSynSources[] = { "Off", "Noise", "Saw", "Square", "Your sound" };
    inline const char* const kSynWhens[]   = { "Build (rises to the hit)", "Hit (decays after it)" };
    inline const char* const kSynFilters[] = { "Off", "Low-pass", "Band-pass", "High-pass" };
    enum RouteId { rtNoise, rtShep, rtPulse, rtRev, rtScrape, rtCrack, rtBody, rtTail };
    enum RouteField { fMotion, fStartAz, fEndAz, fStartDist, fEndDist, fWidth };

    // Mixer (1.5): Mute / Solo / Level for the ten lanes and the four Synth layers.
    constexpr int kMixLayers = 14;
    enum MixField { mxMute, mxSolo, mxLevel };
    // mix layer order: Noise sweep, Shepard rise, Pulses, Reverse swell, Sub swell, Scrape, Boom, Crack, Body, Tail, Synth A..D
    inline const char* const kMixNames[kMixLayers] = { "Noise sweep", "Shepard rise", "Pulses", "Reverse swell", "Sub swell", "Scrape", "Boom", "Crack", "Body", "Tail", "Synth A", "Synth B", "Synth C", "Synth D" };
    inline const char* const kMixIds[kMixLayers]   = { "noise", "shep", "pulse", "rev", "sub", "scrape", "boom", "crack", "body", "tail", "synA", "synB", "synC", "synD" };
    constexpr float kMixLevelLo = -24.0f, kMixLevelHi = 6.0f;

    enum ParamIndex
    {
        pCharacter,     // which kind of rise and impact
        pLenMode,       // Length in seconds, or in bars of the host tempo
        pSeconds,       // time from the start to the hit
        pBars,          // the same, in bars (4/4) of the host tempo
        pIntensity,     // how big and dense
        pBright,        // dark to bright
        pWeight,        // how deep and long the boom is
        pTail,          // how long the tail rings after the hit
        pGap,           // the silent inhale just before the hit
        pSpread,        // how wide and active the surround is
        pOwn,           // level of your own sound layered into the hit
        pFormat,        // channel layout of the rendered file
        pFollow,        // start with the host transport
        pOutput, pCeiling,
        pRouteFirst,                                            // 8 routes x 6 fields (appended in 1.1; defaults = the composed behaviour)
        pSubWidth = pRouteFirst + kRoutes * kRouteFields,       // front width of the sub swell
        pBoomWidth,                                             // front width of the boom
        pSynFirst,                                              // 1.4: four Synth layers x 11 fields
        pSynLast = pSynFirst + kSynths * kSynFields - 1,
        pMixFirst,                                              // 1.5: Mute x 14 layers, Solo x 14, Level x 14 (appended; presets leave Mute / Solo alone)
        pMixKeepLast = pMixFirst + 2 * kMixLayers - 1,          // the last Solo
        pMixLast = pMixFirst + 3 * kMixLayers - 1,
        // ---- 1.6: generator design (a synth page per lane: Source, Filter, Envelope, Movement, Drive). Every default reproduces
        // the composed 1.5 sound exactly; most are offsets / scales relative to the Character's own value. Presets reset them.
        pDesignFirst,
        pNoiseColor = pDesignFirst, pNoiseCut1, pNoiseCut2, pNoiseRes, pNoiseCurve, pNoiseOrbit, pNoiseDrive,
        pShepVoices, pShepSpacing, pShepClimb, pShepWave, pShepAccel, pShepTilt, pShepPartner, pShepInterval,
        pPulseKind, pPulseRate1, pPulseRate2, pPulseCurve, pPulsePitch, pPulseDecay, pPulseDrop, pPulseDrive,
        pRevSize, pRevDecay, pRevLength, pRevTone, pRevDamp, pRevThump, pRevPitch, pRevCurve,
        pSubF1, pSubF2, pSubCurve, pSubRise, pSubHarm, pSubShape, pSubDrive,
        pScrapePitch, pScrapeClimb, pScrapeGrit, pScrapeSpeed, pScrapeRes, pScrapeMetal, pScrapeGate, pScrapeDrive,
        pBoomF1, pBoomF2, pBoomDropTime, pBoomDecay, pBoomClick, pBoomHarm, pBoomSat,
        pCrackLen, pCrackBright, pCrackColor, pCrackSnap, pCrackBody, pCrackBurst, pCrackDrive,
        pBodyMaterial, pBodyPitch, pBodyDecay, pBodyDamp, pBodyStretch, pBodyBlend, pBodySoft, pBodyModes,
        pTailSize, pTailDecay, pTailDamp, pTailPre, pTailDiffuse, pTailHpf, pTailMod, pTailBloom,
        pDesignLast = pTailBloom,
        pHitKind,       // 1.6: Slam / Impact / Rumble / Stinger / Silence then drop
        pLoudTarget,    // 1.6: Off / Peak -1 / Peak -3 / -14 LUFS / -16 LUFS / -23 LUFS (offline render and the dragged file)
        pTailTrim,      // 1.6: cut the file where the tail has fallen 60 dB below the peak, with a short fade
        pThick,         // 1.13: master Thick stage (parallel squash, warm low end, low shelf); 0 = off
        // ---- 1.14: sound variety (all defaults = the composed sound, bit for bit)
        pRiseSrc,       // a featured riser of its own (Off = none)
        pRiseLevel, pRisePitch, pRiseEdge, pRiseGate,
        pHitSrc,        // a featured impact of its own (Off = none)
        pHitLevel, pHitPitch, pHitDecay,
        pTailKind,      // what the tail is: Composed, Cathedral, Dry room, Reverse suck, Metal ring, Debris, Echo, Gated, Rumble
        pColour,        // a master colour after the room: Clean, Warm tape, Crushed, Alien ring, Industrial grind, Radio, Haunted wobble, Muffled, Bright air
        pColourAmt,
        pBedBuild,      // level of the ten composed build layers (100 % = as composed, 0 = only the featured riser and the Synths)
        pBedHit,        // level of the composed boom, crack and body (and what they send to the tail)
        kNumParams
    };

    constexpr int routeParam (int route, int field) { return pRouteFirst + route * kRouteFields + field; }
    constexpr int synParam (int layer, int field) { return pSynFirst + layer * kSynFields + field; }
    constexpr int mixParam (int layer, int field) { return pMixFirst + field * kMixLayers + layer; }

    // Solo wins over mute. A solo on a Synth layer whose source is Off is ignored (it would silence everything).
    inline bool mixSoloCounts (const float* p, int layer) { return p[mixParam (layer, mxSolo)] > 0.5f && (layer < kRoutes + 2 || p[synParam (layer - (kRoutes + 2), sfSource)] > 0.5f); }
    inline bool mixAnySolo (const float* p) { for (int l = 0; l < kMixLayers; ++l) if (mixSoloCounts (p, l)) return true; return false; }
    // is this layer heard (not muted, and either nothing is soloed or it is)
    inline bool mixAudible (const float* p, int layer)
    {
        if (mixAnySolo (p)) return mixSoloCounts (p, layer);
        return p[mixParam (layer, mxMute)] < 0.5f;
    }

    enum Command { cmdPlay = 0, cmdArm = 1, cmdStop = 2 };

    inline const char* const kCharacters[] = { "Cinematic", "Horror", "Fantasy", "Sci-fi", "Epic Drums", "Bass Drop" };
    inline const char* const kPulseKinds[]  = { "Character", "Thump", "Tick", "Pitched", "Bell" };
    inline const char* const kBodyMaterials[] = { "Character", "Stone", "Metal", "Drum", "Glass" };
    inline const char* const kHitKinds[]    = { "Slam", "Impact", "Rumble", "Stinger", "Silence then drop" };
    inline const char* const kLoudTargets[] = { "Off", "Peak -1 dBFS", "Peak -3 dBFS", "-14 LUFS", "-16 LUFS", "-23 LUFS" };
    inline const char* const kLenModes[]   = { "Seconds", "Bars" };
    // 1.14: the featured sources
    inline const char* const kRiseSources[] = { "Off", "Supersaw rise", "Ring-mod metal", "Braam swell", "Choir swell", "Granular tension", "Siren", "Heartbeat",
                                                "String tremolo", "Whoosh", "Laser charge", "Slide whistle", "Clock ticks", "Reverse cymbal", "Tension drone", "Engine rev" };
    inline const char* const kHitSources[]  = { "Off", "Sub boom", "Hammer & anvil", "Metal slam", "Explosion", "Door slam", "Orchestral stab", "Glitch", "Punch",
                                                "Gunshot", "Stone crumble", "Cartoon bonk", "UI ping", "Laser blast", "Glass shatter", "Thunder", "War drum" };
    inline const char* const kTailKinds[]   = { "Composed", "Cathedral", "Dry room", "Reverse suck", "Metal ring", "Debris", "Echo", "Gated", "Rumble" };
    inline const char* const kColours[]     = { "Clean", "Warm tape", "Crushed", "Alien ring", "Industrial grind", "Radio", "Haunted wobble", "Muffled", "Bright air" };
    inline const char* const kRiseGates[]   = { "Smooth", "Stutter", "Tremolo", "Chop (speeding up)" };
    constexpr int kNumRiseSources = 16, kNumHitSources = 17, kNumTailKinds = 9, kNumColours = 9, kNumRiseGates = 4;
    inline const char* const kFormats[]    = { "Auto", "Stereo", "Binaural", "5.1", "7.1" };
    inline const char* const kMotions[]    = { "Auto", "Static", "Orbit cw", "Orbit ccw", "Converge", "Diverge", "Front-to-back", "Back-to-front" };
    inline const char* const kRouteNames[kRoutes] = { "Noise sweep", "Shepard rise", "Pulses", "Reverse swell", "Scrape", "Crack", "Body", "Tail" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("character", "Character", kCharacters, 0),
        sk::choice ("lenmode",   "Length unit", kLenModes, 0),
        sk::cont ("seconds",   "Length",     0.5f, 30.0f, 0.1f, 8.0f, 1, "s", 6.0f),
        sk::cont ("bars",      "Bars",       1.0f, 16.0f, 1.0f, 4.0f, 0, ""),
        sk::cont ("intensity", "Intensity",  0.0f, 100.0f, 1.0f, 75.0f, 0, "%"),
        sk::cont ("bright",    "Brightness", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("weight",    "Weight",     0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont ("tail",      "Tail",       0.5f, 12.0f, 0.1f, 4.0f, 1, "s", 3.0f),
        sk::cont ("gap",       "Pre-hit gap", 0.0f, 1.5f, 0.01f, 0.35f, 2, "s", 0.35f),
        sk::cont ("spread",    "Spread",     0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("own",       "Own sound",  0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::choice ("format",  "File format", kFormats, 0),
        sk::toggle ("follow",  "Start with host", false),
        sk::cont ("output",    "Output", -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("ceiling",   "Ceiling", -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::choice ("noise_motion", "Noise sweep motion", kMotions, 0),
        sk::cont ("noise_startaz", "Noise sweep start angle", -180.0f, 180.0f, 1.0f, 0.0f, 0, "deg"),
        sk::cont ("noise_endaz", "Noise sweep end angle", -180.0f, 180.0f, 1.0f, 0.0f, 0, "deg"),
        sk::cont ("noise_startdist", "Noise sweep start distance", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("noise_enddist", "Noise sweep end distance", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("noise_width", "Noise sweep width", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::choice ("shep_motion", "Shepard rise motion", kMotions, 0),
        sk::cont ("shep_startaz", "Shepard rise start angle", -180.0f, 180.0f, 1.0f, 180.0f, 0, "deg"),
        sk::cont ("shep_endaz", "Shepard rise end angle", -180.0f, 180.0f, 1.0f, 0.0f, 0, "deg"),
        sk::cont ("shep_startdist", "Shepard rise start distance", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("shep_enddist", "Shepard rise end distance", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("shep_width", "Shepard rise width", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::choice ("pulse_motion", "Pulses motion", kMotions, 0),
        sk::cont ("pulse_startaz", "Pulses start angle", -180.0f, 180.0f, 1.0f, 180.0f, 0, "deg"),
        sk::cont ("pulse_endaz", "Pulses end angle", -180.0f, 180.0f, 1.0f, 0.0f, 0, "deg"),
        sk::cont ("pulse_startdist", "Pulses start distance", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("pulse_enddist", "Pulses end distance", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("pulse_width", "Pulses width", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::choice ("rev_motion", "Reverse swell motion", kMotions, 0),
        sk::cont ("rev_startaz", "Reverse swell start angle", -180.0f, 180.0f, 1.0f, 180.0f, 0, "deg"),
        sk::cont ("rev_endaz", "Reverse swell end angle", -180.0f, 180.0f, 1.0f, 180.0f, 0, "deg"),
        sk::cont ("rev_startdist", "Reverse swell start distance", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("rev_enddist", "Reverse swell end distance", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("rev_width", "Reverse swell width", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::choice ("scrape_motion", "Scrape motion", kMotions, 0),
        sk::cont ("scrape_startaz", "Scrape start angle", -180.0f, 180.0f, 1.0f, -90.0f, 0, "deg"),
        sk::cont ("scrape_endaz", "Scrape end angle", -180.0f, 180.0f, 1.0f, 90.0f, 0, "deg"),
        sk::cont ("scrape_startdist", "Scrape start distance", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("scrape_enddist", "Scrape end distance", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("scrape_width", "Scrape width", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::choice ("crack_motion", "Crack motion", kMotions, 0),
        sk::cont ("crack_startaz", "Crack start angle", -180.0f, 180.0f, 1.0f, 0.0f, 0, "deg"),
        sk::cont ("crack_endaz", "Crack end angle", -180.0f, 180.0f, 1.0f, 0.0f, 0, "deg"),
        sk::cont ("crack_startdist", "Crack start distance", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("crack_enddist", "Crack end distance", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("crack_width", "Crack width", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::choice ("body_motion", "Body motion", kMotions, 0),
        sk::cont ("body_startaz", "Body start angle", -180.0f, 180.0f, 1.0f, 0.0f, 0, "deg"),
        sk::cont ("body_endaz", "Body end angle", -180.0f, 180.0f, 1.0f, 0.0f, 0, "deg"),
        sk::cont ("body_startdist", "Body start distance", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("body_enddist", "Body end distance", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("body_width", "Body width", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::choice ("tail_motion", "Tail motion", kMotions, 0),
        sk::cont ("tail_startaz", "Tail start angle", -180.0f, 180.0f, 1.0f, 0.0f, 0, "deg"),
        sk::cont ("tail_endaz", "Tail end angle", -180.0f, 180.0f, 1.0f, 180.0f, 0, "deg"),
        sk::cont ("tail_startdist", "Tail start distance", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("tail_enddist", "Tail end distance", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("tail_width", "Tail width", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("sub_width", "Sub swell width", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("boom_width", "Boom width", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::choice ("synA_source", "Synth A source", kSynSources, 0),
        sk::choice ("synA_when", "Synth A when", kSynWhens, 0),
        sk::cont ("synA_level", "Synth A level", -36.0f, 6.0f, 0.5f, -10.0f, 1, "dB"),
        sk::choice ("synA_filter", "Synth A filter", kSynFilters, 1),
        sk::cont ("synA_cut1", "Synth A cutoff start", 40.0f, 16000.0f, 1.0f, 300.0f, 0, "Hz", 1000.0f),
        sk::cont ("synA_cut2", "Synth A cutoff end", 40.0f, 16000.0f, 1.0f, 6000.0f, 0, "Hz", 1000.0f),
        sk::cont ("synA_res", "Synth A resonance", 0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont ("synA_pitch1", "Synth A pitch start", 20.0f, 2000.0f, 1.0f, 110.0f, 0, "Hz", 300.0f),
        sk::cont ("synA_pitch2", "Synth A pitch end", 20.0f, 2000.0f, 1.0f, 440.0f, 0, "Hz", 300.0f),
        sk::cont ("synA_angle", "Synth A angle", -180.0f, 180.0f, 1.0f, 0.0f, 0, "deg"),
        sk::cont ("synA_time", "Synth A time", 0.1f, 8.0f, 0.01f, 1.5f, 2, "s", 1.5f),
        sk::choice ("synB_source", "Synth B source", kSynSources, 0),
        sk::choice ("synB_when", "Synth B when", kSynWhens, 0),
        sk::cont ("synB_level", "Synth B level", -36.0f, 6.0f, 0.5f, -10.0f, 1, "dB"),
        sk::choice ("synB_filter", "Synth B filter", kSynFilters, 1),
        sk::cont ("synB_cut1", "Synth B cutoff start", 40.0f, 16000.0f, 1.0f, 300.0f, 0, "Hz", 1000.0f),
        sk::cont ("synB_cut2", "Synth B cutoff end", 40.0f, 16000.0f, 1.0f, 6000.0f, 0, "Hz", 1000.0f),
        sk::cont ("synB_res", "Synth B resonance", 0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont ("synB_pitch1", "Synth B pitch start", 20.0f, 2000.0f, 1.0f, 110.0f, 0, "Hz", 300.0f),
        sk::cont ("synB_pitch2", "Synth B pitch end", 20.0f, 2000.0f, 1.0f, 440.0f, 0, "Hz", 300.0f),
        sk::cont ("synB_angle", "Synth B angle", -180.0f, 180.0f, 1.0f, 0.0f, 0, "deg"),
        sk::cont ("synB_time", "Synth B time", 0.1f, 8.0f, 0.01f, 1.5f, 2, "s", 1.5f),
        sk::choice ("synC_source", "Synth C source", kSynSources, 0),
        sk::choice ("synC_when", "Synth C when", kSynWhens, 0),
        sk::cont ("synC_level", "Synth C level", -36.0f, 6.0f, 0.5f, -10.0f, 1, "dB"),
        sk::choice ("synC_filter", "Synth C filter", kSynFilters, 1),
        sk::cont ("synC_cut1", "Synth C cutoff start", 40.0f, 16000.0f, 1.0f, 300.0f, 0, "Hz", 1000.0f),
        sk::cont ("synC_cut2", "Synth C cutoff end", 40.0f, 16000.0f, 1.0f, 6000.0f, 0, "Hz", 1000.0f),
        sk::cont ("synC_res", "Synth C resonance", 0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont ("synC_pitch1", "Synth C pitch start", 20.0f, 2000.0f, 1.0f, 110.0f, 0, "Hz", 300.0f),
        sk::cont ("synC_pitch2", "Synth C pitch end", 20.0f, 2000.0f, 1.0f, 440.0f, 0, "Hz", 300.0f),
        sk::cont ("synC_angle", "Synth C angle", -180.0f, 180.0f, 1.0f, 0.0f, 0, "deg"),
        sk::cont ("synC_time", "Synth C time", 0.1f, 8.0f, 0.01f, 1.5f, 2, "s", 1.5f),
        sk::choice ("synD_source", "Synth D source", kSynSources, 0),
        sk::choice ("synD_when", "Synth D when", kSynWhens, 0),
        sk::cont ("synD_level", "Synth D level", -36.0f, 6.0f, 0.5f, -10.0f, 1, "dB"),
        sk::choice ("synD_filter", "Synth D filter", kSynFilters, 1),
        sk::cont ("synD_cut1", "Synth D cutoff start", 40.0f, 16000.0f, 1.0f, 300.0f, 0, "Hz", 1000.0f),
        sk::cont ("synD_cut2", "Synth D cutoff end", 40.0f, 16000.0f, 1.0f, 6000.0f, 0, "Hz", 1000.0f),
        sk::cont ("synD_res", "Synth D resonance", 0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont ("synD_pitch1", "Synth D pitch start", 20.0f, 2000.0f, 1.0f, 110.0f, 0, "Hz", 300.0f),
        sk::cont ("synD_pitch2", "Synth D pitch end", 20.0f, 2000.0f, 1.0f, 440.0f, 0, "Hz", 300.0f),
        sk::cont ("synD_angle", "Synth D angle", -180.0f, 180.0f, 1.0f, 0.0f, 0, "deg"),
        sk::cont ("synD_time", "Synth D time", 0.1f, 8.0f, 0.01f, 1.5f, 2, "s", 1.5f),
        sk::toggle ("noise_mute", "Noise sweep mute", false),
        sk::toggle ("shep_mute", "Shepard rise mute", false),
        sk::toggle ("pulse_mute", "Pulses mute", false),
        sk::toggle ("rev_mute", "Reverse swell mute", false),
        sk::toggle ("sub_mute", "Sub swell mute", false),
        sk::toggle ("scrape_mute", "Scrape mute", false),
        sk::toggle ("boom_mute", "Boom mute", false),
        sk::toggle ("crack_mute", "Crack mute", false),
        sk::toggle ("body_mute", "Body mute", false),
        sk::toggle ("tail_mute", "Tail mute", false),
        sk::toggle ("synA_mute", "Synth A mute", false),
        sk::toggle ("synB_mute", "Synth B mute", false),
        sk::toggle ("synC_mute", "Synth C mute", false),
        sk::toggle ("synD_mute", "Synth D mute", false),
        sk::toggle ("noise_solo", "Noise sweep solo", false),
        sk::toggle ("shep_solo", "Shepard rise solo", false),
        sk::toggle ("pulse_solo", "Pulses solo", false),
        sk::toggle ("rev_solo", "Reverse swell solo", false),
        sk::toggle ("sub_solo", "Sub swell solo", false),
        sk::toggle ("scrape_solo", "Scrape solo", false),
        sk::toggle ("boom_solo", "Boom solo", false),
        sk::toggle ("crack_solo", "Crack solo", false),
        sk::toggle ("body_solo", "Body solo", false),
        sk::toggle ("tail_solo", "Tail solo", false),
        sk::toggle ("synA_solo", "Synth A solo", false),
        sk::toggle ("synB_solo", "Synth B solo", false),
        sk::toggle ("synC_solo", "Synth C solo", false),
        sk::toggle ("synD_solo", "Synth D solo", false),
        sk::cont ("noise_level", "Noise sweep level", -24.0f, 6.0f, 0.5f, 0.0f, 1, "dB"),
        sk::cont ("shep_level", "Shepard rise level", -24.0f, 6.0f, 0.5f, 0.0f, 1, "dB"),
        sk::cont ("pulse_level", "Pulses level", -24.0f, 6.0f, 0.5f, 0.0f, 1, "dB"),
        sk::cont ("rev_level", "Reverse swell level", -24.0f, 6.0f, 0.5f, 0.0f, 1, "dB"),
        sk::cont ("sub_level", "Sub swell level", -24.0f, 6.0f, 0.5f, 0.0f, 1, "dB"),
        sk::cont ("scrape_level", "Scrape level", -24.0f, 6.0f, 0.5f, 0.0f, 1, "dB"),
        sk::cont ("boom_level", "Boom level", -24.0f, 6.0f, 0.5f, 0.0f, 1, "dB"),
        sk::cont ("crack_level", "Crack level", -24.0f, 6.0f, 0.5f, 0.0f, 1, "dB"),
        sk::cont ("body_level", "Body level", -24.0f, 6.0f, 0.5f, 0.0f, 1, "dB"),
        sk::cont ("tail_level", "Tail level", -24.0f, 6.0f, 0.5f, 0.0f, 1, "dB"),
        sk::cont ("synA_mixlevel", "Synth A mix level", -24.0f, 6.0f, 0.5f, 0.0f, 1, "dB"),
        sk::cont ("synB_mixlevel", "Synth B mix level", -24.0f, 6.0f, 0.5f, 0.0f, 1, "dB"),
        sk::cont ("synC_mixlevel", "Synth C mix level", -24.0f, 6.0f, 0.5f, 0.0f, 1, "dB"),
        sk::cont ("synD_mixlevel", "Synth D mix level", -24.0f, 6.0f, 0.5f, 0.0f, 1, "dB"),
        // ---- generator design (1.6)
        sk::cont ("noise_color", "Noise colour", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("noise_cut1", "Noise start cutoff", -3.0f, 3.0f, 0.05f, 0.0f, 2, "oct"),
        sk::cont ("noise_cut2", "Noise end cutoff", -3.0f, 3.0f, 0.05f, 0.0f, 2, "oct"),
        sk::cont ("noise_res", "Noise resonance", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("noise_curve", "Noise sweep curve", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("noise_orbit", "Noise orbit speed", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("noise_drive", "Noise drive", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("shep_voices", "Shepard voices", 3.0f, 8.0f, 1.0f, 6.0f, 0, ""),
        sk::cont ("shep_spacing", "Shepard octave spacing", 50.0f, 200.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("shep_climb", "Shepard climb", 0.0f, 300.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("shep_wave", "Shepard waveform", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("shep_accel", "Shepard acceleration", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("shep_tilt", "Shepard brightness", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("shep_partner", "Shepard partner level", 0.0f, 200.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("shep_interval", "Shepard partner interval", -12.0f, 12.0f, 1.0f, 0.0f, 0, "st"),
        sk::choice ("pulse_kind", "Pulses sound", kPulseKinds, 0),
        sk::cont ("pulse_rate1", "Pulses start rate", -3.0f, 3.0f, 0.05f, 0.0f, 2, "oct"),
        sk::cont ("pulse_rate2", "Pulses end rate", -3.0f, 3.0f, 0.05f, 0.0f, 2, "oct"),
        sk::cont ("pulse_curve", "Pulses acceleration", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("pulse_pitch", "Pulses pitch", -24.0f, 24.0f, 1.0f, 0.0f, 0, "st"),
        sk::cont ("pulse_decay", "Pulses decay", 20.0f, 400.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("pulse_drop", "Pulses pitch drop", 1.0f, 4.0f, 0.05f, 2.0f, 2, "x"),
        sk::cont ("pulse_drive", "Pulses drive", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("rev_size", "Reverse swell size", 0.5f, 2.5f, 0.05f, 1.5f, 2, "x"),
        sk::cont ("rev_decay", "Reverse swell decay", 25.0f, 300.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("rev_length", "Reverse swell length", 25.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("rev_tone", "Reverse swell tone", -3.0f, 3.0f, 0.05f, 0.0f, 2, "oct"),
        sk::cont ("rev_damp", "Reverse swell damping", -3.0f, 3.0f, 0.05f, 0.0f, 2, "oct"),
        sk::cont ("rev_thump", "Reverse swell thump", 0.0f, 200.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("rev_pitch", "Reverse swell thump pitch", 30.0f, 120.0f, 1.0f, 60.0f, 0, "Hz"),
        sk::cont ("rev_curve", "Reverse swell curve", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("sub_f1", "Sub start frequency", 20.0f, 90.0f, 1.0f, 32.0f, 0, "Hz"),
        sk::cont ("sub_f2", "Sub end frequency", 20.0f, 140.0f, 1.0f, 54.0f, 0, "Hz"),
        sk::cont ("sub_curve", "Sub glide curve", 0.5f, 4.0f, 0.05f, 1.5f, 2, "x"),
        sk::cont ("sub_rise", "Sub swell curve", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("sub_harm", "Sub harmonics", 0.0f, 200.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("sub_shape", "Sub wave shape", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("sub_drive", "Sub drive", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("scrape_pitch", "Scrape pitch", -24.0f, 24.0f, 1.0f, 0.0f, 0, "st"),
        sk::cont ("scrape_climb", "Scrape climb", 0.0f, 300.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("scrape_grit", "Scrape grit", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("scrape_speed", "Scrape speed", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("scrape_res", "Scrape resonance", 20.0f, 400.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("scrape_metal", "Scrape metal", 0.0f, 200.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("scrape_gate", "Scrape chatter", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("scrape_drive", "Scrape drive", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("boom_f1", "Boom start pitch", -24.0f, 24.0f, 1.0f, 0.0f, 0, "st"),
        sk::cont ("boom_f2", "Boom end pitch", -24.0f, 24.0f, 1.0f, 0.0f, 0, "st"),
        sk::cont ("boom_droptime", "Boom drop time", 25.0f, 400.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("boom_decay", "Boom decay", 25.0f, 400.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("boom_click", "Boom click", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("boom_harm", "Boom harmonics", 0.0f, 200.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("boom_sat", "Boom saturation", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("crack_len", "Crack length", 25.0f, 400.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("crack_bright", "Crack brightness", -3.0f, 3.0f, 0.05f, 0.0f, 2, "oct"),
        sk::cont ("crack_color", "Crack noise colour", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("crack_snap", "Crack snap", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("crack_body", "Crack body", 0.0f, 200.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("crack_burst", "Crack surround burst", 0.0f, 200.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("crack_drive", "Crack drive", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("body_material", "Body material", kBodyMaterials, 0),
        sk::cont ("body_pitch", "Body tuning", -24.0f, 24.0f, 1.0f, 0.0f, 0, "st"),
        sk::cont ("body_decay", "Body decay", 25.0f, 400.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("body_damp", "Body damping", 0.0f, 300.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("body_stretch", "Body mode stretch", 50.0f, 150.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("body_blend", "Body material mix", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("body_soft", "Body mallet softness", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("body_modes", "Body modes", 2.0f, 10.0f, 1.0f, 10.0f, 0, ""),
        sk::cont ("tail_size", "Tail size", 50.0f, 200.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("tail_decay", "Tail decay", 25.0f, 300.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("tail_damp", "Tail damping", -3.0f, 3.0f, 0.05f, 0.0f, 2, "oct"),
        sk::cont ("tail_predelay", "Tail pre-delay", 0.0f, 250.0f, 1.0f, 0.0f, 0, "ms"),
        sk::cont ("tail_diffuse", "Tail diffusion", 0.0f, 75.0f, 1.0f, 55.0f, 0, "%"),
        sk::cont ("tail_hpf", "Tail low cut", 40.0f, 600.0f, 1.0f, 140.0f, 0, "Hz", 140.0f),
        sk::cont ("tail_mod", "Tail movement", 0.0f, 300.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("tail_bloom", "Tail bloom time", 25.0f, 400.0f, 1.0f, 100.0f, 0, "%"),
        sk::choice ("hit_kind", "Hit kind", kHitKinds, 0),
        sk::choice ("loud_target", "Loudness target", kLoudTargets, 0),
        sk::toggle ("tail_trim", "Trim tail", false),
        sk::cont ("thick", "Thick", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("rise_src", "Riser", kRiseSources, 0),
        sk::cont ("rise_level", "Riser level", -24.0f, 6.0f, 0.5f, 0.0f, 1, "dB"),
        sk::cont ("rise_pitch", "Riser pitch", -24.0f, 24.0f, 1.0f, 0.0f, 0, "st"),
        sk::cont ("rise_edge", "Riser edge", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::choice ("rise_gate", "Riser rhythm", kRiseGates, 0),
        sk::choice ("hit_src", "Impact", kHitSources, 0),
        sk::cont ("hit_level", "Impact level", -24.0f, 6.0f, 0.5f, 0.0f, 1, "dB"),
        sk::cont ("hit_pitch", "Impact pitch", -24.0f, 24.0f, 1.0f, 0.0f, 0, "st"),
        sk::cont ("hit_decay", "Impact decay", 25.0f, 400.0f, 1.0f, 100.0f, 0, "%"),
        sk::choice ("tail_kind", "Tail kind", kTailKinds, 0),
        sk::choice ("colour", "Colour", kColours, 0),
        sk::cont ("colour_amt", "Colour amount", 0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont ("bed_build", "Composed build", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont ("bed_hit", "Composed hit", 0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
    };
    static_assert (sizeof (kParams) / sizeof (kParams[0]) == kNumParams, "parameter table and enum disagree");

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Cinematic Hit",    { { pOutput, -2.8 } } },
            { "Horror Stinger",   { { pCharacter, 1 }, { pSeconds, 3.0f }, { pIntensity, 85 }, { pBright, -20 }, { pWeight, 50 }, { pTail, 5.0f }, { pGap, 0.25f }, { pOutput, -5.0 }, { routeParam (rtNoise, fMotion), 3 }, { routeParam (rtScrape, fMotion), 2 }, { routeParam (rtTail, fMotion), 7 }, { routeParam (rtRev, fMotion), 6 }, { pNoiseColor, -10 }, { pShepTilt, -12 }, { pBodyMaterial, 1 }, { pBodyBlend, 30 }, { pTailDiffuse, 50 }, { pTailPre, 10 } } },
            { "Epic Drum Rise",   { { pCharacter, 4 }, { pSeconds, 12.0f }, { pIntensity, 85 }, { pWeight, 70 }, { pTail, 5.0f }, { pGap, 0.4f }, { pOutput, -5.3 }, { routeParam (rtPulse, fMotion), 4 }, { routeParam (rtBody, fMotion), 1 }, { routeParam (rtTail, fMotion), 5 }, { routeParam (rtCrack, fMotion), 1 }, { pNoiseColor, 0 }, { pShepTilt, 0 }, { pBodyMaterial, 3 }, { pBodyBlend, 30 }, { pTailDiffuse, 50 }, { pTailPre, 16 } } },
            { "Bass Drop",        { { pCharacter, 5 }, { pSeconds, 4.0f }, { pIntensity, 80 }, { pBright, -30 }, { pWeight, 90 }, { pTail, 3.0f }, { pGap, 0.5f }, { pOutput, -5.0 }, { routeParam (rtRev, fMotion), 6 }, { routeParam (rtTail, fMotion), 5 }, { routeParam (rtNoise, fMotion), 4 }, { pBoomWidth, 60 }, { pSubWidth, 70 }, { pTailDamp, -1 }, { pCrackBright, -1 }, { pNoiseColor, -15 }, { pShepTilt, -18 }, { pBodyMaterial, 1 }, { pBodyBlend, 20 }, { pTailDiffuse, 50 }, { pTailPre, 0 } } },
            { "Sci-fi Charge",    { { pCharacter, 3 }, { pSeconds, 5.0f }, { pIntensity, 80 }, { pBright, 30 }, { pWeight, 45 }, { pTail, 2.5f }, { pGap, 0.2f }, { pOutput, -3.6 }, { routeParam (rtNoise, fMotion), 2 }, { routeParam (rtPulse, fMotion), 6 }, { routeParam (rtShep, fMotion), 3 }, { routeParam (rtScrape, fMotion), 7 }, { pTailDamp, 1 }, { pCrackBright, 1 }, { pNoiseColor, 15 }, { pShepTilt, 18 }, { pBodyMaterial, 2 }, { pBodyBlend, 30 }, { pTailDiffuse, 50 }, { pTailPre, 0 } } },
            { "Fantasy Doom",     { { pCharacter, 2 }, { pSeconds, 10.0f }, { pIntensity, 70 }, { pBright, 10 }, { pWeight, 70 }, { pTail, 7.0f }, { pGap, 0.4f }, { pOutput, -2.5 }, { routeParam (rtShep, fMotion), 2 }, { routeParam (rtTail, fMotion), 5 }, { routeParam (rtRev, fMotion), 4 }, { routeParam (rtNoise, fMotion), 2 }, { pNoiseColor, 5 }, { pShepTilt, 6 }, { pBodyMaterial, 4 }, { pBodyBlend, 25 }, { pTailDiffuse, 60 }, { pTailPre, 16 } } },
            { "Slow Dread",       { { pCharacter, 1 }, { pSeconds, 20.0f }, { pIntensity, 60 }, { pBright, -25 }, { pWeight, 70 }, { pTail, 9.0f }, { pGap, 0.9f }, { pOutput, -5.5 }, { routeParam (rtNoise, fMotion), 3 }, { routeParam (rtScrape, fMotion), 2 }, { routeParam (rtTail, fMotion), 7 }, { routeParam (rtRev, fMotion), 6 }, { pNoiseColor, -12 }, { pShepTilt, -15 }, { pBodyMaterial, 1 }, { pBodyBlend, 30 }, { pTailDiffuse, 60 }, { pTailPre, 36 } } },
            { "Short Impact",     { { pSeconds, 1.0f }, { pIntensity, 90 }, { pTail, 2.0f }, { pGap, 0.08f }, { pOutput, -3.3 }, { routeParam (rtNoise, fMotion), 4 }, { routeParam (rtRev, fMotion), 4 }, { routeParam (rtTail, fMotion), 5 }, { routeParam (rtShep, fMotion), 2 }, { pNoiseColor, 0 }, { pShepTilt, 0 }, { pTailDiffuse, 50 }, { pTailPre, 0 } } },
            { "Orbit Rise",       { { pCharacter, 3 }, { pSeconds, 6.0f }, { pIntensity, 65 }, { pBright, 10 }, { pTail, 3.5f }, { pGap, 0.3f }, { pSpread, 100 }, { pOutput, -2.7 }, { routeParam (rtNoise, fMotion), 2 }, { routeParam (rtPulse, fMotion), 6 }, { routeParam (rtShep, fMotion), 3 }, { routeParam (rtScrape, fMotion), 7 }, { pNoiseColor, 5 }, { pShepTilt, 6 }, { pBodyMaterial, 2 }, { pBodyBlend, 30 }, { pTailDiffuse, 50 }, { pTailPre, 0 } } },
            { "Trailer Slam",     { { pSeconds, 6.0f }, { pIntensity, 100 }, { pWeight, 85 }, { pTail, 6.0f }, { pGap, 0.5f }, { pOutput, -3.6 }, { routeParam (rtNoise, fMotion), 4 }, { routeParam (rtRev, fMotion), 4 }, { routeParam (rtTail, fMotion), 5 }, { routeParam (rtShep, fMotion), 2 }, { pNoiseColor, 0 }, { pShepTilt, 0 }, { pTailDiffuse, 60 }, { pTailPre, 20 } } },
            { "Wide Hall Hit",    { { pCharacter, 4 }, { pSeconds, 4.0f }, { pIntensity, 70 }, { pWeight, 55 }, { pTail, 12.0f }, { pGap, 0.3f }, { pOutput, -5.6 }, { routeParam (rtPulse, fMotion), 4 }, { routeParam (rtBody, fMotion), 1 }, { routeParam (rtTail, fMotion), 5 }, { routeParam (rtCrack, fMotion), 1 }, { pNoiseColor, 0 }, { pShepTilt, 0 }, { pBodyMaterial, 3 }, { pBodyBlend, 30 }, { pTailDiffuse, 60 }, { pTailPre, 12 } } },
            { "Front Punch",      { { pSeconds, 2.0f }, { pIntensity, 85 }, { pWeight, 60 }, { pTail, 1.5f }, { pGap, 0.12f }, { pSpread, 20 }, { pOutput, -3.9 }, { routeParam (rtNoise, fMotion), 4 }, { routeParam (rtRev, fMotion), 4 }, { routeParam (rtTail, fMotion), 5 }, { routeParam (rtShep, fMotion), 2 }, { pNoiseColor, 0 }, { pShepTilt, 0 }, { pTailDiffuse, 50 }, { pTailPre, 0 } } },
            { "Rise on the Bar",  { { pLenMode, 1 }, { pBars, 4 }, { pIntensity, 75 }, { pRiseSrc, 1 }, { pBedBuild, 55 }, { pBright, 25 }, { pTail, 4.0f }, { pGap, 0.3f }, { pOutput, -3.5 }, { routeParam (rtNoise, fMotion), 4 }, { routeParam (rtRev, fMotion), 4 }, { routeParam (rtTail, fMotion), 5 }, { routeParam (rtShep, fMotion), 2 }, { pNoiseColor, 12 }, { pShepTilt, 15 }, { pTailDiffuse, 50 }, { pTailPre, 12 } } },
            { "Two Bars Epic",    { { pCharacter, 4 }, { pLenMode, 1 }, { pBars, 2 }, { pIntensity, 85 }, { pWeight, 70 }, { pTail, 4.0f }, { pGap, 0.2f }, { pOutput, -7.3 }, { routeParam (rtPulse, fMotion), 4 }, { routeParam (rtBody, fMotion), 1 }, { routeParam (rtTail, fMotion), 5 }, { routeParam (rtCrack, fMotion), 1 }, { pNoiseColor, 0 }, { pShepTilt, 0 }, { pBodyMaterial, 3 }, { pBodyBlend, 30 }, { pTailDiffuse, 50 }, { pTailPre, 8 } } },
            { "Glass Cathedral",  { { pCharacter, 2 }, { pSeconds, 7.0f }, { pIntensity, 60 }, { pBright, 50 }, { pWeight, 35 }, { pTail, 11.0f }, { pGap, 0.45f }, { pOutput, -0.5 }, { routeParam (rtShep, fMotion), 2 }, { routeParam (rtTail, fMotion), 5 }, { routeParam (rtRev, fMotion), 4 }, { routeParam (rtNoise, fMotion), 2 }, { pTailDamp, 1 }, { pCrackBright, 1 }, { pNoiseColor, 25 }, { pShepTilt, 30 }, { pBodyMaterial, 4 }, { pBodyBlend, 25 }, { pTailDiffuse, 60 }, { pTailPre, 18 } } },
            { "Subterranean",     { { pCharacter, 5 }, { pSeconds, 15.0f }, { pIntensity, 75 }, { pBright, -60 }, { pWeight, 100 }, { pTail, 8.0f }, { pGap, 0.6f }, { pOutput, -5.7 }, { routeParam (rtRev, fMotion), 6 }, { routeParam (rtTail, fMotion), 5 }, { routeParam (rtNoise, fMotion), 4 }, { pBoomWidth, 60 }, { pSubWidth, 70 }, { pTailDamp, -1 }, { pCrackBright, -1 }, { pNoiseColor, -30 }, { pShepTilt, -36 }, { pBodyMaterial, 1 }, { pBodyBlend, 20 }, { pTailDiffuse, 60 }, { pTailPre, 24 } } },
            // ---- 1.4: Synth layers
            { "Saw Riser",        { { pSeconds, 6.0f }, { pIntensity, 65 }, { pTail, 4.0f }, { synParam (0, sfSource), 2 }, { synParam (0, sfFilter), 1 }, { synParam (0, sfCut1), 250 }, { synParam (0, sfCut2), 9000 },
                                    { synParam (0, sfPitch1), 82 }, { synParam (0, sfPitch2), 330 }, { synParam (0, sfLevel), -8 }, { pOutput, -2.7 }, { routeParam (rtNoise, fMotion), 4 }, { routeParam (rtRev, fMotion), 4 }, { routeParam (rtTail, fMotion), 5 }, { routeParam (rtShep, fMotion), 2 }, { pNoiseColor, 0 }, { pShepTilt, 0 }, { pTailDiffuse, 50 }, { pTailPre, 14 } } },
            { "Dark Square Swell", { { pCharacter, 2 }, { pSeconds, 8.0f }, { pIntensity, 50 }, { pBright, -45 }, { pHitKind, 2 }, { synParam (0, sfSource), 3 }, { synParam (0, sfFilter), 1 }, { synParam (0, sfCut1), 120 }, { synParam (0, sfCut2), 2500 },
                                    { synParam (0, sfPitch1), 55 }, { synParam (0, sfPitch2), 110 }, { synParam (0, sfLevel), -9 }, { synParam (1, sfSource), 1 }, { synParam (1, sfFilter), 2 }, { synParam (1, sfCut1), 400 }, { synParam (1, sfCut2), 5000 }, { synParam (1, sfLevel), -14 }, { pOutput, -0.8 }, { routeParam (rtShep, fMotion), 2 }, { routeParam (rtTail, fMotion), 5 }, { routeParam (rtRev, fMotion), 4 }, { routeParam (rtNoise, fMotion), 2 }, { pTailDamp, -1 }, { pCrackBright, -1 }, { pNoiseColor, -22 }, { pShepTilt, -27 }, { pBodyMaterial, 4 }, { pBodyBlend, 25 }, { pTailDiffuse, 50 }, { pTailPre, 14 } } },
            { "Noise Wash In, Boom Out", { { pSeconds, 5.0f }, { pWeight, 75 }, { synParam (0, sfSource), 1 }, { synParam (0, sfFilter), 2 }, { synParam (0, sfCut1), 300 }, { synParam (0, sfCut2), 7000 }, { synParam (0, sfRes), 55 }, { synParam (0, sfLevel), -8 },
                                    { synParam (1, sfSource), 2 }, { synParam (1, sfWhen), 1 }, { synParam (1, sfFilter), 1 }, { synParam (1, sfCut1), 4000 }, { synParam (1, sfCut2), 200 }, { synParam (1, sfPitch1), 55 }, { synParam (1, sfPitch2), 30 }, { synParam (1, sfTime), 2.5f }, { synParam (1, sfLevel), -8 }, { pOutput, -3.0 }, { routeParam (rtNoise, fMotion), 4 }, { routeParam (rtRev, fMotion), 4 }, { routeParam (rtTail, fMotion), 5 }, { routeParam (rtShep, fMotion), 2 }, { pNoiseColor, 0 }, { pShepTilt, 0 }, { pTailDiffuse, 50 }, { pTailPre, 14 } } },
            { "Your Sound, Filtered Rise", { { pCharacter, 4 }, { pSeconds, 9.0f }, { pHitKind, 1 }, { pBright, 25 }, { pOwn, 50 }, { synParam (0, sfSource), 4 }, { synParam (0, sfFilter), 1 }, { synParam (0, sfCut1), 200 }, { synParam (0, sfCut2), 12000 }, { synParam (0, sfLevel), -6 }, { pOutput, -4.6 }, { routeParam (rtPulse, fMotion), 4 }, { routeParam (rtBody, fMotion), 1 }, { routeParam (rtTail, fMotion), 5 }, { routeParam (rtCrack, fMotion), 1 }, { pNoiseColor, 12 }, { pShepTilt, 15 }, { pBodyMaterial, 3 }, { pBodyBlend, 30 }, { pTailDiffuse, 50 }, { pTailPre, 14 } } },
            { "Trailer Thick",    { { pCharacter, 0 }, { pSeconds, 6.0f }, { pIntensity, 90 }, { pWeight, 80 }, { pTail, 6.0f }, { pThick, 70 }, { pOutput, -4.7 }, { routeParam (rtNoise, fMotion), 4 }, { routeParam (rtRev, fMotion), 4 }, { routeParam (rtTail, fMotion), 5 }, { routeParam (rtShep, fMotion), 2 }, { pNoiseColor, 0 }, { pShepTilt, 0 }, { pTailDiffuse, 60 }, { pTailPre, 14 } } },
            { "Dark Thick Stinger", { { pCharacter, 1 }, { pSeconds, 3.5f }, { pIntensity, 85 }, { pBright, -25 }, { pWeight, 75 }, { pTail, 5.0f }, { pThick, 85 }, { pOutput, -6.1 }, { routeParam (rtNoise, fMotion), 3 }, { routeParam (rtScrape, fMotion), 2 }, { routeParam (rtTail, fMotion), 7 }, { routeParam (rtRev, fMotion), 6 }, { pNoiseColor, -12 }, { pShepTilt, -15 }, { pBodyMaterial, 1 }, { pBodyBlend, 30 }, { pTailDiffuse, 50 }, { pTailPre, 14 } } },
            // ---- 1.14: featured risers, impacts, tails and colours (each preset is a different sound, not a different length)
            { "Supersaw Anthem",     { { pSeconds, 8.0f }, { pIntensity, 70 }, { pBright, 20 }, { pTail, 5.0f }, { pRiseSrc, 1 }, { pRiseLevel, -3 }, { pHitSrc, 6 }, { pHitLevel, -3 }, { pBedBuild, 40 }, { pTailKind, 1 }, { pColour, 8 }, { pColourAmt, 40 }, { pOutput, -4.6 }, { routeParam (rtNoise, fMotion), 4 }, { routeParam (rtRev, fMotion), 4 }, { routeParam (rtTail, fMotion), 5 }, { routeParam (rtShep, fMotion), 2 }, { pNoiseColor, 10 }, { pShepTilt, 12 }, { pTailDiffuse, 50 }, { pTailPre, 14 } } },
            { "Ring-Mod Machine",    { { pCharacter, 3 }, { pSeconds, 5.0f }, { pIntensity, 85 }, { pTail, 3.0f }, { pRiseSrc, 2 }, { pRiseEdge, 70 }, { pHitSrc, 3 }, { pTailKind, 4 }, { pColour, 4 }, { pColourAmt, 50 }, { pBedBuild, 30 }, { pOutput, -5.7 }, { routeParam (rtNoise, fMotion), 2 }, { routeParam (rtPulse, fMotion), 6 }, { routeParam (rtShep, fMotion), 3 }, { routeParam (rtScrape, fMotion), 7 }, { pNoiseColor, 0 }, { pShepTilt, 0 }, { pBodyMaterial, 2 }, { pBodyBlend, 30 }, { pTailDiffuse, 50 }, { pTailPre, 0 } } },
            { "Braam Trailer",       { { pSeconds, 6.0f }, { pIntensity, 90 }, { pWeight, 85 }, { pTail, 6.0f }, { pRiseSrc, 3 }, { pHitSrc, 1 }, { pHitDecay, 160 }, { pBedBuild, 20 }, { pTailKind, 1 }, { pOutput, -2.9 }, { routeParam (rtNoise, fMotion), 4 }, { routeParam (rtRev, fMotion), 4 }, { routeParam (rtTail, fMotion), 5 }, { routeParam (rtShep, fMotion), 2 }, { pNoiseColor, 0 }, { pShepTilt, 0 }, { pTailDiffuse, 60 }, { pTailPre, 14 } } },
            { "Choir of the Damned", { { pCharacter, 1 }, { pSeconds, 12.0f }, { pIntensity, 70 }, { pBright, -10 }, { pTail, 7.0f }, { pRiseSrc, 4 }, { pRiseLevel, -2 }, { pHitSrc, 5 }, { pBedBuild, 25 }, { pTailKind, 1 }, { pColour, 6 }, { pColourAmt, 45 }, { pOutput, -7.5 }, { routeParam (rtNoise, fMotion), 3 }, { routeParam (rtScrape, fMotion), 2 }, { routeParam (rtTail, fMotion), 7 }, { routeParam (rtRev, fMotion), 6 }, { pNoiseColor, -5 }, { pShepTilt, -6 }, { pBodyMaterial, 1 }, { pBodyBlend, 30 }, { pTailDiffuse, 60 }, { pTailPre, 14 } } },
            { "Granular Tension",    { { pCharacter, 3 }, { pSeconds, 9.0f }, { pIntensity, 60 }, { pTail, 4.0f }, { pRiseSrc, 5 }, { pRiseGate, 1 }, { pHitSrc, 7 }, { pBedBuild, 0 }, { pTailKind, 6 }, { pColour, 2 }, { pColourAmt, 40 }, { pOutput, -0.6 }, { routeParam (rtNoise, fMotion), 2 }, { routeParam (rtPulse, fMotion), 6 }, { routeParam (rtShep, fMotion), 3 }, { routeParam (rtScrape, fMotion), 7 }, { pNoiseColor, 0 }, { pShepTilt, 0 }, { pBodyMaterial, 2 }, { pBodyBlend, 30 }, { pTailDiffuse, 50 }, { pTailPre, 14 } } },
            { "Air Raid",            { { pCharacter, 1 }, { pSeconds, 7.0f }, { pIntensity, 80 }, { pTail, 5.0f }, { pRiseSrc, 6 }, { pRisePitch, -5 }, { pHitSrc, 4 }, { pBedBuild, 30 }, { pTailKind, 5 }, { pOutput, -3.8 }, { routeParam (rtNoise, fMotion), 3 }, { routeParam (rtScrape, fMotion), 2 }, { routeParam (rtTail, fMotion), 7 }, { routeParam (rtRev, fMotion), 6 }, { pNoiseColor, 0 }, { pShepTilt, 0 }, { pBodyMaterial, 1 }, { pBodyBlend, 30 }, { pTailDiffuse, 50 }, { pTailPre, 14 } } },
            { "Heartbeat Countdown", { { pCharacter, 1 }, { pSeconds, 10.0f }, { pIntensity, 65 }, { pBright, -30 }, { pTail, 3.0f }, { pRiseSrc, 7 }, { pHitSrc, 8 }, { pBedBuild, 15 }, { pTailKind, 2 }, { pColour, 7 }, { pColourAmt, 40 }, { pOutput, -0.9 }, { routeParam (rtNoise, fMotion), 3 }, { routeParam (rtScrape, fMotion), 2 }, { routeParam (rtTail, fMotion), 7 }, { routeParam (rtRev, fMotion), 6 }, { pTailDamp, -1 }, { pCrackBright, -1 }, { pNoiseColor, -15 }, { pShepTilt, -18 }, { pBodyMaterial, 1 }, { pBodyBlend, 30 }, { pTailDiffuse, 50 }, { pTailPre, 0 } } },
            { "String Dread",        { { pCharacter, 2 }, { pSeconds, 8.0f }, { pIntensity, 60 }, { pTail, 6.0f }, { pRiseSrc, 8 }, { pRiseGate, 2 }, { pHitSrc, 6 }, { pHitPitch, -7 }, { pBedBuild, 20 }, { pTailKind, 1 }, { pOutput, -3.7 }, { routeParam (rtShep, fMotion), 2 }, { routeParam (rtTail, fMotion), 5 }, { routeParam (rtRev, fMotion), 4 }, { routeParam (rtNoise, fMotion), 2 }, { pNoiseColor, 0 }, { pShepTilt, 0 }, { pBodyMaterial, 4 }, { pBodyBlend, 25 }, { pTailDiffuse, 60 }, { pTailPre, 14 } } },
            { "Whoosh and Punch",    { { pSeconds, 2.0f }, { pIntensity, 85 }, { pTail, 1.5f }, { pGap, 0.1f }, { pRiseSrc, 9 }, { pHitSrc, 8 }, { pBedBuild, 0 }, { pBedHit, 30 }, { pTailKind, 2 }, { pOutput, -6.1 }, { routeParam (rtNoise, fMotion), 4 }, { routeParam (rtRev, fMotion), 4 }, { routeParam (rtTail, fMotion), 5 }, { routeParam (rtShep, fMotion), 2 }, { pNoiseColor, 0 }, { pShepTilt, 0 }, { pTailDiffuse, 50 }, { pTailPre, 0 } } },
            { "Laser Charge Shot",   { { pCharacter, 3 }, { pSeconds, 4.0f }, { pIntensity, 75 }, { pBright, 30 }, { pTail, 2.5f }, { pRiseSrc, 10 }, { pHitSrc, 13 }, { pBedBuild, 0 }, { pBedHit, 20 }, { pTailKind, 6 }, { pColour, 3 }, { pColourAmt, 35 }, { pOutput, -3.7 }, { routeParam (rtNoise, fMotion), 2 }, { routeParam (rtPulse, fMotion), 6 }, { routeParam (rtShep, fMotion), 3 }, { routeParam (rtScrape, fMotion), 7 }, { pTailDamp, 1 }, { pCrackBright, 1 }, { pNoiseColor, 15 }, { pShepTilt, 18 }, { pBodyMaterial, 2 }, { pBodyBlend, 30 }, { pTailDiffuse, 50 }, { pTailPre, 0 } } },
            { "Slide Whistle Gag",   { { pCharacter, 2 }, { pSeconds, 3.0f }, { pIntensity, 60 }, { pTail, 1.5f }, { pGap, 0.15f }, { pRiseSrc, 11 }, { pHitSrc, 11 }, { pBedBuild, 0 }, { pBedHit, 0 }, { pTailKind, 2 }, { pOutput, -3.1 }, { routeParam (rtShep, fMotion), 2 }, { routeParam (rtTail, fMotion), 5 }, { routeParam (rtRev, fMotion), 4 }, { routeParam (rtNoise, fMotion), 2 }, { pNoiseColor, 0 }, { pShepTilt, 0 }, { pBodyMaterial, 4 }, { pBodyBlend, 25 }, { pTailDiffuse, 50 }, { pTailPre, 0 } } },
            { "Clock Tower",         { { pCharacter, 1 }, { pSeconds, 14.0f }, { pIntensity, 60 }, { pBright, -10 }, { pTail, 6.0f }, { pRiseSrc, 12 }, { pRiseGate, 3 }, { pHitSrc, 3 }, { pHitPitch, -5 }, { pBedBuild, 20 }, { pTailKind, 4 }, { pOutput, 6.0 }, { routeParam (rtNoise, fMotion), 3 }, { routeParam (rtScrape, fMotion), 2 }, { routeParam (rtTail, fMotion), 7 }, { routeParam (rtRev, fMotion), 6 }, { pNoiseColor, -5 }, { pShepTilt, -6 }, { pBodyMaterial, 1 }, { pBodyBlend, 30 }, { pTailDiffuse, 60 }, { pTailPre, 14 } } },
            { "Reverse Cymbal Lift", { { pSeconds, 4.0f }, { pIntensity, 70 }, { pBright, 30 }, { pTail, 3.0f }, { pRiseSrc, 13 }, { pHitSrc, 1 }, { pBedBuild, 0 }, { pBedHit, 60 }, { pOutput, -5.1 }, { routeParam (rtNoise, fMotion), 4 }, { routeParam (rtRev, fMotion), 4 }, { routeParam (rtTail, fMotion), 5 }, { routeParam (rtShep, fMotion), 2 }, { pTailDamp, 1 }, { pCrackBright, 1 }, { pNoiseColor, 15 }, { pShepTilt, 18 }, { pTailDiffuse, 50 }, { pTailPre, 0 } } },
            { "Tension Drone",       { { pCharacter, 1 }, { pSeconds, 20.0f }, { pIntensity, 55 }, { pBright, -35 }, { pWeight, 80 }, { pTail, 9.0f }, { pGap, 0.8f }, { pRiseSrc, 14 }, { pHitSrc, 15 }, { pBedBuild, 10 }, { pTailKind, 8 }, { pOutput, 0.8 }, { routeParam (rtNoise, fMotion), 3 }, { routeParam (rtScrape, fMotion), 2 }, { routeParam (rtTail, fMotion), 7 }, { routeParam (rtRev, fMotion), 6 }, { pTailDamp, -1 }, { pCrackBright, -1 }, { pNoiseColor, -18 }, { pShepTilt, -21 }, { pBodyMaterial, 1 }, { pBodyBlend, 30 }, { pTailDiffuse, 60 }, { pTailPre, 32 } } },
            { "Engine Rev",          { { pCharacter, 4 }, { pSeconds, 5.0f }, { pIntensity, 85 }, { pTail, 4.0f }, { pRiseSrc, 15 }, { pRiseEdge, 70 }, { pHitSrc, 4 }, { pHitDecay, 70 }, { pBedBuild, 0 }, { pTailKind, 5 }, { pColour, 4 }, { pColourAmt, 30 }, { pOutput, -2.7 }, { routeParam (rtPulse, fMotion), 4 }, { routeParam (rtBody, fMotion), 1 }, { routeParam (rtTail, fMotion), 5 }, { routeParam (rtCrack, fMotion), 1 }, { pNoiseColor, 0 }, { pShepTilt, 0 }, { pBodyMaterial, 3 }, { pBodyBlend, 30 }, { pTailDiffuse, 50 }, { pTailPre, 14 } } },
            { "Gunshot, Dry",        { { pSeconds, 0.5f }, { pIntensity, 95 }, { pTail, 1.2f }, { pGap, 0.0f }, { pHitSrc, 9 }, { pBedBuild, 0 }, { pBedHit, 0 }, { pTailKind, 2 }, { pOutput, 3.5 }, { routeParam (rtNoise, fMotion), 4 }, { routeParam (rtRev, fMotion), 4 }, { routeParam (rtTail, fMotion), 5 }, { routeParam (rtShep, fMotion), 2 }, { pNoiseColor, 0 }, { pShepTilt, 0 }, { pTailDiffuse, 50 }, { pTailPre, 0 } } },
            { "Gunshot, Canyon",     { { pSeconds, 0.5f }, { pIntensity, 95 }, { pTail, 5.0f }, { pGap, 0.0f }, { pHitSrc, 9 }, { pHitPitch, -3 }, { pBedBuild, 0 }, { pBedHit, 0 }, { pTailKind, 6 }, { pOutput, 3.2 }, { routeParam (rtNoise, fMotion), 4 }, { routeParam (rtRev, fMotion), 4 }, { routeParam (rtTail, fMotion), 5 }, { routeParam (rtShep, fMotion), 2 }, { pNoiseColor, 0 }, { pShepTilt, 0 }, { pTailDiffuse, 50 }, { pTailPre, 0 } } },
            { "Stone Crumble",       { { pSeconds, 0.5f }, { pIntensity, 80 }, { pTail, 4.0f }, { pGap, 0.0f }, { pHitSrc, 10 }, { pBedBuild, 0 }, { pBedHit, 25 }, { pTailKind, 5 }, { pOutput, -7.7 }, { routeParam (rtNoise, fMotion), 4 }, { routeParam (rtRev, fMotion), 4 }, { routeParam (rtTail, fMotion), 5 }, { routeParam (rtShep, fMotion), 2 }, { pNoiseColor, 0 }, { pShepTilt, 0 }, { pTailDiffuse, 50 }, { pTailPre, 0 } } },
            { "UI Ping",             { { pSeconds, 0.5f }, { pIntensity, 60 }, { pBright, 20 }, { pTail, 0.8f }, { pGap, 0.0f }, { pHitSrc, 12 }, { pHitLevel, -3 }, { pBedBuild, 0 }, { pBedHit, 0 }, { pTailKind, 2 }, { pOutput, -5.6 }, { routeParam (rtNoise, fMotion), 4 }, { routeParam (rtRev, fMotion), 4 }, { routeParam (rtTail, fMotion), 5 }, { routeParam (rtShep, fMotion), 2 }, { pNoiseColor, 10 }, { pShepTilt, 12 }, { pTailDiffuse, 50 }, { pTailPre, 0 } } },
            { "Glass Shatter",       { { pSeconds, 0.5f }, { pIntensity, 85 }, { pBright, 40 }, { pTail, 3.5f }, { pGap, 0.0f }, { pHitSrc, 14 }, { pBedBuild, 0 }, { pBedHit, 20 }, { pTailKind, 5 }, { pOutput, 4.2 }, { routeParam (rtNoise, fMotion), 4 }, { routeParam (rtRev, fMotion), 4 }, { routeParam (rtTail, fMotion), 5 }, { routeParam (rtShep, fMotion), 2 }, { pTailDamp, 1 }, { pCrackBright, 1 }, { pNoiseColor, 20 }, { pShepTilt, 24 }, { pTailDiffuse, 50 }, { pTailPre, 0 } } },
            { "Thunder Roll",        { { pSeconds, 0.5f }, { pIntensity, 85 }, { pBright, -20 }, { pWeight, 85 }, { pTail, 10.0f }, { pGap, 0.0f }, { pHitSrc, 15 }, { pBedBuild, 0 }, { pBedHit, 0 }, { pTailKind, 8 }, { pColour, 7 }, { pColourAmt, 30 }, { pOutput, -4.9 }, { routeParam (rtNoise, fMotion), 4 }, { routeParam (rtRev, fMotion), 4 }, { routeParam (rtTail, fMotion), 5 }, { routeParam (rtShep, fMotion), 2 }, { pNoiseColor, -10 }, { pShepTilt, -12 }, { pTailDiffuse, 60 }, { pTailPre, 0 } } },
            { "War Drum Call",       { { pCharacter, 4 }, { pSeconds, 6.0f }, { pIntensity, 80 }, { pWeight, 80 }, { pTail, 4.0f }, { pRiseSrc, 7 }, { pRisePitch, -7 }, { pRiseGate, 3 }, { pHitSrc, 16 }, { pBedBuild, 25 }, { pTailKind, 6 }, { pOutput, 0.7 }, { routeParam (rtPulse, fMotion), 4 }, { routeParam (rtBody, fMotion), 1 }, { routeParam (rtTail, fMotion), 5 }, { routeParam (rtCrack, fMotion), 1 }, { pNoiseColor, 0 }, { pShepTilt, 0 }, { pBodyMaterial, 3 }, { pBodyBlend, 30 }, { pTailDiffuse, 50 }, { pTailPre, 14 } } },
            { "Door Slam",           { { pSeconds, 0.5f }, { pIntensity, 85 }, { pTail, 2.0f }, { pGap, 0.0f }, { pHitSrc, 5 }, { pBedBuild, 0 }, { pBedHit, 0 }, { pTailKind, 2 }, { pOutput, 0.7 }, { routeParam (rtNoise, fMotion), 4 }, { routeParam (rtRev, fMotion), 4 }, { routeParam (rtTail, fMotion), 5 }, { routeParam (rtShep, fMotion), 2 }, { pNoiseColor, 0 }, { pShepTilt, 0 }, { pTailDiffuse, 50 }, { pTailPre, 0 } } },
            { "Hammer on Anvil",     { { pSeconds, 0.5f }, { pIntensity, 80 }, { pBright, 25 }, { pTail, 3.0f }, { pGap, 0.0f }, { pHitSrc, 2 }, { pBedBuild, 0 }, { pBedHit, 0 }, { pTailKind, 4 }, { pOutput, 5.6 }, { routeParam (rtNoise, fMotion), 4 }, { routeParam (rtRev, fMotion), 4 }, { routeParam (rtTail, fMotion), 5 }, { routeParam (rtShep, fMotion), 2 }, { pNoiseColor, 12 }, { pShepTilt, 15 }, { pTailDiffuse, 50 }, { pTailPre, 0 } } },
            { "Reverse Suck Drop",   { { pCharacter, 5 }, { pSeconds, 5.0f }, { pIntensity, 85 }, { pBright, -20 }, { pWeight, 95 }, { pTail, 4.0f }, { pRiseSrc, 9 }, { pRiseEdge, 30 }, { pHitSrc, 1 }, { pBedBuild, 30 }, { pTailKind, 3 }, { pOutput, -3.9 }, { routeParam (rtRev, fMotion), 6 }, { routeParam (rtTail, fMotion), 5 }, { routeParam (rtNoise, fMotion), 4 }, { pBoomWidth, 60 }, { pSubWidth, 70 }, { pNoiseColor, -10 }, { pShepTilt, -12 }, { pBodyMaterial, 1 }, { pBodyBlend, 20 }, { pTailDiffuse, 50 }, { pTailPre, 14 } } },
            { "Radio Apocalypse",    { { pCharacter, 1 }, { pSeconds, 9.0f }, { pIntensity, 75 }, { pTail, 5.0f }, { pRiseSrc, 6 }, { pRisePitch, 3 }, { pRiseGate, 2 }, { pHitSrc, 4 }, { pBedBuild, 20 }, { pColour, 5 }, { pColourAmt, 75 }, { pOutput, -7.2 }, { routeParam (rtNoise, fMotion), 3 }, { routeParam (rtScrape, fMotion), 2 }, { routeParam (rtTail, fMotion), 7 }, { routeParam (rtRev, fMotion), 6 }, { pNoiseColor, 0 }, { pShepTilt, 0 }, { pBodyMaterial, 1 }, { pBodyBlend, 30 }, { pTailDiffuse, 50 }, { pTailPre, 14 } } },
            { "Tape Epic",           { { pCharacter, 4 }, { pSeconds, 10.0f }, { pIntensity, 80 }, { pWeight, 75 }, { pTail, 5.0f }, { pRiseSrc, 8 }, { pHitSrc, 16 }, { pHitPitch, -4 }, { pBedBuild, 30 }, { pTailKind, 1 }, { pColour, 1 }, { pColourAmt, 70 }, { pOutput, -11.2 }, { routeParam (rtPulse, fMotion), 4 }, { routeParam (rtBody, fMotion), 1 }, { routeParam (rtTail, fMotion), 5 }, { routeParam (rtCrack, fMotion), 1 }, { pNoiseColor, 0 }, { pShepTilt, 0 }, { pBodyMaterial, 3 }, { pBodyBlend, 30 }, { pTailDiffuse, 50 }, { pTailPre, 14 } } },
            { "Crushed Trailer",     { { pSeconds, 6.0f }, { pIntensity, 100 }, { pWeight, 80 }, { pTail, 4.0f }, { pRiseSrc, 3 }, { pRisePitch, 5 }, { pHitSrc, 1 }, { pHitDecay, 70 }, { pBedBuild, 30 }, { pTailKind, 7 }, { pColour, 2 }, { pColourAmt, 85 }, { pOutput, -3.3 }, { routeParam (rtNoise, fMotion), 4 }, { routeParam (rtRev, fMotion), 4 }, { routeParam (rtTail, fMotion), 5 }, { routeParam (rtShep, fMotion), 2 }, { pNoiseColor, 0 }, { pShepTilt, 0 }, { pTailDiffuse, 50 }, { pTailPre, 14 } } },
            { "Alien Ring",          { { pCharacter, 3 }, { pSeconds, 7.0f }, { pIntensity, 70 }, { pBright, 20 }, { pTail, 5.0f }, { pRiseSrc, 2 }, { pRisePitch, 7 }, { pHitSrc, 13 }, { pHitPitch, -7 }, { pBedBuild, 15 }, { pTailKind, 4 }, { pColour, 3 }, { pColourAmt, 90 }, { pOutput, -5.5 }, { routeParam (rtNoise, fMotion), 2 }, { routeParam (rtPulse, fMotion), 6 }, { routeParam (rtShep, fMotion), 3 }, { routeParam (rtScrape, fMotion), 7 }, { pNoiseColor, 10 }, { pShepTilt, 12 }, { pBodyMaterial, 2 }, { pBodyBlend, 30 }, { pTailDiffuse, 50 }, { pTailPre, 14 } } },
            { "Grind Machine",       { { pCharacter, 3 }, { pSeconds, 8.0f }, { pIntensity, 90 }, { pBright, -15 }, { pWeight, 75 }, { pTail, 3.0f }, { pRiseSrc, 15 }, { pRisePitch, -7 }, { pHitSrc, 3 }, { pBedBuild, 20 }, { pTailKind, 7 }, { pColour, 4 }, { pColourAmt, 90 }, { pOutput, -7.2 }, { routeParam (rtNoise, fMotion), 2 }, { routeParam (rtPulse, fMotion), 6 }, { routeParam (rtShep, fMotion), 3 }, { routeParam (rtScrape, fMotion), 7 }, { pNoiseColor, -8 }, { pShepTilt, -9 }, { pBodyMaterial, 2 }, { pBodyBlend, 30 }, { pTailDiffuse, 50 }, { pTailPre, 0 } } },
            { "Haunted Wobble",      { { pCharacter, 1 }, { pSeconds, 11.0f }, { pIntensity, 55 }, { pBright, -15 }, { pTail, 7.0f }, { pRiseSrc, 4 }, { pRisePitch, -3 }, { pHitSrc, 5 }, { pHitPitch, 5 }, { pBedBuild, 10 }, { pTailKind, 6 }, { pColour, 6 }, { pColourAmt, 85 }, { pOutput, -7.2 }, { routeParam (rtNoise, fMotion), 3 }, { routeParam (rtScrape, fMotion), 2 }, { routeParam (rtTail, fMotion), 7 }, { routeParam (rtRev, fMotion), 6 }, { pNoiseColor, -8 }, { pShepTilt, -9 }, { pBodyMaterial, 1 }, { pBodyBlend, 30 }, { pTailDiffuse, 60 }, { pTailPre, 14 } } },
            { "Underwater Muffle",   { { pCharacter, 5 }, { pSeconds, 8.0f }, { pIntensity, 70 }, { pBright, -50 }, { pWeight, 90 }, { pTail, 6.0f }, { pRiseSrc, 14 }, { pHitSrc, 1 }, { pBedBuild, 30 }, { pTailKind, 8 }, { pColour, 7 }, { pColourAmt, 90 }, { pOutput, -3.1 }, { routeParam (rtRev, fMotion), 6 }, { routeParam (rtTail, fMotion), 5 }, { routeParam (rtNoise, fMotion), 4 }, { pBoomWidth, 60 }, { pSubWidth, 70 }, { pTailDamp, -1 }, { pCrackBright, -1 }, { pNoiseColor, -25 }, { pShepTilt, -30 }, { pBodyMaterial, 1 }, { pBodyBlend, 20 }, { pTailDiffuse, 60 }, { pTailPre, 14 } } },
            { "Bright Air Lift",     { { pCharacter, 2 }, { pSeconds, 6.0f }, { pIntensity, 55 }, { pBright, 50 }, { pWeight, 30 }, { pTail, 6.0f }, { pRiseSrc, 1 }, { pRisePitch, 12 }, { pHitSrc, 12 }, { pHitPitch, 7 }, { pBedBuild, 30 }, { pTailKind, 1 }, { pColour, 8 }, { pColourAmt, 90 }, { pOutput, -12.0 }, { routeParam (rtShep, fMotion), 2 }, { routeParam (rtTail, fMotion), 5 }, { routeParam (rtRev, fMotion), 4 }, { routeParam (rtNoise, fMotion), 2 }, { pTailDamp, 1 }, { pCrackBright, 1 }, { pNoiseColor, 25 }, { pShepTilt, 30 }, { pBodyMaterial, 4 }, { pBodyBlend, 25 }, { pTailDiffuse, 60 }, { pTailPre, 14 } } },
            { "Echo Chamber Hit",    { { pSeconds, 3.0f }, { pIntensity, 80 }, { pTail, 6.0f }, { pHitSrc, 8 }, { pHitDecay, 80 }, { pBedBuild, 40 }, { pBedHit, 50 }, { pTailKind, 6 }, { pOutput, 2.5 }, { routeParam (rtNoise, fMotion), 4 }, { routeParam (rtRev, fMotion), 4 }, { routeParam (rtTail, fMotion), 5 }, { routeParam (rtShep, fMotion), 2 }, { pNoiseColor, 0 }, { pShepTilt, 0 }, { pTailDiffuse, 60 }, { pTailPre, 14 } } },
            { "Gated Wall",          { { pCharacter, 4 }, { pSeconds, 4.0f }, { pIntensity, 90 }, { pTail, 4.0f }, { pHitSrc, 16 }, { pHitDecay, 60 }, { pBedBuild, 30 }, { pTailKind, 7 }, { pOutput, 0.4 }, { routeParam (rtPulse, fMotion), 4 }, { routeParam (rtBody, fMotion), 1 }, { routeParam (rtTail, fMotion), 5 }, { routeParam (rtCrack, fMotion), 1 }, { pNoiseColor, 0 }, { pShepTilt, 0 }, { pBodyMaterial, 3 }, { pBodyBlend, 30 }, { pTailDiffuse, 50 }, { pTailPre, 14 } } },
            { "Rumble Under",        { { pCharacter, 5 }, { pSeconds, 6.0f }, { pIntensity, 80 }, { pBright, -45 }, { pWeight, 100 }, { pTail, 8.0f }, { pHitSrc, 15 }, { pHitPitch, -7 }, { pBedBuild, 40 }, { pTailKind, 8 }, { pOutput, -1.0 }, { routeParam (rtRev, fMotion), 6 }, { routeParam (rtTail, fMotion), 5 }, { routeParam (rtNoise, fMotion), 4 }, { pBoomWidth, 60 }, { pSubWidth, 70 }, { pTailDamp, -1 }, { pCrackBright, -1 }, { pNoiseColor, -22 }, { pShepTilt, -27 }, { pBodyMaterial, 1 }, { pBodyBlend, 20 }, { pTailDiffuse, 60 }, { pTailPre, 14 } } },
            { "Metal Debris",        { { pCharacter, 3 }, { pSeconds, 3.0f }, { pIntensity, 85 }, { pTail, 5.0f }, { pHitSrc, 3 }, { pHitPitch, 5 }, { pBedBuild, 30 }, { pTailKind, 5 }, { pColour, 4 }, { pColourAmt, 40 }, { pOutput, -1.5 }, { routeParam (rtNoise, fMotion), 2 }, { routeParam (rtPulse, fMotion), 6 }, { routeParam (rtShep, fMotion), 3 }, { routeParam (rtScrape, fMotion), 7 }, { pNoiseColor, 0 }, { pShepTilt, 0 }, { pBodyMaterial, 2 }, { pBodyBlend, 30 }, { pTailDiffuse, 50 }, { pTailPre, 14 } } },
            { "Orchestral Doom",     { { pCharacter, 2 }, { pSeconds, 10.0f }, { pIntensity, 80 }, { pBright, -15 }, { pWeight, 80 }, { pTail, 9.0f }, { pRiseSrc, 4 }, { pRiseGate, 3 }, { pHitSrc, 1 }, { pHitPitch, -5 }, { pBedBuild, 20 }, { pTailKind, 8 }, { pOutput, -6.4 }, { routeParam (rtShep, fMotion), 2 }, { routeParam (rtTail, fMotion), 5 }, { routeParam (rtRev, fMotion), 4 }, { routeParam (rtNoise, fMotion), 2 }, { pNoiseColor, -8 }, { pShepTilt, -9 }, { pBodyMaterial, 4 }, { pBodyBlend, 25 }, { pTailDiffuse, 60 }, { pTailPre, 14 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pCharacter: return "The kind of rise and impact. It sets which layers carry the build, the shape of the build and what the hit is made of. "
                                    "Cinematic: a smooth, accelerating rise. Horror: a build that never resolves: detuned cluster voices drift upward and a dissonance joins at the top, then the hit is low and wrong. "
                                    "Fantasy: a shimmering stepped rise with bell arpeggios and a chime on top of the hit. Sci-fi: stepped filter sweeps and sequenced, bit-crushed pulses. "
                                    "Epic Drums: a drum that adds a hit every bar and rolls into the hit (host tempo in Bars mode, 120 BPM in Seconds mode). Bass Drop: a sub-led build with the filter closing and a riser, then true silence and a heavy drop.";
            case pLenMode:   return "Length in seconds, or in bars of the host tempo (4/4).";
            case pSeconds:   return "Time from the start to the hit (0.5 to 30 s). The hit lands exactly here.";
            case pBars:      return "Time from the start to the hit in bars of the host tempo (4/4). Used when Length unit is Bars.";
            case pIntensity: return "How big, dense and loud: the build gets thicker and the hit harder.";
            case pBright:    return "Dark to bright: the colour of the noise, the crack, the metal and the tail.";
            case pWeight:    return "How deep and long the boom is, and how much body the hit has.";
            case pTail:      return "How long the hit rings after it lands. The file ends at the end of the tail.";
            case pGap:       return "The silent inhale just before the hit: the build cuts, a short reverse wash pulls in, then silence, then the hit. 0 runs the build straight into the hit.";
            case pSpread:    return "How wide and active the surround is: the orbits, the rise from the rears, the wide reverse swell and the opening tail. Low is a front-focused hit; stereo and 5.1 / 7.1 all follow it.";
            case pOwn:       return "Level of your own sound (ARM INPUT, or drop a file) layered into the hit. Nothing happens without a sound.";
            case pFormat:    return "Channel layout of the file you drag out: Stereo, Binaural, 5.1 or 7.1. Auto follows the track's layout (or Headphones).";
            case pFollow:    return "Start the sound when the host starts playing, and stop it when the host stops.";
            case pOutput:    return "Output level of the sound (and the file).";
            case pCeiling:   return "Maximum output level (look-ahead limiter).";
            case pSubWidth:  return "Front width of the sub swell. The sub and the boom live in the front left / right and the LFE only; they cannot be routed round the room, only narrowed towards the centre.";
            case pBoomWidth: return "Front width of the boom. The sub and the boom live in the front left / right and the LFE only; they cannot be routed round the room, only narrowed towards the centre.";
            case pNoiseColor: return "Colour of the noise that is swept: negative is darker (pink, brown), 0 is the composed white noise, positive is brighter and thinner.";
            case pNoiseCut1: return "Where the filter sweep starts, in octaves from the Character's own start (0 = as composed).";
            case pNoiseCut2: return "Where the filter sweep ends at the hit, in octaves from the Character's own end (0 = as composed).";
            case pNoiseRes: return "Resonance (Q) of the sweeping band-pass. 0 is as composed; higher whistles, lower is a plain wash.";
            case pNoiseCurve: return "Shape of the sweep over time. 0 is as composed; positive stays low and opens late, negative opens early.";
            case pNoiseOrbit: return "How fast the two noise sources circle you as the build speeds up (0 = as composed).";
            case pNoiseDrive: return "Saturation on the swept noise: thicker, harder, more compressed.";
            case pShepVoices: return "How many octave-spaced voices make the endless rise (3 to 8). More is smoother and denser.";
            case pShepSpacing: return "Distance between the voices in octaves (100 % = one octave). Smaller is a tighter chord, larger a hollow one.";
            case pShepClimb: return "How many octaves the rise climbs over the build (100 % = as composed, 0 % holds still).";
            case pShepWave: return "Waveform: negative towards a pure sine, positive towards a bright saw-like buzz (0 = as composed).";
            case pShepAccel: return "How the climb speeds up. Positive stays slow and rushes at the end, negative climbs early (0 = as composed).";
            case pShepTilt: return "Brightness of the rise: positive favours the high voices, negative the low ones.";
            case pShepPartner: return "Level of the second voice a fixed interval above each voice (the fifth, the minor second ...). 0 removes it; Characters without a partner get one when Interval is not 0.";
            case pShepInterval: return "Moves the partner voice by semitones from the Character's own interval.";
            case pPulseKind: return "The sound of each pulse: Character (as composed), Thump, Tick, Pitched or Bell.";
            case pPulseRate1: return "Pulse rate at the start of the build, in octaves from the Character's own (0 = as composed). Epic Drums follows the tempo grid instead.";
            case pPulseRate2: return "Pulse rate just before the hit, in octaves from the Character's own (0 = as composed).";
            case pPulseCurve: return "How the pulse rate accelerates. Positive stays slow and rushes at the end, negative speeds up early.";
            case pPulsePitch: return "Pitch of the pulses in semitones from the Character's own.";
            case pPulseDecay: return "Length of each pulse: short ticks to long booms.";
            case pPulseDrop: return "How far a thump falls in pitch (2 x = one octave, as composed).";
            case pPulseDrive: return "Saturation on the pulses.";
            case pRevSize: return "Room size of the reverb the reverse swell is made from (1.5 = as composed).";
            case pRevDecay: return "How long that reverb rings before it is reversed: longer is a slower, smoother swell.";
            case pRevLength: return "How much of the build the swell covers, counted back from the hit (100 % = the whole build, up to 4 s).";
            case pRevTone: return "Colour of the burst the swell is made from, in octaves (negative is a dark rumble, positive a cymbal hiss).";
            case pRevDamp: return "Brightness of the reverb, in octaves from the Character's own: lower is darker and duller.";
            case pRevThump: return "Level of the low thump inside the swell.";
            case pRevPitch: return "Pitch of the low thump inside the swell (60 Hz as composed).";
            case pRevCurve: return "Shape of the swell's rise. Positive stays quiet and surges at the end, negative swells early.";
            case pSubF1: return "Pitch of the sub swell at the start of the build.";
            case pSubF2: return "Pitch of the sub swell at the hit.";
            case pSubCurve: return "How the sub glides from the start to the end pitch: above 1 stays low and climbs late.";
            case pSubRise: return "How the sub swell grows. Positive stays quiet and surges at the end, negative swells early.";
            case pSubHarm: return "Level of the second harmonic: more makes the sub audible on small speakers.";
            case pSubShape: return "Wave shape: 0 is a sine, higher adds odd harmonics towards a square-ish growl.";
            case pSubDrive: return "Saturation on the sub swell.";
            case pScrapePitch: return "Pitch of the scrape in semitones from the Character's own.";
            case pScrapeClimb: return "How far the scrape rises in pitch over the build (100 % = as composed, 0 % stays put).";
            case pScrapeGrit: return "Roughness of the scraping noise: higher is spikier, like stone or gravel.";
            case pScrapeSpeed: return "How fast the stroke chatters as the build speeds up (0 = as composed).";
            case pScrapeRes: return "How long the metal rings after each grain: higher is a singing scrape, lower a dry rasp.";
            case pScrapeMetal: return "How inharmonic the metal is: 0 is one clean note, 100 % as composed, 200 % clangy.";
            case pScrapeGate: return "How much the scrape stops and starts: 100 % chatters as composed, 0 % is a continuous drone.";
            case pScrapeDrive: return "Saturation on the scrape.";
            case pBoomF1: return "Starting pitch of the boom's drop, in semitones from the Character's own (Weight still moves it).";
            case pBoomF2: return "Where the boom's pitch settles, in semitones from the Character's own.";
            case pBoomDropTime: return "How quickly the pitch falls from start to end: lower is a sharper punch, higher a long slide.";
            case pBoomDecay: return "How long the boom rings: shorter is a tight thud, longer a lingering rumble.";
            case pBoomClick: return "A short beater click at the very start of the boom.";
            case pBoomHarm: return "Level of the boom's upper harmonics: lower is a pure sub, higher a harder knock.";
            case pBoomSat: return "Saturation on the boom: warmer and louder at the low end.";
            case pCrackLen: return "How long the crack lasts: short snaps to a long splash.";
            case pCrackBright: return "Brightness of the crack, in octaves from the composed colour.";
            case pCrackColor: return "Colour of the crack's noise: negative is darker and rounder, positive is thin and hissy.";
            case pCrackSnap: return "A very short, sharp click on top of the crack.";
            case pCrackBody: return "Level of the slower second half of the crack (the splash behind the snap).";
            case pCrackBurst: return "Level of the pressure burst in the surround speakers that goes with the crack.";
            case pCrackDrive: return "Saturation on the crack.";
            case pBodyMaterial: return "What the body is struck from: Character (as composed), Stone, Metal, Drum or Glass.";
            case pBodyPitch: return "Tuning of the body in semitones from the Character's own.";
            case pBodyDecay: return "How long the body rings.";
            case pBodyDamp: return "How quickly the higher modes die away: higher is a duller, shorter body, lower a ringing metallic one.";
            case pBodyStretch: return "Stretches or squeezes the spacing of the modes: below 100 % is more harmonic, above is more bell-like and out of tune.";
            case pBodyBlend: return "Mixes in the next material along (Stone to Metal to Drum to Glass to Stone) for hybrid sounds.";
            case pBodySoft: return "Softness of the mallet: higher is a muffled thump, 0 is the composed hard strike.";
            case pBodyModes: return "How many resonant modes ring (2 to 10): fewer is simpler and cleaner.";
            case pTailSize: return "Size of the reverb room that carries the tail.";
            case pTailDecay: return "How long the room rings, as a share of the Tail length.";
            case pTailDamp: return "Brightness of the tail, in octaves from the Character's own: lower is darker.";
            case pTailPre: return "Delay before the tail starts after the hit.";
            case pTailDiffuse: return "How smeared the echoes are: low is grainy, high is a smooth wash.";
            case pTailHpf: return "Low cut on what feeds the tail (keeps the sub out of the reverb).";
            case pTailMod: return "Movement of the reverb lines: more is shimmering and lush, 0 is static.";
            case pTailBloom: return "How slowly the tail opens from the front to the whole room.";
            case pHitKind: return "The kind of hit: Slam (as composed), Impact (shorter and punchier, more crack, less sub), Rumble (long, low, little crack), Stinger (a high metallic ring over a short boom) or Silence then drop (a short dry silence, then a heavy sub drop with no crack).";
            case pLoudTarget: return "Level the finished render lands on: a peak level or an integrated loudness (ITU-R BS.1770, gated). The look-ahead limiter stays at the Ceiling, so the file never goes above it. Off keeps the Output control. With a target, Output is not used.";
            case pThick: return "Makes the whole render thicker and more cinematic: a parallel squash that fills the gaps, warm saturation of the low end, and a low shelf. It adds weight, not length. 0 is the composed sound.";
            case pTailTrim: return "Cut the file where the tail has fallen 60 dB below its peak and fade the end out over 50 ms, so the file has no dead air.";
            default: break;
        }
        if (i >= pRouteFirst && i < pSubWidth)
        {
            const int r = (i - pRouteFirst) / kRouteFields;
            switch ((i - pRouteFirst) % kRouteFields)
            {
                case fMotion:    return "How this layer travels between its Start and End handles on the speaker map. Auto is the composed route (nothing changes). Static stays at Start; Orbit goes round you; "
                                        "Converge and Diverge glide while the layer closes to / opens from one point; Front-to-back and Back-to-front are straight passes (picking one also sets the handles).";
                case fStartAz:   return "Where this layer starts, as an angle round you: 0 is straight ahead, + is to the right, 180 is behind. Drag the START handle on the speaker map, or set it here.";
                case fEndAz:     return "Where this layer ends, as an angle round you: 0 is straight ahead, + is to the right, 180 is behind. Drag the END handle on the speaker map, or set it here.";
                case fStartDist: return "How near the start is: 100 % is out in the speakers (a point), towards 0 % it spreads wide around you.";
                case fEndDist:   return "How near the end is: 100 % is out in the speakers (a point), towards 0 % it spreads wide around you.";
                case fWidth:     return r == rtRev || r == rtTail || r == rtCrack
                                        ? "How wide this layer spreads round its route. 100 % is as composed; lower pulls it towards the front."
                                        : "How far this layer's voices spread apart round its route. 100 % is as composed; lower pulls them together.";
                default: break;
            }
        }
        if (i >= pMixFirst && i <= pMixLast)
        {
            const int l = (i - pMixFirst) % kMixLayers, f = (i - pMixFirst) / kMixLayers;
            if (f == mxMute)  return "Silence this layer. Nothing else changes: the other layers sound exactly the same. A solo anywhere overrides mute. Presets leave Mute alone.";
            if (f == mxSolo)  return "Hear only the soloed layers (click S again to un-solo; shift-click clears every solo and mute). Solo wins over mute. A Synth layer whose source is Off cannot be soloed. Presets leave Solo alone.";
            (void) l;
            return "Level of this layer in the mix, -24 to +6 dB. Presets set it back to 0 dB.";
        }
        return "";
    }
}
