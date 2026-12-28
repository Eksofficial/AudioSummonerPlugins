#pragma once
// Copy and paste a place between consoles (the preset menu's PLACE section): the settings that mean the same on every console that has them.
//   gdist      Distance (SkDistance.h)                       Anvil, Chantry 2, Nimbus, Prism, Vane, Fray, Temper, Thud, Vault
//   distance   Radius (how far out on the speaker ring)      Nimbus, Prism, Temper (Thud's "distance" is its far hit: not copied)
//   rearlvl    Rear Level                                    Chantry, Nimbus, Prism, Temper
//   occ, occside, occwidth, occleak   the wall               Prism, Vane, Vault
//   angle1..4  where each line or stream sits                Prism, Temper
// The clipboard is a small text file in the user's Audio Summoner folder (it survives closing the project, and works between hosts).
// A paste sets only what the target has; the rest of the target is left alone.
#include <juce_core/juce_core.h>
#include "SkProcessor.h"

namespace sk::clip
{
    inline juce::File file()
    {
        auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
       #if JUCE_MAC
        base = base.getChildFile ("Application Support");
       #endif
        return base.getChildFile ("Audio Summoner").getChildFile ("place-clipboard.txt");
    }
    inline bool shared (const juce::String& plugin, const juce::String& id)
    {
        static const char* ids[] = { "gdist", "distance", "rearlvl", "occ", "occside", "occwidth", "occleak", "angle1", "angle2", "angle3", "angle4" };
        if (id == "distance" && plugin == "Thud") return false;
        for (auto* s : ids) if (id == s) return true;
        return false;
    }
    inline int copy (SkProcessorBase& p, const juce::String& plugin)
    {
        juce::StringArray lines; lines.add (plugin);
        for (int i = 0; i < p.numParams(); ++i)
        {
            const auto& in = p.info (i);
            if (shared (plugin, in.id)) lines.add (juce::String (in.id) + "=" + juce::String (p.getParam (i), 4));
        }
        file().getParentDirectory().createDirectory();
        file().replaceWithText (lines.joinIntoString ("\n"));
        return lines.size() - 1;
    }
    // what is on the clipboard: the plugin it came from (empty: nothing)
    inline juce::String source() { const auto f = file(); if (! f.existsAsFile()) return {}; juce::StringArray l; f.readLines (l); return l.isEmpty() ? juce::String() : l[0].trim(); }
    inline int paste (SkProcessorBase& p, const juce::String& plugin)
    {
        juce::StringArray lines; file().readLines (lines);
        if (lines.size() < 2) return 0;
        const juce::String from = lines[0].trim();
        int n = 0;
        for (int k = 1; k < lines.size(); ++k)
        {
            const auto id = lines[k].upToFirstOccurrenceOf ("=", false, false).trim();
            const float v = lines[k].fromFirstOccurrenceOf ("=", false, false).getFloatValue();
            if (! shared (plugin, id) || ! shared (from, id)) continue;
            for (int i = 0; i < p.numParams(); ++i)
                if (id == p.info (i).id) { const auto& in = p.info (i); p.setParamFromUi (i, juce::jlimit (in.lo, in.hi, v)); ++n; break; }
        }
        return n;
    }
    // the preset menu's PLACE section: ids 90001 and 90002
    inline void addItems (juce::PopupMenu& m, SkProcessorBase& p, const juce::String& plugin)
    {
        int mine = 0; for (int i = 0; i < p.numParams(); ++i) if (shared (plugin, p.info (i).id)) ++mine;
        if (mine <= 1) return;                                                   // Distance alone is not worth a menu section (Anvil, Fray, Thud)
        const auto src = source();
        m.addSeparator(); m.addSectionHeader ("PLACE");   // copies Distance, Radius, Rear Level, the wall and the angles (the full list as a heading widened the whole column)
        m.addItem (90001, "Copy this place");
        m.addItem (90002, src.isEmpty() ? juce::String ("Paste a place (none copied)") : "Paste the place copied from " + src, src.isNotEmpty());
    }
    // true when r was one of them
    inline bool handle (int r, SkProcessorBase& p, const juce::String& plugin)
    {
        if (r == 90001) { copy (p, plugin); return true; }
        if (r == 90002) { paste (p, plugin); return true; }
        return false;
    }
}
