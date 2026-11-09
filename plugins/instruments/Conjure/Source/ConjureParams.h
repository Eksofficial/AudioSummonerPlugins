#pragma once

// Conjure parameters, presets, macros and Era (plain C++, no JUCE).
//
// Everything that shapes a sound is a kit parameter, so presets, undo, state saving and the
// "Lock Randomness" button work as for every other plugin. Only the macros, variation, master
// and a few more are exposed to host automation (ParamInfo::automatable); the 132 layer / FX
// controls are saved but hidden from the host's automation list. RTPC lanes (step 6) will
// route to them.
//
//   Patch  <-- patchFromParams(v)      (the sound the parameters describe)
//   Patch  --> applyMacros / applyEra  (the effective patch the engine plays)

#include "ConjureEngine.h"
#include "SkParams.h"
#include <deque>
#include <string>

namespace conjure
{
    enum GlobalParam
    {
        pMode, pKitLow, pRoot,
        pWeight, pSparkle, pGrit, pSize, pDecay, pMagic,
        pEra,
        pVPitch, pVTime, pVTone, pVLevel, pVSwap, pTakeMode, pTakes, pTake,
        pGate, pChoke, pTrigger, pTrigVel,
        pLane1, pLane2, pLane3, pLane4, pLane5, pLane6, pLane7, pLane8,
        pTilt, pPunch, pSpace, pRoomSize, pRoomDecay, pDamp, pWidth, pOcclude, pGain, pCeiling,
        kGlobal
    };

    enum LayerParam
    {
        lGen, lLevel, lDelay, lLength, lAttack, lCurve, lPitch, lKeyFollow, lPenvSemis, lPenvMs, lP1, lP2,
        lFType, lCutoff, lRes, lFenv, lPan,
        lFx0,                                  // + slot * 4 + (0 type, 1 a, 2 b, 3 mix)
        kLayerStride = lFx0 + kFx * 4
    };

    constexpr int kNumParams = kGlobal + kLayers * kLayerStride;
    constexpr int pl (int layer, int k) { return kGlobal + layer * kLayerStride + k; }
    constexpr int pfx (int layer, int slot, int k) { return pl (layer, lFx0 + slot * 4 + k); }

    inline const char* const kModes[]     = { "Chromatic", "Kit" };
    inline const char* const kEras[]      = { "Native", "8-Bit", "16-Bit", "32-Bit", "Modern", "Cinematic" };
    inline const char* const kTakeModes[] = { "Random", "No-repeat", "Sequence", "Locked" };
    inline const char* const kFilters[]   = { "Off", "Low-pass", "High-pass", "Band-pass" };
    inline const char* const kGens[]      = { "Off", "Click", "Burst", "Thwack", "Blip", "Crack", "Osc", "FM", "Arp", "Formant",
                                              "Whoosh", "Shimmer", "Rumble", "Dust", "Sparkle", "Fizz", "Wind", "Bubbles", "Electric" };
    inline const char* const kFxTypes[]   = { "Off", "Drive", "Crush", "Ring", "Pitch", "Comb", "Chop", "Smear", "Slap" };
    static_assert (sizeof (kGens) / sizeof (kGens[0]) == gCount, "kGens out of step with Gen");
    static_assert (sizeof (kFxTypes) / sizeof (kFxTypes[0]) == fxCount, "kFxTypes out of step with FxType");
    inline const char* const kRoles[]     = { "Strike", "Body", "Tail", "Texture" };

    //==========================================================================
    namespace detail2
    {
        struct Table
        {
            std::deque<std::string> text;     // stable storage for ids and names
            sk::ParamInfo info[kNumParams];

            const char* keep (const std::string& s) { text.push_back (s); return text.back().c_str(); }

            void cont (int i, const std::string& id, const std::string& name, float lo, float hi, float step, float def,
                       int dec, const char* unit, bool automatable, float skew = 0.0f)
            {
                info[i] = sk::cont (keep (id), keep (name), lo, hi, step, def, dec, unit, skew);
                info[i].automatable = automatable;
            }
            void toggle (int i, const std::string& id, const std::string& name, bool def, bool automatable)
            {
                info[i] = sk::toggle (keep (id), keep (name), def);
                info[i].automatable = automatable;
            }
            void choice (int i, const std::string& id, const std::string& name, const char* const* names, int n, int def, bool automatable)
            {
                info[i] = { keep (id), keep (name), 0.0f, (float) (n - 1), 1.0f, (float) def, 0, "", 2, names, n, 0.0f, false, automatable };
            }

