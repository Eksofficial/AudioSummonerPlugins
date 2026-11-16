#pragma once

// Forge-fire parameter table and presets.
//
// Six slots (three layers of a hit, then three bands), seven parameters each, then the globals.
// Adding an effect later: add its name to kFx and a case in the engine; the knobs (Tune, Ring,
// Bright, Material) are generic and can mean something else for another effect.

#include "SkParams.h"
#include <string>

namespace ffr
{
    constexpr int kSlots = 6, kFields = 7;
    enum Slot { sAttack = 0, sPump, sSustain, sLow, sMid, sHigh };
    enum Field { fFx = 0, fMix, fLevel, fTune, fRing, fBright, fMat };
    enum Fx { xOff = 0, xModal, kNumFx };
    enum Material { mAnvil = 0, mBlade, mBell, mPlate, mPipe, mCoins, kNumMats };

    inline constexpr int slotParam (int slot, int field) { return slot * kFields + field; }

    enum Global { pSense = kSlots * kFields, pAtkLen, pPumpLen, pXLow, pXHigh, pOutput, pCeiling, kNumParams };

    inline const char* const kSlotNames[kSlots] = { "Attack", "Pump", "Sustain", "Low", "Mid", "High" };
    inline const char* const kFxNames[] = { "Off", "Modal Bank" };
    inline const char* const kMatNames[] = { "Anvil", "Blade", "Bell", "Plate", "Pipe", "Coins" };

#define FF_SLOT(P, N, FX, MIX, TUNE, RING, MAT) \
        sk::choice (P "Fx", N " Effect", kFxNames, FX), \
        sk::cont   (P "Mix", N " Mix", 0.0f, 100.0f, 1.0f, MIX, 0, "%"), \
        sk::cont   (P "Level", N " Level", -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"), \
        sk::cont   (P "Tune", N " Tune", 40.0f, 4000.0f, 1.0f, TUNE, 0, "Hz", 400.0f), \
        sk::cont   (P "Ring", N " Ring", 0.03f, 4.0f, 0.01f, RING, 2, "s", 0.5f), \
        sk::cont   (P "Bright", N " Bright", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"), \
        sk::choice (P "Mat", N " Material", kMatNames, MAT)

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        FF_SLOT ("atk", "Attack",  1, 60.0f, 220.0f, 0.5f,  mAnvil),
        FF_SLOT ("pmp", "Pump",    0, 50.0f, 400.0f, 0.4f,  mPlate),
        FF_SLOT ("sus", "Sustain", 0, 50.0f, 180.0f, 0.8f,  mPipe),
        FF_SLOT ("low", "Low",     0, 50.0f, 90.0f,  0.9f,  mBell),
        FF_SLOT ("mid", "Mid",     0, 50.0f, 600.0f, 0.5f,  mPlate),
        FF_SLOT ("hi",  "High",    1, 40.0f, 2600.0f, 0.25f, mBlade),
        sk::cont ("sense",   "Sense",         0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont ("atkLen",  "Attack Length", 1.0f, 40.0f, 0.1f, 8.0f, 1, "ms", 8.0f),
        sk::cont ("pumpLen", "Pump Length",   10.0f, 250.0f, 1.0f, 60.0f, 0, "ms", 60.0f),
        sk::cont ("xLow",    "Low Crossover", 60.0f, 600.0f, 1.0f, 200.0f, 0, "Hz", 200.0f),
        sk::cont ("xHigh",   "High Crossover", 1000.0f, 8000.0f, 1.0f, 2500.0f, 0, "Hz", 2500.0f),
        sk::cont ("output",  "Output",        -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("ceiling", "Ceiling",       -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
    };
#undef FF_SLOT

    // one slot of a preset: effect, mix %, level dB, tune Hz, ring s, bright %, material
    inline void setSlot (std::vector<std::pair<int, float>>& v, int slot, int fx, float mix, float level, float tune, float ring, float bright, int mat)
    {
        v.push_back ({ slotParam (slot, fFx), (float) fx });
        v.push_back ({ slotParam (slot, fMix), mix });
        v.push_back ({ slotParam (slot, fLevel), level });
        v.push_back ({ slotParam (slot, fTune), tune });
        v.push_back ({ slotParam (slot, fRing), ring });
        v.push_back ({ slotParam (slot, fBright), bright });
        v.push_back ({ slotParam (slot, fMat), (float) mat });
    }

    inline std::vector<sk::Preset> makePresets()
    {
        std::vector<sk::Preset> ps;
        auto add = [&] (const char* name, auto build) { std::vector<std::pair<int, float>> v; build (v); ps.push_back ({ name, v }); };
        auto off = [] (std::vector<std::pair<int, float>>& v, int slot) { v.push_back ({ slotParam (slot, fFx), (float) xOff }); };

        add ("Forge-fire", [] (auto&) {});
        add ("Anvil Strike", [&] (auto& v) { setSlot (v, sAttack, xModal, 80, 0, 180, 0.55f, 40, mAnvil); off (v, sHigh); });
        add ("Sword Clash", [&] (auto& v) { setSlot (v, sAttack, xModal, 70, 0, 900, 1.1f, 60, mBlade); setSlot (v, sHigh, xModal, 55, 0, 3200, 0.6f, 70, mBlade); });
        add ("Tolling Hit", [&] (auto& v) { setSlot (v, sAttack, xModal, 55, 0, 330, 2.0f, 45, mBell); setSlot (v, sSustain, xOff, 50, -3, 180, 0.8f, 50, mPipe); off (v, sHigh); });
        add ("Shield Wall", [&] (auto& v) { setSlot (v, sAttack, xModal, 65, 0, 500, 0.5f, 55, mPlate); setSlot (v, sPump, xModal, 40, 0, 300, 0.35f, 40, mPlate); setSlot (v, sSustain, xOff, 50, -6, 180, 0.8f, 50, mPipe); off (v, sHigh); });
        add ("Coin Hoard", [&] (auto& v) { off (v, sAttack); setSlot (v, sMid, xModal, 50, 0, 1800, 0.2f, 60, mCoins); setSlot (v, sHigh, xModal, 80, 0, 3500, 0.25f, 75, mCoins); });
        add ("Organ Pipe Hit", [&] (auto& v) { off (v, sAttack); setSlot (v, sPump, xModal, 70, 0, 150, 1.2f, 35, mPipe); off (v, sHigh); });
        add ("Gong Foot", [&] (auto& v) { setSlot (v, sAttack, xOff, 50, 0, 220, 0.5f, 50, mAnvil); setSlot (v, sLow, xModal, 60, 0, 70, 2.2f, 25, mBell); off (v, sHigh); });
        add ("Dry Punch", [&] (auto& v) { off (v, sAttack); off (v, sHigh); v.push_back ({ slotParam (sAttack, fLevel), 6.0f }); v.push_back ({ slotParam (sSustain, fLevel), -6.0f }); v.push_back ({ slotParam (sLow, fLevel), 2.0f }); });
        add ("Soften", [&] (auto& v) { off (v, sAttack); off (v, sHigh); v.push_back ({ slotParam (sAttack, fLevel), -9.0f }); v.push_back ({ slotParam (sSustain, fLevel), 3.0f }); });
        add ("Armoury", [&] (auto& v) { setSlot (v, sAttack, xModal, 60, 0, 420, 0.7f, 55, mPlate); setSlot (v, sLow, xModal, 45, 0, 110, 0.9f, 30, mAnvil); setSlot (v, sMid, xModal, 40, 0, 1400, 0.4f, 60, mCoins); setSlot (v, sHigh, xModal, 50, 0, 3800, 0.35f, 70, mBlade); });
        add ("Dwarven Hall", [&] (auto& v) { setSlot (v, sAttack, xModal, 70, 0, 130, 1.4f, 30, mAnvil); setSlot (v, sPump, xModal, 50, 0, 65, 1.8f, 25, mBell); setSlot (v, sSustain, xModal, 30, -3, 98, 2.5f, 20, mPipe); off (v, sHigh); });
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
                case fFx: s = std::string ("The effect on the ") + who + " part. Off leaves it as it is."; break;
                case fMix: s = std::string ("How much of the ") + who + " part is the effect and how much is the part itself."; break;
                case fLevel: s = std::string ("Level of the ") + who + " part after its effect: with no effect it is a transient shaper or a band gain."; break;
                case fTune: s = "The root pitch of the metal."; break;
                case fRing: s = "How long the metal rings."; break;
                case fBright: s = "Dark to bright: how long and how loud the high partials ring against the low ones."; break;
                default: s = "What the metal is: Anvil (a bar, short and heavy), Blade (a long thin beam), Bell (a hum under a ring), Plate (a shield or armour), Pipe (a hollow tube) or Coins (a quick scatter of clinks)."; break;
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
            case pOutput: return "Output level.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            default: return "";
        }
    }
}
