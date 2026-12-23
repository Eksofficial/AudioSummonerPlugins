#pragma once

// Gradient, the slow half (plain C++, runs on a background thread): two to five sounds become a ladder of loops of one exact length
// that can be crossfaded without beating. In order:
//   1. analysis of each sound: pitch (or none), its phase cycle by cycle, loudness, the steadiest stretch
//   2. bake: the sound is read along its own cycles, so K whole cycles fill the loop exactly (a pitch that wanders is flattened), and
//      its end is joined to its start; a short sound is laid out as overlapping stretches of itself
//   3. align: in the loop's own spectrum (an FFT of exactly one loop, so everything stays seamless) every harmonic is turned to the
//      phase it has in the reference layer; magnitudes are not touched
//   4. new steps: the spectral envelope is moved from one layer to the next (its peaks travel, they do not fade), the partials and
//      the noise under it are blended with the level kept
//   5. colour along the ladder (Brighten, Grit), Drift, loudness, and how alike each pair of neighbours is (the crossfade's law)
// Every loop is circular at every stage, so its last sample runs into its first.

#include "GradientParams.h"
#include "SkDsp.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <vector>

namespace grd
{
    constexpr double kPi = 3.14159265358979323846, kTwoPi = 2.0 * kPi;
    constexpr double kTopDb = -16.0;      // K-weighted level of the top of the ladder
    constexpr int kPad = 32;              // samples repeated at both ends of a loop, for the interpolation
    constexpr int kBands = 40;            // the picture of a loop's spectrum
    constexpr double kMaxRate = 4.0;      // the pitch curve stays inside two octaves up (what game engines allow)

    inline double wrapPi (double x) { return x - kTwoPi * std::floor (x / kTwoPi + 0.5); }

    //==========================================================================
    struct C { double re = 0, im = 0; };
    inline C operator+ (C a, C b) { return { a.re + b.re, a.im + b.im }; }
    inline C operator- (C a, C b) { return { a.re - b.re, a.im - b.im }; }
    inline C operator* (C a, C b) { return { a.re * b.re - a.im * b.im, a.re * b.im + a.im * b.re }; }
    inline C operator* (C a, double g) { return { a.re * g, a.im * g }; }
    inline C conj (C a) { return { a.re, -a.im }; }
    inline C polar (double r, double p) { return { r * std::cos (p), r * std::sin (p) }; }
    inline double norm (C a) { return a.re * a.re + a.im * a.im; }
    inline double arg (C a) { return std::atan2 (a.im, a.re); }

    // A complex FFT of any length made of small primes (a loop is a whole number of half seconds).
    class Fft
    {
    public:
        explicit Fft (int size) : n (size), tmp ((size_t) size)
        {
            int m = n, fours = 0;
            while (m % 4 == 0) { ++fours; m /= 4; }
            for (int p = 2; m > 1; ++p) while (m % p == 0) { f.push_back (p); m /= p; }
            for (int i = 0; i < fours; ++i) f.push_back (4);                     // (the innermost step is a plain four)
            int len = n;
            for (int p : f)
            {   // each level's own turns, in the order they are read
                const int k1 = len / p;
                std::vector<C> t ((size_t) k1 * (size_t) (p - 1));
                for (int k = 0; k < k1; ++k) for (int q = 1; q < p; ++q) t[(size_t) k * (size_t) (p - 1) + (size_t) q - 1] = polar (1.0, -kTwoPi * (double) ((long long) k * q) / len);
                w.push_back (std::move (t));
                std::vector<C> d;
                if (p != 4 && p != 2) for (int r = 0; r < p; ++r) d.push_back (polar (1.0, -kTwoPi * r / p));
                dft.push_back (std::move (d));
                len = k1;
            }
        }
        int size() const { return n; }
        void forward (std::vector<C>& x) { run (x); }
        void inverse (std::vector<C>& x)          // scaled by 1 / n
        {
            for (auto& v : x) v.im = -v.im;
            run (x);
            const double g = 1.0 / (double) n;
            for (auto& v : x) v = { v.re * g, -v.im * g };
        }

    private:
        void run (std::vector<C>& x) { tmp.swap (x); x.resize ((size_t) n); rec (tmp.data(), x.data(), n, 1, 0); }
        void rec (const C* in, C* out, int len, int stride, size_t fi)
        {
            if (len == 1) { out[0] = in[0]; return; }
            const int p = f[fi], m = len / p;
            if (p == 4 && m == 1)
            {
                const C a = in[0], b = in[stride], c = in[2 * (size_t) stride], d = in[3 * (size_t) stride];
                const C s = a + c, u = a - c, v = b + d, z = b - d, jz { z.im, -z.re };
                out[0] = s + v; out[1] = u + jz; out[2] = s - v; out[3] = u - jz;
                return;
            }
            for (int q = 0; q < p; ++q) rec (in + (size_t) q * (size_t) stride, out + (size_t) q * (size_t) m, m, stride * p, fi + 1);
            const C* t = w[fi].data();
            if (p == 4)
                for (int k = 0; k < m; ++k, t += 3)
                {
                    const C a = out[k], b = out[k + m] * t[0], c = out[k + 2 * m] * t[1], d = out[k + 3 * m] * t[2];
                    const C s = a + c, u = a - c, v = b + d, z = b - d, jz { z.im, -z.re };
                    out[k] = s + v; out[k + m] = u + jz; out[k + 2 * m] = s - v; out[k + 3 * m] = u - jz;
                }
            else if (p == 2)
                for (int k = 0; k < m; ++k, ++t) { const C a = out[k], b = out[k + m] * t[0]; out[k] = a + b; out[k + m] = a - b; }
            else
            {
                const C* d = dft[fi].data();
                C x[32];
                for (int k = 0; k < m; ++k, t += p - 1)
                {
                    x[0] = out[k];
                    for (int q = 1; q < p; ++q) x[q] = out[k + q * m] * t[q - 1];
                    for (int r = 0; r < p; ++r)
                    {
                        C s = x[0];
                        for (int q = 1, j = r; q < p; ++q, j += r) { if (j >= p) j -= p; s = s + x[q] * d[j]; }
                        out[k + r * m] = s;
                    }
                }
            }
        }
        int n;
        std::vector<C> tmp;
        std::vector<std::vector<C>> w, dft;
        std::vector<int> f;
    };

    // The spectrum of a stereo loop, bins 0 .. n / 2 (n is even).
    struct Spec
    {
        std::vector<C> L, R;
        void from (Fft& fft, const std::vector<double>& l, const std::vector<double>& r)
        {
            const int n = fft.size(), h = n / 2;
            std::vector<C> z ((size_t) n);
            for (int i = 0; i < n; ++i) z[(size_t) i] = { l[(size_t) i], r[(size_t) i] };
            fft.forward (z);
            L.resize ((size_t) h + 1); R.resize ((size_t) h + 1);
            for (int k = 0; k <= h; ++k)
            {
                const C a = z[(size_t) k], b = conj (z[(size_t) ((n - k) % n)]);
                L[(size_t) k] = (a + b) * 0.5;
                const C d = (a - b) * 0.5;
                R[(size_t) k] = { d.im, -d.re };
            }
        }
        // out may be longer than the spectrum's own loop (an FFT `up` times the size): band-limited oversampling
        void to (Fft& fft, std::vector<double>& l, std::vector<double>& r, int up = 1) const
        {
            const int n = fft.size(), h = (int) L.size() - 1;
            std::vector<C> z ((size_t) n);
            for (int k = 0; k <= h; ++k)
            {
                C a = L[(size_t) k], b = R[(size_t) k];
                if (k == 0 || (k == h && up == 1)) { a.im = b.im = 0; }
                else if (k == h) { a = a * 0.5; b = b * 0.5; }
                const C jb { -b.im, b.re };
                z[(size_t) k] = (a + jb) * (double) up;
                if (k > 0 && (k < h || up > 1)) { const C ca = conj (a), cb = conj (b), jcb { -cb.im, cb.re }; z[(size_t) (n - k)] = (ca + jcb) * (double) up; }
            }
            fft.inverse (z);
            l.resize ((size_t) n); r.resize ((size_t) n);
            for (int i = 0; i < n; ++i) { l[(size_t) i] = z[(size_t) i].re; r[(size_t) i] = z[(size_t) i].im; }
        }
    };

    //==========================================================================
    // K-weighting as a power gain at f (the loudness curve of BS.1770, near enough for matching loops)
    inline double kWeight (double f)
    {
        const double a = f * f / (f * f + 38.0 * 38.0), s = f * f * f * f / (f * f * f * f + 1.0e13);   // (the shelf turns at 1.8 kHz)
        return a * a * (1.0 + 1.51 * s);
    }

