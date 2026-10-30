#pragma once

#include <JuceHeader.h>

namespace SubBurrowParams
{
    enum ParamID
    {
        subWeight,      // Sub-frequency ground rumble level (dB)
        rumbleFreq,     // Sub-bass crossover / low-pass cutoff (Hz)
        scratchDensity, // Granular dirt-scratch texture density 
        scratchMix,     // Noise layer wet/dry blend
        barkFormant,    // Formant shift for the low-slung chest resonator (Semitones)
        barkSens,       // Transient sensitivity for triggering chest resonance
        grittiness,     // Saturation / wavefolding drive for game crunch
        outputGain      // Master output level (dB)
    };

    inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
    {
        std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID("subWeight", 1), "Sub Weight", juce::NormalisableRange<float>(-24.0f, 12.0f, 0.1f), 0.0f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID("rumbleFreq", 1), "Rumble Freq", juce::NormalisableRange<float>(30.0f, 250.0f, 1.0f, 0.5f), 80.0f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID("scratchDensity", 1), "Dirt Density", juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.5f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID("scratchMix", 1), "Scratch Mix", juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.3f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID("barkFormant", 1), "Chest Formant", juce::NormalisableRange<float>(-12.0f, 12.0f, 0.1f), 0.0f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID("barkSens", 1), "Bark Sens", juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.5f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID("grittiness", 1), "Grittiness", juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.2f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID("outputGain", 1), "Output Gain", juce::NormalisableRange<float>(-24.0f, 12.0f, 0.1f), 0.0f));

        return { params.begin(), params.end() };
    }
}
