#pragma once

// Deathwatch's two exports, plain C++: a loop of the nest rendered to audio, and the same taps as a MIDI file.

#include "DeathwatchDsp.h"
#include <atomic>
#include <memory>

namespace dw
{
    // the notes of the four beetles in the MIDI file
    inline constexpr int kMidiNote[kBeetles] = { 36, 38, 42, 46 };

    inline int exportBars (const std::vector<float>& v) { return std::max (4, kPhraseOf[std::clamp ((int) std::lround (v[pPhrase]), 0, 3)]); }

    struct LoopJob
    {
        std::vector<float> params, memAudio, memMeta;
        std::string extra;
        double sr = 48000.0, bpm = 120.0, lfe = 0.3;
        sk::OutMode mode = sk::OutMode::stereo;
    };
    inline int channelsOf (sk::OutMode m) { return m == sk::OutMode::surround71 ? 8 : m == sk::OutMode::surround51 ? 6 : 2; }

    // Exactly `exportBars` bars, interleaved in WAV order, with the tails of a first round already ringing into it, so that it
    // loops. Empty if cancelled.
    inline std::vector<float> renderLoop (const LoopJob& j, const std::atomic<bool>* cancel = nullptr)
    {
        auto d = std::make_unique<Dsp>();
        d->prepare (j.sr);
        d->setOutput (j.mode, j.lfe);
        d->loadPacked (j.memAudio, j.memMeta);
        d->loadExtra (j.extra.empty() ? std::string ("dw1") : j.extra);
        std::vector<float> v = j.params;
        v[pStart] = (float) startTransport;
        d->setParams (v.data());
        d->reset();
        const int bars = exportBars (v), nc = channelsOf (j.mode), block = 256;
        const long len = std::lround (bars * 240.0 / j.bpm * j.sr);
        int map[8] = { 0, 1, 2, 3, 4, 5, 6, 7 };
        if (j.mode == sk::OutMode::surround71) { map[4] = 6; map[5] = 7; map[6] = 4; map[7] = 5; }   // WAV puts the rear pair first
        std::vector<float> out;
        out.reserve ((size_t) len * (size_t) nc);
        double o[8];
        for (long t = 0; t < 2 * len; ++t)
        {
            if (t % block == 0)
            {
                if (cancel != nullptr && cancel->load()) return {};
                d->setTransport (j.bpm, (double) t / j.sr * j.bpm / 60.0, true);
                d->setParams (v.data());
            }
            d->process (0.0, 0.0, o);
            if (t >= len) for (int c = 0; c < nc; ++c) out.push_back ((float) o[map[c]]);
        }
        return out;
    }

    // One Standard MIDI File (format 0, 480 ticks a quarter): each beetle on its own note, flurries, swing and stray as played.
    inline std::vector<std::uint8_t> midiBytes (const std::vector<float>& v, const std::string& extra, double bpm)
    {
        Nest nest;
        nestFrom (v.data(), nest);
        Saved saved;
        parseSaved (extra, saved);
        struct Ev { long tick; bool on; int note, vel; };
        std::vector<Ev> evs;
        const double step = 120.0;                      // ticks in a 16th
        const int omen = kOmenOf[std::clamp ((int) std::lround (v[pOmen]), 0, 3)];
        const double swing = v[pSwing] * 0.01, stray = v[pStray] * 0.01;
        const int steps = exportBars (v) * 16;
        const long endTick = steps * 120L;
        auto add = [&] (double at, double length, int note, int vel)
        {
            const long a = std::min (std::lround (at), endTick - 1), b = std::min (endTick, std::max (a + 1, std::lround (at + length)));   // nothing hangs over the loop's end
            evs.push_back ({ a, true, note, std::clamp (vel, 1, 127) });
            evs.push_back ({ b, false, note, 0 });
        };
        for (int g = 0; g < steps; ++g)
        {
            if (omen > 0 && (g / 16) % omen == omen - 1)
            {
                if (g % 16 == 4) for (int k = 0; k < 3; ++k) add ((g + 4 * k) * step, step, kMidiNote[0], 127);
                continue;
            }
            for (int bi = 0; bi < kBeetles; ++bi)
            {
                const Beetle& b = nest.b[(size_t) bi];
                if (! b.on) continue;
                Ring32 r;
                pattern (nest, bi, g / b.loop, r);
                applyEdits (saved.edits, nest, bi, r);
                const Hit& h = r[(size_t) (g % b.loop)];
                if (! h.on) continue;
                double late = 0.0;
                if (g % 2 == 1) late += swing * 0.36 * step;
                late += hash (b.seed, g % (16 * std::max (1, nest.phrase)), 21) * stray * 0.45 * step;
                const double gap = step / h.gap;
                double t = 0.0;
                for (int k = 0; k < h.burst; ++k)
                {
                    const double next = gap * std::pow (0.93, k);
                    add (g * step + late + t, std::min (next, step) * 0.8, kMidiNote[bi],
                         (int) std::lround (h.vel * (1.0 - 0.09 * k) * b.level * 127.0));
                    t += next;
                }
            }
        }
        // a note must end before the same one starts again
        std::stable_sort (evs.begin(), evs.end(), [] (const Ev& a, const Ev& b) { return a.tick != b.tick ? a.tick < b.tick : (! a.on && b.on); });
        std::array<int, 128> down {};
        std::vector<std::uint8_t> trk;
        long last = 0;
        auto var = [&] (std::uint32_t x)
        {
            std::uint8_t buf[5]; int n = 0;
            do { buf[n++] = (std::uint8_t) (x & 0x7f); x >>= 7; } while (x != 0);
            while (n > 1) trk.push_back ((std::uint8_t) (buf[--n] | 0x80));
            trk.push_back (buf[0]);
        };
        auto message = [&] (long tick, int status, int note, int vel)
        {
            var ((std::uint32_t) std::max (0L, tick - last)); last = std::max (last, tick);
            trk.push_back ((std::uint8_t) status); trk.push_back ((std::uint8_t) note); trk.push_back ((std::uint8_t) vel);
        };
        const std::uint32_t us = (std::uint32_t) std::lround (60000000.0 / std::max (20.0, bpm));
        for (std::uint8_t x : { 0x00, 0xff, 0x51, 0x03 }) trk.push_back (x);
        trk.push_back ((std::uint8_t) (us >> 16)); trk.push_back ((std::uint8_t) (us >> 8)); trk.push_back ((std::uint8_t) us);
        for (const Ev& e : evs)
        {
            if (e.on) { if (down[(size_t) e.note]++ > 0) { message (e.tick, 0x80, e.note, 0); down[(size_t) e.note] = 1; } message (e.tick, 0x90, e.note, e.vel); }
            else if (down[(size_t) e.note] > 0) { down[(size_t) e.note] = 0; message (e.tick, 0x80, e.note, 0); }
        }
        var ((std::uint32_t) std::max (0L, (long) (steps * step) - last));     // the file is exactly the bars long
        for (std::uint8_t x : { 0xff, 0x2f, 0x00 }) trk.push_back (x);
        std::vector<std::uint8_t> out { 'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 0x01, 0xe0, 'M', 'T', 'r', 'k' };
        const std::uint32_t n = (std::uint32_t) trk.size();
        for (int s = 24; s >= 0; s -= 8) out.push_back ((std::uint8_t) (n >> s));
        out.insert (out.end(), trk.begin(), trk.end());
        return out;
    }
}
