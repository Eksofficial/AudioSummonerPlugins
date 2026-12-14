#pragma once

// Sanctum parameter table, presets and help (docs/SANCTUM.md). 0.4: twenty-two cards, any card in any of the eight
// bays (slot1..slot8, saved with the session, not automated), a twist on each of the first eight, and the rack's birth
// (Moon, Age). New parameters go on the end, so sessions and presets from 0.3 load as they were.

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
        sk::cont   ("vg_thr",    "Vigil Threshold", -80.0f, 0.0f, 0.1f, -50.0f, 1, "dB"),
        sk::cont   ("vg_range",  "Vigil Range",     0.0f, 80.0f, 0.1f, 40.0f, 1, "dB"),
        sk::cont   ("vg_rel",    "Vigil Release",   5.0f, 2000.0f, 1.0f, 150.0f, 0, "ms", 200.0f),
        sk::cont   ("vg_darken", "Vigil Darken",    0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("vg_key",    "Vigil Key",       20.0f, 2000.0f, 1.0f, 80.0f, 0, "Hz", 200.0f),

        sk::toggle ("se_in",   "Seal In",      true),
        sk::cont   ("se_gain", "Seal Gain",    0.0f, 24.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("se_ceil", "Seal Ceiling", -12.0f, 0.0f, 0.1f, -0.3f, 1, "dB"),
        sk::cont   ("se_rel",  "Seal Release", 1.0f, 1000.0f, 1.0f, 120.0f, 0, "ms", 120.0f),
        sk::cont   ("se_wax",  "Seal Wax",     0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),

        sk::toggle ("st_in",      "Strike In",      true),
        sk::cont   ("st_attack",  "Strike Attack",  -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("st_sustain", "Strike Sustain", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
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
        sk::cont   ("cv_thr",     "Covenant Threshold", -40.0f, 0.0f, 0.1f, -12.0f, 1, "dB"),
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
        sk::cont   ("sr_input",   "Shear Input",   -12.0f, 24.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("sr_ceil",    "Shear Ceiling", -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::cont   ("sr_output",  "Shear Output",  -12.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("sr_shatter", "Shear Shatter", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),

        sk::toggle ("wg_in",    "Wings In",        true),
        sk::cont   ("wg_width", "Wings Width",     0.0f, 200.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("wg_bass",  "Wings Bass Mono", 0.0f, 400.0f, 1.0f, 0.0f, 0, "Hz"),
        sk::cont   ("wg_flap",  "Wings Flap",      0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("wg_rate",  "Wings Rate",      0.02f, 2.0f, 0.01f, 0.15f, 2, "Hz", 0.3f),
        sk::toggle ("wg_mono",  "Wings Mono",      false),

        sk::toggle ("ab_in",    "Absolve In",    true),
        sk::cont   ("ab_depth", "Absolve Depth", 0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::choice ("ab_focus", "Absolve Focus", kFocus, 0),
        sk::cont   ("ab_speed", "Absolve Speed", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("ab_sharp", "Absolve Sharp", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),

        sk::toggle ("pg_in",       "Pilgrim In",       true),
        sk::cont   ("pg_distance", "Pilgrim Distance", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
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

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Dialogue, Clean and Close", {} },
            { "Dialogue, Radio Far",   { { vlHp, 300 }, { vlLp, 4500 }, { vlDrive, 35 }, { eqPg, 4 }, { brType, 3 }, { brDrive, 55 }, { brMix, 80 }, { unIn, 0 }, { rvIn, 0 }, { vlSlope, 2 }, { eqHf, 6000 }, { eqPf, 2800 }, { eqBg, -3 }, { eqBf, 300 }, { eqLg, -2 }, { eqLf, 150 }, { hsFreq, 5500 }, { cpThr, -20 }, { cpRatio, 3 }, { cpAtt, 5 }, { cpRel, 120 }, { brTone, 25 }, { vlHaunt, 25 }, { eqSwing, 10 }, { hsMercy, 30 }, { cpTremble, 15 }, { brHunger, 20 }, { gMoon, 4 }, { gAge, 2 } } },
            { "Creature Roar",         { { vlHp, 40 }, { eqLg, 3 }, { eqBg, 2 }, { cpChar, 2 }, { cpRatio, 6 }, { brType, 1 }, { brDrive, 60 }, { unWeight, 45 }, { unTune, 55 }, { unRoom, 30 }, { rvRoom, 4 }, { lmTarget, 1 }, { vlSlope, 2 }, { vlDrive, 25 }, { eqLf, 60 }, { eqHf, 8000 }, { eqPg, 3 }, { eqPf, 2400 }, { eqBf, 180 }, { hsFreq, 5500 }, { hsAmt, 25 }, { cpThr, -24 }, { cpAtt, 4 }, { cpRel, 140 }, { brTone, -30 }, { brMix, 70 }, { rvSize, 80 }, { rvDecay, 3.2f }, { rvPre, 25 }, { rvMix, 70 }, { cpTremble, 25 }, { brHunger, 35 }, { unPull, 45 }, { rvSeance, 30 }, { lmIron, 30 }, { gMoon, 6 }, { gAge, 3 }, { pBlend, 30 } } },
            { "Footsteps",             { { vlHp, 60 }, { eqBg, -3 }, { eqPg, 1.5f }, { hsIn, 0 }, { cpAtt, 3 }, { cpRel, 60 }, { brIn, 0 }, { unWeight, -40 }, { unTune, 80 }, { unRoom, 35 }, { rvRoom, 0 }, { pBlend, 10 }, { vlDrive, 10 }, { eqHf, 9000 }, { eqPf, 3800 }, { eqBf, 250 }, { eqLf, 100 }, { cpThr, -22 }, { unPull, 10 }, { rvSize, 30 }, { rvDecay, 0.6f }, { rvPre, 5 }, { rvMix, 60 }, { vlHaunt, 10 }, { eqSwing, 25 }, { lmIron, 15 }, { gMoon, 1 }, { gAge, 2 } } },
            { "Impacts",               { { vlHp, 30 }, { eqLg, 4 }, { cpChar, 0 }, { cpThr, -12 }, { cpAtt, 20 }, { cpSchp, 1 }, { brType, 4 }, { brDrive, 45 }, { unWeight, 35 }, { unTune, 50 }, { unRoom, 25 }, { rvRoom, 2 }, { lmTarget, 0 }, { vlSlope, 2 }, { vlDrive, 15 }, { eqHf, 7000 }, { eqPg, 1.5f }, { eqPf, 3000 }, { eqBg, -2 }, { eqBf, 200 }, { eqLf, 55 }, { hsFreq, 7500 }, { hsAmt, 30 }, { cpRatio, 6 }, { cpRel, 140 }, { brTone, 15 }, { brMix, 55 }, { unPull, 40 }, { rvSize, 70 }, { rvDecay, 2.8f }, { rvPre, 12 }, { rvMix, 60 }, { rvDuck, 1 }, { eqSwing, 45 }, { lmIron, 40 }, { pBlend, 22 }, { gMoon, 4 }, { gAge, 2 } } },
            { "UI Clicks",             { { vlHp, 200 }, { eqHg, 2 }, { hsIn, 0 }, { cpRatio, 2 }, { brIn, 0 }, { unIn, 0 }, { rvIn, 0 }, { lmTarget, 1 }, { vlSlope, 2 }, { eqHf, 12000 }, { eqPg, 3 }, { eqPf, 4500 }, { eqBg, -3 }, { eqBf, 300 }, { eqLf, 120 }, { cpThr, -16 }, { cpAtt, 2 }, { cpRel, 50 }, { eqSwing, 0 }, { gAge, 0 }, { gMoon, 0 }, { pBlend, 0 } } },
            { "Ambience Bed",          { { vlHp, 50 }, { vlLp, 12000 }, { hsIn, 0 }, { cpChar, 3 }, { cpRatio, 2 }, { brType, 0 }, { brDrive, 15 }, { unWeight, -30 }, { unRoom, 30 }, { rvRoom, 5 }, { pBlend, 30 }, { lmTarget, 3 }, { vlSlope, 0 }, { vlDrive, 10 }, { eqHf, 8000 }, { eqPg, -1 }, { eqPf, 2500 }, { eqBg, -1 }, { eqBf, 350 }, { eqLg, 1 }, { eqLf, 100 }, { cpThr, -26 }, { cpAtt, 30 }, { cpRel, 400 }, { brTone, -25 }, { brMix, 40 }, { unTune, 60 }, { rvSize, 90 }, { rvDecay, 4.5f }, { rvPre, 30 }, { rvMix, 80 }, { vlHaunt, 35 }, { eqSwing, 25 }, { cpTremble, 20 }, { brHunger, 25 }, { unPull, 15 }, { rvSeance, 40 }, { lmIron, 10 }, { lmRel, 150 }, { gMoon, 2 }, { gAge, 2 } } },
            { "Music Bus",             { { vlHp, 25 }, { eqHg, 1.5f }, { eqLg, 1 }, { hsIn, 0 }, { cpChar, 3 }, { cpRatio, 2 }, { cpThr, -14 }, { cpSchp, 1 }, { brDrive, 20 }, { unWeight, -10 }, { unTune, 55 }, { unRoom, 15 }, { rvIn, 0 }, { lmTarget, 0 }, { vlLp, 20000 }, { vlDrive, 5 }, { eqHf, 12000 }, { eqPg, 1 }, { eqPf, 4000 }, { eqBg, -1 }, { eqBf, 250 }, { eqLf, 60 }, { cpAtt, 25 }, { cpRel, 200 }, { brTone, 10 }, { brMix, 45 }, { unPull, 10 }, { eqSwing, 15 }, { lmLook, 2.5f }, { lmRel, 120 }, { lmIron, 20 }, { pBlend, 0 } } },
            { "Master",                { { vlHp, 20 }, { eqHg, 0.5f }, { hsIn, 0 }, { cpChar, 3 }, { cpRatio, 1.5f }, { brIn, 0 }, { unWeight, 0 }, { unRoom, 0 }, { rvIn, 0 }, { lmTarget, 1 }, { lmCeil, -1 }, { vlSlope, 0 }, { vlLp, 20000 }, { eqHf, 14000 }, { eqPg, 0.5f }, { eqPf, 5000 }, { eqBg, -0.5f }, { eqBf, 300 }, { eqLf, 50 }, { cpThr, -12 }, { cpAtt, 40 }, { cpRel, 250 }, { lmLook, 3 }, { lmRel, 150 }, { pBlend, 0 }, { eqSwing, 0 }, { gAge, 1 } } },
            { "Too Much Low End",      { { vlHp, 70 }, { vlSlope, 1 }, { eqLg, -3 }, { eqLf, 120 }, { eqBg, -2 }, { eqBf, 260 }, { hsIn, 0 }, { cpChar, 3 }, { cpRatio, 2.5f }, { cpThr, -20 }, { cpSchp, 1 }, { brIn, 0 }, { unWeight, -65 }, { unTune, 75 }, { unRoom, 45 }, { rvIn, 0 }, { vlLp, 18000 }, { eqHg, 1.5f }, { eqHf, 9000 }, { eqPg, 2.5f }, { eqPf, 3000 }, { cpAtt, 12 }, { cpRel, 120 }, { eqSwing, 35 }, { lmLook, 2 }, { gAge, 2 }, { pBlend, 0 } } },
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
            case hsAmt:   return "Hush: how much it catches and how deep it cuts (up to 20 dB). The S CUT ladder shows what it takes off.";
            case hsAuto:  return "Hush: the threshold follows the voice, so quiet and loud lines are de-essed alike. Off: a fixed threshold set by Amount.";
            case hsListen: return "Hush: hear only the band Hush watches, to find the sibilance. Turn it off before you print.";
            case brType:  return "Brand: the circuit. Tape rounds the top first, Tube warms (second harmonic), Iron thickens the lows, Diode clips one side sooner, Fold folds the peaks (the strongest), Rust wanders and crackles.";
            case brDrive: return "Brand: how early the circuit starts to round (up to 10 dB into it). Quiet sound passes at the same level; only the peaks change. Saturation adds up down a chain, so a little goes a long way.";
            case brTone:  return "Brand: darker or brighter, on the saturated sound only (a tilt of up to 4 dB about 700 Hz).";
            case brMix:   return "Brand: the saturated sound against the clean (parallel).";
            case brAuto:  return "Brand: holds the saturated sound at the clean sound's level, so you judge the colour and not the loudness.";
            case rvRoom:  return "Apse: Chamber small and bright, Small Hall, Cathedral long and dark, Plate dense and bright, Crypt stone and very dark, Forest sparse and open.";
            case rvSize:  return "Apse: how big the room is.";
            case rvDecay: return "Apse: how long the tail lasts (RT60, the time to fall 60 dB).";
            case rvPre:   return "Apse: a gap before the room answers. More keeps the dry sound clear in front of it.";
            case rvMix:   return "Apse: the room against the dry sound inside the Side Chapel. At 100 % only the room comes back (Blend sets how much).";
            case rvDuck:  return "Apse: the room steps back 9 dB while the sound plays and comes back in the gaps.";
            case rvFreeze: return "Apse: the tail holds for as long as this is on; nothing new goes in.";
            case lmTarget: return "Measure: the loudness the screen reads against (short-term LUFS). It does not change the sound; Gain does.";
            case lmGain:  return "Measure: level into the limiter.";
            case lmCeil:  return "Measure: the peak the output never passes.";
            case lmRel:   return "Measure: how quickly the limiter lets go.";
            case lmLook:  return "Measure: the limiter sees peaks this early and turns down before them. This is the plugin's latency (none with LOW LATENCY).";
            case lmTp:    return "Measure: also catch the peaks between samples, so a render or an MP3 does not clip at the ceiling.";
            case vlHaunt:   return "Veil: the corners follow the sound. A swell opens the top and tightens the bottom; a fade closes them in, like a veil drawn and lifted.";
            case eqSwing:   return "Litany: the low band's coil swings: on a heavy low note its frequency slides up and back, as an inductor's does.";
            case hsMercy:   return "Hush: what is taken off the esses comes back softened (saturated and darkened), so the voice keeps its air.";
            case cpTremble: return "Binding: the gain trembles while it works, the supply's hum and a nervous wander on the hold.";
            case brHunger:  return "Brand: the circuit grows hungry in quiet passages and bites harder when the sound returns (up to 8 dB more drive).";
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
            case abDepth:   return "Absolve: how deep it cuts a ringing band (up to 9 dB).";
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
