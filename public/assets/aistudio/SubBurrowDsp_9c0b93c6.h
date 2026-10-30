#pragma once

#include <JuceHeader.h>
#include "SummonerKit/SkDsp.h"

class SubBurrowDsp
{
public:
    SubBurrowDsp() = default;
    ~SubBurrowDsp() = default;

    void prepare(double sampleRate, int samplesPerBlock)
    {
        sampleRateHz = sampleRate;
    }

    void process(juce::AudioBuffer<float>& buffer, const float params[])
    {
        const float subWeight      = params[0];
        const float rumbleFreq     = params[1];
        const float scratchDensity = params[2];
        const float scratchMix     = params[3];
        const float barkFormant    = params[4];
        const float barkSens       = params[5];
        const float grittiness     = params[6];
        const float outputGain     = params[7];

        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
        {
            auto* channelData = buffer.getWritePointer(channel);
            
            for (int i = 0; i < buffer.getNumSamples(); ++i)
            {
                float drySample = channelData[i];

                float subRumble = computeSubRumble(drySample, rumbleFreq) * juce::Decibels::decibelsToGain(subWeight);
                float dirtScratch = generateScratchNoise(scratchDensity) * scratchMix;
                float chestResonance = processFormantResonator(drySample, barkSens, barkFormant);

                float processed = drySample + subRumble + dirtScratch + chestResonance;
                processed = applyWavefolder(processed, grittiness);

                channelData[i] = processed * juce::Decibels::decibelsToGain(outputGain);
            }
        }
    }

private:
    double sampleRateHz = 44100.0;

    float computeSubRumble(float input, float cutoff)
    {
        return input;
    }

    float generateScratchNoise(float density)
    {
        return ((float)rand() / RAND_MAX * 2.0f - 1.0f) * density;
    }

    float processFormantResonator(float input, float sensitivity, float formantShift)
    {
        return 0.0f;
    }

    float applyWavefolder(float input, float drive)
    {
        return std::tanh(input * (1.0f + drive * 2.0f));
    }
};
