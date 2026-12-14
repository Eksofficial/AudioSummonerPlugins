#pragma once

// Wayfarer parameter table and presets.

#include "SkParams.h"

namespace wyf
{
    enum ParamIndex
    {
        pSurface, pFootwear, pGait,
        pWeight, pPace, pSync, pStagger, pLeftRight,
        pWetness, pDistance,
        pBody, pShoe, pTexture,
        pTrigger, pSensitivity, pWalk, pStep,
        pRecording, pWidth,
        pSeed, pVariations, pLength,
        pDry, pOutput, pCeiling,
        kNumParams
    };

    enum Command { cmdStep = 0 };
    enum Surface { sGravel = 0, sDirt, sSand, sGrass, sSnow, sMud, sStone, sWood, sGrate, sPlate, sCobbles, sTile, kNumSurfaces };
    enum Footwear { fBarefoot = 0, fSoft, fLeather, fHobnail, fSandal, fPlate, kNumFootwear };
    enum Gait { gWalk = 0, gSneak, gJog, gRun, gLimp, gDrag, gTiptoe, kNumGaits };

    inline const char* const kSurfaces[] = { "Gravel", "Dirt", "Sand", "Grass", "Snow", "Mud", "Stone", "Wood Planks", "Metal Grate", "Metal Plate", "Cobbles", "Tile" };
    inline const char* const kFootwears[] = { "Barefoot", "Soft Boot", "Leather Boot", "Hobnail", "Sandal", "Plate Armour" };
    inline const char* const kGaits[]     = { "Walk", "Sneak", "Jog", "Run", "Limp", "Drag", "Tiptoe" };
    inline const char* const kSyncs[]     = { "Free", "1/2", "1/4", "1/4 T", "1/8" };
    inline const char* const kTriggers[]  = { "Walk", "Input Hits" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("surface",     "Surface",       kSurfaces, 1),
        sk::choice ("footwear",    "Footwear",      kFootwears, 2),
        sk::choice ("gait",        "Gait",          kGaits, 0),
        sk::cont   ("weight",      "Weight",        0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("pace",        "Pace",          40.0f, 200.0f, 1.0f, 105.0f, 0, "spm"),
        sk::choice ("sync",        "Sync",          kSyncs, 0),
        sk::cont   ("stagger",     "Stagger",       0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont   ("leftRight",   "Left-Right",    0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("wetness",     "Wetness",       0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("distance",    "Distance",      0.0f, 100.0f, 1.0f, 10.0f, 0, "%"),
        sk::cont   ("body",        "Body",          -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("shoe",        "Shoe",          -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("texture",     "Texture",       -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("trigger",     "Trigger",       kTriggers, 0),
        sk::cont   ("sensitivity", "Sensitivity",   0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::toggle ("walk",        "Walk", false),
        sk::toggle ("step",        "Step", false),
        sk::cont   ("recording",   "Recording",     0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("width",       "Width",         0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("seed",        "Seed",          1.0f, 9999.0f, 1.0f, 1.0f, 0, ""),
        sk::cont   ("variations",  "Variations",    1.0f, 10.0f, 1.0f, 5.0f, 0, ""),
        sk::cont   ("length",      "Length",        2.0f, 30.0f, 1.0f, 8.0f, 0, "s"),
        sk::cont   ("dry",         "Dry",           0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("output",      "Output",        -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling",     "Ceiling",       -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Forest Path",         { { pSurface, sDirt }, { pFootwear, fSoft }, { pPace, 100 }, { pWeight, 50 }, { pDistance, 15 }, { pTexture, 20 }, { pWidth, 65 }, { pWetness, 8 } } },
            { "Dungeon Flagstones",  { { pSurface, sStone }, { pFootwear, fLeather }, { pPace, 82 }, { pWeight, 60 }, { pDistance, 40 }, { pStagger, 45 }, { pBody, 10 }, { pShoe, 10 }, { pWetness, 15 }, { pWidth, 75 } } },
            { "Wooden Floor",        { { pSurface, sWood }, { pFootwear, fLeather }, { pPace, 100 }, { pWeight, 50 }, { pBody, 15 }, { pShoe, 15 }, { pTexture, -10 }, { pDistance, 10 }, { pWidth, 55 } } },
            { "Gravel Drive",        { { pSurface, sGravel }, { pFootwear, fLeather }, { pPace, 98 }, { pWeight, 60 }, { pTexture, 30 }, { pShoe, 10 }, { pDistance, 12 }, { pWidth, 65 } } },
            { "Snow Crunch",         { { pSurface, sSnow }, { pFootwear, fSoft }, { pPace, 88 }, { pWeight, 55 }, { pDistance, 12 }, { pTexture, 35 }, { pBody, -15 }, { pShoe, -10 }, { pWidth, 70 } } },
            { "Swamp",               { { pSurface, sMud }, { pFootwear, fLeather }, { pPace, 72 }, { pWeight, 62 }, { pWetness, 60 }, { pStagger, 50 }, { pTexture, 50 }, { pBody, 20 }, { pShoe, -25 }, { pDistance, 15 }, { pWidth, 70 } } },
            { "Sand",                { { pSurface, sSand }, { pFootwear, fBarefoot }, { pPace, 90 }, { pWeight, 45 }, { pTexture, 25 }, { pBody, -20 }, { pShoe, -40 }, { pDistance, 10 } } },
            { "Metal Walkway",       { { pSurface, sGrate }, { pFootwear, fLeather }, { pPace, 108 }, { pWeight, 55 }, { pDistance, 20 }, { pShoe, 25 }, { pTexture, 20 }, { pBody, -10 }, { pWidth, 80 } } },
            { "Armoured Knight",     { { pSurface, sStone }, { pFootwear, fPlate }, { pPace, 76 }, { pWeight, 92 }, { pDistance, 20 }, { pStagger, 30 }, { pShoe, 40 }, { pBody, 15 }, { pTexture, 10 }, { pWidth, 70 } } },
            { "Barefoot Stone",      { { pSurface, sStone }, { pFootwear, fBarefoot }, { pPace, 92 }, { pWeight, 40 }, { pDistance, 8 }, { pBody, 10 }, { pShoe, -60 }, { pTexture, -15 }, { pWetness, 5 }, { pWidth, 45 } } },
            { "Sneaking Thief",      { { pSurface, sWood }, { pFootwear, fSoft }, { pGait, gSneak }, { pPace, 90 }, { pWeight, 35 }, { pStagger, 55 }, { pBody, -35 }, { pShoe, -20 }, { pTexture, -20 }, { pDistance, 8 }, { pWidth, 40 } } },
            { "Running Soldier",     { { pSurface, sGravel }, { pFootwear, fHobnail }, { pGait, gRun }, { pPace, 110 }, { pWeight, 70 }, { pStagger, 25 }, { pBody, 15 }, { pShoe, 20 }, { pTexture, 25 }, { pDistance, 18 }, { pWidth, 70 } } },
            { "Limping Wanderer",    { { pSurface, sDirt }, { pFootwear, fLeather }, { pGait, gLimp }, { pPace, 88 }, { pWeight, 55 }, { pLeftRight, 70 }, { pBody, 10 }, { pTexture, 15 }, { pDistance, 14 }, { pWidth, 60 } } },
            { "Cobbled Street",      { { pSurface, sCobbles }, { pFootwear, fLeather }, { pPace, 104 }, { pWeight, 52 }, { pDistance, 22 }, { pShoe, 15 }, { pTexture, 15 }, { pWetness, 10 }, { pWidth, 70 } } },
            { "Heavy Steps In Mud",  { { pSurface, sMud }, { pFootwear, fHobnail }, { pGait, gDrag }, { pPace, 78 }, { pWeight, 85 }, { pBody, 25 }, { pShoe, -30 }, { pTexture, 45 }, { pWetness, 60 }, { pDistance, 18 }, { pWidth, 70 } } },
            { "Tiptoe On Tile",      { { pSurface, sTile }, { pFootwear, fBarefoot }, { pGait, gTiptoe }, { pPace, 70 }, { pWeight, 20 }, { pBody, -40 }, { pShoe, 20 }, { pTexture, -25 }, { pStagger, 60 }, { pDistance, 6 }, { pWidth, 40 } } },
            { "Metal Walkway Patrol",{ { pSurface, sGrate }, { pFootwear, fPlate }, { pGait, gWalk }, { pPace, 92 }, { pWeight, 80 }, { pBody, -15 }, { pShoe, 35 }, { pTexture, 30 }, { pDistance, 30 }, { pWidth, 80 }, { pCeiling, -2 } } },
            { "Footfalls On Your Hits", { { pSurface, sCobbles }, { pFootwear, fLeather }, { pTrigger, 1 }, { pSensitivity, 70 }, { pWeight, 58 }, { pStagger, 20 }, { pDistance, 12 }, { pRecording, 80 }, { pDry, 0 } } },
            { "Snow Hike Variations",{ { pSurface, sSnow }, { pFootwear, fHobnail }, { pGait, gWalk }, { pPace, 84 }, { pWeight, 65 }, { pTexture, 40 }, { pVariations, 8 }, { pLength, 12 }, { pSeed, 41 }, { pDistance, 25 }, { pOutput, -2 } } },
        };
        return p;
    }

    inline const char* help (int p)
    {
        switch (p)
        {
            case pSurface: return "What is underfoot. Loose ground (gravel, dirt, sand, grass, snow, mud) is made of many tiny grain contacts; hard ground (stone, wood, metal, cobbles, tile) rings with a few damped modes.";
            case pFootwear: return "What is on the foot: bare skin, soft or leather boots, hobnails, sandals or plate armour with its clank and jingle.";
            case pGait: return "How the character moves: heel then toe in a walk, toe first when sneaking, one flat forefoot strike when running, an uneven limp, a dragged foot, or tiptoe. Each gait also scales the Pace.";
            case pWeight: return "Light to heavy: a heavier body is louder, lower and presses longer into soft ground.";
            case pPace: return "Steps per minute for a walk. The gait scales it (Run is about 1.65 times faster, Sneak slower).";
            case pSync: return "Lock the steps to the host tempo (1/4 is one step per beat). Free uses Pace.";
            case pStagger: return "Human looseness: timing, force and pitch drift from step to step.";
            case pLeftRight: return "How different the left and right foot are in weight, pitch and timing. The feet always alternate in stereo.";
            case pWetness: return "A wet ground: puddle splashes and drips on every step, with less ring on hard surfaces.";
            case pDistance: return "Right at your feet, or walking away across the room: duller, quieter, with a soft tail. The feet draw together as it grows.";
            case pBody: return "The thump of the body on the ground, compared with this surface's own.";
            case pShoe: return "The footwear itself (click, creak, clank), compared with its own level.";
            case pTexture: return "The ground layer (grains, rings, squelch), compared with this surface's own.";
            case pTrigger: return "Walk: it walks by itself while the transport plays or the Walk switch is on. Input Hits: every hit on the track is one step (set the track to the rhythm you want).";
            case pSensitivity: return "Input Hits: how quiet a hit on the track can be and still trigger a step.";
            case pWalk: return "Walk mode: start and stop walking by hand (it also walks whenever the host plays). Automate it to walk at a set point.";
            case pStep: return "Automate this to take one step at a set point in your song (it goes when it turns on).";
            case pRecording: return "With a footstep recording loaded: how much of each heel and toe contact (and of the loose-ground grains) comes from your recording.";
            case pWidth: return "How far apart the left and right foot sound.";
            case pSeed: return "The random seed. The same seed and settings always give the same walk; export variation N uses seed + N - 1.";
            case pVariations: return "How many variations the export renders, each with its own seed.";
            case pLength: return "The length of each exported walk, in seconds (its tail rings on after the last step).";
            case pDry: return "Level of your own track (Input Hits: the track passes through when this is up).";
            case pOutput: return "Output level.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            default: return "";
        }
    }
}
