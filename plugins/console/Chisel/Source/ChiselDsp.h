#pragma once

// Chisel DSP (plain C++, no JUCE): a six-node EQ (low shelf, four bells, high shelf; a high-pass and a low-pass; every node can be dynamic and the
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
//   Carve:        Send writes this instance's eight band levels to a channel (ChiselLink.h); Receive reads the channel and, in each band, turns this
//                 sound down by Depth x 12 dB x clamp ((theirs - ours + 6) / 18).
//   Look-ahead:   the sound waits 3 ms in front of the compressor while the detector hears it at once, so the gain is already on its way down when a hit
//                 lands. Every pair waits, also one that is Off and also with the compressor off, so the latency only depends on the switch.
// Latency is the limiter's (1.5 ms), and 3 ms more with Look-ahead on.

#include "SkDsp.h"
#include "SkMeter.h"
#include "SkSpectrum.h"
#include "ChiselSpec.h"
#include "SkSpatial.h"
#include "ChiselParams.h"
#include "ChiselLink.h"
#include "ChiselRoom.h"
#include "ChiselMb.h"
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
        if (! (wp > 0.0) || wp > 0.95 * 3.141592653589793 || w0 > 0.95 * 3.141592653589793) return false;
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
    // 1.31.0: the low and high cut at 12, 24 or 48 dB per octave: one, two or four Butterworth sections. Resonance rings the sharpest section, by the same
    // factor at every slope, so the peak at the corner is the same height whatever the slope. At 12 dB it is the filter it always was.
    constexpr int kCutSections = 4;
    inline int cutSections (float slope) { const int s = (int) (slope + 0.5f); return s <= 0 ? 1 : (s == 1 ? 2 : 4); }
    inline double cutQ (int sections, int i, float ring)
    {
        if (sections == 1) return 0.7071 + 0.07 * ring;
        static const double two[2] = { 0.54119610, 1.30656296 }, four[4] = { 0.50979558, 0.60134489, 0.89997622, 2.56291545 };
        const double q = sections == 2 ? two[i] : four[i];
        return i == sections - 1 ? q * (1.0 + 0.07 * ring / 0.7071) : q;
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
            std::array<float, sk::SpecAnalyser::kCols> specLearn {};             // the input for LEARN: the same columns, finer, untilted (ChiselSpec.h)
            std::array<float, kNodes> nodeLevel {}, nodeOffset {}; // each node's band level (dB) and what its dynamic adds now (dB)
            std::array<float, kNodes> nodeThr {};                  // 1.31.0: the level each node moves above now (dB): the set one, or the one it found
            std::array<float, 8> carveCut {}, partner {}, own {};  // Carve: what is taken off each band (dB), what the other instance sends, what this one measures
            std::array<float, kHelpers> helperGain {};             // the Fix layer: what each helper takes off now (dB)
            std::array<float, 4> mbGr {}, mbLevel {}; int mbBands = 0;   // the multiband compressor: what each band takes off (dB) and its level (dB); 0 = single band
            float gr = 0.0f, inLevel = 0.0f, outLevel = 0.0f, lufs = -70.0f, autoMakeup = 0.0f;   // autoMakeup: what Auto Makeup adds now (dB)
            bool limiting = false;                                  // 1.31.0: the limiter has turned something down in the last half second
            bool carveLive = false;
            // 1.15.0: the nodes as they are NOW (frequency, gain with the dynamic and Gale added, Q), whether a node follows the sound, how much of its gain is in (0..1.5) and how far its peak (or dip) sticks out (dB)
            std::array<float, kNodes> nodeF {}, nodeG {}, nodeQ {}, trkLevel {}, trkExcess {};
            std::array<bool, kNodes> trkOn {};
            // 1.16.0: Gale: how far the EQ is from the Calm curve toward the Gale curve now (0..1, before the Gale amount), and the level that drives it (dB)
            std::array<float, kNodes> nodeLoud {};                  // 1.27.0: what the Loud EQ adds to each node now (dB)
            float galeMorph = 0.0f, galeLevelDb = -120.0f;
            // 1.29.0: the rate the filters run at (the curve is drawn at it), Carve's Q, and which of the tracks it makes room for are heard now
            float rate = 48000.0f, carveQ = 0.8f; std::array<bool, 3> roomLive {};
        };

        // ---- the shared maths (also for the window)
        static double bandHz (int b) { return 30.0 * std::pow (16000.0 / 30.0, (double) b / (double) (kBands - 1)); }
        static double responseDb (const float* v, double f, double sr = 48000.0)
        {
            double db = 0.0;
            for (int k = 0; k < kNodes; ++k) db += magDb (nodeCoef (v, k, sr, 0.0), f, sr);
            if (v[pHP] > 21.0f) { const int n = cutSections (v[pHPSlope]); for (int i = 0; i < n; ++i) db += magDb (highpass (sr, v[pHP], cutQ (n, i, v[pHPRes])), f, sr); }
            if (v[pLP] < 19990.0f) { const int n = cutSections (v[pLPSlope]); for (int i = 0; i < n; ++i) db += magDb (lowpass (sr, v[pLP], cutQ (n, i, v[pLPRes])), f, sr); }
            return db;
        }
        // 1.29.0: the whole EQ as it is NOW, for the window: the nodes where they are (chasing, reacting, the Loud EQ), the low and high cut, the auto cuts
        // and what Make room takes off. v: the parameters as they are set. It is the first pair's; the compressor is not in it.
        static void liveNodes (float* v, const View& w)
        {
            applyAll (v);
            for (int k = 0; k < kNodes; ++k)
            {
                if (w.trkOn[(size_t) k]) { v[pF (k)] = w.nodeF[(size_t) k]; v[pQ (k)] = w.nodeQ[(size_t) k]; v[pG (k)] = w.nodeG[(size_t) k]; }
                else v[pG (k)] += w.nodeOffset[(size_t) k];
                v[pG (k)] += w.nodeLoud[(size_t) k];
            }
        }
        static double extraDb (const float* v, const View& w, double f)                   // the auto cuts and Make room alone
        {
            double db = 0.0; const double sr = w.rate;
            for (int h = 0; h < kHelpers; ++h) if (w.helperGain[(size_t) h] < -0.02f) db += magDb (peaking (sr, v[pHelper0 + 3 * h], w.helperGain[(size_t) h], std::max (0.3f, v[pHelper0 + 3 * h + 1])), f, sr);
            for (int i = 0; i < 8; ++i) if (w.carveCut[(size_t) i] > 0.02f) db += magDb (peaking (sr, bandHz (i * 4 + 2), -w.carveCut[(size_t) i], w.carveQ), f, sr);
            return db;
        }
        // live: from liveNodes()
        static double liveDb (const float* live, const View& w, double f) { return (live[pEqOn] > 0.5f ? responseDb (live, f, w.rate) : 0.0) + extraDb (live, w, f); }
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
            if (v[pOn (k)] < 0.5f) return {};
            const double f = v[pF (k)], g = v[pG (k)] + dynDb, q = v[pQ (k)];
            const int ty = std::clamp ((int) (v[pType (k)] + 0.5f), 0, 5);
            if (ty == tNotch) return notch (sr, f, std::max (0.3, q));
            if (ty == tLowCut) return highpass (sr, f, std::max (0.3, q) * 0.9);                       // Q 0.7 is a plain 12 dB cut
            if (ty == tHighCut) return lowpass (sr, f, std::max (0.3, q) * 0.9);
            if (std::abs (g) < 0.01) return {};
            return ty == tLowShelf ? lowShelf (sr, f, g, q) : (ty == tHighShelf ? highShelf (sr, f, g, q) : peaking (sr, f, g, q));
        }
        // Look-ahead (1.30.0): how long the sound waits, in samples, and the latency the plugin has with these parameters
        static int lookSamples (double rate) { return (int) std::lround (0.003 * rate); }
        static int latencyFor (const float* v, double rate) { sk::Limiter l; l.prepare (rate, 1.5, 80.0, true); return l.latency() + (v[pLook] > 0.5f ? lookSamples (rate) : 0); }
        static double compGr (double inDb, double thr, double ratio, double knee)
        {
            const double over = inDb - thr, slope = 1.0 - 1.0 / std::max (1.0, ratio);
            if (knee > 0.01 && over > -knee * 0.5 && over < knee * 0.5) return slope * (over + knee * 0.5) * (over + knee * 0.5) / (2.0 * knee);
            return over <= 0.0 ? 0.0 : over * slope;
        }

        void prepare (double sampleRate)
        {
            sr = sampleRate; mb.prepare (sr); laMax = lookSamples (sr); laN = 0; mb.setDelay (0); la.init (laMax); laDet.init (laMax); laIn.init (laMax);
            for (int b = 0; b < kBands; ++b) for (int c = 0; c < 2; ++c) { an[(size_t) c][(size_t) b].c = bandpass (sr, bandHz (b), 4.2); an[(size_t) c][(size_t) b].reset(); pw[(size_t) c][(size_t) b] = 0.0; }
            for (int k = 0; k < kNodes; ++k) { det[(size_t) k].c = bandpass (sr, 1000.0, 1.0); det[(size_t) k].reset(); }
            for (int h = 0; h < kHelpers; ++h) { hDet[(size_t) h].c = bandpass (sr, 1000.0, 2.0); hDet[(size_t) h].reset(); }
            for (auto& l : lim) l.prepare (sr, 1.5, 80.0, true);
            meter.prepare (sr); specIn.prepare (sr); specOut.prepare (sr); specLearn.prepare (sr);
            kPow = 1.0 - std::exp (-1.0 / (0.1 * sr));
            for (int i = 0; i < kNumParams; ++i) pv[(size_t) i] = kParams[i].def;
            for (int k = 0; k < kNodes; ++k) { detF[k] = 0.0; for (auto& c : ncKey[k]) c = 0.0; }              // every filter is designed again at this rate
            cached = false; trkSeeded = false; smK = 1.0 - sk::timeCoef (0.010, sr);
            k002 = sr == 48000.0 ? 0.002 : 1.0 - std::pow (0.998, 48000.0 / sr);              // the detectors' averaging, about 10 ms at every rate
            pkFall = sr == 48000.0 ? 0.9997 : std::pow (0.9997, 48000.0 / sr); wStep = 1.0 / (0.008 * sr);
            dipDn = 1.0 / (0.004 * sr); dipUp = 1.0 / (0.010 * sr); dipHold = (int) (0.001 * sr) + 16;
            if (! link) link = Link::shared();   // Carve's shared file is opened here, not on the audio thread when Carve is first switched on
            reset();
        }
        void reset()
        {
            for (auto& ch : eq) for (auto& b : ch) b.reset();
            for (auto& ch : hp) for (auto& b : ch) b.reset(); for (auto& ch : lp) for (auto& b : ch) b.reset(); for (auto& b : scHp) b.reset();
            for (int k = 0; k < kNodes; ++k) { nodeMean[k] = 0.0; nodeHeardS[k] = 0.0; nodeThr[k] = cur[pDT (k)]; }
            for (auto& ch : carve) for (auto& b : ch) b.reset();
            for (auto& ch : an) for (auto& b : ch) b.reset();
            for (auto& ch : pw) for (auto& v : ch) v = 0.0;
            for (auto& b : det) b.reset();
            for (auto& b : hDet) b.reset(); for (auto& c : hq) for (auto& b : c) b.reset();
            for (int h = 0; h < kHelpers; ++h) { hPw[h] = 0.0; hMean[h] = -120.0; hGain[h] = 0.0; hRaw[h] = 0.0; hAct[h] = false; } bPw = 0.0; aMean = -120.0; aMeanSeed = true;
            for (auto& l : lim) l.reset();
            for (auto& b : hearBq) b.reset(); limHold = 0;
            la.reset(); laDet.reset(); laIn.reset();
            meter.reset(); specIn.reset(); specOut.reset(); specLearn.reset();
            grS = 0.0; grPrev = 0.0; pkEnv = 0.0; pkHold = 0; grMean = 0.0; mb.reset(); tick = 0; for (auto& v : nodeEnv) v = 0.0; for (auto& v : nodeOff) v = 0.0; for (auto& v : cutNow) v = 0.0; for (auto& v : cutWant) v = 0.0;
            inPk = outPk = 0.0;
            // everything that remembers the sound, so a reset gives the same render as a new engine
            for (auto& v : detPow) v = 0.0;
            rmsPw = 0.0; tLo[0] = tLo[1] = 0.0; detL = detR = 0.0; galePw = 0.0; galeM = 0.0; autoDb = 0.0; carveTick = 0; trkTick = 0;
            for (auto& v : ownDb) v = 0.0; for (auto& v : partnerDb) v = -120.0;
            for (int k = 0; k < kNodes; ++k) if (trkOnK[k]) seedTrack (k);
            if (waiting && cached) { waiting = false; apply (last); }
            eqOv = eqOvWant; dipState = 0; dipG = 1.0; gSnap = false; snapped = false;
        }
        void regenerate (unsigned int) {}
        void setOutput (sk::OutMode, double) {}
        void command (int) {}
        void setTransport (double, double, bool) {}
        int getLatencySamples() const { return lim[0].latency() + laN; }
        int maxLatencySamples() const { return lim[0].latency() + laMax; }

        void setParams (const float* v)
        {
            if (cached && std::memcmp (v, last, sizeof last) == 0) return;
            std::memcpy (last, v, sizeof last); cached = true;
            // a switch that swaps the signal path (a node's type, what the EQ works on, the order, the number of bands) waits for the bottom of a short dip, with everything set with it
            waiting = gSnap && pathDiffers (v);
            if (waiting && (v[pLook] > 0.5f) != (raw[pLook] > 0.5f)) lookDip = true;                // (it moves a pair that is Off too, so that one dips as well)
            if (waiting) { dipState = 1; return; }
            if (dipState == 1 && eqOvWant == eqOv) dipState = 3;                                   // changed back before the bottom
            apply (v);
        }

    private:
        bool pathDiffers (const float* v) const
        {
            auto ch = [] (float a) { return (int) (a + 0.5f); };
            if (ch (v[pEqMode]) != ch (raw[pEqMode]) || ch (v[pLook]) != ch (raw[pLook])) return true;
            if (ch (v[pHPSlope]) != ch (raw[pHPSlope]) && (v[pHP] > 21.0f || raw[pHP] > 21.0f)) return true;
            if (ch (v[pLPSlope]) != ch (raw[pLPSlope]) && (v[pLP] < 19990.0f || raw[pLP] < 19990.0f)) return true;
            const bool comp = v[pCompOn] > 0.5f && raw[pCompOn] > 0.5f;
            if (comp && (ch (v[pOrder]) != ch (raw[pOrder]) || ch (v[pMbMode]) != ch (raw[pMbMode]))) return true;
            for (int k = 0; k < kNodes; ++k)
            {
                const int a = ch (raw[pType (k)]), b = ch (v[pType (k)]);
                if (ch (raw[pOn (k)]) != ch (v[pOn (k)]) && (a > tHighShelf || std::abs (raw[pG (k)]) > 0.01f || raw[pD (k)] != 0.0f)) return true;   // switching a node that does something
                const auto flat = [k] (const float* q, int ty) { return ty <= tHighShelf && std::abs (q[pG (k)]) < 0.01f && q[pD (k)] == 0.0f && q[pAllD] == 0.0f && q[pGale] == 0.0f; };
                if (ch (v[pCh (k)]) != ch (raw[pCh (k)]) && ! (flat (raw, a) && flat (v, b))) return true;
                if (a == b) continue;
                if (! (flat (raw, a) && flat (v, b))) return true;
            }
            return false;
        }
        void seedTrack (int k) { trkLogF[k] = std::log ((double) cur[pF (k)]); trkLogQ[k] = std::log ((double) cur[pQ (k)]); trkLvl[k] = 1.0; trkTgtLvl[k] = 1.0; trkExc[k] = 0.0; trkTgtLogF[k] = trkLogF[k]; trkTgtLogQ[k] = trkLogQ[k]; }
        void ceil() { const double c = thru && thruW >= 1.0 ? 1.0e12 : ceilLin; for (auto& l : lim) l.setCeiling (c); }   // Off: untouched (the limiter only delays it)
        void apply (const float* v)
        {
            if (v != raw) std::memcpy (raw, v, sizeof raw);
            dirty = true; moving = true;
            thresh = v[pCompThresh]; ratio = v[pRatio]; knee = v[pKnee]; character = v[pCharacter] * 0.01; compMix = v[pCompMix] * 0.01; compOn = v[pCompOn] > 0.5f;
            eqOn = v[pEqOn] > 0.5f; laN = v[pLook] > 0.5f ? laMax : 0; mb.setDelay (laN);
            makeupDb = v[pMakeup]; autoOn = v[pAuto] > 0.5f; order = v[pOrder] > 0.5f ? 1 : 0; eqMode = std::clamp ((int) (v[pEqMode] + 0.5f), 0, 2);
            carveMode = std::clamp ((int) (v[pCarveMode] + 0.5f), 0, 2); carveSlot = std::clamp ((int) (v[pCarveSlot] + 0.5f), 0, 7); carveDepth = v[pCarveDepth] * 0.01;
            outG = sk::dbToLin (v[pOutput]);
            ceilLin = v[pCeiling] > -0.05f ? 1.0e12 : sk::dbToLin (v[pCeiling]);          // 0 dB: the limiter is off (it only delays)
            ceil();
            hear = std::clamp ((int) (v[pHear] + 0.5f), 0, kNodes); keyOn = v[pKey] > 0.5f;
            const double aa = std::exp (-1.0 / (std::max (0.05, (double) v[pAttack]) * 0.001 * sr)), rr = std::exp (-1.0 / (std::max (1.0, (double) v[pRelease]) * 0.001 * sr));
            atkC = aa; relC = rr;
            holdN = (int) std::lround (0.013 * sr); pkRel = std::exp (-1.0 / (0.005 * sr)); mkK = 1.0 - std::exp (-1.0 / (1.0 * sr));
            detRms = v[pDetMode] > 0.5f; tilt = v[pTilt]; listen = v[pListen] > 0.5f;
            cvDirty = true; cvAtk = std::max (0.005, (double) v[pCvAtk] * 0.001); cvRel = std::max (0.02, (double) v[pCvRel] * 0.001); cvQ = v[pCvWidth];
            { const int rg = std::clamp ((int) (v[pCvRange] + 0.5f), 0, 3); for (int i = 0; i < 8; ++i) rangeOn[i] = rg == 0 || (rg == 1 && i <= 2) || (rg == 2 && i >= 3 && i <= 5) || (rg == 3 && i >= 6); }
            cv2Slot = std::clamp ((int) (v[pCv2Slot] + 0.5f), 0, 8) - 1; cv2Depth = v[pCv2Depth] * 0.01; cv3Slot = std::clamp ((int) (v[pCv3Slot] + 0.5f), 0, 8) - 1; cv3Depth = v[pCv3Depth] * 0.01;
            { static const double tau[3] = { 0.25, 0.1, 0.04 }; kPow = 1.0 - std::exp (-1.0 / (tau[std::clamp ((int) (v[pAnSpeed] + 0.5f), 0, 2)] * sr)); }
            dynAtk = std::max (0.001, (double) v[pDynAtk] * 0.001); dynRel = std::max (0.01, (double) v[pDynRel] * 0.001);
            for (int k = 0; k < kNodes; ++k)
            {
                const int c = std::clamp ((int) (v[pCh (k)] + 0.5f), 0, 3);
                if (c != nodeCh[k]) { nodeCh[k] = c; for (auto& ch : eq) ch[(size_t) k].reset(); }
            }
            {
                const int h = cutSections (v[pHPSlope]), l = cutSections (v[pLPSlope]);
                if (h != hpN) { hpN = h; for (auto& ch : hp) for (auto& b : ch) b.reset(); }
                if (l != lpN) { lpN = l; for (auto& ch : lp) for (auto& b : ch) b.reset(); }
            }
            { const double g = std::pow (10.0, tilt / 20.0); tiltLo = 1.0 / g; tiltHi = g; tiltK = std::exp (-6.283185307179586 * 1000.0 / sr); }
            std::memcpy (cur, v, sizeof cur);
            applyAll (cur);
            fixOn = v[pFixOn] > 0.5f; fixFollow = v[pFixFollow] * 0.01;
            trkAny = false;
            for (int k = 0; k < kNodes; ++k)
            {
                const int ty = std::clamp ((int) (cur[pType (k)] + 0.5f), 0, 5);
                const bool was = trkOnK[k];
                trkOnK[k] = v[pTrk (k)] > 0.5f && v[pOn (k)] > 0.5f && (ty == tBell || ty == tNotch);
                if (trkOnK[k]) trkAny = true;
                if (was && ! trkOnK[k] && snapped) { for (int q : { pF (k), pG (k), pQ (k) }) sm[q] = wk[q]; }       // set to Static: it glides home from where it was
                if (! trkOnK[k] || ! trkSeeded) seedTrack (k);                                                    // (a new engine starts at the place that is set, not at 20 Hz)
            }
            trkSeeded = true;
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

    public:
        // for the multichannel wrapper (Multi, below)
        void setEqOverride (int m) { eqOvWant = m; if (! gSnap) eqOv = m; else if (m != eqOv) dipState = 1; }
        void setFollower (bool f) { follower = f; }
        void setRoom (RoomClient* r) { room.p = r; }                                       // Make room: the first pair's (it belongs to Multi)
        void setThru (bool t) { thru = t; ceil(); }
        void setTrim (double lin) { pairTrim = lin; }
        void setExtGr (double g) { extGr = g; }
        double grNow() const { return grS; }
        double grApplied() const { return thru || ! compOn ? 0.0 : std::max (grS, extGr); }   // what is taken off this pair now (the link included)
        bool compActive() const { return compOn && ! thru; }
        bool limiting() const { return limHold > 0; }
        // 1.31.0: the sidechain input, sample by sample (have: the host's bus is on)
        void setSidechain (double l, double r, bool have) { scL = std::isfinite (l) ? l : 0.0; scR = std::isfinite (r) ? r : 0.0; scHas = have; }
        void copyCarve (const Dsp& L)
        {
            linkOn = L.linkOn;
            for (int i = 0; i < 8; ++i)
            {
                if (cutNow[i] == L.cutNow[i] && carveQ == cvQ) continue;
                cutNow[i] = L.cutNow[i];
                const Coef cf = cutNow[i] > 0.02 ? peaking (sr, bandHz (i * 4 + 2), -cutNow[i], cvQ) : Coef {};
                for (int ch = 0; ch < 2; ++ch) carve[(size_t) ch][(size_t) i].c = cf;
            }
            carveQ = cvQ;
        }
        void fillView (View& v) const
        {
            for (int b = 0; b < kBands; ++b) { v.inBands[(size_t) b] = (float) bandDb (0, b); v.outBands[(size_t) b] = (float) bandDb (1, b); }
            v.specIn = specIn.cols(); v.specOut = specOut.cols(); v.specLearn = specLearn.cols();
            for (int k = 0; k < kNodes; ++k) { v.nodeLevel[(size_t) k] = (float) nodeEnv[k]; v.nodeOffset[(size_t) k] = (float) nodeOff[k]; v.nodeLoud[(size_t) k] = (float) nodeLoud[k]; v.nodeThr[(size_t) k] = (float) nodeThr[k]; }
            for (int i = 0; i < 8; ++i) { v.carveCut[(size_t) i] = (float) cutNow[i]; v.partner[(size_t) i] = (float) partnerDb[i]; v.own[(size_t) i] = (float) ownDb[i]; }
            for (int h = 0; h < kHelpers; ++h) v.helperGain[(size_t) h] = (float) hGain[h];
            v.mbBands = mbN; for (int b = 0; b < 4; ++b) { v.mbGr[(size_t) b] = b < mbN ? (compActive() ? (float) mb.grOf (b) : 0.0f) : 0.0f; v.mbLevel[(size_t) b] = b < mbN ? (float) mb.levelOf (b) : -120.0f; }
            for (int k = 0; k < kNodes; ++k)
            {
                const bool on = trkOnK[k]; v.trkOn[(size_t) k] = on;
                v.nodeF[(size_t) k] = (float) (on ? std::exp (trkLogF[k]) : (double) cur[pF (k)]);
                v.nodeQ[(size_t) k] = (float) (on ? std::exp (trkLogQ[k]) : (double) cur[pQ (k)]);
                v.nodeG[(size_t) k] = (float) ((on ? (double) cur[pG (k)] * trkLvl[k] : (double) cur[pG (k)]) + nodeOff[k]);
                v.trkLevel[(size_t) k] = on ? (float) trkLvl[k] : 1.0f; v.trkExcess[(size_t) k] = on ? (float) trkExc[k] : 0.0f;
            }
            v.galeMorph = (float) galeM; v.galeLevelDb = (float) (10.0 * std::log10 (galePw + 1.0e-12) + 3.01);
            v.gr = (float) grApplied(); v.autoMakeup = compActive() ? (float) autoDb : 0.0f; v.inLevel = (float) std::min (1.0, inPk); v.outLevel = (float) std::min (1.0, outPk); v.lufs = (float) meter.momentary(); v.carveLive = linkOn;
            v.limiting = limiting();
            v.rate = (float) sr; v.carveQ = (float) cvQ; for (int i = 0; i < 3; ++i) v.roomLive[(size_t) i] = roomLive[i];
        }

        inline void process (double inL, double inR, double* out)
        {
            if (! std::isfinite (inL)) inL = 0.0;
            if (! std::isfinite (inR)) inR = 0.0;
            if ((tick++ & 15) == 0) update();
            autoDb = autoOn ? std::min (18.0, 0.5 * grMean) : 0.0;
            if (! gSnap) { outS = outG * pairTrim; cmS = compMix; mkS = autoDb + makeupDb; compW = compOn ? 1.0 : 0.0; eqW = eqOn ? 1.0 : 0.0; hearW = hear > 0 ? 1.0 : 0.0; listenW = listen ? 1.0 : 0.0; thruW = thru ? 1.0 : 0.0; ceil(); gSnap = true; }
            if (dipState != 0) dip();
            // Compressor, Listen and a pair's On fade over 8 ms instead of switching from one sample to the next
            if (compW != (compOn ? 1.0 : 0.0)) { if (compOn && compW == 0.0 && mbN > 0) mb.reset(); step (compW, compOn); }
            if (eqW != (eqOn ? 1.0 : 0.0))
            {
                if (eqOn && eqW == 0.0) { for (auto& ch : eq) for (auto& b : ch) b.reset(); for (auto& ch : hp) for (auto& b : ch) b.reset(); for (auto& ch : lp) for (auto& b : ch) b.reset(); }
                step (eqW, eqOn);
            }
            if (listenW != (listen ? 1.0 : 0.0)) step (listenW, listen);
            if (hearW != (hear > 0 ? 1.0 : 0.0)) { if (hear > 0 && hearW == 0.0) for (auto& b : hearBq) b.reset(); step (hearW, hear > 0); }
            if (thruW != (thru ? 1.0 : 0.0)) { step (thruW, thru); if (thruW >= 1.0) ceil(); }
            outS += (outG * pairTrim - outS) * smK; cmS += (compMix - cmS) * smK; mkS += (autoDb + makeupDb - mkS) * smK;   // 1.20.0: Output, Trim, Mix and Makeup glide
            galePw += (0.5 * (inL * inL + inR * inR) - galePw) * (1.0 / (0.3 * sr));
            double x[2] = { inL, inR }, thruX[2] = { inL, inR };
            laIn.push (inL, inR); if (laN > 0) { thruX[0] = laIn.get (0, laN); thruX[1] = laIn.get (1, laN); }
            inPk = std::max (inPk * pkFall, std::max (std::abs (inL), std::abs (inR)));
            // the analyser, and the node detectors, hear the input
            const double mi = 0.5 * (inL + inR);
            sideIn = 0.5 * (inL - inR);
            if (! follower) { analyse (0, mi); specIn.push (mi); }                       // (only the first pair's pictures are shown)
            if (! follower || trkAny) specLearn.push (mi);
            if (order == 0) { eqStage (x, mi); compStage (x); }
            else { compStage (x); eqStage (x, mi); }
            carveStage (x);
            laDet.push (detL, detR);
            const double lsL = laN > 0 ? laDet.get (0, laN) : detL, lsR = laN > 0 ? laDet.get (1, laN) : detR;      // Listen stays in time with the other tracks
            if (listenW >= 1.0) { x[0] = lsL; x[1] = lsR; }
            else if (listenW > 0.0) { x[0] += (lsL - x[0]) * listenW; x[1] += (lsR - x[1]) * listenW; }
            if (hearW > 0.0)                                                                    // one node's band alone, from the sound that comes in
            {
                const bool sideOnly = hear > 0 && nodeCh[hear - 1] == 3;                        // (a Side node: the band of what is different)
                const double sd = 0.5 * (thruX[0] - thruX[1]);
                for (int c = 0; c < 2; ++c) { const double y = hearBq[(size_t) c].process (sideOnly ? sd : thruX[c]); x[c] += (y - x[c]) * hearW; }
            }
            if (thruW >= 1.0) { const double g = lookDip ? dipG * dipG * (3.0 - 2.0 * dipG) : 1.0; x[0] = thruX[0] * g; x[1] = thruX[1] * g; }   // Off: no Output or Trim either
            else
            {
                const double g = dipState == 0 ? outS : outS * dipG * dipG * (3.0 - 2.0 * dipG);
                for (int c = 0; c < 2; ++c) x[c] *= g;
                if (thruW > 0.0) { x[0] += (thruX[0] - x[0]) * thruW; x[1] += (thruX[1] - x[1]) * thruW; }
            }
            if (! thru && std::max (std::abs (x[0]), std::abs (x[1])) > ceilLin) limHold = (int) (0.5 * sr); else if (limHold > 0) --limHold;
            lim[0].process (x[0], x[1], x[0], x[1]);
            if (! std::isfinite (x[0]) || ! std::isfinite (x[1])) { x[0] = x[1] = 0.0; reset(); }
            if (! follower) { analyse (1, 0.5 * (x[0] + x[1])); specOut.push (0.5 * (x[0] + x[1])); meter.process (x[0], x[1]); }
            outPk = std::max (outPk * pkFall, std::max (std::abs (x[0]), std::abs (x[1])));
            out[0] = x[0]; out[1] = x[1];
            for (int k = 2; k < 8; ++k) out[k] = 0.0;
        }

    private:
        void step (double& w, bool up) { w = up ? std::min (1.0, w + wStep) : std::max (0.0, w - wStep); }
        void dip()                                                              // 4 ms down, the change, 10 ms up
        {
            if (dipState == 1)
            {
                dipG -= dipDn;
                if (dipG <= 0.0) { dipG = 0.0; dipState = 2; dipN = dipHold; eqOv = eqOvWant; if (waiting) { waiting = false; apply (last); } snapped = false; }
            }
            else if (dipState == 2) { if (--dipN <= 0) dipState = 3; }
            else { dipG += dipUp; if (dipG >= 1.0) { dipG = 1.0; dipState = 0; lookDip = false; } }
        }
        // the EQ's settings glide over about 10 ms (frequency and Q by ratio), so automation does not step from block to block; settled, they are the dials' values exactly
        void glide()
        {
            if (! snapped) { std::memcpy (sm, cur, sizeof sm); hpW = cur[pHP] > 21.0f ? 1.0 : 0.0; lpW = cur[pLP] < 19990.0f ? 1.0 : 0.0; snapped = true; moving = true; settled = true; return; }
            if (! moving) return;
            float was[kNumParams]; std::memcpy (was, sm, sizeof was); std::memcpy (sm, cur, sizeof sm);
            const double a = 1.0 - std::exp (-16.0 / (0.010 * sr)); bool more = false;
            auto lin = [&] (int p) { const float d = cur[p] - was[p]; if (std::abs (d) > 0.005f) { sm[p] = was[p] + (float) a * d; more = true; } };
            auto rat = [&] (int p) { const float q = cur[p] / was[p]; if (std::abs (q - 1.0f) > 0.0005f) { sm[p] = was[p] * (float) std::pow ((double) q, a); more = true; } };
            for (int k = 0; k < kNodes; ++k) { rat (pF (k)); lin (pG (k)); rat (pQ (k)); lin (pGaleG0 + k); }
            if (hpW > 0.0 && cur[pHP] > 21.0f) rat (pHP); else if (cur[pHP] <= 21.0f) sm[pHP] = was[pHP];           // switched off: it fades out where it was
            if (lpW > 0.0 && cur[pLP] < 19990.0f) rat (pLP); else if (cur[pLP] >= 19990.0f) sm[pLP] = was[pLP];
            lin (pHPRes); lin (pLPRes); lin (pGale);
            settled = ! more;
        }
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
                const bool used = (any && maxCut < -0.05) || hAct[h];                   // one that is switched off while it cuts lets go at the Dynamic Release
                if (! used) { hGain[h] = 0.0; hRaw[h] = 0.0; if (hAct[h]) { hAct[h] = false; for (auto& c : hq) c[(size_t) h].reset(); } continue; }
                helpersLive = true;
                const double f = v[pHelper0 + 3 * h], q = v[pHelper0 + 3 * h + 1];
                if (dirty || hF[h] != f) { hF[h] = f; hDet[(size_t) h].c = bandpass (sr, f, 2.0); }
                if (! any || maxCut >= -0.05) hRaw[h] = 0.0;
                else if (! tlOn)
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
            std::memcpy (wk, sm, sizeof wk);
            for (int k = 0; k < kNodes; ++k)
            {
                if (! trkOnK[k]) continue;
                trkLogF[k] += (trkTgtLogF[k] - trkLogF[k]) * a; trkLogQ[k] += (trkTgtLogQ[k] - trkLogQ[k]) * a; trkLvl[k] += (trkTgtLvl[k] - trkLvl[k]) * a;
                wk[pF (k)] = (float) std::clamp (std::exp (trkLogF[k]), 20.0, 20000.0); wk[pQ (k)] = (float) std::clamp (std::exp (trkLogQ[k]), 0.3, 8.0);
                wk[pG (k)] = (float) std::clamp ((double) sm[pG (k)] * trkLvl[k], -18.0, 18.0);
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
            glide();
            const float* v = sm;
            if (trkAny) { trackNodes(); v = wk; }
            // node detectors, smoothed offsets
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
                if (detF[k] != v[pF (k)] || detQ[k] != v[pQ (k)]) { detF[k] = v[pF (k)]; detQ[k] = v[pQ (k)]; det[(size_t) k].c = bandpass (sr, v[pF (k)], std::max (0.5, (double) v[pQ (k)])); }
                const double lv = 10.0 * std::log10 (2.0 * detPow[k] + 1.0e-12);
                nodeEnv[k] = lv;
                const double dyn = v[pOn (k)] > 0.5f ? v[pD (k)] * 0.01 : 0.0;
                // the node's own average level (about 2 s, silence left out): where Auto puts its line. At the start it averages what it has heard so far.
                if (lv > -75.0)
                {
                    nodeHeardS[k] = std::min (2.0, nodeHeardS[k] + dt);
                    nodeMean[k] += (lv - nodeMean[k]) * std::min (1.0, dt / std::max (dt, nodeHeardS[k]));
                }
                const bool autoThr = v[pDAuto (k)] > 0.5f;
                nodeThr[k] = autoThr ? (nodeHeardS[k] > 0.0 ? std::clamp (nodeMean[k] + (double) v[pAllDT], -75.0, 0.0) : 0.0) : (double) v[pDT (k)];
                const double amt = autoThr && ! (nodeHeardS[k] > 0.0) ? 0.0 : std::clamp ((lv - nodeThr[k]) / (autoThr ? 9.0 : 12.0), 0.0, 1.0);
                const double want = dyn * 12.0 * amt;
                const double atk = v[pNAtk (k)] > 0.5f ? 0.001 * v[pNAtk (k)] : dynAtk, rel = v[pNRel (k)] > 0.5f ? 0.001 * std::max (10.0f, v[pNRel (k)]) : dynRel;
                const double c = 1.0 - std::exp (-dt / (std::abs (want) > std::abs (nodeOff[k]) ? atk : rel));
                nodeOff[k] += (want - nodeOff[k]) * c;
                if (std::abs (dyn) < 0.005 && std::abs (nodeOff[k]) < 0.01) nodeOff[k] = 0.0;
            }
            for (int k = 0; k < kNodes; ++k)
            {
                nodeLoud[k] = v[pOn (k)] > 0.5f ? galeAmt * galeM * ((double) v[pGaleG0 + k] - (double) v[pG (k)]) : 0.0;
                const double add = nodeOff[k] + nodeLoud[k];
                const double key[5] = { v[pOn (k)] > 0.5f ? v[pType (k)] : -1.0f, v[pF (k)], v[pG (k)], v[pQ (k)], add };
                if (std::equal (key, key + 5, ncKey[k])) continue;                                                  // nothing moved: the same filter
                std::copy (key, key + 5, ncKey[k]);
                const Coef c = nodeCoef (v, k, sr, add);
                for (int ch = 0; ch < 2; ++ch) eq[(size_t) ch][(size_t) k].c = c;
            }
            if (hear > 0)                                                       // the band the node works on, where it is now
            {
                const int k = hear - 1, ty = std::clamp ((int) (v[pType (k)] + 0.5f), 0, 5);
                const double f = v[pF (k)], q = std::max (0.5, (double) v[pQ (k)]);
                const Coef c = ty == tLowShelf || ty == tLowCut ? lowpass (sr, f) : ty == tHighShelf || ty == tHighCut ? highpass (sr, f) : bandpass (sr, f, q);
                for (auto& b : hearBq) b.c = c;
            }
            updateHelpers (v, dt);
            if (dirty || moving)
            {
                for (int ch = 0; ch < 2; ++ch)
                {
                    for (int i = 0; i < hpN; ++i) hp[(size_t) ch][(size_t) i].c = highpass (sr, v[pHP], cutQ (hpN, i, v[pHPRes]));
                    for (int i = 0; i < lpN; ++i) lp[(size_t) ch][(size_t) i].c = lowpass (sr, v[pLP], cutQ (lpN, i, v[pLPRes]));
                    scHp[(size_t) ch].c = highpass (sr, std::max (20.0, (double) v[pScHP]));
                }
                dirty = false; if (settled) moving = false;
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
                                linkOn = false;
                const bool byName = room != nullptr && room->active();             // 1.29.0: tracks picked by name; without any, the letters of before
                if (room != nullptr) room->publish (ownDb);
                for (auto& r : roomLive) r = false;
                if (link && link->ok())
                {
                    float b8[8];
                    if (carveMode == 1) { float o[8]; for (int i = 0; i < 8; ++i) o[i] = (float) ownDb[i]; link->write (carveSlot, o); }
                    else if (carveMode == 2 && ! byName)
                    {
                        for (int i = 0; i < 8; ++i) cutWant[i] = 0.0;
                        const int slots[3] = { carveSlot, cv2Slot, cv3Slot }; const double depths[3] = { carveDepth, cv2Depth, cv3Depth };
                        for (int sIx = 0; sIx < 3; ++sIx)
                        {
                            if (slots[sIx] < 0 || ! link->read (slots[sIx], b8)) { if (sIx == 0) for (auto& p : partnerDb) p = -120.0; continue; }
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
                if (carveMode == 2 && byName)
                {
                    float b8[8]; bool shown = false;                         // one How Much for every track in the list
                    for (int i = 0; i < 8; ++i) { cutWant[i] = 0.0; partnerDb[i] = -120.0; }
                    for (int k = 0; k < 3; ++k)
                    {
                        if (! room->read (k, b8)) continue;
                        linkOn = true; roomLive[k] = true;
                        for (int i = 0; i < 8; ++i)
                        {
                            partnerDb[i] = shown ? std::max (partnerDb[i], (double) b8[i]) : (double) b8[i];
                            const double over = (b8[i] - ownDb[i] + 12.0) / 12.0, w = b8[i] > -70.0 ? carveDepth * 18.0 * std::clamp (over, 0.0, 1.0) : 0.0;
                            cutWant[i] = std::max (cutWant[i], rangeOn[i] ? w : 0.0);
                        }
                        shown = true;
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
            for (int k = 0; k < kNodes; ++k) { const double y = det[(size_t) k].process (keyOn && scHas ? 0.5 * (scL + scR) : (nodeCh[k] == 3 ? sideIn : mi)); detPow[k] += (y * y - detPow[k]) * k002; }
            if (helpersLive) { for (int h = 0; h < kHelpers; ++h) { const double y = hDet[(size_t) h].process (mi); hPw[h] += (y * y - hPw[h]) * k002; } bPw += (mi * mi - bPw) * k002; }
            // High Pass and Low Pass fade in and out over 8 ms
            const bool hpWant = cur[pHP] > 21.0f, lpWant = cur[pLP] < 19990.0f;
            if (hpW != (hpWant ? 1.0 : 0.0)) { if (hpWant && hpW == 0.0) for (auto& ch : hp) for (auto& f : ch) f.reset(); step (hpW, hpWant); }
            if (lpW != (lpWant ? 1.0 : 0.0)) { if (lpWant && lpW == 0.0) for (auto& ch : lp) for (auto& f : ch) f.reset(); step (lpW, lpWant); }
            const bool hpOn = hpW > 0.0, lpOn = lpW > 0.0;
            const int em = eqOv >= 0 ? eqOv : eqMode;
            for (int k = 0; k < kNodes; ++k) if (nodeCh[k] != 0 && nodeCh[k] - 1 != em) { eqMixed (x, em, hpOn, lpOn); return; }
            double a = x[0], b = x[1];
            if (em != 0) { const double m = 0.5 * (a + b), s = 0.5 * (a - b); a = m; b = s; }
            double* tgt[2] = { &a, &b };
            const int first = em == 2 ? 1 : 0, last = em == 1 ? 0 : 1;
            for (int c = first; c <= last; ++c)
            {
                double y = *tgt[c];
                if (eqW > 0.0)                                                    // (the EQ's own switch fades over 8 ms; the auto cuts between its two parts stay)
                {
                    const double in = y;
                    if (hpOn) { double f = y; for (int i = 0; i < hpN; ++i) f = hp[(size_t) c][(size_t) i].process (f); y = hpW >= 1.0 ? f : y + (f - y) * hpW; }
                    for (int k = 0; k < kNodes; ++k) y = eq[(size_t) c][(size_t) k].process (y);
                    if (eqW < 1.0) y = in + (y - in) * eqW;
                }
                for (int h = 0; h < kHelpers; ++h) if (hAct[h]) y = hq[(size_t) c][(size_t) h].process (y);
                if (lpOn && eqW > 0.0) { double f = y; for (int i = 0; i < lpN; ++i) f = lp[(size_t) c][(size_t) i].process (f); const double w = lpW * eqW; y = w >= 1.0 ? f : y + (f - y) * w; }
                *tgt[c] = y;
            }
            if (em != 0) { x[0] = a + b; x[1] = a - b; } else { x[0] = a; x[1] = b; }
        }

        // 1.31.0: at least one node works on something else than the rest of the EQ: every stage goes to its own part and back (the same order as above)
        inline void eqMixed (double* x, int em, bool hpOn, bool lpOn)
        {
            double l = x[0], r = x[1];
            auto on = [&] (int mode, auto&& f)          // mode 0: both channels, 1: the middle, 2: the sides
            {
                if (mode == 0) { l = f (0, l); r = f (1, r); return; }
                double m = 0.5 * (l + r), s = 0.5 * (l - r);
                if (mode == 1) m = f (0, m); else s = f (1, s);
                l = m + s; r = m - s;
            };
            if (eqW > 0.0)
            {
                const double inL = l, inR = r;
                if (hpOn) on (em, [&] (int c, double y) { double f = y; for (int i = 0; i < hpN; ++i) f = hp[(size_t) c][(size_t) i].process (f); return hpW >= 1.0 ? f : y + (f - y) * hpW; });
                for (int k = 0; k < kNodes; ++k) on (nodeCh[k] == 0 ? em : nodeCh[k] - 1, [&] (int c, double y) { return eq[(size_t) c][(size_t) k].process (y); });
                if (eqW < 1.0) { l = inL + (l - inL) * eqW; r = inR + (r - inR) * eqW; }
            }
            for (int h = 0; h < kHelpers; ++h) if (hAct[h]) on (em, [&] (int c, double y) { return hq[(size_t) c][(size_t) h].process (y); });
            if (lpOn && eqW > 0.0) on (em, [&] (int c, double y) { double f = y; for (int i = 0; i < lpN; ++i) f = lp[(size_t) c][(size_t) i].process (f); const double w = lpW * eqW; return w >= 1.0 ? f : y + (f - y) * w; });
            x[0] = l; x[1] = r;
        }

        inline void compStage (double* x)
        {
            const bool keyed = keyOn && scHas && mbN == 0;                          // (3 and 4 bands listen to the sound itself)
            const double now[2] = { keyed ? scL : x[0], keyed ? scR : x[1] };      // Look-ahead: the detector hears this, the gain goes on what came in 3 ms ago
            la.push (x[0], x[1]); if (laN > 0) { x[0] = la.get (0, laN); x[1] = la.get (1, laN); }
            if (compW <= 0.0) { if (listenW > 0.0) detector (now); return; }          // (Listen works with the compressor off too: it played a frozen value)
            const double dx[2] = { x[0], x[1] };
            compBody (x, now);
            if (compW < 1.0) for (int c = 0; c < 2; ++c) x[c] = dx[c] + (x[c] - dx[c]) * compW;
        }
        // what the compressor listens to: the high-pass and the tilt
        inline void detector (const double* x)
        {
            double dl = scHp[0].process (x[0]), dr = scHp[1].process (x[1]);
            if (std::abs (tilt) > 0.05) { tLo[0] = tiltK * tLo[0] + (1.0 - tiltK) * dl; tLo[1] = tiltK * tLo[1] + (1.0 - tiltK) * dr; dl = tLo[0] * tiltLo + (dl - tLo[0]) * tiltHi; dr = tLo[1] * tiltLo + (dr - tLo[1]) * tiltHi; }
            detL = dl; detR = dr;
        }
        inline void compBody (double* x, const double* now)
        {
            if (mbN > 0)
            {
                detL = now[0]; detR = now[1];                                        // each band hears itself (no high-pass, no tilt): Listen plays the sound that goes in
                double w[2];
                const double own = mb.maxGr(), extra = std::pow (10.0, -std::max (0.0, extGr - own) / 20.0);   // the pair link: down to the linked reduction
                mb.process (now, w, cmS, std::pow (10.0, mkS / 20.0), extra);                                     // Comp Mix band by band
                grS = mb.maxGr(); grPrev = grS;
                grMean += (mb.meanGr() + std::max (0.0, extGr - own) - grMean) * mkK;
                x[0] = w[0]; x[1] = w[1];
                return;
            }
            const double dryL = x[0], dryR = x[1];
            detector (now);
            const double dl = detL, dr = detR;
            double lvIn;
            if (detRms) { const double pw = std::max (dl * dl, dr * dr); rmsPw += (pw - rmsPw) * k002; lvIn = 10.0 * std::log10 (std::max (1.0e-12, rmsPw)) + 3.01; }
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

        // 1.31.0: one node's band alone, the sidechain, the limiter's light
        std::array<Bq, 2> hearBq; int hear = 0, limHold = 0; double hearW = 0.0, scL = 0.0, scR = 0.0; bool keyOn = false, scHas = false;
        // page 2
        bool detRms = false, listen = false, follower = false, thru = false; int eqOv = -1, cv2Slot = -1, cv3Slot = -1; bool rangeOn[8] = { true, true, true, true, true, true, true, true };
        double tilt = 0.0, tiltLo = 1.0, tiltHi = 1.0, tiltK = 0.9, tLo[2] = { 0.0, 0.0 }, rmsPw = 0.0, detL = 0.0, detR = 0.0, cvAtk = 0.03, cvRel = 0.2, cvQ = 0.8, cv2Depth = 0.5, cv3Depth = 0.5, dynAtk = 0.008, dynRel = 0.12, pairTrim = 1.0, extGr = 0.0;
        double sr = 48000.0, kPow = 0.0002, outS = 1.0, cmS = 1.0, mkS = 0.0, smK = 0.002; bool gSnap = false, cvDirty = true;
        // (audit 2026-12-22) the glides, fades and the dip
        double k002 = 0.002, pkFall = 0.9997, wStep = 0.0026, compW = 1.0, listenW = 0.0, thruW = 0.0, hpW = 0.0, lpW = 0.0, dipG = 1.0, dipDn = 0.005, dipUp = 0.002, carveQ = 0.8;
        int dipState = 0, dipN = 0, dipHold = 64, eqOvWant = -1; bool waiting = false, moving = true, settled = true, trkSeeded = false;
        float sm[kNumParams] {}, raw[kNumParams] {};                                    // cur on its way (the EQ's settings gliding), and the parameters in use before ALL NODES
        double ncKey[kNodes][5] {}, detF[kNodes] {}, detQ[kNodes] {};
        float cur[kNumParams] {}, last[kNumParams] {};
        std::array<float, kNumParams> pv {};
        double eqW = 1.0; bool eqOn = true, roomLive[3] = { false, false, false };
        struct RoomPtr                                                          // stays this engine's own when Lock Randomness copies the clean engine over it
        {
            RoomClient* p = nullptr;
            RoomPtr() = default; RoomPtr (const RoomPtr&) {} RoomPtr& operator= (const RoomPtr&) { return *this; }
            RoomClient* operator->() const { return p; } bool operator!= (std::nullptr_t) const { return p != nullptr; }
        } room;
        bool cached = false, snapped = false, dirty = true, compOn = true, autoOn = true, linkOn = false;
        double thresh = -18.0, ratio = 2.0, knee = 6.0, character = 0.3, compMix = 1.0, makeupDb = 0.0, autoDb = 0.0, carveDepth = 0.5, outG = 1.0;
        MbComp mb; int mbN = 0;
        // Look-ahead: the last few milliseconds of a pair (what goes into the compressor, what its detector hears for Listen, and what came in, for a pair that is Off)
        struct Late
        {
            std::vector<double> b[2]; int w = 0, n = 1;
            void init (int most) { n = most + 1; for (auto& c : b) c.assign ((size_t) n, 0.0); w = 0; }
            void reset() { for (auto& c : b) std::fill (c.begin(), c.end(), 0.0); w = 0; }
            inline void push (double l, double r) { b[0][(size_t) w] = l; b[1][(size_t) w] = r; if (++w >= n) w = 0; }
            inline double get (int c, int d) const { int i = w - 1 - d; if (i < 0) i += n; return b[c][(size_t) i]; }   // d samples ago (0 = the one just pushed)
        };
        Late la, laDet, laIn; int laN = 0, laMax = 0; bool lookDip = false;
        double atkC = 0.99, relC = 0.999, grS = 0.0, grPrev = 0.0, inPk = 0.0, outPk = 0.0;
        double slopeU = 0.5, pkEnv = 0.0, pkRel = 0.996, grMean = 0.0, mkK = 2.0e-5, ceilLin = 0.89; int pkHold = 0, holdN = 624;
        int order = 0, eqMode = 0, carveMode = 0, carveSlot = 0, carveTick = 0; unsigned tick = 0;
        std::array<std::array<Bq, kNodes>, 2> eq;
        std::array<Bq, 2> scHp; std::array<std::array<Bq, kCutSections>, 2> hp, lp; int hpN = 1, lpN = 1;
        int nodeCh[kNodes] {}; double sideIn = 0.0;                                   // 1.31.0: each node's own channel, and the sides of the sound that comes in
        double nodeMean[kNodes] {}, nodeThr[kNodes] {}, nodeHeardS[kNodes] {};   // (and how long it has been heard, s)
           // 1.31.0: Auto threshold
        std::array<std::array<Bq, 8>, 2> carve;
        std::array<std::array<Bq, kBands>, 2> an;
        std::array<std::array<double, kBands>, 2> pw {};
        std::array<Bq, kNodes> det;
        std::array<Bq, kHelpers> hDet; std::array<std::array<Bq, kHelpers>, 2> hq;
        double hPw[kHelpers] {}, hMean[kHelpers] = {}, hGain[kHelpers] {}, hRaw[kHelpers] {}, hF[kHelpers] {}, tlRaw[kHelpers] {}, bPw = 0.0, aMean = -120.0, fixFollow = 1.0;
        bool hAct[kHelpers] {}, helpersLive = false, tlOn = false, fixOn = true, aMeanSeed = true;
        double galePw = 0.0, galeM = 0.0, galeAmt = 0.0, nodeLoud[kNodes] {};
        float wk[kNumParams] {};                                                  // the parameters with the dynamic nodes' frequency, gain and Q folded in
        bool trkAny = false, trkOnK[kNodes] {}; double trkRange = 0.5, trkTau = 0.2; int trkTick = 0;
        double trkLogF[kNodes] {}, trkLogQ[kNodes] {}, trkLvl[kNodes] {}, trkTgtLogF[kNodes] {}, trkTgtLogQ[kNodes] {}, trkTgtLvl[kNodes] {}, trkExc[kNodes] {};
        double detPow[kNodes] {}, nodeEnv[kNodes] {}, nodeOff[kNodes] {}, cutNow[8] {}, cutWant[8] {}, ownDb[8] {}, partnerDb[8] {};
        std::array<sk::Limiter, 1> lim;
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

        Multi() { eng[0].setRoom (room.p.get()); }
        Multi (const Multi& o) : Multi() { *this = o; }
        Multi& operator= (const Multi&) = default;                               // (each engine keeps its own place among the Chisels: RoomRef, RoomPtr)
        // Make room: this Chisel's place among the others. The plugin feeds it from the message thread; it lives as long as anyone holds it
        const std::shared_ptr<RoomClient>& roomClient() const { return room.p; }
        // 1.31.0: the window's UNDO and REDO are kept here, so closing the window keeps them (only the window touches them; not saved with the session)
        struct History { std::vector<std::vector<float>> states; int at = -1; };
        History& history() const { return *past.p; }

        void prepare (double sampleRate) { for (auto& e : eng) e.prepare (sampleRate); eng[0].setFollower (false); for (int i = 1; i < kPairs; ++i) eng[(size_t) i].setFollower (true); reset(); }
        void reset() { for (auto& e : eng) e.reset(); tick = 0; tlTick = 0; for (auto& v : lvl) v = 0.0; }
        // 1.31.0: the kit gives the plugin a "Sidechain" input bus; every pair hears the same one
        void sidechain (const double* sc, int numSc)
        {
            const double l = numSc > 0 ? sc[0] : 0.0, r = numSc > 1 ? sc[1] : l;
            for (auto& e : eng) e.setSidechain (l, r, numSc > 0);
        }
        void regenerate (unsigned int) {}
        void setOutput (sk::OutMode, double) {}
        void command (int) {}
        void setTransport (double bpm, double ppq, bool playing) { tBpm = bpm > 1.0 ? bpm : 120.0; tPpq = ppq; tPlaying = playing; }
        int getLatencySamples() const { return eng[0].getLatencySamples(); }
        int maxLatencySamples() const { return eng[0].maxLatencySamples(); }       // (what the kit makes room for: Look-ahead may be switched on later)

        void setParams (const float* v)
        {
            const bool loaded = tlStaged.load (std::memory_order_acquire);
            if (loaded) { tlTab = stTab; tlValid = stValid; tlStaged.store (false, std::memory_order_release); }   // a loaded Timeline (same sizes: no allocation)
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
            if (rec && ! tlRec && ! loaded) {      // (a session saved with REC on: its recording is not wiped by opening it)
                std::fill (tlValid.begin(), tlValid.end(), (uint8_t) 0); tlSeen = false; }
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
            if (tlStaged.load (std::memory_order_acquire)) return false;            // an earlier one is still waiting: the kit tries again shortly
            auto& tlTab = stTab; auto& tlValid = stValid;
            std::fill (tlValid.begin(), tlValid.end(), (uint8_t) 0);
            auto nib = [] (char c) { return c >= '0' && c <= '9' ? c - '0' : (c >= 'a' && c <= 'f' ? c - 'a' + 10 : 0); };
            if (! v1 && t.compare (0, 4, "RKT2") != 0) { tlStaged.store (true, std::memory_order_release); return true; }      // a state without a Timeline: an empty one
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
            for (int p = 1; p < (slotsUsed >= 8 ? 5 : slotsUsed >= 6 ? 4 : 1); ++p) v.limiting = v.limiting || eng[(size_t) p].limiting();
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
                const bool inRange = tPlaying && tPpq >= 0.0 && tPpq * 16.0 < (double) kCells;
                const int cell = inRange ? (int) (tPpq * 16.0) : 0;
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
            if ((tick++ & 63) == 0) for (int p = 1; p < pairs; ++p) eng[(size_t) p].copyCarve (eng[0]);
            for (int k = 0; k < 8; ++k) out[k] = k < n ? o[k] : 0.0;
            if (n == 1) out[1] = o[0];                                              // a mono track: both sides (the kit plays 1 on the right of a stereo output, and averages the two for an LFE track)
        }
        void process (double inL, double inR, double* out) { const double i2[2] = { inL, inR }; processMulti (i2, 2, out); }

    private:
        struct RoomRef { std::shared_ptr<RoomClient> p = std::make_shared<RoomClient>(); RoomRef() = default; RoomRef (const RoomRef&) {} RoomRef& operator= (const RoomRef&) { return *this; } } room;
        struct PastRef { std::shared_ptr<History> p = std::make_shared<History>(); PastRef() = default; PastRef (const PastRef&) {} PastRef& operator= (const PastRef&) { return *this; } } past;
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
