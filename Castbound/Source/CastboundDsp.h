#pragma once

// Castbound DSP: one sound becomes a whole spell, in five stages.
//
//   Charge     - a cloud of grains of your sound gathers around you, rising in
//                pitch and density and closing in on the cast direction, over
//                a riser in the element's colour
//   Cast       - your sound, forward and whole, with a release whoosh
//   Projectile - a granular trail of your sound flies along the path to the
//                target (or from the target to you, Incoming). It is a real
//                moving source: distance, air absorption and time of flight,
//                so the doppler is true
//   Impact     - your sound slowed down and driven, a body thump, a crack and
//                the element's debris, heard from where it lands
//   Aura       - a shimmer tail (the element sets its interval) and the
//                element's lingering texture: crackle, ice tinkles, zaps, a
//                choir or a sub rumble
//
// Your sound lives in memory slot 0 (saved with the session). With nothing
// loaded a built-in "spark" is used, so it makes a spell straight away.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "CastboundParams.h"
#include <array>

namespace cbd
{
    class Dsp
    {
    public:
        static constexpr int NGC = 16, NGT = 8, SLOTS = 1;
        static constexpr double kMaxSeconds = 10.0;

        struct View
        {
            bool active = false, usingStarter = true;
            int castCount = 0, stage = -1, element = 0, memVersion = 0;
            float t = 0, tc = 1, tf = 1, ta = 1, total = 3;
            float srcX = 0, srcY = 1, level = 0;
            std::array<float, 5> stageLevel {};
            float sampleSeconds = 0;
        };

        //======================================================================
        // The flight path (metres; x right, y forward, you at the origin).
        // Used by the engine and by the map, so they always agree.
        static void pathAt (double u, double dist, double angleDeg, double curve, bool incoming, double& x, double& y)
        {
            const double a = angleDeg * sk::pi / 180.0;
            const double tx = dist * std::sin (a), ty = dist * std::cos (a);
            double sx, sy, ex, ey;
            if (incoming) { sx = tx; sy = ty; ex = 0.0; ey = 0.7; }
            else          { sx = 0.0; sy = 0.8; ex = tx; ey = ty; }
            const double dx = ex - sx, dy = ey - sy, len = std::max (1e-6, std::hypot (dx, dy));
            const double nx = dy / len, ny = -dx / len;
            const double off = curve * 0.35 * len * std::sin (sk::pi * u);
            x = sx + dx * u + nx * off;
            y = sy + dy * u + ny * off;
        }

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            cap = (int) (kMaxSeconds * sr);
            mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
            mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            makeStarter();
            moverRing.init ((int) (0.4 * sr) + 64);
            shimRing.init ((int) (0.25 * sr));
            reverb.prepare (sr, 2.2, 31337u);
            limiter.prepare (sr);
            spatial.prepare (sr);
            objMover.prepare (sr);
            fastEnv.set (sr, 0.0008, 0.03);
            slowEnv.set (sr, 0.03, 0.35);
            shimSh.setWindow (0.07 * sr);
            for (auto& r : tinkle) r.reset();
            crackBp.bandpass (sr, 3200.0, 0.9);
            zapHp.c = sk::lpCoef (1500.0, sr);
            choirLp.c = sk::lpCoef (2500.0, sr);
            rumbleLp.c = sk::lpCoef (140.0, sr);
            shimHp.c = sk::lpCoef (160.0, sr);
            reset();
        }

        void reset()
        {
            moverRing.clear(); shimRing.clear(); reverb.reset(); limiter.reset(); objMover.reset();
            for (auto& g : cloud) g.on = false;
            for (auto& g : trail) g.on = false;
            castT = -1; holdoff = 0; ctl = 0; delayNow = 0.0;
            for (auto& r : tinkle) r.reset();
            dirty = true;
        }

        int getLatencySamples() const { return limiter.latency(); }

        void setOutput (sk::OutMode m, double lfe)
        {
            spatial.setLfe (lfe);
            if (m != spatial.mode()) { spatial.setMode (m); objMover.reset(); dirty = true; }
        }

        void regenerate (unsigned int newSeed) { rng.seed (newSeed); }

        void command (int c)
        {
            if (c == cmdCast) startCast();
            else if (c == cmdStop) castT = -1;
        }

