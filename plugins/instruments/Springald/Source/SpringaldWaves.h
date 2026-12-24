#pragma once

// Springald's wavetables (plain C++, no JUCE): sixteen waves in a row, each kept in nine versions with half the partials of the one before, so
// that a high note does not fold back. Six are worked out here from their partials (no samples); the seventh is the player's own, made
// from a file: a wavetable file (cycles of 2048, 1024 or 256 samples one after another), one single cycle, or any tone, from which sixteen
// cycles are cut. It is saved with the project as text.

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace spr
{
    class WaveSet
    {
    public:
        static constexpr int kFrames = 16, kPartials = 256, kLevels = 9;
        struct Partial { double re = 0, im = 0; };
        using Spectrum = std::vector<Partial>;              // kFrames * kPartials, partial n at [frame * kPartials + n - 1]

        // for a pitch of `inc` cycles a sample: the version whose partials all fit
        static int levelFor (double inc) { int l = 0; while (l < kLevels - 1 && (double) (kPartials >> l) * inc > .46) ++l; return l; }
        bool ready() const { return ! data.empty(); }

        void build (const Spectrum& s)
        {
            int at = 0; for (int l = 0; l < kLevels; ++l) { size[l] = std::max (64, 16 * (kPartials >> l)); off[l] = at; at += kFrames * (size[l] + 3); }
            std::vector<float> d ((size_t) at, 0.0f); std::vector<double> x;
            for (int f = 0; f < kFrames; ++f)
            {
                double e = 0; for (int n = 0; n < kPartials; ++n) { const auto& q = s[(size_t) (f * kPartials + n)]; e += q.re * q.re + q.im * q.im; } const double g = e > 1.0e-12 ? .40 / std::sqrt (e) : 0.0;   // (all as loud as each other)
                for (int l = 0; l < kLevels; ++l)
                {
                    const int N = size[l]; x.assign ((size_t) N, 0.0);
                    for (int n = 1; n <= (kPartials >> l); ++n)
                    {
                        const auto& q = s[(size_t) (f * kPartials + n - 1)]; const double a = q.re * g, b = q.im * g; if (a * a + b * b < 1.0e-13) continue;
                        const double w = 6.283185307179586 * n / N, cw = std::cos (w), sw = std::sin (w); double c = 1.0, z = 0.0; for (int i = 0; i < N; ++i) { x[(size_t) i] += a * c - b * z; const double t = c * cw - z * sw; z = c * sw + z * cw; c = t; }
                    }
                    float* o = d.data() + off[l] + f * (N + 3); for (int i = 0; i < N + 3; ++i) o[i] = (float) x[(size_t) ((i + N - 1) % N)];   // (one before the start, two after the end)
                }
            }
            data.swap (d);
        }
        // the wave at place `pos` (0..1 along the row) and phase p (0..1)
        inline double read (double pos, double p, int l) const
        {
            const double q = pos * (kFrames - 1); const int f = std::min (kFrames - 2, (int) q); const double u = q - f, t = p * size[l]; const int i = std::min (size[l] - 1, (int) t); const double x = t - i;
            const float* a = data.data() + off[l] + f * (size[l] + 3) + i; const float* b = a + size[l] + 3; auto cub = [x] (const float* v) { const double c = .5 * ((double) v[2] - v[0]), m = (double) v[0] - 2.5 * v[1] + 2.0 * v[2] - .5 * v[3], n = .5 * ((double) v[3] - v[0]) + 1.5 * ((double) v[1] - v[2]); return ((n * x + m) * x + c) * x + v[1]; };
            const double y = cub (a); return y + u * (cub (b) - y);
        }

    private:
        std::vector<float> data; int size[kLevels] {}, off[kLevels] {};
    };

    enum { wvHorn = 0, wvChoir, wvReed, wvBeast, wvGrille, wvStairs, kOwnWave, kNumWaves };

    inline WaveSet::Spectrum spectrumOf (int which)
    {
        constexpr int F = WaveSet::kFrames, H = WaveSet::kPartials; WaveSet::Spectrum s ((size_t) (F * H));
        auto bump = [] (double n, double c, double w) { const double d = (n - c) / w; return std::exp (-d * d); };
        for (int f = 0; f < F; ++f)
        {
            const double x = (double) f / (F - 1); std::uint32_t r = 77u;
            for (int n = 1; n <= H; ++n)
            {
                double a = 0, ph = 0; const double N = n;
                switch (which)
                {
                    case wvHorn:   { const double top = 1.2 + 34.0 * x * x; a = std::pow (N, -.55) * std::exp (-(N - 1) / top) * (1.0 + 1.4 * x * bump (N, 6.0 + 5.0 * x, 3.0)); ph = -1.5708; break; }                                    // blown harder and harder
                    case wvChoir:  { const double c1 = 3.0 + 5.0 * std::sin (3.1416 * x), c2 = 7.0 + 17.0 * x; a = (.05 + bump (N, c1, 1.6) + .7 * bump (N, c2, 2.4) + .3 * bump (N, 30.0, 6.0)) / std::pow (N, .35) + (n == 1 ? .45 : 0.0); ph = N * N * .37; break; }
                    case wvReed:   { const double w = .5 - .44 * x; a = std::sin (3.14159265358979 * N * w) / N; ph = 0; a *= std::exp (-N / 120.0); break; }                                                                                   // a pulse, closing
                    case wvBeast:  { const double c1 = 2.0 + 22.0 * x, c2 = 26.0 - 20.0 * x; a = .7 * std::pow (N, -1.1) + .75 * bump (N, c1, 1.3 + .08 * c1) + .55 * bump (N, c2, 1.6); ph = (n % 3) * 2.1 + x * N * .45; break; }              // two mouths that pass each other
                    case wvGrille: { a = std::abs (std::cos (3.14159265358979 * N * (.02 + .23 * x))) / N; ph = -1.5708 + N * .11 * x; break; }                                                                                                 // a saw with bars across it
                    default:
                    {   // a sine in fewer and fewer stairs, a little uneven
                        const int m = std::max (2, (int) std::lround (32.0 * std::pow (.0625, x))); double re = 0, im = 0; r = 77u;
                        for (int k = 0; k < m; ++k)
                        {
                            r = r * 1664525u + 1013904223u; const double v = std::sin (6.283185307179586 * (k + .5) / m) + (r / 4294967296.0 - .5) * .7 * x, t0 = 6.283185307179586 * N * k / m, t1 = 6.283185307179586 * N * (k + 1) / m;
                            re += v * (std::sin (t1) - std::sin (t0)) / N; im += v * (std::cos (t1) - std::cos (t0)) / N;
                        }
                        s[(size_t) (f * H + n - 1)] = { re, im }; continue;
                    }
                }
                s[(size_t) (f * H + n - 1)] = { a * std::cos (ph), a * std::sin (ph) };
            }
        }
        return s;
    }
    // the six of ours, worked out once for every window and every render
    inline const WaveSet& builtInWaves (int i)
    {
        static const std::vector<WaveSet> v = [] { std::vector<WaveSet> a ((size_t) kOwnWave); for (int k = 0; k < kOwnWave; ++k) a[(size_t) k].build (spectrumOf (k)); return a; }();
        return v[(size_t) std::clamp (i, 0, kOwnWave - 1)];
    }

    // the player's own: 16 cycles of 512 samples, as numbers of 16 bits
    struct OwnWaves
    {
        static constexpr int kLen = 512; using Cycles = std::vector<std::int16_t>;

        // from a file's sound (one channel); empty when there is nothing in it. Never on the audio thread
        static Cycles cut (const std::vector<float>& x, double fileRate)
        {
            const int n = (int) x.size(), F = WaveSet::kFrames; Cycles none; if (n < 16) return none; double top = 0; for (float v : x) if (std::isfinite (v)) top = std::max (top, (double) std::abs (v)); if (top < 1.0e-4) return none;
            std::vector<double> from ((size_t) F), len ((size_t) F); int cyc = 0; for (int c : { 2048, 1024, 256 }) if (cyc == 0 && n % c == 0 && n / c >= 2 && n / c <= 256 && seams (x, c)) cyc = c;
            if (cyc > 0) for (int f = 0; f < F; ++f) { const int m = n / cyc, q = m >= F ? (int) std::lround ((double) f * (m - 1) / (F - 1)) : (int) ((double) f * m / F); from[(size_t) f] = (double) q * cyc; len[(size_t) f] = cyc; }
            else if (n <= 4096) for (int f = 0; f < F; ++f) { from[(size_t) f] = 0; len[(size_t) f] = n; }
            else for (int f = 0; f < F; ++f)
            {   // any tone: sixteen places along it, one cycle at each
                const int a = (int) std::clamp ((double) (n - 4096) * (f + .25) / F, 0.0, (double) (n - 4096)); const double P = period (x, a, fileRate); int z = a; for (int i = a + 1; i < std::min (n - 2100, a + (int) P + 1); ++i) if (x[(size_t) i - 1] <= 0 && x[(size_t) i] > 0) { z = i; break; }
                from[(size_t) f] = z; len[(size_t) f] = P;
            }
            Cycles out ((size_t) (F * kLen)); for (int f = 0; f < F; ++f)
            {
                // (the seam between the end and the start is spread over the whole cycle, and each cycle is brought up to full level)
                auto at = [&] (double t) { const int i = std::clamp ((int) t, 0, n - 1), j = std::min (n - 1, i + 1); const double u = t - (int) t, v = x[(size_t) i] + u * (x[(size_t) j] - x[(size_t) i]); return std::isfinite (v) ? v : 0.0; };
                const double L = len[(size_t) f], a = from[(size_t) f], step = cyc > 0 || n <= 4096 ? 0.0 : at (std::min ((double) n - 1, a + L)) - at (a); double y[kLen], m = 0, pk = 1.0e-9;
                const int over = std::max (1, (int) std::ceil (L / kLen)); for (int i = 0; i < kLen; ++i) { double v = 0; for (int k = 0; k < over; ++k) v += at (std::min ((double) n - 1, a + L * (i + (double) k / over) / kLen)); y[i] = v / over - step * i / kLen; m += y[i] / kLen; }
                for (double& v : y) { v -= m; pk = std::max (pk, std::abs (v)); } for (int i = 0; i < kLen; ++i) out[(size_t) (f * kLen + i)] = (std::int16_t) std::lround (y[i] / (pk < 1.0e-5 ? 1.0e9 : pk) * 32000.0);
            }
            return out;
        }
        static WaveSet::Spectrum spectrum (const Cycles& c)
        {
            constexpr int F = WaveSet::kFrames, H = WaveSet::kPartials; WaveSet::Spectrum s ((size_t) (F * H)); static const std::vector<double> t = [] { std::vector<double> v ((size_t) kLen); for (int i = 0; i < kLen; ++i) v[(size_t) i] = std::cos (6.283185307179586 * i / kLen); return v; }();
            for (int f = 0; f < F; ++f) for (int n = 1; n < kLen / 2; ++n) { double re = 0, im = 0; for (int i = 0; i < kLen; ++i) { const double v = c[(size_t) (f * kLen + i)]; re += v * t[(size_t) ((n * i) & (kLen - 1))]; im -= v * t[(size_t) ((n * i - kLen / 4) & (kLen - 1))]; } s[(size_t) (f * H + n - 1)] = { re, im }; }
            return s;
        }
        static std::string text (const Cycles& c)
        {
            static const char k[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_"; std::string s; s.reserve (c.size() * 3); for (auto v : c) { const unsigned u = (unsigned) ((int) v + 32768); s += k[(u >> 12) & 63]; s += k[(u >> 6) & 63]; s += k[u & 63]; } return s;
        }
        static Cycles parse (const std::string& s)
        {
            Cycles c; if (s.size() != (size_t) (WaveSet::kFrames * kLen * 3)) return c; auto d = [] (char q) { return q >= 'A' && q <= 'Z' ? q - 'A' : q >= 'a' && q <= 'z' ? q - 'a' + 26 : q >= '0' && q <= '9' ? q - '0' + 52 : q == '-' ? 62 : q == '_' ? 63 : -1; };
            c.reserve (s.size() / 3); for (size_t i = 0; i < s.size(); i += 3) { const int a = d (s[i]), b = d (s[i + 1]), e = d (s[i + 2]); if (a < 0 || b < 0 || e < 0) return {}; c.push_back ((std::int16_t) (((a << 12) | (b << 6) | e) - 32768)); } return c;
        }

    private:
        // do the cycles of a wavetable file join: the step from one to the next is no larger than those inside
        static bool seams (const std::vector<float>& x, int c)
        {
            const int n = (int) x.size(); double in = 0, wrap = 0; for (int i = 1; i < n; ++i) { const double d = std::abs (x[(size_t) i] - x[(size_t) i - 1]); in += d; } in /= n; int k = 0; for (int q = 0; q + c <= n; q += c) { wrap += std::abs (x[(size_t) q] - x[(size_t) (q + c - 1)]); ++k; } wrap /= std::max (1, k);
            return wrap < std::max (.02, in * 12.0) || c == 2048;
        }
        static double period (const std::vector<float>& x, int a, double rate)
        {   // the first good match of the sound with itself, 40 Hz to 2 kHz
            const int lo = std::max (8, (int) (rate / 2000.0)), hi = std::min (1900, (int) (rate / 40.0)), W = 2048; std::vector<double> m ((size_t) hi + 2, 1.0); double run = 0;
            for (int l = 1; l <= hi; ++l) { double d = 0; for (int i = 0; i < W; i += 2) { const double e = (double) x[(size_t) (a + i)] - x[(size_t) std::min ((int) x.size() - 1, a + i + l)]; d += e * e; } run += d; m[(size_t) l] = run > 0 ? d * l / run : 1.0; }
            int best = lo; for (int l = lo; l <= hi; ++l) { if (m[(size_t) l] < m[(size_t) best]) best = l; } for (int l = lo + 1; l < hi; ++l) if (m[(size_t) l] < m[(size_t) best] + .08 && m[(size_t) l] <= m[(size_t) l - 1] && m[(size_t) l] <= m[(size_t) l + 1]) { best = l; break; }
            const double p = m[(size_t) std::max (1, best - 1)], q = m[(size_t) best], r = m[(size_t) best + 1], den = p - 2 * q + r; return best + (den > 1.0e-9 ? std::clamp (.5 * (p - r) / den, -.5, .5) : 0.0);
        }
    };
}
