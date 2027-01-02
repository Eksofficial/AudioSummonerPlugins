#pragma once

// The Warband processor, generalised. A plugin supplies a Traits struct:
//
//   struct Traits
//   {
//       using Dsp  = ...;                 // plain C++ engine (see below)
//       using View = ...;                 // snapshot the map draws from
//       static constexpr int kNumParams = ...;
//       static constexpr bool hasMemory = false;   // true: captured audio is saved with the session
//       static constexpr int kCeilingParam = ...;  // left alone by presets (-1 = none)
//       static constexpr int kKeepParam = ...;     // optional: a second parameter presets leave alone
//       static constexpr int kKeepFirst = ..., kKeepLast = ...;  // optional: a range of parameters presets leave alone (Harbinger's Mute / Solo)
//       static constexpr bool factoryKeeps (int preset, int i);  // optional: what a factory preset leaves alone and a user preset still sets (Trim)
//       static const sk::ParamInfo* params();
//       static const std::vector<sk::Preset>& presets();
//       static const char* name();
//       static double tailSeconds();
//       static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
//   };
//
// Dsp needs: prepare (sr), reset(), regenerate (seed), setParams (const float*),
// setOutput (OutMode, double lfe), process (double inL, double inR, double* out)
// (out = 8 channels: L R C LFE Ls Rs Lsr Rsr), getLatencySamples(),
// fillView (View&) const, command (int). With hasMemory it also needs memSlots(), memSlotCap(),
// memAudio(), memMeta() (3 floats per slot: length, peak, flag),
// memorySwapped(), setCaptureAllowed (bool).
// Optional: instrument (SkInstrument.h): Traits `static constexpr bool isInstrument = true;`
// and Dsp::midiEvent (int type, int channel, int d1, int d2), called at the sample the
// event falls on. The plugin then accepts MIDI and has an audio input only if the host enables it.
// Optional: setTransport (double bpm, double ppq, bool playing), called once
// per block with the host's tempo and position (for tempo-synced engines).
// Optional: setPlayhead (long long samplePos, bool valid), called once per block with the
// host's timeline position (in samples) of the block's first sample; valid = playing or
// recording and the host gave a position (Herald's scanned map).
// Optional: setOffline (bool), before every setParams: the host is bouncing faster than real time (Trim's Check stays out of it).
// Optional: maxLatencySamples(): the engine's latency may change at run time
// (getLatencySamples() is checked every block, never above this); the host
// is told on the message thread.
// Optional: processMulti (const double* in, int numIn, double* out): the engine gets every
// input channel in kit order (L R C LFE Ls Rs Lsr Rsr; numIn = 1, 2, 6 or 8) instead of the
// stereo fold, and process() is not called (Exorcist: per-channel cleanup with linked detection).
// Optional, with processMulti: processFrames (const double* in, int numIn, double* out, int count): the same for a run of up to 32
// samples (8 numbers a sample in both), for engines that are cheaper that way (Atlas).
// Optional: sidechain (const double* sc, int numSc): the plugin gets a second input bus
// "Sidechain" (mono or stereo, the host may disable it) and the engine is handed its samples
// (numSc = 0 when the bus is off) once per sample, just before process() / processMulti();
// the main input is bus 0 alone (Coven: the other layers' audio for sandboxed hosts).
// Optional: std::string saveExtra() const and bool loadExtra (const std::string&):
// engine state of its own (Gauntlet's takes) saved with the session. saveExtra()
// runs on the message thread under memoryLock (the audio thread only try-enters
// it and holds it for the block; UI events wait while it is held). loadExtra()
// stages the state (false: an earlier one is still staged, retried shortly) and
// the engine takes it in at its next setParams().
//   Traits `static constexpr bool kExtraLive = true;`: loadExtra() takes effect at once (not at a block), so what is saved is always the engine's
//   own state, also while the host runs no audio; and the user's own presets carry the extra state too (Conflagration's patch).
//   Optional Dsp::extraEdited (int factoryPreset) -> bool, message thread: the extra state has changed since that preset (the star by its name).
// Optional, for an engine with a step pattern (SkSteps.h, Dsp::pattern()): Traits `static void presetPattern (int factoryPreset, sk::steps::Pattern& p)`
// writes a factory preset's own pattern into p. Choosing a preset then brings its pattern as well as its sound: a factory preset the pattern on show, a
// preset of the user's own all four (saved as "steps"; one from before that leaves the patterns alone). The steps' Undo brings back what was there. A
// session keeps the pattern it was saved with. presetLoads() counts the presets chosen, for a window that follows the pattern's key.
// Optional: Traits `static int startPreset()`: the factory preset a new instance holds (its number; default 0). The engine must start on it.
// Optional, with hasMemory: `using MemPrep = ...; static void prepareMemory (std::vector<float>& audio, const std::vector<float>& meta,
// double sr, MemPrep&); MemPrep& memPrep();`: what the engine wants to know about the sounds, worked out off the audio thread when they are
// staged and swapped in with them (it may touch up the audio; it survives a Lock Randomness restart). A default MemPrep holds no memory.
// Optional, with hasMemory: `static constexpr int kMemTail = n;`: n further numbers a slot, saved with the sounds and never changed by the kit (times in
// seconds stay true at another sample rate). memMeta() then holds 3 floats a slot and after them n a slot (Biome: the files in a tile).
// Optional, with hasMemory: bool readyForSwap(): asked at every block while new sounds wait; false = not yet (the engine is fading out) (Biome).
// Optional: Traits `static constexpr bool kLink = true;` joins the Summoner Link (SkLink.h): Puppeteer can
// modulate the plugin's parameters (the engine gets the modulated values, every 32 samples while a route
// moves it; the host's values are never changed). Optional Dsp `static const char* linkSignalName (int k)`
// and `float linkSignal (int k) const` (k = 0, 1; null name = none) publish two signals of the engine's own
// beside the input and output levels.

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>
#include "SkParams.h"
#include "SkText.h"
#include "SkLinkHost.h"
#include "SkMusterHost.h"
#include "SkBinaural.h"
#include "SkMonitor.h"
#include "SkDistance.h"
#include <cstring>
#include "SkRoomLink.h"
#include "SkSpatial.h"
#include "SkLicense.h"
#include "SkSafeClose.h"
#include <algorithm>
#include <vector>
#include "../SkMotion.h"

namespace sk
{
    // Optional Traits::kKeepParam: a second parameter that presets leave alone (-1 when absent).
    template <class X, class = void> struct KeepParam { static constexpr int value = -1; };
    template <class X> struct KeepParam<X, std::void_t<decltype (X::kKeepParam)>> { static constexpr int value = X::kKeepParam; };

    // Optional Traits::kKeepFirst / kKeepLast: a run of parameters (inclusive) that presets leave alone.
    template <class X, class = void> struct KeepRange { static constexpr int first = 0, last = -1; };
    template <class X> struct KeepRange<X, std::void_t<decltype (X::kKeepFirst), decltype (X::kKeepLast)>> { static constexpr int first = X::kKeepFirst, last = X::kKeepLast; };
    template <class X> constexpr bool presetKeeps (int i) { return i == X::kCeilingParam || i == KeepParam<X>::value || (i >= KeepRange<X>::first && i <= KeepRange<X>::last); }

    // Optional Traits static bool factoryKeeps (int preset, int i): parameters a factory preset leaves alone, while the user's own presets
    // still set them (Trim's level and delay for every channel).
    template <class X, class = void> struct FactoryKeeps { static constexpr bool get (int, int) { return false; } };
    template <class X> struct FactoryKeeps<X, std::void_t<decltype (X::factoryKeeps (0, 0))>> { static constexpr bool get (int p, int i) { return X::factoryKeeps (p, i); } };

    // Opt-in: one plugin with two sides (Reaver: Swing and Spell). Traits `static constexpr int kSideParam` (a choice of two: which side is on),
    // `static int paramSide (int i)` (0 or 1 = the side a parameter belongs to, -1 = both) and `static int presetSide (int factoryPreset)`.
    // A preset then sets its own side's controls and turns that side on, and leaves the other side's alone; each side remembers its preset; the
    // preset menu shows the side that is on first, and its arrows stay on it; undo starts afresh when the side changes; Puppeteer cannot move it.
    // A user preset without the side parameter (saved before the plugin had two) belongs to side 0.
    // A step pattern (Traits presetPattern) belongs to side 0: a preset of side 1 leaves it alone.
    template <class X, class = void> struct TwoSides : std::false_type { static constexpr int param = -1; };
    template <class X> struct TwoSides<X, std::void_t<decltype (X::kSideParam), decltype (X::paramSide (0)), decltype (X::presetSide (0))>> : std::true_type { static constexpr int param = X::kSideParam; };

    // Opt-in: user presets of another plugin that this one took in. Traits `static const char* importsFrom()` (its name and preset folder) and
    // `static const char* importId (const char* id)` (what a parameter of it is called here, null = drop it): the preset menu offers to bring them in.
    // Optional `static void importMore (const juce::XmlElement& in, juce::XmlElement& out)`: writes what a rename cannot (Ono: a language becomes a creature and its tongue).
    template <class X, class = void> struct Imports : std::false_type {};
    template <class X> struct Imports<X, std::void_t<decltype (X::importsFrom()), decltype (X::importId (""))>> : std::true_type {};

    template <class X, class = void> struct ImportsMore : std::false_type {};
    template <class X> struct ImportsMore<X, std::void_t<decltype (X::importMore (std::declval<const juce::XmlElement&>(), std::declval<juce::XmlElement&>()))>> : std::true_type {};

    // Opt-in: Traits `static constexpr bool kClearMemory = true;`: a state saved without a sound (an older version had no memory) empties the memory.
    template <class X, class = void> struct ClearsMemory : std::false_type {};
    template <class X> struct ClearsMemory<X, std::void_t<decltype (X::kClearMemory)>> : std::bool_constant<X::kClearMemory> {};

    //==========================================================================
    // What the shared editor needs from any Summoner Kit processor.
    template <class T, class = void> struct hasHelp : std::false_type {};
    template <class T> struct hasHelp<T, std::void_t<decltype (T::help (0))>> : std::true_type {};

    class SkProcessorBase : public juce::AudioProcessor
    {
    public:
        static constexpr int envFrames = 512;   // 10 ms frames, about 5 s of history
        // the host's tempo and song position (written by the audio thread every block; the game band's SYNC reads them)
        std::atomic<double> hostBpm { 120.0 }, hostPpq { 0.0 }; std::atomic<bool> hostPlaying { false };

        using juce::AudioProcessor::AudioProcessor;

        // Every live instance of this plugin in this process (the message thread uses it; opt-in:
        // Coven's FIX ALL). One list per plugin binary.
        static juce::CriticalSection& liveLock() { static juce::CriticalSection l; return l; }
        static std::vector<SkProcessorBase*>& liveInstances() { static std::vector<SkProcessorBase*> v; return v; }
        static std::vector<SkProcessorBase*> liveSnapshot() { const juce::ScopedLock sl (liveLock()); return liveInstances(); }

        juce::AudioProcessorValueTreeState* state = nullptr;
        float uiScale = sk::kDefaultUiScale;                     // the editor's size, remembered with the project

        // Licensing (offline keys): unlicensed copies work, but go silent for
        // 5 seconds every 50 seconds.
        std::atomic<bool> licensed { false };
        virtual juce::String activateLicense (const juce::String& key) = 0;   // "" = activated
        virtual void recheckLicense() = 0;

        // Undo / Redo of what you do in the editor (not host automation): snapshots
        // of every parameter, taken when a mouse gesture in the editor ends.
        std::vector<std::vector<float>> undoStack, redoStack;
        std::vector<float> undoSnap;

        // (opt-in) whatever a window wants to outlive it, as the stacks above do (Biome: the sounds that Undo can bring back)
        std::shared_ptr<void> windowKeeps;
        std::atomic<unsigned int> memoryLoads { 0 };   // counts the loads of the engine's memory (a window can see that its sounds changed)

        // One line of help for the hover tooltip of each parameter.
        virtual juce::String paramHelp (int index) const { juce::ignoreUnused (index); return {}; }

        virtual const ParamInfo& info (int index) const = 0;
        virtual int numParams() const = 0;
        virtual float getParam (int index) const = 0;
        virtual void setParamFromUi (int index, float plainValue) = 0;   // wraps a gesture

        // Presets as the editor sees them: the factory presets, then the user's own.
        virtual int numPresets() const = 0;
        virtual int numFactoryPresets() const = 0;
        virtual juce::String presetName (int index) const = 0;
        virtual bool isUserPreset (int index) const = 0;
        virtual void applyPreset (int index) = 0;
        virtual int getPresetIndex() const = 0;
        virtual void showPreset (int index) { juce::ignoreUnused (index); }   // the preset named in the window, its values left alone (Undo)
        virtual bool presetIsEdited() const = 0;
        // Opt-in (Traits `static const char* presetGroups()`, one letter per factory preset): the group a factory preset is shown under in the
        // preset menu ('-' above the groups, 'M' Music, 'P' Post and mix, 'G' Game and design; SkPresetMenu.h). 0 = not grouped.
        virtual char presetGroup (int index) const { juce::ignoreUnused (index); return 0; }
        // Opt-in, with presetGroups (Traits `static const char* presetGroupTitle (int n)`, null past the last; its first letter is the group's letter in
        // presetGroups(), then a space, then the heading): headings of the plugin's own, in this order, for the Rite windows' preset chip.
        // A heading that starts with '>' is a submenu.
        virtual juce::StringArray presetGroupTitles() const { return {}; }

        // User presets: files in the plugin's preset folder (message thread only).
        virtual juce::File userPresetFolder() const = 0;
        virtual void refreshUserPresets() = 0;
        virtual bool saveUserPreset (const juce::String& name) = 0;
        virtual bool deleteUserPreset (int index) = 0;

        // Two sides (opt-in, see TwoSides): -1 = the plugin has one
        virtual int side() const { return -1; }
        virtual int presetSideOf (int index) const { juce::ignoreUnused (index); return -1; }
        virtual juce::String sideName (int s) const { juce::ignoreUnused (s); return {}; }
        virtual void setSide (int s) { juce::ignoreUnused (s); }          // from the window: turns a side on
        virtual bool followSide() { return false; }                       // message thread, often: true when the side changed since the last call (whoever changed it)
        // Presets of a plugin this one took in (opt-in, see Imports): how many files are waiting, what it was called, and bring them in (how many came)
        virtual int importablePresets() const { return 0; }
        virtual juce::String importName() const { return {}; }
        virtual int importPresets() { return 0; }

        virtual void reroll() = 0;

        // Shared output parameters (not part of presets): headphones (binaural) and LFE send.
        virtual int headphonesParam() const = 0;
        virtual int lfeParam() const = 0;
        virtual int lockParam() const = 0;   // Lock Randomness: repeatable renders
        // BIN (opt-in, Traits kBinaural): a headphone monitor. On a stereo host the engine runs as if on 7.1 (virtual speakers) and the eight
        // channels are folded to the ears; on a surround host the speakers are folded to the ears. Saved with the session, not a parameter.
        virtual bool binauralOffered() const { return false; }
        // The monitor key (SkMonitor.h): Off, Binaural, Lo/Ro, Lt/Rt, Mono. Any mode but Off runs a stereo track as virtual 7.1.
        void setMonitor (int m) { m = juce::jlimit (0, sk::mon::kModes - 1, m); monitor.store (m); state->state.setProperty ("monitor", m, nullptr); state->state.setProperty ("binaural", m == sk::mon::binaural, nullptr); }
        int getMonitor() const { return monitor.load(); }
        void setBinaural (bool on) { setMonitor (on ? sk::mon::binaural : sk::mon::off); }
        bool getBinaural() const { return monitor.load() != sk::mon::off; }       // true when a stereo track runs as virtual 7.1
        std::atomic<int> monitor { 0 };
        int getOutputMode() const { return outputMode.load(); }   // sk::OutMode as int
        // the game Distance (opt-in, Traits kGameDistance = its parameter; SkDistance.h)
        virtual int gameDistanceParam() const { return -1; }

        void sendCommand (int cmd) { pendingCmd.fetch_or (1 << cmd); }

        // Events from the editor with a few values each (games, live controls).
        // Message thread in, audio thread out, in order (optional Dsp::event).
        struct UiEvent { int type = 0; float a = 0, b = 0, c = 0; };
        bool postEvent (int type, float a = 0.0f, float b = 0.0f, float c = 0.0f)
        {
            const auto w = evFifo.write (1);
            if (w.blockSize1 > 0) { evBuf[(size_t) w.startIndex1] = { type, a, b, c }; return true; }
            if (w.blockSize2 > 0) { evBuf[(size_t) w.startIndex2] = { type, a, b, c }; return true; }
            return false;
        }

