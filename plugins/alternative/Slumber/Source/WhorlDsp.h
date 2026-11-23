#pragma once

// Whorl DSP (plain C++, no JUCE): a stereo multi-effect with a lot of built-in modulation.
//
//   In -> Pitch -> [Delay (ping-pong, with Pitch and drive in its loop)] -> Reverb (Hall / Gated) -> Mod (Chorus / Flanger)
//      -> Colour (DJ filter) -> Mix (Blend / Add)       Texture: a grainy rumble or white noise that follows your playing
//
// Every front control is bipolar: the centre is off and each side is a different character (Delay: clean / distorted,
// Reverb: Hall / Gated, Pitch: octave up / down, Mod: Chorus / Flanger, Texture: granular / white noise, Color: low-pass /
// high-pass, Motion: sample and hold / LFO). Freeze holds the delay and the reverb. The delay time is always a
// tempo division (the host's tempo, or Free Tempo) and slides into a new time like a tape.
//
// Modulation: two LFOs (seven shapes, Hz or tempo-synced), an envelope follower, a clocked random source and Motion
// (fixed routes, as the original); LFO 1, LFO 2, the envelope and the random source reach eight destinations
// through a 4 x 8 matrix (WhorlParams.h). Latency 0. Written fresh for the kit from a description of the controls
// of a hardware module; nothing of its firmware or look is used.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "WhorlParams.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <vector>

namespace whl
{
    namespace detail
    {
        struct Sm
        {
            double v = 0.0, c = 0.0;
            void set (double sr, double ms) { c = std::exp (-1.0 / (std::max (ms, 0.01) * 0.001 * sr)); }
            void snap (double x) { v = x; }
            inline double next (double t) { v = t + c * (v - t); return v; }
        };

        // zero-delay-feedback state-variable filter
        struct Svf
        {
            double ic1 = 0.0, ic2 = 0.0;
            void reset() { ic1 = ic2 = 0.0; }
            inline void run (double x, double g, double k, double& lp, double& hp)
            {
                const double a1 = 1.0 / (1.0 + g * (g + k)), a2 = g * a1, a3 = g * a2;
                const double v3 = x - ic2;
                const double v1 = a1 * ic1 + a2 * v3;
                const double v2 = ic2 + a2 * ic1 + a3 * v3;
                ic1 = 2.0 * v1 - ic1; ic2 = 2.0 * v2 - ic2;
                lp = v2; hp = x - k * v1 - v2;
            }
        };

        // An octave shifter: four taps of a delay line sweeping at (1 - ratio) samples per sample, a quarter of a sweep
        // apart and crossfaded by raised cosines that add up to a constant (a pure tone still beats a little with two taps;
        // with four the beating is shallow).
        struct Shifter
        {
            sk::Ring ring;
            double ph = 0.0, win = 2048.0;
            void init (double sr) { win = 0.08 * sr; ring.init ((int) win + 16); ph = 0.0; }
            void clear() { ring.clear(); ph = 0.0; }
            inline double process (double x, double ratio)
            {
                ring.push (x);
                ph += (1.0 - ratio) / win;
                ph -= std::floor (ph);
                double y = 0.0;
                for (int k = 0; k < 4; ++k)
                {
                    double p = ph + 0.25 * k; p -= std::floor (p);
                    y += ring.read (2.0 + p * win) * (0.5 - 0.5 * std::cos (6.283185307179586 * p));
                }
                return y * 0.5;
            }
        };

