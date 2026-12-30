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

extern "C" bool shotClickKey (void*, const char*);
extern "C" void shotDumpParams (void*);   // kitstyle.cpp: "dumpparams"   // kitstyle.cpp, one per plugin: clicks a console key (MAIN / EXTRAS / GAME)
static bool clickKey (juce::Component& c, const juce::String& tipStart) { return shotClickKey (&c, tipStart.toRawUTF8()); }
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

static void savePng (const juce::Image& img, const juce::File& f);
static void findCallout (juce::Component& c)
{
    for (auto* k : c.getChildren())
    {
        if (dynamic_cast<juce::CallOutBox*> (k)) std::printf ("CALLOUT %s in parent %s (%s) size %s\n", k->getBounds().toString().toRawUTF8(), nameOf (&c).toRawUTF8(), c.getBounds().toString().toRawUTF8(), c.getLocalBounds().toString().toRawUTF8());
        if (dynamic_cast<juce::CallOutBox*> (k)) std::printf ("CALLOUT z-order %d of %d%s\n", c.getIndexOfChildComponent (k) + 1, c.getNumChildComponents(), k->isAlwaysOnTop() ? " (always on top)" : "");
        if (dynamic_cast<juce::CallOutBox*> (k) && std::getenv ("SHOT_CALLOUT_PNG"))
            savePng (k->createComponentSnapshot (k->getLocalBounds(), true, 1.5f), juce::File (std::getenv ("SHOT_CALLOUT_PNG")));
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

// ---- hero mode: one named parameter swept up and down in a seamless loop while a pulsed noise plays, for a website clip
//   <outdir> <Name> hero <part of a parameter name> [seconds]  ->  <outdir>/<Name>_hero/f0000.jpg ... and times.txt
static int heroMode (juce::AudioProcessor& p, juce::AudioProcessorEditor& ed, const juce::File& outDir, const juce::String& name, const juce::String& part, double total)
{
    auto dir = outDir.getChildFile (name + "_hero"); dir.deleteRecursively(); dir.createDirectory();
    // several parameters can be given, separated by commas; each is swept on its own phase (a name matches exactly first, else by a part of it)
    std::vector<juce::AudioProcessorParameter*> prms; std::vector<std::pair<float, float>> span;   // "Name" or "Name:lo:hi" (0 to 1 of the control's travel)
    for (auto& token : juce::StringArray::fromTokens (part, ",", ""))
    {
        const auto bits = juce::StringArray::fromTokens (token, ":", ""); const juce::String w = bits[0];
        if (w == "-") continue;   // "-": sweep nothing, film the plugin's own movement
        span.push_back (bits.size() > 2 ? std::pair<float, float> { bits[1].getFloatValue(), bits[2].getFloatValue() } : std::pair<float, float> { 0.15f, 0.9f });
        juce::AudioProcessorParameter* f = nullptr;
        for (auto* q : p.getParameters()) if (q->getName (64).equalsIgnoreCase (w.trim())) { f = q; break; }
        if (f == nullptr) for (auto* q : p.getParameters()) if (q->getName (64).containsIgnoreCase (w.trim())) { f = q; break; }
        if (f == nullptr) { std::printf ("%s: no parameter with '%s' in its name\n", name.toRawUTF8(), w.toRawUTF8()); return 1; }
        std::printf ("sweeping '%s'\n", f->getName (64).toRawUTF8()); prms.push_back (f);
    }
    const int nOut = juce::jmax (2, p.getTotalNumOutputChannels()), nIn = juce::jmax (0, p.getTotalNumInputChannels());
    juce::AudioBuffer<float> buf (juce::jmax (nOut, nIn), 512); juce::MidiBuffer midi; juce::Random rnd (7);
    const int heroIn = std::getenv ("HERO_INPUTS") != nullptr ? std::atoi (std::getenv ("HERO_INPUTS")) : buf.getNumChannels();   // how many input channels carry the sound (the rest are silent)
    const int heroBlocks = juce::jmax (1, juce::SystemStats::getEnvironmentVariable ("HERO_BLOCKS", "3").getIntValue());  // audio blocks per frame: fewer is smoother for a heavy engine
    for (size_t k = 0; k < prms.size(); ++k) prms[k]->setValueNotifyingHost (span[k].first);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
    auto heroRect = ed.getLocalBounds();   // HERO_RECT="x,y,w,h": draw only this part of the window (many more frames a second for a close-up)
    if (const auto r = juce::StringArray::fromTokens (juce::SystemStats::getEnvironmentVariable ("HERO_RECT", {}), ",", ""); r.size() == 4) heroRect = { r[0].getIntValue(), r[1].getIntValue(), r[2].getIntValue(), r[3].getIntValue() };
    struct Transport : juce::AudioPlayHead   // HERO_PLAY=1: a host that is playing, its position following the clip's own time (Atlas's walk needs it)
    {
        double seconds = 0.0;
        juce::Optional<PositionInfo> getPosition() const override
        {
            PositionInfo i; i.setIsPlaying (true); i.setBpm (120.0); i.setTimeInSeconds (seconds); i.setTimeInSamples ((juce::int64) (seconds * 48000.0)); i.setPpqPosition (seconds * 2.0); return i;
        }
    } transport;
    if (std::getenv ("HERO_PLAY") != nullptr) p.setPlayHead (&transport);
    const struct Unhook { juce::AudioProcessor& p; ~Unhook() { p.setPlayHead (nullptr); } } unhook { p };
    const double t0 = juce::Time::getMillisecondCounterHiRes();
    juce::JPEGImageFormat jpg; jpg.setQuality (0.9f);
    juce::String times; int frame = 0;
    for (;;)
    {
        const double t = (juce::Time::getMillisecondCounterHiRes() - t0) * 0.001;
        if (t > total) break;
        for (size_t k = 0; k < prms.size(); ++k) prms[k]->setValueNotifyingHost (span[k].first + (span[k].second - span[k].first) * (float) (0.5 - 0.5 * std::cos (6.283185307 * (t / total - 0.25 * (double) k))));  // seamless: each one comes back to where it started
        // hits: a noise burst every 0.5 s with a quick decay, over a quiet floor
        const float env = (float) std::exp (-std::fmod (t, 0.5) / 0.1), amp = 0.04f + 0.7f * env;
        for (int b = 0; b < heroBlocks; ++b)
        {
            transport.seconds = t + b * 512.0 / 48000.0;
            for (int ch = 0; ch < buf.getNumChannels(); ++ch) for (int i = 0; i < 512; ++i) buf.setSample (ch, i, ch < heroIn ? amp * (rnd.nextFloat() * 2.0f - 1.0f) : 0.0f);
            p.processBlock (buf, midi);
        }
        juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
        const auto img = ed.createComponentSnapshot (heroRect, true, (float) juce::SystemStats::getEnvironmentVariable ("HERO_SCALE", "0.85").getDoubleValue());
        juce::FileOutputStream fos (dir.getChildFile (juce::String::formatted ("f%04d.jpg", frame))); jpg.writeImageToStream (img, fos);
        times << juce::String (t, 3) << "\n"; ++frame;
    }
    dir.getChildFile ("times.txt").replaceWithText (times);
    std::printf ("%-14s hero: %d frames\n", name.toRawUTF8(), frame);
    return 0;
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

// "hittest": for every slider and button in the window, which component is really under its centre (a control covered by another one never gets the mouse)
static void collectAll (juce::Component& c, juce::Array<juce::Component*>& out) { for (auto* k : c.getChildren()) { out.add (k); collectAll (*k, out); } }
static int hitTestMode (juce::AudioProcessorEditor& ed, const juce::String& name)
{
    juce::Array<juce::Component*> all; collectAll (ed, all); int bad = 0, n = 0;
    if (std::getenv ("HIT_LIST")) for (auto* c : all) std::printf ("    %s %dx%d showing=%d\n", typeid (*c).name(), c->getWidth(), c->getHeight(), (int) c->isShowing());
    for (auto* c : all)
    {
        if (! c->isVisible() || c->getWidth() < 6 || c->getHeight() < 6) continue;
        if (dynamic_cast<juce::Slider*> (c) == nullptr && dynamic_cast<juce::Button*> (c) == nullptr) continue;
        ++n;
        const auto centre = ed.getLocalPoint (c, c->getLocalBounds().getCentre().toFloat()).toInt();
        auto* top = ed.getComponentAt (centre);
        // the component that gets the mouse: the deepest one at that point, or one of its parents; it must be the control or one of its own children
        bool ok = top == c; for (auto* p = top; p != nullptr && ! ok; p = p->getParentComponent()) ok = (p == c);
        if (! ok) { ++bad; std::printf ("  COVERED: %s \"%s\" at (%d,%d) is under %s\n", typeid (*c).name(), c->getName().toRawUTF8(), centre.x, centre.y, top ? typeid (*top).name() : "nothing"); }
    }
    std::printf ("%s: %d controls, %d covered\n", name.toRawUTF8(), n, bad);
    return 0;
}

// "slidertest": move every visible slider in the window through its own range and check the plugin's parameter followed (the control is wired to a parameter)
static int sliderTestMode (juce::AudioProcessor& proc, juce::AudioProcessorEditor& ed, const juce::String& name)
{
    juce::Array<juce::Component*> all; collectAll (ed, all); int n = 0, dead = 0;
    for (auto* c : all)
    {
        auto* sl = dynamic_cast<juce::Slider*> (c); if (sl == nullptr || ! sl->isVisible()) continue;
        std::vector<float> before; for (auto* prm : proc.getParameters()) before.push_back (prm->getValue());
        const double lo = sl->getMinimum(), hi = sl->getMaximum(), v0 = sl->getValue();
        sl->setValue (v0 > 0.5 * (lo + hi) ? lo + 0.2 * (hi - lo) : lo + 0.8 * (hi - lo), juce::sendNotificationSync);
        int moved = -1, k = 0; for (auto* prm : proc.getParameters()) { if (std::abs (prm->getValue() - before[(size_t) k]) > 1.0e-6f) moved = k; ++k; }
        ++n;
        if (moved < 0) { ++dead; std::printf ("  DEAD slider %dx%d (%s): moving it changed no parameter\n", sl->getWidth(), sl->getHeight(), sl->getTooltip().substring (0, 50).toRawUTF8()); }
        sl->setValue (v0, juce::sendNotificationSync);
    }
    std::printf ("%s: %d sliders, %d not wired to a parameter\n", name.toRawUTF8(), n, dead);
    return 0;
}


static void collectAll2 (juce::Component& c, juce::Array<juce::Component*>& out);
// view: fallback for a key that is neither a juce::Button nor an sk::con::Key (Prism and Temper have their own console): a real mouse click on the component whose tooltip starts with tipStart
static bool clickByMouse (juce::Component& ed, const juce::String& tipStart)
{
    juce::Array<juce::Component*> all; collectAll2 (ed, all); juce::Component* hit = nullptr;
    for (auto* c : all)
        if (auto* tc = dynamic_cast<juce::SettableTooltipClient*> (c)) if (c->isShowing() && tc->getTooltip().startsWith (tipStart)) { hit = c; break; }
    if (hit == nullptr) return false;
    ed.addToDesktop (0); ed.setVisible (true); ed.toFront (false);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
    auto* peer = ed.getPeer(); if (peer == nullptr) return false;
    const auto pt = peer->getComponent().getLocalPoint (&ed, ed.getLocalPoint (hit, hit->getLocalBounds().getCentre().toFloat()));
    for (int i = 0; i < 3; ++i)
    {
        peer->handleMouseEvent (juce::MouseInputSource::InputSourceType::mouse, pt, i == 1 ? juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier) : juce::ModifierKeys(), 1.0f, 0.0f, juce::Time::currentTimeMillis());
        juce::MessageManager::getInstance()->runDispatchLoopUntil (60);
    }
    return true;
}
// "presetmenu [x,y]": a real click on the preset selector (found by its class name, or at x,y in the window), then the window and the
// menu that opened drawn together as <outdir>/<Name>_presetmenu.png (to see the menu in the window's look)
static void collectAll2 (juce::Component& c, juce::Array<juce::Component*>& out) { for (auto* k : c.getChildren()) { out.add (k); collectAll2 (*k, out); } }
static int presetMenuMode (juce::AudioProcessorEditor& ed, const juce::File& out, const juce::String& name, const juce::String& at)
{
    ed.addToDesktop (0); ed.setVisible (true); ed.toFront (false);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (400);
    auto* peer = ed.getPeer(); if (peer == nullptr) { std::printf ("%s: no peer\n", name.toRawUTF8()); return 1; }
    juce::Point<float> pt;
    if (at.contains (","))
        pt = { (float) at.upToFirstOccurrenceOf (",", false, false).getIntValue(), (float) at.fromFirstOccurrenceOf (",", false, false).getIntValue() };
    else
    {
        juce::Array<juce::Component*> all; collectAll2 (ed, all); juce::Component* hit = nullptr;
        for (auto* c : all)
        {
            const juce::String t (typeid (*c).name());
            if (c->isShowing() && (t.contains ("PresetBar") || t.contains ("PresetChip") || t.contains ("4Chip") || t.contains ("Presets"))) { hit = c; break; }
        }
        if (hit == nullptr) { std::printf ("%s: no preset selector found (give x,y)\n", name.toRawUTF8()); return 1; }
        pt = ed.getLocalPoint (hit, hit->getLocalBounds().getCentre().toFloat());
    }
    auto send = [&] (bool down)
    {
        peer->handleMouseEvent (juce::MouseInputSource::InputSourceType::mouse, peer->getComponent().getLocalPoint (&ed, pt),
                                down ? juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier) : juce::ModifierKeys(), 1.0f, 0.0f, juce::Time::currentTimeMillis());
        juce::MessageManager::getInstance()->runDispatchLoopUntil (40);
    };
    send (false); send (true); send (false);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (500);
    auto& desk = juce::Desktop::getInstance();
    const auto e0 = ed.getScreenPosition();
    juce::Rectangle<int> area = ed.getLocalBounds();
    std::vector<juce::Component*> menus;
    for (int k = 0; k < desk.getNumComponents(); ++k)
        if (auto* d = desk.getComponent (k)) if (d != &ed && d->isVisible() && d->getWidth() > 4) { menus.push_back (d); area = area.getUnion (d->getScreenBounds() - e0); }
    if (menus.empty()) { std::printf ("%s: no menu opened\n", name.toRawUTF8()); return 1; }
    const float sc = 2.0f;
    juce::Image img (juce::Image::ARGB, (int) (area.getWidth() * sc), (int) (area.getHeight() * sc), true);
    {
        juce::Graphics g (img); g.fillAll (juce::Colour (0xff101010));
        g.drawImage (ed.createComponentSnapshot (ed.getLocalBounds(), true, sc), juce::Rectangle<float> ((float) -area.getX() * sc, (float) -area.getY() * sc, ed.getWidth() * sc, ed.getHeight() * sc));
        for (auto* d : menus)
        {
            const auto r = d->getScreenBounds() - e0 - area.getPosition();
            g.drawImage (d->createComponentSnapshot (d->getLocalBounds(), true, sc), (r.toFloat() * sc));
        }
    }
    savePng (img, out.getChildFile (name + "_presetmenu.png"));
    juce::PopupMenu::dismissAllActiveMenus();
    std::printf ("SHOT %s preset menu (%d window(s))\n", name.toRawUTF8(), (int) menus.size());
    return 0;
}

// "dragtest": real mouse events through the window's peer: press on every visible slider, drag 40 px and 90 px sideways and up, release; the plugin's parameter must move
static int dragTestMode (juce::AudioProcessor& proc, juce::AudioProcessorEditor& ed, const juce::String& name)
{
    ed.addToDesktop (0); ed.setVisible (true); ed.toFront (false);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
    auto* peer = ed.getPeer(); if (peer == nullptr) { std::printf ("%s: no peer\n", name.toRawUTF8()); return 1; }
    juce::Array<juce::Component*> all; collectAll (ed, all); int n = 0, dead = 0;
    auto send = [&] (juce::Point<float> posInEd, bool down)
    {
        const auto pos = peer->getComponent().getLocalPoint (&ed, posInEd);
        peer->handleMouseEvent (juce::MouseInputSource::InputSourceType::mouse, pos, down ? juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier) : juce::ModifierKeys(), 1.0f, 0.0f, juce::Time::currentTimeMillis());
        juce::MessageManager::getInstance()->runDispatchLoopUntil (15);
    };
    for (auto* c : all)
    {
        auto* sl = dynamic_cast<juce::Slider*> (c); if (sl == nullptr || ! sl->isVisible() || ! sl->isShowing() || sl->getWidth() < 20) continue;
        std::vector<float> before; for (auto* prm : proc.getParameters()) before.push_back (prm->getValue());
        const auto c0 = ed.getLocalPoint (sl, sl->getLocalBounds().getCentre().toFloat());
        send (c0, false);                                   // move onto it
        send (c0, true);                                    // press
        for (int i = 1; i <= 12; ++i) send (c0 + juce::Point<float> (7.0f * (float) i, -7.0f * (float) i), true);   // drag
        send (c0 + juce::Point<float> (84.0f, -84.0f), false);   // release
        int moved = -1, k = 0; for (auto* prm : proc.getParameters()) { if (std::abs (prm->getValue() - before[(size_t) k]) > 1.0e-6f) moved = k; ++k; }
        ++n;
        if (moved < 0) { ++dead; std::printf ("  NO RESPONSE: slider %dx%d at (%d,%d) %s\n", sl->getWidth(), sl->getHeight(), (int) c0.x, (int) c0.y, typeid (*sl).name()); }
        else std::printf ("  ok: slider %dx%d at (%d,%d) moved '%s'\n", sl->getWidth(), sl->getHeight(), (int) c0.x, (int) c0.y, proc.getParameters()[moved]->getName (40).toRawUTF8());
    }
    std::printf ("%s: %d sliders dragged with the mouse, %d did not respond\n", name.toRawUTF8(), n, dead);
    return 0;
}

