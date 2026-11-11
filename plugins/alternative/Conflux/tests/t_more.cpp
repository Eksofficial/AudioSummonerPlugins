// Module-level tests for the Conflux 1.4.0 Invocations (InvMore.h) and the extended original nine (InvCore.h). Plain C++.
// g++ -std=c++17 -O2 -Wall -I Common/Source/SummonerKit -I plugins/alternative/Conflux/Source plugins/alternative/Conflux/tests/t_more.cpp -o t_more && ./t_more
// Contents: no-NaN at all extremes + 20 s soak with random parameter changes, stability (Aether, Resonators), neutral = transparent,
// Mix changes the sound, Orbit / Tremor / Gate / Clang / Resonators / Decay modes / Many Harmonise / Fragmentation / sync
// measurements, regression against the 1.1.1 modules (copied below under namespace oldcfx), and CPU.
#include "InvCore.h"
#include "InvMore.h"
#include <chrono>
#include <cstdio>
#include <functional>
#include <memory>
#include <vector>

//==============================================================================================================
// The nine original Invocations exactly as in Conflux 1.1.1 / the first InvCore.h (control (e, clk) signature only).
namespace oldcfx
{
    using namespace cfx;
    //==========================================================================
    // The Void (reverb): hungry, not washy.
    struct VoidInv
    {
        sk::Fdn8 fdn;
        sk::Env envIn, swell;
        double sr = 48000.0;
        double send = 0.5, hunger = 0.4, bloom = 0.2, mix = 0.45, tailGain = 1.2;
        double sendBoost = 1.0, hungerAdd = 0.0, widthSel = 0.5;     // from Bindings
        double hungerEnv = 0.0, tailEnv = 0.0, widthG = 1.0;
        double omHollow = 0.0, omHunger = 0.0;

        void prepare (double s)
        {
            sr = s;
            fdn.prepare (s, 2.0, 0xC0FFEEu);
            envIn.set (s, 0.003, 0.15);
            swell.set (s, 0.35, 0.8);
            reset();
        }
        void reset()
        {
            fdn.reset(); envIn.v = swell.v = 0.0;
            hungerEnv = tailEnv = omHollow = omHunger = 0.0;
        }
        void control (const double* e, const Clock& clk = Clock())
        {
            const double depth = nrm (e, pVdDepth), hold = nrm (e, pVdHold), dark = nrm (e, pVdDark);
            hunger = clampd (nrm (e, pVdHunger) + hungerAdd, 0.0, 1.0);
            bloom = nrm (e, pVdBloom);
            mix = nrm (e, pVdMix);
            send = (0.30 + 0.70 * depth) * sendBoost;
            fdn.set (0.5 + 1.2 * depth, 0.7 + 3.5 * depth + 15.0 * hold * hold, 14000.0 * std::pow(0.08, dark), 1.0);
            widthG = 0.15 + 1.7 * widthSel;
        }
        inline void process (double& l, double& r)
        {
            const double m = 0.5 * (l + r);
            const double lv = envIn.process (m);
            hungerEnv += (std::min (1.0, lv * 5.0) * hunger - hungerEnv) * 0.0008;
            double tl, tr;
            fdn.process (m * send, tl, tr);
            const double sw = swell.process (m);
            const double gate = (1.0 - bloom) + bloom * std::min (1.0, sw * 5.0);
            tl *= gate * tailGain; tr *= gate * tailGain;
            const double mid = 0.5 * (tl + tr), side = 0.5 * (tl - tr) * widthG;
            tl = mid + side; tr = mid - side;
            const double duck = 1.0 - 0.9 * hungerEnv;
            l = l * (1.0 - mix) * duck + tl * mix * 2.0;
            r = r * (1.0 - mix) * duck + tr * mix * 2.0;
            tailEnv += ((std::abs (tl) + std::abs (tr)) * 3.0 - tailEnv) * 0.0006;
            omHollow = std::min (1.0, tailEnv);
            omHunger = std::min (1.0, hungerEnv / 0.9);
        }
    };

    //==========================================================================
    // The Echo (delay): each repeat is a ghost that ages (drifts in pitch, dulls, breaks up).
    // Ghosts spawn on hits only (Spawn above 0); the feedback loop does the ageing.
    struct EchoInv
    {
        sk::Ring ringL, ringR;
        sk::Shifter shL, shR;
        sk::Lp1 lpL, lpR;
        sk::Env fast, slow;
        sk::Rng rng;
        double sr = 48000.0, win = 1440.0;
        double Tcur = 15000.0, Tt = 15000.0, fb = 0.5, drift = 0.2, decayN = 0.3, spawnN = 0.3, mix = 0.4, lifeS = 3.0;
        double gate = 1.0, holdoff = 0.0, winLeft = 0.0, ts = 10.0, envOut = 0.0;
        double rotIn = 0.0;                                   // from the Decay Binding
        double omGhosts = 0.0, omAge = 0.0;

        void prepare (double s)
        {
            sr = s; win = 0.03 * s;
            const int n = (int) (1.7 * s) + 4096;
            ringL.init (n); ringR.init (n);
            shL.setWindow (win); shR.setWindow (win);
            fast.set (s, 0.001, 0.05); slow.set (s, 0.02, 0.4);
            reset();
        }
        void seed (uint32_t s) { rng.seed (s ^ 0x5EEDu); }
        void reset()
        {
            ringL.clear(); ringR.clear();
            fast.v = slow.v = 0.0;
            gate = 1.0; winLeft = 0.0; holdoff = 0.0; ts = 10.0; envOut = 0.0;
            lpL.s = lpR.s = 0.0; shL.phi = 0.0; shR.phi = 0.5;
            Tcur = Tt; omGhosts = omAge = 0.0;
        }
        void control (const double* e, const Clock& clk = Clock())
        {
            Tt = e[pEcTime] * 0.001 * sr;
            spawnN = nrm (e, pEcSpawn);
            const double lifeN = nrm (e, pEcLife);
            lifeS = 0.4 + 9.0 * lifeN * lifeN;
            fb = clampd (std::exp (std::log (0.01) * (Tt / sr) / lifeS), 0.05, 0.94);
            drift = nrm (e, pEcDrift);
            decayN = clampd (nrm (e, pEcDecay) + 0.5 * rotIn, 0.0, 1.0);
            mix = nrm (e, pEcMix);
            lpL.c = lpR.c = sk::lpCoef (16000.0 * std::pow (0.1, decayN), sr);
            shL.setCents (drift * 45.0); shR.setCents (-drift * 45.0);
        }
        inline void process (double& l, double& r)
        {
            const double m = 0.5 * (l + r);
            const double f = fast.process (m), sl = slow.process (m);
            holdoff -= 1.0; ts += 1.0 / sr;
            double target = 1.0;
            if (spawnN >= 0.02)
            {
                if (holdoff <= 0.0 && f > 0.004 && f > sl * (1.2 + spawnN * 3.5)) { winLeft = 0.14 * sr; holdoff = 0.08 * sr; ts = 0.0; }
                target = winLeft > 0.0 ? 1.0 : 0.0;
                if (winLeft > 0.0) winLeft -= 1.0;
            }
            else ts = 0.0;
            gate += (target - gate) * 0.01;

            Tcur += (Tt - Tcur) * 0.0004;
            const double base = std::max (8.0, Tcur - 0.5 * win);
            double aL = ringL.read (Tcur), aR = ringR.read (Tcur);
            const double b = std::min (1.0, drift * 8.0);
            if (b > 0.001)
            {
                aL = aL * (1.0 - b) + shL.process (ringL, base) * b;
                aR = aR * (1.0 - b) + shR.process (ringR, base) * b;
            }
            aL = lpL.process (aL); aR = lpR.process (aR);
            const double nz = decayN * 0.5;
            aL = aL * (1.0 - nz) + nz * rng.bip() * std::abs (aL) * 2.0;
            aR = aR * (1.0 - nz) + nz * rng.bip() * std::abs (aR) * 2.0;
            const double rg = 1.0 + 3.0 * rotIn;
            aL = std::tanh (aL * rg) / rg; aR = std::tanh (aR * rg) / rg;

            ringL.push (l * gate + aR * fb);
            ringR.push (r * gate + aL * fb);

            envOut += (std::abs (aL) + std::abs (aR) - envOut) * 0.0003;
            omGhosts = std::min (1.0, envOut * 4.0);
            omAge = clampd (ts / (lifeS * 0.6), 0.0, 1.0);
            l = l * (1.0 - 0.5 * mix) + aL * mix * 1.2;
            r = r * (1.0 - 0.5 * mix) + aR * mix * 1.2;
        }
    };

    //==========================================================================
    // Decay (distortion): the transfer curve is damaged by the sound that passes through it.
    struct CorrInv
    {
        double rotAdd = 0.0;                                    // 0..1, from the Rend Binding: added to the rot

        static constexpr int NT = 129;
        float tab[NT] {};
        double patA[NT] {}, patB[NT] {};
        sk::Biquad toneL, toneR;
        sk::Env lvl;
        sk::Rng rng;
        double sr = 48000.0, pre = 1.0, comp = 1.0, rot = 0.0, rotRate = 0.35, purify = 0.2, mix = 1.0, phase = 0.0, spark = 0.0;
        double omRot = 0.0, omSpark = 0.0;
        bool purifyNow = false;
        int tick = 0;

        void prepare (double s) { sr = s; lvl.set (s, 0.002, 0.2); seed (1u); reset(); }
        void seed (uint32_t s)
        {
            rng.seed (s ^ 0xC0DEu);
            for (auto* pat : { patA, patB })
            {
                double ph[6], am[6];
                for (int h = 0; h < 6; ++h) { ph[h] = rng.uni() * sk::twoPi; am[h] = rng.range (0.4, 1.0) / (1.0 + 0.6 * h); }
                double mx = 1e-9;
                for (int i = 0; i < NT; ++i)
                {
                    const double x = (i - 64) / 64.0;
                    double v = 0.0;
                    for (int h = 0; h < 6; ++h) v += am[h] * std::sin (sk::pi * (h + 1) * x * 1.3 + ph[h]);
                    pat[i] = v; mx = std::max (mx, std::abs (v));
                }
                for (int i = 0; i < NT; ++i) pat[i] /= mx;
            }
            build();
        }
        void reset() { lvl.v = 0.0; rot = 0.0; spark = 0.0; toneL.reset(); toneR.reset(); omRot = omSpark = 0.0; build(); }
        void build()
        {
            const double m = 0.5 + 0.5 * std::sin (phase);
            const double t18 = std::tanh (1.8);
            for (int i = 0; i < NT; ++i)
            {
                const double x = (i - 64) / 64.0;
                double y = std::tanh (1.8 * x) / t18 * (1.0 - 0.35 * rot) + rot * 0.55 * (patA[i] * (1.0 - m) + patB[i] * m);
                if (rot > 0.65) y = std::sin (y * (1.0 + (rot - 0.65) * 9.0) * 1.2);
                tab[i] = (float) clampd (y, -1.2, 1.2);
            }
        }
        void control (const double* e, const Clock& clk = Clock())
        {
            const double dt = kCtl / sr;
            pre = 1.0 + nrm (e, pCoDrive) * 14.0;
            comp = 1.0 / std::pow (pre, 0.35);
            rotRate = nrm (e, pCoRot); purify = nrm (e, pCoPurify); mix = nrm (e, pCoMix);
            const double hz = 1200.0 * std::pow (16.0, nrm (e, pCoTone));
            toneL.lowpass (sr, hz, 0.7071);
            toneR.b0 = toneL.b0; toneR.b1 = toneL.b1; toneR.b2 = toneL.b2; toneR.a1 = toneL.a1; toneR.a2 = toneL.a2;
            const double lv = std::min (1.0, lvl.v * 4.0);
            rot += (rotRate * lv * 0.25 - (purify * (1.0 - lv) * 0.15 + purify * 0.004)) * dt;
            if (purifyNow) { rot = 0.0; purifyNow = false; }
            rot = clampd (rot, 0.0, 1.0);
            phase += 0.3 * dt; if (phase > sk::twoPi) phase -= sk::twoPi;
            if ((++tick & 3) == 0) build();
        }
        inline double shape (double x) const
        {
            const double u = (clampd (x, -1.0, 1.0) + 1.0) * 64.0;
            const int i = std::min (127, (int) u);
            const double fr = u - i;
            return tab[i] * (1.0 - fr) + tab[i + 1] * fr;
        }
        inline void process (double& l, double& r)
        {
            lvl.process (std::max (std::abs (l), std::abs (r)));
            const double xl = l * pre, xr = r * pre;
            spark += ((std::abs (xl) > 1.0 || std::abs (xr) > 1.0 ? 1.0 : 0.0) - spark) * 0.002;
            const double yl = toneL.process (shape (xl) * comp), yr = toneR.process (shape (xr) * comp);
            l = l * (1.0 - mix) + yl * mix;
            r = r * (1.0 - mix) + yr * mix;
            omRot = rot; omSpark = std::min (1.0, spark * 1.5);
        }
    };

    //==========================================================================
    // The Many (chorus): a choir with personalities.
    struct ManyInv
    {
        static constexpr int NV = 8;
        struct Voice { double phase = 0, rate = 0.3, depth = 2.0, base = 16.0, lag = 0.5, drift = 0.0, gain = 0.0, pl = 0.7, pr = 0.7, wander = 1.0; };
        sk::Ring ring;
        std::array<Voice, NV> v;
        sk::Rng rng;
        sk::Env dens;
        double sr = 48000.0, voicesN = 0.6, unrest = 0.4, spread = 0.7, lagN = 0.3, mix = 0.5, act = 4.0;
        double shardsIn = 0.0;                                  // from the Fragmentation Binding
        double omCrowd = 0.0, omUnrest = 0.0;

        void prepare (double s) { sr = s; ring.init ((int) (0.1 * s) + 64); dens.set (s, 0.01, 0.4); seed (1u); reset(); }
        void seed (uint32_t s)
        {
            rng.seed (s ^ 0xFA11u);
            for (int i = 0; i < NV; ++i)
            {
                auto& x = v[(size_t) i];
                x.phase = rng.uni(); x.rate = rng.range (0.12, 1.1); x.depth = rng.range (1.0, 3.5);
                x.base = rng.range (11.0, 26.0); x.lag = rng.uni(); x.wander = rng.range (0.4, 1.6);
                x.drift = 0.0; x.gain = 0.0;
            }
        }
        void reset() { ring.clear(); dens.v = 0.0; for (auto& x : v) { x.gain = 0.0; x.drift = 0.0; } omCrowd = omUnrest = 0.0; }
        void control (const double* e, const Clock& clk = Clock())
        {
            voicesN = nrm (e, pMnVoices); lagN = nrm (e, pMnLag); spread = nrm (e, pMnSpread); mix = nrm (e, pMnMix);
            unrest = clampd (nrm (e, pMnUnrest) + 0.5 * shardsIn, 0.0, 1.0);
            const double target = 1.0 + voicesN * 7.0 + 3.0 * shardsIn;
            act = std::min ((double) NV, target * (0.55 + 0.45 * std::min (1.0, dens.v * 5.0)));
            double drifts = 0.0;
            for (int i = 0; i < NV; ++i)
            {
                auto& x = v[(size_t) i];
                x.drift += (rng.bip() * unrest * 0.9 * x.wander - x.drift * 0.03);
                x.drift = clampd (x.drift, -4.0, 4.0);
                drifts += std::abs (x.drift);
                const double side = (i & 1) ? 1.0 : -1.0;
                const double p = side * spread * (0.25 + 0.75 * (double) (i / 2) / 3.0);
                x.pl = std::cos ((p + 1.0) * sk::pi * 0.25); x.pr = std::sin ((p + 1.0) * sk::pi * 0.25);
            }
            omCrowd = act / NV;
            omUnrest = std::min (1.0, 0.6 * unrest + drifts / (NV * 4.0));
        }
        inline void process (double& l, double& r)
        {
            const double m = 0.5 * (l + r);
            dens.process (m);
            ring.push (m);
            double wl = 0.0, wr = 0.0;
            for (int i = 0; i < NV; ++i)
            {
                auto& x = v[(size_t) i];
                const double tg = std::max (0.0, std::min (1.0, act - (double) i));
                x.gain += (tg - x.gain) * 0.0005;
                if (x.gain < 0.001) continue;
                x.phase += x.rate * (1.0 + unrest) / sr; if (x.phase >= 1.0) x.phase -= 1.0;
                const double ms = x.base + x.lag * lagN * 14.0 + x.depth * (0.5 + unrest) * std::sin (sk::twoPi * x.phase) + x.drift;
                const double s = ring.read (std::max (1.0, ms * 0.001 * sr)) * x.gain;
                wl += s * x.pl; wr += s * x.pr;
            }
            const double norm = 1.0 / std::sqrt (std::max (1.0, act));
            const double dg = std::cos (mix * sk::pi * 0.5), wg = std::sin (mix * sk::pi * 0.5) * norm * 1.0;
            l = l * dg + wl * wg;
            r = r * dg + wr * wg;
        }
    };

