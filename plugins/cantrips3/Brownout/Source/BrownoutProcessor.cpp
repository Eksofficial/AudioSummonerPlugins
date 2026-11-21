#include "BrownoutProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BrownoutProcessor();
}
