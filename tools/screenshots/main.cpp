#include <thread>
#include <atomic>
// Throwaway screenshot harness (not part of the repo): draws one plugin's editor to a PNG.
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <cxxabi.h>
#include <typeinfo>
#if __has_include("Common/Source/Grimoire.h")
 #include "Common/Source/Grimoire.h"
#endif
juce::AudioProcessor* createPluginFilter_plugin();

static juce::String nameOf (juce::Component* c)
{
    int st = 0; char* d = abi::__cxa_demangle (typeid (*c).name(), nullptr, nullptr, &st);
    juce::String n (st == 0 && d != nullptr ? d : typeid (*c).name());
    std::free (d);
    n = n.replace ("sk::ui::", "").replace ("juce::", "");
    const auto t = c->getName();
    if (t.isNotEmpty() && t.length() < 24) n << "[" << t << "]";
    return n;
}

// Layout faults found by walking the component tree: a child that sticks out of its parent, and two siblings that partly overlap
static void check (juce::Component& c, juce::StringArray& out, int depth)
{
    const int n = c.getNumChildComponents();
    const auto pb = c.getLocalBounds();
    for (int i = 0; i < n; ++i)
    {
        auto* a = c.getChildComponent (i);
        if (! a->isVisible() || a->getWidth() < 2 || a->getHeight() < 2) continue;
        const auto ab = a->getBounds();
        if (! pb.contains (ab))
        {
            const auto out_ = ab.getUnion (pb).getWidth() * ab.getUnion (pb).getHeight() - pb.getWidth() * pb.getHeight();
            if (out_ > 0) out.add ("OUTSIDE  " + nameOf (a) + " " + ab.toString() + "  not inside  " + nameOf (&c) + " " + pb.toString());
        }
        for (int j = i + 1; j < n; ++j)
        {
            auto* b = c.getChildComponent (j);
            if (! b->isVisible() || b->getWidth() < 2 || b->getHeight() < 2) continue;
            const auto bb = b->getBounds(), x = ab.getIntersection (bb);
            if (x.isEmpty() || x.getWidth() * x.getHeight() < 24) continue;
            if (ab.contains (bb) || bb.contains (ab)) continue;   // a thing standing inside another is meant
            out.add ("OVERLAP  " + nameOf (a) + " " + ab.toString() + "  with  " + nameOf (b) + " " + bb.toString() + "  by " + x.toString());
        }
        if (depth < 6) check (*a, out, depth + 1);
    }
}

static juce::Button* findButton (juce::Component& c, const juce::String& tipStart)
{
    for (auto* k : c.getChildren())
    {
        if (auto* b = dynamic_cast<juce::Button*> (k))
            if (auto* t = dynamic_cast<juce::SettableTooltipClient*> (b))
                if (t->getTooltip().startsWith (tipStart)) return b;
        if (auto* r = findButton (*k, tipStart)) return r;
    }
    return nullptr;
}


// ---- popups, settings drawers and secondary tabs: click a button, draw what opens (see run-popups.sh)
static void collectButtons (juce::Component& c, std::vector<juce::Button*>& out)
{
    for (auto* k : c.getChildren())
    {
        if (! k->isVisible() || k->getWidth() < 6 || k->getHeight() < 6) continue;
        if (auto* b = dynamic_cast<juce::Button*> (k))
            if (! b->getClickingTogglesState()) out.push_back (b);
        collectButtons (*k, out);
    }
}

static void findCallout (juce::Component& c)
{
    for (auto* k : c.getChildren())
    {
        if (dynamic_cast<juce::CallOutBox*> (k)) std::printf ("CALLOUT %s in parent %s (%s) size %s\n", k->getBounds().toString().toRawUTF8(), nameOf (&c).toRawUTF8(), c.getBounds().toString().toRawUTF8(), c.getLocalBounds().toString().toRawUTF8());
        findCallout (*k);
    }
}

static juce::String labelOf (juce::Button* b)
{
    juce::String t = b->getButtonText();
    if (t.isEmpty()) if (auto* tc = dynamic_cast<juce::SettableTooltipClient*> (b)) t = tc->getTooltip();
    if (t.isEmpty()) t = b->getName();
    juce::String o; for (auto ch : t.substring (0, 28)) o << (juce::CharacterFunctions::isLetterOrDigit (ch) ? juce::String::charToString (ch) : juce::String ("_"));
    return o.isEmpty() ? juce::String ("button") : o;
}