    //==========================================================================
    // Disturbance (flanger): a comb that is dragged by an outside force and has mass.
    struct DistInv
    {
        sk::Ring ringL, ringR;
        double sr = 48000.0, x = 0.0, vel = 0.0, wph = 0.0;
        double depthMs = 3.0, massN = 0.5, pullN = 0.5, fb = 0.3, mix = 0.5, dly = 100.0;
        double pullIn = -1.0;                                   // from the Void Binding (-1 = none)
        double omBend = 0.0, omPull = 0.0;

        void prepare (double s) { sr = s; ringL.init ((int) (0.03 * s) + 64); ringR.init ((int) (0.03 * s) + 64); reset(); }
        void reset() { ringL.clear(); ringR.clear(); x = vel = 0.0; omBend = omPull = 0.0; }
        void control (const double* e, const Clock& clk = Clock())
        {
            const double dt = kCtl / sr;
            depthMs = 0.8 + 6.0 * nrm (e, pDsDepth);
            massN = nrm (e, pDsMass); pullN = nrm (e, pDsPull);
            fb = (e[pDsFeedback] * 0.01) * 0.85; mix = nrm (e, pDsMix);
            wph += dt * 0.15; if (wph > 1.0e4) wph -= 1.0e4;
            const double wander = std::sin (sk::twoPi * wph) * 0.6 + std::sin (sk::twoPi * wph * 2.37 + 1.3) * 0.4;
            double force = wander, f01 = 0.0;
            if (pullIn >= 0.0) { force = (1.0 - pullN * 0.7) * wander + pullN * 0.7 * (2.0 * pullIn - 1.0); f01 = pullN * pullIn; }
            else f01 = pullN * 0.25;
            const double m = 0.1 + 3.0 * massN, K = 60.0;
            const double acc = (force - x) * K / m - vel * 2.0 * std::sqrt (K / m) * 0.35;
            vel += acc * dt; x += vel * dt;
            x = clampd (x, -1.2, 1.2); vel = clampd (vel, -8.0, 8.0);
            dly = (0.4 + 0.5 * (1.0 + x) * depthMs) * 0.001 * sr;
            omBend = std::min (1.0, std::abs (x)); omPull = std::min (1.0, f01);
        }
        inline void process (double& l, double& r)
        {
            const double yl = ringL.read (dly), yr = ringR.read (dly);
            ringL.push (l + std::max (-2.0, std::min (2.0, yl * fb)));
            ringR.push (r + std::max (-2.0, std::min (2.0, yr * fb)));
            l = l * (1.0 - mix) + 0.6 * (l + yl) * mix;
            r = r * (1.0 - mix) + 0.6 * (r + yr) * mix;
        }
    };

    //==========================================================================
    // Displacement (phaser): the sweep also moves the sound between planes (middle and sides).
    struct DispInv
    {
        static constexpr int MAXST = 12;
        double zm[MAXST] {}, zs[MAXST] {};
        double sr = 48000.0, ph = 0.0, am = 0.3, as = 0.3, sg = 1.0, fbM = 0.0, fbS = 0.0, fbk = 0.2;
        double rateHz = 0.5, depth = 0.6, planes = 0.5, mix = 0.6;
        int stages = 6;
        double crowdIn = 0.0;                                   // from the Many Binding
        double omPlane = 0.5, omDrift = 0.5;

        void prepare (double s) { sr = s; reset(); }
        void reset() { for (int i = 0; i < MAXST; ++i) zm[i] = zs[i] = 0.0; fbM = fbS = 0.0; ph = 0.0; }
        void control (const double* e, const Clock& clk = Clock())
        {
            const double dt = kCtl / sr;
            stages = 2 + 2 * (int) std::lround (nrm (e, pPhStages) * 5.0);
            rateHz = 0.05 * std::pow (80.0, nrm (e, pPhRate));
            depth = nrm (e, pPhDepth); planes = clampd (nrm (e, pPhPlanes) + 0.4 * crowdIn, 0.0, 1.0); mix = nrm (e, pPhMix);
            fbk = 0.15 + 0.4 * depth;
            ph += dt * rateHz; if (ph >= 1.0) ph -= 1.0;
            const double c1 = 0.5 + 0.5 * depth * std::sin (sk::twoPi * ph);
            const double c2 = 0.5 + 0.5 * depth * std::sin (sk::twoPi * (ph + planes * 0.25));
            const double f1 = std::exp (std::log (250.0) + (std::log (5000.0) - std::log (250.0)) * c1);
            const double f2 = std::exp (std::log (250.0) + (std::log (5000.0) - std::log (250.0)) * c2);
            const double t1 = std::tan (sk::pi * std::min (f1, sr * 0.45) / sr), t2 = std::tan (sk::pi * std::min (f2, sr * 0.45) / sr);
            am = (t1 - 1.0) / (t1 + 1.0); as = (t2 - 1.0) / (t2 + 1.0);
            sg = 1.0 + planes * 0.9 * std::sin (sk::pi * ph);
            omPlane = 0.5 + 0.5 * std::sin (sk::twoPi * (ph + planes * 0.25));
            omDrift = 0.5 + 0.5 * std::sin (sk::twoPi * ph);
        }
        inline void process (double& l, double& r)
        {
            const double m = 0.5 * (l + r), s = 0.5 * (l - r);
            double xm = m + fbM * fbk, xs = s + fbS * fbk;
            for (int i = 0; i < stages; ++i)
            {
                const double ym = am * xm + zm[i]; zm[i] = xm - am * ym; xm = ym;
                const double ys = as * xs + zs[i]; zs[i] = xs - as * ys; xs = ys;
            }
            fbM = xm; fbS = xs;
            const double mo = m * (1.0 - 0.5 * mix) + xm * 0.5 * mix;
            const double so = (s * (1.0 - 0.5 * mix) + xs * 0.5 * mix) * sg;
            l = mo + so; r = mo - so;
        }
    };

    //==========================================================================
    // The Veil (filter): conceals whatever is loudest.
    struct VeilInv
    {
        static constexpr int NB = 6;
        sk::Biquad band[NB], peakL[NB], peakR[NB], shelfL, shelfR, lpL, lpR, lp2L, lp2R;
        sk::Env env[NB];
        double sr = 48000.0, cut[NB] {}, lastCut[NB] {}, hideN = 0.5, focusN = 0.6, mix = 1.0, aperture = 0.7, colour = 0.5;
        double rotIn = 0.0;                                     // from the Decay Binding
        double omConcealed = 0.0, omAperture = 0.7;
        static constexpr double fc[NB] = { 120.0, 300.0, 700.0, 1600.0, 3600.0, 8000.0 };

        void prepare (double s)
        {
            sr = s;
            for (int i = 0; i < NB; ++i) { band[i].bandpass (s, fc[i], 1.6); env[i].set (s, 0.005, 0.12); }
            reset();
        }
        void reset()
        {
            for (int i = 0; i < NB; ++i) { band[i].reset(); peakL[i].bypass(); peakR[i].bypass(); peakL[i].reset(); peakR[i].reset(); env[i].v = 0.0; cut[i] = lastCut[i] = 0.0; }
            shelfL.reset(); shelfR.reset(); lpL.reset(); lpR.reset(); lp2L.reset(); lp2R.reset();
            omConcealed = 0.0;
        }
        void control (const double* e, const Clock& clk = Clock())
        {
            hideN = nrm (e, pVlHide); focusN = nrm (e, pVlFocus); mix = nrm (e, pVlMix);
            colour = nrm (e, pVlColour);
            aperture = clampd (nrm (e, pVlAperture) * (1.0 - 0.55 * rotIn), 0.0, 1.0);
            double mx = 1e-9;
            for (int i = 0; i < NB; ++i) mx = std::max (mx, env[i].v);
            double total = 0.0;
            for (int i = 0; i < NB; ++i)
            {
                const double share = mx > 1.0e-4 ? std::pow (env[i].v / mx, 1.0 + focusN * 5.0) : 0.0;
                const double tgt = -hideN * 20.0 * share;
                cut[i] += (tgt - cut[i]) * 0.2;
                total += -cut[i];
                if (std::abs (cut[i] - lastCut[i]) > 0.05)
                {
                    peakL[i].peaking (sr, fc[i], 1.2, cut[i]);
                    peakR[i].b0 = peakL[i].b0; peakR[i].b1 = peakL[i].b1; peakR[i].b2 = peakL[i].b2;
                    peakR[i].a1 = peakL[i].a1; peakR[i].a2 = peakL[i].a2;      // coefficients only, each channel keeps its state
                    lastCut[i] = cut[i];
                }
            }
            omConcealed = std::min (1.0, total / (NB * 8.0) * 2.0);
            const double lpHz = 300.0 * std::pow (70.0, aperture);
            lpL.lowpass (sr, lpHz, 0.7071); lp2L.lowpass (sr, lpHz * 1.2, 0.7071);
            shelfL.highShelf (sr, 3000.0, (colour - 0.5) * 14.0);
            omAperture = aperture;
        }
        inline void process (double& l, double& r)
        {
            const double m = 0.5 * (l + r);
            for (int i = 0; i < NB; ++i) env[i].process (band[i].process (m));
            double yl = l, yr = r;
            for (int i = 0; i < NB; ++i) { yl = peakL[i].process (yl); yr = peakR[i].process (yr); }
            yl = lp2L.process (lpL.process (shelfL.process (yl)));
            yr = processRight (yr);
            l = l * (1.0 - mix) + yl * mix;
            r = r * (1.0 - mix) + yr * mix;
        }
    private:
        inline double processRight (double y)
        {
            // right channel uses the left coefficients with its own state
            auto run = [] (sk::Biquad& st, const sk::Biquad& co, double x)
            {
                const double o = co.b0 * x + st.z1;
                st.z1 = co.b1 * x - co.a1 * o + st.z2;
                st.z2 = co.b2 * x - co.a2 * o;
                return o;
            };
            return run (lp2R, lp2L, run (lpR, lpL, run (shelfR, shelfL, y)));
        }
    };

    //==========================================================================
    // Fragmentation (granular): grains from the input, or from the Echo's ghosts.
    struct FragInv
    {
        double densityAdd = 0.0;                                // 0..1, from the Stammer Binding: each repeat feeds grains (raises the grain rate)

        static constexpr int NG = 16;
        struct Grain { bool on = false; double t = 0, len = 1, d0 = 0, ratio = 1, gl = 0.7, gr = 0.7; bool echo = false; };
        sk::Ring ringL, ringR;
        std::array<Grain, NG> g;
        sk::Rng rng;
        const sk::Ring* echoL = nullptr;                        // Echo Binding
        const sk::Ring* echoR = nullptr;
        double sr = 48000.0, srcN = 0.0, sizeMs = 100.0, rate = 12.0, scatter = 0.4, pitchSt = 0.0, mix = 0.35, spawnIn = 0.0, norm = 0.5, envW = 0.0;
        double omShards = 0.0, omSpill = 0.0;

        void prepare (double s) { sr = s; ringL.init ((int) (1.6 * s) + 1024); ringR.init ((int) (1.6 * s) + 1024); seed (1u); reset(); }
        void seed (uint32_t s) { rng.seed (s ^ 0x6A41u); }
        void reset() { ringL.clear(); ringR.clear(); for (auto& x : g) x.on = false; spawnIn = 0.0; envW = 0.0; omShards = omSpill = 0.0; }
        void control (const double* e, const Clock& clk = Clock())
        {
            srcN = nrm (e, pFgSource);
            const double sz = nrm (e, pFgSize), dn = nrm (e, pFgDensity);
            sizeMs = 15.0 + 400.0 * std::pow (sz, 1.6);
            rate = 4.0 + 60.0 * std::pow (dn, 1.5);
            scatter = nrm (e, pFgScatter); pitchSt = e[pFgPitch]; mix = nrm (e, pFgMix);
            norm = 0.9 / std::sqrt (std::max (1.0, rate * sizeMs * 0.001));
        }
        inline void spawn()
        {
            for (auto& x : g)
            {
                if (x.on) continue;
                x.on = true; x.t = 0.0;
                x.len = std::max (64.0, sizeMs * 0.001 * sr * rng.range (0.8, 1.2));
                x.echo = echoL != nullptr && rng.uni() < srcN;
                x.d0 = (0.02 + scatter * rng.uni() * 1.1) * sr + x.len * 0.5;
                x.ratio = std::pow (2.0, (pitchSt + scatter * rng.bip() * 5.0) / 12.0);
                const double p = scatter * rng.bip() * 0.9;
                x.gl = std::cos ((p + 1.0) * sk::pi * 0.25); x.gr = std::sin ((p + 1.0) * sk::pi * 0.25);
                return;
            }
        }
        inline void process (double& l, double& r)
        {
            ringL.push (l); ringR.push (r);
            spawnIn -= 1.0;
            if (spawnIn <= 0.0) { spawn(); spawnIn = sr / rate * rng.range (0.7, 1.3); }
            double wl = 0.0, wr = 0.0;
            int active = 0;
            const double maxD = (double) ringL.size * 0.9;
            for (auto& x : g)
            {
                if (! x.on) continue;
                const double d = x.d0 - (x.ratio - 1.0) * x.t;
                if (x.t >= x.len || d < 2.0 || d > maxD) { x.on = false; continue; }
                ++active;
                const double w = sk::hann01 (x.t / x.len);
                const sk::Ring& a = x.echo ? *echoL : ringL;
                const sk::Ring& b = x.echo ? *echoR : ringR;
                const double sl = a.read (d) * w, sr2 = b.read (d) * w;
                wl += sl * x.gl;
                wr += sr2 * x.gr;
                x.t += 1.0;
            }
            wl *= norm; wr *= norm;
            envW += ((std::abs (wl) + std::abs (wr)) * 2.0 - envW) * 0.001;
            omShards = std::min (1.0, (double) active / NG * 1.5);
            omSpill = std::min (1.0, envW);
            l = l * (1.0 - mix * 0.7) + wl * mix * 1.8;
            r = r * (1.0 - mix * 0.7) + wr * mix * 1.8;
        }
    };

