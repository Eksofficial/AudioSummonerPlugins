#pragma once

// Quarrel DSP: a projectile flyby and impact designer (plain C++).
//
// A shot flies a straight path (across you, toward you or away from you) at a
// steady speed. The sound is made as it goes (a shaped noise body, hiss, a
// whistle or tone, a tumble, a roar for fire) and heard through a moving
// delay, so Doppler is true to the geometry. The level follows the distance
// (inverse law), the air closes the highs with distance, and the pan follows
// the azimuth (and the elevation, for binaural). Above the speed of sound a
// crack goes by at the closest point. When the path ends the target is hit
// (wood, flesh, stone, metal, shield, water, ground) and the impact arrives
// after its own travel time. Up to 6 shots fly at once. Each shot has its own
// seed, so a seed always gives the same sequence. No allocation in process().

#include "SkDsp.h"
#include "SkSpatial.h"
#include "QuarrelParams.h"
#include <array>
#include <cmath>

namespace qrl
{
    class Dsp
    {
    public:
        static constexpr int kProj = 6, kImp = 8, kModes = 32;

        struct View
        {
            float level = 0.0f;
            int projectile = 0, path = 0, impact = 0, shots = 0;
            std::array<float, kProj> x {}, z {}, act {};
            std::array<float, kImp> ix {}, iz {}, iage {};
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            for (auto& p : proj) p.ring.init ((int) (1.0 * sr) + 64);
            limiter.prepare (sr);
            spatial.prepare (sr);
            envOut.set (sr, 0.01, 0.15);
            reset();
        }

        void reset()
        {
            limiter.reset();
            for (auto& p : proj) { p.on = false; p.ring.clear(); }
            for (auto& i : imp) i.on = false;
            envOut.v = 0.0; outLvl = 0.0;
            ctl = 0; firePrev = false; cooldown = 0; nextRepeat = 0; fast = slow = 0.0;
            reseed();
            snap = true;
        }

        int getLatencySamples() const { return limiter.latency(); }

        void setOutput (sk::OutMode m, double lfe)
        {
            spatial.setLfe (lfe);
            if (m != spatial.mode()) spatial.setMode (m);
        }

        void regenerate (unsigned int) { reseed(); }
        void command (int c) { if (c == cmdFire) pendingFire = true; }
        void setTransport (double, double, bool isPlaying) { playing = isPlaying; }

        void setParams (const float* v)
        {
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = v[i];
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            if (--ctl <= 0) { ctl = kCtl; control(); }

            // triggers
            bool fire = pendingFire; pendingFire = false;
            const bool fireOn = prm[pFire] > 0.5f;
            if (fireOn && ! firePrev) fire = true;
            firePrev = fireOn;
            const int trig = (int) std::lround (prm[pTrigger]);
            if (trig == tHits)
            {
                const double a = std::abs (0.5 * (inL + inR));
                fast += (a - fast) * (a > fast ? 0.2 : 0.004);
                slow += (a - slow) * 0.0004;
                if (cooldown > 0) --cooldown;
                else if (fast > thresh && fast > slow * 2.0) { fire = true; cooldown = (int) (0.08 * sr); }
            }
            else if (trig == tRepeat)
            {
                if (fireOn || playing)
                {
                    if (--nextRepeat <= 0)
                    {
                        fire = true;
                        const double v = prm[pVary] * 0.01;
                        nextRepeat = (int) (std::max (0.1, prm[pRate] * (1.0 + 0.4 * v * rng.bip())) * sr);
                    }
                }
                else nextRepeat = 0;
            }
            if (fire) launch();

            // the shots
            spatial.begin (bus);
            for (auto& p : proj) if (p.on) tickProj (p);
            for (auto& i : imp) if (i.on) tickImp (i);

            bus.dryL += inL * dryG;
            bus.dryR += inR * dryG;
            spatial.render (bus, out);
            for (int i = 0; i < spatial.outputs(); ++i) out[i] *= outGain;
            limiter.process (out, spatial.outputs());
            const double ol = std::abs (out[0]) + std::abs (out[1]);
            outLvl = std::max (outLvl * 0.9996, ol);
            envOut.process (ol);
        }