        // Summoner Link: how far Puppeteer moves a parameter now (normalised, signed; 0 when not linked) for the
        // knobs' rings, and whether this plugin is linked at all (opt-in, Traits kLink)
        virtual float linkOffset (int index) const { juce::ignoreUnused (index); return 0.0f; }
        virtual bool linkOn() const { return false; }
        // the live room link (opt-in: Traits kRoomLink = true with static roomRead / roomApply; Atlas): null when the plugin has none
        virtual sk::roomlink::Side* roomLink() { return nullptr; }
        // the dice (opt-in: Traits::rollDice, SkRoll.h): roll this machine, and put back what it was before the last roll
        virtual void rollOwn (const sk::roll::Choice&) {}
        virtual void rollUndo() {}
        virtual void playSong (int) {}   // (Traits::playSong, SkSongs.h: its preset, its four patterns; the dice's Undo takes it back)
        virtual void rollForget() {}
        virtual bool rollCanUndo() const { return false; }
        virtual sk::muster::Host* muster() { return nullptr; }         // the Muster (opt-in: Traits kMuster): null when the plugin has none

        int   getEnvFrameCount() const { return envCount.load (std::memory_order_acquire); }
        float getInputEnv (int frame) const  { return inEnv[(size_t) (frame & (envFrames - 1))].load (std::memory_order_relaxed); }
        float getOutputEnv (int frame) const { return outEnv[(size_t) (frame & (envFrames - 1))].load (std::memory_order_relaxed); }

        // Envelope 'ms' milliseconds ago, 0 if unknown.
        float envAgo (float ms, bool output) const
        {
            const int count = getEnvFrameCount();
            const int back = juce::roundToInt (ms / 10.0f);
            if (count <= 0 || back < 0 || back >= envFrames - 2 || back >= count) return 0.0f;
            const int f = count - 1 - back;
            return output ? getOutputEnv (f) : getInputEnv (f);
        }

    protected:
        std::atomic<int> outputMode { 0 };
        std::atomic<int> pendingCmd { 0 };
        juce::MidiBuffer midiMade;                 // SendsMidi only: this block's events
        bool midiFlush = true, midiMuted = false;  // end every key: at the start, after an engine restart, on bypass
        juce::AbstractFifo evFifo { 512 };
        std::array<UiEvent, 512> evBuf {};
        std::array<std::atomic<float>, envFrames> inEnv {}, outEnv {};
        std::atomic<int> envCount { 0 };
    };

    // Does the engine want the host's bar lines? (optional Dsp::setMeter (double lastBarStartPpq, double quartersPerBar), called just before setTransport)
    template <class D, class = void> struct HasMeter : std::false_type {};
    template <class D> struct HasMeter<D, std::void_t<decltype (std::declval<D&>().setMeter (0.0, 4.0))>> : std::true_type {};
    // Does the engine want to know that there is a timeline to follow? (optional Dsp::setHostClock, called after setTransport: true in a
    // host that gives a position, false in the standalone app)
    template <class D, class = void> struct HasHostClock : std::false_type {};
    template <class D> struct HasHostClock<D, std::void_t<decltype (std::declval<D&>().setHostClock (true))>> : std::true_type {};

    // Does the engine want the host's tempo? (optional Dsp::setTransport)
    template <class D, class = void> struct HasTransport : std::false_type {};
    template <class D>
    struct HasTransport<D, std::void_t<decltype (std::declval<D&>().setTransport (120.0, 0.0, false))>> : std::true_type {};

    // Does the engine want the host's timeline position in samples? (optional Dsp::setPlayhead)
    template <class D, class = void> struct HasPlayhead : std::false_type {};
    template <class D>
    struct HasPlayhead<D, std::void_t<decltype (std::declval<D&>().setPlayhead ((long long) 0, false))>> : std::true_type {};

    // Does the engine take editor events? (optional Dsp::event)
    template <class D, class = void> struct HasEvent : std::false_type {};
    template <class D>
    struct HasEvent<D, std::void_t<decltype (std::declval<D&>().event (0, 0.0f, 0.0f, 0.0f))>> : std::true_type {};

    // Is the plugin a licensed product? (optional Traits::product; without one
    // the plugin is free: no key, no dips, no "enter key" button)
    template <class X, class = void> struct HasProduct : std::false_type {};
    template <class X> struct HasProduct<X, std::void_t<decltype (X::product)>> : std::true_type {};

    // Can the engine's latency change while it runs? (optional Dsp::maxLatencySamples)
    template <class D, class = void> struct HasMaxLatency : std::false_type {};
    template <class D>
    struct HasMaxLatency<D, std::void_t<decltype (std::declval<const D&>().maxLatencySamples())>> : std::true_type {};

    // Does the engine want to know when a factory preset is applied? (optional Dsp::presetApplied (int index), message thread;
    // Conflagration loads its starter patch with it)
    template <class D, class = void> struct HasPresetHook : std::false_type {};
    template <class D>
    struct HasPresetHook<D, std::void_t<decltype (std::declval<D&>().presetApplied (0))>> : std::true_type {};

    // Does the engine keep extra state of its own? (optional Dsp::saveExtra() -> std::string,
    // Dsp::loadExtra (const std::string&) -> bool). Saved as the "extra" property of the state
    // tree, read under memoryLock (the audio thread only try-enters it). Engines without both
    // are untouched: every line below that uses it is behind `if constexpr`.
    template <class D, class = void> struct HasExtra : std::false_type {};
    template <class D>
    struct HasExtra<D, std::void_t<decltype (std::string (std::declval<const D&>().saveExtra())),
                                   decltype (bool (std::declval<D&>().loadExtra (std::declval<const std::string&>())))>> : std::true_type {};

    // Is the plugin an instrument? (optional Traits::isInstrument = true, see SkInstrument.h):
    // it accepts MIDI and has no audio input unless the host enables the optional one.
    template <class X, class = void> struct IsInstrument : std::false_type {};
    template <class X> struct IsInstrument<X, std::void_t<decltype (X::isInstrument)>> : std::bool_constant<X::isInstrument> {};
    // Opt-in: a Traits type may declare `static constexpr float kDefaultUiScale = 2.0f;` to open its window larger by default
    // opt-in: Traits::tailFor (const float* values, double bpm): the tail with the settings as they are, instead of tailSeconds() (Horizon's fall is 2 to 30 s)
    template <class X, class = void> struct HasTailFor : std::false_type {};
    template <class X> struct HasTailFor<X, std::void_t<decltype (X::tailFor ((const float*) nullptr, 120.0))>> : std::true_type {};
    // opt-in: Traits `static constexpr bool kLatencyFromParams = true; static int latencyFor (const float* params, double sr);`: the latency depends on
    // parameters, and the host is told the right one before audio runs (prepareToPlay, a loaded session, a change from the window) (Forsaken).
    // The engine gets its parameters once in prepareToPlay for that, right after its own prepare().
    template <class X, class = void> struct LatencyFromParams : std::false_type {};
    template <class X> struct LatencyFromParams<X, std::void_t<decltype (X::kLatencyFromParams)>> : std::bool_constant<X::kLatencyFromParams> {};
    // opt-in: Traits `static constexpr int kLinkKeepFirst = ..., kLinkKeepLast = ...;`: parameters Summoner Link never moves (Forsaken).
    // opt-in: Traits `static bool linkSkips (int param);`: a plugin with more parameters than the link carries (sk::link::kParams) says which it leaves out (Cabal).
    template <class X, class = void> struct LinkSkips : std::false_type {};
    template <class X> struct LinkSkips<X, std::void_t<decltype (X::linkSkips (0))>> : std::true_type {};
    template <class X, class = void> struct LinkKeeps : std::false_type { static constexpr int first = 0, last = -1; };
    template <class X> struct LinkKeeps<X, std::void_t<decltype (X::kLinkKeepFirst), decltype (X::kLinkKeepLast)>> : std::true_type { static constexpr int first = X::kLinkKeepFirst, last = X::kLinkKeepLast; };
    // opt-in: Traits::upgradeState (ValueTree&) fills in what an older session lacks, before it is loaded
    template <class X, class = void> struct HasUpgradeState : std::false_type {};
    template <class X> struct HasUpgradeState<X, std::void_t<decltype (X::upgradeState (std::declval<juce::ValueTree&>()))>> : std::true_type {};

    // opt-in: Traits::upgradePreset (const XmlElement&, float* values): the same for a user preset's file; called once its values are read (each
    // held to the parameter's range of today, a missing one at its default), so that values whose meaning or range changed can be put right (Cataclysm).
    template <class X, class = void> struct HasUpgradePreset : std::false_type {};
    template <class X> struct HasUpgradePreset<X, std::void_t<decltype (X::upgradePreset (std::declval<const juce::XmlElement&>(), std::declval<float*>()))>> : std::true_type {};

    // opt-in: Traits::oldId (const char* id): what a parameter was called in older versions (null when it never changed). Sessions and
    // user presets saved under the old id load into the new one. Never use "bypass", "headphones", "lfe" or "lock" as a plugin's own id: the
    // kit adds parameters with those ids, and a host then moves the kit's one (createLayout checks it).
    template <class X, class = void> struct HasOldId : std::false_type {};
    template <class X> struct HasOldId<X, std::void_t<decltype (X::oldId ((const char*) nullptr))>> : std::true_type {};

    template <class X, class = void> struct HasDefaultUiScale : std::false_type {};
    template <class X> struct HasDefaultUiScale<X, std::void_t<decltype (X::kDefaultUiScale)>> : std::true_type {};

    // Opt-in: an effect whose Traits declare `static constexpr bool kMidiInput = true;` also takes MIDI (sample-accurate, through
    // Dsp::midiEvent) while keeping its audio input; its plugin.cmake sets SUMMONER_MIDI_IN_<Name> so the VST3 asks for MIDI.
    template <class X, class = void> struct TakesMidi : std::false_type {};
    template <class X> struct TakesMidi<X, std::void_t<decltype (X::kMidiInput)>> : std::bool_constant<X::kMidiInput> {};

    // Opt-in: Traits `static constexpr bool kMidiOutput = true;` sends MIDI: Dsp::takeMidi (fn) hands over each block's events as
    // fn (sample offset, status byte, data 1, data 2) on channel 1; its plugin.cmake sets SUMMONER_MIDI_OUT_<Name> (Acolyte).
    template <class X, class = void> struct SendsMidi : std::false_type {};
    template <class X> struct SendsMidi<X, std::void_t<decltype (X::kMidiOutput)>> : std::bool_constant<X::kMidiOutput> {};

    // Opt-in: an engine with `static constexpr bool kRestartsInPlace = true;` and a public `void restart()` (back to the state after prepare() and regenerate(), no allocation) is restarted in place by Lock
    // Randomness and by kSanitizeInput. The kit then keeps no second, clean copy of it (Cabal: the copy would allocate on the audio thread).
    template <class D, class = void> struct HasRestart : std::false_type {};
    template <class D> struct HasRestart<D, std::void_t<decltype (D::kRestartsInPlace)>> : std::bool_constant<D::kRestartsInPlace> {};

    // Opt-in: Traits `static constexpr bool kAftertouch = true;`: midiEvent also gets type 6 (channel pressure: d1 = 0..127) and
    // type 7 (poly aftertouch: d1 = note, d2 = 0..127).
    template <class X, class = void> struct TakesAftertouch : std::false_type {};
    template <class X> struct TakesAftertouch<X, std::void_t<decltype (X::kAftertouch)>> : std::bool_constant<X::kAftertouch> {};

    // Does the engine take MIDI? (optional Dsp::midiEvent (type, channel, d1, d2))
    template <class D, class = void> struct HasMidi : std::false_type {};
    template <class D>
    struct HasMidi<D, std::void_t<decltype (std::declval<D&>().midiEvent (0, 1, 0, 0))>> : std::true_type {};

    // Does the engine take every input channel itself? (optional Dsp::processMulti (in, numIn, out))
    template <class D, class = void> struct HasProcessMulti : std::false_type {};
    template <class D>
    struct HasProcessMulti<D, std::void_t<decltype (std::declval<D&>().processMulti ((const double*) nullptr, 2, (double*) nullptr))>> : std::true_type {};

    // Can the engine take several samples at once? (optional Dsp::processFrames (in, numIn, out, count): 8 numbers a sample in both, the same result as
    // processMulti called count times.) The kit then hands it runs of up to 32 samples, never across a change of parameters. Not used with MIDI or a sidechain.
    template <class D, class = void> struct HasProcessFrames : std::false_type {};
    template <class D>
    struct HasProcessFrames<D, std::void_t<decltype (std::declval<D&>().processFrames ((const double*) nullptr, 2, (double*) nullptr, 1))>> : std::true_type {};

    // Opt-in: a Traits type with `static constexpr bool kAllLayouts = true;` (and an engine with processMulti) takes the host's
    // own layouts, input = output: LFE only, mono, stereo, quad (L R Ls Rs), 5.0, 5.1 and 7.1. Channels are placed by type, not by
    // position, so a quad track is never read as L R C LFE. Every other plugin keeps the layouts it had.
    template <class X, class = void> struct HasAllLayouts : std::false_type {};
    template <class X> struct HasAllLayouts<X, std::void_t<decltype (X::kAllLayouts)>> : std::bool_constant<X::kAllLayouts> {};
    // Opt-in: Traits `static constexpr bool kBinaural = true;` (and an engine with processMulti): the BIN key (see SkProcessorBase::setBinaural).
    template <class X, class = void> struct HasPresetGroups : std::false_type {};
    template <class X> struct HasPresetGroups<X, std::void_t<decltype (X::presetGroups())>> : std::true_type {};
    template <class X, class = void> struct HasGroupTitles : std::false_type {};
    template <class X> struct HasGroupTitles<X, std::void_t<decltype (X::presetGroupTitle (0))>> : std::true_type {};
    template <class X, class = void> struct ExtraLive : std::false_type {};
    template <class X> struct ExtraLive<X, std::void_t<decltype (X::kExtraLive)>> : std::bool_constant<X::kExtraLive> {};
    template <class D, class = void> struct HasExtraEdited : std::false_type {};
    template <class D> struct HasExtraEdited<D, std::void_t<decltype (bool (std::declval<const D&>().extraEdited (0)))>> : std::true_type {};
    template <class X, class = void> struct StartPreset { static int get() { return 0; } };
    template <class X> struct StartPreset<X, std::void_t<decltype (X::startPreset())>> { static int get() { return X::startPreset(); } };
    template <class X, class = void> struct HasBinaural : std::false_type {};
    template <class X> struct HasBinaural<X, std::void_t<decltype (X::kBinaural)>> : std::bool_constant<X::kBinaural> {};
    // Optional Dsp::setLayoutMask (int mask): with kAllLayouts, which kit slots (L R C LFE Ls Rs Lsr Rsr = bits 0 to 7) the host has.
    template <class D, class = void> struct HasLayoutMask : std::false_type {};
    template <class D>
    struct HasLayoutMask<D, std::void_t<decltype (std::declval<D&>().setLayoutMask (0))>> : std::true_type {};

    // State the engine keeps when Lock Randomness restarts it from its clean copy (optional: a type Dsp::Kept, sized
    // like the engine's own, and Dsp::keepSwap (Kept&)). The kit swaps it out before the copy and back after, so
    // nothing is allocated on the audio thread. Engines without it restart whole, as before.
    template <class D, class = void> struct KeptOf { struct type {}; static constexpr bool has = false; };
    template <class D>
    struct KeptOf<D, std::void_t<typename D::Kept>> { using type = typename D::Kept; static constexpr bool has = true; };

    // Does the engine want to know about an offline bounce? (optional Dsp::setOffline (bool), before every setParams)
    template <class D, class = void> struct HasOffline : std::false_type {};
    template <class D> struct HasOffline<D, std::void_t<decltype (std::declval<D&>().setOffline (true))>> : std::true_type {};

    // Does the engine want to know that Lock Randomness or Bypass is on? (optional Dsp::setHostFlags (bool locked, bool bypassed), before every setParams)
    template <class D, class = void> struct HasHostFlags : std::false_type {};
    template <class D> struct HasHostFlags<D, std::void_t<decltype (std::declval<D&>().setHostFlags (true, true))>> : std::true_type {};

    // Does the engine want a call at the end of prepareToPlay, once its saved sounds are back in memory? (optional Dsp::memoryReady(),
    // not on the audio thread: slow work on the sounds, so that a render starts with it done)
    template <class D, class = void> struct HasMemoryReady : std::false_type {};
    template <class D> struct HasMemoryReady<D, std::void_t<decltype (std::declval<D&>().memoryReady())>> : std::true_type {};

    // What the engine knows about its sounds, staged and swapped in with them (optional Dsp::MemPrep, prepareMemory(), memPrep())
    template <class D, class = void> struct MemPrepOf { struct type {}; static constexpr bool has = false; };
    template <class D>
    struct MemPrepOf<D, std::void_t<typename D::MemPrep, decltype (std::declval<D&>().memPrep())>> { using type = typename D::MemPrep; static constexpr bool has = true; };

    // Further numbers a slot in memMeta() (optional Dsp::kMemTail)
    template <class D, class = void> struct MemTail { static constexpr int value = 0; };
    template <class D> struct MemTail<D, std::void_t<decltype (D::kMemTail)>> { static constexpr int value = D::kMemTail; };

