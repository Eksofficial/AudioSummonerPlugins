#pragma once

// Wayfarer DSP: a footstep generator for games and film.
//
//   A step     - heel contact, then toe contact (toe first when sneaking or on
//                tiptoe). The gap is short when running. Left and right feet
//                alternate, differ a little (weight, pitch, timing) and sit left
//                and right in the stereo / binaural / 5.1 / 7.1 picture.
//   Layers     - (1) body: a thump, a damped sine that drops in pitch (Weight and
//                the surface's own stiffness);
//                (2) footwear: click, knock, hobnail ticks, plate clank and jingle,
//                sandal flop, leather creak and squeak;
//                (3) surface: loose ground (gravel, dirt, sand, grass, snow, mud) is
//                a stream of many tiny grain contacts, each a very short click
//                through its own resonance, scattered in time, many faint and few
//                clear; hard ground (stone, wood, metal, cobbles, tile) rings with a
//                few inharmonic damped modes plus a short room-less tail.
//   Wetness    - puddle splash: slosh, plop and drips on each step.
//   Distance   - a low-pass, less level and a soft diffuse tail (no early reflections).
//   Triggers   - Walk (it walks while the transport plays or Walk is on, free or
//                locked to the tempo), Input Hits (every transient is a step), and
//                the Step command.
//   Your steps - memory slot 0: a recording of one footstep replaces the heel / toe
//                contact layer (and some of the loose-ground grains) by Recording.
//
// Everything random comes from the Seed parameter: a seed and a set of settings
// always give the same walk (export variation N uses seed + N - 1).

#include "SkDsp.h"
#include "SkSpatial.h"
#include "WayfarerParams.h"
#include <array>

namespace wyf
{
    class Dsp
    {
    public:
        static constexpr int NL = 8;   // pan lanes: 4 per foot

        struct View
        {
            int steps = 0, foot = 0, surface = 0, footwear = 0, gait = 0;
            float force = 0, level = 0, gap = 0.05f, wet = 0, sinceStep = 99.0f;
            bool walking = false, recording = false;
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
            fastEnv.set (sr, 0.0005, 0.02);
            slowEnv.set (sr, 0.02, 0.25);
            reset();
        }

        void reset()
        {
            reverb.reset(); limiter.reset();
            for (auto& v : voices) v.on = false;
            for (auto& v : grains) v.on = false;
            for (auto& s : streams) s.on = false;
            for (auto& l : lp) l.s = 0.0;
            for (auto& l : lp2) l.s = 0.0;
            for (auto& h : hp) h.reset();
            walkTimer = 0; wasWalking = false; holdoff = 0; lastGo = false; pendingStep = false;
            nextFoot = 0; ctl = 0; sinceStep = 99.0; lastIdx = -1000000; pack = 0.0;
            dg = -1.0;
            dirty = true;
        }

        int getLatencySamples() const { return limiter.latency(); }

        void setOutput (sk::OutMode m, double lfeAmt)
        {
            spatial.setLfe (lfeAmt);
            if (m != spatial.mode()) { spatial.setMode (m); panDirty = true; panSnap = true; }
        }

        void regenerate (unsigned int) { reseed(); }

        void command (int c) { if (c == cmdStep) pendingStep = true; }

        void setTransport (double bpm, double ppq, bool isPlaying)
        {
            if (bpm > 1.0) hostBpm = bpm;
            ppqNow = ppq;
            playing = isPlaying;
        }

        // ---- memory: slot 0 is your footstep recording ----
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
            recOnset = 0; nGood = 0;
            if (recLen > 0)
            {
                // the first real sound in the file (a fifth of the loudest sample)
                for (int i = 0; i < recLen; ++i)
                    if (std::abs (mAudio[(size_t) i]) > 0.2 * pk) { recOnset = std::max (0, i - (int) (0.0015 * sr)); break; }
                // grain material: 5 ms blocks after the first contact with something in them
                const int blk = std::max (16, (int) (0.005 * sr));
                const int first = recOnset + (int) (0.025 * sr);
                const int nb = (recLen - first) / blk;
                double mx = 1.0e-9;
                for (int b = 0; b < nb; ++b) { double e = 0.0; for (int i = 0; i < blk; ++i) e += std::abs (mAudio[(size_t) (first + b * blk + i)]); mx = std::max (mx, e); }
                for (int b = 0; b < nb && nGood < (int) good.size(); ++b)
                {
                    double e = 0.0;
                    for (int i = 0; i < blk; ++i) e += std::abs (mAudio[(size_t) (first + b * blk + i)]);
                    if (e > mx * 0.1) good[(size_t) nGood++] = first + b * blk;
                }
            }
            for (auto& v : voices) if (v.kind == 3) v.on = false;
            for (auto& v : grains) if (v.kind == 3) v.on = false;
        }

        bool finished() const
        {
            if (walking()) return false;
            for (auto& v : voices) if (v.on) return false;
            for (auto& v : grains) if (v.on) return false;
            for (auto& s : streams) if (s.on) return false;
            return true;
        }

        //======================================================================
        void setParams (const float* p)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (p[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = p[i]; }
            const bool go = p[pStep] > 0.5f;
            if (go && ! lastGo) pendingStep = true;
            lastGo = go;
            if (! changed && ! dirty) return;

            const int newSeed = std::max (1, (int) std::lround (p[pSeed]));
            if (newSeed != seedParam) { seedParam = newSeed; reseed(); }

            surface  = std::max (0, std::min (kNumSurfaces - 1, (int) std::lround (p[pSurface])));
            footwear = std::max (0, std::min (kNumFootwear - 1, (int) std::lround (p[pFootwear])));
            gait     = std::max (0, std::min (kNumGaits - 1, (int) std::lround (p[pGait])));
            w        = p[pWeight] / 100.0;
            mass     = 0.45 + 1.1 * w;
            pace     = p[pPace];
            sync     = std::max (0, std::min (4, (int) std::lround (p[pSync])));
            stagger  = p[pStagger] / 100.0;
            lr       = p[pLeftRight] / 100.0;
            wet      = p[pWetness] / 100.0;
            dist     = p[pDistance] / 100.0;
            bodyAmt  = sk::dbToLin (12.0 * p[pBody] / 100.0);
            shoeAmt  = sk::dbToLin (12.0 * p[pShoe] / 100.0);
            texAmt   = sk::dbToLin (12.0 * p[pTexture] / 100.0);
            inputHits = p[pTrigger] > 0.5f;
            hitThr   = sk::dbToLin (-8.0 - 34.0 * p[pSensitivity] / 100.0);
            walkOn   = p[pWalk] > 0.5f;
            recMix   = p[pRecording] / 100.0;
            width    = p[pWidth] / 100.0;
            dryTarget = p[pDry] / 100.0;
            outGain  = sk::dbToLin (p[pOutput]);
            limiter.setCeiling (sk::dbToLin (p[pCeiling]));

            reverb.set (0.5 + 0.8 * dist, 0.5 + 1.1 * dist, 7000.0 - 2500.0 * dist, 0.6);
            for (auto& h : hp) h.highpass (sr, 38.0);
            panDirty = true;
            dirty = false;
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            if (inputHits)
            {
                const double xin = 0.5 * (inL + inR);
                const double f = fastEnv.process (xin), s = slowEnv.process (xin);
                if (holdoff > 0) --holdoff;
                else if (f > hitThr && f > s * 1.6)
                {
                    const double gapS = (double) sinceHitSamples / sr;
                    if (gapS > 0.15 && gapS < 2.0) hitEst = 0.6 * hitEst + 0.4 * gapS;
                    sinceHitSamples = 0;
                    curInterval = hitEst;
                    startStep (std::min (1.3, 0.55 + 0.225 * f / hitThr), -1, hitEst);
                    holdoff = (int) (0.07 * sr);
                }
                if (sinceHitSamples < (1 << 30)) ++sinceHitSamples;
            }
            else
            {
                const bool want = walking();
                if (want)
                {
                    const bool synced = sync > 0 && playing;
                    const double div = syncBeats();
                    if (synced)
                    {
                        ppqNow += hostBpm / 60.0 / sr;
                        const long idx = (long) std::floor (ppqNow / div + 1.0e-9);
                        if (! wasWalking) lastIdx = (std::abs (sk::frac (ppqNow / div)) < 1.0e-6 || sk::frac (ppqNow / div) > 1.0 - 1.0e-6) ? idx - 1 : idx;
                        if (idx != lastIdx)
                        {
                            const bool ok = idx == lastIdx + 1;
                            lastIdx = idx;
                            if (ok) { const double sec = div * 60.0 / hostBpm; startStep (1.0, -1, sec); }
                        }
                    }
                    else
                    {
                        if (! wasWalking) walkTimer = 0;
                        if (--walkTimer <= 0)
                        {
                            const double iv = startStep (1.0, -1, 0.0);
                            walkTimer = std::max (1, (int) (iv * sr));
                        }
                    }
                }
                wasWalking = want;
            }

            if (pendingStep) { pendingStep = false; startStep (1.0, -1, 60.0 / (pace * gaitTab (gait).paceMul)); }
            if (--ctl <= 0) { ctl = kCtl; control(); }
            sinceStep += 1.0 / sr;

            double lane[NL] = {};

            for (auto& v : grains) if (v.on) lane[v.lane] += runVoice (v);
            for (auto& v : voices) if (v.on) lane[v.lane] += runVoice (v);

            // ---- out ----
            spatial.begin (bus);
            dg += (dgTarget - dg) * 0.0015;
            double send = 0.0;
            for (int l = 0; l < NL; ++l)
            {
                const double y = lane[l] * dg * kMaster;
                bus.add (y, lanePan[(size_t) l]);
                send += y;
            }
            double o[8], rl, rr;
            reverb.processMulti (send * (0.04 + 0.5 * distS), o, rl, rr);
            spatial.reverb (bus, o, rl, rr);
            for (int i = 0; i < bus.n; ++i)
                bus.v[i] = hp[(size_t) i].process (lp2[(size_t) i].process (lp[(size_t) i].process (bus.v[i])));

            if (dryS < 0.0) { dryS = dryTarget; outS = outGain; }
            dryS += (dryTarget - dryS) * 0.002;
            outS += (outGain - outS) * 0.002;
            bus.scaleAll (outS);
            bus.dryL = inL * dryS;
            bus.dryR = inR * dryS;
            spatial.render (bus, out);
            limiter.process (out, spatial.outputs());
            lvl = std::max (lvl * 0.9997, std::abs (out[0]) + std::abs (out[1]));
        }