    //==========================================================================
    // One windowed-sinc read at t of a sound with silence around it. fc: the cutoff, 1 = the sound's own Nyquist.
    struct Sinc
    {
        static constexpr int zeros = 16, res = 512;
        std::vector<float> t;
        Sinc() : t ((size_t) (zeros * res + 2), 0.0f)
        {
            for (int i = 0; i <= zeros * res; ++i)
            {
                const double u = (double) i / res, s = i == 0 ? 1.0 : std::sin (kPi * u) / (kPi * u);
                t[(size_t) i] = (float) (s * (0.42 + 0.5 * std::cos (kPi * u / zeros) + 0.08 * std::cos (kTwoPi * u / zeros)));
            }
        }
        static const Sinc& get() { static const Sinc s; return s; }
        inline void read (const float* l, const float* r, int n, double at, double fc, double& outL, double& outR) const
        {
            const double half = zeros / fc;
            const int k0 = std::max (0, (int) std::ceil (at - half)), k1 = std::min (n - 1, (int) std::floor (at + half));
            double a = 0, b = 0;
            for (int k = k0; k <= k1; ++k)
            {
                const double u = std::abs (at - k) * fc * res;
                const int j = (int) u;
                if (j >= zeros * res) continue;
                const double g = t[(size_t) j] + (t[(size_t) j + 1] - t[(size_t) j]) * (u - j);
                a += l[k] * g; b += r[k] * g;
            }
            outL = a * fc; outR = b * fc;
        }
    };

    //==========================================================================
    // A sound as it was loaded.
    struct Source
    {
        std::vector<float> L, R;
        std::uint64_t hash = 0;
        bool empty() const { return L.size() < 64; }
        void rehash()
        {
            std::uint64_t h = 1469598103934665603ull;
            auto mix = [&h] (const std::vector<float>& v) { for (float f : v) { std::uint32_t b; std::memcpy (&b, &f, 4); h = (h ^ b) * 1099511628211ull; } h = (h ^ v.size()) * 1099511628211ull; };
            mix (L); mix (R);
            hash = h;
        }
    };

    struct Analysis
    {
        bool pitched = false;
        double hz = 0, voiced = 0;               // the pitch; how much of it repeats (0..1)
        double ownDb = -60, peak = 0;            // K-weighted level, sample peak
        std::vector<double> tOfP;                // the sample at which each step of `dp` cycles is reached
        double dp = 1.0;
        double t0 = 0, t1 = 0;                   // the usable stretch, in samples
        std::vector<std::array<float, 9>> frames;   // levels in bands, for the steadiest stretch
        double frameHop = 0;                     // samples

        double timeAt (double p) const           // cycles -> samples (Catmull-Rom)
        {
            const double u = p / dp;
            const int n = (int) tOfP.size(), i = std::min (std::max ((int) std::floor (u), 0), n - 2);
            const double x = u - i;
            auto g = [&] (int k) { return k < 0 ? 2 * tOfP[0] - tOfP[1] : k >= n ? 2 * tOfP[(size_t) n - 1] - tOfP[(size_t) n - 2] : tOfP[(size_t) k]; };
            const double a = g (i - 1), b = g (i), c = g (i + 1), d = g (i + 2);
            return b + 0.5 * x * (c - a + x * (2 * a - 5 * b + 4 * c - d + x * (3 * (b - c) + d - a)));
        }
        double cyclesAt (double t) const
        {
            const auto it = std::lower_bound (tOfP.begin(), tOfP.end(), t);
            const int i = std::min (std::max ((int) (it - tOfP.begin()) - 1, 0), (int) tOfP.size() - 2);
            const double a = tOfP[(size_t) i], b = tOfP[(size_t) i + 1];
            return dp * (i + (t - a) / std::max (1.0e-9, b - a));
        }
    };

    using Cancel = std::atomic<bool>;
    inline bool stop (const Cancel* c) { return c != nullptr && c->load (std::memory_order_relaxed); }

