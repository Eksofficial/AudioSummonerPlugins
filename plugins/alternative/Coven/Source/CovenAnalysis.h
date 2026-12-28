#pragma once

// Coven's View (what the editor reads), the verdict and its fixes. Plain C++.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "CovenParams.h"

namespace cov
{
    constexpr int kBands = 24;          // log-spaced, 20 Hz .. 20 kHz (0.415 octave each)
    constexpr int kLowBands = 10;       // bands with a centre under 400 Hz (coherence)
    constexpr int kMaxLayers = 8;       // layers a view lists
    inline double bandLo (int b) { return 20.0 * std::pow (1000.0, (double) b / kBands); }
    inline double bandCentre (int b) { return 20.0 * std::pow (1000.0, (b + 0.5) / kBands); }
    constexpr int kMudLo = 7, kMudHi = 10;   // 150 .. 475 Hz (centres 173 .. 411 Hz)
    constexpr int kSubTop = 3;               // bands 0..3: under 63 Hz

    enum Transport { tNone = 0, tSame = 1, tSidechain = 2 };
    inline const char* const kTransportNames[] = { "nobody", "same process", "sidechain" };

    enum Kind { kMud, kLowEnd, kTiming, kPhase, kNumKinds };
    inline const char* const kKindNames[kNumKinds] = { "Mud", "Low end", "Timing", "Phase" };

    struct LayerView
    {
        bool valid = false, self = false;
        int slot = -1, role = rCustom;
        float bandDb[kBands] = {};      // raw input level per band (dBFS, smoothed)
        float carveDb[kBands] = {};     // carve curve applied (dB, <= 0)
        float postDb[kBands] = {};      // estimated output: band + carve + low cut + gain
        float shiftMs = 0, lateMs = 0, lowCutHz = 0, loudDb = -120, gainDb = 0;
        float cancelHz = 0, cancelPostDb = 0, mudPostDb = 0, subPostDb = -120, othersSubDb = -120;
        float cancelFoundDb = 0, lowCorrFound = 0;
        int polarity = 1, cancelWith = -1;
        float lossDb = 0; bool lossKnown = false;   // loudness this layer lost in Coven (K-weighted, measured; > 0 = quieter)
        uint8_t found = 0, still = 0;   // bit k = kind k (raw, before the verdict's hold times)
    };

    struct View
    {
        int role = rCustom, group = 1, link = linkAuto, transport = tNone;
        int seen = 1;                   // layers in the stack this instance sees, itself included (Master: layers only)
        bool master = false, anchor = false, registry = false, scBus = false, scSignal = false;

        // this layer against the others (Master: meDb = its input, the stack)
        float meDb[kBands] = {}, othersDb[kBands] = {}, sumDb[kBands] = {};
        float carveDb[kBands] = {};     // applied carve curve
        float overlap[kBands] = {};     // 0..1: 1 = this layer and the others are equally loud in the band
        float buildupDb[kBands] = {};   // 10 log10 (sum / loudest): 0 = one owns the band (Master: over the layers)
        float mudDb = 0, mudPostDb = 0; // layer: dB it adds to the others in 150-475 Hz, before / after the carve; Master: the stack's buildup there
        int mudWith = -1;               // role of the loudest other layer there (-1: not known, sidechain)

        // time and polarity
        float lateMs = 0, alignConf = 0, shiftMs = 0;  // found (+ = this layer is late), confidence 0..1, applied (- = earlier)
        int alignState = 0;             // 0 off, 1 listening, 2 following, 3 manual, 4 reference (Sub / Body)
        int polarity = 1;               // applied
        float lowCorr = 0, lowCorrPost = 0;   // low band (< 250 Hz) correlation with the others at the lag it is heard at: raw / with its polarity
        float lowCorrFound = 0;               // the same at the found lag (what it will be once lined up)
        float bandCorr[kLowBands] = {}, bandLossDb[kLowBands] = {}, bandLossPostDb[kLowBands] = {};
        int cancelBand = -1; float cancelHz = 0, cancelRawDb = 0, cancelPostDb = 0; int cancelWith = -1;
        float cancelFoundDb = 0;        // what the low band would lose once lined up (at the found lag)

