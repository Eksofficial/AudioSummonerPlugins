#pragma once
// 2.16.0: the gate rattling in its frame (Inside Walls), modelled rather than sampled: a heavy plank door and its iron
// bar are two sets of resonances, struck by the same run of bounces that come faster and weaker as the door settles.
#include <algorithm>
#include <cmath>
#include <vector>

namespace sgc
{
    inline void makeDoorRattle (std::vector<float>& out, double sr, unsigned int seed)
    {
        unsigned int s = seed * 2654435761u + 1u;
        auto uni = [&s] { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (double) s / 4294967296.0; };
        const int n = (int) (1.3 * sr);
        std::vector<double> wood ((size_t) n, 0.0), iron ((size_t) n, 0.0), y ((size_t) n, 0.0);
        const double twoPi = 6.283185307179586;

        auto pulse = [sr, n, twoPi] (std::vector<double>& x, double t, double ms, double amp)
        {
            const int at = (int) (t * sr), len = std::max (2, (int) (ms * 0.001 * sr));
            for (int i = 0; i < len && at + i < n; ++i) x[(size_t) (at + i)] += amp * (0.5 - 0.5 * std::cos (twoPi * i / len)) / len;
        };
        // the blow, then the bounces
        double t = 0.004, gap = 0.085 + 0.03 * uni(), amp = 1.0;
        for (int k = 0; k < 9 && t < 0.9; ++k)
        {
            const double a = amp * (k == 0 ? 1.5 : 0.6 + 0.7 * uni());
            pulse (wood, t, 1.2 + 0.8 * uni(), a);
            pulse (iron, t + 0.003 + 0.009 * uni(), 0.25, a * (0.25 + 0.3 * uni()));   // the bar jumps in its keepers just after
            const int at = (int) (t * sr);                                             // the grit between wood and stone
            double last = 0.0;
            for (int i = 0; i < (int) (0.006 * sr) && at + i < n; ++i)
            {
                const double w = 2.0 * uni() - 1.0;
                y[(size_t) (at + i)] += 0.012 * a * (w - last) * std::exp (-i / (0.0015 * sr));
                last = w;
            }
            t += gap * (0.7 + 0.6 * uni());
            gap *= 0.82; amp *= 0.78;
        }

        auto ring = [&] (const std::vector<double>& x, double f, double t60, double g)
        {
            f *= 0.97 + 0.06 * uni();
            const double r = std::exp (-6.908 / (t60 * sr)), w = twoPi * f / sr, a1 = 2.0 * r * std::cos (w), a2 = -r * r, in = g * std::sin (w);
            double y1 = 0.0, y2 = 0.0;
            for (int i = 0; i < n; ++i)
            {
                const double v = a1 * y1 + a2 * y2 + in * x[(size_t) i];
                y[(size_t) i] += v; y2 = y1; y1 = v;
            }
        };
        const double wf[] = { 68, 112, 157, 224, 303, 421, 566, 811, 1190 }, wd[] = { 0.22, 0.18, 0.15, 0.11, 0.09, 0.07, 0.055, 0.04, 0.03 },
                     wg[] = { 0.7, 1.0, 0.9, 0.8, 0.75, 0.6, 0.5, 0.35, 0.3 };
        for (int k = 0; k < 9; ++k) ring (wood, wf[k], wd[k], wg[k]);
        const double mf[] = { 930, 1720, 2390, 3310, 4650 }, md[] = { 0.09, 0.07, 0.06, 0.045, 0.03 }, mg[] = { 0.3, 0.4, 0.35, 0.25, 0.15 };
        for (int k = 0; k < 5; ++k) ring (iron, mf[k], md[k], mg[k]);

        double pk = 1.0e-9;
        for (auto v : y) pk = std::max (pk, std::abs (v));
        out.resize ((size_t) n);
        const int fade = (int) (0.05 * sr);
        for (int i = 0; i < n; ++i) out[(size_t) i] = (float) (y[(size_t) i] / pk * std::min (1.0, (double) (n - i) / fade));
    }
}
