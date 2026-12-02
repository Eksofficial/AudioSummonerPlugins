#pragma once

// Canopy engine (plain C++, no JUCE): a live stereo / quad to 5.1 / 7.1 upmixer.
//
// The input is split into four bands (by subtraction, so they add back exactly). In each band the
// engine measures, over a few tens of milliseconds, how alike left and right are (correlation) and
// how balanced (level). From that:
//   centre-ness   = correlation^2 x balance^2   what both speakers share: voices, a centred lead
//   ambience-ness = (1 - correlation) x balance^2   what is wide and not in one place: room, pads, reverb
// A hard-panned instrument is neither (one side is loud, the other quiet), so it stays in the front.
// The centre part goes to C (and is taken out of L and R, power-kept so the stereo fold-down is the
// same as the input); the ambient part is sent behind you, delayed, decorrelated, filtered and
// darker the farther back it goes, with a Room (an 8-line feedback reverb) built for the surrounds.
// A transient detector ducks the send on attacks (Punch), so hits and steps stay in the front.
// A quad source keeps its own rears. The LFE is the low end of the front pair.
//
// processMulti: in = 8 slots (L R C LFE Ls Rs Lsr Rsr), numIn = 1, 2, 6 or 8; out = the same 8.
// With two or fewer inputs it passes the sound through (nothing to upmix into).
// Zero latency.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "CanopyParams.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace cny
{
    class Dsp
    {
    public:
        enum Command { cmdNone = 0 };
        static constexpr int NB = 4;

        struct View
        {
            float ch[8] = {};             // smoothed peaks of the eight output slots, 0..1
            float inLevel = 0.0f, outLevel = 0.0f;
            float centre = 0.0f;          // how much of the input is being taken to the centre now, 0..1
            float ambient = 0.0f;         // how much is being sent behind, 0..1
            float punch = 0.0f;           // the transient duck, 0..1
            int source = 0;               // what it is treating the input as: 0 stereo, 1 quad, 2 mono
            bool surroundBus = false;     // is the track 5.1 or 7.1 (otherwise there is nothing to upmix into)
            bool rears = false;           // 7.1
            float inL = 0.0f, inR = 0.0f; // input peaks of the left and right channel, 0..1 (the window's IN meter)
            float bandIn[4] = {};         // level of the input in each of the four bands (180, 900, 4500 Hz), 0..1: the window's band display
            float bandC[4] = {};          // how centre-like each band is now, 0..1
            float bandA[4] = {};          // how ambient each band is now, 0..1
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            const double f[3] = { 180.0, 900.0, 4500.0 };
            for (int k = 0; k < 3; ++k)
                for (int c = 0; c < 2; ++c) split[k][c].lowpass (sr, f[k], 0.7071);
            const double tau[NB] = { 0.12, 0.08, 0.05, 0.04 };
            for (int b = 0; b < NB; ++b) statC[b] = std::exp (-1.0 / (tau[b] * sr));
            gainC = std::exp (-1.0 / (0.010 * sr));

            envFast.set (sr, 0.001, 0.015);
            envSlow.set (sr, 0.030, 0.120);
            trAtk = std::exp (-1.0 / (0.0006 * sr));
            trRel = std::exp (-1.0 / (0.060 * sr));
            smC = std::exp (-1.0 / (0.020 * sr));
            peakDecay = std::exp (-1.0 / (0.25 * sr));
            srcC = std::exp (-1.0 / (0.5 * sr));

            const int dmax = (int) (0.12 * sr);
            for (auto& r : dl) r.init (dmax);
            const double apMs[4][3] = { { 3.3, 5.7, 8.9 }, { 3.9, 6.3, 9.7 }, { 4.7, 7.3, 11.3 }, { 5.3, 8.1, 12.7 } };
            for (int c = 0; c < 4; ++c)
                for (int k = 0; k < 3; ++k) ap[c][k].init ((int) (apMs[c][k] * 0.001 * sr));
            fdn.prepare (sr, 2.5, 987654u);
            reset();
            cached = false;
        }

        void reset()
        {
            for (auto& a : split) for (auto& b : a) b.reset();
            for (auto& b : hpSur) b.reset();
            for (auto& b : lpSur) b.reset();
            for (auto& b : lfeLp) b.reset();
            cHp.reset();
            for (auto& r : dl) r.clear();
            for (auto& c : ap) for (auto& a : c) a.clear();
            fdn.reset();
            std::memset (eL, 0, sizeof eL); std::memset (eR, 0, sizeof eR); std::memset (eLR, 0, sizeof eLR);
            for (int b = 0; b < NB; ++b) { gC[b] = gA[b] = 0.0; tgC[b] = tgA[b] = 0.0; }
            envFast.v = envSlow.v = 0.0; tr = 0.0; trSm = 0.0;
            rearRatio = 0.0; quadNow = false; ctl = 0; t = 0.0;
            for (auto& p : peaks) p = 0.0;
            inPk = inPkL = inPkR = outPk = 0.0; centreV = ambientV = punchV = 0.0;
            snapped = false;
        }

        void regenerate (unsigned int seed)
        {
            const unsigned int s = seed ? seed : 1u;
            for (int k = 0; k < 4; ++k) phase[k] = (double) ((s * (2654435761u + 40503u * (unsigned) k)) >> 8) / 16777216.0;
        }
        void setOutput (sk::OutMode, double) {}
        void command (int) {}
        void setTransport (double, double, bool) {}
        int getLatencySamples() const { return 0; }
        int maxLatencySamples() const { return 0; }

        // which of the eight kit slots the host has (L R C LFE Ls Rs Lsr Rsr = bits 0 to 7)
        void setLayoutMask (int m) { mask = m & 0xFF; }

        void setParams (const float* v)
        {
            if (cached && std::memcmp (v, last, sizeof last) == 0) return;
            std::memcpy (last, v, sizeof last);
            cached = true;

            centreT = v[pCentre] * 0.01;
            frontT = v[pFront] * 0.01;
            surroundT = v[pSurround] * 0.01;
            depth = v[pDepth] * 0.01;
            roomT = v[pRoom] * 0.01;
            punchAmt = v[pPunch] * 0.01;
            bassT = v[pBass] * 0.01 * 1.4;
            outT = std::pow (10.0, v[pLevel] / 20.0);
            source = (int) (v[pSource] + 0.5f);
            decorr = v[pDecorr] * 0.01;
            movement = v[pMovement] * 0.01;
            takeT = v[pFrontTake] * 0.01;
            const double rd = v[pRearDark] * 0.01;

            for (int i = 0; i < 2; ++i) lfeLp[i].lowpass (sr, v[pCross], 0.7071);
            for (int c = 0; c < 4; ++c)
            {
                hpSur[c].highpass (sr, v[pSurHp], 0.7071);
                const double lp = c < 2 ? 10500.0 - 3500.0 * depth : 9500.0 - 5500.0 * rd - 1500.0 * depth;
                lpSur[c].lowpass (sr, lp, 0.7071);
            }
            cHp.highpass (sr, 90.0, 0.7071);

            tSide = (0.006 + 0.018 * depth) * sr;
            tRear = (0.014 + 0.036 * depth) * sr;
            const double fdnSize = 0.4 + 1.6 * v[pRoomSize] * 0.01;
            fdn.set (fdnSize, v[pRoomDecay], 6500.0 - 2500.0 * depth, 1.0);
            // the FDN's output level against white noise in, fitted to measurements (rt60 0.5 to 3 s, size 0.6 to 2):
            // about -16 dB at 1.4 s and size 1.2, +1.05 dB per dB of rt60, -4.1 dB per e-fold of size. Normalised so Room 100 %
            // is the drive level minus 3 dB whatever the size and decay.
            const double fdnDb = -16.0 + 1.05 * 10.0 * std::log10 (v[pRoomDecay] / 1.4) - 4.1 * std::log (fdnSize / 1.2);
            fdnNorm = std::pow (10.0, (-fdnDb - 3.0) / 20.0);
            fdn.setDiffusion (0.6);
            if (! snapped)
            {
                kC = centreT; sgS = surroundT; fG = frontT; bG = bassT; oG = outT; rmG = roomT; tkG = takeT;
                snapped = true;
            }
        }

        void fillView (View& v) const
        {
            for (int i = 0; i < 8; ++i) v.ch[i] = (float) std::min (1.0, peaks[(size_t) i]);
            v.inLevel = (float) std::min (1.0, inPk);
            v.inL = (float) std::min (1.0, inPkL);
            v.inR = (float) std::min (1.0, inPkR);
            v.outLevel = (float) std::min (1.0, outPk);
            v.centre = (float) centreV;
            v.ambient = (float) ambientV;
            v.punch = (float) punchV;
            v.source = srcMode;
            v.surroundBus = surroundBus;
            v.rears = has71();
            for (int b = 0; b < NB; ++b)
            {
                v.bandIn[b] = (float) std::min (1.0, std::sqrt (0.5 * (eL[b] + eR[b])) * 3.0);
                v.bandC[b] = (float) std::min (1.0, gC[b]);
                v.bandA[b] = (float) std::min (1.0, gA[b]);
            }
        }

        void processMulti (const double* in, int numIn, double* out)
        {
            for (int i = 0; i < 8; ++i) out[i] = 0.0;
            surroundBus = numIn >= 6;
            smooth();
            if (! surroundBus)
            {
                // a mono or stereo bus: nothing to upmix into, the sound goes through
                out[0] = in[0] * outG();
                out[1] = (numIn >= 2 ? in[1] : in[0]) * outG();
                trackLevels (in[0], out, 2);
                return;
            }

            // ---- what is on the track
            const bool quadSlots = hasC() && hasLfe();          // a quad file on a 5.1 / 7.1 track: its rears sit in slots 2 and 3
            const double r0 = quadSlots ? in[2] : in[4], r1 = quadSlots ? in[3] : in[5];
            const double frontE = in[0] * in[0] + in[1] * in[1] + 1.0e-12, rearE = r0 * r0 + r1 * r1;
            rearRatio = srcC * rearRatio + (1.0 - srcC) * (rearE / frontE);
            if (source == sQuad) quadNow = true;
            else if (source == sStereo || source == sMono) quadNow = false;
            else
            {
                if (! quadNow && rearRatio > 0.003) quadNow = true;
                else if (quadNow && rearRatio < 0.0005) quadNow = false;
            }
            const bool mono = source == sMono;
            srcMode = mono ? 2 : (quadNow ? 1 : 0);

            const double inL = in[0], inR = mono ? in[0] : in[1];
            inPk = std::max (std::abs (inL), std::abs (inR)) > inPk ? std::max (std::abs (inL), std::abs (inR)) : inPk * peakDecay;
            inPkL = std::abs (inL) > inPkL ? std::abs (inL) : inPkL * peakDecay;
            inPkR = std::abs (inR) > inPkR ? std::abs (inR) : inPkR * peakDecay;

            // ---- transients: a fast follower over a slow one, shared by the whole send
            const double lvl = 0.5 * (std::abs (inL) + std::abs (inR));
            const double ef = envFast.process (lvl), es = envSlow.process (lvl);
            const double ratio = ef / (es + 1.0e-6);
            const double trT = ef > 1.0e-4 ? std::min (1.0, std::max (0.0, (ratio - 1.4) / 1.2)) : 0.0;
            tr = trT > tr ? trAtk * tr + (1.0 - trAtk) * trT : trRel * tr + (1.0 - trRel) * trT;
            const double gate = 1.0 - punchAmt * tr;

            // ---- four bands each side, then the statistics every few samples
            double bl[NB], br[NB];
            {
                double rl = inL, rr = inR;
                for (int k = 0; k < 3; ++k)
                {
                    const double lo = split[k][0].process (rl), ro = split[k][1].process (rr);
                    bl[k] = lo; br[k] = ro; rl -= lo; rr -= ro;
                }
                bl[3] = rl; br[3] = rr;
            }
            for (int b = 0; b < NB; ++b)
            {
                eL[b] = statC[b] * eL[b] + (1.0 - statC[b]) * bl[b] * bl[b];
                eR[b] = statC[b] * eR[b] + (1.0 - statC[b]) * br[b] * br[b];
                eLR[b] = statC[b] * eLR[b] + (1.0 - statC[b]) * bl[b] * br[b];
            }
            if (ctl == 0)
            {
                for (int b = 0; b < NB; ++b)
                {
                    const double tot = eL[b] + eR[b];
                    if (tot < 1.0e-10) { tgC[b] = tgA[b] = 0.0; continue; }
                    const double gm = std::sqrt (eL[b] * eR[b]);
                    const double c = eLR[b] / (gm + 1.0e-12);
                    const double bal = 2.0 * gm / (tot + 1.0e-12);
                    const double cp = std::max (0.0, c);
                    tgC[b] = cp * cp * bal * bal * (b == 0 ? 0.25 : 1.0);
                    tgA[b] = std::min (1.0, std::max (0.0, (1.0 - cp) * bal * bal));
                }
            }
            ctl = (ctl + 1) & 15;

            // ---- split each band into centre, front and ambience
            const double quadAmb = quadNow ? 0.5 : 1.0;
            const double move = std::min (0.8, 0.55 * sgS);
            double cSum = 0.0, fL = 0.0, fR = 0.0, sL = 0.0, sR = 0.0, gcAvg = 0.0, gaAvg = 0.0;
            for (int b = 0; b < NB; ++b)
            {
                gC[b] = gainC * gC[b] + (1.0 - gainC) * tgC[b];
                gA[b] = gainC * gA[b] + (1.0 - gainC) * tgA[b];
                const double m = 0.5 * (bl[b] + br[b]);
                const double cm = kC * gC[b] * m;
                cSum += 1.41421356 * cm;
                // Take From Front: how much of the centre and of the ambience is also taken out of the front pair (0 = none: the
                // front is the input, and the centre and surrounds are only added)
                const double lr = bl[b] - tkG * cm, rr = br[b] - tkG * cm;
                const double aL = gA[b] * lr, aR = gA[b] * rr;
                fL += lr - tkG * move * gate * aL;
                fR += rr - tkG * move * gate * aR;
                sL += sgS * gate * quadAmb * aL;
                sR += sgS * gate * quadAmb * aR;
                gcAvg += gC[b] * 0.25; gaAvg += gA[b] * 0.25;
            }

            // ---- the room: the ambience plus a little of the direct sound
            double o[8], l0, r0o;
            fdn.processMulti (rmG * fdnNorm * (0.5 * (sL + sR) + 0.28 * 0.5 * (inL + inR)), o, l0, r0o);
            (void) l0; (void) r0o;

            // ---- surround channels: delay, decorrelate, filter
            const double mvt = 0.30 * movement;
            t += 1.0 / sr;
            const double lfoSL = 1.0 + mvt * std::sin (6.2831853 * (0.043 * t + phase[0]));
            const double lfoSR = 1.0 + mvt * std::sin (6.2831853 * (0.057 * t + phase[1]));
            const double lfoRL = 1.0 + mvt * std::sin (6.2831853 * (0.071 * t + phase[2]));
            const double lfoRR = 1.0 + mvt * std::sin (6.2831853 * (0.037 * t + phase[3]));

            dl[0].push (sL); dl[1].push (sR);
            dl[2].push (0.7 * sL + 0.3 * sR); dl[3].push (0.7 * sR + 0.3 * sL);
            double sc[4];
            sc[0] = dl[0].read (tSide); sc[1] = dl[1].read (tSide);
            sc[2] = dl[2].read (tRear); sc[3] = dl[3].read (tRear);
            // the room's eight lines, two to a surround speaker
            sc[0] += 0.5 * (o[0] + o[5]); sc[1] += 0.5 * (o[1] + o[4]);
            sc[2] += 0.5 * (o[2] + o[7]); sc[3] += 0.5 * (o[3] + o[6]);
            for (int c = 0; c < 4; ++c)
            {
                // an all-pass chain makes a copy that is not the same wave; Decorrelation blends it in
                double x = sc[c];
                double y = x;
                for (int k = 0; k < 3; ++k) y = ap[c][k].process (y, 0.55);
                x += decorr * (y - x);
                x = lpSur[c].process (hpSur[c].process (x));
                sc[c] = x;
            }
            sc[0] *= lfoSL; sc[1] *= lfoSR; sc[2] *= lfoRL; sc[3] *= lfoRR;

            // ---- the quad source's own rears
            double qL = 0.0, qR = 0.0;
            if (quadNow) { qL = r0; qR = r1; }

            // ---- the low end for the LFE
            const double lowIn = 0.5 * (inL + inR);
            const double lfe = bG * lfeLp[1].process (lfeLp[0].process (lowIn));

            // ---- place them
            const double c = cHp.process (cSum);
            const double sideL = sc[0] + (has71() ? 0.9 * qL : qL);
            const double sideR = sc[1] + (has71() ? 0.9 * qR : qR);
            const double rearL = sc[2] + 0.55 * qL;
            const double rearR = sc[3] + 0.55 * qR;
            const double og = oG;
            if (tkG < 1.0e-6) { fL = inL; fR = inR; }   // Take From Front 0: the front pair is the input exactly (the bands add back to it only to rounding)
            out[0] = fL * fG * og;
            out[1] = fR * fG * og;
            out[2] = c * og;
            out[3] = lfe * og;
            if (has71())
            {
                out[4] = sideL * og; out[5] = sideR * og;
                out[6] = rearL * og; out[7] = rearR * og;
            }
            else
            {
                // 5.1: the rears fold into the surrounds
                out[4] = (sideL + 0.7 * rearL) * og;
                out[5] = (sideR + 0.7 * rearR) * og;
            }
            centreV += (gcAvg * kC - centreV) * 0.0005;
            ambientV += (gaAvg - ambientV) * 0.0005;
            punchV += (tr - punchV) * 0.002;
            trackLevels (std::max (std::abs (inL), std::abs (inR)), out, 8);
        }

    private:
        bool hasC() const { return (mask & 4) != 0; }
        bool hasLfe() const { return (mask & 8) != 0; }
        bool has71() const { return (mask & 0xC0) == 0xC0; }
        double outG() const { return oG; }

        void smooth()
        {
            kC += (centreT - kC) * (1.0 - smC);
            sgS += (surroundT - sgS) * (1.0 - smC);
            fG += (frontT - fG) * (1.0 - smC);
            bG += (bassT - bG) * (1.0 - smC);
            oG += (outT - oG) * (1.0 - smC);
            rmG += (roomT - rmG) * (1.0 - smC);
            tkG += (takeT - tkG) * (1.0 - smC);
        }

        void trackLevels (double inPeak, const double* out, int n)
        {
            (void) inPeak;
            double pk = 0.0;
            for (int i = 0; i < 8; ++i)
            {
                const double a = i < n ? std::abs (out[i]) : 0.0;
                peaks[(size_t) i] = a > peaks[(size_t) i] ? a : peaks[(size_t) i] * peakDecay;
                pk = std::max (pk, a);
            }
            outPk = pk > outPk ? pk : outPk * peakDecay;
        }

        double sr = 48000.0;
        int mask = 0xFF, source = 0, srcMode = 0, ctl = 0;
        bool surroundBus = true, quadNow = false, cached = false, snapped = false;
        float last[kNumParams] = {};

        // targets and smoothed values
        double centreT = 0.65, frontT = 1.0, surroundT = 1.0, depth = 0.5, roomT = 0.35, punchAmt = 0.5, bassT = 0.7, outT = 1.0;
        double decorr = 0.6, movement = 0.25;
        double fdnNorm = 1.0;
        double takeT = 0.0, tkG = 0.0;
        double kC = 0.65, sgS = 1.0, fG = 1.0, bG = 0.7, oG = 1.0, rmG = 0.35;
        double smC = 0.99, gainC = 0.99, peakDecay = 0.9999, srcC = 0.9999, trAtk = 0.9, trRel = 0.99;
        double tSide = 480.0, tRear = 1200.0;
        double phase[4] = { 0.1, 0.35, 0.6, 0.85 };
        double t = 0.0;

        // analysis
        std::array<std::array<sk::Biquad, 2>, 3> split;
        double statC[NB] = {}, eL[NB] = {}, eR[NB] = {}, eLR[NB] = {};
        double gC[NB] = {}, gA[NB] = {}, tgC[NB] = {}, tgA[NB] = {};
        sk::Env envFast, envSlow;
        double tr = 0.0, trSm = 0.0, rearRatio = 0.0;

        // synthesis
        std::array<sk::Ring, 4> dl;
        std::array<std::array<sk::Allpass, 3>, 4> ap;
        std::array<sk::Biquad, 4> hpSur, lpSur;
        std::array<sk::Biquad, 2> lfeLp;
        sk::Biquad cHp;
        sk::Fdn8 fdn;

        // meters
        std::array<double, 8> peaks {};
        double inPk = 0.0, inPkL = 0.0, inPkR = 0.0, outPk = 0.0, centreV = 0.0, ambientV = 0.0, punchV = 0.0;
    };
}
