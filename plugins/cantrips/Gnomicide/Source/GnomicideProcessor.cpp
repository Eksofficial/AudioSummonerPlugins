#include "GnomicideProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new GnomicideProcessor();
}
