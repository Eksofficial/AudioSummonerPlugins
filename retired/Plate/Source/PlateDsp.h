#pragma once

// Plate DSP: armour, cloth and gear foley, made from small events (plain C++).
//
// Movement makes pulses (a walk, a run, a fight...). Each pulse shakes loose a
// small cluster of contacts: short pings, each a few damped modes of the
// gear (plate, rings, coins, glass...) with a click of noise and a random
// detune, spread over a moment by Looseness. Under them a rustle layer
// (band-passed noise, gated into grains) swells with the movement, and
// leather, old gear and chains add creaks: a sine that glides, with a hump of
// level. Contacts sit at random places across the body; the feet alternate
// side to side. A seed makes the sequence repeat. No allocation in process().

#include "SkDsp.h"
#include "SkSpatial.h"
#include "PlateParams.h"
#include <array>
#include <cmath>

namespace plt
{
    class Dsp
    {
    public:
        static constexpr int kPings = 64, kCreaks = 4, kModes = 4, kBursts = 10;

        struct View
        {
            float level = 0.0f, act = 0.0f, strength = 0.0f, age = 99.0f;
            std::array<float, 12> slotLen {};   // seconds of your sound in each slot
            int memVersion = 0;
            int side = 0, gear = 0, move = 0, pulses = 0, active = 0;
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            limiter.prepare (sr);
            spatial.prepare (sr);
            envOut.set (sr, 0.01, 0.15);
            cap = (int) (kSampleSeconds * sr);
            mAudio.assign ((size_t) kSampleSlots * (size_t) cap, 0.0f);
            mMeta.assign ((size_t) kSampleSlots * 3, 0.0f);
            reset();
            rebuildPans();
        }

        // ---- your own sounds (saved with the session) ----
        static constexpr double kSampleSeconds = 3.0;
        int memSlots() const { return kSampleSlots; }
        int memSlotCap() const { return cap; }
        std::vector<float>& memAudio() { return mAudio; }
        std::vector<float>& memMeta() { return mMeta; }
        void setCaptureAllowed (bool) {}
        void memorySwapped()
        {
            if ((int) mAudio.size() < kSampleSlots * cap || (int) mMeta.size() < kSampleSlots * 3)
            {
                mAudio.assign ((size_t) kSampleSlots * (size_t) cap, 0.0f);
                mMeta.assign ((size_t) kSampleSlots * 3, 0.0f);
            }
            for (auto& v : svoices) v.on = false;
            ++memVersion;
        }

        void reset()
        {
            limiter.reset();
            for (auto& p : pings) p.on = false;
            for (auto& c : creaks) c.on = false;
            for (auto& b : bursts) b.on = false;
            for (auto& v : svoices) v.on = false;
            for (auto& b : bp) b.reset();
            for (auto& b : bpLo) b.reset();
            envOut.v = 0.0; outLvl = 0.0;
            ctl = 0; act = 0.0; nextPulse = 0; sideNow = 1; cooldown = 0; fast = slow = 0.0;
            pendingStep = false; stepPrev = false; lastAge = 99.0; lastStrength = 0.0; pulses = 0;
            reseed();
            hold[0] = hold[1] = 0.0; holdCount = 0; snap = true;
        }

        int getLatencySamples() const { return limiter.latency(); }

        void setOutput (sk::OutMode m, double lfe)
        {
            spatial.setLfe (lfe);
            if (m != spatial.mode()) { spatial.setMode (m); rebuildPans(); }
        }

        void regenerate (unsigned int) { reseed(); }
        void command (int c) { if (c == cmdStep) pendingStep = true; }
        void setTransport (double, double, bool isPlaying) { playing = isPlaying; }

