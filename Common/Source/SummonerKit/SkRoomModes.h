// SkRoomModes.h - the bass resonances of a box room (2026-12-22), for Masonry and Hollow. Plain C++17, no JUCE, no allocation.
//
// The reflection and reverb engines treat sound as rays or as a diffuse field; below a few hundred hertz a real room rings at its own
// frequencies instead (f = c/2 sqrt ((nx/W)^2 + (ny/D)^2 + (nz/H)^2)). This is a bank of up to 48 of those resonances:
//   * which ones: every mode below the Schroeder frequency 2000 sqrt (T60 / V), never above 200 Hz (a large hall has few or none);
//   * how loud each is: the mode shape cos (nx pi x / W) ... at the source times the same at the listener, so moving either one changes it
//     (a source in the middle of the room does not drive the odd modes across it);
//   * how long it rings: the surfaces' absorption at 125 Hz, the walls a mode travels between counting twice.
// Level: at 100 % the bank carries, on average over its band, the power of the room's reverberant field against the direct sound
// (16 pi d^2 / R, at most +6 dB), and no resonance stands more than 15 dB over the direct sound. 0 % is silent and costs nothing.
#pragma once
#include "SkRoom.h"
#include <algorithm>
#include <cmath>

namespace sk::room
{
    class Modes
    {
    public:
        static constexpr int kMax = 48;

        void prepare (double sr) { sr_ = sr > 1000.0 ? sr : 48000.0; valid_ = false; reset(); }
        void reset()
        {
            for (auto& m : mode_) { m.y1 = m.y2 = 0.0; m.a1 = m.t1; m.a2 = m.t2; m.g = m.tg; }
            ringing_ = false; quiet_ = 0;
        }
        bool active() const { return amount_ > 0.0 || ringing_; }
        int  count() const { return n_; }
        double frequency (int i) const { return mode_[std::clamp (i, 0, kMax - 1)].f; }

        // dims and positions in metres; materials W E N S floor ceiling; extraAbsorb in square metres of open window; amount 0..2
        void set (double W, double D, double H, double sx, double sy, double sz, double lx, double ly, double lz,
                  const int mat[6], double extraAbsorb, double amount)
        {
            amount = std::isfinite (amount) ? std::clamp (amount, 0.0, 2.0) : 0.0;
            if (amount <= 0.0 && amount_ <= 0.0) return;
            const double key[16] = { W, D, H, sx, sy, sz, lx, ly, lz, (double) mat[0], (double) mat[1], (double) mat[2], (double) mat[3],
                                     (double) (mat[4] * 100 + mat[5]), extraAbsorb, amount };
            if (valid_ && std::equal (key, key + 16, key_)) return;
            const bool first = ! valid_;
            std::copy (key, key + 16, key_); valid_ = true; amount_ = amount;
            design (W, D, H, sx, sy, sz, lx, ly, lz, mat, extraAbsorb);
            if (first) for (auto& m : mode_) { m.a1 = m.t1; m.a2 = m.t2; m.g = m.tg; }
        }

        // adds the resonances of `mono` to left and right
        void process (const float* mono, float* left, float* right, int n, float gain = 1.0f)
        {
            if (! active()) return;
            for (int done = 0; done < n; )
            {
                const int len = std::min (32, n - done);
                double acc[32] = {};
                double peakIn = 0.0;
                for (int i = 0; i < len; ++i) { const double x = mono[done + i]; if (! (std::abs (x) < 1.0e6)) continue; peakIn = std::max (peakIn, std::abs (x)); }
                double energy = 0.0;
                const double k = 0.05;   // the coefficients glide (about 13 ms at 48 kHz), so a dragged wall does not click
                for (int m = 0; m < kMax; ++m)
                {
                    Mode& r = mode_[m];
                    r.a1 += (r.t1 - r.a1) * k; r.a2 += (r.t2 - r.a2) * k; r.g += (r.tg - r.g) * k;
                    if (std::abs (r.g) < 1.0e-12 && std::abs (r.y1) + std::abs (r.y2) < 1.0e-9) { r.y1 = r.y2 = 0.0; continue; }
                    double y1 = r.y1, y2 = r.y2; const double a1 = r.a1, a2 = r.a2, g = r.g;
                    for (int i = 0; i < len; ++i)
                    {
                        double x = mono[done + i]; if (! (std::abs (x) < 1.0e6)) x = 0.0;
                        const double y = a1 * y1 - a2 * y2 + g * x + 1.0e-20;
                        y2 = y1; y1 = y; acc[i] += y;
                    }
                    if (! std::isfinite (y1)) y1 = y2 = 0.0;
                    r.y1 = y1; r.y2 = y2; energy += y1 * y1 + y2 * y2;
                }
                for (int i = 0; i < len; ++i) { const float y = (float) acc[i] * gain; left[done + i] += y; right[done + i] += y; }
                quiet_ = ((peakIn == 0.0 || amount_ <= 0.0) && energy < 1.0e-14) ? quiet_ + len : 0;
                ringing_ = quiet_ < 64;
                done += len;
            }
        }

    private:
        struct Mode { double f = 0, a1 = 0, a2 = 0, g = 0, t1 = 0, t2 = 0, tg = 0, y1 = 0, y2 = 0; };
        struct Cand { double f; int nx, ny, nz; };

