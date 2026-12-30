#pragma once
// Cabal: the kit's processor with Cabal's own: the state (everything saved that is not a host parameter), one address for every control
// (host parameter or soft control), sounds, undo, A and B, presets, MIDI learn, and what the window asks of the engine.
//
// Threads. The window calls from the message thread. A host may save, load or prepare from another one, so everything here that touches the state, the
// store or the engine's message-thread calls holds `guard`. The audio thread never waits for it: controllers go through a lock-free queue, sounds and
// state through the engine's own hand-over. Only a render that is not in real time may take it (briefly) and wait for sounds still being read.
//
// Undo. A step holds what the window changed: the parameters it touched with their values before and after, and the state before and after (shared, sounds
// by their hash). A step opens with the first change and closes when the mouse is up, no control is held and the message is done, so one drag, and one
// click that changes many things, is one step. The host's own automation is never undone.
#include "SkProcessor.h"
#include "CabalDsp.h"
#include "CabalEngines.h"
#include "CabalStateText.h"
#include "CabalStore.h"
#include "CabalRender.h"
#include "ImpactRig.h"
#include <bitset>
#include <deque>

struct CabalTraits
{
    using Dsp = cnc::Dsp;
    using View = cnc::View;
#if CABAL_FX
    static constexpr bool kMidiInput = true;        // an effect that also takes notes (plugins/instruments/CabalFX/plugin.cmake)
#else
    static constexpr bool isInstrument = true;
#endif
    static constexpr bool kLink = true, kSnapToggles = true, kSanitizeInput = true, kAftertouch = true, hasMemory = false;
    static constexpr float kDefaultUiScale = 1.0f;
    static constexpr int kNumParams = cnc::kNumParams, kCeilingParam = cnc::pCeiling;
    static const sk::ParamInfo* params() { return cnc::controls(); }
    static bool linkSkips (int p) { return cnc::linkSkips (p); }
    static const std::vector<sk::Preset>& presets();      // Plain, then the factory presets of CabalPresets.h
#if CABAL_BENCH
    static const char* name() { return cnc::kFxBuild ? "CabalBenchFX" : "CabalBench"; }
    static const char* oldName() { return cnc::kFxBuild ? "CabalBench" : "CabalBenchFX"; }
#else
    static const char* name() { return cnc::kFxBuild ? "CabalFX" : "Cabal"; }
    static const char* oldName() { return cnc::kFxBuild ? "Cabal" : "CabalFX"; }      // the other of the two: each opens the other's projects and presets. What only the effect has is skipped by the instrument
#endif
    static double tailSeconds() { return 30.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
};

class CabalProcessor : public sk::SkProcessor<CabalTraits>, private juce::Timer, private juce::AsyncUpdater
{
public:
    using Base = sk::SkProcessor<CabalTraits>; using Str = juce::String;
    static constexpr int kSteps = 100;
    CabalProcessor();
    ~CabalProcessor() override;

    // ---- Impact, the front of the plugin (ImpactRig.h). On: notes play its hit and the rest of Cabal, the Workshop, rests
    cnc::impact::Rig& impact() { return front; }

#if CABAL_BENCH
    // ---- Cabal Bench (CabalBench.cpp): one layer, and at most one filter or one effect
    enum BenchMode { bSource, bFilter, bEffect };
    void benchDefaults();                       // a clean bench: one source, everything around it off
    void benchSet (int mode, int effect);       // what is heard: the source alone, filter 1, or one effect (fx index)
#endif

    // ---- every control by its one index: 0..kNumParams-1 a host parameter, above that a soft control in the state
    float value (int c) const { return c < cnc::kNumParams ? getParam (c) : st.get (c); }
    void begin (int c);                         // a drag starts: one gesture for the host
    void setValue (int c, float v);
    void end (int c);
    void change (int c, float v) { begin (c); setValue (c, v); end (c); }

    const cnc::State& state() const { return st; }
    std::atomic<bool> windowUp { false };                 // set by the window. Not getActiveEditor(): that takes a lock of JUCE's, which a host may hold while it waits for guard
    struct View { bool kept = false, input = false; int page = 0, layer = 0, tie = 0, row = 0, touched = -1; std::vector<int> tabs; } view;   // what the window showed, for when it is opened again (message thread; not saved with the project)
    template <class F> void edit (F&& f) { const juce::ScopedLock sl (guard); open(); f (st); changed(); }

