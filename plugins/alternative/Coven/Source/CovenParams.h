#pragma once

// Coven parameter table, roles, presets and help.
// Coven - SFX: one instance per layer track of a sound effect (Impact, Body, Tail, Air, Sub, Texture,
// Custom) plus an optional Master on the SFX bus. The instances of one Group find each other (same
// process registry, or the sidechain) and clean up the stack: carving, low-end ownership, time
// alignment and polarity, a Weight macro. See docs/COVEN.md.

#include <algorithm>
#include <cmath>
#include "SkParams.h"

namespace cov
{
    enum ParamIndex
    {
        // the plate
        pRole,
        pGroup, pLink, pScHolds,          // presets leave these alone (kKeepFirst .. kKeepLast)
        // I THE CARVE
        pDepth, pMaxCut, pSpeed, pKeepLoud,
        // II THE FLOOR (low-end ownership)
        pLowEnd, pLowCut,
        // III THE BEAT (time alignment)
        pAlign, pAlignRange, pAlignShift,
        // IV THE BLOOD (polarity)
        pPolarity,
        // V THE WEIGHT
        pWeight,
        // VI THE OUT
        pOutput,
        // added in 1.1 (kept at the end so saved sessions keep their values)
        pRoleShape,                       // V: the role's own EQ and compressor, 0 = off
        pMakeup,                          // VI: manual make-up after the modules
        // added in 1.12: the Master
        pMatch,                           // the stack as loud as its layers were before Coven
        pGlue,                            // the bus compressor
        pThrough,                         // its attack
        kNumParams
    };

    enum Role { rImpact, rBody, rTail, rAir, rSub, rTexture, rCustom, rMaster, kNumRoles };
    inline const char* const kRoleNames[kNumRoles] = { "Impact", "Body", "Tail", "Air", "Sub", "Texture", "Custom", "Master" };
    inline const char* const kLinkNames[] = { "Auto", "Same process", "Sidechain" };
    inline const char* const kScHoldsNames[] = { "Other layers", "All layers" };
    inline const char* const kSpeedNames[] = { "Fast", "Medium", "Slow" };
    inline const char* const kLowEndNames[] = { "Off", "Auto", "Manual" };
    inline const char* const kAlignNames[] = { "Off", "Auto", "Manual" };
    inline const char* const kPolarityNames[] = { "Off", "Auto", "Invert" };
    enum Link { linkAuto, linkSame, linkSidechain };
    enum Mode3 { mOff, mAuto, mManual };

