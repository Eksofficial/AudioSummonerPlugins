#pragma once

// Bramble DSP: bush foley made of thousands of tiny leaf contacts.
//
//   Leaves  - every contact is a very short excitation through its own little
//             resonance (pitch and brightness of that leaf), scattered in time
//             at a rate set by how agitated the bush is. Loudness is heavy
//             tailed: many faint touches, a few clear ones. Dry leaves crackle
//             (a few micro-clicks), grass blades swish (a short gliding band),
//             pine needles tick, reed stems knock. A thin swish of the
//             densest touches sits underneath, kept low.
//   Wood    - Creak: stick-slip pulses through a woody modal bank whose modes
//             stretch up as the branch is bent. Snap: a sharp crack and torn
//             fibres through twig resonances; big breaks splinter longer, lower,
//             with a thump and a leaf shower.
//   Wind    - (Sway) gusts drive a sprung bush; the leaves answer the gusts
//             and the sway's speed, creaks come at the ends of big bends.
//   Brush   - a character pushes through: entry, strides, exit, leaves
//             springing back. Input Hits make every hit a step into the bush.
//   Impact  - a small rustle, a thrown object falling through the branches to
//             the ground, or a body falling in.
//   Your recording (memory slot 0): its grains replace leaf contacts.
//
// Everything random comes from the Seed parameter, so a seed and a set of
// settings always give the same sound (export variation N uses seed + N - 1).

#include "SkDsp.h"
#include "SkSpatial.h"
#include "BrambleParams.h"
#include <array>

namespace brm
{
    class Dsp
    {
    public:
        static constexpr int NL = 8;   // pan lanes

        struct View
        {
            float sway = 0, gust = 0, agitation = 0, swayVel = 0;
            float passU = -1, passPan = 0, passDir = 1, impactAge = 99, impactPan = 0, impactLen = 1;
            int mode = 0, bush = 0, impact = 1, snaps = 0, bigSnaps = 0, puffs = 0, triggers = 0, steps = 0;
            float lastSnapPan = 0, creak = 0, level = 0;
            bool recording = false;
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            cap = (int) (12.5 * sr);
            mAudio.assign ((size_t) cap, 0.0f);
            mMeta.assign (3, 0.0f);
            reverb.prepare (sr, 1.3, 4242u);
            reverb.setDiffusion (0.6);
            limiter.prepare (sr);
            spatial.prepare (sr);
            fastEnv.set (sr, 0.0006, 0.02);
            breeze.set (sr, 2.5);
            turb.set (sr, 0.18);
            slowEnv.set (sr, 0.02, 0.25);
            reset();
        }

        void reset()
        {
            reverb.reset(); limiter.reset();
            for (auto& c : con) c.on = false;
            for (auto& s : snaps) s.on = false;
            for (auto& c : creaks) c.on = false;
            for (auto& t : thuds) t.on = false;
            for (auto& l : lp) l.s = 0.0;
            for (auto& l : lp2) l.s = 0.0;
            swishA.reset(); swishB.reset(); airA.reset(); airB.reset(); whistle.reset(); hpL.reset(); hpR.reset();
            x = 0; v = 0; gust = 0; gustT = 0; nextGust = 0; ctl = 0; agS = 0;
            pass.on = false; impactT = -1; holdoff = 0; lastGo = false; lastX = 0; lastV = 0;
            for (auto& s : steps) s.on = false;
            dirty = true;
        }

        int getLatencySamples() const { return limiter.latency(); }

        void setOutput (sk::OutMode m, double lfeAmt)
        {
            spatial.setLfe (lfeAmt);
            if (m != spatial.mode()) { spatial.setMode (m); panDirty = true; }
        }

        // The kit's own seed is not used: Bramble's randomness comes from the
        // Seed parameter, so it shows on screen and can be typed back in.
        void regenerate (unsigned int) { reseed(); }

        // (the kit sends commands before a block's new settings: the press is
        // taken at the next sample, after them, so it uses the current mode)
        void command (int c)
        {
            if (c == cmdGo) pendingGo = true;
        }

        // ---- memory: slot 0 is your leaf recording ----
        int memSlots() const { return 1; }
        int memSlotCap() const { return cap; }
        std::vector<float>& memAudio() { return mAudio; }
        std::vector<float>& memMeta() { return mMeta; }
        void setCaptureAllowed (bool) {}
        void memorySwapped()
        {
            if ((int) mAudio.size() < cap) mAudio.resize ((size_t) cap, 0.0f);
            if (mMeta.size() < 3) mMeta.resize (3, 0.0f);
            recLen = mMeta[0] >= 256.0f ? std::min (cap, (int) mMeta[0]) : 0;
            const double pk = mMeta[1] > 1.0e-4f ? (double) mMeta[1] : 1.0;
            recNorm = 0.8 / pk;
            // where the recording has something in it (5 ms blocks above a tenth of the loudest)
            nGood = 0;
            if (recLen > 0)
            {
                const int blk = std::max (16, (int) (0.005 * sr));
                const int nb = recLen / blk;
                double mx = 1.0e-9;
                for (int b = 0; b < nb; ++b) { double e = 0.0; for (int i = 0; i < blk; ++i) e += std::abs (mAudio[(size_t) (b * blk + i)]); mx = std::max (mx, e); }
                for (int b = 0; b < nb && nGood < (int) good.size(); ++b)
                {
                    double e = 0.0;
                    for (int i = 0; i < blk; ++i) e += std::abs (mAudio[(size_t) (b * blk + i)]);
                    if (e > mx * 0.1) good[(size_t) nGood++] = b * blk;
                }
            }
            for (auto& c : con) if (c.rec) c.on = false;
        }
        bool finished() const
        {
            if (pass.on || impactT >= 0.0) return false;
            for (auto& s : steps) if (s.on) return false;
            for (auto& c : con) if (c.on) return false;
            for (auto& s : snaps) if (s.on) return false;
            for (auto& c : creaks) if (c.on) return false;
            for (auto& t : thuds) if (t.on) return false;
            return agS < 1.0e-3 && (mode != modeSway || wind < 0.001);
        }

