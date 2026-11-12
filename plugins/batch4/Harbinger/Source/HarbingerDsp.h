#pragma once

// Harbinger DSP: a rise-and-impact designer (plain C++, no JUCE).
//
// One render is  Build -> Pre-hit gap -> Hit -> Tail.  The hit lands exactly at
// Length. Every layer has its own spatial design on the kit Bus (never one
// signal in every channel):
//   Build   noise sweep    two independent noises orbit the listener, the orbit
//                          tightens and converges on the front as it accelerates
//           Shepard rise   starts wide in the surrounds / rears, narrows to the front
//           reverse swell  the hit's own tail, rendered offline and reversed,
//                          wide and decorrelated (a different reverb line per speaker)
//           pulses         accelerating ticks / thumps that travel back to front
//           sub swell      front L/R (in quadrature) + LFE only
//           scrape         metallic scrape swinging side to side
//   Gap     the build cuts, a short reverse wash pulls in (independent noise per
//           speaker) and drops to exact silence just before the hit
//   Hit     sub boom (front L/R + LFE), crack (independent noise per front
//           speaker + a brief surround pressure burst), body (modal set, every
//           mode in its own place), your own sound, and the tail
//   Tail    an Fdn8 reverb with a different line in every speaker, opening wide
// Deterministic from the seed. No allocation in process().

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkShepard.h"
#include "SkCapture.h"
#include "HarbingerParams.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <memory>
#include <vector>

namespace hrb
{
    using sk::Pan;
    using sk::Bus;
    using sk::clampd;

    enum Layer { LNoise, LShep, LRev, LPulse, LSub, LScrape, LInhale, LBoom, LCrack, LBody, LTail, LOwn, LSyn0, LSyn1, LSyn2, LSyn3, kLayers };
    inline const char* const kLayerNames[kLayers] = { "Noise sweep", "Shepard rise", "Reverse swell", "Pulses", "Sub swell", "Scrape",
                                                      "Inhale", "Boom", "Crack", "Body", "Tail", "Own sound", "Synth A", "Synth B", "Synth C", "Synth D" };

    struct CharDef
    {
        double noise, shep, rev, pulse, sub, scrape;        // build mix
        double boom, crack, body, tail;                     // hit mix
        double nLo, nHi, qLo, qHi;                          // noise sweep: cutoff and Q range
        double sBase, sClimb, sNarrow, sSaw, sPartner;      // Shepard: base Hz, octaves climbed, bell, edge, partner ratio (0 none)
        int pKind; double pR0, pR1, pF;                     // pulses: kind, start / end rate (Hz), pitch
        int bKind; double bF0;                              // body: stone, metal, drum, glass
        double boomF0, boomF1, boomDecay;                   // boom: start / end Hz, length scale
        double revHp, revRt, revDamp;                       // reverse swell: exciter colour (negative: dark), RT, damping
        double tailDamp, tailSize, orbit;                   // tail damping / size, orbit speed scale
    };

    inline const CharDef kChars[6] =
    {
        // Cinematic
        { .8, .55, .7, .35, .8, .3,   1.0, .8, .8, .9,   200, 9000, 1.2, 5,   110, 4, .35, .5, 1.4983,   0, .8, 18, 90,   0, 70,   80, 32, 1.0,   2500, .75, 9000,   6500, 1.4, 1.0 },
        // Horror
        { .5, .8, .6, .45, .9, .9,   1.0, .5, .7, 1.0,   100, 4500, 2, 8,   90, 3, .4, .8, 1.0595,   3, .5, 10, 160,   1, 90,   70, 28, 1.1,   -500, .8, 5000,   4500, 1.7, .8 },
        // Fantasy
        { .5, .9, .8, .2, .5, .15,   .7, .6, .8, 1.0,   400, 12000, 1.5, 5,   196, 5, .3, .3, 1.5,   2, .6, 12, 0,   3, 220,   70, 38, .8,   4000, .8, 12000,   9000, 1.6, .9 },
        // Sci-fi
        { .9, .7, .3, .8, .6, .5,   .8, 1.0, .5, .7,   250, 14000, 2, 14,   220, 5, .5, .9, 0,   1, 2, 40, 0,   1, 180,   90, 40, .7,   5000, .6, 11000,   8000, 1.2, 1.8 },
        // Epic Drums
        { .3, .2, .4, 1.0, .7, .1,   1.0, 1.0, 1.0, .8,   200, 7000, 1, 3,   82, 3, .3, .4, 1.5,   0, 1.5, 14, 75,   2, 55,   70, 30, 1.1,   1800, .7, 7000,   5500, 1.5, .7 },
        // Bass Drop
        { .4, .35, .3, .15, 1.0, .1,   1.4, .35, .35, .5,   120, 6000, 1, 4,   55, 3, .3, .6, 1.5,   0, 1, 10, 70,   0, 60,   85, 26, 1.5,   1500, .6, 6000,   4000, 1.0, .6 },
    };

    //==========================================================================
    // Editable routes (1.1). Motion 0 (Auto) is the composed behaviour and is never touched; any other
    // motion steers the layer between its Start and End handles. Angles in radians (0 = ahead, + = right),
    // distance 0..1 (1 = out in the speakers, towards 0 it fills the room), width 0..1.
    enum Motion { mAuto, mStatic, mOrbitCw, mOrbitCcw, mConverge, mDiverge, mFrontToBack, mBackToFront };

    struct RouteSpec { int motion = 0; double sAz = 0.0, eAz = 0.0, sD = 1.0, eD = 1.0, width = 1.0; };
    struct Routes
    {
        RouteSpec r[kRoutes];
        double subW = 1.0, boomW = 1.0;
        bool custom (int i) const { return r[i].motion != 0; }
    };

    // how far apart a route's voices sit at 100 % width (radians)
    inline constexpr double kRouteSpan[kRoutes] = { 3.1416, 2.6, 1.75, 2.1, 1.05, 1.05, 1.6, 2.6 };
    // which way the path eases: build layers speed up as the hit nears, hit layers settle
    inline constexpr bool kRouteDecel[kRoutes] = { false, false, false, false, false, true, true, true };
    // what dragging a handle turns an Auto route into (the closest custom match to the composed behaviour)
    inline constexpr int kRoutePromote[kRoutes] = { mOrbitCw, mConverge, mConverge, mStatic, mOrbitCw, mStatic, mStatic, mDiverge };

    inline Routes routesFromParams (const float* p)
    {
        Routes R;
        const double d2r = 3.14159265358979323846 / 180.0;
        for (int r = 0; r < kRoutes; ++r)
        {
            RouteSpec& s = R.r[r];
            s.motion = std::max (0, std::min (7, (int) std::lround (p[routeParam (r, fMotion)])));
            s.sAz = clampd (p[routeParam (r, fStartAz)], -180.0, 180.0) * d2r;
            s.eAz = clampd (p[routeParam (r, fEndAz)], -180.0, 180.0) * d2r;
            s.sD = clampd (p[routeParam (r, fStartDist)] * 0.01, 0.0, 1.0);
            s.eD = clampd (p[routeParam (r, fEndDist)] * 0.01, 0.0, 1.0);
            s.width = clampd (p[routeParam (r, fWidth)] * 0.01, 0.0, 1.0);
        }
        R.subW = clampd (p[pSubWidth] * 0.01, 0.0, 1.0);
        R.boomW = clampd (p[pBoomWidth] * 0.01, 0.0, 1.0);
        return R;
    }

    // where a route's centre is at progress u (0..1): az, distance, and how open its voices still are (0..1)
    struct RoutePt { double az = 0.0, dist = 1.0, open = 1.0; };

    inline RoutePt routeAt (const RouteSpec& R, int motion, double u, bool decel)
    {
        const double pi = 3.14159265358979323846, twoPi = 2.0 * pi;
        u = clampd (u, 0.0, 1.0);
        const double slow = decel ? 1.0 - std::pow (1.0 - u, 1.6) : std::pow (u, 1.6);
        const double e = motion == mBackToFront ? 1.0 - std::pow (1.0 - u, 1.6) : (motion == mFrontToBack ? std::pow (u, 1.6) : slow);
        auto wrap01 = [&] (double a) { a = std::fmod (a, twoPi); if (a < 0.0) a += twoPi; return a; };
        RoutePt p;
        p.dist = R.sD + (R.eD - R.sD) * e;
        switch (motion)
        {
            case mStatic: p.az = R.sAz; p.dist = R.sD; break;
            case mOrbitCw:  { double sw = wrap01 (R.eAz - R.sAz); if (sw < 0.02) sw = twoPi; p.az = R.sAz + sw * e; break; }
            case mOrbitCcw: { double sw = wrap01 (R.sAz - R.eAz); if (sw < 0.02) sw = twoPi; p.az = R.sAz - sw * e; break; }
            default:
            {
                const double x = R.sD * std::sin (R.sAz) + (R.eD * std::sin (R.eAz) - R.sD * std::sin (R.sAz)) * e;
                const double y = R.sD * std::cos (R.sAz) + (R.eD * std::cos (R.eAz) - R.sD * std::cos (R.sAz)) * e;
                p.dist = std::min (1.0, std::sqrt (x * x + y * y));
                p.az = p.dist > 1.0e-6 ? std::atan2 (x, y) : R.sAz;
                if (motion == mConverge) p.open = 1.0 - e;
                else if (motion == mDiverge) p.open = e;
                break;
            }
        }
        return p;
    }