static uint64_t hashImage (const juce::Image& im)
{
    juce::Image::BitmapData d (im, juce::Image::BitmapData::readOnly);
    uint64_t h = 1469598103934665603ull;
    for (int y = 0; y < d.height; ++y)
    {
        const auto* row = d.getLinePointer (y);
        for (int x = 0; x < d.width * d.pixelStride; ++x) { h ^= row[x]; h *= 1099511628211ull; }
    }
    return h;
}

static void savePng (const juce::Image& img, const juce::File& f)
{
    f.deleteFile(); juce::FileOutputStream fos (f); juce::PNGImageFormat png; png.writeImageToStream (img, fos);
}

// argv: <outdir> <Name> list[:i]   prints "path<TAB>label" for each button (or, with :i, each button that appears after clicking i)
//       <outdir> <Name> click:i[.j]  clicks the button (and then the one that appeared), draws the window and any popup
static int popupMode (juce::AudioProcessor& p, int argc, char** argv)
{
    const juce::String mode (argv[3]);
    auto openEditor = [&] { std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor()); e->setVisible (true);
                            juce::MessageManager::getInstance()->runDispatchLoopUntil (600); return e; };
    auto ed = openEditor();
    std::vector<juce::Button*> base; collectButtons (*ed, base);
    // a call-out box dismisses itself after 200 ms when the window has no peer (as here): look at it at 130 ms, and again at 900 ms
    auto settle = [] { juce::MessageManager::getInstance()->runDispatchLoopUntil (130); };
    if (mode == "list")
    {
        for (size_t i = 0; i < base.size(); ++i) std::printf ("%zu\t%s\n", i, labelOf (base[i]).toRawUTF8());
        return 0;
    }
    if (mode.startsWith ("list:"))
    {
        const int i = mode.substring (5).getIntValue();
        if (i < 0 || i >= (int) base.size()) return 0;
        base[(size_t) i]->triggerClick(); settle();
        std::vector<juce::Button*> now; collectButtons (*ed, now);
        int j = 0;
        for (auto* b : now) { if (std::find (base.begin(), base.end(), b) == base.end()) std::printf ("%d.%d\t%s\n", i, j++, labelOf (b).toRawUTF8()); }
        return 0;
    }
    // click:i or click:i.j
    const auto path = mode.substring (6);
    const int i = path.upToFirstOccurrenceOf (".", false, false).getIntValue();
    const int j = path.contains (".") ? path.fromFirstOccurrenceOf (".", false, false).getIntValue() : -1;
    if (i < 0 || i >= (int) base.size()) return 0;
    const auto img0 = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.5f);
    const uint64_t h0 = hashImage (img0);
    juce::String label = labelOf (base[(size_t) i]);
    base[(size_t) i]->triggerClick(); settle();
    if (j >= 0)
    {
        std::vector<juce::Button*> now; collectButtons (*ed, now);
        std::vector<juce::Button*> fresh; for (auto* b : now) if (std::find (base.begin(), base.end(), b) == base.end()) fresh.push_back (b);
        if (j >= (int) fresh.size()) return 0;
        label << "__" << labelOf (fresh[(size_t) j]);
        fresh[(size_t) j]->triggerClick(); settle();
    }
    const juce::File dir = juce::File (argv[1]).getChildFile (argv[2]); dir.createDirectory();
    const juce::String stem = juce::String (path).replace (".", "_") + "_" + label;
    int saved = 0;
    const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.5f);
    const uint64_t hEarly = hashImage (img);
    if (hEarly != h0) { savePng (img, dir.getChildFile (stem + ".png")); ++saved; }
    findCallout (*ed);
    auto& desk = juce::Desktop::getInstance();
    for (int k = 0; k < desk.getNumComponents(); ++k)
        if (auto* d = desk.getComponent (k))
            if (d != ed.get() && d->getWidth() > 4 && d->getHeight() > 4) { savePng (d->createComponentSnapshot (d->getLocalBounds(), true, 1.5f), dir.getChildFile (stem + "_popup" + juce::String (k) + ".png")); ++saved; }
    juce::MessageManager::getInstance()->runDispatchLoopUntil (800);   // slower transitions (a page that fades or slides in)
    const auto img2 = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.5f);
    const uint64_t hLate = hashImage (img2);
    // only when nothing showed at 130 ms (an animated window never repeats a picture)
    if (hEarly == h0 && hLate != h0) { savePng (img2, dir.getChildFile (stem + "_late.png")); ++saved; }
    juce::PopupMenu::dismissAllActiveMenus();
    std::printf ("%s %s %s\n", saved > 0 ? "SHOT" : "same", argv[2], stem.toRawUTF8());
    return 0;
}


