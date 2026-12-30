#include "PestilenceProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PestilenceProcessor();
}
