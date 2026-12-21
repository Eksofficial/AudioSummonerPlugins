#pragma once

// Sanctum parameter table, presets and help (docs/SANCTUM.md). 0.4: twenty-two cards, any card in any of the eight
// bays (slot1..slot8, saved with the session, not automated), a twist on each of the first eight, and the rack's birth
// (Moon, Age). New parameters go on the end, so sessions and presets from 0.3 load as they were.

#include <algorithm>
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
        // 0.4: a twist for each of the first eight
        vlHaunt, eqSwing, hsMercy, cpTremble, brHunger, unPull, rvSeance, lmIron,
        // the rack: its birth, and what sits in each bay
        gMoon, gAge, slot1, slot2, slot3, slot4, slot5, slot6, slot7, slot8,
        // IX Vigil (gate)
        vgIn, vgThr, vgRange, vgRel, vgDarken, vgKey,
        // X Seal (limiter)
        seIn, seGain, seCeil, seRel, seWax,
        // XI Strike (transients)
        stIn, stAttack, stSustain, stSpeed, stAnvil, stTune,
        // XII Choir (chorus)
        chIn, chVoices, chRate, chDepth, chWidth, chAge, chMix,
        // XIII Echoes (tape delay)
        ecIn, ecTime, ecFb, ecTone, ecWear, ecScatter, ecPing, ecMix,
        // XIV Gilding (passive EQ)
        gdIn, gdLowBoost, gdLowAtten, gdLowFreq, gdHighBoost, gdHighFreq, gdHighAtten,
        // XV Shackle (vari-mu)
        shIn, shSqueeze, shSpeed, shStrain, shRattle, shMix,
        // XVI Covenant (bus glue)
        cvIn, cvThr, cvRatio, cvAttack, cvRelease, cvMix, cvOath,
        // XVII Scroll (tape)
        scIn, scDrive, scWow, scFlutter, scBump, scHiss, scSpeed, scAge,
        // XVIII Shear (clipper)
        srIn, srType, srInput, srCeil, srOutput, srShatter,
        // XIX Wings (width)
        wgIn, wgWidth, wgBass, wgFlap, wgRate, wgMono,
        // XX Absolve (resonances)
        abIn, abDepth, abFocus, abSpeed, abSharp,
        // XXI Pilgrim (distance)
        pgIn, pgDistance, pgAir, pgWander, pgSide,
        // XXII Flagellant (compressor)
        flIn, flVow, flPenance, flOmen, flAbsolution, flTithe, flCommunion, flVeil, flVoice, flHeresy, flSacrifice, flConfession,
        kNumParams
    };

    inline const char* const kMonitor[] = { "Stereo", "Binaural", "Lo/Ro", "Lt/Rt", "Mono" };
    inline const char* const kSlope[]   = { "12", "24", "48" };
    inline const char* const kShape[]   = { "Bell", "Shelf" };
    inline const char* const kChar[]    = { "Opto", "VCA", "FET", "Glue" };
    inline const char* const kSatType[] = { "Tape", "Tube", "Iron", "Diode", "Fold", "Rust" };
    inline const char* const kRoom[]    = { "Chamber", "Small Hall", "Cathedral", "Plate", "Crypt", "Forest" };
    inline const char* const kTarget[]  = { "-14", "-16", "-18", "-23" };
    inline const char* const kMoon[]    = { "New", "Waxing Crescent", "First Quarter", "Waxing Gibbous", "Full", "Waning Gibbous", "Last Quarter", "Waning Crescent" };
    inline const char* const kAge[]     = { "Mint", "Clean", "Worn", "Relic" };
    // the cards, in the order of their numbers (0: the bay is empty)
    inline const char* const kModule[]  = { "Empty", "Veil", "Litany", "Hush", "Binding", "Brand", "Undertow", "Apse", "Measure",
                                            "Vigil", "Seal", "Strike", "Choir", "Echoes", "Gilding", "Shackle", "Covenant",
                                            "Scroll", "Shear", "Wings", "Absolve", "Pilgrim", "Flagellant" };
    constexpr int kNumModules = 23;
    enum ModuleId { mEmpty, mVeil, mLitany, mHush, mBinding, mBrand, mUndertow, mApse, mMeasure,
                    mVigil, mSeal, mStrike, mChoir, mEchoes, mGilding, mShackle, mCovenant,
                    mScroll, mShear, mWings, mAbsolve, mPilgrim, mFlagellant };
    inline const char* const kVoices[]  = { "1", "2", "3", "4" };
    inline const char* const kLowHz[]   = { "20", "30", "60", "100" };
    inline const char* const kHighHz[]  = { "3k", "4k", "5k", "8k", "10k", "12k", "16k" };
    inline const char* const kVmSpeed[] = { "Slow", "Medium", "Fast" };
    inline const char* const kCvRatio[] = { "1.5", "2", "4", "10" };
    inline const char* const kCvAtt[]   = { "0.1", "0.3", "1", "3", "10", "30" };
    inline const char* const kCvRel[]   = { "0.1", "0.3", "0.6", "1.2", "Auto" };
    inline const char* const kIps[]     = { "7.5", "15", "30" };
    inline const char* const kEdge[]    = { "Soft", "Hard", "Tape", "Glass" };
    inline const char* const kFocus[]   = { "Full", "Low", "Mid", "High" };
    inline const char* const kVoice[]   = { "Monk", "Zealot", "Heretic" };
    inline const char* const kHeresy[]  = { "Off", "Width", "Tilt" };

    // a bay's card, as saved: hidden from automation (a host moving it would tear the rack apart mid-play)
    inline sk::ParamInfo slotParam (const char* id, const char* name, int def)
    {
        auto p = sk::choice (id, name, kModule, def);
        p.automatable = false;
        return p;
    }
    inline sk::ParamInfo hidden (sk::ParamInfo p) { p.automatable = false; return p; }

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont   ("input",   "Input",        -24.0f, 24.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("output",  "Output",       -24.0f, 24.0f, 0.1f, 0.0f, 1, "dB"),
        sk::toggle ("delta",   "Delta",        false),
        sk::toggle ("match",   "Match",        false),   // 0.15: off for a new rack (it was on, and turned every boost back down)
        sk::toggle ("lowlat",  "Low Latency",  false),
        sk::choice ("monitor", "Monitor",      kMonitor, 0),
        sk::cont   ("blend",   "Chapel Blend", 0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),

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
        sk::cont   ("br_mix",   "Brand Mix",       0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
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
        sk::cont   ("lm_gain",   "Measure Gain",       -12.0f, 24.0f, 0.1f, 6.0f, 1, "dB"),   // 0.15: 6 (was 4, and never reached the ceiling)
        sk::cont   ("lm_ceil",   "Measure Ceiling",    -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::cont   ("lm_rel",    "Measure Release",    1.0f, 500.0f, 1.0f, 60.0f, 0, "ms", 60.0f),
        sk::cont   ("lm_look",   "Measure Look-ahead", 0.0f, 5.0f, 0.1f, 1.5f, 1, "ms"),
        sk::toggle ("lm_tp",     "Measure True Peak",  true),

        sk::cont   ("vl_haunt",   "Veil Haunt",      0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("eq_swing",   "Litany Swing",    0.0f, 100.0f, 1.0f, 20.0f, 0, "%"),
        sk::cont   ("hs_mercy",   "Hush Mercy",      0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("cp_tremble", "Binding Tremble", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("br_hunger",  "Brand Hunger",    0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("un_pull",    "Undertow Pull",   0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("rv_seance",  "Apse Seance",     0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("lm_iron",    "Measure Iron",    0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),

        sk::choice ("moon", "Moon", kMoon, 0),
        sk::choice ("age",  "Age",  kAge, 1),
        slotParam ("slot1", "Bay I",    mVeil),
        slotParam ("slot2", "Bay II",   mLitany),
        slotParam ("slot3", "Bay III",  mHush),
        slotParam ("slot4", "Bay IV",   mBinding),
        slotParam ("slot5", "Bay V",    mBrand),
        slotParam ("slot6", "Bay VI",   mUndertow),
        slotParam ("slot7", "Side Chapel", mApse),
        slotParam ("slot8", "Bay VIII", mMeasure),

        sk::toggle ("vg_in",     "Vigil In",        true),
        sk::cont   ("vg_thr",    "Vigil Threshold", -80.0f, 0.0f, 0.1f, -40.0f, 1, "dB"),   // 0.15: -40 (was -50)
        sk::cont   ("vg_range",  "Vigil Range",     0.0f, 80.0f, 0.1f, 40.0f, 1, "dB"),
        sk::cont   ("vg_rel",    "Vigil Release",   5.0f, 2000.0f, 1.0f, 150.0f, 0, "ms", 200.0f),
        sk::cont   ("vg_darken", "Vigil Darken",    0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("vg_key",    "Vigil Key",       20.0f, 2000.0f, 1.0f, 80.0f, 0, "Hz", 200.0f),

        sk::toggle ("se_in",   "Seal In",      true),
        sk::cont   ("se_gain", "Seal Gain",    0.0f, 24.0f, 0.1f, 6.0f, 1, "dB"),   // 0.15: 6 (was 0: it never touched the ceiling)
        sk::cont   ("se_ceil", "Seal Ceiling", -12.0f, 0.0f, 0.1f, -0.3f, 1, "dB"),
        sk::cont   ("se_rel",  "Seal Release", 1.0f, 1000.0f, 1.0f, 120.0f, 0, "ms", 120.0f),
        sk::cont   ("se_wax",  "Seal Wax",     0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),

        sk::toggle ("st_in",      "Strike In",      true),
        sk::cont   ("st_attack",  "Strike Attack",  -100.0f, 100.0f, 1.0f, 25.0f, 0, "%"),   // 0.15: 25 (was 0: the card did nothing)
        sk::cont   ("st_sustain", "Strike Sustain", -100.0f, 100.0f, 1.0f, -20.0f, 0, "%"),   // 0.15: -20 (was 0)
        sk::cont   ("st_speed",   "Strike Speed",   1.0f, 100.0f, 0.1f, 10.0f, 1, "ms", 15.0f),
        sk::cont   ("st_anvil",   "Strike Anvil",   0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("st_tune",    "Strike Tune",    40.0f, 2000.0f, 1.0f, 220.0f, 0, "Hz", 300.0f),

        sk::toggle ("ch_in",     "Choir In",     true),
        sk::choice ("ch_voices", "Choir Voices", kVoices, 1),
        sk::cont   ("ch_rate",   "Choir Rate",   0.05f, 8.0f, 0.01f, 0.6f, 2, "Hz", 1.0f),
        sk::cont   ("ch_depth",  "Choir Depth",  0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("ch_width",  "Choir Width",  0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont   ("ch_age",    "Choir Age",    0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("ch_mix",    "Choir Mix",    0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),

        sk::toggle ("ec_in",      "Echoes In",       true),
        sk::cont   ("ec_time",    "Echoes Time",     20.0f, 2000.0f, 1.0f, 320.0f, 0, "ms", 350.0f),
        sk::cont   ("ec_fb",      "Echoes Feedback", 0.0f, 95.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont   ("ec_tone",    "Echoes Tone",     -100.0f, 100.0f, 1.0f, -20.0f, 0, ""),
        sk::cont   ("ec_wear",    "Echoes Wear",     0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("ec_scatter", "Echoes Scatter",  0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::toggle ("ec_ping",    "Echoes Ping Pong", false),
        sk::cont   ("ec_mix",     "Echoes Mix",      0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),

        sk::toggle ("gd_in",     "Gilding In",         true),
        sk::cont   ("gd_lboost", "Gilding Low Boost",  0.0f, 10.0f, 0.1f, 0.0f, 1, ""),
        sk::cont   ("gd_latten", "Gilding Low Atten",  0.0f, 10.0f, 0.1f, 0.0f, 1, ""),
        sk::choice ("gd_lfreq",  "Gilding Low Freq",   kLowHz, 1),
        sk::cont   ("gd_hboost", "Gilding High Boost", 0.0f, 10.0f, 0.1f, 0.0f, 1, ""),
        sk::choice ("gd_hfreq",  "Gilding High Freq",  kHighHz, 3),
        sk::cont   ("gd_hatten", "Gilding High Atten", 0.0f, 10.0f, 0.1f, 0.0f, 1, ""),

        sk::toggle ("sh_in",      "Shackle In",      true),
        sk::cont   ("sh_squeeze", "Shackle Squeeze", 0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::choice ("sh_speed",   "Shackle Speed",   kVmSpeed, 1),
        sk::cont   ("sh_strain",  "Shackle Strain",  0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("sh_rattle",  "Shackle Rattle",  0.0f, 100.0f, 1.0f, 10.0f, 0, "%"),
        sk::cont   ("sh_mix",     "Shackle Mix",     0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),

        sk::toggle ("cv_in",      "Covenant In",        true),
        sk::cont   ("cv_thr",     "Covenant Threshold", -40.0f, 0.0f, 0.1f, -24.0f, 1, "dB"),   // 0.15: -24 (was -12: it barely worked)
        sk::choice ("cv_ratio",   "Covenant Ratio",     kCvRatio, 1),
        sk::choice ("cv_attack",  "Covenant Attack",    kCvAtt, 3),
        sk::choice ("cv_release", "Covenant Release",   kCvRel, 4),
        sk::cont   ("cv_mix",     "Covenant Mix",       0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::toggle ("cv_oath",    "Covenant Oath",      false),

        sk::toggle ("sc_in",      "Scroll In",      true),
        sk::cont   ("sc_drive",   "Scroll Drive",   0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("sc_wow",     "Scroll Wow",     0.0f, 100.0f, 1.0f, 20.0f, 0, "%"),
        sk::cont   ("sc_flutter", "Scroll Flutter", 0.0f, 100.0f, 1.0f, 20.0f, 0, "%"),
        sk::cont   ("sc_bump",    "Scroll Bump",    0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("sc_hiss",    "Scroll Hiss",    0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("sc_speed",   "Scroll Speed",   kIps, 1),
        sk::cont   ("sc_age",     "Scroll Age",     0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),

        sk::toggle ("sr_in",      "Shear In",      true),
        sk::choice ("sr_type",    "Shear Edge",    kEdge, 0),
        sk::cont   ("sr_input",   "Shear Input",   -12.0f, 24.0f, 0.1f, 6.0f, 1, "dB"),   // 0.15: 6 (was 0: nothing reached the ceiling)
        sk::cont   ("sr_ceil",    "Shear Ceiling", -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::cont   ("sr_output",  "Shear Output",  -12.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("sr_shatter", "Shear Shatter", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),

        sk::toggle ("wg_in",    "Wings In",        true),
        sk::cont   ("wg_width", "Wings Width",     0.0f, 200.0f, 1.0f, 140.0f, 0, "%"),   // 0.15: 140 (was 100: unchanged)
        sk::cont   ("wg_bass",  "Wings Bass Mono", 0.0f, 400.0f, 1.0f, 0.0f, 0, "Hz"),
        sk::cont   ("wg_flap",  "Wings Flap",      0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("wg_rate",  "Wings Rate",      0.02f, 2.0f, 0.01f, 0.15f, 2, "Hz", 0.3f),
        sk::toggle ("wg_mono",  "Wings Mono",      false),

        sk::toggle ("ab_in",    "Absolve In",    true),
        sk::cont   ("ab_depth", "Absolve Depth", 0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),   // 0.15: 60 (was 40)
        sk::choice ("ab_focus", "Absolve Focus", kFocus, 0),
        sk::cont   ("ab_speed", "Absolve Speed", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("ab_sharp", "Absolve Sharp", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),

        sk::toggle ("pg_in",       "Pilgrim In",       true),
        sk::cont   ("pg_distance", "Pilgrim Distance", 0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),   // 0.15: 25 (was 0: unchanged)
        sk::cont   ("pg_air",      "Pilgrim Air",      0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("pg_wander",   "Pilgrim Wander",   0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("pg_side",     "Pilgrim Side",     -100.0f, 100.0f, 1.0f, 0.0f, 0, ""),

        sk::toggle ("fl_in",         "Flagellant In",         true),
        sk::cont   ("fl_vow",        "Flagellant Vow",        -60.0f, 0.0f, 0.1f, -18.0f, 1, "dB"),
        sk::cont   ("fl_penance",    "Flagellant Penance",    1.0f, 20.0f, 0.1f, 4.0f, 1, ":1", 4.0f),
        sk::cont   ("fl_omen",       "Flagellant Omen",       0.1f, 100.0f, 0.1f, 10.0f, 1, "ms", 10.0f),
        sk::cont   ("fl_absolution", "Flagellant Absolution", 10.0f, 2000.0f, 1.0f, 150.0f, 0, "ms", 200.0f),
        sk::cont   ("fl_tithe",      "Flagellant Tithe",      -12.0f, 24.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("fl_communion",  "Flagellant Communion",  0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("fl_veil",       "Flagellant Veil",       20.0f, 500.0f, 1.0f, 20.0f, 0, "Hz", 100.0f),
        sk::choice ("fl_voice",      "Flagellant Voice",      kVoice, 0),
        sk::choice ("fl_heresy",     "Flagellant Heresy",     kHeresy, 0),
        sk::toggle ("fl_sacrifice",  "Flagellant Sacrifice",  false),
        hidden (sk::toggle ("fl_confess", "Flagellant Confession", false)),
    };

    // Chain presets: "Category, Name" (the window's preset menu has a submenu for each category). The first ten keep their places
    // (sessions remember a preset by its number). A card that is not in the default chain comes in with its slot value.
    // 0.15 moved some defaults so a card works the moment it is dropped in (a preset rides the default of what it does not
    // set). Presets made before keep their sound: each gets the old value of every moved default it does not set itself.
    struct OldDefault { int param; float value; };
    inline const std::vector<OldDefault>& oldDefaults()
    {
        static const std::vector<OldDefault> v = { { lmGain, 4.0f }, { vgThr, -50.0f }, { seGain, 0.0f }, { stAttack, 0.0f }, { stSustain, 0.0f },
                                                   { cvThr, -12.0f }, { srInput, 0.0f }, { wgWidth, 100.0f }, { abDepth, 40.0f }, { pgDistance, 0.0f } };
        return v;
    }
    // only: the controls a preset may set (all of them for a chain preset, -1; a card's own for a card preset)
    inline void keepOldDefaults (std::vector<std::pair<int, float>>& vals, const std::vector<int>* only = nullptr)
    {
        for (const auto& o : oldDefaults())
        {
            if (only != nullptr && std::find (only->begin(), only->end(), o.param) == only->end()) continue;
            bool set = false;
            for (const auto& kv : vals) if (kv.first == o.param) set = true;
            if (! set) vals.push_back ({ o.param, o.value });
        }
    }

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p = []
        {
        std::vector<sk::Preset> p =
        {
            { "Dialogue, Clean and Close", {} },
            { "Dialogue, Radio Far",   { { vlHp, 300 }, { vlLp, 4500 }, { vlDrive, 35 }, { eqPg, 4 }, { brType, 3 }, { brDrive, 55 }, { brMix, 80 }, { unIn, 0 }, { rvIn, 0 } } },
            { "Creature, Roar",        { { vlHp, 40 }, { eqLg, 3 }, { eqBg, 2 }, { cpChar, 2 }, { cpRatio, 6 }, { brType, 1 }, { brDrive, 60 }, { unWeight, 45 }, { unTune, 55 }, { unRoom, 30 }, { rvRoom, 4 }, { lmTarget, 1 } } },
            { "Foley, Footsteps",      { { vlHp, 60 }, { eqBg, -3 }, { eqPg, 1.5f }, { hsIn, 0 }, { cpAtt, 3 }, { cpRel, 60 }, { brIn, 0 }, { unWeight, -40 }, { unTune, 80 }, { unRoom, 35 }, { rvRoom, 0 }, { pBlend, 10 } } },
            { "Impact, Hits",          { { vlHp, 30 }, { eqLg, 4 }, { cpChar, 0 }, { cpThr, -12 }, { cpAtt, 20 }, { cpSchp, 1 }, { brType, 4 }, { brDrive, 45 }, { unWeight, 35 }, { unTune, 50 }, { unRoom, 25 }, { rvRoom, 2 }, { lmTarget, 0 } } },
            { "UI, Clicks",            { { vlHp, 200 }, { eqHg, 2 }, { hsIn, 0 }, { cpRatio, 2 }, { brIn, 0 }, { unIn, 0 }, { rvIn, 0 }, { lmTarget, 1 } } },
            { "Ambience, Bed",         { { vlHp, 50 }, { vlLp, 12000 }, { hsIn, 0 }, { cpChar, 3 }, { cpRatio, 2 }, { brType, 0 }, { brDrive, 15 }, { unWeight, -30 }, { unRoom, 30 }, { rvRoom, 5 }, { pBlend, 30 }, { lmTarget, 3 } } },
            { "Music, Bus",            { { vlHp, 25 }, { eqHg, 1.5f }, { eqLg, 1 }, { hsIn, 0 }, { cpChar, 3 }, { cpRatio, 2 }, { cpThr, -14 }, { cpSchp, 1 }, { brDrive, 20 }, { unWeight, -10 }, { unTune, 55 }, { unRoom, 15 }, { rvIn, 0 }, { lmTarget, 0 } } },
            { "Master, Final",         { { vlHp, 20 }, { eqHg, 0.5f }, { hsIn, 0 }, { cpChar, 3 }, { cpRatio, 1.5f }, { brIn, 0 }, { unWeight, 0 }, { unRoom, 0 }, { rvIn, 0 }, { lmTarget, 1 }, { lmCeil, -1 } } },
            { "Fix, Too Much Low End", { { vlHp, 70 }, { vlSlope, 1 }, { eqLg, -3 }, { eqLf, 120 }, { eqBg, -2 }, { eqBf, 260 }, { hsIn, 0 }, { cpChar, 3 }, { cpRatio, 2.5f }, { cpThr, -20 }, { cpSchp, 1 }, { brIn, 0 }, { unWeight, -65 }, { unTune, 75 }, { unRoom, 45 }, { rvIn, 0 } } },

            // ---- Dialogue
            { "Dialogue, Warm Narration", { { vlHp, 70 }, { eqLg, 1.5f }, { eqLf, 110 }, { eqBg, 1 }, { eqBf, 250 }, { eqPg, 1.5f }, { hsAmt, 55 }, { cpChar, 0 }, { cpThr, -22 }, { cpRatio, 3 }, { brType, 1 }, { brDrive, 25 }, { brMix, 40 }, { unWeight, 10 }, { unTune, 90 }, { unRoom, 10 }, { pBlend, 0 } } },
            { "Dialogue, Broadcast", { { vlHp, 80 }, { eqLg, 2 }, { eqLf, 100 }, { eqBg, -2 }, { eqPg, 3 }, { eqPf, 3500 }, { hsAmt, 60 }, { cpChar, 2 }, { cpThr, -24 }, { cpRatio, 5 }, { cpAtt, 5 }, { cpRel, 70 }, { brType, 0 }, { brDrive, 30 }, { lmGain, 6 }, { pBlend, 0 } } },
            { "Dialogue, Podcast Tight", { { vlHp, 90 }, { vlSlope, 2 }, { eqPg, 2.5f }, { hsAmt, 55 }, { cpChar, 1 }, { cpThr, -24 }, { cpRatio, 4 }, { cpMake, 2 }, { brType, 1 }, { brDrive, 20 }, { slot6, mVigil }, { vgThr, -48 }, { vgRange, 18 }, { vgRel, 120 }, { vgKey, 120 }, { pBlend, 0 }, { lmTarget, 1 } } },
            { "Dialogue, Phone Call", { { vlHp, 400 }, { vlLp, 3400 }, { vlSlope, 2 }, { vlDrive, 40 }, { eqPg, 4 }, { eqPf, 1800 }, { eqHg, -4 }, { brType, 3 }, { brDrive, 50 }, { unIn, 0 }, { pBlend, 0 } } },
            { "Dialogue, Walkie Talkie", { { vlHp, 500 }, { vlLp, 2800 }, { vlSlope, 2 }, { vlDrive, 60 }, { eqPg, 5 }, { eqPf, 1500 }, { cpChar, 2 }, { cpThr, -30 }, { cpRatio, 10 }, { brType, 5 }, { brDrive, 55 }, { brMix, 70 }, { unIn, 0 }, { pBlend, 0 } } },
            { "Dialogue, Whisper Lift", { { vlHp, 100 }, { eqHg, 3 }, { eqPg, 2.5f }, { hsAmt, 65 }, { cpChar, 0 }, { cpThr, -34 }, { cpRatio, 3 }, { cpMake, 3 }, { unWeight, 0 }, { unRoom, 5 }, { lmGain, 8 }, { pBlend, 0 } } },
            { "Dialogue, Shouting Tamed", { { vlHp, 90 }, { eqPg, -1 }, { hsAmt, 65 }, { cpChar, 2 }, { cpThr, -16 }, { cpRatio, 6 }, { cpAtt, 3 }, { slot5, mShear }, { srType, 0 }, { srInput, 3 }, { srCeil, -5 }, { pBlend, 0 } } },
            { "Dialogue, Boxy Room Fix", { { vlHp, 80 }, { eqBg, -4 }, { eqBf, 320 }, { eqPg, 1 }, { hsAmt, 40 }, { slot5, mAbsolve }, { abDepth, 55 }, { abFocus, 2 }, { rvIn, 0 }, { pBlend, 0 } } },
            { "Dialogue, Behind a Wall", { { vlHp, 120 }, { vlLp, 4200 }, { eqPg, -2 }, { hsIn, 0 }, { slot5, mPilgrim }, { pgDistance, 35 }, { pgAir, 65 }, { unIn, 0 }, { pBlend, 0 } } },
            { "Dialogue, Intimate Close", { { vlHp, 60 }, { vlLp, 14000 }, { eqHg, 2 }, { eqLg, 1 }, { eqLf, 120 }, { hsAmt, 70 }, { hsMercy, 40 }, { cpChar, 0 }, { cpThr, -26 }, { cpRatio, 2.5f }, { brType, 1 }, { brDrive, 20 }, { brMix, 35 }, { pBlend, 0 } } },
            { "Dialogue, In a Hall", { { vlHp, 90 }, { eqPg, 1.5f }, { hsAmt, 50 }, { cpChar, 1 }, { cpThr, -22 }, { cpRatio, 3 }, { rvRoom, 1 }, { rvSize, 60 }, { rvDecay, 1.8f }, { rvPre, 30 }, { pBlend, 22 } } },
            { "Dialogue, Dubbing Match", { { vlHp, 110 }, { vlLp, 9000 }, { eqPg, 2 }, { eqBg, -2 }, { hsAmt, 55 }, { cpChar, 1 }, { cpThr, -20 }, { cpRatio, 3 }, { slot5, mPilgrim }, { pgDistance, 20 }, { rvRoom, 0 }, { rvDecay, 0.5f }, { pBlend, 12 } } },
            { "Dialogue, Voice-Over Gate", { { vlHp, 85 }, { vlSlope, 1 }, { eqPg, 2.5f }, { hsAmt, 50 }, { cpChar, 1 }, { cpThr, -22 }, { cpRatio, 3 }, { slot5, mVigil }, { vgThr, -52 }, { vgRange, 22 }, { vgRel, 180 }, { vgKey, 100 }, { unIn, 0 }, { pBlend, 0 } } },

            // ---- Creature
            { "Creature, Giant Growl", { { vlHp, 30 }, { eqLg, 4 }, { eqLf, 60 }, { eqBg, -1 }, { cpChar, 2 }, { cpRatio, 6 }, { brType, 4 }, { brDrive, 35 }, { brMix, 50 }, { unWeight, 25 }, { unTune, 45 }, { unRoom, 25 }, { rvRoom, 2 }, { rvSize, 70 }, { rvDecay, 2.5f }, { pBlend, 25 } } },
            { "Creature, Small Chitter", { { vlHp, 400 }, { eqHg, 4 }, { eqPg, 3 }, { hsIn, 0 }, { cpChar, 2 }, { cpAtt, 2 }, { cpRatio, 5 }, { brType, 3 }, { brDrive, 50 }, { slot6, mChoir }, { chVoices, 2 }, { chDepth, 60 }, { chRate, 3 }, { chMix, 40 }, { rvRoom, 5 }, { pBlend, 15 } } },
            { "Creature, Demon Voice", { { vlHp, 50 }, { eqLg, 3 }, { eqLf, 90 }, { cpChar, 2 }, { cpRatio, 5 }, { brType, 5 }, { brDrive, 70 }, { slot6, mChoir }, { chVoices, 2 }, { chRate, 0.1f }, { chDepth, 80 }, { chAge, 80 }, { chMix, 65 }, { rvRoom, 4 }, { rvDecay, 3 }, { pBlend, 30 } } },
            { "Creature, Ghost Wail", { { vlHp, 300 }, { vlHaunt, 70 }, { eqHg, 3 }, { hsAmt, 55 }, { cpChar, 0 }, { brType, 0 }, { brDrive, 20 }, { unIn, 0 }, { rvRoom, 2 }, { rvSize, 80 }, { rvDecay, 5 }, { rvSeance, 60 }, { pBlend, 45 } } },
            { "Creature, Swamp Thing", { { vlHp, 60 }, { vlLp, 5000 }, { eqLg, 3 }, { eqBg, 2 }, { cpChar, 0 }, { cpRatio, 4 }, { brType, 5 }, { brDrive, 60 }, { brHunger, 40 }, { unWeight, 35 }, { unTune, 60 }, { rvRoom, 5 }, { rvDecay, 2.2f }, { pBlend, 25 } } },
            { "Creature, Beast Breath", { { vlHp, 80 }, { eqLg, 2 }, { eqPg, -1 }, { hsIn, 0 }, { cpChar, 0 }, { cpThr, -26 }, { cpRatio, 3 }, { brType, 1 }, { brDrive, 30 }, { unWeight, 30 }, { unTune, 70 }, { rvRoom, 4 }, { pBlend, 10 } } },
            { "Creature, Alien Screech", { { vlHp, 500 }, { vlHaunt, 30 }, { eqHg, 5 }, { eqPg, 3 }, { eqPf, 4500 }, { hsAmt, 70 }, { cpChar, 2 }, { brType, 4 }, { brDrive, 55 }, { slot6, mChoir }, { chVoices, 1 }, { chRate, 4 }, { chDepth, 70 }, { chMix, 50 }, { rvRoom, 3 }, { pBlend, 20 } } },
            { "Creature, Dragon Rumble", { { vlHp, 25 }, { eqLg, 3 }, { eqLf, 55 }, { eqBg, 0 }, { cpChar, 3 }, { cpRatio, 4 }, { brType, 2 }, { brDrive, 30 }, { unWeight, 35 }, { unTune, 45 }, { unPull, 30 }, { rvRoom, 2 }, { rvDecay, 3.5f }, { pBlend, 30 } } },

            // ---- Foley
            { "Foley, Cloth and Leather", { { vlHp, 80 }, { eqHg, 2.5f }, { eqPg, 1 }, { hsIn, 0 }, { cpChar, 1 }, { cpThr, -22 }, { cpRatio, 3 }, { cpAtt, 15 }, { brIn, 0 }, { unIn, 0 }, { rvIn, 0 } } },
            { "Foley, Metal Clank", { { vlHp, 150 }, { eqPg, 2.5f }, { hsAmt, 50 }, { slot3, mStrike }, { stAttack, 40 }, { stSustain, -30 }, { cpChar, 2 }, { cpThr, -16 }, { brType, 3 }, { brDrive, 30 }, { slot6, mAbsolve }, { abDepth, 45 }, { abFocus, 3 }, { rvRoom, 0 }, { pBlend, 12 } } },
            { "Foley, Heavy Boots", { { vlHp, 50 }, { eqBg, -2 }, { slot3, mStrike }, { stAttack, 30 }, { stSustain, -10 }, { cpChar, 2 }, { cpThr, -20 }, { cpRatio, 4 }, { brIn, 0 }, { unWeight, 30 }, { unTune, 65 }, { unRoom, 30 }, { rvRoom, 0 }, { pBlend, 8 } } },
            { "Foley, Doors and Handles", { { vlHp, 70 }, { eqLg, 1 }, { eqPg, 1.5f }, { hsIn, 0 }, { slot3, mStrike }, { stAttack, 25 }, { stSustain, 20 }, { cpChar, 1 }, { cpThr, -20 }, { brType, 2 }, { brDrive, 25 }, { unWeight, 15 }, { rvRoom, 1 }, { pBlend, 14 } } },
            { "Foley, Gravel and Grit", { { vlHp, 120 }, { eqHg, 2 }, { eqPg, 2 }, { hsIn, 0 }, { cpChar, 1 }, { cpThr, -24 }, { cpRatio, 3 }, { brIn, 0 }, { slot6, mVigil }, { vgThr, -46 }, { vgRange, 14 }, { vgRel, 80 }, { rvIn, 0 } } },
            { "Foley, Water Splash", { { vlHp, 150 }, { eqHg, 2.5f }, { hsAmt, 45 }, { cpChar, 0 }, { cpThr, -26 }, { cpRatio, 3 }, { brIn, 0 }, { unIn, 0 }, { rvRoom, 3 }, { rvDecay, 1.0f }, { pBlend, 12 } } },
            { "Foley, Glass and Shards", { { vlHp, 200 }, { eqHg, 3 }, { eqPg, 1.5f }, { hsAmt, 55 }, { slot3, mStrike }, { stAttack, 35 }, { stSustain, -20 }, { cpChar, 2 }, { cpThr, -14 }, { brType, 3 }, { brDrive, 25 }, { unIn, 0 }, { rvRoom, 0 }, { pBlend, 10 } } },
            { "Foley, Sword Draw", { { vlHp, 250 }, { eqHg, 3.5f }, { eqPg, 2 }, { eqPf, 5000 }, { hsAmt, 55 }, { cpChar, 2 }, { cpThr, -18 }, { brType, 3 }, { brDrive, 35 }, { slot6, mAbsolve }, { abDepth, 50 }, { abFocus, 3 }, { rvRoom, 0 }, { pBlend, 10 } } },

            // ---- Impact
            { "Impact, Heavy Slam", { { vlHp, 30 }, { eqLg, 4 }, { eqLf, 70 }, { slot3, mStrike }, { stAttack, 50 }, { stSustain, -20 }, { stAnvil, 30 }, { stTune, 90 }, { cpChar, 2 }, { cpThr, -14 }, { cpRatio, 6 }, { brType, 2 }, { brDrive, 45 }, { slot6, mUndertow }, { unWeight, 55 }, { unTune, 50 }, { slot5, mShear }, { srType, 0 }, { srInput, 3 }, { srCeil, -3 }, { rvRoom, 2 }, { pBlend, 25 }, { lmTarget, 0 } } },
            { "Impact, Explosion Close", { { vlHp, 25 }, { eqLg, 3 }, { eqPg, 1 }, { slot3, mShackle }, { shSqueeze, 60 }, { shSpeed, 2 }, { shRattle, 40 }, { cpChar, 3 }, { cpRatio, 4 }, { brType, 4 }, { brDrive, 50 }, { unWeight, 50 }, { unTune, 50 }, { rvRoom, 2 }, { rvDecay, 3 }, { pBlend, 30 }, { lmTarget, 0 } } },
            { "Impact, Distant Boom", { { vlHp, 30 }, { vlLp, 4500 }, { eqLg, 3 }, { hsIn, 0 }, { cpChar, 0 }, { brType, 0 }, { brDrive, 20 }, { slot5, mPilgrim }, { pgDistance, 60 }, { pgAir, 65 }, { unWeight, 40 }, { unTune, 50 }, { rvRoom, 2 }, { rvDecay, 4 }, { pBlend, 35 } } },
            { "Impact, Metal Ring Tamed", { { vlHp, 60 }, { eqPg, -1 }, { slot3, mAbsolve }, { abDepth, 70 }, { abSharp, 70 }, { abFocus, 0 }, { cpChar, 2 }, { cpThr, -16 }, { brType, 3 }, { brDrive, 25 }, { unWeight, 20 }, { rvRoom, 0 }, { pBlend, 10 } } },
            { "Impact, Wood Crack", { { vlHp, 100 }, { eqPg, 3 }, { eqPf, 2500 }, { eqBg, -1 }, { slot3, mStrike }, { stAttack, 55 }, { stSustain, -40 }, { stSpeed, 4 }, { cpChar, 2 }, { cpThr, -12 }, { cpRatio, 6 }, { brType, 4 }, { brDrive, 25 }, { rvRoom, 1 }, { pBlend, 12 } } },
            { "Impact, Glass Smash", { { vlHp, 300 }, { eqHg, 4 }, { hsAmt, 55 }, { slot3, mStrike }, { stAttack, 40 }, { stSustain, -25 }, { cpChar, 2 }, { slot5, mShear }, { srType, 3 }, { srInput, 5 }, { srCeil, -3 }, { srShatter, 45 }, { rvRoom, 3 }, { pBlend, 15 } } },
            { "Impact, Gunshot Tail", { { vlHp, 80 }, { eqLg, 2 }, { eqPg, 2 }, { slot3, mStrike }, { stAttack, 45 }, { stSustain, -15 }, { cpChar, 2 }, { cpThr, -12 }, { cpRatio, 8 }, { brType, 4 }, { brDrive, 35 }, { slot7, mEchoes }, { ecTime, 140 }, { ecFb, 25 }, { ecTone, -50 }, { ecWear, 10 }, { ecMix, 100 }, { pBlend, 18 } } },
            { "Impact, Cinematic Hit", { { vlHp, 25 }, { eqLg, 4 }, { eqLf, 60 }, { eqHg, 2 }, { slot3, mStrike }, { stAttack, 35 }, { stAnvil, 40 }, { stTune, 70 }, { cpChar, 3 }, { cpRatio, 4 }, { brType, 2 }, { brDrive, 50 }, { unWeight, 65 }, { unTune, 45 }, { rvRoom, 2 }, { rvSize, 90 }, { rvDecay, 5 }, { rvPre, 40 }, { pBlend, 40 }, { lmTarget, 0 } } },
            { "Impact, Whoosh Lift", { { vlHp, 200 }, { vlLp, 14000 }, { eqHg, 2 }, { hsIn, 0 }, { cpChar, 0 }, { cpThr, -26 }, { slot5, mWings }, { wgWidth, 150 }, { wgBass, 150 }, { wgFlap, 40 }, { unIn, 0 }, { rvRoom, 3 }, { pBlend, 15 } } },

            // ---- UI
            { "UI, Soft Taps", { { vlHp, 250 }, { vlLp, 9000 }, { eqHg, -1 }, { hsIn, 0 }, { cpChar, 0 }, { cpRatio, 2 }, { brType, 1 }, { brDrive, 20 }, { unIn, 0 }, { rvIn, 0 }, { lmTarget, 2 } } },
            { "UI, Bright Beeps", { { vlHp, 300 }, { eqHg, 4 }, { eqPg, 2 }, { hsAmt, 40 }, { cpChar, 1 }, { cpRatio, 3 }, { brIn, 0 }, { unIn, 0 }, { rvRoom, 3 }, { rvDecay, 0.6f }, { pBlend, 8 }, { lmTarget, 1 } } },
            { "UI, Retro Blips", { { vlHp, 200 }, { vlLp, 8000 }, { hsIn, 0 }, { slot5, mShear }, { srType, 1 }, { srInput, 7 }, { srCeil, -4 }, { slot6, mScroll }, { scDrive, 30 }, { scSpeed, 0 }, { scHiss, 10 }, { rvIn, 0 }, { lmTarget, 1 } } },
            { "UI, Notification Bell", { { vlHp, 400 }, { eqHg, 3 }, { hsAmt, 40 }, { cpChar, 1 }, { cpThr, -20 }, { brIn, 0 }, { unIn, 0 }, { rvRoom, 3 }, { rvDecay, 1.4f }, { rvPre, 10 }, { pBlend, 22 }, { lmTarget, 1 } } },
            { "UI, Whoosh Transition", { { vlHp, 250 }, { eqHg, 2 }, { hsIn, 0 }, { cpChar, 0 }, { cpThr, -24 }, { slot5, mWings }, { wgWidth, 160 }, { wgBass, 200 }, { wgFlap, 50 }, { wgRate, 0.5f }, { slot7, mEchoes }, { ecTime, 180 }, { ecFb, 30 }, { ecMix, 100 }, { pBlend, 15 } } },
            { "UI, Game Menu Warmth", { { vlHp, 150 }, { vlLp, 12000 }, { eqLg, 1 }, { hsAmt, 40 }, { cpChar, 0 }, { cpRatio, 2.5f }, { slot5, mScroll }, { scDrive, 25 }, { scSpeed, 1 }, { rvRoom, 0 }, { pBlend, 8 }, { lmTarget, 1 } } },

            // ---- Ambience
            { "Ambience, Forest", { { vlHp, 60 }, { vlLp, 14000 }, { eqHg, 1.5f }, { hsIn, 0 }, { cpChar, 0 }, { cpThr, -26 }, { cpRatio, 2 }, { brIn, 0 }, { unWeight, -30 }, { rvRoom, 5 }, { rvSize, 70 }, { rvDecay, 3 }, { pBlend, 30 }, { lmTarget, 3 } } },
            { "Ambience, City Rumble Tamed", { { vlHp, 90 }, { vlSlope, 2 }, { eqLg, -3 }, { eqLf, 150 }, { eqBg, -2 }, { hsIn, 0 }, { cpChar, 3 }, { cpRatio, 2 }, { slot5, mAbsolve }, { abDepth, 45 }, { abFocus, 1 }, { unWeight, -60 }, { unRoom, 40 }, { rvIn, 0 }, { lmTarget, 3 } } },
            { "Ambience, Cave Drip", { { vlHp, 120 }, { vlLp, 10000 }, { eqHg, 1 }, { hsIn, 0 }, { cpChar, 0 }, { brIn, 0 }, { unWeight, -20 }, { rvRoom, 4 }, { rvSize, 80 }, { rvDecay, 5 }, { rvPre, 25 }, { pBlend, 40 }, { lmTarget, 3 } } },
            { "Ambience, Wind Soften", { { vlHp, 70 }, { vlLp, 7000 }, { eqLg, -2 }, { hsIn, 0 }, { cpChar, 0 }, { cpThr, -28 }, { cpRatio, 2 }, { brIn, 0 }, { unWeight, -40 }, { unRoom, 25 }, { slot5, mWings }, { wgWidth, 140 }, { wgBass, 150 }, { wgFlap, 30 }, { rvIn, 0 }, { lmTarget, 3 } } },
            { "Ambience, Distant Crowd", { { vlHp, 150 }, { vlLp, 6000 }, { eqPg, -2 }, { hsIn, 0 }, { cpChar, 3 }, { cpRatio, 2 }, { brIn, 0 }, { slot5, mPilgrim }, { pgDistance, 50 }, { pgAir, 55 }, { pgWander, 30 }, { unWeight, -30 }, { rvRoom, 3 }, { rvDecay, 1.6f }, { pBlend, 20 }, { lmTarget, 3 } } },
            { "Ambience, Underwater", { { vlHp, 60 }, { vlLp, 1400 }, { vlSlope, 2 }, { eqLg, 2 }, { hsIn, 0 }, { cpChar, 0 }, { brIn, 0 }, { slot5, mChoir }, { chVoices, 2 }, { chRate, 0.2f }, { chDepth, 70 }, { chMix, 55 }, { unWeight, 20 }, { rvRoom, 2 }, { rvDecay, 3 }, { pBlend, 30 }, { lmTarget, 3 } } },
            { "Ambience, Haunted Hall", { { vlHp, 100 }, { vlHaunt, 50 }, { vlLp, 9000 }, { hsIn, 0 }, { cpChar, 0 }, { brIn, 0 }, { slot5, mPilgrim }, { pgDistance, 35 }, { pgWander, 50 }, { unWeight, -20 }, { rvRoom, 2 }, { rvSize, 85 }, { rvDecay, 6 }, { rvSeance, 55 }, { pBlend, 45 }, { lmTarget, 3 } } },
            { "Ambience, Room Tone Gated", { { vlHp, 80 }, { vlLp, 12000 }, { hsIn, 0 }, { cpChar, 3 }, { cpRatio, 2 }, { brIn, 0 }, { slot5, mVigil }, { vgThr, -58 }, { vgRange, 10 }, { vgRel, 400 }, { unWeight, -30 }, { rvIn, 0 }, { lmTarget, 3 } } },
            { "Ambience, Rain Window", { { vlHp, 120 }, { vlLp, 11000 }, { eqHg, 1 }, { hsIn, 0 }, { cpChar, 0 }, { brIn, 0 }, { slot5, mWings }, { wgWidth, 130 }, { wgBass, 180 }, { unWeight, -30 }, { rvRoom, 0 }, { rvDecay, 0.7f }, { pBlend, 20 }, { lmTarget, 3 } } },

            // ---- Music
            { "Music, Glue Mix Bus", { { vlHp, 25 }, { eqHg, 1 }, { eqLg, 0.5f }, { hsIn, 0 }, { slot4, mCovenant }, { cvThr, -14 }, { cvRatio, 0 }, { cvAttack, 3 }, { cvRelease, 4 }, { brType, 0 }, { brDrive, 20 }, { unWeight, -10 }, { rvIn, 0 }, { lmTarget, 0 } } },
            { "Music, Vintage Tape Bus", { { vlHp, 30 }, { slot2, mGilding }, { gdLowBoost, 3 }, { gdLowAtten, 2 }, { gdHighBoost, 3 }, { hsIn, 0 }, { slot4, mCovenant }, { cvThr, -14 }, { slot5, mScroll }, { scDrive, 40 }, { scWow, 15 }, { scFlutter, 12 }, { unWeight, 0 }, { rvIn, 0 }, { lmTarget, 0 } } },
            { "Music, Wide Pad", { { vlHp, 40 }, { eqHg, 2 }, { hsIn, 0 }, { cpChar, 0 }, { cpRatio, 2 }, { slot5, mChoir }, { chVoices, 2 }, { chRate, 0.3f }, { chDepth, 45 }, { chWidth, 100 }, { chMix, 45 }, { slot6, mWings }, { wgWidth, 140 }, { wgBass, 150 }, { rvRoom, 2 }, { rvDecay, 3 }, { pBlend, 30 } } },
            { "Music, Punchy Drums", { { vlHp, 30 }, { eqLg, 2 }, { eqPg, 2 }, { hsIn, 0 }, { slot3, mStrike }, { stAttack, 40 }, { stSustain, -10 }, { cpChar, 2 }, { cpThr, -16 }, { cpRatio, 4 }, { cpAtt, 15 }, { brType, 3 }, { brDrive, 30 }, { unWeight, 20 }, { unTune, 60 }, { rvRoom, 0 }, { pBlend, 8 }, { lmTarget, 0 } } },
            { "Music, Bass Weight", { { vlHp, 22 }, { vlLp, 8000 }, { eqLg, 2 }, { eqLf, 70 }, { eqBg, -1.5f }, { hsIn, 0 }, { cpChar, 1 }, { cpThr, -18 }, { cpRatio, 4 }, { brType, 2 }, { brDrive, 40 }, { unWeight, 40 }, { unTune, 55 }, { unRoom, 30 }, { rvIn, 0 }, { lmTarget, 0 } } },
            { "Music, Vocal Silk", { { vlHp, 80 }, { slot2, mGilding }, { gdLowBoost, 1 }, { gdHighBoost, 4 }, { gdHighFreq, 3 }, { gdHighAtten, 2 }, { hsAmt, 55 }, { slot4, mShackle }, { shSqueeze, 40 }, { shSpeed, 1 }, { brType, 1 }, { brDrive, 25 }, { brMix, 40 }, { rvRoom, 3 }, { rvDecay, 1.4f }, { pBlend, 18 } } },
            { "Music, Guitar Crunch", { { vlHp, 80 }, { vlLp, 9000 }, { eqPg, 2 }, { eqPf, 2000 }, { eqBg, -1 }, { hsIn, 0 }, { cpChar, 2 }, { cpThr, -20 }, { cpRatio, 4 }, { brType, 3 }, { brDrive, 55 }, { brMix, 70 }, { unIn, 0 }, { rvRoom, 0 }, { pBlend, 10 } } },
            { "Music, Lo-Fi Dust", { { vlHp, 120 }, { vlLp, 6500 }, { vlSlope, 1 }, { hsIn, 0 }, { cpChar, 0 }, { cpRatio, 3 }, { slot5, mScroll }, { scDrive, 45 }, { scWow, 45 }, { scFlutter, 35 }, { scHiss, 30 }, { scSpeed, 0 }, { scAge, 50 }, { unWeight, 0 }, { rvRoom, 0 }, { pBlend, 12 } } },
            { "Music, Dub Echo", { { vlHp, 60 }, { hsIn, 0 }, { cpChar, 1 }, { cpRatio, 3 }, { brType, 1 }, { brDrive, 25 }, { slot7, mEchoes }, { ecTime, 450 }, { ecFb, 60 }, { ecTone, -45 }, { ecWear, 55 }, { ecMix, 100 }, { rvIn, 0 }, { pBlend, 35 } } },
            { "Music, Piano Room", { { vlHp, 35 }, { eqHg, 1.5f }, { eqBg, -1 }, { hsIn, 0 }, { cpChar, 0 }, { cpThr, -22 }, { cpRatio, 2 }, { brType, 1 }, { brDrive, 15 }, { unWeight, -5 }, { rvRoom, 1 }, { rvSize, 65 }, { rvDecay, 1.9f }, { pBlend, 25 } } },
            { "Music, Mastering Light", { { vlHp, 20 }, { eqHg, 1 }, { eqLg, 0.5f }, { hsIn, 0 }, { slot4, mCovenant }, { cvThr, -10 }, { cvRatio, 0 }, { cvAttack, 4 }, { cvRelease, 3 }, { brIn, 0 }, { unIn, 0 }, { slot6, mWings }, { wgWidth, 110 }, { wgBass, 120 }, { rvIn, 0 }, { lmTarget, 0 }, { lmCeil, -1 } } },
            { "Music, Drum Room", { { vlHp, 35 }, { eqLg, 2 }, { hsIn, 0 }, { cpChar, 2 }, { cpThr, -20 }, { cpRatio, 8 }, { cpAtt, 3 }, { brType, 4 }, { brDrive, 35 }, { brMix, 40 }, { rvRoom, 0 }, { rvSize, 55 }, { rvDecay, 0.8f }, { pBlend, 35 } } },

            // ---- Master
            { "Master, Loud and Proud", { { vlHp, 22 }, { eqHg, 1 }, { hsIn, 0 }, { slot4, mCovenant }, { cvThr, -12 }, { cvRatio, 1 }, { slot5, mSeal }, { seGain, 5 }, { seCeil, -0.5f }, { seRel, 80 }, { seWax, 40 }, { unIn, 0 }, { rvIn, 0 }, { lmTarget, 0 }, { lmGain, 2 } } },
            { "Master, Gentle Glue", { { vlHp, 20 }, { hsIn, 0 }, { slot4, mCovenant }, { cvThr, -8 }, { cvRatio, 0 }, { cvAttack, 4 }, { cvRelease, 4 }, { brIn, 0 }, { unIn, 0 }, { rvIn, 0 }, { lmTarget, 1 }, { lmGain, 2 } } },
            { "Master, Streaming -14", { { vlHp, 20 }, { hsIn, 0 }, { cpChar, 3 }, { cpRatio, 1.5f }, { brIn, 0 }, { unIn, 0 }, { rvIn, 0 }, { lmTarget, 0 }, { lmGain, 6 }, { lmCeil, -1 }, { lmTp, 1 } } },
            { "Master, Film -23", { { vlHp, 25 }, { hsIn, 0 }, { cpChar, 0 }, { cpRatio, 1.5f }, { cpThr, -26 }, { brIn, 0 }, { unIn, 0 }, { rvIn, 0 }, { lmTarget, 3 }, { lmGain, 0 }, { lmCeil, -3 }, { lmLook, 3 } } },
            { "Master, Warm and Wide", { { vlHp, 22 }, { slot2, mGilding }, { gdLowBoost, 2 }, { gdHighBoost, 3 }, { hsIn, 0 }, { cpChar, 3 }, { cpRatio, 2 }, { slot5, mScroll }, { scDrive, 25 }, { scWow, 5 }, { scFlutter, 5 }, { slot6, mWings }, { wgWidth, 120 }, { wgBass, 140 }, { rvIn, 0 }, { lmTarget, 0 } } },
            { "Master, Clip and Limit", { { vlHp, 22 }, { hsIn, 0 }, { cpChar, 3 }, { cpRatio, 2 }, { slot5, mShear }, { srType, 2 }, { srInput, 5 }, { srCeil, -2 }, { unIn, 0 }, { rvIn, 0 }, { lmTarget, 0 }, { lmGain, 3 }, { lmIron, 30 } } },

            // ---- Fix
            { "Fix, Harsh Highs", { { vlLp, 14000 }, { eqHg, -3 }, { eqHf, 8000 }, { eqPg, -2 }, { hsAmt, 70 }, { slot5, mAbsolve }, { abDepth, 55 }, { abFocus, 3 }, { cpChar, 0 }, { unIn, 0 }, { rvIn, 0 } } },
            { "Fix, Muddy Mids", { { vlHp, 60 }, { eqBg, -4 }, { eqBf, 280 }, { eqPg, 1.5f }, { hsIn, 0 }, { slot5, mAbsolve }, { abDepth, 50 }, { abFocus, 2 }, { unWeight, -30 }, { unRoom, 55 }, { rvIn, 0 } } },
            { "Fix, Sibilant Voice", { { vlHp, 80 }, { eqHg, -2 }, { hsFreq, 7200 }, { hsAmt, 85 }, { hsMercy, 50 }, { cpChar, 0 }, { brIn, 0 }, { unIn, 0 }, { rvIn, 0 } } },
            { "Fix, Thin and Weak", { { vlHp, 35 }, { eqLg, 3 }, { eqLf, 110 }, { eqBg, 1.5f }, { eqBf, 200 }, { cpChar, 1 }, { brType, 1 }, { brDrive, 40 }, { brMix, 60 }, { unWeight, 55 }, { unTune, 90 }, { unRoom, 10 }, { rvIn, 0 } } },
            { "Fix, Boomy Room", { { vlHp, 80 }, { eqLg, -2 }, { eqLf, 100 }, { eqBg, -3.5f }, { eqBf, 200 }, { slot5, mAbsolve }, { abDepth, 50 }, { abFocus, 1 }, { cpChar, 3 }, { cpSchp, 1 }, { unWeight, -60 }, { unTune, 80 }, { unRoom, 50 }, { rvIn, 0 } } },
            { "Fix, Ringing Resonance", { { vlHp, 60 }, { hsIn, 0 }, { slot3, mAbsolve }, { abDepth, 80 }, { abSharp, 80 }, { abSpeed, 40 }, { abFocus, 0 }, { cpChar, 1 }, { brIn, 0 }, { rvIn, 0 } } },
            { "Fix, Dull and Lifeless", { { vlHp, 40 }, { eqHg, 4 }, { eqHf, 11000 }, { eqPg, 2.5f }, { hsIn, 0 }, { cpChar, 2 }, { cpRatio, 3 }, { brType, 3 }, { brDrive, 35 }, { brTone, 30 }, { brMix, 45 }, { rvIn, 0 } } },
            { "Fix, Too Wide", { { vlHp, 40 }, { hsIn, 0 }, { cpChar, 3 }, { cpRatio, 2 }, { brIn, 0 }, { slot5, mWings }, { wgWidth, 70 }, { wgBass, 250 }, { unIn, 0 }, { rvIn, 0 } } },
            { "Fix, Too Dynamic", { { vlHp, 70 }, { cpChar, 1 }, { cpThr, -26 }, { cpRatio, 5 }, { cpAtt, 6 }, { cpRel, 120 }, { cpMake, 2 }, { slot5, mShackle }, { shSqueeze, 55 }, { shSpeed, 1 }, { shStrain, 50 }, { unIn, 0 }, { rvIn, 0 } } },
            { "Fix, Over-Compressed", { { vlHp, 50 }, { hsIn, 0 }, { slot4, mStrike }, { stAttack, 50 }, { stSustain, -10 }, { brIn, 0 }, { unIn, 0 }, { rvIn, 0 }, { lmGain, 0 } } },
            { "Fix, Hum and Rumble", { { vlHp, 120 }, { vlSlope, 2 }, { eqLg, -4 }, { eqLf, 60 }, { hsIn, 0 }, { cpChar, 1 }, { brIn, 0 }, { unWeight, -50 }, { unTune, 50 }, { unRoom, 15 }, { rvIn, 0 } } },
            { "Fix, Nasal Honk", { { vlHp, 80 }, { eqPg, -3.5f }, { eqPf, 1200 }, { eqBg, -1 }, { eqHg, 1.5f }, { hsAmt, 45 }, { cpChar, 0 }, { brIn, 0 }, { unIn, 0 }, { rvIn, 0 } } },
            { "Fix, Noisy Gaps", { { vlHp, 90 }, { vlLp, 12000 }, { hsAmt, 55 }, { cpChar, 1 }, { cpThr, -22 }, { slot5, mVigil }, { vgThr, -50 }, { vgRange, 35 }, { vgRel, 200 }, { vgDarken, 30 }, { unIn, 0 }, { rvIn, 0 } } },

            // ---- Character
            { "Character, Vintage Console", { { vlHp, 40 }, { eqSwing, 50 }, { eqLg, 1.5f }, { eqHg, 2 }, { cpChar, 0 }, { cpThr, -20 }, { cpRatio, 3 }, { cpTremble, 15 }, { brType, 2 }, { brDrive, 35 }, { unIn, 0 }, { rvIn, 0 } } },
            { "Character, Tube Warmth", { { vlHp, 40 }, { eqLg, 1 }, { hsIn, 0 }, { cpChar, 0 }, { brType, 1 }, { brDrive, 45 }, { brMix, 70 }, { brTone, -15 }, { unWeight, 15 }, { rvIn, 0 } } },
            { "Character, Tape Saturation", { { vlHp, 30 }, { hsIn, 0 }, { cpChar, 3 }, { cpRatio, 2 }, { slot5, mScroll }, { scDrive, 55 }, { scWow, 18 }, { scFlutter, 15 }, { scBump, 60 }, { scSpeed, 1 }, { unIn, 0 }, { rvIn, 0 } } },
            { "Character, Transformer Thick", { { vlHp, 30 }, { eqLg, 2 }, { eqSwing, 60 }, { hsIn, 0 }, { cpChar, 1 }, { brType, 2 }, { brDrive, 55 }, { brMix, 65 }, { unWeight, 30 }, { unTune, 60 }, { rvIn, 0 }, { lmIron, 40 } } },
            { "Character, Lo-Fi Radio", { { vlHp, 350 }, { vlLp, 4200 }, { vlSlope, 2 }, { vlDrive, 50 }, { eqPg, 3 }, { eqPf, 2000 }, { hsIn, 0 }, { cpChar, 2 }, { cpRatio, 8 }, { brType, 5 }, { brDrive, 60 }, { slot6, mScroll }, { scDrive, 40 }, { scHiss, 40 }, { scSpeed, 0 }, { scAge, 60 }, { rvIn, 0 } } },
            { "Character, Broken Speaker", { { vlHp, 250 }, { vlLp, 5000 }, { vlDrive, 70 }, { eqPg, 4 }, { hsIn, 0 }, { cpChar, 2 }, { slot5, mShear }, { srType, 3 }, { srInput, 10 }, { srCeil, -6 }, { srShatter, 60 }, { unIn, 0 }, { rvIn, 0 } } },
            { "Character, Haunted Tape", { { vlHp, 100 }, { vlHaunt, 55 }, { hsIn, 0 }, { cpChar, 0 }, { slot5, mScroll }, { scDrive, 40 }, { scWow, 70 }, { scFlutter, 40 }, { scHiss, 25 }, { scSpeed, 0 }, { scAge, 70 }, { rvRoom, 4 }, { rvDecay, 3 }, { rvSeance, 50 }, { pBlend, 25 } } },
            { "Character, Vinyl Dust", { { vlHp, 60 }, { vlLp, 10000 }, { hsIn, 0 }, { cpChar, 0 }, { brIn, 0 }, { slot5, mScroll }, { scDrive, 20 }, { scWow, 25 }, { scBump, 70 }, { scHiss, 35 }, { scSpeed, 0 }, { scAge, 80 }, { unIn, 0 }, { rvIn, 0 } } },
            { "Character, Glass Shimmer", { { vlHp, 80 }, { eqHg, 4 }, { eqHf, 12000 }, { hsAmt, 40 }, { cpChar, 0 }, { slot5, mChoir }, { chVoices, 3 }, { chRate, 1.2f }, { chDepth, 25 }, { chWidth, 100 }, { chAge, 10 }, { chMix, 35 }, { slot6, mGilding }, { gdHighBoost, 5 }, { gdHighFreq, 6 }, { rvRoom, 3 }, { pBlend, 20 } } },
            { "Character, Dark Weight", { { vlHp, 30 }, { vlLp, 8000 }, { eqHg, -2 }, { eqLg, 2.5f }, { hsIn, 0 }, { cpChar, 3 }, { cpRatio, 3 }, { brType, 2 }, { brDrive, 45 }, { brTone, -40 }, { unWeight, 45 }, { unTune, 55 }, { rvRoom, 4 }, { pBlend, 15 } } },
            { "Character, Warm Opto Smooth", { { vlHp, 50 }, { eqLg, 1 }, { eqHg, 0.5f }, { hsAmt, 40 }, { cpChar, 0 }, { cpThr, -24 }, { cpRatio, 3.5f }, { cpAtt, 15 }, { cpRel, 250 }, { brType, 1 }, { brDrive, 20 }, { unIn, 0 }, { rvIn, 0 } } },

            // ---- Space
            { "Space, Small Room", { { hsIn, 0 }, { brIn, 0 }, { unIn, 0 }, { cpChar, 1 }, { cpRatio, 2 }, { rvRoom, 0 }, { rvSize, 30 }, { rvDecay, 0.5f }, { rvPre, 5 }, { pBlend, 25 } } },
            { "Space, Chapel", { { hsIn, 0 }, { brIn, 0 }, { unIn, 0 }, { cpChar, 0 }, { cpRatio, 2 }, { rvRoom, 1 }, { rvSize, 65 }, { rvDecay, 2.4f }, { rvPre, 25 }, { pBlend, 30 } } },
            { "Space, Cathedral", { { hsIn, 0 }, { brIn, 0 }, { unIn, 0 }, { cpChar, 0 }, { cpRatio, 2 }, { rvRoom, 2 }, { rvSize, 90 }, { rvDecay, 6 }, { rvPre, 40 }, { pBlend, 40 } } },
            { "Space, Stone Crypt", { { vlHp, 80 }, { hsIn, 0 }, { brIn, 0 }, { unIn, 0 }, { cpChar, 0 }, { rvRoom, 4 }, { rvSize, 75 }, { rvDecay, 4.5f }, { rvPre, 20 }, { pBlend, 42 } } },
            { "Space, Bright Plate", { { hsIn, 0 }, { brIn, 0 }, { unIn, 0 }, { cpChar, 1 }, { rvRoom, 3 }, { rvSize, 55 }, { rvDecay, 1.9f }, { rvPre, 10 }, { pBlend, 28 } } },
            { "Space, Forest Clearing", { { vlHp, 70 }, { hsIn, 0 }, { brIn, 0 }, { unIn, 0 }, { cpChar, 0 }, { rvRoom, 5 }, { rvSize, 70 }, { rvDecay, 2.6f }, { rvPre, 35 }, { pBlend, 32 } } },
            { "Space, Slapback Tape", { { hsIn, 0 }, { brIn, 0 }, { unIn, 0 }, { cpChar, 1 }, { slot7, mEchoes }, { ecTime, 110 }, { ecFb, 15 }, { ecTone, -25 }, { ecWear, 35 }, { ecMix, 100 }, { pBlend, 25 } } },
            { "Space, Dub Chamber", { { vlHp, 60 }, { hsIn, 0 }, { brType, 1 }, { brDrive, 25 }, { unIn, 0 }, { slot7, mEchoes }, { ecTime, 380 }, { ecFb, 55 }, { ecTone, -40 }, { ecWear, 55 }, { ecScatter, 30 }, { ecMix, 100 }, { pBlend, 40 } } },
            { "Space, Far Away", { { vlHp, 120 }, { vlLp, 7000 }, { hsIn, 0 }, { brIn, 0 }, { unIn, 0 }, { slot5, mPilgrim }, { pgDistance, 70 }, { pgAir, 65 }, { rvRoom, 1 }, { rvSize, 70 }, { rvDecay, 2.2f }, { pBlend, 30 } } },
            { "Space, Seance", { { vlHp, 120 }, { vlHaunt, 60 }, { hsIn, 0 }, { brIn, 0 }, { unIn, 0 }, { cpChar, 0 }, { rvRoom, 4 }, { rvSize, 85 }, { rvDecay, 7 }, { rvSeance, 75 }, { rvPre, 30 }, { pBlend, 50 } } },
            { "Space, Frozen Hall", { { hsIn, 0 }, { brIn, 0 }, { unIn, 0 }, { rvRoom, 2 }, { rvSize, 80 }, { rvDecay, 8 }, { rvFreeze, 1 }, { rvPre, 30 }, { pBlend, 35 } } },
            { "Space, Ducked Hall", { { vlHp, 80 }, { hsAmt, 50 }, { brIn, 0 }, { unIn, 0 }, { cpChar, 1 }, { rvRoom, 1 }, { rvSize, 70 }, { rvDecay, 2.6f }, { rvDuck, 1 }, { pBlend, 40 } } },
            // 0.10: one card alone in the rack, pushed so you hear what it does, with a clean Measure (Gain 0) last as the safety (Kristoff: to show each card by itself)
            { "Showcase, Veil", { { slot1, mVeil }, { slot2, mEmpty }, { slot3, mEmpty }, { slot4, mEmpty }, { slot5, mEmpty }, { slot6, mEmpty }, { slot7, mEmpty }, { slot8, mMeasure }, { lmGain, 6 }, { vlHp, 180 }, { vlLp, 4500 }, { vlSlope, 2 }, { vlDrive, 70 }, { vlHaunt, 70 } } },
            { "Showcase, Litany", { { slot1, mLitany }, { slot2, mEmpty }, { slot3, mEmpty }, { slot4, mEmpty }, { slot5, mEmpty }, { slot6, mEmpty }, { slot7, mEmpty }, { slot8, mMeasure }, { lmGain, 0 }, { eqHg, 6 }, { eqHf, 9000 }, { eqPg, 5 }, { eqPf, 2800 }, { eqBg, -5 }, { eqBf, 300 }, { eqLg, 6 }, { eqLf, 80 }, { eqSwing, 70 } } },
            { "Showcase, Hush", { { slot1, mHush }, { slot2, mEmpty }, { slot3, mEmpty }, { slot4, mEmpty }, { slot5, mEmpty }, { slot6, mEmpty }, { slot7, mEmpty }, { slot8, mMeasure }, { lmGain, 0 }, { hsFreq, 6500 }, { hsAmt, 85 }, { hsMercy, 40 } } },
            { "Showcase, Binding", { { slot1, mBinding }, { slot2, mEmpty }, { slot3, mEmpty }, { slot4, mEmpty }, { slot5, mEmpty }, { slot6, mEmpty }, { slot7, mEmpty }, { slot8, mMeasure }, { lmGain, 0 }, { cpChar, 2 }, { cpThr, -32 }, { cpRatio, 8 }, { cpAtt, 2 }, { cpRel, 80 }, { cpTremble, 60 }, { cpMake, 3 } } },
            { "Showcase, Brand", { { slot1, mBrand }, { slot2, mEmpty }, { slot3, mEmpty }, { slot4, mEmpty }, { slot5, mEmpty }, { slot6, mEmpty }, { slot7, mEmpty }, { slot8, mMeasure }, { lmGain, 0 }, { brType, 1 }, { brDrive, 90 }, { brTone, 20 }, { brMix, 100 }, { brHunger, 60 } } },
            { "Showcase, Undertow", { { slot1, mUndertow }, { slot2, mEmpty }, { slot3, mEmpty }, { slot4, mEmpty }, { slot5, mEmpty }, { slot6, mEmpty }, { slot7, mEmpty }, { slot8, mMeasure }, { lmGain, 0 }, { unWeight, 40 }, { unTune, 60 }, { unRoom, 60 }, { unPull, 45 } } },
            { "Showcase, Apse", { { slot1, mEmpty }, { slot2, mEmpty }, { slot3, mEmpty }, { slot4, mEmpty }, { slot5, mEmpty }, { slot6, mEmpty }, { slot7, mApse }, { slot8, mMeasure }, { lmGain, 0 }, { rvRoom, 2 }, { rvSize, 85 }, { rvDecay, 4.5f }, { rvPre, 30 }, { rvSeance, 60 }, { pBlend, 55 } } },
            { "Showcase, Measure", { { slot1, mMeasure }, { slot2, mEmpty }, { slot3, mEmpty }, { slot4, mEmpty }, { slot5, mEmpty }, { slot6, mEmpty }, { slot7, mEmpty }, { slot8, mEmpty }, { lmGain, 12 }, { lmCeil, -1 }, { lmIron, 70 } } },
            { "Showcase, Vigil", { { slot1, mVigil }, { slot2, mEmpty }, { slot3, mEmpty }, { slot4, mEmpty }, { slot5, mEmpty }, { slot6, mEmpty }, { slot7, mEmpty }, { slot8, mMeasure }, { lmGain, 0 }, { vgThr, -22 }, { vgRange, 70 }, { vgRel, 60 }, { vgDarken, 80 } } },
            { "Showcase, Seal", { { slot1, mSeal }, { slot2, mEmpty }, { slot3, mEmpty }, { slot4, mEmpty }, { slot5, mEmpty }, { slot6, mEmpty }, { slot7, mEmpty }, { slot8, mMeasure }, { lmGain, 0 }, { seGain, 12 }, { seCeil, -1 }, { seRel, 80 }, { seWax, 80 } } },
            { "Showcase, Strike", { { slot1, mStrike }, { slot2, mEmpty }, { slot3, mEmpty }, { slot4, mEmpty }, { slot5, mEmpty }, { slot6, mEmpty }, { slot7, mEmpty }, { slot8, mMeasure }, { lmGain, 0 }, { stAttack, 80 }, { stSustain, -60 }, { stSpeed, 12 }, { stAnvil, 50 }, { stTune, 330 } } },
            { "Showcase, Choir", { { slot1, mChoir }, { slot2, mEmpty }, { slot3, mEmpty }, { slot4, mEmpty }, { slot5, mEmpty }, { slot6, mEmpty }, { slot7, mEmpty }, { slot8, mMeasure }, { lmGain, 0 }, { chVoices, 3 }, { chRate, 0.8f }, { chDepth, 90 }, { chWidth, 100 }, { chAge, 60 }, { chMix, 70 } } },
            { "Showcase, Echoes", { { slot1, mEchoes }, { slot2, mEmpty }, { slot3, mEmpty }, { slot4, mEmpty }, { slot5, mEmpty }, { slot6, mEmpty }, { slot7, mEmpty }, { slot8, mMeasure }, { lmGain, 0 }, { ecTime, 380 }, { ecFb, 55 }, { ecTone, -30 }, { ecWear, 60 }, { ecScatter, 40 }, { ecPing, 1 }, { ecMix, 40 } } },
            { "Showcase, Gilding", { { slot1, mGilding }, { slot2, mEmpty }, { slot3, mEmpty }, { slot4, mEmpty }, { slot5, mEmpty }, { slot6, mEmpty }, { slot7, mEmpty }, { slot8, mMeasure }, { lmGain, 0 }, { gdLowBoost, 7 }, { gdLowAtten, 4 }, { gdLowFreq, 2 }, { gdHighBoost, 6 }, { gdHighFreq, 4 }, { gdHighAtten, 2 } } },
            { "Showcase, Shackle", { { slot1, mShackle }, { slot2, mEmpty }, { slot3, mEmpty }, { slot4, mEmpty }, { slot5, mEmpty }, { slot6, mEmpty }, { slot7, mEmpty }, { slot8, mMeasure }, { lmGain, 3 }, { shSqueeze, 75 }, { shSpeed, 1 }, { shStrain, 70 }, { shRattle, 50 }, { shMix, 100 } } },
            { "Showcase, Covenant", { { slot1, mCovenant }, { slot2, mEmpty }, { slot3, mEmpty }, { slot4, mEmpty }, { slot5, mEmpty }, { slot6, mEmpty }, { slot7, mEmpty }, { slot8, mMeasure }, { lmGain, 4 }, { cvThr, -24 }, { cvRatio, 2 }, { cvAttack, 1 }, { cvRelease, 4 }, { cvMix, 100 }, { cvOath, 1 } } },
            { "Showcase, Scroll", { { slot1, mScroll }, { slot2, mEmpty }, { slot3, mEmpty }, { slot4, mEmpty }, { slot5, mEmpty }, { slot6, mEmpty }, { slot7, mEmpty }, { slot8, mMeasure }, { lmGain, 0 }, { scDrive, 75 }, { scWow, 50 }, { scFlutter, 45 }, { scBump, 70 }, { scHiss, 30 }, { scSpeed, 0 }, { scAge, 40 } } },
            { "Showcase, Shear", { { slot1, mShear }, { slot2, mEmpty }, { slot3, mEmpty }, { slot4, mEmpty }, { slot5, mEmpty }, { slot6, mEmpty }, { slot7, mEmpty }, { slot8, mMeasure }, { lmGain, 0 }, { srType, 1 }, { srInput, 12 }, { srCeil, -3 }, { srShatter, 50 } } },
            { "Showcase, Wings", { { slot1, mWings }, { slot2, mEmpty }, { slot3, mEmpty }, { slot4, mEmpty }, { slot5, mEmpty }, { slot6, mEmpty }, { slot7, mEmpty }, { slot8, mMeasure }, { lmGain, 0 }, { wgWidth, 200 }, { wgBass, 150 }, { wgFlap, 80 }, { wgRate, 0.25f } } },
            { "Showcase, Absolve", { { slot1, mAbsolve }, { slot2, mEmpty }, { slot3, mEmpty }, { slot4, mEmpty }, { slot5, mEmpty }, { slot6, mEmpty }, { slot7, mEmpty }, { slot8, mMeasure }, { lmGain, 0 }, { abDepth, 90 }, { abFocus, 0 }, { abSpeed, 60 }, { abSharp, 70 } } },
            { "Showcase, Pilgrim", { { slot1, mPilgrim }, { slot2, mEmpty }, { slot3, mEmpty }, { slot4, mEmpty }, { slot5, mEmpty }, { slot6, mEmpty }, { slot7, mEmpty }, { slot8, mMeasure }, { lmGain, 3 }, { pgDistance, 40 }, { pgAir, 70 }, { pgWander, 45 }, { pgSide, -30 } } },
            { "Showcase, Flagellant", { { slot1, mFlagellant }, { slot2, mEmpty }, { slot3, mEmpty }, { slot4, mEmpty }, { slot5, mEmpty }, { slot6, mEmpty }, { slot7, mEmpty }, { slot8, mMeasure }, { lmGain, 0 }, { flVow, -30 }, { flPenance, 8 }, { flOmen, 3 }, { flAbsolution, 250 }, { flTithe, 17 }, { flVoice, 1 }, { flSacrifice, 1 } } },

            // ---- Peasant (0.12): gritty, earthy chains for folk-metal and medieval-story sound; built from the existing cards, nothing new
            { "Peasant, Scroll Reader", { { vlHp, 100 }, { vlLp, 9000 }, { eqLg, 1 }, { eqBg, 1.5f }, { eqBf, 250 }, { eqPg, 2.5f }, { hsAmt, 50 }, { cpChar, 0 }, { cpThr, -24 }, { cpRatio, 3 }, { brType, 0 }, { brDrive, 30 }, { slot6, mScroll }, { scDrive, 40 }, { scWow, 30 }, { scFlutter, 25 }, { scHiss, 20 }, { scSpeed, 0 }, { scAge, 40 }, { rvRoom, 0 }, { rvDecay, 1.4f }, { pBlend, 20 }, { gAge, 2 } } },
            { "Peasant, Mud Mage Voice", { { vlHp, 60 }, { eqLg, 2 }, { eqBg, 4 }, { eqBf, 320 }, { eqPg, -1 }, { hsAmt, 55 }, { cpChar, 3 }, { cpRatio, 4 }, { brType, 1 }, { brDrive, 55 }, { brHunger, 30 }, { slot6, mChoir }, { chVoices, 1 }, { chRate, 0.3f }, { chDepth, 50 }, { chAge, 70 }, { chMix, 35 }, { rvRoom, 4 }, { rvDecay, 2 }, { pBlend, 25 }, { gAge, 3 } } },
            { "Peasant, Pit Drums", { { vlHp, 40 }, { eqLg, 3 }, { eqLf, 70 }, { eqBg, -3 }, { eqBf, 400 }, { eqPg, 3 }, { eqPf, 4000 }, { slot3, mStrike }, { stAttack, 50 }, { stSustain, -20 }, { cpChar, 2 }, { cpRatio, 6 }, { cpAtt, 20 }, { brType, 2 }, { brDrive, 55 }, { unWeight, 25 }, { unTune, 55 }, { unRoom, 40 }, { rvRoom, 0 }, { rvDecay, 0.5f }, { pBlend, 12 }, { lmTarget, 0 } } },
            { "Peasant, Siege-Proof Hovel", { { vlHp, 80 }, { brType, 0 }, { brDrive, 20 }, { slot3, mPilgrim }, { pgDistance, 20 }, { pgAir, 30 }, { rvRoom, 4 }, { rvSize, 25 }, { rvDecay, 0.9f }, { rvPre, 5 }, { pBlend, 45 }, { gAge, 2 } } },
            { "Peasant, Dungeon Song", { { vlHp, 120 }, { slot3, mEchoes }, { ecTime, 480 }, { ecFb, 45 }, { ecTone, -60 }, { ecWear, 50 }, { ecMix, 35 }, { brType, 5 }, { brDrive, 35 }, { rvRoom, 4 }, { rvSize, 70 }, { rvDecay, 4 }, { rvPre, 30 }, { rvSeance, 30 }, { pBlend, 40 }, { gAge, 3 } } },
            { "Peasant, Blight Bus", { { vlHp, 30 }, { eqLg, 1.5f }, { slot3, mShear }, { srType, 2 }, { srInput, 4 }, { srCeil, -2 }, { srShatter, 15 }, { slot4, mCovenant }, { cvThr, -14 }, { cvRatio, 2 }, { cvAttack, 2 }, { cvRelease, 4 }, { brType, 5 }, { brDrive, 40 }, { brHunger, 30 }, { unWeight, 20 }, { unTune, 50 }, { rvIn, 0 }, { lmTarget, 0 }, { gAge, 2 } } },
            { "Peasant, Heretic Shout", { { vlHp, 150 }, { eqPg, 4 }, { eqPf, 2200 }, { eqHg, -1 }, { hsAmt, 70 }, { cpChar, 2 }, { cpThr, -22 }, { cpRatio, 8 }, { brType, 3 }, { brDrive, 60 }, { slot6, mChoir }, { chVoices, 2 }, { chRate, 0.4f }, { chDepth, 40 }, { chWidth, 80 }, { chAge, 50 }, { chMix, 45 }, { rvRoom, 4 }, { rvDecay, 1.8f }, { pBlend, 22 }, { gAge, 2 } } },
            { "Peasant, Wickermech Guitar", { { vlHp, 90 }, { vlLp, 9000 }, { eqLg, 2 }, { eqLf, 100 }, { eqBg, -4 }, { eqBf, 350 }, { eqPg, 3 }, { eqPf, 2800 }, { slot3, mVigil }, { vgThr, -45 }, { vgRange, 30 }, { vgRel, 80 }, { vgKey, 150 }, { cpChar, 2 }, { cpRatio, 3 }, { brType, 4 }, { brDrive, 45 }, { brMix, 60 }, { slot6, mAbsolve }, { abDepth, 55 }, { abFocus, 2 }, { abSpeed, 40 }, { abSharp, 60 }, { rvRoom, 0 }, { pBlend, 8 } } },
            { "Peasant, Village Fair Bus", { { vlHp, 40 }, { eqHg, 2.5f }, { eqBg, -1 }, { cpChar, 3 }, { cpRatio, 2 }, { cpThr, -14 }, { brType, 0 }, { brDrive, 25 }, { slot6, mWings }, { wgWidth, 130 }, { wgBass, 120 }, { wgFlap, 15 }, { rvRoom, 1 }, { rvDecay, 1.1f }, { pBlend, 15 }, { lmTarget, 1 } } },
            { "Peasant, Goat Return Vocal", { { vlHp, 80 }, { eqLg, 2 }, { eqPg, 3 }, { hsAmt, 60 }, { cpChar, 2 }, { cpRatio, 6 }, { brType, 5 }, { brDrive, 50 }, { slot6, mChoir }, { chVoices, 3 }, { chRate, 0.15f }, { chDepth, 60 }, { chWidth, 90 }, { chAge, 60 }, { chMix, 45 }, { slot7, mEchoes }, { ecTime, 340 }, { ecFb, 40 }, { ecTone, -50 }, { ecWear, 40 }, { ecPing, 1 }, { ecMix, 100 }, { pBlend, 18 }, { gAge, 2 } } },
        };
        for (auto& q : p) keepOldDefaults (q.values);
        return p;
        }();
        return p;
    }

    // ---- Module presets: each card has its own. A preset sets only that card's controls (the others stay), after putting every one of
    // the card's controls back to its default; the card's In switch is left alone. Your own are files, kept by the window.
    struct ModPreset { const char* name; std::vector<std::pair<int, float>> values; };

    struct ModRange { int first, last, twist; };   // a card's controls run from first to last, with a twist outside the run (-1: none)
    inline ModRange moduleRange (int m)
    {
        switch (m)
        {
            case mVeil:      return { vlIn, vlDrive, vlHaunt };
            case mLitany:    return { eqIn, eqShape, eqSwing };
            case mHush:      return { hsIn, hsListen, hsMercy };
            case mBinding:   return { cpIn, cpSchp, cpTremble };
            case mBrand:     return { brIn, brAuto, brHunger };
            case mUndertow:  return { unIn, unRoom, unPull };
            case mApse:      return { rvIn, rvFreeze, rvSeance };
            case mMeasure:   return { lmIn, lmTp, lmIron };
            case mVigil:     return { vgIn, vgKey, -1 };
            case mSeal:      return { seIn, seWax, -1 };
            case mStrike:    return { stIn, stTune, -1 };
            case mChoir:     return { chIn, chMix, -1 };
            case mEchoes:    return { ecIn, ecMix, -1 };
            case mGilding:   return { gdIn, gdHighAtten, -1 };
            case mShackle:   return { shIn, shMix, -1 };
            case mCovenant:  return { cvIn, cvOath, -1 };
            case mScroll:    return { scIn, scAge, -1 };
            case mShear:     return { srIn, srShatter, -1 };
            case mWings:     return { wgIn, wgMono, -1 };
            case mAbsolve:   return { abIn, abSharp, -1 };
            case mPilgrim:   return { pgIn, pgSide, -1 };
            case mFlagellant: return { flIn, flSacrifice, -1 };   // (Confession is a button, not a setting)
            default:         return { -1, -2, -1 };
        }
    }
    // the controls a module preset sets (not the In switch)
    inline std::vector<int> moduleParams (int m)
    {
        std::vector<int> v;
        const auto r = moduleRange (m);
        for (int i = r.first + 1; i <= r.last; ++i) v.push_back (i);
        if (r.twist >= 0) v.push_back (r.twist);
        return v;
    }

    inline const std::vector<ModPreset>& modulePresets (int m)
    {
        static const std::vector<std::vector<ModPreset>> all = []
        {
            std::vector<std::vector<ModPreset>> a ((size_t) kNumModules);
            a[mVeil] = {
                { "Rumble Cut", { { vlHp, 60 }, { vlLp, 20000 } } },
                { "Voice Band", { { vlHp, 100 }, { vlLp, 12000 } } },
                { "Steep Low Cut", { { vlHp, 120 }, { vlSlope, 2 } } },
                { "Air Roll-off", { { vlLp, 9000 }, { vlSlope, 0 } } },
                { "Warm Veil", { { vlHp, 40 }, { vlLp, 11000 }, { vlDrive, 30 }, { vlHaunt, 20 } } },
                { "Telephone", { { vlHp, 400 }, { vlLp, 3400 }, { vlSlope, 2 }, { vlDrive, 35 } } },
                { "Lo-Fi Box", { { vlHp, 250 }, { vlLp, 5000 }, { vlSlope, 2 }, { vlDrive, 55 } } },
                { "Haunted Veil", { { vlHp, 150 }, { vlLp, 7000 }, { vlHaunt, 80 } } },
            };
            a[mLitany] = {
                { "Voice Presence", { { eqPg, 3.5f }, { eqPf, 3000 }, { eqBg, -2 }, { eqBf, 250 }, { eqHg, 1.5f } } },
                { "Air and Sparkle", { { eqHg, 4 }, { eqHf, 12000 }, { eqPg, 1 }, { eqBg, 0 } } },
                { "Low End Cut", { { eqLg, -4 }, { eqLf, 120 }, { eqBg, -2 }, { eqBf, 260 } } },
                { "Warm Lows", { { eqLg, 3 }, { eqLf, 90 }, { eqBg, 1 }, { eqBf, 200 }, { eqHg, 0 } } },
                { "Scoop", { { eqLg, 2 }, { eqBg, -4 }, { eqBf, 400 }, { eqShape, 0 }, { eqPg, -1 }, { eqPf, 2000 }, { eqHg, 3 } } },
                { "De-Box", { { eqBg, -4 }, { eqBf, 320 }, { eqShape, 0 }, { eqPg, 1 } } },
                { "Smile", { { eqLg, 3 }, { eqHg, 3 }, { eqPg, -2 }, { eqBg, -1 } } },
                { "Telephone Band", { { eqLg, -12 }, { eqLf, 300 }, { eqHg, -8 }, { eqPg, 5 }, { eqPf, 1800 } } },
            };
            a[mHush] = {
                { "Gentle", { { hsFreq, 7000 }, { hsAmt, 30 } } },
                { "Standard", { { hsAmt, 45 } } },
                { "Strong", { { hsAmt, 75 } } },
                { "Female Voice", { { hsFreq, 8000 }, { hsAmt, 55 } } },
                { "Male Voice", { { hsFreq, 5800 }, { hsAmt, 50 } } },
                { "Soft S, Keep Air", { { hsAmt, 60 }, { hsMercy, 70 } } },
                { "Narrator", { { hsFreq, 6500 }, { hsAmt, 55 }, { hsMercy, 30 } } },
                { "Harsh Cymbals", { { hsFreq, 9500 }, { hsAmt, 60 } } },
            };
            a[mBinding] = {
                { "Opto Leveller", { { cpChar, 0 }, { cpThr, -24 }, { cpRatio, 3 }, { cpAtt, 12 }, { cpRel, 200 } } },
                { "Vocal VCA", { { cpChar, 1 }, { cpThr, -20 }, { cpRatio, 4 }, { cpAtt, 8 }, { cpRel, 90 } } },
                { "FET Punch", { { cpChar, 2 }, { cpThr, -16 }, { cpRatio, 6 }, { cpAtt, 3 }, { cpRel, 60 } } },
                { "Glue", { { cpChar, 3 }, { cpThr, -14 }, { cpRatio, 2 }, { cpAtt, 20 }, { cpRel, 150 }, { cpSchp, 1 } } },
                { "Peak Catch", { { cpChar, 1 }, { cpThr, -10 }, { cpRatio, 10 }, { cpAtt, 0.5f }, { cpRel, 50 } } },
                { "Gentle Touch", { { cpChar, 0 }, { cpThr, -28 }, { cpRatio, 2 }, { cpAtt, 15 }, { cpRel, 250 } } },
                { "Drum Smash", { { cpChar, 2 }, { cpThr, -24 }, { cpRatio, 10 }, { cpAtt, 1 }, { cpRel, 120 } } },
                { "Trembling Nerves", { { cpChar, 0 }, { cpThr, -22 }, { cpRatio, 4 }, { cpTremble, 70 } } },
            };
            a[mBrand] = {
                { "Tape Warmth", { { brType, 0 }, { brDrive, 30 }, { brMix, 50 } } },
                { "Tube Glow", { { brType, 1 }, { brDrive, 35 }, { brTone, -10 }, { brMix, 55 } } },
                { "Iron Weight", { { brType, 2 }, { brDrive, 45 }, { brTone, -20 }, { brMix, 60 } } },
                { "Diode Bite", { { brType, 3 }, { brDrive, 50 }, { brTone, 15 } } },
                { "Fold Fire", { { brType, 4 }, { brDrive, 55 }, { brMix, 40 } } },
                { "Rust Crackle", { { brType, 5 }, { brDrive, 50 }, { brMix, 45 }, { brHunger, 30 } } },
                { "Parallel Crunch", { { brType, 3 }, { brDrive, 70 }, { brMix, 25 } } },
                { "Hungry Tube", { { brType, 1 }, { brDrive, 40 }, { brHunger, 70 } } },
            };
            a[mUndertow] = {
                { "Tighten Lows", { { unWeight, -50 }, { unTune, 70 }, { unRoom, 35 } } },
                { "Fix Boom", { { unWeight, -75 }, { unTune, 60 }, { unRoom, 50 } } },
                { "Add Weight", { { unWeight, 45 }, { unTune, 60 }, { unRoom, 20 } } },
                { "Small Speaker Bass", { { unWeight, 60 }, { unTune, 90 }, { unRoom, 10 } } },
                { "Sub Thump", { { unWeight, 70 }, { unTune, 45 }, { unRoom, 30 } } },
                { "Make Room", { { unWeight, 0 }, { unTune, 120 }, { unRoom, 70 } } },
                { "Door Shudder", { { unWeight, 30 }, { unTune, 55 }, { unPull, 70 } } },
            };
            a[mApse] = {
                { "Small Booth", { { rvRoom, 0 }, { rvSize, 20 }, { rvDecay, 0.4f }, { rvPre, 5 } } },
                { "Studio Chamber", { { rvRoom, 0 }, { rvSize, 45 }, { rvDecay, 0.9f }, { rvPre, 10 } } },
                { "Small Hall", { { rvRoom, 1 }, { rvSize, 50 }, { rvDecay, 1.4f } } },
                { "Cathedral", { { rvRoom, 2 }, { rvSize, 85 }, { rvDecay, 5 }, { rvPre, 30 } } },
                { "Bright Plate", { { rvRoom, 3 }, { rvSize, 50 }, { rvDecay, 1.8f } } },
                { "Stone Crypt", { { rvRoom, 4 }, { rvSize, 70 }, { rvDecay, 4 }, { rvPre, 20 } } },
                { "Forest", { { rvRoom, 5 }, { rvSize, 60 }, { rvDecay, 2 } } },
                { "Ducked Hall", { { rvRoom, 1 }, { rvSize, 60 }, { rvDecay, 2.2f }, { rvDuck, 1 } } },
                { "Frozen Hall", { { rvRoom, 2 }, { rvSize, 80 }, { rvDecay, 8 }, { rvFreeze, 1 } } },
                { "Seance", { { rvRoom, 4 }, { rvSize, 80 }, { rvDecay, 6 }, { rvSeance, 70 } } },
            };
            a[mMeasure] = {
                { "Streaming -14", { { lmTarget, 0 }, { lmGain, 6 }, { lmCeil, -1 } } },
                { "Game -16", { { lmTarget, 1 }, { lmGain, 5 }, { lmCeil, -1 } } },
                { "Dialogue -23", { { lmTarget, 3 }, { lmGain, 2 }, { lmCeil, -3 } } },
                { "Loud Master", { { lmTarget, 0 }, { lmGain, 10 }, { lmCeil, -0.5f }, { lmRel, 40 }, { lmIron, 20 } } },
                { "Gentle Safety", { { lmGain, 2 }, { lmCeil, -1 }, { lmLook, 3 }, { lmRel, 120 } } },
                { "Transparent", { { lmGain, 0 }, { lmLook, 5 }, { lmRel, 200 } } },
                { "Iron Limiter", { { lmGain, 4 }, { lmIron, 60 } } },
            };
            a[mVigil] = {
                { "Light Gate", { { vgThr, -55 }, { vgRange, 18 }, { vgRel, 150 } } },
                { "Dialogue Gate", { { vgThr, -48 }, { vgRange, 25 }, { vgRel, 120 }, { vgKey, 120 } } },
                { "Hard Gate", { { vgThr, -40 }, { vgRange, 60 }, { vgRel, 60 } } },
                { "Noise Floor", { { vgThr, -60 }, { vgRange, 12 }, { vgRel, 300 } } },
                { "Slow Door", { { vgThr, -45 }, { vgRange, 40 }, { vgRel, 600 }, { vgDarken, 60 } } },
                { "Drum Tight", { { vgThr, -30 }, { vgRange, 50 }, { vgRel, 40 }, { vgKey, 100 } } },
                { "Breath Remover", { { vgThr, -42 }, { vgRange, 30 }, { vgRel, 90 }, { vgKey, 200 } } },
            };
            a[mSeal] = {
                { "Safe Peaks", { { seGain, 0 }, { seCeil, -1 }, { seRel, 120 }, { seWax, 30 } } },
                { "Loud", { { seGain, 6 }, { seCeil, -0.5f }, { seRel, 80 }, { seWax, 40 } } },
                { "Waxed Warm", { { seGain, 4 }, { seCeil, -1 }, { seRel, 200 }, { seWax, 80 } } },
                { "Fast Brickwall", { { seGain, 8 }, { seCeil, -0.3f }, { seRel, 20 }, { seWax, 10 } } },
                { "Gentle", { { seGain, 2 }, { seCeil, -2 }, { seRel, 300 }, { seWax, 60 } } },
                { "Broadcast", { { seGain, 5 }, { seCeil, -1 }, { seRel, 150 }, { seWax, 50 } } },
            };
            a[mStrike] = {
                { "Punch", { { stAttack, 45 }, { stSustain, -10 }, { stSpeed, 10 } } },
                { "Snap", { { stAttack, 70 }, { stSustain, -30 }, { stSpeed, 5 } } },
                { "Soften", { { stAttack, -40 } } },
                { "Bloom", { { stSustain, 50 }, { stSpeed, 25 } } },
                { "Dry Up", { { stSustain, -60 } } },
                { "Anvil Ring", { { stAttack, 20 }, { stAnvil, 60 }, { stTune, 300 } } },
                { "Deep Anvil", { { stAttack, 30 }, { stAnvil, 70 }, { stTune, 90 } } },
                { "Click Fix", { { stAttack, -20 }, { stSpeed, 4 } } },
            };
            a[mChoir] = {
                { "Subtle Double", { { chVoices, 1 }, { chRate, 0.4f }, { chDepth, 25 }, { chWidth, 60 }, { chAge, 20 }, { chMix, 35 } } },
                { "Wide Chorus", { { chVoices, 2 }, { chRate, 0.8f }, { chDepth, 45 }, { chWidth, 90 }, { chMix, 50 } } },
                { "Slow Ensemble", { { chVoices, 3 }, { chRate, 0.25f }, { chDepth, 55 }, { chWidth, 100 }, { chAge, 40 }, { chMix, 55 } } },
                { "Tape Ensemble", { { chVoices, 2 }, { chDepth, 35 }, { chAge, 70 } } },
                { "Seasick", { { chVoices, 1 }, { chRate, 0.15f }, { chDepth, 90 }, { chMix, 60 } } },
                { "Fast Shimmer", { { chRate, 5 }, { chDepth, 25 }, { chMix, 40 } } },
                { "Demon Choir", { { chVoices, 3 }, { chRate, 0.1f }, { chDepth, 80 }, { chAge, 90 }, { chMix, 70 } } },
                { "Near Mono", { { chWidth, 10 }, { chMix, 35 } } },
            };
            a[mEchoes] = {
                { "Slapback", { { ecTime, 110 }, { ecFb, 15 }, { ecMix, 22 } } },
                { "Tape Eighth", { { ecTime, 320 }, { ecFb, 35 } } },
                { "Dub", { { ecTime, 450 }, { ecFb, 60 }, { ecTone, -45 }, { ecWear, 55 }, { ecMix, 35 } } },
                { "Ping Pong", { { ecTime, 280 }, { ecPing, 1 }, { ecFb, 40 } } },
                { "Long Wash", { { ecTime, 900 }, { ecFb, 70 }, { ecTone, -35 }, { ecMix, 30 } } },
                { "Scattered", { { ecTime, 380 }, { ecScatter, 70 }, { ecFb, 45 } } },
                { "Worn Tape", { { ecWear, 85 }, { ecTone, -30 } } },
                { "Doubler", { { ecTime, 30 }, { ecFb, 0 }, { ecMix, 40 } } },
            };
            a[mGilding] = {
                { "Classic Lift", { { gdLowBoost, 3 }, { gdLowAtten, 2 }, { gdLowFreq, 2 }, { gdHighBoost, 3 }, { gdHighFreq, 4 } } },
                { "Air", { { gdHighBoost, 5 }, { gdHighFreq, 6 } } },
                { "Fat Low", { { gdLowBoost, 5 }, { gdLowAtten, 3 }, { gdLowFreq, 1 } } },
                { "Vocal Silk", { { gdHighBoost, 4 }, { gdHighFreq, 3 }, { gdHighAtten, 2 } } },
                { "Smooth Top", { { gdHighAtten, 5 } } },
                { "Bright Presence", { { gdHighBoost, 4 }, { gdHighFreq, 1 } } },
                { "Kick Drum", { { gdLowBoost, 6 }, { gdLowAtten, 3 }, { gdLowFreq, 2 } } },
                { "Warm and Dark", { { gdLowBoost, 3 }, { gdLowFreq, 3 }, { gdHighAtten, 4 } } },
            };
            a[mShackle] = {
                { "Smooth Squeeze", { { shSqueeze, 35 }, { shSpeed, 1 }, { shStrain, 40 }, { shRattle, 10 } } },
                { "Slow Glow", { { shSqueeze, 45 }, { shSpeed, 0 }, { shStrain, 30 } } },
                { "Fast Grab", { { shSqueeze, 55 }, { shSpeed, 2 } } },
                { "Strained", { { shSqueeze, 65 }, { shStrain, 80 }, { shRattle, 30 } } },
                { "Parallel Heavy", { { shSqueeze, 70 }, { shMix, 40 } } },
                { "Gentle Bus", { { shSqueeze, 25 } } },
                { "Rattling Tube", { { shSqueeze, 60 }, { shRattle, 70 } } },
                { "Heavy Breathing", { { shSqueeze, 70 }, { shStrain, 100 }, { shSpeed, 0 } } },
            };
            a[mCovenant] = {
                { "Gentle Glue", { { cvThr, -12 }, { cvRatio, 0 }, { cvAttack, 3 }, { cvRelease, 4 } } },
                { "Drum Bus", { { cvThr, -16 }, { cvRatio, 1 }, { cvAttack, 2 }, { cvRelease, 1 } } },
                { "Mix Bus 2:1", { { cvRatio, 1 }, { cvAttack, 3 }, { cvRelease, 4 } } },
                { "Hard Glue 4:1", { { cvRatio, 2 }, { cvAttack, 3 }, { cvRelease, 2 } } },
                { "Mid-Side Oath", { { cvOath, 1 } } },
                { "Parallel Smash", { { cvThr, -24 }, { cvRatio, 3 }, { cvMix, 30 } } },
                { "Slow Mastering", { { cvThr, -8 }, { cvRatio, 0 }, { cvAttack, 4 }, { cvRelease, 3 } } },
                { "Fast Pump", { { cvThr, -20 }, { cvRatio, 2 }, { cvAttack, 1 }, { cvRelease, 0 } } },
            };
            a[mScroll] = {
                { "Clean Tape", { { scDrive, 25 }, { scWow, 10 }, { scFlutter, 10 }, { scSpeed, 2 } } },
                { "Warm 15 ips", { { scDrive, 40 }, { scSpeed, 1 } } },
                { "Cassette", { { scDrive, 55 }, { scWow, 40 }, { scFlutter, 35 }, { scHiss, 30 }, { scSpeed, 0 }, { scAge, 30 } } },
                { "Worn Reel", { { scWow, 55 }, { scFlutter, 45 }, { scAge, 70 }, { scHiss, 35 } } },
                { "Hot Tape", { { scDrive, 80 }, { scBump, 70 } } },
                { "Seasick Tape", { { scWow, 90 }, { scFlutter, 20 } } },
                { "Dusty Archive", { { scAge, 90 }, { scHiss, 50 }, { scSpeed, 0 } } },
                { "Subtle Glue", { { scDrive, 20 }, { scWow, 5 }, { scFlutter, 5 }, { scBump, 30 } } },
            };
            a[mShear] = {
                { "Soft Round", { { srType, 0 }, { srInput, 3 }, { srCeil, -2 } } },
                { "Hard Clip", { { srType, 1 }, { srInput, 6 } } },
                { "Tape Clip", { { srType, 2 }, { srInput, 5 } } },
                { "Glass Brittle", { { srType, 3 }, { srInput, 6 }, { srShatter, 40 } } },
                { "Loudness Clip", { { srType, 1 }, { srInput, 9 }, { srCeil, -3 }, { srOutput, 2 } } },
                { "Peak Shave", { { srType, 0 }, { srInput, 1 }, { srCeil, -1 } } },
                { "Crackle", { { srType, 3 }, { srInput, 8 }, { srShatter, 80 } } },
            };
            a[mWings] = {
                { "Wider", { { wgWidth, 130 }, { wgBass, 120 } } },
                { "Mono Check", { { wgMono, 1 } } },
                { "Narrow", { { wgWidth, 60 } } },
                { "Breathing Wide", { { wgWidth, 140 }, { wgFlap, 60 }, { wgRate, 0.15f }, { wgBass, 100 } } },
                { "Safe Wide", { { wgWidth, 120 }, { wgBass, 200 } } },
                { "Mono Lows", { { wgBass, 250 } } },
                { "Big Flap", { { wgWidth, 160 }, { wgFlap, 90 }, { wgRate, 0.5f } } },
                { "Hyper Wide", { { wgWidth, 190 }, { wgBass, 160 } } },
            };
            a[mAbsolve] = {
                { "Gentle Tame", { { abDepth, 30 } } },
                { "Resonance Hunter", { { abDepth, 60 }, { abSharp, 70 } } },
                { "Tame Lows", { { abFocus, 1 }, { abDepth, 55 } } },
                { "Tame Mids", { { abFocus, 2 }, { abDepth, 50 } } },
                { "Tame Highs", { { abFocus, 3 }, { abDepth, 50 } } },
                { "Fast Smoothing", { { abSpeed, 85 } } },
                { "Surgical", { { abDepth, 45 }, { abSharp, 90 }, { abSpeed, 40 } } },
                { "Heavy Ring Fix", { { abDepth, 85 }, { abSharp, 60 } } },
            };
            a[mPilgrim] = {
                { "Near", { { pgDistance, 15 } } },
                { "Across the Room", { { pgDistance, 35 } } },
                { "Far Away", { { pgDistance, 65 }, { pgAir, 60 } } },
                { "Horizon", { { pgDistance, 90 }, { pgAir, 70 } } },
                { "Walking Past", { { pgDistance, 40 }, { pgWander, 70 } } },
                { "Left Hand", { { pgDistance, 25 }, { pgSide, -70 } } },
                { "Right Hand", { { pgDistance, 25 }, { pgSide, 70 } } },
                { "Dry Air", { { pgDistance, 55 }, { pgAir, 15 } } },
            };
            a[mFlagellant] = {
                { "Monk Calm", { { flVoice, 0 }, { flVow, -20 }, { flPenance, 3 }, { flOmen, 15 }, { flAbsolution, 200 } } },
                { "Zealot Bite", { { flVoice, 1 }, { flVow, -24 }, { flPenance, 6 }, { flOmen, 3 }, { flAbsolution, 80 } } },
                { "Heretic Wander", { { flVoice, 2 }, { flVow, -22 }, { flPenance, 4 }, { flAbsolution, 250 } } },
                { "Width Tamer", { { flHeresy, 1 }, { flVow, -20 } } },
                { "Tilt Fix", { { flHeresy, 2 }, { flVow, -20 } } },
                { "Warm Penance", { { flSacrifice, 1 }, { flVow, -26 }, { flPenance, 5 } } },
                { "Parallel Mercy", { { flCommunion, 40 }, { flVow, -30 }, { flPenance, 8 } } },
                { "Heavy Guilt", { { flVow, -30 }, { flPenance, 10 }, { flAbsolution, 600 } } },
            };
            for (int m = 1; m < kNumModules; ++m)
            {
                const auto own = moduleParams (m);
                for (auto& q : a[(size_t) m]) keepOldDefaults (q.values, &own);
            }
            return a;
        }();
        static const std::vector<ModPreset> none;
        return (m >= 0 && m < kNumModules) ? all[(size_t) m] : none;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pInput:  return "Level into the rack.";
            case pOutput: return "Level out of the rack.";
            case pDelta:  return "Hear only what the whole chain changes (the chain against the dry sound).";
            case pMatch:  return "Holds the output at the input's loudness, up or down (up to 12 dB), so you judge the chain and not the level. Off by default.";
            case pLowLat: return "Measure drops its look-ahead, so the plugin adds no delay (the limiter then catches a peak as it arrives).";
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
            case hsFreq:  return "Hush: where the sibilance sits. Hush watches a band around here and turns down the top from a little below it.";
            case hsAmt:   return "Hush: how much it catches and how deep it cuts (up to 28 dB). The S CUT ladder shows what it takes off.";
            case hsAuto:  return "Hush: the threshold follows the voice, so quiet and loud lines are de-essed alike. Off: a fixed threshold set by Amount.";
            case hsListen: return "Hush: hear only the band Hush watches, to find the sibilance. Turn it off before you print.";
            case brType:  return "Brand: the circuit. Tape rounds the top first, Tube warms (second harmonic), Iron thickens the lows, Diode clips one side sooner, Fold folds the peaks (the strongest), Rust wanders and crackles.";
            case brDrive: return "Brand: how early the circuit starts to round (up to 24 dB into it, most of the change in the first half). Quiet sound passes at the same level; the peaks round, then the whole sound grits up.";
            case brTone:  return "Brand: darker or brighter, on the saturated sound only (a tilt of up to 6 dB about 700 Hz).";
            case brMix:   return "Brand: the saturated sound against the clean (parallel).";
            case brAuto:  return "Brand: holds the saturated sound at the clean sound's level, so you judge the colour and not the loudness.";
            case rvRoom:  return "Apse: Chamber small and bright, Small Hall, Cathedral long and dark, Plate dense and bright, Crypt stone and very dark, Forest sparse and open.";
            case rvSize:  return "Apse: how big the room is.";
            case rvDecay: return "Apse: how long the tail lasts (RT60, the time to fall 60 dB).";
            case rvPre:   return "Apse: a gap before the room answers. More keeps the dry sound clear in front of it.";
            case rvMix:   return "Apse: the room against the dry sound inside the Side Chapel. At 100 % only the room comes back (Blend sets how much).";
            case rvDuck:  return "Apse: the room steps back 9 dB while the sound plays and comes back in the gaps.";
            case rvFreeze: return "Apse: the tail holds for as long as this is on; nothing new goes in.";
            case lmTarget: return "Measure: a guide, the loudness the screen reads against (short-term LUFS). It does not change the sound: turn Gain until the reading sits on it.";
            case lmGain:  return "Measure: level into the limiter.";
            case lmCeil:  return "Measure: the peak the output never passes.";
            case lmRel:   return "Measure: how quickly the limiter lets go.";
            case lmLook:  return "Measure: the limiter sees peaks this early and turns down before them. This is the plugin's latency (none with LOW LATENCY).";
            case lmTp:    return "Measure: also catch the peaks between samples, so a render or an MP3 does not clip at the ceiling.";
            case vlHaunt:   return "Veil: the corners follow the sound. A swell opens the top and tightens the bottom; a fade closes them in, like a veil drawn and lifted.";
            case eqSwing:   return "Litany: the low band's coil swings: on a heavy low note its frequency slides up and back, as an inductor's does.";
            case hsMercy:   return "Hush: what is taken off the esses comes back softened (saturated and darkened), so the voice keeps its air.";
            case cpTremble: return "Binding: the gain trembles while it works, the supply's hum and a nervous wander on the hold.";
            case brHunger:  return "Brand: the circuit grows hungry in quiet passages and bites harder when the sound returns (up to 12 dB more drive).";
            case unPull:    return "Undertow: an octave below the low end, following it, like a door shuddering in its frame.";
            case rvSeance:  return "Apse: the room answers what has just gone quiet: when the sound fades, the tail swells and stirs.";
            case lmIron:    return "Measure: an output transformer before the limiter; the lows round and thicken.";
            case gMoon:     return "The rack's birth: every instance is built from its own parts (tolerances a percent or so off, and drifting). Turn the moon and it is born again, slightly different.";
            case gAge:      return "How far the parts stray: Mint (half a percent, barely drifting) to Relic (four percent, wandering). Worn and Relic racks age further over a long session.";
            case slot1: case slot2: case slot3: case slot4: case slot5: case slot6: case slot8:
                return "The card in this bay. Cards share the rack's power: a card working hard sags the rail for its neighbours, so the order changes the sound.";
            case slot7:     return "The card in the Side Chapel: it hears the chain after Bay III, in parallel, and comes back before Bay VIII as much as Blend says.";
            case vgThr:     return "Vigil: the gate opens above this (and closes 4 dB below it, after a 30 ms hold).";
            case vgRange:   return "Vigil: how far the gate closes.";
            case vgRel:     return "Vigil: how slowly it closes.";
            case vgDarken:  return "Vigil: as it closes, the sound goes dark as well as quiet, like a door shutting on a room.";
            case vgKey:     return "Vigil: the gate does not listen below this, so the low end does not hold it open.";
            case seGain:    return "Seal: level into the limiter.";
            case seCeil:    return "Seal: the peak it holds the sound to.";
            case seRel:     return "Seal: how quickly it lets go (the first, quick part of its release).";
            case seWax:     return "Seal: a softer knee, a slow second release that builds as it works, and warmth in what it holds.";
            case stAttack:  return "Strike: more or less of every hit's front edge.";
            case stSustain: return "Strike: more or less of what rings after the hit.";
            case stSpeed:   return "Strike: how long a hit's front edge lasts.";
            case stAnvil:   return "Strike: every new hit rings a small struck bell under the sound.";
            case stTune:    return "Strike: the anvil's pitch.";
            case chVoices:  return "Choir: how many voices sing beside the sound.";
            case chRate:    return "Choir: how quickly the voices move.";
            case chDepth:   return "Choir: how far they move (how much they waver in pitch).";
            case chWidth:   return "Choir: how far apart the voices stand.";
            case chAge:     return "Choir: the darkness and soft grit of an old bucket-brigade chip.";
            case chMix:     return "Choir: the voices against the dry sound.";
            case ecTime:    return "Echoes: the time between the heads. The tape speeds or slows to get there, so the repeats bend in pitch.";
            case ecFb:      return "Echoes: how much goes round again.";
            case ecTone:    return "Echoes: each repeat darker (below 0) or thinner (above 0).";
            case ecWear:    return "Echoes: wow, flutter and a hotter loop.";
            case ecScatter: return "Echoes: two more heads, ahead of and behind the main one, each wandering on its own.";
            case ecPing:    return "Echoes: the repeats cross from side to side.";
            case ecMix:     return "Echoes: the repeats added to the sound.";
            case gdLowBoost:  return "Gilding: a broad boost in the lows. With the Atten up too, you get the bump and the dip above it.";
            case gdLowAtten:  return "Gilding: a cut in the lows, a little higher and narrower than the boost.";
            case gdLowFreq:   return "Gilding: where the low boost and cut sit.";
            case gdHighBoost: return "Gilding: a broad lift in the highs at the High Freq.";
            case gdHighFreq:  return "Gilding: where the high lift sits.";
            case gdHighAtten: return "Gilding: a shelf cut above 10 kHz.";
            case shSqueeze: return "Shackle: how hard the tube is pushed. The harder, the more it presses (no fixed ratio), with its own makeup.";
            case shSpeed:   return "Shackle: how quickly it grabs and lets go.";
            case shStrain:  return "Shackle: the harder it works the quicker it lets go, so it breathes.";
            case shRattle:  return "Shackle: what it holds makes it shake: a tremble and a little grit, both following the gain it takes.";
            case shMix:     return "Shackle: the compressed sound against the dry (parallel).";
            case cvThr:     return "Covenant: where the glue starts.";
            case cvRatio:   return "Covenant: how hard it holds.";
            case cvAttack:  return "Covenant: the attack, in ms. Slow lets the hits through.";
            case cvRelease: return "Covenant: the release, in seconds. Auto: a quick and a slow release together.";
            case cvMix:     return "Covenant: the glued sound against the dry (parallel).";
            case cvOath:    return "Covenant: mid and side keep separate vows, so the centre can be held without the width collapsing.";
            case scDrive:   return "Scroll: how hot the tape is printed. The top rounds first.";
            case scWow:     return "Scroll: the slow pull of the pitch.";
            case scFlutter: return "Scroll: the quick tremor of the pitch.";
            case scBump:    return "Scroll: the playback head's bump in the lows (where depends on the speed).";
            case scHiss:    return "Scroll: the tape's hiss, breathing with the sound (silence stays silent).";
            case scSpeed:   return "Scroll: the tape speed in inches a second. Slower: a lower bump and a darker top, more wow.";
            case scAge:     return "Scroll: worn tape. A duller top, and now and then the oxide thins and the sound drops out.";
            case srType:    return "Shear: the edge. Soft rounds only the last few dB, Hard cuts straight, Tape is soft and lopsided, Glass is hard and brittle.";
            case srInput:   return "Shear: level into the clipper.";
            case srCeil:    return "Shear: where it cuts.";
            case srOutput:  return "Shear: level after it.";
            case srShatter: return "Shear: what is cut off comes back as crackle, a fine grit that follows how much is cut.";
            case wgWidth:   return "Wings: the width of each pair, from mono (0) through as is (100) to twice as wide.";
            case wgBass:    return "Wings: below this the side is dropped, so the low end stays centred however wide the top goes. 0: off.";
            case wgFlap:    return "Wings: the width breathes, slowly in and out.";
            case wgRate:    return "Wings: how quickly it breathes.";
            case wgMono:    return "Wings: hear each pair folded to mono, to check it.";
            case abDepth:   return "Absolve: how deep it cuts a ringing band (up to 14 dB).";
            case abFocus:   return "Absolve: which bands may act: all, the lows and low mids, the mids, or the highs.";
            case abSpeed:   return "Absolve: how quickly the cuts open and close.";
            case abSharp:   return "Absolve: narrower cuts, and smaller rings caught.";
            case pgDistance: return "Pilgrim: how far away the sound is: quieter, duller, and further into a room.";
            case pgAir:     return "Pilgrim: more or less of the air's dulling than the distance gives.";
            case pgWander:  return "Pilgrim: the source walks about: nearer and farther, left and right.";
            case pgSide:    return "Pilgrim: where it stands, left to right.";
            case flVow:     return "Flagellant: the threshold. Above it, the peaks are punished.";
            case flPenance: return "Flagellant: the ratio.";
            case flOmen:    return "Flagellant: the attack.";
            case flAbsolution: return "Flagellant: the release. Guilt slows it.";
            case flTithe:   return "Flagellant: the level after it.";
            case flCommunion: return "Flagellant: the compressed sound against the dry (parallel).";
            case flVeil:    return "Flagellant: the detector does not listen below this, so the low end does not set it off.";
            case flVoice:   return "Flagellant: Monk clean and slow, Zealot fast with a hard bite, Heretic an unsteady optical cell whose release follows the sound.";
            case flHeresy:  return "Flagellant (click the eye): what it listens to. Off: level. Width: the difference between left and right, so the wide parts are tamed. Tilt: dark sound is pushed down.";
            case flSacrifice: return "Flagellant: what it takes comes back as warmth (even harmonics).";
            case flConfession: return "Flagellant: clears its Guilt (the slowed release it keeps after working hard).";
            case hsIn: case brIn: case rvIn: case lmIn: case vgIn: case seIn: case stIn: case chIn: case ecIn: case gdIn: case shIn: case cvIn:
            case scIn: case srIn: case wgIn: case abIn: case pgIn: case flIn: return "Switches the module in or out (a 20 ms crossfade, no click).";
            default: return "";
        }
    }
}