// ---- record mode: drives the real window through the seven animations and saves frames (see record.sh)
//   <outdir> <Name> record  ->  <outdir>/<Name>_rec/f0000.jpg ... , times.txt (seconds per frame) and events.txt (when each demo starts)
static void collectSliders (juce::Component& c, std::vector<juce::Slider*>& out)
{
    for (auto* k : c.getChildren())
    {
        if (! k->isVisible() || k->getWidth() < 12 || k->getHeight() < 8) continue;
        if (auto* s = dynamic_cast<juce::Slider*> (k)) out.push_back (s);
        collectSliders (*k, out);
    }
}
static void collectTabs (juce::Component& c, std::vector<juce::Button*>& out)
{
    // tab buttons: a row of buttons (same parent, same y and height) that do not toggle themselves, one of which is on
    for (auto* k : c.getChildren())
    {
        if (! k->isVisible()) continue;
        if (auto* b = dynamic_cast<juce::Button*> (k))
            if (! b->getClickingTogglesState() && b->getWidth() > 20 && b->getHeight() > 12)
                for (auto* o : c.getChildren())
                    if (auto* ob = dynamic_cast<juce::Button*> (o))
                        if (ob != b && ob->isVisible() && ob->getToggleState() && ob->getY() == b->getY() && ob->getHeight() == b->getHeight() && ! b->getToggleState())
                        { out.push_back (b); out.push_back (ob); return; }
        collectTabs (*k, out);
        if (! out.empty()) return;
    }
    // fallback: two or more plain buttons side by side (same y and height, 40+ px wide): a button row such as ARMY / CAMPAIGN; click the second, then the first
    std::vector<juce::Button*> row;
    for (auto* k : c.getChildren())
        if (auto* b = dynamic_cast<juce::Button*> (k))
            if (b->isVisible() && ! b->getClickingTogglesState() && b->getWidth() >= 40 && b->getHeight() >= 14)
            { if (row.empty() || (b->getY() == row[0]->getY() && b->getHeight() == row[0]->getHeight())) row.push_back (b); }
    if (row.size() >= 2 && out.empty()) { out.push_back (row[1]); out.push_back (row[0]); }
}

