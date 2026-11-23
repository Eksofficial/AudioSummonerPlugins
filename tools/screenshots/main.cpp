// Throwaway screenshot harness (not part of the repo): draws one plugin's editor to a PNG.
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <cstdio>
#include <ctime>
#include <cxxabi.h>
#include <typeinfo>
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

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 3) { std::printf ("usage: shot <outdir> <Name>\n"); return 1; }
    const juce::File out (argv[1]);
    out.createDirectory();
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
