#pragma once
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
#include "SummonerKit/SkRoomLink.h"
#include "MasonryDsp.h"

// Parameter indices (ids = masonry::Params field names where one exists)
namespace mp
{
    enum Idx
    {
        Mode, PreDelay, Trim, LfeSend, UseCentre,
        RoomW, RoomD, RoomH, SrcX, SrcY, SrcZ, LisX, LisY, LisZ,
        Size, Dist, Fade, Reflect, Diffuse, Seed,
        MatW, MatE, MatN, MatS, MatFloor, MatCeil, MaxOrder, Stereo,
        Move, Speed, Loop, LineAx, LineAy, LineBx, LineBy, Orbit, PathScale, Doppler,
        SlapDist, SlapSync, SlapNote, SlapLevel, SlapRepeats, SlapTone, SlapWidth, Slap2On, Slap2Dist, Slap2Level,
        Mix, Preview,
        Exaggerate, Bright, Giant,   // 1.7: artistic controls
        Physical,                    // 1.10: the shared surface table
        StereoWet, FeedAll,          // 1.23: what a stereo track gets, and whether the room hears every input channel
        BassModes,                   // 1.24: the room's own bass resonances
        Character,                   // 1.25: how the materials sound: measured (0) to the game table (100)
        Level,                       // 1.28: how loud Room is: as before (0) or 10 dB lower (1), sk::room::RoomLevel
        Count
    };

    inline const char* const ids[Count] = {
        "mode", "preDelayMs", "trimDb", "lfeSend", "useCentre",
        "roomW", "roomD", "roomH", "srcX", "srcY", "srcZ", "lisX", "lisY", "lisZ",
        "sizeScale", "distScale", "fadeOutMs", "reflectPct", "diffuse", "seed",
        "matW", "matE", "matN", "matS", "matFloor", "matCeil", "maxOrder", "stereoSources",
        "moveMode", "moveSpeed", "moveLoop", "lineAx", "lineAy", "lineBx", "lineBy", "orbitRadius", "pathScale", "doppler",
        "slapDistM", "slapSync", "slapNote", "slapLevelDb", "slapRepeats", "slapToneHz", "slapWidth", "slap2On", "slap2DistM", "slap2LevelDb",
        "mix", "preview",
        "exaggerate", "brightness", "giant",
        "physical",
        "stereoTrack", "feedAll",
        "bassModes", "character",
        "roomLevel"
    };
}

class MasonryAudioProcessor : public juce::AudioProcessor
{
public:
    static constexpr int numOut = 8;
    static constexpr int chunk  = 512;
    static const char* channelNames[numOut];   // processor order L R C LFE Lb Rb Ls Rs

    MasonryAudioProcessor();
    ~MasonryAudioProcessor() override { sk::closeEditorFirst (*this); }

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override { resetPending.store (true); }   // the host stopped: the next block starts without the old sound
    std::atomic<bool> resetPending { false };
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer& m) override
    {
        if (resetPending.exchange (false)) { engine->reset(); outStage.prepare (fs, raw (mp::Mix), raw (mp::Trim)); }
        sk::asWavOrder (*this, b, [&] (juce::AudioBuffer<float>& w) { processInner (w, m); });
        gate.apply (b, getSampleRate());
    }
    void processInner (juce::AudioBuffer<float>&, juce::MidiBuffer&);
    void updateTrackProperties (const TrackProperties& props) override { if (strings != nullptr) strings->setTrack (props); }
    sk::lic::Gate gate { sk::lic::masonry };   // offline licence key; unlicensed copies go silent 5 s in every 50

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Masonry"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return masonry::Engine::tailSeconds (readParams(), bpm.load()); }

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
    void  getView (masonry::View& v) const { engine->fillView (v); }   // any thread
    float raw (int idx) const { return pv[(size_t) idx]->load(); }
    float now (int idx) const { return strings != nullptr ? strings->at (idx, raw (idx)) : raw (idx); }   // audio thread: with what Puppeteer adds in this block
    juce::RangedAudioParameter* param (int idx) const { return apvts.getParameter (mp::ids[idx]); }
    int   outputChannels() const { return outChannels.load(); }
    double hostBpm() const { return bpm.load(); }

    // Room link (message thread), shared with Hollow. roomToText: the room as the text of a .room file
    // (occupancy and openness are not Masonry parameters: written as 0). applyRoomText: false if the text is not
    // a room file; otherwise sets size, walls, positions, seed and materials as ONE undo step (occupancy and
    // openness are ignored) and leaves Mix, Output, Preview and the slapback / motion settings alone.
    juce::String roomToText() const;
    bool applyRoomText (const juce::String& text);
    void applyRoom (const sk::room::RoomData&, bool quiet);   // quiet: an edit from another linked instance, no undo step

    juce::AudioProcessorValueTreeState apvts;

    sk::extra::EditorState editorState;
    sk::extra::UserPresets userPresets { "Masonry" };
    // user presets: the room (everything the factory presets set, plus the extras), not Mix / Output / Preview
    sk::extra::ParamSet presetParams();
    // undo / redo covers every control except the headphone preview
    sk::extra::ParamSet undoParams();
    juce::String paramHelp (const juce::String& id) const;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    masonry::Params readParams (bool audio = false) const;   // audio: as Puppeteer moves them (audio thread only)

    std::array<std::atomic<float>*, mp::Count> pv {};
    std::atomic<int> currentPreset { 0 };
    std::atomic<int> outChannels { 8 };
    std::atomic<double> bpm { 120.0 };

    std::unique_ptr<masonry::Engine> engine;   // ~120 KB: heap only

    float inL[chunk] = {}, inR[chunk] = {}, inAll[numOut][chunk] = {}, fold[2][chunk] = {};
    float eOut[numOut][chunk] = {};

    double fs = 44100.0;
    sk::sa::OutputStage outStage;   // Mix, Output trim, 7.1 / 5.1 / headphone-preview output (SkOutStage.h)

    std::unique_ptr<sk::roomlink::Side> roomSide;   // the live room link with Hollow and Atlas (made last, so it goes first)

public:
    sk::roomlink::Side* roomLink() { return roomSide.get(); }

private:
    std::unique_ptr<sk::sa::PuppetStrings> strings;   // Summoner Link: Puppeteer moves the controls (made last)

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MasonryAudioProcessor)
};
