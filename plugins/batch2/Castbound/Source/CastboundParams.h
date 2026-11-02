#pragma once

// Castbound parameter table and presets.

#include "SkParams.h"

namespace cbd
{
    enum ParamIndex
    {
        pElement, pPitch, pPower,
        pCharge, pChargeTime, pCast, pFlight, pFlightTime, pImpact, pImpactSize, pAura, pAuraTime,
        pDirection, pDistance, pAngle, pCurve,
        pTrigger, pDry, pOutput, pCeiling,
        kNumParams
    };

    enum Command { cmdCast = 0, cmdStop, cmdArm };

    inline const char* const kElements[]   = { "Arcane", "Fire", "Frost", "Shadow", "Storm", "Holy" };
    inline const char* const kDirections[] = { "Outgoing", "Incoming" };
    inline const char* const kTriggers[]   = { "Cast Button", "Input Hits" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("element",    "Element",       kElements, 0),
        sk::cont   ("pitch",      "Pitch",         -24.0f, 12.0f, 0.1f, 0.0f, 1, "st"),
        sk::cont   ("power",      "Power",         0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("charge",     "Charge",        0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont   ("chargeTime", "Charge Time",   0.1f, 4.0f, 0.01f, 1.2f, 2, "s", 1.0f),
        sk::cont   ("cast",       "Cast",          0.0f, 100.0f, 1.0f, 80.0f, 0, "%"),
        sk::cont   ("flight",     "Projectile",    0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont   ("flightTime", "Flight Time",   0.1f, 3.0f, 0.01f, 0.8f, 2, "s", 0.8f),
        sk::cont   ("impact",     "Impact",        0.0f, 100.0f, 1.0f, 90.0f, 0, "%"),
        sk::cont   ("impactSize", "Impact Size",   0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("aura",       "Aura",          0.0f, 100.0f, 1.0f, 55.0f, 0, "%"),
        sk::cont   ("auraTime",   "Aura Time",     0.3f, 10.0f, 0.01f, 2.5f, 2, "s", 2.5f),
        sk::choice ("direction",  "Direction",     kDirections, 0),
        sk::cont   ("distance",   "Target Distance", 2.0f, 80.0f, 0.1f, 18.0f, 1, "m", 15.0f),
        sk::cont   ("angle",      "Target Angle",  -150.0f, 150.0f, 1.0f, 20.0f, 0, "deg"),
        sk::cont   ("curve",      "Curve",         -100.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::choice ("trigger",    "Trigger",       kTriggers, 0),
        sk::cont   ("dry",        "Dry Input",     0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("output",     "Spell Level",   -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",    "Ceiling",       -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Init", {} },
            { "Arcane Missile",     { { pElement, 0 }, { pChargeTime, 0.6f }, { pFlightTime, 0.5f }, { pImpactSize, 35 }, { pAuraTime, 1.6f }, { pCurve, 45 } } },
            { "Fireball",           { { pElement, 1 }, { pPitch, -3 }, { pPower, 75 }, { pChargeTime, 1.4f }, { pFlightTime, 1.0f }, { pImpactSize, 85 },
                                      { pAura, 60 }, { pAuraTime, 3.0f }, { pDistance, 25 } } },
            { "Incoming Fireball",  { { pElement, 1 }, { pPitch, -3 }, { pPower, 80 }, { pCharge, 25 }, { pChargeTime, 0.4f }, { pCast, 30 }, { pDirection, 1 },
                                      { pFlightTime, 1.3f }, { pDistance, 45 }, { pAngle, -35 }, { pImpactSize, 90 }, { pAura, 55 } } },
            { "Frost Lance",        { { pElement, 2 }, { pPitch, 3 }, { pChargeTime, 0.9f }, { pFlightTime, 0.35f }, { pImpactSize, 40 }, { pAura, 65 },
                                      { pAuraTime, 3.5f }, { pCurve, 0 } } },
            { "Shadow Bolt",        { { pElement, 3 }, { pPitch, -7 }, { pPower, 70 }, { pChargeTime, 1.8f }, { pFlightTime, 0.9f }, { pImpactSize, 75 },
                                      { pAura, 70 }, { pAuraTime, 4.0f }, { pCurve, -40 } } },
            { "Chain Lightning",    { { pElement, 4 }, { pPitch, 2 }, { pPower, 90 }, { pChargeTime, 0.5f }, { pFlightTime, 0.18f }, { pImpactSize, 55 },
                                      { pAura, 60 }, { pAuraTime, 1.8f }, { pCurve, 10 } } },
            { "Holy Smite",         { { pElement, 5 }, { pPitch, 0 }, { pPower, 55 }, { pChargeTime, 2.2f }, { pFlight, 30 }, { pFlightTime, 0.25f }, { pImpactSize, 70 },
                                      { pAura, 80 }, { pAuraTime, 5.0f }, { pDistance, 10 }, { pAngle, 0 } } },
            { "Healing Light",      { { pElement, 5 }, { pPitch, 5 }, { pPower, 25 }, { pChargeTime, 1.5f }, { pFlight, 0 }, { pFlightTime, 0.1f }, { pImpact, 25 },
                                      { pImpactSize, 10 }, { pAura, 90 }, { pAuraTime, 4.5f }, { pDistance, 3 }, { pAngle, 0 } } },
            { "Meteor Strike",      { { pElement, 1 }, { pPitch, -12 }, { pPower, 95 }, { pCharge, 40 }, { pChargeTime, 2.5f }, { pDirection, 1 }, { pFlightTime, 2.2f },
                                      { pDistance, 80 }, { pAngle, 5 }, { pCurve, 15 }, { pImpactSize, 100 }, { pAura, 75 }, { pAuraTime, 6.0f } } },
            { "Blink",              { { pElement, 0 }, { pPitch, 7 }, { pCharge, 50 }, { pChargeTime, 0.25f }, { pFlight, 0 }, { pFlightTime, 0.1f }, { pImpact, 40 },
                                      { pImpactSize, 15 }, { pAura, 40 }, { pAuraTime, 0.9f }, { pDistance, 4 } } },
            { "Curse of the Deep",  { { pElement, 3 }, { pPitch, -14 }, { pPower, 60 }, { pChargeTime, 3.0f }, { pFlight, 40 }, { pFlightTime, 1.6f }, { pImpactSize, 60 },
                                      { pAura, 85 }, { pAuraTime, 7.0f }, { pAngle, 150 } } },
        };
        return p;
    }

    // One line of help per parameter (hover tooltips).
    inline const char* help (int p)
    {
        switch (p)
        {
            case pElement: return "Colours every stage: Arcane, Fire, Frost, Shadow, Storm or Holy.";
            case pPitch: return "Transposes your sound in every stage.";
            case pPower: return "Drive, density and weight of the whole spell.";
            case pCharge: return "Level of the gathering cloud and riser.";
            case pChargeTime: return "How long the spell charges before it's cast.";
            case pCast: return "Level of your sound as it's released.";
            case pFlight: return "Level of the projectile trail.";
            case pFlightTime: return "How long the spell flies before it lands.";
            case pImpact: return "Level of the impact.";
            case pImpactSize: return "Lower, longer and heavier impacts.";
            case pAura: return "Level of the shimmer tail and the element's lingering texture.";
            case pAuraTime: return "How long the aura rings out.";
            case pDirection: return "Outgoing: you cast it. Incoming: it flies at you and hits.";
            case pDistance: return "How far away the target is.";
            case pAngle: return "Where the target is around you (0 = in front).";
            case pCurve: return "How much the flight path bends.";
            case pTrigger: return "Cast with the button only, or on every hit of the input.";
            case pDry: return "Level of the track's own sound.";
            case pOutput: return "Level of the spell.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            default: return "";
        }
    }
}
