#pragma once

// Scour parameter table and presets: extreme restoration and removal. One shared STFT engine for Denoise, De-reverb and De-ess, and a
// time stage for De-click and De-crackle and Hum. Every module has Remove (past 100 %, up to 400 %: it keeps cutting after the clean
// point), Delta (hear only what it removed; called Keep before 0.8.0, and still in the ids) and Ghost (what it removed, back in at another level, or out on channels 3 and 4).

#include "SkParams.h"
#include <array>
#include <vector>

namespace scr
{
    // 0.4.0: the three modules of the pre-stage (De-clip, De-plosive, Wind) come after the five of 0.3.0 so saved sessions keep their numbers
    enum Module { mNoise = 0, mReverb, mClick, mEss, mHum, mClip, mPlosive, mWind, mBleed, kModules };   // 0.6.0: De-bleed
    constexpr int kOldModules = 5;
    inline const char* const kModuleNames[kModules] = { "Denoise", "De-reverb", "De-click", "De-ess", "Crackle & Hum", "De-clip", "De-plosive", "Wind", "De-bleed" };

    constexpr int kOldOrders = 8, kOwnOrder = 8;   // 0.8.0: the ninth Order is the one you dragged (pChain says which)
    inline const char* const kOrderNames[9] =
    {
        "Clicks, Hum, Noise, Reverb, Ess", "Clicks, Hum, Reverb, Noise, Ess", "Hum, Clicks, Noise, Reverb, Ess", "Clicks, Hum, Ess, Noise, Reverb",
        "Noise, Reverb, Ess, Clicks, Hum", "Reverb, Noise, Ess, Clicks, Hum", "Ess, Noise, Reverb, Hum, Clicks", "Noise, Ess, Reverb, Hum, Clicks",
        "Your own"
    };
    // each order: the time stage (De-click, Crackle & Hum) first or last, clicks before hum or after, the three spectral modules in turn
    struct OrderDef { bool timeFirst, clicksFirst; int spec[3]; };
    inline constexpr OrderDef kOrders[8] =
    {
        { true,  true,  { mNoise, mReverb, mEss } }, { true,  true,  { mReverb, mNoise, mEss } }, { true,  false, { mNoise, mReverb, mEss } },
        { true,  true,  { mEss, mNoise, mReverb } }, { false, true,  { mNoise, mReverb, mEss } }, { false, true,  { mReverb, mNoise, mEss } },
        { false, false, { mEss, mNoise, mReverb } }, { false, false, { mNoise, mEss, mReverb } }
    };

    // 0.8.0: any order of the nine modules, kept as one number: its place among all 362880 of them, counted from kChainBase
    // (De-bleed is second in the base because that is where the pre-stage has always run it)
    using Chain = std::array<int, kModules>;
    inline constexpr Chain kChainBase { mClip, mBleed, mPlosive, mWind, mClick, mHum, mNoise, mReverb, mEss };
    constexpr int kChains = 362880;
    inline Chain chainFromIndex (int idx)
    {
        idx = idx < 0 ? 0 : (idx >= kChains ? kChains - 1 : idx);
        Chain left = kChainBase, out {};
        int f = kChains;
        for (int i = 0; i < kModules; ++i)
        {
            const int n = kModules - i;
            f /= n;
            const int k = idx / f; idx %= f;
            out[(size_t) i] = left[(size_t) k];
            for (int j = k; j < n - 1; ++j) left[(size_t) j] = left[(size_t) (j + 1)];
        }
        return out;
    }
    inline int chainToIndex (const Chain& c)
    {
        Chain left = kChainBase;
        int f = kChains, idx = 0;
        for (int i = 0; i < kModules; ++i)
        {
            const int n = kModules - i;
            f /= n;
            int k = 0; while (k < n - 1 && left[(size_t) k] != c[(size_t) i]) ++k;
            idx += k * f;
            for (int j = k; j < n - 1; ++j) left[(size_t) j] = left[(size_t) (j + 1)];
        }
        return idx;
    }
    // the chain an Order runs (its first eight, or your own)
    inline Chain chainOf (int order, int own)
    {
        if (order >= kOldOrders) return chainFromIndex (own);
        const auto& o = kOrders[order < 0 ? 0 : order];
        const int t0 = o.clicksFirst ? mClick : mHum, t1 = o.clicksFirst ? mHum : mClick;
        if (o.timeFirst) return { mClip, mBleed, mPlosive, mWind, t0, t1, o.spec[0], o.spec[1], o.spec[2] };
        return { mClip, mBleed, mPlosive, mWind, o.spec[0], o.spec[1], o.spec[2], t0, t1 };
    }
    // the Order that runs a chain: one of the first eight when it is one of them, else your own
    inline int orderOf (const Chain& c)
    {
        for (int o = 0; o < kOldOrders; ++o) if (chainOf (o, 0) == c) return o;
        return kOwnOrder;
    }

