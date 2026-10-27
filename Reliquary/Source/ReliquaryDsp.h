#pragma once

// Reliquary DSP: your sound strikes an old relic, and the relic rings.
//
// Every relic is a bank of tuned resonances (a real bell's partials, a gong's
// inharmonic ones, a harp string's harmonics...) and a way of being played:
//   struck  - the attack of your sound is the mallet (bell, music box, gong,
//             harp, chimes)
//   blown   - your sound's shape breathes noise through the bore (bone flute)
//   buzzed  - lips buzzing at the note, shaped by your sound (war horn)
// One note, a chord, or the chord as an arpeggio (four banks). Age cracks the
// relic (partials drift out of tune and beat), rusts it (the highs die fast,
// grit in the strike) and loses tines (partials go missing). Then the place:
// a shrine, a crypt or an open field.
//
// Your sound lives in memory slot 0 (saved with the session): drop a file, or
// ARM INPUT and the next thing you play on the track becomes it. With nothing
// loaded a built-in mallet is used. The input can ring it too: on every hit,
// or by going through the relic (Input Through Relic: the track excites the
// resonances directly, its level matched, and Through takes the plain track
// away so you only hear it as the relic).

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkCapture.h"
#include "ReliquaryParams.h"
#include <array>

namespace rlq
{
    class Dsp
    {
    public:
        static constexpr int NB = 4, NP = 12, SLOTS = 1;
        static constexpr double kMaxSeconds = 4.0;

        struct View
        {
            bool active = false, usingStarter = true;
            int relic = 0, strikes = 0, memVersion = 0, banks = 1;
            std::array<float, NB> level {};
            std::array<float, NB> hz {};
            float age = 0;
            bool armed = false, recording = false;
            int captures = 0;
            float recProgress = 0;
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            cap = (int) (kMaxSeconds * sr);
            mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
            mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            makeStarter();
            capture.prepare (sr, kMaxSeconds);
            msK = 1.0 - std::exp (-1.0 / (2.0 * sr));
            pkIn.set (sr, 0.002, 0.25);
            pkOut.set (sr, 0.0005, 0.25);
            reverb.prepare (sr, 2.6, 2718u);
            reverb.setDiffusion (0.65);
            echo.init ((int) (0.6 * sr));
            echoLp.c = sk::lpCoef (2500.0, sr);
            limiter.prepare (sr);
            spatial.prepare (sr);
            fastEnv.set (sr, 0.0008, 0.03);
            slowEnv.set (sr, 0.03, 0.35);
            dcIn.c = sk::lpCoef (60.0, sr);
            reset();
        }

        void reset()
        {
            reverb.reset(); limiter.reset(); echo.clear();
            for (auto& b : bank) { for (auto& r : b.res) r.reset(); b.on = false; b.pos = 0; b.lvl = 0; }
            holdoff = 0; ctl = 0; ringing = false; silentFor = 0;
            capture.reset(); thruGain = 20.0; msIn = msOut = 0.0; lim = 1.0; pkIn.v = pkOut.v = 0.0;
            dirty = true;
        }

        int getLatencySamples() const { return limiter.latency(); }

        void setOutput (sk::OutMode m, double lfe)
        {
            spatial.setLfe (lfe);
            if (m != spatial.mode()) { spatial.setMode (m); dirty = true; }
        }

        void regenerate (unsigned int newSeed) { seed = newSeed; rng.seed (newSeed); dirty = true; }

        void command (int c)
        {
            if (c == cmdRing) strike (1.0);
            else if (c == cmdStop) { for (auto& b : bank) { for (auto& r : b.res) r.reset(); b.on = false; } ringing = false; }
            else if (c == cmdArm) capture.toggle();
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
            for (auto& b : bank) b.on = false;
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

            relic   = std::max (0, std::min (6, (int) std::lround (v[pRelic])));
            note    = std::max (0, std::min (11, (int) std::lround (v[pNote])));
            octave  = std::max (1, std::min (6, (int) std::lround (v[pOctave])));
            play    = std::max (0, std::min (2, (int) std::lround (v[pPlay])));
            chord   = std::max (0, std::min (5, (int) std::lround (v[pChord])));
            arpStep = v[pArpRate];
            ringK   = v[pRing] / 100.0;
            bright  = v[pBright] / 100.0;
            strikeLv = v[pStrike] / 100.0;
            age     = v[pAge] / 100.0;
            place   = std::max (0, std::min (2, (int) std::lround (v[pPlace])));
            space   = v[pSpace] / 100.0;
            trigger = std::max (0, std::min (2, (int) std::lround (v[pTrigger])));
            dryAmt  = v[pDry] / 100.0;
            through = v[pThrough] / 100.0;
            outGain = sk::dbToLin (v[pOutput]);
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));

