#pragma once

// Portal DSP: a 3D panner for our world, with a gate to somewhere else.
//
//   Our world - the sound is a point around you: direction, height, distance
//               (level and air), time of flight (true doppler when it moves)
//               and a little of the room, more as it gets farther away. In
//               stereo it pans (and darkens behind you); in binaural it's
//               rendered to the ears; in 5.1 / 7.1 it's panned to the speakers.
//   The portal - stands where you put it. The closer the sound gets to its
//               middle, or the farther it goes through it, the more it is in
//               the other realm:
//                 Void      - dark, sunk a fourth down, swallowed by a vast tail
//                 Drowned   - muffled, wobbling, under water
//                 Ethereal  - an octave of shimmer and a bright, endless tail
//                 Burning   - a fire made of your sound: it shimmers in the
//                             heat haze, saturates warm and flickers like a
//                             flame, over a low roar that follows it, with
//                             crackles, wood pops and a soft hiss
//                 Mirror    - played backwards in shards, metallic, and its
//                             side of the room is flipped
//   Modes     - Drag (you place it; automatable), Path (it moves by itself,
//               free or synced to the tempo) and Teleport (pulled into the
//               portal, held on the other side, then thrown back out).

#include "SkDsp.h"
#include "SkSpatial.h"
#include "PortalParams.h"
#include <array>

namespace prt
{
    class Dsp
    {
    public:
        struct View
        {
            float x = 0, y = 4, warp = 0, level = 0, az = 0, dist = 4;
            int realm = 0, tpState = 0, teleports = 0;
            float tpT = 0;
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            flight.init ((int) (0.2 * sr) + 64);
            sideRing.init ((int) (0.2 * sr) + 64);
            realmRing.init ((int) (0.3 * sr));
            wobRing.init ((int) (0.02 * sr));
            combRing.init ((int) (0.01 * sr));
            voidSh.setWindow (0.06 * sr);  voidSh.setCents (-500.0);
            etherSh.setWindow (0.08 * sr); etherSh.setCents (1200.0);
            roomVerb.prepare (sr, 1.6, 1111u);
            realmVerb.prepare (sr, 2.8, 2222u);
            limiter.prepare (sr);
            spatial.prepare (sr);
            obj.prepare (sr);
            fastEnv.set (sr, 0.0008, 0.03);
            slowEnv.set (sr, 0.03, 0.35);
            lvlEnv.set (sr, 0.01, 0.2);
            wanderX.set (sr, 2.0); wanderY.set (sr, 2.0);
            hazeDrift.set (sr, 0.15);
            voidLp1.lowpass (sr, 380.0, 0.7); voidLp2.lowpass (sr, 380.0, 0.7);
            drownLp.lowpass (sr, 650.0, 0.9);
            drownBp.bandpass (sr, 320.0, 2.0);
            etherHp.highpass (sr, 450.0, 0.7);
            burnBp.bandpass (sr, 1100.0, 0.6);
            burnHp.highpass (sr, 3500.0, 0.7);
            roarLp.lowpass (sr, 260.0, 0.8);
            roarBp.bandpass (sr, 700.0, 0.7);
            hissHp.highpass (sr, 5500.0, 0.7);
            fireEnv.set (sr, 0.01, 0.4);
            flickDrift.set (sr, 0.09);
            combLp.c = sk::lpCoef (5000.0, sr);
            roomVerb.set (1.1, 1.0, 6500.0, 0.4);
            reset();
        }

        void reset()
        {
            flight.clear(); sideRing.clear(); realmRing.clear(); wobRing.clear(); combRing.clear();
            roomVerb.reset(); realmVerb.reset(); limiter.reset(); obj.reset();
            for (auto* f : { &voidLp1, &voidLp2, &drownLp, &drownBp, &etherHp, &burnBp, &burnHp, &shelfF, &roarLp, &roarBp, &hissHp }) f->reset();
            for (auto& p : pops) { p.r.reset(); p.left = 0; }
            brown = 0.0; fireEnv.v = 0.0; popWait = 0;
            tpState = 0; tpT = 0; holdoff = 0; ctl = 0; first = true;
            dirty = true;
        }

