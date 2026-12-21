#pragma once
#include "SummonerKit/SkSafeClose.h"

#include "SummonerKit/SkLicense.h"
#include "SummonerKit/SkLinkHost.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <array>
#include <atomic>
#include <functional>
#include <limits>
#include <memory>
#include <vector>
#include "WarbandDsp.h"
#include "WarbandParams.h"

class WarbandAudioProcessor : public juce::AudioProcessor
{
public:
    static constexpr int envFrames = 512;          // 10 ms per frame: about 5 s of history
    using VoiceView = wb::WarbandDsp::VoiceView;

    WarbandAudioProcessor();
    ~WarbandAudioProcessor() override { dipTimer.stopTimer(); recruitTimer.stopTimer(); sk::closeEditorFirst (*this); }

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Warband"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    // from the settings: the reverb decay or the echo repeats (feedback to -60 dB), plus the army's own delay
    double getTailLengthSeconds() const override
    {
        auto g = [this] (int i) { return raw[(size_t) i] != nullptr ? (double) raw[(size_t) i]->load() : 0.0; };
        const double rev = g (wb::pDecay) * 1.3;
        double echo = 0.0;
        if (g (wb::pEcho) > 0.5)
        {
            const double fb = std::min (g (wb::pEchoFb) / 100.0, 0.8), trip = 2.0 * g (wb::pEchoTime) * 0.001;
            echo = fb < 0.02 ? trip : trip * std::log (1000.0) / std::log (1.0 / fb);
        }
        const double mass = g (wb::pMass) / 100.0;
        // 2.0.1: recruits on Loop talk with no input, so the host must never put the track to sleep
        if (g (wb::pRecruitLoop) > 0.5 && recruitN.load() > 0) return std::numeric_limits<double>::infinity();
        return std::min (60.0, std::max (rev, echo) + g (wb::pTiming) * 0.001 * (1.0 + mass) + g (wb::pDepth) * (1.0 + 0.5 * mass) / 343.0 + 0.5);
    }

