#pragma once

// Sir Longbody: the time-stretch library (plain C++, no JUCE).
//
// Length changes, pitch doesn't. The sound is read in advance (it is captured
// or dropped, then stretched offline), so nothing here has to be real time:
//
//   analyse()   once per sound: onsets, a tonal / percussive split (HPSS),
//               a pitch track (YIN, the same tracker Lich uses).
//   renderStretch()   once per setting:
//     - Time map: attacks are copied in at 1x, only what is held between
//       them is stretched (the stretch is adjusted so the whole sound still
//       comes out Stretch x as long).
//     - Tonal part: phase-locked phase vocoder (identity phase locking), with
//       phase reset on the attacks, in two window sizes (long for the lows,
//       short for the highs) joined at a power-complementary crossover. The
//       phase advance is shared by both channels so the stereo image holds.
//     - Percussive part: grains re-placed along the same time map.
//     - Single voice: pitch-synchronous grains (WSOLA with grains of two
//       periods), blended in by the pitch confidence.
//     - Smear: scatters the phases (and the grain positions) toward random.
//     - Wag: a speed wobble in the time map, and a sway left and right with a
//       swell in level (so it is heard on a held note too, where a speed wobble alone is not).
//
// The audition and the dragged file both play the finished render, so they
// match sample for sample.

#include "SkDsp.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <complex>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <vector>

namespace slb
{
    using cd = std::complex<double>;

    //==========================================================================
    // A plain radix-2 FFT with cached tables (thread safe: tables are const).
    class Fft
    {
    public:
        explicit Fft (int size) : n (size)
        {
            int l = 0; while ((1 << l) < n) ++l;
            rev.resize ((size_t) n);
            for (int i = 0; i < n; ++i) { int r = 0; for (int b = 0; b < l; ++b) if (i & (1 << b)) r |= 1 << (l - 1 - b); rev[(size_t) i] = r; }
            tw.resize ((size_t) (n / 2));
            for (int i = 0; i < n / 2; ++i) tw[(size_t) i] = cd (std::cos (-sk::twoPi * i / n), std::sin (-sk::twoPi * i / n));
        }
        int size() const { return n; }

        void forward (cd* a) const { run (a, false); }
        void inverse (cd* a) const { run (a, true); const double s = 1.0 / n; for (int i = 0; i < n; ++i) a[i] *= s; }

        static const Fft& get (int size)
        {
            static std::mutex m;
            static std::map<int, std::unique_ptr<Fft>> cache;
            const std::lock_guard<std::mutex> lock (m);
            auto& p = cache[size];
            if (! p) p = std::make_unique<Fft> (size);
            return *p;
        }

    private:
        void run (cd* a, bool inv) const
        {
            for (int i = 0; i < n; ++i) { const int j = rev[(size_t) i]; if (j > i) std::swap (a[i], a[j]); }
            for (int len = 2; len <= n; len <<= 1)
            {
                const int half = len >> 1, step = n / len;
                for (int i = 0; i < n; i += len)
                    for (int k = 0; k < half; ++k)
                    {
                        cd w = tw[(size_t) (k * step)];
                        if (inv) w = std::conj (w);
                        const cd u = a[i + k], v = a[i + k + half] * w;
                        a[i + k] = u + v;
                        a[i + k + half] = u - v;
                    }
            }
        }
        int n;
        std::vector<int> rev;
        std::vector<cd> tw;
    };

    inline std::vector<double> hannWindow (int n)
    {
        std::vector<double> w ((size_t) n);
        for (int i = 0; i < n; ++i) w[(size_t) i] = 0.5 - 0.5 * std::cos (sk::twoPi * i / n);
        return w;
    }

    inline double wrapPi (double x) { return x - sk::twoPi * std::floor ((x + sk::pi) / sk::twoPi); }

    //==========================================================================
    // YIN pitch tracker on a decimated (about 12 kHz) copy, 55 to 700 Hz.
    // Ported from Lich (LichDsp.h) so the stretcher and Lich agree on pitch.
    struct PitchTracker
    {
        static constexpr int kBuf = 2048, kMaxLag = 480;

        void prepare (double sr)
        {
            M = std::max (1, (int) std::lround (sr / 12000.0));
            dsr = sr / M;
            tMin = std::max (2, (int) std::floor (dsr / 700.0));
            tMax = std::min (kMaxLag, (int) std::ceil (dsr / 55.0));
            W = tMax;
            aa1.lowpass (sr, 1400.0); aa2.lowpass (sr, 1400.0);
            reset();
        }
        void reset()
        {
            buf.fill (0.0f); pos = cnt = hop = 0;
            aa1.reset(); aa2.reset();
            f0 = 120.0; lf = std::log (120.0); conf = 0.0; voiced = false;
        }
        int samplesPerHop() const { return M * kHop; }

        // true when a new f0 / conf / voiced is ready
        inline bool push (double x)
        {
            const double y = aa2.process (aa1.process (x));
            if (++cnt < M) return false;
            cnt = 0;
            buf[(size_t) pos] = (float) y;
            pos = (pos + 1) & (kBuf - 1);
            if (++hop >= kHop) { hop = 0; analyse(); return true; }
            return false;
        }

        static constexpr int kHop = 96;   // decimated samples per result (8 ms at 12 kHz)
        double f0 = 120.0, conf = 0.0;
        bool voiced = false;

    private:
        void analyse()
        {
            const int n = W + tMax;
            for (int i = 0; i < n; ++i) s[(size_t) i] = buf[(size_t) ((pos - n + i) & (kBuf - 1))];
            double e = 0.0;
            for (int j = 0; j < W; ++j) e += s[(size_t) j] * s[(size_t) j];
            if (e / W < 2.0e-6) { voiced = false; conf = 0.0; return; }

            double run = 0.0;
            d[0] = 1.0;
            for (int t = 1; t <= tMax; ++t)
            {
                double acc = 0.0;
                for (int j = 0; j < W; ++j) { const double q = s[(size_t) j] - s[(size_t) (j + t)]; acc += q * q; }
                run += acc;
                d[(size_t) t] = run > 0.0 ? acc * t / run : 1.0;
            }
            int best = -1;
            for (int t = tMin; t < tMax; ++t)
                if (d[(size_t) t] < 0.15)
                {
                    while (t + 1 < tMax && d[(size_t) (t + 1)] < d[(size_t) t]) ++t;
                    best = t;
                    break;
                }
            if (best < 0)
            {
                double m = 1.0e9;
                for (int t = tMin; t < tMax; ++t) if (d[(size_t) t] < m) { m = d[(size_t) t]; best = t; }
            }
            double tt = best;
            if (best > tMin && best < tMax - 1)
            {
                const double a = d[(size_t) (best - 1)], b = d[(size_t) best], c = d[(size_t) (best + 1)];
                const double den = a - 2.0 * b + c;
                if (den > 1.0e-12) tt += sk::clampd (0.5 * (a - c) / den, -0.5, 0.5);
            }
            const double dm = d[(size_t) best];
            conf = sk::clampd (1.0 - dm, 0.0, 1.0);
            voiced = dm < 0.25;
            if (voiced)
            {
                const double l = std::log (dsr / tt);
                lf += (l - lf) * (std::abs (l - lf) > 0.4 ? 1.0 : 0.6);
                f0 = std::exp (lf);
            }
        }