    // one voice of route r at progress u; offset (-1..1) says where it sits among the layer's voices
    inline RoutePt routeVoice (const RouteSpec& R, int motion, int r, double u, double offset, double spanScale)
    {
        RoutePt pt = routeAt (R, motion, u, kRouteDecel[r]);
        pt.az = sk::wrapPi (pt.az + offset * pt.open * R.width * kRouteSpan[r] * spanScale);
        return pt;
    }

    //==========================================================================
    // Everything a render depends on, from the parameters.
    // mixer layer (0..13, see kMixNames) -> engine layer
    inline constexpr int kMixToLayer[kMixLayers] = { LNoise, LShep, LPulse, LRev, LSub, LScrape, LBoom, LCrack, LBody, LTail, LSyn0, LSyn1, LSyn2, LSyn3 };

    struct Spec
    {
        // per engine layer: 0 = silent (muted, or not soloed while something is), else the Level as a linear gain.
        // Inhale (the gap's wash) and Own sound are not on the mixer: they sound unless a solo is on.
        double mix[kLayers];
        Spec() { for (auto& m : mix) m = 1.0; }
        Routes routes;
        double lengthSec = 8.0, gapSec = 0.35, tailSec = 4.0;
        double intensity = 0.75, bright = 0.0, weight = 0.6, spread = 1.0, ownMix = 0.7;
        double lfeAmt = 0.5;
        int character = 0;
        unsigned int seed = 1;
        // the Synth layers: your own sound design in the render
        struct Syn { int source = 0, when = 0, filter = 1; double level = 0.3, cut1 = 300, cut2 = 6000, res = 0.25, p1 = 110, p2 = 440, angle = 0, time = 1.5; };
        Syn syn[kSynths];
    };

    // bpm: the host tempo (for Length in bars)
    inline Spec specFromParams (const float* p, double bpm, unsigned int seed, double lfeAmt)
    {
        Spec s;
        s.character = std::max (0, std::min (5, (int) std::lround (p[pCharacter])));
        if (p[pLenMode] > 0.5f) s.lengthSec = std::round (p[pBars]) * 4.0 * 60.0 / std::max (20.0, std::min (400.0, bpm));
        else s.lengthSec = p[pSeconds];
        s.lengthSec = clampd (s.lengthSec, 0.5, 30.0);
        s.gapSec = clampd (p[pGap], 0.0, 1.5);
        s.gapSec = std::min (s.gapSec, s.lengthSec * 0.6);
        s.tailSec = clampd (p[pTail], 0.5, 12.0);
        s.intensity = clampd (p[pIntensity] * 0.01, 0.0, 1.0);
        s.bright = clampd (p[pBright] * 0.01, -1.0, 1.0);
        s.weight = clampd (p[pWeight] * 0.01, 0.0, 1.0);
        s.spread = clampd (p[pSpread] * 0.01, 0.0, 1.0);
        s.ownMix = clampd (p[pOwn] * 0.01, 0.0, 1.0);
        s.routes = routesFromParams (p);
        for (int k = 0; k < kSynths; ++k)
        {
            auto& y = s.syn[k];
            auto f = [&] (int field) { return (double) p[synParam (k, field)]; };
            y.source = std::max (0, std::min (4, (int) std::lround (f (sfSource))));
            y.when = f (sfWhen) > 0.5 ? 1 : 0;
            y.level = sk::dbToLin (f (sfLevel)) * 0.5;
            y.filter = std::max (0, std::min (3, (int) std::lround (f (sfFilter))));
            y.cut1 = clampd (f (sfCut1), 40.0, 16000.0); y.cut2 = clampd (f (sfCut2), 40.0, 16000.0);
            y.res = clampd (f (sfRes) * 0.01, 0.0, 1.0);
            y.p1 = clampd (f (sfPitch1), 20.0, 2000.0); y.p2 = clampd (f (sfPitch2), 20.0, 2000.0);
            y.angle = f (sfAngle) * 3.14159265358979 / 180.0;
            y.time = clampd (f (sfTime), 0.1, 8.0);
        }
        // mixer: Mute / Solo / Level
        const bool anySolo = mixAnySolo (p);
        if (anySolo) { s.mix[LInhale] = 0.0; s.mix[LOwn] = 0.0; }
        for (int l = 0; l < kMixLayers; ++l)
            s.mix[kMixToLayer[l]] = mixAudible (p, l) ? sk::dbToLin (clampd (p[mixParam (l, mxLevel)], kMixLevelLo, kMixLevelHi)) : 0.0;
        s.lfeAmt = lfeAmt;
        s.seed = seed;
        return s;
    }

    //==========================================================================
    class Core
    {
    public:
        static constexpr int kCtl = 32;
        static constexpr double kRevMaxSec = 4.0;
        static constexpr int kPulseVoices = 10, kShepV = 6, kModes = 10;

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            gK = 1.0 - std::exp (-1.0 / (0.01 * sr));
            for (int l = 0; l < kLayers; ++l) gT[l] = gS[l] = 1.0;
            spatial.prepare (sr);
            spatial.setLfe (0.0);
            revCap = (int) (kRevMaxSec * sr) + 16;
            revPlay.assign ((size_t) (8 * revCap), 0.0f);
            revPrep.assign ((size_t) (8 * revCap), 0.0f);
            fdnT.prepare (sr, 2.5, 99u);
            fdnR.prepare (sr, 2.5, 77u);
            lfeA.lowpass (sr, 100.0, 0.7071); lfeB.lowpass (sr, 100.0, 0.7071);
            sendHp.highpass (sr, 140.0, 0.7071);
            stop();
            classify();
        }

        void setMode (sk::OutMode m)
        {
            if (m == spatial.mode()) return;
            spatial.setMode (m);
            active = false;
            classify();
        }
        sk::OutMode mode() const { return spatial.mode(); }
        int channels() const { return spatial.channels(); }
        int outputs() const { return spatial.outputs(); }
        double azimuth (int v) const { return spatial.azimuth (v); }

        //======================================================================
        // The reverse swell is rendered offline from the hit's own tail. beginPrep /
        // stepPrep build it in slices (live); the file render runs it to the end.
        static unsigned int prepKey (const Spec& s, double lenSecEff)
        {
            unsigned int h = 2166136261u;
            auto mix = [&h] (double v) { const long long q = (long long) std::llround (v * 1000.0); h = (h ^ (unsigned int) (q & 0xffffffff)) * 16777619u; h = (h ^ (unsigned int) (q >> 32)) * 16777619u; };
            mix (s.character); mix (lenSecEff); mix (s.gapSec); mix (s.bright); mix (s.seed); mix (s.weight);
            return h;
        }

        void beginPrep (const Spec& s)
        {
            pSpec = s;
            pKey = prepKey (s, s.lengthSec);
            const int Lb = std::max (1, (int) std::lround ((s.lengthSec - s.gapSec) * sr));
            pR = std::max (2048, std::min (Lb, (int) (kRevMaxSec * sr)));
            pPos = 0;
            const CharDef& c = kChars[s.character];
            const double rt = std::max (0.25, pR / sr * 0.72);
            fdnR.prepare (sr, 2.5, 77u + s.seed % 1000u);
            fdnR.set (1.5, rt, clampd (c.revDamp * std::pow (2.0, s.bright * 0.5), 1500.0, 16000.0), 1.0);
            fdnR.setDiffusion (0.6);
            pRng.seed (s.seed * 7919u + 13u);
            // exciter: a noise burst (cymbal bright, or a dark rumble) with a low thump
            pEx.reset();
            if (c.revHp > 0) pEx.highpass (sr, c.revHp * std::pow (2.0, s.bright * 0.6), 0.7071);
            else pEx.lowpass (sr, -c.revHp * std::pow (2.0, s.bright * 0.6), 0.7071);
            pTh = 0.0;
            pPrepKeyReady = false;
            pBusy = true;
        }

        // about 'samples' samples of the pre-render; true when done
        bool stepPrep (int samples)
        {
            if (! pBusy) return true;
            const CharDef& c = kChars[pSpec.character];
            const int stop = std::min (pR, pPos + samples);
            for (; pPos < stop; ++pPos)
            {
                double x = 0.0;
                const double t = pPos / sr;
                if (t < 0.04) x += pEx.process (pRng.bip()) * (1.0 - t / 0.04) * 1.6;
                else pEx.process (0.0);
                x += std::sin (sk::twoPi * (60.0 + 40.0 * std::exp (-t * 30.0)) * t) * std::exp (-t / 0.12) * 0.7 * (0.4 + pSpec.weight);
                (void) c;
                double o[8], l, r;
                fdnR.processMulti (x * 0.5, o, l, r);
                for (int k = 0; k < 8; ++k) revPrep[(size_t) (k * revCap + pPos)] = (float) o[k];
            }
            if (pPos >= pR)
            {
                double pk = 1.0e-9;
                for (int k = 0; k < 8; ++k)
                {
                    float* b = revPrep.data() + (size_t) k * revCap;
                    std::reverse (b, b + pR);
                    for (int i = 0; i < pR; ++i) pk = std::max (pk, (double) std::abs (b[i]));
                }
                const float g = (float) (0.9 / pk);
                for (int k = 0; k < 8; ++k)
                {
                    float* b = revPrep.data() + (size_t) k * revCap;
                    for (int i = 0; i < pR; ++i) b[i] *= g;
                    // the last few ms stay: that is the hit's own onset reversed
                }
                pBusy = false;
                pPrepKeyReady = true;
                pReadyKey = pKey;
                pReadyR = pR;
            }
            return ! pBusy;
        }
        void runPrep (const Spec& s) { beginPrep (s); while (! stepPrep (1 << 20)) {} }
        bool prepBusy() const { return pBusy; }
        float prepProgress() const { return pBusy ? (float) pPos / (float) std::max (1, pR) : 1.0f; }
        bool prepReadyFor (const Spec& s) const { return pPrepKeyReady && pReadyKey == prepKey (s, s.lengthSec); }

