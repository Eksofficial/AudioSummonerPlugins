#pragma once

// Distance DSP: how a sound behaves at a distance and behind a barrier
// (plain C++).
//
//   Distance  inverse-distance level law (Rolloff), air absorption (a low-pass
//             that closes as the distance grows), travel time (a delay of
//             distance / 343 m/s, so a moving source gets a true Doppler shift),
//             a room tail that does not fall with distance (so the direct to
//             room ratio does), and a stereo image that narrows to a point.
//   Barrier   door / wall / thick wall / glass / underwater / muffled: a
//             low-pass pair, a high-pass and a level drop whose amount glides
//             over Transition seconds, so a door can open.
//   Motion    Approach / Recede / Pass By at a steady speed along a straight
//             path (Pass By goes past you at Closest and sweeps the image).
// The input is treated as one point source (mid) plus a width (side) that
// narrows with distance. No allocation in process().

#include "SkDsp.h"
#include "SkSpatial.h"
#include "DistanceParams.h"
#include <array>
#include <cmath>

namespace dst
{
    class Dsp
    {
    public:
        struct View
        {
            float dist = 0.0f, az = 0.0f, level = 0.0f, airHz = 20000.0f, occ = 0.0f, speed = 0.0f, closest = 0.0f, far = 0.0f;
            int motion = 0, occType = 0;
            bool running = false;
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            ring.init ((int) (1.0 * sr) + 64);
            fdn.prepare (sr, 2.0, 987654u);
            limiter.prepare (sr);
            spatial.prepare (sr);
            envOut.set (sr, 0.01, 0.15);
            tcDist = sk::timeCoef (0.06, sr);
            reset();
            rebuildPans();
        }

        void reset()
        {
            ring.clear();
            fdn.reset();
            limiter.reset();
            for (auto& f : lp1) f.reset();
            for (auto& f : lp2) f.reset();
            for (auto& f : hp) f.reset();
            for (auto& f : air) f.reset();
            envOut.v = 0.0;
            ctl = 0; outLvl = 0.0;
            phase = 0.0; running = false; goPrev = false; lastMotion = -1;
            snap = true;
            delayCur = delayTgt = 0.0;
            mixS = 1.0; occS = 0.0; wobble = 0.0;
        }

        int getLatencySamples() const { return limiter.latency(); }

        void setOutput (sk::OutMode m, double lfe)
        {
            spatial.setLfe (lfe);
            if (m != spatial.mode()) { spatial.setMode (m); rebuildPans(); }
        }

        void regenerate (unsigned int) {}

        void command (int c) { if (c == cmdGo) startMotion(); }

        void setParams (const float* v)
        {
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = v[i];
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            if (--ctl <= 0) { ctl = kCtl; control(); }

            // the source: one point (mid) and a width (side)
            const double mid = 0.5 * (inL + inR), side = 0.5 * (inL - inR);
            ring.push (mid);

            delayCur += std::max (-0.9, std::min (0.9, (delayTgt - delayCur) * 0.004));
            double m = ring.read (std::max (0.0, delayCur));
            double s = side;
            m = air[0].process (lp1[0].process (lp2[0].process (hp[0].process (m))));
            s = air[1].process (lp1[1].process (lp2[1].process (hp[1].process (s))));
            m *= directG;
            s *= directG * widthG;

            // the room: fed from the source without the distance fade
            double ro[8], rl = 0.0, rr = 0.0;
            fdn.processMulti (mid * roomSend, ro, rl, rr);

            mixS += (mixT - mixS) * 0.002;
            sk::approach (panPoint, panTgt, 0.004, spatial.channels());

            spatial.begin (bus);
            bus.add (m, panPoint);
            bus.add (s, panSideL);
            bus.add (-s, panSideR);
            spatial.reverb (bus, ro, rl * roomOut, rr * roomOut);
            bus.scaleAll (mixS);
            bus.dryL += inL * (1.0 - mixS);
            bus.dryR += inR * (1.0 - mixS);
            spatial.render (bus, out);
            for (int i = 0; i < spatial.outputs(); ++i) out[i] *= outGain;
            limiter.process (out, spatial.outputs());
            const double ol = std::abs (out[0]) + std::abs (out[1]);
            outLvl = std::max (outLvl * 0.9996, ol);
            envOut.process (ol);
        }

        void fillView (View& v) const
        {
            v.dist = (float) dNow; v.az = (float) azNow; v.level = (float) std::min (1.0, outLvl * 1.6);
            v.airHz = (float) airHz; v.occ = (float) occS; v.speed = (float) speedNow;
            v.closest = (float) prm[pClosest]; v.far = (float) prm[pDistance];
            v.motion = (int) std::lround (prm[pMotion]); v.occType = (int) std::lround (prm[pOccType]);
            v.running = running;
        }

        void setTransport (double, double, bool) {}

    private:
        static constexpr int kCtl = 32;
        static constexpr double kC = 343.0;

        void rebuildPans()
        {
            spatial.place (panPoint, 0.0, 0.0, 0.7071, 0.7071);
            panTgt = panPoint;
            spatial.bed (panSideL, -1, 1.0, 0.0);
            spatial.bed (panSideR, +1, 0.0, 1.0);
        }

        void startMotion() { phase = 0.0; running = true; }

