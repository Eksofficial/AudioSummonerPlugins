#include "AcolyteProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AcolyteProcessor();
}
