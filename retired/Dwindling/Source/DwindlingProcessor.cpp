#include "DwindlingProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DwindlingProcessor();
}
