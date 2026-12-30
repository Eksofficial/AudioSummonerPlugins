// A preset brings its pattern: the five machines' real processors and windows (JUCE, Linux, no DAW). Built against the screenshot harness's objects by
// preset_pattern_test.sh. MACHINE is the plugin's name and NS its namespace. `songs` prints what every song leaves behind, to compare two versions of the code.
#define STR2(x) #x
#define STR(x) STR2 (x)
#define CAT2(a, b) a##b
#define CAT(a, b) CAT2 (a, b)
#include <juce_gui_basics/juce_gui_basics.h>
#include STR (CAT (MACHINE, Processor.h))
using Proc = CAT (MACHINE, Processor);
using sk::steps::Pattern;

static int bad = 0;
static void check (bool ok, const juce::String& what) { if (! ok) { ++bad; std::printf ("  FAIL  %s\n", what.toRawUTF8()); } }
static Pattern& pat (Proc& p) { return p.engineForUi().pattern(); }
static void pump (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }

#ifdef SONGS
juce::AudioProcessorEditor* CAT (MACHINE, Traits)::createEditor (sk::SkProcessorBase&) { return nullptr; }
#else
// the steps of a page as text, to compare one page with another
static std::string page (const sk::steps::Page& g) { Pattern q; q.copy (g); q.voices = sk::steps::kLanes; return q.save(); }
static void own (const Proc& p, Pattern& q, int preset) { const auto& s = p.engineForUi().pattern(); q.tuned = s.tuned; q.voices = s.voices; q.strokes = s.strokes; q.markAlone = s.markAlone; NS::showOff (q, preset); }
static bool holds (Proc& p, int preset) { auto& s = pat (p); auto q = std::make_unique<Pattern>(); own (p, *q, preset); return page (s) == page (*q) && s.note == q->note && s.scale == q->scale && ! s.keyChosen; }
static void mess (Pattern& s, int by) { for (int c = 0; c < s.lanes() * sk::steps::kMax; c += 3) { s.on[c] = 1; s.velocity[c] = (std::uint8_t) (20 + (c * 7 + by) % 100); s.chance[c] = 66; } s.length = 13 + by % 9; s.rate = 2; s.swing = 31; }

struct Head : juce::AudioPlayHead
{
    double ppq = 0; bool on = true;
    juce::Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setBpm (120.0); i.setPpqPosition (ppq); i.setIsPlaying (on); return i; }
};
struct Run
{
    Proc& p; Head head; juce::AudioBuffer<float> b; juce::MidiBuffer m; double peak = 0; bool finite = true; int lastNow = -1, jumps = 0;
    explicit Run (Proc& q) : p (q) { p.setPlayHead (&head); p.setPlayConfigDetails (0, 2, 48000.0, 480); p.prepareToPlay (48000.0, 480); b.setSize (juce::jmax (2, p.getTotalNumOutputChannels()), 480); }
    ~Run() { p.setPlayHead (nullptr); }
    void go (int blocks)
    {
        for (int i = 0; i < blocks; ++i)
        {
            b.clear(); m.clear(); p.processBlock (b, m); if (head.on) head.ppq += 480.0 / 48000.0 * 2.0;
            for (int c = 0; c < b.getNumChannels(); ++c) for (int k = 0; k < 480; ++k) { const float x = b.getSample (c, k); finite = finite && std::isfinite (x); peak = std::max (peak, (double) std::abs (x)); }
        }
    }
};

