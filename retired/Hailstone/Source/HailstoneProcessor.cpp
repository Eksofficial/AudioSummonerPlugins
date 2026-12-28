#include "HailstoneProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new HailstoneProcessor();
}