        int M = 4, tMin = 17, tMax = 219, W = 219, pos = 0, cnt = 0, hop = 0;
        double dsr = 12000.0, lf = 4.8;
        sk::Biquad aa1, aa2;
        std::array<float, kBuf> buf {};
        std::array<double, 2 * kMaxLag + 2> s {};
        std::array<double, kMaxLag + 2> d {};
    };

    //==========================================================================
    // What is read from the sound once (it only depends on the sound).
    struct Analysis
    {
        int n = 0;
        double sr = 48000.0;
        std::vector<float> tL, tR;          // the tonal part (HPSS), both channels
        std::vector<int> onsets;            // where the attacks start (samples, a few ms before the hit)
        int pitchHop = 1;                   // samples per pitch result
        std::vector<float> f0;              // Hz per pitch result (0 = unvoiced)
        std::vector<float> voice;           // 0..1 per pitch result: how much this is a single clear voice
        double voiceScore = 0.0;            // 0..1 for the whole sound: is it one clear pitched voice?
    };

    namespace detail
    {
        inline double medianOf (float* v, int n)
        {
            std::nth_element (v, v + n / 2, v + n);
            return v[n / 2];
        }
    }

    // Returns null if cancelled.
    inline std::shared_ptr<const Analysis> analyse (const float* L, const float* R, int n, double sr, const std::atomic<bool>& cancel)
    {
        auto A = std::make_shared<Analysis>();
        A->n = n; A->sr = sr;
        A->tL.assign (L, L + n);
        A->tR.assign (R, R + n);
        if (n < 4096) { A->pitchHop = 1024; return A; }

        // ---------------- STFT of the mid, and the HPSS split ----------------
        const int N = std::max (512, sk::nextPow2 ((int) (sr * 0.0426)));   // 2048 at 48 kHz
        const int hop = N / 4, K = N / 2 + 1;
        const int T = (n + hop - 1) / hop + 3;                  // frame t starts at (t - 3) * hop
        const auto& fft = Fft::get (N);
        const auto win = hannWindow (N);
        std::vector<float> M ((size_t) T * K), H ((size_t) T * K);
        std::vector<cd> z ((size_t) N);

        auto loadFrame = [&] (int t)
        {
            const int s0 = (t - 3) * hop;
            for (int i = 0; i < N; ++i)
            {
                const int j = s0 + i;
                const double w = win[(size_t) i];
                z[(size_t) i] = (j >= 0 && j < n) ? cd (L[j] * w, R[j] * w) : cd (0.0, 0.0);
            }
            fft.forward (z.data());
        };

        const double magScale = 4.0 / N;
        for (int t = 0; t < T; ++t)
        {
            if ((t & 31) == 0 && cancel.load()) return nullptr;
            loadFrame (t);
            for (int k = 0; k < K; ++k)
            {
                const cd zk = z[(size_t) k], zn = std::conj (z[(size_t) ((N - k) & (N - 1))]);
                const cd xl = 0.5 * (zk + zn), xr = cd (0.0, -0.5) * (zk - zn);
                M[(size_t) t * K + k] = (float) (std::abs (0.5 * (xl + xr)) * magScale);
            }
        }

        // ---- onsets: spectral flux of the log-compressed mid, adaptive threshold ----
        {
            const int kTop = std::min (K - 1, (int) (10000.0 / sr * N));
            std::vector<double> flux ((size_t) T, 0.0);
            for (int t = 1; t < T; ++t)
            {
                double f = 0.0;
                for (int k = 1; k <= kTop; ++k)
                {
                    const double a = std::log1p (400.0 * M[(size_t) t * K + k]), b = std::log1p (400.0 * M[(size_t) (t - 1) * K + k]);
                    if (a > b) f += a - b;
                }
                flux[(size_t) t] = f;
            }
            std::vector<double> sorted (flux.begin(), flux.end());
            std::sort (sorted.begin(), sorted.end());
            const double p90 = sorted[(size_t) ((double) sorted.size() * 0.9)];
            const int minGap = std::max (1, (int) (0.06 * sr / hop));
            int last = -1000;
            for (int t = 2; t < T - 2; ++t)
            {
                const double v = flux[(size_t) t];
                if (v < flux[(size_t) t - 1] || v < flux[(size_t) t + 1] || v < flux[(size_t) t - 2] || v < flux[(size_t) t + 2]) continue;
                double mean = 0.0, sq = 0.0; int c = 0;
                for (int u = std::max (1, t - 10); u <= std::min (T - 1, t + 10); ++u) { mean += flux[(size_t) u]; sq += flux[(size_t) u] * flux[(size_t) u]; ++c; }
                mean /= c;
                const double sd = std::sqrt (std::max (0.0, sq / c - mean * mean));
                if (v < mean + 1.4 * sd + 0.02 * p90 || v < 0.25 * p90 || v < 1.5) continue;
                if (t - last < minGap) continue;
                if ((t - 3) * hop + N > n - (int) (0.02 * sr))
                {   // a held sound that stops spreads over the spectrum like an attack: at the very end, only a rising level is one
                    double now = 0.0, before = 0.0;
                    for (int k = 1; k < K; ++k) { const double a = M[(size_t) t * K + k], b = M[(size_t) (t - 1) * K + k]; now += a * a; before += b * b; }
                    if (now < before) continue;
                }
                last = t;

                // refine to the sample: the steepest rise of the energy (1 ms blocks) near this frame
                const int blk = std::max (8, (int) (0.001 * sr));
                const int r0 = (t - 3) * hop - hop, r1 = (t - 3) * hop + N;
                const int nb = std::max (1, (r1 - r0) / blk);
                double prev3[3] = { 1.0e-9, 1.0e-9, 1.0e-9 };
                double bestRise = -1.0; int bestJ = 0;
                for (int j = 0; j < nb; ++j)
                {
                    double e = 1.0e-9;
                    for (int i = 0; i < blk; ++i)
                    {
                        const int p = r0 + j * blk + i;
                        if (p <= 0 || p >= n) continue;
                        const double d = 0.5 * (L[p] + R[p]) - 0.5 * (L[p - 1] + R[p - 1]);   // first difference: favours the attack
                        e += d * d;
                    }
                    const double rise = std::log (e) - std::log (prev3[j % 3]);
                    prev3[j % 3] = e;
                    if (j >= 3 && rise > bestRise) { bestRise = rise; bestJ = j; }
                }
                const int pos = r0 + std::max (0, bestJ - 1) * blk - (int) (0.003 * sr);
                A->onsets.push_back (std::max (0, std::min (n - 1, pos)));
            }
            // A hit in the first 15 ms comes before the first frames that can show a rise: look for it directly, as a
            // jump of 24 dB between two 1 ms blocks, up to within 20 dB of the loudest block of the first 30 ms.
            if (A->onsets.empty() || *std::min_element (A->onsets.begin(), A->onsets.end()) > (int) (0.02 * sr))
            {
                const int blk = std::max (8, (int) (0.001 * sr)), nb = std::min (30, n / blk);
                double e[30] = {}, top = 0.0;
                for (int j = 0; j < nb; ++j)
                {
                    for (int i = std::max (1, j * blk); i < (j + 1) * blk; ++i)
                    {
                        const double dl = (double) L[i] - L[i - 1], dr = (double) R[i] - R[i - 1];
                        e[j] += dl * dl + dr * dr;
                    }
                    top = std::max (top, e[j]);
                }
                for (int j = 1; j < std::min (nb, 15); ++j)
                    if (e[j] > 0.01 * top && e[j] > 250.0 * e[j - 1])
                    {
                        A->onsets.push_back (std::max (0, j * blk - (int) (0.003 * sr)));
                        break;
                    }
            }
            std::sort (A->onsets.begin(), A->onsets.end());
            A->onsets.erase (std::unique (A->onsets.begin(), A->onsets.end()), A->onsets.end());
        }

        // ---- harmonic estimate: median over time (17 frames) ----
        {
            const int h = 8;
            std::vector<float> col ((size_t) (2 * h + 1));
            for (int t = 0; t < T; ++t)
            {
                if ((t & 15) == 0 && cancel.load()) return nullptr;
                for (int k = 0; k < K; ++k)
                {
                    int c = 0;
                    for (int u = std::max (0, t - h); u <= std::min (T - 1, t + h); ++u) col[(size_t) c++] = M[(size_t) u * K + k];
                    H[(size_t) t * K + k] = (float) detail::medianOf (col.data(), c);
                }
            }
        }

        // ---- percussive estimate (median over 17 bins) -> soft mask -> tonal stems ----
        {
            std::vector<double> accL ((size_t) n + 1, 0.0), accR ((size_t) n + 1, 0.0);
            const int h = 8;
            std::vector<float> row ((size_t) (2 * h + 1)), mask ((size_t) K);
            for (int t = 0; t < T; ++t)
            {
                if ((t & 15) == 0 && cancel.load()) return nullptr;
                const float* m = &M[(size_t) t * K];
                for (int k = 0; k < K; ++k)
                {
                    int c = 0;
                    for (int u = std::max (0, k - h); u <= std::min (K - 1, k + h); ++u) row[(size_t) c++] = m[u];
                    const double p = detail::medianOf (row.data(), c), hv = H[(size_t) t * K + k];
                    mask[(size_t) k] = (float) ((hv * hv) / (hv * hv + p * p + 1.0e-12));
                }
                loadFrame (t);
                for (int k = 0; k < N; ++k) z[(size_t) k] *= (double) mask[(size_t) (k < K ? k : N - k)];
                fft.inverse (z.data());
                const int s0 = (t - 3) * hop;
                for (int i = 0; i < N; ++i)
                {
                    const int j = s0 + i;
                    if (j < 0 || j >= n) continue;
                    accL[(size_t) j] += z[(size_t) i].real() * win[(size_t) i];
                    accR[(size_t) j] += z[(size_t) i].imag() * win[(size_t) i];
                }
            }
            for (int i = 0; i < n; ++i) { A->tL[(size_t) i] = (float) (accL[(size_t) i] / 1.5); A->tR[(size_t) i] = (float) (accR[(size_t) i] / 1.5); }
        }

        // ---------------- pitch track on the mid ----------------
        {
            PitchTracker pt;
            pt.prepare (sr);
            A->pitchHop = pt.samplesPerHop();
            const int total = n / A->pitchHop + 2;
            A->f0.assign ((size_t) total, 0.0f);
            std::vector<float> conf ((size_t) total, 0.0f);
            std::vector<float> act ((size_t) total, 0.0f);
            double peak = 1.0e-9;
            for (int i = 0; i < n; ++i) peak = std::max (peak, (double) std::abs (L[i] + R[i]) * 0.5);
            int idx = 0; double e = 0.0; int ec = 0;
            for (int i = 0; i < n; ++i)
            {
                const double x = 0.5 * (L[i] + R[i]);
                e += x * x; ++ec;
                if (pt.push (x))
                {
                    if (idx < total)
                    {
                        // the result describes the window that ended here: centre it
                        const int c = std::max (0, idx - 2);
                        (void) c;
                        A->f0[(size_t) idx] = pt.voiced ? (float) pt.f0 : 0.0f;
                        conf[(size_t) idx] = (float) pt.conf;
                        act[(size_t) idx] = std::sqrt (e / std::max (1, ec)) > peak * 0.003 ? 1.0f : 0.0f;
                    }
                    ++idx; e = 0.0; ec = 0;
                    if ((idx & 255) == 0 && cancel.load()) return nullptr;
                }
            }
            // the tracker's window is about 40 ms long: its result belongs about 20 ms earlier
            const int shift = std::max (0, (int) std::lround (0.020 * sr / A->pitchHop));
            auto shiftBack = [shift] (std::vector<float>& v)
            {
                for (size_t i = 0; i + (size_t) shift < v.size(); ++i) v[i] = v[i + (size_t) shift];
            };
            shiftBack (A->f0); shiftBack (conf); shiftBack (act);

            // voiced = f0 found with good confidence; short blips are dropped
            std::vector<float> vw ((size_t) total, 0.0f);
            int run = 0, voicedN = 0, activeN = 0; double confSum = 0.0;
            for (int i = 0; i <= total; ++i)
            {
                const bool v = i < total && A->f0[(size_t) i] > 0.0f && conf[(size_t) i] > 0.8f;
                if (v) ++run;
                else
                {
                    if (run >= 6) for (int j = i - run; j < i; ++j) vw[(size_t) j] = 1.0f;
                    run = 0;
                }
            }
            for (int i = 0; i < total; ++i)
            {
                if (act[(size_t) i] > 0.5f) ++activeN;
                if (vw[(size_t) i] > 0.5f) { ++voicedN; confSum += conf[(size_t) i]; }
            }
            // smooth the weights over 5 results so the blend has soft edges
            A->voice.assign ((size_t) total, 0.0f);
            for (int i = 0; i < total; ++i)
            {
                float s = 0.0f; int c = 0;
                for (int j = std::max (0, i - 2); j <= std::min (total - 1, i + 2); ++j) { s += vw[(size_t) j]; ++c; }
                A->voice[(size_t) i] = s / c;
            }
            // unvoiced results inside a voiced stretch: keep the last f0 so the grains have a period
            float lastF = 0.0f;
            for (auto& f : A->f0) { if (f > 0.0f) lastF = f; else f = 0.0f; }
            (void) lastF;
            const double ratio = activeN > 0 ? (double) voicedN / activeN : 0.0;
            const double mc = voicedN > 0 ? confSum / voicedN : 0.0;
            A->voiceScore = sk::clampd ((ratio - 0.4) / 0.4, 0.0, 1.0) * sk::clampd ((mc - 0.8) / 0.15, 0.0, 1.0);
        }
        return A;
    }