    inline const char* const kGhostOutNames[2] = { "Mix", "Channels 3-4" };
    inline const char* const kSourceNames[3]   = { "Adaptive", "Learned", "Dropped" };
    inline const char* const kMainsNames[4]    = { "Auto", "50 Hz", "60 Hz", "Learned" };

    inline constexpr float kGhostOff = -60.0f;   // the bottom of a Ghost is off

    enum ParamIndex
    {
        pNzOn, pNzRemove, pNzKeep, pNzGhost,
        pRvOn, pRvRemove, pRvKeep, pRvGhost,
        pClOn, pClRemove, pClKeep, pClGhost,
        pEsOn, pEsRemove, pEsKeep, pEsGhost,
        pHmOn, pHmRemove, pHmKeep, pHmGhost,
        pMorph, pOrder, pGhostOut, pOutput,
        pNzSource, pNzLearn, pNzFreeze, pNzSmooth, pNzFloor, pNzPrintTrim,
        pRvTail, pRvDecay, pRvAuto, pRvFloor, pRvSmooth,
        pClWidth,
        pEsFreq, pEsRange, pEsSens,
        pHmMains, pHmFine, pHmHarm, pHmWidth, pHmCrackle,
        // 0.4.0 (appended: old sessions load)
        pCpOn, pCpRemove, pCpKeep, pCpGhost,
        pPlOn, pPlRemove, pPlKeep, pPlGhost,
        pWnOn, pWnRemove, pWnKeep, pWnGhost,
        pCpLevel, pCpRun, pPlFreq, pPlSens, pWnFreq, pWnSens,
        pByp0, pByp1, pByp2, pByp3, pByp4, pByp5, pByp6, pByp7,   // Bypass for each module (the settings stay; the module stops working, for A/B)
        // 0.6.0 (appended)
        pAB, pHmLearn,                                      // A/B original at the same loudness; learn the hum's fundamental and harmonics
        pBlOn, pBlRemove, pBlKeep, pBlGhost, pBlMax, pBlLen, pBlSpeed,   // De-bleed
        pByp8,
        pChain,                                             // 0.8.0 (appended): your own order, used while Order is Your own
        kNumParams
    };
    // a module's four controls: On, Remove, Keep (shown as Delta), Ghost
    inline constexpr int modBase (int m) { return m < kOldModules ? pNzOn + 4 * m : (m < 8 ? pCpOn + 4 * (m - kOldModules) : pBlOn + 4 * (m - 8)); }
    inline constexpr int modOn (int m) { return modBase (m); }
    inline constexpr int modRemove (int m) { return modBase (m) + 1; }
    inline constexpr int modKeep (int m) { return modBase (m) + 2; }
    inline constexpr int modGhost (int m) { return modBase (m) + 3; }
    inline constexpr int modBypass (int m) { return m < 8 ? pByp0 + m : pByp8; }