        //======================================================================
        // Start a render. Needs prepReadyFor (spec). own: mono samples at sr (or null).
        bool start (const Spec& s, const float* own, int ownLength, float ownPeak)
        {
            if (! prepReadyFor (s)) return false;
            std::swap (revPlay, revPrep);
            pPrepKeyReady = false;
            revR = pReadyR;

            sp = s;
            for (int k = 0; k < kSynths; ++k) { syn[k].ph = 0.0; syn[k].ic1 = syn[k].ic2 = 0.0; syn[k].pos = 0.0; syn[k].rng.seed (s.seed * 31u + (unsigned) k * 7919u + 5u); }
            ch = &kChars[s.character];
            const CharDef& c = *ch;
            L = std::max (8, (int) std::lround (s.lengthSec * sr));
            G = (int) std::lround (s.gapSec * sr);
            Lb = std::max (1, L - G);
            H = L;
            tailN = std::max (1, (int) std::lround (s.tailSec * sr));
            Ntot = H + tailN;
            fadeD = G > 0 ? std::max (16, std::min (G / 4, (int) (0.04 * sr))) : std::max (16, (int) (0.003 * sr));
            revStart = Lb - revR;
            n = 0; ctl = 0;
            bf = std::pow (2.0, s.bright);
            iG = 0.45 + 0.75 * s.intensity;
            hg = 0.55 + 0.6 * s.intensity;
            sprd = s.spread;
            lfeGain = 0.4 + 1.2 * s.lfeAmt;
            for (int r = 0; r < kRoutes; ++r) { rc[r] = s.routes.custom (r); wA[r] = s.routes.r[r].width; }
            for (auto& w : revW) w = 0.0;
            for (auto& w : tailW) w = 0.0;

            Rng seedR; seedR.seed (s.seed * 2654435761u + 17u);
            for (auto& r : rN) r.seed (seedR.next());
            rP.seed (seedR.next()); rSc.seed (seedR.next()); rBody.seed (seedR.next()); rStr.seed (seedR.next());
            for (auto& r : rIn) r.seed (seedR.next());
            for (auto& r : rCr) r.seed (seedR.next());
            for (auto& r : rPr) r.seed (seedR.next());

            // noise sweep
            for (auto& f : svf) f.reset();
            orbPh = seedR.uni() * sk::twoPi;
            for (auto& p : curN) p = Pan(); for (auto& p : tgtN) p = Pan();
            snapN = true;
            // Shepard
            for (int k = 0; k < 2 * kShepV; ++k) { shPh[k] = seedR.uni(); shAmp[k] = 0.0; shAmpT[k] = 0.0; shF[k] = 100.0; curS[k] = Pan(); tgtS[k] = Pan(); }
            snapS = true;
            // pulses
            for (auto& v : pv) v.on = false;
            pPhase = 0.9; pCount = 0;
            // scrape
            const double sr6[4] = { 1.0, 2.32, 3.97, 6.11 };
            for (int i = 0; i < 4; ++i) { scRatio[i] = sr6[i]; scRes[i].reset(); }
            scPh = seedR.uni() * 6.28; scDrift.set (sr / kCtl, 0.8); scDrift.v = 0.5; scDrift.target = 0.5; scDrift.timer = 0.0;
            scMod = 0.0; curSc = Pan(); tgtSc = Pan(); snapSc = true;
            // sub
            subPh = 0.0;
            placeFront (panSubL, panSubR, s.routes.subW);
            placeFront (panBoomL, panBoomR, s.routes.boomW);
            // inhale
            for (auto& l : lpIn) l.s = 0.0; for (auto& l : lpIn) l.c = sk::lpCoef (1800.0 * bf, sr);
            // hit
            boomPh = 0.0; boomA = 0.0; boomAtt = 1.0;
            boomF = c.boomF0 * std::pow (2.0, -0.35 * s.weight); boomFEnd = c.boomF1 * std::pow (2.0, -0.25 * s.weight);
            boomFDecay = std::exp (-1.0 / ((0.06 + 0.09 * s.weight) * sr));
            boomADecay = std::exp (-1.0 / ((0.28 + 0.9 * s.weight) * c.boomDecay * sr));
            boomAmp = 1.0;
            crackE1 = 1.0; crackE2 = 1.0; crackD1 = std::exp (-1.0 / ((0.007 + 0.006 * (1 - bf * 0.3 + 0.3)) * sr));
            crackD2 = std::exp (-1.0 / (0.055 * sr)); presE = 1.0; presD = std::exp (-1.0 / (0.09 * sr));
            for (auto& l : lpCr) { l.s = 0.0; l.c = sk::lpCoef (1800.0 * bf, sr); }
            for (auto& l : lpPr) { l.s = 0.0; l.c = sk::lpCoef (380.0, sr); }
            buildBody (s);
            // tail
            fdnT.prepare (sr, 2.5, 99u + s.seed % 1000u);
            fdnT.set (c.tailSize * (0.8 + 0.3 * std::min (1.0, s.tailSec / 6.0)), std::max (0.3, s.tailSec * 0.85), clampd (c.tailDamp * std::pow (2.0, s.bright * 0.7), 1500.0, 18000.0), 1.0);
            fdnT.setDiffusion (0.55);
            sendHp.reset();
            tailG = c.tail * (0.5 + 0.5 * s.intensity) * 0.9;
            // own sound
            ownP = own; ownN = own != nullptr ? ownLength : 0;
            ownG = ownN > 0 ? s.ownMix * std::min(4.0, 0.7 / std::max (0.05, (double) ownPeak)) * 0.8 : 0.0;
            spatial.place (panOwn, 0.0, 0.0, 1.0, 1.0);
            ownPk = ownPeak;
            for (int k = 0; k < kSynths; ++k) placeAz (syn[k].pan, s.syn[k].angle);
            lfeA.reset(); lfeB.reset(); lfeAcc = 0.0;
            for (auto& a : lv) for (auto& x : a) x = 0.0;
            setMix (s, true);
            active = true;
            return true;
        }

        // Mute / Solo / Level: the gain of each layer. Silences the layer's output only (every random draw and every
        // filter still runs), so the other layers are bit-identical with and without it. Live changes glide (10 ms).
        void setMix (const Spec& s, bool snapNow)
        {
            for (int l = 0; l < kLayers; ++l) { gT[l] = s.mix[l]; if (snapNow) gS[l] = gT[l]; }
        }

        void stop() { active = false; }
        bool running() const { return active; }
        int position() const { return n; }
        int total() const { return Ntot; }
        int hitSample() const { return H; }
        int gapSamples() const { return G; }
        int buildSamples() const { return Lb; }
        unsigned int layerMask = ~0u;      // tests: which layers are heard

        // view: per layer, per virtual channel, a decaying peak
        void layerLevels (float out[kLayers][sk::MaxV]) const
        {
            for (int l = 0; l < kLayers; ++l) for (int v = 0; v < sk::MaxV; ++v) out[l][v] = (float) lv[l][v];
        }
        int phaseNow() const { return ! active ? 0 : (n < Lb ? 0 : (n < H ? 1 : (n < H + (int) (0.25 * sr) ? 2 : 3))); }

        //======================================================================
        inline void process (double* out)
        {
            for (int i = 0; i < sk::MaxOut; ++i) out[i] = 0.0;
            if (! active) return;
            if (--ctl <= 0) { ctl = kCtl; control(); }
            const int i = n;
            for (int l = 0; l < kLayers; ++l)
                if (gS[l] != gT[l]) { gS[l] += (gT[l] - gS[l]) * gK; if (std::abs (gT[l] - gS[l]) < 1.0e-5) gS[l] = gT[l]; }
            spatial.begin (bus);
            lfeAcc = 0.0;
            double gate = 0.0;
            if (i < Lb) gate = 1.0;
            else if (i < Lb + fadeD) { const double x = 1.0 - (double) (i - Lb) / fadeD; gate = x * x * (3.0 - 2.0 * x); }
            if (gate > 0.0) build (i, gate);
            if (G >= (int) (0.02 * sr) && i >= Lb + fadeD && i < H) inhale (i);
            if (i >= H) hit (i - H);
            spatial.render (bus, out);
            if (outputs() > 2 && ! spatial.binaural())
                out[3] = lfeB.process (lfeA.process (lfeAcc)) * lfeGain;
            double fade = 1.0;
            const int fadeN = std::max (64, (int) (0.1 * tailN));
            if (i >= Ntot - fadeN) { const double x = (double) (Ntot - i) / fadeN; fade = x * x * (3.0 - 2.0 * x); }
            for (int c = 0; c < outputs(); ++c) out[c] *= fade;
            if (++n >= Ntot) active = false;
        }

    private:
        using Rng = sk::Rng;

