#pragma once

// The "Enter your license key" dialog, shared by every Audio Summoner plugin.

#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include "SkLicense.h"

namespace sk::lic
{
    // The look of the dialogs below. Kit windows pass their own (the anchor's); the standalones set this once (fab::applyStyle)
    // so the dialogs use their palette and fonts instead of JUCE's blue-grey.
    inline juce::LookAndFeel* dialogLnf = nullptr;

    // A plain message with one OK button and no icon.
    inline void showNote (juce::Component& anchor, const juce::String& title, const juce::String& text)
    {
        auto* w = new juce::AlertWindow (title, text, juce::MessageBoxIconType::NoIcon, &anchor);
        w->setLookAndFeel (dialogLnf != nullptr ? dialogLnf : &anchor.getLookAndFeel());
        w->addButton ("OK", 0, juce::KeyPress (juce::KeyPress::returnKey));
        w->enterModalState (true, nullptr, true);
    }

    // activate: checks and stores the key, returns "" on success or the problem.
    inline void showDialog (juce::Component& anchor, const juce::String& pluginName,
                            std::function<juce::String (const juce::String&)> activateFn,
                            std::function<void()> onSuccess)
    {
        auto* w = new juce::AlertWindow ("Activate " + pluginName,
                                         "Paste the license key from your purchase email (it starts with AS-).\n"
                                         "It's checked on this computer; no internet needed.",
                                         juce::MessageBoxIconType::NoIcon, &anchor);
        w->setLookAndFeel (dialogLnf != nullptr ? dialogLnf : &anchor.getLookAndFeel());
        w->addTextEditor ("key", {}, "License key");
        w->addButton ("Activate", 1, juce::KeyPress (juce::KeyPress::returnKey));
        if (juce::String (buyUrl()).isNotEmpty()) w->addButton ("Buy", 2);
        w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        w->enterModalState (true, juce::ModalCallbackFunction::create (
            [safe = juce::Component::SafePointer<juce::Component> (&anchor), w, pluginName, activateFn, onSuccess] (int r)
            {
                if (r == 2) { juce::URL (buyUrl()).launchInDefaultBrowser(); return; }
                if (safe == nullptr || r != 1) return;
                const auto err = activateFn (w->getTextEditorContents ("key"));
                if (err.isEmpty())
                {
                    showNote (*safe, "Thank you!", pluginName + " is activated on this computer.");
                    if (onSuccess) onSuccess();
                }
                else
                    showNote (*safe, "Not activated", err);
            }), true);
    }
}
