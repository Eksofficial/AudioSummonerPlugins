#pragma once

// Cabal, Iron: struck bodies as a bank of 8 to 64 modes (a bar, a plate, a drum, a bell), hit by a mallet, a stick, a
// hammer or a hand. The place of the hit and of the two microphones act through the mode shapes. Plain C++, no JUCE.
//
// Each mode is a rotation (U, V) of its velocity: a force F adds shape(hit) * F to U, the microphones hear shape(mic) * U. Turning
// the pair instead of storing a displacement keeps the level steady while the pitch moves.
// cnc::phys holds small helpers that Strings and Breath use too.

#include "CabalSpirit.h"
#include "ForgedCore.h"
#include "CabalSimd.h"
#include <algorithm>
#include <cmath>
#include <cstring>

#include "CabalParams.h"

namespace cnc
{
    namespace phys
    {
        constexpr double kPi = 3.14159265358979323846, kTau = 2.0 * kPi;
        template <class T> inline T clampv (T x, T a, T b) { return x > a ? (x < b ? x : b) : a; }       // NaN becomes a
        inline double semis (double st) { return std::exp2 (st / 12.0); }
        // tanh for the loops: true to 1e-9 up to 3 and to 7e-6 where it is flat, for a fifth of the time
        inline double bend (double x)
        {
            const double m = std::abs (x) < 6.6 ? x : x > 0 ? 6.6 : -6.6, q = m * m, y = m * (34459425.0 + q * (4729725.0 + q * (135135.0 + q * (990.0 + q)))) / (34459425.0 + q * (16216200.0 + q * (945945.0 + q * (13860.0 + q * 45.0))));
            return y > 1 ? 1 : y < -1 ? -1 : y;
        }
        inline double fine (double x, double alt = 0.0) { return std::isfinite (x) ? x : alt; }
        // straight up to 0.7, then bends; never over 1.5 (+3.5 dBFS)
        inline float softOut (float x)
        {
            const float a = x < 0 ? -x : x;
            if (a <= 0.7f) return x;
            if (! (a < 1.0e6f)) return x > 0 ? 1.5f : x < 0 ? -1.5f : 0.0f;
            const float d = (a - 0.7f) / 0.8f, y = 0.7f + 0.8f * d / (1.0f + d);
            return x < 0 ? -y : y;
        }
        inline double hash01 (std::uint32_t k) { k = (k ^ (k >> 16)) * 0x45d9f3bu; k = (k ^ (k >> 16)) * 0x45d9f3bu; k ^= k >> 16; return (double) k / 4294967296.0; }
        // sin and cos for 0..pi, good to 1e-9: cheap enough for 64 modes in every block
        inline void sincosPi (double x, double& s, double& c)
        {
            const double y = x - kPi * 0.5, z = y * y;          // sin x = cos y, cos x = -sin y
            s = 1.0 + z * (-0.5 + z * (4.16666666666666e-2 + z * (-1.38888888888873e-3 + z * (2.48015872888517e-5 + z * (-2.75573141792967e-7 + z * (2.08756008419747e-9 + z * -1.13585365213877e-11))))));
            c = -(y * (1.0 + z * (-1.66666666666667e-1 + z * (8.33333333332248e-3 + z * (-1.98412698298579e-4 + z * (2.75573137070700e-6 + z * (-2.50507602534068e-8 + z * 1.58969099521155e-10)))))));
        }
        inline double scaleDb (double amp, double range = 72.0)  // 0 dBFS = 1, -range dB = 0
        {
            return amp <= 1.0e-9 ? 0.0 : clampv (1.0 + 20.0 * std::log10 (amp) / range, 0.0, 1.0);
        }
        inline double sq (double x) { return x * x; }
        // the dials of a block, let through as they are unless one jumps: the whole range takes at least 30 ms (a preset or an automation step
        // must not click). Dials of a unit that spans decades move by ratio.
        struct Ease
        {
            float v[kDials] = {}; bool snap = true;
            void reset() { snap = true; }
            void run (float* dial, int engine, int mode, unsigned which, double sr)
            {
                const double part = kBlock / (0.03 * sr);
                for (int d = 0; d < kDials; ++d)
                {
                    const DialInfo& o = dialInfo (engine, d, mode); const float to = clampv (dial[d], o.lo, o.hi);
                    if (snap || ! (which >> d & 1u) || ! std::isfinite (v[d])) v[d] = to;
                    else if (v[d] != to)
                    {
                        if (o.lo > 0.0f && o.hi > 15.0f * o.lo) { const float k = (float) std::exp (std::log ((double) o.hi / o.lo) * part); v[d] = clampv (to, v[d] / k, v[d] * k); }
                        else { const float k = (float) ((o.hi - o.lo) * part); v[d] = clampv (to, v[d] - k, v[d] + k); }
                    }
                    dial[d] = v[d];
                }
                snap = false;
            }
        };
        struct Hush                                              // silent(): under -90 dB for 50 ms
        {
            int quiet = 0, need = 2400;
            void prepare (double sr) { need = (int) (sr * 0.05); }
            void reset() { quiet = 0; }
            void block (float peak, bool busy, int n) { quiet = (busy || ! (peak < 3.1e-5f)) ? 0 : std::min (quiet + n, need); }
            bool silent() const { return quiet >= need; }
        };
    }

