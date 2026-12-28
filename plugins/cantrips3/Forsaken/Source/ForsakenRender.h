#pragma once

// Forsaken's files (plain C++): one ending of the kept sound at an exit point, alone or with the sound before it, and the exit
// points it can find by itself. The ending alone is, sample for sample, what the whole file holds from the exit point on.

#include "ForsakenDsp.h"
#include <atomic>
#include <memory>

namespace fsk
{
    constexpr double kMaxExportSeconds = 240.0;   // a whole set of files never holds more than this

    // how many variations of each exit point fit (the ones asked for, or fewer when whole sounds would fill the disk)
    inline int variationsThatFit (const float* prm, double soundSeconds)
    {
        const int want = (int) clampd (std::lround (prm[pVariations]), 1, 8), pts = (int) clampd (std::lround (prm[pPoints]), 1, kMaxPoints);
        double one = Settings::from (prm).total();
        if (prm[pExport] > 0.5f) { double e = 0; for (int i = 0; i < pts; ++i) e += clampd (prm[pExit1 + i] * 0.01, 0.0, 1.0) * soundSeconds; one += e / pts; }
        return std::max (1, std::min (want, (int) (kMaxExportSeconds / (pts * std::max (0.05, one)))));
    }

    // x: the sound (R may be null), cut: the first sample it no longer has. whole: with the sound before the cut.
    inline bool renderCancel (Voice& v, const float* L, const float* R, int len, int cut, double sr, const float* prm, unsigned seed, int variation, bool whole,
                              std::vector<float>& outL, std::vector<float>& outR, const std::atomic<bool>* cancel = nullptr)
    {
        cut = std::max (64, std::min (len, cut));
        const Settings s = Settings::from (prm);
        sk::Limiter lim; lim.prepare (sr, 1.5, 80.0); lim.setCeiling (sk::dbToLin (std::min (0.0f, prm[pCeiling])));
        const double g = sk::dbToLin (prm[pOutput]);
        const int lat = lim.latency(), lead = whole ? cut : std::min (cut, (int) (0.5 * sr));   // (alone: the limiter still hears the sound before it)
        giveHistory (v, s, L, R, cut);
        v.start (s, seed, variation, 1.0);
        outL.clear(); outR.clear();
        const size_t guess = (size_t) (lead + (int) (6.0 * sr)); outL.reserve (guess); outR.reserve (guess);
        const int skip = lat + (whole ? 0 : lead);
        int n = 0, after = 0;                                  // after: samples since the ending fell silent (the look-ahead still holds them)
        for (int i = cut - lead; after <= lat; ++i, ++n)
        {
            double io[2] = { 0.0, 0.0 };
            if (i < cut) { io[0] = L[i]; io[1] = R != nullptr ? R[i] : L[i]; }
            else if (v.isActive()) v.process (io[0], io[1]);
            else ++after;
            io[0] *= g; io[1] *= g;
            lim.process (io, 2);
            if (n >= skip) { outL.push_back ((float) io[0]); outR.push_back ((float) io[1]); }
            if ((n & 0x3fff) == 0 && cancel != nullptr && cancel->load()) return false;
        }
        // nothing but silence at the end is left off
        size_t end = outL.size(); const size_t least = (size_t) (whole ? cut : 0) + 64;
        while (end > least && std::abs (outL[end - 1]) < 1.0e-5f && std::abs (outR[end - 1]) < 1.0e-5f) --end;
        if (end < outL.size()) { outL.resize (end); outR.resize (end); }
        return true;
    }

    // Every exit point (0..1 of the length) on the best place in the 250 ms before it, as Best spot would have it live. Two that would meet stay
    // 90 ms apart: the later one keeps its place.
    inline std::vector<float> bestSpots (const float* L, const float* R, int len, double sr, const std::vector<float>& at)
    {
        std::vector<int> cut; sk::CutSpot spot; spot.prepare (sr, kLooks[2]);
        for (float w : at)
        {
            const int asked = cutSample (w, len, sr), first = std::max (0, asked - (int) (0.95 * sr)), room = std::min (asked - first, (int) (kLooks[2] * sr));
            spot.clear(); spot.anchor (first);
            for (int i = first; i < asked; ++i) { const float x[2] = { L[i], R != nullptr ? R[i] : L[i] }; spot.push (x, 2); }
            const int to = std::max (std::min (asked, (int) std::ceil (0.002 * sr)), asked - spot.choose (room));
            bool near = false; for (int o : cut) near = near || std::abs (o - to) < (int) (0.09 * sr);
            cut.push_back (near ? asked : to);
        }
        std::vector<float> out; for (int c : cut) out.push_back ((float) ((double) c / len));
        return out;
    }

    // Where a sound could be cancelled by its own events: just after the strongest new things in it (something has begun and is
    // interrupted). Up to `most` places as 0..1 of the length, in order. Few events give few places.
    inline std::vector<float> findExits (const float* L, const float* R, int len, double sr, int most)
    {
        std::vector<float> out;
        const int hop = std::max (8, (int) (0.005 * sr)), n = len / hop;
        if (n < 12) return out;
        std::vector<double> e ((size_t) n);
        double top = 1.0e-9;
        for (int k = 0; k < n; ++k)
        {
            double a = 0, px = 0;   // the level, with the highs counted more (a click over a rumble is an event)
            for (int i = 0; i < hop; ++i) { const double x = L[k * hop + i] + (R != nullptr ? R[k * hop + i] : L[k * hop + i]); a += x * x * 0.25 + 2.0 * (x - px) * (x - px); px = x; }
            e[(size_t) k] = std::sqrt (a / hop); top = std::max (top, e[(size_t) k]);
        }
        struct Hit { double s; int k; };
        std::vector<Hit> hits;
        double slow = e[0];
        for (int k = 1; k < n; ++k)
        {
            const double rise = std::log2 ((e[(size_t) k] + 0.004 * top) / (slow + 0.004 * top));
            if (rise > 1.0 && e[(size_t) k] > 0.03 * top) hits.push_back ({ rise * std::sqrt (e[(size_t) k] / top), k });
            slow = std::max (e[(size_t) k], slow * 0.90 + 0.10 * e[(size_t) k]);
        }
        std::sort (hits.begin(), hits.end(), [] (const Hit& a, const Hit& b) { return a.s > b.s; });
        const int after = (int) (0.045 * sr) / hop, apart = std::max (12, (int) (0.09 * sr) / hop);
        std::vector<int> at;
        for (auto& h : hits)
        {
            if ((int) at.size() >= most) break;
            const int k = h.k + after;
            if (k >= n - 4) continue;
            bool near = false; for (int o : at) near = near || std::abs (o - k) < apart;
            if (! near) at.push_back (k);
        }
        std::sort (at.begin(), at.end());
        for (int k : at) out.push_back ((float) ((double) k * hop / len));
        return out;
    }
}