        // Texture: grains of low-passed noise (the rumble) and white noise, one voice per side
        struct TexGen
        {
            struct Grain { double t = 0, len = 1, amp = 0, a = 0, b = 0, c = 0.99; };
            sk::Rng rng;
            std::array<Grain, 6> grains {};
            sk::Biquad hpRumble, hpWhite;
            double sr = 48000.0;
            void init (double sampleRate, uint32_t seed)
            {
                sr = sampleRate; rng.seed (seed);
                for (auto& g : grains) { respawn (g); g.t = g.len * rng.uni(); }
                hpRumble.highpass (sr, 55.0, 0.7071);
                hpWhite.highpass (sr, 1200.0, 0.7071);
            }
            void respawn (Grain& g)
            {
                g.len = sr * rng.range (0.09, 0.32);
                g.t = 0.0;
                g.amp = rng.range (0.35, 1.0);
                g.c = sk::lpCoef (rng.range (70.0, 240.0), sr);
            }
            inline double rumble()
            {
                double s = 0.0;
                for (auto& g : grains)
                {
                    const double u = g.t / g.len;
                    const double s1 = sk::sin01 (0.5 * u);
                    const double env = s1 * s1;
                    const double n = rng.bip();
                    g.a = g.c * g.a + (1.0 - g.c) * n;
                    g.b = g.c * g.b + (1.0 - g.c) * g.a;
                    s += g.b * env * g.amp;
                    if (++g.t >= g.len) respawn (g);
                }
                return hpRumble.process (s) * 11.0;
            }
            inline double white() { return hpWhite.process (rng.bip() * 0.35); }
        };
    }

    class Dsp
    {
    public:
        static constexpr int kCtl = 16;
        static constexpr double kDelaySeconds = 10.5;

        struct View
        {
            float inLevel = 0, outLevel = 0, echoLevel = 0, reverbLevel = 0, texLevel = 0;
            std::array<float, kSources> src {};      // each source now (-1..1; the envelope 0..1)
            float motion = 0;                        // Motion's main value now (-1..1)
            std::array<float, kDests> mod {};        // what the matrix adds to each destination now (-1..1)
            float delayMs = 0, bpm = 120;
            float gate = 0, freeze = 0, colorHz = 0;
            float delayEff = 0, reverbEff = 0, pitchEff = 0, modEff = 0, texEff = 0, colorEff = 0, mixEff = 0, timeIdx = 0;
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            const int cap = (int) (kDelaySeconds * sr) + 16;
            for (auto& r : dl) r.init (cap);
            for (auto& r : chor) r.init ((int) (0.05 * sr));
            for (auto& s : shA) s.init (sr);
            for (auto& s : shB) s.init (sr);
            fdn.prepare (sr, 2.5, 7717u);
            for (int c = 0; c < 2; ++c) tex[c].init (sr, 0xC0FFEEu + (uint32_t) c * 77u);
            const std::array<detail::Sm*, 10> ss = { &sMix, &sSend, &sFb, &sDist, &sRvb, &sPitA, &sPitB, &sMod, &sTex, &sOut };
            for (auto* s : ss) s->set (sr, 18.0);
            sFreeze.set (sr, 60.0); sColor.set (sr, 25.0); sMotionD.set (sr, 30.0);
            tSlew = sk::timeCoef (0.12, sr);
            gAtk = 1.0 - sk::timeCoef (0.0015, sr); gRel = 1.0 - sk::timeCoef (0.035, sr);
            texAtk = 1.0 - sk::timeCoef (0.03, sr); texRel = 1.0 - sk::timeCoef (0.4, sr);
            dcC = sk::lpCoef (20.0, sr);
            rng.seed (0x5eedu);
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = kParams[i].def;
            derive();
            reset();
        }

        void reset()
        {
            for (auto& r : dl) r.clear();
            for (auto& r : chor) r.clear();
            for (auto& s : shA) s.clear();
            for (auto& s : shB) s.clear();
            fdn.reset();
            for (auto& f : svfW) f.reset();
            for (auto& f : svfM) f.reset();
            lpLoop = {}; dcLoop = {}; fbFl = {};
            fresh = true;
            ctl = 0; envV = gEnv = texEnv = 0.0; gateOpen = false; gateG = 0.0;
            lfoPhase[0] = prm[pL1Phase] * 0.01; lfoPhase[1] = prm[pL2Phase] * 0.01;
            lfoVal.fill (0.0); lfoPrev.fill (0.0); lfoNext.fill (0.0); lfoSh.fill (0.0);
            rndVal = rndTgt = 0.0; rndPh = 0.0;
            motionPh.fill (0.0); motionSh.fill (0.0); motionV.fill (0.0); motionClock = 0.0; mph = 0.0;
            modPh = 0.0;
            tNow = tTarget = 0.5 * sr;
            snapAll();
            viewIn = viewOut = viewEcho = viewRvb = viewTex = 0.0;
        }

