#include "GrindstoneProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new GrindstoneProcessor();
}
