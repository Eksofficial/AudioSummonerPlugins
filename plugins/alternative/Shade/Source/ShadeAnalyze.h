#pragma once

// Shade's ears (plain C++, no JUCE): what a caught sound holds, worked out after the catch, off the audio thread.
//
//   notes      pYIN for the pitch (a 93 ms window, 27 Hz up), hits from the spectral flux, ends where the note has fallen
//   lanes      volume and pitch bend every 5.8 ms, inside each note
//   movement   for sounds with no pitch: how the spectrum slides (the bend), the level of lows, mids and highs, grit, width
//   drums      hits, each called kick, snare or other
//   MIDI       a Standard MIDI File of any of these
//
// Everything works at 44.1 kHz; analyse() resamples. Nothing here is real-time safe: it allocates.
// The settings were chosen on generated practice clips and checked on others (docs/SHADE.md).

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

namespace shd
{
    constexpr double kAsr = 44100.0;     // the rate everything is read at
    constexpr int kHop = 256;            // pitch, hits and lanes: a value every 5.8 ms
    constexpr int kMoveHop = 441;        // movement: a value every 10 ms
    constexpr double kPi = 3.14159265358979323846;

    struct Note { double start = 0, end = 0; int midi = 60; bool hit = false; };
    struct Drum { double time = 0; int kind = 0; };   // 0 kick, 1 snare, 2 other

    inline double hzToMidi (double h) { return 69.0 + 12.0 * std::log2 (h / 440.0); }
    inline double midiToHz (double m) { return 440.0 * std::pow (2.0, (m - 69.0) / 12.0); }

    //==========================================================================
    struct Fft
    {
        explicit Fft (int size) : n (size), tw ((size_t) size / 2), rev ((size_t) size)
        {
            for (int i = 0; i < n / 2; ++i) tw[(size_t) i] = std::polar (1.0, -2.0 * kPi * i / n);
            int bits = 0; while ((1 << bits) < n) ++bits;
            for (int i = 0; i < n; ++i) { int r = 0; for (int b = 0; b < bits; ++b) r |= ((i >> b) & 1) << (bits - 1 - b); rev[(size_t) i] = r; }
        }
        void run (std::complex<double>* x, bool inverse) const
        {
            for (int i = 0; i < n; ++i) if (rev[(size_t) i] > i) std::swap (x[i], x[rev[(size_t) i]]);
            for (int len = 2; len <= n; len <<= 1)
            {
                const int half = len / 2, step = n / len;
                for (int i = 0; i < n; i += len)
                    for (int k = 0; k < half; ++k)
                    {
                        const auto& t = tw[(size_t) (k * step)];
                        const double wr = t.real(), wi = inverse ? -t.imag() : t.imag();
                        const std::complex<double> v = x[i + k + half];
                        const std::complex<double> w (v.real() * wr - v.imag() * wi, v.real() * wi + v.imag() * wr);
                        x[i + k + half] = x[i + k] - w;
                        x[i + k] += w;
                    }
            }
        }
        int n;
        std::vector<std::complex<double>> tw;
        std::vector<int> rev;
    };

    inline bool stopped (const std::atomic<bool>* c) { return c != nullptr && c->load (std::memory_order_relaxed); }

    //==========================================================================
    // A windowed sinc resampler (32 zero crossings a side).
    inline std::vector<float> resample (const float* x, int n, double from, double to)
    {
        if (n <= 0) return {};
        if (std::abs (from - to) < 0.5) return std::vector<float> (x, x + n);
        const double ratio = from / to, cut = std::min (1.0, to / from) * 0.95;
        const int m = (int) std::floor ((double) n / ratio);
        const int half = (int) std::ceil (24.0 / cut);
        constexpr int kSteps = 512;
        std::vector<float> table ((size_t) (half * kSteps + 2), 0.0f);
        for (size_t i = 0; i < table.size(); ++i)
        {
            const double t = (double) i / kSteps, a = t * cut;
            const double w = 0.42 + 0.5 * std::cos (kPi * std::min (1.0, t / half)) + 0.08 * std::cos (2.0 * kPi * std::min (1.0, t / half));
            table[i] = (float) ((a < 1.0e-9 ? 1.0 : std::sin (kPi * a) / (kPi * a)) * cut * w);
        }
        std::vector<float> out ((size_t) std::max (0, m));
        for (int i = 0; i < m; ++i)
        {
            const double p = i * ratio;
            const int c = (int) std::floor (p);
            double s = 0.0;
            for (int k = std::max (0, c - half + 1); k <= std::min (n - 1, c + half); ++k)
            {
                const double d = std::abs (p - k) * kSteps;
                const int di = (int) d;
                if (di + 1 >= (int) table.size()) continue;
                s += x[k] * (table[(size_t) di] + (d - di) * (table[(size_t) di + 1] - table[(size_t) di]));
            }
            out[(size_t) i] = (float) s;
        }
        return out;
    }

    //==========================================================================
    // Root of the mean square of `frame` samples centred on every hop (silence beyond the ends).
    inline std::vector<double> rms (const float* y, int n, int frame, int hop)
    {
        const int T = n / hop + 1;
        std::vector<double> out ((size_t) T);
        for (int t = 0; t < T; ++t)
        {
            const int a = t * hop - frame / 2;
            double s = 0.0;
            for (int i = std::max (0, a); i < std::min (n, a + frame); ++i) s += (double) y[i] * y[i];
            out[(size_t) t] = std::sqrt (s / frame);
        }
        return out;
    }

    //==========================================================================
    // Mel bands (Slaney's scale, each band of unit area), as librosa makes them.
    struct Mel
    {
        Mel (int nfft, int bands, double fmax) : bins (nfft / 2 + 1), n (bands), w ((size_t) bands * (size_t) (nfft / 2 + 1), 0.0f)
        {
            auto toMel = [] (double f) { return f < 1000.0 ? f / (200.0 / 3.0) : 15.0 + std::log (f / 1000.0) / (std::log (6.4) / 27.0); };
            auto toHz = [] (double m) { return m < 15.0 ? m * (200.0 / 3.0) : 1000.0 * std::exp ((std::log (6.4) / 27.0) * (m - 15.0)); };
            std::vector<double> pts ((size_t) bands + 2);
            for (int i = 0; i < bands + 2; ++i) pts[(size_t) i] = toHz (toMel (fmax) * i / (bands + 1));
            for (int b = 0; b < bands; ++b)
            {
                const double lo = pts[(size_t) b], mid = pts[(size_t) b + 1], hi = pts[(size_t) b + 2], norm = 2.0 / (hi - lo);
                for (int k = 0; k < bins; ++k)
                {
                    const double f = k * kAsr / nfft;
                    const double v = std::max (0.0, std::min ((f - lo) / (mid - lo), (hi - f) / (hi - mid)));
                    w[(size_t) (b * bins + k)] = (float) (v * norm);
                }
            }
        }
        int bins, n;
        std::vector<float> w;
    };