    namespace phys
    {
        // two samples in, one out: a 47-tap half-band low pass, flat to 0.42 of the output rate, 75 dB down where it folds
        struct Half
        {
            static constexpr int K = 12, N = 64;         // K side taps each way at the odd places; the middle tap is 0.5
            // `a` samples reach only the middle tap, `b` samples only the side taps: two histories, the second one kept twice so that it reads in one piece
            float t[2 * K] {}, za[K] {}, zb[4 * K] {}; int w = 0, wa = 0;
            Half() { double h[K], s = 0; auto I0 = [] (double x) { double t = 1, a = 1; for (int i = 1; i < 30; ++i) { t *= (x / (2.0 * i)) * (x / (2.0 * i)); a += t; } return a; };
                     for (int k = 0; k < K; ++k) { const double n = 2 * k + 1, q = n / 24.0; h[k] = std::sin (kPi * n * 0.5) / (kPi * n) * I0 (7.2 * std::sqrt (std::max (0.0, 1.0 - q * q))) / I0 (7.2); s += 2 * h[k]; }
                     for (int k = 0; k < K; ++k) t[K - 1 - k] = t[K + k] = (float) (h[k] * 0.5 / s); }
            void clear() { std::fill_n (za, K, 0.0f); std::fill_n (zb, 4 * K, 0.0f); w = wa = 0; }
            float run (double a, double b)
            {
                using spec::V4; za[wa] = (float) a; if (++wa == K) wa = 0; zb[w] = zb[w + 2 * K] = (float) b; if (++w == 2 * K) w = 0;
                const float* z = zb + w; V4 y = V4::at (z) * V4::at (t); for (int k = 4; k < 2 * K; k += 4) y = y + V4::at (z + k) * V4::at (t + k);
                return 0.5f * za[wa] + spec::sum4 (y);          // za[wa]: eleven back, the oldest
            }
        };
        // a delay line cut from memory made in prepare; delay 1 = the sample written last
        struct Line
        {
            float* b = nullptr; int m = 0, w = 0;
            void set (float* p, int size) { b = p; m = size - 1; w = 0; }          // size: a power of two
            void clear() { std::fill_n (b, (size_t) m + 1, 0.0f); w = 0; }
            void write (double x) { b[w] = (float) x; w = (w + 1) & m; }
            double near (double d) const { const int i = (int) d; const double f = d - i, a = b[(w - i) & m]; return a + (b[(w - i - 1) & m] - a) * f; }
            // six-point Lagrange: d from 3 up. Its loss at the top of the range is small enough for a string that rings for 30 s
            double read (double d)
            {
                if (d != at) weigh (d);
                const int p = w - whole;
                if (p >= 3 && p + 2 <= m) { const float* x = b + p; return x[2] * c[0] + x[1] * c[1] + x[0] * c[2] + x[-1] * c[3] + x[-2] * c[4] + x[-3] * c[5]; }
                return b[(p + 2) & m] * c[0] + b[(p + 1) & m] * c[1] + b[p & m] * c[2] + b[(p - 1) & m] * c[3] + b[(p - 2) & m] * c[4] + b[(p - 3) & m] * c[5];
            }
            void weigh (double d)           // a steady note reads at the same delay every time
            {
                at = d; whole = (int) d; const double f = d - whole, a = f + 2, k = f + 1, e = f - 1, g = f - 2, h = f - 3, ak = a * k, gh = g * h, fe = f * e;
                c[0] = -k * fe * gh / 120.0; c[1] = a * fe * gh / 24.0; c[2] = -ak * e * gh / 12.0; c[3] = ak * f * gh / 12.0; c[4] = -ak * fe * h / 24.0; c[5] = ak * fe * g / 120.0;
            }
            double at = -1, c[6] {}; int whole = 0;
        };
        // phase delay in samples at w rad per sample: a low pass y += (1 - a)(x - y), and an all-pass (a + 1/z) / (1 + a/z)
        inline double poleDelay (double a, double w) { return std::atan2 (a * std::sin (w), 1.0 - a * std::cos (w)) / w; }
        inline double passDelay (double a, double w) { return 2.0 * std::atan ((1.0 - a) / (1.0 + a) * std::tan (std::min (0.5 * w, 1.55))) / w; }
        inline double poleGain (double a, double w) { return (1.0 - a) / std::sqrt (std::max (1.0e-12, 1.0 - 2.0 * a * std::cos (w) + a * a)); }
        // what a tied FM does to the pitch of a loop on average over a block: the ear wants the note where the tie puts it, and so takes nothing back
        inline double bendOf (const float* fm, double depth)
        {
            if (fm == nullptr) return 1.0;
            double s = 0.0; for (int i = 0; i < kBlock; ++i) s += clampv (fm[i], -2.0f, 2.0f);
            return 1.0 + depth * s / kBlock;
        }
        // A player's ear: listens to a self-sounding loop, turns it against the pitch it should have and bends the loop until the turning
        // stops. Reeds, lips, jets and bows all pull a little; this takes out what the sums in advance leave over.
        struct Ear
        {
            double c = 1, s = 0, r1 = 0, i1 = 0, r2 = 0, i2 = 0, pr = 0, pi = 0, cents = 0, lev = 0;
            void reset() { *this = {}; }
            // x: n samples at rate fs, f the pitch wanted; listen false holds the correction. ratio(): multiply the loop's length by it
            void block (const float* x, int n, double fs, double f, bool listen, double limit)
            {
                const double w = kTau * f / fs, dc = std::cos (w), ds = std::sin (w), fc = std::min (8.0 + 0.03 * f, f * 0.11), a = 1.0 - std::exp (-kTau * fc / fs);
                for (int k = 0; k < n; ++k)
                {
                    r1 += a * (x[k] * c - r1); i1 += a * (-x[k] * s - i1); r2 += a * (r1 - r2); i2 += a * (i1 - i2);
                    lev += a * (x[k] * x[k] - lev); const double t = c * dc - s * ds; s = s * dc + c * ds; c = t;
                }
                const double g = 1.5 - 0.5 * (c * c + s * s); c *= g; s *= g;
                const double re = r2 * pr + i2 * pi, im = i2 * pr - r2 * pi, m = r2 * r2 + i2 * i2; pr = r2; pi = i2;
                if (lev < 1.0e-18) { r1 = i1 = r2 = i2 = lev = 0.0; }
                if (! listen || m < 1.0e-9 || m < 0.004 * lev) return;                 // too soft, or the note is not in it
                const double e = 1731.2 * std::atan2 (im, re) / w / n, dt = n / fs;    // cents sharp
                cents = clampv (cents + clampv (e, -150.0, 150.0) * dt * std::min (fc, 25.0) / 1.1, -limit, limit);
            }
            double ratio() const { return std::exp (cents * 5.7762265e-4); }
        };
        inline int pow2 (double n) { int s = 16; while (s < n) s <<= 1; return s; }
    }

    constexpr int kIronMaterials = 8;
    inline const char* const kIronMaterial[kIronMaterials] = { "Steel", "Bronze", "Armour", "Wood", "Stone", "Glass", "Bone", "Skin" };

    struct SpiritIron final : Spirit
    {
        static constexpr int N = 64, kTaps = 10, kGrid = 128;

        // where a dial's Place stands on the plate seen from above, 0..1 both ways (the display draws the hit and the microphones here)
        static void platePoint (double place, bool mic, double& x, double& y)
        {
            place = phys::clampv (place, 0.0, 1.0);
            x = 0.05 + 0.9 * place; y = mic ? 0.64 - 0.09 * place : 0.36 + 0.07 * place;
        }