        void setParams (const float* v)
        {
            const bool newSeed = v[pSeed] != prm[pSeed];
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = v[i];
            if (newSeed) reseed();
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            if (--ctl <= 0) { ctl = kCtl; control(); }

            // when does a movement happen?
            bool go = pendingStep; pendingStep = false;
            const bool stepOn = prm[pStep] > 0.5f;
            if (stepOn && ! stepPrev) go = true;
            stepPrev = stepOn;
            const int trig = (int) std::lround (prm[pTrigger]);
            double hitK = 1.0;
            if (trig == tHits)
            {
                const double a = std::abs (0.5 * (inL + inR));
                fast += (a - fast) * (a > fast ? 0.2 : 0.004);
                slow += (a - slow) * 0.0004;
                if (cooldown > 0) --cooldown;
                else if (fast > thresh && fast > slow * 2.0) { go = true; hitK = 0.7 + std::min (0.8, fast * 1.5); cooldown = (int) (0.09 * sr); }
            }
            else if (prm[pMoveOn] > 0.5f || playing)
            {
                if (--nextPulse <= 0)
                {
                    go = true;
                    const auto& mv = moveDef ((int) std::lround (prm[pMove]));
                    const double interval = 60.0 / std::max (20.0, prm[pPace] * mv.pace);
                    const double jit = std::min (0.9, mv.irregular + prm[pStagger] * 0.01 * 0.35);
                    nextPulse = (int) (std::max (0.05, interval * (1.0 + jit * rng.bip())) * sr);
                }
            }
            else nextPulse = 0;
            if (go) pulse (hitK);

            // the rustle layer: grains of band-passed noise under the contacts
            act *= actDecay;
            lastAge += 1.0 / sr;
            spatial.begin (bus);
            const bool sampleRustle = smp > 0.5 && bankHas (1);
            if (act > 1.0e-4 && rustleG > 0.0 && sampleRustle)   // your own rustle: grains of your recordings
            {
                if (--grainWait <= 0)
                {
                    grainWait = (int) (sr * 0.11 / (0.3 + std::min (1.5, act)) * (0.6 + 0.8 * rng.uni()));
                    const double a = std::pow (std::min (1.5, act), 1.4) * rustleG * 0.9;
                    for (int c = 0; c < 2; ++c) spawnSample (1, c == 0 ? -1 : -2, a, 0.0, 1.0 + 0.2 * rng.bip(), 0, true, 0.12 + 0.14 * rng.uni());
                }
            }
            else if (act > 1.0e-4 && rustleG > 0.0)
            {
                if (--holdCount <= 0)
                {
                    holdCount = holdN;
                    for (int c = 0; c < 2; ++c) { const double u = rng.uni(); hold[c] = 0.25 + 0.75 * u * u; }
                }
                // 1.7: a second, lower layer of the rustle (the cloth or leather swishing underneath) with its own slower gate
                if (--holdLoCount <= 0)
                {
                    holdLoCount = holdN * 2 + 3;
                    for (int c = 0; c < 2; ++c) { const double u = rng.uni(); holdLo[c] = 0.2 + 0.8 * u * u; }
                }
                double r[2];
                for (int c = 0; c < 2; ++c)
                {
                    gate[c] += (hold[c] - gate[c]) * 0.2;
                    gateLo[c] += (holdLo[c] - gateLo[c]) * 0.08;
                    r[c] = bp[c].process (rng.bip()) * gate[c] * (1.0 - 0.3 * loMix) + bpLo[c].process (rng.bip()) * gateLo[c] * loMix * loGain;
                }
                const double mono = 0.5 * (r[0] + r[1]), w = prm[pWidth] * 0.01;
                const double a = std::pow (std::min (1.5, act), 1.4) * rustleG * 0.55;
                bus.add (a * (mono + (r[0] - mono) * w), panBedL);
                bus.add (a * (mono + (r[1] - mono) * w), panBedR);
            }
            for (auto& p : pings) if (p.on) tickPing (p);
            for (auto& c : creaks) if (c.on) tickCreak (c);
            for (auto& b : bursts) if (b.on) tickBurst (b);
            for (auto& v : svoices) if (v.on) tickSample (v);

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
            v.act = (float) std::min (1.0, act);
            v.strength = (float) lastStrength; v.age = (float) lastAge; v.side = sideNow;
            v.gear = (int) std::lround (prm[pGear]); v.move = (int) std::lround (prm[pMove]);
            v.pulses = pulses;
            int n = 0; for (auto& p : pings) if (p.on) ++n;
            v.active = n;
            for (int s = 0; s < kSampleSlots; ++s) v.slotLen[(size_t) s] = mMeta.size() >= (size_t) (s * 3 + 1) ? (float) (mMeta[(size_t) (s * 3)] / sr) : 0.0f;
            v.memVersion = memVersion;
        }

    private:
        static constexpr int kCtl = 32;
        static constexpr double kTrim = 0.8;

