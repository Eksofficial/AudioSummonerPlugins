#pragma once

// Cabal, Strings: one or two strings, plucked or bowed, over a resonant body, with sympathetic strings beside them.
//  - plucked: a loop of one period: a delay (six-point interpolation), all-passes for stiffness, a low pass for damping. The pluck
//    goes in twice, once for each way it travels; two pickups listen along the loop.
//  - bowed: two delay lines meet at the bow, bow to bridge and bow to nut. Where they meet, a friction curve decides how much of
//    the bow's speed the string takes over. It runs at twice the rate under 50 kHz.
// The delays are what is left of the period after every filter's own delay at the note, so tuning holds while Damping and
// Stiffness move. Plain C++, no JUCE.

#include "SpiritIron.h"
#include "CabalSimd.h"

namespace cnc
{
    struct SpiritStrings final : Spirit
    {
        static constexpr int kPass = 6, kBody = 11, kSym = 4;

        void prepare (double rate, int) override
        {
            sr = phys::clampv (rate, 8000.0, 768000.0); over = sr < 50000.0 ? 2 : 1;
            const int P = phys::pow2 (sr * over / kLow + 16), H = P / 2;
            mem.assign ((size_t) (3 * P + kSym * H), 0.0f);
            for (int i = 0; i < 2; ++i) { str[i].a.set (mem.data() + i * P, P); str[i].b.set (mem.data() + 2 * P + i * H, H); }
            pluckMem.set (mem.data() + 2 * P, P);
            for (int i = 0; i < kSym; ++i) sym[i].d.set (mem.data() + 3 * P + i * H, H);
            hush.prepare (sr); start ({}, nullptr, 1);
        }
        void start (const NoteInfo& n, const LayerData*, std::uint32_t seed) override
        {
            std::fill (mem.begin(), mem.end(), 0.0f);
            for (auto& s : str) { s.a.w = s.b.w = 0; s.reset(); }
            pluckMem.w = 0; for (auto& s : sym) { s.d.w = 0; s.lp = s.g = s.len = 0; }
            for (auto& r : body) r = {};
            for (auto& r : bodyT) r = {};
            for (auto& p : pulse) p = {};
            halfL.clear(); halfR.clear();
            rng.seed (seed * 2654435761u + 131u); nz.seed (seed * 1664525u + 577u); nz.setRate (sr);
            turn = (seed & 1u) ? 1 : -1; ownHit = n.ownHit; mode = -1; first = true; released = choked = false;
            vel = phys::clampv (n.velocity, 0.0f, 1.0f); pending = vel > 0.0f; noteHz = n.hz > 1.0f ? n.hz : 261.63;
            size = -99; mat = -1; xg = 1; tens = 0; exLv = 0; agc = 1; fmTop = 0; bowV = 0; bowT = 0; bowF = 0; bowPhase = 0; bowAge = 0; dcL = dcR = dxL = dxR = 0; outPk = 0; touch = 0; touchG = 1; lvl = 0; nzS = 0; symAmt = 0; norm = 0; hush.reset(); ear.reset(); ease.reset(); evenHz = 0; detUp = detDn = 1; placeNow = 0.18;
            std::fill_n (bandE, kBands, 0.0f);
            for (auto& x : cur) x = 0;
        }
        void release() override { released = true; }
        void choke() override { choked = true; for (auto& p : pulse) p.on = false; bowT = 0; }
        unsigned accepts() const override { return acStrike | acExcite | acFM | acBody; }
        bool silent() const override { return hush.silent(); }

        void render (SpiritBlock& given) override
        {
            SpiritBlock b = given; ease.run (b.dial, eStrings, b.opt[0] >= 0.5f ? 1 : 0, b.opt[0] >= 0.5f ? 0xfffu : 0xff0u, sr);          // not the ones only a pluck reads
            control (b);
            const bool bowed = mode == 1;
            if (pending) { if (bowed) bow (b, vel); else if (ownHit) pluck (b, 0, vel); pending = false; }
            if (b.strikeAt >= 0 && b.strikeVel > 0.0f)
            {
                choked = false; vel = phys::clampv (b.strikeVel, 0.0f, 1.0f);
                if (bowed) bow (b, vel); else pluck (b, std::min (b.strikeAt, kBlock - 1), vel);
            }
            if (hush.silent() && b.excite == nullptr && (released || choked) && ! anyPulse())
            {
                std::fill_n (b.outL, kBlock, 0.0f); std::fill_n (b.outR, kBlock, 0.0f); outPk = 0; lvl = 0; return;
            }
            float yL[kBlock], yR[kBlock];
            const bool busy = bowed ? runBow (b, yL, yR) : runPluck (b, yL, yR);
            colour (yL, yR, b.outL, b.outR);
            float pk = 0; for (int i = 0; i < kBlock; ++i) pk = std::max (pk, std::max (std::abs (b.outL[i]), std::abs (b.outR[i])));
            outPk = std::max (pk, outPk * 0.9f);
            hush.block (pk, busy, kBlock);
        }