        void prepare (double rate, int) override
        {
            sr = phys::clampv (rate, 8000.0, 768000.0); shapes(); hush.prepare (sr); nz.setRate (sr);
            start ({}, nullptr, 1);
        }
        void start (const NoteInfo& n, const LayerData*, std::uint32_t seed) override
        { ease.reset();
            std::fill_n (U, N, 0.0f); std::fill_n (V, N, 0.0f); std::fill_n (fU, N, 0.0f); std::fill_n (fV, N, 0.0f); std::fill_n (pk, N, 0.0f);
            for (int k = 0; k < N; ++k) { cr[k] = ci[k] = wL[k] = wR[k] = dL[k] = dR[k] = phi[k] = psi[k] = psiD[k] = fcr[k] = fci[k] = 0.0f; ratio[k] = 1; sig[k] = 1; hz[k] = 0; lev[k] = 0; }
            for (auto& t : tap) t = {};
            rng.seed (seed * 2654435761u + 77u); nz.seed (seed * 1664525u + 991u);
            jit = rng.sym() * 0.008; bowVel = 0;
            body = -1; side = -1; num = 0; first = true; dirtyFilter = true; hush.reset();
            for (auto& x : last) x = -1.0e9f;
            released = choked = false; bowAt = 0; bowT = 0; scrapeLp = scrapeHp = 0; scrapeEnv = 0; scrapeWait = 0; extra = 0; handDamp = 0; glide = 0; fmS = 0; energy = 0; cAmt = 0; nzLp = dirLp = dirHp = 0; exGain = 0; exIn = 0; agc = 1; agcE = 0; outPk = 0;
            pendVel = phys::clampv (n.velocity, 0.0f, 1.0f); pending = n.ownHit && pendVel > 0.0f;
        }
        void release() override { released = true; }
        void choke() override { choked = true; for (auto& t : tap) if (t.at > 0) t.on = false; }
        unsigned accepts() const override { return acStrike | acExcite | acFM | acBody; }
        bool silent() const override { return hush.silent(); }

        void render (SpiritBlock& given) override
        {
            SpiritBlock b = given; ease.run (b.dial, eIron, 0, 0xfb8u, sr);          // not the ones only a strike reads
            control (b);
            // Excite: 0 struck (the beater), 1 bowed, 2 scraped. Bow and scrape keep going while the key is down; Hardness is the pressure, Noise the roughness.
            const int drive = phys::clampv ((int) (b.opt[5] + 0.5f), 0, 2);
            if (pending) { if (drive == 0) strike (b, 0, pendVel); else { bowVel = pendVel; hush.reset(); } pending = false; }
            if (b.strikeAt >= 0 && b.strikeVel > 0.0f) { choked = false; strike (b, std::min (b.strikeAt, kBlock - 1), phys::clampv (b.strikeVel, 0.0f, 1.0f)); }

            // the forces of this block
            float F[kBlock] = {}, D[kBlock] = {}; bool busy = false;
            for (auto& t : tap) if (t.on) { busy = true; run (t, F, D); }
            if (b.excite != nullptr)
                for (int i = 0; i < kBlock; ++i)
                {
                    const float e = phys::clampv (b.excite[i], -4.0f, 4.0f);
                    exIn += 0.004f * (std::abs (e) - exIn); F[i] += e * exGain * agc;
                }
            else exIn *= 0.8f;
            if (exIn > 1.0e-5f) busy = true;
            const bool down = drive > 0 && ! released && ! choked && bowVel > 0.0f;
            const double onA = 1.0 - std::exp (-kBlock / ((down ? 0.05 : 0.03) * sr));
            bowAt += ((down ? 1.0 : 0.0) - bowAt) * onA; if (bowAt < 1.0e-4) bowAt = 0;
            if (drive > 0 && bowAt > 0) busy = true;
            const bool bowing = drive == 1 && bowAt > 0;
            if (drive == 2 && bowAt > 0)          // a point dragged over a rough face: a hiss with ticks in it, fed in like a tie's Excite
            {
                const double rough = phys::clampv (b.dial[2] * 0.01f, 0.0f, 1.0f), hard = phys::clampv (b.dial[0] * 0.01f, 0.0f, 1.0f);
                const float lp = (float) (1.0 - std::exp (-phys::kTau * (700.0 * std::pow (12.0, hard)) / sr)), hp = (float) (1.0 - std::exp (-phys::kTau * 90.0 / sr));
                for (int i = 0; i < kBlock; ++i)
                {
                    if (--scrapeWait <= 0) { scrapeEnv = 0.4f + (float) rng.next() * 1.6f; scrapeWait = (int) (sr / (25.0 + 375.0 * rough * rough) * (0.4 + 1.2 * rng.next())); }
                    scrapeEnv *= 0.995f;
                    const float n = (float) nz(); scrapeLp += lp * (n - scrapeLp); scrapeHp += hp * (scrapeLp - scrapeHp);
                    F[i] += (scrapeLp - scrapeHp) * (0.35f + scrapeEnv) * (float) (bowAt * (0.35 + 0.65 * bowVel)) * exGain * agc * 0.9f;
                }
            }

            // the modes, eight at a time
            const int G = (num + 7) / 8;
            const bool couple = cAmt > 0.0f || cTo > 0.0f; const float dc = (cTo - cAmt) / kBlock;
            float peak = 0;
            using spec::V4; const V4 zero = V4::all (0); float outs[2][kBlock];
            auto ends = [&] (int i, V4 l0, V4 l1, V4 r0, V4 r1) { outs[0][i] = spec::sum4 (l0 + l1); outs[1][i] = spec::sum4 (r0 + r1); };
            // the bow: it takes the body's speed under it towards its own, sticking while it can and slipping when it cannot
            V4 g2v = zero; if (bowing) for (int o = 0; o < G * 8; o += 4) g2v = g2v + V4::at (phi + o) * V4::at (phi + o);
            const float g2 = std::max (0.05f, spec::sum4 (g2v));
            const float press = phys::clampv (b.dial[0] * 0.01f, 0.0f, 1.0f), grit = phys::clampv (b.dial[2] * 0.01f, 0.0f, 1.0f);
            const float speed = 0.09f + 0.16f * bowVel;
            const float hold = (float) phys::clampv (phys::kTau * (num > 0 ? hz[0] : 261.63) / sr, 0.006, 0.08) * (0.05f + 0.2f * press) * g2 * (float) bowAt;
            if (couple || bowing)
                for (int i = 0; i < kBlock; ++i)
                {
                    float kickIn = F[i];
                    if (bowing)
                    {
                        V4 v = zero; for (int o = 0; o < G * 8; o += 4) v = v + V4::at (phi + o) * V4::at (U + o);
                        const float rel = speed - spec::sum4 (v), mag = std::abs (rel), K = hold * std::max (0.0f, 1.0f + (0.2f + 1.2f * grit) * (float) nz());
                        float dv = rel;                                                          // it sticks
                        if (mag > K * 0.95f) { const float v0 = 0.12f, B = v0 - mag + K * 0.25f, C = v0 * (K * 0.95f - mag), x = 0.5f * (-B + std::sqrt (std::max (0.0f, B * B - 4 * C))); dv = std::copysign (mag - x, rel); }     // it slips
                        if (bowT < (int) (0.004 * sr)) { dv += 0.002f; ++bowT; }                              // the catch that starts it
                        kickIn += dv / g2;
                    }
                    V4 s0 = zero, s1 = zero; for (int o = 0; o < G * 8; o += 8) { s0 = s0 + V4::at (psiD + o) * V4::at (V + o); s1 = s1 + V4::at (psiD + o + 4) * V4::at (V + o + 4); }
                    const float s = spec::sum4 (s0 + s1), s2 = s * s; cAmt += dc;
                    const V4 kick = V4::all (-cAmt * s2 * (0.8f + s) / (1.0f + std::abs (s) + s2)), f = V4::all (kickIn), t = V4::all ((float) (i + 1));          // the force of a bent body on itself; it never pulls hard enough to buckle
                    V4 l[2] = { zero, zero }, r[2] = { zero, zero };
                    for (int o = 0; o < G * 8; o += 4)
                    {
                        const V4 v = V4::at (V + o), x = V4::at (U + o) + V4::at (phi + o) * f + V4::at (psi + o) * kick, c = V4::at (cr + o), q = V4::at (ci + o), nu = c * x - q * v; const int h = (o >> 2) & 1;
                        nu.to (U + o); (q * x + c * v).to (V + o); l[h] = l[h] + (V4::at (wL + o) + t * V4::at (dL + o)) * nu; r[h] = r[h] + (V4::at (wR + o) + t * V4::at (dR + o)) * nu;
                    }
                    ends (i, l[0], l[1], r[0], r[1]);
                }
            else
            {
                V4 l[kBlock], r[kBlock]; for (int i = 0; i < kBlock; ++i) l[i] = r[i] = zero;
                for (int o = 0; o < G * 8; o += 4)          // no mode hears another: each four go through the whole block
                {
                    V4 u = V4::at (U + o), v = V4::at (V + o), t = zero; const V4 c = V4::at (cr + o), q = V4::at (ci + o), p = V4::at (phi + o), l0 = V4::at (wL + o), l1 = V4::at (dL + o), r0 = V4::at (wR + o), r1 = V4::at (dR + o), one = V4::all (1);
                    for (int i = 0; i < kBlock; ++i) { t = t + one; const V4 x = u + p * V4::all (F[i]); u = c * x - q * v; v = q * x + c * v; l[i] = l[i] + (l0 + t * l1) * u; r[i] = r[i] + (r0 + t * r1) * u; }
                    u.to (U + o); v.to (V + o);
                }
                for (int i = 0; i < kBlock; ++i) ends (i, l[i], zero, r[i], zero);
            }
            for (int i = 0; i < kBlock; ++i) { b.outL[i] = phys::softOut (outs[0][i] + D[i]); b.outR[i] = phys::softOut (outs[1][i] + D[i]); peak = std::max (peak, std::max (std::abs (b.outL[i]), std::abs (b.outR[i]))); }
            cAmt = cTo;
            // levels, and tiny or broken state to zero
            double e = 0.0; bool bad = false;
            for (int k = 0; k < G * 8; ++k)
            {
                wL[k] += dL[k] * kBlock; wR[k] += dR[k] * kBlock;
                const float a = U[k] * U[k] + V[k] * V[k];
                if (! (a < 1.0e8f)) bad = true;
                if (a < 1.0e-16f) U[k] = V[k] = 0.0f;
                lev[k] = a; pk[k] = std::max (pk[k], a); const float w = 0.5f * (std::abs (wL[k]) + std::abs (wR[k])); e += (double) (w * w * a);
            }
            if (bad) { std::fill_n (U, N, 0.0f); std::fill_n (V, N, 0.0f); e = 0.0; }
            energy = e; outPk = std::max (peak, outPk * 0.9f);
            hush.block (peak, busy, kBlock);
        }

