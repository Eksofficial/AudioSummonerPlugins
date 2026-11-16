#include "RevenantProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new RevenantProcessor();
}