        struct PulseVoice
        {
            bool on = false; int kind = 0;
            double ph = 0, ph2 = 0, f = 100, fEnd = 100, fStep = 1, f2 = 200, env = 1, envStep = 1, amp = 1, hp = 0, age = 0;
            Pan pan;
        };

        void classify()
        {
            for (int v = 0; v < sk::MaxV; ++v)
            {
                const double a = std::abs (spatial.azimuth (v));
                cls[v] = spatial.stereo() ? 0 : (a < 0.8 ? 0 : (a < 2.0 ? 1 : 2));
                isCtr[v] = ! spatial.stereo() && a < 0.01;
                const double sa = std::sin (spatial.azimuth (v));
                sideSign[v] = sa >= 0 ? 1 : -1;
            }
            // the "whole room" pan a route blends towards as its distance drops
            diffuse = Pan();
            int k = 0;
            const int nvv = spatial.channels();
            for (int v = 0; v < nvv; ++v) if (! isCtr[v]) ++k;
            for (int v = 0; v < nvv; ++v) diffuse.g[v] = isCtr[v] || k == 0 ? 0.0 : 1.0 / std::sqrt ((double) k);
        }

        inline void add (int layer, double s, const Pan& p)
        {
            if (! ((layerMask >> layer) & 1u) || gS[layer] <= 0.0) return;
            s *= gS[layer];
            const int nv = bus.n;
            for (int i = 0; i < nv; ++i)
            {
                const double x = s * p.g[i];
                bus.v[i] += x;
                const double a = std::abs (x);
                if (a > lv[layer][i]) lv[layer][i] = a;
            }
        }
        inline void addV (int layer, int v, double x)
        {
            if (! ((layerMask >> layer) & 1u) || gS[layer] <= 0.0) return;
            x *= gS[layer];
            bus.v[v] += x;
            const double a = std::abs (x);
            if (a > lv[layer][v]) lv[layer][v] = a;
        }

        // the sub and the boom: front left / right, narrowed towards the centre by Width (100 % = as composed)
        void placeFront (Pan& l, Pan& r, double w)
        {
            const double x = w < 0.9999 ? 0.5 * (1.0 - w) : 0.0;
            spatial.place (l, -0.5236 * w, 0.0, 1.0, x);
            spatial.place (r, 0.5236 * w, 0.0, x, 1.0);
        }

        inline void placeAz (Pan& p, double az) { spatial.placePan (p, az, 0.0, clampd (std::sin (az), -1.0, 1.0)); }

        // ---- editable routes ----
        // towards the middle a point turns into a wide spread around you
        inline void applyDist (Pan& p, double d) const
        {
            if (d >= 0.999) return;
            d = std::max (0.0, d);
            // (never fully flat: a signal fed equally to every speaker would be one glued signal in all of them)
            const double b = 0.7 * std::sqrt (1.0 - d), a = std::sqrt (1.0 - b * b);
            for (int i = 0; i < sk::MaxV; ++i) p.g[i] = a * p.g[i] + b * diffuse.g[i];
        }

        // one voice of a route at progress u; offset (-1..1) says where it sits among the layer's voices
        inline void routedPan (Pan& p, int r, double u, double offset, double spanScale)
        {
            const RouteSpec& R = sp.routes.r[r];
            const RoutePt pt = routeVoice (R, R.motion, r, u, offset, spanScale);
            placeAz (p, pt.az);
            applyDist (p, pt.dist);
        }

        // per-speaker weights for a layer that is spread over the speakers (reverse swell, crack, tail):
        // lobes at the route's voices, scaled to carry the same power as the composed weights in 'ref'
        // (ref and out may be the same array)
        void lobeWeights (int r, double u, double spanScale, const double* ref, double* out, int nv)
        {
            const RouteSpec& R = sp.routes.r[r];
            const RoutePt pt = routeAt (R, R.motion, u, kRouteDecel[r]);
            const double span = pt.open * R.width * kRouteSpan[r] * spanScale;
            double ss = 0.0, rr = 0.0;
            for (int v = 0; v < nv; ++v)
            {
                const double az = spatial.stereo() ? (v == 0 ? -0.5236 : 0.5236) : spatial.azimuth (v);
                auto lobe = [&] (double c) { const double d = sk::wrapPi (az - c) / 0.7; return std::exp (-d * d); };
                double w = span > 0.05 ? std::max (lobe (pt.az + span), lobe (pt.az - span)) : lobe (pt.az);
                w = 0.1 + 0.9 * w;
                w = pt.dist * w + (1.0 - pt.dist) * 0.55;
                rr += ref[v] * ref[v];
                out[v] = w;
                ss += w * w;
            }
            const double k = ss > 1.0e-9 ? std::sqrt (rr / ss) : 0.0;
            for (int v = 0; v < nv; ++v) out[v] *= k;
        }

        void updateCrack (double u)
        {
            const int nv = spatial.channels();
            double ref[sk::MaxV] = {};
            for (int v = 0; v < nv; ++v) ref[v] = cls[v] == 0 ? (isCtr[v] ? 1.0 : 0.85) : 0.0;
            lobeWeights (rtCrack, u, 0.15 + 0.85 * sprd, ref, crackW, nv);
        }

        void updateBody (double u, bool snap)
        {
            const RouteSpec& R = sp.routes.r[rtBody];
            const RoutePt pt = routeAt (R, R.motion, u, kRouteDecel[rtBody]);
            const int nv = spatial.channels();
            for (int m = 0; m < kModes; ++m)
            {
                placeAz (bodyTgt[m], sk::wrapPi (pt.az + bodyOff[m] * pt.open * R.width * kRouteSpan[rtBody] * (0.3 + 0.7 * sprd)));
                applyDist (bodyTgt[m], pt.dist);
                if (snap) bodyCur[m] = bodyTgt[m];
            }
            (void) nv;
        }