    // Does the memory reach only as far as the last slot that holds a sound? (optional Dsp::kMemSparse: the engine's memAudio may then be
    // shorter than memSlots() * memSlotCap(), empty when nothing is loaded, and it must treat a slot past the end as empty)
    template <class D, class = void> struct MemSparse : std::false_type {};
    template <class D> struct MemSparse<D, std::void_t<decltype (D::kMemSparse)>> : std::bool_constant<D::kMemSparse> {};

    // Does the engine fade out before new sounds are swapped in? (optional Dsp::readyForSwap() -> bool)
    template <class D, class = void> struct HasSwapReady : std::false_type {};
    template <class D> struct HasSwapReady<D, std::void_t<decltype (bool (std::declval<D&>().readyForSwap()))>> : std::true_type {};

    // One input channel reaches processMulti / processFrames as a pair (the same sound in slots 0 and 1, numIn = 2) when Dsp::kMonoAsStereo = true, and for
    // every engine with a monitor key. For engines that answer numIn = 1 on out[0] only: a mono track on a stereo output was silent on the right.
    // Engines that write both sides themselves (Atlas, Coven, Herald, Lich, Throng...) do not set it and get numIn = 1.
    template <class D, class = void> struct MonoAsStereo : std::false_type {};
    template <class D> struct MonoAsStereo<D, std::void_t<decltype (D::kMonoAsStereo)>> : std::bool_constant<D::kMonoAsStereo> {};

    // Does the engine take a sidechain input? (optional Dsp::sidechain (sc, numSc)): the plugin
    // then has a second, optional input bus. Engines without it keep the single input bus.
    template <class D, class = void> struct HasSidechain : std::false_type {};
    template <class D>
    struct HasSidechain<D, std::void_t<decltype (std::declval<D&>().sidechain ((const double*) nullptr, 0))>> : std::true_type {};

    // the live room link (opt-in: Traits kRoomLink = true, static void roomRead (SkProcessorBase&, sk::room::RoomData&), static void roomApply (SkProcessorBase&, const sk::room::RoomData&); see SkRoomLink.h)
    template <class X, class = void> struct RoomLinkId { static constexpr int value = 1; };
    template <class X> struct RoomLinkId<X, std::void_t<decltype (X::kRoomLinkId)>> { static constexpr int value = X::kRoomLinkId; };
    template <class X> constexpr int roomLinkFileId() { return RoomLinkId<X>::value; }
    template <class X, class = void> struct RoomLinkDefault { static constexpr bool value = true; };   // Traits kRoomLinkDefaultOn = false: starts unlinked
    template <class X> struct RoomLinkDefault<X, std::void_t<decltype (X::kRoomLinkDefaultOn)>> { static constexpr bool value = X::kRoomLinkDefaultOn; };
    template <class X> constexpr bool roomLinkDefaultOn() { return RoomLinkDefault<X>::value; }
    template <class X, class = void> struct HasRoomLink : std::false_type {};
    template <class X> struct HasRoomLink<X, std::void_t<decltype (X::kRoomLink)>> : std::bool_constant<X::kRoomLink> {};
    // Summoner Link (opt-in: Traits kLink = true; see SkLink.h)
    // Opt-in (Traits `static constexpr bool kSnapToggles = true;`): the plugin's toggles, Headphones and Lock are SnapBool, a parameter that
    // always holds 0 or 1. JUCE's AudioParameterBool keeps whatever value a host writes (0.26, 0.5 ...) while the saved state reads it
    // as 0, so a state restore leaves the toggle where it was (pluginval: "not restored on setStateInformation").
    template <class X, class = void> struct SnapsToggles : std::false_type {};
    template <class X> struct SnapsToggles<X, std::void_t<decltype (X::kSnapToggles)>> : std::bool_constant<X::kSnapToggles> {};
    // Opt-in (Traits `static constexpr bool kSanitizeInput = true;`): a NaN or infinite input sample counts as silence (one such sample from a failing plugin
    // upstream stays in every filter and delay of most engines until the host re-prepares them), and an engine whose output turns non-finite is
    // restarted from its clean copy (the Lock Randomness restart) with silence in its place for that block. Costs one isfinite per input and output sample.
    template <class X, class = void> struct SanitizesInput : std::false_type {};
    template <class X> struct SanitizesInput<X, std::void_t<decltype (X::kSanitizeInput)>> : std::bool_constant<X::kSanitizeInput> {};
    // Opt-in: Traits `static constexpr int kGameDistance = <the plugin's Distance parameter>;` the kit applies SkDistance.h's curve to every output channel
    // after the engine (0 = untouched). Each plugin keeps its own value (it is not shared between plugins or projects).
    // `static constexpr int kGameDistanceCeiling = <the Ceiling parameter, in dB>;` (engines that end in a limiter): the room Distance adds stays under it.
    template <class X, class = void> struct GameDistanceCeiling : std::integral_constant<int, -1> {};
    template <class X> struct GameDistanceCeiling<X, std::void_t<decltype (X::kGameDistanceCeiling)>> : std::integral_constant<int, X::kGameDistanceCeiling> {};
    template <class X, class = void> struct HasGameDistance : std::false_type {};
    template <class X> struct HasGameDistance<X, std::void_t<decltype (X::kGameDistance)>> : std::true_type {};
    template <class X, class = void> struct HasLink : std::false_type {};
    template <class X> struct HasLink<X, std::void_t<decltype (X::kLink)>> : std::bool_constant<X::kLink> {};
    // The Muster (opt-in: Traits kMuster, a kind of machine; see SkMuster.h): plugins with a step pattern that play together
    template <class X, class = void> struct HasMuster : std::false_type {};
    template <class X> struct HasMuster<X, std::void_t<decltype (X::kMuster)>> : std::true_type {};
    template <class X, class = void> struct HasDice : std::false_type {};
    template <class X> struct HasDice<X, std::void_t<decltype (&X::rollDice)>> : std::true_type {};
    template <class X, class = void> struct HasSong : std::false_type {};
    template <class X> struct HasSong<X, std::void_t<decltype (&X::playSong)>> : std::true_type {};
    template <class X, class = void> struct HasPresetPattern : std::false_type {};
    template <class X> struct HasPresetPattern<X, std::void_t<decltype (&X::presetPattern)>> : std::true_type {};
    // static float windowStrike (int event, float b): the velocity of a kick (or a falling roof) played from the window, which the others hear; else 0
    template <class X, class = void> struct HasWindowStrike : std::false_type {};
    template <class X> struct HasWindowStrike<X, std::void_t<decltype (&X::windowStrike)>> : std::true_type {};
    template <class X, class = void> struct HasStepLead : std::false_type {};
    template <class X> struct HasStepLead<X, std::void_t<decltype (double (std::declval<const X&>().stepLead()))>> : std::true_type {};
    template <class X, class = void> struct HasNudge : std::false_type {};
    template <class X> struct HasNudge<X, std::void_t<decltype (std::declval<X&>().nudge (1.0))>> : std::true_type {};
    // Optional (with kLink): static void linkBeat (Dsp&, juce::AudioProcessorValueTreeState&, uint64_t id, uint64_t origin, const juce::String& track),
    // on the message thread about four times a second: this instance's link id and its track's name, for an engine that finds its
    // siblings by them (Chisel's Make room). It may touch only what the engine makes safe against the audio thread.
    template <class X, class D, class S, class = void> struct HasLinkBeat : std::false_type {};
    template <class X, class D, class S>
    struct HasLinkBeat<X, D, S, std::void_t<decltype (X::linkBeat (std::declval<D&>(), std::declval<S&>(), uint64_t (0), uint64_t (0), std::declval<const juce::String&>()))>> : std::true_type {};
    template <class D, class = void> struct HasLinkSignals : std::false_type {};
    template <class D>
    struct HasLinkSignals<D, std::void_t<decltype (D::linkSignalName (0)), decltype (float (std::declval<const D&>().linkSignal (0)))>> : std::true_type {};

    // Opt-in for a renamed plugin: Traits `static const char* oldName() { return "Reckoner"; }`: sessions saved under the old name load, its user presets
    // are read, and an existing user preset folder of the old name stays in use (nothing is moved on disk).
    template <class X, class = void> struct HasOldName : std::false_type {};
    template <class X> struct HasOldName<X, std::void_t<decltype (X::oldName())>> : std::true_type {};
    template <class X> bool isOldName (const juce::String& n)
    {
        if constexpr (HasOldName<X>::value) return n == X::oldName();
        else { juce::ignoreUnused (n); return false; }
    }

    template <class X> bool licensedFor()
    {
        if constexpr (HasProduct<X>::value) return sk::lic::isLicensed (X::product);
        else return true;
    }

    //==========================================================================
    // A toggle that always holds 0 or 1 (see SnapsToggles).
    class SnapBool : public juce::RangedAudioParameter
    {
    public:
        SnapBool (const juce::ParameterID& id, const juce::String& name, bool def, bool automatable)
            : juce::RangedAudioParameter (id, name, juce::AudioProcessorParameterWithIDAttributes().withAutomatable (automatable)),
              value (def ? 1.0f : 0.0f), defaultValue (def ? 1.0f : 0.0f) {}
        const juce::NormalisableRange<float>& getNormalisableRange() const override { return range; }
        float getValue() const override { return value.load(); }
        void setValue (float n) override { value.store (n >= 0.5f ? 1.0f : 0.0f); }
        float getDefaultValue() const override { return defaultValue; }
        int getNumSteps() const override { return 2; }
        bool isDiscrete() const override { return true; }
        bool isBoolean() const override { return true; }
        juce::String getText (float n, int) const override { return n >= 0.5f ? "On" : "Off"; }
        float getValueForText (const juce::String& t) const override
        {
            const auto s = t.trim().toLowerCase();
            return (s == "on" || s == "1" || s == "true" || s == "yes") ? 1.0f : 0.0f;
        }
    private:
        juce::NormalisableRange<float> range { 0.0f, 1.0f, 1.0f };
        std::atomic<float> value;
        float defaultValue;
    };

    // A choice whose list grew after release (sk::choiceGrown): its old choices keep their places on a host's lane.
    class GrownChoice : public juce::RangedAudioParameter
    {
    public:
        GrownChoice (const juce::ParameterID& id, const ParamInfo& p, const juce::StringArray& choices)
            : juce::RangedAudioParameter (id, p.name, juce::AudioProcessorParameterWithIDAttributes().withAutomatable (p.automatable)), names (choices), had (p.grownFrom),
              range (0.0f, (float) (choices.size() - 1),
                     [h = p.grownFrom, n = choices.size()] (float, float, float place) { return (float) grownIndex (h, n, place); },
                     [h = p.grownFrom] (float, float, float index) { return (float) grownPlace (h, index); },
                     [] (float lo, float hi, float v) { return juce::jlimit (lo, hi, std::round (v)); }),
              value ((float) grownPlace (p.grownFrom, p.def)), defaultValue ((float) grownPlace (p.grownFrom, p.def)) {}
        const juce::NormalisableRange<float>& getNormalisableRange() const override { return range; }
        float getValue() const override { return value.load(); }
        void setValue (float n) override { value.store ((float) grownPlace (had, grownIndex (had, names.size(), n))); }
        float getDefaultValue() const override { return defaultValue; }
        int getNumSteps() const override { return 2 * had - 1; }
        bool isDiscrete() const override { return true; }
        juce::String getText (float n, int) const override { return names[grownIndex (had, names.size(), n)]; }
        float getValueForText (const juce::String& t) const override { const int i = names.indexOf (t.trim(), true); return i >= 0 ? (float) grownPlace (had, i) : defaultValue; }
    private:
        const juce::StringArray names; const int had;
        juce::NormalisableRange<float> range;
        std::atomic<float> value;
        const float defaultValue;
    };

    template <class T>
    class SkProcessor : public SkProcessorBase
    {
    public:
        using Dsp  = typename T::Dsp;
        using View = typename T::View;
        static constexpr int N = T::kNumParams;

        SkProcessor()
            : SkProcessorBase (makeBuses()),
              apvts (*this, nullptr, juce::Identifier (juce::String (T::name()).removeCharacters (" ")), createLayout())
        {
            { const juce::ScopedLock sl (liveLock()); liveInstances().push_back (this); }
            licensed.store (licensedFor<T>());
            if constexpr (HasDefaultUiScale<T>::value) uiScale = T::kDefaultUiScale;
            state = &apvts;
            if constexpr (TwoSides<T>::value) otherPreset = firstPresetOf (1);
            for (int i = 0; i < N + 3; ++i)
                raw[(size_t) i] = apvts.getRawParameterValue (info (i).id);
            refreshUserPresets();
            bypassParam = dynamic_cast<juce::RangedAudioParameter*> (apvts.getParameter ("bypass"));
            for (auto& e : inEnv)  e.store (0.0f);
            for (auto& e : outEnv) e.store (0.0f);
            seed = (unsigned int) juce::Random::getSystemRandom().nextInt (0x7fffffff) | 1u;
            if constexpr (HasLink<T>::value)
            {
                static const char* sigNames[2] = { nullptr, nullptr };
                int nSig = 0;
                if constexpr (HasLinkSignals<Dsp>::value)
                    for (int k = 0; k < 2; ++k)
                        if (const char* nm = Dsp::linkSignalName (k)) sigNames[nSig++] = nm;
                std::vector<int16_t> pick;
                if constexpr (LinkSkips<T>::value) for (int i = 0; i < N; ++i) if (! T::linkSkips (i)) pick.push_back ((int16_t) i);
                linkSide = std::make_unique<sk::link::LinkSide> (*this, apvts, T::name(), T::params(), N, sigNames, nSig, pick);
                if constexpr (HasLinkBeat<T, Dsp, juce::AudioProcessorValueTreeState>::value)
                    linkSide->onBeat = [this] { T::linkBeat (dsp, apvts, linkSide->target.linkId(), linkSide->origin(), linkSide->track()); };
            }
            if constexpr (HasMuster<T>::value) musterSide = std::make_unique<sk::muster::Host> (*this, apvts, dsp.pattern(), T::kMuster, T::params(), T::kMusterShared);
            if constexpr (HasMuster<T>::value && HasDice<T>::value)
                musterSide->other = [this] (int what, int a, float x)
                {
                    auto* m = musterSide->side.self(); if (m == nullptr) return;
                    if (what == sk::muster::oBack) rollUndo();
                    else if (what == sk::muster::oSong) { if (m->in.load() != 0 && m->lock.load() == 0) playSong (a); else rollForget(); }
                    else if (what == sk::muster::oRoll)
                    {
                        const int code = juce::roundToInt (x);
                        if (m->in.load() != 0 && m->lock.load() == 0) rollOwn ({ code % 16, code / 16, (std::uint32_t) a }); else rollForget();
                    }
                };
            if constexpr (HasRoomLink<T>::value)
                roomSide = std::make_unique<sk::roomlink::Side> (apvts.state, [this] (sk::room::RoomData& r) { T::roomRead (*this, r); },
                                                                 [this] (const sk::room::RoomData& r) { T::roomApply (*this, r); }, roomLinkFileId<T>(), roomLinkDefaultOn<T>());
        }

        ~SkProcessor() override
        {
            sk::closeEditorFirst (*this);
            const juce::ScopedLock sl (liveLock());
            auto& v = liveInstances();
            v.erase (std::remove (v.begin(), v.end(), static_cast<SkProcessorBase*> (this)), v.end());
        }

        static BusesProperties makeBuses()
        {
            auto b = BusesProperties()
                         .withInput  ("Input",  juce::AudioChannelSet::stereo(), ! IsInstrument<T>::value)
                         .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
            if constexpr (HasSidechain<typename T::Dsp>::value)
                b = b.withInput ("Sidechain", juce::AudioChannelSet::stereo(), true);
            return b;
        }

        // Input channels of the main bus (a sidechain bus, if any, is not counted).
        int mainInputChannels() const
        {
            if constexpr (HasSidechain<Dsp>::value) return getMainBusNumInputChannels();
            else return getTotalNumInputChannels();
        }

