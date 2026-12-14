#pragma once

// Gurdy's exports, plain C++ (no JUCE; GurdyProcessor writes the files):
//  - patternToMidi: the pattern on show (or the whole chain, one pattern per slot, each at its own length and step) as
//    a Standard MIDI File, type 1, 480
//    ticks a quarter: a tempo track, the melody on channel 1 (the notes of the key, mode and octave set now; a hold
//    lengthens the note) and the kit on channel 10 (note 36 + the pad, as Gurdy plays it back), swing included. An
//    accent is velocity 127; other steps keep the pattern's own levels.
//  - renderStems: a private engine renders 1 to 8 bars of the patterns (the chain, if it is on) at a tempo, as a
//    loop: the end of the bars plays once first, like a host looping them, so the reverb and echo tails at the start
//    are the ones the loop's end leaves. Five stereo stems come out (GurdyEngine.h: mix, drums, melody, drone, effect
//    returns), each through Drive and Volume on its own; the pads, MIDI and punch-ins play no part.

#include <algorithm>
#include <atomic>
#include <cmath>
#include <memory>
#include <string>
#include <cstdint>
#include <vector>
#include "GurdyDsp.h"

namespace gdy::xport
{
    inline const char* const kStemNames[kStems] = { "mix", "drums", "melody", "drone", "fx returns" };

    //==========================================================================
    // MIDI
    namespace midi_detail
    {
        inline void vlq (std::vector<std::uint8_t>& o, std::uint32_t v)
        {
            std::uint8_t b[5]; int n = 0;
            b[n++] = (std::uint8_t) (v & 0x7f);
            while ((v >>= 7) != 0) b[n++] = (std::uint8_t) ((v & 0x7f) | 0x80);
            while (n > 0) o.push_back (b[--n]);
        }
        inline void be (std::vector<std::uint8_t>& o, std::uint32_t v, int bytes) { for (int i = bytes - 1; i >= 0; --i) o.push_back ((std::uint8_t) ((v >> (8 * i)) & 0xff)); }
        struct Ev { std::uint32_t t; int order; std::uint8_t a, b, c; };   // order: note-offs before note-ons at one tick
        inline void track (std::vector<std::uint8_t>& file, std::vector<Ev> ev, const char* name, const std::vector<std::uint8_t>& head = {})
        {
            std::stable_sort (ev.begin(), ev.end(), [] (const Ev& x, const Ev& y) { return x.t != y.t ? x.t < y.t : x.order < y.order; });
            std::vector<std::uint8_t> d = head;
            // the track's name
            d.push_back (0); d.push_back (0xff); d.push_back (0x03);
            std::vector<std::uint8_t> nm (name, name + std::char_traits<char>::length (name));
            vlq (d, (std::uint32_t) nm.size()); d.insert (d.end(), nm.begin(), nm.end());
            std::uint32_t now = 0;
            for (const auto& e : ev) { vlq (d, e.t - now); now = e.t; d.push_back (e.a); d.push_back (e.b); d.push_back (e.c); }
            d.push_back (0); d.push_back (0xff); d.push_back (0x2f); d.push_back (0);
            file.push_back ('M'); file.push_back ('T'); file.push_back ('r'); file.push_back ('k');
            be (file, (std::uint32_t) d.size(), 4);
            file.insert (file.end(), d.begin(), d.end());
        }
    }

    inline int degreeToMidi (int d, int root, int mode, int oct)
    {
        const int i = d - 1, o = (int) std::floor (i / 7.0), k = ((i % 7) + 7) % 7;
        return 48 + root + 12 * oct + 12 * o + MODES[std::clamp (mode, 0, kModes - 1)][k];
    }

