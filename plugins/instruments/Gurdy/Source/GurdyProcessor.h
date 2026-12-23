#pragma once

#include "SkProcessor.h"
#include "GurdyDsp.h"
#include "GurdyExport.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <chrono>
#include <deque>
#include <thread>

struct GurdyTraits
{
    static constexpr bool kSanitizeInput = true;   // a NaN / Inf from upstream counts as silence (SkProcessor.h)
    using Dsp  = gdy::Dsp;
    using View = gdy::Dsp::View;
    static constexpr bool isInstrument = true;   // MIDI in (SkInstrument.h)
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can move any control
    static constexpr float kDefaultUiScale = 1.35f;   // the window opens a little larger than the house's 1.15: the pattern grid is dense
    static constexpr int kNumParams = gdy::kNumParams;
    static constexpr bool hasMemory = false;
    static constexpr int kCeilingParam = -1;
    // presets leave the clock, Pattern On, the pitch bend range and the mod wheel's target alone
    static constexpr int kKeepFirst = gdy::pSync, kKeepLast = gdy::pWheel;
    static const sk::ParamInfo* params() { return gdy::kParams; }
    static const std::vector<sk::Preset>& presets() { return gdy::presets(); }
    static const char* name() { return "Gurdy"; }
    static double tailSeconds() { return 8.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return gdy::help (i); }
};

// The kit's processor, with Gurdy's own:
//  - User presets carry the patterns: saving one adds a <GurdyPattern text="gurdy3;..."/> element to the preset file
//    (the kit reads only its Param elements, so the file stays a normal preset), and loading one brings the patterns
//    back. A preset saved before 0.2.0 has none, and leaves the patterns as they are. (No separate pattern files.)
//  - The kit passes All Notes Off (CC 123) and All Sound Off (CC 120) to the engine the same way; this looks at the
//    block's MIDI first and tells the engine which is which, in order, so All Sound Off can silence at once.
//  - The window's tools, all on the message thread: staging whole sets of patterns (undo, redo), keeping the pattern
//    on a preset change, the undo history (kept here, so it outlives the window), the MIDI file of the pattern and
//    the stems, rendered on a background thread by a private engine (GurdyExport.h).
class GurdyProcessor : public sk::SkProcessor<GurdyTraits>
{
public:
    using Base = sk::SkProcessor<GurdyTraits>;
    static constexpr int kUndoMax = 100;

    ~GurdyProcessor() override { stems.cancel.store (true); stems.stopThread (4000); }

    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override
    {
        std::uint8_t kinds[64]; int n = 0;
        for (const auto meta : midi)
        {
            const auto m = meta.getMessage();
            if (m.isNoteOn() || m.isNoteOff()) continue;
            if (m.isAllNotesOff() || m.isAllSoundOff()) { if (n < 64) kinds[n++] = m.isAllSoundOff() ? 1 : 0; }
        }
        engine().setAllOffKinds (kinds, n);
        Base::processBlock (buffer, midi);
    }

    //==========================================================================
    // presets
    bool saveUserPreset (const juce::String& name) override
    {
        if (! Base::saveUserPreset (name)) return false;
        const auto file = userPresetFolder().getChildFile (juce::File::createLegalFileName (name.trim()) + kPresetExt);
        if (auto xml = juce::XmlDocument::parse (file); xml != nullptr && xml->hasTagName ("AudioSummonerPreset"))
        {
            const std::string s = gdy::Dsp::bankToText (engine().readBank());
            xml->deleteAllChildElementsWithTagName ("GurdyPattern");
            xml->createNewChildElement ("GurdyPattern")->setAttribute ("text", juce::String::fromUTF8 (s.c_str(), (int) s.size()));
            xml->writeTo (file);
        }
        return true;
    }

    void applyPreset (int index) override
    {
        const bool keep = keepUserPatternOnce; keepUserPatternOnce = false;
        std::string text; bool has = false;
        if (isUserPreset (index) && ! keep) has = patternOfUserPreset (presetName (index), text);
        Base::applyPreset (index);
        if (has)
        {
            gdy::Bank b = engine().readBank();
            if (gdy::Dsp::textToBank (text, b)) stageBank (b, false, 0);
        }
    }

