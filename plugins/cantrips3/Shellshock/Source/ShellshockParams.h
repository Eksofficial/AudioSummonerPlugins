#pragma once

// Shellshock parameter table and presets: what the world sounds like when the listener is hurt.

#include "SkParams.h"
#include <vector>

namespace shk
{
    enum ParamIndex
    {
        pEffect, pTrigger, pShape,
        pStun, pBlow, pThresh, pOnset, pRecover, pSeed,
        pMuffle, pDuck, pSway, pPressure, pMix, pCeiling,
        pRing, pRingHz, pHeart, pBreath, pBubbles, pOutput,
        kNumParams
    };

    enum Command { cmdTrigger = 0, cmdClear = 1 };

    // 2.0.0: Failing Radio and Failing Machine are Dwindling, folded in: the same engine, driven by how hurt the listener is (the source fails as the severity rises)
    inline const char* const kEffectNames[7]  = { "Concussion", "Underwater", "Drunk", "Panic", "Dying", "Failing Radio", "Failing Machine" };
    inline const char* const kTriggerNames[3] = { "Manual", "Hit", "Play" };
    inline const char* const kShapeNames[3]   = { "Even", "Lingering", "Waves" };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("effect",   "Effect",       kEffectNames, 0),
        sk::choice ("trigger",  "Trigger",      kTriggerNames, 0),
        sk::choice ("shape",    "Recovery",     kShapeNames, 0),
        sk::cont   ("stun",     "Stun",         0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("blow",     "Blow",         0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("thresh",   "Threshold",    -40.0f, 0.0f, 0.5f, -8.0f, 1, "dB"),
        sk::cont   ("onset",    "Onset",        5.0f, 2000.0f, 1.0f, 40.0f, 0, "ms", 120.0f),
        sk::cont   ("recover",  "Recover",      1.0f, 60.0f, 0.5f, 8.0f, 1, "s", 8.0f),
        sk::cont   ("seed",     "Seed",         0.0f, 100.0f, 1.0f, 7.0f, 0, ""),
        sk::cont   ("muffle",   "Muffle",       0.0f, 100.0f, 1.0f, 80.0f, 0, "%"),
        sk::cont   ("duck",     "Duck",         0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("sway",     "Sway",         0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont   ("pressure", "Pressure",     0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("mix",      "Mix",          0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("ceiling",  "Ceiling",      -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
        sk::cont   ("ring",     "Ring",         0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::cont   ("ringHz",   "Ring Pitch",   1500.0f, 10000.0f, 10.0f, 5200.0f, 0, "Hz", 4500.0f),
        sk::cont   ("heart",    "Heartbeat",    0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("breath",   "Breath",       0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("bubbles",  "Bubbles",      0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("output",   "Output",       -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
    };

    inline std::vector<sk::Preset> makePresets()
    {
        using V = std::vector<std::pair<int, float>>;
        std::vector<sk::Preset> ps;
        auto add = [&] (const char* name, V v) { ps.push_back ({ name, v }); };
        add ("Shellshock", {});
        add ("Grenade Nearby",   { { pEffect, 0 }, { pTrigger, 1 }, { pThresh, -6 }, { pRecover, 9 }, { pRing, 70 }, { pPressure, 70 } });
        add ("Ringing Ears",     { { pEffect, 0 }, { pShape, 1 }, { pRecover, 16 }, { pMuffle, 55 }, { pDuck, 35 }, { pRing, 90 }, { pHeart, 0 } });
        add ("Blast Waves",      { { pEffect, 0 }, { pShape, 2 }, { pRecover, 14 }, { pRing, 65 }, { pHeart, 30 }, { pSway, 55 } });
        add ("Knocked Down",     { { pEffect, 0 }, { pOnset, 15 }, { pRecover, 12 }, { pDuck, 85 }, { pMuffle, 95 }, { pPressure, 85 }, { pHeart, 60 } });
        add ("Dive Under",       { { pEffect, 1 }, { pOnset, 120 }, { pRecover, 4 }, { pMuffle, 90 }, { pBubbles, 70 }, { pPressure, 55 } });
        add ("Drowning",         { { pEffect, 1 }, { pStun, 70 }, { pMuffle, 100 }, { pDuck, 55 }, { pBubbles, 100 }, { pHeart, 70 }, { pBreath, 0 } });
        add ("Pool Floor",       { { pEffect, 1 }, { pStun, 100 }, { pMuffle, 70 }, { pDuck, 25 }, { pSway, 30 }, { pBubbles, 25 }, { pHeart, 0 } });
        add ("Three Drinks In",  { { pEffect, 2 }, { pStun, 35 }, { pSway, 55 }, { pMuffle, 25 }, { pDuck, 15 } });
        add ("Barely Standing",  { { pEffect, 2 }, { pStun, 80 }, { pSway, 90 }, { pMuffle, 45 }, { pDuck, 40 }, { pHeart, 30 }, { pBreath, 40 } });
        add ("Poisoned",         { { pEffect, 2 }, { pStun, 60 }, { pSway, 75 }, { pMuffle, 60 }, { pPressure, 60 }, { pHeart, 55 }, { pBreath, 50 } });
        add ("Heart in Throat",  { { pEffect, 3 }, { pStun, 60 }, { pHeart, 90 }, { pBreath, 60 }, { pMuffle, 40 }, { pDuck, 25 } });
        add ("Panic Run",        { { pEffect, 3 }, { pStun, 85 }, { pHeart, 100 }, { pBreath, 90 }, { pPressure, 70 }, { pMuffle, 55 } });
        add ("Tunnel Vision",    { { pEffect, 3 }, { pStun, 100 }, { pMuffle, 80 }, { pDuck, 45 }, { pHeart, 80 }, { pBreath, 40 } });
        add ("Bleeding Out",     { { pEffect, 4 }, { pTrigger, 0 }, { pOnset, 600 }, { pRecover, 30 }, { pShape, 1 }, { pHeart, 80 }, { pBreath, 60 } });
        add ("Last Breath",      { { pEffect, 4 }, { pStun, 90 }, { pHeart, 60 }, { pBreath, 100 }, { pRing, 40 }, { pDuck, 80 } });
        add ("Flatline",         { { pEffect, 4 }, { pStun, 100 }, { pRing, 100 }, { pRingHz, 1000 }, { pHeart, 0 }, { pBreath, 0 } });
        add ("Gunfire Daze",     { { pEffect, 0 }, { pTrigger, 1 }, { pThresh, -4 }, { pBlow, 70 }, { pRecover, 5 }, { pMuffle, 60 }, { pRing, 50 }, { pHeart, 20 } });
        add ("Dying Battery",    { { pEffect, 5 }, { pStun, 70 }, { pMuffle, 60 } });
        add ("Radio Dropping Out", { { pEffect, 5 }, { pStun, 45 }, { pMuffle, 40 } });
        add ("Machine Failing",  { { pEffect, 6 }, { pStun, 55 }, { pMuffle, 60 } });
        add ("Hit by a Truck",   { { pEffect, 0 }, { pBlow, 100 }, { pOnset, 8 }, { pRecover, 20 }, { pShape, 1 }, { pDuck, 90 }, { pPressure, 100 }, { pRing, 80 }, { pHeart, 70 }, { pSway, 60 } });
        return ps;
    }
    inline const std::vector<sk::Preset>& presets() { static const std::vector<sk::Preset> p = makePresets(); return p; }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pEffect:   return "What is wrong with the listener (or, for Failing Radio and Failing Machine, with the source: a radio or a machine losing power as the effect rises; Dwindling, folded in; Muffle sets its dullness and Seed its noise). Concussion: the world is muffled and ducked, a high ring, a low thump at the blow, a heartbeat. Underwater: a very dark, swaying world, a pressure rumble and bubbles. Drunk: swaying pitch, a smeared double, a dull top. Panic: a thin tunnelled world, a racing heartbeat and fast breath. Dying: dark and quiet, a slowing, faltering heartbeat, shallow breath, then a flatline.";
            case pTrigger:  return "What starts it. Manual: the TRIGGER button (or Stun). Hit: a loud sound on the track above Threshold starts a blow, scaled by how loud it was. Play: each time the song starts.";
            case pShape:    return "How it wears off. Even: a steady recovery. Lingering: it holds for a while, then lifts. Waves: it comes back in pulses, getting weaker each time.";
            case pStun:     return "How affected the listener is right now, held until you change it. Automate it, or drive it from Puppeteer, to tie it to a value in your game. The strength of a blow adds to it (the larger of the two is used).";
            case pBlow:     return "How strong a blow is when a trigger starts one: 100 % is the whole effect.";
            case pThresh:   return "Hit trigger: how loud a sound must be to start a blow. It re-arms when the sound falls 6 dB below, and waits at least 0.4 s.";
            case pOnset:    return "How fast a blow lands.";
            case pRecover:  return "How long a blow takes to wear off. The ring lasts about half as long again.";
            case pSeed:     return "Which bubbles, breaths and shimmer: the same seed gives the same ones.";
            case pMuffle:   return "How far the world closes in at full effect (a low-pass; Panic also thins the bass).";
            case pDuck:     return "How far the world drops in level at full effect, up to 24 dB.";
            case pSway:     return "How much the world sways: a slow pitch wobble, and for Drunk a smeared double.";
            case pPressure: return "A low thump at the moment of a blow, and a sub rumble while it lasts (strongest underwater).";
            case pMix:      return "Original against affected (time aligned).";
            case pCeiling:  return "Maximum output level (look-ahead limiter).";
            case pRing:     return "How loud the made-up ringing in the ears is. It is built from tones and a hiss, not samples, and outlasts the muffle. In Dying it is the flatline tone, which arrives at the very end.";
            case pRingHz:   return "The pitch of the ring.";
            case pHeart:    return "A made-up heartbeat (a lub-dub of low thumps) that gets louder with the effect. Its speed depends on the Effect: calm, racing or slowing and faltering. It is not muffled or ducked.";
            case pBreath:   return "Made-up breathing (filtered noise in cycles): heavy, fast or shallow depending on the Effect.";
            case pBubbles:  return "Made-up bubbles (short rising blips), mostly for Underwater.";
            case pOutput:   return "Output level.";
            default:        return "";
        }
    }
}