        // low end, loudness, gains
        float lowCutHz = 0;             // applied high-pass corner (0 = none)
        float subDb = -120, subPostDb = -120, othersSubDb = -120;   // energy under 63 Hz
        float loudDb = -120, othersLoudDb = -120, sumLoudDb = -120;  // K-weighted (band estimate), dB
        float compDb = 0, weightDb = 0, gainDb = 0;
        // Role Shape and the level account (dB; lost and made up are K-weighted estimates, positive = level)
        float shapeDb[kBands] = {};     // the shape's EQ curve (target)
        float shapeAmount = 0;          // 0..1 as it runs (0 = off)
        float shapeGrDb = 0;            // the shape compressor's gain reduction now (dB, >= 0)
        float shapeLostDb = 0, shapeCompLostDb = 0, shapeMkDb = 0;   // what the shape EQ / compressor take, what Keep Loudness gives back of the compressor's
        float carveLostDb = 0, carveMadeDb = 0;   // what the carve and the low cut take, what Keep Loudness gives back of it
        float makeupDb = 0;             // the Make-up parameter
        float lostDb = 0, madeUpDb = 0; // carve + low cut + shape EQ + shape compressor; Keep Loudness (both) + Make-up
        uint8_t found = 0, still = 0;

        // the Master (1.12): on a Master what Match and Glue do, on a layer what it sees of its Master
        int matchState = 0;             // MatchState (CovenMaster.h)
        bool matchReady = false;        // the loudness numbers below are known
        float matchDb = 0, glueMakeDb = 0, glueGrDb = 0, heldBackDb = 0, masterGainDb = 0;   // Match, the glue's make-up and reduction, what the peak rule keeps back, all gains together
        float loudInLufs = -120, loudOutLufs = -120, busPeakDb = -120, rawPeakDb = -120, outPeakDb = -120;   // the layers before Coven (at the faders), the stack as it comes in; peaks
        bool listening = false;         // the listen key is held: the layers play raw
        bool masterSeen = false; float masterHoldsDb = 0, masterGlueDb = 0;   // a layer: a Master is in the group, what it gives, what its glue takes
        float stackLossDb = 0; bool stackLossKnown = false;   // a layer: about how much quieter the layers leave Coven together
        bool holding = false;           // a layer that sees nobody now but keeps what it learned
        LayerView layer[kMaxLayers]; int nLayers = 0;
        int captureState = 0; float captureSeconds = 0;   // 0 idle, 1 armed, 2 recording, 3 ready
        double seconds = 0; float activeSeconds = 0;
        int latency = 0; uint32_t serial = 0;
    };

    //==========================================================================
    enum VerdictState : int { vListening = -1, vClean = 0, vMuddled = 1, vProblems = 2, vAlone = 3 };

    struct FixTarget { int param = -1; float value = 0.0f; };
    struct Line
    {
        int kind = kMud, layerRole = -1;
        float amount = 0.0f;
        char text[112] = {};
        char fixLabel[32] = {};         // "" = no fix here (Master lines: fix it on that layer)
        FixTarget fix[3];
        int nFix = 0;
    };
    struct Verdict
    {
        int state = vListening, remaining = 0, found = 0;
        char headline[32] = "LISTENING...";
        Line line[5];
        int n = 0;
    };

    struct VerdictRules
    {
        static constexpr float readySeconds = 1.5f;              // active audio before a verdict
        static constexpr double onHold = 0.5, offHold = 1.0;
        static constexpr float mudFound = 1.0f, mudOn = 0.7f;     // dB a layer adds to the others' 150-475 Hz (1 dB = a quarter of it)
        static constexpr float mudYield = 0.25f;                 // only roles that give way there get a mud line
        static constexpr float subFloorDb = -60.0f, subRelDb = -12.0f;
        static constexpr float lateFound = 1.0f, lateOn = 0.5f, confMin = 0.25f;   // ms, ms, correlation
        static constexpr float cancelFound = -2.0f, cancelOn = -1.5f;   // dB the sum loses in a band
        static constexpr float corrFlip = -0.3f;                  // low-band correlation that counts as cancelling
    };