        //======================================================================
        void setParams (const float* p)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (p[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = p[i]; }
            const bool go = p[pGo] > 0.5f;
            if (go && ! lastGo) pendingGo = true;
            lastGo = go;
            if (! changed && ! dirty) return;

            const int newSeed = std::max (1, (int) std::lround (p[pSeed]));
            if (newSeed != seedParam) { seedParam = newSeed; reseed(); }

            bush   = std::max (0, std::min (5, (int) std::lround (p[pBush])));
            const int newMode = std::max (0, std::min (2, (int) std::lround (p[pMode])));
            if (newMode != mode) { pass.on = false; impactT = -1.0; for (auto& s : steps) s.on = false; }
            mode   = newMode;
            impact = std::max (0, std::min (2, (int) std::lround (p[pImpact])));
            const auto& K = kind();
            size    = sk::clampd (K.size + 0.5 * p[pLeafSize] / 100.0, 0.0, 1.0);
            dry     = sk::clampd (K.dry + 0.6 * p[pDryness] / 100.0, 0.0, 1.0);
            density = K.density * std::pow (3.0, p[pAmount] / 100.0);
            creakAmt = p[pCreak] / 100.0;
            snapAmt  = p[pSnap] / 100.0;
            wind     = mode == modeSway ? p[pWind] / 100.0 : 0.0;
            air      = p[pAir] / 100.0;
            speed    = p[pSpeed] / 100.0;
            force    = p[pForce] / 100.0;
            inputHits = p[pTrigger] > 0.5f;
            hitThr   = sk::dbToLin (-8.0 - 34.0 * p[pSensitivity] / 100.0);
            recMix   = p[pRecording] / 100.0;
            width    = p[pWidth] / 100.0;
            dist     = p[pDistance] / 100.0;
            dryAmt   = p[pDry] / 100.0;
            outGain  = sk::dbToLin (p[pOutput]);
            limiter.setCeiling (sk::dbToLin (p[pCeiling]));

            omega = sk::twoPi * K.swayHz * (0.8 + 0.4 * (1.0 - size));
            distGain = 1.0 / (1.0 + 1.6 * dist);
            for (auto& l : lp) l.c = sk::lpCoef (17000.0 * std::pow (0.22, dist), sr);
            for (auto& l : lp2) l.c = lp[0].c;
            reverb.set (0.5 + 0.8 * dist, 0.5 + 1.1 * dist, 7000.0 - 2500.0 * dist, 0.6);
            swishA.bandpass (sr, K.swishHz, 0.7); swishB = swishA;
            hpL.highpass (sr, 70.0); hpR = hpL;
            whistle.bandpass (sr, 2600.0, 9.0);
            panDirty = true;
            dirty = false;
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            // input hits (footsteps): each one is a step into the bush, or an impact
            if (inputHits && mode != modeSway)
            {
                const double xin = 0.5 * (inL + inR);
                const double f = fastEnv.process (xin), s = slowEnv.process (xin);
                if (holdoff > 0) --holdoff;
                else if (f > hitThr && f > s * 1.6)
                {
                    trigger (std::min (1.3, 0.55 + 0.45 * f / hitThr * 0.5));
                    holdoff = (int) (0.12 * sr);
                }
            }

            if (pendingGo) { pendingGo = false; trigger (1.0); }
            if (--ctl <= 0) { ctl = kCtl; control(); }

            double lane[NL] = {};
            double send = 0.0;

            // ---- leaf contacts ----
            for (auto& c : con)
            {
                if (! c.on) continue;
                if (c.delay > 0) { --c.delay; continue; }
                double y = 0.0;
                if (c.rec)
                {
                    const double u = (double) c.n / c.len;
                    const double w = std::min (1.0, c.n / (0.001 * sr)) * (u < 0.3 ? 1.0 : 0.5 + 0.5 * std::cos (sk::pi * (u - 0.3) / 0.7));
                    y = recSmp (c.pos) * w * c.amp * recNorm;
                    c.pos += c.inc;
                }
                else
                {
                    const double t = (double) c.n;
                    double e;
                    switch (c.type)
                    {
                        case cCrackle:
                            // a few micro-clicks
                            e = rng.chance (c.clickP) ? rng.range (0.3, 1.0) * (1.0 - 0.6 * c.n / c.len) : 0.0;
                            y = c.bp.process (e * rng.bip() * 2.2);
                            y = y - c.hp.process (y);
                            break;
                        case cBlade:
                        {
                            const double u = t / c.len;
                            if ((c.n & 15) == 0) c.bp.bandpass (sr, c.f0 + (c.f1 - c.f0) * u, c.q);
                            e = std::sin (sk::pi * u);
                            y = c.bp.process (rng.bip()) * e * e;
                            break;
                        }
                        default:
                        {
                            const double att = t < c.att ? t / c.att : 1.0;
                            c.env *= c.dec;
                            e = att * c.env;
                            const double ex = (c.type == cKnock ? (c.n < 3 ? 1.0 - c.n * 0.4 : 0.0) * 6.0 : rng.bip() * e);
                            y = c.bp.process (ex);
                            if (c.mix2 > 0.0) y += c.bp2.process (rng.bip() * e) * c.mix2;
                            break;
                        }
                    }
                    y = c.br.process (y) * c.amp;
                }
                lane[c.lane] += y * 0.55;
                if (++c.n >= c.len) c.on = false;
            }

            // ---- the densest touches: a thin swish (never the main sound) ----
            const double ag = agS;
            if (ag > 1.0e-4)
            {
                if ((++amCount & 63) == 0) { amA = rng.range (0.35, 1.0); amB = rng.range (0.35, 1.0); }
                amSA += (amA - amSA) * 0.002; amSB += (amB - amSB) * 0.002;
                const double lvl = kind().swish * std::pow (ag, 1.3) * std::sqrt (density / 1500.0) * 0.08;
                const double a = swishA.process (rng.bip()) * lvl * amSA;
                const double b = swishB.process (rng.bip()) * lvl * amSB;
                lane[1] += a; lane[2] += a * 0.6;
                lane[6] += b; lane[5] += b * 0.6;
            }

            // ---- wood: creaks ----
            double woodC = 0.0, woodL = 0.0, woodR = 0.0;
            for (auto& c : creaks)
            {
                if (! c.on) continue;
                if (c.delay > 0) { --c.delay; continue; }
                const double u = (double) c.n / c.len;
                const double env = std::pow (std::sin (sk::pi * u), 0.7);
                double ex = 0.0;
                if (--c.toPulse <= 0)
                {
                    const double rate = c.r0 + (c.r1 - c.r0) * u;
                    c.toPulse = std::max (8, (int) (sr / (rate * rng.range (0.75, 1.3))));
                    ex = env * rng.range (0.5, 1.0);
                    c.slip = 3;
                }
                if (c.slip > 0) { ex += rng.bip() * 0.35 * env; --c.slip; }
                if ((c.n & 63) == 0)
                    for (int m = 0; m < 4; ++m)
                        c.mode[(size_t) m].set (sr, c.f[m] * (1.0 + 0.07 * c.tension * u), c.decay * (1.0 - 0.15 * m), 1.0);
                double y = 0.0;
                for (int m = 0; m < 4; ++m) y += c.mode[(size_t) m].process (ex) * c.g[m];
                y = c.lpf.process (y) * c.amp;
                woodL += y * c.gl; woodR += y * c.gr; woodC += y;
                if (++c.n >= c.len) c.on = false;
            }

            // ---- wood: snaps ----
            for (auto& s : snaps)
            {
                if (! s.on) continue;
                if (s.n < 0) { ++s.n; continue; }
                double ex = 0.0;
                if (s.n < s.crackLen) ex += rng.bip() * (1.0 - (double) s.n / s.crackLen) * 2.5;
                if (s.n < s.tearLen && rng.chance (s.tearP))
                    ex += rng.bip() * (1.0 - (double) s.n / s.tearLen) * rng.range (0.3, 1.4);
                double y = 0.0;
                for (int m = 0; m < 4; ++m) y += s.mode[(size_t) m].process (ex) * s.g[m];
                y += s.hp.process (ex) * 0.35;
                y *= s.amp;
                woodL += y * s.gl; woodR += y * s.gr; woodC += y;
                if (++s.n >= s.len) s.on = false;
            }

            // ---- thuds (things landing on the ground) ----
            for (auto& t : thuds)
            {
                if (! t.on) continue;
                if (t.delay > 0) { --t.delay; continue; }
                const double u = (double) t.n / t.len;
                const double f = t.f1 + (t.f0 - t.f1) * std::exp (-u * 5.0);
                t.ph += f / sr;
                if (t.ph >= 1.0) t.ph -= 1.0;
                const double env = std::min (1.0, t.n / (0.002 * sr)) * std::exp (-u * 6.0);
                double y = sk::sin01 (t.ph) * env + t.nlp.process (rng.bip()) * env * 0.6;
                y *= t.amp;
                woodL += y * 0.7071; woodR += y * 0.7071; woodC += y;
                if (++t.n >= t.len) t.on = false;
            }

            // ---- the air moving through the bush (Sway) ----
            double airL = 0.0, airR = 0.0;
            if (wind > 0.0 && air > 0.0)
            {
                const double gl = gust * gust * air * 0.22;
                airL = airA.process (pinkA.process (rng.bip())) * gl;
                airR = airB.process (pinkB.process (rng.bip())) * gl;
                if (kind().needle > 0.0) { const double w = whistle.process (rng.bip()) * gust * gust * gust * air * 0.05 * kind().needle; airL += w; airR += w * 0.8; }
            }

            // ---- out ----
            spatial.begin (bus);
            for (int l = 0; l < NL; ++l)
            {
                const double y = lane[l] * distGain;
                bus.add (y, lanePan[(size_t) l]);
                send += y;
            }
            const double wg = distGain * 0.9;
            bus.add (woodL * wg, woodPanL);
            bus.add (woodR * wg, woodPanR);
            bus.add (airL * distGain, airPanL);
            bus.add (airR * distGain, airPanR);
            send += woodC * wg;

            double o[8], rl, rr;
            reverb.processMulti (send * (0.06 + 0.45 * dist), o, rl, rr);
            spatial.reverb (bus, o, rl, rr);
            for (int i = 0; i < bus.n; ++i) bus.v[i] = lp2[(size_t) i].process (lp[(size_t) i].process (bus.v[i]));
            if (bus.n == 2) { bus.v[0] = hpL.process (bus.v[0]); bus.v[1] = hpR.process (bus.v[1]); }

            bus.scaleAll (outGain);
            const double dg = glidePass (dryAmt);
            bus.dryL = inL * dg;
            bus.dryR = inR * dg;
            spatial.render (bus, out);
            limiter.process (out, spatial.outputs());
            lvl = std::max (lvl * 0.9997, std::abs (out[0]) + std::abs (out[1]));
        }

