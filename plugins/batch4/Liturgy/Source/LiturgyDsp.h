#pragma once

// Liturgy DSP: a cold machine voice, intoned on a root note (plain C++).
//
// Your voice is analysed (a loudness envelope, 20 band energies, an onset
// detector; its pitch is ignored on purpose) and re-sung by three machine
// voices that all stand on one root note and scale:
//   Vocoder   20 bands of your speech shape a chant stack (saws, pulses, square
//             drone or pitched comb-noise) tuned to Root + Scale, with Detune
//             and Unison
//   Cant      an invented machine speech: seeded syllables (vowel formant pairs
//             and a nasal hum, no noise bursts) fired by your syllable rhythm, intoned on
//             the root, speaking at your Cadence without any words
//   Rite Choir a quiet, sustained formant choir on the root chord, gated by
//             your voice
// Then the depth stack (a sub-octave tone, a ring modulator and comb resonator
// tuned to the root, bit / sample-rate crush), a level match so the machine
// sits where your voice did, data glitches (stutter, freeze, skip, bit-noise
// burst, dropout; seeded; free or tempo-synced), and the chamber (a small
// metallic room, or a long cold one).
//
// Awakening is the macro: 0 passes your voice through untouched (delayed by
// the limiter's look-ahead), 100 is the full machine. Everything is smooth, the
// engine allocates nothing in process(), and one seed always gives the same
// sound.

#include "SkSlam.h"
#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkDelta.h"
#include "LiturgyParams.h"
#include <array>
#include <cmath>
#include <vector>

namespace ltg
{
    constexpr int kBands = 20;
    constexpr int kOsc = 24;
    constexpr int kSyl = 64;
    constexpr int kVowels = 8;
    constexpr int kCogs = 12;
    constexpr int kCombs = 3;

    struct Vowel { double f1, f2, f3; };
    inline const Vowel kVowelTab[kVowels] = {
        { 730, 1090, 2440 }, { 530, 1840, 2480 }, { 270, 2290, 3010 }, { 570, 840, 2410 },
        { 300, 870, 2240 }, { 660, 1720, 2410 }, { 400, 1400, 2500 }, { 850, 1250, 2700 } };

    // intervals (semitones) of each scale
    inline constexpr int kScaleN[5] = { 1, 2, 3, 4, 4 };
    inline constexpr int kScaleInt[5][4] = { { 0, 0, 0, 0 }, { 0, 7, 0, 0 }, { 0, 12, 24, 0 }, { 0, 3, 7, 12 }, { 0, 1, 2, 3 } };

    //==========================================================================
    inline double ss (double a, double b, double x)
    {
        const double t = sk::clampd ((x - a) / (b - a), 0.0, 1.0);
        return t * t * (3.0 - 2.0 * t);
    }

    // zero-delay state-variable filter, band-pass with a peak gain of 1
    struct SvfC { double k = 1.0, a1 = 0.5, a2 = 0.0, a3 = 0.0; };
    inline SvfC svfCoef (double f, double q, double sr)
    {
        SvfC c;
        const double g = std::tan (sk::pi * sk::clampd (f, 20.0, sr * 0.45) / sr);
        c.k = 1.0 / q;
        c.a1 = 1.0 / (1.0 + g * (g + c.k));
        c.a2 = g * c.a1;
        c.a3 = g * c.a2;
        return c;
    }
    struct Svf
    {
        double ic1 = 0.0, ic2 = 0.0;
        inline double bp (double v, const SvfC& c)
        {
            const double v3 = v - ic2;
            const double v1 = c.a1 * ic1 + c.a2 * v3;
            const double v2 = ic2 + c.a2 * ic1 + c.a3 * v3;
            ic1 = 2.0 * v1 - ic1;
            ic2 = 2.0 * v2 - ic2;
            return v1 * c.k;
        }
        void reset() { ic1 = ic2 = 0.0; }
    };

    inline double blep (double t, double dt)
    {
        if (t < dt) { t /= dt; return t + t - t * t - 1.0; }
        if (t > 1.0 - dt) { t = (t - 1.0) / dt; return t * t + t + t + 1.0; }
        return 0.0;
    }
    inline double sawOsc (double ph, double dt) { return 2.0 * ph - 1.0 - blep (ph, dt); }
    inline double pulseOsc (double ph, double dt, double w)
    {
        double v = ph < w ? 1.0 : -1.0;
        v += blep (ph, dt);
        double p2 = ph - w; if (p2 < 0.0) p2 += 1.0;
        v -= blep (p2, dt);
        return v - (2.0 * w - 1.0);
    }

    // linear ramp across one control block (no zipper noise)
    struct Ramp
    {
        double v = 0.0, d = 0.0;
        void to (double t, int n) { d = (t - v) / (double) n; }
        void snapTo (double t) { v = t; d = 0.0; }
        inline double step() { v += d; return v; }
        bool live() const { return std::abs (v) > 1.0e-5 || d != 0.0; }
    };

    //==========================================================================
    struct Syllable
    {
        int cons = 0;            // 0 none, 1 burst, 2 hiss, 3 nasal, 4 click, 5 buzz
        double consMs = 10.0, consFc = 3000.0;
        int vA = 0, vB = 0;
        double c0 = 0.0, c1 = 0.0;   // pitch contour (semitones), scaled by looseness
        bool alt = false;
        int degree = 0;
    };

    class Dsp
    {
    public:
        struct View
        {
            float level = 0.0f, in = 0.0f, awaken = 0.0f, cant = 0.0f, choir = 0.0f, vocoder = 0.0f, glitch = 0.0f, rootHz = 0.0f;
            int syllables = 0, glitchType = 0, glitchCount = 0;
            std::array<float, kCogs> band {};
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            limiter.prepare (sr);
            spatial.prepare (sr);
            delta.prepare (sr);
            spatial.place (panL, -0.4, 0.0, 1.0, 0.0);
            spatial.place (panR, 0.4, 0.0, 0.0, 1.0);

