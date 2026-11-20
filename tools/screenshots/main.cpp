// Throwaway screenshot harness (not part of the repo): draws one plugin's editor to a PNG.
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <cstdio>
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

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 3) { std::printf ("usage: shot <outdir> <Name>\n"); return 1; }
    const juce::File out (argv[1]);
    out.createDirectory();
    std::unique_ptr<juce::AudioProcessor> p (createPluginFilter_plugin());
    p->setPlayConfigDetails (2, 2, 48000.0, 512);
    p->prepareToPlay (48000.0, 512);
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
    std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
    if (ed == nullptr) { std::printf ("%-14s NO EDITOR\n", argv[2]); return 2; }
    ed->setVisible (true);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (700);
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