    // A role: who owns which part of the spectrum, how the other modules treat it.
    // yield: (Hz, 0..1) points, log-frequency interpolated: 0 = this role owns the band (never cut),
    // 1 = it gives way fully where the others are strong.
    struct YPt { float hz, y; };
    struct RoleInfo
    {
        const char* name;
        unsigned colour;      // 0xRRGGBB, for the stack view
        bool anchor;          // Sub, Body: keep the low end, never moved or flipped automatically
        double hpLo, hpHi;    // Auto low cut range (Hz); 0 = keeps the low end
        YPt yield[9]; int nY;
    };
    inline const RoleInfo kRoles[kNumRoles] =
    {
        { "Impact",  0xE8A33Au, false,  40.0, 100.0, { {20,0.90f},{80,0.80f},{200,0.85f},{500,0.60f},{1200,0.15f},{2000,0.0f},{6000,0.0f},{10000,0.35f},{20000,0.50f} }, 9 },
        { "Body",    0xB5523Bu, true,    0.0,   0.0, { {20,0.50f},{60,0.25f},{90,0.0f},{400,0.0f},{800,0.40f},{2000,0.75f},{20000,0.90f} }, 7 },
        { "Tail",    0x6F8FB8u, false,  60.0, 160.0, { {20,0.95f},{120,0.90f},{250,0.85f},{500,0.40f},{800,0.0f},{3000,0.0f},{6000,0.40f},{20000,0.60f} }, 8 },
        { "Air",     0xBFE3EAu, false, 150.0, 400.0, { {20,1.0f},{400,1.0f},{1500,0.80f},{4000,0.40f},{7000,0.0f},{20000,0.0f} }, 6 },
        { "Sub",     0x6B3FA0u, true,    0.0,   0.0, { {20,0.0f},{80,0.0f},{140,0.50f},{250,0.90f},{20000,1.0f} }, 5 },
        { "Texture", 0x7FA36Au, false,  40.0, 120.0, { {20,0.90f},{500,0.75f},{20000,0.80f} }, 3 },
        { "Custom",  0xA8A29Au, false,  30.0, 120.0, { {20,0.50f},{20000,0.50f} }, 2 },
        { "Master",  0xE9D9A6u, true,    0.0,   0.0, { {20,0.0f},{20000,0.0f} }, 2 },
    };
    inline double roleYield (int role, double hz)
    {
        const RoleInfo& r = kRoles[role < 0 || role >= kNumRoles ? rCustom : role];
        if (hz <= r.yield[0].hz) return r.yield[0].y;
        for (int i = 1; i < r.nY; ++i)
            if (hz <= r.yield[i].hz)
            {
                const double t = std::log (hz / r.yield[i - 1].hz) / std::log ((double) r.yield[i].hz / r.yield[i - 1].hz);
                return r.yield[i - 1].y + t * (r.yield[i].y - r.yield[i - 1].y);
            }
        return r.yield[r.nY - 1].y;
    }
    // The Weight tilt (dB at 100 %, negated at 0 %) of a spectrum region: the role regions, Sub +4,
    // Body +3, Tail 0, Impact -2.5, Air -4, log-interpolated between their centres.
    inline double spectralTilt (double hz)
    {
        static const double f[5] = { 50.0, 190.0, 780.0, 3300.0, 11000.0 }, t[5] = { 4.0, 3.0, 0.0, -2.5, -4.0 };
        if (hz <= f[0]) return t[0];
        for (int i = 1; i < 5; ++i)
            if (hz <= f[i]) { const double u = std::log (hz / f[i - 1]) / std::log (f[i] / f[i - 1]); return t[i - 1] + u * (t[i] - t[i - 1]); }
        return t[4];
    }

