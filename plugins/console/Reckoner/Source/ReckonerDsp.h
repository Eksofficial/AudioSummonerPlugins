#pragma once

// Reckoner DSP (plain C++, no JUCE): a six-node EQ (low shelf, four bells, high shelf; a high-pass and a low-pass; every node can be dynamic and the
// whole EQ can work on Mid or Side only), a compressor (a Character that blends listening to the input with listening to its own output, a
// sidechain high-pass, a knee, parallel mix, auto makeup; before or after the EQ), Carve (eight bands ducked where another instance on the same
// channel is louder) and a look-ahead limiter. A 32-band analyser reads the sound before and after for the window and for Carve.
//
//   dynamic node: a band-pass at the node's frequency measures that band; above the Dynamic Threshold the node's gain moves by Dynamic x 12 dB
//                 (negative cuts more the louder the band is; positive lifts), smoothed (8 ms attack, 120 ms release).
//   compressor:   gain reduction (dB) from the level the detector sees: level_in - Character x last gain reduction (a feedback detector at 100),
//                 a soft knee, smoothed in dB with the attack and release. Linked: both channels get the same gain. Peak: the level is the peak
//                 held for 13 ms (a cycle of a low note) and then falling, so a steady tone gets the dial's ratio; the slope makes up for
//                 Character's feedback, so the static ratio is the dial's at any Character. Auto Makeup adds back half of the average reduction
//                 (followed over about a second), so a sound under the threshold is left as it is.
//   Carve:        Send writes this instance's eight band levels to a channel (ReckonerLink.h); Receive reads the channel and, in each band, turns this
//                 sound down by Depth x 12 dB x clamp ((theirs - ours + 6) / 18).
// Latency is the limiter's (1.5 ms) plus the compressor's Look-ahead plus, with Phase on Linear, the EQ's (ReckonerLin.h).

#include "SkDsp.h"
#include "SkMeter.h"
#include "SkSpectrum.h"
#include "ReckonerSpec.h"
#include "SkSpatial.h"
#include "ReckonerParams.h"
#include "ReckonerLink.h"
#include "ReckonerMb.h"
#include "ReckonerLin.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstring>
#include <memory>
#include <string>
#include <vector>
#include <cstdint>