// "audiotest <param> <value>": run the real processor (no window) on a voiced test tone with Mode = Live (parameter named "Mode" set to 1 when it exists), once at the
// default and once with the named parameter set (a real value, 0..1 of its range), and print the pitch and level of what comes out
static int audioTestMode (juce::AudioProcessor& proc, const juce::String& pname, float norm)
{
    auto setByName = [&] (const juce::String& n, float v) { for (auto* prm : proc.getParameters()) if (prm->getName (60) == n) { prm->setValueNotifyingHost (v); return true; } return false; };
    auto f0 = [] (const std::vector<float>& x, double sr)
    { double best = 0, bl = 1; for (int lag = (int) (sr / 400); lag < (int) (sr / 70); ++lag) { double c = 0; for (size_t i = 0; i + (size_t) lag < x.size(); i += 2) c += (double) x[i] * x[i + (size_t) lag]; if (c > best) { best = c; bl = lag; } } return sr / bl; };
    for (int pass = 0; pass < 2; ++pass)
    {
        proc.reset(); proc.prepareToPlay (48000.0, 512);
        setByName ("Mode", 1.0f);
        if (pass == 1) setByName (pname, norm);
        juce::AudioBuffer<float> buf (8, 512); juce::MidiBuffer midi; std::vector<float> out; double ph = 0; double rms = 0; long cnt = 0;
        for (int blk = 0; blk < 48000 * 4 / 512; ++blk)
        {
            for (int i = 0; i < 512; ++i)
            {
                const double t = (double) (blk * 512 + i) / 48000.0, f = 150.0 + 8.0 * std::sin (t * 3.0); ph += 6.2831853 * f / 48000.0;
                double x = 0; for (int h = 1; h <= 12; ++h) x += std::sin (h * ph) / h; x *= 0.25 * (0.6 + 0.4 * std::sin (t * 5.0));
                for (int c = 0; c < 8; ++c) buf.setSample (c, i, c < 2 ? (float) x : 0.0f);
            }
            proc.processBlock (buf, midi);
            if (blk * 512 > 48000 * 5 / 2) for (int i = 0; i < 512; ++i) { out.push_back (buf.getSample (0, i)); rms += (double) buf.getSample (0, i) * buf.getSample (0, i); ++cnt; }
        }
        std::printf ("%s: %s, output pitch %.1f Hz, level %.1f dB\n", pass == 0 ? "default " : (pname + "=" + juce::String (norm, 2)).toRawUTF8(), pass == 0 ? "" : "", f0 (out, 48000.0), 10 * std::log10 (rms / (double) cnt + 1e-12));
    }
    return 0;
}

