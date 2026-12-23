#pragma once

// Blinkstep's game exports (plain C++, so the tests can run them): the kept sound rendered through a private engine as
// finished takes. 4 or 8 takes, each another seed; or the Damage Ladder: one seed at Damage 0, 25, 50, 75 and 100 (the
// plan is nested, so every step keeps the glitches of the one below). Seamless Loop renders whole bars at the song's
// tempo (the sound going round, the end crossfaded into the start); otherwise a take is as long as the sound. Loudness
// matches every take to a target (BS.1770-4 integrated loudness, then a -1 dB ceiling).

#include "BlinkstepDsp.h"
#include <atomic>
#include <memory>
#include <string>
#include <vector>

namespace bks::render
{
    struct Take { std::vector<float> L, R; std::string label; };

    // BS.1770-4 integrated loudness in LUFS (stereo); short sounds are measured whole. -200 when silent.
    inline double lufs (const std::vector<float>& L, const std::vector<float>& R, double rate)
    {
        // K-weighting at any rate (the standard's pre-filter and RLB filter, from their analogue prototypes)
        auto shelf = [rate] (double* b, double* a)
        {
            const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
            const double K = std::tan (sk::pi * f0 / rate), Vh = std::pow (10.0, G / 20.0), Vb = std::pow (Vh, 0.4996667741545416);
            const double a0 = 1.0 + K / Q + K * K;
            b[0] = (Vh + Vb * K / Q + K * K) / a0; b[1] = 2.0 * (K * K - Vh) / a0; b[2] = (Vh - Vb * K / Q + K * K) / a0;
            a[1] = 2.0 * (K * K - 1.0) / a0; a[2] = (1.0 - K / Q + K * K) / a0;
        };
        auto hp = [rate] (double* b, double* a)
        {
            const double f0 = 38.13547087602444, Q = 0.5003270373238773, K = std::tan (sk::pi * f0 / rate);
            const double a0 = 1.0 + K / Q + K * K;
            b[0] = 1.0; b[1] = -2.0; b[2] = 1.0;
            a[1] = 2.0 * (K * K - 1.0) / a0; a[2] = (1.0 - K / Q + K * K) / a0;
        };
        double b1[3], a1[3], b2[3], a2[3]; shelf (b1, a1); hp (b2, a2);
        const size_t n = std::min (L.size(), R.size());
        if (n == 0) return -200.0;
        std::vector<double> e (n);
        for (int c = 0; c < 2; ++c)
        {
            const auto& x = c ? R : L;
            double x1 = 0, x2 = 0, y1 = 0, y2 = 0, u1 = 0, u2 = 0, z1 = 0, z2 = 0;
            for (size_t i = 0; i < n; ++i)
            {
                const double in = x[i];
                const double y = b1[0] * in + b1[1] * x1 + b1[2] * x2 - a1[1] * y1 - a1[2] * y2;
                x2 = x1; x1 = in; y2 = y1; y1 = y;
                const double z = b2[0] * y + b2[1] * u1 + b2[2] * u2 - a2[1] * z1 - a2[2] * z2;
                u2 = u1; u1 = y; z2 = z1; z1 = z;
                if (c == 0) e[i] = z * z; else e[i] += z * z;
            }
        }
        const size_t blk = (size_t) (0.4 * rate), hop = std::max<size_t> (1, blk / 4);
        std::vector<double> z;
        if (n < blk) { double s = 0; for (double v : e) s += v; z.push_back (s / (double) n); }
        else
        {
            std::vector<double> cum (n + 1, 0.0);
            for (size_t i = 0; i < n; ++i) cum[i + 1] = cum[i] + e[i];
            for (size_t s = 0; s + blk <= n; s += hop) z.push_back ((cum[s + blk] - cum[s]) / (double) blk);
        }
        auto loud = [] (double ms) { return -0.691 + 10.0 * std::log10 (ms + 1.0e-30); };
        double sum = 0; int cnt = 0;
        for (double v : z) if (loud (v) > -70.0) { sum += v; ++cnt; }
        if (cnt == 0) return -200.0;
        const double rel = loud (sum / cnt) - 10.0;
        sum = 0; cnt = 0;
        for (double v : z) if (loud (v) > -70.0 && loud (v) > rel) { sum += v; ++cnt; }
        return cnt ? loud (sum / cnt) : -200.0;
    }

