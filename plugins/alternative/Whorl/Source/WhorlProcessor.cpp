#include "WhorlProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new WhorlProcessor();
}
