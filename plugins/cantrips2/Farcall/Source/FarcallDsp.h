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
//   Material   (2.0, from Crypt) the barrier is stone, iron, oak, flesh, mist or glass: a mass-law low-pass,
//              three modal rings that loud hits shake harder, a split at 240 Hz (the lows are squashed), an edge-diffraction
//              path (a lower corner, a grazing shadow) with a Woodworth time difference between the ears
//   Opening    a gap in the barrier: a pinhole leak of the highs and a resonant slit whistle
//   Jitter     early reflections ahead of the place, each tap nudged in time (seeded, so renders repeat)
//   Motion     GO sends the sound along a path (Approach, Recede or Pass By) at a speed, with true
//              Doppler from the changing distance and a pan that sweeps on a pass.
//   Angle      (4.0) where it is round you, 0 = straight ahead. Stereo pans by level (behind is a little duller), the place leans the same
//              way; surround and headphones put it at a real point and the place all around. The whole path of a pass turns with it.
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
            bool moving = false; float motionU = 0.0f; float angle = 0.0f;   // angle: where it is round you now (radians, 0 = ahead, + = right)
            float matW = 0.0f, openW = 0.0f, pathB = 0.0f, pathA = 0.0f, pathC = 0.0f, ring = 0.0f, jitter = 0.0f;   // 2.0 (the pictures)
            int material = 0;
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            cap = (int) (kMaxSeconds * sr);
            mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
            mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            capture.prepare (sr, 6.0); capture.setTidy (true);
            limiter.prepare (sr);
            spatial.prepare (sr); head.prepare (sr);
            kGlide = 1.0 - std::exp (-1.0 / (0.003 * sr)); kTurn = 1.0 - std::exp (-kCtl / (0.0104 * sr));
            rearC = 1.0 - std::exp (-sk::twoPi * 3500.0 / sr);
            dopDec = std::exp (-1.0 / (0.07 * sr)); dopDec2 = std::exp (-1.0 / (2.1 * sr));
            rev.prepare (sr, 2.2, 40009u);
            sendRing.init ((int) (sr * 0.05));
            echoRing.init ((int) (sr * 1.2));
            tapRing.init ((int) (sr * 0.05));
            wobRing.init ((int) (sr * 0.03));
            dopRing.init ((int) (sr * 1.0) + 64);
            haunt.prepare (sr);
            pipeRing.init ((int) (sr * 0.03));
            erRing.init ((int) (sr * 0.07));
            for (auto& r : itdRing) r.init ((int) (sr * 0.005));
            mc[0].lo.lowpass (sr, 240.0, 0.7071); coef (mc[1].lo, mc[0].lo); coef (mc[2].lo, mc[0].lo);
            fillJitter (1u);
            envOut.set (sr, 0.01, 0.15);
            envIn.set (sr, 0.005, 0.2);
            dcC = sk::lpCoef (15.0, sr);
            for (size_t i = 0; i < kwHp.size(); ++i) { kwHp[i].highpass (sr, 60.0, 0.5); kwSh[i].highShelf (sr, 1500.0, 4.0); }
            mFast = std::exp (-1.0 / (0.025 * sr)); mSlow = 1.0 / (1.2 * sr); mGlide = std::exp (-1.0 / (0.25 * sr));
            reset();
        }

        void reset()
        {
            haunt.reset(); dopRing.clear(); moving = false; held = false; dopNow = dopOld = dopX = dopIn = dopEnv = dopPk = 0.0; motionSide = 0.0; goPrev = false;
            for (auto& c : sch) { for (auto& f : c.f) f.reset(); c.dc = 0.0; }
            head.reset(); spatial.reset(); rearLp = 0.0;
            erRing.clear(); erWas = false; resetMat(); matW = openW = 0.0; matActive = matWas = false; matEnv = 0.0;
            sendRing.clear(); echoRing.clear(); pipeRing.clear(); tapRing.clear(); wobRing.clear();
            for (auto& b : airLp) b.reset();
            for (auto& b : barLp) b.reset();
            for (auto& b : wetLp) b.reset();
            bodySh.reset(); bodyShR.reset(); bodyPk.reset(); bodyPkR.reset(); bodyG = 1.0; watPk.reset(); watPkR.reset(); glassPk.reset(); glassPkR.reset(); hpL.reset(); hpR.reset();
            rev.reset(); limiter.reset(); capture.reset();
            envOut.v = envIn.v = 0.0;
            playing = false; playPos = 0; tailQuiet = 0; sinceEnd = 0;
            wobPh1 = wobPh2 = 0.0; groundG = scatG = 0.0; groundD = 0.001; scPh1 = scPh2 = scPh3 = 0.0; ctl = 0; outLvl = inLvl = 0.0;
            resetMatch(); matchLin = 1.0; matchDb = 0.0;
            dcS.fill (0.0);
            lastSpace = -1;
            snap = true;
        }

        int getLatencySamples() const { return limiter.latency(); }

        void setOutput (sk::OutMode m, double lfe)
        {
            spatial.setLfe (lfe);
            haunt.setOutput (m, lfe);
            if (m != spatial.mode()) { spatial.setMode (m); head.reset(); panSnap = true; ctl = 0; }
        }

        void regenerate (unsigned int s) { haunt.regenerate (s * 5u + 11u); fillJitter (s); }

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
            if (capture.process (liveMono, captureAllowed, mAudio.data(), mMeta.data(), cap))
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
            else if (dopNow > 0.0)
            {   // the move is over: keep the travel time until the sound pauses, then let go of it unheard
                // (what is still on its way counts: the delayed sound has to be quiet too; sound that never pauses catches up at 5 cents)
                dopIn = std::max (std::abs (x), dopIn * dopDec); dopEnv = std::max (std::abs (dopRing.read (dopNow * sr)), dopEnv * dopDec); dopPk = std::max (dopEnv, dopPk * dopDec2);
                const double th = std::max (1.0e-4, dopPk * 0.004);
                if ((dopEnv < th && dopIn < th) || ! held) { dopOld = dopNow; dopNow = 0.0; dopX = 1.0; }
                else dopNow = std::max (0.0, dopNow - 0.003 / sr);
            }
            dopRing.push (x);
            {
                const double a0 = x, now = dopNow > 1.0e-6 ? dopRing.read (dopNow * sr) : a0;
                if (dopX > 0.0) { const double was = dopOld > 1.0e-6 ? dopRing.read (dopOld * sr) : a0; x = now + (was - now) * dopX; dopX -= 1.0 / (0.02 * sr); }
                else x = now;
            }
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
            if (rearK > 1.0e-6)     // behind you in stereo: a little duller and quieter (speakers in front cannot do more)
            {
                rearLp += (d - rearLp) * rearC;
                d = (rearLp + (d - rearLp) * (1.0 - 0.45 * rearK)) * (1.0 - 0.11 * rearK);
            }
            else rearLp = d;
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

            if (erG > 1.0e-6)   // 2.0 Jitter: early reflections ahead of the place, every tap nudged in time
            {
                if (! erWas) { erRing.clear(); erWas = true; }
                erRing.push (x);
                double el = 0.0, er = 0.0;
                for (int t = 0; t < kErTaps; ++t)
                {
                    el += erRing.read (erDl[(size_t) t]) * erGn[(size_t) t];
                    er += erRing.read (erDr[(size_t) t]) * erGn[(size_t) (kErTaps - 1 - t)] * (t & 1 ? -1.0 : 1.0);
                }
                wl += el * erG; wr += er * erG;
            }
            else erWas = false;

            gainS += (gainT - gainS) * 0.0033;
            double hin = 0.0;
            if (! spatial.stereo()) hin = surround (d * dirG, wl * wetG, wr * wetG, out);
            else
            {
                panGl += (panTl - panGl) * kGlide; panGr += (panTr - panGr) * kGlide;   // (per sample: a jump of the angle does not tick)
                wetPl += (wetTl - wetPl) * kGlide; wetPr += (wetTr - wetPr) * kGlide;
                wl *= wetPl; wr *= wetPr;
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
                if (matActive) { oL = matProc (0, oL); oR = matProc (1, oR); }
                dcS[0] = dcC * dcS[0] + (1.0 - dcC) * oL; oL -= dcS[0];
                dcS[1] = dcC * dcS[1] + (1.0 - dcC) * oR; oR -= dcS[1];
                oL *= kTrim * gainS * bodyG; oR *= kTrim * gainS * bodyG;

                spatial.begin (bus);
                bus.add (oL, panL);
                bus.add (oR, panR);
                spatial.render (bus, out);
                hin = 0.5 * (oL + oR);
            }
            if (hauntOn)   // the haunted place: Haunt's engine hears what you hear, and its wet sound is added
            {
                double ho[8] = {};
                haunt.process (hin, hin, ho);
                for (int c = 0; c < spatial.outputs(); ++c) out[c] += ho[c];
            }
            if (matchOn || matchLin != 1.0) levelMatch (inL + pl, inR + pl, out);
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
            v.matW = (float) matW; v.openW = (float) openW; v.material = matIdxShown;
            v.pathB = (float) std::min (1.0, gB * matW * 1.2); v.pathA = (float) std::min (1.0, gA * matW); v.pathC = (float) std::min (1.0, gC * 2.0);
            v.ring = (float) std::min (1.0, matBoost / 7.5); v.jitter = (float) std::min (1.0, erG * 3.0);
            v.cutoff = (float) cutNow;
            v.side = (float) sideNow; v.angle = (float) azNow;
            v.playing = playing; v.armed = capture.armed; v.recording = capture.recording;
            v.hasSound = mMeta.size() >= 3 && mMeta[0] >= 64.0f;
            v.captures = capture.captures; v.memVersion = memVersion;
            v.recProgress = capture.progress();
            v.seconds = mMeta.size() >= 3 ? (float) (mMeta[0] / sr) : 0.0f;
        }

        double matchGainDb() const { return matchDb; }

    private:
        // Surround and headphones (4.0): the sound itself is one point round you, the place is all around, each through the same barrier.
        // Returns what a haunted place hears.
        double surround (double direct, double wl, double wr, double* out)
        {
            double y[3] = { direct, wl, wr };
            const sk::Biquad* const src[7] = { &barLp[0], &barLp[1], &watPk, &hpL, &glassPk, &bodySh, &bodyPk };   // (stereo's filters, own states)
            for (int c = 0; c < 3; ++c)
            {
                auto& ch = sch[(size_t) c];
                for (int k = 0; k < 7; ++k) { coef (ch.f[k], *src[k]); y[c] = ch.f[k].process (y[c]); }
                if (matActive) y[c] = matProc (c, y[c]);
                ch.dc = dcC * ch.dc + (1.0 - dcC) * y[c];
                y[c] = (y[c] - ch.dc) * kTrim * gainS * bodyG;
            }
            const int n = spatial.channels();
            sk::approach (dirPan, dirPanT, kGlide, n); sk::approach (wetL, wetLT, kGlide, n); sk::approach (wetR, wetRT, kGlide, n);
            spatial.begin (bus);
            if (spatial.binaural()) head.process (y[0], bus.earL, bus.earR);
            else bus.add (y[0], dirPan);
            bus.add (y[1], wetL); bus.add (y[2], wetR);
            spatial.render (bus, out);
            return y[0] + 0.5 * (y[1] + y[2]);
        }

        // where everything stands, once per control tick
        void place (double a)
        {
            const double turn = sk::wrapPi (P_ (pAngle) * sk::pi / 180.0);
            angle = snap ? turn : sk::wrapPi (angle + sk::wrapPi (turn - angle) * kTurn);   // (the short way round, so 180 to -180 is one small step)
            const double pass = std::asin (sk::clampd (motionSide, -1.0, 1.0));
            azNow = sk::wrapPi (angle + pass);                                              // the path of a pass turns with the angle
            const double t = std::sin (angle), way = angle == 0.0 ? motionSide : std::sin (azNow);
            // the corner pushes the sound to the right by itself; that gives way as the angle takes it to a side
            const double corner = pw[1] * 0.6 * a * (t >= 0.0 ? 1.0 - t : std::max (0.0, 1.0 + 4.0 * t));
            sideNow = sk::clampd (corner + way * 0.9, -1.0, 1.0);
            earSide = spatial.stereo() ? sk::clampd (corner + motionSide * 0.9, -1.0, 1.0) : 0.0;   // (a material's delay between the ears: not from the angle, so mono stays clean)
            if (spatial.stereo())
            {
                const double th = (0.5 + sideNow * 0.5) * sk::pi * 0.5;   // equal power pan, 0.5 = centre
                panTl = std::cos (th) * 1.4142; panTr = std::sin (th) * 1.4142;
                // far away you mostly hear the place: it leans the way the sound comes from
                const double lean = t * 0.9 * kLean, tw = (0.5 + lean * 0.5) * sk::pi * 0.5;
                wetTl = lean == 0.0 ? 1.0 : std::cos (tw) * 1.41421356237; wetTr = lean == 0.0 ? 1.0 : std::sin (tw) * 1.41421356237;
                rearK = std::max (0.0, -std::cos (azNow));
                if (snap || panSnap) { panGl = panTl; panGr = panTr; wetPl = wetTl; wetPr = wetTr; spatial.place (panL, 0.0, 0.0, 1.0, 0.0); spatial.place (panR, 0.0, 0.0, 0.0, 1.0); }
            }
            else
            {
                rearK = 0.0;
                const double az = azNow + std::asin (corner);
                spatial.place (dirPanT, az, 0.0, 1.0, 1.0);
                head.go (az, snap || panSnap);
                for (int side = 0; side < 2; ++side)
                {
                    sk::Pan& q = side == 0 ? wetLT : wetRT;
                    spatial.bed (q, side == 0 ? -1 : 1, side == 0 ? 1.0 : 0.0, side == 0 ? 0.0 : 1.0);
                    double pwr = 0.0;
                    for (int i = 0; i < spatial.channels(); ++i) { q.g[i] *= 1.0 + kLean * std::cos (spatial.azimuth (i) - angle); pwr += q.g[i] * q.g[i]; }
                    for (int i = 0; i < spatial.channels(); ++i) q.g[i] /= std::sqrt (std::max (1.0e-9, pwr));
                }
                if (snap || panSnap) { dirPan = dirPanT; wetL = wetLT; wetR = wetRT; }
            }
            panSnap = false;
        }
        double P_ (int i) const { return (double) prm[(size_t) i]; }

        static constexpr double kLean = 0.6;

        // The sound at your ears (headphones). The kit's BinObj ticks when it is moved while it plays, so there are two: the silent one is put at
        // the new place, given 5 ms to settle, and faded in over 10 ms.
        struct Head
        {
            void prepare (double r) { sr = r; for (auto& o : obj) o.prepare (sr); reset(); }
            void reset() { for (auto& o : obj) o.reset(); on = 0; wait = 0.0; mix = 1.0; fresh = true; }
            void go (double az, bool now)
            {
                if (now || fresh) { for (auto& o : obj) o.set (az, 0.0, 1.0); at = az; mix = 1.0; wait = 0.0; fresh = false; return; }
                if (mix < 1.0 || std::abs (sk::wrapPi (az - at)) < 0.01) return;
                on ^= 1; obj[(size_t) on].set (az, 0.0, 1.0); at = az; mix = 0.0; wait = 0.005 * sr;
            }
            void process (double x, double& l, double& r)
            {
                double a[2] = {}, b[2] = {};
                obj[(size_t) on].process (x, 1.0, a[0], a[1]); obj[(size_t) (on ^ 1)].process (x, 1.0, b[0], b[1]);
                if (wait > 0.0) wait -= 1.0; else if (mix < 1.0) mix = std::min (1.0, mix + 1.0 / (0.01 * sr));
                const double m = mix * mix * (3.0 - 2.0 * mix);
                l += b[0] + (a[0] - b[0]) * m; r += b[1] + (a[1] - b[1]) * m;
            }
            std::array<sk::BinObj, 2> obj;
            double sr = 48000.0, at = 0.0, mix = 1.0, wait = 0.0;
            int on = 0;
            bool fresh = true;
        };
        struct Chain { std::array<sk::Biquad, 7> f; double dc = 0.0; };
        std::array<Chain, 3> sch;
        sk::Pan dirPan, dirPanT, wetL, wetLT, wetR, wetRT;
        Head head;
        double angle = 0.0, azNow = 0.0, earSide = 0.0, rearK = 0.0, rearC = 0.3, rearLp = 0.0;
        double panTl = 1.0, panTr = 1.0, wetPl = 1.0, wetPr = 1.0, wetTl = 1.0, wetTr = 1.0, kGlide = 0.007, kTurn = 0.12;
        bool panSnap = false;
        // the travel time after a move
        double dopOld = 0.0, dopX = 0.0, dopEnv = 0.0, dopIn = 0.0, dopPk = 0.0, dopDec = 0.9997, dopDec2 = 0.99999, heldAngle = 0.0, heldDoppler = 0.0, heldMotion = 0.0;

        // 3.7 Match levels: the loudness (highs lifted, lows eased) of what comes in against what goes out, over about 1.2 s, only while
        // something comes in, so a pause or a ringing tail does not move it. The first moments are a plain average, so it settles at once.
        void resetMatch()
        {
            for (auto& b : kwHp) b.reset();
            for (auto& b : kwSh) b.reset();
            mIn = mOut = mNow = 0.0; mCount = 0;
        }

        void levelMatch (double l, double r, double* out)
        {
            if (matchOn)
            {
                const double a = kwSh[0].process (kwHp[0].process (l)), b = kwSh[1].process (kwHp[1].process (r));
                double po = 0.0;
                for (int c = 0; c < spatial.outputs(); ++c) { const double y = kwSh[(size_t) (c + 2)].process (kwHp[(size_t) (c + 2)].process (out[c])); po += y * y; }
                const double pi = a * a + b * b;
                mNow = pi + (mNow - pi) * mFast;
                double target = matchDb;                        // (held while nothing comes in)
                if (mNow > std::max (1.0e-6, 0.01 * mIn))     // (a tail ringing on after the sound does not count)
                {
                    ++mCount;
                    const double k = std::max (mSlow, 1.0 / (double) mCount);
                    mIn += (pi - mIn) * k; mOut += (po - mOut) * k;
                    if (mCount > (long long) (0.03 * sr) && mOut > 1.0e-12)
                        target = sk::clampd (10.0 * std::log10 (mIn / mOut) + 20.0 * std::log10 (std::max (1.0e-6, gainS)), -12.0, 30.0);
                }
                matchDb = target + (matchDb - target) * mGlide;
            }
            else { matchDb *= mGlide; if (std::abs (matchDb) < 1.0e-3) matchDb = 0.0; }
            matchLin = sk::dbToLin (matchDb);
            for (int c = 0; c < spatial.outputs(); ++c) out[c] *= matchLin;
        }
        std::array<sk::Biquad, 10> kwHp, kwSh;                  // in (2), out (up to 8)
        double mIn = 0.0, mOut = 0.0, mNow = 0.0, mFast = 0.0, mSlow = 0.0, mGlide = 0.0, matchDb = 0.0, matchLin = 1.0;
        long long mCount = 0;
        bool matchOn = false;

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
            dopOld = dopNow; dopX = 1.0; dopEnv = dopIn = 1.0; dopPk = 0.0;
            dopNow = dopTgt = kind == 2 ? 0.0 : sk::clampd ((mFar - mClose) / 343.0 * prm[pDoppler] * 0.01, 0.0, 0.95);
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
                if (u >= 1.0) { u = 1.0; moving = false; held = true; heldAngle = P (pAngle); heldDoppler = P (pDoppler); heldMotion = P (pMotion); }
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
                if (std::abs (P (pDistance) - heldKnob) > 0.5 || std::abs (P (pAngle) - heldAngle) > 0.5 || (dopNow > 0.0 && (P (pDoppler) != heldDoppler || P (pMotion) != heldMotion))) held = false;   // the puck or its dials moved: back to them
                else { dT = heldMetres; sideT = heldSide; }
            }
            metres += (dT - metres) * (moving ? 0.5 : k);
            motionSide += (sideT - motionSide) * (moving ? 0.5 : k);
            const double air = P (pAir) * 0.01;
            // the air: strong at the top (the highs are gone well before it is far)
            const double airCut = sk::clampd (18000.0 * std::exp (-metres * (0.05 + 4.8 * air) / 70.0), 350.0, 20000.0);
            airLp[0].lowpass (sr, airCut, 0.7071);
            airLp[1].lowpass (sr, airCut * 1.15, 0.7071);
            // Make-up: that fraction of the level the distance takes off (in dB) is put back, so a far sound is not too quiet
            const double dg = std::pow (sk::distanceGain (metres, 8.0, 0.9), 1.0 - 0.01 * P (pMakeup));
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
            for (int i = 0; i < kBar; ++i) pw[(size_t) i] += (goal[i] - pw[(size_t) i]) * (snap ? 1.0 : 0.05);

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
            place (a);

            // the haunted place (Haunt, simplified): a place, echoes, whispers, a presence; only its wet sound is used
            {
                const int hp = std::max (0, std::min (6, (int) std::lround (P (pHaunt))));
                hauntOn = hp > 0;
                if (hauntOn)
                {
                    float w[hnt::kNumParams];
                    for (int i = 0; i < hnt::kNumParams; ++i) w[i] = hnt::kParams[i].def;
                    w[hnt::pSpace] = (float) (hp - 1); w[hnt::pDirect] = 0.0f; w[hnt::pRoom] = 80.0f;
                    w[hnt::pEchoes] = (float) P (pHEchoes); w[hnt::pWhispers] = (float) P (pHWhispers); w[hnt::pPresence] = (float) P (pHPresence);
                    w[hnt::pWeather] = 0.0f;   // (4.0: Farcall has no weather any more)
                    haunt.setParams (w);
                }
            }
            controlMaterial();
            gainT = sk::dbToLin (P (pOutput));
            {
                const bool m = P (pMatch) > 0.5;
                if (m && ! matchOn) resetMatch();
                matchOn = m;
            }
            limiter.setCeiling (sk::dbToLin (P (pCeiling)));
            if (snap) gainS = gainT;   // (otherwise Output glides per sample in process: a block-rate step clicked)
            snap = false;
        }

        //======================================================================
        // 2.0: materials, the opening and jittered early reflections (Crypt's ideas, in plain C++)
        struct Material { double mass, sharp, mf[3], mg[3], mq[3]; };
        static const Material& material (int i)
        {
            static const Material t[6] =
            {
                { 420.0, 1.25, { 92.0, 215.0, 490.0 },  { 5.5, 4.0, 2.5 },   { 4.2, 5.5, 6.0 } },     // stone
                { 260.0, 1.35, { 335.0, 880.0, 2180.0 }, { 7.5, 6.5, 5.0 },  { 9.5, 12.0, 14.0 } },   // iron
                {  68.0, 0.95, { 142.0, 385.0, 910.0 }, { 6.0, 4.8, 3.0 },   { 3.5, 4.2, 4.8 } },     // oak
                {  95.0, 0.75, { 68.0, 158.0, 315.0 },  { 6.8, 4.2, -3.0 },  { 2.2, 2.6, 3.0 } },     // flesh
                {  12.0, 0.45, { 180.0, 520.0, 1450.0 }, { 1.5, 1.2, -4.0 }, { 1.4, 1.8, 2.0 } },     // mist
                {  45.0, 1.15, { 260.0, 1180.0, 3100.0 }, { 4.0, 7.0, 5.5 }, { 6.5, 10.5, 11.0 } },   // stained glass
            };
            return t[std::max (0, std::min (5, i))];
        }

        struct MatCh { sk::Biquad lo, lp1, lp2, dl1, dl2, dsh, hp, bp, mod[3]; double loEnv = 0.0; };

        void resetMat()
        {
            for (auto& c : mc) { c.lo.reset(); c.lp1.reset(); c.lp2.reset(); c.dl1.reset(); c.dl2.reset(); c.dsh.reset(); c.hp.reset(); c.bp.reset(); for (auto& m : c.mod) m.reset(); c.loEnv = 0.0; }
            for (auto& r : itdRing) r.clear();
        }

        // (the filters of channel 0 are the master; the others copy the coefficients and keep their own state)
        void copyMat()
        {
            for (size_t c = 1; c < mc.size(); ++c)
            {
                coef (mc[c].lp1, mc[0].lp1); coef (mc[c].lp2, mc[0].lp2); coef (mc[c].dl1, mc[0].dl1); coef (mc[c].dl2, mc[0].dl2);
                coef (mc[c].dsh, mc[0].dsh); coef (mc[c].hp, mc[0].hp); coef (mc[c].bp, mc[0].bp);
                for (size_t m = 0; m < 3; ++m) coef (mc[c].mod[m], mc[0].mod[m]);
            }
        }

        inline double matProc (int ch, double x)
        {
            MatCh& m = mc[(size_t) ch];
            double y = x;
            if (ch == 0) matEnv += (std::abs (x) - matEnv) * (std::abs (x) > matEnv ? 0.01 : 0.0003);
            if (matW > 1.0e-4)
            {
                // through the mass: the lows squashed, the corner of the mass law, the modal rings
                const double lo = m.lo.process (x), mid = x - lo;
                m.loEnv += (std::abs (lo) - m.loEnv) * 0.002;
                double b = m.lp2.process (m.lp1.process (lo / (1.0 + 4.0 * m.loEnv) + mid));
                b = m.mod[2].process (m.mod[1].process (m.mod[0].process (b)));
                // round the edge: the diffraction path
                const double a = m.dsh.process (m.dl2.process (m.dl1.process (x)));
                double s = (gB * b + gA * a) * matG;
                itdRing[(size_t) ch].push (s);
                s = itdRing[(size_t) ch].read (itdSm[(size_t) ch]);
                y = x + (s - x) * matW;
            }
            if (openW > 1.0e-4) y += gC * (m.hp.process (x) + 0.9 * m.bp.process (x));
            return y;
        }

        void fillJitter (unsigned s)
        {
            sk::Rng r; r.seed (s * 2654435761u + 977u);
            for (auto& j : jit01) j = r.uni();
        }

        void controlMaterial()
        {
            const auto P = [this] (int i) { return (double) prm[(size_t) i]; };
            const double k = snap ? 1.0 : 0.05;
            const int mi = std::max (0, std::min (6, (int) std::lround (P (pMaterial))));
            const double op = sk::clampd (P (pOpening) * 0.01, 0.0, 1.0);
            const double occ = sk::clampd (P (pAmount) * 0.01, 0.0, 1.0);
            if (mi > 0) matIdxUsed = mi - 1;
            matIdxShown = mi;
            matW += ((mi > 0 ? 1.0 : 0.0) - matW) * k;
            if (mi == 0 && matW < 1.0e-3) matW = 0.0;
            openW += (op - openW) * k;
            if (op <= 0.0 && openW < 1.0e-3) openW = 0.0;
            matActive = matW > 0.0 || openW > 0.0;
            if (matActive && ! matWas) resetMat();
            matWas = matActive;

            // jittered early reflections
            {
                const double j = sk::clampd (P (pJitter) * 0.01, 0.0, 1.0), room = P (pRoom) * 0.01;
                static const double base[kErTaps] = { 4.1, 6.7, 9.3, 12.2, 15.8, 19.4, 23.9, 28.7, 33.4, 38.6, 43.1, 47.7 };
                for (int t = 0; t < kErTaps; ++t)
                {
                    const double ms = base[t] + (jit01[(size_t) t] - 0.5) * 6.0 * j;
                    const double dlT = ms * 0.001 * sr, drT = (base[(kErTaps - 1 - t)] * 0.93 + (jit01[(size_t) (kErTaps + t)] - 0.5) * 6.0 * j) * 0.001 * sr;
                    erDl[(size_t) t] += (dlT - erDl[(size_t) t]) * (snap ? 1.0 : 0.2);
                    erDr[(size_t) t] += (drT - erDr[(size_t) t]) * (snap ? 1.0 : 0.2);
                    erGn[(size_t) t] = 0.62 * std::pow (0.85, t);
                }
                erG = j > 0.0 ? 0.9 * j * (0.3 + 0.7 * room) : 0.0;
            }
            if (! matActive) return;

            const Material& pr = material (matIdxUsed);
            const double thickCm = 4.0 + 36.0 * occ, thickShift = 1.25 - 0.53 * (sk::clampd (thickCm, 1.0, 200.0) - 1.0) / 199.0;
            const double mass = pr.mass * thickCm * 0.01;
            const double corner = sk::clampd (950.0 / std::sqrt (1.0 + 0.08 * mass) * (1.15 - 0.65 * occ), 55.0, 2400.0);
            gB = sk::dbToLin (-6.0 * std::log10 (1.0 + 0.04 * mass) * occ) * (0.08 + 0.77 * occ) * (1.0 - 0.6 * op);
            const double delta = (0.01 + 0.5 * std::pow (occ, 1.5)) * pr.sharp;
            const double fres = sk::clampd (343.0 / (4.0 * delta), 110.0, 18000.0);
            gA = sk::dbToLin (-16.0 * std::pow (occ, 1.35) * pr.sharp) * (1.0 - 0.55 * occ) * (0.6 + 0.4 * op);
            mc[0].lp1.lowpass (sr, corner, 0.85);
            mc[0].lp2.lowpass (sr, corner * 1.25, 0.75);
            mc[0].dl1.lowpass (sr, fres, 0.707);
            mc[0].dl2.lowpass (sr, std::min (19000.0, fres * 1.65), 0.65);
            mc[0].dsh.highShelf (sr, sk::clampd (fres * 0.55, 250.0, 4500.0), -14.0 * occ);
            // the rings: loud hits shake them harder (up to 7.5 dB)
            const double reso = 0.7 + 0.3 * occ;
            matBoost = 7.5 * (0.5 + 0.5 * occ) * sk::clampd (matEnv * 8.0, 0.0, 1.0);
            for (int m = 0; m < 3; ++m)
            {
                const double g0 = pr.mg[m] * reso * (0.25 + 0.75 * occ) + matBoost * (1.0 - 0.2 * m);
                const double q = (1.2 + (pr.mq[m] - 1.2) * reso) * (1.0 + 0.08 * matBoost);
                mc[0].mod[(size_t) m].peaking (sr, pr.mf[m] * thickShift, q, g0);
            }
            // the opening: a pinhole leak of the highs and a slit whistle
            const double hpHz = sk::clampd (3800.0 * std::pow (1.0 - op, 1.6) + 280.0, 280.0, 4200.0);
            const double whHz = sk::clampd ((2900.0 - 1800.0 * op) / std::sqrt (1.0 + 0.015 * thickCm), 550.0, 4800.0);
            mc[0].hp.highpass (sr, hpHz, 0.85);
            mc[0].bp.bandpass (sr, whHz, 7.5 - 5.7 * op);
            gC = std::pow (openW, 0.85) * 0.8;   // (the smoothed opening: the leak fades in with the filters, it does not step)
            copyMat();
            // Woodworth: the far ear hears it later
            const double th = earSide * 1.2;
            const double itd = (0.0875 / 343.0) * (std::abs (th) + std::sin (std::abs (th))) * sr;
            const double dT[3] = { 0.0006 * sr + (earSide > 0.0 ? itd : 0.0), 0.0006 * sr + (earSide < 0.0 ? itd : 0.0), 0.0006 * sr };
            for (int c = 0; c < 3; ++c) itdSm[(size_t) c] += (dT[c] - itdSm[(size_t) c]) * (snap ? 1.0 : 0.2);
            // level: what the material takes off a programme-like sound (flat to 1 kHz, then -3 dB/oct) is put back, less a touch for the thickness
            double pIn = 0.0, pOut = 0.0;
            for (int i = 0; i < 28; ++i)
            {
                const double f = 40.0 * std::pow (2.0, i * 0.25), w = f < 1000.0 ? 1.0 : 1000.0 / f;
                const double hb = magSq (mc[0].lp1, f) * magSq (mc[0].lp2, f) * magSq (mc[0].mod[0], f) * magSq (mc[0].mod[1], f) * magSq (mc[0].mod[2], f);
                const double ha = magSq (mc[0].dl1, f) * magSq (mc[0].dl2, f) * magSq (mc[0].dsh, f);
                pIn += w; pOut += w * (gB * gB * hb + gA * gA * ha);
            }
            const double lossDb = -10.0 * std::log10 (std::max (1.0e-9, pOut / pIn));
            const double gT = sk::dbToLin (sk::clampd (lossDb - 0.5 * occ, -6.0, 18.0));
            matG += (gT - matG) * (snap ? 1.0 : 0.15);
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
        static constexpr int kErTaps = 12;
        bool matActive = false, matWas = false, erWas = false;
        int matIdxUsed = 0, matIdxShown = 0;
        double matW = 0.0, openW = 0.0, gA = 0.0, gB = 0.0, gC = 0.0, matG = 1.0, matEnv = 0.0, matBoost = 0.0, erG = 0.0;
        std::array<MatCh, 3> mc;   // left, right; in surround the sound, the place left, the place right
        std::array<double, 3> itdSm { 30.0, 30.0, 30.0 };
        std::array<sk::Ring, 3> itdRing;
        sk::Ring erRing;
        std::array<double, kErTaps> erDl {}, erDr {}, erGn {};
        std::array<double, 2 * kErTaps> jit01 {};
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