        void fillView (View& v) const
        {
            v.level = (float) std::min (1.0, outLvl * 1.6);
            v.projectile = (int) std::lround (prm[pProjectile]);
            v.path = (int) std::lround (prm[pPath]);
            v.impact = (int) std::lround (prm[pImpact]);
            v.shots = shotIdx;
            for (int k = 0; k < kProj; ++k)
            {
                v.act[(size_t) k] = proj[(size_t) k].on && proj[(size_t) k].t < proj[(size_t) k].T + proj[(size_t) k].endDelay ? 1.0f : 0.0f;
                v.x[(size_t) k] = (float) proj[(size_t) k].x; v.z[(size_t) k] = (float) proj[(size_t) k].z;
            }
            for (int k = 0; k < kImp; ++k)
            {
                v.ix[(size_t) k] = (float) imp[(size_t) k].x; v.iz[(size_t) k] = (float) imp[(size_t) k].z;
                v.iage[(size_t) k] = imp[(size_t) k].on ? (float) imp[(size_t) k].age / (float) sr : -1.0f;
            }
        }

    private:
        static constexpr int kCtl = 32;
        static constexpr double kC = 343.0, kTrim = 0.8;

        //----------------------------------------------------------------------
        struct TypeDef { double bpHz, bpQ, body, hiss, toneHz, tone, spinHz, spinDepth, roar, crackle, crack, level; };
        static const TypeDef& typeDef (int t)
        {
            static const TypeDef d[kNumProjectiles] = {
                { 2400.0, 3.0, 0.50, 0.35, 1900.0, 0.12, 14.0, 0.15, 0.0, 0.0, 0.15, 0.9 },   // arrow
                { 3200.0, 2.5, 0.45, 0.30, 2600.0, 0.10, 0.0, 0.0, 0.0, 0.0, 0.35, 1.0 },     // bolt
                { 4500.0, 1.2, 0.30, 0.50, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 1.0, 1.0 },          // bullet
                { 700.0, 1.5, 1.00, 0.25, 0.0, 0.0, 6.0, 0.9, 0.0, 0.0, 0.0, 1.0 },           // axe
                { 1600.0, 2.0, 0.70, 0.30, 1200.0, 0.05, 2.0, 0.2, 0.0, 0.0, 0.05, 0.8 },     // spear
                { 1400.0, 4.0, 0.30, 0.20, 880.0, 0.55, 9.0, 0.3, 0.0, 0.0, 0.0, 1.0 },       // spell
                { 450.0, 0.9, 0.60, 0.15, 0.0, 0.0, 3.0, 0.3, 1.0, 0.5, 0.0, 1.2 },           // fireball
                { 5200.0, 3.0, 0.40, 0.50, 0.0, 0.0, 22.0, 0.85, 0.0, 0.0, 0.0, 0.8 },        // star
            };
            return d[t < 0 ? 0 : (t >= kNumProjectiles ? kNumProjectiles - 1 : t)];
        }

        struct Proj
        {
            bool on = false;
            int type = 0, path = 0;
            double t = 0.0, T = 1.0, endDelay = 0.0;       // seconds since launch, flight time, last delay
            double speed = 70.0, range = 60.0, closest = 4.0, height = 1.5, lat = 0.0;
            double x = 0.0, z = 0.0, d = 10.0, az = 0.0, el = 0.0;
            double delayCur = 0.0, delayTgt = 0.0, gain = 1.0;
            double f0 = 1.0, sizeK = 1.0, spin = 0.0, spinHz = 0.0, crackAmt = 0.0, level = 1.0, dop = 1.0;
            double ph = 0.0, ph2 = 0.0, spinPh = 0.0, hissLp = 0.0, brown = 0.0, crk = 0.0, lpS = 0.0, lpS2 = 0.0, lpC = 0.5;
            double tCrack = -1.0, crackEnv = 0.0;
            int crackWait = -1;
            bool impacted = false, cracked = false;
            int ctlCount = 0;
            unsigned impactSeed = 1u;
            double hissLp2 = 0.0, turb = 0.0, turbLp = 0.0, drift = 0.0, flutterPh = 0.0, zipPh = 0.0;
            sk::Ring ring;
            sk::Biquad bp;
            sk::Pan pan, panT;
        };

