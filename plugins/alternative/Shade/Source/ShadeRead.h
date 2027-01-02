#pragma once

// A take into a Score (plain C++, no JUCE). Off the audio thread only: a 30 s take can take several seconds.

#include "ShadeScore.h"
#include "ShadeNet.h"

namespace shd
{
    struct Played { float time; int midi, vel; };   // a key that went down (vel > 0) or up (0), seconds into the take

    struct Take
    {
        std::vector<float> L, R;     // at `sr`
        double sr = 48000.0;
        std::vector<Played> keys;    // what came in as MIDI (read = rMidiIn)
        float keysLength = 0.0f;
    };

    inline Score readTake (const Take& in, int read, int sense, float bpm, unsigned id, const std::atomic<bool>* cancel = nullptr)
    {
        Score s;
        s.read = read; s.sense = sense; s.take = id; s.bpm = bpm;
        const float sn = (float) std::max (0, std::min (100, sense)) / 100.0f;
        const int n0 = (int) std::min (in.L.size(), in.R.size());
        s.length = (float) (n0 / in.sr);

        if (read == rMidiIn)
        {
            s.length = in.keysLength;
            std::array<float, 128> down; down.fill (-1.0f);
            std::array<int, 128> vel {};
            float first = -1.0f;
            for (const auto& k : in.keys)
            {
                const int m = std::max (0, std::min (127, k.midi));
                if (first < 0.0f && k.vel > 0) first = k.time;
                if (down[(size_t) m] >= 0.0f) { s.notes.push_back ({ down[(size_t) m], std::max (k.time, down[(size_t) m] + 0.02f), m, vel[(size_t) m], down[(size_t) m] }); down[(size_t) m] = -1.0f; }
                if (k.vel > 0) { down[(size_t) m] = k.time; vel[(size_t) m] = std::min (127, k.vel); }
            }
            for (int m = 0; m < 128; ++m) if (down[(size_t) m] >= 0.0f) s.notes.push_back ({ down[(size_t) m], in.keysLength, m, vel[(size_t) m], down[(size_t) m] });
            std::sort (s.notes.begin(), s.notes.end(), [] (const SNote& a, const SNote& b) { return a.start != b.start ? a.start < b.start : a.midi < b.midi; });
            if (first > 0.0f) for (auto& x : s.notes) { x.start -= first; x.end -= first; x.src = x.start; }   // it starts with the first key
            s.played.reserve (s.notes.size());
            s.quantize (0);
            return s;
        }
        if (n0 < 512) return s;

        // mono (and the two sides) at 44.1 kHz
        const auto l = resample (in.L.data(), n0, in.sr, kAsr), r = resample (in.R.data(), n0, in.sr, kAsr);
        const int n = (int) std::min (l.size(), r.size());
        std::vector<float> y ((size_t) n);
        for (int i = 0; i < n; ++i) y[(size_t) i] = 0.5f * (l[(size_t) i] + r[(size_t) i]);
        s.length = (float) (n / kAsr);
        if (stopped (cancel)) return s;

        s.slices = slices (y.data(), n, sn, 16);
        const auto loud = rms (y.data(), n, 1024, kHop);
        double top = 1.0e-9;
        for (double v : loud) top = std::max (top, v);
        auto velAt = [&] (double from, double to)
        {
            double m = 0.0;
            for (int i = std::max (0, (int) (from * kAsr / kHop)); i < std::min ((int) loud.size(), (int) (to * kAsr / kHop) + 1); ++i) m = std::max (m, loud[(size_t) i]);
            return std::max (1, std::min (127, (int) std::lround (30.0 + 97.0 * std::sqrt (m / top))));
        };
        if (stopped (cancel)) return s;

        if (read == rNotes)
        {
            NoteSettings set;
            set.delta = 0.28 - 0.24 * sn;
            const auto f0 = pyin (y.data(), n, 27.0, 2400.0, 4096, cancel);
            if (stopped (cancel)) return s;
            const auto notes = segment (f0, flux (y.data(), n), loud, set);
            const auto fine = pyin (y.data(), n, 55.0, 2400.0, 2048, cancel);
            if (stopped (cancel)) return s;
            const auto ln = lanes (loud, notes, fine);
            s.bend = ln.bend; s.vol = ln.volume;
            for (const auto& x : notes) s.notes.push_back ({ (float) x.start, (float) x.end, x.midi, velAt (x.start, x.end), (float) x.start });
        }
        else if (read == rChords)
        {
            const auto low = resample (in.L.data(), n0, in.sr, net::kSr);
            const auto lowR = resample (in.R.data(), n0, in.sr, net::kSr);
            std::vector<float> m (std::min (low.size(), lowR.size()));
            for (size_t i = 0; i < m.size(); ++i) m[i] = 0.5f * (low[i] + lowR[i]);
            ChordSettings set;
            set.onset = 0.9f - 0.4f * sn;
            const auto maps = net::listen (m.data(), (int) m.size(), cancel);
            if (stopped (cancel)) return s;
            for (const auto& x : readNotes (maps, set))
                s.notes.push_back ({ (float) x.start, (float) x.end, x.midi, std::max (1, std::min (127, (int) std::lround (127.0f * x.level))), (float) x.start });
        }
        else if (read == rDrums)
        {
            for (const auto& d : drums (y.data(), n))
                s.drums.push_back ({ (float) d.time, (float) d.time + 0.1f, d.kind, velAt (d.time, d.time + 0.05), (float) d.time });
        }
        else
        {
            s.move = movement (l.data(), r.data(), n, cancel);
        }
        s.played.reserve (s.notes.size());
        s.quantize (0);
        return s;
    }
}