        void control()
        {
            const auto P = [this] (int i) { return (double) prm[(size_t) i]; };
            const int motion = (int) std::lround (P (pMotion));
            const double far = P (pDistance), near = std::min (P (pClosest), far);
            const double travel = std::max (0.5, P (pTravel));

            // Go switch (edge) and motion changes
            if (motion != lastMotion) { lastMotion = motion; phase = 0.0; running = false; }
            const bool go = P (pGo) > 0.5;
            if (go && ! goPrev) startMotion();
            goPrev = go;

            // where the source is
            double d = far, az = 0.0, x = 0.0, z = far;
            const double basePan = P (pPan) * 0.01;
            const double baseAz = std::asin (std::max (-1.0, std::min (1.0, basePan)));
            if (motion != mHold)
            {
                if (running)
                {
                    phase += (double) kCtl / (sr * travel);
                    if (phase >= 1.0) { if (P (pLoop) > 0.5) phase -= 1.0; else { phase = 1.0; running = false; } }
                }
                const double u = std::min(1.0, phase);
                if (motion == mApproach) d = far + (near - far) * u;
                else if (motion == mRecede) d = near + (far - near) * u;
                else
                {
                    const double X = std::sqrt(std::max(0.0, far * far - near * near));
                    x = -X + 2.0 * X * u; z = near;
                    d = std::sqrt (x * x + z * z);
                    az = std::atan2 (x, z);
                }
            }
            az = std::max (-1.4, std::min (1.4, az + baseAz));
            const double prev = snap ? d : dNow;
            dNow = d; azNow = az;
            speedNow = running ? std::abs (d - prev) * sr / (double) kCtl : 0.0;
            spatial.placePan (panTgt, az, 0.0, std::sin (az));
            if (snap) dSm = d; else dSm += (d - dSm) * (1.0 - std::pow (tcDist, (double) kCtl));
            const double dd = std::max (1.0, dSm);

            // level, air, travel time
            const double roll = P (pRolloff) * 0.01;
            directG = std::pow (1.0 / dd, roll);
            const double airAmt = P (pAir) * 0.01;
            airHz = std::max (600.0, 20000.0 * std::exp (-airAmt * dd / 55.0));
            const double dop = P (pDoppler) * 0.01;
            delayTgt = dop * dd / kC * sr;
            if (snap) delayCur = delayTgt;
            widthG = std::exp (-dd / 14.0);

            // the barrier
            const int type = juce_clampi ((int) std::lround (P (pOccType)));
            const double tc = sk::timeCoef (std::max (0.02, P (pOccTime)), sr / (double) kCtl);
            const double occT = P (pOccAmt) * 0.01;
            occS = snap ? occT : occT + (occS - occT) * tc;
            wobble += 0.3 * (double) kCtl / sr; if (wobble > 1.0) wobble -= 1.0;
            struct B { double lp, hp, db, q, wob; };
            static const B kB[kNumOcc] = {
                { 2500.0, 150.0, -9.0, 0.7, 0.0 },     // door
                { 800.0, 90.0, -16.0, 0.7, 0.0 },      // wall
                { 280.0, 45.0, -26.0, 0.9, 0.0 },      // thick wall
                { 5200.0, 450.0, -8.0, 0.7, 0.0 },     // glass
                { 650.0, 60.0, -10.0, 2.4, 0.18 },     // underwater
                { 1100.0, 30.0, -12.0, 0.6, 0.0 } };   // muffled
            const B& b = kB[type];
            const double a = occS;
            double lpHz = 20000.0 * std::pow (b.lp / 20000.0, a);
            lpHz *= 1.0 + b.wob * a * std::sin (sk::twoPi * wobble);
            const double hpHz = 20.0 * std::pow (b.hp / 20.0, a);
            const double q = 0.7071 + (b.q - 0.7071) * a;
            const double occDb = b.db * a;
            for (int c = 0; c < 2; ++c)
            {
                lp1[c].lowpass (sr, lpHz, q);
                lp2[c].lowpass (sr, lpHz * 1.3, 0.7071);
                hp[c].highpass (sr, hpHz, 0.7071);
                air[c].lowpass (sr, airHz, 0.6);
            }
            directG *= sk::dbToLin (occDb);

            // the room
            const double room = P (pRoom) * 0.01, size = P (pSize) * 0.01;
            fdn.set (0.45 + 0.9 * size, 0.35 + 3.0 * size * size + 0.6 * size, 5500.0 - 2500.0 * a, 0.6);
            roomSend = room * 0.35 * std::pow (1.0 / dd, roll * 0.3) * sk::dbToLin (occDb * 0.6);
            roomOut = 0.9;

            mixT = std::max (0.0, std::min (1.0, P (pMix) * 0.01));
            outGain = sk::dbToLin (P (pOutput)) * kTrim;
            limiter.setCeiling (sk::dbToLin (P (pCeiling)));
            snap = false;
        }

        static int juce_clampi (int i) { return i < 0 ? 0 : (i >= kNumOcc ? kNumOcc - 1 : i); }

        static constexpr double kTrim = 0.8;

        double sr = 48000.0;
        std::array<float, kNumParams> prm {};
        sk::Ring ring;
        sk::Fdn8 fdn;
        sk::Limiter limiter;
        sk::Spatial spatial;
        sk::Bus bus;
        sk::Pan panPoint, panTgt, panSideL, panSideR;
        sk::Biquad lp1[2], lp2[2], hp[2], air[2];
        sk::Env envOut;

        int ctl = 0, lastMotion = -1;
        bool snap = true, running = false, goPrev = false;
        double phase = 0.0, tcDist = 0.99, dNow = 20.0, dSm = 20.0, azNow = 0.0, speedNow = 0.0;
        double delayCur = 0.0, delayTgt = 0.0, directG = 1.0, widthG = 0.0, airHz = 20000.0;
        double occS = 0.0, wobble = 0.0, roomSend = 0.0, roomOut = 0.9, mixS = 1.0, mixT = 1.0, outGain = 0.8, outLvl = 0.0;
    };
}