    // ---- undo, and the two sides A and B
    bool canUndo() const { return ! back.empty() || (step.on && step.dirty); }
    bool canRedo() const { return ! fwd.empty(); }
    bool undo() { return walk (true); }
    bool redo() { return walk (false); }
    void nameStep (const char* name) { const juce::ScopedLock sl (guard); if (step.on) step.name = name; }      // what the open step did, for the Undo key
    Str undoName() const { if (step.on && step.dirty && ! step.name.empty()) return step.name; if (step.on && step.dirty) return "change"; return back.empty() ? Str() : nameOf (back.back()); }
    int side() const { return ab; }             // 0 = A, 1 = B
    void switchSide();                          // one step of undo; B starts as a copy of A
    void copySide();                            // the side heard now over the other one
    void settle();                              // closes the open step now (tests, and before anything that must start its own)

    // ---- the whole sound as text: host parameters and state
    std::string soundText (bool setup = true) const;
    bool setSoundText (const std::string&);     // one step; false when it is no such text
    void copySound() const { juce::SystemClipboard::copyTextToClipboard (Str::fromUTF8 (soundText (false).c_str())); }
    bool pasteSound() { return setSoundText (juce::SystemClipboard::getTextFromClipboard().toStdString()); }

    // ---- presets
    void applyPreset (int index) override;
    bool saveUserPreset (const Str& name) override;   // with the state (its type, tags and author) and the sounds; replaces one of the same name
    bool deleteUserPreset (int index) override;
    bool renameUserPreset (int index, const Str& name);
    void refreshUserPresets() override;
    bool presetIsEdited() const override;
    bool userPresetExists (const Str& name) const { for (const auto& m : about) if (m.name == name.trim()) return true; return false; }
    int presetType (int index) const { const auto* a = aboutOf (index); return a != nullptr ? a->type : -1; }
    Str presetDescription (int index) const { const auto* a = aboutOf (index); return a != nullptr ? a->description : Str(); }      // one or two sentences; factory presets only
    Str presetTags (int index) const { const auto* a = aboutOf (index); return a != nullptr ? a->tags : Str(); }
    Str presetAuthor (int index) const { const auto* a = aboutOf (index); return a != nullptr ? a->author : Str(); }

    // ---- the composer (CabalCompose.h). What it makes takes the place of Plain until another preset is loaded or it is saved as one of the user's own
    int composeAction = 0, composeMaterial = 0, composeSize = 2; std::uint32_t composeSeed = 1;      // what CUE's pickers show (message thread)
    bool applyComposed();                       // the sound of those four, loaded as a preset is: one step of undo
    bool dice (std::uint32_t parts, float reach, std::uint32_t seed);      // a roll of this sound: parts = the LockGroups that may move (the player's own locks still hold), reach 0..1. One step of undo
    bool isComposed() const { return getPresetIndex() == 0 && hasComposed.load(); }
    // ---- MAIN's header: how the window plays and looks (message thread; not saved), and what only the loudspeakers hear
    struct Desk { bool autoFire = false, loop = false, keys = false, tall = false; int unit = 1, toy = 1, fxToy = 1, fxMore = 0, view = 0, drawer = 0, lane = 0, popX = 0, popY = 0, drawerX = 0, drawerY = 0, fxBack = 0, playAmt = 0; std::array<juce::String, 8> srcPreset; std::array<int, 8> srcEngine {}; std::array<juce::String, 10> fxPreset; juce::String modPreset; int modAt = 0; } desk;      // unit: 0 seconds, 1 30 fps, 2 60 fps; toy: SPIRITS shows the large toy
    std::atomic<bool> behindWall { false }, inMono { false }, smallSpeaker { false };      // on what is played, never on a render

    Str presetName (int index) const override;  // index 0 while a composed sound holds it: the composed name
    Str listName (int index) const { return Base::presetName (index); }                            // the preset's own name, for lists

    // ---- sounds
    static bool takesSound (int engine) { return cnc::takesSound (engine); }
    bool readsFile (const Str& path) const { return store.reads (path); }
    Str soundFiles() const { return store.wildcard(); }                                        // for a file picker
    void importSounds (const juce::StringArray& paths, int layer);                             // one file, or on Witness several: a key each from 36 (C2) up
    void cancelImport (int layer);
    float importProgress (int layer) const { return store.progress (layer); }                  // 0..1 while a sound is read for this layer, else -1
    void clearSound (int layer);
    Str soundName (int layer) const;            // "" = none
    Str soundTrouble (int layer) const;         // why this layer's sound is not there, or ""
    std::shared_ptr<const cnc::Recording> sound (int layer) const;                             // to draw; may be null
    void sliceHits (int layer); void sliceEqual (int layer, int n); void clearSlices (int layer);
    void toggleSlice (int layer, float at);     // by hand: removes the one within 1 %, else adds one
    void moveSlice (int layer, int index, float at);

