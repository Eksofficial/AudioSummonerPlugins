#pragma once

// Reads a sound file for Siegecraft's tiles (JUCE): the takes in it for a bank of hits, or the steadiest stretch for
// Ambience (SiegecraftCut.h). For SoundBank::cutter and FolderPicker::cutter / takeFn.

#include "SkRender.h"
#include "SiegecraftCut.h"

namespace sgc
{
    constexpr int kMaxTakes = 5;   // no bank has more tiles than this

    inline bool readTakes (const juce::File& file, int bankFirst, std::vector<sk::render::Piece>& out, juce::String& error)
    {
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
        if (reader == nullptr) { error = "That file isn't an audio format I can read."; return false; }
        const double rate = reader->sampleRate;
        if (rate < 1000.0 || reader->lengthInSamples < 16) { error = "That file is empty."; return false; }

        const int chans = (int) juce::jlimit (1u, 2u, reader->numChannels);
        const int n = (int) juce::jmin (reader->lengthInSamples, (juce::int64) (cut::kLookSeconds * rate));
        juce::AudioBuffer<float> buf (chans, n);
        reader->read (&buf, 0, n, 0, true, chans > 1);
        std::vector<float> mono ((size_t) n);
        float peak = 0.0f;
        for (int i = 0; i < n; ++i)
        {
            float s = 0.0f;
            for (int c = 0; c < chans; ++c) s += buf.getSample (c, i);
            mono[(size_t) i] = s / (float) chans;
            peak = juce::jmax (peak, std::abs (mono[(size_t) i]));
        }
        if (peak < 1.0e-5f) { error = "That file is silent."; return false; }

        int bank = 0;
        for (int b = 0; b < kBanks; ++b) if (kBankFirst[b] == bankFirst) bank = b;
        const auto takes = bank == bCrowd ? std::vector<cut::Take> { cut::bed (mono.data(), n, rate) } : cut::takes (mono.data(), n, rate, bank);
        for (const auto& t : takes)
        {
            if ((int) out.size() >= kMaxTakes) break;
            sk::render::Piece p;
            p.audio.assign (mono.begin() + t.a, mono.begin() + t.b);
            p.rate = rate;
            const int len = (int) p.audio.size();
            const int fadeIn = t.a > 0 ? juce::jmin (len, (int) (0.001 * rate)) : 0, fadeOut = juce::jmin (len, (int) (0.005 * rate));
            for (int i = 0; i < fadeIn; ++i) p.audio[(size_t) i] *= (float) i / (float) fadeIn;
            for (int i = 0; i < fadeOut; ++i) p.audio[(size_t) (len - 1 - i)] *= (float) i / (float) fadeOut;
            for (float v : p.audio) p.peak = juce::jmax (p.peak, std::abs (v));
            out.push_back (std::move (p));
        }
        return ! out.empty();
    }

    inline sk::render::Cutter cutter() { return readTakes; }

    // the best take of a file that holds several, for the search to judge ({0, 0}: one sound)
    inline std::pair<int, int> bestTake (const float* x, int n, double rate)
    {
        const auto t = cut::takes (x, n, rate, bSteel);
        return t.size() > 1 ? std::pair<int, int> { t[0].a, t[0].b } : std::pair<int, int> { 0, 0 };
    }
}
