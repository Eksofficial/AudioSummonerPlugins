#include "CarrionProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new CarrionProcessor();
}
