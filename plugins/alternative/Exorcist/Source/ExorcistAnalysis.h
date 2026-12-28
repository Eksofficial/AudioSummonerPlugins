#pragma once

// Exorcist analysis: what it hears (counts and levels of each haunting), the take picture
// (recent time with marks per kind), and the plain verdict with fixes. Plain C++17, no JUCE.
//
// The engine (ExorcistDsp.h) feeds an Analysis from the audio thread (fixed buffers, no
// allocation) and copies it into a View in fillView(); the kit hands the editor that View
// (SkProcessor's viewLock: the audio thread only try-locks it). The editor then runs a
// VerdictKeeper on the View (message thread) and applies a Fix with fixTargets().

#include "ExorcistParams.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace exo
{
    enum Kind : int { kHum = 0, kHiss, kClicks, kBreaths, kHarshS, kPlosives, kRoom, kNumKinds };
    inline const char* const kKindNames[kNumKinds] = { "Hum", "Hiss", "Mouth clicks", "Breaths", "Harsh S", "Plosives", "Room" };

    // live meters (how much each module takes away right now, dB >= 0; evener in signed dB)
    enum Meter : int { mHum = 0, mHiss, mBreath, mClicks, mEss, mPlosive, mRoom, mEven, mLimit, kNumMeters };

    constexpr int kCols = 256;           // take picture: 256 columns of about 0.1 s (25.6 s)
    constexpr double kRecentSeconds = 30.0;

    struct Heard
    {
        int count = 0;       // events found since the last reset (clicks, breaths, S, plosives); hum: harmonics found
        int recent = 0;      // events found in the last 30 s
        int remain = 0;      // of those, how many came out still there (with the current settings)
        float value = 0.0f;  // the number shown beside it: hum Hz, noise floor dBFS, room RT s, else = recent
        bool found = false;  // the haunting is in the take (input side, with hysteresis)
    };

    struct Column
    {
        float inDb = -120.0f, outDb = -120.0f, floorDb = -120.0f;   // peak frame level in and out, noise floor (dBFS)
        uint16_t marks = 0;  // bit k: kind k found in this column; bit 8 + k: kind k still there after processing
    };

    // Everything the editor reads. Plain data, copied whole.
    struct View
    {
        Heard heard[kNumKinds];
        // hum
        float humHz = 0.0f;           // tracked fundamental (0 = none)
        int   humBase = 0;            // 50, 60 or 0
        int   humFound = 0;           // harmonics found (1..8)
        int   humTop = 0;             // highest harmonic found
        int   humNotched = 0;         // harmonics being notched now
        float humLevelDb = -120.0f;   // hum level in, dBFS (all found harmonics)
        float humOverDb = 0.0f;       // strongest harmonic above its neighbourhood, in (dB)
        float humRemainDb = 0.0f;     // the same, measured on the output
        // noise and level
        float floorInDb = -120.0f, floorOutDb = -120.0f;   // broadband noise floor (100 Hz..10 kHz) in and out, dBFS
        float speechDb = -120.0f;     // voiced speech level, dBFS (frame energy)
        // room
        float rtIn = 0.0f, rtOut = 0.0f;  // reverb time (s) measured in and out (0 = dry / not measured)
        int   rtSegments = 0;
        // values the fixes use (input side, so a fix is idempotent)
        float sExcessDb = 0.0f;       // 80th percentile of how far recent harsh S rose over the threshold
        float plosStrengthDb = 0.0f;  // strongest recent pop
        float breathRelDb = -99.0f;   // loudest recent breath relative to the speech level
        float meter[kNumMeters] = {};
        // the take picture: col[(colHead - 1 - i) & (kCols - 1)] is i columns back from the newest
        Column col[kCols];
        int colHead = 0, colCount = 0;
        float colSeconds = 0.1f;
        // state
        double seconds = 0.0;         // audio analysed since the last reset
        int latency = 0;
        int voiceType = 0;
        bool listening = false;
        uint32_t serial = 0;          // bumps every analysis frame
    };

    //==========================================================================
    // Event bookkeeping (audio thread). Fixed ring, no allocation.
    class Analysis
    {
    public:
        void prepare (double hopSeconds)
        {
            hopSec = hopSeconds;
            colFrames = std::max (1, (int) std::lround (0.1 / hopSec));
            reset();
        }
        void reset()
        {
            View fresh;
            fresh.latency = v.latency; fresh.voiceType = v.voiceType;
            fresh.colSeconds = (float) (colFrames * hopSec);
            v = fresh;
            head = tail = 0;
            frame = 0;
            colAcc = Column{}; colN = 0;
        }

        // one analysis frame passed
        void tick()
        {
            ++frame;
            v.seconds = frame * hopSec;
            const long long oldest = frame - (long long) (kRecentSeconds / hopSec);
            while (tail != head && ev[tail & (kEv - 1)].frame < oldest)
            {
                const Ev& e = ev[tail & (kEv - 1)];
                --v.heard[e.kind].recent;
                if (e.remain) --v.heard[e.kind].remain;
                ++tail;
            }
            ++v.serial;
        }

        void addEvent (int kind, bool remain, float value)
        {
            if (head - tail >= kEv)   // full: drop the oldest
            {
                const Ev& e = ev[tail & (kEv - 1)];
                --v.heard[e.kind].recent;
                if (e.remain) --v.heard[e.kind].remain;
                ++tail;
            }
            ev[head & (kEv - 1)] = { frame, (uint8_t) kind, remain, value };
            ++head;
            ++v.heard[kind].count;
            ++v.heard[kind].recent;
            if (remain) ++v.heard[kind].remain;
            colAcc.marks |= (uint16_t) (1u << kind);
            if (remain) colAcc.marks |= (uint16_t) (1u << (8 + kind));
        }

        // the settings of a module changed: what remains is judged afresh
        void resetRemain (int kind)
        {
            for (long long i = tail; i != head; ++i)
            {
                Ev& e = ev[i & (kEv - 1)];
                if (e.kind == kind && e.remain) { e.remain = false; --v.heard[kind].remain; }
            }
        }

        // a module's settings moved: which of the recent events come out still there now (left (value) says so)
        template <class Left> void rejudge (int kind, Left left)
        {
            for (long long i = tail; i != head; ++i)
            {
                Ev& e = ev[i & (kEv - 1)];
                if (e.kind != kind) continue;
                const bool now = left (e.value);
                if (now != e.remain) { e.remain = now; v.heard[kind].remain += now ? 1 : -1; }
            }
        }

        // the frame's levels and the continuous hauntings (hum, hiss, room) for the picture
        void column (float inDb, float outDb, float floorDb, uint16_t marks)
        {
            colAcc.inDb = std::max (colAcc.inDb, inDb);
            colAcc.outDb = std::max (colAcc.outDb, outDb);
            colAcc.floorDb = floorDb;
            colAcc.marks |= marks;
            if (++colN >= colFrames)
            {
                v.col[v.colHead & (kCols - 1)] = colAcc;
                v.colHead = (v.colHead + 1) & (kCols - 1);
                v.colCount = std::min (kCols, v.colCount + 1);
                colAcc = Column{}; colN = 0;
            }
        }

        // 80th percentile of recent event values of one kind (or the max with useMax)
        float recentValue (int kind, bool useMax) const
        {
            float tmp[kEv]; int n = 0;
            for (long long i = tail; i != head; ++i)
                if (ev[i & (kEv - 1)].kind == kind) tmp[n++] = ev[i & (kEv - 1)].value;
            if (n == 0) return useMax ? -99.0f : 0.0f;
            if (useMax) return *std::max_element (tmp, tmp + n);
            const int k = std::min (n - 1, (int) (0.8 * n));
            std::nth_element (tmp, tmp + k, tmp + n);
            return tmp[k];
        }

        View v;
        long long frame = 0;

    private:
        struct Ev { long long frame; uint8_t kind; bool remain; float value; };
        static constexpr int kEv = 1024;
        Ev ev[kEv] {};
        long long head = 0, tail = 0;
        double hopSec = 0.005;
        int colFrames = 19, colN = 0;
        Column colAcc;
    };

    //==========================================================================
    // The verdict (message thread): a plain status and up to five lines, each with a fix.
    enum VerdictState : int { vListening = -1, vAllClean = 0, vHaunted = 1, vRemain = 2 };

    struct FixTarget { int param = -1; float value = 0.0f; };   // param index into kParams (kParams[param].id is its id)
    struct Line
    {
        int kind = kHum;
        float amount = 0.0f;           // the number in the line (dB, dBFS, count, seconds)
        char text[96] = {};            // "Hum at 50 Hz is still 14 dB above the floor"
        char fixLabel[32] = {};        // the fix button's caption ("" = no fix)
        FixTarget fix[4];
        int nFix = 0;
    };
    struct Verdict
    {
        int state = vListening;
        int remaining = 0;             // hauntings still there
        int found = 0;                 // hauntings found in the take
        char headline[32] = "LISTENING...";
        Line line[5];
        int n = 0;
    };

    // Thresholds (on / off: hysteresis), in one place.
    struct VerdictRules
    {
        static constexpr double readySeconds = 3.0;    // before this, "LISTENING..."
        static constexpr double onHold = 1.0, offHold = 2.0;   // seconds a condition must hold to switch
        static constexpr float humOnDb = 10.0f, humOffDb = 6.0f;       // hum still above the noise in a 100 Hz band (output)
        static constexpr float humFoundDb = 3.0f;                        // hum counted as found (input, same measure)
        static constexpr float floorOnDb = -58.0f, floorOffDb = -60.5f; // output noise floor
        static constexpr float floorFoundDb = -60.0f;                    // input floor counted as hiss found
        static constexpr int   clicksOn = 2, sOn = 3, breathsOn = 2, plosOn = 1;   // remaining events (last 30 s)
        static constexpr float rtFound = 0.40f, rtOn = 0.50f, rtOff = 0.40f;   // seconds
        static constexpr float targetFloorDb = -63.0f;                   // what the hiss fix aims for
        static constexpr float breathLoudRelDb = -24.0f;                 // a breath peaking above this (against the speech level) is loud
        static constexpr float breathTargetRelDb = -27.0f;               // breath fix aims a breath this far under the voice
    };

    // Is each haunting in the take (input side)? Same rules the What it hears list shows.
    inline bool foundRaw (const View& v, int k)
    {
        switch (k)
        {
            case kHum:      return v.humBase != 0 && v.humFound > 0 && v.humOverDb >= VerdictRules::humFoundDb;
            case kHiss:     return v.floorInDb > VerdictRules::floorFoundDb;
            case kClicks:   return v.heard[kClicks].recent > 0;
            case kBreaths:  return v.heard[kBreaths].recent > 0;
            case kHarshS:   return v.heard[kHarshS].recent > 0;
            case kPlosives: return v.heard[kPlosives].recent > 0;
            case kRoom:     return v.rtIn >= VerdictRules::rtFound;
            default:        return false;
        }
    }

    // The fix for one kind: bounded, and computed from input-side numbers so pressing it twice changes nothing more.
    // Strength scales every remover, so the dial is set to what the engine needs divided by it; when the dial alone
    // cannot get there, Strength goes up just far enough. A fix never turns anything down.
    inline int makeFix (int kind, const View& v, const float* p, FixTarget out[4], char* label, size_t labelSize)
    {
        int n = 0;
        auto set = [&] (int param, float value)
        {
            const auto& pi = kParams[param];
            value = std::min (pi.hi, std::max (pi.lo, value));
            if (std::abs (value - p[param]) > 1e-4f && n < 4) out[n++] = { param, value };
        };
        float strength = std::min (200.0f, std::max (50.0f, p[pStrength]));
        // need: what the dial must be worth once Strength has scaled it
        auto dial = [&] (int param, float need)
        {
            const float top = kParams[param].hi;
            if (need > top * strength / 100.0f) strength = std::min (200.0f, std::ceil (100.0f * need / top));
            set (param, std::max (p[param], std::ceil (100.0f * need / strength)));
        };
        switch (kind)
        {
            case kHum:
            {
                dial (pHumDepth, std::min (150.0f, (v.humOverDb + 8.0f) / 0.48f));
                const int base = v.humBase == 60 ? 2 : 1;
                if ((int) p[pHumMains] != 0 && (int) p[pHumMains] != base) set (pHumMains, 0.0f);
                if (p[pHumHarmonics] < (float) v.humTop) set (pHumHarmonics, 8.0f);
                std::snprintf (label, labelSize, "Deepen the notches");
                break;
            }
            case kHiss:
            {
                // the amount follows the square root of Strength
                dial (pHissFloor, v.floorInDb - VerdictRules::targetFloorDb);
                set (pHissReduce, std::max (p[pHissReduce], std::ceil (90.0f / std::sqrt (strength / 100.0f))));
                std::snprintf (label, labelSize, "Reduce the hiss");
                break;
            }
            case kClicks:
                dial (pMouthClicks, 100.0f);
                std::snprintf (label, labelSize, "Catch softer clicks");
                break;
            case kBreaths:
                dial (pBreathReduce, v.breathRelDb - VerdictRules::breathTargetRelDb);
                std::snprintf (label, labelSize, "Quieter breaths");
                break;
            case kHarshS:
            {
                // GR = amount x excess, so the residual is excess x (1 - amount): bring the 80th percentile to 2 dB
                const float x = std::max (3.0f, v.sExcessDb);
                dial (pDeEss, 100.0f * (1.0f - 2.0f / x) + 5.0f);
                std::snprintf (label, labelSize, "More de-ess");
                break;
            }
            case kPlosives:
            {
                // GR = amount x (strength of the pop + 8), the residual must be under 2 dB
                const float s = std::max (4.0f, v.plosStrengthDb);
                dial (pDePlosive, 100.0f * (s - 1.5f) / (s + 8.0f) + 5.0f);
                std::snprintf (label, labelSize, "Duck the pops");
                break;
            }
            case kRoom:
                dial (pRoomReduce, 100.0f);
                if ((int) p[pRoomMode] != 0) set (pRoomMode, 0.0f);
                std::snprintf (label, labelSize, "Dry the room");
                break;
            default: break;
        }
        if (strength > p[pStrength]) set (pStrength, strength);
        if (n == 0) label[0] = 0;
        return n;
    }

    // Keeps the verdict steady: a haunting appears after its condition held for onHold
    // seconds and goes away after it has been clear for offHold seconds.
    class VerdictKeeper
    {
    public:
        void reset() { for (int k = 0; k < kNumKinds; ++k) { bad[k] = fnd[k] = false; tBad[k] = tGood[k] = tF[k] = tNF[k] = 0.0; } }

        // dt: seconds since the last call (the editor calls it on its timer); p: the plugin's parameter values
        Verdict update (const View& v, const float* p, double dt)
        {
            Verdict out;
            if (v.seconds < VerdictRules::readySeconds) { std::snprintf (out.headline, sizeof (out.headline), "LISTENING..."); return out; }

            for (int k = 0; k < kNumKinds; ++k)
            {
                // found (input side)
                if (foundRaw (v, k)) { tF[k] += dt; tNF[k] = 0.0; if (tF[k] >= VerdictRules::onHold) fnd[k] = true; }
                else { tNF[k] += dt; tF[k] = 0.0; if (tNF[k] >= VerdictRules::offHold) fnd[k] = false; }

                // still there (output side)
                bool on = false, off = false;
                switch (k)
                {
                    case kHum:      on = fnd[k] && v.humRemainDb > VerdictRules::humOnDb; off = ! fnd[k] || v.humRemainDb < VerdictRules::humOffDb; break;
                    case kHiss:     on = v.floorOutDb > VerdictRules::floorOnDb; off = v.floorOutDb < VerdictRules::floorOffDb; break;
                    case kClicks:   on = v.heard[kClicks].remain >= VerdictRules::clicksOn; off = v.heard[kClicks].remain == 0; break;
                    case kBreaths:  on = v.heard[kBreaths].remain >= VerdictRules::breathsOn; off = v.heard[kBreaths].remain == 0; break;
                    case kHarshS:   on = v.heard[kHarshS].remain >= VerdictRules::sOn; off = v.heard[kHarshS].remain <= 1; break;
                    case kPlosives: on = v.heard[kPlosives].remain >= VerdictRules::plosOn; off = v.heard[kPlosives].remain == 0; break;
                    case kRoom:     on = fnd[k] && v.rtOut > VerdictRules::rtOn; off = ! fnd[k] || v.rtOut < VerdictRules::rtOff; break;
                    default: break;
                }
                if (on) { tBad[k] += dt; tGood[k] = 0.0; if (tBad[k] >= VerdictRules::onHold) bad[k] = true; }
                else if (off)
                {
                    // a measured level (hum, floor, room) that is back under its off threshold clears at once,
                    // so a line never shows a number that is already fine; counts clear after offHold
                    const bool level = k == kHum || k == kHiss || k == kRoom || v.heard[k].remain == 0;
                    tGood[k] += dt; tBad[k] = 0.0;
                    if (level || tGood[k] >= VerdictRules::offHold) bad[k] = false;
                }
                else { tBad[k] = 0.0; tGood[k] = 0.0; }
            }

            // order: what most spoils a take first
            static const int order[kNumKinds] = { kHum, kHiss, kHarshS, kPlosives, kClicks, kBreaths, kRoom };
            for (int i = 0; i < kNumKinds; ++i)
            {
                const int k = order[i];
                if (fnd[k]) ++out.found;
                if (! bad[k]) continue;
                ++out.remaining;
                if (out.n >= 5) continue;
                Line& l = out.line[out.n++];
                l.kind = k;
                switch (k)
                {
                    case kHum:
                        l.amount = std::round (v.humRemainDb);
                        std::snprintf (l.text, sizeof (l.text), "Hum at %d Hz is still %d dB above the floor", v.humBase, (int) l.amount); break;
                    case kHiss:
                        l.amount = std::round (v.floorOutDb);
                        std::snprintf (l.text, sizeof (l.text), "Noise floor is still %d dBFS (aim below -60)", (int) l.amount); break;
                    case kClicks:
                        l.amount = (float) v.heard[kClicks].remain;
                        std::snprintf (l.text, sizeof (l.text), (int) l.amount == 1 ? "%d mouth click remains" : "%d mouth clicks remain", (int) l.amount); break;
                    case kBreaths:
                        l.amount = (float) v.heard[kBreaths].remain;
                        std::snprintf (l.text, sizeof (l.text), (int) l.amount == 1 ? "%d loud breath remains" : "%d loud breaths remain", (int) l.amount); break;
                    case kHarshS:
                        l.amount = (float) v.heard[kHarshS].remain;
                        std::snprintf (l.text, sizeof (l.text), (int) l.amount == 1 ? "%d harsh S sound remains" : "%d harsh S sounds remain", (int) l.amount); break;
                    case kPlosives:
                        l.amount = (float) v.heard[kPlosives].remain;
                        std::snprintf (l.text, sizeof (l.text), (int) l.amount == 1 ? "%d plosive pop remains" : "%d plosive pops remain", (int) l.amount); break;
                    case kRoom:
                        l.amount = std::round (v.rtOut * 10.0f) / 10.0f;
                        std::snprintf (l.text, sizeof (l.text), "The room still rings for about %.1f s", (double) l.amount); break;
                    default: break;
                }
                l.nFix = makeFix (k, v, p, l.fix, l.fixLabel, sizeof (l.fixLabel));
            }

            if (out.remaining == 0) { out.state = vAllClean; std::snprintf (out.headline, sizeof (out.headline), "ALL CLEAN"); }
            else if (out.remaining >= out.found) { out.state = vHaunted; std::snprintf (out.headline, sizeof (out.headline), "HAUNTED"); }
            else
            {
                out.state = vRemain;
                if (out.remaining == 1) std::snprintf (out.headline, sizeof (out.headline), "1 HAUNTING REMAINS");
                else std::snprintf (out.headline, sizeof (out.headline), "%d HAUNTINGS REMAIN", out.remaining);
            }
            return out;
        }

        bool isFound (int k) const { return fnd[k]; }
        bool isBad (int k) const { return bad[k]; }

    private:
        bool bad[kNumKinds] = {}, fnd[kNumKinds] = {};
        double tBad[kNumKinds] = {}, tGood[kNumKinds] = {}, tF[kNumKinds] = {}, tNF[kNumKinds] = {};
    };

    // Apply a line's fix to a parameter array (tests; the editor sets the parameters through the host instead).
    inline void applyFix (const Line& l, float* p) { for (int i = 0; i < l.nFix; ++i) p[l.fix[i].param] = l.fix[i].value; }
}
