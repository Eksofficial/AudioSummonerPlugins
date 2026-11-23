#pragma once

// Temper 2.0 parameter table and presets: a spectral splitter (after Bitwig's Spectral Suite: Transient, Freq, Loud and Harmonic Split).
// One of four modes splits the sound into 2, 4, 3 or 3 streams that add back to the input; each stream has a Gain, a Pan, Mute and Solo.

#include "SkParams.h"
#include <vector>

namespace tpr
{
    constexpr int kStreams = 4, kStreamFields = 4;
    enum Mode { mTransient = 0, mFreq, mLoud, mHarmonic, kNumModes };
    enum Field { fGain = 0, fPan, fMute, fSolo };
    enum Group { gEvery2 = 0, gEvery3, gFundamental };
    enum ExportMode { exCurrent = 0, exAll };

    enum ParamIndex
    {
        pMode, pQuality,
        pTrTilt, pTrDecay, pTrSmooth,                                       // Transient Split
        pFqSplits, pFqNudge, pFqSpin,                                       // Freq Split
        pLdLoud, pLdQuiet, pLdRise, pLdFall, pLdTilt, pLdRel,               // Loud Split
        pHaLow, pHaHigh, pHaGroups, pHaSens, pHaTilt, pHaThresh,            // Harmonic Split
        pStream0,                                                           // 4 streams x (Gain, Pan, Mute, Solo)
        pMix = pStream0 + kStreams * kStreamFields, pOutput, pExport,
        kNumParams
    };
    inline constexpr int streamParam (int s, int field) { return pStream0 + s * kStreamFields + field; }