    // Where on the disc a take starts: a whole number of sectors, chosen so that the sectors that break first fall inside
    // the sound, where it is loud (a short sound would otherwise often miss them), and not on its first one.
    inline int startSector (Dsp& d, const std::vector<float>& src)
    {
        const double sec = d.sectorSamples();
        const int n = std::clamp ((int) std::ceil (src.size() / sec), 1, kSteps);
        std::array<double, kSteps> loud {}; double most = 1.0e-9;
        for (size_t i = 0; i < src.size() && (int) (i / sec) < n; ++i) loud[(size_t) (i / sec)] += (double) src[i] * src[i];
        for (double v : loud) most = std::max (most, v);
        int best = 0; double top = -1.0;
        for (int o = 0; o < kSteps; ++o)
        {
            double v = 0.0;
            for (int i = 0; i < n; ++i)
            {
                const int r = d.rankOf ((o + i) % kSteps);
                v += (i == 0 && n > 1 ? -0.8 : 0.1 + 0.9 * std::sqrt (loud[(size_t) i] / most)) * std::pow (0.6, r);
            }
            if (v > top + 1.0e-9) { top = v; best = o; }
        }
        return best;
    }

    // One take through a private engine. mono: no throws, and L+R folded to both channels.
    inline bool renderOne (std::vector<float> p, const std::vector<float>& src, double rate, unsigned int seed, double bpm,
                           bool mono, Take& t, const std::atomic<bool>* cancel)
    {
        const int srcLen = (int) src.size();
        if (srcLen <= 0) return false;
        if (! (bpm > 20.0)) bpm = 120.0;
        if (mono) p[(size_t) pThrow] = 0.0f;
        p[(size_t) pFreeze] = 0.0f; p[(size_t) pGlitch] = 0.0f;
        if (std::lround (p[(size_t) pStart]) == sMidi) p[(size_t) pStart] = (float) sClock;   // (no notes in a take)
        const int bars = kLoopBars[std::clamp ((int) std::lround (p[(size_t) pLoop]), 0, 4)];
        const bool loop = bars > 0;
        const int N = loop ? (int) std::llround (bars * 4.0 * 60.0 / bpm * rate) : srcLen;
        const int xf = loop ? std::min (N / 4, (int) (0.02 * rate)) : 0;
        auto d = std::make_unique<Dsp>();
        d->prepare (rate); d->regenerate (seed); d->setOutput (sk::OutMode::stereo, 0.0); d->setTransport (bpm, 0.0, false); d->setParams (p.data()); d->reset();
        const double sec = d->sectorSamples();
        const int first = startSector (*d, src);
        d->reset();
        const int lat = d->getLatencySamples();
        // a loop is played once before it is kept, so its start already has a past
        const int pre = loop ? N : 0, total = pre + N + xf + lat;
        const double beatsPerSector = sec / rate * bpm / 60.0;
        std::vector<float> L ((size_t) (N + xf)), R ((size_t) (N + xf));
        double o[8];
        for (int i = 0; i < total; ++i)
        {
            if ((i & 1023) == 0 && cancel != nullptr && cancel->load()) return false;
            if ((i & 511) == 0) d->setTransport (bpm, first * beatsPerSector + (double) (loop ? i - pre : i) / rate * bpm / 60.0 + (loop ? 64.0 : 0.0) * beatsPerSector, true);
            double x = 0.0;
            if (loop) x = src[(size_t) ((i % N) % srcLen)];
            else if (i < srcLen) x = src[(size_t) i];
            d->process (x, x, o);
            const int j = i - lat - pre;
            if (j >= 0 && j < N + xf)
            {
                if (mono) L[(size_t) j] = R[(size_t) j] = (float) (0.5 * (o[0] + o[1]));
                else { L[(size_t) j] = (float) o[0]; R[(size_t) j] = (float) o[1]; }
            }
        }
        if (loop)
        {
            // what would have come next fades out under the start
            for (int i = 0; i < xf; ++i)
            {
                const double x = (i + 0.5) / xf, a = x * x * (3.0 - 2.0 * x);
                L[(size_t) i] = (float) (L[(size_t) i] * a + L[(size_t) (N + i)] * (1.0 - a));
                R[(size_t) i] = (float) (R[(size_t) i] * a + R[(size_t) (N + i)] * (1.0 - a));
            }
            L.resize ((size_t) N); R.resize ((size_t) N);
        }
        else
        {
            const int fade = std::min (N, (int) (0.005 * rate));
            for (int i = 0; i < fade; ++i) { const float g = (float) i / (float) fade; L[(size_t) (N - 1 - i)] *= g; R[(size_t) (N - 1 - i)] *= g; }
        }
        t.L = std::move (L); t.R = std::move (R);
        return true;
    }

