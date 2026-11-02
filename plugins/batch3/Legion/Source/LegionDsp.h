#pragma once

// Legion DSP: one sound becomes a legion standing around you.
//
// Warband's partner. Warband turns one voice into an army of voices; Legion
// turns any sound (a footstep, a sword scrape, a shield hit, a creature call)
// into up to 32 copies, each standing in its own place on the field:
//   Ranks / Formation / Banners - where every copy stands: up to three squads,
//              each at its own banner, in one of eight formations (a marching
//              Column passes by, Skirmishers roam, Wheel turns it all).
//   Chaos    - what makes each copy its own: a time offset, a slow pitch drift
//              (doppler jitter on its delay, so hits stay sharp), level, tone.
//   Stagger  - spreads the copies' hits in time (front to back, a ripple
//              around you, volleys ...), optionally on the host's tempo grid.
//   Spread   - 0..100% spills each copy into the speakers either side of it;
//              100..200% sends it through per-speaker velvet-noise
//              decorrelators into a wash around the room.
//   Charge   - the legion walks from Distance to Halt At (true doppler).
//   Walk     - YOU walk a route through the legion (Journey), the whole legion
//              surges closer and falls back (Tide, Ebb) and every copy walks
//              about its own patch (Milling), so panning and doppler are alive.
//   Gear     - every hit of every copy rings its own chainmail and plate,
//              from its own place (input transients, read at each copy's delay).
//   Ground   - what they stand on: colour, and a reflection off the ground.
//   Field    - air absorption, wind gusts, a reverb, and an echo off cliffs
//              behind you that comes back from the opposite side.
//   LFE      - a 4th-order Linkwitz-Riley low-pass of the input feeds the LFE
//              channel once (not smeared by the copies), timed to the front rank.
//   Fold     - measures how much of the legion survives a fold-down to stereo
//              (or mono, from stereo), and can play the fold-down to check.
// The engine is plain C++ (no JUCE) and doesn't allocate in process().

#include "SkDsp.h"
#include "SkSpatial.h"
#include "LegionParams.h"
#include <algorithm>
#include <array>

namespace lgn
{
    class Dsp
    {
    public:
        static constexpr int NE = 32;      // max copies
        static constexpr int NBan = 3;     // max banners

        struct EntityView { float x = 0, y = 0, act = 0, gain = 0; int banner = 0; };
        struct View
        {
            std::array<EntityView, NE> e {};
            float bannerAz[NBan] {};     // radians, including Wheel
            float dist = 15.0f, depth = 10.0f, charge = 0.0f, spread = 0.0f, wind = 0.0f, cliffs = 0.0f, onset = 0.0f;
            float foldDb = 0.0f;
            float bannerDist[NBan] {};   // how far each banner is from where you are now
            float lx = 0, ly = 0, heading = 0, tide = 0;   // you on your route, and the tide
            bool foldValid = false, foldListen = false;
            int banners = 1, formation = 0, ranks = 12, mode = 0;
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            ebbDrift.set (sr, 13.0);
            inRing.init ((int) (sr * 4.5));
            onRing.init ((int) (sr * 4.5));
            lfeRing.init ((int) (sr * 4.5));
            reverb.prepare (sr, 2.0, 4242u);
            limiter.prepare (sr);
            spatial.prepare (sr);
            spatial.setLfe (0.0);      // Legion feeds the LFE itself (from the input)
            fastEnv.set (sr, 0.0005, 0.030);
            slowEnv.set (sr, 0.030, 0.350);
            revHp.c = sk::lpCoef (150.0, sr);
            foldK = 1.0 - std::exp (-1.0 / (0.3 * sr));
            for (auto& f : foldHp) f.highpass (sr, 300.0, 0.7071);
            for (auto& e : ents)
            {
                e.obj.prepare (sr);
                e.env.set (sr, 0.002, 0.12);
                e.shA.setWindow (0.025 * sr);
                e.shB.setWindow (0.025 * sr);
            }
            // velvet-noise decorrelators, one per virtual speaker (fixed, not rerolled)
            sk::Rng vr; vr.seed (90210u);
            const double spacing = 0.026 * sr / kTaps;
            for (int c = 0; c < sk::MaxV; ++c)
            {
                vRing[(size_t) c].init ((int) (0.03 * sr) + 8);
                double pw = 0.0;
                for (int k = 0; k < kTaps; ++k)
                {
                    const int d = (int) std::floor ((k + 0.1 + 0.8 * vr.uni()) * spacing);
                    vTapD[(size_t) c][(size_t) k] = std::max (0, d);
                    const double g = std::exp (-(double) d / (0.009 * sr)) * (vr.uni() < 0.5 ? -1.0 : 1.0);
                    vTapG[(size_t) c][(size_t) k] = g;
                    pw += g * g;
                }
                const double nrm = 1.0 / std::sqrt (std::max (pw, 1.0e-9));
                for (auto& g : vTapG[(size_t) c]) g *= nrm;
                cRing[(size_t) c].init ((int) (2.6 * sr) + 8);
                cLp[(size_t) c].c = sk::lpCoef (3500.0, sr);
            }
            reset();
        }

        void reset()
        {
            inRing.clear(); onRing.clear(); lfeRing.clear();
            reverb.reset();
            limiter.reset();
            for (auto& r : vRing) r.clear();
            for (auto& r : cRing) r.clear();
            for (auto& l : cLp) l.s = 0.0;
            for (auto& f : foldHp) f.reset();
            for (auto& e : ents) resetEntity (e);
            lfeA.reset(); lfeB.reset();
            fastEnv.v = slowEnv.v = 0.0;
            ctl = 0; refr = 0; onsetHold = 0; onsetAmp = 0.0; excite = 0.0;
            orbit = 0.0; colPos = 0.0; chargeNow = 0.0; refPeak = 0.0;
            foldP = foldR = 0.0; shiftMix = 0.0; lfeDelay = 0.0; lfeStep = 0.0;
            cliffD = -1.0; cliffMix = 0.0;
            lx = ly = lh = 0.0; walkT = 0.0;
            snapAll = true; dirty = true;
            if (! traitsMade) regenerate (seed);
        }

