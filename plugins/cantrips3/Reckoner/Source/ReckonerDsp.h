#pragma once

// Reckoner DSP (plain C++, no JUCE): a six-node EQ (low shelf, four bells, high shelf; a high-pass and a low-pass; every node can be dynamic and the
// whole EQ can work on Mid or Side only), a compressor (a Character that blends listening to the input with listening to its own output, a
// sidechain high-pass, a knee, parallel mix, auto makeup; before or after the EQ), Carve (eight bands ducked where another instance on the same
// channel is louder) and a look-ahead limiter. A 32-band analyser reads the sound before and after for the window and for Carve.
//
//   dynamic node: a band-pass at the node's frequency measures that band; above the Dynamic Threshold the node's gain moves by Dynamic x 12 dB
//                 (negative cuts more the louder the band is; positive lifts), smoothed (8 ms attack, 120 ms release).
//   compressor:   gain reduction (dB) from the level the detector sees: level_in - Character x last gain reduction (a feedback detector at 100),
//                 a soft knee, smoothed in dB with the attack and release. Linked: both channels get the same gain.
//   Carve:        Send writes this instance's eight band levels to a channel (ReckonerLink.h); Receive reads the channel and, in each band, turns this
//                 sound down by Depth x 12 dB x clamp ((theirs - ours + 6) / 18).
// Latency is the limiter's (1.5 ms).

