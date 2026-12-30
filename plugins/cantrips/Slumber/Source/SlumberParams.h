#pragma once

// Slumber parameter table and presets: a sleeping beast dreams your sound back. A cantrip since 1.0.0: three bars (Mix, Restless, Key) and Roll
// Over; every other parameter is set by the presets and is hidden in the window, but stays here for old sessions, automation and Puppeteer.

#include "SkParams.h"
#include "WhorlParams.h"
#include <deque>
#include <string>
#include <vector>

namespace slm
{
    enum ParamIndex
    {
        pDrone, pPitch, pLoop, pSpeed, pTone, pEcho, pFog, pMix,   // the eight dials on the ring
        pFreeze, pLoopRec,                                         // the two buttons
        pModel, pTime, pSpread, pWobble, pWobbleRate, pWobbleDepth, pDrive, pNoise, pEchoHp, pEchoLp,
        pFilter, pReso, pResMix, pResDecay,
        pDrift, pLoopSrc, pLoopPost,
        pOutput,
        pFollow,                                                   // how much the drone follows the input's level
        kNumBase,                                                  // the bed's own parameters end here
        pW0 = kNumBase,                                            // 0.10.0: Whorl's whole table follows (a second stage after the bed)
        // 1.0.0: which dream of the preset, how often something happens by itself, the note of the drone and the ringing, and a hidden switch:
        // on in a session or user preset made before 1.0.0, which then sounds exactly as it did (Follow, Loop Rec and all)
        pDream = pW0 + whl::kNumParams, pRestless, pKey, pClassic,
        kNumParams
    };

    enum Model { mTape = 0, mBbd = 1, mDigital = 2 };
    enum Spread { sPong = 0, sDual = 1, sWide = 2 };
    enum FilterMode { fSweep = 0, fLow = 1, fHigh = 2, fBand = 3, fComb = 4 };

    inline const char* const kModelNames[3]  = { "Tape", "BBD", "Digital" };
    inline const char* const kSpreadNames[3] = { "Ping-Pong", "Dual", "Wide" };
    inline const char* const kWobbleNames[6] = { "Sine", "Triangle", "Smooth Random", "Sample & Hold", "Wow & Flutter", "Follower" };
    inline const char* const kFilterNames[5] = { "Sweep", "Low-pass", "High-pass", "Band-pass", "Comb" };
    inline const char* const kLoopSrcNames[2] = { "Input", "Output" };
    inline const char* const kLoopPostNames[2] = { "Before Filter", "After Resonator" };

    inline const char* const kKeyNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