    //==========================================================================
    struct RenderSettings
    {
        double stretch = 2.0, smear = 0.0, wag = 0.0, attacks = 1.0, level = 1.0, ceiling = 0.966;
        int voice = 0;                       // 0 auto, 1 off, 2 always
        unsigned int seed = 1;
    };

    struct Rendered
    {
        std::vector<float> L, R;
        double rate = 48000.0;
        bool usedVoice = false;
        int attacksKept = 0;
        double effectiveStretch = 1.0;       // the stretch applied between the attacks
    };

    //==========================================================================
    // out time <-> source time. Attacks are one-to-one, everything else is
    // stretched by 'free' so the whole comes out stretch x as long.
    class TimeMap
    {
    public:
        struct Seg { double s0, s1, o0, rho; bool prot; };

        void build (int n, double sr, const std::vector<int>& onsets, double stretch, double attackAmount, double wag, unsigned int seed)
        {
            segs.clear();
            nSrc = n; wagAmt = wag;
            sk::Rng rng; rng.seed (seed * 747796405u + 2891336453u);
            ph1 = rng.uni() * sk::twoPi; ph2 = rng.uni() * sk::twoPi; ph3 = rng.uni() * sk::twoPi;

            double att = attackAmount * 0.075 * sr;     // protected samples after each onset
            std::vector<std::pair<double, double>> prot;
            for (int attempt = 0; attempt < 24; ++attempt)
            {
                prot.clear();
                if (att > 1.0)
                    for (size_t i = 0; i < onsets.size(); ++i)
                    {
                        double a = onsets[i], b = a + att;
                        if (i + 1 < onsets.size()) b = std::min (b, (double) onsets[i + 1]);
                        b = std::min (b, (double) n);
                        if (b - a < 8.0) continue;
                        if (! prot.empty() && a <= prot.back().second + 1.0) prot.back().second = std::max (prot.back().second, b);
                        else prot.push_back ({ a, b });
                    }
                double A = 0.0;
                for (auto& p : prot) A += p.second - p.first;
                const double rest = n - A;
                freeStretch = rest > 1.0 ? (stretch * n - A) / rest : stretch;
                const bool ok = A <= 0.5 * n && freeStretch >= (stretch < 1.0 ? 0.5 * stretch : 0.9 * stretch);
                if (ok || att <= 1.0) break;
                att *= 0.75;
            }
            if (prot.empty()) freeStretch = stretch;

            double s = 0.0, o = 0.0;
            auto add = [&] (double s0, double s1, bool p)
            {
                if (s1 <= s0) return;
                const double rho = p ? 1.0 : freeStretch;
                segs.push_back ({ s0, s1, o, rho, p });
                o += (s1 - s0) * rho;
            };
            for (auto& p : prot) { add (s, std::floor (p.first), false); add (std::floor (p.first), std::floor (p.second), true); s = std::floor (p.second); }
            add (s, (double) n, false);
            total = o;
            kept = (int) prot.size();
        }

