#pragma once
#include "SummonerKit/SkSafeClose.h"
#include "SummonerKit/SkLicense.h"

#include "SummonerKit/SkExtras.h"
#include "SummonerKit/SkLinkHost.h"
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
    ~MatterizeAudioProcessor() override { sk::closeEditorFirst (*this); }

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void reset() override { resetPending.store (true); }   // the host stopped: the next block starts without the old sound
    std::atomic<bool> resetPending { false };
    void clearAudio();
    static void migrateState (juce::ValueTree& tree);   // sessions from before 1.16
    void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer& m) override { if (resetPending.exchange (false)) clearAudio(); processLinked (b, m); gate.apply (b, getSampleRate()); }
    void processLinked (juce::AudioBuffer<float>&, juce::MidiBuffer&);   // the Summoner Link around processInner
    void updateTrackProperties (const TrackProperties& props) override { if (link != nullptr) link->setTrack (props); }
    void processInner (juce::AudioBuffer<float>&, juce::MidiBuffer&);
    sk::lic::Gate gate { sk::lic::matterize };   // offline licence key; unlicensed copies go silent 5 s in every 50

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

    // window size, Undo / Redo and user presets
    sk::extra::EditorState editorState;
    sk::extra::UserPresets userPresets { "Matterize" };
    sk::extra::ParamSet presetParams()
    {
        sk::extra::ParamSet ps { apvts, {} };
        for (int i = 0; i < mz::kNumParams; ++i) ps.ids.add (mz::kParams[i].id);
        return ps;
    }
    static juce::String paramHelp (const juce::String& id)
    {
        if (id == "matter") return "Overall amount of Matterize: how much weight, glue and impact it adds.";
        if (id == "squash") return "3-band compression that glues and thickens the sound.";
        if (id == "attack") return "How fast the squash grabs each hit.";
        if (id == "release") return "How fast the squash lets go.";
        if (id == "punch") return "Boosts the start of each hit.";
        if (id == "tail") return "Shortens what rings on after each hit.";
        if (id == "crunch") return "Bit and sample-rate crush on the mids and highs, smoothed so it stays round.";
        if (id == "drive") return "Warm, tube-style saturation, harder on the lows and mids than the top.";
        if (id == "body") return "A tuned sine boom under each hit, following its level.";
        if (id == "bodyFreq") return "Pitch of the body boom.";
        if (id == "bodySweep") return "How far the boom drops in pitch as the hit decays, in octaves.";
        if (id == "sub") return "Octave-down weight from the low band.";
        if (id == "push") return "Drives the final stage harder into the ceiling: louder and denser.";
        if (id == "ceiling") return "Maximum output level (look-ahead limiter, no hard clipping).";
        if (id == "mix") return "Blend of the dry and processed sound.";
        if (id == "lowSq") return "How hard the squash works on the low band.";
        if (id == "midSq") return "How hard the squash works on the mid band.";
        if (id == "highSq") return "How hard the squash works on the high band.";
        if (id == "lowLvl") return "Level of the low band.";
        if (id == "midLvl") return "Level of the mid band.";
        if (id == "highLvl") return "Level of the high band.";
        if (id == "xover1") return "Where the low and mid bands split.";
        if (id == "xover2") return "Where the mid and high bands split.";
        if (id == "clip") return "Round soft clipping for extra loudness and edge.";
        if (id == "tame") return "Softens harsh highs above this frequency (off at the top of the range).";
        return {};
    }

    float getMatchGainDb() const { return matchDb.load(); }   // what Match Loudness is turning the output down by (0 or below)

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    static constexpr int osOrder = 2;          // 2^2 = 4x oversampling

    mz::MatterizeCore core;
    mz::MatterizeOutput output;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler, addedSampler;   // the second one only runs while Added Only is on
    juce::AudioBuffer<float> work, dryCopy, addedWork;
    bool addedRunning = false;
    int addedWarm = 0;                         // samples left before Added Only fades in (its filters fill first)
    std::array<std::atomic<float>*, mz::kNumParams> raw {};
    juce::AudioParameterBool* bypassParam = nullptr;
    juce::AudioParameterBool* addedParam = nullptr;
    juce::AudioParameterBool* matchParam = nullptr;
    mz::MatterizeMatch match;
    std::atomic<float> matchDb { 0.0f };
    juce::SmoothedValue<float> wetSmooth, addedSmooth;

    std::atomic<int> currentPreset { 0 };
    std::atomic<double> displayRate { 44100.0 };

    std::array<float, ringSize> inRing {}, outRing {};
    std::atomic<int> ringPos { 0 };
    std::array<std::atomic<float>, 4> bandGain {};

    // Summoner Link (Puppeteer can modulate any of the 25 parameters; host values are never changed)
    static const sk::ParamInfo* linkParams();
    std::unique_ptr<sk::link::LinkSide> link;   // made in the constructor, after apvts
    bool linkActive = false;
    int linkPos = 0;
    float linkLvlIn = 0.0f, linkLvlOut = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MatterizeAudioProcessor)
};