    inline const sk::ParamInfo kBaseParams[kNumBase] =
    {
        sk::cont ("drone",     "Drone",        0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("pitch",     "Pitch",       -24.0f, 24.0f, 0.1f, 0.0f, 1, "st"),
        sk::cont ("loop",      "Loop",         0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("speed",     "Speed",       -2.0f, 2.0f, 0.01f, 1.0f, 2, "x"),
        sk::cont ("tone",      "Tone",         0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont ("echo",      "Echo",         0.0f, 100.0f, 1.0f, 40.0f, 0, "%"),
        sk::cont ("fog",       "Fog",          0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont ("mix",       "Mix",          0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::toggle ("freeze",  "Freeze", false),
        sk::toggle ("looprec", "Loop Rec", false),
        sk::choice ("model",   "Model",        kModelNames, 0),
        sk::cont ("time",      "Echo Time",    20.0f, 2000.0f, 1.0f, 420.0f, 0, "ms", 400.0f),
        sk::choice ("spread",  "Spread",       kSpreadNames, 0),
        sk::choice ("wobble",  "Wobble Shape", kWobbleNames, 4),
        sk::cont ("wobrate",   "Wobble Rate",  0.05f, 12.0f, 0.01f, 0.6f, 2, "Hz", 1.0f),
        sk::cont ("wobdepth",  "Wobble Depth", 0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::cont ("drive",     "Drive",        0.0f, 100.0f, 1.0f, 15.0f, 0, "%"),
        sk::cont ("noise",     "Noise",        0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("echohp",    "Echo High-pass", 20.0f, 2000.0f, 1.0f, 60.0f, 0, "Hz", 200.0f),
        sk::cont ("echolp",    "Echo Low-pass", 500.0f, 18000.0f, 10.0f, 9000.0f, 0, "Hz", 4000.0f),
        sk::choice ("filter",  "Filter",       kFilterNames, 0),
        sk::cont ("reso",      "Resonance",    0.0f, 100.0f, 1.0f, 15.0f, 0, "%"),
        sk::cont ("resmix",    "Resonator",    0.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont ("resdecay",  "Resonator Decay", 0.1f, 6.0f, 0.01f, 1.5f, 2, "s", 1.0f),
        sk::cont ("drift",     "Drift",        0.0f, 100.0f, 1.0f, 25.0f, 0, "%"),
        sk::choice ("loopsrc", "Loop Source",  kLoopSrcNames, 0),
        sk::choice ("looppost","Loop Position", kLoopPostNames, 0),
        sk::cont ("output",    "Output",      -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont ("follow",    "Drone Follow", 0.0f, 100.0f, 1.0f, 60.0f, 0, "%"),
    };

    // What a parameter was before 1.0.0 when nothing had set it: old sessions and presets that lack one get this value.
    inline float oldDefault (int i)
    {
        if (i < kNumBase) return kBaseParams[i].def;
        if (i < pDream) return i == pW0 + whl::pMix ? 0.0f : whl::kParams[i - pW0].def;
        return i == pRestless ? 40.0f : 0.0f;
    }

    // 1.0.0: 16 presets, and they do the work: they set every hidden control. The Loop plays by itself (Sleeper), Freeze is never on, and
    // Follow is always 100, so none of them says so. Restless and Key are yours (SlumberTraits::factoryKeeps).
    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> p = []
        {
            std::vector<sk::Preset> q =
            {
                { "Empty Warehouse",     { { pModel, mDigital }, { pTime, 1400 }, { pEcho, 82 }, { pSpread, sWide }, { pFog, 18 }, { pTone, 62 }, { pWobbleDepth, 0 }, { pDrive, 0 }, { pDrift, 10 }, { pMix, 65 }, { pEchoHp, 120 }, { pEchoLp, 7000 }, { pW0 + whl::pMix, 20 }, { pW0 + whl::pDelay, 0 }, { pW0 + whl::pReverb, 45 }, { pW0 + whl::pReverbSize, 85 }, { pW0 + whl::pReverbDamp, 55 } } },
                { "Submarine Hull",      { { pDrone, 70 }, { pPitch, -24 }, { pTone, 14 }, { pFilter, fLow }, { pReso, 55 }, { pResMix, 35 }, { pResDecay, 4.0f }, { pFog, 60 }, { pEcho, 20 }, { pMix, 80 }, { pWobbleRate, 0.3f }, { pEchoHp, 40 }, { pEchoLp, 2500 }, { pW0 + whl::pMix, 15 }, { pW0 + whl::pDelay, 0 }, { pW0 + whl::pReverb, 35 }, { pW0 + whl::pColor, -30 }, { pW0 + whl::pReverbSize, 70 }, { pW0 + whl::pReverbDamp, 70 } } },
                { "Frozen Moment",       { { pFog, 90 }, { pEcho, 92 }, { pPitch, 12 }, { pResMix, 50 }, { pResDecay, 3.5f }, { pTone, 70 }, { pMix, 90 }, { pEchoHp, 100 }, { pEchoLp, 6000 }, { pWobbleRate, 0.25f }, { pW0 + whl::pMix, 30 }, { pW0 + whl::pPitch, 60 }, { pW0 + whl::pReverb, 60 }, { pW0 + whl::pReverbSize, 90 }, { pW0 + whl::pDelay, 40 }, { pW0 + whl::pColor, -10 } } },
                { "Ghost Choir",         { { pDrone, 50 }, { pPitch, 7 }, { pResMix, 70 }, { pResDecay, 5.0f }, { pFog, 80 }, { pTone, 65 }, { pDrift, 70 }, { pEcho, 35 }, { pMix, 80 }, { pWobbleRate, 0.35f }, { pEchoHp, 200 }, { pEchoLp, 7500 }, { pW0 + whl::pMix, 25 }, { pW0 + whl::pPitch, 40 }, { pW0 + whl::pReverb, 55 }, { pW0 + whl::pMod, 35 }, { pW0 + whl::pModRate, 0 }, { pW0 + whl::pDelay, 0 } } },
                { "Machine Lullaby",     { { pLoop, 90 }, { pSpeed, 0.5f }, { pFilter, fComb }, { pReso, 60 }, { pDrive, 40 }, { pWobble, 3 }, { pWobbleRate, 4.0f }, { pWobbleDepth, 45 }, { pEcho, 30 }, { pMix, 75 }, { pEchoHp, 250 }, { pEchoLp, 5000 }, { pW0 + whl::pMix, 20 }, { pW0 + whl::pDelay, -30 }, { pW0 + whl::pTime, 5 }, { pW0 + whl::pRange, 2 }, { pW0 + whl::pMotion, -40 } } },
                { "Backwards Dream",     { { pLoop, 95 }, { pSpeed, -1.0f }, { pEcho, 70 }, { pFog, 70 }, { pTone, 45 }, { pModel, mTape }, { pWobbleDepth, 60 }, { pMix, 85 }, { pWobbleRate, 0.4f }, { pEchoHp, 80 }, { pEchoLp, 5500 }, { pW0 + whl::pMix, 25 }, { pW0 + whl::pPitch, -25 }, { pW0 + whl::pDelay, 45 }, { pW0 + whl::pReverb, 50 }, { pW0 + whl::pReverbSize, 75 }, { pW0 + whl::pRange, 0 } } },
                { "Deep Space",          { { pDrone, 80 }, { pPitch, -24 }, { pFog, 95 }, { pEcho, 60 }, { pTime, 1800 }, { pTone, 25 }, { pSpread, sWide }, { pDrift, 90 }, { pMix, 85 }, { pWobbleRate, 0.12f }, { pEchoHp, 40 }, { pEchoLp, 4000 }, { pW0 + whl::pMix, 30 }, { pW0 + whl::pPitch, -50 }, { pW0 + whl::pReverb, 70 }, { pW0 + whl::pReverbSize, 95 }, { pW0 + whl::pReverbDamp, 70 }, { pW0 + whl::pDelay, 40 }, { pW0 + whl::pRange, 0 } } },
                { "Slow Motion City",    { { pLoop, 85 }, { pSpeed, 0.25f }, { pEcho, 45 }, { pFog, 75 }, { pSpread, sWide }, { pTone, 40 }, { pMix, 80 }, { pWobbleRate, 0.15f }, { pEchoHp, 80 }, { pEchoLp, 5500 }, { pW0 + whl::pMix, 25 }, { pW0 + whl::pMotion, 35 }, { pW0 + whl::pReverb, 55 }, { pW0 + whl::pDelay, 45 }, { pW0 + whl::pRange, 0 }, { pW0 + whl::pMod, 25 } } },
                { "Crystal Cave",        { { pResMix, 80 }, { pResDecay, 6.0f }, { pPitch, 12 }, { pFog, 70 }, { pTone, 75 }, { pEcho, 65 }, { pDrone, 20 }, { pMix, 80 }, { pWobbleRate, 0.5f }, { pEchoHp, 250 }, { pEchoLp, 12000 }, { pW0 + whl::pMix, 30 }, { pW0 + whl::pPitch, 80 }, { pW0 + whl::pReverb, 65 }, { pW0 + whl::pReverbSize, 85 }, { pW0 + whl::pReverbDamp, 25 }, { pW0 + whl::pDelay, 45 }, { pW0 + whl::pColor, 15 } } },
                { "Burnt Tape",          { { pModel, mTape }, { pDrive, 90 }, { pNoise, 60 }, { pWobbleDepth, 100 }, { pLoop, 60 }, { pSpeed, -0.5f }, { pEcho, 60 }, { pEchoLp, 2000 }, { pTone, 35 }, { pMix, 80 }, { pWobbleRate, 2.4f }, { pEchoHp, 180 }, { pW0 + whl::pMix, 25 }, { pW0 + whl::pDelay, -70 }, { pW0 + whl::pTime, 3 }, { pW0 + whl::pColor, -40 }, { pW0 + whl::pTexture, -30 }, { pW0 + whl::pRange, 1 } } },
                { "Wind Through Pipes",  { { pFilter, fComb }, { pReso, 80 }, { pResMix, 60 }, { pResDecay, 3.0f }, { pNoise, 40 }, { pDrift, 60 }, { pTone, 55 }, { pFog, 30 }, { pMix, 65 }, { pWobbleRate, 0.7f }, { pEchoHp, 300 }, { pEchoLp, 7000 }, { pW0 + whl::pMix, 20 }, { pW0 + whl::pTexture, 35 }, { pW0 + whl::pReverb, 35 }, { pW0 + whl::pDelay, 0 }, { pW0 + whl::pColor, 20 }, { pW0 + whl::pColorReso, 60 }, { pW0 + whl::pColorMode, 1 } } },
                { "Cathedral Never Ends",{ { pModel, mDigital }, { pTime, 1900 }, { pEcho, 90 }, { pFog, 85 }, { pResMix, 40 }, { pResDecay, 6.0f }, { pTone, 60 }, { pSpread, sWide }, { pWobbleDepth, 0 }, { pMix, 75 }, { pWobbleRate, 0.2f }, { pEchoHp, 90 }, { pEchoLp, 6500 }, { pW0 + whl::pMix, 30 }, { pW0 + whl::pPitch, 50 }, { pW0 + whl::pReverb, 80 }, { pW0 + whl::pReverbSize, 100 }, { pW0 + whl::pReverbDamp, 45 }, { pW0 + whl::pDelay, 0 } } },
                { "Sleeping Giant",      { { pDrone, 90 }, { pPitch, -24 }, { pTone, 10 }, { pDrive, 50 }, { pFog, 30 }, { pEcho, 10 }, { pMix, 60 }, { pWobbleRate, 0.15f }, { pEchoHp, 40 }, { pEchoLp, 2500 }, { pOutput, -1 }, { pW0 + whl::pMix, 15 }, { pW0 + whl::pReverb, 40 }, { pW0 + whl::pPitch, -60 }, { pW0 + whl::pColor, -40 }, { pW0 + whl::pDelay, 0 } } },
                { "Shimmer Bed",   { { pDrone, 40 }, { pPitch, -12 }, { pFog, 50 }, { pEcho, 30 }, { pMix, 60 }, { pW0 + whl::pMix, 55 }, { pW0 + whl::pPitch, 70 }, { pW0 + whl::pReverb, 65 }, { pW0 + whl::pDelay, 40 }, { pW0 + whl::pReverbSize, 80 }, { pW0 + whl::pColor, -15 } } },
                { "Moth Fog",  { { pFog, 70 }, { pDrone, 25 }, { pEcho, 25 }, { pMix, 70 }, { pW0 + whl::pMix, 70 }, { pW0 + whl::pTexture, -55 }, { pW0 + whl::pTexRoute, 1 }, { pW0 + whl::pReverb, 55 }, { pW0 + whl::pReverbDamp, 60 }, { pW0 + whl::matIndex (whl::sRnd, whl::dTex), 30 }, { pW0 + whl::pRndDiv, 4 }, { pW0 + whl::pRndGlide, 70 } } },
                { "Slow Machine", { { pLoop, 85 }, { pSpeed, 0.5f }, { pResMix, 55 }, { pResDecay, 2.5f }, { pPitch, -7 }, { pFilter, fBand }, { pReso, 40 }, { pWobble, 5 }, { pWobbleDepth, 50 }, { pOutput, -2 }, { pMix, 75 } } },
            };
            // every value is written out, so a preset does not lean on the table's defaults (those are the first preset's)
            for (auto& r : q)
            {
                std::vector<float> v ((size_t) kNumParams);
                for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = oldDefault (i);
                for (auto& kv : r.values) v[(size_t) kv.first] = kv.second;
                v[pFollow] = 100.0f;
                r.values.clear();
                for (int i = 0; i < kNumParams; ++i) r.values.push_back ({ i, v[(size_t) i] });
            }
            return q;
        }();
        return p;
    }

    // The table: the bed's own parameters, then Whorl's (ids "w_...", names "Whorl ..."), then the four of 1.0.0. The defaults are the first preset.
    namespace detail
    {
        struct Table
        {
            std::deque<std::string> strings;
            std::vector<sk::ParamInfo> v;
            const char* keep (const std::string& s) { strings.push_back (s); return strings.back().c_str(); }
            Table()
            {
                for (int i = 0; i < kNumBase; ++i) v.push_back (kBaseParams[i]);
                for (int i = 0; i < whl::kNumParams; ++i)
                {
                    sk::ParamInfo q = whl::kParams[i];
                    q.id = keep (std::string ("w_") + whl::kParams[i].id);
                    q.name = keep (std::string ("Whorl ") + whl::kParams[i].name);
                    v.push_back (q);
                }
                v.push_back (sk::cont ("dream", "Dream", 0.0f, 999.0f, 1.0f, 0.0f, 0, ""));
                v.push_back (sk::cont ("restless", "Restless", 0.0f, 100.0f, 1.0f, 40.0f, 0, "%"));
                v.push_back (sk::choice ("key", "Key", kKeyNames, 0));
                auto c = sk::toggle ("classic", "Old Sound", false); c.automatable = false; v.push_back (c);
                for (auto& kv : presets()[0].values) if (kv.first < pDream) v[(size_t) kv.first].def = kv.second;
            }
        };
    }
    inline const sk::ParamInfo* params() { static const detail::Table t; return t.v.data(); }
    inline const sk::ParamInfo* const kParams = params();

    inline const char* help (int i)
    {
        if (i == pDream) return "Which dream of this preset you hear. 0 is the preset as it was made.";
        if (i == pRestless) return "How often something happens by itself: about every 7 seconds at 40, every 3 at 100, never at 0.";
        if (i == pKey) return "The note the drone and the ringing are tuned to. Set it to the key of your song; presets and dreams leave it alone.";
        if (i == pClassic) return "On in a project made before this version: it sounds as it did.";
        if (i >= pW0) return whl::help (i - pW0);
        switch (i)
        {
            case pDrone:   return "A soft oscillator bed (a sine and slightly detuned saws) under your sound. 0 is none.";
            case pPitch:   return "Pitch of the drone and the resonator, in semitones from a low C.";
            case pLoop:    return "How much of the captured loop is mixed in. Switch Loop Rec on, play, switch it off: the last stretch (up to 5 s) loops.";
            case pSpeed:   return "Loop speed: 1 is normal, negative plays backwards, 0 stops it.";
            case pTone:    return "One dial for the filter. Centre is open. Lower closes it (a darker sound), higher thins out the lows. The Filter setting changes this to a plain cutoff.";
            case pEcho:    return "How much the echo repeats and how loud it is.";
            case pFog:     return "A big soft reverb that smears everything. Higher is longer and wider.";
            case pMix:     return "Dry and wet: your own sound on the left, the dream on the right.";
            case pFreeze:  return "Holds the echo and fog tails where they are, and stops new sound going in. Turn it off to let go.";
            case pLoopRec: return "On: records into the loop (up to 5 s). Off: the recorded sound starts looping.";
            case pModel:   return "The character of the echo: Tape (warm, wobbling, darker each repeat), BBD (dark, gritty, old pedal) or Digital (clean).";
            case pTime:    return "Echo time.";
            case pSpread:  return "Ping-Pong bounces left and right. Dual runs two independent echoes (the right one a little shorter). Wide makes a stereo image from one echo.";
            case pWobble:  return "The shape of the wobble on the echo time.";
            case pWobbleRate: return "How fast the echo time wobbles.";
            case pWobbleDepth: return "How far the echo time wobbles. A little is tape age; a lot is seasick.";
            case pDrive:   return "Warm saturation inside the echo loop. It builds with the repeats.";
            case pNoise:   return "Hiss and crackle inside the echo loop.";
            case pEchoHp:  return "Thins the lows out of each repeat so the echo does not turn to mud.";
            case pEchoLp:  return "Darkens each repeat. Lower is a softer, older echo.";
            case pFilter:  return "Sweep: the Tone dial closes or opens the sound. The others are a plain filter with Tone as the cutoff. Comb rings at a pitch.";
            case pReso:    return "How sharp the filter is.";
            case pResMix:  return "A ringing tuned body at the Pitch: the sound plays a note.";
            case pResDecay: return "How long the ring lasts.";
            case pDrift:   return "A slow random wander of the drone pitch, the filter and the echo time. It stops the bed sounding fixed.";
            case pLoopSrc: return "What the loop records: the input, or the whole output (to build layers).";
            case pLoopPost: return "Where the loop plays: before the filter (it is shaped by it) or after the resonator.";
            case pOutput:  return "Output level.";
            case pFollow:  return "How much the drone's level follows the level of what goes in, quickly (about 60 ms to rise, half a second to fall). 0 is a steady drone; 100 fades it away in silence and brings it up with the sound.";
            default:       return "";
        }
    }
}
