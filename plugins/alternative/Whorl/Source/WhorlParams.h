#pragma once

// Whorl parameter table and presets: a stereo multi-effect (Delay, Reverb, Pitch, Mod, Texture, Color) with a
// Motion generator, a Freeze, and a modulation matrix (two LFOs, an envelope follower and a random source).

#include "SkParams.h"

namespace whl
{
    enum ParamIndex
    {
        // the front: the six effects, Motion, Freeze (bipolar: centre = off)
        pMix, pRange, pTime, pDelay, pReverb, pPitch, pMod, pTexture, pColor, pMotion, pFreeze,
        // alternate modes
        pMixMode, pTexRoute, pColorMode,
        // the details
        pDelayTone, pSpread, pReverbSize, pReverbDamp, pColorReso, pModRate, pOutput,
        // tempo
        pSync, pTempo,
        // the modulation sources
        pL1Shape, pL1Rate, pL1Sync, pL1Div, pL1Phase,
        pL2Shape, pL2Rate, pL2Sync, pL2Div, pL2Phase,
        pEnvAtk, pEnvRel, pEnvGain,
        pRndDiv, pRndGlide,
        // the matrix: 4 sources x 8 destinations, -100..100 %
        pMat0,
        kNumParams = pMat0 + 32
    };

    enum Source { sL1 = 0, sL2, sEnv, sRnd, kSources };
    enum Dest { dMix = 0, dTime, dDelay, dReverb, dPitch, dMod, dTex, dColor, kDests };
    inline constexpr int matIndex (int src, int dst) { return pMat0 + src * kDests + dst; }

    enum Range { rLong = 0, rMid = 1, rShort = 2 };
    inline const char* const kRanges[3]     = { "Long", "Mid", "Short" };
    inline const char* const kMixModes[2]   = { "Blend", "Add" };
    inline const char* const kTexRoutes[2]  = { "Post", "Pre" };
    inline const char* const kColorModes[2] = { "Master", "Wet Only" };
    inline const char* const kModRates[6]   = { "2 bars", "1 bar", "1/2 bar", "1 beat", "1/2 beat", "1/4 beat" };
    inline const float kModRateBeats[6]     = { 8.0f, 4.0f, 2.0f, 1.0f, 0.5f, 0.25f };
    inline const char* const kShapes[7]     = { "Sine", "Triangle", "Saw Up", "Saw Down", "Square", "Smooth Random", "Sample & Hold" };
    inline const char* const kDivs[8]       = { "8 bars", "4 bars", "2 bars", "1 bar", "1/2", "1/4", "1/8", "1/16" };
    inline const float kDivBeats[8]         = { 32.0f, 16.0f, 8.0f, 4.0f, 2.0f, 1.0f, 0.5f, 0.25f };
    inline const char* const kSrcNames[4]   = { "LFO 1", "LFO 2", "ENV", "RND" };
    inline const char* const kDestNames[8]  = { "Mix", "Time", "Delay", "Reverb", "Pitch", "Mod", "Texture", "Color" };