        //======================================================================
        void prepareToPlay (double sampleRate, int) override
        {
            if constexpr (SendsMidi<T>::value) { midiMade.ensureSize (8192); midiFlush = true; }
            nag.prepare (sampleRate);
            std::vector<float> keepAudio, keepMeta;
            if constexpr (T::hasMemory)
            {
                // keep what was captured across a sample-rate / buffer change, and a load the audio thread has not taken in yet
                if (prepared) exportMemory (keepAudio, keepMeta, currentSr, true);
            }

            currentSr = sampleRate;
            dsp.prepare (sampleRate);
            dsp.regenerate (seed);
            prepared = true;

            // a clean copy of the engine: Lock Randomness restarts from it on every play
            if constexpr (! HasRestart<Dsp>::value)
            {
            pristine = std::make_unique<Dsp>();
            pristine->prepare (sampleRate);
            pristine->regenerate (seed);
            }
            if constexpr (T::hasMemory && ! HasRestart<Dsp>::value)
            {
                std::vector<float>().swap (pristine->memAudio());   // captured audio is never copied
                std::vector<float>().swap (pristine->memMeta());
                memHoldA.clear(); memHoldA.shrink_to_fit();
                memHoldM.clear(); memHoldM.shrink_to_fit();
                if constexpr (MemPrepOf<Dsp>::has) { pristine->memPrep() = typename MemPrepOf<Dsp>::type(); prepHold = typename MemPrepOf<Dsp>::type(); }
            }
            wasPlaying = false;
            restartPending = false;

            if constexpr (T::hasMemory)
            {
                std::unique_ptr<std::pair<std::vector<float>, std::vector<float>>> p;
                {
                    const juce::SpinLock::ScopedLockType lock (memoryLock);
                    p = std::move (pendingPacked);
                }
                if (p != nullptr)                unpackTo (p->first, p->second, sampleRate);
                else if (! keepMeta.empty())     unpackTo (keepAudio, keepMeta, sampleRate);

                const juce::SpinLock::ScopedLockType lock (memoryLock);
                if (stagedReady.exchange (false))
                {
                    std::swap (dsp.memAudio(), stagedAudio);
                    std::swap (dsp.memMeta(), stagedMeta);
                    if constexpr (MemPrepOf<Dsp>::has) std::swap (dsp.memPrep(), stagedPrep);
                    dsp.memorySwapped();
                }
                if constexpr (HasMemoryReady<Dsp>::value) dsp.memoryReady();
            }

            if constexpr (LatencyFromParams<T>::value) { float v[N]; for (int i = 0; i < N; ++i) v[i] = raw[(size_t) i]->load(); dsp.setParams (v); }
            latency = dsp.getLatencySamples();
            setLatencySamples (latency);
            int maxLat = latency;
            if constexpr (HasMaxLatency<Dsp>::value) maxLat = juce::jmax (latency, dsp.maxLatencySamples());
            dryDelay.assign ((size_t) (sk::MaxOut * (maxLat + 1)), 0.0f);
            updateLayout();
            dryPos = 0;
            wetSmooth.reset (sampleRate, 0.02);
            presetDip.prepare (sampleRate);
            wetSmooth.setCurrentAndTargetValue (bypassParam != nullptr && bypassParam->getValue() >= 0.5f ? 0.0f : 1.0f);
            binHead.prepare (sampleRate);
            distStage.prepare (sampleRate);
            hop = juce::jmax (1, (int) (sampleRate / 100.0));
            hopPos = 0;
            viewDue = 0;
        }

        void releaseResources() override {}

        bool isBusesLayoutSupported (const BusesLayout& layouts) const override
        {
            if constexpr (HasAllLayouts<T>::value)
            {
                using CS = juce::AudioChannelSet;
                CS lfe; lfe.addChannel (CS::LFE);
                const auto& i = layouts.getMainInputChannelSet();
                if (layouts.getMainOutputChannelSet() != i) return false;
                return i == lfe || i == CS::mono() || i == CS::stereo() || i == CS::quadraphonic()
                    || i == CS::create5point0() || i == CS::create5point1() || i == CS::create7point1();
            }
            const auto& out = layouts.getMainOutputChannelSet();
            const auto& in  = layouts.getMainInputChannelSet();
            const bool outOk = out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::create5point1()
                            || out == juce::AudioChannelSet::create7point1();
            // quad (L R Ls Rs), 5.0 and an LFE-only track: input = output, placed by channel type (never read as L R C LFE)
            juce::AudioChannelSet lfeOnly; lfeOnly.addChannel (juce::AudioChannelSet::LFE);
            const bool extra = ! IsInstrument<T>::value && in == out
                            && (in == juce::AudioChannelSet::quadraphonic() || in == juce::AudioChannelSet::create5point0() || in == lfeOnly);
            const bool inOk = (IsInstrument<T>::value && in.isDisabled())
                           || in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo()
                           || in == juce::AudioChannelSet::create5point1() || in == juce::AudioChannelSet::create7point1();
            if constexpr (HasSidechain<Dsp>::value)
            {
                if (layouts.inputBuses.size() > 1)
                {
                    const auto& sc = layouts.getChannelSet (true, 1);
                    if (! (sc.isDisabled() || sc == juce::AudioChannelSet::mono() || sc == juce::AudioChannelSet::stereo())) return false;
                }
            }
            return extra || (outOk && inOk);
        }

        void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override
        {
            juce::ScopedNoDenormals noDenormals;
            const int n = buffer.getNumSamples();
            const int inCh = mainInputChannels();
            if (n < 1 || buffer.getNumChannels() < 1 || ! prepared)
                return;

            bool memLocked = false;
            if constexpr (lockAudio)
                memLocked = memoryLock.tryEnter();
            if constexpr (T::hasMemory)
            {
                bool take = memLocked;
                if constexpr (HasSwapReady<Dsp>::value) take = memLocked && stagedReady.load() && dsp.readyForSwap();   // (it fades out first)
                if (take && stagedReady.exchange (false))
                {
                    std::swap (dsp.memAudio(), stagedAudio);
                    std::swap (dsp.memMeta(), stagedMeta);
                    if constexpr (MemPrepOf<Dsp>::has) std::swap (dsp.memPrep(), stagedPrep);
                    dsp.memorySwapped();
                }
            }

            if (const auto s = pendingSeed.exchange (0u); s != 0u)
            {
                seed = s;
                dsp.regenerate (s);
            }

            // Lock Randomness: every time playback starts, start from exactly the same state,
            // so the same passage renders the same way every time.
            const bool locked = raw[(size_t) (N + 2)]->load() > 0.5f;
            bool playing = false;
            double bpm = 120.0, ppq = 0.0;
            if (auto* ph = getPlayHead())
                if (const auto pos = ph->getPosition())
                {
                    playing = pos->getIsPlaying();
                    if (const auto b = pos->getBpm(); b && std::isfinite (*b) && *b > 0.0) bpm = *b;   // a host without a tempo may say 0: 120 then
                    if (const auto q = pos->getPpqPosition(); q && std::isfinite (*q)) ppq = *q;
                }
            hostBpm.store (bpm, std::memory_order_relaxed); hostPpq.store (ppq, std::memory_order_relaxed); hostPlaying.store (playing, std::memory_order_relaxed);
            // (before setTransport() and setPlayhead(): the restart puts back an engine that has not heard them, and its first block would run at the default tempo from bar 1)
            if (locked && playing && ! wasPlaying) restartPending = true;
            wasPlaying = playing;
            if (restartPending && (! lockAudio || memLocked))
            {
                if constexpr (T::hasMemory && HasSwapReady<Dsp>::value)
                    if (stagedReady.exchange (false))   // sounds still waiting for the fade: the locked play starts with them
                    {
                        std::swap (dsp.memAudio(), stagedAudio);
                        std::swap (dsp.memMeta(), stagedMeta);
                        if constexpr (MemPrepOf<Dsp>::has) std::swap (dsp.memPrep(), stagedPrep);
                    }
                restartEngine();
                midiFlush = true;
                if constexpr (HasGameDistance<T>::value) distStage.reset();   // its room is part of the sound: without this a locked render began with the last one's tail
                restartPending = false;
            }
            if constexpr (HasMuster<T>::value)
            {   // (before setTransport(): the steps start where the others are)
                double lead = 0.0; if constexpr (HasStepLead<Dsp>::value) lead = dsp.stepLead();
                musterSide->side.begin (dsp.pattern(), lead, currentSr, bpm, ppq, playing, n, juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks()));
                for (const auto m : midi)
                    if (const auto q = m.getMessage(); q.isNoteOn())
                    {
                        const int at = juce::jlimit (0, n - 1, m.samplePosition); musterSide->side.playedAt (at);
                        if (T::kMuster == sk::muster::kKick) musterSide->side.struckAt (at, q.getFloatVelocity());
                        if (T::kMuster == sk::muster::kWall && (q.getNoteNumber() == 41 || q.getNoteNumber() == 42)) musterSide->side.shutAt (at);
                    }
            }
            if constexpr (HasMeter<Dsp>::value)
            {
                double start = 0.0, length = 4.0;
                if (auto* ph = getPlayHead())
                    if (const auto pos = ph->getPosition())
                    {
                        if (const auto ts = pos->getTimeSignature()) if (ts->numerator > 0 && ts->denominator > 0) length = 4.0 * ts->numerator / ts->denominator;
                        if (const auto b = pos->getPpqPositionOfLastBarStart()) start = *b;
                    }
                dsp.setMeter (start, length);
            }
            if constexpr (HasTransport<Dsp>::value)
                dsp.setTransport (bpm, ppq, playing);
            if constexpr (HasHostClock<Dsp>::value)
            {
                bool clock = false;
                if (wrapperType != wrapperType_Standalone)
                    if (auto* ph = getPlayHead()) clock = ph->getPosition().hasValue();
                dsp.setHostClock (clock);
            }
            if constexpr (HasPlayhead<Dsp>::value)
            {
                long long samplePos = 0; bool posValid = false;
                if (auto* ph = getPlayHead())
                    if (const auto pos = ph->getPosition())
                        if (const auto t = pos->getTimeInSamples())
                        {
                            samplePos = (long long) *t;
                            posValid = pos->getIsPlaying() || pos->getIsRecording();
                        }
                dsp.setPlayhead (samplePos, posValid);
            }

            if (const int cmds = pendingCmd.exchange (0); cmds != 0)
                for (int c = 0; c < 31; ++c)
                    if (cmds & (1 << c)) dsp.command (c);

            if constexpr (HasEvent<Dsp>::value)
            {
                // an engine with extra state: its edits wait (in the queue) while the state is being saved
                const int n = (HasExtra<Dsp>::value && ! memLocked) ? 0 : evFifo.getNumReady();
                if (n > 0)
                {
                    const auto r = evFifo.read (n);
                    auto take = [this] (int at) { const auto& e = evBuf[(size_t) at]; dsp.event (e.type, e.a, e.b, e.c); heardFromWindow (e.type, e.b); };
                    for (int i = 0; i < r.blockSize1; ++i) take (r.startIndex1 + i);
                    for (int i = 0; i < r.blockSize2; ++i) take (r.startIndex2 + i);
                }
            }

            float v[N];
            for (int i = 0; i < N; ++i) v[i] = raw[(size_t) i]->load();
            // Summoner Link: a modulated plugin's engine gets the host's values plus Puppeteer's offsets
            [[maybe_unused]] float vMod[N > 0 ? N : 1];
            [[maybe_unused]] bool linked = false;
            if constexpr (HasLink<T>::value)
                if (linkSide != nullptr)
                {
                    linked = linkSide->target.beginBlock (currentSr, playing, bpm, ppq);
                    if (linked) linkSide->target.modulate (v, vMod, 0);
                    if constexpr (TwoSides<T>::value) if (linked) vMod[TwoSides<T>::param] = v[TwoSides<T>::param];
                    if constexpr (LinkKeeps<T>::value) if (linked) for (int k = LinkKeeps<T>::first; k <= LinkKeeps<T>::last; ++k) vMod[k] = v[k];
                }
            if constexpr (HasOffline<Dsp>::value)
                dsp.setOffline (isNonRealtime());
            if constexpr (HasHostFlags<Dsp>::value)
                dsp.setHostFlags (locked, bypassParam != nullptr && bypassParam->getValue() >= 0.5f);
            dsp.setParams (linked ? vMod : v);
            if constexpr (HasExtra<Dsp>::value)
            {
                // setParams() takes in a state staged by loadExtra(): from now on saveExtra() says it
                if (memLocked && extraState.load() == 1) extraState.store (0);
            }
            if constexpr (HasMaxLatency<Dsp>::value)
            {
                const int nl = juce::jlimit (0, juce::jmax (0, (int) dryDelay.size() / sk::MaxOut - 1), dsp.getLatencySamples());
                if (nl != latency)
                {
                    // the bypass path follows at once; the host hears about it on the message thread
                    latency = nl;
                    std::fill (dryDelay.begin(), dryDelay.end(), 0.0f);
                    dryPos = 0;
                    latencyNotifier.triggerAsyncUpdate();
                }
            }
            wetSmooth.setTargetValue (bypassParam != nullptr && bypassParam->getValue() >= 0.5f ? 0.0f : 1.0f);
            if (dipRequest.exchange (false) && sk::motion::kMaster) presetDip.trigger();   // a preset was chosen: a 20 ms dip hides the jump

            if constexpr (T::hasMemory)
                dsp.setCaptureAllowed (memLocked && ! locked);   // locked: the captured material stays as it is

            if (getTotalNumOutputChannels() != layoutOutCh || inCh != layoutInCh) updateLayout();
            const int outCh = juce::jmin (layoutOutCh, buffer.getNumChannels());
            sk::OutMode mode = sk::OutMode::stereo;
            if (outCh >= 8) mode = sk::OutMode::surround71;
            else if (outCh >= 6 || layoutSurround) mode = sk::OutMode::surround51;
            else if (raw[(size_t) (N)]->load() > 0.5f) mode = sk::OutMode::binaural;
            outputMode.store ((int) mode);
            dsp.setOutput (mode, raw[(size_t) (N + 1)]->load() / 100.0);

            float* ch[sk::MaxOut] = {};
            for (int c = 0; c < juce::jmin (buffer.getNumChannels(), sk::MaxOut); ++c) ch[c] = buffer.getWritePointer (c);
            const int dn = latency + 1;
            const int inUse = juce::jmin (inCh, sk::MaxOut);
            const bool isLicensedNow = licensed.load (std::memory_order_relaxed);

            // the sidechain bus (engines with Dsp::sidechain): its channels follow the main input's
            [[maybe_unused]] const float* scCh[2] = { nullptr, nullptr };
            [[maybe_unused]] int scN = 0;
            if constexpr (HasSidechain<Dsp>::value)
            {
                if (getBusCount (true) > 1)
                    if (auto* bus = getBus (true, 1); bus != nullptr && bus->isEnabled())
                    {
                        const int first = getChannelIndexInProcessBlockBuffer (true, 1, 0);
                        scN = juce::jmin (2, bus->getNumberOfChannels(), juce::jmax (0, buffer.getNumChannels() - first));
                        for (int c = 0; c < scN; ++c) scCh[c] = buffer.getReadPointer (first + c);
                    }
            }

            [[maybe_unused]] auto midiIt = midi.begin();
            [[maybe_unused]] const auto midiEnd = midi.end();

