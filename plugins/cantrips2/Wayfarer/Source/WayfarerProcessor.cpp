#include "WayfarerProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new WayfarerProcessor();
}