        // tie Vocode: the source through the wooden body
        void bodyFilter (const float* in, float* out, int n) override
        {
            for (int i = 0; i < n; ++i)
            {
                const double x = phys::clampv (in[i], -8.0f, 8.0f); double y = 0.12 * x;
                for (int k = 0; k < kBody; ++k) { auto& t = bodyT[k]; const auto& r = body[k]; t.run (x, r); y += 0.6 * kGain[box][k] * t.bp * r.k; }
                out[i] = phys::softOut ((float) (y * 2.6));
            }
            for (auto& t : bodyT) { if (std::abs (t.s1) < 1e-15) t.s1 = 0; if (std::abs (t.s2) < 1e-15) t.s2 = 0; }
        }
        void bands (float out[kBands]) const override
        {
            for (int j = 0; j < kBands; ++j) out[j] = 0.0f;
            const double f = noteHz; if (outPk <= 0) return;
            for (int n = 1; n <= 40 && n * f < 12000.0; ++n) { const int j = (int) (std::log (std::max (1.0, n * f / 80.0)) / std::log (150.0) * kBands); out[phys::clampv (j, 0, kBands - 1)] += outPk * 0.5f / (float) n; }
        }
        // a: the string's shape from bridge to nut (its displacement now, drawn from the two waves); b: how far it swings there, over one
        // period; pt: x = place on the string, y = shape there, s = its force or level, t = 0 pluck or bow, 1 and 2 the pickups
        void view (SpiritView& v) const override
        {
            static constexpr int K = 96, T = 24; v.na = v.nb = K; v.np = 3; v.level = outPk; v.pos = (float) (bowPhase - std::floor (bowPhase));
            const auto& s = str[0]; const double P = std::max (8.0, s.per); double sh[K] = {}, sw[K] = {};
            const bool bowed = mode == 1; const double q = cur[0];
            for (int t = 0; t < T; ++t)
            {
                double y[K]; double sum = 0.0; const int sub = 2;
                for (int i = 0; i < K; ++i)
                {
                    double g = 0.0;
                    for (int j = 0; j < sub; ++j)
                    {
                        const double x = (i + (j + 0.5) / sub) / K; double r, l;       // the waves towards the nut and towards the bridge, t steps ago
                        const double back = t * P / T;
                        if (bowed && x < q) { l = s.b.near (1.0 + fold ((q - x) * P * 0.5 + back, s.b.m - 2)); r = -s.b.near (1.0 + fold ((q + x) * P * 0.5 + back, s.b.m - 2)); }
                        else if (bowed) { r = s.a.near (1.0 + fold ((x - q) * P * 0.5 + back, s.a.m - 2)); l = -s.a.near (1.0 + fold ((2.0 - q - x) * P * 0.5 + back, s.a.m - 2)); }
                        else { r = s.a.near (1.0 + fold (x * P * 0.5 + back, s.a.m - 2)); l = -s.a.near (1.0 + fold (P - x * P * 0.5 + back, s.a.m - 2)); }
                        g += l - r;
                    }
                    sum += g / (K * sub); y[i] = sum;
                }
                for (int i = 0; i < K; ++i) { const double z = (y[i] - sum * (i + 1.0) / K) * viewGain; if (t == 0) sh[i] = z; sw[i] = std::max (sw[i], std::abs (z)); }
            }
            for (int i = 0; i < K; ++i) { v.a[(size_t) i] = (float) phys::clampv (sh[i], -1.0, 1.0); v.b[(size_t) i] = (float) phys::clampv (sw[i], 0.0, 1.0); }
            auto y = [&] (double x) { return v.a[(size_t) phys::clampv ((int) (x * K), 0, K - 1)]; };
            v.pt[0] = { (float) q, y (q), (float) (bowed ? bowF : anyPulse() ? 1.0 : 0.0), 0.0f };
            v.pt[1] = { (float) cur[1], y (cur[1]), outPk, 1.0f }; v.pt[2] = { (float) cur[2], y (cur[2]), outPk, 2.0f };
        }

    private:
        static constexpr double kLow = 13.0;                          // Hz: the longest loop
        // the bodies: 0 a wooden box, 1 a skin stretched on a small bowl (rebab, banjo), 2 a round gourd (tanbur, sitar)
        static constexpr int kBodies = 3;
        static constexpr double kBodyHz[kBodies][kBody] = { { 98, 196, 238, 392, 455, 570, 770, 1080, 1620, 2450, 3400 },
                                                            { 220, 350, 470, 505, 583, 642, 694, 770, 1150, 1900, 3100 },
                                                            { 92, 118, 187, 262, 318, 415, 610, 890, 1350, 2100, 2900 } };
        static constexpr double kGain[kBodies][kBody] = { { 1.3, 1.7, 1.2, 1.4, 1.1, 1.2, 1.0, 0.9, 0.85, 0.75, 0.55 },
                                                          { 1.6, 1.5, 1.1, 1.0, 1.2, 0.9, 0.9, 0.8, 1.0, 0.9, 0.6 },
                                                          { 2.0, 1.4, 1.1, 1.3, 1.0, 0.8, 0.7, 0.6, 0.9, 0.8, 0.5 } };
        static constexpr double kBodyQ[kBodies][kBody] = { { 9, 12, 16, 14, 14, 12, 10, 8, 6, 5, 4 },
                                                           { 16, 18, 14, 14, 12, 12, 10, 9, 6, 5, 4 },
                                                           { 7, 8, 10, 12, 12, 11, 9, 8, 7, 6, 5 } };
        static double fold (double x, double m) { return x < m ? x : m; }
        struct Mat { double bright, t5k, stiff, decay; };
        static const Mat& material (int m)
        {   //                     pluck   ring at 5 kHz (s)   stiffness   decay
            static const Mat M[4] = { { 0.8, 0.35, 0.010, 0.8 }, { 1.7, 1.30, 0.007, 1.3 }, { 0.6, 0.22, 0.008, 0.9 }, { 2.4, 2.20, 0.022, 1.5 } };       // gut, steel, nylon, wire
            return M[phys::clampv (m, 0, 3)];
        }
        struct Svf
        {
            double g = 0, k = 1, a1 = 1, a2 = 0, a3 = 0, s1 = 0, s2 = 0, bp = 0;
            void set (double sr, double f, double q) { g = std::tan (phys::kPi * phys::clampv (f, 10.0, sr * 0.45) / sr); k = 1.0 / q; a1 = 1.0 / (1.0 + g * (g + k)); a2 = g * a1; a3 = g * a2; }
            void run (double x, const Svf& c) { const double v3 = x - s2, v1 = c.a1 * s1 + c.a2 * v3, v2 = s2 + c.a2 * s1 + c.a3 * v3; s1 = 2 * v1 - s1; s2 = 2 * v2 - s2; bp = v1; }
        };
        struct Str
        {
            phys::Line a, b;                                          // plucked: a is the loop. bowed: a goes to the nut, b to the bridge
            double ap[kPass] = {}, lp = 0, h1 = 0, h2 = 0, env = 0, per = 100;
            double a1 = 0, g = 1, c = 0, filt = 0, tA1 = 0, tG = 1, tC = 0, tFilt = 0;    // loss pole, loop gain, all-pass, the filters' delay: now and at the block's end
            int M = 0; double eIn = 0, eOut = 0;
            // the knock moves sound upwards, it must not make any: hold the changed wave to the energy it had
            double keep (double x, double y, double a) { eIn = x * x + a * (eIn - x * x); eOut = y * y + a * (eOut - y * y); return eOut > eIn ? y * std::sqrt (eIn / eOut) : y; }
            void reset() { eIn = eOut = 0; for (auto& x : ap) x = 0; lp = h1 = h2 = env = 0; per = 100; a1 = c = filt = tA1 = tC = tFilt = 0; g = tG = 1; M = 0; }
        };
        struct Sym { phys::Line d; double lp = 0, g = 0, len = 0, in = 0; };
        struct Pulse { bool on = false; int s = 0, at = 0; double pos = 0, len = 1, gain = 0, nlen = 1, noise = 0, lp = 0, a = 0.5, low = 0, al = 0.1, top = 0.3; };

