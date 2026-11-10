#include "QuarrelProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new QuarrelProcessor();
}
