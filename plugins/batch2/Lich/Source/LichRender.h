#pragma once
// Lich render (3.2.0), plain C++ (no JUCE): a take you recorded (ARM INPUT) or dropped is rendered offline.
//
//   analyze()     works out the pitch over the whole take at once: YIN on a 16 kHz copy every 2.5 ms, up to
//                 three candidates a frame, and the path through them that changes pitch least (a Viterbi
//                 search, so no one-frame octave errors), voiced only where it holds for 50 ms, the pitch
//                 median-smoothed inside each voiced run. The live engine can only look 40 ms ahead.
//   renderTake()  runs a private engine over the take with that track instead of the live tracker, with the
//                 Beast's recordings, the latency taken off (the file starts where your voice does) and the
//                 tail kept.
//   renderTakes() take 1 as set, takes 2 to 4 with new seeds and Variation at 40 % or more.
#include "LichDsp.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <memory>
#include <string>
#include <vector>

namespace lch::render
{
    struct Track { std::vector<float> f0; std::vector<unsigned char> voiced; int hop = 120; };

    inline Track analyze (const float* x, int n, double sr)
    {
        Track tr;
        tr.hop = std::max (1, (int) std::lround (0.0025 * sr));
        const int frames = n / tr.hop + 1;
        tr.f0.assign ((size_t) frames, 120.0f);
        tr.voiced.assign ((size_t) frames, 0);
        if (n < 256) return tr;

        // a 16 kHz copy
        const double dsr = 16000.0, ratio = sr / dsr;
        const int dn = std::max (1, (int) (n / ratio));
        std::vector<float> d ((size_t) dn);
        sk::resampleSinc (x, n, ratio, d.data(), dn);
        double peak = 1.0e-9;
        for (float v : d) peak = std::max (peak, (double) std::abs (v));

        const int tMin = 20, tMax = 320, W = 400;   // 50 to 800 Hz, a 25 ms window
        struct Cand { double hz, cost; };
        std::vector<std::array<Cand, 3>> cands ((size_t) frames);
        std::vector<int> nc ((size_t) frames, 0);
        std::vector<double> df ((size_t) tMax + 2), cm ((size_t) tMax + 2);
        std::vector<double> energy ((size_t) frames, 0.0);
        for (int f = 0; f < frames; ++f)
        {
            const int c = (int) ((double) f * tr.hop / ratio);
            const int s0 = c - (W + tMax) / 2;
            if (s0 < 0 || s0 + W + tMax + 1 >= dn) continue;
            double e = 0.0;
            for (int j = 0; j < W; ++j) e += (double) d[(size_t) (s0 + j)] * d[(size_t) (s0 + j)];
            energy[(size_t) f] = std::sqrt (e / W);
            if (energy[(size_t) f] < peak * 0.003) continue;   // under about -50 dB of the take's peak: unvoiced
            for (int t = 1; t <= tMax; ++t)
            {
                double acc = 0.0;
                for (int j = 0; j < W; ++j) { const double dd = (double) d[(size_t) (s0 + j)] - d[(size_t) (s0 + j + t)]; acc += dd * dd; }
                df[(size_t) t] = acc;
            }
            double run = 0.0;
            cm[0] = 1.0;
            for (int t = 1; t <= tMax; ++t) { run += df[(size_t) t]; cm[(size_t) t] = run > 0.0 ? df[(size_t) t] * t / run : 1.0; }
            // the deepest local minima under 0.45
            for (int t = tMin + 1; t < tMax && nc[(size_t) f] < 3; ++t)
                if (cm[(size_t) t] < 0.45 && cm[(size_t) t] <= cm[(size_t) (t - 1)] && cm[(size_t) t] <= cm[(size_t) (t + 1)])
                {
                    const double a = cm[(size_t) (t - 1)], b = cm[(size_t) t], cc = cm[(size_t) (t + 1)];
                    const double den = a - 2.0 * b + cc;
                    const double tt = t + (den > 1.0e-12 ? sk::clampd (0.5 * (a - cc) / den, -0.5, 0.5) : 0.0);
                    cands[(size_t) f][(size_t) nc[(size_t) f]++] = { dsr / tt, b };
                }
        }

        // the path: state 0 = unvoiced, 1..3 = a candidate; a pitch change costs by its octaves, voicing changes cost a little
        const double kUnv = 0.22, kSwitch = 0.8, kOct = 1.2;
        std::vector<std::array<double, 4>> acc ((size_t) frames);
        std::vector<std::array<int, 4>> from ((size_t) frames);
        auto stateCost = [&] (int f, int st) { return st == 0 ? kUnv : (st <= nc[(size_t) f] ? cands[(size_t) f][(size_t) (st - 1)].cost : 1.0e9); };
        auto hzOf = [&] (int f, int st) { return cands[(size_t) f][(size_t) (st - 1)].hz; };
        for (int st = 0; st < 4; ++st) { acc[0][(size_t) st] = stateCost (0, st); from[0][(size_t) st] = 0; }
        for (int f = 1; f < frames; ++f)
            for (int st = 0; st < 4; ++st)
            {
                const double sc = stateCost (f, st);
                double best = 1.0e18; int bi = 0;
                if (sc < 1.0e8)
                    for (int ps = 0; ps < 4; ++ps)
                    {
                        const double pa = acc[(size_t) (f - 1)][(size_t) ps];
                        if (pa > 1.0e17) continue;
                        double tcost = 0.0;
                        if ((ps == 0) != (st == 0)) tcost = kSwitch;
                        else if (ps > 0 && st > 0) tcost = kOct * std::abs (std::log2 (hzOf (f, st) / hzOf (f - 1, ps)));
                        if (pa + tcost < best) { best = pa + tcost; bi = ps; }
                    }
                acc[(size_t) f][(size_t) st] = best + sc;
                from[(size_t) f][(size_t) st] = bi;
            }
        int st = 0;
        for (int s2 = 1; s2 < 4; ++s2) if (acc[(size_t) (frames - 1)][(size_t) s2] < acc[(size_t) (frames - 1)][(size_t) st]) st = s2;
        for (int f = frames - 1; f >= 0; --f)
        {
            if (st > 0) { tr.voiced[(size_t) f] = 1; tr.f0[(size_t) f] = (float) hzOf (f, st); }
            st = from[(size_t) f][(size_t) st];
        }

        const std::vector<unsigned char> found (tr.voiced);
        // voiced and unvoiced runs shorter than 50 ms join their neighbours
        const int minRun = std::max (1, (int) (0.050 * sr / tr.hop));
        for (int pass = 0; pass < 2; ++pass)
        {
            int f = 0;
            while (f < frames)
            {
                int g = f;
                while (g < frames && tr.voiced[(size_t) g] == tr.voiced[(size_t) f]) ++g;
                const bool inside = f > 0 && g < frames;
                if (g - f < minRun && inside)
                {
                    const unsigned char flip = tr.voiced[(size_t) f] ? 0 : 1;
                    for (int k = f; k < g; ++k) tr.voiced[(size_t) k] = flip;
                }
                f = g;
            }
        }
        // the pitch: unvoiced frames inside a voiced run (just filled) take the nearest voiced pitch; then a 5-frame median
        float lastHz = 120.0f;
        for (int f = 0; f < frames; ++f)
        {
            if (found[(size_t) f]) lastHz = tr.f0[(size_t) f];
            else tr.f0[(size_t) f] = lastHz;
        }
        std::vector<float> med (tr.f0);
        for (int f = 2; f + 2 < frames; ++f)
        {
            std::array<float, 5> w { tr.f0[(size_t) (f - 2)], tr.f0[(size_t) (f - 1)], tr.f0[(size_t) f], tr.f0[(size_t) (f + 1)], tr.f0[(size_t) (f + 2)] };
            std::nth_element (w.begin(), w.begin() + 2, w.end());
            med[(size_t) f] = w[2];
        }
        tr.f0.swap (med);
        return tr;
    }

