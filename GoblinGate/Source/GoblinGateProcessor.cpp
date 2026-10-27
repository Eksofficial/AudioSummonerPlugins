#include "GoblinGateProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new GoblinGateProcessor();
}
