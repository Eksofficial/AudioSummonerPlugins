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
#include "HarbingerLoud.h"
#include "HarbingerSources.h"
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

    // (1.14 appends the featured Riser and Impact: not on the mixer, like Inhale and Own sound)
    enum Layer { LNoise, LShep, LRev, LPulse, LSub, LScrape, LInhale, LBoom, LCrack, LBody, LTail, LOwn, LSyn0, LSyn1, LSyn2, LSyn3, LRiseX, LHitX, kLayers };
    inline const char* const kLayerNames[kLayers] = { "Noise sweep", "Shepard rise", "Reverse swell", "Pulses", "Sub swell", "Scrape",
                                                      "Inhale", "Boom", "Crack", "Body", "Tail", "Own sound", "Synth A", "Synth B", "Synth C", "Synth D", "Riser", "Impact" };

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

    // The generator design (1.6): every lane's synth-like settings. Defaults = the composed 1.5 sound exactly.
    // Offsets are added to / scales multiplied with the Character's own values, so 0 / 1.0 change nothing.
    struct Design
    {
        double nColor = 0, nCut1 = 0, nCut2 = 0, nRes = 0, nCurve = 0, nOrbit = 0, nDrive = 0;                  // noise sweep (colour -1..1, oct, oct, -1..1 ...)
        int shV = 6; double shSpacing = 1, shClimb = 1, shWave = 0, shAccel = 0, shTilt = 0, shPartner = 1, shInterval = 0;
        int puKind = 0; double puR1 = 0, puR2 = 0, puCurve = 0, puPitch = 0, puDecay = 1, puDrop = 2, puDrive = 0;
        double rvSize = 1.5, rvDecay = 1, rvLen = 1, rvTone = 0, rvDamp = 0, rvThump = 1, rvPitch = 60, rvCurve = 0;
        double sbF1 = 32, sbF2 = 54, sbCurve = 1.5, sbRise = 0, sbHarm = 1, sbShape = 0, sbDrive = 0;
        double scPitch = 0, scClimb = 1, scGrit = 0, scSpeed = 0, scRes = 1, scMetal = 1, scGate = 1, scDrive = 0;
        double bmF1 = 0, bmF2 = 0, bmDropT = 1, bmDecay = 1, bmClick = 0, bmHarm = 1, bmSat = 0;
        double crLen = 1, crBright = 0, crColor = 0, crSnap = 0, crBody = 1, crBurst = 1, crDrive = 0;
        int bdMat = 0, bdModes = 10; double bdPitch = 0, bdDecay = 1, bdDamp = 1, bdStretch = 1, bdBlend = 0, bdSoft = 0;
        double tlSize = 1, tlDecay = 1, tlDamp = 0, tlPre = 0, tlDiffuse = 0.55, tlHpf = 140, tlMod = 1, tlBloom = 1;
        // from the Hit kind (not parameters of their own)
        int hitKind = 0;
        double bmLevel = 1, crLevel = 1, bdLevel = 1, tlLevel = 1, lfeMul = 1, stinger = 0;
    };

    inline Design designFromParams (const float* p)
    {
        Design d;
        auto f = [&] (int i) { return (double) p[i]; };
        auto pc = [&] (int i) { return f (i) / 100.0; };
        auto ci = [] (double v, int lo, int hi) { return std::max (lo, std::min (hi, (int) std::lround (v))); };
        d.nColor = pc (pNoiseColor); d.nCut1 = f (pNoiseCut1); d.nCut2 = f (pNoiseCut2); d.nRes = pc (pNoiseRes); d.nCurve = pc (pNoiseCurve); d.nOrbit = pc (pNoiseOrbit); d.nDrive = pc (pNoiseDrive);
        d.shV = ci (f (pShepVoices), 3, 8); d.shSpacing = pc (pShepSpacing); d.shClimb = pc (pShepClimb); d.shWave = pc (pShepWave); d.shAccel = pc (pShepAccel);
        d.shTilt = pc (pShepTilt); d.shPartner = pc (pShepPartner); d.shInterval = f (pShepInterval);
        d.puKind = ci (f (pPulseKind), 0, 4); d.puR1 = f (pPulseRate1); d.puR2 = f (pPulseRate2); d.puCurve = pc (pPulseCurve); d.puPitch = f (pPulsePitch);
        d.puDecay = pc (pPulseDecay); d.puDrop = f (pPulseDrop); d.puDrive = pc (pPulseDrive);
        d.rvSize = f (pRevSize); d.rvDecay = pc (pRevDecay); d.rvLen = pc (pRevLength); d.rvTone = f (pRevTone); d.rvDamp = f (pRevDamp);
        d.rvThump = pc (pRevThump); d.rvPitch = f (pRevPitch); d.rvCurve = pc (pRevCurve);
        d.sbF1 = f (pSubF1); d.sbF2 = f (pSubF2); d.sbCurve = f (pSubCurve); d.sbRise = pc (pSubRise); d.sbHarm = pc (pSubHarm); d.sbShape = pc (pSubShape); d.sbDrive = pc (pSubDrive);
        d.scPitch = f (pScrapePitch); d.scClimb = pc (pScrapeClimb); d.scGrit = pc (pScrapeGrit); d.scSpeed = pc (pScrapeSpeed); d.scRes = pc (pScrapeRes);
        d.scMetal = pc (pScrapeMetal); d.scGate = pc (pScrapeGate); d.scDrive = pc (pScrapeDrive);
        d.bmF1 = f (pBoomF1); d.bmF2 = f (pBoomF2); d.bmDropT = pc (pBoomDropTime); d.bmDecay = pc (pBoomDecay); d.bmClick = pc (pBoomClick); d.bmHarm = pc (pBoomHarm); d.bmSat = pc (pBoomSat);
        d.crLen = pc (pCrackLen); d.crBright = f (pCrackBright); d.crColor = pc (pCrackColor); d.crSnap = pc (pCrackSnap); d.crBody = pc (pCrackBody); d.crBurst = pc (pCrackBurst); d.crDrive = pc (pCrackDrive);
        d.bdMat = ci (f (pBodyMaterial), 0, 4); d.bdPitch = f (pBodyPitch); d.bdDecay = pc (pBodyDecay); d.bdDamp = pc (pBodyDamp); d.bdStretch = pc (pBodyStretch);
        d.bdBlend = pc (pBodyBlend); d.bdSoft = pc (pBodySoft); d.bdModes = ci (f (pBodyModes), 2, 10);
        d.tlSize = pc (pTailSize); d.tlDecay = pc (pTailDecay); d.tlDamp = f (pTailDamp); d.tlPre = f (pTailPre); d.tlDiffuse = pc (pTailDiffuse);
        d.tlHpf = f (pTailHpf); d.tlMod = pc (pTailMod); d.tlBloom = pc (pTailBloom);
        d.hitKind = ci (f (pHitKind), 0, 4);
        return d;
    }

    // Hit kind: re-balances the hit by changing the effective design values (Slam changes nothing).
    inline void applyHitKind (Design& d)
    {
        switch (d.hitKind)
        {
            case 1:     // Impact: shorter, punchier, more crack, less sub
                d.bmLevel *= 0.8; d.bmDecay *= 0.5; d.bmDropT *= 0.6; d.bmF1 += 3.0; d.bmClick = std::max (d.bmClick, 0.3);
                d.crLevel *= 1.5; d.crLen *= 1.2; d.crSnap = std::max (d.crSnap, 0.5); d.bdLevel *= 0.8; d.bdDecay *= 0.6; d.tlLevel *= 0.8; d.lfeMul *= 0.6;
                break;
            case 2:     // Rumble: long, low, little crack, a long body
                d.bmF1 -= 5.0; d.bmF2 -= 3.0; d.bmDecay *= 2.4; d.bmDropT *= 1.8; d.bmHarm *= 0.5; d.crLevel *= 0.25; d.crLen *= 0.8;
                d.bdDecay *= 2.2; d.bdPitch -= 5.0; d.bdLevel *= 1.1; d.tlDecay *= 1.2; d.tlLevel *= 1.1; d.lfeMul *= 1.2;
                break;
            case 3:     // Stinger: a high, bright, metallic ring over a short boom
                d.bmLevel *= 0.7; d.bmDecay *= 0.45; d.bmDropT *= 0.6; d.bmF1 += 7.0; d.bmF2 += 5.0; if (d.bdMat == 0) d.bdMat = 2;   // Metal
                d.bdPitch += 7.0; d.bdDecay *= 0.8; d.crBright += 0.4; d.crLevel *= 1.2; d.stinger = 1.0; d.tlLevel *= 1.1; d.lfeMul *= 0.6;
                break;
            case 4:     // Silence then drop: a dry gap, then a heavy sub drop and no crack
                d.crLevel = 0.0; d.crBurst = 0.0; d.bmLevel *= 1.3; d.bmF1 += 7.0; d.bmF2 -= 3.0; d.bmDropT *= 2.0; d.bmDecay *= 1.4;
                d.bmSat = std::max (d.bmSat, 0.35); d.bdLevel *= 0.6; d.bdPitch -= 3.0; d.tlLevel *= 0.6; d.lfeMul *= 1.4;
                break;
            default: break;
        }
    }

    // what each build shape does to the hit (on top of the Hit kind): Horror's boom is lower and wrong, Fantasy opens with a chime,
    // Sci-fi's edges are harder, Bass Drop's drop is heavier. (Cinematic and Epic Drums keep the composed hit.)
    inline void applyShape (Design& d, int shape)
    {
        switch (shape)
        {
            case 1: d.bmF1 -= 3.0; d.bmF2 -= 2.0; d.bmDecay *= 1.2; d.bmHarm *= 1.3; d.crBody *= 0.7; break;
            case 2: d.stinger = std::max (d.stinger, 0.8); d.crBright += 0.2; break;
            case 3: d.bmSat = std::max (d.bmSat, 0.3); d.crSnap = std::max (d.crSnap, 0.3); break;
            case 5: d.bmLevel *= 1.2; d.bmDropT *= 1.8; d.bmDecay *= 1.3; d.bmSat = std::max (d.bmSat, 0.2); d.bdLevel *= 0.7; d.crLevel *= 0.8; d.lfeMul *= 1.2; break;
            default: break;
        }
    }

    // saturation: tanh, normalised so a full-scale input stays full scale. d 0..1 (0 = bypass, never called)
    inline double driveSat (double x, double d) { const double g = 1.0 + 7.0 * d; return std::tanh (g * x) / std::tanh (g); }
    // the same around a reference level (for signals that are not normalised)
    inline double driveRef (double x, double ref, double d) { if (d <= 0.0 || ref < 1.0e-9) return x; return ref * driveSat (x / ref, d); }

    // Build shapes (1.6): Horror, Fantasy, Sci-fi, Epic Drums and Bass Drop each shape the rise differently (Cinematic is the reference and never changes).
    // Tests set this to get the 1.5 sound of every Character back, to prove that nothing else moved.
    inline bool gLegacyShapes = false;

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
        double thick = 0.0, thickWeight = 0.0;      // 1.13: the master Thick stage (0 = off) and a low-end swell
        int character = 0;
        int shape = 0;                  // the build shape: the Character's index, or 0 (Cinematic: none)
        double gridBpm = 120.0;         // Epic Drums: the tempo of the hit grid (the host's in Bars mode, 120 in Seconds mode)
        unsigned int seed = 1;
        // the Synth layers: your own sound design in the render
        struct Syn { int source = 0, when = 0, filter = 1; double level = 0.3, cut1 = 300, cut2 = 6000, res = 0.25, p1 = 110, p2 = 440, angle = 0, time = 1.5; };
        Syn syn[kSynths];
        Design design;
        // 1.14: the featured sources, the tail kind, the master colour and the composed beds (defaults change nothing)
        struct Feat
        {
            int rise = 0, riseGate = 0, hit = 0, tail = 0, colour = 0;
            double risePitch = 0, riseEdge = 0.5, hitPitch = 0, hitDecay = 1, colourAmt = 0.6, bedBuild = 1, bedHit = 1;
            bool impactOnly = false;
        };
        Feat feat;
    };

    // bpm: the host tempo (for Length in bars)
    inline Spec specFromParams (const float* p, double bpm, unsigned int seed, double lfeAmt)
    {
        Spec s;
        s.character = std::max (0, std::min (5, (int) std::lround (p[pCharacter])));
        s.shape = gLegacyShapes ? 0 : s.character;
        s.gridBpm = p[pLenMode] > 0.5f ? std::max (20.0, std::min (400.0, bpm)) : 120.0;
        if (p[pLenMode] > 0.5f) s.lengthSec = std::round (p[pBars]) * 4.0 * 60.0 / std::max (20.0, std::min (400.0, bpm));
        else s.lengthSec = p[pSeconds];
        s.lengthSec = clampd (s.lengthSec, 0.5, 30.0);
        s.gapSec = clampd (p[pGap], 0.0, 1.5);
        s.gapSec = std::min (s.gapSec, s.lengthSec * 0.6);
        s.tailSec = clampd (p[pTail], 0.5, 12.0);
        s.thick = clampd (p[pThick] * 0.01, 0.0, 1.0);
        s.intensity = clampd (p[pIntensity] * 0.01, 0.0, 1.0);
        s.bright = clampd (p[pBright] * 0.01, -1.0, 1.0);
        s.weight = clampd (p[pWeight] * 0.01, 0.0, 1.0);
        s.spread = clampd (p[pSpread] * 0.01, 0.0, 1.0);
        s.ownMix = clampd (p[pOwn] * 0.01, 0.0, 1.0);
        s.routes = routesFromParams (p);
        s.design = designFromParams (p);
        if (s.design.hitKind == 4) s.gapSec = std::min (std::max (s.gapSec, 0.12), s.lengthSec * 0.6);      // Silence then drop: always a gap
        applyHitKind (s.design);
        applyShape (s.design, s.shape);
        // 1.14: the featured sources
        {
            auto& F = s.feat;
            auto ci = [] (double v, int lo, int hi) { return std::max (lo, std::min (hi, (int) std::lround (v))); };
            F.rise = ci (p[pRiseSrc], 0, kNumRiseSources - 1); F.riseGate = ci (p[pRiseGate], 0, kNumRiseGates - 1);
            F.hit = ci (p[pHitSrc], 0, kNumHitSources - 1); F.tail = ci (p[pTailKind], 0, kNumTailKinds - 1); F.colour = ci (p[pColour], 0, kNumColours - 1);
            F.risePitch = clampd (p[pRisePitch], -24.0, 24.0); F.riseEdge = clampd (p[pRiseEdge] * 0.01, 0.0, 1.0);
            F.hitPitch = clampd (p[pHitPitch], -24.0, 24.0); F.hitDecay = clampd (p[pHitDecay] * 0.01, 0.25, 4.0);
            F.colourAmt = clampd (p[pColourAmt] * 0.01, 0.0, 1.0);
            F.bedBuild = clampd (p[pBedBuild] * 0.01, 0.0, 1.0); F.bedHit = clampd (p[pBedHit] * 0.01, 0.0, 1.0);
            Design& d = s.design;
            if (F.tail == 1)        // Cathedral: a bigger, longer, brighter room that blooms slowly
            {
                d.tlSize = std::max (d.tlSize, 1.8); d.tlDecay *= 2.0; d.tlDamp += 0.4; d.tlPre = std::max (d.tlPre, 45.0); d.tlDiffuse = 0.72; d.tlBloom *= 1.8; d.tlLevel *= 1.3; d.tlHpf = std::min (d.tlHpf, 100.0);
            }
            else if (F.tail == 2)   // Dry room: a small, dark, short room
            {
                d.tlSize = 0.55; d.tlDecay *= 0.18; d.tlDamp -= 0.6; d.tlDiffuse = 0.7; d.tlLevel *= 0.55; d.tlBloom *= 0.3;
            }
            bool buildSyn = false;
            for (int k = 0; k < kSynths; ++k) if (std::lround (p[synParam (k, sfSource)]) > 0 && p[synParam (k, sfWhen)] < 0.5f) buildSyn = true;
            F.impactOnly = F.bedBuild <= 0.0 && F.rise == 0 && ! buildSyn;
            if (F.impactOnly) { s.lengthSec = 0.05; s.gapSec = 0.0; }            // nothing builds: the file starts at the hit
        }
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
        // 1.14: the composed beds (100 % multiplies by exactly 1) and the featured sources' levels
        if (s.feat.bedBuild < 1.0) for (int l : { LNoise, LShep, LRev, LPulse, LSub, LScrape, LInhale }) s.mix[l] *= s.feat.bedBuild;
        if (s.feat.bedHit < 1.0) for (int l : { LBoom, LCrack, LBody }) s.mix[l] *= s.feat.bedHit;
        s.mix[LRiseX] = anySolo || s.feat.rise == 0 ? 0.0 : sk::dbToLin (clampd (p[pRiseLevel], kMixLevelLo, kMixLevelHi));
        s.mix[LHitX] = anySolo || s.feat.hit == 0 ? 0.0 : sk::dbToLin (clampd (p[pHitLevel], kMixLevelLo, kMixLevelHi));
        s.lfeAmt = lfeAmt;
        s.seed = seed;
        return s;
    }

    //==========================================================================
    // noise colour: c -1..1 (0 = white, never called), lp is a per-source state
    inline double colourise (double x, double c, double& lp)
    {
        lp += 0.12 * (x - lp);
        if (c < 0.0) return (1.0 + c) * x + (-c) * lp * 3.5;      // towards pink / brown (the low-passed noise, level-matched)
        return (1.0 - c) * x + c * (x - lp) * 1.05;               // towards blue / thin
    }

    class Core
    {
    public:
        static constexpr int kCtl = 32;
        static constexpr double kRevMaxSec = 4.0;
        static constexpr int kPulseVoices = 10, kShepMax = 8, kModes = 10, kXV = 8, kMaxHits = 512;

        void prepare (double sampleRate)
        {
            for (auto* q : { &thkLp, &thkLp2, &thkSh }) q->assign (8, 0.0);   // (here, so that Play allocates nothing)
            sr = sampleRate;
            gK = 1.0 - std::exp (-1.0 / (0.01 * sr));
            for (int l = 0; l < kLayers; ++l) gT[l] = gS[l] = 1.0;
            spatial.prepare (sr);
            spatial.setLfe (0.0);
            revCap = (int) (kRevMaxSec * sr) + 16;
            revPlay.assign ((size_t) (8 * revCap), 0.0f);
            revPrep.assign ((size_t) (8 * revCap), 0.0f);
            fdnT.prepare (sr, 3.8, 99u);   // (room for the biggest ring: Play asks for it, and must not allocate)
            fdnT.prepare (sr, 2.5, 99u);
            preBuf.assign ((size_t) (0.26 * sr) + 8, 0.0);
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
            const Design& d = s.design;
            mix (d.rvSize); mix (d.rvDecay); mix (d.rvLen); mix (d.rvTone); mix (d.rvDamp); mix (d.rvThump); mix (d.rvPitch);
            return h;
        }

        void beginPrep (const Spec& s)
        {
            pSpec = s;
            pKey = prepKey (s, s.lengthSec);
            const int Lb = std::max (1, (int) std::lround ((s.lengthSec - s.gapSec) * sr));
            const Design& D = s.design;
            const int LbRev = D.rvLen >= 0.9999 ? Lb : std::max (1, (int) std::lround (Lb * D.rvLen));
            pR = std::max (2048, std::min (LbRev, (int) (kRevMaxSec * sr)));
            pPos = 0;
            const CharDef& c = kChars[s.character];
            const double rt = std::max (0.25, pR / sr * 0.72 * D.rvDecay);
            fdnR.prepare (sr, 2.5, 77u + s.seed % 1000u);
            fdnR.set (D.rvSize, rt, clampd (c.revDamp * std::pow (2.0, s.bright * 0.5 + D.rvDamp), 1500.0, 16000.0), 1.0);
            fdnR.setDiffusion (0.6);
            pRng.seed (s.seed * 7919u + 13u);
            // exciter: a noise burst (cymbal bright, or a dark rumble) with a low thump
            pEx.reset();
            if (c.revHp > 0) pEx.highpass (sr, c.revHp * std::pow (2.0, s.bright * 0.6 + D.rvTone), 0.7071);
            else pEx.lowpass (sr, -c.revHp * std::pow (2.0, s.bright * 0.6 + D.rvTone), 0.7071);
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
                x += std::sin (sk::twoPi * (pSpec.design.rvPitch + 40.0 * std::exp (-t * 30.0)) * t) * std::exp (-t / 0.12) * 0.7 * (0.4 + pSpec.weight) * pSpec.design.rvThump;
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
            const Design& D = sp.design;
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
            for (int k = 0; k < 2 * kShepMax; ++k) { shPh[k] = 0.0; shAmp[k] = 0.0; shAmpT[k] = 0.0; shF[k] = 100.0; curS[k] = Pan(); tgtS[k] = Pan(); }
            for (int d = 0; d < 12; ++d) shPh[d < 6 ? d : kShepMax + (d - 6)] = seedR.uni();      // (the same twelve draws as ever, in the same order)
            for (int k = 6; k < kShepMax; ++k) { shPh[k] = std::fmod (0.618034 * (k + 1), 1.0); shPh[kShepMax + k] = std::fmod (0.381966 * (k + 1), 1.0); }
            snapS = true;
            // pulses
            for (auto& v : pv) v.on = false;
            pPhase = 0.9; pCount = 0;
            // scrape
            const double sr6[4] = { 1.0, 2.32, 3.97, 6.11 };
            for (int i = 0; i < 4; ++i) { scRatio[i] = D.scMetal == 1.0 ? sr6[i] : 1.0 + (sr6[i] - 1.0) * D.scMetal; scRes[i].reset(); }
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
            boomF = c.boomF0 * std::pow (2.0, -0.35 * s.weight) * std::pow (2.0, D.bmF1 / 12.0); boomFEnd = c.boomF1 * std::pow (2.0, -0.25 * s.weight) * std::pow (2.0, D.bmF2 / 12.0);
            boomFDecay = std::exp (-1.0 / ((0.06 + 0.09 * s.weight) * D.bmDropT * sr));
            boomADecay = std::exp (-1.0 / ((0.28 + 0.9 * s.weight) * c.boomDecay * D.bmDecay * sr));
            boomPh2 = 0.0;
            for (int k = 0; k < kXV; ++k) { xPh[k] = std::fmod (0.7071 * (k + 1), 1.0); xAmp[k] = 0.0; xAmpT[k] = 0.0; xF[k] = 200.0; xW2[k] = 0.0; xCur[k] = Pan(); xTgt[k] = Pan(); }
            snapX = true;
            for (int k = 0; k < 2; ++k) { nHold[k] = 0.0; nCnt[k] = 0; }
            for (int k = 0; k < sk::MaxV; ++k) { crHold[k] = 0.0; crCnt[k] = 0; }
            buildHitGrid (s);
            clkE = 1.0; clkLp = 0.0; clkRng.seed (s.seed * 40503u + 99u); exLp = 0.0;
            clkD = std::exp (-1.0 / (0.0015 * sr));
            {
                static const double rat[6] = { 1.0, 1.47, 2.09, 2.56, 3.19, 3.87 }, dcy[6] = { 1.3, 1.1, 0.9, 0.7, 0.55, 0.4 };
                const double base = 2300.0 * std::pow (2.0, s.bright * 0.5);
                for (int m = 0; m < 6; ++m)
                {
                    const double rr = std::exp (-6.9078 / (dcy[m] * sr));
                    stingRes[m].set (sr, std::min (base * rat[m], 0.44 * sr), dcy[m], 0.1 / (2.0 * (1.0 - rr)) / (1.0 + 0.3 * m));      // (an impulse excites it, so the gain undoes the resonator's noise normalisation)
                    stingRes[m].reset();
                }
            }
            boomAmp = 1.0;
            crackE1 = 1.0; crackE2 = 1.0; crackD1 = std::exp (-1.0 / ((0.007 + 0.006 * (1 - bf * 0.3 + 0.3)) * D.crLen * sr));
            crackD2 = std::exp (-1.0 / (0.055 * D.crLen * sr)); crackE0 = 1.0; crackD0 = std::exp (-1.0 / (0.0006 * sr)); presE = 1.0; presD = std::exp (-1.0 / (0.09 * sr));
            for (auto& l : lpCr) { l.s = 0.0; l.c = sk::lpCoef (1800.0 * bf * std::pow (2.0, D.crBright), sr); }
            for (auto& l : crTilt) l = 0.0;
            for (auto& l : nTilt) l = 0.0;
            for (auto& l : lpPr) { l.s = 0.0; l.c = sk::lpCoef (380.0, sr); }
            buildBody (s);
            // tail
            fdnT.prepare (sr, D.tlSize > 1.0 ? 3.8 : 2.5, 99u + s.seed % 1000u);      // (a bigger ring only when asked: it would change the last bit of the delay reads)
            fdnT.set (c.tailSize * (0.8 + 0.3 * std::min (1.0, s.tailSec / 6.0)) * D.tlSize, std::max (0.3, s.tailSec * 0.85 * D.tlDecay), clampd (c.tailDamp * std::pow (2.0, s.bright * 0.7 + D.tlDamp), 1500.0, 18000.0), 1.0 * D.tlMod);
            fdnT.setDiffusion (D.tlDiffuse);
            sendHp.highpass (sr, D.tlHpf, 0.7071);
            sendHp.reset();
            std::fill (preBuf.begin(), preBuf.end(), 0.0); prePos = 0; preN = std::min ((int) preBuf.size() - 2, (int) std::lround (D.tlPre * 0.001 * sr));
            tailG = c.tail * (0.5 + 0.5 * s.intensity) * 0.9 * D.tlLevel;
            // own sound
            ownP = own; ownN = own != nullptr ? ownLength : 0;
            ownG = ownN > 0 ? s.ownMix * std::min(4.0, 0.7 / std::max (0.05, (double) ownPeak)) * 0.8 : 0.0;
            spatial.place (panOwn, 0.0, 0.0, 1.0, 1.0);
            for (int m = 0; m < 6; ++m) placeAz (stingPan[m], ((m & 1) ? 1.0 : -1.0) * (0.2 + 0.2 * m));
            ownPk = ownPeak;
            for (int k = 0; k < kSynths; ++k) placeAz (syn[k].pan, s.syn[k].angle);
            lfeA.reset(); lfeB.reset(); lfeAcc = 0.0;
            thickReset (s.thick);
            // 1.14: the featured sources
            {
                const auto& F = s.feat;
                fx = F.rise > 0 || F.hit > 0 || F.tail > 0 || F.colour > 0 || F.bedHit < 1.0;
                if (F.rise > 0) riser.start (F.rise, sr, s.seed, F.risePitch, F.riseEdge, F.riseGate, (double) Lb / sr, s.gridBpm);
                if (F.hit > 0) impact.start (F.hit, sr, s.seed, F.hitPitch, F.hitDecay * (0.75 + 0.5 * s.weight));
                tfx.kind = 0;
                if (F.tail > 2) tfx.start (F.tail, sr, s.seed, s.tailSec, s.bright);
                colour.start (F.colour, F.colourAmt, sr);
                placeAz (riseTgt[0], -2.4 * sprd); placeAz (riseTgt[1], 2.4 * sprd); riseCur[0] = riseTgt[0]; riseCur[1] = riseTgt[1];
                placeAz (hitPanL, -0.5236 * (0.3 + 0.7 * sprd)); placeAz (hitPanR, 0.5236 * (0.3 + 0.7 * sprd));
                placeAz (tailXL, -(0.9 + 1.3 * sprd)); placeAz (tailXR, 0.9 + 1.3 * sprd);
            }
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
        // Epic Drums: the hit grid of this render (sample positions in the build)
        int gridHits() const { return nHits; }
        int gridPos (int k) const { return hitPos[k]; }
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
            if (G >= (int) (0.02 * sr) && i >= Lb + fadeD && i < H && sp.design.hitKind != 4 && sp.shape != 5) inhale (i);
            if (i >= H) hit (i - H);
            spatial.render (bus, out);
            if (fx && colour.on()) colour.process (out, outputs());
            if (thickA > 0.0) thickStage (out);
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

        // 1.13 Thick: the whole mix made denser and heavier, the way a trailer mix is. A linked parallel squash (fast, ~8:1, brought back under the
        // original), a warm saturation of everything below 300 Hz, and a low shelf, all scaled by the one amount. Level rises a few dB at 100 %; the limiter after it holds the ceiling.
        void thickReset (double amt)
        {
            thickA = amt;
            thkLp.assign (8, 0.0); thkLp2.assign (8, 0.0); thkSh.assign (8, 0.0);
            thkEnv = 0.0;
            thkLpC = sk::lpCoef (300.0, sr); thkShC = sk::lpCoef (140.0, sr);
            thkAtt = 1.0 - std::exp (-1.0 / (0.003 * sr)); thkRel = 1.0 - std::exp (-1.0 / (0.12 * sr));
        }
        inline void thickStage (double* out)
        {
            const int nc = std::min (outputs(), 8);
            double pk = 0.0;
            for (int c = 0; c < nc; ++c) pk = std::max (pk, std::abs (out[c]));
            thkEnv += (pk - thkEnv) * (pk > thkEnv ? thkAtt : thkRel);
            const double thr = 0.1, ratio = 8.0;
            const double gr = thkEnv > thr ? std::pow (thkEnv / thr, 1.0 / ratio - 1.0) : 1.0;
            const double mk = 1.0 + 3.5 * thickA;
            for (int c = 0; c < nc; ++c)
            {
                const double x = out[c];
                thkLp[(size_t) c] += (x - thkLp[(size_t) c]) * thkLpC;
                thkLp2[(size_t) c] += (thkLp[(size_t) c] - thkLp2[(size_t) c]) * thkLpC;
                const double lo = thkLp2[(size_t) c];
                const double warm = std::tanh (3.0 * lo) * 0.33 - lo;          // only the new harmonics of the low end
                thkSh[(size_t) c] += (x - thkSh[(size_t) c]) * thkShC;
                const double par = x * gr * mk;
                const double y = x + thickA * (0.6 * par + 1.4 * warm + 0.45 * thkSh[(size_t) c]);
                out[c] = y;
            }
        }
        double thickA = 0.0, thkEnv = 0.0, thkLpC = 0.0, thkShC = 0.0, thkAtt = 0.0, thkRel = 0.0;
        std::vector<double> thkLp, thkLp2, thkSh;

        struct PulseVoice
        {
            bool on = false; int kind = 0;
            double ph = 0, ph2 = 0, f = 100, fEnd = 100, fStep = 1, f2 = 200, env = 1, envStep = 1, amp = 1, hp = 0, age = 0, drive = 0;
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
            const Design& D = sp.design;
            const double u = clampd ((double) n / Lb, 0.0, 1.0);
            const double spr = 0.15 + 0.85 * sprd;
            const int sh = sp.shape;                 // the build shape (0 = Cinematic: none)
            const double tNow = (double) n / sr;

            // ---- noise sweep: two sources orbit, the orbit tightens and converges on the front
            {
                const double orbF = (0.10 + 3.2 * std::pow (u, 2.2)) * c.orbit * std::pow (2.0, D.nOrbit * 1.5);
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
                const double nLo = c.nLo * std::pow (2.0, D.nCut1), nHi = c.nHi * std::pow (2.0, D.nCut2);
                const double curveE = 1.6 * std::pow (2.0, D.nCurve);
                double uf = u, stepEnv = 1.0, sweep = std::pow (uf, curveE);
                if (sh == 3)            // Sci-fi: the cutoff moves in steps, each step re-opens and decays like a sequenced filter
                {
                    const double steps = clampd (std::round (sp.lengthSec * 2.5), 8.0, 20.0), xs = u * steps;
                    uf = std::floor (xs) / steps; stepEnv = 0.6 + 0.4 * (1.0 - (xs - std::floor (xs)));
                    sweep = std::pow (uf, curveE);
                }
                else if (sh == 5) sweep = std::pow (1.0 - u, curveE);                      // Bass Drop: the filter closes
                else if (sh == 1) sweep = 0.82 * sweep;                                    // Horror: it never fully opens ...
                double fc = nLo * std::pow (nHi / nLo, sweep);
                if (sh == 1) fc *= std::pow (2.0, 0.4 * u * std::sin (sk::twoPi * 0.7 * tNow));      // ... and wobbles
                const double q = (c.qLo + (c.qHi - c.qLo) * std::pow (u, 1.3)) * std::pow (2.0, D.nRes * 1.5);
                nG = sk::shep::Svf::gOf (fc, sr);
                nK = 1.0 / q;
                nComp = std::min (30.0, std::sqrt (sr * q / (sk::pi * std::max (50.0, fc))));
                nEnv = (0.03 + 0.97 * std::pow (u, 2.0)) * c.noise * iG * 0.12;
                if (sh == 3) nEnv *= stepEnv;
                if (sh == 5) nEnv *= 1.5 - 0.9 * u;                                        // (loud early, dying away as the filter closes)
                if (snapN) { curN[0] = tgtN[0]; curN[1] = tgtN[1]; snapN = false; }
            }
            // ---- Shepard rise: wide in the surrounds / rears, narrowing to the front
            {
                double U = c.sClimb * D.shClimb * std::pow (u, 1.35 * std::pow (2.0, D.shAccel) * (sh == 5 ? 1.45 : 1.0));
                if (sh == 2) U = std::floor (U * 4.0 + 0.5) / 4.0;                         // Fantasy: climbs in minor-third steps
                else if (sh == 3) U = std::floor (U * 6.0) / 6.0;                          // Sci-fi: whole-tone steps
                else if (sh == 1) U += 0.14 * u * std::sin (sk::twoPi * 0.31 * tNow);      // Horror: the climb wavers
                const int V = D.shV;
                sk::shep::Voice vv[kShepMax];
                sk::shep::layout (U, V, c.sNarrow, 0.0, vv);
                const double partner = c.sPartner > 0.0 ? c.sPartner * std::pow (2.0, D.shInterval / 12.0) : (D.shInterval != 0.0 ? std::pow (2.0, D.shInterval / 12.0) : 0.0);
                sawAmt = D.shWave >= 0.0 ? c.sSaw + (1.2 - c.sSaw) * D.shWave : c.sSaw * (1.0 + D.shWave);
                const double w = std::pow (1.0 - u, 1.3) * spr * wA[rtShep];
                const double lvl = (0.15 + 0.85 * std::pow (u, 1.1)) * c.shep * iG * 0.30 * (sh == 5 ? 1.6 : 1.0);
                for (int k = 0; k < kShepMax; ++k)
                {
                    if (k >= V) { shAmpT[k] = 0.0; shAmpT[k + kShepMax] = 0.0; continue; }
                    const double f = c.sBase * std::pow (2.0, vv[k].oct * D.shSpacing);
                    const double tilt = std::pow (2.0, D.shTilt * vv[k].oct * 0.5);
                    const double side = (k & 1) ? 1.0 : -1.0;
                    const double widthK = w * (0.6 + 0.4 * (double) (k % 3) / 2.0);
                    const double az = side * (0.25 + (2.75 - 0.25) * widthK);
                    const double off = side * (0.6 + 0.4 * (double) (k % 3) / 2.0);
                    shF[k] = f; shAmpT[k] = vv[k].amp * lvl * tilt;
                    if (rc[rtShep]) routedPan (tgtS[k], rtShep, u, off, spr); else placeAz (tgtS[k], az);
                    if (partner > 0.0)
                    {
                        shF[k + kShepMax] = f * partner; shAmpT[k + kShepMax] = vv[k].amp * lvl * tilt * 0.6 * D.shPartner;
                        if (rc[rtShep]) routedPan (tgtS[k + kShepMax], rtShep, u, -off * (0.8 + 0.2 * std::sin (u * 3.0 + k)), spr);
                        else placeAz (tgtS[k + kShepMax], -az * (0.8 + 0.2 * std::sin (u * 3.0 + k)));
                    }
                    else shAmpT[k + kShepMax] = 0.0;
                }
                if (snapS) { for (int k = 0; k < 2 * kShepMax; ++k) curS[k] = tgtS[k]; snapS = false; }
            }
            // ---- reverse swell envelope, pulses' rate
            {
                const double j = (double) (n - revStart);
                revEnv = (j > 0 && revR > 0) ? std::pow (clampd (j / revR, 0.0, 1.0), 1.1 * std::pow (2.0, D.rvCurve)) * c.rev * iG * 1.5 : 0.0;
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
                const double r0 = c.pR0 * std::pow (2.0, D.puR1), r1 = c.pR1 * std::pow (2.0, D.puR2);
                pRate = r0 * std::pow (r1 * (0.7 + 0.6 * sprd) / r0, std::pow (u, 1.1 * std::pow (2.0, D.puCurve)));
                if (sh == 2) pRate = stairs (pRate, 3.0);                                  // Fantasy: arpeggio speeds in third-octave steps
                else if (sh == 3) pRate = stairs (pRate, 2.0);                             // Sci-fi: sequencer speeds in half-octave steps
                pGain = (0.25 + 0.75 * std::pow (u, 1.3)) * c.pulse * iG * 1.0 / (1.0 + pRate * 0.04);
            }
            // ---- scrape
            {
                const double rate = (1.0 + 11.0 * std::pow (u, 1.8)) * std::pow (2.0, D.scSpeed * 1.5);
                scPh += sk::twoPi * rate * kCtl / sr;
                const double d = scDrift.process (rSc, 1);
                const double m = std::max (0.0, std::sin (scPh)); scMod = m * m * (0.35 + 0.65 * d);
                if (D.scGate < 1.0) scMod = 1.0 - D.scGate * (1.0 - scMod);
                const double f = 700.0 * std::pow (3.2, u * D.scClimb) * bf * std::pow (2.0, D.scPitch / 12.0);
                const double scDec = 0.09 * D.scRes;
                for (int i = 0; i < 4; ++i) scRes[i].set (sr, f * scRatio[i], scDec, 0.5 / (2.0 * (1.0 - std::exp (-6.9078 / (scDec * sr)))) * (i == 0 ? 0.04 : 0.025));
                const double az = 1.9 * std::sin (scPh * 0.37 + 1.0) * (1.0 - 0.6 * u) * (0.2 + 0.8 * sprd) * wA[rtScrape];
                if (rc[rtScrape]) routedPan (tgtSc, rtScrape, u, std::sin (scPh * 0.37 + 1.0), spr); else placeAz (tgtSc, az);
                scG = std::pow (u, 1.5) * c.scrape * iG * 1.5;
                if (snapSc) { curSc = tgtSc; snapSc = false; }
            }
            // ---- sub swell
            subF = D.sbF1 + (D.sbF2 - D.sbF1) * std::pow (u, D.sbCurve);
            subG = std::pow (u, 2.2 * std::pow (2.0, D.sbRise)) * c.sub * iG * 1.0 * 0.55;
            if (sh == 5) { subF *= std::pow (2.0, 0.6 * u); subG = std::pow (u, 1.6 * std::pow (2.0, D.sbRise)) * c.sub * iG * 0.55 * 1.5; }     // Bass Drop: the sub leads the build
            // ---- build-shape voices
            for (int k = 0; k < kXV; ++k) xAmpT[k] = 0.0;
            if (sh == 1)            // Horror: a cluster of detuned voices drifts upward, the cluster tightens, a tritone and a minor ninth join at the top
            {
                const double f0 = c.sBase * std::pow (2.0, c.sClimb * 0.45 * std::pow (u, 1.5));
                const double lv = c.shep * iG * 0.20 * (0.1 + 0.9 * std::pow (u, 1.3));
                for (int k = 0; k < 6; ++k)
                {
                    const double cents = (k - 2.5) * (6.0 + 55.0 * u * u) + 18.0 * u * std::sin (sk::twoPi * (0.13 + 0.07 * k) * tNow + k);
                    xF[k] = f0 * std::pow (2.0, cents / 1200.0); xAmpT[k] = lv; xW2[k] = 0.35;
                    placeAz (xTgt[k], ((k & 1) ? 1.0 : -1.0) * (2.7 - 1.9 * u) * (0.55 + 0.09 * k) * spr);
                }
                const double x = clampd ((u - 0.78) / 0.2, 0.0, 1.0), dis = x * x * (3.0 - 2.0 * x);
                xF[6] = f0 * 1.41421; xF[7] = f0 * 2.11892; xAmpT[6] = xAmpT[7] = lv * 1.2 * dis; xW2[6] = xW2[7] = 0.5;
                placeAz (xTgt[6], -0.5 * spr); placeAz (xTgt[7], 0.5 * spr);
            }
            else if (sh == 2)       // Fantasy: sustained bell partials shimmer over the arpeggio, the root stepping up the scale
            {
                static const int root[6] = { 0, 4, 7, 12, 16, 19 };
                static const double rat[6] = { 1.0, 2.0, 2.76, 3.0, 4.07, 5.4 };
                const double base = 523.25 * std::pow (2.0, root[std::min (5, (int) (u * 6.0))] / 12.0);
                for (int k = 0; k < 6; ++k)
                {
                    xF[k] = base * rat[k] * std::pow (2.0, ((k & 1) ? 6.0 : -6.0) / 1200.0);
                    xAmpT[k] = c.shep * iG * 0.05 * std::pow (u, 1.2) * (0.5 + 0.5 * std::sin (sk::twoPi * (4.2 + 0.8 * k) * tNow + k)) * (k >= 3 ? 0.6 : 1.0);
                    xW2[k] = 0.0;
                    placeAz (xTgt[k], ((k & 1) ? 1.0 : -1.0) * (0.5 + 0.4 * k) * spr);
                }
            }
            else if (sh == 5)       // Bass Drop: a riser sweeps up three octaves, late
            {
                for (int k = 0; k < 4; ++k)
                {
                    xF[k] = 55.0 * std::pow (2.0, 3.0 * std::pow (u, 2.2)) * std::pow (2.0, (k - 1.5) * 8.0 / 1200.0);
                    xAmpT[k] = iG * 0.14 * std::pow (u, 2.4); xW2[k] = 0.5;
                    placeAz (xTgt[k], (k - 1.5) * 0.35 * spr);
                }
            }
            if (snapX) { for (int k = 0; k < kXV; ++k) xCur[k] = xTgt[k]; snapX = false; }
            // ---- 1.14 featured riser: two halves start wide behind you and close on the front as it rises
            if (sp.feat.rise > 0)
            {
                const double az = 0.35 + 2.05 * std::pow (1.0 - u, 1.3) * spr;
                placeAz (riseTgt[0], -az); placeAz (riseTgt[1], az);
            }
            // ---- tail opening
            if (n >= H)
            {
                const double t = (double) (n - H) / sr;
                const double o = clampd (t / ((0.15 * sp.tailSec + 0.25) * D.tlBloom), 0.0, 1.0);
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
            const Design& D = sp.design;
            const int nv = bus.n;
            const double kA = 0.006;
            // Synth layers set to Build: they rise to the hit
            {
                const double ub = clampd ((double) i / Lb, 0.0, 1.0);
                for (int k = 0; k < kSynths; ++k)
                    if (sp.syn[k].source > 0 && sp.syn[k].when == 0)
                        add (LSyn0 + k, synSample (k, ub) * sp.syn[k].level * ub * ub * gate * iG, syn[k].pan);
            }
            // 1.14 featured riser
            if (sp.feat.rise > 0)
            {
                double l, r, lo;
                riser.process (clampd ((double) i / Lb, 0.0, 1.0), l, r, lo);
                sk::approach (riseCur[0], riseTgt[0], kA, nv); sk::approach (riseCur[1], riseTgt[1], kA, nv);
                const double g = iG * gate;
                add (LRiseX, l * g, riseCur[0]); add (LRiseX, r * g, riseCur[1]);
                if ((layerMask >> LRiseX) & 1u) lfeAcc += lo * g * 1.2 * gS[LRiseX];
            }
            // noise sweep
            if (nEnv > 0.0)
                for (int s = 0; s < 2; ++s)
                {
                    sk::approach (curN[s], tgtN[s], kA, nv);
                    double x = rN[s].bip();
                    if (sp.shape == 3)          // Sci-fi: bit-crushed noise (sample-and-hold, 3 bits), cleaner as the build nears the hit
                    {
                        const int hold = 1 + (int) (3.0 * (1.0 - (double) i / Lb));
                        if (nCnt[s]++ % hold == 0) nHold[s] = std::round (x * 4.0) / 4.0;
                        x = nHold[s];
                    }
                    if (D.nColor != 0.0) x = colourise (x, D.nColor, nTilt[s]);
                    double y = svf[s].bp (x, nG, nK) * nComp * nEnv * gate;
                    if (D.nDrive > 0.0) y = driveRef (y, nEnv, D.nDrive);
                    add (LNoise, y, curN[s]);
                }
            // Shepard
            for (int k = 0; k < 2 * kShepMax; ++k)
            {
                shAmp[k] += (shAmpT[k] - shAmp[k]) * 0.04;
                if (shAmp[k] < 1.0e-5) continue;
                sk::approach (curS[k], tgtS[k], kA, nv);
                shPh[k] += shF[k] / sr; if (shPh[k] >= 1.0) shPh[k] -= 1.0;
                double s = sk::sin01 (shPh[k]);
                if (shF[k] * 3.0 < 0.45 * sr) s += sawAmt * (0.5 * sk::sin01 (2.0 * shPh[k]) + 0.33 * sk::sin01 (3.0 * shPh[k]));
                add (LShep, s * shAmp[k] * gate, curS[k]);
            }
            // build-shape voices
            for (int k = 0; k < kXV; ++k)
            {
                xAmp[k] += (xAmpT[k] - xAmp[k]) * 0.04;
                if (xAmp[k] < 1.0e-5) continue;
                sk::approach (xCur[k], xTgt[k], kA, nv);
                xPh[k] += xF[k] / sr; if (xPh[k] >= 1.0) xPh[k] -= 1.0;
                add (LShep, (sk::sin01 (xPh[k]) + xW2[k] * sk::sin01 (2.0 * xPh[k])) * xAmp[k] * gate, xCur[k]);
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
            if (pGain > 0.0 || sp.shape == 4)
            {
                if (sp.shape == 4)
                {
                    while (hitIdx < nHits && hitPos[hitIdx] <= i) { triggerPulse (clampd ((double) i / Lb, 0.0, 1.0), hitVel[hitIdx], hitAcc[hitIdx]); ++hitIdx; }
                }
                else
                {
                    pPhase += pRate / sr;
                    if (pPhase >= 1.0) { pPhase -= 1.0; triggerPulse (clampd ((double) i / Lb, 0.0, 1.0)); }
                }
                for (auto& v : pv)
                    if (v.on) { const double s = pulseSample (v); add (LPulse, s * gate, v.pan); }
            }
            // scrape
            if (scG > 0.0)
            {
                sk::approach (curSc, tgtSc, kA, nv);
                double x = rSc.bip();
                if (D.scGrit > 0.0) x = (1.0 - D.scGrit) * x + D.scGrit * 1.5 * x * x * x;
                x *= scMod;
                double y = 0.0;
                for (int m = 0; m < 4; ++m) y += scRes[m].process (x);
                if (D.scDrive > 0.0) y = driveRef (y, 0.3, D.scDrive);
                add (LScrape, y * scG * gate, curSc);
            }
            // sub swell: front L / R in quadrature + LFE
            if (subG > 0.0)
            {
                subPh += subF / sr; if (subPh >= 1.0) subPh -= 1.0;
                const double s1 = sk::sin01 (subPh), c1 = sk::sin01 (subPh + 0.25);
                const double h2 = 0.3 * D.sbHarm * sk::sin01 (2.0 * subPh), h2c = 0.3 * D.sbHarm * sk::sin01 (2.0 * subPh + 0.5);
                double aL = s1 + h2, aR = c1 + h2c;
                if (D.sbShape > 0.0)
                {
                    aL += D.sbShape * (0.33 * sk::sin01 (3.0 * subPh) + 0.2 * sk::sin01 (5.0 * subPh));
                    aR += D.sbShape * (0.33 * sk::sin01 (3.0 * subPh + 0.75) + 0.2 * sk::sin01 (5.0 * subPh + 1.25));
                }
                if (D.sbDrive > 0.0) { aL = driveSat (aL, D.sbDrive) * 0.8; aR = driveSat (aR, D.sbDrive) * 0.8; }
                add (LSub, aL * subG * gate, panSubL);
                add (LSub, aR * subG * gate, panSubR);
                if ((layerMask >> LSub) & 1u) lfeAcc += s1 * subG * gate * 1.4 * gS[LSub];
            }
        }

        // Epic Drums: a hit every bar that adds a hit each bar (1, 2, 3 ... up to 8 across the bar), then an accelerating roll in the last bar.
        // The grid is counted back from the end of the build, so the roll lands on the hit; bars are the host tempo in Bars mode, 120 BPM in Seconds mode.
        void buildHitGrid (const Spec& s)
        {
            nHits = 0; hitIdx = 0;
            if (s.shape != 4) return;
            const double bar = 4.0 * 60.0 / s.gridBpm, endT = (double) Lb / sr;
            const int nBars = std::max (1, (int) std::ceil (endT / bar - 1.0e-9));
            auto put = [&] (double tt, double vel, bool acc)
            {
                if (tt < -1.0e-9 || tt > endT - 0.03 || nHits >= kMaxHits) return;
                hitPos[nHits] = (int) std::lround (std::max (0.0, tt) * sr); hitVel[nHits] = (float) vel; hitAcc[nHits] = acc; ++nHits;
            };
            for (int j = 0; j < nBars; ++j)
            {
                const double b0 = endT - (double) (nBars - j) * bar;
                if (j == nBars - 1)
                {
                    const int N = 12;
                    for (int q = 0; q < N; ++q)
                    {
                        const double x = 1.0 - (double) q / N, tt = endT - bar * x * x;
                        put (tt, (0.35 + 0.65 * std::pow (std::max (0.0, tt) / endT, 1.2)) * (0.85 + 0.3 * q / N), q == 0);
                    }
                }
                else
                {
                    const int cnt = std::min (j + 1, 8);
                    for (int m = 0; m < cnt; ++m)
                    {
                        const double tt = b0 + m * bar / cnt;
                        put (tt, 0.35 + 0.65 * std::pow (std::max (0.0, tt) / endT, 1.2), m == 0);
                    }
                }
            }
        }

        // Sci-fi: the crack's noise held for 3 samples and rounded to 3 bits
        inline double crushNoise (double x, int v)
        {
            if (crCnt[v]++ % 3 == 0) crHold[v] = std::round (x * 4.0) / 4.0;
            return crHold[v];
        }

        static inline double stairs (double r, double perOct) { return std::pow (2.0, std::floor (std::log2 (std::max (1.0e-6, r)) * perOct + 0.5) / perOct); }

        void triggerPulse (double u, double vel = -1.0, bool accent = false)
        {
            const CharDef& c = *ch;
            const Design& D = sp.design;
            PulseVoice* v = nullptr;
            for (auto& x : pv) if (! x.on) { v = &x; break; }
            if (v == nullptr) { v = &pv[(size_t) (pCount % kPulseVoices)]; }
            ++pCount;
            *v = PulseVoice();
            const int shp = sp.shape;
            v->on = true; v->kind = D.puKind > 0 ? D.puKind - 1 : (shp == 2 ? 6 : (shp == 3 ? 4 : (shp == 4 ? 5 : c.pKind)));
            v->amp = vel > 0.0 ? vel * c.pulse * iG * 0.9 : pGain * (0.85 + 0.3 * rP.uni());
            if (accent && vel < 0.0) v->amp *= 1.3;
            const double side = (pCount & 1) ? 1.0 : -1.0;
            const double az = side * (sk::pi * 0.88 * std::pow (1.0 - u, 1.2) * (0.2 + 0.8 * sprd) + 0.2 * (0.3 + 0.7 * sprd));
            if (rc[rtPulse]) routedPan (v->pan, rtPulse, u, side, 0.15 + 0.85 * sprd);
            else placeAz (v->pan, az * wA[rtPulse]);
            v->env = 1.0;
            const double pF = (c.pF > 0.0 ? c.pF : 110.0) * std::pow (2.0, D.puPitch / 12.0);
            v->drive = D.puDrive;
            switch (v->kind)
            {
                case 0: v->f = pF * D.puDrop * (0.9 + 0.2 * rP.uni()); v->fEnd = pF * (0.9 + 0.2 * rP.uni());
                        v->fStep = std::exp (-1.0 / (0.02 * sr)); v->envStep = std::exp (-1.0 / (0.12 * D.puDecay * sr)); break;
                case 1: v->envStep = std::exp (-1.0 / (0.016 * D.puDecay * sr)); break;
                case 2: { static const double sc[5] = { 0, 3, 7, 10, 12 };
                          v->f = c.sBase * 2.0 * std::pow (2.0, (sc[rP.below (5)] / 12.0) + u * 1.5) * std::pow (2.0, D.puPitch / 12.0); v->envStep = std::exp (-1.0 / (0.07 * D.puDecay * sr)); v->fEnd = v->f; v->fStep = 1.0; break; }
                case 4:     // Sci-fi: a sequenced, bit-crushed blip (a minor-pentatonic pattern that climbs two octaves)
                {
                    static const int seq[8] = { 0, 0, 7, 3, 12, 7, 10, 3 };
                    const int oct = std::min (2, (int) (u * 3.0));
                    v->f = 110.0 * std::pow (2.0, (seq[pCount & 7] + 12 * oct) / 12.0) * std::pow (2.0, D.puPitch / 12.0);
                    if ((pCount & 3) == 0) v->amp *= 1.3;
                    v->envStep = std::exp (-1.0 / (0.05 * D.puDecay * sr)); break;
                }
                case 5:     // Epic Drums: a big drum (the bar downbeats are deeper and longer)
                    v->f = pF * (accent ? 0.8 : 1.15) * D.puDrop * 1.1; v->fEnd = pF * (accent ? 0.8 : 1.15);
                    v->fStep = std::exp (-1.0 / (0.035 * sr)); v->envStep = std::exp (-1.0 / ((accent ? 0.30 : 0.18) * D.puDecay * sr)); break;
                case 6:     // Fantasy: a bell arpeggio up a pentatonic scale, stepping up over the build
                {
                    static const int deg[5] = { 0, 2, 4, 7, 9 };
                    const int idx = std::max (0, std::min (14, (int) (u * 15.0) + rP.below (3) - 1));
                    v->f = 330.0 * std::pow (2.0, (12 * (idx / 5) + deg[idx % 5]) / 12.0) * std::pow (2.0, D.puPitch / 12.0);
                    v->f2 = v->f * 2.76; v->envStep = std::exp (-1.0 / (0.42 * D.puDecay * sr)); break;
                }
                default: v->f = pF * (0.9 + 0.2 * rP.uni()); v->f2 = v->f * 1.93; v->envStep = std::exp (-1.0 / (0.06 * D.puDecay * sr)); break;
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
                case 4:
                {
                    v.ph += v.f / sr; if (v.ph >= 1.0) v.ph -= 1.0;
                    if (((int) v.age & 3) == 0) v.hp = std::round ((2.0 * v.ph - 1.0) * 4.0) / 4.0;      // 4-sample hold, ~3 bit
                    s = v.hp * 0.8;
                    break;
                }
                case 5:
                    v.f = v.fEnd + (v.f - v.fEnd) * v.fStep;
                    v.ph += v.f / sr; if (v.ph >= 1.0) v.ph -= 1.0;
                    s = sk::sin01 (v.ph) * 1.1 + 0.25 * sk::sin01 (2.0 * v.ph) + (v.age < 0.006 * sr ? rP.bip() * 0.5 * (1.0 - v.age / (0.006 * sr)) : 0.0);
                    break;
                case 6:
                    v.ph += v.f / sr; if (v.ph >= 1.0) v.ph -= 1.0;
                    v.ph2 += v.f2 / sr; if (v.ph2 >= 1.0) v.ph2 -= 1.0;
                    v.hp += 5.4 * v.f / sr; if (v.hp >= 1.0) v.hp -= std::floor (v.hp);
                    s = sk::sin01 (v.ph) * 0.8 + sk::sin01 (v.ph2) * 0.35 + sk::sin01 (v.hp) * 0.15;
                    break;
                default:
                    v.ph += v.f / sr; if (v.ph >= 1.0) v.ph -= 1.0;
                    v.ph2 += v.f2 / sr; if (v.ph2 >= 1.0) v.ph2 -= 1.0;
                    s = sk::sin01 (v.ph) * 0.8 + sk::sin01 (v.ph2) * 0.5 + (v.age < 0.002 * sr ? rP.bip() * 0.6 : 0.0);
                    break;
            }
            s *= v.env * att * v.amp;
            if (v.drive > 0.0) s = driveRef (s, v.amp, v.drive);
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
                const double hpv = sp.shape == 1 ? lpIn[v].process (x) * 2.2 : x - lpIn[v].process (x);      // (Horror: a dark rumble instead of the bright wash)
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
            const Design& D = s.design;
            const int kd = D.bdMat > 0 ? D.bdMat - 1 : std::max (0, std::min (3, c.bKind));
            const int kd2 = (kd + 1) & 3;
            bodyMax = 0.0;
            const bool bodyCustom = rc[rtBody];
            const double f0 = c.bF0 * std::pow (2.0, s.bright * 0.35 - 0.25 * s.weight + D.bdPitch / 12.0);
            for (int m = 0; m < kModes; ++m)
            {
                double rt = ratio[kd][m], dk = decay[kd];
                if (D.bdBlend > 0.0) { rt = rt * (1.0 - D.bdBlend) + ratio[kd2][m] * D.bdBlend; dk = dk * (1.0 - D.bdBlend) + decay[kd2] * D.bdBlend; }
                if (D.bdStretch != 1.0) rt = std::pow (rt, D.bdStretch);
                const double f = f0 * rt * (1.0 + 0.02 * rStr.bip());
                const double dec = dk * (0.5 + 1.0 * s.weight) * D.bdDecay / (1.0 + 0.35 * D.bdDamp * m) * (0.9 + 0.2 * rStr.uni());
                const double r = std::exp (-6.9078 / (std::max (dec, 0.001) * sr));
                const double gm = 2.0 * (1.0 / (1.0 + 0.4 * m)) * c.body * D.bdLevel;
                bodyRes[m].set (sr, std::min (f, 0.44 * sr), dec, gm);
                (void) r;
                bodyRes[m].reset();
                if (m < D.bdModes) bodyMax = std::max (bodyMax, dec);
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
            const Design& D = sp.design;
            const int nv = bus.n;
            const double t = tauI / sr;
            const double hG = hg;
            double send = 0.0;
            const double bedS = sp.feat.bedHit;      // (1.14: the composed hit's share of the tail; exactly 1 unless Composed hit is turned down)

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
                const double A = boomA * boomAtt * c.boom * (0.45 + 0.85 * sp.weight) * hG * 0.5 * D.bmLevel;
                const double s1 = sk::sin01 (boomPh), c1 = sk::sin01 (boomPh + 0.25);
                const double h2 = 0.3 * D.bmHarm * sk::sin01 (2.0 * boomPh + 0.1), h2c = 0.3 * D.bmHarm * sk::sin01 (2.0 * boomPh + 0.6);
                const double h3 = 0.12 * D.bmHarm * sk::sin01 (3.0 * boomPh);
                double bL = s1 + h2 + h3, bR = c1 + h2c + h3;
                if (sp.shape == 1)       // Horror: a second boom a semitone down: it beats against the first
                {
                    boomPh2 += boomF * 0.9439 / sr; if (boomPh2 >= 1.0) boomPh2 -= 1.0;
                    bL += 0.6 * sk::sin01 (boomPh2); bR += 0.6 * sk::sin01 (boomPh2 + 0.25);
                }
                if (D.bmSat > 0.0) { bL = driveSat (bL, D.bmSat) * 0.85; bR = driveSat (bR, D.bmSat) * 0.85; }
                add (LBoom, bL * A, panBoomL);
                add (LBoom, bR * A, panBoomR);
                if (D.bmClick > 0.0 && tauI < (int) (0.02 * sr))
                {
                    clkE = tauI == 0 ? 1.0 : clkE * clkD;
                    const double x = clkRng.bip();
                    clkLp += (x - clkLp) * 0.35;                      // a bright-ish tick, not hiss
                    const double ck = (clkLp - 0.0 * x) * clkE * D.bmClick * c.boom * hG * 0.5 * 1.6;
                    add (LBoom, ck, panBoomL); add (LBoom, ck, panBoomR);
                    send += ck * 0.2 * bedS;
                }
                if ((layerMask >> LBoom) & 1u) lfeAcc += s1 * A * 1.4 * D.lfeMul * gS[LBoom];
                send += (s1 + h2) * A * 0.12 * bedS;
            }
            // crack: independent noise in every front speaker, plus a brief surround pressure burst
            {
                crackE1 = tauI == 0 ? 1.0 : crackE1 * crackD1;
                crackE2 = tauI == 0 ? 1.0 : crackE2 * crackD2;
                presE = tauI == 0 ? 1.0 : presE * presD;
                crackE0 = tauI == 0 ? 1.0 : crackE0 * crackD0;
                double env = crackE1 + 0.3 * D.crBody * crackE2;
                if (D.crSnap > 0.0) env += D.crSnap * 1.5 * crackE0;
                const double cg = c.crack * hG * 0.9 * D.crLevel;
                double mono = 0.0;
                int nf = 0;
                for (int v = 0; v < nv; ++v)
                {
                    if (rc[rtCrack])
                    {
                        double x = rCr[v].bip();
                        if (sp.shape == 3 && t < 0.25) x = crushNoise (x, v);
                        if (D.crColor != 0.0) x = colourise (x, D.crColor, crTilt[v]);
                        double y = (x - lpCr[v].process (x)) * env * cg * crackW[v];
                        if (D.crDrive > 0.0) y = driveRef (y, env * cg * crackW[v], D.crDrive);
                        addV (LCrack, v, y);
                        mono += y;
                        if (crackW[v] > 0.25) ++nf;
                    }
                    else if (cls[v] == 0)
                    {
                        double x = rCr[v].bip();
                        if (sp.shape == 3 && t < 0.25) x = crushNoise (x, v);
                        if (D.crColor != 0.0) x = colourise (x, D.crColor, crTilt[v]);
                        double y = (x - lpCr[v].process (x)) * env * cg * (isCtr[v] ? 1.0 : 0.85);
                        if (D.crDrive > 0.0) y = driveRef (y, env * cg * (isCtr[v] ? 1.0 : 0.85), D.crDrive);
                        addV (LCrack, v, y);
                        mono += y; ++nf;
                    }
                    else if (presE > 1.0e-3 && ! spatial.stereo())
                    {
                        const double x = rPr[v].bip();
                        addV (LCrack, v, lpPr[v].process (x) * presE * cg * 1.6 * (0.3 + 0.7 * sprd) * wA[rtCrack] * D.crBurst);
                    }
                }
                send += mono * 0.7 / std::sqrt (std::max (1, nf)) * bedS;
            }
            // stinger: a high metallic ring on top (Hit kind Stinger, and the Fantasy chime)
            if (D.stinger > 0.0 && t < 1.6)
            {
                const double ex = tauI == 0 ? 1.0 : (tauI < (int) (0.001 * sr) ? 0.4 : 0.0);
                double sm = 0.0;
                for (int m = 0; m < 6; ++m)
                {
                    const double y = stingRes[m].process (ex) * D.stinger * c.crack * hG * 0.9;
                    add (LCrack, y, stingPan[m]);
                    sm += y;
                }
                send += sm * 0.3 * bedS;
            }
            // body
            if (t < bodyMax)
            {
                double ex = 0.0;
                if (t < 0.004) ex = rBody.bip() * (1.0 - t / 0.004) * hG;
                if (D.bdSoft > 0.0) { exLp += (ex - exLp) * (1.0 - 0.95 * D.bdSoft); ex = exLp * (1.0 + 2.0 * D.bdSoft); }
                double bm = 0.0;
                for (int m = 0; m < kModes; ++m)
                {
                    if (m >= D.bdModes) break;
                    const double y = bodyRes[m].process (ex);
                    if (rc[rtBody]) { sk::approach (bodyCur[m], bodyTgt[m], 0.006, nv); add (LBody, y, bodyCur[m]); }
                    else add (LBody, y, bodyPan[m]);
                    bm += y;
                }
                send += bm * 0.6 * bedS;
            }
            // your own sound
            if (ownG > 0.0 && tauI < ownN)
            {
                const double s = ownP[tauI] * ownG * hG * std::min (1.0, (tauI + 1) / (0.001 * sr));
                add (LOwn, s, panOwn);
                send += s * 0.5;
            }
            // 1.14 featured impact
            if (sp.feat.hit > 0 && ! impact.finished())
            {
                double l, r, lo;
                impact.process (l, r, lo);
                add (LHitX, l * hG, hitPanL); add (LHitX, r * hG, hitPanR);
                if ((layerMask >> LHitX) & 1u) lfeAcc += lo * hG * 1.2 * gS[LHitX];
                send += (l + r) * hG * 0.3 * gS[LHitX];
            }
            // tail
            {
                double x = sendHp.process (send);
                if (preN > 0)
                {
                    preBuf[(size_t) prePos] = x;
                    int rd = prePos - preN; if (rd < 0) rd += (int) preBuf.size();
                    x = preBuf[(size_t) rd];
                    if (++prePos >= (int) preBuf.size()) prePos = 0;
                }
                double o[8], oL, oR;
                fdnT.processMulti (x * tailG * 7.0, o, oL, oR);
                const double rg = tfx.kind > 0 ? tfx.reverbGain (t) : 1.0;
                if (spatial.stereo())
                {
                    const double g = tailW[0] * 1.0;
                    if (tfx.kind > 0) { addV (LTail, 0, oL * g * 1.5 * rg); addV (LTail, 1, oR * g * 1.5 * rg); }
                    else { addV (LTail, 0, oL * g * 1.5); addV (LTail, 1, oR * g * 1.5); }
                }
                else if (tfx.kind > 0)
                    for (int v = 0; v < nv; ++v) addV (LTail, v, o[(v * 5 + 2) & 7] * tailW[v] * 0.9 * rg);
                else
                    for (int v = 0; v < nv; ++v) addV (LTail, v, o[(v * 5 + 2) & 7] * tailW[v] * 0.9);
                if (tfx.kind > 0)
                {
                    double l, r, lo;
                    tfx.process (x * tailG, t, l, r, lo);
                    add (LTail, l, tailXL); add (LTail, r, tailXR);
                    if ((layerMask >> LTail) & 1u) lfeAcc += lo * 0.8 * gS[LTail];
                }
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
        double shPh[2 * kShepMax] = {}, shAmp[2 * kShepMax] = {}, shAmpT[2 * kShepMax] = {}, shF[2 * kShepMax] = {};
        Pan curS[2 * kShepMax], tgtS[2 * kShepMax];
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
        double crackE1 = 1, crackE2 = 1, crackD1 = 0.99, crackD2 = 0.999, presE = 1, presD = 0.999, crackE0 = 1, crackD0 = 0.99;
        double clkE = 1, clkD = 0.999, clkLp = 0, exLp = 0;
        Rng clkRng;
        double crTilt[sk::MaxV] = {}, nTilt[2] = {};
        double sawAmt = 0.5;
        sk::Resonator stingRes[6];
        Pan stingPan[6];
        double boomPh2 = 0;
        // build-shape voices (Horror's cluster, Fantasy's shimmer, Bass Drop's riser): a small additive bank on the Shepard layer
        double xPh[kXV] = {}, xF[kXV] = {}, xAmp[kXV] = {}, xAmpT[kXV] = {}, xW2[kXV] = {};
        Pan xCur[kXV], xTgt[kXV];
        bool snapX = true;
        // Epic Drums: the hit grid (sample positions, velocity, accent), built when the render starts
        int hitPos[kMaxHits] = {}; float hitVel[kMaxHits] = {}; bool hitAcc[kMaxHits] = {};
        int nHits = 0, hitIdx = 0;
        // Sci-fi: bit-crushed noise and crack
        double nHold[2] = {}; int nCnt[2] = {};
        double crHold[sk::MaxV] = {}; int crCnt[sk::MaxV] = {};
        std::vector<double> preBuf;
        int prePos = 0, preN = 0;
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
        // 1.14: the featured sources
        bool fx = false;
        src::RiserGen riser;
        src::ImpactGen impact;
        src::TailFx tfx;
        src::Colour colour;
        Pan riseCur[2], riseTgt[2], hitPanL, hitPanR, tailXL, tailXR;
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
            limiter.prepareBassSafe (sr);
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

        // Loudness target (1.6): the live audition uses the gain a finished render found (RenderOut::loudGain); 0 clears it (Output is used again).
        void setLoudGain (double lin) { loudGain = lin; }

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
            gainT = (loudGain > 0.0 && prm[pLoudTarget] > 0.5f) ? loudGain : sk::dbToLin (prm[pOutput]);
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
        double gainT = 1.0, gainS = 1.0, inLvl = 0.0, fadeG = 1.0, loudGain = 0.0;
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
        // 1.6 loudness: the gain (linear, on top of the fixed 0.8 trim) that landed the render on the target, what it measured, and whether the limiter held it back
        double loudGain = 1.0, lufs = -200.0, peakLin = 0.0;
        bool limited = false;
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
        lim.prepareBassSafe (sr);
        const double ceilLin = sk::dbToLin (params[pCeiling]);
        lim.setCeiling (ceilLin);
        const int lat = lim.latency();
        const int target = std::max (0, std::min (5, (int) std::lround (params[pLoudTarget])));
        const bool trim = params[pTailTrim] > 0.5f;
        const double gain = 0.8 * (target > 0 ? 1.0 : sk::dbToLin (params[pOutput]));
        const int nOut = std::max (2, core->outputs());
        const int total = core->total();
        ro.ch.assign ((size_t) nOut, std::vector<float>());
        for (auto& c : ro.ch) c.reserve ((size_t) total);
        ro.hit = core->hitSample(); ro.build = core->buildSamples(); ro.gap = core->gapSamples(); ro.length = total; ro.rate = sr; ro.mode = mode;
        static const int map51[8] = { 0, 1, 2, 3, 4, 5, 6, 7 };
        static const int map71[8] = { 0, 1, 2, 3, 6, 7, 4, 5 };
        const int* map = nOut == 8 ? map71 : map51;
        double o[8];
        if (target > 0 || trim)
        {
            // the loudness / trim path: render the whole thing first, find the gain, then limit
            std::vector<std::vector<float>> raw ((size_t) nOut);
            for (auto& c : raw) c.reserve ((size_t) total);
            for (int i = 0; i < total; ++i)
            {
                if ((i & 4095) == 0 && cancel != nullptr && cancel->load()) return false;
                core->process (o);
                for (int c = 0; c < nOut; ++c) raw[(size_t) c].push_back ((float) (o[nOut > 2 ? map[c] : c] * gain));
            }
            const int len = total;
            auto limitPass = [&] (double g, std::vector<std::vector<float>>& out)
            {
                sk::Limiter l2; l2.prepareBassSafe (sr); l2.setCeiling (ceilLin);
                out.assign ((size_t) nOut, std::vector<float> ((size_t) len, 0.0f));
                double io[8];
                for (int i = 0; i < len + lat; ++i)
                {
                    for (int c = 0; c < nOut; ++c) io[c] = i < len ? (double) raw[(size_t) c][(size_t) i] * g : 0.0;
                    l2.process (io, nOut);
                    if (i >= lat) for (int c = 0; c < nOut; ++c) out[(size_t) c][(size_t) (i - lat)] = (float) io[c];
                }
            };
            double g = 1.0;
            std::vector<std::vector<float>> out;
            if (target > 0)
            {
                const double tv = loud::targetValue (target);
                const double rawPeak = loud::samplePeak (raw);
                if (rawPeak > 1.0e-9)
                {
                    if (loud::isPeak (target)) g = std::min (sk::dbToLin (tv), ceilLin) / rawPeak;
                    else
                    {
                        // integrated loudness: aim with the unlimited measure, then correct by what the limiter did, until it lands
                        const double l0 = loud::integrated (raw, sr);
                        double gdb = l0 > -150.0 ? tv - l0 : 0.0, bestG = 1.0, bestErr = 1.0e9, prevLm = -1.0e9, prevG = 1.0;
                        for (int it = 0; it < 16; ++it)
                        {
                            g = sk::dbToLin (std::min (gdb, 80.0));
                            limitPass (g, out);
                            const double lm = loud::integrated (out, sr), err = tv - lm;
                            if (std::abs (err) < bestErr) { bestErr = std::abs (err); bestG = g; }
                            if (std::abs (err) < 0.03) break;
                            if (err > 0.0 && it > 0 && g > prevG && lm - prevLm < 0.08) { bestG = prevG; break; }      // the ceiling is holding it: more gain adds no loudness
                            prevLm = lm; prevG = g;
                            gdb += err;
                        }
                        g = bestG;
                    }
                }
            }
            limitPass (g, out);
            // (the trim comes last: what it removes is more than 60 dB under the peak, far below the loudness gates)
            ro.length = trim ? loud::trimTail (out, sr, std::min (total, ro.hit + (int) (0.1 * sr))) : len;
            ro.ch = std::move (out);
            ro.loudGain = g;
            ro.lufs = loud::integrated (ro.ch, sr); ro.peakLin = loud::samplePeak (ro.ch);
            ro.limited = ro.peakLin >= ceilLin * 0.995;
            return true;
        }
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