    // One take: the engine over the take (mono, at 'sr'), with the packed memory (the Beast's recordings) and a track.
    inline bool renderTake (const float* x, int n, double sr, const std::vector<float>& params, const std::vector<float>& memAudio,
                            const std::vector<float>& memMeta, const Track& tr, unsigned int seed,
                            std::vector<float>& L, std::vector<float>& R, const std::atomic<bool>* cancel = nullptr)
    {
        auto d = std::make_unique<Dsp>();
        d->prepare (sr);
        d->regenerate (seed);
        d->setOutput (sk::OutMode::stereo, 0.0);
        d->loadPacked (memAudio, memMeta);
        d->setParams (params.data());
        d->setPitchTrack (&tr.f0, &tr.voiced, tr.hop);
        const int lat = d->getLatencySamples();
        const double echoS = params[(size_t) pEcho] > 0.5f ? params[(size_t) pEchoTime] * 0.001 * (1.0 + 6.0 * params[(size_t) pEchoRepeats] / 100.0) : 0.0;
        // 3.2.2: the tail runs at least 1.5 s (and the echo), then on until 0.1 s stays 60 dB under the peak, at most 8 s more
        // (an idle-breathing creature ends between two breaths, not in the middle of one)
        const int minTail = (int) ((1.5 + std::min (6.0, echoS)) * sr), maxTail = minTail + (int) (8.0 * sr);
        const int total = n + lat + maxTail, needQuiet = (int) (0.1 * sr);
        L.assign ((size_t) (n + maxTail), 0.0f); R.assign ((size_t) (n + maxTail), 0.0f);
        double o[8], peak = 0.0;
        int quietRun = 0, used = (int) L.size();
        for (int i = 0; i < total; ++i)
        {
            if (cancel != nullptr && (i & 8191) == 0 && cancel->load()) return false;
            const double in = i < n ? (double) x[i] : 0.0;
            d->process (in, in, o);
            const int j = i - lat;
            if (j < 0 || j >= (int) L.size()) continue;
            L[(size_t) j] = (float) o[0]; R[(size_t) j] = (float) o[1];
            const double a = std::max (std::abs (o[0]), std::abs (o[1]));
            peak = std::max (peak, a);
            if (j < n + minTail) continue;
            quietRun = a < peak * 1.0e-3 ? quietRun + 1 : 0;
            if (quietRun >= needQuiet) { used = j + 1; break; }
        }
        L.resize ((size_t) used); R.resize ((size_t) used);
        // the tail ends at silence (trim what is under -80 dB at the end)
        int end = (int) L.size();
        while (end > n && std::abs (L[(size_t) (end - 1)]) < 1.0e-4f && std::abs (R[(size_t) (end - 1)]) < 1.0e-4f) --end;
        end = std::min ((int) L.size(), end + (int) (0.05 * sr));
        L.resize ((size_t) end); R.resize ((size_t) end);
        for (int i = 0; i < std::min (end, (int) (0.05 * sr)); ++i)
        {
            const float g = (float) i / (float) (0.05 * sr);
            L[(size_t) (end - 1 - i)] *= g; R[(size_t) (end - 1 - i)] *= g;
        }
        return true;
    }