        struct GearDef
        {
            int nm; double f[kModes], dec[kModes], amp[kModes];
            double noiseHz, noiseAmt, rate, spread, rustleHz, rustleQ, rustleLevel, creak, creakHz, level, grainHz, actTime;
        };
        static const GearDef& gearDef (int g)
        {
            static const GearDef d[kNumGears] = {
                { 4, { 520, 1180, 2230, 3400 }, { 0.30, 0.22, 0.15, 0.10 }, { 1.0, 0.7, 0.5, 0.3 }, 3000, 0.7, 2.2, 0.18, 1800, 1.2, 0.30, 0.15, 900, 1.0, 900, 0.30 },       // plate
                { 4, { 2600, 4300, 6100, 7900 }, { 0.05, 0.04, 0.03, 0.025 }, { 1.0, 0.8, 0.6, 0.5 }, 7000, 0.5, 6.0, 0.35, 5000, 0.7, 0.60, 0.0, 900, 1.3, 2200, 0.40 },     // mail
                { 2, { 180, 380, 0, 0 }, { 0.07, 0.05, 0, 0 }, { 1.0, 0.6, 0, 0 }, 900, 0.8, 1.2, 0.25, 1200, 0.9, 0.28, 0.60, 780, 1.0, 600, 0.30 },                          // leather
                { 1, { 90, 0, 0, 0 }, { 0.03, 0, 0, 0 }, { 0.3, 0, 0, 0 }, 2500, 0.5, 0.6, 0.30, 3000, 0.5, 1.0, 0.0, 800, 0.8, 1000, 0.45 },                                 // cloth
                { 4, { 3100, 4700, 6900, 9200 }, { 0.35, 0.28, 0.20, 0.15 }, { 1.0, 0.8, 0.5, 0.3 }, 8000, 0.5, 4.0, 0.30, 6500, 0.6, 0.30, 0.0, 900, 0.8, 1800, 0.30 },       // coins
                { 3, { 1700, 2900, 4400, 0 }, { 0.18, 0.14, 0.10, 0 }, { 1.0, 0.9, 0.6, 0 }, 5000, 0.6, 5.0, 0.30, 3500, 0.8, 0.50, 0.10, 700, 0.9, 1500, 0.35 },             // chains
                { 3, { 2400, 3900, 5800, 0 }, { 0.22, 0.16, 0.10, 0 }, { 1.0, 0.8, 0.5, 0 }, 6000, 0.4, 1.8, 0.20, 4000, 1.0, 0.12, 0.05, 1100, 0.7, 1500, 0.30 },            // keys
                { 4, { 350, 780, 1500, 3600 }, { 0.09, 0.07, 0.05, 0.20 }, { 1.0, 0.7, 0.5, 0.3 }, 2500, 0.6, 1.6, 0.30, 1500, 0.8, 0.30, 0.25, 700, 0.9, 900, 0.30 },        // satchel
            };
            return d[g < 0 ? 0 : (g >= kNumGears ? kNumGears - 1 : g)];
        }
        struct MoveDef { double pace, effort, irregular; bool alternate; };
        static const MoveDef& moveDef (int m)
        {
            static const MoveDef d[kNumMoves] = {
                { 1.0, 1.0, 0.08, true }, { 0.75, 0.45, 0.18, true }, { 1.65, 1.5, 0.06, true },
                { 1.4, 1.6, 0.65, false }, { 0.22, 0.4, 0.75, false }, { 2.1, 1.25, 0.05, true } };
            return d[m < 0 ? 0 : (m >= kNumMoves ? kNumMoves - 1 : m)];
        }

        struct Ping
        {
            bool on = false;
            int wait = 0, age = 0, nm = 0, clickLeft = 0;
            double c[kModes] {}, s[kModes] {}, rc[kModes] {}, rs[kModes] {}, a[kModes] {}, dec[kModes] {};
            double click = 0.0, clickLp = 0.0, clickC = 0.5, clickS = 0.0;
            sk::Pan pan;
        };
        // 1.7: a creak is stick-slip friction: the surface sticks, then slips, and each slip rings the body of the thing (two modes).
        // The slips come at a rate that glides and jitters, which is why a creak is rough and never a clean tone.
        struct Creak
        {
            bool on = false;
            double ph = 0.0, f = 800.0, glide = 1.0, env = 0.0, envInc = 0.0, amp = 0.0, jit = 0.0;
            sk::Resonator r1, r2;
            sk::Pan pan;
        };
        // a short swept burst of noise with an envelope: a scrape of steel, a slap of leather, a flap of cloth, a buckle's tick
        struct Burst
        {
            bool on = false;
            int wait = 0, age = 0, len = 0, attN = 1;
            double env = 0.0, dec = 0.99, amp = 0.0, f = 1000.0, fk = 1.0, q = 1.0;
            sk::Biquad bp;
            sk::Pan pan;
        };

        void reseed()
        {
            rng.seed (1u + (unsigned) std::lround (prm[pSeed]) * 2654435761u);
            // 1.7: this wearer's habits: how often a movement is firm, loose and rattling, or heavy
            pers[0] = rng.range (0.4, 1.0); pers[1] = rng.range (0.1, 0.7); pers[2] = rng.range (0.1, 0.7);
            curVar = 0;
        }

