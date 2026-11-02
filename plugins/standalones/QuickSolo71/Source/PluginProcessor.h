#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>

class QuickSolo71AudioProcessor : public juce::AudioProcessor
{
public:
    static constexpr int numCh = 8;
    static const char* channelNames[numCh];

    QuickSolo71AudioProcessor();
    ~QuickSolo71AudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "QuickSolo71"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- Helpers used by the editor (message thread) ----
    bool isSoloed (int ch) const;
    bool isExclusiveMode() const;
    bool anySoloActive() const;
    void pressChannel (int ch, bool invertMode);
    void clearAllSolos();
    void toggleMode();
    float getMeterLevel (int ch) const { return meters[(size_t) ch].load(); }

    juce::AudioProcessorValueTreeState apvts;
    int uiW = 540, uiH = 244;   // the window size, remembered with the project

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void setSolo (int ch, bool on);
    float targetFor (int ch, bool any) const { return any ? (isSoloed (ch) ? 1.0f : 0.0f) : 1.0f; }

    std::array<std::atomic<float>*, numCh> soloRaw {};
    std::atomic<float>* exclusiveRaw = nullptr;

    std::array<juce::SmoothedValue<float>, numCh> gains;
    std::array<std::atomic<float>, numCh> meters;
    double currentSampleRate = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (QuickSolo71AudioProcessor)
};
