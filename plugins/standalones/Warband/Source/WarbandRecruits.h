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
        int ringSize = 0;

        int count() const { int n = 0; for (auto& s : slot) n += s.empty() ? 0 : 1; return n; }
        void makeRings (int size)
        {
            ringSize = size;
            for (int k = 0; k < kMaxRecruits; ++k)
                ring[(size_t) k].assign (slot[(size_t) k].empty() ? 0 : (size_t) size, 0.0f);
        }
    };

    // Turns any recording into a recruit: mono, DC removed, the silent head and tail cut (below -40 / -50 dB of the
    // peak, with 10 ms and 60 ms kept), 3 ms fades, and a gain that brings the voiced part (20 ms blocks within 30 dB
    // of the loudest) to -20 dBFS RMS, so every recruit stands at the same level. Returns an empty sound for silence.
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

        // loudness of the voiced part
        const int blk = std::max (16, (int) (0.02 * r.rate));
        std::vector<double> e;
        for (int s = 0; s + blk <= n; s += blk)
        {
            double q = 0.0;
            for (int i = 0; i < blk; ++i) { const double x = m[(size_t) (a + s + i)]; q += x * x; }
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
