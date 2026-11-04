#pragma once

// Gauntlet 2.0 lanes: the four old rites as four lane voices, plus the Fury
// layers, the Fall and the Hungering Rune.
//
// Every strike is a one-shot gesture thrown onto that exact hit; nothing is a
// knob nudge. Each lane has three voicings that open up with the streak tier
// (voicing 0 = tiers 1-2, 1 = tiers 3-5, 2 = tiers 6-8). A lane at rest lets
// the sound through untouched (a missed note passes clean).
//
//   Wisp     echo throw: the hit is sent into a ping-pong delay (velocity sets
//            feedback and length); voicing 1 adds a dotted tap and a reversed
//            ghost that swells into the first echo, voicing 2 an octave rune.
//            Held: the echoes keep ringing and rise in pitch.
//   Well     a resonant sweep that follows the held note's path (cutoff and a
//            vowel / formant morph); the player can steer the path.
//   Brazier  heat: strikes stoke it, heat picks the tier (tube, fuzz,
//            wavefold, bitcrush); overheat chokes and spits. Held: stoke.
//   Bones    every strike stutters the hit; three strikes in a row cast a
//            rune (reverse, ratchet, tape stop, pitch dive) chosen by the
//            rhythm of the three. Held: freeze the slice.
//
// Plain C++, no JUCE, no allocation after prepare().

#include "SkDsp.h"
#include "GauntletChart.h"
#include <array>
#include <cmath>
#include <algorithm>

namespace gnt
{
    // The fishing filter's cutoff for a depth (0 = open, 1 = darkest); shared with the UI.
    inline double sweepCutoff (int type, double range, double d)
    {
        d = d < 0.0 ? 0.0 : (d > 1.0 ? 1.0 : d);
        const double darkest = std::exp (std::log (2400.0) + (std::log (110.0) - std::log (2400.0)) * range);
        if (type == 2) return 20.0 * std::pow (std::exp (std::log (500.0) + (std::log (7000.0) - std::log (500.0)) * range) / 20.0, d);
        if (type == 1) return 7000.0 * std::pow (std::max (160.0, darkest) / 7000.0, d);
        return 19000.0 * std::pow (darkest / 19000.0, d);
    }

    struct Svf
    {
        double ic1 = 0, ic2 = 0, a1 = 0, a2 = 0, a3 = 0, k = 1;
        void set (double sampleRate, double f, double q)
        {
            const double g = std::tan (sk::pi * sk::clampd (f, 15.0, sampleRate * 0.45) / sampleRate);
            k = 1.0 / std::max (0.3, q);
            a1 = 1.0 / (1.0 + g * (g + k)); a2 = g * a1; a3 = g * a2;
        }
        inline void process (double v0, double& lp, double& bp, double& hp)
        {
            const double v3 = v0 - ic2;
            const double v1 = a1 * ic1 + a2 * v3;
            const double v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.0 * v1 - ic1; ic2 = 2.0 * v2 - ic2;
            lp = v2; bp = v1; hp = v0 - k * v1 - v2;
        }
    };

    // What a strike hands a lane.
    struct Gesture
    {
        double vel = 1.0;       // 0..1
        int quality = qGood;    // qPerfect / qGood / qLate
        int voicing = 0;        // 0..2 (by streak tier)
        double holdLen = 0.0;   // samples of the held note (0 = a tap)
    };

    inline double qualityGain (int q) { return q == qPerfect ? 1.0 : (q == qGood ? 0.82 : 0.62); }
    inline int voicingFor (int tier) { return tier >= 6 ? 2 : (tier >= 3 ? 1 : 0); }

    //==========================================================================
    // Wisp: echo throws
    class Wisp
    {
    public:
        struct Settings
        {
            double echoS = 0.28, grainS = 0.22, fb = 0.4, tone = 0.0, mix = 0.6;
            bool ghostPerk = false, tidePerk = false;
            int tideStep = 0;
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            dl.init ((int) (sr * 4.6)); dr.init ((int) (sr * 4.6));
            src.init ((int) (sr * 9.0));
            shL.setWindow (0.045 * sr); shR.setWindow (0.045 * sr); shSend.setWindow (0.035 * sr);
            reset();
        }

        void reset()
        {
            dl.clear(); dr.clear(); src.clear();
            for (auto& g : grains) g.on = false;
            for (auto& t : throws) t.on = false;
            n = 0; fbNow = 0; holdAmt = 0; held = false; echoSm = -1;
            lpL.s = lpR.s = hpL.s = hpR.s = sendHp.s = 0;
            energy = 0;
        }

        void set (const Settings& s) { st = s; }

        void strike (const Gesture& g, double barSamples)
        {
            const double echo = echoSamples();
            const double qg = qualityGain (g.quality);
            const double vel = sk::clampd (g.vel, 0.05, 1.0);
            auto& th = freeThrow();
            th.on = true;
            th.sendStart = n;
            th.sendLen = std::max (64.0, st.grainS * sr * (0.6 + 0.8 * vel));
            th.gain = qg * (0.6 + 0.4 * vel);
            th.fb = sk::clampd (st.fb * (0.6 + 0.6 * vel) + (g.quality == qPerfect ? 0.08 : 0.0) + 0.04 * g.voicing, 0.0, 0.9);
            const double reps = std::min (24.0, std::ceil (std::log (0.03) / std::log (std::max (0.05, th.fb))) + 1.0);
            th.ringEnd = n + (long long) (echo * reps + th.sendLen);
            sendHpHz = g.voicing == 0 ? 700.0 : (g.voicing == 1 ? 380.0 : 220.0);
            voicing = g.voicing;

            const double len = th.sendLen;
            if (g.voicing >= 1 && g.quality != qLate)
            {
                // the reversed ghost: the hit backwards, swelling into the first echo
                const double gl = std::min (len, echo * 0.45);
                addGrain (n + (long long) (echo - gl), (double) n + gl, -1.0, gl, 0.55 * th.gain, -0.6, 1, 0.0);
            }
            if (g.voicing >= 2 || (g.voicing >= 1 && g.quality == qPerfect))
                addGrain (n + (long long) (2.0 * echo), (double) n, 2.0, len * 0.5, 0.6 * th.gain, 0.8, 2, 0.3);   // the rune an octave up
            if (st.ghostPerk && g.quality == qPerfect)
                addGrain (n + (long long) barSamples, (double) n, 1.0, len, 0.5 * th.gain, 0.0, 2, 0.35);         // Ghost Echo: next bar
            energy = std::max (energy, th.gain);
        }