            nBanks = play == 0 ? 1 : NB;
            tune();
            malletLp = sk::lpCoef (500.0 * std::pow (30.0, bright), sr);
            switch (place)
            {
                case 0:  reverb.set (1.5, 2.6, 7000.0, 0.6); break;   // shrine: stone, bright
                case 1:  reverb.set (2.4, 5.5, 2400.0, 0.9); break;   // crypt: long and dark
                default: reverb.set (0.9, 0.9, 9000.0, 0.3); break;   // field: open air, an echo off the hills
            }
            spatial.placePan (centre, 0.0, 0.0, 0.0);
            spatial.placePan (sideL, -1.3, 0.1, -0.8);
            spatial.placePan (sideR, 1.3, 0.1, 0.8);
            for (int k = 0; k < NB; ++k)
            {
                const double pan = nBanks == 1 ? 0.0 : (k - 1.5) / 1.5 * 0.55;
                spatial.placePan (bank[(size_t) k].pan, pan * 1.1, 0.05, pan);
            }
            dirty = false;
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            const double mono = 0.5 * (inL + inR);
            if (--ctl <= 0) { ctl = kCtl; control(); }

            // ARM INPUT: the next thing you play becomes your sound, and rings it
            const bool capturing = capture.armed || capture.recording;
            if (capturing && capture.process (mono, captureAllowed, mAudio.data(), mMeta.data(), cap))
            {
                ++memVersion;
                for (auto& b : bank) b.on = false;
                strike (1.0);
            }

            // the input can ring it
            const double f = fastEnv.process (mono), s = slowEnv.process (mono);
            if (holdoff > 0) --holdoff;
            if (trigger == 1 && ! capturing && holdoff == 0 && f > 0.02 && f > s * 2.2)
            {
                strike (std::min (1.0, f * 3.0));
                holdoff = (int) (0.12 * sr);
            }
            // ... or go through it: the track drives the resonances, its level matched
            const double live = trigger == 2 ? (mono - (dcS = dcIn.c * dcS + (1.0 - dcIn.c) * mono)) * through : 0.0;
            if (trigger == 2 && std::abs (live) > 1.0e-4) ringing = true;

            const auto& R = rel();
            spatial.begin (bus);
            double total = 0.0, dryShot = 0.0;
            std::array<double, NB> ys {};
            for (int k = 0; k < nBanks; ++k)
            {
                auto& b = bank[(size_t) k];
                double ex = 0.0;
                if (b.on)
                {
                    if (b.delay > 0) --b.delay;
                    else
                    {
                        const double x = smp (b.pos) * normGain();
                        const double t = b.pos / sr;
                        if (k == 0) dryShot += x;
                        if (R.kind == 0)
                        {
                            // struck: the attack of your sound is the mallet
                            const double w = std::exp (-t / (0.03 + 0.09 * bright));
                            b.lp = malletLp * b.lp + (1.0 - malletLp) * x;
                            ex = b.lp * w * b.vel + (age > 0.01 ? rng.bip() * age * 0.08 * w * b.vel : 0.0);
                        }
                        else
                        {
                            // blown or buzzed: your sound's shape plays it
                            // (a short sound still blows a whole note: at least 0.4 s, then a 0.3 s release)
                            b.env = std::max (std::abs (x), b.env * b.envRel);
                            const double att = std::min (1.0, t / (R.kind == 1 ? 0.05 : 0.12));
                            const double held = t < 0.4 ? 0.7 : 0.7 * std::exp (-(t - 0.4) / 0.12);
                            const double e = std::min (1.0, std::max (held, b.env * 3.0)) * att * b.vel;
                            if (R.kind == 1) ex = rng.bip() * e * 0.6;
                            else
                            {
                                const double scoop = 1.0 - 0.06 * std::exp (-t / 0.08);
                                b.buzz += b.hz * scoop / sr;
                                if (b.buzz >= 1.0) b.buzz -= 1.0;
                                ex = (b.buzz < 0.12 ? 1.0 : -0.136) * e * (0.6 + 0.6 * bright) + rng.bip() * e * 0.05;
                            }
                        }
                        b.pos += 1.0;
                        if (b.pos >= std::max ((double) len(), R.kind == 0 ? 0.0 : 0.4 * sr) + (R.kind == 0 ? 0.0 : 0.6 * sr)) b.on = false;
                    }
                }
                double y = 0.0;
                const double inSym = live * thruGain;
                for (int i = 0; i < b.np; ++i)
                {
                    const double in = ex * b.kick[(size_t) i] + inSym * b.symKick[(size_t) i];
                    y += b.res[(size_t) i].process (in) * b.gain[(size_t) i];
                }
                if (age > 0.02)   // cracks: the partials beat against each other
                {
                    b.beatPh += b.beatHz / sr;
                    if (b.beatPh >= 1.0) b.beatPh -= 1.0;
                    y *= 1.0 - 0.45 * age * (0.5 + 0.5 * sk::sin01 (b.beatPh));
                }
                y = std::tanh (y * 0.8) * 1.25;
                b.lvl = std::max (b.lvl * 0.9996, std::abs (y));
                ys[(size_t) k] = y;
                total += y;
            }
            // through the relic: never more than 6 dB over the track at any moment
            // (a partial your sound sweeps across can ring up hugely)
            if (trigger == 2)
            {
                const double pi = pkIn.process (live), po = pkOut.process (total * 0.5);
                const double want = po > std::max (2.0 * pi, 1.0e-5) ? std::max (2.0 * pi, 1.0e-5) / po : 1.0;
                lim += (want - lim) * (want < lim ? 0.02 : 0.0004);
            }
            else lim = 1.0;
            for (int k = 0; k < nBanks; ++k) bus.add (ys[(size_t) k] * 0.5 * lim, bank[(size_t) k].pan);
            if (strikeLv > 0.001) bus.add (dryShot * strikeLv * 0.7, centre);