    inline const char* const kModeNames[kNumModes] = { "Transient", "Freq", "Loud", "Harmonic" };
    inline const char* const kQualityNames[3] = { "Fast", "Normal", "Fine" };
    inline const char* const kGroupNames[3] = { "Every 2nd", "Every 3rd", "Fundamental" };
    inline const char* const kExportNames[2] = { "This mode", "All four modes" };
    inline const int kStreamCount[kNumModes] = { 2, 4, 3, 3 };
    inline const char* const kStreamNames[kNumModes][kStreams] =
    {
        { "Transients", "Tones", "", "" },
        { "One", "Two", "Three", "Four" },
        { "Loud", "Mid", "Quiet", "" },
        { "Odds", "Evens", "Nons", "" },
    };

#define TPR_STREAM(N, I) \
        sk::cont   ("s" #I "Gain", N " Gain", -60.0f, 12.0f, 0.1f, 0.0f, 1, "dB", -6.0f), \
        sk::cont   ("s" #I "Pan",  N " Pan", -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"), \
        sk::toggle ("s" #I "Mute", N " Mute", false), \
        sk::toggle ("s" #I "Solo", N " Solo", false)

    inline const sk::ParamInfo kParams[kNumParams] =
    {
        sk::choice ("mode",     "Mode",          kModeNames, 0),
        sk::choice ("quality",  "Quality",       kQualityNames, 1),
        sk::cont   ("trTilt",   "Transient Tilt",   -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("trDecay",  "Transient Decay",  5.0f, 500.0f, 1.0f, 120.0f, 0, "ms", 100.0f),
        sk::cont   ("trSmooth", "Transient Smoothing", 0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
        sk::cont   ("fqSplits", "Splits",           1.0f, 40.0f, 0.01f, 11.3f, 2, "", 10.0f),
        sk::cont   ("fqNudge",  "Nudge",            -100.0f, 100.0f, 1.0f, 0.0f, 0, "%"),
        sk::cont   ("fqSpin",   "Spin",             -100.0f, 100.0f, 1.0f, 12.0f, 0, "%"),
        sk::cont   ("ldLoud",   "Loud Level",       -90.0f, 0.0f, 0.1f, -36.0f, 1, "dB"),
        sk::cont   ("ldQuiet",  "Quiet Level",      -110.0f, -10.0f, 0.1f, -68.0f, 1, "dB"),
        sk::cont   ("ldRise",   "Rise",             1.0f, 500.0f, 1.0f, 10.0f, 0, "ms", 50.0f),
        sk::cont   ("ldFall",   "Fall",             10.0f, 8000.0f, 1.0f, 400.0f, 0, "ms", 400.0f),
        sk::cont   ("ldTilt",   "Loud Tilt",        -12.0f, 12.0f, 0.1f, 0.0f, 1, "dB/oct"),
        sk::toggle ("ldRel",    "Relative Loudness", false),
        sk::cont   ("haLow",    "Low",              30.0f, 400.0f, 0.1f, 45.6f, 1, "Hz", 100.0f),
        sk::cont   ("haHigh",   "High",             100.0f, 2000.0f, 1.0f, 289.0f, 0, "Hz", 400.0f),
        sk::choice ("haGroups", "Harmonics",        kGroupNames, 0),
        sk::cont   ("haSens",   "Sensitivity",      0.0f, 100.0f, 1.0f, 50.0f, 0, "%"),
        sk::cont   ("haTilt",   "Harmonic Tilt",    -12.0f, 12.0f, 0.1f, 0.0f, 1, "dB/oct"),
        sk::cont   ("haThresh", "Threshold",        -110.0f, -20.0f, 0.1f, -70.0f, 1, "dB"),
        TPR_STREAM ("Stream 1", 0),
        TPR_STREAM ("Stream 2", 1),
        TPR_STREAM ("Stream 3", 2),
        TPR_STREAM ("Stream 4", 3),
        sk::cont   ("mix",      "Mix",              0.0f, 100.0f, 1.0f, 100.0f, 0, "%"),
        sk::cont   ("output",   "Output",           -24.0f, 12.0f, 0.1f, 0.0f, 1, "dB"),
        sk::choice ("export",   "Export",           kExportNames, 0),
    };
#undef TPR_STREAM

    inline const std::vector<sk::Preset>& presets()
    {
        using V = std::vector<std::pair<int, float>>;
        static const std::vector<sk::Preset> p = []
        {
            std::vector<sk::Preset> ps;
            auto add = [&] (const char* name, V v) { ps.push_back ({ name, v }); };
            auto g = [] (int s, float db) { return std::make_pair (streamParam (s, fGain), db); };
            auto mute = [] (int s) { return std::make_pair (streamParam (s, fMute), 1.0f); };
            auto solo = [] (int s) { return std::make_pair (streamParam (s, fSolo), 1.0f); };
            add ("Temper", {});
            add ("Hits Only",        { { pMode, mTransient }, solo (0) });
            add ("Tones Only",       { { pMode, mTransient }, solo (1) });
            add ("Punch Up",         { { pMode, mTransient }, g (0, 6.0f), g (1, -2.0f), { pTrTilt, 20 } });
            add ("Soften the Hits",  { { pMode, mTransient }, g (0, -9.0f), { pTrSmooth, 60 } });
            add ("Long Transients",  { { pMode, mTransient }, { pTrDecay, 320 }, { pTrTilt, 30 }, g (0, 3.0f) });
            add ("Spectral Spread",  { { pMode, mFreq }, { streamParam (0, fPan), -80 }, { streamParam (1, fPan), -30 }, { streamParam (2, fPan), 30 }, { streamParam (3, fPan), 80 } });
            add ("Comb Whirl",       { { pMode, mFreq }, { pFqSplits, 24 }, { pFqSpin, 45 }, mute (1), mute (3) });
            add ("Two Halves",       { { pMode, mFreq }, { pFqSplits, 3 }, g (0, 3.0f), g (2, -6.0f) });
            add ("Lift the Quiet",   { { pMode, mLoud }, g (2, 12.0f) });
            add ("Tame the Loud",    { { pMode, mLoud }, g (0, -9.0f) });
            add ("Gate the Quiet",   { { pMode, mLoud }, mute (2), { pLdQuiet, -60 } });
            add ("Only the Mids",    { { pMode, mLoud }, solo (1) });
            add ("Even Harmonics",   { { pMode, mHarmonic }, solo (1) });
            add ("Odd Harmonics",    { { pMode, mHarmonic }, solo (0) });
            add ("Noise Only",       { { pMode, mHarmonic }, solo (2) });
            add ("Fundamental Alone", { { pMode, mHarmonic }, { pHaGroups, gFundamental }, solo (0) });
            add ("Hollow Tone",      { { pMode, mHarmonic }, g (1, -12.0f), g (2, -3.0f) });
            return ps;
        }();
        return p;
    }

    inline const char* help (int i)
    {
        switch (i)
        {
            case pMode:     return "How the sound is taken apart. Transient: hits against tones. Freq: the spectrum dealt out to four streams, like a bank of filters. Loud: the loud, middle and quiet parts of the spectrum. Harmonic: the odd harmonics, the even harmonics and everything that is not a harmonic. The streams always add back to the input.";
            case pQuality:  return "How finely the spectrum is cut: Fast is 21 ms of delay, Normal 43 ms, Fine 85 ms (finer sounds cleaner on low, steady notes). The delay is reported to the host.";
            case pTrTilt:   return "Transient Split: tips the balance. Up calls more of the sound a hit, down leaves more as tone.";
            case pTrDecay:  return "Transient Split: how long a hit stays a hit before its sound counts as tone.";
            case pTrSmooth: return "Transient Split: smooths the split over frequency and time, so the sound does not flicker between the two streams.";
            case pFqSplits: return "Freq Split: how many times the four streams are dealt out across the spectrum (low to high). More makes finer combs.";
            case pFqNudge:  return "Freq Split: slides the pattern up or down the spectrum.";
            case pFqSpin:   return "Freq Split: how fast the pattern turns by itself (it slides through the spectrum). 0 holds it still.";
            case pLdLoud:   return "Loud Split: above this level (per frequency) a part of the sound is Loud.";
            case pLdQuiet:  return "Loud Split: below this level a part of the sound is Quiet. In between is Mid.";
            case pLdRise:   return "Loud Split: how fast a frequency counts as louder when its sound swells.";
            case pLdFall:   return "Loud Split: how long a frequency stays loud after its sound stops.";
            case pLdTilt:   return "Loud Split: tips the judgement toward the highs (up) or the lows (down), in dB per octave around 1 kHz: highs are usually quieter than they seem.";
            case pLdRel:    return "Loud Split: judge each frequency against the loudest one now, instead of against absolute levels.";
            case pHaLow:    return "Harmonic Split: the lowest note it looks for.";
            case pHaHigh:   return "Harmonic Split: the highest note it looks for.";
            case pHaGroups: return "Harmonic Split: how the harmonics are dealt into the first two streams: Every 2nd (odds and evens), Every 3rd (the 1st, 4th, 7th ... against the rest) or the fundamental against all its overtones.";
            case pHaSens:   return "Harmonic Split: how wide a harmonic is taken to be. Higher catches a wavering or vibrato note, lower is exact.";
            case pHaTilt:   return "Harmonic Split: tips the threshold toward the highs (up) or the lows (down), in dB per octave around 1 kHz.";
            case pHaThresh: return "Harmonic Split: parts quieter than this are never taken for a harmonic (they go to the non-harmonic stream).";
            case pMix:      return "The split sound against the sound as it came in (time aligned). With every stream at 0 dB the two are the same.";
            case pOutput:   return "Output level.";
            case pExport:   return "What the drag chip gives you: the streams of the mode you are in, or the streams of all four modes, each stream as its own file.";
            default:
                if (i >= pStream0 && i < pMix)
                {
                    switch ((i - pStream0) % kStreamFields)
                    {
                        case fGain: return "The level of this stream. At the bottom it is off.";
                        case fPan:  return "Moves this stream to the left (negative) or right (positive).";
                        case fMute: return "Takes this stream out of the sound.";
                        default:    return "Plays only the streams that are soloed (several can be).";
                    }
                }
                return "";
        }
    }
}