        void fillView (View& vw) const
        {
            vw.sway = (float) x; vw.swayVel = (float) (v / omega);
            vw.gust = (float) std::min (1.5, gust);
            vw.agitation = (float) std::min (2.0, agS);
            vw.passU = pass.on ? (float) (pass.t / pass.dur) : -1.0f;
            vw.passPan = (float) pass.pan; vw.passDir = (float) pass.dir;
            vw.impactAge = impactT >= 0.0 ? (float) impactT : 99.0f;
            vw.impactPan = (float) impPan; vw.impactLen = (float) impLen;
            vw.mode = mode; vw.bush = bush; vw.impact = impactShown;
            vw.snaps = snapCount; vw.bigSnaps = bigSnapCount; vw.puffs = puffCount; vw.triggers = triggerCount; vw.steps = stepCount;
            vw.lastSnapPan = (float) lastSnapPan;
            double cr = 0.0; for (auto& c : creaks) if (c.on) cr = std::max (cr, c.amp);
            vw.creak = (float) std::min (1.0, cr * 4.0);
            vw.level = (float) std::min (1.0, lvl);
            vw.recording = recLen > 0;
        }

    private:
        static constexpr int kCtl = 32;
        enum ContactType { cTick = 0, cCrackle, cBlade, cNeedle, cKnock };

