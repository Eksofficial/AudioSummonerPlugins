#include "DeathwatchProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DeathwatchProcessor();
}