        void rebuildPans()
        {
            spatial.bed (panBedL, -1, 1.0, 0.0);
            spatial.bed (panBedR, +1, 0.0, 1.0);
        }

        //----------------------------------------------------------------------
        void pulse (double hitK)
        {
            const auto& g = gearDef ((int) std::lround (prm[pGear]));
            const auto& mv = moveDef ((int) std::lround (prm[pMove]));
            const double eff = prm[pEffort] * 0.01, loose = prm[pLoose] * 0.01, stag = prm[pStagger] * 0.01;
            const double s = std::max (0.05, std::min (1.5, (0.15 + 1.1 * eff) * mv.effort * hitK * (1.0 + (0.12 + 0.35 * stag + 0.25 * mv.irregular) * rng.bip())));
            if (mv.alternate) sideNow = -sideNow; else sideNow = rng.chance (0.5) ? 1 : -1;
            lastAge = 0.0; lastStrength = s; ++pulses;
            act = std::max (act, s);

            {   // 1.7: firm, loose and rattling, or heavy: by this wearer's habits
                const double tot = pers[0] + pers[1] + pers[2], u = rng.uni() * tot;
                curVar = u < pers[0] ? 0 : (u < pers[0] + pers[1] ? 1 : 2);
            }
            const int n = std::max (1, (int) std::lround (g.rate * s * (0.4 + loose * 2.0) * (0.6 + 0.8 * rng.uni())));
            const double spreadS = (0.015 + loose * 0.11) * sr;
            const double crowd = 1.0 / std::sqrt (0.5 * n + 0.5);   // a dense cluster is not louder in proportion
            for (int k = 0; k < n && k < 24; ++k)
            {
                const int wait = k == 0 ? 0 : (int) (spreadS * rng.uni());
                spawnPing (g, s * (k == 0 ? 1.0 : 0.3 + 0.6 * rng.uni()) * crowd, wait);
            }
            if (curVar == 1)   // the gear settles and rattles again a moment later
                for (int k = 0, m = std::min (6, n + 1); k < m; ++k)
                    spawnPing (g, s * 0.3 * (0.4 + 0.6 * rng.uni()) * crowd, (int) ((0.05 + 0.12 * rng.uni() + (0.01 + loose * 0.1) * rng.uni()) * sr));
            extras ((int) std::lround (prm[pGear]), std::min (1.0, s));
            const double wear = prm[pWear] * 0.01;
            if (g.creak > 0.0 && rng.uni() < std::min (1.0, g.creak * (0.25 + 1.2 * wear) * (0.5 + s)))
                spawnCreak (g, s);
        }

        void spawnPing (const GearDef& g, double strength, int wait)
        {
            Ping* p = nullptr;
            for (auto& q : pings) if (! q.on) { p = &q; break; }
            if (p == nullptr) { p = &pings[0]; for (auto& q : pings) if (q.age > p->age) p = &q; }
            if (smp > 0.0 && bankHas (0) && rng.uni() < smp)
            {
                const double w2 = prm[pWeight] * 0.01;
                const double lvlS = strength * g.level * (0.25 + 0.75 * w2);
                const double width2 = prm[pWidth] * 0.01;
                const double x2 = std::max (-1.0, std::min (1.0, (0.55 * sideNow + 0.9 * rng.bip()) * width2));
                spawnSample (0, 0, lvlS * 2.2, x2, std::pow (2.0, -(w2 - 0.5) * 0.8 + 0.08 * rng.bip()), wait, false, 0.0);
                return;
            }
            Ping& pg = *p;
            pg = Ping{};
            pg.on = true; pg.wait = wait; pg.nm = g.nm;
            const double w = prm[pWeight] * 0.01, wear = prm[pWear] * 0.01;
            const double fk = std::pow (2.0, -(w - 0.5) * 1.0) * (1.0 + g.spread * rng.bip()) * (1.0 + 0.02 * strength) * (curVar == 2 ? 0.88 : 1.0);
            const double dk = (0.6 + 0.8 * w) * (1.0 - 0.45 * wear) * (curVar == 2 ? 1.3 : 1.0);
            const double lvl = strength * g.level * (0.25 + 0.75 * w) * (curVar == 2 ? 1.15 : 1.0);
            // 1.7: the contact lasts a moment (a Hann force pulse; harder and faster means shorter, a softer thing means longer), so it
            // excites the high modes less than the low ones: the spectrum of that pulse is applied to each mode
            static const double soft[kNumGears] = { 1.0, 0.7, 1.6, 2.2, 0.6, 0.8, 0.7, 1.4 };
            const int gi = (int) std::lround (prm[pGear]);
            const double tcRel = 0.12 * soft[gi < 0 ? 0 : (gi >= kNumGears ? kNumGears - 1 : gi)] * std::pow (std::max (0.2, strength), -0.2) * (0.8 + 0.4 * w) * (curVar == 2 ? 1.25 : 1.0);
            for (int k = 0; k < g.nm; ++k)
            {
                const double f = g.f[k] * fk * (1.0 + 0.03 * rng.bip());
                const double om = sk::twoPi * std::min (f, sr * 0.45) / sr, ph = rng.uni() * sk::twoPi;
                pg.c[k] = std::cos (ph); pg.s[k] = std::sin (ph);
                pg.rc[k] = std::cos (om); pg.rs[k] = std::sin (om);
                const double hiLoss = 1.0 - 0.5 * wear * (g.nm > 1 ? (double) k / (g.nm - 1) : 0.0);
                pg.a[k] = lvl * g.amp[k] * hiLoss * (0.5 + 0.5 * rng.uni()) * 0.35 * hannMag (tcRel * f / std::max (60.0, g.f[0] * fk));
                pg.dec[k] = std::exp (-1.0 / (std::max (0.003, g.dec[k] * dk) * sr));
            }
            pg.clickLeft = (int) (0.003 * sr);
            pg.click = lvl * g.noiseAmt * (0.4 + 0.6 * strength);
            pg.clickC = sk::lpCoef (g.noiseHz * (1.0 - 0.4 * wear), sr);
            const double width = prm[pWidth] * 0.01;
            const double x = (0.55 * sideNow + 0.9 * rng.bip()) * width;   // feet to one side, the rest across the body
            const double xc = std::max (-1.0, std::min (1.0, x));
            spatial.placePan (pg.pan, std::asin (xc) * 0.9, 0.0, xc);
        }