            [[maybe_unused]] float linkPkIn = 0.0f, linkPkOut = 0.0f;
            [[maybe_unused]] double distT = 0.0, distCeil = 0.0;
            if constexpr (GameDistanceCeiling<T>::value >= 0) distCeil = sk::dbToLin ((double) (linked ? vMod : v)[GameDistanceCeiling<T>::value]);
            if constexpr (HasGameDistance<T>::value) distT = juce::jlimit (0.0, 1.0, (double) (linked ? vMod : v)[T::kGameDistance] / 100.0);
            // engines with processFrames: the run of samples in work (see below)
            constexpr bool kFrames = HasProcessFrames<Dsp>::value && HasProcessMulti<Dsp>::value && ! HasSidechain<Dsp>::value
                                     && ! ((IsInstrument<T>::value || TakesMidi<T>::value) && HasMidi<Dsp>::value);
            constexpr int kRun = 32;
            static_assert (! HasLink<T>::value || sk::link::kSub % kRun == 0, "a run may not cross a modulation step");
            [[maybe_unused]] double frIn[kFrames ? kRun * sk::MaxOut : 1], frOut[kFrames ? kRun * sk::MaxOut : 1];
            for (int i = 0; i < n; ++i)
            {
                if constexpr (HasLink<T>::value)
                    if (linked && i > 0 && (i % sk::link::kSub) == 0)
                    {
                        linkSide->target.modulate (v, vMod, i);
                        if constexpr (TwoSides<T>::value) vMod[TwoSides<T>::param] = v[TwoSides<T>::param];
                        if constexpr (LinkKeeps<T>::value) for (int k = LinkKeeps<T>::first; k <= LinkKeeps<T>::last; ++k) vMod[k] = v[k];
                        dsp.setParams (vMod);
                        if constexpr (HasGameDistance<T>::value) distT = juce::jlimit (0.0, 1.0, (double) vMod[T::kGameDistance] / 100.0);
                        if constexpr (GameDistanceCeiling<T>::value >= 0) distCeil = sk::dbToLin ((double) vMod[GameDistanceCeiling<T>::value]);
                    }
                [[maybe_unused]] float together = 1.0f;   // (the Muster, before the keys: a hit on the sample of a stop is heard)
                if constexpr (HasMuster<T>::value)
                {
                    auto& side = musterSide->side; together = side.tick(); if (side.stops()) dsp.event (Dsp::evPanic, 0.0f, 0.0f, 0.0f);
                    if constexpr (HasNudge<Dsp>::value) if (const float s = side.shaken(); s > 0.0f) dsp.nudge (s);
                }
                if constexpr ((IsInstrument<T>::value || TakesMidi<T>::value) && HasMidi<Dsp>::value)
                {
                    // MIDI reaches the engine at the sample it falls on
                    while (midiIt != midiEnd && (*midiIt).samplePosition <= i)
                    {
                        const auto m = (*midiIt).getMessage();
                        const int c = m.getChannel();
                        if (m.isNoteOn())                dsp.midiEvent (1, c, m.getNoteNumber(), m.getVelocity());
                        else if (m.isNoteOff())          dsp.midiEvent (2, c, m.getNoteNumber(), m.getVelocity());
                        else if (m.isAllNotesOff() || m.isAllSoundOff()) dsp.midiEvent (3, c, 0, 0);
                        else if (m.isController())       dsp.midiEvent (4, c, m.getControllerNumber(), m.getControllerValue());
                        else if (m.isPitchWheel())       dsp.midiEvent (5, c, m.getPitchWheelValue(), 0);
                        if constexpr (TakesAftertouch<T>::value)
                        {
                            if (m.isChannelPressure())   dsp.midiEvent (6, c, m.getChannelPressureValue(), 0);
                            else if (m.isAftertouch())   dsp.midiEvent (7, c, m.getNoteNumber(), m.getAfterTouchValue());
                        }
                        ++midiIt;
                    }
                }
                float in[sk::MaxOut] = {};
                for (int c = 0; c < inUse; ++c) in[c] = ch[c][i];
                if constexpr (SanitizesInput<T>::value)
                    for (int c = 0; c < inUse; ++c) if (! std::isfinite (in[c])) in[c] = 0.0f;
                if (inUse == 1) in[1] = in[0];

                if constexpr (HasSidechain<Dsp>::value)
                {
                    double sc[2] = { scN > 0 ? (double) scCh[0][i] : 0.0, scN > 1 ? (double) scCh[1][i] : 0.0 };
                    if constexpr (SanitizesInput<T>::value) for (auto& s : sc) if (! std::isfinite (s)) s = 0.0;
                    dsp.sidechain (sc, scN);
                }
                double out[sk::MaxOut] = {};   // cleared: an engine that writes only left and right leaves the other channels silent, not whatever was in memory
                if constexpr (HasProcessMulti<Dsp>::value)
                {
                    // every input channel, in the engine's order
                    double inK[sk::MaxOut] = {};
                    for (int c = 0; c < inUse; ++c) if (inKit[c] >= 0) inK[inKit[c]] = in[c];
                    const int monMode = HasBinaural<T>::value ? monitor.load (std::memory_order_relaxed) : 0;
                    const bool bin = monMode != sk::mon::off;
                    if (monMode != lastMonitor) { binHead.reset(); lastMonitor = monMode; }
                    constexpr bool kPair = (HasBinaural<T>::value || MonoAsStereo<Dsp>::value) && ! HasAllLayouts<T>::value;
                    const bool pair = kPair && inUse == 1;   // a mono track feeds both sides (also through the monitor key)
                    if (pair) inK[0] = inK[1] = in[0];
                    const int numK = bin && outCh <= 2 ? 8 : (layoutMultiN > 0 ? layoutMultiN : (pair ? 2 : inUse));   // BIN on a stereo host: virtual 7.1
                    if constexpr (kFrames)
                    {
                        const int at = i % kRun;
                        if (at == 0)   // the next run: its inputs are read before any of its outputs are written over them
                        {
                            const int m = juce::jmin (kRun, n - i);
                            for (int j = 0; j < m; ++j)
                            {
                                double* f = frIn + sk::MaxOut * j;
                                for (int c = 0; c < sk::MaxOut; ++c) f[c] = 0.0;
                                for (int c = 0; c < inUse; ++c)
                                {
                                    float x = ch[c][i + j];
                                    if constexpr (SanitizesInput<T>::value) if (! std::isfinite (x)) x = 0.0f;
                                    if (inKit[c] >= 0) f[inKit[c]] = x;
                                    if (pair) f[0] = f[1] = x;
                                }
                            }
                            dsp.processFrames (frIn, numK, frOut, m);
                        }
                        for (int k = 0; k < sk::MaxOut; ++k) out[k] = frOut[sk::MaxOut * at + k];
                    }
                    else
                        dsp.processMulti (inK, numK, out);
                    if constexpr (SanitizesInput<T>::value) checkFinite (out);   // before the Distance and the monitor, which would keep a bad sample
                    if constexpr (HasGameDistance<T>::value) distStage.process (out, distT, distCeil);
                    if (bin)
                    {
                        if (layoutSurround) out[3] = 0.0;   // quad and 5.0 run as 5.1: what the track has no speaker for is not heard
                        double l = 0.0, r = 0.0; binHead.process (out, outCh <= 2 || outCh >= 8 ? 8 : 6, monMode, l, r);
                        for (int k = 0; k < sk::MaxOut; ++k) out[k] = 0.0;
                        out[0] = l; out[1] = r;
                    }
                }
                else
                {
                    // what the engine hears: the input folded to left/right
                    double inL = 0.0, inR = 0.0;
                    for (int c = 0; c < juce::jmax (2, inUse); ++c) { inL += in[c] * inFoldL[c]; inR += in[c] * inFoldR[c]; }
                    dsp.process (inL, inR, out);
                    if constexpr (SanitizesInput<T>::value) checkFinite (out);
                    if constexpr (HasGameDistance<T>::value) distStage.process (out, distT, distCeil);
                }

                if constexpr (HasMuster<T>::value) if (together != 1.0f) for (auto& q : out) q *= together;
                const float w = wetSmooth.getNextValue();
                const float dg = presetDip.next();
                const float ng = nag.next (isLicensedNow);
                float pkIn = 0.0f, pkOut = 0.0f;
                for (int c = 0; c < outCh; ++c)
                {
                    // bypass: the input on the same channel, delayed to match
                    const int src = c < juce::jmax (2, inUse) ? c : -1;
                    const float d = src >= 0 ? in[src] : 0.0f;
                    dryDelay[(size_t) (sk::MaxOut * dryPos + c)] = d;
                    const float dd = dryDelay[(size_t) (sk::MaxOut * ((dryPos + 1) % dn) + c)];
                    const int k = outInternal[c];
                    float wet = k >= 0 ? (float) out[k] * ng * dg : 0.0f;
                    if (layoutFoldC && (c == 0 || c == 1)) wet += (float) (0.70710678 * out[2]) * ng * dg;   // quad has no centre
                    else if (layoutMonoSum && c == 0) wet = (float) (0.5 * (out[0] + out[1])) * ng * dg;       // LFE only: one channel
                    ch[c][i] = dd + (wet - dd) * w;
                    pkIn = juce::jmax (pkIn, std::abs (d));
                    pkOut = juce::jmax (pkOut, std::abs (ch[c][i]));
                    if (k >= 0) { meterBlk[(size_t) k] = juce::jmax (meterBlk[(size_t) k], std::abs (ch[c][i])); wetBlk[(size_t) k] = juce::jmax (wetBlk[(size_t) k], std::abs (ch[c][i] - wetAgainst (k, dd, w))); }
                }
                if (++dryPos >= dn) dryPos = 0;

                hopIn  = juce::jmax (hopIn, pkIn);
                hopOut = juce::jmax (hopOut, pkOut);
                if constexpr (HasLink<T>::value) { linkPkIn = juce::jmax (linkPkIn, pkIn); linkPkOut = juce::jmax (linkPkOut, pkOut); }
                if (++hopPos >= hop)
                {
                    const int f = envCount.load (std::memory_order_relaxed);
                    inEnv[(size_t) (f & (envFrames - 1))].store (hopIn, std::memory_order_relaxed);
                    outEnv[(size_t) (f & (envFrames - 1))].store (hopOut, std::memory_order_relaxed);
                    envCount.store (f + 1, std::memory_order_release);
                    hopPos = 0;
                    hopIn = hopOut = 0.0f;
                }
            }

            if constexpr (SendsMidi<T>::value)
            {
                // the engine's events go out beside whatever came in; bypassed, every key is let go and nothing more is sent
                midiMade.clear();
                const bool mute = bypassParam != nullptr && bypassParam->getValue() >= 0.5f;
                if (midiFlush || (mute && ! midiMuted))
                {
                    midiMade.addEvent (juce::MidiMessage::allNotesOff (1), 0);
                    midiMade.addEvent (juce::MidiMessage::controllerEvent (1, 1, 0), 0);
                    midiFlush = false;
                }
                midiMuted = mute;
                dsp.takeMidi ([this, n, mute] (int at, int status, int d1, int d2)
                {
                    if (! mute) midiMade.addEvent (juce::MidiMessage (status, d1, d2), juce::jlimit (0, n - 1, at));
                });
                midi.addEvents (midiMade, 0, n, 0);
            }

