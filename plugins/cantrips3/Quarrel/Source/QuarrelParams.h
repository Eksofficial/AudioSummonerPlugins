#pragma once

// Quarrel parameter table and presets.

#include "SkParams.h"

namespace qrl
{
    enum ParamIndex
    {
        pProjectile, pPath, pSpeed, pRange, pClosest, pHeight,
        pSize, pSpin, pCrack,
        pImpact, pImpactAmt, pRing, pDoppler,
        pTrigger, pRate, pSensitivity, pFire,
        pVary, pSeed, pDry, pOutput, pCeiling,
        pVariations, pLength,
        kNumParams
    };

    enum Command { cmdFire = 0 };
    enum Projectile { jArrow = 0, jBolt, jBullet, jAxe, jSpear, jSpell, jFireball, jStar, kNumProjectiles };
    enum Path { hLeftRight = 0, hRightLeft, hToward, hAway, kNumPaths };
    enum Impact { iNone = 0, iWood, iFlesh, iStone, iMetal, iShield, iWater, iGround, kNumImpacts };
    enum Trigger { tManual = 0, tHits, tRepeat, kNumTriggers };

    inline const char* const kProjectiles[] = { "Arrow", "Crossbow Bolt", "Bullet", "Thrown Axe", "Spear", "Spell Bolt", "Fireball", "Throwing Star" };
    inline const char* const kPaths[]       = { "Left to Right", "Right to Left", "Toward You", "Away From You" };
    inline const char* const kImpacts[]     = { "None", "Wood", "Flesh", "Stone", "Metal", "Shield", "Water", "Ground" };
    inline const char* const kTriggers[]    = { "Fire Button", "Input Hits", "Repeat" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("projectile", "Projectile",   kProjectiles, 0),
        sk::choice ("path",       "Path",         kPaths, 0),
        sk::cont   ("speed",      "Speed",        10.0f, 1000.0f, 1.0f, 70.0f, 0, "m/s", 120.0f),
        sk::cont   ("range",      "Range",        10.0f, 300.0f, 1.0f, 60.0f, 0, "m", 60.0f),
        sk::cont   ("closest",    "Closest",      1.0f, 40.0f, 0.1f, 4.0f, 1, "m", 6.0f),
        sk::cont   ("height",     "Height",       0.0f, 20.0f, 0.1f, 1.5f, 1, "m"),
        sk::cont   ("size",       "Size",         0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("spin",       "Spin",         0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("crack",      "Crack",        0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::choice ("impact",     "Impact",       kImpacts, 1),
        sk::cont   ("impactAmt",  "Impact Level", 0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont   ("ring",       "Ring",         0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("doppler",    "Doppler",      0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::choice ("trigger",    "Trigger",      kTriggers, 0),
        sk::cont   ("rate",       "Repeat",       0.3f, 8.0f, 0.1f, 2.0f, 1, "s", 2.0f),
        sk::cont   ("sensitivity", "Sensitivity", 0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::toggle ("fire",       "Fire", false),
        sk::cont   ("vary",       "Variation",    0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont   ("seed",       "Seed",         1.0f, 9999.0f, 1.0f, 1.0f, 0, ""),
        sk::cont   ("dry",        "Dry",          0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("output",     "Output",       -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",    "Ceiling",      -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::cont   ("variations", "Variations", 1.0f, 10.0f, 1.0f, 5.0f, 0, ""),
        sk::cont   ("length",     "Length",     2.0f, 30.0f, 1.0f, 8.0f, 0, "s"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Arrow Past Your Ear",   { { pProjectile, jArrow }, { pPath, hLeftRight }, { pSpeed, 75 }, { pRange, 50 }, { pClosest, 2 }, { pImpact, iWood } } },
            { "Volley Incoming",       { { pProjectile, jArrow }, { pPath, hToward }, { pSpeed, 60 }, { pRange, 80 }, { pClosest, 3 }, { pTrigger, tRepeat }, { pRate, 0.7 }, { pVary, 60 }, { pImpact, iGround } } },
            { "Crossbow Bolt",         { { pProjectile, jBolt }, { pPath, hLeftRight }, { pSpeed, 110 }, { pRange, 45 }, { pClosest, 3 }, { pCrack, 55 }, { pImpact, iWood } } },
            { "Bullet Crack",          { { pProjectile, jBullet }, { pPath, hRightLeft }, { pSpeed, 780 }, { pRange, 60 }, { pClosest, 2 }, { pCrack, 90 }, { pImpact, iStone }, { pDoppler, 40 } } },
            { "Ricochet",              { { pProjectile, jBullet }, { pPath, hToward }, { pSpeed, 700 }, { pRange, 40 }, { pClosest, 4 }, { pCrack, 80 }, { pImpact, iMetal }, { pRing, 70 } } },
            { "Thrown Axe",            { { pProjectile, jAxe }, { pPath, hLeftRight }, { pSpeed, 28 }, { pRange, 25 }, { pClosest, 3 }, { pSpin, 80 }, { pSize, 65 }, { pImpact, iWood } } },
            { "Javelin",               { { pProjectile, jSpear }, { pPath, hToward }, { pSpeed, 38 }, { pRange, 40 }, { pClosest, 2.5 }, { pSize, 55 }, { pImpact, iFlesh } } },
            { "Spell Bolt",            { { pProjectile, jSpell }, { pPath, hLeftRight }, { pSpeed, 90 }, { pRange, 55 }, { pClosest, 3 }, { pSize, 35 }, { pImpact, iStone }, { pRing, 60 } } },
            { "Fireball",              { { pProjectile, jFireball }, { pPath, hToward }, { pSpeed, 45 }, { pRange, 70 }, { pClosest, 3 }, { pSize, 75 }, { pImpact, iGround }, { pImpactAmt, 90 }, { pRing, 60 } } },
            { "Shuriken Volley",       { { pProjectile, jStar }, { pPath, hRightLeft }, { pSpeed, 55 }, { pRange, 30 }, { pClosest, 2 }, { pSpin, 90 }, { pTrigger, tRepeat }, { pRate, 0.5 }, { pVary, 70 }, { pImpact, iWood } } },
            { "Shield Block",          { { pProjectile, jArrow }, { pPath, hToward }, { pSpeed, 65 }, { pRange, 20 }, { pClosest, 1.5 }, { pImpact, iShield }, { pImpactAmt, 85 } } },
            { "Splash Down",           { { pProjectile, jSpear }, { pPath, hAway }, { pSpeed, 32 }, { pRange, 35 }, { pClosest, 3 }, { pImpact, iWater }, { pImpactAmt, 80 } } },
            { "Cannonball Overhead",   { { pProjectile, jFireball }, { pPath, hLeftRight }, { pSpeed, 130 }, { pRange, 140 }, { pClosest, 10 }, { pHeight, 12 }, { pSize, 95 }, { pSpin, 10 }, { pImpact, iGround }, { pImpactAmt, 100 } } },
            { "Magic Missile Swarm",   { { pProjectile, jSpell }, { pPath, hToward }, { pSpeed, 70 }, { pRange, 40 }, { pClosest, 2 }, { pTrigger, tRepeat }, { pRate, 0.35 }, { pVary, 80 }, { pSize, 15 }, { pImpact, iStone } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pProjectile: return "What flies: an arrow's shaft whistle and fletching hiss, a bolt, a bullet's snap, a tumbling axe, a spear, a spell bolt or a roaring fireball. Each has its own tone and sound, moving through the air with true Doppler.";
            case pPath: return "Across you left to right, right to left, straight at you, or away from you. The impact is where the path ends.";
            case pSpeed: return "How fast it flies, in metres per second. Faster is shorter, higher and more shifted by Doppler. Over about 340 it is faster than sound, and a crack goes with it.";
            case pRange: return "How far it travels (a crossing path covers this much sideways; Toward and Away cover it in depth).";
            case pClosest: return "How near to you it comes: the sideways distance when it crosses, the distance it ends at when it comes toward you or starts at when it leaves.";
            case pHeight: return "How high it flies above your ears. In binaural output a high pass sounds overhead.";
            case pSize: return "Small and thin to big and heavy: a bigger projectile is lower and has more body.";
            case pSpin: return "How much it tumbles or whirls: the swish of a spinning axe or star, a quiver in an arrow.";
            case pCrack: return "The sharp snap of a fast projectile as it passes. It is strongest above the speed of sound.";
            case pImpact: return "What it hits at the end of its path: wood, flesh, stone, metal, a shield, water or the ground. None leaves just the flight.";
            case pImpactAmt: return "How loud the impact is.";
            case pRing: return "How long the impact rings or splashes afterward.";
            case pDoppler: return "The pitch change as it passes. 0 turns it off.";
            case pTrigger: return "Fire Button: fire by hand (or by automating Fire). Input Hits: every hit on the track fires one. Repeat: fire again and again, every Repeat seconds.";
            case pRate: return "Repeat mode: seconds between shots, with a little looseness. Faster rates overlap, up to six at once.";
            case pSensitivity: return "Input Hits: how quiet a hit can be and still fire.";
            case pFire: return "Automate this to fire at a set point in your song (it fires when it turns on).";
            case pVary: return "How much each shot differs: speed, tone, size, spin and the path. The same seed and settings always give the same shots.";
            case pSeed: return "The random seed. The same seed and settings always give the same shot sequence.";
            case pDry: return "Level of your own track (Input Hits: the track passes through when this is up).";
            case pOutput: return "Output level.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            case pVariations: return "How many variations the export renders, each with its own seed (the chip under the circle drags them all out at once).";
            case pLength: return "The length of each exported file, in seconds. Quiet at the end is trimmed.";
            default: return "";
        }
    }
}