    // Role Shape: per role, the band the layer is EQ'd into and its compressor (at 100 %). Amount a in 0..1:
    // the high-pass corner glides in log frequency from 10 Hz to hpHz, the low-pass from 20 kHz to lpHz,
    // the bell gain and (ratio - 1) scale with a. Orders 2 = 12 dB/oct, 4 = 24 dB/oct, 0 = none.
    // Compressor: feed-forward, channel-linked, RMS detector (detMs), soft knee 6 dB, threshold in dBFS.
    // mkShare: how much of the compressor's measured level loss Keep Loudness gives back (Impact: none, so its
    // peak stays where it was and only the body after the hit comes down).
    struct ShapeInfo
    {
        double hpHz; int hpOrder; double lpHz; int lpOrder;
        double bellHz, bellDb, bellQ;
        double thrDb, ratio, detMs, attMs, relMs, mkShare;
    };
    inline const ShapeInfo kShapes[kNumRoles] =
    {
        //  HP        LP         bell               thr    ratio det  att   rel   mk
        {  40.0, 2,     0.0, 0,  3000.0, 2.0, 0.7,  -14.0, 4.0,  1.0, 12.0,  80.0, 0.0 },   // Impact: tame the sub, lift the attack range, let the first 12 ms through
        {  50.0, 2,  1200.0, 2,     0.0, 0.0, 1.0,  -20.0, 2.0,  8.0, 15.0, 150.0, 1.0 },   // Body: 50 Hz-1.2 kHz, low-mid weight
        { 200.0, 2,  6000.0, 2,     0.0, 0.0, 1.0,  -30.0, 2.0, 10.0, 25.0, 250.0, 1.0 },   // Tail: 200 Hz-6 kHz, smooths the decay
        {4000.0, 4,     0.0, 0,     0.0, 0.0, 1.0,  -30.0, 2.0,  1.0,  1.0,  60.0, 1.0 },   // Air: over 4 kHz, fast and gentle (de-ess)
        {  25.0, 2,   120.0, 4,     0.0, 0.0, 1.0,  -18.0, 2.5, 15.0, 20.0, 200.0, 1.0 },   // Sub: 25-120 Hz, even
        { 150.0, 2,  8000.0, 2,     0.0, 0.0, 1.0,  -26.0, 1.5,  8.0, 15.0, 200.0, 1.0 },   // Texture: the mids, light
        {   0.0, 0,     0.0, 0,     0.0, 0.0, 1.0,    0.0, 1.0,  1.0,  1.0,   1.0, 0.0 },   // Custom: none
        {   0.0, 0,     0.0, 0,     0.0, 0.0, 1.0,    0.0, 1.0,  1.0,  1.0,   1.0, 0.0 },   // Master: none
    };
    inline bool roleHasShape (int role) { return role >= 0 && role < rCustom; }
    // the corners at amount a (0..1)
    inline double shapeHp (int role, double a) { const auto& s = kShapes[role]; return s.hpOrder ? 10.0 * std::pow (s.hpHz / 10.0, a) : 0.0; }
    inline double shapeLp (int role, double a) { const auto& s = kShapes[role]; return s.lpOrder ? 20000.0 * std::pow (s.lpHz / 20000.0, a) : 0.0; }
    // the static EQ response (dB) of the shape at a frequency (analog Butterworth / bell magnitudes)
    inline double shapeDb (int role, double a, double hz)
    {
        if (! roleHasShape (role) || a <= 0.0) return 0.0;
        const auto& s = kShapes[role];
        double p = 1.0;
        if (s.hpOrder) p /= 1.0 + std::pow (shapeHp (role, a) / hz, 2.0 * s.hpOrder);
        if (s.lpOrder) p /= 1.0 + std::pow (hz / shapeLp (role, a), 2.0 * s.lpOrder);
        if (s.bellDb != 0.0)
        {
            const double A = std::pow (10.0, s.bellDb * a / 40.0), w = hz / s.bellHz, u = 1 - w * w;
            p *= (u * u + (w * A / s.bellQ) * (w * A / s.bellQ)) / (u * u + (w / (s.bellQ * A)) * (w / (s.bellQ * A)));
        }
        return 10.0 * std::log10 (std::max (p, 1e-12));
    }

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("role",       "Role",            kRoleNames, rCustom),
        sk::cont   ("group",      "Group",           1.0f, 16.0f, 1.0f, 1.0f, 0, ""),
        sk::choice ("link",       "Link",            kLinkNames, linkAuto),
        sk::choice ("scHolds",    "Sidechain Holds", kScHoldsNames, 0),

