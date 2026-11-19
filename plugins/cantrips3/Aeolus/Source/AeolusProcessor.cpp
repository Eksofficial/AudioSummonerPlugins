#include "AeolusProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AeolusProcessor();
}