        void fillView (View& vw) const
        {
            vw.steps = stepCount; vw.foot = lastFoot; vw.surface = surface; vw.footwear = footwear; vw.gait = gait;
            vw.force = (float) lastForce; vw.level = (float) std::min (1.0, lvl); vw.gap = (float) lastGap;
            vw.wet = (float) wet; vw.sinceStep = (float) std::min (99.0, sinceStep);
            vw.walking = walking() && ! inputHits; vw.recording = recLen > 0;
        }

    private:
        static constexpr int kCtl = 32;
        static constexpr double kMaster = 0.2;

        //======================================================================
        // What the ground is made of.
        struct Surf
        {
            bool loose;
            double level;
            double thumpHz, thumpMs, thumpAmt;
            // loose ground
            double rate, durMs, att, gLo, gHi, qLo, qHi, decLo, decHi, gAmp, hiss, hissHz, blade, clack;
            // hard ground
            double mBase, mRatio[6], mGain[6], mDecay, mAmt, tailAmt, tailMs, tailHz, grit;
            double rattle;
        };
        static const Surf& surfTab (int s)
        {
            static const Surf k[kNumSurfaces] =
            {
                // Gravel
                { true, 2.137, 72, 60, 0.55,   1500, 260, 0.08, 1200, 7500, 2.0, 6.0, 1.2, 5.0, 0.50, 0.05, 3500, 0.0, 0.20,
                  0, {}, {}, 0, 0, 0, 0, 0, 0, 0 },
                // Dirt
                { true, 2.212, 82, 55, 0.80,    520, 170, 0.08,  300, 2800, 1.5, 3.0, 3.0, 10.0, 0.70, 0.12, 1800, 0.0, 0.10,
                  0, {}, {}, 0, 0, 0, 0, 0, 0, 0 },
                // Sand
                { true, 4.623, 65, 80, 0.45,   2600, 300, 0.20, 2500, 9000, 1.0, 2.5, 0.6, 2.0, 0.30, 0.45, 4500, 0.0, 0.00,
                  0, {}, {}, 0, 0, 0, 0, 0, 0, 0 },
                // Grass
                { true, 2.725, 75, 70, 0.55,    260, 230, 0.15, 1500, 5500, 1.5, 3.5, 2.0, 8.0, 0.60, 0.25, 4200, 0.55, 0.05,
                  0, {}, {}, 0, 0, 0, 0, 0, 0, 0 },
                // Snow
                { true, 1.885, 60, 90, 0.45,    950, 340, 0.30,  700, 3500, 3.0, 8.0, 2.0, 8.0, 0.55, 0.10, 5000, 0.0, 0.00,
                  0, {}, {}, 0, 0, 0, 0, 0, 0, 0 },
                // Mud (bubbles, squelch)
                { true, 0.751, 55, 120, 1.00,    90, 220, 0.10,  180,  700, 1.0, 1.0, 12.0, 35.0, 0.80, 0.0, 0.0, 0.0, 0.00,
                  0, {}, {}, 0, 0, 0, 0, 0, 0, 0 },
                // Stone slabs
                { false, 0.116, 85, 30, 0.50,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                  300, { 1.0, 1.9, 2.8, 4.3, 6.1, 8.2 }, { 1.0, 0.8, 0.6, 0.45, 0.3, 0.2 }, 0.07, 0.50, 0.30, 140, 1500, 40, 0 },
                // Wood planks
                { false, 0.089, 95, 80, 1.00,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                  160, { 1.0, 1.62, 2.4, 3.3, 4.7, 6.4 }, { 1.0, 0.9, 0.6, 0.5, 0.35, 0.2 }, 0.16, 0.45, 0.25, 170, 700, 0, 0 },
                // Metal grate
                { false, 0.121, 110, 40, 0.35,  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                  640, { 1.0, 2.12, 3.38, 4.9, 6.7, 9.1 }, { 1.0, 0.9, 0.8, 0.7, 0.6, 0.45 }, 0.28, 0.40, 0.05, 80, 3500, 0, 1.0 },
                // Metal plate
                { false, 0.060, 70, 70, 0.60,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                  240, { 1.0, 2.31, 3.9, 5.7, 7.8, 10.2 }, { 1.0, 0.85, 0.7, 0.55, 0.4, 0.3 }, 0.42, 0.40, 0.04, 120, 2500, 0, 0.3 },
                // Cobbles
                { false, 0.228, 90, 35, 0.50,   0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                  520, { 1.0, 2.4, 3.6, 5.2, 7.3, 9.5 }, { 1.0, 0.7, 0.6, 0.4, 0.3, 0.2 }, 0.035, 0.55, 0.12, 80, 2200, 160, 0 },
                // Tile
                { false, 0.333, 140, 40, 0.40,  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                  900, { 1.0, 2.0, 3.1, 4.6, 6.4, 8.7 }, { 1.0, 0.9, 0.7, 0.55, 0.4, 0.3 }, 0.055, 0.45, 0.10, 220, 3000, 0, 0 },
            };
            return k[s];
        }
        const Surf& surf() const { return surfTab (surface); }

