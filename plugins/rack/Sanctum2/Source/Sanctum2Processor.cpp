#include "Sanctum2Processor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Sanctum2Processor(); }
