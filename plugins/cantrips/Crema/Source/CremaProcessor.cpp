#include "CremaProcessor.h"

juce::AudioProcessorEditor* JUCE_CALLTYPE createPluginFilter()
{
    return new CremaProcessor();
}