        bool anyPulse() const { for (const auto& p : pulse) if (p.on) return true; return false; }

        void control (const SpiritBlock& b)
        {
            using phys::clampv;
            const int md = b.opt[0] >= 0.5f ? 1 : 0; const double R = md == 1 ? sr * over : sr;
            if (md != mode)
            {
                if (mode >= 0) { for (auto& s : str) { s.a.clear(); s.b.clear(); s.reset(); } halfL.clear(); halfR.clear(); ear.reset(); for (auto& p : pulse) p.on = false; pending = true; norm = 0; }
                mode = md; first = true; ease.reset();
                if (mode == 0) pluckMem.clear();
            }
            rate = R;
            const int mt = clampv ((int) (b.opt[1] + 0.5f), 0, 3); const Mat& M = material (mt);
            two = b.opt[2] >= 0.5f; apart = clampv (b.opt[3], 0.0f, 100.0f);
            const double hz = b.pitchHz != nullptr ? clampv ((double) b.pitchHz[kBlock - 1], kLow, R * 0.24) : 261.63; noteHz = hz;
            const double place = clampv (b.dial[0] * 0.01, md ? 0.03 : 0.015, 0.5), pick = clampv (b.dial[4] * 0.01, 0.015, 0.5), pick2 = 0.03 + 0.62 * pick;
            to[0] = place; to[1] = pick; to[2] = pick2; if (first) for (int i = 0; i < 3; ++i) cur[i] = to[i];

            const double damp = clampv (b.dial[7] * 0.01f, 0.0f, 1.0f), st = clampv (b.dial[8] * 0.01f, 0.0f, 1.0f), decay = clampv (b.dial[6], 0.1f, 30.0f);
            const double T = decay * M.decay * clampv (std::pow (220.0 / hz, 0.4), 0.2, 2.0) * (md ? 0.35 : 1.0) + (md && ! released && ! choked ? 0.3 : 0.0);         // (a bowed string must live long enough to speak)
            const double t5 = M.t5k * std::pow (10.0, (0.3 - damp) * (damp < 0.3 ? 3.0 : 1.7)) * (md ? 0.15 : 1.0);
            // key up and choke: the loop loses more on every turn
            const double xt = choked ? 0.045 : released && b.opt[5] < 0.5f ? 0.14 : 0.0, xgT = xt > 0.0 ? std::pow (10.0, -3.0 / (xt * hz)) : 1.0;
            xg += (xgT - xg) * 0.25;
            for (int i = 0; i < 2; ++i)
            {
                Str& s = str[i]; if (i == 1 && ! two) break;
                const double f = hz * std::exp2 ((two ? (i ? 0.5 : -0.5) * apart : 0.0) / 1200.0), P = R / f, w = std::min (phys::kTau / P, 2.9);
                if (first || s.M < 0) s.M = P > 70 ? 6 : P > 36 ? 3 : P > 20 ? 1 : 0;                           // stiffness needs room in the loop
                // damping: loss grows with the square of frequency, the same per second at every pitch and rate
                const double c = 6.9078 / (t5 * phys::sq (phys::kTau * 5000.0)) * 2.0 * R * R / f;
                double a = c < 1.0e-9 ? 0.0 : ((2.0 * c + 1.0) - std::sqrt (4.0 * c + 1.0)) / (2.0 * c);
                const double want = std::pow (10.0, -3.0 / (T * f)), room = want / 0.99999;
                if (phys::poleGain (a, w) < room) { const double Q = room * room, B = (1.0 - Q * std::cos (w)) / (1.0 - Q); a = std::min (a, B - std::sqrt (std::max (0.0, B * B - 1.0))); }
                s.tA1 = clampv (a, 0.0, 0.98); s.tG = std::min (0.99999, want / phys::poleGain (s.tA1, w)) * xg;
                // stiffness: all-passes that delay the low partials most, D^3 - D = 0.152 B P^3 / M
                double cf = 0.0;
                if (s.M > 0)
                {
                    const double B = M.stiff * st * st, rhs = 0.152 * B * P * P * P / s.M, most = (P * (md ? 0.3 : 0.55) - 5.0) / s.M;
                    double D = std::cbrt (rhs) + 0.34; for (int k = 0; k < 4; ++k) D -= (D * D * D - D - rhs) / std::max (0.5, 3.0 * D * D - 1.0);
                    D = clampv (D, 1.0, std::max (1.0, most)); cf = (1.0 - D) / (1.0 + D);
                }
                s.tC = cf;
                s.tFilt = phys::poleDelay (s.tA1, w) + (s.M > 0 ? s.M * phys::passDelay (cf, w) : 0.0);
                if (first) { s.a1 = s.tA1; s.g = s.tG; s.c = s.tC; s.filt = s.tFilt; s.per = P; }
            }
            if (two && ! wasTwo && ! first) { str[1].a1 = str[1].tA1; str[1].g = str[1].tG; str[1].c = str[1].tC; str[1].filt = str[1].tFilt; }
            wasTwo = two;
            // the body, and the strings beside
            const double sz = clampv (b.dial[10], -12.0f, 12.0f);
            const int bx = clampv ((int) (b.opt[6] + 0.5f), 0, kBodies - 1);
            if (sz != size || bx != box)
            {
                if (bx != box) { evenHz = 0; for (auto& r : bodyT) r.s1 = r.s2 = 0; }
                size = sz; box = bx; const double r = phys::semis (sz); for (int k = 0; k < kBody; ++k) body[k].set (sr, kBodyHz[box][k] * r, kBodyQ[box][k]);
            }
            bodyTo = clampv (b.dial[5] * 0.01f, 0.0f, 1.0f); const double sy = clampv (b.dial[11] * 0.01f, 0.0f, 1.0f); symTo = sy * sy * 0.9 + 0.25 * sy; if (first) { bodyMix = bodyTo; symAmt = symTo; }
            static const double kR[kSym] = { 0.5, 1.0017, 1.4983, 2.0035 };
            for (int k = 0; k < kSym; ++k)
            {
                double f = hz * kR[k]; while (f < 30.0) f *= 2.0; while (f > std::min (5000.0, sr * 0.1)) f *= 0.5;
                const double tt = (choked ? 0.06 : released ? (b.opt[5] < 0.5f ? 0.35 : 3.0) : 3.0) * clampv (std::sqrt (300.0 / f), 0.3, 1.5);
                sym[k].to = sr / f - 0.67; sym[k].g = std::min (0.9995, std::pow (10.0, -3.0 / (tt * f)));
                if (sym[k].len <= 0.0 || first) sym[k].len = sym[k].to;
                sym[k].in = 0.22 * std::sqrt (1.0 - sym[k].g * sym[k].g);
            }
            first = false;
        }