    // Power spectrum of the Hann-windowed frame centred on sample `at` (zeros beyond the ends).
    inline void powerAt (const float* y, int n, int at, int nfft, const Fft& fft, std::vector<std::complex<double>>& buf, std::vector<double>& out)
    {
        buf.assign ((size_t) nfft, {});
        for (int i = 0; i < nfft; ++i)
        {
            const int s = at - nfft / 2 + i;
            if (s >= 0 && s < n) buf[(size_t) i] = y[s] * (0.5 - 0.5 * std::cos (2.0 * kPi * i / nfft));
        }
        fft.run (buf.data(), false);
        out.resize ((size_t) nfft / 2 + 1);
        for (int k = 0; k <= nfft / 2; ++k) out[(size_t) k] = std::norm (buf[(size_t) k]);
    }

    // Onset strength: how much the mel spectrum (dB) rose against two frames back, the band beside counted too (superflux).
    inline std::vector<double> flux (const float* y, int n)
    {
        constexpr int nfft = 1024, bands = 128, lag = 2;
        const int T = n / kHop + 1;
        static const Mel mel (nfft, bands, 16000.0);
        Fft fft (nfft);
        std::vector<std::complex<double>> buf;
        std::vector<double> p;
        std::vector<float> S ((size_t) T * bands);
        float top = -1.0e9f;
        for (int t = 0; t < T; ++t)
        {
            powerAt (y, n, t * kHop, nfft, fft, buf, p);
            for (int b = 0; b < bands; ++b)
            {
                double s = 0.0;
                const float* w = &mel.w[(size_t) b * (size_t) mel.bins];
                for (int k = 0; k < mel.bins; ++k) if (w[k] != 0.0f) s += w[k] * p[(size_t) k];
                const float db = (float) (10.0 * std::log10 (std::max (1.0e-10, s)));
                S[(size_t) t * bands + (size_t) b] = db;
                top = std::max (top, db);
            }
        }
        for (auto& v : S) v = std::max (v, top - 80.0f);
        std::vector<double> out ((size_t) T, 0.0);
        const int shift = lag + 2048 / (2 * kHop);          // where librosa puts the value
        for (int t = lag; t < T; ++t)
        {
            const int to = t - lag + shift;
            if (to >= T) break;
            double s = 0.0;
            for (int b = 0; b < bands; ++b)
            {
                const float* r = &S[(size_t) (t - lag) * bands];
                const float ref = std::max (r[b], std::max (r[std::max (0, b - 1)], r[std::min (bands - 1, b + 1)]));
                s += std::max (0.0f, S[(size_t) t * bands + (size_t) b] - ref);
            }
            out[(size_t) to] = s / bands;
        }
        return out;
    }

    // librosa's greedy peak picker, on the values over their maximum.
    inline std::vector<int> peaks (const std::vector<double>& in, double delta)
    {
        constexpr int preMax = 6, postMax = 6, preAvg = 20, postAvg = 20;
        const int wait = (int) (0.06 / (kHop / kAsr)), n = (int) in.size();
        std::vector<int> out;
        if (n == 0) return out;
        double top = 0.0; for (double v : in) top = std::max (top, v);
        std::vector<double> x (in); for (auto& v : x) v /= top + 1.0e-9;
        auto maxOf = [&] (int a, int b) { double m = -1.0e18; for (int i = a; i < b; ++i) m = std::max (m, x[(size_t) i]); return m; };
        auto meanOf = [&] (int a, int b) { double s = 0.0; for (int i = a; i < b; ++i) s += x[(size_t) i]; return s / std::max (1, b - a); };
        int i = 1;
        if (x[0] >= maxOf (0, std::min (postMax, n)) && x[0] >= meanOf (0, std::min (postAvg, n)) + delta) { out.push_back (0); i = wait + 1; }
        while (i < n)
        {
            if (x[(size_t) i] != maxOf (std::max (0, i - preMax), std::min (i + postMax, n))) { ++i; continue; }
            if (x[(size_t) i] < meanOf (std::max (0, i - preAvg), std::min (i + postAvg, n)) + delta) { ++i; continue; }
            out.push_back (i);
            i += wait + 1;
        }
        return out;
    }

