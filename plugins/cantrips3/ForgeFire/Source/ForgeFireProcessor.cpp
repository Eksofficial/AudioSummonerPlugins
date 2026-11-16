#include "ForgeFireProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ForgeFireProcessor();
}
