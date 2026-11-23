#pragma once

// Temper parameter table and presets.
//
// Three bands (Low, Mid, High), four parameters each (Attack, Sustain, Level, Solo), then the globals.

#include "SkParams.h"
#include <string>
#include <vector>

namespace tpr
{
    constexpr int kBands = 3, kFields = 4;
    enum Band { bLow = 0, bMid, bHigh };
    enum Field { fAttack = 0, fSustain, fLevel, fSolo };
    inline constexpr int bandParam (int band, int field) { return band * kFields + field; }

    enum Global { pXLow = kBands * kFields, pXHigh, pAtkTime, pSusTime, pFloor, pStereo, pDelta, pMatch, pMix, pExport, pVarCount, pVariance, pOutput, pCeiling, kNumParams };
    enum StereoMode { smLinked = 0, smDual, smMidSide };
    enum ExportMode { exBands = 0, exParts, exVars };

    inline const char* const kBandNames[kBands] = { "Low", "Mid", "High" };
    inline const char* const kStereoNames[] = { "Linked", "Dual", "Mid-Side" };
    inline const char* const kExportNames[] = { "Stem bands", "Stem parts", "Variations" };

#define TPR_BAND(P, N) \
        sk::cont   (P "Atk", N " Attack",  -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"), \
        sk::cont   (P "Sus", N " Sustain", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"), \
        sk::cont   (P "Lvl", N " Level",   -18.0f, 18.0f, 0.1f, 0.0f, 1, "dB"), \
        sk::toggle (P "Solo", N " Solo", false)

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        TPR_BAND ("low", "Low"),
        TPR_BAND ("mid", "Mid"),
        TPR_BAND ("hi",  "High"),
        sk::cont   ("xLow",    "Low Crossover",  40.0f, 400.0f, 1.0f, 150.0f, 0, "Hz", 150.0f),
        sk::cont   ("xHigh",   "High Crossover", 1000.0f, 8000.0f, 1.0f, 3000.0f, 0, "Hz", 3000.0f),
        sk::cont   ("atkTime", "Attack Time",    0.5f, 40.0f, 0.1f, 12.0f, 1, "ms", 12.0f),
        sk::cont   ("susTime", "Sustain Time",   30.0f, 800.0f, 1.0f, 220.0f, 0, "ms", 220.0f),
        sk::cont   ("floor",   "Floor",          -80.0f, -30.0f, 0.5f, -60.0f, 1, "dB"),
        sk::choice ("stereo",  "Stereo",         kStereoNames, smLinked),
        sk::toggle ("delta",   "Delta Listen",   false),
        sk::toggle ("match",   "Match Level",    false),
        sk::cont   ("mix",     "Mix",            0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::choice ("export",  "Export",         kExportNames, exBands),
        sk::cont   ("varCount", "Variations",    2.0f, 8.0f, 1.0f, 4.0f, 0, ""),
        sk::cont   ("variance", "Variance",      0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("output",  "Output",         -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling", "Ceiling",        -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
    };
#undef TPR_BAND

    using Vals = std::vector<std::pair<int, float>>;
    inline void band (Vals& v, int b, float attack, float sustain, float level = 0.0f)
    {
        v.push_back ({ bandParam (b, fAttack), attack }); v.push_back ({ bandParam (b, fSustain), sustain });
        if (level != 0.0f) v.push_back ({ bandParam (b, fLevel), level });
    }

    inline std::vector<sk::Preset> makePresets()
    {
        std::vector<sk::Preset> ps;
        auto add = [&] (const char* name, auto build) { Vals v; build (v); ps.push_back ({ name, v }); };
        add ("Temper", [] (Vals&) {});
        add ("Punch", [] (Vals& v) { band (v, bLow, 35, -15); band (v, bMid, 45, -10); band (v, bHigh, 30, -10); });
        add ("Full Punch", [] (Vals& v) { band (v, bLow, 70, -20); band (v, bMid, 75, -15); band (v, bHigh, 60, -15); });
        add ("Tight Kick", [] (Vals& v) { band (v, bLow, 50, -50); band (v, bMid, 30, -30); band (v, bHigh, 20, 0); });
        add ("Snappy Drums", [] (Vals& v) { band (v, bLow, 0, -25); band (v, bMid, 45, -10); band (v, bHigh, 60, -20); });
        add ("Crack and Hush", [] (Vals& v) { band (v, bMid, 30, -20); band (v, bHigh, 70, -50); });
        add ("Fatten", [] (Vals& v) { band (v, bLow, 20, 45); band (v, bMid, 10, 20); });
        add ("Roomy", [] (Vals& v) { band (v, bLow, 0, 0); band (v, bMid, 0, 45); band (v, bHigh, 0, 55); });
        add ("Dry Room", [] (Vals& v) { band (v, bLow, 0, -30); band (v, bMid, 0, -60); band (v, bHigh, 0, -70); });
        add ("Soft Touch", [] (Vals& v) { band (v, bLow, -40, 10); band (v, bMid, -50, 10); band (v, bHigh, -60, 10); });
        add ("De-click", [] (Vals& v) { band (v, bHigh, -70, 0); band (v, bMid, -25, 0); });
        add ("Bass Control", [] (Vals& v) { band (v, bLow, 0, -60); });
        add ("Footstep Weight", [] (Vals& v) { band (v, bLow, 45, 0); band (v, bMid, 35, -15); band (v, bHigh, 0, -35); });
        add ("Impact Body", [] (Vals& v) { band (v, bLow, 55, 25); band (v, bMid, 40, 10); band (v, bHigh, 25, -25); });
        add ("Sword Ring", [] (Vals& v) { band (v, bMid, 25, 20); band (v, bHigh, 40, 55); });
        add ("Ambience Lift", [] (Vals& v) { band (v, bMid, -10, 40); band (v, bHigh, -10, 60); });
        add ("Gentle Glue", [] (Vals& v) { band (v, bLow, -20, 20); band (v, bMid, -20, 20); band (v, bHigh, -20, 20); });
        add ("Gate-ish", [] (Vals& v) { band (v, bLow, 0, -100); band (v, bMid, 0, -100); band (v, bHigh, 0, -100); });
        add ("Transients Only", [] (Vals& v) { band (v, bLow, 100, -100); band (v, bMid, 100, -100); band (v, bHigh, 100, -100); });
        return ps;
    }

    inline const std::vector<sk::Preset>& presets() { static const std::vector<sk::Preset> p = makePresets(); return p; }

    inline const char* help (int p)
    {
        if (p < kBands * kFields)
        {
            static thread_local std::string s;
            const std::string who = kBandNames[p / kFields];
            switch (p % kFields)
            {
                case fAttack: s = "How much the " + who + " band's attack is lifted (above 0) or softened (below 0). It works on how far a sound rises above its own slower level, so it needs no threshold: a quiet hit and a loud one are shaped the same."; break;
                case fSustain: s = "How much the " + who + " band's sustain is lifted (above 0) or shortened (below 0): the part of a sound that is falling away after its attack."; break;
                case fLevel: s = "Level of the " + who + " band after shaping."; break;
                default: s = "Hear only the " + who + " band (after shaping). More than one solo can be on."; break;
            }
            return s.c_str();
        }
        switch (p)
        {
            case pXLow: return "Where Low ends and Mid begins (Linkwitz-Riley, 24 dB per octave).";
            case pXHigh: return "Where Mid ends and High begins.";
            case pAtkTime: return "How long a sound counts as attacking: the slow follower the fast one is measured against takes this long to catch up. Short is only the click; long takes in the body of a hit.";
            case pSusTime: return "How long a decay counts as sustain: how slowly the slow follower lets go. Short shapes only the quick drop after a hit; long shapes the whole tail.";
            case pFloor: return "Below this level nothing is shaped, so a boosted sustain does not raise the noise floor.";
            case pStereo: return "Linked: both channels get the same gain (the louder channel decides). Dual: each channel is shaped on its own. Mid-Side: the middle and the sides are shaped separately (the sides' attacks widen or narrow).";
            case pDelta: return "Hear only what the shaper changes: the difference between the shaped sound and the original. Silent when everything is flat.";
            case pMatch: return "Keeps the output as loud as the input, so you judge the shaping and not the loudness.";
            case pMix: return "Parallel mix: 100 % is the shaped sound, lower brings in the original (time-aligned).";
            case pExport: return "What the chip at the bottom writes from the sound you kept (ARM INPUT or a dropped file): Stem bands (the shaped Low, Mid and High), Stem parts (the Transient, Body and Sustain of the sound before shaping) or Variations (the shaped sound, several times, each with small seeded changes to the shaping). Each is a mono file.";
            case pVarCount: return "How many variations the export makes.";
            case pVariance: return "How far each variation strays from your settings: at 100 % each band's Attack and Sustain move by up to 40 points and its Level by up to 4 dB. The changes come from the seed (re-roll in the gear), so the same seed gives the same set.";
            case pOutput: return "Output level.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            default: return "";
        }
    }
}