        int getLatencySamples() const { return limiter.latency(); }

        void setOutput (sk::OutMode m, double lfe)
        {
            lfeSend = lfe;
            if (m != spatial.mode()) { spatial.setMode (m); spatial.setLfe (0.0); dirty = true; snapPans = true; }
        }

        void setTransport (double bpm, double, bool)
        {
            if (bpm > 1.0 && std::abs (bpm - bpmNow) > 0.01) { bpmNow = bpm; if (syncOn) dirty = true; }
        }

        void regenerate (unsigned int newSeed)
        {
            seed = newSeed;
            sk::Rng r; r.seed (seed);
            for (int i = 0; i < NE; ++i)
            {
                auto& e = ents[(size_t) i];
                e.rJx   = r.bip();
                e.rJy   = r.bip();
                e.rTime = sk::frac (0.21 + i * 0.6180339887 + 0.12 * r.bip());
                e.rStag = sk::frac (0.47 + i * 0.7548776662 + 0.15 * r.bip());
                e.rTone = r.bip();
                e.rLvl  = r.bip();
                e.rJit  = 0.4 + 0.6 * r.uni();
                e.jInc  = (0.12 + 0.28 * r.uni()) / sr;
                e.jPh   = r.uni();
                e.rPlate = r.uni();
                e.rMail  = r.uni();
                e.rSkA = r.bip(); e.rSkR = r.uni();
                e.rng.seed (seed * 31u + (uint32_t) i * 7919u + 3u);
                e.gust = 0.0; e.gustT = 0.0; e.gustTimer = r.uni();
                e.skTimer = r.uni() * 2.0;
                e.skA = e.rSkA * 0.5; e.skR = e.rSkR;
                e.gW1 = 0.25 + 0.45 * r.uni(); e.gW2 = 0.25 + 0.45 * r.uni();
                e.gPh1 = r.uni() * sk::twoPi; e.gPh2 = r.uni() * sk::twoPi;
            }
            gRng.seed (seed * 977u + 5u);
            traitsMade = true;
            dirty = true;
        }

        void command (int c)
        {
            if (c == 0) foldListen = true;
            if (c == 1) foldListen = false;
        }

        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;