    //==========================================================================
    // pYIN (Mauch and Dixon), following librosa's version: a pitch every hop, 0 where there is none.
    inline std::vector<double> pyin (const float* y, int n, double fmin, double fmax, int frame, const std::atomic<bool>* cancel = nullptr)
    {
        const int T = n / kHop + 1;
        std::vector<double> f0 ((size_t) T, 0.0);
        const int minP = (int) std::floor (kAsr / fmax), maxP = std::min ((int) std::ceil (kAsr / fmin), frame - 1), nP = maxP - minP + 1;
        constexpr int perSemi = 10, nThr = 100;
        const int nBins = (int) std::floor (12 * perSemi * std::log2 (fmax / fmin)) + 1;

        double thr[nThr], beta[nThr];
        {
            auto cdf = [] (double x) { return 1.0 - std::pow (1.0 - x, 19.0) - 19.0 * x * std::pow (1.0 - x, 18.0); };   // Beta(2, 18)
            for (int i = 0; i < nThr; ++i) { thr[i] = (double) (i + 1) / nThr; beta[i] = cdf (thr[i]) - cdf ((double) i / nThr); }
        }

        int nfft = 1; while (nfft < frame + maxP + 1) nfft <<= 1;
        Fft fft (nfft);
        std::vector<std::complex<double>> buf ((size_t) nfft);
        std::vector<double> x ((size_t) frame), d ((size_t) maxP + 1), cmn ((size_t) nP), cum ((size_t) frame);

        struct Cand { int bin; float p; double hz; };
        std::vector<std::vector<Cand>> cands ((size_t) T);
        std::vector<double> voiced ((size_t) T, 0.0);

        for (int t = 0; t < T; ++t)
        {
            if (stopped (cancel)) return f0;
            const int a = t * kHop - frame / 2;
            double e = 0.0;
            for (int i = 0; i < frame; ++i) { const int s = a + i; x[(size_t) i] = s >= 0 && s < n ? (double) y[s] : 0.0; e += x[(size_t) i] * x[(size_t) i]; cum[(size_t) i] = e; }
            if (e < 1.0e-9) continue;
            for (int i = 0; i < nfft; ++i) buf[(size_t) i] = i < frame ? x[(size_t) i] : 0.0;
            fft.run (buf.data(), false);
            for (auto& c : buf) c = std::norm (c);
            fft.run (buf.data(), true);
            const double r0 = buf[0].real() / nfft;
            d[0] = 0.0;
            for (int k = 1; k <= maxP; ++k) d[(size_t) k] = 2.0 * (r0 - buf[(size_t) k].real() / nfft) - cum[(size_t) (k - 1)];
            double run = 0.0;
            for (int k = 1; k <= maxP; ++k)
            {
                run += d[(size_t) k];
                if (k >= minP) cmn[(size_t) (k - minP)] = d[(size_t) k] / (run / k + 1.0e-300);
            }

            // the troughs, and for each threshold how likely each one under it is (a shorter period likelier)
            std::vector<int> tr;
            if (nP > 1 && cmn[0] < cmn[1]) tr.push_back (0);
            for (int i = 1; i < nP; ++i)
                if (cmn[(size_t) i] < cmn[(size_t) i - 1] && (i == nP - 1 || cmn[(size_t) i] <= cmn[(size_t) i + 1])) tr.push_back (i);
            if (tr.empty()) continue;
            std::vector<double> prob (tr.size(), 0.0);
            int gmin = 0;
            for (size_t j = 1; j < tr.size(); ++j) if (cmn[(size_t) tr[j]] < cmn[(size_t) tr[(size_t) gmin]]) gmin = (int) j;
            double below = 0.0;
            for (int th = 0; th < nThr; ++th)
            {
                int count = 0;
                for (int i : tr) if (cmn[(size_t) i] < thr[th]) ++count;
                if (! (cmn[(size_t) tr[(size_t) gmin]] < thr[th])) below += beta[th];
                if (count == 0 || beta[th] < 1.0e-12) continue;
                const double lam = 2.0, norm = (1.0 - std::exp (-lam)) / (1.0 - std::exp (-lam * count));
                double w = norm;
                const double step = std::exp (-lam);
                for (size_t j = 0; j < tr.size(); ++j)
                    if (cmn[(size_t) tr[j]] < thr[th]) { prob[j] += w * beta[th]; w *= step; }
            }
            prob[(size_t) gmin] += 0.01 * below;

            double sum = 0.0;
            for (size_t j = 0; j < tr.size(); ++j)
            {
                if (prob[j] <= 0.0) continue;
                const int i = tr[j];
                double shift = 0.0;
                if (i > 0 && i < nP - 1)
                {
                    const double c = cmn[(size_t) i], p1 = cmn[(size_t) i + 1], m1 = cmn[(size_t) i - 1];
                    const double A = p1 + m1 - 2.0 * c, B = 0.5 * (p1 - m1);
                    if (std::abs (B) < std::abs (A)) shift = -B / A;
                }
                const double hz = kAsr / (minP + i + shift);
                const int bin = (int) std::max (0.0, std::min ((double) nBins - 1, std::round (12.0 * perSemi * std::log2 (hz / fmin))));
                bool merged = false;
                for (auto& c : cands[(size_t) t]) if (c.bin == bin) { c.p = (float) prob[j]; c.hz = hz; merged = true; }   // (the last one wins, as there)
                if (! merged) cands[(size_t) t].push_back ({ bin, (float) prob[j], hz });
            }
            for (const auto& c : cands[(size_t) t]) sum += c.p;
            voiced[(size_t) t] = std::min (1.0, std::max (0.0, sum));
        }

        // Viterbi over (pitch bin, voiced or not): a note may move 35.92 octaves a second, triangle-weighted
        const int semis = (int) std::lround (35.92 * 12 * kHop / kAsr), width = semis * perSemi + 1, half = width / 2;
        std::vector<double> tri ((size_t) width);
        for (int k = 0; k < width; ++k) tri[(size_t) k] = (double) std::min (k + 1, width - k) / ((width + 1) / 2);
        std::vector<double> rowSum ((size_t) nBins, 0.0);
        for (int i = 0; i < nBins; ++i) for (int k = 0; k < width; ++k) { const int j = i - half + k; if (j >= 0 && j < nBins) rowSum[(size_t) i] += tri[(size_t) k]; }
        std::vector<float> logT ((size_t) nBins * (size_t) width, -1.0e30f);   // from bin i to bin i - half + k
        for (int i = 0; i < nBins; ++i)
            for (int k = 0; k < width; ++k)
            {
                const double v = tri[(size_t) k] / rowSum[(size_t) i];
                if (v >= 1.0e-4) logT[(size_t) i * (size_t) width + (size_t) k] = (float) std::log (v);
            }
        const float stay = (float) std::log (0.99), swap = (float) std::log (0.01);
        const int S = 2 * nBins;
        std::vector<float> acc ((size_t) S), next ((size_t) S), obs ((size_t) S);
        std::vector<uint16_t> from ((size_t) T * (size_t) S, 0);
        auto observe = [&] (int t)
        {
            std::fill (obs.begin(), obs.end(), (float) std::log (1.0e-37));
            const float un = (float) std::log ((1.0 - voiced[(size_t) t]) / nBins + 1.0e-37);
            for (int i = 0; i < nBins; ++i) obs[(size_t) (nBins + i)] = un;
            for (const auto& c : cands[(size_t) t]) obs[(size_t) c.bin] = (float) std::log ((double) c.p + 1.0e-37);
        };
        observe (0);
        for (int s = 0; s < S; ++s) acc[(size_t) s] = obs[(size_t) s] - (float) std::log ((double) S);
        std::vector<float> best ((size_t) nBins * 2);
        std::vector<uint16_t> arg ((size_t) nBins * 2);
        for (int t = 1; t < T; ++t)
        {
            if (stopped (cancel)) return f0;
            // the best way into bin j from each of the two voicings
            std::fill (best.begin(), best.end(), -3.0e30f);
            for (int v = 0; v < 2; ++v)
                for (int i = 0; i < nBins; ++i)
                {
                    const float a = acc[(size_t) (v * nBins + i)];
                    const float* lt = &logT[(size_t) i * (size_t) width];
                    const int k0 = std::max (0, half - i), k1 = std::min (width, nBins + half - i);
                    for (int k = k0; k < k1; ++k)
                    {
                        const int j = i - half + k;
                        const float c = a + lt[k];
                        if (c > best[(size_t) (v * nBins + j)]) { best[(size_t) (v * nBins + j)] = c; arg[(size_t) (v * nBins + j)] = (uint16_t) i; }
                    }
                }
            observe (t);
            for (int v = 0; v < 2; ++v)
                for (int j = 0; j < nBins; ++j)
                {
                    const float same = best[(size_t) (v * nBins + j)] + stay, other = best[(size_t) ((1 - v) * nBins + j)] + swap;
                    const int s = v * nBins + j;
                    if (same >= other) { next[(size_t) s] = same + obs[(size_t) s]; from[(size_t) t * (size_t) S + (size_t) s] = (uint16_t) (v * nBins + arg[(size_t) (v * nBins + j)]); }
                    else { next[(size_t) s] = other + obs[(size_t) s]; from[(size_t) t * (size_t) S + (size_t) s] = (uint16_t) ((1 - v) * nBins + arg[(size_t) ((1 - v) * nBins + j)]); }
                }
            acc.swap (next);
        }
        int s = 0;
        for (int i = 1; i < S; ++i) if (acc[(size_t) i] > acc[(size_t) s]) s = i;
        for (int t = T - 1; t >= 0; --t)
        {
            if (s < nBins)
            {
                double hz = fmin * std::pow (2.0, (double) s / (12 * perSemi));
                // (finer than the bin: the candidate that stood in it)
                for (const auto& c : cands[(size_t) t]) if (c.bin == s) hz = c.hz;
                f0[(size_t) t] = hz;
            }
            if (t > 0) s = from[(size_t) t * (size_t) S + (size_t) s];
        }
        return f0;
    }

