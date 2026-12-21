// Compiled once per plugin, with that plugin's definitions (see CMakeLists.txt): says whether it was built as a kit plugin (the kit defines
// GRIMOIRE_NO_CLASSIC), which always opens in the Grimoire style. Without this the shared main.cpp object, compiled without the kit's
// definitions, could decide the style for every plugin: Vessel was drawn in the Classic gold, not its shipping lilac.
extern "C" bool shotIsKitPlugin()
{
#if defined (GRIMOIRE_NO_CLASSIC) && ! defined (GRIMOIRE_SWITCH)
    return true;
#else
    return false;
#endif
}

// Clicks a console window's key (MAIN / EXTRAS / GAME: an sk::con::Key, not a juce::Button) by the start of its tooltip. Here, because only this
// per-plugin object sees the kit's headers. Returns false when there is no such key (or the plugin has no console).
#if __has_include("SkConsole.h")
#include "SkConsole.h"
static bool clickKeyIn (juce::Component& c, const juce::String& tipStart)
{
    for (auto* k : c.getChildren())
    {
        if (auto* key = dynamic_cast<sk::con::Key*> (k)) if (key->getTooltip().startsWith (tipStart) && key->onClick) { key->onClick(); return true; }
        if (clickKeyIn (*k, tipStart)) return true;
    }
    return false;
}
extern "C" bool shotClickKey (void* comp, const char* tip) { return clickKeyIn (*static_cast<juce::Component*> (comp), juce::String (tip)); }
#else
extern "C" bool shotClickKey (void*, const char*) { return false; }
#endif

// "dumpparams": every parameter of the plugin as it is in the code (index, id, name, range, unit, choices, help) and its presets, one per line, tab separated.
#if __has_include("SkProcessor.h")
#include "SkProcessor.h"
#include <cstdio>
extern "C" void shotDumpParams (void* proc)
{
    auto* p = dynamic_cast<sk::SkProcessorBase*> (static_cast<juce::AudioProcessor*> (proc));
    if (p == nullptr) { std::printf ("no SkProcessorBase\n"); return; }
    for (int i = 0; i < p->numParams(); ++i)
    {
        const auto& q = p->info (i);
        juce::String ch;
        for (int c = 0; c < q.numChoices && q.choices != nullptr; ++c) ch << (c ? " / " : "") << q.choices[c];
        std::printf ("P\t%d\t%s\t%s\t%g\t%g\t%s\t%d\t%s\t%s\n", i, q.id, q.name, (double) q.lo, (double) q.hi, q.unit ? q.unit : "", q.kind, ch.toRawUTF8(), p->paramHelp (i).replace ("\t", " ").replace ("\n", " ").toRawUTF8());
    }
    for (int i = 0; i < p->numFactoryPresets(); ++i) std::printf ("S\t%d\t%s\n", i, p->presetName (i).toRawUTF8());
}
#else
extern "C" void shotDumpParams (void*) {}
#endif