    // ---- 1. analysis ----
    inline Analysis analyse (const Source& s, double sr, const Cancel* cancel = nullptr)
    {
        Analysis a;
        const int n = (int) s.L.size();
        std::vector<float> mid ((size_t) n);
        for (int i = 0; i < n; ++i)
        {
            mid[(size_t) i] = 0.5f * (s.L[(size_t) i] + s.R[(size_t) i]);
            a.peak = std::max (a.peak, (double) std::max (std::abs (s.L[(size_t) i]), std::abs (s.R[(size_t) i])));
        }
        {   // loudness: two one-pole pairs stand in for the K curve
            double lo[2] = {}, hs[2] = {}, sum = 0; const double c1 = 1 - std::exp (-kTwoPi * 38 / sr), c2 = 1 - std::exp (-kTwoPi * 1500 / sr);
            for (int i = 0; i < n; ++i)
                for (int ch = 0; ch < 2; ++ch)
                {
                    double x = (ch ? s.R : s.L)[(size_t) i];
                    lo[ch] += c1 * (x - lo[ch]); x -= lo[ch];
                    hs[ch] += c2 * (x - hs[ch]); x += 0.58 * (x - hs[ch]);
                    sum += x * x;
                }
            a.ownDb = 10 * std::log10 (sum / (2.0 * n) + 1.0e-12);
        }

        // the pitch is tracked at 12 kHz
        const double dr = 12000.0, ratio = sr / dr;
        const int nd = std::max (32, (int) (n / ratio));
        std::vector<float> d ((size_t) nd);
        sk::resampleSinc (mid.data(), n, ratio, d.data(), nd);
        const int W = std::min (2048, nd / 2), maxLag = std::min (1536, nd - W), hop = 240;
        const int nf = std::max (1, (nd - W - maxLag) / hop + 1);
        constexpr int N = 4096;
        Fft fft (N), fftFine (2 * N);          // (the correlation is read at half samples: a short period falls between them)

        // levels in nine bands, for the steadiest stretch and the ends to leave out
        {
            const int fw = 1024, fhop = 240, m = std::max (1, (nd - 1) / fhop + 1);
            Fft ff (fw);
            a.frames.resize ((size_t) m);
            a.frameHop = fhop * ratio;
            std::vector<C> z ((size_t) fw);
            std::vector<double> total ((size_t) m);
            for (int j = 0; j < m; ++j)
            {
                for (int i = 0; i < fw; ++i)
                {
                    const int k = j * fhop + i - fw / 2;
                    z[(size_t) i] = { k >= 0 && k < nd ? d[(size_t) k] * (0.5 - 0.5 * std::cos (kTwoPi * (i + 0.5) / fw)) : 0.0, 0.0 };
                }
                ff.forward (z);
                static const int edge[9] = { 1, 4, 9, 18, 36, 72, 144, 280, 511 };
                for (int b = 0; b < 8; ++b)
                {
                    double e = 1.0e-9; for (int k = edge[b]; k < edge[b + 1]; ++k) e += norm (z[(size_t) k]);
                    total[(size_t) j] += e; a.frames[(size_t) j][(size_t) b] = (float) (10 * std::log10 (e));
                }
                double e = 1.0e-9;
                const int c = (int) (j * fhop * ratio), hw = (int) (0.02 * sr);
                for (int k = std::max (1, c - hw); k < std::min (n, c + hw); ++k) { const double q = mid[(size_t) k] - mid[(size_t) k - 1]; e += q * q; }
                a.frames[(size_t) j][8] = (float) (10 * std::log10 (e));
            }
            auto sorted = total; std::sort (sorted.begin(), sorted.end());
            const double gate = sorted[sorted.size() / 2] * 0.06;          // 12 dB under the middle
            int f0 = 0, f1 = m - 1;
            while (f0 < f1 && total[(size_t) f0] < gate) ++f0;
            while (f1 > f0 && total[(size_t) f1] < gate) --f1;
            a.t0 = f0 == 0 ? 0.0 : f0 * a.frameHop;
            a.t1 = f1 == m - 1 ? (double) n : f1 * a.frameHop;
            if (a.t1 - a.t0 < std::min (0.1 * sr, 0.5 * n)) { a.t0 = 0; a.t1 = n; }
        }

        // the period in each frame: a normalised autocorrelation, then the smoothest path through its peaks
        struct Cand { double lag, score, conf; };
        std::vector<std::vector<Cand>> cand ((size_t) nf);
        std::vector<double> energy ((size_t) nf);
        std::vector<double> sq ((size_t) nd + 1, 0.0);
        for (int i = 0; i < nd; ++i) sq[(size_t) i + 1] = sq[(size_t) i] + (double) d[(size_t) i] * d[(size_t) i];
        for (int j = 0; j < nf; ++j)
        {
            if ((j & 15) == 0 && stop (cancel)) return a;
            const int o = j * hop;
            std::vector<C> z ((size_t) N);
            for (int i = 0; i < W; ++i) z[(size_t) i].re = d[(size_t) (o + i)];
            for (int i = 0; i < W + maxLag && o + i < nd; ++i) z[(size_t) i].im = d[(size_t) (o + i)];
            fft.forward (z);
            std::vector<C> y ((size_t) (2 * N));
            for (int k = 0; k < N; ++k)
            {
                const C p = z[(size_t) k], q = conj (z[(size_t) ((N - k) & (N - 1))]);
                const C A = (p + q) * 0.5, t = (p - q) * 0.5, B { t.im, -t.re };
                const C v = conj (A) * B * 2.0;
                if (k < N / 2) y[(size_t) k] = v; else if (k > N / 2) y[(size_t) (k + N)] = v; else { y[(size_t) k] = v * 0.5; y[(size_t) (k + N)] = v * 0.5; }
            }
            fftFine.inverse (y);
            std::vector<double> r ((size_t) (2 * maxLag));                     // by half samples
            for (int t = 0; t < 2 * maxLag; ++t)
            {
                const double m = sq[(size_t) (o + W)] - sq[(size_t) o] + sq[(size_t) std::min (nd, o + W + t / 2)] - sq[(size_t) std::min (nd, o + t / 2)];
                r[(size_t) t] = 2.0 * y[(size_t) t].re / (m + 1.0e-9);
            }
            energy[(size_t) j] = sq[(size_t) (o + W)] - sq[(size_t) o];
            auto near = [&] (double lag)                  // the best value within 3 % of a lag
            {
                double v = -1; for (int t = std::max (1, (int) (lag * 1.94)); t <= (int) std::ceil (lag * 2.06) && t < 2 * maxLag; ++t) v = std::max (v, r[(size_t) t]);
                return v;
            };
            int t = 1; while (t < 2 * maxLag - 1 && r[(size_t) t] > 0.0) ++t;
            for (; t < std::min (2 * maxLag - 1, 1020); ++t)
                if (t >= 14 && r[(size_t) t] > 0.15 && r[(size_t) t] >= r[(size_t) t - 1] && r[(size_t) t] > r[(size_t) t + 1])
                {
                    const double y0 = r[(size_t) t - 1], y1 = r[(size_t) t], y2 = r[(size_t) t + 1], q = y0 - 2 * y1 + y2;
                    const double at = std::abs (q) > 1.0e-12 ? 0.5 * (y0 - y2) / q : 0.0, lag = 0.5 * (t + at), top = y1 - 0.25 * (y0 - y2) * at;
                    double conf = top;                    // real pitch still repeats two and three cycles on; a ringing noise does not
                    if (lag * 2.06 < maxLag) conf = std::min (conf, near (lag * 2));
                    if (lag * 3.1 < maxLag) conf = std::min (conf, near (lag * 3));
                    cand[(size_t) j].push_back ({ lag, 0.5 * (top + conf) - 0.06 * std::log2 (lag / 7.0), conf });
                }
            std::sort (cand[(size_t) j].begin(), cand[(size_t) j].end(), [] (const Cand& p, const Cand& q) { return p.score > q.score; });
            if (cand[(size_t) j].size() > 8) cand[(size_t) j].resize (8);
        }
        std::vector<double> lagOf ((size_t) nf, 0.0);
        {
            std::vector<std::vector<double>> cost ((size_t) nf); std::vector<std::vector<int>> from ((size_t) nf);
            int prev = -1;
            for (int j = 0; j < nf; ++j)
            {
                const auto& c = cand[(size_t) j];
                if (c.empty()) continue;
                cost[(size_t) j].resize (c.size()); from[(size_t) j].assign (c.size(), -1);
                for (size_t k = 0; k < c.size(); ++k)
                {
                    double best = 0; int bi = -1;
                    if (prev >= 0)
                    {
                        best = -1.0e30;
                        for (size_t q = 0; q < cand[(size_t) prev].size(); ++q)
                        {
                            const double v = cost[(size_t) prev][q] - 1.2 * std::min (1.0, std::abs (std::log2 (c[k].lag / cand[(size_t) prev][q].lag)));
                            if (v > best) { best = v; bi = (int) q; }
                        }
                    }
                    cost[(size_t) j][k] = best + c[k].score; from[(size_t) j][k] = bi;
                }
                prev = j;
            }
            double wsum = 1.0e-12, vsum = 0;
            for (double e : energy) wsum += e;
            if (prev >= 0)
            {
                int k = (int) (std::max_element (cost[(size_t) prev].begin(), cost[(size_t) prev].end()) - cost[(size_t) prev].begin());
                for (int j = prev; j >= 0; --j)
                {
                    if (cand[(size_t) j].empty()) continue;
                    lagOf[(size_t) j] = cand[(size_t) j][(size_t) k].lag;
                    vsum += energy[(size_t) j] * std::max (0.0, cand[(size_t) j][(size_t) k].conf);
                    k = from[(size_t) j][(size_t) k];
                    if (k < 0) break;
                }
            }
            a.voiced = vsum / wsum;
        }
        std::vector<double> lags; for (double l : lagOf) if (l > 0) lags.push_back (l);
        if (lags.empty()) return a;
        std::sort (lags.begin(), lags.end());
        const double midLag = lags[lags.size() / 2];
        a.hz = dr / midLag;
        a.pitched = a.voiced > 0.45;
        if (! a.pitched) return a;

        // the phase, cycle by cycle: follow the track, then correct it from the harmonics themselves
        double last = midLag;
        for (int j = 0; j < nf; ++j) if (lagOf[(size_t) j] > 0) { last = lagOf[(size_t) j]; break; }
        for (auto& l : lagOf) { if (l <= 0 || std::abs (std::log2 (l / midLag)) > 0.6) l = last; last = l; }
        const int B = 30, nb = std::max (4, nd / B);                       // blocks of 2.5 ms
        std::vector<double> phi ((size_t) nb + 1, 0.0);                    // the phase at each block's start, in cycles
        for (int b = 0; b < nb; ++b)
        {
            const double c = (b * B - 0.5 * W - 0.5 * midLag) / hop;
            const int i = std::min (std::max ((int) std::floor (c), 0), nf - 1), i2 = std::min (i + 1, nf - 1);
            const double u = std::min (1.0, std::max (0.0, c - i));
            phi[(size_t) b + 1] = phi[(size_t) b] + B * ((1 - u) / lagOf[(size_t) i] + u / lagOf[(size_t) i2]);
        }
        const int H = std::min (40, std::max (1, (int) (4500.0 / a.hz)));
        const int half = std::max (6, (int) std::ceil (2.0 * midLag / B));  // half a window: two cycles or 15 ms
        std::vector<std::vector<C>> bl ((size_t) H, std::vector<C> ((size_t) nb)), cj = bl;
        for (int pass = 0; pass < 5; ++pass)
        {
            if (stop (cancel)) return a;
            for (int b = 0; b < nb; ++b)
            {
                C acc[40] = {};
                for (int i = 0; i < B; ++i)
                {
                    const double p = phi[(size_t) b] + (phi[(size_t) b + 1] - phi[(size_t) b]) * i / B, x = d[(size_t) std::min (nd - 1, b * B + i)];
                    const C e = polar (1.0, -kTwoPi * (p - std::floor (p)));
                    C q = e;
                    for (int h = 0; h < H; ++h) { acc[h] = acc[h] + q * x; q = q * e; }
                }
                for (int h = 0; h < H; ++h) bl[(size_t) h][(size_t) b] = acc[h];
            }
            for (int h = 0; h < H; ++h)
                for (int b = 0; b < nb; ++b)
                {
                    C s2;
                    for (int k = -half; k <= half; ++k)
                        if (b + k >= 0 && b + k < nb) s2 = s2 + bl[(size_t) h][(size_t) (b + k)] * (0.5 + 0.5 * std::cos (kPi * k / (half + 1.0)));
                    cj[(size_t) h][(size_t) b] = s2;
                }
            double most = 1.0e-18; std::vector<double> pow2 ((size_t) H, 0.0);
            for (int h = 0; h < H; ++h) { for (auto& c : cj[(size_t) h]) pow2[(size_t) h] += norm (c); most = std::max (most, pow2[(size_t) h]); }
            auto counts = [&] (int h) { return pow2[(size_t) h] > 0.003 * most; };   // (a harmonic 25 dB down holds mostly its loud neighbours' spill)
            std::vector<double> delta ((size_t) nb, 0.0);
            if (pass < 2)
            {   // how fast the harmonics still turn (first the lowest three, then all)
                const int st = 4; int hh = H;
                if (pass == 0) { hh = 0; for (int got = 0; hh < H && got < 3; ++hh) got += counts (hh); }
                for (int b = st; b < nb; ++b)
                {
                    double num = 0, den = 1.0e-12;
                    for (int h = 0; h < hh; ++h)
                    {
                        if (! counts (h)) continue;
                        const C x = cj[(size_t) h][(size_t) b] * conj (cj[(size_t) h][(size_t) (b - st)]);
                        const double w2 = std::sqrt (norm (x)) * (h + 1);
                        num += w2 * arg (x) / kTwoPi; den += w2 * (h + 1);
                    }
                    delta[(size_t) b] = delta[(size_t) b - 1] + num / den / st;
                }
            }
            else
            {   // each harmonic against its own mean phase, so nothing adds up along the sound
                double th[40];
                for (int h = 0; h < H; ++h) { C m; for (auto& c : cj[(size_t) h]) m = m + c; th[h] = arg (m); }
                for (int b = 0; b < nb; ++b)
                {
                    double num = 0, den = 1.0e-12;
                    for (int h = 0; h < H; ++h)
                    {
                        if (! counts (h)) continue;
                        const double w2 = norm (cj[(size_t) h][(size_t) b]) * (h + 1);
                        num += w2 * wrapPi (arg (cj[(size_t) h][(size_t) b]) - th[h]) / kTwoPi; den += w2 * (h + 1);
                    }
                    delta[(size_t) b] = num / den;
                }
            }
            for (int b = 0; b <= nb; ++b)                                  // (a block's value belongs to its middle)
                phi[(size_t) b] += b == 0 ? delta[0] : b == nb ? delta[(size_t) nb - 1] : 0.5 * (delta[(size_t) b - 1] + delta[(size_t) b]);
            const double least = 0.3 * B / midLag;
            for (int b = 1; b <= nb; ++b) phi[(size_t) b] = std::max (phi[(size_t) b], phi[(size_t) b - 1] + least);
        }
        // the other way round: when is each cycle reached
        const double base = phi[0], total = phi[(size_t) nb] - base;
        a.hz = total * dr / (double) (nb * B);
        a.dp = std::max (0.02, a.hz * 0.01);
        const int np = std::max (4, (int) (total / a.dp) + 1);
        a.tOfP.resize ((size_t) np);
        int b = 0;
        for (int i = 0; i < np; ++i)
        {
            const double p = base + i * a.dp;
            while (b < nb - 1 && phi[(size_t) b + 1] < p) ++b;
            a.tOfP[(size_t) i] = ratio * B * (b + (p - phi[(size_t) b]) / (phi[(size_t) b + 1] - phi[(size_t) b]));
        }
        return a;
    }

