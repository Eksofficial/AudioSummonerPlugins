#pragma once

// Cast: the rhythm of a recording. Finds the hits of a stereo sound (when, how loud, how bright, from which side) and turns the
// strongest into the 16 echoes. Only these numbers are kept; none of the recording is ever heard. Plain C++, not for the audio thread.

#include "HailstoneParams.h"

namespace hail
{
    struct CastHit { double t = 0, level = 0, centroid = 2000, az = 0; };   // seconds, 0..1 of the loudest, Hz, degrees

    // sens 0..1: how small a hit still counts
    inline std::vector<CastHit> castHits (const std::vector<float>& L, const std::vector<float>& R, double sr, double sens)
    {
        std::vector<CastHit> hits;
        const int n = (int) std::min (L.size(), R.size()); if (n < 64 || sr < 1000.0) return hits;
        // the energy of the sound and of its highs, every half millisecond
        const int hop = std::max (8, (int) (0.0005 * sr)), frames = n / hop; if (frames < 8) return hits;
        std::vector<double> e ((size_t) frames), s ((size_t) frames);
        double pl = 0, pr = 0, top = 0;
        for (int f = 0; f < frames; ++f)
        {
            double a = 0;
            for (int i = f * hop; i < (f + 1) * hop; ++i)
            {
                const double l = L[(size_t) i], r = R[(size_t) i], dl = l - 0.9 * pl, dr = r - 0.9 * pr; pl = l; pr = r;   // the attack is in the highs
                if (std::isfinite (dl + dr)) a += dl * dl + dr * dr;
            }
            e[(size_t) f] = std::sqrt (a / hop); top = std::max (top, e[(size_t) f]);
        }
        if (top < 1.0e-5) return hits;
        // how much louder it is now (the loudest of the next 3 ms) than it just was (the decaying memory of the last)
        double mem = 0; const double fall = std::exp (-0.5 / 22.0), floor = top * std::pow (10.0, -(20.0 + 32.0 * sens) / 20.0), need = 2.6 - 1.1 * sens;
        std::vector<double> nov ((size_t) frames, 0.0);
        for (int f = 0; f < frames; ++f)
        {
            double now = 0; for (int k = f; k < std::min (frames, f + 6); ++k) now = std::max (now, e[(size_t) k]);
            if (now > floor) nov[(size_t) f] = now / (mem + floor * 0.25);
            mem = std::max (e[(size_t) f], mem * fall);
        }
        const int gap = 2 * std::max (6, (int) (18.0 - 8.0 * sens));   // two hits are at least 10 to 18 ms apart
        for (int f = 0; f < frames; )
        {
            if (nov[(size_t) f] < need) { ++f; continue; }
            // the rise begins here: the hit is where the level first passes a third of its peak
            int pk = f; for (int k = f; k < std::min (frames, f + 12); ++k) if (e[(size_t) k] > e[(size_t) pk]) pk = k;
            int at = f; while (at < pk && e[(size_t) at] < 0.33 * e[(size_t) pk]) ++at;
            CastHit h;
            int i0 = at * hop; const double th = 0.2 * e[(size_t) pk];   // to the sample
            for (int i = std::max (1, i0 - hop); i < std::min (n, i0 + hop); ++i) if (std::abs (L[(size_t) i]) + std::abs (R[(size_t) i]) > th) { i0 = i; break; }
            h.t = i0 / sr;
            double el = 1e-15, er = 1e-15, d2 = 0; const int len = std::min (n - 1, i0 + (int) (0.018 * sr));
            for (int i = std::max (1, i0); i < len; ++i)
            {
                const double l = L[(size_t) i], r = R[(size_t) i], dl = l - L[(size_t) (i - 1)], dr = r - R[(size_t) (i - 1)];
                el += l * l; er += r * r; d2 += dl * dl + dr * dr;
            }
            h.level = std::sqrt ((el + er) / std::max (1, len - i0));
            h.centroid = std::max (80.0, std::min (18000.0, sr / 6.283185307 * std::sqrt (d2 / (el + er)) * 1.2));
            const double gl = std::sqrt (el), gr = std::sqrt (er); h.az = 90.0 * (std::atan2 (gr, gl) / 0.785398163 - 1.0);   // equal power: hard left -90, hard right +90
            hits.push_back (h);
            f = std::max (pk + 1, at + gap);
        }
        double mx = 1e-12; for (auto& h : hits) mx = std::max (mx, h.level);
        for (auto& h : hits) h.level /= mx;
        return hits;
    }

    // The first hit is the sound on the track itself; the echoes are the hits after it, the loudest 16 if there are more. Returns how many
    // echoes it made and their length in milliseconds (0: fewer than two hits).
    inline int castPattern (const std::vector<CastHit>& all, Lanes& l, double& lengthMs)
    {
        lengthMs = 0; std::vector<CastHit> h; if (all.size() < 2) return 0;
        for (size_t i = 1; i < all.size(); ++i) if (all[i].t - all[0].t <= kMaxSeconds) h.push_back (all[i]);
        if (h.empty()) return 0;
        if ((int) h.size() > kEchoes) { std::stable_sort (h.begin(), h.end(), [] (const CastHit& a, const CastHit& b) { return a.level > b.level; }); h.resize (kEchoes); std::sort (h.begin(), h.end(), [] (const CastHit& a, const CastHit& b) { return a.t < b.t; }); }
        const double last = std::max (0.03, h.back().t - all[0].t); lengthMs = last * 1000.0;
        double mx = 1e-9; for (auto& x : h) mx = std::max (mx, x.centroid);
        for (int i = 0; i < kEchoes; ++i)
        {
            const bool on = i < (int) h.size(); const auto x = on ? h[(size_t) i] : CastHit();
            l.time[i] = on ? (float) (100.0 * (x.t - all[0].t) / last) : 100.0f;
            l.level[i] = on ? (float) std::max (1.0, 100.0 + 20.0 * std::log10 (std::max (1.0e-4, x.level)) / 0.4) : 0.0f;
            // the brightest hit leaves the sound open; the others are duller by as much as they were
            l.cut[i] = on ? (float) (x.centroid > 0.93 * mx ? 18000.0 : std::max (200.0, 15000.0 * std::pow (x.centroid / mx, 1.5))) : 18000.0f;
            l.type[i] = 0; l.res[i] = 10; l.az[i] = on ? (float) (x.az * 1.0) : 0.0f; l.dist[i] = on ? (float) (1.0 + 3.0 * (1.0 - x.level)) : 1.0f;
        }
        return (int) h.size();
    }
}