        void design (double W, double D, double H, double sx, double sy, double sz, double lx, double ly, double lz,
                     const int mat[6], double extraAbsorb)
        {
            constexpr double c = 343.0, pi = 3.14159265358979323846;
            W = std::clamp (W, 1.0, 250.0); D = std::clamp (D, 1.0, 250.0); H = std::clamp (H, 1.0, 120.0);
            const double V = W * D * H, sArea[3] = { D * H, W * H, W * D }, S = 2.0 * (sArea[0] + sArea[1] + sArea[2]);
            double aAxis[3];
            for (int a = 0; a < 3; ++a) aAxis[a] = sArea[a] * ((double) materialAlpha7 (mat[2 * a], 0) + (double) materialAlpha7 (mat[2 * a + 1], 0));
            const double extra = std::max (0.0, extraAbsorb), aAll = std::min (aAxis[0] + aAxis[1] + aAxis[2] + extra, 0.98 * S);
            const double t60 = 0.161 * V / std::max (aAll, 0.01 * S);
            const double top = std::min (200.0, 2000.0 * std::sqrt (t60 / V));

            // the lowest kMax modes below the top, in order of frequency
            Cand list[kMax]; int count = 0;
            const int mx = (int) (2.0 * W * top / c), my = (int) (2.0 * D * top / c), mz = (int) (2.0 * H * top / c);
            for (int x = 0; x <= mx; ++x)
                for (int y = 0; y <= my; ++y)
                    for (int z = 0; z <= mz; ++z)
                    {
                        if (x + y + z == 0) continue;
                        const double f = 0.5 * c * std::sqrt ((x / W) * (x / W) + (y / D) * (y / D) + (z / H) * (z / H));
                        if (f >= top || (count == kMax && f >= list[kMax - 1].f)) continue;
                        int i = count < kMax ? count++ : kMax - 1;
                        for (; i > 0 && list[i - 1].f > f; --i) list[i] = list[i - 1];
                        list[i] = { f, x, y, z };
                    }

            double rn[kMax], g[kMax], th[kMax], power = 0.0, thetaTop = 0.0;
            for (int i = 0; i < count; ++i)
            {
                const Cand& m = list[i];
                const int order[3] = { m.nx, m.ny, m.nz };
                double A = extra; for (int a = 0; a < 3; ++a) A += aAxis[a] * (order[a] > 0 ? 1.0 : 0.5);
                A = std::clamp (A, 0.005 * S, 0.98 * S);
                const double delta = c * A / (8.0 * V);                       // 1/s: amplitude falls as e^(-delta t)
                const double w = 2.0 * pi * m.f;
                auto shape = [&] (double x, double y, double z) { return std::cos (m.nx * pi * x / W) * std::cos (m.ny * pi * y / D) * std::cos (m.nz * pi * z / H); };
                const double norm = (m.nx ? 2.0 : 1.0) * (m.ny ? 2.0 : 1.0) * (m.nz ? 2.0 : 1.0);
                rn[i] = std::exp (-delta / sr_);
                th[i] = w / sr_;
                const double fade = 1.0 - std::pow (m.f / top, 4.0);          // the top of the band hands over to the diffuse field
                g[i] = 4.0 * pi * c * c * norm * shape (sx, sy, sz) * shape (lx, ly, lz) * fade / (V * w * sr_);
                const double peak = std::abs (g[i]) / (2.0 * (1.0 - rn[i]));
                power += g[i] * g[i] / (2.0 * (1.0 - rn[i] * rn[i]));
                thetaTop = top * 2.0 * pi / sr_;
            }

            const double dx = sx - lx, dy = sy - ly, dz = sz - lz, d = std::max (1.0, std::sqrt (dx * dx + dy * dy + dz * dz));
            const double aMean = aAll / S, R = S * aMean / std::max (1.0 - aMean, 0.02);
            const double target = std::min (16.0 * pi * d * d / std::max (R, 0.01), 4.0);
            const double meanPower = power > 0.0 ? power * pi / thetaTop : 0.0;
            double scale = meanPower > 0.0 ? std::sqrt (target / meanPower) : 0.0;
            // (no resonance more than 15 dB over the direct sound, whatever the average asks)
            double worst = 0.0; for (int i = 0; i < count; ++i) worst = std::max (worst, std::abs (g[i]) / (2.0 * (1.0 - rn[i])));
            if (worst > 0.0) scale = std::min (scale, 5.62 / worst);

            for (int i = 0; i < kMax; ++i)
            {
                Mode& m = mode_[i];
                if (i < count && th[i] < 2.5)
                {
                    m.f = list[i].f;
                    m.t1 = 2.0 * rn[i] * std::cos (th[i]); m.t2 = rn[i] * rn[i];
                    m.tg = g[i] * scale * rn[i] * std::sin (th[i]) * amount_;
                }
                else m.tg = 0.0;
            }
            n_ = count;
            if (amount_ > 0.0) ringing_ = true;
        }

        double sr_ = 48000.0, amount_ = 0.0, key_[16] = {};
        bool valid_ = false, ringing_ = false;
        int n_ = 0, quiet_ = 0;
        Mode mode_[kMax];
    };
}
