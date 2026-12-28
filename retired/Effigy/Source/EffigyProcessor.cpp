#include "EffigyProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new EffigyProcessor();
}