        double outLength() const { return total; }
        int attacksKept() const { return kept; }
        double freeRatio() const { return freeStretch; }

        // seg index for an out position (cursor friendly)
        int segAt (double out, int hint = 0) const
        {
            if (segs.empty()) return 0;
            int i = std::max (0, std::min ((int) segs.size() - 1, hint));
            while (i + 1 < (int) segs.size() && out >= segs[(size_t) i + 1].o0) ++i;
            while (i > 0 && out < segs[(size_t) i].o0) --i;
            return i;
        }
        bool isProtected (double out, int hint = 0) const { return ! segs.empty() && segs[(size_t) segAt (out, hint)].prot; }

        // distance (out samples) from 'out' to the nearest protected segment (0 inside one)
        double distToProtected (double out, int seg) const
        {
            if (segs.empty() || segs[(size_t) seg].prot) return 0.0;
            double d = 1.0e12;
            if (seg > 0) d = std::min (d, out - segs[(size_t) seg].o0);
            if (seg + 1 < (int) segs.size()) d = std::min (d, segs[(size_t) seg + 1].o0 - out);
            return d;
        }

        // The source position (samples) that plays at this out position.
        double srcAt (double out, int& seg, double sr) const
        {
            seg = segAt (out, seg);
            const auto& g = segs[(size_t) seg];
            double s = g.s0 + (out - g.o0) / g.rho;
            if (wagAmt > 0.0 && ! g.prot)
            {
                const double fade = std::min (1.0, distToProtected (out, seg) / (0.04 * sr));
                s += wagOffset (out / sr) * sr * fade;
            }
            return std::max (0.0, std::min ((double) nSrc - 1.0, s));
        }

        // source samples per out sample, about now (for choosing a hop)
        double rateAt (double /*out*/, int seg) const
        {
            const auto& g = segs[(size_t) std::max (0, std::min ((int) segs.size() - 1, seg))];
            return 1.0 / g.rho;
        }

