#pragma once

// Fills Biome's tiles from sound files (JUCE; SkRender.h's TileKit). A one-shot tile holds up to 8 s (mono) of up to twelve files: a file that
// fits stays whole, a longer recording gives its own phrases or its steadiest stretch, looked for in its first two minutes. A bed tile holds 16 s
// of one stereo file or 32 s of a mono one (BiomePrep.h chooses). A file's name says what kind of sound it is, which is saved with it.

#include "SkRender.h"
#include "BiomePrep.h"
#include <array>

namespace bio
{
    constexpr double kLookSeconds = 120.0;
    constexpr int kPickFiles = 6;      // the folder pick puts this many in a one-shot tile at most (more would empty a small folder at the first pick)
    // which sounds are loops (a copy: the loader runs on a worker thread)
    using Loops = std::array<bool, kSounds>;
    inline bool isBedTile (const Loops& loop, int slot) { return slot >= 0 && slot < kTiles && loop[(size_t) (slot / kSpotSlots)] && slot % kSpotSlots == 0; }

    // a file's samples, its silent start gone; R is empty for a one-shot (a point in the scene) and for a mono file
    inline bool readSound (const juce::File& file, bool bed, std::vector<float>& L, std::vector<float>& R, double& rate, juce::String& error)
    {
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
        if (reader == nullptr) { error = "That file isn't an audio format I can read."; return false; }
        rate = reader->sampleRate;
        if (rate < 1000.0 || reader->lengthInSamples < 16) { error = "That file is empty."; return false; }
        const int chans = (int) juce::jlimit (1u, 2u, reader->numChannels), n = (int) juce::jmin (reader->lengthInSamples, (juce::int64) (kLookSeconds * rate));
        juce::AudioBuffer<float> buf (chans, n);
        reader->read (&buf, 0, n, 0, true, chans > 1);

        L.assign (buf.getReadPointer (0), buf.getReadPointer (0) + n); R.clear();
        if (chans > 1) R.assign (buf.getReadPointer (1), buf.getReadPointer (1) + n);
        double diff = 0.0, sum = 0.0;
        for (size_t i = 0; i < R.size(); ++i) { const double d = L[i] - R[i], s = L[i] + R[i]; diff += d * d; sum += s * s; }
        if (! bed || (! R.empty() && diff < 1.0e-6 * sum))   // a one-shot is a point in the scene; and a stereo file with two equal sides is a mono one
        {
            for (size_t i = 0; i < R.size(); ++i) L[i] = 0.5f * (L[i] + R[i]);
            R.clear();
        }
        const float peak = juce::jmax (prep::peakOf (L.data(), n), prep::peakOf (R.data(), (int) R.size()));
        if (peak < 1.0e-5f) { error = "That file is silent."; return false; }
        if (peak > 1.0f)   // a float file over 0 dB: brought down whole, for the sounds are kept in 16 bits and would be clipped (their level is set by loudness anyway)
        {
            const float down = 0.98f / peak;
            for (auto& v : L) v *= down;
            for (auto& v : R) v *= down;
        }
        // the silence at the start goes (2 ms stay)
        size_t start = 0;
        while (start + 1 < L.size() && std::abs (L[start]) < peak * 0.003f && (R.empty() || std::abs (R[start]) < peak * 0.003f)) ++start;
        start -= juce::jmin (start, (size_t) (0.002 * rate));
        L.erase (L.begin(), L.begin() + (std::ptrdiff_t) start);
        if (! R.empty()) R.erase (R.begin(), R.begin() + (std::ptrdiff_t) start);

        return true;
    }

    inline double secondsOf (const juce::File& file)
    {
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
        return reader == nullptr || reader->sampleRate < 1000.0 ? 0.0 : (double) reader->lengthInSamples / reader->sampleRate;
    }

