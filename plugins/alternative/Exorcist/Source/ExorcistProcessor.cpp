#include "ExorcistProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ExorcistProcessor();
}
