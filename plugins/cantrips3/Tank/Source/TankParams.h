#pragma once

// Tank parameter table and presets: a spring reverb you can kick, stretch, overheat and break.

#include "SkParams.h"
#include <vector>

namespace tnk
{
    constexpr int kSprings = 6;

    enum ParamIndex
    {
        pMaterial,     // which springs hang in the pan
        pSprings,      // how many (1 to 6)
        pDecay,        // seconds to fall 60 dB
        pChirp,        // how far the frequencies spread on each bounce, and which come first
        pStretch,      // the springs' length: slack and slow to tight and fast
        pHeat,         // drive and feedback, up to a howl
        pHowl,         // the tone that howls first
        pBreak,        // from intact to a wreck
        pRattle,       // loud hits on the track shake the tank
        pForce,        // how hard KICK kicks
        pKick,         // off to on = a kick
        pPull,         // on = the springs are pulled, off = let go (they boing back)
        pBoing,        // how far Pull pulls
        pKeys,         // MIDI notes also tune the springs
        pTone,         // dark to bright
        pWidth,        // how far apart the springs stand
        pMix,
        pVary,         // how different each exported take is
        pOutput,
        pCeiling,
        kNumParams
    };

    enum Command { cmdNone = 0, cmdArm = 1, cmdKick = 2 };
    // from the window: a kick on the pan (a = force 0..1), a plucked spring (a = spring, b = force -1..1), a spring held (a = spring,
    // b = pull -1..1), let go (a = spring)
    enum Event { evKick = 1, evPluck, evPull, evLetGo };