        // What is on the foot.
        struct Shoe
        {
            double f0, f1, q, ms, amt, knockHz, knockMs, knockAmt, lp, creak, squeak, bright;
            bool nails, flop, plate;
        };
        static const Shoe& shoeTab (int s)
        {
            static const Shoe k[kNumFootwear] =
            {
                //  f0     f1    q    ms   amt   kHz  kMs  kAmt   lp    creak squeak bright
                //  1.4: spread much further apart; each one also has its own extra layer (see footwearExtra)
                {  500, 1100, 0.8, 6.0, 0.12, 120, 16, 0.25, 2000, 0.00, 0.03, 0.25, false, false, false },   // Barefoot: skin, no click
                {  650, 1500, 0.9, 5.0, 0.40, 190, 22, 0.55, 2800, 0.10, 0.06, 0.45, false, false, false },   // Soft Boot: felt and cloth
                { 2200, 4200, 1.8, 2.5, 1.00, 480, 26, 0.55, 9500, 0.30, 0.25, 0.95, false, false, false },   // Leather Boot: hard heel crack
                { 2000, 4800, 1.6, 2.2, 0.45, 520, 34, 0.55, 12000, 0.10, 0.08, 1.00, true,  false, false },  // Hobnail: nails and chink
                { 1500, 3000, 1.0, 3.0, 0.60, 260, 12, 0.35, 8000, 0.00, 0.08, 0.70, false, true,  false },  // Sandal: flap
                { 1000, 2200, 1.2, 4.0, 0.50, 210, 42, 0.60, 6500, 0.15, 0.12, 0.75, false, false, true  },   // Plate Armour: gong and rattle
            };
            return k[s];
        }

        struct GaitDef { double paceMul, force, heel, toe, gapMs; bool toeFirst; };
        static const GaitDef& gaitTab (int g)
        {
            static const GaitDef k[kNumGaits] =
            {
                { 1.00, 0.75, 1.00, 0.70, 55, false },   // Walk
                { 0.70, 0.58, 0.55, 0.85, 85, true  },   // Sneak
                { 1.35, 0.95, 0.85, 0.90, 38, false },   // Jog
                { 1.65, 1.20, 0.35, 1.10, 22, false },   // Run
                { 0.75, 0.75, 1.00, 0.65, 62, false },   // Limp
                { 0.65, 0.62, 0.80, 0.50, 60, false },   // Drag
                { 0.85, 0.62, 0.15, 0.75, 40, true  },   // Tiptoe
            };
            return k[g];
        }

        double syncBeats() const
        {
            static const double d[5] = { 1.0, 2.0, 1.0, 2.0 / 3.0, 0.5 };
            return d[sync];
        }
        bool walking() const { return ! inputHits && (walkOn || playing); }

        //======================================================================
        // One short sound. kind 0: noise through band-passes (grains, clicks, swishes, squeaks),
        // 1: an impulse through damped modes, 2: a gliding sine (thumps, drops, bubbles), 3: your recording.
        struct Voice
        {
            bool on = false, sweep = false, useLp = false;
            int kind = 0, shape = 0, delay = 0, n = 0, len = 1, lane = 0, att = 1, nres = 0, pulse = 0;
            double amp = 0, env = 1, dec = 0.99, mix2 = 0, f0 = 1000, f1 = 1000, q = 1, amHz = 0, amPh = 0;
            double ph = 0, glide = 1, gd = 0.99, pos = 0, inc = 1, sign = 1;
            sk::Biquad bp, bp2;
            sk::Lp1 ex, lp;
            sk::Resonator res[6];
            double rg[6] = {};
        };
        struct Stream
        {
            bool on = false;
            int kind = 0, lane = 0, delay = 0;
            double t = 0, dur = 0.2, peak = 100, att = 0.1, amp = 0.5, pitch = 1.0;
        };

        static double nc (double f, double q) { return std::sqrt (std::min (40.0, q * 2400.0 / std::max (80.0, f))); }

        template <size_t N>
        Voice* alloc (std::array<Voice, N>& a)
        {
            for (auto& v : a)
                if (! v.on) { v = Voice(); v.on = true; return &v; }
            return nullptr;
        }

        double setMode (sk::Resonator& r, double hz, double decayS)
        {
            const double rr = std::exp (-6.9078 / (std::max (decayS, 0.001) * sr));
            r.reset();
            // the level of a struck mode follows 1 / sin (its angle per sample): as at 48 kHz (hard floors were 7 dB louder at 96 kHz)
            const double lvl = std::sin (sk::twoPi * std::min (hz, sr * 0.44) / sr) / std::sin (sk::twoPi * std::min (hz, std::min (sr, 48000.0) * 0.44) / 48000.0);
            r.set (sr, std::min (hz, sr * 0.44), decayS, 0.5 / (1.0 - rr) * lvl);
            return decayS;
        }

        template <size_t N>
        Voice* noiseV (std::array<Voice, N>& a, double f, double q, double tauS, double attS, double lenS, double amp, int delay, int lane)
        {
            Voice* v = alloc (a);
            if (v == nullptr) return nullptr;
            v->kind = 0; v->bp.bandpass (sr, f, q);
            v->dec = sk::timeCoef (tauS, sr);
            v->att = std::max (1, (int) (attS * sr));
            v->len = std::max (8, (int) (lenS * sr));
            v->amp = amp * nc (f, q);
            v->delay = std::max (0, delay); v->lane = lane;
            return v;
        }

        // impulse through modes: f[], decay[] and gain[]
        template <size_t N>
        Voice* modalV (std::array<Voice, N>& a, int delay, int lane, double amp, int nr, const double* f, const double* dec, const double* g, double exHz, double pulseMs = 0.0)
        {
            Voice* v = alloc (a);
            if (v == nullptr) return nullptr;
            v->kind = 1; v->nres = nr;
            double mx = 0.0;
            for (int m = 0; m < nr; ++m) { mx = std::max (mx, setMode (v->res[m], f[m], dec[m])); v->rg[m] = g[m]; }
            v->ex.c = sk::lpCoef (exHz, sr); v->ex.s = 0.0;
            v->len = std::max (16, (int) (mx * 1.05 * sr));
            v->sign = rng.chance (0.5) ? 1.0 : -1.0;
            // 1.5: a contact is a force pulse of finite length (a Hann pulse), not an impulse: a soft or heavy contact lasts longer and
            // so excites the high modes less, which is what makes a sole soft or hard
            if (pulseMs > 0.0) { v->pulse = std::max (3, (int) (pulseMs * 0.001 * sr)); v->len += v->pulse; }
            v->amp = amp; v->delay = std::max (0, delay); v->lane = lane;
            return v;
        }

        // a gliding sine from f0 to f1
        template <size_t N>
        Voice* blipV (std::array<Voice, N>& a, double f0, double f1, double glideS, double tauS, double amp, int delay, int lane)
        {
            Voice* v = alloc (a);
            if (v == nullptr) return nullptr;
            v->kind = 2; v->f0 = f0; v->f1 = f1; v->glide = 1.0; v->gd = sk::timeCoef (glideS, sr);
            v->dec = sk::timeCoef (tauS, sr); v->att = std::max (1, (int) (0.001 * sr));
            v->len = std::max (16, (int) (tauS * 6.0 * sr));
            v->amp = amp; v->delay = std::max (0, delay); v->lane = lane;
            return v;
        }

        inline double recSmp (double pos) const
        {
            if (recLen <= 0 || pos < 0.0 || pos >= recLen - 1) return 0.0;
            const int i = (int) pos;
            const double f = pos - i;
            return mAudio[(size_t) i] + (mAudio[(size_t) i + 1] - mAudio[(size_t) i]) * f;
        }

