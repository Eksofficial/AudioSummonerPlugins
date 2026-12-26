#include "HallmarkProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new HallmarkProcessor();
}