#include "SkDsp.h"
#include "SkMeter.h"
#include "SkSpectrum.h"
#include "SkSpatial.h"
#include "ReckonerParams.h"
#include "ReckonerLink.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <memory>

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
    inline Coef peaking (double sr, double f, double gDb, double q)
    {
        const double A = std::pow (10.0, gDb / 40.0), w = 6.283185307179586 * std::min (f, sr * 0.49) / sr, al = std::sin (w) / (2.0 * q), c = std::cos (w);
        return norm (1.0 + al * A, -2.0 * c, 1.0 - al * A, 1.0 + al / A, -2.0 * c, 1.0 - al / A);
    }
    inline Coef lowShelf (double sr, double f, double gDb, double q)
    {
        const double A = std::pow (10.0, gDb / 40.0), w = 6.283185307179586 * std::min (f, sr * 0.49) / sr, al = std::sin (w) / (2.0 * q), c = std::cos (w), s = 2.0 * std::sqrt (A) * al;
        return norm (A * ((A + 1) - (A - 1) * c + s), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - s), (A + 1) + (A - 1) * c + s, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - s);
    }
    inline Coef highShelf (double sr, double f, double gDb, double q)
    {
        const double A = std::pow (10.0, gDb / 40.0), w = 6.283185307179586 * std::min (f, sr * 0.49) / sr, al = std::sin (w) / (2.0 * q), c = std::cos (w), s = 2.0 * std::sqrt (A) * al;
        return norm (A * ((A + 1) + (A - 1) * c + s), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - s), (A + 1) - (A - 1) * c + s, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - s);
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
            std::array<float, kNodes> nodeLevel {}, nodeOffset {}; // each node's band level (dB) and what its dynamic adds now (dB)
            std::array<float, 8> carveCut {}, partner {}, own {};  // Carve: what is taken off each band (dB), what the other instance sends, what this one measures
            float gr = 0.0f, inLevel = 0.0f, outLevel = 0.0f, lufs = -70.0f;
            bool carveLive = false;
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
            sr = sampleRate;
            for (int b = 0; b < kBands; ++b) for (int c = 0; c < 2; ++c) { an[(size_t) c][(size_t) b].c = bandpass (sr, bandHz (b), 4.2); an[(size_t) c][(size_t) b].reset(); pw[(size_t) c][(size_t) b] = 0.0; }
            for (int k = 0; k < kNodes; ++k) { det[(size_t) k].c = bandpass (sr, 1000.0, 1.0); det[(size_t) k].reset(); }
            for (auto& l : lim) l.prepare (sr, 1.5, 80.0, true);
            meter.prepare (sr); specIn.prepare (sr); specOut.prepare (sr);
            kPow = 1.0 - std::exp (-1.0 / (0.1 * sr));
            for (int i = 0; i < kNumParams; ++i) pv[(size_t) i] = kParams[i].def;
            cached = false; snapped = false;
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
            for (auto& l : lim) l.reset();
            meter.reset(); specIn.reset(); specOut.reset();
            grS = 0.0; grPrev = 0.0; tick = 0; for (auto& v : nodeEnv) v = 0.0; for (auto& v : nodeOff) v = 0.0; for (auto& v : cutNow) v = 0.0; for (auto& v : cutWant) v = 0.0;
            inPk = outPk = 0.0;
        }
        void regenerate (unsigned int) {}
        void setOutput (sk::OutMode, double) {}
        void command (int) {}
        void setTransport (double, double, bool) {}
        int getLatencySamples() const { return lim[0].latency(); }
        int maxLatencySamples() const { return getLatencySamples(); }

        void setParams (const float* v)
        {
            if (cached && std::memcmp (v, last, sizeof last) == 0) return;
            std::memcpy (last, v, sizeof last); cached = true; dirty = true;
            thresh = v[pCompThresh]; ratio = v[pRatio]; knee = v[pKnee]; character = v[pCharacter] * 0.01; compMix = v[pCompMix] * 0.01; compOn = v[pCompOn] > 0.5f;
            makeupDb = v[pMakeup]; autoOn = v[pAuto] > 0.5f; order = v[pOrder] > 0.5f ? 1 : 0; eqMode = std::clamp ((int) (v[pEqMode] + 0.5f), 0, 2);
            carveMode = std::clamp ((int) (v[pCarveMode] + 0.5f), 0, 2); carveSlot = std::clamp ((int) (v[pCarveSlot] + 0.5f), 0, 7); carveDepth = v[pCarveDepth] * 0.01;
            outG = sk::dbToLin (v[pOutput]);
            for (auto& l : lim) l.setCeiling (sk::dbToLin (v[pCeiling]));
            const double aa = std::exp (-1.0 / (std::max (0.05, (double) v[pAttack]) * 0.001 * sr)), rr = std::exp (-1.0 / (std::max (1.0, (double) v[pRelease]) * 0.001 * sr));
            atkC = aa; relC = rr;
            std::memcpy (cur, v, sizeof cur);
            autoDb = autoOn ? std::min (18.0, -thresh * (1.0 - 1.0 / std::max (1.0, (double) ratio)) * 0.5) : 0.0;
            if (carveMode == 0) { linkOn = false; }
        }

        void fillView (View& v) const
        {
            for (int b = 0; b < kBands; ++b) { v.inBands[(size_t) b] = (float) bandDb (0, b); v.outBands[(size_t) b] = (float) bandDb (1, b); }
            v.specIn = specIn.cols(); v.specOut = specOut.cols();
            for (int k = 0; k < kNodes; ++k) { v.nodeLevel[(size_t) k] = (float) nodeEnv[k]; v.nodeOffset[(size_t) k] = (float) nodeOff[k]; }
            for (int i = 0; i < 8; ++i) { v.carveCut[(size_t) i] = (float) cutNow[i]; v.partner[(size_t) i] = (float) partnerDb[i]; v.own[(size_t) i] = (float) ownDb[i]; }
            v.gr = (float) grS; v.inLevel = (float) std::min (1.0, inPk); v.outLevel = (float) std::min (1.0, outPk); v.lufs = (float) meter.momentary(); v.carveLive = linkOn;
        }

        inline void process (double inL, double inR, double* out)
        {
            if (! std::isfinite (inL)) inL = 0.0;
            if (! std::isfinite (inR)) inR = 0.0;
            if ((tick++ & 15) == 0) update();
            double x[2] = { inL, inR };
            inPk = std::max (inPk * 0.9997, std::max (std::abs (inL), std::abs (inR)));
            // the analyser, and the node detectors, hear the input
            const double mi = 0.5 * (inL + inR);
            analyse (0, mi); specIn.push (mi);
            const double dry[2] = { inL, inR };
            if (order == 0) { eqStage (x, mi); compStage (x); }
            else { compStage (x); eqStage (x, mi); }
            carveStage (x);
            for (int c = 0; c < 2; ++c) x[c] *= outG;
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

        void update()
        {
            const float* v = cur;
            // node detectors, smoothed offsets
            double bp = 0.0; (void) bp;
            const double dt = 16.0 / sr;
            for (int k = 0; k < kNodes; ++k)
            {
                if (dirty || std::abs (v[pD (k)]) > 0.5f) det[(size_t) k].c = bandpass (sr, v[pF (k)], std::max (0.5, (double) v[pQ (k)]));
                const double lv = 10.0 * std::log10 (2.0 * detPow[k] + 1.0e-12);
                nodeEnv[k] = lv;
                const double dyn = v[pD (k)] * 0.01;
                const double amt = std::clamp ((lv - v[pDT (k)]) / 12.0, 0.0, 1.0);
                const double want = dyn * 12.0 * amt;
                const double c = 1.0 - std::exp (-dt / (std::abs (want) > std::abs (nodeOff[k]) ? 0.008 : 0.120));
                nodeOff[k] += (want - nodeOff[k]) * c;
                if (std::abs (dyn) < 0.005) nodeOff[k] = 0.0;
            }
            for (int k = 0; k < kNodes; ++k)
            {
                const Coef c = nodeCoef (v, k, sr, nodeOff[k]);
                for (int ch = 0; ch < 2; ++ch) eq[(size_t) ch][(size_t) k].c = c;
            }
            if (dirty)
            {
                for (int ch = 0; ch < 2; ++ch)
                {
                    hp[(size_t) ch].c = v[pHP] > 21.0f ? highpass (sr, v[pHP]) : Coef {};
                    lp[(size_t) ch].c = v[pLP] < 19990.0f ? lowpass (sr, v[pLP]) : Coef {};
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
                if (carveMode >= 1 && ! link) link = std::make_shared<Link>();
                linkOn = false;
                if (link && link->ok())
                {
                    float b8[8];
                    if (carveMode == 1) { float o[8]; for (int i = 0; i < 8; ++i) o[i] = (float) ownDb[i]; link->write (carveSlot, o); }
                    else if (carveMode == 2 && link->read (carveSlot, b8))
                    {
                        linkOn = true;
                        for (int i = 0; i < 8; ++i)
                        {
                            partnerDb[i] = b8[i];
                            const double over = (partnerDb[i] - ownDb[i] + 6.0) / 18.0;
                            cutWant[i] = partnerDb[i] > -70.0 ? carveDepth * 12.0 * std::clamp (over, 0.0, 1.0) : 0.0;
                        }
                    }
                }
                if (! linkOn) for (int i = 0; i < 8; ++i) cutWant[i] = 0.0;
                for (int i = 0; i < 8; ++i)
                {
                    const double c = 1.0 - std::exp (-0.0213 / (cutWant[i] > cutNow[i] ? 0.03 : 0.2));
                    cutNow[i] += (cutWant[i] - cutNow[i]) * c; if (cutNow[i] < 0.01 && cutWant[i] == 0.0) cutNow[i] = 0.0;
                    const double f = bandHz (i * 4 + 2) ;
                    const Coef cf = cutNow[i] > 0.02 ? peaking (sr, f, -cutNow[i], 1.2) : Coef {};
                    for (int ch = 0; ch < 2; ++ch) carve[(size_t) ch][(size_t) i].c = cf;
                }
            }
        }

        inline void eqStage (double* x, double mi)
        {
            // the node detectors listen to the (mono) sound that comes in to the EQ
            for (int k = 0; k < kNodes; ++k) { const double y = det[(size_t) k].process (mi); detPow[k] += (y * y - detPow[k]) * 0.002; }
            double a = x[0], b = x[1];
            if (eqMode != 0) { const double m = 0.5 * (a + b), s = 0.5 * (a - b); a = m; b = s; }
            double* tgt[2] = { &a, &b };
            const int first = eqMode == 2 ? 1 : 0, last = eqMode == 1 ? 0 : 1;
            for (int c = first; c <= last; ++c)
            {
                double y = *tgt[c];
                y = hp[(size_t) c].process (y);
                for (int k = 0; k < kNodes; ++k) y = eq[(size_t) c][(size_t) k].process (y);
                y = lp[(size_t) c].process (y);
                *tgt[c] = y;
            }
            if (eqMode != 0) { x[0] = a + b; x[1] = a - b; } else { x[0] = a; x[1] = b; }
        }

        inline void compStage (double* x)
        {
            if (! compOn) return;
            const double dryL = x[0], dryR = x[1];
            const double dl = scHp[0].process (x[0]), dr = scHp[1].process (x[1]);
            const double lvIn = 20.0 * std::log10 (std::max (1.0e-6, std::max (std::abs (dl), std::abs (dr))));
            const double lv = lvIn - character * grPrev;                         // at Character 100 the detector sees what comes out
            const double target = compGr (lv, thresh, ratio, knee);
            grS = target > grS ? target + (grS - target) * atkC : target + (grS - target) * relC;
            grPrev = grS;
            const double g = std::pow (10.0, (-grS + autoDb + makeupDb) / 20.0);
            const double wl = dryL * g, wr = dryR * g;
            x[0] = dryL * (1.0 - compMix) + wl * compMix; x[1] = dryR * (1.0 - compMix) + wr * compMix;
        }

        inline void carveStage (double* x)
        {
            if (carveMode != 2 || ! linkOn) { bool any = false; for (int i = 0; i < 8; ++i) if (cutNow[i] > 0.02) any = true; if (! any) return; }
            for (int c = 0; c < 2; ++c) { double y = x[c]; for (int i = 0; i < 8; ++i) if (cutNow[i] > 0.02) y = carve[(size_t) c][(size_t) i].process (y); x[c] = y; }
        }

        double sr = 48000.0, kPow = 0.0002;
        float cur[kNumParams] {}, last[kNumParams] {};
        std::array<float, kNumParams> pv {};
        bool cached = false, snapped = false, dirty = true, compOn = true, autoOn = true, linkOn = false;
        double thresh = -18.0, ratio = 2.0, knee = 6.0, character = 0.3, compMix = 1.0, makeupDb = 0.0, autoDb = 0.0, carveDepth = 0.5, outG = 1.0;
        double atkC = 0.99, relC = 0.999, grS = 0.0, grPrev = 0.0, inPk = 0.0, outPk = 0.0;
        int order = 0, eqMode = 0, carveMode = 0, carveSlot = 0, tick = 0, carveTick = 0;
        std::array<std::array<Bq, kNodes>, 2> eq;
        std::array<Bq, 2> hp, lp, scHp;
        std::array<std::array<Bq, 8>, 2> carve;
        std::array<std::array<Bq, kBands>, 2> an;
        std::array<std::array<double, kBands>, 2> pw {};
        std::array<Bq, kNodes> det;
        double detPow[kNodes] {}, nodeEnv[kNodes] {}, nodeOff[kNodes] {}, cutNow[8] {}, cutWant[8] {}, ownDb[8] {}, partnerDb[8] {};
        std::array<sk::Limiter, 1> lim;
        sk::LoudMeter meter;
        sk::SpecAnalyser specIn, specOut;
        std::shared_ptr<Link> link;
    };
}