        int getLatencySamples() const { return 0; }
        void regenerate (unsigned int seed)
        {
            rng.seed (seed);
            for (int c = 0; c < 2; ++c) tex[c].init (sr, 0xC0FFEEu + seed * 31u + (uint32_t) c * 77u);
        }
        void setOutput (sk::OutMode, double) {}
        void setTransport (double bpm, double, bool) { if (bpm > 1.0) hostBpm = bpm; else hostBpm = 0.0; }
        void command (int) {}

        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (prm[(size_t) i] != v[i]) { prm[(size_t) i] = v[i]; changed = true; }
            if (changed) derive();
        }

        void fillView (View& vw) const
        {
            vw.inLevel = (float) std::min (1.0, viewIn); vw.outLevel = (float) std::min (1.0, viewOut);
            vw.echoLevel = (float) std::min (1.0, viewEcho); vw.reverbLevel = (float) std::min (1.0, viewRvb); vw.texLevel = (float) std::min (1.0, viewTex);
            for (int s = 0; s < kSources; ++s) vw.src[(size_t) s] = (float) srcNow[(size_t) s];
            vw.motion = (float) motionMain;
            for (int d = 0; d < kDests; ++d) vw.mod[(size_t) d] = (float) modNow[(size_t) d];
            vw.delayMs = (float) (tNow / sr * 1000.0); vw.bpm = (float) bpm();
            vw.gate = (float) gateG; vw.freeze = (float) sFreeze.v; vw.colorHz = (float) colorHzNow;
            vw.delayEff = (float) eDelay; vw.reverbEff = (float) eReverb; vw.pitchEff = (float) ePitch; vw.modEff = (float) eMod;
            vw.texEff = (float) eTex; vw.colorEff = (float) eColor; vw.mixEff = (float) eMix; vw.timeIdx = (float) eTime;
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            if (! std::isfinite (inL)) inL = 0.0;
            if (! std::isfinite (inR)) inR = 0.0;

            // followers on the input: the modulation envelope and the gate
            const double ap = std::max (std::abs (inL), std::abs (inR));
            envV += (ap - envV) * (ap > envV ? envAtk : envRel);
            gEnv += (ap - gEnv) * (ap > gEnv ? gAtk : gRel);
            texEnv += (ap - texEnv) * (ap > texEnv ? texAtk : texRel);
            if (fresh) { fresh = false; snapAll(); }   // the first block starts from the parameters it was given
            if (++ctl >= kCtl) { ctl = 0; control(); }

            const double mix = sMix.next (mixT), send = sSend.next (sendT), fbA = sFb.next (fbT), dist = sDist.next (distT);
            const double rvb = sRvb.next (rvbT), aPit = sPitA.next (pitAT), bPit = sPitB.next (pitBT), modA = sMod.next (modT);
            const double texA = sTex.next (texT), og = sOut.next (outT), frz = sFreeze.next (freezeT), colV = sColor.next (colorT);

            // ---- texture ----
            double texL = 0.0, texR = 0.0;
            if (texA > 1.0e-4)
            {
                const double follow = std::min (1.0, texEnv * 5.0);
                const double lvl = texA * (texPre ? 0.45 + 0.55 * follow : 0.10 + 0.90 * follow);
                if (texSide < 0.0) { texL = tex[0].rumble() * lvl; texR = tex[1].rumble() * lvl; }
                else { texL = tex[0].white() * lvl; texR = tex[1].white() * lvl; }
            }

            // ---- pitch (stage A) ----
            double dL = inL, dR = inR;
            if (aPit > 1.0e-4 || pitAT > 1.0e-4)
            {
                const double pl = shA[0].process (inL, pitRatio), pr = shA[1].process (inR, pitRatio);
                dL = (1.0 - aPit) * inL + aPit * pl; dR = (1.0 - aPit) * inR + aPit * pr;
            }
            const double fxL = dL + (texPre ? texL : 0.0), fxR = dR + (texPre ? texR : 0.0);

            // ---- delay: two lines, ping-pong by Spread; Pitch (stage B) and drive in the loop ----
            tNow = tSlew * tNow + (1.0 - tSlew) * tTarget;
            const double capD = (double) dl[0].size - 8.0;
            const double tL = std::clamp (tNow, 8.0, capD), tR = std::clamp (tNow * (1.0 - 0.03 * (1.0 - spread)), 8.0, capD);
            const double tapL = dl[0].read (tL), tapR = dl[1].read (tR);
            const double inGate = 1.0 - frz;
            double yl = (1.0 - spread) * tapL + spread * tapR, yr = (1.0 - spread) * tapR + spread * tapL;
            {
                // tone and drive (bypassed as the loop is frozen, so the held sound does not darken)
                const double dk = 1.0 + 9.0 * dist, ex = 1.0 - 0.5 * dist;   // each pass of a distorted repeat is darker
                const double cc = std::pow (toneCoef, ex);
                lpLoop[0] = cc * lpLoop[0] + (1.0 - cc) * yl; lpLoop[1] = cc * lpLoop[1] + (1.0 - cc) * yr;
                double fl = lpLoop[0], fr = lpLoop[1];
                if (dist > 1.0e-3) { fl = std::tanh (fl * dk) / dk; fr = std::tanh (fr * dk) / dk; }
                yl = fl + frz * (yl - fl); yr = fr + frz * (yr - fr);
            }
            if (bPit > 1.0e-3)
            {
                const double pl = shB[0].process (yl, pitRatio), pr = shB[1].process (yr, pitRatio);
                yl = (1.0 - bPit) * yl + bPit * pl; yr = (1.0 - bPit) * yr + bPit * pr;
            }
            dcLoop[0] = dcC * dcLoop[0] + (1.0 - dcC) * yl; dcLoop[1] = dcC * dcLoop[1] + (1.0 - dcC) * yr;
            yl -= dcLoop[0]; yr -= dcLoop[1];
            const double fb = fbA + (0.9996 - fbA) * frz;
            const double mono = 0.5 * (fxL + fxR);
            const double lineL = inGate * ((1.0 - spread) * fxL + spread * mono) + fb * yl;
            const double lineR = inGate * ((1.0 - spread) * fxR) + fb * yr;
            dl[0].push (softLimit (lineL)); dl[1].push (softLimit (lineR));
            const double eSend = std::max (send, frz * 0.85);
            const double echoL = tapL * eSend, echoR = tapR * eSend;

            // ---- reverb (it catches the echoes too) ----
            double rl = 0.0, rr = 0.0;
            {
                const double rin = (0.5 * (fxL + fxR) + 0.5 * (echoL + echoR)) * 0.6 * (1.0 - frz);
                fdn.process (rin, rl, rr);
                double g = 1.0;
                if (rvbGated)
                {
                    const bool want = gEnv > 0.006 || (gateOpen && gEnv > 0.003);
                    gateOpen = want;
                    gateG += ((want ? 1.0 : 0.0) - gateG) * (want ? 0.02 : 0.004);   // open in a moment, shut in a few ms
                    g = gateG;
                }
                else gateG += (0.0 - gateG) * 0.01;
                const double lvl = rvb * 1.25 * std::max (g, frz);
                rl *= lvl * 1.4; rr *= lvl * 1.4;
            }

            // ---- the wet bus ----
            double wl = dL + echoL + rl + (texPre ? 0.0 : texL);
            double wr = dR + echoR + rr + (texPre ? 0.0 : texR);

            // ---- mod: chorus (up) / flanger (down), the two sides against each other ----
            {
                modPh += modHz / sr; if (modPh >= 1.0) modPh -= 1.0;
                const double lfoL = sk::sin01 (modPh), lfoR = sk::sin01 (modPh + 0.5);
                const double k = modA;
                double ml = wl, mr = wr;
                if (k > 1.0e-4)
                {
                    const double base = modFlange ? 0.0026 : 0.0150, depth = modFlange ? 0.0020 : 0.0050;
                    const double dlyL = (base + depth * (0.3 + 0.7 * k) * lfoL) * sr, dlyR = (base + depth * (0.3 + 0.7 * k) * lfoR) * sr;
                    const double vl = chor[0].read (std::max (2.0, dlyL)), vr = chor[1].read (std::max (2.0, dlyR));
                    if (modFlange)
                    {
                        chor[0].push (wl + 0.62 * k * vl); chor[1].push (wr + 0.62 * k * vr);
                        ml = wl * (1.0 - 0.45 * k) + (0.45 + 0.4 * k) * vl; mr = wr * (1.0 - 0.45 * k) + (0.45 + 0.4 * k) * vr;
                    }
                    else
                    {
                        chor[0].push (wl); chor[1].push (wr);
                        ml = wl * (1.0 - 0.35 * k) + 0.8 * k * vl; mr = wr * (1.0 - 0.35 * k) + 0.8 * k * vr;
                    }
                }
                else { chor[0].push (wl); chor[1].push (wr); }
                wl = ml; wr = mr;
            }

            // ---- colour: Master (whole mix) or Wet Only ----
            const bool colorOn = std::abs (colV) > 0.012;
            if (colorOn && colorWet) { colorRun (wl, wr, svfW, colV); }

            // ---- mix ----
            double yl2, yr2;
            if (mixAdd)
            {
                const double a = std::min (1.0, mix * 1.2);
                yl2 = inL + (wl - inL) * a; yr2 = inR + (wr - inR) * a;
            }
            else
            {
                const double w = mix <= 0.01 ? 0.0 : (mix >= 0.99 ? 1.0 : std::min (1.0, mix * 1.2));
                const double wg = std::sin (w * 1.5707963267948966), dg = std::cos (w * 1.5707963267948966);
                yl2 = inL * dg + wl * wg; yr2 = inR * dg + wr * wg;
            }
            if (colorOn && ! colorWet) colorRun (yl2, yr2, svfM, colV);
            yl2 = softClip (yl2 * og); yr2 = softClip (yr2 * og);
            if (! std::isfinite (yl2)) yl2 = 0.0;
            if (! std::isfinite (yr2)) yr2 = 0.0;
            out[0] = yl2; out[1] = yr2;
            for (int k = 2; k < 8; ++k) out[k] = 0.0;

            viewIn = std::max (viewIn * 0.9997, std::abs (inL) + std::abs (inR));
            viewOut = std::max (viewOut * 0.9997, std::abs (yl2) + std::abs (yr2));
            viewEcho = std::max (viewEcho * 0.9997, (std::abs (echoL) + std::abs (echoR)));
            viewRvb = std::max (viewRvb * 0.9997, std::abs (rl) + std::abs (rr));
            viewTex = std::max (viewTex * 0.9997, std::abs (texL) + std::abs (texR));
        }

