#include "BonecrawlProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BonecrawlProcessor();
}