        struct Imp
        {
            bool on = false;
            int age = 0, len = 0;
            int nm = 0;
            double c[kModes] {}, s[kModes] {}, rc[kModes] {}, rs[kModes] {}, a[kModes] {}, dec[kModes] {};
            int start[kModes] {};
            double nEnv = 0.0, nDec = 0.0, nLp = 0.0, nS = 0.0, nAmp = 0.0, nSweep = 1.0;
            double tPh = 0.0, tF = 0.0, tFk = 1.0, tAmp = 0.0, tDec = 0.0;
            double gain = 1.0, lpS = 0.0, lpC = 0.5, x = 0.0, z = 0.0;
            sk::Pan pan;
        };

        void reseed()
        {
            rng.seed (1u + (unsigned) std::lround (prm[pSeed]) * 2654435761u);
            shotIdx = 0;
        }

        static double clampd (double x, double lo, double hi) { return x < lo ? lo : (x > hi ? hi : x); }

        //----------------------------------------------------------------------
        void launch()
        {
            Proj* p = nullptr;
            for (auto& q : proj) if (! q.on) { p = &q; break; }
            if (p == nullptr)   // steal the oldest
            {
                p = &proj[0];
                for (auto& q : proj) if (q.t > p->t) p = &q;
            }
            // each shot has its own seed
            rng.seed (1u + (unsigned) std::lround (prm[pSeed]) * 2654435761u + (unsigned) (shotIdx + 1) * 40503u);
            ++shotIdx;
            const double v = prm[pVary] * 0.01;
            auto var = [&] (double amt) { return 1.0 + v * amt * rng.bip(); };

            {   // a fresh voice that keeps its ring's storage
                sk::Ring keep = std::move (p->ring);
                *p = Proj{};
                p->ring = std::move (keep);
            }
            p->on = true;
            p->type = (int) std::lround (prm[pProjectile]);
            p->path = (int) std::lround (prm[pPath]);
            p->speed = clampd (prm[pSpeed] * var (0.25), 8.0, 1200.0);
            p->range = clampd (prm[pRange] * var (0.2), 5.0, 400.0);
            p->closest = clampd (prm[pClosest] * var (0.5), 1.0, 60.0);
            p->height = prm[pHeight];
            p->lat = (p->path >= hToward ? 1.0 : 0.0) * v * 3.0 * rng.bip();
            p->T = std::max (0.08, p->range / p->speed);
            const double size = clampd (prm[pSize] * 0.01 + v * 0.2 * rng.bip(), 0.0, 1.0);
            p->sizeK = std::pow (2.0, -(size - 0.5) * 1.4) * var (0.15);
            p->spin = clampd (prm[pSpin] * 0.01 * var (0.4), 0.0, 1.0);
            const auto& td = typeDef (p->type);
            p->spinHz = td.spinHz * (0.5 + p->spin) * var (0.2);
            const double speedK = clampd (p->speed / 340.0, 0.0, 1.0);
            const double mach = clampd ((p->speed - 200.0) / 143.0, 0.0, 1.0);
            p->crackAmt = prm[pCrack] * 0.01 * td.crack * (0.25 + 0.75 * mach) * (0.5 + 0.5 * speedK);
            p->level = td.level * std::pow (clampd (p->speed / 70.0, 0.3, 4.0), 0.4) * (0.7 + 0.5 * size);
            p->dop = prm[pDoppler] * 0.01;
            p->f0 = var (0.12);
            p->ph = rng.uni(); p->ph2 = rng.uni(); p->spinPh = rng.uni() * sk::twoPi;
            p->tCrack = p->path == hToward ? p->T : (p->path == hAway ? 0.02 : 0.5 * p->T);
            p->ring.clear();
            geometry (*p);
            p->delayCur = p->delayTgt;
            p->panT = p->pan;
            p->bp.reset();
            p->lpS = p->lpS2 = 0.0;
            p->impactSeed = (unsigned) rng.next();
        }

