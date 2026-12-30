#pragma once

// Size (1.18.0; plain C++, no JUCE): what turns a thump into something huge, and a whoosh's held note into moving air.
//
//   a hit    -> Slow (the hit's own sound at a fraction of its speed), Rumble (uneven ground noise), Shocks (the hit again, slower and duller by chance,
//               thinning out), Ring (the thump's note, sinking and wavering)
//   a whoosh -> Wind (torn air whose colour and level follow how hard the sound blows), Slow (its own air, lower), Push (the shove of air under it)
//   a hit the detector knows is coming -> Wind-up (Wind that rises into it)
//
// The dials are what the layers are at Size 100. A lower Size takes them back toward the hit itself (scaleOf below); at Size 0 nothing here runs and nothing
// is added, so sessions from before 1.18.0 sound the same. The picture on the window uses the same functions (scaleOf, twoStage).
// Everything comes out as one stereo pair, which the engine routes like the thump.

#include "SkDsp.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace thd::big
{
    struct Set
    {
        double size = 0.0;                                                                   // 0..1
        double tail = 5.5, slow = 0.75, speed = 0.24, tone = 1300.0, late = 0.045, wide = 0.5;
        double rumble = 0.55, rumbleHz = 52.0, uneven = 0.6, shocks = 0.5, many = 0.5, ring = 0.5;
        double wind = 0.7, windLo = 70.0, windHi = 650.0, gust = 0.7, fall = 0.08, push = 0.65;
        double over = -36.0, windup = 0.0;                                                   // dB; seconds
    };
    // the layers as they are at this Size
    struct Eff { double g = 0.0, tail = 0.6, slow = 0.0, speed = 1.0, tone = 2500.0, late = 0.004, rumble = 0.0, rumbleHz = 95.0, shocks = 0.0, ring = 0.0, ringOct = 0.0, wind = 0.0, windLo = 90.0, windHi = 900.0, push = 0.0; };
    inline Eff scaleOf (const Set& s)
    {
        Eff e; const double z = std::clamp (s.size, 0.0, 1.0); if (z <= 0.0) return e;
        auto to = [z] (double from, double at) { return from * std::pow (at / from, z); };
        e.g = std::min (1.0, 4.0 * z);                                                       // the first quarter of the dial brings them in
        e.tail = to (std::min (0.6, s.tail), s.tail); e.late = to (std::min (0.004, std::max (1.0e-4, s.late)), std::max (1.0e-4, s.late));
        e.slow = 2.0 * s.slow * e.g * (0.6 + 0.4 * z); e.speed = to (0.8, std::min (0.8, s.speed)); if (s.speed > 0.8) e.speed = s.speed;
        e.tone = to (std::max (2500.0, s.tone), s.tone);
        e.rumble = 2.0 * s.rumble * e.g * (0.2 + 0.8 * z); e.rumbleHz = to (s.rumbleHz * 1.8, s.rumbleHz);
        e.shocks = 2.0 * s.shocks * std::max (0.0, z - 0.3) / 0.7;
        e.ring = 0.9 * s.ring * e.g * (0.3 + 0.7 * z); e.ringOct = z;
        e.wind = 1.3 * s.wind * e.g * (0.4 + 0.6 * z); e.windLo = to (s.windLo * 2.0, s.windLo); e.windHi = std::max (e.windLo * 1.5, to (s.windHi * 1.8, s.windHi));
        e.push = 1.25 * s.push * e.g * z;
        return e;
    }
    // how a big thing dies away: fast at first, then it hangs
    inline double twoStage (double t, double tail) { return 0.45 * std::exp (-6.9 * t / (0.35 * tail)) + 0.55 * std::exp (-6.9 * std::pow (t / tail, 1.35)); }

    constexpr int kTick = 16;                                                                // the filters and envelopes move this often, with straight lines between
    constexpr double kKeep = 1.7;                                                            // seconds of a hit that are kept for Slow and Shocks

    struct Line { double v = 0.0, d = 0.0; void to (double t) { d = (t - v) / kTick; } double next() { return v += d; } void set (double t) { v = t; d = 0.0; } };
    struct Wander { double a = 0.0, b = 0.0, t = 1.0; double step (sk::Rng& r, double by) { t += by; if (t >= 1.0) { t = std::min (0.999, t - 1.0); a = b; b = r.bip(); } return a + (b - a) * t * t * (3.0 - 2.0 * t); } };
    struct Svf
    {
        double z1 = 0.0, z2 = 0.0, g = 0.1, k = 1.0, h = 1.0;
        void tune (double sr, double hz, double q) { g = std::tan (3.141592653589793 * std::min (hz, sr * 0.4) / sr); k = 1.0 / q; h = 1.0 / (1.0 + g * (g + k)); }
        void run (double x, double& lo, double& bp) { const double v1 = h * (z1 + g * (x - z2)), v2 = z2 + g * v1; z1 = 2.0 * v1 - z1; z2 = 2.0 * v2 - z2; lo = v2; bp = v1 * k; }
        void reset() { z1 = z2 = 0.0; }
    };
    struct Pole { double z = 0.0, c = 0.1; void tune (double sr, double hz) { c = 1.0 - std::exp (-6.283185307 * std::min (hz, sr * 0.45) / sr); } double run (double x) { return z += (x - z) * c; } };

    class Engine
    {
    public:
        static constexpr int kVoices = 4, kShocks = 8, kCaps = 8;                            // a cap: the start of a hit, kept while something plays it
        Set set;

        void prepare (double sampleRate)
        {
            sr = sampleRate; keepN = (int) (kKeep * sr); leadN = (int) (0.003 * sr);
            for (auto& c : caps) for (auto& b : c.b) b.assign ((size_t) keepN + 2, 0.0f);
            ownN = (int) (0.4 * sr) + 8; for (auto& b : own) b.assign ((size_t) ownN, 0.0f);
            nz = sr > 48000.0 ? std::sqrt (sr / 48000.0) : 1.0;                              // noise through a low filter: the same level at every rate
            for (auto& h : hp) h.highpass (sr, 24.0);
            for (int c = 0; c < 2; ++c) { pinkA[c].tune (sr, 60.0); pinkB[c].tune (sr, 500.0); ownLp[c][0].tune (sr, 2200.0); ownLp[c][1].tune (sr, 2200.0); }
            reset (1);
        }
        void reset (int seed)
        {
            rng.seed (0x51e5u ^ (uint32_t) seed * 2654435761u);
            voices.fill (Voice()); shocks.fill (Shock());
            for (auto& c : caps) { c.n = 0; c.fill = false; }
            for (auto& b : own) std::fill (b.begin(), b.end(), 0.0f);
            ow = 0; lastCap = -1; tick = 0;
            wv = wuS = 0.0; for (auto& g : gr) g = Grain(); gr[1].z = 0.5;
            for (int c = 0; c < 2; ++c) { wA[c].reset(); wB[c].reset(); pinkA[c].z = pinkB[c].z = ownLp[c][0].z = ownLp[c][1].z = 0.0; hp[c].reset(); pre[c].fill (0.0f); wG[c].set (0.0); }
            push.reset(); pushG.set (0.0); ownG.set (0.0); preW = 0; live = 0; level = 0.0; silent = true; e = Eff(); for (auto& w : wn) w = Wander();
            knock();
        }
        // no hit heard yet: FIRE plays this one, a knock on wood with a little grit
        void knock()
        {
            auto& c = caps[0]; sk::Rng r; r.seed (77); double lp = 0.0;
            for (int i = 0; i < keepN; ++i)
            {
                const double t = i / sr - 0.003; double s = 0.0;
                if (t >= 0.0) { lp += (r.bip() - lp) * std::min (1.0, 0.35 * 48000.0 / sr); s = 0.5 * std::exp (-t / 0.05) * std::sin (6.283185307 * 170.0 * t) + 0.3 * std::exp (-t / 0.03) * std::sin (6.283185307 * 415.0 * t) + 0.45 * lp * (std::exp (-t / 0.012) + 0.18 * std::exp (-t / 0.12)); }
                c.b[0][(size_t) i] = c.b[1][(size_t) i] = (float) s;
            }
            c.n = keepN; c.fill = false; c.peak = 0.5; lastCap = 0;
        }

        bool on() const { return set.size > 0.0; }
        // a hit lands now. heard: false for the FIRE keys, which play the last hit again. amp: the level the thump gives it, against its own peak (1 = as loud)
        void hit (bool heard, double peak, double lvl, double velK, int follow, double pitchHz)
        {
            if (! on()) return;
            int ix = -1; for (int i = 0; i < kVoices; ++i) if (! voices[(size_t) i].on) { ix = i; break; }
            int cap = lastCap;
            if (heard)
            {
                cap = -1; for (int i = 0; i < kCaps; ++i) if (! used (i) && i != lastCap) { cap = i; break; }
                if (cap < 0) return;
                for (auto& c : caps) c.fill = c.fill && used ((int) (&c - caps.data()));
                auto& c = caps[(size_t) cap]; c.n = 0; c.fill = true; c.peak = peak;
                for (int i = 0; i < leadN; ++i) { const size_t p = (size_t) ((preW - leadN + i + 2 * kPre) % kPre); for (int k = 0; k < 2; ++k) c.b[k][(size_t) c.n] = pre[k][p]; ++c.n; }
                lastCap = cap;
            }
            if (ix < 0 || cap < 0) return;                                                    // four are still sounding: this one is heard without its size
            Voice& v = voices[(size_t) ix]; v = Voice(); v.on = true; v.cap = cap; v.pk = peak; v.lvl = lvl; v.k = velK; v.follow = heard ? follow : 0; v.f0 = pitchHz;
            v.capGain = heard ? 1.0 : peak / std::max (1.0e-3, caps[(size_t) cap].peak);
            v.next = 0.12 + 0.2 * rng.uni(); aim (v); v.amp = v.aimAmp;
            for (auto& q : voices) if (q.on && &q != &v && q.fadeD == 0.0 && v.aimAmp > 0.4 * q.amp * std::exp (-3.0 * q.t / std::max (0.1, e.tail))) q.fadeD = 1.0 / (0.30 * sr);   // the one before makes way, unless this is only a pebble after it
        }

        // dl, dr: the sound as it is heard now (delayed as the thump is). am: how loud it is going to be (the detector's side). blow: 0..1, how hard a whoosh
        // blows (0 when the mode has no whoosh). wu: 0..1, how near the next hit is, times its level. lvl: the Level dial, for the whoosh. Adds to l and r.
        void process (double dl, double dr, double am, double blow, double wu, double lvl, double& l, double& r)
        {
            pre[0][(size_t) preW] = (float) dl; pre[1][(size_t) preW] = (float) dr; if (++preW >= kPre) preW = 0;
            if (! on() && silent) return;
            own[0][(size_t) ow] = (float) dl; own[1][(size_t) ow] = (float) dr;
            for (auto& c : caps) if (c.fill) { c.b[0][(size_t) c.n] = (float) dl; c.b[1][(size_t) c.n] = (float) dr; if (++c.n >= keepN) c.fill = false; }
            const bool ctl = tick == 0; if (++tick >= kTick) tick = 0;
            if (ctl) control (blow, wu, lvl);
            double o[2] = {}; live = 0;
            for (auto& v : voices) if (v.on) { ++live; voice (v, am, ctl, o); }
            for (auto& k : shocks) if (k.on) shock (k, o);
            if (wv > 1.0e-4 || wuS > 1.0e-4 || wG[0].v > 1.0e-6 || pushG.v > 1.0e-6) wind (o);
            if (ownG.v > 1.0e-6 || ownG.d > 0.0) ownAir (o);
            if (++ow >= ownN) ow = 0;
            // glued together by a soft curve, and nothing under what a speaker can use. 0.5: at Level 0 a big hit is some 7 dB louder than its recording over 0.4 s
            for (int c = 0; c < 2; ++c) o[c] = std::tanh (hp[c].process (o[c]) * 1.48) * 0.5;
            l += o[0]; r += o[1];
            const double m = std::max (std::abs (o[0]), std::abs (o[1])); level = std::max (level * 0.9997, m);
            silent = ! on() && live == 0 && level < 1.0e-6;
        }
        double level = 0.0;                                                                   // for the meters
        int live = 0;

    private:
        struct Cap { std::array<std::vector<float>, 2> b; int n = 0; bool fill = false; double peak = 0.5; };
        struct Voice
        {
            bool on = false; int cap = 0, follow = 0; double t = 0.0, pk = 0.5, lvl = 1.0, k = 1.0, amp = 0.0, aimAmp = 0.0, capGain = 1.0, f0 = 55.0, fade = 1.0, fadeD = 0.0, next = 0.2;
            double rp[2] = {}, ph = 0.0; Pole p1[2], rl[2]; Svf s[2], rb[2]; Line gSlow, gRing, gRum[2], fRing; Wander w1, w2, w3, w4[2]; double rate[2] = { 1.0, 1.0 }; bool first = true;
        };
        struct Shock { bool on = false; int cap = 0; double t = 0.0, len = 0.15, a = 0.0, hz = 50.0, pan = 0.0, rate = 0.5, rp = 0.0, amp = 0.0, cg = 1.0; Pole l[2]; Svf s; };
        struct Grain { double z = 0.0, p[2] = {}; bool set = false; };

        static double over (const Voice& v) { return v.pk > 1.0e-6 ? v.aimAmp / std::clamp (v.pk, 1.0e-4, 2.0) : 0.0; }   // the level against the hit itself
        bool used (int i) const { for (const auto& v : voices) if (v.on && v.cap == i) return true; for (const auto& k : shocks) if (k.on && k.cap == i) return true; return false; }
        static double at (const Cap& c, int ch, double p) { const int i = (int) p; if (p < 0.0 || i + 1 >= c.n) return 0.0; const double u = p - i; return c.b[(size_t) ch][(size_t) i] * (1.0 - u) + c.b[(size_t) ch][(size_t) i + 1] * u; }
        // the level: the hit's own peak, as the Velocity and the Level say; hits under Big Over stay plain
        void aim (Voice& v) const
        {
            const double db = 20.0 * std::log10 (v.pk + 1.0e-9), pass = std::clamp ((db - set.over + 3.0) / 6.0, 0.0, 1.0);
            v.aimAmp = v.lvl * 0.5 * std::pow (std::clamp (v.pk, 1.0e-4, 2.0) / 0.5, v.k) * pass * pass * (3.0 - 2.0 * pass);
        }
        void control (double blow, double wu, double lvl)
        {
            e = scaleOf (set);
            // the wind: how fast the thing moves
            const double dt = kTick / sr, up = 1.0 - std::exp (-dt / 0.02), dn = 1.0 - std::exp (-dt / std::max (0.01, set.fall));
            wv += (blow - wv) * (blow > wv ? up : dn); wuS += (wu - wuS) * (wu > wuS ? 1.0 - std::exp (-dt / 0.004) : 1.0 - std::exp (-dt / 0.012));
            const double v = std::max (wv, wuS), gu = set.gust;
            const double sp = std::clamp (v * (1.0 + 0.35 * gu * wn[0].step (rng, 6.5 * dt)), 0.0, 1.3), colour = 1.0 + 0.15 * gu * wn[1].step (rng, 9.0 * dt), puff = 1.0 + 0.5 * gu * wn[2].step (rng, 4.0 * dt);
            for (int c = 0; c < 2; ++c)
            {
                const double tear = std::max (0.0, 1.0 + 0.8 * gu * wn[3 + c].step (rng, 17.0 * dt)), fc = e.windLo * std::pow (e.windHi / e.windLo, sp) * colour;
                wA[c].tune (sr, fc, 1.1); wB[c].tune (sr, fc * 0.42, 1.4);
                wG[c].to (v > 1.0e-4 ? std::pow (sp, 1.6) * tear * e.wind * 0.9 * nz * (wuS > wv ? 1.0 : lvl) : 0.0);
            }
            push.tune (sr, 42.0 + 34.0 * sp, 2.6); pushG.to (wv > 1.0e-4 ? 9.0 * e.push * std::pow (sp, 1.5) * puff * nz * lvl * std::min (1.0, wv / std::max (1.0e-3, v)) : 0.0);
            ownG.to (blow > 0.0 || wv > 1.0e-3 ? e.slow * 1.6 * lvl * std::min (1.0, wv * 4.0) : 0.0);
        }
        void voice (Voice& v, double am, bool ctl, double* o)
        {
            const Cap& c = caps[(size_t) v.cap];
            if (v.follow > 0) { --v.follow; if (am > v.pk) { v.pk = am; caps[(size_t) v.cap].peak = am; aim (v); } }
            v.amp += (v.aimAmp - v.amp) * (96.0 / sr);
            const double te = std::max (0.0, v.t - e.late);
            if (ctl)
            {
                const double dt = kTick / sr, two = twoStage (te, e.tail), rise = 1.0 - std::exp (-te / 0.012), wob = 1.0 + 0.45 * v.w1.step (rng, 3.1 * dt);
                const double top = std::max (120.0, e.tone * (0.25 + 0.75 * std::exp (-te / (0.3 * e.tail)))), wide = set.wide;
                v.rate[0] = e.speed; v.rate[1] = e.speed * (1.0 - 0.07 * wide);
                const double span = v.t * e.speed; double g = e.slow * 2.2 * over (v) * v.capGain;
                if (span > 1.35) g *= std::max (0.0, 1.0 - (span - 1.35) / 0.3);
                g *= std::clamp ((1.6 * e.tail - v.t) / (0.4 * e.tail), 0.0, 1.0);
                for (int k = 0; k < 2; ++k) { v.p1[k].tune (sr, top); v.s[k].tune (sr, top, 0.7); v.rl[k].tune (sr, 3.2 * e.rumbleHz); }
                v.gSlow.to (g);
                const double semis = 9.0 * std::exp (-te / 0.09) + 7.0 * std::exp (-te / (0.3 * e.tail)) + 0.35 * v.w2.step (rng, 2.0 * dt), f = std::max (24.0, v.f0 * std::pow (2.0, semis / 12.0));
                v.fRing.to (f / sr); v.gRing.to (two * rise * wob * e.ring);
                const double rh = e.rumbleHz * (1.0 + 0.6 * std::exp (-te / 0.4) + 0.25 * v.w3.step (rng, 1.7 * dt)), swell = 1.0 - std::exp (-te / 0.05);
                for (int k = 0; k < 2; ++k)
                {
                    v.rb[k].tune (sr, rh, 0.8); const double u = std::max (0.0, 1.0 - 0.62 * set.uneven + 1.25 * set.uneven * v.w4[k].step (rng, 5.5 * dt));
                    v.gRum[k].to (11.0 * e.rumble * two * swell * u * nz);
                }
                if (v.first) { v.first = false; v.fRing.set (f / sr); v.gSlow.set (g); }
                // the next aftershock
                if (e.shocks > 0.0 && v.fadeD == 0.0 && v.t >= v.next && v.t < 0.85 * e.tail)
                {
                    for (auto& k : shocks) if (! k.on)
                    {
                        k = Shock(); k.on = true; k.cap = v.cap; k.hz = 36.0 + 50.0 * rng.uni(); k.len = 0.12 + 0.25 * rng.uni(); k.a = (0.35 + 0.65 * rng.uni()) * std::exp (-3.4 * v.t / e.tail) * e.shocks;
                        k.pan = 1.4 * set.wide * rng.bip(); k.rate = 0.35 + 0.5 * rng.uni(); k.amp = v.amp; k.cg = over (v) * v.capGain; for (auto& p : k.l) p.tune (sr, 300.0 + 2600.0 * k.rate * k.rate); k.s.tune (sr, k.hz, 1.6); break;
                    }
                    v.next = v.t + (0.07 + 0.22 * rng.uni()) * (1.0 + 1.8 * v.t / e.tail) / (0.25 + 1.5 * set.many);
                }
            }
            if (v.fadeD > 0.0) { v.fade -= v.fadeD; if (v.fade <= 0.0) { v.on = false; return; } }
            const double fd = v.fade * v.fade, gs = v.gSlow.next() * std::min (1.0, v.t / 0.004) * fd; v.fRing.next(); v.ph += v.fRing.v; if (v.ph >= 1.0) v.ph -= 1.0;
            const double rg = v.gRing.next() * v.amp * fd, ring = rg != 0.0 ? std::tanh (1.75 * std::sin (6.283185307 * v.ph)) * rg : 0.0;
            for (int k = 0; k < 2; ++k)
            {
                double lo, bp;
                const double q = v.p1[k].run (at (c, k, v.rp[k])); v.rp[k] += v.rate[k]; v.s[k].run (q, lo, bp); o[k] += lo * gs + ring;
                v.rb[k].run (rng.bip(), lo, bp); o[k] += v.rl[k].run (bp) * v.gRum[k].next() * v.amp * fd;
            }
            v.t += 1.0 / sr; if (v.t > 1.6 * e.tail + e.late) v.on = false;
        }
        // each one is the hit itself again, slower and duller by chance, with a low knock under it
        void shock (Shock& k, double* o)
        {
            double lo, bp; k.s.run (rng.bip() * nz, lo, bp);
            const double in = 1.0 - std::exp (-k.t / 0.0035), body = in * std::exp (-6.9 * k.t / (k.len * 2.2)) * 1.7 * k.cg, low = bp * 3.2 * k.amp * in * std::exp (-6.9 * k.t / k.len);
            for (int c = 0; c < 2; ++c) o[c] += (low + k.l[c].run (at (caps[(size_t) k.cap], c, k.rp)) * body) * k.a * (1.0 + (c ? k.pan : -k.pan));
            k.rp += k.rate; k.t += 1.0 / sr; if (k.t > k.len * 2.2 * 1.3) k.on = false;
        }
        // torn air: each side has its own, through two moving bands
        void wind (double* o)
        {
            for (int c = 0; c < 2; ++c)
            {
                const double w = rng.bip(), pn = pinkA[c].run (w) * 5.0 + pinkB[c].run (w) * 1.6 + w * 0.25; double lo, a, b;
                wA[c].run (pn, lo, a); wB[c].run (pn, lo, b); o[c] += (a * 0.8 + b * 1.3) * wG[c].next();
            }
            double lo, bp; push.run (rng.bip(), lo, bp); const double q = bp * pushG.next(); o[0] += q; o[1] += q;
        }
        // the whoosh's own air, lower: two overlapping reads of the last moments, so it keeps time
        void ownAir (double* o)
        {
            const double G = 0.11 * sr, rate = std::max (0.25, e.speed), g = ownG.next(); double w[2];
            for (int k = 0; k < 2; ++k)
            {
                auto& q = gr[k]; q.z += 1.0 / G;
                if (q.z >= 1.0 || ! q.set) { if (q.z >= 1.0) q.z -= 1.0; q.set = true; q.p[0] = ow - 0.004 * sr - 0.010 * sr * rng.uni(); q.p[1] = q.p[0] - 0.006 * sr * rng.uni() * set.wide; }
                const double s = std::sin (3.141592653589793 * q.z); w[k] = s * s;
            }
            for (int c = 0; c < 2; ++c)
            {
                double s = 0.0;
                for (int k = 0; k < 2; ++k) { double& p = gr[k].p[c]; double r = p; while (r < 0.0) r += ownN; const int i = (int) r % ownN; const double u = r - std::floor (r); s += (own[(size_t) c][(size_t) i] * (1.0 - u) + own[(size_t) c][(size_t) ((i + 1) % ownN)] * u) * w[k]; p += rate; if (p >= ownN) p -= ownN; }
                o[c] += ownLp[c][1].run (ownLp[c][0].run (s)) * g;
            }
        }

        static constexpr int kPre = 1024;                                                     // the last moments before a hit (3 ms at any rate up to 192 kHz)
        double sr = 48000.0, nz = 1.0, wv = 0.0, wuS = 0.0; int keepN = 0, leadN = 144, ownN = 1, ow = 0, tick = 0, preW = 0, lastCap = -1; bool silent = true;
        Eff e; sk::Rng rng; std::array<Cap, kCaps> caps; std::array<Voice, kVoices> voices; std::array<Shock, kShocks> shocks;
        std::array<std::vector<float>, 2> own; std::array<float, kPre> pre[2]; Grain gr[2];
        Pole pinkA[2], pinkB[2], ownLp[2][2]; Svf wA[2], wB[2], push; Line wG[2], pushG, ownG; Wander wn[5]; sk::Biquad hp[2];
    };
}
