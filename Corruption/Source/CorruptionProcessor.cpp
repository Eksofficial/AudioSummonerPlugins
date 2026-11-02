#include "CorruptionProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new CorruptionProcessor();
}
