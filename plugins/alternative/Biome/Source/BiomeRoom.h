#pragma once
// Biome's early reflections, a small cousin of Atlas's: each sound bounces off the ground and the few surfaces its Environment has, from where it
// stands and as you face. Flat surfaces are image sources; a tree trunk is a point that scatters. No JUCE.
#include "SkSpatial.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace bio::room
{
    constexpr int kTaps = 6, kEnvs = 7;
    constexpr double kEar = 1.6;   // the listener's ear above the ground (m)

    // A flat surface (axis 0 = x, 1 = y, 2 = z, at `at` metres; it gives back `back` of the pressure) or, axis 3, a trunk standing at (at, at2).
    struct Surface { int axis = 0; double at = 0, back = 0, at2 = 0; };
    struct Env { int n; Surface s[kTaps]; double dampHz; };
    //                              Open Field, Forest, Canyon, Cave, Hall, Swamp, Streets. First values, to be tuned by ear.
    inline constexpr Env kRoom[kEnvs] = {
        { 1, { { 1, 0, 0.55 } }, 7000.0 },
        { 6, { { 1, 0, 0.35 }, { 3, -7, 0.55, -5 }, { 3, 9, 0.5, -11 }, { 3, -13, 0.45, 6 }, { 3, 6, 0.55, 8 }, { 3, 2, 0.4, -16 } }, 3500.0 },
        { 3, { { 1, 0, 0.5 }, { 0, -30, 0.8 }, { 0, 34, 0.75 } }, 5000.0 },
        { 6, { { 1, 0, 0.6 }, { 1, 9, 0.65 }, { 0, -17, 0.7 }, { 0, 18, 0.7 }, { 2, -16, 0.65 }, { 2, 19, 0.65 } }, 3200.0 },
        { 6, { { 1, 0, 0.45 }, { 1, 12, 0.45 }, { 0, -20, 0.55 }, { 0, 20, 0.55 }, { 2, -18, 0.5 }, { 2, 22, 0.5 } }, 5500.0 },
        { 1, { { 1, 0, 0.75 } }, 2600.0 },
        { 4, { { 1, 0, 0.65 }, { 0, -11, 0.7 }, { 0, 13, 0.7 }, { 2, -24, 0.45 } }, 6000.0 },
    };

    struct Tap { int delay = 0; double g = 0; sk::Pan pan; };
    struct Set { int n = 0; Tap t[kTaps]; };

    // The reflections of a sound at (x, up, z) heard at (ex, ez), facing yaw (radians). Delays are after the direct sound, gains relative to it.
    inline void work (Set& out, int env, const sk::Spatial& sp, double sr, int longest, double x, double up, double z, double ex, double ez, double yaw)
    {
        const Env& E = kRoom[std::clamp (env, 0, kEnvs - 1)];
        // a sound beyond a wall counts as just inside it
        for (int i = 0; i < E.n; ++i)
        {
            const Surface& s = E.s[i]; if (s.axis == 3 || (s.axis == 1 && s.at == 0.0)) continue;
            double& c = s.axis == 0 ? x : s.axis == 1 ? up : z;
            const double ear = s.axis == 0 ? ex : s.axis == 1 ? kEar : ez;
            c = s.at > ear ? std::min (c, s.at - 0.5) : std::max (c, s.at + 0.5);
        }
        up = std::max (0.1, up);
        const double direct = std::sqrt ((x - ex) * (x - ex) + (up - kEar) * (up - kEar) + (z - ez) * (z - ez));
        out.n = E.n;
        for (int i = 0; i < E.n; ++i)
        {
            const Surface& s = E.s[i]; Tap& t = out.t[i];
            double ix = x, iy = up, iz = z, path = 0.0;   // where it seems to come from, and how far it travelled
            if (s.axis == 3)
            {
                ix = s.at; iz = s.at2; iy = kEar;
                path = std::hypot (x - ix, z - iz) + std::hypot (ix - ex, iz - ez);
            }
            else
            {
                if (s.axis == 0) ix = 2.0 * s.at - x; else if (s.axis == 1) iy = 2.0 * s.at - up; else iz = 2.0 * s.at - z;
                path = std::sqrt ((ix - ex) * (ix - ex) + (iy - kEar) * (iy - kEar) + (iz - ez) * (iz - ez));
            }
            const double dx = ix - ex, dz = iz - ez;
            const double az = std::atan2 (dx * std::cos (yaw) - dz * std::sin (yaw), -(dx * std::sin (yaw) + dz * std::cos (yaw)));
            t.delay = std::clamp ((int) std::lround (std::max (0.0, path - direct) / 343.0 * sr), 0, longest);
            t.g = s.back * (direct + 2.0) / (std::max (direct, path) + 2.0);
            sp.placePan (t.pan, az, 0.0, std::sin (az));
        }
    }

    // A moving source: its taps cross over to new ones (30 ms), so walking about never clicks.
    struct Path
    {
        Set now, was, next; double lp = 0, xf = 1; bool waiting = false, has = false;
        void clear() { *this = Path(); }
        void aim (const Set& s)
        {
            if (! has) { now = s; has = true; xf = 1.0; return; }
            next = s; waiting = true;
        }
    };

    // All the reflections on their way: a ring of bus frames, written ahead of the time they are heard.
    class Lines
    {
    public:
        void prepare (double sampleRate)
        {
            int size = 1; while (size < (int) (0.36 * sampleRate)) size *= 2;
            ring.assign ((size_t) size * sk::MaxV, 0.0f); mask = size - 1; w = 0; step = 1.0 / (0.03 * sampleRate);
        }
        void clear() { std::fill (ring.begin(), ring.end(), 0.0f); w = 0; }
        int longest() const { return (int) (0.35 / 0.36 * mask); }
        // one sample of a sound that stays where it was when it began
        void add (double s, const Set& set, int channels) { for (int i = 0; i < set.n; ++i) put (set.t[i], s * set.t[i].g, channels); }
        // one sample of a sound that moves about you
        void add (double s, Path& p, int channels)
        {
            if (p.xf >= 1.0 && p.waiting) { p.was = p.now; p.now = p.next; p.waiting = false; p.xf = changed (p.was, p.now, channels) ? 0.0 : 1.0; }
            if (p.xf < 1.0) p.xf = std::min (1.0, p.xf + step);
            for (int i = 0; i < p.now.n; ++i) put (p.now.t[i], s * p.now.t[i].g * p.xf, channels);
            if (p.xf < 1.0) for (int i = 0; i < p.was.n; ++i) put (p.was.t[i], s * p.was.t[i].g * (1.0 - p.xf), channels);
        }
        // this sample's arrivals, into the bus
        void read (sk::Bus& bus, double amount)
        {
            float* f = ring.data() + (size_t) w * sk::MaxV;
            for (int c = 0; c < bus.n; ++c) { bus.v[c] += f[c] * amount; f[c] = 0.0f; }
            w = (w + 1) & mask;
        }
    private:
        static bool changed (const Set& a, const Set& b, int channels)
        {
            if (a.n != b.n) return true;
            for (int i = 0; i < a.n; ++i)
            {
                if (a.t[i].delay != b.t[i].delay || std::abs (a.t[i].g - b.t[i].g) > 1.0e-4) return true;
                for (int c = 0; c < channels; ++c) if (std::abs (a.t[i].pan.g[c] - b.t[i].pan.g[c]) > 1.0e-3) return true;
            }
            return false;
        }
        void put (const Tap& t, double v, int channels)
        {
            float* f = ring.data() + (size_t) ((w + t.delay) & mask) * sk::MaxV;
            for (int c = 0; c < channels; ++c) f[c] += (float) (v * t.pan.g[c]);
        }
        std::vector<float> ring;
        int mask = 0, w = 0;
        double step = 0.001;
    };
}
