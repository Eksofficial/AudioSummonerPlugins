#pragma once
#include "SummonerKit/SkSafeClose.h"
#include "SummonerKit/SkSpeakerOrder.h"
#include "SummonerKit/SkLicense.h"
#include "SummonerKit/SkRoomLink.h"

#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include <atomic>
#include <memory>
#include "SummonerKit/SkExtras.h"
#include "SummonerKit/SkStandalone.h"
#include "SummonerKit/SkStandaloneLink.h"
#include "HollowDsp.h"

// Parameter indices (ids = hollow::Params field names; the six walls use Masonry's ids)
namespace hp
{
    enum Idx
    {
        RoomW, RoomD, RoomH, SrcX, SrcY, SrcZ, LisX, LisY, LisZ, Size, Seed,
        MatW, MatE, MatN, MatS, MatFloor, MatCeil,
        Occupancy, Openness, OpenSpeed, OutsideType, OutsideLevel,
        ChamberOn, ChamberSize, ChamberMat, ChamberDecay, Doorway, ChamberLevel,
        Axis, LowDecay, HighDecay, PreDelay, Onset, StereoIn,
        TailLevel, LfeSend, Trim,
        Mix, Preview,
        SourceRoom,
        Decay, Bright, Endless,   // 1.4: cinematic overrides
        Natural,                  // 1.9: the tail at its physical level for the source-listener distance
        AutoTiming,               // pre-delay and onset follow the room
        AfterMasonry,             // 1.22: the input already carries Masonry's reflections: the tail keeps its level
        StereoWet, FeedAll,       // 1.22: what a stereo track gets, and whether the room hears every input channel
        BassModes,                // 1.23: the room's own bass resonances
        Character,                // 1.24: how the materials sound: measured (0) to the game table (100)
        Count
    };

    inline const char* const ids[Count] = {
        "roomW", "roomD", "roomH", "srcX", "srcY", "srcZ", "lisX", "lisY", "lisZ", "sizeScale", "seed",
        "matW", "matE", "matN", "matS", "matFloor", "matCeil",
        "occupancy", "openness", "openSpeed", "outsideType", "outsideLevelDb",
        "chamberOn", "chamberSize", "chamberMaterial", "chamberDecay", "doorway", "chamberLevelDb",
        "axisAmount", "lowDecayMult", "highDecayMult", "preDelayMs", "onsetMs", "stereoIn",
        "tailLevelDb", "lfeSend", "trimDb",
        "mix", "preview",
        "sourceRoom",
        "decayMult", "brightness", "endless",
        "natural", "autoTiming",
        "afterMasonry", "stereoTrack", "feedAll",
        "bassModes", "character"
    };
}

class HollowAudioProcessor : public juce::AudioProcessor
{
public:
    static constexpr int numOut = 8;
    static constexpr int chunk  = 512;

    HollowAudioProcessor();
    ~HollowAudioProcessor() override { sk::closeEditorFirst (*this); }

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override { resetPending.store (true); }   // the host stopped: the next block starts without the old sound
    std::atomic<bool> resetPending { false };
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer& m) override
    {
        if (resetPending.exchange (false)) { engine->reset(); outStage.prepare (fs, raw (hp::Mix), raw (hp::Trim)); }
        sk::asWavOrder (*this, b, [&] (juce::AudioBuffer<float>& w) { processInner (w, m); });
        gate.apply (b, getSampleRate());
    }
    void processInner (juce::AudioBuffer<float>&, juce::MidiBuffer&);
    void updateTrackProperties (const TrackProperties& props) override { if (strings != nullptr) strings->setTrack (props); }
    sk::lic::Gate gate { sk::lic::hollow };   // offline licence key; unlicensed copies go silent 5 s in every 50

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Hollow"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return raw (hp::Endless) > 0.01f ? 120.0 : 60.0; }   // (2026-12-14: 30 s was shorter than the tails of the big stone rooms; Endless runs to 120 s)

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
    void  getView (hollow::View& v) const { engine->fillView (v); }   // any thread
    float raw (int idx) const { return pv[(size_t) idx]->load(); }
    float now (int idx) const { return strings != nullptr ? strings->at (idx, raw (idx)) : raw (idx); }   // audio thread: with what Puppeteer adds in this block
    juce::RangedAudioParameter* param (int idx) const { return apvts.getParameter (hp::ids[idx]); }
    int   outputChannels() const { return outChannels.load(); }
    hollow::Params readParams (bool audio = false) const;   // audio: as Puppeteer moves them (audio thread only)

    // Room link (message thread). roomToText: the room as the text of a .room file.
    // applyRoomText: false if the text is not a room file; otherwise sets the room parameters
    // (size, walls, positions, seed, occupancy, openness) as ONE undo step and leaves the rest alone.
    void currentRoom (sk::room::RoomData&) const;   // the room as the parameters have it (the source before Masonry's Distance)
    void sourcePosition (float& x, float& y, float& z, bool audio = false) const;   // where the source really is: Masonry's Distance, through the room link, moves it
    void bakeDistance();        // before the source is placed by hand here: Masonry's Distance goes into the position (and back to 1 in every linked window)
    void setLinkDistance (float d) { linkDist.store (d); apvts.state.setProperty ("linkDist", d, nullptr); }
    int  masonryRoomLevel() const { return masonryLevel.load(); }
    void setMasonryLevel (int l) { masonryLevel.store (l); apvts.state.setProperty ("masonryLevel", l, nullptr); }
    juce::String roomToText() const;
    bool applyRoomText (const juce::String& text);
    void applyRoom (const sk::room::RoomData&, bool quiet);   // quiet: an edit from another linked instance, no undo step

    juce::AudioProcessorValueTreeState apvts;

    sk::extra::EditorState editorState;
    sk::extra::UserPresets userPresets { "Hollow" };
    // user presets: the room and its features (what the factory presets set), plus Trim, LFE send, Stereo input; not Mix / Preview
    sk::extra::ParamSet presetParams();
    // undo / redo covers every control except the headphone preview
    sk::extra::ParamSet undoParams();
    juce::String paramHelp (const juce::String& id) const;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    std::array<std::atomic<float>*, hp::Count> pv {};
    std::atomic<int> currentPreset { 0 };
    std::atomic<int> outChannels { 8 };
    std::atomic<float> linkDist { 1.0f };   // Masonry's Distance, from the room link
    std::atomic<int> masonryLevel { sk::room::kLevelLower };   // how loud the Masonry before it plays (SkRoomLevel.h): what a linked one last said, else by the age of the session

    std::unique_ptr<hollow::Engine> engine;   // heap only

    float inL[chunk] = {}, inR[chunk] = {}, inAll[numOut][chunk] = {}, fold[2][chunk] = {};
    float eOut[numOut][chunk] = {};

    double fs = 44100.0;
    sk::sa::OutputStage outStage;   // Mix, Output trim, 7.1 / 5.1 / headphone-preview output (SkOutStage.h)

    std::unique_ptr<sk::roomlink::Side> roomSide;   // the live room link with Masonry and Atlas (made last, so it goes first)

public:
    sk::roomlink::Side* roomLink() { return roomSide.get(); }

private:
    std::unique_ptr<sk::sa::PuppetStrings> strings;   // Summoner Link: Puppeteer moves the controls (made last)

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HollowAudioProcessor)
};