        // |spectrum| of a Hann pulse of length T at frequency f, x = f * T (1 at 0 Hz, 0.5 at x = 1, then falling)
        static double hannMag (double x)
        {
            if (x < 1.0e-4) return 1.0;
            const double d = 1.0 - x * x;
            if (std::abs (d) < 1.0e-3) return 0.5;
            const double px = sk::pi * x;
            return std::abs (std::sin (px) / px / d);
        }

        // 1.7: a thing that is dropped or shaken bounces: the gaps shrink by the restitution each time (coins, chain links, keys)
        void cascade (const GearDef& g, double s, int bounces, double restitution, double gap)
        {
            double t = gap, a = s * 0.3;
            for (int k = 0; k < bounces; ++k)
            {
                spawnPing (g, a, (int) (t * sr));
                t += gap * std::pow (restitution, k + 1); a *= restitution * 1.05;
            }
        }

        void spawnBurst (double f0, double f1, double q, double attS, double tauS, double lenS, double amp, double waitS, double x)
        {
            Burst* b = nullptr;
            for (auto& q2 : bursts) if (! q2.on) { b = &q2; break; }
            if (b == nullptr) return;
            const double dull = 1.0 - 0.3 * prm[pWear] * 0.01;   // worn gear is duller
            f0 *= dull; f1 *= dull;
            *b = Burst{};
            b->on = true; b->wait = (int) (waitS * sr); b->len = std::max (16, (int) (lenS * sr));
            b->f = f0; b->q = q; b->bp.bandpass (sr, f0, q);
            b->fk = std::pow (f1 / f0, 32.0 / std::max (64.0, lenS * sr));
            b->attN = std::max (1, (int) (attS * sr)); b->dec = std::exp (-1.0 / (std::max (0.0005, tauS) * sr));
            b->amp = amp * std::sqrt (q * sr / f0) * 0.3 * 0.1;
            const double xc = std::max (-1.0, std::min (1.0, x));
            spatial.placePan (b->pan, std::asin (xc) * 0.9, 0.0, xc);
        }

