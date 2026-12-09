#pragma once

// The console look (0 light, 1 dark, 2 hardware) kept for the user, not the session: one file shared by every console
// window on this computer (Prism, Temper and the SkConsole plugins). A session saved before this keeps its own look
// until the user presses the skin key once anywhere; from then on every console opens in the user's look.

#include <juce_core/juce_core.h>

namespace sk::skinpref
{
    inline juce::File file()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("AudioSummoner").getChildFile ("console-skin.txt");
    }
    // -1 when the user has not chosen yet
    inline int load()
    {
        const auto f = file();
        if (! f.existsAsFile()) return -1;
        const auto t = f.loadFileAsString().trim();
        if (! t.startsWith ("skin=")) return -1;
        return juce::jlimit (0, 2, t.fromFirstOccurrenceOf ("=", false, false).getIntValue());
    }
    inline void save (int mode)
    {
        const auto f = file();
        f.getParentDirectory().createDirectory();
        f.replaceWithText ("skin=" + juce::String (juce::jlimit (0, 2, mode)));
    }
    // the look to open in: the user's choice, else the session's
    inline int pick (int sessionMode) { const int u = load(); return u >= 0 ? u : sessionMode; }
}
