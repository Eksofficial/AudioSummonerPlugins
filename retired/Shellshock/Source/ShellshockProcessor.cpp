#include "ShellshockProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ShellshockProcessor();
}
