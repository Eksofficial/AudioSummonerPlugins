#pragma once

// Farcall DSP: put any sound at a distance, behind a wall, around a corner or
// under water (plain C++).
//
//   distance   level falls, the air eats the highs (Air), and the place takes
//              over from the direct sound (Room, Space)
//   Wall       a thick low-pass, a loss, a duller room
//   Corner     only the bent sound arrives: dull, off to one side, with
//              reflections close behind it and more of the place
//   Water      very dark, a slow wobble in the pitch, a low resonance
//   Motion     GO sends the sound along a path (Approach, Recede or Pass By) at a speed, with true
//              Doppler from the changing distance and a pan that sweeps on a pass.
// The barrier fades in and out (never switches), so the Distance and Barrier
// dials can be automated. It runs live on the track, and it plays a stored
// sound (ARM INPUT or a dropped file) through the same chain for auditioning
// and for rendering the set. No allocation in process().

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkCapture.h"
#include "FarcallParams.h"
#include "../../../retired/Haunt/Source/HauntDsp.h"   // the haunted place is Haunt's engine, simplified
#include <array>
#include <cmath>

namespace fcl
{
    class Dsp
    {
    public:
        static constexpr int SLOTS = 1;
        static constexpr double kMaxSeconds = 10.0;
        static constexpr int kBar = 5;   // wall, corner, water, glass, pipe

        struct View
        {
            float level = 0.0f, in = 0.0f, metres = 0.0f, wet = 0.0f;
            float wall = 0.0f, corner = 0.0f, water = 0.0f, glass = 0.0f, pipe = 0.0f, cutoff = 20000.0f, side = 0.0f;
            bool playing = false, armed = false, recording = false, hasSound = false;
            int captures = 0, memVersion = 0;
            float recProgress = 0.0f, seconds = 0.0f;
            bool moving = false; float motionU = 0.0f;
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            cap = (int) (kMaxSeconds * sr);
            mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
            mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            capture.prepare (sr, 6.0);
            limiter.prepare (sr);
            spatial.prepare (sr);
            spatial.place (panL, -0.4, 0.0, 1.0, 0.0);
            spatial.place (panR, 0.4, 0.0, 0.0, 1.0);
            rev.prepare (sr, 2.2, 40009u);
            sendRing.init ((int) (sr * 0.05));
            echoRing.init ((int) (sr * 1.2));
            tapRing.init ((int) (sr * 0.05));
            wobRing.init ((int) (sr * 0.03));
            dopRing.init ((int) (sr * 1.0) + 64);
            haunt.prepare (sr);
            pipeRing.init ((int) (sr * 0.03));
            envOut.set (sr, 0.01, 0.15);
            envIn.set (sr, 0.005, 0.2);
            dcC = sk::lpCoef (15.0, sr);
            reset();
        }

        void reset()
        {
            haunt.reset(); dopRing.clear(); moving = false; held = false; dopNow = 0.0; motionSide = 0.0; goPrev = false;
            sendRing.clear(); echoRing.clear(); pipeRing.clear(); tapRing.clear(); wobRing.clear();
            for (auto& b : airLp) b.reset();
            for (auto& b : barLp) b.reset();
            for (auto& b : wetLp) b.reset();
            bodySh.reset(); bodyShR.reset(); bodyPk.reset(); bodyPkR.reset(); bodyG = 1.0; watPk.reset(); watPkR.reset(); glassPk.reset(); glassPkR.reset(); hpL.reset(); hpR.reset();
            rev.reset(); limiter.reset(); capture.reset();
            envOut.v = envIn.v = 0.0;
            playing = false; playPos = 0; tailQuiet = 0; sinceEnd = 0;
            wobPh1 = wobPh2 = 0.0; groundG = scatG = 0.0; groundD = 0.001; scPh1 = scPh2 = scPh3 = 0.0; ctl = 0; outLvl = inLvl = 0.0;
            dcS.fill (0.0);
            lastSpace = -1;
            snap = true;
        }

        int getLatencySamples() const { return limiter.latency(); }