        void setHeld (bool h) { held = h; }

        void control (int ctlN)
        {
            const double kk = 1.0 - std::exp (-ctlN / (0.03 * sr));
            const double target = echoSamples();
            echoSm = echoSm < 0 ? target : echoSm + (target - echoSm) * kk;

            double fbT = 0.0;
            for (auto& t : throws)
            {
                if (! t.on) continue;
                if (n > t.ringEnd && ! held) { t.on = false; continue; }
                fbT = std::max (fbT, t.fb);
                if (held) t.ringEnd = std::max (t.ringEnd, n + (long long) echoSm);
            }
            if (held) fbT = std::max (fbT, 0.9);
            fbNow += (fbT - fbNow) * (1.0 - std::exp (-ctlN / (0.02 * sr)));
            holdAmt += ((held ? 1.0 : 0.0) - holdAmt) * (1.0 - std::exp (-ctlN / (0.08 * sr)));
            shL.setCents (220.0); shR.setCents (220.0);
            static const int scale[8] = { 0, 2, 4, 7, 9, 12, 14, 16 };
            shSend.setCents (100.0 * scale[std::max (0, std::min (7, st.tideStep))]);

            const double tone = std::pow (2.0, st.tone * 2.0);
            lpL.c = lpR.c = sk::lpCoef (std::min (9500.0 * tone, sr * 0.45), sr);
            hpL.c = hpR.c = sk::lpCoef (140.0 * tone, sr);
            sendHp.c = sk::lpCoef (sendHpHz, sr);
            energy *= std::exp (-ctlN / (0.4 * sr));
        }

        inline void process (double& l, double& r)
        {
            const double mono = 0.5 * (l + r);
            src.push (mono);

            // the send: the throws' gates on the hit
            double send = 0.0;
            for (const auto& t : throws)
            {
                if (! t.on) continue;
                const double u = (double) (n - t.sendStart);
                if (u < 0.0 || u >= t.sendLen) continue;
                const double fade = 0.004 * sr;
                const double e = std::min (1.0, std::min (u, t.sendLen - u) / fade);
                send = std::max (send, e * t.gain);
            }
            double sig = st.tidePerk && st.tideStep > 0 ? shSend.process (src, 0.0) : mono;
            sig -= sendHp.process (sig);

            // grains (ghosts and runes); part of them feeds the echoes
            double gL = 0.0, gR = 0.0, gSend = 0.0;
            for (auto& g : grains)
            {
                if (! g.on || n < g.start) continue;
                const double k = (double) (n - g.start);
                if (k >= g.len) { g.on = false; continue; }
                const double pos = g.srcAbs + g.speed * k;
                const double ago = (double) n - pos;
                if (ago < 0.0) continue;
                const double u = k / g.len;
                double env;
                if (g.shape == 1) env = u * u * std::min (1.0, (1.0 - u) * 40.0);                // swell into the echo
                else env = std::min (1.0, u * 30.0) * (1.0 - u) * (1.0 - u);                      // a struck grain
                double x = src.read (std::min (ago, (double) src.size - 4.0)) * env * g.gain;
                g.lp = g.lpC * g.lp + (1.0 - g.lpC) * x;
                x = g.lp;
                gL += x * g.gl; gR += x * g.gr;
                gSend += x * g.toDelay;
            }

            const double echo = std::max (2.0, echoSm);
            double rl = dl.read (echo), rr = dr.read (echo);
            double fl = rr, fr = rl;   // ping-pong
            if (holdAmt > 1e-3)
            {
                const double win = 0.045 * sr;
                fl += (shR.process (dr, std::max (1.0, echo - win)) - fl) * holdAmt;
                fr += (shL.process (dl, std::max (1.0, echo - win)) - fr) * holdAmt;
            }
            fl = lpL.process (fl); fl -= hpL.process (fl);
            fr = lpR.process (fr); fr -= hpR.process (fr);
            dl.push (sig * send + gSend + std::tanh (fl * fbNow));
            dr.push (std::tanh (fr * fbNow) + 0.15 * sig * send);

            double wl = rl, wr = rr;
            if (dottedOn())
            {
                wl += 0.45 * dr.read (echo * 1.5);
                wr += 0.45 * dl.read (echo * 1.5);
            }
            const double m = st.mix * 1.1;
            l += (wl + gL) * m;
            r += (wr + gR) * m;
            ++n;
        }

        double level() const { return std::min (1.0, energy + fbNow * 0.5); }
        int activeThrows() const { int c = 0; for (const auto& t : throws) if (t.on) ++c; return c; }
        double echoSeconds() const { return echoSamples() / sr; }

    private:
        struct Throw { bool on = false; long long sendStart = 0, ringEnd = 0; double sendLen = 0, gain = 0, fb = 0; };
        struct Grain
        {
            bool on = false; long long start = 0;
            double srcAbs = 0, speed = 1, len = 1, gain = 0, gl = 1, gr = 1, toDelay = 0, lp = 0, lpC = 0;
            int shape = 0;
        };

        bool dottedOn() const { return voicing >= 1; }
        double echoSamples() const { return sk::clampd (st.echoS * sr, 16.0, dl.size - 8.0); }

        Throw& freeThrow()
        {
            Throw* best = &throws[0];
            for (auto& t : throws) { if (! t.on) return t; if (t.ringEnd < best->ringEnd) best = &t; }
            return *best;
        }