        // 1.7: the small events of a movement: a scrape of plate on plate, a slap of leather, a flap of cloth, a buckle's tick
        void extras (int gear, double s)
        {
            const double width = prm[pWidth] * 0.01, wear = prm[pWear] * 0.01;
            auto X = [&] { return (0.55 * sideNow + 0.9 * rng.bip()) * width; };
            switch (gear)
            {
                case gPlate:   // plates sliding over each other: a rising shing
                    if (rng.chance (0.28 * s)) spawnBurst (rng.range (1400.0, 2200.0), rng.range (3200.0, 5200.0), 4.0, 0.012, 0.05, rng.range (0.09, 0.2), 0.3 * s, rng.range (0.0, 0.05), X());
                    break;
                case gMail:    // links pulled across links
                    if (rng.chance (0.3 * s)) spawnBurst (rng.range (3500.0, 5000.0), rng.range (6000.0, 8500.0), 2.0, 0.02, 0.06, rng.range (0.1, 0.22), 0.2 * s, rng.range (0.0, 0.06), X());
                    if (rng.chance (0.2)) cascade (gearDef (gMail), s * 0.7, 3, 0.62, rng.range (0.015, 0.035));
                    break;
                case gLeather: // a strap slapping and the leather creasing
                    if (rng.chance (0.4 * s)) spawnBurst (rng.range (250.0, 600.0), rng.range (180.0, 400.0), 0.8, 0.002, 0.014, 0.08, 0.5 * s, rng.range (0.0, 0.04), X());
                    if (rng.chance (0.3 * wear + 0.1)) spawnBurst (rng.range (900.0, 1600.0), rng.range (600.0, 1200.0), 2.5, 0.01, 0.03, 0.12, 0.16 * s, rng.range (0.02, 0.1), X());
                    break;
                case gCloth:   // a flap and a snap of the cloth
                    if (rng.chance (0.5 * s)) spawnBurst (rng.range (500.0, 1000.0), rng.range (1800.0, 3200.0), 0.7, 0.012, 0.04, 0.16, 0.45 * s, rng.range (0.0, 0.06), X());
                    if (rng.chance (0.25 * s)) spawnBurst (rng.range (2000.0, 3500.0), rng.range (1200.0, 2000.0), 1.2, 0.001, 0.01, 0.05, 0.3 * s, rng.range (0.08, 0.2), X());
                    break;
                case gCoins:   // the purse is shaken: coins fall back onto each other
                    if (rng.chance (0.55)) cascade (gearDef (gCoins), s, 3 + rng.below (4), rng.range (0.55, 0.72), rng.range (0.02, 0.05));
                    break;
                case gChains:  // links run over each other and the slack drops
                    if (rng.chance (0.4 * s)) spawnBurst (rng.range (2500.0, 4000.0), rng.range (1500.0, 2500.0), 1.6, 0.02, 0.08, rng.range (0.15, 0.3), 0.22 * s, rng.range (0.0, 0.08), X());
                    if (rng.chance (0.4)) cascade (gearDef (gChains), s * 0.8, 3 + rng.below (3), rng.range (0.6, 0.75), rng.range (0.025, 0.06));
                    break;
                case gKeys:    // the ring settles
                    if (rng.chance (0.5)) cascade (gearDef (gKeys), s, 3 + rng.below (3), rng.range (0.6, 0.78), rng.range (0.02, 0.045));
                    break;
                default:       // satchel: a buckle's two ticks, the flap of the bag, the bottles clinking
                    if (rng.chance (0.35 * s)) { const double f = rng.range (2800.0, 4200.0), t0 = rng.range (0.0, 0.05); spawnBurst (f, f, 14.0, 0.0005, 0.006, 0.03, 0.4 * s, t0, X()); spawnBurst (f * 1.4, f * 1.4, 14.0, 0.0005, 0.005, 0.03, 0.3 * s, t0 + rng.range (0.015, 0.04), X()); }
                    if (rng.chance (0.3 * s)) spawnBurst (rng.range (300.0, 700.0), rng.range (200.0, 400.0), 0.8, 0.003, 0.02, 0.1, 0.4 * s, rng.range (0.0, 0.05), X());
                    break;
            }
        }

        void spawnCreak (const GearDef& g, double s)
        {
            Creak* c = nullptr;
            for (auto& q : creaks) if (! q.on) { c = &q; break; }
            if (c == nullptr) return;
            if (smp > 0.0 && bankHas (2) && rng.uni() < smp)
            {
                const double xs = std::max (-1.0, std::min (1.0, rng.bip() * prm[pWidth] * 0.01));
                spawnSample (2, 0, std::min (1.0, s) * (0.3 + 0.7 * prm[pWear] * 0.01) * 0.8, xs, std::pow (2.0, 0.35 * rng.bip()), 0, false, 0.0);
                return;
            }
            Creak& cr = *c;
            cr = Creak{};
            cr.on = true;
            const double body = g.creakHz * (0.7 + 0.8 * rng.uni()) * (1.0 - 0.3 * (prm[pWeight] * 0.01 - 0.5));
            cr.f = rng.range (90.0, 340.0) * (0.8 + 0.4 * (1.0 - prm[pWeight] * 0.01));   // the slip rate
            cr.glide = 1.0 + (rng.bip() * 0.00012);
            const double len = 0.08 + 0.22 * rng.uni();
            cr.envInc = 1.0 / (len * sr);
            cr.amp = 0.06 * std::min (1.0, s) * (0.4 + 0.6 * prm[pWear] * 0.01 + 0.3 * g.creak);
            {   // the body of the thing: two modes
                auto mode = [&] (sk::Resonator& r, double hz, double dec)
                {
                    const double rr = std::exp (-6.9078 / (dec * sr));
                    r.reset(); r.set (sr, std::min (hz, sr * 0.44), dec, 0.5 / (1.0 - rr));
                };
                mode (cr.r1, body, 0.02 + 0.015 * rng.uni());
                mode (cr.r2, body * rng.range (1.9, 2.7), 0.012);
            }
            const double xc = std::max (-1.0, std::min (1.0, rng.bip() * prm[pWidth] * 0.01));
            spatial.placePan (cr.pan, std::asin (xc) * 0.9, 0.0, xc);
        }