    private:
        static inline double softClip (double x)
        {
            const double a = std::abs (x);
            if (a < 0.85) return x;
            const double y = 0.85 + 0.15 * std::tanh ((a - 0.85) / 0.15);
            return x < 0.0 ? -y : y;
        }
        static inline double softLimit (double x)
        {
            const double a = std::abs (x);
            if (a < 1.5) return x;
            const double y = 1.5 + 0.5 * std::tanh ((a - 1.5) / 0.5);
            return x < 0.0 ? -y : y;
        }

        double bpm() const { return (prm[pSync] > 0.5f && hostBpm > 1.0) ? hostBpm : (double) prm[pTempo]; }

        void colorRun (double& l, double& r, std::array<detail::Svf, 2>& f, double c)
        {
            const double u = std::pow (std::abs (c), 1.5);   // gentle near the centre
            double fc;
            if (c < 0.0) fc = 18000.0 * std::pow (0.012, u);       // low-pass: 18 kHz down to 216 Hz
            else fc = 20.0 * std::pow (400.0, u);                   // high-pass: 20 Hz up to 8 kHz
            colorHzNow = fc;
            const double g = std::tan (3.141592653589793 * std::min (fc, sr * 0.45) / sr), k = 1.0 / (0.707 + colorQ * 3.2 * (0.35 + 0.65 * u));
            double lp, hp;
            f[0].run (l, g, k, lp, hp); const double ol = c < 0.0 ? lp : hp;
            f[1].run (r, g, k, lp, hp); const double orr = c < 0.0 ? lp : hp;
            const double fade = std::min (1.0, (std::abs (c) - 0.012) * 25.0);   // in from the centre without a click
            l += (ol - l) * fade; r += (orr - r) * fade;
        }