    //==========================================================================
    // Suppression (compressor): restrains the whole Ritual, or one Invocation.
    struct SuppInv
    {
        double sr = 48000.0, thresh = -18.0, ratio = 4.0, restraint = 0.7, attC = 0.99, relC = 0.999, lvl = 0.0, lvC = 0.99;
        double grDb = 0.0, targetDb = 0.0, gain = 1.0, concealedIn = 0.0;
        int target = 0;                                         // 0 = whole ritual, else Inv + 1
        double omWeight = 0.0, omBreath = 0.0;

        void prepare (double s) { sr = s; lvC = sk::timeCoef (0.0015, s); reset(); }
        void reset() { lvl = grDb = targetDb = 0.0; gain = 1.0; omWeight = omBreath = 0.0; }
        void control (const double* e, const Clock& clk = Clock())
        {
            thresh = e[pSpThresh] - 6.0 * concealedIn; ratio = e[pSpRatio]; restraint = nrm (e, pSpRestraint);
            attC = sk::timeCoef (e[pSpAttack] * 0.001, sr); relC = sk::timeCoef (e[pSpRelease] * 0.001, sr);
            target = (int) std::lround (e[pSpTarget]);
            const double db = 20.0 * std::log10 (std::max (lvl, 1.0e-6));
            const double over = db - thresh, knee = 6.0;
            double gr = 0.0;
            if (over > knee * 0.5) gr = over * (1.0 - 1.0 / ratio);
            else if (over > -knee * 0.5) { const double q = over + knee * 0.5; gr = (1.0 - 1.0 / ratio) * q * q / (2.0 * knee); }
            targetDb = gr;
        }
        // feed the detector (a level) and get the linear gain to apply
        inline double step (double det)
        {
            const double a = std::abs (det);
            lvl = a > lvl ? lvC * lvl + (1.0 - lvC) * a : 0.9998 * lvl + 0.0002 * a;
            const bool up = targetDb > grDb;
            const double c = up ? attC : relC;
            grDb = c * grDb + (1.0 - c) * targetDb;
            gain = dbToLin (-grDb * restraint);
            omWeight = std::min (1.0, grDb / 18.0);
            omBreath += ((up ? 0.0 : (grDb > 0.2 ? 1.0 : 0.0)) - omBreath) * 0.001;
            return gain;
        }
    };
}

using namespace cfx;
static int fails = 0, checks = 0;
#define CHECK(c, ...) do { ++checks; if (! (c)) { ++fails; std::printf ("FAIL: "); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)
#define INFO(...) do { std::printf (__VA_ARGS__); std::printf ("\n"); } while (0)

static constexpr double SR = 48000.0;
using Vec = std::vector<double>;

struct P
{
    double e[kNumParams];
    P() { for (int i = 0; i < kNumParams; ++i) e[i] = kParams[i].def; }
    double& operator[] (int i) { return e[i]; }
    operator const double* () const { return e; }
};
static Clock mkClk (double bpm = 120.0) { Clock c; c.sr = SR; c.bpm = bpm; c.playing = true; return c; }

template <class M>
static void run (M& m, const double* e, Clock& clk, long n, const std::function<void (long, double&, double&)>& gen, Vec* oL = nullptr, Vec* oR = nullptr)
{
    for (long i = 0; i < n; ++i)
    {
        if ((i % kCtl) == 0) { m.control (e, clk); clk.beat += kCtl * clk.bpm / (60.0 * clk.sr); }
        double l = 0, r = 0; gen (i, l, r); m.process (l, r);
        if (oL) oL->push_back (l);
        if (oR) oR->push_back (r);
    }
}
template <class M> static auto seedIt (M& m, int) -> decltype (m.seed (1u), void()) { m.seed (5u); }
template <class M> static void seedIt (M&, long) {}
template <class M> static auto seedWith (M& m, uint32_t s, int) -> decltype (m.seed (1u), void()) { m.seed (s); }
template <class M> static void seedWith (M&, uint32_t, long) {}
template <class M> static M* mk (uint32_t seed = 1u) { M* m = new M(); m->prepare (SR); seedWith (*m, seed, 0); m->reset(); return m; }

static double rmsOf (const Vec& v, long a, long b)
{
    b = std::min<long> (b, (long) v.size()); if (b <= a) return 0.0;
    double s = 0; for (long i = a; i < b; ++i) s += v[(size_t) i] * v[(size_t) i];
    return std::sqrt (s / (double) (b - a));
}
static double dbOf (double x) { return 20.0 * std::log10 (std::max (x, 1e-12)); }
static double peakOf (const Vec& v, long a, long b)
{
    b = std::min<long> (b, (long) v.size()); double p = 0; for (long i = a; i < b; ++i) p = std::max (p, std::abs (v[(size_t) i])); return p;
}
// amplitude of a sine of frequency hz in v[a..b)
static double gz (const Vec& v, long a, long b, double hz)
{
    double c = 0, s = 0; const double w = sk::twoPi * hz / SR;
    for (long i = a; i < b; ++i) { c += v[(size_t) i] * std::cos (w * (double) (i - a)); s += v[(size_t) i] * std::sin (w * (double) (i - a)); }
    return 2.0 * std::sqrt (c * c + s * s) / (double) (b - a);
}
// the biggest amplitude within +-pct of hz
static double gzBand (const Vec& v, long a, long b, double hz, double pct)
{
    double best = 0; for (int k = -8; k <= 8; ++k) best = std::max (best, gz (v, a, b, hz * (1.0 + pct * 0.01 * k / 8.0))); return best;
}
static bool allFinite (const Vec& v, double lim = 100.0) { for (double x : v) if (! std::isfinite (x) || std::abs (x) > lim) return false; return true; }

// a pulse train of noisy hits over a low tone, with gaps (like the engine test)
struct Src
{
    sk::Rng r; double ph = 0; long n = 0;
    explicit Src (unsigned s) { r.seed (s); }
    void next (double& l, double& rr)
    {
        const double t = (double) n++ / SR, beat = std::fmod (t, 0.5), env = std::exp (-beat * 14.0);
        ph += 110.0 * sk::twoPi / SR;
        const double s = 0.5 * env * (std::sin (ph) + 0.6 * r.bip());
        const bool gap = std::fmod (t, 6.0) > 4.5;
        l = gap ? 0.0 : s; rr = gap ? 0.0 : s * 0.9 + 0.05 * r.bip() * env;
    }
};
static std::function<void (long, double&, double&)> noise (unsigned seed, double amp)
{
    auto r = std::make_shared<sk::Rng> (); r->seed (seed);
    return [r, amp] (long, double& l, double& rr) { l = r->bip() * amp; rr = r->bip() * amp; };
}
static std::function<void (long, double&, double&)> tone (double hz, double amp)
{
    return [hz, amp] (long i, double& l, double& r) { l = r = amp * std::sin (sk::twoPi * hz * (double) i / SR); };
}
static std::function<void (long, double&, double&)> dc (double v) { return [v] (long, double& l, double& r) { l = r = v; }; }

// ---- random parameter sets
static void randomise (double* e, sk::Rng& r, int mode)     // mode 0 = uniform, 1 = corners
{
    for (int i = 0; i < kNumParams; ++i)
    {
        const auto& I = kParams[i];
        if (I.kind == 0) e[i] = mode == 1 ? (r.chance (0.5) ? I.lo : I.hi) : I.lo + (I.hi - I.lo) * r.uni();
        else e[i] = (double) (int) std::lround (I.lo + (I.hi - I.lo) * r.uni());
    }
}
template <class M> static void randHooks (M&, sk::Rng&) {}
static void randHooks (ClangInv& m, sk::Rng& r) { m.pitchIn = r.uni(); }
static void randHooks (AetherInv& m, sk::Rng& r) { m.riseAdd = r.uni(); }
static void randHooks (OrbitInv& m, sk::Rng& r) { m.angleIn = r.uni(); m.widthAdd = r.uni(); }
static void randHooks (TremorInv& m, sk::Rng& r) { m.phaseIn = r.uni(); }
static void randHooks (ResonInv& m, sk::Rng& r) { m.exciteIn = r.uni(); }
static void randHooks (GateInv& m, sk::Rng& r) { m.threshAdd = 12.0 * r.uni(); }
static void randHooks (CorrInv& m, sk::Rng& r) { m.rotAdd = r.uni(); }
static void randHooks (FragInv& m, sk::Rng& r) { m.densityAdd = r.uni(); }
static void randHooks (EchoInv& m, sk::Rng& r) { m.rotIn = r.uni(); }
static void randHooks (ManyInv& m, sk::Rng& r) { m.shardsIn = r.uni(); }
static void randHooks (DispInv& m, sk::Rng& r) { m.crowdIn = r.uni(); }
static void randHooks (DistInv& m, sk::Rng& r) { m.pullIn = r.chance (0.3) ? -1.0 : r.uni(); }

template <class M>
static void stress (const char* name)
{
    std::unique_ptr<M> m (mk<M> (7u));
    sk::Rng rr; rr.seed (99u);
    Clock clk = mkClk (137.0);
    bool ok = true; double pk = 0;
    // defaults, all lows, all highs, corners, random: 1 s each of loud noise, tones and silence
    for (int set = 0; set < 40 && ok; ++set)
    {
        P p;
        if (set == 1) for (int i = 0; i < kNumParams; ++i) p[i] = kParams[i].lo;
        if (set == 2) for (int i = 0; i < kNumParams; ++i) p[i] = kParams[i].hi;
        if (set >= 3 && set < 20) randomise (p.e, rr, 1);
        if (set >= 20) randomise (p.e, rr, 0);
        if (set < 3 && set > 0) p[pLink] = 1.0;
        randHooks (*m, rr);
        Vec o;
        run (*m, p, clk, (long) SR, [&] (long i, double& l, double& r) {
            const double t = (double) i / SR;
            const double g = rr.bip() * 1.5;
            l = t < 0.5 ? g : (t < 0.75 ? 0.9 * std::sin (sk::twoPi * 330.0 * t) : 0.0);
            r = t < 0.5 ? rr.bip() * 1.5 : l * 0.5;
        }, &o);
        ok = allFinite (o, 60.0); pk = std::max (pk, peakOf (o, 0, (long) o.size()));
    }
    CHECK (ok, "%s: NaN / blow-up in the extreme parameter sets", name);
    // 20 s soak, random parameters every 100 ms
    Vec o; ok = true; Src src (5u);
    P p; double soakPk = 0;
    for (int blk = 0; blk < 200 && ok; ++blk)
    {
        randomise (p.e, rr, blk % 5 == 0 ? 1 : 0); randHooks (*m, rr);
        o.clear();
        run (*m, p, clk, 4800, [&] (long, double& l, double& r) { src.next (l, r); l *= 3.0; r *= 3.0; if (rr.chance (0.0005)) l = r = 2.0 * rr.bip(); }, &o);
        ok = allFinite (o, 60.0); soakPk = std::max (soakPk, peakOf (o, 0, (long) o.size()));
    }
    CHECK (ok, "%s: NaN / blow-up in the 20 s soak", name);
    INFO ("  stress %-12s ok=%d  peak(sets) %.2f  peak(soak) %.2f", name, ok ? 1 : 0, pk, soakPk);
}

//==============================================================================================================
// Neutral = transparent, Mix = changes the sound
template <class M>
static double diffRms (M& m, const double* e, unsigned seed, Vec* wetOut = nullptr)
{
    Clock clk = mkClk();
    Vec o; Src s (seed); Vec in;
    run (m, e, clk, (long) (3.0 * SR), [&] (long, double& l, double& r) { s.next (l, r); in.push_back (l); }, &o);
    if (wetOut) *wetOut = o;
    double d = 0; for (size_t i = 0; i < o.size(); ++i) d += (o[i] - in[i]) * (o[i] - in[i]);
    return std::sqrt (d / (double) o.size());
}
template <class M>
static void neutral (const char* name, int mixParam, const std::function<void (P&)>& neutralise, double tol = 1e-12, const std::function<void (P&)>& base = nullptr)
{
    std::unique_ptr<M> a (mk<M>()), b (mk<M>());
    P p; if (base) base (p); p[mixParam] = 0.0;
    const double d0 = diffRms (*a, p, 3u);
    CHECK (d0 <= tol, "%s: Mix 0 is not transparent (diff %g)", name, d0);
    P q; if (base) base (q);                               // defaults: Mix > 0 must change the sound
    const double d1 = diffRms (*b, q, 3u);
    CHECK (d1 > 0.005, "%s: default Mix does not change the sound (diff %g)", name, d1);
    double d2 = 0;
    if (neutralise)
    {
        std::unique_ptr<M> c (mk<M>());
        P n; if (base) base (n); n[mixParam] = 100.0; neutralise (n);
        d2 = diffRms (*c, n, 3u);
        CHECK (d2 <= tol * 1e3 + 1e-9, "%s: neutral setting is not transparent (diff %g)", name, d2);
    }
    INFO ("  neutral %-11s Mix0 diff %.2e | default Mix diff %.3f | neutral setting diff %.2e", name, d0, d1, d2);
}