    inline double mudYieldOf (int role) { return 0.5 * (roleYield (role, 200.0) + roleYield (role, 350.0)); }

    // The raw conditions (also published to the registry so the Master can list them).
    inline uint8_t foundBits (const View& v)
    {
        if (v.master || v.transport == tNone) return 0;
        uint8_t b = 0;
        if (v.mudDb >= VerdictRules::mudFound && mudYieldOf (v.role) >= VerdictRules::mudYield) b |= 1u << kMud;
        if (! v.anchor && v.subDb > VerdictRules::subFloorDb && v.othersSubDb > VerdictRules::subFloorDb
            && v.subDb >= v.othersSubDb + VerdictRules::subRelDb) b |= 1u << kLowEnd;
        if (! v.anchor && v.alignConf >= VerdictRules::confMin && std::abs (v.lateMs) >= VerdictRules::lateFound) b |= 1u << kTiming;
        if (v.cancelBand >= 0 && v.cancelRawDb <= VerdictRules::cancelFound) b |= 1u << kPhase;
        if (! v.anchor && (b & (1u << kTiming)) && v.lowCorrFound <= VerdictRules::corrFlip) b |= 1u << kPhase;   // will cancel once lined up
        return b;
    }
    inline uint8_t stillBits (const View& v)
    {
        if (v.master || v.transport == tNone) return 0;
        uint8_t b = 0;
        const uint8_t f = foundBits (v);
        if ((f & (1u << kMud)) && v.mudPostDb >= VerdictRules::mudOn) b |= 1u << kMud;
        if ((f & (1u << kLowEnd)) && v.subPostDb > VerdictRules::subFloorDb && v.subPostDb >= v.othersSubDb + VerdictRules::subRelDb) b |= 1u << kLowEnd;
        if ((f & (1u << kTiming)) && std::abs (v.lateMs + v.shiftMs) > VerdictRules::lateOn) b |= 1u << kTiming;
        if ((v.cancelPostDb <= VerdictRules::cancelOn && v.cancelBand >= 0)
            || ((f & (1u << kPhase)) && v.lowCorrFound * (float) v.polarity <= VerdictRules::corrFlip)) b |= 1u << kPhase;
        return b;
    }

    inline const char* roleName (int r) { return r >= 0 && r < kNumRoles ? kRoleNames[r] : "the stack"; }

    // The fix for one kind: bounded, from the found numbers, so pressing it twice changes nothing more.
    inline int makeFix (int kind, const View& v, const float* p, FixTarget out[3], char* label, size_t labelSize)
    {
        int n = 0;
        auto set = [&] (int param, float value)
        {
            const auto& pi = kParams[param];
            value = std::min (pi.hi, std::max (pi.lo, value));
            if (std::abs (value - p[param]) > 1e-4f && n < 3) out[n++] = { param, value };
        };
        switch (kind)
        {
            case kMud:
                set (pDepth, std::max (p[pDepth], 90.0f));
                set (pMaxCut, std::max (p[pMaxCut], 8.0f));
                std::snprintf (label, labelSize, "Carve the mud");
                break;
            case kLowEnd:
                if ((int) p[pLowEnd] == mManual) set (pLowCut, std::max (p[pLowCut], 80.0f));
                else set (pLowEnd, (float) mAuto);
                std::snprintf (label, labelSize, "Give the lows away");
                break;
            case kTiming:
                set (pAlign, (float) mAuto);
                if (! v.anchor && v.lowCorrFound <= VerdictRules::corrFlip && (int) p[pPolarity] == mOff) set (pPolarity, (float) mAuto);
                set (pAlignRange, std::max (p[pAlignRange], std::min (10.0f, std::ceil (std::abs (v.lateMs) + 1.0f))));
                std::snprintf (label, labelSize, "Line it up");
                break;
            case kPhase:
                if (v.lowCorr < 0.0f || v.lowCorrFound <= VerdictRules::corrFlip) set (pPolarity, (float) (v.anchor ? mManual : mAuto));   // Invert / Auto
                if (! v.anchor && v.alignConf >= VerdictRules::confMin && std::abs (v.lateMs) >= VerdictRules::lateFound) set (pAlign, (float) mAuto);
                std::snprintf (label, labelSize, (v.lowCorr < 0.0f || v.lowCorrFound <= VerdictRules::corrFlip) ? "Flip the polarity" : "Line it up");
                break;
            default: break;
        }
        if (n == 0) label[0] = 0;
        return n;
    }