    private:
        // a mean-zero speed wobble, integrated to a position offset in seconds. At 100 the speed swings by up to
        // about 75% either way (it was a few percent, which nobody could hear).
        double wagOffset (double t) const
        {
            const double w = wagAmt / std::max (1.0, freeStretch);
            const double f1 = 0.9, f2 = 2.7, f3 = 6.1;
            auto term = [&] (double amp, double f, double ph) { return -amp / (sk::twoPi * f) * (std::cos (sk::twoPi * f * t + ph) - std::cos (ph)); };
            return w * (term (0.40, f1, ph1) + term (0.25, f2, ph2) + term (0.12, f3, ph3));
        }

    public:
        // The tail wag you hear on any sound: a sway left and right and a swell in level (gains for time t, seconds).
        void wagGains (double t, double& gl, double& gr) const
        {
            gl = gr = 1.0;
            if (wagAmt <= 0.0) return;
            const double sway = 0.7 * std::sin (sk::twoPi * 0.9 * t + ph1) + 0.3 * std::sin (sk::twoPi * 2.3 * t + ph2);
            const double swell = 1.0 + 0.30 * wagAmt * std::sin (sk::twoPi * 1.4 * t + ph3);
            const double pan = 0.55 * wagAmt * sway;
            gl = std::max (0.0, 1.0 - pan) * swell;
            gr = std::max (0.0, 1.0 + pan) * swell;
        }

    private:
        std::vector<Seg> segs;
        int nSrc = 0, kept = 0;
        double total = 0.0, freeStretch = 1.0, wagAmt = 0.0, ph1 = 0, ph2 = 0, ph3 = 0;
    };

    //==========================================================================
    namespace detail
    {
        // Crossover between the two window sizes: raised cosine, 330 .. 560 Hz, amplitude complementary
        // (the two passes agree in phase for a while, so they add up to the original, not 3 dB above it).
        inline double bandLow (double hz)
        {
            const double t = sk::clampd ((hz - 330.0) / 230.0, 0.0, 1.0);
            const double c = std::cos (0.5 * sk::pi * t);
            return c * c;
        }
        inline double bandHigh (double hz) { return 1.0 - bandLow (hz); }

        // One phase-vocoder pass of the tonal stems (stereo, phases locked between the channels).
        // lowBand: this pass keeps the lows (long window); otherwise the highs (short window).
        inline bool phaseVocoder (int N, bool lowBand, const std::vector<float>& inL, const std::vector<float>& inR, int n, double sr,
                                  const TimeMap& map, double smear, unsigned int seed, int outN,
                                  std::vector<float>& outL, std::vector<float>& outR, const std::atomic<bool>& cancel)
        {
            const int K = N / 2 + 1;
            const auto& fft = Fft::get (N);
            const auto win = hannWindow (N);
            std::vector<double> band ((size_t) K);
            for (int k = 0; k < K; ++k) { const double hz = (double) k * sr / N; band[(size_t) k] = lowBand ? bandLow (hz) : bandHigh (hz); }

            std::vector<cd> z ((size_t) N);
            std::vector<cd> xl ((size_t) K), xr ((size_t) K), pl ((size_t) K), pr ((size_t) K);   // current / previous analysis
            std::vector<double> psiL ((size_t) K), psiR ((size_t) K), pk ((size_t) K), advance ((size_t) K), phL ((size_t) K), phR ((size_t) K);
            std::vector<int> peaks;
            peaks.reserve ((size_t) K);
            std::vector<float> wsum ((size_t) outN + N, 0.0f);
            std::vector<float> accL ((size_t) outN + N, 0.0f), accR ((size_t) outN + N, 0.0f);

            sk::Rng rng; rng.seed (seed * 2654435761u + (lowBand ? 11u : 23u));
            bool havePrev = false;
            long long prevP = 0; int prevA = 0;
            int seg = 0;
            long long p = 0;
            int frameCount = 0;

            while (p - N / 2 < outN)
            {
                if ((++frameCount & 15) == 0 && cancel.load()) return false;
                const double a = map.srcAt ((double) p, seg, sr);
                const int ia = (int) std::lround (a);
                const double rate = map.rateAt ((double) p, seg);
                const bool prot = map.isProtected ((double) p, seg);

                // analysis frame at ia
                for (int i = 0; i < N; ++i)
                {
                    const int j = ia - N / 2 + i;
                    const double w = win[(size_t) i];
                    z[(size_t) i] = (j >= 0 && j < n) ? cd (inL[(size_t) j] * w, inR[(size_t) j] * w) : cd (0.0, 0.0);
                }
                fft.forward (z.data());
                for (int k = 0; k < K; ++k)
                {
                    const cd zk = z[(size_t) k], zn = std::conj (z[(size_t) ((N - k) & (N - 1))]);
                    xl[(size_t) k] = 0.5 * (zk + zn) * band[(size_t) k];
                    xr[(size_t) k] = cd (0.0, -0.5) * (zk - zn) * band[(size_t) k];
                    phL[(size_t) k] = std::arg (xl[(size_t) k]);
                    phR[(size_t) k] = std::arg (xr[(size_t) k]);
                    pk[(size_t) k] = std::norm (xl[(size_t) k]) + std::norm (xr[(size_t) k]);
                }

                const long long hs = havePrev ? p - prevP : 0;
                const int ha = havePrev ? std::max (1, ia - prevA) : 1;

                if (! havePrev || prot)
                {
                    // the attacks (and the very first frame): the original phases
                    psiL = phL; psiR = phR;
                }
                else
                {
                    // phase advance shared by both channels
                    for (int k = 0; k < K; ++k)
                    {
                        const cd c = xl[(size_t) k] * std::conj (pl[(size_t) k]) + xr[(size_t) k] * std::conj (pr[(size_t) k]);
                        const double w = sk::twoPi * k / N;
                        const double dev = wrapPi (std::arg (c) - w * ha);
                        advance[(size_t) k] = (w + dev / ha) * (double) hs;
                    }
                    // peaks of the combined power (local maxima over 5 bins)
                    peaks.clear();
                    double mx = 0.0;
                    for (int k = 0; k < K; ++k) mx = std::max (mx, pk[(size_t) k]);
                    for (int k = 2; k < K - 2; ++k)
                    {
                        const double v = pk[(size_t) k];
                        if (v > 1.0e-10 * mx && v > pk[(size_t) k - 1] && v > pk[(size_t) k - 2] && v >= pk[(size_t) k + 1] && v >= pk[(size_t) k + 2]) peaks.push_back (k);
                    }
                    if (peaks.empty() || mx <= 0.0)
                    {
                        psiL = phL; psiR = phR;
                    }
                    else
                    {
                        int lo = 0;
                        for (size_t q = 0; q < peaks.size(); ++q)
                        {
                            const int kp = peaks[q];
                            const int hi = q + 1 < peaks.size() ? (kp + peaks[q + 1]) / 2 : K - 1;
                            const double nl = psiL[(size_t) kp] + advance[(size_t) kp], nr = psiR[(size_t) kp] + advance[(size_t) kp];
                            for (int k = lo; k <= hi; ++k)
                            {
                                psiL[(size_t) k] = nl + (phL[(size_t) k] - phL[(size_t) kp]);
                                psiR[(size_t) k] = nr + (phR[(size_t) k] - phR[(size_t) kp]);
                            }
                            lo = hi + 1;
                        }
                    }
                }

                // build the output spectrum (smear scatters the phases, the same for both channels)
                for (int k = 0; k < K; ++k)
                {
                    const double j = smear > 0.0 && ! prot ? smear * sk::pi * rng.bip() : 0.0;
                    const double mL = std::abs (xl[(size_t) k]), mR = std::abs (xr[(size_t) k]);
                    cd yl = std::polar (mL, psiL[(size_t) k] + j), yr = std::polar (mR, psiR[(size_t) k] + j);
                    if (k == 0 || k == K - 1) { yl = cd (yl.real(), 0.0); yr = cd (yr.real(), 0.0); }
                    z[(size_t) k] = yl + cd (0.0, 1.0) * yr;
                    if (k > 0 && k < K - 1) z[(size_t) (N - k)] = std::conj (yl) + cd (0.0, 1.0) * std::conj (yr);
                }
                fft.inverse (z.data());
                const long long o0 = p - N / 2;
                for (int i = 0; i < N; ++i)
                {
                    const long long o = o0 + i;
                    if (o < 0 || o >= outN + N) continue;
                    const double w = win[(size_t) i];
                    accL[(size_t) o] += (float) (z[(size_t) i].real() * w);
                    accR[(size_t) o] += (float) (z[(size_t) i].imag() * w);
                    wsum[(size_t) o] += (float) (w * w);
                }

                std::swap (pl, xl); std::swap (pr, xr);
                havePrev = true; prevP = p; prevA = ia;

                // the next frame: hop N/4, or less when the source is being skipped over (squeezing)
                const int hnext = std::max (16, (int) (N / 4 * std::min (1.0, 1.0 / std::max (1.0e-3, rate))));
                p += hnext;
            }
            for (int i = 0; i < outN; ++i)   // adds to what is there (the passes are summed)
            {
                const float w = wsum[(size_t) i];
                if (w > 1.0e-4f) { outL[(size_t) i] += accL[(size_t) i] / w; outR[(size_t) i] += accR[(size_t) i] / w; }
            }
            return true;
        }

