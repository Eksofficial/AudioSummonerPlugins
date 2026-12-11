#pragma once

// Sanctum parameter table, presets and help (docs/SANCTUM.md). The bays are fixed for now: Veil, Litany, Hush,
// Binding, Brand, Undertow, Apse (in the Side Chapel) and Measure. 0.2: Veil, Litany, Binding and Undertow make
// sound (SanctumModules.h); Hush, Brand, Apse and Measure still pass it through.

#include "SkParams.h"

namespace snc
{
    enum ParamIndex
    {
        // the chain
        pInput, pOutput, pDelta, pMatch, pLowLat, pMonitor, pBlend,
        // I Veil (filter)
        vlIn, vlHp, vlLp, vlSlope, vlDrive,
        // II Litany (EQ)
        eqIn, eqHg, eqHf, eqPg, eqPf, eqBg, eqBf, eqLg, eqLf, eqShape,
        // III Hush (de-esser)
        hsIn, hsFreq, hsAmt, hsAuto, hsListen,
        // IV Binding (compressor)
        cpIn, cpChar, cpThr, cpRatio, cpAtt, cpRel, cpMake, cpAuto, cpSchp,
        // V Brand (saturator)
        brIn, brType, brDrive, brTone, brMix, brAuto,
        // VI Undertow (low end)
        unIn, unWeight, unTune, unRoom,
        // VII Apse (reverb, the Side Chapel)
        rvIn, rvRoom, rvSize, rvDecay, rvPre, rvMix, rvDuck, rvFreeze,
        // VIII Measure (loudness target)
        lmIn, lmTarget, lmGain, lmCeil, lmRel, lmLook, lmTp,
        kNumParams
    };