        // one LFO value from its phase (0..1) and shape; the random shapes use the stored values
        double lfoShape (int which, int shape, double p)
        {
            switch (shape)
            {
                case 0: return sk::sin01 (p);
                case 1: return p < 0.5 ? 4.0 * p - 1.0 : 3.0 - 4.0 * p;
                case 2: return 2.0 * p - 1.0;
                case 3: return 1.0 - 2.0 * p;
                case 4: return p < 0.5 ? 1.0 : -1.0;
                case 5: { const double s = p * p * (3.0 - 2.0 * p); return lfoPrev[(size_t) which] + (lfoNext[(size_t) which] - lfoPrev[(size_t) which]) * s; }
                default: return lfoSh[(size_t) which];
            }
        }

        void control()
        {
            const double dt = kCtl / sr;
            const double bp = bpm(), beatSec = 60.0 / bp;

            // ---- the sources ----
            for (int w = 0; w < 2; ++w)
            {
                const int base = w == 0 ? pL1Shape : pL2Shape;
                const int shape = std::clamp ((int) std::lround (prm[(size_t) base]), 0, 6);
                const bool sync = prm[(size_t) (base + 2)] > 0.5f;
                const int div = std::clamp ((int) std::lround (prm[(size_t) (base + 3)]), 0, 7);
                const double hz = sync ? 1.0 / (kDivBeats[div] * beatSec) : (double) prm[(size_t) (base + 1)];
                double& ph = lfoPhase[(size_t) w];
                ph += hz * dt;
                if (ph >= 1.0)
                {
                    ph -= std::floor (ph);
                    lfoPrev[(size_t) w] = lfoNext[(size_t) w]; lfoNext[(size_t) w] = rng.bip(); lfoSh[(size_t) w] = rng.bip();
                }
                const double off = prm[(size_t) (base + 4)] * 0.01;
                double p = ph + off; p -= std::floor (p);
                srcNow[(size_t) w] = lfoShape (w, shape, p);
            }
            {
                const double g = prm[pEnvGain] * 0.01;
                const double x = std::clamp (envV * (2.0 + 40.0 * g), 0.0, 1.0);
                srcNow[sEnv] = std::pow (x, 0.6);
            }
            {
                const int div = std::clamp ((int) std::lround (prm[pRndDiv]), 0, 7);
                const double period = kDivBeats[div] * beatSec;
                rndPh += dt / period;
                if (rndPh >= 1.0) { rndPh -= std::floor (rndPh); rndTgt = rng.bip(); }
                const double gl = prm[pRndGlide] * 0.01;
                const double tau = 0.004 + gl * gl * period * 0.9;
                rndVal += (rndTgt - rndVal) * (1.0 - std::exp (-dt / tau));
                srcNow[sRnd] = rndVal;
            }

            // ---- Motion: S&H (left) or an LFO (right), faster and deeper away from the centre ----
            const double mo = prm[pMotion] * 0.01;
            const double mAbs = std::abs(mo);
            std::array<double, 6> mv {};
            if (mAbs > 0.005)
            {
                if (mo < 0.0)
                {
                    const double hz = 0.25 * std::pow (32.0, mAbs);   // 0.25 .. 8 Hz
                    motionClock += hz * dt;
                    if (motionClock >= 1.0)
                    {
                        motionClock -= std::floor (motionClock);
                        for (auto& s : motionSh) s = rng.bip();
                    }
                    for (int i = 0; i < 6; ++i) mv[(size_t) i] = motionSh[(size_t) i];
                    motionMain = motionSh[0];
                }
                else
                {
                    const double hz = 0.05 * std::pow (40.0, mAbs);   // 0.05 .. 2 Hz
                    mph += hz * dt; mph -= std::floor (mph);
                    for (int i = 0; i < 6; ++i)
                    {
                        double p = mph + 0.167 * i; p -= std::floor (p);
                        mv[(size_t) i] = p < 0.5 ? 4.0 * p - 1.0 : 3.0 - 4.0 * p;
                    }
                    motionMain = mv[0];
                }
            }
            else motionMain = 0.0;
            const double mDepth = sMotionD.next (mAbs * (0.35 + 0.65 * mAbs));
            for (int i = 0; i < 6; ++i) motionV[(size_t) i] = mv[(size_t) i] * mDepth;

            // ---- the matrix ----
            std::array<double, kDests> m {};
            for (int s = 0; s < kSources; ++s)
                for (int d = 0; d < kDests; ++d)
                {
                    const float a = prm[(size_t) matIndex (s, d)];
                    if (a != 0.0f) m[(size_t) d] += srcNow[(size_t) s] * a * 0.01;
                }
            m[dMix] += 0.5 * motionV[0]; m[dTime] += 0.5 * motionV[1]; m[dDelay] += 0.35 * motionV[2];
            m[dPitch] += 0.35 * motionV[3]; m[dMod] += 0.5 * motionV[4]; m[dTex] += 0.5 * motionV[5];
            for (int d = 0; d < kDests; ++d) modNow[(size_t) d] = std::clamp (m[(size_t) d], -1.0, 1.0);

            // ---- effective values ----
            eMix = std::clamp (prm[pMix] * 0.01 + 0.5 * modNow[dMix], 0.0, 1.0);
            eTime = std::clamp ((double) prm[pTime] + 4.5 * modNow[dTime], 0.0, 9.0);
            eDelay = std::clamp (prm[pDelay] * 0.01 + modNow[dDelay], -1.0, 1.0);
            eReverb = std::clamp (prm[pReverb] * 0.01 + modNow[dReverb], -1.0, 1.0);
            ePitch = std::clamp (prm[pPitch] * 0.01 + modNow[dPitch], -1.0, 1.0);
            eMod = std::clamp (prm[pMod] * 0.01 + modNow[dMod], -1.0, 1.0);
            eTex = std::clamp (prm[pTexture] * 0.01 + modNow[dTex], -1.0, 1.0);
            eColor = std::clamp (prm[pColor] * 0.01 + modNow[dColor], -1.0, 1.0);

            mixT = eMix;
            colorT = eColor;

            // delay time: log-interpolated between the steps of the range
            {
                const int rg = std::clamp ((int) std::lround (prm[pRange]), 0, 2);
                const int i0 = std::clamp ((int) std::floor (eTime), 0, 8);
                const double f = eTime - i0;
                const double b0 = kTimeBeats[rg][i0], b1 = kTimeBeats[rg][i0 + 1];
                const double beats = std::exp (std::log (b0) * (1.0 - f) + std::log (b1) * f);
                tTarget = std::clamp (beats * beatSec * sr, 8.0, kDelaySeconds * sr - 16.0);
            }
            // delay amount: the send, the repeats and the flavour
            {
                const double a = std::abs (eDelay);
                sendT = a < 0.01 ? 0.0 : std::min (1.0, a * 6.0);
                fbT = a < 0.01 ? 0.0 : 0.94 * std::pow (a, 0.85);
                distT = eDelay < 0.0 ? std::min (1.0, -eDelay * 1.4) : 0.0;
            }
            // reverb
            {
                const double a = std::abs (eReverb);
                rvbGated = eReverb < 0.0;
                rvbT = a < 0.01 ? 0.0 : std::min (1.0, std::pow (a, 0.9));
                const double size = 0.5 + 2.0 * (prm[pReverbSize] * 0.01);
                const double rt = (rvbGated ? 1.2 + 1.8 * (prm[pReverbSize] * 0.01) : 0.7 + 7.0 * (0.25 + 0.75 * a) * (prm[pReverbSize] * 0.01 * 0.9 + 0.1));
                const double damp = 14000.0 - 11500.0 * (prm[pReverbDamp] * 0.01);
                const bool frozen = freezeT > 0.5;
                fdn.set (size, frozen ? 900.0 : rt, frozen ? 16000.0 : damp, 1.0);
            }
            // pitch: stage A (the sound itself) up to half the fader, stage B (the shimmer in the echoes) beyond it
            {
                const double a = std::abs (ePitch);
                pitRatio = ePitch >= 0.0 ? 2.0 : 0.5;
                pitAT = std::min (1.0, a * 2.0);
                pitBT = std::max (0.0, a - 0.5) * 2.0 * 0.85;
                if (a < 0.01) { pitAT = 0.0; pitBT = 0.0; }
            }
            // mod
            {
                const double a = std::abs (eMod);
                modT = a < 0.01 ? 0.0 : a;
                modFlange = eMod < 0.0;
                const int r = std::clamp ((int) std::lround (prm[pModRate]), 0, 5);
                modHz = 1.0 / (kModRateBeats[r] * beatSec);
                if (modFlange) modHz *= 0.5;
            }
            // texture
            {
                const double a = std::abs (eTex);
                texT = a < 0.01 ? 0.0 : a;
                texSide = eTex < 0.0 ? -1.0 : 1.0;
            }
            freezeT = prm[pFreeze] > 0.5f ? 1.0 : 0.0;
        }