        // What each bush is made of.
        struct Kind
        {
            double leafHz, size, stiff, dry, density, woodHz, wood, twigHz, swish, swishHz, blade, needle, reed, swayHz, swayAmp;
        };
        const Kind& kind() const
        {
            static const Kind k[6] =
            {
                //  leafHz size  stiff dry   dens   woodHz wood twigHz swish swishHz blade needle reed swayHz swayAmp
                { 2600.0, 0.50, 0.45, 0.20, 1500.0, 260.0, 0.75, 2600.0, 0.12, 3200.0, 0.00, 0.0, 0.0, 0.90, 1.0 },   // Shrub
                { 2900.0, 0.30, 0.70, 0.25, 2300.0, 330.0, 0.55, 3000.0, 0.10, 3600.0, 0.00, 0.0, 0.0, 1.30, 0.6 },   // Hedge
                { 3100.0, 0.25, 0.20, 0.30, 1500.0, 300.0, 0.05, 2200.0, 0.35, 3800.0, 0.60, 0.0, 0.0, 0.60, 1.4 },   // Tall Grass
                { 3000.0, 0.40, 0.60, 0.80, 1200.0, 300.0, 0.90, 2800.0, 0.10, 3600.0, 0.10, 0.0, 0.0, 1.00, 0.8 },   // Dry Bramble
                { 3300.0, 0.10, 0.80, 0.45, 2800.0, 210.0, 0.80, 2400.0, 0.22, 4800.0, 0.00, 1.0, 0.0, 1.10, 0.7 },   // Pine Bush
                { 1900.0, 0.70, 0.35, 0.40,  900.0, 520.0, 0.50, 1900.0, 0.40, 2600.0, 0.35, 0.0, 1.0, 0.50, 1.5 },   // Reeds
            };
            return k[bush];
        }

        void reseed()
        {
            // a seed number is spread into a well-mixed state (seeds 1 and 2 sound unrelated)
            uint32_t h = (uint32_t) seedParam * 2654435761u ^ 0x5bd1e995u;
            h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12;
            rng.seed (h | 1u);
            gustT = 0; nextGust = rng.range (0.3, 2.0);
        }

        inline double recSmp (double pos) const
        {
            if (recLen <= 0 || pos < 0.0 || pos >= recLen - 1) return 0.0;
            const int i = (int) pos;
            const double f = pos - i;
            return mAudio[(size_t) i] + (mAudio[(size_t) i + 1] - mAudio[(size_t) i]) * f;
        }

        //======================================================================
        // Something sets it off: a gust (Sway), a pass or a step (Brush), an impact.
        void trigger (double strength)
        {
            ++triggerCount;
            if (mode == modeSway)
            {
                // a strong gust, now
                gustPeak = std::min (1.4, 0.55 + 0.65 * std::max (wind, 0.4)) * strength;
                gustAtt = 0.35; gustHold = 0.4; gustRel = rng.range (1.8, 3.0); gustT = 0.0; gustOn = true;
                nextGust = gustAtt + gustHold + gustRel + rng.range (1.0, 3.0);
                return;
            }
            if (mode == modeBrush)
            {
                if (inputHits) { startStep (strength); return; }   // a footstep: one step into the bush
                startPass();
                return;
            }
            startImpact (strength);
        }

        void startPass()
        {
            pass.on = true;
            pass.t = 0.0;
            pass.dur = 3.2 - 2.6 * speed + rng.range (-0.1, 0.1);
            pass.force = force * rng.range (0.9, 1.1);
            pass.dir = rng.chance (0.5) ? 1.0 : -1.0;
            pass.pan = -pass.dir * width;
            pass.stepRate = 1.3 + 2.0 * speed;
            pass.stepPh = rng.uni();
            pass.bigDone = false;
            pass.entryDone = false;
            pass.lastStride = 0.0;
        }

        void startStep (double strength)
        {
            Step* slot = &steps[0];
            for (auto& k : steps) { if (! k.on) { slot = &k; break; } if (k.t > slot->t) slot = &k; }   // a free one, or the oldest
            Step& s = *slot;
            s.on = true; s.t = 0.0; s.amp = force * strength; s.pan = rng.range (-0.5, 0.5) * width;
            ++stepCount;
            if (rng.chance (0.35 * creakAmt * kind().wood)) startCreak (0.3 + 0.4 * s.amp, rng.range (0.18, 0.4), s.pan);
            if (rng.chance (0.2 * snapAmt * (0.3 + dry) * s.amp)) startSnap (rng.range (0.05, 0.3 + 0.3 * snapAmt), s.pan, rng.range (0.02, 0.12));
        }

        void startImpact (double strength)
        {
            impactT = 0.0;
            impactShown = impact;
            impF = force * strength;
            impPan = rng.range (-0.4, 0.4) * width;
            impStage = 0;
            impNext = 0.0;
            const double f = impF;
            switch (impact)
            {
                case impSmall:
                    impLen = 0.5 + 0.4 * f;
                    if (rng.chance (0.3 * snapAmt)) startSnap (rng.range (0.02, 0.15), impPan, 0.01);
                    break;
                case impThrown:
                {
                    impLen = 0.7 + 0.5 * f;
                    impHits = 2 + rng.below (3);
                    if (rng.chance (0.4 + 0.5 * snapAmt * f)) startSnap (rng.range (0.1, 0.35 + 0.4 * snapAmt), impPan, 0.0);
                    // the ground at the end
                    startThud (rng.range (95.0, 130.0), 55.0, 0.09, 0.1 + 0.15 * f, impLen * rng.range (0.85, 1.0));
                    break;
                }
                default:   // a body
                {
                    impLen = 1.2 + 0.5 * f;
                    const int n = 1 + (int) std::lround (snapAmt * 3.0 * (0.4 + 0.6 * f));
                    for (int k = 0; k < n; ++k)
                    {
                        const double big = (k == 0 && snapAmt > 0.45 && f > 0.5) ? rng.range (0.75, 1.0) : rng.range (0.15, 0.5);
                        startSnap (big, impPan + rng.range (-0.3, 0.3), rng.range (0.0, 0.25) + k * 0.06);
                    }
                    startCreak (0.6 + 0.4 * f, rng.range (0.5, 0.9), impPan - 0.3, 0.05);
                    if (creakAmt > 0.2) startCreak (0.4, rng.range (0.4, 0.7), impPan + 0.3, rng.range (0.8, 1.4));
                    startThud (rng.range (70.0, 90.0), 42.0, 0.22, 0.55 + 0.45 * f, rng.range (0.18, 0.3));
                    startThud (rng.range (110.0, 150.0), 60.0, 0.1, 0.2 + 0.2 * f, rng.range (0.34, 0.45));
                    break;
                }
            }
            ++puffCount;
        }