        sk::cont   ("depth",      "Carve Depth",     0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("maxCut",     "Max Cut",         1.0f, 12.0f, 0.5f, 6.0f, 1, "dB"),
        sk::choice ("speed",      "Carve Speed",     kSpeedNames, 1),
        sk::toggle ("keepLoud",   "Keep Loudness",   true),

        sk::choice ("lowEnd",     "Low End",         kLowEndNames, mOff),
        sk::cont   ("lowCut",     "Low Cut",         20.0f, 400.0f, 1.0f, 80.0f, 0, "Hz", 100.0f),

        sk::choice ("align",      "Align",           kAlignNames, mOff),
        sk::cont   ("alignRange", "Align Range",     1.0f, 10.0f, 0.5f, 10.0f, 1, "ms"),
        sk::cont   ("alignShift", "Manual Shift",    -10.0f, 10.0f, 0.05f, 0.0f, 2, "ms"),

        sk::choice ("polarity",   "Polarity",        kPolarityNames, mOff),

        sk::cont   ("weight",     "Weight",          0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),

        sk::cont   ("output",     "Output",          -12.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),

        sk::cont   ("roleShape",  "Role Shape",      0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("makeup",     "Make-up",         -12.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),

        sk::toggle ("match",      "Match",           true),
        sk::cont   ("glue",       "Glue",            0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont   ("through",    "Let Through",     10.0f, 60.0f, 1.0f, 30.0f, 0, "ms"),
    };

    // Presets set the role and the modules for it; Group, Link and Sidechain Holds are left alone.
    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Coven (listen only)",  {} },
            { "Cinematic Impact",     { { pRole, rImpact }, { pDepth, 60 }, { pLowEnd, mAuto }, { pAlign, mAuto }, { pPolarity, mAuto }, { pRoleShape, 70 } } },
            { "Cinematic Body",       { { pRole, rBody }, { pDepth, 40 }, { pPolarity, mOff }, { pRoleShape, 70 } } },
            { "Cinematic Sub",        { { pRole, rSub }, { pDepth, 30 }, { pSpeed, 2 }, { pRoleShape, 80 } } },
            { "Cinematic Tail",       { { pRole, rTail }, { pDepth, 70 }, { pSpeed, 2 }, { pLowEnd, mAuto }, { pAlign, mAuto }, { pPolarity, mAuto }, { pRoleShape, 70 } } },
            { "Air Layer",            { { pRole, rAir }, { pDepth, 60 }, { pLowEnd, mAuto }, { pAlign, mAuto }, { pRoleShape, 80 } } },
            { "Texture Bed",          { { pRole, rTexture }, { pDepth, 80 }, { pSpeed, 2 }, { pLowEnd, mAuto }, { pRoleShape, 60 } } },
            { "Magic Cast",           { { pRole, rTexture }, { pDepth, 70 }, { pSpeed, 2 }, { pLowEnd, mAuto }, { pWeight, 40 }, { pRoleShape, 60 } } },
            { "Magic Impact",         { { pRole, rImpact }, { pDepth, 55 }, { pSpeed, 0 }, { pLowEnd, mAuto }, { pAlign, mAuto }, { pPolarity, mAuto }, { pWeight, 45 }, { pRoleShape, 70 } } },
            { "Explosion Stack",      { { pRole, rBody }, { pDepth, 50 }, { pWeight, 65 }, { pRoleShape, 60 } } },
            { "Explosion Debris",     { { pRole, rTexture }, { pDepth, 75 }, { pSpeed, 1 }, { pLowEnd, mAuto }, { pWeight, 65 }, { pRoleShape, 60 } } },
            { "Footstep Layers",      { { pRole, rImpact }, { pDepth, 50 }, { pSpeed, 0 }, { pLowEnd, mManual }, { pLowCut, 120 }, { pAlign, mAuto }, { pAlignRange, 5 }, { pPolarity, mAuto }, { pRoleShape, 70 } } },
            { "Creature Roar",        { { pRole, rBody }, { pDepth, 40 }, { pSpeed, 1 }, { pWeight, 60 }, { pRoleShape, 60 } } },
            { "Creature Breath",      { { pRole, rTexture }, { pDepth, 70 }, { pSpeed, 2 }, { pLowEnd, mAuto }, { pAlign, mAuto }, { pRoleShape, 70 } } },
            { "UI Click Stack",       { { pRole, rImpact }, { pDepth, 50 }, { pSpeed, 0 }, { pLowEnd, mManual }, { pLowCut, 200 }, { pAlign, mAuto }, { pAlignRange, 3 }, { pPolarity, mAuto }, { pRoleShape, 80 } } },
            { "Sword Hit",            { { pRole, rImpact }, { pDepth, 60 }, { pSpeed, 0 }, { pLowEnd, mAuto }, { pAlign, mAuto }, { pPolarity, mAuto }, { pRoleShape, 70 } } },
            { "Sword Ring",           { { pRole, rTail }, { pDepth, 60 }, { pSpeed, 2 }, { pLowEnd, mManual }, { pLowCut, 250 }, { pRoleShape, 70 } } },
            { "Gunshot Crack",        { { pRole, rImpact }, { pDepth, 65 }, { pSpeed, 0 }, { pLowEnd, mAuto }, { pAlign, mAuto }, { pAlignRange, 5 }, { pPolarity, mAuto }, { pRoleShape, 80 } } },
            { "Gunshot Tail",         { { pRole, rTail }, { pDepth, 75 }, { pSpeed, 2 }, { pLowEnd, mAuto }, { pAlign, mAuto }, { pRoleShape, 70 } } },
            { "Whoosh Pass",          { { pRole, rAir }, { pDepth, 50 }, { pSpeed, 1 }, { pLowEnd, mAuto }, { pRoleShape, 70 } } },
            { "Punch Sub",            { { pRole, rSub }, { pDepth, 20 }, { pSpeed, 0 }, { pWeight, 60 }, { pRoleShape, 100 } } },
            { "Stack Master",         { { pRole, rMaster }, { pMatch, 1 }, { pGlue, 35 }, { pThrough, 30 } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pRole: return "What this layer is in the sound effect. Sub owns the lows, Body the low mids, Impact the attack range, Tail the mids after the hit, Air the highs, Texture fills and gives way everywhere. Master goes on the SFX bus where the layers meet: it shows the whole stack, keeps it as loud as the layers were before Coven, and glues it.";
            case pGroup: return "Layers with the same Group number belong to one sound effect and talk to each other; other groups are ignored. Give each effect in the session its own number.";
            case pLink: return "How this layer hears the others. Auto: the other Coven instances in the same host process if it sees any, else the sidechain if a signal is on it. Same process: only the instances. Sidechain: only the sidechain input (for Bitwig and sandboxed hosts).";
            case pScHolds: return "What you send to the sidechain: the other layers only, or all layers including this one (sent before the plugins); with All layers this layer's own input is taken away from it.";
            case pDepth: return "Spectral carving: in each of 24 bands this layer gives way where the other layers are strong and its role does not own the band, so the stack does not pile up. 0 is off.";
            case pMaxCut: return "The most the carving takes from any band.";
            case pSpeed: return "How fast the carving follows the sound: Fast for clicks and footsteps, Slow for long tails and beds.";
            case pKeepLoud: return "Makes up the level the carving and the low cut take away (in the bands the role owns), and the level the Role Shape compressor takes, so the layer keeps its loudness and the stack gets cleaner, not quieter. What the Role Shape filters remove on purpose is not made up: use Make-up for that.";
            case pLowEnd: return "Low-end ownership: only Sub and Body layers keep the sub region. Auto puts a smooth high-pass on this layer just above where the other layers' low end sits; Manual uses Low Cut. Off leaves the lows alone.";
            case pLowCut: return "The high-pass corner for Low End Manual (24 dB per octave).";
            case pAlign: return "Time alignment: Auto finds how late this layer's transients come against the other layers and moves it (up to Align Range), inside the plugin's fixed latency, so the host's delay compensation never changes. Sub and Body layers are the reference and are never moved by Auto. Manual uses Manual Shift.";
            case pAlignRange: return "The furthest Auto may move this layer, either way.";
            case pAlignShift: return "Align Manual: moves this layer in time (negative = earlier).";
            case pPolarity: return "Auto flips this layer's polarity when its low end fights the other layers' (they cancel). Invert always flips it. Sub and Body layers are not flipped by Auto.";
            case pWeight: return "One control for the stack's balance: above 50 % Sub and Body come forward, below it Air and Impact; the stack keeps its loudness. 50 % is neutral.";
            case pOutput: return "Output level of this layer, the last gain (it also sets the Master's level).";
            case pRoleShape: return "Shapes the layer into its role's range: Sub 25-120 Hz with a gentle even compressor, Body 50 Hz-1.2 kHz, Impact a sub cut, an attack lift and a fast compressor that lets the hit through, Tail 200 Hz-6 kHz smoothed, Air over 4 kHz with a fast gentle compressor, Texture the mids. 0 is off; Custom and Master have none.";
            case pMakeup: return "Gives back level by hand after the modules (the carve, the low cut, the Role Shape), in dB. The OUT card shows what the layer lost and what was made up.";
            case pMatch: return "Master: makes the stack as loud as its layers were before Coven, at the mixer's own faders. One steady gain that moves between hits, never a leveller, and it never lifts the peaks over -1 dB unless the layers' own sum already did. It needs the layers in the same process.";
            case pGlue: return "Master: a bus compressor over the whole stack, set against the stack's own loudness, so quiet and loud stacks get the same glue. Lows under 90 Hz and the LFE do not trigger it, all speakers move together, and what it takes comes back as one steady gain of 3 dB at most. 0 is off.";
            case pThrough: return "Master: how much of each hit passes before the glue takes hold.";
            default: return "";
        }
    }
}