    // the ten time steps of each range, in beats (a beat = a quarter note)
    inline const float kTimeBeats[3][10] =
    {
        { 16.0f, 12.0f, 8.0f, 6.0f, 4.0f, 3.0f, 2.0f, 1.5f, 1.0f, 0.75f },                                                   // Long
        { 4.0f, 3.0f, 2.0f, 1.5f, 1.0f, 0.75f, 0.5f, 0.375f, 0.25f, 0.1875f },                                                // Mid
        { 0.125f, 0.0833f, 0.0625f, 0.04167f, 0.03125f, 0.02083f, 0.015625f, 0.01042f, 0.0078f, 0.0052f },                     // Short
    };

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::cont ("mix",       "Mix",            0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::choice ("range",   "Delay Range",    kRanges, 1),
        sk::cont ("time",      "Delay Time",     0.0f, 9.0f, 1.0f, 4.0f, 0, ""),
        sk::cont ("delay",     "Delay",       -100.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::cont ("reverb",    "Reverb",      -100.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont ("pitch",     "Pitch",       -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("mod",       "Mod",         -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("texture",   "Texture",     -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("color",     "Color",       -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("motion",    "Motion",      -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::toggle ("freeze",  "Freeze", false),
        sk::choice ("mixmode", "Mix Mode",       kMixModes, 0),
        sk::choice ("texroute","Texture Route",  kTexRoutes, 0),
        sk::choice ("colormode","Color Acts On", kColorModes, 0),
        sk::cont ("delaytone", "Delay Tone",   800.0f, 18000.0f, 10.0f, 9000.0f, 0, "Hz", 4000.0f),
        sk::cont ("spread",    "Delay Spread",   0.0f, 100.0f, 1.0f, 70.0f, 0, "%"),
        sk::cont ("rvbsize",   "Reverb Size",    0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("rvbdamp",   "Reverb Damping", 0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont ("colorreso", "Color Resonance",0.0f, 100.0f, 1.0f, 35.0f, 0, "%"),
        sk::choice ("modrate", "Mod Rate",       kModRates, 1),
        sk::cont ("output",    "Output",       -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::toggle ("sync",    "Follow Host Tempo", true),
        sk::cont ("tempo",     "Free Tempo",    40.0f, 240.0f, 0.1f, 120.0f, 1, "bpm", 120.0f),
        sk::choice ("l1shape", "LFO 1 Shape",    kShapes, 0),
        sk::cont ("l1rate",    "LFO 1 Rate",    0.02f, 20.0f, 0.01f, 0.5f, 2, "Hz", 1.0f),
        sk::toggle ("l1sync",  "LFO 1 Sync", false),
        sk::choice ("l1div",   "LFO 1 Division", kDivs, 3),
        sk::cont ("l1phase",   "LFO 1 Phase",    0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::choice ("l2shape", "LFO 2 Shape",    kShapes, 1),
        sk::cont ("l2rate",    "LFO 2 Rate",    0.02f, 20.0f, 0.01f, 0.13f, 2, "Hz", 1.0f),
        sk::toggle ("l2sync",  "LFO 2 Sync", false),
        sk::choice ("l2div",   "LFO 2 Division", kDivs, 2),
        sk::cont ("l2phase",   "LFO 2 Phase",    0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont ("envatk",    "Env Attack",     1.0f, 500.0f, 1.0f, 15.0f, 0, "ms", 60.0f),
        sk::cont ("envrel",    "Env Release",   20.0f, 3000.0f, 1.0f, 350.0f, 0, "ms", 400.0f),
        sk::cont ("envgain",   "Env Sensitivity", 0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
        sk::choice ("rnddiv",  "Random Rate",    kDivs, 5),
        sk::cont ("rndglide",  "Random Glide",   0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont ("m_l1_mix", "LFO 1 > Mix", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("m_l1_time", "LFO 1 > Time", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("m_l1_delay", "LFO 1 > Delay", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("m_l1_reverb", "LFO 1 > Reverb", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("m_l1_pitch", "LFO 1 > Pitch", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("m_l1_mod", "LFO 1 > Mod", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("m_l1_tex", "LFO 1 > Texture", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("m_l1_color", "LFO 1 > Color", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("m_l2_mix", "LFO 2 > Mix", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("m_l2_time", "LFO 2 > Time", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("m_l2_delay", "LFO 2 > Delay", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("m_l2_reverb", "LFO 2 > Reverb", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("m_l2_pitch", "LFO 2 > Pitch", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("m_l2_mod", "LFO 2 > Mod", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("m_l2_tex", "LFO 2 > Texture", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("m_l2_color", "LFO 2 > Color", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("m_env_mix", "Envelope > Mix", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("m_env_time", "Envelope > Time", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("m_env_delay", "Envelope > Delay", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("m_env_reverb", "Envelope > Reverb", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("m_env_pitch", "Envelope > Pitch", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("m_env_mod", "Envelope > Mod", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("m_env_tex", "Envelope > Texture", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("m_env_color", "Envelope > Color", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("m_rnd_mix", "Random > Mix", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("m_rnd_time", "Random > Time", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("m_rnd_delay", "Random > Delay", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("m_rnd_reverb", "Random > Reverb", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("m_rnd_pitch", "Random > Pitch", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("m_rnd_mod", "Random > Mod", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("m_rnd_tex", "Random > Texture", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("m_rnd_color", "Random > Color", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
    };

    inline float M (int s, int d) { return (float) matIndex (s, d); }

    inline const std::vector<sk::Preset>& presets()
    {
        // (a matrix entry is written as { matIndex (source, destination), percent })
        static const std::vector<sk::Preset> p =
        {
            { "Init", {} },
            { "Dub Echo",        { { pDelay, 55 }, { pTime, 3 }, { pReverb, 20 }, { pColor, -25 }, { pMix, 40 } } },
            { "Tape Rot",        { { pDelay, -60 }, { pTime, 4 }, { pRange, rMid }, { pColor, -35 }, { pMod, -20 }, { pReverb, 15 }, { pMix, 45 } } },
            { "Slapback",        { { pRange, rShort }, { pTime, 0 }, { pDelay, 25 }, { pReverb, 0 }, { pMix, 35 } } },
            { "Metal Tone",      { { pRange, rShort }, { pTime, 6 }, { pDelay, 75 }, { pColor, 25 }, { pMix, 55 }, { pColorReso, 70 } } },
            { "Long Wash",       { { pRange, rLong }, { pTime, 3 }, { pDelay, 70 }, { pReverb, 55 }, { pMix, 50 }, { pColor, -20 } } },
            { "Shimmer Cloud",   { { pPitch, 75 }, { pDelay, 55 }, { pTime, 4 }, { pReverb, 65 }, { pMix, 55 }, { pColor, -15 } } },
            { "Octave Down Pad", { { pPitch, -80 }, { pDelay, 50 }, { pTime, 2 }, { pReverb, 60 }, { pMix, 60 }, { pColor, -40 } } },
            { "Angel Stack",     { { pPitch, 100 }, { pDelay, 65 }, { pTime, 3 }, { pReverb, 75 }, { pMix, 60 }, { pColor, 10 } } },
            { "Gated Room",      { { pReverb, -70 }, { pDelay, 0 }, { pMix, 45 } } },
            { "Gated Echo",      { { pReverb, -55 }, { pDelay, 40 }, { pTime, 4 }, { pMix, 45 } } },
            { "Big Hall",        { { pReverb, 85 }, { pReverbSize, 80 }, { pDelay, 0 }, { pMix, 40 } } },
            { "Wide Chorus",     { { pMod, 70 }, { pDelay, 0 }, { pReverb, 15 }, { pMix, 55 } } },
            { "Jet Flanger",     { { pMod, -80 }, { pModRate, 2 }, { pDelay, 0 }, { pReverb, 0 }, { pMix, 55 } } },
            { "Granular Bed",    { { pTexture, -60 }, { pTexRoute, 1 }, { pReverb, 60 }, { pDelay, 30 }, { pColor, -20 }, { pMix, 100 } } },
            { "Static Swell",    { { pTexture, 70 }, { pTexRoute, 1 }, { pReverb, 70 }, { pColor, 20 }, { pMix, 100 }, { pDelay, 0 },
                                   { (int) matIndex (sL2, dTex), 45 } } },
            { "Breathing Texture", { { pTexture, -45 }, { pReverb, 35 }, { pDelay, 25 }, { pMix, 45 }, { (int) matIndex (sEnv, dTex), 40 } } },
            { "Drifting Echo",   { { pDelay, 50 }, { pTime, 4 }, { pReverb, 35 }, { pMix, 45 }, { (int) matIndex (sL1, dTime), 20 },
                                   { (int) matIndex (sL2, dColor), 30 } } },
            { "Pumping Space",   { { pReverb, 70 }, { pDelay, 35 }, { pMix, 50 }, { (int) matIndex (sEnv, dReverb), -45 },
                                   { (int) matIndex (sEnv, dMix), -25 } } },
            { "Autopan Pitch",   { { pPitch, 45 }, { pDelay, 40 }, { pReverb, 40 }, { pMix, 50 }, { (int) matIndex (sL1, dPitch), 60 },
                                   { pL1Shape, 4 }, { pL1Sync, 1 }, { pL1Div, 4 } } },
            { "Random Steps",    { { pDelay, 45 }, { pTime, 5 }, { pReverb, 30 }, { pMix, 50 }, { (int) matIndex (sRnd, dTime), 45 },
                                   { (int) matIndex (sRnd, dColor), 40 }, { pRndDiv, 4 }, { pRndGlide, 10 } } },
            { "Motion Sickness", { { pMotion, -60 }, { pDelay, 50 }, { pPitch, 30 }, { pReverb, 45 }, { pMod, 40 }, { pMix, 55 } } },
            { "Slow Sweep",      { { pMotion, 45 }, { pDelay, 40 }, { pReverb, 50 }, { pMod, 35 }, { pMix, 50 } } },
            { "Frozen Pad",      { { pFreeze, 1 }, { pDelay, 40 }, { pReverb, 70 }, { pMix, 70 }, { pColor, -15 } } },
            { "Sound Source",    { { pTexture, -55 }, { pTexRoute, 1 }, { pReverb, 65 }, { pDelay, 35 }, { pPitch, 40 }, { pMix, 100 },
                                   { (int) matIndex (sL1, dColor), 70 }, { pL1Rate, 0.08f } } },
            { "DJ Filter Only",  { { pDelay, 0 }, { pReverb, 0 }, { pColor, -55 }, { pMix, 0 } } },
        };
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pMix:      return "The balance between your sound and the effects. In Blend the level stays even all the way across; in Add your sound stays at full level and Mix sets how much effect is laid on top.";
            case pRange:    return "The overall delay range: Long (up to about 10 seconds, for washes and loops), Mid (the usual musical echo) or Short (tight slapback down to metallic tones). The ranges overlap.";
            case pTime:     return "One of ten tempo-synced time steps of the Range. Changing it slides the echoes into the new time like a tape machine speeding up or slowing down.";
            case pDelay:    return "Up: clean echoes with long tails. Centre: no repeats. Down: distorted echoes, each repeat grittier and darker, like a worn tape. The further from centre, the more repeats.";
            case pReverb:   return "Up: a natural, sustained hall. Centre: no reverb. Down: a gated reverb that sounds while you play and cuts off when you stop. The reverb also catches your echoes.";
            case pPitch:    return "Up: one octave up. Centre: no shift. Down: one octave down. Pushed further, the shifted sound feeds back through the echoes and the octaves stack into a shimmer.";
            case pMod:      return "Up: a wide chorus. Centre: at rest. Down: a deep flanger. The left and right sides move against each other and the speed follows the tempo (Mod Rate).";
            case pTexture:  return "Left: a deep grainy rumble. Centre: none. Right: bright white noise. It swells when you play and fades when you leave space.";
            case pColor:    return "A DJ filter with a little resonance. Left: low-pass. Centre: no filtering. Right: high-pass. Gentle near the centre.";
            case pMotion:   return "Animates the Mix, the delay time, the repeats, the pitch, the mod and the texture at once. Left: random rhythmic steps (0.25 to 8 Hz). Right: a smooth sweep (0.05 to 2 Hz). The further from centre, the faster and deeper. It leaves the Reverb and the Range alone.";
            case pFreeze:   return "Holds what is in the delay and the reverb right now and loops it for ever. You can keep playing over it and sweep the Color; moving the Delay control afterwards does not lose it.";
            case pMixMode:  return "Blend: the classic dry and wet crossfade. Add: your sound stays at full level and Mix adds the effects on top (good under modulation).";
            case pTexRoute: return "Post: the texture sits on top of the finished mix. Pre: the texture feeds the effects, so the delay and reverb work on it. With nothing playing in, Pre makes Whorl a sound source: bring up Texture and sweep Color.";
            case pColorMode:return "Master: the filter sweeps the whole mix, dry included. Wet Only: it shapes just the effects and leaves your sound alone.";
            case pDelayTone:return "How dark each repeat gets (a low-pass in the echo loop).";
            case pSpread:   return "0: two separate echoes, one for each side. 100: the echoes bounce from left to right.";
            case pReverbSize:return "The size of the room: small to a huge hall.";
            case pReverbDamp:return "How much the reverb darkens as it fades.";
            case pColorReso:return "How much the Color filter sings at its cutoff.";
            case pModRate:  return "How long one sweep of the chorus or flanger takes, in tempo divisions.";
            case pOutput:   return "Output level.";
            case pSync:     return "On: the delay and the tempo-synced modulation follow the host's tempo. Off, or if the host gives none: Free Tempo.";
            case pTempo:    return "The tempo used when Follow Host Tempo is off.";
            case pL1Shape: case pL2Shape: return "The shape of the LFO: sine, triangle, saw up or down, square, smooth random (a wandering line) or sample and hold (random steps).";
            case pL1Rate: case pL2Rate: return "The LFO speed in Hz (when Sync is off).";
            case pL1Sync: case pL2Sync: return "On: the LFO runs in time with the tempo (Division) instead of in Hz.";
            case pL1Div: case pL2Div: return "The length of one LFO cycle in tempo divisions (when Sync is on).";
            case pL1Phase: case pL2Phase: return "Where in its cycle the LFO starts when playback starts, or the shift between the two LFOs.";
            case pEnvAtk:   return "How fast the envelope follower rises when your sound gets louder.";
            case pEnvRel:   return "How fast the envelope follower falls when your sound gets quieter.";
            case pEnvGain:  return "How sensitive the envelope follower is. Higher reaches full from a quieter sound.";
            case pRndDiv:   return "How often the random source picks a new value, in tempo divisions.";
            case pRndGlide: return "How much the random source glides between its values (0 steps, 100 a slow wander).";
            default:
                if (i >= pMat0) return "How much this source moves this destination (up or down, as a percentage of the destination's range). 0 is not connected.";
                return "";
        }
    }
}