        // The percussive part: grains laid along the time map (exactly 1:1 inside the attacks).
        inline bool grains (const float* L, const float* R, const std::vector<float>& tL, const std::vector<float>& tR, int n, double sr,
                            const TimeMap& map, double smear, unsigned int seed, int outN,
                            std::vector<float>& outL, std::vector<float>& outR, const std::atomic<bool>& cancel)
        {
            const int G = std::max (64, (int) (0.032 * sr)) & ~3;
            const int hop = G / 4;
            const auto win = hannWindow (G);
            std::vector<float> wsum ((size_t) outN + G, 0.0f), accL ((size_t) outN + G, 0.0f), accR ((size_t) outN + G, 0.0f);
            sk::Rng rng; rng.seed (seed * 2246822519u + 5u);
            int seg = 0, count = 0;
            for (long long p = 0; p - G / 2 < outN; p += hop)
            {
                if ((++count & 63) == 0 && cancel.load()) return false;
                const double a = map.srcAt ((double) p, seg, sr);
                const bool prot = map.isProtected ((double) p, seg);
                double jit = 0.0;
                if (! prot)
                {
                    const double dist = std::min (1.0, map.distToProtected ((double) p, seg) / (0.03 * sr));
                    // grains only wander when the time is really being stretched or squeezed (at 1x they are exact)
                    const double moving = std::min (1.0, 3.0 * std::abs (1.0 - map.rateAt ((double) p, seg)));
                    jit = rng.bip() * (0.18 * moving + 0.6 * smear) * G * 0.5 * dist;
                }
                const int ia = (int) std::lround (a + jit);
                for (int i = 0; i < G; ++i)
                {
                    const long long o = p - G / 2 + i;
                    const int j = ia - G / 2 + i;
                    if (o < 0 || o >= outN + G) continue;
                    const float w = (float) win[(size_t) i];
                    wsum[(size_t) o] += w;
                    if (j < 0 || j >= n) continue;
                    accL[(size_t) o] += w * (L[j] - tL[(size_t) j]);
                    accR[(size_t) o] += w * (R[j] - tR[(size_t) j]);
                }
            }
            for (int i = 0; i < outN; ++i)
            {
                const float w = wsum[(size_t) i];
                if (w > 1.0e-4f) { outL[(size_t) i] += accL[(size_t) i] / w; outR[(size_t) i] += accR[(size_t) i] / w; }
            }
            return true;
        }