    //==========================================================================
    struct NoteSettings
    {
        double delta = 0.16, jump = 0.8, drop = 18, gate = 35, minLen = 0.09, voiced = 0.4, shift = 0.02;
    };

    inline double median (std::vector<double>& v)
    {
        if (v.empty()) return 0.0;
        const size_t m = v.size() / 2;
        std::nth_element (v.begin(), v.begin() + (long) m, v.end());
        double hi = v[m];
        if (v.size() % 2) return hi;
        std::nth_element (v.begin(), v.begin() + (long) m - 1, v.end());
        return 0.5 * (hi + v[m - 1]);
    }

    // Pitch, hits and level into notes.
    inline std::vector<Note> segment (const std::vector<double>& f0, const std::vector<double>& fl, const std::vector<double>& rm, const NoteSettings& p)
    {
        const int n = (int) std::min (f0.size(), std::min (fl.size(), rm.size()));
        std::vector<Note> out;
        if (n < 2) return out;
        const double t = kHop / kAsr;
        std::vector<double> db ((size_t) n), st ((size_t) n);
        double top = -1000.0;
        for (int i = 0; i < n; ++i) { db[(size_t) i] = 20.0 * std::log10 (rm[(size_t) i] + 1.0e-9); top = std::max (top, db[(size_t) i]); }
        std::vector<char> active ((size_t) n);
        for (int i = 0; i < n; ++i) { active[(size_t) i] = db[(size_t) i] > std::max (-55.0, top - p.gate); st[(size_t) i] = f0[(size_t) i] > 0 ? hzToMidi (std::max (f0[(size_t) i], 1.0e-3)) : std::numeric_limits<double>::quiet_NaN(); }
        const auto ons = peaks (std::vector<double> (fl.begin(), fl.begin() + n), p.delta);
        std::vector<int> bounds (ons);
        const int win = (int) (0.04 / t);
        int last = -99;
        for (int i = win; i < n - win; ++i)
        {
            std::vector<double> a, b;
            for (int k = i - win; k < i; ++k) if (std::isfinite (st[(size_t) k])) a.push_back (st[(size_t) k]);
            for (int k = i; k < i + win; ++k) if (std::isfinite (st[(size_t) k])) b.push_back (st[(size_t) k]);
            if ((int) a.size() <= win / 2 || (int) b.size() <= win / 2) continue;
            double mean = 0.0; for (double v : b) mean += v; mean /= (double) b.size();
            double var = 0.0; for (double v : b) var += (v - mean) * (v - mean); var /= (double) b.size();
            if (std::abs (median (b) - median (a)) > p.jump && std::sqrt (var) < 0.5 && i - last > 2 * win)
            {
                bool close = false;
                for (int o : ons) if (std::abs (i - o) < win * 2) close = true;
                if (! close) bounds.push_back (i);
                last = i;
            }
        }
        for (int i = 1; i < n; ++i) if (active[(size_t) i] && ! active[(size_t) i - 1]) bounds.push_back (i);
        std::sort (bounds.begin(), bounds.end());
        bounds.erase (std::unique (bounds.begin(), bounds.end()), bounds.end());
        bounds.push_back (n);
        std::vector<Note> notes;
        for (size_t k = 0; k + 1 < bounds.size(); ++k)
        {
            const int a = bounds[k], b = bounds[k + 1];
            int s = -1;
            for (int i = a; i < b; ++i) if (active[(size_t) i]) { s = i; break; }
            if (s < 0) continue;
            int pk = s;
            for (int i = s; i < b; ++i) if (db[(size_t) i] > db[(size_t) pk]) pk = i;
            const double peak = db[(size_t) pk];
            int e = s;
            while (e < b && (e <= pk || (db[(size_t) e] > peak - p.drop && active[(size_t) e]))) ++e;
            if ((e - s) * t < p.minLen) continue;
            std::vector<double> vals, all;
            for (int i = s; i < e; ++i) if (std::isfinite (st[(size_t) i])) { all.push_back (st[(size_t) i]); if (i >= s + (int) (0.02 / t)) vals.push_back (st[(size_t) i]); }
            if ((double) all.size() / (e - s) < p.voiced) continue;
            if (vals.size() < 3) vals = all;
            Note nt;
            nt.start = std::max (0.0, s * t - p.shift);
            nt.end = e * t;
            nt.midi = (int) std::nearbyint (median (vals));
            nt.hit = std::any_of (ons.begin(), ons.end(), [&] (int o) { return std::abs (a - o) <= 3; });
            notes.push_back (nt);
        }
        for (const auto& nt : notes)
        {
            if (! out.empty() && nt.midi == out.back().midi && ! nt.hit && nt.start - out.back().end < 0.03) out.back().end = nt.end;
            else out.push_back (nt);
        }
        return out;
    }

    inline std::vector<double> medianFilter (const std::vector<double>& x, int size)
    {
        const int n = (int) x.size(), h = size / 2;
        std::vector<double> out ((size_t) n), w;
        for (int i = 0; i < n; ++i)
        {
            w.clear();
            for (int k = i - h; k <= i + h; ++k)
            {
                int j = k; while (j < 0 || j >= n) j = j < 0 ? -j - 1 : 2 * n - j - 1;   // reflected at the ends
                w.push_back (x[(size_t) j]);
            }
            std::nth_element (w.begin(), w.begin() + h, w.end());
            out[(size_t) i] = w[(size_t) h];
        }
        return out;
    }

    // Volume (0..1) and bend (semitones from its note) every hop. f0: a shorter-window track, so vibrato is kept.
    struct Lanes { std::vector<float> volume, bend; };