    void slicesToLayers (int layer);            // each slice of a Witness sound on an empty layer of its own, up to eight in all
    void slicesOverKeys (int layer);            // the slices from key 36 up, a key each

    // ---- one sound into many (CabalRender.h)
    cnc::Capture capture;                       // the last ten minutes of playing
    cnc::Shop& shop() { return *work; }
    cnc::vary::Sound heard() const;             // the sound as it is now, with its recordings
    // ---- presets of one source or one effect (CabalModules.h): the factory fourteen and the player's own, one JSON file each. layer 0..7, or fx 0..9 with layer -1.
    static juce::File moduleFolder (int layerEngine, int fx);      // Documents/Cabal/Module Presets/<engine or effect>
    static juce::Array<juce::File> moduleFiles (int layerEngine, int fx);
    void applyModule (int engine, int fx, int index, int layer);    // index: 0..9 the factory ones, then the player's files; one step of undo
    bool saveModule (const juce::String& name, int layer, int fx);  // the current source of the layer (fx -1), or the current effect
    // ---- presets of the modulation alone (CabalModPresets.h): the factory's, then the player's own, one JSON file each
    static juce::File modPresetFolder();                            // Documents/Cabal/Module Presets/Modulation
    static juce::Array<juce::File> modPresetFiles();
    void applyModPreset (int index);                                // -1: none; the factory's, then the files; one step of undo
    bool saveModPreset (const juce::String& name);                  // over one of the same name, if there is one: the window asks first
    static juce::File modPresetFile (const juce::String& name);     // where one of this name is kept; none if the name cannot be a file's
    static bool renameModPreset (const juce::File&, const juce::String& name);   // false if the name is another's
    static bool deleteModPreset (const juce::File&);                // to the computer's bin
    void applySound (const cnc::vary::Sound&);  // one step of undo; what belongs to the session stays
    void applySwell (const cnc::vary::Sound&, cnc::Store::Rec, cnc::Store::Block);   // the same, with the swell's recording
    bool presetSound (int index, cnc::vary::Sound&, bool& waiting, int use = 0);      // a preset without loading it; waiting: its recordings are still being read, ask again with the same Sound and waiting as it was
    int presetsVersion() const { return aboutGen; }
    std::vector<std::pair<std::int64_t, cnc::vary::Sound>> soundsBetween (std::int64_t from, std::int64_t to);      // the states heard in a stretch of the capture; the first is the one it began with
    void tell (const Str& s) { const juce::ScopedLock sl (guard); say (s); }

    // ---- the window's questions and wishes
    cnc::Dsp& engine() { return const_cast<cnc::Dsp&> (engineForUi()); }
    void playGesture (bool on);
    float gestureProgress() const;              // 0..1, -1 = none
    bool gestureReady() const;                  // false while the engine has no gesture yet
    bool gestureRunning() const;                // one that Play started
    double tempo() const { return bpm.load(); }
    Str takeMessage() { const juce::ScopedLock sl (guard); return std::exchange (message, Str()); }   // for the status line
    int presetsPicked() const { return picked.load(); }      // goes up each time a preset is loaded: the window lights itself up again
    int generation() const { return gen.load(); }   // goes up when undo, a preset or the project replaced everything: build the pages again
#if CABAL_FX
    // ---- the track's input, the last half minute always kept, for the engines that play a sound
    static constexpr int kTapeSeconds = 30;
    double tapeSeconds() const { return tapeSr > 0 ? (double) juce::jmin ((std::int64_t) tape[0].size(), tapeAt.load()) / tapeSr : 0; }
    void startTake() { takeFrom = tapeAt.load(); }
    double takeSeconds() const { return takeFrom < 0 || tapeSr <= 0 ? -1 : (double) (tapeAt.load() - takeFrom) / tapeSr; }       // -1 = not recording
    bool endTake (int layer) { const auto a = std::exchange (takeFrom, (std::int64_t) -1); return a >= 0 && keepInput (a, layer); }
    bool keepLast (double seconds, int layer) { return keepInput (tapeAt.load() - (std::int64_t) (seconds * tapeSr), layer); }
    void copyTape (float* peaks, int n, double seconds) const;                                 // the loudest of n equal stretches, to draw
#endif
    juce::File userPresetFolder() const override;                                              // one folder for the instrument and the effect
    juce::MidiKeyboardState keys;               // notes from the window's keyboard