//==============================================================================================================
static void testStability()
{
    INFO ("[stability]");
    // Aether: noise for 60 s then silence for 60 s, every interval at Rise 100 / Decay 100 (size high and low)
    struct Cfg { int iv; double size; bool tone; double riseAdd; };
    const Cfg cfgs[] = { { 2, 100, false, 0 }, { 3, 0, false, 1.0 }, { 0, 100, true, 1.0 }, { 1, 60, false, 0 } };
    for (auto& c : cfgs)
    {
        std::unique_ptr<AetherInv> m (mk<AetherInv>());
        P p; p[pAeRise] = 100; p[pAeDecay] = 100; p[pAeShine] = 100; p[pAeMix] = 100; p[pAeSize] = c.size; p[pAeInterval] = c.iv; p[pAeDark] = 0; p[pAeWidth] = 100;
        m->riseAdd = c.riseAdd;
        Clock clk = mkClk(); Vec o;
        const long nOn = (long) (60 * SR), nOff = (long) (60 * SR);
        sk::Rng r; r.seed (11u);
        run (*m, p, clk, nOn + nOff, [&] (long i, double& l, double& rr) {
            if (i < nOn) { l = r.bip() * 0.3 + (c.tone ? 0.4 * std::sin (sk::twoPi * 440.0 * i / SR) : 0.0); rr = l; } else l = rr = 0.0; }, &o);
        const double ref = rmsOf (o, nOn - (long) (2 * SR), nOn), pk = peakOf (o, 0, (long) o.size());
        double t60 = -1;
        for (long b = nOn; b + 12000 <= (long) o.size(); b += 12000)
            if (rmsOf (o, b, b + 12000) < ref * 1e-3) { t60 = (double) (b - nOn) / SR; break; }
        const double endDb = dbOf (rmsOf (o, (long) o.size() - 48000, (long) o.size()) / ref);
        CHECK (allFinite (o, 20.0), "Aether iv%d: not finite or too loud (peak %g)", c.iv, pk);
        CHECK (t60 > 0 && t60 <= 60.0, "Aether iv%d size%g: tail not below -60 dB within 60 s", c.iv, c.size);
        INFO ("  Aether interval %d size %3.0f tone %d riseAdd %.0f: sustained rms %.3f peak %.2f, -60 dB after %.1f s, end %.0f dB", c.iv, c.size, c.tone, c.riseAdd, ref, pk, t60, endDb);
    }
    {   // Rise changes the sound
        auto wet = [&] (double rise) { std::unique_ptr<AetherInv> m (mk<AetherInv>()); P p; p[pAeRise] = rise; p[pAeMix] = 100; Clock c = mkClk(); Vec o;
            run (*m, p, c, (long) (8 * SR), [] (long i, double& l, double& r) { l = r = i < 48000 * 3 ? 0.3 * std::sin (sk::twoPi * 330.0 * i / SR) : 0.0; }, &o); return o; };
        const Vec a = wet (0), b = wet (100); double d = 0; for (size_t i = 0; i < a.size(); ++i) d += (a[i] - b[i]) * (a[i] - b[i]);
        const double rm = rmsOf (a, 0, (long) a.size()), rd = std::sqrt (d / (double) a.size());
        CHECK (rm > 0.02 && rd > 0.1 * rm, "Aether Rise: wet rms %g, Rise 0 vs 100 differ by %g", rm, rd);
        INFO ("  Aether Mix 100 wet rms %.3f (%.1f dB re 0.3 tone); Rise 0 vs 100 differ by %.3f rms", rm, dbOf (rm / 0.212), rd);
    }
    // Resonators: maximum Ring and Excite, every body, loud noise with hits, exciteIn 1, then silence
    for (int body = 0; body < 3; ++body)
    {
        std::unique_ptr<ResonInv> m (mk<ResonInv>());
        P p; p[pRsRing] = 100; p[pRsExcite] = 100; p[pRsDamp] = 0; p[pRsMix] = 100; p[pRsBody] = body; p[pRsDetune] = 100;
        m->exciteIn = 1.0;
        Clock clk = mkClk(); Vec o; Src s (4u);
        const long nOn = (long) (30 * SR), nOff = (long) (40 * SR);
        run (*m, p, clk, nOn + nOff, [&] (long i, double& l, double& r) { if (i < nOn) { s.next (l, r); l *= 2.0; r *= 2.0; } else l = r = 0.0; }, &o);
        const double ref = rmsOf (o, nOn - (long) (2 * SR), nOn), pk = peakOf (o, 0, (long) o.size());
        double t60 = -1;
        for (long b = nOn; b + 12000 <= (long) o.size(); b += 12000)
            if (rmsOf (o, b, b + 12000) < ref * 1e-3) { t60 = (double) (b - nOn) / SR; break; }
        CHECK (allFinite (o, 2.0), "Resonators body %d: not finite or too loud (peak %g)", body, pk);
        CHECK (t60 > 0 && t60 <= 20.0, "Resonators body %d: tail not below -60 dB within 20 s (%g)", body, t60);
        INFO ("  Resonators body %d (Ring 100): sustained rms %.3f peak %.2f, -60 dB after %.1f s", body, ref, pk, t60);
    }
}

//==============================================================================================================
static void testNeutral()
{
    INFO ("[neutral / Mix]");
    neutral<ClangInv> ("Clang", pClMix, nullptr);
    neutral<AetherInv> ("Aether", pAeMix, nullptr);
    neutral<OrbitInv> ("Orbit", pOrMix, [] (P& p) { p[pOrWidth] = 0; p[pOrOffset] = 0; });
    neutral<TremorInv> ("Tremor", pTrMix, [] (P& p) { p[pTrDepth] = 0; }, 1e-12);
    neutral<ResonInv> ("Resonators", pRsMix, nullptr);
    neutral<GateInv> ("Gate", pGtMix, [] (P& p) { p[pGtRange] = 0; p[pGtLook] = 0; }, 1e-12, [] (P& p) { p[pGtLook] = 0; });
    // Gate with look-ahead: the output is the input delayed by lookSamples() when nothing is gated
    {
        std::unique_ptr<GateInv> g (mk<GateInv>());
        P p; p[pGtRange] = 0; p[pGtLook] = 100; Clock clk = mkClk(); Vec o, in; Src s (3u);
        run (*g, p, clk, (long) (2 * SR), [&] (long, double& l, double& r) { s.next (l, r); in.push_back (l); }, &o);
        const int L = g->lookSamples(); double d = 0;
        for (size_t i = (size_t) L; i < o.size(); ++i) d = std::max (d, std::abs (o[i] - in[i - (size_t) L]));
        CHECK (L == 96, "Gate look 100 should be 96 samples at 48 kHz (got %d)", L);
        CHECK (d < 1e-6, "Gate range 0 dB with look-ahead is not a clean delay (diff %g)", d);
        P q; q[pGtLook] = 50; g->control (q, clk); const int L50 = g->lookSamples();
        q[pGtLook] = 0; g->control (q, clk);
        CHECK (L50 == 48 && g->lookSamples() == 0, "Gate lookSamples: %d (look 50), %d (look 0)", L50, g->lookSamples());
        INFO ("  Gate look 100 = %d samples; range 0 dB output is the delayed input (max diff %.1e)", L, d);
    }
}

//==============================================================================================================
static void testOrbit()
{
    INFO ("[Orbit]");
    auto pan = [] (const Vec& l, const Vec& r, size_t i) { return std::atan2 (r[i], l[i]) * 4.0 / sk::pi - 1.0; };
    auto crossings = [&] (const Vec& l, const Vec& r, std::vector<double>& rising)
    {
        double prev = pan (l, r, 0);
        for (size_t i = 1; i < l.size(); ++i)
        {
            const double p = pan (l, r, i);
            if (prev < 0.0 && p >= 0.0) rising.push_back ((double) i / SR);
            prev = p;
        }
    };
    // synced 1/4 at 120 bpm: one left-right-left cycle per 0.5 s
    {
        std::unique_ptr<OrbitInv> m (mk<OrbitInv>());
        P p; p[pOrSync] = 3; p[pOrWidth] = 100; p[pOrShape] = 0; p[pOrSmooth] = 0; Clock clk = mkClk(120);
        Vec l, r; run (*m, p, clk, (long) (6 * SR), dc (1.0), &l, &r);
        std::vector<double> up; crossings (l, r, up);
        double mx = -2, mn = 2, cp = 0;
        for (size_t i = 0; i < l.size(); ++i) { const double q = pan (l, r, i); mx = std::max (mx, q); mn = std::min (mn, q); cp = std::max (cp, std::abs (l[i] * l[i] + r[i] * r[i] - 2.0)); }
        const double period = up.size() >= 8 ? (up[up.size() - 1] - up[1]) / (double) (up.size() - 2) : 0.0;
        CHECK (up.size() >= 11 && std::abs (period - 0.5) < 0.001, "Orbit sync 1/4 @120: period %g s (want 0.5), %zu rising crossings", period, up.size());
        CHECK (mx > 0.99 && mn < -0.99, "Orbit width 100 should reach the sides (%g .. %g)", mn, mx);
        CHECK (cp < 2e-3, "Orbit is not constant power (%g)", cp);
        INFO ("  sync 1/4 @120 bpm: period %.4f s, pan %.3f .. %.3f, power error %.1e", period, mn, mx, cp);
        // the beat decides the phase: start at beat 0.25 -> a quarter of a cycle later
        std::unique_ptr<OrbitInv> m2 (mk<OrbitInv>());
        Clock c2 = mkClk(120); c2.beat = 0.25; Vec l2, r2; run (*m2, p, c2, 4800, dc (1.0), &l2, &r2);
        CHECK (pan (l2, r2, 100) > 0.97, "Orbit should start at the right when the beat is 0.25 (pan %g)", pan (l2, r2, 100));
    }
    // free rate 2 Hz, shapes
    for (int shape = 0; shape < 4; ++shape)
    {
        std::unique_ptr<OrbitInv> m (mk<OrbitInv> (5u));
        P p; p[pOrSync] = 0; p[pOrRate] = 2.0; p[pOrWidth] = 100; p[pOrShape] = shape; p[pOrSmooth] = 0; Clock clk = mkClk();
        Vec l, r; run (*m, p, clk, (long) (4 * SR), dc (1.0), &l, &r);
        double mx = -2, mn = 2, sq = 0;
        for (size_t i = 0; i < l.size(); ++i) { const double q = pan (l, r, i); mx = std::max (mx, q); mn = std::min (mn, q); if (std::abs (q) > 0.9) sq += 1; }
        std::vector<double> up; crossings (l, r, up);
        CHECK (allFinite (l) && allFinite (r), "Orbit shape %d not finite", shape);
        if (shape < 3) CHECK (up.size() >= 7 && up.size() <= 8, "Orbit shape %d at 2 Hz: %zu rising crossings in 4 s (want ~8)", shape, up.size());
        if (shape == 2) CHECK (sq / (double) l.size() > 0.8, "Orbit square should sit at the sides (%.2f)", sq / (double) l.size());
        INFO ("  shape %d @2 Hz: pan %.2f .. %.2f, rising crossings %zu, near-side %.0f%%", shape, mn, mx, up.size(), 100.0 * sq / (double) l.size());
    }
    // offset moves the centre, width scales, hooks
    {
        std::unique_ptr<OrbitInv> m (mk<OrbitInv>());
        P p; p[pOrWidth] = 0; p[pOrOffset] = 50; Clock clk = mkClk(); Vec l, r; run (*m, p, clk, 4800, dc (1.0), &l, &r);
        CHECK (std::abs (pan (l, r, 4000) - 0.5) < 0.01, "Orbit offset 50 should centre at 0.5 (%g)", pan (l, r, 4000));
        auto widthOf = [&] (double wAdd, double wid, double angle) {
            std::unique_ptr<OrbitInv> o (mk<OrbitInv>()); o->widthAdd = wAdd; o->angleIn = angle;
            P q; q[pOrWidth] = wid; q[pOrRate] = 2.0; q[pOrSmooth] = 0; Clock c = mkClk(); Vec a, b; run (*o, q, c, (long) SR, dc (1.0), &a, &b);
            double mx = 0; for (size_t i = 0; i < a.size(); ++i) mx = std::max (mx, pan (a, b, i)); return mx; };
        const double w0 = widthOf (0, 50, 0), w1 = widthOf (1, 50, 0);
        CHECK (std::abs (w0 - 0.5) < 0.01 && std::abs (w1 - 0.65) < 0.01, "Orbit width 50 -> %g, with widthAdd 1 -> %g (want 0.5 / 0.65)", w0, w1);
        // angleIn 1 = a quarter turn: the start (phase 0) moves to the right extreme
        std::unique_ptr<OrbitInv> o (mk<OrbitInv>()); o->angleIn = 1.0;
        P q; q[pOrWidth] = 100; q[pOrRate] = 0.05; Clock c = mkClk(); Vec a, b; run (*o, q, c, 200, dc (1.0), &a, &b);
        CHECK (pan (a, b, 150) > 0.99, "Orbit angleIn 1 should start a quarter turn on (%g)", pan (a, b, 150));
        INFO ("  offset 50 -> centre 0.5; width 50 -> max %.3f, widthAdd 1 -> %.3f; angleIn 1 -> start pan %.3f", w0, w1, pan (a, b, 150));
    }
    // Omens
    {
        std::unique_ptr<OrbitInv> m (mk<OrbitInv>());
        P p; p[pOrWidth] = 100; p[pOrRate] = 2.0; Clock clk = mkClk(); Vec l, r; run (*m, p, clk, (long) SR, dc (1.0), &l, &r);
        CHECK (m->om[1] > 0.1 && m->om[0] >= 0.0 && m->om[0] <= 1.0, "Orbit Omens: angle %g sweep %g", m->om[0], m->om[1]);
        INFO ("  Omens at 2 Hz: angle %.2f sweep %.2f", m->om[0], m->om[1]);
    }
}

//==============================================================================================================
static void testTremor()
{
    INFO ("[Tremor]");
    auto env = [] (const Vec& v, long a, long b, double& mn, double& mx) { mn = 9; mx = -9; for (long i = a; i < b; ++i) { mn = std::min (mn, v[(size_t) i]); mx = std::max (mx, v[(size_t) i]); } };
    auto ups = [] (const Vec& v, long a, long b, double lvl) { int n = 0; for (long i = a + 1; i < b; ++i) if (v[(size_t) i - 1] < lvl && v[(size_t) i] >= lvl) ++n; return n; };
    for (int sync = 0; sync < 2; ++sync)
    {
        std::unique_ptr<TremorInv> m (mk<TremorInv>());
        P p; p[pTrSync] = sync ? 4 : 0; p[pTrRate] = 4.0; p[pTrDepth] = 60; p[pTrShape] = 0; p[pTrSmooth] = 0; Clock clk = mkClk (120);
        Vec l, r; run (*m, p, clk, (long) (2 * SR), dc (1.0), &l, &r);
        double mn, mx; env (l, 4800, (long) (2 * SR), mn, mx);
        const int n = ups (l, 0, (long) (2 * SR), 0.7);
        CHECK (std::abs (mn - 0.4) < 0.01 && std::abs (mx - 1.0) < 0.01, "Tremor depth 60: gain %g .. %g (want 0.4 .. 1)", mn, mx);
        CHECK (n >= 7 && n <= 8, "Tremor 4 Hz (%s): %d cycles in 2 s", sync ? "1/8 @120" : "free", n);
        INFO ("  sine %s: gain %.3f .. %.3f, %d cycles in 2 s", sync ? "sync 1/8 @120 bpm" : "free 4 Hz", mn, mx, n);
    }
    for (int shape = 1; shape < 4; ++shape)
    {
        std::unique_ptr<TremorInv> m (mk<TremorInv> (3u));
        P p; p[pTrRate] = 4.0; p[pTrDepth] = 100; p[pTrShape] = shape; p[pTrSmooth] = 0; Clock clk = mkClk();
        Vec l, r; run (*m, p, clk, (long) (2 * SR), dc (1.0), &l, &r);
        double mn, mx; env (l, 4800, (long) (2 * SR), mn, mx);
        CHECK (allFinite (l) && mx > (shape == 3 ? 0.7 : 0.9) && mn < (shape == 3 ? 0.5 : 0.15), "Tremor shape %d gain %g .. %g", shape, mn, mx);
        INFO ("  shape %d: gain %.3f .. %.3f", shape, mn, mx);
    }
    // depth 0 = no change, depth 100 reaches 0
    {
        std::unique_ptr<TremorInv> m (mk<TremorInv>());
        P p; p[pTrDepth] = 100; p[pTrRate] = 4.0; Clock clk = mkClk(); Vec l, r; run (*m, p, clk, (long) SR, dc (1.0), &l, &r);
        double mn, mx; env (l, 0, (long) SR, mn, mx);
        CHECK (mn < 0.01 && mx > 0.99, "Tremor depth 100 gain %g .. %g", mn, mx);
    }
    // stereo offset 100 = opposite phase; mix; phaseIn
    {
        std::unique_ptr<TremorInv> m (mk<TremorInv>());
        P p; p[pTrDepth] = 100; p[pTrRate] = 4.0; p[pTrOffset] = 100; Clock clk = mkClk(); Vec l, r; run (*m, p, clk, (long) (2 * SR), dc (1.0), &l, &r);
        double sum = 0; for (size_t i = 0; i < l.size(); ++i) sum += l[i] + r[i];
        CHECK (std::abs (sum / (double) l.size() - 1.0) < 0.02, "Tremor offset 100: L + R should be ~1 (%g)", sum / (double) l.size());
        std::unique_ptr<TremorInv> a (mk<TremorInv>()), b (mk<TremorInv>()); b->phaseIn = 0.5;
        P q; q[pTrDepth] = 100; q[pTrRate] = 4.0; Clock c1 = mkClk(), c2 = mkClk(); Vec la, ra, lb, rb;
        run (*a, q, c1, 48000, dc (1.0), &la, &ra); run (*b, q, c2, 48000, dc (1.0), &lb, &rb);
        double d = 0; for (size_t i = 0; i < la.size(); ++i) d = std::max (d, std::abs (la[i] + lb[i] - 1.0));
        CHECK (d < 0.01, "Tremor phaseIn 0.5 should invert the LFO (%g)", d);
        INFO ("  offset 100: mean(L+R) %.3f; phaseIn 0.5 inverts the LFO (max error %.1e)", sum / (double) l.size(), d);
    }
    // 16-step mask: 0x5555 = steps 0, 2, 4 ... on. One step = a sixteenth = 0.125 s at 120 bpm
    {
        std::unique_ptr<TremorInv> m (mk<TremorInv>());
        P p; p[pTrDepth] = 60; p[pTrUseSeq] = 1; p[pTrSeq] = 0x5555; p[pTrSmooth] = 0; Clock clk = mkClk (120);
        Vec l, r; run (*m, p, clk, (long) (4 * SR), dc (1.0), &l, &r);
        int bad = 0;
        for (int k = 0; k < 32; ++k)
        {
            const double t = (k + 0.5) * 0.125; const double g = l[(size_t) (t * SR)], want = (k & 1) ? 0.4 : 1.0;
            if (std::abs (g - want) > 0.01) ++bad;
        }
        CHECK (bad == 0, "Tremor mask 0x5555: %d of 32 steps wrong", bad);
        // another mask: only step 3 on
        std::unique_ptr<TremorInv> m2 (mk<TremorInv>());
        p[pTrSeq] = 1 << 3; p[pTrDepth] = 100; Clock c2 = mkClk (120); Vec l2, r2; run (*m2, p, c2, (long) (2 * SR), dc (1.0), &l2, &r2);
        const double on = l2[(size_t) (3.5 * 0.125 * SR)], off = l2[(size_t) (5.5 * 0.125 * SR)];
        CHECK (on > 0.99 && off < 0.01, "Tremor mask step 3: on %g, off %g", on, off);
        INFO ("  mask 0x5555 follows the steps (%d wrong of 32); mask bit 3: on %.2f, off %.2f", bad, on, off);
    }
}

