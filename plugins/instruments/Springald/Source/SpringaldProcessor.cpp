#include "SpringaldProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SpringaldProcessor();
}