        // ---- control rate: wind, the bush's sway, how agitated the leaves are, spawning ----
        void control()
        {
            const double dt = kCtl / sr;
            const auto& K = kind();

            // wind (Sway): a breeze with gusts on top
            double windForce = 0.0, windAg = 0.0;
            if (wind > 0.0 || gustOn)
            {
                const double b = wind * (0.28 + 0.25 * breeze.process (rng, kCtl));
                nextGust -= dt;
                if (! gustOn && nextGust <= 0.0 && wind > 0.0)
                {
                    gustOn = true; gustT = 0.0;
                    gustPeak = wind * rng.range (0.45, 1.1);
                    gustAtt = rng.range (0.5, 1.8); gustHold = rng.range (0.2, 1.0); gustRel = rng.range (1.2, 3.5);
                    nextGust = 0.6 * (gustAtt + gustHold + gustRel) + (6.0 - 4.5 * wind) * rng.range (0.3, 1.2);
                }
                double g = 0.0;
                if (gustOn)
                {
                    gustT += dt;
                    if (gustT < gustAtt) { const double u = std::sin (0.5 * sk::pi * gustT / gustAtt); g = gustPeak * u * u; }
                    else if (gustT < gustAtt + gustHold) g = gustPeak;
                    else
                    {
                        const double r = (gustT - gustAtt - gustHold) / gustRel;
                        g = gustPeak * std::exp (-3.0 * r);
                        if (r > 1.6) gustOn = false;
                    }
                    if (! wasPeaking && gustT >= gustAtt) { wasPeaking = true; if (gustPeak > 0.5) ++puffCount; maybeGustSnap (g); }
                }
                else wasPeaking = false;
                const double tb = turb.process (rng, kCtl);
                gust = b + g;
                windForce = gust * (1.0 + 0.5 * (tb - 0.5));
                windAg = 0.8 * gust + 1.0 * std::abs (tb - 0.5) * gust;
            }
            else gust *= 0.99;

            // brushing through
            double brushAg = 0.0, push = 0.0;
            if (pass.on)
            {
                pass.t += dt;
                const double u = pass.t / pass.dur;
                pass.pan = sk::clampd (-pass.dir * width + pass.dir * 2.0 * width * std::min (1.0, u), -1.0, 1.0);
                pass.stepPh += pass.stepRate * dt;
                const double stride = std::pow (std::abs (std::sin (sk::pi * pass.stepPh)), 2.0);
                double a;
                if (u < 0.12) a = 1.25 * (u / 0.12);                                         // the first push into it
                else if (u < 0.88) a = 0.55 + 0.45 * stride;                                 // strides
                else if (u < 1.0) a = (0.55 + 0.45 * stride) * (1.0 - (u - 0.88) / 0.12) + 0.3 * (u - 0.88) / 0.12;
                else a = 0.3 * std::exp (-(pass.t - pass.dur) / 0.35);                       // leaves springing back
                brushAg = a * (0.35 + 0.9 * pass.force);
                push = pass.dir * a * pass.force * 0.8;
                if (! pass.entryDone && u > 0.04)
                {
                    pass.entryDone = true;
                    if (rng.chance (0.4 + 0.5 * creakAmt)) startCreak (0.5 + 0.5 * pass.force, rng.range (0.3, 0.6), pass.pan);
                    ++puffCount;
                }
                // a creak on some strides, twigs breaking under foot
                if (u > 0.12 && u < 1.0)
                {
                    if (stride > 0.95 && pass.lastStride <= 0.95 && rng.chance (0.35 * creakAmt * K.wood * (0.4 + pass.force)))
                        startCreak (0.3 + 0.5 * pass.force, rng.range (0.2, 0.45), pass.pan);
                    const double snapRate = snapAmt * pass.force * (0.35 + dry) * 2.2;
                    if (rng.chance (snapRate * dt))
                        startSnap (rng.range (0.04, 0.25 + 0.45 * pass.force * snapAmt), pass.pan + rng.range (-0.2, 0.2), 0.0);
                    if (! pass.bigDone && snapAmt > 0.65 && pass.force > 0.65 && u > 0.4 && rng.chance (0.6 * dt))
                    {
                        pass.bigDone = true;
                        startSnap (rng.range (0.7, 1.0), pass.pan, 0.0);
                    }
                }
                pass.lastStride = stride;
                if (pass.t > pass.dur + 1.6) pass.on = false;
            }

            // steps (input hits)
            double stepAg = 0.0;
            for (auto& s : steps)
            {
                if (! s.on) continue;
                s.t += dt;
                if (s.t > 1.6) { s.on = false; continue; }
                const double e = s.t < 0.02 ? s.t / 0.02 : std::exp (-(s.t - 0.02) / 0.22);
                stepAg += e * (0.3 + 0.9 * s.amp);
                push += e * s.amp * 0.4;
            }

            // impacts
            double impAg = 0.0;
            if (impactT >= 0.0)
            {
                impactT += dt;
                const double f = impF, t = impactT;
                switch (impactShown)
                {
                    case impSmall:
                        impAg = (0.5 + 0.7 * f) * (t < 0.006 ? t / 0.006 : std::exp (-(t - 0.006) / 0.16)) + 0.12 * f * std::exp (-t / 0.6);
                        push = 0.3 * f * std::exp (-t / 0.2);
                        break;
                    case impThrown:
                    {
                        // the first hit, then it falls through the branches
                        impAg = (0.7 + 1.0 * f) * (t < 0.004 ? t / 0.004 : std::exp (-(t - 0.004) / 0.09));
                        if (impStage < impHits && t >= impNext)
                        {
                            if (impStage > 0)
                            {
                                subHitT = t; subHitA = (0.25 + 0.6 * f) * std::pow (0.7, impStage);
                                if (rng.chance (0.35 * snapAmt * (0.3 + dry))) startSnap (rng.range (0.03, 0.25), impPan, 0.0);
                            }
                            ++impStage;
                            impNext = t + rng.range (0.07, 0.22) * (impLen / 1.0);
                        }
                        if (subHitT >= 0.0) impAg += subHitA * std::exp (-(t - subHitT) / 0.07);
                        impAg += 0.15 * f * std::exp (-t / 0.8);
                        push = 0.6 * f * std::exp (-t / 0.25);
                        break;
                    }
                    default:
                        impAg = (1.1 + 1.0 * f) * (t < 0.01 ? t / 0.01 : (t < 0.35 ? 1.0 - 0.4 * (t - 0.01) / 0.34 : 0.6 * std::exp (-(t - 0.35) / 0.3)))
                              + 0.22 * f * std::exp (-t / 1.4);
                        push = 1.2 * f * std::exp (-t / 0.5);
                        break;
                }
                if (impactT > impLen + 2.5) { impactT = -1.0; subHitT = -1.0; }
            }

            // the bush is a spring: the wind and pushes bend it, it swings back
            const double F = windForce * K.swayAmp + push;
            const double acc = omega * omega * (F - x) - 2.0 * 0.28 * omega * v;
            v += acc * dt;
            x += v * dt;
            const double swayAg = 1.4 * std::abs (v) / omega;
            // the end of a big bend: the branches creak
            if (mode == modeSway && ((v > 0.0) != (lastV > 0.0)) && std::abs (x) > 0.22)
                if (rng.chance (creakAmt * K.wood * std::min (1.0, std::abs (x) * 1.5)))
                    startCreak (std::min (1.0, std::abs (x)), rng.range (0.25, 0.7), rng.range (-0.6, 0.6) * width);
            lastV = v;

            const double agTarget = windAg + swayAg * (mode == modeSway ? 1.0 : 0.5) + brushAg + stepAg + impAg;
            agS += (agTarget - agS) * (agTarget > agS ? 0.5 : 0.08);

            // leaf contacts for this block
            const double lambda = std::min (30.0, density * agS * agS * 0.9 * dt + density * agS * 0.6 * dt);
            if (lambda > 1.0e-6)
            {
                int n = 0;
                double L = std::exp (-lambda), p = rng.uni();
                while (p > L && n < 40) { ++n; p *= rng.uni(); }
                for (int k = 0; k < n; ++k) spawnContact (rng.below (kCtl));
            }

            // the lanes follow the brush / impact, or spread across the bush
            double centre = 0.0;
            if (pass.on) centre = pass.pan;
            else if (impactT >= 0.0) centre = impPan;
            if (std::abs (centre - laneCentre) > 0.01 || panDirty) { laneCentre += (centre - laneCentre) * (panDirty ? 1.0 : 0.15); updatePans(); }

            airA.bandpass (sr, 260.0 + 650.0 * gust, 0.8);
            airB.bandpass (sr, 300.0 + 700.0 * gust, 0.8);
        }