        // Pitch-synchronous grains: two periods long, one period apart, each taken from where the
        // waveform best continues the one before (WSOLA), so the pitch stays and the cycles line up.
        inline bool pitchGrains (const float* L, const float* R, int n, double sr, const Analysis& an,
                                 const TimeMap& map, double smear, unsigned int seed, int outN,
                                 std::vector<float>& outL, std::vector<float>& outR, const std::atomic<bool>& cancel)
        {
            const int D = std::max (1, (int) std::lround (sr / 12000.0));
            const int nd = n / D;
            std::vector<float> dec ((size_t) nd + 1, 0.0f);   // a crude lowpassed, decimated mid for the matching
            {
                sk::Biquad b1, b2; b1.lowpass (sr, 2400.0); b2.lowpass (sr, 2400.0);
                for (int i = 0; i < n; ++i)
                {
                    const double y = b2.process (b1.process (0.5 * (L[i] + R[i])));
                    if (i % D == 0 && i / D < nd) dec[(size_t) (i / D)] = (float) y;
                }
            }
            std::vector<float> wsum ((size_t) outN + 8192, 0.0f), accL ((size_t) outN + 8192, 0.0f), accR ((size_t) outN + 8192, 0.0f);
            sk::Rng rng; rng.seed (seed * 3266489917u + 9u);
            const double tLo = sr / 700.0, tHi = sr / 55.0;
            int seg = 0, count = 0;
            double prevC = -1.0;
            long long q = 0;
            while (q < outN)
            {
                if ((++count & 63) == 0 && cancel.load()) return false;
                const double a = map.srcAt ((double) q, seg, sr);
                const size_t fi = (size_t) std::min ((double) an.f0.size() - 1.0, std::max (0.0, a / an.pitchHop));
                double f0 = an.f0.empty() ? 0.0 : an.f0[fi];
                if (f0 <= 0.0)   // unvoiced here: look a little around for the nearest period
                {
                    for (int d = 1; d < 12 && f0 <= 0.0; ++d)
                    {
                        if (fi >= (size_t) d && an.f0[fi - (size_t) d] > 0.0f) f0 = an.f0[fi - (size_t) d];
                        else if (fi + (size_t) d < an.f0.size() && an.f0[fi + (size_t) d] > 0.0f) f0 = an.f0[fi + (size_t) d];
                    }
                }
                const double T = f0 > 0.0 ? sk::clampd (sr / f0, tLo, tHi) : 0.010 * sr;
                const int Gl = 2 * (int) std::lround (T);
                // where to take this grain from
                double c = a;
                const bool prot = map.isProtected ((double) q, seg);
                if (prevC >= 0.0 && ! prot && f0 > 0.0)
                {
                    const double want = prevC + T;                 // what naturally follows the last grain
                    const int cdn = (int) std::lround (a / D), wdn = (int) std::lround (want / D);
                    const int Td = std::max (2, (int) std::lround (T / D)), Wd = std::max (4, Gl / D / 2);
                    const int range = Td / 2 + 1;
                    double bestScore = -1.0e30; int bestOff = 0;
                    for (int off = -range; off <= range; ++off)
                    {
                        const int cc = cdn + off;
                        double num = 0.0, e1 = 1.0e-9, e2 = 1.0e-9;
                        for (int i = -Wd; i < Wd; i += 1)
                        {
                            const int u = cc + i, v = wdn + i;
                            if (u < 0 || u >= nd || v < 0 || v >= nd) continue;
                            num += (double) dec[(size_t) u] * dec[(size_t) v];
                            e1 += (double) dec[(size_t) u] * dec[(size_t) u]; e2 += (double) dec[(size_t) v] * dec[(size_t) v];
                        }
                        const double sc = num / std::sqrt (e1 * e2);
                        if (sc > bestScore) { bestScore = sc; bestOff = off; }
                    }
                    c = (double) (cdn + bestOff) * D;
                    // keep from running away from where the map wants to be
                    c = std::max (a - 0.75 * T, std::min (a + 0.75 * T, c));
                    if (smear > 0.0) c += rng.bip() * smear * T * 0.5;
                }
                const int ic = (int) std::lround (c);
                for (int i = 0; i < Gl; ++i)
                {
                    const long long o = q - Gl / 2 + i;
                    const int j = ic - Gl / 2 + i;
                    if (o < 0 || o >= outN + 8192 || j < 0 || j >= n) continue;
                    const float w = (float) (0.5 - 0.5 * std::cos (sk::twoPi * i / Gl));
                    accL[(size_t) o] += w * L[j]; accR[(size_t) o] += w * R[j];
                    wsum[(size_t) o] += w;
                }
                for (int i = 0; i < Gl; ++i)
                {
                    const long long o = q - Gl / 2 + i;
                    if (o >= 0 && o < outN + 8192 && (ic - Gl / 2 + i < 0 || ic - Gl / 2 + i >= n))
                        wsum[(size_t) o] += (float) (0.5 - 0.5 * std::cos (sk::twoPi * i / Gl));   // zero padding still counts
                }
                prevC = c;
                q += std::max (1, (int) std::lround (T));
            }
            for (int i = 0; i < outN; ++i)   // in place, then handed over (no second copy of a long render)
            {
                const float w = wsum[(size_t) i];
                if (w > 1.0e-4f) { accL[(size_t) i] /= w; accR[(size_t) i] /= w; }
                else { accL[(size_t) i] = 0.0f; accR[(size_t) i] = 0.0f; }
            }
            accL.resize ((size_t) outN); accR.resize ((size_t) outN);
            outL = std::move (accL); outR = std::move (accR);
            return true;
        }
    }