    inline void lineText (int kind, const View& v, const LayerView* lv, char* t, size_t ts, float& amount)
    {
        const int role = lv != nullptr ? lv->role : v.role;
        const char* me = roleName (role);
        switch (kind)
        {
            case kMud:
                amount = std::round ((lv != nullptr ? lv->mudPostDb : v.mudPostDb) * 10.0f) / 10.0f;
                if (lv == nullptr && v.mudWith >= 0) std::snprintf (t, ts, "%s and %s pile up at 150-500 Hz (+%.1f dB)", me, roleName (v.mudWith), (double) amount);
                else std::snprintf (t, ts, "%s piles up with the stack at 150-500 Hz (+%.1f dB)", me, (double) amount);
                break;
            case kLowEnd:
                amount = std::round (lv != nullptr ? lv->subPostDb : v.subPostDb);
                std::snprintf (t, ts, "%s carries sub under the low end (%d dBFS under 63 Hz)", me, (int) amount);
                break;
            case kTiming:
            {
                const float late = lv != nullptr ? lv->lateMs : v.lateMs;
                amount = std::round (std::abs (late) * 10.0f) / 10.0f;
                std::snprintf (t, ts, "%s is %.1f ms %s against the stack", me, (double) amount, late >= 0 ? "late" : "early");
                break;
            }
            case kPhase:
            {
                const int with = lv != nullptr ? lv->cancelWith : v.cancelWith;
                const float hz = lv != nullptr ? lv->cancelHz : v.cancelHz;
                const float now = lv != nullptr ? lv->cancelPostDb : std::min (v.cancelPostDb, v.cancelRawDb);
                const float corrFound = lv != nullptr ? lv->lowCorrFound : v.lowCorrFound;
                const char* w = with >= 0 ? roleName (with) : "the other layers";
                amount = std::round (now * 10.0f) / 10.0f;
                if (now <= VerdictRules::cancelOn) std::snprintf (t, ts, "%s and %s cancel at %d Hz (%.1f dB)", me, w, (int) std::round (hz), (double) amount);
                else std::snprintf (t, ts, "%s and %s are out of polarity at %d Hz (correlation %.2f once lined up)", me, w, (int) std::round (hz), (double) corrFound);
                break;
            }
            default: t[0] = 0; break;
        }
    }

    // Keeps the verdict steady (hold times), for a layer or for the Master (one row per listed layer).
    class VerdictKeeper
    {
    public:
        void reset()
        {
            for (int r = 0; r < kRows; ++r) for (int k = 0; k < kNumKinds + 1; ++k) { bad[r][k] = fnd[r][k] = false; tBad[r][k] = tGood[r][k] = tF[r][k] = tNF[r][k] = 0.0; }
            for (auto& s : rowSlot) s = -2;
        }

