#pragma once
// A simple head for a headphone monitor: each of the 8 kit slots (L R C LFE Ls Rs Lsr Rsr) reaches the two ears with a delay, a level and a
// low-pass that depend on its angle. Used by the kit processor's BIN key (Traits kBinaural). Monitoring only.
#include <algorithm>
#include <array>
#include <cmath>

namespace sk
{
    // a simple head: each speaker reaches the two ears with a delay, a level and a low-pass that depend on its angle
    class Binaural
    {
    public:
        void prepare (double sampleRate) { sr = sampleRate; reset(); }
        void reset() { for (auto& s : sp) { std::fill (std::begin (s.ring[0]), std::end (s.ring[0]), 0.0); std::fill (std::begin (s.ring[1]), std::end (s.ring[1]), 0.0); s.lp[0] = s.lp[1] = s.rr[0] = s.rr[1] = 0.0; } pos = 0; }
        // x: the eight speaker samples; slots: how many are in use (for the angles); the ears come back in l and r
        void process (const double* x, int slots, double& l, double& r)
        {
            pos = (pos + 1) & 63; l = r = 0.0;
            const int n = slots >= 8 ? 8 : (slots >= 6 ? 6 : std::max (1, std::min (2, slots)));
            for (int k = 0; k < n; ++k)
            {
                Spk& s = sp[(size_t) k];
                s.ring[0][pos] = s.ring[1][pos] = std::isfinite (x[k]) ? x[k] : 0.0;   // (a bad sample would stay in the filters)
                const double a = k == 3 ? 0.0 : angle (k, n), sn = std::sin (a), cs = std::cos (a), lat = std::abs (std::asin (std::clamp (sn, -1.0, 1.0)));
                const double itd = sr * 0.0875 / 343.0 * (lat + std::sin (lat));             // samples: the far ear is later
                const double lagL = sn > 0.0 ? itd : 0.0, lagR = sn < 0.0 ? itd : 0.0;
                for (int e = 0; e < 2; ++e)
                {
                    const double lag = e == 0 ? lagL : lagR, far = (e == 0 ? sn > 0.0 : sn < 0.0) ? std::abs (sn) : 0.0;
                    double d = s.ring[e][(pos - (int) lag) & 63] * (1.0 - (lag - (int) lag)) + s.ring[e][(pos - (int) lag - 1) & 63] * (lag - (int) lag);
                    const double fc = 16000.0 - 13500.0 * far, c = 1.0 - std::exp (-6.283185307179586 * fc / sr);
                    s.lp[e] += (d - s.lp[e]) * c; d = s.lp[e];
                    const double rear = cs < 0.0 ? -cs * 0.6 : 0.0, cr = 1.0 - std::exp (-6.283185307179586 * 6500.0 / sr);       // behind: duller
                    s.rr[e] += (d - s.rr[e]) * cr; d += rear * (s.rr[e] - d);
                    d *= 1.0 - 0.35 * far - 0.1 * rear;
                    (e == 0 ? l : r) += d;
                }
            }
            l *= 0.75; r *= 0.75;
        }
    private:
        static double angle (int slot, int n)
        {
            static const double deg[8] = { -30.0, 30.0, 0.0, 0.0, -110.0, 110.0, -150.0, 150.0 };
            double d = deg[slot]; if (n >= 8 && (slot == 4 || slot == 5)) d = slot == 4 ? -90.0 : 90.0; if (n == 1) d = 0.0;
            return d * 3.14159265358979323846 / 180.0;
        }
        struct Spk { double ring[2][64] = {}; double lp[2] = {}, rr[2] = {}; };
        double sr = 48000.0; std::array<Spk, 8> sp; int pos = 0;
    };

}
