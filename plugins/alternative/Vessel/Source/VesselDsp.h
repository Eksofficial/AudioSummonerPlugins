#pragma once

// Vessel DSP: an EQ, a compressor and a transient shaper that share one tank
// of liquid (plain C++; the latency is the bass-safe limiter's 8 ms look-ahead, reported to the host).
//
//   Tone      B log-spaced band-pass analysers (32 or 64) find the bands that are
//             "hot" (against the whole spectrum at Focus 0, against their
//             neighbours at Focus 100). They pour into / drain a 96-cell tank (a
//             1D wave field at a fixed 60 Hz step, walls with leak and rim, hand
//             pour / scoop / stir). The water height, times Range, is the gain of
//             B peaking filters in series.
//   Dynamics  the tone-shaped signal is split into three zones (Linkwitz-Riley 4,
//             phase-coherent when summed). Each zone, linked across the channels,
//             has two layers of water: a fast one (the surface) and a slow one
//             (the pool). From them: Squash (compression, soft knee), Splash and
//             Pool (a transient shaper on the difference between the layers, so
//             it does not depend on level), Hush (a gentle downward expander) and
//             a ceiling spill. Loudness and the zone pushes drive the zone into
//             all of that. The Liquid sets how fast the gain falls and recovers
//             and whether it overshoots (a second-order spring).
//   Finish    Heat (three 2x clippers: Ember, Brand, Chalice; level-matched), Sizzle
//             (the highs saturated and added back), a soft ceiling, Mix, Output.
//   Storm     one macro that pushes everything and lets the sound's changes whip
//             up waves on the surface.
// With every dynamics control at zero the zones are skipped entirely. No
// allocation in process().

