#include "CongregationProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new CongregationProcessor();
}
