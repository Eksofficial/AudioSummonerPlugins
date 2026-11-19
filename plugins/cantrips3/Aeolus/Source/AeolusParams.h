#pragma once

// Aeolus parameter table and presets.
//
// Ten bands, two curves: Calm (the gain of each band when the sound is quiet) and Gale (when it is loud). Parameter index:
// Calm 0..9, Gale 10..19, then the globals.

#include "SkParams.h"
#include <string>
#include <vector>

namespace aeo
{
    constexpr int kBands = 10;
    inline constexpr int calmParam (int band) { return band; }
    inline constexpr int galeParam (int band) { return kBands + band; }

    enum Global { pCalmAt = kBands * 2, pGaleAt, pFollow, pGust, pWidth, pTilt, pProcess, pMix, pMatch, pOutput, pCeiling, kNumParams };
    enum Follow { flWhole = 0, flBand };
    enum Process { prBoth = 0, prMid, prSide };

    inline const char* const kBandNames[kBands] = { "80", "140", "250", "450", "800", "1.4k", "2.5k", "4.5k", "8k", "12k" };
    // band 0 is a low shelf and band 9 a high shelf (corner), 1 to 8 are bells (centre, Hz)
    inline constexpr float kBandHz[kBands] = { 80.0f, 140.0f, 250.0f, 450.0f, 800.0f, 1400.0f, 2500.0f, 4500.0f, 8000.0f, 12000.0f };
    // where a band's gain is the response: the bell centres, and well inside each shelf (a shelf is half its gain at its corner)
    inline constexpr float kTargetHz[kBands] = { 50.0f, 140.0f, 250.0f, 450.0f, 800.0f, 1400.0f, 2500.0f, 4500.0f, 8000.0f, 16000.0f };
    inline const char* const kFollowNames[] = { "Whole sound", "Each band" };
    inline const char* const kProcessNames[] = { "Both", "Mid", "Side" };

#define AEO_CALM(B, F) sk::cont ("calm" #B, "Calm " F " Hz", -18.0f, 18.0f, 0.1f, 0.0f, 1, "dB")
#define AEO_GALE(B, F) sk::cont ("gale" #B, "Gale " F " Hz", -18.0f, 18.0f, 0.1f, 0.0f, 1, "dB")

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        AEO_CALM (0, "80"), AEO_CALM (1, "140"), AEO_CALM (2, "250"), AEO_CALM (3, "450"), AEO_CALM (4, "800"),
        AEO_CALM (5, "1.4k"), AEO_CALM (6, "2.5k"), AEO_CALM (7, "4.5k"), AEO_CALM (8, "8k"), AEO_CALM (9, "12k"),
        AEO_GALE (0, "80"), AEO_GALE (1, "140"), AEO_GALE (2, "250"), AEO_GALE (3, "450"), AEO_GALE (4, "800"),
        AEO_GALE (5, "1.4k"), AEO_GALE (6, "2.5k"), AEO_GALE (7, "4.5k"), AEO_GALE (8, "8k"), AEO_GALE (9, "12k"),
        sk::cont   ("calmAt",  "Calm Level",  -80.0f, -30.0f, 0.5f, -50.0f, 1, "dB"),
        sk::cont   ("galeAt",  "Gale Level",  -40.0f, 0.0f, 0.5f, -15.0f, 1, "dB"),
        sk::choice ("follow",  "Follow",      kFollowNames, flWhole),
        sk::cont   ("gust",    "Gust",        10.0f, 4000.0f, 1.0f, 300.0f, 0, "ms", 300.0f),
        sk::cont   ("width",   "Width",       50.0f, 200.0f, 1.0f, 100.0f, 0, "%", 100.0f),
        sk::cont   ("tilt",    "Tilt",        -6.0f, 6.0f, 0.1f, 0.0f, 1, "dB/oct"),
        sk::choice ("process", "Process",     kProcessNames, prBoth),
        sk::cont   ("mix",     "Mix",         0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::toggle ("match",   "Match Level", false),
        sk::cont   ("output",  "Output",      -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::cont   ("ceiling", "Ceiling",     -12.0f, 0.0f, 0.1f, -1.0f, 1, "dB"),
    };
#undef AEO_CALM
#undef AEO_GALE

    using Vals = std::vector<std::pair<int, float>>;
    inline void calm (Vals& v, int band, float db) { v.push_back ({ calmParam (band), db }); }
    inline void gale (Vals& v, int band, float db) { v.push_back ({ galeParam (band), db }); }

    inline std::vector<sk::Preset> makePresets()
    {
        std::vector<sk::Preset> ps;
        auto add = [&] (const char* name, auto build) { Vals v; build (v); ps.push_back ({ name, v }); };
        add ("Aeolus", [] (Vals&) {});
        add ("Loudness Contour", [] (Vals& v) { calm (v, 0, 5); calm (v, 1, 3); calm (v, 8, 2); calm (v, 9, 4); });
        add ("Open When Loud", [] (Vals& v) { calm (v, 8, -2); calm (v, 9, -3); gale (v, 7, 2); gale (v, 8, 3); gale (v, 9, 4); });
        add ("Tame the Shout", [] (Vals& v) { gale (v, 6, -3); gale (v, 7, -4); gale (v, 8, -2); });
        add ("Warm When Soft", [] (Vals& v) { calm (v, 1, 3); calm (v, 2, 3); calm (v, 7, -2); calm (v, 8, -3); });
        add ("Bass Opens Up", [] (Vals& v) { calm (v, 0, -3); calm (v, 1, -2); gale (v, 0, 3); gale (v, 1, 2); });
        add ("Vocal Rider", [] (Vals& v) { calm (v, 6, 2); calm (v, 7, 2); gale (v, 2, -2); gale (v, 6, -2); });
        add ("Drum Bus Breathes", [] (Vals& v) { calm (v, 0, 2); calm (v, 8, 3); gale (v, 3, -2); gale (v, 4, -2); gale (v, 9, 2); });
        add ("Telephone When Quiet", [] (Vals& v) { calm (v, 0, -9); calm (v, 1, -6); calm (v, 2, -2); calm (v, 7, -2); calm (v, 8, -8); calm (v, 9, -10); });
        add ("Mix Bus Gentle", [] (Vals& v) { calm (v, 0, 2); calm (v, 9, 2); gale (v, 3, -1); gale (v, 4, -1); });
        add ("Mid Scoop on Peaks", [] (Vals& v) { gale (v, 3, -3); gale (v, 4, -3); gale (v, 5, -2); });
        add ("Air on Whisper", [] (Vals& v) { calm (v, 8, 4); calm (v, 9, 6); });
        add ("Dark Quiet Bright Loud", [] (Vals& v) { calm (v, 7, -3); calm (v, 8, -5); calm (v, 9, -7); gale (v, 7, 2); gale (v, 8, 3); gale (v, 9, 4); });
        add ("Thin When Loud", [] (Vals& v) { gale (v, 0, -4); gale (v, 1, -3); });
        add ("Dialogue Presence", [] (Vals& v) { calm (v, 5, 2); calm (v, 6, 3); gale (v, 6, 1); });
        add ("Smooth Peaks", [] (Vals& v) { gale (v, 6, -3); gale (v, 7, -3); v.push_back ({ pGust, 60.0f }); });
        add ("Loud Gets Boom", [] (Vals& v) { calm (v, 9, 4); gale (v, 0, 4); gale (v, 1, 3); gale (v, 9, -3); });
        add ("Side Opens Up", [] (Vals& v) { calm (v, 7, 2); gale (v, 7, 4); gale (v, 8, 4); v.push_back ({ pProcess, (float) prSide }); });
        return ps;
    }

    inline const std::vector<sk::Preset>& presets() { static const std::vector<sk::Preset> p = makePresets(); return p; }

    inline const char* help (int p)
    {
        if (p < kBands * 2)
        {
            static thread_local std::string s;
            const bool isGale = p >= kBands;
            const std::string hz = kBandNames[p % kBands];
            s = std::string ("The gain at ") + hz + " Hz when the sound is " + (isGale ? "loud (at or above Gale Level)" : "quiet (at or below Calm Level)") + ". In between, the curve morphs from Calm to Gale with how loud the sound is. The response at the band's centre is this gain to a fraction of a dB (the two end bands are shelves).";
            return s.c_str();
        }
        switch (p)
        {
            case pCalmAt: return "The level (dBFS RMS) at and below which the Calm curve is fully in.";
            case pGaleAt: return "The level at and above which the Gale curve is fully in. Between Calm Level and Gale Level the curve morphs smoothly.";
            case pFollow: return "Whole sound: one loudness decides the morph for every band. Each band: every band follows its own level, so a loud bass can leave the highs on their Calm curve.";
            case pGust: return "How fast the curve follows the level: short is a dynamic EQ, long is a slow tilt that follows the passage.";
            case pWidth: return "How wide each bell is. 100 % is about an octave and a half.";
            case pTilt: return "A tilt added to both curves, in dB per octave around 1 kHz.";
            case pProcess: return "Both channels, or only the middle or only the sides (the loudness is always taken from the whole sound).";
            case pMix: return "Parallel mix: 100 % is the shaped sound, lower brings in the original.";
            case pMatch: return "Keeps the output as loud as the input, so you judge the shape and not the loudness.";
            case pOutput: return "Output level.";
            case pCeiling: return "Maximum output level (look-ahead limiter).";
            default: return "";
        }
    }
}
