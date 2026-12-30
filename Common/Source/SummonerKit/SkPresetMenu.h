#pragma once

// The preset menu of the consoles, in groups (opt-in: Traits `presetGroups()`, see SkProcessor.h). Each group is its own column under a heading:
// the presets marked '-' (Init) sit at the top of the first column, then MUSIC, POST AND MIX, GAME AND DESIGN, then YOUR PRESETS (a plugin's own
// headings, Traits `presetGroupTitle`, come before MUSIC: Thud). The preset
// numbers do not change (hosts and sessions keep them); only the menu is arranged. A plugin without groups gets the old flat menu.

#include "SkProcessor.h"

namespace sk
{
    inline void fillPresetMenu (juce::PopupMenu& m, const SkProcessorBase& p, int current)
    {
        const int nf = p.numFactoryPresets(), n = p.numPresets();
        bool grouped = nf > 0;
        for (int i = 0; i < nf && grouped; ++i) if (p.presetGroup (i) == 0) grouped = false;
        if (! grouped)
        {
            for (int i = 0; i < n; ++i) m.addItem (i + 1, p.presetName (i), true, i == current);
            return;
        }
        bool any = false;
        for (int i = 0; i < nf; ++i) if (p.presetGroup (i) == '-') { m.addItem (i + 1, p.presetName (i), true, i == current); any = true; }
        for (const auto& own : p.presetGroupTitles())                                        // opt-in: the plugin's own groups first, one under the other
        {
            m.addSectionHeader (own.substring (2)); any = true;
            for (int i = 0; i < nf; ++i) if ((juce::juce_wchar) (unsigned char) p.presetGroup (i) == own[0]) m.addItem (i + 1, p.presetName (i), true, i == current);
        }
        const bool ownGroups = p.presetGroupTitles().size() > 0;
        const struct { char c; const char* title; } groups[] = { { 'M', "MUSIC" }, { 'P', "POST AND MIX" }, { 'G', "GAME AND DESIGN" } };
        for (auto& g : groups)
        {
            bool first = true;
            for (int i = 0; i < nf; ++i)
            {
                if (p.presetGroup (i) != g.c) continue;
                if (first)
                {
                    if (any && (g.c != 'M' || ownGroups)) m.addColumnBreak();
                    m.addSectionHeader (g.title); first = false; any = true;
                }
                m.addItem (i + 1, p.presetName (i), true, i == current);
            }
        }
        if (n > nf)
        {
            if (any) m.addColumnBreak();
            m.addSectionHeader ("YOUR PRESETS");
            for (int i = nf; i < n; ++i) m.addItem (i + 1, p.presetName (i), true, i == current);
        }
    }
}