    inline Lanes lanes (const std::vector<double>& rm, const std::vector<Note>& notes, const std::vector<double>& f0)
    {
        const int n = (int) std::min (rm.size(), f0.size());
        Lanes L;
        L.volume.assign ((size_t) n, 0.0f);
        L.bend.assign ((size_t) n, 0.0f);
        double top = 1.0e-12;
        for (double v : rm) top = std::max (top, v);
        for (int i = 0; i < n; ++i) L.volume[(size_t) i] = (float) (rm[(size_t) i] / top);
        for (const auto& nt : notes)
        {
            const int a = std::max (0, (int) (nt.start * kAsr / kHop)), b = std::min (n, (int) (nt.end * kAsr / kHop) + 1);
            std::vector<int> at;
            std::vector<double> v;
            for (int i = a; i < b; ++i) if (f0[(size_t) i] > 0) { at.push_back (i); v.push_back (hzToMidi (f0[(size_t) i]) - nt.midi); }
            if (at.size() < 3) continue;
            {
                // a pitch far off right at an end is the neighbouring note's, not a bend
                auto copy = v;
                const double mid = median (copy), edge = 0.08 * kAsr / kHop;
                std::vector<int> at2; std::vector<double> v2;
                for (size_t k = 0; k < at.size(); ++k)
                    if (! ((at[k] - a < edge || b - at[k] < edge) && std::abs (v[k] - mid) > 2.0)) { at2.push_back (at[k]); v2.push_back (v[k]); }
                if (at2.size() >= 3) { at.swap (at2); v.swap (v2); }
            }
            const auto m = medianFilter (v, 5);
            size_t k = 0;
            for (int i = a; i < b; ++i)
            {
                while (k + 1 < at.size() && at[k + 1] <= i) ++k;
                double val = m[k];
                if (i > at[k] && k + 1 < at.size()) val = m[k] + (m[k + 1] - m[k]) * (double) (i - at[k]) / (at[k + 1] - at[k]);
                L.bend[(size_t) i] = (float) std::min (12.0, std::max (-12.0, val));
            }
        }
        return L;
    }

    //==========================================================================
    // Movement: for sounds with no note to speak of. Seven curves, a value every 10 ms.
    struct Movement
    {
        enum { bend = 0, level, low, mid, high, grit, width, bright, kCurves };
        std::array<std::vector<float>, kCurves> c;   // bend: semitones; level: dB; low/mid/high: 0..1 over -60..0 dB; grit, width: 0..1; bright: Hz
        float top = 1.0f;                            // what the loudest band measured (so the lanes can be played back)
        int size() const { return (int) c[level].size(); }
    };

    namespace detail
    {
        // one log-frequency spectrogram (36 bins an octave), dB below its frame's top, smoothed across pitch
        struct LogSpec
        {
            int bins = 0, T = 0;
            std::vector<float> v;                    // [t * bins + k]
            std::vector<double> top;
        };

        inline LogSpec logSpec (const float* y, int n, int T, int nfft, double lo, double hi, double floorDb, double sigma)
        {
            constexpr int perOct = 36;
            LogSpec s;
            s.T = T;
            s.bins = (int) (std::log2 (hi / lo) * perOct);
            s.v.assign ((size_t) T * (size_t) s.bins, 0.0f);
            s.top.assign ((size_t) T, 0.0);
            Fft fft (nfft);
            std::vector<std::complex<double>> buf;
            std::vector<double> p, g ((size_t) s.bins), sm ((size_t) s.bins);
            const int rad = (int) (4.0 * sigma + 0.5);
            std::vector<double> k ((size_t) (2 * rad + 1));
            double ks = 0.0;
            for (int i = -rad; i <= rad; ++i) { k[(size_t) (i + rad)] = std::exp (-0.5 * i * i / (sigma * sigma)); ks += k[(size_t) (i + rad)]; }
            for (auto& v : k) v /= ks;
            for (int t = 0; t < T; ++t)
            {
                powerAt (y, n, t * kMoveHop, nfft, fft, buf, p);
                const double scale = 2.0 / nfft;                       // (the window's sum is nfft / 2)
                for (int b = 0; b < s.bins; ++b)
                {
                    const double f = lo * std::pow (2.0, (double) b / perOct) * nfft / kAsr;
                    const int i0 = std::min ((int) f, nfft / 2), i1 = std::min (i0 + 1, nfft / 2);
                    const double a0 = std::sqrt (p[(size_t) i0]), a1 = std::sqrt (p[(size_t) i1]);
                    g[(size_t) b] = (a0 + (f - i0) * (a1 - a0)) * scale;
                }
                double top = -1.0e9;
                for (int b = 0; b < s.bins; ++b)
                {
                    double a = 0.0;
                    for (int i = -rad; i <= rad; ++i)
                    {
                        int j = b + i; while (j < 0 || j >= s.bins) j = j < 0 ? -j - 1 : 2 * s.bins - j - 1;
                        a += k[(size_t) (i + rad)] * g[(size_t) j];
                    }
                    sm[(size_t) b] = 20.0 * std::log10 (a + 1.0e-9);
                    top = std::max (top, sm[(size_t) b]);
                }
                s.top[(size_t) t] = top;
                for (int b = 0; b < s.bins; ++b) s.v[(size_t) t * (size_t) s.bins + (size_t) b] = (float) (std::max (sm[(size_t) b], top - floorDb) - (top - floorDb));
            }
            return s;
        }

        struct Link { int from, to; double semis, weight; };

        // how far the spectrum slid between frame pairs (lags in frames)
        inline void slides (const LogSpec& s, const int* lags, int nLags, int maxShift, double minCorr, std::vector<Link>& out, const std::atomic<bool>* cancel)
        {
            double all = -1.0e9;
            for (double v : s.top) all = std::max (all, v);
            std::vector<double> sc ((size_t) (2 * maxShift + 1));
            const int n = s.bins;
            for (int li = 0; li < nLags; ++li)
            {
                const int lag = lags[li];
                for (int t = 0; t + lag < s.T; ++t)
                {
                    if (stopped (cancel)) return;
                    if (! (s.top[(size_t) t] > all - 55.0 && s.top[(size_t) (t + lag)] > all - 55.0)) continue;
                    const float* a = &s.v[(size_t) t * (size_t) n];
                    const float* b = &s.v[(size_t) (t + lag) * (size_t) n];
                    for (int sh = -maxShift; sh <= maxShift; ++sh)
                    {
                        const float* x = a + std::max (0, -sh);
                        const float* z = b + std::max (0, sh);
                        const int len = n - std::abs (sh);
                        double mx = 0, mz = 0;
                        for (int i = 0; i < len; ++i) { mx += x[i]; mz += z[i]; }
                        mx /= len; mz /= len;
                        double xz = 0, xx = 0, zz = 0;
                        for (int i = 0; i < len; ++i) { const double u = x[i] - mx, w = z[i] - mz; xz += u * w; xx += u * u; zz += w * w; }
                        sc[(size_t) (sh + maxShift)] = xz / (std::sqrt (xx * zz) + 1.0e-9);
                    }
                    int i = 0;
                    for (int k = 1; k < 2 * maxShift + 1; ++k) if (sc[(size_t) k] > sc[(size_t) i]) i = k;
                    const double c = sc[(size_t) i];
                    if (c <= minCorr) continue;
                    double d = 0.0;
                    const int ic = std::max (1, std::min (2 * maxShift - 1, i));
                    if (i == ic)
                    {
                        const double y0 = sc[(size_t) ic - 1], y1 = sc[(size_t) ic], y2 = sc[(size_t) ic + 1], den = y0 - 2 * y1 + y2;
                        if (den < -1.0e-12) d = std::max (-0.5, std::min (0.5, 0.5 * (y0 - y2) / den));
                    }
                    out.push_back ({ t, t + lag, (i - maxShift + d) * 12.0 / 36.0, c });
                }
            }
        }