        inline double runVoice (Voice& v)
        {
            if (v.delay > 0) { --v.delay; return 0.0; }
            const int n = v.n;
            double y = 0.0;
            switch (v.kind)
            {
                case 0:
                {
                    double env;
                    if (v.shape == 0) { v.env *= v.dec; env = v.env; }
                    else env = sk::sin01 ((double) n / (2.0 * v.len));
                    if (n < v.att) env *= (double) n / v.att;
                    double e = rng.bip() * env;
                    if (v.amHz > 0.0)
                    {
                        v.amPh += v.amHz / sr; if (v.amPh >= 1.0) v.amPh -= 1.0;
                        const double a = 0.5 + 0.5 * sk::sin01 (v.amPh);
                        e *= a * a;
                    }
                    if (v.sweep && (n & 15) == 0)
                        v.bp.bandpass (sr, v.f0 * std::pow (v.f1 / v.f0, (double) n / v.len), v.q);
                    y = v.bp.process (e);
                    if (v.mix2 > 0.0) y += v.mix2 * v.bp2.process (e);
                    break;
                }
                case 1:
                {
                    double x = n == 0 ? v.sign : 0.0;
                    if (v.pulse > 0) x = n < v.pulse ? v.sign * (0.5 - 0.5 * std::cos (sk::twoPi * (n + 0.5) / v.pulse)) * (2.0 / v.pulse) : 0.0;
                    const double e = v.ex.process (x);
                    for (int m = 0; m < v.nres; ++m) y += v.res[m].process (e) * v.rg[m];
                    if (v.mix2 > 0.0) { v.env *= v.dec; y += v.mix2 * v.bp2.process (rng.bip() * v.env); }
                    break;
                }
                case 2:
                {
                    v.glide *= v.gd;
                    v.env *= v.dec;
                    const double f = v.f1 + (v.f0 - v.f1) * v.glide;
                    v.ph += f / sr; if (v.ph >= 1.0) v.ph -= 1.0;
                    const double env = v.env * (n < v.att ? (double) n / v.att : 1.0);
                    y = sk::sin01 (v.ph) * env;
                    if (v.mix2 > 0.0) y += v.mix2 * v.bp2.process (rng.bip()) * env * env;
                    break;
                }
                default:
                {
                    const double u = (double) n / v.len;
                    const double fin = std::min (1.0, n / (0.0006 * sr));
                    const double fout = u < 0.65 ? 1.0 : 0.5 + 0.5 * std::cos (sk::pi * (u - 0.65) / 0.35);
                    y = recSmp (v.pos) * fin * fout;
                    v.pos += v.inc;
                    break;
                }
            }
            if (v.useLp) y = v.lp.process (y);
            y *= v.amp;
            if (++v.n >= v.len) v.on = false;
            return y;
        }

        //======================================================================
        void reseed()
        {
            uint32_t h = (uint32_t) seedParam * 2654435761u ^ 0x5bd1e995u;
            h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12;
            rng.seed (h | 1u);
            // the two feet are not the same: one is a little heavier, higher and later than the other
            const double a = rng.range (0.4, 1.0), b = rng.range (0.4, 1.0), c = rng.range(0.4, 1.0);
            const double s = rng.chance (0.5) ? 1.0 : -1.0;
            footLvl[0] = s * a;  footLvl[1] = -s * (0.5 + 0.5 * a);
            footPit[0] = -s * b; footPit[1] = s * (0.5 + 0.5 * b);
            footTime[0] = s * c; footTime[1] = -s * c;
            nextFoot = rng.chance (0.5) ? 1 : 0;
            // 1.5: this walker's habits: how often a step is firm, scuffed or crisp
            pers[0] = rng.range (0.4, 1.0); pers[1] = rng.range (0.1, 0.7); pers[2] = rng.range (0.1, 0.7);
            pack = 0.0; curVar = 0;
        }

        double gauss() { return sk::clampd ((rng.uni() + rng.uni() + rng.uni() + rng.uni() - 2.0) * 1.732, -2.2, 2.2); }
        int laneFor (int foot) { return foot * 4 + rng.below (4); }

        //======================================================================
        // One step. Returns the time to the next one in the walk (seconds).
        double startStep (double strength, int footOverride, double intervalHint)
        {
            const int foot = footOverride >= 0 ? footOverride : nextFoot;
            nextFoot = foot ^ 1;
            pack *= std::exp (-std::min (30.0, sinceStep) / 6.0);   // loose ground packs down under you and loosens again
            ++stepCount; lastFoot = foot; sinceStep = 0.0;
            {   // 1.5: firm, scuffed or crisp, by this walker's habits
                const double tot = pers[0] + pers[1] + pers[2];
                const double u = rng.uni() * tot;
                curVar = u < pers[0] ? 0 : (u < pers[0] + pers[1] ? 1 : 2);
            }
            const GaitDef& G = gaitTab (gait);

            double heelA = G.heel, toeA = G.toe, gap = G.gapMs * 0.001, f = G.force;
            bool drag = false;
            if (gait == gLimp)
            {
                if (foot == 0) { f *= 0.62; heelA *= 0.7; toeA *= 0.5; gap *= 1.3; }
                else f *= 1.12;
            }
            if (gait == gDrag && foot == 1) drag = true;

            const double g1 = gauss(), g2 = gauss(), g3 = gauss();
            const double level = 1.0 + lr * 0.35 * footLvl[foot];
            double pitch = (1.0 + lr * 0.10 * footPit[foot]) * (1.0 + 0.035 * stagger * g1);
            const double F = f * mass * strength * level * std::exp (0.28 * stagger * g2);
            gap *= (0.85 + 0.3 * w) * (1.0 + 0.3 * stagger * g3);
            gap = std::max(0.004, gap);
            lastForce = F; lastGap = gap;

            // the time to the next step of the walk
            double iv;
            if (intervalHint > 0.0) iv = intervalHint;
            else if (sync > 0) iv = syncBeats() * 60.0 / hostBpm;
            else iv = 60.0 / std::min (320.0, pace * G.paceMul);
            double asym = 1.0 + lr * 0.06 * footTime[foot];
            if (gait == gLimp) asym *= foot == 0 ? 0.78 : 1.22;
            if (gait == gDrag) asym *= foot == 1 ? 1.12 : 0.9;
            if (intervalHint <= 0.0 || sync == 0) iv *= asym;
            iv *= std::exp (0.09 * stagger * gauss());
            iv = std::max (0.12, iv);
            if (! inputHits) curInterval = iv;

            const int lane = laneFor (foot);
            const int d0 = sync > 0 && ! inputHits ? (int) (rng.uni() * stagger * 0.02 * sr) : 0;
            const int gapS = (int) (gap * sr);
            const int dHeel = d0 + (G.toeFirst ? gapS : 0), dToe = d0 + (G.toeFirst ? 0 : gapS);
            contact (true,  dHeel, F * heelA, pitch, foot, lane);
            contact (false, dToe,  F * toeA,  pitch, foot, lane);

            // later in the step: drag, lift
            if (drag) dragScuff (F, dToe + (int) (0.03 * sr), foot, pitch);
            lift (F, d0 + (int) (std::min (0.6, curInterval * 0.82) * sr), foot, lane, pitch);
            pack += 0.3 * (1.0 - pack) * std::min (1.0, F);
            // leather speaks as the weight rolls on
            const Shoe& S = shoeTab (footwear);
            const double creakP = S.creak * creakMult() * (0.4 + 0.6 * F);
            if (rng.chance (creakP)) creakV (F, dToe + (int) (rng.range (0.02, 0.12) * sr), lane);
            if (rng.chance (S.squeak * squeakMult() * (0.3 + 0.5 * F))) squeakV (F, dToe + (int) (rng.range (0.0, 0.1) * sr), lane, false);
            return iv;
        }

        double creakMult() const
        {
            if (surface == sWood) return 2.0;
            return surf().loose ? 0.4 : 1.0;
        }
        double squeakMult() const
        {
            if (surface == sTile) return 1.8;
            if (surface == sWood) return 1.3;
            if (surface == sSnow) return 0.4;
            return surf().loose ? 0.2 : 0.9;
        }

