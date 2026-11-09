#include "ConjureProcessor.h"

namespace
{
    // No paid Rack entries yet (the checker would call the kit's license check for the entry's product).
    bool rackLicensed (int) { return false; }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    // which Summoner FX this computer owns: the Rack unlocks those
    conjure::rack::ownedMask().store (conjure::rack::installedMask (&rackLicensed));
    return new ConjureProcessor();
}
