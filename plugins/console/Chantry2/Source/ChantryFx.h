#pragma once

// The eight effects that Chantry 2 took from Conflux 1.23.4 (plain C++, no JUCE, no allocation in process()).
// The engines are Conflux's; what differs here: each gives its WET sound alone (ChantryDsp.h does every mix, sample by sample, so nothing
// steps), Reverb no longer eats the dry sound, and only the settings these eight read are left (cf::kParams, never shown to anyone:
// ChantryDsp.h works them out from an effect's Amount and its two dials).

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkParams.h"
#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
#include <cstdint>
#include <vector>

namespace chy { namespace cf
{
    using sk::clampd;
    constexpr int kCtl = 32;          // samples between control updates

    struct Clock
    {
        double sr = 48000.0, bpm = 120.0;
        double beat = 0.0;            // beats elapsed: the host's position while it plays, otherwise a free-running counter
        bool playing = false;         // the host is playing and Sync To Host is on

        // beats in one cycle of a sync choice (index into kSyncNames: 0 Free, 1/1 .. 1/8.)
        static double beatsPer (int sync)
        {
            static const double t[12] = { 0.0, 4.0, 2.0, 1.0, 0.5, 0.25, 0.125, 2.0 / 3.0, 1.0 / 3.0, 1.0 / 6.0, 1.5, 0.75 };
            return t[sync < 0 ? 0 : (sync > 11 ? 11 : sync)];
        }
        // cycles per second: the beat division at the current tempo, or freeHz when the sync is Free
        double hz (int sync, double freeHz) const { return sync <= 0 ? freeHz : bpm / (60.0 * beatsPer (sync)); }
        // seconds in one cycle
        double seconds (int sync, double freeSeconds) const { return sync <= 0 ? freeSeconds : 60.0 * beatsPer (sync) / bpm; }
        // phase 0..1 of a sync division on the shared beat (0 when Free)
        double phase (int sync) const
        {
            if (sync <= 0) return 0.0;
            const double b = beatsPer (sync), x = beat / b;
            return x - (double) (long long) x;
        }
    };

