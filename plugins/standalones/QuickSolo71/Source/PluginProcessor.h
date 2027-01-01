#pragma once
#include "SummonerKit/SkSafeClose.h"
#include "SummonerKit/SkSpeakerOrder.h"

#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>

class QuickSolo71AudioProcessor : public juce::AudioProcessor
{
public:
    static constexpr int numCh = 8;
    static const char* channelNames[numCh];

    QuickSolo71AudioProcessor();
    ~QuickSolo71AudioProcessor() override { sk::closeEditorFirst (*this); }

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&) override { sk::asWavOrder (*this, b, [this] (juce::AudioBuffer<float>& w) { processInner (w); }); }
    void processInner (juce::AudioBuffer<float>&);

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
    float getPeakHold   (int ch) const { return holds[(size_t) ch].load(); }
    bool  isClipped     (int ch) const { return clips[(size_t) ch].load(); }
    void  resetClips();

    // mute and trim (a channel can be muted even when it is soloed)
    bool  isMuted (int ch) const;
    void  toggleMute (int ch);
    float getTrimDb (int ch) const;
    void  setTrimDb (int ch, float db);   // one undo step per call

    // solo sets: front (L R C), sides (Ls Rs), back (Lb Rb); add = keep what is already soloed
    void soloGroup (const std::vector<int>& chans, bool add);

    // 5.1 (6 channels) or 7.1 (8): the buttons past the track's last channel are inactive; on 5.1 slots 5 and 6 are Ls Rs
    static int countFor (int n) { return n >= numCh ? numCh : (n >= 6 ? 6 : 4); }   // 7.1, 5.1 or quad
    int channelCount() const { return chanCount.load(); }
    juce::String defaultName (int ch) const;

    // names shown on the buttons (saved in the project)
    juce::String getLabel (int ch) const;
    void setLabel (int ch, const juce::String& name);

    void undo()  { undoManager.undo(); }
    void redo()  { undoManager.redo(); }

    juce::UndoManager undoManager;
    juce::AudioProcessorValueTreeState apvts;
    int uiW = 540, uiH = 244;   // the window size, remembered with the project
    juce::String userPreset;    // your preset last saved or loaded ("" = none)

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void setSolo (int ch, bool on);
    float targetFor (int ch, bool any) const
    {
        if (isMuted (ch)) return 0.0f;
        const float t = juce::Decibels::decibelsToGain (trimRaw[(size_t) ch]->load());   // 0 dB = exactly 1.0
        return any ? (isSoloed (ch) ? t : 0.0f) : t;
    }

    std::atomic<int> chanCount { 8 };
    std::array<std::atomic<float>*, numCh> soloRaw {};
    std::atomic<float>* exclusiveRaw = nullptr;
    std::array<std::atomic<float>*, numCh> muteRaw {}, trimRaw {};

    std::array<juce::SmoothedValue<float>, numCh> gains;
    std::array<std::atomic<float>, numCh> meters, holds;
    std::array<std::atomic<bool>, numCh> clips;
    std::array<int, numCh> holdLeft {};
    juce::uint32 lastTrimTick = 0;
    double currentSampleRate = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (QuickSolo71AudioProcessor)
};