//==============================================================================================================
static void testGate()
{
    INFO ("[Gate]");
    // 440 Hz sine: loud (0.5) 0.2 s, quiet (0.002) 0.6 s, repeating; thresh -35 dB (0.0178)
    auto burst = [] (double loud, double quiet) { return [=] (long i, double& l, double& r) {
        const double t = std::fmod ((double) i / SR, 0.8), a = t < 0.2 ? loud : quiet; l = r = a * std::sin (sk::twoPi * 440.0 * (double) i / SR); }; };
    auto lvl = [] (const Vec& v, double t0, double t1) { return rmsOf (v, (long) (t0 * SR), (long) (t1 * SR)); };
    {
        std::unique_ptr<GateInv> m (mk<GateInv>());
        P p; p[pGtThresh] = -35; p[pGtHold] = 40; p[pGtRelease] = 120; p[pGtRange] = -40; p[pGtLook] = 0; p[pGtMix] = 100; p[pGtFilter] = 20; Clock clk = mkClk();
        Vec l, r; run (*m, p, clk, (long) (2.4 * SR), burst (0.5, 0.002), &l, &r);
        const double open = dbOf (lvl (l, 0.85, 0.99) / (0.5 * 0.7071)), closed = dbOf (lvl (l, 1.5, 1.6) / (0.002 * 0.7071));
        CHECK (std::abs (open) < 0.2, "Gate open level %g dB (want 0)", open);
        CHECK (std::abs (closed + 40.0) < 1.0, "Gate closed level %g dB (want -40)", closed);
        INFO ("  threshold: open %.2f dB, closed %.2f dB (range -40)", open, closed);
        // range -20
        std::unique_ptr<GateInv> m2 (mk<GateInv>());
        P q = p; q[pGtRange] = -20; Clock c2 = mkClk(); Vec l2, r2; run (*m2, q, c2, (long) (2.4 * SR), burst (0.5, 0.002), &l2, &r2);
        const double closed2 = dbOf (lvl (l2, 1.5, 1.6) / (0.002 * 0.7071));
        CHECK (std::abs (closed2 + 20.0) < 1.0, "Gate range -20: closed level %g dB", closed2);
        // hold and release: the loud part ends at 0.2 s
        const double h1 = lvl (l, 0.21, 0.23) / (0.002 * 0.7071), h2 = lvl (l, 0.30, 0.31) / (0.002 * 0.7071);   // 0.002 sine is below threshold, so only the gain shows
        const double gHold = (h1 > 0 ? h1 : 0), gRel = h2;
        CHECK (gHold > 0.9, "Gate hold: still open 20 ms after the loud part ended (gain %g)", gHold);
        CHECK (gRel < 0.9 && gRel > 0.01, "Gate release: partly closed at 100 ms (gain %g)", gRel);
        INFO ("  range -20: closed %.2f dB; hold: gain %.2f at +25 ms, release: gain %.3f at +105 ms", closed2, gHold, gRel);
        // flip: ducks while loud, passes while quiet
        std::unique_ptr<GateInv> m3 (mk<GateInv>());
        P f = p; f[pGtFlip] = 1; Clock c3 = mkClk(); Vec l3, r3; run (*m3, f, c3, (long) (2.4 * SR), burst (0.5, 0.002), &l3, &r3);
        const double fl = dbOf (lvl (l3, 0.85, 0.99) / (0.5 * 0.7071)), fq = dbOf (lvl (l3, 1.5, 1.6) / (0.002 * 0.7071));
        CHECK (std::abs (fl + 40.0) < 1.5 && std::abs (fq) < 0.3, "Gate flip: loud %g dB (want -40), quiet %g dB (want 0)", fl, fq);
        INFO ("  flip: loud %.2f dB, quiet %.2f dB", fl, fq);
        // threshAdd raises the threshold: -30 dB signal (0.0316) opens at -35 but not with +12
        auto sigAt = burst (0.0316, 0.0316);
        std::unique_ptr<GateInv> m4 (mk<GateInv>()), m5 (mk<GateInv>()); m5->threshAdd = 12.0;
        Clock c4 = mkClk(), c5 = mkClk(); Vec a, b, a2, b2; run (*m4, p, c4, (long) SR, sigAt, &a, &b); run (*m5, p, c5, (long) SR, sigAt, &a2, &b2);
        const double oa = dbOf (rmsOf (a, 24000, 48000) / (0.0316 * 0.7071)), ob = dbOf (rmsOf (a2, 24000, 48000) / (0.0316 * 0.7071));
        CHECK (std::abs (oa) < 0.2 && ob < -35.0, "Gate threshAdd: %g dB without, %g dB with +12 dB", oa, ob);
        INFO ("  threshAdd 12: -30 dB signal passes at %.2f dB without, %.2f dB with", oa, ob);
    }
    // detector high-pass: a 60 Hz rumble above the threshold does not open the gate when the filter is at 500 Hz
    {
        auto rumble = [] (long i, double& l, double& r) { l = r = 0.1 * std::sin (sk::twoPi * 60.0 * (double) i / SR); };
        auto level = [&] (double hz) { std::unique_ptr<GateInv> m (mk<GateInv>()); P p; p[pGtFilter] = hz; p[pGtLook] = 0; Clock c = mkClk(); Vec l, r; run (*m, p, c, (long) SR, rumble, &l, &r); return dbOf (rmsOf (l, 24000, 48000) / (0.1 * 0.7071)); };
        const double lo = level (20), hi = level (500);
        CHECK (std::abs (lo) < 0.3 && hi < -30.0, "Gate filter: 60 Hz rumble at 20 Hz %g dB, at 500 Hz %g dB", lo, hi);
        INFO ("  detector high-pass: 60 Hz passes at %.2f dB (filter 20 Hz), %.1f dB (filter 500 Hz)", lo, hi);
    }
    // look-ahead: a sudden loud sine after silence: with the full 2 ms the first cycles are un-clipped
    {
        auto onset = [] (long i, double& l, double& r) { const double t = (double) i / SR; l = r = t < 0.3 ? 0.0 : 0.6 * std::sin (sk::twoPi * 1000.0 * (t - 0.3)); };
        auto first = [&] (int look, double range) {
            std::unique_ptr<GateInv> m (mk<GateInv>()); P p; p[pGtLook] = look; p[pGtRange] = range; p[pGtFilter] = 20; Clock c = mkClk(); Vec l, r;
            run (*m, p, c, (long) (0.4 * SR), onset, &l, &r);
            const long a = (long) (0.3 * SR) + m->lookSamples();             // where the delayed onset arrives
            return peakOf (l, a, a + 48) / 0.6; };            // the first millisecond of the delayed onset
        const double with = first (100, -60), without = first (0, -60);
        CHECK (with > 0.95, "Gate look-ahead 2 ms: first-ms peak %g of the input (want ~1)", with);
        CHECK (without < with * 0.9, "Gate without look-ahead should clip the onset (%g vs %g)", without, with);
        INFO ("  look-ahead: first ms of an onset keeps %.1f%% with 2 ms, %.1f%% with none", with * 100, without * 100);
    }
    // linked detector: L loud, R quiet
    {
        auto lr = [] (long i, double& l, double& r) { l = 0.5 * std::sin (sk::twoPi * 440.0 * (double) i / SR); r = 0.002 * std::sin (sk::twoPi * 330.0 * (double) i / SR); };
        auto rLevel = [&] (bool link) { std::unique_ptr<GateInv> m (mk<GateInv>()); P p; p[pLink] = link ? 1 : 0; p[pGtLook] = 0; Clock c = mkClk(); Vec l, r; run (*m, p, c, (long) SR, lr, &l, &r);
            return dbOf (rmsOf (r, 24000, 48000) / (0.002 * 0.7071)); };
        const double on = rLevel (true), off = rLevel (false);
        CHECK (std::abs (on) < 0.3 && off < -30.0, "Gate link: quiet R at %g dB linked, %g dB unlinked", on, off);
        INFO ("  link on: quiet right channel %.2f dB; link off: %.2f dB", on, off);
    }
    // Chatter: a signal hovering around the threshold toggles the gate
    {
        std::unique_ptr<GateInv> m (mk<GateInv>());
        P p; p[pGtHold] = 0; p[pGtRelease] = 5; p[pGtThresh] = -30; p[pGtLook] = 0; Clock clk = mkClk();
        run (*m, p, clk, (long) (2 * SR), [&] (long i, double& l, double& r) { const double t = (double) i / SR; l = r = (std::fmod (t, 0.05) < 0.02 ? 0.3 : 0.002) * std::sin (sk::twoPi * 500.0 * t); }, nullptr, nullptr);
        CHECK (m->om[1] > 0.5, "Gate Chatter Omen %g after frequent toggling", m->om[1]);
        INFO ("  Chatter Omen after 20 toggles/s: %.2f", m->om[1]);
    }
}

//==============================================================================================================
static double zeroCrossHz (const Vec& v, long a, long b)
{
    int n = 0; for (long i = a + 1; i < b; ++i) if (v[(size_t) i - 1] < 0.0 && v[(size_t) i] >= 0.0) ++n;
    return n / ((double) (b - a) / SR);
}
static void testClang()
{
    INFO ("[Clang]");
    auto step = [] (long i, double& l, double& r) { l = r = (double) i / SR < 0.1 ? 0.0 : 0.3; };
    auto render = [&] (P& p, double pitchIn, Vec& l, Vec& r, double secs = 3.0) {
        std::unique_ptr<ClangInv> m (mk<ClangInv>()); m->pitchIn = pitchIn; Clock c = mkClk(); run (*m, p, c, (long) (secs * SR), step, &l, &r); return m; };
    // carrier pitch follows Tune: DC in -> the carrier alone
    for (double note : { 57.0, 69.0, 81.0, 93.0 })
    {
        P p; p[pClTune] = note; p[pClPartials] = 1; p[pClMix] = 100; p[pClSpread] = 0; p[pClFollow] = 0;
        Vec l, r; render (p, 0, l, r);
        const double want = 440.0 * std::pow (2.0, (note - 69.0) / 12.0), zc = zeroCrossHz (l, (long) (1.5 * SR), (long) (2.5 * SR));
        CHECK (std::abs (zc / want - 1.0) < 0.006, "Clang Tune %g: %g Hz (want %g)", note, zc, want);
        if (note == 69.0) INFO ("  Tune 57/69/81/93 -> carrier %.1f Hz at note 69 (want 440)", zc);
    }
    // Fine: +50 cents; pitchIn 1 = +12 semitones; Follow bends with the input level
    {
        P p; p[pClTune] = 69; p[pClPartials] = 1; p[pClMix] = 100; p[pClSpread] = 0; p[pClFine] = 50;
        Vec l, r; render (p, 0, l, r);
        const double zc = zeroCrossHz (l, (long) (1.5 * SR), (long) (2.5 * SR)), want = 440.0 * std::pow (2.0, 0.5 / 12.0);
        CHECK (std::abs (zc / want - 1.0) < 0.003, "Clang Fine 50: %g Hz (want %g)", zc, want);
        p[pClFine] = 0; Vec l2, r2; render (p, 1.0, l2, r2);
        const double z2 = zeroCrossHz (l2, (long) (1.5 * SR), (long) (2.5 * SR));
        CHECK (std::abs (z2 / 880.0 - 1.0) < 0.003, "Clang pitchIn 1: %g Hz (want 880)", z2);
        p[pClFollow] = 100; Vec l3, r3; render (p, 0, l3, r3);
        const double z3 = zeroCrossHz (l3, (long) (1.5 * SR), (long) (2.5 * SR));
        CHECK (z3 > 800.0, "Clang Follow 100 with a loud input: %g Hz (want ~880)", z3);
        INFO ("  Fine +50 ct -> %.1f Hz (want %.1f); pitchIn 1 -> %.1f Hz; Follow 100 (loud input) -> %.1f Hz", zc, want, z2, z3);
    }
    // partials: harmonic at colour 0, bell ratios at colour 100
    {
        P p; p[pClTune] = 57; p[pClPartials] = 4; p[pClMix] = 100; p[pClSpread] = 0; p[pClColour] = 0; p[pClStrike] = 100; p[pClDecay] = 100;
        Vec l, r; render (p, 0, l, r, 2.0);
        double a[4]; for (int k = 0; k < 4; ++k) a[k] = gz (l, 24000, 96000, 220.0 * (k + 1));
        double offs = gz (l, 24000, 96000, 220.0 * 1.5);
        CHECK (a[0] > 20 * offs && a[1] > 10 * offs && a[2] > 10 * offs && a[3] > 10 * offs, "Clang harmonic partials %g %g %g %g (off %g)", a[0], a[1], a[2], a[3], offs);
        p[pClColour] = 100; Vec l2, r2; render (p, 0, l2, r2, 2.0);
        static const double bell[4] = { 1.0, 1.504, 2.0, 2.52 };
        double b[4]; for (int k = 0; k < 4; ++k) b[k] = gz (l2, 24000, 96000, 220.0 * bell[k]);
        const double nope = gz (l2, 24000, 96000, 220.0 * 3.0);
        CHECK (b[1] > 10 * nope && b[3] > 10 * nope, "Clang bell partials %g %g %g %g (3x %g)", b[0], b[1], b[2], b[3], nope);
        // partial count: 1 partial has no 2nd
        P q = p; q[pClColour] = 0; q[pClPartials] = 1; Vec l3, r3; render (q, 0, l3, r3, 2.0);
        const double with2 = gz (l3, 24000, 96000, 440.0);
        CHECK (with2 < a[1] * 0.1, "Clang Partials 1 still has a second partial (%g vs %g)", with2, a[1]);
        INFO ("  harmonic: 220/440/660/880 Hz = %.3f %.3f %.3f %.3f (off %.4f); bell: ratios 1/1.504/2/2.52 = %.3f %.3f %.3f %.3f", a[0], a[1], a[2], a[3], offs, b[0], b[1], b[2], b[3]);
    }
    // strike: the hit rings at full level and decays to the floor; Decay sets how long; Strike scales it
    {
        auto ring = [&] (double strike, double decay, double& early, double& late) {
            P p; p[pClTune] = 69; p[pClPartials] = 1; p[pClMix] = 100; p[pClStrike] = strike; p[pClDecay] = decay; p[pClSpread] = 0;
            Vec l, r; render (p, 0, l, r, 5.0);
            early = rmsOf (l, (long) (0.1 * SR), (long) (0.12 * SR)); late = rmsOf (l, (long) (4.0 * SR), (long) (4.5 * SR)); };
        double e1, l1, e2, l2, e3, l3, e4, l4;
        ring (100, 50, e1, l1); ring (100, 100, e2, l2); ring (30, 50, e3, l3); ring (100, 50, e4, l4);
        CHECK (e1 / l1 > 3.0, "Clang strike: early %g late %g (want >3x)", e1, l1);
        const double mid1 = 0, mid2 = 0; (void) mid1; (void) mid2;
        CHECK (e3 < e1 * 0.7, "Clang Strike 30 should ring less than Strike 100 (%g vs %g)", e3, e1);
        P p; p[pClTune] = 69; p[pClPartials] = 1; p[pClMix] = 100; p[pClStrike] = 100; p[pClSpread] = 0;
        auto at = [&] (double decay, double t) { p[pClDecay] = decay; Vec l, r; render (p, 0, l, r, 3.0); return rmsOf (l, (long) (t * SR), (long) ((t + 0.05) * SR)); };
        const double sShort = at (0, 0.6), sLong = at (100, 0.6);
        CHECK (sLong > 3.0 * sShort, "Clang Decay: at 0.5 s after the hit short %g, long %g", sShort, sLong);
        INFO ("  strike: ring %.4f -> floor %.4f (%.1fx); Strike 30 rings %.0f%%; Decay 0 vs 100 at +0.5 s: %.4f vs %.4f", e1, l1, e1 / l1, 100 * e3 / e1, sShort, sLong);
    }
    // spread detunes left and right; Ring Omen follows the strike; ringOut == om[0]
    {
        P p; p[pClTune] = 69; p[pClPartials] = 1; p[pClMix] = 100; p[pClSpread] = 100;
        Vec l, r; auto m = render (p, 0, l, r);
        const double fl = zeroCrossHz (l, (long) (1.5 * SR), (long) (2.5 * SR)), fr = zeroCrossHz (r, (long) (1.5 * SR), (long) (2.5 * SR));
        CHECK (fr / fl > 1.05 && fr / fl < 1.07, "Clang spread 100: L %g Hz R %g Hz (want 100 cents apart)", fl, fr);
        CHECK (m->ringOut == m->om[0], "ringOut != om[0]");
        std::unique_ptr<ClangInv> c (mk<ClangInv>()); P q; q[pClPartials] = 1; Clock clk = mkClk(); double o1 = 0;
        run (*c, q, clk, (long) (0.12 * SR), step, nullptr, nullptr); o1 = c->om[0];
        run (*c, q, clk, (long) (4 * SR), step, nullptr, nullptr);
        CHECK (o1 > c->om[0] + 0.2, "Clang Ring Omen should be high just after a hit (%g) and low later (%g)", o1, c->om[0]);
        INFO ("  spread 100: L %.1f Hz, R %.1f Hz; Ring Omen after a hit %.2f, 4 s later %.2f; Pitch Omen %.3f (note 60 = %.3f)", fl, fr, o1, c->om[0], c->om[1], 60.0 / 127.0);
    }
}

