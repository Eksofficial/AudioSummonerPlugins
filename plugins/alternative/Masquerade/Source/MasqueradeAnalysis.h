#pragma once

// Masquerade analysis: plain C++17, no JUCE.
//   - shared spectral tools (FFT, window, K-weighting, cepstral envelope, NCCF pitch)
//   - frame classification (voiced / unvoiced (S, T, breath) / quiet)
//   - takeSettings(): the bounded, seeded offsets of each take
//   - analyseLine(): the "what I hear" report of a line (waveform, f0 contour, voiced / unvoiced
//     segments, spectral envelope, formants F1-F3, loudness)
//   - verdict(): plain words about the current settings on this line, with bounded idempotent fixes
// See docs/MASQUERADE.md.

#include "MasqueradeParams.h"
#include "SkDsp.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace mum
{
    constexpr double kPi = 3.14159265358979323846, kTwoPi = 2.0 * kPi;
    inline int nextPow2 (int v) { int p = 1; while (p < v) p <<= 1; return p; }
    inline double princarg (double a) { return a - kTwoPi * std::floor ((a + kPi) / kTwoPi); }
    inline double dbp (double p) { return 10.0 * std::log10 (p + 1e-30); }
    inline uint32_t mix32 (uint32_t x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return x ? x : 0x9e3779b9u; }

    // frame size for a sample rate (about 43 ms; hop = N / 4)
    inline int frameSizeFor (double sr) { return sr <= 50000.0 ? 2048 : (sr <= 100000.0 ? 4096 : 8192); }
    constexpr double kJitterMaxSeconds = 0.012;    // the most a take's timing moves

    //==========================================================================
    // Radix-2 complex FFT, in place, unnormalised (the inverse uses conjugate twiddles).
    struct Fft
    {
        int n = 0;
        std::vector<int> rev;
        std::vector<double> cs, sn;

        void init (int N)
        {
            n = N;
            int lg = 0; while ((1 << lg) < n) ++lg;
            rev.assign ((size_t) n, 0);
            for (int i = 0; i < n; ++i) { int r = 0; for (int b = 0; b < lg; ++b) if (i & (1 << b)) r |= 1 << (lg - 1 - b); rev[(size_t) i] = r; }
            cs.resize ((size_t) n / 2); sn.resize ((size_t) n / 2);
            for (int i = 0; i < n / 2; ++i) { cs[(size_t) i] = std::cos (kTwoPi * i / n); sn[(size_t) i] = std::sin (kTwoPi * i / n); }
        }

        void run (double* re, double* im, bool inverse) const
        {
            for (int i = 0; i < n; ++i) { const int r = rev[(size_t) i]; if (r > i) { std::swap (re[i], re[r]); std::swap (im[i], im[r]); } }
            const double sg = inverse ? 1.0 : -1.0;
            for (int len = 2; len <= n; len <<= 1)
            {
                const int h = len >> 1, step = n / len;
                for (int i = 0; i < n; i += len)
                {
                    for (int j = 0; j < h; ++j)
                    {
                        const double wr = cs[(size_t) (j * step)], wi = sg * sn[(size_t) (j * step)];
                        const int a = i + j, b = a + h;
                        const double xr = re[b] * wr - im[b] * wi, xi = re[b] * wi + im[b] * wr;
                        re[b] = re[a] - xr; im[b] = im[a] - xi;
                        re[a] += xr; im[a] += xi;
                    }
                }
            }
        }
    };

    //==========================================================================
    // BS.1770 K-weighting biquads (Loudmark's / Herald's design) and their power response.
    struct Kbq
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        void reset() { z1 = z2 = 0; }
        inline double run (double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
        void setShelf (double fs)
        {
            const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
            const double K = std::tan (kPi * f0 / fs), Vh = std::pow (10.0, G / 20.0), Vb = std::pow (Vh, 0.4996667741545416);
            const double a0 = 1.0 + K / Q + K * K;
            b0 = (Vh + Vb * K / Q + K * K) / a0; b1 = 2.0 * (K * K - Vh) / a0; b2 = (Vh - Vb * K / Q + K * K) / a0;
            a1 = 2.0 * (K * K - 1.0) / a0; a2 = (1.0 - K / Q + K * K) / a0;
        }
        void setHp (double fs)
        {
            const double f0 = 38.13547087602444, Q = 0.5003270373238773, K = std::tan (kPi * f0 / fs);
            const double a0 = 1.0 + K / Q + K * K;
            b0 = 1.0 / a0; b1 = -2.0 / a0; b2 = 1.0 / a0;
            a1 = 2.0 * (K * K - 1.0) / a0; a2 = (1.0 - K / Q + K * K) / a0;
        }
        double power (double w) const   // |H(e^jw)|^2
        {
            const double c1 = std::cos (w), s1 = std::sin (w), c2 = std::cos (2 * w), s2 = std::sin (2 * w);
            const double nr = b0 + b1 * c1 + b2 * c2, ni = -(b1 * s1 + b2 * s2);
            const double dr = 1.0 + a1 * c1 + a2 * c2, di = -(a1 * s1 + a2 * s2);
            return (nr * nr + ni * ni) / (dr * dr + di * di + 1e-30);
        }
    };

    // BS.1770-style integrated loudness of a mono signal (400 ms blocks, 75 % overlap,
    // -70 LUFS absolute and -10 LU relative gates). Returns -100 for silence.
    inline double integratedLufs (const float* x, int n, double sr, int stride = 1)
    {
        if (x == nullptr || n <= 0) return -100.0;
        Kbq s, h; s.setShelf (sr); h.setHp (sr);
        const int B = std::max (1, (int) std::lround (0.1 * sr));
        std::vector<double> q; q.reserve ((size_t) (n / B + 2));
        double acc = 0; int c = 0;
        for (int i = 0; i < n; ++i)
        {
            const double y = h.run (s.run ((double) x[(size_t) i * (size_t) stride]));
            acc += y * y;
            if (++c == B) { q.push_back (acc / B); acc = 0; c = 0; }
        }
        if (c > B / 4) q.push_back (acc / c);
        std::vector<double> blk;
        for (size_t i = 0; i + 3 < q.size() || (i == 0 && ! q.empty()); ++i)
        {
            const size_t e = std::min (q.size(), i + 4);
            double m = 0; for (size_t j = i; j < e; ++j) m += q[j];
            blk.push_back (m / (double) (e - i));
            if (e == q.size()) break;
        }
        double sum = 0; int cnt = 0;
        for (double b : blk) if (-0.691 + dbp (b) > -70.0) { sum += b; ++cnt; }
        if (cnt == 0) return -100.0;
        const double rel = -0.691 + dbp (sum / cnt) - 10.0;
        sum = 0; cnt = 0;
        for (double b : blk) if (-0.691 + dbp (b) > -70.0 && -0.691 + dbp (b) > rel) { sum += b; ++cnt; }
        return cnt > 0 ? -0.691 + dbp (sum / cnt) : -100.0;
    }

    //==========================================================================
    // Pitch: normalised cross-correlation (NCCF) on a ~12 kHz decimated copy, 25 ms window,
    // 55-550 Hz, looking only backwards from the frame centre (so it works live).
    struct Decimator
    {
        int D = 4; double dsr = 12000.0;
        sk::Biquad a, b;
        int phase = 0;
        void prepare (double sr)
        {
            D = std::max (1, (int) std::lround (sr / 12000.0));
            dsr = sr / D;
            a.lowpass (sr, std::min (3800.0, 0.4 * dsr), 0.5412); b.lowpass (sr, std::min (3800.0, 0.4 * dsr), 1.3066);
            reset();
        }
        void reset() { a.reset(); b.reset(); phase = 0; }
        // returns true when a decimated sample (out) is ready (every D-th input sample, at index n % D == 0)
        inline bool push (double x, double& out)
        {
            const double y = b.process (a.process (x));
            const bool ready = phase == 0;
            if (ready) out = y;
            if (++phase >= D) phase = 0;
            return ready;
        }
    };

    struct PitchResult { double f0 = 0.0, r = 0.0; };

    // get(j) returns decimated sample j (0 outside what exists); ce = decimated index of the frame centre
    template <class Get>
    inline PitchResult nccfPitch (const Get& get, int64_t ce, double dsr, std::vector<double>& rbuf)
    {
        PitchResult res;
        const int W = std::max (32, (int) std::lround (0.025 * dsr));
        const int tMin = std::max (2, (int) std::floor (dsr / 550.0)), tMax = std::max (tMin + 4, (int) std::ceil (dsr / 55.0));
        const int64_t s0 = ce - W / 2;
        rbuf.assign ((size_t) tMax + 2, 0.0);
        double e0 = 0.0;
        for (int i = 0; i < W; ++i) { const double v = get (s0 + i); e0 += v * v; }
        if (e0 < 1e-12) return res;
        // lagged energy, slid as the lag grows
        double eL = 0.0;
        for (int i = 0; i < W; ++i) { const double v = get (s0 + i - tMin); eL += v * v; }
        for (int t = tMin; t <= tMax; ++t)
        {
            double cc = 0.0;
            for (int i = 0; i < W; ++i) cc += get (s0 + i) * get (s0 + i - t);
            rbuf[(size_t) t] = cc / std::sqrt (e0 * eL + 1e-30);
            const double add = get (s0 - t - 1), drop = get (s0 + W - 1 - t);
            eL += add * add - drop * drop;
            if (eL < 0.0) eL = 0.0;
        }
        double best = -1.0; int bt = -1;
        for (int t = tMin + 1; t < tMax; ++t) if (rbuf[(size_t) t] > best && rbuf[(size_t) t] >= rbuf[(size_t) t - 1] && rbuf[(size_t) t] >= rbuf[(size_t) t + 1]) { best = rbuf[(size_t) t]; bt = t; }
        if (bt < 0 || best <= 0.0) return res;
        // the shortest lag with a peak near the best (avoids octave-down errors)
        int pick = bt;
        for (int t = tMin + 1; t < bt; ++t)
            if (rbuf[(size_t) t] >= 0.9 * best && rbuf[(size_t) t] >= rbuf[(size_t) t - 1] && rbuf[(size_t) t] >= rbuf[(size_t) t + 1]) { pick = t; break; }
        const double y0 = rbuf[(size_t) pick - 1], y1 = rbuf[(size_t) pick], y2 = rbuf[(size_t) pick + 1];
        const double den = y0 - 2.0 * y1 + y2;
        const double d = std::abs (den) > 1e-12 ? std::clamp (0.5 * (y0 - y2) / den, -0.5, 0.5) : 0.0;
        res.f0 = dsr / ((double) pick + d);
        res.r = y1;
        return res;
    }

    //==========================================================================
    // Frame classes
    enum FrameClass : uint8_t { fcQuiet = 0, fcVoiced = 1, fcUnvoiced = 2, fcOther = 3 };

    struct FrameFeatures { double levelDb = -120, hf = 0, f0 = 0, r = 0; bool onset = false; uint8_t cls = fcQuiet; };

    // running state of the classifier (the same code live, offline and in the report)
    struct Classifier
    {
        double peakDb = -120.0, prevDb = -120.0, decayPerFrame = 0.03;
        void prepare (double hopSeconds) { decayPerFrame = 3.0 * hopSeconds; reset(); }
        void reset() { peakDb = -120.0; prevDb = -120.0; }
        void classify (FrameFeatures& f)
        {
            peakDb = std::max (f.levelDb, peakDb - decayPerFrame);
            const bool active = f.levelDb > -58.0 && f.levelDb > peakDb - 40.0;
            f.onset = active && f.levelDb - prevDb > 15.0 && f.hf > 0.15;
            prevDb = f.levelDb;
            if (! active) { f.cls = fcQuiet; return; }
            if (f.onset) { f.cls = fcUnvoiced; return; }
            if (f.r >= 0.6 && f.hf < 0.45 && f.f0 > 0.0) { f.cls = fcVoiced; return; }
            if (f.hf >= 0.3 || f.r < 0.4) { f.cls = fcUnvoiced; return; }
            f.cls = fcOther;
        }
    };

    //==========================================================================
    // Spectral helpers shared by the vocoder and the report.
    struct Spectral
    {
        int N = 2048, H = 512, half = 1024;
        double sr = 48000.0, binHz = 23.4375;
        Fft fft;
        std::vector<double> win, kw;             // sqrt periodic Hann; K-weighting power per bin
        std::vector<double> cre, cim, mf;        // scratch

        void prepare (double sampleRate, int frameSize)
        {
            sr = sampleRate; N = frameSize; H = N / 4; half = N / 2; binHz = sr / N;
            fft.init (N);
            win.resize ((size_t) N);
            for (int i = 0; i < N; ++i) win[(size_t) i] = std::sqrt (0.5 - 0.5 * std::cos (kTwoPi * i / N));
            Kbq s, h; s.setShelf (sr); h.setHp (sr);
            kw.resize ((size_t) half + 1);
            for (int k = 0; k <= half; ++k) { const double w = kTwoPi * k / N; kw[(size_t) k] = s.power (w) * h.power (w); }
            cre.assign ((size_t) N, 0.0); cim.assign ((size_t) N, 0.0); mf.assign ((size_t) half + 1, 0.0);
        }

        // Cepstral envelope of up to two log-magnitude spectra at once (natural log, bins 0..half).
        // A max filter of +-hw bins first lifts the envelope onto the harmonic peaks; then the
        // cepstrum is liftered at qc samples (a raised-cosine taper over the last fifth).
        void envelope2 (const double* logA, const double* logB, double* envA, double* envB, int hw, int qc)
        {
            qc = std::clamp (qc, 8, half - 2);
            const double* src[2] = { logA, logB };
            double* dst[2] = { cre.data(), cim.data() };
            for (int s = 0; s < 2; ++s)
            {
                double* d = dst[s];
                if (src[s] == nullptr) { std::fill (d, d + N, 0.0); continue; }
                const double* L = src[s];
                double mx = -1e30; for (int k = 0; k <= half; ++k) mx = std::max (mx, L[k]);
                const double floorV = mx - 13.8;     // 120 dB under the peak
                for (int k = 0; k <= half; ++k)
                {
                    double m = L[k];
                    for (int j = 1; j <= hw; ++j) { if (k - j >= 0) m = std::max (m, L[k - j]); if (k + j <= half) m = std::max (m, L[k + j]); }
                    d[k] = std::max (m, floorV);
                }
                for (int k = 1; k < half; ++k) d[N - k] = d[k];
            }
            // two real even spectra packed: IFFT gives both (real) cepstra
            fft.run (cre.data(), cim.data(), true);
            const double inv = 1.0 / N;
            const int taper = std::max (2, qc / 5);
            for (int q = 0; q < N; ++q)
            {
                const int qq = q <= half ? q : N - q;
                double g = 0.0;
                if (qq <= qc - taper) g = 1.0;
                else if (qq <= qc) g = 0.5 + 0.5 * std::cos (kPi * (double) (qq - (qc - taper)) / taper);
                cre[(size_t) q] *= g * inv; cim[(size_t) q] *= g * inv;
            }
            fft.run (cre.data(), cim.data(), false);
            for (int k = 0; k <= half; ++k) { if (envA) envA[k] = cre[(size_t) k]; if (envB) envB[k] = cim[(size_t) k]; }
        }

        // lifter (samples) and max-filter half width (bins) for a frame
        int lifterFor (double f0, bool voiced) const
        {
            const double q = voiced && f0 > 0.0 ? 0.75 * sr / f0 : sr / 600.0;
            return (int) std::clamp (q, sr / 1200.0, sr / 120.0);
        }
        int maxHalfWidthFor (double f0, bool voiced) const
        {
            return voiced && f0 > 0.0 ? std::clamp ((int) std::floor (0.5 * f0 / binHz), 0, 8) : 1;
        }
    };

    //==========================================================================
    // Takes: the bounded, seeded offsets of each take (a pure function of the parameters).
    struct TakeSettings
    {
        int index = 0;                       // 0 = the character itself, 1..16 = a take
        float pitchSt = 0, formantPct = 0, rate = 1, breath = 0, tone = 0, intonation = 100, jitter = 0, drift = 0, sFollow = 25;
        float offPitch = 0, offFormant = 0, offRate = 0, offTone = 0, offBreath = 0;   // this take's offsets (0 for index 0)
        uint32_t seed = 1;                   // noise, jitter and drift
        bool match = true;
        float outputDb = 0, ceilingDb = -1;
        float steady = 0;                    // 0..1: how slowly the pitch marks may follow the detector
        float glide = 0;                     // 0..1: how slowly the output pitch may move
        bool trackOff = false;               // the output pitch follows only the slow mean of the voice
        float sib = 0, plos = 0;             // -1..1: S sounds (-30 dB .. +6 dB) and plosive bursts (-12 dB .. +6 dB)
        float tremorCents = 0, rough = 0;    // the mood's tremor (a 4 to 6.5 Hz pitch shake, cents) and the unevenness of the pitch (cents, per about 10 ms)
    };

    inline TakeSettings takeSettings (const float* p, int take)
    {
        TakeSettings s;
        s.index = std::clamp (take, 0, kMaxTakes);
        s.pitchSt = p[pPitch]; s.formantPct = p[pFormant]; s.rate = p[pRate];
        s.breath = p[pBreath]; s.tone = p[pTone]; s.intonation = p[pIntonation];
        s.jitter = p[pJitter]; s.drift = p[pDrift]; s.sFollow = p[pSFollow];
        s.steady = std::clamp (p[pSteady], 0.0f, 100.0f) / 100.0f;
        s.glide = std::clamp (p[pGlide], 0.0f, 100.0f) / 100.0f;
        s.trackOff = p[pTrack] < 0.5f;
        s.sib = std::clamp (p[pSibilance], -100.0f, 100.0f) / 100.0f; s.plos = std::clamp (p[pPlosive], -100.0f, 100.0f) / 100.0f;
        s.match = p[pMatch] >= 0.5f; s.outputDb = p[pOutput]; s.ceilingDb = p[pCeiling];
        const uint32_t sd = (uint32_t) std::clamp ((int) std::lround (p[pSeed]), 1, 9999);
        s.seed = mix32 (sd * 2654435761u + (uint32_t) s.index * 40503u + 12345u);
        const float var = std::clamp (p[pVariation], 0.0f, 100.0f) / 100.0f;
        if (s.index >= 1 && var > 0.0f)
        {
            // a Kronecker (R5) sequence from a seeded start: every take differs from every other, all within the range
            constexpr double phi5 = 1.1347241384015194;
            sk::Rng r; r.seed (mix32 (sd * 0x9E3779B1u + 77u));
            double u[5];
            double a = 1.0;
            for (int d = 0; d < 5; ++d)
            {
                a /= phi5;
                const double start = r.uni();
                const double v = start + a * (double) s.index;
                u[d] = 2.0 * (v - std::floor (v)) - 1.0;
            }
            s.offPitch = (float) (var * kVarPitchSt * u[0]);
            s.offFormant = (float) (var * kVarFormantPct * u[1]);
            s.offRate = (float) (var * kVarRate * u[2]);
            s.offTone = (float) (var * kVarTonePct * u[3]);
            s.offBreath = (float) (var * kVarBreath * u[4]);
            s.pitchSt += s.offPitch; s.formantPct += s.offFormant; s.rate *= 1.0f + s.offRate;
            s.tone += s.offTone; s.breath += s.offBreath;
        }
        // the mood: Calm - Panicked, Healthy - Injured, Fresh - Exhausted, Friendly - Hostile move the voice together, as a feeling does
        {
            const float e = std::clamp (p[pEmotion], 0.0f, 100.0f) / 100.0f;
            const float a[4] = { std::clamp (p[pEmPanic], -100.0f, 100.0f) / 100.0f, std::clamp (p[pEmInjured], -100.0f, 100.0f) / 100.0f,
                                 std::clamp (p[pEmTired], -100.0f, 100.0f) / 100.0f, std::clamp (p[pEmHostile], -100.0f, 100.0f) / 100.0f };
            if (e > 0.0f && (a[0] != 0.0f || a[1] != 0.0f || a[2] != 0.0f || a[3] != 0.0f))
            {
                auto up = [] (float v) { return v > 0.0f ? v : 0.35f * v; };   // the calm, healthy, fresh, friendly side moves less
                const float pa = up (a[0]), in = up (a[1]), ti = up (a[2]), ho = up (a[3]);
                s.pitchSt += e * (2.5f * pa - 0.6f * in - 1.0f * ti - 1.0f * ho);
                s.rate *= 1.0f + e * (0.18f * pa - 0.12f * in - 0.20f * ti + 0.04f * ho);
                s.breath += e * (25.0f * pa + 35.0f * in + 40.0f * ti - 12.0f * ho);
                s.tone += e * (10.0f * pa - 15.0f * in - 15.0f * ti + 8.0f * ho);
                s.intonation += e * (30.0f * pa - 35.0f * ti - 20.0f * ho);
                s.jitter += e * (30.0f * std::max (0.0f, a[0]) + 30.0f * std::max (0.0f, a[1]));
                s.drift += e * (35.0f * std::max (0.0f, a[0]) + 20.0f * std::max (0.0f, a[1]) + 15.0f * std::max (0.0f, a[2]));
                s.formantPct += e * (-4.0f * ho);
                s.tremorCents = e * (18.0f * std::max (0.0f, a[0]) + 30.0f * std::max (0.0f, a[1]));
                s.rough = e * (30.0f * std::max (0.0f, a[1]) + 20.0f * std::max (0.0f, a[3]));
            }
        }
        s.pitchSt = std::clamp (s.pitchSt, -12.0f, 12.0f);
        s.formantPct = std::clamp (s.formantPct, -30.0f, 30.0f);
        s.rate = std::clamp (s.rate, 0.7f, 1.4f);
        s.breath = std::clamp (s.breath, 0.0f, 100.0f);
        s.tone = std::clamp (s.tone, -100.0f, 100.0f);
        s.intonation = std::clamp (s.intonation, 0.0f, 150.0f);
        s.jitter = std::clamp (s.jitter, 0.0f, 100.0f);
        s.drift = std::clamp (s.drift, 0.0f, 100.0f);
        s.sFollow = std::clamp (s.sFollow, 0.0f, 100.0f);
        return s;
    }

    // a take that changes nothing (the live insert passes the input through exactly)
    inline bool isNeutral (const TakeSettings& s)
    {
        return s.pitchSt == 0.0f && s.formantPct == 0.0f && s.breath == 0.0f && s.tone == 0.0f
            && s.intonation == 100.0f && s.jitter == 0.0f && s.drift == 0.0f
            && s.glide == 0.0f && ! s.trackOff && s.sib == 0.0f && s.plos == 0.0f && s.tremorCents == 0.0f && s.rough == 0.0f;
    }

    // what a render measured (for the take cards)
    struct TakeInfo
    {
        TakeSettings s;
        double seconds = 0.0;
        float inLufs = -100, outLufs = -100, peakDb = -120, limitDb = 0, matchDb = 0;
        std::array<float, 64> peaks {};
        bool ok = false;
    };

    //==========================================================================
    // The line report ("what I hear" plate).
    struct Segment { float t0 = 0, t1 = 0; uint8_t type = fcQuiet; };
    constexpr int kWaveBins = 256, kEnvPoints = 64;
    constexpr float kEnvLoHz = 100.0f, kEnvHiHz = 8000.0f;
    inline float envPointHz (int i) { return kEnvLoHz * std::pow (kEnvHiHz / kEnvLoHz, (float) i / (kEnvPoints - 1)); }

    struct LineReport
    {
        bool ok = false;
        double sr = 48000.0, seconds = 0.0, hopSeconds = 0.0;
        int nFrames = 0;
        std::vector<float> f0, levelDb;          // per frame (f0 0 = none)
        std::vector<uint8_t> cls;                // FrameClass per frame
        std::vector<Segment> segments;           // runs of the same class (voiced, unvoiced, quiet; "other" counts as voiced)
        std::array<float, kWaveBins> wave {};    // peak per bin, 0..1
        std::array<float, kEnvPoints> envDb {};  // mean spectral envelope of the voiced frames (dB, log-spaced 100 Hz .. 8 kHz)
        float f1 = 0, f2 = 0, f3 = 0;            // formant estimates (Hz; 0 = not found)
        float medianF0 = 0, f0Lo = 0, f0Hi = 0;  // Hz (10th / 90th percentiles)
        float voicedFraction = 0, unvoicedFraction = 0;   // of the active frames
        int sibilants = 0;                       // unvoiced runs (S, T, breaths)
        float lufs = -100, peakDb = -120;
        float sibilanceDb = -60;                 // level of the unvoiced frames above 4 kHz against the voiced frames' level
    };

    // Formant peaks from a log-spaced envelope (dB).
    inline void formantsFromEnv (const std::array<float, kEnvPoints>& e, float& f1, float& f2, float& f3)
    {
        f1 = f2 = f3 = 0.0f;
        auto peakIn = [&] (float lo, float hi, float after) -> float
        {
            float best = -1e9f, at = 0.0f;
            for (int i = 1; i < kEnvPoints - 1; ++i)
            {
                const float hz = envPointHz (i);
                if (hz < lo || hz > hi || hz < after) continue;
                if (e[(size_t) i] >= e[(size_t) i - 1] && e[(size_t) i] >= e[(size_t) i + 1] && e[(size_t) i] > best)
                {
                    best = e[(size_t) i];
                    const double y0 = e[(size_t) i - 1], y1 = e[(size_t) i], y2 = e[(size_t) i + 1], den = y0 - 2 * y1 + y2;
                    const double d = std::abs (den) > 1e-9 ? std::clamp (0.5 * (y0 - y2) / den, -0.5, 0.5) : 0.0;
                    at = kEnvLoHz * std::pow (kEnvHiHz / kEnvLoHz, (float) ((i + d) / (kEnvPoints - 1)));
                }
            }
            return at;
        };
        f1 = peakIn (220.0f, 1100.0f, 0.0f);
        f2 = peakIn (750.0f, 2800.0f, f1 > 0 ? f1 * 1.25f : 0.0f);
        f3 = peakIn (1700.0f, 4200.0f, f2 > 0 ? f2 * 1.2f : 0.0f);
    }

    // Analyse a mono line (any length; the editor runs it on its render thread).
    inline bool analyseLine (const float* x, int n, double sr, LineReport& rep)
    {
        rep = LineReport{};
        rep.sr = sr;
        if (x == nullptr || n < 64 || sr < 8000.0) return false;
        Spectral sp; sp.prepare (sr, frameSizeFor (sr));
        const int N = sp.N, H = sp.H, half = sp.half;
        rep.seconds = n / sr; rep.hopSeconds = H / sr;

        // waveform
        float pk = 0.0f;
        for (int b = 0; b < kWaveBins; ++b)
        {
            const int s0 = (int) ((int64_t) n * b / kWaveBins), s1 = std::max (s0 + 1, (int) ((int64_t) n * (b + 1) / kWaveBins));
            float m = 0.0f; for (int k = s0; k < s1 && k < n; ++k) m = std::max (m, std::abs (x[k]));
            rep.wave[(size_t) b] = m; pk = std::max (pk, m);
        }
        rep.peakDb = (float) (20.0 * std::log10 (pk + 1e-12));
        for (auto& w : rep.wave) w = std::min (1.0f, w);
        rep.lufs = (float) integratedLufs (x, n, sr);

        // decimated copy for pitch
        Decimator dec; dec.prepare (sr);
        std::vector<double> dz; dz.reserve ((size_t) (n / dec.D + 2));
        for (int i = 0; i < n; ++i) { double o; if (dec.push (x[i], o)) dz.push_back (o); }
        auto get = [&] (int64_t j) { return j >= 0 && j < (int64_t) dz.size() ? dz[(size_t) j] : 0.0; };
        std::vector<double> rbuf;

        Classifier cl; cl.prepare (H / sr);
        const int nf = n / H + 1;
        rep.nFrames = nf;
        rep.f0.assign ((size_t) nf, 0.0f); rep.levelDb.assign ((size_t) nf, -120.0f); rep.cls.assign ((size_t) nf, fcQuiet);
        std::vector<double> re ((size_t) N), im ((size_t) N), lg ((size_t) half + 1), env ((size_t) half + 1);
        std::vector<double> envSum ((size_t) half + 1, 0.0);
        int envCount = 0;
        double sumW2 = 0; for (double w : sp.win) sumW2 += w * w;
        double vEnergy = 0, uHf = 0; int vN = 0, uN = 0;
        const int k4k = (int) std::ceil (4000.0 / sp.binHz), k3k = (int) std::ceil (3000.0 / sp.binHz);
        for (int f = 0; f < nf; ++f)
        {
            const int64_t c = (int64_t) f * H;
            for (int i = 0; i < N; ++i)
            {
                const int64_t s = c - half + i;
                re[(size_t) ((i + half) & (N - 1))] = (s >= 0 && s < n ? (double) x[s] : 0.0) * sp.win[(size_t) i];
                im[(size_t) i] = 0.0;
            }
            sp.fft.run (re.data(), im.data(), false);
            double E = 0, Ehf = 0, E4 = 0;
            for (int k = 1; k <= half; ++k)
            {
                const double p = re[(size_t) k] * re[(size_t) k] + im[(size_t) k] * im[(size_t) k];
                E += p; if (k >= k3k) Ehf += p; if (k >= k4k) E4 += p;
                lg[(size_t) k] = 0.5 * std::log (p + 1e-24);
            }
            lg[0] = 0.5 * std::log (re[0] * re[0] + 1e-24);
            FrameFeatures ff;
            ff.levelDb = dbp (2.0 * E / (N * sumW2));
            ff.hf = E > 1e-30 ? Ehf / E : 0.0;
            const PitchResult pr = nccfPitch (get, c / dec.D, dec.dsr, rbuf);
            ff.f0 = pr.f0; ff.r = pr.r;
            cl.classify (ff);
            rep.levelDb[(size_t) f] = (float) ff.levelDb;
            rep.cls[(size_t) f] = ff.cls;
            if (ff.cls == fcVoiced)
            {
                rep.f0[(size_t) f] = (float) ff.f0;
                sp.envelope2 (lg.data(), nullptr, env.data(), nullptr, sp.maxHalfWidthFor (ff.f0, true), sp.lifterFor (ff.f0, true));
                for (int k = 0; k <= half; ++k) envSum[(size_t) k] += env[(size_t) k];
                ++envCount;
                vEnergy += E; ++vN;
            }
            else if (ff.cls == fcUnvoiced) { uHf += E4; ++uN; }
        }

        // segments, fractions
        int act = 0, nv = 0, nu = 0;
        for (int f = 0; f < nf; ++f)
        {
            const uint8_t c = rep.cls[(size_t) f] == fcOther ? (uint8_t) fcVoiced : rep.cls[(size_t) f];
            if (rep.cls[(size_t) f] != fcQuiet) ++act;
            if (c == fcVoiced) ++nv; else if (c == fcUnvoiced) ++nu;
            const float t0 = (float) ((f * H - 0.5 * H) / sr), t1 = (float) ((f * H + 0.5 * H) / sr);
            if (! rep.segments.empty() && rep.segments.back().type == c) rep.segments.back().t1 = t1;
            else
            {
                if (c == fcUnvoiced) ++rep.sibilants;
                rep.segments.push_back ({ std::max (0.0f, t0), t1, c });
            }
        }
        if (! rep.segments.empty()) rep.segments.back().t1 = std::min (rep.segments.back().t1, (float) rep.seconds);
        rep.voicedFraction = act > 0 ? (float) nv / act : 0.0f;
        rep.unvoicedFraction = act > 0 ? (float) nu / act : 0.0f;
        if (vN > 0 && uN > 0) rep.sibilanceDb = (float) (dbp (uHf / uN) - dbp (vEnergy / vN));

        // f0 statistics
        std::vector<float> fv;
        for (float v : rep.f0) if (v > 0.0f) fv.push_back (v);
        if (! fv.empty())
        {
            std::sort (fv.begin(), fv.end());
            rep.medianF0 = fv[fv.size() / 2];
            rep.f0Lo = fv[fv.size() / 10]; rep.f0Hi = fv[std::min (fv.size() - 1, fv.size() * 9 / 10)];
        }

        // mean envelope on log-spaced points, formants
        if (envCount > 0)
        {
            for (int i = 0; i < kEnvPoints; ++i)
            {
                const double b = envPointHz (i) / sp.binHz;
                const int k0 = std::min (half - 1, (int) b); const double fr = b - k0;
                const double v = (envSum[(size_t) k0] * (1 - fr) + envSum[(size_t) k0 + 1] * fr) / envCount;
                rep.envDb[(size_t) i] = (float) (20.0 / std::log (10.0) * v);
            }
            float mx = -1e9f; for (float v : rep.envDb) mx = std::max (mx, v);
            for (auto& v : rep.envDb) v -= mx;
            formantsFromEnv (rep.envDb, rep.f1, rep.f2, rep.f3);
        }
        rep.ok = true;
        return true;
    }

    //==========================================================================
    // Verdict: plain words about the settings on this line, with bounded idempotent fixes.
    enum Issue { isNone = -1, isPitchFar = 0, isFormantFar, isSibHarsh, isPuppet, isAlike, isPeaks, isNoVoice, isQuiet, isCreature };

    struct VerdictLine
    {
        char text[120] {};
        int issue = isNone;
        bool note = false;            // a note (no problem to fix), not an issue
        int nFix = 0;
        FixTarget fix[3] {};
        char fixLabel[40] {};
    };
    struct Verdict
    {
        int state = -1;               // -1 no line yet, 0 BELIEVABLE, 1 N TO FIX, 2 BELIEVABLE + notes
        char headline[48] {};
        VerdictLine line[6];
        int n = 0;
    };

    struct VerdictRules
    {
        float pitchFarSt = 4.5f;      // |pitch| plus the take spread above this: "will sound processed"
        float pitchSafeSt = 4.0f;     // the fix brings it to this
        float formantFarPct = 22.0f, formantSafePct = 18.0f;
        float sibShiftPct = 6.0f;     // S moved up more than this (the S Follow share of the formant shift, plus tone)
        float sibSafeFollow = 10.0f;
        float puppetSt = 2.0f, puppetPct = 8.0f;
        float alikeVariation = 10.0f, alikeFix = 35.0f;
        float peakMarginDb = 2.0f;
        float noVoiceFraction = 0.15f, quietLufs = -45.0f;
    };

    inline Verdict verdict (const LineReport* rep, const float* p, const VerdictRules& R = VerdictRules{})
    {
        Verdict v;
        if (rep == nullptr || ! rep->ok) { std::snprintf (v.headline, sizeof (v.headline), "DROP A LINE"); return v; }
        const int ch = std::clamp ((int) std::lround (p[pCharacter]), 0, kNumCharacters - 1);
        const bool creature = kCharacters[ch].creature;
        // the "takes alike" fix raises Variation; the pitch and formant rules already count with it, so fixes do not fight
        const bool alike = p[pTakes] >= 2.0f && p[pVariation] < R.alikeVariation;
        const float var = (alike ? R.alikeFix : std::clamp (p[pVariation], 0.0f, 100.0f)) / 100.0f;
        const float spreadSt = var * kVarPitchSt, spreadF = var * kVarFormantPct;
        const float pitch = p[pPitch], form = p[pFormant];
        auto add = [&] (int issue, bool note) -> VerdictLine*
        {
            if (v.n >= 6) return nullptr;
            VerdictLine& l = v.line[v.n++]; l.issue = issue; l.note = note; return &l;
        };
        auto roundTo = [] (float x, float step) { return std::round (x / step) * step; };

        // pitch moved far
        const float pFar = std::abs (pitch) + spreadSt;
        if (pFar > R.pitchFarSt)
        {
            if (creature)
            {
                if (auto* l = add (isCreature, true))
                    std::snprintf (l->text, sizeof (l->text), "Pitch moved %.0f semitones: a creature, not a person (as %s means)", pFar, kCharacterNames[ch]);
            }
            else if (auto* l = add (isPitchFar, false))
            {
                std::snprintf (l->text, sizeof (l->text), "Pitch moved %.0f semitones: this will sound processed", pFar);
                const float lim = std::max (0.0f, R.pitchSafeSt - spreadSt);
                const float mag = std::floor (std::min (std::abs (pitch), lim) * 10.0f) / 10.0f;   // toward 0, 0.1 st steps
                l->nFix = 1; l->fix[0] = { pPitch, pitch < 0.0f ? -mag : mag };
                std::snprintf (l->fixLabel, sizeof (l->fixLabel), "Keep it believable");
            }
        }
        // formants moved far
        const float fFar = std::abs (form) + spreadF;
        if (fFar > R.formantFarPct && ! creature)
        {
            if (auto* l = add (isFormantFar, false))
            {
                std::snprintf (l->text, sizeof (l->text), "Formants moved %.0f %%: the voice starts to sound like another species", fFar);
                const float lim = std::max (0.0f, R.formantSafePct - spreadF);
                l->nFix = 1; l->fix[0] = { pFormant, std::clamp (roundTo (form, 0.5f), -std::floor (lim * 2.0f) / 2.0f, std::floor (lim * 2.0f) / 2.0f) };
                std::snprintf (l->fixLabel, sizeof (l->fixLabel), "Bring formants back");
            }
        }
        // harsh S: the share of the formant shift the S sounds follow, plus a bright tone
        if (rep->sibilants >= 1 && rep->sibilanceDb > -30.0f)
        {
            const float fUp = std::max (0.0f, form + spreadF);
            const float sShift = fUp * p[pSFollow] / 100.0f + std::max (0.0f, p[pTone]) * 0.04f;
            if (sShift > R.sibShiftPct)
                if (auto* l = add (isSibHarsh, false))
                {
                    std::snprintf (l->text, sizeof (l->text), "Sibilants are harsh at this formant shift (S moved up %.0f %%)", sShift);
                    // keep the tone, take the S out of the formant shift
                    const float room = std::max (0.0f, R.sibShiftPct - 1.0f - std::max (0.0f, p[pTone]) * 0.04f);
                    const float follow = fUp > 0.0f ? std::floor (std::min (R.sibSafeFollow, 100.0f * room / fUp)) : R.sibSafeFollow;
                    l->nFix = 1; l->fix[0] = { pSFollow, std::max (0.0f, std::min (p[pSFollow], follow)) };
                    if (std::max (0.0f, p[pTone]) * 0.04f > R.sibShiftPct - 1.0f) { l->fix[l->nFix++] = { pTone, std::floor ((R.sibShiftPct - 1.0f) / 0.04f) }; }
                    std::snprintf (l->fixLabel, sizeof (l->fixLabel), "Keep the S where it was");
                }
        }
        // pitch and formants opposite ways
        if (std::abs (pitch) >= R.puppetSt && std::abs (form) >= R.puppetPct && (pitch > 0) != (form > 0))
            if (auto* l = add (isPuppet, false))
            {
                std::snprintf (l->text, sizeof (l->text), pitch < 0 ? "Pitch goes down while the formants go up: it sounds like a puppet"
                                                                  : "Pitch goes up while the formants go down: it sounds like a puppet");
                l->nFix = 1; l->fix[0] = { pFormant, std::clamp (roundTo (3.0f * pitch, 0.5f), -R.formantSafePct, R.formantSafePct) };
                std::snprintf (l->fixLabel, sizeof (l->fixLabel), "Move formants with the pitch");
            }
        // takes alike
        if (alike)
            if (auto* l = add (isAlike, false))
            {
                std::snprintf (l->text, sizeof (l->text), "The takes are nearly the same: a crowd of them will sound doubled");
                l->nFix = 1; l->fix[0] = { pVariation, R.alikeFix };
                std::snprintf (l->fixLabel, sizeof (l->fixLabel), "Vary the takes");
            }
        // peaks against the ceiling (input-side numbers: loudness is matched, so the line's peak + Output)
        if (rep->peakDb + p[pOutput] > p[pCeiling] + R.peakMarginDb)
            if (auto* l = add (isPeaks, false))
            {
                std::snprintf (l->text, sizeof (l->text), "Peaks will hit the ceiling by %.0f dB: the limiter will squash them", rep->peakDb + p[pOutput] - p[pCeiling]);
                l->nFix = 1; l->fix[0] = { pOutput, std::clamp (std::floor ((p[pCeiling] - rep->peakDb) * 2.0f) / 2.0f, -12.0f, p[pOutput]) };
                std::snprintf (l->fixLabel, sizeof (l->fixLabel), "Turn the output down");
            }
        // notes about the line itself
        if (rep->voicedFraction < R.noVoiceFraction)
            if (auto* l = add (isNoVoice, true))
                std::snprintf (l->text, sizeof (l->text), "Little voiced speech found (whisper or noise): pitch and formants will change little");
        if (rep->lufs < R.quietLufs)
            if (auto* l = add (isQuiet, true))
                std::snprintf (l->text, sizeof (l->text), "The line is very quiet (%.0f LUFS): quiet words may be missed", rep->lufs);

        int issues = 0, notes = 0;
        for (int i = 0; i < v.n; ++i) (v.line[i].note ? notes : issues)++;
        if (issues > 0) { v.state = 1; std::snprintf (v.headline, sizeof (v.headline), issues == 1 ? "1 TO FIX" : "%d TO FIX", issues); }
        else if (notes > 0) { v.state = 2; std::snprintf (v.headline, sizeof (v.headline), notes == 1 ? "BELIEVABLE, 1 NOTE" : "BELIEVABLE, %d NOTES", notes); }
        else { v.state = 0; std::snprintf (v.headline, sizeof (v.headline), "BELIEVABLE"); }
        // a creature that is otherwise fine reads as such
        if (v.state != 1 && creature) std::snprintf (v.headline, sizeof (v.headline), notes > 0 ? "A CREATURE, %d NOTE%s" : "A CREATURE", notes, notes == 1 ? "" : "S");
        return v;
    }
}