            // keep the relic as loud (in power) as the track going into it (slowly, in dB)
            if (trigger == 2)
            {
                const double heard = total * 0.5 * lim;   // what you hear (each bank goes out at half, then the safety limit)
                msIn += (live * live - msIn) * msK;
                msOut += (heard * heard - msOut) * msK;
                if (msIn > 1.0e-7 && msOut > 1.0e-14)
                    thruGain = sk::clampd (thruGain * std::exp (sk::clampd (0.5 * std::log (msIn / msOut), -1.0, 1.0) * 0.00005), 0.05, 4000.0);
            }

            // the place
            double o[8], rl, rr;
            const double send = total * space * 0.35;
            double echoIn = 0.0;
            if (place == 2)
            {
                const double e = echo.read (0.38 * sr);
                echoIn = echoLp.process (e) * 0.35;
                echo.push (send + echoIn);
            }
            reverb.processMulti (send + echoIn * 0.5, o, rl, rr);
            spatial.reverb (bus, o, rl, rr);
            if (place == 2) { bus.add (echoIn * 0.7, sideL); bus.add (echoIn * 0.5, sideR); }

            outEnv = std::max (outEnv * 0.9998, std::abs (total) + std::abs (rl) + std::abs (rr));
            bus.scaleAll (outGain);
            const double dryK = dryAmt * (trigger == 2 ? 1.0 - through : 1.0);
            bus.dryL = inL * dryK;
            bus.dryR = inR * dryK;
            spatial.render (bus, out);
            limiter.process (out, spatial.outputs());
        }

        // For offline renders: true once the relic has stopped ringing.
        bool finished() const
        {
            for (auto& b : bank) if (b.on) return false;
            return silentFor > (int) (0.3 * sr);
        }

        void fillView (View& vw) const
        {
            vw.active = ringing;
            vw.usingStarter = usingStarter();
            vw.relic = relic;
            vw.strikes = strikes;
            vw.memVersion = memVersion;
            vw.armed = capture.armed; vw.recording = capture.recording;
            vw.captures = capture.captures; vw.recProgress = capture.progress();
            vw.banks = nBanks;
            vw.age = (float) age;
            for (int k = 0; k < NB; ++k)
            {
                vw.level[(size_t) k] = k < nBanks ? (float) std::min (1.0, bank[(size_t) k].lvl * 3.0) : 0.0f;
                vw.hz[(size_t) k] = (float) bank[(size_t) k].hz;
            }
        }

    private:
        static constexpr int kCtl = 64;

        struct Relic
        {
            int n, kind;              // kind: 0 struck, 1 blown, 2 buzzed
            double ratio[NP], gain[NP], decay[NP];
            double level;
        };

        const Relic& rel() const
        {
            static const Relic t[7] =
            {
                // Bell: hum, prime, tierce, quint, nominal and the upper partials of a cast bell
                { 11, 0, { 0.5, 1.0, 1.183, 1.506, 2.0, 2.514, 2.662, 3.011, 4.166, 5.433, 6.796 },
                         { 0.55, 0.8, 0.6, 0.4, 0.7, 0.32, 0.28, 0.3, 0.2, 0.14, 0.1 },
                         { 6.0, 4.5, 3.6, 3.0, 2.6, 2.0, 1.8, 1.6, 1.2, 0.9, 0.7 }, 0.7 },
                // Bone flute: a breathy bore, odd harmonics strongest
                { 6, 1, { 1.0, 2.0, 3.0, 4.0, 5.0, 6.0 },
                        { 1.0, 0.3, 0.35, 0.08, 0.1, 0.03 },
                        { 0.35, 0.3, 0.25, 0.2, 0.18, 0.15 }, 1.0 },
                // War horn: buzzing lips through a long horn
                { 8, 2, { 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0 },
                        { 1.0, 0.85, 0.65, 0.5, 0.38, 0.26, 0.18, 0.12 },
                        { 0.25, 0.22, 0.2, 0.18, 0.15, 0.13, 0.12, 0.1 }, 1.0 },
                // Music box: a plucked steel tine
                { 4, 0, { 1.0, 3.01, 5.8, 9.6 },
                        { 1.0, 0.12, 0.3, 0.1 },
                        { 2.2, 0.8, 0.5, 0.3 }, 5.0 },
                // Temple gong: inharmonic, with a deep hum
                { 10, 0, { 1.0, 1.47, 1.98, 2.43, 2.97, 3.56, 4.08, 4.83, 5.6, 0.5 },
                         { 0.9, 0.7, 0.6, 0.5, 0.45, 0.35, 0.3, 0.25, 0.2, 0.6 },
                         { 7.0, 6.0, 5.0, 4.5, 4.0, 3.5, 3.0, 2.5, 2.0, 8.0 }, 0.45 },
                // Tendon harp: a stiff, gut-dark string
                { 10, 0, { 1.0, 2.001, 3.004, 4.008, 5.014, 6.02, 7.03, 8.04, 9.05, 10.07 },
                         { 1.0, 0.55, 0.38, 0.28, 0.2, 0.15, 0.1, 0.07, 0.05, 0.03 },
                         { 2.6, 2.0, 1.6, 1.3, 1.1, 0.9, 0.8, 0.7, 0.6, 0.5 }, 0.6 },
                // Iron chime: a hanging bar, with a twin that beats
                { 6, 0, { 1.0, 2.756, 5.404, 8.933, 13.345, 1.004 },
                        { 1.0, 0.6, 0.4, 0.25, 0.14, 0.5 },
                        { 5.0, 3.0, 2.0, 1.4, 1.0, 5.0 }, 2.6 },
            };
            return t[relic];
        }

        int interval (int k) const
        {
            static const int ch[6][NB] = { { 0, 3, 7, 12 }, { 0, 4, 7, 12 }, { 0, 5, 7, 12 }, { 0, 3, 6, 9 }, { 0, 7, 12, 19 }, { 0, 1, 6, 12 } };
            return ch[chord][k];
        }

        // Tunes the banks to the note / chord, with the relic's age.
        void tune()
        {
            const auto& R = rel();
            const double base = 440.0 * std::pow (2.0, (note - 9) / 12.0 + (octave - 4));
            for (int k = 0; k < NB; ++k)
            {
                auto& b = bank[(size_t) k];
                b.hz = base * std::pow (2.0, interval (k) / 12.0);
                b.np = R.n;
                sk::Rng ar; ar.seed (seed * 31u + (unsigned) k * 977u + (unsigned) relic * 13u + 5u);
                b.beatHz = 0.4 + age * ar.range (1.5, 4.0);
                for (int i = 0; i < R.n; ++i)
                {
                    const double crack = 1.0 + age * (i <= 1 ? 0.006 : 0.035) * ar.bip();
                    const double hz = b.hz * R.ratio[i] * crack;
                    const bool missing = i >= 2 && ar.uni() < age * 0.45;
                    const double rust = 1.0 / (1.0 + age * 1.6 * (double) i / R.n);
                    const double dec = R.decay[i] * ringK * rust * (trigger == 2 ? 0.35 : 1.0);   // through: a body, not a gong
                    double gn = R.gain[i] * std::pow (R.ratio[i], (bright - 0.6) * 0.9);
                    if (missing || hz > sr * 0.45) gn = 0.0;
                    auto& r = b.res[(size_t) i];
                    r.set (sr, hz, dec, 1.0);
                    const double w = sk::twoPi * std::min (hz, sr * 0.45) / sr;
                    const double rr = std::exp (-6.9078 / (std::max (dec, 0.001) * sr));
                    // struck relics: an impulse rings the partial at about its gain
                    // blown / buzzed: the steady sound at the partial comes out at about its gain
                    const double impulseK = std::sin (w) / std::max (1.0e-9, r.g);
                    b.kick[(size_t) i] = R.kind == 0 ? impulseK * 0.025 : impulseK * (1.0 - rr) * (R.kind == 1 ? 110.0 : 8.0);
                    b.symKick[(size_t) i] = impulseK * std::sqrt (1.0 - rr) * 0.12;
                    b.gain[(size_t) i] = gn * R.level;
                }
                b.envRel = sk::timeCoef (0.08, sr);
            }
        }

        void strike (double vel)
        {
            const double strum = play == 1 ? 0.012 : (play == 2 ? arpStep : 0.0);
            for (int k = 0; k < nBanks; ++k)
            {
                auto& b = bank[(size_t) k];
                b.on = true;
                b.pos = 0.0;
                b.delay = (int) (k * strum * sr);
                b.vel = vel;
                b.env = 0.0;
                b.lp = 0.0;
            }
            ringing = true;
            silentFor = 0;
            ++strikes;
        }

        void control()
        {
            bool any = false;
            for (auto& b : bank) any = any || b.on;
            if (! any && outEnv < 2.0e-5) { silentFor += kCtl; if (silentFor > (int) (0.3 * sr) && trigger != 2) ringing = false; }
            else silentFor = 0;
        }

        int len() const { return usingStarter() ? (int) starter.size() : (int) mMeta[0]; }
        double normGain() const { return usingStarter() ? 1.0 : 0.5 / std::max (0.05f, mMeta[1]); }

        inline double smp (double pos) const
        {
            const float* d = usingStarter() ? starter.data() : mAudio.data();
            const int i = (int) pos;
            if (i < 0 || i >= len()) return 0.0;
            return d[i];
        }

        // A built-in mallet, so it rings before you load a sound.
        void makeStarter()
        {
            const int n = (int) (0.12 * sr);
            starter.assign ((size_t) n, 0.0f);
            sk::Rng r; r.seed (4242u);
            sk::Biquad bp; bp.bandpass (sr, 1800.0, 0.8);
            for (int i = 0; i < n; ++i)
            {
                const double t = i / sr;
                const double click = bp.process (r.bip()) * std::exp (-t / 0.004) * 1.6;
                const double thump = std::sin (sk::twoPi * 180.0 * t) * std::exp (-t / 0.02) * 0.5;
                starter[(size_t) i] = (float) (click + thump);
            }
        }

        //======================================================================
        struct Bank
        {
            bool on = false;
            double pos = 0, vel = 1, env = 0, envRel = 0.99, lp = 0, buzz = 0, hz = 220, beatPh = 0, beatHz = 1, lvl = 0;
            int delay = 0, np = 0;
            std::array<sk::Resonator, NP> res;
            std::array<double, NP> kick {}, symKick {}, gain {};
            sk::Pan pan;
        };

        double sr = 48000.0;
        int cap = 192000;
        std::vector<float> mAudio, mMeta, starter;
        sk::Rng rng;
        unsigned int seed = 1;
        std::array<float, kNumParams> last {};
        bool dirty = true, ringing = false, captureAllowed = true;
        double through = 1.0, thruGain = 20.0, msIn = 0.0, msOut = 0.0, msK = 0.0001, lim = 1.0;
        sk::Env pkIn, pkOut;
        sk::Capture capture;
        int ctl = 0, holdoff = 0, memVersion = 0, strikes = 0, silentFor = 0;

        int relic = 0, note = 9, octave = 3, play = 0, chord = 0, place = 0, trigger = 0, nBanks = 1;
        double arpStep = 0.16, ringK = 1, bright = 0.6, strikeLv = 0.25, age = 0.15, space = 0.4, dryAmt = 1, outGain = 1;
        double malletLp = 0.5, outEnv = 0, dcS = 0;

        std::array<Bank, NB> bank;
        sk::Env fastEnv, slowEnv;
        sk::Lp1 dcIn, echoLp;
        sk::Ring echo;
        sk::Pan centre, sideL, sideR;
        sk::Fdn8 reverb;
        sk::Spatial spatial;
        sk::Bus bus;
        sk::Limiter limiter;
    };
}
