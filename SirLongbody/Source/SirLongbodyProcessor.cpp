#include "SirLongbodyProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SirLongbodyProcessor();
}