static int recordMode (juce::AudioProcessor& p, juce::AudioProcessorEditor& ed, const juce::File& outDir, const juce::String& name)
{
    auto dir = outDir.getChildFile (name + "_rec"); dir.deleteRecursively(); dir.createDirectory();
    std::vector<juce::Slider*> sliders; collectSliders (ed, sliders);
    std::vector<juce::Slider*> rotary, linear;
    for (auto* s : sliders) { if (s->isRotary()) { if (rotary.size() < 4) rotary.push_back (s); } else if (linear.size() < 4) linear.push_back (s); }
    std::vector<juce::Button*> tabs; collectTabs (ed, tabs);
    std::vector<juce::AudioParameterChoice*> choices; std::vector<juce::AudioParameterBool*> bools;
    for (auto* prm : p.getParameters())
    {
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (prm)) { if (c->choices.size() >= 2 && choices.size() < 8) choices.push_back (c); }
        else if (auto* b = dynamic_cast<juce::AudioParameterBool*> (prm))
        { if (! b->getName (64).containsIgnoreCase ("bypass") && ! b->getName (64).containsIgnoreCase ("lock") && bools.size() < 6) bools.push_back (b); }
    }
    std::vector<int> choiceOrig; for (auto* c : choices) choiceOrig.push_back (c->getIndex());
    std::vector<bool> boolOrig; for (auto* b : bools) boolOrig.push_back (b->get());
    // a window with no Slider components (the Cantrips' pixel bars): sweep a few continuous parameters instead
    std::vector<juce::AudioProcessorParameter*> sweep; std::vector<float> sweepOrig;
    if (rotary.empty() && linear.empty())
        for (auto* prm : p.getParameters()) if (! prm->isDiscrete() && ! prm->getName (64).containsIgnoreCase ("bypass") && sweep.size() < 4) { sweep.push_back (prm); sweepOrig.push_back (prm->getValue()); }
    std::vector<double> sOrig; for (auto* s : rotary) sOrig.push_back (s->valueToProportionOfLength (s->getValue()));
    std::vector<double> lOrig; for (auto* s : linear) lOrig.push_back (s->valueToProportionOfLength (s->getValue()));
    const int program0 = p.getCurrentProgram(), nProg = p.getNumPrograms();
    juce::String events;
    const int nOut = juce::jmax (2, p.getTotalNumOutputChannels()), nIn = juce::jmax (0, p.getTotalNumInputChannels());
    juce::AudioBuffer<float> buf (juce::jmax (nOut, nIn), 512);
    juce::MidiBuffer midi; juce::Random rnd (7);
    auto audio = [&] (float amp, int blocks)
    {
        for (int b = 0; b < blocks; ++b)
        {
            for (int ch = 0; ch < buf.getNumChannels(); ++ch) for (int i = 0; i < 512; ++i) buf.setSample (ch, i, amp * (rnd.nextFloat() * 2.0f - 1.0f));
            p.processBlock (buf, midi);
        }
    };
    struct Ev { double t; const char* label; std::function<void()> fn; bool done = false; };
    auto setChoices = [&] (bool next) { for (size_t i = 0; i < choices.size(); ++i) { const int n = choices[i]->choices.size(); *choices[i] = next ? (choiceOrig[i] + 1) % n : choiceOrig[i]; } };
    auto setBools = [&] (bool flip) { for (size_t i = 0; i < bools.size(); ++i) *bools[i] = flip ? ! boolOrig[i] : boolOrig[i]; };
    auto setSliders = [&] (double frac, bool toMax) { for (auto* prm : sweep) prm->setValueNotifyingHost (toMax ? 1.0f : (float) juce::jlimit (0.0, 1.0, frac));  for (size_t i = 0; i < rotary.size(); ++i) rotary[i]->setValue (rotary[i]->proportionOfLengthToValue (toMax ? 1.0 : juce::jlimit (0.0, 1.0, frac)), juce::sendNotificationSync);
                                                      for (size_t i = 0; i < linear.size(); ++i) linear[i]->setValue (linear[i]->proportionOfLengthToValue (juce::jlimit (0.0, 1.0, frac)), juce::sendNotificationSync); };
    std::vector<Ev> evs;
    evs.push_back ({ 0.8, "1 Toggle snap", [&] { setBools (true); } });
    evs.push_back ({ 1.8, "", [&] { setBools (false); } });
    evs.push_back ({ 2.4, "3 Value tick", [&] {} });
    evs.push_back ({ 4.0, "4 Choice slide", [&] { setChoices (true); } });
    evs.push_back ({ 4.8, "", [&] { setChoices (false); } });
    evs.push_back ({ 5.4, "6 Tab turn", [&] { if (tabs.size() == 2) tabs[0]->triggerClick(); } });
    evs.push_back ({ 6.0, "", [&] { if (tabs.size() == 2) tabs[1]->triggerClick(); } });
    evs.push_back ({ 6.6, "7 Preset flip", [&] { if (nProg > 1) p.setCurrentProgram ((program0 + 1) % nProg); } });
    evs.push_back ({ 7.8, "", [&] { if (nProg > 1) p.setCurrentProgram (program0 < 0 ? 0 : program0); } });
    evs.push_back ({ 8.4, "9 Level breath", [&] {} });
    evs.push_back ({ 10.6, "8 Meter embers", [&] {} });
    const double total = 13.0;
    const double t0 = juce::Time::getMillisecondCounterHiRes();
    juce::JPEGImageFormat jpg; jpg.setQuality (0.82f);
    juce::String times; int frame = 0;
    for (;;)
    {
        const double t = (juce::Time::getMillisecondCounterHiRes() - t0) * 0.001;
        if (t > total) break;
        for (auto& e : evs) if (! e.done && t >= e.t) { e.done = true; e.fn(); if (e.label[0] != 0) events << juce::String (t, 2) << "\t" << e.label << "\n"; }
        // the sliders: a sweep up and down while 3 Value tick plays, then the dials held at their maximum (runes) until 6.4 s
        if (t >= 2.4 && t < 3.6) setSliders (0.2 + 0.6 * ((t - 2.4) / 1.2), false);
        else if (t >= 3.6 && t < 4.0) setSliders (0.8 - 0.6 * ((t - 3.6) / 0.4), false);
        else if (t >= 4.0 && t < 4.1) setSliders (0.5, true);
        else if (t >= 6.4 && t < 6.5) for (size_t i = 0; i < sweep.size(); ++i) sweep[i]->setValueNotifyingHost (sweepOrig[i]);
        else if (t >= 6.4 && t < 6.5) for (size_t i = 0; i < rotary.size(); ++i) rotary[i]->setValue (rotary[i]->proportionOfLengthToValue (sOrig[i]), juce::sendNotificationSync);
        // the sound: a level that rises (level breath), then full scale (the meters run hot)
        if (t >= 8.4 && t < 10.6) audio ((float) (0.05 + 0.8 * (t - 8.4) / 2.2), 3);
        else if (t >= 10.6) audio (1.0f, 3);
        else audio (0.0f, 1);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (25);
        const auto img = ed.createComponentSnapshot (ed.getLocalBounds(), true, 0.62f);
        juce::FileOutputStream fos (dir.getChildFile (juce::String::formatted ("f%04d.jpg", frame))); jpg.writeImageToStream (img, fos);
        times << juce::String (t, 3) << "\n"; ++frame;
    }
    dir.getChildFile ("times.txt").replaceWithText (times);
    dir.getChildFile ("events.txt").replaceWithText (events);
    std::printf ("%-14s recorded %d frames (%d tab buttons, %d choices, %d switches, %d dials, %d sliders, %d presets)\n", name.toRawUTF8(), frame,
                 (int) tabs.size(), (int) choices.size(), (int) bools.size(), (int) rotary.size(), (int) linear.size(), nProg);
    return 0;
}


