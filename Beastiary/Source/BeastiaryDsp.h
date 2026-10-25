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
//   Wet     - small saliva crackles inside the voice, on its own peaks
//   Wings   - wingbeats: an air "whump" on the downstroke, leathery flutter,
//             and a softer whoosh on the upstroke
//   Feet    - footsteps while a creature moves; the thump, weight and stride
//             follow that creature's own pitch (low voice = huge feet)
// The pack physically moves around the listener (formations), and follows the
// input: when you are loud they close in and move faster. Distance gives
// level, air absorption, time of flight (so motion has real doppler) and a
// darker sound from behind.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "BeastiaryParams.h"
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
            sr = sampleRate;
            inRing.init ((int) (sr * 3.3));
            reverb.prepare (sr, 2.0, 777u);
            limiter.prepare (sr);
            spatial.prepare (sr);
            inSlow.set (sr, 0.03, 0.45);
            revHp.c = sk::lpCoef (160.0, sr);
            aspK = 1.0 - std::exp (-1.0 / (0.0012 * sr));
            for (auto& c : beasts)
            {
                c.obj.prepare (sr);
                c.env.set (sr, 0.002, 0.08);
                c.gain = 0.0;
            }
            reset();
        }

        void reset()
        {
            inRing.clear();
            reverb.reset();
            limiter.reset();
            for (auto& c : beasts) resetBeast (c);
            ctl = 0; refPeak = 0.0; ambRef = 0.0; orbit = 0.0; glideP = 1.0;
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
                c.wingPh = r.uni();
                c.rng.seed (seed * 31u + (uint32_t) i * 7919u + 1u);
                c.lrng.seed (seed * 131u + (uint32_t) i * 104729u + 7u);
            }
            noise.seed (seed ^ 0xa5a5a5u);
            traitsMade = true;
            dirty = true;
        }

        void command (int) {}

        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;

            nActive   = std::max (1, std::min (NB, (int) std::floor (v[pPack] + 0.5f)));
            sizeSt    = v[pSize];
            throat    = v[pThroat];
            hunger    = v[pHunger] / 100.0;
            breath    = v[pBreath] / 100.0;
            wet       = v[pWet] / 100.0;
            wings     = v[pWings] / 100.0;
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
            feet      = v[pFeet] / 100.0;
            prowl     = v[pProwl] / 100.0;
            follow    = v[pFollow] / 100.0;
            width     = v[pWidth] / 100.0;
            revAmt    = v[pReverb] / 100.0;
            air       = v[pAir] / 100.0;
            levelLin  = sk::dbToLin (v[pLevel]);
            dryAmt    = v[pDry] / 100.0;
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));
            reverb.set (1.3, v[pDecay], 7000.0 - 4000.0 * air, 1.0);

            rebuild();
            dirty = false;
        }

        inline void process (double inL, double inR, double* out)
        {
            const double in = 0.5 * (inL + inR);
            inRing.push (in);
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
            const double bK = breath * 7.0, wK = wet * 5.5;

            for (int i = 0; i < NB; ++i)
            {
                auto& c = beasts[(size_t) i];
                const double tgt = i < nActive ? 1.0 : 0.0;
                c.gain += (tgt - c.gain) * 0.0015;
                sumG += c.gain;
                if (c.gain < 0.0005) { if (tgt == 0.0) c.gain = 0.0; continue; }

                c.delay += c.delayStep;
                double s = c.sh.process (inRing, std::max (1.0, c.delay));
                s -= c.hp.process (s);
                s = c.body.process (c.f2.process (c.f1.process (s)));
                const double e = c.env.process (s);
                c.aspEnv += (std::abs (s) - c.aspEnv) * aspK;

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

                // Wet mouth: tiny crackles on the voice's own peaks, through the mouth
                if (c.clickLeft > 0)
                {
                    --c.clickLeft;
                    v += c.wetLp.process (c.wetRes.process (c.lrng.bip() * c.clickAmp)) * c.aspEnv * wK;
                }
                else
                    v += c.wetLp.process (c.wetRes.process (0.0)) * c.aspEnv * wK;

                // Wings: downstroke whump + leathery flutter, softer upstroke whoosh
                c.wingCur += (c.wingLvl - c.wingCur) * 0.002;
                if (c.wingCur > 1.0e-6)
                {
                    c.wingPh += c.wingInc;
                    if (c.wingPh >= 1.0) { c.wingPh -= 1.0; c.wD1 = c.wD2 = c.wL1 = 1.0; }
                    else if (c.wingPh >= 0.5 && c.wingPh - c.wingInc < 0.5) { c.wU1 = c.wU2 = 1.0; }
                    c.wD1 *= c.wDecD; c.wL1 *= c.wDecL; c.wD2 *= c.wDecA;
                    c.wU1 *= c.wDecU; c.wU2 *= c.wDecA;
                    const double down = c.wD1 - c.wD2, leather = std::max (0.0, c.wL1 - c.wD2), up = c.wU1 - c.wU2;
                    c.flPh += c.flInc * (1.0 + 0.3 * n);
                    if (c.flPh >= 1.0) c.flPh -= 1.0;
                    const double fl = 0.5 + 0.5 * sk::sin01 (c.flPh);
                    const double thump = c.wThB.process (c.wThA.process (n));
                    v += (thump * down * 9.0 + c.wingBp.process (n) * leather * (0.25 + 0.75 * fl * fl) * 1.6
                          + c.wWh.process (n) * up * 1.2) * c.wingCur;
                }

                // Footsteps: thump pitched by the creature's size, plus ground scuff
                if (c.stE1 > 1.0e-5)
                {
                    c.stE1 *= c.stDec1; c.stCr *= c.stDecC; c.stE2 *= c.stDecA;
                    c.stPh += c.stInc * (1.0 + 0.8 * c.stE1);
                    if (c.stPh >= 1.0) c.stPh -= 1.0;
                    v += (sk::sin01 (c.stPh) * (c.stE1 - c.stE2) * c.thG
                          + c.crBp.process (n) * std::max (0.0, c.stCr - c.stE2) * c.crG) * c.stAmp;
                }

                v = c.lpB.process (c.lpA.process (v));

                c.lvl += (c.tLvl - c.lvl) * 0.003;
                sk::approach (c.cur, c.tgt, 0.003, nv);
                v *= c.lvl * c.gain * (1.0 - c.duck);
                if (bin) c.obj.process (v, 1.0, bus.earL, bus.earR);   // straight to the ears, exactly where it is
                else bus.add (v, c.cur);
                rev  += v * c.send;
            }

            const double norm = levelLin / std::pow (std::max (sumG, 1.0), 0.35);
            bus.scaleAll (norm); rev *= norm;

            // Brood overhead cue (a lift around 8 kHz, a dip near 1 kHz)
            // (binaural gets its height from the virtual speakers above instead)
            if (elevNow > 0.01 && spatial.mode() != sk::OutMode::binaural)
                for (int i = 0; i < nv; ++i) bus.v[i] = ovA[(size_t) i].process (ovB[(size_t) i].process (bus.v[i]));

            double rl = 0.0, rr = 0.0, lines[8];
            const double rin = rev * revAmt;
            reverb.processMulti (rin - revHp.process (rin), lines, rl, rr);
            spatial.reverb (bus, lines, rl, rr);

            bus.dryL = inL * dryAmt;
            bus.dryR = inR * dryAmt;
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
            double rPitch = 0, rTime = 0, rRad = 0, rAng = 0, rSpeed = 1, rRough = 0, rForm = 0, rGrit = 0, rWin = 0, rWing = 0, rLvl = 0;
            // motion
            double x = 0, y = 10, tx = 0, ty = 10, phase = 0, wTimer = 0, wx = 0, wy = 10;
            // voice
            sk::Shifter sh;
            double delay = 0, delayStep = 0, duck = 0, gain = 0, baseCents = 0, lfoPh = 0, lfoInc = 0;
            sk::Lp1 hp, lpA, lpB, wetLp, wThA, wThB, wWh;
            sk::Biquad f1, f2, body, pres, breathBp, wingBp, brLo, brUp, crBp;
            sk::Env env;
            sk::Resonator wetRes;
            double aspEnv = 0, vibDepth = 1;
            bool jump = false;
            double roughPh = 0, roughInc = 0, hAm = 0, drv = 1, drvC = 1;
            double clickAmp = 0; int clickLeft = 0;
            // breathing
            double brPh = 0, brInc = 0, brEnv = 0, brEnvT = 0, brHi = 0, brHiT = 0;
            // wings
            double wingPh = 0, wingInc = 0, wingLvl = 0, wingCur = 0, flPh = 0, flInc = 0;
            double wD1 = 0, wD2 = 0, wL1 = 0, wU1 = 0, wU2 = 0, wDecD = 0, wDecL = 0, wDecU = 0, wDecA = 0;
            // footsteps
            double stAcc = 0, stCool = 0, stPh = 0, stInc = 0, stE1 = 0, stE2 = 0, stCr = 0;
            double stDec1 = 0, stDecA = 0, stDecC = 0, stAmp = 0, thG = 0, crG = 0, stride = 0.5, big = 0;
            double lvl = 0, tLvl = 0, send = 0.3;
            sk::Pan cur { { 1.0, 1.0 } }, tgt { { 1.0, 1.0 } };
            sk::Rng rng, lrng;
            sk::BinObj obj;   // lrng: layers only, so they never disturb the voices
        };

        void resetBeast (Beast& c)
        {
            c.hp.s = c.lpA.s = c.lpB.s = c.wetLp.s = c.wThA.s = c.wThB.s = c.wWh.s = 0.0;
            for (auto* b : { &c.f1, &c.f2, &c.body, &c.pres, &c.breathBp, &c.wingBp, &c.brLo, &c.brUp, &c.crBp }) b->reset();
            c.wetRes.reset();
            c.obj.reset();
            c.env.v = 0.0; c.aspEnv = 0.0; c.clickLeft = 0; c.duck = 0.0; c.jump = false;
            c.brEnv = c.brEnvT = c.brHi = c.brHiT = 0.0;
            c.wingCur = c.wingLvl = c.wD1 = c.wD2 = c.wL1 = c.wU1 = c.wU2 = 0.0;
            c.stAcc = c.stCool = c.stE1 = c.stE2 = c.stCr = 0.0;
        }

        void rebuild()
        {
            for (int i = 0; i < NB; ++i)
            {
                auto& c = beasts[(size_t) i];
                c.baseCents = sizeSt * 100.0 + c.rPitch * variety;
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

                // wet mouth: softened, through the mouth
                c.wetLp.c = sk::lpCoef (3200.0 * std::sqrt (pf), sr);

                // wings: bigger creatures beat slower and deeper
                const double wRate = sk::clampd (3.0 * pf, 0.7, 9.0) * (0.85 + 0.3 * c.rWing);
                c.wingInc = wRate / sr;
                c.wThA.c = c.wThB.c = sk::lpCoef (sk::clampd (110.0 * pf, 45.0, 260.0), sr);
                c.wingBp.bandpass (sr, sk::clampd (1300.0 * pf, 500.0, 3500.0), 0.9);
                c.wWh.c = sk::lpCoef (sk::clampd (700.0 * pf, 250.0, 1600.0), sr);
                c.wDecD = sk::timeCoef (0.32 / wRate, sr);
                c.wDecL = sk::timeCoef (0.12 / wRate, sr);
                c.wDecU = sk::timeCoef (0.22 / wRate, sr);
                c.wDecA = sk::timeCoef (0.035 / wRate, sr);
                c.flInc = (38.0 + 30.0 * c.rRough) * std::sqrt (pf) / sr;

                // feet: the creature's own pitch decides how huge each step is
                const double up = std::pow (2.0, c.baseCents / 1200.0);           // 0.25 (huge) .. 2 (tiny)
                c.stride = sk::clampd (0.45 * std::pow (up, -0.9), 0.12, 2.2) * (0.85 + 0.3 * c.rSpeed);
                c.stInc  = sk::clampd (72.0 * std::pow (up, 0.8), 24.0, 240.0) / sr;
                const double stT = sk::clampd (0.045 * std::pow (up, -0.9), 0.012, 0.26);
                c.stDec1 = sk::timeCoef (stT, sr);
                c.stDecC = sk::timeCoef (0.012 + 0.35 * stT, sr);
                c.stDecA = sk::timeCoef (0.0015 + 0.01 * big, sr);
                c.crBp.bandpass (sr, sk::clampd (1000.0 * std::pow (up, 0.7), 220.0, 4500.0), 0.9);
                c.thG = 0.55 + 0.9 * big;
                c.crG = (0.9 + 1.2 * small) * 2.2;
            }

            const double elevT = formation == 4 ? 1.0 : 0.0;
            if (snap) { distNow = distM; depthNow = depthM; glideP = 1.0; }
            if (snap) { elevNow = elevT; for (auto& c : beasts) { placeHome (c, (int) (&c - &beasts[0]), 0.0); c.x = c.tx; c.y = c.ty; } }
            updateOverhead();
            snap = false;
        }

        void updateOverhead()
        {
            ovA[0].peaking (sr, 8000.0, 1.0, 5.0 * elevNow);
            ovB[0].peaking (sr, 1000.0, 0.8, -2.5 * elevNow);
            for (auto& b : ovA) { b = ovA[0]; b.reset(); }
            for (auto& b : ovB) { b = ovB[0]; b.reset(); }
        }

        // Where a creature wants to be for the current formation.
        void placeHome (Beast& c, int i, double e)
        {
            const double R = std::max (1.0, (distNow + depthNow * c.rRad) * (1.0 - 0.5 * follow * std::min (e, 1.0)));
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
            const double dt = kCtl / sr;

            // input following: loudness relative to the recent peak
            refPeak = std::max (eIn, refPeak * std::exp (-dt / 3.0));
            ambRef  = std::max (eIn, ambRef * std::exp (-dt / 6.0));   // breathing, wings and feet live on a little after you stop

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

            const double spd = 1.0 + 1.5 * follow * excite;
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

                const double x0 = c.x, y0 = c.y;
                if (gliding)
                {
                    const double r0 = std::max (0.5, scaleOld + depthOld * c.rRad), r1 = std::max (0.5, distNow + depthNow * c.rRad);
                    c.x *= r1 / r0; c.y *= r1 / r0; c.wx *= r1 / r0; c.wy *= r1 / r0;
                }
                c.phase += dt * (0.05 + 0.6 * prowl) * c.rSpeed * spd;
                c.wTimer -= dt;
                placeHome (c, i, excite);
                const double dx = c.tx - c.x, dy = c.ty - c.y, dd = std::hypot (dx, dy);
                const double step = std::min (dd, vmax * c.rSpeed * dt);
                if (dd > 1.0e-6) { c.x += dx / dd * step; c.y += dy / dd * step; }

                // footsteps: one per stride while it moves, an odd shuffle while it waits
                c.stCool -= dt;
                if (feet > 0.001 && formation != 4 && i < nActive)
                {
                    const double moved = std::hypot (c.x - x0, c.y - y0);
                    c.stAcc += std::min (moved, 0.5);
                    const bool walk = c.stAcc >= c.stride;
                    const bool shuffle = moved < 0.002 && c.lrng.chance (0.35 * dt);
                    if ((walk || shuffle) && c.stCool <= 0.0)
                    {
                        c.stAcc = walk ? std::fmod (c.stAcc, c.stride) : c.stAcc;
                        c.stCool = 0.11 + 0.1 * c.big;
                        c.stE1 = c.stE2 = c.stCr = 1.0;
                        c.stPh = 0.0;
                        c.stAmp = feet * ambRef * (walk ? 1.0 : 0.45) * (0.65 + 0.7 * c.lrng.uni()) * (0.8 + 0.8 * c.big);
                    }
                    else if (walk) c.stAcc = std::min (c.stAcc, c.stride * 2.0);
                }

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
                    if (c.duck >= 1.0) { c.delay = dT; c.jump = false; }
                }
                else
                {
                    c.duck = std::max (0.0, c.duck - 0.08);
                    c.delayStep = sk::clampd (diff / kCtl, -0.03, 0.03);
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

                // wet crackles: only while it is actually voicing, scaled by the
                // voice itself (the crackle rides on aspEnv in the audio loop)
                const double act = std::min (1.5, c.env.v / eRef);
                if (wet > 0.001 && c.clickLeft <= 0 && act > 0.2 && c.lrng.chance (wet * 70.0 * act * dt))
                {
                    c.clickLeft = (int) (sr * (0.0002 + 0.0007 * c.lrng.uni()));
                    c.clickAmp = 0.5 + 1.0 * c.lrng.uni();
                    c.wetRes.set (sr, (1600.0 + 2600.0 * c.lrng.uni()) * std::pow (2.0, c.baseCents / 2400.0),
                                  0.0015 + 0.004 * c.lrng.uni(), 1.0);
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

                c.wingLvl = wings * ambRef * 2.8 * (0.6 + 0.4 * excite) * (formation == 4 ? 1.0 : 0.6);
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
        double sizeSt = -5, throat = 0, hunger = 0.35, breath = 0.3, wet = 0.25, wings = 0, variety = 350, wobble = 25, reaction = 220;
        double distM = 12, depthM = 14, prowl = 0.35, follow = 0.5, width = 1.0, revAmt = 0.18, air = 0.5, levelLin = 1, dryAmt = 0;
        double refPeak = 0.0, ambRef = 0.0, excite = 0.0, orbit = 0.0, elevNow = 0.0;
        double distNow = 12, depthNow = 14, distFrom = 12, depthFrom = 14, glideP = 1.0, glideS = 1.0, feet = 0.3;
        double aspK = 0.02;
    };
}
