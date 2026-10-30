#include "SubBurrowProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SubBurrowProcessor();
}
