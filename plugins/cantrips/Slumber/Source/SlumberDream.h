#pragma once

// Slumber as a cantrip (1.0.0, plain C++): what a dream number does to a preset, and what the sleeper does by itself.
//   dreamt()  : the same number on the same preset is always the same sound. 0 = the preset as made.
//   Sleeper   : remembers the last seconds that went in, plays them back for the presets that use the loop, and has
//               accidents. When and which is worked out from the song position and the dream number alone, so the same
//               bar has the same accident every time (without a host position: from a clock of its own).

#include "SlumberParams.h"
#include "SkDsp.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace slm
{
    inline uint32_t mix32 (uint32_t a) { a ^= a >> 16; a *= 0x7feb352du; a ^= a >> 15; a *= 0x846ca68bu; a ^= a >> 16; return a; }
    inline double uni32 (uint32_t a, uint32_t b, uint32_t c) { return mix32 (mix32 (mix32 (a + 0x9e3779b9u) + b) + c) / 4294967296.0; }

    template <class A> inline void dreamt (A& p)
    {
        const int n = (int) std::lround (p[pDream]);
        if (n == 0) return;
        uint32_t k = 0;
        auto u = [&] { return uni32 ((uint32_t) n, 77u, k++); };
        auto rng = [&] (double a, double b) { return (float) (a + (b - a) * u()); };
        auto put = [&] (int i, double v) { p[(size_t) i] = (float) std::clamp (v, (double) kParams[i].lo, (double) kParams[i].hi); };
        auto nudge = [&] (int i, double d) { put (i, p[(size_t) i] + (kParams[i].hi - kParams[i].lo) * d * (2.0 * u() - 1.0)); };
        // small things, always
        for (int i : { (int) pTone, (int) pFog, (int) pDrift, (int) pWobbleDepth, (int) pReso, (int) pEcho }) nudge (i, 0.10);
        static const float iv[8] = { 0, 0, -12, 12, 7, -5, 5, -7 };
        put (pPitch, p[pPitch] + iv[(int) (u() * 7.999)]);
        // and two or three large ones
        bool did[9] = {};
        const int many = u() < 0.35 ? 3 : 2;
        for (int m = 0; m < many; ++m)
        {
            int w = (int) (u() * 8.999);
            while (did[w]) w = (w + 1) % 9;
            did[w] = true;
            const int W = pW0;
            auto second = [&] (double least) { if (p[(size_t) (W + whl::pMix)] < least) put (W + whl::pMix, least); };
            switch (w)
            {
                case 0: { static const float sp[7] = { -1.0f, -1.0f, 0.5f, 0.5f, 2.0f, -0.5f, 0.25f }; put (pLoop, rng (65, 100)); put (pSpeed, sp[(int) (u() * 6.999)]); break; }
                case 1: put (pResMix, rng (45, 85)); put (pResDecay, rng (1.0, 6.0)); break;
                case 2: { static const float r[5] = { 0.25f, 0.5f, 0.75f, 1.5f, 2.0f }; put (pTime, p[pTime] * r[(int) (u() * 4.999)]); put (pEcho, rng (60, 85)); put (pSpread, (int) (u() * 2.999)); break; }
                case 3: put (pWobble, (int) (u() * 4.999)); put (pWobbleDepth, rng (55, 100)); put (pWobbleRate, 0.12 * std::pow (40.0, u())); break;
                case 4: { static const int f[4] = { fLow, fBand, fComb, fComb }; put (pFilter, f[(int) (u() * 3.999)]); put (pTone, rng (30, 65)); put (pReso, rng (30, 75)); break; }
                case 5: put (W + whl::pPitch, (u() < 0.7 ? 1 : -1) * rng (45, 95)); second (rng (35, 60)); if (p[(size_t) (W + whl::pDelay)] < 40) put (W + whl::pDelay, rng (40, 60)); break;
                case 6: put (W + whl::pTexture, (u() < 0.6 ? -1 : 1) * rng (35, 60)); second (30); break;
                case 7: put (W + whl::pMotion, (u() < 0.5 ? -1 : 1) * rng (35, 80)); second (rng (40, 60)); break;
                default: put (pDrone, rng (40, 80)); break;
            }
        }
    }

    class Sleeper
    {
    public:
        enum Kind { none = -1, backwards = 0, half, twice, hold, slip, hum, kKinds };
        struct Out { double l = 0, r = 0, hold = 0, semis = 0, ring = 0, time = 1, duck = 1, echo = 0; };

        void prepare (double s)
        {
            sr = s; cap = (int) (8.0 * sr);
            for (auto& b : mem) b.assign ((size_t) cap, 0.0f);
            slotLen = (long long) (3.0 * sr); kFast = 1.0 / (0.1 * sr); kUp = 1.0 / (0.12 * sr); kDown = 1.0 / (5.0 * sr); kSlow = 1.0 / (1.5 * sr); loudK = std::exp (-1.0 / (2.5 * sr)); envD = std::exp (-1.0 / (0.25 * sr));
            for (auto& h : hp) { h = sk::Lp1 {}; h.c = sk::lpCoef (45.0, sr); }
            reset();
        }
        void reset()
        {
            for (auto& b : mem) std::fill (b.begin(), b.end(), 0.0f);
            w = 0; heard = 0; clock = 0; kind = none; slot = -1; acc = Voice {}; lp = Voice {}; lpGain = 0; env = 0; eIn = eOut = fIn = fOut = 0; gain = 1; settle = 0;
            for (auto& h : hp) h.s = 0.0;
        }
        void setPlayhead (long long p, bool valid) { if (valid) clock = p; }
        void set (double r, int d, double loopAmt, double speed)
        {
            restless = r; if (d != dream) settle = 0; dream = d; loopA = loopAmt; loopSpeed = speed;
        }
        double pos() const { return kind == none || accLen <= 0 ? 0.0 : (double) accT / (double) accLen; }

        inline Out next (double l, double r, bool off)
        {
            Out o;
            if (off) { kind = none; return o; }
            mem[0][(size_t) w] = (float) l; mem[1][(size_t) w] = (float) r;
            if (++w >= cap) w = 0;
            heard = std::min (heard + 1, (long long) cap);
            const double a = std::max (std::abs (l), std::abs (r));
            env = std::max (a, env * envD); loud = std::max (a, loud * loudK);

            // ---- the loop: the last stretch, again and again at the preset's speed ----
            if (loopA > 0.0 && std::abs (loopSpeed) > 0.05)
            {
                if (! lp.on)
                {
                    const double want = std::clamp (1.6 * std::abs (loopSpeed) * 1.5, 0.7, 2.4);       // seconds of source
                    if (heard > (long long) (want * sr) && rmsBack (want) > 1.0e-3) { lp.start (w, want * sr, loopSpeed, sr); lpGain = 1.0; lpWas = lp; }
                    else if (lpWas.len > 0 && lpGain > 0.05) { lpGain *= 0.6; lp = lpWas; lp.again(); }   // nothing new: the last one, fading
                }
                if (lp.on) { double x, y; lp.run (mem, cap, sr, x, y); o.l += x * loopA * lpGain; o.r += y * loopA * lpGain; }
            }

            // ---- accidents ----
            long long s = clock / slotLen, in = clock % slotLen; ++clock;
            if (in < 0) { in += slotLen; --s; }                                  // (a host's pre-roll counts from below 0)
            if (s != slot)
            {
                slot = s; armed = false;
                const uint32_t q = (uint32_t) (s & 0xffffffff), dn = (uint32_t) dream + 13u;
                if (uni32 (q, dn, 1u) < 0.95 * std::pow (restless, 0.8) && restless > 0.0)
                {
                    armed = true;
                    startAt = (long long) (uni32 (q, dn, 2u) * 0.6 * sr);
                    next_ = (int) (uni32 (q, dn, 3u) * (kKinds - 0.001));
                    accLen = (long long) ((1.2 + 1.0 * uni32 (q, dn, 4u)) * sr);
                    vary = uni32 (q, dn, 5u);
                }
            }
            if (armed && in >= startAt && kind == none)
            {
                armed = false;
                if (loud > 0.012 && heard > (long long) (1.5 * sr))   // nothing was heard lately: it sleeps on
                {
                    kind = next_; accT = 0;
                    const double L = (double) accLen;
                    if (kind == backwards) acc.start (w, L, -1.0, sr);
                    else if (kind == half) acc.start (w, L * 0.5, 0.5, sr);
                    else if (kind == twice) acc.start (w, L * 1.0, 2.0, sr);
                    else if (kind == hold) acc.start (w, (0.18 + 0.22 * vary) * sr, 1.0, sr);
                }
            }
            if (kind != none)
            {
                const double p = (double) accT / (double) accLen;
                const double e = std::min (1.0, std::min (p / 0.12, (1.0 - p) / 0.25));
                if (kind <= twice)
                {
                    if (! acc.on && kind == twice && p < 0.9) acc.again();
                    if (acc.on) { double x, y; acc.run (mem, cap, sr, x, y); o.duck = 1.0 - 0.6 * std::max (0.0, e); const double g = kind == backwards ? 1.9 * std::min (1.0, 0.25 + p * 1.2) : 1.6; o.l += x * g; o.r += y * g; }
                }
                else if (kind == hold)   // stuck: the last moment, over and over
                {
                    o.hold = p > 0.4 && p < 0.85 ? 1.0 : 0.0;
                    if (! acc.on && p < 0.85) acc.again();
                    if (acc.on) { double x, y; acc.run (mem, cap, sr, x, y); o.duck = 1.0 - 0.7 * std::max (0.0, e); o.l += x * 2.0 * (1.0 - 0.4 * p); o.r += y * 2.0 * (1.0 - 0.4 * p); }
                }
                else if (kind == slip) { o.echo = 0.8 * std::max (0.0, e); o.duck = 1.0 - 0.5 * std::max (0.0, e); static const double r[4] = { 0.5, 0.667, 1.5, 0.75 }; o.time = p < 0.7 ? r[(int) (vary * 3.999)] : 1.0; }
                else if (kind == hum) { static const double v[4] = { 0.0, 7.0, 12.0, -5.0 }; o.semis = v[(int) (vary * 3.999)]; o.ring = 0.75 * std::max (0.0, e); }
                if (++accT >= accLen) { kind = none; acc.on = false; }
            }
            return o;
        }

        // The output is kept about as loud as the input while something goes in, and holds still in the pauses. Both are followed quickly up and
        // slowly down, so a bed that hangs on under a note that dies away is not turned down for it.
        inline double level (double il, double ir, double ol, double or_)
        {
            const double a = il - hp[0].process (il), b = ir - hp[1].process (ir), c = ol - hp[2].process (ol), d = or_ - hp[3].process (or_);
            fIn += (a * a + b * b - fIn) * kFast; fOut += (c * c + d * d - fOut) * kFast;
            if (env > 0.006)
            {
                eIn += (fIn - eIn) * (fIn > eIn ? kUp : kDown); eOut += (fOut - eOut) * (fOut > eOut ? kUp : kDown);
                const double t = std::clamp (std::sqrt ((eIn + 1.0e-9) / (eOut + 1.0e-9)), 0.06, 2.8);
                const bool fresh = settle < (long long) (1.5 * sr); ++settle;
                gain += (t - gain) * (t < gain ? kUp : (fresh ? kUp : kSlow));   // too loud is put right at once, too quiet in a second or two
            }
            return gain;
        }

        int kind = none;

    private:
        struct Voice   // a stretch of the memory, read at a speed, with soft ends
        {
            bool on = false; double at = 0, sp = 1, len = 0, t = 0, from = 0;
            void start (int w, double srcLen, double speed, double)
            {
                sp = speed; len = srcLen;
                from = speed < 0 ? (double) w - 2.0 : (double) w - srcLen - 2.0;
                again();
            }
            void again() { at = from; t = 0; on = len > 0; }
            inline void run (const std::array<std::vector<float>, 2>& m, int cap, double sr, double& l, double& r)
            {
                double q = at; while (q < 0) q += cap; while (q >= cap) q -= cap;
                const int i = (int) q, j = i + 1 >= cap ? 0 : i + 1; const double f = q - i;
                const double fade = std::min (0.06 * sr * std::abs (sp), len * 0.3);
                const double g = std::sin (1.5707963 * std::clamp (std::min (t, len - t) / fade, 0.0, 1.0));
                l = (m[0][(size_t) i] * (1 - f) + m[0][(size_t) j] * f) * g; r = (m[1][(size_t) i] * (1 - f) + m[1][(size_t) j] * f) * g;
                at += sp; t += std::abs (sp);
                if (t >= len) on = false;
            }
        };

        double rmsBack (double sec) const
        {
            double s = 0; int n = 0; const int len = (int) (sec * sr);
            for (int i = 0; i < len; i += 97, ++n) { int q = w - 1 - i; while (q < 0) q += cap; s += mem[0][(size_t) q] * mem[0][(size_t) q] + mem[1][(size_t) q] * mem[1][(size_t) q]; }
            return n ? std::sqrt (s / (2.0 * n)) : 0.0;
        }
        double sr = 48000, loudK = 0.99999, envD = 0.9999; int cap = 1, w = 0, dream = 0; long long heard = 0, clock = 0, slot = -1, slotLen = 1, startAt = 0, accLen = 1, accT = 0, settle = 0;
        std::array<std::vector<float>, 2> mem;
        double restless = 0, loopA = 0, loopSpeed = 1, env = 0, loud = 0, vary = 0, lpGain = 0, eIn = 0, eOut = 0, fIn = 0, fOut = 0, gain = 1, kFast = 0, kUp = 0, kDown = 0, kSlow = 0; int next_ = 0; bool armed = false;
        Voice acc, lp, lpWas; std::array<sk::Lp1, 4> hp {};
    };
}
