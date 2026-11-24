#pragma once

// A processor that is deleted while its window is still open (some hosts, REAPER among them, can remove a plugin that way) would leave the
// window's destructor and timers talking to a dead processor. Called first thing in a processor's destructor: the window goes first.
#include <juce_audio_processors/juce_audio_processors.h>

namespace sk
{
    inline void closeEditorFirst (juce::AudioProcessor& p)
    {
        if (auto* mm = juce::MessageManager::getInstanceWithoutCreating())
            if (mm->isThisTheMessageThread())
                if (auto* e = p.getActiveEditor())
                    delete e;   // ~AudioProcessorEditor tells the processor (editorBeingDeleted)
    }
}
