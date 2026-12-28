#pragma once

// Puppeteer parameter table and presets: 25 modulation sources that move the parameters of the other
// linked kit plugins (Summoner Link, SkLink.h). The routes themselves (which source moves which parameter
// of which plugin, by how much) are saved in the state tree, not as parameters.

#include "SkParams.h"
#include <cstdio>
#include <vector>

namespace ppt
{
    // ---- the sources (index into the published values)
    enum Source
    {
        srcMacro = 0,             // 8 macros
        srcLfo = 8,               // 4 LFOs
        srcSteps = 12,            // 2 step sequencers
        srcFollower = 14, srcTransient = 15,
        srcRandom = 16,           // 2
        srcChaos = 18,
        srcMath = 19,             // 2
        srcListen = 21,           // 4 (the linked plugins' own signals)
        kNumSources = 25
    };

    inline const char* const kSourceNames[kNumSources] =
    {
        "Macro 1", "Macro 2", "Macro 3", "Macro 4", "Macro 5", "Macro 6", "Macro 7", "Macro 8",
        "LFO 1", "LFO 2", "LFO 3", "LFO 4", "Steps 1", "Steps 2", "Follower", "Transient",
        "Random 1", "Random 2", "Chaos", "Math 1", "Math 2", "Listen 1", "Listen 2", "Listen 3", "Listen 4"
    };
    inline const char* const kSourceShort[kNumSources] =
    {
        "M1", "M2", "M3", "M4", "M5", "M6", "M7", "M8", "LFO1", "LFO2", "LFO3", "LFO4", "STEP1", "STEP2", "FOLLOW", "HIT",
        "RND1", "RND2", "CHAOS", "MATH1", "MATH2", "EAR1", "EAR2", "EAR3", "EAR4"
    };

    // ---- parameter layout
    constexpr int kLfoN = 6, kStepN = 21, kRndN = 5, kMathN = 4;
    enum Lfo  { lShape = 0, lSync, lRate, lDiv, lPhase, lPolar };
    enum Step { sStep1 = 0, sLen = 16, sSync, sRate, sDiv, sGlide };
    enum Rnd  { rMode = 0, rSync, rRate, rDiv, rSmooth };
    enum Mth  { xOp = 0, xA, xB, xAmt };
    enum ParamIndex
    {
        pMacro1 = 0,
        pLfo1 = 8,                         // 4 x 6
        pStep1 = pLfo1 + 4 * kLfoN,        // 32: 2 x 21
        pFolAtk = pStep1 + 2 * kStepN,     // 74
        pFolRel, pFolGain,
        pHitSens, pHitAtk, pHitDecay,      // 77..79
        pRnd1,                             // 80: 2 x 5
        pChType = pRnd1 + 2 * kRndN,       // 90
        pChSpeed, pChChar, pChSmooth,
        pMath1,                            // 94: 2 x 4
        kNumParams = pMath1 + 2 * kMathN   // 102
    };
    constexpr int lfoP (int k, int f)  { return pLfo1 + k * kLfoN + f; }
    constexpr int stepP (int k, int f) { return pStep1 + k * kStepN + f; }
    constexpr int rndP (int k, int f)  { return pRnd1 + k * kRndN + f; }
    constexpr int mathP (int k, int f) { return pMath1 + k * kMathN + f; }

    inline const char* const kShapeNames[8] = { "Sine", "Triangle", "Saw Up", "Saw Down", "Square", "Pulse", "Smooth Random", "Stepped Random" };
    inline const char* const kPolarNames[2] = { "Bipolar", "Unipolar" };
    // beats per cycle (4/4 bars); triplets (T), dotted (D), quintuplets (Q) and septuplets (S) make polyrhythms
    inline const char* const kDivNames[21] = { "8 Bars", "4 Bars", "2 Bars", "1 Bar", "1/2 D", "1/2", "1/2 T", "1/4 D", "1/4", "1/4 Q", "1/4 T",
                                               "1/8 D", "1/8", "1/8 Q", "1/8 S", "1/8 T", "1/16 D", "1/16", "1/16 T", "1/32", "1/32 T" };
    inline const float kDivBeats[21] = { 32.0f, 16.0f, 8.0f, 4.0f, 3.0f, 2.0f, 4.0f / 3.0f, 1.5f, 1.0f, 0.8f, 2.0f / 3.0f,
                                         0.75f, 0.5f, 0.4f, 4.0f / 7.0f, 1.0f / 3.0f, 0.375f, 0.25f, 1.0f / 6.0f, 0.125f, 1.0f / 12.0f };
    inline const char* const kRndModeNames[4] = { "Sample & Hold", "Smooth Drift", "New Each Hit", "New Each Play" };
    inline const char* const kChaosNames[3] = { "Lorenz", "Rossler", "Logistic" };
    inline const char* const kMathOpNames[12] = { "A + B", "A - B", "A x B", "Min", "Max", "Crossfade", "Lag", "Quantize", "Invert", "Rectify", "Hold A on B", "Scale A" };