    //==========================================================================
    // The gains of a crossfade at f (0..1) between two loops that are alike by rho (1 = the same, 0 = unrelated): the level stays.
    inline void fadeGains (double f, double rho, double& g0, double& g1)
    {
        f = std::min (1.0, std::max (0.0, f));
        const double c = std::cos (0.5 * kPi * f), s = std::sin (0.5 * kPi * f), n = 1.0 / std::sqrt (std::max (0.05, 1.0 + 2.0 * rho * c * s));
        g0 = c * n; g1 = s * n;
    }

    struct Loop
    {
        std::vector<float> L, R;             // the loop with kPad samples repeated at both ends
        double x = 0;                        // where it stands on the ladder
        double rate = 1;                     // the playback rate at which it has its own pitch (Glide)
        double hz = 0;                       // the pitch it is heard at there (0 = none)
        double db = -60, own = -60;          // its K-weighted level as stored; the level it was recorded at
        double peak = 0;
        int layer = 0; double between = 0;   // the layer below it, and how far on to the next (0 = the layer itself)
        std::array<float, kBands> bands {};  // a picture of its spectrum, 0..1
    };

    struct LayerInfo { bool used = false, pitched = false; double hz = 0, voiced = 0, own = -60, seconds = 0; };

    struct Set
    {
        double sr = 48000, refHz = 0, ownMax = -60;
        int length = 0, cycles = 0, mode = 0;
        bool anyPitch = false;
        std::vector<Loop> loops;
        std::vector<double> rho;                 // how alike neighbours are
        std::array<LayerInfo, kLayers> layers {};
        std::vector<int> order;                  // the layers used, from the bottom
        double rawPeak = 0;
        std::uint64_t key = 0;

        // the pitch curve, as a playback rate, without Rise
        double rateAt (double x) const
        {
            const int n = (int) loops.size();
            if (n == 0) return 1.0;
            if (n == 1 || x <= 0) return loops[0].rate;
            for (int i = 0; i + 1 < n; ++i)
                if (x <= loops[(size_t) i + 1].x)
                {
                    const auto& a = loops[(size_t) i]; const auto& b = loops[(size_t) i + 1];
                    return a.rate * std::pow (b.rate / a.rate, (x - a.x) / std::max (1.0e-9, b.x - a.x));
                }
            return loops.back().rate;
        }
    };

    struct BuildSettings
    {
        int mode = 0, matchTo = 0, steps = 1;
        double body = 1, brighten = 0, grit = 0, drift = 0, seconds = 4, join = 0.2;
        bool lock = true;
        std::array<int, kLayers> read {};
        std::array<bool, kLayers> mute {};
        unsigned seed = 1;

        static BuildSettings from (const float* p, unsigned seed)
        {
            BuildSettings s;
            s.mode = (int) std::lround (p[pMode]); s.matchTo = (int) std::lround (p[pMatchTo]); s.steps = (int) std::lround (p[pSteps]);
            s.body = p[pBody] * 0.01; s.brighten = p[pBrighten] * 0.01; s.grit = p[pGrit] * 0.01; s.drift = p[pDrift] * 0.01;
            s.seconds = std::min (8.0, std::max (0.5, std::round (p[pLength] * 2.0) * 0.5)); s.join = std::min (0.5, std::max (0.02, p[pJoin] * 0.01));
            s.lock = p[pLock] > 0.5f;
            for (int i = 0; i < kLayers; ++i) { s.read[(size_t) i] = (int) std::lround (p[pRead1 + i]); s.mute[(size_t) i] = p[pMute1 + i] > 0.5f; }
            s.seed = seed;
            return s;
        }
        // what the loops depend on, as one number
        std::uint64_t key() const
        {
            std::uint64_t h = 1469598103934665603ull;
            auto mix = [&h] (double v) { std::uint64_t b; std::memcpy (&b, &v, 8); h = (h ^ b) * 1099511628211ull; h ^= h >> 29; };
            mix (mode); mix (matchTo); mix (steps); mix (body); mix (brighten); mix (grit); mix (drift); mix (seconds); mix (join); mix (lock); mix (seed);
            for (int r : read) mix (r);
            for (bool m : mute) mix (m);
            return h;
        }
    };

    //==========================================================================
    class Builder
    {
    public:
        std::atomic<float> progress { 0.0f };