    // A preset that sets the patterns: the first five factory presets set the pattern on show, the songs and user
    // presets (0.2.0 on) all four.
    bool presetSetsPattern (int index) const
    {
        if (! isUserPreset (index)) return juce::isPositiveAndBelow (index, numFactoryPresets());
        std::string t; return patternOfUserPreset (presetName (index), t);
    }
    // A factory song (0.5.0's presets): sets all four patterns and the chain.
    bool presetIsSong (int index) const { return ! isUserPreset (index) && index >= 5 && index < numFactoryPresets(); }
    // The window: a preset's sounds only, the patterns as they are.
    void applyPresetKeepingPattern (int index)
    {
        if (isUserPreset (index)) keepUserPatternOnce = true; else engine().keepPatternOnNextPreset (true);
        applyPreset (index);
        keepUserPatternOnce = false;
    }

    //==========================================================================
    // patterns from the window

    // A whole set of patterns (undo, redo, a user preset). Waits up to 100 ms for the audio thread to take in the one
    // before; false if it did not (the audio is stopped).
    bool stageBank (const gdy::Bank& b, bool keepCur, std::uint8_t edited)
    {
        for (int i = 0; i < 100; ++i)
        {
            if (engine().stageBank (b, keepCur, edited)) return true;
            std::this_thread::sleep_for (std::chrono::milliseconds (1));
        }
        return false;
    }
    gdy::Bank bankSnapshot() const { return engineForUi().readBank(); }
    void keepPatternOnNextPreset (bool keep) { engine().keepPatternOnNextPreset (keep); }

    // Undo history of pattern edits (the window pushes the patterns as they were before each edit).
    void pushUndo (const gdy::Bank& before)
    {
        undoStack.push_back (before);
        while ((int) undoStack.size() > kUndoMax) undoStack.pop_front();
        redoStack.clear();
    }
    bool canUndo() const { return ! undoStack.empty(); }
    bool canRedo() const { return ! redoStack.empty(); }
    // current: the patterns now; the ones to go back (forward) to come out in `out`
    bool undo (const gdy::Bank& current, gdy::Bank& out) { return step (undoStack, redoStack, current, out); }
    bool redo (const gdy::Bank& current, gdy::Bank& out) { return step (redoStack, undoStack, current, out); }

    //==========================================================================
    // exports
    static juce::File exportFolder()
    {
        auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
       #if JUCE_MAC
        base = base.getChildFile ("Application Support");
       #endif
        return base.getChildFile ("Audio Summoner").getChildFile ("Renders").getChildFile ("Gurdy");
    }

    // The pattern on show (or the chain, if it is on) as a MIDI file; an empty File if it could not be written.
    juce::File writeMidi (double bpm)
    {
        const gdy::Bank b = bankSnapshot();
        const int root = juce::roundToInt (getParam (gdy::pKey)), mode = juce::roundToInt (getParam (gdy::pMode)), oct = juce::roundToInt (getParam (gdy::pOctave)) - 1;
        const auto bytes = gdy::xport::patternToMidi (b, b.chainOn, root, mode, oct, bpm, getParam (gdy::pSwing) / 100.0);
        const juce::String name = b.chainOn && b.chainLen() > 0 ? juce::String ("Gurdy chain") : juce::String ("Gurdy pattern ") + juce::String::charToString ((juce::juce_wchar) ('A' + b.cur));
        auto f = exportFolder().getChildFile (name + ".mid");
        exportFolder().createDirectory();
        if (! f.replaceWithData (bytes.data(), bytes.size())) return {};
        return f;
    }