        // tie Vocode: the modes as a filter, with their ring held under 0.35 s so that words stay clear
        void bodyFilter (const float* in, float* out, int n) override
        {
            if (num == 0) { std::fill_n (out, n, 0.0f); return; }
            if (dirtyFilter)
            {
                double p = 0.0;
                for (int k = 0; k < num; ++k)
                {
                    const double r = std::exp (-std::max (sig[k], 6.9078 / 0.35) / sr), m = std::hypot ((double) cr[k], (double) ci[k]), q = m > 1.0e-6 ? r / m : 0.0;
                    fcr[k] = (float) (cr[k] * q); fci[k] = (float) (ci[k] * q);
                    fw[k] = (float) (0.35 + 0.65 * std::abs (phi[k]));
                    if (hz[k] <= 0.0) fw[k] = 0.0f;
                    p += fw[k] * fw[k] / std::max (1.0e-9, 1.0 - r * r);
                }
                for (int k = num; k < N; ++k) fw[k] = 0.0f;
                fGain = (float) (2.6 / std::sqrt (std::max (1.0e-9, p))); dirtyFilter = false;
            }
            for (int i = 0; i < n; ++i)
            {
                const float x = phys::clampv (in[i], -8.0f, 8.0f) * fGain; float y = 0.0f;
                for (int k = 0; k < num; ++k)
                {
                    const float u = fU[k] + x, nu = fcr[k] * u - fci[k] * fV[k]; fV[k] = fci[k] * u + fcr[k] * fV[k]; fU[k] = nu; y += (k & 1 ? -fw[k] : fw[k]) * nu;
                }
                out[i] = phys::softOut (y);
            }
            for (int k = 0; k < num; ++k) if (! (fU[k] * fU[k] + fV[k] * fV[k] > 1.0e-16f)) fU[k] = fV[k] = 0.0f;
        }
        void bands (float out[kBands]) const override
        {
            for (int i = 0; i < kBands; ++i) out[i] = 0.0f;
            for (int k = 0; k < num; ++k)
                if (hz[k] > 0.0)
                {
                    const int j = (int) std::floor (std::log (std::max (hz[k], 1.0) / 80.0) / std::log (150.0) * kBands);
                    const float w = 0.5f * (std::abs (wL[k]) + std::abs (wR[k]));
                    out[phys::clampv (j, 0, kBands - 1)] += w * w * lev[k];
                }
            for (int i = 0; i < kBands; ++i) out[i] = std::sqrt (out[i]);
        }
        // a: level of each mode (72 dB scaled 0..1); b: what is left of its 60 dB of decay since the last hit, 1..0; pt: Hz, level, t60 in seconds
        void view (SpiritView& v) const override
        {
            v.na = v.nb = v.np = num; v.pos = 0.0f; v.level = outPk;
            for (int k = 0; k < num; ++k)
            {
                const double w = 0.5 * (std::abs (wL[k]) + std::abs (wR[k])), l = std::sqrt ((double) lev[k]);
                v.a[(size_t) k] = hz[k] > 0.0 ? (float) phys::scaleDb (w * l) : 0.0f;
                v.b[(size_t) k] = pk[k] > 1.0e-18f && l > 1.0e-9 ? (float) phys::clampv (1.0 + 20.0 * std::log10 (l / std::sqrt ((double) pk[k])) / 60.0, 0.0, 1.0) : 0.0f;
                v.pt[(size_t) k] = { (float) hz[k], v.a[(size_t) k], (float) (6.9078 / std::max (1.0e-3, sig[k])), 0.0f };
            }
        }

