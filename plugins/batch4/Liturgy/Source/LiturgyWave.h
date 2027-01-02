#pragma once

// Liturgy 1.22: the wavetable voice (plain C++). Your voice is rebuilt from single-cycle waves at the tuned note: every few ms the
// shape of your vowel is read from your own harmonics (a window centred on the moment being played, inside the look-ahead the engine
// already has, so no added latency), laid over the chosen table's harmonics, and turned into one cycle with an inverse FFT. Between
// voiced stretches your own consonants pass through, so the words stay.

#include "SkDsp.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace ltg
{
    constexpr int kWaveTables = 6;

    class WaveVoice
    {
    public:
        static constexpr int kTab = 2048;

        void prepare (double sampleRate, int hopSamples)
        {
            sr = sampleRate;
            hop = std::max (1, hopSamples);
            n = sk::nextPow2 ((int) (sr * 0.018));       // 1024 at 44.1 / 48 kHz, 2048 at 88.2 / 96
            win.assign ((size_t) n, 0.0);
            for (int i = 0; i < n; ++i) win[(size_t) i] = 0.5 - 0.5 * std::cos (sk::twoPi * i / n);
            re.assign ((size_t) std::max (n, (int) kTab), 0.0);
            im.assign (re.size(), 0.0);
            mag.assign ((size_t) (n / 2 + 1), 0.0);
            env.assign ((size_t) (n / 2 + 2), 0.0);
            for (auto& t : tab) t.assign ((size_t) kTab + 1, 0.0f);
            aV = 1.0 - sk::timeCoef (0.004, sr);
            reset();
        }

        void reset()
        {
            for (auto& t : tab) std::fill (t.begin(), t.end(), 0.0f);
            hist = {}; cur = 0; ph = fmPh = 0.0; vm = 0.0; fade = 1.0; fadeStep = 1.0 / hop;
            inc = tgtInc = 0.0; want = 0.0;
        }

        // every pitch hop: what the detector found now (it is about 16 ms ahead of the sound being played)
        struct Pitch { double f0 = 0.0, tuned = 0.0; bool voiced = false; };

        // `x` is the input ring (mask = size - 1), `centre` the sample being played half a hop from now
        void analyse (const Pitch& now, const std::vector<float>& x, int mask, long long centre,
                      int table, double position, double form, double vibRatio)
        {
            for (int i = 0; i + 1 < kHist; ++i) hist[(size_t) i] = hist[(size_t) (i + 1)];
            hist[kHist - 1] = now;
            const Pitch p = hist[0];
            if (! p.voiced || p.f0 < 40.0 || p.tuned < 20.0) { want = 0.0; return; }
            want = 1.0;

            const long long start = centre - n / 2;
            double e = 0.0, w2 = 0.0;
            for (int i = 0; i < n; ++i)
            {
                const double s = x[(size_t) ((start + i) & mask)] * win[(size_t) i];
                re[(size_t) i] = s; im[(size_t) i] = 0.0;
                e += s * s; w2 += win[(size_t) i] * win[(size_t) i];
            }
            const double rms = std::sqrt (e / w2);
            fft (n, -1.0);
            const int half = n / 2;
            for (int b = 0; b <= half; ++b) mag[(size_t) b] = std::sqrt (re[(size_t) b] * re[(size_t) b] + im[(size_t) b] * im[(size_t) b]);

            // the envelope: the peak at each of your own harmonics, joined by straight lines in level (dB)
            const double binF0 = p.f0 * n / sr;
            int lastB = 0; double lastV = -1.0;
            for (int h = 1; h * binF0 < half - 1; ++h)
            {
                const int lo = std::max (1, (int) (h * binF0 - 0.4 * binF0)), hi = std::min (half, (int) std::ceil (h * binF0 + 0.4 * binF0));
                int bb = lo; double v = 0.0;
                for (int b = lo; b <= hi; ++b) if (mag[(size_t) b] > v) { v = mag[(size_t) b]; bb = b; }
                const double lv = std::log (v + 1.0e-9);
                if (lastV < 0.0) { for (int b = 0; b <= bb; ++b) env[(size_t) b] = lv; lastV = 1.0; }
                else if (bb > lastB) { const double a = env[(size_t) lastB]; for (int b = lastB + 1; b <= bb; ++b) env[(size_t) b] = a + (lv - a) * (b - lastB) / (double) (bb - lastB); }
                lastB = std::max (lastB, bb);
            }
            for (int b = lastB + 1; b <= half + 1; ++b) env[(size_t) b] = env[(size_t) lastB];

            // one cycle of the new note
            const double f = sk::clampd (p.tuned * vibRatio, 30.0, sr * 0.2);
            tgtInc = f / sr;
            const int top = std::min (kTab / 2 - 1, (int) (sr * 0.45 / f));
            std::fill (re.begin(), re.begin() + kTab, 0.0);
            std::fill (im.begin(), im.begin() + kTab, 0.0);
            double power = 0.0;
            for (int h = 1; h <= top; ++h)
            {
                const double bin = h * f / form * n / sr;
                if (bin >= half) break;
                const int b = (int) bin; const double fr = bin - b;
                double a = std::exp (env[(size_t) b] + (env[(size_t) (b + 1)] - env[(size_t) b]) * fr);
                double phase = 0.0;
                a *= weight (table, h, position, phase);
                // a sine at harmonic h: half its amplitude in bin h and in the mirrored bin
                re[(size_t) h] = 0.5 * a * std::sin (phase);  im[(size_t) h] = -0.5 * a * std::cos (phase);
                re[(size_t) (kTab - h)] = re[(size_t) h];     im[(size_t) (kTab - h)] = -im[(size_t) h];
                power += 0.5 * a * a;
            }
            fft (kTab, 1.0);
            const double g = power > 1.0e-20 ? rms / std::sqrt (power) : 0.0;
            cur ^= 1;
            for (int i = 0; i < kTab; ++i) tab[(size_t) cur][(size_t) i] = (float) (re[(size_t) i] * g);
            tab[(size_t) cur][kTab] = tab[(size_t) cur][0];
            fade = 0.0;
        }

        // one sample; `own` is your voice at the same moment (what is heard between voiced stretches)
        inline double process (double own, double fm)
        {
            vm += (want - vm) * aV;
            if (inc <= 0.0) inc = tgtInc;
            inc += (tgtInc - inc) * 0.01;
            ph += inc; if (ph >= 1.0) ph -= 1.0;
            double q = ph;
            if (fm > 0.0)
            {
                fmPh += inc * 1.414; if (fmPh >= 1.0) fmPh -= 1.0;
                q += fm * 0.12 * std::sin (sk::twoPi * fmPh);
                q -= std::floor (q);
            }
            fade = std::min (1.0, fade + fadeStep);
            const double at = q * kTab;
            const int i = std::min (kTab - 1, (int) at);
            const double fr = at - i;
            const auto read = [&] (const std::vector<float>& t) { return t[(size_t) i] + (t[(size_t) (i + 1)] - t[(size_t) i]) * fr; };
            const double y = read (tab[(size_t) (cur ^ 1)]) * (1.0 - fade) + read (tab[(size_t) cur]) * fade;
            return own + (y - own) * vm;
        }

        // the table's weight and phase for harmonic h (1 = the note itself), at Position 0..1
        static double weight (int table, int h, double pos, double& phase)
        {
            phase = 0.0;
            switch (table)
            {
                case 1:   // Square: the even harmonics leave
                    return (h & 1) ? 1.3 : 1.0 - 0.97 * pos;
                case 2:   // Pulse: the width narrows from a square to a thin spike
                {
                    const double d = 0.5 - 0.44 * pos;
                    return 0.06 + std::abs (std::sin (sk::pi * h * d));
                }
                case 3:   // Glass: one sharp peak that climbs the harmonics
                {
                    const double o = std::log2 (h / std::pow (2.0, 1.0 + 4.0 * pos));
                    return 0.15 + 4.0 * std::exp (-o * o * 5.0);
                }
                case 4:   // Organ: drawbars, the upper ones opening
                {
                    phase = sk::pi * h * (h - 1) / 16.0;
                    const bool bar = h == 1 || h == 2 || h == 3 || h == 4 || h == 6 || h == 8 || h == 10 || h == 12 || h == 16;
                    return bar ? 0.4 + 2.0 * (h <= 3 ? 1.0 - pos : pos) : 0.02;
                }
                case 5:   // Bell: a few odd partners ring, the rest almost gone
                {
                    phase = sk::pi * h * (h - 1) / 9.0;
                    const bool ring = h == 1 || h == 3 || h == 7 || h == 11 || h == 17 || h == 23 || h == 31 || h == 43;
                    return ring ? 1.0 + 3.0 * pos * std::min (1.0, h / 17.0) : 0.04;
                }
                default:  // Buzz: every harmonic; Position smears the pulse into a hollow hum
                    phase = pos * sk::pi * h * (h - 1) / 23.0;
                    return 1.0;
            }
        }

    private:
        static constexpr int kHist = 4;   // three hops of delay: the detector hears ahead of the sound being played

        void fft (int size, double sign)
        {
            for (int i = 1, j = 0; i < size; ++i)
            {
                int bit = size >> 1;
                for (; j & bit; bit >>= 1) j ^= bit;
                j ^= bit;
                if (i < j) { std::swap (re[(size_t) i], re[(size_t) j]); std::swap (im[(size_t) i], im[(size_t) j]); }
            }
            for (int len = 2; len <= size; len <<= 1)
            {
                const double ang = sign * sk::twoPi / len, wr = std::cos (ang), wi = std::sin (ang);
                for (int i = 0; i < size; i += len)
                {
                    double cr = 1.0, ci = 0.0;
                    for (int j = 0; j < len / 2; ++j)
                    {
                        const size_t a = (size_t) (i + j), b = (size_t) (i + j + len / 2);
                        const double vr = re[b] * cr - im[b] * ci, vi = re[b] * ci + im[b] * cr;
                        re[b] = re[a] - vr; im[b] = im[a] - vi;
                        re[a] += vr; im[a] += vi;
                        const double t = cr * wr - ci * wi; ci = cr * wi + ci * wr; cr = t;
                    }
                }
            }
        }

        double sr = 48000.0, aV = 0.005, vm = 0.0, want = 0.0, ph = 0.0, fmPh = 0.0, inc = 0.0, tgtInc = 0.0, fade = 1.0, fadeStep = 0.004;
        int n = 1024, hop = 256, cur = 0;
        std::vector<double> win, re, im, mag, env;
        std::array<std::vector<float>, 2> tab;
        std::array<Pitch, kHist> hist {};
    };
}
