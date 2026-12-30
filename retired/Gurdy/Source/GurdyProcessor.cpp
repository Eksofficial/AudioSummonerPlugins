#include "GurdyProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new GurdyProcessor();
}
