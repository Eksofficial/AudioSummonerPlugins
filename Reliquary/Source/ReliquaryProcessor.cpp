#include "ReliquaryProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ReliquaryProcessor();
}
