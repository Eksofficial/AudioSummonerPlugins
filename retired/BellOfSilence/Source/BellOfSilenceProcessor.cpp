#include "BellOfSilenceProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BellOfSilenceProcessor();
}