namespace rkn
{
    struct Coef { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; };
    struct Bq
    {
        Coef c; double z1 = 0, z2 = 0;
        inline double process (double x) { const double y = c.b0 * x + z1; z1 = c.b1 * x - c.a1 * y + z2; z2 = c.b2 * x - c.a2 * y; return y; }
        void reset() { z1 = z2 = 0; }
    };
    inline Coef norm (double b0, double b1, double b2, double a0, double a1, double a2) { return { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 }; }
    inline Coef peakingRbj (double sr, double f, double gDb, double q)
    {
        const double A = std::pow (10.0, gDb / 40.0), w = 6.283185307179586 * std::min (f, sr * 0.49) / sr, al = std::sin (w) / (2.0 * q), c = std::cos (w);
        return norm (1.0 + al * A, -2.0 * c, 1.0 - al * A, 1.0 + al / A, -2.0 * c, 1.0 - al / A);
    }
    inline Coef lowShelfRbj (double sr, double f, double gDb, double q)
    {
        const double A = std::pow (10.0, gDb / 40.0), w = 6.283185307179586 * std::min (f, sr * 0.49) / sr, al = std::sin (w) / (2.0 * q), c = std::cos (w), s = 2.0 * std::sqrt (A) * al;
        return norm (A * ((A + 1) - (A - 1) * c + s), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - s), (A + 1) + (A - 1) * c + s, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - s);
    }
    inline Coef highShelfRbj (double sr, double f, double gDb, double q)
    {
        const double A = std::pow (10.0, gDb / 40.0), w = 6.283185307179586 * std::min (f, sr * 0.49) / sr, al = std::sin (w) / (2.0 * q), c = std::cos (w), s = 2.0 * std::sqrt (A) * al;
        return norm (A * ((A + 1) + (A - 1) * c + s), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - s), (A + 1) - (A - 1) * c + s, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - s);
    }
    // 1.20.0: bells and shelves that keep their analog shape up to the top of the range (after Vicanek, "Matched Second Order Digital Filters", 2016).
    // The poles are placed by impulse invariance (not squeezed toward Nyquist the way the bilinear transform squeezes them), and the zeros are chosen so
    // the magnitude matches the analog filter exactly at 0 Hz, at the node and at Nyquist. A 12 kHz bell at 48 kHz now reaches +3.6 dB at 20 kHz (as the
    // analog one does) instead of +0.9. Below a few kHz it is the same filter as before. If the poles would sit past Nyquist the old design is used.
    template <typename Mag2>
    inline bool matched (double w0, double wp, double qp, Mag2 T, Coef& out)
    {
        if (! (wp > 0.0) || wp > 0.9 * 3.141592653589793 || w0 > 0.95 * 3.141592653589793) return false;
        const double z = 1.0 / (2.0 * qp), e = std::exp (-z * wp);
        const double a1 = z <= 1.0 ? -2.0 * e * std::cos (std::sqrt (1.0 - z * z) * wp) : -2.0 * e * std::cosh (std::sqrt (z * z - 1.0) * wp), a2 = e * e;
        const double A0 = (1.0 + a1 + a2) * (1.0 + a1 + a2), A1 = (1.0 - a1 + a2) * (1.0 - a1 + a2), A2 = -4.0 * a2;
        const double p1 = std::sin (0.5 * w0) * std::sin (0.5 * w0), p0 = 1.0 - p1, p2 = 4.0 * p0 * p1;
        const double B0 = T (0.0) * A0, B1 = T (3.141592653589793) * A1;
        if (p2 < 1.0e-12) return false;
        const double B2 = (T (w0) * (A0 * p0 + A1 * p1 + A2 * p2) - B0 * p0 - B1 * p1) / p2;
        const double r0 = std::sqrt (std::max (0.0, B0)), r1 = std::sqrt (std::max (0.0, B1)), W = 0.5 * (r0 + r1), disc = W * W + B2;
        if (disc < 0.0) return false;
        const double b0 = 0.5 * (W + std::sqrt (disc)), b1 = 0.5 * (r0 - r1), b2 = b0 > 1.0e-15 ? -B2 / (4.0 * b0) : 0.0;
        if (! std::isfinite (b0) || ! std::isfinite (b2)) return false;
        out = { b0, b1, b2, a1, a2 };
        return true;
    }
    // a cut is the exact inverse of the boost of the same size (true of the analog bells and shelves): designed as the boost and turned over, so its narrow
    // zeros are placed as accurately as a boost's poles
    inline Coef invert (const Coef& c) { return { 1.0 / c.b0, c.a1 / c.b0, c.a2 / c.b0, c.b1 / c.b0, c.b2 / c.b0 }; }
    inline Coef peaking (double sr, double f, double gDb, double q)
    {
        if (gDb < 0.0) { const Coef b = peaking (sr, f, -gDb, q); return invert (b); }
        const double A = std::pow (10.0, gDb / 40.0), w0 = 6.283185307179586 * std::min (f, sr * 0.49) / sr;
        auto T = [&] (double w) { const double W = w / w0, u = 1.0 - W * W, n = A * W / q, d = W / (A * q); return (u * u + n * n) / (u * u + d * d); };
        Coef c; if (matched (w0, w0, A * q, T, c)) return c;
        return peakingRbj (sr, f, gDb, q);
    }
    inline Coef lowShelf (double sr, double f, double gDb, double q)
    {
        if (gDb < 0.0) { const Coef b = lowShelf (sr, f, -gDb, q); return invert (b); }
        const double A = std::pow (10.0, gDb / 40.0), w0 = 6.283185307179586 * std::min (f, sr * 0.49) / sr;
        auto T = [&] (double w) { const double W = w / w0, W2 = W * W, k = A * W2 / (q * q); return A * A * ((A - W2) * (A - W2) + k) / ((1.0 - A * W2) * (1.0 - A * W2) + k); };
        Coef c; if (q <= 2.0 && matched (w0, w0 / std::sqrt (A), q, T, c)) return c;                       // a very resonant shelf (Q over 2) keeps the old design
        return lowShelfRbj (sr, f, gDb, q);
    }
    inline Coef highShelf (double sr, double f, double gDb, double q)
    {
        if (gDb < 0.0) { const Coef b = highShelf (sr, f, -gDb, q); return invert (b); }
        const double A = std::pow (10.0, gDb / 40.0), w0 = 6.283185307179586 * std::min (f, sr * 0.49) / sr;
        // a high shelf is A^2 over the low shelf of the same size (exactly, in analog): its zeros come from the low shelf's poles (placed by impulse
        // invariance, below the node) and its poles from the fitted zeros, so nothing has to sit past Nyquist
        auto T = [&] (double w) { const double W = w / w0, W2 = W * W, k = A * W2 / (q * q); return A * A * ((A - W2) * (A - W2) + k) / ((1.0 - A * W2) * (1.0 - A * W2) + k); };
        Coef c;
        if (q <= 2.0 && matched (w0, w0 / std::sqrt (A), q, T, c))
        {
            Coef h = invert (c); const double A2 = A * A; h.b0 *= A2; h.b1 *= A2; h.b2 *= A2;
            if (std::abs (h.a2) < 1.0 && std::abs (h.a1) < 1.0 + h.a2) return h;
        }
        return highShelfRbj (sr, f, gDb, q);
    }
    inline Coef highpass (double sr, double f, double q = 0.70710678)
    {
        const double w = 6.283185307179586 * std::min (f, sr * 0.49) / sr, al = std::sin (w) / (2.0 * q), c = std::cos (w);
        return norm ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    inline Coef lowpass (double sr, double f, double q = 0.70710678)
    {
        const double w = 6.283185307179586 * std::min (f, sr * 0.49) / sr, al = std::sin (w) / (2.0 * q), c = std::cos (w);
        return norm ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    inline Coef bandpass (double sr, double f, double q)                                        // constant 0 dB peak
    {
        const double w = 6.283185307179586 * std::min (f, sr * 0.49) / sr, al = std::sin (w) / (2.0 * q), c = std::cos (w);
        return norm (al, 0.0, -al, 1 + al, -2 * c, 1 - al);
    }
    inline Coef notch (double sr, double f, double q)
    {
        const double w = 6.283185307179586 * std::min (f, sr * 0.49) / sr, al = std::sin (w) / (2.0 * q), c = std::cos (w);
        return norm (1.0, -2.0 * c, 1.0, 1.0 + al, -2.0 * c, 1.0 - al);
    }
    inline double magDb (const Coef& k, double f, double sr)
    {
        const double w = 6.283185307179586 * f / sr, c1 = std::cos (w), s1 = std::sin (w), c2 = std::cos (2 * w), s2 = std::sin (2 * w);
        const double nr = k.b0 + k.b1 * c1 + k.b2 * c2, ni = -(k.b1 * s1 + k.b2 * s2), dr = 1.0 + k.a1 * c1 + k.a2 * c2, di = -(k.a1 * s1 + k.a2 * s2);
        return 10.0 * std::log10 ((nr * nr + ni * ni) / std::max (1.0e-30, dr * dr + di * di));
    }

    class Dsp
    {
    public:
        enum Command { cmdNone = 0 };
        static constexpr int kBands = 32;
        struct View
        {
            std::array<float, kBands> inBands {}, outBands {};     // dB, 0 = a full-scale sine
            std::array<float, sk::SpecAnalyser::kCols> specIn {}, specOut {};   // the live spectrum, as Matterize draws it (SkSpectrum.h)
            std::array<float, sk::SpecAnalyser::kCols> specLearn {};             // the input for LEARN: the same columns, finer, untilted (ReckonerSpec.h)
            std::array<float, kNodes> nodeLevel {}, nodeOffset {}; // each node's band level (dB) and what its dynamic adds now (dB)
            std::array<float, 8> carveCut {}, partner {}, own {};  // Carve: what is taken off each band (dB), what the other instance sends, what this one measures
            std::array<float, kHelpers> helperGain {};             // the Fix layer: what each helper takes off now (dB)
            std::array<float, 4> mbGr {}, mbLevel {}; int mbBands = 0;   // the multiband compressor: what each band takes off (dB) and its level (dB); 0 = single band
            float gr = 0.0f, inLevel = 0.0f, outLevel = 0.0f, lufs = -70.0f;
            bool carveLive = false;
            // 1.15.0: the nodes as they are NOW (frequency, gain with the dynamic and Gale added, Q), whether a node follows the sound, how much of its gain is in (0..1.5) and how far its peak (or dip) sticks out (dB)
            std::array<float, kNodes> nodeF {}, nodeG {}, nodeQ {}, trkLevel {}, trkExcess {};
            std::array<bool, kNodes> trkOn {};
            // 1.16.0: Gale: how far the EQ is from the Calm curve toward the Gale curve now (0..1, before the Gale amount), and the level that drives it (dB)
            float galeMorph = 0.0f, galeLevelDb = -120.0f;
        };

        // ---- the shared maths (also for the window)
        static double bandHz (int b) { return 30.0 * std::pow (16000.0 / 30.0, (double) b / (double) (kBands - 1)); }
        static double responseDb (const float* v, double f, double sr = 48000.0)
        {
            double db = 0.0;
            for (int k = 0; k < kNodes; ++k) db += magDb (nodeCoef (v, k, sr, 0.0), f, sr);
            if (v[pHP] > 21.0f) db += magDb (highpass (sr, v[pHP]), f, sr);                              // one 12 dB section
            if (v[pLP] < 19990.0f) db += magDb (lowpass (sr, v[pLP]), f, sr);
            return db;
        }
        // ALL NODES (1.9.0): the global dials folded into a copy of the parameters (used by the engine and by the window's drawing)
        static void applyAll (float* v)
        {
            const bool absolute = v[pAllMode] > 0.5f;
            const float fo = v[pAllF], gd = v[pAllG], qd = v[pAllQ], dd = v[pAllD], td = v[pAllDT];
            if (! absolute && fo == 0.0f && gd == 0.0f && qd == 0.0f && dd == 0.0f && td == 0.0f) return;
            for (int k = 0; k < kNodes; ++k)
            {
                if (fo != 0.0f) v[pF (k)] = std::clamp (v[pF (k)] * std::pow (2.0f, fo), 20.0f, 20000.0f);
                if (std::clamp ((int) (v[pType (k)] + 0.5f), 0, 5) <= tHighShelf && gd != 0.0f && std::abs (v[pG (k)]) > 0.05f)      // a node left at 0 dB is unused: it stays unused
                {
                    v[pG (k)] = std::clamp (v[pG (k)] + gd, -18.0f, 18.0f); v[pGaleG0 + k] = std::clamp (v[pGaleG0 + k] + gd, -18.0f, 18.0f);
                }
                const float qf = std::pow (2.0f, qd / 50.0f);
                v[pQ (k)] = std::clamp (absolute ? qf : v[pQ (k)] * qf, 0.3f, 8.0f);
                v[pD (k)] = std::clamp (absolute ? dd : v[pD (k)] + dd, -100.0f, 100.0f);
                v[pDT (k)] = std::clamp (absolute ? -30.0f + td : v[pDT (k)] + td, -60.0f, 0.0f);
            }
        }
        static Coef nodeCoef (const float* v, int k, double sr, double dynDb)
        {
            const double f = v[pF (k)], g = v[pG (k)] + dynDb, q = v[pQ (k)];
            const int ty = std::clamp ((int) (v[pType (k)] + 0.5f), 0, 5);
            if (ty == tNotch) return notch (sr, f, std::max (0.3, q));
            if (ty == tLowCut) return highpass (sr, f, std::max (0.3, q) * 0.9);                       // Q 0.7 is a plain 12 dB cut
            if (ty == tHighCut) return lowpass (sr, f, std::max (0.3, q) * 0.9);
            if (std::abs (g) < 0.01) return {};
            return ty == tLowShelf ? lowShelf (sr, f, g, q) : (ty == tHighShelf ? highShelf (sr, f, g, q) : peaking (sr, f, g, q));
        }
        static double compGr (double inDb, double thr, double ratio, double knee)
        {
            const double over = inDb - thr, slope = 1.0 - 1.0 / std::max (1.0, ratio);
            if (knee > 0.01 && over > -knee * 0.5 && over < knee * 0.5) return slope * (over + knee * 0.5) * (over + knee * 0.5) / (2.0 * knee);
            return over <= 0.0 ? 0.0 : over * slope;
        }

        void prepare (double sampleRate)
        {
            sr = sampleRate; mb.prepare (sr);
            for (int b = 0; b < kBands; ++b) for (int c = 0; c < 2; ++c) { an[(size_t) c][(size_t) b].c = bandpass (sr, bandHz (b), 4.2); an[(size_t) c][(size_t) b].reset(); pw[(size_t) c][(size_t) b] = 0.0; }
            for (int k = 0; k < kNodes; ++k) { det[(size_t) k].c = bandpass (sr, 1000.0, 1.0); det[(size_t) k].reset(); }
            for (int h = 0; h < kHelpers; ++h) { hDet[(size_t) h].c = bandpass (sr, 1000.0, 2.0); hDet[(size_t) h].reset(); }
            for (auto& l : lim) l.prepare (sr, 1.5, 80.0, true);
            lin.prepare (sr); linMode = 0; laN = 0;
            maxLa = (int) std::lround (0.010 * sr) + 1;
            la.init (maxLa + 2); thruD.init (maxLa + LinEq::latencyFor (2, sr) + 8);
            meter.prepare (sr); specIn.prepare (sr); specOut.prepare (sr); specLearn.prepare (sr);
            kPow = 1.0 - std::exp (-1.0 / (0.1 * sr));
            for (int i = 0; i < kNumParams; ++i) pv[(size_t) i] = kParams[i].def;
            cached = false; snapped = false; gSnap = false; smK = 1.0 - sk::timeCoef (0.010, sr);
            if (! link) link = std::make_shared<Link>();   // Carve's shared file is opened here, not on the audio thread when Carve is first switched on
            reset();
        }
        void reset()
        {
            for (auto& ch : eq) for (auto& b : ch) b.reset();
            for (auto& b : hp) b.reset(); for (auto& b : lp) b.reset(); for (auto& b : scHp) b.reset();
            for (auto& ch : carve) for (auto& b : ch) b.reset();
            for (auto& ch : an) for (auto& b : ch) b.reset();
            for (auto& ch : pw) for (auto& v : ch) v = 0.0;
            for (auto& b : det) b.reset();
            for (auto& b : hDet) b.reset(); for (auto& c : hq) for (auto& b : c) b.reset();
            for (int h = 0; h < kHelpers; ++h) { hPw[h] = 0.0; hMean[h] = -120.0; hGain[h] = 0.0; hRaw[h] = 0.0; hAct[h] = false; } bPw = 0.0; aMean = -120.0; aMeanSeed = true;
            for (auto& l : lim) l.reset();
            lin.reset(); la.reset(); thruD.reset();
            meter.reset(); specIn.reset(); specOut.reset(); specLearn.reset();
            grS = 0.0; grPrev = 0.0; pkEnv = 0.0; pkHold = 0; grMean = 0.0; mb.reset(); tick = 0; for (auto& v : nodeEnv) v = 0.0; for (auto& v : nodeOff) v = 0.0; for (auto& v : cutNow) v = 0.0; for (auto& v : cutWant) v = 0.0;
            inPk = outPk = 0.0;
        }
        void regenerate (unsigned int) {}
        void setOutput (sk::OutMode, double) {}
        void command (int) {}
        void setTransport (double, double, bool) {}
        int getLatencySamples() const { return lim[0].latency() + laN + lin.latency(); }
        int maxLatencySamples() const { return lim[0].latency() + maxLa + LinEq::latencyFor (2, sr); }

        void setParams (const float* v)
        {
            if (cached && std::memcmp (v, last, sizeof last) == 0) return;
            std::memcpy (last, v, sizeof last); cached = true; dirty = true;
            thresh = v[pCompThresh]; ratio = v[pRatio]; knee = v[pKnee]; character = v[pCharacter] * 0.01; compMix = v[pCompMix] * 0.01; compOn = v[pCompOn] > 0.5f;
            makeupDb = v[pMakeup]; autoOn = v[pAuto] > 0.5f; order = v[pOrder] > 0.5f ? 1 : 0; eqMode = std::clamp ((int) (v[pEqMode] + 0.5f), 0, 2);
            carveMode = std::clamp ((int) (v[pCarveMode] + 0.5f), 0, 2); carveSlot = std::clamp ((int) (v[pCarveSlot] + 0.5f), 0, 7); carveDepth = v[pCarveDepth] * 0.01;
            outG = sk::dbToLin (v[pOutput]);
            laN = std::clamp ((int) std::lround ((double) v[pLook] * 0.001 * sr), 0, maxLa);
            linMode = std::clamp ((int) (v[pPhase] + 0.5f), 0, 2); lin.setMode (linMode);
            ceilLin = sk::dbToLin (v[pCeiling]);
            for (auto& l : lim) l.setCeiling (thru ? 1.0e12 : ceilLin);
            const double aa = std::exp (-1.0 / (std::max (0.05, (double) v[pAttack]) * 0.001 * sr)), rr = std::exp (-1.0 / (std::max (1.0, (double) v[pRelease]) * 0.001 * sr));
            atkC = aa; relC = rr;
            holdN = (int) std::lround (0.013 * sr); pkRel = std::exp (-1.0 / (0.005 * sr)); mkK = 1.0 - std::exp (-1.0 / (1.0 * sr));
            detRms = v[pDetMode] > 0.5f; tilt = v[pTilt]; listen = v[pListen] > 0.5f;
            cvDirty = true; cvAtk = std::max (0.005, (double) v[pCvAtk] * 0.001); cvRel = std::max (0.02, (double) v[pCvRel] * 0.001); cvQ = v[pCvWidth];
            { const int rg = std::clamp ((int) (v[pCvRange] + 0.5f), 0, 3); for (int i = 0; i < 8; ++i) rangeOn[i] = rg == 0 || (rg == 1 && i <= 2) || (rg == 2 && i >= 3 && i <= 5) || (rg == 3 && i >= 6); }
            cv2Slot = std::clamp ((int) (v[pCv2Slot] + 0.5f), 0, 8) - 1; cv2Depth = v[pCv2Depth] * 0.01; cv3Slot = std::clamp ((int) (v[pCv3Slot] + 0.5f), 0, 8) - 1; cv3Depth = v[pCv3Depth] * 0.01;
            { static const double tau[3] = { 0.25, 0.1, 0.04 }; kPow = 1.0 - std::exp (-1.0 / (tau[std::clamp ((int) (v[pAnSpeed] + 0.5f), 0, 2)] * sr)); }
            dynAtk = std::max (0.001, (double) v[pDynAtk] * 0.001); dynRel = std::max (0.01, (double) v[pDynRel] * 0.001);
            { const double g = std::pow (10.0, tilt / 20.0); tiltLo = 1.0 / g; tiltHi = g; tiltK = std::exp (-6.283185307179586 * 1000.0 / sr); }
            std::memcpy (cur, v, sizeof cur);
            applyAll (cur);
            fixOn = v[pFixOn] > 0.5f; fixFollow = v[pFixFollow] * 0.01;
            trkAny = false;
            for (int k = 0; k < kNodes; ++k)
            {
                const int ty = std::clamp ((int) (cur[pType (k)] + 0.5f), 0, 5);
                trkOnK[k] = v[pTrk (k)] > 0.5f && (ty == tBell || ty == tNotch);
                if (trkOnK[k]) trkAny = true; else { trkLogF[k] = std::log ((double) cur[pF (k)]); trkLogQ[k] = std::log ((double) cur[pQ (k)]); trkLvl[k] = 1.0; trkTgtLvl[k] = 1.0; trkExc[k] = 0.0; trkTgtLogF[k] = trkLogF[k]; trkTgtLogQ[k] = trkLogQ[k]; }
            }
            trkRange = v[pTrkRange] * 0.01; trkTau = 0.8 * std::pow (0.05, (double) v[pTrkSpeed] * 0.01);
            slopeU = MbComp::feedbackSlope (ratio, character, std::min (atkC, relC));
            if (carveMode == 0) { linkOn = false; }
            // the multiband compressor
            mbN = std::clamp ((int) (v[pMbMode] + 0.5f), 0, 2) == 0 ? 0 : (std::clamp ((int) (v[pMbMode] + 0.5f), 0, 2) == 1 ? 3 : 4);
            if (mbN > 0)
            {
                const double xf[3] = { v[pMbX0], v[pMbX1], v[pMbX2] };
                MbComp::Band bd[4];
                for (int b = 0; b < mbN; ++b)
                {
                    bd[b].thr = v[pMbB (b, 0)] + (thresh + 18.0); bd[b].ratio = v[pMbB (b, 1)]; bd[b].atk = v[pMbB (b, 2)] * 0.001; bd[b].rel = v[pMbB (b, 3)] * 0.001; bd[b].gainDb = v[pMbB (b, 4)];
                }
                mb.setup (mbN, xf, bd, knee, character, detRms, std::clamp ((int) (v[pMbSolo] + 0.5f), 0, 4));
            }
        }

        // for the multichannel wrapper (Multi, below)
        void setEqOverride (int m) { eqOv = m; }
        void setFollower (bool f) { follower = f; }
        void setThru (bool t) { thru = t; for (auto& l : lim) l.setCeiling (t ? 1.0e12 : ceilLin); }   // Off: untouched (the limiter only delays it)
        void setTrim (double lin) { pairTrim = lin; }
        void setExtGr (double g) { extGr = g; }
        double grNow() const { return grS; }
        double grApplied() const { return thru || ! compOn ? 0.0 : std::max (grS, extGr); }   // what is taken off this pair now (the link included)
        bool compActive() const { return compOn && ! thru; }
        void copyCarve (const Dsp& L)
        {
            linkOn = L.linkOn;
            for (int i = 0; i < 8; ++i)
            {
                if (cutNow[i] == L.cutNow[i]) continue;
                cutNow[i] = L.cutNow[i];
                const Coef cf = cutNow[i] > 0.02 ? peaking (sr, bandHz (i * 4 + 2), -cutNow[i], cvQ) : Coef {};
                for (int ch = 0; ch < 2; ++ch) carve[(size_t) ch][(size_t) i].c = cf;
            }
        }
        void fillView (View& v) const
        {
            for (int b = 0; b < kBands; ++b) { v.inBands[(size_t) b] = (float) bandDb (0, b); v.outBands[(size_t) b] = (float) bandDb (1, b); }
            v.specIn = specIn.cols(); v.specOut = specOut.cols(); v.specLearn = specLearn.cols();
            for (int k = 0; k < kNodes; ++k) { v.nodeLevel[(size_t) k] = (float) nodeEnv[k]; v.nodeOffset[(size_t) k] = (float) nodeOff[k]; }
            for (int i = 0; i < 8; ++i) { v.carveCut[(size_t) i] = (float) cutNow[i]; v.partner[(size_t) i] = (float) partnerDb[i]; v.own[(size_t) i] = (float) ownDb[i]; }
            for (int h = 0; h < kHelpers; ++h) v.helperGain[(size_t) h] = (float) hGain[h];
            v.mbBands = mbN; for (int b = 0; b < 4; ++b) { v.mbGr[(size_t) b] = b < mbN ? (float) mb.grOf (b) : 0.0f; v.mbLevel[(size_t) b] = b < mbN ? (float) mb.levelOf (b) : -120.0f; }
            for (int k = 0; k < kNodes; ++k)
            {
                const bool on = trkOnK[k]; v.trkOn[(size_t) k] = on;
                v.nodeF[(size_t) k] = (float) (on ? std::exp (trkLogF[k]) : (double) cur[pF (k)]);
                v.nodeQ[(size_t) k] = (float) (on ? std::exp (trkLogQ[k]) : (double) cur[pQ (k)]);
                v.nodeG[(size_t) k] = (float) ((on ? (double) cur[pG (k)] * trkLvl[k] : (double) cur[pG (k)]) + nodeOff[k]);
                v.trkLevel[(size_t) k] = on ? (float) trkLvl[k] : 1.0f; v.trkExcess[(size_t) k] = on ? (float) trkExc[k] : 0.0f;
            }
            v.galeMorph = (float) galeM; v.galeLevelDb = (float) (10.0 * std::log10 (galePw + 1.0e-12) + 3.01);
            v.gr = (float) grApplied(); v.inLevel = (float) std::min (1.0, inPk); v.outLevel = (float) std::min (1.0, outPk); v.lufs = (float) meter.momentary(); v.carveLive = linkOn;
        }

        inline void process (double inL, double inR, double* out)
        {
            if (! std::isfinite (inL)) inL = 0.0;
            if (! std::isfinite (inR)) inR = 0.0;
            if ((tick++ & 15) == 0) update();
            autoDb = autoOn ? std::min (18.0, 0.5 * grMean) : 0.0;
            if (! gSnap) { outS = outG * pairTrim; cmS = compMix; mkS = autoDb + makeupDb; gSnap = true; }
            outS += (outG * pairTrim - outS) * smK; cmS += (compMix - cmS) * smK; mkS += (autoDb + makeupDb - mkS) * smK;   // 1.20.0: Output, Trim, Mix and Makeup glide
            galePw += (0.5 * (inL * inL + inR * inR) - galePw) * (1.0 / (0.3 * sr));
            double x[2] = { inL, inR };
            inPk = std::max (inPk * 0.9997, std::max (std::abs (inL), std::abs (inR)));
            // the analyser, and the node detectors, hear the input
            const double mi = 0.5 * (inL + inR);
            analyse (0, mi); specIn.push (mi); if (! follower || trkAny) specLearn.push (mi);
            const double dry[2] = { inL, inR };
            if (order == 0) { eqStage (x, mi); compStage (x); }
            else { compStage (x); eqStage (x, mi); }
            carveStage (x);
            if (listen) { x[0] = detL; x[1] = detR; }
            thruD.push (inL, inR);
            if (thru) { const int d = laN + lin.latency(); x[0] = d > 0 ? thruD.get (0, d) : inL; x[1] = d > 0 ? thruD.get (1, d) : inR; }
            if (! thru) for (int c = 0; c < 2; ++c) x[c] *= outS;   // Off: no Output or Trim either
            (void) dry;
            lim[0].process (x[0], x[1], x[0], x[1]);
            if (! std::isfinite (x[0]) || ! std::isfinite (x[1])) { x[0] = x[1] = 0.0; reset(); }
            analyse (1, 0.5 * (x[0] + x[1])); specOut.push (0.5 * (x[0] + x[1]));
            meter.process (x[0], x[1]);
            outPk = std::max (outPk * 0.9997, std::max (std::abs (x[0]), std::abs (x[1])));
            out[0] = x[0]; out[1] = x[1];
            for (int k = 2; k < 8; ++k) out[k] = 0.0;
        }

    private:
        double bandDb (int io, int b) const { return 10.0 * std::log10 (2.0 * pw[(size_t) io][(size_t) b] + 1.0e-12); }
        inline void analyse (int io, double m)
        {
            for (int b = 0; b < kBands; ++b)
            {
                const double y = an[(size_t) io][(size_t) b].process (m);
                pw[(size_t) io][(size_t) b] += (y * y - pw[(size_t) io][(size_t) b]) * kPow;
            }
        }

        // the Fix layer (1.9.0): eight hidden dynamic bells placed by LEARN. A helper listens to its band, compares how far the band sticks out of the whole sound
        // against its own usual (a 1.5 s mean), and takes off 80% of what sticks out beyond 1 dB, up to its deepest cut. Dynamic scales the result (0 = off).
        void updateHelpers (const float* v, double dt)
        {
            helpersLive = false;
            const bool any = fixOn && fixFollow > 0.001;
            double lvA = -120.0;
            if (any && ! tlOn)
            {   // how loud the whole sound is, and its slow mean (every helper compares itself with it)
                lvA = 10.0 * std::log10 (2.0 * bPw + 1.0e-12);
                if (lvA > -75.0)
                {
                    if (aMeanSeed) { aMean = lvA; aMeanSeed = false; }
                    aMean += (lvA - aMean) * (1.0 - std::exp (-dt / 1.5));
                }
            }
            for (int h = 0; h < kHelpers; ++h)
            {
                const double maxCut = v[pHelper0 + 3 * h + 2];
                const bool used = any && maxCut < -0.05;
                if (! used) { hGain[h] = 0.0; hRaw[h] = 0.0; if (hAct[h]) { hAct[h] = false; for (auto& c : hq) c[(size_t) h].reset(); } continue; }
                helpersLive = true;
                const double f = v[pHelper0 + 3 * h], q = v[pHelper0 + 3 * h + 1];
                if (dirty || hF[h] != f) { hF[h] = f; hDet[(size_t) h].c = bandpass (sr, f, 2.0); }
                if (! tlOn)
                {
                    const double lvB = 10.0 * std::log10 (2.0 * hPw[h] + 1.0e-12);
                    if (lvA > -75.0)
                    {
                        if (hMean[h] < -110.0) hMean[h] = lvB;
                        hMean[h] += (lvB - hMean[h]) * (1.0 - std::exp (-dt / 1.5));
                        const double rel = (lvB - hMean[h]) - (lvA - aMean);
                        hRaw[h] = -std::min (-maxCut, std::max (0.0, rel - 1.0) * 0.8);
                    }
                    else hRaw[h] = 0.0;
                }
                else hRaw[h] = std::min (0.0, std::max ((double) tlRaw[h], maxCut));
                const double want = hRaw[h] * fixFollow;
                const double c = 1.0 - std::exp (-dt / (std::abs (want) > std::abs (hGain[h]) ? dynAtk : dynRel));
                hGain[h] += (want - hGain[h]) * c;
                if (std::abs (hGain[h]) < 0.02 && want == 0.0) hGain[h] = 0.0;
                hAct[h] = std::abs (hGain[h]) > 0.02;
                if (hAct[h]) { const Coef cf = peaking (sr, f, hGain[h], std::max (0.3, q)); for (auto& cc : hq) cc[(size_t) h].c = cf; }
            }
        }
    public:
        void setTimeline (bool on, const double* raw) { tlOn = on; if (on) for (int h = 0; h < kHelpers; ++h) tlRaw[h] = raw[h]; }
        double helperRaw (int h) const { return hRaw[h]; }
        double rate() const { return sr; }
    private:

        // DYNAMIC nodes (1.15.0). Every 1024 samples the live spectrum is read: each dynamic node looks, within Range octaves either way of its place, for the peak
        // that sticks furthest out of the sound's own smooth shape (a cut) or the deepest dip (a boost). Its target is that spot: the frequency at the centre of the peak,
        // a Q that fits its width, and the gain you set times how far it sticks out (nothing under 1 dB, all of it at 7 dB). The node glides there (Speed).
        void trackNodes()
        {
            if ((trkTick += 16) >= 1024) { trkTick = 0; trackTargets(); }
            const double dt = 16.0 / sr, a = 1.0 - std::exp (-dt / std::max (0.02, trkTau));
            std::memcpy (wk, cur, sizeof wk);
            for (int k = 0; k < kNodes; ++k)
            {
                if (! trkOnK[k]) continue;
                trkLogF[k] += (trkTgtLogF[k] - trkLogF[k]) * a; trkLogQ[k] += (trkTgtLogQ[k] - trkLogQ[k]) * a; trkLvl[k] += (trkTgtLvl[k] - trkLvl[k]) * a;
                wk[pF (k)] = (float) std::clamp (std::exp (trkLogF[k]), 20.0, 20000.0); wk[pQ (k)] = (float) std::clamp (std::exp (trkLogQ[k]), 0.3, 8.0);
                wk[pG (k)] = (float) std::clamp ((double) cur[pG (k)] * trkLvl[k], -18.0, 18.0);
            }
        }
        void trackTargets()
        {
            constexpr int N = sk::SpecAnalyser::kCols;
            const auto& cols = specLearn.cols();                                               // finer than the display's, untilted
            static const struct Tab { double hz[N]; Tab() { for (int c = 0; c < N; ++c) hz[c] = sk::SpecAnalyser::colHz (c); } } tab;
            double mx = -200.0; for (int c = 0; c < N; ++c) mx = std::max (mx, (double) cols[(size_t) c]);
            std::array<double, N> w {}, prom {};
            for (int c = 0; c < N; ++c) w[(size_t) c] = cols[(size_t) c];
            for (int pass = 0; pass < 2; ++pass) { std::array<double, N> t = w; for (int c = 1; c < N - 1; ++c) w[(size_t) c] = 0.25 * t[(size_t) c - 1] + 0.5 * t[(size_t) c] + 0.25 * t[(size_t) c + 1]; }
            for (int c = 0; c < N; ++c)
            {
                double s = 0.0; int n = 0;
                for (int d = -20; d <= 20; ++d) { const int j = c + d; if (j >= 0 && j < N) { s += w[(size_t) j]; ++n; } }
                prom[(size_t) c] = w[(size_t) c] - s / n;                                      // how far this column is above its own surroundings (an octave each way), dB
            }
            const double W = 0.25 + 1.25 * trkRange;                                          // the search, in octaves either way
            for (int k = 0; k < kNodes; ++k)
            {
                if (! trkOnK[k]) continue;
                const double f0 = cur[pF (k)], q0 = cur[pQ (k)], g0 = cur[pG (k)], pol = g0 < -0.05 ? 1.0 : (g0 > 0.05 ? -1.0 : 1.0);
                const double lo = f0 / std::pow (2.0, W), hi = f0 * std::pow (2.0, W);
                int best = -1; double bv = 0.0;
                if (mx > -85.0) for (int c = 0; c < N; ++c) if (tab.hz[c] >= lo && tab.hz[c] <= hi && pol * prom[(size_t) c] > bv) { bv = pol * prom[(size_t) c]; best = c; }
                trkExc[k] = best >= 0 ? bv : 0.0;
                if (best < 0 || bv < 1.0) { trkTgtLvl[k] = 0.0; trkTgtLogF[k] = std::log (f0); trkTgtLogQ[k] = std::log (q0); continue; }
                const double half = bv * 0.5; int l = best, r = best;
                while (l > 0 && pol * prom[(size_t) l - 1] >= half) --l;
                while (r < N - 1 && pol * prom[(size_t) r + 1] >= half) ++r;
                double sw = 0.0, sl = 0.0;
                for (int c = l; c <= r; ++c) { const double v = std::max (0.0, pol * prom[(size_t) c]); sw += v; sl += v * std::log (tab.hz[c]); }
                const double bwOct = std::max (0.15, (double) (r - l + 1) / 20.0), qSpan = 1.0 + 3.0 * trkRange;
                trkTgtLogF[k] = sw > 0.0 ? sl / sw : std::log (f0);
                trkTgtLogQ[k] = std::log (std::clamp (1.4427 / bwOct, std::max (0.3, q0 / qSpan), std::min (8.0, q0 * qSpan)));
                trkTgtLvl[k] = std::clamp ((bv - 1.0) / 6.0, 0.0, 1.0 + 0.5 * trkRange);
            }
        }

        void update()
        {
            const float* v = cur;
            if (trkAny) { trackNodes(); v = wk; }
            // node detectors, smoothed offsets
            double bp = 0.0; (void) bp;
            galeAmt = v[pGale] * 0.01;
            if (galeAmt > 0.0)
            {   // Gale: the morph follows the level of the sound (a slow mean power), smoothed by Gust
                const double lvDb = 10.0 * std::log10 (galePw + 1.0e-12) + 3.01;
                const double lo = v[pCalmAt], hi = std::max ((double) v[pGaleAt], lo + 3.0);
                const double x = std::clamp ((lvDb - lo) / (hi - lo), 0.0, 1.0), target = x * x * (3.0 - 2.0 * x);
                galeM += (target - galeM) * (1.0 - std::exp (-(16.0 / sr) / std::max (0.05, (double) v[pGust])));
            }
            else galeM = 0.0;
            const double dt = 16.0 / sr;
            for (int k = 0; k < kNodes; ++k)
            {
                if (dirty || std::abs (v[pD (k)]) > 0.5f) det[(size_t) k].c = bandpass (sr, v[pF (k)], std::max (0.5, (double) v[pQ (k)]));
                const double lv = 10.0 * std::log10 (2.0 * detPow[k] + 1.0e-12);
                nodeEnv[k] = lv;
                const double dyn = v[pD (k)] * 0.01;
                const double amt = std::clamp ((lv - v[pDT (k)]) / 12.0, 0.0, 1.0);
                const double want = dyn * 12.0 * amt;
                const double c = 1.0 - std::exp (-dt / (std::abs (want) > std::abs (nodeOff[k]) ? dynAtk : dynRel));
                nodeOff[k] += (want - nodeOff[k]) * c;
                if (std::abs (dyn) < 0.005) nodeOff[k] = 0.0;
            }
            for (int k = 0; k < kNodes; ++k)
            {
                const Coef c = nodeCoef (v, k, sr, nodeOff[k] + galeAmt * galeM * ((double) v[pGaleG0 + k] - (double) v[pG (k)]));
                for (int ch = 0; ch < 2; ++ch) eq[(size_t) ch][(size_t) k].c = c;
            }
            updateHelpers (v, dt);
            if (dirty)
            {
                for (int ch = 0; ch < 2; ++ch)
                {
                    hp[(size_t) ch].c = v[pHP] > 21.0f ? highpass (sr, v[pHP], 0.7071 + 0.07 * v[pHPRes]) : Coef {};
                    lp[(size_t) ch].c = v[pLP] < 19990.0f ? lowpass (sr, v[pLP], 0.7071 + 0.07 * v[pLPRes]) : Coef {};
                    scHp[(size_t) ch].c = highpass (sr, std::max (20.0, (double) v[pScHP]));
                }
                dirty = false;
            }
            // Carve: every 1024 samples (about 21 ms)
            if ((carveTick += 16) >= 1024)
            {
                carveTick = 0;
                for (int i = 0; i < 8; ++i)                                                    // this sound's eight bands (groups of four of the 32), dB
                {
                    double p = 0.0; for (int j = 0; j < 4; ++j) p += pw[0][(size_t) (i * 4 + j)];
                    ownDb[i] = 10.0 * std::log10 (2.0 * p * 0.25 + 1.0e-12);
                }
                if (follower) { }                                                                  // a follower copies the leader's Carve (copyCarve)
                else
                {
                if (carveMode >= 1 && ! link) link = std::make_shared<Link>();
                linkOn = false;
                if (link && link->ok())
                {
                    float b8[8];
                    if (carveMode == 1) { float o[8]; for (int i = 0; i < 8; ++i) o[i] = (float) ownDb[i]; link->write (carveSlot, o); }
                    else if (carveMode == 2)
                    {
                        for (int i = 0; i < 8; ++i) cutWant[i] = 0.0;
                        const int slots[3] = { carveSlot, cv2Slot, cv3Slot }; const double depths[3] = { carveDepth, cv2Depth, cv3Depth };
                        for (int sIx = 0; sIx < 3; ++sIx)
                        {
                            if (slots[sIx] < 0 || ! link->read (slots[sIx], b8)) continue;
                            linkOn = true;
                            for (int i = 0; i < 8; ++i)
                            {
                                if (sIx == 0) partnerDb[i] = b8[i];
                                const double over = (b8[i] - ownDb[i] + 12.0) / 12.0, w = b8[i] > -70.0 ? depths[sIx] * 18.0 * std::clamp (over, 0.0, 1.0) : 0.0;   // 1.8.0: full cut (18 dB at 100%) once the other track is as loud as this one in the band (was 12 dB, and only at 12 dB louder)
                                cutWant[i] = std::max (cutWant[i], rangeOn[i] ? w : 0.0);
                            }
                        }
                    }
                }
                if (! linkOn) for (int i = 0; i < 8; ++i) cutWant[i] = 0.0;
                }
            }
            // 1.20.0: the cuts glide every 16 samples (they used to move in steps every 1024 samples, up to nearly the whole way at once)
            if (! follower)
                for (int i = 0; i < 8; ++i)
                {
                    if (cutNow[i] == cutWant[i] && ! cvDirty) continue;
                    const double c = 1.0 - std::exp (-dt / (cutWant[i] > cutNow[i] ? cvAtk : cvRel));
                    cutNow[i] += (cutWant[i] - cutNow[i]) * c; if (cutNow[i] < 0.01 && cutWant[i] == 0.0) cutNow[i] = 0.0;
                    if (std::abs (cutNow[i] - cutWant[i]) < 1.0e-4) cutNow[i] = cutWant[i];
                    const double f = bandHz (i * 4 + 2) ;
                    const Coef cf = cutNow[i] > 0.02 ? peaking (sr, f, -cutNow[i], cvQ) : Coef {};
                    for (int ch = 0; ch < 2; ++ch) carve[(size_t) ch][(size_t) i].c = cf;
                }
            cvDirty = false;
        }

        inline void eqStage (double* x, double mi)
        {
            // the node detectors listen to the (mono) sound that comes in to the EQ
            for (int k = 0; k < kNodes; ++k) { const double y = det[(size_t) k].process (mi); detPow[k] += (y * y - detPow[k]) * 0.002; }
            if (helpersLive) { for (int h = 0; h < kHelpers; ++h) { const double y = hDet[(size_t) h].process (mi); hPw[h] += (y * y - hPw[h]) * 0.002; } bPw += (mi * mi - bPw) * 0.002; }
            double a = x[0], b = x[1];
            const int em = eqOv >= 0 ? eqOv : eqMode;
            if (em != 0) { const double m = 0.5 * (a + b), s = 0.5 * (a - b); a = m; b = s; }
            double* tgt[2] = { &a, &b };
            const int first = em == 2 ? 1 : 0, last = em == 1 ? 0 : 1;
            if (lin.on())
            {   // Phase: Linear. The same filters, read as one magnitude, applied by the FFT filter (the sound comes out late, by the same time on both channels)
                lin.push (a, b);
                if (lin.due()) { buildLinMag(); lin.frame (first == 0, last == 1); }
                lin.pull (a, b);
                if (em != 0) { x[0] = a + b; x[1] = a - b; } else { x[0] = a; x[1] = b; }
                return;
            }
            for (int c = first; c <= last; ++c)
            {
                double y = *tgt[c];
                y = hp[(size_t) c].process (y);
                for (int k = 0; k < kNodes; ++k) y = eq[(size_t) c][(size_t) k].process (y);
                for (int h = 0; h < kHelpers; ++h) if (hAct[h]) y = hq[(size_t) c][(size_t) h].process (y);
                y = lp[(size_t) c].process (y);
                *tgt[c] = y;
            }
            if (em != 0) { x[0] = a + b; x[1] = a - b; } else { x[0] = a; x[1] = b; }
        }

        void buildLinMag()
        {
            lin.beginMag();
            const auto add = [this] (const Coef& c) { lin.addBiquad (c.b0, c.b1, c.b2, c.a1, c.a2); };
            add (hp[0].c);
            for (int k = 0; k < kNodes; ++k) add (eq[0][(size_t) k].c);
            for (int h = 0; h < kHelpers; ++h) if (hAct[h]) add (hq[0][(size_t) h].c);
            add (lp[0].c);
        }

        inline void compStage (double* x)
        {
            // Look-ahead: the detector below hears the sound as it is now, the gain is applied to the sound as it was laN samples ago
            const double ux0 = x[0], ux1 = x[1];
            if (laN > 0) { la.push (x[0], x[1]); x[0] = la.get (0, laN); x[1] = la.get (1, laN); }
            if (! compOn) return;
            if (mbN > 0)
            {
                double w[2];
                const double own = mb.maxGr(), extra = std::pow (10.0, -std::max (0.0, extGr - own) / 20.0);   // the pair link: down to the linked reduction
                mb.process (x, w, cmS, std::pow (10.0, mkS / 20.0), extra);                                     // Comp Mix band by band
                grS = mb.maxGr(); grPrev = grS;
                grMean += (mb.meanGr() + std::max (0.0, extGr - own) - grMean) * mkK;
                x[0] = w[0]; x[1] = w[1];
                return;
            }
            const double dryL = x[0], dryR = x[1];
            double dl = scHp[0].process (ux0), dr = scHp[1].process (ux1);
            if (std::abs (tilt) > 0.05) { tLo[0] = tiltK * tLo[0] + (1.0 - tiltK) * dl; tLo[1] = tiltK * tLo[1] + (1.0 - tiltK) * dr; dl = tLo[0] * tiltLo + (dl - tLo[0]) * tiltHi; dr = tLo[1] * tiltLo + (dr - tLo[1]) * tiltHi; }
            detL = dl; detR = dr;
            double lvIn;
            if (detRms) { const double pw = std::max (dl * dl, dr * dr); rmsPw += (pw - rmsPw) * 0.002; lvIn = 10.0 * std::log10 (std::max (1.0e-12, rmsPw)) + 3.01; }
            else
            {   // the peak, held over a cycle of a low note (13 ms), then falling (5 ms): a raw |x| made the gain follow the waveform
                const double a = std::max (std::abs (dl), std::abs (dr));
                if (a >= pkEnv) { pkEnv = a; pkHold = holdN; } else if (pkHold > 0) --pkHold; else pkEnv *= pkRel;
                lvIn = 20.0 * std::log10 (std::max (1.0e-6, pkEnv));
            }
            const double lv = lvIn - character * grPrev;                         // at Character 100 the detector sees what comes out
            const double target = MbComp::grFromSlope (lv, thresh, slopeU, knee);   // the slope makes up for the feedback: the dial's ratio at any Character
            grS = target > grS ? target + (grS - target) * atkC : target + (grS - target) * relC;
            grPrev = grS;
            grMean += (std::max (grS, extGr) - grMean) * mkK;                    // Auto Makeup follows the average reduction
            const double g = std::pow (10.0, (-std::max (grS, extGr) + mkS) / 20.0);
            const double wl = dryL * g, wr = dryR * g;
            x[0] = dryL * (1.0 - cmS) + wl * cmS; x[1] = dryR * (1.0 - cmS) + wr * cmS;
        }

        inline void carveStage (double* x)
        {
            if (carveMode != 2 || ! linkOn) { bool any = false; for (int i = 0; i < 8; ++i) if (cutNow[i] > 0.02) any = true; if (! any) return; }
            for (int c = 0; c < 2; ++c) { double y = x[c]; for (int i = 0; i < 8; ++i) if (cutNow[i] > 0.02) y = carve[(size_t) c][(size_t) i].process (y); x[c] = y; }
        }

        // page 2
        bool detRms = false, listen = false, follower = false, thru = false; int eqOv = -1, cv2Slot = -1, cv3Slot = -1; bool rangeOn[8] = { true, true, true, true, true, true, true, true };
        double tilt = 0.0, tiltLo = 1.0, tiltHi = 1.0, tiltK = 0.9, tLo[2] = { 0.0, 0.0 }, rmsPw = 0.0, detL = 0.0, detR = 0.0, cvAtk = 0.03, cvRel = 0.2, cvQ = 0.8, cv2Depth = 0.5, cv3Depth = 0.5, dynAtk = 0.008, dynRel = 0.12, pairTrim = 1.0, extGr = 0.0;
        double sr = 48000.0, kPow = 0.0002, outS = 1.0, cmS = 1.0, mkS = 0.0, smK = 0.002; bool gSnap = false, cvDirty = true;
        float cur[kNumParams] {}, last[kNumParams] {};
        std::array<float, kNumParams> pv {};
        bool cached = false, snapped = false, dirty = true, compOn = true, autoOn = true, linkOn = false;
        double thresh = -18.0, ratio = 2.0, knee = 6.0, character = 0.3, compMix = 1.0, makeupDb = 0.0, autoDb = 0.0, carveDepth = 0.5, outG = 1.0;
        MbComp mb; int mbN = 0;
        double atkC = 0.99, relC = 0.999, grS = 0.0, grPrev = 0.0, inPk = 0.0, outPk = 0.0;
        double slopeU = 0.5, pkEnv = 0.0, pkRel = 0.996, grMean = 0.0, mkK = 2.0e-5, ceilLin = 0.89; int pkHold = 0, holdN = 624;
        int order = 0, eqMode = 0, carveMode = 0, carveSlot = 0, tick = 0, carveTick = 0;
        std::array<std::array<Bq, kNodes>, 2> eq;
        std::array<Bq, 2> hp, lp, scHp;
        std::array<std::array<Bq, 8>, 2> carve;
        std::array<std::array<Bq, kBands>, 2> an;
        std::array<std::array<double, kBands>, 2> pw {};
        std::array<Bq, kNodes> det;
        std::array<Bq, kHelpers> hDet; std::array<std::array<Bq, kHelpers>, 2> hq;
        double hPw[kHelpers] {}, hMean[kHelpers] = {}, hGain[kHelpers] {}, hRaw[kHelpers] {}, hF[kHelpers] {}, tlRaw[kHelpers] {}, bPw = 0.0, aMean = -120.0, fixFollow = 1.0;
        bool hAct[kHelpers] {}, helpersLive = false, tlOn = false, fixOn = true, aMeanSeed = true;
        double galePw = 0.0, galeM = 0.0, galeAmt = 0.0;
        float wk[kNumParams] {};                                                  // the parameters with the dynamic nodes' frequency, gain and Q folded in
        bool trkAny = false, trkOnK[kNodes] {}; double trkRange = 0.5, trkTau = 0.2; int trkTick = 0;
        double trkLogF[kNodes] {}, trkLogQ[kNodes] {}, trkLvl[kNodes] {}, trkTgtLogF[kNodes] {}, trkTgtLogQ[kNodes] {}, trkTgtLvl[kNodes] {}, trkExc[kNodes] {};
        double detPow[kNodes] {}, nodeEnv[kNodes] {}, nodeOff[kNodes] {}, cutNow[8] {}, cutWant[8] {}, ownDb[8] {}, partnerDb[8] {};
        std::array<sk::Limiter, 1> lim;
        // Look-ahead (the compressor) and Phase (the EQ): delay lines, the FFT filter, and the delay of a pair that is switched off
        struct Dly
        {
            std::vector<double> b[2]; int w = 0, n = 1;
            void init (int size) { n = std::max (2, size); b[0].assign ((size_t) n, 0.0); b[1].assign ((size_t) n, 0.0); w = 0; }
            void reset() { std::fill (b[0].begin(), b[0].end(), 0.0); std::fill (b[1].begin(), b[1].end(), 0.0); w = 0; }
            inline void push (double l, double r) { b[0][(size_t) w] = l; b[1][(size_t) w] = r; if (++w >= n) w = 0; }
            inline double get (int c, int d) const { int i = w - 1 - d; while (i < 0) i += n; return b[c][(size_t) i]; }
        };
        LinEq lin; Dly la, thruD; int laN = 0, maxLa = 0, linMode = 0;
        sk::LoudMeter meter;
        sk::SpecAnalyser specIn, specOut; LearnSpec specLearn;
        std::shared_ptr<Link> link;
    };

    // ---------------------------------------------------------------------------------------------------------------------------------
    // The plugin's engine: one Dsp for every channel pair of the track (L R, C, LFE, Ls Rs, Lsr Rsr; a mono channel is a pair with itself).
    // Each pair has its own switch (Off passes it through untouched: no Output, Trim or limiting, only the limiter's delay), Trim, EQ mode and Link (the compressors of the linked pairs all turn down
    // by the most any of them does). Carve is measured and heard by the first pair and copied to the others.
    // processMulti: in = 8 slots (L R C LFE Ls Rs Lsr Rsr), numIn = 1, 2, 6 or 8; out = the same slots.
    class Multi
    {
    public:
        enum Command { cmdNone = 0 };
        struct View : Dsp::View { int slots = 2; std::array<float, kPairs> pairGr {}, pairLevel {}; };

        void prepare (double sampleRate) { for (auto& e : eng) e.prepare (sampleRate); eng[0].setFollower (false); for (int i = 1; i < kPairs; ++i) eng[(size_t) i].setFollower (true); reset(); }
        void reset() { for (auto& e : eng) e.reset(); tick = 0; for (auto& v : lvl) v = 0.0; }
        void regenerate (unsigned int) {}
        void setOutput (sk::OutMode, double) {}
        void command (int) {}
        void setTransport (double bpm, double ppq, bool playing) { tBpm = bpm > 1.0 ? bpm : 120.0; tPpq = ppq; tPlaying = playing; }
        int getLatencySamples() const { return eng[0].getLatencySamples(); }
        int maxLatencySamples() const { return getLatencySamples(); }

        void setParams (const float* v)
        {
            if (tlStaged.load (std::memory_order_acquire)) { tlTab = stTab; tlValid = stValid; tlStaged.store (false, std::memory_order_release); }   // a loaded Timeline (same sizes: no allocation)
            for (int p = 0; p < kPairs; ++p)
            {
                auto& e = eng[(size_t) p];
                e.setParams (v);
                const int m = std::clamp ((int) (v[pChMode0 + p] + 0.5f), 0, 3);
                e.setEqOverride (m == 0 ? -1 : m - 1);
                e.setThru (v[pChOn0 + p] < 0.5f);
                e.setTrim (sk::dbToLin (v[pChTrim0 + p]));
                link[p] = v[pChLink0 + p] > 0.5f;
            }
            const bool rec = v[pFixRec] > 0.5f;
            if (rec && ! tlRec) { std::fill (tlValid.begin(), tlValid.end(), (uint8_t) 0); tlSeen = false; }
            tlRec = rec; tlMode = v[pFixMode] > 0.5f;
        }

        // the Timeline of the Fix layer: the helpers' raw cuts (dB, in 0.2 dB steps) against the song position, a cell every 1/16 beat, kept with the session.
        // 1.22.0: 2048 beats (was 256: 2 min 8 s at 120 bpm), cuts down to -25.4 dB (they were clipped at -12.7 dB, though a helper reaches -18 dB),
        // and a loaded table is staged and taken in by the audio thread at its next setParams (it was written while the audio thread read it)
        static constexpr int kCells = 16 * 2048;
        std::string saveExtra() const
        {
            static const char* hx = "0123456789abcdef"; std::string out = "RKT2";
            for (int i = 0; i < kCells; ++i)
                if (tlValid[(size_t) i])
                {
                    for (int sh = 12; sh >= 0; sh -= 4) out += hx[(i >> sh) & 15];
                    for (int h = 0; h < kHelpers; ++h) { const uint8_t b = (uint8_t) tlTab[(size_t) (i * kHelpers + h)]; out += hx[b >> 4]; out += hx[b & 15]; }
                }
            return out;
        }
        bool loadExtra (const std::string& t)
        {
            const bool v1 = t.size() >= 4 && t.compare (0, 4, "RKT1") == 0;
            if (t.size() < 4 || (! v1 && t.compare (0, 4, "RKT2") != 0)) return true;
            if (tlStaged.load (std::memory_order_acquire)) return false;            // an earlier one is still waiting: the kit tries again shortly
            auto& tlTab = stTab; auto& tlValid = stValid;
            std::fill (tlValid.begin(), tlValid.end(), (uint8_t) 0);
            auto nib = [] (char c) { return c >= '0' && c <= '9' ? c - '0' : (c >= 'a' && c <= 'f' ? c - 'a' + 10 : 0); };
            const size_t rec = 4 + 2 * kHelpers;
            for (size_t p = 4; p + rec <= t.size(); p += rec)
            {
                const int i = (nib (t[p]) << 12) | (nib (t[p + 1]) << 8) | (nib (t[p + 2]) << 4) | nib (t[p + 3]);
                if (i < 0 || i >= kCells) continue;
                for (int h = 0; h < kHelpers; ++h)
                {
                    const int b = (int) (int8_t) (uint8_t) ((nib (t[p + 4 + 2 * h]) << 4) | nib (t[p + 5 + 2 * h]));
                    tlTab[(size_t) (i * kHelpers + h)] = (int8_t) (v1 ? (int) std::lround (b * 0.5) : b);   // RKT1 held tenths of a dB
                }
                tlValid[(size_t) i] = 1;
            }
            tlStaged.store (true, std::memory_order_release);
            return true;
        }
        // 1.22.2: the Timeline survives Lock Randomness's restart on play (the kit copied the clean engine over it and wiped it)
        struct Kept
        {
            std::vector<int8_t> tab = std::vector<int8_t> ((size_t) kCells * kHelpers, 0), st = std::vector<int8_t> ((size_t) kCells * kHelpers, 0);
            std::vector<uint8_t> valid = std::vector<uint8_t> ((size_t) kCells, 0), stV = std::vector<uint8_t> ((size_t) kCells, 0);
            bool staged = false, rec = false, seen = false;
        };
        void keepSwap (Kept& k)
        {
            std::swap (tlTab, k.tab); std::swap (tlValid, k.valid); std::swap (stTab, k.st); std::swap (stValid, k.stV);
            const bool s = tlStaged.load (std::memory_order_acquire); tlStaged.store (k.staged, std::memory_order_release); k.staged = s;
            std::swap (tlRec, k.rec); std::swap (tlSeen, k.seen);
        }
        bool timelineRecorded() const { for (int i = 0; i < kCells; ++i) if (tlValid[(size_t) i]) return true; return false; }

        void fillView (View& v) const
        {
            eng[0].fillView (v);
            v.slots = slotsUsed;
            for (int p = 0; p < kPairs; ++p) { v.pairGr[(size_t) p] = (float) eng[(size_t) p].grApplied(); v.pairLevel[(size_t) p] = (float) std::min (1.0, lvl[p]); }
        }

        inline void processMulti (const double* in, int numIn, double* out)
        {
            const int n = numIn >= 8 ? 8 : (numIn >= 6 ? 6 : std::max (1, std::min (2, numIn)));
            slotsUsed = n;
            const int pairs = n >= 8 ? 5 : (n >= 6 ? 4 : 1);
            if (tPlaying) { tPpq += tBpm / (60.0 * eng[0].rate()); }
            if ((tlTick++ & 15) == 0)
            {
                const int cell = (int) std::floor (tPpq * 16.0);
                const bool inRange = tPlaying && tPpq >= 0.0 && cell >= 0 && cell < kCells;
                if (inRange && tlRec)
                {
                    for (int h = 0; h < kHelpers; ++h)
                    {
                        const int q = (int) std::lround (std::clamp (eng[0].helperRaw (h), -25.4, 0.0) * 5.0);
                        int8_t& d = tlTab[(size_t) (cell * kHelpers + h)];
                        d = tlValid[(size_t) cell] ? (int8_t) std::min ((int) d, q) : (int8_t) q;
                    }
                    tlValid[(size_t) cell] = 1; tlSeen = true;
                }
                const bool play = inRange && ! tlRec && tlMode && tlValid[(size_t) cell];
                double raw[kHelpers] = {};
                if (play) for (int h = 0; h < kHelpers; ++h) raw[h] = 0.2 * (double) tlTab[(size_t) (cell * kHelpers + h)];
                for (int p = 0; p < pairs; ++p) eng[(size_t) p].setTimeline (play, raw);
            }
            // the pairs: (L R) (C) (LFE) (Ls Rs) (Lsr Rsr)
            static const int a[kPairs] = { 0, 2, 3, 4, 6 }, b[kPairs] = { 1, -1, -1, 5, 7 };
            double o[8] = {};
            double grMax = 0.0;
            for (int p = 0; p < pairs; ++p) if (link[p] && eng[(size_t) p].compActive()) grMax = std::max (grMax, eng[(size_t) p].grNow());   // a pair switched Off (or with its compressor off) does not push the others
            for (int p = 0; p < pairs; ++p)
            {
                const double l = in[a[p]], r = (n >= 2 && b[p] >= 0) ? in[b[p]] : l;
                double ev[8];
                eng[(size_t) p].setExtGr (link[p] ? grMax : 0.0);
                eng[(size_t) p].process (l, r, ev);
                o[a[p]] = ev[0]; if (b[p] >= 0 && n >= 2) o[b[p]] = ev[1];
                lvl[p] = std::max (lvl[p] * 0.9997, std::max (std::abs (ev[0]), std::abs (ev[1])));
            }
            if (n == 1) { o[1] = 0.0; }
            if ((tick++ & 63) == 0) for (int p = 1; p < pairs; ++p) eng[(size_t) p].copyCarve (eng[0]);
            for (int k = 0; k < 8; ++k) out[k] = k < n ? o[k] : 0.0;
        }
        void process (double inL, double inR, double* out) { const double i2[2] = { inL, inR }; processMulti (i2, 2, out); }

    private:
        std::array<Dsp, kPairs> eng;
        std::vector<int8_t> tlTab = std::vector<int8_t> ((size_t) kCells * kHelpers, 0);
        std::vector<uint8_t> tlValid = std::vector<uint8_t> ((size_t) kCells, 0);
        std::vector<int8_t> stTab = std::vector<int8_t> ((size_t) kCells * kHelpers, 0);   // a loaded table waits here for the audio thread
        std::vector<uint8_t> stValid = std::vector<uint8_t> ((size_t) kCells, 0);
        struct StageFlag                                                       // an atomic flag that a copy of the engine starts without (nothing staged)
        {
            std::atomic<bool> b { false };
            StageFlag() = default; StageFlag (const StageFlag&) {} StageFlag& operator= (const StageFlag&) { b.store (false); return *this; }
            bool load (std::memory_order o) const { return b.load (o); } void store (bool x, std::memory_order o) { b.store (x, o); }
        } tlStaged;
        double tBpm = 120.0, tPpq = 0.0; bool tPlaying = false, tlRec = false, tlMode = false, tlSeen = false; unsigned tlTick = 0;
        bool link[kPairs] = { true, false, false, true, true };
        double lvl[kPairs] = {};
        int slotsUsed = 2; unsigned tick = 0;
    };
}