        Verdict update (const View& v, const float* p, double dt)
        {
            Verdict out;
            if (v.activeSeconds < VerdictRules::readySeconds) return out;
            if (! v.master && v.transport == tNone)
            {
                out.state = vAlone;
                std::snprintf (out.headline, sizeof (out.headline), "ALONE");
                return out;
            }

            if (! v.master)
            {
                step (0, -1, foundBits (v), stillBits (v), dt);
                static const int order[kNumKinds] = { kPhase, kTiming, kLowEnd, kMud };
                for (int i = 0; i < kNumKinds; ++i)
                {
                    const int k = order[i];
                    if (fnd[0][k]) ++out.found;
                    if (! bad[0][k]) continue;
                    ++out.remaining;
                    if (out.n >= 5) continue;
                    Line& l = out.line[out.n++];
                    l.kind = k; l.layerRole = v.role;
                    lineText (k, v, nullptr, l.text, sizeof (l.text), l.amount);
                    l.nFix = makeFix (k, v, p, l.fix, l.fixLabel, sizeof (l.fixLabel));
                }
            }
            else
            {
                // the Master: every listed layer's problems (fixes are on that layer), then the stack's mud
                int row = 0;
                for (int i = 0; i < v.nLayers && row < kRows - 1; ++i)
                {
                    const LayerView& lv = v.layer[i];
                    if (! lv.valid || lv.self) continue;
                    step (row, lv.slot, lv.found, lv.still, dt);
                    for (int k = 0; k < kNumKinds; ++k)
                    {
                        if (fnd[row][k]) ++out.found;
                        if (! bad[row][k]) continue;
                        ++out.remaining;
                        if (out.n >= 5) continue;
                        Line& l = out.line[out.n++];
                        l.kind = k; l.layerRole = lv.role;
                        lineText (k, v, &lv, l.text, sizeof (l.text), l.amount);
                        const size_t len = std::strlen (l.text);
                        std::snprintf (l.text + len, sizeof (l.text) - len, ": fix it on the %s layer", roleName (lv.role));
                    }
                    ++row;
                }
                // (the stack's own buildup, v.mudDb / v.mudPostDb, is shown, not judged: each layer judges its part)
            }

            if (out.remaining == 0) { out.state = vClean; std::snprintf (out.headline, sizeof (out.headline), "STACK CLEAN"); }
            else if (out.remaining >= out.found) { out.state = vMuddled; std::snprintf (out.headline, sizeof (out.headline), "MUDDLED"); }
            else
            {
                out.state = vProblems;
                if (out.remaining == 1) std::snprintf (out.headline, sizeof (out.headline), "1 PROBLEM LEFT");
                else std::snprintf (out.headline, sizeof (out.headline), "%d PROBLEMS LEFT", out.remaining);
            }
            return out;
        }

    private:
        static constexpr int kRows = kMaxLayers + 1;
        void step (int r, int slot, uint8_t f, uint8_t s, double dt)
        {
            if (rowSlot[r] != slot)
            {
                rowSlot[r] = slot;
                for (int k = 0; k < kNumKinds + 1; ++k) { bad[r][k] = fnd[r][k] = false; tBad[r][k] = tGood[r][k] = tF[r][k] = tNF[r][k] = 0.0; }
            }
            for (int k = 0; k < kNumKinds; ++k)
            {
                if (f & (1u << k)) { tF[r][k] += dt; tNF[r][k] = 0; if (tF[r][k] >= VerdictRules::onHold) fnd[r][k] = true; }
                else { tNF[r][k] += dt; tF[r][k] = 0; if (tNF[r][k] >= VerdictRules::offHold) fnd[r][k] = false; }
                if (s & (1u << k)) { tBad[r][k] += dt; tGood[r][k] = 0; if (tBad[r][k] >= VerdictRules::onHold) bad[r][k] = true; }
                else { tGood[r][k] += dt; tBad[r][k] = 0; if (tGood[r][k] >= VerdictRules::offHold) bad[r][k] = false; }
            }
        }
        bool bad[kRows][kNumKinds + 1] = {}, fnd[kRows][kNumKinds + 1] = {};
        double tBad[kRows][kNumKinds + 1] = {}, tGood[kRows][kNumKinds + 1] = {}, tF[kRows][kNumKinds + 1] = {}, tNF[kRows][kNumKinds + 1] = {};
        int rowSlot[kRows] = { -2, -2, -2, -2, -2, -2, -2, -2, -2 };
    };

    inline void applyFix (const Line& l, float* p) { for (int i = 0; i < l.nFix; ++i) p[l.fix[i].param] = l.fix[i].value; }
}