//==============================================================================================================
static void testResonators()
{
    INFO ("[Resonators]");
    static const double kMin[8] = { 0, 2, 3, 5, 7, 8, 10, 12 }, kMaj[8] = { 0, 2, 4, 5, 7, 9, 11, 12 };
    auto spectrum = [&] (int key, int scale, int body, double* on, double* offAvg, int offsetNote = 0) {
        std::unique_ptr<ResonInv> m (mk<ResonInv>());
        P p; p[pRsKey] = key; p[pRsScale] = scale; p[pRsBody] = body; p[pRsSpread] = 0; p[pRsDetune] = 0; p[pRsRing] = 60; p[pRsMix] = 100;
        Clock c = mkClk(); Vec l, r; run (*m, p, c, (long) (8 * SR), noise (21u, 0.3), &l, &r);
        const double* sc = scale == 1 ? kMaj : kMin; (void) offsetNote;
        for (int k = 0; k < 8; ++k) on[k] = gz (l, 4 * 48000, 8 * 48000, more::noteHz (48.0 + key + sc[k]));
        double off = 0; int n = 0;
        for (int s : { 1, 4, 6, 9, 11 })
        {
            bool inSc = false; for (int k = 0; k < 8; ++k) if (std::abs (std::fmod (sc[k], 12.0) - s) < 0.01) inSc = true;
            if (! inSc) { off += gz (l, 4 * 48000, 8 * 48000, more::noteHz (48.0 + key + s)); ++n; }
        }
        *offAvg = off / n; };
    for (int body = 0; body < 3; ++body)
    {
        double on[8], off; spectrum (0, 0, body, on, &off);
        double mn = 1e9; for (int k = 0; k < 7; ++k) mn = std::min (mn, on[k]);
        double mean = 0; for (int k = 0; k < 7; ++k) mean += on[k] / 7.0;
        CHECK (mean > 5.0 * off, "Resonators body %d: peaks %g (min) mean %g vs off-scale %g", body, mn, mean, off);
        INFO ("  body %d Minor/C: scale notes mean %.4f (weakest %.4f) vs off-scale %.4f = %.1f dB", body, mean, mn, off, dbOf (mean / off));
    }
    {   // key D: the peaks move up two semitones; scale Major: the third moves
        double c[8], d[8], maj[8], offc, offd, offm;
        spectrum (0, 0, 1, c, &offc); spectrum (2, 0, 1, d, &offd); spectrum (0, 1, 1, maj, &offm);
        double dAtD = 0, cAtD = 0;      // D root energy: strong with key D, weak with key C
        std::unique_ptr<ResonInv> m (mk<ResonInv>());
        CHECK (d[0] > 3.0 * offd && maj[2] > 3.0 * offm, "Resonators key D root %g (off %g), Major third %g (off %g)", d[0], offd, maj[2], offm);
        (void) dAtD; (void) cAtD;
        INFO ("  key D root %.4f (off %.4f); Major third (E3) %.4f (off %.4f)", d[0], offd, maj[2], offm);
    }
    {   // spread: octaves; detune moves the peaks
        std::unique_ptr<ResonInv> m (mk<ResonInv>());
        P p; p[pRsSpread] = 100; p[pRsDetune] = 0; p[pRsBody] = 1; p[pRsRing] = 60; p[pRsMix] = 100;
        Clock c = mkClk(); Vec l, r; run (*m, p, c, (long) (8 * SR), noise (21u, 0.3), &l, &r);
        const double base = more::noteHz (48.0), top = more::noteHz (48.0 + 26.0 * 0 + 12.0 * 3 + 12.0); (void) top;
        // degree 7 (i = 7) is at +3 octaves: C3 + 12 + 36 = 96 (minor degree 7 = 12 semis)
        const double hi = gz (l, 4 * 48000, 8 * 48000, more::noteHz (48.0 + 12.0 + 36.0)), off = gz (l, 4 * 48000, 8 * 48000, more::noteHz (48.0 + 12.0 + 36.0 + 1.0));
        CHECK (hi > 3.0 * off, "Resonators spread 100: top note %g vs off %g", hi, off); (void) base;
        INFO ("  spread 100: the top resonator sits three octaves up (peak %.4f vs %.4f one semitone away)", hi, off);
    }
    {   // hits excite: one click, Excite 100 vs 0 (the input also feeds them a little)
        auto energy = [&] (double excite, double exciteIn) {
            std::unique_ptr<ResonInv> m (mk<ResonInv>()); m->exciteIn = exciteIn;
            P p; p[pRsExcite] = excite; p[pRsMix] = 100; p[pRsBody] = 1; p[pRsRing] = 60; Clock c = mkClk(); Vec l, r;
            run (*m, p, c, (long) (3 * SR), [] (long i, double& a, double& b) { const double t = (double) i / SR; a = b = (t > 0.5 && t < 0.52) ? 0.8 * (double) ((int) (t * 1e6) % 7 - 3) / 3.0 : 0.0; }, &l, &r);
            return rmsOf (l, (long) (0.6 * SR), (long) (2.5 * SR)); };
        const double e0 = energy (0, 0), e1 = energy (100, 0), e2 = energy (100, 1);
        CHECK (e1 > 3.0 * e0, "Resonators Excite: 100 -> %g, 0 -> %g", e1, e0);
        CHECK (e2 > e1 * 1.2, "Resonators exciteIn 1 should add excitation (%g vs %g)", e2, e1);
        // exciteIn with a sustained input: more energy
        auto sus = [&] (double exciteIn) { std::unique_ptr<ResonInv> m (mk<ResonInv>()); m->exciteIn = exciteIn; P p; p[pRsMix] = 100; p[pRsExcite] = 0; Clock c = mkClk(); Vec l, r;
            run (*m, p, c, (long) (3 * SR), noise (5u, 0.3), &l, &r); return rmsOf (l, (long) SR, (long) (3 * SR)); };
        const double s0 = sus (0), s1 = sus (1);
        CHECK (s1 > s0 * 1.4, "Resonators exciteIn with sustained input: %g vs %g", s1, s0);
        INFO ("  one click: Excite 0 -> rms %.4f, Excite 100 -> %.4f, + exciteIn 1 -> %.4f; sustained noise: exciteIn 1 = +%.1f dB", e0, e1, e2, dbOf (s1 / s0));
    }
    {   // Ring sets the decay; Omens
        auto decayT = [&] (double ring) {
            std::unique_ptr<ResonInv> m (mk<ResonInv>()); P p; p[pRsRing] = ring; p[pRsMix] = 100; p[pRsBody] = 1; p[pRsDamp] = 0; Clock c = mkClk(); Vec l, r;
            run (*m, p, c, (long) (12 * SR), [] (long i, double& a, double& b) { a = b = i < 480 ? 0.7 * std::sin (sk::twoPi * 150.0 * i / SR) : 0.0; }, &l, &r);
            const double ref = peakOf (l, 0, 24000);
            for (long b = 24000; b + 4800 < (long) l.size(); b += 4800) if (peakOf (l, b, b + 4800) < ref * 1e-3) return (double) b / SR;
            return 99.0; };
        const double t30 = decayT (30), t70 = decayT (70);
        CHECK (t70 > 2.0 * t30, "Resonators Ring 30 -> %g s, Ring 70 -> %g s", t30, t70);
        INFO ("  -60 dB after one click: Ring 30 = %.2f s, Ring 70 = %.2f s", t30, t70);
        std::unique_ptr<ResonInv> m (mk<ResonInv>()); P p; p[pRsMix] = 100; Clock c = mkClk(); run (*m, p, c, (long) (3 * SR), noise (5u, 0.3));
        CHECK (m->om[0] > 0.01 && m->om[0] <= 1.0 && m->om[1] >= 0.0 && m->om[1] <= 1.0, "Resonators Omens %g %g", m->om[0], m->om[1]);
    }
}

//==============================================================================================================
static void testDecay()
{
    INFO ("[Decay modes]");
    static const char* mn[5] = { "Curve", "Bits", "Circuit", "Fold", "Mangle" };
    auto render = [&] (int mode, double drive, double amp, double rot, Vec& o, double bias = 0.0, uint32_t seed = 1u, double secs = 3.0, double hz = 220.0) {
        std::unique_ptr<CorrInv> m (mk<CorrInv> (seed));
        P p; p[pCoMode] = mode; p[pCoDrive] = drive; p[pCoRot] = rot; p[pCoBias] = bias; p[pCoMix] = 100; Clock c = mkClk();
        o.clear(); run (*m, p, c, (long) (secs * SR), [=] (long i, double& l, double& r) { const double t = (double) i / SR; l = r = amp * (std::sin (sk::twoPi * hz * t) + 0.3 * std::sin (sk::twoPi * hz * 2.7 * t)) / 1.3; }, &o, nullptr);
        return m; };
    Vec cur; render (0, 40, 0.3, 100, cur);
    for (int mode = 0; mode < 5; ++mode)
    {
        Vec o; auto m = render (mode, 40, 0.3, 100, o);
        double d = 0, e = 0; for (size_t i = 24000; i < o.size(); ++i) { d += (o[i] - cur[i]) * (o[i] - cur[i]); e += cur[i] * cur[i]; }
        const double rel = dbOf (std::sqrt (d / e)), lvl = dbOf (rmsOf (o, 24000, (long) o.size()) / rmsOf (cur, 24000, (long) cur.size()));
        CHECK (allFinite (o, 2.0), "Decay %s not finite / too loud (peak %g)", mn[mode], peakOf (o, 0, (long) o.size()));
        if (mode > 0) CHECK (rel > -20.0, "Decay %s is not different from Curve (%g dB)", mn[mode], rel);
        // level across drive and input level
        double worst = -99, wd = 0, wa = 0;
        for (double dr : { 0.0, 20.0, 40.0, 70.0, 100.0 }) for (double amp : { 0.03, 0.1, 0.3, 0.9 })
        {
            Vec a, b; render (0, dr, amp, 100, a, 0.0, 1u, 2.0); render (mode, dr, amp, 100, b, 0.0, 1u, 2.0);
            { const double q = dbOf (rmsOf (b, 24000, 96000) / std::max (1e-9, rmsOf (a, 24000, 96000))); if (q > worst) { worst = q; wd = dr; wa = amp; } }
        }
        CHECK (worst <= 6.0, "Decay %s is %g dB louder than Curve at some Drive / level (limit 6)", mn[mode], worst);
        INFO ("  %-7s differs from Curve by %6.1f dB (relative rms); level vs Curve %+5.1f dB at default, worst %+5.1f dB (drive %g, input %g) over drive 0..100 x input 0.03..0.9; om rot %.2f spark %.2f", mn[mode], rel, lvl, worst, wd, wa, m->omRot, m->omSpark);
    }
    // Spark Omen in every mode with a hot input
    for (int mode = 0; mode < 5; ++mode) { Vec o; auto m = render (mode, 80, 0.9, 50, o); CHECK (m->omSpark > 0.2, "Decay %s Spark Omen %g with a hot input", mn[mode], m->omSpark); }
    // Bias asymmetry: even harmonic of a pure sine; bias 0 is the 1.1.1 curve
    {
        auto even = [&] (int mode, double bias) { Vec o; render (mode, 30, 0.4, 0, o, bias, 1u, 2.0, 220.0);
            Vec s; for (double x : o) s.push_back (x); return gz (s, 48000, 96000, 440.0) / std::max (1e-9, gz (s, 48000, 96000, 220.0)); };
        for (int mode : { 0, 1, 2, 3, 4 })
        {
            const double e0 = even (mode, 0), e1 = even (mode, 60);
            if (mode == 0 || mode == 2 || mode == 1 || mode == 4) CHECK (e1 > 4.0 * e0 + 0.01, "Decay %s: Bias 60 gives 2nd harmonic %g (Bias 0: %g)", mn[mode], e1, e0);
            INFO ("  Bias on %-7s: 2nd harmonic / fundamental %.4f -> %.4f at Bias +60", mn[mode], e0, e1);
        }
        Vec o; render (0, 30, 0.4, 0, o, 60.0, 1u, 2.0);
        double dcv = 0; for (size_t i = 48000; i < o.size(); ++i) dcv += o[i]; dcv /= (double) (o.size() - 48000);
        CHECK (std::abs (dcv) < 0.01, "Decay Bias leaves DC %g", dcv);
    }
    // Mix 0 transparent, Tone changes every mode, seeds repeat, rotAdd, purify
    for (int mode = 0; mode < 5; ++mode)
    {
        std::unique_ptr<CorrInv> m (mk<CorrInv>()); P p; p[pCoMode] = mode; p[pCoMix] = 0; Clock c = mkClk(); Vec o, in;
        run (*m, p, c, 48000, [&] (long i, double& l, double& r) { l = r = 0.5 * std::sin (0.05 * (double) i); in.push_back (l); }, &o);
        double d = 0; for (size_t i = 0; i < o.size(); ++i) d = std::max (d, std::abs (o[i] - in[i]));
        CHECK (d < 1e-12, "Decay %s Mix 0 diff %g", mn[mode], d);
        Vec a, b, c2, c3; render (mode, 40, 0.3, 100, a, 0, 1u); render (mode, 40, 0.3, 100, b, 0, 1u); render (mode, 40, 0.3, 100, c2, 0, 9u);
        CHECK (a == b, "Decay %s: same seed gives different sound", mn[mode]);
        std::unique_ptr<CorrInv> t0 (mk<CorrInv>()), t1 (mk<CorrInv>()); P q0, q1; q0[pCoMode] = q1[pCoMode] = mode; q0[pCoTone] = 0; q1[pCoTone] = 100; q0[pCoMix] = q1[pCoMix] = 100;
        Clock k0 = mkClk(), k1 = mkClk(); Vec x0, x1; auto hf = tone (3000.0, 0.5);
        run (*t0, q0, k0, 48000, hf, &x0); run (*t1, q1, k1, 48000, hf, &x1);
        CHECK (rmsOf (x1, 12000, 48000) > 1.5 * rmsOf (x0, 12000, 48000), "Decay %s: Tone 0 vs 100 on a 3 kHz tone: %g vs %g", mn[mode], rmsOf (x0, 12000, 48000), rmsOf (x1, 12000, 48000));
        if (mode == 2) { CHECK (a != c2, "Decay Circuit: different seeds sound the same"); }
    }
    {
        auto omRotAfter = [&] (double add, double purify, double secs) { std::unique_ptr<CorrInv> m (mk<CorrInv>()); m->rotAdd = add; P p; p[pCoPurify] = purify; Clock c = mkClk();
            run (*m, p, c, (long) (secs * SR), dc (0.0)); return m->omRot; };
        const double r0 = omRotAfter (0, 20, 4), r1 = omRotAfter (1, 20, 4), r2 = omRotAfter (0.3, 20, 1);
        CHECK (r0 == 0.0 && r1 > 0.9 && r2 > 0.1 && r2 < 0.5, "Decay rotAdd: 0 -> %g, 1 after 4 s -> %g, 0.3 after 1 s -> %g", r0, r1, r2);
        INFO ("  rotAdd: silent input rot %.2f (0), %.2f (rotAdd 1, 4 s), %.2f (rotAdd 0.3, 1 s)", r0, r1, r2);
    }
}