    // Host programs: the factory presets (their number never changes).
    int getNumPrograms() override { return wb::kNumPresets; }
    int getCurrentProgram() override { const int i = currentPreset.load(); return juce::isPositiveAndBelow (i, wb::kNumPresets) ? i : 0; }
    void setCurrentProgram (int index) override { if (juce::isPositiveAndBelow (index, wb::kNumPresets)) applyPreset (index); }
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParam; }

    // ---- presets, factory then the user's own (used by the editor) ----
    int  numPresets() const { return wb::kNumPresets + userNames.size(); }
    bool isUserPreset (int index) const { return index >= wb::kNumPresets && index < numPresets(); }
    juce::String presetName (int index) const;
    // A preset switch dips the sound for about 15 ms (the wet only, over 3 ms), changes the settings in the silence and brings it back over 12 ms,
    // so the jumps in delay times, filters and voices are not heard as a click. applyPresetNow is the change itself.
    void applyPreset (int index);
    void applyPresetNow (int index);
    int  getPresetIndex() const { return currentPreset.load(); }
    bool presetIsEdited() const;
    juce::File userPresetFolder() const;
    void refreshUserPresets();
    bool saveUserPreset (const juce::String& name);
    bool deleteUserPreset (int index);

    void reroll();
    void applySpace (int index);   // sets Reverb, Decay, Echo, Echo Time, Echo Feedback, Forest and Air to a space type
    // output check (message thread reads): limiter gain reduction (dB, <= 0), output peak (dBFS), and what folding the front pair to mono costs (dB)
    float getMeterGr() const   { return meterGr.load (std::memory_order_relaxed); }
    float getMeterPeak() const { return meterPeak.load (std::memory_order_relaxed); }
    float getMeterMono() const { return meterMono.load (std::memory_order_relaxed); }
    float getMeterCorr() const { return meterCorr.load (std::memory_order_relaxed); }
    float getParam (int index) const { return raw[(size_t) index]->load(); }
    int getOutputMode() const { return outputMode.load(); }   // sk::OutMode as int

    // Copies the latest per-voice snapshot (returns false if none yet).
    bool copyVoices (std::array<VoiceView, wb::WarbandDsp::NV>& dest) const;

    // Envelope history: frame counter and per-frame input / output peaks.
    int   getEnvFrameCount() const { return envCount.load (std::memory_order_acquire); }
    float getInputEnv (int frame) const  { return inEnv[(size_t) (frame & (envFrames - 1))].load (std::memory_order_relaxed); }
    float getOutputEnv (int frame) const { return outEnv[(size_t) (frame & (envFrames - 1))].load (std::memory_order_relaxed); }

    juce::AudioProcessorValueTreeState apvts;

    // Summoner Link (Puppeteer can modulate every control; host values are never changed)
    static const sk::ParamInfo* linkParams();
    std::unique_ptr<sk::link::LinkSide> link;   // made in the constructor, after apvts
    float linkLvlIn = 0.0f, linkLvlOut = 0.0f;
    void updateTrackProperties (const TrackProperties& props) override { if (link != nullptr) link->setTrack (props); }

    // Licensing (offline keys): unlicensed copies go silent for 5 s every 50 s.
    std::atomic<bool> licensed { false };
    juce::String activateLicense (const juce::String& key)
    {
        const auto err = sk::lic::activate (key, sk::lic::warband);
        if (err.isEmpty()) licensed.store (true);
        return err;
    }
    void recheckLicense() { licensed.store (sk::lic::isLicensed (sk::lic::warband)); }

    // ---- 2.0: Recruits (message thread) ----
    // Up to eight other voices the army can speak with. Loading decodes, trims and levels the file (up to 30 s);
    // the sounds are kept inside the session, so a project opens with its recruits on any computer.
    bool loadRecruit (int slot, const juce::File& file);              // slot -1: the first free one (or the last if all are taken)
    int  loadRecruits (const juce::StringArray& files);               // several at once, into free slots; returns how many
    void removeRecruit (int slot);
    // (2.0.1: every read and write of the sounds holds bankLock: a host may restore a session on another thread)
    bool hasRecruit (int slot) const { const juce::ScopedLock sl (bankLock); return juce::isPositiveAndBelow (slot, wb::kMaxRecruits) && ! sounds[(size_t) slot].empty(); }
    juce::String recruitName (int slot) const { const juce::ScopedLock sl (bankLock); return hasRecruit (slot) ? juce::String (sounds[(size_t) slot].name) : juce::String(); }
    bool recruitEnlisted (int slot) const { const juce::ScopedLock sl (bankLock); return hasRecruit (slot) && sounds[(size_t) slot].enlisted; }
    int  recruitCount() const { const juce::ScopedLock sl (bankLock); int n = 0; for (auto& r : sounds) n += r.empty() ? 0 : 1; return n; }
    int  freeRecruitSlot() const { const juce::ScopedLock sl (bankLock); for (int k = 0; k < wb::kMaxRecruits; ++k) if (sounds[(size_t) k].empty()) return k; return -1; }
    // Enlist: the next phrase on the track becomes a recruit. 0 idle, 1 waiting for you to speak, 2 recording.
    void armEnlist() { dsp.armEnlist(); }
    void cancelEnlist() { dsp.cancelEnlist(); }
    int  enlistState() const { const int e = dsp.enlistState(); return e == 3 ? 2 : e; }
    std::function<void()> onRecruitsChanged;                          // the editor redraws its recruit row
    int  liveVoices() const { return liveVoicesNow.load (std::memory_order_relaxed); }

    float uiScale = 1.15f;                       // the editor's size, remembered with the project
    std::vector<std::vector<float>> undoStack, redoStack;   // Undo / Redo of what you do in the editor
    std::vector<float> undoSnap;

