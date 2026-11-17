#include "LeviathanProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new LeviathanProcessor();
}