        void derive()
        {
            mixAdd = prm[pMixMode] > 0.5f;
            texPre = prm[pTexRoute] > 0.5f;
            colorWet = prm[pColorMode] > 0.5f;
            spread = prm[pSpread] * 0.01;
            toneCoef = sk::lpCoef (prm[pDelayTone], sr);
            colorQ = prm[pColorReso] * 0.01;
            outT = sk::dbToLin (prm[pOutput]);
            envAtk = 1.0 - sk::timeCoef (prm[pEnvAtk] * 0.001, sr);
            envRel = 1.0 - sk::timeCoef (prm[pEnvRel] * 0.001, sr);
            freezeT = prm[pFreeze] > 0.5f ? 1.0 : 0.0;
        }

        void snapAll()
        {
            control();
            for (int i = 0; i < 4; ++i) control();
            sMix.snap (mixT); sSend.snap (sendT); sFb.snap (fbT); sDist.snap (distT); sRvb.snap (rvbT); sPitA.snap (pitAT);
            sPitB.snap (pitBT); sMod.snap (modT); sTex.snap (texT); sOut.snap (outT); sFreeze.snap (freezeT); sColor.snap (colorT);
            tNow = tTarget;
        }

    public:
        // the engine's tempo as the UI shows it
        double currentBpm() const { return bpm(); }