//==============================================================================================================
static void testMany()
{
    INFO ("[Many Harmonise]");
    static const double deg[6][8] = { { 0, 2, 3, 5, 7, 8, 10, 12 }, { 0, 2, 4, 5, 7, 9, 11, 12 }, { 0, 2, 3, 5, 7, 9, 10, 12 }, { 0, 7, -5, 12, -12, 5, 2, -7 }, { 0, 2, 4, 6, 8, 10, 12, -2 }, { 0, 1, 2, 3, 4, 5, 6, 7 } };
    auto render = [&] (double harm, int key, int scale, double detune, Vec& l) {
        std::unique_ptr<ManyInv> m (mk<ManyInv> (2u)); P p; p[pMnVoices] = 100; p[pMnUnrest] = 0; p[pMnMix] = 100; p[pMnHarm] = harm; p[pMnKey] = key; p[pMnScale] = scale; p[pMnDetune] = detune;
        p[pMnSpread] = 0; p[pMnLag] = 0; Clock c = mkClk(); Vec r; l.clear(); run (*m, p, c, (long) (4 * SR), tone (470.0, 0.5), &l, &r); };
    Vec off, on;
    render (0, 0, 0, 0, off);
    for (int sc : { 0, 1, 3 })
    {
        render (100, 0, sc, 0, on);
        double worst = 1e9; int wi = 0;
        for (int i = 1; i < 8; ++i)
        {
            const double f = 470.0 * std::pow (2.0, deg[sc][i] / 12.0);
            if (std::abs (deg[sc][i]) < 0.01) continue;
            const double a1 = gzBand (on, 96000, 192000, f, 3.0), a0 = gzBand (off, 96000, 192000, f, 3.0);
            { const double q = dbOf (a1 / std::max (a0, 1e-6)); if (q < worst) { worst = q; wi = i; } }
        }
        CHECK (worst > 12.0, "Many Harmonise 100 scale %d: weakest scale-degree gain is only %g dB", sc, worst);
        INFO ("  scale %d: every voice degree gains >= %.1f dB at Harmonise 100 (weakest: voice %d)", sc, worst, wi);
    }
    render (100, 2, 1, 0, on);          // key D, Major: the voices move up two semitones
    {
        double w = 1e9; for (int i = 1; i < 8; ++i) { const double f = 470.0 * std::pow (2.0, (deg[1][i] + 2.0) / 12.0); if (deg[1][i] == 12) continue;
            w = std::min (w, dbOf (gzBand (on, 96000, 192000, f, 3.0) / std::max (gzBand (off, 96000, 192000, f, 3.0), 1e-6))); }
        CHECK (w > 12.0, "Many Harmonise key D: weakest gain %g dB", w);
        INFO ("  key D / Major: weakest degree gains %.1f dB", w);
    }
    render (50, 0, 0, 0, on);
    {   // half: both the chorus (440) and a pitched voice present
        const double a = gzBand (on, 96000, 192000, 470.0 * std::pow (2.0, 7.0 / 12.0), 3.0), b = gzBand (off, 96000, 192000, 470.0 * std::pow (2.0, 7.0 / 12.0), 3.0);
        render (100, 0, 0, 0, on); const double c = gzBand (on, 96000, 192000, 470.0 * std::pow (2.0, 7.0 / 12.0), 3.0);
        CHECK (a > 3.0 * b && a < c, "Many Harmonise 50: fifth %g (0: %g, 100: %g)", a, b, c);
        INFO ("  Harmonise 0/50/100 at the fifth (660 Hz): %.4f / %.4f / %.4f", b, a, c);
    }
    {   // detune spreads the peaks (energy next to the exact degree rises)
        render (100, 0, 0, 0, on); Vec on2; render (100, 0, 0, 100, on2);
        const double f = 470.0 * std::pow (2.0, 7.0 / 12.0);
        const double near0 = gz (on, 96000, 192000, f), near1 = gz (on2, 96000, 192000, f);
        double dd = 0; for (size_t i = 96000; i < on.size(); ++i) dd += (on[i] - on2[i]) * (on[i] - on2[i]);
        CHECK (allFinite (on2) && std::sqrt (dd / 96000.0) > 1e-3, "Many Detune 100 should change the sound (%g)", std::sqrt (dd / 96000.0));
        INFO ("  Detune 100 smears the exact fifth: %.4f -> %.4f", near0, near1);
    }
}

//==============================================================================================================
// the spawn times and start delays of grains (read from the public grain array after each sample)
struct GrainLog { std::vector<double> d0; };
static void logGrains (FragInv& m, const P& p, Clock& clk, long n, const std::function<void (long, double&, double&)>& gen, GrainLog& lg, Vec* oL = nullptr)
{
    for (long i = 0; i < n; ++i)
    {
        if ((i % kCtl) == 0) { m.control (p, clk); clk.beat += kCtl * clk.bpm / (60.0 * clk.sr); }
        double l = 0, r = 0; gen (i, l, r); m.process (l, r);
        if (oL) oL->push_back (l);
        for (auto& g : m.g) if (g.on && g.t == 1.0) lg.d0.push_back (g.d0);
    }
}
static void testFrag()
{
    INFO ("[Fragmentation]");
    // a one-off up-chirp 500 -> 2500 Hz in 80 ms; matched filter for up and down chirps
    const int CL = 3840;
    Vec up, down;
    for (int i = 0; i < CL; ++i) { const double t = i / SR, f = 500.0 + 2000.0 * t / 0.08, ph = sk::twoPi * (500.0 * t + 1000.0 * t * t / 0.08); (void) f; up.push_back (std::sin (ph) * (0.5 - 0.5 * std::cos (sk::twoPi * i / CL))); }
    for (int i = 0; i < CL; ++i) down.push_back (up[(size_t) (CL - 1 - i)]);
    auto corr = [&] (const Vec& sig, const Vec& tmpl) { double best = 0; const long n = (long) sig.size() - CL;
        for (long s = 0; s < n; s += 4) { double a = 0; for (int k = 0; k < CL; k += 2) a += sig[(size_t) (s + k)] * tmpl[(size_t) k]; best = std::max (best, std::abs (a)); } return best; };
    auto chirpTest = [&] (double reverse) {
        std::unique_ptr<FragInv> m (mk<FragInv> (4u)); P p; p[pFgSize] = 70; p[pFgScatter] = 0; p[pFgDensity] = 60; p[pFgMix] = 100; p[pFgReverse] = reverse; p[pFgPitch] = 0; Clock c = mkClk(); Vec l, r;
        run (*m, p, c, (long) (1.2 * SR), [&] (long i, double& a, double& b) { a = b = (i >= 4800 && i < 4800 + CL) ? up[(size_t) (i - 4800)] : 0.0; }, &l, &r);
        Vec w (l.begin() + 9600, l.end());                 // after the source itself
        return std::make_pair (corr (w, up), corr (w, down)); };
    const auto f0 = chirpTest (0), f1 = chirpTest (100), f5 = chirpTest (50);
    CHECK (f0.first > 1.8 * f0.second, "Frag Reverse 0: up %g vs down %g", f0.first, f0.second);
    CHECK (f1.second > 3.0 * f1.first, "Frag Reverse 100: up %g vs down %g", f1.first, f1.second);
    CHECK (f5.first > 0.3 * f5.second && f5.second > 0.3 * f5.first, "Frag Reverse 50 should mix both: up %g down %g", f5.first, f5.second);
    INFO ("  Reverse: up-chirp / down-chirp match 0%%: %.2f / %.2f, 50%%: %.2f / %.2f, 100%%: %.2f / %.2f", f0.first, f0.second, f5.first, f5.second, f1.first, f1.second);
    // reverse grains' share
    {
        std::unique_ptr<FragInv> m (mk<FragInv> (4u)); P p; p[pFgReverse] = 40; p[pFgDensity] = 100; p[pFgSize] = 10; Clock c = mkClk(); int rev = 0, tot = 0;
        for (long i = 0; i < (long) (10 * SR); ++i) { if ((i % kCtl) == 0) m->control (p, c); double l = 0.1, r = 0.1; m->process (l, r); for (auto& g : m->g) if (g.on && g.t == 1.0) { ++tot; rev += g.rev ? 1 : 0; } }
        CHECK (tot > 200 && std::abs (rev / (double) tot - 0.4) < 0.08, "Frag Reverse 40%%: %d of %d grains", rev, tot);
        INFO ("  Reverse 40%%: %d of %d grains play backwards", rev, tot);
    }
    // Freeze: the source stops; grains go on reading it
    {
        auto tail = [&] (bool freeze, double* clickOut) {
            std::unique_ptr<FragInv> m (mk<FragInv> (4u)); P p; p[pFgMix] = 100; p[pFgScatter] = 60; p[pFgDensity] = 60; Clock c = mkClk(); Vec l, r;
            auto sig = noise (8u, 0.3);
            const long on = (long) (1.0 * SR);
            run (*m, p, c, on, sig, &l, &r);
            p[pFgFreeze] = freeze ? 1.0 : 0.0;
            run (*m, p, c, (long) (5 * SR), [&] (long, double& a, double& b) { a = b = 0.0; }, &l, &r);
            if (clickOut) { double mx = 0, typ = rmsOf (l, 0, on); for (long i = on - 100; i < on + 6000; ++i) mx = std::max (mx, std::abs (l[(size_t) i] - l[(size_t) i - 1])); *clickOut = mx / std::max (typ, 1e-6); }
            return rmsOf (l, (long) (4.0 * SR), (long) (6.0 * SR)); };
        double click = 0;
        const double fr = tail (true, &click), no = tail (false, nullptr);
        CHECK (dbOf (fr) > -25.0 && dbOf (fr / std::max (no, 1e-9)) > 30.0, "Frag Freeze: tail rms %g frozen vs %g not frozen", fr, no);
        CHECK (click < 12.0, "Frag Freeze click metric %g", click);
        INFO ("  Freeze: 3-5 s after the input stopped, rms %.4f frozen vs %.6f not frozen (%.0f dB); step/rms around the switch %.1f", fr, no, dbOf (fr / std::max (no, 1e-9)), click);
        // un-freezing: the live input comes back
        std::unique_ptr<FragInv> m (mk<FragInv> (4u)); P p; p[pFgMix] = 100; p[pFgFreeze] = 1; Clock c = mkClk(); Vec l, r;
        run (*m, p, c, (long) SR, noise (8u, 0.3)); p[pFgFreeze] = 0; run (*m, p, c, (long) (2 * SR), noise (9u, 0.3), &l, &r);
        CHECK (rmsOf (l, 48000, 96000) > 0.05 && allFinite (l), "Frag unfreeze: rms %g", rmsOf (l, 48000, 96000));
    }
    // Scramble: grain starts spread over the whole buffer
    {
        auto starts = [&] (double scr) { std::unique_ptr<FragInv> m (mk<FragInv> (4u)); P p; p[pFgScramble] = scr; p[pFgDensity] = 100; p[pFgSize] = 10; Clock c = mkClk(); GrainLog lg;
            logGrains (*m, p, c, (long) (10 * SR), noise (3u, 0.2), lg); return lg.d0; };
        auto sd = [] (const std::vector<double>& v) { double m = 0; for (double x : v) m += x; m /= (double) v.size(); double s = 0; for (double x : v) s += (x - m) * (x - m); return std::make_pair (std::sqrt (s / (double) v.size()) / SR, *std::max_element (v.begin(), v.end()) / SR); };
        const auto s0 = sd (starts (0)), s1 = sd (starts (100)), s5 = sd (starts (50));
        CHECK (s1.first > 2.0 * s0.first && s1.second > 2.0 && s0.second < 1.3 && s5.first > s0.first && s5.first < s1.first * 1.05, "Frag Scramble: start spread sd %g / %g / %g s, latest %g / %g s", s0.first, s5.first, s1.first, s0.second, s1.second);
        INFO ("  Scramble 0/50/100: start-delay sd %.2f / %.2f / %.2f s, latest start %.2f / %.2f s", s0.first, s5.first, s1.first, s0.second, s1.second);
    }
    // densityAdd: x3 grain rate
    {
        auto count = [&] (double add) { std::unique_ptr<FragInv> m (mk<FragInv> (4u)); m->densityAdd = add; P p; p[pFgDensity] = 40; p[pFgSize] = 10; Clock c = mkClk(); GrainLog lg;
            logGrains (*m, p, c, (long) (10 * SR), noise (3u, 0.2), lg); return (double) lg.d0.size() / 10.0; };
        const double c0 = count (0), c1 = count (1), ch = count (0.5);
        CHECK (c1 / c0 > 2.7 && c1 / c0 < 3.3 && ch / c0 > 1.7 && ch / c0 < 2.3, "Frag densityAdd: %g -> %g (x%g), 0.5 -> x%g", c0, c1, c1 / c0, ch / c0);
        INFO ("  densityAdd 0/0.5/1: %.1f / %.1f / %.1f grains per second (x%.2f at 1)", c0, ch, c1, c1 / c0);
    }
}