            Table()
            {
                choice (pMode,   "mode",    "Mode",          kModes, 2, 0, false);
                cont   (pKitLow, "kitLow",  "Kit Low Key",   0, 108, 1, 36, 0, "", false);
                cont   (pRoot,   "root",    "Root Key",      0, 108, 1, 60, 0, "", false);
                cont   (pWeight,  "weight",  "Weight",  -100, 100, 1, 0, 0, "%", true);
                cont   (pSparkle, "sparkle", "Sparkle", -100, 100, 1, 0, 0, "%", true);
                cont   (pGrit,    "grit",    "Grit",    -100, 100, 1, 0, 0, "%", true);
                cont   (pSize,    "size",    "Size",    -100, 100, 1, 0, 0, "%", true);
                cont   (pDecay,   "decay",   "Decay",   -100, 100, 1, 0, 0, "%", true);
                cont   (pMagic,   "magic",   "Magic",   -100, 100, 1, 0, 0, "%", true);
                choice (pEra,    "era",     "Era",           kEras, 6, 0, true);
                cont   (pVPitch, "vPitch",  "Vary Pitch",    0, 100, 1, 15, 0, "%", true);
                cont   (pVTime,  "vTime",   "Vary Timing",   0, 100, 1, 10, 0, "%", true);
                cont   (pVTone,  "vTone",   "Vary Tone",     0, 100, 1, 15, 0, "%", true);
                cont   (pVLevel, "vLevel",  "Vary Level",    0, 100, 1, 10, 0, "%", true);
                cont   (pVSwap,  "vSwap",   "Vary Swap",     0, 100, 1, 0, 0, "%", true);
                choice (pTakeMode, "takeMode", "Take Mode",  kTakeModes, 4, 1, true);
                cont   (pTakes,  "takes",   "Takes",         1, 32, 1, 8, 0, "", false);
                cont   (pTake,   "take",    "Locked Take",   1, 32, 1, 1, 0, "", false);
                toggle (pGate,   "gate",    "Gate (hold)",   false, false);
                cont   (pChoke,  "choke",   "Choke Group",   0, 8, 1, 0, 0, "", false);
                toggle (pTrigger, "trigger", "Trigger",      false, true);
                cont   (pTrigVel, "trigVel", "Trigger Velocity", 1, 127, 1, 100, 0, "", true);
                for (int k = 0; k < 8; ++k)
                    cont (pLane1 + k, "lane" + std::to_string (k + 1), "RTPC " + std::to_string (k + 1), 0, 100, 1, 0, 0, "%", true);
                cont   (pTilt,   "tilt",    "Tone (Warm/Bright)", -12, 12, 0.1f, 0, 1, "dB", true);
                cont   (pPunch,  "punch",   "Punch",         0, 100, 1, 0, 0, "%", true);
                cont   (pSpace,  "space",   "Space",         0, 100, 1, 0, 0, "%", true);
                cont   (pRoomSize, "roomSize", "Room Size",  0, 100, 1, 50, 0, "%", true);
                cont   (pRoomDecay, "roomDecay", "Room Decay", 0.2f, 8.0f, 0.05f, 1.4f, 2, "s", true, 1.5f);
                cont   (pDamp,   "damp",    "Room Damping",  1000, 16000, 10, 6000, 0, "Hz", true, 5000.0f);
                cont   (pWidth,  "width",   "Width",         0, 200, 1, 100, 0, "%", true);
                cont   (pOcclude, "occlude", "Occlude",     0, 100, 1, 0, 0, "%", true);
                cont   (pGain,   "gain",    "Gain",          -24, 12, 0.1f, 0, 1, "dB", true);
                cont   (pCeiling, "ceiling", "Ceiling",     -12, 0, 0.1f, -1, 1, "dB", true);

                for (int l = 0; l < kLayers; ++l)
                {
                    const std::string id = "l" + std::to_string (l + 1) + "_", nm = std::string (kRoles[l]) + " ";
                    auto P = [&] (int k) { return pl (l, k); };
                    choice (P (lGen),      id + "gen",    nm + "Generator", kGens, gCount, 0, false);
                    cont   (P (lLevel),    id + "level",  nm + "Level",     0, 100, 1, 80, 0, "%", false);
                    cont   (P (lDelay),    id + "delay",  nm + "Delay",     0, 2000, 1, 0, 0, "ms", false, 200.0f);
                    cont   (P (lLength),   id + "length", nm + "Length",    4, 8000, 1, 300, 0, "ms", false, 500.0f);
                    cont   (P (lAttack),   id + "attack", nm + "Attack",    0.2f, 2000, 0.1f, 1, 1, "ms", false, 40.0f);
                    cont   (P (lCurve),    id + "curve",  nm + "Curve",     0.3f, 8, 0.05f, 2, 2, "", false, 2.0f);
                    cont   (P (lPitch),    id + "pitch",  nm + "Pitch",     -48, 48, 0.1f, 0, 1, "st", false);
                    toggle (P (lKeyFollow), id + "key",   nm + "Key Follow", true, false);
                    cont   (P (lPenvSemis), id + "penv",  nm + "Pitch Env", -48, 48, 0.1f, 0, 1, "st", false);
                    cont   (P (lPenvMs),   id + "penvT",  nm + "Pitch Env Time", 1, 2000, 1, 60, 0, "ms", false, 150.0f);
                    cont   (P (lP1),       id + "p1",     nm + "Control 1", 0, 100, 1, 50, 0, "%", false);
                    cont   (P (lP2),       id + "p2",     nm + "Control 2", 0, 100, 1, 50, 0, "%", false);
                    choice (P (lFType),    id + "ftype",  nm + "Filter",    kFilters, 4, 0, false);
                    cont   (P (lCutoff),   id + "cutoff", nm + "Cutoff",    20, 20000, 1, 8000, 0, "Hz", false, 1500.0f);
                    cont   (P (lRes),      id + "res",    nm + "Resonance", 0, 100, 1, 30, 0, "%", false);
                    cont   (P (lFenv),     id + "fenv",   nm + "Filter Env", -4, 4, 0.05f, 0, 2, "oct", false);
                    cont   (P (lPan),      id + "pan",    nm + "Pan",       -100, 100, 1, 0, 0, "%", false);
                    for (int s = 0; s < kFx; ++s)
                    {
                        const std::string fid = id + "fx" + std::to_string (s + 1) + "_", fnm = nm + "FX" + std::to_string (s + 1) + " ";
                        choice (pfx (l, s, 0), fid + "type", fnm + "Type", kFxTypes, fxCount, 0, false);
                        cont   (pfx (l, s, 1), fid + "a",    fnm + "A",    0, 100, 1, 50, 0, "%", false);
                        cont   (pfx (l, s, 2), fid + "b",    fnm + "B",    0, 100, 1, 50, 0, "%", false);
                        cont   (pfx (l, s, 3), fid + "mix",  fnm + "Mix",  0, 100, 1, 100, 0, "%", false);
                    }
                }
            }
        };
    }

