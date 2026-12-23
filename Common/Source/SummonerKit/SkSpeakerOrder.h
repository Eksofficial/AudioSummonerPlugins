#pragma once

// For plugins with their own processor whose channels are in the order L R C LFE Lb Rb Ls Rs (rears first, the WAV order): most hosts
// give an 8-channel track as 8 plain channels and that order fits. A host that declares the track as 7.1 gets JUCE's order instead
// (sides on 5 and 6, rears on 7 and 8). asWavOrder calls f with a buffer whose channels are in the plugin's order either way.
// (SkProcessor maps by speaker and does not need this.)

#include <juce_audio_processors/juce_audio_processors.h>
#include <utility>

namespace sk
{
    template <class F>
    void asWavOrder (const juce::AudioProcessor& p, juce::AudioBuffer<float>& b, F&& f)
    {
        using CS = juce::AudioChannelSet;
        auto sidesFirst = [&p] (bool input)
        {
            const auto set = p.getChannelLayoutOfBus (input, 0);
            return set.size() == 8 && set.getChannelIndexForType (CS::leftSurroundSide) == 4 && set.getChannelIndexForType (CS::leftSurroundRear) == 6;
        };
        if (b.getNumChannels() != 8 || ! (sidesFirst (false) || sidesFirst (true))) { f (b); return; }
        float* c[8];
        for (int i = 0; i < 8; ++i) c[i] = b.getWritePointer (i);
        std::swap (c[4], c[6]); std::swap (c[5], c[7]);
        juce::AudioBuffer<float> r (c, 8, b.getNumSamples());
        f (r);
    }
}
