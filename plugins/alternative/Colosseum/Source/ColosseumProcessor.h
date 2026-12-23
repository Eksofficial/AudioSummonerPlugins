#pragma once

#include "SkProcessor.h"
#include "ColosseumDsp.h"
#include <deque>
#include <map>

struct ColosseumTraits
{
    using Dsp  = col::Dsp;
    using View = col::Dsp::View;
    static constexpr bool isInstrument = true;    // MIDI in (SkInstrument.h)
    static constexpr bool kLink = true;           // Summoner Link: Puppeteer can move any control
    static constexpr bool kSanitizeInput = true;  // a bad sample never reaches the engine
    static constexpr bool kSnapToggles = true;    // switches and choices take whole values from automation
    static constexpr int kNumParams = col::kNumParams;
    static constexpr bool hasMemory = false;      // the containers keep their own files (ColosseumBank.h)
    static constexpr int kCeilingParam = col::pCeil;
    static constexpr int kKeepFirst = col::pHitMode, kKeepLast = col::kNumParams - 1;   // presets leave the hit frame, the layers' mix and the output alone
    static const sk::ParamInfo* params() { return col::params(); }
    static const std::vector<sk::Preset>& presets() { return col::presets(); }
    static const char* name() { return "Colosseum"; }
    static double tailSeconds() { return 8.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return col::help (i); }
};

// What the kit's processor does not have: the containers' files (loaded on a thread of their own, saved as paths) and an Undo that
// knows about them.
class ColosseumProcessor : public sk::SkProcessor<ColosseumTraits>, private juce::AudioProcessorListener
{
public:
    using Base = sk::SkProcessor<ColosseumTraits>;
    ColosseumProcessor();
    ~ColosseumProcessor() override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    col::Library& library() const { return engineForUi().library(); }
    col::Takes takes() const { return engineForUi().takes(); }

    // ---- the containers (message thread; each is one Undo step) ----
    struct Dropped { int added = 0, duplicates = 0, overLimit = 0, notAudio = 0, folders = 0; juce::String firstBad; };
    Dropped addFiles (int lane, const juce::StringArray& paths);
    void removeFile (int lane, std::uint32_t id);
    void clearLane (int lane);
    bool loadSet (const juce::File&);          // every container from a set file (.colosseum)
    bool saveSet (const juce::File&) const;
    void findMissing (const juce::File& folder);   // looks for missing files by name, on the loader's thread
    juce::String loaderMessage();                   // what the loader has to say (once), or empty

    void rerollTakes();                        // new takes for the layers that are not locked, and play
    void typeSeed (int n);
    int shownSeed() const { return (int) (currentSeed() >> 1); }

    // ---- Undo: one step for each gesture in the window, each edit of the containers and each Reroll. What the host moves by
    // automation never makes a step. ----
    void flushGestures();                      // the window calls this between gestures
    bool canUndo() const { return ! undo.empty() || ! touched.empty(); }
    bool canRedo() const { return ! redo.empty(); }
    void step (bool back);

private:
    struct Step
    {
        std::vector<std::pair<int, std::pair<float, float>>> params;    // (index, (before, after))
        bool hasFiles = false, hasTakes = false;
        col::Files files; col::Takes takes; unsigned int seed = 0;       // the other side: swapped with what is there when the step is taken
    };
    void push (Step);
    void beforeFiles (Step&) const;
    void edited();
    void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
    void audioProcessorChanged (juce::AudioProcessor*, const juce::AudioProcessorListener::ChangeDetails&) override {}
    void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int) override;
    void audioProcessorParameterChangeGestureEnd (juce::AudioProcessor*, int) override;

    std::deque<Step> undo, redo;
    std::map<int, float> touched; int openGestures = 0; bool replaying = false;

    class Loader : public juce::Thread
    {
    public:
        explicit Loader (col::Library& l) : juce::Thread ("Colosseum loader"), lib (l) {}
        void run() override;
        void find (const juce::File& folder) { { const juce::ScopedLock sl (lock); searchIn = folder; } wake(); }
        void wake() { if (! isThreadRunning()) startThread (juce::Thread::Priority::background); notify(); }
        juce::String message() { const juce::ScopedLock sl (lock); auto m = said; said = {}; return m; }
    private:
        void search (const juce::File& folder);
        col::Library& lib;
        juce::CriticalSection lock; juce::File searchIn; juce::String said;
        bool haveStandins = false;
    };
    Loader loader;
};