        // the curve that agrees best with all the frame pairs: reweighted least squares on a banded matrix
        inline std::vector<double> integrate (const std::vector<Link>& links, int T, double smooth, const std::atomic<bool>* cancel)
        {
            std::vector<double> b ((size_t) T, 0.0);
            if (links.empty() || T < 3) return b;
            int band = 2;
            for (const auto& l : links) band = std::max (band, l.to - l.from);
            const int W = band + 1;
            std::vector<double> w (links.size());
            for (size_t i = 0; i < links.size(); ++i) w[i] = links[i].weight;
            std::vector<double> M ((size_t) T * (size_t) W), rhs ((size_t) T);
            for (int it = 0; it < 6; ++it)
            {
                if (stopped (cancel)) return b;
                std::fill (M.begin(), M.end(), 0.0);
                std::fill (rhs.begin(), rhs.end(), 0.0);
                auto at = [&] (int row, int col) -> double& { return M[(size_t) row * (size_t) W + (size_t) (row - col)]; };   // lower half: col <= row
                for (size_t i = 0; i < links.size(); ++i)
                {
                    const auto& l = links[i];
                    at (l.from, l.from) += w[i]; at (l.to, l.to) += w[i]; at (l.to, l.from) -= w[i];
                    rhs[(size_t) l.to] += w[i] * l.semis; rhs[(size_t) l.from] -= w[i] * l.semis;
                }
                for (int r = 0; r + 2 < T; ++r)        // second difference
                {
                    const double v[3] = { 1, -2, 1 };
                    for (int i = 0; i < 3; ++i) for (int j = 0; j <= i; ++j) at (r + i, r + j) += smooth * v[i] * v[j];
                }
                for (int r = 0; r + 1 < T; ++r) { at (r, r) += 0.02; at (r + 1, r + 1) += 0.02; at (r + 1, r) -= 0.02; }
                for (int r = 0; r < T; ++r) at (r, r) += 1.0e-6;
                // Cholesky in place
                for (int r = 0; r < T; ++r)
                {
                    for (int c = std::max (0, r - band); c <= r; ++c)
                    {
                        double s = at (r, c);
                        for (int k = std::max (0, r - band); k < c; ++k) s -= at (r, k) * at (c, k);
                        if (c == r) at (r, r) = std::sqrt (std::max (s, 1.0e-12));
                        else at (r, c) = s / at (c, c);
                    }
                }
                for (int r = 0; r < T; ++r) { double s = rhs[(size_t) r]; for (int k = std::max (0, r - band); k < r; ++k) s -= at (r, k) * b[(size_t) k]; b[(size_t) r] = s / at (r, r); }
                for (int r = T - 1; r >= 0; --r) { double s = b[(size_t) r]; for (int k = r + 1; k < std::min (T, r + band + 1); ++k) s -= at (k, r) * b[(size_t) k]; b[(size_t) r] = s / at (r, r); }
                for (size_t i = 0; i < links.size(); ++i)
                {
                    const double res = std::abs (b[(size_t) links[i].to] - b[(size_t) links[i].from] - links[i].semis);
                    w[i] = links[i].weight * std::min (1.0, 1.0 / (res + 1.0e-9));
                }
            }
            return b;
        }
    }