    inline const sk::ParamInfo* makeParams()
    {
        static sk::ParamInfo t[kNumParams];
        static char ids[kNumParams][16], names[kNumParams][28];
        static bool done = false;
        if (done) return t;
        auto name = [&] (int i, const char* id, const char* nm) { std::snprintf (ids[i], 16, "%s", id); std::snprintf (names[i], 28, "%s", nm); };
        for (int m = 0; m < 8; ++m)
        {
            char a[16], b[28]; std::snprintf (a, 16, "m%d", m + 1); std::snprintf (b, 28, "Macro %d", m + 1);
            name (m, a, b);
            t[m] = sk::cont (ids[m], names[m], 0.0f, 100.0f, 0.1f, 0.0f, 1, "%");
        }
        for (int k = 0; k < 4; ++k)
        {
            const int def[4] = { 8, 12, 3, 17 };
            const char* f[kLfoN][2] = { { "shape", "Shape" }, { "sync", "Sync" }, { "rate", "Rate" }, { "div", "Division" }, { "phase", "Phase" }, { "polar", "Polarity" } };
            for (int j = 0; j < kLfoN; ++j)
            {
                char a[16], b[28]; std::snprintf (a, 16, "l%d%s", k + 1, f[j][0]); std::snprintf (b, 28, "LFO %d %s", k + 1, f[j][1]);
                name (lfoP (k, j), a, b);
            }
            const int i0 = lfoP (k, 0);
            t[i0 + lShape] = sk::choice (ids[i0 + lShape], names[i0 + lShape], kShapeNames, 0);
            t[i0 + lSync]  = sk::toggle (ids[i0 + lSync], names[i0 + lSync], true);
            t[i0 + lRate]  = sk::cont (ids[i0 + lRate], names[i0 + lRate], 0.01f, 20.0f, 0.01f, 0.5f + 0.5f * (float) k, 2, "Hz", 1.0f);
            t[i0 + lDiv]   = sk::choice (ids[i0 + lDiv], names[i0 + lDiv], kDivNames, def[k]);
            t[i0 + lPhase] = sk::cont (ids[i0 + lPhase], names[i0 + lPhase], 0.0f, 360.0f, 1.0f, 0.0f, 0, "deg");
            t[i0 + lPolar] = sk::choice (ids[i0 + lPolar], names[i0 + lPolar], kPolarNames, 0);
        }
        for (int k = 0; k < 2; ++k)
        {
            const int i0 = stepP (k, 0);
            for (int s = 0; s < 16; ++s)
            {
                char a[16], b[28]; std::snprintf (a, 16, "s%dv%d", k + 1, s + 1); std::snprintf (b, 28, "Steps %d Step %d", k + 1, s + 1);
                name (i0 + s, a, b);
                // a gentle default line: a rise, so a fresh sequencer moves at once
                const float def = (float) (((s % 8) - 3.5) / 3.5 * 60.0);
                t[i0 + s] = sk::cont (ids[i0 + s], names[i0 + s], -100.0f, 100.0f, 1.0f, k == 0 ? def : 0.0f, 0, "%");
            }
            const char* f[5][2] = { { "len", "Length" }, { "sync", "Sync" }, { "rate", "Rate" }, { "div", "Division" }, { "glide", "Glide" } };
            for (int j = 0; j < 5; ++j)
            {
                char a[16], b[28]; std::snprintf (a, 16, "s%d%s", k + 1, f[j][0]); std::snprintf (b, 28, "Steps %d %s", k + 1, f[j][1]);
                name (i0 + 16 + j, a, b);
            }
            t[i0 + sLen]   = sk::cont (ids[i0 + sLen], names[i0 + sLen], 1.0f, 16.0f, 1.0f, k == 0 ? 8.0f : 16.0f, 0, "");
            t[i0 + sSync]  = sk::toggle (ids[i0 + sSync], names[i0 + sSync], true);
            t[i0 + sRate]  = sk::cont (ids[i0 + sRate], names[i0 + sRate], 0.1f, 32.0f, 0.01f, 4.0f, 2, "/s", 4.0f);
            t[i0 + sDiv]   = sk::choice (ids[i0 + sDiv], names[i0 + sDiv], kDivNames, 17);
            t[i0 + sGlide] = sk::cont (ids[i0 + sGlide], names[i0 + sGlide], 0.0f, 100.0f, 1.0f, 0.0f, 0, "%");
        }
        name (pFolAtk, "folatk", "Follower Attack");   t[pFolAtk]  = sk::cont (ids[pFolAtk], names[pFolAtk], 0.5f, 500.0f, 0.1f, 10.0f, 1, "ms", 30.0f);
        name (pFolRel, "folrel", "Follower Release");  t[pFolRel]  = sk::cont (ids[pFolRel], names[pFolRel], 5.0f, 3000.0f, 1.0f, 200.0f, 0, "ms", 250.0f);
        name (pFolGain, "folgain", "Follower Gain");   t[pFolGain] = sk::cont (ids[pFolGain], names[pFolGain], -12.0f, 36.0f, 0.1f, 0.0f, 1, "dB");
        name (pHitSens, "hitsens", "Hit Sensitivity"); t[pHitSens] = sk::cont (ids[pHitSens], names[pHitSens], 0.0f, 100.0f, 1.0f, 60.0f, 0, "%");
        name (pHitAtk, "hitatk", "Hit Attack");        t[pHitAtk]  = sk::cont (ids[pHitAtk], names[pHitAtk], 0.0f, 200.0f, 0.1f, 2.0f, 1, "ms", 20.0f);
        name (pHitDecay, "hitdecay", "Hit Decay");     t[pHitDecay] = sk::cont (ids[pHitDecay], names[pHitDecay], 10.0f, 3000.0f, 1.0f, 300.0f, 0, "ms", 300.0f);
        for (int k = 0; k < 2; ++k)
        {
            const int i0 = rndP (k, 0);
            const char* f[kRndN][2] = { { "mode", "Mode" }, { "sync", "Sync" }, { "rate", "Rate" }, { "div", "Division" }, { "smooth", "Smooth" } };
            for (int j = 0; j < kRndN; ++j)
            {
                char a[16], b[28]; std::snprintf (a, 16, "r%d%s", k + 1, f[j][0]); std::snprintf (b, 28, "Random %d %s", k + 1, f[j][1]);
                name (i0 + j, a, b);
            }
            t[i0 + rMode]   = sk::choice (ids[i0 + rMode], names[i0 + rMode], kRndModeNames, k == 0 ? 0 : 1);
            t[i0 + rSync]   = sk::toggle (ids[i0 + rSync], names[i0 + rSync], k == 0);
            t[i0 + rRate]   = sk::cont (ids[i0 + rRate], names[i0 + rRate], 0.01f, 30.0f, 0.01f, k == 0 ? 2.0f : 0.3f, 2, "Hz", 1.0f);
            t[i0 + rDiv]    = sk::choice (ids[i0 + rDiv], names[i0 + rDiv], kDivNames, 12);
            t[i0 + rSmooth] = sk::cont (ids[i0 + rSmooth], names[i0 + rSmooth], 0.0f, 100.0f, 1.0f, k == 0 ? 0.0f : 30.0f, 0, "%");
        }
        name (pChType, "chtype", "Chaos Type");      t[pChType]  = sk::choice (ids[pChType], names[pChType], kChaosNames, 0);
        name (pChSpeed, "chspeed", "Chaos Speed");   t[pChSpeed] = sk::cont (ids[pChSpeed], names[pChSpeed], 0.01f, 10.0f, 0.01f, 0.5f, 2, "x", 1.0f);
        name (pChChar, "chchar", "Chaos Character"); t[pChChar]  = sk::cont (ids[pChChar], names[pChChar], 0.0f, 100.0f, 1.0f, 50.0f, 0, "%");
        name (pChSmooth, "chsmooth", "Chaos Smooth"); t[pChSmooth] = sk::cont (ids[pChSmooth], names[pChSmooth], 0.0f, 100.0f, 1.0f, 10.0f, 0, "%");
        for (int k = 0; k < 2; ++k)
        {
            const int i0 = mathP (k, 0);
            const char* f[kMathN][2] = { { "op", "Operation" }, { "a", "Input A" }, { "b", "Input B" }, { "amt", "Amount" } };
            for (int j = 0; j < kMathN; ++j)
            {
                char a[16], b[28]; std::snprintf (a, 16, "x%d%s", k + 1, f[j][0]); std::snprintf (b, 28, "Math %d %s", k + 1, f[j][1]);
                name (i0 + j, a, b);
            }
            t[i0 + xOp]  = sk::choice (ids[i0 + xOp], names[i0 + xOp], kMathOpNames, k == 0 ? 2 : 5);
            t[i0 + xA]   = sk::choice (ids[i0 + xA], names[i0 + xA], kSourceNames, k == 0 ? srcLfo : srcMacro);
            t[i0 + xB]   = sk::choice (ids[i0 + xB], names[i0 + xB], kSourceNames, k == 0 ? srcFollower : srcLfo + 1);
            t[i0 + xAmt] = sk::cont (ids[i0 + xAmt], names[i0 + xAmt], 0.0f, 100.0f, 1.0f, 50.0f, 0, "%");
        }
        done = true;
        return t;
    }
    inline const sk::ParamInfo* const kParams = makeParams();