            tuneBands (0);
            for (int b = 0; b < kBands; ++b) bandEnv[(size_t) b].set (sr, 0.003, 0.03);
            slam.prepare (sr);
            envFast.set (sr, 0.002, 0.03);
            envSlow.set (sr, 0.02, 0.2);
            peakC = sk::timeCoef (1.5, sr);
            aSylAtt = 1.0 - sk::timeCoef (0.006, sr);
            aSylRel = 1.0 - sk::timeCoef (0.035, sr);
            aChAtt = 1.0 - sk::timeCoef (0.12, sr);
            aChRel = 1.0 - sk::timeCoef (0.5, sr);
            aSubAtt = 1.0 - sk::timeCoef (0.02, sr);
            aSubRel = 1.0 - sk::timeCoef (0.12, sr);
            pK = 1.0 / (0.12 * sr);
            dcC = sk::lpCoef (22.0, sr);
            for (auto& r : combRing) r.init ((int) (sr * 0.06));
            for (auto& r : voiceComb) r.init ((int) (sr * 0.06));
            gN = sk::nextPow2 ((int) (sr * 1.3));
            gMask = gN - 1;
            for (auto& g : gBuf) g.assign ((size_t) gN, 0.0f);
            rvA.prepare (sr, 2.5, 52361u);
            rvA.set (0.42, 1.2, 7800.0, 0.35);
            rvA.setDiffusion (0.35);
            rvB.prepare (sr, 2.5, 83341u);
            rvB.set (2.2, 7.5, 3600.0, 1.0);
            rvB.setDiffusion (0.7);
            regenerate (1u);
            reset();
        }

        void reset()
        {
            slam.reset();
            for (auto& b : anBp) b.reset();
            for (auto& c : carBp) for (auto& b : c) b.reset();
            for (auto& e : bandEnv) e.v = 0.0;
            envFast.v = envSlow.v = 0.0; peak = 0.0;
            for (auto& r : combRing) r.clear();
            for (auto& r : voiceComb) r.clear();
            for (auto& g : gBuf) std::fill (g.begin(), g.end(), 0.0f);
            for (auto& s : cf) for (auto& x : s) x.reset();
            for (auto& s : hf) for (auto& x : s) x.reset();
            conSvf.reset();
            tin[0].bypass(); tin[1].bypass(); tin[0].reset(); tin[1].reset();
            rvA.reset(); rvB.reset(); limiter.reset(); delta.reset();
            act = false; sinceTrig = 1 << 20; sylT = 0.0; sylEnv = 0.0; conEnv = 0.0; conTimer = 0; sylIdx = 0; cur = &tab[0];
            wander = 0.0; chEnv = 0.0; subEnv = 0.0; subPh = 0.0;
            for (auto& p : ph) p = 0.0;
            for (auto& p : hph) p = 0.0;
            cphL = cphR = 0.0; ringPh = 0.0;
            crushL = crushR = 0.0; crushPh = 0.0;
            pin = pw = 0.0; agc = 1.0;
            gActive = false; gEnv = 0.0; gW = 0; gPos = 0; gLeft = 0; gCount = (int) (0.2 * sr);
            dcS.fill (0.0);
            outLvl = inLvl = 0.0; vocView = cantView = choirView = 0.0;
            vowelPh = vowelPh0;
            seedStreams();
            snap = true; ctl = 0;
        }

        int getLatencySamples() const { return limiter.latency(); }

        void setOutput (sk::OutMode m, double lfe)
        {
            spatial.setLfe (lfe);
            if (m != spatial.mode())
            {
                spatial.setMode (m);
                spatial.place (panL, -0.4, 0.0, 1.0, 0.0);
                spatial.place (panR, 0.4, 0.0, 0.0, 1.0);
            }
        }

        void command (int) {}
        void event (int, float, float, float) {}

        void setTransport (double bpm, double, bool) { hostBpm = bpm > 20.0 ? bpm : 120.0; }

        void regenerate (unsigned int seed)
        {
            curSeed = seed ? seed : 1u;
            sk::Rng r; r.seed (curSeed * 2654435761u + 77u);
            for (int i = 0; i < kSyl; ++i)
            {
                auto& s = tab[(size_t) i];
                const double u = r.uni();
                s.cons = u < 0.22 ? 0 : (u < 0.42 ? 1 : (u < 0.57 ? 2 : (u < 0.72 ? 3 : (u < 0.84 ? 4 : 5))));
                switch (s.cons)
                {
                    case 1: s.consMs = r.range (10.0, 24.0); s.consFc = r.range (1800.0, 5200.0); break;
                    case 2: s.consMs = r.range (40.0, 90.0); s.consFc = r.range (5500.0, 8500.0); break;
                    case 3: s.consMs = r.range (50.0, 90.0); s.consFc = 400.0; break;
                    case 4: s.consMs = r.range (6.0, 10.0); s.consFc = r.range (1500.0, 3500.0); break;
                    case 5: s.consMs = r.range (50.0, 80.0); s.consFc = r.range (3500.0, 7000.0); break;
                    default: s.consMs = 10.0; s.consFc = 3000.0; break;
                }
                s.vA = r.below (kVowels);
                s.vB = r.chance (0.7) ? (s.vA + 1 + r.below (kVowels - 1)) % kVowels : s.vA;
                s.c0 = r.range (-2.5, 2.5); s.c1 = r.range (-2.5, 2.5);
                s.alt = r.chance (0.35);
                s.degree = r.below (4);
            }
            for (int i = 0; i < kOsc; ++i)
            {
                slotSpread[(size_t) i] = r.bip();
                slotPw[(size_t) i] = r.range (0.22, 0.5);
                slotLfoRate[(size_t) i] = r.range(0.05, 0.4);
                slotLfoPh[(size_t) i] = r.uni();
                const double pan = r.bip();
                double a, b; sk::panGains (pan * 0.8, a, b);
                slotGl[(size_t) i] = a; slotGr[(size_t) i] = b;
                ph[(size_t) i] = r.uni();
            }
            for (int i = 0; i < 8; ++i)
            {
                hDet[(size_t) i] = r.range (-7.0, 7.0);
                hPh0[(size_t) i] = r.uni();
                hph[(size_t) i] = hPh0[(size_t) i];
                const double pan = (i & 1 ? 1.0 : -1.0) * r.range (0.3, 0.9);
                double a, b; sk::panGains (pan, a, b);
                hGl[(size_t) i] = a; hGr[(size_t) i] = b;
            }
            vowelPh0 = r.uni();
            vowelPh = vowelPh0;
            seedStreams();
            snap = true;
        }