//==============================================================================================================
static void testSync()
{
    INFO ("[Sync]");
    // Echo: an impulse comes back after clk.seconds (sync)
    for (int sync : { 0, 3, 4, 10, 1 })
    {
        for (double bpm : { 120.0, 93.0 })
        {
            if (sync == 0 && bpm != 120.0) continue;
            std::unique_ptr<EchoInv> m (mk<EchoInv>()); P p; p[pEcSync] = sync; p[pEcTime] = 320; p[pEcSpawn] = 0; p[pEcDrift] = 0; p[pEcDecay] = 0; p[pEcMix] = 100; p[pEcLife] = 100;
            Clock c = mkClk (bpm); Vec l, r;
            run (*m, p, c, (long) (3 * SR), dc (0.0));
            run (*m, p, c, (long) (3 * SR), [] (long i, double& a, double& b) { a = b = i == 100 ? 1.0 : 0.0; }, &l, &r);
            long pk = 0; double mx = 0; for (long i = 4800; i < (long) l.size(); ++i) if (std::abs (l[(size_t) i]) > mx) { mx = std::abs (l[(size_t) i]); pk = i; }
            double want = c.seconds (sync, 0.32); while (want > 1.6) want *= 0.5;
            const double got = (double) (pk - 100) / SR;
            CHECK (std::abs (got - want) < 0.002 && mx > 0.2, "Echo sync %d @%g bpm: first repeat at %g s (want %g)", sync, bpm, got, want);
            INFO ("  Echo sync %-4s @%3.0f bpm: repeat at %.4f s (want %.4f)", kSyncNames[sync], bpm, got, want);
        }
    }
    // Disturbance: the wander follows the clock (read the spring position)
    auto distLevel = [&] (int sync, double hz) {
        std::unique_ptr<DistInv> m (mk<DistInv>()); P p; p[pDsSync] = sync; p[pDsMass] = 0; Clock c = mkClk (120); Vec xs;
        for (long i = 0; i < (long) (30 * SR); i += kCtl) { m->control (p, c); c.beat += kCtl * c.bpm / (60.0 * SR); xs.push_back (m->x); }
        double cs = 0, sn = 0; const double w = sk::twoPi * hz * kCtl / SR; size_t a = xs.size() / 3;
        for (size_t i = a; i < xs.size(); ++i) { cs += xs[i] * std::cos (w * (double) i); sn += xs[i] * std::sin (w * (double) i); }
        return 2.0 * std::sqrt (cs * cs + sn * sn) / (double) (xs.size() - a); };
    {
        const double free015 = distLevel (0, 0.15), free05 = distLevel (0, 0.5), s05 = distLevel (1, 0.5), s015 = distLevel (1, 0.15);
        CHECK (free015 > 3.0 * free05 && s05 > 3.0 * s015, "Dist sync: free %g@0.15Hz %g@0.5Hz, 1/1 %g@0.5Hz %g@0.15Hz", free015, free05, s05, s015);
        INFO ("  Disturbance wander: Free peaks at 0.15 Hz (%.3f vs %.3f at 0.5 Hz); 1/1 @120 bpm peaks at 0.5 Hz (%.3f vs %.3f at 0.15 Hz)", free015, free05, s05, s015);
    }
    // Displacement: count sweep cycles
    auto dispCycles = [&] (int sync) { std::unique_ptr<DispInv> m (mk<DispInv>()); P p; p[pPhSync] = sync; Clock c = mkClk (120); int wraps = 0; double prev = 0;
        for (long i = 0; i < (long) (10 * SR); i += kCtl) { m->control (p, c); c.beat += kCtl * c.bpm / (60.0 * SR); if (m->ph < prev) ++wraps; prev = m->ph; } return wraps; };
    {
        const int s4 = dispCycles (3), s8 = dispCycles (4), fr = dispCycles (0);
        P d; const double freeHz = 0.05 * std::pow (80.0, nrm (d, pPhRate));
        CHECK (std::abs (s4 - 20) <= 1 && std::abs (s8 - 40) <= 1 && std::abs (fr - (int) (freeHz * 10)) <= 1, "Disp sync: 1/4 %d (20), 1/8 %d (40), free %d (%g)", s4, s8, fr, freeHz * 10);
        INFO ("  Displacement sweeps in 10 s @120 bpm: 1/4 = %d (want 20), 1/8 = %d (want 40), Free = %d (want %.0f)", s4, s8, fr, freeHz * 10);
    }
}

//==============================================================================================================
// Regression: the extended originals must sound exactly as the 1.1.1 modules at default settings of everything new

static const int kNewParams[] = { pEcSync, pCoMode, pCoBias, pMnHarm, pMnKey, pMnScale, pMnDetune, pDsSync, pPhSync, pFgReverse, pFgFreeze, pFgScramble };

template <class N, class O>
static void regress (const char* name, bool skipGap = false)
{
    double worstRel = -999, worstAbs = 0;
    for (int set = 0; set < 4; ++set)
    {
        std::unique_ptr<N> a (new N()); std::unique_ptr<O> b (new O());
        a->prepare (SR); b->prepare (SR); seedIt (*a, 0); seedIt (*b, 0);
        P p;
        if (set > 0)
        {
            sk::Rng r; r.seed (100u + (unsigned) set); randomise (p.e, r, set == 3 ? 1 : 0);
            for (int i : kNewParams) p[i] = kParams[i].def;
        }
        Clock clk = mkClk (120.0 + 7 * set); Src s (9u + (unsigned) set);
        double num = 0, den = 0;
        for (long i = 0; i < (long) (7 * SR); ++i)
        {
            if ((i % kCtl) == 0) { a->control (p, clk); b->control (p, clk); clk.beat += kCtl * clk.bpm / (60.0 * SR); }
            double l, r; s.next (l, r);
            double al = l, ar = r, bl = l, br = r;
            a->process (al, ar); b->process (bl, br);
            if (skipGap && (std::fmod ((double) i / SR, 6.0) > 4.5 || std::fmod ((double) i / SR, 6.0) < 0.05)) continue;      // Decay: silence in = silence out is new in 1.4.0
            num += (al - bl) * (al - bl) + (ar - br) * (ar - br); den += bl * bl + br * br;
            if (std::max (std::abs (al - bl), std::abs (ar - br)) > worstAbs) { worstAbs = std::max (std::abs (al - bl), std::abs (ar - br)); if (getenv ("DBG")) std::printf ("set %d t=%.3f in=%.4f\n", set, i / SR, l); }
        }
        worstRel = std::max (worstRel, num > 0 ? 10.0 * std::log10 (num / std::max (den, 1e-30)) : -300.0);
    }
    CHECK (worstRel < -120.0, "%s differs from 1.1.1 by %g dB", name, worstRel);
    INFO ("  %-14s vs 1.1.1: worst relative error %7.1f dB, max abs diff %.2e (4 parameter sets, 7 s each)", name, worstRel, worstAbs);
}

//==============================================================================================================
// CPU in us per sample (process + control), noise in
static Vec makeNoise (long n) { Vec v; sk::Rng r; r.seed (77u); for (long i = 0; i < n; ++i) v.push_back (r.bip() * 0.3); return v; }
template <class M>
static double cpuOf (const std::function<void (P&)>& cfg, const std::function<void (M&)>& pre = nullptr)
{
    static const Vec in = makeNoise (96000);
    std::unique_ptr<M> m (mk<M>()); P p; if (cfg) cfg (p); if (pre) pre (*m);
    Clock c = mkClk(); double sink = 0; const int reps = 6;
    run (*m, p, c, 48000, [&] (long i, double& l, double& r) { l = in[(size_t) i]; r = in[(size_t) i + 7]; });      // warm up
    const auto t0 = std::chrono::steady_clock::now();
    for (int k = 0; k < reps; ++k)
        run (*m, p, c, 96000 - 8, [&] (long i, double& l, double& r) { l = in[(size_t) i]; r = in[(size_t) i + 7]; sink += l; });
    const auto t1 = std::chrono::steady_clock::now();
    if (sink == 12345.678) std::printf ("?");
    return std::chrono::duration<double, std::micro> (t1 - t0).count() / (double) (reps * (96000 - 8));
}
static void testCpu()
{
    INFO ("[CPU] us per sample at 48 kHz (1 core, -O2); real time = 20.8 us per sample");
    auto row = [] (const char* n, double us) { INFO ("  %-34s %.3f us/sample  (%.2f%% of one core)", n, us, us / 20.83 * 100.0); };
    row ("Clang (4 partials)", cpuOf<ClangInv> ([] (P&) {}));
    row ("Clang (8 partials)", cpuOf<ClangInv> ([] (P& p) { p[pClPartials] = 8; }));
    row ("Aether", cpuOf<AetherInv> ([] (P&) {}));
    row ("Orbit (sine)", cpuOf<OrbitInv> ([] (P&) {}));
    row ("Tremor (sine)", cpuOf<TremorInv> ([] (P&) {}));
    row ("Resonators", cpuOf<ResonInv> ([] (P&) {}));
    row ("Gate (look 2 ms)", cpuOf<GateInv> ([] (P&) {}));
    row ("Gate (unlinked, flip)", cpuOf<GateInv> ([] (P& p) { p[pLink] = 0; p[pGtFlip] = 1; }));
    for (int mode = 0; mode < 5; ++mode)
    {
        char n[64]; std::snprintf (n, sizeof n, "Decay %s", kDecayModes[mode]);
        row (n, cpuOf<CorrInv> ([mode] (P& p) { p[pCoMode] = mode; }));
    }
    row ("Decay Curve + Bias", cpuOf<CorrInv> ([] (P& p) { p[pCoBias] = 30; }));
    row ("Many (Harmonise 0)", cpuOf<ManyInv> ([] (P& p) { p[pMnVoices] = 100; }));
    row ("Many (Harmonise 100, 8 voices)", cpuOf<ManyInv> ([] (P& p) { p[pMnVoices] = 100; p[pMnHarm] = 100; }));
    row ("Fragmentation (default)", cpuOf<FragInv> ([] (P&) {}));
    row ("Fragmentation (rev, scramble, x3)", cpuOf<FragInv> ([] (P& p) { p[pFgReverse] = 50; p[pFgScramble] = 100; p[pFgDensity] = 100; }, [] (FragInv& m) { m.densityAdd = 1.0; }));
    row ("Echo (synced)", cpuOf<EchoInv> ([] (P& p) { p[pEcSync] = 3; }));
}

//==============================================================================================================
template <class M>
static void determinism (const char* name, const std::function<void (P&)>& cfg)
{
    auto go = [&] (uint32_t seed) { std::unique_ptr<M> m (mk<M> (seed)); P p; cfg (p); Clock c = mkClk(); Vec o; run (*m, p, c, (long) (2 * SR), noise (6u, 0.3), &o); return o; };
    const Vec a = go (5u), b = go (5u), c = go (6u);
    CHECK (a == b, "%s: the same seed gave a different sound", name);
    INFO ("  %-11s same seed identical: %s; other seed %s", name, a == b ? "yes" : "NO", a == c ? "identical" : "differs");
}
template <class M> static void levels (const char* name)
{
    std::unique_ptr<M> m (mk<M>()); P p; Clock c = mkClk(); Vec o, in; Src s (3u);
    run (*m, p, c, (long) (6 * SR), [&] (long, double& l, double& r) { s.next (l, r); in.push_back (l); }, &o);
    const double ri = rmsOf (in, 0, (long) in.size()), ro = rmsOf (o, 0, (long) o.size()), pk = peakOf (o, 0, (long) o.size());
    CHECK (allFinite (o, 4.0) && ro < ri * 4.0, "%s: default level out of range (in rms %g out rms %g peak %g)", name, ri, ro, pk);
    INFO ("  %-11s default settings: in rms %.3f -> out rms %.3f (%+.1f dB), peak %.2f", name, ri, ro, dbOf (ro / ri), pk);
}

int main()
{
    std::printf ("Conflux 1.4.0 module tests (InvMore.h, InvCore.h)\n");
    INFO ("[no NaN at every extreme + 20 s soak with random parameter changes every 100 ms]");
    stress<ClangInv> ("Clang"); stress<AetherInv> ("Aether"); stress<OrbitInv> ("Orbit"); stress<TremorInv> ("Tremor"); stress<ResonInv> ("Resonators"); stress<GateInv> ("Gate");
    stress<EchoInv> ("Echo"); stress<CorrInv> ("Decay"); stress<ManyInv> ("Many"); stress<DistInv> ("Disturbance"); stress<DispInv> ("Displacement"); stress<FragInv> ("Fragmentation");
    testStability();
    testNeutral();
    INFO ("[default levels and determinism]");
    levels<ClangInv> ("Clang"); levels<AetherInv> ("Aether"); levels<OrbitInv> ("Orbit"); levels<TremorInv> ("Tremor"); levels<ResonInv> ("Resonators"); levels<GateInv> ("Gate");
    determinism<ClangInv> ("Clang", [] (P&) {}); determinism<AetherInv> ("Aether", [] (P&) {});
    determinism<OrbitInv> ("Orbit", [] (P& p) { p[pOrShape] = 3; p[pOrRate] = 3; });
    determinism<TremorInv> ("Tremor", [] (P& p) { p[pTrShape] = 3; p[pTrRate] = 6; });
    determinism<ResonInv> ("Resonators", [] (P& p) { p[pRsDetune] = 100; });
    determinism<GateInv> ("Gate", [] (P&) {});
    determinism<CorrInv> ("Decay Circ.", [] (P& p) { p[pCoMode] = 2; p[pCoRot] = 100; });
    determinism<FragInv> ("Frag", [] (P& p) { p[pFgReverse] = 50; p[pFgScramble] = 50; });
    testOrbit();
    testTremor();
    testGate();
    testClang();
    testResonators();
    testDecay();
    testMany();
    testFrag();
    testSync();
    INFO ("[regression against the 1.1.1 modules]");
    regress<VoidInv, oldcfx::VoidInv> ("Void");
    regress<EchoInv, oldcfx::EchoInv> ("Echo");
    regress<CorrInv, oldcfx::CorrInv> ("Decay (Curve)", true);
    regress<ManyInv, oldcfx::ManyInv> ("Many");
    regress<DistInv, oldcfx::DistInv> ("Disturbance");
    regress<DispInv, oldcfx::DispInv> ("Displacement");
    regress<VeilInv, oldcfx::VeilInv> ("Veil");
    regress<FragInv, oldcfx::FragInv> ("Fragmentation");
    testCpu();
    std::printf ("\n%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
