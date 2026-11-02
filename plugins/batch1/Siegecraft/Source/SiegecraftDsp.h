#pragma once

// Siegecraft DSP: a battle made of four regiments.
//
// Hits fed into the input are detected and captured into an arsenal of
// slots (it starts with a few synthesised starter hits so it plays at once).
// Four regiments, each placed on the map (distance + bearing) with its own
// level, then act on their own, without ever repeating exactly:
//   Shield Wall - flurries of 1-4 exchanges at its place, re-pitched, cut
//                 short or left ringing with a metallic ring
//   Archers     - volleys fired from their place that whoosh in and land
//                 around you (some fly past), ending in short impacts
//   Cavalry     - a charge: a gallop of low thuds (and the odd clink) that
//                 sweeps across the field and closes in
//   Siege       - siege fire at its place: your hits slowed right down plus a
//                 synthetic rumble, heard after their time of flight
// Every sound is a thing in the world: it has a place (and often a velocity),
// arrives after its time of flight, bends in pitch with its real doppler and
// is panned live as you and it move. YOU walk a route through the fixed
// battlefield (Journey), and the whole front surges and ebbs (Tide).
// Fury (with Swell, a slow random drift) drives every regiment's rate and
// loudness. Behind them a distant, filtered wash follows Fury. Distance
// gives level, air absorption and Warband's occlusion.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SiegecraftParams.h"
#include <array>

namespace sgc
{
    class Dsp
    {
    public:
        static constexpr int SLOTS = 16, MAXE = 48, MAXQ = 160, NWASH = 6, NFLASH = 8;
        enum Type { tSteel = 0, tArrow = 1, tImpact = 2, tBlast = 3, tWash = 4, tHoof = 5, tShell = 6, tThunder = 7 };

        struct EventView { float x = 0, y = 0, energy = 0; int type = -1; };
        struct FlashView { float x = 0, y = 0, age = 99.0f; };
        struct View
        {
            std::array<EventView, MAXE> ev {};
            std::array<FlashView, NFLASH> flash {};
            std::array<float, SLOTS> slotLen {}, slotPeak {};
            std::array<int, SLOTS> slotFlag {};
            float surge = 0, intensityNow = 0, recording = 0;
            std::array<float, kUnits> pulse {};   // 1 when a regiment has just acted
            float lx = 0, ly = 0, heading = 0, tide = 0;   // where you are on your route, and the tide
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            cap = (int) (1.5 * sr);
            mAudio.assign ((size_t) SLOTS * (size_t) cap, 0.0f);
            mMeta.assign ((size_t) SLOTS * 3, 0.0f);
            inRing.init ((int) (0.05 * sr));
            reverb.prepare (sr, 2.2, 4242u);
            limiter.prepare (sr);
            spatial.prepare (sr);
            for (auto& o : objs) o.prepare (sr);
            makeBeds();
            fast.set (sr, 0.0005, 0.02);
            slow.set (sr, 0.05, 0.35);
            surgeDrift.set (sr, 7.0);
            ebbDrift.set (sr, 13.0);
            revHp.c = sk::lpCoef (120.0, sr);
            rumbleLp.c = rumbleLp2.c = sk::lpCoef (140.0, sr);
            makeStarters();
            reset();
        }

        void reset()
        {
            inRing.clear();
            reverb.reset();
            limiter.reset();
            for (auto& e : ev) e.on = false;
            for (auto& q : queue) q.on = false;
            for (auto& f : flashes) f.age = 99.0;
            recording = false; refractory = 0; ctl = 0; cavBusy = 0.0; pulse.fill (0.0);
            lx = ly = lh = 0.0; walkT = 0.0; tideNow = tide;
            dirty = true;
        }

        int getLatencySamples() const { return limiter.latency(); }

        void setOutput (sk::OutMode m, double lfe)
        {
            spatial.setLfe (lfe);
            if (m != spatial.mode())
            {
                spatial.setMode (m);
                makeBeds();
                for (auto& e : ev) e.on = false;   // re-placed from scratch in the new layout
            }
        }
        void regenerate (unsigned int newSeed) { rng.seed (newSeed); }

        void command (int c)
        {
            if (c == cmdClearArsenal)
            {
                for (int s = 0; s < SLOTS; ++s) setMeta (s, 0.0f, 0.0f, 0.0f);
                for (auto& e : ev) e.on = false;
                recording = false;
            }
            else if (c == cmdStarterHits)
            {
                makeStarters();
            }
        }

        // ---- captured audio (saved with the session) ----
        int memSlots() const { return SLOTS; }
        int memSlotCap() const { return cap; }
        std::vector<float>& memAudio() { return mAudio; }
        std::vector<float>& memMeta() { return mMeta; }
        void setCaptureAllowed (bool b) { captureAllowed = b; if (! b) recording = false; }
        void memorySwapped()
        {
            if ((int) mAudio.size() < SLOTS * cap || (int) mMeta.size() < SLOTS * 3)
            {
                for (int s = 0; s < SLOTS; ++s) if ((int) mMeta.size() >= (s + 1) * 3) setMeta (s, 0.0f, 0.0f, 0.0f);
            }
            for (auto& e : ev) e.on = false;
            recording = false;
        }

        //======================================================================
        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;

