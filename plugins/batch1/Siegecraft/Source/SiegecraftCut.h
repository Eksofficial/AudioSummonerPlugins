#pragma once

// What a Siegecraft tile takes from a recording (plain C++, no JUCE). Until 2.16.0 a tile took the first 8 s after
// the silence at the start, so a file with ten sword hits played the first one only, and room noise before a hit
// (anything over -50 dB of the peak) was played in its place.
//
//   takes()   the separate sounds in a recording, best first: where the sound stands out of the file's own noise,
//             split at pauses and, for hits, at a new attack before the last one has died
//   bed()     Ambience: the steadiest 8 s of a long recording
//
// A clean single sound (silence before it, under 8 s) comes out exactly as before.

#include "SiegecraftParams.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace sgc::cut
{
    struct Take { int a = 0, b = 0; float score = 0.0f; };   // samples [a, b); score: dB under the loudest, less if cut short or clipped

    constexpr double kLookSeconds = 120.0;                    // how much of a long recording is looked through

    // how a bank's sounds are told apart
    struct Rule { double pause; double apart; bool splitAttacks; };
    inline Rule ruleOf (int bank)
    {
        switch (bank)
        {
            case bHoof:   return { 0.03, 0.08, true };
            case bHorn:   return { 0.30, 0.50, false };       // a call keeps its breaths
            case bDebris: return { 0.30, 0.50, false };       // a fall of rubble is one sound
            case bFlight: return { 0.15, 0.30, false };
            case bSiege:  return { 0.15, 0.50, true };
            default:      return { 0.04, 0.18, true };        // Steel, Impacts, Drums
        }
    }

    // where the old loader began: the first sample over -50 dB of the peak, 2 ms kept
    inline int trimStart (const float* x, int n, double sr, float peak)
    {
        int s = 0;
        while (s < n - 1 && std::abs (x[s]) < peak * 0.003f) ++s;
        return std::max (0, s - (int) (0.002 * sr));
    }

    inline std::vector<Take> takes (const float* x, int n, double sr, int bank, double maxSeconds = kSlotSeconds)
    {
        const int most = (int) (maxSeconds * sr);
        float peak = 0.0f;
        for (int i = 0; i < n; ++i) peak = std::max (peak, std::abs (x[i]));
        const int start = peak > 0.0f ? trimStart (x, n, sr, peak) : 0;
        const std::vector<Take> asBefore { { start, std::min (n, start + most), 0.0f } };

        const int h = std::max (8, (int) (0.0025 * sr)), m = n / h;
        if (bank == bCrowd || bank == bGate || peak <= 0.0f || m < 40) return asBefore;   // (a rattle is many knocks: one sound)

        // the level every 2.5 ms (over 5 ms), the loudest 50 ms and the floor (the level a tenth of the file is under)
        std::vector<double> e ((size_t) m, 0.0);
        for (int i = 0; i < m; ++i)
        {
            double s = 0.0; const int end = std::min (n, (i + 2) * h);
            for (int k = i * h; k < end; ++k) s += (double) x[k] * x[k];
            e[(size_t) i] = std::sqrt (s / std::max (1, end - i * h));
        }
        double loud = 0.0, sum = 0.0;
        for (int i = 0; i < m; ++i)
        {
            sum += e[(size_t) i] * e[(size_t) i];
            if (i >= 20) sum -= e[(size_t) (i - 20)] * e[(size_t) (i - 20)];
            loud = std::max (loud, std::sqrt (std::max (0.0, sum) / 20.0));
        }
        if (loud <= 0.0) return asBefore;
        std::vector<double> sorted (e);
        std::nth_element (sorted.begin(), sorted.begin() + m / 10, sorted.end());
        const double floorLev = sorted[(size_t) (m / 10)];
        const double on  = std::min (std::max (0.06 * loud,  floorLev * 3.2), 0.35 * loud);
        const double off = std::min (std::max (0.012 * loud, floorLev * 1.6), 0.20 * loud);

        const Rule rule = ruleOf (bank);
        const int pause = std::max (1, (int) (rule.pause * sr / h)), apart = std::max (1, (int) (rule.apart * sr / h));
        const int back = (int) (0.6 * sr / h);                // how far a soft attack is followed back

        struct Ev { int a, b; double top; bool cutShort; };   // in steps of h
        std::vector<Ev> ev;
        int i = 0, prevEnd = 0;
        while (i < m)
        {
            if (e[(size_t) i] <= on) { ++i; continue; }
            int a = i;
            while (a > prevEnd && i - a < back && e[(size_t) (a - 1)] > off) --a;
            double top = e[(size_t) i], low = e[(size_t) i]; int lowAt = i, topAt = i, last = i, k = i + 1; bool cutShort = false;
            for (; k < m; ++k)
            {
                const double v = e[(size_t) k];
                if (v > off) last = k; else if (k - last > pause) break;
                if (rule.splitAttacks && k - topAt > apart && low < 0.5 * top && v > 3.2 * low && v > 0.25 * loud && lowAt > topAt)
                {
                    last = lowAt; cutShort = low > 2.0 * off; k = lowAt;   // a new attack while the last still rings
                    break;
                }
                if (v > top) { top = v; topAt = k; low = v; lowAt = k; }
                else if (v < low) { low = v; lowAt = k; }
            }
            const int b = std::max (a + 1, last + 1);
            if (! ((b - a) * h < (int) (0.015 * sr) && top < 0.25 * loud)) ev.push_back ({ a, b, top, cutShort });   // (a tick is not a sound)
            prevEnd = b; i = std::max (i + 1, cutShort ? k : b);
        }

        // one sound: as before, unless noise sits in front of it
        if (ev.size() <= 1)
        {
            if (ev.empty()) return asBefore;
            const int a = std::max (0, ev[0].a * h - (int) (0.003 * sr));
            const bool noisyLead = a - start > (int) (0.05 * sr) && floorLev < 0.15 * loud;
            if (! noisyLead) return asBefore;
            return { { a, std::min (n, a + most), 0.0f } };
        }

        std::vector<Take> out;
        for (size_t j = 0; j < ev.size(); ++j)
        {
            if (ev[j].top < 0.2 * loud) continue;             // far under the loudest: room sounds, not a take
            Take t;
            t.a = std::max (0, ev[j].a * h - (int) (0.003 * sr));
            const int next = j + 1 < ev.size() ? ev[j + 1].a * h : n;
            t.b = std::min ({ n, std::max (next, (ev[j].a + 1) * h), ev[j].b * h + (int) (0.03 * sr), t.a + most });
            int atTop = 0;
            for (int k = t.a; k < t.b; ++k) if (std::abs (x[k]) >= 0.995f * peak) ++atTop;
            t.score = (float) (20.0 * std::log10 (ev[j].top / loud)) - (ev[j].cutShort ? 6.0f : 0.0f) - (peak > 0.97f && atTop >= 6 ? 6.0f : 0.0f);
            if (t.b - t.a >= 64) out.push_back (t);
        }
        if (out.empty()) return asBefore;
        std::stable_sort (out.begin(), out.end(), [] (const Take& p, const Take& q) { return p.score > q.score; });
        return out;
    }

    // Ambience: the steadiest stretch of a recording longer than a tile (looked at twice a second)
    inline Take bed (const float* x, int n, double sr, double maxSeconds = kSlotSeconds)
    {
        const int most = (int) (maxSeconds * sr), h = std::max (1, (int) (0.5 * sr));
        float peak = 0.0f;
        for (int i = 0; i < n; ++i) peak = std::max (peak, std::abs (x[i]));
        const int start = peak > 0.0f ? trimStart (x, n, sr, peak) : 0;
        if (n - start <= most) return { start, n, 0.0f };
        const int m = (n - start) / h, w = std::max (1, most / h);
        std::vector<double> d ((size_t) m), o;
        for (int i = 0; i < m; ++i)
        {
            double s = 0.0;
            for (int k = start + i * h; k < start + (i + 1) * h; ++k) s += (double) x[k] * x[k];
            d[(size_t) i] = 10.0 * std::log10 (s / h + 1.0e-12);
        }
        o = d; std::sort (o.begin(), o.end());
        const double med = o[(size_t) (m / 2)];
        int best = 0; double bs = 1.0e18;
        for (int a = 0; a + w <= m; ++a)
        {
            double s = 0.0;
            for (int k = 0; k < w; ++k) { const double v = d[(size_t) (a + k)] - med; s += v * v; }
            if (s < bs - 1.0e-9) { bs = s; best = a; }
        }
        const int a = std::min (n - most, start + best * h);
        return { a, a + most, 0.0f };
    }
}
