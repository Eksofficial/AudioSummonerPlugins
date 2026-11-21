#pragma once

// Fracture parameter table and presets: an impact that remembers every hit.

#include "SkParams.h"
#include <vector>

namespace frc
{
    enum ParamIndex
    {
        pMaterial, pWear, pDamage, pRadius, pScatter, pPosX, pPosY,
        pHoles, pDetune, pBrittle, pRattle, pDebris,
        pCollapse, pSens, pAutoReset, pSeed, pStages,
        pMix, pOutput, pCeiling,
        kNumParams
    };

    // 0 is the ARM INPUT toggle (as in Temper), then STRIKE (plays your sound through it) and REPAIR
    enum Command { cmdArm = 0, cmdStrike = 1, cmdRepair = 2 };

    constexpr int kGrid = 5, kCells = kGrid * kGrid;
    inline const char* const kMaterialNames[7] = { "Wood", "Ceramic", "Metal", "Stone", "Ice", "Bone", "Plastic" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("material", "Material",      kMaterialNames, 0),
        sk::cont   ("wear",     "Wear",          0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont   ("damage",   "Damage",        0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("radius",   "Radius",        0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("scatter",  "Scatter",       0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("posx",     "Strike X",      0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("posy",     "Strike Y",      0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("holes",    "Holes",         0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("detune",   "Detune",        0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("brittle",  "Brittleness",   0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("rattle",   "Rattle",        0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("debris",   "Debris",        0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::toggle ("collapse", "Collapse", true),
        sk::cont   ("sens",     "Sensitivity",   0.0f, 100.0f, 1.0f, 55.0f, 0, "%"),
        sk::toggle ("autoreset", "Repair On Play", true),
        sk::cont   ("seed",     "Seed",          0.0f, 100.0f, 1.0f, 7.0f, 0, ""),
        sk::cont   ("stages",   "Stages",        3.0f, 8.0f, 1.0f, 5.0f, 0, ""),
        sk::cont   ("mix",      "Mix",           0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("output",   "Output",        -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",  "Ceiling",       -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
    };

    inline std::vector<sk::Preset> makePresets()
    {
        using V = std::vector<std::pair<int, float>>;
        std::vector<sk::Preset> ps;
        auto add = [&] (const char* name, V v) { ps.push_back ({ name, v }); };
        add ("Fracture", {});
        add ("Wooden Crate",   { { pMaterial, 0 }, { pWear, 30 }, { pHoles, 55 }, { pRattle, 55 }, { pDebris, 60 }, { pBrittle, 60 } });
        add ("Clay Pot",       { { pMaterial, 1 }, { pWear, 45 }, { pHoles, 70 }, { pDetune, 40 }, { pDebris, 75 }, { pRadius, 60 } });
        add ("Iron Door",      { { pMaterial, 2 }, { pWear, 18 }, { pHoles, 50 }, { pDetune, 70 }, { pRattle, 70 }, { pDebris, 25 }, { pBrittle, 25 } });
        add ("Stone Statue",   { { pMaterial, 3 }, { pWear, 22 }, { pHoles, 55 }, { pBrittle, 65 }, { pDebris, 85 }, { pRadius, 55 } });
        add ("Ice Wall",       { { pMaterial, 4 }, { pWear, 35 }, { pHoles, 75 }, { pDetune, 55 }, { pDebris, 80 }, { pRadius, 70 } });
        add ("Old Bone",       { { pMaterial, 5 }, { pWear, 28 }, { pHoles, 60 }, { pRattle, 60 }, { pBrittle, 55 } });
        add ("Plastic Case",   { { pMaterial, 6 }, { pWear, 25 }, { pHoles, 40 }, { pRattle, 70 }, { pDebris, 35 }, { pBrittle, 45 } });
        add ("One Hit Smash",  { { pWear, 100 }, { pRadius, 100 }, { pDebris, 90 } });
        add ("Slow Wear",      { { pWear, 8 }, { pScatter, 60 }, { pRadius, 25 } });
        add ("Cracked Already", { { pDamage, 55 } });
        add ("No Collapse",    { { pCollapse, 0 }, { pWear, 40 } });
        return ps;
    }
    inline const std::vector<sk::Preset>& presets() { static const std::vector<sk::Preset> p = makePresets(); return p; }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pMaterial: return "What the object is made of. It sets which frequencies it loses, how far it goes out of tune, how it dulls, what it rattles like and what its fragments sound like.";
            case pWear:     return "How much damage each hit does. At 100 % three solid hits ruin the spot they land on; at 10 % it takes a dozen. A hard hit does more than a soft one. 0 = it never wears, only Damage works.";
            case pDamage:   return "Damage you set by hand, added to what the hits did: automate it, or drive it from Puppeteer, to tie it to a health value in your game.";
            case pRadius:   return "How far a hit's damage spreads over the object (the tile on the card): small is a chip, large cracks the whole thing.";
            case pScatter:  return "How far hits wander from Strike X and Y. 0 = every hit lands on the same spot.";
            case pPosX: case pPosY: return "Where on the object hits land (click the tile on the card). Damage is kept per spot: a spot that has been hit a lot sounds worse than one that has not.";
            case pHoles:    return "Frequencies the damaged object has lost (notches in the spectrum, different for each spot and each material): more of them, deeper, as damage grows.";
            case pDetune:   return "A cracked ringing object goes sour: a detuned copy of the sound beats against the original. How much it does as damage grows.";
            case pBrittle:  return "The damaged sound gets dull and its ring dies sooner, as a cracked or dusty thing does. How much it does as damage grows.";
            case pRattle:   return "A loose part that buzzes while the sound rings: short echoes tuned to the material, louder the more damage.";
            case pDebris:   return "Fragments of the hit's own tail scattered after it (grains of your sound): more and denser the more damage.";
            case pCollapse: return "When a hit finishes the object off, the sound comes apart: the body fades and a burst of fragments falls. It happens once; REPAIR makes the object whole again.";
            case pSens:     return "How loud against its own recent level a sound must get to count as a hit.";
            case pAutoReset: return "Repair the object each time the song starts, so every play gives the same result.";
            case pSeed:     return "Which cracks, holes and fragments: the same seed gives the same ones.";
            case pStages:   return "How many files the export makes: from Whole to Shatter, the same hit at steps of damage.";
            case pMix:      return "Original against damaged sound (time aligned).";
            case pOutput:   return "Output level.";
            case pCeiling:  return "Maximum output level (look-ahead limiter).";
            default:        return "";
        }
    }
}