        void setParams (const float* v)
        {
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = v[i];
            delta.set (v[pDelta] > 0.5f);
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            if (--ctl <= 0) { ctl = kCtl; control(); }

            dn = -dn;
            const double m = 0.5 * (inL + inR);
            const double ef = envFast.process (m), es = envSlow.process (m);
            peak = std::max (ef, peak * peakC);
            if (! act) { if (ef > gateLin) act = true; }
            else if (ef < gateLin * 0.5) act = false;
            ++sinceTrig;
            if (act && ((ef > es * 1.4 + gateLin * 0.2 && sinceTrig > minGap) || sinceTrig > maxLen)) triggerSyl();

            const double gV = rV.step(), gC = rC.step(), gH = rH.step(), gD = rD.step();
            const double mMetal = rMetal.step(), mCrush = rCrush.step(), gCh = rChamber.step();
            const double kDry = rDry.step(), kMix = rMix.step(), kOut = rOut.step();
            const double rA = rRoomA.step(), rB = rRoomB.step();

            double vL = 0.0, vR = 0.0, cL = 0.0, cR = 0.0, hL = 0.0, hR = 0.0, sb = 0.0;

            //---------------- vocoder ----------------
            if (rV.live() || gV > 1.0e-5)
            {
                double carL = 0.0, carR = 0.0;
                if (carrierType < 3)
                {
                    for (int i = 0; i < kOsc; ++i)
                    {
                        const double a = slotA[(size_t) i];
                        if (a < 1.0e-5) continue;
                        double p = ph[(size_t) i] + slotInc[(size_t) i];
                        if (p >= 1.0) p -= 1.0;
                        ph[(size_t) i] = p;
                        const double dt = slotInc[(size_t) i];
                        const double o = carrierType == 0 ? sawOsc (p, dt)
                                       : (carrierType == 1 ? pulseOsc (p, dt, slotPw[(size_t) i]) : pulseOsc (p, dt, 0.5));
                        carL += o * a * slotGl[(size_t) i];
                        carR += o * a * slotGr[(size_t) i];
                    }
                }
                else
                {
                    const double nL = rngN.bip(), nR = rngN.bip();
                    for (int c = 0; c < nCombs; ++c)
                    {
                        const double yl = nL * combW[(size_t) c] + combFb * voiceComb[(size_t) (c * 2)].read (combD[(size_t) (c * 2)]);
                        const double yr = nR * combW[(size_t) c] + combFb * voiceComb[(size_t) (c * 2 + 1)].read (combD[(size_t) (c * 2 + 1)]);
                        voiceComb[(size_t) (c * 2)].push (yl);
                        voiceComb[(size_t) (c * 2 + 1)].push (yr);
                        carL += yl * combNorm; carR += yr * combNorm;
                    }
                }
                const double nzL = rngN.bip(), nzR = rngN.bip();
                const double hiNoise = 0.7 + 0.3 * sibilant;
                for (int b = 0; b < kBands; ++b)
                {
                    const double a = anBp[(size_t) b].process (m + dn);
                    const double e = bandEnv[(size_t) b].process (a);
                    const double w = wn[(size_t) b] * hiNoise;
                    vL += carBp[0][(size_t) b].process (carL * (1.0 - w) + nzL * w * 0.6) * e;
                    vR += carBp[1][(size_t) b].process (carR * (1.0 - w) + nzR * w * 0.6) * e;
                }
                vL *= kTrimV; vR *= kTrimV;
            }
            else
            {
                for (int b = 0; b < kBands; ++b) bandEnv[(size_t) b].process (anBp[(size_t) b].process (m + dn));
            }

            //---------------- cant ----------------
            sylEnv += ((act ? 1.0 : 0.0) - sylEnv) * (act ? aSylAtt : aSylRel);
            if (! act && sylEnv < 2.0e-4) sylEnv = 0.0;
            conEnv *= conDecay;
            if (conEnv < 1.0e-4) conEnv = 0.0;
            if ((rC.live() || gC > 1.0e-5) && (sylEnv > 0.0 || conEnv > 0.0))
            {
                cphL += incL; if (cphL >= 1.0) cphL -= 1.0;
                cphR += incR; if (cphR >= 1.0) cphR -= 1.0;
                const double sL = sawOsc (cphL, incL) * 0.6 + dn, sR = sawOsc (cphR, incR) * 0.6 + dn;
                const double amp = sylEnv * loudSm * vowelAmp;
                cL = (cf[0][0].bp (sL, cC1) + 0.7 * cf[0][1].bp (sL, cC2) + 0.4 * cf[0][2].bp (sL, cC3)) * amp;
                cR = (cf[1][0].bp (sR, cC1) + 0.7 * cf[1][1].bp (sR, cC2) + 0.4 * cf[1][2].bp (sR, cC3)) * amp;
                if (conEnv > 0.0)
                {
                    const double cn = conSvf.bp (rngN.bip(), cConC) * conEnv * conGain * loudSm;
                    cL += cn; cR += cn;
                }
                cL *= kTrimC; cR *= kTrimC;
            }

            //---------------- rite choir ----------------
            chEnv += ((act ? (0.35 + 0.65 * loudSm) : 0.0) - chEnv) * (act ? aChAtt : aChRel);
            if (chEnv < 1.0e-5 && ! act) chEnv = 0.0;
            if ((rH.live() || gH > 1.0e-5) && chEnv > 0.0)
            {
                double aL = 0.0, aR = 0.0;
                for (int i = 0; i < 8; ++i)
                {
                    double p = hph[(size_t) i] + hInc[(size_t) i];
                    if (p >= 1.0) p -= 1.0;
                    hph[(size_t) i] = p;
                    const double o = sawOsc (p, hInc[(size_t) i]) * (i < 4 ? 1.0 : 0.45);
                    aL += o * hGl[(size_t) i]; aR += o * hGr[(size_t) i];
                }
                aL = aL * 0.35 + dn; aR = aR * 0.35 + dn;
                hL = (hf[0][0].bp (aL, hC1) + 0.8 * hf[0][1].bp (aL, hC2) + 0.5 * hf[0][2].bp (aL, hC3)) * chEnv * kTrimH;
                hR = (hf[1][0].bp (aR, hC1) + 0.8 * hf[1][1].bp (aR, hC2) + 0.5 * hf[1][2].bp (aR, hC3)) * chEnv * kTrimH;
            }

            //---------------- sub-octave ----------------
            subEnv += ((act ? loudSm : 0.0) - subEnv) * (act ? aSubAtt : aSubRel);
            if (subEnv < 1.0e-5 && ! act) subEnv = 0.0;
            if ((rD.live() || gD > 1.0e-5) && subEnv > 0.0)
            {
                subPh += subInc; if (subPh >= 1.0) subPh -= 1.0;
                sb = (std::sin (sk::twoPi * subPh) + 0.3 * std::sin (sk::twoPi * 2.0 * subPh)) * subEnv * kTrimD;
            }

            double bL = vL * gV + cL * gC + hL * gH + sb * gD;
            double bR = vR * gV + cR * gC + hR * gH + sb * gD;

            //---------------- metal: ring modulator + comb + tin ----------------
            {
                ringPh += ringInc; if (ringPh >= 1.0) ringPh -= 1.0;
                const double rm = std::sin (sk::twoPi * ringPh) * 1.35;
                const double cl = bL + metalFb * combRing[0].read (metalD);
                const double cr = bR + metalFb * combRing[1].read (metalD);
                combRing[0].push (cl + dn); combRing[1].push (cr + dn);
                if (mMetal > 1.0e-4)
                {
                    const double n = 1.0 - metalFb * 0.6;
                    double ol = bL * (1.0 - mMetal) + mMetal * (0.6 * cl * n + 0.4 * bL * rm);
                    double or_ = bR * (1.0 - mMetal) + mMetal * (0.6 * cr * n + 0.4 * bR * rm);
                    bL = tin[0].process (ol); bR = tin[1].process (or_);
                }
            }

            //---------------- crush ----------------
            if (mCrush > 1.0e-4)
            {
                crushPh += crushStep;
                if (crushPh >= 1.0)
                {
                    crushPh -= 1.0;
                    crushL = std::round (bL * crushLevels) / crushLevels;
                    crushR = std::round (bR * crushLevels) / crushLevels;
                }
                const double k = std::min(1.0, mCrush * 10.0);
                bL += (crushL - bL) * k; bR += (crushR - bR) * k;
            }

            slam.process (bL, bR);   // 1.6 Might (skipped exactly at 0)

            //---------------- level match ----------------
            pin += (m * m - pin) * pK;
            pw += (0.5 * (bL * bL + bR * bR) - pw) * pK;
            bL *= agc; bR *= agc;

            //---------------- glitch ----------------
            glitchStep (bL, bR);

            //---------------- chamber ----------------
            {
                const double ri = 0.5 * (bL + bR) * kRevIn + dn;
                double aL, aR, bL2, bR2;
                rvA.process (ri * rA, aL, aR);
                rvB.process (ri * rB, bL2, bR2);
                bL += gCh * (aL + bL2); bR += gCh * (aR + bR2);
            }

            // wet DC, then mix with your own voice
            dcS[0] = dcC * dcS[0] + (1.0 - dcC) * bL; bL -= dcS[0];
            dcS[1] = dcC * dcS[1] + (1.0 - dcC) * bR; bR -= dcS[1];
            double oL = (inL * kDry + bL * kMix) * kOut;
            double oR = (inR * kDry + bR * kMix) * kOut;

            spatial.begin (bus);
            bus.add (oL, panL);
            bus.add (oR, panR);
            spatial.render (bus, out);
            limiter.process (out, spatial.outputs());
            delta.process (inL, inR, getLatencySamples(), sOut, out[0], out[1]);

            const double ol = std::abs (out[0]) + std::abs (out[1]);
            outLvl = std::max (outLvl * 0.9996, ol);
            inLvl = std::max (inLvl * 0.9996, std::abs (inL) + std::abs (inR));
            vocView = std::max (vocView * 0.9995, std::abs (vL * gV));
            cantView = std::max (cantView * 0.9995, std::abs (cL * gC));
            choirView = std::max (choirView * 0.9997, std::abs (hL * gH));
        }

