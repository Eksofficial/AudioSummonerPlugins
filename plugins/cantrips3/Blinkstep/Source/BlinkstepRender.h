#pragma once

// Blinkstep's game exports (plain C++, so the tests can run them): the kept sound rendered through a private engine as
// finished takes. Each take is a different seed (or, with the Intensity Ladder on, five steps of Intensity); Loop Length
// makes a seamless loop (the source cycled, the end crossfaded into the start); Keep Length keeps the source's length;
// Loudness matches every take to a target (BS.1770-4 integrated loudness, then a -1 dB ceiling); Export gives stereo,
// mono (no movement, L+R folded) or both.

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

    // One take through a private engine. mono: no movement and L+R folded to both channels.
    inline bool renderOne (std::vector<float> p, const std::vector<float>& src, double rate, unsigned int seed, double bpm,
                           bool mono, Take& t, const std::atomic<bool>* cancel, const std::string& drawn = {})
    {
        const int srcLen = (int) src.size();
        if (srcLen <= 0) return false;
        if (mono) { p[(size_t) pWidth] = 0.0f; p[(size_t) pApDepth] = 0.0f; p[(size_t) pAir] = 0.0f; }
        p[(size_t) pHold] = 0.0f;
        const double loopS = p[(size_t) pLoopLen];
        const bool loop = loopS > 0.05;
        const bool keep = p[(size_t) pKeepLen] > 0.5f;
        const int N = loop ? (int) (loopS * rate) : srcLen;
        const int xf = loop ? std::min (N / 2, (int) (0.05 * rate)) : 0;
        const int extra = loop || keep ? 0 : (int) (4.0 * rate);   // room for a stutter that runs past the sound's end
        auto d = std::make_unique<Dsp>();
        d->prepare (rate); d->regenerate (seed); d->setOutput (sk::OutMode::stereo, 0.0); if (! drawn.empty()) d->loadExtra (drawn); d->setParams (p.data()); d->reset();
        const int lat = d->getLatencySamples();
        const int total = N + xf + extra + lat;
        const int trig = (int) std::lround (p[(size_t) pTrigger]);
        std::vector<float> L ((size_t) (N + xf + extra)), R ((size_t) (N + xf + extra));
        double o[8];
        for (int i = 0; i < total; ++i)
        {
            if ((i & 1023) == 0 && cancel != nullptr && cancel->load()) return false;
            if ((i & 511) == 0) d->setTransport (bpm, (double) i / rate * bpm / 60.0, true);
            if (i == 0 && (trig == tHand || trig == tMidi)) d->command (cmdStutter);
            double x = 0.0;
            if (loop) x = src[(size_t) (i % srcLen)];
            else if (i < srcLen) x = src[(size_t) i];
            d->process (x, x, o);
            if (i >= lat)
            {
                const size_t j = (size_t) (i - lat);
                if (mono) { const double m = 0.5 * (o[0] + o[1]); L[j] = R[j] = (float) m; }
                else { L[j] = (float) o[0]; R[j] = (float) o[1]; }
            }
        }
        if (loop)
        {
            // the end crossfades into the start (equal power), so the take loops without a seam
            for (int i = 0; i < xf; ++i)
            {
                const double a = std::sin (0.5 * sk::pi * (i + 0.5) / xf), b = std::cos (0.5 * sk::pi * (i + 0.5) / xf);
                L[(size_t) i] = (float) (L[(size_t) i] * a + L[(size_t) (N + i)] * b);
                R[(size_t) i] = (float) (R[(size_t) i] * a + R[(size_t) (N + i)] * b);
            }
            L.resize ((size_t) N); R.resize ((size_t) N);
        }
        else
        {
            int end = (int) L.size();
            if (! keep)
            {
                const float floor = 1.0e-4f;   // -80 dB
                while (end > srcLen && std::abs (L[(size_t) (end - 1)]) < floor && std::abs (R[(size_t) (end - 1)]) < floor) --end;
            }
            L.resize ((size_t) end); R.resize ((size_t) end);
            const int fade = std::min (end, (int) (0.005 * rate));
            for (int i = 0; i < fade; ++i) { const float g = (float) i / (float) fade; L[(size_t) (end - 1 - i)] *= g; R[(size_t) (end - 1 - i)] *= g; }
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
                             std::vector<Take>& out, const std::atomic<bool>* cancel = nullptr, const std::string& drawn = {})
    {
        if (src.empty() || (int) params.size() < kNumParams) return false;
        const int exp = std::clamp ((int) std::lround (params[(size_t) pExport]), 0, 2);
        const bool ladder = params[(size_t) pLadder] > 0.5f;
        const int loudIx = std::clamp ((int) std::lround (params[(size_t) pLoudness]), 0, 4);
        const int nTakes = ladder ? 5 : std::clamp ((int) std::lround (params[(size_t) pTakes]), 1, 8);
        const bool loop = params[(size_t) pLoopLen] > 0.05f;
        std::vector<Take> made;
        for (int k = 0; k < nTakes; ++k)
        {
            auto p = params;
            unsigned int sd = seed + (unsigned int) k;
            if (params[(size_t) pAuto] > 0.5f)
            {
                // Hands Off: read the whole sound and choose for this take (Variety makes each take read it differently)
                const auto c = autop::choiceForTake (src, rate, params.data(), sd * 7919u + 13u);
                autop::apply (c, p.data(), (int) std::lround (params[(size_t) pMode]));
                p[(size_t) pAuto] = 0.0f;
            }
            std::string label;
            if (ladder) { p[(size_t) pIntensity] = 25.0f * (float) k; sd = seed; label = "Intensity " + std::to_string (25 * k); }
            else { char b[8]; std::snprintf (b, sizeof b, "%02d", k + 1); label = b; }
            for (int m = 0; m < 2; ++m)
            {
                const bool mono = m == 1;
                if ((exp == eStereo && mono) || (exp == eMono && ! mono)) continue;
                Take t;
                if (! renderOne (p, src, rate, sd, bpm, mono, t, cancel, drawn)) return false;
                t.label = label + (exp == eBoth ? (mono ? " Mono" : " Stereo") : "");
                made.push_back (std::move (t));
            }
        }
        // loudness: to the target; or, for the ladder with Loudness off, every step to the middle step's loudness
        double target = kLoudTarget[loudIx];
        bool doMatch = loudIx > 0;
        if (! doMatch && ladder)
        {
            const size_t mid = exp == eBoth ? 4 : 2;
            if (mid < made.size()) { target = lufs (made[mid].L, made[mid].R, rate); doMatch = target > -150.0; }
        }
        if (doMatch) for (auto& t : made) matchLoudness (t, rate, target, loop);
        out = std::move (made);
        return ! out.empty();
    }
}