    // Stems: rendered by a private engine on a background thread. bars 1, 2, 4 or 8.
    enum class StemState { idle, running, done, failed };
    bool startStems (int bars, double bpm)
    {
        if (stems.isThreadRunning()) return false;
        gdy::xport::StemJob j;
        j.params.resize ((size_t) gdy::kNumParams);
        for (int i = 0; i < gdy::kNumParams; ++i) j.params[(size_t) i] = getParam (i);
        j.bank = bankSnapshot();
        j.seed = currentSeed() != 0u ? currentSeed() : 1u;
        j.sr = engineSampleRate() >= 8000.0 ? engineSampleRate() : 48000.0;
        j.bpm = juce::jlimit (20.0, 400.0, bpm);
        j.bars = juce::jlimit (1, 8, bars);
        stems.job = std::move (j);
        { const juce::ScopedLock sl (stems.lock); stems.files.clear(); }
        stems.cancel.store (false); stems.progress.store (0.0f); stems.state.store ((int) StemState::running);
        stems.startThread (juce::Thread::Priority::low);
        return true;
    }
    void cancelStems() { stems.cancel.store (true); }
    StemState stemState() const { return (StemState) stems.state.load(); }
    float stemProgress() const { return stems.progress.load(); }
    juce::StringArray stemFiles() const { const juce::ScopedLock sl (stems.lock); return stems.files; }

private:
    static constexpr const char* kPresetExt = ".aspreset";   // the kit's user preset extension

    // the engine's message-thread calls (all thread safe: atomics, staging and the sequence counter)
    gdy::Dsp& engine() { return const_cast<gdy::Dsp&> (engineForUi()); }

    bool patternOfUserPreset (const juce::String& name, std::string& out) const
    {
        for (auto& f : userPresetFolder().findChildFiles (juce::File::findFiles, false, juce::String ("*") + kPresetExt))
            if (auto xml = juce::XmlDocument::parse (f); xml != nullptr && xml->hasTagName ("AudioSummonerPreset")
                && xml->getStringAttribute ("plugin") == GurdyTraits::name() && xml->getStringAttribute ("name", f.getFileNameWithoutExtension()) == name)
            {
                if (auto* e = xml->getChildByName ("GurdyPattern")) { out = e->getStringAttribute ("text").toStdString(); return ! out.empty(); }
                return false;
            }
        return false;
    }

    static bool step (std::deque<gdy::Bank>& from, std::deque<gdy::Bank>& to, const gdy::Bank& current, gdy::Bank& out)
    {
        if (from.empty()) return false;
        out = from.back(); from.pop_back();
        to.push_back (current);
        while ((int) to.size() > kUndoMax) to.pop_front();
        return true;
    }

    struct StemThread : juce::Thread
    {
        StemThread() : juce::Thread ("Gurdy stems") {}
        gdy::xport::StemJob job;
        std::atomic<int> state { 0 };
        std::atomic<float> progress { 0.0f };
        std::atomic<bool> cancel { false };
        juce::StringArray files; juce::CriticalSection lock;

        void run() override
        {
            gdy::xport::StemResult res;
            const bool ok = gdy::xport::renderStems (job, res, cancel, &progress);
            if (cancel.load()) { state.store ((int) StemState::idle); return; }
            if (! ok) { state.store ((int) StemState::failed); return; }
            const auto folder = exportFolder().getChildFile ("Stems " + juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H-%M-%S"));
            if (! folder.createDirectory()) { state.store ((int) StemState::failed); return; }
            const juce::String tag = juce::String (juce::roundToInt (job.bpm)) + " bpm " + juce::String (job.bars) + (job.bars == 1 ? " bar" : " bars");
            juce::StringArray out;
            for (int c = 0; c < gdy::kStems; ++c)
            {
                const auto f = folder.getChildFile ("Gurdy " + juce::String (gdy::xport::kStemNames[c]) + " " + tag + ".wav");
                if (! writeWav (f, res.L[c], res.R[c], job.sr)) { state.store ((int) StemState::failed); return; }
                out.add (f.getFullPathName());
            }
            { const juce::ScopedLock sl (lock); files = out; }
            state.store ((int) StemState::done);
        }

        static bool writeWav (const juce::File& f, const std::vector<float>& L, const std::vector<float>& R, double sr)
        {
            f.deleteFile();
            std::unique_ptr<juce::OutputStream> os (f.createOutputStream().release());
            if (os == nullptr) return false;
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), sr, 2, 24, {}, 0));
            if (w == nullptr) return false;
            os.release();   // the writer owns the stream now
            const float* ch[2] = { L.data(), R.data() };
            return w->writeFromFloatArrays (ch, 2, (int) L.size());
        }
    } stems;

    bool keepUserPatternOnce = false;
    std::deque<gdy::Bank> undoStack, redoStack;
};