        void maybeGustSnap (double g)
        {
            if (g > 0.75 && rng.chance (0.25 * snapAmt * (0.3 + dry)))
                startSnap (rng.range (0.05, 0.3), rng.range (-0.7, 0.7) * width, rng.range (0.0, 0.3));
        }

        void updatePans()
        {
            panDirty = false;
            for (int l = 0; l < NL; ++l)
            {
                const double spread = -1.0 + 2.0 * l / (NL - 1);
                const bool focused = pass.on || impactT >= 0.0;
                const double pan = sk::clampd ((focused ? laneCentre + spread * 0.45 * (0.3 + width) : spread * width), -1.0, 1.0);
                spatial.placePan (lanePan[(size_t) l], pan * 1.4, 0.0, pan);
            }
            spatial.place (woodPanL, -0.9 * width * 1.4 - 0.05, 0.0, 1.0, 0.0);
            spatial.place (woodPanR,  0.9 * width * 1.4 + 0.05, 0.0, 0.0, 1.0);
            spatial.bed (airPanL, -1, 1.0, 0.0);
            spatial.bed (airPanR,  1, 0.0, 1.0);
        }

        int laneFor (double pan)
        {
            double p = pan + (rng.uni() + rng.uni() + rng.uni() - 1.5) * 0.5;
            int l = (int) std::lround ((sk::clampd (p, -1.0, 1.0) + 1.0) * 0.5 * (NL - 1));
            return std::max (0, std::min (NL - 1, l));
        }