        void addGrain (long long start, double srcAbs, double speed, double len, double gain, double pan, int shape, double toDelay)
        {
            Grain* gp = &grains[0];
            for (auto& g : grains) { if (! g.on) { gp = &g; break; } if (g.start < gp->start) gp = &g; }
            auto& g = *gp;
            g = Grain {};
            g.on = true; g.start = start; g.srcAbs = speed < 0.0 ? srcAbs - 1.0 : srcAbs; g.speed = speed;
            g.len = std::max (32.0, len); g.gain = gain; g.shape = shape; g.toDelay = toDelay;
            sk::panGains (pan, g.gl, g.gr);
            g.lpC = sk::lpCoef (shape == 2 && toDelay > 0.32 ? 2600.0 : 11000.0, sr);
        }

        double sr = 48000.0;
        Settings st;
        sk::Ring dl, dr, src;
        sk::Shifter shL, shR, shSend;
        sk::Lp1 lpL, lpR, hpL, hpR, sendHp;
        std::array<Throw, 8> throws {};
        std::array<Grain, 24> grains {};
        long long n = 0;
        double fbNow = 0, holdAmt = 0, echoSm = -1, sendHpHz = 700.0, energy = 0;
        bool held = false;
        int voicing = 0;
    };

    //==========================================================================
    // Well: resonant sweeps along the held note's path
    class Well
    {
    public:
        struct Settings { int type = 0; double range = 0.75, res = 0.4, mix = 1.0; bool choirPerk = false; };

        void prepare (double sampleRate) { sr = sampleRate; reset(); }
        void reset()
        {
            svf = {}; for (auto& c : fmt) for (auto& b : c) b.reset();
            on = false; held = false; act = 0; depth = 0; q = 0.707; t = 0; energy = 0;
        }
        void set (const Settings& s) { st = s; }

        void strike (const Gesture& g, double spb)
        {
            on = true; t = 0;
            vel = sk::clampd (g.vel, 0.1, 1.0);
            quality = g.quality;
            voicing = g.voicing;
            sweep = g.holdLen > 0.0 ? sk::clampd (g.holdLen, 0.25 * spb, 8.0 * spb) : 0.5 * spb;
            releaseLen = 0.25 * spb;
            depth = std::max (depth, 0.95 * (0.7 + 0.3 * vel));
            energy = 1.0;
        }
        void setHeld (bool h) { held = h; }

        // path: 0 dark .. 1 bright (the note's shape, or the player's steer)
        void control (int ctlN, double pathNow)
        {
            const double dt = ctlN / sr;
            double want = 0.0, wantAct = 0.0, wantQ = 0.707;
            if (on)
            {
                t += ctlN;
                const double u = t / std::max (1.0, sweep);
                const double dPath = 0.12 + 0.72 * (1.0 - sk::clampd (pathNow, 0.0, 1.0));
                const double swoop = std::exp (-u * 5.0);
                want = dPath + (0.95 - dPath) * swoop;
                wantAct = 1.0;
                const double res = st.res * st.res;
                wantQ = 0.707 + res * 9.0 * (0.5 + 0.5 * vel) * (quality == qPerfect ? 1.25 : 1.0) * (0.6 + 0.4 * swoop) + 0.5 * voicing;
                morph = sk::clampd (pathNow, 0.0, 1.0);
                if (u >= 1.0 && ! held)
                {
                    // the note is over: the filter opens and rings out
                    const double v = (t - sweep) / std::max (1.0, releaseLen);
                    want = dPath * std::max (0.0, 1.0 - v);
                    wantAct = std::max (0.0, 1.0 - v);
                    if (v >= 1.0) on = false;
                }
            }
            const double kD = 1.0 - std::exp (-dt / 0.012);
            depth += (want - depth) * kD;
            act += (wantAct - act) * (1.0 - std::exp (-dt / (wantAct > act ? 0.004 : 0.05)));
            q += (wantQ - q) * kD;
            energy *= std::exp (-dt / 0.5);

            const double spread = voicing >= 2 ? 0.05 : 0.0;
            svf[0].set (sr, sweepCutoff (st.type, st.range, depth - spread), q);
            svf[1].set (sr, sweepCutoff (st.type, st.range, depth + spread), q);

            vowelAmt = voicing == 0 ? 0.0 : (voicing == 1 ? 0.45 : 0.8);
            if (st.choirPerk) vowelAmt = std::min (1.0, vowelAmt + 0.35);
            if (vowelAmt > 0.0 && act > 1e-3)
            {
                // U O A E I, dark to bright
                static const double F[5][3] = { { 325, 700, 2530 }, { 450, 800, 2830 }, { 730, 1090, 2440 }, { 530, 1840, 2480 }, { 270, 2290, 3010 } };
                const double p = morph * 4.0;
                const int i = std::min (3, (int) p);
                const double fr = p - i;
                for (int c = 0; c < 2; ++c)
                {
                    const double det = (c == 1 && st.choirPerk) ? 1.045 : 1.0;
                    for (int f = 0; f < 3; ++f)
                        fmt[(size_t) c][(size_t) f].bandpass (sr, (F[i][f] + (F[i + 1][f] - F[i][f]) * fr) * det, f == 0 ? 7.0 : 9.0);
                }
            }
        }

        inline void process (double& l, double& r)
        {
            if (act < 1e-4) return;
            double y[2] = { l, r };
            for (int c = 0; c < 2; ++c)
            {
                double lp, bp, hp;
                const double x = y[c];
                svf[(size_t) c].process (std::tanh (x * 0.9) / 0.9, lp, bp, hp);
                double o = st.type == 0 ? lp : (st.type == 1 ? bp * svf[(size_t) c].k : hp);
                if (vowelAmt > 0.0)
                {
                    auto& f = fmt[(size_t) c];
                    const double v = f[0].process (x) * 1.0 + f[1].process (x) * 0.7 + f[2].process (x) * 0.4;
                    o += (v * 2.2 - o) * vowelAmt * 0.6;
                }
                y[c] = o;
            }
            const double w = act * st.mix;
            l += (y[0] - l) * w;
            r += (y[1] - r) * w;
        }