    //==========================================================================
    // The whole stretch. Returns null if cancelled.
    inline std::shared_ptr<Rendered> renderStretch (const float* L, const float* R, int n, double sr, const Analysis& an,
                                                    const RenderSettings& s, const std::atomic<bool>& cancel)
    {
        auto out = std::make_shared<Rendered>();
        out->rate = sr;
        if (n < 16) return out;

        TimeMap map;
        map.build (n, sr, an.onsets, s.stretch, s.attacks, s.wag, s.seed);
        const int outN = std::max (1, (int) std::lround (map.outLength()));
        out->attacksKept = map.attacksKept();
        out->effectiveStretch = map.freeRatio();

        std::vector<float> vL, vR;
        double lastGl = 1.0, lastGr = 1.0;
        out->L.assign ((size_t) outN, 0.0f); out->R.assign ((size_t) outN, 0.0f);

        // 1x with nothing else asked for: the sound itself, exactly (no vocoder, so nothing to null against)
        const bool identity = outN == n && std::abs (s.stretch - 1.0) < 1.0e-9 && s.smear <= 0.0 && s.wag <= 0.0;
        if (identity)
        {
            std::copy (L, L + n, out->L.begin()); std::copy (R, R + n, out->R.begin());
            out->effectiveStretch = 1.0;
        }

        // tonal: two window sizes; percussive: grains. Each pass adds into the output.
        const int nLong = std::max (1024, sk::nextPow2 ((int) (sr * 0.17))), nShort = std::max (256, sk::nextPow2 ((int) (sr * 0.0213)));
        if (! identity)
        {
            if (! detail::phaseVocoder (nLong, true, an.tL, an.tR, n, sr, map, s.smear, s.seed, outN, out->L, out->R, cancel)) return nullptr;
            if (! detail::phaseVocoder (nShort, false, an.tL, an.tR, n, sr, map, s.smear, s.seed, outN, out->L, out->R, cancel)) return nullptr;
            if (! detail::grains (L, R, an.tL, an.tR, n, sr, map, s.smear, s.seed, outN, out->L, out->R, cancel)) return nullptr;
        }

        // a single clear voice: pitch-synchronous grains, blended by the pitch confidence
        const bool useVoice = ! identity && ((s.voice == 2 && ! an.f0.empty()) || (s.voice == 0 && an.voiceScore >= 0.5));
        if (useVoice)
        {
            if (! detail::pitchGrains (L, R, n, sr, an, map, s.smear, s.seed, outN, vL, vR, cancel)) return nullptr;
            out->usedVoice = true;
            int seg = 0;
            const double keep = 1.0 - s.smear;
            float voiceW = 0.0f;
            for (int i = 0; i < outN; ++i)
            {
                double w = 0.0;
                if ((i & 31) == 0 || i == 0)
                {
                    const double a = map.srcAt ((double) i, seg, sr);
                    const double fi = a / an.pitchHop;
                    const int i0 = (int) std::min ((double) an.voice.size() - 1.0, std::max (0.0, std::floor (fi)));
                    const int i1 = std::min ((int) an.voice.size() - 1, i0 + 1);
                    const double fr = fi - std::floor (fi);
                    w = an.voice.empty() ? 0.0 : an.voice[(size_t) i0] * (1.0 - fr) + an.voice[(size_t) i1] * fr;
                    if (s.voice == 2) w = std::max (w, 0.0) ;
                    if (map.isProtected ((double) i, seg)) w = 0.0;
                    voiceW = (float) (w * keep);
                }
                const float vw = voiceW;
                out->L[(size_t) i] = out->L[(size_t) i] * (1.0f - vw) + vL[(size_t) i] * vw;
                out->R[(size_t) i] = out->R[(size_t) i] * (1.0f - vw) + vR[(size_t) i] * vw;
            }
        }

        // Level match: overlap-adding frames whose phases no longer line up (noise, breath, Smear) loses power
        // (about 3 dB at 1x up to 7 dB stretched with Smear). The output's 200 ms power is brought back up to the
        // source's power at the same place (both envelopes smoothed forwards and backwards, so nothing lags);
        // it only ever raises (by up to 9 dB), so pitched sound, which keeps its level, is left as it is.
        if (! identity)
        {
            const double k = 1.0 - std::exp (-1.0 / (0.2 * sr));
            auto smooth2 = [k] (std::vector<double>& e)
            {
                double v = e.empty() ? 0.0 : e[0];
                for (auto& x : e) { v += (x - v) * k; x = v; }
                v = e.empty() ? 0.0 : e.back();
                for (size_t i = e.size(); i-- > 0;) { v += (e[i] - v) * k; e[i] = v; }
            };
            std::vector<double> ein ((size_t) n), eout ((size_t) outN);
            for (int i = 0; i < n; ++i) ein[(size_t) i] = 0.5 * ((double) L[i] * L[i] + (double) R[i] * R[i]);
            for (int i = 0; i < outN; ++i) eout[(size_t) i] = 0.5 * ((double) out->L[(size_t) i] * out->L[(size_t) i] + (double) out->R[(size_t) i] * out->R[(size_t) i]);
            smooth2 (ein); smooth2 (eout);
            if (cancel.load()) return nullptr;
            int seg = 0;
            double g = 1.0;
            for (int i = 0; i < outN; ++i)
            {
                if ((i & 31) == 0)
                {
                    const int a = (int) std::lround (std::min ((double) n - 1, std::max (0.0, map.srcAt ((double) i, seg, sr))));
                    const double want = ein[(size_t) a], have = eout[(size_t) i];
                    g = have > 1.0e-12 ? std::min (2.8, std::max (1.0, std::sqrt (want / have))) : 1.0;
                }
                out->L[(size_t) i] *= (float) g; out->R[(size_t) i] *= (float) g;
            }
        }

        // the wag: sway and swell
        if (s.wag > 0.0)
            for (int i = 0; i < outN; ++i)
            {
                if ((i & 65535) == 0 && cancel.load()) return nullptr;
                double gl, gr;
                if ((i & 63) == 0) map.wagGains ((double) i / sr, gl, gr); else { gl = lastGl; gr = lastGr; }
                lastGl = gl; lastGr = gr;
                out->L[(size_t) i] *= (float) gl; out->R[(size_t) i] *= (float) gr;
            }

        // level, then the ceiling (look-ahead limiter), the same as the file you drag out
        sk::Limiter lim;
        lim.prepare (sr);
        lim.setCeiling (s.ceiling);
        const int lat = lim.latency();
        std::vector<float> fl, fr;
        fl.reserve ((size_t) outN); fr.reserve ((size_t) outN);
        for (int i = 0; i < outN + lat; ++i)
        {
            if ((i & 65535) == 0 && cancel.load()) return nullptr;
            double io[2] = { 0.0, 0.0 };
            if (i < outN) { io[0] = out->L[(size_t) i] * s.level; io[1] = out->R[(size_t) i] * s.level; }
            lim.process (io, 2);
            if (i >= lat) { fl.push_back ((float) io[0]); fr.push_back ((float) io[1]); }
        }
        out->L.swap (fl); out->R.swap (fr);
        // A sound that starts from silence starts from silence here too (the windows spread its first moments forward,
        // and the grains can begin on a step): faded in until the place where the source first reaches half its peak
        // (within its first 5 ms), so the fade ends where a hit begins and a sound that starts hard is left alone.
        if (! identity)
        {
            float peak = 0.0f;
            for (int i = 0; i < n; ++i) peak = std::max (peak, std::max (std::abs (L[i]), std::abs (R[i])));
            const int riseMax = std::min (n, (int) (0.005 * sr));
            int rise = 0;
            while (rise < riseMax && std::max (std::abs (L[rise]), std::abs (R[rise])) < 0.5f * peak) ++rise;
            int in = 0, seg = 0;
            while (in < outN && map.srcAt ((double) in, seg, sr) < (double) rise) ++in;
            for (int i = 0; i < in; ++i) { const float g = (float) (0.5 - 0.5 * std::cos (sk::pi * i / in)); out->L[(size_t) i] *= g; out->R[(size_t) i] *= g; }
        }
        const size_t fade = std::min (out->L.size(), (size_t) (0.004 * sr));
        for (size_t i = 0; i < fade; ++i) { const float g = (float) i / (float) fade; out->L[out->L.size() - 1 - i] *= g; out->R[out->R.size() - 1 - i] *= g; }
        return out;
    }
}