        void fillView (View& v) const
        {
            v.level = (float) std::min (1.0, outLvl * 1.6);
            v.in = (float) std::min (1.0, inLvl * 2.0);
            v.awaken = (float) sA;
            v.vocoder = (float) std::min (1.0, vocView * 4.0);
            v.cant = (float) std::min (1.0, cantView * 4.0);
            v.choir = (float) std::min (1.0, choirView * 6.0);
            v.glitch = (float) gEnv;
            v.glitchType = gType;
            v.glitchCount = gCountTotal;
            v.rootHz = (float) rootHz;
            v.syllables = sylCount;
            const double ref = peak * 0.35 + 1.0e-5;
            for (int j = 0; j < kCogs; ++j)
                v.band[(size_t) j] = (float) std::min (1.0, bandEnv[(size_t) (1 + (int) (j * 1.6))].v / ref);
        }

    private:
        static constexpr int kCtl = 32;
        // engine trims, calibrated offline so each voice alone sits near the level of the input
        static constexpr double kTrimV = 1.5, kTrimC = 1.0, kTrimH = 1.0, kTrimD = 0.35, kRevIn = 0.3;

        // 1.6: the voice type moves the 20 bands (and the breath in the carrier) to suit the speaker. 0 is the original layout.
        void tuneBands (int v)
        {
            static constexpr double lo[5]  = { 70.0, 55.0, 110.0, 170.0, 90.0 };
            static constexpr double hi[5]  = { 8500.0, 7000.0, 9500.0, 10500.0, 9000.0 };
            static constexpr double wmx[5] = { 0.65, 0.65, 0.7, 0.75, 0.9 };
            static constexpr double wfl[5] = { 0.0, 0.0, 0.0, 0.0, 0.35 };
            voiceApplied = v;
            for (int b = 0; b < kBands; ++b)
            {
                fc[(size_t) b] = lo[v] * std::pow (hi[v] / lo[v], (double) b / (double) (kBands - 1));
                anBp[(size_t) b].bandpass (sr, fc[(size_t) b], 4.5);
                for (int c = 0; c < 2; ++c) carBp[(size_t) c][(size_t) b].bandpass (sr, fc[(size_t) b], 4.5);
                wn[(size_t) b] = std::max (wfl[v], wmx[v] * ss (3500.0, 6500.0, fc[(size_t) b]));
            }
        }

