#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <vector>
#include "WarbandDsp.h"
#include "WarbandParams.h"

class WarbandAudioProcessor : public juce::AudioProcessor
{
public:
    static constexpr int envFrames = 512;          // 10 ms per frame: about 5 s of history
    using VoiceView = wb::WarbandDsp::VoiceView;

    WarbandAudioProcessor();
    ~WarbandAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Warband"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override { return wb::kNumPresets; }
    int getCurrentProgram() override { return currentPreset.load(); }
    void setCurrentProgram (int index) override { applyPreset (index); }
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParam; }

    // ---- used by the editor ----
    void applyPreset (int index);
    int  getPresetIndex() const { return currentPreset.load(); }
    bool presetIsEdited() const;
    void reroll();
    float getParam (int index) const { return raw[(size_t) index]->load(); }

    // Copies the latest per-voice snapshot (returns false if none yet).
    bool copyVoices (std::array<VoiceView, wb::WarbandDsp::NV>& dest) const;

    // Envelope history: frame counter and per-frame input / output peaks.
    int   getEnvFrameCount() const { return envCount.load (std::memory_order_acquire); }
    float getInputEnv (int frame) const  { return inEnv[(size_t) (frame & (envFrames - 1))].load (std::memory_order_relaxed); }
    float getOutputEnv (int frame) const { return outEnv[(size_t) (frame & (envFrames - 1))].load (std::memory_order_relaxed); }

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    wb::WarbandDsp dsp;
    std::array<std::atomic<float>*, wb::kNumParams> raw {};
    juce::AudioParameterBool* bypassParam = nullptr;
    juce::SmoothedValue<float> wetSmooth;

    std::atomic<int> currentPreset { 0 };
    std::atomic<unsigned int> pendingSeed { 0 };
    unsigned int currentSeed = 20240917u;

    // bypass path: dry delayed by the limiter look-ahead
    std::vector<float> dryDelay;
    int dryPos = 0, latency = 0;

    // display feed
    mutable juce::SpinLock viewLock;
    std::array<VoiceView, wb::WarbandDsp::NV> view {};
    bool viewValid = false;
    std::array<std::atomic<float>, envFrames> inEnv {}, outEnv {};
    std::atomic<int> envCount { 0 };
    int hop = 480, hopPos = 0;
    float hopIn = 0.0f, hopOut = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WarbandAudioProcessor)
};