        //======================================================================
        void control()
        {
            const int nv = bus.n > 0 ? bus.n : spatial.channels();
            for (int l = 0; l < kLayers; ++l) for (int v = 0; v < sk::MaxV; ++v) lv[l][v] *= 0.9;
            const CharDef& c = *ch;
            const double u = clampd ((double) n / Lb, 0.0, 1.0);
            const double spr = 0.15 + 0.85 * sprd;

            // ---- noise sweep: two sources orbit, the orbit tightens and converges on the front
            {
                const double orbF = (0.10 + 3.2 * std::pow (u, 2.2)) * c.orbit;
                orbPh += sk::twoPi * orbF * kCtl / sr;
                const double r = std::max (0.05, (1.0 - std::pow (u, 2.2)) * spr);
                const double k = 1.6 * (1.0 - r);
                for (int s = 0; s < 2; ++s)
                {
                    if (rc[rtNoise]) { routedPan (tgtN[s], rtNoise, u, s == 0 ? -1.0 : 1.0, spr); continue; }
                    const double ph = orbPh + s * sk::pi;
                    const double az = std::atan2 (r * wA[rtNoise] * std::sin (ph), k + r * wA[rtNoise] * std::cos (ph) + 1.0e-6);
                    placeAz (tgtN[s], az);
                }
                const double fc = c.nLo * std::pow (c.nHi / c.nLo, std::pow (u, 1.6)) * std::pow (2.0, 0.0);
                const double q = c.qLo + (c.qHi - c.qLo) * std::pow (u, 1.3);
                nG = sk::shep::Svf::gOf (fc, sr);
                nK = 1.0 / q;
                nComp = std::min (30.0, std::sqrt (sr * q / (sk::pi * std::max (50.0, fc))));
                nEnv = (0.03 + 0.97 * std::pow (u, 2.0)) * c.noise * iG * 0.12;
                if (snapN) { curN[0] = tgtN[0]; curN[1] = tgtN[1]; snapN = false; }
            }
            // ---- Shepard rise: wide in the surrounds / rears, narrowing to the front
            {
                const double U = c.sClimb * std::pow (u, 1.35);
                sk::shep::Voice vv[kShepV];
                sk::shep::layout (U, kShepV, c.sNarrow, 0.0, vv);
                const double w = std::pow (1.0 - u, 1.3) * spr * wA[rtShep];
                const double lvl = (0.15 + 0.85 * std::pow (u, 1.1)) * c.shep * iG * 0.30;
                for (int k = 0; k < kShepV; ++k)
                {
                    const double f = c.sBase * std::pow (2.0, vv[k].oct);
                    const double side = (k & 1) ? 1.0 : -1.0;
                    const double widthK = w * (0.6 + 0.4 * (double) (k % 3) / 2.0);
                    const double az = side * (0.25 + (2.75 - 0.25) * widthK);
                    const double off = side * (0.6 + 0.4 * (double) (k % 3) / 2.0);
                    shF[k] = f; shAmpT[k] = vv[k].amp * lvl;
                    if (rc[rtShep]) routedPan (tgtS[k], rtShep, u, off, spr); else placeAz (tgtS[k], az);
                    if (c.sPartner > 0.0)
                    {
                        shF[k + kShepV] = f * c.sPartner; shAmpT[k + kShepV] = vv[k].amp * lvl * 0.6;
                        if (rc[rtShep]) routedPan (tgtS[k + kShepV], rtShep, u, -off * (0.8 + 0.2 * std::sin (u * 3.0 + k)), spr);
                        else placeAz (tgtS[k + kShepV], -az * (0.8 + 0.2 * std::sin (u * 3.0 + k)));
                    }
                    else shAmpT[k + kShepV] = 0.0;
                }
                if (snapS) { for (int k = 0; k < 2 * kShepV; ++k) curS[k] = tgtS[k]; snapS = false; }
            }
            // ---- reverse swell envelope, pulses' rate
            {
                const double j = (double) (n - revStart);
                revEnv = (j > 0 && revR > 0) ? std::pow (clampd (j / revR, 0.0, 1.0), 1.1) * c.rev * iG * 1.5 : 0.0;
                if (n < revStart) revEnv = 0.0;
                // speaker weights: sides and rears carry it, the front keeps a little (Spread widens)
                for (int v = 0; v < nv; ++v)
                {
                    double w = cls[v] == 0 ? 0.30 : (cls[v] == 1 ? 1.0 : 0.95);
                    if (isCtr[v]) w = 0.12;
                    w = 0.35 + (w - 0.35) * sprd;
                    if (cls[v] == 0 && ! isCtr[v]) w = 0.45 - 0.15 * sprd;
                    if (cls[v] != 0 && ! isCtr[v]) w *= wA[rtRev];
                    revW[v] = w;
                }
                if (rc[rtRev])
                {
                    double ref[sk::MaxV];
                    for (int v = 0; v < nv; ++v) ref[v] = spatial.stereo() ? 1.0 : revW[v];
                    lobeWeights (rtRev, revR > 0 ? clampd ((double) (n - revStart) / revR, 0.0, 1.0) : 0.0, spr, ref, revW, nv);
                }
                pRate = c.pR0 * std::pow (c.pR1 * (0.7 + 0.6 * sprd) / c.pR0, std::pow (u, 1.1));
                pGain = (0.25 + 0.75 * std::pow (u, 1.3)) * c.pulse * iG * 1.0 / (1.0 + pRate * 0.04);
            }
            // ---- scrape
            {
                const double rate = 1.0 + 11.0 * std::pow (u, 1.8);
                scPh += sk::twoPi * rate * kCtl / sr;
                const double d = scDrift.process (rSc, 1);
                const double m = std::max (0.0, std::sin (scPh)); scMod = m * m * (0.35 + 0.65 * d);
                const double f = 700.0 * std::pow (3.2, u) * bf;
                for (int i = 0; i < 4; ++i) scRes[i].set (sr, f * scRatio[i], 0.09, 0.5 / (2.0 * (1.0 - std::exp (-6.9078 / (0.09 * sr)))) * (i == 0 ? 0.04 : 0.025));
                const double az = 1.9 * std::sin (scPh * 0.37 + 1.0) * (1.0 - 0.6 * u) * (0.2 + 0.8 * sprd) * wA[rtScrape];
                if (rc[rtScrape]) routedPan (tgtSc, rtScrape, u, std::sin (scPh * 0.37 + 1.0), spr); else placeAz (tgtSc, az);
                scG = std::pow (u, 1.5) * c.scrape * iG * 1.5;
                if (snapSc) { curSc = tgtSc; snapSc = false; }
            }
            // ---- sub swell
            subF = 32.0 + 22.0 * std::pow (u, 1.5);
            subG = std::pow (u, 2.2) * c.sub * iG * 1.0 * 0.55;
            // ---- tail opening
            if (n >= H)
            {
                const double t = (double) (n - H) / sr;
                const double o = clampd (t / (0.15 * sp.tailSec + 0.25), 0.0, 1.0);
                const double open = o * o * (3.0 - 2.0 * o);
                for (int v = 0; v < nv; ++v)
                {
                    double g;
                    if (cls[v] == 0) g = isCtr[v] ? 0.3 : 1.0 + 0.4 * (1.0 - sprd);
                    else g = (0.28 + (1.0 - 0.28) * open * (0.3 + 0.7 * sprd)) * wA[rtTail];
                    tailW[v] = g;
                }
                if (rc[rtTail])
                {
                    double ref[sk::MaxV];
                    for (int v = 0; v < nv; ++v) ref[v] = spatial.stereo() ? 1.0 : tailW[v];
                    lobeWeights (rtTail, clampd (t / std::max (0.1, sp.tailSec), 0.0, 1.0), spr, ref, tailW, nv);
                }
                if (rc[rtCrack]) updateCrack (clampd (t / 0.15, 0.0, 1.0));
                if (rc[rtBody]) updateBody (clampd (t / std::max (0.1, bodyMax), 0.0, 1.0), false);
            }
        }

        //======================================================================
        void build (int i, double gate)
        {
            const CharDef& c = *ch;
            const int nv = bus.n;
            const double kA = 0.006;
            // Synth layers set to Build: they rise to the hit
            {
                const double ub = clampd ((double) i / Lb, 0.0, 1.0);
                for (int k = 0; k < kSynths; ++k)
                    if (sp.syn[k].source > 0 && sp.syn[k].when == 0)
                        add (LSyn0 + k, synSample (k, ub) * sp.syn[k].level * ub * ub * gate * iG, syn[k].pan);
            }
            // noise sweep
            if (nEnv > 0.0)
                for (int s = 0; s < 2; ++s)
                {
                    sk::approach (curN[s], tgtN[s], kA, nv);
                    const double y = svf[s].bp (rN[s].bip(), nG, nK) * nComp * nEnv * gate;
                    add (LNoise, y, curN[s]);
                }
            // Shepard
            for (int k = 0; k < 2 * kShepV; ++k)
            {
                shAmp[k] += (shAmpT[k] - shAmp[k]) * 0.04;
                if (shAmp[k] < 1.0e-5) continue;
                sk::approach (curS[k], tgtS[k], kA, nv);
                shPh[k] += shF[k] / sr; if (shPh[k] >= 1.0) shPh[k] -= 1.0;
                double s = sk::sin01 (shPh[k]);
                if (shF[k] * 3.0 < 0.45 * sr) s += c.sSaw * (0.5 * sk::sin01 (2.0 * shPh[k]) + 0.33 * sk::sin01 (3.0 * shPh[k]));
                add (LShep, s * shAmp[k] * gate, curS[k]);
            }
            // reverse swell
            if (revEnv > 0.0)
            {
                const int j = i - revStart;
                if (j >= 0 && j < revR)
                {
                    double o[8];
                    for (int k = 0; k < 8; ++k) o[k] = revPlay[(size_t) (k * revCap + j)];
                    const double g = revEnv * gate * std::min (1.0, j / (0.02 * sr));
                    if (spatial.stereo())
                    {
                        const double sL = (o[0] - o[2] + o[4] - o[6] + 0.5 * (o[1] - o[7])) * 0.55;
                        const double sR = (o[1] - o[3] + o[5] - o[7] + 0.5 * (o[2] - o[4])) * 0.55;
                        addV (LRev, 0, sL * g * 1.6 * (rc[rtRev] ? revW[0] : 1.0)); addV (LRev, 1, sR * g * 1.6 * (rc[rtRev] ? revW[1] : 1.0));
                    }
                    else
                        for (int v = 0; v < nv; ++v) addV (LRev, v, o[(v * 3 + 1) & 7] * g * revW[v] * 1.1);
                }
            }
            // pulses
            if (pGain > 0.0)
            {
                pPhase += pRate / sr;
                if (pPhase >= 1.0) { pPhase -= 1.0; triggerPulse (clampd ((double) i / Lb, 0.0, 1.0)); }
                for (auto& v : pv)
                    if (v.on) { const double s = pulseSample (v); add (LPulse, s * gate, v.pan); }
            }
            // scrape
            if (scG > 0.0)
            {
                sk::approach (curSc, tgtSc, kA, nv);
                const double x = rSc.bip() * scMod;
                double y = 0.0;
                for (int m = 0; m < 4; ++m) y += scRes[m].process (x);
                add (LScrape, y * scG * gate, curSc);
            }
            // sub swell: front L / R in quadrature + LFE
            if (subG > 0.0)
            {
                subPh += subF / sr; if (subPh >= 1.0) subPh -= 1.0;
                const double s1 = sk::sin01 (subPh), c1 = sk::sin01 (subPh + 0.25);
                const double h2 = 0.3 * sk::sin01 (2.0 * subPh), h2c = 0.3 * sk::sin01 (2.0 * subPh + 0.5);
                add (LSub, (s1 + h2) * subG * gate, panSubL);
                add (LSub, (c1 + h2c) * subG * gate, panSubR);
                if ((layerMask >> LSub) & 1u) lfeAcc += s1 * subG * gate * 1.4 * gS[LSub];
            }
        }

        void triggerPulse (double u)
        {
            const CharDef& c = *ch;
            PulseVoice* v = nullptr;
            for (auto& x : pv) if (! x.on) { v = &x; break; }
            if (v == nullptr) { v = &pv[(size_t) (pCount % kPulseVoices)]; }
            ++pCount;
            *v = PulseVoice();
            v->on = true; v->kind = c.pKind; v->amp = pGain * (0.85 + 0.3 * rP.uni());
            const double side = (pCount & 1) ? 1.0 : -1.0;
            const double az = side * (sk::pi * 0.88 * std::pow (1.0 - u, 1.2) * (0.2 + 0.8 * sprd) + 0.2 * (0.3 + 0.7 * sprd));
            if (rc[rtPulse]) routedPan (v->pan, rtPulse, u, side, 0.15 + 0.85 * sprd);
            else placeAz (v->pan, az * wA[rtPulse]);
            v->env = 1.0;
            switch (v->kind)
            {
                case 0: v->f = c.pF * 2.0 * (0.9 + 0.2 * rP.uni()); v->fEnd = c.pF * (0.9 + 0.2 * rP.uni());
                        v->fStep = std::exp (-1.0 / (0.02 * sr)); v->envStep = std::exp (-1.0 / (0.12 * sr)); break;
                case 1: v->envStep = std::exp (-1.0 / (0.016 * sr)); break;
                case 2: { static const double sc[5] = { 0, 3, 7, 10, 12 };
                          v->f = c.sBase * 2.0 * std::pow (2.0, (sc[rP.below (5)] / 12.0) + u * 1.5); v->envStep = std::exp (-1.0 / (0.07 * sr)); v->fEnd = v->f; v->fStep = 1.0; break; }
                default: v->f = c.pF * (0.9 + 0.2 * rP.uni()); v->f2 = v->f * 1.93; v->envStep = std::exp (-1.0 / (0.06 * sr)); break;
            }
        }

