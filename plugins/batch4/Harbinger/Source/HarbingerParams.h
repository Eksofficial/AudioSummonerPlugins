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
    inline const char* const kLenModes[]   = { "Seconds", "Bars" };
    inline const char* const kFormats[]    = { "Auto (track)", "Stereo", "Binaural", "5.1", "7.1" };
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
        sk::cont ("synA_level", "Synth A level", -24.0f, 6.0f, 0.5f, 0.0f, 1, "dB"),
        sk::cont ("synB_level", "Synth B level", -24.0f, 6.0f, 0.5f, 0.0f, 1, "dB"),
        sk::cont ("synC_level", "Synth C level", -24.0f, 6.0f, 0.5f, 0.0f, 1, "dB"),
        sk::cont ("synD_level", "Synth D level", -24.0f, 6.0f, 0.5f, 0.0f, 1, "dB"),
    };
    static_assert (sizeof (kParams) / sizeof (kParams[0]) == kNumParams, "parameter table and enum disagree");

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Cinematic Hit",    {} },
            { "Horror Stinger",   { { pCharacter, 1 }, { pSeconds, 3.0f }, { pIntensity, 85 }, { pBright, -20 }, { pWeight, 50 }, { pTail, 5.0f }, { pGap, 0.25f } } },
            { "Epic Drum Rise",   { { pCharacter, 4 }, { pSeconds, 12.0f }, { pIntensity, 85 }, { pWeight, 70 }, { pTail, 5.0f }, { pGap, 0.4f } } },
            { "Bass Drop",        { { pCharacter, 5 }, { pSeconds, 4.0f }, { pIntensity, 80 }, { pBright, -30 }, { pWeight, 90 }, { pTail, 3.0f }, { pGap, 0.5f } } },
            { "Sci-fi Charge",    { { pCharacter, 3 }, { pSeconds, 5.0f }, { pIntensity, 80 }, { pBright, 30 }, { pWeight, 45 }, { pTail, 2.5f }, { pGap, 0.2f } } },
            { "Fantasy Doom",     { { pCharacter, 2 }, { pSeconds, 10.0f }, { pIntensity, 70 }, { pBright, 10 }, { pWeight, 70 }, { pTail, 7.0f }, { pGap, 0.4f } } },
            { "Slow Dread",       { { pCharacter, 1 }, { pSeconds, 20.0f }, { pIntensity, 60 }, { pBright, -25 }, { pWeight, 70 }, { pTail, 9.0f }, { pGap, 0.9f } } },
            { "Short Impact",     { { pSeconds, 1.0f }, { pIntensity, 90 }, { pTail, 2.0f }, { pGap, 0.08f } } },
            { "Orbit Rise",       { { pCharacter, 3 }, { pSeconds, 6.0f }, { pIntensity, 65 }, { pBright, 10 }, { pTail, 3.5f }, { pGap, 0.3f }, { pSpread, 100 } } },
            { "Trailer Slam",     { { pSeconds, 6.0f }, { pIntensity, 100 }, { pWeight, 85 }, { pTail, 6.0f }, { pGap, 0.5f } } },
            { "Wide Hall Hit",    { { pCharacter, 4 }, { pSeconds, 4.0f }, { pIntensity, 70 }, { pWeight, 55 }, { pTail, 12.0f }, { pGap, 0.3f } } },
            { "Front Punch",      { { pSeconds, 2.0f }, { pIntensity, 85 }, { pWeight, 60 }, { pTail, 1.5f }, { pGap, 0.12f }, { pSpread, 20 } } },
            { "Rise on the Bar",  { { pLenMode, 1 }, { pBars, 4 }, { pIntensity, 75 }, { pTail, 4.0f }, { pGap, 0.3f } } },
            { "Two Bars Epic",    { { pCharacter, 4 }, { pLenMode, 1 }, { pBars, 2 }, { pIntensity, 85 }, { pWeight, 70 }, { pTail, 4.0f }, { pGap, 0.2f } } },
            { "Glass Cathedral",  { { pCharacter, 2 }, { pSeconds, 7.0f }, { pIntensity, 60 }, { pBright, 50 }, { pWeight, 35 }, { pTail, 11.0f }, { pGap, 0.45f } } },
            { "Subterranean",     { { pCharacter, 5 }, { pSeconds, 15.0f }, { pIntensity, 75 }, { pBright, -60 }, { pWeight, 100 }, { pTail, 8.0f }, { pGap, 0.6f } } },
            // ---- 1.4: Synth layers
            { "Saw Riser",        { { pSeconds, 6.0f }, { pIntensity, 65 }, { pTail, 4.0f }, { synParam (0, sfSource), 2 }, { synParam (0, sfFilter), 1 }, { synParam (0, sfCut1), 250 }, { synParam (0, sfCut2), 9000 },
                                    { synParam (0, sfPitch1), 82 }, { synParam (0, sfPitch2), 330 }, { synParam (0, sfLevel), -8 } } },
            { "Dark Square Swell", { { pSeconds, 8.0f }, { pIntensity, 60 }, { pBright, -30 }, { synParam (0, sfSource), 3 }, { synParam (0, sfFilter), 1 }, { synParam (0, sfCut1), 120 }, { synParam (0, sfCut2), 2500 },
                                    { synParam (0, sfPitch1), 55 }, { synParam (0, sfPitch2), 110 }, { synParam (0, sfLevel), -9 }, { synParam (1, sfSource), 1 }, { synParam (1, sfFilter), 2 }, { synParam (1, sfCut1), 400 }, { synParam (1, sfCut2), 5000 }, { synParam (1, sfLevel), -14 } } },
            { "Noise Wash In, Boom Out", { { pSeconds, 5.0f }, { pWeight, 75 }, { synParam (0, sfSource), 1 }, { synParam (0, sfFilter), 2 }, { synParam (0, sfCut1), 300 }, { synParam (0, sfCut2), 7000 }, { synParam (0, sfRes), 55 }, { synParam (0, sfLevel), -8 },
                                    { synParam (1, sfSource), 2 }, { synParam (1, sfWhen), 1 }, { synParam (1, sfFilter), 1 }, { synParam (1, sfCut1), 4000 }, { synParam (1, sfCut2), 200 }, { synParam (1, sfPitch1), 55 }, { synParam (1, sfPitch2), 30 }, { synParam (1, sfTime), 2.5f }, { synParam (1, sfLevel), -8 } } },
            { "Your Sound, Filtered Rise", { { pSeconds, 6.0f }, { pOwn, 50 }, { synParam (0, sfSource), 4 }, { synParam (0, sfFilter), 1 }, { synParam (0, sfCut1), 200 }, { synParam (0, sfCut2), 12000 }, { synParam (0, sfLevel), -6 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pCharacter: return "The kind of rise and impact: Cinematic, Horror, Fantasy, Sci-fi, Epic Drums or Bass Drop. It sets which layers carry the build and what the hit is made of.";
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