    inline const char* const kSyncNames[] = { "Free", "1/1", "1/2", "1/4", "1/8", "1/16", "1/32", "1/4T", "1/8T", "1/16T", "1/4.", "1/8." };
    inline const char* const kNoteNames[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    inline const char* const kScaleNames[] = { "Minor", "Major", "Dorian", "Fifths", "Whole Tone", "Chromatic" };
    inline const char* const kDecayModes[] = { "Curve", "Bits", "Circuit", "Fold", "Mangle" };
    inline const char* const kStamDivs[] = { "1/4", "1/8", "1/16", "1/32", "1/8T", "1/16T" };
    inline const char* const kStamTrigs[] = { "Always", "On Hits", "Switch" };
    inline const char* const kStamLens[] = { "16", "32", "48", "64" };
    inline const char* const kAetherIntervals[] = { "Octave", "Fifth", "Octave + Fifth", "Two Octaves" };
    inline const char* const kResBodies[] = { "Bell", "Chamber", "Strings" };

    enum { pVdDepth, pVdHunger, pVdHold, pVdBloom, pVdDark, pVdMix, pEcTime, pEcSpawn, pEcLife, pEcDrift, pEcDecay, pEcMix, pEcSync, pCoDrive, pCoRot, pCoPurify, pCoTone, pCoMix, pCoMode, pCoBias, pCoCrush, pCoFold, pMnVoices, pMnUnrest, pMnSpread, pMnLag, pMnMix, pMnHarm, pMnKey, pMnScale, pMnDetune, pFgSource, pFgSize, pFgDensity, pFgScatter, pFgPitch, pFgMix, pFgReverse, pFgFreeze, pFgScramble, pStDiv, pStSlice, pStPitch, pStGate, pStTrig, pStMix, pStSwitch, pStSwing, pStUseSeq, pStLen, pStSeq0, pStSeq1, pStSeq2, pStSeq3, pAeRise, pAeShine, pAeDecay, pAeSize, pAeDark, pAeMix, pAeInterval, pAePre, pAeWidth, pRsBody, pRsKey, pRsScale, pRsRing, pRsDamp, pRsMix, pRsSpread, pRsDetune, pRsExcite, pEclGate, kNum };
    inline const sk::ParamInfo kParams[kNum] =
    {
        sk::cont ("voidDepth",  "Void Depth",   0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),   // pVdDepth
        sk::cont ("voidHunger", "Void Hunger",  0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),   // pVdHunger
        sk::cont ("voidHold",   "Void Hold",    0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),   // pVdHold
        sk::cont ("voidBloom",  "Void Bloom",   0.0f, 100.0f, 1.0f, 20.0f, 0, "%"),   // pVdBloom
        sk::cont ("voidDark",   "Void Dark",    0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),   // pVdDark
        sk::cont ("voidMix",    "Void Mix",     0.0f, 100.0f, 1.0f, 45.0f, 0, "%"),   // pVdMix
        sk::cont ("echoTime",   "Echo Time",    40.0f, 1500.0f, 1.0f, 320.0f, 0, "ms", 300.0f),   // pEcTime
        sk::cont ("echoSpawn",  "Echo Spawn",   0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),   // pEcSpawn
        sk::cont ("echoLife",   "Echo Lifespan", 0.0f, 100.0f, 1.0f, 55.0f, 0, "%"),   // pEcLife
        sk::cont ("echoDrift",  "Echo Drift",   0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),   // pEcDrift
        sk::cont ("echoDecay",  "Echo Wither",   0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),   // pEcDecay
        sk::cont ("echoMix",    "Echo Mix",     0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),   // pEcMix
        sk::choice ("echoSync", "Echo Sync", kSyncNames, 0),   // pEcSync
        sk::cont ("corrDrive",  "Decay Drive",  0.0f, 100.0f, 1.0f, 20.0f, 0, "%"),   // pCoDrive
        sk::cont ("corrRot",    "Decay Rot",    0.0f, 100.0f, 1.0f, 12.0f, 0, "%"),   // pCoRot
        sk::cont ("corrPurify", "Decay Purify", 0.0f, 100.0f, 1.0f, 20.0f, 0, "%"),   // pCoPurify
        sk::cont ("corrTone",   "Decay Tone",   0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),   // pCoTone
        sk::cont ("corrMix",    "Decay Mix",    0.0f, 100.0f, 1.0f, 55.0f, 0, "%"),   // pCoMix
        sk::choice ("corrMode", "Decay Mode", kDecayModes, 0),   // pCoMode
        sk::cont ("corrBias", "Decay Bias", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pCoBias
        sk::cont ("corrCrush", "Decay Crush", 0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),   // pCoCrush
        sk::cont ("corrFold", "Decay Fold", 0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),   // pCoFold
        sk::cont ("manyVoices", "Many Voices", 0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),   // pMnVoices
        sk::cont ("manyUnrest", "Many Unrest", 0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),   // pMnUnrest
        sk::cont ("manySpread", "Many Spread", 0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),   // pMnSpread
        sk::cont ("manyLag",    "Many Lag",    0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),   // pMnLag
        sk::cont ("manyMix",    "Many Mix",    0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),   // pMnMix
        sk::cont ("manyHarm", "Many Harmonise", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pMnHarm
        sk::choice ("manyKey", "Many Key", kNoteNames, 0),   // pMnKey
        sk::choice ("manyScale", "Many Scale", kScaleNames, 0),   // pMnScale
        sk::cont ("manyDetune", "Many Detune", 0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),   // pMnDetune
        sk::cont ("fragSource",  "Fragmentation Source",  0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pFgSource
        sk::cont ("fragSize",    "Fragmentation Size",    0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),   // pFgSize
        sk::cont ("fragDensity", "Fragmentation Density", 0.0f, 100.0f, 1.0f, 45.0f, 0, "%"),   // pFgDensity
        sk::cont ("fragScatter", "Fragmentation Scatter", 0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),   // pFgScatter
        sk::cont ("fragPitch",   "Fragmentation Pitch",   -12.0f, 12.0f, 0.1f, 0.0f, 1, "st"),   // pFgPitch
        sk::cont ("fragMix",     "Fragmentation Mix",     0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),   // pFgMix
        sk::cont ("fragReverse", "Fragmentation Reverse", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pFgReverse
        sk::toggle ("fragFreeze", "Fragmentation Freeze", false),   // pFgFreeze
        sk::cont ("fragScramble", "Fragmentation Scramble", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pFgScramble
        sk::choice ("stamDiv", "Stammer Division", kStamDivs, 1),   // pStDiv
        sk::cont ("stamSlice", "Stammer Slice", 10.0f, 100.0f, 1.0f, 100.0f, 0, "%"),   // pStSlice
        sk::cont ("stamPitch", "Stammer Pitch Step", -12.0f, 12.0f, 0.1f, 0.0f, 1, "st"),   // pStPitch
        sk::cont ("stamGate", "Stammer Gate", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pStGate
        sk::choice ("stamTrig", "Stammer Trigger", kStamTrigs, 1),   // pStTrig
        sk::cont ("stamMix", "Stammer Mix", 0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),   // pStMix
        sk::toggle ("stamSwitch", "Stammer Switch", false),   // pStSwitch
        sk::cont ("stamSwing", "Stammer Swing", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pStSwing
        sk::toggle ("stamUseSeq", "Stammer Use Sequence", false),   // pStUseSeq
        sk::choice ("stamLen", "Stammer Steps", kStamLens, 3),   // pStLen
        sk::cont ("stamSeq1", "Stammer Sequence 1", 0.0f, 65535.0f, 1.0f, 0.0f, 0, ""),   // pStSeq0
        sk::cont ("stamSeq2", "Stammer Sequence 2", 0.0f, 65535.0f, 1.0f, 0.0f, 0, ""),   // pStSeq1
        sk::cont ("stamSeq3", "Stammer Sequence 3", 0.0f, 65535.0f, 1.0f, 0.0f, 0, ""),   // pStSeq2
        sk::cont ("stamSeq4", "Stammer Sequence 4", 0.0f, 65535.0f, 1.0f, 0.0f, 0, ""),   // pStSeq3
        sk::cont ("aethRise", "Aether Rise", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),   // pAeRise
        sk::cont ("aethShine", "Aether Shine", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),   // pAeShine
        sk::cont ("aethDecay", "Aether Decay", 0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),   // pAeDecay
        sk::cont ("aethSize", "Aether Size", 0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),   // pAeSize
        sk::cont ("aethDark", "Aether Dark", 0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),   // pAeDark
        sk::cont ("aethMix", "Aether Mix", 0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),   // pAeMix
        sk::choice ("aethInterval", "Aether Interval", kAetherIntervals, 0),   // pAeInterval
        sk::cont ("aethPre", "Aether Pre-delay", 0.0f, 200.0f, 1.0f, 20.0f, 0, "ms"),   // pAePre
        sk::cont ("aethWidth", "Aether Width", 0.0f, 100.0f, 1.0f, 80.0f, 0, "%"),   // pAeWidth
        sk::choice ("resBody", "Resonators Body", kResBodies, 0),   // pRsBody
        sk::choice ("resKey", "Resonators Key", kNoteNames, 0),   // pRsKey
        sk::choice ("resScale", "Resonators Scale", kScaleNames, 0),   // pRsScale
        sk::cont ("resRing", "Resonators Ring", 0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),   // pRsRing
        sk::cont ("resDamp", "Resonators Damp", 0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),   // pRsDamp
        sk::cont ("resMix", "Resonators Mix", 0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),   // pRsMix
        sk::cont ("resSpread", "Resonators Spread", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),   // pRsSpread
        sk::cont ("resDetune", "Resonators Detune", 0.0f, 100.0f, 1.0f, 15.0f, 0, "%"),   // pRsDetune
        sk::cont ("resExcite", "Resonators Excite", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),   // pRsExcite
        sk::cont   ("eclGate",   "Eclipse Gate",    0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),   // pEclGate
    };
    inline double nrm (const double* e, int p) { const auto& I = kParams[p]; return clampd ((e[p] - I.lo) / (I.hi - I.lo), 0.0, 1.0); }
    namespace more { inline double noteHz (double n) { return 440.0 * std::pow (2.0, (n - 69.0) / 12.0); } }

    namespace tdet
    {
        inline double herm (double ym1, double y0, double y1, double y2, double t)
        {
            const double c1 = 0.5 * (y1 - ym1), c2 = ym1 - 2.5 * y0 + 2.0 * y1 - 0.5 * y2, c3 = 0.5 * (y2 - ym1) + 1.5 * (y0 - y1);
            return ((c3 * t + c2) * t + c1) * t + y0;
        }
        // cubic read of a ring at a (fractional) lag; lag 0 = newest sample; lags below 2 are clamped (the cubic needs 2 newer points)
        inline double readH (const sk::Ring& r, double lag)
        {
            if (lag < 2.0) lag = 2.0;
            if (lag > (double) (r.size - 4)) lag = (double) (r.size - 4);
            double rp = (double) (r.pos - 1) - lag;
            while (rp < 0.0) rp += (double) r.size;
            const int i = (int) rp;
            const double t = rp - (double) i;
            const float* b = r.buf.data();
            const int m = r.mask;
            return herm (b[(i - 1) & m], b[i & m], b[(i + 1) & m], b[(i + 2) & m], t);
        }
        // cubic read of a linear array, position clamped to [1, n - 3]
        inline double readA (const float* b, int n, double p)
        {
            if (p < 1.0) p = 1.0;
            if (p > (double) (n - 3)) p = (double) (n - 3);
            const int i = (int) p;
            return herm (b[i - 1], b[i], b[i + 1], b[i + 2], p - (double) i);
        }
        // equal-power weights for t in 0..1: a = cos (fades out), b = sin (fades in)
        inline void epw (double t, double& a, double& b)
        {
            a = sk::sin01 (0.25 - 0.25 * t);
            b = sk::sin01 (0.25 * t);
        }
        inline double smooth01 (double x) { x = x < 0.0 ? 0.0 : (x > 1.0 ? 1.0 : x); return x * x * (3.0 - 2.0 * x); }
        inline double stepToward (double v, double target, double step)
        {
            const double d = target - v;
            return d > step ? v + step : (d < -step ? v - step : target);
        }
    }

    // The Void (reverb): hungry, not washy.
    struct VoidInv
    {
        sk::Fdn8 fdn;
        sk::Env envIn, swell;
        double sr = 48000.0;
        double send = 0.5, hunger = 0.4, bloom = 0.2, mix = 0.45, tailGain = 1.2;
        double sendBoost = 1.0, hungerAdd = 0.0, widthSel = 0.5;     // from Bindings
        double hungerEnv = 0.0, tailEnv = 0.0, widthG = 1.0;
        double omHollow = 0.0, omHunger = 0.0;

        void prepare (double s)
        {
            sr = s;
            fdn.prepare (s, 2.0, 0xC0FFEEu);
            envIn.set (s, 0.003, 0.15);
            swell.set (s, 0.35, 0.8);
            reset();
        }
        void reset()
        {
            fdn.reset(); envIn.v = swell.v = 0.0;
            hungerEnv = tailEnv = omHollow = omHunger = 0.0;
        }
        void control (const double* e, const Clock& clk = Clock())
        {
            const double depth = nrm (e, pVdDepth), hold = nrm (e, pVdHold), dark = nrm (e, pVdDark);
            hunger = clampd (nrm (e, pVdHunger) + hungerAdd, 0.0, 1.0);
            bloom = nrm (e, pVdBloom);
            mix = nrm (e, pVdMix);
            send = (0.30 + 0.70 * depth) * sendBoost;
            fdn.set (0.5 + 1.2 * depth, 0.7 + 3.5 * depth + 15.0 * hold * hold, 14000.0 * std::pow(0.08, dark), 1.0);
            widthG = 0.15 + 1.7 * widthSel;
        }
        inline void process (double& l, double& r)
        {
            const double m = 0.5 * (l + r);
            const double lv = envIn.process (m);
            hungerEnv += (std::min (1.0, lv * 5.0) * hunger - hungerEnv) * 0.0008;
            double tl, tr;
            fdn.process (m * send, tl, tr);
            const double sw = swell.process (m);
            const double gate = (1.0 - bloom) + bloom * std::min (1.0, sw * 5.0);
            tl *= gate * tailGain; tr *= gate * tailGain;
            const double mid = 0.5 * (tl + tr), side = 0.5 * (tl - tr) * widthG;
            tl = mid + side; tr = mid - side;
            const double duck = 1.0;
            l = tl * 2.0 * duck; r = tr * 2.0 * duck;
            tailEnv += ((std::abs (tl) + std::abs (tr)) * 3.0 - tailEnv) * 0.0006;
            omHollow = std::min (1.0, tailEnv);
            omHunger = std::min (1.0, hungerEnv / 0.9);
        }
    };


    // The Echo (delay): each repeat is a ghost that ages (drifts in pitch, dulls, breaks up).
    // Ghosts spawn on hits only (Spawn above 0); the feedback loop does the ageing.
    struct EchoInv
    {
        sk::Ring ringL, ringR;
        sk::Shifter shL, shR;
        sk::Lp1 lpL, lpR;
        sk::Env fast, slow;
        sk::Rng rng;
        double sr = 48000.0, win = 1440.0;
        double Tcur = 15000.0, Tt = 15000.0, fb = 0.5, drift = 0.2, decayN = 0.3, spawnN = 0.3, mix = 0.4, lifeS = 3.0;
        double gate = 1.0, holdoff = 0.0, winLeft = 0.0, ts = 10.0, envOut = 0.0;
        double rotIn = 0.0;                                   // from the Decay Binding
        double omGhosts = 0.0, omAge = 0.0;

        void prepare (double s)
        {
            sr = s; win = 0.03 * s;
            const int n = (int) (1.7 * s) + 4096;
            ringL.init (n); ringR.init (n);
            shL.setWindow (win); shR.setWindow (win);
            fast.set (s, 0.001, 0.05); slow.set (s, 0.02, 0.4);
            reset();
        }
        void seed (uint32_t s) { rng.seed (s ^ 0x5EEDu); }
        void reset()
        {
            ringL.clear(); ringR.clear();
            fast.v = slow.v = 0.0;
            gate = 1.0; winLeft = 0.0; holdoff = 0.0; ts = 10.0; envOut = 0.0;
            lpL.s = lpR.s = 0.0; shL.phi = 0.0; shR.phi = 0.5;
            Tcur = Tt; omGhosts = omAge = 0.0;
        }
        void control (const double* e, const Clock& clk = Clock())
        {
            // Sync not Free: the delay time is a beat division of the shared clock (halved until it fits the ring)
            Tt = clk.seconds ((int) std::lround (e[pEcSync]), e[pEcTime] * 0.001) * sr;
            while (Tt > 1.6 * sr) Tt *= 0.5;
            spawnN = nrm (e, pEcSpawn);
            const double lifeN = nrm (e, pEcLife);
            lifeS = 0.4 + 9.0 * lifeN * lifeN;
            fb = clampd (std::exp (std::log (0.01) * (Tt / sr) / lifeS), 0.05, 0.94);
            drift = nrm (e, pEcDrift);
            decayN = clampd (nrm (e, pEcDecay) + 0.5 * rotIn, 0.0, 1.0);
            mix = nrm (e, pEcMix);
            lpL.c = lpR.c = sk::lpCoef (16000.0 * std::pow (0.1, decayN), sr);
            shL.setCents (drift * 45.0); shR.setCents (-drift * 45.0);
        }
        inline void process (double& l, double& r)
        {
            const double m = 0.5 * (l + r);
            const double f = fast.process (m), sl = slow.process (m);
            holdoff -= 1.0; ts += 1.0 / sr;
            double target = 1.0;
            if (spawnN >= 0.02)
            {
                if (holdoff <= 0.0 && f > 0.004 && f > sl * (1.2 + spawnN * 3.5)) { winLeft = 0.14 * sr; holdoff = 0.08 * sr; ts = 0.0; }
                target = winLeft > 0.0 ? 1.0 : 0.0;
                if (winLeft > 0.0) winLeft -= 1.0;
            }
            else ts = 0.0;
            gate += (target - gate) * 0.01;

            Tcur += (Tt - Tcur) * 0.0004;
            const double base = std::max (8.0, Tcur - 0.5 * win);
            double aL = ringL.read (Tcur), aR = ringR.read (Tcur);
            const double b = std::min (1.0, drift * 8.0);
            if (b > 0.001)
            {
                aL = aL * (1.0 - b) + shL.process (ringL, base) * b;
                aR = aR * (1.0 - b) + shR.process (ringR, base) * b;
            }
            aL = lpL.process (aL); aR = lpR.process (aR);
            const double nz = decayN * 0.5;
            aL = aL * (1.0 - nz) + nz * rng.bip() * std::abs (aL) * 2.0;
            aR = aR * (1.0 - nz) + nz * rng.bip() * std::abs (aR) * 2.0;
            const double rg = 1.0 + 3.0 * rotIn;
            aL = std::tanh (aL * rg) / rg; aR = std::tanh (aR * rg) / rg;

            ringL.push (l * gate + aR * fb);
            ringR.push (r * gate + aL * fb);

            envOut += (std::abs (aL) + std::abs (aR) - envOut) * 0.0003;
            omGhosts = std::min (1.0, envOut * 4.0);
            omAge = clampd (ts / (lifeS * 0.6), 0.0, 1.0);
            l = aL * 1.2; r = aR * 1.2;
        }
    };


    // Decay (distortion): the transfer curve is damaged by the sound that passes through it.
    //  pCoMode: Curve (the damaged curve), Bits (bit-depth + sample-rate reduction, pCoCrush), Circuit (circuit-bend: a seeded
    //  random walk of the transfer curve plus gated noise bursts, driven by Rot), Fold (west-coast wavefolder, pCoFold),
    //  Mangle (2-band split at 400 Hz, compression-like saturation per band). pCoBias offsets the input before the shaper
    //  (an asymmetry; Fold folds around it). Rot/Purify/Tone/Mix and the rotAdd hook work in every mode.
    struct CorrInv
    {
        double rotAdd = 0.0;                                    // 0..1, from the Rend Binding: added to the rot

        static constexpr int NT = 129;
        float tab[NT] {};
        double patA[NT] {}, patB[NT] {}, walk[NT] {};
        sk::Biquad toneL, toneR;
        sk::Env lvl;
        sk::Rng rng, rngN;
        double sr = 48000.0, pre = 1.0, comp = 1.0, rot = 0.0, rotRate = 0.35, purify = 0.2, mix = 1.0, phase = 0.0, spark = 0.0;
        double omRot = 0.0, omSpark = 0.0;
        bool purifyNow = false;
        int tick = 0;
        // modes
        int mode = 0, lastMode = 0;
        double bias = 0.0, crush = 0.5, fold = 0.5;
        double bitLevels = 64.0, holdStep = 0.1, holdCnt[2] {}, holdVal[2] {}, jitter = 0.0;    // Bits
        double burstLeft = 0.0, burstAmp = 0.0, gateN = 0.0;                                      // Circuit
        sk::Biquad xoL, xoR;                                                                      // Mangle
        double envLo[2] {}, envHi[2] {}, dLo = 1.0, dHi = 1.0, eA = 0.9, eR = 0.99;
        double dcX[2] {}, dcY[2] {};                                                              // DC blocker, used when Bias is set

        void prepare (double s) { sr = s; lvl.set (s, 0.002, 0.2); eA = sk::timeCoef (0.002, s); eR = sk::timeCoef (0.05, s); seed (1u); reset(); }
        void seed (uint32_t s)
        {
            rng.seed (s ^ 0xC0DEu);
            for (auto* pat : { patA, patB })
            {
                double ph[6], am[6];
                for (int h = 0; h < 6; ++h) { ph[h] = rng.uni() * sk::twoPi; am[h] = rng.range (0.4, 1.0) / (1.0 + 0.6 * h); }
                double mx = 1e-9;
                for (int i = 0; i < NT; ++i)
                {
                    const double x = (i - 64) / 64.0;
                    double v = 0.0;
                    for (int h = 0; h < 6; ++h) v += am[h] * std::sin (sk::pi * (h + 1) * x * 1.3 + ph[h]);
                    pat[i] = v; mx = std::max (mx, std::abs (v));
                }
                for (int i = 0; i < NT; ++i) pat[i] /= mx;
            }
            rngN.seed (s ^ 0xB10Cu);
            for (auto& w : walk) w = 0.0;
            build();
        }
        void reset()
        {
            lvl.v = 0.0; rot = 0.0; spark = 0.0; toneL.reset(); toneR.reset(); omRot = omSpark = 0.0;
            holdCnt[0] = holdCnt[1] = 1.0; holdVal[0] = holdVal[1] = 0.0; burstLeft = 0.0; gateN = 0.0;
            xoL.reset(); xoR.reset(); envLo[0] = envLo[1] = envHi[0] = envHi[1] = 0.0; dcX[0] = dcX[1] = dcY[0] = dcY[1] = 0.0;
            build();
        }
        void build()
        {
            const double m = 0.5 + 0.5 * std::sin (phase);
            const double t18 = std::tanh (1.8);
            for (int i = 0; i < NT; ++i)
            {
                const double x = (i - 64) / 64.0;
                double y;
                if (mode == 2)       // Circuit: the curve wanders (seeded random walk, a little smoothing along the curve)
                {
                    const double w = (walk[std::max (0, i - 1)] + 2.0 * walk[i] + walk[std::min (NT - 1, i + 1)]) * 0.25;
                    y = std::tanh (1.8 * x) / t18 * (1.0 - 0.25 * rot) + w * (0.15 + 0.85 * rot) * 0.9;
                }
                else
                {
                    y = std::tanh (1.8 * x) / t18 * (1.0 - 0.35 * rot) + rot * 0.55 * (patA[i] * (1.0 - m) + patB[i] * m);
                    if (rot > 0.65) y = std::sin (y * (1.0 + (rot - 0.65) * 9.0) * 1.2);
                }
                tab[i] = (float) clampd (y, -1.2, 1.2);
            }
        }
        void control (const double* e, const Clock& clk = Clock())
        {
            const double dt = kCtl / sr;
            pre = 1.0 + nrm (e, pCoDrive) * 14.0;
            comp = 1.0 / std::pow (pre, 0.35);
            rotRate = nrm (e, pCoRot); purify = nrm (e, pCoPurify); mix = nrm (e, pCoMix);
            mode = std::max (0, std::min (4, (int) std::lround (e[pCoMode])));
            bias = e[pCoBias] * 0.005; crush = nrm (e, pCoCrush); fold = nrm (e, pCoFold);
            const double hz = 1200.0 * std::pow (16.0, nrm (e, pCoTone));
            toneL.lowpass (sr, hz, 0.7071);
            toneR.b0 = toneL.b0; toneR.b1 = toneL.b1; toneR.b2 = toneL.b2; toneR.a1 = toneL.a1; toneR.a2 = toneL.a2;
            const double lv = std::min (1.0, lvl.v * 4.0);
            rot += (rotRate * lv * 0.25 - (purify * (1.0 - lv) * 0.15 + purify * 0.004) + rotAdd * 0.6) * dt;
            if (purifyNow) { rot = 0.0; purifyNow = false; }
            rot = clampd (rot, 0.0, 1.0);
            phase += 0.3 * dt; if (phase > sk::twoPi) phase -= sk::twoPi;
            if (mode != lastMode) { lastMode = mode; build(); }
            if (mode == 1)           // Bits: bit depth 12 .. 2 (Rot takes up to 2 more), sample rate sr .. sr / 25
            {
                const double bits = std::max (1.5, 12.0 - 10.0 * crush - 2.0 * rot);
                bitLevels = std::pow (2.0, bits - 1.0);
                holdStep = 1.0 / (1.0 + std::pow (crush, 1.5) * 24.0 * (1.0 + 0.5 * rot));
                jitter = 0.5 * rot;
            }
            else if (mode == 2)      // Circuit: walk the curve, start and stop noise bursts (more of them as it rots)
            {
                for (int i = 0; i < NT; ++i)
                {
                    walk[i] += rng.bip() * 0.02 * (0.4 + rot) - walk[i] * 0.003;
                    walk[i] = clampd (walk[i], -1.0, 1.0);
                }
                if (burstLeft <= 0.0 && rng.uni() < (0.7 + 6.0 * rot) * dt)
                {
                    burstLeft = rng.range (0.004, 0.04) * sr; burstAmp = rng.range (0.1, 0.45) * (0.25 + rot);
                }
                gateN = std::min (1.0, lvl.v * 8.0);
            }
            else if (mode == 4)      // Mangle: bands, drives
            {
                xoL.lowpass (sr, 400.0, 0.7071);
                xoR.b0 = xoL.b0; xoR.b1 = xoL.b1; xoR.b2 = xoL.b2; xoR.a1 = xoL.a1; xoR.a2 = xoL.a2;
                dLo = 1.0 + 0.6 * (pre - 1.0) * (1.0 + 0.5 * rot);
                dHi = 1.0 + 1.0 * (pre - 1.0) * (1.0 + 1.5 * rot);
            }
            if ((++tick & 3) == 0) build();
        }
        inline double shape (double x) const
        {
            const double u = (clampd (x, -1.0, 1.0) + 1.0) * 64.0;
            const int i = std::min (127, (int) u);
            const double fr = u - i;
            return tab[i] * (1.0 - fr) + tab[i + 1] * fr;
        }
        // the non-Curve shapers (one channel; c = 0 left, 1 right)
        inline double shapeMode (double x, int c)
        {
            switch (mode)
            {
                case 1:   // Bits
                {
                    holdCnt[c] += holdStep;
                    if (holdCnt[c] >= 1.0)
                    {
                        holdCnt[c] -= 1.0;
                        if (jitter > 0.0) holdCnt[c] -= jitter * 0.5 * rngN.uni();
                        holdVal[c] = std::round (clampd (x, -1.0, 1.0) * bitLevels) / bitLevels;
                    }
                    return holdVal[c];
                }
                case 2:   // Circuit
                {
                    double v = x;
                    if (burstLeft > 0.0) v += rngN.bip() * burstAmp * gateN;
                    return shape (v);
                }
                case 3:   // Fold
                {
                    const double k = 1.0 + 3.5 * fold * (1.0 + 0.8 * rot);
                    return 0.8 * sk::sin01 (x * k * 0.25);
                }
                default:  // Mangle
                {
                    const double lo = (c ? xoR : xoL).process (x), hi = x - lo;
                    envLo[c] = std::abs (lo) > envLo[c] ? eA * envLo[c] + (1.0 - eA) * std::abs (lo) : eR * envLo[c] + (1.0 - eR) * std::abs (lo);
                    envHi[c] = std::abs (hi) > envHi[c] ? eA * envHi[c] + (1.0 - eA) * std::abs (hi) : eR * envHi[c] + (1.0 - eR) * std::abs (hi);
                    const double yl = std::tanh (lo * dLo / (0.5 + envLo[c] * dLo));
                    const double yh = std::tanh (hi * dHi / (0.5 + envHi[c] * dHi));
                    return (yl + yh) * 0.6;
                }
            }
        }
        inline double dcBlock (double x, int c)
        {
            const double y = x - dcX[c] + 0.9975 * dcY[c];
            dcX[c] = x; dcY[c] = y;
            return y;
        }
        inline void process (double& l, double& r)
        {
            lvl.process (std::max (std::abs (l), std::abs (r)));
            const double xl = l * pre, xr = r * pre;
            spark += ((std::abs (xl) > 1.0 || std::abs (xr) > 1.0 ? 1.0 : 0.0) - spark) * 0.002;
            // silence in = silence out: the curve of a rotted Decay (and any Bias) is not zero at 0, so below about -66 dB of input
            // the shaped signal fades out (full level whenever there is sound, so the 1.1.1 curve is unchanged then)
            const double live = std::min (1.0, lvl.v * 2000.0);
            double yl, yr;
            if (mode == 0 && bias == 0.0)
            {
                yl = toneL.process (shape (xl) * comp * live); yr = toneR.process (shape (xr) * comp * live);     // 1.1.1 path
            }
            else
            {
                if (burstLeft > 0.0) burstLeft -= 1.0;
                double sl, sr2;
                if (mode == 0) { sl = shape (xl + bias); sr2 = shape (xr + bias); }
                else { sl = shapeMode (xl + bias, 0); sr2 = shapeMode (xr + bias, 1); }
                sl *= comp * live; sr2 *= comp * live;
                if (bias != 0.0) { sl = dcBlock (sl, 0); sr2 = dcBlock (sr2, 1); }
                yl = toneL.process (sl); yr = toneR.process (sr2);
            }
            l = yl; r = yr;
            omRot = rot; omSpark = std::min (1.0, spark * 1.5);
        }
    };


    // The Many (chorus): a choir with personalities.
    struct ManyInv
    {
        static constexpr int NV = 8;
        struct Voice { double phase = 0, rate = 0.3, depth = 2.0, base = 16.0, lag = 0.5, drift = 0.0, gain = 0.0, pl = 0.7, pr = 0.7, wander = 1.0; };
        sk::Ring ring;
        std::array<Voice, NV> v;
        sk::Rng rng;
        sk::Env dens;
        double sr = 48000.0, voicesN = 0.6, unrest = 0.4, spread = 0.7, lagN = 0.3, mix = 0.5, act = 4.0;
        // Harmonise: each voice takes a scale degree (a pitch ratio, +-12 semitones) through its own sk::Shifter on the mid ring
        std::array<sk::Shifter, NV> sh;
        double harm = 0.0, detCents = 0.0;
        double semi[NV] {};                                     // the semitone offset of each voice (key + scale degree)
        static constexpr double kScales[6][NV] = {              // Chantry 2: the voices sing a chord of the scale (they took its first eight notes, a cluster)
            { 0, -12, 7, 12, 3, -5, 0, 15 }, { 0, -12, 7, 12, 4, -5, 0, 16 }, { 0, -12, 7, 10, 3, -5, 0, 14 },
            { 0, -12, 7, 12, -5, 0, 19, -12 }, { 0, -12, 8, 12, 4, -4, 0, 18 }, { 0, -12, 6, 12, 1, -6, 0, 11 } };
        double shardsIn = 0.0;                                  // from the Fragmentation Binding
        double omCrowd = 0.0, omUnrest = 0.0;

        void prepare (double s) { sr = s; ring.init ((int) (0.1 * s) + 64); dens.set (s, 0.01, 0.4); seed (1u); reset(); }
        void seed (uint32_t s)
        {
            rng.seed (s ^ 0xFA11u);
            for (int i = 0; i < NV; ++i)
            {
                auto& x = v[(size_t) i];
                x.phase = rng.uni(); x.rate = rng.range (0.12, 1.1); x.depth = rng.range (1.0, 3.5);
                x.base = rng.range (11.0, 26.0); x.lag = rng.uni(); x.wander = rng.range (0.4, 1.6);
                x.drift = 0.0; x.gain = 0.0;
            }
        }
        void reset()
        {
            ring.clear(); dens.v = 0.0; for (auto& x : v) { x.gain = 0.0; x.drift = 0.0; } omCrowd = omUnrest = 0.0;
            for (int i = 0; i < NV; ++i) { sh[(size_t) i].phi = (double) i / NV; sh[(size_t) i].setWindow (0.025 * sr); }
        }
        void control (const double* e, const Clock& clk = Clock())
        {
            voicesN = nrm (e, pMnVoices); lagN = nrm (e, pMnLag); spread = nrm (e, pMnSpread); mix = nrm (e, pMnMix);
            harm = nrm (e, pMnHarm);
            if (harm > 0.0005)
            {
                const int sc = std::max (0, std::min (5, (int) std::lround (e[pMnScale])));
                detCents = e[pMnDetune];
                for (int i = 0; i < NV; ++i)
                {
                    double st = kScales[sc][i];
                    
                    
                    semi[i] = st;
                }
            }
            unrest = clampd (nrm (e, pMnUnrest) + 0.5 * shardsIn, 0.0, 1.0);
            const double target = 1.0 + voicesN * 7.0 + 3.0 * shardsIn;
            act = std::min ((double) NV, target * (0.55 + 0.45 * std::min (1.0, dens.v * 5.0)));
            double drifts = 0.0;
            for (int i = 0; i < NV; ++i)
            {
                auto& x = v[(size_t) i];
                x.drift += (rng.bip() * unrest * 0.9 * x.wander - x.drift * 0.03);
                x.drift = clampd (x.drift, -4.0, 4.0);
                if (harm > 0.0005)       // slow detune drift (cents), then the voice pitch
                    sh[(size_t) i].setCents (semi[i] * 100.0 + detCents * (0.6 * sk::sin01 (x.phase * 0.37 + 0.13 * i) + 0.4 * (2.0 * x.lag - 1.0) + 0.25 * x.drift / 4.0));
                drifts += std::abs (x.drift);
                const double side = (i & 1) ? 1.0 : -1.0;
                const double p = side * spread * (0.25 + 0.75 * (double) (i / 2) / 3.0);
                x.pl = std::cos ((p + 1.0) * sk::pi * 0.25); x.pr = std::sin ((p + 1.0) * sk::pi * 0.25);
            }
            omCrowd = act / NV;
            omUnrest = std::min (1.0, 0.6 * unrest + drifts / (NV * 4.0));
        }
        inline void process (double& l, double& r)
        {
            const double m = 0.5 * (l + r);
            dens.process (m);
            ring.push (m);
            double wl = 0.0, wr = 0.0;
            for (int i = 0; i < NV; ++i)
            {
                auto& x = v[(size_t) i];
                const double tg = std::max (0.0, std::min (1.0, act - (double) i));
                x.gain += (tg - x.gain) * 0.0005;
                if (x.gain < 0.001) continue;
                x.phase += x.rate * (1.0 + unrest) / sr; if (x.phase >= 1.0) x.phase -= 1.0;
                const double ms = x.base + x.lag * lagN * 14.0 + x.depth * (0.5 + unrest) * std::sin (sk::twoPi * x.phase) + x.drift;
                const double dl = std::max (1.0, ms * 0.001 * sr);
                double s;
                if (harm > 0.0005)
                {
                    auto& shv = sh[(size_t) i];
                    s = (ring.read (dl) * (1.0 - harm) + shv.process (ring, std::max (2.0, dl - 0.5 * shv.win)) * harm) * x.gain;
                }
                else s = ring.read (dl) * x.gain;
                wl += s * x.pl; wr += s * x.pr;
            }
            const double norm = 1.0 / std::sqrt (std::max (1.0, act));
            l = wl * norm; r = wr * norm;
        }
    };


    // Fragmentation (granular): grains from the input, or from the Echo's ghosts.
    //  pFgReverse: chance (0..100%) that a grain plays backwards. pFgFreeze: stop writing new input into the source rings so grains
    //  keep reading the frozen material (faded over ~50 ms). pFgScramble: chance that a grain starts anywhere in the whole buffer.
    struct FragInv
    {
        double densityAdd = 0.0;                                // 0..1, from the Stammer Binding: each repeat feeds grains (raises the grain rate, up to x3)

        static constexpr int NG = 16;
        struct Grain { bool on = false; double t = 0, len = 1, d0 = 0, d = 0, ratio = 1, gl = 0.7, gr = 0.7; bool echo = false, rev = false; };
        sk::Ring ringL, ringR;
        std::array<Grain, NG> g;
        sk::Rng rng;
        const sk::Ring* lastL = nullptr; const sk::Ring* lastR = nullptr; int lastPos = -1;
        const sk::Ring* echoL = nullptr;                        // Echo Binding
        const sk::Ring* echoR = nullptr;
        double sr = 48000.0, srcN = 0.0, sizeMs = 100.0, rate = 12.0, scatter = 0.4, pitchSt = 0.0, mix = 0.35, spawnIn = 0.0, norm = 0.5, envW = 0.0;
        double revN = 0.0, scrN = 0.0, fz = 0.0, fzTarget = 0.0, fzC = 0.001;
        double omShards = 0.0, omSpill = 0.0;

        void prepare (double s) { sr = s; ringL.init ((int) (1.6 * s) + 1024); ringR.init ((int) (1.6 * s) + 1024); fzC = 1.0 - sk::timeCoef (0.0167, s); seed (1u); reset(); }
        void seed (uint32_t s) { rng.seed (s ^ 0x6A41u); }
        void reset() { ringL.clear(); ringR.clear(); for (auto& x : g) x.on = false; spawnIn = 0.0; envW = 0.0; omShards = omSpill = 0.0; fz = 0.0; }
        void control (const double* e, const Clock& clk = Clock())
        {
            srcN = nrm (e, pFgSource);
            const double sz = nrm (e, pFgSize), dn = nrm (e, pFgDensity);
            sizeMs = 15.0 + 400.0 * std::pow (sz, 1.6);
            rate = (4.0 + 60.0 * std::pow (dn, 1.5)) * (1.0 + 2.0 * clampd (densityAdd, 0.0, 1.0));
            scatter = nrm (e, pFgScatter); pitchSt = e[pFgPitch]; mix = nrm (e, pFgMix);
            revN = nrm (e, pFgReverse); scrN = nrm (e, pFgScramble); fzTarget = e[pFgFreeze] > 0.5 ? 1.0 : 0.0;
            norm = 0.9 / std::sqrt (std::max (1.0, rate * sizeMs * 0.001));
        }
        inline void spawn()
        {
            for (auto& x : g)
            {
                if (x.on) continue;
                x.on = true; x.t = 0.0;
                x.len = std::max (64.0, sizeMs * 0.001 * sr * rng.range (0.8, 1.2));
                x.echo = echoL != nullptr && rng.uni() < srcN;
                x.d0 = (0.02 + scatter * rng.uni() * 1.1) * sr + x.len * 0.5;
                x.ratio = std::pow (2.0, (pitchSt + scatter * rng.bip() * 5.0) / 12.0);
                const double p = scatter * rng.bip() * 0.9;
                x.gl = std::cos ((p + 1.0) * sk::pi * 0.25); x.gr = std::sin ((p + 1.0) * sk::pi * 0.25);
                x.rev = revN > 0.0 && rng.uni() < revN;          // (extra random draws only when these are set: defaults keep the 1.1.1 sequence)
                if (x.rev) x.d0 -= 0.5 * x.len;
                if (scrN > 0.0 && rng.uni() < scrN)              // start anywhere in the whole buffer
                {
                    const double maxD = (double) ringL.size * 0.9;
                    const double lo = 0.02 * sr + (x.rev ? 0.0 : std::max (2.0, (x.ratio - 1.0) * x.len + 2.0)) + (fz > 0.5 ? 0.15 * sr : 0.0);
                    double hi = maxD - (x.rev ? (1.0 + x.ratio) * x.len : std::max (0.0, 1.0 - x.ratio) * x.len);
                    if (hi < lo) hi = lo;
                    x.d0 = lo + (hi - lo) * rng.uni();
                }
                else if (fz > 0.5) x.d0 += 0.15 * sr;
                x.d = x.d0;
                return;
            }
        }
        inline void process (double& l, double& r)
        {
            double wstep = 1.0;                                  // how far the source rings advance per sample (0 while frozen)
            if (fz != fzTarget)
            {
                fz += (fzTarget - fz) * fzC;
                if (std::abs (fz - fzTarget) < 0.005) fz = fzTarget;
            }
            if (fz < 0.999) { const double wg = 1.0 - fz; ringL.push (l * wg); ringR.push (r * wg); }
            else wstep = 0.0;
            spawnIn -= 1.0;
            if (spawnIn <= 0.0) { spawn(); spawnIn = sr / rate * rng.range (0.7, 1.3); }
            double wl = 0.0, wr = 0.0;
            int active = 0;
            const double maxD = (double) ringL.size * 0.9;
            // the binding was switched off: its last grains play to their end from the echo's own buffer (this read a null pointer and crashed the host)
            if (echoL != nullptr) { lastL = echoL; lastR = echoR; }
            const bool echoMoves = lastL != nullptr && lastL->pos != lastPos;
            if (lastL != nullptr) lastPos = lastL->pos;
            for (auto& x : g)
            {
                if (! x.on) continue;
                if (x.echo && lastL == nullptr) { x.on = false; continue; }
                const double d = x.d;
                if (x.t >= x.len || d < 2.0 || d > maxD) { x.on = false; continue; }
                ++active;
                const double w = sk::hann01 (x.t / x.len);
                const sk::Ring& a = x.echo ? *lastL : ringL;
                const sk::Ring& b = x.echo ? *lastR : ringR;
                const double sl = a.read (d) * w, sr2 = b.read (d) * w;
                wl += sl * x.gl;
                wr += sr2 * x.gr;
                x.t += 1.0;
                const double adv = x.echo ? (echoMoves || echoL != nullptr ? 1.0 : 0.0) : wstep;
                x.d += x.rev ? x.ratio + adv : adv - x.ratio;
            }
            wl *= norm; wr *= norm;
            envW += ((std::abs (wl) + std::abs (wr)) * 2.0 - envW) * 0.001;
            omShards = std::min (1.0, (double) active / NG * 1.5);
            omSpill = std::min (1.0, envW);
            l = wl * 1.8; r = wr * 1.8;
        }
    };


    // Aether (shimmer reverb): an Fdn8 tail with a pitch shifter (sk::Shifter, +interval) in its feedback, so each pass climbs.
    //  pAeInterval: Octave, Fifth, Octave + Fifth, Two Octaves. pAeRise: shifted feedback amount. pAeShine: level of the shifted
    //  tail in the output. pAeDecay, pAeSize, pAeDark: the usual reverb controls. pAePre: pre-delay ms. pAeWidth: stereo width.
    //  Must stay stable at Rise 100, Decay 100 (cap the loop gain below 1). Hooks: riseAdd (0..1) adds to Rise (the Void's
    //  Hollow Omen and the Stillness Hold Omen are added by the engine).
    //  Omens: om[0] = Rise (shifted energy), om[1] = Glow (tail level).
    //  Loop gain: the Fdn input is scaled so its tail has about the input's level whatever Decay is (energy of the impulse
    //  response of the 8 lines, measured, is about 0.26 * rt60^0.6 * (0.6 / size)^0.6); the shifted feedback is then added at an energy gain of at most
    //  0.84 per pass, and goes through a tanh (so nothing can run away).
    struct AetherInv
    {
        double om[2] {};
        double riseAdd = 0.0;

        sk::Fdn8 fdn;
        sk::Ring pre, tailL, tailR;
        sk::Shifter shL, shR;
        double sr = 48000.0, preS = 960.0, inGain = 0.01, riseG = 0.5, shine = 0.5, width = 1.0, mix = 0.4, fb = 0.0;
        double envS = 0.0, envT = 0.0, dither = 1.0e-16;
        double riseN = 0.5, ratio = 2.0, hpS = 0.0, fbLp = 0.0, hpC = 0.03, lpC = 0.4;

        void prepare (double s)
        {
            sr = s; hpC = 1.0 - sk::lpCoef (250.0, s); lpC = 1.0 - sk::lpCoef (7000.0, s);
            fdn.prepare (s, 2.5, 0xAE7E4u);
            pre.init ((int) (0.21 * s) + 8);
            tailL.init ((int) (0.12 * s) + 64); tailR.init ((int) (0.12 * s) + 64);
            shL.setWindow (0.06 * s); shR.setWindow (0.06 * s);
            reset();
        }
        void reset()
        {
            fdn.reset(); pre.clear(); tailL.clear(); tailR.clear();
            shL.phi = 0.0; shR.phi = 0.5; fb = 0.0; hpS = fbLp = 0.0; envS = envT = 0.0; om[0] = om[1] = 0.0; dither = 1.0e-16;
        }
        void seed (uint32_t) {}
        void control (const double* e, const Clock& clk = Clock())
        {
            (void) clk;
            static const double iv[4] = { 2.0, 1.5, 3.0, 4.0 };
            ratio = iv[std::max (0, std::min (3, (int) std::lround (e[pAeInterval])))];
            shL.setRatio (ratio); shR.setRatio (ratio);
            riseN = clampd (nrm (e, pAeRise) + riseAdd, 0.0, 1.0); riseG = riseN * 0.75;
            shine = nrm (e, pAeShine); mix = nrm (e, pAeMix);
            width = 1.5 * nrm (e, pAeWidth);
            preS = e[pAePre] * 0.001 * sr;
            const double dec = nrm (e, pAeDecay), size = 0.6 + 1.6 * nrm (e, pAeSize);
            const double rt60 = 0.6 * std::pow (25.0, dec);                 // 0.6 s .. 15 s
            fdn.set (size, rt60, 16000.0 * std::pow (0.1, nrm (e, pAeDark)), 1.0);
            // lines of length scale `size` lose more per second when short: the energy of the tail response still goes as rt60 * sr
            inGain = 0.45 / std::sqrt (0.26 * std::pow (rt60, 0.6) * std::pow (0.6 / size, 0.6));
        }
        inline void process (double& l, double& r)
        {
            const double m = 0.5 * (l + r);
            pre.push (m);
            const double x = preS >= 1.0 ? pre.read (preS) : m;
            dither = -dither;
            double tl, tr;
            fdn.process (inGain * (x + riseG * fb) + dither, tl, tr);
            tailL.push (tl); tailR.push (tr);
            const double sL = shL.process (tailL, 32.0), sR = shR.process (tailR, 32.0);
            // the feedback loses lows (a low resonance of the tail would otherwise ring up) and highs
            const double fi = 0.5 * (sL + sR);
            hpS += (fi - hpS) * hpC; fbLp += ((fi - hpS) - fbLp) * lpC;
            fb = std::tanh (fbLp);
            envS += (std::abs (sL) + std::abs (sR) - envS) * 0.0005;
            envT += (std::abs (tl) + std::abs (tr) - envT) * 0.0005;
            const double sg = shine * (0.4 + 0.6 * riseN);          // Rise also lifts the shifted tail in the output
            double wl = tl * (1.0 - 0.35 * shine) + sL * sg * 1.1, wr = tr * (1.0 - 0.35 * shine) + sR * sg * 1.1;
            const double md = 0.5 * (wl + wr), sd = 0.5 * (wl - wr) * width;
            wl = (md + sd) * 1.4; wr = (md - sd) * 1.4;
            l = wl; r = wr;
            om[0] = std::min (1.0, envS * 2.0); om[1] = std::min (1.0, envT * 2.0);
        }
    };


    // Resonators: eight tuned resonators (sk::Resonator or equivalent) in a key (pRsKey) and scale (pRsScale), spread over
    //  octaves by pRsSpread, detuned by pRsDetune. pRsBody: Bell (inharmonic partial ratios), Chamber (harmonic series, long),
    //  Strings (octaves and fifths, plucked-string damping). pRsRing: decay time, pRsDamp: high-frequency loss. pRsExcite: how
    //  strongly hits in the input excite them (an envelope jump injects an impulse). Hook: exciteIn (0..1, the Clang Ring Omen)
    //  injects excitation. Must be stable at maximum Ring.
    //  Omens: om[0] = Ring (resonator energy), om[1] = Glow (a slow average of it).
    //  Built from 8 notes x (the note + two body partials) two-pole resonators (r < 1 always: decay at most 8 s). The input also
    //  feeds them continuously at unit white-noise gain; hits inject impulses on top.
    struct ResonInv
    {
        double om[2] {};
        double exciteIn = 0.0;

        static constexpr int NN = 8, NM = 3, NR = NN * NM;
        struct Mode { double c1 = 0, c2 = 0, y1 = 0, y2 = 0, bIn = 0, bImp = 0, og = 0; };
        std::array<Mode, NR> md;
        double pl[NN] {}, pr[NN] {}, rnd[NN] {};
        sk::Rng rng;
        sk::Env fast, slow;
        double sr = 48000.0, holdoff = 0.0, excite = 0.5, mix = 0.4, feed = 0.35, envW = 0.0, glow = 0.0;
        double cache[8] { -1, -1, -1, -1, -1, -1, -1, -1 };
        bool dirty = true;

        static constexpr double kScales[6][NN] = {
            { 0, 2, 3, 5, 7, 8, 10, 12 }, { 0, 2, 4, 5, 7, 9, 11, 12 }, { 0, 2, 3, 5, 7, 9, 10, 12 },
            { 0, 7, 12, 14, 19, 21, 24, 26 }, { 0, 2, 4, 6, 8, 10, 12, 14 }, { 0, 1, 2, 3, 4, 5, 6, 7 } };

        void prepare (double s)
        {
            sr = s; fast.set (s, 0.001, 0.05); slow.set (s, 0.02, 0.4);
            seed (1u); reset();
        }
        void seed (uint32_t s)
        {
            rng.seed (s ^ 0x4E50u);
            for (auto& x : rnd) x = rng.bip();
            for (int i = 0; i < NN; ++i)
            {
                const double side = (i & 1) ? 1.0 : -1.0, p = side * (0.2 + 0.7 * (double) (i / 2) / 3.0);
                pl[i] = std::cos ((p + 1.0) * sk::pi * 0.25); pr[i] = std::sin ((p + 1.0) * sk::pi * 0.25);
            }
            dirty = true; for (auto& c : cache) c = -1.0;
        }
        void reset()
        {
            for (auto& m : md) m.y1 = m.y2 = 0.0;
            fast.v = slow.v = 0.0; holdoff = 0.0; envW = glow = 0.0; om[0] = om[1] = 0.0;
        }
        void control (const double* e, const Clock& clk = Clock())
        {
            (void) clk;
            excite = nrm (e, pRsExcite); mix = nrm (e, pRsMix);
            feed = 0.35 + 1.0 * clampd (exciteIn, 0.0, 1.0);
            const double key = e[pRsKey], sc = e[pRsScale], body = e[pRsBody], ring = e[pRsRing], damp = e[pRsDamp], spr = e[pRsSpread], det = e[pRsDetune];
            const double now[8] = { key, sc, body, ring, damp, spr, det, sr };
            bool same = true;
            for (int i = 0; i < 8; ++i) if (now[i] != cache[i]) same = false;
            if (same) return;
            for (int i = 0; i < 8; ++i) cache[i] = now[i];

            const int sci = std::max (0, std::min (5, (int) std::lround (sc))), bi = std::max (0, std::min (2, (int) std::lround (body)));
            static const double ratios[3][2] = { { 2.76, 5.40 }, { 2.0, 3.0 }, { 2.0, 3.0 } };          // Bell, Chamber, Strings
            static const double gains[3][2]  = { { 0.55, 0.30 }, { 0.50, 0.35 }, { 0.45, 0.30 } };
            static const double dscale[3][2] = { { 0.55, 0.30 }, { 0.90, 0.75 }, { 0.45, 0.25 } };       // partial decay relative to the note's
            const double ringS = 0.1 * std::pow (80.0, nrm (e, pRsRing)) * (bi == 1 ? 1.5 : 1.0);          // 0.1 s .. 8 s (Chamber up to 12 s)
            const double dampN = nrm (e, pRsDamp), spreadN = nrm (e, pRsSpread), detN = nrm (e, pRsDetune);
            const double base = 48.0 + std::max (0.0, std::min (11.0, key));
            for (int i = 0; i < NN; ++i)
            {
                const int oct = (int) std::floor (spreadN * 3.0 * i / 7.0 + 1e-4);
                double note = base + kScales[sci][i] + 12.0 * oct + rnd[i] * detN * 0.25;   // detune in semitones: up to +-25 cents at 100 %
                while (note > 100.0) note -= 12.0;
                const double f0 = more::noteHz (note);
                for (int j = 0; j < NM; ++j)
                {
                    auto& m = md[(size_t) (i * NM + j)];
                    const double f = std::min (f0 * (j == 0 ? 1.0 : ratios[bi][j - 1]), 0.45 * sr);
                    // high-frequency loss: shorter decay for higher modes (strings lose their highs fastest)
                    const double loss = 1.0 / (1.0 + dampN * (bi == 2 ? 10.0 : 6.0) * f / 2000.0);
                    const double dec = std::max (0.03, ringS * (j == 0 ? 1.0 : dscale[bi][j - 1]) * loss);
                    const double rr = std::exp (-6.9078 / (dec * sr)), w = sk::twoPi * f / sr;
                    m.c1 = 2.0 * rr * std::cos (w); m.c2 = -rr * rr;
                    const double sw = std::sin (w);
                    m.bIn = sw * std::sqrt (2.0 * (1.0 - rr * rr));         // unit-variance output for unit white noise in
                    m.bImp = sw;                                            // a unit impulse rings at about 1
                    m.og = (j == 0 ? 1.0 : gains[bi][j - 1]) * 0.35;
                }
            }
        }
        inline void process (double& l, double& r)
        {
            const double m = 0.5 * (l + r);
            const double f = fast.process (m), sl = slow.process (m);
            holdoff -= 1.0;
            double imp = 0.0;
            if (holdoff <= 0.0 && f > 0.004 && f > sl * 1.5)
            {
                holdoff = 0.03 * sr;
                imp = excite * (1.0 + clampd (exciteIn, 0.0, 1.0)) * std::min (1.0, (f - sl) * 6.0) * 0.5;
            }
            double wl = 0.0, wr = 0.0;
            const double xin = m * feed;
            for (int i = 0; i < NN; ++i)
            {
                double acc = 0.0;
                for (int j = 0; j < NM; ++j)
                {
                    auto& k = md[(size_t) (i * NM + j)];
                    double y = k.bIn * xin + k.bImp * imp + k.c1 * k.y1 + k.c2 * k.y2;
                    if (std::abs (y) < 1.0e-25) y = 0.0;
                    k.y2 = k.y1; k.y1 = y;
                    acc += y * k.og;
                }
                wl += acc * pl[i]; wr += acc * pr[i];
            }
            wl = std::tanh (wl * 1.4); wr = std::tanh (wr * 1.4);
            envW += ((std::abs (wl) + std::abs (wr)) - envW) * 0.0008;
            glow += (envW - glow) * 0.0002;
            om[0] = std::min (1.0, envW * 2.0); om[1] = std::min (1.0, glow * 2.0);
            l = wl; r = wr;
        }
    };


    // The Stammer (stutter): captures the last slice and repeats it.
    //  pStDiv: repeat length (kStamDivs, in beats via the clock, 1/4 .. 1/16T). pStSlice: portion of the division actually
    //  played (10..100%). pStPitch: pitch step per repeat in semitones (each repeat is one step higher or lower, wraps after 8).
    //  pStGate: depth of a gate across the slice. pStTrig: Always (stutters constantly) | On Hits (a hit starts a burst
    //  of repeats that lasts a few divisions) | Switch (pStSwitch on = stuttering). pStSwing swings every second repeat.
    //  pStUseSeq: the sequence decides which repeats sound: pStLen steps (16/32/48/64), bits of pStSeq0..3 (16 each),
    //  one step per division. Captures from a rolling 2 s buffer.
    //  Omens: om[0] = Repeat (phase within the current repeat 0..1, 0 when idle), om[1] = Stack (how many repeats in this burst / 8).
    //
    //  As built: repeats sit on the beat grid (division n starts at beat n * division, so they land exactly on the beat
    //  at any tempo); Always / Switch start playing at once from the matching offset inside the slice; On Hits waits for the next division boundary (so the slice contains the hit; the hit itself is heard in the dry). A burst is 8 repeats
    //  (Always / Switch re-capture every 8 repeats), On Hits bursts last about 2 beats (2..8 repeats). Sequence step =
    //  absolute division count mod steps. Switch off ends the burst at the end of the current repeat. While stuttering
    //  the output is dry * (1 - Mix) + stutter * Mix, rests of the sequence are silent stutter (dry * (1 - Mix) remains).
    //  Swing delays the odd repeats by up to a third of a division.
    struct StammerInv
    {
        double om[2] {};

        void prepare (double s)
        {
            sr = s;
            rl.init ((int) (2.0 * sr) + 16); rr.init ((int) (2.0 * sr) + 16);
            capMax = (int) (1.9 * sr);
            capL.assign ((size_t) capMax + 8, 0.0f); capR.assign ((size_t) capMax + 8, 0.0f);
            envF.set (s, 0.0008, 0.03);
            slowLp.c = sk::lpCoef (1.5, s);
            reset();
        }
        void reset()
        {
            rl.clear(); rr.clear();
            std::fill (capL.begin(), capL.end(), 0.0f); std::fill (capR.begin(), capR.end(), 0.0f);
            active = false; hitPending = false; rep = 0; repId = INT64_MIN; capLen = 16; ratio = 1.0; sinceVoice = 1 << 30; repOn = true;
            act = 0.0; hitCool = (int) (0.4 * sr); phaseNow = 0.0; stackOm = 0.0; om[0] = om[1] = 0.0;
            envF.v = 0.0; slowLp.s = 0.0; primed = false; hitReps = 4;
        }
        void seed (uint32_t) {}
        void control (const double* e, const Clock& clk)
        {
            static const int syncOf[6] = { 3, 4, 5, 6, 8, 9 };
            const int di = (int) clampd (std::lround (e[pStDiv]), 0, 5);
            bp = Clock::beatsPer (syncOf[di]);
            invBp = 1.0 / bp;
            bpm = clampd (clk.bpm, 20.0, 400.0);
            Dsec = bp * 60.0 / bpm;
            inc = bpm / (60.0 * sr);
            beatPos = clk.beat;
            slice = clampd (e[pStSlice] / 100.0, 0.1, 1.0);
            gate = nrm (e, pStGate);
            swing = nrm (e, pStSwing);
            mix = nrm (e, pStMix);
            trig = (int) clampd (std::lround (e[pStTrig]), 0, 2);
            swOn = e[pStSwitch] > 0.5;
            const double st = e[pStPitch];
            pitchStep = st;
            useSeq = e[pStUseSeq] > 0.5;
            seqLen = 16 * (1 + (int) clampd (std::lround (e[pStLen]), 0, 3));
            seqW[0] = (unsigned) std::lround (e[pStSeq0]); seqW[1] = (unsigned) std::lround (e[pStSeq1]);
            seqW[2] = (unsigned) std::lround (e[pStSeq2]); seqW[3] = (unsigned) std::lround (e[pStSeq3]);
            hitReps = (int) clampd (std::lround (2.0 / bp), 2, 8);
            if (! primed) { mixS = mix; sliceS = slice; gateS = gate; swingS = swing; primed = true; }
            om[0] = active ? phaseNow : 0.0;
            stackOm += ((active ? std::min (1.0, (double) (rep + 1) / 8.0) : 0.0) - stackOm) * 0.4;
            om[1] = stackOm;
        }
        inline void process (double& l, double& r)
        {
            const double inL = l, inR = r;
            rl.push (inL); rr.push (inR);
            const double m = 0.5 * (inL + inR);
            const double fast = envF.process (m);
            const double slow = slowLp.process (std::abs (m));
            mixS += (mix - mixS) * 0.004; sliceS += (slice - sliceS) * 0.004;
            gateS += (gate - gateS) * 0.004; swingS += (swing - swingS) * 0.004;
            beatPos += inc;
            if (hitCool > 0) --hitCool;
            ++sinceVoice;

            const double u = beatPos * invBp;
            const double pairF = std::floor (u * 0.5);
            const double x = u - 2.0 * pairF;
            const double split = 1.0 + 0.33 * swingS;
            const bool odd = x >= split;
            const long long id = (long long) pairF * 2 + (odd ? 1 : 0);
            const double ltU = odd ? x - split : x;
            const double lenU = odd ? 2.0 - split : split;
            if (id != repId) { repId = id; boundary(); }

            if (! active)
            {
                bool go = false;
                if (trig == 0) go = true;
                else if (trig == 2) go = swOn;
                else if (hitCool == 0 && fast > 2.5 * slow + 0.03) { hitPending = true; hitCool = (int) (0.15 * sr); }
                if (go) start();
            }

            double wl = 0.0, wr = 0.0;
            if (active)
            {
                const double lt = ltU * Dsec, len = lenU * Dsec;
                const double Sx = std::min (Dsec * sliceS, len);
                phaseNow = clampd (ltU / lenU, 0.0, 1.0);
                if (repOn && lt < Sx)
                {
                    const double rp = lt * sr * ratio;
                    if (rp < (double) (capLen - 3))
                    {
                        const double fi = std::min (1.0, (double) sinceVoice / (0.0015 * sr));
                        const double fo = std::min (1.0, (Sx - lt) / 0.002);
                        const double fo2 = std::min (1.0, ((double) (capLen - 3) - rp) / (ratio * 0.002 * sr));
                        const double xs = lt / Sx;
                        const double g = (1.0 - gateS * xs * std::sqrt (xs)) * fi * fo * fo2;
                        wl = tdet::readA (capL.data(), capLen, rp) * g;
                        wr = tdet::readA (capR.data(), capLen, rp) * g;
                    }
                }
            }
            act += ((active ? 1.0 : 0.0) - act) * 0.004;
            if (! active && act < 1.0e-5) { act = 0.0; return; }
            l = inL + act * (wl - inL); r = inR + act * (wr - inR);
        }

    private:
        double sr = 48000.0, bp = 0.5, invBp = 2.0, bpm = 120.0, Dsec = 0.25, inc = 0.0, beatPos = 0.0;
        double slice = 1, gate = 0, swing = 0, mix = 0.6, mixS = 0.6, sliceS = 1, gateS = 0, swingS = 0, pitchStep = 0;
        int trig = 1; bool swOn = false, useSeq = false; int seqLen = 64; unsigned seqW[4] {};
        sk::Ring rl, rr; std::vector<float> capL, capR; int capMax = 0, capLen = 16;
        sk::Env envF; sk::Lp1 slowLp;
        bool active = false, repOn = true, primed = false, hitPending = false; int rep = 0, hitReps = 4, hitCool = 0; long long repId = INT64_MIN;
        double ratio = 1.0, act = 0.0, phaseNow = 0.0, stackOm = 0.0; int sinceVoice = 0;

        void capture()
        {
            int n = (int) (Dsec * slice * sr);
            n = n < 16 ? 16 : (n > capMax ? capMax : n);
            capLen = n;
            const int base = rl.pos - n;
            for (int i = 0; i < n; ++i)
            {
                capL[(size_t) i] = rl.buf[(size_t) ((base + i) & rl.mask)];
                capR[(size_t) i] = rr.buf[(size_t) ((base + i) & rr.mask)];
            }
        }
        void setRatio()
        {
            const double sem = clampd (pitchStep * (double) (rep & 7), -24.0, 24.0);
            ratio = std::exp2 (sem / 12.0);
        }
        void setRepOn()
        {
            if (! useSeq) { repOn = true; return; }
            const int n = (int) (((repId % seqLen) + seqLen) % seqLen);
            repOn = (seqW[n >> 4] >> (n & 15)) & 1u;
        }
        void start()
        {
            active = true; rep = 0; sinceVoice = 0;
            capture(); setRatio(); setRepOn();
        }
        void boundary()
        {
            if (! active)
            {
                if (trig == 1 && hitPending) { hitPending = false; start(); }   // On Hits: the burst starts on the next repeat boundary, so the slice holds the hit
                return;
            }
            ++rep; sinceVoice = 0;
            bool want;
            if (trig == 0) want = true;
            else if (trig == 2) want = swOn;
            else want = rep < hitReps;
            if (! want) { active = false; return; }
            if (trig != 1 && rep >= 8) { rep = 0; capture(); }
            setRatio(); setRepOn();
        }
    };

} }
