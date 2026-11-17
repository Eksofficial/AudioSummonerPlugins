#pragma once

// Forge-fire parameter table and presets.
//
// Six slots (three layers of a hit, then three bands), seven parameters each, then the globals.
// A slot's three knobs (A, B, C, all 0..100) and its Type mean what the slot's effect says:
//   Modal Bank : Tune, Ring, Bright; Type = Material
//   Saturate   : Drive, Tone, Edge;  Type = Flavor
//   Squash     : Squash, Attack, Release; Type = Mode
//   Pitch Drop : Depth, Time, Wobble; Type = Curve
// Adding an effect later: add its name to kFxNames, a row to the label tables, and its engine.

#include "SkParams.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace ffr
{
    constexpr int kSlots = 6, kFields = 7;
    enum Slot { sAttack = 0, sPump, sSustain, sLow, sMid, sHigh };
    enum Field { fFx = 0, fMix, fLevel, fA, fB, fC, fType };
    enum Fx { xOff = 0, xModal, xSaturate, xSquash, xPitch, kNumFx };
    enum Material { mAnvil = 0, mBlade, mBell, mPlate, mPipe, mCoins, kNumMats };
    enum Flavor { vEmber = 0, vSlag, vCinder, vQuench, vRust, vHammerhead, vMolten, kNumFlavors };
    enum SquashMode { qBrickwall = 0, qPump, qUpward, qCrush, kNumSquash };
    enum DropCurve { dDrop = 0, dDive, dSnap, dTumble, kNumCurves };

    inline constexpr int slotParam (int slot, int field) { return slot * kFields + field; }

    enum Global { pSense = kSlots * kFields, pAtkLen, pPumpLen, pXLow, pXHigh, pStems, pWet, pOutput, pCeiling, pSolo, kNumParams };
    enum Stems { stBands = 0, stLayers };

    inline const char* const kSlotNames[kSlots] = { "Attack", "Pump", "Sustain", "Low", "Mid", "High" };
    inline const char* const kFxNames[] = { "Off", "Modal Bank", "Saturate", "Squash", "Pitch Drop" };
    inline const char* const kMatNames[kNumMats] = { "Anvil", "Blade", "Bell", "Plate", "Pipe", "Coins" };
    inline const char* const kFlavorNames[kNumFlavors] = { "Ember", "Slag", "Cinder", "Quench", "Rust", "Hammerhead", "Molten" };
    inline const char* const kSquashNames[kNumSquash] = { "Brickwall", "Pump", "Upward", "Crush" };
    inline const char* const kCurveNames[kNumCurves] = { "Drop", "Dive", "Snap", "Tumble" };
    inline const char* const kStemNames[] = { "Bands", "Layers" };
    inline const char* const kSoloNames[] = { "Off", "Attack", "Pump", "Sustain", "Low", "Mid", "High" };

    // ---- what the knobs mean (0..100 to real values) ----
    inline float tuneHz (float a) { return 40.0f * std::pow (100.0f, a * 0.01f); }               // Modal: 40 Hz to 4 kHz
    inline float ringS (float b) { return 0.03f * std::pow (133.333f, b * 0.01f); }               // Modal: 0.03 to 4 s
    inline float driveDb (float a) { return a * 0.36f; }                                          // Saturate: 0 to 36 dB
    inline float squashAmt (float a) { return a * 0.01f; }                                        // Squash: 0..1
    inline float sqAttackMs (float b) { return 0.02f * std::pow (2500.0f, b * 0.01f); }           // Squash: 0.02 to 50 ms
    inline float sqReleaseMs (float c) { return 10.0f * std::pow (200.0f, c * 0.01f); }           // Squash: 10 ms to 2 s
    inline float depthSt (float a) { return a * 0.36f; }                                          // Pitch Drop: 0 to 36 semitones
    inline float dropS (float b) { return 0.03f * std::pow (66.667f, b * 0.01f); }                // Pitch Drop: 0.03 to 2 s
    inline float aFromHz (float hz) { return 100.0f * std::log (hz / 40.0f) / std::log (100.0f); }
    inline float bFromRing (float s) { return 100.0f * std::log (s / 0.03f) / std::log (133.333f); }
    inline float aFromDb (float db) { return db / 0.36f; }
    inline float bFromAtkMs (float ms) { return 100.0f * std::log (ms / 0.02f) / std::log (2500.0f); }
    inline float cFromRelMs (float ms) { return 100.0f * std::log (ms / 10.0f) / std::log (200.0f); }
    inline float bFromDropS (float s) { return 100.0f * std::log (s / 0.03f) / std::log (66.667f); }

    inline int typeCount (int fx)
    {
        switch (fx) { case xModal: return kNumMats; case xSaturate: return kNumFlavors; case xSquash: return kNumSquash; case xPitch: return kNumCurves; default: return 1; }
    }

    inline const char* typeName (int fx, int t)
    {
        t = std::max (0, std::min (typeCount (fx) - 1, t));
        switch (fx) { case xModal: return kMatNames[t]; case xSaturate: return kFlavorNames[t]; case xSquash: return kSquashNames[t]; case xPitch: return kCurveNames[t]; default: return "-"; }
    }

    // the name of a slot's A, B, C or Type knob for its effect
    inline const char* knobLabel (int fx, int field)
    {
        static const char* const L[kNumFx][4] = {
            { "A", "B", "C", "Type" }, { "Tune", "Ring", "Bright", "Material" }, { "Drive", "Tone", "Edge", "Flavor" },
            { "Squash", "Attack", "Release", "Mode" }, { "Depth", "Time", "Wobble", "Curve" } };
        const int k = field - fA;
        return (k >= 0 && k < 4 && fx >= 0 && fx < kNumFx) ? L[fx][k] : "";
    }

    // the text for a knob's value, for its effect
    inline std::string knobText (int fx, int field, double v)
    {
        char b[48];
        if (field == fType) return typeName (fx, (int) std::lround (v));
        const float a = (float) v;
        switch (fx)
        {
            case xModal:
                if (field == fA) { const float h = tuneHz (a); std::snprintf (b, sizeof b, h < 1000.0f ? "%.0f Hz" : "%.2f kHz", h < 1000.0f ? h : h * 0.001f); }
                else if (field == fB) { const float s = ringS (a); std::snprintf (b, sizeof b, s < 1.0f ? "%.0f ms" : "%.1f s", s < 1.0f ? s * 1000.0f : s); }
                else std::snprintf (b, sizeof b, "%.0f %%", v);
                return b;
            case xSaturate:
                if (field == fA) std::snprintf (b, sizeof b, "%.0f dB", driveDb (a));
                else if (field == fB) std::snprintf (b, sizeof b, a < 49.5f ? "dark %.0f" : (a > 50.5f ? "bright %.0f" : "even"), a < 49.5f ? 50.0f - a : a - 50.0f);
                else std::snprintf (b, sizeof b, "%.0f %%", v);
                return b;
            case xSquash:
                if (field == fA) std::snprintf (b, sizeof b, "%.0f %%", v);
                else if (field == fB) { const float m = sqAttackMs (a); std::snprintf (b, sizeof b, m < 1.0f ? "%.2f ms" : "%.1f ms", m); }
                else { const float m = sqReleaseMs (a); std::snprintf (b, sizeof b, m < 1000.0f ? "%.0f ms" : "%.1f s", m < 1000.0f ? m : m * 0.001f); }
                return b;
            case xPitch:
                if (field == fA) std::snprintf (b, sizeof b, "-%.0f st", depthSt (a));
                else if (field == fB) { const float s = dropS (a); std::snprintf (b, sizeof b, s < 1.0f ? "%.0f ms" : "%.2f s", s < 1.0f ? s * 1000.0f : s); }
                else std::snprintf (b, sizeof b, "%.0f %%", v);
                return b;
            default: std::snprintf (b, sizeof b, "%.0f", v); return b;
        }
    }

#define FF_SLOT(P, N, FX, MIX, A, B, C, TYPE) \
        sk::choice (P "Fx", N " Effect", kFxNames, FX), \
        sk::cont   (P "Mix", N " Mix", 0.0f, 300.0f, 1.0f, MIX, 0, "%"), \
        sk::cont   (P "Level", N " Level", -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"), \
        sk::cont   (P "A", N " Knob A", 0.0f, 100.0f, 1.0f, A, 0, "%"), \
        sk::cont   (P "B", N " Knob B", 0.0f, 100.0f, 1.0f, B, 0, "%"), \
        sk::cont   (P "C", N " Knob C", 0.0f, 100.0f, 1.0f, C, 0, "%"), \
        sk::cont   (P "Type", N " Type", 0.0f, 7.0f, 1.0f, TYPE, 0, "")

    // defaults: every Mix is 100 and every effect is gentle. Attack gets a quiet anvil ring, Low a warm saturation, High a faint
    // blade shimmer; the rest are Off with gentle knobs (so switching one on is never a shock).
    inline const sk::ParamInfo kParams[kNumParams] =
    {
        FF_SLOT ("atk", "Attack",  xModal,    100.0f, 37.0f, 50.0f, 40.0f, 0.0f),
        FF_SLOT ("pmp", "Pump",    xOff,      100.0f, 25.0f, 50.0f, 40.0f, 0.0f),
        FF_SLOT ("sus", "Sustain", xOff,      100.0f, 25.0f, 50.0f, 40.0f, 0.0f),
        FF_SLOT ("low", "Low",     xSaturate, 100.0f, 14.0f, 50.0f, 25.0f, 0.0f),
        FF_SLOT ("mid", "Mid",     xOff,      100.0f, 25.0f, 50.0f, 40.0f, 0.0f),
        FF_SLOT ("hi",  "High",    xModal,    100.0f, 90.0f, 40.0f, 40.0f, 1.0f),
        sk::cont   ("sense",   "Sense",          0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont   ("atkLen",  "Attack Length",  1.0f, 40.0f, 0.1f, 8.0f, 1, "ms", 8.0f),
        sk::cont   ("pumpLen", "Pump Length",    10.0f, 250.0f, 1.0f, 60.0f, 0, "ms", 60.0f),
        sk::cont   ("xLow",    "Low Crossover",  60.0f, 600.0f, 1.0f, 200.0f, 0, "Hz", 200.0f),
        sk::cont   ("xHigh",   "High Crossover", 1000.0f, 8000.0f, 1.0f, 2500.0f, 0, "Hz", 2500.0f),
        sk::choice ("stems",   "Export Stems",   kStemNames, stBands),
        sk::cont   ("wet",     "Wet",            0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("output",  "Output",         -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling", "Ceiling",        -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::choice ("solo",    "Solo Part",      kSoloNames, 0),
    };
#undef FF_SLOT

    // ---- presets ----
    using Vals = std::vector<std::pair<int, float>>;

    inline void setSlot (Vals& v, int slot, int fx, float mix, float level, float a, float b, float c, int type)
    {
        v.push_back ({ slotParam (slot, fFx), (float) fx });  v.push_back ({ slotParam (slot, fMix), mix });  v.push_back ({ slotParam (slot, fLevel), level });
        v.push_back ({ slotParam (slot, fA), a });            v.push_back ({ slotParam (slot, fB), b });      v.push_back ({ slotParam (slot, fC), c });
        v.push_back ({ slotParam (slot, fType), (float) type });
    }
    inline void modal (Vals& v, int slot, float mix, float level, float hz, float ring, float bright, int mat)
    { setSlot (v, slot, xModal, mix, level, aFromHz (hz), bFromRing (ring), bright, mat); }
    inline void saturate (Vals& v, int slot, float mix, float level, float dbDrive, float tone, float edge, int flavor)
    { setSlot (v, slot, xSaturate, mix, level, aFromDb (dbDrive), tone, edge, flavor); }
    inline void squash (Vals& v, int slot, float mix, float level, float amount, float atkMs, float relMs, int mode)
    { setSlot (v, slot, xSquash, mix, level, amount, bFromAtkMs (atkMs), cFromRelMs (relMs), mode); }
    inline void drop (Vals& v, int slot, float mix, float level, float semis, float secs, float wobble, int curve)
    { setSlot (v, slot, xPitch, mix, level, semis / 0.36f, bFromDropS (secs), wobble, curve); }
    inline void off (Vals& v, int slot) { v.push_back ({ slotParam (slot, fFx), (float) xOff }); }

    // Presets are gentle by default (Mix 100 is the calibrated amount; the modal bank can go to 300). The last few are loud on purpose.
    inline std::vector<sk::Preset> makePresets()
    {
        std::vector<sk::Preset> ps;
        auto add = [&] (const char* name, auto build) { Vals v; build (v); ps.push_back ({ name, v }); };

        add ("Forge-fire", [] (Vals&) {});
        // sound candy
        add ("Warm Hits", [] (Vals& v) { saturate (v, sAttack, 100, 0, 6, 45, 30, vEmber); saturate (v, sLow, 100, 0, 5, 50, 25, vEmber); off (v, sHigh); });
        add ("Glint on Top", [] (Vals& v) { off (v, sAttack); off (v, sLow); modal (v, sHigh, 100, 0, 3800, 0.3f, 70, mCoins); });
        add ("Weight and Snap", [] (Vals& v) { v.push_back ({ slotParam (sAttack, fLevel), 2.0f }); v.push_back ({ slotParam (sSustain, fLevel), -1.5f }); v.push_back ({ slotParam (sLow, fLevel), 1.5f }); off (v, sAttack); off (v, sLow); off (v, sHigh); });
        add ("Glue the Body", [] (Vals& v) { squash (v, sPump, 100, 0, 30, 6, 160, qBrickwall); off (v, sAttack); off (v, sLow); off (v, sHigh); });
        add ("Tighten the Tail", [] (Vals& v) { squash (v, sSustain, 100, 0, 35, 10, 120, qBrickwall); off (v, sAttack); off (v, sLow); off (v, sHigh); });
        add ("Open the Room", [] (Vals& v) { squash (v, sSustain, 80, 0, 40, 15, 500, qUpward); off (v, sAttack); off (v, sLow); off (v, sHigh); });
        add ("Soften", [] (Vals& v) { off (v, sAttack); off (v, sLow); off (v, sHigh); v.push_back ({ slotParam (sAttack, fLevel), -4.0f }); v.push_back ({ slotParam (sSustain, fLevel), 1.5f }); });
        add ("Dry Punch", [] (Vals& v) { off (v, sAttack); off (v, sLow); off (v, sHigh); v.push_back ({ slotParam (sAttack, fLevel), 4.0f }); v.push_back ({ slotParam (sSustain, fLevel), -3.0f }); v.push_back ({ slotParam (sLow, fLevel), 1.5f }); });
        add ("Rust Air", [] (Vals& v) { saturate (v, sHigh, 100, 0, 5, 62, 55, vRust); off (v, sAttack); off (v, sLow); });
        add ("Molten Highs", [] (Vals& v) { saturate (v, sHigh, 100, 0, 6, 58, 40, vMolten); off (v, sAttack); off (v, sLow); });
        add ("Slag Bite", [] (Vals& v) { saturate (v, sPump, 100, 0, 6, 52, 30, vSlag); off (v, sAttack); off (v, sLow); off (v, sHigh); });
        add ("Cinder Floor", [] (Vals& v) { saturate (v, sLow, 100, 0, 8, 40, 35, vCinder); off (v, sAttack); off (v, sHigh); });
        add ("Quench the Mix", [] (Vals& v) { saturate (v, sSustain, 100, 0, 7, 48, 45, vQuench); off (v, sAttack); off (v, sLow); off (v, sHigh); });
        add ("Hammerhead Light", [] (Vals& v) { saturate (v, sAttack, 100, 0, 8, 50, 25, vHammerhead); off (v, sLow); off (v, sHigh); });
        // metal
        add ("Anvil Strike", [] (Vals& v) { modal (v, sAttack, 242, 0, 180, 0.5f, 40, mAnvil); off (v, sLow); off (v, sHigh); });
        add ("Sword Clash", [] (Vals& v) { modal (v, sAttack, 220, 0, 900, 1.0f, 60, mBlade); modal (v, sHigh, 100, 0, 3200, 0.5f, 65, mBlade); off (v, sLow); });
        add ("Tolling Hit", [] (Vals& v) { modal (v, sAttack, 220, 0, 330, 1.8f, 45, mBell); off (v, sLow); off (v, sHigh); });
        add ("Shield Wall", [] (Vals& v) { modal (v, sAttack, 220, 0, 500, 0.45f, 55, mPlate); modal (v, sPump, 198, 0, 300, 0.3f, 40, mPlate); off (v, sLow); off (v, sHigh); });
        add ("Coin Hoard", [] (Vals& v) { off (v, sAttack); off (v, sLow); modal (v, sMid, 90, 0, 1800, 0.2f, 60, mCoins); modal (v, sHigh, 110, 0, 3500, 0.25f, 75, mCoins); });
        add ("Organ Pipe Hit", [] (Vals& v) { off (v, sAttack); off (v, sLow); off (v, sHigh); modal (v, sPump, 242, 0, 150, 1.0f, 35, mPipe); });
        add ("Gong Foot", [] (Vals& v) { off (v, sAttack); off (v, sHigh); modal (v, sLow, 120, 0, 70, 2.0f, 25, mBell); });
        add ("Armoury", [] (Vals& v) { modal (v, sAttack, 220, 0, 420, 0.6f, 55, mPlate); modal (v, sLow, 80, 0, 110, 0.8f, 30, mAnvil); modal (v, sMid, 70, 0, 1400, 0.35f, 60, mCoins); modal (v, sHigh, 90, 0, 3800, 0.3f, 70, mBlade); });
        add ("Dwarven Hall", [] (Vals& v) { modal (v, sAttack, 242, 0, 130, 1.2f, 30, mAnvil); modal (v, sPump, 220, 0, 65, 1.6f, 25, mBell); modal (v, sSustain, 60, 0, 98, 2.0f, 20, mPipe); off (v, sLow); off (v, sHigh); });
        // drops
        add ("Boom Drop", [] (Vals& v) { drop (v, sAttack, 60, 0, 18, 0.3f, 10, dDrop); modal (v, sLow, 100, 0, 60, 1.0f, 20, mAnvil); off (v, sHigh); });
        add ("Falling Blade", [] (Vals& v) { drop (v, sHigh, 70, 0, 12, 0.5f, 0, dDive); modal (v, sAttack, 176, 0, 800, 0.7f, 50, mBlade); off (v, sLow); });
        add ("Burp", [] (Vals& v) { drop (v, sPump, 100, 0, 7, 0.15f, 0, dSnap); off (v, sAttack); off (v, sLow); off (v, sHigh); });
        add ("Tumbling Down", [] (Vals& v) { drop (v, sSustain, 70, 0, 20, 1.2f, 40, dTumble); off (v, sAttack); off (v, sLow); off (v, sHigh); });
        // loud on purpose
        add ("Brickwall Hammer", [] (Vals& v) { squash (v, sPump, 100, 0, 90, 0.3f, 80, qBrickwall); off (v, sAttack); off (v, sLow); off (v, sHigh); });
        add ("Pumping Forge", [] (Vals& v) { squash (v, sSustain, 100, 0, 75, 3, 250, qPump); off (v, sAttack); off (v, sLow); off (v, sHigh); });
        add ("Crush Everything", [] (Vals& v) { squash (v, sPump, 100, -2, 100, 0.02f, 40, qCrush); squash (v, sMid, 60, -3, 85, 0.1f, 60, qCrush); off (v, sAttack); off (v, sLow); off (v, sHigh); });
        add ("Everything Is Metal", [] (Vals& v) {
            modal (v, sAttack, 264, 0, 300, 0.8f, 50, mAnvil); saturate (v, sPump, 100, -3, 14, 55, 50, vSlag);
            squash (v, sSustain, 100, 0, 60, 5, 300, qPump); modal (v, sLow, 110, 0, 80, 1.5f, 30, mBell);
            modal (v, sMid, 100, 0, 1500, 0.4f, 60, mPlate); saturate (v, sHigh, 100, -3, 12, 65, 60, vMolten); });
        // more (1.3): game foley, music, and a few strange ones
        add ("Door Slam", [] (Vals& v) { modal (v, sAttack, 144, 0, 110, 0.6f, 35, mPlate); saturate (v, sPump, 50, -2, 12, 40, 40, vEmber); modal (v, sLow, 96, 0, 55, 0.9f, 20, mPipe); off (v, sHigh); });
        add ("Chainmail Rain", [] (Vals& v) { off (v, sAttack); modal (v, sMid, 108, 0, 2200, 0.25f, 70, mCoins); modal (v, sHigh, 144, 0, 4200, 0.2f, 80, mCoins); });
        add ("Heavy Gate", [] (Vals& v) { modal (v, sAttack, 132, 0, 90, 1.6f, 25, mPipe); squash (v, sPump, 70, -2, 70, 1.0f, 150, qBrickwall); drop (v, sLow, 50, 0, 12, 0.5f, 10, dDrop); off (v, sHigh); });
        add ("Ringing Shield", [] (Vals& v) { modal (v, sAttack, 180, 0, 650, 1.4f, 65, mPlate); modal (v, sHigh, 108, 0, 3000, 0.7f, 70, mBell); });
        add ("War Drum Thud", [] (Vals& v) { drop (v, sAttack, 60, 0, 14, 0.25f, 5, dDrop); saturate (v, sLow, 50, -2, 10, 40, 30, vEmber); off (v, sMid); off (v, sHigh); });
        add ("Crushed Armour", [] (Vals& v) { saturate (v, sAttack, 60, -3, 18, 55, 60, vSlag); squash (v, sPump, 80, -1, 85, 0.1f, 80, qCrush); modal (v, sMid, 84, 0, 1100, 0.4f, 55, mPlate); off (v, sHigh); });
        add ("Temple Bell Hit", [] (Vals& v) { modal (v, sAttack, 120, 0, 260, 3.2f, 35, mBell); modal (v, sPump, 96, 0, 520, 2.2f, 50, mBell); off (v, sHigh); });
        add ("Golem Footstep", [] (Vals& v) { drop (v, sAttack, 70, 0, 20, 0.3f, 15, dDive); modal (v, sLow, 144, 0, 75, 1.0f, 20, mAnvil); saturate (v, sPump, 40, -3, 14, 35, 55, vCinder); off (v, sHigh); });
        add ("Glass Forge", [] (Vals& v) { off (v, sAttack); modal (v, sMid, 96, 0, 2400, 0.9f, 80, mBell); saturate (v, sHigh, 60, -3, 12, 80, 45, vMolten); });
        add ("Blacksmith Loop", [] (Vals& v) { modal (v, sAttack, 156, 0, 240, 0.4f, 50, mAnvil); squash (v, sSustain, 50, 0, 60, 4, 200, qPump); modal (v, sHigh, 96, 0, 3300, 0.3f, 65, mBlade); });
        add ("Dungeon Echo Hit", [] (Vals& v) { modal (v, sAttack, 120, 0, 160, 2.8f, 40, mPipe); modal (v, sSustain, 60, -3, 80, 3.5f, 30, mPipe); off (v, sHigh); });
        add ("Cannon Shot", [] (Vals& v) { drop (v, sAttack, 80, 0, 28, 0.2f, 0, dSnap); squash (v, sPump, 100, 0, 90, 0.05f, 60, qBrickwall); saturate (v, sLow, 60, -3, 16, 40, 40, vHammerhead); off (v, sHigh); });
        add ("Magic Anvil", [] (Vals& v) { modal (v, sAttack, 144, 0, 330, 1.8f, 60, mBell); drop (v, sPump, 50, 0, 7, 0.4f, 40, dTumble); saturate (v, sHigh, 50, -3, 10, 70, 50, vMolten); });
        add ("Lead Pipe", [] (Vals& v) { modal (v, sAttack, 204, 0, 410, 0.7f, 40, mPipe); off (v, sPump); off (v, sHigh); });
        add ("Grit and Bite", [] (Vals& v) { saturate (v, sAttack, 60, -3, 20, 65, 70, vRust); saturate (v, sMid, 50, -3, 14, 60, 60, vSlag); off (v, sHigh); });
        add ("Drum Bus Glue", [] (Vals& v) { off (v, sAttack); squash (v, sPump, 60, 0, 55, 10, 180, qPump); squash (v, sSustain, 40, 0, 40, 8, 300, qUpward); off (v, sHigh); });
        add ("Sub Thump", [] (Vals& v) { off (v, sAttack); drop (v, sLow, 100, 0, 24, 0.4f, 0, dDrop); off (v, sMid); off (v, sHigh); });
        add ("Tin Can Clank", [] (Vals& v) { modal (v, sAttack, 168, 0, 1300, 0.35f, 55, mPipe); modal (v, sMid, 96, 0, 2600, 0.2f, 65, mPlate); off (v, sHigh); });
        add ("Spring Forward", [] (Vals& v) { drop (v, sHigh, 90, 0, 10, 0.25f, 60, dTumble); modal (v, sAttack, 96, 0, 700, 0.6f, 50, mBlade); });
        add ("Only the Body", [] (Vals& v) { v.push_back ({ slotParam (sAttack, fLevel), -12.0f }); v.push_back ({ slotParam (sPump, fLevel), 3.0f }); v.push_back ({ slotParam (sSustain, fLevel), -4.0f }); off (v, sAttack); off (v, sHigh); });
        add ("Bright Strike", [] (Vals& v) { modal (v, sAttack, 132, 0, 1600, 0.5f, 90, mBlade); saturate (v, sHigh, 50, -2, 14, 85, 50, vQuench); off (v, sPump); });
        return ps;
    }

    inline const std::vector<sk::Preset>& presets() { static const std::vector<sk::Preset> p = makePresets(); return p; }

    inline const char* help (int p)
    {
        if (p < kSlots * kFields)
        {
            const char* who = kSlotNames[p / kFields];
            static thread_local std::string s;
            switch (p % kFields)
            {
                case fFx: s = std::string ("The effect on the ") + who + " part: Modal Bank (struck metal), Saturate (seven flavors of distortion), Squash (an over-the-top compressor) or Pitch Drop. Off leaves the part as it is."; break;
                case fMix: s = std::string ("How much of the effect the ") + who + " part gets. 100 % is the calibrated amount. Modal Bank adds its ring to the part (up to 300 % for more); Saturate, Squash and Pitch Drop cross from the part to the effect."; break;
                case fLevel: s = std::string ("Level of the ") + who + " part after its effect: with no effect it is a transient shaper or a band gain."; break;
                case fA: s = "First knob. Modal Bank: Tune (the root pitch). Saturate: Drive. Squash: how hard it squashes (threshold and ratio together). Pitch Drop: Depth (how far the pitch falls)."; break;
                case fB: s = "Second knob. Modal Bank: Ring (how long it rings). Saturate: Tone (dark to bright). Squash: Attack. Pitch Drop: Time (how long the fall takes)."; break;
                case fC: s = "Third knob. Modal Bank: Bright (how long the high partials ring). Saturate: Edge (what it does is different for each flavor: bias, rectifying, stickiness, harmonics, asymmetry, slew). Squash: Release. Pitch Drop: Wobble."; break;
                default: s = "What kind. Modal Bank: the metal (Anvil, Blade, Bell, Plate, Pipe, Coins). Saturate: the flavor (Ember, Slag, Cinder, Quench, Rust, Hammerhead, Molten). Squash: the mode (Brickwall, Pump, Upward, Crush). Pitch Drop: the curve (Drop, Dive, Snap, Tumble)."; break;
            }
            return s.c_str();
        }
        switch (p)
        {
            case pSense: return "How readily a sound counts as a hit. Low: only the hardest. High: even soft knocks. Steady sound is always Sustain.";
            case pAtkLen: return "How long the Attack part is, from the start of a hit.";
            case pPumpLen: return "How long the Pump part is, the body after the attack, before the sound settles into Sustain.";
            case pXLow: return "Where Low ends and Mid begins.";
            case pXHigh: return "Where Mid ends and High begins.";
            case pWet: return "A parallel path for the whole plugin: 100 % is everything processed, lower brings in the original sound (time-aligned). The stems are not affected.";
            case pStems: return "What the stem export (the chip at the bottom) writes: the three Bands (Low, Mid, High: the whole chain, so they add up to the plugin's output) or the three Layers of a hit (Attack, Pump, Sustain: after their effects, before the bands). Each is a mono file.";
            case pOutput: return "Output level.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            case pSolo: return "Hear only one part, after its effect: Attack, Pump, Sustain (the three layers of a hit) or Low, Mid, High (the three bands). Off hears them all. The SOLO button solos the part you are looking at.";
            default: return "";
        }
    }
}