        int getLatencySamples() const { return limiter.latency(); }

        void setOutput (sk::OutMode m, double lfe)
        {
            spatial.setLfe (lfe);
            if (m != spatial.mode()) { spatial.setMode (m); obj.reset(); dirty = true; }
        }

        void regenerate (unsigned int newSeed) { rng.seed (newSeed); }

        void setTransport (double newBpm, double ppq, bool playing)
        {
            bpm = newBpm > 1.0 ? newBpm : 120.0;
            hostPlaying = playing;
            if (playing) ppqNow = ppq;
        }

        void command (int c) { if (c == cmdTeleport) teleport(); }

        //======================================================================
        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;

            mode     = std::max (0, std::min (2, (int) std::lround (v[pMode])));
            homeX    = v[pX]; homeY = v[pY];
            height   = v[pHeight] * sk::pi / 180.0;
            const int newRealm = std::max (0, std::min (4, (int) std::lround (v[pRealm])));
            portX    = v[pPortalX]; portY = v[pPortalY];
            portSize = v[pPortalSize];
            warpAmt  = v[pWarp] / 100.0;
            path     = std::max (0, std::min (3, (int) std::lround (v[pPath])));
            loopS    = v[pRate];
            sync     = std::max (0, std::min (5, (int) std::lround (v[pSync])));
            radius   = v[pRadius];
            holdS    = v[pHold];
            trigHits = v[pTrigger] > 0.5f;
            doppler  = v[pDoppler] > 0.5f;
            room     = v[pRoom] / 100.0;
            width    = v[pWidth] / 100.0;
            outGain  = sk::dbToLin (v[pOutput]);
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));
            if (newRealm != realm || dirty)
            {
                realm = newRealm;
                switch (realm)
                {
                    case 0:  realmVerb.set (2.6, 9.0, 1300.0, 0.8); break;   // void
                    case 1:  realmVerb.set (1.8, 3.2, 900.0, 1.5);  break;   // drowned
                    case 2:  realmVerb.set (2.4, 7.0, 10000.0, 1.0); break;  // ethereal
                    case 3:  realmVerb.set (1.2, 1.6, 4500.0, 0.6); break;   // burning
                    default: realmVerb.set (1.0, 2.2, 7000.0, 0.3); break;   // mirror
                }
            }
            dirty = false;
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            const double mid = 0.5 * (inL + inR), side = 0.5 * (inL - inR);
            if (hostPlaying) ppqNow += bpm / 60.0 / sr;

            const double f = fastEnv.process (mid), s = slowEnv.process (mid);
            if (holdoff > 0) --holdoff;
            if (mode == 2 && trigHits && tpState == 0 && holdoff == 0 && f > 0.02 && f > s * 2.2) { teleport(); holdoff = (int) (0.2 * sr); }

            if (--ctl <= 0) { ctl = kCtl; control(); }

            // ---- the other realm ----
            wNow += (wTgt - wNow) * 0.0015;
            double x = mid;
            if (wNow > 0.001) x = mid * std::sqrt (1.0 - wNow) + realmSample (mid) * std::sqrt (wNow) * warpGain();
            else realmIdle (mid);

            // ---- time of flight (and doppler) ----
            flight.push (x);
            sideRing.push (side * width);
            delayNow += (delayTgt - delayNow) * (doppler ? 0.0006 : 1.0);
            const double y = airL.process (flight.read (delayNow));
            const double sd = sideRing.read (delayNow);
            airL.c += (airTgt - airL.c) * 0.002;

            spatial.begin (bus);
            gNow += (gTgt - gNow) * 0.002;
            const double pointG = gNow * (1.0 - spreadNow * 0.5);
            if (spatial.binaural())
            {
                obj.process (y, pointG, bus.earL, bus.earR);
            }
            else
            {
                sk::approach (panNow, panTgt, 0.004, bus.n);
                const double yy = spatial.stereo() ? shelfF.process (y) : y;
                bus.add (yy * pointG, panNow);
            }
            // spread (inside the realm it's all around you) and the stereo width
            const double bedS = y * gNow * spreadNow * 0.6;
            bus.add (bedS + sd * gNow, bedL);
            bus.add (bedS - sd * gNow, bedR);

            // the rooms: ours, and the realm's tail
            double o[8], rl, rr;
            roomVerb.processMulti (y * roomSend, o, rl, rr);
            spatial.reverb (bus, o, rl, rr);
            double o2[8], ql, qr;
            realmVerb.processMulti (x * wNow * warpAmt * realmSend(), o2, ql, qr);
            spatial.reverb (bus, o2, ql, qr);

            bus.scaleAll (outGain);
            spatial.render (bus, out);
            limiter.process (out, spatial.outputs());
            lvl = lvlEnv.process (out[0] + out[1]);
        }

        void fillView (View& vw) const
        {
            vw.x = (float) sx; vw.y = (float) sy;
            vw.warp = (float) wNow;
            vw.level = (float) std::min (1.0, lvl * 4.0);
            vw.az = (float) azNow; vw.dist = (float) distNow;
            vw.realm = realm;
            vw.tpState = tpState; vw.tpT = (float) tpT;
            vw.teleports = teleports;
        }

    private:
        static constexpr int kCtl = 32;

        double warpGain() const { static const double g[5] = { 1.1, 1.3, 0.9, 0.8, 1.0 }; return g[realm]; }
        double realmSend() const { static const double g[5] = { 1.0, 0.5, 0.9, 0.3, 0.5 }; return g[realm]; }

        void realmIdle (double x) { realmRing.push (x); }

        inline double realmSample (double x)
        {
            realmRing.push (x);
            switch (realm)
            {
                case 0:   // void: down a fourth, dark
                {
                    const double d = voidSh.process (realmRing, 0.0);
                    return voidLp2.process (voidLp1.process (d * 0.8 + x * 0.2)) * 1.4;
                }
                case 1:   // drowned: muffled, wobbling, a water-body resonance
                {
                    wobPh += 0.9 / sr; if (wobPh >= 1.0) wobPh -= 1.0;
                    wobRing.push (x);
                    const double w = wobRing.read (0.004 * sr * (1.0 + 0.8 * sk::sin01 (wobPh)) + 2.0);
                    const double m = drownLp.process (w);
                    return m + drownBp.process (m) * 0.8;
                }
                case 2:   // ethereal: an octave of shimmer over the airy dry
                {
                    const double up = etherSh.process (realmRing, 0.0);
                    return etherHp.process (x) * 0.6 + up * 0.7;
                }
                case 3:   // burning: your sound as fire
                {
                    const double heat = fireEnv.process (x);                 // the fire only burns while you play
                    const double flick = 0.55 + 0.45 * flickNow;             // a flame's slow flicker
                    // your sound in the heat haze, saturated warm (a little uneven, like a flame)
                    hazePh += (5.5 + 2.0 * hazeNow) / sr; if (hazePh >= 1.0) hazePh -= 1.0;
                    wobRing.push (x);
                    const double h = wobRing.read (0.0012 * sr * (1.0 + 0.6 * sk::sin01 (hazePh)) + 2.0);
                    const double b = burnBp.process (h);
                    const double sat = std::tanh ((b + 0.15 * b * b) * 4.0) * 0.45 + std::tanh (h * 1.6) * 0.45;
                    const double voice = sat * (0.75 + 0.25 * flick);
                    // the roar under it: low, breathing with your level
                    const double n = rng.bip();
                    brown = 0.985 * brown + n * 0.12;
                    const double roar = (roarLp.process (brown) * 1.6 + roarBp.process (n) * 0.25) * heat * flick * 1.8;
                    // crackles and pops: small resonant clicks of wood, sometimes in bursts
                    double cr = 0.0;
                    for (auto& p : pops)
                    {
                        if (p.left <= 0) continue;
                        cr += p.r.process (p.kick) * p.amp;
                        p.kick = 0.0;
                        --p.left;
                    }
                    if (crackT > 0) { cr += burnHp.process (rng.bip()) * crackA * std::exp (-(double) (crackLen - crackT) / (0.0015 * sr)); --crackT; }
                    // and a soft hiss of the flames
                    const double hiss = hissHp.process (rng.bip()) * heat * flick * 0.35;
                    return voice + roar + cr * std::min (1.0, heat * 12.0 + 0.1) + hiss;
                }
                default:  // mirror: backwards in shards, through a metal comb
                {
                    const double G = 0.12 * sr;
                    mirPh += 1.0 / G; if (mirPh >= 1.0) mirPh -= 1.0;
                    double p2 = mirPh + 0.5; if (p2 >= 1.0) p2 -= 1.0;
                    // reading backwards: the delay grows twice as fast as time
                    const double a = realmRing.read (2.0 * mirPh * G + 8.0) * sk::hann01 (mirPh);
                    const double b = realmRing.read (2.0 * p2 * G + 8.0) * sk::hann01 (p2);
                    const double r = a + b;
                    const double fb = combRing.read (0.0031 * sr);
                    const double y = r + combLp.process (fb) * 0.55;
                    combRing.push (y);
                    return y * 0.75 + x * 0.15;
                }
            }
        }

        void teleport()
        {
            if (mode != 2 || tpState != 0) return;
            tpState = 1; tpT = 0.0; ++teleports;
            tpFromX = sx; tpFromY = sy;
        }

        void control()
        {
            const double dt = kCtl / sr;
            hazeNow = hazeDrift.process (rng, kCtl);

            // ---- where the source is ----
            double tx = homeX, ty = homeY, spread = 0.0, forceW = -1.0;
            if (mode == 1)
            {
                if (sync > 0 && hostPlaying)
                {
                    static const double bars[6] = { 0, 1, 2, 4, 8, 16 };
                    pathU = sk::frac (ppqNow / (bars[sync] * 4.0));
                }
                else pathU = sk::frac (pathU + dt / std::max (0.1, loopS));
                const double a = sk::twoPi * pathU;
                switch (path)
                {
                    case 0: tx = radius * std::sin (a); ty = radius * std::cos (a); break;
                    case 1: tx = radius * std::sin (a); ty = radius * 0.6 * std::sin (2.0 * a); break;
                    case 2:
                    {
                        double dx = portX, dy = portY;
                        const double dl = std::hypot (dx, dy);
                        if (dl < 0.5) { dx = 0.0; dy = 1.0; } else { dx /= dl; dy /= dl; }
                        const double ax = portX - dx * radius * 0.8, ay = portY - dy * radius * 0.8;
                        const double bx = portX + dx * radius * 0.8, by = portY + dy * radius * 0.8;
                        const double u = 0.5 - 0.5 * std::cos (a);
                        tx = ax + (bx - ax) * u; ty = ay + (by - ay) * u;
                        break;
                    }
                    default:
                        wanderX.set (sr, std::max (0.3, loopS * 0.25)); wanderY.set (sr, std::max (0.3, loopS * 0.25));
                        tx = radius * sk::clampd (wanderX.process (rng, kCtl) * 1.4, -1.0, 1.0);
                        ty = radius * sk::clampd (wanderY.process (rng, kCtl) * 1.4, -1.0, 1.0);
                        break;
                }
            }
            else if (mode == 2 && tpState != 0)
            {
                tpT += dt;
                if (tpState == 1)   // pulled in, spiralling
                {
                    const double u = std::min (1.0, tpT / 0.7), e = u * u * u;
                    const double ang = e * 4.0, rr = (1.0 - e);
                    const double ox = tpFromX - portX, oy = tpFromY - portY;
                    tx = portX + rr * (ox * std::cos (ang) - oy * std::sin (ang));
                    ty = portY + rr * (ox * std::sin (ang) + oy * std::cos (ang));
                    forceW = e;
                    if (u >= 1.0) { tpState = 2; tpT = 0.0; }
                }
                else if (tpState == 2)   // on the other side
                {
                    tx = portX; ty = portY; forceW = 1.0; spread = 1.0;
                    if (tpT >= holdS) { tpState = 3; tpT = 0.0; }
                }
                else                     // thrown back out
                {
                    const double u = std::min (1.0, tpT / 0.6), e = 1.0 - (1.0 - u) * (1.0 - u) * (1.0 - u);
                    tx = portX + (homeX - portX) * e; ty = portY + (homeY - portY) * e;
                    forceW = std::max (0.0, 1.0 - tpT / 0.2);
                    spread = forceW;
                    if (u >= 1.0) { tpState = 0; tpT = 0.0; }
                }
            }
            if (first) { sx = tx; sy = ty; first = false; }
            const double k = mode == 0 ? 1.0 - std::exp (-dt / 0.04) : 1.0;   // (dragging glides, the paths are already smooth)
            sx += (tx - sx) * k; sy += (ty - sy) * k;

            // ---- how far into the other realm ----
            double w = 0.0;
            if (forceW >= 0.0) w = forceW;
            else
            {
                const double d = std::hypot (sx - portX, sy - portY);
                w = sk::clampd (1.0 - d / portSize, 0.0, 1.0);
                const double pl = std::hypot (portX, portY);
                if (pl > 0.5)   // beyond the gate (seen from you) you are on the other side
                {
                    const double dx = portX / pl, dy = portY / pl;
                    const double proj = (sx - portX) * dx + (sy - portY) * dy;
                    const double lat = std::abs ((sx - portX) * dy - (sy - portY) * dx);
                    if (proj > 0.0)
                        w = std::max (w, sk::clampd (proj / (0.5 * portSize), 0.0, 1.0) * sk::clampd (1.0 - (lat - portSize) / portSize, 0.0, 1.0));
                }
                w = w * w * (3.0 - 2.0 * w);
                spread = w * 0.4;
            }
            wTgt = w * warpAmt;
            spreadNow += (spread * warpAmt - spreadNow) * 0.2;
            if (realm == 3) flickNow = flickDrift.process (rng, kCtl) * 0.7 + 0.3 * rng.uni();
            if (realm == 3 && wNow > 0.05)
            {
                const double heat = std::min (1.0, fireEnv.v * 15.0);
                // sharp crackles of hiss
                if (crackT <= 0 && rng.chance (dt * 30.0 * wNow * heat))
                {
                    crackLen = crackT = (int) (rng.range (0.002, 0.007) * sr);
                    crackA = rng.range (0.08, 0.35);
                }
                // wood pops, alone or in little bursts
                if (popWait > 0) popWait -= kCtl;
                else if (rng.chance (dt * (6.0 + 22.0 * heat) * wNow * heat))
                {
                    const int burst = rng.chance (0.3) ? 2 + rng.below (4) : 1;
                    for (int k = 0; k < burst; ++k) pop (rng.range (900.0, 5200.0), rng.range (0.003, 0.016), rng.range (0.06, 0.32) * (k == 0 ? 1.0 : 0.6));
                    popWait = (int) (rng.range (0.01, 0.05) * sr);
                }
            }

            // ---- render it from where it is ----
            const double dist = std::max (0.4, std::hypot (sx, sy));
            double az = std::atan2 (sx, sy);
            if (realm == 4) az *= 1.0 - 2.0 * wNow;   // the mirror flips its side of the room
            const double el = height + (spread > 0.5 ? 0.3 : 0.0);
            azNow = az; distNow = dist;
            delayTgt = doppler ? dist / 343.0 * sr : 0.0;
            gTgt = std::min (1.6, sk::distanceGain (dist, 3.0, 1.0) * 2.2);
            const double cut = sk::airCutoff (dist, 1.4);
            airTgt = sk::lpCoef (cut, sr);
            roomSend = room * (0.15 + 0.85 * std::min (1.0, dist / 15.0)) * (1.0 - 0.7 * wNow) * 0.5;
            if (spatial.binaural()) obj.set (az, el, dist);
            else
            {
                double gl, gr;
                sk::panGains (std::sin (az), gl, gr);
                spatial.place (panTgt, az, el, gl, gr);
                const double behind = std::max (0.0, -std::cos (az));
                if (std::abs (behind - lastBehind) > 0.02) { shelfF.highShelf (sr, 3000.0, -6.0 * behind); lastBehind = behind; }
            }
            spatial.bed (bedL, -1, 0.7071, 0.0);
            spatial.bed (bedR, 1, 0.0, 0.7071);
        }

        //======================================================================
        double sr = 48000.0;
        sk::Rng rng;
        std::array<float, kNumParams> last {};
        bool dirty = true, first = true, doppler = true, trigHits = false, hostPlaying = false;
        int mode = 0, realm = 0, path = 0, sync = 0, ctl = 0, holdoff = 0, tpState = 0, teleports = 0;
        double homeX = -4, homeY = 4, height = 0, portX = 5, portY = 6, portSize = 2.5, warpAmt = 0.8;
        double loopS = 8, radius = 6, holdS = 1.2, room = 0.25, width = 0.3, outGain = 1;
        double bpm = 120, ppqNow = 0, pathU = 0, tpT = 0, tpFromX = 0, tpFromY = 0;

        double sx = -4, sy = 4, wTgt = 0, wNow = 0, spreadNow = 0, azNow = 0, distNow = 4;
        double delayTgt = 0, delayNow = 0, gTgt = 1, gNow = 1, airTgt = 0.1, roomSend = 0, lvl = 0, lastBehind = -1;

        sk::Ring flight, sideRing, realmRing, wobRing, combRing;
        sk::Lp1 airL, combLp;
        sk::Env fastEnv, slowEnv, lvlEnv;
        sk::Drift wanderX, wanderY, hazeDrift;
        sk::Shifter voidSh, etherSh;
        sk::Biquad voidLp1, voidLp2, drownLp, drownBp, etherHp, burnBp, burnHp, shelfF;
        double wobPh = 0, hazePh = 0, hazeNow = 0, mirPh = 0, crackA = 0;
        // the fire
        struct Pop { sk::Resonator r; double kick = 0, amp = 0; int left = 0; };
        std::array<Pop, 8> pops;
        sk::Biquad roarLp, roarBp, hissHp;
        sk::Env fireEnv;
        sk::Drift flickDrift;
        double brown = 0, flickNow = 0.5;
        int popWait = 0;
        void pop (double hz, double decay, double amp)
        {
            Pop* p = &pops[0];
            for (auto& q : pops) if (q.left <= 0) { p = &q; break; }
            p->r.reset();
            p->r.set (sr, hz, decay, 1.0);
            p->kick = std::sin (sk::twoPi * std::min (hz, sr * 0.45) / sr) / std::max (1.0e-9, p->r.g);
            p->amp = amp;
            p->left = (int) (decay * 2.5 * sr) + 32;
        }
        int crackT = 0, crackLen = 1;

        sk::Pan panNow, panTgt, bedL, bedR;
        sk::BinObj obj;
        sk::Fdn8 roomVerb, realmVerb;
        sk::Spatial spatial;
        sk::Bus bus;
        sk::Limiter limiter;
    };
}
