// Colosseum's processor and window, without a DAW: files dropped, loaded, undone, saved, lost and found, played through
// processBlock, exported from the window, and pictures of the window with sounds in it. It needs JUCE, so it is built next to the
// screenshot tool (tools/screenshots): one more program from its CMakeLists.txt with this file in place of main.cpp, the plugin's
// own objects and include folders. Set HOME and TMPDIR to new, empty folders first: it writes files.
//   plugin_test <new, empty folder for its sounds and pictures>
#include "ColosseumProcessor.h"
#include "ColosseumStandins.h"
#include "ColosseumRender.h"
#include "SkRender.h"
#include <cstdio>

juce::AudioProcessor* createPluginFilter_plugin();
using namespace col;
static int bad = 0;
#define CHECK(c, ...) do { if (! (c)) { ++bad; std::printf ("  FAIL "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static void spin (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }
static juce::File wav (const juce::File& f, const Sample& s)
{
    render::File x; x.channels = 1; x.audio.assign (s.l(), s.l() + s.len);
    const auto b = render::wavBytes (x, s.rate); f.getParentDirectory().createDirectory(); f.replaceWithData (b.data(), b.size()); return f;
}
static bool loaded (ColosseumProcessor& p) { for (int i = 0; i < 1000 && p.library().numLoading() > 0; ++i) spin (5); spin (50); return p.library().numLoading() == 0; }
static std::vector<float> play (juce::AudioProcessor& p, int blocks, int ch, bool note, int bs = 512)
{
    juce::AudioBuffer<float> b (ch, bs); std::vector<float> o;
    for (int k = 0; k < blocks; ++k)
    {
        b.clear(); juce::MidiBuffer m; if (k == 0 && note) m.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 127), 100);
        p.processBlock (b, m); for (int i = 0; i < bs; ++i) o.push_back (b.getSample (0, i));
    }
    return o;
}
static float peakOf (const std::vector<float>& o) { float k = 0; for (float x : o) { CHECK (std::isfinite (x), "NaN"); k = juce::jmax (k, std::abs (x)); } return k; }
static juce::Button* button (juce::Component& c, const juce::String& t)
{
    if (auto* b = dynamic_cast<juce::Button*> (&c)) if (b->getButtonText() == t && b->isVisible()) return b;
    for (auto* k : c.getChildren()) if (k->isVisible()) if (auto* b = button (*k, t)) return b;
    return nullptr;
}
static void all (juce::Component& c, const std::function<void (juce::Component&)>& f) { f (c); for (auto* k : c.getChildren()) all (*k, f); }
static void picture (juce::Component& c, const juce::File& f) { const auto i = c.createComponentSnapshot (c.getLocalBounds(), true, 2.0f); juce::FileOutputStream o (f); juce::PNGImageFormat().writeImageToStream (i, o); }
static void set (ColosseumProcessor& p, int i, float v) { p.setParamFromUi (i, v); }
static std::unique_ptr<ColosseumProcessor> make()
{
    auto p = std::unique_ptr<ColosseumProcessor> (dynamic_cast<ColosseumProcessor*> (createPluginFilter_plugin()));
    p->setPlayConfigDetails (0, 2, 48000.0, 512); p->prepareToPlay (48000.0, 512); return p;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 2) { std::puts ("plugin_test <new, empty folder>"); return 2; }
    const juce::File dir (argv[1]); grimoire::setStyle (grimoire::Style::grimoire);
    const auto snd = dir.getChildFile ("sounds");
    auto p = make();
    juce::StringArray in[kLanes];
    static const char* const stem[kLanes] = { "FOL_Leather_Mail_Swing", "FOOT_Boot_Stone", "VOX_Hero_Effort", "MAG_Charge_Ember", "MAG_Cast_Whip", "MAG_Fireball_Flight", "WHSH_Longsword_Swing", "IMP_Sword_Plate_Heavy", "MAG_Fire_Burst", "VOX_Guard_Pain", "DEB_Stone_Small", "SWT_Bell_Low" };
    for (int l = 0; l < kLanes; ++l) for (int k = 0; k < 6; ++k)
        in[l].add (wav (snd.getChildFile (juce::String (stem[l]) + "_" + juce::String (k + 1).paddedLeft ('0', 2) + ".wav"), *standin (l, k)).getFullPathName());
    auto ready = [&p] { return p->library().numWith (Status::ready); };

    std::puts ("files");
    const auto t0 = juce::Time::getMillisecondCounterHiRes();
    for (int l = 0; l < kLanes; ++l) CHECK (p->addFiles (l, in[l]).added == 6, "added");
    std::printf ("  adding 72 files holds the message thread for %.1f ms\n", juce::Time::getMillisecondCounterHiRes() - t0);
    CHECK (loaded (*p) && ready() == 72, "loaded %d", ready());
    const auto broken = snd.getChildFile ("broken.wav"); broken.replaceWithText ("not a sound");
    const auto text = snd.getChildFile ("notes.txt"); text.replaceWithText ("x");
    const auto d = p->addFiles (lWhoosh, { in[lWhoosh][0], broken.getFullPathName(), text.getFullPathName() }); loaded (*p);
    CHECK (d.added == 1 && d.duplicates == 1 && d.notAudio == 1 && p->library().numWith (Status::failed) == 1, "bad files: %d %d %d", d.added, d.duplicates, d.notAudio);
    p->step (true); CHECK (p->library().numWith (Status::failed) == 0, "undo of a drop");
    p->step (false); CHECK (p->library().numWith (Status::failed) == 1, "redo of a drop"); p->step (true);
    p->clearLane (lImpact); CHECK (p->library().snapshot()[lImpact].empty(), "clear");
    p->step (true); loaded (*p); CHECK (ready() == 72, "undo of a clear");
    {
        const auto tmp = wav (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("lent_by_the_daw.wav"), *standin (lSweet, 7));
        p->addFiles (lSweet, { tmp.getFullPathName() }); loaded (*p); const auto e = p->library().snapshot()[lSweet].back();
        CHECK (e.path != tmp.getFullPathName().toStdString() && juce::File (e.path).existsAsFile(), "a temporary file was not copied");
        std::printf ("  a file from the temporary folder is kept as %s\n", e.path.c_str()); p->step (true);
    }

    std::puts ("undo");
    {
        p->flushGestures(); while (p->canUndo()) p->step (true);
        CHECK (ready() == 0, "undo to the start"); while (p->canRedo()) p->step (false); loaded (*p); CHECK (ready() == 73, "redo to the end: %d", ready()); p->step (true); CHECK (ready() == 72, "and one back");
        auto* w = p->state->getParameter ("weight");
        for (int i = 0; i < 200; ++i) { w->setValueNotifyingHost ((float) (i % 100) / 100.0f); p->flushGestures(); }
        const auto was = w->getValue();
        w->beginChangeGesture(); for (int i = 0; i < 50; ++i) w->setValueNotifyingHost (0.2f + (float) i * 0.01f); w->endChangeGesture(); p->flushGestures();
        const auto now = w->getValue();
        p->step (true); CHECK (std::abs (w->getValue() - was) < 1e-6f, "a drag is one step"); p->step (false); CHECK (std::abs (w->getValue() - now) < 1e-6f, "redo a drag");
        p->applyPreset (3); p->flushGestures(); CHECK ((int) p->getParam (pAction) == aCombo, "preset");
        p->step (true); CHECK (std::abs (w->getValue() - now) < 1e-6f && (int) p->getParam (pAction) == aLight, "a preset is one step");
        std::puts ("  200 automation moves made no step; a drag, a preset and a drop are one step each");
    }

    std::puts ("playing");
    p->applyPreset (1); set (*p, pHitMode, 1); set (*p, pHitFrame, 24); set (*p, pFps, 4); play (*p, 4, 2, false);
    const auto first = play (*p, 220, 2, true); const float pk = peakOf (first);
    std::printf ("  a note: peak %.2f, latency %d samples\n", pk, p->getLatencySamples()); CHECK (pk > 0.2f && pk <= 0.9f, "level");

    std::puts ("session");
    const auto before = p->takes(); juce::MemoryBlock mb; p->getStateInformation (mb);
    std::printf ("  72 files take %d kB in the session\n", (int) mb.getSize() / 1024); CHECK (mb.getSize() < 60000, "size");
    {
        auto q = make(); q->setStateInformation (mb.getData(), (int) mb.getSize()); CHECK (loaded (*q), "reload");
        CHECK (q->library().toText() == p->library().toText(), "containers"); play (*q, 4, 2, false);
        const auto t = q->takes(); bool same = true; for (int l = 0; l < kLanes; ++l) same = same && t.seed[l] == before.seed[l] && t.take[l] == before.take[l];
        CHECK (same, "takes");
        const auto again = play (*q, 220, 2, true); double dif = 0; for (size_t i = 0; i < again.size(); ++i) dif = std::max (dif, (double) std::abs (again[i] - first[i]));
        std::printf ("  the reopened session's first note against the last take: difference %.1e\n", dif); CHECK (dif < 1e-3, "sound");
        auto r = make(); r->setNonRealtime (true); r->setStateInformation (mb.getData(), (int) mb.getSize());
        const float k = peakOf (play (*r, 220, 2, true)); std::printf ("  a bounce started before the files had loaded: peak %.2f\n", k); CHECK (k > 0.2f, "an offline render did not wait");
    }
    {
        const auto moved = dir.getChildFile ("moved").getChildFile ("deep"); moved.createDirectory();
        for (const auto& f : in[lImpact]) juce::File (f).moveFileTo (moved.getChildFile (juce::File (f).getFileName()));
        auto q = make(); q->setStateInformation (mb.getData(), (int) mb.getSize()); loaded (*q);
        CHECK (q->library().numWith (Status::missing) == 6, "missing %d", q->library().numWith (Status::missing));
        CHECK (q->library().toText() == p->library().toText(), "a missing file was dropped from the session");
        { std::unique_ptr<juce::AudioProcessorEditor> ed (q->createEditor()); spin (500); picture (*ed, dir.getChildFile ("missing.png")); }
        q->findMissing (dir.getChildFile ("moved")); spin (300); loaded (*q);
        CHECK (q->library().numWith (Status::missing) == 0 && q->library().numWith (Status::ready) == 72, "found");
        std::printf ("  6 files moved: missing, then \"%s\"\n", q->loaderMessage().toRawUTF8());
        for (const auto& f : in[lImpact]) moved.getChildFile (juce::File (f).getFileName()).moveFileTo (juce::File (f));
    }
    {
        auto q = make(); juce::AudioProcessor::BusesLayout l; for (int i = 0; i < q->getBusCount (true); ++i) l.inputBuses.add (juce::AudioChannelSet::disabled()); l.outputBuses.add (juce::AudioChannelSet::create7point1());
        CHECK (q->setBusesLayout (l), "7.1 refused"); q->setRateAndBufferSizeDetails (48000, 512); q->prepareToPlay (48000, 512);
        q->setStateInformation (mb.getData(), (int) mb.getSize()); loaded (*q); play (*q, 2, 8, false);
        const float k = peakOf (play (*q, 200, 8, true)); std::printf ("  7.1: peak %.2f\n", k); CHECK (k > 0.1f, "7.1 is silent");
    }

    std::puts ("window");
    set (*p, pHitMode, 0); set (*p, pHitFrame, 12); p->applyPreset (0);
    std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor()); ed->setVisible (true); spin (600);
    int unnamed = 0; all (*ed, [&] (juce::Component& c) { if ((dynamic_cast<juce::Button*> (&c) != nullptr || dynamic_cast<juce::Slider*> (&c) != nullptr) && c.getTitle().isEmpty() && c.getName().isEmpty()) { ++unnamed; std::printf ("    %s in %s\n", typeid (c).name(), c.getParentComponent() != nullptr ? typeid (*c.getParentComponent()).name() : ""); } });
    std::printf ("  controls without a name: %d\n", unnamed);
    auto shot = [&] (const char* n) { spin (400); picture (*ed, dir.getChildFile (juce::String (n) + ".png")); };
    p->addFiles (lWhoosh, { broken.getFullPathName() }); loaded (*p); play (*p, 2, 2, false); shot ("light"); p->step (true);
    // files dropped on a row land in that row's container; a block dragged with the mouse moves its layer, as one step
    all (*ed, [&] (juce::Component& c)
    {
        auto* t = dynamic_cast<juce::FileDragAndDropTarget*> (&c); if (t == nullptr || c.getName() != "Impact") return;
        const auto was = p->library().snapshot(); t->filesDropped ({ in[lTail][0], in[lTail][1] }, 5, 5); const auto now = p->library().snapshot();
        for (int l = 0; l < kLanes; ++l) CHECK (now[(size_t) l].size() == was[(size_t) l].size() + (l == lImpact ? 2 : 0), "a drop on Impact changed %s", kLane[l].name);
        p->step (true); spin (200);
        auto src = juce::Desktop::getInstance().getMainMouseSource(); const auto t1 = juce::Time::getCurrentTime();
        const auto plan = std::make_unique<Plan>(); float v[kNumParams]; for (int i = 0; i < kNumParams; ++i) v[i] = p->getParam (i); buildPlan (v, *p->library().current(), p->takes(), *plan);
        float x = 0; for (float q = 180; q < (float) c.getWidth() && x == 0; q += 2) { const juce::MouseEvent e (src, { q, 8 }, {}, 0, 0, 0, 0, 0, &c, &c, t1, { q, 8 }, t1, 1, false); c.mouseMove (e); if (c.getMouseCursor() == juce::MouseCursor (juce::MouseCursor::LeftRightResizeCursor)) x = q + 4; }
        CHECK (x > 0, "no block found on Impact");
        auto at = [&] (float q, bool moved) { return juce::MouseEvent (src, { q, 8 }, juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier), 0, 0, 0, 0, 0, &c, &c, t1, { x, 8 }, t1, 1, moved); };
        c.mouseDown (at (x, false)); c.mouseDrag (at (x + 20, true)); c.mouseDrag (at (x + 40, true)); c.mouseUp (at (x + 40, true)); p->flushGestures();
        const float ms = p->getParam (pOff + lImpact); std::printf ("  a block dragged 40 px: %+.0f ms\n", ms); CHECK (ms > 20, "drag"); p->step (true); CHECK (std::abs (p->getParam (pOff + lImpact)) < 0.01f, "undo of a drag");
    });
    p->applyPreset (1); shot ("heavy");
    set (*p, pHitMode, 1); set (*p, pHitFrame, 18); set (*p, pLock + lVoice, 1); set (*p, pMute + lTail, 1); shot ("frame");
    set (*p, pLock + lVoice, 0); set (*p, pMute + lTail, 0); set (*p, pHitMode, 0); p->applyPreset (2); shot ("combo");
    set (*p, pAction, aProjectile); shot ("projectile"); set (*p, pAction, aRun); shot ("run");
    set (*p, pAction, aHeavy); if (auto* b = button (*ed, "FINISH AND EXPORT")) b->triggerClick(); shot ("finish");
    p->state->state.setProperty ("exCount", 3, nullptr); p->state->state.setProperty ("exLayers", true, nullptr);
    if (auto* b = button (*ed, "EXPORT")) b->triggerClick(); else CHECK (false, "no Export button");
    const auto folder = sk::render::renderFolder ("Colosseum"); int files = 0;
    for (int i = 0; i < 600 && files < 27; ++i) { spin (50); files = folder.getNumberOfChildFiles (juce::File::findDirectories) == 0 ? 0 : folder.findChildFiles (juce::File::findFiles, true).size(); }
    std::printf ("  exported %d files:", files); auto list = folder.findChildFiles (juce::File::findFiles, true); list.sort();
    for (const auto& f : list) if (f.getFileName().contains ("_01")) std::printf (" %s", f.getFileName().toRawUTF8()); std::puts ("");
    CHECK (files == 27, "export"); shot ("exported");
    if (auto* b = button (*ed, "THE ACTION")) b->triggerClick(); play (*p, 60, 2, true); shot ("playing");
    // containers change and takes are rolled while it plays with the window open, then everything goes
    for (int i = 0; i < 40; ++i) { p->rerollTakes(); play (*p, 6, 2, false); if (i % 5 == 0) { p->clearLane (i % kLanes); p->step (true); } spin (5); }
    ed.reset(); p.reset();
    for (int i = 0; i < 25; ++i)
    {
        auto q = make(); q->setStateInformation (mb.getData(), (int) mb.getSize());
        std::unique_ptr<juce::AudioProcessorEditor> e (q->createEditor()); play (*q, 3, 2, true); if (i % 2) spin (10);
    }
    std::puts ("  opened, played and closed 25 times while loading");
    std::printf ("%s\n", bad ? "FAILED" : "all passed"); return bad ? 1 : 0;
}
