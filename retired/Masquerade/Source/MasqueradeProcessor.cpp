#include "MasqueradeProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MasqueradeProcessor();
}