        // how loud the string will be at the pickups and after the body, from its first partials
        double loudness (double q, double p, double fc, double hz, double mix, double top) const
        {
            double A = 0.0;
            for (int n = 1; n <= 20; ++n)
            {
                const double f = n * hz; if (f > sr * 0.45) break;
                double re = 0.2, im = 0.0;
                for (int k = 0; k < kBody; ++k) { const double w = std::tan (phys::kPi * f / sr), g = body[k].g, x = w / g - g / w, d = body[k].k, den = d * d + x * x; re += kGain[box][k] * d * d / den; im -= kGain[box][k] * d * x / den; }
                const double B = std::hypot (1.0 - 0.9 * mix + mix * re, mix * im);
                const double a = std::sin (phys::kPi * n * q) * std::sin (phys::kPi * n * p) / std::sqrt (1.0 + phys::sq (f / fc)) * B * (top + (1.0 - top) / std::sqrt (1.0 + phys::sq (n / 1.3)));
                A += a * a;
            }
            return 2.0 * std::sqrt (A);
        }

        // how much louder or softer than its neighbours the body makes a bowed note: a held note sits on the body's peaks, a plucked one only touches them
        double bodyLift (double hz, double p, double mix) const
        {
            double A = 1.0e-9, D = 1.0e-9; const double r = phys::semis (-size);
            for (int n = 1; n <= 12; ++n)
            {
                const double f = n * hz, w = std::sin (phys::kPi * n * p) / n; double re = 0.2, im = 0.0; if (f > sr * 0.45) break;
                for (int k = 0; k < kBody; ++k) { const double y = f * r / kBodyHz[box][k], x = y - 1.0 / y, d = body[k].k, den = d * d + x * x; re += kGain[box][k] * d * d / den; im -= kGain[box][k] * d * x / den; }
                A += w * w * (phys::sq (1.0 - 0.9 * mix + mix * re) + phys::sq (mix * im)); D += w * w;
            }
            return std::sqrt (A / D);
        }

