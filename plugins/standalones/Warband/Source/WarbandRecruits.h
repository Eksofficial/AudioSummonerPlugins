#pragma once

// Warband 2.0: Recruits (plain C++, no JUCE).
//
// Up to eight recordings of other voices. Each soldier of the army can read a recruit instead of your input: the
// recruit is played into a ring of its own, written in step with the input ring, so a soldier's timing, pitch, place,
// distance and tone work on it exactly as on your voice. A bank is made on the message thread (the sound trimmed to its
// first and last sound, faded at both ends and levelled to one loudness) and handed to the engine whole; the engine only
// reads it and writes its rings.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numeric>
#include <string>
#include <vector>

namespace wb
{
    inline constexpr int kMaxRecruits = 8;
    inline constexpr double kRecruitMaxSeconds = 30.0;    // longer files are cut
    inline constexpr double kRecruitTargetRms = 0.1;      // -20 dBFS over the voiced part

    struct RecruitSound
    {
        std::vector<float> data;      // mono, trimmed, faded, levelled
        double rate = 48000.0;        // its own sample rate (the engine reads it at its own speed)
        std::string name;
        bool enlisted = false;        // captured from the track with Enlist (kept in the session only)
        bool empty() const { return data.size() < 64; }
    };

    struct RecruitBank
    {
        std::array<RecruitSound, kMaxRecruits> slot;
        // one ring per slot, the size of the engine's input ring (made on the message thread, written by the engine)
        std::array<std::vector<float>, kMaxRecruits> ring;
        std::array<uint32_t, kMaxRecruits> id {};   // 2.3.0: the same number: the same sound (0: unknown)
        int ringSize = 0;
        long long gen = 0;            // 2.2.1: set by the processor; the audio thread reads it from the bank it takes

        int count() const { int n = 0; for (auto& s : slot) n += s.empty() ? 0 : 1; return n; }
        void makeRings (int size)
        {
            ringSize = size;
            for (int k = 0; k < kMaxRecruits; ++k)
                ring[(size_t) k].assign (slot[(size_t) k].empty() ? 0 : (size_t) size, 0.0f);
        }
    };