        void seedStreams()
        {
            rngN.seed (curSeed * 40503u + 5u);
            grng.seed (curSeed * 69069u + 11u);
        }

        void triggerSyl()
        {
            sinceTrig = 0; ++sylCount;
            sylIdx = (sylIdx * 5 + 3) & (kSyl - 1);
            cur = &tab[(size_t) sylIdx];
            sylT = 0.0;
            sylEnv *= 0.35;
            conTimer = (int) (cur->consMs * 0.001 * sr);
            conSvfQ = 1.2;
            conEnv = 0.0;
            // no noise bursts (the struck, snare-like sounds): the consonants are only the nasal hum
            conEnv = 0.0;
            const double tau = std::max (0.001, cur->consMs * 0.001 / 3.0);
            conDecay = std::exp (-1.0 / (tau * sr));
            cConC = svfCoef (cur->consFc, conSvfQ, sr);
        }

        //---------------- glitch ----------------
        inline void glitchStep (double& L, double& R)
        {
            gBuf[0][(size_t) (gW & gMask)] = (float) L;
            gBuf[1][(size_t) (gW & gMask)] = (float) R;
            ++gW;
            if (--gCount <= 0)
            {
                const double beats = kSyncBeats[syncIdx];
                double interval = beats > 0.0 ? 60.0 / hostBpm * beats * sr : sr / std::max(0.05, glitchHz);
                if (beats <= 0.0) interval *= grng.range (0.85, 1.15);
                gCount = std::max (32, (int) interval);
                if (! gActive && gI > 0.01 && grng.uni() < glitchChance) startGlitch();
            }
            if (gActive || gEnv > 1.0e-3)
            {
                gEnv += ((gActive ? 1.0 : 0.0) - gEnv) * (gActive ? gAtt : gRel);
                double eL = 0.0, eR = 0.0;
                switch (gType)
                {
                    case 0:   // stutter, ratcheting down
                    {
                        if (gPos >= gSlice) { gPos = 0; gSlice = std::max ((int) (0.006 * sr), (int) (gSlice * 0.72)); }
                        const double fade = std::min (1.0, std::min ((double) gPos, (double) (gSlice - gPos)) / 24.0);
                        const int idx = gStart + gPos;
                        eL = gBuf[0][(size_t) (idx & gMask)] * fade; eR = gBuf[1][(size_t) (idx & gMask)] * fade;
                        break;
                    }
                    case 1:   // freeze: two overlapping windowed heads on one slice
                    {
                        const double p1 = (double) (gPos % gSlice) / (double) gSlice;
                        const double p2 = p1 < 0.5 ? p1 + 0.5 : p1 - 0.5;
                        const double h1 = sk::hann01 (p1), h2 = sk::hann01 (p2);
                        const int i1 = gStart + (int) (p1 * gSlice), i2 = gStart + (int) (p2 * gSlice);
                        eL = gBuf[0][(size_t) (i1 & gMask)] * h1 + gBuf[0][(size_t) (i2 & gMask)] * h2;
                        eR = gBuf[1][(size_t) (i1 & gMask)] * h1 + gBuf[1][(size_t) (i2 & gMask)] * h2;
                        break;
                    }
                    case 2:   // skip: an earlier moment plays again
                    {
                        const int idx = gW - gSlice;
                        eL = gBuf[0][(size_t) (idx & gMask)]; eR = gBuf[1][(size_t) (idx & gMask)];
                        break;
                    }
                    case 3:   // data burst: a bit pattern at the level of the sound
                    {
                        gBitAcc += gBitRate;
                        if (gBitAcc >= 1.0)
                        {
                            gBitAcc -= 1.0;
                            const uint32_t bit = ((gLfsr >> 0) ^ (gLfsr >> 2) ^ (gLfsr >> 3) ^ (gLfsr >> 5)) & 1u;
                            gLfsr = (gLfsr >> 1) | (bit << 15);
                            gBit = (gLfsr & 1u) ? 1.0 : -1.0;
                        }
                        const double a = std::sqrt (std::max (pw, 0.0)) * 1.6;
                        eL = eR = gBit * a;
                        break;
                    }
                    default: break;   // dropout
                }
                ++gPos;
                if (--gLeft <= 0) gActive = false;
                const double w = gEnv * gAmt;
                L += (eL - L) * w; R += (eR - R) * w;
            }
            else gEnv = 0.0;
        }