    inline const sk::ParamInfo* params()
    {
        static const detail2::Table t;
        return t.info;
    }
    inline float defaultOf (int i) { return params()[i].def; }

    //==========================================================================
    // Parameters -> the sound they describe (variation, gate and master included; macros and Era not).
    inline Patch patchFromParams (const float* v)
    {
        Patch p;
        for (int l = 0; l < kLayers; ++l)
        {
            Layer& y = p.layer[l];
            auto V = [&] (int k) { return v[pl (l, k)]; };
            y.gen = (int) std::lround (V (lGen));
            y.level = V (lLevel) * 0.01f;
            y.delayMs = V (lDelay); y.lengthMs = V (lLength); y.attackMs = V (lAttack); y.curve = V (lCurve);
            y.pitch = V (lPitch); y.keyFollow = V (lKeyFollow) > 0.5f ? 1.0f : 0.0f;
            y.penvSemis = V (lPenvSemis); y.penvMs = V (lPenvMs);
            y.p1 = V (lP1) * 0.01f; y.p2 = V (lP2) * 0.01f;
            y.ftype = (int) std::lround (V (lFType)); y.cutoff = V (lCutoff); y.res = V (lRes) * 0.01f; y.fenv = V (lFenv);
            y.pan = V (lPan) * 0.01f;
            for (int s = 0; s < kFx; ++s)
            {
                y.fx[s].type = (int) std::lround (v[pfx (l, s, 0)]);
                y.fx[s].a = v[pfx (l, s, 1)] * 0.01f; y.fx[s].b = v[pfx (l, s, 2)] * 0.01f; y.fx[s].mix = v[pfx (l, s, 3)] * 0.01f;
            }
        }
        p.tilt = v[pTilt]; p.punch = v[pPunch] * 0.01f; p.space = v[pSpace] * 0.01f; p.size = v[pRoomSize] * 0.01f;
        p.decay = v[pRoomDecay]; p.damp = v[pDamp]; p.width = v[pWidth] * 0.01f; p.occlude = v[pOcclude] * 0.01f;
        p.ceilingDb = v[pCeiling]; p.gainDb = v[pGain];
        p.gate = v[pGate] > 0.5f; p.choke = (int) std::lround (v[pChoke]);
        p.vPitch = v[pVPitch] * 0.01f; p.vTime = v[pVTime] * 0.01f; p.vTone = v[pVTone] * 0.01f;
        p.vLevel = v[pVLevel] * 0.01f; p.vSwap = v[pVSwap] * 0.01f;
        return p;
    }

