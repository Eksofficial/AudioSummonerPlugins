// Compiled once per plugin, with that plugin's definitions (see CMakeLists.txt): says whether it was built as a kit plugin (the kit defines
// GRIMOIRE_NO_CLASSIC), which always opens in the Grimoire style. Without this the shared main.cpp object, compiled without the kit's
// definitions, could decide the style for every plugin: Vessel was drawn in the Classic gold, not its shipping lilac.
extern "C" bool shotIsKitPlugin()
{
#ifdef GRIMOIRE_NO_CLASSIC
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