        inline void tickPing (Ping& p)
        {
            if (p.wait > 0) { --p.wait; return; }
            double y = 0.0;
            for (int k = 0; k < p.nm; ++k)
            {
                const double nc = p.c[k] * p.rc[k] - p.s[k] * p.rs[k], ns = p.c[k] * p.rs[k] + p.s[k] * p.rc[k];
                p.c[k] = nc; p.s[k] = ns;
                y += ns * p.a[k];
                p.a[k] *= p.dec[k];
            }
            if (p.clickLeft > 0)
            {
                --p.clickLeft;
                p.clickS = p.clickS * p.clickC + rng.bip() * (1.0 - p.clickC);
                y += p.clickS * p.click * ((double) p.clickLeft / (0.003 * sr)) * 2.0;
            }
            bus.add (y, p.pan);
            double am = 0.0;
            for (int k = 0; k < p.nm; ++k) am += std::abs (p.a[k]);
            if (++p.age > (int) (2.5 * sr) || (p.clickLeft == 0 && am < 1.0e-5)) p.on = false;
        }

        inline void tickCreak (Creak& c)
        {
            c.ph += c.f * (1.0 + c.jit) / sr; c.ph -= std::floor (c.ph);
            c.f *= c.glide;
            c.env += c.envInc;
            if (c.env >= 1.0) { c.on = false; return; }
            const double e = std::sin (sk::pi * c.env);
            // (the sine's phase is now the stick-slip clock: each wrap is a slip)
            double x = 0.0;
            if (c.ph < c.f / sr) { c.jit = 0.05 * rng.bip(); x = (0.5 + 0.5 * rng.uni()) * e * e * c.amp * 0.35; }
            const double y = c.r1.process (x) + 0.6 * c.r2.process (x);
            bus.add (y, c.pan);
        }

        inline void tickBurst (Burst& b)
        {
            if (b.wait > 0) { --b.wait; return; }
            if (b.age < b.attN) b.env = (double) (b.age + 1) / b.attN; else b.env *= b.dec;
            if ((b.age & 31) == 0 && b.fk != 1.0) { b.f = std::min (sr * 0.4, b.f * b.fk); b.bp.bandpass (sr, b.f, b.q); }
            bus.add (b.bp.process (rng.bip()) * b.env * b.amp, b.pan);
            if (++b.age >= b.len || (b.age > b.attN && b.env < 1.0e-4)) b.on = false;
        }

