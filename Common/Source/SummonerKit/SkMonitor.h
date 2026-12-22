#pragma once
// The console's monitor key (replaces BIN): how the eight kit slots (L R C LFE Ls Rs Lsr Rsr) are heard on two speakers or headphones.
//   Binaural  a spherical head (Brown and Duda 1998: a head-shadow shelf and the Woodworth delay for each ear, from each speaker's angle),
//             a duller sound from behind (the pinna), the LFE at both ears, and a few quiet early reflections so the sound sits outside the head.
//             Not a measured HRTF: the front / back difference is weaker than a real head's.
//   Lo/Ro     the standard stereo fold-down (ITU-R BS.775): L + 0.707 C + 0.707 Ls + 0.707 Lsr; no LFE. What a stereo player makes of the mix.
//   Lt/Rt     the Dolby Surround matrix: the surrounds (-3 dB) shifted 90 degrees, out of phase into Lt and in phase into Rt (a matrix decoder
//             can pull them back out). The 90 degree band is 30 Hz to 15 kHz at 48 kHz, and scales with the sample rate.
//   Mono      (Lo + Ro) / 2 on both sides: what a phone speaker or a mono TV makes of it.
// On a stereo track the engine runs as virtual 7.1 for every mode, so each mode folds the full surround placement. Monitoring only.
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace sk::mon
{
    enum Mode { off = 0, binaural, loro, ltrt, mono, kModes };
    inline const char* name (int m)
    {
        static const char* n[kModes] = { "Off (speakers as the track has them)", "Binaural (headphones)", "Lo/Ro stereo fold-down",
                                          "Lt/Rt matrix fold-down", "Mono (phone, TV)" };
        return n[std::clamp (m, 0, kModes - 1)];
    }
    inline const char* keyText (int m) { static const char* n[kModes] = { "MON", "BIN", "LO/RO", "LT/RT", "MONO" }; return n[std::clamp (m, 0, kModes - 1)]; }

    // speaker angles in degrees (0 = front, + = right) for the kit slots, given how many slots are in use
    inline double slotDeg (int slot, int n)
    {
        static const double deg[8] = { -30.0, 30.0, 0.0, 0.0, -110.0, 110.0, -150.0, 150.0 };
        if (n == 1) return 0.0;
        if (n >= 8 && (slot == 4 || slot == 5)) return slot == 4 ? -90.0 : 90.0;
        return deg[std::clamp (slot, 0, 7)];
    }

    // 90 degree phase pair (two all-pass chains); chain 1 lags chain 0 by 90 degrees
    struct Hilbert90
    {
        static constexpr int N = 4;
        double a2[2][N] = {}, x1[2][N] = {}, x2[2][N] = {}, y1[2][N] = {}, y2[2][N] = {}, dly = 0.0;
        Hilbert90()
        {
            static const double ca[N] = { 0.6923878, 0.9360654322959, 0.9882295226860, 0.9987488452737 };
            static const double cb[N] = { 0.4021921162426, 0.8561710882420, 0.9722909545651, 0.9952884791278 };
            for (int i = 0; i < N; ++i) { a2[0][i] = cb[i] * cb[i]; a2[1][i] = ca[i] * ca[i]; }
        }
        void reset() { for (int c = 0; c < 2; ++c) for (int i = 0; i < N; ++i) x1[c][i] = x2[c][i] = y1[c][i] = y2[c][i] = 0.0; dly = 0.0; }
        double run (int chain, double x)
        {
            for (int i = 0; i < N; ++i)
            {
                const double y = a2[chain][i] * (x + y2[chain][i]) - x2[chain][i];
                x2[chain][i] = x1[chain][i]; x1[chain][i] = x; y2[chain][i] = y1[chain][i]; y1[chain][i] = y; x = y;
            }
            if (chain == 1) { const double o = dly; dly = x; return o; }
            return x;
        }
    };

    class Monitor
    {
    public:
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            ringN = 1; while (ringN < (int) (sr * 0.0015) + 4) ringN <<= 1;                 // the longest head delay is about 0.66 ms
            for (auto& s : sp) for (int e = 0; e < 2; ++e) s.ring[e].assign ((size_t) ringN, 0.0);
            erN = 1; while (erN < (int) (sr * 0.03) + 4) erN <<= 1;                       // early reflections up to 23 ms
            for (int e = 0; e < 2; ++e) er[e].assign ((size_t) erN, 0.0);
            static const double ms[kTaps] = { 4.3, 7.9, 11.7, 16.1, 19.3, 22.7 };
            for (int i = 0; i < kTaps; ++i) tap[i] = std::max (1, (int) (ms[i] * 0.001 * sr));
            cRoom = 1.0 - std::exp (-6.283185307179586 * 5000.0 / sr);
            cRear = 1.0 - std::exp (-6.283185307179586 * 4200.0 / sr);
            builtFor = -1;
            reset();
        }
        void reset()
        {
            for (auto& s : sp) for (int e = 0; e < 2; ++e) { std::fill (s.ring[e].begin(), s.ring[e].end(), 0.0); s.sx[e] = s.sy[e] = s.rr[e] = 0.0; }
            for (int e = 0; e < 2; ++e) { std::fill (er[e].begin(), er[e].end(), 0.0); erLp[e] = 0.0; }
            for (auto& h : hil) h.reset();
            pos = erPos = 0;
        }

        // x: the eight kit slots; slots: how many are in use (5.1 = 6, 7.1 = 8; 2 = stereo); the two outputs come back in l and r
        void process (const double* in, int slots, int mode, double& l, double& r)
        {
            double x[8];                                                               // a NaN or infinite sample counts as silence: it would stay in the filters
            for (int k = 0; k < 8; ++k) x[k] = std::isfinite (in[k]) ? in[k] : 0.0;
            const int n = slots >= 8 ? 8 : (slots >= 6 ? 6 : std::max (1, std::min (2, slots)));
            const double C = 0.70710678118654752;
            if (mode == loro || mode == mono || mode == ltrt)
            {
                const double ls = n >= 6 ? x[4] + (n >= 8 ? x[6] : 0.0) : 0.0, rs = n >= 6 ? x[5] + (n >= 8 ? x[7] : 0.0) : 0.0, c = n >= 6 || n == 1 ? x[2] : 0.0;
                if (mode == ltrt)
                {
                    const double s = C * C * (ls + rs);                                   // the surround sum, -3 dB, then -3 dB into each side
                    const double fl = hil[0].run (0, x[0]), fr = hil[1].run (0, x[1]), fc = hil[2].run (0, c), fs = hil[3].run (1, s);
                    l = fl + C * fc - fs; r = fr + C * fc + fs;
                    return;
                }
                l = x[0] + C * c + C * ls; r = x[1] + C * c + C * rs;
                if (mode == mono) l = r = 0.5 * (l + r);
                return;
            }
            if (mode != binaural) { l = x[0]; r = x[1]; return; }

            if (builtFor != n) build (n);
            pos = (pos + 1) & (ringN - 1);
            double dl = 0.0, dr = 0.0;
            for (int k = 0; k < n; ++k)
            {
                Spk& s = sp[(size_t) k];
                const double v = x[k] * (k == 3 ? 1.0 : s.norm);
                if (k == 3) { dl += 0.5 * v; dr += 0.5 * v; continue; }                // LFE: at both ears
                for (int e = 0; e < 2; ++e)
                {
                    s.ring[(size_t) e][(size_t) pos] = v;
                    const double lag = s.lag[e]; const int li = (int) lag; const double fr = lag - li;
                    double d = s.ring[(size_t) e][(size_t) ((pos - li) & (ringN - 1))] * (1.0 - fr) + s.ring[(size_t) e][(size_t) ((pos - li - 1) & (ringN - 1))] * fr;
                    const double y = s.b0[e] * d + s.b1[e] * s.sx[e] - s.a1[e] * s.sy[e];   // head shadow (one pole, one zero)
                    s.sx[e] = d; s.sy[e] = y; d = y;
                    s.rr[e] += (d - s.rr[e]) * cRear; d += s.rear * (s.rr[e] - d);           // behind: duller
                    (e == 0 ? dl : dr) += d;
                }
            }
            dl *= kDirect; dr *= kDirect;
            // a few quiet early reflections, crossed between the ears, so the sound sits outside the head
            erPos = (erPos + 1) & (erN - 1);
            er[0][(size_t) erPos] = dl; er[1][(size_t) erPos] = dr;
            double rl = 0.0, rrr = 0.0;
            for (int i = 0; i < kTaps; ++i)
            {
                const double g = kRoom * (1.0 - 0.09 * i);
                const int p = (erPos - tap[i]) & (erN - 1);
                if (i & 1) { rl += g * er[1][(size_t) p]; rrr += g * er[0][(size_t) p]; } else { rl += g * er[0][(size_t) p]; rrr += g * er[1][(size_t) p]; }
            }
            erLp[0] += (rl - erLp[0]) * cRoom; erLp[1] += (rrr - erLp[1]) * cRoom;
            l = dl + erLp[0]; r = dr + erLp[1];
        }

    private:
        static constexpr int kTaps = 6;
        static constexpr double kDirect = 0.92, kRoom = 0.11;
        void build (int n)
        {
            const double pi = 3.14159265358979323846, a = 0.0875, c = 343.0, w0 = c / a, K = 2.0 * sr;
            for (int k = 0; k < 8; ++k)
            {
                Spk& s = sp[(size_t) k];
                const double az = slotDeg (k, n) * pi / 180.0;
                s.rear = std::cos (az) < 0.0 ? -std::cos (az) * 0.55 : 0.0;
                for (int e = 0; e < 2; ++e)
                {
                    const double ear = e == 0 ? -pi / 2.0 : pi / 2.0;
                    double inc = std::abs (az - ear); if (inc > pi) inc = 2.0 * pi - inc;       // angle from the ear's axis, 0 to pi
                    const double amin = 0.1, tmin = 150.0 * pi / 180.0;
                    const double alpha = (1.0 + amin / 2.0) + (1.0 - amin / 2.0) * std::cos (inc / tmin * pi);
                    const double den = 2.0 * w0 + K;
                    s.b0[e] = (2.0 * w0 + alpha * K) / den; s.b1[e] = (2.0 * w0 - alpha * K) / den; s.a1[e] = (2.0 * w0 - K) / den;
                    const double t = inc < pi / 2.0 ? -(a / c) * std::cos (inc) : (a / c) * (inc - pi / 2.0);
                    s.lag[e] = (t + a / c) * sr;                                               // Woodworth, shifted so the near ear is at 0
                }
                // level: the same power at the two ears (50 Hz to 16 kHz, flat) from every angle, so turning a sound round does not make it louder
                double pw = 0.0; int cnt = 0;
                for (double f = 50.0; f < std::min (16000.0, 0.45 * sr); f *= 1.12, ++cnt)
                {
                    const double w = 2.0 * pi * f / sr, cw = std::cos (w), sw = std::sin (w);
                    for (int e = 0; e < 2; ++e)
                    {
                        const double nr = s.b0[e] + s.b1[e] * cw, ni = -s.b1[e] * sw, dr = 1.0 + s.a1[e] * cw, di = -s.a1[e] * sw;
                        double h2 = (nr * nr + ni * ni) / (dr * dr + di * di);
                        const double pr = 1.0 / (1.0 + (f / 4200.0) * (f / 4200.0)), lo = 1.0 - s.rear + s.rear * std::sqrt (pr);   // the rear shelf, roughly
                        pw += h2 * lo * lo;
                    }
                }
                s.norm = std::sqrt (1.0 / std::max (1.0e-9, pw / std::max (1, cnt)));             // 1 = the two ears together at the speaker's power
            }
            builtFor = n;
        }
        struct Spk { std::vector<double> ring[2]; double lag[2] = {}, b0[2] = {}, b1[2] = {}, a1[2] = {}, sx[2] = {}, sy[2] = {}, rr[2] = {}, rear = 0.0, norm = 1.0; };
        double sr = 48000.0, cRoom = 0.5, cRear = 0.5, erLp[2] = {};
        std::array<Spk, 8> sp; std::vector<double> er[2];
        int ringN = 64, erN = 2048, pos = 0, erPos = 0, builtFor = -1, tap[kTaps] = {};
        Hilbert90 hil[4];
    };
}