    // The sound-shaping parameters of a patch (layers, master tone/space/width/occlude/gain, gate, choke).
    // Leaves everything else in `v` as it is (mode, keys, macros, Era, variation, takes, ceiling).
    inline void paramsFromPatch (const Patch& p, float* v)
    {
        for (int l = 0; l < kLayers; ++l)
        {
            const Layer& y = p.layer[l];
            auto S = [&] (int k, float x) { v[pl (l, k)] = x; };
            S (lGen, (float) y.gen); S (lLevel, y.level * 100.0f); S (lDelay, y.delayMs); S (lLength, y.lengthMs);
            S (lAttack, y.attackMs); S (lCurve, y.curve); S (lPitch, y.pitch); S (lKeyFollow, y.keyFollow > 0.5f ? 1.0f : 0.0f);
            S (lPenvSemis, y.penvSemis); S (lPenvMs, y.penvMs); S (lP1, y.p1 * 100.0f); S (lP2, y.p2 * 100.0f);
            S (lFType, (float) y.ftype); S (lCutoff, y.cutoff); S (lRes, y.res * 100.0f); S (lFenv, y.fenv); S (lPan, y.pan * 100.0f);
            for (int s = 0; s < kFx; ++s)
            {
                v[pfx (l, s, 0)] = (float) y.fx[s].type; v[pfx (l, s, 1)] = y.fx[s].a * 100.0f;
                v[pfx (l, s, 2)] = y.fx[s].b * 100.0f;    v[pfx (l, s, 3)] = y.fx[s].mix * 100.0f;
            }
        }
        v[pTilt] = p.tilt; v[pPunch] = p.punch * 100.0f; v[pSpace] = p.space * 100.0f; v[pRoomSize] = p.size * 100.0f;
        v[pRoomDecay] = p.decay; v[pDamp] = p.damp; v[pWidth] = p.width * 100.0f; v[pOcclude] = p.occlude * 100.0f;
        v[pGain] = p.gainDb; v[pGate] = p.gate ? 1.0f : 0.0f; v[pChoke] = (float) p.choke;
    }

    //==========================================================================
    // Macros (-1..1 each): Weight, Sparkle, Grit, Size, Decay, Magic. Applied to the sound before it plays.
    struct Macros { float weight = 0, sparkle = 0, grit = 0, size = 0, decay = 0, magic = 0; };

    inline Macros macrosFromParams (const float* v)
    {
        Macros m;
        m.weight = v[pWeight] * 0.01f; m.sparkle = v[pSparkle] * 0.01f; m.grit = v[pGrit] * 0.01f;
        m.size = v[pSize] * 0.01f; m.decay = v[pDecay] * 0.01f; m.magic = v[pMagic] * 0.01f;
        return m;
    }

