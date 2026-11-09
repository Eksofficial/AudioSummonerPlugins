#include "ChangelingProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ChangelingProcessor();
}
