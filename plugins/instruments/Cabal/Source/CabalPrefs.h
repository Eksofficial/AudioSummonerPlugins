// Cabal: what the window remembers between sessions, for every instance: whether a change is played at once, whether it animates, and the favourite presets.
#pragma once
#include <juce_data_structures/juce_data_structures.h>

namespace cnc::prefs
{
    inline juce::File file (const char* name) { return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("AudioSummoner").getChildFile (name); }
    inline void write (const char* name, const juce::String& text) { const auto f = file (name); f.getParentDirectory().createDirectory(); f.replaceWithText (text); }

    inline bool& hearSlot() { static bool on = file ("cabal-hear.txt").loadFileAsString().trim() != "off"; return on; }
    inline bool hearChanges() { return hearSlot(); }
    inline void setHearChanges (bool on) { hearSlot() = on; write ("cabal-hear.txt", on ? "on" : "off"); }

    inline bool& animationSlot() { static bool on = file ("cabal-animations.txt").loadFileAsString().trim() != "off"; return on; }
    inline bool animations() { return animationSlot(); }
    inline void setAnimations (bool on) { animationSlot() = on; write ("cabal-animations.txt", on ? "on" : "off"); }

    inline juce::StringArray& favourites()      // one name a line; a preset of the user's own as "user:<name>"
    {
        static juce::StringArray list = [] { auto l = juce::StringArray::fromLines (file ("cabal-favourites.txt").loadFileAsString()); l.removeEmptyStrings(); return l; }();
        return list;
    }
    inline bool isFavourite (const juce::String& key) { return favourites().contains (key); }
    inline void toggleFavourite (const juce::String& key) { auto& l = favourites(); if (l.contains (key)) l.removeString (key); else l.add (key); write ("cabal-favourites.txt", l.joinIntoString ("\n")); }
}
