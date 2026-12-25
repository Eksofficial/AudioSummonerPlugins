#pragma once
// The room behind the row, and the saturation in front of it (plain C++).
#include "PalisadeStake.h"
#include <vector>

namespace pal
{
    class Yard
    {
    public:
        struct Out { double l = 0, r = 0, back[4] {}; };
        void prepare (double rate) { sr = rate; for (int i = 0; i < 8; ++i) { line[(size_t) i].assign ((size_t) std::max (8.0, kMs[i] * 0.001 * sr), 0.0f); } early.assign ((size_t) (0.05 * sr) + 1, 0.0f); setTime (secs); reset(); }
        void reset() { for (auto& l : line) std::fill (l.begin(), l.end(), 0.0f); std::fill (early.begin(), early.end(), 0.0f); for (auto& a : at) a = 0; for (auto& x : lp) x = 0; e = 0; level = 0; }
        void setTime (double s) { secs = s; for (int i = 0; i < 8; ++i) keep[i] = std::pow (0.001, (double) line[(size_t) i].size() / (std::max (0.05, s) * sr)); damp = 1.0 - std::exp (-kTau * 4200.0 / sr); slow = std::exp (-1.0 / (0.05 * sr)); }
        double loud() const { return level; }
        Out process (double x)
        {
            Out o; const size_t n = early.size(); early[e] = (float) x; double el = 0, er = 0; static constexpr double kTap[6] = { 5.6, 9.0, 12.6, 17.1, 22.1, 28.6 };
            for (int i = 0; i < 6; ++i) { const double v = early[(e + n - (size_t) (kTap[i] * 0.001 * sr)) % n] * (0.34 - 0.04 * i); (i & 1 ? er : el) += v; } e = (e + 1) % n;
            double v[8], sum = 0; for (int i = 0; i < 8; ++i) { const double q = line[(size_t) i][at[i]]; lp[i] += (q - lp[i]) * damp; v[i] = lp[i]; sum += v[i]; }
            for (int i = 0; i < 8; ++i) { double in = ((i & 1 ? er : el) * 0.5 + v[i] - sum * 0.25) * keep[i]; if (std::abs (in) < 1.0e-12) in = 0; line[(size_t) i][at[i]] = (float) in; at[i] = (at[i] + 1) % line[(size_t) i].size(); }
            o.l = el * 0.5 + 0.5 * (v[0] + v[2] + v[4] + v[6]); o.r = er * 0.5 + 0.5 * (v[1] + v[3] + v[5] + v[7]); o.back[0] = 0.7 * (v[0] - v[4]) + 0.3 * er; o.back[1] = 0.7 * (v[1] - v[5]) + 0.3 * el; o.back[2] = 0.7 * (v[2] - v[6]); o.back[3] = 0.7 * (v[3] - v[7]);
            const double a = std::abs (o.l) + std::abs (o.r); level = std::max (a, level * slow); return o;
        }
    private:
        static constexpr double kMs[8] = { 23.4, 27.6, 32.5, 37.5, 42.8, 47.9, 52.9, 58.4 };
        std::array<std::vector<float>, 8> line; std::vector<float> early; size_t at[8] {}, e = 0; double lp[8] {}, keep[8] {}, sr = 48000, damp = 0.4, secs = 0.8, slow = 0.999, level = 0;
    };

    struct Drive      // a tanh worked out between the samples, so that it does not fold back
    {
        double last = 0; static double area (double x) { const double a = std::abs (x); return a + std::log1p (std::exp (-2.0 * a)) - 0.69314718055994531; }
        double process (double x, double g) { const double u = x * g, d = u - last, y = std::abs (d) > 1.0e-4 ? (area (u) - area (last)) / d : std::tanh (0.5 * (u + last)); last = u; return y; }
    };
}
