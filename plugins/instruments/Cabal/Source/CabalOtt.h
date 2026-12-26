#pragma once
// Cabal: OTT, the one knob (global g_weight, labelled OTT): three-band upward and downward compression on the whole sound, after the big
// stage and before Main, the clipper and the limiter. The split, the detectors, the gain computer and the level match are Crema's own
// (plugins/cantrips/Crema/Source/CremaBands.h: a change there changes this). Plain C++, no allocation, no look-ahead, no JUCE.
//
// The knob is Crema's Pull: (1 - pull) x the clean bands + pull x the squeezed bands, level matched. Up to 25 % the squeeze itself is fixed
// (the first set below); from there it gets harder, to the second set at 100 %: both ratios at Crema's most (4:1 up, 20:1 down), the up
// and down lines 4 to 6 dB apart, a lower floor and quicker timing, so quiet parts come up and loud parts go down by a lot.
// One gain per band for every channel (linked, the LFE with them; in surround the detectors hear all the speakers together). At 0 the stage is not there at all (bit-identical); leaving 0 and
// coming back to it are 20 ms crossfades, because the crossovers alone turn the phase.
#include "../../../cantrips/Crema/Source/CremaBands.h"
#include <algorithm>
#include <cmath>

namespace cnc
{
    struct Ott
    {
        // the fixed settings (Crema's terms). The lines are dBFS in the band's detector, before Main
        static constexpr double kXLo = 110, kXHi = 2500, kUp = 0.6, kDown = 0.6, kAtkMs = 5, kRelMs = 130, kFloor = -60;
        static constexpr double kUpLine[3] = { -38, -40, -44 }, kDownLine[3] = { -10, -14, -20 };
        static constexpr double kFull = 1.0, kFullAtkMs = 1.5, kFullRelMs = 60, kFullFloor = -72, kFrom = 0.25, kFullLiftDb = 4.5;      // at 100 %
        static constexpr double kFullUpLine[3] = { -30, -34, -38 }, kFullDownLine[3] = { -26, -30, -34 };
        // the level match: quicker than Crema's (400 and 300 ms), as most sounds here are hits, and it starts where the factory sounds sit
        static constexpr double kMatchPow = 0.2, kMatchGlide = 0.15, kMatchStartDb = 1.5;

        void prepare (double rate)
        {
            sr = rate; bal.prepare (sr); matcher.prepare (sr);
            shape (0.0);
            matcher.powC = std::exp (-1.0 / (kMatchPow * sr)); matcher.glideC = std::exp (-1.0 / (kMatchGlide * sr));
            const double x2 = std::min (kXHi, sr * 0.45);
            for (auto& c : ch) crm::setSplit (c, sr, kXLo, x2);
            glide = std::exp (-1.0 / (0.02 * sr)); step = 1.0 / (0.02 * sr);
            reset();
        }
        void reset() { clear(); first = true; }

        // whether process() has anything to do for this amount (0..1). Ask it every block: a block at 0 is what makes the next turn up a crossfade
        bool active (float amount) { if (amount > 0 || in > 0) return true; first = false; return false; }

        // ch: nch channels of n samples, in place
        void process (float* const out[8], int nch, float amount, int n)
        {
            if (first) { p = amount; in = amount > 0 ? 1.0 : 0.0; first = false; }
            if (! active (amount)) return;
            nch = std::min (nch, 8);
            if (const double t = std::clamp ((p - kFrom) / (1.0 - kFrom), 0.0, 1.0); t != shaped) shape (t);
            for (int i = 0; i < n; ++i)
            {
                p = amount + (p - amount) * glide;
                in = amount > 0 ? std::min (1.0, in + step) : std::max (0.0, in - step);
                double b[8][3], peak[3] = {};
                for (int c = 0; c < nch; ++c) crm::split (ch[c], out[c][i], b[c]);
                // what the detectors hear: in stereo the louder side (Crema's link); in surround the length of the whole set of speakers,
                // so that a sound keeps its level wherever it is panned (the LFE is not a place in the room: it counts by itself)
                for (int k = 0; k < 3; ++k)
                {
                    if (nch <= 2) { for (int c = 0; c < nch; ++c) peak[k] = std::max (peak[k], std::abs (b[c][k])); continue; }
                    for (int c = 0; c < nch; ++c) if (c != kLfe) peak[k] += b[c][k] * b[c][k];
                    peak[k] = std::sqrt (peak[k]); if (nch > kLfe) peak[k] = std::max (peak[k], std::abs (b[kLfe][k]));
                }
                double g[3]; for (int k = 0; k < 3; ++k) g[k] = crm::bandGain (det[k], peak[k], bal, law[k], lv[k]);
                double clean[8], wet[8], pc = 0, pw = 0;
                for (int c = 0; c < nch; ++c)
                {
                    clean[c] = b[c][0] + b[c][1] + b[c][2]; wet[c] = b[c][0] * g[0] + b[c][1] * g[1] + b[c][2] * g[2];
                    pc += clean[c] * clean[c]; pw += wet[c] * wet[c];
                }
                matcher.step (0.5 * pc, 0.5 * pw, true);
                for (int c = 0; c < nch; ++c)
                {
                    double w = wet[c] * matcher.lin;
                    if (shaped > 0)      // above 25 %: make up what the squeeze takes, and round off what gets through before the attack (a hit after silence)
                    {
                        w *= lift;
                        if (const double a = std::abs (w); a > 1.0) w = std::copysign (1.0 + 0.6 * std::tanh ((a - 1.0) / 0.6), w);
                    }
                    const double y = (1.0 - p) * clean[c] + p * w;
                    out[c][i] = (float) (out[c][i] + in * (y - out[c][i]));
                }
            }
            if (in <= 0) { clear(); return; }      // gone: the next turn of the knob starts clean
            for (auto& c : ch) crm::flushTiny (c);
            for (auto& d : det) if (d.pk < 1.0e-20) d.pk = 0.0;
            matcher.flushTiny();
        }

    private:
        static constexpr int kLfe = 3;
        // t: 0 is the squeeze up to 25 %, 1 the one at 100 %
        void shape (double t)
        {
            static constexpr double scale[3] = { 1.5, 1.0, 0.6 };      // Crema's: the low band slower, the high band faster
            const auto mix = [t] (double a, double b) { return a + (b - a) * t; };
            const double up = mix (kUp, kFull), down = mix (kDown, kFull), atk = mix (kAtkMs, kFullAtkMs), rel = mix (kRelMs, kFullRelMs);
            for (int b = 0; b < 3; ++b)
                law[b] = { mix (kUpLine[b], kFullUpLine[b]), mix (kDownLine[b], kFullDownLine[b]), 1.0 - 1.0 / std::pow (4.0, up), 1.0 - 1.0 / std::pow (20.0, down),
                           std::exp (-1.0 / (atk * scale[b] * 0.001 * sr)), std::exp (-1.0 / (rel * scale[b] * 0.001 * sr)), mix (kFloor, kFullFloor) };
            shaped = t; lift = std::pow (10.0, kFullLiftDb * t / 20.0);
        }
        double shaped = -1, lift = 1;
        void clear() { for (auto& c : ch) crm::reset (c); for (auto& d : det) d = {}; for (auto& l : lv) l = -120; matcher.reset (kMatchStartDb); in = 0; p = 0; }
        double sr = 48000, p = 0, in = 0, glide = 0, step = 0;
        crm::Ballistics bal; crm::LevelMatch matcher; crm::Chan ch[8]; crm::Det det[3]; crm::Law law[3] {}; double lv[3] {};
        bool first = true;
    };
}