private:
    sk::lic::Nag nag;
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void updateLayout();
    void restartEngine();

    wb::WarbandDsp dsp;
    std::array<std::atomic<float>*, wb::kNumAllParams> raw {};
    juce::AudioParameterBool* bypassParam = nullptr;
    juce::SmoothedValue<float> wetSmooth;
    std::atomic<bool> presetDip { false };
    float dipG = 1.0f, dipDownK = 0.01f, dipUpK = 0.002f;
    struct DipTimer : juce::Timer { std::function<void()> fn; void timerCallback() override { stopTimer(); if (fn) fn(); } } dipTimer;
    int pendingPreset = -1;

    // recruits: the master copy of the sounds (message thread), and the banks handed to the engine
    std::array<wb::RecruitSound, wb::kMaxRecruits> sounds;
    std::array<juce::String, wb::kMaxRecruits> recruitPaths;
    // 2.0.1: each sound converted to the engine's rate, kept until the sound or the rate changes
    std::array<wb::RecruitSound, wb::kMaxRecruits> converted;
    std::array<juce::uint32, wb::kMaxRecruits> soundVersion {}, convertedVersion {};
    std::array<double, wb::kMaxRecruits> convertedRate {};
    struct OwnedBank { std::unique_ptr<wb::RecruitBank> bank; juce::int64 gen = 0; };
    std::vector<OwnedBank> banks;                                     // message thread; freed once the engine has moved on
    mutable juce::CriticalSection bankLock;                                   // a host may restore a session off the message thread
    std::atomic<wb::RecruitBank*> pendingBank { nullptr };
    std::atomic<juce::int64> bankGenInUse { 0 };
    std::atomic<juce::int64> pendingGen { 0 };
    std::atomic<int> recruitN { 0 };                                          // 2.2.1: lock-free count for getTailLengthSeconds
    juce::int64 nextGen = 1;
    std::atomic<int> liveVoicesNow { 24 };
    int enlistCount = 0;
    void rebuildBank();                                               // after any change of the sounds
    void pollRecruits();                                              // the timer: Enlist's take, old banks
    struct RecruitTimer : juce::Timer { std::function<void()> fn; void timerCallback() override { if (fn) fn(); } } recruitTimer;

    std::atomic<int> currentPreset { 0 };
    std::atomic<unsigned int> pendingSeed { 0 };
    std::atomic<int> outputMode { 0 };
    unsigned int currentSeed = 20240917u;
    bool wasPlaying = false;

    // user presets (message thread)
    juce::StringArray userNames;
    std::vector<std::vector<float>> userValues;
    std::vector<unsigned int> userSeeds;
    juce::String currentUserName;

    // channel layout
    int outInternal[sk::MaxOut] = { 0, 1, -1, -1, -1, -1, -1, -1 };
    double inFoldL[sk::MaxOut] = { 1.0 }, inFoldR[sk::MaxOut] = { 0.0, 1.0 };
    int layoutOutCh = 2, layoutInCh = 2;
    bool layoutSurround = false, layoutFoldC = false, layoutMonoSum = false;   // quad / 5.0 render as 5.1; quad folds the centre; LFE only is mono

    // bypass path: dry delayed by the limiter look-ahead
    std::vector<float> dryDelay;
    int dryPos = 0, latency = 0;

    // display feed
    mutable juce::SpinLock viewLock;
    std::array<VoiceView, wb::WarbandDsp::NV> view {};
    bool viewValid = false;
    std::array<std::atomic<float>, envFrames> inEnv {}, outEnv {};
    std::atomic<float> meterGr { 0.0f }, meterPeak { -120.0f }, meterMono { 0.0f }, meterCorr { 1.0f };
    double cLL = 0, cRR = 0, cLR = 0, corrK = 0.9999;
    std::atomic<int> envCount { 0 };
    int hop = 480, hopPos = 0;
    float hopIn = 0.0f, hopOut = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WarbandAudioProcessor)
};