    private:
        struct Mat { double decay, slope, power, thick, dull; };
        static const Mat& mat (int m)
        {   //                       decay  loss of the high modes  its power  shear (ratios close up)  contact softness
            static const Mat M[kIronMaterials] = { { 1.00, 0.16, 1.0, 0.0, 1.0 }, { 1.15, 0.09, 0.9, 0.0, 1.0 }, { 0.45, 0.30, 0.8, 0.0, 0.9 }, { 0.14, 0.50, 1.0, 0.02, 1.5 },
                                                   { 0.09, 0.35, 0.8, 0.05, 0.8 }, { 0.55, 0.10, 0.8, 0.0, 0.7 }, { 0.05, 0.60, 0.9, 0.03, 1.2 }, { 0.22, 0.80, 1.0, 0.0, 1.8 } };
            return M[phys::clampv (m, 0, kIronMaterials - 1)];
        }
        // the shapes that need special functions, worked out once and shared: rows over 0..1
        struct Shapes
        {
            double beta[40] {}, bar[40][kGrid + 1] {};                                                 // free bar: bending
            struct D { double j = 0; int m = 0; bool sine = false; } drum[N]; double dr[N][kGrid + 1] {};      // membrane: J_m (j r)
            struct B { double r = 1; int m = 2; int h = 1; bool sine = false; } bell[N];
            static double J (int m, double x) { double s = 0; const int K = 96; for (int i = 0; i < K; ++i) { const double t = phys::kPi * (i + 0.5) / K; s += std::cos (m * t - x * std::sin (t)); } return s / K; }
            Shapes()
            {
                for (int k = 0; k < 40; ++k)
                {
                    double be = (k + 1.5) * phys::kPi;
                    for (int i = 0; i < 20; ++i) be = (k + 1.5) * phys::kPi - (k % 2 ? 1.0 : -1.0) * std::asin (1.0 / std::cosh (be)) ;    // cos b cosh b = 1
                    beta[k] = be;
                    const double den = std::sinh (be) - std::sin (be), sg = (std::cosh (be) - std::cos (be)) / den, one = (-std::exp (-be) - std::sin (be) + std::cos (be)) / den;
                    for (int i = 0; i <= kGrid; ++i)
                    {
                        const double x = (double) i / kGrid;
                        bar[k][i] = 0.5 * (std::cos (be * x) - sg * std::sin (be * x) + 0.5 * one * std::exp (be * x) + 0.5 * (1.0 + sg) * std::exp (-be * x));
                    }
                }
                D c[160]; int n = 0;
                for (int m = 0; m <= 14; ++m)
                {
                    double x = std::max (0.5, m * 1.0), p = J (m, x);
                    while (x < 19.0 && n < 158)
                    {
                        const double y = x + 0.1, q = J (m, y);
                        if (p * q < 0.0)
                        {
                            double a = x, b = y, fa = p; for (int i = 0; i < 44; ++i) { const double h = 0.5 * (a + b), f = J (m, h); if (f * fa > 0.0) { a = h; fa = f; } else b = h; }
                            c[n++] = { 0.5 * (a + b), m, false }; if (m > 0) c[n++] = { 0.5 * (a + b), m, true };
                        }
                        x = y; p = q;
                    }
                }
                std::stable_sort (c, c + n, [] (const D& a, const D& b) { return a.j < b.j; });      // (once, off the audio thread: prepare)
                for (int k = 0; k < N; ++k)
                {
                    drum[k] = c[k]; double mx = 1.0e-9;
                    for (int i = 0; i <= kGrid; ++i) { dr[k][i] = J (c[k].m, c[k].j * i / kGrid); mx = std::max (mx, std::abs (dr[k][i])); }
                    for (int i = 0; i <= kGrid; ++i) dr[k][i] /= mx;
                }
                // a church bell: hum, prime, tierce, quint, nominal, then the rim's row and the rows above it
                static const double first[8][3] = { { 0.5, 2, 0 }, { 1.0, 2, 1 }, { 1.2, 3, 1 }, { 1.5, 3, 2 }, { 2.0, 4, 1 }, { 2.61, 4, 2 }, { 3.0, 5, 1 }, { 3.35, 5, 2 } };
                int w = 0; for (const auto& f : first) for (int s = 0; s < 2; ++s) bell[w++] = { f[0], (int) f[1], (int) f[2], s == 1 };
                for (int m = 6; w < N; ++m) for (int s = 0; s < 4 && w < N; ++s) bell[w++] = { (s < 2 ? 1.0 : 1.09) * (4.17 + (m - 6) * 1.29 + 0.012 * (m - 6) * (m - 6)), m, s < 2 ? 1 : 2, (s & 1) == 1 };
            }
        };
        static const Shapes& shapes() { static const Shapes s; return s; }
        static double at (const double* row, double x) { x = phys::clampv (x, 0.0, 1.0) * kGrid; const int i = std::min ((int) x, kGrid - 1); return row[i] + (row[i + 1] - row[i]) * (x - i); }