    // Gain to a loudness, then a -1 dB ceiling (a short look-ahead limiter; a loop wraps round so its seam stays clean)
    inline void matchLoudness (Take& t, double rate, double target, bool loop)
    {
        const double now = lufs (t.L, t.R, rate);
        if (now < -150.0) return;
        const double g = std::pow (10.0, (target - now) / 20.0);
        sk::Limiter lim; lim.prepare (rate, 1.5, 80.0, true); lim.setCeiling (sk::dbToLin (-1.0));
        const int lat = lim.latency(), n = (int) t.L.size();
        const int pre = loop ? std::min (n, (int) (0.2 * rate)) : 0;   // run the loop's end in first, so the limiter is settled at the seam
        std::vector<float> L ((size_t) n), R ((size_t) n);
        double io[8];
        for (int i = -pre; i < n + lat; ++i)
        {
            int k = i;
            if (loop) k = ((i % n) + n) % n;
            const bool in = loop || (i >= 0 && i < n);
            for (double& v : io) v = 0.0;
            if (in) { io[0] = t.L[(size_t) k] * g; io[1] = t.R[(size_t) k] * g; }
            lim.process (io, 2);
            const int j = i - lat;
            if (j >= 0 && j < n) { L[(size_t) j] = (float) io[0]; R[(size_t) j] = (float) io[1]; }
        }
        t.L = std::move (L); t.R = std::move (R);
    }

    // Every take the settings ask for. src: the kept sound (mono) at 'rate'.
    inline bool renderTakes (const std::vector<float>& params, const std::vector<float>& src, double rate, unsigned int seed, double bpm,
                             std::vector<Take>& out, const std::atomic<bool>* cancel = nullptr)
    {
        if (src.empty() || (int) params.size() < kNumParams) return false;
        const int kind = std::clamp ((int) std::lround (params[(size_t) pTakeSet]), 0, 2);
        const int loudIx = std::clamp ((int) std::lround (params[(size_t) pLoud]), 0, 3);
        const bool ladder = kind == tLadder, mono = params[(size_t) pMono] > 0.5f, loop = params[(size_t) pLoop] > 0.5f;
        const int n = ladder ? 5 : (kind == tEight ? 8 : 4);
        std::vector<Take> made;
        for (int k = 0; k < n; ++k)
        {
            auto p = params;
            Take t;
            if (ladder) { p[(size_t) pDamage] = 25.0f * (float) k; t.label = "Damage " + std::to_string (25 * k); }
            else { char b[8]; std::snprintf (b, sizeof b, "%02d", k + 1); t.label = b; }
            if (! renderOne (p, src, rate, ladder ? seed : seed + (unsigned int) k * 101u, bpm, mono, t, cancel)) return false;
            if (mono) t.label += " Mono";
            made.push_back (std::move (t));
        }
        // to the target; or, for the ladder As It Is, every step to the middle one
        double target = kLoudTarget[loudIx];
        bool match = loudIx > 0;
        if (! match && ladder) { target = lufs (made[2].L, made[2].R, rate); match = target > -150.0; }
        if (match) for (auto& t : made) matchLoudness (t, rate, target, loop);
        out = std::move (made);
        return true;
    }
}
