#include <juce_audio_utils/juce_audio_utils.h>
extern "C" int shotRun (const char*, const char*);
int main (int n, char** a) { juce::ScopedJuceInitialiser_GUI init; return shotRun (n > 1 ? a[1] : ".", n > 2 ? a[2] : ""); }