// "multitest <inChannels> <name>=<0..1> ...": run the real processor (no window) on a multichannel input (every channel its own sine, 100 Hz x channel number, same level),
// set the named parameters (0..1 of their range), and print the level of every output channel
static int multiTestMode (juce::AudioProcessor& proc, int argc, char** argv)
{
    const int nIn = juce::String (argv[4]).getIntValue();
    proc.setPlayConfigDetails (nIn, 8, 48000.0, 512);
    proc.reset(); proc.prepareToPlay (48000.0, 512);
    for (int a = 5; a < argc; ++a)
    {
        const juce::String arg (argv[a]); const auto name = arg.upToFirstOccurrenceOf ("=", false, false);
        bool ok = false; for (auto* prm : proc.getParameters()) if (prm->getName (60) == name) { prm->setValueNotifyingHost (arg.fromFirstOccurrenceOf ("=", false, false).getFloatValue()); ok = true; }
        if (! ok) std::printf ("no parameter named %s\n", name.toRawUTF8());
    }
    juce::AudioBuffer<float> buf (8, 512); juce::MidiBuffer midi; double rms[8] = {}; long cnt = 0; double ph[8] = {};
    for (int blk = 0; blk < 48000 * 2 / 512; ++blk)
    {
        buf.clear();
        for (int i = 0; i < 512; ++i) for (int c = 0; c < nIn; ++c) { ph[c] += 6.2831853 * 100.0 * (c + 1) / 48000.0; buf.setSample (c, i, 0.2f * (float) std::sin (ph[c])); }
        proc.processBlock (buf, midi);
        if (blk * 512 > 48000) { for (int i = 0; i < 512; ++i) for (int c = 0; c < 8; ++c) rms[c] += (double) buf.getSample (c, i) * buf.getSample (c, i); cnt += 512; }
    }
    for (int c = 0; c < 8; ++c) std::printf ("out %d  %.1f dB\n", c + 1, 10 * std::log10 (rms[c] / (double) cnt + 1e-12));
    return 0;
}

