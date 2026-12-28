#pragma once

// Reads a sound file for one of Biome's tiles (JUCE; SkRender.h's TileLoader). It looks at the first two minutes and keeps the best of them: a
// one-shot tile up to 8 s (mono) of the file's own phrases or its steadiest stretch, a bed tile 24 s of a stereo file or 48 s of a mono one
// (BiomePrep.h chooses). The file's name says what kind of sound it is, which is saved with it.

#include "SkRender.h"
#include "BiomePrep.h"

namespace bio
{
    constexpr double kLookSeconds = 120.0;

    inline bool loadTile (const juce::File& file, int slot, std::vector<sk::render::SlotLoad>& loads, juce::String& error)
    {
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
        if (reader == nullptr) { error = "That file isn't an audio format I can read."; return false; }
        const double rate = reader->sampleRate;
        if (rate < 1000.0 || reader->lengthInSamples < 16) { error = "That file is empty."; return false; }
        const int chans = (int) juce::jlimit (1u, 2u, reader->numChannels), n = (int) juce::jmin (reader->lengthInSamples, (juce::int64) (kLookSeconds * rate));
        juce::AudioBuffer<float> buf (chans, n);
        reader->read (&buf, 0, n, 0, true, chans > 1);

        std::vector<float> L (buf.getReadPointer (0), buf.getReadPointer (0) + n), R;
        if (chans > 1) R.assign (buf.getReadPointer (1), buf.getReadPointer (1) + n);
        const bool bed = slot >= kSpotTiles && slot < kTiles;
        double diff = 0.0, sum = 0.0;
        for (size_t i = 0; i < R.size(); ++i) { const double d = L[i] - R[i], s = L[i] + R[i]; diff += d * d; sum += s * s; }
        if (! bed || (! R.empty() && diff < 1.0e-6 * sum))   // a one-shot is a point in the scene; and a stereo file with two equal sides is a mono one
        {
            for (size_t i = 0; i < R.size(); ++i) L[i] = 0.5f * (L[i] + R[i]);
            R.clear();
        }
        const float peak = juce::jmax (prep::peakOf (L.data(), n), prep::peakOf (R.data(), (int) R.size()));
        if (peak < 1.0e-5f) { error = "That file is silent."; return false; }
        // the silence at the start goes (2 ms stay)
        size_t start = 0;
        while (start + 1 < L.size() && std::abs (L[start]) < peak * 0.003f && (R.empty() || std::abs (R[start]) < peak * 0.003f)) ++start;
        start -= juce::jmin (start, (size_t) (0.002 * rate));
        L.erase (L.begin(), L.begin() + (std::ptrdiff_t) start);
        if (! R.empty()) R.erase (R.begin(), R.begin() + (std::ptrdiff_t) start);

        if (! bed)
        {
            auto a = prep::chooseSpot (L, rate, kSlotSeconds, categoryOfName (file.getFileNameWithoutExtension().toStdString()));
            const float pk = prep::peakOf (a.data(), (int) a.size());
            loads.push_back ({ slot, std::move (a), rate, pk, hintFlag (categoryOfName (file.getFileNameWithoutExtension().toStdString())) });
            return true;
        }
        std::vector<std::vector<float>> parts;
        const float flag = prep::chooseBed (L, R, rate, parts);
        for (int k = 0; k < kBedParts; ++k) loads.push_back ({ bedPart (slot - kSpotTiles, k), std::move (parts[(size_t) k]), rate, peak, k == 0 ? flag : 1.0f });
        return true;
    }
    // the further slots of a tile
    inline std::vector<int> partsOf (int slot)
    {
        std::vector<int> v;
        if (slot >= kSpotTiles && slot < kTiles) for (int k = 1; k < kBedParts; ++k) v.push_back (bedPart (slot - kSpotTiles, k));
        return v;
    }
}
