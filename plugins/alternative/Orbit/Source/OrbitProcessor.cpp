#include "OrbitProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new OrbitProcessor();
}
