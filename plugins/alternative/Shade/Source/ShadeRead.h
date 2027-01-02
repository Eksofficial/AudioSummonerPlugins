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
    //==========================================================================
    // A MIDI file in place of a grab: its notes (with pitch bend and CC11 as the lanes), its drums (channel 10), or the
    // movement Shade itself writes (CC20 to 22 and the rest). Times in seconds; at most the first 60 s.
    struct MidiEv { double time; int status, d1, d2; };

    inline Score scoreFromMidi (std::vector<MidiEv> ev, float bpm, int sense, unsigned id)
    {
        constexpr double kMost = 60.0;
        Score s;
        s.take = id; s.bpm = bpm; s.sense = sense;
        std::stable_sort (ev.begin(), ev.end(), [] (const MidiEv& a, const MidiEv& b) { return a.time < b.time; });

        // the notes
        struct On { double at = -1.0; int vel = 0; };
        std::vector<On> down (16 * 128);
        std::vector<SNote> tuned, hits;
        double last = 0.0;
        bool movement = false;
        for (const auto& e : ev)
        {
            const int kind = e.status & 0xF0, ch = e.status & 15, d1 = e.d1 & 127;
            if (e.time > kMost + 30.0) break;
            last = std::max (last, e.time);
            if (kind == 0xB0 && (d1 == 20 || d1 == 21 || d1 == 22)) movement = true;
            if (kind != 0x90 && kind != 0x80) continue;
            auto& n = down[(size_t) (ch * 128 + d1)];
            if (n.at >= 0.0)
            {
                (ch == 9 ? hits : tuned).push_back ({ (float) n.at, (float) std::max (e.time, n.at + 0.02), d1, n.vel, (float) n.at });
                n.at = -1.0;
            }
            if (kind == 0x90 && e.d2 > 0) n = { e.time, std::min (127, e.d2) };
        }
        for (int i = 0; i < 16 * 128; ++i)
            if (down[(size_t) i].at >= 0.0)
                (i / 128 == 9 ? hits : tuned).push_back ({ (float) down[(size_t) i].at, (float) std::max (last, down[(size_t) i].at + 0.1), i % 128, down[(size_t) i].vel, (float) down[(size_t) i].at });
        auto byTime = [] (const SNote& a, const SNote& b) { return a.start != b.start ? a.start < b.start : a.midi < b.midi; };
        std::sort (tuned.begin(), tuned.end(), byTime);
        std::sort (hits.begin(), hits.end(), byTime);
        const bool drums = ! movement && hits.size() > tuned.size();
        const auto& used = drums ? hits : tuned;
        if (used.empty() && ! movement) return s;

        // it starts with the first note
        const double t0 = used.empty() ? 0.0 : used.front().start;
        const double length = std::max (0.1, std::min (kMost, last - t0));
        s.length = (float) length;

        // what the controllers say over time: the wheel (in semitones) and CC values
        auto lane = [&] (double step, int cc, double rest, auto&& out)
        {
            int range = 2, msb = 127, lsb = 127;
            double value = rest;
            size_t k = 0;
            const int n = (int) (length / step) + 1;
            for (int i = 0; i < n; ++i)
            {
                const double t = t0 + i * step + 1.0e-6;
                for (; k < ev.size() && ev[k].time <= t; ++k)
                {
                    const auto& e = ev[k];
                    const int kind = e.status & 0xF0;
                    if ((e.status & 15) == 9) continue;
                    if (kind == 0xB0 && e.d1 == 101) msb = e.d2;
                    if (kind == 0xB0 && e.d1 == 100) lsb = e.d2;
                    if (kind == 0xB0 && e.d1 == 6 && msb == 0 && lsb == 0) range = std::max (1, std::min (96, e.d2));
                    if (cc < 0 && kind == 0xE0) value = ((e.d1 & 127) + 128 * (e.d2 & 127) - 8192) / 8191.0 * range;
                    if (cc >= 0 && kind == 0xB0 && e.d1 == cc) value = (e.d2 & 127) / 127.0;
                }
                out (value);
            }
        };
        bool wheel = false, express = false;
        for (const auto& e : ev) { if ((e.status & 0xF0) == 0xE0) wheel = true; if ((e.status & 0xF0) == 0xB0 && e.d1 == 11) express = true; }

        if (movement)
        {
            s.read = rEffect;
            s.move.top = 0.25f;
            const double step = kMoveHop / kAsr;
            auto& m = s.move.c;
            lane (step, -1, 0.0, [&] (double v) { m[Movement::bend].push_back ((float) std::max (-24.0, std::min (24.0, v))); });
            lane (step, 11, 1.0, [&] (double v) { m[Movement::level].push_back ((float) (v * 48.0 - 48.0)); });
            lane (step, 20, 0.0, [&] (double v) { m[Movement::low].push_back ((float) v); });
            lane (step, 21, 0.0, [&] (double v) { m[Movement::mid].push_back ((float) v); });
            lane (step, 22, 0.0, [&] (double v) { m[Movement::high].push_back ((float) v); });
            lane (step, 1, 0.0, [&] (double v) { m[Movement::grit].push_back ((float) (v * 0.4)); });
            lane (step, 23, 0.0, [&] (double v) { m[Movement::width].push_back ((float) v); });
            lane (step, 74, 0.6, [&] (double v) { m[Movement::bright].push_back ((float) (30.0 * std::pow (400.0, v))); });
            return s;
        }
        for (auto n : used)
        {
            n.start -= (float) t0; n.end -= (float) t0; n.src = n.start;
            if (n.start >= kMost || s.notes.size() + s.drums.size() >= 4000) break;
            n.end = std::min (n.end, (float) kMost);
            if (drums) { n.midi = n.midi == 35 || n.midi == 36 ? 0 : n.midi >= 38 && n.midi <= 40 ? 1 : 2; s.drums.push_back (n); }
            else s.notes.push_back (n);
        }
        if (drums) s.read = rDrums;
        else
        {
            // notes that sound together are chords
            float end = 0.0f;
            s.read = rNotes;
            for (const auto& n : s.notes) { if (n.start < end - 0.03f) s.read = rChords; end = std::max (end, n.end); }
            if (s.read == rNotes && (wheel || express))
            {
                const double step = kHop / kAsr;
                lane (step, -1, 0.0, [&] (double v) { s.bend.push_back ((float) std::max (-12.0, std::min (12.0, v))); });
                if (express) lane (step, 11, 1.0, [&] (double v) { s.vol.push_back ((float) v); });
                else s.vol.clear();
            }
        }
        s.played.reserve (s.notes.size());
        s.quantize (0);
        return s;
    }

}