    inline unsigned int takeSeed (unsigned int base, int k) { return base * 2654435761u + 97u * (unsigned int) k + 1u; }

    // Four takes of the take in slot 0: 1 as set, 2 to 4 new seeds with Variation at 40 % or more.
    inline bool renderTakes (const std::vector<float>& params, const std::vector<float>& memAudio, const std::vector<float>& memMeta,
                             double sr, unsigned int seed, std::vector<std::vector<float>>& Ls, std::vector<std::vector<float>>& Rs,
                             std::vector<std::string>& labels, const std::atomic<bool>* cancel = nullptr, int nTakes = 4)
    {
        if (memMeta.size() < 5) return false;
        const int len = std::min ((int) memMeta[2], (int) memAudio.size());
        if (len < (int) (0.05 * sr)) return false;
        const float* x = memAudio.data();
        const Track tr = analyze (x, len, sr);
        for (int k = 0; k < nTakes; ++k)
        {
            std::vector<float> p (params);
            if (k > 0) p[(size_t) pVary] = std::max (p[(size_t) pVary], 40.0f);
            std::vector<float> l, r;
            if (! renderTake (x, len, sr, p, memAudio, memMeta, tr, k == 0 ? seed : takeSeed (seed, k), l, r, cancel)) return false;
            float pk = 1.0e-9f;
            for (size_t i = 0; i < l.size(); ++i) pk = std::max (pk, std::max (std::abs (l[i]), std::abs (r[i])));
            if (pk > 0.98f) for (size_t i = 0; i < l.size(); ++i) { l[i] *= 0.98f / pk; r[i] *= 0.98f / pk; }
            Ls.push_back (std::move (l)); Rs.push_back (std::move (r));
            labels.push_back (k == 0 ? std::string ("take 1 (as set)") : "take " + std::to_string (k + 1) + " (varied)");
        }
        return true;
    }
}