        void setOutput (sk::OutMode m, double lfe)
        {
            spatial.setLfe (lfe);
            haunt.setOutput (m, lfe);
            if (m != spatial.mode()) spatial.setMode (m);
        }

        void regenerate (unsigned int s) { haunt.regenerate (s * 5u + 11u); }

        void command (int c)
        {
            if (c == cmdPlay) startPlay();
            else if (c == cmdStop) playing = false;
            else if (c == cmdArm) capture.toggle();
            else if (c == cmdGo) go();
        }

        // ---- your sound (saved with the session) ----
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
            playing = false;
            ++memVersion;
        }

        // For offline renders: the stored sound has played and its tail has died away.
        bool finished() const { return ! playing && (tailQuiet > (int) (0.5 * sr) || sinceEnd > (int) (9.0 * sr)); }

        void setParams (const float* v)
        {
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = v[i];
            // the Go switch (automation): turning it on sends the sound on its way
            const bool g = v[pGo] > 0.5f;
            if (g && ! goPrev) go();
            goPrev = g;
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            if (--ctl <= 0) { ctl = kCtl; control(); }

            const double liveMono = 0.5 * (inL + inR);
            if ((capture.armed || capture.recording) && capture.process (liveMono, captureAllowed, mAudio.data(), mMeta.data(), cap))
            {
                ++memVersion;
                startPlay();
            }

            double pl = 0.0;
            if (playing)
            {
                const int len = std::min (cap, (int) mMeta[0]);
                if (playPos < len) pl = mAudio[(size_t) playPos++];
                else { playing = false; sinceEnd = 0; tailQuiet = 0; }
            }
            double x = 0.5 * (inL + pl + inR + pl);
            // Doppler: the travel time of the changing distance
            if (moving) dopNow += (dopTgt - dopNow) * 0.002;
            else dopNow = std::max (0.0, dopNow - 0.012 / sr);
            dopRing.push (x);
            if (dopNow > 1.0e-6) x = dopRing.read (dopNow * sr);
            inLvl = envIn.process (x);
            if (scatG > 1.0e-4)     // 2.1 Scatter: gusts and heat bend the sound as it crosses the field: a slow, uneven flutter that grows with the distance
            {
                scPh1 += 1.3 / sr; if (scPh1 >= 1.0) scPh1 -= 1.0;
                scPh2 += 3.7 / sr; if (scPh2 >= 1.0) scPh2 -= 1.0;
                scPh3 += 0.41 / sr; if (scPh3 >= 1.0) scPh3 -= 1.0;
                const double m = 0.5 * std::sin (sk::twoPi * scPh1) + 0.3 * std::sin (sk::twoPi * scPh2 + 1.7) + 0.4 * std::sin (sk::twoPi * scPh3 + 0.4);
                x *= 1.0 - scatG * (0.5 + 0.5 * std::max (-1.0, std::min (1.0, m)));
            }

            // ---- direct sound: air, then the corner's reflections, the water's wobble ----
            double d = airLp[1].process (airLp[0].process (x));
            tapRing.push (d);
            d += tapRing.read (0.0053 * sr) * tapG1 + tapRing.read (0.0091 * sr) * tapG2;
            if (groundG > 1.0e-4)   // 2.1 Ground: the sound that bounces off the ground arrives a hair late and out of phase, so a comb walks through the highs as it moves
                d -= tapRing.read (groundD * sr) * groundG;
            wobRing.push (d);
            wobPh1 += 0.7 / sr; if (wobPh1 >= 1.0) wobPh1 -= 1.0;
            wobPh2 += 1.9 / sr; if (wobPh2 >= 1.0) wobPh2 -= 1.0;
            const double wob = (0.0012 * sr) * wobDepth * (0.7 * std::sin (sk::twoPi * wobPh1) + 0.3 * std::sin (sk::twoPi * wobPh2));
            d = wobRing.read (0.002 * sr + 0.0005 * sr * wobDepth + wob);
            // a pipe: the sound rings round a short tube
            {
                const double y = d + pipeG * pipeRing.read (pipeD);
                pipeRing.push (y);
                d += (y * (1.0 - 0.5 * pipeG) - d) * pw[4];
            }

            // ---- the place ----
            sendRing.push (x);
            const double send = sendRing.read (0.012 * sr);
            double wl, wr;
            rev.process (send, wl, wr);
            // slap-back echoes in a canyon
            echoRing.push (x);
            if (echoG > 0.001)
            {
                const double e = echoRing.read (0.37 * sr) * echoG + echoRing.read (0.81 * sr) * echoG * 0.5;
                wl += e * 0.8; wr += e * 1.0;
            }

            const double dl = d * dirG * panGl, dr = d * dirG * panGr;
            double oL = dl + wl * wetG, oR = dr + wr * wetG;
            // whatever stands between
            oL = barLp[1].process (barLp[0].process (oL));
            oR = wetLp[1].process (wetLp[0].process (oR));
            oL = watPk.process (oL);
            oR = watPkR.process (oR);
            oL = glassPk.process (hpL.process (oL));
            oR = glassPkR.process (hpR.process (oR));
            oL = bodyPk.process (bodySh.process (oL));
            oR = bodyPkR.process (bodyShR.process (oR));
            dcS[0] = dcC * dcS[0] + (1.0 - dcC) * oL; oL -= dcS[0];
            dcS[1] = dcC * dcS[1] + (1.0 - dcC) * oR; oR -= dcS[1];
            oL *= kTrim * gainS * bodyG; oR *= kTrim * gainS * bodyG;

            spatial.begin (bus);
            bus.add (oL, panL);
            bus.add (oR, panR);
            spatial.render (bus, out);
            if (hauntOn)   // the haunted place: Haunt's engine hears what you hear, and its wet sound is added
            {
                double ho[8] = {};
                const double hin = 0.5 * (oL + oR);
                haunt.process (hin, hin, ho);
                for (int c = 0; c < spatial.outputs(); ++c) out[c] += ho[c];
            }
            limiter.process (out, spatial.outputs());
            const double ol = std::abs (out[0]) + std::abs (out[1]);
            outLvl = std::max (outLvl * 0.9996, ol);
            const double eo = envOut.process (ol);
            if (! playing)
            {
                ++sinceEnd;
                if (eo < 3.0e-4 && std::abs (inL) + std::abs (inR) < 1.0e-5) ++tailQuiet; else tailQuiet = 0;
            }
        }

