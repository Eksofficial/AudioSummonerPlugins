#include "GallowsProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new GallowsProcessor();
}