        //======================================================================
        void contact (bool heel, int delay, double a, double pitch, int foot, int lane)
        {
            const Surf& S = surf();
            const bool rec = recLen > 0 && recMix > 0.0;
            const double recK = rec ? recMix : 0.0;
            if (rec) playRecorded (heel, delay, a, pitch, lane);
            // a scuffed step drags the sole in before it lands
            if (curVar == 1 && heel)
                noiseV (voices, rng.range (900.0, 2500.0), 0.8, 0.02, 0.006, 0.07, a * 0.3 * shoeAmt * (S.loose ? 0.5 : 1.0), std::max (0, delay - (int) (0.012 * sr)), lane);
            thump (heel, delay, a * (1.0 - 0.8 * recK), pitch, lane);
            footwearContact (heel, delay, a * (1.0 - recK), pitch, foot, lane);
            if (S.loose) looseContact (heel, delay, a, pitch, foot, lane);
            else hardContact (heel, delay, a * (1.0 - 0.5 * recK), pitch, foot, lane);
            // a crisp step lands twice, a hair apart (the heel rocks)
            if (curVar == 2 && ! S.loose)
                hardContact (heel, delay + (int) (rng.range (0.003, 0.009) * sr), a * 0.3, pitch * rng.range (1.02, 1.08), foot, lane);
            splash (heel, delay, a, lane);
        }

        // 1.5: how long a contact lasts (ms): a Hertz contact, T ~ m^0.4 v^-0.2, longer on soft shoes and soft ground
        double contactMs (bool heel, double a, double surfScale) const
        {
            static const double shoeMs[kNumFootwear] = { 2.2, 1.4, 0.5, 0.35, 1.0, 0.6 };
            static const double surfK[kNumSurfaces] = { 1.4, 1.4, 1.5, 1.4, 1.5, 1.5, 0.75, 1.2, 0.7, 0.7, 0.8, 0.75 };
            const double vk = curVar == 1 ? 1.5 : (curVar == 2 ? 0.65 : 1.0);
            return shoeMs[footwear] * surfK[surface] * surfScale * vk * std::pow (std::max (0.4, mass), 0.4) * std::pow (std::max (0.15, a), -0.2) * (heel ? 1.0 : 0.8);
        }

        void playRecorded (bool heel, int delay, double a, double pitch, int lane)
        {
            Voice* v = alloc (voices);
            if (v == nullptr) return;
            v->kind = 3; v->lane = lane; v->delay = delay;
            v->pos = recOnset;
            v->inc = pitch * (1.12 - 0.22 * w) * rng.range (0.97, 1.03) * (heel ? 1.0 : 1.1);
            const double maxLen = heel ? 0.9 : 0.18;
            const double avail = (recLen - 2 - recOnset) / v->inc;
            v->len = std::max (64, (int) std::min (maxLen * sr, avail));
            v->amp = a * recMix * recNorm * (heel ? 2.7 : 1.8);
        }

        // ---- layer 1: the body on the ground ----
        void thump (bool heel, int delay, double a, double pitch, int lane)
        {
            const Surf& S = surf();
            const double amp = a * S.thumpAmt * bodyAmt * S.level * (heel ? 1.0 : 0.6);
            if (amp < 1.0e-5) return;
            const double fT = S.thumpHz * (1.25 - 0.55 * w) * pitch * (heel ? 1.0 : 1.22) * rng.range (0.94, 1.06);
            const double tau = S.thumpMs * 0.001 * (0.8 + 0.6 * w) * (heel ? 1.0 : 0.7) * rng.range (0.85, 1.15);
            Voice* v = blipV (voices, fT * 1.7, fT, 0.02, tau, amp * 0.9, delay, lane);
            if (v == nullptr) return;
            v->mix2 = 0.5; v->bp2.bandpass (sr, fT * 2.4, 0.8);
        }

        // ---- layer 2: the footwear ----
        void footwearContact (bool heel, int delay, double a, double pitch, int foot, int lane)
        {
            if (a < 1.0e-5) return;
            const Surf& S = surf();
            const Shoe& H = shoeTab (footwear);
            const double soft = S.loose ? 0.35 : 0.5;

            // click
            {
                const double f = std::exp (std::log (H.f0) + (std::log (H.f1) - std::log (H.f0)) * rng.uni()) * pitch * (heel ? 0.9 : 1.1);
                const double tau = H.ms * 0.001 * (heel ? 1.0 : 0.8) * rng.range (0.8, 1.25);
                Voice* v = noiseV (voices, f, H.q, tau, 0.0002, tau * 6.0, a * H.amt * shoeAmt * soft * (heel ? 1.0 : 0.7) * 0.7, delay, lane);
                if (v != nullptr) { v->useLp = true; v->lp.c = sk::lpCoef (H.lp, sr); }
            }
            // knock
            {
                const double fk = H.knockHz * pitch * (1.2 - 0.3 * w) * rng.range (0.9, 1.12);
                const double dk = H.knockMs * 0.001 * rng.range (0.8, 1.2);
                const double f[1] = { fk }, d[1] = { dk }, g[1] = { 1.0 };
                modalV (voices, delay, lane, a * H.knockAmt * shoeAmt * 0.4 * (S.loose ? 0.6 : 0.5) * (heel ? 1.0 : 0.7), 1, f, d, g, 2500.0, contactMs (heel, a, 1.0) * 1.2);
            // 1.5: a second layer under the click, by the step's variant: a dull thud when scuffed, a bright tick when crisp
            if (curVar == 1) noiseV (voices, rng.range (250.0, 500.0), 0.8, 0.02, 0.002, 0.08, a * 0.35 * H.amt * shoeAmt, delay, lane);
            else if (curVar == 2) noiseV (voices, rng.range (5000.0, 8000.0), 2.0, 0.0015, 0.0001, 0.01, a * 0.25 * H.amt * shoeAmt * H.bright, delay, lane);
            }
            // hobnails: a few bright ticks, hard ground rings them
            if (H.nails)
            {
                const int k = 5 + rng.below (5);
                for (int i = 0; i < k; ++i)
                {
                    const double f[1] = { rng.range (3500.0, 7000.0) }, d[1] = { rng.range (0.004, 0.009) }, g[1] = { 1.0 };
                    modalV (voices, delay + (int) (rng.uni() * 0.009 * sr), lane, a * 0.38 * shoeAmt * (S.loose ? 0.7 : 1.0), 1, f, d, g, 9000.0);
                }
            }
            // plate armour: a clank and a little jingle
            if (H.plate)
            {
                static const double ratio[6] = { 1.0, 1.53, 2.31, 3.17, 4.4, 5.9 };
                static const double gn[6] = { 1.0, 0.8, 0.7, 0.5, 0.4, 0.3 };
                static const double dc[6] = { 0.2, 0.14, 0.1, 0.07, 0.05, 0.035 };
                double f[6], d[6];
                const double base = 540.0 * pitch * rng.range (0.9, 1.15) * (1.2 - 0.35 * w);
                for (int m = 0; m < 6; ++m) { f[m] = base * ratio[m] * rng.range (0.98, 1.03); d[m] = dc[m] * rng.range (0.8, 1.2); }
                modalV (voices, delay, lane, a * 0.06 * shoeAmt * (S.loose ? 0.5 : 1.0) * (heel ? 1.0 : 0.6), 6, f, d, gn, 3500.0 + 5000.0 * H.bright);
                if (heel || rng.chance (0.5))
                {
                    const int nj = 3 + rng.below (5);
                    for (int i = 0; i < nj; ++i)
                    {
                        const double f0 = rng.range (2800.0, 7200.0);
                        const double ff[2] = { f0, f0 * 1.7 }, dd[2] = { rng.range (0.02, 0.06), rng.range (0.012, 0.035) }, gg[2] = { 1.0, 0.6 };
                        modalV (voices, delay + (int) (rng.range (0.008, 0.16) * sr), lane, a * rng.range (0.03, 0.08) * shoeAmt, 2, ff, dd, gg, 9000.0);
                    }
                    // the plates shifting on the straps
                    noiseV (voices, rng.range (1500.0, 4000.0), 1.2, 0.03, 0.003, 0.12, a * 0.06 * shoeAmt, delay + (int) (rng.range (0.0, 0.05) * sr), lane);
                }
            }
            footwearExtra (heel, delay, a, pitch, lane);
        }