        // ---- plucked
        void pluck (const SpiritBlock& b, int at, double v)
        {
            using phys::clampv; const Mat& M = material ((int) (b.opt[1] + 0.5f)); const double hz = noteHz, P = sr / hz;
            const int stroke = clampv ((int) (b.opt[4] + 0.5f), 0, 2); bool up = stroke == 1; if (stroke == 2) { up = turn < 0; turn = -turn; }
            const double force = clampv (b.dial[1] * 0.01f, 0.0f, 1.0f), wide = clampv (b.dial[2], 0.2f, 10.0f), scrape = clampv (b.dial[3] * 0.01f, 0.0f, 1.0f);
            const double fc = std::min (sr * 0.4, (hz * 1.2 + 90.0) * std::pow (28.0, force) * M.bright * (0.45 + 0.7 * v) * (up ? 1.35 : 1.0) + 60.0);
            tens = 0.012 * phys::sq (std::max (0.0, force - 0.3)) * v * v;
            const double q = clampv (cur[0] * (up ? 0.8 : 1.0), 0.015, 0.5); placeNow = q;
            const double len = std::max (2.0 * sr / 44100.0, P * wide * 0.018 + 0.00003 * sr), A = std::max (0.02, loudness (q, cur[1], fc, hz, bodyTo, 0.05 + 0.6 * force * force));
            const double g = 0.0826 * std::pow (hz / 130.8, 0.09) * std::pow (v, 1.35) * std::pow (A, -0.85) * (0.75 + 0.5 * force) * (two ? 0.95 : 1.0);
            for (int i = 0; i < (two ? 2 : 1); ++i)
            {
                Pulse* p = &pulse[0]; for (auto& x : pulse) if (! x.on) { p = &x; break; } else if (x.pos > p->pos) p = &x;
                const int late = i == (up ? 0 : 1) && two ? (int) ((0.004 + 0.003 * rng.next()) * sr) : 0;
                *p = { true, i, at + late, 0.0, len, g * P * 0.5 / len * (i ? 0.85 : 1.0), (0.012 + 0.02 * scrape) * sr, scrape * (0.5 + 1.5 * scrape) * g * 6.0 * std::sqrt (std::min (4.0, P / 180.0)) * (up ? 1.3 : 1.0), 0.0, 1.0 - std::exp (-phys::kTau * fc / sr), 0.0, 1.0 - std::exp (-phys::kTau * 1.3 * hz / sr), 0.05 + 0.6 * force * force };
            }
            norm = 1.0; hush.reset(); if (outPk > 1.0e-4f) touch = (int) P;          // the finger lands on a string that still rings: one turn at half strength
        }
        bool runPluck (const SpiritBlock& b, float* outL, float* outR)
        {
            using phys::clampv; bool busy = b.excite != nullptr;
            const double buzz = clampv (b.dial[9] * 0.01f, 0.0f, 1.0f), inv = 1.0 / kBlock; const int n = two || str[1].env > 1.0e-6 ? 2 : 1;
            double hp = 1.0 - std::exp (-phys::kTau * std::min (noteHz * 7.0, sr * 0.3) / sr); const double envA = std::exp (-1.0 / (0.03 * sr)), tn = std::exp (-1.0 / (0.05 * sr));
            const double exG = 0.8 * std::sqrt (std::max (1.0e-6, 1.0 - str[0].tG * str[0].tG)); double e2 = 0.0;
            for (int i = 0; i < kBlock; ++i)
            {
                for (int k = 0; k < 3; ++k) cur[k] += (to[k] - cur[k]) * inv * 2.0;
                const double hz = b.pitchHz != nullptr ? clampv ((double) b.pitchHz[i], kLow, sr * 0.24) : 261.63;
                double P0 = sr / hz * (1.0 - tens * lvl2()); tens *= tn;
                if (b.fm != nullptr) P0 *= 1.0 - 0.3 * clampv (b.fm[i], -2.0f, 2.0f);
                double in[2] = {};
                for (auto& p : pulse) if (p.on)
                {
                    busy = true; if (p.at > 0) { --p.at; continue; }
                    double x = p.pos < p.len ? p.gain * (1.0 - std::cos (phys::kTau * (p.pos + 0.5) / p.len)) : 0.0;
                    if (p.noise > 0.0 && p.pos < p.nlen) { const double t = p.pos / p.nlen; x += nz() * p.noise * std::sin (phys::kPi * std::sqrt (t)) * (1.0 - t); }
                    p.lp += p.a * (x - p.lp); p.low += p.al * (p.lp - p.low); in[p.s] += p.low + p.top * (p.lp - p.low); p.pos += 1.0;          // a pulled string: each partial softer than the one below
                    if (p.pos >= p.len && p.pos >= p.nlen && std::abs (p.low) < 1.0e-7) p.on = false;
                }
                if (b.excite != nullptr) { const double x = clampv (b.excite[i], -4.0f, 4.0f) * exG * agc; in[0] += x; if (two) in[1] += x; }
                if (touch > 0) --touch;
                touchG += 0.05 * ((touch > 0 ? 0.5 : 1.0) - touchG);
                double pL = 0.0, pR = 0.0;
                // the pluck again, turned over, after its trip to the bridge and back; one memory serves both strings
                pluckMem.write (in[0] + in[1]); const double echo = pluckMem.near (1.0 + clampv (placeNow, 0.015, 0.5) * std::min (P0, pluckMem.m * 0.9));
                for (int s = 0; s < n; ++s)
                {
                    Str& t = str[s]; t.a1 += (t.tA1 - t.a1) * inv * 2; t.g += (t.tG - t.g) * inv * 2; t.c += (t.tC - t.c) * inv * 2; t.filt += (t.tFilt - t.filt) * inv * 2;
                    const double P = P0 * (two ? (s ? detUp : detDn) : 1.0), d = clampv (P - t.filt, 3.0, (double) t.a.m - 8.0); t.per = P;
                    double x = t.a.read (d);
                    for (int k = 0; k < t.M; ++k) { const double y = t.c * x + t.ap[k]; t.ap[k] = x - t.c * y; x = y; }
                    t.lp = x + t.a1 * (t.lp - x); x = t.lp * t.g * touchG;
                    const double ax = std::abs (x); t.env = ax > t.env ? ax : t.env * envA;
                    if (buzz > 0.0 && t.env > 1.0e-6)                      // the string beats on the bridge once a turn: only the sharp part of the knock goes back in
                    {
                        const double th = t.env * (0.75 - 0.5 * buzz), over1 = x > th ? x - th : 0.0;
                        t.h1 += hp * (over1 - t.h1); const double y = over1 - t.h1; t.h2 += hp * (y - t.h2); x = t.keep (x, x - (y - t.h2) * buzz * 0.8, envA);
                    }
                    x += in[s] - (n == 2 && two ? 0.5 : s == 0 ? 1.0 : 0.0) * echo;
                    x = x > 6.0 ? 6.0 : x < -6.0 ? -6.0 : x; if (! (std::abs (x) > 1.0e-14)) x = 0.0;
                    t.a.write (x);
                    const double far = std::min (P, t.a.m - 4.0);
                    const double y1 = t.a.near (1.0 + cur[1] * far * 0.5) - t.a.near (1.0 + far * (1.0 - cur[1] * 0.5) - 1.0), y2 = t.a.near (1.0 + cur[2] * far * 0.5) - t.a.near (far * (1.0 - cur[2] * 0.5));
                    const double wl = two ? (s ? 0.75 : 1.25) : 1.0; pL += y1 * wl; pR += y2 * (2.0 - wl);
                }
                outL[i] = (float) pL; outR[i] = (float) pR; e2 += pL * pL;
            }
            for (int s = 0; s < 2; ++s) { for (auto& x : str[s].ap) if (std::abs (x) < 1.0e-15) x = 0.0; if (std::abs (str[s].lp) < 1e-15) str[s].lp = 0; if (std::abs (str[s].h1) < 1e-15) str[s].h1 = 0; if (std::abs (str[s].h2) < 1e-15) str[s].h2 = 0; if (str[s].env < 1e-15) str[s].env = 0; }
            detDn = std::exp2 (0.5 * apart / 1200.0); detUp = 1.0 / detDn;
            lvl += (e2 / kBlock - lvl) * 0.12; agc = 1.0 / (1.0 + 30.0 * lvl);
            return busy;
        }
        double lvl2() const { return 1.0; }