        // ---- your sound (saved with the session) ----
        int memSlots() const { return SLOTS; }
        int memSlotCap() const { return cap; }
        std::vector<float>& memAudio() { return mAudio; }
        std::vector<float>& memMeta() { return mMeta; }
        void setCaptureAllowed (bool) {}
        void memorySwapped()
        {
            if ((int) mAudio.size() < SLOTS * cap || (int) mMeta.size() < SLOTS * 3)
            {
                mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
                mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            }
            castT = -1;
            ++memVersion;
        }

        bool usingStarter() const { return mMeta.size() < 3 || mMeta[0] < 64.0f; }

        //======================================================================
        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;

            element   = std::max (0, std::min (5, (int) std::lround (v[pElement])));
            pitchRat  = std::pow (2.0, v[pPitch] / 12.0);
            power     = v[pPower] / 100.0;
            lvCharge  = v[pCharge] / 100.0;
            tCharge   = v[pChargeTime];
            lvCast    = v[pCast] / 100.0;
            lvFlight  = v[pFlight] / 100.0;
            tFlight   = v[pFlightTime];
            lvImpact  = v[pImpact] / 100.0;
            size      = v[pImpactSize] / 100.0;
            lvAura    = v[pAura] / 100.0;
            tAura     = v[pAuraTime];
            incoming  = v[pDirection] > 0.5f;
            distance  = v[pDistance];
            angle     = v[pAngle];
            curve     = v[pCurve] / 100.0;
            inputTrig = v[pTrigger] > 0.5f;
            dryAmt    = v[pDry] / 100.0;
            outGain   = sk::dbToLin (v[pOutput]);
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));

            const auto& e = el();
            tilt.highShelf (sr, 3500.0, e.tiltDb);
            toneLp = sk::lpCoef (e.lpHz, sr);
            shimSh.setCents (e.shimmer * 100.0);
            reverb.set (1.2 + 0.6 * size, std::max (0.3, tAura), e.lpHz * 0.7, 1.2);
            dirty = false;
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            const double mono = 0.5 * (inL + inR);
            if (inputTrig)
            {
                const double fe = fastEnv.process (mono), se = slowEnv.process (mono);
                if (holdoff > 0) --holdoff;
                if (holdoff <= 0 && fe > 0.02 && fe > se * 2.2) { startCast(); holdoff = (int) (0.25 * sr); }
            }

            spatial.begin (bus);
            spatial.begin (tailBus);
            double moverIn = 0.0, send = 0.0;

            if (castT >= 0)
            {
                if (++ctl >= kCtl) { ctl = 0; control(); }
                const double t = castT / sr;
                const auto& e = el();
                const double p = 0.55 + 0.9 * power;

                // ---- 1. charge: the gathering cloud and the riser ----
                if (t < tc && lvCharge > 0.001)
                {
                    const double u = t / std::max (1e-3, tc);
                    double cl = 0.0;
                    for (auto& g : cloud)
                    {
                        if (! g.on) continue;
                        const double w = sk::hann01 ((double) g.n / g.len);
                        const double s = smp (g.pos) * w * g.gain;
                        g.pos += g.inc;
                        if (++g.n >= g.len) g.on = false;
                        bus.add (s, g.pan);
                        cl += s;
                    }
                    // riser: noise through a band-pass climbing with the charge
                    const double n = rng.bip();
                    const double rz = riserBp.process (n) * u * u * 0.6 * lvCharge * (0.5 + 0.5 * power);
                    riserLevel = rz;
                    moverIn += rz + extras (u * u * 0.35 * lvCharge, false);
                    send += cl * 0.3;
                    stageLvl[0] = 0.999f * stageLvl[0] + 0.001f * (float) std::abs (cl + rz);
                }

                // ---- 2. cast: the sound, forward and whole, with a whoosh ----
                if (t >= tc && lvCast > 0.001)
                {
                    const double k = (t - tc);
                    const double pos = k * sr * pitchRat;
                    double s = 0.0;
                    if (pos < len() - 1) s = smp (pos) * lvCast * p;
                    const double wenv = k < 0.35 ? std::exp (-k * 9.0) * std::min (1.0, k * 400.0) : 0.0;
                    if (wenv > 0.0)
                    {
                        whooshBp.bandpass (sr, 5200.0 * std::exp (-k * 7.0) + 400.0, 1.6);
                        s += whooshBp.process (rng.bip()) * wenv * 0.9 * lvCast;
                    }
                    moverIn += s;
                    stageLvl[1] = 0.999f * stageLvl[1] + 0.001f * (float) std::abs (s);
                }

                // ---- 3. projectile: a granular trail in flight ----
                if (t >= tc && t < tc + tf && lvFlight > 0.001)
                {
                    const double u = (t - tc) / std::max (1e-3, tf);
                    double s = 0.0;
                    for (auto& g : trail)
                    {
                        if (! g.on) continue;
                        const double w = sk::hann01 ((double) g.n / g.len);
                        s += smp (g.pos) * w * g.gain;
                        g.pos += g.inc;
                        if (++g.n >= g.len) g.on = false;
                    }
                    const double fade = std::min (1.0, std::min (u * 12.0, (1.0 - u) * 30.0 + 0.15));
                    const double wh = trailBp.process (rng.bip()) * (0.15 + 0.5 * speedNow) * 0.5;
                    s = (s * 0.9 + wh) * lvFlight * fade * p;
                    moverIn += s + extras (0.25 * lvFlight * fade, false);
                    stageLvl[2] = 0.999f * stageLvl[2] + 0.001f * (float) std::abs (s);
                }

                // ---- 4. impact ----
                const double ti = t - (tc + tf);
                if (ti >= 0.0 && lvImpact > 0.001 && ti < 4.0)
                {
                    const double ratio = pitchRat * std::pow (2.0, (-5.0 - 7.0 * size) / 12.0);
                    const double pos = ti * sr * ratio;
                    double s = pos < len() - 1 ? smp (pos) * 1.1 : 0.0;
                    s = sk::sat (s * (1.0 + 3.0 * power)) * 0.8;
                    // body: a falling sine
                    const double bodyDecay = 0.12 + 0.5 * size;
                    const double f0 = (140.0 - 80.0 * size) * (1.0 + 1.5 * std::exp (-ti * 25.0));
                    bodyPh += f0 / sr;
                    if (bodyPh >= 1.0) bodyPh -= 1.0;
                    const double body = sk::sin01 (bodyPh) * std::exp (-ti / bodyDecay) * std::min (1.0, ti * 2000.0) * (0.45 + 0.45 * size);
                    // crack
                    const double crack = ti < 0.06 ? crackHp.process (rng.bip()) * std::exp (-ti * 70.0) * (0.6 + 0.4 * power) : 0.0;
                    double imp = (s + body * 0.9 + crack) * lvImpact * p;
                    imp += extras (lvImpact * std::exp (-ti * 3.0) * 0.8, true);
                    moverIn += imp;
                    send += imp * 0.6;
                    stageLvl[3] = 0.999f * stageLvl[3] + 0.001f * (float) std::abs (imp);
                }

                // ---- 5. aura: the element's lingering texture (the tail follows below) ----
                if (ti >= 0.0 && lvAura > 0.001)
                {
                    const double env = std::exp (-ti / std::max (0.1, tAura * 0.45)) * std::min (1.0, ti * 20.0);
                    const double a = extras (lvAura * env, false) * 0.9;
                    moverIn += a;
                    send += a * 0.8;
                    stageLvl[4] = 0.999f * stageLvl[4] + 0.001f * (float) std::abs (a);
                }

                // ---- the moving source: time of flight, distance, air ----
                moverRing.push (moverIn);
                delayNow += (delayTgt - delayNow) * 0.002;
                double y = moverRing.read (std::max (0.0, delayNow));
                airL.c = airC;
                y = airL.process (y) * distGain;
                // element tone
                const double yt = std::tanh (y * (1.0 + e.drive * power * 2.0)) / (1.0 + e.drive * power * 0.8);
                const double y2 = tilt.process (yt);
                toneS = toneLp * toneS + (1.0 - toneLp) * y2;
                if (spatial.binaural()) objMover.process (toneS, 1.0, bus.earL, bus.earR);
                else
                {
                    sk::approach (panNow, panTgt, 0.004, bus.n);
                    bus.add (toneS, panNow);
                }
                send += toneS * 0.35;
                outLevel = 0.999 * outLevel + 0.001 * std::abs (toneS);

                // aura tail: an FDN with a shifter in its feedback (shimmer)
                const double auraSend = send * (0.25 + 0.9 * lvAura) * (ti >= 0.0 ? 1.0 : 0.35);
                const double back = shimSh.process (shimRing, 1.0);
                const double loop = std::tanh ((back - shimHp.process (back)) * lvAura * 0.45);
                double lines[8], rL = 0.0, rR = 0.0;
                reverb.processMulti (auraSend + loop, lines, rL, rR);
                shimRing.push (0.5 * (rL + rR));
                const double rk = 0.35 + 0.8 * lvAura;
                for (auto& l : lines) l *= rk;
                spatial.reverb (tailBus, lines, rL * rk, rR * rk);
                tailLevel = 0.9995 * tailLevel + 0.0005 * std::abs (rL + rR);

                // the end: a short fade, then everything is cleared for the next cast
                ++castT;
                if (castT > endT)
                {
                    fadeGain = 1.0 - (double) (castT - endT) / (0.6 * sr);
                    if (fadeGain <= 0.0 || (tailLevel < 1.0e-6 && outLevel < 1.0e-6)) finishCast();
                }
            }

            bus.mix (tailBus);
            bus.scaleAll (outGain * (castT >= 0 ? fadeGain : 0.0));
            bus.dryL = inL * dryAmt;
            bus.dryR = inR * dryAmt;
            spatial.render (bus, out);
            limiter.process (out, spatial.outputs());
        }

        // For offline renders: true once a cast has completely finished.
        bool finished() const { return castT < 0; }
        double castLengthSeconds() const { return (double) endT / sr + 0.6; }

        void fillView (View& vw) const
        {
            vw.active = castT >= 0;
            vw.usingStarter = usingStarter();
            vw.castCount = castCount;
            vw.memVersion = memVersion;
            vw.element = element;
            vw.t = castT >= 0 ? (float) (castT / sr) : 0.0f;
            vw.tc = (float) (castT >= 0 ? tc : (lvCharge > 0.001 ? tCharge : 0.0));
            vw.tf = (float) tFlight;
            vw.ta = (float) tAura;
            vw.total = vw.tc + vw.tf + (float) tAura;
            const double t = vw.t;
            vw.stage = castT < 0 ? -1 : (t < tc ? 0 : (t < tc + 0.15 ? 1 : (t < tc + tf ? 2 : (t < tc + tf + 0.4 ? 3 : 4))));
            vw.srcX = (float) srcX; vw.srcY = (float) srcY;
            vw.level = (float) std::min (1.0, outLevel * 12.0);
            for (int i = 0; i < 5; ++i) vw.stageLevel[(size_t) i] = std::min (1.0f, stageLvl[(size_t) i] * 14.0f);
            vw.sampleSeconds = (float) (len() / sr);
        }

    private:
        static constexpr int kCtl = 32;

        struct Grain { bool on = false; double pos = 0, inc = 1, gain = 0; int n = 0, len = 1; sk::Pan pan; };

        struct Element
        {
            double riserLo, riserHi, riserQ, tiltDb, lpHz, drive, shimmer;
            double crackle, tinkle, zap, choir, rumble;
        };

        const Element& el() const
        {
            static const Element e[6] =
            {
                //   riser lo/hi    Q    tilt   lp      drive  shimmer  crackle tinkle zap  choir rumble
                { 300.0, 5200.0, 4.0,  1.0, 16000.0, 0.30,  12.0,    0.0,  0.5,  0.0, 0.15, 0.1 },   // Arcane
                { 180.0, 3000.0, 1.2, -1.0,  9000.0, 0.85,   7.0,    1.0,  0.0,  0.0, 0.0,  0.45 },  // Fire
                { 900.0, 9000.0, 9.0,  4.0, 18000.0, 0.20,  19.0,    0.0,  1.0,  0.0, 0.0,  0.0 },   // Frost
                {  70.0,  900.0, 2.0, -5.0,  3500.0, 0.60, -12.0,    0.0,  0.0,  0.0, 0.2,  1.0 },   // Shadow
                { 600.0, 7500.0, 1.5,  3.0, 16000.0, 0.90,  12.0,    0.35, 0.0,  1.0, 0.0,  0.4 },   // Storm
                { 400.0, 4200.0, 3.0,  2.0, 14000.0, 0.15,  12.0,    0.0,  0.4,  0.0, 1.0,  0.0 },   // Holy
            };
            return e[element];
        }

        int len() const { return usingStarter() ? (int) starter.size() : (int) mMeta[0]; }

        inline double smp (double pos) const
        {
            const float* d = usingStarter() ? starter.data() : mAudio.data();
            const int n = len();
            if (pos < 0.0 || pos >= n - 1) return 0.0;
            const int i = (int) pos;
            const double f = pos - i;
            return d[i] + (d[i + 1] - d[i]) * f;
        }

        // A synthesised spark, so the plugin casts something before you load a sound.
        void makeStarter()
        {
            const int n = (int) (0.9 * sr);
            starter.assign ((size_t) n, 0.0f);
            sk::Rng r; r.seed (777u);
            sk::Biquad bp; bp.bandpass (sr, 2600.0, 1.4);
            double ph = 0.0, ph2 = 0.0;
            for (int i = 0; i < n; ++i)
            {
                const double t = i / sr;
                const double f = 260.0 + 900.0 * std::exp (-t * 5.0) + 120.0 * std::sin (t * 37.0);
                ph += f / sr; ph2 += f * 2.01 / sr;
                const double tone = sk::sin01 (ph + 0.35 * sk::sin01 (ph2)) * 0.6;
                const double nz = bp.process (r.bip()) * std::exp (-t * 14.0) * 0.9;
                const double env = std::min (1.0, t * 300.0) * std::exp (-t * 3.2);
                starter[(size_t) i] = (float) ((tone * env + nz) * 0.7);
            }
        }

        void finishCast()
        {
            castT = -1;
            fadeGain = 1.0;
            reverb.reset(); shimRing.clear(); moverRing.clear();
            tailLevel = outLevel = 0.0;
        }

        void startCast()
        {
            if (castT >= 0) { reverb.reset(); shimRing.clear(); moverRing.clear(); }
            castT = 0;
            fadeGain = 1.0;
            ++castCount;
            tc = lvCharge > 0.001 ? tCharge : 0.0;
            tf = tFlight;
            endT = (long long) ((tc + tf + std::max (0.6, tAura * 1.25) + 0.5) * sr);
            for (auto& g : cloud) g.on = false;
            for (auto& g : trail) g.on = false;
            cloudAcc = trailAcc = 0.0;
            bodyPh = 0.0;
            for (auto& s : stageLvl) s = 0.0f;
            crackHp.highpass (sr, 2200.0, 0.7);
            zapT = -1;
            ctl = kCtl;   // place the source right away
            control();
            delayNow = delayTgt;
            panNow = panTgt;
        }

        // Control rate: where the spell is, and new grains.
        void control()
        {
            const double t = std::max (0.0, castT / sr);
            const auto& e = el();
            const double dt = kCtl / sr;

            // where the sound is coming from
            double u = 0.0;
            if (t >= tc) u = sk::clampd ((t - tc) / std::max (1e-3, tf), 0.0, 1.0);
            double x, y;
            pathAt (u, distance, angle, curve, incoming, x, y);
            if (! incoming && t < tc) { x = 0.0; y = 0.8; }
            speedNow = (t >= tc && t < tc + tf) ? sk::clampd (std::hypot (x - srcX, y - srcY) / dt / 60.0, 0.0, 1.0) : speedNow * 0.9;
            srcX = x; srcY = y;
            const double d = std::max (0.4, std::hypot (x, y));
            const double az = std::atan2 (x, y);
            delayTgt = d / 343.0 * sr;
            distGain = sk::distanceGain (d, 6.0, 0.9) * 1.1;
            airC = sk::lpCoef (sk::airCutoff (d, 1.6), sr);
            const double pan = std::sin (az) * 0.95;
            double gl, gr;
            sk::panGains (pan, gl, gr);
            if (std::cos (az) < 0.0) { gl *= 0.85; gr *= 0.85; }   // a little darker and softer behind you (stereo)
            spatial.place (panTgt, az, 0.0, gl, gr);
            if (spatial.binaural()) objMover.set (az, 0.0, d);

            // the riser climbs with the charge
            if (t < tc)
            {
                const double cu = t / std::max (1e-3, tc);
                const double f = e.riserLo * std::pow (e.riserHi / e.riserLo, cu * cu);
                riserBp.bandpass (sr, f, e.riserQ);

                // the cloud: more grains, higher, closing in on the cast direction
                cloudAcc += dt * (8.0 + 60.0 * cu) * (0.6 + 0.6 * power);
                while (cloudAcc >= 1.0)
                {
                    cloudAcc -= 1.0;
                    spawnCloud (cu);
                }
            }

            // the trail: steady grains while in flight, and a whoosh that rises with speed
            if (t >= tc && t < tc + tf)
            {
                trailBp.bandpass (sr, 900.0 + 2400.0 * speedNow, 1.1);
                trailAcc += dt * 34.0;
                while (trailAcc >= 1.0) { trailAcc -= 1.0; spawnTrail(); }
            }
        }

        void spawnCloud (double cu)
        {
            for (auto& g : cloud)
            {
                if (g.on) continue;
                const int n = len();
                g.len = (int) (rng.range (0.04, 0.12) * sr);
                const double semis = -12.0 + 15.0 * cu + rng.range (-1.5, 1.5);
                g.inc = pitchRat * std::pow (2.0, semis / 12.0);
                if (rng.chance (0.6 * (1.0 - cu))) g.inc = -g.inc;   // early grains often run backwards
                const double span = std::max (0.0, n - 1.0 - std::abs (g.inc) * g.len);
                g.pos = rng.range (0.0, span * (0.4 + 0.6 * cu));
                if (g.inc < 0.0) g.pos += std::abs (g.inc) * g.len;
                g.n = 0;
                g.gain = lvCharge * (0.15 + 0.85 * cu * cu) * 0.45;
                // around you at first, then gathering where the spell will go
                const double castAz = incoming ? std::atan2 (srcX, srcY) : std::atan2 (std::sin (angle * sk::pi / 180.0), std::cos (angle * sk::pi / 180.0));
                const double spread = sk::pi * (1.0 - 0.85 * cu);
                const double az = sk::wrapPi (castAz + rng.bip() * spread);
                double gl, gr;
                sk::panGains (std::sin (az), gl, gr);
                spatial.place (g.pan, az, 0.0, gl, gr);
                g.on = true;
                return;
            }
        }

        void spawnTrail()
        {
            for (auto& g : trail)
            {
                if (g.on) continue;
                const int n = len();
                g.len = (int) (rng.range (0.05, 0.11) * sr);
                g.inc = pitchRat * std::pow (2.0, rng.range (-0.6, 0.6) / 12.0);
                const double span = std::max (0.0, n - 1.0 - g.inc * g.len);
                g.pos = span * rng.range (0.2, 0.75);
                g.n = 0;
                g.gain = 0.5;
                g.on = true;
                return;
            }
        }

        // The element's texture (mono): crackle, ice tinkles, zaps, choir, rumble.
        double extras (double amt, bool burst)
        {
            if (amt < 1.0e-4) return 0.0;
            const auto& e = el();
            double s = 0.0;
            if (e.crackle > 0.0)
            {
                const double rate = (burst ? 140.0 : 50.0) * e.crackle;
                if (rng.chance (rate / sr)) crackKick = rng.range (0.3, 1.0);
                s += crackBp.process (crackKick) * 6.0 * e.crackle;
                crackKick *= 0.2;
            }
            if (e.tinkle > 0.0 && rng.chance ((burst ? 40.0 : 12.0) * e.tinkle / sr))
            {
                auto& r = tinkle[(size_t) (tinkleNext++ % tinkle.size())];
                const double hz = rng.range (2800.0, 9500.0);
                r.set (sr, hz, rng.range (0.08, 0.35), 1.0);
                tinkleKick[(size_t) ((tinkleNext - 1) % tinkle.size())] = rng.range (0.15, 0.4) * std::sin (sk::twoPi * hz / sr) / std::max (1e-6, r.g);
            }
            if (e.tinkle > 0.0)
                for (size_t i = 0; i < tinkle.size(); ++i) { s += tinkle[i].process (tinkleKick[i]) * e.tinkle; tinkleKick[i] = 0.0; }
            if (e.zap > 0.0)
            {
                if (zapT < 0 && rng.chance ((burst ? 18.0 : 6.0) * e.zap / sr)) { zapT = 0; zapLen = (int) (rng.range (0.02, 0.07) * sr); }
                if (zapT >= 0)
                {
                    const double u = (double) zapT / zapLen;
                    zapPh += (3200.0 * std::exp (-u * 3.0) + 120.0) / sr;
                    const double nz = rng.bip();
                    const double z = (sk::sin01 (zapPh) > 0.0 ? 1.0 : -1.0) * 0.3 + (nz - zapHp.process (nz)) * 0.7;
                    s += z * (1.0 - u) * 0.5 * e.zap;
                    if (++zapT >= zapLen) zapT = -1;
                }
            }
            if (e.choir > 0.0)
            {
                const double base = 220.0 * pitchRat * (element == 3 ? 0.5 : 1.0);
                const double ratios[4] = { 1.0, 1.5, 2.0, 2.5198 };
                double c = 0.0;
                for (int k = 0; k < 4; ++k)
                {
                    choirPh[(size_t) k] += base * ratios[k] * (1.0 + 0.003 * sk::sin01 (choirPh[(size_t) k] * 0.001 + k)) / sr;
                    if (choirPh[(size_t) k] >= 1.0) choirPh[(size_t) k] -= 1.0;
                    c += sk::sin01 (choirPh[(size_t) k]) + 0.3 * sk::sin01 (choirPh[(size_t) k] * 3.0);
                }
                s += choirLp.process (c) * 0.12 * e.choir;
            }
            if (e.rumble > 0.0)
            {
                rumblePh += 42.0 * pitchRat / sr;
                if (rumblePh >= 1.0) rumblePh -= 1.0;
                s += (rumbleLp.process (brown.process (rng.bip())) * 0.25 + sk::sin01 (rumblePh) * 0.15) * e.rumble;
            }
            return s * amt;
        }

        //======================================================================
        double sr = 48000.0;
        int cap = 480000;
        std::vector<float> mAudio, mMeta, starter;
        sk::Rng rng;
        sk::Env fastEnv, slowEnv;
        int holdoff = 0, ctl = 0, element = 0, castCount = 0, memVersion = 0;
        long long castT = -1, endT = 0;
        double tc = 1.2, tf = 0.8;
        std::array<float, kNumParams> last {};
        bool dirty = true, incoming = false, inputTrig = false;

        double pitchRat = 1, power = 0.6, lvCharge = 0.7, tCharge = 1.2, lvCast = 0.8, lvFlight = 0.7, tFlight = 0.8;
        double lvImpact = 0.9, size = 0.6, lvAura = 0.55, tAura = 2.5, distance = 18, angle = 20, curve = 0.3;
        double dryAmt = 1, outGain = 1;

        std::array<Grain, NGC> cloud {};
        std::array<Grain, NGT> trail {};
        double cloudAcc = 0, trailAcc = 0, bodyPh = 0, riserLevel = 0;
        sk::Biquad riserBp, whooshBp, trailBp, crackHp, tilt;
        double toneLp = 0.5, toneS = 0.0;

        // the moving source
        sk::Ring moverRing;
        double delayNow = 0, delayTgt = 0, distGain = 1, airC = 0.1, srcX = 0, srcY = 0.8, speedNow = 0;
        sk::Lp1 airL;
        sk::Pan panNow, panTgt;
        sk::BinObj objMover;

        // element textures
        double crackKick = 0;
        sk::Biquad crackBp;
        std::array<sk::Resonator, 8> tinkle;
        std::array<double, 8> tinkleKick {};
        int tinkleNext = 0, zapT = -1, zapLen = 1000;
        double zapPh = 0;
        sk::Lp1 zapHp;
        std::array<double, 4> choirPh {};
        sk::Lp1 choirLp;
        double rumblePh = 0;
        sk::Lp1 rumbleLp;
        sk::Brown brown;

        // tail
        sk::Ring shimRing;
        sk::Shifter shimSh;
        sk::Lp1 shimHp;
        sk::Fdn8 reverb;
        double tailLevel = 0, outLevel = 0, fadeGain = 1.0;
        std::array<float, 5> stageLvl {};

        sk::Spatial spatial;
        sk::Bus bus, tailBus;
        sk::Limiter limiter;
    };
}
