#pragma once

// Reaver's Spell mode: Castbound's parameter table and presets as its engine knows them (SpellDsp.h). Their names in the plugin are in ReaverModes.h.

#include "SkParams.h"

namespace spl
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
            { "Arcane Missile",     { { pElement, 0 }, { pChargeTime, 0.6f }, { pFlightTime, 0.5f }, { pImpactSize, 35 }, { pAuraTime, 1.6f }, { pCurve, 45 }, { pCharge, 50 }, { pCast, 80 }, { pImpact, 80 }, { pFlight, 65 }, { pAngle, -25 } } },
            { "Fireball",           { { pElement, 1 }, { pPitch, -3 }, { pPower, 75 }, { pChargeTime, 1.4f }, { pFlightTime, 1.0f }, { pImpactSize, 85 },
                                      { pAura, 60 }, { pAuraTime, 3.0f }, { pDistance, 25 }, { pCharge, 60 }, { pCast, 80 }, { pImpact, 85 }, { pFlight, 65 }, { pCurve, 25 }, { pAngle, 40 } } },
            { "Incoming Fireball",  { { pElement, 1 }, { pPitch, -3 }, { pPower, 80 }, { pCharge, 25 }, { pChargeTime, 0.4f }, { pCast, 30 }, { pDirection, 1 },
                                      { pFlightTime, 1.3f }, { pDistance, 45 }, { pAngle, -35 }, { pImpactSize, 90 }, { pAura, 55 }, { pImpact, 85 }, { pFlight, 80 }, { pCurve, 25 } } },
            { "Frost Lance",        { { pElement, 2 }, { pPitch, 3 }, { pChargeTime, 0.9f }, { pFlightTime, 0.35f }, { pImpactSize, 40 }, { pAura, 65 },
                                      { pAuraTime, 3.5f }, { pCurve, 0 }, { pCharge, 55 }, { pCast, 80 }, { pImpact, 80 }, { pFlight, 65 }, { pAngle, 55 } } },
            { "Shadow Bolt",        { { pElement, 3 }, { pPitch, -7 }, { pPower, 70 }, { pChargeTime, 1.8f }, { pFlightTime, 0.9f }, { pImpactSize, 75 },
                                      { pAura, 70 }, { pAuraTime, 4.0f }, { pCurve, -40 }, { pCharge, 65 }, { pCast, 80 }, { pImpact, 85 }, { pFlight, 65 }, { pAngle, -45 } } },
            { "Chain Lightning",    { { pElement, 4 }, { pPitch, 2 }, { pPower, 90 }, { pChargeTime, 0.5f }, { pFlightTime, 0.18f }, { pImpactSize, 55 },
                                      { pAura, 60 }, { pAuraTime, 1.8f }, { pCurve, 10 }, { pCharge, 45 }, { pCast, 90 }, { pImpact, 90 }, { pFlight, 45 }, { pAngle, 30 } } },
            { "Holy Smite",         { { pElement, 5 }, { pPitch, 0 }, { pPower, 55 }, { pChargeTime, 2.2f }, { pFlight, 30 }, { pFlightTime, 0.25f }, { pImpactSize, 70 },
                                      { pAura, 80 }, { pAuraTime, 5.0f }, { pDistance, 10 }, { pAngle, 0 }, { pCharge, 70 }, { pCast, 70 }, { pImpact, 75 }, { pCurve, 5 } } },
            { "Healing Light",      { { pElement, 5 }, { pPitch, 5 }, { pPower, 25 }, { pChargeTime, 1.5f }, { pFlight, 0 }, { pFlightTime, 0.1f }, { pImpact, 25 },
                                      { pImpactSize, 10 }, { pAura, 90 }, { pAuraTime, 4.5f }, { pDistance, 3 }, { pAngle, 0 }, { pCharge, 60 }, { pCast, 80 }, { pCurve, 5 } } },
            { "Meteor Strike",      { { pElement, 1 }, { pPitch, -12 }, { pPower, 95 }, { pCharge, 40 }, { pChargeTime, 2.5f }, { pDirection, 1 }, { pFlightTime, 2.2f },
                                      { pDistance, 80 }, { pAngle, 5 }, { pCurve, 15 }, { pImpactSize, 100 }, { pAura, 75 }, { pAuraTime, 6.0f }, { pCast, 70 }, { pImpact, 95 }, { pFlight, 80 } } },
            { "Blink",              { { pElement, 0 }, { pPitch, 7 }, { pCharge, 50 }, { pChargeTime, 0.25f }, { pFlight, 0 }, { pFlightTime, 0.1f }, { pImpact, 40 },
                                      { pImpactSize, 15 }, { pAura, 40 }, { pAuraTime, 0.9f }, { pDistance, 4 }, { pCast, 90 }, { pCurve, 35 }, { pAngle, 40 } } },
            { "Curse of the Deep",  { { pElement, 3 }, { pPitch, -14 }, { pPower, 60 }, { pChargeTime, 3.0f }, { pFlight, 40 }, { pFlightTime, 1.6f }, { pImpactSize, 60 },
                                      { pAura, 85 }, { pAuraTime, 7.0f }, { pAngle, 150 }, { pCharge, 80 }, { pCast, 70 }, { pImpact, 80 }, { pCurve, -35 } } },
            // ---- 1.3: more spells
            { "Arcane Barrage",     { { pElement, 0 }, { pPitch, 4 }, { pPower, 65 }, { pChargeTime, 0.35f }, { pCast, 60 }, { pFlightTime, 0.3f }, { pImpactSize, 30 }, { pAura, 40 }, { pAuraTime, 1.2f }, { pCurve, 55 }, { pCharge, 45 }, { pImpact, 80 }, { pFlight, 65 }, { pAngle, 55 } } },
            { "Flame Wave",         { { pElement, 1 }, { pPitch, -5 }, { pPower, 80 }, { pChargeTime, 1.0f }, { pFlight, 85 }, { pFlightTime, 1.4f }, { pImpactSize, 70 }, { pAura, 70 }, { pAuraTime, 4.0f }, { pDistance, 30 }, { pCurve, 0 }, { pCharge, 55 }, { pCast, 80 }, { pImpact, 85 }, { pAngle, -45 } } },
            { "Ice Prison",         { { pElement, 2 }, { pPitch, -2 }, { pPower, 60 }, { pChargeTime, 1.8f }, { pFlight, 20 }, { pFlightTime, 0.4f }, { pImpactSize, 85 }, { pAura, 90 }, { pAuraTime, 6.0f }, { pDistance, 12 }, { pCharge, 65 }, { pCast, 80 }, { pImpact, 80 }, { pCurve, 0 }, { pAngle, 30 } } },
            { "Blizzard",           { { pElement, 2 }, { pPitch, -6 }, { pPower, 70 }, { pChargeTime, 2.5f }, { pFlight, 0 }, { pImpactSize, 50 }, { pImpact, 50 }, { pAura, 100 }, { pAuraTime, 9.0f }, { pDistance, 20 }, { pCharge, 75 }, { pCast, 70 }, { pCurve, 0 }, { pAngle, -15 } } },
            { "Soul Drain",         { { pElement, 3 }, { pPitch, -10 }, { pPower, 55 }, { pChargeTime, 2.8f }, { pFlight, 55 }, { pFlightTime, 2.0f }, { pImpactSize, 40 }, { pAura, 90 }, { pAuraTime, 6.5f }, { pCurve, -60 }, { pDirection, 1 }, { pCharge, 80 }, { pCast, 70 }, { pImpact, 75 }, { pAngle, 20 } } },
            { "Void Rift",          { { pElement, 3 }, { pPitch, -16 }, { pPower, 90 }, { pChargeTime, 3.5f }, { pFlight, 20 }, { pFlightTime, 0.5f }, { pImpact, 100 }, { pImpactSize, 95 }, { pAura, 80 }, { pAuraTime, 8.0f }, { pDistance, 35 }, { pCharge, 90 }, { pCast, 70 }, { pCurve, -35 }, { pAngle, -25 } } },
            { "Thunderclap",        { { pElement, 4 }, { pPitch, -4 }, { pPower, 100 }, { pChargeTime, 0.3f }, { pFlight, 0 }, { pFlightTime, 0.1f }, { pImpact, 100 }, { pImpactSize, 80 }, { pAura, 45 }, { pAuraTime, 2.5f }, { pDistance, 22 }, { pCharge, 45 }, { pCast, 90 }, { pCurve, 15 }, { pAngle, 40 } } },
            { "Storm Call",         { { pElement, 4 }, { pPitch, -8 }, { pPower, 85 }, { pChargeTime, 3.0f }, { pFlight, 30 }, { pFlightTime, 0.6f }, { pImpactSize, 65 }, { pAura, 95 }, { pAuraTime, 8.0f }, { pDistance, 40 }, { pCharge, 80 }, { pCast, 70 }, { pImpact, 90 }, { pCurve, 15 }, { pAngle, -10 } } },
            { "Radiant Beam",       { { pElement, 5 }, { pPitch, 2 }, { pPower, 60 }, { pChargeTime, 1.6f }, { pFlight, 90 }, { pFlightTime, 1.8f }, { pImpactSize, 45 }, { pAura, 70 }, { pAuraTime, 4.0f }, { pCurve, 0 }, { pCharge, 60 }, { pCast, 80 }, { pImpact, 80 }, { pAngle, 55 } } },
            { "Divine Shield",      { { pElement, 5 }, { pPitch, 7 }, { pPower, 40 }, { pCharge, 60 }, { pChargeTime, 0.8f }, { pFlight, 0 }, { pImpact, 30 }, { pImpactSize, 20 }, { pAura, 100 }, { pAuraTime, 7.0f }, { pDistance, 2 }, { pCast, 80 }, { pCurve, 5 }, { pAngle, -45 } } },
            { "Incoming Frost Nova", { { pElement, 2 }, { pPitch, 0 }, { pPower, 75 }, { pCharge, 30 }, { pChargeTime, 0.5f }, { pDirection, 1 }, { pFlightTime, 0.9f }, { pDistance, 30 }, { pAngle, 60 }, { pImpactSize, 80 }, { pAura, 70 }, { pAuraTime, 4.0f }, { pCast, 90 }, { pImpact, 85 }, { pFlight, 65 }, { pCurve, 0 } } },
            { "Incoming Shadow Curse", { { pElement, 3 }, { pPitch, -9 }, { pPower, 65 }, { pCharge, 40 }, { pChargeTime, 1.2f }, { pDirection, 1 }, { pFlightTime, 1.5f }, { pDistance, 50 }, { pAngle, -80 }, { pCurve, -50 }, { pImpactSize, 55 }, { pAura, 80 }, { pAuraTime, 5.0f }, { pCast, 80 }, { pImpact, 80 }, { pFlight, 80 } } },
            { "Quick Zap",          { { pElement, 4 }, { pPitch, 5 }, { pPower, 50 }, { pChargeTime, 0.12f }, { pCast, 40 }, { pFlightTime, 0.15f }, { pImpactSize, 25 }, { pAura, 25 }, { pAuraTime, 0.7f }, { pCharge, 40 }, { pImpact, 75 }, { pFlight, 45 }, { pCurve, 15 }, { pAngle, 20 } } },
            { "Ember Spark",        { { pElement, 1 }, { pPitch, 5 }, { pPower, 35 }, { pChargeTime, 0.3f }, { pFlightTime, 0.4f }, { pImpactSize, 20 }, { pAura, 45 }, { pAuraTime, 1.5f }, { pCurve, 40 }, { pCharge, 45 }, { pCast, 90 }, { pImpact, 70 }, { pFlight, 65 }, { pAngle, -25 } } },
            { "Summoning Circle",   { { pElement, 0 }, { pPitch, -6 }, { pPower, 70 }, { pChargeTime, 4.0f }, { pFlight, 0 }, { pImpact, 60 }, { pImpactSize, 70 }, { pAura, 100 }, { pAuraTime, 9.0f }, { pDistance, 6 }, { pCharge, 95 }, { pCast, 70 }, { pCurve, 35 }, { pAngle, 40 } } },
            { "Wild Magic",         { { pElement, 0 }, { pPitch, 0 }, { pPower, 100 }, { pChargeTime, 1.0f }, { pFlightTime, 1.2f }, { pImpactSize, 100 }, { pAura, 100 }, { pAuraTime, 5.0f }, { pCurve, 100 }, { pAngle, 90 }, { pCharge, 55 }, { pCast, 80 }, { pImpact, 95 }, { pFlight, 65 } } },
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