#include "SkDsp.h"
#include "SkSpatial.h"
#include "VesselOversample.h"
#include "VesselParams.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace vsl
{
    class Dsp
    {
    public:
        static constexpr bool kMonoAsStereo = true;    // a mono track comes in as a pair (SkProcessor.h): the right side was silent
        static constexpr int kN = 96, kMaxB = 64, kMaxW = 8, kSub = 32, kCtl = 16;
#ifndef VSL_HEAT_OS
        static constexpr int kHeatOS = 4;          // Heat's shapers run at 4x the sample rate (VesselOversample.h)
#else
        static constexpr int kHeatOS = VSL_HEAT_OS;   // (tests: 2 or 4)
#endif

        struct View
        {
            float h[kN] = {}, cv[kN] = {}, curveDb[kN] = {}, rel[kMaxB] = {};
            float zoneGain[3] = {}, zoneLevel[3] = { -90, -90, -90 };
            int bands = 32, nWalls = 0, walls[kMaxW] = {};
            float hotHz = 0.0f, hotDb = 0.0f, level = 0.0f, rim = 0.9f, storm = 0.0f, dynMix = 0.0f;
            float peakL = 0.0f, peakR = 0.0f, limGr = 0.0f;   // the output meter: peak after the limiter (linear, falls 20 dB a second) and the limiter's gain reduction (dB)
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate; dt = 1.0 / sr; mK = 1.0 / (0.4 * sr); mG = 1.0 / (0.3 * sr);
            tickLen = std::max (1, (int) std::lround (sr / 60.0));
            prepareBands (32);
            limiter.prepareBassSafe (sr);
            lastC1 = lastC2 = -1.0; liquidIdx = -1;
            for (int c = 0; c < 2; ++c) { szHp1[c].highpass (sr, 4000.0); szHp2[c].highpass (sr, 6000.0); }
            meterFall = std::pow (10.0, -1.0 / sr); szFall = std::pow (0.9995, 48000.0 / sr); fadeK = 1.0 - std::exp (-1.0 / (sr * 0.005));   // (2.3.0: Sizzle's follower falls in the same time at every rate)                      // the output meter's peak falls 20 dB a second
            gaG = 1.0 - std::exp (-1.0 / (sr * 0.001)); grG = 1.0 - std::exp (-1.0 / (sr * 0.030));      // the denoiser: its envelope
            opK = 1.0 - std::exp (-1.0 / (sr * 0.0015)); clK = 1.0 - std::exp (-1.0 / (sr * 0.050));      // and its gate: opens in 1.5 ms, closes in 50 ms
            dynK = 1.0 - std::exp (-1.0 / (sr * 0.0104));               // dynMix: 500 samples at 48 kHz, the same time at every rate
            lvlFall = std::exp (-1.0 / (sr * 0.0521));                  // the window's level meter: 2500 samples at 48 kHz
            smC = 1.0 - std::exp (-1.0 / (sr * 0.010));                 // Output, Mix, Hear Change, Ceiling: 10 ms
            gC = 1.0 - std::exp (-32.0 / (sr * 0.050));                 // the zone crossovers (every 32 samples): 50 ms
            fadeStep = 1.0 / (sr * 0.005); fadeUp = 1.0 / (sr * 0.008);  // a change of Bands: out over 5 ms, 3 ms of silence, back over 8 ms
            holdLen = (int) std::lround (sr * 0.003);
            haveParams = false; pendingB = 32;
            reset();
        }

        // the band analysers and the EQ chain only (a change of Bands): the tank, the zones and the limiter keep going
        void resetBank()
        {
            for (int b = 0; b < kMaxB; ++b)
            {
                an[b].reset(); anR[b].reset(); eqL[b].reset(); eqR[b].reset();
                pw[b] = 0.0; gDb[b] = gTgt[b] = lastDb[b] = 0.0; hotB[b] = 0.0; relB[b] = 0.0; dbPrev[b] = -120.0;
                eqL[b].peakingMatched (sr, fc[b], q, 0.0); copyCoefs (eqR[b], eqL[b]);
            }
        }

        void reset()
        {
            resetBank(); eMi = eMo = 0.0; mGdb = 0.0;
            toneFade = 1.0; pendingB = B; holdCnt = 0;
            pkL = pkR = 0.0;
            osL.reset(); osR.reset(); osLive = false; for (auto& o : osSz) o.reset(); for (auto& o : osClip) o.reset(); szLive = clipLive = false;
            for (int i = 0; i < kN; ++i) { h[i] = 0.5; u[i] = 0.0; cvv[i] = 0.0; hotCell[i] = 0.0; fluxCell[i] = 0.0; }
            clearDyn();
            splitL.reset(); splitR.reset();
            for (int i = 0; i < 4; ++i) { shL[i].reset(); shR[i].reset(); }   // (the last sound was left in them: a burst after a re-prepare)
            for (double& p : pushNow) p = -1.0;
            tickCnt = tickLen; subCnt = kSub; ctlCnt = kCtl;
            hotHz = 0.0; hotDb = 0.0; outLvl = 0.0; dynMix = 0.0; xpL = xpR = 0.0;
            limiter.reset();
            for (int c = 0; c < 2; ++c) { szHp1[c].reset(); szHp2[c].reset(); szEnv[c] = 0.0; }
        }

        int getLatencySamples() const { return limiter.latency(); }
        int maxLatencySamples() const { return limiter.latency(); }
        void setOutput (sk::OutMode, double) {}
        void regenerate (unsigned int) {}
        void command (int) {}
        void setTransport (double, double, bool) {}

        void setParams (const float* v)
        {
            for (int i = 0; i < kNumParams; ++i) prm[i] = v[i];
            const int nb = prm[pBands] > 0.5f ? 64 : 32;
            if (! haveParams) { if (nb != B) { prepareBands (nb); reset(); } pendingB = nb; }   // nothing sounds yet
            else pendingB = nb;                                                                  // later: process() fades the tone out, swaps the bank, fades in

            // 2.4.0: with Materials on, liquidIdx 100 + n picks a material (the liquid stays chosen underneath, untouched)
            const int li = prm[pMaterials] > 0.5f ? 100 + std::max (0, std::min (kNumMaterials - 1, (int) std::lround (prm[pMaterial])))
                                                   : std::max (0, std::min (kNumLiquids - 1, (int) std::lround (prm[pLiquid])));
            if (li != liquidIdx) { liquidIdx = li; setLiquid(); }
            const Liquid& lq = cur();

            // Storm pushes everything toward its limit
            const double S = prm[pStorm] * 0.01; storm = S;
            // Remove / Add (1.5): -1 removes (tame, hush, a little squash), +1 adds (emphasize, lift, loudness, air); 0 changes nothing
            const double K = prm[pTake] * 0.01, kr = K < 0.0 ? -K : 0.0, ka = K > 0.0 ? K : 0.0;
            {   // Storm (1.6): it pushes, it does not only drain. More Storm strengthens a positive Amount and eases a negative one (the rest is the pour below)
                const double base = (prm[pAmount] + 85.0 * K) * 0.01;
                amount = clampd (base, -1.0, 1.0);
                amount = (amount < 0.0 ? -1.0 : 1.0) * std::pow (std::abs (amount), 0.7);   // 2.1.0: a steeper start, so -40 % moves a hump by several dB, not one
            }
            focus = prm[pFocus] * 0.01; thr = prm[pThreshold];
            range = prm[pRange];
            const double sp = prm[pSpeed] * 0.01; speed = sp + (1.0 - sp) * 0.5 * S;
            dampScale = lq.dampMul * (1.0 - 0.6 * S); c2Scale = lq.c2Mul; speedScale = lq.speedMul;
            lift = prm[pLift] > 0.5f || ka > 0.3; rim = prm[pWallHeight] * 0.01; leak = prm[pWallLeak] * 0.01;

            const double ld = clampd (prm[pLoudness] * 0.01 + 0.45 * ka, 0.0, 1.0), sq = clampd (prm[pSquash] * 0.01 + 0.2 * kr, 0.0, 1.0), ht = prm[pHeat] * 0.01,
                         sz = clampd (prm[pSizzle] * 0.01 + 0.25 * ka, 0.0, 1.0);
            loud = ld + (1.0 - ld) * 0.5 * S;
            squash = sq + (1.0 - sq) * 0.6 * S;
            heat = ht + (1.0 - ht) * 0.7 * S;
            sizzle = sz + (1.0 - sz) * 0.4 * S;
            style = std::max (0, std::min (2, (int) std::lround (prm[pHeatStyle])));
            heatT = 1.0 / (1.0 + 3.0 * heat);
            makeup = 1.0 + kMakeup[style] * heat;
            splash = prm[pSplash] * 0.01; pool = prm[pPool] * 0.01; hush = clampd (prm[pHush] * 0.01 + 0.6 * kr, 0.0, 1.0);
            thrDyn = prm[pDynThresh];
            for (int z = 0; z < 3; ++z) { zSplash[z] = clampd (splash + prm[pZSplash + z] * 0.01, -2.0, 2.0); zPool[z] = clampd (pool + prm[pZPool + z] * 0.01, -2.0, 2.0); }
            ratio = 1.0 + squash * 9.0;
            for (int z = 0; z < 3; ++z)
                pushDb[z] = std::min (22.0, loud * 18.0 + prm[pLow + z]);   // the push is capped at +22 dB (about +25 with Heat's makeup)
            bool anyZone = false; for (int z = 0; z < 3; ++z) if (prm[pZSplash + z] != 0.0f || prm[pZPool + z] != 0.0f) anyZone = true;
            const bool anyTrim = prm[pLow] != 0.0f || prm[pMid] != 0.0f || prm[pHigh] != 0.0f;
            dynTarget = (loud > 0.0 || squash > 0.0 || splash != 0.0 || pool != 0.0 || anyZone || hush > 0.0 || heat > 0.0 || sizzle > 0.0 || anyTrim) ? 1.0 : 0.0;

            mixT = prm[pMix] * 0.01; listen = prm[pListen] > 0.5f;
            for (int i = 0; i < 4; ++i) shT[i] = prm[pShapeLow + i];
            outGain = std::pow (10.0, prm[pOutput] / 20.0); matchT = prm[pMatch] > 0.5f ? 1.0 : 0.0;
            ceilLin = std::pow (10.0, prm[pCeiling] / 20.0);
            ceilDb = prm[pCeiling];
            pushT = std::pow (10.0, prm[pPush] / 20.0); clipT = prm[pClip] * 0.01;

            const double c1 = prm[pCross1], c2 = std::max ((double) prm[pCross2], c1 * 1.5);
            tgtC1 = c1; tgtC2 = c2;
            if (! haveParams) { c1s = c1; c2s = c2; lastC1 = c1; lastC2 = c2; buildSplit (c1, c2); }   // later changes glide (see glide())
            cross1 = c1; cross2 = c2;

            nWalls = 0; wallAt.fill (0);
            auto addWall = [&] (double f)
            {
                if (f < 30.0) return;
                const int b = std::max (1, std::min (kN - 1, (int) std::lround (std::log (f / 20.0) / std::log (1000.0) * kN)));
                if (! wallAt[(size_t) b] && nWalls < kMaxW) { wallAt[(size_t) b] = 1; walls[nWalls++] = b; }
            };
            if (prm[pWalls] > 0.5f) { addWall (c1); addWall (c2); }
            addWall (prm[pWall3]);

            if (! haveParams)   // the first call: start from the values themselves, nothing to glide from
            {
                outS = outGain; mixS = mixT; lisS = listen ? 1.0 : 0.0; ceilS = ceilLin; clipS = clipT; pushS = pushT; clipOn = clipT > 0.0 ? 1.0 : 0.0;
                haveParams = true;
            }
        }

        // UI events: pour / scoop / stir by hand. a = position 0..1 across the spectrum,
        // b = stir drag in cells, c = strength (0 means 1).
        void event (int type, float a, float b, float c)
        {
            if (type == evFlatten) { for (int i = 0; i < kN; ++i) { h[i] = 0.5; u[i] = 0.0; } return; }
            const double x = clampd ((double) a, 0.0, 1.0) * kN, s = c > 0.0f ? c : 1.0f;
            for (int i = 0; i < kN; ++i)
            {
                const double d = (i - x) / 4.0, g = std::exp (-d * d);
                if (type == evPour)       h[i] = clampd (h[i] + 0.02 * g * s, 0.0, 1.0);
                else if (type == evScoop) h[i] = clampd (h[i] - 0.02 * g * s, 0.0, 1.0);
                else if (type == evStir)  u[i] -= clampd ((double) b, -40.0, 40.0) * 0.0035 * d * g * s;
            }
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            // a NaN or infinite sample (a plugin before this one failing) counts as silence; one such sample would otherwise stay in
            // every filter, the tank and the limiter for good
            if (! std::isfinite (inL)) inL = 0.0;
            if (! std::isfinite (inR)) inR = 0.0;
            // a change of Bands: the output dips to silence over 5 ms, the bank is swapped (new analysers, an EQ chain that starts from the
            // curve the tank has now, so the sound goes on unchanged) and the output comes back after 3 ms over 8 ms; the tank, zones and limiter keep going
            if (pendingB != B) { toneFade -= fadeStep; if (toneFade <= 0.0) { toneFade = 0.0; prepareBands (pendingB); resetBank(); seedBank(); holdCnt = holdLen; } }
            else if (holdCnt > 0) --holdCnt;                                                 // 3 ms of silence while the new filters settle
            else if (toneFade < 1.0) toneFade = std::min (1.0, toneFade + fadeUp);
            // Output, Mix, Hear Change and Ceiling follow their targets over 10 ms (a jump from the host would click)
            pushS += (pushT - pushS) * smC; clipS += (clipT - clipS) * smC;
            outS += (outGain - outS) * smC; mixS += (mixT - mixS) * smC; lisS += ((listen ? 1.0 : 0.0) - lisS) * smC; ceilS += (ceilLin - ceilS) * smC;
            limiter.setCeiling (ceilS);

            // 2.3.0: each band reads the power of both channels (the old mid sum, (L+R)/2, could not see a sound that is only in the sides)
            if (inL == inR) for (int b = 0; b < B; ++b) { const double y = an[b].process (inL); anR[b].z1 = an[b].z1; anR[b].z2 = an[b].z2; pw[b] = pc[b] * pw[b] + (1.0 - pc[b]) * y * y; }
            else for (int b = 0; b < B; ++b)
            {
                const double y = an[b].process (inL), yr = anR[b].process (inR);
                pw[b] = pc[b] * pw[b] + (1.0 - pc[b]) * 0.5 * (y * y + yr * yr);
            }
            if (--tickCnt <= 0) { tickCnt = tickLen; tick(); }
            if (--subCnt <= 0)  { subCnt = kSub; glide(); }

            // --- Tone
            double tL = inL, tR = inR;
            // a band that has never moved is an exact pass-through (coefficients of 0 dB, states still zero): skip it. With the tank flat
            // (Amount, Remove / Add and Storm at 0) that is every band; one that has moved keeps running, whatever it settles at.
            for (int b = 0; b < B; ++b) if (lastDb[b] != 0.0) { tL = eqL[b].process (tL); tR = eqR[b].process (tR); }

            // the Shape EQ (2.9.0): four plain, fixed bands that always do what they say (a low shelf, a body bell, a presence bell, an air shelf)
            if (shOn) for (int i = 0; i < 4; ++i) if (shG[i] != 0.0 || shLive[i]) { tL = shL[i].process (tL); tR = shR[i].process (tR); }

            if (pushS != 1.0) { tL *= pushS; tR *= pushS; }   // Push (2.1.0): gain into the zones and the ceiling

            // --- Dynamics
            dynMix += (dynTarget - dynMix) * dynK;
            double yL = tL, yR = tR;
            if (dynMix > 1.0e-4 || dynTarget > 0.0)
            {
                double lo[2], mi[2], hi[2];
                split (splitL, tL, lo[0], mi[0], hi[0]);
                split (splitR, tR, lo[1], mi[1], hi[1]);
                const double bandL[3] = { lo[0], mi[0], hi[0] }, bandR[3] = { lo[1], mi[1], hi[1] };
                if (--ctlCnt <= 0) { ctlCnt = kCtl; control(); }
                double dL = 0.0, dR = 0.0;
                for (int zn = 0; zn < 3; ++zn)
                {
                    Zone& z = zone[zn];
                    // the denoiser (Hush) comes first: a zone whose own level is under the floor is turned down BEFORE the push and the squash, so Loudness does not lift the noise
                    double gg = 1.0;
                    if (hush > 0.0)
                    {
                        const double Pg = 0.5 * (bandL[zn] * bandL[zn] + bandR[zn] * bandR[zn]);
                        z.eg += (Pg > z.eg ? gaG : grG) * (Pg - z.eg);
                        z.gn += (z.gnT > z.gn ? opK : clK) * (z.gnT - z.gn);
                        gg = z.gn;
                    }
                    else { z.gn = 1.0; z.gnT = 1.0; z.eg = 0.0; }
                    // Loudness and the trims glide over 10 ms (they stepped 3000 times a second, and a jump clicked)
                    if (pushNow[zn] >= 0.0 && pushNow[zn] != pushLin[zn])
                    {
                        const double st = pushStep[zn];
                        pushNow[zn] = std::abs (pushLin[zn] - pushNow[zn]) <= std::abs (st) || st == 0.0 ? pushLin[zn] : pushNow[zn] + st;
                    }
                    const double pg = pushNow[zn] < 0.0 ? pushLin[zn] : pushNow[zn];   // (the first value is taken at once)
                    const double bl = bandL[zn] * gg * pg, br = bandR[zn] * gg * pg;
                    const double P = 0.5 * (bl * bl + br * br);
                    z.ec += (P > z.ec ? fa : fr) * (P - z.ec);                 // steady detector (squash)
                    // 2.9.2, after Mutable Instruments Streams' follower: ride an ascending peak, snap and hold on each local maximum of the power, so the transient layers see the
                    // envelope of the signal and not its waveform (a low note's cycles no longer read as hits); then the layers smooth it
                    if (z.e0 < z.e1 && z.e1 < P && P > z.pk) z.pk = P;
                    if (z.e0 <= z.e1 && z.e1 >= P) z.pk = z.e1;
                    z.e0 = z.e1; z.e1 = P;
                    z.ef += (z.pk > z.ef ? fa2z[zn] : frz[zn]) * (z.pk - z.ef);           // fast layer (transients)
                    z.es += (z.pk > z.es ? sz[zn] : szr[zn]) * (z.pk - z.es);
                    const int dirn = z.gT < z.g ? -1 : 1;
                    if (dirn != z.dir) { z.gv *= 0.2; z.dir = dirn; }        // shed the momentum of the fast phase when the gain turns round, so a heavy liquid bounces a little, not a lot
                    double w = dirn < 0 ? wAtt : wRel;
                    bool hold = false;
                    if (stick > 0.0)
                    {
                        // a material: it holds (static friction) until the target is `stick` dB away, then slips until it is close again
                        const double err = std::abs (z.gT - z.g);
                        if (z.slip) { if (err < 0.25 * stick) z.slip = false; }
                        else if (err > stick) z.slip = true;
                        hold = ! z.slip;
                        // a heap collapses fast while it is far from rest and settles slowly (repose)
                        if (dirn > 0 && repose > 0.0) w *= 1.0 - repose + repose * std::min (1.0, err / 8.0) * 1.6;
                    }
                    if (hold) z.gv *= 0.98;
                    else z.gv += (w * w * (z.gT - z.g) - 2.0 * zeta * w * z.gv) * dt;
                    z.g += z.gv * dt;
                    z.g = clampd (z.g, -48.0, 30.0);
                    // the transient layer has its own spring that is fast both ways (a boost on a hit must arrive with the hit)
                    z.gxv += (wTr * wTr * (z.gxT - z.gx) - 2.0 * 1.0 * wTr * z.gxv) * dt;   // 2.9.2: critically damped, no overshoot
                    z.gx += z.gxv * dt;
                    z.gx = clampd (z.gx, -30.0, 30.0);
                    double gl = std::exp ((z.g + z.gx) * 0.11512925);
                    if (grain > 0.0)
                    {
                        // grit: a bright noise on the gain, only as strong as the gain is working (a neutral gain stays neutral)
                        rng = rng * 1664525u + 1013904223u;
                        const double n = (double) (int) (rng >> 8) / 8388608.0 - 1.0;
                        z.nz += 0.35 * (n - z.nz);
                        const double act = std::min (1.0, (std::abs (z.g) + std::abs (z.gx)) / 12.0);
                        gl *= 1.0 + grain * 0.5 * act * z.nz;
                    }
                    dL += bl * gl; dR += br * gl;
                }
                if (heat > 0.0) { dL = saturateOS (dL, osL); dR = saturateOS (dR, osR); osLive = true; }
                else if (osLive) { osL.reset(); osR.reset(); osLive = false; }   // so it starts clean next time
                if (sizzle > 0.0) { dL = excite (dL, 0); dR = excite (dR, 1); szLive = true; }
                else if (szLive) { for (auto& o : osSz) o.reset(); szLive = false; }
                yL = tL + dynMix * (dL - tL); yR = tR + dynMix * (dR - tR);
                dynWasOn = true;
            }
            else if (dynWasOn) { clearDyn(); splitL.reset(); splitR.reset(); dynWasOn = false; }

            // Clip (2.1.0): a soft clip at the ceiling, before the limiter. 2.3.0: at 4x (it folded harmonics into the band at 23 to 45 dB under
            // the tone); while Clip is up the whole signal goes through the oversampler, and turning it on or off crossfades over 5 ms
            clipOn += ((clipT > 0.0 ? 1.0 : 0.0) - clipOn) * fadeK;
            if (clipOn < 1.0e-4 && clipT <= 0.0) { clipOn = 0.0; if (clipLive) { osClip[0].reset(); osClip[1].reset(); clipLive = false; } }
            if (clipOn > 0.0)
            {
                const double c = std::max (ceilS, 0.05), k = 1.0 / 0.7615941559557649, ic = 1.0 / c, ck = c * k, a = clipS;
                auto f = [ic, ck, a] (double v) { return v + a * (ck * std::tanh (v * ic) - v); };
                const double cL = osClip[0].process (yL, f), cR = osClip[1].process (yR, f);
                yL += clipOn * (cL - yL); yR += clipOn * (cR - yR);
                clipLive = true;
            }

            // --- mix, then the bass-safe limiter at the ceiling (8 ms look-ahead, true peak, slow release: loud bass is not modulated into pops)
            double oL = inL + (yL - inL) * mixS, oR = inR + (yR - inR) * mixS;
            if (lisS >= 1.0) { oL = yL - inL; oR = yR - inR; }
            else if (lisS > 0.0) { oL += ((yL - inL) - oL) * lisS; oR += ((yR - inR) - oR) * lisS; }
            // Match (2.8.0): the loudness of what goes out is held at the loudness of what came in (about 0.4 s window, up to 42 dB down and 30 up)
            {
                matchS += (matchT - matchS) * 0.0005;
                eMi += mK * ((inL * inL + inR * inR) - eMi); eMo += mK * ((oL * oL + oR * oR) - eMo);
                if (matchS > 1.0e-4 || matchT > 0.0)
                {
                    if (eMi > 1.0e-9 && eMo > 1.0e-10) { const double t = clampd (10.0 * std::log10 (eMi / eMo), -42.0, 30.0); mGdb += (t - mGdb) * mG; }
                    else mGdb *= 0.9999;
                }
                else mGdb = 0.0;
            }
            const double mGain = matchS > 1.0e-4 ? std::exp (mGdb * matchS * 0.11512925) : 1.0;
            const double og = (toneFade < 1.0 ? outS * toneFade : outS) * mGain;
            double io[2] = { oL * og, oR * og };
            limiter.process (io, 2);
            if (! std::isfinite (io[0]) || ! std::isfinite (io[1])) poisoned = true;   // (a safety net: the inputs are cleaned above)
            if (poisoned) { poisoned = false; reset(); io[0] = io[1] = 0.0; }          // start again from silence, never leave a non-finite state behind
            pkL = std::max (std::abs (io[0]), pkL * meterFall); pkR = std::max (std::abs (io[1]), pkR * meterFall);
            out[0] = io[0]; out[1] = io[1];
            for (int i = 2; i < sk::MaxOut; ++i) out[i] = 0.0;
            outLvl = std::max (outLvl * lvlFall, std::abs (out[0]) + std::abs (out[1]));
        }

        // the curve Heat draws, for the window's picture: the shaper's output for an input x at this Heat (0..1) and style (0 = no Heat: a straight line)
        static double heatCurve (int style, double heat01, double x)
        {
            return heat01 <= 0.0 ? x : shapeWith (style, 1.0 / (1.0 + 3.0 * heat01), x);
        }

        void fillView (View& v) const
        {
            for (int i = 0; i < kN; ++i)
            {
                v.h[i] = (float) h[i]; v.cv[i] = (float) cvv[i];
                const double f = 20.0 * std::pow (1000.0, (i + 0.5) / kN);
                const int zn = f < cross1 ? 0 : (f < cross2 ? 1 : 2);
                v.curveDb[i] = (float) (cvv[i] * range + (zone[zn].g + zone[zn].gx) * dynMix);
            }
            for (int b = 0; b < kMaxB; ++b) v.rel[b] = (float) relB[b];
            for (int z = 0; z < 3; ++z) { v.zoneGain[z] = (float) (zone[z].g + zone[z].gx); v.zoneLevel[z] = (float) zone[z].lc; }
            v.bands = B; v.nWalls = nWalls;
            for (int k = 0; k < kMaxW; ++k) v.walls[k] = k < nWalls ? walls[k] : 0;
            v.hotHz = (float) hotHz; v.hotDb = (float) hotDb; v.level = (float) std::min (1.0, outLvl * 1.6);
            v.rim = (float) rim; v.storm = (float) storm; v.dynMix = (float) dynMix;
            v.peakL = (float) pkL; v.peakR = (float) pkR; v.limGr = (float) std::max (0.0, -20.0 * std::log10 (std::max (limiter.gainReduction(), 1.0e-6)));
        }

    private:
        struct Zone { double eg = 0, gn = 1, gnT = 1, ef = 0, ec = 0, es = 0, g = 0, gv = 0, gT = 0, gx = 0, gxv = 0, gxT = 0, dir = 1, lf = -120, lc = -120, ls = -120, nz = 0, e0 = 0, e1 = 0, pk = 0; bool slip = true; };
        struct Split
        {
            sk::Biquad l1a, l1b, h1a, h1b, mla, mlb, mha, mhb, cla, clb, cha, chb;
            void reset() { for (auto* f : { &l1a, &l1b, &h1a, &h1b, &mla, &mlb, &mha, &mhb, &cla, &clb, &cha, &chb }) f->reset(); }
        };

        static constexpr double kMakeup[3] = { 0.352, 0.190, 0.275 };   // x Heat: keeps a -15 dBFS rms pink signal's level (fitted offline; refitted for the 4x oversampling: the old two-point average was a mild low-pass, 0.3 to 0.4 dB of noise level)
        static double clampd (double x, double lo, double hi) { return x < lo ? lo : (x > hi ? hi : x); }
        static void copyCoefs (sk::Biquad& d, const sk::Biquad& s) { d.b0 = s.b0; d.b1 = s.b1; d.b2 = s.b2; d.a1 = s.a1; d.a2 = s.a2; }

        void clearDyn() { for (auto& z : zone) z = Zone(); rng = 0x9e3779b9u; }
        const Liquid& cur() const { return liquidIdx >= 100 ? kMaterials[liquidIdx - 100] : kLiquids[liquidIdx]; }

        void setLiquid()
        {
            const Liquid& lq = cur();
            stick = lq.stick; repose = lq.repose; grain = lq.grain;
            fa = 1.0 - std::exp (-1.0 / (sr * 0.001 * lq.envMul));
            fr = 1.0 - std::exp (-1.0 / (sr * 0.030 * lq.envMul));
            // the transient layer (2.9.0): a fast and a slow power average, both even (the same time going up and down). The old pair (a 0.5 ms
            // attack with a 5 to 20 ms release against a 45 ms attack with a 350 ms release) read a low note's ripple as a fall, so in a full
            // mix the difference sat near -4 dB all the time and a hit never lifted it above zero.
            const double az[3] = { 0.0012, 0.0012, 0.0012 };   // 2.9.2: slower in the lows, so a bass cycle is not read as a hit (it made Splash click)
            for (int z = 0; z < 3; ++z) fa2z[z] = 1.0 - std::exp (-1.0 / (sr * az[z] * lq.envMul));
            const double rz[3] = { 0.012, 0.005, 0.003 };   // the fast layer's time by zone: the bass zone is slower so a low note's ripple is not read as a hit
            for (int z = 0; z < 3; ++z) frz[z] = 1.0 - std::exp (-1.0 / (sr * rz[z] * lq.envMul));
            for (int z = 0; z < 3; ++z) { const double tz[3] = { 0.030, 0.020, 0.012 }; sz[z] = 1.0 - std::exp (-1.0 / (sr * tz[z] * lq.envMul)); const double tr_[3] = { 0.140, 0.100, 0.070 }; szr[z] = 1.0 - std::exp (-1.0 / (sr * tr_[z] * lq.envMul)); }
            wAtt = 5.0 / (lq.attMs * 0.001); wTr = 5.0 / 0.007;   /* 2.9.2: the Splash and Pool gain moves over about 7 ms (it was 1.5 ms: clicks) */ wRel = 5.0 / (lq.relMs * 0.001); zeta = lq.zeta;
        }

        void buildSplit (double c1, double c2)
        {
            for (Split* s : { &splitL, &splitR })
            {
                s->l1a.lowpass (sr, c1); s->l1b.lowpass (sr, c1);
                s->h1a.highpass (sr, c1); s->h1b.highpass (sr, c1);
                s->mla.lowpass (sr, c2); s->mlb.lowpass (sr, c2);
                s->mha.highpass (sr, c2); s->mhb.highpass (sr, c2);
                s->cla.lowpass (sr, c2); s->clb.lowpass (sr, c2);
                s->cha.highpass (sr, c2); s->chb.highpass (sr, c2);
            }
        }
        static inline void split (Split& s, double x, double& lo, double& mid, double& hi)
        {
            const double l1 = s.l1b.process (s.l1a.process (x)), h1 = s.h1b.process (s.h1a.process (x));
            mid = s.mlb.process (s.mla.process (h1)); hi = s.mhb.process (s.mha.process (h1));
            lo = s.clb.process (s.cla.process (l1)) + s.chb.process (s.cha.process (l1));   // the low zone through the f2 all-pass pair, so the sum stays flat
        }

        // Heat: three clippers with unity gain for small signals and a threshold t that falls as Heat rises
        // (Ember: tanh; Brand: a hard knee; Chalice: lopsided tanh, so even harmonics), 2x, then a makeup
        // fitted so the level of a typical signal (about -18 dBFS rms) stays put.
        inline double shape (double x) const { return shapeWith (style, heatT, x); }
        static inline double shapeWith (int style, double t, double x)
        {
            if (style == 0) return t * std::tanh (x / t);
            if (style == 1)
            {
                const double a = std::abs (x), k = 0.92 * t;
                if (a <= k) return x;
                const double y = k + (t - k) * std::tanh ((a - k) / (t - k));
                return x < 0 ? -y : y;
            }
            const double b = 0.35, n = 1.0 / (1.0 - std::tanh (b) * std::tanh (b));   // sech^2 normalisation: small-signal gain 1
            return t * n * (std::tanh (x / t + b) - std::tanh (b));
        }
        // the shaper at kHeatOS times the sample rate, with half-band filters around it (the old two-point average folded harmonics
        // back into the band: 16 to 29 dB under a 9.7 kHz tone at Heat 100)
        inline double saturateOS (double x, Oversampler<kHeatOS>& os) const
        {
            return os.process (x, [this] (double v) { return shape (v); }) * makeup;
        }
        // Sizzle: saturate only the highs (relative to their own level, so it works at any volume) and add back the new harmonics
        inline double excite (double x, int c)
        {
            const double hf = szHp1[c].process (x);
            szEnv[c] = std::max (std::abs (hf), szEnv[c] * szFall);
            const double env = szEnv[c], ie = 1.0 / (env + 1.0e-9);
            // 2.3.0: the shaper runs at 4x (it folded its harmonics back into the band: 16 to 25 dB under a 5 to 10 kHz tone); only the new
            // harmonics (the shaped minus the input, both at the high rate) come back down, so nothing is delayed against the dry sound
            const double add = osSz[c].process (hf, [env, ie] (double v) { return std::tanh (3.0 * v * ie) * (env / std::tanh (3.0)) - v; });
            return x + sizzle * 0.6 * szHp2[c].process (add);
        }
        [[maybe_unused]] inline double softCeil (double x) const
        {
            const double a = std::abs (x), k = 0.9 * ceilLin;
            if (a <= k) return x;
            const double y = k + (ceilLin - k) * std::tanh ((a - k) / (ceilLin - k));
            return x < 0 ? -y : y;
        }

        void prepareBands (int nb)
        {
            B = nb;
            const double bw = std::log2 (1000.0) / B;
            q = 1.0 / (2.0 * std::sinh (std::log (2.0) * 0.5 * bw));
            for (int b = 0; b < kMaxB; ++b)
            {
                fc[b] = 20.0 * std::pow (1000.0, (b + 0.5) / std::max (1, B));
                an[b].bandpass (sr, fc[b], q); copyCoefs (anR[b], an[b]);
                pc[b] = sk::timeCoef (clampd (4.0 / fc[b], 0.015, 0.2), sr);
                eqL[b].peakingMatched (sr, fc[b], q, 0.0); copyCoefs (eqR[b], eqL[b]);
            }
        }

        // the gain each band should have: the tank's curve, at the band's place, times Range
        void bandTargets()
        {
            for (int b = 0; b < B; ++b)
            {
                const double cp = clampd ((b + 0.5) / B * kN - 0.5, 0.0, kN - 1.001);
                const int i = (int) cp; const double f = cp - i;
                gTgt[b] = clampd ((cvv[i] * (1.0 - f) + cvv[i + 1] * f) * range, -range, range);
            }
        }
        // a new bank starts at that curve, not flat (flat would be a jump of up to Range dB)
        void seedBank()
        {
            bandTargets();
            for (int b = 0; b < B; ++b)
            {
                gDb[b] = lastDb[b] = gTgt[b];
                eqL[b].peakingMatched (sr, fc[b], q, gDb[b]); copyCoefs (eqR[b], eqL[b]);
            }
        }

        // glide the band gains and refresh the coefficients that moved
        void glide()
        {
            // the Shape EQ: each band eases to its setting (so a turn of the knob does not click) and its coefficients follow
            {
                static const double fq[4] = { 110.0, 320.0, 3000.0, 9000.0 };
                bool any = false;
                for (int i = 0; i < 4; ++i)
                {
                    if (shG[i] != shT[i])
                    {
                        shG[i] += (shT[i] - shG[i]) * 0.2;
                        if (std::abs (shG[i] - shT[i]) < 0.005) shG[i] = shT[i];
                        if (i == 0) shL[i].lowShelf (sr, fq[i], shG[i]);
                        else if (i == 3) shL[i].highShelf (sr, fq[i], shG[i]);
                        else shL[i].peakingMatched (sr, fq[i], 0.7, shG[i]);
                        shR[i].b0 = shL[i].b0; shR[i].b1 = shL[i].b1; shR[i].b2 = shL[i].b2; shR[i].a1 = shL[i].a1; shR[i].a2 = shL[i].a2;
                        if (shG[i] == 0.0) { shL[i].bypass(); shR[i].bypass(); shL[i].reset(); shR[i].reset(); }
                    }
                    shLive[i] = shG[i] != 0.0;
                    any = any || shLive[i] || shT[i] != 0.0;
                }
                shOn = any;
            }
            if (c1s != tgtC1 || c2s != tgtC2)   // the zone crossovers move to a new setting over 50 ms, in the log domain
            {
                c1s *= std::pow (tgtC1 / c1s, gC); c2s *= std::pow (tgtC2 / c2s, gC);
                if (std::abs (c1s / tgtC1 - 1.0) < 1.0e-4) c1s = tgtC1;
                if (std::abs (c2s / tgtC2 - 1.0) < 1.0e-4) c2s = tgtC2;
                buildSplit (c1s, std::max (c2s, c1s * 1.5));
            }
            for (int b = 0; b < B; ++b)
            {
                gDb[b] += (gTgt[b] - gDb[b]) * 0.06;
                if (std::abs (gDb[b] - lastDb[b]) > 0.004)
                {
                    lastDb[b] = gDb[b];
                    eqL[b].peakingMatched (sr, fc[b], q, gDb[b]);
                    copyCoefs (eqR[b], eqL[b]);
                }
            }
        }

        static double kneeComp (double L, double T, double R)
        {
            const double s = 1.0 - 1.0 / R, x = L - T;
            if (x <= -3.0) return 0.0;
            if (x < 3.0) return -s * (x + 3.0) * (x + 3.0) / 12.0;
            return -s * x;
        }

        // the gain computer of the three zones, ~3 kHz
        void control()
        {
            for (int zn = 0; zn < 3; ++zn)
            {
                if (const double pl = std::exp (pushDb[zn] * 0.11512925); pl != pushLin[zn] || pushNow[zn] < 0.0)
                {
                    pushLin[zn] = pl;
                    if (pushNow[zn] < 0.0) pushNow[zn] = pl;
                    pushStep[zn] = (pl - pushNow[zn]) / (0.01 * sr);
                }
                Zone& z = zone[zn];
                const double Lf = 10.0 * std::log10 (z.ef + 1.0e-12), Lc = 10.0 * std::log10 (z.ec + 1.0e-12), Ls = 10.0 * std::log10 (z.es + 1.0e-12);
                z.lf = Lf; z.lc = Lc; z.ls = Ls;
                double g = 0.0, tr = 0.0;
                if (squash > 0.0) g += kneeComp (Lc, thrDyn, ratio);
                const double dl = Lf - Ls;                          // > 0 on a hit's front, < 0 in its tail (2.8.0: a 0.5 dB dead zone, a stronger slope, up to 24 dB)
                if (zSplash[zn] != 0.0 || zPool[zn] != 0.0)
                {
                    const double present = clampd ((Lf + 72.0) / 14.0, 0.0, 1.0);   // no shaping of near-silence, so a tail never leaves a boost armed for the next hit
                    const double tailLeft = clampd ((36.0 + dl) / 14.0, 0.0, 1.0);   // a tail far under the pool has ended: fade the boost out
                    auto soft = [] (double x) { return 24.0 * std::tanh (x / 24.0); };
                    tr = present * ((zSplash[zn] > 0.0 ? zSplash[zn] * 18.0 * std::tanh (9.0 * std::max (dl - 2.0, 0.0) / 18.0)   /* 2.9.2: only a clear front (2.5 dB over the body, which a dense mix reaches only on its hits) counts, and a full Splash adds at most 18 dB */
                                                    : zSplash[zn] * 2.5 * soft (std::max (dl - 0.5, 0.0))) + zPool[zn] * 2.5 * soft (std::max (-dl - 0.5, 0.0)) * tailLeft);
                }
                if (hush > 0.0)                                      // Hush, a denoiser in front of the dynamics: the floor rises from -78 to -40 dB, and each dB under it is turned down 2 dB more (an expander, up to 30 dB)
                {
                    const double Lg = 10.0 * std::log10 (z.eg + 1.0e-12), att = clampd (((-78.0 + 38.0 * hush) - Lg) * 2.0, 0.0, 30.0);
                    z.gnT = std::exp (-att * 0.11512925);
                }
                const double Lo = Lc + g + tr, cz = ceilDb - 3.0;
                if (Lo > cz) g -= (Lo - cz) * 0.95;
                zone[zn].gT = clampd (g, -48.0, 24.0);
                zone[zn].gxT = clampd (tr, -30.0, 30.0);
            }
        }

        // 60 Hz: read the heat, step the water, set the band gains
        void tick()
        {
            double db[kMaxB], sum = 0.0, tot = 0.0; int nAct = 0;
            bool act[kMaxB];
            for (int b = 0; b < B; ++b)
            {
                db[b] = 10.0 * std::log10 (pw[b] + 1.0e-12);
                act[b] = fc[b] >= 40.0 && fc[b] <= 16000.0;
                if (act[b]) { sum += db[b]; tot += pw[b]; ++nAct; }
            }
            const bool quiet = nAct == 0 || 10.0 * std::log10 (tot + 1.0e-12) < -75.0;
            const double mean = nAct ? sum / nAct : 0.0;
            const int w = std::max (3, B / 8);
            double best = -99.0; int bi = 0;
            double flux[kMaxB];
            for (int b = 0; b < B; ++b)
            {
                double rel = 0.0;
                if (act[b] && ! quiet)
                {
                    double ls = 0.0; int ln = 0;
                    for (int k = std::max (0, b - w); k <= std::min (B - 1, b + w); ++k)
                        if (std::abs (k - b) >= 2 && act[k]) { ls += db[k]; ++ln; }
                    const double local = ln >= 2 ? ls / ln : mean;
                    rel = clampd (db[b] - ((1.0 - focus) * mean + focus * local), -40.0, 40.0);
                }
                double hv = 0.0;
                if (rel > thr) hv = (rel - thr) / 9.0; else if (rel < -thr) hv = (rel + thr) / 9.0;
                hv = clampd (hv, -1.0, 1.0);
                hv = hv < 0.0 ? (lift ? hv * 0.5 : 0.0) : hv;
                hotB[b] = hv; relB[b] = rel;
                flux[b] = (act[b] && ! quiet) ? clampd (db[b] - dbPrev[b], -12.0, 12.0) : 0.0;
                dbPrev[b] = quiet ? -120.0 : db[b];
                if (rel > best) { best = rel; bi = b; }
            }
            hotHz = fc[bi]; hotDb = best > 0.0 ? best : 0.0;
            for (int i = 0; i < kN; ++i)
            {
                const double bp = clampd ((i + 0.5) / kN * B - 0.5, 0.0, B - 1.001);
                const int b0 = (int) bp; const double f = bp - b0;
                hotCell[i] = hotB[b0] * (1.0 - f) + hotB[b0 + 1] * f;
                fluxCell[i] = flux[b0] * (1.0 - f) + flux[b0 + 1] * f;
            }

            // --- the water (fixed 60 Hz step; three sub-steps). Focus narrows it: weak coupling keeps a
            // one-band resonance a one-band dent, and the inflow rises to match.
            const double r = (0.002 + speed * 0.03) * speedScale, damp = std::min (0.5, 0.02 * dampScale), lk = leak * 0.35;
            const double c2 = (0.02 * (1.0 - focus) + 0.002 * focus) * c2Scale;
            double fluxMean = 0.0; for (int i = 0; i < kN; ++i) fluxMean += fluxCell[i]; fluxMean /= kN;
            for (int i = 0; i < kN; ++i)
            {
                inflow[i] = amount * hotCell[i] * r * (0.45 + 0.6 * focus) * 1.4;   // (1.1: pours harder, so the water follows the sound)
                u[i] += storm * 0.0012 * (fluxCell[i] - fluxMean);          // Storm: the sound's changes whip up waves (2.11.0: with the mean taken out, so they never push the whole curve one way)
            }
            if (storm > 0.0)
            {   // 2.11.0, Storm is a hand stirring the water (alt-click and drag): an unseen stirrer wanders across the spectrum, faster and faster as the Storm rises,
                // and swirls the water as it goes. A stir has no net water in it, so the EQ is not pushed down or up: it only sloshes, as a drag of the mouse does
                const double dtS = 1.0 / 60.0, swell = 0.5 + 0.5 * std::sin (stormPh[2]);   // a slow swell: the hand speeds up, then eases
                stormPh[0] += 6.2831853 * (0.12 + 1.8 * storm) * (0.6 + 1.4 * swell) * dtS;
                stormPh[1] += 6.2831853 * (0.29 + 2.9 * storm) * (0.6 + 1.4 * swell) * dtS;
                stormPh[2] += 6.2831853 * 0.04 * dtS;
                const double xn = 0.5 + 0.44 * (0.6 * std::sin (stormPh[0]) + 0.4 * std::sin (stormPh[1] + 1.3));
                const double drag = clampd ((xn - stormX) * kN, -40.0, 40.0); stormX = xn;
                const double xs = xn * kN, str = 1.0 * storm;
                for (int i = 0; i < kN; ++i) { const double d = (i - xs) / 4.0, g = std::exp (-d * d); u[i] -= drag * 0.0035 * d * g * str; }
            }
            for (int s = 0; s < 3; ++s)
            {
                for (int i = 0; i < kN - 1; ++i) fl[i] = (wallAt[(size_t) i + 1] ? lk : 1.0) * (h[i + 1] - h[i]);
                for (int i = 0; i < kN; ++i)
                {
                    u[i] += c2 * ((i < kN - 1 ? fl[i] : 0.0) - (i > 0 ? fl[i - 1] : 0.0));
                    u[i] *= 1.0 - damp;
                }
                for (int k = 0; k < nWalls; ++k)
                {
                    const int b = walls[k];
                    const int a = h[b - 1] > h[b] ? b - 1 : b, o = a == b ? b - 1 : b;
                    if (h[a] > rim) { const double t = 0.2 * (h[a] - std::max (rim, h[o])); if (t > 0.0) { h[a] -= t; h[o] += t; } }
                }
                for (int i = 0; i < kN; ++i) h[i] = clampd (h[i] + u[i] + (inflow[i] - (h[i] - 0.5) * r) / 3.0, 0.0, 1.0);
            }
            for (int i = 0; i < kN; ++i) cvv[i] = clampd ((h[i] - 0.5) * 2.2, -1.0, 1.0);

            bandTargets();

            // --- a state that is no longer a number (from anything the input cleaning did not catch): start again
            {
                double chk = 0.0;
                for (int i = 0; i < kN; ++i) chk += h[i] + u[i];
                for (int b = 0; b < B; ++b) chk += pw[b] + gDb[b];
                for (const auto& z : zone) chk += z.g + z.gv + z.gx + z.gxv + z.ef + z.ec + z.es;
                if (! std::isfinite (chk)) poisoned = true;
            }

            // --- keep filter states out of the denormals
            for (int b = 0; b < B; ++b)
            {
                for (auto* f : { &an[b], &anR[b], &eqL[b], &eqR[b] })
                {
                    if (std::abs (f->z1) < 1.0e-25) f->z1 = 0.0;
                    if (std::abs (f->z2) < 1.0e-25) f->z2 = 0.0;
                }
                if (pw[b] < 1.0e-25) pw[b] = 0.0;
            }
            for (auto& z : zone) { if (z.ef < 1.0e-25) z.ef = 0.0; if (z.ec < 1.0e-25) z.ec = 0.0; if (z.es < 1.0e-25) z.es = 0.0; }
        }

        double sr = 48000.0, dt = 1.0 / 48000.0, q = 4.0;
        int B = 32, tickLen = 800, tickCnt = 800, subCnt = kSub, ctlCnt = kCtl, nWalls = 0, liquidIdx = -1;
        float prm[kNumParams] = {};
        // tone
        double stormPh[3] = { 0.0, 0.0, 0.0 }, stormX = 0.5;
        double amount = -0.4, focus = 0.5, thr = 3.0, speed = 0.3, range = 12.0, rim = 0.9, leak = 0.12, storm = 0.0;
        double dampScale = 1.0, c2Scale = 1.0, speedScale = 1.0;
        bool lift = false, listen = false;
        // dynamics
        double zSplash[3] = {}, zPool[3] = {};
        double loud = 0, squash = 0, heat = 0, splash = 0, pool = 0, hush = 0, thrDyn = -18, ratio = 1;
        double gaG = 0.04, grG = 0.001, opK = 0.02, clK = 0.0004;
        double pushT = 1.0, pushS = 1.0, clipT = 0.0, clipS = 0.0, pushDb[3] = {}, pushLin[3] = { 1, 1, 1 }, pushNow[3] = { -1, -1, -1 }, pushStep[3] = {}, dynTarget = 0.0, dynMix = 0.0, cross1 = 250, cross2 = 2500, lastC1 = -1, lastC2 = -1;
        sk::Biquad shL[4], shR[4]; double shG[4] = {}, shT[4] = {}; bool shLive[4] = {}, shOn = false;
        double sz[3] = { 0.001, 0.001, 0.001 }, szr[3] = { 0.001, 0.001, 0.001 }, fa = 0.1, fr = 0.01, fa2z[3] = { 0.2, 0.2, 0.2 }, frz[3] = { 0.01, 0.01, 0.01 }, sa = 0.01, sr_ = 0.001, wAtt = 800, wTr = 3300, wRel = 40, zeta = 0.85, stick = 0.0, repose = 0.0, grain = 0.0;
        uint32_t rng = 0x9e3779b9u;
        bool dynWasOn = false, poisoned = false, haveParams = false;
        double pkL = 0.0, pkR = 0.0, meterFall = 0.99995;   // the output meter
        // smoothed controls and the Bands fade
        double dynK = 0.002, lvlFall = 0.9996, smC = 0.002, gC = 0.05, fadeStep = 0.004, fadeUp = 0.0025, toneFade = 1.0;
        double matchT = 0.0, matchS = 0.0, eMi = 0.0, eMo = 0.0, mGdb = 0.0, mK = 0.0001, mG = 0.0002;
        double outS = 1.0, mixS = 1.0, lisS = 0.0, ceilS = 0.966, c1s = 250.0, c2s = 2500.0, tgtC1 = 250.0, tgtC2 = 2500.0;
        int pendingB = 32, holdCnt = 0, holdLen = 144;
        sk::Limiter limiter;
        double mixT = 1.0, outGain = 1.0, outLvl = 0.0, ceilLin = 0.966, ceilDb = -0.3, xpL = 0.0, xpR = 0.0;
        double heatT = 1.0, makeup = 1.0, sizzle = 0.0, szEnv[2] = { 0.0, 0.0 };
        int style = 0;
        sk::Biquad szHp1[2], szHp2[2];
        Oversampler<kHeatOS> osL, osR, osSz[2], osClip[2];
        bool osLive = false, szLive = false, clipLive = false;
        double szFall = 0.9995, clipOn = 0.0, fadeK = 0.004;
        Zone zone[3];
        Split splitL, splitR;

        sk::Biquad an[kMaxB], anR[kMaxB], eqL[kMaxB], eqR[kMaxB];
        double fc[kMaxB] = {}, pc[kMaxB] = {}, pw[kMaxB] = {}, gDb[kMaxB] = {}, gTgt[kMaxB] = {}, lastDb[kMaxB] = {}, hotB[kMaxB] = {}, relB[kMaxB] = {}, dbPrev[kMaxB] = {};
        double h[kN] = {}, u[kN] = {}, fl[kN] = {}, cvv[kN] = {}, inflow[kN] = {}, hotCell[kN] = {}, fluxCell[kN] = {};
        std::array<unsigned char, kN + 1> wallAt {};
        int walls[kMaxW] = {};
        double hotHz = 0.0, hotDb = 0.0;
    };

    // Surround (2.2.0): one engine for every channel pair, in kit order L R C LFE Ls Rs Lsr Rsr, so a 5.1 or 7.1 track is shaped all the
    // way round instead of the front pair only. Each pair has its own analysis and its own liquid (the same parameters and the same
    // pours / scoops / stirs reach every one); the window and the meters show the front pair. A mono or stereo track runs the front
    // engine alone on exactly the samples it always had.
    class Multi
    {
    public:
        using View = Dsp::View;
        static constexpr int kPairs = 5;   // (L R) (C) (LFE) (Ls Rs) (Lsr Rsr)

        void prepare (double sr) { for (auto& e : eng) e.prepare (sr); }
        void reset() { for (auto& e : eng) e.reset(); }
        void setParams (const float* v) { for (auto& e : eng) e.setParams (v); }
        void event (int type, float a, float b, float c) { for (auto& e : eng) e.event (type, a, b, c); }
        void regenerate (unsigned int) {}
        void setOutput (sk::OutMode, double) {}
        void command (int) {}
        void setTransport (double, double, bool) {}
        int getLatencySamples() const { return eng[0].getLatencySamples(); }
        int maxLatencySamples() const { return eng[0].maxLatencySamples(); }
        void fillView (View& v) const { eng[0].fillView (v); }

        inline void processMulti (const double* in, int numIn, double* out)
        {
            const int n = numIn >= 8 ? 8 : (numIn >= 6 ? 6 : std::max (1, std::min (2, numIn)));
            const int pairs = n >= 8 ? 5 : (n >= 6 ? 4 : 1);
            static const int a[kPairs] = { 0, 2, 3, 4, 6 }, b[kPairs] = { 1, -1, -1, 5, 7 };
            double o[8] = {};
            for (int p = 0; p < pairs; ++p)
            {
                const double l = in[a[p]], r = (n >= 2 && b[p] >= 0) ? in[b[p]] : l;
                double ev[sk::MaxOut];
                eng[(size_t) p].process (l, r, ev);
                o[a[p]] = ev[0];
                if (b[p] >= 0 && n >= 2) o[b[p]] = ev[1];
            }
            for (int k = 0; k < 8; ++k) out[k] = k < n ? o[k] : 0.0;
        }
        void process (double inL, double inR, double* out) { const double i2[2] = { inL, inR }; processMulti (i2, 2, out); }

    private:
        std::array<Dsp, kPairs> eng;
    };
}
