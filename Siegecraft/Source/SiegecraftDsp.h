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
        static constexpr int SLOTS = 16, MAXE = 48, MAXQ = 96, NWASH = 6, NFLASH = 8;
        enum Type { tSteel = 0, tArrow = 1, tImpact = 2, tBlast = 3, tWash = 4, tHoof = 5 };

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
            double sx = 0.0, sy = 0.0, sw = 0.0, dsum = 0.0;
            farR = 60.0;
            for (int u = 0; u < kUnits; ++u)
            {
                lvl[(size_t) u]  = v[unitLevel (u)] / 100.0;
                dist[(size_t) u] = v[unitDist (u)];
                bear[(size_t) u] = v[unitBear (u)] * sk::twoPi / 360.0;
                const double l = lvl[(size_t) u];
                sx += l * std::sin (bear[(size_t) u]); sy += l * std::cos (bear[(size_t) u]);
                sw += l; dsum += l * dist[(size_t) u];
                if (l > 0.0) farR = std::max (farR, dist[(size_t) u]);
            }
            meanBear = sw > 0.0 ? std::atan2 (sx, sy) : 0.0;
            meanDist = sw > 0.0 ? dsum / sw : 60.0;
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
                if (e.type == tArrow) s = renderArrow (e);
                else s = renderSlot (e);
                if (e.type == tBlast && e.on)
                {
                    // wide, decorrelated rumble leaning toward the blast
                    double rl = 0.0, rr = 0.0;
                    renderRumble (e, rl, rr);
                    bus.add (rl, e.panRL);
                    bus.add (rr, e.panRR);
                    rev  += (rl + rr) * 0.5 * e.send;
                    e.energy = 0.995 * e.energy + 0.005 * std::abs (rl);
                }
                e.energy = 0.995 * e.energy + 0.005 * std::abs (s);
                if (bin) objs[(size_t) (&e - &ev[0])].process (s, 1.0, bus.earL, bus.earR);   // straight to the ears
                else bus.add (s, e.pan);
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
            // blast rumble
            double rEnv = 0, rAtt = 0, rDec = 0, rLevel = 0; bool rRising = true; sk::Lp1 rLp, rLp2; sk::Brown rBrown, rBrown2;
        };

        struct Pending { bool on = false; int count = 0, type = 0; double x = 0, y = 0, rateMul = 1, gainMul = 1; };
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
                if (e.on)
                {
                    e.age += dt;
                    if (e.type == tArrow) updateArrow (e);
                }
        }

        void enqueue (int type, double delayS, double x, double y, double rateMul = 1.0, double gainMul = 1.0)
        {
            for (auto& q : queue)
                if (! q.on)
                {
                    q = { true, (int) (delayS * sr), type, x, y, rateMul, gainMul };
                    return;
                }
        }

        // a point around a regiment's place: spread widens the angle and the depth
        void unitPoint (int u, double& x, double& y, double radialMul = 1.0)
        {
            double r = dist[(size_t) u] * radialMul * (1.0 + rng.bip() * (0.05 + 0.4 * spread));
            r = std::max (3.0, r);
            const double th = bear[(size_t) u] + rng.bip() * (0.12 + 1.1 * spread);
            x = r * std::sin (th);
            y = r * std::cos (th);
        }

        void frontPoint (double& x, double& y, bool allowMelee)   // the Shield Wall (the odd one breaks through)
        {
            unitPoint (uWall, x, y);
            if (allowMelee && rng.chance (0.08 * iNow))
            {
                const double r = 4.0 + 8.0 * rng.uni(), th = std::atan2 (x, y);
                x = r * std::sin (th); y = r * std::cos (th);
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

        void scheduleArrow (double delayS) { enqueue (tArrow, delayS, 0.0, 0.0); }

        // a charge: a gallop that sweeps across the field and closes in
        void scheduleCharge()
        {
            const double side = rng.chance (0.5) ? 1.0 : -1.0;
            const double sweep = 0.25 + 0.9 * spread;
            const double th0 = bear[uCavalry] - side * sweep, th1 = bear[uCavalry] + side * sweep;
            const double r0 = std::max (6.0, dist[uCavalry]);
            const int beats = 10 + rng.below (8 + (int) (10.0 * iNow));
            const double stride = 0.17 + 0.07 * rng.uni();
            const double lead = 0.4 + 0.5 * lvl[uCavalry];
            double t = 0.0;
            for (int k = 0; k < beats; ++k)
            {
                const double u = beats > 1 ? (double) k / (beats - 1) : 0.0;
                const double th = th0 + (th1 - th0) * u;
                const double r = std::max (4.0, r0 * (1.0 - 0.3 * u) * (1.0 + rng.bip() * 0.05));
                const int riders = 1 + rng.below (1 + (int) (2.0 * lvl[uCavalry] + 0.5));
                for (int h = 0; h < riders; ++h)
                    enqueue (tHoof, t + h * 0.025 * rng.uni(), r * std::sin (th) + rng.bip() * 4.0, r * std::cos (th) + rng.bip() * 4.0,
                             0.55 + 0.25 * rng.uni(), lead * (0.5 + 0.5 * rng.uni()) * (0.7 + 0.5 * u));
                if (k % 3 == 2 && rng.chance (0.6))
                    enqueue (tSteel, t + 0.05, r * std::sin (th), r * std::cos (th), 1.0, 0.25 + 0.2 * rng.uni());
                t += stride * (0.9 + 0.2 * rng.uni());
            }
            cavBusy = t + 0.5;
        }

        void scheduleBlast()
        {
            double x, y;
            unitPoint (uSiege, x, y, 1.0);
            const double r = std::hypot (x, y);
            for (auto& f : flashes)
                if (f.age > 3.0) { f = { x, y, 0.0 }; break; }
            const double flight = r / 343.0;
            enqueue (tBlast, flight, x, y);
            // debris and stones falling after
            const int nd = 2 + rng.below (4);
            for (int k = 0; k < nd; ++k)
                enqueue (tImpact, flight + 0.5 + 2.0 * rng.uni(), x + rng.bip() * 12.0, y + rng.bip() * 12.0, 1.4 + 0.6 * rng.uni(), 0.25);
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

        void place (Ev& e, double x, double y)
        {
            e.x = x; e.y = y;
            const double r = std::max (1.0, std::hypot (x, y));
            const double rear = sk::clampd (-y / r, 0.0, 1.0);
            const double pan = sk::clampd (x / r, -1.0, 1.0) * (0.3 + 0.7 * width);
            sk::panGains (pan, e.gL, e.gR);
            const double az = std::atan2 (x, y);
            spatial.place (e.pan, az, 0.0, e.gL, e.gR);
            spatial.place (e.panRL, az - 0.5, 0.0, 0.5 + 0.5 * e.gL, 0.0);   // blast rumble: wide, leaning toward the blast
            spatial.place (e.panRR, az + 0.5, 0.0, 0.0, 0.5 + 0.5 * e.gR);
            if (spatial.binaural())
            {
                auto& o = objs[(size_t) (&e - &ev[0])];
                if (e.fresh) { o.reset(); e.fresh = false; }
                o.set (std::atan2 (x * (0.3 + 0.7 * width), y), 0.0, r);
            }
            e.dg = sk::distanceGain (r, 10.0, 0.75) * (1.0 - 0.2 * rear);
            const double lp = sk::airCutoff (r, 0.5 + 0.9 * air) * (1.0 - 0.4 * rear);
            e.lpA.c = e.lpB.c = sk::lpCoef (std::max (lp, 300.0), sr);
            e.send = 0.15 + 0.85 * std::min (r / 160.0, 1.0);
        }

        void startSlot (Ev& e, int slot, double rate, double maxLenS)
        {
            e.slot = slot;
            e.pos = (double) slot * cap;
            const double len = meta (slot, 0);
            const double playLen = std::min (len, maxLenS * sr * rate);
            e.end = e.pos + playLen;
            e.fade = std::min (playLen * 0.3, 0.012 * sr * rate);
            e.rate = rate;
            e.gain = e.dg / std::max ((double) meta (slot, 1), 0.05);
            e.hp.s = 0.0; e.hp.c = 0.0;
            e.ringAmt = 0.0; e.tail = 0;
            e.energy = 0.0; e.age = 0.0;
        }

        void spawn (const Pending& q)
        {
            if (q.type == tArrow) { spawnArrow(); return; }
            const int slot = pickSlot();
            if (slot < 0 && q.type != tBlast) return;
            Ev* e = freeEvent();
            if (e == nullptr) return;
            *e = Ev {};
            e->on = true;
            e->type = q.type;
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
            place (*e, r * std::sin (th), r * std::cos (th));
            startSlot (*e, slot, 0.6 + 0.5 * rng.uni(), 0.15 + 0.45 * rng.uni());
            // start somewhere inside the slice
            const double len = e->end - e->pos;
            const double skip = len * 0.5 * rng.uni();
            e->pos += skip;
            e->gain *= clamor * (0.5 + surge) * 0.45;
            e->lpA.c = e->lpB.c = sk::lpCoef (600.0 + 1000.0 * rng.uni(), sr);
            e->fade = std::min ((e->end - e->pos) * 0.4, 0.05 * sr);
        }

        void spawnArrow()
        {
            Ev* e = freeEvent();
            if (e == nullptr) return;
            *e = Ev {};
            e->on = true;
            e->type = tArrow;
            // from the enemy archers far behind their line...
            unitPoint (uArchers, e->x0, e->y0, 1.0 + 0.2 * rng.uni());
            // ...to somewhere around you (some fly past behind)
            double r1, th1;
            if (rng.chance (0.3)) { r1 = 10.0 + 30.0 * rng.uni(); th1 = (rng.chance (0.5) ? 1.0 : -1.0) * (2.6 + 0.5 * rng.uni()); }
            else { r1 = 2.0 + std::max (3.0, std::min (dist[uArchers], 120.0) * 0.5) * rng.uni(); th1 = rng.bip() * 2.6; }
            e->x1 = r1 * std::sin (th1); e->y1 = r1 * std::cos (th1);
            e->dur = 0.35 + 0.45 * rng.uni();
            e->t = 0.0;
            e->fc = 2200.0 + 2800.0 * rng.uni();
            e->child = rng.chance (0.85);
            e->gain = 0.55 + 0.45 * rng.uni();
            updateArrow (*e);
        }

        void updateArrow (Ev& e)
        {
            const double u = sk::clampd (e.t / e.dur, 0.0, 1.0);
            const double x = e.x0 + (e.x1 - e.x0) * u, y = e.y0 + (e.y1 - e.y0) * u;
            place (e, x, y);
            const double dopp = 1.0 + 0.18 * (1.0 - 2.0 * u);
            e.bp.bandpass (sr, e.fc * dopp, 2.2);
        }

        inline double renderArrow (Ev& e)
        {
            e.t += 1.0 / sr;
            const double u = e.t / e.dur;
            if (u >= 1.0)
            {
                e.on = false;
                if (e.child)
                {
                    Pending q { true, 0, tImpact, e.x1, e.y1, 1.4 + 0.8 * rng.uni(), 0.5 };
                    spawn (q);
                }
                return 0.0;
            }
            const double env = std::min (1.0, u * 5.0) * std::min (1.0, (1.0 - u) * 12.0) * (0.3 + 0.7 * u * u);
            const double s = e.bp.process (rng.bip()) * env * e.gain * e.dg * 1.1;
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
                s = x * e.gain * fi * fo;
                e.pos += e.rate;
            }
            else if (e.type != tBlast && e.tail <= 0)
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
            else e.rEnv *= e.rDec;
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
        double meanBear = 0.0, meanDist = 60.0, farR = 60.0, cavBusy = 0.0;
        double clamor = 0.3, sens = 0.5, revAmt = 0.25;
        double levelLin = 1.0, dryAmt = 0.0, surge = 0.5, iNow = 0.5;
    };
}