        // The set for these sounds, or null if cancelled or there is nothing to build from.
        std::shared_ptr<Set> build (const std::array<Source, kLayers>& src, const BuildSettings& s, double sr, const Cancel* cancel = nullptr)
        {
            progress.store (0.02f);
            auto set = std::make_shared<Set>();
            set->sr = sr; set->mode = s.mode;
            std::vector<int> all;
            for (int i = 0; i < kLayers; ++i)
            {
                if (src[(size_t) i].empty()) { cache[(size_t) i] = {}; continue; }
                auto& c = cache[(size_t) i];
                if (! c.valid || c.hash != src[(size_t) i].hash || c.sr != sr)
                {
                    bool found = false;                                         // a layer that was moved keeps its analysis
                    for (auto& o : cache) if (&o != &c && o.valid && o.hash == src[(size_t) i].hash && o.sr == sr) { c = o; found = true; break; }
                    if (! found)
                    {
                        c.a = analyse (src[(size_t) i], sr, cancel);
                        if (stop (cancel)) { c.valid = false; return nullptr; }
                        c.hash = src[(size_t) i].hash; c.sr = sr; c.valid = true;
                    }
                }
                progress.store (0.05f + 0.06f * (float) (i + 1));
                all.push_back (i);
            }
            if (all.empty()) return nullptr;
            std::vector<int> use;
            for (int i : all) if (! s.mute[(size_t) i]) use.push_back (i);

            // each layer as this set reads it
            std::array<Layer, kLayers> ly;
            for (int i : all)
            {
                auto& l = ly[(size_t) i]; const auto& a = cache[(size_t) i].a;
                l.src = &src[(size_t) i]; l.a = &a;
                const int rd = s.read[(size_t) i];
                l.pitched = a.pitched && rd != readNoise;
                l.mul = rd == readUp ? 2.0 : rd == readDown ? 0.5 : 1.0;
                l.hz = l.pitched ? a.hz * l.mul : 0.0;
                auto& f = set->layers[(size_t) i];
                f = { ! s.mute[(size_t) i], l.pitched, l.hz, a.voiced, a.ownDb, src[(size_t) i].L.size() / sr };
            }
            if (use.empty()) return set;                                        // (everything muted: an empty ladder is silent)
            set->order = use;
            for (int i : use) { set->ownMax = std::max (set->ownMax, cache[(size_t) i].a.ownDb); set->rawPeak = std::max (set->rawPeak, cache[(size_t) i].a.peak); }
            if (use.size() == 1) use.push_back (use[0]);                        // one sound makes a ladder with itself
            const int n = (int) use.size();

            int L = 2 * (int) std::lround (0.5 * s.seconds * sr);
            while (! smooth (L)) L += 2;                                        // (only at odd sample rates: a length the FFT can take apart)
            set->length = L;
            if (fft == nullptr || fft->size() != L) { fft = std::make_unique<Fft> (L); fft2.reset(); }
            const double perHz = L / sr;                                        // cycles in a loop, per Hz

            // the pitch each layer is stored at
            std::vector<double> hz ((size_t) n, 0.0);                           // the pitch heard at its place
            for (int i = 0; i < n; ++i) { hz[(size_t) i] = ly[(size_t) use[(size_t) i]].hz; set->anyPitch |= hz[(size_t) i] > 0; }
            std::vector<double> K ((size_t) n), eff ((size_t) n);               // cycles in the loop; the pitch the layer is read with
            const bool glide = s.mode == modeGlide;
            double refHz = 100.0;
            if (set->anyPitch)
            {
                std::vector<double> filled = hz;                                // a noise layer takes the pitch between its neighbours
                for (int i = 0; i < n; ++i)
                    if (filled[(size_t) i] <= 0)
                    {
                        int a = i, b = i;
                        while (a >= 0 && hz[(size_t) a] <= 0) --a;
                        while (b < n && hz[(size_t) b] <= 0) ++b;
                        filled[(size_t) i] = a < 0 ? hz[(size_t) b] : b >= n ? hz[(size_t) a] : hz[(size_t) a] * std::pow (hz[(size_t) b] / hz[(size_t) a], (double) (i - a) / (b - a));
                    }
                if (glide)
                {
                    const double lo = *std::min_element (filled.begin(), filled.end()), hi = *std::max_element (filled.begin(), filled.end());
                    refHz = std::max (lo, hi / kMaxRate);
                    eff = filled;
                }
                else
                {
                    int m = std::min (n - 1, std::max (0, s.matchTo));
                    for (int i = 0; i < (int) set->order.size(); ++i) if (set->order[(size_t) i] == s.matchTo) m = i;
                    refHz = filled[(size_t) m];
                    for (int i = 0; i < n; ++i) eff[(size_t) i] = hz[(size_t) i] > 0 ? hz[(size_t) i] : (s.mode == modeKeep ? filled[(size_t) i] : refHz);
                }
            }
            else std::fill (eff.begin(), eff.end(), refHz);
            const double Kref = std::max (1.0, std::round (refHz * perHz));
            for (int i = 0; i < n; ++i) K[(size_t) i] = s.mode == modeKeep ? std::max (1.0, std::round (eff[(size_t) i] * perHz)) : Kref;
            set->cycles = (int) Kref; set->refHz = Kref / perHz;
            const double body = glide ? 0.0 : s.body;

            // bake the layers and line up their phases (the most harmonic one is the reference)
            std::vector<Spec> base ((size_t) n);
            for (int i = 0; i < n; ++i)
            {
                if (i > 0 && use[(size_t) i] == use[(size_t) i - 1] && K[(size_t) i] == K[(size_t) i - 1]) base[(size_t) i] = base[(size_t) i - 1];
                else bake (ly[(size_t) use[(size_t) i]], eff[(size_t) i], K[(size_t) i], L, s, body, base[(size_t) i]);
                if (stop (cancel)) return nullptr;
                progress.store (0.35f + 0.2f * (float) (i + 1) / (float) n);
            }
            const bool same = s.mode != modeKeep;
            if (s.lock && same) align (base, (int) Kref);

            // the ladder: the layers and the new steps between them
            const int S = std::min (3, std::max (0, s.steps)), total = n + (n - 1) * S;
            std::vector<Spec> sp ((size_t) total);
            set->loops.resize ((size_t) total);
            const double lnRef = set->refHz;
            for (int i = 0, o = 0; i < n; ++i)
            {
                auto put = [&] (Spec&& x, double m)
                {
                    auto& lp = set->loops[(size_t) o];
                    const int j = std::min (i + 1, n - 1);
                    lp.x = (i + m) / (n - 1.0); lp.layer = use[(size_t) i]; lp.between = m;
                    lp.own = cache[(size_t) use[(size_t) i]].a.ownDb * (1 - m) + cache[(size_t) use[(size_t) j]].a.ownDb * m;
                    lp.rate = glide && set->anyPitch ? eff[(size_t) i] * std::pow (eff[(size_t) j] / eff[(size_t) i], m) / lnRef : 1.0;
                    const double h0 = hz[(size_t) i], h1 = hz[(size_t) j];
                    const bool p = m <= 0 ? h0 > 0 : (h0 > 0 || h1 > 0);
                    lp.hz = ! p ? 0.0 : glide ? lnRef * lp.rate : same ? lnRef : (h0 > 0 && h1 > 0 ? h0 * std::pow (h1 / h0, m) : std::max (h0, h1));
                    sp[(size_t) o++] = std::move (x);
                };
                put (Spec (base[(size_t) i]), 0.0);
                if (i + 1 >= n) break;
                for (int k = 1; k <= S; ++k)
                {
                    const double m = (double) k / (S + 1);
                    Spec x;
                    if (same) morph (base[(size_t) i], base[(size_t) i + 1], m, (int) Kref, x);
                    else
                    {   // Keep: both layers are brought to the pitch on the way first
                        const double f = eff[(size_t) i] * std::pow (eff[(size_t) i + 1] / eff[(size_t) i], m), k2 = std::max (1.0, std::round (f * perHz));
                        std::vector<Spec> two (2);
                        // (noise layers are not moved: they are read at the pitch they are stored at)
                        for (int q = 0; q < 2; ++q)
                        {
                            const auto& l = ly[(size_t) use[(size_t) (i + q)]];
                            bake (l, l.pitched ? eff[(size_t) (i + q)] : k2 / perHz, k2, L, s, body, two[(size_t) q]);
                        }
                        if (s.lock) align (two, (int) k2);
                        morph (two[0], two[1], m, (int) k2, x);
                    }
                    put (std::move (x), m);
                    if (stop (cancel)) return nullptr;
                }
                progress.store (0.55f + 0.2f * (float) (i + 1) / (float) (n - 1));
            }

            // colour along the ladder, then the phases once more (Grit bends them)
            for (int i = 0; i < total; ++i)
            {
                colour (sp[(size_t) i], set->loops[(size_t) i], s, L, sr);
                if (stop (cancel)) return nullptr;
            }
            if (s.lock && same && s.grit > 0) align (sp, (int) Kref);
            progress.store (0.85f);

            for (int i = 0; i + 1 < total; ++i) set->rho.push_back (likeness (sp[(size_t) i], sp[(size_t) i + 1], sr / L));
            const auto wander = drift (s, L, sr);
            for (int i = 0; i < total; ++i)
            {
                finish (sp[(size_t) i], set->loops[(size_t) i], wander, L, sr);
                sp[(size_t) i] = {};
                if (stop (cancel)) return nullptr;
            }
            progress.store (1.0f);
            return set;
        }

    private:
        static bool smooth (int n) { for (int p : { 2, 3, 5, 7, 11, 13, 17, 19 }) while (n % p == 0) n /= p; return n == 1; }
        struct Cached { bool valid = false; std::uint64_t hash = 0; double sr = 0; Analysis a; };
        struct Layer { const Source* src = nullptr; const Analysis* a = nullptr; bool pitched = false; double hz = 0, mul = 1; };