    // oct: -1, 0, 1 (the Octave parameter minus one); swing 0..0.5 (the Swing parameter / 100)
    inline std::vector<std::uint8_t> patternToMidi (const Bank& b, bool wholeChain, int root, int mode, int oct, double bpm, double swing)
    {
        using namespace midi_detail;
        constexpr int kPpq = 480;
        std::vector<int> bars;
        if (wholeChain && b.chainLen() > 0) for (int k = 0; k < b.chainLen(); ++k) bars.push_back (b.chainAt (k));
        else bars.push_back (std::clamp (b.cur, 0, kPats - 1));
        const double sw = std::clamp (swing, 0.0, 0.5) * 0.6;
        std::vector<Ev> mel, kit;
        int noteOn = -1; std::uint32_t onAt = 0; std::uint8_t onVel = 0;
        auto endNote = [&] (std::uint32_t t)
        {
            if (noteOn < 0) return;
            mel.push_back ({ onAt, 1, 0x90, (std::uint8_t) noteOn, onVel });
            mel.push_back ({ std::max (t, onAt + 1), 0, 0x80, (std::uint8_t) noteOn, 0 });
            noteOn = -1;
        };
        // each pattern in turn at its own length and step (0.5.0); a step's repeats are written out, its octave
        // applied; a step with a chance is written as if it plays
        std::uint32_t start = 0;
        for (const int pi : bars)
        {
            const Pattern& pt = b.p[pi];
            const int len = pt.length(), spb = stepsPerBeat (pt.stepRate()), stepT = kPpq / spb;
            auto at = [&] (int s) -> std::uint32_t   // a step's tick, swung in pairs as the engine plays it
            {
                const int pair = s / 2;
                return start + (std::uint32_t) (pair * 2 * stepT + ((s % 2) ? (int) std::lround (stepT * (1.0 + sw)) : 0));
            };
            for (int s = 0; s < len; ++s)
            {
                const std::uint32_t t = at (s), tNext = s + 1 < len ? at (s + 1) : start + (std::uint32_t) (len * stepT);
                const std::uint32_t span = tNext > t ? tNext - t : 1;
                for (int pd = 0; pd < kKit; ++pd)
                    if (pt.drums[pd][s])
                    {
                        const double v = (s % spb == 0 ? 0.95 : 0.8);
                        const std::uint8_t vel = pt.drums[pd][s] == 2 ? 127 : (std::uint8_t) std::lround (v * 127.0);
                        const int r = sx::repeats (pt.dx[pd][s]);
                        for (int k = 0; k < r; ++k)
                        {
                            const std::uint32_t tk = t + span * (std::uint32_t) k / (std::uint32_t) r, len2 = std::max<std::uint32_t> (1, span / (std::uint32_t) (2 * r));
                            const std::uint8_t vk = k == 0 ? vel : (std::uint8_t) std::clamp ((int) std::lround (vel * (0.82 + 0.06 * k)), 1, 127);
                            kit.push_back ({ tk, 1, 0x99, (std::uint8_t) (36 + pd), vk });
                            kit.push_back ({ tk + len2, 0, 0x89, (std::uint8_t) (36 + pd), 0 });
                        }
                    }
                const int v = pt.mel[s];
                if (v == 0) endNote (t);
                else if (v > 0)
                {
                    endNote (t);
                    const int midiNote = std::clamp (degreeToMidi (v, root, mode, oct) + 12 * sx::octave (pt.mx[s]), 0, 127);
                    const std::uint8_t vel = pt.macc[s] ? 127 : 100;
                    const int r = sx::repeats (pt.mx[s]);
                    for (int k = 0; k < r; ++k)
                    {
                        if (k > 0) endNote (t + span * (std::uint32_t) k / (std::uint32_t) r);
                        noteOn = midiNote; onAt = t + span * (std::uint32_t) k / (std::uint32_t) r; onVel = k == 0 ? vel : (std::uint8_t) std::lround (vel * 0.9);
                    }
                }
                // -1: a hold, the note goes on
            }
            start += (std::uint32_t) (len * stepT);
        }
        endNote (start);

        std::vector<std::uint8_t> f;
        f.push_back ('M'); f.push_back ('T'); f.push_back ('h'); f.push_back ('d');
        be (f, 6, 4); be (f, 1, 2); be (f, 3, 2); be (f, kPpq, 2);
        // the tempo track: the tempo and 4/4
        std::vector<std::uint8_t> head;
        const std::uint32_t uspq = (std::uint32_t) std::lround (60000000.0 / std::clamp (bpm, 20.0, 400.0));
        head.insert (head.end(), { 0, 0xff, 0x51, 3 }); be (head, uspq, 3);
        head.insert (head.end(), { 0, 0xff, 0x58, 4, 4, 2, 24, 8 });
        track (f, {}, "Gurdy", head);
        track (f, mel, "Gurdy melody");
        track (f, kit, "Gurdy kit (channel 10)");
        return f;
    }