    // 2.0.1: a recruit converted to the engine's rate once, with a windowed-sinc filter (Blackman, 32 zero crossings a
    // side, cut off just under the lower Nyquist), so a 96 kHz file in a 48 kHz session does not fold its top end down.
    inline RecruitSound resampleRecruit (const RecruitSound& in, double newRate)
    {
        if (in.empty() || newRate <= 1000.0 || std::abs (in.rate - newRate) < 0.5) return in;
        RecruitSound out = in;
        out.rate = newRate;
        const double ratio = newRate / in.rate;                       // > 1: up
        const double fc = 0.94 * std::min (1.0, ratio);               // cutoff as a share of the input's Nyquist
        const int zc = 32;
        const double half = zc / fc;                                  // input samples either side
        const int n = (int) std::floor ((double) in.data.size() * ratio);
        out.data.assign ((size_t) std::max (0, n), 0.0f);
        // the kernel in a table (512 points per zero crossing), read with linear interpolation
        static const std::vector<double> table = []
        {
            const double pi = 3.14159265358979323846;
            std::vector<double> t ((size_t) (2 * 32 * 512 + 2));
            for (size_t i = 0; i < t.size(); ++i)
            {
                const double z = (double) i / 512.0 - 32.0;
                const double sinc = std::abs (z) < 1.0e-9 ? 1.0 : std::sin (pi * z) / (pi * z);
                const double u = (z + 32.0) / 64.0;
                t[i] = u < 0.0 || u > 1.0 ? 0.0 : sinc * (0.42 - 0.5 * std::cos (2.0 * pi * u) + 0.08 * std::cos (4.0 * pi * u));
            }
            return t;
        }();
        // 2.3.0: whole-number rates need only a few hundred different kernels (44.1 to 48 kHz: 160), so each is worked out
        // once and every sample is one short sum. Many times faster; the same filter.
        const long long a = std::llround (in.rate), b = std::llround (newRate);
        if (std::abs (in.rate - (double) a) < 1.0e-9 && std::abs (newRate - (double) b) < 1.0e-9 && a > 0 && b > 0)
        {
            const long long g = std::gcd (a, b), L = b / g, M = a / g;
            const int len = (int) in.data.size(), reach = (int) std::floor (half), taps = 2 * reach + 1;
            if (L <= 1280)
            {
                std::vector<float> k ((size_t) (L * taps));
                std::vector<double> sums ((size_t) L);
                for (long long p = 0; p < L; ++p)
                {
                    const double fr0 = (double) p / (double) L;           // the output sample sits this far past an input sample
                    double sum = 0.0;
                    for (int q = 0; q < taps; ++q)
                    {
                        const double pos = (((q - reach) - fr0) * fc + zc) * 512.0;
                        const int pi0 = (int) std::floor (pos);
                        double w = 0.0;
                        if (pi0 >= 0 && pi0 < (int) table.size() - 1) { const double f = pos - pi0; w = table[(size_t) pi0] * (1.0 - f) + table[(size_t) pi0 + 1] * f; }
                        k[(size_t) (p * taps + q)] = (float) w;
                        sum += w;
                    }
                    sums[(size_t) p] = sum;
                }
                for (int j = 0; j < n; ++j)
                {
                    const long long at = (long long) j * M;
                    const int i0 = (int) (at / L);
                    const long long p = at % L;
                    const float* w = k.data() + p * taps;
                    const int q0 = std::max (0, reach - i0), q1 = std::min (taps - 1, reach + len - 1 - i0);
                    const std::ptrdiff_t x0 = (std::ptrdiff_t) i0 - reach;   // only read from q0 on
                    double acc = 0.0, wsum = sums[(size_t) p];
                    if (q0 == 0 && q1 == taps - 1) { float s = 0.0f; for (int q = 0; q < taps; ++q) s += in.data[(size_t) (x0 + q)] * w[q]; acc = s; }
                    else { wsum = 0.0; for (int q = q0; q <= q1; ++q) { acc += (double) in.data[(size_t) (x0 + q)] * w[q]; wsum += w[q]; } }
                    out.data[(size_t) j] = (float) (wsum != 0.0 ? acc / wsum : 0.0);
                }
                return out;
            }
        }
        for (int j = 0; j < n; ++j)
        {
            const double t = j / ratio;
            const int i0 = (int) std::ceil (t - half), i1 = (int) std::floor (t + half);
            double acc = 0.0, wsum = 0.0;
            for (int i = std::max (0, i0); i <= std::min ((int) in.data.size() - 1, i1); ++i)
            {
                const double pos = ((i - t) * fc + zc) * 512.0;
                const int pi0 = (int) pos;
                if (pi0 < 0 || pi0 >= (int) table.size() - 1) continue;
                const double fr = pos - pi0;
                const double w = table[(size_t) pi0] * (1.0 - fr) + table[(size_t) pi0 + 1] * fr;
                acc += in.data[(size_t) i] * w;
                wsum += w;
            }
            out.data[(size_t) j] = (float) (wsum != 0.0 ? acc / wsum : 0.0);
        }
        return out;
    }