    enum Material { matAmp = 0, matStudio, matGarage, matSlinky, matCable, matFence, kNumMaterials };
    inline const char* const kMaterialNames[kNumMaterials] = { "Amp Tank", "Studio Tank", "Garage Door", "Slinky", "Bridge Cable", "Wire Fence" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("material", "Springs Of", kMaterialNames, matAmp),
        sk::cont ("springs", "Springs",    1.0f, 6.0f, 1.0f, 3.0f, 0, ""),
        sk::cont ("decay",   "Decay",      0.2f, 20.0f, 0.01f, 2.5f, 2, "s", 2.5f),
        sk::cont ("chirp",   "Chirp",   -100.0f, 100.0f, 1.0f, -60.0f, 0, "%"),
        sk::cont ("stretch", "Stretch", -100.0f, 100.0f, 0.1f, 0.0f, 0, "%"),
        sk::cont ("heat",    "Heat",       0.0f, 100.0f, 0.1f, 15.0f, 0, "%"),
        sk::cont ("howl",    "Howl Tone", 80.0f, 4000.0f, 1.0f, 600.0f, 0, "Hz", 600.0f),
        sk::cont ("break",   "Break",      0.0f, 100.0f, 0.1f, 0.0f, 0, "%"),
        sk::cont ("rattle",  "Rattle",     0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("force",   "Kick Force", 0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::toggle ("kick",  "Kick",  false),
        sk::toggle ("pull",  "Pull",  false),
        sk::cont ("boing",   "Pull Amount", -100.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::toggle ("keys",  "Notes Tune Springs", false),
        sk::cont ("tone",    "Tone",    -100.0f, 100.0f, 1.0f, 0.0f, 0, ""),
        sk::cont ("width",   "Width",      0.0f, 100.0f, 1.0f, 80.0f, 0, "%"),
        sk::cont ("mix",     "Mix",        0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont ("vary",    "Vary Takes", 0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont ("output",  "Output",   -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("ceiling", "Ceiling",  -24.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Tank",              {} },
            // plain springs
            { "Tavern Amp",        { { pMaterial, matAmp }, { pSprings, 2 }, { pDecay, 1.8f }, { pChirp, -70 }, { pHeat, 25 }, { pTone, -10 }, { pMix, 32 }, { pOutput, 2 } } },
            { "Long Dungeon Tank", { { pMaterial, matStudio }, { pSprings, 6 }, { pDecay, 5.5f }, { pChirp, -35 }, { pHeat, 5 }, { pTone, -15 }, { pMix, 45 }, { pWidth, 100 } } },
            { "Dripping Cave",     { { pMaterial, matAmp }, { pSprings, 3 }, { pDecay, 3.2f }, { pChirp, -100 }, { pHeat, 0 }, { pTone, 35 }, { pMix, 60 }, { pWidth, 100 }, { pOutput, 2 } } },
            // lasers: a short hit in, or KICK
            { "Blaster",           { { pMaterial, matCable }, { pSprings, 1 }, { pDecay, 0.5f }, { pChirp, 85 }, { pStretch, 35 }, { pHeat, 30 }, { pForce, 45 }, { pTone, 25 }, { pMix, 100 }, { pWidth, 30 }, { pOutput, 2 } } },
            { "Plasma Rifle",      { { pMaterial, matCable }, { pSprings, 2 }, { pDecay, 1.0f }, { pChirp, 100 }, { pStretch, 60 }, { pHeat, 65 }, { pHowl, 1800 }, { pForce, 60 }, { pTone, 15 }, { pMix, 100 }, { pOutput, -2 } } },
            { "Reverse Ray",       { { pMaterial, matSlinky }, { pSprings, 1 }, { pDecay, 0.8f }, { pChirp, -100 }, { pStretch, 50 }, { pHeat, 35 }, { pForce, 50 }, { pTone, 20 }, { pMix, 100 }, { pWidth, 40 }, { pOutput, 4 } } },
            { "Ion Cannon",        { { pMaterial, matCable }, { pSprings, 6 }, { pDecay, 3.5f }, { pChirp, 95 }, { pStretch, -45 }, { pHeat, 55 }, { pHowl, 220 }, { pForce, 90 }, { pMix, 100 }, { pWidth, 100 }, { pOutput, -2 } } },
            { "Toy Raygun",        { { pMaterial, matFence }, { pSprings, 1 }, { pDecay, 0.7f }, { pChirp, 100 }, { pStretch, 30 }, { pHeat, 20 }, { pTone, 35 }, { pMix, 100 }, { pWidth, 0 }, { pOutput, 5 } } },
            // thunder and weather
            { "Thunder Sheet",     { { pMaterial, matGarage }, { pSprings, 6 }, { pDecay, 7.0f }, { pChirp, -25 }, { pStretch, -50 }, { pHeat, 45 }, { pHowl, 110 }, { pForce, 100 }, { pTone, -45 }, { pMix, 80 }, { pWidth, 100 }, { pRattle, 50 }, { pOutput, -3 } } },
            { "Storm Cables",      { { pMaterial, matCable }, { pSprings, 5 }, { pDecay, 9.0f }, { pChirp, 60 }, { pStretch, -70 }, { pHeat, 35 }, { pHowl, 160 }, { pForce, 85 }, { pTone, -30 }, { pMix, 65 }, { pWidth, 100 } } },
            // doors and metal
            { "Blast Door",        { { pMaterial, matGarage }, { pSprings, 4 }, { pDecay, 2.6f }, { pChirp, 40 }, { pHeat, 40 }, { pHowl, 240 }, { pForce, 95 }, { pRattle, 65 }, { pMix, 55 }, { pOutput, -2 } } },
            { "Garage at Night",   { { pMaterial, matGarage }, { pSprings, 2 }, { pDecay, 3.6f }, { pChirp, -75 }, { pHeat, 10 }, { pTone, -20 }, { pForce, 75 }, { pRattle, 35 }, { pMix, 45 } } },
            { "Loose Shield Rack", { { pMaterial, matFence }, { pSprings, 6 }, { pDecay, 1.4f }, { pChirp, -40 }, { pHeat, 25 }, { pBreak, 34 }, { pForce, 85 }, { pRattle, 100 }, { pMix, 60 }, { pWidth, 100 }, { pOutput, 3 } } },
            { "Barbed Wire",       { { pMaterial, matFence }, { pSprings, 5 }, { pDecay, 1.8f }, { pChirp, 70 }, { pStretch, 40 }, { pHeat, 50 }, { pHowl, 2200 }, { pRattle, 40 }, { pTone, 25 }, { pMix, 60 }, { pOutput, 4 } } },
            // horror
            { "Meat Hooks",        { { pMaterial, matSlinky }, { pSprings, 4 }, { pDecay, 8.0f }, { pChirp, 80 }, { pStretch, -35 }, { pHeat, 55 }, { pHowl, 480 }, { pBreak, 25 }, { pForce, 65 }, { pTone, -10 }, { pMix, 70 }, { pWidth, 100 }, { pOutput, 2 } } },
            { "Howling Vent",      { { pMaterial, matStudio }, { pSprings, 3 }, { pDecay, 6.0f }, { pChirp, -45 }, { pStretch, -20 }, { pHeat, 92 }, { pHowl, 330 }, { pTone, -20 }, { pMix, 60 }, { pOutput, -4 } } },
            { "Possessed Radio",   { { pMaterial, matAmp }, { pSprings, 2 }, { pDecay, 2.2f }, { pChirp, 60 }, { pStretch, 45 }, { pHeat, 85 }, { pHowl, 1500 }, { pBreak, 60 }, { pTone, 15 }, { pMix, 65 }, { pWidth, 50 }, { pOutput, 0 } } },
            { "Lift Shaft",        { { pMaterial, matCable }, { pSprings, 6 }, { pDecay, 12.0f }, { pChirp, 35 }, { pStretch, -90 }, { pHeat, 15 }, { pTone, -40 }, { pForce, 80 }, { pMix, 55 }, { pWidth, 100 } } },
            // cartoon
            { "Mattress King",     { { pMaterial, matSlinky }, { pSprings, 2 }, { pDecay, 2.0f }, { pChirp, 50 }, { pStretch, 10 }, { pHeat, 20 }, { pBoing, 100 }, { pForce, 55 }, { pMix, 80 }, { pWidth, 60 }, { pOutput, 4 } } },
            { "Jack in the Box",   { { pMaterial, matAmp }, { pSprings, 1 }, { pDecay, 1.5f }, { pChirp, 90 }, { pStretch, 55 }, { pHeat, 30 }, { pBoing, -90 }, { pMix, 85 }, { pWidth, 20 } } },
            { "Goblin Trampoline", { { pMaterial, matGarage }, { pSprings, 3 }, { pDecay, 1.6f }, { pChirp, 95 }, { pStretch, 80 }, { pHeat, 25 }, { pBoing, 100 }, { pRattle, 45 }, { pMix, 70 }, { pOutput, -1 } } },
            // overheated and wrecked
            { "Overheated Core",   { { pMaterial, matStudio }, { pSprings, 4 }, { pDecay, 3.0f }, { pChirp, 30 }, { pHeat, 100 }, { pHowl, 140 }, { pTone, -10 }, { pMix, 70 }, { pOutput, -5 } } },
            { "Junkyard Robot",    { { pMaterial, matAmp }, { pSprings, 5 }, { pDecay, 1.2f }, { pChirp, -80 }, { pStretch, 25 }, { pHeat, 70 }, { pHowl, 900 }, { pBreak, 65 }, { pForce, 80 }, { pRattle, 80 }, { pMix, 75 } } },
            { "Total Wreck",       { { pMaterial, matGarage }, { pSprings, 6 }, { pDecay, 2.0f }, { pChirp, -50 }, { pHeat, 60 }, { pHowl, 400 }, { pBreak, 100 }, { pForce, 100 }, { pRattle, 100 }, { pMix, 85 }, { pWidth, 100 }, { pOutput, -5 } } },
            { "Bridge Collapse",   { { pMaterial, matCable }, { pSprings, 6 }, { pDecay, 6.5f }, { pChirp, 75 }, { pStretch, -100 }, { pHeat, 60 }, { pHowl, 95 }, { pBreak, 50 }, { pForce, 100 }, { pRattle, 70 }, { pTone, -20 }, { pMix, 75 }, { pWidth, 100 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pMaterial: return "Which springs hang in the pan. Amp Tank: short and drippy. Studio Tank: long and smooth. Garage Door: heavy, dark and slow. Slinky: loose, wide chirps. Bridge Cable: thick, full-range, the classic laser. Wire Fence: short, tight and twangy.";
            case pSprings:  return "How many springs hang in the pan. One is a clear echo and chirp, six are a dense wash. Each stands in its own place: across the stereo picture, or near a different speaker in 5.1 and 7.1.";
            case pDecay:    return "How long the springs ring: the time to fall 60 dB.";
            case pChirp:    return "How far each bounce spreads the sound out in time. To the right the highs arrive first and it falls (pew); to the left the lows arrive first and it rises (drip). 0 is a plain echo.";
            case pStretch:  return "Pulls the springs tight (faster and higher) or lets them sag (slower and lower). Moving it bends everything that is ringing.";
            case pHeat:     return "Drives the springs into a hot valve and feeds them back. From about 70 the Howl Tone starts to sing by itself once a sound has set it off; the level always stays under the Ceiling.";
            case pHowl:     return "The tone the feedback favours: where it howls when Heat is high.";
            case pBreak:    return "From intact to a wreck. The springs wear, sag and snap one at a time with a crack; broken ones hang loose, rattle and buzz.";
            case pRattle:   return "Loud hits on your track shake the tank, so the springs slap against the pan by themselves.";
            case pForce:    return "How hard KICK kicks. Soft only shoves the pan; from about 25 the springs slap against it.";
            case pKick:     return "For automation: each time this goes from off to on, the tank is kicked. A MIDI note does the same, with its velocity as the force.";
            case pPull:     return "Pulls the springs while it is on and lets go when it is switched off: they boing back and forth to rest with a twang, and bend what rings in them.";
            case pBoing:    return "How far Pull stretches the springs (to the left it pushes them together).";
            case pKeys:     return "A MIDI note also tunes the springs: C3 is the length you set, an octave up is twice as fast.";
            case pTone:     return "The springs' sound from dark to bright.";
            case pWidth:    return "How far apart the springs stand.";
            case pMix:      return "At 50% your sound and the springs are both at full level; above that your own sound fades, at 100% only the springs are left.";
            case pVary:     return "How different each exported take is from the others: the springs' lengths, the chirp and the force of the kick.";
            case pOutput:   return "Output level.";
            case pCeiling:  return "Nothing leaves the plugin louder than this.";
            default:        return "";
        }
    }
}