        void fillView (View& v) const
        {
            v.moving = moving; v.motionU = (float) (moving ? mT / mDur : (held ? 1.0 : 0.0));
            v.level = (float) std::min (1.0, outLvl * 1.6);
            v.in = (float) std::min (1.0, inLvl * 3.0);
            v.metres = (float) metres;
            v.wet = (float) std::min (1.0, wetG * 1.5);
            v.wall = (float) pw[0]; v.corner = (float) pw[1]; v.water = (float) pw[2]; v.glass = (float) pw[3]; v.pipe = (float) pw[4];
            v.cutoff = (float) cutNow;
            v.side = (float) sideNow;
            v.playing = playing; v.armed = capture.armed; v.recording = capture.recording;
            v.hasSound = mMeta.size() >= 3 && mMeta[0] >= 64.0f;
            v.captures = capture.captures; v.memVersion = memVersion;
            v.recProgress = capture.progress();
            v.seconds = mMeta.size() >= 3 ? (float) (mMeta[0] / sr) : 0.0f;
        }

    private:
        static constexpr int kCtl = 64;
        static constexpr double kTrim = 0.8;
        static constexpr double kWetPow = 0.15, CA = -1.2, CB = 0.0;   // calibrated offline (tests/t_fcl_body.cpp)

        // |H|^2 of a biquad at f
        double magSq (const sk::Biquad& b, double f) const
        {
            const double w = sk::twoPi * f / sr, c1 = std::cos (w), s1 = std::sin (w), c2 = std::cos (2.0 * w), s2 = std::sin (2.0 * w);
            const double nr = b.b0 + b.b1 * c1 + b.b2 * c2, ni = -(b.b1 * s1 + b.b2 * s2);
            const double dr = 1.0 + b.a1 * c1 + b.a2 * c2, di = -(b.a1 * s1 + b.a2 * s2);
            return (nr * nr + ni * ni) / std::max (1.0e-12, dr * dr + di * di);
        }
        static void coef (sk::Biquad& d, const sk::Biquad& s) { d.b0 = s.b0; d.b1 = s.b1; d.b2 = s.b2; d.a1 = s.a1; d.a2 = s.a2; }

