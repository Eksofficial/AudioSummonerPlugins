#pragma once

// Sanctum 2: six results, one dial each (docs/SANCTUM2.md). Weight, Bite, Punch, Dirt, Close, Space. Behind each dial stands one of
// the first Sanctum's cards, whichever you choose; the dial turns that card's own knobs, far past where the first Sanctum stopped
// (Sanctum2Laws.h). What you set by hand on the card stays, and the dial works on top of it.
// New parameters go on the end, so sessions and presets keep loading.

#include <algorithm>
#include <vector>
#include <cmath>
#include "SkParams.h"

namespace snc
{
    enum Dial { dWeight, dBite, dPunch, dDirt, dClose, dSpace, kNumDials };

    enum ParamIndex
    {
        // the dials, and the card behind each
        pDial0, pDial1, pDial2, pDial3, pDial4, pDial5,
        pCard0, pCard1, pCard2, pCard3, pCard4, pCard5,
        // the output
        pLimit, pLimCard, pSame, pDelta, pInput, pOutput, pWhat,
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
        // 2.1: where each dial stands in the chain (0 first), and the eight movers
        pPlace0, pPlace1, pPlace2, pPlace3, pPlace4, pPlace5,
        pMove,                                     // mover s's setting k is pMove + s * kMoveN + k
        kNumParams = pMove + 8 * 30
    };
    enum MoveParam { mvKind, mvShape, mvRate, mvSync, mvRise, mvFall, mvTo0, mvAmt0 = mvTo0 + 4, mvPt0 = mvAmt0 + 4, kMoveN = mvPt0 + 16 };
    constexpr int kMovers = 8, kRoutes = 4, kPoints = 16;
    enum MoveKind { kNothing, kWave, kFollow, kDraw };
    enum MoveShape { shSine, shTriangle, shUp, shDown, shSquare, shRandom };
    inline int moveParam (int s, int k) { return pMove + s * kMoveN + k; }
    // what a mover may move: any dial, the output, and any knob of a card
    inline bool movable (int p);

    inline const char* const kDialName[kNumDials] = { "Weight", "Bite", "Punch", "Dirt", "Close", "Space" };
    inline const char* const kDialLine[kNumDials] = { "lean to heavy", "soft to sharp", "smooth to hard", "clean to ruined", "as it is to up close", "dry to far away" };
    inline bool twoWay (int d) { return d <= dPunch; }

    inline const char* const kSlope[]   = { "12", "24", "48" };
    inline const char* const kShape[]   = { "Bell", "Shelf" };
    inline const char* const kChar[]    = { "Opto", "VCA", "FET", "Glue" };
    inline const char* const kSatType[] = { "Tape", "Tube", "Iron", "Diode", "Fold", "Rust" };
    inline const char* const kRoom[]    = { "Chamber", "Small Hall", "Cathedral", "Plate", "Crypt", "Forest" };
    inline const char* const kTarget[]  = { "-14", "-16", "-18", "-23" };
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

