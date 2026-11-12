#include "ItsComingProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ItsComingProcessor();
}