    inline void applyMacros (Patch& p, const Macros& m)
    {
        auto cl = [] (float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); };
        for (auto& y : p.layer)
        {
            if (y.gen == gOff) continue;
            const Role r = roleOf (y.gen);
            const bool low = (r == rBody || r == rTail);
            // Weight: lower pitch, more body, less click
            if (low) { y.pitch -= m.weight * 10.0f; y.level *= 1.0f + 0.4f * m.weight; }
            if (r == rStrike) y.level *= 1.0f - 0.3f * m.weight;
            // Sparkle: more texture and strike, brighter filters, denser sparkles
            if (r == rTexture) { y.level *= 1.0f + 0.8f * m.sparkle; y.p1 = cl (y.p1 + 0.3f * m.sparkle, 0.0f, 1.0f); }
            if (r == rStrike) y.level *= 1.0f + 0.3f * m.sparkle;
            if (y.ftype == 1) y.cutoff = cl (y.cutoff * std::exp2 (m.sparkle * 1.5f + (m.grit < 0 ? m.grit : 0.0f)), 20.0f, 20000.0f);
            // Size: longer, lower, bigger room
            y.lengthMs = cl (y.lengthMs * std::exp2 (m.size * 0.9f + m.decay * 1.3f), 4.0f, 8000.0f);
            if (low) y.pitch -= m.size * 6.0f;
            y.curve = cl (y.curve * std::exp2 (-m.decay * 0.5f), 0.3f, 8.0f);
            // Magic: more shimmer and sparkle in tail and texture
            if (r == rTexture) y.level *= 1.0f + 0.6f * m.magic;
            if (r == rTail && (y.gen == gShimmer || y.gen == gWhoosh)) y.level *= 1.0f + 0.5f * m.magic;
        }
        p.tilt = cl (p.tilt + m.weight * 4.0f - m.sparkle * 4.0f, -12.0f, 12.0f);
        p.punch = cl (p.punch + (m.weight > 0 ? m.weight * 0.3f : 0.0f), 0.0f, 1.0f);
        p.grit = m.grit > 0 ? m.grit : 0.0f;
        p.size = cl (p.size + m.size * 0.35f, 0.0f, 1.0f);
        p.decay = cl (p.decay * std::exp2 (m.size * 0.6f + m.decay * 0.8f), 0.2f, 8.0f);
        p.space = cl (p.space + 0.3f * m.magic, 0.0f, 1.0f);
        if (m.magic > 0.0f)       // a Smear in the first free FX slot of the tail and texture layers
            for (int l = 2; l < kLayers; ++l)
            {
                auto& y = p.layer[l];
                if (y.gen == gOff) continue;
                for (auto& f : y.fx)
                    if (f.type == fxOff) { f.type = fxSmear; f.a = 0.4f; f.b = 0.5f; f.mix = 0.6f * m.magic; break; }
            }
    }

    //==========================================================================
    // Era: re-skins the whole sound. 0 Native (unchanged), 1 8-Bit, 2 16-Bit, 3 32-Bit, 4 Modern, 5 Cinematic.
    inline void applyEra (Patch& p, int era)
    {
        auto cl = [] (float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); };
        switch (era)
        {
            case 1:   // 8-Bit: square voices, noise for everything else, mono, crunchy
                for (auto& y : p.layer)
                {
                    switch (y.gen)
                    {
                        case gFm: y.gen = gOsc; y.p1 = 1.0f; break;
                        case gOsc: y.p1 = 1.0f; y.p2 = 0.0f; break;
                        case gShimmer: y.gen = gArp; break;
                        case gWhoosh: y.gen = gBurst; break;
                        case gFormant: y.gen = gBlip; break;
                        case gWind: y.gen = gFizz; break;
                        case gBubbles: y.gen = gSparkle; break;
                        default: break;
                    }
                    y.lengthMs *= 0.7f;
                    for (auto& f : y.fx) if (f.type == fxPitch || f.type == fxSmear || f.type == fxSlap) f.type = fxOff;
                }
                p.mbits = 8; p.mdiv = 4; p.width = 0.0f; p.space *= 0.1f; p.occlude = 0.0f;
                break;
            case 2:   // 16-Bit: warm and a bit lo-fi, narrow reverb
                p.mbits = 12; p.mdiv = 2; p.width = cl (p.width * 0.6f, 0.0f, 2.0f); p.space *= 0.5f; p.damp = std::min (p.damp, 5000.0f);
                break;
            case 3:   // 32-Bit: early 3D console, crunchy 16 kHz-ish with a short dark reverb
                p.mbits = 12; p.mdiv = 3; p.space *= 0.8f; p.damp = std::min (p.damp, 3500.0f); p.decay = std::min (p.decay, 1.6f);
                break;
            case 4:   // Modern: tight and clean
                p.tilt = cl (p.tilt - 1.0f, -12.0f, 12.0f); p.punch = cl (p.punch + 0.2f, 0.0f, 1.0f); p.width = cl (p.width * 1.15f, 0.0f, 2.0f);
                break;
            case 5:   // Cinematic: huge, wide, long
                for (auto& y : p.layer)
                {
                    const Role r = roleOf (y.gen == gOff ? gClick : y.gen);
                    if (r == rTail || r == rTexture) y.lengthMs = cl (y.lengthMs * 1.3f, 4.0f, 8000.0f);
                }
                p.space = cl (p.space * 1.8f + 0.1f, 0.0f, 1.0f); p.size = cl (p.size + 0.2f, 0.0f, 1.0f); p.decay = cl (p.decay * 1.5f, 0.2f, 8.0f);
                p.width = cl (p.width * 1.3f, 0.0f, 2.0f); p.tilt = cl (p.tilt + 2.0f, -12.0f, 12.0f); p.punch = cl (p.punch + 0.2f, 0.0f, 1.0f);
                break;
            default: break;
        }
    }

    // Everything the engine plays for one slot: sound, then macros, then Era.
    inline Patch effectivePatch (const Patch& base, const Macros& m, int era)
    {
        Patch p = base;
        applyMacros (p, m);
        applyEra (p, era);
        return p;
    }

    //==========================================================================
    // Factory presets: the ten events, each with two variations. Starting points; tune by ear.
    namespace presetmod
    {
        inline void heavy (Patch& p)
        {
            for (auto& y : p.layer)
                if (y.gen != gOff && (roleOf (y.gen) == rBody || roleOf (y.gen) == rTail)) { y.pitch -= 7; y.lengthMs *= 1.4f; }
            p.tilt += 3; p.punch = std::min (1.0f, p.punch + 0.2f); p.space = std::min (1.0f, p.space + 0.1f);
        }
        inline void bright (Patch& p)
        {
            for (auto& y : p.layer)
            {
                if (y.gen != gOff && roleOf (y.gen) == rTexture) y.level = std::min (1.0f, y.level * 1.4f);
                if (y.ftype == 1) y.cutoff = std::min(20000.0f, y.cutoff * 2.0f);
            }
            p.tilt -= 3; p.space = std::min (1.0f, p.space + 0.1f);
        }
        inline void small (Patch& p)
        {
            for (auto& y : p.layer)
                if (y.gen != gOff) { y.lengthMs *= 0.6f; if (roleOf (y.gen) == rBody || roleOf (y.gen) == rTail) y.pitch += 7; }
            p.space *= 0.5f; p.decay = std::max (0.4f, p.decay * 0.6f);
        }
        inline void dirty (Patch& p)
        {
            for (auto& y : p.layer)
                if (y.gen != gOff && roleOf (y.gen) == rBody)
                {
                    for (auto& f : y.fx) if (f.type == fxOff) { f.type = fxDrive; f.a = 0.6f; f.b = 0.0f; f.mix = 1.0f; break; }
                }
            p.punch = std::min (1.0f, p.punch + 0.2f);
        }
        inline void wide (Patch& p)
        {
            p.width = 1.5f; p.space = std::min (1.0f, p.space + 0.2f); p.size = std::min (1.0f, p.size + 0.2f);
        }
    }

    inline const std::vector<std::pair<std::string, Patch>>& factoryPatches()
    {
        static const std::vector<std::pair<std::string, Patch>> list = []
        {
            std::vector<std::pair<std::string, Patch>> v;
            using F = void (*) (Patch&);
            struct Var { const char* name; F fn; };
            const Var vars[evCount][2] = {
                { { "Heavy", presetmod::heavy },   { "Small", presetmod::small } },       // Hit
                { { "Bright", presetmod::bright }, { "Soft", presetmod::small } },        // Pickup
                { { "Dark", presetmod::heavy },    { "Wide", presetmod::wide } },         // Cast
                { { "Giant", presetmod::heavy },   { "Gritty", presetmod::dirty } },      // Creature
                { { "Bright", presetmod::bright }, { "Gritty", presetmod::dirty } },      // UI
                { { "Heavy", presetmod::heavy },   { "Small", presetmod::small } },       // Door
                { { "Distant", presetmod::small }, { "Huge", presetmod::wide } },         // Explosion
                { { "Wide", presetmod::wide },     { "Short", presetmod::small } },       // Whoosh
                { { "Bright", presetmod::bright }, { "Wide", presetmod::wide } },         // Power-up
                { { "Gritty", presetmod::dirty },  { "Heavy", presetmod::heavy } },       // Fail
            };
            for (int e = 0; e < evCount; ++e)
            {
                const Patch base = makeEvent (e);
                v.push_back ({ eventName (e), base });
                for (const auto& var : vars[e])
                {
                    Patch p = base; var.fn (p);
                    v.push_back ({ std::string (eventName (e)) + " " + var.name, p });
                }
            }
            return v;
        }();
        return list;
    }

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> list = []
        {
            std::vector<sk::Preset> out;
            static std::deque<std::string> names;   // stable names for Preset::name
            const sk::ParamInfo* P = params();
            // the first preset is the default sound: the Hit event
            std::vector<std::pair<std::string, Patch>> all;
            all.push_back ({ "Init", makeEvent (evHit) });
            for (const auto& f : factoryPatches()) all.push_back (f);
            for (const auto& entry : all)
            {
                names.push_back (entry.first);
                std::vector<float> v ((size_t) kNumParams);
                for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = P[i].def;
                paramsFromPatch (entry.second, v.data());
                sk::Preset pr { names.back().c_str(), {} };
                for (int i = 0; i < kNumParams; ++i)
                    if (i != pCeiling && std::abs (v[(size_t) i] - P[i].def) > 1.0e-6f) pr.values.push_back ({ i, v[(size_t) i] });
                out.push_back (std::move (pr));
            }
            return out;
        }();
        return list;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pMode: return "Chromatic: every key plays the current sound at that pitch. Kit: each key from Kit Low Key up plays its own sound (16 keys), like a drum kit.";
            case pWeight: return "Heavier or lighter: lowers the body and tail, adds weight and warmth, softens the click. Below zero: lighter, thinner, brighter.";
            case pSparkle: return "More shine: more texture and click, brighter filters, a brighter tone. Below zero: duller.";
            case pGrit: return "Drive and bit crush on every layer. Below zero: softer, darker filters.";
            case pSize: return "Bigger or smaller: longer, lower, in a larger room.";
            case pDecay: return "How long everything rings, and the room with it.";
            case pMagic: return "Adds shimmer, sparkle and a soft smear to the tail and texture, and more space.";
            case pEra: return "Re-skins the sound: 8-Bit (square voices, crunchy, mono), 16-Bit, 32-Bit, Modern (tight and clean) or Cinematic (huge and wide). Native leaves it as made.";
            case pVPitch: return "How much the pitch changes from hit to hit.";
            case pVTime: return "How much the layers' timing changes from hit to hit.";
            case pVTone: return "How much the tone and the generators' controls change from hit to hit.";
            case pVLevel: return "How much each layer's level changes from hit to hit.";
            case pVSwap: return "The chance that a layer plays a different generator of the same kind on this hit.";
            case pTakeMode: return "Random: any take. No-repeat: not one of the last few. Sequence: the takes in order. Locked: always the take chosen below.";
            case pTakes: return "How many different takes there are (each seed is one take).";
            case pTake: return "The take that plays in Locked mode.";
            case pGate: return "Hold the sound while the key is down and let it die when you let go. Off: one-shot, the key release is ignored.";
            case pTrigger: return "Plays the sound without MIDI: automate it, or click it. In Kit mode it plays the lowest key. Held while on in Gate mode.";
            case pTrigVel: return "How hard the Trigger button hits.";
            case pLane1: return "RTPC lanes 1-8: game-style controls (Speed, Health, Distance...). Each lane can steer several sound parameters; set the routes on the RTPC page. Applied when a hit starts.";
            case pChoke: return "Sounds in the same non-zero group cut each other off.";
            case pTilt: return "Warm (positive) or bright (negative) tilt of the whole sound.";
            case pPunch: return "Sharper attacks (a transient shaper).";
            case pSpace: return "How much of the sound goes into the shared room.";
            case pOcclude: return "Muffles the sound as if far away or behind a wall.";
            case pWidth: return "0 is mono, 100% as made, 200% extra wide.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            default: return "";
        }
    }
}
