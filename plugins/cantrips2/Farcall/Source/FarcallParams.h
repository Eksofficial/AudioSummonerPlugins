#pragma once

// Farcall parameter table and presets.

#include "SkParams.h"
#include <vector>

namespace fcl
{
    enum ParamIndex
    {
        pDistance,      // 0..100 % of the range: right here to as far as it goes
        pRange,         // metres at 100 %
        pAir,           // how much the air eats the highs
        pRoom,          // how much of the place you hear
        pSpace,         // what kind of place
        pBarrier,       // what stands between
        pAmount,        // how thick the wall / how tight the corner / how deep the water
        pMatch,         // 3.7: the output is held at the loudness of what comes in (its id was "match" when it only did renders)
        pOutput, pCeiling,
        // 2.0: motion (merged from Distance)
        pMotion, pSpeed, pClosest, pDoppler, pGo,
        // 1.4: Haunt folded in (simplified): a haunted place, echoes, whispers, a presence (4.0: pHWeather does nothing any more; it keeps its place for old projects, automation and Puppeteer)
        pHaunt, pHEchoes, pHWhispers, pHPresence, pHWeather,
        // 2.1: the field itself
        pGround, pScatter,
        // 2.2: a barrier keeps its body
        pBody,
        // 2.0.0 (plugin version): Crypt folded in. A material for the barrier, an opening in it, jittered early reflections
        pMaterial, pOpening, pJitter,
        // 2.4: make-up gain: how much of the level the distance takes off is put back
        pMakeup,
        // 4.0: where it is round you
        pAngle,
        kNumParams
    };

    enum Command { cmdPlay = 0, cmdArm = 1, cmdStop = 2, cmdGo = 3 };

    inline constexpr int kTakes = 6;
    inline const char* const kTakeNames[kTakes] = { "1 Near", "2 Mid", "3 Far", "4 Wall", "5 Corner", "6 Water" };

