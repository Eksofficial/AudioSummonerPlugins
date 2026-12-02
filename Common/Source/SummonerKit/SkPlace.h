#pragma once

// Placing a source in the room (plain C++, no JUCE): pairwise constant-power panning between the neighbouring speakers of a ring, for the layouts
// the kit uses (2 = L R, 6 = 5.1, 8 = 7.1; the slots are L R C LFE Ls Rs Lsr Rsr). The angle is in degrees, 0 = in front, positive to the right;
// distance 0 is the middle of the room (the sound spreads over every speaker), 1 is on the ring. The LFE never gets a source.
// Used by the page-2 "room" panels of Prism, Temper, Chantry, Nimbus.

#include <algorithm>
#include <cmath>

namespace sk
{
    struct Place
    {
        struct Spk { double ang; int slot; };

        // the speakers of a layout, sorted by angle from -180 to 180; returns how many
        static int ring (int slots, Spk* out)
        {
            if (slots >= 8) { const Spk s[7] = { { -150, 6 }, { -90, 4 }, { -30, 0 }, { 0, 2 }, { 30, 1 }, { 90, 5 }, { 150, 7 } }; std::copy (s, s + 7, out); return 7; }
            if (slots >= 6) { const Spk s[5] = { { -110, 4 }, { -30, 0 }, { 0, 2 }, { 30, 1 }, { 110, 5 } }; std::copy (s, s + 5, out); return 5; }
            const Spk s[2] = { { -30, 0 }, { 30, 1 } }; std::copy (s, s + 2, out); return 2;
        }
        static double wrap (double a) { a = std::fmod (a + 180.0, 360.0); if (a < 0) a += 360.0; return a - 180.0; }

        // gains for the 8 slots (zeroed first); the total power is 1
        static void gains (int slots, double angleDeg, double distance, double* g)
        {
            for (int i = 0; i < 8; ++i) g[i] = 0.0;
            Spk r[8]; const int n = ring (slots, r);
            const double a = wrap (angleDeg);
            if (n == 2)
            {
                const double p = std::clamp (std::sin (a * 0.017453292519943295) * 1.2, -1.0, 1.0), t = (p + 1.0) * 0.7853981633974483;
                g[0] = std::cos (t); g[1] = std::sin (t);
            }
            else
            {
                int lo = -1;
                for (int i = 0; i < n; ++i) if (r[i].ang <= a) lo = i;
                int i0, i1; double span, off;
                if (lo < 0) { i0 = n - 1; i1 = 0; span = (r[0].ang + 360.0) - r[n - 1].ang; off = (a + 360.0) - r[n - 1].ang; }          // behind, between the last and the first
                else if (lo == n - 1) { i0 = n - 1; i1 = 0; span = (r[0].ang + 360.0) - r[n - 1].ang; off = a - r[n - 1].ang; }
                else { i0 = lo; i1 = lo + 1; span = r[i1].ang - r[i0].ang; off = a - r[i0].ang; }
                const double t = std::clamp (off / std::max (1.0e-6, span), 0.0, 1.0) * 1.5707963267948966;
                g[r[i0].slot] += std::cos (t); g[r[i1].slot] += std::sin (t);
            }
            // near the middle of the room the sound is everywhere
            const double w = std::clamp ((1.0 - distance), 0.0, 1.0), u = w * w * 0.8;
            if (u > 0.0)
            {
                double e = 0.0; for (int i = 0; i < n; ++i) e += 1.0;
                for (int i = 0; i < n; ++i) g[r[i].slot] = g[r[i].slot] * (1.0 - u) + std::sqrt (1.0 / e) * u;
            }
            double p = 0.0; for (int i = 0; i < 8; ++i) p += g[i] * g[i];
            if (p > 0.0) { const double k = 1.0 / std::sqrt (p); for (int i = 0; i < 8; ++i) g[i] *= k; }
        }
    };
}
