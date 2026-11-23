#pragma once

// Slumber parameter table and presets: an ambience bed from any sound.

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
        kNumParams = pW0 + whl::kNumParams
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

    // 0.10.0: the whole table: the bed's own, then Whorl's (ids "w_...", names "Whorl ..."; Whorl's Mix starts at 0, so a new Slumber sounds as it did)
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
                    if (i == whl::pMix) q.def = 0.0f;
                    v.push_back (q);
                }
            }
        };
    }
    inline const sk::ParamInfo* params() { static const detail::Table t; return t.v.data(); }
    inline const sk::ParamInfo* const kParams = params();

    inline const std::vector<sk::Preset>& bedPresets()
    {
        static const std::vector<sk::Preset> p =
        {
            { "Room Hold",       { { pEcho, 55 }, { pFog, 45 }, { pMix, 60 }, { pTone, 42 } } },
            { "Dream Sequence",  { { pDrone, 25 }, { pEcho, 60 }, { pFog, 60 }, { pWobbleDepth, 40 }, { pMix, 65 }, { pTone, 38 } } },
            { "Underworld Bed",  { { pDrone, 55 }, { pPitch, -24 }, { pFog, 70 }, { pTone, 30 }, { pResMix, 25 }, { pResDecay, 3.0f }, { pMix, 70 }, { pDrift, 50 } } },
            { "Slow Tape Loop",  { { pLoop, 80 }, { pSpeed, 0.5f }, { pEcho, 45 }, { pModel, mTape }, { pWobbleDepth, 55 }, { pMix, 70 } } },
            { "Frozen Breath",   { { pFreeze, 1 }, { pFog, 75 }, { pEcho, 70 }, { pMix, 80 }, { pTone, 36 } } },
            { "Glass Pad",       { { pDrone, 45 }, { pPitch, 12 }, { pResMix, 40 }, { pResDecay, 2.5f }, { pFog, 55 }, { pTone, 62 }, { pMix, 65 } } },
            { "Radio Memory",    { { pModel, mBbd }, { pEcho, 60 }, { pNoise, 25 }, { pDrive, 35 }, { pEchoLp, 3500 }, { pFog, 25 }, { pMix, 55 } } },
            { "Cave Drone",      { { pDrone, 40 }, { pPitch, -12 }, { pFog, 85 }, { pEcho, 35 }, { pTone, 28 }, { pMix, 65 } } },
            { "Dust",            { { pModel, mTape }, { pNoise, 40 }, { pDrive, 30 }, { pLoop, 50 }, { pSpeed, -1.0f }, { pEcho, 50 }, { pMix, 60 } } },
            { "Long Ghost",      { { pTime, 900 }, { pEcho, 72 }, { pSpread, sPong }, { pFog, 60 }, { pTone, 40 }, { pMix, 55 } } },
            { "Wide Fog",        { { pSpread, sWide }, { pFog, 90 }, { pEcho, 30 }, { pMix, 60 } } },
            { "Clean Hold",      { { pModel, mDigital }, { pWobbleDepth, 0 }, { pDrive, 0 }, { pEcho, 55 }, { pFog, 40 }, { pDrift, 10 }, { pMix, 55 } } },
            { "Forest Floor",    { { pDrone, 15 }, { pPitch, -7 }, { pFog, 70 }, { pEcho, 35 }, { pTone, 55 }, { pSpread, sWide }, { pDrift, 45 }, { pMix, 60 } } },
            { "Ship's Hold",     { { pDrone, 35 }, { pPitch, -17 }, { pFog, 55 }, { pEcho, 25 }, { pTone, 32 }, { pWobbleDepth, 45 }, { pWobbleRate, 0.3f }, { pDrift, 60 }, { pMix, 65 } } },
            { "Cold Room Tone",  { { pDrone, 12 }, { pPitch, 5 }, { pFog, 35 }, { pEcho, 15 }, { pTone, 66 }, { pFilter, fHigh }, { pResMix, 10 }, { pResDecay, 2.0f }, { pMix, 45 } } },
            { "Distant City",    { { pModel, mBbd }, { pEcho, 50 }, { pTime, 650 }, { pEchoLp, 2800 }, { pFog, 60 }, { pTone, 35 }, { pNoise, 15 }, { pSpread, sWide }, { pMix, 55 } } },
            { "Rewind Dream",    { { pLoop, 85 }, { pSpeed, -1.0f }, { pEcho, 55 }, { pFog, 50 }, { pModel, mTape }, { pWobbleDepth, 50 }, { pTone, 42 }, { pMix, 70 } } },
            { "Haunted Radio",   { { pModel, mBbd }, { pEcho, 65 }, { pNoise, 35 }, { pDrive, 45 }, { pFilter, fBand }, { pTone, 55 }, { pReso, 45 }, { pEchoLp, 2500 }, { pMix, 60 } } },
            { "Glass Cathedral", { { pDrone, 30 }, { pPitch, 7 }, { pResMix, 55 }, { pResDecay, 4.5f }, { pFog, 85 }, { pEcho, 40 }, { pTone, 70 }, { pMix, 70 } } },
            { "Sleeping Machine",{ { pDrone, 60 }, { pPitch, -24 }, { pTone, 22 }, { pFog, 40 }, { pDrive, 40 }, { pDrift, 30 }, { pMix, 55 } } },
            { "Rain on Tin",     { { pNoise, 45 }, { pDrive, 35 }, { pFilter, fHigh }, { pTone, 70 }, { pEcho, 20 }, { pFog, 45 }, { pSpread, sWide }, { pMix, 60 } } },
            { "Slow Motion",     { { pLoop, 90 }, { pSpeed, 0.25f }, { pEcho, 35 }, { pFog, 45 }, { pTone, 38 }, { pDrift, 40 }, { pMix, 75 } } },
            { "Sub Bed",         { { pDrone, 70 }, { pPitch, -24 }, { pTone, 18 }, { pFog, 20 }, { pEcho, 10 }, { pMix, 40 } } },
            { "Underwater",      { { pFilter, fLow }, { pTone, 18 }, { pReso, 30 }, { pFog, 75 }, { pEcho, 45 }, { pWobble, 0 }, { pWobbleRate, 0.4f }, { pWobbleDepth, 55 }, { pMix, 70 } } },
            { "Comb Hum",        { { pFilter, fComb }, { pTone, 50 }, { pReso, 65 }, { pResMix, 45 }, { pResDecay, 2.2f }, { pPitch, -5 }, { pFog, 30 }, { pMix, 55 } } },
            { "Echo Chamber",    { { pModel, mDigital }, { pTime, 1100 }, { pEcho, 78 }, { pSpread, sDual }, { pFog, 35 }, { pWobbleDepth, 0 }, { pDrive, 0 }, { pTone, 55 }, { pMix, 50 } } },
            { "Frozen Choir",    { { pFreeze, 1 }, { pDrone, 35 }, { pPitch, 12 }, { pResMix, 35 }, { pResDecay, 3.0f }, { pFog, 80 }, { pEcho, 60 }, { pTone, 58 }, { pMix, 75 } } },
        };
        return p;
    }

    // the bed's presets, then Whorl's (the bed switched off under them: its Mix, Echo and Fog at 0)
    inline const std::vector<sk::Preset>& presets()
    {
        static std::deque<std::string> names;
        static const std::vector<sk::Preset> all = []
        {
            std::vector<sk::Preset> out = bedPresets();
            for (const auto& wp : whl::presets())
            {
                sk::Preset q;
                names.push_back (std::string ("Whorl: ") + wp.name);
                q.name = names.back().c_str();
                q.values.push_back ({ pMix, 0.0f }); q.values.push_back ({ pEcho, 0.0f }); q.values.push_back ({ pFog, 0.0f }); q.values.push_back ({ pFollow, 0.0f });
                for (const auto& kv : wp.values) q.values.push_back ({ kv.first + pW0, kv.second });
                out.push_back (q);
            }
            return out;
        }();
        return all;
    }

    inline const char* help (int i)
    {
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
            case pMix:     return "Dry and wet. The drone, loop, echo and fog are all on the wet side.";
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