        // 1.4: what makes each footwear itself (the click and knock above are only the base).
        void footwearExtra (bool heel, int delay, double a, double pitch, int lane)
        {
            const Surf& S = surf();
            const double hard = S.loose ? 0.4 : 1.0;
            switch (footwear)
            {
                case fBarefoot:   // skin: a soft slap, and the toes patting down
                    noiseV (voices, rng.range (500.0, 1100.0), 0.7, heel ? 0.012 : 0.009, 0.0006, 0.06, a * 0.55 * shoeAmt * (S.loose ? 0.6 : 1.0), delay, lane);
                    if (! heel) noiseV (voices, rng.range (1800.0, 3200.0), 0.9, 0.006, 0.0004, 0.03, a * 0.12 * shoeAmt, delay + (int) (rng.range (0.004, 0.012) * sr), lane);
                    break;
                case fSoft:       // felt and cloth: a dull scuff, now and then a rustle after the step
                    noiseV (voices, rng.range (350.0, 800.0), 0.8, 0.02, 0.002, 0.07, a * 0.35 * shoeAmt, delay, lane);
                    if (rng.chance (0.5)) noiseV (voices, rng.range (3000.0, 6000.0), 0.6, 0.05, 0.01, 0.15, a * 0.05 * shoeAmt, delay + (int) (rng.range (0.03, 0.1) * sr), lane);
                    break;
                case fLeather:    // a hard heel crack; the sole creases on the toe
                    if (heel) noiseV (voices, rng.range (3200.0, 5200.0), 2.0, 0.0012, 0.00005, 0.006, a * 0.9 * shoeAmt * (S.loose ? 0.8 : 1.0), delay, lane);
                    else      noiseV (voices, rng.range (1200.0, 2200.0), 1.2, 0.01, 0.0004, 0.05, a * 0.25 * shoeAmt, delay + (int) (rng.range (0.0, 0.012) * sr), lane);
                    break;
                case fHobnail:    // nails scraping off the toe, and a heavy chink
                {
                    if (! heel) noiseV (voices, rng.range (4000.0, 8000.0), 2.5, 0.02, 0.001, 0.07, a * 0.18 * shoeAmt * hard, delay + (int) (rng.range (0.01, 0.04) * sr), lane);
                    const double f[2] = { rng.range (900.0, 1400.0), rng.range (2100.0, 3200.0) }, d[2] = { 0.05, 0.035 }, g[2] = { 1.0, 0.6 };
                    modalV (voices, delay, lane, a * 0.34 * shoeAmt * (S.loose ? 0.7 : 1.0), 2, f, d, g, 6000.0);
                    break;
                }
                case fSandal:     // the flap: the sole slaps back against the foot a moment later
                {
                    const int fl = delay + (int) (rng.range (0.07, 0.13) * sr);
                    noiseV (voices, rng.range (1400.0, 2600.0), 0.9, 0.014, 0.0004, 0.06, a * 1.0 * shoeAmt, fl, lane);
                    noiseV (voices, rng.range (600.0, 1100.0), 0.8, 0.025, 0.001, 0.08, a * 0.6 * shoeAmt, fl, lane);
                    break;
                }
                default:          // plate armour: a deep gong of the breastplate and a longer rattle
                {
                    const double f[3] = { rng.range (170.0, 260.0) * pitch, rng.range (330.0, 480.0) * pitch, rng.range (620.0, 900.0) * pitch }, d[3] = { 0.3, 0.2, 0.14 }, g[3] = { 1.0, 0.7, 0.5 };
                    modalV (voices, delay, lane, a * 0.12 * shoeAmt * (S.loose ? 0.6 : 1.0), 3, f, d, g, 2500.0);
                    const int nr = 4 + rng.below (6);
                    for (int i = 0; i < nr; ++i)
                        noiseV (voices, rng.range (2500.0, 6500.0), 2.0, 0.015, 0.0008, 0.05, a * rng.range (0.02, 0.05) * shoeAmt, delay + (int) (rng.range (0.02, 0.3) * sr), lane);
                    break;
                }
            }
        }

        void squeakV (double a, int delay, int lane, bool snow)
        {
            const double f0 = snow ? rng.range (2400.0, 4800.0) : rng.range (1400.0, 3200.0);
            Voice* v = noiseV (voices, f0, 16.0, 1.0, 0.006, rng.range (0.04, 0.11), a * 0.22, delay, lane);
            if (v == nullptr) return;
            v->shape = 1; v->sweep = true; v->f0 = f0; v->f1 = f0 * rng.range (0.8, 1.5); v->q = 16.0;
            v->amHz = rng.range (45.0, 110.0);
        }

        void creakV (double a, int delay, int lane)
        {
            const double f0 = rng.range (280.0, 650.0);
            Voice* v = noiseV (voices, f0, 8.0, 1.0, 0.01, rng.range (0.15, 0.3), a * 0.2, delay, lane);
            if (v == nullptr) return;
            v->shape = 1; v->sweep = true; v->f0 = f0; v->f1 = f0 * rng.range (0.7, 1.4); v->q = 8.0;
            v->amHz = rng.range (22.0, 38.0);
        }

        // ---- layer 3, hard ground: a few damped inharmonic modes and a short tail ----
        void hardContact (bool heel, int delay, double a, double pitch, int foot, int lane)
        {
            const Surf& S = surf();
            const Shoe& H = shoeTab (footwear);
            const double amp = a * S.mAmt * texAmt * S.level * (heel ? 1.0 : 0.85);
            if (amp < 1.0e-5) return;
            const double bright = H.bright;
            // stone, cobbles and metal are never quite the same twice
            const double vary = (surface == sCobbles ? 0.22 : (surface == sStone ? 0.08 : 0.04));
            const double base = S.mBase * pitch * (1.18 - 0.3 * w) * std::exp (vary * (rng.uni() * 2.0 - 1.0));
            double f[6], d[6], g[6];
            const double morph = 1.0 + 0.035 * gauss();   // 1.5: the plank or slab never rings with exactly the same stretch twice
            for (int m = 0; m < 6; ++m)
            {
                f[m] = base * std::pow (S.mRatio[m], morph) * rng.range (0.97, 1.03);
                d[m] = S.mDecay * (1.0 - 0.45 * wet) * (heel ? 1.0 : 0.8) * rng.range (0.8, 1.3) / (1.0 + 0.4 * m);
                g[m] = S.mGain[m] * std::pow (bright, 0.55 * m);
            }
            modalV (voices, delay, lane, amp, 6, f, d, g, 1500.0 + 9000.0 * bright, contactMs (heel, a, 1.0));
            // the surface's own short tail (no room)
            if (S.tailAmt > 0.0)
            {
                const double tau = S.tailMs * 0.001 / 3.0 * (1.0 - 0.3 * wet);
                noiseV (voices, S.tailHz * rng.range (0.8, 1.25), 0.8, tau, 0.002, tau * 6.0, amp * S.tailAmt * 0.8, delay, lane);
            }
            // loose bars rattle, stones scuff
            if (S.rattle > 0.0)
            {
                const int k = 1 + rng.below (4);
                for (int i = 0; i < k; ++i)
                {
                    const double ff[1] = { rng.range (1500.0, 5000.0) }, dd[1] = { rng.range (0.01, 0.025) }, gg[1] = { 1.0 };
                    modalV (voices, delay + (int) (rng.range (0.005, 0.07) * sr), lane, amp * 0.12 * S.rattle * rng.range (0.4, 1.0), 1, ff, dd, gg, 8000.0);
                }
            }
            if (S.grit > 0.0)
                startStream (0, lane, delay, 0.05 + 0.04 * rng.uni(), S.grit * (0.5 + w), 0.1, a * 0.12 * texAmt, pitch);
        }

