#include "GauntletProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new GauntletProcessor();
}