        //======================================================================
        void spawnContact (int delay)
        {
            Contact* c = nullptr;
            for (auto& k : con) if (! k.on) { c = &k; break; }
            if (c == nullptr) return;
            const auto& K = kind();
            const bool focused = pass.on || impactT >= 0.0;
            c->on = true; c->n = 0; c->delay = delay; c->rec = false;
            c->lane = focused ? laneFor (0.0) : rng.below (NL);
            // loudness: many faint touches, a few clear ones
            const double u = rng.uni();
            c->amp = std::pow (u, 2.6) * (0.25 + 0.75 * std::min (1.0, agS));

            if (recLen > 0 && nGood > 0 && rng.chance (recMix))
            {
                c->rec = true;
                c->len = std::max (32, (int) (rng.range (0.008, 0.06) * (0.6 + 0.8 * size) * sr));
                c->inc = (1.25 - 0.5 * size) * rng.range (0.85, 1.15);
                c->pos = good[(size_t) rng.below (nGood)] + rng.range (0.0, 0.004) * sr;
                if (c->pos + c->len * c->inc >= recLen - 2) c->pos = std::max (0.0, recLen - 2 - c->len * c->inc);
                c->amp *= 2.2;
                return;
            }

            // which kind of touch
            const double r = rng.uni();
            int type = cTick;
            if (K.needle > 0.0 && r < 0.75 * K.needle) type = cNeedle;
            else if (K.reed > 0.0 && r < 0.12 * K.reed) type = cKnock;
            else if (K.blade > 0.0 && r < K.blade) type = cBlade;
            else if (rng.chance (std::pow (dry, 1.5) * 0.85)) type = cCrackle;
            c->type = type;

            const double pitch = K.leafHz * std::pow (2.0, (0.5 - size) * 1.4);
            const double bright = 3500.0 + 12000.0 * (0.35 * (1.0 - size) + 0.65 * dry);
            c->br.c = sk::lpCoef (bright * rng.range (0.7, 1.2), sr); c->br.s = 0.0;
            c->bp.reset(); c->bp2.reset(); c->hp.reset();
            c->mix2 = 0.0;
            switch (type)
            {
                case cCrackle:
                {
                    c->len = std::max (24, (int) (rng.range (0.004, 0.028) * sr));
                    const double clicks = rng.range (2.0, 7.0);
                    c->clickP = clicks / c->len;
                    c->bp.bandpass (sr, pitch * rng.range (1.0, 2.2), 0.9);
                    c->hp.lowpass (sr, 1200.0);
                    c->amp *= 1.9;
                    break;
                }
                case cBlade:
                {
                    c->len = std::max (64, (int) (rng.range (0.012, 0.06) * sr));
                    c->f0 = pitch * rng.range (0.6, 1.3);
                    c->f1 = c->f0 * rng.range (0.7, 1.45);
                    c->q = rng.range (1.8, 3.5);
                    c->bp.bandpass (sr, c->f0, c->q);
                    c->amp *= 0.9;
                    break;
                }
                case cNeedle:
                {
                    c->len = std::max (16, (int) (rng.range (0.0012, 0.004) * sr));
                    c->att = 1.0;
                    c->env = 1.0; c->dec = sk::timeCoef (rng.range (0.0003, 0.0009), sr);
                    c->bp.bandpass (sr, std::min (sr * 0.42, pitch * rng.range (0.7, 1.5)), 3.0);
                    c->amp *= 2.2;
                    break;
                }
                case cKnock:
                {
                    c->len = std::max (64, (int) (0.06 * sr));
                    c->att = 1.0;
                    c->env = 1.0; c->dec = 1.0;
                    const double f = K.woodHz * rng.range (0.8, 1.6);
                    c->bp.bandpass (sr, f, 14.0);
                    c->br.c = sk::lpCoef (3000.0, sr);
                    c->amp *= 1.4;
                    break;
                }
                default:   // a leaf touch
                {
                    const double tau = (0.0015 + 0.009 * size * (1.0 - 0.4 * dry)) * rng.range (0.6, 1.4);
                    c->len = std::max (24, (int) (tau * 5.0 * sr));
                    c->att = std::max (1.0, rng.range (0.0001, 0.0006) * sr);
                    c->env = 1.0; c->dec = sk::timeCoef (tau, sr);
                    const double q = 1.2 + 3.0 * K.stiff + 2.0 * dry;
                    c->bp.bandpass (sr, std::min (sr * 0.42, pitch * rng.range (0.7, 1.45)), q);
                    c->amp *= 0.8 + 0.25 * q;
                    // big floppy leaves: a soft low flap under the touch
                    c->mix2 = sk::clampd ((size - 0.35) * 1.6, 0.0, 0.9);
                    if (c->mix2 > 0.0) c->bp2.bandpass (sr, pitch * rng.range (0.18, 0.32), 1.4);
                    break;
                }
            }
        }

        void startCreak (double amount, double seconds, double pan, double delayS = 0.0)
        {
            const auto& K = kind();
            if (creakAmt <= 0.0 || K.wood <= 0.0) return;
            Creak* c = nullptr;
            for (auto& k : creaks) if (! k.on) { c = &k; break; }
            if (c == nullptr) return;
            c->on = true; c->n = 0; c->delay = (int) (delayS * sr);
            c->len = std::max (256, (int) (seconds * sr));
            c->toPulse = 1;
            c->slip = 0;
            c->r0 = rng.range (18.0, 45.0) * (1.0 + 0.6 * K.stiff);
            c->r1 = c->r0 * rng.range (1.4, 3.2);
            if (rng.chance (0.3)) std::swap (c->r0, c->r1);
            c->tension = amount;
            const double base = K.woodHz * rng.range (0.8, 1.25) * (1.0 - 0.25 * size);
            const double ratios[4] = { 1.0, 2.31, 3.93, 6.1 };
            for (int m = 0; m < 4; ++m) { c->f[m] = base * ratios[m] * rng.range (0.95, 1.06); c->g[m] = 1.0 / (1.0 + m * 0.6); c->mode[(size_t) m].reset(); }
            c->decay = rng.range (0.03, 0.07);
            c->lpf.c = sk::lpCoef (2800.0, sr); c->lpf.s = 0.0;
            c->amp = 0.9 * amount * creakAmt * K.wood;
            sk::panGains (sk::clampd (pan, -1.0, 1.0), c->gl, c->gr);
        }