        //----------------------------------------------------------------------
        // ---- your sounds as voices ----
        struct SVoice
        {
            bool on = false, grain = false;
            int slot = 0, wait = 0, side = 0;     // side: 0 point (pan), -1 / -2 the left / right bed
            double pos = 0.0, rate = 1.0, gain = 0.0, grainLen = 0.0, grainPos = 0.0;
            sk::Pan pan;
        };
        bool slotOk (int s) const { return mMeta.size() >= (size_t) (s * 3 + 3) && mMeta[(size_t) (s * 3)] > 64.0f; }
        bool bankHas (int bank) const { for (int k = 0; k < kBankCount; ++k) if (slotOk (kBankFirst[bank] + k)) return true; return false; }
        void spawnSample (int bank, int side, double gain, double x, double rate, int wait, bool grain, double grainSec)
        {
            int cand[kBankCount], n = 0;
            for (int k = 0; k < kBankCount; ++k) if (slotOk (kBankFirst[bank] + k)) cand[n++] = kBankFirst[bank] + k;
            if (n == 0) return;
            SVoice* v = nullptr;
            for (auto& q : svoices) if (! q.on) { v = &q; break; }
            if (v == nullptr) return;
            const int slot = cand[std::min (n - 1, (int) (rng.uni() * n))];
            const double len = (double) mMeta[(size_t) (slot * 3)], pk = std::max (0.05, (double) mMeta[(size_t) (slot * 3 + 1)]);
            *v = SVoice{};
            v->on = true; v->slot = slot; v->wait = wait; v->side = side; v->rate = std::max (0.25, std::min (4.0, rate));
            v->gain = gain / pk;
            v->grain = grain;
            if (grain)
            {
                v->grainLen = std::max (256.0, std::min (len, grainSec * sr));
                v->pos = rng.uni() * std::max (0.0, len - v->grainLen);
            }
            if (side == 0) spatial.placePan (v->pan, std::asin (x) * 0.9, 0.0, x);
        }
        inline void tickSample (SVoice& v)
        {
            if (v.wait > 0) { --v.wait; return; }
            const double len = (double) mMeta[(size_t) (v.slot * 3)];
            const int i0 = (int) v.pos;
            if (i0 + 1 >= (int) len || (v.grain && v.grainPos >= v.grainLen)) { v.on = false; return; }
            const float* a = mAudio.data() + (size_t) v.slot * (size_t) cap;
            const double fr = v.pos - i0, y = a[i0] * (1.0 - fr) + a[i0 + 1] * fr;
            double env = 1.0;
            if (v.grain) { const double u = v.grainPos / v.grainLen; env = 0.5 - 0.5 * std::cos (sk::twoPi * u); v.grainPos += v.rate; }
            v.pos += v.rate;
            const double s = y * env * v.gain;
            if (v.side == 0) bus.add (s, v.pan);
            else bus.add (s, v.side == -1 ? panBedL : panBedR);
        }

        void control()
        {
            smp = prm[pSamples] * 0.01;
            const auto P = [this] (int k) { return (double) prm[(size_t) k]; };
            const auto& g = gearDef ((int) std::lround (P (pGear)));
            thresh = 0.005 + (1.0 - P (pSensitivity) * 0.01) * 0.25;
            dryG = P (pDry) * 0.01;
            outGain = sk::dbToLin (P (pOutput)) * kTrim;
            limiter.setCeiling (sk::dbToLin (P (pCeiling)));
            rustleG = P (pRustle) * 0.01 * g.rustleLevel;
            actDecay = std::exp (-1.0 / (g.actTime * (0.7 + 0.6 * P (pLoose) * 0.01) * sr));
            holdN = std::max (4, (int) (sr / g.grainHz));
            for (int c = 0; c < 2; ++c) bp[c].bandpass (sr, g.rustleHz * (1.0 - 0.25 * P (pWear) * 0.01), g.rustleQ);
            // 1.7: the lower layer sits an octave and a bit under (more for cloth, leather and satchel, less for metal)
            {
                const int gi = (int) std::lround (P (pGear));
                static const double lo[kNumGears] = { 0.25, 0.1, 0.45, 0.5, 0.1, 0.2, 0.15, 0.4 };
                loMix = lo[gi < 0 ? 0 : (gi >= kNumGears ? kNumGears - 1 : gi)];
                for (int c = 0; c < 2; ++c) bpLo[c].bandpass (sr, g.rustleHz * 0.4 * (1.0 - 0.25 * P (pWear) * 0.01), 0.8);
                loGain = 1.7;
            }
            snap = false;
        }

        double sr = 48000.0;
        std::array<float, kNumParams> prm {};
        std::array<Ping, kPings> pings;
        std::array<Creak, kCreaks> creaks;
        std::array<Burst, kBursts> bursts;
        sk::Rng rng;
        sk::Limiter limiter;
        sk::Spatial spatial;
        sk::Bus bus;
        sk::Pan panBedL, panBedR;
        sk::Biquad bp[2], bpLo[2];
        double holdLo[2] {}, gateLo[2] {}, loMix = 0.3, loGain = 1.0, pers[3] = { 0.7, 0.4, 0.4 };
        int holdLoCount = 0, curVar = 0;
        sk::Env envOut;
        int ctl = 0, nextPulse = 0, sideNow = 1, cooldown = 0, holdN = 32, holdCount = 0, pulses = 0;
        bool pendingStep = false, stepPrev = false, playing = false, snap = true;
        double act = 0.0, actDecay = 0.9999, fast = 0.0, slow = 0.0, thresh = 0.1, dryG = 0.0, outGain = 0.8, outLvl = 0.0;
        double rustleG = 0.0, hold[2] {}, gate[2] {}, lastAge = 99.0, lastStrength = 0.0;
        double smp = 0.0;
        int grainWait = 0, cap = 144000, memVersion = 0;
        std::vector<float> mAudio, mMeta;
        std::array<SVoice, 40> svoices;
    };
}