        // ---- bowed
        void bow (const SpiritBlock& b, double v)
        {
            const int stroke = phys::clampv ((int) (b.opt[4] + 0.5f), 0, 2);
            if (stroke == 2) turn = -turn; else turn = stroke == 1 ? -1 : 1;
            bowT = turn; bowUp = stroke == 1; if (! bowUp) bowV = 0.7 * turn; bowF = std::max (bowF, bowUp ? 0.1 : 0.5);       // it bites, or it creeps in
            bowVel = v; bowAge = 0; norm = 1; hush.reset();
        }
        bool runBow (const SpiritBlock& b, float* outL, float* outR)
        {
            using phys::clampv; const double inv = 2.0 / (kBlock * over), R = rate;
            const double force = clampv (b.dial[1] * 0.01f, 0.0f, 1.0f), speed = clampv (b.dial[2], 1.0f, 100.0f), rosin = std::pow (clampv (b.dial[3] * 0.01f, 0.0f, 1.0f), 2.5f), buzz = clampv (b.dial[9] * 0.01f, 0.0f, 1.0f);
            const bool on = ! released && ! choked && bowT != 0.0;
            // a faster bow needs more force to hold the string
            const double grip = 0.70 * std::pow (22.0, force) * clampv (std::pow (200.0 / noteHz, 0.2), 0.9, 1.6) * clampv (std::pow (speed / 20.0, -0.3), 0.6, 1.6) * (0.8 + 0.3 * bowVel) * clampv (std::pow (0.12 / std::max (0.02, cur[0]), 1.2), 0.6, 5.0);
            const double onA = 1.0 - std::exp (-1.0 / ((bowUp ? 0.09 : 0.03) * (1.25 - 0.5 * bowVel) * R)), offA = 1.0 - std::exp (-1.0 / (0.018 * R));
            const double rough = (0.03 + 0.5 * rosin * rosin + 0.12 * rosin), steep = 2.5 + 3.0 * std::min (1.0, 0.35 + rosin);
            const double loud = 0.037 * (noteHz < 60.0 ? std::pow (60.0 / std::max (30.0, noteHz), 0.12) : 1.0) * std::pow (10.0, 0.055 * std::max (0.0, std::abs (std::log2 (noteHz / 185.0)) - 1.0)) * std::pow (speed / 20.0, 0.35) * std::pow (std::max (0.02, bowVel), 1.1) * (two ? 0.72 : 1.0) * (0.85 + 0.3 * force);
            if (std::abs (noteHz - evenHz) > 0.001 * noteHz || std::abs (to[1] - evenP) > 0.002 || std::abs (bodyTo - evenMix) > 0.002 || size != evenSize)
            {
                const bool fresh = evenHz <= 0; evenHz = noteHz; evenP = to[1]; evenMix = bodyTo; evenSize = size;
                evenTo = std::pow (0.9 / std::max (0.05, bodyLift (noteHz, to[1], bodyTo)), 0.85); if (fresh) even = evenTo;
            }
            const double evenStep = (evenTo - even) / kBlock;
            double placeAt = -1.0, place = 1.0;             // how loud this place of the bow is, worked out again only when it moves
            const double nl = 1.0 - std::exp (-phys::kTau * 5000.0 / R), exG = 0.5; const int n = two ? 2 : 1; double hp = 1.0 - std::exp (-phys::kTau * std::min (noteHz * 7.0, R * 0.3) / R);
            const double pull = 1.0027 * ear.ratio(); fmTop *= 0.98; float heard[kBlock]; double e2 = 0.0; bool busy = on || bowF > 1.0e-4 || b.excite != nullptr;
            for (int i = 0; i < kBlock; ++i)
            {
                const double hz = b.pitchHz != nullptr ? clampv ((double) b.pitchHz[i], kLow, R * 0.24) : 261.63;
                double P0 = R / hz * pull; if (b.fm != nullptr) fmTop = std::max (fmTop, (double) std::abs (b.fm[i])), P0 /= 1.0 + 0.05 * clampv (b.fm[i], -2.0f, 2.0f);
                const double ex = b.excite != nullptr ? clampv (b.excite[i], -4.0f, 4.0f) * exG * agc : 0.0;
                double hL[2] = {}, hR[2] = {}; even += evenStep;
                for (int o = 0; o < over; ++o)
                {
                    for (int k = 0; k < 3; ++k) cur[k] += (to[k] - cur[k]) * inv;
                    bowV += ((on ? bowT : bowV > 0 ? 0.3 : -0.3) - bowV) * (on ? onA * 2.0 : offA * 0.3); bowF += ((on ? 1.0 : 0.0) - bowF) * (on ? onA : offA); if (bowF < 1.0e-6) bowF = 0;
                    bowPhase += bowV * speed * 0.01 / (0.65 * R);                         // the bow's travel, in lengths of 65 cm
                    nzS += nl * (nz() - nzS);
                    double pL = 0.0, pR = 0.0;
                    for (int s = 0; s < n; ++s)
                    {
                        Str& t = str[s]; t.a1 += (t.tA1 - t.a1) * inv; t.g += (t.tG - t.g) * inv; t.c += (t.tC - t.c) * inv; t.filt += (t.tFilt - t.filt) * inv;
                        const double P = P0 * (two ? (s ? detUp : detDn) : 1.0); t.per = P;
                        const double be = clampv (cur[0] * (s ? 1.06 : 1.0), 3.2 / P, 0.5), d1 = std::min (be * P, t.b.m - 8.0), d2 = clampv (P - d1 - t.filt, 3.0, t.a.m - 8.0);
                        double x = t.a.read (d2);
                        for (int k = 0; k < t.M; ++k) { const double y = t.c * x + t.ap[k]; t.ap[k] = x - t.c * y; x = y; }
                        t.lp = x + t.a1 * (t.lp - x); const double vn = -t.lp * t.g, vb = -t.b.read (std::max (3.0, d1));
                        // what the string would do by itself, and how far the bow is ahead of it
                        const double vh = vn + vb, dv = bowV * (1.0 + 0.0 * s) - vh, z = std::abs (dv) / grip;
                        double hold = z < 0.25 ? 1.0 : std::pow (z + 0.75, -steep);                       // the friction curve: it grips, then slides
                        hold *= bowF; const double slide = 1.0 - hold;
                        const double add = dv * hold * (1.0 + rough * slide * nzS * 3.0) + rough * 0.12 * nzS * bowF * slide * std::abs (bowV) + ex;
                        double oa = vb + add, ob = vn + add;
                        if (buzz > 0.0)
                        {
                            const double ax = std::abs (ob); t.env = ax > t.env ? ax : t.env * 0.9995; const double th = t.env * (0.75 - 0.5 * buzz), q = ob > th ? ob - th : 0.0;
                            t.h1 += hp * (q - t.h1); const double y = q - t.h1; t.h2 += hp * (y - t.h2); ob = t.keep (ob, ob - (y - t.h2) * buzz * 0.8, 0.9995);
                        }
                        oa = clampv (oa, -14.0, 14.0); ob = clampv (ob, -14.0, 14.0); if (std::abs (oa) < 1.0e-14) oa = 0; if (std::abs (ob) < 1.0e-14) ob = 0;
                        t.a.write (oa); t.b.write (ob);
                        const double y1 = tap (t, cur[1], be, d1, P), y2 = tap (t, cur[2], be, d1, P), wl = two ? (s ? 0.75 : 1.25) : 1.0;
                        pL += y1 * wl; pR += y2 * (2.0 - wl);
                    }
                    if (std::abs (cur[0] - placeAt) > 1.0e-9) { placeAt = cur[0]; place = std::pow (std::max (0.02, placeAt) / 0.12, 0.8); }
                    const double lv = loud * even * place; hL[o] = pL * lv; hR[o] = pR * lv;
                }
                outL[i] = over == 2 ? halfL.run (hL[0], hL[1]) : (float) hL[0]; outR[i] = over == 2 ? halfR.run (hR[0], hR[1]) : (float) hR[0];
                e2 += (double) outL[i] * outL[i]; heard[i] = outL[i];
            }
            ear.block (heard, kBlock, sr, (b.pitchHz != nullptr ? (double) b.pitchHz[kBlock / 2] : 261.63) * phys::bendOf (b.fm, 0.05), on && bowAge * noteHz > 15.0, 60.0 + 80.0 * std::min (1.0, 2.0 * fmTop));          // (the bite is sharp by itself: wait until it has passed)
            bowAge += kBlock / sr;
            for (int s = 0; s < 2; ++s) { for (auto& x : str[s].ap) if (std::abs (x) < 1.0e-15) x = 0.0; if (std::abs (str[s].lp) < 1e-15) str[s].lp = 0; if (std::abs (str[s].h1) < 1e-15) str[s].h1 = 0; if (std::abs (str[s].h2) < 1e-15) str[s].h2 = 0; }
            detDn = std::exp2 (0.5 * apart / 1200.0); detUp = 1.0 / detDn;
            lvl += (e2 / kBlock - lvl) * 0.12; agc = 1.0 / (1.0 + 30.0 * lvl);
            return busy;
        }
        // the string's speed at a place, from the two waves that pass it; both lines agree at the bow, a short fade hides the seam
        static double tap (const Str& t, double x, double be, double d1, double P)
        {
            const double s = phys::clampv ((x - be) * 50.0 + 0.5, 0.0, 1.0); double y = 0.0;
            if (s < 1.0) { const double q = std::min (x, be) * P; y += (1.0 - s) * (t.b.near (1.0 + (d1 - q) * 0.5) - t.b.near (1.0 + (d1 + q) * 0.5)); }
            if (s > 0.0) { const double q = std::max (x - be, 0.0) * P, m = t.a.m - 4.0; y += s * (t.a.near (1.0 + std::min (m, q * 0.5)) - t.a.near (1.0 + phys::clampv (P - d1 - q * 0.5, 0.0, m))); }
            return y;
        }