        // which modes this body has, lowest first
        void build (int bd, float sd)
        {
            body = bd; side = sd; const double s = 1.0 + 0.1 * phys::clampv ((double) sd, 0.0, 20.0); const Shapes& T = shapes();
            struct C { double r; int a, b, fam; double w; };
            C c[420]; int n = 0;
            if (bd == 1)
            {
                const double d = 1.0 / (s * s), r0 = 1.0 + d;
                for (int i = 1; i <= 20; ++i) for (int j = 1; j <= 20; ++j)
                    c[n++] = { (i * i + j * j * d) / r0 * (i + j == 2 ? 1.0 : 1.0 + 0.005 * (phys::hash01 ((std::uint32_t) (i * 37 + j * 101)) - 0.5)), i, j, 0, 1.0 };
            }
            else if (bd == 2)
                for (int k = 0; k < N; ++k) c[n++] = { std::pow (T.drum[k].j / T.drum[0].j, 0.95) * (T.drum[k].sine ? 1.0015 * (1.0 + 0.04 * (s - 1.0)) : 1.0), T.drum[k].m, k, T.drum[k].sine ? 1 : 0, 1.0 / (1.0 + 0.25 * T.drum[k].m) };
            else if (bd == 3)
                for (int k = 0; k < N; ++k) c[n++] = { T.bell[k].r * (T.bell[k].sine ? 1.0008 + 0.006 * (s - 1.0) : 1.0), T.bell[k].m, T.bell[k].h, T.bell[k].sine ? 1 : 0, k < 2 ? 0.6 : k < 6 ? 1.0 : 1.0 / (1.0 + 0.05 * k) };
            else
            {
                for (int k = 0; k < 40; ++k)
                {
                    const double r = T.beta[k] * T.beta[k] / (T.beta[0] * T.beta[0]);
                    c[n++] = { r, k, 0, 0, 1.0 };
                    c[n++] = { r * s * 1.0022, k, 0, 1, 0.22 };                                          // the other way across: the side ratio lifts it
                    c[n++] = { 2.37 * std::sqrt (s) * (k + 1) * (1.0 + 0.004 * phys::hash01 ((std::uint32_t) k + 9u)), k + 1, 0, 2, 0.16 };   // twisting
                }
            }
            std::sort (c, c + n, [] (const C& x, const C& y) { return x.r != y.r ? x.r < y.r : x.fam != y.fam ? x.fam < y.fam : x.a != y.a ? x.a < y.a : x.b < y.b; });
            for (int k = 0; k < N; ++k) { ratio0[k] = c[k].r; ma[k] = c[k].a; mb[k] = c[k].b; fam[k] = c[k].fam; mw[k] = c[k].w; order[k] = bd == 1 ? std::hypot ((double) c[k].a, (double) c[k].b) : bd == 2 ? T.drum[c[k].b].j / phys::kPi : c[k].a + 1.0; }
        }
        // shape of mode k where the hit or a microphone stands; ang turns the microphones round a drum or bell
        double shape (int k, double p, bool mic, double ang) const
        {
            const Shapes& T = shapes(); p = std::abs (p); if (p > 1.0) p = 2.0 - p;
            if (body == 1) return sx[mic ? 1 : 0][ma[k]] * sy[mic ? 1 : 0][mb[k]];
            if (body == 2)
            {
                const double th = ma[k] * ang; return at (T.dr[mb[k]], p * 0.97) * (fam[k] ? std::sin (th) : std::cos (th));
            }
            if (body == 3)
            {
                const double th = ma[k] * ang, h = mb[k] == 0 ? 1.0 - 0.8 * p : std::cos (mb[k] * p * 2.6) * (1.0 - 0.45 * p);
                return h * (fam[k] ? std::sin (th) : std::cos (th));
            }
            if (fam[k] == 2) return std::cos (ma[k] * phys::kPi * p);
            return at (T.bar[ma[k]], p);
        }
        void lines (int which, double p, double off)           // sines along the plate for one point
        {
            double x, y; p = std::abs (p); if (p > 1.0) p = 2.0 - p; platePoint (p, which == 1, x, y); y = phys::clampv (y + off, 0.04, 0.96);
            double c = 2.0 * std::cos (phys::kPi * x), a = 0.0, b = std::sin (phys::kPi * x); for (int m = 1; m <= 20; ++m) { sx[which][m] = b; const double t = c * b - a; a = b; b = t; }
            c = 2.0 * std::cos (phys::kPi * y); a = 0.0; b = std::sin (phys::kPi * y); for (int m = 1; m <= 20; ++m) { sy[which][m] = b; const double t = c * b - a; a = b; b = t; }
        }

