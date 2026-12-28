#pragma once

// Evens out how loud a patch is: at rest, with the flame just lit, and at a quarter, a half, three quarters and all the way. The six numbers are kept in the patch
// (Graph::setTrim), so the same place of the fire always gives the same level: nothing listens and corrects while it plays. For the presets
// (tests/gen_trims.cpp) and for Roll (on its worker thread). Plain C++, not for the audio thread.
//   - a patch that works on the track comes out about as loud as the track went in; one that plays by itself comes out at -18 LUFS
//   - fully lit it is 3 dB louder than at rest

#include "ConflagrationRack.h"
#include "SkMeter.h"
#include <atomic>
#include <random>

namespace cfl::level
{
    constexpr double kAlone = -18.0, kLift = 3.0;

    // a drum loop over a held minor chord at 120 to the minute, about -18 LUFS: hits, tone, lows and highs
    struct TestSound
    {
        double sr, ph[4] {}, lp = 0.0, hp = 0.0; long long n = 0; std::mt19937 r { 1 };
        explicit TestSound (double rate) : sr (rate) {}
        double next()
        {
            const double t = (double) n++ / sr, b = t * 2.0, tau = 6.283185307179586, w = (double) (r() % 20001) / 10000.0 - 1.0;
            const double k = std::fmod (b, 1.0) * 0.5, s = std::fmod (b + 1.0, 2.0) * 0.5, h = std::fmod (b * 4.0, 1.0) * 0.125;
            double x = 0.6 * std::exp (-k * 18.0) * std::sin (tau * (50.0 * k + 4.0 * (1.0 - std::exp (-k * 30.0))));
            x += std::exp (-s * 22.0) * 0.28 * w + 0.2 * std::exp (-s * 25.0) * std::sin (tau * 190.0 * s);
            hp = w - 0.6 * hp; x += 0.07 * std::exp (-h * 70.0) * hp;
            static const double f[4] = { 110.0, 164.81, 220.0, 261.63 }; double c = 0.0;
            for (int i = 0; i < 4; ++i) { ph[i] += f[i] / sr; ph[i] -= std::floor (ph[i]); c += 2.0 * ph[i] - 1.0; }
            lp += 0.12 * (c * 0.09 - lp);
            return 0.42 * x + 0.55 * lp;
        }
    };

    // loudness over a stretch, as BS.1770 gates it (400 ms blocks, below -70 and 10 under the mean left out)
    struct Meter
    {
        sk::LoudMeter m; std::vector<double> blocks; int n = 0, len = 4800; double peak = 0.0;
        void prepare (double sr) { m.prepare (sr); len = (int) (0.1 * sr); start(); }
        void start() { blocks.clear(); n = 0; peak = 0.0; }
        void add (double l, double r) { m.process (l, r); peak = std::max (peak, std::max (std::abs (l), std::abs (r))); if (++n % len == 0) blocks.push_back (m.momentary()); }
        double lufs() const
        {
            auto mean = [&] (double over) { double s = 0.0; int k = 0; for (double b : blocks) if (b > over) { s += std::pow (10.0, b / 10.0); ++k; } return k > 0 ? 10.0 * std::log10 (s / k) : -120.0; };
            const double a = mean (-70.0); return a < -100.0 ? a : mean (a - 10.0);
        }
    };

    inline bool usesTrack (Graph& g) { for (int id : g.ids()) if (g.isLive (id) && std::strcmp (g.get (id)->type(), "input") == 0) return true; return false; }

    // Two bars at rest are heard, then a burn of four bars, as it will be played: what rings on is counted as it is in a build; then the fire stands, for a patch that keeps growing.
    inline Graph::Trim measure (const std::string& text, const std::atomic<bool>* stop = nullptr)
    {
        const double sr = 48000.0;
        auto gp = std::make_unique<Graph>(); Graph& g = *gp; g.prepare (sr);
        if (! g.loadText (text, makeModule)) return {};
        g.setTrim ({});
        const bool track = usesTrack (g);
        TestSound src (sr); Meter in[7], out[7]; for (auto& m : in) m.prepare (sr); for (auto& m : out) m.prepare (sr);
        struct Span { double from, to, flame; };
        static const Span span[7] = { { 1.0, 5.0, 0.0 }, { 5.0, 6.0, 0.0 }, { 6.0, 8.0, 0.25 }, { 8.0, 10.0, 0.5 }, { 10.0, 12.0, 0.75 }, { 12.0, 14.0, 1.0 }, { 16.0, 19.0, 1.0 } };   // seconds; the burn runs from 5 to 13, then stands
        Context c; c.sr = sr; c.bpm = 120.0; c.playing = true;
        for (long long n = 0; n < (long long) (19.0 * sr); ++n)
        {
            const double t = (double) n / sr;
            if ((n & 255) == 0) { if (stop != nullptr && stop->load()) return {}; g.setFire (t < 5.0 ? 0.0f : (float) std::clamp ((t - 5.0) / 8.0, 0.001, 1.0)); }
            c.inL = c.inR = src.next(); c.ppq = t * 2.0;
            double l, r; g.process (c, l, r);
            if (g.hasMulti()) { const double* m = g.multiOut(); l += m[0] + 0.7071 * (m[2] + m[4]) + 0.5 * m[6]; r += m[1] + 0.7071 * (m[2] + m[5]) + 0.5 * m[7]; }
            for (int i = 0; i < 7; ++i) if (t >= span[i].from && t < span[i].to) { in[i].add (c.inL, c.inR); out[i].add (l, r); }
        }
        Graph::Trim out6 {};
        for (size_t i = 0; i < 6; ++i)
        {
            const double want = (track ? in[i].lufs() : kAlone) + kLift * span[i].flame, got = i == 5 ? std::max (out[5].lufs(), out[6].lufs()) : out[i].lufs();   // (what keeps growing at the top is held where it ends up)
            if (got < -60.0) { out6[i] = i > 0 ? out6[i - 1] : 0.0f; continue; }
            const double room = 1.0 - 20.0 * std::log10 (std::max (i == 5 ? std::max (out[5].peak, out[6].peak) : out[i].peak, 1.0e-4));                  // no louder than the limiter can hold without being heard
            out6[i] = (float) (std::round (std::clamp (std::min (want - got, room), -30.0, 12.0) * 10.0) / 10.0);
        }
        return out6;
    }

    // the patch with its own six numbers in it
    inline std::string evened (const std::string& text, const std::atomic<bool>* stop = nullptr)
    {
        const auto t = measure (text, stop);
        auto gp = std::make_unique<Graph>(); gp->prepare (48000.0);
        if (! gp->loadText (text, makeModule)) return text;
        gp->setTrim (t);
        return gp->saveText();
    }
}