        // ---- the body, the strings beside, the way out
        void colour (const float* xL, const float* xR, float* oL, float* oR)
        {
            // the body's modes, four at a time
            using spec::V4; struct Q { V4 a1, a2, g, l, r, s1, s2; } bq[3]; const bool boxed = bodyMix > 1.0e-4 || bodyTo > 1.0e-4;
            if (boxed) for (int h = 0; h < 3; ++h)
            {
                float t[7][4] = {}; for (int q = 0; q < 4 && 4 * h + q < kBody; ++q) { const int k = 4 * h + q; const auto& e = body[k]; const double z = e.k * kGain[box][k]; t[0][q] = (float) e.a1; t[1][q] = (float) e.a2; t[2][q] = (float) e.g; t[3][q] = (float) (z * (k & 1 ? 1.15 : 0.85)); t[4][q] = (float) (z * (k & 1 ? 0.85 : 1.15)); t[5][q] = (float) e.s1; t[6][q] = (float) e.s2; }
                bq[h] = { V4::at (t[0]), V4::at (t[1]), V4::at (t[2]), V4::at (t[3]), V4::at (t[4]), V4::at (t[5]), V4::at (t[6]) };
            }
            const double dc = std::exp (-phys::kTau * 12.0 / sr), inv = 1.0 / kBlock, db = (bodyTo - bodyMix) * inv, ds = (symTo - symAmt) * inv;
            double dl[kSym]; for (int k = 0; k < kSym; ++k) dl[k] = (sym[k].to - sym[k].len) * inv;
            for (int i = 0; i < kBlock; ++i)
            {
                double l = xL[i], r = xR[i]; bodyMix += db; symAmt += ds;
                if (symAmt > 1.0e-4)
                {
                    const double in = 0.5 * (l + r); double a = 0, c = 0;
                    for (int k = 0; k < kSym; ++k)
                    {
                        Sym& s = sym[k]; s.len += dl[k]; const double x = s.d.near (s.len); s.lp += 0.6 * (x - s.lp);          // 0.6: 0.67 samples of delay
                        double y = in * s.in + s.lp * s.g; if (std::abs (y) < 1.0e-14) y = 0; s.d.write (phys::clampv (y, -4.0, 4.0)); (k & 1 ? a : c) += y; (k & 1 ? c : a) += 0.35 * y;
                    }
                    l += a * symAmt * 0.8; r += c * symAmt * 0.8;
                }
                double y = l - dxL + dc * dcL; dxL = l; dcL = y; l = y; y = r - dxR + dc * dcR; dxR = r; dcR = y; r = y;
                const double m = 0.5 * (l + r); double bl = 0.2 * l, br = 0.2 * r;
                if (boxed)
                {
                    const V4 x = V4::all ((float) m); V4 zl = V4::all (0), zr = zl;
                    for (auto& q : bq) { const V4 v1 = q.a1 * q.s1 + q.a2 * (x - q.s2), v2 = q.s2 + q.g * v1; q.s1 = v1 + v1 - q.s1; q.s2 = v2 + v2 - q.s2; zl = zl + v1 * q.l; zr = zr + v1 * q.r; }
                    bl += spec::sum4 (zl); br += spec::sum4 (zr);
                }
                const double dry = 1.0 - 0.9 * bodyMix;
                oL[i] = phys::softOut ((float) (l * dry + bl * bodyMix)); oR[i] = phys::softOut ((float) (r * dry + br * bodyMix));
            }
            if (boxed) for (int h = 0; h < 3; ++h) { float a[4], c[4]; bq[h].s1.to (a); bq[h].s2.to (c); for (int q = 0; q < 4 && 4 * h + q < kBody; ++q) { body[4 * h + q].s1 = a[q]; body[4 * h + q].s2 = c[q]; } }
            for (auto& q : body) { if (std::abs (q.s1) < 1e-15) q.s1 = 0; if (std::abs (q.s2) < 1e-15) q.s2 = 0; }
            for (double* x : { &dcL, &dcR }) if (std::abs (*x) < 1e-15) *x = 0;
            for (auto& s : sym) if (std::abs (s.lp) < 1e-15) s.lp = 0;
        }

