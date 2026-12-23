#pragma once
#include "SummonerKit/SkSafeClose.h"

#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include <vector>
#include "SummonerKit/SkExtras.h"
#include "DownmixDsp.h"

// Downmix Check: 7.1 in, 7.1 out (or 5.1 in, 5.1 out: the rears are silent). The audio is the 7.1 bed (after the optional LFE Guard)
// or its 5.1 / stereo / mono fold-down, with level-loss, phase and clip analysis.
class DownmixCheckAudioProcessor : public juce::AudioProcessor
{
public:
    static constexpr int numCh = dmx::kNumCh;
    static const char* channelNames[numCh];   // engine order: L R C LFE Ls Rs Lsr Rsr

    DownmixCheckAudioProcessor();
    ~DownmixCheckAudioProcessor() override { sk::closeEditorFirst (*this); }

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void reset() override { resetPending.store (true); }   // the host stopped: the next block starts without the old sound
    std::atomic<bool> resetPending { false };
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processInner (juce::AudioBuffer<float>&, juce::MidiBuffer&);

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Downmix Check"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    // Bypass keeps the engine running (so latency and filter state stay put): it just plays the
    // plain 7.1 with the LFE Guard neutral. See buildParams().
    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter ("bypass"); }

    static constexpr int numPresets = 19;
    static const char* presetNames[numPresets];

    int getNumPrograms() override { return numPresets; }
    int getCurrentProgram() override { return currentPreset.load(); }
    void setCurrentProgram (int index) override { applyPreset (index); }
    const juce::String getProgramName (int index) override
    {
        return juce::isPositiveAndBelow (index, numPresets) ? juce::String (presetNames[index]) : juce::String();
    }
    void applyPreset (int index);
    int  getPresetIndex() const { return currentPreset.load(); }
    bool presetIsEdited() const;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Used by the editor (message thread): lock-free snapshot of the engine's analysis.
    dmx::Analysis getAnalysis() const { return engine.analysis(); }
    // The ACTIVITY view (1.10.0): the last 60 s of input RMS per channel in 100 ms bins, oldest first; returns the bins filled. CLEAR forgets them.
    int  getActivity (float (&out)[dmx::kNumCh][dmx::kActBins]) const { return engine.activity (out); }
    void clearActivity() { engine.requestClearActivity(); }

    juce::AudioProcessorValueTreeState apvts;

    // window size, Undo / Redo and user presets
    sk::extra::EditorState editorState;
    sk::extra::UserPresets userPresets { "DownmixCheck" };
    sk::extra::ParamSet presetParams()
    {
        return { apvts, { "listenMode", "coefSet", "customCentreDb", "customSideDb", "customRearDb", "foldLfe", "lfeFoldDb",
                          "normalise", "bassMode", "xoverHz", "lfeCeilingDb", "lfeLowpass", "lfePolarity", "lfeMute", "outputTrimDb",
                          "polL", "polR", "polC", "polLs", "polRs", "polLsr", "polRsr" } };
    }
    juce::String paramHelp (const juce::String& id) const;
    dmx::Params buildParams() const;   // the settings as the engine sees them (the editor's fix buttons read it too)

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    dmx::Engine engine;
    std::vector<float> pad, padOut;   // 5.1 tracks: the silent and the throw-away rear pair
    std::atomic<int> currentPreset { 0 };

    std::atomic<float>* pListen = nullptr;
    std::atomic<float>* pCoef = nullptr;
    std::atomic<float>* pCustomC = nullptr;
    std::atomic<float>* pCustomS = nullptr;
    std::atomic<float>* pCustomR = nullptr;
    std::atomic<float>* pFoldLfe = nullptr;
    std::atomic<float>* pLfeFold = nullptr;
    std::atomic<float>* pNormalise = nullptr;
    std::atomic<float>* pBass = nullptr;
    std::atomic<float>* pXover = nullptr;
    std::atomic<float>* pCeiling = nullptr;
    std::atomic<float>* pLowpass = nullptr;
    std::atomic<float>* pPolarity = nullptr;
    std::atomic<float>* pMute = nullptr;
    std::atomic<float>* pPol[8] = {};   // per-channel polarity (the LFE's is pPolarity); [3] unused
    std::atomic<float>* pTrim = nullptr;
    std::atomic<float>* pBypass = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DownmixCheckAudioProcessor)
};