        double level() const { return std::min (1.0, act * (0.4 + 0.6 * energy)); }
        double cutoff() const { return sweepCutoff (st.type, st.range, depth); }

    private:
        double sr = 48000.0;
        Settings st;
        std::array<Svf, 2> svf {};
        std::array<std::array<sk::Biquad, 3>, 2> fmt {};
        bool on = false, held = false;
        int quality = qGood, voicing = 0;
        double vel = 1, sweep = 1, releaseLen = 1, t = 0, act = 0, depth = 0, q = 0.707, morph = 0.5, vowelAmt = 0, energy = 0;
    };

    //==========================================================================
    // Brazier: heat
    class Brazier
    {
    public:
        struct Settings { double base = 0, boil = 0.4, cool = 12, tone = 0, mix = 1; bool kilnPerk = false, emberPerk = false; };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            for (auto& c : comb) c.init ((int) (sr * 0.012) + 8);
            inEnv.set (sr, 0.05, 0.4); outEnv.set (sr, 0.05, 0.4);
            reset();
        }
        void reset()
        {
            for (auto& c : comb) c.clear();
            for (auto& p : pops) p.reset();
            popKick.fill (0.0);
            heat = punch = act = 0; makeup = 1; choke = 0; held = false; spits = 0;
            dcX.fill (0); dcY.fill (0); hold.fill (0); holdN.fill (0);
            inEnv.v = outEnv.v = 0;
        }
        void set (const Settings& s)
        {
            if (s.tone != st.tone || ! toneSet)
                for (int c = 0; c < 2; ++c) { lo[(size_t) c].lowShelf (sr, 300.0, -s.tone * 5.0); hi[(size_t) c].highShelf (sr, 3000.0, s.tone * 6.0); }
            toneSet = true;
            st = s;
        }

        void strike (const Gesture& g, double spb)
        {
            const double vel = sk::clampd (g.vel, 0.05, 1.0);
            heat = std::min (1.5, heat + 0.15 * (0.5 + vel) * (g.quality == qPerfect ? 1.3 : (g.quality == qLate ? 0.7 : 1.0)));
            punch = std::max (punch, (0.5 + 0.5 * vel) * qualityGain (g.quality));
            voicing = g.voicing;
            chokeLen = 0.5 * spb;
            if ((g.voicing >= 2 || (st.emberPerk && g.quality == qPerfect))) spits += st.emberPerk && g.quality == qPerfect ? 6 : 2;
        }
        void setHeld (bool h) { held = h; }

        void control (int ctlN, sk::Rng& rng)
        {
            const double dt = ctlN / sr;
            if (held) heat = std::min (1.5, heat + dt * 0.5);
            heat *= std::exp (-dt / std::max (0.5, st.cool * 0.5));
            if (heat < 1e-6) heat = 0.0;
            punch *= std::exp (-dt / 0.09);

            // overheat: it chokes and spits, then settles
            const double over = 1.25 - 0.3 * st.boil;
            if (choke <= 0.0 && heat > over) { choke = 1.0; chokeT = 0.0; spits += 8; }
            if (choke > 0.0)
            {
                chokeT += ctlN;
                if (chokeT >= chokeLen) { choke = 0.0; heat = 0.55; }
            }
            chokeGain += (((choke > 0.0) ? 0.3 : 1.0) - chokeGain) * (1.0 - std::exp (-dt / 0.01));

            tierPos = sk::clampd (heat * 3.0 + (st.kilnPerk ? 1.0 : 0.0), 0.0, 3.0);
            const double db = st.base * 14.0 + heat * 20.0 + punch * 9.0;
            pre = sk::dbToLin (db);
            const double wantAct = (heat > 0.01 || st.base > 0.004 || punch > 0.01) ? 1.0 : 0.0;
            act += (wantAct - act) * (1.0 - std::exp (-dt / (wantAct > act ? 0.004 : 0.15)));
            combD = (4.5 + 2.5 * std::sin (phase)) * 0.001 * sr;
            phase += dt * 3.1; if (phase > sk::twoPi) phase -= sk::twoPi;
            crush = sk::clampd (tierPos - 2.0, 0.0, 1.0);

            if (spits > 0)
            {
                --spits;
                auto& p = pops[(size_t) (popNext % pops.size())];
                const double hz = rng.range (300.0, 1400.0) * (1.0 + heat * 0.5);
                p.set (sr, hz, rng.range (0.015, 0.05), 1.0);
                popKick[(size_t) (popNext % pops.size())] = rng.range (0.4, 1.0) * 0.06 * st.mix * std::sin (sk::twoPi * hz / sr) / std::max (1e-6, p.g);
                ++popNext;
            }
        }

        static inline double tube (double x) { return std::tanh (x + 0.3) - 0.29131261; }
        static inline double fuzz (double x) { return sk::clampd (x * 3.0, -1.0, 1.0) * 0.85 + 0.15 * std::tanh (x * 6.0); }
        static inline double fold (double x) { return sk::sin01 (x * 0.32) * 0.9; }

        inline double shape (double x, int c)
        {
            const int i = std::min (2, (int) tierPos);
            const double f = tierPos - i;
            auto one = [&] (int k)
            {
                switch (k)
                {
                    case 0: return tube (x);
                    case 1: return fuzz (x);
                    case 2: return fold (x);
                    default:
                    {
                        // bitcrush: fewer levels and a held sample rate
                        if (holdN[(size_t) c]-- <= 0) { hold[(size_t) c] = std::tanh (x); holdN[(size_t) c] = (int) (crush * 7.0); }
                        const double lev = std::pow (2.0, 7.0 - 4.0 * crush);
                        return std::round (hold[(size_t) c] * lev) / lev;
                    }
                }
            };
            return f < 1e-6 ? one (i) : one (i) * (1.0 - f) + one (i + 1) * f;
        }