static void presetsAndUndo()
{
    Proc p; auto& s = pat (p); check (s.empty() && p.getPresetIndex() == 0, "a new one starts without a pattern");
    s.kept[1].on[3] = 1; s.kept[1].length = 7; s.kept[3].on[9] = 1; const auto b = page (s.kept[1]), d = page (s.kept[3]);
    s.withHost = false; s.play = true; mess (s, 4); const auto mine = s.save();
    for (int i = 0; i < p.numFactoryPresets(); ++i) { p.applyPreset (i); check (holds (p, i) && ! s.empty(), "preset " + juce::String (i) + " brings its pattern"); }
    for (int k = 0; k < 70; ++k) p.applyPreset (k % p.numFactoryPresets());
    check (page (s.kept[1]) == b && page (s.kept[3]) == d, "B and D stay"); check (! s.withHost && s.play, "Host and Play stay");
    check (s.undo() && s.save() == mine, "one Undo brings the edited pattern back after any number of presets"); check (! s.canUndo(), "and nothing is left before it");
    // an edit after a preset is a pattern of the player's own again
    p.applyPreset (3); const auto was = s.save(); s.remember (was); s.velocity[0] = 11; s.on[0] = 1; const auto edited = s.save(); p.applyPreset (5); p.applyPreset (6);
    check (s.undo() && s.save() == edited, "Undo: the edited preset pattern"); check (s.undo() && s.save() == was, "Undo: the edit"); check (s.undo() && s.save() == mine, "Undo: the first pattern");
    // on another letter
    s.change (2); p.applyPreset (4); check (s.slot == 2 && holds (p, 4), "on C it fills C"); check (page (s.kept[1]) == b, "and leaves B");
    // from the host
    p.setCurrentProgram (7); check (holds (p, 7) && p.getPresetIndex() == 7, "the host's program change brings it too");
    // the same preset again after an edit
    mess (s, 2); p.applyPreset (7); check (holds (p, 7), "the same preset again starts its pattern afresh");
}

static void sessions()
{
    juce::MemoryBlock state; std::string text;
    { Proc p; p.applyPreset (6); mess (pat (p), 8); pat (p).kept[2].on[5] = 1; text = p.engineForUi().saveExtra(); p.getStateInformation (state); }
    for (int window = 0; window < 3; ++window)
    {
        Proc p; if (window == 2) p.applyPreset (9); std::unique_ptr<juce::AudioProcessorEditor> e; if (window == 2) { e.reset (p.createEditor()); pump (250); }
        p.setStateInformation (state.getData(), (int) state.getSize()); if (p.getCurrentProgram() != 6) check (false, "the session's preset"); 
        if (window == 1) e.reset (p.createEditor()); pump (window ? 350 : 20);
        check (p.engineForUi().saveExtra() == text, "an opened project keeps its own pattern (window " + juce::String (window) + ")"); check (! pat (p).canUndo(), "with no Undo from before");
    }
    // one from before this version: a preset and an empty pattern
    { Proc p; p.applyPreset (6); pat (p).clear(); juce::MemoryBlock old; p.getStateInformation (old); Proc q; q.setStateInformation (old.getData(), (int) old.getSize()); std::unique_ptr<juce::AudioProcessorEditor> e (q.createEditor()); pump (300); check (pat (q).empty(), "an old project without a pattern stays without one"); }
}

static void ownPresets()
{
    Proc p; auto& s = pat (p); p.applyPreset (2); mess (s, 5); s.note = 40; s.keyChosen = true; s.scale = 3; s.kept[1].on[2] = 1; s.change (1); s.on[8] = 1; s.change (0); const auto text = s.save();
    check (p.saveUserPreset ("Mine"), "saved"); const int at = p.getPresetIndex(); check (p.isUserPreset (at), "it is chosen");
    p.applyPreset (1); s.kept[1].wipe(); s.withHost = false; const auto before = s.save(); p.applyPreset (at); s.withHost = true; check (s.save() == text, "a preset of your own brings its four patterns, key and scale"); s.withHost = false;
    check (s.undo() && s.save() == before, "and Undo takes all four back");
    // saved while B was on show
    s.withHost = true; s.load (text); s.change (1); const auto onB = s.save(); p.saveUserPreset ("On B"); int b = -1; for (int i = 0; i < p.numPresets(); ++i) if (p.presetName (i) == "On B") b = i;
    p.applyPreset (0); s.change (0); p.applyPreset (b); check (s.save() == onB, "saved on B: B is on show again");
    // a file from before
    auto f = p.userPresetFolder().getChildFile ("Mine.aspreset"); if (auto x = juce::XmlDocument::parse (f)) { check (x->hasAttribute ("steps"), "the file has the patterns"); x->removeAttribute ("steps"); x->setAttribute ("name", "Old"); x->writeTo (f.getSiblingFile ("Old.aspreset")); } else check (false, "the file");
    p.refreshUserPresets(); int o = -1; for (int i = 0; i < p.numPresets(); ++i) if (p.presetName (i) == "Old") o = i; mess (s, 3); const auto keep = s.save(); p.applyPreset (o); check (o >= 0 && s.save() == keep, "an older preset of your own leaves the pattern alone");
    // it still loads in a project, with the window open on it
    p.applyPreset (at < o ? p.numFactoryPresets() : at); const auto now = p.engineForUi().saveExtra(); juce::MemoryBlock st; p.getStateInformation (st); Proc q; q.setStateInformation (st.getData(), (int) st.getSize()); std::unique_ptr<juce::AudioProcessorEditor> e (q.createEditor()); pump (300);
    check (q.engineForUi().saveExtra() == now, "a project on a preset of your own keeps its pattern");
}

