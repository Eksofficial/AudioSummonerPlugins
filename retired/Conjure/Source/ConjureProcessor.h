#pragma once

#include "SkProcessor.h"
#include "ConjureDsp.h"

struct ConjureTraits
{
    using Dsp  = conjure::Dsp;
    using View = conjure::Dsp::View;
    static constexpr int kNumParams = conjure::kNumParams;
    static constexpr bool hasMemory = true;      // one slot: the Feed sample
    static constexpr bool kLink = true;   // Summoner Link: Puppeteer can modulate it
    static constexpr bool isInstrument = true;
    static constexpr int kCeilingParam = conjure::pCeiling;
    static const sk::ParamInfo* params() { return conjure::params(); }
    static const std::vector<sk::Preset>& presets() { return conjure::presets(); }
    static const char* name() { return "Conjure"; }
    static double tailSeconds() { return 8.0; }
    static juce::AudioProcessorEditor* createEditor (sk::SkProcessorBase&);
    static const char* help (int i) { return conjure::help (i); }
};

// The kit processor, plus a recorder for Hum-to-sound: when armed, the plugin's optional audio input (the host's
// sidechain / input bus) is copied into a 12 s buffer, made in prepareToPlay, so nothing allocates while recording.
class ConjureProcessor : public sk::SkProcessor<ConjureTraits>
{
public:
    static constexpr double kMaxRecordSeconds = 12.0;

    void prepareToPlay (double sampleRate, int blockSize) override
    {
        sk::SkProcessor<ConjureTraits>::prepareToPlay (sampleRate, blockSize);
        recording = false;
        recSampleRate = sampleRate;
        rec.assign ((size_t) (sampleRate * kMaxRecordSeconds), 0.0f);
        recPos = 0;
    }

    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi) override
    {
        if (recording.load() && getTotalNumInputChannels() > 0)
        {
            const int n = buffer.getNumSamples(), ch = juce::jmin (2, getTotalNumInputChannels(), buffer.getNumChannels());
            int pos = recPos.load();
            for (int i = 0; i < n && pos < (int) rec.size(); ++i, ++pos)
            {
                float s = 0.0f;
                for (int c = 0; c < ch; ++c) s += buffer.getReadPointer (c)[i];
                rec[(size_t) pos] = s / (float) juce::jmax (1, ch);
            }
            recPos.store (pos);
            if (pos >= (int) rec.size()) recording = false;
        }
        sk::SkProcessor<ConjureTraits>::processBlock (buffer, midi);
    }

    // false when the host gives the plugin no audio input (the user has to enable it)
    bool startRecording()
    {
        if (rec.empty() || getTotalNumInputChannels() == 0) return false;
        recPos = 0;
        recording = true;
        return true;
    }
    bool isRecording() const { return recording.load(); }
    double recordedSeconds() const { return recSampleRate > 0 ? (double) recPos.load() / recSampleRate : 0.0; }
    std::vector<float> stopRecording (double& sampleRate)
    {
        recording = false;
        sampleRate = recSampleRate;
        const int n = juce::jmin (recPos.load(), (int) rec.size());
        return std::vector<float> (rec.begin(), rec.begin() + n);
    }

private:
    std::vector<float> rec;
    std::atomic<int> recPos { 0 };
    std::atomic<bool> recording { false };
    double recSampleRate = 48000.0;
};