// "churn": what a host does when you remove a plugin, over and over: the audio thread runs while the window opens, is used and closes,
// then the audio stops and the processor is deleted; sometimes the window outlives a short wait, sometimes two instances live together (the Summoner Link).
static int churnMode (const juce::String& name, int rounds)
{
    juce::Random rnd (7);
    for (int r = 0; r < rounds; ++r)
    {
        std::unique_ptr<juce::AudioProcessor> a (createPluginFilter_plugin()), b;
        if (r % 3 == 0) b.reset (createPluginFilter_plugin());
        for (auto* q : { a.get(), b.get() }) if (q != nullptr) { q->setPlayConfigDetails (2, 2, 48000.0, 512); q->prepareToPlay (48000.0, 512); }
        std::atomic<bool> run { true };
        std::thread audio ([&]
        {
            juce::AudioBuffer<float> buf (8, 512); juce::MidiBuffer midi; juce::Random rr (3);
            while (run.load())
            {
                for (auto* q : { a.get(), b.get() })
                {
                    if (q == nullptr) continue;
                    for (int c = 0; c < 8; ++c) for (int i = 0; i < 512; ++i) buf.setSample (c, i, rr.nextFloat() * 0.5f - 0.25f);
                    q->processBlock (buf, midi);
                }
                juce::Thread::sleep (2);
            }
        });
        std::unique_ptr<juce::AudioProcessorEditor> ed (a->createEditorIfNeeded());   // as the plugin wrappers do: this registers it as the active editor
        if (ed != nullptr)
        {
            ed->setVisible (true);
            juce::MessageManager::getInstance()->runDispatchLoopUntil (rnd.nextInt (120));
            for (auto* prm : a->getParameters()) if (rnd.nextInt (4) == 0) prm->setValueNotifyingHost (rnd.nextFloat());
            juce::MessageManager::getInstance()->runDispatchLoopUntil (rnd.nextInt (80));
            if (r % 2 == 0) { ed.reset(); }                 // window closed first (the usual way)
        }
        if (r % 4 == 1) juce::MessageManager::getInstance()->runDispatchLoopUntil (30);
        run = false; audio.join();
        if (r % 2 == 0) { ed.reset(); a.reset(); b.reset(); } // the window goes before its processor (JUCE's rule)
        else { a.reset(); ed.release(); b.reset(); }          // a host that removes the plugin with its window open: the processor closes the window itself
        juce::MessageManager::getInstance()->runDispatchLoopUntil (rnd.nextInt (60));   // callbacks queued by the dead plugin run now
    }
    std::printf ("%s: %d open / remove rounds, no crash\n", name.toRawUTF8(), rounds);
    return 0;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 3) { std::printf ("usage: shot <outdir> <Name>\n"); return 1; }
    const juce::File out (argv[1]);
    out.createDirectory();
#if __has_include("Common/Source/Grimoire.h")
    if (std::getenv ("SHOT_GRIMOIRE") != nullptr) grimoire::setStyle (grimoire::Style::grimoire);   // a standalone in its Grimoire style (the kit plugins always are)
