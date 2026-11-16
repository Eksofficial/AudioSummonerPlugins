#include "ThalassaProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ThalassaProcessor();
}