            intensity = v[pFury] / 100.0;
            surgeAmt  = v[pSwell] / 100.0;
            spread    = v[pSpread] / 100.0;
            journeyP = v[pJourney] / 100.0;
            route    = std::max (0, std::min (2, (int) std::lround (v[pRoute])));
            reach    = v[pReach];
            walkS    = v[pWalk];
            tide     = v[pTide] / 100.0;
            ebb      = v[pEbb] / 100.0;
            double sx = 0.0, sy = 0.0, sw = 0.0, dsum = 0.0, cxs = 0.0, cys = 0.0;
            farR = 60.0;
            for (int u = 0; u < kUnits; ++u)
            {
                lvl[(size_t) u]  = v[unitLevel (u)] / 100.0;
                dist[(size_t) u] = v[unitDist (u)];
                bear[(size_t) u] = v[unitBear (u)] * sk::twoPi / 360.0;
                const double l = lvl[(size_t) u];
                sx += l * std::sin (bear[(size_t) u]); sy += l * std::cos (bear[(size_t) u]);
                sw += l; dsum += l * dist[(size_t) u];
                cxs += l * dist[(size_t) u] * std::sin (bear[(size_t) u]); cys += l * dist[(size_t) u] * std::cos (bear[(size_t) u]);
                if (l > 0.0) farR = std::max (farR, dist[(size_t) u]);
            }
            meanBear = sw > 0.0 ? std::atan2 (sx, sy) : 0.0;
            meanDist = sw > 0.0 ? dsum / sw : 60.0;
            centX = sw > 0.0 ? cxs / sw : 0.0; centY = sw > 0.0 ? cys / sw : 60.0;
            clamor    = 0.55 * intensity;
            listen    = v[pListen] > 0.5f;
            sens      = v[pSensitivity] / 100.0;
            revAmt    = v[pReverb] / 100.0;
            levelLin  = sk::dbToLin (v[pLevel]);
            dryAmt    = v[pDry] / 100.0;
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));
            reverb.set (1.8, v[pDecay], 7500.0 - 4500.0 * air, 1.0);
            const double occAmt = std::min (1.0, meanDist / 300.0) * 0.8;
            for (auto& o : occ) o.set (sr, occAmt);
            for (auto& o : occE) o.set (sr, occAmt);
            dirty = false;
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            const double in = 0.5 * (inL + inR);
            inRing.push (in);
            capture (in);

            if (++ctl >= kCtl) { ctl = 0; control(); }

            spatial.begin (bus);
            const bool bin = spatial.binaural();
            double rev = 0.0;
            for (auto& e : ev)
            {
                if (! e.on) continue;
                double s = 0.0;
                if (e.type == tArrow || e.type == tShell) s = renderPath (e);
                else s = renderSlot (e);
                sk::approach (e.panNow, e.pan, 0.004, bus.n);   // moving sounds glide, they never jump
                if ((e.type == tBlast || e.type == tThunder) && e.on)
                {
                    // wide, decorrelated rumble leaning toward the blast
                    double rl = 0.0, rr = 0.0;
                    renderRumble (e, rl, rr);
                    sk::approach (e.rlNow, e.panRL, 0.004, bus.n);
                    sk::approach (e.rrNow, e.panRR, 0.004, bus.n);
                    bus.add (rl, e.rlNow);
                    bus.add (rr, e.rrNow);
                    rev  += (rl + rr) * 0.5 * e.send;
                    e.energy = 0.995 * e.energy + 0.005 * std::abs (rl);
                }
                e.energy = 0.995 * e.energy + 0.005 * std::abs (s);
                if (bin) objs[(size_t) (&e - &ev[0])].process (s, 1.0, bus.earL, bus.earR);   // straight to the ears
                else bus.add (s, e.panNow);
                rev  += s * e.send;
            }

            // distant clamor: a low, wide rumble bed
            const double rk = clamor * 0.03 * (0.3 + iNow);
            bus.add (rumbleLp.process (brown.process (rng.bip())) * rk, bedL);
            bus.add (rumbleLp2.process (brown2.process (rng.bip())) * rk, bedR);

            for (int i = 0; i < bus.n; ++i) bus.v[i] = occ[(size_t) i].process (bus.v[i]) * levelLin * kMakeup;
            if (bin)
            {
                bus.earL = occE[0].process (bus.earL) * levelLin * kMakeup;
                bus.earR = occE[1].process (bus.earR) * levelLin * kMakeup;
            }
            rev *= levelLin * kMakeup * revAmt;

            double rl = 0.0, rr = 0.0, lines[8];
            reverb.processMulti (rev - revHp.process (rev), lines, rl, rr);
            spatial.reverb (bus, lines, rl, rr);
            bus.dryL = inL * dryAmt;
            bus.dryR = inR * dryAmt;
            spatial.render (bus, out);
            limiter.process (out, spatial.outputs());
        }

        void fillView (View& vw) const
        {
            for (int i = 0; i < MAXE; ++i)
            {
                const auto& e = ev[(size_t) i];
                auto& d = vw.ev[(size_t) i];
                d.type = e.on ? e.type : -1;
                d.x = (float) e.x; d.y = (float) e.y;
                d.energy = (float) std::min (1.0, e.energy * 12.0 / std::max (e.dg, 0.02));
            }
            for (int i = 0; i < NFLASH; ++i)
                vw.flash[(size_t) i] = { (float) flashes[(size_t) i].x, (float) flashes[(size_t) i].y, (float) flashes[(size_t) i].age };
            for (int s = 0; s < SLOTS; ++s)
            {
                vw.slotLen[(size_t) s]  = (float) (meta (s, 0) / sr);
                vw.slotPeak[(size_t) s] = meta (s, 1);
                vw.slotFlag[(size_t) s] = (int) meta (s, 2);
            }
            if (recording) { vw.slotFlag[(size_t) recSlot] = 3; vw.slotLen[(size_t) recSlot] = (float) (recLen / sr); }
            vw.surge = (float) surge;
            vw.intensityNow = (float) iNow;
            vw.recording = recording ? 1.0f : 0.0f;
            for (int u = 0; u < kUnits; ++u) vw.pulse[(size_t) u] = (float) pulse[(size_t) u];
            vw.lx = (float) lx; vw.ly = (float) ly; vw.heading = (float) lh; vw.tide = (float) tideNow;
        }

    private:
        static constexpr int kCtl = 32;
        static constexpr double kMakeup = 2.6;

        struct Ev
        {
            bool on = false;
            int type = 0, slot = 0;
            double pos = 0, rate = 1, end = 0, fade = 64, gain = 0, age = 0;
            double gL = 1, gR = 1, send = 0.3, x = 0, y = 0, energy = 0, dg = 1;
            bool fresh = true;   // its binaural object starts clean
            sk::Pan pan, panRL, panRR;
            sk::Lp1 lpA, lpB, hp;
            std::array<sk::Resonator, 3> ring;
            double ringAmt = 0; int tail = 0;
            // arrow
            double t = 0, dur = 0.4, fc = 3000, x0 = 0, y0 = 0, x1 = 0, y1 = 0; sk::Biquad bp; bool child = false;
            // in the world: where it is now, how it moves, how far it is, its doppler
            double wz = 0, vx = 0, vy = 0, r = 1, prevR = -1, baseRate = 1, dop = 1, dgS = 1, rHold = 0, apex = 0;
            bool placed = false, flashed = false;
            sk::Pan panNow, rlNow, rrNow;   // what is heard (glides toward pan / panRL / panRR)
            // blast rumble
            double rEnv = 0, rAtt = 0, rDec = 0, rLevel = 0; bool rRising = true; sk::Lp1 rLp, rLp2; sk::Brown rBrown, rBrown2;
        };

        struct Pending { bool on = false; int count = 0, type = 0; double x = 0, y = 0, rateMul = 1, gainMul = 1, x1 = 0, y1 = 0, vx = 0, vy = 0, dur = 0; };
        struct Flash { double x = 0, y = 0, age = 99.0; };

        float meta (int s, int k) const { return mMeta[(size_t) (s * 3 + k)]; }
        void setMeta (int s, float len, float peak, float flag)
        {
            mMeta[(size_t) (s * 3)] = len; mMeta[(size_t) (s * 3 + 1)] = peak; mMeta[(size_t) (s * 3 + 2)] = flag;
        }
        bool slotValid (int s) const { return meta (s, 0) > 64.0f && ! (recording && s == recSlot); }

        int pickSlot()
        {
            int valid[SLOTS], n = 0, captured = 0;
            for (int s = 0; s < SLOTS; ++s)
                if (slotValid (s)) { valid[n++] = s; if (meta (s, 2) < 1.5f) ++captured; }
            if (n == 0) return -1;
            // prefer real captured hits over starter hits once there are some
            for (int tries = 0; tries < 4; ++tries)
            {
                const int s = valid[rng.below (n)];
                if (captured == 0 || meta (s, 2) < 1.5f) return s;
            }
            return valid[rng.below (n)];
        }

        //======================================================================
        // Hit capture
        void capture (double x)
        {
            const double f = fast.process (x);
            const double sl = slow.process (x);
            if (refractory > 0) --refractory;

            if (recording)
            {
                float* dst = mAudio.data() + (size_t) recSlot * (size_t) cap;
                dst[recLen++] = (float) x;
                recPeak = std::max (recPeak, std::abs (x));
                quiet = f < recPeak * 0.004 ? quiet + 1 : 0;
                const bool newHit = recLen > (int) (0.14 * sr) && f > sl * (2.2 - sens) && f > recPeak * 0.3;
                if (recLen >= cap - 1 || (recLen > (int) (0.06 * sr) && quiet > (int) (0.03 * sr)) || newHit)
                    finishRecording();
                return;
            }

            if (! listen || ! captureAllowed || refractory > 0) return;
            const double thresh = sk::dbToLin (-22.0 - 38.0 * sens);
            if (f > thresh && f > sl * (2.0 - 0.9 * sens) + 1.0e-5)
            {
                // choose: an empty or starter slot first, else the oldest capture
                recSlot = -1;
                for (int s = 0; s < SLOTS && recSlot < 0; ++s) if (meta (s, 0) < 1.0f || meta (s, 2) > 1.5f) recSlot = s;
                if (recSlot < 0) { recSlot = nextSlot; nextSlot = (nextSlot + 1) % SLOTS; }
                for (auto& e : ev) if (e.on && e.slot == recSlot && e.type != tArrow) e.on = false;
                setMeta (recSlot, 0.0f, 0.0f, 0.0f);
                recording = true;
                recLen = 0; recPeak = 0.0; quiet = 0;
                // a few ms of pre-roll so the attack is kept
                float* dst = mAudio.data() + (size_t) recSlot * (size_t) cap;
                const int pre = (int) (0.004 * sr);
                for (int k = pre; k >= 1; --k) dst[recLen++] = (float) inRing.readInt (k);
            }
        }

        void finishRecording()
        {
            recording = false;
            refractory = (int) (0.08 * sr);
            float* dst = mAudio.data() + (size_t) recSlot * (size_t) cap;
            const int fadeN = std::min (recLen / 4, (int) (0.006 * sr));
            for (int i = 0; i < fadeN; ++i) dst[recLen - 1 - i] *= (float) i / (float) fadeN;
            if (recPeak > 1.0e-4 && recLen > (int) (0.02 * sr))
                setMeta (recSlot, (float) recLen, (float) recPeak, 1.0f);
            else
                setMeta (recSlot, 0.0f, 0.0f, 0.0f);
        }

        //======================================================================
        // Scheduler
        void control()
        {
            const double dt = kCtl / sr;
            surge = surgeDrift.process (rng, kCtl);
            iNow = sk::clampd (intensity * (1.0 - 0.8 * surgeAmt + 1.6 * surgeAmt * surge), 0.0, 1.4);

            for (auto& f : flashes) f.age += dt;
            journeyAndTide (dt);

            for (auto& x : pulse) x *= std::exp (-dt * 3.0);
            cavBusy = std::max (0.0, cavBusy - dt);
            auto base = [this] (double act) { return (0.4 + 28.0 * std::pow (act, 1.6)) * (0.35 + 0.9 * iNow); };
            if (iNow > 0.005)
            {
                const double wall = lvl[uWall], arch = lvl[uArchers], cav = lvl[uCavalry], siege = lvl[uSiege];
                if (wall > 0.0 && rng.chance (base (wall) * 0.42 * dt)) { scheduleFlurry(); pulse[uWall] = 1.0; }
                if (arch > 0.0 && rng.chance (base (arch) * 0.06 * dt)) { scheduleVolley(); pulse[uArchers] = 1.0; }
                if (arch > 0.0 && rng.chance (base (arch) * 0.12 * dt)) { scheduleArrow (0); pulse[uArchers] = 1.0; }
                if (cav > 0.0 && cavBusy <= 0.0 && rng.chance ((0.03 + 0.22 * cav) * (0.3 + iNow) * dt)) { scheduleCharge(); pulse[uCavalry] = 1.0; }
                if (siege > 0.0 && rng.chance ((0.05 + 0.6 * std::pow (iNow, 1.5)) * siege * 0.8 * dt)) { scheduleBlast(); pulse[uSiege] = 1.0; }
            }

            // keep the distant wash going
            if (clamor > 0.001)
            {
                int washing = 0;
                for (auto& e : ev) if (e.on && e.type == tWash) ++washing;
                if (washing < NWASH && rng.chance (0.35)) spawnWash();
            }

            for (auto& q : queue)
            {
                if (! q.on) continue;
                q.count -= kCtl;
                if (q.count <= 0) { q.on = false; spawn (q); }
            }

            for (auto& e : ev)
            {
                if (! e.on) continue;
                e.age += dt;
                if (e.type == tArrow || e.type == tShell) updatePath (e);
                else if (e.vx != 0.0 || e.vy != 0.0 || lMoved)
                {
                    e.x += e.vx * dt; e.y += e.vy * dt;
                    moveTo (e, e.x, e.y, e.wz);
                }
            }
        }

        // ---- you, on your route; the tide of the whole battle ----
        void journeyAndTide (double dt)
        {
            double u = journeyP;
            if (walkS > 0.5) { walkT += dt; u = 0.5 - 0.5 * std::cos (sk::pi * walkT / walkS); }   // there and back, easing at the ends
            double tx = 0.0, ty = 0.0, hT = 0.0;
            if (route == 0) { ty = reach * u; }
            else
            {
                const double side = route == 1 ? -1.0 : 1.0, a = u * sk::pi * 0.5;
                tx = side * 0.7 * reach * (1.0 - std::cos (a));
                ty = reach * std::sin (a);
                const double dx = centX - tx, dy = centY - ty;
                hT = std::hypot (dx, dy) > 8.0 ? std::atan2 (dx, dy) : lh;   // look at the fight
            }
            double dh = hT - lh;
            while (dh > sk::pi) dh -= sk::twoPi;
            while (dh < -sk::pi) dh += sk::twoPi;
            const double ox = lx, oy = ly, oh = lh;
            lx += (tx - lx) * 0.25; ly += (ty - ly) * 0.25;
            lh += dh * 0.05;
            lMoved = std::abs (lx - ox) + std::abs (ly - oy) + std::abs (lh - oh) > 1.0e-6;

            // the front: pushed by Tide, and surging and falling back by itself
            const double ed = ebbDrift.process (rng, kCtl);
            tideNow = sk::clampd (tide + ebb * 1.6 * (ed - 0.5), -1.0, 1.0);
        }

        // a point in the world pushed toward or away from you by the tide
        void tidePoint (double& x, double& y) const
        {
            const double s = sk::clampd (1.0 - 0.6 * tideNow, 0.3, 1.8);
            x = lx + (x - lx) * s; y = ly + (y - ly) * s;
        }

        double rangeTo (double x, double y) const { return std::hypot (x - lx, y - ly); }

        void addFlash (double x, double y)
        {
            for (auto& f : flashes)
                if (f.age > 3.0) { f = { x, y, 0.0 }; break; }
        }

        // Everything that happens somewhere is heard after the sound has travelled there.
        void enqueue (int type, double delayS, double x, double y, double rateMul = 1.0, double gainMul = 1.0,
                      double vx = 0.0, double vy = 0.0, bool tof = true, double x1 = 0.0, double y1 = 0.0, double dur = 0.0)
        {
            for (auto& q : queue)
                if (! q.on)
                {
                    q = Pending {};
                    q.on = true; q.type = type; q.x = x; q.y = y; q.rateMul = rateMul; q.gainMul = gainMul;
                    q.vx = vx; q.vy = vy; q.x1 = x1; q.y1 = y1; q.dur = dur;
                    q.count = (int) ((delayS + (tof ? rangeTo (x, y) / 343.0 : 0.0)) * sr);
                    return;
                }
        }

        // a point around a regiment's place (in the world), pushed by the tide:
        // spread widens the angle and the depth
        void unitPoint (int u, double& x, double& y, double radialMul = 1.0)
        {
            double r = dist[(size_t) u] * radialMul * (1.0 + rng.bip() * (0.05 + 0.4 * spread));
            r = std::max (3.0, r);
            const double th = bear[(size_t) u] + rng.bip() * (0.12 + 1.1 * spread);
            x = r * std::sin (th);
            y = r * std::cos (th);
            tidePoint (x, y);
        }

        // a point near YOU, wherever you are on your route (angle from where you face)
        void nearYou (double r, double th, double& x, double& y) const
        {
            x = lx + r * std::sin (th + lh);
            y = ly + r * std::cos (th + lh);
        }

        void frontPoint (double& x, double& y, bool allowMelee)   // the Shield Wall (the odd one breaks through)
        {
            unitPoint (uWall, x, y);
            if (allowMelee && rng.chance (0.08 * iNow))
            {
                const double th = std::atan2 (x - lx, y - ly) - lh;
                nearYou (4.0 + 8.0 * rng.uni(), th, x, y);
            }
        }

        void scheduleFlurry()
        {
            double x, y;
            frontPoint (x, y, true);
            const int n = 1 + rng.below (1 + (int) (3.0 * iNow + 0.5));
            double t = 0.0;
            for (int k = 0; k < n; ++k)
            {
                enqueue (tSteel, t, x + rng.bip() * 1.5, y + rng.bip() * 1.5, 1.0, k == 0 ? 1.0 : 0.6 + 0.4 * rng.uni());
                t += 0.09 + 0.26 * rng.uni() * (0.5 + variation);
            }
        }

        void scheduleVolley()
        {
            const int n = 2 + rng.below (4 + (int) (24.0 * iNow * lvl[uArchers]));
            for (int k = 0; k < n; ++k) scheduleArrow (0.15 + rng.uni() * (0.2 + 0.9 * variation));
        }

        // each arrow leaves from the archers' ranks; it is heard once its sound has reached you
        void scheduleArrow (double delayS)
        {
            double x, y;
            unitPoint (uArchers, x, y, 1.0 + 0.2 * rng.uni());
            enqueue (tArrow, delayS, x, y);
        }

        // a charge: a gallop that sweeps across the field and closes in, with thunder under it
        void scheduleCharge()
        {
            const double side = rng.chance (0.5) ? 1.0 : -1.0;
            const double sweep = 0.25 + 0.9 * spread;
            const double th0 = bear[uCavalry] - side * sweep, th1 = bear[uCavalry] + side * sweep;
            const double r0 = std::max (6.0, dist[uCavalry]);
            const int beats = std::min (28, 10 + rng.below (8 + (int) (10.0 * iNow)));
            const double stride = 0.17 + 0.07 * rng.uni();
            const double lead = 0.4 + 0.5 * lvl[uCavalry];
            std::array<double, 28> px {}, py {}, pt {};
            double t = 0.0;
            for (int k = 0; k < beats; ++k)
            {
                const double u = beats > 1 ? (double) k / (beats - 1) : 0.0;
                const double th = th0 + (th1 - th0) * u;
                const double r = std::max (4.0, r0 * (1.0 - 0.3 * u) * (1.0 + rng.bip() * 0.05));
                px[(size_t) k] = r * std::sin (th); py[(size_t) k] = r * std::cos (th);
                tidePoint (px[(size_t) k], py[(size_t) k]);
                pt[(size_t) k] = t;
                t += stride * (0.9 + 0.2 * rng.uni());
            }
            for (int k = 0; k < beats; ++k)
            {
                const int k1 = std::min (beats - 1, k + 1), k0 = k1 == k ? std::max (0, k - 1) : k;   // the way it is going
                const double dtk = std::max (0.05, pt[(size_t) k1] - pt[(size_t) k0]);
                const double vx = (px[(size_t) k1] - px[(size_t) k0]) / dtk, vy = (py[(size_t) k1] - py[(size_t) k0]) / dtk;
                const double u = beats > 1 ? (double) k / (beats - 1) : 0.0;
                const int riders = 1 + rng.below (1 + (int) (2.0 * lvl[uCavalry] + 0.5));
                for (int h = 0; h < riders; ++h)
                    enqueue (tHoof, pt[(size_t) k] + h * 0.025 * rng.uni(), px[(size_t) k] + rng.bip() * 4.0, py[(size_t) k] + rng.bip() * 4.0,
                             0.55 + 0.25 * rng.uni(), lead * (0.5 + 0.5 * rng.uni()) * (0.7 + 0.5 * u), vx, vy);
                if (k % 3 == 2 && rng.chance (0.6))
                    enqueue (tSteel, pt[(size_t) k] + 0.05, px[(size_t) k], py[(size_t) k], 1.0, 0.25 + 0.2 * rng.uni(), vx, vy);
            }
            // the thunder of it, carried along the sweep
            const double tot = pt[(size_t) (beats - 1)];
            enqueue (tThunder, 0.0, px[0], py[0], 1.0, lvl[uCavalry], (px[(size_t) (beats - 1)] - px[0]) / std::max (0.3, tot),
                     (py[(size_t) (beats - 1)] - py[0]) / std::max (0.3, tot), true, 0.0, 0.0, tot);
            cavBusy = tot + 0.5;
        }

        // siege fire: it leaves the engines (a thump, heard after its time of flight), the shell
        // tumbles overhead, and lands among the lines (or, now and then, near you)
        void scheduleBlast()
        {
            double sx, sy, px, py;
            unitPoint (uSiege, sx, sy, 1.0);
            if (lvl[uWall] > 0.0 && rng.chance (0.7)) unitPoint (uWall, px, py, 1.0);
            else nearYou (25.0 + 65.0 * rng.uni(), rng.bip() * 1.4, px, py);
            addFlash (sx, sy);
            enqueue (tBlast, rangeTo (sx, sy) / 343.0, sx, sy, 1.0, 1.0, 0.0, 0.0, false);
            enqueue (tShell, 0.05, sx, sy, 1.0, 1.0, 0.0, 0.0, true, px, py);
        }

        Ev* freeEvent()
        {
            for (auto& e : ev) if (! e.on) return &e;
            // steal the quietest wash or the oldest event
            Ev* best = nullptr;
            for (auto& e : ev) if (e.type == tWash && (best == nullptr || e.energy < best->energy)) best = &e;
            if (best != nullptr) return best;
            for (auto& e : ev) if (best == nullptr || e.age > best->age) best = &e;
            return best;
        }

        // Put a sound in the WORLD; what you hear is where it is from where YOU are,
        // facing the way you face (so walking past a regiment swings it around you).
        void place (Ev& e, double wx, double wy, double wz = 0.0)
        {
            e.x = wx; e.y = wy; e.wz = wz;
            const double dx = wx - lx, dy = wy - ly;
            const double x = dx * std::cos (lh) - dy * std::sin (lh);      // to your right
            const double y = dx * std::sin (lh) + dy * std::cos (lh);      // ahead of you
            const double ground = std::max (1.0, std::hypot (x, y));
            const double r = std::max (1.0, std::sqrt (x * x + y * y + wz * wz));
            e.r = r;
            const double rear = sk::clampd (-y / ground, 0.0, 1.0);
            const double pan = sk::clampd (x / ground, -1.0, 1.0) * (0.3 + 0.7 * width);
            sk::panGains (pan, e.gL, e.gR);
            const double az = std::atan2 (x, y), el = std::atan2 (wz, ground);
            spatial.place (e.pan, az, el, e.gL, e.gR);
            spatial.place (e.panRL, az - 0.5, el, 0.5 + 0.5 * e.gL, 0.0);   // blast rumble: wide, leaning toward the blast
            spatial.place (e.panRR, az + 0.5, el, 0.0, 0.5 + 0.5 * e.gR);
            if (spatial.binaural())
            {
                auto& o = objs[(size_t) (&e - &ev[0])];
                if (e.fresh) { o.reset(); e.fresh = false; }
                o.set (std::atan2 (x * (0.3 + 0.7 * width), y), el, r);
            }
            e.dg = sk::distanceGain (r, 10.0, 0.75) * (1.0 - 0.2 * rear);
            const double lp = sk::airCutoff (r, 0.5 + 0.9 * air) * (1.0 - 0.4 * rear);
            e.lpA.c = e.lpB.c = sk::lpCoef (std::max (lp, 300.0), sr);
            e.send = 0.15 + 0.85 * std::min (r / 160.0, 1.0);
            if (! e.placed) { e.placed = true; e.panNow = e.pan; e.rlNow = e.panRL; e.rrNow = e.panRR; e.prevR = r; e.dgS = e.dg; }
        }

        // Move a sound and let its pitch follow how fast it is closing on (or leaving) you: true doppler.
        void moveTo (Ev& e, double x, double y, double z)
        {
            const bool had = e.placed;
            const double rOld = e.r;
            place (e, x, y, z);
            if (! had) return;
            const double vr = (e.r - rOld) / (kCtl / sr);
            e.dop += (sk::clampd (343.0 / (343.0 + vr), 0.8, 1.25) - e.dop) * 0.35;
            if (e.type != tArrow && e.type != tShell && e.type != tBlast && e.type != tThunder) e.rate = e.baseRate * e.dop;
        }

        void startSlot (Ev& e, int slot, double rate, double maxLenS)
        {
            e.slot = slot;
            e.pos = (double) slot * cap;
            const double len = meta (slot, 0);
            const double playLen = std::min (len, maxLenS * sr * rate);
            e.end = e.pos + playLen;
            e.fade = std::min (playLen * 0.3, 0.012 * sr * rate);
            e.rate = e.baseRate = rate;
            e.gain = 1.0 / std::max ((double) meta (slot, 1), 0.05);   // (distance is applied as it plays, so a moving sound gets louder and quieter)
            e.hp.s = 0.0; e.hp.c = 0.0;
            e.ringAmt = 0.0; e.tail = 0;
            e.energy = 0.0; e.age = 0.0;
        }

        void spawn (const Pending& q)
        {
            if (q.type == tArrow) { spawnArrow (q); return; }
            if (q.type == tShell) { spawnShell (q); return; }
            const int slot = pickSlot();
            if (slot < 0 && q.type != tBlast && q.type != tThunder) return;
            Ev* e = freeEvent();
            if (e == nullptr) return;
            *e = Ev {};
            e->on = true;
            e->type = q.type;
            e->vx = q.vx; e->vy = q.vy;
            double x = q.x, y = q.y;
            if (q.type == tSteel && x == 0.0 && y == 0.0) frontPoint (x, y, true);
            place (*e, x, y);

            const double v = variation;
            if (q.type == tSteel)
            {
                const double rate = std::pow (2.0, (rng.bip() * (1.0 + 5.0 * v)) / 12.0);
                startSlot (*e, slot, rate, 0.25 + 1.2 * rng.uni());
                e->gain *= q.gainMul * (0.45 + 0.55 * rng.uni()) * (0.6 + 0.5 * iNow);
                if (ringAmt > 0.0 && rng.chance (0.35 + 0.5 * ringAmt))
                {
                    const double f0 = 600.0 + 1900.0 * rng.uni();
                    const double ratios[3] = { 1.0, 2.32 + 0.3 * rng.bip() * v, 4.25 + 0.6 * rng.bip() * v };
                    const double dec = 0.25 + 0.9 * rng.uni();
                    for (int k = 0; k < 3; ++k) e->ring[(size_t) k].set (sr, f0 * ratios[k], dec / (1.0 + k * 0.6), 1.0);
                    e->ringAmt = ringAmt * 0.8;
                    e->tail = (int) (dec * sr);
                }
            }
            else if (q.type == tHoof)
            {
                const double rate = q.rateMul * std::pow (2.0, rng.bip() * (0.5 + 2.0 * v) / 12.0);
                startSlot (*e, slot, rate, 0.1 + 0.12 * rng.uni());
                e->gain *= q.gainMul * (0.5 + 0.5 * rng.uni());
                e->hp.c = sk::lpCoef (70.0, sr);
            }
            else if (q.type == tImpact)
            {
                const double rate = q.rateMul * std::pow (2.0, rng.bip() * (0.5 + 3.0 * v) / 12.0);
                startSlot (*e, slot, rate, 0.08 + 0.1 * rng.uni());
                e->gain *= q.gainMul * (0.4 + 0.5 * rng.uni());
                e->hp.c = sk::lpCoef (250.0, sr);
            }
            else if (q.type == tBlast)
            {
                if (slot >= 0)
                {
                    const double rate = 0.3 + 0.25 * rng.uni();
                    startSlot (*e, slot, rate, 2.5);
                    e->gain *= 1.4;
                }
                else e->pos = e->end = 0.0;
                e->lpA.c = e->lpB.c = sk::lpCoef (300.0 + 600.0 * rng.uni(), sr);
                e->rLevel = std::min (0.5, 0.9 * std::sqrt (e->dg)) * (0.5 + 0.5 * iNow) * 0.5;
                e->rAtt = 1.0 - sk::timeCoef (0.03, sr);
                e->rDec = sk::timeCoef (0.8 + 1.4 * rng.uni(), sr);
                e->rEnv = 0.0; e->rRising = true;
                e->rLp.c = e->rLp2.c = sk::lpCoef (70.0 + 80.0 * rng.uni(), sr);
                e->send = std::max (e->send, 0.7);
            }
            else if (q.type == tThunder)   // a charge's thunder: swells, holds while it lasts, rolls away
            {
                e->pos = e->end = 0.0;
                e->rLevel = std::min (0.5, 0.9 * std::sqrt (e->dg)) * (0.4 + 0.6 * q.gainMul) * 0.5;
                e->rAtt = 1.0 - sk::timeCoef (0.6, sr);
                e->rDec = sk::timeCoef (1.0 + 0.8 * rng.uni(), sr);
                e->rHold = q.dur;
                e->rEnv = 0.0; e->rRising = true;
                e->rLp.c = e->rLp2.c = sk::lpCoef (90.0 + 80.0 * rng.uni(), sr);
                e->send = std::max (e->send, 0.5);
            }
        }

        void spawnWash()
        {
            const int slot = pickSlot();
            if (slot < 0) return;
            Ev* e = nullptr;
            for (auto& x : ev) if (! x.on) { e = &x; break; }
            if (e == nullptr) return;
            *e = Ev {};
            e->on = true;
            e->type = tWash;
            const double r = farR * 0.9 + 30.0 + 100.0 * rng.uni();
            const double th = meanBear + rng.bip() * (0.4 + 1.0 * spread);
            double wx = r * std::sin (th), wy = r * std::cos (th);
            tidePoint (wx, wy);
            place (*e, wx, wy);
            startSlot (*e, slot, 0.6 + 0.5 * rng.uni(), 0.15 + 0.45 * rng.uni());
            // start somewhere inside the slice
            const double len = e->end - e->pos;
            const double skip = len * 0.5 * rng.uni();
            e->pos += skip;
            e->gain *= clamor * (0.5 + surge) * 0.45;
            e->lpA.c = e->lpB.c = sk::lpCoef (600.0 + 1000.0 * rng.uni(), sr);
            e->fade = std::min ((e->end - e->pos) * 0.4, 0.05 * sr);
        }

        // an arrow: it leaves the ranks, climbs and falls on a real arc, and its whistle bends
        // with its real speed toward or away from you; some fly past behind you
        void spawnArrow (const Pending& q)
        {
            Ev* e = freeEvent();
            if (e == nullptr) return;
            *e = Ev {};
            e->on = true;
            e->type = tArrow;
            e->x0 = q.x; e->y0 = q.y;
            double r1, th1;
            if (rng.chance (0.3)) { r1 = 10.0 + 30.0 * rng.uni(); th1 = (rng.chance (0.5) ? 1.0 : -1.0) * (2.6 + 0.5 * rng.uni()); }
            else { r1 = 2.0 + std::max (3.0, std::min (dist[uArchers], 120.0) * 0.5) * rng.uni(); th1 = rng.bip() * 2.6; }
            nearYou (r1, th1, e->x1, e->y1);
            const double len = std::hypot (e->x1 - e->x0, e->y1 - e->y0);
            e->dur = sk::clampd (len / (55.0 + 35.0 * rng.uni()) + (r1 - rangeTo (e->x0, e->y0)) / 343.0, 0.45, 3.4);
            e->apex = len * 0.18 * (0.6 + 0.8 * rng.uni());
            e->t = 0.0;
            e->fc = 2200.0 + 2800.0 * rng.uni();
            e->child = rng.chance (0.85);
            e->gain = 0.55 + 0.45 * rng.uni();
            e->x = e->x0; e->y = e->y0;
            updatePath (*e);
        }

        // a siege shell: a low tumbling rush that arcs high over the field and falls, its pitch sinking as it comes down
        void spawnShell (const Pending& q)
        {
            Ev* e = freeEvent();
            if (e == nullptr) return;
            *e = Ev {};
            e->on = true;
            e->type = tShell;
            e->x0 = q.x; e->y0 = q.y; e->x1 = q.x1; e->y1 = q.y1;
            const double len = std::hypot (e->x1 - e->x0, e->y1 - e->y0);
            e->dur = sk::clampd (len / (45.0 + 25.0 * rng.uni()) + 0.8 + (rangeTo (e->x1, e->y1) - rangeTo (e->x0, e->y0)) / 343.0, 1.4, 5.5);
            e->apex = 0.25 * len + 15.0;
            e->t = 0.0;
            e->gain = 0.8;
            e->x = e->x0; e->y = e->y0;
            updatePath (*e);
        }

        void updatePath (Ev& e)
        {
            const double u = sk::clampd (e.t / e.dur, 0.0, 1.0);
            moveTo (e, e.x0 + (e.x1 - e.x0) * u, e.y0 + (e.y1 - e.y0) * u, e.apex * 4.0 * u * (1.0 - u));
            const double fc = e.type == tShell ? 700.0 - 420.0 * u : e.fc;
            e.bp.bandpass (sr, fc * e.dop, e.type == tShell ? 1.0 : 2.2);
            if (e.type == tShell && ! e.flashed && e.t >= e.dur - rangeTo (e.x1, e.y1) / 343.0) { e.flashed = true; addFlash (e.x1, e.y1); }
        }

        void finishPath (double x1, double y1, int type, bool child)
        {
            if (type == tArrow)
            {
                if (child)
                {
                    Pending q { true, 0, tImpact, x1, y1, 1.4 + 0.8 * rng.uni(), 0.5 };
                    spawn (q);
                }
                return;
            }
            Pending b {};   // the shell lands
            b.on = true; b.type = tBlast; b.x = x1; b.y = y1;
            spawn (b);
            const int nd = 2 + rng.below (4);
            for (int k = 0; k < nd; ++k)
                enqueue (tImpact, 0.4 + 2.0 * rng.uni(), x1 + rng.bip() * 12.0, y1 + rng.bip() * 12.0, 1.4 + 0.6 * rng.uni(), 0.25, 0.0, 0.0, false);
        }

        inline double renderPath (Ev& e)
        {
            e.t += 1.0 / sr;
            const double u = e.t / e.dur;
            if (u >= 1.0)
            {
                e.on = false;
                finishPath (e.x1, e.y1, e.type, e.child);
                return 0.0;
            }
            e.dgS += (e.dg - e.dgS) * 0.01;
            if (e.type == tArrow)
            {
                const double env = std::min (1.0, u * 5.0) * std::min (1.0, (1.0 - u) * 12.0) * (0.3 + 0.7 * u * u);
                const double s = e.bp.process (rng.bip()) * env * e.gain * e.dgS * 1.1;
                return e.lpB.process (e.lpA.process (s));
            }
            const double env = std::min (1.0, u * 6.0) * (0.15 + 0.85 * u * u);
            const double n = e.rBrown.process (rng.bip());
            const double s = e.bp.process (n * 4.0 + rng.bip() * 0.3) * env * e.gain * e.dgS * 1.8;
            return e.lpB.process (e.lpA.process (s));
        }

        inline double renderSlot (Ev& e)
        {
            double s = 0.0;
            const double start = (double) e.slot * cap;
            if (e.pos < e.end)
            {
                const int i0 = (int) e.pos;
                const double fr = e.pos - i0;
                const float* a = mAudio.data();
                const int i1 = std::min (i0 + 1, std::min ((int) e.end, (e.slot + 1) * cap - 1));
                const double x = a[(size_t) i0] * (1.0 - fr) + a[(size_t) i1] * fr;
                const double fi = std::min (1.0, (e.pos - start + 1.0) / (0.0008 * sr));
                const double fo = std::min (1.0, (e.end - e.pos) / std::max (1.0, e.fade));
                e.dgS += (e.dg - e.dgS) * 0.01;
                s = x * e.gain * e.dgS * fi * fo;
                e.pos += e.rate;
            }
            else if (e.type != tBlast && e.type != tThunder && e.tail <= 0)
            {
                e.on = false;
                return 0.0;
            }

            if (e.ringAmt > 0.0)
            {
                const double rin = s * e.ringAmt;
                s += e.ring[0].process (rin) + e.ring[1].process (rin) * 0.7 + e.ring[2].process (rin) * 0.45;
                if (e.pos >= e.end) --e.tail;
            }
            else if (e.pos >= e.end) e.tail = 0;

            if (e.hp.c > 0.0) s -= e.hp.process (s);
            return e.lpB.process (e.lpA.process (s));
        }

        inline void renderRumble (Ev& e, double& l, double& r)
        {
            if (e.rRising) { e.rEnv += (1.0 - e.rEnv) * e.rAtt; if (e.rEnv > 0.98) e.rRising = false; }
            else if (e.age >= e.rHold) e.rEnv *= e.rDec;
            if (! e.rRising && e.rEnv < 2.0e-3 && e.pos >= e.end) { e.on = false; l = r = 0.0; return; }
            const double g = e.rEnv * e.rLevel * 1.2;
            l = e.rLp.process (e.rBrown.process (rng.bip())) * g;
            r = e.rLp2.process (e.rBrown2.process (rng.bip())) * g;
        }

        //======================================================================
        // Starter hits so the plugin makes sound before anything is captured.
        void makeStarters()
        {
            sk::Rng r; r.seed (99u);
            auto slotPtr = [this] (int s) { return mAudio.data() + (size_t) s * (size_t) cap; };
            auto finish = [this] (int s, int len)
            {
                float* d = mAudio.data() + (size_t) s * (size_t) cap;
                float pk = 0.0f;
                for (int i = 0; i < len; ++i) pk = std::max (pk, std::abs (d[i]));
                if (pk > 0.0f) for (int i = 0; i < len; ++i) d[i] *= 0.9f / pk;
                const int fadeN = (int) (0.01 * sr);
                for (int i = 0; i < fadeN; ++i) d[len - 1 - i] *= (float) i / (float) fadeN;
                setMeta (s, (float) len, 0.9f, 2.0f);
            };
            auto partial = [this] (double f, double dec, double t) { return std::sin (sk::twoPi * f * t) * std::exp (-t / dec); };

            // only fill empty / starter slots
            int s = 0;
            auto nextFree = [&] { while (s < SLOTS && meta (s, 0) > 1.0f && meta (s, 2) < 1.5f) ++s; return s < SLOTS ? s++ : -1; };

            if (int k = nextFree(); k >= 0)   // cinematic sword clang
            {
                const int len = (int) (1.3 * sr); float* d = slotPtr (k);
                const double fr[8] = { 440, 1150, 2280, 3720, 5100, 6850, 8400, 10200 };
                const double dc[8] = { 1.1, 0.75, 0.45, 0.3, 0.2, 0.12, 0.08, 0.05 };
                const double am[8] = { 1.0, 0.85, 0.65, 0.5, 0.4, 0.28, 0.18, 0.1 };
                sk::Biquad metalHp; metalHp.highpass (sr, 800.0, 1.4);
                for (int i = 0; i < len; ++i)
                {
                    const double t = i / sr;
                    double x = r.bip() * std::exp (-t / 0.003) * 1.2; // initial steel friction transient
                    for (int p = 0; p < 8; ++p) x += am[p] * partial (fr[p] * (1.0 + 0.02 * std::sin(t * 40.0)), dc[p], t);
                    x = metalHp.process (x);
                    d[i] = (float) x;
                }
                finish (k, len);
            }
            if (int k = nextFree(); k >= 0)   // heavy shield thud & hide impact
            {
                const int len = (int) (0.6 * sr); float* d = slotPtr (k);
                sk::Lp1 lp; lp.c = sk::lpCoef (900.0, sr);
                sk::Biquad bp; bp.bandpass (sr, 350.0, 1.8);
                for (int i = 0; i < len; ++i)
                {
                    const double t = i / sr;
                    double sub = std::sin (sk::twoPi * 55.0 * t) * std::exp (-t / 0.18) * 1.5; // heavy sub-bass thud
                    double impact = bp.process (r.bip()) * std::exp (-t / 0.04) * 2.2;
                    double wood = partial (140.0, 0.09, t) * 0.8 + lp.process (r.bip()) * std::exp (-t / 0.08);
                    d[i] = (float) (sub + impact + wood);
                }
                finish (k, len);
            }
            if (int k = nextFree(); k >= 0)   // chainmail clank
            {
                const int len = (int) (0.7 * sr); float* d = slotPtr (k);
                const double ringFr[6] = { 2100, 3150, 4200, 5300, 6400, 7800 };
                for (int i = 0; i < len; ++i)
                {
                    const double t = i / sr;
                    double ringSum = 0;
                    for (int rf = 0; rf < 6; ++rf)
                        ringSum += std::sin (sk::twoPi * ringFr[rf] * (1.0 + 0.005 * r.bip()) * t) * std::exp (-t / (0.08 + rf * 0.02));
                    d[i] = (float) (ringSum * 0.35 + r.bip() * std::exp (-t / 0.006) * 0.8);
                }
                finish (k, len);
            }
            if (int k = nextFree(); k >= 0)   // heavy axe chop & wood split
            {
                const int len = (int) (0.5 * sr); float* d = slotPtr (k);
                sk::Biquad bp; bp.bandpass (sr, 850.0, 1.5);
                sk::Lp1 lp; lp.c = sk::lpCoef (400.0, sr);
                for (int i = 0; i < len; ++i)
                {
                    const double t = i / sr;
                    double blade = bp.process (r.bip()) * std::exp (-t / 0.04) * 2.8;
                    double body = partial (220.0, 0.06, t) * 1.1 + lp.process (r.bip()) * std::exp (-t / 0.07);
                    d[i] = (float) (blade + body);
                }
                finish (k, len);
            }
            if (int k = nextFree(); k >= 0)   // cinematic siege explosion / boom
            {
                const int len = (int) (1.6 * sr); float* d = slotPtr (k);
                sk::Brown br; sk::Lp1 lp; lp.c = sk::lpCoef (600.0, sr);
                for (int i = 0; i < len; ++i)
                {
                    const double t = i / sr;
                    double subPitch = 32.0 + 45.0 * std::exp (-t / 0.12);
                    double sub = std::sin (sk::twoPi * subPitch * t) * std::exp (-t / 0.55) * 2.2;
                    double crunch = lp.process (br.process (r.bip())) * std::exp (-t / 0.35) * 2.5;
                    d[i] = (float) (sub + crunch);
                }
                finish (k, len);
            }
        }

        //======================================================================
        double sr = 48000.0;
        int cap = 72000;
        std::vector<float> mAudio, mMeta;
        sk::Ring inRing;
        sk::Fdn8 reverb;
        sk::Limiter limiter;
        sk::Env fast, slow;
        sk::Drift surgeDrift;
        sk::Lp1 revHp, rumbleLp, rumbleLp2;
        sk::Brown brown, brown2;
        std::array<sk::Occluder, sk::MaxV> occ;
        std::array<sk::Occluder, 2> occE;
        std::array<sk::BinObj, MAXE> objs;
        sk::Spatial spatial;
        sk::Bus bus;
        sk::Pan bedL, bedR;

        void makeBeds() { spatial.bed (bedL, -1, 1.0, 0.0); spatial.bed (bedR, 1, 0.0, 1.0); }
        sk::Rng rng;
        std::array<Ev, MAXE> ev {};
        std::array<Pending, MAXQ> queue {};
        std::array<Flash, NFLASH> flashes {};
        std::array<float, kNumParams> last {};
        bool dirty = true, captureAllowed = true, recording = false, listen = true;
        int ctl = 0, recSlot = 0, recLen = 0, quiet = 0, refractory = 0, nextSlot = 0;
        double recPeak = 0.0;

        double intensity = 0.55, spread = 0.4, surgeAmt = 0.45;
        double width = 0.85, ringAmt = 0.4, variation = 0.6, air = 0.6;   // fixed
        std::array<double, kUnits> lvl {}, dist {}, bear {}, pulse {};
        double meanBear = 0.0, meanDist = 60.0, farR = 60.0, cavBusy = 0.0, centX = 0.0, centY = 60.0;
        // you on your route, and the tide
        double journeyP = 0.0, reach = 150.0, walkS = 0.0, tide = 0.0, ebb = 0.35, tideNow = 0.0, walkT = 0.0;
        double lx = 0.0, ly = 0.0, lh = 0.0;
        int route = 0;
        bool lMoved = false;
        sk::Drift ebbDrift;
        double clamor = 0.3, sens = 0.5, revAmt = 0.25;
        double levelLin = 1.0, dryAmt = 0.0, surge = 0.5, iNow = 0.5;
    };
}