static void window()
{
    Proc p; std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor()); pump (250); auto& s = pat (p);
    for (int i : { 5, 12, 12, 3 }) { p.applyPreset (i); pump (180); check (holds (p, i), "with the window open, preset " + juce::String (i)); s.note = 50; s.keyChosen = true; pump (180); }
}

static void dice()
{
    Proc p; auto& s = pat (p); mess (s, 1); const auto mine = s.save(); p.applyPreset (4); const auto four = s.save(); std::vector<float> v; for (int i = 0; i < p.numParams(); ++i) v.push_back (p.getParam (i));
    p.playSong (3); check (s.save() != four && p.rollCanUndo(), "a song plays its own steps"); p.rollUndo(); bool same = p.getPresetIndex() == 4; for (int i = 0; i < p.numParams(); ++i) same = same && std::abs (p.getParam (i) - v[(size_t) i]) < 1e-3f; check (same && s.save() == four, "the Muster's Undo takes a song back whole");
    check (s.undo() && s.save() == mine, "and the steps' Undo still has the player's pattern");
    p.rollOwn ({ sk::roll::kAll, sk::roll::kVary, 77u }); const auto rolled = s.save(); p.applyPreset (8); check (holds (p, 8) && ! p.rollCanUndo(), "a preset after the dice"); check (s.undo() && s.save() == rolled, "Undo: what the dice gave");
}

static void playing()
{
    // the presets change while the host plays: the place in the bar goes on, what plays is the new pattern, nothing hangs
    Proc p; Run r (p); auto& s = pat (p); p.applyPreset (0);
    for (int k = 0; k < 24; ++k)
    {
        p.applyPreset ((k * 7) % p.numFactoryPresets()); r.go (9 + k % 13); const double step = sk::steps::rateQuarters (s.rate), at = (r.head.ppq - 0.02) / step; const int now = s.now;
        check (std::abs (((int) std::floor (at + 1e-6) % s.length) - now) <= 1 || now == 0 || now == s.length - 1, "it goes on at its place in the bar (" + juce::String (now) + " at " + juce::String (at) + ")");
    }
    check (r.finite, "no NaN"); check (r.peak > 0.02 && r.peak < 4.0, "it sounds: peak " + juce::String (r.peak)); std::printf ("  peak %.2f\n", r.peak);
    r.head.on = false; r.go (1200); r.peak = 0; r.go (50); check (r.peak < 1e-3, "after Stop it falls silent: " + juce::String (r.peak));
    // from another thread than the audio, as in a host
    r.head.on = true; std::atomic<bool> stop { false }; std::thread t ([&] { while (! stop) { r.go (1); std::this_thread::sleep_for (std::chrono::microseconds (300)); } }); for (int k = 0; k < 400; ++k) { p.applyPreset (k % p.numFactoryPresets()); if (k % 5 == 0) s.undo(); juce::Thread::sleep (2); } stop = true; t.join(); p.applyPreset (1); check (r.finite && holds (p, 1), "400 changes against the audio thread");
}
#endif

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui; juce::ignoreUnused (argc, argv);
   #ifdef SONGS
    for (int i = 0; i < 24; ++i) { Proc p; auto& s = pat (p); s.on[2] = 1; s.note = 44; s.withHost = false; p.playSong (i); std::printf ("%d %d %s\n", i, p.getPresetIndex(), s.save().c_str()); for (int k = 0; k < p.numParams(); ++k) std::printf ("%g ", (double) p.getParam (k)); std::printf ("\n"); s.undo(); std::printf ("%s %d\n", s.save().c_str(), (int) s.canUndo()); }
   #else
    std::printf ("%s\n", STR (MACHINE)); presetsAndUndo(); sessions(); ownPresets(); window(); dice(); playing(); std::printf (bad ? "%d FAILED\n" : "  all passed\n", bad);
   #endif
    return bad ? 1 : 0;
}