    // Turns any recording into a recruit: mono, DC removed, the silent head and tail cut (below -40 / -50 dB of the
    // peak, with 10 ms and 60 ms kept), 3 ms fades, and a gain that brings the voiced part (20 ms blocks within 30 dB
    // of the loudest), K-weighted, to -20 dB, so every recruit stands at the same loudness. Returns an empty sound for silence.
    inline RecruitSound prepareRecruit (const float* const* ch, int numCh, int len, double rate, const std::string& name)
    {
        RecruitSound r;
        r.name = name;
        r.rate = rate > 1000.0 ? rate : 48000.0;
        if (ch == nullptr || numCh < 1 || len < 64) return r;
        len = std::min (len, (int) (kRecruitMaxSeconds * r.rate));

        std::vector<double> m ((size_t) len, 0.0);
        double mean = 0.0;
        for (int i = 0; i < len; ++i)
        {
            double s = 0.0;
            for (int c = 0; c < numCh; ++c) { const float x = ch[c][i]; s += std::isfinite (x) ? x : 0.0f; }
            m[(size_t) i] = s / numCh;
            mean += m[(size_t) i];
        }
        mean /= len;
        double peak = 0.0;
        for (auto& x : m) { x -= mean; peak = std::max (peak, std::abs (x)); }
        if (peak < 1.0e-5) return r;

        const double headT = peak * 0.01, tailT = peak * 0.00316;
        int a = 0, b = len - 1;
        while (a < len && std::abs (m[(size_t) a]) < headT) ++a;
        while (b > a && std::abs (m[(size_t) b]) < tailT) --b;
        a = std::max (0, a - (int) (0.010 * r.rate));
        b = std::min (len - 1, b + (int) (0.060 * r.rate));
        const int n = b - a + 1;
        if (n < 64) return r;

        // loudness of the voiced part, K-weighted as in ITU-R BS.1770 (2.0.1: a bright shout and a dark mumble come out
        // equally loud, not equally strong)
        std::vector<double> kw ((size_t) n);
        {
            const double fs = r.rate, pi = 3.14159265358979323846;
            double K = std::tan (pi * 1681.974450955533 / fs), Q = 0.7071752369554196;
            const double Vh = std::pow (10.0, 3.999843853973347 / 20.0), Vb = std::pow (Vh, 0.4996667741545416);
            double a0 = 1.0 + K / Q + K * K;
            const double pb0 = (Vh + Vb * K / Q + K * K) / a0, pb1 = 2.0 * (K * K - Vh) / a0, pb2 = (Vh - Vb * K / Q + K * K) / a0;
            const double pa1 = 2.0 * (K * K - 1.0) / a0, pa2 = (1.0 - K / Q + K * K) / a0;
            K = std::tan (pi * 38.13547087602444 / fs); Q = 0.5003270373238773;
            a0 = 1.0 + K / Q + K * K;
            const double ha1 = 2.0 * (K * K - 1.0) / a0, ha2 = (1.0 - K / Q + K * K) / a0;
            double x1 = 0, x2 = 0, y1 = 0, y2 = 0, u1 = 0, u2 = 0, w1 = 0, w2 = 0;
            for (int i = 0; i < n; ++i)
            {
                const double x = m[(size_t) (a + i)];
                const double y = pb0 * x + pb1 * x1 + pb2 * x2 - pa1 * y1 - pa2 * y2;
                x2 = x1; x1 = x; y2 = y1; y1 = y;
                const double w = y - 2.0 * u1 + u2 - ha1 * w1 - ha2 * w2;
                u2 = u1; u1 = y; w2 = w1; w1 = w;
                kw[(size_t) i] = w;
            }
        }
        const int blk = std::max (16, (int) (0.02 * r.rate));
        std::vector<double> e;
        for (int s = 0; s + blk <= n; s += blk)
        {
            double q = 0.0;
            for (int i = 0; i < blk; ++i) { const double x = kw[(size_t) (s + i)]; q += x * x; }
            e.push_back (q / blk);
        }
        double eMax = 0.0;
        for (double q : e) eMax = std::max (eMax, q);
        double sum = 0.0; int cnt = 0;
        for (double q : e) if (q > eMax * 0.001) { sum += q; ++cnt; }
        const double rms = cnt > 0 ? std::sqrt (sum / cnt) : peak * 0.3;
        double g = kRecruitTargetRms / std::max (rms, 1.0e-6);
        g = std::min (g, 2.0 / peak);   // a sound with a lone spike is not pushed past +6 dB of full scale

        r.data.resize ((size_t) n);
        const int fd = std::max (2, (int) (0.003 * r.rate));
        for (int i = 0; i < n; ++i)
        {
            double w = 1.0;
            if (i < fd) w = (double) i / fd;
            else if (i > n - 1 - fd) w = (double) (n - 1 - i) / fd;
            r.data[(size_t) i] = (float) (m[(size_t) (a + i)] * g * w);
        }
        return r;
    }
}