    inline const char* const kMonitor[] = { "Stereo", "Binaural", "Lo/Ro", "Lt/Rt", "Mono" };
    inline const char* const kSlope[]   = { "12", "24", "48" };
    inline const char* const kShape[]   = { "Bell", "Shelf" };
    inline const char* const kChar[]    = { "Opto", "VCA", "FET", "Glue" };
    inline const char* const kSatType[] = { "Tape", "Tube", "Iron", "Diode", "Fold", "Rust" };
    inline const char* const kRoom[]    = { "Chamber", "Small Hall", "Cathedral", "Plate", "Crypt", "Forest" };
    inline const char* const kTarget[]  = { "-14", "-16", "-18", "-23" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont   ("input",   "Input",        -24.0f, 24.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("output",  "Output",       -24.0f, 24.0f, 0.1f, 0.0f, 1, "dB"),
        sk::toggle ("delta",   "Delta",        false),
        sk::toggle ("match",   "Match",        true),
        sk::toggle ("lowlat",  "Low Latency",  false),
        sk::choice ("monitor", "Monitor",      kMonitor, 0),
        sk::cont   ("blend",   "Chapel Blend", 0.0f, 100.0f, 1.0f, 18.0f, 0, "%"),

        sk::toggle ("vl_in",    "Veil In",        true),
        sk::cont   ("vl_hp",    "Veil High Pass", 20.0f, 1000.0f, 1.0f, 90.0f, 0, "Hz", 150.0f),
        sk::cont   ("vl_lp",    "Veil Low Pass",  1000.0f, 20000.0f, 10.0f, 16000.0f, 0, "Hz", 6000.0f),
        sk::choice ("vl_slope", "Veil Slope",     kSlope, 1),
        sk::cont   ("vl_drive", "Veil Drive",     0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),

        sk::toggle ("eq_in",  "Litany In",            true),
        sk::cont   ("eq_hg",  "Litany High Gain",     -12.0f, 12.0f, 0.1f, 1.2f, 1, "dB"),
        sk::cont   ("eq_hf",  "Litany High Freq",     2000.0f, 20000.0f, 10.0f, 10000.0f, 0, "Hz", 7000.0f),
        sk::cont   ("eq_pg",  "Litany Presence Gain", -12.0f, 12.0f, 0.1f, 2.0f, 1, "dB"),
        sk::cont   ("eq_pf",  "Litany Presence Freq", 500.0f, 8000.0f, 10.0f, 3200.0f, 0, "Hz", 2500.0f),
        sk::cont   ("eq_bg",  "Litany Body Gain",     -12.0f, 12.0f, 0.1f, -1.5f, 1, "dB"),
        sk::cont   ("eq_bf",  "Litany Body Freq",     100.0f, 1000.0f, 1.0f, 220.0f, 0, "Hz", 300.0f),
        sk::cont   ("eq_lg",  "Litany Low Gain",      -12.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("eq_lf",  "Litany Low Freq",      20.0f, 300.0f, 1.0f, 80.0f, 0, "Hz", 80.0f),
        sk::choice ("eq_shape", "Litany Band Shape",  kShape, 1),

        sk::toggle ("hs_in",     "Hush In",     true),
        sk::cont   ("hs_freq",   "Hush Freq",   3000.0f, 12000.0f, 10.0f, 6800.0f, 0, "Hz"),
        sk::cont   ("hs_amt",    "Hush Amount", 0.0f, 100.0f, 1.0f, 45.0f, 0, "%"),
        sk::toggle ("hs_auto",   "Hush Auto",   true),
        sk::toggle ("hs_listen", "Hush Listen", false),

        sk::toggle ("cp_in",    "Binding In",        true),
        sk::choice ("cp_char",  "Binding Character", kChar, 1),
        sk::cont   ("cp_thr",   "Binding Threshold", -60.0f, 0.0f, 0.1f, -18.0f, 1, "dB"),
        sk::cont   ("cp_ratio", "Binding Ratio",     1.0f, 20.0f, 0.1f, 4.0f, 1, ":1", 4.0f),
        sk::cont   ("cp_att",   "Binding Attack",    0.1f, 100.0f, 0.1f, 8.0f, 1, "ms", 10.0f),
        sk::cont   ("cp_rel",   "Binding Release",   10.0f, 1000.0f, 1.0f, 90.0f, 0, "ms", 120.0f),
        sk::cont   ("cp_make",  "Binding Makeup",    0.0f, 24.0f, 0.1f, 0.0f, 1, "dB"),
        sk::toggle ("cp_auto",  "Binding Auto",      true),
        sk::toggle ("cp_schp",  "Binding SC HP",     false),

        sk::toggle ("br_in",    "Brand In",        true),
        sk::choice ("br_type",  "Brand Type",      kSatType, 0),
        sk::cont   ("br_drive", "Brand Drive",     0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont   ("br_tone",  "Brand Tone",      -100.0f, 100.0f, 1.0f, 0.0f, 0, ""),
        sk::cont   ("br_mix",   "Brand Mix",       0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::toggle ("br_auto",  "Brand Auto Gain", true),

        sk::toggle ("un_in",     "Undertow In",        true),
        sk::cont   ("un_weight", "Undertow Weight",    -100.0f, 100.0f, 1.0f, -25.0f, 0, "%"),
        sk::cont   ("un_tune",   "Undertow Tune",      30.0f, 160.0f, 1.0f, 70.0f, 0, "Hz", 70.0f),
        sk::cont   ("un_room",   "Undertow Make Room", 0.0f, 100.0f, 1.0f, 20.0f, 0, "%"),

        sk::toggle ("rv_in",     "Apse In",        true),
        sk::choice ("rv_room",   "Apse Room",      kRoom, 1),
        sk::cont   ("rv_size",   "Apse Size",      0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("rv_decay",  "Apse Decay",     0.2f, 10.0f, 0.01f, 1.2f, 2, "s", 2.0f),
        sk::cont   ("rv_pre",    "Apse Pre-delay", 0.0f, 200.0f, 1.0f, 15.0f, 0, "ms"),
        sk::cont   ("rv_mix",    "Apse Mix",       0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::toggle ("rv_duck",   "Apse Duck",      false),
        sk::toggle ("rv_freeze", "Apse Freeze",    false),

        sk::toggle ("lm_in",     "Measure In",         true),
        sk::choice ("lm_target", "Measure Target",     kTarget, 2),
        sk::cont   ("lm_gain",   "Measure Gain",       -12.0f, 24.0f, 0.1f, 4.0f, 1, "dB"),
        sk::cont   ("lm_ceil",   "Measure Ceiling",    -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::cont   ("lm_rel",    "Measure Release",    1.0f, 500.0f, 1.0f, 60.0f, 0, "ms", 60.0f),
        sk::cont   ("lm_look",   "Measure Look-ahead", 0.0f, 5.0f, 0.1f, 1.5f, 1, "ms"),
        sk::toggle ("lm_tp",     "Measure True Peak",  true),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Dialogue, Clean and Close", {} },
            { "Dialogue, Radio Far",   { { vlHp, 300 }, { vlLp, 4500 }, { vlDrive, 35 }, { eqPg, 4 }, { brType, 3 }, { brDrive, 55 }, { brMix, 80 }, { unIn, 0 }, { rvIn, 0 } } },
            { "Creature Roar",         { { vlHp, 40 }, { eqLg, 3 }, { eqBg, 2 }, { cpChar, 2 }, { cpRatio, 6 }, { brType, 1 }, { brDrive, 60 }, { unWeight, 45 }, { unTune, 55 }, { unRoom, 30 }, { rvRoom, 4 }, { lmTarget, 1 } } },
            { "Footsteps",             { { vlHp, 60 }, { eqBg, -3 }, { eqPg, 1.5f }, { hsIn, 0 }, { cpAtt, 3 }, { cpRel, 60 }, { brIn, 0 }, { unWeight, -40 }, { unTune, 80 }, { unRoom, 35 }, { rvRoom, 0 }, { pBlend, 10 } } },
            { "Impacts",               { { vlHp, 30 }, { eqLg, 4 }, { cpChar, 0 }, { cpThr, -12 }, { cpAtt, 20 }, { cpSchp, 1 }, { brType, 4 }, { brDrive, 45 }, { unWeight, 35 }, { unTune, 50 }, { unRoom, 25 }, { rvRoom, 2 }, { lmTarget, 0 } } },
            { "UI Clicks",             { { vlHp, 200 }, { eqHg, 2 }, { hsIn, 0 }, { cpRatio, 2 }, { brIn, 0 }, { unIn, 0 }, { rvIn, 0 }, { lmTarget, 1 } } },
            { "Ambience Bed",          { { vlHp, 50 }, { vlLp, 12000 }, { hsIn, 0 }, { cpChar, 3 }, { cpRatio, 2 }, { brType, 0 }, { brDrive, 15 }, { unWeight, -30 }, { unRoom, 30 }, { rvRoom, 5 }, { pBlend, 30 }, { lmTarget, 3 } } },
            { "Music Bus",             { { vlHp, 25 }, { eqHg, 1.5f }, { eqLg, 1 }, { hsIn, 0 }, { cpChar, 3 }, { cpRatio, 2 }, { cpThr, -14 }, { cpSchp, 1 }, { brDrive, 20 }, { unWeight, -10 }, { unTune, 55 }, { unRoom, 15 }, { rvIn, 0 }, { lmTarget, 0 } } },
            { "Master",                { { vlHp, 20 }, { eqHg, 0.5f }, { hsIn, 0 }, { cpChar, 3 }, { cpRatio, 1.5f }, { brIn, 0 }, { unWeight, 0 }, { unRoom, 0 }, { rvIn, 0 }, { lmTarget, 1 }, { lmCeil, -1 } } },
            { "Too Much Low End",      { { vlHp, 70 }, { vlSlope, 1 }, { eqLg, -3 }, { eqLf, 120 }, { eqBg, -2 }, { eqBf, 260 }, { hsIn, 0 }, { cpChar, 3 }, { cpRatio, 2.5f }, { cpThr, -20 }, { cpSchp, 1 }, { brIn, 0 }, { unWeight, -65 }, { unTune, 75 }, { unRoom, 45 }, { rvIn, 0 } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pInput:  return "Level into the rack.";
            case pOutput: return "Level out of the rack.";
            case pDelta:  return "Hear only what the whole chain changes (the chain against the dry sound).";
            case pMatch:  return "Holds the output at the input's loudness, so you judge the chain and not the level.";
            case pLowLat: return "Modules with look-ahead (Binding, Measure) drop it, and the chain's delay falls.";
            case pMonitor: return "How you listen: stereo, or a surround track folded to headphones (Binaural), to a matrix (Lo/Ro, Lt/Rt) or to one speaker.";
            case pBlend:  return "How much of the Side Chapel (the parallel lane through Apse) comes back into the chain.";
            case vlHp:    return "Veil: takes off rumble and low build-up below this, with a soft, slightly drooping corner.";
            case vlLp:    return "Veil: takes off the top above this.";
            case vlSlope: return "Veil: how steep both filters are, in dB an octave.";
            case vlDrive: return "Veil: warms the sound between the two filters (a biased tanh: even harmonics, level held).";
            case eqShape: return "Litany: the high and low bands as shelves (the low shelf with its passive-EQ dip and bump) or as bells.";
            case eqLg:    return "Litany: the low shelf. A cut here is the quick fix for too much low end.";
            case cpChar:  return "Binding: the detector circuit. Opto slow and smooth, VCA clean and exact, FET fast with bite, Glue for buses.";
            case cpAuto:  return "Binding: the makeup gain follows the average gain reduction; Makeup adds on top.";
            case cpSchp:  return "Binding: the detector ignores the lows (high pass at 120 Hz), so a heavy low end does not pump the whole sound.";
            case unWeight: return "Undertow: below 0 holds the lows back when they swell (a boomy note, a proximity swell); above 0 adds weight and harmonics that read on small speakers.";
            case unTune:  return "Undertow: where the low end sits. The split is at 1.6 x Tune, the lift at Tune.";
            case unRoom:  return "Undertow: dips the low mids (3.5 x Tune) while the lows play, so the mud goes and the low end reads.";
            case hsIn: case hsFreq: case hsAmt: case hsAuto: case hsListen:
            case brIn: case brType: case brDrive: case brTone: case brMix: case brAuto:
            case rvIn: case rvRoom: case rvSize: case rvDecay: case rvPre: case rvMix: case rvDuck: case rvFreeze:
            case lmIn: case lmTarget: case lmGain: case lmCeil: case lmRel: case lmLook: case lmTp:
                return "Not built yet: this control is saved but does not change the sound.";
            default: return "";
        }
    }
}
