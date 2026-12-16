#pragma once

// The tip card's heading for a control that has no heading of its own: the name of the
// parameter whose help text the tip starts with (a plugin's own dials and keys mostly
// set their tip to proc.paramHelp (i), sometimes with a hint after it). See SkHelp.h.

#include "SkHelp.h"
#include "SkProcessor.h"

namespace sk::help::detail
{
    inline const bool tipTitlesFromParams = []
    {
        tipTitleFinder() = [] (juce::Component& c, const juce::String& tip) -> juce::String
        {
            for (auto* p = &c; p != nullptr; p = p->getParentComponent())
                if (auto* ed = dynamic_cast<juce::AudioProcessorEditor*> (p))
                {
                    auto* sp = dynamic_cast<sk::SkProcessorBase*> (ed->getAudioProcessor());
                    if (sp == nullptr) return {};
                    juce::String best;
                    int bestLen = 0;
                    for (int i = 0; i < sp->numParams(); ++i)
                    {
                        const auto h = sp->paramHelp (i).trim();
                        if (h.length() >= 12 && h.length() > bestLen && tip.startsWith (h)) { best = juce::String (sp->info (i).name); bestLen = h.length(); }
                    }
                    return best;
                }
            return {};
        };
        return true;
    }();
}