    inline const char* const kSpaces[]   = { "Open Field", "Forest", "Canyon", "Hall", "Cave" };
    inline const char* const kHaunts[]   = { "Off", "Crypt", "Cathedral", "Cave", "Flooded Tunnel", "Catacombs", "Abyss" };
    inline const char* const kMotions[]  = { "Still", "Approach", "Recede", "Pass By" };
    inline const char* const kBarriers[] = { "Open", "Wall", "Corner", "Water", "Glass", "Pipe" };
    inline const char* const kMaterials[] = { "Off", "Stone", "Iron", "Oak", "Flesh", "Mist", "Stained Glass" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont ("distance", "Distance", 0.0f, 100.0f, 0.5f, 30.0f, 0, "%"),
        sk::cont ("range",    "Range",    5.0f, 1000.0f, 1.0f, 150.0f, 0, "m", 120.0f),
        sk::cont ("air",      "Air",      0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("room",     "Room",     0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::choice ("space",  "Space",    kSpaces, 0),
        sk::choice ("barrier","Barrier",  kBarriers, 0),
        sk::cont ("amount",   "Amount",   0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::toggle ("matchlevel", "Match levels", false),
        sk::cont ("output",   "Output",  -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("ceiling",  "Ceiling", -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::choice ("motion", "Motion",  kMotions, 1),
        sk::cont ("speed",    "Speed",    1.0f, 400.0f, 0.5f, 14.0f, 1, "m/s", 30.0f),
        sk::cont ("closest",  "Closest",  0.5f, 40.0f, 0.1f, 3.0f, 1, "m", 6.0f),
        sk::cont ("doppler",  "Doppler",  0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::toggle ("go",     "Go", false),
        sk::choice ("haunt",     "Haunt",          kHaunts, 0),
        sk::cont ("hEchoes",     "Haunt Echoes",   0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont ("hWhispers",   "Haunt Whispers", 0.0f, 100.0f, 1.0f, 20.0f, 0, "%"),
        sk::cont ("hPresence",   "Haunt Presence", 0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont ("hWeather",    "Unused (was Weather)", 0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("ground",      "Ground",         0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("scatter",     "Scatter",        0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("body",        "Barrier Body",   0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::choice ("material",  "Material",       kMaterials, 0),
        sk::cont ("opening",     "Opening",        0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("jitter",      "Jitter",         0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("makeup",      "Make-up",        0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont ("angle",       "Angle",       -180.0f, 180.0f, 1.0f, 0.0f, 0, "deg"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Across the Field",    {} },
            { "Just Over There",     { { pDistance, 12 }, { pRoom, 20 }, { pAir, 30 }, { pDoppler, 80 } } },
            { "Far Horn",            { { pDistance, 90 }, { pRange, 600 }, { pAir, 55 }, { pRoom, 45 }, { pSpace, 2 }, { pGround, 50 }, { pScatter, 35 }, { pDoppler, 80 } } },
            { "Forest Edge",         { { pDistance, 45 }, { pRange, 200 }, { pSpace, 1 }, { pRoom, 55 }, { pAir, 60 }, { pGround, 30 }, { pDoppler, 80 } } },
            { "Canyon Call",         { { pDistance, 70 }, { pRange, 500 }, { pSpace, 2 }, { pRoom, 75 }, { pAir, 40 }, { pGround, 40 }, { pScatter, 30 }, { pDoppler, 80 } } },
            { "Next Room",           { { pDistance, 15 }, { pRange, 40 }, { pSpace, 3 }, { pBarrier, 1 }, { pAmount, 70 }, { pRoom, 40 }, { pAir, 20 }, { pBody, 70 }, { pMakeup, 60 }, { pDoppler, 80 } } },
            { "Behind the Door",     { { pDistance, 8 }, { pRange, 30 }, { pSpace, 3 }, { pBarrier, 1 }, { pAmount, 90 }, { pRoom, 30 }, { pAir, 20 }, { pBody, 80 }, { pMakeup, 55 }, { pDoppler, 80 } } },
            { "Around the Corner",   { { pDistance, 25 }, { pRange, 60 }, { pSpace, 3 }, { pBarrier, 2 }, { pAmount, 65 }, { pRoom, 50 }, { pAir, 30 }, { pBody, 70 }, { pMakeup, 60 }, { pDoppler, 80 } } },
            { "Cave Passage",        { { pDistance, 35 }, { pRange, 80 }, { pSpace, 4 }, { pBarrier, 2 }, { pAmount, 50 }, { pRoom, 80 }, { pAir, 30 }, { pBody, 60 }, { pMakeup, 65 }, { pDoppler, 80 } } },
            { "Under the Lake",      { { pDistance, 20 }, { pRange, 60 }, { pSpace, 0 }, { pBarrier, 3 }, { pAmount, 75 }, { pRoom, 30 }, { pAir, 25 }, { pBody, 70 }, { pMakeup, 60 }, { pDoppler, 80 } } },
            { "Deep Water",          { { pDistance, 40 }, { pRange, 100 }, { pBarrier, 3 }, { pAmount, 100 }, { pRoom, 45 }, { pAir, 35 }, { pGround, 30 }, { pBody, 85 }, { pMakeup, 50 }, { pDoppler, 80 } } },
            { "Whisper of Distance", { { pDistance, 100 }, { pRange, 1000 }, { pAir, 80 }, { pRoom, 60 }, { pSpace, 1 }, { pGround, 55 }, { pScatter, 40 }, { pDoppler, 80 } } },
            { "Right Beside You",    { { pDistance, 0 }, { pRoom, 10 }, { pAir, 0 }, { pDoppler, 80 } } },
            // motion: press GO (or automate Go); the Distance dial is where the path starts
            { "Car Approaching",     { { pDistance, 60 }, { pRange, 300 }, { pMotion, 1 }, { pSpeed, 25 }, { pClosest, 4 }, { pAir, 45 }, { pRoom, 30 }, { pGround, 35 }, { pScatter, 25 }, { pDoppler, 80 } } },
            { "Car Passing By",      { { pDistance, 40 }, { pRange, 300 }, { pMotion, 3 }, { pSpeed, 22 }, { pClosest, 5 }, { pAir, 35 }, { pRoom, 25 }, { pGround, 30 }, { pDoppler, 80 } } },
            { "Footsteps Leaving",   { { pDistance, 40 }, { pRange, 60 }, { pMotion, 2 }, { pSpeed, 1.6f }, { pClosest, 1 }, { pSpace, 3 }, { pRoom, 45 }, { pAir, 30 }, { pGround, 30 }, { pDoppler, 55 } } },
            { "Train Passing",       { { pDistance, 70 }, { pRange, 400 }, { pMotion, 3 }, { pSpeed, 40 }, { pClosest, 8 }, { pAir, 40 }, { pRoom, 30 }, { pGround, 40 }, { pScatter, 30 }, { pDoppler, 100 } } },
            { "Bullet Whizz",        { { pDistance, 25 }, { pRange, 200 }, { pMotion, 3 }, { pSpeed, 340 }, { pClosest, 2 }, { pAir, 20 }, { pRoom, 15 }, { pDoppler, 100 } } },
            { "Monster Closing In",  { { pDistance, 80 }, { pRange, 120 }, { pMotion, 1 }, { pSpeed, 4 }, { pClosest, 2 }, { pSpace, 4 }, { pRoom, 60 }, { pAir, 55 }, { pGround, 45 }, { pScatter, 30 }, { pDoppler, 55 } } },
            { "Behind the Wall, Moving", { { pDistance, 20 }, { pRange, 40 }, { pMotion, 3 }, { pSpeed, 3 }, { pClosest, 2 }, { pBarrier, 1 }, { pAmount, 75 }, { pSpace, 3 }, { pAir, 25 }, { pBody, 70 }, { pMakeup, 60 }, { pDoppler, 55 } } },
            { "Crypt Across the Field",  { { pDistance, 35 }, { pRange, 120 }, { pHaunt, 1 }, { pHEchoes, 30 }, { pHWhispers, 25 }, { pHPresence, 30 }, { pRoom, 20 }, { pAir, 30 }, { pDoppler, 80 } } },
            { "Cathedral Far Away",      { { pDistance, 60 }, { pRange, 300 }, { pHaunt, 2 }, { pHEchoes, 35 }, { pHWhispers, 15 }, { pHPresence, 20 }, { pAir, 55 }, { pGround, 35 }, { pScatter, 25 }, { pDoppler, 80 } } },
            { "Something in the Cave",   { { pDistance, 25 }, { pRange, 80 }, { pSpace, 4 }, { pHaunt, 3 }, { pHEchoes, 45 }, { pHWhispers, 20 }, { pHPresence, 55 }, { pAir, 30 }, { pDoppler, 80 } } },
            { "Voices in the Catacombs", { { pDistance, 20 }, { pRange, 60 }, { pBarrier, 2 }, { pAmount, 55 }, { pHaunt, 5 }, { pHEchoes, 50 }, { pHWhispers, 60 }, { pHPresence, 25 }, { pAir, 25 }, { pBody, 60 }, { pMakeup, 65 }, { pDoppler, 80 } } },
            { "The Abyss",               { { pDistance, 50 }, { pRange, 400 }, { pHaunt, 6 }, { pHEchoes, 50 }, { pHWhispers, 10 }, { pHPresence, 45 }, { pAir, 40 }, { pGround, 30 }, { pScatter, 45 }, { pDoppler, 80 } } },
            { "Open Ground, Far",        { { pDistance, 65 }, { pRange, 300 }, { pAir, 45 }, { pRoom, 30 }, { pGround, 70 }, { pScatter, 40 }, { pDoppler, 80 } } },
            { "Heat Haze Horn",          { { pDistance, 85 }, { pRange, 700 }, { pAir, 55 }, { pRoom, 40 }, { pSpace, 2 }, { pGround, 50 }, { pScatter, 85 }, { pDoppler, 80 } } },
            { "Wind on the Field",       { { pDistance, 55 }, { pRange, 250 }, { pSpace, 1 }, { pRoom, 45 }, { pGround, 40 }, { pScatter, 100 }, { pAir, 40 }, { pDoppler, 80 } } },
            { "Car Passing, Open Road",  { { pDistance, 40 }, { pRange, 300 }, { pMotion, 3 }, { pSpeed, 24 }, { pClosest, 5 }, { pAir, 35 }, { pRoom, 25 }, { pGround, 60 }, { pScatter, 25 }, { pDoppler, 80 } } },
            // 2.0.0 materials and the opening (from Crypt); the presets above are untouched
            { "Dungeon Wall",        { { pDistance, 12 }, { pRange, 40 }, { pSpace, 4 }, { pMaterial, 1 }, { pAmount, 80 }, { pRoom, 55 }, { pJitter, 40 }, { pAir, 20 }, { pBody, 75 }, { pMakeup, 55 }, { pDoppler, 80 }, { pOpening, 5 } } },
            { "Iron Portcullis",     { { pDistance, 10 }, { pRange, 40 }, { pSpace, 3 }, { pMaterial, 2 }, { pAmount, 55 }, { pOpening, 35 }, { pRoom, 45 }, { pJitter, 30 }, { pAir, 20 }, { pBody, 60 }, { pMakeup, 65 }, { pDoppler, 80 } } },
            { "Oak Door, Ajar",      { { pDistance, 8 }, { pRange, 30 }, { pSpace, 3 }, { pMaterial, 3 }, { pAmount, 65 }, { pOpening, 18 }, { pRoom, 35 }, { pAir, 20 }, { pBody, 70 }, { pMakeup, 60 }, { pDoppler, 80 }, { pJitter, 15 } } },
            { "Through the Hide",    { { pDistance, 5 }, { pRange, 20 }, { pMaterial, 4 }, { pAmount, 85 }, { pRoom, 25 }, { pAir, 20 }, { pBody, 80 }, { pMakeup, 55 }, { pDoppler, 80 }, { pJitter, 10 }, { pOpening, 0 } } },
            { "Eldritch Veil",       { { pDistance, 40 }, { pRange, 150 }, { pSpace, 1 }, { pMaterial, 5 }, { pAmount, 70 }, { pAir, 75 }, { pRoom, 60 }, { pHaunt, 1 }, { pHEchoes, 30 }, { pHWhispers, 40 }, { pGround, 30 }, { pBody, 70 }, { pMakeup, 60 }, { pDoppler, 80 }, { pJitter, 5 }, { pOpening, 0 } } },
            { "Cathedral Window",    { { pDistance, 15 }, { pRange, 60 }, { pSpace, 3 }, { pMaterial, 6 }, { pAmount, 60 }, { pOpening, 10 }, { pRoom, 55 }, { pJitter, 50 }, { pAir, 20 }, { pBody, 65 }, { pMakeup, 60 }, { pDoppler, 80 } } },
            { "Keyhole Whistle",     { { pDistance, 6 }, { pRange, 20 }, { pSpace, 3 }, { pMaterial, 3 }, { pAmount, 95 }, { pOpening, 8 }, { pRoom, 20 }, { pAir, 20 }, { pBody, 80 }, { pMakeup, 50 }, { pDoppler, 80 }, { pJitter, 15 } } },
            { "Crack in the Stone",  { { pDistance, 18 }, { pRange, 50 }, { pSpace, 4 }, { pMaterial, 1 }, { pAmount, 90 }, { pOpening, 25 }, { pRoom, 60 }, { pJitter, 55 }, { pAir, 25 }, { pBody, 80 }, { pMakeup, 55 }, { pDoppler, 80 } } },
            // 3.1: Doppler, Barrier Body and Make-up
            { "No Doppler, Heavy Wall", { { pDistance, 30 }, { pRange, 60 }, { pDoppler, 0 }, { pBody, 90 }, { pMakeup, 40 }, { pRoom, 50 }, { pAir, 30 } } },
            { "Fast Pass, Full Doppler", { { pDistance, 22 }, { pRange, 80 }, { pDoppler, 100 }, { pBody, 25 }, { pMakeup, 80 }, { pRoom, 35 }, { pAir, 25 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pBody: return "What a barrier keeps. A wall, water or a window muffle the highs but the low body still gets through, so a sound behind a barrier should not just vanish. Barrier Body lifts the lows (a low shelf, a ring in the glass and the pipe) and makes up the level so every barrier stays within about 3 dB of Open at the same distance. 0 is the old, thin, quiet barrier.";
            case pMaterial: return "What the barrier is made of, with its own ring: Stone (deep, heavy), Iron (a metallic ring), Oak (warm, woody), Flesh (a damped thud), Mist (a soft veil that eats the highs), Stained Glass (a bright ring up high). Loud hits shake the ring harder. It works with Amount and, if you like, with the Barrier choice too. Off leaves the barrier as it was.";
            case pOpening: return "A gap in the barrier: a door ajar, a crack, a keyhole. The highs leak through, and a narrow gap whistles. 0 is closed (and off). Works with every Material, and with Off.";
            case pMakeup: return "Puts back some of the level the distance takes off, so a far sound is not too quiet: 0 is the natural fall (a far sound is very quiet), 100 keeps it about as loud as it was. The ceiling still holds.";
            case pJitter: return "Early reflections that arrive just ahead of the place, with each tap nudged in time by a different amount for every instance, so two copies on two tracks never phase together. 0 is off.";
            case pGround: return "The sound that bounces off the grass arrives a hair behind the direct sound and out of phase, so the highs get the hollow, swept comb of a sound heard across open ground. Stronger the farther away it is. 0 is off.";
            case pScatter: return "Wind and heat bend the sound on its way: a slow, uneven flutter in the level that grows with the distance. It makes far sounds feel like they are crossing real air. 0 is off.";
            case pHaunt: return "Adds a haunted place to the sound: a crypt, a cathedral, a cave, a flooded tunnel, catacombs or an abyss, with drifting echoes, whispers and a presence. Off leaves Farcall as it was.";
            case pHEchoes: return "Drifting echoes that answer the sound inside the haunted place.";
            case pHWhispers: return "A soft, smeared, whispered copy of the sound that trails behind it.";
            case pHPresence: return "Something else in the place that follows the sound, an octave below, now and then coming closer.";
            case pHWeather: return "Does nothing any more: the weather was taken out in 4.0. It is kept so that old projects and automation still load.";
            case pAngle: return "Where the sound is round you: 0 is straight ahead, 90 is on your right, -90 on your left, 180 behind. In stereo it pans left and right, and behind only sounds a little duller; in surround and on headphones it is all round you. A Pass By turns with it. Automation that jumps from 180 to -180 takes the short way behind you; a slow ramp between those two passes in front.";
            case pMotion: return "What the sound does when you press GO: Approach (from the Distance dial's spot to Closest), Recede (back out), or Pass By (along a straight line that passes you at Closest, sweeping across the stereo field). Angle turns the path: at 90 it passes on your right from front to back, which stereo can hardly show. Still does nothing.";
            case pSpeed: return "How fast it travels, in metres per second (a walk is 1.5, a car 20, a bullet 340).";
            case pClosest: return "How close it gets to you: where Approach ends, and how near a Pass By goes.";
            case pDoppler: return "How much the pitch bends as it moves (true Doppler, from the changing distance). 0 is none. After a move the sound stays as late as its distance makes it until it pauses, or until you move the puck.";
            case pGo: return "Sends the sound on its way (Motion, Speed, Closest). Turn it on in your DAW's automation to start it at a set point.";
            case pDistance: return "How far away it is, as a share of the Range. Drag the puck out on the disc, or turn the dial.";
            case pRange:    return "How many metres Distance 100% is. The same sound at 40 m or at 800 m.";
            case pAir:      return "How much the air eats the highs on the way (more with distance). 0 is perfectly clear air; at the top, anything far away is a dull thud.";
            case pRoom:     return "How much of the place you hear. Near, the sound is dry; far, the place takes over.";
            case pSpace:    return "What kind of place: Open Field, Forest, Canyon (echoes), Hall, Cave.";
            case pBarrier:  return "What stands between: nothing, a Wall, a Corner (only the bent sound arrives), Water, Glass (a window: the lows are lost, the thin highs ring) or a Pipe (hollow, tinny, with a metallic ring).";
            case pAmount:   return "How thick the wall or glass is, how tight the corner is, how deep the water is or how long and narrow the pipe is. It builds slowly at first and bites at the top.";
            case pMatch:    return "Holds the output at the loudness of the sound that comes in, whatever the distance, the barrier and the place take off (up to 30 dB). The distance stays in the tone and the space; the fading is left to you, or to your game engine's own distance curve. A moving sound keeps an even level too. Output still turns it up or down.";
            case pOutput:   return "Output level.";
            case pCeiling:  return "Maximum output level (look-ahead limiter).";
            default:        return "";
        }
    }
}
