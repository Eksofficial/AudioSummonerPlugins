#pragma once
#include "SummonerKit/SkGuard.h"
#include "SummonerKit/SkSafeClose.h"
#include "SummonerKit/SkSpeakerOrder.h"
#include "SummonerKit/SkLicense.h"

#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>
#include <memory>
#include "SummonerKit/SkExtras.h"
#include "SummonerKit/SkStandalone.h"
#include "SummonerKit/SkStandaloneLink.h"
#include "PanDsp.h"

// Parameter indices (ids = pan71::Params field names; restartCount is not a parameter)
namespace pp
{
    enum Idx
    {
        Angle, Dist, DistMaxM, Spread, Focus, Width, UseCentre,
        Rolloff, RefDistM, FloorDb, Air, DelayOn, Doppler, DistSpreadOn, DistSpread,
        LfeSend, TrimDb,
        Mode, Speed, OrbitDir, Sync, SyncBeats, Loop, Phase, RestartOnPlay,
        PathA, PathB, Fig8Angle, Fig8Dist, WanderAmount, WanderRate, Seed,
        HardOut, KeepLR, CloseBright, CloseM, RearDark,
        Mix, Preview,
        Count
    };

    inline const char* const ids[Count] = {
        "angle", "dist", "distMaxM", "spread", "focus", "width", "useCentre",
        "rolloff", "refDistM", "floorDb", "air", "delayOn", "doppler", "distSpreadOn", "distSpread",
        "lfeSend", "trimDb",
        "mode", "speed", "orbitDir", "sync", "syncBeats", "loop", "phase", "restartOnPlay",
        "pathA", "pathB", "fig8Angle", "fig8Dist", "wanderAmount", "wanderRate", "seed",
        "hardOut", "keepLR", "closeBright", "closeM", "rearDark",
        "mix", "preview"
    };

    constexpr float defaultDist = 0.3f;   // the engine default is 0 (inaudible distance effects); the plugin starts at 0.3
}

class PanAudioProcessor : public juce::AudioProcessor
{
public:
    static constexpr int numOut = 8;
    static constexpr int chunk  = 512;
    static const char* channelNames[numOut];   // processor order L R C LFE Lb Rb Ls Rs

    PanAudioProcessor();
    ~PanAudioProcessor() override { sk::closeEditorFirst (*this); }

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override { resetPending.store (true); }   // the host stopped: the next block starts without the old sound
    std::atomic<bool> resetPending { false };
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer& m) override
    {
        sk::guard::clean (b.getArrayOfWritePointers(), b.getNumChannels(), b.getNumSamples());
        if (resetPending.exchange (false)) { engine->reset(); outStage.prepare (fs, raw (pp::Mix), raw (pp::TrimDb)); }
        sk::asWavOrder (*this, b, [&] (juce::AudioBuffer<float>& w) { processInner (w, m); });
        if (sk::guard::bad (b.getArrayOfReadPointers(), b.getNumChannels(), b.getNumSamples())) { engine->reset(); b.clear(); }   // never stay silent
        gate.apply (b, getSampleRate());
    }
    void processInner (juce::AudioBuffer<float>&, juce::MidiBuffer&);
    void updateTrackProperties (const TrackProperties& props) override { if (strings != nullptr) strings->setTrack (props); }
    sk::lic::Gate gate { sk::lic::pan71 };   // offline licence key; unlicensed copies go silent 5 s in every 50

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Pan71"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 1.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset.load(); }
    void setCurrentProgram (int index) override { applyPreset (index); }
    const juce::String getProgramName (int index) override { return presetName (index); }
    void changeProgramName (int, const juce::String&) override {}
    static int presetCount();
    static juce::String presetName (int index);
    void applyPreset (int index);
    int  getPresetIndex() const { return currentPreset.load(); }
    bool presetIsEdited() const;

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- used by the editor ----
    void  getView (pan71::View& v) const { engine->fillView (v); }   // any thread
    float raw (int idx) const { return pv[(size_t) idx]->load(); }
    float now (int idx) const { return strings != nullptr ? strings->at (idx, raw (idx)) : raw (idx); }   // audio thread: with what Puppeteer adds in this block
    juce::RangedAudioParameter* param (int idx) const { return apvts.getParameter (pp::ids[idx]); }
    int   outputChannels() const { return outChannels.load(); }
    int   inputChannels() const { return inChannels.load(); }
    double hostBpm() const { return bpm.load(); }
    void  restartMotion() { restartCount.fetch_add (1); }   // the RESTART button

    juce::AudioProcessorValueTreeState apvts;

    sk::extra::EditorState editorState;
    sk::extra::UserPresets userPresets { "Pan71" };
    // user presets: placement + motion (everything the factory presets set, plus Centre, LFE send, Output), not Mix / Preview
    sk::extra::ParamSet presetParams();
    // undo / redo covers every control except the headphone preview
    sk::extra::ParamSet undoParams();
    juce::String paramHelp (const juce::String& id) const;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    pan71::Params readParams (bool audio = false) const;   // audio: as Puppeteer moves them (audio thread only)

    std::array<std::atomic<float>*, pp::Count> pv {};
    std::atomic<int> currentPreset { 0 };
    std::atomic<int> outChannels { 8 };
    std::atomic<int> inChannels { 2 };
    std::atomic<int> restartCount { 0 };
    std::atomic<double> bpm { 120.0 };

    std::unique_ptr<pan71::Engine> engine;      // delay lines: heap only

    float inL[chunk] = {}, inR[chunk] = {};
    float eOut[numOut][chunk] = {};

    double fs = 44100.0;
    sk::sa::OutputStage outStage;   // Mix, Output trim, 7.1 / 5.1 / headphone-preview output (SkOutStage.h)

    std::unique_ptr<sk::sa::PuppetStrings> strings;   // Summoner Link: Puppeteer moves the controls (made last)

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PanAudioProcessor)
};
