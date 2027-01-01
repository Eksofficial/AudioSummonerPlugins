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

    // YOUR PRESETS in a console's menu: save what you have under a name, save over your own, or delete it. The processor keeps the files (SkProcessor.h);
    // the menu's other numbers are the presets (1..n) and PLACE (90001..), so these stand clear of both.
    enum { kPresetSaveAs = 100001, kPresetSaveOver, kPresetDelete };
    inline void addPresetSaveItems (juce::PopupMenu& m, const SkProcessorBase& p, int current)
    {
        m.addSeparator();
        m.addItem (kPresetSaveAs, "Save as new preset...");
        if (p.isUserPreset (current))
        {
            m.addItem (kPresetSaveOver, "Save over \"" + p.presetName (current) + "\"");
            m.addItem (kPresetDelete, "Delete \"" + p.presetName (current) + "\"...");
        }
    }

    // true: r was one of the three, and is dealt with. `owner` is the window the name box stands on.
    inline bool handlePresetSave (int r, SkProcessorBase& p, juce::Component& owner)
    {
        if (r < kPresetSaveAs || r > kPresetDelete) return false;
        const int cur = p.getPresetIndex();
        auto save = [&p] (const juce::String& name)
        {
            if (! p.saveUserPreset (name))
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Couldn't save",
                                                        "The preset couldn't be written to " + p.userPresetFolder().getFullPathName());
        };
        if (r == kPresetSaveOver) { if (p.isUserPreset (cur)) save (p.presetName (cur)); return true; }
        const bool remove = r == kPresetDelete;
        if (remove && ! p.isUserPreset (cur)) return true;
        auto* w = new juce::AlertWindow (remove ? "Delete preset" : "Save preset",
                                         remove ? "Delete \"" + p.presetName (cur) + "\"? This can't be undone." : juce::String ("Name your preset."),
                                         juce::MessageBoxIconType::NoIcon, &owner);
        w->setLookAndFeel (&owner.getLookAndFeel());
        if (! remove) w->addTextEditor ("name", p.isUserPreset (cur) ? p.presetName (cur) : "My " + p.presetName (juce::jmax (0, cur)));
        w->addButton (remove ? "Delete" : "Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        w->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<juce::Component> (&owner), w, &p, save, remove, cur] (int res)
        {
            w->setLookAndFeel (nullptr);
            if (safe == nullptr || res != 1) return;
            if (remove) p.deleteUserPreset (cur);
            else if (const auto name = w->getTextEditorContents ("name").trim(); name.isNotEmpty()) save (name);
            safe->repaint();
        }), true);
        return true;
    }
}