        //----------------------------------------------------------------------
        // position at p.t, then distance, azimuth, elevation, delay, gain
        void geometry (Proj& p)
        {
            const double u = clampd (p.t / p.T, 0.0, 1.0);
            double x = p.lat, z = p.closest;
            switch (p.path)
            {
                case hLeftRight: x = -0.5 * p.range + p.range * u; z = p.closest; break;
                case hRightLeft: x = 0.5 * p.range - p.range * u; z = p.closest; break;
                case hToward:    z = p.range * (1.0 - u) + p.closest * u; break;
                default:         z = p.closest + (p.range - p.closest) * u; break;
            }
            p.x = x; p.z = z;
            const double dh = std::sqrt (x * x + z * z);
            p.d = std::sqrt (dh * dh + p.height * p.height);
            p.az = std::atan2 (x, z);
            p.el = std::atan2 (p.height, std::max (0.5, dh));
            p.delayTgt = p.dop * p.d / kC * sr;
            p.gain = std::min (2.5, std::pow (5.0 / std::max (1.0, p.d), 0.8));
            p.lpC = sk::lpCoef (std::max (1200.0, 18000.0 * std::exp (-p.d / 45.0)), sr);
            spatial.placePan (p.panT, p.az, p.el, std::sin (p.az));
        }

        inline void tickProj (Proj& p)
        {
            if (p.t >= p.T + p.endDelay + 0.15 && p.crackWait < 0 && p.crackEnv < 1.0e-4) { p.on = false; return; }
            const auto& td = typeDef (p.type);
            const double dt = 1.0 / sr;

            // geometry at the control rate
            if (--p.ctlCount <= 0)
            {
                p.ctlCount = kCtl;
                geometry (p);
                // the voice's filter follows the spin
                const double sw = 1.0 + 0.45 * p.spin * std::sin (p.spinPh);
                const double fc = td.bpHz * p.sizeK * p.f0 * sw * (0.8 + 0.2 * clampd (p.speed / 70.0, 0.4, 3.0));
                p.bp.bandpass (sr, clampd (fc, 80.0, sr * 0.4), td.bpQ);
                if (p.t >= p.T) p.endDelay = p.delayTgt / sr;
            }

            // the sound at the source
            double s = 0.0;
            if (p.t < p.T)
            {
                const double n = rng.bip();
                p.hissLp += (n - p.hissLp) * 0.35;
                double sum = p.bp.process (n) * td.body * 2.2 + (n - p.hissLp) * td.hiss * 0.6;
                if (td.tone > 0.0)
                {
                    // 1.4: the whistle of air over a shaft is turbulent: its pitch wanders a little and its level flutters
                    // (the wake sheds in gusts), it has an overtone, and it lifts with the speed. Spell keeps its own tone.
                    p.drift += (rng.bip() - p.drift) * 0.0008; p.turb += (rng.bip() - p.turb) * 0.004; p.turbLp += (p.turb - p.turbLp) * 0.02;
                    const double wob = 1.0 + 0.04 * std::sin (p.spinPh * 0.5) + 0.03 * p.drift * (p.type == jSpell ? 0.0 : 1.0);
                    const double f = td.toneHz * p.sizeK * p.f0 * wob * (p.type == jSpell ? 1.0 : (0.85 + 0.15 * clampd (p.speed / 70.0, 0.4, 3.0)));
                    p.ph += f * dt; p.ph -= std::floor (p.ph);
                    double tone = std::sin (sk::twoPi * p.ph);
                    if (p.type == jSpell)
                    {
                        p.ph2 += f * 1.5 * dt; p.ph2 -= std::floor (p.ph2);
                        tone = 0.6 * tone + 0.4 * std::sin (sk::twoPi * p.ph2 + 2.0 * std::sin (sk::twoPi * p.ph * 0.5));
                    }
                    else
                    {
                        tone += 0.3 * std::sin (2.0 * sk::twoPi * p.ph + 0.7);
                        tone *= clampd (0.85 + 24.0 * p.turbLp, 0.3, 1.4);   // (turbLp is small: about +-0.015)
                    }
                    sum += tone * td.tone;
                }
                // 1.4: the fletching of an arrow or bolt flutters (a fast, shallow buzz at the spin rate's multiple)
                if (p.type == jArrow || p.type == jBolt)
                {
                    p.flutterPh += sk::twoPi * (60.0 + 40.0 * p.spin) * dt; if (p.flutterPh > sk::twoPi) p.flutterPh -= sk::twoPi;
                    sum *= 1.0 + 0.18 * std::sin (p.flutterPh);
                }
                // 1.4: a bullet's zip: a thin falling chirp riding on the hiss as it passes
                if (p.type == jBullet)
                {
                    const double uu = clampd (p.t / p.T, 0.0, 1.0);
                    p.zipPh += sk::twoPi * (4200.0 * p.sizeK * (1.0 - 0.55 * uu)) * dt; if (p.zipPh > sk::twoPi) p.zipPh -= sk::twoPi;
                    sum += std::sin (p.zipPh) * 0.22 * (0.4 + 0.6 * std::sin (3.14159265 * uu));
                }
                if (td.roar > 0.0)
                {
                    p.brown = p.brown * 0.992 + n * 0.1;
                    sum += p.brown * td.roar * 2.2;
                    if (rng.uni() < 0.0025) p.crk = rng.bip();
                    p.crk *= 0.93;
                    sum += p.crk * td.crackle * 0.8;
                }
                p.spinPh += sk::twoPi * p.spinHz * dt;
                if (p.spinPh > sk::twoPi) p.spinPh -= sk::twoPi;
                const double depth = td.spinDepth * (0.2 + 0.8 * p.spin);
                const double m = 1.0 - depth * (0.5 - 0.5 * std::cos (p.spinPh));
                const double env = std::min (1.0, p.t / 0.015) * std::min (1.0, (p.T - p.t) / 0.03);
                s = sum * m * env * p.level * 0.32;
            }
            p.ring.push (s);
            p.t += dt;

            // the crack goes by at the closest point
            if (! p.cracked && p.crackAmt > 0.0 && p.t >= p.tCrack) { p.cracked = true; p.crackWait = (int) p.delayTgt; }
            if (p.crackWait >= 0 && p.crackWait-- == 0) p.crackEnv = 1.0;

            // heard: the delayed sound, plus the crack, then distance and pan
            p.delayCur += clampd ((p.delayTgt - p.delayCur) * 0.004, -0.9, 0.9);
            double y = p.ring.read (std::max (0.0, p.delayCur));
            if (p.crackEnv > 1.0e-4)
            {
                const double n = rng.bip();
                y += (n - p.hissLp2) * p.crackEnv * p.crackAmt * 0.6;
                p.hissLp2 += (n - p.hissLp2) * 0.15;
                p.crackEnv *= std::exp (-1.0 / (0.0035 * sr));
            }
            p.lpS += (y - p.lpS) * (1.0 - p.lpC);
            p.lpS2 += (p.lpS - p.lpS2) * (1.0 - p.lpC);
            y = p.lpS2 * p.gain;
            sk::approach (p.pan, p.panT, 0.003, bus.n);
            bus.add (y, p.pan);

            // the target is hit
            if (! p.impacted && p.t >= p.T + p.delayTgt / sr)
            {
                p.impacted = true;
                const int mat = (int) std::lround (prm[pImpact]);
                if (mat != iNone && prm[pImpactAmt] > 0.0f) spawnImpact (p, mat);
            }
        }