    // L, R at 44.1 kHz (R may be L).
    inline Movement movement (const float* L, const float* R, int n, const std::atomic<bool>* cancel = nullptr)
    {
        Movement m;
        std::vector<float> mono ((size_t) std::max (0, n)), side ((size_t) std::max (0, n));
        for (int i = 0; i < n; ++i) { mono[(size_t) i] = 0.5f * (L[i] + R[i]); side[(size_t) i] = 0.5f * (L[i] - R[i]); }
        const float* y = mono.data();
        const int T = n / kMoveHop + 1;
        std::vector<double> level ((size_t) T), bright ((size_t) T), grit ((size_t) T), width ((size_t) T);
        auto energy = [n] (const float* x, int i) { double s = 0.0; const int a = i * kMoveHop - 661; for (int k = std::max (0, a); k < std::min (n, a + 1323); ++k) s += (double) x[k] * x[k]; return s / 1323.0; };
        Fft fft (2048);
        std::vector<std::complex<double>> buf;
        std::vector<double> p;
        for (int t = 0; t < T; ++t)
        {
            if (stopped (cancel)) return m;
            const double e = energy (y, t);
            level[(size_t) t] = 10.0 * std::log10 (e + 1.0e-10);
            width[(size_t) t] = std::min (1.0, std::sqrt (energy (side.data(), t) / (e + 1.0e-12)));
            powerAt (y, n, t * kMoveHop, 2048, fft, buf, p);
            double E = 1.0e-12, c = 0.0, lg = 0.0, am = 0.0; int cnt = 0;
            for (int k = 1; k <= 1024; ++k)
            {
                const double f = k * kAsr / 2048, v = p[(size_t) k] / (1024.0 * 1024.0);
                E += v; c += std::log2 (f) * v;
                if (f > 1000.0 && f < 8000.0) { lg += std::log (v + 1.0e-12); am += v; ++cnt; }   // noisiness is read above the body of the sound
            }
            bright[(size_t) t] = std::pow (2.0, c / E);
            grit[(size_t) t] = std::exp (lg / cnt) / (am / cnt + 1.0e-12);
        }

        const auto lows = detail::logSpec (y, n, T, 8192, 30.0, 400.0, 30.0, 1.0);
        const auto highs = detail::logSpec (y, n, T, 2048, 300.0, 12000.0, 30.0, 1.0);
        std::vector<detail::Link> lo, hi;
        const int lagLo[3] = { 4, 12, 36 }, lagHi[3] = { 3, 10, 30 };
        detail::slides (lows, lagLo, 3, 30, 0.6, lo, cancel);
        detail::slides (highs, lagHi, 3, 30, 0.6, hi, cancel);
        std::vector<double> wl ((size_t) T);
        for (int t = 0; t < T; ++t)
        {
            const double a = std::pow (10.0, lows.top[(size_t) t] / 20.0), b = std::pow (10.0, highs.top[(size_t) t] / 20.0);
            wl[(size_t) t] = a / (a + b * 2 + 1.0e-9);
        }
        std::vector<detail::Link> links;
        for (auto l : lo) { l.weight = wl[(size_t) l.to] * std::pow (l.weight, 4.0); links.push_back (l); }
        for (auto l : hi) { l.weight = (1.0 - wl[(size_t) l.to]) * std::pow (l.weight, 4.0); links.push_back (l); }
        auto bend = detail::integrate (links, T, 3.0, cancel);

        double top = -200.0;
        for (double v : level) top = std::max (top, v);
        int first = 0;
        for (int t = 0; t < T; ++t) if (level[(size_t) t] > top - 30.0) { first = t; break; }
        const double zero = bend[(size_t) first];
        for (auto& v : bend) v -= zero;
        std::vector<char> live ((size_t) T);
        int firstLive = -1, lastLive = -1;
        for (int t = 0; t < T; ++t) { live[(size_t) t] = level[(size_t) t] > top - 45.0; if (live[(size_t) t]) { if (firstLive < 0) firstLive = t; lastLive = t; } }
        if (firstLive >= 0)
        {
            // nothing to hear: no movement (bridge the gaps, hold the ends)
            int prev = firstLive;
            for (int t = 0; t < firstLive; ++t) bend[(size_t) t] = bend[(size_t) firstLive];
            for (int t = firstLive + 1; t <= lastLive; ++t)
                if (live[(size_t) t])
                {
                    for (int k = prev + 1; k < t; ++k) bend[(size_t) k] = bend[(size_t) prev] + (bend[(size_t) t] - bend[(size_t) prev]) * (double) (k - prev) / (t - prev);
                    prev = t;
                }
            for (int t = lastLive + 1; t < T; ++t) bend[(size_t) t] = bend[(size_t) lastLive];
            for (auto* v : { &bright, &grit, &width })
            {
                double last = (*v)[(size_t) firstLive];
                for (int t = 0; t < T; ++t) { if (live[(size_t) t]) last = (*v)[(size_t) t]; else (*v)[(size_t) t] = last; }
            }
        }
        bright = medianFilter (bright, 3);
        grit = medianFilter (grit, 3);
        width = medianFilter (width, 5);

        // three bands, split in the spectrum, each as a 0..1 lane over the loudest one's top 60 dB
        std::array<std::vector<double>, 3> band;
        for (auto& b : band) b.assign ((size_t) T, 0.0);
        {
            std::array<std::array<double, 1025>, 3> g {};
            for (int k = 0; k <= 1024; ++k)
            {
                const double f = k * kAsr / 2048, l = 1.0 / (1.0 + std::pow (f / 150.0, 8.0)), h = 1.0 - 1.0 / (1.0 + std::pow (f / 2000.0, 8.0));
                g[0][(size_t) k] = l; g[2][(size_t) k] = h; g[1][(size_t) k] = std::min (1.0, std::max (0.0, 1.0 - l - h));
            }
            for (int t = 0; t < T; ++t)
            {
                powerAt (y, n, t * kMoveHop, 2048, fft, buf, p);
                for (int b = 0; b < 3; ++b)
                {
                    double s = 0.0;
                    for (int k = 0; k <= 1024; ++k) s += p[(size_t) k] * g[(size_t) b][(size_t) k] * g[(size_t) b][(size_t) k] * (k == 0 || k == 1024 ? 1.0 : 2.0);
                    band[(size_t) b][(size_t) t] = std::sqrt (s / (2048.0 * 768.0) + 1.0e-12);   // (Hann: the mean square of the window is 3/8)
                }
            }
        }
        double bt = 1.0e-9;
        for (const auto& b : band) for (double v : b) bt = std::max (bt, v);
        m.top = (float) bt;
        for (auto& c : m.c) c.resize ((size_t) T);
        for (int t = 0; t < T; ++t)
        {
            const size_t i = (size_t) t;
            m.c[Movement::bend][i] = (float) bend[i];
            m.c[Movement::level][i] = (float) level[i];
            for (int b = 0; b < 3; ++b) m.c[(size_t) (Movement::low + b)][i] = (float) std::min (1.0, std::max (0.0, (20.0 * std::log10 (band[(size_t) b][i] / bt + 1.0e-9) + 60.0) / 60.0));
            m.c[Movement::grit][i] = (float) grit[i];
            m.c[Movement::width][i] = (float) width[i];
            m.c[Movement::bright][i] = (float) bright[i];
        }
        return m;
    }

    // The fewest-error polyline with `points` points (what a 32-point curve, such as a Cabal gesture lane, can hold).
    inline std::vector<std::pair<int, float>> simplify (const std::vector<float>& v, int points)
    {
        std::vector<std::pair<int, float>> out;
        const int n = (int) v.size();
        if (n == 0) return out;
        std::vector<int> idx { 0 };
        if (n > 1) idx.push_back (n - 1);
        while ((int) idx.size() < std::min (points, n))
        {
            double worst = -1.0; int at = -1; size_t where = 0;
            for (size_t s = 0; s + 1 < idx.size(); ++s)
                for (int i = idx[s] + 1; i < idx[s + 1]; ++i)
                {
                    const double f = v[(size_t) idx[s]] + (v[(size_t) idx[s + 1]] - v[(size_t) idx[s]]) * (double) (i - idx[s]) / (idx[s + 1] - idx[s]);
                    const double e = std::abs (f - v[(size_t) i]);
                    if (e > worst) { worst = e; at = i; where = s; }
                }
            if (at < 0) break;
            idx.insert (idx.begin() + (long) where + 1, at);
        }
        for (int i : idx) out.emplace_back (i, v[(size_t) i]);
        return out;
    }

    //==========================================================================
    // Drums: hits, and which of kick / snare / other, against the shapes of recorded ones.
    inline std::array<double, 24> drumShape (const float* y, int n, double time)
    {
        static const Mel mel (1024, 24, 16000.0);
        const int len = (int) (0.07 * kAsr), a = (int) (time * kAsr);
        std::vector<float> s ((size_t) len, 0.0f);
        for (int i = 0; i < len; ++i) if (a + i >= 0 && a + i < n) s[(size_t) i] = y[a + i];
        Fft fft (1024);
        std::vector<std::complex<double>> buf;
        std::vector<double> p;
        std::array<double, 24> m {};
        const int frames = len / 128 + 1;
        for (int t = 0; t < frames; ++t)
        {
            powerAt (s.data(), len, t * 128, 1024, fft, buf, p);
            for (int b = 0; b < 24; ++b)
            {
                double v = 0.0;
                for (int k = 0; k < mel.bins; ++k) v += mel.w[(size_t) (b * mel.bins + k)] * p[(size_t) k];
                m[(size_t) b] += v / frames;
            }
        }
        double mean = 0.0;
        for (auto& v : m) { v = std::log10 (v + 1.0e-8); mean += v / 24.0; }
        for (auto& v : m) v -= mean;
        return m;
    }