        void control (const SpiritBlock& b)
        {
            using phys::clampv;
            const int bd = clampv ((int) (b.opt[0] + 0.5f), 0, 3); const float sd = b.opt[4]; mt = clampv ((int) (b.opt[1] + 0.5f), 0, kIronMaterials - 1);
            const int who = clampv ((int) (b.opt[2] + 0.5f), 0, 3);
            bool fresh = false;
            if (bd != body || sd != side) { build (bd, sd); fresh = true; }

            const double place = clampv (b.dial[6] * 0.01 + jit, 0.0, 1.0), mic = clampv (b.dial[7] * 0.01f, 0.0f, 1.0f), wide = clampv (b.dial[11] * 0.01f, 0.0f, 1.0f);
            const double modes = clampv (b.dial[5], 8.0f, 64.0f), stretch = clampv (b.dial[9] * 0.01f, -0.5f, 0.5f), damp = clampv (b.dial[4] * 0.01f, 0.0f, 1.0f), decay = clampv (b.dial[3], 0.02f, 30.0f);

            // pitch: middle of the block, FM kept slow, a drum's skin tightens while it moves far
            float fm = 0.0f; if (b.fm != nullptr) { for (int i = 0; i < kBlock; ++i) fm += clampv (b.fm[i], -4.0f, 4.0f); fm /= kBlock; }
            fmS += (fm - fmS) * (1.0 - std::exp (-phys::kTau * 12.0 * kBlock / sr));
            const double gl = body == 2 ? 0.05 * std::min (4.0, energy * 12.0) : 0.0; glide += (gl - glide) * (1.0 - std::exp (-kBlock / (0.006 * sr)));
            const double top = std::min (sr * 0.45, 19000.0);
            double f1 = (b.pitchHz != nullptr ? clampv ((double) b.pitchHz[kBlock / 2], 4.0, 20000.0) : 261.63) * phys::semis (clampv (b.dial[8], -24.0f, 24.0f) + 7.0 * clampv (fmS, -3.0, 3.0));
            f1 = clampv (f1 * (1.0 + glide), 4.0, top * 0.92);

            // key up and choke damp the body further; a hand rests on it for a moment
            const bool keyDamp = released && b.opt[3] < 0.5f;
            const double xt = choked ? 6.9078 / 0.045 : keyDamp ? 6.9078 / 0.28 : 0.0; extra += (xt - extra) * (1.0 - std::exp (-kBlock / (0.004 * sr)));
            handDamp *= std::exp (-kBlock / (0.03 * sr)); if (handDamp < 1.0e-3) handDamp = 0.0;

            const float key[7] = { (float) f1, (float) stretch, (float) damp, (float) decay, (float) (extra + handDamp), (float) mt, (float) modes };
            if (fresh || std::memcmp (key, last, sizeof key) != 0)
            {
                const Mat& M = mat (mt); const double a = M.slope * std::pow (10.0, (damp - 0.3) * (damp > 0.3 ? 2.0 : 2.7)), s0 = 6.9078 / (decay * M.decay);
                if (fresh || last[1] != key[1] || last[5] != key[5])
                    for (int k = 0; k < N; ++k)
                    {
                        const double r = ratio0[k]; double q = std::abs (r - 1.0) < 1.0e-9 ? 1.0 : std::exp (std::log (r) * (1.0 + stretch));
                        if (M.thick > 0.0) q *= std::sqrt ((1.0 + M.thick) / (1.0 + M.thick * q));
                        ratio[k] = q; loss[k] = std::max (0.0, std::exp (std::log (q) * M.power) - 1.0);
                    }
                num = std::min (N, (int) std::ceil (modes - 1.0e-4));
                int hi = 0; double stiff = 0.0;
                for (int k = 0; k < N; ++k)
                {
                    const double f = f1 * ratio[k], fd = k == 0 && body != 3 ? 1.0 : clampv ((top - f) / (0.08 * top), 0.0, 1.0) * clampv (modes - k, 0.0, 1.0);
                    gate[k] = fd;
                    if (fd <= 0.0) { hz[k] = 0.0; cr[k] = ci[k] = 0.0f; psiD[k] = psi[k] = 0.0f; continue; }
                    hi = k + 1; hz[k] = f; const double fk = f * 1.0e-4;
                    sig[k] = s0 * (1.0 + a * loss[k]) + (0.4 + 3.0 * damp) * fk * fk + extra + handDamp;
                    const double r = std::exp (-sig[k] / sr); double s, c; phys::sincosPi (phys::kTau * f / sr, s, c);
                    cr[k] = (float) (r * c); ci[k] = (float) (r * s);
                    const double q = (k == 0 ? 0.45 : (phys::hash01 ((std::uint32_t) k * 7u + 3u) > 0.5 ? 1.0 : -1.0) * (0.45 + 0.4 * phys::hash01 ((std::uint32_t) k + 50u))) * fd * phys::sq (std::max (0.0, 1.0 - f / 11000.0));
                    psi[k] = (float) (q * phys::kTau * f1 / sr * 0.5); psiD[k] = (float) (q * 3.2 / std::max (0.3, ratio[k])); stiff += q * q * 1.6 / std::max (0.3, ratio[k]);
                }
                num = std::min (num, hi); cMax = (float) (3.0 / std::max (1.0, stiff));
                std::memcpy (last, key, sizeof key); dirtyFilter = true; fresh = true;
            }
            // the hit and the two microphones; the microphones' weights glide over the block
            const float pos[5] = { (float) place, (float) mic, (float) wide, (float) who, 0.0f };
            const bool moved = fresh || std::memcmp (pos, lastPos, sizeof pos) != 0;
            if (moved || moving)
            {
                std::memcpy (lastPos, pos, sizeof pos); moving = moved;
                const double off = 0.24 * wide, sp = who == 1 ? 0.012 : who == 2 ? 0.008 : who == 3 ? 0.07 : 0.03;
                double tl[N], tr[N];
                if (body == 1) { lines (0, place, 0.0); lines (1, mic - off, 0.5 * off); }
                for (int k = 0; k < num; ++k)
                {
                    const double o = order[k] * sp;
                    phi[k] = (float) (shape (k, place, false, 0.31) * gate[k] / (1.0 + o * o));               // a broad beater blurs the fine shapes
                    tl[k] = shape (k, mic - off, true, 0.31 + 1.1 - 2.2 * wide) * gate[k] * mw[k];
                }
                if (body == 1) lines (1, mic + off, -0.5 * off);
                for (int k = 0; k < num; ++k) tr[k] = shape (k, mic + off, true, 0.31 + 1.1 + 2.2 * wide) * gate[k] * mw[k];
                for (int k = num; k < N; ++k) { phi[k] = 0.0f; tl[k] = tr[k] = 0.0; if (wL[k] == 0.0f && wR[k] == 0.0f) U[k] = V[k] = 0.0f; }
                for (int k = 0; k < N; ++k)
                {
                    if (first) { wL[k] = (float) tl[k]; wR[k] = (float) tr[k]; }
                    dL[k] = ((float) tl[k] - wL[k]) / kBlock; dR[k] = ((float) tr[k] - wR[k]) / kBlock;
                }
                double p = 0.0; for (int k = 0; k < num; ++k) { const double w = phi[k] * 0.5 * (std::abs (tl[k]) + std::abs (tr[k])); if (hz[k] > 0.0) p += w * w / std::max (1.0e-7, 2.0 * sig[k] / sr); }
                exGain = (float) (1.0 / std::sqrt (std::max (1.0e-3, p))) * 0.8f;
                first = false;
            }
            agcE += (energy - agcE) * (1.0 - std::exp (-kBlock / (0.06 * sr))); agc = (float) (1.0 / (1.0 + agcE * 25.0));          // a body driven at its own pitch does not run away; smoothed, or the beats of drive and body would pull the pitch
            cTo = clampv (b.dial[10] * 0.01f, 0.0f, 1.0f); cTo = cMax * cTo * cTo * (float) std::min (1.0, 0.03 * sr / f1);     // (weaker high up, where its kicks would outrun the sampling)
        }

