#include "ConflagrationProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ConflagrationProcessor();
}