        // ---- layer 3, loose ground: a stream of tiny contacts ----
        void looseContact (bool heel, int delay, double a, double pitch, int foot, int lane)
        {
            const Surf& S = surf();
            const double amp = a * S.gAmp * texAmt * S.level * (heel ? 1.0 : 0.8);
            if (amp < 1.0e-5) return;
            const double dur = S.durMs * 0.001 * (0.7 + 0.6 * w) * (heel ? 1.0 : 0.7) * rng.range (0.85, 1.15);
            // 1.5: the harder you step, the more ground is crushed (more grains); ground you have just packed crunches brighter and denser
            const double peak = S.rate * (0.5 + 1.0 * w) * rng.range (0.85, 1.15) * std::pow (sk::clampd (a / 0.7, 0.3, 2.0), 0.6) * (1.0 + 0.25 * pack);
            if (surface == sMud)
            {
                startStream (3, lane, delay, dur, peak, 0.1, amp, pitch);
                // the squelch as the foot goes in
                const double f0 = rng.range (120.0, 220.0) * pitch;
                Voice* v = noiseV (voices, f0, 3.5, 1.0, 0.004, rng.range (0.07, 0.15), a * 0.9 * texAmt * (heel ? 1.0 : 0.6), delay, lane);
                if (v != nullptr) { v->shape = 1; v->sweep = true; v->f0 = f0; v->f1 = rng.range (500.0, 900.0); v->q = 3.5; v->amHz = rng.range (14.0, 24.0); }
                return;
            }
            startStream (0, lane, delay, dur, peak, S.att, amp, pitch * (1.0 + 0.08 * pack));
            if (S.hiss > 0.0)
            {
                const double tau = dur * 0.35;
                noiseV (voices, S.hissHz * rng.range (0.8, 1.2) * (1.0 - 0.3 * wet), 0.7, tau, dur * 0.12, dur * 1.4, a * S.hiss * texAmt * 0.5 * S.level, delay, lane);
            }
            if (surface == sSnow && rng.chance (heel ? 0.3 : 0.2)) squeakV (a * 1.2, delay + (int) (rng.range (0.02, 0.12) * sr), lane, true);
        }

        void startStream (int kind, int lane, int delay, double dur, double peak, double att, double amp, double pitch)
        {
            for (auto& s : streams)
                if (! s.on)
                {
                    s.on = true; s.kind = kind; s.lane = lane; s.delay = delay; s.t = 0.0; s.dur = dur; s.peak = peak; s.att = att; s.amp = amp; s.pitch = pitch;
                    return;
                }
        }

        // ---- wetness: slosh, plop and drips ----
        void splash (bool heel, int delay, double a, int lane)
        {
            if (wet < 0.01 || ! rng.chance (std::min (1.0, wet * 1.4) * (heel ? 1.0 : 0.7))) return;
            noiseV (voices, rng.range (500.0, 1800.0), 0.9, rng.range (0.03, 0.07), 0.003, 0.25, a * 0.5 * wet, delay + (int) (rng.uni() * 0.01 * sr), lane);
            const double f1 = rng.range (300.0, 700.0);
            blipV (voices, f1 * 0.5, f1, 0.02, 0.04, a * 0.35 * wet, delay, lane);
            startStream (1, lane, delay + (int) (0.01 * sr), rng.range (0.15, 0.3), 70.0 + 120.0 * wet, 0.15, a * 0.5 * wet, 1.0);
        }

        // ---- the foot leaves again ----
        void lift (double a, int delay, int foot, int lane, double pitch)
        {
            const Shoe& H = shoeTab (footwear);
            if (surface == sMud)
            {
                const double f0 = rng.range (150.0, 260.0);
                Voice* v = noiseV (voices, f0, 3.0, 1.0, 0.01, rng.range (0.14, 0.26), a * 0.8 * texAmt, delay, lane);
                if (v != nullptr) { v->shape = 1; v->sweep = true; v->f0 = f0; v->f1 = f0 * rng.range (2.5, 4.0); v->q = 3.0; v->amHz = rng.range (16.0, 30.0); }
                startStream (3, lane, delay, 0.18, 100.0, 0.2, a * 0.7 * texAmt, pitch);
            }
            if (H.flop)
                noiseV (voices, rng.range (2400.0, 3400.0), 1.0, 0.008, 0.001, 0.05, a * 0.5 * shoeAmt * (surf().loose ? 0.4 : 1.0), delay, lane);
            debris (a, delay, lane, pitch);
            // wet ground lets go with a suck and a plip
            if (wet > 0.25 && surface != sMud && rng.chance (wet))
            {
                const double f0 = rng.range (180.0, 320.0);
                Voice* v = noiseV (voices, f0, 3.0, 1.0, 0.006, rng.range (0.08, 0.16), a * 0.5 * wet * texAmt, delay, lane);
                if (v != nullptr) { v->shape = 1; v->sweep = true; v->f0 = f0; v->f1 = f0 * rng.range (2.2, 3.5); v->q = 3.0; v->amHz = rng.range (16.0, 28.0); }
                blipV (voices, f0 * 1.6, f0 * 3.8, 0.04, 0.03, a * 0.25 * wet, delay + (int) (rng.range (0.05, 0.12) * sr), lane);
            }
        }

        // 1.5: what the foot throws as it leaves. Loose ground: a flick of grains. Hard ground: a pebble skitters, bouncing with the
        // gaps shrinking by a restitution of about 0.6 (a ball bouncing).
        void debris (double a, int delay, int lane, double pitch)
        {
            const Surf& S = surf();
            if (S.loose)
            {
                // (heavy and bare feet dig and fling it; a sole that slips over the top does not)
                if (surface != sMud && (footwear == fHobnail || footwear == fPlate || footwear == fBarefoot)) startStream (0, lane, delay, 0.1 + 0.06 * rng.uni(), S.rate * 0.6, 0.15, a * S.gAmp * 0.22 * texAmt * S.level, pitch * 1.15);
                return;
            }
            if (surface == sWood || surface == sPlate || ! rng.chance (0.55)) return;
            const int nb = 3 + rng.below (3);
            double gap = rng.range (0.025, 0.06), t = rng.range (0.0, 0.03), amp = a * rng.range (0.05, 0.1) * texAmt;
            const double f = rng.range (2600.0, 6500.0);
            for (int k = 0; k < nb; ++k)
            {
                const double ff[1] = { f * rng.range (0.9, 1.1) }, dd[1] = { rng.range (0.003, 0.007) }, gg[1] = { 1.0 };
                modalV (voices, delay + (int) (t * sr), lane, amp, 1, ff, dd, gg, 9000.0);
                t += gap; gap *= 0.6; amp *= 0.7;
            }
        }

        void dragScuff (double a, int delay, int foot, double pitch)
        {
            const int lane = laneFor (foot);
            const Surf& S = surf();
            if (S.loose)
                startStream (0, lane, delay, 0.2, S.rate * 0.6, 0.3, a * S.gAmp * 0.6 * texAmt * S.level, pitch);
            noiseV (voices, rng.range (1800.0, 3500.0), 0.8, 0.04, 0.008, 0.12, a * 0.3 * shoeAmt * (S.loose ? 0.5 : 1.0), delay, lane);
        }

