#include "CastboundProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new CastboundProcessor();
}