        inline void process (double& l, double& r)
        {
            const double inMono = 0.5 * (l + r);
            const double inRms = inEnv.process (inMono);
            double pp = 0.0;
            for (size_t i = 0; i < pops.size(); ++i) { pp += pops[i].process (popKick[i]); popKick[i] = 0.0; }
            if (act < 1e-4) { outEnv.process (inMono); l += pp; r += pp; return; }
            double y[2] = { l, r };
            const double fb = voicing >= 1 ? 0.35 * std::min (1.0, heat) * (0.4 + 0.6 * st.boil) : 0.0;
            for (int c = 0; c < 2; ++c)
            {
                const double bias = voicing >= 2 ? (c == 0 ? 0.08 : -0.08) : 0.0;
                double x = y[c] * pre + bias;
                if (fb > 0.0) x += comb[(size_t) c].read (combD) * fb;
                double s = shape (x, c);
                comb[(size_t) c].push (std::tanh (s));
                const double d = s - dcX[(size_t) c] + 0.995 * dcY[(size_t) c];
                dcX[(size_t) c] = s; dcY[(size_t) c] = d;
                y[c] = hi[(size_t) c].process (lo[(size_t) c].process (d));
            }
            const double outRms = outEnv.process (0.5 * (y[0] + y[1]));
            const double want = sk::clampd (inRms / std::max (1e-5, outRms), 0.15, 1.5);
            makeup += (want - makeup) * 0.0005;
            const double w = act * st.mix;
            l += (y[0] * makeup * chokeGain - l) * w + pp;
            r += (y[1] * makeup * chokeGain - r) * w + pp;
        }

        double heatNow() const { return heat; }
        int tier() const { return std::min (3, (int) (tierPos + 0.5)); }
        bool choking() const { return choke > 0.0; }
        double level() const { return std::min (1.0, act * (0.3 + 0.7 * std::min (1.0, heat + punch * 0.5))); }