        // ---- 2. K cycles of a layer, as a loop of L samples ----
        void bake (const Layer& ly, double hz, double K, int L, const BuildSettings& s, double body, Spec& out)
        {
            const auto& a = *ly.a; const auto& src = *ly.src;
            const double sr = cacheRate (a), perSample = K / L;                  // cycles a sample of the loop moves on
            const int n = (int) src.L.size();
            const bool pt = ly.pitched;
            auto timeAt = [&] (double p) { return pt ? a.timeAt (p / ly.mul) : p * sr / hz; };
            auto cycles = [&] (double t) { return pt ? a.cyclesAt (t) * ly.mul : t * hz / sr; };
            const double P0 = cycles (a.t0), P1 = cycles (a.t1), room = std::max (0.05, P1 - P0);
            // one stretch if the sound is long enough, else several of them, overlapping, from different places
            double J = s.join * K; int M = 1;
            if (K + J > room - (pt ? 1.0 : 0.0))
            {
                const double minJoin = 0.02 * K;
                if (K + minJoin <= room - (pt ? 1.0 : 0.0)) J = room - (pt ? 1.0 : 0.0) - K;    // (a shorter join, and still one stretch)
                else
                {
                    J = std::min (s.join * K, 0.3 * room);
                    M = std::max (2, (int) std::ceil (K / std::max (0.05, 0.75 * room - J)));
                }
            }
            const int nJ = std::min (L / M, std::max (16, (int) std::lround (J / perSample)));
            sk::Rng rng; rng.seed (s.seed * 7919u + (unsigned) (src.hash & 0xffffff));
            const double r0 = rng.uni();

            std::vector<double> l ((size_t) L, 0.0), r ((size_t) L, 0.0);
            std::vector<double> tl[2], prevL, prevR, firstL, firstR;
            const double rate = sr / hz * perSample, fc = std::min (1.0, 1.0 / rate) * (rate > 1.0001 ? 0.98 : 1.0);
            const auto& sinc = Sinc::get();
            auto segStart = [&] (int j) { return (int) ((long long) j * L / M); };
            for (int j = 0; j < M; ++j)
            {
                const int e0 = segStart (j), len = segStart (j + 1) - e0 + nJ;
                const double q0 = e0 * perSample, q1 = (e0 + len) * perSample;
                double lo = P0 - q0, hi = P1 - q1, off;
                if (M == 1) off = steadiest (a, lo, hi, q0, q1, timeAt);
                else { double u = r0 + j * 0.6180339887; u -= std::floor (u); off = lo + u * std::max (0.0, hi - lo); }
                if (pt && M > 1) { off = std::round (off); if (off > hi) off -= 1; if (off < lo) off += 1; }
                tl[0].assign ((size_t) len, 0.0); tl[1].assign ((size_t) len, 0.0);
                for (int i = 0; i < len; ++i)
                    sinc.read (src.L.data(), src.R.data(), n, timeAt ((e0 + i) * perSample + off), fc, tl[0][(size_t) i], tl[1][(size_t) i]);
                const int body0 = len - nJ;
                for (int i = nJ; i < body0; ++i) { l[(size_t) (e0 + i)] = tl[0][(size_t) i]; r[(size_t) (e0 + i)] = tl[1][(size_t) i]; }
                if (j == 0) { firstL.assign (tl[0].begin(), tl[0].begin() + nJ); firstR.assign (tl[1].begin(), tl[1].begin() + nJ); }
                else joinAt (l, r, e0, prevL, prevR, tl[0], tl[1], nJ);
                prevL.assign (tl[0].begin() + body0, tl[0].end()); prevR.assign (tl[1].begin() + body0, tl[1].end());
            }
            joinAt (l, r, 0, prevL, prevR, firstL, firstR, nJ);                  // the end runs into the start
            out.from (*fft, l, r);

            // keep the body: move the envelope back to where it was before the pitch moved
            const double shift = K * sr / (L * hz);
            if (body > 0.001 && std::abs (std::log2 (shift)) > 0.01)
            {
                const auto e = envelope (out, (int) K);
                const int top = (int) e.size() - 1;
                for (int k = 1; k <= top; ++k)
                {
                    const double q = std::min ((double) top * std::min (1.0, shift), k * shift);
                    const int i = std::min (top - 1, (int) q);
                    const double want = e[(size_t) i] + (e[(size_t) i + 1] - e[(size_t) i]) * (q - i);
                    const double g = std::pow (std::min (1000.0, std::max (0.001, want / (e[(size_t) k] + 1.0e-18))), 0.5 * body);
                    out.L[(size_t) k] = out.L[(size_t) k] * g; out.R[(size_t) k] = out.R[(size_t) k] * g;
                }
            }
        }
        double cacheRate (const Analysis& a) const { for (auto& c : cache) if (&c.a == &a) return c.sr; return 48000.0; }

        // where to start, so that the stretch is even and its end sounds like its start (an offset in cycles)
        template <class TimeAt>
        static double steadiest (const Analysis& a, double lo, double hi, double q0, double q1, TimeAt&& timeAt)
        {
            if (hi <= lo) return 0.5 * (lo + hi);
            double best = 1.0e30, at = lo;
            const int m = (int) a.frames.size();
            for (int c = 0; c <= 48; ++c)
            {
                const double off = lo + (hi - lo) * c / 48.0;
                const int f0 = std::min (m - 1, std::max (0, (int) (timeAt (q0 + off) / a.frameHop))), f1 = std::min (m - 1, std::max (f0, (int) (timeAt (q1 + off) / a.frameHop)));
                double cost = 0;
                for (int b = 0; b < 9; ++b)
                {
                    double mean = 0, var = 0;
                    for (int f = f0; f <= f1; ++f) mean += a.frames[(size_t) f][(size_t) b];
                    mean /= f1 - f0 + 1;
                    for (int f = f0; f <= f1; ++f) { const double v = a.frames[(size_t) f][(size_t) b] - mean; var += v * v; }
                    double ends = 0; int cnt = 0;
                    for (int k = 0; k < 5; ++k) if (f0 + k <= f1 && f1 - k >= f0) { ends += a.frames[(size_t) (f0 + k)][(size_t) b] - a.frames[(size_t) (f1 - k)][(size_t) b]; ++cnt; }
                    ends /= std::max (1, cnt);
                    cost += var / (f1 - f0 + 1) + 0.5 * ends * ends;
                }
                if (cost < best) { best = cost; at = off; }
            }
            return at;
        }
        // the old stretch out, the new one in, over m samples, by how alike they are
        static void joinAt (std::vector<double>& l, std::vector<double>& r, int at, const std::vector<double>& ol, const std::vector<double>& orr,
                            const std::vector<double>& nl, const std::vector<double>& nr, int m)
        {
            double x = 0, a = 1.0e-12, b = 1.0e-12;
            for (int i = 0; i < m; ++i)
            {
                const size_t k = (size_t) i;
                x += ol[k] * nl[k] + orr[k] * nr[k]; a += ol[k] * ol[k] + orr[k] * orr[k]; b += nl[k] * nl[k] + nr[k] * nr[k];
            }
            const double rho = std::min (1.0, std::max (-0.3, x / std::sqrt (a * b)));
            for (int i = 0; i < m; ++i)
            {
                double g0, g1; fadeGains ((i + 0.5) / m, rho, g0, g1);
                const size_t k = (size_t) i;
                l[(size_t) at + k] = g0 * ol[k] + g1 * nl[k]; r[(size_t) at + k] = g0 * orr[k] + g1 * nr[k];
            }
        }

        // ---- the spectral envelope: power around each bin, smoothed twice over one harmonic's spacing or a sixth of an octave ----
        static std::vector<double> envelope (const Spec& x, int K)
        {
            const int n = (int) x.L.size();
            std::vector<double> e ((size_t) n), sum ((size_t) n + 1);
            for (int k = 0; k < n; ++k) e[(size_t) k] = norm (x.L[(size_t) k]) + norm (x.R[(size_t) k]);
            e[0] = 0;
            for (int pass = 0; pass < 2; ++pass)
            {
                for (int k = 0; k < n; ++k) sum[(size_t) k + 1] = sum[(size_t) k] + e[(size_t) k];
                for (int k = 0; k < n; ++k)
                {   // (exactly K bins wide or more, so it holds a whole harmonic wherever it stands)
                    const int w = std::max (K, (int) (k * 0.12)), a = std::max (0, k - w / 2), b = std::min (n, a + w);
                    e[(size_t) k] = (sum[(size_t) b] - sum[(size_t) a]) / std::max (1, b - a);
                }
            }
            return e;
        }