        //----------------------------------------------------------------------
        void addMode (Imp& i, double f, double dec, double amp, int startSamples, double ringK)
        {
            if (i.nm >= kModes) return;
            const int k = i.nm++;
            const double w = sk::twoPi * clampd (f, 20.0, sr * 0.45) / sr;
            const double ph = rng.uni() * sk::twoPi;
            i.c[k] = std::cos (ph); i.s[k] = std::sin (ph);
            i.rc[k] = std::cos (w); i.rs[k] = std::sin (w);
            i.a[k] = amp; i.start[k] = startSamples;
            i.dec[k] = std::exp (-1.0 / (std::max (0.002, dec * ringK) * sr));
        }

        void spawnImpact (Proj& p, int mat)
        {
            Imp* ip = nullptr;
            for (auto& q : imp) if (! q.on) { ip = &q; break; }
            if (ip == nullptr) { ip = &imp[0]; for (auto& q : imp) if (q.age > ip->age) ip = &q; }
            rng.seed (p.impactSeed | 1u);
            Imp& i = *ip;
            i = Imp{};
            i.on = true;
            const double ringK = 0.5 + 1.8 * prm[pRing] * 0.01;
            const double fk = p.sizeK * (1.0 + 0.1 * rng.bip());
            // each resonance is a cluster, not a pure tone: the main mode plus two inharmonic neighbours that die faster,
            // so an impact is a dense knock instead of a beep. Hard, ringing things (metal) keep their long decays.
            const bool ringing = mat == iMetal || mat == iShield;
            auto m = [&] (double f, double d, double a)
            {
                const double ff = f * fk * (1.0 + 0.04 * rng.bip());
                addMode (i, ff, d, a, 0, ringK);
                addMode (i, ff * (1.38 + 0.25 * rng.uni()), d * (ringing ? 0.7 : 0.45), a * 0.55, 0, ringK);
                addMode (i, ff * (2.1 + 0.6 * rng.uni()), d * (ringing ? 0.5 : 0.3), a * 0.3, 0, ringK);
            };
            switch (mat)
            {
                case iWood:   m (180, 0.08, 1.0); m (420, 0.05, 0.6); m (760, 0.03, 0.35); i.nLp = 3000; i.nAmp = 0.6; i.nDec = 0.012; i.tF = 95; i.tFk = 0.9995; i.tAmp = 0.9; i.tDec = 0.05; break;
                case iFlesh:  m (95, 0.06, 0.7); m (1500, 0.01, 0.2); i.nLp = 700; i.nAmp = 0.9; i.nDec = 0.045; i.tF = 70; i.tFk = 0.9997; i.tAmp = 1.0; i.tDec = 0.09; break;
                case iStone:  m (1100, 0.05, 1.0); m (2350, 0.04, 0.7); m (3900, 0.025, 0.4); i.nLp = 5000; i.nAmp = 0.8; i.nDec = 0.008; i.tF = 120; i.tFk = 0.9995; i.tAmp = 0.5; i.tDec = 0.04; break;
                case iMetal:  m (820, 0.6, 1.0); m (1650, 0.5, 0.7); m (2730, 0.35, 0.5); m (4150, 0.25, 0.35); i.nLp = 7000; i.nAmp = 0.7; i.nDec = 0.006; break;
                case iShield: m (140, 0.12, 1.0); m (310, 0.10, 0.7); m (910, 0.35, 0.4); m (1720, 0.2, 0.3); i.nLp = 2500; i.nAmp = 0.6; i.nDec = 0.015; i.tF = 70; i.tFk = 0.9997; i.tAmp = 0.8; i.tDec = 0.09; break;
                case iWater:
                    for (int b = 0; b < 5; ++b) addMode (i, (400.0 + 1400.0 * rng.uni()) * fk, 0.03 + 0.05 * rng.uni(), 0.3 + 0.3 * rng.uni(), (int) ((0.005 + 0.18 * rng.uni()) * sr), ringK);
                    i.nLp = 4000; i.nAmp = 0.8; i.nDec = 0.14; i.nSweep = 0.99985; i.tF = 160; i.tFk = 0.9996; i.tAmp = 0.6; i.tDec = 0.05; break;
                default:      m (140, 0.10, 0.3); i.nLp = 900; i.nAmp = 1.0; i.nDec = 0.08; i.tF = 60; i.tFk = 0.99985; i.tAmp = 1.0; i.tDec = 0.12; break;
            }
            // 1.4: more to an impact than one knock. A shaft that sticks in wood, flesh or a shield keeps vibrating (a beam: its
            // second mode is 6.3 times the first); stone, wood and ground throw chips and grit a moment later; flesh squelches.
            {
                const bool shaft = p.type == jArrow || p.type == jBolt || p.type == jSpear;
                if (shaft && (mat == iWood || mat == iFlesh || mat == iShield))
                {
                    const double f1 = (mat == iFlesh ? 95.0 : 150.0) * fk * (p.type == jSpear ? 0.6 : 1.0) * (1.0 + 0.15 * rng.bip());
                    addMode (i, f1, 0.35, 0.55, (int) (0.004 * sr), ringK);
                    addMode (i, f1 * 6.27, 0.12, 0.25, (int) (0.004 * sr), ringK);
                    addMode (i, f1 * 17.5, 0.04, 0.1, (int) (0.004 * sr), ringK);
                }
                const int chips = mat == iStone ? 7 : (mat == iWood ? 4 : (mat == iGround ? 9 : (mat == iMetal ? 3 : 0)));
                for (int c = 0; c < chips; ++c)
                    addMode (i, (mat == iGround ? 900.0 + 2500.0 * rng.uni() : 2200.0 + 7000.0 * rng.uni()) * fk, 0.004 + 0.006 * rng.uni(), 0.18 + 0.3 * rng.uni(),
                             (int) ((0.012 + (mat == iGround ? 0.45 : 0.25) * rng.uni()) * sr), 1.0);
                if (mat == iFlesh)
                {
                    addMode (i, (240.0 + 220.0 * rng.uni()) * fk, 0.03, 0.4, (int) ((0.008 + 0.03 * rng.uni()) * sr), 1.0);
                    addMode (i, (130.0 + 80.0 * rng.uni()) * fk, 0.05, 0.35, (int) ((0.02 + 0.05 * rng.uni()) * sr), 1.0);
                }
            }
            i.nDec = std::exp (-1.0 / (std::max (0.002, i.nDec * ringK) * sr));
            i.tDec = std::exp (-1.0 / (std::max (0.002, i.tDec * ringK) * sr));
            i.tF *= fk;
            i.nEnv = 1.0;
            i.len = (int) ((0.8 + 2.0 * ringK) * sr);
            i.gain = std::min (2.5, std::pow (5.0 / std::max (1.0, p.d), 0.8)) * prm[pImpactAmt] * 0.01 * 1.0;
            i.lpC = sk::lpCoef (std::max (1200.0, 18000.0 * std::exp (-p.d / 45.0)), sr);
            i.nLp = sk::lpCoef (i.nLp, sr);
            i.x = p.x; i.z = p.z;
            spatial.placePan (i.pan, p.az, p.el, std::sin (p.az));
        }

