#pragma once
// One Distance for every console (opt-in, Traits kGameDistance = <param index>): 0 to 100 is 1 m to 32 m from the listener, heard the way a
// game's distance and occlusion are: quieter, duller, and more of the place around it.
//   metres  = 2^(5 u)                 (u = Distance / 100; 20 = 2 m, 40 = 4 m, 60 = 8 m, 80 = 16 m, 100 = 32 m)
//   level   = -2.5 dB for each doubling (0 to -12.5 dB: the room keeps a far sound from vanishing)
//   air     = a 12 dB / octave low-pass from 20 kHz down to 3 kHz at 32 m
//   place   = a small room and a soft echo (80 to 140 ms) that rise with the distance (none at 0, about -9 dB under the sound at 100)
// Applied to every output channel after the engine (the LFE is only turned down). Distance 0 is the sound untouched (bit for bit). It moves
// slowly (a 0.4 s glide), so a game value that jumps does not jump the sound; the first sample after prepare() or reset() starts at the value it is given.
#include <algorithm>
#include <cmath>
#include <vector>

namespace sk::dist
{
    inline double metres (double u) { return std::pow (2.0, 5.0 * u); }
    inline double gainDb (double u) { return -2.5 * 5.0 * u; }
    inline double airHz (double u) { return 20000.0 * std::pow (2.0, -2.737 * u); }
    inline double placeLevel (double u) { return 0.36 * u; }                     // the room and echo against the direct sound

    class Stage
    {
    public:
        static constexpr int kCh = 8;
        void prepare (double sampleRate)
        {
            sr = sampleRate; smooth = 1.0 - std::exp (-1.0 / (0.4 * sr)); holdRel = 1.0 - std::exp (-1.0 / (0.08 * sr));
            static const double combMs[4] = { 29.7, 37.1, 41.1, 43.7 }, apMs[2] = { 5.0, 1.7 }, decMs[kCh] = { 0.0, 3.1, 4.7, 0.0, 6.3, 7.9, 9.4, 11.1 };
            for (int i = 0; i < 4; ++i) comb[i].init ((int) (combMs[i] * 0.001 * sr));
            for (int i = 0; i < 2; ++i) ap[i].init ((int) (apMs[i] * 0.001 * sr));
            for (int k = 0; k < kCh; ++k) dec[k].init (std::max (1, (int) (decMs[k] * 0.001 * sr)));
            echo.assign ((size_t) (0.3 * sr) + 4, 0.0);
            reset();
        }
        void reset()
        {
            u = 0.0; fresh = true; for (auto& s : lp) s = 0.0; for (auto& s : lp2) s = 0.0;
            clearPlace();
        }
        void clearPlace()
        {
            for (auto& c : comb) c.clear(); for (auto& a : ap) a.clear(); for (auto& d : dec) d.clear();
            std::fill (echo.begin(), echo.end(), 0.0); ePos = 0; eLp = 0.0; rLp = 0.0; hold = 1.0;
        }
        // once per sample; target 0..1; x: kCh samples, changed in place. ceiling (linear, 0 = none): the sound comes in under it and is only turned down
        // here, but the room is added on top and could pass it: the room (never the direct sound) is then held back, at once, and comes back in 80 ms.
        void process (double* x, double target, double ceiling = 0.0)
        {
            for (int k = 0; k < kCh; ++k) if (! std::isfinite (x[k])) x[k] = 0.0;       // a bad sample would stay in the room for good
            if (fresh) { fresh = false; u = target; }                                  // a bounce does not start close to the listener and move away
            if (u <= 1.0e-6 && target <= 0.0)                                          // off: ready to start, with an empty room (it used to play its last sound when Distance came back)
            {
                if (u > 0.0) clearPlace();
                u = 0.0; for (int k = 0; k < kCh; ++k) lp[k] = lp2[k] = x[k]; return;
            }
            u += (target - u) * smooth;
            const double g = std::exp (0.11512925464970229 * gainDb (u)), fc = airHz (u);
            const double c = fc >= 0.45 * sr ? 1.0 : 1.0 - std::exp (-6.283185307179586 * fc / sr);
            const double b = u >= 0.05 ? 1.0 : u / 0.05;                       // the filter fades in over the first metres, so leaving 0 is seamless
            double sum = 0.0;
            for (int k = 0; k < kCh; ++k)
            {
                if (k != 3) sum += x[k];
                lp[k] += (x[k] - lp[k]) * c; lp2[k] += (lp[k] - lp2[k]) * c;
                x[k] = (x[k] + (lp2[k] - x[k]) * b) * g;
            }
            // the place: a small room (four combs, two all-passes) and an echo, from the sum, darker the farther, spread over the speakers
            const double in = sum * 0.25;
            const double damp = 0.35 + 0.4 * u;
            double r = 0.0;
            for (auto& cb : comb) r += cb.run (in, 0.80, damp);
            for (auto& a : ap) r = a.run (r, 0.6);
            rLp += (r - rLp) * c;
            const int eLen = std::min ((int) echo.size() - 1, (int) ((0.08 + 0.06 * u) * sr));
            const double e = echo[(size_t) ((ePos - eLen + (int) echo.size()) % (int) echo.size())];
            eLp += (e - eLp) * c;
            echo[(size_t) ePos] = in + 0.28 * eLp; ePos = (ePos + 1) % (int) echo.size();
            const double w = placeLevel (u) * g, wet = (0.75 * rLp + 0.5 * eLp) * w;
            double room[kCh] = {}, fit = 1.0;
            for (int k = 0; k < kCh; ++k) if (k != 3) room[k] = dec[k].run (k % 2 == 0 ? wet : -wet * 0.9 + 0.1 * wet, 0.5);   // decorrelated per speaker
            if (ceiling > 0.0)
                for (int k = 0; k < kCh; ++k)
                    if (k != 3 && std::abs (x[k] + room[k]) > ceiling && room[k] != 0.0)
                        fit = std::min (fit, std::max (0.0, ceiling - (room[k] > 0.0 ? x[k] : -x[k])) / std::abs (room[k]));
            if (hold < 1.0) { hold += (1.0 - hold) * holdRel; if (hold > 0.99999) hold = 1.0; }
            hold = std::min (hold, fit);
            for (int k = 0; k < kCh; ++k) if (k != 3) x[k] += room[k] * hold;
        }
        double current() const { return u; }
    private:
        struct Comb
        {
            std::vector<double> b; int p = 0; double s = 0.0;
            void init (int n) { b.assign ((size_t) std::max (2, n), 0.0); p = 0; s = 0.0; }
            void clear() { std::fill (b.begin(), b.end(), 0.0); s = 0.0; }
            double run (double x, double fb, double damp) { const double y = b[(size_t) p]; s = y + (s - y) * damp; b[(size_t) p] = x + s * fb; p = (p + 1) % (int) b.size(); return y; }
        };
        struct Ap
        {
            std::vector<double> b; int p = 0;
            void init (int n) { b.assign ((size_t) std::max (1, n), 0.0); p = 0; }
            void clear() { std::fill (b.begin(), b.end(), 0.0); }
            double run (double x, double g) { const double d = b[(size_t) p], y = d - g * x; b[(size_t) p] = x + g * y; p = (p + 1) % (int) b.size(); return y; }
        };
        double sr = 48000.0, smooth = 0.0001, u = 0.0, lp[kCh] = {}, lp2[kCh] = {}, eLp = 0.0, rLp = 0.0, hold = 1.0, holdRel = 0.001;
        Comb comb[4]; Ap ap[2]; Ap dec[kCh];
        std::vector<double> echo; int ePos = 0; bool fresh = true;
    };
}
