#pragma once

// Beastiary DSP: one growl, roar or screech becomes a pack.
//
// Every creature is a Warband voice (grain pitch shifter with its own pitch,
// reaction time, timbre and grit) plus creature layers:
//   Size    - pitch and formants move together (big beasts sound big)
//   Throat  - chest/throat resonances, independent of pitch
//   Hunger  - snarl (fast rough amplitude flutter), grit and a bite peak
//   Breath  - a breathy rasp riding the creature's own waveform, and real
//             breathing (inhale / exhale through its throat) between calls
//   Wet     - wet clicks and smacks of the mouth, more the louder it calls
//   Gutter  - a growl an octave below each creature, made from its own voice
//             (an octave divider gating the voice: a false-cord death growl)
//   Howl    - Howl Back: when you stop, each creature freezes your last note
//             and howls it back, after its own reaction, gliding down at its
//             own pitch
//   Harmony - creature sizes locked to octaves, fifths, a minor chord or
//             dissonant intervals instead of random
//   Answer  - (1.10, off by default) after your call the creatures answer your
//             last note one after another, each a little after the one before
//   Charge / Flee - (1.10, off by default) a loud sound pulls the pack in and
//             speeds it up, or sends it away; a cue switch does it on demand
//   Fly-by  - (1.10, off by default) on a cue the pack runs past you, with a
//             stronger doppler
// The pack physically moves around the listener (formations), and follows the
// input: when you are loud they close in and move faster. Distance gives
// level, air absorption, time of flight (so motion has real doppler) and a
// darker sound from behind.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "BeastiaryParams.h"
#include <algorithm>
#include <array>

namespace bst
{
    class Dsp
    {
    public:
        static constexpr int NB = 32;   // max creatures

        struct BeastView { float x = 0, y = 0, act = 0, gain = 0, size = 0, elev = 0; };
        struct View
        {
            std::array<BeastView, NB> b {};
            float excite = 0.0f, elev = 0.0f, dist = 12.0f;
            int formation = 0;
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate; glPrimed = false;
            inRing.init ((int) (sr * 8.0));
            reverb.prepare (sr, 2.0, 777u);
            limiter.prepareBassSafe (sr);
            spatial.prepare (sr);
            inSlow.set (sr, 0.03, 0.45);
            revHp.c = sk::lpCoef (160.0, sr);
            aspK = 1.0 - std::exp (-1.0 / (0.0012 * sr));
            for (auto& c : beasts)
            {
                c.obj.prepare (sr);
                c.env.set (sr, 0.002, 0.08);
                c.hsh.setWindow (0.06 * sr);
                c.gain = 0.0;
            }
            reset();
        }

        void reset()
        {
            for (auto& b : ovA) b.reset();
            for (auto& b : ovB) b.reset();   // (the overhead filters kept the last sound)
            inSlow.v = 0.0; revHp.s = 0.0; excite = 0.0;
            inRing.clear();
            reverb.reset();
            limiter.reset();
            for (auto& c : beasts) resetBeast (c);
            ctl = 0; refPeak = 0.0; ambRef = 0.0; orbit = 0.0; glideP = 1.0; talking = false; talkT = 0.0;
            rushAge = -1.0; flyAge = -1.0; chNow = 0.0; chScale = 1.0;
            snap = true; dirty = true;
            if (! traitsMade) regenerate (seed);
        }

        int getLatencySamples() const { return limiter.latency(); }

        void setOutput (sk::OutMode m, double lfe)
        {
            spatial.setLfe (lfe);
            if (m != spatial.mode()) { spatial.setMode (m); dirty = true; updateOverhead(); }
        }

        void regenerate (unsigned int newSeed)
        {
            seed = newSeed;
            sk::Rng r; r.seed (seed);
            for (int i = 0; i < NB; ++i)
            {
                auto& c = beasts[(size_t) i];
                c.rPitch = sk::frac (0.37 + i * 0.6180339887 + 0.1 * r.bip()) * 2.0 - 1.0;
                c.rTime  = sk::frac (0.11 + i * 0.5698402910 + 0.1 * r.bip());
                c.rRad   = sk::frac (0.73 + i * 0.4142135624 + 0.1 * r.bip());
                c.rAng   = r.uni();
                c.rSpeed = 0.6 + 0.8 * r.uni();
                c.rRough = r.uni();
                c.rForm  = r.bip();
                c.rGrit  = r.uni();
                c.rWin   = r.uni();
                c.rWing  = r.uni();
                c.rLvl   = r.bip();
                c.phase  = r.uni() * sk::twoPi;
                c.lfoPh  = r.uni();
                c.roughPh = r.uni();
                c.rHowl = r.uni();
                c.rng.seed (seed * 31u + (uint32_t) i * 7919u + 1u);
                c.lrng.seed (seed * 131u + (uint32_t) i * 104729u + 7u);
            }
            noise.seed (seed ^ 0xa5a5a5u);
            traitsMade = true;
            dirty = true;
        }