    inline sk::ParamInfo hidden (sk::ParamInfo p) { p.automatable = false; return p; }   // saved, not automated
    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::toggle ("nzon",     "Denoise",          true),
        sk::cont   ("nzrem",    "Denoise Remove",   0.0f, 400.0f, 1.0f, 100.0f, 0, "%", 100.0f),
        sk::toggle ("nzkeep",   "Denoise Delta",     false),
        sk::cont   ("nzghost",  "Denoise Ghost",    kGhostOff, 12.0f, 0.1f, kGhostOff, 1, "dB"),
        sk::toggle ("rvon",     "De-reverb",        false),
        sk::cont   ("rvrem",    "De-reverb Remove", 0.0f, 400.0f, 1.0f, 100.0f, 0, "%", 100.0f),
        sk::toggle ("rvkeep",   "De-reverb Delta",   false),
        sk::cont   ("rvghost",  "De-reverb Ghost",  kGhostOff, 12.0f, 0.1f, kGhostOff, 1, "dB"),
        sk::toggle ("clon",     "De-click",         false),
        sk::cont   ("clrem",    "De-click Remove",  0.0f, 400.0f, 1.0f, 100.0f, 0, "%", 100.0f),
        sk::toggle ("clkeep",   "De-click Delta",    false),
        sk::cont   ("clghost",  "De-click Ghost",   kGhostOff, 12.0f, 0.1f, kGhostOff, 1, "dB"),
        sk::toggle ("eson",     "De-ess",           false),
        sk::cont   ("esrem",    "De-ess Remove",    0.0f, 400.0f, 1.0f, 100.0f, 0, "%", 100.0f),
        sk::toggle ("eskeep",   "De-ess Delta",      false),
        sk::cont   ("esghost",  "De-ess Ghost",     kGhostOff, 12.0f, 0.1f, kGhostOff, 1, "dB"),
        sk::toggle ("hmon",     "Crackle & Hum",    false),
        sk::cont   ("hmrem",    "Hum Remove",       0.0f, 400.0f, 1.0f, 100.0f, 0, "%", 100.0f),
        sk::toggle ("hmkeep",   "Hum Delta",         false),
        sk::cont   ("hmghost",  "Hum Ghost",        kGhostOff, 12.0f, 0.1f, kGhostOff, 1, "dB"),
        sk::cont   ("morph",    "Morph",            0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::choiceGrown ("order", "Order",          kOrderNames, 0, kOldOrders),
        sk::choice ("ghostout", "Ghost Out",        kGhostOutNames, 0),
        sk::cont   ("output",   "Output",           -24.0f, 24.0f, 0.1f, 0.0f, 1, "dB"),
        sk::choice ("nzsource", "Noise Print",      kSourceNames, 0),
        sk::toggle ("nzlearn",  "Learn",            false),
        sk::toggle ("nzfreeze", "Freeze Print",     false),
        sk::cont   ("nzsmooth", "Denoise Smooth",   0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("nzfloor",  "Denoise Floor",    -80.0f, 0.0f, 0.5f, -30.0f, 1, "dB"),
        sk::cont   ("nzptrim",  "Print Level",      -24.0f, 24.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("rvtail",   "Tail Starts",      20.0f, 300.0f, 1.0f, 60.0f, 0, "ms", 80.0f),
        sk::cont   ("rvdecay",  "Decay",            0.1f, 10.0f, 0.01f, 1.5f, 2, "s", 1.5f),
        sk::toggle ("rvauto",   "Auto Decay",       true),
        sk::cont   ("rvfloor",  "De-reverb Floor",  -80.0f, 0.0f, 0.5f, -30.0f, 1, "dB"),
        sk::cont   ("rvsmooth", "De-reverb Smooth", 0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("clwidth",  "Click Width",      0.1f, 10.0f, 0.01f, 2.0f, 2, "ms", 2.0f),
        sk::cont   ("esfreq",   "Ess Band",         1500.0f, 16000.0f, 1.0f, 5500.0f, 0, "Hz", 5000.0f),
        sk::cont   ("esrange",  "Ess Range",        0.0f, 24.0f, 0.1f, 8.0f, 1, "dB"),
        sk::cont   ("essens",   "Ess Sensitivity",  0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::choice ("hmmains",  "Mains",            kMainsNames, 0),
        sk::cont   ("hmfine",   "Hum Fine",         -3.0f, 3.0f, 0.01f, 0.0f, 2, "Hz"),
        sk::cont   ("hmharm",   "Harmonics",        1.0f, 40.0f, 1.0f, 8.0f, 0, ""),
        sk::cont   ("hmwidth",  "Notch Width",      0.5f, 20.0f, 0.1f, 2.0f, 1, "Hz", 3.0f),
        sk::cont   ("hmcrackle", "Crackle",         0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::toggle ("cpon",     "De-clip",          false),
        sk::cont   ("cprem",    "De-clip Remove",   0.0f, 400.0f, 1.0f, 100.0f, 0, "%", 100.0f),
        sk::toggle ("cpkeep",   "De-clip Delta",     false),
        sk::cont   ("cpghost",  "De-clip Ghost",    kGhostOff, 12.0f, 0.1f, kGhostOff, 1, "dB"),
        sk::toggle ("plon",     "De-plosive",       false),
        sk::cont   ("plrem",    "De-plosive Remove", 0.0f, 400.0f, 1.0f, 100.0f, 0, "%", 100.0f),
        sk::toggle ("plkeep",   "De-plosive Delta",  false),
        sk::cont   ("plghost",  "De-plosive Ghost", kGhostOff, 12.0f, 0.1f, kGhostOff, 1, "dB"),
        sk::toggle ("wnon",     "Wind",             false),
        sk::cont   ("wnrem",    "Wind Remove",      0.0f, 400.0f, 1.0f, 100.0f, 0, "%", 100.0f),
        sk::toggle ("wnkeep",   "Wind Delta",        false),
        sk::cont   ("wnghost",  "Wind Ghost",       kGhostOff, 12.0f, 0.1f, kGhostOff, 1, "dB"),
        sk::cont   ("cplevel",  "Clip Level",       -24.0f, 0.0f, 0.1f, -24.0f, 1, "dB"),
        sk::cont   ("cprun",    "Longest Clip",     0.2f, 2.0f, 0.01f, 1.0f, 2, "ms", 1.0f),
        sk::cont   ("plfreq",   "Plosive Band",     60.0f, 400.0f, 1.0f, 160.0f, 0, "Hz", 160.0f),
        sk::cont   ("plsens",   "Plosive Sensitivity", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("wnfreq",   "Wind Band",        40.0f, 400.0f, 1.0f, 160.0f, 0, "Hz", 160.0f),
        sk::cont   ("wnsens",   "Wind Sensitivity", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::toggle ("byp0",     "Denoise Bypass",   false),
        sk::toggle ("byp1",     "De-reverb Bypass", false),
        sk::toggle ("byp2",     "De-click Bypass",  false),
        sk::toggle ("byp3",     "De-ess Bypass",    false),
        sk::toggle ("byp4",     "Hum Bypass",       false),
        sk::toggle ("byp5",     "De-clip Bypass",   false),
        sk::toggle ("byp6",     "De-plosive Bypass", false),
        sk::toggle ("byp7",     "Wind Bypass",      false),
        sk::toggle ("ab",       "A/B Original",     false),
        sk::toggle ("hmlearn",  "Learn Hum",        false),
        sk::toggle ("blon",     "De-bleed",         false),
        sk::cont   ("blrem",    "De-bleed Remove",  0.0f, 400.0f, 1.0f, 100.0f, 0, "%", 100.0f),
        sk::toggle ("blkeep",   "De-bleed Delta",    false),
        sk::cont   ("blghost",  "De-bleed Ghost",   kGhostOff, 12.0f, 0.1f, kGhostOff, 1, "dB"),
        sk::cont   ("blmax",    "Bleed Limit",      -24.0f, 0.0f, 0.1f, -6.0f, 1, "dB"),
        sk::cont   ("bllen",    "Bleed Length",     1.0f, 20.0f, 0.1f, 6.0f, 1, "ms", 6.0f),
        sk::cont   ("blspeed",  "Bleed Speed",      0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::toggle ("byp8",     "De-bleed Bypass",  false),
        hidden (sk::cont ("chain", "Own Order",     0.0f, (float) (kChains - 1), 1.0f, 0.0f, 0, "")),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        using P = std::vector<std::pair<int, float>>;
        static const std::vector<sk::Preset> p =
        {
            { "Scour",                P {} },
            { "Gentle Hiss",          P { { pNzRemove, 60 }, { pNzSmooth, 70 }, { pNzFloor, -18 } } },
            { "Tape Hiss",            P { { pNzRemove, 110 }, { pNzSmooth, 60 }, { pNzFloor, -26 } } },
            { "Room Tone Out",        P { { pNzRemove, 150 }, { pNzSmooth, 55 }, { pNzFloor, -40 } } },
            { "Dry Corpse",           P { { pNzRemove, 160 }, { pNzFloor, -60 }, { pRvOn, 1 }, { pRvRemove, 320 }, { pRvFloor, -72 }, { pRvTail, 30 }, { pRvSmooth, 20 } } },
            { "Only the Room",        P { { pNzOn, 0 }, { pRvOn, 1 }, { pRvRemove, 130 }, { pRvKeep, 1 } } },
            { "Glass Voice",          P { { pNzRemove, 260 }, { pNzSmooth, 0 }, { pNzFloor, -80 }, { pEsOn, 1 }, { pEsRemove, 40 } } },
            { "Musical Noise Garden", P { { pNzRemove, 400 }, { pNzSmooth, 0 }, { pNzFloor, -80 } } },
            { "Only the Noise",       P { { pNzRemove, 120 }, { pNzKeep, 1 } } },
            { "Hiss Layer",           P { { pNzOn, 0 }, { pEsOn, 1 }, { pEsRemove, 300 }, { pEsKeep, 1 }, { pEsFreq, 6000 }, { pEsSens, 80 } } },
            { "Air Only",             P { { pNzOn, 0 }, { pEsOn, 1 }, { pEsRemove, 400 }, { pEsKeep, 1 }, { pEsFreq, 9000 }, { pEsSens, 100 }, { pEsRange, 24 } } },
            { "No Esses",             P { { pNzOn, 0 }, { pEsOn, 1 }, { pEsRemove, 400 }, { pEsRange, 24 }, { pEsSens, 85 } } },
            { "Soft De-ess",          P { { pNzOn, 0 }, { pEsOn, 1 }, { pEsRemove, 70 }, { pEsRange, 6 } } },
            { "Click Repair",         P { { pNzOn, 0 }, { pClOn, 1 } } },
            { "Transient Eraser",     P { { pNzOn, 0 }, { pClOn, 1 }, { pClRemove, 400 }, { pClWidth, 10 } } },
            { "Only the Clicks",      P { { pNzOn, 0 }, { pClOn, 1 }, { pClRemove, 200 }, { pClKeep, 1 } } },
            { "Vinyl Clean",          P { { pNzRemove, 55 }, { pNzSmooth, 65 }, { pClOn, 1 }, { pClWidth, 1.5f }, { pHmOn, 1 }, { pHmHarm, 4 }, { pHmCrackle, 60 } } },
            { "Only the Crackle",     P { { pNzOn, 0 }, { pHmOn, 1 }, { pHmRemove, 200 }, { pHmHarm, 1 }, { pHmWidth, 0.5f }, { pHmCrackle, 100 }, { pHmKeep, 1 } } },
            { "Mains Hum 50",         P { { pNzOn, 0 }, { pHmOn, 1 }, { pHmMains, 1 }, { pHmHarm, 8 } } },
            { "Mains Hum 60",         P { { pNzOn, 0 }, { pHmOn, 1 }, { pHmMains, 2 }, { pHmHarm, 8 } } },
            { "Buzz Kill",            P { { pNzOn, 0 }, { pHmOn, 1 }, { pHmHarm, 32 }, { pHmWidth, 3 }, { pHmRemove, 150 } } },
            { "Only the Hum",         P { { pNzOn, 0 }, { pHmOn, 1 }, { pHmHarm, 16 }, { pHmKeep, 1 } } },
            { "Dialogue Rescue",      P { { pNzRemove, 90 }, { pNzSmooth, 60 }, { pClOn, 1 }, { pClRemove, 80 }, { pHmOn, 1 }, { pRvOn, 1 }, { pRvRemove, 70 }, { pEsOn, 1 }, { pEsRemove, 60 } } },
            { "Podcast Polish",       P { { pNzRemove, 80 }, { pNzSmooth, 65 }, { pRvOn, 1 }, { pRvRemove, 50 }, { pEsOn, 1 }, { pEsRemove, 60 }, { pEsRange, 6 } } },
            { "Faint Room Ghost",     P { { pNzOn, 0 }, { pRvOn, 1 }, { pRvRemove, 220 }, { pRvGhost, -12 } } },
            { "Gated Room",           P { { pNzOn, 0 }, { pRvOn, 1 }, { pRvRemove, 400 }, { pRvTail, 25 }, { pRvFloor, -80 }, { pRvSmooth, 0 } } },
            { "Room to 3-4",          P { { pNzOn, 0 }, { pRvOn, 1 }, { pRvRemove, 120 }, { pRvGhost, 0 }, { pGhostOut, 1 } } },
            { "Noise to 3-4",         P { { pNzRemove, 100 }, { pNzGhost, 0 }, { pGhostOut, 1 } } },
            { "Frozen Print",         P { { pNzRemove, 200 }, { pNzFreeze, 1 }, { pNzSmooth, 30 }, { pNzFloor, -50 } } },
            { "Half Original",        P { { pNzRemove, 150 }, { pRvOn, 1 }, { pRvRemove, 150 }, { pMorph, 25 } } },
            { "Morph to the Removed", P { { pNzRemove, 150 }, { pRvOn, 1 }, { pRvRemove, 150 }, { pMorph, 80 } } },
            { "Underwater Scrub",     P { { pNzRemove, 300 }, { pNzSmooth, 10 }, { pNzFloor, -50 }, { pRvOn, 1 }, { pRvRemove, 200 }, { pEsOn, 1 }, { pEsRemove, 200 }, { pEsFreq, 3000 } } },
            { "Reverb First",         P { { pRvOn, 1 }, { pRvRemove, 100 }, { pOrder, 5 } } },
            { "Declip",               P { { pNzOn, 0 }, { pCpOn, 1 } } },
            { "Declip Hard",          P { { pNzOn, 0 }, { pCpOn, 1 }, { pCpRemove, 180 }, { pCpRun, 2.0f } } },
            { "Only the Repair",      P { { pNzOn, 0 }, { pCpOn, 1 }, { pCpKeep, 1 } } },
            { "Pop Filter",           P { { pNzOn, 0 }, { pPlOn, 1 } } },
            { "Pop Filter Hard",      P { { pNzOn, 0 }, { pPlOn, 1 }, { pPlRemove, 200 }, { pPlSens, 75 }, { pPlFreq, 220 } } },
            { "Only the Pops",        P { { pNzOn, 0 }, { pPlOn, 1 }, { pPlKeep, 1 } } },
            { "Wind Out",             P { { pNzOn, 0 }, { pWnOn, 1 } } },
            { "Gale",                 P { { pNzOn, 0 }, { pWnOn, 1 }, { pWnRemove, 220 }, { pWnSens, 80 }, { pWnFreq, 260 } } },
            { "Only the Wind",        P { { pNzOn, 0 }, { pWnOn, 1 }, { pWnKeep, 1 } } },
            { "Outdoor Dialogue",     P { { pNzRemove, 80 }, { pNzSmooth, 60 }, { pWnOn, 1 }, { pPlOn, 1 }, { pPlRemove, 80 }, { pEsOn, 1 }, { pEsRemove, 50 } } },
            { "Bleed Cut",            P { { pNzOn, 0 }, { pBlOn, 1 } } },
            { "Bleed Cut Hard",       P { { pNzOn, 0 }, { pBlOn, 1 }, { pBlRemove, 150 }, { pBlMax, -3 }, { pBlLen, 10 }, { pBlSpeed, 70 } } },
            { "Only the Bleed",       P { { pNzOn, 0 }, { pBlOn, 1 }, { pBlKeep, 1 } } },
            { "Learned Hum",          P { { pNzOn, 0 }, { pHmOn, 1 }, { pHmMains, 3 }, { pHmWidth, 1 } } },
            { "Rescue Everything",    P { { pNzRemove, 100 }, { pRvOn, 1 }, { pRvRemove, 80 }, { pClOn, 1 }, { pHmOn, 1 }, { pEsOn, 1 }, { pCpOn, 1 }, { pPlOn, 1 }, { pWnOn, 1 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pNzOn:      return "Denoise: learns a noise print (or follows the noise by itself) and takes it out of every band (spectral subtraction with smoothing).";
            case pRvOn:      return "De-reverb: estimates how long each band rings and subtracts the late tail it predicts.";
            case pClOn:      return "De-click: a predictive model of the next sample finds what it could not predict (a click) and draws the gap again from both sides.";
            case pEsOn:      return "De-ess: split-band and dynamic: when the band above Ess Band takes over the sound, it is turned down by up to Ess Range.";
            case pHmOn:      return "Crackle and hum: notches on the mains hum and its harmonics (a comb for buzz), and the de-clicker tuned to small, dense crackle (Crackle).";
            case pNzRemove: case pRvRemove: case pClRemove: case pEsRemove: case pHmRemove: case pCpRemove: case pPlRemove: case pWnRemove: case pBlRemove:
                             return "How much this module takes out. 100 % is the clean point; past it (up to 400 %) it keeps cutting: over-subtraction, gating, transients and wider notches, on purpose.";
            case pNzKeep: case pRvKeep: case pClKeep: case pEsKeep: case pHmKeep: case pCpKeep: case pPlKeep: case pWnKeep: case pBlKeep:
                             return "Hear only what this module removed (the noise, the room, the clicks, the esses, the hum). Several Deltas add together. Morph and the Ghosts are not used while a Delta is on.";
            case pNzGhost: case pRvGhost: case pClGhost: case pEsGhost: case pHmGhost: case pCpGhost: case pPlGhost: case pWnGhost: case pBlGhost:
                             return "What this module removed, back in at this level (the bottom is off). With Ghost Out on Channels 3-4 it goes there instead, on its own pair.";
            case pCpOn:      return "De-clip: finds flat-topped runs (a wave pushed into the ceiling for a few samples) and redraws the peak with a curve through the samples either side, so the tops come back round instead of flat. Runs up to Longest Clip are repaired; the module looks about 3 ms ahead. Past 100 % Remove the repair overshoots further.";
            case pPlOn:      return "De-plosive: a pop of breath on a p or a b is a burst of low frequencies with almost nothing above them. When the band below Plosive Band jumps well past what it has been, only that band is turned down, for as long as the burst lasts (it looks about 3 ms ahead).";
            case pWnOn:      return "Wind: wind on a microphone is low-frequency rumble that is louder than the voice or the room above it. When the band below Wind Band is louder than the middle of the spectrum, only that band is turned down until it is not (a filter that moves with the wind). Not for music with a loud bass: it would count that as wind.";
            case pBlOn:      return "De-bleed: for a pair of microphones that hear each other (two lavaliers, a stereo pair on two talkers). Each channel's leak of the other is learned by an adaptive filter and taken out, while the two channels play. Needs a stereo (or quad / 5.1 / 7.1) pair; it does nothing on a mono track. If the two channels share a source (a centred voice in both) the filter can take some of it too: lower Bleed Limit.";
            case pBlMax:     return "The most the filter may subtract (as gain, in dB): the largest leak it is allowed to remove. Lower is safer for sounds the two channels share.";
            case pBlLen:     return "How long the leak's echo can be, in ms (the delay between a voice and its leak into the other microphone, plus the room). It starts 0.25 ms after the sound so a source centred in both channels is not cancelled.";
            case pBlSpeed:   return "How fast the filter learns. Fast finds the leak in a second or two but moves with the voices; slow is steadier.";
            case pAB:        return "A/B: hear the original, set to the same loudness as the scoured sound (K-weighted, over 3 s), so a quieter result does not sound better by being quieter. Off: the scoured sound.";
            case pHmLearn:   return "While on, Scour listens for the hum and works out its fundamental to 0.01 Hz and how many harmonics it has. Play a stretch with only the hum (at least a second or two), then turn it off: Mains becomes Learned.";
            case pCpLevel:   return "Where a flat top counts as clipped. The bottom (Auto) follows the loudest peak of the last half second; set a level (dB) if the file was clipped lower, for example by a limiter ceiling.";
            case pCpRun:     return "The longest flat run repaired, in ms. Longer flats are left alone (a square wave, a held note, silence).";
            case pPlFreq:    return "The top of the band De-plosive turns down (60 to 400 Hz). Higher takes more of the voice's body with the pop.";
            case pPlSens:    return "How easily a low burst counts as a pop: 0 only the hardest, 100 even small puffs.";
            case pWnFreq:    return "The top of the band Wind turns down (40 to 400 Hz). Higher takes more of a wind that has a rumble above 150 Hz, and some of the voice's body.";
            case pWnSens:    return "How much louder than the middle of the spectrum the low band must be before it is turned down: 0 only a storm, 100 any rumble.";
            case pByp0: case pByp1: case pByp2: case pByp3: case pByp4: case pByp5: case pByp6: case pByp7: case pByp8:
                             return "Bypass: this module stops working but keeps all its settings (and Denoise keeps following the noise), so you can hear the sound with and without it. Delta and Ghost of a bypassed module are silent too.";
            case pMorph:     return "One control from the original (0) through the scoured sound (50, the normal output) to only what was removed (100).";
            case pOrder:     return "The order the modules run in. Drag them at the top of the window into any order: that is Your own. The first eight are ready-made. De-reverb before or after Denoise changes the result.";
            case pChain:     return "Which order you dragged the modules into (used while Order is Your own).";
            case pGhostOut:  return "Mix: the Ghosts are blended into the output. Channels 3-4: the Ghosts are added to the track's third and fourth channels (a 4-channel, 5.1 or 7.1 track: on 5.1 that is the Centre and the LFE, so use it on a stereo bed or a quad track), the clean sound stays on 1 and 2. A track without a third and fourth channel (mono, stereo) keeps the Ghosts in the mix.";
            case pOutput:    return "Output level.";
            case pNzSource:  return "Adaptive: follows the noise floor by itself. Learned: the print made with LEARN. Dropped: the average spectrum of a sound you dropped on the window, subtracted as if it were noise.";
            case pNzLearn:   return "While on, Denoise listens and builds a print of the noise: play a part with only the noise, then turn it off. The print is saved with the session.";
            case pNzFreeze:  return "Stops Adaptive from following the noise: the print stays as it is now. A fresh start follows the noise for about a second and a half first, so there is a print to hold.";
            case pNzSmooth:  return "How much the gains are smoothed over time and frequency. Low settings leave the warbling 'musical noise' (use it as a texture at high Remove).";
            case pNzFloor:   return "The most Denoise turns any band down at 100 % (past 100 % it goes further).";
            case pNzPrintTrim: return "Moves the whole print up or down: a dropped sound louder or quieter than the noise, or a print that takes too much or too little.";
            case pRvTail:    return "Where the late tail starts after the direct sound, in ms. Short settings cut into the early reflections too.";
            case pRvDecay:   return "How long the room rings (RT60, s). With Auto Decay on it is only the starting guess.";
            case pRvAuto:    return "Measures the decay of each band from the free decays in the sound (after a word, a hit) and follows it.";
            case pRvFloor:   return "The most De-reverb turns any band down at 100 % (past 100 % it goes further).";
            case pRvSmooth:  return "How much the de-reverb gains are smoothed.";
            case pClWidth:   return "The longest click repaired, in ms. Past 200 % Remove, longer events are cut to this length instead of left alone (transients go).";
            case pEsFreq:    return "Where the ess band starts. Move it to remove (or keep) another band: up for air, down for a hiss in the middle.";
            case pEsRange:   return "The most the band is turned down at 100 %.";
            case pEsSens:    return "How easily a sound counts as an ess: how much of the sound the band must hold before it is turned down.";
            case pHmMains:   return "The mains frequency. Auto listens for 50 or 60 Hz hum.";
            case pHmFine:    return "Fine tune of the hum, in Hz (a tape or a generator off speed).";
            case pHmHarm:    return "How many harmonics are notched: a few for hum, many for buzz.";
            case pHmWidth:   return "How wide each notch is, in Hz. Past 100 % Remove the notches widen.";
            case pHmCrackle: return "De-crackle: how hard the de-clicker hunts small, dense crackle (events under 0.3 ms). 0 is off.";
            default:         return "";
        }
    }
}
