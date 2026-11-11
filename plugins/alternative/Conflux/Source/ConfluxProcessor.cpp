#include "ConfluxProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ConfluxProcessor();
}