        void startGlitch()
        {
            const double u = grng.uni();
            gType = u < 0.30 ? 0 : (u < 0.48 ? 1 : (u < 0.68 ? 2 : (u < 0.82 ? 3 : 4)));
            const double dm = 0.4 + 0.8 * gI;
            gAmt = 0.55 + 0.45 * gI;
            gPos = 0;
            switch (gType)
            {
                case 0: gSlice = (int) (grng.range (0.015, 0.12) * sr); gLeft = (int) (grng.range (0.08, 0.4) * dm * sr); gStart = gW - gSlice; break;
                case 1: gSlice = (int) (grng.range (0.03, 0.09) * sr); gLeft = (int) (grng.range (0.1, 0.5) * dm * sr); gStart = gW - gSlice; gAmt = 0.8 + 0.2 * gI; break;
                case 2: gSlice = (int) (grng.range (0.08, 0.4) * sr); gLeft = (int) (grng.range (0.06, 0.25) * dm * sr); break;
                case 3: gSlice = 0; gLeft = (int) (grng.range (0.006, 0.06) * dm * sr); gBitRate = grng.range (2000.0, 12000.0) / sr; gBitAcc = 0.0; gLfsr = 0xACE1u + (uint32_t) grng.below (4000); gAmt = 0.4 + 0.6 * gI; break;
                default: gSlice = 0; gLeft = (int) (grng.range (0.015, 0.14) * dm * sr); gAmt = std::min (1.0, 0.5 + 0.5 * gI) ; break;
            }
            if (gType == 4) { gAmt = 0.6 + 0.4 * gI; }
            gSlice = std::max (gSlice, 16);
            gLeft = std::max (gLeft, 32);
            gActive = true;
            ++gCountTotal;
        }