extern "C" bool shotIsKitPlugin();   // kitstyle.cpp, one per plugin

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 3) { std::printf ("usage: shot <outdir> <Name>\n"); return 1; }
    const juce::File out (argv[1]);
    out.createDirectory();
#if __has_include("Common/Source/Grimoire.h")
    // a kit plugin always opens in Grimoire (asked of the plugin's own object, see kitstyle.cpp); a standalone only with SHOT_GRIMOIRE
    if (std::getenv ("SHOT_GRIMOIRE") != nullptr || shotIsKitPlugin()) grimoire::setStyle (grimoire::Style::grimoire);
    else if (std::getenv ("SHOT_SLATE") != nullptr) grimoire::setStyle (grimoire::Style::classic);
#endif
    if (argc > 3 && juce::String (argv[3]) == "churn") return churnMode (argv[2], argc > 4 ? juce::String (argv[4]).getIntValue() : 100);
    std::unique_ptr<juce::AudioProcessor> p (createPluginFilter_plugin());
    if (argc > 4 && juce::String (argv[3]) == "multitest") { const int r = multiTestMode (*p, argc, argv); p.reset(); return r; }
    p->setPlayConfigDetails (2, 2, 48000.0, 512);
    if (std::getenv ("SHOT_71") != nullptr)   // SHOT_71=1: a 7.1 track (in and out), so surround meters and sources have something to show
    {
        juce::AudioProcessor::BusesLayout l; l.inputBuses.add (juce::AudioChannelSet::create7point1()); l.outputBuses.add (juce::AudioChannelSet::create7point1());
        if (! p->setBusesLayout (l)) std::printf ("%s: no 7.1 layout\n", argv[2]);
        p->setRateAndBufferSizeDetails (48000.0, 512);
    }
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
    if (const char* sk = std::getenv ("SHOT_SET"))      // SHOT_SET=name=value[,name=value...]: state attributes, or saved parameters by id, set before the window opens (works with any mode, e.g. perf)
    {
        juce::MemoryBlock mb; p->getStateInformation (mb);
        if (auto xml = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize()))
        {
            for (const auto& pair : juce::StringArray::fromTokens (juce::String (sk), ",", ""))
            {
                const auto kv = juce::StringArray::fromTokens (pair, "=", "");
                bool asParam = false;
                for (auto* c : xml->getChildWithTagNameIterator ("PARAM"))
                    if (c->getStringAttribute ("id") == kv[0]) { c->setAttribute ("value", kv[1]); asParam = true; }
                if (! asParam) xml->setAttribute (kv[0], kv[1]);
            }
            juce::MemoryBlock nb; juce::AudioProcessor::copyXmlToBinary (*xml, nb);
            p->setStateInformation (nb.getData(), (int) nb.getSize());
        }
    }
    // third argument "allmax": every continuous parameter at its maximum before the window opens (to see what a dial at 100 does); the file is <Name>_allmax.png
    if (argc > 3 && juce::String (argv[3]) == "allmax")
    {
        for (auto* prm : p->getParameters()) if (! prm->isDiscrete()) prm->setValueNotifyingHost (1.0f);
        suffix = "_allmax";
    }
    if (argc > 5 && juce::String (argv[3]) == "audiotest") return audioTestMode (*p, argv[4], (float) juce::String (argv[5]).getDoubleValue());
    std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
    if (ed == nullptr) { std::printf ("%-14s NO EDITOR\n", argv[2]); return 2; }
    ed->setVisible (true);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (700);
    if (argc > 5 && juce::String (argv[3]) == "audiotest") return audioTestMode (*p, argv[4], (float) juce::String (argv[5]).getDoubleValue());
    if (const char* sp = std::getenv ("SHOT_PRESET"))   // SHOT_PRESET=n: load factory preset n first (and fit the window around it)
    {
        p->setCurrentProgram (std::atoi (sp)); juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
        if (auto* b = findButton (*ed, "Fit the whole")) b->triggerClick();
    }
    if (const char* sk = std::getenv ("SHOT_SET2"))     // SHOT_SET2=id=value[,...]: parameters in their own units, after SHOT_PRESET
        for (const auto& pair : juce::StringArray::fromTokens (juce::String (sk), ",", ""))
            for (auto* q : p->getParameters())
                if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (q))
                    if (r->paramID == pair.upToFirstOccurrenceOf ("=", false, false)) r->setValueNotifyingHost (r->convertTo0to1 (pair.fromFirstOccurrenceOf ("=", false, false).getFloatValue()));
    if (const char* sc = std::getenv ("SHOT_CLICK"))    // SHOT_CLICK=x,y[;x,y>x2,y2...]: real clicks (and drags) at window pixels, before anything is drawn (needs the atoms of xatoms.c on a bare Xvfb)
    {
        ed->addToDesktop (0); ed->setVisible (true); juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
        auto send = [&] (juce::Point<float> pt, bool held)
        {
            if (auto* peer = ed->getPeer())
                peer->handleMouseEvent (juce::MouseInputSource::InputSourceType::mouse, peer->getComponent().getLocalPoint (ed.get(), pt), held ? juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier) : juce::ModifierKeys(), 1.0f, 0.0f, juce::Time::currentTimeMillis());
            juce::MessageManager::getInstance()->runDispatchLoopUntil (held ? 40 : 60);
        };
        auto point = [] (const juce::String& t) { return juce::Point<float> ((float) t.upToFirstOccurrenceOf (",", false, false).getIntValue(), (float) t.fromFirstOccurrenceOf (",", false, false).getIntValue()); };
        for (const auto& at : juce::StringArray::fromTokens (juce::String (sc), ";", ""))
        {
            const auto from = point (at.upToFirstOccurrenceOf (">", false, false));
            const auto to = at.contains (">") ? point (at.fromFirstOccurrenceOf (">", false, false)) : from;   // x,y>x2,y2: a drag
            const bool stay = at.endsWithChar ('!');                                                          // x,y>x2,y2!: the button stays down, for a picture of the drag
            send (from, false); send (from, true);
            if (to != from) for (int k = 1; k <= 12; ++k) send (from + (to - from) * ((float) k / 12.0f), true);
            if (! stay) send (to, false);
        }
        juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
    }
    if (argc > 3 && juce::String (argv[3]) == "presetmenu") { const int r = presetMenuMode (*ed, out, argv[2], argc > 4 ? juce::String (argv[4]) : juce::String()); ed.reset(); p.reset(); return r; }
    if (argc > 3 && juce::String (argv[3]) == "dragtest") { const int r = dragTestMode (*p, *ed, argv[2]); ed.reset(); p.reset(); return r; }
    if (argc > 3 && juce::String (argv[3]) == "slidertest") { const int r = sliderTestMode (*p, *ed, argv[2]); ed.reset(); p.reset(); return r; }
    if (argc > 3 && juce::String (argv[3]) == "hittest") { const int r = hitTestMode (*ed, argv[2]); ed.reset(); p.reset(); return r; }
    if (argc > 3 && juce::String (argv[3]) == "dumpparams") { shotDumpParams (p.get()); ed.reset(); p.reset(); return 0; }
    if (argc > 4 && juce::String (argv[3]) == "hero") { const int r = heroMode (*p, *ed, out, argv[2], argv[4], argc > 5 ? juce::String (argv[5]).getDoubleValue() : 8.0); ed.reset(); p.reset(); return r; }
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
    if (const char* sf = std::getenv ("SHOT_PATCH"))    // SHOT_PATCH=file: a text patch (Conflagration) loaded as the session's extra state
    {
        juce::MemoryBlock st; p->getStateInformation (st);
        if (auto xml = juce::AudioProcessor::getXmlFromBinary (st.getData(), (int) st.getSize()))
        {
            xml->setAttribute ("extra", juce::File (sf).loadFileAsString());
            juce::MemoryBlock out; juce::AudioProcessor::copyXmlToBinary (*xml, out);
            p->setStateInformation (out.getData(), (int) out.getSize());
            juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
            if (auto* b = findButton (*ed, "Fit the whole")) b->triggerClick();
        }
    }
    if (std::getenv ("SHOT_ADD") != nullptr)            // SHOT_ADD=1: open Conflagration's module sidebar
    {
        if (auto* b = findButton (*ed, "A sidebar with a picture")) b->triggerClick();
        juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
    }
    if (const char* sf = std::getenv ("SHOT_FILE"))   // SHOT_FILE=file.wav[,more.wav]: drop those files on the first component that takes dropped files (a sound loaded into Ouroboros, Starchaser...)
    {
        std::function<bool (juce::Component&)> drop = [&] (juce::Component& c)
        {
            if (auto* t = dynamic_cast<juce::FileDragAndDropTarget*> (&c)) { t->filesDropped (juce::StringArray::fromTokens (sf, ",", ""), 0, 0); return true; }   // several files: a,b,c
            for (auto* k : c.getChildren()) if (drop (*k)) return true;
            return false;
        };
        drop (*ed);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (300);
    }
    if (std::getenv ("SHOT_AUDIO") != nullptr)   // run a second of sound (a tone and a little noise) first, so meters, signals and animations have something to show
    {
        const int shotCh = juce::jmax (2, p->getTotalNumInputChannels(), p->getTotalNumOutputChannels()), shotIn = std::getenv ("HERO_INPUTS") != nullptr ? std::atoi (std::getenv ("HERO_INPUTS")) : 2;
        juce::AudioBuffer<float> buf (shotCh, 512); juce::MidiBuffer midi; juce::Random rnd (7); int n = 0;
        for (int blk = 0; blk < 110; ++blk)
        {
            for (int i = 0; i < 512; ++i, ++n) { const float v = 0.3f * std::sin (0.0288f * (float) n) + 0.05f * (rnd.nextFloat() - 0.5f); for (int c = 0; c < shotCh; ++c) buf.setSample (c, i, c < shotIn ? v : 0.0f); }
            midi.clear(); p->processBlock (buf, midi);
            juce::MessageManager::getInstance()->runDispatchLoopUntil (4);
        }
    }
    const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
    const auto f = out.getChildFile (juce::String (argv[2]) + suffix + ".png");
    f.deleteFile();
    juce::FileOutputStream fos (f);
    juce::PNGImageFormat png;
    png.writeImageToStream (img, fos);
    if (argc > 3 && juce::String (argv[3]).startsWith ("view:"))   // view:<start of a button's tooltip>:<file suffix>: click it, then draw the window again
    {
        const auto parts = juce::StringArray::fromTokens (juce::String (argv[3]).substring (5), ":", "");
        if (auto* b = findButton (*ed, parts[0])) { b->triggerClick(); juce::MessageManager::getInstance()->runDispatchLoopUntil (900); }
        else if (clickKey (*ed, parts[0])) juce::MessageManager::getInstance()->runDispatchLoopUntil (900);
        else if (clickByMouse (*ed, parts[0])) juce::MessageManager::getInstance()->runDispatchLoopUntil (2500);
        const auto imgV = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        const auto fv = out.getChildFile (juce::String (argv[2]) + "_" + (parts.size() > 1 ? parts[1] : juce::String ("view")) + ".png");
        fv.deleteFile();
        juce::FileOutputStream fosV (fv);
        juce::PNGImageFormat pngV;
        pngV.writeImageToStream (imgV, fosV);
    }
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