            if constexpr (HasLink<T>::value)
                if (linkSide != nullptr)
                {
                    if (linked) linkSide->target.endBlock (n);
                    // levels for Puppeteer's Listen: -60 dBFS = 0, 0 dBFS = 1, falling 60 dB a second
                    const float fall = (float) n / (float) currentSr;
                    auto lvl = [] (float pk) { return juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (pk, -100.0f) + 60.0f) / 60.0f); };
                    linkLvlIn = juce::jmax (lvl (linkPkIn), linkLvlIn - fall);
                    linkLvlOut = juce::jmax (lvl (linkPkOut), linkLvlOut - fall);
                    float sig[2] = { 0.0f, 0.0f };
                    if constexpr (HasLinkSignals<Dsp>::value) { sig[0] = dsp.linkSignal (0); sig[1] = dsp.linkSignal (1); }
                    linkSide->target.publish (linkLvlIn, linkLvlOut, sig);
                }

            {   // the output meters (one per speaker of the kit's order, 20 dB a second fall), for the windows that draw them
                const float fall = std::pow (10.0f, -(float) n / (float) currentSr);
                int mask = 0;
                for (int c = 0; c < outCh; ++c) if (outInternal[c] >= 0) mask |= 1 << outInternal[c];
                for (size_t k = 0; k < 8; ++k)
                {
                    if (! std::isfinite (meterBlk[k])) meterBlk[k] = 0.0f;   // (infinity never falls)
                    if (! std::isfinite (wetBlk[k])) wetBlk[k] = 0.0f;
                    meterOut[k].store (juce::jmax (meterBlk[k], meterOut[k].load (std::memory_order_relaxed) * fall), std::memory_order_relaxed);
                    meterWet[k].store (juce::jmax (wetBlk[k], meterWet[k].load (std::memory_order_relaxed) * fall), std::memory_order_relaxed);
                    meterBlk[k] = 0.0f; wetBlk[k] = 0.0f;
                }
                meterMask.store (mask, std::memory_order_relaxed);
            }
            if constexpr (SanitizesInput<T>::value) { if (engineNonFinite) { restartPending = true; engineNonFinite = false; } }   // the engine started again from its clean copy at the next block
            if (memLocked) memoryLock.exit();

            // the map's snapshot, at most 120 times a second (it redraws at 30)
            viewDue -= n;
            if (viewDue <= 0)
                if (const juce::SpinLock::ScopedTryLockType lock (viewLock); lock.isLocked())
                {
                    dsp.fillView (view);
                    viewValid = true;
                    viewDue = juce::jmax (1, (int) (currentSr / 120.0));
                }
        }

        // The output level of each speaker (kit order L R C LFE Ls Rs Lsr Rsr, linear) and a bit mask of the ones this track has.
        int copyMeters (float* dest8) const
        {
            for (size_t k = 0; k < 8; ++k) dest8[k] = meterOut[k].load (std::memory_order_relaxed);
            return meterMask.load (std::memory_order_relaxed);
        }
        // what the effect adds or removes on each speaker: the level of the output minus the (delayed) dry input, linear
        void copyWetMeters (float* dest8) const { for (size_t k = 0; k < 8; ++k) dest8[k] = meterWet[k].load (std::memory_order_relaxed); }

        bool copyView (View& dest) const
        {
            const juce::SpinLock::ScopedLockType lock (viewLock);
            if (! viewValid) return false;
            dest = view;
            return true;
        }

        // The engine's extra state (Dsp::saveExtra) as it would be saved now, and a new one put in from the window
        // (message thread): what the window worked out is kept even when the host is not running audio.
        std::string extraNow()
        {
            if constexpr (HasExtra<Dsp>::value)
            {
                const juce::SpinLock::ScopedLockType lock (memoryLock);
                // a restore the engine has not taken in yet is saved as it came
                if constexpr (ExtraLive<T>::value) return extraState.load() != 2 ? dsp.saveExtra() : extraText;
                else return extraState.load() == 0 ? dsp.saveExtra() : extraText;
            }
            else return {};
        }
        void putExtra (const std::string& s)
        {
            if constexpr (HasExtra<Dsp>::value)
            {
                // the engine stages it; it lands at the next block (or, if an earlier one
                // is still waiting, a moment later: see ExtraRetry)
                const juce::SpinLock::ScopedLockType lock (memoryLock);
                extraText = s;
                if (dsp.loadExtra (s)) extraState.store (1);
                else { extraState.store (2); extraRetry.startTimer (50); }
            }
            else juce::ignoreUnused (s);
        }

        // Opt-in, read only: the engine itself, for an editor that reads something the engine hands over on
        // the message thread (Coven's captured bounce). Only call members that are safe against the audio thread.
        const Dsp& engineForUi() const { return dsp; }

        // Summoner Link
        float linkOffset (int index) const override
        {
            if constexpr (HasLink<T>::value) return linkSide != nullptr ? linkSide->target.offsetOf (index) : 0.0f;
            else { juce::ignoreUnused (index); return 0.0f; }
        }
        bool linkOn() const override { return HasLink<T>::value && linkSide != nullptr; }
        sk::roomlink::Side* roomLink() override { return roomSide.get(); }
        sk::muster::Host* muster() override { return musterSide.get(); }
        void updateTrackProperties (const TrackProperties& props) override
        {
            if constexpr (HasLink<T>::value) { if (linkSide != nullptr) linkSide->setTrack (props); }
            if constexpr (HasMuster<T>::value) musterSide->setTrackOf (props);
            juce::ignoreUnused (props);
        }

        //======================================================================
        juce::AudioProcessorEditor* createEditor() override { return T::createEditor (*this); }
        bool binauralOffered() const override { return HasBinaural<T>::value && HasProcessMulti<Dsp>::value; }
        bool hasEditor() const override { return true; }
        const juce::String getName() const override { return T::name(); }
        bool acceptsMidi() const override { return IsInstrument<T>::value || TakesMidi<T>::value; }
        bool producesMidi() const override { return SendsMidi<T>::value; }
        bool isMidiEffect() const override { return false; }
        double getTailLengthSeconds() const override
        {
            if constexpr (HasTailFor<T>::value)
            {
                float v[N > 0 ? N : 1]; for (int i = 0; i < N; ++i) v[i] = raw[(size_t) i]->load();
                return T::tailFor (v, hostBpm.load (std::memory_order_relaxed));
            }
            else return T::tailSeconds();
        }

        // Host programs are the factory presets only (their number never changes).
        int getNumPrograms() override { return numFactoryPresets(); }
        int getCurrentProgram() override { const int i = currentPreset.load(); return juce::isPositiveAndBelow (i, numFactoryPresets()) ? i : 0; }
        void setCurrentProgram (int index) override { if (juce::isPositiveAndBelow (index, numFactoryPresets())) applyPreset (index); }
        const juce::String getProgramName (int index) override { return juce::isPositiveAndBelow (index, numFactoryPresets()) ? presetName (index) : juce::String(); }
        void changeProgramName (int, const juce::String&) override {}
        juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParam; }

        //======================================================================
        const ParamInfo& info (int index) const override
        {
            static const ParamInfo extras[3] = { sk::toggle ("headphones", "Headphones (Binaural)", false),
                                                 sk::cont ("lfe", "LFE Send", 0.0f, 100.0f, 1.0f, 30.0f, 0, "%"),
                                                 sk::toggle ("lock", "Lock Randomness", false) };
            return index < N ? T::params()[index] : extras[juce::jlimit (0, 2, index - N)];
        }
        juce::String activateLicense (const juce::String& key) override
        {
            juce::String err;
            if constexpr (HasProduct<T>::value) err = sk::lic::activate (key, T::product);
            else juce::ignoreUnused (key);
            if (err.isEmpty()) licensed.store (true);
            return err;
        }
        void recheckLicense() override { licensed.store (licensedFor<T>()); }

        juce::String paramHelp (int index) const override
        {
            if (index == N)     return "Render for headphones: sources are placed around your head (binaural). Stereo outputs only.";
            if (index == N + 1) return "How much of the low end goes to the LFE (sub) channel in 5.1 and 7.1.";
            if (index == N + 2) return "Lock the randomness: every playback from the same point renders exactly the same.";
            if constexpr (hasHelp<T>::value) return juce::String (T::help (index));
            return {};
        }
        int headphonesParam() const override { return N; }
        int lfeParam() const override { return N + 1; }
        int lockParam() const override { return N + 2; }
        int numParams() const override { return N; }
        float getParam (int index) const override { return raw[(size_t) index]->load(); }

        void rollOwn (const sk::roll::Choice& choice) override
        {
            if constexpr (HasDice<T>::value)
            {
                std::vector<float> v ((size_t) N); for (int i = 0; i < N; ++i) v[(size_t) i] = getParam (i);
                rollValues = v; rollSteps = dsp.pattern().save(); rolled = true; rollPreset = -1;
                T::rollDice (choice, v.data(), dsp.pattern());
                dsp.pattern().remember (rollSteps); rolledSteps = dsp.pattern().save();
                for (int i = 0; i < N; ++i) if (v[(size_t) i] != rollValues[(size_t) i]) setParamFromUi (i, v[(size_t) i]);
            }
        }
        void playSong (int which) override
        {
            if constexpr (HasSong<T>::value && HasMuster<T>::value)
            {
                const auto& song = sk::songs::song (which); const juce::String name (song.part[T::kMuster - 1].preset);
                rollValues.resize ((size_t) N); for (int i = 0; i < N; ++i) rollValues[(size_t) i] = getParam (i);
                rollSteps = dsp.pattern().save(); rollPreset = currentPreset.load(); rollName = currentUserName;
                for (int i = 0; i < numFactoryPresets(); ++i) if (presetName (i) == name) { const juce::ScopedValueSetter<bool> own (keepSteps, true); applyPreset (i); break; }   // (the song writes the steps itself)
                rolled = true;                                   // (after the preset, which takes an older Undo away)
                std::vector<float> v ((size_t) N); for (int i = 0; i < N; ++i) v[(size_t) i] = getParam (i);
                const auto was = v; T::playSong (song, v.data(), dsp.pattern());
                dsp.pattern().remember (rollSteps); rolledSteps = dsp.pattern().save();
                for (int i = 0; i < N; ++i) if (v[(size_t) i] != was[(size_t) i]) setParamFromUi (i, v[(size_t) i]);
            }
        }
        void rollUndo() override
        {
            if constexpr (HasDice<T>::value)
            {
                if (! rolled) return;
                rolled = false; auto& steps = dsp.pattern();
                // the steps' own Undo goes back with it; what was edited since the roll can still be had back from there
                if (const auto now = steps.save(); now != rolledSteps || ! steps.dropUndo (rollSteps)) steps.remember (now);
                steps.load (rollSteps);
                for (int i = 0; i < N; ++i) if (getParam (i) != rollValues[(size_t) i]) setParamFromUi (i, rollValues[(size_t) i]);
                if (rollPreset >= 0) { currentPreset.store (rollPreset); currentUserName = rollName; }
            }
        }
        void rollForget() override { rolled = false; }
        bool rollCanUndo() const override { return rolled; }

        void setParamFromUi (int index, float plain) override
        {
            if (auto* p = apvts.getParameter (info (index).id))
            {
                p->beginChangeGesture();
                p->setValueNotifyingHost (p->convertTo0to1 (plain));
                p->endChangeGesture();
            }
            tellLatency();
        }
        // (kLatencyFromParams) the host hears of the latency the parameters ask for, also while no audio runs
        void tellLatency()
        {
            if constexpr (LatencyFromParams<T>::value)
                if (prepared) { float v[N]; for (int i = 0; i < N; ++i) v[i] = raw[(size_t) i]->load(); setLatencySamples (T::latencyFor (v, currentSr)); }
        }

        int numFactoryPresets() const override { return (int) T::presets().size(); }
        int numPresets() const override { return numFactoryPresets() + userNames.size(); }
        bool isUserPreset (int index) const override { return index >= numFactoryPresets() && index < numPresets(); }

        juce::String presetName (int index) const override
        {
            if (juce::isPositiveAndBelow (index, numFactoryPresets())) return T::presets()[(size_t) index].name;
            if (isUserPreset (index)) return userNames[index - numFactoryPresets()];
            return {};
        }

        void applyPreset (int index) override
        {
            if (! juce::isPositiveAndBelow (index, numPresets())) return;
            rolled = false;                                      // (another preset: the dice's Undo would put the old sound over it)
            dipRequest.store (true);
            sk::motion::presetLoaded();   // the dials glide slowly to the new preset (SkMotion.h)
            const bool user = isUserPreset (index);
            const auto v = user ? userValues[(size_t) (index - numFactoryPresets())] : presetValues (T::presets()[(size_t) index], T::params(), N);
            [[maybe_unused]] const int onSide = presetSideOf (index);
            if constexpr (TwoSides<T>::value)
            {
                followSide();
                if (onSide != seenSide)   // a preset of the other side: this side remembers the one it had
                {
                    otherPreset = currentPreset.load(); otherUserName = currentUserName; seenSide = onSide;
                    undoStack.clear(); redoStack.clear(); undoSnap.clear();
                }
            }
            for (int i = 0; i < N; ++i)
            {
                if (presetKeeps<T> (i) || (! user && FactoryKeeps<T>::get (index, i))) continue;
                if constexpr (TwoSides<T>::value) if (T::paramSide (i) >= 0 && T::paramSide (i) != onSide) continue;
                if (auto* p = apvts.getParameter (T::params()[i].id))
                {
                    const float nv = p->convertTo0to1 (v[(size_t) i]);
                    if (std::abs (p->getValue() - nv) < 1.0e-7f) continue;
                    // wrapped in a gesture, so hosts record it in automation and undo
                    p->beginChangeGesture();
                    p->setValueNotifyingHost (nv);
                    p->endChangeGesture();
                }
            }
            if (user)
            {
                // a user preset brings back its own personalities / random sequence too
                const auto sd = userSeeds[(size_t) (index - numFactoryPresets())];
                if (sd != 0u) pendingSeed.store (sd);
                if constexpr (HasExtra<Dsp>::value && ExtraLive<T>::value)
                    if (const auto& ex = userExtras[(size_t) (index - numFactoryPresets())]; ! ex.empty()) putExtra (ex);   // (none in a preset saved before it was kept)
                currentUserName = userNames[index - numFactoryPresets()];
            }
            else currentUserName.clear();
            if constexpr (HasPresetHook<Dsp>::value) { if (! user) dsp.presetApplied (index); }
            if constexpr (HasPresetPattern<T>::value) if (! keepSteps) bringPattern (index);
            currentPreset.store (index);
            apvts.state.setProperty ("preset", user ? -1 : index, nullptr);
            apvts.state.setProperty ("userPreset", currentUserName, nullptr);
            presetCount.fetch_add (1);
        }
        int presetLoads() const { return presetCount.load(); }

        int getPresetIndex() const override { return currentPreset.load(); }
        void showPreset (int index) override
        {
            if (! juce::isPositiveAndBelow (index, numPresets()) || index == currentPreset.load()) return;
            currentPreset.store (index);
            currentUserName = isUserPreset (index) ? userNames[index - numFactoryPresets()] : juce::String();
        }

        //======================================================================
        // Two sides (opt-in, see TwoSides)
        int side() const override
        {
            if constexpr (TwoSides<T>::value) return raw[(size_t) TwoSides<T>::param]->load() > 0.5f ? 1 : 0;
            else return -1;
        }
        int presetSideOf (int index) const override
        {
            if constexpr (TwoSides<T>::value)
            {
                if (juce::isPositiveAndBelow (index, numFactoryPresets())) return T::presetSide (index);
                if (isUserPreset (index)) return userValues[(size_t) (index - numFactoryPresets())][(size_t) TwoSides<T>::param] > 0.5f ? 1 : 0;
            }
            juce::ignoreUnused (index);
            return -1;
        }
        juce::String sideName (int s) const override
        {
            if constexpr (TwoSides<T>::value) return T::params()[TwoSides<T>::param].choices[juce::jlimit (0, 1, s)];
            else { juce::ignoreUnused (s); return {}; }
        }
        void setSide (int s) override
        {
            if constexpr (TwoSides<T>::value)
            {
                if (s != side()) setParamFromUi (TwoSides<T>::param, (float) juce::jlimit (0, 1, s));
                followSide();
            }
            else juce::ignoreUnused (s);
        }
        bool followSide() override
        {
            if constexpr (TwoSides<T>::value)
            {
                if (side() == seenSide) return false;
                seenSide = side();
                const int was = currentPreset.load();
                currentPreset.store (otherPreset); otherPreset = was;
                std::swap (currentUserName, otherUserName);
                undoStack.clear(); redoStack.clear(); undoSnap.clear();   // (undo never crosses from one side to the other)
                return true;
            }
            else return false;
        }

        // Presets of a plugin this one took in (opt-in, see Imports). A file is brought in once: the copy says where it came from.
        juce::String importName() const override { if constexpr (Imports<T>::value) return T::importsFrom(); else return {}; }
        int importablePresets() const override { return walkImports (nullptr); }
        int importPresets() override { const int n = walkImports (this); if (n > 0) refreshUserPresets(); return n; }
        char presetGroup (int index) const override
        {
            if constexpr (HasPresetGroups<T>::value)
            {
                const char* g = T::presetGroups();                              // a string of the wrong length groups nothing (the menu stays flat)
                if (g != nullptr && (int) std::strlen (g) == numFactoryPresets() && juce::isPositiveAndBelow (index, numFactoryPresets())) return g[index];
            }
            juce::ignoreUnused (index);
            return 0;
        }

        juce::StringArray presetGroupTitles() const override
        {
            juce::StringArray s;
            if constexpr (HasGroupTitles<T>::value) for (int i = 0; T::presetGroupTitle (i) != nullptr; ++i) s.add (T::presetGroupTitle (i));
            return s;
        }

        bool presetIsEdited() const override
        {
            const int idx = currentPreset.load();
            if (! juce::isPositiveAndBelow (idx, numPresets())) return true;
            if (idx != editedCacheIndex || editedCacheGen != userPresetGen)   // (built once per preset, not on every check)
            {
                editedCache = isUserPreset (idx) ? userValues[(size_t) (idx - numFactoryPresets())] : presetValues (T::presets()[(size_t) idx], T::params(), N);
                editedCacheIndex = idx;
                editedCacheGen = userPresetGen;
            }
            const auto& v = editedCache;
            for (int i = 0; i < N; ++i)
            {
                if (presetKeeps<T> (i) || (! isUserPreset (idx) && FactoryKeeps<T>::get (idx, i))) continue;
                if constexpr (TwoSides<T>::value) if (T::paramSide (i) != presetSideOf (idx)) continue;
                const float span = T::params()[i].hi - T::params()[i].lo;
                if (std::abs (raw[(size_t) i]->load() - v[(size_t) i]) > span * 0.002f) return true;
            }
            if constexpr (HasExtraEdited<Dsp>::value && ExtraLive<T>::value)
            {
                const auto now = juce::Time::getMillisecondCounter();           // (asked for at every repaint: worked out a few times a second)
                if (idx != extraEditedFor || now - extraEditedAt > 250u)
                {
                    const auto* own = isUserPreset (idx) ? &userExtras[(size_t) (idx - numFactoryPresets())] : nullptr;
                    extraEditedNow = own == nullptr ? dsp.extraEdited (idx) : ! own->empty() && dsp.saveExtra() != *own;
                    extraEditedFor = idx; extraEditedAt = now;
                }
                return extraEditedNow;
            }
            return false;
        }

        //======================================================================
        juce::File userPresetFolder() const override
        {
            auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
           #if JUCE_MAC
            base = base.getChildFile ("Application Support");
           #endif
            const auto all = base.getChildFile ("Audio Summoner").getChildFile ("Presets");
            if constexpr (HasOldName<T>::value)
                if (all.getChildFile (T::oldName()).isDirectory() && ! all.getChildFile (T::name()).isDirectory()) return all.getChildFile (T::oldName());
            return all.getChildFile (T::name());
        }

        void refreshUserPresets() override
        {
            juce::StringArray names;
            std::vector<std::vector<float>> values;
            std::vector<unsigned int> seeds;
            std::vector<std::string> extras, steps;
            auto files = userPresetFolder().findChildFiles (juce::File::findFiles, false, "*" + juce::String (presetExt));
            std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b)
                       { return a.getFileNameWithoutExtension().compareIgnoreCase (b.getFileNameWithoutExtension()) < 0; });
            for (auto& f : files)
            {
                auto xml = juce::XmlDocument::parse (f);
                if (xml == nullptr || ! xml->hasTagName ("AudioSummonerPreset")) continue;
                if (const auto by = xml->getStringAttribute ("plugin"); by != T::name() && ! isOldName<T> (by)) continue;
                std::vector<float> v ((size_t) N);
                for (int i = 0; i < N; ++i) v[(size_t) i] = T::params()[i].def;
                for (auto* e : xml->getChildWithTagNameIterator ("Param"))
                    for (int i = 0; i < N; ++i)
                        if (e->getStringAttribute ("id") == T::params()[i].id || isOldId (e->getStringAttribute ("id"), i))
                            v[(size_t) i] = juce::jlimit (T::params()[i].lo, T::params()[i].hi, (float) e->getDoubleAttribute ("value"));
                if constexpr (HasUpgradePreset<T>::value) T::upgradePreset (*xml, v.data());
                names.add (xml->getStringAttribute ("name", f.getFileNameWithoutExtension()));
                values.push_back (std::move (v));
                seeds.push_back ((unsigned int) xml->getStringAttribute ("seed", "0").getLargeIntValue());
                extras.push_back (xml->getStringAttribute ("extra").toStdString());
                if constexpr (HasPresetPattern<T>::value) steps.push_back (xml->getStringAttribute ("steps").toStdString());
            }
            // the Undo history and the A and B keys remember presets by number: move the numbers along with the names
            {
                const int first = numFactoryPresets();
                auto moved = [&] (int i) { if (i < first || i - first >= userNames.size()) return i; const int u = names.indexOf (userNames[i - first]); return u >= 0 ? first + u : -1; };
                auto move = [&] (std::vector<float>& v) { if (! v.empty()) v.back() = (float) moved ((int) v.back()); };
                for (auto* stack : { &undoStack, &redoStack }) for (auto& v : *stack) move (v);
                move (undoSnap);
                for (const char* key : { "abPresetA", "abPresetB" })
                    if (const auto v = apvts.state.getProperty (key); ! v.isVoid()) apvts.state.setProperty (key, moved ((int) v), nullptr);
            }
            userNames = names;
            userValues = std::move (values);
            userSeeds = std::move (seeds);
            userExtras = std::move (extras);
            userSteps = std::move (steps);
            ++userPresetGen;

            // keep pointing at the current user preset if it still exists
            if (currentUserName.isNotEmpty())
            {
                const int u = userNames.indexOf (currentUserName);
                currentPreset.store (u >= 0 ? numFactoryPresets() + u : -1);
            }
            if (otherUserName.isNotEmpty())
            {
                const int u = userNames.indexOf (otherUserName);
                otherPreset = u >= 0 ? numFactoryPresets() + u : -1;
            }
        }

        bool saveUserPreset (const juce::String& name) override
        {
            const auto clean = name.trim();
            const auto fileName = juce::File::createLegalFileName (clean);
            if (clean.isEmpty() || fileName.isEmpty()) return false;
            auto folder = userPresetFolder();
            if (! folder.createDirectory()) return false;

            juce::XmlElement xml ("AudioSummonerPreset");
            xml.setAttribute ("plugin", T::name());
            xml.setAttribute ("name", clean);
            xml.setAttribute ("version", 1);
            xml.setAttribute ("seed", juce::String ((juce::int64) seed));
            for (int i = 0; i < N; ++i)
            {
                if constexpr (TwoSides<T>::value) if (T::paramSide (i) >= 0 && T::paramSide (i) != side()) continue;   // (only the side that is on)
                auto* e = xml.createNewChildElement ("Param");
                e->setAttribute ("id", T::params()[i].id);
                e->setAttribute ("value", (double) raw[(size_t) i]->load());
            }
            if constexpr (HasExtra<Dsp>::value && ExtraLive<T>::value)
            {
                const std::string extra = extraNow();
                xml.setAttribute ("extra", juce::String::fromUTF8 (extra.c_str(), (int) extra.size()));
            }
            if constexpr (HasPresetPattern<T>::value) xml.setAttribute ("steps", juce::String (dsp.pattern().save()));
            if (! xml.writeTo (folder.getChildFile (fileName + presetExt))) return false;

            currentUserName = clean;
            refreshUserPresets();
            apvts.state.setProperty ("preset", -1, nullptr);
            apvts.state.setProperty ("userPreset", currentUserName, nullptr);
            return true;
        }

        bool deleteUserPreset (int index) override
        {
            if (! isUserPreset (index)) return false;
            const auto name = userNames[index - numFactoryPresets()];
            bool ok = false;
            for (auto& f : userPresetFolder().findChildFiles (juce::File::findFiles, false, "*" + juce::String (presetExt)))
                if (auto xml = juce::XmlDocument::parse (f); xml != nullptr && xml->getStringAttribute ("name", f.getFileNameWithoutExtension()) == name)
                    ok = f.deleteFile() || ok;
            if (name == currentUserName) { currentUserName.clear(); currentPreset.store (-1); apvts.state.setProperty ("userPreset", "", nullptr); }
            refreshUserPresets();
            return ok;
        }

        //======================================================================
        // Captured / loaded audio, from the message thread (or a render thread).
        // Packed layout as saved with the session: audio = the slots one after
        // another; meta = [sample rate, slots, (length, peak, flag) per slot].

        // Replaces the engine's memory (resampled to the engine's rate).
        void loadMemory (std::vector<float> audio, std::vector<float> meta)
        {
            if constexpr (T::hasMemory)
            {
                if (meta.size() < 2) return;
                if (! prepared)
                {
                    const juce::SpinLock::ScopedLockType lock (memoryLock);
                    pendingPacked = std::make_unique<std::pair<std::vector<float>, std::vector<float>>> (std::move (audio), std::move (meta));
                    return;
                }
                unpackTo (audio, meta, currentSr);
            }
            else
            {
                juce::ignoreUnused (audio, meta);
            }
        }

        // A copy of the engine's memory at the engine's rate; false if there is none.
        bool readMemory (std::vector<float>& audio, std::vector<float>& meta)
        {
            exportMemory (audio, meta, currentSr);
            return ! meta.empty();
        }

        // Like readMemory, but a load the audio thread has not taken in yet counts (what the engine plays from
        // its next block): sk::render::setMemorySlot starts from this, so back-to-back slot loads and clears all stay.
        bool readLatestMemory (std::vector<float>& audio, std::vector<float>& meta)
        {
            exportMemory (audio, meta, currentSr, true);
            return ! meta.empty();
        }

        int numMemorySlots() const
        {
            if constexpr (T::hasMemory) return dsp.memSlots();
            else return 0;
        }

        unsigned int currentSeed() const { return seed; }
        double engineSampleRate() const { return currentSr; }

        void reroll() override { pendingSeed.store ((unsigned int) juce::Random::getSystemRandom().nextInt (0x7fffffff) | 1u); }
        // A seed of your choice (a plugin that shares sounds as codes uses it); taken in at the next block, saved like any other.
        void setSeed (unsigned int s) { pendingSeed.store ((s & 0x7fffffffu) | 1u); }

        // The seed as it is, all 32 bits (opt-in: Loot marks its new takes with the top bit). 0 is ignored.
        void setWholeSeed (unsigned int s) { if (s != 0u) pendingSeed.store (s); }

        //======================================================================
        void getStateInformation (juce::MemoryBlock& destData) override
        {
            apvts.state.setProperty ("preset", isUserPreset (currentPreset.load()) ? -1 : currentPreset.load(), nullptr);
            apvts.state.setProperty ("userPreset", currentUserName, nullptr);
            if constexpr (TwoSides<T>::value)
            {
                // (as followSide() will have it: a host that saves with no window open may have changed the side unseen)
                const bool moved = side() != seenSide;
                const int cur = moved ? otherPreset : currentPreset.load(), oth = moved ? currentPreset.load() : otherPreset;
                apvts.state.setProperty ("preset", isUserPreset (cur) ? -1 : cur, nullptr);
                apvts.state.setProperty ("userPreset", moved ? otherUserName : currentUserName, nullptr);
                apvts.state.setProperty ("otherPreset", isUserPreset (oth) ? -1 : oth, nullptr);
                apvts.state.setProperty ("otherUserPreset", moved ? currentUserName : otherUserName, nullptr);
            }
            apvts.state.setProperty ("seed", (int) seed, nullptr);
            auto st = apvts.copyState();
            st.setProperty ("uiScale", uiScale, nullptr);

            if constexpr (T::hasMemory)
            {
                std::vector<float> audio, meta;
                exportMemory (audio, meta, currentSr, true);   // (a sound dropped while the host is not running audio is saved too)
                if (! meta.empty())
                {
                    juce::MemoryOutputStream out;
                    out.writeInt (1);                       // format version
                    out.writeInt ((int) meta.size());
                    for (float m : meta) out.writeFloat (m);
                    out.writeInt ((int) audio.size());
                    for (float a : audio) out.writeShort ((short) juce::jlimit (-32767, 32767, juce::roundToInt (a * 32767.0f)));
                    st.setProperty ("memory", juce::var (out.getMemoryBlock()), nullptr);
                }
            }

            if constexpr (HasExtra<Dsp>::value)
            {
                const std::string extra = extraNow();
                if (! extra.empty())
                    st.setProperty ("extra", juce::String::fromUTF8 (extra.c_str(), (int) extra.size()), nullptr);
            }

            std::unique_ptr<juce::XmlElement> xml (st.createXml());
            copyXmlToBinary (*xml, destData);
        }

        void setStateInformation (const void* data, int sizeInBytes) override
        {
            std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
            if (xml == nullptr) return;
            if (isOldName<T> (xml->getTagName())) xml->setTagName (apvts.state.getType().toString());   // saved before the plugin was renamed
            if (! xml->hasTagName (apvts.state.getType())) return;

            auto tree = juce::ValueTree::fromXml (*xml);
            const juce::var mem = tree.getProperty ("memory");
            tree.removeProperty ("memory", nullptr);
            juce::String extra;
            if constexpr (HasExtra<Dsp>::value)
            {
                extra = tree.getProperty ("extra").toString();
                tree.removeProperty ("extra", nullptr);
            }
            uiScale = juce::jlimit (0.7f, 2.5f, (float) (double) tree.getProperty ("uiScale", (double) uiScale));
            tree.removeProperty ("uiScale", nullptr);
            if constexpr (HasOldId<T>::value)
                for (int i = 0; i < N; ++i)
                    if (const char* old = T::oldId (T::params()[i].id))
                        if (! tree.getChildWithProperty ("id", T::params()[i].id).isValid())
                            if (auto c = tree.getChildWithProperty ("id", old); c.isValid()) c.setProperty ("id", T::params()[i].id, nullptr);
            if constexpr (HasUpgradeState<T>::value) T::upgradeState (tree);
            apvts.replaceState (tree);
            tellLatency();
            undoStack.clear(); redoStack.clear(); undoSnap.clear();
            rolled = false;                                      // (the dice's Undo and the steps' belong to what was there before)
            if constexpr (HasMuster<T>::value) { dsp.pattern().forgetUndo(); presetSteps.clear(); musterSide->forgetSong(); }
            currentPreset.store ((int) apvts.state.getProperty ("preset", 0));
            apvts.state.removeProperty ("distLink", nullptr);   // (the Distance track link of 1.x sessions is gone)
            monitor.store (juce::jlimit (0, sk::mon::kModes - 1, (int) apvts.state.getProperty ("monitor", (bool) apvts.state.getProperty ("binaural", false) ? 1 : 0)));
            currentUserName = apvts.state.getProperty ("userPreset", "").toString();
            if constexpr (TwoSides<T>::value)
            {
                seenSide = side();
                otherPreset = (int) apvts.state.getProperty ("otherPreset", firstPresetOf (1 - seenSide));
                otherUserName = apvts.state.getProperty ("otherUserPreset", "").toString();
                if (currentUserName.isEmpty() && otherUserName.isNotEmpty()) refreshUserPresets();
            }
            if (currentUserName.isNotEmpty()) refreshUserPresets();
            if (const int s = (int) apvts.state.getProperty ("seed", 0); s != 0)
            {
                seed = (unsigned int) s;
                pendingSeed.store ((unsigned int) s);
            }

            if constexpr (T::hasMemory)
            {
                if (auto* mb = mem.getBinaryData())
                    importMemory (*mb);
                else if constexpr (ClearsMemory<T>::value)
                    loadMemory ({}, { (float) currentSr, 1.0f, 0.0f, 0.0f, 0.0f });
            }

            if constexpr (HasExtra<Dsp>::value)
            {
                putExtra (extra.toStdString());
            }
            else
            {
                juce::ignoreUnused (extra);
            }
        }

        juce::AudioProcessorValueTreeState apvts;

    private:
        // what the WET meter compares the output with: the delayed input, or (opt-in: an engine with meterDry (slot)) the engine's own phase-matched dry sound
        template <class X, class = void> struct HasMeterDry : std::false_type {};
        template <class X> struct HasMeterDry<X, std::void_t<decltype (std::declval<const X&>().meterDry (0))>> : std::true_type {};
        float wetAgainst (int slot, float dd, float w) const
        {
            if constexpr (HasMeterDry<Dsp>::value) if (lastMonitor == sk::mon::off) return dd + ((float) dsp.meterDry (slot) - dd) * w;
            juce::ignoreUnused (slot, w); return dd;
        }
        sk::lic::Nag nag;
        // the audio thread: a strike or a falling roof from the window is heard by the other machines too (MIDI and patterns are already)
        void heardFromWindow (int type, float b)
        {
            juce::ignoreUnused (type, b);
            if constexpr (HasMuster<T>::value && HasWindowStrike<T>::value)
                if (const float v = T::windowStrike (type, b); v > 0.0f)
                {
                    if (T::kMuster == sk::muster::kKick) musterSide->side.struckAt (0, juce::jmin (1.0f, v));
                    if (T::kMuster == sk::muster::kWall) musterSide->side.shutAt (0);
                }
        }
        // Summoner Link (only made with Traits kLink; declared after apvts, so it goes first)
        std::unique_ptr<sk::link::LinkSide> linkSide;
        // (presetPattern) the preset's steps over what is there. Undo goes back to the player's own: presets looked through without touching the steps add nothing to it.
        void bringPattern (int index)
        {
            if constexpr (HasPresetPattern<T>::value)
            {
                // (with two sides the step pattern is side 0's: a preset of the other side leaves it alone)
                if constexpr (TwoSides<T>::value) if (presetSideOf (index) != 0) return;
                auto& steps = dsp.pattern(); const bool user = isUserPreset (index);
                const auto fresh = std::make_unique<sk::steps::Pattern>(); fresh->tuned = steps.tuned; fresh->voices = steps.voices; fresh->strokes = steps.strokes; fresh->markAlone = steps.markAlone;
                if (! user) T::presetPattern (index, *fresh);
                else if (! fresh->load (userSteps[(size_t) (index - numFactoryPresets())])) return;      // (saved before presets kept the patterns)
                const auto before = steps.save(); steps.take (*fresh, user); const auto after = steps.save();
                if (before != after && before != presetSteps) steps.remember (before);
                presetSteps = after;
                if (before != after && juce::MessageManager::existsAndIsCurrentThread()) updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged (true));
            }
            else juce::ignoreUnused (index);
        }
        std::vector<float> rollValues; std::string rollSteps, rolledSteps; bool rolled = false; int rollPreset = -1; juce::String rollName;   // (what was there before the last roll)
        std::unique_ptr<sk::muster::Host> musterSide;   // (only made with Traits kMuster)
        std::unique_ptr<sk::roomlink::Side> roomSide;   // (only made with Traits kRoomLink)
        float linkLvlIn = 0.0f, linkLvlOut = 0.0f;
        // Two sides: the side last seen on the message thread, and the preset the other one had
        int seenSide = 0, otherPreset = -1;
        juce::String otherUserName;
        int firstPresetOf (int s) const
        {
            if constexpr (TwoSides<T>::value) for (int i = 0; i < numFactoryPresets(); ++i) if (T::presetSide (i) == s) return i;
            juce::ignoreUnused (s);
            return -1;
        }

        // Counts the preset files that wait to be brought in (into == nullptr), or writes them into this plugin's folder under the names its parameters have here
        int walkImports (SkProcessor* into) const
        {
            if constexpr (Imports<T>::value)
            {
                int n = 0;
                const auto folder = userPresetFolder(), from = folder.getParentDirectory().getChildFile (T::importsFrom());
                for (const auto& f : from.findChildFiles (juce::File::findFiles, false, "*" + juce::String (presetExt)))
                {
                    auto in = juce::XmlDocument::parse (f);
                    if (in == nullptr || ! in->hasTagName ("AudioSummonerPreset") || in->getStringAttribute ("plugin") != T::importsFrom()) continue;
                    const auto wanted = in->getStringAttribute ("name", f.getFileNameWithoutExtension());
                    // a name that is taken by another preset gets a number; one that was brought in before is left alone
                    juce::String name; bool have = false;
                    for (int k = 1; k < 100 && name.isEmpty() && ! have; ++k)
                    {
                        const auto tryName = k == 1 ? wanted : wanted + " " + juce::String (k);
                        const auto file = folder.getChildFile (juce::File::createLegalFileName (tryName + presetExt));
                        if (! file.existsAsFile()) { name = tryName; break; }
                        if (auto x = juce::XmlDocument::parse (file); x != nullptr && x->getStringAttribute ("from") == juce::String (T::importsFrom()) + "/" + f.getFileName()) have = true;
                    }
                    if (name.isEmpty()) continue;
                    if (into == nullptr) { ++n; continue; }
                    juce::XmlElement out ("AudioSummonerPreset");
                    out.setAttribute ("plugin", T::name());
                    out.setAttribute ("name", name);
                    out.setAttribute ("version", 1);
                    out.setAttribute ("from", juce::String (T::importsFrom()) + "/" + f.getFileName());
                    out.setAttribute ("seed", in->getStringAttribute ("seed", "0"));
                    if constexpr (TwoSides<T>::value)
                    {
                        auto* m = out.createNewChildElement ("Param");
                        m->setAttribute ("id", T::params()[TwoSides<T>::param].id);
                        m->setAttribute ("value", 1.0);
                    }
                    for (auto* e : in->getChildWithTagNameIterator ("Param"))
                        if (const char* id = T::importId (e->getStringAttribute ("id").toRawUTF8()))
                        {
                            auto* o = out.createNewChildElement ("Param");
                            o->setAttribute ("id", id);
                            o->setAttribute ("value", e->getDoubleAttribute ("value"));
                        }
                    if constexpr (ImportsMore<T>::value) T::importMore (*in, out);
                    if (folder.createDirectory() && out.writeTo (folder.getChildFile (juce::File::createLegalFileName (name + presetExt)))) ++n;
                }
                return n;
            }
            juce::ignoreUnused (into);
            return 0;
        }

        static bool isOldId (const juce::String& id, int i)
        {
            if constexpr (HasOldId<T>::value) { if (const char* old = T::oldId (T::params()[i].id)) return id == old; }
            juce::ignoreUnused (id, i);
            return false;
        }

        static juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
        {
            juce::AudioProcessorValueTreeState::ParameterLayout layout;
            for (int i = 0; i < N; ++i)
            {
                const auto& p = T::params()[i];
                for (const char* taken : { "bypass", "headphones", "lfe", "lock" }) { jassert (juce::String (p.id) != taken); juce::ignoreUnused (taken); }
                if (p.kind == 1 && SnapsToggles<T>::value)
                    layout.add (std::make_unique<SnapBool> (juce::ParameterID { p.id, 1 }, p.name, p.def > 0.5f, p.automatable));
                else if (p.kind == 1)
                    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { p.id, 1 }, p.name, p.def > 0.5f,
                                                                            juce::AudioParameterBoolAttributes().withAutomatable (p.automatable)));
                else if (p.kind == 2)
                {
                    juce::StringArray names;
                    for (int c = 0; c < p.numChoices; ++c) names.add (p.choices[c]);
                    if (p.grownFrom > 1) layout.add (std::make_unique<GrownChoice> (juce::ParameterID { p.id, 1 }, p, names));
                    else layout.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { p.id, 1 }, p.name, names, (int) p.def,
                                                                                juce::AudioParameterChoiceAttributes().withAutomatable (p.automatable)));
                }
                else
                {
                    juce::NormalisableRange<float> range (p.lo, p.hi, p.step >= 1.0f ? 1.0f : 0.01f);
                    if (p.skewCentre > p.lo && p.skewCentre < p.hi) range.setSkewForCentre (p.skewCentre);
                    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { p.id, 1 }, p.name, range, p.def,
                                                                             juce::AudioParameterFloatAttributes().withLabel (p.unit).withAutomatable (p.automatable)));
                }
            }
            if constexpr (SnapsToggles<T>::value)
            {
                layout.add (std::make_unique<SnapBool> (juce::ParameterID { "bypass", 1 }, "Bypass", false, true));
                layout.add (std::make_unique<SnapBool> (juce::ParameterID { "headphones", 1 }, "Headphones (Binaural)", false, true));
                layout.add (std::make_unique<SnapBool> (juce::ParameterID { "lock", 1 }, "Lock Randomness", false, true));
            }
            else
            {
                layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "bypass", 1 }, "Bypass", false));
                layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "headphones", 1 }, "Headphones (Binaural)", false));
                layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "lock", 1 }, "Lock Randomness", false));
            }
            layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "lfe", 1 }, "LFE Send",
                                                                     juce::NormalisableRange<float> (0.0f, 100.0f, 1.0f), 30.0f,
                                                                     juce::AudioParameterFloatAttributes().withLabel ("%")));
            return layout;
        }

        // Captured audio as compact slots. Meta: [sr, slots, (length, peak, flag) * slots].
        // staged: read a load still waiting for the audio thread, if there is one (readLatestMemory, a save, a new sample rate)
        void exportMemory (std::vector<float>& audio, std::vector<float>& meta, double sr, bool staged = false)
        {
            if constexpr (T::hasMemory)
            {
                audio.clear(); meta.clear();
                const juce::SpinLock::ScopedLockType lock (memoryLock);
                if (pendingPacked != nullptr) { audio = pendingPacked->first; meta = pendingPacked->second; return; }
                if (! prepared) return;
                const int slots = dsp.memSlots(), cap = dsp.memSlotCap();
                const bool useStaged = staged && stagedReady.load() && (int) stagedMeta.size() >= slots * 3 && (MemSparse<Dsp>::value || (int) stagedAudio.size() >= slots * cap);
                const auto& a = useStaged ? stagedAudio : dsp.memAudio();
                const auto& m = useStaged ? stagedMeta : dsp.memMeta();
                if ((int) m.size() < slots * 3 || (! MemSparse<Dsp>::value && (int) a.size() < slots * cap)) return;
                meta.push_back ((float) sr);
                meta.push_back ((float) slots);
                for (int s = 0; s < slots; ++s)
                {
                    int len = juce::jlimit (0, cap, (int) m[(size_t) (s * 3)]);
                    if ((size_t) s * (size_t) cap + (size_t) len > a.size()) len = 0;
                    meta.push_back ((float) len);
                    meta.push_back (m[(size_t) (s * 3 + 1)]);
                    meta.push_back (m[(size_t) (s * 3 + 2)]);
                    if (len > 0) audio.insert (audio.end(), a.begin() + (long) s * cap, a.begin() + (long) s * cap + len);
                }
                if constexpr (MemTail<Dsp>::value > 0)   // the slots' further numbers, after them all
                    for (int i = slots * 3; i < slots * (3 + MemTail<Dsp>::value); ++i) meta.push_back (i < (int) m.size() ? m[(size_t) i] : 0.0f);
            }
            else
            {
                juce::ignoreUnused (audio, meta, sr, staged);
            }
        }

        void importMemory (const juce::MemoryBlock& mb)
        {
            if constexpr (T::hasMemory)
            {
                juce::MemoryInputStream in (mb, false);
                if (in.readInt() != 1) return;
                const int nm = in.readInt();
                if (nm < 2 || nm > 100000) return;
                std::vector<float> meta ((size_t) nm);
                for (auto& m : meta) m = in.readFloat();
                const int na = in.readInt();
                if (na < 0 || na > 100000000) return;
                std::vector<float> audio ((size_t) na);
                for (auto& a : audio) a = (float) in.readShort() / 32767.0f;

                if (! prepared)
                {
                    // the engine isn't ready yet: keep it packed until prepareToPlay
                    const juce::SpinLock::ScopedLockType lock (memoryLock);
                    pendingPacked = std::make_unique<std::pair<std::vector<float>, std::vector<float>>> (std::move (audio), std::move (meta));
                    return;
                }
                unpackTo (audio, meta, currentSr);
            }
            else
            {
                juce::ignoreUnused (mb);
            }
        }

        // Lays packed slots out the way the engine wants them (resampling if needed) and stages them.
        void unpackTo (const std::vector<float>& audio, const std::vector<float>& meta, double dstSr)
        {
            if constexpr (T::hasMemory)
            {
                const int slots = dsp.memSlots(), cap = dsp.memSlotCap();
                const double srcSr = meta[0] > 1000.0f ? meta[0] : 48000.0;
                const double ratio = srcSr / dstSr;
                const int inSlots = juce::jmin ((int) meta[1], (int) (meta.size() - 2) / 3);

                constexpr int tail = MemTail<Dsp>::value;
                int reach = slots;
                if constexpr (MemSparse<Dsp>::value)
                {
                    reach = 0;
                    for (int s = 0; s < juce::jmin (slots, inSlots); ++s) if (meta[(size_t) (2 + s * 3)] >= 1.0f) reach = s + 1;
                }
                std::vector<float> a ((size_t) reach * (size_t) cap, 0.0f), m ((size_t) (slots * (3 + tail)), 0.0f);
                if (const size_t from = 2 + (size_t) juce::jmax (0, (int) meta[1]) * 3; tail > 0 && meta.size() >= from + (size_t) (inSlots * tail))   // (an older session has none)
                    for (int i = 0; i < juce::jmin (slots, inSlots) * tail; ++i) m[(size_t) (slots * 3 + i)] = meta[from + (size_t) i];
                size_t off = 0;
                for (int s = 0; s < inSlots; ++s)
                {
                    const int len = (int) meta[(size_t) (2 + s * 3)];
                    if (s < reach && len >= 0 && off + (size_t) len <= audio.size())
                    {
                        const int outLen = juce::jmin (cap, (int) (len / ratio));
                        sk::resampleSinc (audio.data() + off, len, ratio, a.data() + (size_t) s * (size_t) cap, outLen);
                        m[(size_t) (s * 3)]     = (float) outLen;
                        m[(size_t) (s * 3 + 1)] = meta[(size_t) (3 + s * 3)];
                        m[(size_t) (s * 3 + 2)] = meta[(size_t) (4 + s * 3)];
                    }
                    off += (size_t) juce::jmax (0, len);
                }

                typename MemPrepOf<Dsp>::type known {};
                if constexpr (MemPrepOf<Dsp>::has) Dsp::prepareMemory (a, m, dstSr, known);

                const juce::SpinLock::ScopedLockType lock (memoryLock);
                stagedAudio = std::move (a);
                stagedMeta = std::move (m);
                stagedPrep = std::move (known);
                stagedReady.store (true);
                memoryLoads.fetch_add (1);
            }
            else
            {
                juce::ignoreUnused (audio, meta, dstSr);
            }
        }

    private:
        // Maps the host's channel layout onto the engine's channel order, and
        // decides how a surround input is folded down for the engine.
        void updateLayout()
        {
            const auto outSet = getChannelLayoutOfBus (false, 0);
            const auto inSet  = getChannelLayoutOfBus (true, 0);
            layoutOutCh = outSet.size();
            layoutInCh  = mainInputChannels();
            for (auto& k : outInternal) k = -1;
            using CS = juce::AudioChannelSet;
            // quad (L R Ls Rs) and 5.0 render as 5.1 and are folded to the channels they have; an engine with processMulti sees them as
            // 5.1 with the missing slots empty (and, with setLayoutMask, which slots are there); an LFE-only track is a mono track
            // (an engine with kAllLayouts places every channel itself, so none of this applies to it)
            constexpr bool compat = ! HasAllLayouts<T>::value;
            layoutSurround = compat && outSet.size() >= 4 && outSet.size() <= 5;
            layoutFoldC = layoutSurround && outSet.getChannelIndexForType (CS::centre) < 0;
            layoutMonoSum = compat && outSet.size() == 1;
            layoutMultiN = (compat && (inSet.size() == 4 || inSet.size() == 5)) ? 6 : 0;
            if constexpr (HasAllLayouts<T>::value)
            {
                auto slotOf = [] (CS::ChannelType t)
                {
                    switch (t)
                    {
                        case CS::left: return 0;
                        case CS::right: return 1;
                        case CS::centre: return 2;
                        case CS::LFE: return 3;
                        case CS::leftSurround: case CS::leftSurroundSide: return 4;
                        case CS::rightSurround: case CS::rightSurroundSide: return 5;
                        case CS::leftSurroundRear: return 6;
                        case CS::rightSurroundRear: return 7;
                        default: return -1;
                    }
                };
                int mask = 0;
                for (auto& k : inKit) k = -1;
                for (int c = 0; c < sk::MaxOut; ++c) inFoldL[c] = inFoldR[c] = 0.0;
                for (int c = 0; c < outSet.size() && c < sk::MaxOut; ++c) outInternal[c] = slotOf (outSet.getTypeOfChannel (c));
                for (int c = 0; c < inSet.size() && c < sk::MaxOut; ++c)
                {
                    inKit[c] = slotOf (inSet.getTypeOfChannel (c));
                    if (inKit[c] >= 0) mask |= 1 << inKit[c];
                }
                if constexpr (HasLayoutMask<Dsp>::value) { dsp.setLayoutMask (mask); if (pristine != nullptr) pristine->setLayoutMask (mask); }
                return;
            }
            const CS::ChannelType types[sk::MaxOut] = { CS::left, CS::right, CS::centre, CS::LFE,
                                                       outSet.size() >= 8 ? CS::leftSurroundSide : CS::leftSurround,
                                                       outSet.size() >= 8 ? CS::rightSurroundSide : CS::rightSurround,
                                                       CS::leftSurroundRear, CS::rightSurroundRear };
            if (outSet.size() <= 2) { outInternal[0] = 0; outInternal[1] = 1; }
            else
                for (int k = 0; k < sk::MaxOut; ++k)
                    if (const int idx = outSet.getChannelIndexForType (types[k]); idx >= 0 && idx < sk::MaxOut) outInternal[idx] = k;

            // host input channel -> engine order (for engines with processMulti)
            for (auto& k : inKit) k = -1;
            if (inSet.size() <= 2) { inKit[0] = 0; inKit[1] = 1; }
            else
            {
                const CS::ChannelType inTypes[sk::MaxOut] = { CS::left, CS::right, CS::centre, CS::LFE,
                                                             inSet.size() >= 8 ? CS::leftSurroundSide : CS::leftSurround,
                                                             inSet.size() >= 8 ? CS::rightSurroundSide : CS::rightSurround,
                                                             CS::leftSurroundRear, CS::rightSurroundRear };
                for (int k = 0; k < sk::MaxOut; ++k)
                    if (const int idx = inSet.getChannelIndexForType (inTypes[k]); idx >= 0 && idx < sk::MaxOut) inKit[idx] = k;
            }
            if constexpr (HasLayoutMask<Dsp>::value)
            {
                int mask = 0;
                for (int c = 0; c < sk::MaxOut; ++c) if (inKit[c] >= 0 && c < juce::jmax (1, inSet.size())) mask |= 1 << inKit[c];
                dsp.setLayoutMask (mask);
                if (pristine != nullptr) pristine->setLayoutMask (mask);
            }

            for (int c = 0; c < sk::MaxOut; ++c) inFoldL[c] = inFoldR[c] = 0.0;
            if (inSet.size() <= 2) { inFoldL[0] = 1.0; inFoldR[1] = 1.0; }
            else
            {
                auto fold = [&] (CS::ChannelType t, double l, double r)
                {
                    if (const int idx = inSet.getChannelIndexForType (t); idx >= 0 && idx < sk::MaxOut) { inFoldL[idx] = l; inFoldR[idx] = r; }
                };
                fold (CS::left, 0.7, 0.0); fold (CS::right, 0.0, 0.7); fold (CS::centre, 0.5, 0.5);
                fold (CS::leftSurround, 0.5, 0.0); fold (CS::rightSurround, 0.0, 0.5);
                fold (CS::leftSurroundSide, 0.5, 0.0); fold (CS::rightSurroundSide, 0.0, 0.5);
                fold (CS::leftSurroundRear, 0.4, 0.0); fold (CS::rightSurroundRear, 0.0, 0.4);
            }
        }

        // kSanitizeInput: an engine that turned non-finite gives silence, and is restarted at the next block
        void checkFinite (double* out)
        {
            for (int k = 0; k < sk::MaxOut; ++k)
                if (! std::isfinite (out[k])) { out[k] = 0.0; engineNonFinite = true; }
        }

        // Back to the clean copy, keeping the captured audio (no allocation: the
        // engine's buffers are all the same size as the copy's).
        void restartEngine()
        {
            if constexpr (HasRestart<Dsp>::value) { dsp.restart(); dsp.regenerate (seed); return; }
            else
            {
            if (pristine == nullptr) return;
            if constexpr (T::hasMemory)
            {
                (void) dsp.memMeta();
                std::swap (dsp.memAudio(), memHoldA);
                std::swap (dsp.memMeta(), memHoldM);
                if constexpr (MemPrepOf<Dsp>::has) std::swap (dsp.memPrep(), prepHold);
            }
            if constexpr (KeptOf<Dsp>::has) dsp.keepSwap (kept);   // (opt-in: what the engine keeps through a restart)
            dsp = *pristine;
            if constexpr (KeptOf<Dsp>::has) dsp.keepSwap (kept);
            if constexpr (T::hasMemory)
            {
                std::swap (dsp.memAudio(), memHoldA);
                std::swap (dsp.memMeta(), memHoldM);
                if constexpr (MemPrepOf<Dsp>::has) std::swap (dsp.memPrep(), prepHold);
                dsp.memorySwapped();
            }
            dsp.regenerate (seed);
            }
        }

        static constexpr const char* presetExt = ".aspreset";

        Dsp dsp;
        std::unique_ptr<Dsp> pristine;
        std::vector<float> memHoldA, memHoldM;
        typename MemPrepOf<Dsp>::type prepHold {}, stagedPrep {};   // (stagedPrep goes with stagedAudio, under memoryLock)
        typename KeptOf<Dsp>::type kept;
        bool wasPlaying = false, restartPending = false, engineNonFinite = false;
        juce::StringArray userNames;
        std::vector<std::vector<float>> userValues;
        std::vector<unsigned int> userSeeds;
        std::vector<std::string> userSteps;                                  // (presetPattern: the patterns in each)
        std::string presetSteps; bool keepSteps = false; std::atomic<int> presetCount { 0 };   // (presetSteps: the patterns as the last preset left them)
        std::vector<std::string> userExtras;                                 // (kExtraLive: the extra state in each)
        mutable int extraEditedFor = -1; mutable juce::uint32 extraEditedAt = 0; mutable bool extraEditedNow = false;
        juce::String currentUserName;
        int userPresetGen = 0;
        mutable std::vector<float> editedCache;
        mutable int editedCacheIndex = -1, editedCacheGen = -1;
        std::array<std::atomic<float>*, N + 3> raw {};
        int outInternal[sk::MaxOut] = { 0, 1, -1, -1, -1, -1, -1, -1 };
        sk::mon::Monitor binHead; int lastMonitor = 0;
        sk::dist::Stage distStage;
    public:
        int gameDistanceParam() const override { if constexpr (HasGameDistance<T>::value) return T::kGameDistance; else return -1; }
    private:
        int inKit[sk::MaxOut] = { 0, 1, -1, -1, -1, -1, -1, -1 };
        double inFoldL[sk::MaxOut] = { 1.0 }, inFoldR[sk::MaxOut] = { 0.0, 1.0 };
        int layoutOutCh = 2, layoutInCh = 2, layoutMultiN = 0;
        bool layoutSurround = false, layoutFoldC = false, layoutMonoSum = false;
        juce::RangedAudioParameter* bypassParam = nullptr;   // (an AudioParameterBool, or a SnapBool with kSnapToggles)
        juce::SmoothedValue<float> wetSmooth;
        sk::motion::Dip presetDip;                 // click-free preset changes (SkMotion.h)
        std::atomic<bool> dipRequest { false };
        std::atomic<int> currentPreset { StartPreset<T>::get() };
        std::atomic<unsigned int> pendingSeed { 0 };
        unsigned int seed = 20240917u;
        bool prepared = false;
        double currentSr = 48000.0;
        std::array<std::atomic<float>, 8> meterOut {};
        std::array<float, 8> meterBlk {}, wetBlk {};
        std::array<std::atomic<float>, 8> meterWet {};
        std::atomic<int> meterMask { 3 };

        std::vector<float> dryDelay;
        int dryPos = 0, latency = 0;

        struct LatencyNotifier : juce::AsyncUpdater
        {
            explicit LatencyNotifier (SkProcessor& o) : owner (o) {}
            void handleAsyncUpdate() override { owner.setLatencySamples (owner.latency); }
            SkProcessor& owner;
        };
        LatencyNotifier latencyNotifier { *this };

        mutable juce::SpinLock viewLock;
        View view {};
        bool viewValid = false;
        int viewDue = 0;
        int hop = 480, hopPos = 0;
        float hopIn = 0.0f, hopOut = 0.0f;

        juce::SpinLock memoryLock;
        // the audio thread holds memoryLock (try-enter) for memory and for extra engine state
        static constexpr bool lockAudio = T::hasMemory || HasExtra<Dsp>::value;

        // Extra engine state (only with HasExtra): 0 = the engine holds it, 1 = staged, waiting
        // for a block, 2 = staging refused (an earlier restore still waits), retried by the timer.
        std::string extraText;
        std::atomic<int> extraState { 0 };
        struct ExtraRetry : juce::Timer
        {
            explicit ExtraRetry (SkProcessor& o) : owner (o) {}
            void timerCallback() override
            {
                if constexpr (HasExtra<Dsp>::value)
                {
                    const juce::SpinLock::ScopedLockType lock (owner.memoryLock);
                    if (owner.extraState.load() != 2) { stopTimer(); return; }
                    if (owner.dsp.loadExtra (owner.extraText)) { owner.extraState.store (1); stopTimer(); }
                }
                else stopTimer();
            }
            SkProcessor& owner;
        };
        ExtraRetry extraRetry { *this };

        std::vector<float> stagedAudio, stagedMeta;
        std::atomic<bool> stagedReady { false };
        std::unique_ptr<std::pair<std::vector<float>, std::vector<float>>> pendingPacked;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SkProcessor)
    };
}
