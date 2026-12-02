#include "NimbusProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new NimbusProcessor();
}