        inline double pulseSample (PulseVoice& v)
        {
            double s = 0.0;
            v.age += 1.0;
            const double att = std::min (1.0, v.age / (0.0004 * sr));
            switch (v.kind)
            {
                case 0:
                    v.f = v.fEnd + (v.f - v.fEnd) * v.fStep;
                    v.ph += v.f / sr; if (v.ph >= 1.0) v.ph -= 1.0;
                    s = sk::sin01 (v.ph) * 1.1 + (v.age < 0.003 * sr ? rP.bip() * 0.5 : 0.0);
                    break;
                case 1: { const double x = rP.bip(); v.hp += (x - v.hp) * 0.25; s = (x - v.hp) * 1.2; break; }
                case 2:
                    v.ph += v.f / sr; if (v.ph >= 1.0) v.ph -= 1.0;
                    s = sk::sin01 (v.ph) + 0.3 * sk::sin01 (2.0 * v.ph);
                    break;
                default:
                    v.ph += v.f / sr; if (v.ph >= 1.0) v.ph -= 1.0;
                    v.ph2 += v.f2 / sr; if (v.ph2 >= 1.0) v.ph2 -= 1.0;
                    s = sk::sin01 (v.ph) * 0.8 + sk::sin01 (v.ph2) * 0.5 + (v.age < 0.002 * sr ? rP.bip() * 0.6 : 0.0);
                    break;
            }
            s *= v.env * att * v.amp;
            v.env *= v.envStep;
            if (v.env < 1.0e-4) v.on = false;
            return s;
        }

        //======================================================================
        void inhale (int i)
        {
            const int a = Lb + fadeD;
            const int zero = std::max (8, std::min((int) (0.003 * sr), G / 4));
            const int b = H - zero;
            if (i >= b || b <= a) return;
            const double tau = (double) (i - a) / (double) (b - a);
            const double out = std::min (1.0, (double) (b - i) / (0.012 * sr));
            const double amp = std::pow (tau, 1.6) * out * 0.38 * iG * (0.5 + 0.5 * ch->rev + 0.3);
            const int nv = bus.n;
            for (int v = 0; v < nv; ++v)
            {
                const double x = rIn[v].bip();
                const double hpv = x - lpIn[v].process (x);
                addV (LInhale, v, hpv * amp * (isCtr[v] ? 0.5 : 1.0));
            }
        }

        //======================================================================
        void buildBody (const Spec& s)
        {
            const CharDef& c = *ch;
            static const double ratio[4][kModes] = {
                { 1, 1.59, 2.14, 2.65, 3.5, 4.1, 5.3, 6.7, 8.2, 10.1 },
                { 1, 2.76, 5.40, 8.93, 11.34, 13.34, 18.64, 1.59, 3.7, 21.1 },
                { 1, 1.59, 2.14, 2.30, 2.65, 2.92, 3.16, 3.5, 4.06, 4.15 },
                { 1, 2.32, 4.25, 6.63, 9.38, 12.5, 16.0, 3.1, 7.7, 20.0 } };
            static const double decay[4] = { 1.1, 2.4, 0.55, 2.8 };
            const int kd = std::max (0, std::min (3, c.bKind));
            bodyMax = 0.0;
            const bool bodyCustom = rc[rtBody];
            const double f0 = c.bF0 * std::pow (2.0, s.bright * 0.35 - 0.25 * s.weight);
            for (int m = 0; m < kModes; ++m)
            {
                const double f = f0 * ratio[kd][m] * (1.0 + 0.02 * rStr.bip());
                const double dec = decay[kd] * (0.5 + 1.0 * s.weight) / (1.0 + 0.35 * m) * (0.9 + 0.2 * rStr.uni());
                const double r = std::exp (-6.9078 / (std::max (dec, 0.001) * sr));
                const double gm = 2.0 * (1.0 / (1.0 + 0.4 * m)) * c.body;
                bodyRes[m].set (sr, std::min (f, 0.44 * sr), dec, gm);
                (void) r;
                bodyRes[m].reset();
                bodyMax = std::max (bodyMax, dec);
                double az;
                if (m == 0) az = 0.0;
                else if ((m & 1) == 0) az = ((m / 2) & 1 ? 1.0 : -1.0) * (0.2 + 0.1 * m);
                else az = ((m / 2) & 1 ? 1.0 : -1.0) * (0.9 + 0.08 * m);
                bodyOff[m] = az / 1.62;
                az *= 0.3 + 0.7 * s.spread;
                az *= wA[rtBody];
                placeAz (bodyPan[m], az);
            }
            bodyMax = bodyMax * 1.4 + 0.2;
            (void) bodyCustom;
            if (rc[rtBody]) updateBody (0.0, true);
            if (rc[rtCrack]) updateCrack (0.0);
        }

        void hit (int tauI)
        {
            const CharDef& c = *ch;
            const int nv = bus.n;
            const double t = tauI / sr;
            const double hG = hg;
            double send = 0.0;

            // Synth layers set to Hit: they start with the hit and die away over their time
            for (int k = 0; k < kSynths; ++k)
                if (sp.syn[k].source > 0 && sp.syn[k].when == 1)
                {
                    const double u = clampd (t / sp.syn[k].time, 0.0, 1.0);
                    const double env = std::exp (-4.6 * u) * std::min (1.0, (tauI + 1) / (0.002 * sr)) * (t < sp.syn[k].time * 1.5 ? 1.0 : 0.0);
                    if (env > 1.0e-4) add (LSyn0 + k, synSample (k, u) * sp.syn[k].level * env * hG, syn[k].pan);
                }

            // boom: pitch-dropping sine + harmonics. front L / R in quadrature, and the LFE
            {
                boomF = boomFEnd + (boomF - boomFEnd) * boomFDecay;
                boomPh += boomF / sr; if (boomPh >= 1.0) boomPh -= 1.0;
                boomAtt = std::min (1.0, (tauI + 1) / (0.0015 * sr));
                boomA = tauI == 0 ? 1.0 : boomA * boomADecay;
                const double A = boomA * boomAtt * c.boom * (0.45 + 0.85 * sp.weight) * hG * 0.5;
                const double s1 = sk::sin01 (boomPh), c1 = sk::sin01 (boomPh + 0.25);
                const double h2 = 0.3 * sk::sin01 (2.0 * boomPh + 0.1), h2c = 0.3 * sk::sin01 (2.0 * boomPh + 0.6);
                const double h3 = 0.12 * sk::sin01 (3.0 * boomPh);
                add (LBoom, (s1 + h2 + h3) * A, panBoomL);
                add (LBoom, (c1 + h2c + h3) * A, panBoomR);
                if ((layerMask >> LBoom) & 1u) lfeAcc += s1 * A * 1.4 * gS[LBoom];
                send += (s1 + h2) * A * 0.12;
            }
            // crack: independent noise in every front speaker, plus a brief surround pressure burst
            {
                crackE1 = tauI == 0 ? 1.0 : crackE1 * crackD1;
                crackE2 = tauI == 0 ? 1.0 : crackE2 * crackD2;
                presE = tauI == 0 ? 1.0 : presE * presD;
                const double env = crackE1 + 0.3 * crackE2;
                const double cg = c.crack * hG * 0.9;
                double mono = 0.0;
                int nf = 0;
                for (int v = 0; v < nv; ++v)
                {
                    if (rc[rtCrack])
                    {
                        const double x = rCr[v].bip();
                        const double y = (x - lpCr[v].process (x)) * env * cg * crackW[v];
                        addV (LCrack, v, y);
                        mono += y;
                        if (crackW[v] > 0.25) ++nf;
                    }
                    else if (cls[v] == 0)
                    {
                        const double x = rCr[v].bip();
                        const double y = (x - lpCr[v].process (x)) * env * cg * (isCtr[v] ? 1.0 : 0.85);
                        addV (LCrack, v, y);
                        mono += y; ++nf;
                    }
                    else if (presE > 1.0e-3 && ! spatial.stereo())
                    {
                        const double x = rPr[v].bip();
                        addV (LCrack, v, lpPr[v].process (x) * presE * cg * 1.6 * (0.3 + 0.7 * sprd) * wA[rtCrack]);
                    }
                }
                send += mono * 0.7 / std::sqrt (std::max (1, nf));
            }
            // body
            if (t < bodyMax)
            {
                double ex = 0.0;
                if (t < 0.004) ex = rBody.bip() * (1.0 - t / 0.004) * hG;
                double bm = 0.0;
                for (int m = 0; m < kModes; ++m)
                {
                    const double y = bodyRes[m].process (ex);
                    if (rc[rtBody]) { sk::approach (bodyCur[m], bodyTgt[m], 0.006, nv); add (LBody, y, bodyCur[m]); }
                    else add (LBody, y, bodyPan[m]);
                    bm += y;
                }
                send += bm * 0.6;
            }
            // your own sound
            if (ownG > 0.0 && tauI < ownN)
            {
                const double s = ownP[tauI] * ownG * hG * std::min (1.0, (tauI + 1) / (0.001 * sr));
                add (LOwn, s, panOwn);
                send += s * 0.5;
            }
            // tail
            {
                const double x = sendHp.process (send);
                double o[8], oL, oR;
                fdnT.processMulti (x * tailG * 7.0, o, oL, oR);
                if (spatial.stereo())
                {
                    const double g = tailW[0] * 1.0;
                    addV (LTail, 0, oL * g * 1.5); addV (LTail, 1, oR * g * 1.5);
                }
                else
                    for (int v = 0; v < nv; ++v) addV (LTail, v, o[(v * 5 + 2) & 7] * tailW[v] * 0.9);
            }
        }

