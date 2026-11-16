#include "RingSongProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new RingSongProcessor();
}