#endif
    if (argc > 3 && juce::String (argv[3]) == "churn") return churnMode (argv[2], argc > 4 ? juce::String (argv[4]).getIntValue() : 100);
    std::unique_ptr<juce::AudioProcessor> p (createPluginFilter_plugin());
    p->setPlayConfigDetails (2, 2, 48000.0, 512);
    p->prepareToPlay (48000.0, 512);
    if (argc > 3 && (juce::String (argv[3]) == "list" || juce::String (argv[3]).startsWith ("list:") || juce::String (argv[3]).startsWith ("click:"))) { const int r = popupMode (*p, argc, argv); p.reset(); return r; }
    // third argument "set:name=value" (fourth = file suffix): sets one attribute of the saved state before the window opens
    // (for a plugin that asks first, such as Apothecary's mode: `shot_Apothecary out Apothecary set:mode=2 Track`)
    juce::String suffix;
    if (argc > 3 && juce::String (argv[3]).startsWith ("set:"))
    {
        const auto kv = juce::StringArray::fromTokens (juce::String (argv[3]).substring (4), "=", "");
        juce::MemoryBlock mb; p->getStateInformation (mb);
        if (auto xml = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize()))
        {
            xml->setAttribute (kv[0], kv[1]);
            juce::MemoryBlock nb; juce::AudioProcessor::copyXmlToBinary (*xml, nb);
            p->setStateInformation (nb.getData(), (int) nb.getSize());
        }
        if (argc > 4) suffix = juce::String ("_") + argv[4];
    }
    // third argument "allmax": every continuous parameter at its maximum before the window opens (to see what a dial at 100 does); the file is <Name>_allmax.png
    if (argc > 3 && juce::String (argv[3]) == "allmax")
    {
        for (auto* prm : p->getParameters()) if (! prm->isDiscrete()) prm->setValueNotifyingHost (1.0f);
        suffix = "_allmax";
    }
    std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
    if (ed == nullptr) { std::printf ("%-14s NO EDITOR\n", argv[2]); return 2; }
    ed->setVisible (true);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (700);
    if (argc > 3 && juce::String (argv[3]) == "record") { const int r = recordMode (*p, *ed, out, argv[2]); ed.reset(); p.reset(); return r; }
    if (argc > 3 && juce::String (argv[3]) == "perf")
    {
        // how much of the message thread the open window uses: the CPU time of the process over 6 s of an idle window, and the cost of one full paint
        const double w0 = juce::Time::getMillisecondCounterHiRes(); const std::clock_t c0 = std::clock();
        juce::MessageManager::getInstance()->runDispatchLoopUntil (6000);
        const double wall = (juce::Time::getMillisecondCounterHiRes() - w0) / 1000.0, cpu = (double) (std::clock() - c0) / CLOCKS_PER_SEC;
        const double t0 = juce::Time::getMillisecondCounterHiRes();
        for (int i = 0; i < 20; ++i) ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        std::printf ("%-10s idle window: %.0f %% of a core (cpu %.2f s in %.2f s); one full paint %.1f ms\n", argv[2], 100.0 * cpu / wall, cpu, wall, (juce::Time::getMillisecondCounterHiRes() - t0) / 20.0);
        ed.reset(); p.reset();
        return 0;
    }
    const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
    const auto f = out.getChildFile (juce::String (argv[2]) + suffix + ".png");
    f.deleteFile();
    juce::FileOutputStream fos (f);
    juce::PNGImageFormat png;
    png.writeImageToStream (img, fos);
    if (argc > 3 && juce::String (argv[3]) == "page2")
    {
        if (auto* b = findButton (*ed, "Page 2")) { b->triggerClick(); juce::MessageManager::getInstance()->runDispatchLoopUntil (900); }
        const auto img2 = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        const auto f2 = out.getChildFile (juce::String (argv[2]) + "_page2.png");
        f2.deleteFile();
        juce::FileOutputStream fos2 (f2);
        juce::PNGImageFormat png2;
        png2.writeImageToStream (img2, fos2);
    }
    juce::StringArray faults;
    check (*ed, faults, 0);
    faults.removeDuplicates (false);
    juce::String report;
    for (auto& f : faults) report << f << "\n";
    out.getChildFile (juce::String (argv[2]) + ".faults.txt").replaceWithText (report);
    std::printf ("%-14s %d x %d   %d layout notes\n", argv[2], ed->getWidth(), ed->getHeight(), faults.size());
    ed.reset();
    p.reset();
    return 0;
}