    // the cards behind each dial, in the order the arrows step through them; the first is the one a new instance holds
    inline const char* const kCards0[] = { "Undertow", "Gilding" };
    inline const char* const kCards1[] = { "Litany", "Veil", "Hush", "Absolve" };
    inline const char* const kCards2[] = { "Strike", "Vigil", "Covenant" };
    inline const char* const kCards3[] = { "Brand", "Scroll", "Shear" };
    inline const char* const kCards4[] = { "Shackle", "Flagellant", "Binding" };
    inline const char* const kCards5[] = { "Apse", "Echoes", "Choir", "Wings", "Pilgrim" };
    inline const char* const kCardsL[] = { "Seal", "Measure" };
    inline const std::vector<int>& cardsOf (int dial)   // kNumDials: the limiter's
    {
        static const std::vector<int> v[kNumDials + 1] = { { mUndertow, mGilding }, { mLitany, mVeil, mHush, mAbsolve }, { mStrike, mVigil, mCovenant },
                                                           { mBrand, mScroll, mShear }, { mShackle, mFlagellant, mBinding },
                                                           { mApse, mEchoes, mChoir, mWings, mPilgrim }, { mSeal, mMeasure } };
        return v[std::clamp (dial, 0, (int) kNumDials)];
    }
    inline int cardParam (int dial) { return dial < kNumDials ? pCard0 + dial : (int) pLimCard; }
    inline const char* const kWhat[] = { "Voice", "Creature", "Hit", "Steps", "Bed", "Music" };
    inline const char* const kPlace[] = { "1", "2", "3", "4", "5", "6" };
    inline const char* const kMoveKind[] = { "Empty", "Wave", "Follow", "Draw" };
    inline const char* const kMoveShape[] = { "Sine", "Triangle", "Rise", "Fall", "Square", "Random" };
    inline const char* const kMoveSync[] = { "Free", "8 bars", "4 bars", "2 bars", "1 bar", "1/2", "1/2 T", "1/4", "1/4 T", "1/8", "1/8 T", "1/16", "1/32" };
    inline constexpr double kSyncBeats[] = { 0, 32, 16, 8, 4, 2, 4.0 / 3.0, 1, 2.0 / 3.0, 0.5, 1.0 / 3.0, 0.25, 0.125 };
    inline sk::ParamInfo hidden (sk::ParamInfo p) { p.automatable = false; return p; }

#define SNC_PT(n, k, v) hidden (sk::cont ("m" #n "_p" #k, "Mover " #n " Point " #k, 0.0f, 100.0f, 0.1f, v, 0, "%"))
#define SNC_TO(n, k) hidden (sk::cont ("m" #n "_to" #k, "Mover " #n " Target " #k, 0.0f, 999.0f, 1.0f, 0.0f, 0, ""))
#define SNC_AMT(n, k) sk::cont ("m" #n "_amt" #k, "Mover " #n " Amount " #k, -100.0f, 100.0f, 1.0f, 0.0f, 0, "%")
#define SNC_MOVER(n) \
        hidden (sk::choice ("m" #n "_kind", "Mover " #n " Kind", kMoveKind, 0)), \
        hidden (sk::choice ("m" #n "_shape", "Mover " #n " Shape", kMoveShape, 0)), \
        sk::cont ("m" #n "_rate", "Mover " #n " Rate", 0.02f, 20.0f, 0.01f, 0.5f, 2, "Hz", 1.0f), \
        hidden (sk::choice ("m" #n "_sync", "Mover " #n " Sync", kMoveSync, 0)), \
        hidden (sk::cont ("m" #n "_rise", "Mover " #n " Rise", 0.5f, 500.0f, 0.1f, 8.0f, 1, "ms", 30.0f)), \
        hidden (sk::cont ("m" #n "_fall", "Mover " #n " Fall", 5.0f, 3000.0f, 1.0f, 220.0f, 0, "ms", 250.0f)), \
        SNC_TO (n, 1), SNC_TO (n, 2), SNC_TO (n, 3), SNC_TO (n, 4), SNC_AMT (n, 1), SNC_AMT (n, 2), SNC_AMT (n, 3), SNC_AMT (n, 4), \
        SNC_PT (n, 1, 0.0f), SNC_PT (n, 2, 14.0f), SNC_PT (n, 3, 29.0f), SNC_PT (n, 4, 43.0f), SNC_PT (n, 5, 57.0f), SNC_PT (n, 6, 71.0f), SNC_PT (n, 7, 86.0f), SNC_PT (n, 8, 100.0f), \
        SNC_PT (n, 9, 80.0f), SNC_PT (n, 10, 63.0f), SNC_PT (n, 11, 49.0f), SNC_PT (n, 12, 37.0f), SNC_PT (n, 13, 26.0f), SNC_PT (n, 14, 17.0f), SNC_PT (n, 15, 9.0f), SNC_PT (n, 16, 3.0f)

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont ("weight", "Weight", -100.0f, 100.0f, 1.0f, 0.0f, 0, ""),
        sk::cont ("bite",   "Bite",   -100.0f, 100.0f, 1.0f, 0.0f, 0, ""),
        sk::cont ("punch",  "Punch",  -100.0f, 100.0f, 1.0f, 0.0f, 0, ""),
        sk::cont ("dirt",   "Dirt",   0.0f, 100.0f, 1.0f, 0.0f, 0, ""),
        sk::cont ("close",  "Close",  0.0f, 100.0f, 1.0f, 0.0f, 0, ""),
        sk::cont ("space",  "Space",  0.0f, 100.0f, 1.0f, 0.0f, 0, ""),
        // which card: saved, not automated (a swap fades the plugin out for a moment)
        hidden (sk::choice ("weight_card", "Weight Card", kCards0, 0)),
        hidden (sk::choice ("bite_card",   "Bite Card",   kCards1, 0)),
        hidden (sk::choice ("punch_card",  "Punch Card",  kCards2, 0)),
        hidden (sk::choice ("dirt_card",   "Dirt Card",   kCards3, 0)),
        hidden (sk::choice ("close_card",  "Close Card",  kCards4, 0)),
        hidden (sk::choice ("space_card",  "Space Card",  kCards5, 0)),
        sk::toggle ("limit",      "Limit",         false),
        hidden (sk::choice ("limit_card", "Limit Card", kCardsL, 0)),
        sk::toggle ("same",       "Same Loudness", true),
        sk::toggle ("delta",      "Changes",       false),
        sk::cont ("input",  "Input",  -24.0f, 24.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("output", "Output", -24.0f, 24.0f, 0.1f, 0.0f, 1, "dB"),
        hidden (sk::choice ("what", "What It Is", kWhat, 0)),

        sk::toggle ("vl_in",    "Veil In",        true),
        sk::cont   ("vl_hp",    "Veil High Pass", 20.0f, 1000.0f, 1.0f, 20.0f, 0, "Hz", 150.0f),
        sk::cont   ("vl_lp",    "Veil Low Pass",  1000.0f, 20000.0f, 10.0f, 20000.0f, 0, "Hz", 6000.0f),
        sk::choice ("vl_slope", "Veil Slope",     kSlope, 1),
        sk::cont   ("vl_drive", "Veil Drive",     0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),

        sk::toggle ("eq_in",  "Litany In",            true),
        sk::cont   ("eq_hg",  "Litany High Gain",     -12.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("eq_hf",  "Litany High Freq",     2000.0f, 20000.0f, 10.0f, 7000.0f, 0, "Hz", 7000.0f),
        sk::cont   ("eq_pg",  "Litany Presence Gain", -12.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("eq_pf",  "Litany Presence Freq", 500.0f, 8000.0f, 10.0f, 3200.0f, 0, "Hz", 2500.0f),
        sk::cont   ("eq_bg",  "Litany Body Gain",     -12.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("eq_bf",  "Litany Body Freq",     100.0f, 1000.0f, 1.0f, 320.0f, 0, "Hz", 300.0f),
        sk::cont   ("eq_lg",  "Litany Low Gain",      -12.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("eq_lf",  "Litany Low Freq",      20.0f, 300.0f, 1.0f, 110.0f, 0, "Hz", 80.0f),
        sk::choice ("eq_shape", "Litany Band Shape",  kShape, 0),

        sk::toggle ("hs_in",     "Hush In",     true),
        sk::cont   ("hs_freq",   "Hush Freq",   3000.0f, 12000.0f, 10.0f, 6800.0f, 0, "Hz"),
        sk::cont   ("hs_amt",    "Hush Amount", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::toggle ("hs_auto",   "Hush Auto",   true),
        sk::toggle ("hs_listen", "Hush Listen", false),

        sk::toggle ("cp_in",    "Binding In",        true),
        sk::choice ("cp_char",  "Binding Character", kChar, 2),
        sk::cont   ("cp_thr",   "Binding Threshold", -60.0f, 0.0f, 0.1f, -14.0f, 1, "dB"),
        sk::cont   ("cp_ratio", "Binding Ratio",     1.0f, 20.0f, 0.1f, 2.0f, 1, ":1", 4.0f),
        sk::cont   ("cp_att",   "Binding Attack",    0.1f, 100.0f, 0.1f, 0.5f, 1, "ms", 10.0f),
        sk::cont   ("cp_rel",   "Binding Release",   10.0f, 1000.0f, 1.0f, 60.0f, 0, "ms", 120.0f),
        sk::cont   ("cp_make",  "Binding Makeup",    0.0f, 24.0f, 0.1f, 0.0f, 1, "dB"),
        sk::toggle ("cp_auto",  "Binding Auto",      true),
        sk::toggle ("cp_schp",  "Binding SC HP",     false),

        sk::toggle ("br_in",    "Brand In",        true),
        sk::choice ("br_type",  "Brand Type",      kSatType, 3),
        sk::cont   ("br_drive", "Brand Drive",     0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("br_tone",  "Brand Tone",      -100.0f, 100.0f, 1.0f, 0.0f, 0, ""),
        sk::cont   ("br_mix",   "Brand Mix",       0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::toggle ("br_auto",  "Brand Auto Gain", true),

        sk::toggle ("un_in",     "Undertow In",        true),
        sk::cont   ("un_weight", "Undertow Weight",    -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("un_tune",   "Undertow Tune",      30.0f, 160.0f, 1.0f, 80.0f, 0, "Hz", 70.0f),
        sk::cont   ("un_room",   "Undertow Make Room", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),

        sk::toggle ("rv_in",     "Apse In",        true),
        sk::choice ("rv_room",   "Apse Room",      kRoom, 2),
        sk::cont   ("rv_size",   "Apse Size",      0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("rv_decay",  "Apse Decay",     0.2f, 10.0f, 0.01f, 0.6f, 2, "s", 2.0f),
        sk::cont   ("rv_pre",    "Apse Pre-delay", 0.0f, 200.0f, 1.0f, 20.0f, 0, "ms"),
        sk::cont   ("rv_mix",    "Apse Mix",       0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::toggle ("rv_duck",   "Apse Duck",      false),
        sk::toggle ("rv_freeze", "Apse Freeze",    false),

        sk::toggle ("lm_in",     "Measure In",         true),
        sk::choice ("lm_target", "Measure Target",     kTarget, 0),
        sk::cont   ("lm_gain",   "Measure Gain",       -12.0f, 24.0f, 0.1f, 3.0f, 1, "dB"),
        sk::cont   ("lm_ceil",   "Measure Ceiling",    -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::cont   ("lm_rel",    "Measure Release",    1.0f, 500.0f, 1.0f, 60.0f, 0, "ms", 60.0f),
        sk::cont   ("lm_look",   "Measure Look-ahead", 0.0f, 5.0f, 0.1f, 1.5f, 1, "ms"),
        sk::toggle ("lm_tp",     "Measure True Peak",  true),

        sk::cont   ("vl_haunt",   "Veil Haunt",      0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("eq_swing",   "Litany Swing",    0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("hs_mercy",   "Hush Mercy",      0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("cp_tremble", "Binding Tremble", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("br_hunger",  "Brand Hunger",    0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("un_pull",    "Undertow Pull",   0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("rv_seance",  "Apse Seance",     0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("lm_iron",    "Measure Iron",    0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),


        sk::toggle ("vg_in",     "Vigil In",        true),
        sk::cont   ("vg_thr",    "Vigil Threshold", -80.0f, 0.0f, 0.1f, -45.0f, 1, "dB"),
        sk::cont   ("vg_range",  "Vigil Range",     0.0f, 80.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("vg_rel",    "Vigil Release",   5.0f, 2000.0f, 1.0f, 60.0f, 0, "ms", 200.0f),
        sk::cont   ("vg_darken", "Vigil Darken",    0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("vg_key",    "Vigil Key",       20.0f, 2000.0f, 1.0f, 40.0f, 0, "Hz", 200.0f),

        sk::toggle ("se_in",   "Seal In",      true),
        sk::cont   ("se_gain", "Seal Gain",    0.0f, 24.0f, 0.1f, 3.0f, 1, "dB"),
        sk::cont   ("se_ceil", "Seal Ceiling", -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::cont   ("se_rel",  "Seal Release", 1.0f, 1000.0f, 1.0f, 120.0f, 0, "ms", 120.0f),
        sk::cont   ("se_wax",  "Seal Wax",     0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),

        sk::toggle ("st_in",      "Strike In",      true),
        sk::cont   ("st_attack",  "Strike Attack",  -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("st_sustain", "Strike Sustain", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("st_speed",   "Strike Speed",   1.0f, 100.0f, 0.1f, 8.0f, 1, "ms", 15.0f),
        sk::cont   ("st_anvil",   "Strike Anvil",   0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("st_tune",    "Strike Tune",    40.0f, 2000.0f, 1.0f, 220.0f, 0, "Hz", 300.0f),

        sk::toggle ("ch_in",     "Choir In",     true),
        sk::choice ("ch_voices", "Choir Voices", kVoices, 3),
        sk::cont   ("ch_rate",   "Choir Rate",   0.05f, 8.0f, 0.01f, 0.5f, 2, "Hz", 1.0f),
        sk::cont   ("ch_depth",  "Choir Depth",  0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("ch_width",  "Choir Width",  0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("ch_age",    "Choir Age",    0.0f, 100.0f, 1.0f, 20.0f, 0, "%"),
        sk::cont   ("ch_mix",    "Choir Mix",    0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),

        sk::toggle ("ec_in",      "Echoes In",       true),
        sk::cont   ("ec_time",    "Echoes Time",     20.0f, 2000.0f, 1.0f, 280.0f, 0, "ms", 350.0f),
        sk::cont   ("ec_fb",      "Echoes Feedback", 0.0f, 95.0f, 1.0f, 20.0f, 0, "%"),
        sk::cont   ("ec_tone",    "Echoes Tone",     -100.0f, 100.0f, 1.0f, -20.0f, 0, ""),
        sk::cont   ("ec_wear",    "Echoes Wear",     0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("ec_scatter", "Echoes Scatter",  0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::toggle ("ec_ping",    "Echoes Ping Pong", true),
        sk::cont   ("ec_mix",     "Echoes Mix",      0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),

        sk::toggle ("gd_in",     "Gilding In",         true),
        sk::cont   ("gd_lboost", "Gilding Low Boost",  0.0f, 10.0f, 0.1f, 0.0f, 1, ""),
        sk::cont   ("gd_latten", "Gilding Low Atten",  0.0f, 10.0f, 0.1f, 0.0f, 1, ""),
        sk::choice ("gd_lfreq",  "Gilding Low Freq",   kLowHz, 3),
        sk::cont   ("gd_hboost", "Gilding High Boost", 0.0f, 10.0f, 0.1f, 0.0f, 1, ""),
        sk::choice ("gd_hfreq",  "Gilding High Freq",  kHighHz, 3),
        sk::cont   ("gd_hatten", "Gilding High Atten", 0.0f, 10.0f, 0.1f, 0.0f, 1, ""),

        sk::toggle ("sh_in",      "Shackle In",      true),
        sk::cont   ("sh_squeeze", "Shackle Squeeze", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("sh_speed",   "Shackle Speed",   kVmSpeed, 2),
        sk::cont   ("sh_strain",  "Shackle Strain",  0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("sh_rattle",  "Shackle Rattle",  0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("sh_mix",     "Shackle Mix",     0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),

        sk::toggle ("cv_in",      "Covenant In",        true),
        sk::cont   ("cv_thr",     "Covenant Threshold", -40.0f, 0.0f, 0.1f, -14.0f, 1, "dB"),
        sk::choice ("cv_ratio",   "Covenant Ratio",     kCvRatio, 3),
        sk::choice ("cv_attack",  "Covenant Attack",    kCvAtt, 5),
        sk::choice ("cv_release", "Covenant Release",   kCvRel, 0),
        sk::cont   ("cv_mix",     "Covenant Mix",       0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::toggle ("cv_oath",    "Covenant Oath",      false),

        sk::toggle ("sc_in",      "Scroll In",      true),
        sk::cont   ("sc_drive",   "Scroll Drive",   0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("sc_wow",     "Scroll Wow",     0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("sc_flutter", "Scroll Flutter", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("sc_bump",    "Scroll Bump",    0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("sc_hiss",    "Scroll Hiss",    0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("sc_speed",   "Scroll Speed",   kIps, 0),
        sk::cont   ("sc_age",     "Scroll Age",     0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),

        sk::toggle ("sr_in",      "Shear In",      true),
        sk::choice ("sr_type",    "Shear Edge",    kEdge, 3),
        sk::cont   ("sr_input",   "Shear Input",   -12.0f, 24.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("sr_ceil",    "Shear Ceiling", -12.0f, 0.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("sr_output",  "Shear Output",  -12.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("sr_shatter", "Shear Shatter", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),

        sk::toggle ("wg_in",    "Wings In",        true),
        sk::cont   ("wg_width", "Wings Width",     0.0f, 200.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("wg_bass",  "Wings Bass Mono", 0.0f, 400.0f, 1.0f, 120.0f, 0, "Hz"),
        sk::cont   ("wg_flap",  "Wings Flap",      0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("wg_rate",  "Wings Rate",      0.02f, 2.0f, 0.01f, 0.15f, 2, "Hz", 0.3f),
        sk::toggle ("wg_mono",  "Wings Mono",      false),

        sk::toggle ("ab_in",    "Absolve In",    true),
        sk::cont   ("ab_depth", "Absolve Depth", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("ab_focus", "Absolve Focus", kFocus, 0),
        sk::cont   ("ab_speed", "Absolve Speed", 0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("ab_sharp", "Absolve Sharp", 0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),

        sk::toggle ("pg_in",       "Pilgrim In",       true),
        sk::cont   ("pg_distance", "Pilgrim Distance", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("pg_air",      "Pilgrim Air",      0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("pg_wander",   "Pilgrim Wander",   0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("pg_side",     "Pilgrim Side",     -100.0f, 100.0f, 1.0f, 0.0f, 0, ""),

        sk::toggle ("fl_in",         "Flagellant In",         true),
        sk::cont   ("fl_vow",        "Flagellant Vow",        -60.0f, 0.0f, 0.1f, -14.0f, 1, "dB"),
        sk::cont   ("fl_penance",    "Flagellant Penance",    1.0f, 20.0f, 0.1f, 2.0f, 1, ":1", 4.0f),
        sk::cont   ("fl_omen",       "Flagellant Omen",       0.1f, 100.0f, 0.1f, 0.5f, 1, "ms", 10.0f),
        sk::cont   ("fl_absolution", "Flagellant Absolution", 10.0f, 2000.0f, 1.0f, 70.0f, 0, "ms", 200.0f),
        sk::cont   ("fl_tithe",      "Flagellant Tithe",      -12.0f, 24.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("fl_communion",  "Flagellant Communion",  0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("fl_veil",       "Flagellant Veil",       20.0f, 500.0f, 1.0f, 20.0f, 0, "Hz", 100.0f),
        sk::choice ("fl_voice",      "Flagellant Voice",      kVoice, 1),
        sk::choice ("fl_heresy",     "Flagellant Heresy",     kHeresy, 0),
        sk::toggle ("fl_sacrifice",  "Flagellant Sacrifice",  false),
        hidden (sk::toggle ("fl_confess", "Flagellant Confession", false)),

        hidden (sk::choice ("weight_place", "Weight Place", kPlace, 0)),
        hidden (sk::choice ("bite_place",   "Bite Place",   kPlace, 1)),
        hidden (sk::choice ("punch_place",  "Punch Place",  kPlace, 2)),
        hidden (sk::choice ("dirt_place",   "Dirt Place",   kPlace, 3)),
        hidden (sk::choice ("close_place",  "Close Place",  kPlace, 4)),
        hidden (sk::choice ("space_place",  "Space Place",  kPlace, 5)),
        SNC_MOVER (1), SNC_MOVER (2), SNC_MOVER (3), SNC_MOVER (4), SNC_MOVER (5), SNC_MOVER (6), SNC_MOVER (7), SNC_MOVER (8),
    };
#undef SNC_MOVER
#undef SNC_AMT
#undef SNC_TO
#undef SNC_PT
    inline bool movable (int p) { return p >= 0 && p < pPlace0 && kParams[p].kind == 0 && p != pInput; }
    // the dials in the order the sound meets them (two that claim one place stand by their number)
    inline void chainOrder (const float* v, int* order)
    {
        for (int d = 0; d < kNumDials; ++d) order[d] = d;
        std::stable_sort (order, order + kNumDials, [v] (int a, int b) { return v[pPlace0 + a] < v[pPlace0 + b]; });
    }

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

    // the small slider beside each dial: the one control of its card worth having at hand
    inline int smallParam (int m)
    {
        switch (m)
        {
            case mUndertow: return unTune;    case mGilding: return gdLowFreq;  case mLitany: return eqPf;     case mVeil: return vlSlope;
            case mHush: return hsFreq;        case mAbsolve: return abFocus;    case mStrike: return stSpeed;  case mVigil: return vgRel;
            case mCovenant: return cvRelease; case mBrand: return brType;       case mScroll: return scSpeed;  case mShear: return srType;
            case mShackle: return shSpeed;    case mFlagellant: return flVoice; case mBinding: return cpChar;  case mApse: return rvRoom;
            case mEchoes: return ecTime;      case mChoir: return chVoices;     case mWings: return wgBass;    case mPilgrim: return pgAir;
            case mSeal: return seGain;        case mMeasure: return lmGain;
            default: return -1;
        }
    }
    inline const char* smallName (int m)
    {
        switch (m)
        {
            case mUndertow: return "Tune";     case mGilding: return "Frequency"; case mLitany: return "Where";     case mVeil: return "Steepness";
            case mHush: return "Where";        case mAbsolve: return "Focus";     case mStrike: return "Speed";     case mVigil: return "Release";
            case mCovenant: return "Release";  case mBrand: return "Type";        case mScroll: return "Tape speed"; case mShear: return "Edge";
            case mShackle: return "Speed";     case mFlagellant: return "Voice";  case mBinding: return "Character"; case mApse: return "Room";
            case mEchoes: return "Time";       case mChoir: return "Voices";      case mWings: return "Mono below"; case mPilgrim: return "Air";
            default: return "Gain";
        }
    }

    inline const std::vector<sk::Preset>& presets();   // Sanctum2Presets.h

    inline const char* help (int p)
    {
        if (p >= pMove && p < kNumParams) switch ((p - pMove) % kMoveN)
        {
            case mvKind: return "Wave repeats a shape, Follow goes with how loud the sound coming in is, Draw plays the line you draw.";
            case mvShape: return "The shape it repeats.";
            case mvRate: return "How many times a second it goes round.";
            case mvSync: return "Free: the rate in Hz. Otherwise it goes round in time with the project.";
            case mvRise: return "How quickly it goes up when the sound gets louder.";
            case mvFall: return "How quickly it comes back when the sound gets quieter.";
            case mvAmt0: case mvAmt0 + 1: case mvAmt0 + 2: case mvAmt0 + 3: return "How far it moves this knob, against the knob's whole range. Below 0 it moves the other way.";
            default: return "";
        }
        switch (p)
        {
            case pDial0: return "Lean to heavy. Below 0 the low end thins out; above 0 it gains weight and harmonics that read on small speakers.";
            case pDial1: return "Soft to sharp. Below 0 the edge comes off; above 0 it cuts through.";
            case pDial2: return "Smooth to hard. Below 0 hits soften and what rings after them comes up; above 0 the front of every hit stands out.";
            case pDial3: return "Clean to ruined.";
            case pDial4: return "As it is to up close: every small detail pulled forward, as with a mouth right at the microphone.";
            case pDial5: return "Dry to far away.";
            case pCard0: case pCard1: case pCard2: case pCard3: case pCard4: case pCard5: return "The card behind this dial.";
            case pLimit: return "A limiter at the very end, so nothing passes its ceiling. Its card stands in the middle while you set it.";
            case pLimCard: return "The limiter: Seal is warm, Measure is clean.";
            case pSame:  return "Every dial holds the loudness while you turn it, so you judge the change and not the level. Off: a boost gets louder.";
            case pDelta: return "Hear only what Sanctum changes.";
            case pInput: return "Level in.";
            case pOutput: return "Level out.";
            case pWhat:  return "What the sound is, for Listen.";
            case pPlace0: case pPlace1: case pPlace2: case pPlace3: case pPlace4: case pPlace5: return "Where this dial stands in the chain.";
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
            case rvMix:   return "Apse: the room against the dry sound .";
            case rvDuck:  return "Apse: the room steps back 9 dB while the sound plays and comes back in the gaps.";
            case rvFreeze: return "Apse: the tail holds for as long as this is on; nothing new goes in.";
            case lmTarget: return "Measure: a guide, the loudness the screen reads against (short-term LUFS). It does not change the sound: turn Gain until the reading sits on it.";
            case lmGain:  return "Measure: level into the limiter.";
            case lmCeil:  return "Measure: the peak the output never passes.";
            case lmRel:   return "Measure: how quickly the limiter lets go.";
            case lmLook:  return "Measure: the limiter sees peaks this early and turns down before them. This is the plugin's latency .";
            case lmTp:    return "Measure: also catch the peaks between samples, so a render or an MP3 does not clip at the ceiling.";
            case vlHaunt:   return "Veil: the corners follow the sound. A swell opens the top and tightens the bottom; a fade closes them in, like a veil drawn and lifted.";
            case eqSwing:   return "Litany: the low band's coil swings: on a heavy low note its frequency slides up and back, as an inductor's does.";
            case hsMercy:   return "Hush: what is taken off the esses comes back softened (saturated and darkened), so the voice keeps its air.";
            case cpTremble: return "Binding: the gain trembles while it works, the supply's hum and a nervous wander on the hold.";
            case brHunger:  return "Brand: the circuit grows hungry in quiet passages and bites harder when the sound returns (up to 12 dB more drive).";
            case unPull:    return "Undertow: an octave below the low end, following it, like a door shuddering in its frame.";
            case rvSeance:  return "Apse: the room answers what has just gone quiet: when the sound fades, the tail swells and stirs.";
            case lmIron:    return "Measure: an output transformer before the limiter; the lows round and thicken.";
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