        void command (int c)
        {
            if (c == cmdRush) startRush();
            if (c == cmdFly)  startFly();
        }

        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;

            nActive   = std::max (1, std::min (NB, (int) std::floor (v[pPack] + 0.5f)));
            sizeT     = v[pSize];
            if (snap) sizeSt = sizeT; else sizeStep = std::abs (sizeT - sizeSt);   // else control() walks there in a quarter of a second (a jump clicked)
            throat    = v[pThroat];
            hunger    = v[pHunger] / 100.0;
            breath = wet = gutter = howl = 0.0;   // removed in 1.4: the pack is only voices circling you
            answer    = v[pAnswer] / 100.0;
            charge    = v[pCharge] / 100.0;
            flyTime   = v[pFlyTime];
            flyPath   = std::max (0, std::min (2, (int) std::lround (v[pFlyPath])));
            {
                const bool r = v[pRush] > 0.5f, f = v[pFly] > 0.5f;
                if (cuesPrimed) { if (r && ! lastRush) startRush(); if (f && ! lastFly) startFly(); }
                lastRush = r; lastFly = f; cuesPrimed = true;
            }
            harmony   = std::max (0, std::min (4, (int) std::lround (v[pHarmony])));
            variety   = v[pVariety];
            wobble    = v[pWobble];
            if (v[pReaction] != (float) reaction && ! snap) for (auto& c : beasts) c.jump = true;
            reaction  = v[pReaction];
            formation = (int) std::floor (v[pFormation] + 0.5f);
            if (v[pDistance] != (float) distM || v[pDepth] != (float) depthM)
            {
                distFrom = distNow; depthFrom = depthNow; glideP = 0.0;
            }
            distM     = v[pDistance];
            depthM    = v[pDepth];
            glideS    = v[pGlide];
            prowl     = v[pProwl] / 100.0;
            follow    = v[pFollow] / 100.0;
            width     = v[pWidth] / 100.0;
            revAmt    = v[pReverb] / 100.0;
            air       = v[pAir] / 100.0;
            levelLin  = sk::dbToLin (v[pLevel]);
            dryAmt    = v[pDry] / 100.0;
            if (! glPrimed) { levelS = levelLin; dryS = dryAmt; glPrimed = true; }
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));
            reverb.set (1.3, v[pDecay], 7000.0 - 4000.0 * air, 1.0);

            rebuild();
            dirty = false;
        }

        inline void process (double inL, double inR, double* out)
        {
            const double in = 0.5 * (inL + inR);
            inRing.push (in);
            ++sampleCount;
            if (std::abs (in) > 0.3 * refPeak && refPeak > 1.0e-3) lastVoiced = sampleCount;   // for Howl Back: the last moment you were loud
            const double eIn = inSlow.process (in);

            if (++ctl >= kCtl)
            {
                ctl = 0;
                control (eIn);
            }

            spatial.begin (bus);
            const int nv = bus.n;
            const bool bin = spatial.binaural();
            double rev = 0.0, sumG = 0.0;
            const double bK = breath * 7.0, wK = wet * 3.0;

            for (int i = 0; i < NB; ++i)
            {
                auto& c = beasts[(size_t) i];
                const double tgt = i < nActive ? 1.0 : 0.0;
                c.gain += (tgt - c.gain) * 0.0015;
                sumG += c.gain;
                if (c.gain < 0.0005) { if (tgt == 0.0) c.gain = 0.0; continue; }

                c.delay += c.delayStep;
                double s = c.sh.process (inRing, std::max (1.0, c.delay));
                // Howl Back: your last note, frozen and howled (the read point stays put in time)
                if (c.hLeft > 0)
                {
                    if (c.hWait > 0) --c.hWait;
                    else
                    {
                        const double u = 1.0 - (double) c.hLeft / c.hLen;
                        const double e = std::min (1.0, u * 7.0) * std::pow (1.0 - u, 0.7);
                        c.hDelay += 1.0;
                        s += c.hsh.process (inRing, std::min (c.hDelay, (double) inRing.size - 0.1 * sr)) * e * c.hAmp;
                        --c.hLeft;
                    }
                }
                s -= c.hp.process (s);
                s = c.body.process (c.f2.process (c.f1.process (s)));
                const double e = c.env.process (s);
                c.aspEnv += (std::abs (s) - c.aspEnv) * aspK;

                // Gutter: an octave below, from the voice itself (a divider gating it)
                if (gutter > 0.001)
                {
                    const double lo = c.gLp.process (s);
                    if (lo > c.gHys && c.gLast <= c.gHys) c.gFlip = -c.gFlip;
                    c.gLast = lo;
                    c.gHys = 0.02 * e;
                    const double sub = c.gSub.process (c.gFlip * e * 1.6);
                    s += (s * (0.5 + 0.5 * c.gFlip) * 0.9 + sub) * gutter * 0.8 - s * gutter * 0.35;
                }

                // Hunger: snarl flutter, grit and bite
                c.roughPh += c.roughInc * (1.0 + 0.35 * c.rng.bip());
                if (c.roughPh >= 1.0) c.roughPh -= 1.0;
                s *= 1.0 + c.hAm * sk::sin01 (c.roughPh);
                s = sk::sat (s * c.drv) * c.drvC;
                s = c.pres.process (s);

                const double n = c.rng.bip();

                // Breath: a rasp riding the voice's own waveform (pulses with
                // its pitch, so it sits inside the growl) ...
                double v = s + c.breathBp.process (n) * c.aspEnv * bK;

                // ... and breathing between calls, through the creature's throat
                c.brEnv += (c.brEnvT - c.brEnv) * 0.01;
                c.brHi  += (c.brHiT - c.brHi) * 0.01;
                if (c.brEnv > 1.0e-6)
                {
                    v += (c.brLo.process (n) * (1.0 - 0.5 * c.brHi) + c.brUp.process (n) * (0.45 + 0.55 * c.brHi)) * c.brEnv;
                }

                // Wet mouth: clicks and smacks, more the louder it calls
                {
                    double exc = 0.0;
                    if (c.clickLeft > 0) { exc = c.lrng.bip() * c.clickAmp; --c.clickLeft; }
                    v += c.wetRes.process (exc) * wK;
                }

                v = c.lpB.process (c.lpA.process (v));

                c.lvl += (c.tLvl - c.lvl) * 0.003;
                sk::approach (c.cur, c.tgt, 0.003, nv);
                c.duckS += (c.duck - c.duckS) * 0.015;   // the duck is set every 32 samples: followed per sample (about 1.4 ms) it no longer steps the sound
                v *= c.lvl * c.gain * (1.0 - c.duckS);
                if (bin) c.obj.process (v, 1.0, bus.earL, bus.earR);   // straight to the ears, exactly where it is
                else bus.add (v, c.cur);
                rev  += v * c.send;
            }

            levelS += (levelLin - levelS) * 0.0033; dryS += (dryAmt - dryS) * 0.0033;   // Level and Dry glide (about 7 ms): a jump clicked
            const double norm = levelS / std::pow (std::max (sumG, 1.0), 0.35);
            bus.scaleAll (norm); rev *= norm;

            // Brood overhead cue (a lift around 8 kHz, a dip near 1 kHz)
            // (binaural gets its height from the virtual speakers above instead)
            if (elevNow > 0.01 && spatial.mode() != sk::OutMode::binaural)
                for (int i = 0; i < nv; ++i) bus.v[i] = ovA[(size_t) i].process (ovB[(size_t) i].process (bus.v[i]));

            double rl = 0.0, rr = 0.0, lines[8];
            const double rin = rev * revAmt;
            reverb.processMulti (rin - revHp.process (rin), lines, rl, rr);
            spatial.reverb (bus, lines, rl, rr);

            bus.dryL = inL * dryS;
            bus.dryR = inR * dryS;
            spatial.render (bus, out);
            limiter.process (out, spatial.outputs());
        }

        void fillView (View& vw) const
        {
            for (int i = 0; i < NB; ++i)
            {
                const auto& c = beasts[(size_t) i];
                auto& b = vw.b[(size_t) i];
                b.x = (float) c.x; b.y = (float) c.y;
                b.act = (float) std::min (1.0, c.env.v / std::max (refPeak * 0.7, 1.0e-4));
                b.gain = (float) c.gain;
                b.size = (float) (c.baseCents / 1200.0);
                b.elev = (float) elevNow;
            }
            vw.excite = (float) excite;
            vw.dist = (float) distNow;
            vw.elev = (float) elevNow;
            vw.formation = formation;
        }

    private:
        static constexpr int kCtl = 32;

        struct Beast
        {
            // traits
            double rPitch = 0, rTime = 0, rRad = 0, rAng = 0, rSpeed = 1, rRough = 0, rForm = 0, rGrit = 0, rWin = 0, rWing = 0, rLvl = 0, rHowl = 0;
            // motion
            double x = 0, y = 10, tx = 0, ty = 10, phase = 0, wTimer = 0, wx = 0, wy = 10;
            // voice
            sk::Shifter sh;
            double delay = 0, delayStep = 0, duck = 0, duckS = 0, gain = 0, baseCents = 0, lfoPh = 0, lfoInc = 0;
            sk::Lp1 hp, lpA, lpB, gLp, gSub;
            sk::Biquad f1, f2, body, pres, breathBp, brLo, brUp;
            sk::Env env;
            sk::Resonator wetRes;
            double aspEnv = 0, vibDepth = 1;
            bool jump = false;
            double roughPh = 0, roughInc = 0, hAm = 0, drv = 1, drvC = 1;
            double clickAmp = 0; int clickLeft = 0;
            // breathing
            double brPh = 0, brInc = 0, brEnv = 0, brEnvT = 0, brHi = 0, brHiT = 0;
            // gutter
            double gFlip = 1.0, gLast = 0.0, gHys = 0.0;
            // howl back
            sk::Shifter hsh;
            int hWait = 0, hLeft = 0, hLen = 1;
            double hDelay = 0, hAmp = 0, hCents = 0, hGlide = 0;
            double big = 0, flyOff = 0;
            double lvl = 0, tLvl = 0, send = 0.3;
            sk::Pan cur { { 1.0, 1.0 } }, tgt { { 1.0, 1.0 } };
            sk::Rng rng, lrng;
            sk::BinObj obj;   // lrng: layers only, so they never disturb the voices
        };

        void resetBeast (Beast& c)
        {
            c.hp.s = c.lpA.s = c.lpB.s = c.gLp.s = c.gSub.s = 0.0;
            for (auto* b : { &c.f1, &c.f2, &c.body, &c.pres, &c.breathBp, &c.brLo, &c.brUp }) b->reset();
            c.wetRes.reset();
            c.obj.reset();
            c.env.v = 0.0; c.aspEnv = 0.0; c.clickLeft = 0; c.duck = 0.0; c.duckS = 0.0; c.jump = false;
            c.brEnv = c.brEnvT = c.brHi = c.brHiT = 0.0;
            c.gFlip = 1.0; c.gLast = c.gHys = 0.0; c.hLeft = 0; c.hWait = 0;
        }

        void rebuild()
        {
            for (int i = 0; i < NB; ++i)
            {
                auto& c = beasts[(size_t) i];
                c.baseCents = sizeSt * 100.0 + harmonyCents (i, c);
                const double big = sk::clampd (-c.baseCents / 2400.0, 0.0, 1.0);
                const double small = sk::clampd (c.baseCents / 1200.0, 0.0, 1.0);
                c.sh.setWindow (sr * (0.042 + 0.045 * big - 0.012 * small) * (0.85 + 0.3 * c.rWin));
                c.lfoInc = (3.0 + 3.0 * c.rRough) / sr;

                const double fs = std::pow (2.0, (throat + c.rForm * 1.5) / 12.0);
                const double pf = std::pow (2.0, c.baseCents / 2400.0);   // half the pitch move
                const double fDb = 3.0 + std::abs (throat) * 0.4;
                c.f1.peaking (sr, 620.0 * fs, 1.3, fDb);
                c.f2.peaking (sr, 1750.0 * fs, 1.4, fDb * 0.8);
                c.body.lowShelf (sr, 170.0, sk::clampd (-throat * 0.5 - sizeSt * 0.15, -6.0, 8.0));
                c.hp.c = sk::lpCoef (sk::clampd (110.0 * std::pow (2.0, c.baseCents / 1200.0 * 0.7), 25.0, 320.0), sr);

                c.pres.peaking (sr, 1800.0 * std::sqrt (fs) * std::sqrt (pf), 0.9, hunger * 9.0);
                c.drv  = 1.0 + hunger * 7.0 * (0.6 + 0.8 * c.rGrit);
                c.drvC = 1.0 / std::sqrt (c.drv);
                c.hAm  = hunger * 0.85 * (0.6 + 0.4 * c.rGrit);
                c.roughInc = (22.0 + 36.0 * c.rRough) * std::pow (2.0, c.baseCents / 1200.0 * 0.3) / sr;

                c.vibDepth = 0.7 + 0.6 * c.rWin;
                c.big = big;

                // breath: rasp in the voice, and breathing through the throat
                c.breathBp.bandpass (sr, 1150.0 * fs * pf, 0.8);
                c.brLo.bandpass (sr, sk::clampd (480.0 * fs * pf, 120.0, 1400.0), 1.6);
                c.brUp.bandpass (sr, sk::clampd (1700.0 * fs * pf, 500.0, 5000.0), 1.8);
                c.brInc = (0.26 + 0.6 * hunger) * std::pow (2.0, c.baseCents / 2400.0) * (0.8 + 0.4 * c.rSpeed) / sr;

                // gutter: the divider listens below the throat; the sub is soft
                c.gLp.c = sk::lpCoef (sk::clampd (500.0 * pf, 120.0, 1400.0), sr);
                c.gSub.c = sk::lpCoef (sk::clampd (260.0 * pf, 60.0, 700.0), sr);
                c.big = big;
            }

            const double elevT = formation == 4 ? 1.0 : 0.0;
            if (snap) { distNow = distM; depthNow = depthM; glideP = 1.0; }
            if (snap) { elevNow = elevT; for (auto& c : beasts) { placeHome (c, (int) (&c - &beasts[0]), 0.0); c.x = c.tx; c.y = c.ty; } }
            updateOverhead();
            snap = false;
        }

        // Harmony: where each creature sits relative to Size (cents)
        double harmonyCents (int i, const Beast& c) const
        {
            static const int sets[5][7] = { { 0 }, { 0, -12, 12, -24, 0, -12, 12 }, { 0, 7, -5, 12, -12, 19, 7 },
                                            { 0, 3, 7, -5, -9, 12, -12 }, { 0, 1, 6, -6, 11, -11, 13 } };
            static const int n[5] = { 1, 7, 7, 7, 7 };
            if (harmony == 0) return c.rPitch * variety;
            // locked to the chord, with a little of the variety as detune
            return sets[harmony][i % n[harmony]] * 100.0 + c.rPitch * std::min (variety, 300.0) * 0.08;
        }

        // Answer Each Other: each creature freezes the end of your call and howls it
        // back, one after another (each starts a little after the one before it,
        // and the answers thin out and fade along the chain).
        void startAnswers()
        {
            std::array<int, NB> order {};
            int n = 0;
            for (int i = 0; i < nActive; ++i) if (beasts[(size_t) i].hLeft <= 0) order[(size_t) n++] = i;
            std::sort (order.begin(), order.begin() + n, [this] (int a, int b) { return beasts[(size_t) a].rHowl < beasts[(size_t) b].rHowl; });
            double chain = 0.0;
            for (int k = 0; k < n; ++k)
            {
                auto& c = beasts[(size_t) order[(size_t) k]];
                if (c.lrng.uni() > 0.30 + 0.70 * answer) continue;   // not all of them answer
                const double wait = c.rTime * reaction * 0.0005 + 0.12 + chain;
                chain += 0.12 + 0.45 * c.lrng.uni();
                const double len = 0.8 + 1.4 * c.lrng.uni() + 0.7 * c.big;
                c.hWait = (int) (wait * sr);
                c.hLen = c.hLeft = (int) (len * sr);
                // the end of your call: just before the last moment you were loud
                c.hDelay = (double) (sampleCount - lastVoiced) + 0.12 * sr + c.hWait + c.delay;
                c.hCents = c.baseCents + (c.lrng.uni() < 0.3 ? 1200.0 : 0.0) * (c.big < 0.3 ? 1.0 : 0.0);
                c.hGlide = -(250.0 + 500.0 * c.lrng.uni()) / len;
                c.hsh.setCents (c.hCents);
                c.hAmp = answer * 1.6 * (0.75 + 0.35 * c.lrng.uni()) * (1.0 - 0.45 * (double) k / (double) std::max (1, n));
            }
        }

        // Charge cue: a one-shot rush (toward you, or away if Charge / Flee is below 0).
        void startRush() { rushAge = 0.0; }

        // Fly-by: the pack runs past you, staggered, with its own faster doppler.
        void startFly()
        {
            flyAge = 0.0; flyDur = std::max (0.5, flyTime);
            for (auto& c : beasts) c.flyOff = c.rTime * 0.35 * flyDur;
        }

        static double smooth01 (double x) { x = x < 0.0 ? 0.0 : (x > 1.0 ? 1.0 : x); return x * x * (3.0 - 2.0 * x); }

        void updateOverhead()
        {
            ovA[0].peaking (sr, 8000.0, 1.0, 5.0 * elevNow);
            ovB[0].peaking (sr, 1000.0, 0.8, -2.5 * elevNow);
            // new coefficients only: clearing the filters' memory on every update clicked
            for (auto& b : ovA) { const double z1 = b.z1, z2 = b.z2; b = ovA[0]; b.z1 = z1; b.z2 = z2; }
            for (auto& b : ovB) { const double z1 = b.z1, z2 = b.z2; b = ovB[0]; b.z1 = z1; b.z2 = z2; }
        }

        // Where a creature wants to be for the current formation.
        void placeHome (Beast& c, int i, double e)
        {
            const double R = std::max (1.0, (distNow + depthNow * c.rRad) * (1.0 - 0.5 * follow * std::min (e, 1.0)) * chScale);
            const double n = std::max (1, nActive);
            double th = 0.0, r = R;
            switch (formation)
            {
                case 0: th = sk::twoPi * i / n + orbit + 0.25 * std::sin (c.phase); break;
                case 1: th = (0.95 * std::sin (c.phase * 0.6 + c.rAng * 6.0)) * (0.4 + 0.6 * width); r = R * (1.0 + 0.15 * std::sin (c.phase * 0.37)); break;
                case 2: th = ((i & 1) ? 1.0 : -1.0) * (sk::pi * 0.5 + 0.45 * std::sin (c.phase)); break;
                case 3: th = sk::pi + 1.1 * std::sin (c.phase * 0.7 + c.rAng * 6.0); break;
                case 4: th = sk::twoPi * i / n + orbit * 1.6 + 0.4 * std::sin (c.phase * 0.5); r = R * (0.8 + 0.4 * std::sin (c.phase * 0.5)); break;
                default:
                {
                    if (c.wTimer <= 0.0 || std::hypot (c.wx - c.x, c.wy - c.y) < 1.0)
                    {
                        const double a = c.rng.uni() * sk::twoPi, rr = R * (0.4 + 0.8 * c.rng.uni());
                        c.wx = rr * std::sin (a) * (0.3 + 0.7 * width);
                        c.wy = rr * std::cos (a);
                        c.wTimer = 2.0 + 6.0 * c.rng.uni();
                    }
                    c.tx = c.wx; c.ty = c.wy;
                    return;
                }
            }
            c.tx = r * std::sin (th) * (formation == 0 || formation == 4 ? (0.35 + 0.65 * width) : 1.0);
            c.ty = r * std::cos (th);
        }

        void control (double eIn)
        {
            if (sizeSt != sizeT)
            {
                const double st = sizeStep * kCtl / (0.25 * sr);
                sizeSt = std::abs (sizeT - sizeSt) <= st ? sizeT : sizeSt + (sizeT > sizeSt ? st : -st);
                rebuild();
            }
            const double dt = kCtl / sr;

            // input following: loudness relative to the recent peak
            refPeak = std::max (eIn, refPeak * std::exp (-dt / 3.0));
            ambRef  = std::max (eIn, ambRef * std::exp (-dt / 6.0));   // breathing lives on a little after you stop

            // Distance / Pack Depth glide over Move Time; the pack moves with it
            double scaleOld = 0.0, depthOld = 0.0;
            bool gliding = false;
            if (glideP < 1.0)
            {
                scaleOld = distNow; depthOld = depthNow;
                glideP = glideS > 0.001 ? std::min (1.0, glideP + dt / glideS) : 1.0;
                const double k = glideP * glideP * (3.0 - 2.0 * glideP);
                distNow  = distFrom + (distM - distFrom) * k;
                depthNow = depthFrom + (depthM - depthFrom) * k;
                gliding = true;
            }
            const double eNow = refPeak > 1.0e-4 ? eIn / refPeak : 0.0;
            excite += (eNow - excite) * (eNow > excite ? 0.25 : 0.05);

            // Charge / Flee, and the Charge cue (all zero unless switched on)
            double rushE = 0.0;
            if (rushAge >= 0.0)
            {
                rushAge += dt;
                rushE = rushAge < 0.15 ? smooth01 (rushAge / 0.15) : rushAge < 0.65 ? 1.0 : smooth01 (1.0 - (rushAge - 0.65) / 1.6);
                if (rushAge > 2.3) rushAge = -1.0;
            }
            const double chT = charge * excite + (charge < 0.0 ? -1.0 : 1.0) * (charge == 0.0 ? 0.8 : std::abs (charge)) * rushE;
            chNow += (chT - chNow) * (std::abs (chT) > std::abs (chNow) ? 0.3 : 0.06);
            chScale = chNow > 0.0 ? std::max (0.25, 1.0 - 0.65 * chNow) : 1.0 - 1.8 * chNow;
            if (flyAge >= 0.0) { flyAge += dt; if (flyAge > flyDur * 1.35 + 0.1) flyAge = -1.0; }
            const double dLim = flyAge >= 0.0 ? 0.12 : 0.03;

            const double spd = (1.0 + 1.5 * follow * excite) * (1.0 + 2.0 * std::abs (chNow));
            orbit += dt * (0.05 + 0.55 * prowl) * spd;
            if (orbit > sk::twoPi) orbit -= sk::twoPi;

            const double elevT = formation == 4 ? 1.0 : 0.0;
            if (std::abs (elevT - elevNow) > 0.001)
            {
                elevNow += (elevT - elevNow) * 0.02;
                if (++ovCount >= 8) { ovCount = 0; updateOverhead(); }
            }

            const double vmax = 1.5 + 14.0 * prowl * spd;
            const double eRef = std::max (refPeak * 0.7, 1.0e-4);

            for (int i = 0; i < NB; ++i)
            {
                auto& c = beasts[(size_t) i];
                if (c.gain < 0.0005 && i >= nActive) continue;

                if (gliding)
                {
                    const double r0 = std::max (0.5, scaleOld + depthOld * c.rRad), r1 = std::max (0.5, distNow + depthNow * c.rRad);
                    c.x *= r1 / r0; c.y *= r1 / r0; c.wx *= r1 / r0; c.wy *= r1 / r0;
                }
                c.phase += dt * (0.05 + 0.6 * prowl) * c.rSpeed * spd;
                c.wTimer -= dt;
                placeHome (c, i, excite);
                bool flying = false;
                if (flyAge >= 0.0)
                {
                    const double u = (flyAge - c.flyOff) / flyDur;
                    if (u >= 0.0 && u <= 1.0)
                    {
                        const double X0 = sk::clampd (distNow * 2.5, 40.0, 80.0), s = (u * 2.0 - 1.0) * X0;
                        const double pass = 1.5 + 2.5 * c.rRad;   // closest approach in metres
                        if (flyPath == 0)      { c.x =  s;  c.y = pass; }
                        else if (flyPath == 1) { c.x = -s;  c.y = pass; }
                        else                   { c.x = (c.rAng - 0.5) * 3.0; c.y = -s; }
                        flying = true;
                    }
                }
                const double dx = c.tx - c.x, dy = c.ty - c.y, dd = std::hypot (dx, dy);
                const double step = std::min (dd, vmax * c.rSpeed * dt);
                if (! flying && dd > 1.0e-6) { c.x += dx / dd * step; c.y += dy / dd * step; }

                const double r = std::max (0.7, std::hypot (c.x, c.y));
                const double rear = sk::clampd (-c.y / r, 0.0, 1.0);

                // time of flight + reaction (smooth: real doppler as they move)
                // (time of flight follows smoothly with a gentle doppler; a big
                //  jump, or a Reaction change, dips and jumps instead)
                const double dT = (c.rTime * reaction * 0.001 + r / 343.0) * sr;
                const double diff = dT - c.delay;
                if (c.jump || std::abs (diff) > 0.25 * sr)
                {
                    c.duck = std::min (1.0, c.duck + 0.15);
                    c.delayStep = 0.0;
                    if (c.duck >= 1.0 && c.duckS > 0.995) { c.delay = dT; c.jump = false; }   // (the delay moves only once the sound is down)
                }
                else
                {
                    c.duck = std::max (0.0, c.duck - 0.08);
                    c.delayStep = sk::clampd (diff / kCtl, -dLim, dLim);
                }

                // pitch with vibrato and a little snarl jitter
                c.lfoPh += c.lfoInc * kCtl;
                if (c.lfoPh >= 1.0) c.lfoPh -= 1.0;
                c.sh.setCents (c.baseCents + wobble * c.vibDepth * sk::sin01 (c.lfoPh) + hunger * 18.0 * c.rng.bip());

                // level, pan, air. Far away really is far: about -40 dB and
                // muffled at the end of the range.
                const double g = 1.61 * sk::distanceGain (r, 10.0, 1.0) * std::exp (-r / 50.0)
                               * std::pow (10.0, c.rLvl * 3.0 / 20.0) * (1.0 - 0.15 * rear);
                c.tLvl = g;
                const double pan = sk::clampd (c.x / r, -1.0, 1.0) * width;
                spatial.placePan (c.tgt, std::atan2 (c.x, c.y), elevNow * sk::pi * 0.25, pan);
                if (spatial.binaural())
                    c.obj.set (std::atan2 (c.x * std::max (0.05, width), c.y), elevNow * sk::pi * 0.25, r);
                const double lpF = sk::clampd (18000.0 * std::exp (-r * (0.6 + 0.8 * air) / 28.0), 220.0, 20000.0)
                                 * (1.0 - 0.45 * rear) * (1.0 - 0.25 * elevNow);
                c.lpA.c = c.lpB.c = sk::lpCoef (std::max (lpF, 220.0), sr);
                c.send = 0.25 + 0.75 * std::min (r / 60.0, 1.0);

                // wet clicks and smacks, triggered by the creature's loudness
                const double act = std::min (1.5, c.env.v / eRef);
                if (wet > 0.001 && c.clickLeft <= 0 && c.lrng.chance (wet * 45.0 * act * dt))
                {
                    c.clickLeft = (int) (sr * (0.0006 + 0.0025 * c.lrng.uni()));
                    c.clickAmp = c.env.v * (0.4 + 1.6 * c.lrng.uni());
                    c.wetRes.set (sr, 1400.0 + 4200.0 * c.lrng.uni() * (0.6 + 0.4 * std::pow (2.0, c.baseCents / 2400.0)),
                                  0.002 + 0.008 * c.lrng.uni(), 1.0);
                }

                // the howl glides down while it holds the note
                if (c.hLeft > 0 && c.hWait <= 0)
                {
                    c.hCents += c.hGlide * dt;
                    c.hsh.setCents (c.hCents + wobble * 1.5 * sk::sin01 (c.lfoPh));
                }

                // breathing between calls: inhale (brighter, shorter) then exhale
                {
                    c.brPh += c.brInc * kCtl;
                    if (c.brPh >= 1.0) c.brPh -= 1.0;
                    const double x = c.brPh;
                    double env, hi;
                    if (x < 0.38) { const double q = std::sin (sk::pi * x / 0.38); env = 0.55 * q * q; hi = 1.0; }
                    else          { const double q = std::sin (sk::pi * (x - 0.38) / 0.62); env = q * q; hi = 0.0; }
                    const double quiet = std::max (0.0, 1.0 - 1.4 * act);
                    c.brEnvT = breath * ambRef * 3.5 * (0.8 + 0.5 * c.big) * env * quiet;
                    c.brHiT = hi;
                }

            }

            // Howl Back: you were calling and you stopped: they answer with your last note
            sinceLoud += dt;
            const bool voiced = (sampleCount - lastVoiced) < (long long) (0.22 * sr);   // a peak in the last 0.22 s
            if (refPeak > 1.0e-3 && eIn > refPeak * 0.35 && voiced) { if (! talking) talkT = 0.0; talking = true; talkT += dt; sinceLoud = 0.0; }
            else if (talking && ! voiced)
            {
                talking = false;
                if (answer > 0.001 && talkT > 0.25) startAnswers();
            }
        }

        double sr = 48000.0;
        sk::Ring inRing;
        sk::Fdn8 reverb;
        sk::Limiter limiter;
        sk::Env inSlow;
        sk::Lp1 revHp;
        std::array<sk::Biquad, sk::MaxV> ovA, ovB;
        sk::Spatial spatial;
        sk::Bus bus;
        sk::Rng noise;
        std::array<Beast, NB> beasts {};
        std::array<float, kNumParams> last {};
        unsigned int seed = 424242u;
        bool traitsMade = false, snap = true, dirty = true;
        int ctl = 0, ovCount = 0;

        int nActive = 6, formation = 0;
        double sizeT = -5, sizeStep = 0, sizeSt = -5, throat = 0, hunger = 0.35, breath = 0.3, wet = 0.25, gutter = 0.2, howl = 0.3, variety = 350, wobble = 25, reaction = 220;
        int harmony = 0;
        double answer = 0.0, charge = 0.0, flyTime = 2.5, rushAge = -1.0, flyAge = -1.0, flyDur = 2.5, chNow = 0.0, chScale = 1.0;
        int flyPath = 0;
        bool lastRush = false, lastFly = false, cuesPrimed = false;
        bool talking = false;
        double talkT = 0.0, sinceLoud = 0.0;
        long long sampleCount = 0, lastVoiced = 0;
        double distM = 12, depthM = 14, prowl = 0.35, follow = 0.5, width = 1.0, revAmt = 0.18, air = 0.5, levelLin = 1, dryAmt = 0, levelS = 1, dryS = 0; bool glPrimed = false;
        double refPeak = 0.0, ambRef = 0.0, excite = 0.0, orbit = 0.0, elevNow = 0.0;
        double distNow = 12, depthNow = 14, distFrom = 12, depthFrom = 14, glideP = 1.0, glideS = 1.0;
        double aspK = 0.02;
    };
}
