#pragma once

// Simple synthesised stand-ins for empty containers (three of each), so an action's timing can be heard before there are
// sounds for it. They are placeholders and sound like it; the window draws them hatched. Off unless "Stand-ins" is on.
// The tests use them too.

#include "ColosseumBank.h"

namespace col
{
    inline std::shared_ptr<const Sample> standin (int lane, int variant, double rate = 48000.0)
    {
        sk::Rng r; r.seed (mix (4711u + (std::uint32_t) lane, (std::uint32_t) variant));
        static const double secs[kLanes] = { 0.28, 0.20, 0.42, 1.6, 0.6, 1.3, 0.42, 0.45, 0.9, 0.5, 1.4, 0.8 };
        const int n = (int) (secs[lane] * rate * (1.0 + 0.12 * r.bip()));
        std::vector<float> a ((size_t) n);
        sk::Biquad f1, f2; double ph = 0.0, ph2 = 0.0, lfo = r.uni(); const double tune = std::pow (2.0, r.bip() * 0.125), T = (double) n / rate;
        for (int i = 0; i < n; ++i)
        {
            const double t = i / rate, u = (double) i / n, noise = r.bip();
            double y = 0.0;
            switch (lane)
            {
                case lCloth:                           // three rustles
                    if (i % 32 == 0) f1.bandpass (rate, 2600.0 * tune + 900.0 * std::sin (40.0 * t), 0.8);
                    y = f1.process (noise) * std::pow (std::abs (std::sin (sk::pi * (3.0 * u + 0.05))), 1.5) * (1.0 - u); break;
                case lFeet:                            // heel and sole
                    if (i == 0) { f1.lowpass (rate, 900.0 * tune); f2.bandpass (rate, 2500.0 * tune, 1.0); }
                    y = f1.process (noise) * std::exp (-t / 0.018) * 1.6 + f2.process (noise) * (t > 0.045 ? 0.5 * std::exp (-(t - 0.045) / 0.03) : 0.0); break;
                case lVoice: case lReact:              // a buzz through two formants
                {
                    const double hz = (lane == lVoice ? 150.0 : 120.0) * tune * (1.0 + 0.25 * std::sin (sk::pi * u)) * (lane == lReact ? 1.15 - 0.4 * u : 1.0);
                    ph += hz / rate; ph -= std::floor (ph);
                    if (i == 0) { f1.bandpass (rate, 650.0 * tune, 3.0); f2.bandpass (rate, 1500.0 * tune, 4.0); }
                    const double x = 2.0 * ph - 1.0 + 0.15 * noise;
                    y = (f1.process (x) + 0.7 * f2.process (x)) * std::min (1.0, t / 0.025) * std::pow (1.0 - u, 1.3); break;
                }
                case lCharge:                          // a rising hum
                    ph += (110.0 + 330.0 * u * u) * tune / rate; ph2 += (166.0 + 500.0 * u * u) * tune / rate;
                    if (i % 32 == 0) f1.bandpass (rate, 500.0 + 4000.0 * u * u, 2.0);
                    y = (0.5 * std::sin (2.0 * sk::pi * ph) + 0.3 * std::sin (2.0 * sk::pi * ph2) + 0.8 * f1.process (noise)) * std::pow (u, 1.4) * std::min (1.0, (1.0 - u) * T / 0.01); break;
                case lCast:
                    if (i % 32 == 0) f1.bandpass (rate, (900.0 + 3200.0 * std::exp (-t / 0.05)) * tune, 1.0);
                    ph += 320.0 * tune * std::exp (-t / 0.25) / rate;
                    y = (1.2 * f1.process (noise) + 0.5 * std::sin (2.0 * sk::pi * ph)) * std::min (1.0, t / 0.002) * std::exp (-t / 0.12); break;
                case lProj:                            // a steady burning flight
                    if (i % 32 == 0) f1.bandpass (rate, (900.0 + 250.0 * std::sin (2.0 * sk::pi * (9.0 * t + lfo))) * tune, 0.9);
                    ph += 180.0 * tune / rate;
                    y = (f1.process (noise) + 0.12 * std::sin (2.0 * sk::pi * ph)) * std::min (1.0, t / 0.02) * std::min (1.0, (T - t) / 0.03); break;
                case lWhoosh:
                {
                    const double c = std::exp (-std::pow ((u - 0.5) / 0.17, 2.0));
                    if (i % 16 == 0) f1.bandpass (rate, (350.0 + 1900.0 * c) * tune, 1.3);
                    y = f1.process (noise) * c; break;
                }
                case lImpact:
                    ph += (90.0 + 160.0 * std::exp (-t / 0.012)) * tune / rate;
                    if (i == 0) { f1.lowpass (rate, 5200.0); f2.bandpass (rate, 1350.0 * tune, 9.0); }
                    y = 0.9 * std::sin (2.0 * sk::pi * ph) * std::exp (-t / 0.07) + 1.2 * f1.process (noise) * std::exp (-t / 0.010) + 1.4 * f2.process (noise) * std::exp (-t / 0.06); break;
                case lSpell:
                    if (i % 32 == 0) f1.lowpass (rate, 400.0 + 6000.0 * std::exp (-t / 0.12));
                    ph += (70.0 + 200.0 * std::exp (-t / 0.03)) * tune / rate;
                    y = (1.3 * f1.process (noise) + 0.7 * std::sin (2.0 * sk::pi * ph)) * std::exp (-t / 0.20); break;
                case lTail:                            // small stones
                    if (i == 0) f1.bandpass (rate, 1800.0 * tune, 1.2);
                    y = f1.process (r.uni() < 0.004 * (1.0 - u) ? noise * 14.0 : noise * 0.10) * std::pow (1.0 - u, 2.0); break;
                default:                               // a small bell
                    ph += 880.0 * tune / rate; ph2 += 880.0 * 2.76 * tune / rate;
                    y = (std::sin (2.0 * sk::pi * ph) + 0.5 * std::sin (2.0 * sk::pi * ph2) * std::exp (-t / 0.1)) * std::min (1.0, t / 0.001) * std::exp (-t / 0.22); break;
            }
            a[(size_t) i] = (float) (y * std::min (1.0, (n - i) / (0.004 * rate)));
        }
        float pk = 1.0e-6f; for (float x : a) pk = std::max (pk, std::abs (x));
        for (float& x : a) x *= 0.8f / pk;
        return makeSample (a.data(), nullptr, n, rate);
    }

    inline std::array<std::vector<std::shared_ptr<const Sample>>, kLanes> allStandins()
    {
        // made once and shared by every instance
        static const auto all = [] { std::array<std::vector<std::shared_ptr<const Sample>>, kLanes> s; for (int l = 0; l < kLanes; ++l) for (int k = 0; k < 3; ++k) s[(size_t) l].push_back (standin (l, k)); return s; }();
        return all;
    }
}
