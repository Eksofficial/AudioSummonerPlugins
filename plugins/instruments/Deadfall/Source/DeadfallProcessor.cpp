#include "DeadfallProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DeadfallProcessor();
}
