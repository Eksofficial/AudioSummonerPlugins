#include "ForsakenProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ForsakenProcessor();
}
