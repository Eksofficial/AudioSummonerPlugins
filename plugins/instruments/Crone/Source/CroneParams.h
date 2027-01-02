#pragma once

// Crone's controls, presets and help. Plain C++.

#include "SkParams.h"
#include "SkSteps.h"
#include <string>
#include <vector>
#include "CroneThicket.h"

namespace crone
{
    enum Param
    {
        pWave1 = 0, pOctave1, pWave2, pOctave2, pDetune, pTune, pSync, pDrift,
        pMix1, pMix2, pNoise,
        pCutoff, pResonance, pDrive, pEnvAmount, pKeyTrack,
        pAttack, pDecay, pSustain, pRelease, pVca, pRetrigger,
        pLfoShape, pLfoRate, pLfoPitch, pLfoCutoff, pLfoWidth,
        pGlide, pBend, pVolume,
        pArp, pLatch, pArpMode, pArpOctaves, pArpRate, pArpGate, pHostTempo, pTempo,
        pWord,                                  // sixteen in a row: the word's letters
        pWordLast = pWord + 15,
        pHighPass, pAttenuator,
        pCable,                                 // twelve in a row, one an input jack: 0 = none, else the output + 1
        pCableLast = pCable + 11,
        pSpring, pSpringLength, pLfoSync, pVelFilter, pVelVolume,
        pMachine,                               // which of the two machines is on; from here on the controls are Thicket's
        tRun, tPitch, tModPitch, tWave, tModWave, tOsc, tMod, tRing, tNoise, tFm,
        tFold, tBias, tCutoff, tResonance, tBand, tOrder, tBlend,
        tDecayA, tDecayB, tEnvFm, tEnvPitch, tEnvCutoff, tEnvFold,
        tRangeA, tRangeB, tLengthA, tLengthB, tCorrupt, tScale, tRate, tVolume,
        tBitsA, tBitsB,
        tStepA, tStepALast = tStepA + 7,
        tStepB, tStepBLast = tStepB + 7,
        tCable, tCableLast = tCable + 12,
        kNumParams
    };

