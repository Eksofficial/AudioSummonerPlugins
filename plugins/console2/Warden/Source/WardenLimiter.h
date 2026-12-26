#pragma once

// Warden's true-peak limiter (plain C++, no JUCE): the detector and the gain stage, shared by Warden (WardenDsp.h) and by Cabal
// (CabalDsp.h, CabalVary.h, ImpactEngine.h). The requirement of a channel is the gain that brings its true peak (a windowed sinc over
// 32 samples, at eighths between samples) to the ceiling; then a window minimum over the look-ahead, a release, and a boxcar over the
// look-ahead, so the gain ramps down before the peak. A change here changes the sound of both plugins: bump both.

#include "SkDsp.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace wdn
{
    static constexpr int kTpHalf = 16;

    // the look-ahead in samples (ll) and what follows from it. The requirement of a sample is known kTpHalf samples after it: the ramp
    // is that much shorter, so the gain is down in time; the window also holds the interval before the sample
    struct LimTimes
    {
        int ll = 144, la = 129, lw = 130;
        void set (double sr, double lookMs)
        {
            ll = std::max (kTpHalf + 8, (int) std::lround (lookMs * 0.001 * sr));
            la = ll - kTpHalf + 1; lw = la + 1;
        }
    };

    // what one channel of the limiter remembers
    struct LimChan
    {
        std::vector<double> lb, held, qv; std::vector<long long> qi;
        int ap = 0, qh = 0, qn = 0, hp = 0; double sum = 1.0, rel = 1.0;
        double hist[4 * kTpHalf] = {};     // the last 2 * kTpHalf samples, written twice so they can be read in one run

        void prepareLim (const LimTimes& t)
        {
            lb.assign ((size_t) (t.ll + 1), 0.0); qv.assign ((size_t) (t.lw + 1), 1.0); qi.assign ((size_t) (t.lw + 1), 0); held.assign ((size_t) t.la, 1.0);
        }
        void resetLim (const LimTimes& t)
        {
            std::fill (lb.begin(), lb.end(), 0.0);
            qh = qn = 0; hp = 0; std::fill (held.begin(), held.end(), 1.0);
            ap = 0; sum = (double) t.la; rel = 1.0;
            for (auto& h : hist) h = 0.0;
        }
        // the smallest of the last w values (a queue of rising values: the same few steps for every sample, whatever the sound)
        double windowMin (double v, long long now, int w)
        {
            const int cap = (int) qv.size();
            auto at = [&] (int k) { const int i = qh + k; return (size_t) (i >= cap ? i - cap : i); };
            while (qn > 0 && qv[at (qn - 1)] >= v) --qn;
            qv[at (qn)] = v; qi[at (qn)] = now; ++qn;
            while (qi[(size_t) qh] <= now - w) { if (++qh >= cap) qh = 0; --qn; }
            return qv[(size_t) qh];
        }
        // one sample's requirement in, the gain for the sample that leaves the look-ahead now out
        double gain (double r, long long now, const LimTimes& t, double relC)
        {
            const double hh = windowMin (r, now, t.lw);
            rel = hh < rel ? hh : relC * rel + (1.0 - relC) * hh;
            sum += rel - held[(size_t) ap]; held[(size_t) ap] = rel; if (++ap >= t.la) ap = 0;
            return std::min (sum / t.la, 1.0);
        }
    };

    // The true peak. Between samples kTpHalf and kTpHalf + 1 back the wave is rebuilt with a windowed sinc (the old four-point cubic read a 12 kHz tone at
    // 48 kHz 1.1 dB low, and higher ones lower still). Long enough to read what Soft and Warm add near the top of the range too: within about 0.1 dB.
    struct TruePeakSinc
    {
        static constexpr int phases = 7;
        double c[phases][2 * kTpHalf] = {}, over = 1.0;      // over: the most a value between samples can stand above the samples round it

        void make()
        {
            over = 1.0;
            auto bessel = [] (double x) { double s = 1.0, t = 1.0; for (int k = 1; k < 30; ++k) { t *= (x / (2.0 * k)) * (x / (2.0 * k)); s += t; } return s; };
            for (int p = 0; p < phases; ++p)
            {
                const double f = (p + 1.0) / (phases + 1.0); double sum = 0.0, ab = 0.0;
                for (int k = 0; k < 2 * kTpHalf; ++k)
                {
                    const double t = k - (kTpHalf - 1) - f, w = t / kTpHalf, s = std::sin (sk::pi * t) / (sk::pi * t);
                    c[p][k] = s * bessel (2.2 * std::sqrt (std::max (0.0, 1.0 - w * w))) / bessel (2.2); sum += c[p][k];
                }
                for (double& q : c[p]) { q /= sum; ab += std::abs (q); }
                over = std::max (over, ab);
            }
        }
        // takes u in; the peak of the sample kTpHalf back and of the interval after it (only the sample when nothing there can reach the limit)
        double read (LimChan& h, double u, double limit) const
        {
            constexpr int T = 2 * kTpHalf;
            h.hist[h.hp] = h.hist[h.hp + T] = u; if (++h.hp >= T) h.hp = 0;
            const double* z = h.hist + h.hp;                                   // oldest first
            double pk = std::abs (z[kTpHalf - 1]), m[4] = {};
            for (int k = 0; k < T; k += 4) for (int j = 0; j < 4; ++j) { const double a = std::abs (z[k + j]); m[j] = a > m[j] ? a : m[j]; }
            const double mx = std::max (std::max (m[0], m[1]), std::max (m[2], m[3]));
            if (mx * over <= limit) return pk;                                 // nothing between these samples can reach the ceiling
            for (int p = 0; p < phases; ++p)
            {
                const double* q = c[p]; double a = 0.0, b = 0.0, d = 0.0, e = 0.0;
                for (int k = 0; k < T; k += 4) { a += q[k] * z[k]; b += q[k + 1] * z[k + 1]; d += q[k + 2] * z[k + 2]; e += q[k + 3] * z[k + 3]; }
                pk = std::max (pk, std::abs (a + b + d + e));
            }
            return pk;
        }
    };

    // The limiter on its own, up to 8 channels in place, all taking the same gain (Warden's Link at 100). The sound leaves latency() samples late.
    class TruePeakLimiter
    {
    public:
        static constexpr int MaxCh = 8;

        void prepare (double sr, double lookMs = 3.0, double releaseMs = 100.0)
        {
            t.set (sr, lookMs); sinc.make(); relC = sk::timeCoef (std::max (0.5, releaseMs) * 0.001, sr);
            for (auto& c : ch) c.prepareLim (t);
            ceilB.assign ((size_t) (t.ll + 1), ceiling);
            reset();
        }
        void reset()
        {
            for (auto& c : ch) c.resetLim (t);
            std::fill (ceilB.begin(), ceilB.end(), ceiling);
            lp = 0; clock = 0; last = 1.0; fresh = true;
        }
        int latency() const { return t.ll; }
        void setCeiling (double lin) { ceiling = lin; if (fresh) std::fill (ceilB.begin(), ceilB.end(), lin); }
        double gainReduction() const { return last; }      // the gain now, 1 = nothing taken off

        inline void process (double* io, int n)
        {
            fresh = false;
            const int len = t.ll + 1, rd = (lp + 1) % len;
            ceilB[(size_t) lp] = ceiling; const double top = ceilB[(size_t) rd];      // the ceiling the sound now leaving was measured with
            double rmin = 1.0;
            for (int c = 0; c < n; ++c)
            {
                const double u = std::isfinite (io[c]) ? std::clamp (io[c], -1000.0, 1000.0) : 0.0;
                const double pk = sinc.read (ch[(size_t) c], u, ceiling);
                ch[(size_t) c].lb[(size_t) lp] = u;
                if (pk > ceiling) rmin = std::min (rmin, ceiling / pk);
            }
            last = ch[0].gain (rmin, clock, t, relC);      // one gain for all: the first channel's gain stage serves
            for (int c = 0; c < n; ++c) io[c] = std::clamp (ch[(size_t) c].lb[(size_t) rd] * last, -top, top);
            lp = rd; ++clock;
        }

    private:
        LimTimes t; TruePeakSinc sinc; std::array<LimChan, MaxCh> ch; std::vector<double> ceilB;
        double relC = 0.99, ceiling = 0.89, last = 1.0; int lp = 0; long long clock = 0; bool fresh = true;
    };
}