        // ---- the hits
        struct Tap { bool on = false; int at = 0; double pos = 0, len = 1, p = 1, gain = 0, noise = 0, nlen = 1, lp = 0.5, direct = 0; };
        void add (int at, double len, double p, double gain, double noise, double lp, double direct)
        {
            Tap* t = &tap[0]; double best = 1.0e18;
            for (auto& x : tap) { const double left = x.on ? x.at + x.len - x.pos : -1.0; if (left < best) { best = left; t = &x; } }
            double sum = 0.0; const int K = 24; for (int i = 0; i < K; ++i) sum += std::pow (std::sin (phys::kPi * (i + 0.5) / K), p);
            *t = { true, at, 0.0, len, p, gain * K / (sum * len), noise, len * 1.6 + 0.004 * sr, lp, direct };
        }
        void strike (const SpiritBlock& b, int at, float vel)
        {
            using phys::clampv;
            const int who = clampv ((int) (b.opt[2] + 0.5f), 0, 3); const Mat& M = mat (mt);
            const double hard = clampv (b.dial[0] * 0.01f, 0.0f, 1.0f), f1 = num > 0 ? hz[0] / std::max (0.1, ratio[0]) : 261.63;
            // harder and faster is shorter; small bodies get small beaters
            static const double kLen[4] = { 0.7, 0.3, 0.4, 1.9 };
            double T = clampv ((double) b.dial[1], 0.1, 10.0) * 1.0e-3 * kLen[who] * M.dull * (1.35 - 0.5 * vel) * std::pow (2.0, 0.8 - 1.6 * hard) * (f1 > 261.63 ? std::max (261.63 / f1, 0.02) : std::min (std::sqrt (261.63 / f1), 1.8));
            T = clampv (T, 9.0e-5, 0.03);
            const double p = who == 2 ? 0.6 : 2.6 * std::pow (0.22, hard), len = std::max (2.0, T * sr);
            // how loud this hit will be, from its spectrum and both ends' shapes; then level it, but not all the way
            double A = 0.0; const double noise = clampv (b.dial[2] * 0.01f, 0.0f, 1.0f), ng = noise * noise * 1.6 + noise * 0.25;
            {
                double pw[16], sum = 0.0; for (int i = 0; i < 16; ++i) { pw[i] = std::pow (std::sin (phys::kPi * (i + 0.5) / 16.0), p); sum += pw[i]; }
                for (int k = 0; k < num; ++k)
                {
                    if (hz[k] <= 0.0) continue;
                    const double w0 = phi[k] * 0.5 * (std::abs (wL[k] + dL[k] * kBlock) + std::abs (wR[k] + dR[k] * kBlock)); A += phys::sq (w0 * ng * 0.12); if (hz[k] * T > 7.0) continue;                                         // past the 16 points, and far down the pulse's slope
                    double re = 0.0, im = 0.0, x = 1.0, y = 0.0; const double th = phys::kTau * hz[k] * T / 16.0, c = std::cos (th), s = std::sin (th);
                    for (int i = 0; i < 16; ++i) { re += pw[i] * x; im += pw[i] * y; const double t = x * c - y * s; y = x * s + y * c; x = t; }
                    const double w = w0 / sum;
                    A += w * w * (re * re + im * im);
                }
                A = std::sqrt (A);
            }
            const double force = std::pow ((double) vel, 1.35);
            const double g = 0.205 * force * std::pow (std::max (A, 0.006), -0.85);
            const double lp = 1.0 - std::exp (-phys::kTau * std::min (sr * 0.4, 600.0 * std::pow (24.0, hard)) / sr);
            const double dir = force * ng * 0.16;
            const double ms = sr * 1.0e-3;
            if (who == 1)      { add (at, len, p, g, ng, lp, dir); add (at + (int) ((14.0 + 5.0 * rng.sym()) * ms), len, p, g * 0.22, ng, lp, dir * 0.2); }                        // a stick chatters once
            else if (who == 2) { add (at, len, p, g * 0.85, ng, lp, dir * 1.3); add (at, len * 4.0, 1.4, g * 0.4, 0.0, lp, 0.0); }                                                // a spike and the weight behind it
            else if (who == 3)
            {
                add (at, len, p + 0.6, g * 1.1, ng, lp * 0.6, dir * 0.8);
                for (int i = 0; i < 3; ++i) add (at + (int) (rng.range (0.4, 7.0) * ms), len * 0.7, p, g * 0.16, ng, lp * 0.6, dir * 0.3);                                       // fingers, then the palm rests
                handDamp = std::max (handDamp, 40.0);
            }
            else add (at, len, p, g, ng, lp, dir);
            for (int k = 0; k < N; ++k) pk[k] = 0.0f;
            hush.reset();
        }
        void run (Tap& t, float* F, float* D)
        {
            const double inv = phys::kPi / t.len, hp = 1.0 - std::exp (-phys::kTau * 250.0 / sr), dl = 1.0 - std::exp (-phys::kTau * std::min (sr * 0.4, 9000.0) / sr);
            for (int i = 0; i < kBlock; ++i)
            {
                if (t.at > 0) { --t.at; continue; }
                const double f = t.pos < t.len ? t.gain * std::pow (std::sin (inv * (t.pos + 0.5 < t.len ? t.pos + 0.5 : t.len * 0.5)), t.p) : 0.0;
                double nv = 0.0;
                if (t.noise > 0.0)
                {
                    const double x = t.pos / t.nlen, e = x < 1.0 ? (1.0 - x) * (1.0 - x) * std::min (1.0, t.pos / (0.0002 * sr)) : 0.0;
                    nzLp += t.lp * (nz() - nzLp); nv = nzLp * e;
                    dirLp += dl * (nv - dirLp); dirHp += hp * (dirLp - dirHp);
                    D[i] += (float) ((dirLp - dirHp) * t.direct * 2.0);
                }
                F[i] += (float) (f * (1.0 + t.noise * nzLp * 1.5) + t.gain * t.len / t.nlen * t.noise * nv * 1.5);
                t.pos += 1.0;
                if (t.pos >= t.len && (t.noise <= 0.0 || t.pos >= t.nlen)) { t.on = false; break; }
            }
        }

        double sr = 48000.0;
        alignas (32) float U[N], V[N], cr[N], ci[N], phi[N], psi[N], psiD[N], wL[N], wR[N], dL[N], dR[N], fU[N], fV[N], fcr[N], fci[N], fw[N] {}, lev[N], pk[N];
        double ratio0[N] {}, ratio[N], loss[N] {}, sig[N], hz[N], gate[N] {}, mw[N] {}, order[N] {}, sx[2][21] {}, sy[2][21] {};
        int ma[N] {}, mb[N] {}, fam[N] {}, body = -1, mt = 0, num = 0; float side = -1;
        float last[7], lastPos[5] {}; bool first = true, moving = false, dirtyFilter = true;
        Tap tap[kTaps]; fgd::Rng rng; fgd::Noise nz; double jit = 0;
        bool released = false, choked = false, pending = false; float pendVel = 0, bowVel = 0, scrapeLp = 0, scrapeHp = 0, scrapeEnv = 0; double bowAt = 0; int bowT = 0, scrapeWait = 0;
        double extra = 0, handDamp = 0, glide = 0, fmS = 0, energy = 0, nzLp = 0, dirLp = 0, dirHp = 0;
        double agcE = 0; float cAmt = 0, cTo = 0, cMax = 3, exGain = 0, exIn = 0, agc = 1, fGain = 0, outPk = 0;
        phys::Hush hush; phys::Ease ease;
    };
}