        // size: 0 a little twig .. 1 a big branch
        void startSnap (double sizeS, double pan, double delayS)
        {
            if (snapAmt <= 0.0) return;
            Snap* s = nullptr;
            for (auto& k : snaps) if (! k.on) { s = &k; break; }
            if (s == nullptr) return;
            const auto& K = kind();
            sizeS = sk::clampd (sizeS, 0.0, 1.0);
            s->on = true;
            s->n = -(int) (delayS * sr);
            s->crackLen = std::max (8, (int) ((0.0003 + 0.0012 * sizeS) * sr));
            s->tearLen = (int) ((0.015 + 0.25 * sizeS * sizeS + 0.03 * sizeS) * sr);
            s->tearP = (3.0 + 30.0 * sizeS) / std::max (1, s->tearLen) * rng.range (0.6, 1.4);
            s->len = s->tearLen + (int) ((0.06 + 0.25 * sizeS) * sr);
            const double fs = K.twigHz * (1.0 - 0.6 * sizeS) * rng.range (0.8, 1.25);
            const double ratios[4] = { 1.0, 1.58, 2.37, 0.27 };
            for (int m = 0; m < 4; ++m)
            {
                const double dec = m == 3 ? 0.03 + 0.12 * sizeS : 0.006 + 0.025 * sizeS;
                s->mode[(size_t) m].reset();
                s->mode[(size_t) m].set (sr, fs * ratios[m] * rng.range (0.95, 1.05), dec, 1.0);
                s->g[m] = m == 3 ? 0.5 + 1.5 * sizeS : 1.0 / (1.0 + m * 0.5);
            }
            s->hp.reset(); s->hp.highpass (sr, 2500.0);
            s->amp = (0.35 + 0.65 * sizeS) * (0.5 + 0.5 * snapAmt) * 1.4;
            sk::panGains (sk::clampd (pan, -1.0, 1.0), s->gl, s->gr);
            ++snapCount;
            lastSnapPan = pan;
            if (sizeS > 0.65)
            {
                ++bigSnapCount;
                startThud (rng.range (80.0, 120.0), 50.0, 0.12, 0.3 * sizeS, delayS + rng.range (0.08, 0.2));
                // the leaves it brings down
                agS += 0.8 * sizeS;
            }
        }

        void startThud (double f0, double f1, double seconds, double amp, double delayS)
        {
            for (auto& t : thuds)
                if (! t.on)
                {
                    t.on = true; t.n = 0; t.delay = (int) (delayS * sr); t.len = std::max (64, (int) (seconds * 3.0 * sr));
                    t.f0 = f0; t.f1 = f1; t.ph = 0.0; t.amp = amp; t.nlp.c = sk::lpCoef (400.0, sr); t.nlp.s = 0.0;
                    return;
                }
        }

        //======================================================================
        struct Contact
        {
            bool on = false, rec = false;
            int n = 0, len = 1, delay = 0, type = 0, lane = 0;
            double amp = 0, env = 1, dec = 0.99, att = 1, mix2 = 0, clickP = 0, f0 = 1000, f1 = 1000, q = 1, pos = 0, inc = 1;
            sk::Biquad bp, bp2, hp;
            sk::Lp1 br;
        };
        struct Creak
        {
            bool on = false;
            int n = 0, len = 1, delay = 0, toPulse = 0, slip = 0;
            double r0 = 30, r1 = 60, tension = 0, decay = 0.05, amp = 0, gl = 1, gr = 1;
            double f[4] = {}, g[4] = {};
            std::array<sk::Resonator, 4> mode;
            sk::Lp1 lpf;
        };
        struct Snap
        {
            bool on = false;
            int n = 0, len = 1, crackLen = 1, tearLen = 1;
            double tearP = 0, amp = 0, gl = 1, gr = 1, g[4] = {};
            std::array<sk::Resonator, 4> mode;
            sk::Biquad hp;
        };
        struct Thud { bool on = false; int n = 0, len = 1, delay = 0; double f0 = 100, f1 = 50, ph = 0, amp = 0; sk::Lp1 nlp; };
        struct Pass { bool on = false, bigDone = false, entryDone = false; double t = 0, dur = 1, force = 0, dir = 1, pan = 0, stepRate = 2, stepPh = 0, lastStride = 0; };
        struct Step { bool on = false; double t = 0, amp = 0, pan = 0; };

        double sr = 48000.0;
        // the track's own level glides over 10 ms (it clicked when switched); the first value is taken at once
        double passG = -1.0;
        inline double glidePass (double to) { const double st = 100.0 / sr; if (passG < 0.0) passG = to; else passG += std::max (-st, std::min (st, to - passG)); return passG; }
        sk::Rng rng;
        int seedParam = -1;
        std::array<float, kNumParams> last = [] { std::array<float, kNumParams> a {}; a.fill (-1.0e30f); return a; }();
        bool dirty = true, panDirty = true, lastGo = false, pendingGo = false, inputHits = false;

        int bush = 0, mode = 0, impact = 1, impactShown = 1;
        double size = 0.5, dry = 0.2, density = 1500.0, creakAmt = 0.45, snapAmt = 0.3, wind = 0.45, air = 0.25, speed = 0.5, force = 0.6;
        double hitThr = 0.1, recMix = 1.0, width = 0.7, dist = 0.15, dryAmt = 1.0, outGain = 1.0, distGain = 1.0, omega = 6.0;

        // wind and the sway
        sk::Drift breeze, turb;
        double gust = 0, x = 0, v = 0, lastX = 0, lastV = 0, agS = 0;
        bool gustOn = false, wasPeaking = false;
        double gustT = 0, gustPeak = 0, gustAtt = 1, gustHold = 0.5, gustRel = 2, nextGust = 1;

        Pass pass;
        std::array<Step, 6> steps {};
        double impactT = -1, impF = 0, impPan = 0, impLen = 1, impNext = 0, subHitT = -1, subHitA = 0;
        int impStage = 0, impHits = 3;

        std::array<Contact, 192> con {};
        std::array<Creak, 4> creaks {};
        std::array<Snap, 8> snaps {};
        std::array<Thud, 4> thuds {};

        sk::Biquad swishA, swishB, airA, airB, whistle, hpL, hpR;
        sk::Pink pinkA, pinkB;
        int amCount = 0;
        double amA = 1, amB = 1, amSA = 1, amSB = 1;

        sk::Env fastEnv, slowEnv;
        int holdoff = 0, ctl = 0;

        sk::Fdn8 reverb;
        sk::Spatial spatial;
        sk::Bus bus;
        sk::Limiter limiter;
        std::array<sk::Pan, NL> lanePan {};
        sk::Pan woodPanL, woodPanR, airPanL, airPanR;
        double laneCentre = 0.0;
        std::array<sk::Lp1, sk::MaxV> lp {}, lp2 {};
        double lvl = 0.0, lastSnapPan = 0.0;
        int snapCount = 0, bigSnapCount = 0, puffCount = 0, triggerCount = 0, stepCount = 0;

        // your leaf recording
        std::vector<float> mAudio, mMeta;
        int cap = 600000, recLen = 0, nGood = 0;
        double recNorm = 1.0;
        std::array<int, 2600> good {};
    };
}
