#pragma once
#include "SummonerKit/SkSafeClose.h"

#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include "SummonerKit/SkExtras.h"
#include "LoudmarkDsp.h"

// Loudmark: loudness meter and auto-matcher. Mono, stereo, 5.1 or 7.1 in = out.
// Audio goes through loudmark::LoudmarkDsp in every mode (constant ~3 ms latency).
class LoudmarkAudioProcessor : public juce::AudioProcessor,
                               private juce::AudioProcessorValueTreeState::Listener,
                               private juce::AsyncUpdater
{
public:
    LoudmarkAudioProcessor();
    ~LoudmarkAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    // Bypass keeps the engine running (same latency, no click): it plays as Meter mode (untouched audio).
    void processBlockBypassed (juce::AudioBuffer<float>& b, juce::MidiBuffer& m) override { processBlock (b, m); }
    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter ("bypass"); }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Loudmark"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Used by the editor (message thread). The engine's calls are atomics, so they are safe from the UI.
    loudmark::Readout getReadout() const { return engine.readout(); }
    void toggleMeasure();                       // MEASURE / STOP button (not a host parameter)
    void resetMeters();                         // clears the measurement, meters and stored Match gain
    bool isMeasuring() const { return measuring.load(); }
    double getMeasureSeconds() const { return (double) measuredSamples.load() / sampleRateHz.load(); }
    int getResetEpoch() const { return resetEpoch.load(); }
    int getMode() const { return (int) pMode->load(); }
    juce::String paramHelp (const juce::String& id) const;

    juce::AudioProcessorValueTreeState apvts;
    sk::extra::EditorState editorState;   // window scale

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void parameterChanged (const juce::String& id, float) override;
    void handleAsyncUpdate() override;
    void buildChannelMap (const juce::AudioChannelSet& set);

    loudmark::LoudmarkDsp engine;

    std::atomic<float>* pSpec = nullptr;
    std::atomic<float>* pTarget = nullptr;
    std::atomic<float>* pCeiling = nullptr;
    std::atomic<float>* pTol = nullptr;
    std::atomic<float>* pMode = nullptr;
    std::atomic<float>* pBypass = nullptr;

    int engineCh = 2, hostCh = 2;
    bool padded = false;                         // quad / 5.0: the engine works on 5.1 with the empty slots silent
    std::vector<float> scratch;                  // two silent buffers for those slots
    int chanMap[loudmark::kMaxChannels] = {};   // engine slot -> buffer channel

    std::atomic<bool> measuring { false };
    std::atomic<juce::int64> measuredSamples { 0 };
    std::atomic<double> sampleRateHz { 48000.0 };
    std::atomic<int> resetEpoch { 0 };

    // spec <-> target/ceiling/tolerance linking (message thread)
    int lastSpec = 0;
    std::atomic<bool> loading { false }, applying { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LoudmarkAudioProcessor)
};