    #include "ShadeDrums.inc"   // kDrumShapes[3][24]: the mean shape of each, from practice hits (VSCO 2 CE, CC0)

    inline std::vector<double> drumOnsets (const float* y, int n)
    {
        const auto f = flux (y, n);
        const auto pk = peaks (f, 0.1);
        const auto r = rms (y, n, 512, kHop);
        double top = 0.0; for (double v : r) top = std::max (top, v);
        std::vector<double> out;
        for (int i : pk)
        {
            double m = 0.0;
            for (int k = i; k < std::min ((int) r.size(), i + 8); ++k) m = std::max (m, r[(size_t) k]);
            if (m > top * 0.03) out.push_back (std::max (0.0, i * kHop / kAsr - 0.01));
        }
        return out;
    }

    inline std::vector<Drum> drums (const float* y, int n)
    {
        std::vector<Drum> out;
        for (double t : drumOnsets (y, n))
        {
            const auto s = drumShape (y, n, t);
            int best = 0; double bd = 1.0e18;
            for (int k = 0; k < 3; ++k)
            {
                double d = 0.0;
                for (int b = 0; b < 24; ++b) d += (s[(size_t) b] - kDrumShapes[k][b]) * (s[(size_t) b] - kDrumShapes[k][b]);
                if (d < bd) { bd = d; best = k; }
            }
            out.push_back ({ t, best });
        }
        return out;
    }

    //==========================================================================
    // Where the sound can be cut into pieces for the keys: at its hits (at most `most`, the loudest ones).
    struct Slice { double start = 0, end = 0; };

    inline std::vector<Slice> slices (const float* y, int n, double sense, int most)
    {
        const double dur = n / kAsr;
        std::vector<double> at = { 0.0 };
        const auto f = flux (y, n);
        const auto r = rms (y, n, 512, kHop);
        double top = 0.0; for (double v : r) top = std::max (top, v);
        // sense 0..1: how small a rise still counts
        for (int i : peaks (f, 0.24 - 0.22 * std::min (1.0, std::max (0.0, sense))))
        {
            const double t = std::max (0.0, i * kHop / kAsr - 0.012);
            if (t - at.back() > 0.08 && t < dur - 0.04) at.push_back (t);
        }
        std::vector<std::pair<double, Slice>> all;
        for (size_t i = 0; i < at.size(); ++i)
        {
            const Slice s { at[i], i + 1 < at.size() ? at[i + 1] : dur };
            double pk = 0.0;
            for (int k = (int) (s.start * kAsr / kHop); k < std::min ((int) r.size(), (int) ((s.start + 0.15) * kAsr / kHop) + 1); ++k) pk = std::max (pk, r[(size_t) k]);
            if (pk > top * 0.02) all.push_back ({ pk, s });
        }
        if ((int) all.size() > most)
        {
            std::stable_sort (all.begin(), all.end(), [] (const auto& a, const auto& b) { return a.first > b.first; });
            all.resize ((size_t) most);
            std::sort (all.begin(), all.end(), [] (const auto& a, const auto& b) { return a.second.start < b.second.start; });
        }
        std::vector<Slice> out;
        for (auto& a : all) out.push_back (a.second);
        return out;
    }

    //==========================================================================
    // A Standard MIDI File, one track.
    struct MidiFile
    {
        struct Ev { double time; int order; std::vector<uint8_t> bytes; };
        std::vector<Ev> ev;
        double bpm = 120.0;
        void add (double t, int order, std::initializer_list<int> b) { Ev e { std::max (0.0, t), order, {} }; for (int v : b) e.bytes.push_back ((uint8_t) v); ev.push_back (e); }
        void bendRange (double t, int semis) { add (t, 0, { 0xB0, 101, 0 }); add (t, 1, { 0xB0, 100, 0 }); add (t, 2, { 0xB0, 6, semis }); add (t, 3, { 0xB0, 38, 0 }); }
        void note (double a, double b, int midi, int vel = 100, int ch = 0)
        {
            add (a, 6, { 0x90 | ch, std::min (127, std::max (0, midi)), vel });
            add (std::max (b, a + 0.02), 4, { 0x80 | ch, std::min (127, std::max (0, midi)), 0 });
        }
        void bend (double t, double semis, int range)
        {
            const int v = std::min (16383, std::max (0, 8192 + (int) std::lround (semis / range * 8191.0)));
            add (t, 5, { 0xE0, v & 127, v >> 7 });
        }
        void cc (double t, int num, int val) { add (t, 5, { 0xB0, num, std::min (127, std::max (0, val)) }); }
        std::vector<uint8_t> bytes() const
        {
            constexpr int ppq = 960;
            auto sorted = ev;
            std::stable_sort (sorted.begin(), sorted.end(), [] (const Ev& a, const Ev& b) { return a.time != b.time ? a.time < b.time : a.order < b.order; });
            std::vector<uint8_t> tr;
            auto vlq = [&tr] (uint32_t v) { uint8_t b[5]; int n = 0; do { b[n++] = (uint8_t) (v & 127); v >>= 7; } while (v != 0); while (n > 0) { --n; tr.push_back ((uint8_t) (b[n] | (n > 0 ? 128 : 0))); } };
            const uint32_t us = (uint32_t) std::llround (60000000.0 / bpm);
            for (int v : { 0, 0xFF, 0x51, 3, (int) ((us >> 16) & 255), (int) ((us >> 8) & 255), (int) (us & 255) }) tr.push_back ((uint8_t) v);
            long long last = 0;
            for (const auto& e : sorted)
            {
                const long long tick = std::llround (e.time * bpm / 60.0 * ppq);
                vlq ((uint32_t) std::max (0LL, tick - last));
                last = std::max (last, tick);
                tr.insert (tr.end(), e.bytes.begin(), e.bytes.end());
            }
            for (int v : { 0, 0xFF, 0x2F, 0 }) tr.push_back ((uint8_t) v);
            std::vector<uint8_t> out = { 'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, (uint8_t) (ppq >> 8), (uint8_t) (ppq & 255), 'M', 'T', 'r', 'k' };
            const uint32_t len = (uint32_t) tr.size();
            for (int s = 24; s >= 0; s -= 8) out.push_back ((uint8_t) ((len >> s) & 255));
            out.insert (out.end(), tr.begin(), tr.end());
            return out;
        }
    };
}
