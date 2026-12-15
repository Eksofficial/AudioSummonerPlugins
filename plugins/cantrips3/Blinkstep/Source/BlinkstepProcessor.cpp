#include "BlinkstepProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BlinkstepProcessor();
}