        // ---- 3. every harmonic of every loop to one phase ----
        struct Harm { std::vector<C> c[2]; std::vector<bool> on; double total = 0; };
        static Harm harmonics (const Spec& x, int K)
        {
            Harm h;
            const int n = (int) x.L.size(), H = std::max (0, (n - 1 - K / 2) / std::max (1, K));
            for (auto& c : h.c) c.assign ((size_t) H + 2, {});
            h.on.assign ((size_t) H + 2, false);
            if (K < 8) return h;
            for (int i = 1; i <= H; ++i)
            {
                const int k = i * K, w = K / 2;
                double peak = 0, rest = 0; int cnt = 0;
                for (int j = -w; j <= w; ++j)
                {
                    const double p = norm (x.L[(size_t) (k + j)]) + norm (x.R[(size_t) (k + j)]);
                    if (std::abs (j) <= 1) peak += p; else if (std::abs (j) > 3) { rest += p; ++cnt; }
                }
                h.c[0][(size_t) i] = x.L[(size_t) k]; h.c[1][(size_t) i] = x.R[(size_t) k];
                h.on[(size_t) i] = peak / 3 > 8.0 * rest / std::max (1, cnt) && peak > 1.0e-10;
                if (h.on[(size_t) i]) h.total += peak;
            }
            return h;
        }
        static void align (std::vector<Spec>& sp, int K)
        {
            const int m = (int) sp.size();
            if (m < 2) return;
            std::vector<Harm> h; std::vector<int> order;
            for (int i = 0; i < m; ++i) { h.push_back (harmonics (sp[(size_t) i], K)); order.push_back (i); }
            std::sort (order.begin(), order.end(), [&] (int a, int b) { return h[(size_t) a].total > h[(size_t) b].total; });
            Harm ref = h[(size_t) order[0]];
            const int H = (int) ref.on.size();
            for (int o = 1; o < m; ++o)
            {
                auto& x = sp[(size_t) order[(size_t) o]]; auto& hx = h[(size_t) order[(size_t) o]];
                // first the best shift in time, which turns everything together and keeps the attack of each cycle
                std::vector<C> cross ((size_t) H);
                bool any = false;
                for (int i = 1; i < H; ++i)
                    if (ref.on[(size_t) i] && hx.on[(size_t) i])
                    {
                        const C c = ref.c[0][(size_t) i] * conj (hx.c[0][(size_t) i]) + ref.c[1][(size_t) i] * conj (hx.c[1][(size_t) i]);
                        cross[(size_t) i] = c; any = true;
                    }
                if (! any)
                { for (int i = 1; i < H; ++i) if (hx.on[(size_t) i] && ! ref.on[(size_t) i]) { ref.on[(size_t) i] = true; ref.c[0][(size_t) i] = hx.c[0][(size_t) i]; ref.c[1][(size_t) i] = hx.c[1][(size_t) i]; } continue; }
                double best = -1.0e30, shift = 0;
                for (int t = 0; t < 1440; ++t)
                {
                    double v = 0; const double p = kTwoPi * t / 1440.0;
                    for (int i = 1; i < H; ++i) if (norm (cross[(size_t) i]) > 0) { const C e = polar (1.0, p * i); v += (cross[(size_t) i] * conj (e)).re; }
                    if (v > best) { best = v; shift = p; }
                }
                // then what is left, harmonic by harmonic, eased from one to the next
                std::vector<double> turn[2];
                for (int ch = 0; ch < 2; ++ch)
                {
                    turn[ch].assign ((size_t) H + 1, 0.0);
                    for (int i = 1; i < H; ++i)
                        if (norm (cross[(size_t) i]) > 0)
                            turn[ch][(size_t) i] = wrapPi (arg (ref.c[ch][(size_t) i]) - arg (hx.c[ch][(size_t) i]) - shift * i);
                }
                for (int k = 1; k < (int) x.L.size(); ++k)
                {
                    const double u = (double) k / K; const int i = (int) u;
                    const double z = std::min (1.0, std::max (0.0, (u - i - 0.25) * 2.0)), e = z * z * (3 - 2 * z);
                    for (int ch = 0; ch < 2; ++ch)
                    {
                        const double a = i < H ? turn[ch][(size_t) i] : 0.0, b = i + 1 < H ? turn[ch][(size_t) i + 1] : 0.0;
                        auto& c = ch == 0 ? x.L[(size_t) k] : x.R[(size_t) k];
                        c = c * polar (1.0, shift * u + a + wrapPi (b - a) * e);
                    }
                }
                // a harmonic only this loop has now sets the phase for the loops after it
                for (int i = 1; i < H; ++i)
                    if (hx.on[(size_t) i] && ! ref.on[(size_t) i])
                    { ref.on[(size_t) i] = true; ref.c[0][(size_t) i] = x.L[(size_t) (i * K)]; ref.c[1][(size_t) i] = x.R[(size_t) (i * K)]; }
            }
        }

        // ---- 4. a step between two loops ----
        static void morph (const Spec& A, const Spec& B, double m, int K, Spec& out)
        {
            const int n = (int) A.L.size();
            const auto ea = envelope (A, K), eb = envelope (B, K);
            const auto em = travel (ea, eb, m);
            // the two sounds with their envelopes taken off, and how alike they are around each bin
            std::vector<double> xy ((size_t) n), wa ((size_t) n), wb ((size_t) n), s1 ((size_t) n + 1, 0.0), s2 = s1, s3 = s1;
            double ta = 0, tb = 0;
            for (int k = 0; k < n; ++k) { ta += ea[(size_t) k]; tb += eb[(size_t) k]; }
            const double fa = 1.0e-9 * ta / n + 1.0e-20, fb = 1.0e-9 * tb / n + 1.0e-20;
            for (int k = 0; k < n; ++k)
            {
                wa[(size_t) k] = 1.0 / std::sqrt (ea[(size_t) k] + fa); wb[(size_t) k] = 1.0 / std::sqrt (eb[(size_t) k] + fb);
                const C l = A.L[(size_t) k] * conj (B.L[(size_t) k]), r = A.R[(size_t) k] * conj (B.R[(size_t) k]);
                const double g = wa[(size_t) k] * wb[(size_t) k];
                s1[(size_t) k + 1] = s1[(size_t) k] + (l.re + r.re) * g;
                s2[(size_t) k + 1] = s2[(size_t) k] + (norm (A.L[(size_t) k]) + norm (A.R[(size_t) k])) * wa[(size_t) k] * wa[(size_t) k];
                s3[(size_t) k + 1] = s3[(size_t) k] + (norm (B.L[(size_t) k]) + norm (B.R[(size_t) k])) * wb[(size_t) k] * wb[(size_t) k];
            }
            const double ca = std::cos (0.5 * kPi * m), cb = std::sin (0.5 * kPi * m);
            out.L.resize ((size_t) n); out.R.resize ((size_t) n);
            for (int k = 0; k < n; ++k)
            {
                const int w = std::max (3, K), a = std::max (0, k - w / 2), b = std::min (n, a + w);
                const double x = s1[(size_t) b] - s1[(size_t) a], pa = s2[(size_t) b] - s2[(size_t) a], pb = s3[(size_t) b] - s3[(size_t) a];
                const double p = (ca * ca * pa + cb * cb * pb + 2 * ca * cb * x) / std::max (1, b - a);   // the blend's power here
                const double g = std::sqrt (em[(size_t) k] / std::max (p, 0.02));
                const double ga = g * ca * wa[(size_t) k], gb = g * cb * wb[(size_t) k];
                out.L[(size_t) k] = A.L[(size_t) k] * ga + B.L[(size_t) k] * gb;
                out.R[(size_t) k] = A.R[(size_t) k] * ga + B.R[(size_t) k] * gb;
            }
            out.L[0] = out.R[0] = {};
        }
        // the envelope on the way from a to b: its weight moves along the frequencies (a peak at 300 Hz and one at 900 Hz pass 520 Hz),
        // on a scale nearer to hearing than power, so the quiet top of the spectrum travels too
        static std::vector<double> travel (const std::vector<double>& a, const std::vector<double>& b, double m)
        {
            const int n = (int) a.size(), G = 600;
            const double z = 0.3, step = std::log ((double) (n - 1)) / (G - 1);
            std::vector<double> da ((size_t) G), db ((size_t) G), ca ((size_t) G + 1, 0.0), cb = ca, bin ((size_t) G);
            double ta = 0, tb = 0;
            for (double v : a) ta += v;
            for (double v : b) tb += v;
            for (int j = 0; j < G; ++j)
            {
                bin[(size_t) j] = std::exp (j * step);
                const int k = std::min (n - 1, (int) bin[(size_t) j]);
                da[(size_t) j] = std::pow ((a[(size_t) k] + 1.0e-12 * ta / n) * k, z) + 1.0e-30; db[(size_t) j] = std::pow ((b[(size_t) k] + 1.0e-12 * tb / n) * k, z) + 1.0e-30;
            }
            for (int j = 0; j < G; ++j) { ca[(size_t) j + 1] = ca[(size_t) j] + da[(size_t) j]; cb[(size_t) j + 1] = cb[(size_t) j] + db[(size_t) j]; }
            const double Ma = ca[(size_t) G], Mb = cb[(size_t) G], Mm = std::pow (Ma, 1 - m) * std::pow (Mb, m);
            std::vector<double> x ((size_t) G), v ((size_t) G);
            int q = 0;
            for (int j = 0; j < G; ++j)
            {
                const double u = (ca[(size_t) j] + 0.5 * da[(size_t) j]) / Ma * Mb;       // this point's share, and where b has the same
                while (q < G - 1 && cb[(size_t) q + 1] < u) ++q;
                const double t = q + (u - cb[(size_t) q]) / db[(size_t) q] - 0.5;
                const double slope = (da[(size_t) j] / Ma) / (db[(size_t) q] / Mb);
                x[(size_t) j] = (1 - m) * j + m * t;
                v[(size_t) j] = da[(size_t) j] / Ma * Mm / ((1 - m) + m * slope);
            }
            std::vector<double> e ((size_t) n);
            int i = 0; double tot = 0;
            for (int k = 1; k < n; ++k)
            {
                const double j = std::log ((double) k) / step;
                while (i < G - 2 && x[(size_t) i + 1] < j) ++i;
                const double f = std::min (1.0, std::max (0.0, (j - x[(size_t) i]) / std::max (1.0e-9, x[(size_t) i + 1] - x[(size_t) i])));
                e[(size_t) k] = std::pow (v[(size_t) i] + (v[(size_t) i + 1] - v[(size_t) i]) * f, 1.0 / z) / k;
                tot += e[(size_t) k];
            }
            const double g = std::pow (ta + 1.0e-30, 1 - m) * std::pow (tb + 1.0e-30, m) / (tot + 1.0e-30);
            for (auto& p : e) p *= g;
            return e;
        }