        double sr = 48000.0, rate = 48000.0; int over = 1;
        std::vector<float> mem; Str str[2]; phys::Line pluckMem;
        struct SymX : Sym { double to = 0; } sym[kSym];
        Svf body[kBody], bodyT[kBody]; phys::Half halfL, halfR; Pulse pulse[8];
        fgd::Rng rng; fgd::Noise nz; phys::Hush hush; phys::Ease ease; phys::Ear ear; float bandE[kBands] {};
        int mode = -1, mat = -1, box = 0; double turn = 1; bool ownHit = true, first = true, released = false, choked = false, pending = false, two = false, wasTwo = false, bowUp = false;
        int touch = 0; double touchG = 1, apart = 0, detUp = 1, detDn = 1, vel = 1, noteHz = 261.63, size = -99, xg = 1, tens = 0, exLv = 0, agc = 1, placeNow = 0.18, even = 1, evenTo = 1, evenHz = 0, evenP = 0, evenMix = 0, evenSize = -99, norm = 0, lvl = 0;
        double fmTop = 0, bowV = 0, bowT = 0, bowF = 0, bowVel = 1, bowPhase = 0, bowAge = 0, nzS = 0, bodyMix = 0.6, bodyTo = 0.6, symAmt = 0, symTo = 0, dcL = 0, dcR = 0, dxL = 0, dxR = 0;
        double cur[3] = { 0.18, 0.25, 0.18 }, to[3] = { 0.18, 0.25, 0.18 }, viewGain = 1.0; float outPk = 0;
    };
}
