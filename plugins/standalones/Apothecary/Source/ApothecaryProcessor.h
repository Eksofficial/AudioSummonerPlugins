#pragma once
#include "SummonerKit/SkSafeClose.h"
#include "SummonerKit/SkLicense.h"

#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include "SummonerKit/SkExtras.h"
#include "ApothecaryDsp.h"
#include "ApothecaryVerdict.h"

// Apothecary - Mix: mix doctor, surround bus chain, spec master and four macros. Mono, stereo,
// 5.1 or 7.1 in = out. Every parameter comes from apo::kParams (ApothecaryParams.h).
// Audio always runs through apo::ApothecaryDsp (constant latency; bypass is its click-free crossfade).
class ApothecaryAudioProcessor : public juce::AudioProcessor,
                                 private juce::AudioProcessorValueTreeState::Listener,
                                 private juce::AsyncUpdater,
                                 private juce::Timer
{
public:
    ApothecaryAudioProcessor();
    ~ApothecaryAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void reset() override { resetPending.store (true); }   // the host stopped: the next block starts without the old sound
    std::atomic<bool> resetPending { false };
    void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer& m) override { if (resetPending.exchange (false)) engine.clearAudio(); processInner (b, m); gate.apply (b, getSampleRate()); }
    void processInner (juce::AudioBuffer<float>&, juce::MidiBuffer&);
    sk::lic::Gate gate { sk::lic::apothecary };   // offline licence key; unlicensed copies go silent 5 s in every 50
    void processBlockBypassed (juce::AudioBuffer<float>& b, juce::MidiBuffer& m) override { hostBypassed.store (true); processBlock (b, m); }
    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter ("bypass"); }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Apothecary"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return apo::kNumPresets; }
    int getCurrentProgram() override { return currentPreset.load(); }
    void setCurrentProgram (int index) override { applyPreset (index); }
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- for the editor (message thread) ----
    const apo::Analysis& getAnalysis() const { return analysis; }   // refreshed by the 10 Hz timer
    const apo::Verdict& getVerdict() const { return tracker.current(); }
    void applyFix (int issueIndex);                                  // a FIX button: one undo step
    void resetMeters() { engine.resetMeters(); tracker.reset(); }
    void applyPreset (int index);
    // a short message for the doctor (reference measured, nothing to measure yet): empty when none is due
    juce::String getNotice() const { return juce::Time::getMillisecondCounterHiRes() < noticeUntil ? notice : juce::String(); }
    // what the doctor set last (a FIX or an Auto step), for the window: the parameters and the values it gave them
    const std::vector<apo::ParamChange>& getLastFix() const { return lastFix; }
    bool setByDoctor (int p) const { return doctorSet[(size_t) p] && std::abs (value (p) - doctorValue[(size_t) p]) < 1.0e-3f * juce::jmax (1.0f, std::abs (doctorValue[(size_t) p])); }
    // which section and speaker group the window shows: saved with the session, not parameters, not in undo
    std::atomic<int> viewTab { 0 }, viewGroup { 0 };
    juce::String paramHelp (const juce::String& id) const;
    float value (int p) const { return raw[(size_t) p]->load(); }
    int engineChannels() const { return engineCh; }


    juce::AudioProcessorValueTreeState apvts;
    sk::extra::EditorState editorState;   // window scale, undo stacks
    sk::extra::ParamSet undoSet;
    sk::extra::UserPresets userPresets { "Apothecary" };
    // your own presets: the menu's extra numbers (load, save, delete); true if r was one of them
    bool userPresetMenu (int r, juce::Component& owner, std::function<void()> changed);

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void parameterChanged (const juce::String& id, float) override;
    void handleAsyncUpdate() override;
    void timerCallback() override;
    void buildChannelMap (const juce::AudioChannelSet& set);
    void setParams (const apo::ParamChange* ch, int n);
    void currentValues (float* out) const;
    void noteFix (const apo::ParamChange* ch, int n);   // remembers what a fix set (message thread, not saved)
    std::vector<apo::ParamChange> lastFix;
    std::atomic<bool> forgetFix { false };   // a session was loaded: what the doctor set before it means nothing now
    std::array<float, apo::kNumParams> doctorValue {};
    std::array<bool, apo::kNumParams> doctorSet {};
    bool captureReference();          // the input's spectrum becomes the Reference curve (kept in the saved state)
    void restoreReference();          // from the saved state
    void say (const juce::String& m) { notice = m; noticeUntil = juce::Time::getMillisecondCounterHiRes() + 6000.0; }

    apo::ApothecaryDsp engine;
    std::atomic<bool> clearReq { false };
    void applyLatency();
    apo::Analysis analysis;
    apo::VerdictTracker tracker;
    std::array<std::atomic<float>*, apo::kNumParams> raw {};

    int engineCh = 2, hostCh = 2;
    bool padded = false;                         // quad / 5.0: the engine works on 5.1 with the empty slots silent
    std::vector<float> scratch;                  // two silent buffers for those slots
    int chanMap[apo::kMaxCh] = {};
    std::atomic<bool> hostBypassed { false };
    std::atomic<int> currentPreset { 0 };
    double autoClock = 0.0;
    uint32_t lastOutcomeSerial = 0;
    int lastContext = 0;
    juce::String notice; double noticeUntil = 0.0;

    int lastSpec = 0;
    std::atomic<bool> loading { false }, applying { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ApothecaryAudioProcessor)
};