        // ---- 5. Brighten and Grit, by the place on the ladder ----
        void colour (Spec& x, const Loop& lp, const BuildSettings& s, int L, double sr)
        {
            const double hzBin = sr / L * lp.rate, tilt = 9.0 * s.brighten * (lp.x - 0.5);      // dB an octave, around 600 Hz
            for (int k = 0; k < (int) x.L.size(); ++k)
            {
                const double f = k * hzBin;
                double g = f < 12.0 ? 0.0 : 1.0;
                if (g > 0 && tilt != 0) g = std::pow (10.0, std::min (30.0, std::max (-40.0, tilt * std::log2 (f / 600.0))) / 20.0);
                x.L[(size_t) k] = x.L[(size_t) k] * g; x.R[(size_t) k] = x.R[(size_t) k] * g;
            }
            const double drive = s.grit * lp.x;
            if (drive < 0.004) return;
            if (fft2 == nullptr || fft2->size() != 2 * L) fft2 = std::make_unique<Fft> (2 * L);
            std::vector<double> l, r;
            x.to (*fft2, l, r, 2);
            double p = 1.0e-12; for (int i = 0; i < 2 * L; ++i) p += l[(size_t) i] * l[(size_t) i] + r[(size_t) i] * r[(size_t) i];
            const double rms = std::sqrt (p / (4.0 * L)), g = (0.25 + 6.0 * drive * drive) / rms, bias = 0.35 * drive, mix = std::min (1.0, 3.0 * drive);
            for (auto* v : { &l, &r })
                for (auto& y : *v) { const double d = y * g; y = (d + (std::tanh (d + bias) * (1.0 + 0.5 * drive) - std::tanh (bias) - d) * mix) * rms; }
            Spec w; w.from (*fft2, l, r);
            for (int k = 0; k < (int) x.L.size(); ++k) { const bool ok = k * hzBin >= 12.0; x.L[(size_t) k] = ok ? w.L[(size_t) k] * 0.5 : C(); x.R[(size_t) k] = ok ? w.R[(size_t) k] * 0.5 : C(); }
        }

        static double likeness (const Spec& a, const Spec& b, double hzBin)
        {
            double x = 0, pa = 1.0e-18, pb = 1.0e-18;
            for (int k = 1; k < (int) a.L.size(); ++k)
            {
                const size_t i = (size_t) k; const double w = kWeight (k * hzBin);
                x += w * ((a.L[i] * conj (b.L[i])).re + (a.R[i] * conj (b.R[i])).re);
                pa += w * (norm (a.L[i]) + norm (a.R[i])); pb += w * (norm (b.L[i]) + norm (b.R[i]));
            }
            return std::min (1.0, std::max (-0.5, x / std::sqrt (pa * pb)));
        }

        // the wander of the pitch: whole waves per loop, one curve for all the loops; in samples
        static std::vector<double> drift (const BuildSettings& s, int L, double sr)
        {
            if (s.drift < 0.004) return {};
            std::vector<double> w ((size_t) L, 0.0);
            sk::Rng rng; rng.seed (s.seed * 31u + 5u);
            const int M = std::max (2, (int) (3.0 * L / sr));
            double sum = 0; std::vector<std::array<double, 2>> part;
            for (int m = 1; m <= M; ++m) { const double g = (0.4 + 0.6 * rng.uni()) / std::sqrt ((double) m); part.push_back ({ g, kTwoPi * rng.uni() }); sum += g * g; }
            const double dev = 0.02 * s.drift / std::sqrt (0.5 * sum);           // 2 % (35 cents) on average at 100
            for (int m = 1; m <= M; ++m)
            {
                const double amp = dev * part[(size_t) m - 1][0] * L / (kTwoPi * m);
                for (int i = 0; i < L; ++i) w[(size_t) i] += amp * std::sin (kTwoPi * m * (double) i / L + part[(size_t) m - 1][1]);
            }
            return w;
        }

        void finish (const Spec& x, Loop& lp, const std::vector<double>& wander, int L, double sr)
        {
            // level and picture, at the pitch it is heard at
            const double hzBin = sr / L * lp.rate;
            double p = 1.0e-14; std::array<double, kBands> bd {};
            for (int k = 1; k < (int) x.L.size(); ++k)
            {
                const double f = k * hzBin, e = norm (x.L[(size_t) k]) + norm (x.R[(size_t) k]);
                p += e * kWeight (f);
                const int b = (int) (kBands * std::log (std::max (1.0, f) / 40.0) / std::log (400.0));
                if (f >= 40.0 && b < kBands) bd[(size_t) b] += e;
            }
            lp.db = 10 * std::log10 (p / ((double) L * L));                      // (half of both channels' mean squares)
            const double top = *std::max_element (bd.begin(), bd.end()) + 1.0e-18;
            for (int b = 0; b < kBands; ++b) lp.bands[(size_t) b] = (float) std::min (1.0, std::max (0.0, 1.0 + 10 * std::log10 (bd[(size_t) b] / top + 1.0e-9) / 54.0));

            std::vector<double> l, r;
            x.to (*fft, l, r);
            auto wrapped = [L] (const std::vector<double>& v, int pad) { std::vector<float> o ((size_t) (L + 2 * pad)); for (int i = -pad; i < L + pad; ++i) o[(size_t) (i + pad)] = (float) v[(size_t) (((i % L) + L) % L)]; return o; };
            if (! wander.empty())
            {
                double most = 0; for (double w : wander) most = std::max (most, std::abs (w));
                const int pad = std::min (L, (int) most + 24);
                const auto a = wrapped (l, pad), b = wrapped (r, pad);
                const auto& sinc = Sinc::get();
                for (int i = 0; i < L; ++i) sinc.read (a.data(), b.data(), (int) a.size(), i + pad + wander[(size_t) i], 0.98, l[(size_t) i], r[(size_t) i]);
            }
            for (int i = 0; i < L; ++i) lp.peak = std::max ({ lp.peak, std::abs (l[(size_t) i]), std::abs (r[(size_t) i]) });
            lp.L = wrapped (l, kPad); lp.R = wrapped (r, kPad);
        }

        std::array<Cached, kLayers> cache;
        std::unique_ptr<Fft> fft, fft2;
    };
}