        //======================================================================
        double sr = 48000.0;
        sk::Spatial spatial;
        Bus bus;
        bool active = false;
        Spec sp;
        const CharDef* ch = &kChars[0];
        int L = 0, G = 0, Lb = 1, H = 0, tailN = 1, Ntot = 1, fadeD = 16, n = 0, ctl = 0;
        double bf = 1.0, iG = 1.0, hg = 1.0, sprd = 1.0, lfeGain = 1.0;
        int cls[sk::MaxV] = {}, sideSign[sk::MaxV] = {};
        bool isCtr[sk::MaxV] = {};
        double lv[kLayers][sk::MaxV] = {};
        double gT[kLayers] = {}, gS[kLayers] = {}, gK = 0.002;     // layer gains: target, smoothed, glide

        // prep (reverse swell)
        Spec pSpec; unsigned int pKey = 0, pReadyKey = 0;
        int pR = 0, pPos = 0, pReadyR = 0, revCap = 0, revR = 0, revStart = 0;
        bool pBusy = false, pPrepKeyReady = false;
        sk::Fdn8 fdnR, fdnT;
        sk::Biquad pEx;
        Rng pRng;
        double pTh = 0.0;
        std::vector<float> revPlay, revPrep;

        Rng rN[2], rP, rSc, rBody, rStr, rIn[sk::MaxV], rCr[sk::MaxV], rPr[sk::MaxV];
        // noise sweep
        sk::shep::Svf svf[2];
        Pan curN[2], tgtN[2];
        double orbPh = 0, nG = 0.1, nK = 1.0, nComp = 1.0, nEnv = 0.0;
        bool snapN = true, snapS = true, snapSc = true;
        // Shepard
        double shPh[2 * kShepV] = {}, shAmp[2 * kShepV] = {}, shAmpT[2 * kShepV] = {}, shF[2 * kShepV] = {};
        Pan curS[2 * kShepV], tgtS[2 * kShepV];
        // reverse
        double revEnv = 0.0, revW[sk::MaxV] = {};
        // pulses
        PulseVoice pv[kPulseVoices];
        double pPhase = 0.0, pRate = 1.0, pGain = 0.0;
        int pCount = 0;
        // scrape
        sk::Resonator scRes[4];
        double scRatio[4] = {}, scPh = 0, scMod = 0, scG = 0;
        sk::Drift scDrift;
        Pan curSc, tgtSc;
        // sub
        double subPh = 0, subF = 32, subG = 0;
        Pan panSubL, panSubR, panOwn, panBoomL, panBoomR, diffuse;
        bool rc[kRoutes] = {};            // this route is edited (Motion is not Auto)
        double wA[kRoutes] = {1, 1, 1, 1, 1, 1, 1, 1};   // each route's Width (Auto routes use it as a narrowing)
        double crackW[sk::MaxV] = {}, bodyOff[kModes] = {};
        Pan bodyCur[kModes], bodyTgt[kModes];
        // inhale
        sk::Lp1 lpIn[sk::MaxV];
        // hit
        double boomPh = 0, boomA = 0, boomAtt = 1, boomF = 80, boomFEnd = 30, boomFDecay = 0.999, boomADecay = 0.9999, boomAmp = 1;
        double crackE1 = 1, crackE2 = 1, crackD1 = 0.99, crackD2 = 0.999, presE = 1, presD = 0.999;
        sk::Lp1 lpCr[sk::MaxV], lpPr[sk::MaxV];
        sk::Resonator bodyRes[kModes];
        Pan bodyPan[kModes];
        double bodyMax = 1.0;
        double tailW[sk::MaxV] = {};
        double tailG = 1.0;
        sk::Biquad sendHp;
        // Synth layers
        struct SynState { double ph = 0.0, ic1 = 0.0, ic2 = 0.0, pos = 0.0; sk::Rng rng; Pan pan; };
        SynState syn[kSynths];
        float ownPk = 1.0f;
        static inline double polyBlep (double t, double dt)
        {
            if (t < dt) { t /= dt; return t + t - t * t - 1.0; }
            if (t > 1.0 - dt) { t = (t - 1.0) / dt; return t * t + t + t + 1.0; }
            return 0.0;
        }
        // one sample of Synth layer k at progress u (0..1) with the pitch / cutoff swept along u
        inline double synSample (int k, double u)
        {
            const auto& y = sp.syn[k];
            auto& s = syn[k];
            double x = 0.0;
            if (y.source == 1) x = s.rng.bip();
            else if (y.source == 2 || y.source == 3)
            {
                const double f = y.p1 * std::pow (y.p2 / y.p1, clampd (u, 0.0, 1.0)), dt = std::min (0.45, f / sr);
                s.ph += dt; if (s.ph >= 1.0) s.ph -= 1.0;
                if (y.source == 2) x = 2.0 * s.ph - 1.0 - polyBlep (s.ph, dt);
                else { x = s.ph < 0.5 ? 1.0 : -1.0; x += polyBlep (s.ph, dt); x -= polyBlep (std::fmod (s.ph + 0.5, 1.0), dt); x *= 0.8; }
            }
            else if (y.source == 4)
            {
                if (ownP == nullptr || ownN <= 0) return 0.0;
                const int idx = (int) s.pos; s.pos += 1.0; if (s.pos >= ownN) s.pos = 0.0;
                x = ownP[idx] / std::max(0.05f, ownPk);
            }
            if (y.filter > 0)
            {
                const double fc = y.cut1 * std::pow (y.cut2 / y.cut1, clampd (u, 0.0, 1.0));
                const double g = std::tan (3.14159265358979 * clampd (fc, 20.0, sr * 0.45) / sr), kq = 2.0 - 1.9 * y.res;
                const double a1 = 1.0 / (1.0 + g * (g + kq)), a2 = g * a1, a3 = g * a2;
                const double v3 = x - s.ic2, v1 = a1 * s.ic1 + a2 * v3, v2 = s.ic2 + a2 * s.ic1 + a3 * v3;
                s.ic1 = 2.0 * v1 - s.ic1; s.ic2 = 2.0 * v2 - s.ic2;
                x = y.filter == 1 ? v2 : (y.filter == 2 ? kq * v1 : x - kq * v1 - v2);
            }
            return x;
        }
        const float* ownP = nullptr;
        int ownN = 0;
        double ownG = 0.0;
        // LFE
        sk::Biquad lfeA, lfeB;
        double lfeAcc = 0.0;
    };

    //==========================================================================
    // The plugin's engine: live audition + commands, ARM INPUT, memory.
    class Dsp
    {
    public:
        static constexpr double kMaxSeconds = 10.0;      // your own sound
        static constexpr int SLOTS = 1;

        struct View
        {
            float level = 0.0f, in = 0.0f, play = 0.0f, prep = 1.0f;
            float lengthSec = 0.0f, gapSec = 0.0f, tailSec = 0.0f, bpm = 120.0f, ownSeconds = 0.0f, recProgress = 0.0f;
            bool playing = false, armed = false, recording = false, hasSound = false;
            int phase = 0, captures = 0, memVersion = 0, mode = 0, channels = 2;
            float ch[8] = {};                                         // output channel levels (L R C LFE Ls Rs Lsr Rsr)
            // for a speaker map: where each virtual speaker is, and how loud each layer is in it
            float speakerAz[sk::MaxV] = {};
            float layer[kLayers][sk::MaxV] = {};
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            cap = (int) (kMaxSeconds * sr);
            mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
            mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            capture.prepare (sr, kMaxSeconds);
            core.prepare (sr);
            limiter.prepare (sr);
            envIn.set (sr, 0.005, 0.2);
            reset();
        }

        void reset()
        {
            core.stop();
            capture.reset();
            limiter.reset();
            envIn.v = 0.0;
            playing = stopping = wantPlay = false;
            fadeG = 1.0; ctl = 0; inLvl = 0.0; snap = true;
            for (auto& x : chLvl) x = 0.0;
        }

        int getLatencySamples() const { return limiter.latency(); }

        void setOutput (sk::OutMode m, double lfe)
        {
            lfeAmt = lfe;
            if (m != core.mode()) { core.setMode (m); playing = false; }
        }

        void regenerate (unsigned int s) { seed = s; }

        void setTransport (double b, double /*ppq*/, bool isPlaying)
        {
            bpm = b;
            if (prm[pFollow] > 0.5f)
            {
                if (isPlaying && ! hostPlaying) wantPlay = true;
                if (! isPlaying && hostPlaying) requestStop();
            }
            hostPlaying = isPlaying;
        }

        void command (int c)
        {
            if (c == cmdPlay) { if (playing) requestStop(); else wantPlay = true; }
            else if (c == cmdStop) requestStop();
            else if (c == cmdArm) capture.toggle();
        }

        // ---- your own sound (saved with the session) ----
        int memSlots() const { return SLOTS; }
        int memSlotCap() const { return cap; }
        std::vector<float>& memAudio() { return mAudio; }
        std::vector<float>& memMeta() { return mMeta; }
        void setCaptureAllowed (bool b) { captureAllowed = b; }
        void memorySwapped()
        {
            if ((int) mAudio.size() < SLOTS * cap || (int) mMeta.size() < SLOTS * 3)
            {
                mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
                mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            }
            ++memVersion;
        }

        void setParams (const float* v) { for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = v[i]; }

        inline void process (double inL, double inR, double* out)
        {
            if (--ctl <= 0) { ctl = kCtl; control(); }
            const double liveMono = 0.5 * (inL + inR);
            if ((capture.armed || capture.recording) && capture.process (liveMono, captureAllowed, mAudio.data(), mMeta.data(), cap))
            {
                ++memVersion;
                wantPlay = true;
            }
            inLvl = envIn.process (liveMono);

            core.process (out);
            if (stopping)
            {
                fadeG -= 1.0 / (0.02 * sr);
                if (fadeG <= 0.0) { fadeG = 1.0; stopping = false; core.stop(); }
            }
            if (playing && ! core.running()) playing = false;
            gainS += (gainT - gainS) * (snap ? 1.0 : 0.002);
            snap = false;
            const double g = kTrim * gainS * (stopping ? std::max (0.0, fadeG) : 1.0);
            const int nOut = std::max (2, core.outputs());
            for (int c = 0; c < nOut; ++c)
            {
                out[c] *= g;
                chLvl[c] = std::max (chLvl[c] * 0.9997, std::abs (out[c]));
            }
            limiter.process (out, nOut);
        }

        void fillView (View& v) const
        {
            double m = 0.0; for (int c = 0; c < 8; ++c) m = std::max (m, chLvl[c]);
            v.level = (float) std::min (1.0, m);
            for (int c = 0; c < 8; ++c) v.ch[c] = (float) std::min (1.0, chLvl[c]);
            v.in = (float) std::min (1.0, inLvl * 3.0);
            v.playing = playing; v.armed = capture.armed; v.recording = capture.recording;
            v.play = core.running() && core.total() > 0 ? (float) core.position() / (float) core.total() : 0.0f;
            v.phase = core.phaseNow();
            v.prep = core.prepBusy() ? core.prepProgress() : 1.0f;
            v.lengthSec = (float) effLen; v.gapSec = (float) effGap; v.tailSec = (float) effTail; v.bpm = (float) bpm;
            v.hasSound = mMeta.size() >= 3 && mMeta[2] > 0.0f && mMeta[0] >= 64.0f;
            v.ownSeconds = v.hasSound ? (float) (mMeta[0] / sr) : 0.0f;
            v.captures = capture.captures; v.memVersion = memVersion;
            v.recProgress = capture.progress();
            v.mode = (int) core.mode(); v.channels = core.channels();
            core.layerLevels (v.layer);
            for (int i = 0; i < sk::MaxV; ++i) v.speakerAz[i] = i < core.channels() ? (float) core.azimuth (i) : 0.0f;
        }

    private:
        static constexpr int kCtl = 64;
        static constexpr double kTrim = 0.8;

        void requestStop() { if (core.running() && ! stopping) { stopping = true; fadeG = 1.0; } }

        void control()
        {
            gainT = sk::dbToLin (prm[pOutput]);
            limiter.setCeiling (sk::dbToLin (prm[pCeiling]));
            const Spec s = specFromParams (prm.data(), bpm, seed, lfeAmt);
            effLen = s.lengthSec; effGap = s.gapSec; effTail = s.tailSec;
            core.setMix (s, false);          // Mute / Solo / Level apply to what is playing now, too
            // keep the reverse swell ready for what is set now
            if (! core.prepReadyFor (s) && ! core.prepBusy()) core.beginPrep (s);
            if (core.prepBusy()) core.stepPrep (3072);
            if (wantPlay && core.prepReadyFor (s) && ! core.prepBusy())
            {
                wantPlay = false;
                const bool own = mMeta.size() >= 3 && mMeta[2] > 0.0f && mMeta[0] >= 64.0f;
                if (core.start (s, own ? mAudio.data() : nullptr, own ? std::min (cap, (int) mMeta[0]) : 0, own ? mMeta[1] : 1.0f))
                { playing = true; stopping = false; fadeG = 1.0; }
            }
        }

        double sr = 48000.0, bpm = 120.0, lfeAmt = 0.3, effLen = 8.0, effGap = 0.3, effTail = 4.0;
        double gainT = 1.0, gainS = 1.0, inLvl = 0.0, fadeG = 1.0;
        unsigned int seed = 20240917u;
        int cap = 480000, ctl = 0, memVersion = 0;
        bool snap = true, playing = false, stopping = false, wantPlay = false, captureAllowed = true, hostPlaying = false;
        std::array<float, kNumParams> prm {};
        std::vector<float> mAudio, mMeta;
        sk::Capture capture;
        Core core;
        sk::Env envIn;
        sk::Limiter limiter;
        double chLvl[8] = {};
    };

    //==========================================================================
    // A whole render, offline, for the file you drag out (and the tests).
    // format: 0 = Auto (autoMode), 1 stereo, 2 binaural, 3 5.1, 4 7.1.
    // autoMode: the track's OutMode as an int (0 stereo, 1 binaural, 2 5.1, 3 7.1).
    struct RenderOut
    {
        std::vector<std::vector<float>> ch;     // in file order (WAV: L R C LFE then 5.1 Ls Rs, or 7.1 Lsr Rsr Lss Rss)
        int hit = 0, build = 0, gap = 0, length = 0;
        double rate = 48000.0;
        sk::OutMode mode = sk::OutMode::stereo;
        std::vector<float> lay[kLayers];        // unused (reserved)
    };

    inline bool renderFile (const std::vector<float>& params, unsigned int seed, double sr, int autoMode, double bpm,
                            const std::vector<float>& memAudio, const std::vector<float>& memMeta,
                            const std::atomic<bool>* cancel, RenderOut& ro, unsigned int layerMask = ~0u)
    {
        int fmt = (int) std::lround (params[pFormat]);
        sk::OutMode mode = sk::OutMode::stereo;
        if (fmt == 0) mode = (sk::OutMode) std::max (0, std::min (3, autoMode));
        else mode = fmt == 1 ? sk::OutMode::stereo : (fmt == 2 ? sk::OutMode::binaural : (fmt == 3 ? sk::OutMode::surround51 : sk::OutMode::surround71));
        auto core = std::make_unique<Core>();
        core->prepare (sr);
        core->setMode (mode);
        core->layerMask = layerMask;
        const Spec s = specFromParams (params.data(), bpm, seed, 0.5);
        core->beginPrep (s);
        while (! core->stepPrep (1 << 16)) if (cancel != nullptr && cancel->load()) return false;

        std::vector<float> own;
        float ownPeak = 1.0f;
        if (memMeta.size() >= 5 && memMeta[2] > 0.0f)
        {
            const double ratio = memMeta[0] > 1000.0f ? memMeta[0] / sr : 1.0;
            const int srcLen = std::min ((int) memMeta[2], (int) memAudio.size());
            const int len = std::min ((int) (Dsp::kMaxSeconds * sr), (int) (srcLen / ratio));
            own.assign ((size_t) std::max (0, len), 0.0f);
            sk::resampleSinc (memAudio.data(), srcLen, ratio, own.data(), len);
            ownPeak = memMeta[3];
        }
        if (! core->start (s, own.empty() ? nullptr : own.data(), (int) own.size(), ownPeak)) return false;

        sk::Limiter lim;
        lim.prepare (sr);
        lim.setCeiling (sk::dbToLin (params[pCeiling]));
        const int lat = lim.latency();
        const double gain = 0.8 * sk::dbToLin (params[pOutput]);
        const int nOut = std::max (2, core->outputs());
        const int total = core->total();
        ro.ch.assign ((size_t) nOut, std::vector<float>());
        for (auto& c : ro.ch) c.reserve ((size_t) total);
        ro.hit = core->hitSample(); ro.build = core->buildSamples(); ro.gap = core->gapSamples(); ro.length = total; ro.rate = sr; ro.mode = mode;
        static const int map51[8] = { 0, 1, 2, 3, 4, 5, 6, 7 };
        static const int map71[8] = { 0, 1, 2, 3, 6, 7, 4, 5 };
        const int* map = nOut == 8 ? map71 : map51;
        double o[8];
        for (int i = 0; i < total + lat; ++i)
        {
            if ((i & 4095) == 0 && cancel != nullptr && cancel->load()) return false;
            core->process (o);
            for (int c = 0; c < nOut; ++c) o[c] *= gain;
            lim.process (o, nOut);
            if (i >= lat) for (int c = 0; c < nOut; ++c) ro.ch[(size_t) c].push_back ((float) o[nOut > 2 ? map[c] : c]);
        }
        return true;
    }
}
