#pragma once

// Aether engine: a live, formant-aware pitch shifter (plain C++, no JUCE).
//
// Method (Laroche-Dolson peak shifting, extended with ideas from Signalsmith Stretch):
//  * STFT, Hann analysis and synthesis, 4x overlap (8x at Ultra). Latency = one frame.
//  * Spectral peaks are found in the mid (L+R) spectrum when Stereo Link is on, else per channel.
//  * Each peak's true frequency comes from the phase advance between frames. The peak and its
//    region of influence move by whole bins to the shifted frequency; the region is rotated by
//    the phase the peak must have there (its previous output phase plus hop * shifted frequency).
//    Tracked peaks therefore keep vertical (between-bin) and horizontal (frame to frame) phase
//    coherence: no phasiness, no beating.
//  * The same rotation is applied to L and R, so inter-channel phase differences survive.
//  * Transients: when spectral flux jumps, peak phases are reset to the input's own, so the hit
//    keeps its shape (Transient Focus sets how readily).
//  * Tonality Limit: above a corner frequency the spectrum passes 1:1 (cymbals, air, sibilance).
//  * Formants: a true-envelope (iterated cepstral) envelope of the input; the shifted spectrum
//    gets the gain that puts the formants where Formant Lock / Formant says.
//  * Two real channels are transformed with one complex FFT.
// No allocation after prepare(). Dry/wet is time aligned (the dry path has the same latency).

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace aether
{
    struct Params
    {
        float semitones = 0.0f;     // -24..24
        float cents = 0.0f;         // -100..100
        float formant = 0.0f;       // -12..12 semitones
        bool formantLock = false;   // keep the original formants (else they follow the pitch, like a tape)
        float tonalityHz = 8000.0f; // above this the spectrum is left alone
        float transient = 0.7f;     // 0..1
        float weight = 0.0f;        // 0..1: low end added back when pitching down
        float punch = 0.0f;         // 0..1: extra low-end punch on hits when pitching down
        bool link = true;           // keep the stereo image
        float mix = 1.0f;           // 0..1
        int quality = 1;            // 0 Live, 1 Balanced, 2 Ultra
    };

    class Engine
    {
    public:
        static constexpr int kMaxN = 8192;

        void prepare (double sampleRate)
        {
            sr = sampleRate > 8000.0 ? sampleRate : 48000.0;
            if (ring[0].empty())
            {
                for (auto& r : ring) r.assign ((size_t) kMaxN * 4, 0.0f);
                for (auto& r : dry) r.assign ((size_t) kMaxN * 4, 0.0f);
                for (auto& r : acc) r.assign ((size_t) kMaxN * 4, 0.0f);
                z.assign ((size_t) kMaxN, Cx());
                xl.assign ((size_t) kMaxN / 2 + 2, Cx()); xr = xl; yl = xl; yr = xl;
                for (auto& g : grp)
                {
                    g.a.assign ((size_t) kMaxN / 2 + 2, Cx());
                    g.prevAng.assign ((size_t) kMaxN / 2 + 2, 0.0f);
                    g.prevMag = g.prevAng; g.mag = g.prevAng; g.ang = g.prevAng; g.outMag = g.prevAng;
                    g.env = g.prevAng; g.gain = g.prevAng; g.logm = g.prevAng;
                    g.peaks.assign ((size_t) kMaxN / 4 + 2, Peak());
                    g.prevPeaks = g.peaks;
                }
                cep.assign ((size_t) kMaxN, Cx());
                cepT.assign ((size_t) kMaxN / 2 + 2, 0.0f);
            }
            configure (cur.quality, true);
            reset();
        }

        void reset()
        {
            for (auto& r : ring) std::fill (r.begin(), r.end(), 0.0f);
            for (auto& r : dry) std::fill (r.begin(), r.end(), 0.0f);
            for (auto& r : acc) std::fill (r.begin(), r.end(), 0.0f);
            for (auto& g : grp)
            {
                std::fill (g.prevAng.begin(), g.prevAng.end(), 0.0f);
                std::fill (g.prevMag.begin(), g.prevMag.end(), 0.0f);
                g.nPrev = 0; g.fluxAvg = 0.0f;
            }
            wp = 0; counter = 0;
            ratioSm = formantSm = 1.0f; mixSm = cur.mix;
        }

        void set (const Params& p)
        {
            const int q = std::clamp (p.quality, 0, 2);
            if (q != cur.quality) { cur.quality = q; configure (q, false); reset(); }
            cur = p; cur.quality = q;
            cur.semitones = std::clamp (cur.semitones, -24.0f, 24.0f);
            cur.cents = std::clamp (cur.cents, -100.0f, 100.0f);
            cur.formant = std::clamp (cur.formant, -12.0f, 12.0f);
            cur.mix = std::clamp (cur.mix, 0.0f, 1.0f);
            ratioT = std::pow (2.0f, (cur.semitones + cur.cents * 0.01f) / 12.0f);
            formantT = std::pow (2.0f, cur.formant / 12.0f);
        }

        int latency() const { return N; }

        inline void process (float inL, float inR, float& outL, float& outR)
        {
            if (! std::isfinite (inL)) inL = 0.0f;
            if (! std::isfinite (inR)) inR = 0.0f;
            const size_t m = (size_t) kMaxN * 4 - 1;
            ring[0][wp & m] = inL; ring[1][wp & m] = inR;
            dry[0][wp & m] = inL;  dry[1][wp & m] = inR;
            ++wp;
            if (++counter >= hop) { counter = 0; frame(); }
            const size_t rp = (wp - 1 - (size_t) N) & m;   // the sample that is final now: exactly N samples late
            const float wl = acc[0][rp], wr = acc[1][rp];
            acc[0][rp] = 0.0f; acc[1][rp] = 0.0f;
            mixSm += (cur.mix - mixSm) * 0.002f;
            const float dl = dry[0][rp], dr = dry[1][rp];
            outL = dl + mixSm * (wl - dl);
            outR = dr + mixSm * (wr - dr);
        }

        // for the editor: what the engine is doing now
        float ratio() const { return ratioSm; }
        float transientAmount() const { return transientView; }

    private:
        struct Cx { float re = 0.0f, im = 0.0f; };
        struct Peak { int k = 0; float syn = 0.0f; };
        struct Group
        {
            std::vector<Cx> a;
            std::vector<float> prevAng, prevMag, mag, ang, outMag, env, gain, logm;
            std::vector<Peak> peaks, prevPeaks;
            int nPeaks = 0, nPrev = 0;
            float fluxAvg = 0.0f;
        };

        static constexpr float kPi = 3.14159265358979f;

        void configure (int q, bool first)
        {
            (void) first;
            const int scale = sr >= 88200.0 ? 2 : 1;
            N = (q == 0 ? 1024 : q == 1 ? 2048 : 4096) * scale;
            ov = q == 2 ? 8 : 4;
            hop = N / ov;
            K = N / 2;
            win.assign ((size_t) N, 0.0f);
            for (int i = 0; i < N; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * kPi * (float) i / (float) N);
            norm = 1.0f / ((float) N * (float) ov * 0.375f);
            // twiddles
            tw.assign ((size_t) N / 2, Cx());
            for (int i = 0; i < N / 2; ++i) { const float a = -2.0f * kPi * (float) i / (float) N; tw[(size_t) i] = { std::cos (a), std::sin (a) }; }
            rev.assign ((size_t) N, 0);
            int lg = 0; while ((1 << lg) < N) ++lg;
            for (int i = 0; i < N; ++i) { int r = 0; for (int b = 0; b < lg; ++b) if (i & (1 << b)) r |= 1 << (lg - 1 - b); rev[(size_t) i] = r; }
            lifterQ = std::clamp ((int) (sr / 220.0), 8, N / 4);
        }

        // in-place complex FFT of size N (inverse = conjugate trick)
        void fft (Cx* d, bool inverse)
        {
            if (inverse) for (int i = 0; i < N; ++i) d[i].im = -d[i].im;
            for (int i = 0; i < N; ++i) { const int j = rev[(size_t) i]; if (j > i) std::swap (d[i], d[j]); }
            for (int len = 2; len <= N; len <<= 1)
            {
                const int half = len >> 1, step = N / len;
                for (int i = 0; i < N; i += len)
                    for (int j = 0, t = 0; j < half; ++j, t += step)
                    {
                        const Cx w = tw[(size_t) t];
                        Cx& u = d[i + j]; Cx& v = d[i + j + half];
                        const float vr = v.re * w.re - v.im * w.im, vi = v.re * w.im + v.im * w.re;
                        v.re = u.re - vr; v.im = u.im - vi;
                        u.re += vr; u.im += vi;
                    }
            }
            if (inverse) for (int i = 0; i < N; ++i) d[i].im = -d[i].im;
        }

        static float wrap (float x) { return x - 2.0f * kPi * std::floor ((x + kPi) / (2.0f * kPi)); }

        // smooth log-magnitudes (k = 0..K) with an iterated cepstral "true envelope"
        void trueEnvelope (Group& g)
        {
            const int iters = 3;
            for (int k = 0; k <= K; ++k) g.env[(size_t) k] = g.logm[(size_t) k];
            for (int it = 0; it <= iters; ++it)
            {
                if (it > 0) for (int k = 0; k <= K; ++k) g.env[(size_t) k] = std::max (g.logm[(size_t) k], cepT[(size_t) k]);
                for (int k = 0; k <= K; ++k) { cep[(size_t) k] = { g.env[(size_t) k], 0.0f }; if (k > 0 && k < K) cep[(size_t) (N - k)] = { g.env[(size_t) k], 0.0f }; }
                fft (cep.data(), true);                       // cepstrum (scaled by N)
                const float s = 1.0f / (float) N;
                for (int n = 0; n < N; ++n)
                {
                    const int q = n <= N / 2 ? n : N - n;
                    float l = 0.0f;
                    if (q < lifterQ) l = 1.0f; else if (q < lifterQ * 3 / 2) l = 0.5f + 0.5f * std::cos (kPi * (float) (q - lifterQ) / (float) (lifterQ / 2));
                    cep[(size_t) n].re *= s * l; cep[(size_t) n].im = 0.0f;
                }
                fft (cep.data(), false);
                for (int k = 0; k <= K; ++k) cepT[(size_t) k] = cep[(size_t) k].re;
            }
            for (int k = 0; k <= K; ++k) g.env[(size_t) k] = cepT[(size_t) k];
        }

        void frame()
        {
            const size_t m = (size_t) kMaxN * 4 - 1;
            // smooth the pitch and formant ratios per frame (a glide of a few frames)
            ratioSm += (ratioT - ratioSm) * 0.35f;
            formantSm += (formantT - formantSm) * 0.35f;
            if (std::fabs (ratioSm - ratioT) < 1.0e-5f) ratioSm = ratioT;
            if (std::fabs (formantSm - formantT) < 1.0e-5f) formantSm = formantT;

            // two real channels, one FFT
            for (int n = 0; n < N; ++n)
            {
                const size_t i = (wp - (size_t) N + (size_t) n) & m;
                z[(size_t) n] = { ring[0][i] * win[(size_t) n], ring[1][i] * win[(size_t) n] };
            }
            fft (z.data(), false);
            for (int k = 0; k <= K; ++k)
            {
                const Cx a = z[(size_t) k], b = z[(size_t) ((N - k) % N)];
                xl[(size_t) k] = { 0.5f * (a.re + b.re), 0.5f * (a.im - b.im) };
                xr[(size_t) k] = { 0.5f * (a.im + b.im), -0.5f * (a.re - b.re) };
            }

            const bool ident = std::fabs (ratioSm - 1.0f) < 1.0e-4f && std::fabs (formantSm - 1.0f) < 1.0e-4f;
            if (ident)
            {
                yl = xl; yr = xr;
                // keep the phase and level history current so a later shift starts clean
                for (int c = 0; c < (cur.link ? 1 : 2); ++c)
                {
                    Group& g = grp[(size_t) c];
                    for (int k = 0; k <= K; ++k)
                    {
                        const Cx a = cur.link ? Cx { xl[(size_t) k].re + xr[(size_t) k].re, xl[(size_t) k].im + xr[(size_t) k].im } : (c == 0 ? xl[(size_t) k] : xr[(size_t) k]);
                        g.prevAng[(size_t) k] = std::atan2 (a.im, a.re);
                        g.prevMag[(size_t) k] = std::sqrt (a.re * a.re + a.im * a.im);
                    }
                    g.nPrev = 0;
                }
            }
            else
            {
                const int groups = cur.link ? 1 : 2;
                for (int c = 0; c < groups; ++c)
                {
                    Group& g = grp[(size_t) c];
                    for (int k = 0; k <= K; ++k)
                    {
                        if (cur.link) g.a[(size_t) k] = { xl[(size_t) k].re + xr[(size_t) k].re, xl[(size_t) k].im + xr[(size_t) k].im };
                        else g.a[(size_t) k] = c == 0 ? xl[(size_t) k] : xr[(size_t) k];
                    }
                    shiftGroup (g, c, groups);
                }
            }

            // back to time: Z = YL + j YR with Hermitian halves
            for (int k = 0; k <= K; ++k)
            {
                Cx a = yl[(size_t) k], b = yr[(size_t) k];
                if (k == 0 || k == K) { a.im = 0.0f; b.im = 0.0f; }
                z[(size_t) k] = { a.re - b.im, a.im + b.re };
                if (k > 0 && k < K) z[(size_t) (N - k)] = { a.re + b.im, -a.im + b.re };
            }
            fft (z.data(), true);
            for (int n = 0; n < N; ++n)
            {
                const size_t i = (wp - (size_t) N + (size_t) n) & m;
                const float w = win[(size_t) n] * norm;
                acc[0][i] += z[(size_t) n].re * w;
                acc[1][i] += z[(size_t) n].im * w;
            }
        }

        // Moves one group's peaks and regions; writes yl / yr (group 0 owns L, in unlinked mode group 1 owns R).
        void shiftGroup (Group& g, int index, int groups)
        {
            const float binHz = (float) (sr / N);
            const float omegaBin = 2.0f * kPi / (float) N;
            float maxMag = 0.0f, sumMag = 0.0f, flux = 0.0f;
            for (int k = 0; k <= K; ++k)
            {
                const float mg = std::sqrt (g.a[(size_t) k].re * g.a[(size_t) k].re + g.a[(size_t) k].im * g.a[(size_t) k].im);
                g.mag[(size_t) k] = mg;
                g.ang[(size_t) k] = std::atan2 (g.a[(size_t) k].im, g.a[(size_t) k].re);
                maxMag = std::max (maxMag, mg); sumMag += mg;
                flux += std::max (0.0f, std::sqrt (mg) - std::sqrt (g.prevMag[(size_t) k]));
            }
            float fl = 0.0f;
            { float base = 0.0f; for (int k = 0; k <= K; ++k) base += std::sqrt (g.mag[(size_t) k]); fl = flux / (base + 1.0e-9f); }
            bool transient = false;
            if (cur.transient > 0.0f && fl > 0.18f && fl > g.fluxAvg * (4.5f - 3.0f * cur.transient)) transient = true;
            g.fluxAvg += 0.15f * (fl - g.fluxAvg);
            transientView = std::max (transientView * 0.9f, transient ? 1.0f : 0.0f);

            // peaks
            const float thr = std::max (maxMag * 1.0e-3f, 1.0e-7f * (float) N);
            g.nPeaks = 0;
            for (int k = 2; k < K - 1 && g.nPeaks < (int) g.peaks.size(); ++k)
            {
                const float v = g.mag[(size_t) k];
                if (v > thr && v > g.mag[(size_t) k - 1] && v >= g.mag[(size_t) k + 1])
                {
                    // a real partial, not a window sidelobe: not far below its louder neighbours (four bins either side)
                    float near = v;
                    for (int d = -4; d <= 4; ++d) { const int j = k + d; if (j >= 0 && j <= K) near = std::max (near, g.mag[(size_t) j]); }
                    if (v > 0.1f * near) g.peaks[(size_t) g.nPeaks++].k = k;
                }
            }

            const float ratio = ratioSm;
            const float target = cur.formantLock ? formantSm : ratio * formantSm;
            const bool doFormant = std::fabs (std::log (target / ratio)) > 1.0e-3f;
            const int kLim = std::clamp ((int) (cur.tonalityHz / binHz), 4, K);
            const int fade = std::min (16, std::max (2, kLim / 2));

            auto outSpec = [&] (int ch, std::vector<Cx>& dst) { dst = ch == 0 ? xl : xr; };
            // start with the untouched spectrum (above the tonality limit it is the output)
            const bool both = groups == 1;
            for (int k = 0; k <= K; ++k) { g.outMag[(size_t) k] = -1.0f; }
            std::vector<Cx>& oa = index == 0 ? yl : yr;
            std::vector<Cx>& ob = yr;
            // shifted spectrum goes in the target arrays; fill below
            std::fill (oa.begin(), oa.begin() + K + 1, Cx());
            if (both) std::fill (ob.begin(), ob.begin() + K + 1, Cx());
            const std::vector<Cx>& sa = index == 0 ? xl : xr;
            const std::vector<Cx>& sb = xr;

            int jPrev = 0;
            for (int pi = 0; pi < g.nPeaks; ++pi)
            {
                const int kp = g.peaks[(size_t) pi].k;
                const float wk = omegaBin * (float) kp;
                const float dphi = wrap (g.ang[(size_t) kp] - g.prevAng[(size_t) kp] - wk * (float) hop);
                const float omega = wk + dphi / (float) hop;                   // true frequency, rad per sample
                int kt = (int) std::lround (omega * ratio / omegaBin);
                kt = std::clamp (kt, -4 * K, 4 * K);
                // match with a peak of the last frame
                bool matched = false; float syn = 0.0f;
                while (jPrev + 1 < g.nPrev && std::abs (g.prevPeaks[(size_t) jPrev + 1].k - kp) <= std::abs (g.prevPeaks[(size_t) jPrev].k - kp)) ++jPrev;
                if (g.nPrev > 0 && std::abs (g.prevPeaks[(size_t) jPrev].k - kp) <= 2) { matched = true; syn = g.prevPeaks[(size_t) jPrev].syn; }
                float theta;
                if (! matched || transient) theta = g.ang[(size_t) kp];
                else theta = wrap (syn + omega * ratio * (float) hop);
                g.peaks[(size_t) pi].syn = theta;
                const float rot = theta - g.ang[(size_t) kp];
                const float cr = std::cos (rot), sr_ = std::sin (rot);
                const int lo = pi == 0 ? 0 : (g.peaks[(size_t) pi - 1].k + kp + 1) / 2;
                const int hi = pi == g.nPeaks - 1 ? K : (kp + g.peaks[(size_t) pi + 1].k) / 2;
                for (int s = lo; s <= hi; ++s)
                {
                    const int d = kt + (s - kp);
                    if (d < 0 || d > K) continue;
                    if (g.mag[(size_t) s] < g.outMag[(size_t) d]) continue;
                    g.outMag[(size_t) d] = g.mag[(size_t) s];
                    const Cx a = sa[(size_t) s];
                    oa[(size_t) d] = { a.re * cr - a.im * sr_, a.re * sr_ + a.im * cr };
                    if (both) { const Cx b = sb[(size_t) s]; ob[(size_t) d] = { b.re * cr - b.im * sr_, b.re * sr_ + b.im * cr }; }
                }
            }
            // remember for the next frame
            for (int k = 0; k <= K; ++k) { g.prevAng[(size_t) k] = g.ang[(size_t) k]; g.prevMag[(size_t) k] = g.mag[(size_t) k]; }
            std::swap (g.peaks, g.prevPeaks); g.nPrev = g.nPeaks;

            // formants
            if (doFormant)
            {
                for (int k = 0; k <= K; ++k) g.logm[(size_t) k] = std::log (g.mag[(size_t) k] + 1.0e-6f * (float) N * 0.01f + 1.0e-9f);
                trueEnvelope (g);
                auto env = [&] (float pos) { pos = std::clamp (pos, 0.0f, (float) K - 1.001f); const int i = (int) pos; const float f = pos - (float) i; return g.env[(size_t) i] + f * (g.env[(size_t) i + 1] - g.env[(size_t) i]); };
                for (int k = 0; k <= K; ++k)
                {
                    float gl = env ((float) k / target) - env ((float) k / ratio);
                    gl = std::clamp (gl, -2.3f, 2.3f);              // +-20 dB
                    const float gn = std::exp (gl);
                    oa[(size_t) k].re *= gn; oa[(size_t) k].im *= gn;
                    if (both) { ob[(size_t) k].re *= gn; ob[(size_t) k].im *= gn; }
                }
            }
            // pitching down thins the low end and softens hits: Weight adds a low shelf (up to +9 dB at -12 st or more, below
            // about 200 Hz), Punch lifts the lows of a frame that holds a hit (up to +6 dB)
            if (ratio < 0.999f && (cur.weight > 0.0f || cur.punch > 0.0f))
            {
                const float drop = std::clamp (-12.0f * std::log2 (ratio) / 12.0f, 0.0f, 2.0f);
                const float shelfDb = cur.weight * 9.0f * std::min (1.0f, drop);
                const float punchDb = transient ? cur.punch * 6.0f * std::min (1.0f, drop * 2.0f) : 0.0f;
                const int kHi = std::min (K, (int) (800.0f / binHz));
                for (int k = 1; k <= kHi; ++k)
                {
                    const float f = (float) k * binHz;
                    const float sh = std::clamp (std::log2 (400.0f / f) * 0.5f, 0.0f, 1.0f);          // 1 below 100 Hz, 0 at 400 Hz and up
                    const float pu = std::clamp (std::log2 (800.0f / f) * 0.5f, 0.0f, 1.0f);          // 1 below 200 Hz, 0 at 800 Hz
                    const float gn = std::pow (10.0f, (shelfDb * sh + punchDb * pu) / 20.0f);
                    oa[(size_t) k].re *= gn; oa[(size_t) k].im *= gn;
                    if (both) { ob[(size_t) k].re *= gn; ob[(size_t) k].im *= gn; }
                }
            }
            // above the tonality limit: the original spectrum
            for (int k = 0; k <= K; ++k)
            {
                const float w = k >= kLim ? 0.0f : k <= kLim - fade ? 1.0f : (float) (kLim - k) / (float) fade;
                if (w >= 1.0f) continue;
                oa[(size_t) k] = { oa[(size_t) k].re * w + sa[(size_t) k].re * (1.0f - w), oa[(size_t) k].im * w + sa[(size_t) k].im * (1.0f - w) };
                if (both) ob[(size_t) k] = { ob[(size_t) k].re * w + sb[(size_t) k].re * (1.0f - w), ob[(size_t) k].im * w + sb[(size_t) k].im * (1.0f - w) };
            }
            (void) outSpec;
        }

        double sr = 48000.0;
        int N = 2048, ov = 4, hop = 512, K = 1024, lifterQ = 218;
        float norm = 1.0f;
        Params cur;
        float ratioT = 1.0f, ratioSm = 1.0f, formantT = 1.0f, formantSm = 1.0f, mixSm = 1.0f, transientView = 0.0f;
        size_t wp = 0; int counter = 0;
        std::vector<float> ring[2], dry[2], acc[2], win, cepT;
        std::vector<Cx> z, xl, xr, yl, yr, cep, tw;
        std::vector<int> rev;
        Group grp[2];
    };
}