        //---------------- control rate ----------------
        void control()
        {
            const auto P = [this] (int i) { return (double) prm[(size_t) i]; };
            const double k = snap ? 1.0 : 0.07;
            const auto sm = [k] (double& s, double t) { s += (t - s) * k; };

            sm (sA, P (pAwakening) * 0.01);
            sm (sIntone, P (pIntone) * 0.01);
            sm (sVoc, P (pVocoder) * 0.01);
            sm (sCant, P (pCant) * 0.01);
            sm (sChoir, P (pChoir) * 0.01);
            sm (sDepth, P (pDepth) * 0.01);
            sm (sMetal, P (pMetal) * 0.01);
            sm (sCrush, P (pCrush) * 0.01);
            sm (sGlitch, P (pGlitch) * 0.01);
            sm (sChamber, P (pChamber) * 0.01);
            sm (sMix, P (pMix) * 0.01);
            sm (sOut, sk::dbToLin (P (pOutput)));
            sm (sDetune, P (pDetune));
            const double A = sA;
            const int n = kCtl;
            const double wFx = ss (0.1, 0.9, A);

            const auto put = [&] (Ramp& r, double t) { if (snap) r.snapTo (t); else r.to (t, n); };
            put (rV, ss (0.0, 0.55, A) * sVoc);
            put (rC, ss (0.2, 0.8, A) * sCant);
            put (rH, ss (0.4, 1.0, A) * sChoir * 0.55);
            sMight += ((P (pMight) * 0.01) - sMight) * k;
            put (rD, wFx * std::min (1.5, sDepth + 0.4 * sMight));
            put (rMetal, wFx * sMetal);
            put (rCrush, wFx * sCrush);
            put (rChamber, wFx * sChamber * 0.8);
            put (rDry, 1.0 - sMix * ss (0.05, 0.9, A));
            put (rMix, sMix);
            put (rOut, sOut);
            const int room = (int) std::lround (P (pRoom));
            put (rRoomA, room == 0 ? 1.0 : 0.0);
            put (rRoomB, room == 1 ? 1.0 : 0.0);

            gI = sGlitch * wFx;
            glitchHz = P (pGlitchRate);
            glitchChance = P (pGlitchChance) * 0.01;
            syncIdx = juceClampInt ((int) std::lround (P (pGlitchSync)), 0, 4);
            gAtt = 1.0 - sk::timeCoef (0.0015, sr);
            gRel = 1.0 - sk::timeCoef (0.004, sr);

            limiter.setCeiling (sk::dbToLin (P (pCeiling)));
            {
                static constexpr double gateOff[5] = { 0.0, 0.0, -2.0, -4.0, -8.0 };
                const int vt = juceClampInt ((int) std::lround (P (pVoice)), 0, 4);
                if (vt != voiceApplied) tuneBands (vt);
                gateLin = sk::dbToLin (P (pGate) + gateOff[vt]);
                const double mt = sMight * wFx;
                slam.set (mt * 0.8, mt * 0.7, mt * 0.5, mt);
            }
            carrierType = juceClampInt ((int) std::lround (P (pCarrier)), 0, 3);

            // the note
            const int key = juceClampInt ((int) std::lround (P (pRoot)), 0, 11);
            const int oct = juceClampInt ((int) std::lround (P (pOctave)), 1, 4);
            const double midi = 12.0 * (oct + 1) + key;
            rootHz = 440.0 * std::pow (2.0, (midi - 69.0) / 12.0);
            const int scale = juceClampInt ((int) std::lround (P (pScale)), 0, 4);
            const int nN = kScaleN[scale];
            const double loose = 1.0 - sIntone;

            // syllable machine: pace, progress and the wandering inflection
            const double rate = 2.0 + 10.0 * P (pCadence) * 0.01;
            minGap = (int) (0.55 / rate * sr);
            maxLen = (int) (1.5 / rate * sr);
            sylT += kCtl / sr;
            const double dur = 0.8 / rate;
            const double u = std::min (1.0, sylT / dur);
            const double tgtWander = cur->c0 + (cur->c1 - cur->c0) * u;
            wander += (tgtWander - wander) * 0.15;
            const double wanderSt = wander * loose * 1.6;

            // vocoder chant stack
            {
                const int uni = std::max (1, std::min ((int) std::lround (P (pUnison)), kOsc / nN));
                const double cents = sDetune;
                for (int i = 0; i < kOsc; ++i)
                {
                    const int note = i % nN, uidx = i / nN;
                    const bool active = uidx < uni;
                    double spread = uidx == 0 ? 0.0 : slotSpread[(size_t) i];
                    slotLfoPh[(size_t) i] += slotLfoRate[(size_t) i] * kCtl / sr;
                    slotLfoPh[(size_t) i] -= std::floor (slotLfoPh[(size_t) i]);
                    const double drift = std::sin (sk::twoPi * slotLfoPh[(size_t) i]) * 4.0 * loose;
                    const double st = kScaleInt[scale][note] + wanderSt * 0.8 + (cents * spread + drift) * 0.01;
                    const double fT = sk::clampd (rootHz * std::pow (2.0, st / 12.0), 20.0, sr * 0.2);
                    const double wgt = note == 0 ? 1.0 : 0.7;
                    const double aT = active ? wgt / std::sqrt ((double) (uni * nN)) : 0.0;
                    if (snap) { slotF[(size_t) i] = fT; slotA[(size_t) i] = aT; }
                    else { slotF[(size_t) i] += (fT - slotF[(size_t) i]) * 0.2; slotA[(size_t) i] += (aT - slotA[(size_t) i]) * 0.12; }
                    if (slotA[(size_t) i] < 1.0e-5 && aT == 0.0) slotA[(size_t) i] = 0.0;
                    slotInc[(size_t) i] = slotF[(size_t) i] / sr;
                }
                // comb-noise carrier: pitched hiss on the first notes
                nCombs = std::min (kCombs, nN);
                combFb = 0.975;
                combNorm = std::sqrt (1.0 - combFb * combFb) / std::sqrt ((double) nCombs) * 0.8;
                for (int c = 0; c < nCombs; ++c)
                {
                    combW[(size_t) c] = 1.0;
                    for (int s = 0; s < 2; ++s)
                    {
                        const double f = slotF[(size_t) c] * std::pow (2.0, (s ? 1.0 : -1.0) * cents * 0.004 / 12.0);
                        const double d = sk::clampd (sr / std::max (f, 20.0), 8.0, sr * 0.05);
                        combD[(size_t) (c * 2 + s)] = d;
                    }
                }
                // the high bands hiss a little more when the voice is sibilant
                sibilant = sk::clampd (bandEnv[(size_t) (kBands - 3)].v / (bandEnv[(size_t) (kBands / 2)].v + 1.0e-6) * 0.5, 0.0, 1.0);
            }

            // cant voice
            {
                double degSt = (loose > 0.12 && cur->alt) ? (double) kScaleInt[scale][cur->degree % nN] : 0.0;
                const double st = degSt + wander * loose * 1.6;
                const double fT = sk::clampd (rootHz * std::pow (2.0, st / 12.0), 20.0, sr * 0.2);
                if (snap) cF = fT; else cF += (fT - cF) * 0.25;
                incL = cF * (1.0 - 0.0012) / sr; incR = cF * (1.0 + 0.0012) / sr;
                double v1, v2, v3;
                const Vowel& a = kVowelTab[cur->vA];
                const Vowel& b = kVowelTab[cur->vB];
                const double vu = ss (0.0, 1.0, u);
                v1 = a.f1 + (b.f1 - a.f1) * vu; v2 = a.f2 + (b.f2 - a.f2) * vu; v3 = a.f3 + (b.f3 - a.f3) * vu;
                double tgtAmp = 1.0;
                if (cur->cons == 3 && conTimer > 0) { v1 = 270.0; v2 = 1100.0; v3 = 2300.0; tgtAmp = 0.55; }
                conTimer -= kCtl;
                for (int i = 0; i < 3; ++i) {}
                if (snap) { vNow[0] = v1; vNow[1] = v2; vNow[2] = v3; vowelAmp = tgtAmp; }
                else { vNow[0] += (v1 - vNow[0]) * 0.3; vNow[1] += (v2 - vNow[1]) * 0.3; vNow[2] += (v3 - vNow[2]) * 0.3; vowelAmp += (tgtAmp - vowelAmp) * 0.3; }
                cC1 = svfCoef (vNow[0], 6.0, sr);
                cC2 = svfCoef (vNow[1], 9.0, sr);
                cC3 = svfCoef (vNow[2], 12.0, sr);
                // how loud your voice is now against its recent peak
                const double nl = sk::clampd (envFast.v / std::max (peak, 1.0e-4), 0.0, 1.0);
                loudSm += (std::sqrt (nl) - loudSm) * 0.25;
            }

            // choir
            {
                const double vph = vowelPh;
                vowelPh += kCtl / sr / 14.0; vowelPh -= std::floor (vowelPh);
                static const int seq[4] = { 0, 3, 4, 1 };
                const double pos = vph * 4.0;
                const int i0 = (int) pos % 4, i1 = (i0 + 1) % 4;
                const double fr = ss (0.0, 1.0, pos - std::floor (pos));
                const Vowel& a = kVowelTab[seq[i0]];
                const Vowel& b = kVowelTab[seq[i1]];
                hC1 = svfCoef (a.f1 + (b.f1 - a.f1) * fr, 7.0, sr);
                hC2 = svfCoef (a.f2 + (b.f2 - a.f2) * fr, 8.0, sr);
                hC3 = svfCoef (a.f3 + (b.f3 - a.f3) * fr, 10.0, sr);
                for (int i = 0; i < 8; ++i)
                {
                    const int note = i % nN;
                    const double st = kScaleInt[scale][note] + hDet[(size_t) i] * 0.01 + wanderSt * 0.3;
                    const double f = sk::clampd (rootHz * std::pow (2.0, st / 12.0) * (i < 4 ? 1.0 : 2.0), 20.0, sr * 0.2);
                    if (snap) hF[(size_t) i] = f; else hF[(size_t) i] += (f - hF[(size_t) i]) * 0.2;
                    hInc[(size_t) i] = hF[(size_t) i] / sr;
                }
            }

            // sub-octave
            {
                double f = rootHz * 0.5;
                if (f < 28.0) f = rootHz;
                subInc = f / sr;
            }

            // metal: tuned to the root
            {
                ringInc = rootHz * 4.0 / sr;
                metalD = sk::clampd (sr / rootHz, 8.0, sr * 0.05);
                metalFb = 0.45 + 0.4 * sMetal;
                if (sMetal > 0.01)
                    for (int c = 0; c < 2; ++c) tin[c].peaking (sr, std::min (rootHz * 7.0, 7000.0), 6.0, 9.0 * sMetal);
                else for (int c = 0; c < 2; ++c) tin[c].bypass();
            }

            // crush
            {
                const double c = sCrush;
                const double bits = 16.0 - 11.0 * c;
                crushLevels = std::pow (2.0, bits - 1.0);
                const double hold = 1.0 + 11.0 * std::pow (c, 1.5);
                crushStep = 1.0 / hold;
            }

            // level match: the machine sits where your voice did
            if (pin > 1.0e-8 && pw > 1.0e-10)
            {
                const double tgt = sk::clampd (std::sqrt (pin / pw) * 0.85, 0.05, 10.0);
                agc += (tgt - agc) * (tgt < agc ? 0.08 : 0.012);
            }
            snap = false;
        }