    inline bool loadTile (const Loops& loop, const juce::Array<juce::File>& files, int slot, const sk::render::SlotLoad* have, std::vector<sk::render::SlotLoad>& loads,
                          juce::StringArray& names, juce::Array<juce::File>& left, juce::String& error)
    {
        std::vector<float> L, R; double rate = 48000.0; juce::String err;
        auto note = [&] (const juce::File& f) { if (error.isEmpty()) error = f.getFileName() + ": " + err; };
        if (isBedTile (loop, slot))
        {
            for (int i = 0; i < files.size(); ++i)
            {
                if (! names.isEmpty()) { left.add (files[i]); continue; }     // one file a tile
                if (! readSound (files[i], true, L, R, rate, err)) { note (files[i]); continue; }
                const float peak = juce::jmax (prep::peakOf (L.data(), (int) L.size()), prep::peakOf (R.data(), (int) R.size()));
                std::vector<std::vector<float>> parts;
                const float flag = prep::chooseBed (L, R, rate, parts);
                for (int k = 0; k < kBedParts; ++k) loads.push_back ({ bedPart (slot / kSpotSlots, k), std::move (parts[(size_t) k]), rate, peak, k == 0 ? flag : 1.0f });
                names.add (files[i].getFileNameWithoutExtension());
            }
            return ! names.isEmpty();
        }

        sk::render::SlotLoad out { slot, {}, 0.0, 0.0f };
        if (have != nullptr && ! have->audio.empty()) { out = *have; out.slot = slot; prep::listOne (out.audio, out.rate, out.flag, out.tail); }
        std::vector<double> secs;
        for (auto& f : files) secs.push_back (secondsOf (f));
        const double used = out.audio.empty() ? 0.0 : (double) out.audio.size() / out.rate + kFileGap;
        const auto share = prep::shareOut (secs, kSlotSeconds - used, kMaxFiles - prep::filesIn (out.tail));
        for (int i = 0; i < files.size(); ++i)
        {
            if (secs[(size_t) i] > 0.0 && share[(size_t) i] <= 0.0) { left.add (files[i]); continue; }
            if (! readSound (files[i], false, L, R, rate, err)) { note (files[i]); continue; }
            if (out.audio.empty()) out.rate = rate;
            const auto stem = files[i].getFileNameWithoutExtension();
            prep::FileIn in; in.rate = rate; in.cat = categoryOfName (stem.toStdString());
            in.x = secs[(size_t) i] > kSlotSeconds ? prep::chooseSpot (L, rate, share[(size_t) i], in.cat) : std::move (L);
            if (prep::append (out.audio, out.rate, out.tail, in)) names.add (stem); else left.add (files[i]);
        }
        if (names.isEmpty()) return false;
        out.peak = prep::peakOf (out.audio.data(), (int) out.audio.size());
        out.flag = hintFlag ((int) out.tail[2] - 1);
        loads.push_back (std::move (out));
        return true;
    }
    // the further slots of a tile
    inline std::vector<int> partsOf (const Loops& loop, int slot)
    {
        std::vector<int> v;
        if (isBedTile (loop, slot)) for (int k = 1; k < kBedParts; ++k) v.push_back (slot + k);
        return v;
    }

    inline bool removeFile (sk::render::SlotLoad& l, int index)
    {
        if (! prep::takeOut (l.audio, l.rate, l.tail, index)) return false;
        l.peak = prep::peakOf (l.audio.data(), (int) l.audio.size()); l.flag = hintFlag ((int) l.tail[2] - 1);
        return true;
    }
    inline sk::render::TileKit tileKit (const Loops& loop)
    {
        sk::render::TileKit k;
        k.load = [loop] (const juce::Array<juce::File>& f, int slot, const sk::render::SlotLoad* have, std::vector<sk::render::SlotLoad>& l, juce::StringArray& n, juce::Array<juce::File>& left, juce::String& e) { return loadTile (loop, f, slot, have, l, n, left, e); };
        k.parts = [loop] (int slot) { return partsOf (loop, slot); };
        k.most = [loop] (int slot) { return isBedTile (loop, slot) ? 1 : kMaxFiles; };
        k.remove = [] (sk::render::SlotLoad& l, int index) { return removeFile (l, index); };
        return k;
    }
}
