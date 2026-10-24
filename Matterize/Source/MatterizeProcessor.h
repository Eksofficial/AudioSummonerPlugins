#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include "MatterizeDsp.h"
#include "MatterizeParams.h"

class MatterizeAudioProcessor : public juce::AudioProcessor
{
public:
    static constexpr int ringSize = 4096;     // power of two (display only)

    MatterizeAudioProcessor();
    ~MatterizeAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Matterize"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.3; }

    // Presets are exposed to the host as programs, too.
    int getNumPrograms() override { return mz::kNumPresets; }
    int getCurrentProgram() override { return currentPreset.load(); }
    void setCurrentProgram (int index) override { applyPreset (index); }
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParam; }

    // Used by the editor
    void applyPreset (int index);
    int  getPresetIndex() const { return currentPreset.load(); }
    bool presetIsEdited() const;
    double getSampleRateForDisplay() const { return displayRate.load(); }

    // Display feed: most recent mono samples (input and output) and band gains
    void copyRecent (bool output, float* dest, int count) const;
    float getBandGain (int band) const { return bandGain[(size_t) band].load(); }   // 0 lo, 1 mid, 2 hi, 3 limiter

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    static constexpr int osOrder = 2;          // 2^2 = 4x oversampling

    mz::MatterizeCore core;
    mz::MatterizeOutput output;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    juce::AudioBuffer<float> work, dryCopy;
    std::array<std::atomic<float>*, mz::kNumParams> raw {};
    juce::AudioParameterBool* bypassParam = nullptr;
    juce::SmoothedValue<float> wetSmooth;

    std::atomic<int> currentPreset { 0 };
    std::atomic<double> displayRate { 44100.0 };

    std::array<float, ringSize> inRing {}, outRing {};
    std::atomic<int> ringPos { 0 };
    std::array<std::atomic<float>, 4> bandGain {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MatterizeAudioProcessor)
};