        inline void tickImp (Imp& i)
        {
            double y = 0.0;
            for (int k = 0; k < i.nm; ++k)
            {
                if (i.start[k] > 0) { --i.start[k]; continue; }
                const double nc = i.c[k] * i.rc[k] - i.s[k] * i.rs[k], ns = i.c[k] * i.rs[k] + i.s[k] * i.rc[k];
                i.c[k] = nc; i.s[k] = ns;
                y += ns * i.a[k];
                i.a[k] *= i.dec[k];
            }
            if (i.nEnv > 1.0e-4)
            {
                i.nS = i.nS * i.nLp + rng.bip() * (1.0 - i.nLp);
                y += i.nS * i.nEnv * i.nAmp * 4.2;   // (more broadband transient: the knock)
                i.nEnv *= i.nDec;
                i.nLp = std::min (0.9995, 1.0 - (1.0 - i.nLp) * i.nSweep);
            }
            if (i.tAmp > 1.0e-4)
            {
                i.tPh += i.tF / sr; i.tPh -= std::floor (i.tPh);
                y += std::sin (sk::twoPi * i.tPh) * i.tAmp;
                i.tAmp *= i.tDec; i.tF *= i.tFk;
            }
            i.lpS += (y - i.lpS) * (1.0 - i.lpC);
            if (! (std::abs (i.lpS) < 16.0)) i.lpS = 0.0;
            bus.add (i.lpS * i.gain * 0.17, i.pan);
            if (++i.age >= i.len) i.on = false;
        }

        //----------------------------------------------------------------------
        void control()
        {
            const auto P = [this] (int k) { return (double) prm[(size_t) k]; };
            thresh = 0.005 + (1.0 - P (pSensitivity) * 0.01) * 0.25;
            dryG = P (pDry) * 0.01;
            outGain = sk::dbToLin (P (pOutput)) * kTrim;
            limiter.setCeiling (sk::dbToLin (P (pCeiling)));
            snap = false;
        }

        double sr = 48000.0;
        std::array<float, kNumParams> prm {};
        std::array<Proj, kProj> proj;
        std::array<Imp, kImp> imp;
        sk::Rng rng;
        sk::Limiter limiter;
        sk::Spatial spatial;
        sk::Bus bus;
        sk::Env envOut;
        int ctl = 0, shotIdx = 0, cooldown = 0, nextRepeat = 0;
        bool firePrev = false, pendingFire = false, playing = false, snap = true;
        double fast = 0.0, slow = 0.0, thresh = 0.1, dryG = 0.0, outGain = 0.8, outLvl = 0.0;
    };
}