    private:
        double sr = 48000.0;
        std::array<float, kNumParams> prm {};
        double hostBpm = 0.0;
        sk::Rng rng;

        std::array<sk::Ring, 2> dl, chor;
        std::array<detail::Shifter, 2> shA, shB;
        sk::Fdn8 fdn;
        std::array<detail::TexGen, 2> tex;
        std::array<detail::Svf, 2> svfW, svfM;
        std::array<double, 2> lpLoop {}, dcLoop {}, fbFl {};
        detail::Sm sMix, sSend, sFb, sDist, sRvb, sPitA, sPitB, sMod, sTex, sOut, sFreeze, sColor, sMotionD;

        int ctl = 0;
        bool fresh = true;
        double envV = 0, gEnv = 0, texEnv = 0, envAtk = 0.01, envRel = 0.001, gAtk = 0.1, gRel = 0.001, texAtk = 0.001, texRel = 0.0001;
        bool gateOpen = false; double gateG = 0.0;
        std::array<double, 2> lfoPhase {}, lfoVal {}, lfoPrev {}, lfoNext {}, lfoSh {};
        double rndVal = 0, rndTgt = 0, rndPh = 0;
        std::array<double, 6> motionPh {}, motionSh {}, motionV {};
        double motionClock = 0, mph = 0, motionMain = 0;
        double modPh = 0, modHz = 0.5;
        std::array<double, kSources> srcNow {};
        std::array<double, kDests> modNow {};

        // targets and effective values
        double mixT = 0.4, sendT = 0, fbT = 0, distT = 0, rvbT = 0, pitAT = 0, pitBT = 0, modT = 0, texT = 0, outT = 1, freezeT = 0, colorT = 0;
        double eMix = 0.4, eTime = 4, eDelay = 0, eReverb = 0, ePitch = 0, eMod = 0, eTex = 0, eColor = 0;
        double tNow = 24000, tTarget = 24000, tSlew = 0.999;
        double pitRatio = 2.0, spread = 0.7, toneCoef = 0.5, colorQ = 0.35, dcC = 0.99, texSide = -1.0, colorHzNow = 0.0;
        bool mixAdd = false, texPre = false, colorWet = false, rvbGated = false, modFlange = false;
        double viewIn = 0, viewOut = 0, viewEcho = 0, viewRvb = 0, viewTex = 0;
    };
}