            nActive   = std::max (1, std::min (NE, (int) std::lround (v[pRanks])));
            chaos     = v[pChaos] / 100.0;
            spread    = v[pSpread] / 100.0;
            stagger   = v[pStagger] / 100.0;
            formation = std::max (0, std::min (7, (int) std::lround (v[pFormation])));
            distT     = v[pDistance];
            depthT    = v[pDepth];
            frontage  = v[pFrontage] * sk::pi / 180.0;
            glideS    = v[pGlide];
            width     = v[pWidth] / 100.0;
            nBanners  = std::max (1, std::min (NBan, (int) std::lround (v[pBanners])));
            bearing[0] = v[pBearing1] * sk::pi / 180.0;
            bearing[1] = v[pBearing2] * sk::pi / 180.0;
            bearing[2] = v[pBearing3] * sk::pi / 180.0;
            wheel     = v[pWheel] * sk::pi / 180.0;
            chargeOn  = v[pCharge] > 0.5f;
            chargeS   = std::max (0.5, (double) v[pChargeTime]);
            haltM     = v[pHalt];
            pace      = v[pPace] / 100.0;
            journeyP  = v[pJourney] / 100.0;
            route     = std::max (0, std::min (2, (int) std::lround (v[pRoute])));
            reach     = v[pReach];
            walkS     = v[pWalk];
            tide      = v[pTide] / 100.0;
            ebb       = v[pEbb] / 100.0;
            milling   = v[pMilling] / 100.0;
            weight    = v[pWeight];
            staggerMode = std::max (0, std::min (5, (int) std::lround (v[pStaggerMode])));
            staggerS  = v[pStaggerTime] / 1000.0;
            syncOn    = v[pSync] > 0.5f;
            division  = std::max (0, std::min (4, (int) std::lround (v[pDivision])));
            mailAmt   = v[pMail] / 100.0;
            plateAmt  = v[pPlate] / 100.0;
            ground    = std::max (0, std::min (5, (int) std::lround (v[pGround])));
            bounce    = v[pBounce] / 100.0;
            air       = v[pAir] / 100.0;
            wind      = v[pWind] / 100.0;
            revAmt    = v[pReverb] / 100.0;
            cliffs    = v[pCliffs] / 100.0;
            cliffM    = v[pCliffDist];
            levelLin  = sk::dbToLin (v[pLevel]);
            dryAmt    = v[pDry] / 100.0;
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));
            reverb.set (1.5, v[pDecay], 7000.0 - 4000.0 * air, 1.0);

            const double xo = v[pCrossover] > 0.5f ? 120.0 : 80.0;
            if (xo != xover) { xover = xo; lfeA.lowpass (sr, xover, 0.7071); lfeB.lowpass (sr, xover, 0.7071); }

            rebuild();
            dirty = false;
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            const double in = 0.5 * (inL + inR);
            inRing.push (in);
            lfeRing.push (lfeB.process (lfeA.process (in)));

            // transients of the input, for the gear (read later at each copy's own delay)
            const double fe = fastEnv.process (in), se = slowEnv.process (in);
            double onv = 0.0;
            if (refr > 0) --refr;
            else if (fe > 0.003 && fe > 1.8 * se + 0.001)
            {
                onsetHold = 3; onsetAmp = std::min (1.5, fe); refr = (int) (0.07 * sr); excite = 1.0;
            }
            if (onsetHold > 0) { onv = onsetAmp; --onsetHold; }
            onRing.push (onv);

            if (++ctl >= kCtl) { ctl = 0; control(); }

            spatial.begin (bus);
            spatial.begin (dBus);
            spatial.begin (cBus);
            const int nv = bus.n;
            const bool bin = spatial.binaural();
            const double shiftT = std::abs (weight) > 0.05 ? 1.0 : 0.0;
            shiftMix += (shiftT - shiftMix) * 0.0006;
            if (shiftT == 0.0 && shiftMix < 1.0e-4) shiftMix = 0.0;
            const bool useDirect = shiftMix < 0.9999, useShift = shiftMix > 0.0;
            const double maxD = (double) inRing.size - 0.03 * sr - 8.0;
            double rev = 0.0, sumG = 0.0;

            for (int i = 0; i < NE; ++i)
            {
                auto& e = ents[(size_t) i];
                e.gain += (e.gTgt - e.gain) * 0.0015;
                sumG += e.gain;
                if (e.gain < 1.0e-4 && e.gTgt == 0.0) { e.gain = 0.0; continue; }

                e.mDelay += e.mStep;
                e.jPh += e.jInc;
                if (e.jPh >= 1.0) e.jPh -= 1.0;
                const double jit = e.jAmp * sk::sin01 (e.jPh);
                const double dA = sk::clampd (e.mDelay + e.offA + jit, 2.0, maxD);

                double x = 0.0;
                if (useDirect) x += inRing.read (dA) * (1.0 - shiftMix);
                if (useShift)  x += e.shA.process (inRing, dA) * shiftMix;
                if (e.xf)
                {
                    // a new time offset: crossfade to a second read head (no warble, no click)
                    const double dB = sk::clampd (e.mDelay + e.offB + jit, 2.0, maxD);
                    double xb = 0.0;
                    if (useDirect) xb += inRing.read (dB) * (1.0 - shiftMix);
                    if (useShift)  xb += e.shB.process (inRing, dB) * shiftMix;
                    const double t = e.xfT;
                    x = x * std::cos (t * sk::pi * 0.5) + xb * std::sin (t * sk::pi * 0.5);
                    e.xfT += xfStep;
                    if (e.xfT >= 1.0) { e.xf = false; e.offA = e.offB; e.shA = e.shB; }
                }

                // the reflection off the ground
                e.bG += (e.bGT - e.bG) * 0.002;
                if (e.bG > 1.0e-4 && useDirect)
                    x += inRing.read (std::min (dA + e.bDelta, maxD)) * e.bG * (1.0 - shiftMix);

                // gear: this copy's own hits ring its mail and plate
                if (mailAmt > 0.0 || plateAmt > 0.0)
                {
                    const double on = onRing.readInt ((int) dA);
                    if (e.gRef > 0) --e.gRef;
                    else if (on > 0.0)
                    {
                        e.mailEnv = on * mailAmt;
                        for (auto& m : e.mode) m.kick (on * plateAmt);
                        e.gRef = (int) (0.03 * sr);
                        e.plateLive = (int) (0.6 * sr);
                    }
                    if (e.mailEnv > 1.0e-5)
                    {
                        const double tick = e.rng.uni() < 0.22 ? e.rng.bip() : 0.0;
                        x += e.mailBp.process (tick) * e.mailEnv * 15.0;
                        e.mailEnv *= e.mailDecay;
                    }
                    if (e.plateLive > 0)
                    {
                        --e.plateLive;
                        x += (e.mode[0].tick() + 0.6 * e.mode[1].tick() + 0.35 * e.mode[2].tick()) * 1.8;
                    }
                }

                x = e.tone.process (x);
                x = e.g2.process (e.g1.process (x));
                x = e.lpB.process (e.lpA.process (x));

                e.lvl += (e.lvlT - e.lvl) * 0.003;
                const double v = x * e.lvl * e.gain;
                e.env.process (v);

                sk::approach (e.cur, e.tgt, 0.003, nv);
                sk::approach (e.dCur, e.dTgt, 0.003, nv);
                bus.add (v, e.cur);
                dBus.add (v, e.dCur);
                if (bin)
                {
                    e.binG += (e.binGT - e.binG) * 0.003;
                    if (e.binG > 1.0e-4) e.obj.process (v, e.binG, bus.earL, bus.earR);
                }
                if (cliffMix > 1.0e-4)
                {
                    sk::approach (e.cCur, e.cTgt, 0.003, nv);
                    cBus.add (v, e.cCur);
                }
                rev += v * e.send;
            }

            const double norm = levelLin / std::pow (std::max (sumG, 1.0), 0.45);
            bus.scaleAll (norm);
            rev *= norm;

            // Spread above 100%: each speaker gets its own velvet-noise decorrelation
            for (int c = 0; c < nv; ++c)
            {
                auto& r = vRing[(size_t) c];
                r.push (dBus.v[c] * norm);
                double y = 0.0;
                for (int k = 0; k < kTaps; ++k) y += r.readInt (vTapD[(size_t) c][(size_t) k]) * vTapG[(size_t) c][(size_t) k];
                bus.v[c] += y;
            }

            // Cliffs: each copy's echo, from the opposite side
            cliffMix += (cliffs - cliffMix) * 0.0005;
            if (cliffMix > 1.0e-4)
            {
                cliffD += (cliffDT - cliffD) * 0.00005;
                const double fb = 0.18 + 0.25 * cliffs;
                for (int c = 0; c < nv; ++c)
                {
                    auto& r = cRing[(size_t) c];
                    const double y = cLp[(size_t) c].process (r.read (std::min (cliffD, (double) r.size - 4.0)));
                    r.push (cBus.v[c] * norm + y * fb);
                    bus.v[c] += y * cliffMix * 0.9;
                }
            }

            double rl = 0.0, rr = 0.0, lines[8];
            const double rin = rev * revAmt;
            reverb.processMulti (rin - revHp.process (rin), lines, rl, rr);
            spatial.reverb (bus, lines, rl, rr);

            bus.dryL = inL * dryAmt;
            bus.dryR = inR * dryAmt;
            spatial.render (bus, out);

            const bool surround = spatial.outputs() > 2;
            if (surround)
            {
                lfeDelay += lfeStep;
                out[3] = lfeRing.read (sk::clampd (lfeDelay, 0.0, (double) lfeRing.size - 4.0)) * lfeSend * levelLin;
            }

            // fold-down check (and listening to it). Measured above 300 Hz: the
            // low end of close copies always adds up, the combing is above it.
            double h[sk::MaxOut];
            for (int c = 0; c < sk::MaxOut; ++c) h[c] = foldHp[(size_t) c].process (out[c]);
            double pf, pr;
            if (surround)
            {
                const double lo = out[0] + 0.7071 * (out[2] + out[4] + out[6]);
                const double ro = out[1] + 0.7071 * (out[2] + out[5] + out[7]);
                const double hlo = h[0] + 0.7071 * (h[2] + h[4] + h[6]);
                const double hro = h[1] + 0.7071 * (h[2] + h[5] + h[7]);
                pf = hlo * hlo + hro * hro;
                pr = h[0] * h[0] + h[1] * h[1] + h[2] * h[2]
                   + 0.5 * (h[4] * h[4] + h[5] * h[5] + h[6] * h[6] + h[7] * h[7]);
                if (foldListen)
                {
                    out[0] = lo * 0.6; out[1] = ro * 0.6;
                    for (int c = 2; c < sk::MaxOut; ++c) out[c] = 0.0;
                }
            }
            else
            {
                const double m = out[0] + out[1], hm = h[0] + h[1];
                pf = 0.5 * hm * hm;
                pr = 0.5 * (h[0] * h[0] + h[1] * h[1]);
                if (foldListen) out[0] = out[1] = 0.5 * m;
            }
            foldP += (pf - foldP) * foldK;
            foldR += (pr - foldR) * foldK;

            limiter.process (out, spatial.outputs());
        }

        void fillView (View& vw) const
        {
            for (int i = 0; i < NE; ++i)
            {
                const auto& e = ents[(size_t) i];
                auto& o = vw.e[(size_t) i];
                o.x = (float) e.x; o.y = (float) e.y;
                o.gain = (float) e.gain;
                o.act = (float) std::min (1.0, e.env.v / std::max (refPeak * 0.6, 1.0e-4));
                o.banner = e.banner;
            }
            for (int b = 0; b < NBan; ++b) { vw.bannerAz[b] = (float) bRelAz[b]; vw.bannerDist[b] = (float) bRelD[b]; }
            vw.lx = (float) lx; vw.ly = (float) ly; vw.heading = (float) lh; vw.tide = (float) tideNow;
            vw.dist = (float) distEff;
            vw.depth = (float) depthNow;
            vw.charge = (float) chargeNow;
            vw.spread = (float) spread;
            vw.wind = (float) wind;
            vw.cliffs = (float) cliffs;
            vw.onset = (float) excite;
            vw.foldValid = foldR > 1.0e-9;
            vw.foldDb = vw.foldValid ? (float) (10.0 * std::log10 (std::max (foldP, 1.0e-12) / foldR)) : 0.0f;
            vw.foldListen = foldListen;
            vw.banners = nBanners;
            vw.formation = formation;
            vw.ranks = nActive;
            vw.mode = (int) spatial.mode();
        }

    private:
        static constexpr int kCtl = 32;
        static constexpr int kTaps = 18;

        // a decaying sine (a plate mode): impulse in, amplitude-1 ring out
        struct Mode
        {
            double c1 = 0, c2 = 0, sw = 0, y1 = 0, y2 = 0, x = 0;
            void set (double sr, double hz, double decayS)
            {
                hz = sk::clampd (hz, 40.0, sr * 0.45);
                const double r = std::exp (-6.9078 / (std::max (decayS, 0.001) * sr));
                const double w = sk::twoPi * hz / sr;
                c1 = 2.0 * r * std::cos (w); c2 = -r * r; sw = std::sin (w);
            }
            void kick (double a) { x += a; }
            void reset() { y1 = y2 = x = 0.0; }
            inline double tick()
            {
                const double y = c1 * y1 + c2 * y2 + x * sw;
                x = 0.0; y2 = y1; y1 = y;
                return y;
            }
        };

        struct Entity
        {
            // traits
            double rJx = 0, rJy = 0, rTime = 0, rStag = 0, rTone = 0, rLvl = 0, rJit = 1, jInc = 0, jPh = 0;
            double rPlate = 0, rMail = 0, rSkA = 0, rSkR = 0;
            // place
            double x = 0, y = 10, tx = 0, ty = 10, az = 0, r = 10;
            double keyFb = 0, keyLr = 0, keyRip = 0;
            double skA = 0, skR = 0.5, skTimer = 0;
            double gW1 = 0.4, gW2 = 0.5, gPh1 = 0, gPh2 = 0;   // its own slow walk about its patch
            int banner = 0;
            bool fresh = true;
            // timing
            double mDelay = 0, mStep = 0, offA = 0, offB = 0, offT = 0, xfT = 0, jAmp = 0;
            bool xf = false;
            sk::Shifter shA, shB;
            // sound
            double gain = 0, gTgt = 0, lvl = 0, lvlT = 0, send = 0.2, bG = 0, bGT = 0, bDelta = 0;
            sk::Biquad tone, g1, g2, mailBp;
            sk::Lp1 lpA, lpB;
            sk::Env env;
            double mailEnv = 0, mailDecay = 0.999, gust = 0, gustT = 0, gustTimer = 0;
            int gRef = 0, plateLive = 0;
            std::array<Mode, 3> mode {};
            // where it goes
            sk::Pan cur {}, tgt {}, dCur {}, dTgt {}, cCur {}, cTgt {};
            double binG = 0, binGT = 0;
            sk::BinObj obj;
            sk::Rng rng;
        };

        void resetEntity (Entity& e)
        {
            e.tone.reset(); e.g1.reset(); e.g2.reset(); e.mailBp.reset();
            e.lpA.s = e.lpB.s = 0.0;
            e.env.v = 0.0;
            for (auto& m : e.mode) m.reset();
            e.obj.reset();
            e.gain = e.lvl = e.mailEnv = e.bG = e.binG = 0.0;
            e.gRef = e.plateLive = 0;
            e.xf = false; e.xfT = 0.0;
            e.shA.phi = e.shB.phi = 0.0;
            e.cur = e.tgt = e.dCur = e.dTgt = e.cCur = e.cTgt = sk::Pan {};
            e.fresh = true;
        }

        // Everything that only changes with the parameters (filters, tunings).
        void rebuild()
        {
            static constexpr double refl[6] = { 0.85, 0.45, 0.25, 0.6, 0.2, 0.08 };
            groundRefl = refl[ground];
            const double wRatio = std::pow (2.0, weight / 24.0);
            for (auto& e : ents)
            {
                e.tone.highShelf (sr, 2500.0, chaos * 6.0 * e.rTone);
                switch (ground)
                {
                    case 0:  e.g1.highShelf (sr, 3500.0, 2.5);   e.g2.peaking (sr, 2200.0, 1.0, 1.5); break;   // stone
                    case 1:  e.g1.lowShelf (sr, 220.0, 1.5);     e.g2.highShelf (sr, 5000.0, -3.0);   break;   // earth
                    case 2:  e.g1.highShelf (sr, 2800.0, -5.0);  e.g2.peaking (sr, 7000.0, 1.5, 2.0); break;   // grass
                    case 3:  e.g1.peaking (sr, 260.0, 1.2, 4.5); e.g2.peaking (sr, 950.0, 2.0, 2.0);  break;   // wood
                    case 4:  e.g1.lowpass (sr, 2600.0, 0.7);     e.g2.peaking (sr, 380.0, 1.0, 4.0);  break;   // mud
                    default: e.g1.highShelf (sr, 2200.0, -9.0);  e.g2.highpass (sr, 110.0, 0.7);      break;   // snow
                }
                const double f0 = (520.0 + 1700.0 * e.rPlate) * wRatio;
                e.mode[0].set (sr, f0, 0.38);
                e.mode[1].set (sr, f0 * (2.32 + 0.3 * e.rMail), 0.22);
                e.mode[2].set (sr, f0 * (4.07 + 0.5 * e.rTone * e.rTone), 0.12);
                e.mailBp.bandpass (sr, 5200.0 + 3600.0 * e.rMail, 1.8);
                e.mailDecay = std::exp (-1.0 / ((0.06 + 0.05 * e.rMail) * sr));
                e.shA.setCents (weight * 100.0);
                e.shB.setCents (weight * 100.0);
                e.jAmp = chaos * e.rJit * 0.004 * sr;
            }
            xfStep = 1.0 / (0.03 * sr);
        }

        // The steps of one stagger division, in seconds.
        double divisionSeconds() const
        {
            static constexpr double beats[5] = { 0.125, 0.25, 0.5, 1.0, 2.0 };
            return beats[division] * 60.0 / std::max (20.0, bpmNow);
        }

        // Where copy k of m stands for its banner, in the banner's own frame
        // (+y towards the banner, metres), plus its order keys for Stagger.
        void layout (Entity& e, int k, int m, double D, double P, double dt)
        {
            const double F = frontage;
            double lx = 0.0, ly = D, a = 0.0, rr = D;
            bool polar = true;
            double fb = 0.0, lr = 0.5;
            m = std::max (m, k + 1);
            switch (formation)
            {
                case 0:   // Phalanx: ranks of a line across the front
                {
                    const int R0 = std::max (1, std::min ({ 1 + (int) std::floor (P / 6.0), 6, m }));
                    const int perRow = (m + R0 - 1) / R0;
                    const int R = (m + perRow - 1) / perRow;
                    const int row = k / perRow, col = k % perRow;
                    const int inRow = row == R - 1 ? m - perRow * (R - 1) : perRow;
                    const double u = inRow > 1 ? (col + 0.5) / inRow - 0.5 : 0.0;
                    a = u * F; rr = D + (R > 1 ? row * P / (R - 1) : 0.0);
                    fb = R > 1 ? (double) row / (R - 1) : 0.0; lr = u + 0.5;
                    break;
                }
                case 1:   // Wedge: the tip nearest, widening behind
                {
                    const int j = (int) std::floor ((std::sqrt (8.0 * k + 1.0) - 1.0) * 0.5);
                    const int idx = k - j * (j + 1) / 2;
                    const int J = (int) std::floor ((std::sqrt (8.0 * (m - 1) + 1.0) - 1.0) * 0.5) + 1;
                    const double u = j > 0 ? (double) idx / j - 0.5 : 0.0;
                    const double span = J > 1 ? (double) j / (J - 1) : 0.0;
                    a = u * F * span; rr = D + (J > 1 ? j * P / (J - 1) : 0.0);
                    fb = span; lr = u * span + 0.5;
                    break;
                }
                case 2:   // Flank: two wings to the sides
                {
                    const double side = (k % 2) ? 1.0 : -1.0;
                    const int kk = k / 2, mm = (m + 1) / 2;
                    const double u = mm > 1 ? (double) kk / (mm - 1) - 0.5 : 0.0;
                    a = side * 0.35 * sk::pi + u * F * 0.5;
                    rr = D + sk::frac (kk * 0.6180339887) * P;
                    fb = sk::frac (kk * 0.6180339887); lr = side < 0 ? 0.25 + 0.25 * u : 0.75 + 0.25 * u;
                    break;
                }
                case 3:   // Encircle: an arc behind and to the sides
                {
                    const double span = sk::clampd (F * 1.6 + sk::pi / 3.0, sk::pi / 3.0, 1.6 * sk::pi);
                    const double u = m > 1 ? (double) k / (m - 1) - 0.5 : 0.0;
                    a = sk::pi + u * span;
                    rr = D + sk::frac (k * 0.6180339887) * P;
                    fb = sk::frac (k * 0.6180339887); lr = 0.5 - u;
                    break;
                }
                case 4:   // Ring: evenly around you
                {
                    a = sk::twoPi * k / m;
                    rr = D + ((k % 2) ? P * 0.5 : 0.0);
                    fb = (k % 2) ? 1.0 : 0.0; lr = 0.5 + 0.5 * std::sin (a);
                    break;
                }
                case 5:   // Column: a marching file passing across in front of you
                {
                    polar = false;
                    const double s = 1.2 + P * 0.12;
                    const double half = std::max (25.0, 1.5 * D);
                    const double total = m * s + 2.0 * half;
                    const double t = sk::frac ((colPos - k * s) / total) * total;
                    const double nx = t - total * 0.5;
                    if (std::abs (nx - e.tx) > total * 0.5 && ! e.fresh) e.fresh = true;   // wrapped round: jump while silent
                    lx = nx; ly = D + ((k % 2) ? 0.8 : 0.0);
                    e.tx = nx;
                    edge = sk::clampd ((total * 0.5 - std::abs (nx)) / 10.0, 0.0, 1.0);
                    fb = (double) k / std::max (1, m - 1); lr = fb;
                    break;
                }
                case 6:   // Skirmish: loose, each roaming its own patch
                {
                    e.skTimer -= dt * (0.15 + 0.9 * pace);
                    if (e.skTimer <= 0.0)
                    {
                        e.skTimer = 0.6 + 1.8 * e.rng.uni();
                        e.skA = sk::clampd (e.rSkA * 0.5 + 0.35 * e.rng.bip(), -0.5, 0.5);
                        e.skR = sk::clampd (e.rSkR + 0.4 * e.rng.bip(), 0.0, 1.0);
                    }
                    a = e.skA * F; rr = D + e.skR * P;
                    fb = e.rSkR; lr = e.rSkA * 0.5 + 0.5;
                    break;
                }
                default:  // Testudo: a tight block
                {
                    polar = false;
                    const int side = std::max (1, (int) std::ceil (std::sqrt ((double) m)));
                    const int col = k % side, row = k / side;
                    const double sp = 0.9 + P * 0.02;
                    lx = (col - (side - 1) * 0.5) * sp; ly = D + row * sp;
                    fb = side > 1 ? (double) row / (side - 1) : 0.0; lr = side > 1 ? (double) col / (side - 1) : 0.5;
                    break;
                }
            }
            if (polar) { lx = rr * std::sin (a); ly = rr * std::cos (a); }
            e.keyFb = sk::clampd (fb, 0.0, 1.0);
            e.keyLr = sk::clampd (lr, 0.0, 1.0);
            e.keyRip = sk::frac (std::atan2 (lx, ly) / sk::twoPi + bearing[e.banner] / sk::twoPi + 1.0);
            locX = lx; locY = ly;
        }

        // Control rate: positions, distances, timing, pans.
        void control()
        {
            const double dt = kCtl / sr;
            excite *= 0.9;

            const double kG = glideS > 0.01 ? 1.0 - std::exp (-dt / (glideS / 3.0)) : 1.0;
            if (snapAll) { distNow = distT; depthNow = depthT; }
            distNow  += (distT - distNow) * kG;
            depthNow += (depthT - depthNow) * kG;

            chargeNow = sk::clampd (chargeNow + (chargeOn ? 1.0 : -1.0) * dt / chargeS, 0.0, 1.0);
            const double ease = chargeNow * chargeNow * (3.0 - 2.0 * chargeNow);
            distEff = distNow + (haltM - distNow) * ease;

            // the tide: the whole legion is pushed toward you or pulled away, and surges and falls back by itself
            tideNow = sk::clampd (tide + ebb * 1.6 * (ebbDrift.process (gRng, kCtl) - 0.5), -1.0, 1.0);
            distEff *= sk::clampd (1.0 - 0.6 * tideNow, 0.3, 1.8);

            // you, on your route through the legion (it stays where it is)
            {
                double u = journeyP;
                if (walkS > 0.5) { walkT += dt; u = 0.5 - 0.5 * std::cos (sk::pi * walkT / walkS); }   // there and back, easing at the ends
                double tx = 0.0, ty = 0.0, hT = 0.0;
                if (route == 0) ty = reach * u;
                else
                {
                    const double side = route == 1 ? -1.0 : 1.0, a = u * sk::pi * 0.5;
                    tx = side * 0.7 * reach * (1.0 - std::cos (a));
                    ty = reach * std::sin (a);
                    double cx = 0.0, cy = 0.0;
                    for (int b = 0; b < nBanners; ++b) { cx += distEff * std::sin (bearing[b] + orbit); cy += distEff * std::cos (bearing[b] + orbit); }
                    cx /= nBanners; cy /= nBanners;
                    hT = std::hypot (cx - tx, cy - ty) > 4.0 ? std::atan2 (cx - tx, cy - ty) : lh;   // look at the legion
                }
                const double dh = sk::wrapPi (hT - lh);
                lx += (tx - lx) * 0.25; ly += (ty - ly) * 0.25;
                lh += dh * 0.05;
            }

            orbit = sk::wrapPi (orbit + wheel * dt);
            colPos += pace * 3.5 * dt;
            if (colPos > 1.0e6) colPos -= 1.0e6;
            cliffDT = sk::clampd (2.0 * cliffM / 343.0 * sr, 1.0, (double) cRing[0].size - 8.0);
            if (cliffD < 0.0) cliffD = cliffDT;

            const double kMove = snapAll ? 1.0 : 1.0 - std::exp (-dt / 0.45);
            const double step = 1.0 / kCtl;
            const double sync = divisionSeconds();
            double minDelay = 1.0e9, peak = 0.0;
            const int nv = spatial.channels();
            const bool bin = spatial.binaural();

            for (int b = 0; b < NBan; ++b)   // where each banner is, seen from where you are
            {
                const double th = bearing[b] + orbit, dx = distEff * std::sin (th) - lx, dy = distEff * std::cos (th) - ly;
                const double rx = dx * std::cos (lh) - dy * std::sin (lh), ry = dx * std::sin (lh) + dy * std::cos (lh);
                bRelAz[b] = std::atan2 (rx, ry); bRelD[b] = std::hypot (rx, ry);
            }
            const double gaitAmp = milling * (0.8 + 0.5 * std::sqrt (std::max (1.0, distEff)));

            const double s1 = std::min (spread, 1.0), s2 = sk::clampd (spread - 1.0, 0.0, 1.0);
            const double pointAmt = std::cos (s2 * sk::pi * 0.5), diffAmt = std::sin (s2 * sk::pi * 0.5);
            const double spill = s1 * 0.9;

            for (int i = 0; i < NE; ++i)
            {
                auto& e = ents[(size_t) i];
                const bool active = i < nActive;
                e.banner = i % nBanners;
                const int k = i / nBanners;
                const int m = std::max (1, (nActive - e.banner + nBanners - 1) / nBanners);
                edge = 1.0;
                layout (e, k, m, distEff, depthNow, dt);

                // into the listener's frame (+x right, +y front), plus chaos
                const double th = bearing[e.banner] + orbit;
                double X = locX * std::cos (th) + locY * std::sin (th);
                double Y = -locX * std::sin (th) + locY * std::cos (th);
                X += chaos * e.rJx * (1.2 + 0.04 * distEff);
                Y += chaos * e.rJy * (0.8 + 0.08 * depthNow);

                // Milling: each copy walks its own slow meander about its place
                if (gaitAmp > 0.0)
                {
                    e.gPh1 += e.gW1 * dt; e.gPh2 += e.gW2 * dt;
                    X += gaitAmp * std::sin (e.gPh1);
                    Y += gaitAmp * 0.8 * std::sin (e.gPh2);
                }

                // Journey: where it is from where YOU are, facing the way you face
                {
                    const double dx = X - lx, dy = Y - ly;
                    X = dx * std::cos (lh) - dy * std::sin (lh);
                    Y = dx * std::sin (lh) + dy * std::cos (lh);
                }

                const bool snap = e.fresh || snapAll || e.gain < 1.0e-4;
                if (snap) { e.x = X; e.y = Y; }
                else { e.x += (X - e.x) * kMove; e.y += (Y - e.y) * kMove; }
                e.r = sk::clampd (std::hypot (e.x, e.y), 0.3, 400.0);
                e.az = std::atan2 (e.x, e.y);
                const double rear = bin ? 0.0 : std::max (0.0, -std::cos (e.az));   // behind you: duller and a little quieter (the head and ears shade it)

                // time: flight plus offsets (Chaos and Stagger)
                const double flight = e.r / 343.0 * sr;
                if (snap) e.mDelay = flight;
                e.mStep = sk::clampd ((flight - e.mDelay) * step, -0.12, 0.12);

                double f = 0.0;
                switch (staggerMode)
                {
                    case 0:  f = e.rStag; break;
                    case 1:  f = e.keyFb; break;
                    case 2:  f = 1.0 - e.keyFb; break;
                    case 3:  f = e.keyLr; break;
                    case 4:  f = e.keyRip; break;
                    default: f = (i % 2) ? 1.0 : 0.0; break;
                }
                double stagS;
                if (syncOn)
                {
                    const int steps = 1 + (int) std::lround (stagger * 7.0);
                    stagS = std::min (3.0, std::min (steps - 1, (int) std::floor (f * steps)) * sync);
                }
                else stagS = stagger * staggerS * f;
                const double off = (stagS + chaos * e.rTime * 0.035) * sr;
                if (snap) { e.offA = e.offB = off; e.xf = false; }
                else if (! e.xf && std::abs (off - e.offA) > 0.002 * sr)
                {
                    e.offB = off; e.shB = e.shA; e.xf = true; e.xfT = 0.0;
                }
                if (active) minDelay = std::min (minDelay, e.mDelay + e.offA);

                // level: 1/r (held flat inside 1 m), chaos, wind, the column's ends
                e.gustTimer -= dt;
                if (e.gustTimer <= 0.0) { e.gustTimer = 0.5 + 2.0 * e.rng.uni(); e.gustT = e.rng.bip(); }
                e.gust += (e.gustT - e.gust) * (dt / 0.6);
                const double farW = sk::clampd (e.r / 30.0, 0.2, 1.0) * wind;
                const double dg = 8.0 / std::max (e.r, 1.0);
                e.lvlT = dg * sk::dbToLin (chaos * 4.0 * e.rLvl) * (1.0 + 0.45 * farW * e.gust) * edge * (1.0 - 0.15 * rear);
                e.gTgt = active ? 1.0 : 0.0;
                if (snap) e.lvl = e.lvlT;

                const double cut = sk::clampd (sk::airCutoff (e.r, air * 2.0) * std::pow (2.0, 0.9 * farW * e.gust) * (1.0 - 0.4 * rear), 300.0, 20000.0);
                e.lpA.c = e.lpB.c = sk::lpCoef (cut, sr);
                e.send = 0.12 + 0.55 * sk::clampd (e.r / 80.0, 0.0, 1.0);

                // the ground reflection (path difference between source 0.6 m and ears 1.7 m up)
                const double hs = 0.6, hl = 1.7;
                e.bDelta = (std::sqrt (e.r * e.r + (hs + hl) * (hs + hl)) - std::sqrt (e.r * e.r + (hl - hs) * (hl - hs))) / 343.0 * sr;
                e.bGT = bounce * groundRefl * 0.8;

                // where it goes
                makePoint (e.tgt, e.az, spill, s1, pointAmt * (bin ? std::sqrt (0.5 * s1) : 1.0), bin);
                e.binGT = bin ? pointAmt * std::sqrt (1.0 - 0.5 * s1) : 0.0;
                if (bin) e.obj.set (e.az, 0.0, e.r);
                makeDiffuse (e.dTgt, e.az, s2, diffAmt, nv);
                if (cliffs > 0.0) makePoint (e.cTgt, e.az + sk::pi, 0.0, 0.0, 1.0, false);
                if (snap || snapPans) { e.cur = e.tgt; e.dCur = e.dTgt; e.cCur = e.cTgt; e.binG = e.binGT; }
                if (active) e.fresh = false;

                peak = std::max (peak, e.env.v);
            }
            refPeak = std::max (refPeak * 0.995, peak);

            if (minDelay < 1.0e8)
            {
                if (snapAll) lfeDelay = minDelay;
                lfeStep = sk::clampd ((minDelay - lfeDelay) * step, -0.12, 0.12);
            }
            snapAll = false;
            snapPans = false;
        }

        // A point at az, spilling into the speakers either side as Spread
        // goes to 100% (power kept like the kit's centred stereo source: 2).
        void makePoint (sk::Pan& p, double az, double w, double s1, double amount, bool bin) const
        {
            sk::Pan a, b, c;
            const double sp = std::sin (az) * width;
            spatial.placePan (a, az, 0.0, sp);
            for (int i = 0; i < sk::MaxV; ++i) p.g[i] = a.g[i];
            if (s1 > 0.001 && w > 0.001)
            {
                spatial.placePan (b, az - w, 0.0, std::sin (az - w) * width);
                spatial.placePan (c, az + w, 0.0, std::sin (az + w) * width);
                if (bin) for (int i = 0; i < sk::MaxV; ++i) p.g[i] = b.g[i] + c.g[i];   // binaural: the object is the centre
                else for (int i = 0; i < sk::MaxV; ++i) p.g[i] += 0.7 * s1 * (b.g[i] + c.g[i]);
            }
            double pw = 0.0;
            for (int i = 0; i < sk::MaxV; ++i) pw += p.g[i] * p.g[i];
            const double k = pw > 1.0e-12 ? std::sqrt (2.0 / pw) * amount : 0.0;
            for (int i = 0; i < sk::MaxV; ++i) p.g[i] *= k;
        }

        // The decorrelated send: around az at first, every speaker evenly at 200%.
        void makeDiffuse (sk::Pan& p, double az, double s2, double amount, int nv) const
        {
            for (int i = 0; i < sk::MaxV; ++i) p.g[i] = 0.0;
            if (amount < 1.0e-6) return;
            double pw = 0.0;
            for (int i = 0; i < nv; ++i)
            {
                const double c = std::max (0.0, std::cos (spatial.azimuth (i) - az));
                p.g[i] = (1.0 - s2) * c * c + s2;
                pw += p.g[i] * p.g[i];
            }
            const double k = pw > 1.0e-12 ? std::sqrt (2.0 / pw) * amount : 0.0;
            for (int i = 0; i < nv; ++i) p.g[i] *= k;
        }

        //======================================================================
        double sr = 48000.0;
        unsigned int seed = 1u;
        bool traitsMade = false, dirty = true, snapAll = true, snapPans = true;
        std::array<float, kNumParams> last {};

        // parameters
        int nActive = 12, formation = 0, nBanners = 1, staggerMode = 0, division = 1, ground = 1;
        double chaos = 0.35, spread = 0.4, stagger = 0.0, distT = 15.0, depthT = 10.0, frontage = 1.2, glideS = 1.0, width = 1.0;
        double bearing[NBan] { 0.0, -sk::pi * 0.5, sk::pi * 0.5 };
        double wheel = 0.0, chargeS = 6.0, haltM = 3.0, pace = 0.4, weight = 0.0, staggerS = 0.25;
        bool chargeOn = false, syncOn = false;
        double mailAmt = 0.0, plateAmt = 0.0, bounce = 0.5, groundRefl = 0.45, air = 0.5, wind = 0.0;
        double revAmt = 0.15, cliffs = 0.0, cliffM = 120.0, levelLin = 1.0, dryAmt = 0.0, lfeSend = 0.0, xover = 0.0;
        double bpmNow = 120.0;
        double journeyP = 0.0, reach = 40.0, walkS = 0.0, tide = 0.0, ebb = 0.25, milling = 0.3;
        int route = 0;

        // state
        int ctl = 0, refr = 0, onsetHold = 0;
        double onsetAmp = 0.0, excite = 0.0, orbit = 0.0, colPos = 0.0, chargeNow = 0.0, distNow = 15.0, depthNow = 10.0, distEff = 15.0;
        double refPeak = 0.0, foldP = 0.0, foldR = 0.0, foldK = 0.0, shiftMix = 0.0, xfStep = 0.001;
        double lfeDelay = 0.0, lfeStep = 0.0, cliffD = -1.0, cliffDT = 1000.0, cliffMix = 0.0;
        double edge = 1.0, locX = 0.0, locY = 0.0;
        double lx = 0.0, ly = 0.0, lh = 0.0, walkT = 0.0, tideNow = 0.0;
        double bRelAz[NBan] {}, bRelD[NBan] {};
        sk::Rng gRng;
        sk::Drift ebbDrift;
        bool foldListen = false;

        std::array<Entity, NE> ents {};
        sk::Ring inRing, onRing, lfeRing;
        std::array<sk::Ring, sk::MaxV> vRing {}, cRing {};
        std::array<std::array<int, kTaps>, sk::MaxV> vTapD {};
        std::array<std::array<double, kTaps>, sk::MaxV> vTapG {};
        std::array<sk::Lp1, sk::MaxV> cLp {};
        std::array<sk::Biquad, sk::MaxOut> foldHp {};
        sk::Biquad lfeA, lfeB;
        sk::Env fastEnv, slowEnv;
        sk::Lp1 revHp;
        sk::Fdn8 reverb;
        sk::Limiter limiter;
        sk::Spatial spatial;
        sk::Bus bus, dBus, cBus;
    };
}