        //======================================================================
        // Control rate: streams of grains, the pans.
        void control()
        {
            const double dt = kCtl / sr;
            for (auto& s : streams)
            {
                if (! s.on) continue;
                if (s.delay > 0) { s.delay -= kCtl; continue; }
                s.t += dt;
                if (s.t > s.dur) { s.on = false; continue; }
                const double u = s.t / s.dur;
                const double shape = u < s.att ? u / s.att : std::exp (-(u - s.att) / (1.0 - s.att) * 3.0);
                const double lambda = std::min (30.0, s.peak * shape * dt);
                int n = 0;
                const double L = std::exp (-lambda);
                double p = rng.uni();
                while (p > L && n < 40) { ++n; p *= rng.uni(); }
                for (int k = 0; k < n; ++k) spawnGrain (s, shape, rng.below (kCtl));
            }

            // the pans (dist and width move them; smoothed so nothing jumps)
            if (dg < 0.0) { dg = dgTarget; }
            distS += (dist - distS) * 0.2;
            dgTarget = 1.0 / (1.0 + 2.2 * distS);
            const double cut = 17000.0 * std::pow(0.08, distS);
            for (auto& l : lp) l.c = sk::lpCoef (cut, sr);
            for (auto& l : lp2) l.c = lp[0].c;
            if (panDirty)
            {
                panDirty = false;
                for (int l = 0; l < NL; ++l)
                {
                    const int foot = l / 4, sub = l % 4;
                    const double base = (foot ? 1.0 : -1.0) * 0.8 * width * (1.0 - 0.55 * dist);
                    const double pan = sk::clampd (base + (sub - 1.5) * 0.1 * (0.4 + width), -1.0, 1.0);
                    spatial.placePan (lanePanT[(size_t) l], pan * 1.4, 0.0, pan);
                }
            }
            const double k = panSnap ? 1.0 : 0.15;
            for (int l = 0; l < NL; ++l) sk::approach (lanePan[(size_t) l], lanePanT[(size_t) l], k, bus.n > 0 ? bus.n : 2);
            panSnap = false;
            // keep tiny numbers out of the filters
            for (auto& l : lp) if (std::abs (l.s) < 1.0e-18) l.s = 0.0;
            for (auto& l : lp2) if (std::abs (l.s) < 1.0e-18) l.s = 0.0;
        }

        void spawnGrain (const Stream& s, double shape, int delay)
        {
            const Surf& S = surf();
            const double u = rng.uni();
            const double sizeF = (1.12 - 0.25 * w) * s.pitch;
            const double wetDull = 1.0 - 0.35 * wet;
            auto logRand = [&] (double lo, double hi) { return std::exp (std::log (lo) + (std::log (hi) - std::log (lo)) * rng.uni()); };

            if (s.kind == 1)   // a drip
            {
                const double f1 = rng.range (1500.0, 4500.0);
                const double tau = rng.range (0.006, 0.02);
                blipV (grains, f1 * rng.range (0.6, 0.85), f1, tau * 0.7, tau, s.amp * std::pow (u, 1.8) * 0.6, delay, s.lane);
                return;
            }
            if (s.kind == 3)   // a mud bubble
            {
                const double f1 = rng.range (180.0, 700.0) * s.pitch;
                const double tau = rng.range (0.012, 0.035);
                blipV (grains, f1 * 0.55, f1, tau * 1.2, tau, s.amp * std::pow (u, 1.6) * 0.9, delay, s.lane);
                return;
            }

            const double amp = s.amp * std::pow (u, 2.6) * (0.35 + 0.65 * shape);
            // a bit of your recording instead
            if (recLen > 0 && nGood > 0 && S.loose && rng.chance (recMix * 0.8))
            {
                Voice* v = alloc (grains);
                if (v == nullptr) return;
                v->kind = 3; v->lane = s.lane; v->delay = delay;
                v->len = std::max (32, (int) (rng.range (0.008, 0.04) * sr));
                v->inc = (1.15 - 0.25 * w) * rng.range (0.85, 1.15) * s.pitch;
                v->pos = good[(size_t) rng.below (nGood)] + rng.range (0.0, 0.004) * sr;
                if (v->pos + v->len * v->inc >= recLen - 2) v->pos = std::max (0.0, recLen - 2 - v->len * v->inc);
                v->amp = amp * recNorm * 2.4;
                return;
            }
            if (! S.loose)   // grit under a hard step
            {
                const double f = logRand (2500.0, 9000.0);
                const double tau = rng.range (0.0008, 0.003);
                noiseV (grains, f, 2.5, tau, 0.0001, tau * 6.0, amp * 2.0, delay, s.lane);
                return;
            }

            // a blade of grass swishing
            if (S.blade > 0.0 && rng.chance (S.blade))
            {
                const double f0 = logRand (2000.0, 5500.0) * sizeF * wetDull;
                Voice* v = noiseV (grains, f0, 2.5, 1.0, 0.002, rng.range (0.012, 0.05), amp * 1.2, delay, s.lane);
                if (v != nullptr) { v->shape = 1; v->sweep = true; v->f0 = f0; v->f1 = f0 * rng.range (0.7, 1.4); v->q = 2.5; }
                return;
            }
            double f, q, decMs;
            if (S.clack > 0.0 && rng.chance (S.clack))   // a stone knocking another
            {
                f = rng.range (500.0, 1500.0) * sizeF; q = 2.0; decMs = rng.range (6.0, 12.0);
            }
            else
            {
                f = logRand (S.gLo, S.gHi) * sizeF * wetDull; q = rng.range (S.qLo, S.qHi); decMs = rng.range (S.decLo, S.decHi);
            }
            const double tau = decMs * 0.001;
            noiseV (grains, f, q, tau, 0.0001, tau * 5.5, amp * 1.8, delay, s.lane);
        }

        //======================================================================
        double sr = 48000.0;
        sk::Rng rng;
        int seedParam = -1;
        std::array<float, kNumParams> last = [] { std::array<float, kNumParams> a {}; a.fill (-1.0e30f); return a; }();
        bool dirty = true, panDirty = true, panSnap = true, lastGo = false, pendingStep = false;

        // settings
        int surface = 0, footwear = 2, gait = 0, sync = 0;
        bool inputHits = false, walkOn = false;
        double w = 0.5, mass = 1.0, pace = 105, stagger = 0.35, lr = 0.4, wet = 0, dist = 0.1;
        double bodyAmt = 1, shoeAmt = 1, texAmt = 1, hitThr = 0.1, recMix = 1.0, width = 0.6, dryTarget = 0.0, outGain = 1.0;

        // transport and the walk
        double hostBpm = 120.0, ppqNow = 0.0;
        bool playing = false, wasWalking = false;
        int walkTimer = 0, nextFoot = 0, holdoff = 0, ctl = 0;
        long lastIdx = -1000000;
        double curInterval = 0.55, hitEst = 0.55;
        int sinceHitSamples = 1 << 30;
        double footLvl[2] = { 0.5, -0.5 }, footPit[2] = { -0.5, 0.5 }, footTime[2] = { 0.5, -0.5 };
        int stepCount = 0, lastFoot = 0;
        double lastForce = 0, lastGap = 0.05, sinceStep = 99.0, lvl = 0.0;
        double pers[3] = { 0.7, 0.4, 0.4 }, pack = 0.0;
        int curVar = 0;

        std::array<Voice, 56> voices {};
        std::array<Voice, 200> grains {};
        std::array<Stream, 16> streams {};

        sk::Env fastEnv, slowEnv;
        sk::Fdn8 reverb;
        sk::Spatial spatial;
        sk::Bus bus;
        sk::Limiter limiter;
        std::array<sk::Pan, NL> lanePan {}, lanePanT {};
        std::array<sk::Lp1, sk::MaxV> lp {}, lp2 {};
        std::array<sk::Biquad, sk::MaxV> hp {};
        double dg = -1.0, dgTarget = 1.0, distS = 0.1, dryS = -1.0, outS = -1.0;

        // your footstep recording
        std::vector<float> mAudio, mMeta;
        int cap = 600000, recLen = 0, recOnset = 0, nGood = 0;
        double recNorm = 1.0;
        std::array<int, 2600> good {};
    };
}