    //==========================================================================
    // Stems
    struct StemJob
    {
        std::vector<float> params;   // every Gurdy parameter (kNumParams)
        Bank bank;
        unsigned int seed = 1;
        double sr = 48000.0, bpm = 120.0;
        int bars = 4;
    };

    struct StemResult { std::vector<float> L[kStems], R[kStems]; };

    // The length of the bars, in samples.
    inline long stemLength (const StemJob& j)
    {
        return (long) std::llround (std::clamp (j.bars, 1, 64) * 4.0 * 60.0 / std::clamp (j.bpm, 20.0, 400.0) * j.sr);
    }

    // False if cancelled or the job is not valid. progress (optional) goes 0 to 1.
    inline bool renderStems (const StemJob& j, StemResult& out, const std::atomic<bool>& cancel, std::atomic<float>* progress = nullptr)
    {
        if ((int) j.params.size() < kNumParams || j.sr < 8000.0) return false;
        const long n = stemLength (j);
        const double pps = std::clamp (j.bpm, 20.0, 400.0) / (60.0 * j.sr);
        // the run-in: a whole number of the engine's 32-sample blocks, at least the length of the bars, ending at the
        // bars' end; then the host "loops" back to bar 1 on a block boundary, as the engine's steps need
        const long pre = ((n + B - 1) / B) * B;
        auto d = std::make_unique<Dsp>();
        d->prepare (j.sr);
        d->regenerate (j.seed);
        d->enableStems();
        Bank b = j.bank;
        d->stageBank (b, false, 0);
        std::vector<float> v = j.params;
        v[pSync] = 0.0f; v[pPlay] = 1.0f;
        for (int c = 0; c < kStems; ++c) { out.L[c].assign ((size_t) n, 0.0f); out.R[c].assign ((size_t) n, 0.0f); }
        const long total = pre + n;
        double l[kStems], r[kStems], o[8];
        for (long t = 0; t < total; t += B)
        {
            if (cancel.load (std::memory_order_relaxed)) return false;
            // the run-in plays the bars' last `pre` samples (from just before bar 1 to the end); then bar 1 again
            const double ppq = t < pre ? (double) (n - pre + t) * pps : (double) (t - pre) * pps;
            d->setTransport (j.bpm, ppq, true);
            d->setParams (v.data());
            const int m = (int) std::min<long> (B, total - t);
            for (int i = 0; i < m; ++i)
            {
                d->process (0.0, 0.0, o);
                if (t + i >= pre)
                {
                    d->stemSample (l, r);
                    const size_t k = (size_t) (t + i - pre);
                    for (int c = 0; c < kStems; ++c)
                    {
                        out.L[c][k] = std::isfinite (l[c]) ? (float) l[c] : 0.0f;
                        out.R[c][k] = std::isfinite (r[c]) ? (float) r[c] : 0.0f;
                    }
                }
            }
            if (progress != nullptr && (t & 4095) == 0) progress->store ((float) t / (float) total);
        }
        if (progress != nullptr) progress->store (1.0f);
        return true;
    }
}