        // GO: start the path (Approach, Recede or Pass By); the Distance dial is where it starts
        void go()
        {
            const int kind = std::max (0, std::min (3, (int) std::lround (prm[pMotion])));
            if (kind == 0) return;
            mKind = kind;
            mClose = prm[pClosest];
            mFar = std::max (mClose + 1.0, prm[pDistance] * 0.01 * prm[pRange]);
            const double len = kind == 3 ? 2.0 * std::sqrt (std::max (0.0, mFar * mFar - mClose * mClose)) : (mFar - mClose);
            mDur = sk::clampd (len / std::max (1.0, (double) prm[pSpeed]), 0.5, 60.0);
            mT = 0.0; moving = true; held = false;
            heldKnob = prm[pDistance];
            if (! playing) startPlay();   // plays the bound sound, if there is one
        }

        void startPlay()
        {
            if (mMeta.size() < 3 || mMeta[0] < 64.0f) return;
            playing = true; playPos = 0; tailQuiet = 0; sinceEnd = 0;
        }

        void control()
        {
            const auto P = [this] (int i) { return (double) prm[(size_t) i]; };
            const double k = snap ? 1.0 : 0.12;   // glide per control tick (about 0.1 s)

            // distance (the dial, or the path while the sound is moving)
            double dT = P (pDistance) * 0.01 * P (pRange);
            double sideT = 0.0;
            if (moving)
            {
                mT += kCtl / sr;
                double u = mT / mDur;
                if (u >= 1.0) { u = 1.0; moving = false; held = true; }
                if (mKind == 1) dT = mFar + (mClose - mFar) * u;
                else if (mKind == 2) dT = mClose + (mFar - mClose) * u;
                else
                {
                    const double L = std::sqrt (std::max (0.0, mFar * mFar - mClose * mClose)), xx = -L + 2.0 * L * u;
                    dT = std::sqrt (mClose * mClose + xx * xx);
                    sideT = sk::clampd (xx / std::max (0.5, dT), -1.0, 1.0);
                }
                heldMetres = dT; heldSide = sideT;
                dopTgt = sk::clampd ((dT - mClose) / 343.0 * P (pDoppler) * 0.01, 0.0, 0.95);
            }
            else if (held)
            {
                if (std::abs (P (pDistance) - heldKnob) > 0.5) held = false;   // the dial moved: back to the dial
                else { dT = heldMetres; sideT = heldSide; }
            }
            metres += (dT - metres) * (moving ? 0.5 : k);
            motionSide += (sideT - motionSide) * (moving ? 0.5 : k);
            const double air = P (pAir) * 0.01;
            // the air: strong at the top (the highs are gone well before it is far)
            const double airCut = sk::clampd (18000.0 * std::exp (-metres * (0.05 + 4.8 * air) / 70.0), 350.0, 20000.0);
            airLp[0].lowpass (sr, airCut, 0.7071);
            airLp[1].lowpass (sr, airCut * 1.15, 0.7071);
            const double dg = sk::distanceGain (metres, 8.0, 0.9);
            {
                const double gr = P (pGround) * 0.01, sc = P (pScatter) * 0.01;
                const double far = metres / (metres + 6.0);
                groundG += (gr * 0.7 * far - groundG) * (snap ? 1.0 : 0.3);
                const double dlTgt = sk::clampd (5.1 / std::max (2.0, metres) / 343.0 + 0.0004, 0.0004, 0.0045);
                groundD += (dlTgt - groundD) * (snap ? 1.0 : 0.1);
                scatG += (sc * 0.55 * std::min (1.0, metres / 150.0) - scatG) * (snap ? 1.0 : 0.3);
            }

            // the place
            static const double sz[5]  = { 0.5, 0.8, 2.0, 1.4, 1.8 };
            static const double rt[5]  = { 0.5, 0.9, 3.2, 1.9, 4.2 };
            static const double dmp[5] = { 3500.0, 3000.0, 5000.0, 6000.0, 2800.0 };
            static const double wetK[5] = { 0.7, 0.9, 1.0, 1.0, 1.1 };
            const int sp = std::max (0, std::min (4, (int) std::lround (P (pSpace))));
            if (sp != lastSpace) { rev.set (sz[sp], rt[sp], dmp[sp], 1.0); lastSpace = sp; }
            const double room = P (pRoom) * 0.01;

            // the barrier, faded in and out
            const int bar = std::max (0, std::min (5, (int) std::lround (P (pBarrier))));
            const double a = std::pow (P (pAmount) * 0.01, 1.7);   // builds slowly, bites at the top
            const double goal[kBar] = { bar == 1 ? 1.0 : 0.0, bar == 2 ? 1.0 : 0.0, bar == 3 ? 1.0 : 0.0, bar == 4 ? 1.0 : 0.0, bar == 5 ? 1.0 : 0.0 };
            for (int i = 0; i < kBar; ++i) pw[(size_t) i] += (goal[i] - pw[(size_t) i]) * (snap ? 1.0 : 0.15);

            const double lnOpen = std::log (20000.0);
            double lnC = lnOpen;
            lnC += pw[0] * (std::log (7000.0 * std::pow (0.036, a)) - lnOpen);
            lnC += pw[1] * (std::log (8000.0 * std::pow (0.07, a)) - lnOpen);
            lnC += pw[2] * (std::log (4000.0 * std::pow (0.05, a)) - lnOpen);
            lnC += pw[3] * (std::log (11000.0 * std::pow (0.3, a)) - lnOpen);
            lnC += pw[4] * (std::log (6000.0 * std::pow (0.4, a)) - lnOpen);
            cutNow = std::exp (lnC);
            barLp[0].lowpass (sr, cutNow, 0.7071);
            barLp[1].lowpass (sr, cutNow * 1.1, 0.7071);
            for (int i = 0; i < 2; ++i) coef (wetLp[(size_t) i], barLp[(size_t) i]);   // the right channel: same filters, own state
            watPk.peaking (sr, 220.0, 0.9, 5.0 * pw[2] * a);
            coef (watPkR, watPk);
            // Barrier Body: the highs go but the low body stays (a low shelf, a ring in glass and pipe), and the level is made up
            const double body = P (pBody) * 0.01;
            // glass and pipe lose the lows (Body gives them back); glass rings thinly up high
            const double hpScale = std::max (0.0, 1.0 - 1.6 * body);
            const double hpF = 20.0 + (pw[3] * (90.0 + 450.0 * a) + pw[4] * (120.0 + 380.0 * a)) * hpScale;
            hpL.highpass (sr, hpF, 0.7071); coef (hpR, hpL);
            glassPk.peaking (sr, 3000.0, 1.3, 4.0 * pw[3] * (0.3 + 0.7 * a) + 3.0 * pw[4] * a);
            coef (glassPkR, glassPk);
            pipeG = pw[4] * (0.35 + 0.4 * a);
            pipeD = sr / (330.0 - 150.0 * a);
            const double bs = body * (0.35 + 0.65 * a);
            // shelf: wall 9 dB at 150 Hz, corner 10 at 130, water 9 at 120, glass 7 at 200, pipe 11 at 140
            const double shDb = bs * (9.0 * pw[0] + 10.0 * pw[1] + 9.0 * pw[2] + 7.0 * pw[3] + 11.0 * pw[4]);
            const double shHz = 150.0 * pw[0] + 130.0 * pw[1] + 120.0 * pw[2] + 200.0 * pw[3] + 140.0 * pw[4] + 150.0 * (1.0 - pw[0] - pw[1] - pw[2] - pw[3] - pw[4]);
            bodySh.lowShelf (sr, shHz, shDb); coef (bodyShR, bodySh);
            // peak: the glass rings low (a pane), the pipe resonates at its tube
            const double pkDb = bs * (3.0 * pw[3] + 4.0 * pw[4]);
            bodyPk.peaking (sr, 280.0 * pw[3] + sr / pipeD * pw[4] + 250.0 * (1.0 - pw[3] - pw[4]), 1.6, pkDb); coef (bodyPkR, bodyPk);

            const double wetGBar = room * 0.5 * wetK[sp] * (1.0 + 0.5 * pw[1] * a) * (1.0 - 0.45 * pw[0] * a) * (1.0 - 0.3 * pw[3] * a);
            const double barDb = -(pw[0] * (3.0 + 21.0 * a) + pw[1] * (2.0 + 10.0 * a) + pw[2] * (2.0 + 10.0 * a) + pw[3] * (1.5 + 9.0 * a) + pw[4] * (2.0 + 8.0 * a));
            {   // make-up: the weighted level the barrier takes off a programme-like sound (flat per octave to 1 kHz, then falling 3 dB/octave), put back
                double prD = 0.0, pwD = 0.0, prW = 0.0, pwW = 0.0;
                for (int i = 0; i < 28; ++i)
                {
                    const double f = 40.0 * std::pow (2.0, i * 0.25), wgt = f < 1000.0 ? 1.0 : 1000.0 / f;
                    const double h2 = magSq (barLp[0], f) * magSq (barLp[1], f) * magSq (watPk, f) * magSq (hpL, f) * magSq (glassPk, f) * magSq (bodySh, f) * magSq (bodyPk, f);
                    const double wd = wgt * magSq (airLp[0], f) * magSq (airLp[1], f), ww = wgt / (1.0 + std::pow (f / (0.5 * dmp[sp]), 4.0));   // the direct sound has the air's lows-only tilt; the place is damped
                    prD += wd * h2; pwD += wd; prW += ww * h2; pwW += ww;
                }
                const double wOpen = room * 0.5 * wetK[sp], dP = dg * dg * pwD, wP = wOpen * wOpen * kWetPow * pwW, dShare = dP / std::max (1.0e-12, dP + wP);
                const double wRel = wOpen > 1.0e-9 ? wetGBar / wOpen : 1.0;
                const double tapP = 1.0 + (pw[1] * (0.25 + 0.3 * a)) * (pw[1] * (0.25 + 0.3 * a)) + (pw[1] * (0.18 + 0.25 * a)) * (pw[1] * (0.18 + 0.25 * a));
                const double lin = dShare * sk::dbToLin (barDb) * sk::dbToLin (barDb) * tapP * prD / std::max (1.0e-12, pwD) + (1.0 - dShare) * wRel * wRel * prW / std::max (1.0e-12, pwW);
                const double lossDb = -(10.0 * std::log10 (std::max (1.0e-9, lin)));
                const double frac = std::min (1.0, body * 1.7) * std::min (1.0, pw[0] + pw[1] + pw[2] + pw[3] + pw[4]);   // Open is left alone
                const double tgt = sk::clampd (lossDb * frac + (CA + CB * dShare) * frac + (1.4 * (1.0 - 0.85 * a) * pw[1] + 2.7 * pw[4]) * dShare * frac - 1.4 * pw[1] * (1.0 - dShare) * frac, -8.0, 16.0);
                bodyG += (sk::dbToLin (tgt) - bodyG) * (snap ? 1.0 : 0.15);
            }
            dirG = dg * sk::dbToLin (barDb);
            // the place is always there, so its share grows as the direct sound falls
            wetG = room * 0.5 * wetK[sp] * (1.0 + 0.5 * pw[1] * a) * (1.0 - 0.45 * pw[0] * a) * (1.0 - 0.3 * pw[3] * a);
            echoG = sp == 2 ? room * 0.5 * (0.3 + 0.7 * std::min (1.0, metres / 120.0)) : 0.0;
            tapG1 = pw[1] * (0.25 + 0.3 * a);
            tapG2 = pw[1] * (0.18 + 0.25 * a);
            wobDepth = pw[2] * (0.4 + 1.6 * a);
            sideNow = sk::clampd (pw[1] * 0.6 * a + motionSide * 0.9, -1.0, 1.0);
            const double th = (0.5 + sideNow * 0.5) * sk::pi * 0.5;   // equal power pan, 0.5 = centre
            panGl = std::cos (th) * 1.4142; panGr = std::sin (th) * 1.4142;

            // the haunted place (Haunt, simplified): a place, echoes, whispers, a presence and a weather bed; only its wet sound is used
            {
                const int hp = std::max (0, std::min (6, (int) std::lround (P (pHaunt))));
                hauntOn = hp > 0;
                if (hauntOn)
                {
                    float w[hnt::kNumParams];
                    for (int i = 0; i < hnt::kNumParams; ++i) w[i] = hnt::kParams[i].def;
                    w[hnt::pSpace] = (float) (hp - 1); w[hnt::pDirect] = 0.0f; w[hnt::pRoom] = 80.0f;
                    w[hnt::pEchoes] = (float) P (pHEchoes); w[hnt::pWhispers] = (float) P (pHWhispers); w[hnt::pPresence] = (float) P (pHPresence);
                    w[hnt::pWeather] = (float) P (pHWeather);
                    haunt.setParams (w);
                }
            }
            gainT = sk::dbToLin (P (pOutput));
            limiter.setCeiling (sk::dbToLin (P (pCeiling)));
            gainS += (gainT - gainS) * (snap ? 1.0 : 0.3);
            snap = false;
        }

