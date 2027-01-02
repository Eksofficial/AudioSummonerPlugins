#pragma once

// Crone's controls, presets and help. Plain C++.

#include "SkParams.h"
#include <vector>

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
    };

    inline const std::vector<sk::Preset>& presets()
    {
        static const std::vector<sk::Preset> list {
            { "Init", {} },
            { "Hearth Bass", { {pOctave1,0}, {pOctave2,0}, {pMix2,80}, {pCutoff,180}, {pResonance,30}, {pDrive,55}, {pEnvAmount,45},
                               {pAttack,2}, {pDecay,220}, {pSustain,15}, {pRelease,100}, {pRetrigger,1}, {pVolume,80} } },
            { "Deep Well", { {pOctave1,0}, {pWave2,2}, {pOctave2,0}, {pDetune,0}, {pMix1,60}, {pMix2,70}, {pCutoff,140}, {pResonance,15},
                             {pDrive,45}, {pEnvAmount,30}, {pDecay,600}, {pSustain,50}, {pGlide,60}, {pVolume,80} } },
            { "Kettle Lead", { {pSync,1}, {pMix1,0}, {pMix2,90}, {pDetune,7}, {pCutoff,3200}, {pEnvAmount,20}, {pGlide,80},
                               {pDecay,900}, {pSustain,60}, {pRetrigger,1}, {pLfoPitch,8}, {pLfoRate,5.5f} } },
            { "Old Lace Pad", { {pWave1,2}, {pWave2,2}, {pDetune,0.12f}, {pMix1,60}, {pMix2,60}, {pLfoRate,0.45f}, {pLfoWidth,75},
                                {pEnvAmount,20}, {pAttack,900}, {pDecay,2000}, {pSustain,70}, {pRelease,1400}, {pDrift,60} } },
            { "Thimble Pluck", { {pWave1,0}, {pWave2,3}, {pOctave2,2}, {pMix1,90}, {pMix2,35}, {pCutoff,250}, {pResonance,55},
                                 {pEnvAmount,60}, {pKeyTrack,2}, {pAttack,1}, {pDecay,300}, {pSustain,0}, {pRelease,300}, {pRetrigger,1}, {pVolume,85} } },
            { "Singing Stone", { {pMix1,0}, {pMix2,0}, {pResonance,100}, {pCutoff,262}, {pKeyTrack,2}, {pEnvAmount,0}, {pGlide,150},
                                 {pAttack,50}, {pDecay,1000}, {pSustain,80}, {pRelease,800}, {pLfoPitch,0}, {pLfoCutoff,9}, {pLfoRate,5}, {pVolume,85} } },
            { "Spinning Wheel", { {pArp,1}, {pLatch,1}, {pArpMode,2}, {pArpOctaves,1}, {pArpGate,55}, {pWave2,2}, {pDetune,0.1f}, {pMix1,75}, {pMix2,60},
                                  {pCutoff,450}, {pResonance,60}, {pDrive,40}, {pEnvAmount,50}, {pAttack,2}, {pDecay,180}, {pSustain,10}, {pRelease,150}, {pVolume,80} } },
            { "Knitting", { {pArp,1}, {pLatch,1}, {pArpMode,0}, {pArpRate,1}, {pArpGate,35}, {pOctave1,0}, {pOctave2,0}, {pCutoff,300},
                            {pResonance,35}, {pDrive,60}, {pEnvAmount,40}, {pDecay,160}, {pSustain,0}, {pRetrigger,1} } },
            { "Broom Wind", { {pMix1,0}, {pMix2,0}, {pNoise,70}, {pResonance,75}, {pCutoff,700}, {pKeyTrack,2}, {pEnvAmount,10},
                              {pAttack,600}, {pSustain,100}, {pRelease,1500}, {pLfoRate,0.2f}, {pLfoCutoff,30} } },
            { "Her Name", { {pArp,1}, {pLatch,1}, {pArpRate,1}, {pArpGate,70}, {pWord,3}, {pWord+1,18}, {pWord+2,15}, {pWord+3,14}, {pWord+4,5},
                            {pWord+5,27}, {pCutoff,700}, {pResonance,45}, {pEnvAmount,40}, {pDecay,300}, {pSustain,20}, {pRelease,300} } },
            { "Bent Reed", { {pSync,1}, {pMix1,0}, {pMix2,90}, {pDetune,7}, {pCutoff,5000}, {pResonance,15}, {pEnvAmount,10}, {pGlide,80},
                             {pDecay,900}, {pSustain,25}, {pRetrigger,1}, {pAttenuator,2},
                             {pCable+11,7}, {pCable+1,13} } },                   // envelope -> atten -> pitch II
            { "Moth at the Lamp", { {pMix1,80}, {pMix2,0}, {pOctave2,0}, {pWave2,0}, {pCutoff,600}, {pResonance,65}, {pEnvAmount,20},
                                    {pAttenuator,0.4f}, {pCable+11,2}, {pCable+5,13},       // osc II -> atten -> cutoff
                                    {pHighPass,300}, {pCable+6,4}, {pCable+4,6} } },        // mixer -> high-pass -> filter
        };
        return list;
    }

    inline const char* help (int i)
    {
        if (i >= pWord && i <= pWordLast) return "A letter of the word the arpeggiator spells.";
        if (i >= pCable && i <= pCableLast) return "A patch cable.";
        if (i == pHighPass) return "The separate high-pass. It is heard only when cables lead through it.";
        if (i == pAttenuator) return "Scales what is patched into Atten in, up to five times, or turns it upside down. With nothing patched, Atten is a steady value.";
        switch (i)
        {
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
