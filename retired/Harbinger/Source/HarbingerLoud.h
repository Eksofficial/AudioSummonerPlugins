#pragma once

// Harbinger output loudness (1.6): ITU-R BS.1770-4 K-weighted, gated integrated loudness of a rendered file, a tail trim,
// and the gain + look-ahead-limiter search that lands a render on a target. Plain C++, offline only (no real-time use).

#include "SkDsp.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace hrb
{
    namespace loud
    {
        enum Target { tOff, tPeak1, tPeak3, tLufs14, tLufs16, tLufs23 };
        inline bool isPeak (int t) { return t == tPeak1 || t == tPeak3; }
        inline double targetValue (int t)      // dBFS or LUFS
        {
            switch (t) { case tPeak1: return -1.0; case tPeak3: return -3.0; case tLufs14: return -14.0; case tLufs16: return -16.0; case tLufs23: return -23.0; default: return 0.0; }
        }

        struct Bq
        {
            double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
            inline double process (double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
        };

        // the two K-weighting stages for any sample rate (the BS.1770 analogue prototypes through the bilinear transform)
        inline void kWeighting (double sr, Bq& shelf, Bq& rlb)
        {
            const double pi = 3.14159265358979323846;
            {
                const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
                const double K = std::tan (pi * f0 / sr), Vh = std::pow (10.0, G / 20.0), Vb = std::pow (Vh, 0.4996667741545416);
                const double a0 = 1.0 + K / Q + K * K;
                shelf.b0 = (Vh + Vb * K / Q + K * K) / a0; shelf.b1 = 2.0 * (K * K - Vh) / a0; shelf.b2 = (Vh - Vb * K / Q + K * K) / a0;
                shelf.a1 = 2.0 * (K * K - 1.0) / a0; shelf.a2 = (1.0 - K / Q + K * K) / a0;
            }
            {
                const double f0 = 38.13547087602444, Q = 0.5003270373238773;
                const double K = std::tan (pi * f0 / sr), a0 = 1.0 + K / Q + K * K;
                rlb.b0 = 1.0; rlb.b1 = -2.0; rlb.b2 = 1.0;
                rlb.a1 = 2.0 * (K * K - 1.0) / a0; rlb.a2 = (1.0 - K / Q + K * K) / a0;
            }
        }

        // BS.1770 channel weight for file channel c of an n-channel file (L R, or L R C LFE Ls Rs, or L R C LFE + four surrounds): LFE is left out, surrounds +1.5 dB
        inline double channelWeight (int n, int c)
        {
            if (n <= 2) return 1.0;
            if (c == 3) return 0.0;
            if (c == 2 || c < 2) return 1.0;
            return 1.41253754;      // 10^(1.5/20)
        }

        // integrated, gated loudness in LUFS (-200 when the file is silent)
        inline double integrated (const std::vector<std::vector<float>>& ch, double sr)
        {
            const int n = (int) ch.size();
            if (n == 0 || ch[0].empty()) return -200.0;
            const size_t N = ch[0].size();
            // per-channel squared K-weighted samples, summed with the channel weights into one power track
            std::vector<double> pw (N, 0.0);
            for (int c = 0; c < n; ++c)
            {
                const double w = channelWeight (n, c);
                if (w == 0.0) continue;
                Bq a, b; kWeighting (sr, a, b);
                for (size_t i = 0; i < N; ++i) { const double y = b.process (a.process ((double) ch[(size_t) c][i])); pw[i] += w * y * y; }
            }
            std::vector<double> cum (N + 1, 0.0);
            for (size_t i = 0; i < N; ++i) cum[i + 1] = cum[i] + pw[i];
            const size_t blk = (size_t) std::lround (0.4 * sr), hop = (size_t) std::lround (0.1 * sr);
            std::vector<double> z;
            if (N < blk) z.push_back ((cum[N]) / (double) blk);
            else for (size_t s = 0; s + blk <= N; s += hop) z.push_back ((cum[s + blk] - cum[s]) / (double) blk);
            auto lk = [] (double m) { return m > 0.0 ? -0.691 + 10.0 * std::log10 (m) : -200.0; };
            double sum = 0.0; int cnt = 0;
            for (double m : z) if (lk (m) > -70.0) { sum += m; ++cnt; }
            if (cnt == 0) return -200.0;
            const double gate = lk (sum / cnt) - 10.0;
            double sum2 = 0.0; int cnt2 = 0;
            for (double m : z) if (lk (m) > -70.0 && lk (m) > gate) { sum2 += m; ++cnt2; }
            return cnt2 == 0 ? -200.0 : lk (sum2 / cnt2);
        }

        inline double samplePeak (const std::vector<std::vector<float>>& ch)
        {
            double m = 0.0;
            for (auto& c : ch) for (float v : c) m = std::max (m, (double) std::abs (v));
            return m;
        }

        // Cut the file where nothing is left above -60 dB of its peak, then fade the last 50 ms. Never cuts before 'minLen'. Returns the new length.
        inline int trimTail (std::vector<std::vector<float>>& ch, double sr, int minLen)
        {
            if (ch.empty() || ch[0].empty()) return 0;
            const int N = (int) ch[0].size();
            const double pk = samplePeak (ch), thr = pk * 0.001;
            const int win = std::max (16, (int) (0.01 * sr));
            int end = N;
            if (pk > 0.0)
            {
                end = 0;
                for (int w = (N - 1) / win; w >= 0 && end == 0; --w)
                {
                    double m = 0.0;
                    for (auto& c : ch) for (int i = w * win; i < std::min(N, (w + 1) * win); ++i) m = std::max (m, (double) std::abs (c[(size_t) i]));
                    if (m > thr) end = std::min (N, (w + 1) * win);
                }
            }
            end = std::max (end, std::min (N, minLen));
            const int fade = std::min (end, std::max (16, (int) (0.05 * sr)));
            for (auto& c : ch)
            {
                c.resize ((size_t) end);
                for (int i = 0; i < fade; ++i) { const double x = (double) (i + 1) / fade; c[(size_t) (end - fade + i)] *= (float) (1.0 - x * x * (3.0 - 2.0 * x)); }
            }
            return end;
        }
    }
}
