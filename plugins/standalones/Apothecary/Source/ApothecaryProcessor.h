#pragma once
#include "SummonerKit/SkSafeClose.h"
#include "SummonerKit/SkLicense.h"

#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include "SummonerKit/SkExtras.h"
#include "ApothecaryDsp.h"
#include "ApothecaryVerdict.h"
#include "ApothecaryTrackDsp.h"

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
    void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer& m) override { processInner (b, m); gate.apply (b, getSampleRate()); }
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
    juce::String paramHelp (const juce::String& id) const;
    float value (int p) const { return raw[(size_t) p]->load(); }
    int engineChannels() const { return engineCh; }

    // ---- the two modes: chosen the first time an instance opens, saved with the session ----
    // unset: nothing chosen yet (the bus engine runs, transparent, until the window picks); bus: the surround mix doctor; track: one track's doctor
    enum Mode { modeUnset = 0, modeBus = 1, modeTrack = 2 };
    int mode() const { return modeNow.load(); }
    void setMode (int m);                                           // message thread
    float trackValue (int p) const { return traw[(size_t) p]->load(); }
    void trackView (apo::trk::Engine::View& v) const { trackEngine.fillView (v); }
    apo::trk::Snapshot trackHeard() const { return trackEngine.listener().snapshot(); }
    void trackListenAgain() { clearReq.store (true); trackNotes.clear(); }   // forget what it has heard
    bool trackSet();                                                // LISTEN AND SET: the Doctor sets the dials from what it heard (one undo step)
    void trackPickRole (int role);                                  // a new role: its starting dials
    std::vector<std::string> trackNotes;                            // the reasons behind the last SET (message thread)

    juce::AudioProcessorValueTreeState apvts;
    sk::extra::EditorState editorState;   // window scale, undo stacks
    sk::extra::ParamSet undoSet;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void parameterChanged (const juce::String& id, float) override;
    void handleAsyncUpdate() override;
    void timerCallback() override;
    void buildChannelMap (const juce::AudioChannelSet& set);
    void setParams (const apo::ParamChange* ch, int n);
    void currentValues (float* out) const;

    apo::ApothecaryDsp engine;
    apo::trk::Engine trackEngine;
    std::array<std::atomic<float>*, apo::trk::kNumTrackParams> traw {};
    std::atomic<int> modeNow { 0 };
    std::atomic<bool> clearReq { false };
    void processTrack (juce::AudioBuffer<float>&);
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

    int lastSpec = 0;
    std::atomic<bool> loading { false }, applying { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ApothecaryAudioProcessor)
};