    void prepareToPlay (double sr, int block) override;
    void setNonRealtime (bool) noexcept override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

private:
    using Values = std::array<float, cnc::kNumParams>; using Shared = std::shared_ptr<const cnc::State>;
    struct Step { std::vector<std::array<float, 3>> par; Shared from, to; int abFrom = 0, abTo = 0; juce::uint32 when = 0; bool quick = false; std::string name; };   // par: index, before, after; quick: made without holding the mouse (wheel, arrows)
    struct Side { Shared st; Values par {}; };
    static Str nameOf (const Step& s) { if (! s.name.empty()) return s.name; if (s.abFrom != s.abTo) return "A to B"; if (s.par.size() == 1 && s.from == s.to) return cnc::control ((int) s.par[0][0]).name; return "change"; }
    struct About { Str name, tags, author, text, description; int type = -1; juce::File file; };
    struct Cc { std::uint8_t cc, channel, value; };

    void timerCallback() override; void handleAsyncUpdate() override { service(); }
    void remember(); void service();                             // queue of controllers, finished sounds, the open step
    void open (bool byController = false); void changed(); void close(); void tryClose(); bool walk (bool);
    void push(); void syncLayers();
    Shared shot(); Values values() const { Values v; for (int i = 0; i < cnc::kNumParams; ++i) v[(size_t) i] = getParam (i); return v; }
    void restore (int i, float plain); void replaceAll (const Values&, const cnc::State&);
    void drainControllers (bool offline); void controller (const Cc&, bool offline); void noteWaiting();
    std::vector<std::uint64_t> soundsOf (const cnc::State&) const; void tidy(); void say (const Str& s) { if (s.isNotEmpty()) message = s; }
    const About* aboutOf (int index) const; void readAbout(); void put (int c, float v); bool mouseHeld() const; juce::int64 lastPress() const;
    template <class F> void rewrite (F&& f);    // the same correction in every state that is remembered
    void imported (int, const std::vector<std::uint64_t>&);

#if CABAL_FX
    std::vector<float> tape[2]; std::atomic<std::int64_t> tapeAt { 0 }; double tapeSr = 0; std::int64_t takeFrom = -1; bool keepInput (std::int64_t from, int layer);
#endif
    juce::CriticalSection guard;
    cnc::State st; std::atomic<int> gen { 0 }, picked { 0 }; int stateGen = 0; Shared lastShot; int lastShotGen = -1; Str message;
    std::array<std::shared_ptr<cnc::LayerData>, cnc::kLayers> layerNow {}; const cnc::Recording* swellNow = nullptr;
    struct Open { std::string name; bool on = false, dirty = false, soft = false, cc = false; int held = 0, ab = 0; juce::int64 mouse = 0; juce::uint32 last = 0; Values before {}; Shared from; std::bitset<cnc::kNumParams> touched; } step;
    Str composed; std::atomic<bool> hasComposed { false }; mutable std::string composedText; mutable Values composedValues {}; mutable int composedGen = -1; mutable bool composedEdited = false; void setComposed (const Str&);
    bool applying = false; std::deque<Step> back, fwd; int ab = 0; Side other; bool otherUsed = false;
    std::vector<About> about; mutable std::string editedText; mutable int editedIndex = -2, editedGen = -1, aboutGen = 0, editedAbout = -1; mutable bool edited = false;
    std::atomic<bool> learning { false }; bool gaveUp = false; std::array<Cc, 2048> ccMem {}; juce::AbstractFifo ccQueue { 2048 }; std::array<std::uint32_t, 32> waiting {}; std::uint32_t waitCount = 0;
    std::atomic<double> bpm { 120.0 }; int ticks = 0;
    std::array<juce::RangedAudioParameter*, cnc::kNumParams> par {};
    void monitor (juce::AudioBuffer<float>&); std::array<std::array<float, 8>, 8> monZ {}; float monSr = 48000;
    cnc::Store store; std::shared_ptr<const cnc::vary::Lib> libOf (const cnc::State&, bool& waiting); std::array<Shared, 2> lent; std::array<int, 2> lentFor { -1, -1 }; std::deque<std::pair<std::int64_t, Shared>> past; juce::uint32 pastAt = 0;      // lent: the presets whose sounds Similar (0) and Cross (1) use; past: what the capture was played with
    std::unique_ptr<cnc::Shop> work;
    cnc::impact::Rig front; bool wasFront = false;      // wasFront: the audio thread's own
};