        //======================================================================
        double sr = 48000.0;
        int cap = 480000, ctl = 0, lastSpace = -1;
        bool snap = true, captureAllowed = true;
        std::array<float, kNumParams> prm {};
        std::vector<float> mAudio, mMeta;
        int memVersion = 0;
        sk::Capture capture;
        bool playing = false;
        int playPos = 0, tailQuiet = 0, sinceEnd = 0;

        double metres = 0.0, cutNow = 20000.0, sideNow = 0.0;
        // motion
        bool moving = false, held = false, goPrev = false;
        int mKind = 0;
        double mT = 0.0, mDur = 1.0, mFar = 0.0, mClose = 2.0, motionSide = 0.0, dopTgt = 0.0, dopNow = 0.0, heldMetres = 0.0, heldSide = 0.0, heldKnob = 0.0;
        sk::Ring dopRing;
        hnt::Dsp haunt;
        bool hauntOn = false;
        double bodyG = 1.0, dirG = 1.0, wetG = 0.0, echoG = 0.0, tapG1 = 0.0, tapG2 = 0.0, wobDepth = 0.0;
        double panGl = 1.0, panGr = 1.0, gainT = 1.0, gainS = 1.0;
        std::array<double, kBar> pw {};
        double pipeG = 0.0, pipeD = 150.0;
        double groundG = 0.0, groundD = 0.001, scatG = 0.0, scPh1 = 0.0, scPh2 = 0.0, scPh3 = 0.0;

        double wobPh1 = 0.0, wobPh2 = 0.0, outLvl = 0.0, inLvl = 0.0, dcC = 0.999;
        std::array<double, 2> dcS {};
        sk::Ring sendRing, echoRing, tapRing, wobRing, pipeRing;
        std::array<sk::Biquad, 2> airLp, barLp, wetLp;
        sk::Biquad bodySh, bodyShR, bodyPk, bodyPkR, watPk, watPkR, glassPk, glassPkR, hpL, hpR;
        sk::Env envOut, envIn;
        sk::Fdn8 rev;
        sk::Limiter limiter;
        sk::Spatial spatial;
        sk::Bus bus;
        sk::Pan panL, panR;
    };
}