    inline bool sourceBipolar (int src, const float* prm)
    {
        if (src >= srcLfo && src < srcLfo + 4) return prm[lfoP (src - srcLfo, lPolar)] < 0.5f;
        if (src >= srcSteps && src < srcSteps + 2) return true;
        if (src >= srcRandom && src < srcRandom + 2) return true;
        if (src == srcChaos || src == srcMath || src == srcMath + 1) return true;
        return false;
    }

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Blank Strings", {} },
            { "Slow Breath",   { { lfoP (0, lShape), 0 }, { lfoP (0, lDiv), 1 }, { lfoP (1, lShape), 6 }, { lfoP (1, lSync), 0 }, { lfoP (1, lRate), 0.07f }, { lfoP (0, lPolar), 1 }, { lfoP (1, lPhase), 90 }, { lfoP (2, lShape), 1 }, { lfoP (2, lDiv), 2 }, { lfoP (2, lPhase), 180 }, { lfoP (2, lPolar), 1 }, { pMacro1 + 0, 50 } } },
            { "Pulse Grid",    { { lfoP (0, lShape), 4 }, { lfoP (0, lDiv), 17 }, { lfoP (1, lShape), 1 }, { lfoP (1, lDiv), 15 }, { lfoP (2, lDiv), 13 }, { stepP (0, sGlide), 20 }, { lfoP (0, lPolar), 1 }, { lfoP (2, lShape), 5 }, { lfoP (3, lShape), 3 }, { lfoP (3, lDiv), 19 }, { stepP (0, sLen), 8 }, { stepP (0, sSync), 1 }, { stepP (0, sDiv), 17 }, { stepP (0, sStep1 + 0), 100 }, { stepP (0, sStep1 + 1), -20 }, { stepP (0, sStep1 + 2), 60 }, { stepP (0, sStep1 + 3), -60 }, { stepP (0, sStep1 + 4), 100 }, { stepP (0, sStep1 + 5), 0 }, { stepP (0, sStep1 + 6), 40 }, { stepP (0, sStep1 + 7), -100 } } },
            { "Polyrhythm 3 Over 4", { { lfoP (0, lDiv), 8 }, { lfoP (1, lDiv), 10 }, { lfoP (2, lDiv), 9 }, { lfoP (3, lDiv), 14 }, { lfoP (0, lShape), 1 }, { lfoP (1, lShape), 1 }, { lfoP (2, lShape), 0 }, { lfoP (3, lShape), 4 }, { lfoP (1, lPhase), 120 }, { lfoP (2, lPhase), 240 }, { lfoP (3, lPhase), 90 }, { lfoP (0, lPolar), 1 } } },
            { "Restless",      { { rndP (0, rMode), 1 }, { rndP (0, rSync), 0 }, { rndP (0, rRate), 0.4f }, { rndP (0, rSmooth), 40 }, { pChSpeed, 0.2f }, { pChChar, 70 }, { rndP (1, rMode), 1 }, { rndP (1, rRate), 0.15f }, { rndP (1, rSmooth), 60 }, { lfoP (0, lShape), 6 }, { lfoP (0, lSync), 0 }, { lfoP (0, lRate), 0.3f }, { pChType, 1 }, { pChSmooth, 30 } } },
            { "Hit Driven",    { { rndP (0, rMode), 2 }, { pHitSens, 70 }, { pHitDecay, 450 }, { mathP (0, xOp), 6 }, { mathP (0, xA), srcTransient }, { mathP (0, xAmt), 30 }, { pHitAtk, 5 }, { mathP (0, xB), 0 }, { pMacro1 + 0, 60 }, { pFolAtk, 8 }, { pFolRel, 150 }, { mathP (1, xOp), 9 }, { mathP (1, xA), 15 }, { mathP (1, xAmt), 40 } } },
            { "Voice Rider",   { { pFolAtk, 25 }, { pFolRel, 400 }, { pFolGain, 6 }, { mathP (0, xOp), 6 }, { mathP (0, xA), srcFollower }, { mathP (0, xAmt), 20 }, { pHitSens, 45 }, { pHitDecay, 250 }, { mathP (0, xB), 0 }, { pMacro1 + 0, 40 }, { mathP (1, xOp), 11 }, { mathP (1, xA), 14 }, { mathP (1, xAmt), 60 }, { rndP (1, rSmooth), 50 } } },
            { "Strange Attractor", { { pChType, 0 }, { pChSpeed, 0.08f }, { pChChar, 85 }, { pChSmooth, 40 }, { rndP (1, rMode), 1 }, { rndP (1, rRate), 0.1f }, { rndP (1, rSmooth), 70 }, { mathP (0, xOp), 5 }, { mathP (0, xA), 18 }, { mathP (0, xB), 17 }, { mathP (0, xAmt), 40 }, { pMacro1 + 1, 30 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        if (i >= pMacro1 && i < pMacro1 + 8) return "A dial of your own: connect it to any knobs of other Audio Summoner plugins, then turn or automate it to move them all.";
        if (i >= pLfo1 && i < pStep1)
        {
            switch ((i - pLfo1) % kLfoN)
            {
                case lShape: return "The LFO's shape. Smooth and stepped random repeat with the seed (Lock Randomness).";
                case lSync:  return "On: the LFO follows the host's beats, and every plugin it moves works it out from the song position (no lag).";
                case lRate:  return "How many times it goes round in a second, when it does not follow the host.";
                case lDiv:   return "How long one round lasts when it follows the host. T = triplets, D = dotted, Q = quintuplets, S = septuplets: mix them for polyrhythms.";
                case lPhase: return "Where the cycle starts. Each connection also has an offset of its own, on its line at the right.";
                default:     return "Both ways: the knob swings above and below where you set it. Only up: it moves away from there and back.";
            }
        }
        if (i >= pStep1 && i < pFolAtk)
        {
            const int f = (i - pStep1) % kStepN;
            if (f < 16) return "A step's value (-100..100 %). Drag across the bars to draw.";
            switch (f)
            {
                case sLen:   return "How many steps play before it starts again.";
                case sSync:  return "On: the steps keep the song's beat.";
                case sRate:  return "Steps per second, when it does not follow the host.";
                case sDiv:   return "The length of one step when it follows the host.";
                default:     return "Glide into the next step over this much of the step.";
            }
        }
        switch (i)
        {
            case pFolAtk:  return "How fast the follower rises with Puppeteer's input.";
            case pFolRel:  return "How fast the follower falls.";
            case pFolGain: return "Gain before the follower: raise it for a quiet input (-60 dBFS = 0, 0 dBFS = full).";
            case pHitSens: return "How easily a hit in Puppeteer's input sets off Hits (and New Each Hit randoms).";
            case pHitAtk:  return "Hits' rise after a hit.";
            case pHitDecay: return "Hits' fall after a hit.";
            case pChType:  return "Lorenz and Rossler: smooth attractors that never repeat. Logistic: a stepped chaotic map.";
            case pChSpeed: return "How fast the attractor moves.";
            case pChChar:  return "Low: calmer, nearly periodic. High: wilder.";
            case pChSmooth: return "Smooths the chaos (a glide between values).";
            default: break;
        }
        if (i >= pRnd1 && i < pChType)
        {
            switch ((i - pRnd1) % kRndN)
            {
                case rMode:  return "Sample & Hold: a new value each cycle. Smooth Drift: glides between them. New Each Hit: a new value at each hit in Puppeteer's input. New Each Play: a new value each time playback starts (with Lock Randomness, the same each time).";
                case rSync:  return "On: new values keep the song's beat.";
                case rRate:  return "New values per second, when it does not follow the host.";
                case rDiv:   return "How often a new value comes when it follows the host.";
                default:     return "A glide from one value to the next.";
            }
        }
        if (i >= pMath1 && i < kNumParams)
        {
            switch ((i - pMath1) % kMathN)
            {
                case xOp:  return "How A and B combine. Crossfade: Amount blends A to B. Lag: smooths A. Quantize: A in steps. Invert: turns A over. Hold A on B: takes A each time B rises. Scale A: A times up to 200 %.";
                case xA:   return "The first input (any source; the other Math works too, a block late).";
                case xB:   return "The second input.";
                default:   return "The operation's amount: the crossfade, the lag time, the number of steps or the scale.";
            }
        }
        return "";
    }
}