    private:
        double sr = 48000.0;
        Settings st;
        bool toneSet = false, held = false;
        std::array<sk::Ring, 2> comb;
        std::array<sk::Biquad, 2> lo, hi;
        std::array<sk::Resonator, 8> pops;
        std::array<double, 8> popKick {};
        std::array<double, 2> dcX {}, dcY {}, hold {};
        std::array<int, 2> holdN {};
        sk::Env inEnv, outEnv;
        int voicing = 0, spits = 0, popNext = 0;
        double heat = 0, punch = 0, act = 0, makeup = 1, pre = 1, tierPos = 0, crush = 0;
        double choke = 0, chokeT = 0, chokeLen = 24000, chokeGain = 1, combD = 300, phase = 0;
    };

    //==========================================================================
    // Bones: stutters and runes
    class Bones
    {
    public:
        enum Rune { runeNone = 0, runeReverse, runeRatchet, runeTapeStop, runePitchDive };
        struct Settings { double smoothMs = 3.0, mix = 1.0; bool doublePerk = false; };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            ringL.init ((int) (sr * 9.0)); ringR.init ((int) (sr * 9.0));
            reset();
        }
        void reset()
        {
            ringL.clear(); ringR.clear();
            cast = Cast {}; n = 0; xf = 0; count = 0; lastRune = runeNone; held = false; energy = 0;
        }
        void set (const Settings& s) { st = s; smooth = std::max (8.0, s.smoothMs * 0.001 * sr); }

        // a strike: a stutter of the hit, and the third in a row casts a rune
        void strike (const Gesture& g, double spb)
        {
            const double barS = 4.0 * spb;
            if (count > 0 && (double) (n - times[(size_t) (count - 1)]) > barS) count = 0;
            times[(size_t) count] = n; quals[(size_t) count] = g.quality;
            ++count;
            energy = 1.0;
            if (count >= 3)
            {
                const double i1 = (double) (times[1] - times[0]), i2 = (double) (times[2] - times[1]);
                const double ratio = i2 / std::max (1.0, i1);
                int k;
                if (ratio < 0.72) k = runeRatchet;
                else if (ratio > 1.38) k = runeTapeStop;
                else if (quals[0] == qPerfect && quals[1] == qPerfect && quals[2] == qPerfect) k = runePitchDive;
                else k = runeReverse;
                count = 0;
                startRune (k, g.voicing, spb);
                return;
            }
            if (cast.kind >= cRune && cast.on) return;   // a rune is playing: let it
            startStab (g, spb);
        }

        void setHeld (bool h, double spb)
        {
            if (h && ! held && cast.on && cast.kind == cStab)
            {
                // freeze the slice that is playing
                cast.kind = cFreeze;
                cast.pos = 0;
                cast.slice = std::max (64.0, (voicing >= 1 ? 0.25 : 0.125) * spb);
            }
            if (! h && held && cast.on && cast.kind == cFreeze) cast.len = (double) cast.pos + smooth * 2.0;   // let it go
            held = h;
        }

        void missed() { count = 0; }

        void control (int ctlN) { energy *= std::exp (-ctlN / (0.45 * sr)); }

        inline void process (double& l, double& r)
        {
            ringL.push (l); ringR.push (r);
            double wl = l, wr = r, target = 0.0;
            if (cast.on)
            {
                double g = 1.0, src = 0.0;
                wetPos (src, g);
                double ago = (double) n - src;
                ago = sk::clampd (ago, 0.0, ringL.size - 2.0);
                if (ago < 1.0 && ago != std::floor (ago)) ago = 1.0;
                wl = ringL.read (ago) * g; wr = ringR.read (ago) * g;
                if (cast.drive) { wl = std::tanh (wl * 2.2) * 0.6; wr = std::tanh (wr * 2.2) * 0.6; }
                target = 1.0;
                if ((double) ++cast.pos >= cast.len)
                {
                    if (cast.again && cast.kind >= cRune)
                    {
                        // Double Cast: once more, from a fresh slice
                        cast.again = false;
                        cast.start = n + 1;
                        cast.pos = 0; cast.head = 0;
                    }
                    else cast.on = false;
                }
            }
            xf += (target - xf) * (1.0 / smooth);
            const double w = xf * st.mix;
            l += (wl - l) * w;
            r += (wr - r) * w;
            ++n;
        }

        int strikesTowardRune() const { return count; }
        int lastRuneCast() const { return lastRune; }
        int runePlaying() const { return cast.on && cast.kind >= cRune ? cast.kind - cRune + 1 : 0; }
        bool freezing() const { return cast.on && cast.kind == cFreeze; }
        double level() const { return std::min (1.0, xf * (0.4 + 0.6 * energy)); }

    private:
        enum Kind { cStab = 0, cFreeze, cRune };   // cRune + (rune - 1)
        struct Seg { double at = 0, len = 0; bool rev = false; };
        struct Cast
        {
            bool on = false, again = false, drive = false;
            int kind = cStab, nSeg = 0;
            long long start = 0, pos = 0;
            double slice = 1000, len = 1000, head = 0;
            std::array<Seg, 6> seg {};
        };

        void startStab (const Gesture& g, double spb)
        {
            voicing = g.voicing;
            const double s = std::max (64.0, 0.25 * spb * (g.quality == qPerfect ? 1.0 : 0.5) * (g.vel > 0.6 ? 1.0 : 0.75));
            Cast c;
            c.on = true; c.kind = cStab; c.start = n; c.slice = s;
            double lens[6]; bool rev[6] = {}; int k;
            if (g.voicing == 0)      { lens[0] = s; lens[1] = s; k = 2; }
            else if (g.voicing == 1) { lens[0] = s; lens[1] = s; lens[2] = s; rev[2] = true; k = 3; }
            else { lens[0] = s; lens[1] = s; lens[2] = s * 0.5; lens[3] = s * 0.5; lens[4] = s * 0.25; lens[5] = s * 0.25; k = 6; }
            double at = 0;
            for (int i = 0; i < k; ++i) { c.seg[(size_t) i] = { at, lens[i], rev[i] }; at += lens[i]; }
            c.nSeg = k; c.len = at;
            cast = c;
        }

        void startRune (int rune, int v, double spb)
        {
            voicing = v;
            lastRune = rune;
            Cast c;
            c.on = true; c.kind = cRune + rune - 1; c.start = n;
            c.len = (v == 0 ? 1.0 : 2.0) * spb;
            c.again = st.doublePerk;
            c.drive = v >= 2;
            switch (rune)
            {
                case runeReverse:  c.slice = (v == 0 ? 0.5 : 1.0) * spb; break;
                case runeRatchet:  c.slice = 0.25 * spb; break;
                default:           c.slice = c.len; break;
            }
            c.slice = std::min (c.slice, ringL.size * 0.4);
            cast = c;
        }

        // where the wet reads from (absolute sample) and its gain
        inline void wetPos (double& src, double& g)
        {
            const double pos = (double) cast.pos;
            auto edge = [&] (double k, double len) { return std::max (0.0, std::min (1.0, std::min (k, len - 1.0 - k) / smooth)); };
            switch (cast.kind)
            {
                case cStab:
                {
                    int i = 0;
                    while (i + 1 < cast.nSeg && pos >= cast.seg[(size_t) (i + 1)].at) ++i;
                    const auto& s = cast.seg[(size_t) i];
                    const double k = pos - s.at;
                    src = (double) cast.start + (s.rev ? s.len - 1.0 - k : k);
                    g = i == 0 ? 1.0 : edge (k, s.len);
                    if (s.rev && (double) cast.start + s.len - 1.0 > (double) n) src = (double) n;   // not written yet: stay live
                    break;
                }
                case cFreeze:
                {
                    const double k = std::fmod (pos, cast.slice);
                    src = (double) cast.start + k;
                    g = edge (k, cast.slice);
                    break;
                }
                case cRune + runeReverse - 1:
                {
                    const double k = std::fmod (pos, cast.slice);
                    src = (double) cast.start - 1.0 - k;
                    g = edge (k, cast.slice);
                    break;
                }
                case cRune + runeRatchet - 1:
                {
                    const double segLen = cast.len / 4.0;
                    const int si = std::min (3, (int) (pos / segLen));
                    const double slice = std::max (32.0, cast.slice / (double) (1 << si));
                    const double k = std::fmod (pos - si * segLen, slice);
                    src = (double) cast.start + k;
                    g = (pos < slice) ? 1.0 : edge (k, slice);
                    break;
                }
                case cRune + runeTapeStop - 1:
                {
                    const double p = pos / cast.len;
                    cast.head += std::pow (std::max (0.0, 1.0 - p), 1.6);
                    src = (double) cast.start + cast.head;
                    g = std::min (1.0, (1.0 - p) * 8.0);
                    break;
                }
                default:   // pitch dive
                {
                    const double p = pos / cast.len;
                    cast.head += std::pow (2.0, -3.0 * p);
                    src = (double) cast.start + cast.head;
                    g = p < 0.85 ? 1.0 : std::max (0.0, (1.0 - p) / 0.15);
                    break;
                }
            }
            if (src > (double) n) src = (double) n;
        }

        double sr = 48000.0, smooth = 144.0, xf = 0, energy = 0;
        Settings st;
        sk::Ring ringL, ringR;
        Cast cast;
        long long n = 0;
        std::array<long long, 3> times {};
        std::array<int, 3> quals {};
        int count = 0, lastRune = runeNone, voicing = 0;
        bool held = false;
    };

    //==========================================================================
    // The Hungering Rune: the ??? boss (and the Rune perk)
    class RuneVoice
    {
    public:
        struct Settings { double eat = 0.6, mix = 1.0; };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            ringL.init ((int) (sr * 4.0)); ringR.init ((int) (sr * 4.0));
            for (auto& w : wow) w.init ((int) (sr * 0.03) + 8);
            for (auto& s : growl) { s.setWindow (0.08 * sr); s.setCents (-1200.0); }
            for (auto& s : drone) { s.setWindow (0.15 * sr); s.setCents (-2400.0); }
            reset();
        }
        void reset()
        {
            ringL.clear(); ringR.clear(); for (auto& w : wow) w.clear();
            for (auto& b : bites) b.on = false;
            awake = false; act = hungerSm = tierSm = 0; hunger = tier = 0; devour = -1;
            for (int c = 0; c < 2; ++c) lp1[(size_t) c].s = lp2[(size_t) c].s = dlp[(size_t) c].s = 0;
        }
        void set (const Settings& s) { st = s; }

        void bite (double vel, double spb)
        {
            for (auto& b : bites)
                if (! b.on) { b = {}; b.on = true; b.len = std::max (256, (int) (0.25 * spb * (0.6 + 0.4 * vel))); return; }
        }
        void setState (bool isAwake, double hungerNow, double tierNow) { awake = isAwake; hunger = hungerNow; tier = tierNow; }
        void devourNow() { devour = 0; }

        void control (int ctlN)
        {
            const double dt = ctlN / sr;
            const bool alive = awake || devour >= 0;
            act += ((alive ? 1.0 : 0.0) - act) * (1.0 - std::exp (-dt / (alive ? 0.05 : 0.6)));
            const double k = 1.0 - std::exp (-dt / 0.08);
            hungerSm += ((alive ? hunger : 0.0) - hungerSm) * k;
            tierSm += (tier - tierSm) * k;
            const double eat = hungerSm * st.eat;
            lpC = sk::lpCoef (18000.0 * std::pow (260.0 / 18000.0, eat), sr);
            wowPh += dt * (0.4 + 1.6 * eat); if (wowPh >= 1.0) wowPh -= 1.0;
            dlpC = sk::lpCoef (220.0, sr);
        }

        inline void process (double& l, double& r)
        {
            ringL.push (l); ringR.push (r);
            bool anyBite = false;
            for (const auto& b : bites) if (b.on) { anyBite = true; break; }
            if (act < 1e-4 && tierSm < 1e-4 && ! anyBite && devour < 0) return;

            const double dry[2] = { l, r };
            double y[2] = { l, r };
            const double g = 1.0 + 4.0 * tierSm;
            for (int c = 0; c < 2; ++c)
            {
                const double gr = growl[(size_t) c].process (c == 0 ? ringL : ringR, 1.0) * tierSm * 0.9;
                y[c] = std::tanh ((y[c] + gr) * g) / (0.6 + 0.4 * g);
            }
            double duck = 0.0, bl = 0.0, br = 0.0;
            for (auto& b : bites)
            {
                if (! b.on) continue;
                const double u = (double) b.n / b.len;
                b.head += 1.0 - 0.45 * u * u;
                const double ago = std::max (1.0, (double) b.n - b.head);
                const double env = std::min (1.0, b.n / 64.0) * (u > 0.75 ? (1.0 - u) / 0.25 : 1.0);
                bl += ringL.read (ago) * env * 1.2;
                br += ringR.read (ago) * env * 1.2;
                duck = std::max (duck, env);
                if (++b.n >= b.len) b.on = false;
            }
            y[0] = y[0] * (1.0 - 0.8 * duck) + std::tanh (bl * g) / (0.6 + 0.4 * g);
            y[1] = y[1] * (1.0 - 0.8 * duck) + std::tanh (br * g) / (0.6 + 0.4 * g);
            const double eat = hungerSm * st.eat;
            for (int c = 0; c < 2; ++c)
            {
                wow[(size_t) c].push (y[c]);
                if (eat > 0.002)
                    y[c] = wow[(size_t) c].read ((3.0 + 9.0 * eat * (0.5 + 0.5 * sk::sin01 (wowPh + c * 0.13))) * 0.001 * sr);
                lp1[(size_t) c].c = lpC; lp2[(size_t) c].c = lpC;
                y[c] = lp2[(size_t) c].process (lp1[(size_t) c].process (y[c])) * (1.0 - 0.45 * eat);
            }
            if (devour >= 0)
            {
                const double t = devour / sr;
                const double dv = t < 0.25 ? t / 0.25 : (t < 1.8 ? 1.0 : std::max (0.0, 1.0 - (t - 1.8) / 1.2));
                for (int c = 0; c < 2; ++c)
                {
                    double d = drone[(size_t) c].process (c == 0 ? ringL : ringR, 1.0);
                    dlp[(size_t) c].c = dlpC;
                    d = std::tanh (dlp[(size_t) c].process (d) * 3.0);
                    y[c] = y[c] * (1.0 - dv) + d * dv * 0.8;
                }
                if (++devour > (long long) (3.0 * sr)) devour = -1;
            }
            const double w = st.mix * std::max (std::max (act, std::min (1.0, tierSm * 2.0)), anyBite ? 1.0 : 0.0);
            l = dry[0] + (y[0] - dry[0]) * w;
            r = dry[1] + (y[1] - dry[1]) * w;
        }

        bool devouring() const { return devour >= 0; }

    private:
        struct Bite { bool on = false; int n = 0, len = 1; double head = 0; };
        double sr = 48000.0;
        Settings st;
        sk::Ring ringL, ringR;
        std::array<sk::Ring, 2> wow;
        std::array<sk::Shifter, 2> growl, drone;
        std::array<sk::Lp1, 2> lp1, lp2, dlp;
        std::array<Bite, 8> bites {};
        bool awake = false;
        long long devour = -1;
        double act = 0, hunger = 0, tier = 0, hungerSm = 0, tierSm = 0, lpC = 0, dlpC = 0.97, wowPh = 0;
    };

    //==========================================================================
    // Fury: what the streak adds to the whole sound, the Fall, and the Tone.
    class Fury
    {
    public:
        struct Settings { bool width = true, bloom = true, drive = true, halo = true, ascension = true, fall = true; double toneMove = 0.5; };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            verb.prepare (sr, 2.5, 777u);
            verb.set (1.6, 2.8, 6500.0, 1.0);
            haloRing.init ((int) (sr * 0.2));
            halo.setWindow (0.05 * sr); halo.setCents (1200.0);
            fallL.init ((int) (sr * 1.5)); fallR.init ((int) (sr * 1.5));
            reset();
        }
        void reset()
        {
            verb.reset(); haloRing.clear(); fallL.clear(); fallR.clear();
            tier = 1; widthSm = 1; bloomEnv = 0; bloomGate = driveGate = haloGate = 0; asc = 0;
            falling = false; fallPos = 0; fallHead = 0; fallBack = 1; tone = 0; toneSm = 0; tLp[0].s = tLp[1].s = 0;
            dHp[0].s = dHp[1].s = 0; hHp.s = 0;
        }
        void set (const Settings& s) { st = s; }
        void setTier (int t) { tier = std::max (1, std::min (8, t)); }
        void setAscension (bool on) { ascOn = on; }

        void strike (double vel, int quality)
        {
            bloomEnv = std::max (bloomEnv, (0.5 + 0.5 * vel) * qualityGain (quality));
            if (quality == qPerfect) tone = std::min (0.5, tone + 0.08 * st.toneMove * 2.0);
        }
        void miss() { tone = std::max (-0.7, tone - 0.12 * st.toneMove * 2.0); }

        // the streak broke: the sound falls (a short tape stop) before it resets
        void fall (double spb)
        {
            if (! st.fall || falling) return;
            falling = true; fallPos = 0; fallHead = 0;
            fallLen = std::min (0.45 * sr, 0.5 * spb);
        }

        void control (int ctlN)
        {
            const double dt = ctlN / sr;
            const double k = 1.0 - std::exp (-dt / 0.15);
            const double wantW = st.width && tier >= 2 ? 1.0 + 0.1 * (tier - 1) : 1.0;
            widthSm += (wantW - widthSm) * k;
            bloomGate += (((st.bloom && tier >= 3) || ascOn ? 1.0 : 0.0) - bloomGate) * k;
            driveGate += ((st.drive && tier >= 4 ? 0.12 + 0.04 * (tier - 4) : 0.0) - driveGate) * k;
            haloGate += ((st.halo && tier >= 6 ? 0.14 : 0.0) + (ascOn && st.ascension ? 0.14 : 0.0) - haloGate) * k;
            asc += ((ascOn && st.ascension ? 1.0 : 0.0) - asc) * k;
            bloomEnv *= std::exp (-dt / (0.25 + 0.35 * asc));
            tone *= std::exp (-dt / 6.0);
            toneSm += (tone * st.toneMove * 2.0 - toneSm) * (1.0 - std::exp (-dt / 0.2));
            tLp[0].c = tLp[1].c = sk::lpCoef (900.0, sr);
            dHp[0].c = dHp[1].c = sk::lpCoef (120.0, sr);
            hHp.c = sk::lpCoef (300.0, sr);
        }

        inline void process (double& l, double& r)
        {
            // tone tilt around 900 Hz
            if (std::abs (toneSm) > 1e-4)
            {
                const double a = tLp[0].process (l), b = tLp[1].process (r);
                l = a + (l - a) * (1.0 + toneSm);
                r = b + (r - b) * (1.0 + toneSm);
            }
            // width
            if (std::abs (widthSm - 1.0) > 1e-4)
            {
                const double m = 0.5 * (l + r), s = 0.5 * (l - r) * widthSm;
                l = m + s; r = m - s;
            }
            // parallel drive
            if (driveGate > 1e-4)
            {
                const double hl = l - dHp[0].process (l), hr = r - dHp[1].process (r);
                l += std::tanh (hl * 3.5) * driveGate;
                r += std::tanh (hr * 3.5) * driveGate;
            }
            const double mono = 0.5 * (l + r);
            // octave halo
            haloRing.push (mono);
            if (haloGate > 1e-4)
            {
                double h = halo.process (haloRing, 1.0);
                h -= hHp.process (h);
                l += h * haloGate; r += h * haloGate;
            }
            // reverb bloom on strikes
            if (bloomGate > 1e-4)
            {
                double vl, vr;
                verb.process (mono * bloomEnv * bloomGate * (0.6 + 0.6 * asc), vl, vr);
                l += vl * 0.5; r += vr * 0.5;
            }
            // the Fall
            fallL.push (l); fallR.push (r);
            if (falling)
            {
                const double p = fallPos / fallLen;
                fallHead += std::pow (std::max (0.0, 1.0 - p), 2.0);
                const double ago = std::min ((double) fallL.size - 4.0, std::max (0.0, fallPos - fallHead));
                const double g = std::min (1.0, (1.0 - p) * 6.0);
                l = fallL.read (ago) * g; r = fallR.read (ago) * g;
                if (++fallPos >= fallLen) { falling = false; fallBack = 0.0; }
            }
            else if (fallBack < 1.0)
            {
                fallBack = std::min (1.0, fallBack + 1.0 / (0.03 * sr));
                l *= fallBack; r *= fallBack;
            }
        }

        bool isFalling() const { return falling; }
        double toneNow() const { return toneSm; }

    private:
        double sr = 48000.0;
        Settings st;
        sk::Fdn8 verb;
        sk::Ring haloRing, fallL, fallR;
        sk::Shifter halo;
        std::array<sk::Lp1, 2> tLp, dHp;
        sk::Lp1 hHp;
        int tier = 1;
        bool ascOn = false, falling = false;
        double widthSm = 1, bloomEnv = 0, bloomGate = 0, driveGate = 0, haloGate = 0, asc = 0;
        double fallPos = 0, fallLen = 1, fallHead = 0, fallBack = 1, tone = 0, toneSm = 0;
    };
}
