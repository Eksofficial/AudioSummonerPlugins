#pragma once

// Occlusion (plain C++, no JUCE): a wall between the source and some of the speakers, as Vane does it. The speakers behind the
// wall's arc go duller (a two-pole low-pass that falls to about 600 Hz at full strength) and up to 6 dB quieter, with Leak letting
// some of the plain sound through. The LFE is never touched. Opt-in: a plugin that uses it puts one `Wall` in its engine, calls
// `set()` when its parameters change, `control()` every few samples and `process()` on its eight output samples.
// Slots: L R C LFE Ls Rs Lsr Rsr (2 = stereo, 6 = 5.1, 8 = 7.1); angles in degrees, 0 = in front, positive to the right.
// Vane keeps its own copy of the same maths (VaneDsp.h); this one is for Vault and Prism.

#include <algorithm>
#include <cmath>

namespace sk::occ
{
    // the angle of a speaker slot from the front, clockwise, in degrees (as Vane)
    inline double slotAngle (int slot, int slots)
    {
        static const double deg[8] = { -30.0, 30.0, 0.0, 0.0, -110.0, 110.0, -150.0, 150.0 };
        double d = deg[slot];
        if (slots >= 8 && (slot == 4 || slot == 5)) d = slot == 4 ? -90.0 : 90.0;
        if (slots == 1) d = 0.0;
        return d;
    }

    // how much a wall at `sideDeg`, `widthDeg` wide, covers speaker `slot` (0..1; a raised-cosine bump; never the LFE)
    inline double coverOf (int slot, int slots, double sideDeg, double widthDeg)
    {
        if (slot >= slots || slot == 3) return 0.0;
        const double da = std::abs (std::fmod (slotAngle (slot, slots) - sideDeg + 540.0, 360.0) - 180.0);
        const double half = std::max (5.0, 0.5 * widthDeg);
        return da >= half * 1.15 ? 0.0 : (da <= half * 0.6 ? 1.0 : 0.5 + 0.5 * std::cos (3.141592653589793 * (da - half * 0.6) / (half * 0.55)));
    }

    struct Wall
    {
        void prepare (double sampleRate) { sr = sampleRate; reset(); }
        void reset()
        {
            for (int k = 0; k < 8; ++k) { s[k] = 0.0; lp[k] = lp2[k] = 0.0; a[k] = 1.0; w[k] = 0.0; }
            now = 0.0;
        }
        // amount 0..1, side and width in degrees, leak 0..1
        void set (double amount, double sideDeg, double widthDeg, double leak01)
        {
            amt = std::clamp (amount, 0.0, 1.0); side = sideDeg; width = widthDeg; leak = std::clamp (leak01, 0.0, 1.0);
        }
        bool active() const { return amt > 0.0 || now > 0.0005; }
        // every `stepSamples` samples: each speaker's cover by the wall's arc (a raised-cosine bump), smoothed over about 30 ms
        void control (int slots, int stepSamples)
        {
            const double step = (double) stepSamples / sr;
            const double sm = 1.0 - std::exp (-step / 0.03);
            double mx = 0.0;
            for (int k = 0; k < 8; ++k)
            {
                const double c = amt > 0.0 ? coverOf (k, slots, side, width) : 0.0;
                w[k] = c;
                s[k] += (amt * c - s[k]) * sm; mx = std::max (mx, s[k]);
                const double fc = 20000.0 * std::pow (2.0, -5.0 * s[k]);
                a[k] = 1.0 - std::exp (-6.283185307179586 * std::min (fc, 0.45 * sr) / sr);
            }
            now = mx;
        }
        void process (double* o, int slots)
        {
            if (now <= 0.0005) return;
            for (int k = 0; k < slots; ++k)
            {
                if (! std::isfinite (o[k])) o[k] = 0.0;                                   // a bad sample would stay in the filters
                const double x = o[k];
                if (k == 3 || s[k] < 0.0005) { lp[k] = lp2[k] = x; continue; }
                const double e = s[k], m = std::min (1.0, e * 8.0);
                lp[k] += (x - lp[k]) * a[k]; lp2[k] += (lp[k] - lp2[k]) * a[k];
                const double blocked = (lp2[k] * (1.0 - leak) + x * leak) * (1.0 - 0.5 * e * (1.0 - leak));
                o[k] = x * (1.0 - m) + blocked * m;
            }
        }
        double cover (int k) const { return w[k]; }     // for a window: how much the wall covers speaker k (0..1)
        double strength (int k) const { return s[k]; }
        double cutoffHz() const { return 20000.0 * std::pow (2.0, -5.0 * amt); }

        double sr = 48000.0, amt = 0.0, side = 90.0, width = 140.0, leak = 0.15, now = 0.0;
        double s[8] {}, lp[8] {}, lp2[8] {}, a[8] {}, w[8] {};
    };
}