        static int juceClampInt (int x, int lo, int hi) { return x < lo ? lo : (x > hi ? hi : x); }

        //======================================================================
        double sr = 48000.0;
        int ctl = 0;
        bool snap = true;
        std::array<float, kNumParams> prm {};
        unsigned int curSeed = 1u;
        double hostBpm = 120.0;

        // smoothed parameters and ramps
        double sA = 0.7, sIntone = 0.85, sVoc = 0.8, sCant = 0.45, sChoir = 0.35, sDepth = 0.35, sMetal = 0.25, sCrush = 0.0,
               sGlitch = 0.15, sChamber = 0.3, sMix = 1.0, sOut = 1.0, sDetune = 25.0;
        Ramp rV, rC, rH, rD, rMetal, rCrush, rChamber, rDry, rMix, rOut, rRoomA, rRoomB;

        // analysis
        sk::Env envFast, envSlow;
        std::array<sk::Env, kBands> bandEnv;
        std::array<sk::Biquad, kBands> anBp;
        std::array<std::array<sk::Biquad, kBands>, 2> carBp;
        std::array<double, kBands> fc {}, wn {};
        double peak = 0.0, peakC = 0.9999, gateLin = 0.004, sibilant = 0.0;
        bool act = false;
        int sinceTrig = 1 << 20, minGap = 4000, maxLen = 10000;
        double dn = 1.0e-13;

        // note
        double rootHz = 73.4;
        double wander = 0.0;

        // chant stack
        int carrierType = 0, nCombs = 2;
        std::array<double, kOsc> ph {}, slotInc {}, slotA {}, slotF {}, slotSpread {}, slotPw {}, slotLfoRate {}, slotLfoPh {}, slotGl {}, slotGr {};
        std::array<sk::Ring, kCombs * 2> voiceComb;
        std::array<double, kCombs> combW {};
        std::array<double, kCombs * 2> combD {};
        double combFb = 0.975, combNorm = 0.1;

        // cant
        std::array<Syllable, kSyl> tab {};
        const Syllable* cur = nullptr;
        int sylIdx = 0, sylCount = 0, conTimer = 0, conType = 0;
        double sylT = 0.0, sylEnv = 0.0, conEnv = 0.0, conDecay = 0.99, conGain = 1.0, conSvfQ = 1.0, loudSm = 0.0, vowelAmp = 1.0;
        double aSylAtt = 0.01, aSylRel = 0.001;
        double cF = 73.4, cphL = 0.0, cphR = 0.0, incL = 0.001, incR = 0.001;
        std::array<double, 3> vNow { 600.0, 1200.0, 2400.0 };
        SvfC cC1, cC2, cC3, cConC;
        std::array<std::array<Svf, 3>, 2> cf;
        Svf conSvf;

        // choir
        std::array<double, 8> hph {}, hInc {}, hF {}, hDet {}, hPh0 {}, hGl {}, hGr {};
        std::array<std::array<Svf, 3>, 2> hf;
        SvfC hC1, hC2, hC3;
        double chEnv = 0.0, aChAtt = 0.001, aChRel = 0.0001, vowelPh = 0.0, vowelPh0 = 0.0;

        // sub
        double subPh = 0.0, subInc = 0.001, subEnv = 0.0, aSubAtt = 0.001, aSubRel = 0.0002;

        // metal, crush
        std::array<sk::Ring, 2> combRing;
        std::array<sk::Biquad, 2> tin;
        double ringPh = 0.0, ringInc = 0.01, metalD = 100.0, metalFb = 0.5;
        double crushL = 0.0, crushR = 0.0, crushPh = 0.0, crushStep = 1.0, crushLevels = 32768.0;

        // level match
        sk::Slam slam;
        int voiceApplied = 0;
        double sMight = 0.0;
        double pin = 0.0, pw = 0.0, pK = 0.0005, agc = 1.0;

        // glitch
        sk::Rng grng, rngN;
        std::array<std::vector<float>, 2> gBuf;
        int gN = 65536, gMask = 65535, gW = 0, gCount = 1000, gPos = 0, gLeft = 0, gSlice = 1000, gStart = 0, gType = 0, gCountTotal = 0, syncIdx = 0;
        bool gActive = false;
        double gEnv = 0.0, gAmt = 1.0, gI = 0.0, glitchHz = 2.0, glitchChance = 0.5, gAtt = 0.05, gRel = 0.02, gBitRate = 0.2, gBitAcc = 0.0, gBit = 1.0;
        uint32_t gLfsr = 0xACE1u;

        // chamber, output
        sk::Fdn8 rvA, rvB;
        sk::Limiter limiter;
        sk::Delta delta;
        sk::Spatial spatial;
        sk::Bus bus;
        sk::Pan panL, panR;
        double dcC = 0.999;
        std::array<double, 2> dcS {};
        double outLvl = 0.0, inLvl = 0.0, vocView = 0.0, cantView = 0.0, choirView = 0.0;
    };
}