    inline const char* const kWaveNames[] = { "Triangle", "Saw", "Square", "Pulse" };
    inline const char* const kOctaveNames[] = { "32'", "16'", "8'", "4'", "2'" };
    inline const char* const kTrackNames[] = { "Off", "Half", "Full" };
    inline const char* const kVcaNames[] = { "Envelope", "Keys", "Drone" };
    inline const char* const kLfoNames[] = { "Sine", "Saw", "Ramp", "Square" };
    inline const char* const kArpModeNames[] = { "Up", "Down", "Up/Down", "Played", "Random" };
    inline const char* const kArpOctaveNames[] = { "1", "2", "3" };
    inline const char* const kArpRateNames[] = { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" };

    inline sk::ParamInfo hidden (sk::ParamInfo p) { p.automatable = false; return p; }
    #define CRONE_CABLE(n) hidden (sk::cont ("cable" n, "Cable " n, 0, 13, 1, 0, 0, ""))
    inline const char* const kOutNames[] = { "Osc I", "Osc II", "Noise", "Mixer", "Filter", "High-pass", "Envelope", "LFO",
                                             "Keys", "Gate", "Velocity", "Wheel", "Atten" };
    inline const char* const kInNames[] = { "Pitch I", "Pitch II", "Width", "Mix in", "Filter in", "Cutoff", "HP in", "Amp in",
                                            "Amp level", "Env gate", "LFO rate", "Atten in" };
    #define CRONE_LETTER(n) hidden (sk::cont ("word" n, "Word letter " n, 0, 27, 1, 0, 0, ""))

    inline const char* const kLfoSyncNames[] = { "Free", "4 bars", "2 bars", "1 bar", "1/2", "1/4", "1/8", "1/8T", "1/16", "1/16T" };
    inline constexpr double kLfoBeats[] = { 0.0, 16.0, 8.0, 4.0, 2.0, 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0 };

    inline const char* const kMachineNames[] = { "Hearth", "Thicket" };
    inline const char* const kThicketWaves[] = { "Sine", "Triangle", "Square" };
    inline const char* const kOrderNames[] = { "Fold > filter", "Side by side", "Filter > fold" };
    inline const char* const kScaleNames[] = { "Free", "Chromatic", "Major", "Minor", "Pentatonic", "Phrygian", "Whole tone" };
    inline const char* const kThicketRateNames[] = { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" };
    inline const char* const kThicketOuts[] = { "Osc", "Mod", "Ring", "Noise", "Filter", "Folder", "Env A", "Env B", "Seq A", "Seq B", "Trig A", "Trig B" };
    inline const char* const kThicketIns[] = { "Pitch", "Mod pitch", "FM", "Noise in", "Filter in", "Cutoff", "Fold", "Bias", "Blend", "Amp",
                                               "Strike A", "Strike B", "Corrupt" };
    #define CRONE_STEP(s, n, v) hidden (sk::cont ("step" s n, "Step " s " " n, 0, 100, 1, v, 0, "%"))
    #define CRONE_TCABLE(n) hidden (sk::cont ("tcable" n, "Thicket cable " n, 0, 12, 1, 0, 0, ""))

    inline constexpr float kStepsPerBeat[] = { 1.0f, 2.0f, 3.0f, 4.0f, 6.0f, 8.0f };

    inline const sk::ParamInfo kParams[kNumParams] = {
        sk::choice ("wave1", "Osc I wave", kWaveNames, 1),
        sk::choice ("octave1", "Osc I octave", kOctaveNames, 1),
        sk::choice ("wave2", "Osc II wave", kWaveNames, 1),
        sk::choice ("octave2", "Osc II octave", kOctaveNames, 1),
        sk::cont ("detune", "Detune", -7.0f, 7.0f, 0.01f, 0.08f, 2, "st"),
        sk::cont ("tune", "Tune", -12.0f, 12.0f, 0.01f, 0.0f, 2, "st"),
        sk::toggle ("sync", "Sync", false),
        sk::cont ("drift", "Drift", 0, 100, 1, 25, 0, "%"),
        sk::cont ("mix1", "Osc I", 0, 100, 1, 80, 0, "%"),
        sk::cont ("mix2", "Osc II", 0, 100, 1, 70, 0, "%"),
        sk::cont ("noise", "Noise", 0, 100, 1, 0, 0, "%"),
        sk::cont ("cutoff", "Cutoff", 20, 20000, 1, 900, 0, "Hz", 640.0f),
        sk::cont ("resonance", "Resonance", 0, 100, 1, 25, 0, "%"),
        sk::cont ("drive", "Drive", 0, 100, 1, 35, 0, "%"),
        sk::cont ("envamount", "Env amount", -100, 100, 1, 35, 0, "%"),
        sk::choice ("keytrack", "Key tracking", kTrackNames, 1),
        sk::cont ("attack", "Attack", 1, 8000, 1, 5, 0, "ms", 300.0f),
        sk::cont ("decay", "Decay", 1, 8000, 1, 350, 0, "ms", 500.0f),
        sk::cont ("sustain", "Sustain", 0, 100, 1, 60, 0, "%"),
        sk::cont ("release", "Release", 1, 8000, 1, 250, 0, "ms", 500.0f),
        sk::choice ("vca", "Amp", kVcaNames, 0),
        sk::toggle ("retrigger", "Retrigger", false),
        sk::choice ("lfoshape", "LFO shape", kLfoNames, 0),
        sk::cont ("lforate", "LFO rate", 0.05f, 300.0f, 0.01f, 4.0f, 2, "Hz", 5.0f),
        sk::cont ("lfopitch", "LFO to pitch", 0, 100, 1, 0, 0, "%"),
        sk::cont ("lfocutoff", "LFO to filter", 0, 100, 1, 0, 0, "%"),
        sk::cont ("lfowidth", "LFO to width", 0, 100, 1, 0, 0, "%"),
        sk::cont ("glide", "Glide", 0, 2000, 1, 0, 0, "ms", 250.0f),
        sk::cont ("bend", "Bend range", 0, 24, 1, 2, 0, "st"),
        sk::cont ("volume", "Volume", 0, 100, 1, 75, 0, "%"),
        sk::toggle ("arp", "Arpeggiator", false),
        sk::toggle ("latch", "Latch", false),
        sk::choice ("arpmode", "Arp order", kArpModeNames, 0),
        sk::choice ("arpoctaves", "Arp octaves", kArpOctaveNames, 0),
        sk::choice ("arprate", "Arp step", kArpRateNames, 3),
        sk::cont ("arpgate", "Arp gate", 5, 97, 1, 60, 0, "%"),
        sk::toggle ("hosttempo", "Host tempo", true),
        sk::cont ("tempo", "Tempo", 40, 240, 1, 120, 0, "bpm"),
        CRONE_LETTER ("1"),  CRONE_LETTER ("2"),  CRONE_LETTER ("3"),  CRONE_LETTER ("4"),
        CRONE_LETTER ("5"),  CRONE_LETTER ("6"),  CRONE_LETTER ("7"),  CRONE_LETTER ("8"),
        CRONE_LETTER ("9"),  CRONE_LETTER ("10"), CRONE_LETTER ("11"), CRONE_LETTER ("12"),
        CRONE_LETTER ("13"), CRONE_LETTER ("14"), CRONE_LETTER ("15"), CRONE_LETTER ("16"),
        sk::cont ("highpass", "High-pass", 20, 2000, 1, 120, 0, "Hz", 250.0f),
        sk::cont ("attenuator", "Attenuator", -5.0f, 5.0f, 0.01f, 1.0f, 2, ""),
        CRONE_CABLE ("1"), CRONE_CABLE ("2"), CRONE_CABLE ("3"), CRONE_CABLE ("4"),  CRONE_CABLE ("5"),  CRONE_CABLE ("6"),
        CRONE_CABLE ("7"), CRONE_CABLE ("8"), CRONE_CABLE ("9"), CRONE_CABLE ("10"), CRONE_CABLE ("11"), CRONE_CABLE ("12"),
        sk::cont ("spring", "Spring", 0, 100, 1, 0, 0, "%"),
        sk::cont ("springlength", "Spring length", 0, 100, 1, 50, 0, "%"),
        sk::choice ("lfosync", "LFO sync", kLfoSyncNames, 0),
        sk::cont ("velfilter", "Velocity to filter", 0, 100, 1, 0, 0, "%"),
        sk::cont ("velvolume", "Velocity to volume", 0, 100, 1, 0, 0, "%"),
        sk::choice ("machine", "Machine", kMachineNames, 0),
        sk::toggle ("trun", "Run", false),
        sk::cont ("tpitch", "Pitch", 24, 84, 1, 45, 0, ""),
        sk::cont ("tmodpitch", "Mod pitch", 12, 108, 1, 57, 0, ""),
        sk::choice ("twave", "Wave", kThicketWaves, 0),
        sk::choice ("tmodwave", "Mod wave", kThicketWaves, 0),
        sk::cont ("tosc", "Osc", 0, 100, 1, 80, 0, "%"),
        sk::cont ("tmod", "Mod", 0, 100, 1, 0, 0, "%"),
        sk::cont ("tring", "Ring", 0, 100, 1, 0, 0, "%"),
        sk::cont ("tnoise", "Noise", 0, 100, 1, 0, 0, "%"),
        sk::cont ("tfm", "FM", 0, 100, 1, 12, 0, "%"),
        sk::cont ("tfold", "Fold", 0, 100, 1, 25, 0, "%"),
        sk::cont ("tbias", "Bias", -100, 100, 1, 0, 0, "%"),
        sk::cont ("tcutoff", "Cutoff", 20, 20000, 1, 1800, 0, "Hz", 640.0f),
        sk::cont ("tresonance", "Resonance", 0, 100, 1, 30, 0, "%"),
        sk::cont ("tband", "Low to band", 0, 100, 1, 0, 0, "%"),
        sk::choice ("torder", "Order", kOrderNames, 0),
        sk::cont ("tblend", "Blend", 0, 100, 1, 30, 0, "%"),
        sk::cont ("tdecaya", "Decay A", 5, 4000, 1, 260, 0, "ms", 300.0f),
        sk::cont ("tdecayb", "Decay B", 5, 4000, 1, 180, 0, "ms", 300.0f),
        sk::cont ("tenvfm", "Env to FM", 0, 100, 1, 25, 0, "%"),
        sk::cont ("tenvpitch", "Env to pitch", -100, 100, 1, 0, 0, "%"),
        sk::cont ("tenvcutoff", "Env to cutoff", -100, 100, 1, 35, 0, "%"),
        sk::cont ("tenvfold", "Env to fold", 0, 100, 1, 0, 0, "%"),
        sk::cont ("trangea", "Range A", 0, 48, 1, 12, 0, "st"),
        sk::cont ("trangeb", "Range B", 0, 48, 1, 19, 0, "st"),
        sk::cont ("tlengtha", "Length A", 1, 8, 1, 8, 0, ""),
        sk::cont ("tlengthb", "Length B", 1, 8, 1, 6, 0, ""),
        sk::cont ("tcorrupt", "Corrupt", 0, 100, 1, 0, 0, "%"),
        sk::choice ("tscale", "Scale", kScaleNames, 3),
        sk::choice ("trate", "Step", kThicketRateNames, 3),
        sk::cont ("tvolume", "Volume", 0, 100, 1, 65, 0, "%"),
        hidden (sk::cont ("tbitsa", "Steps A on", 0, 255, 1, 221, 0, "")),
        hidden (sk::cont ("tbitsb", "Steps B on", 0, 255, 1, 41, 0, "")),
        CRONE_STEP ("A", "1", 0), CRONE_STEP ("A", "2", 25), CRONE_STEP ("A", "3", 0), CRONE_STEP ("A", "4", 100),
        CRONE_STEP ("A", "5", 0), CRONE_STEP ("A", "6", 60), CRONE_STEP ("A", "7", 25), CRONE_STEP ("A", "8", 85),
        CRONE_STEP ("B", "1", 0), CRONE_STEP ("B", "2", 40), CRONE_STEP ("B", "3", 60), CRONE_STEP ("B", "4", 100),
        CRONE_STEP ("B", "5", 20), CRONE_STEP ("B", "6", 75), CRONE_STEP ("B", "7", 0), CRONE_STEP ("B", "8", 50),
        CRONE_TCABLE ("1"), CRONE_TCABLE ("2"), CRONE_TCABLE ("3"), CRONE_TCABLE ("4"), CRONE_TCABLE ("5"), CRONE_TCABLE ("6"), CRONE_TCABLE ("7"),
        CRONE_TCABLE ("8"), CRONE_TCABLE ("9"), CRONE_TCABLE ("10"), CRONE_TCABLE ("11"), CRONE_TCABLE ("12"), CRONE_TCABLE ("13"),
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> list {
            { "Init", {} },
            { "Hearth Bass", { {pOctave1,0}, {pOctave2,0}, {pMix2,80}, {pCutoff,180}, {pResonance,30}, {pDrive,55}, {pEnvAmount,45},
                               {pAttack,2}, {pDecay,220}, {pSustain,15}, {pRelease,100}, {pRetrigger,1}, {pVolume,100} } },
            { "Deep Well", { {pOctave1,0}, {pWave2,2}, {pOctave2,0}, {pDetune,0}, {pMix1,60}, {pMix2,70}, {pCutoff,140}, {pResonance,15},
                             {pDrive,45}, {pEnvAmount,30}, {pDecay,600}, {pSustain,50}, {pGlide,60}, {pVolume,70} } },
            { "Kettle Lead", { {pSync,1}, {pMix1,0}, {pMix2,90}, {pDetune,7}, {pCutoff,3200}, {pEnvAmount,20}, {pGlide,80},
                               {pDecay,900}, {pSustain,60}, {pRetrigger,1}, {pLfoPitch,8}, {pLfoRate,5.5f}, {pVolume,96} } },
            { "Old Lace Pad", { {pWave1,2}, {pWave2,2}, {pDetune,0.12f}, {pMix1,60}, {pMix2,60}, {pLfoRate,0.45f}, {pLfoWidth,75},
                                {pEnvAmount,20}, {pAttack,900}, {pDecay,2000}, {pSustain,70}, {pRelease,1400}, {pDrift,60}, {pVolume,66} } },
            { "Thimble Pluck", { {pWave1,0}, {pWave2,3}, {pOctave2,2}, {pMix1,90}, {pMix2,35}, {pCutoff,250}, {pResonance,55},
                                 {pEnvAmount,60}, {pKeyTrack,2}, {pAttack,1}, {pDecay,300}, {pSustain,0}, {pRelease,300}, {pRetrigger,1}, {pVolume,100} } },
            { "Singing Stone", { {pMix1,0}, {pMix2,0}, {pResonance,100}, {pCutoff,262}, {pKeyTrack,2}, {pEnvAmount,0}, {pGlide,150},
                                 {pAttack,50}, {pDecay,1000}, {pSustain,80}, {pRelease,800}, {pLfoPitch,0}, {pLfoCutoff,9}, {pLfoRate,5}, {pVolume,81} } },
            { "Spinning Wheel", { {pArp,1}, {pLatch,1}, {pArpMode,2}, {pArpOctaves,1}, {pArpGate,55}, {pWave2,2}, {pDetune,0.1f}, {pMix1,75}, {pMix2,60},
                                  {pCutoff,450}, {pResonance,60}, {pDrive,40}, {pEnvAmount,50}, {pAttack,2}, {pDecay,180}, {pSustain,10}, {pRelease,150}, {pVolume,93} } },
            { "Knitting", { {pArp,1}, {pLatch,1}, {pArpMode,0}, {pArpRate,1}, {pArpGate,35}, {pOctave1,0}, {pOctave2,0}, {pCutoff,300},
                            {pResonance,35}, {pDrive,60}, {pEnvAmount,40}, {pDecay,160}, {pSustain,0}, {pRetrigger,1}, {pVolume,99} } },
            { "Broom Wind", { {pMix1,0}, {pMix2,0}, {pNoise,70}, {pResonance,75}, {pCutoff,700}, {pKeyTrack,2}, {pEnvAmount,10},
                              {pAttack,600}, {pSustain,100}, {pRelease,1500}, {pLfoRate,0.2f}, {pLfoCutoff,30}, {pVolume,100} } },
            { "Her Name", { {pArp,1}, {pLatch,1}, {pArpRate,1}, {pArpGate,70}, {pWord,3}, {pWord+1,18}, {pWord+2,15}, {pWord+3,14}, {pWord+4,5},
                            {pWord+5,27}, {pCutoff,700}, {pResonance,45}, {pEnvAmount,40}, {pDecay,300}, {pSustain,20}, {pRelease,300}, {pVolume,98} } },
            { "Bent Reed", { {pSync,1}, {pMix1,0}, {pMix2,90}, {pDetune,7}, {pCutoff,5000}, {pResonance,15}, {pEnvAmount,10}, {pGlide,80},
                             {pDecay,900}, {pSustain,25}, {pRetrigger,1}, {pAttenuator,2},
                             {pCable+11,7}, {pCable+1,13}, {pVolume,100} } },                   // envelope -> atten -> pitch II
            { "Moth at the Lamp", { {pMix1,80}, {pMix2,0}, {pOctave2,0}, {pWave2,0}, {pCutoff,600}, {pResonance,65}, {pEnvAmount,20},
                                    {pAttenuator,0.4f}, {pCable+11,2}, {pCable+5,13},       // osc II -> atten -> cutoff
                                    {pHighPass,300}, {pCable+6,4}, {pCable+4,6}, {pVolume,100} } },        // mixer -> high-pass -> filter
            // the spring
            { "Cellar Spring", { {pWave2,2}, {pOctave2,0}, {pMix2,45}, {pCutoff,500}, {pResonance,40}, {pEnvAmount,40}, {pDecay,250}, {pSustain,10},
                                 {pSpring,45}, {pSpringLength,65}, {pVolume,100} } },
            { "Bell Jar", { {pWave1,0}, {pWave2,0}, {pOctave1,2}, {pOctave2,3}, {pDetune,7}, {pMix1,80}, {pMix2,35}, {pCutoff,4000}, {pEnvAmount,0},
                            {pAttack,2}, {pDecay,900}, {pSustain,0}, {pRelease,900}, {pRetrigger,1}, {pSpring,40}, {pSpringLength,75}, {pVolume,100} } },
            { "Fog on the Fen", { {pWave1,0}, {pWave2,1}, {pDetune,0.15f}, {pCutoff,650}, {pAttack,1500}, {pDecay,3000}, {pSustain,80}, {pRelease,2500},
                                  {pLfoCutoff,22}, {pLfoRate,0.12f}, {pDrift,70}, {pSpring,55}, {pSpringLength,85}, {pVolume,59} } },
            // tempo-locked movement
            { "Churn", { {pOctave1,0}, {pOctave2,0}, {pWave2,2}, {pCutoff,220}, {pResonance,55}, {pDrive,55}, {pEnvAmount,0}, {pSustain,100},
                         {pLfoCutoff,55}, {pLfoSync,6}, {pVolume,53} } },
            { "Slow Tide", { {pWave1,2}, {pDetune,0.1f}, {pCutoff,400}, {pResonance,50}, {pAttack,400}, {pSustain,90}, {pRelease,1200},
                             {pLfoCutoff,45}, {pLfoSync,2}, {pSpring,25}, {pVolume,60} } },
            { "Clock Tremor", { {pWave1,3}, {pWave2,3}, {pOctave2,2}, {pMix2,40}, {pCutoff,1800}, {pEnvAmount,0}, {pSustain,100},
                                {pLfoShape,3}, {pLfoPitch,0}, {pLfoCutoff,35}, {pLfoSync,8}, {pSpring,20}, {pVolume,66} } },
            // played with touch
            { "Soft Hands", { {pWave1,0}, {pWave2,1}, {pCutoff,900}, {pResonance,20}, {pDecay,600}, {pSustain,35}, {pRelease,400},
                              {pVelFilter,70}, {pVelVolume,70}, {pSpring,15}, {pVolume,94} } },
            { "Rapped Knuckles", { {pOctave1,0}, {pOctave2,0}, {pCutoff,520}, {pResonance,45}, {pDrive,65}, {pEnvAmount,55}, {pDecay,220}, {pSustain,0},
                                   {pRetrigger,1}, {pVelFilter,60}, {pVelVolume,40}, {pVolume,100} } },
            // leads, basses and odd ones
            { "Wire Whistle", { {pWave1,3}, {pWave2,1}, {pOctave1,2}, {pOctave2,2}, {pDetune,0.2f}, {pCutoff,2600}, {pResonance,40}, {pGlide,120},
                                {pSustain,85}, {pLfoPitch,7}, {pLfoRate,5.2f}, {pSpring,25}, {pVolume,74} } },
            { "Iron Kettle", { {pWave1,2}, {pWave2,2}, {pOctave1,0}, {pOctave2,0}, {pDetune,-5}, {pSync,1}, {pCutoff,900}, {pResonance,35}, {pDrive,85},
                               {pEnvAmount,30}, {pDecay,300}, {pSustain,40}, {pVolume,58} } },
            { "Root Cellar", { {pWave1,0}, {pWave2,0}, {pOctave1,0}, {pOctave2,0}, {pDetune,0}, {pMix1,90}, {pMix2,60}, {pCutoff,260}, {pDrive,40},
                               {pEnvAmount,10}, {pSustain,90}, {pGlide,40}, {pVolume,90} } },
            { "Hornet", { {pWave1,1}, {pWave2,2}, {pDetune,6.8f}, {pCutoff,1500}, {pResonance,70}, {pDrive,70}, {pEnvAmount,15}, {pSustain,80},
                          {pLfoPitch,4}, {pLfoRate,11}, {pAttenuator,0.25f}, {pCable+11,2}, {pCable+5,13}, {pVolume,65} } },
            // patched
            { "Owl Call", { {pMix1,0}, {pMix2,0}, {pResonance,100}, {pCutoff,523}, {pKeyTrack,2}, {pEnvAmount,0}, {pAttack,120}, {pDecay,700},
                            {pSustain,60}, {pRelease,600}, {pGlide,90}, {pSpring,40}, {pAttenuator,0.12f}, {pCable+11,7}, {pCable+5,13}, {pVolume,62} } },
            { "Rain on Slate", { {pMix1,0}, {pNoise,60}, {pMix2,0}, {pCutoff,1800}, {pResonance,85}, {pEnvAmount,25}, {pDecay,60}, {pSustain,0},
                                 {pArp,1}, {pLatch,1}, {pArpMode,4}, {pArpOctaves,2}, {pArpRate,5}, {pArpGate,30}, {pKeyTrack,2}, {pSpring,45}, {pVolume,100} } },
            { "Bramble", { {pWave2,2}, {pMix2,50}, {pCutoff,700}, {pResonance,45}, {pEnvAmount,35}, {pLfoShape,1}, {pLfoRate,2.3f},
                           {pAttenuator,0.6f}, {pCable+11,8}, {pCable+2,13}, {pVolume,88} } },
            // sequences: press Play on the step strip, or play the project
            { "Loom Song", { {pOctave1,0}, {pOctave2,0}, {pWave2,2}, {pCutoff,350}, {pResonance,50}, {pDrive,45}, {pEnvAmount,45},
                             {pDecay,200}, {pSustain,10}, {pRelease,120}, {pSpring,15}, {pVolume,89} } },
            { "Bone Dance", { {pOctave1,0}, {pOctave2,0}, {pCutoff,240}, {pResonance,65}, {pDrive,60}, {pEnvAmount,60}, {pDecay,160}, {pSustain,0},
                              {pVelFilter,60}, {pVolume,100} } },
            { "Lantern Walk", { {pWave1,0}, {pWave2,3}, {pOctave2,2}, {pMix2,30}, {pCutoff,900}, {pEnvAmount,30}, {pDecay,400}, {pSustain,20},
                                {pRelease,500}, {pSpring,40}, {pSpringLength,60}, {pVolume,100} } },
            // ---- Thicket, the second machine ----
            { "Thicket Init", { {pMachine,1}, {tVolume,65} } },
            { "Knock on Oak", { {pMachine,1}, {tPitch,40}, {tFm,0}, {tEnvFm,45}, {tEnvPitch,35}, {tDecayA,140}, {tDecayB,45}, {tFold,15}, {tCutoff,900}, {tRangeA,7}, {tLengthA,8}, {tLengthB,8}, {tBitsA,219}, {tBitsB,255}, {tStepA+0,0}, {tStepA+1,0}, {tStepA+2,40}, {tStepA+3,0}, {tStepA+4,0}, {tStepA+5,0}, {tStepA+6,100}, {tStepA+7,30}, {tStepB+0,0}, {tStepB+1,0}, {tStepB+2,0}, {tStepB+3,0}, {tStepB+4,0}, {tStepB+5,0}, {tStepB+6,0}, {tStepB+7,0}, {tVolume,75} } },
            { "Brass Beetle", { {pMachine,1}, {tPitch,52}, {tModPitch,83}, {tFm,45}, {tRing,50}, {tOsc,40}, {tFold,45}, {tCutoff,4200}, {tDecayA,120}, {tDecayB,90}, {tBlend,60}, {tScale,4}, {tBitsA,247}, {tBitsB,29}, {tStepA+0,0}, {tStepA+1,70}, {tStepA+2,30}, {tStepA+3,100}, {tStepA+4,0}, {tStepA+5,55}, {tStepA+6,85}, {tStepA+7,20}, {tStepB+0,50}, {tStepB+1,0}, {tStepB+2,90}, {tStepB+3,30}, {tStepB+4,70}, {tStepB+5,10}, {tStepB+6,100}, {tStepB+7,40}, {tVolume,94} } },
            { "Marsh Bells", { {pMachine,1}, {tPitch,60}, {tModPitch,79}, {tFm,18}, {tEnvFm,30}, {tDecayA,900}, {tDecayB,600}, {tFold,8}, {tCutoff,6000}, {tEnvCutoff,0}, {tRangeA,19}, {tScale,4}, {tRate,1}, {pSpring,45}, {pSpringLength,70}, {tBitsA,109}, {tBitsB,21}, {tStepA+0,0}, {tStepA+1,40}, {tStepA+2,75}, {tStepA+3,20}, {tStepA+4,100}, {tStepA+5,55}, {tStepA+6,10}, {tStepA+7,65}, {tStepB+0,0}, {tStepB+1,30}, {tStepB+2,0}, {tStepB+3,60}, {tStepB+4,0}, {tStepB+5,90}, {tStepB+6,0}, {tStepB+7,20}, {tVolume,61} } },
            { "Root Drum", { {pMachine,1}, {tPitch,33}, {tEnvPitch,45}, {tDecayA,420}, {tDecayB,60}, {tFm,0}, {tEnvFm,0}, {tFold,20}, {tCutoff,500}, {tEnvCutoff,20}, {tRangeA,0}, {tRate,1}, {tBitsA,85}, {tBitsB,17}, {tStepA+0,0}, {tStepA+1,0}, {tStepA+2,0}, {tStepA+3,0}, {tStepA+4,0}, {tStepA+5,0}, {tStepA+6,0}, {tStepA+7,0}, {tStepB+0,0}, {tStepB+1,0}, {tStepB+2,0}, {tStepB+3,0}, {tStepB+4,0}, {tStepB+5,0}, {tStepB+6,0}, {tStepB+7,0}, {tVolume,78} } },
            { "Dry Seeds", { {pMachine,1}, {tOsc,0}, {tNoise,90}, {tCutoff,3500}, {tResonance,55}, {tBand,100}, {tEnvCutoff,30}, {tDecayA,60}, {tDecayB,40}, {tFold,0}, {tBlend,0}, {tRate,3}, {tBitsA,255}, {tBitsB,73}, {tStepA+0,0}, {tStepA+1,0}, {tStepA+2,0}, {tStepA+3,0}, {tStepA+4,0}, {tStepA+5,0}, {tStepA+6,0}, {tStepA+7,0}, {tStepB+0,0}, {tStepB+1,0}, {tStepB+2,0}, {tStepB+3,0}, {tStepB+4,0}, {tStepB+5,0}, {tStepB+6,0}, {tStepB+7,0}, {tVolume,100} } },
            { "Fold and Fen", { {pMachine,1}, {tPitch,36}, {tWave,0}, {tFold,60}, {tEnvFold,45}, {tBias,25}, {tBlend,80}, {tCutoff,1400}, {tResonance,45}, {tOrder,2}, {tDecayA,380}, {tRangeA,12}, {tScale,5}, {tBitsA,189}, {tBitsB,27}, {tStepA+0,0}, {tStepA+1,0}, {tStepA+2,90}, {tStepA+3,10}, {tStepA+4,0}, {tStepA+5,60}, {tStepA+6,0}, {tStepA+7,100}, {tStepB+0,0}, {tStepB+1,50}, {tStepB+2,0}, {tStepB+3,100}, {tStepB+4,0}, {tStepB+5,25}, {tStepB+6,0}, {tStepB+7,75}, {tVolume,81} } },
            { "Ring the Changes", { {pMachine,1}, {tPitch,57}, {tModPitch,64}, {tOsc,0}, {tRing,100}, {tFm,0}, {tFold,20}, {tCutoff,5000}, {tDecayA,220}, {tRangeA,24}, {tRangeB,24}, {tLengthA,7}, {tLengthB,5}, {tScale,2}, {pSpring,20}, {tBitsA,127}, {tBitsB,31}, {tStepA+0,0}, {tStepA+1,50}, {tStepA+2,25}, {tStepA+3,75}, {tStepA+4,100}, {tStepA+5,40}, {tStepA+6,60}, {tStepA+7,0}, {tStepB+0,100}, {tStepB+1,0}, {tStepB+2,66}, {tStepB+3,33}, {tStepB+4,50}, {tStepB+5,0}, {tStepB+6,0}, {tStepB+7,0}, {tVolume,68} } },
            { "Band of Crickets", { {pMachine,1}, {tPitch,72}, {tModPitch,96}, {tFm,70}, {tEnvFm,0}, {tBand,100}, {tResonance,70}, {tCutoff,2800}, {tDecayA,45}, {tDecayB,30}, {tRate,5}, {tCorrupt,25}, {tRangeA,24}, {tBitsA,173}, {tBitsB,53}, {tStepA+0,20}, {tStepA+1,80}, {tStepA+2,0}, {tStepA+3,100}, {tStepA+4,40}, {tStepA+5,60}, {tStepA+6,10}, {tStepA+7,90}, {tStepB+0,0}, {tStepB+1,30}, {tStepB+2,60}, {tStepB+3,90}, {tStepB+4,15}, {tStepB+5,45}, {tStepB+6,75}, {tStepB+7,100}, {tVolume,100} } },
            { "Slow Rot", { {pMachine,1}, {tPitch,45}, {tFm,10}, {tDecayA,700}, {tCorrupt,30}, {tScale,3}, {tRate,1}, {tLengthA,8}, {tLengthB,3}, {tEnvCutoff,50}, {tCutoff,800}, {tResonance,60}, {pSpring,35}, {tBitsA,255}, {tBitsB,5}, {tStepA+0,0}, {tStepA+1,25}, {tStepA+2,0}, {tStepA+3,50}, {tStepA+4,0}, {tStepA+5,75}, {tStepA+6,25}, {tStepA+7,100}, {tStepB+0,0}, {tStepB+1,60}, {tStepB+2,30}, {tStepB+3,0}, {tStepB+4,0}, {tStepB+5,0}, {tStepB+6,0}, {tStepB+7,0}, {tVolume,56} } },
            { "Overgrown", { {pMachine,1}, {tPitch,40}, {tCorrupt,75}, {tFm,30}, {tRing,25}, {tFold,40}, {tCutoff,2200}, {tDecayA,180}, {tScale,3}, {tOrder,1}, {tBlend,50}, {tBitsA,213}, {tBitsB,37}, {tStepA+0,0}, {tStepA+1,25}, {tStepA+2,50}, {tStepA+3,75}, {tStepA+4,100}, {tStepA+5,75}, {tStepA+6,50}, {tStepA+7,25}, {tStepB+0,50}, {tStepB+1,50}, {tStepB+2,0}, {tStepB+3,100}, {tStepB+4,0}, {tStepB+5,50}, {tStepB+6,100}, {tStepB+7,0}, {tVolume,93} } },
            { "Low Growth", { {pMachine,1}, {tPitch,33}, {tModPitch,45}, {tFm,20}, {tEnvFm,10}, {tCutoff,300}, {tResonance,55}, {tEnvCutoff,60}, {tFold,35}, {tDecayA,300}, {tDecayB,220}, {tRangeA,12}, {tScale,3}, {tBitsA,239}, {tBitsB,145}, {tStepA+0,0}, {tStepA+1,0}, {tStepA+2,25}, {tStepA+3,0}, {tStepA+4,100}, {tStepA+5,0}, {tStepA+6,60}, {tStepA+7,25}, {tStepB+0,0}, {tStepB+1,0}, {tStepB+2,0}, {tStepB+3,0}, {tStepB+4,0}, {tStepB+5,0}, {tStepB+6,0}, {tStepB+7,0}, {tVolume,64} } },
            { "Singing Thorn", { {pMachine,1}, {tOsc,25}, {tResonance,100}, {tCutoff,600}, {tEnvCutoff,45}, {tDecayA,600}, {tDecayB,500}, {tFold,0}, {tBlend,0}, {tRate,1}, {pSpring,40}, {tCable+5,9}, {tBitsA,255}, {tBitsB,255}, {tStepA+0,0}, {tStepA+1,60}, {tStepA+2,30}, {tStepA+3,100}, {tStepA+4,0}, {tStepA+5,45}, {tStepA+6,80}, {tStepA+7,15}, {tStepB+0,0}, {tStepB+1,58}, {tStepB+2,33}, {tStepB+3,75}, {tStepB+4,17}, {tStepB+5,92}, {tStepB+6,42}, {tStepB+7,8}, {tVolume,100} } },
            { "Trigger Moss", { {pMachine,1}, {tPitch,43}, {tFm,15}, {tNoise,20}, {tDecayA,90}, {tDecayB,250}, {tFold,30}, {tEnvPitch,-25}, {tCutoff,1600}, {tCable+3,3}, {tCable+0,8}, {tLengthA,8}, {tLengthB,3}, {tBitsA,255}, {tBitsB,5}, {tStepA+0,0}, {tStepA+1,30}, {tStepA+2,0}, {tStepA+3,70}, {tStepA+4,0}, {tStepA+5,50}, {tStepA+6,0}, {tStepA+7,100}, {tStepB+0,100}, {tStepB+1,0}, {tStepB+2,40}, {tStepB+3,0}, {tStepB+4,0}, {tStepB+5,0}, {tStepB+6,0}, {tStepB+7,0}, {tVolume,80} } },
        };
        return list;
    }

    // The two machines (SkProcessor.h "two sides"): each has its own controls and presets; these few are shared.
    inline int paramSide (int i)
    {
        if (i == pMachine || i == pSpring || i == pSpringLength || i == pHostTempo || i == pTempo) return -1;
        return i > pMachine ? 1 : 0;
    }
    inline int presetSide (int index)
    {
        const auto& list = presets();
        if (index < 0 || index >= (int) list.size()) return 0;
        for (const auto& v : list[(size_t) index].values) if (v.first == pMachine) return v.second > 0.5f ? 1 : 0;
        return 0;
    }

    // What a factory preset puts on the step strip: rows of a minor scale above the key (0 = the key, 7 = an octave up,
    // -1 = a rest). A preset without a tune brings an empty strip.
    struct Tune { const char* preset; int key, rate, swing; const char* rows; const char* accents; const char* slides; };

    inline void presetPattern (int index, sk::steps::Pattern& pattern)
    {
        static const Tune tunes[] = {
            { "Loom Song",    36, 3, 0,  "0 . 0 7  . 4 0 .  2 . 0 7  6 4 . 2",  "x . . .  . x . .  . . . .  x . . .", ". . . .  . . . .  . . . .  . x . ." },
            { "Bone Dance",   33, 3, 30, "0 0 . 0  7 . 0 3  0 0 . 4  . 7 6 4",  "x . . x  . . x .  x . . x  . x . .", ". . . .  . . . x  . . . .  . . x ." },
            { "Lantern Walk", 45, 1, 0,  "0 2 4 7  6 4 2 .  3 5 7 9  8 6 4 .",  "x . . x  . . . .  x . . x  . . . .", ". . . .  . . . .  . . . .  . . . ." },
        };
        const auto& list = presets();
        if (index < 0 || index >= (int) list.size()) return;
        for (const auto& tune : tunes)
        {
            if (std::string (tune.preset) != list[(size_t) index].name) continue;
            const auto cells = [] (const char* text) { std::string s; for (; *text != 0; ++text) if (*text != ' ') s += *text; return s; };
            const auto rows = cells (tune.rows), accents = cells (tune.accents), slides = cells (tune.slides);
            pattern.note.store (tune.key); pattern.rate.store (tune.rate); pattern.swing.store (tune.swing);
            pattern.length.store ((int) rows.size());
            for (size_t i = 0; i < rows.size(); ++i)
            {
                if (rows[i] == '.') continue;
                const int c = (int) i;
                pattern.on[c].store (1);
                pattern.row[c].store ((std::uint8_t) (rows[i] - '0'));
                pattern.velocity[c].store ((std::uint8_t) (accents[i] == 'x' ? 127 : 90));
                pattern.slide[c].store ((std::uint8_t) (slides[i] == 'x' ? 1 : 0));
            }
        }
    }

    inline const char* help (int i)
    {
        if (i >= pWord && i <= pWordLast) return "A letter of the word the arpeggiator spells.";
        if (i >= pCable && i <= pCableLast) return "A patch cable.";
        if (i == pHighPass) return "The separate high-pass. It is heard only when cables lead through it.";
        if (i == pAttenuator) return "Scales what is patched into Atten in, up to five times, or turns it upside down. With nothing patched, Atten is a steady value.";
        switch (i)
        {
            case pMachine:  return "Which of the two machines is on. Each keeps its own sound and presets.";
            case tRun:      return "Starts Thicket's two sequencers. It also runs while the project plays (with Host tempo) and while a key is held.";
            case tPitch:    return "The note of the oscillator on the lowest step. A key moves both oscillators from middle C.";
            case tModPitch: return "The note of the modulator on the lowest step.";
            case tOsc:      return "How much of the oscillator goes into the filter and folder.";
            case tMod:      return "How much of the modulator is heard itself.";
            case tRing:     return "The two oscillators multiplied: clangs and bells.";
            case tNoise:    return "White noise into the filter and folder.";
            case tFm:       return "How far the modulator shakes the oscillator's pitch.";
            case tFold:     return "Folds the wave back on itself: more fold, more harmonics.";
            case tBias:     return "Pushes the wave off centre before folding, which changes the colour of the folds.";
            case tCutoff:   return "The filter's frequency.";
            case tResonance:return "The filter's ring. At the top it sings.";
            case tBand:     return "From low-pass to band-pass.";
            case tOrder:    return "Folder into filter, both side by side, or filter into folder.";
            case tBlend:    return "Left: what comes out of the filter. Right: what comes out of the folder.";
            case tDecayA:   return "How long each strike of sequencer A lasts.";
            case tDecayB:   return "How long the second envelope lasts, struck by sequencer B.";
            case tEnvFm:    return "Envelope B adds FM.";
            case tEnvPitch: return "Envelope B bends the oscillator's pitch: right for a drum's drop.";
            case tEnvCutoff:return "Envelope B moves the cutoff.";
            case tEnvFold:  return "Envelope B adds fold.";
            case tRangeA:   return "How far sequencer A's highest step is above its lowest.";
            case tRangeB:   return "How far sequencer B's highest step is above its lowest.";
            case tLengthA:  return "How many steps sequencer A plays before it starts over.";
            case tLengthB:  return "How many steps sequencer B plays. Unequal lengths drift against each other.";
            case tCorrupt:  return "Rewrites steps as they pass. Up to the middle only the notes change; past it steps also switch on and off.";
            case tScale:    return "Keeps the notes of both sequencers in a scale.";
            case tRate:     return "The length of a step.";
            case tVolume:   return "Thicket's level.";
            case pSpring:       return "How much of the spring tank is heard.";
            case pSpringLength: return "How long the springs ring.";
            case pLfoSync:      return "Lock the LFO to the tempo: one turn every so many bars or notes. Free: the Rate dial.";
            case pVelFilter:    return "How much softer playing closes the filter.";
            case pVelVolume:    return "How much softer playing is quieter.";
            case pWave1: case pWave2:     return "The shape of this oscillator: triangle is soft, saw is bright, square is hollow, pulse is thin.";
            case pOctave1: case pOctave2: return "The octave, named as organ pipe lengths: 32' is lowest, 2' highest.";
            case pDetune:    return "How far oscillator II is tuned from oscillator I. A little makes them beat.";
            case pTune:      return "Tunes both oscillators together.";
            case pSync:      return "Oscillator II starts again each time oscillator I does. Detune then changes the tone, not the pitch.";
            case pDrift:     return "How much the pitch and filter wander, as old analog circuits do.";
            case pMix1: case pMix2: return "How much of this oscillator goes into the filter.";
            case pNoise:     return "White noise into the filter.";
            case pCutoff:    return "Where the ladder filter starts to cut the highs.";
            case pResonance: return "Emphasis at the cutoff. Near the top the filter sings by itself.";
            case pDrive:     return "How hard the mixer pushes into the filter.";
            case pEnvAmount: return "How far the envelope moves the cutoff, up or down.";
            case pKeyTrack:  return "How much higher keys open the filter.";
            case pAttack:    return "How long the envelope takes to rise.";
            case pDecay:     return "How long it takes to fall to the sustain level.";
            case pSustain:   return "The level held while a key is down.";
            case pRelease:   return "How long it takes to die away after the key.";
            case pVca:       return "What opens the amp: the envelope, the keys alone, or nothing (a drone).";
            case pRetrigger: return "Restart the envelope on every key, also when playing legato.";
            case pLfoShape:  return "The shape of the slow oscillator.";
            case pLfoRate:   return "How fast it runs.";
            case pLfoPitch:  return "Vibrato on both oscillators. The mod wheel adds more.";
            case pLfoCutoff: return "Moves the filter.";
            case pLfoWidth:  return "Moves the width of square and pulse waves.";
            case pGlide:     return "How long the pitch takes to slide to the next note.";
            case pBend:      return "How far the pitch wheel bends.";
            case pVolume:    return "Output level.";
            case pArp:       return "Plays the held notes one after another.";
            case pLatch:     return "The arpeggio runs on after you let go. The next chord you play replaces it.";
            case pArpMode:   return "The order of the notes.";
            case pArpOctaves:return "How many octaves the pattern climbs.";
            case pArpRate:   return "The length of each step.";
            case pArpGate:   return "How much of each step the note is held.";
            case pHostTempo: return "Follow the project's tempo and position. Off: the Tempo dial.";
            case pTempo:     return "The arpeggiator's tempo when Host tempo is off.";
            default:         return "";
        }
    }
}
