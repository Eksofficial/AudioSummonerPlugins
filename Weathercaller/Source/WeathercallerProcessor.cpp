#include "WeathercallerProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new WeathercallerProcessor();
}
