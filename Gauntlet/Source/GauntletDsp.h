#pragma once

// Gauntlet DSP: a chain of four effects, each one a small game. The game's
// state is the modulation source, so you play the effect rather than turning
// its knobs. Everything runs on the audio thread from the seeded RNG, so Lock
// Randomness renders the same "run" every time.
//
//   Ricochet    - a ball bounces around a box. Each wall it hits fires a grain
//                 of delayed audio, panned to where it hit (floor darker,
//                 ceiling brighter). Pinball: one endless ball, its x and y
//                 bounce rates set by the Bounce Pattern (polyrhythms that lock
//                 to the host tempo). Drop: every input hit drops a ball that
//                 carries that moment and replays it on each bounce, faster and
//                 quieter, like a real bouncing ball.
//   Fishing     - a resonant filter. The hook's depth is the cutoff. Cast, wait
//                 (the bobber bobs), a fish bites, then it fights: tugs and line
//                 tension pull the cutoff and push the resonance until you land
//                 it (the filter opens) or the line snaps.
//   Cauldron    - saturation brewed from five ingredients (Ember tube, Bone
//                 fuzz, Frost fold, Venom octave, Moss tape). Stirring rotates
//                 which one dominates; dropping a dose adds a burst that
//                 dissolves; boiling over adds feedback and popping bubbles.
//   Dice Tower  - on the beat the dice roll. With luck, they choose a repeat:
//                 slice length, effect (repeat, reverse, half or double speed,
//                 fading stutter) and how long it holds.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "GauntletParams.h"
#include <array>

namespace gnt
{
    class Dsp
    {
    public:
        static constexpr int NB = 6, NV = 16, NHIT = 12;

        struct View
        {
            std::array<int, 4> slots {};
            std::array<float, 4> slotLevel {};
            // Ricochet
            std::array<float, NB * 2> ball {};
            std::array<float, NB> ballE {};
            std::array<float, NHIT * 3> hits {};     // x, y, age (s)
            std::array<float, 4> wallFlash {};       // left, right, top, bottom
            float bumperR = 0, bumperFlash = 0;
            int rcMode = 0, pattern = 0;
            // Fishing
            int fsState = 0, caught = 0, lost = 0;
            float depth = 0, castDepth = 0.7f, tension = 0, cutoff = 1000, stateTime = 0, fishDepth = 0, bite = 0;
            bool fsAuto = true;
            // Cauldron
            std::array<float, 5> weights {}, doses {};
            float boil = 0, heat = 0, stirPhase = 0, drive = 0;
            int pops = 0;
            // Dice Tower
            std::array<int, 3> dice { 1, 1, 1 };
            int numDice = 3, rollCount = 0, effect = 0;
            bool active = false, lucky = false;
            float sliceBeats = 0.25f, holdBeats = 1, progress = 0, beat = 0, every = 1, bpm = 120;
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            rcL.init ((int) (sr * 4.2)); rcR.init ((int) (sr * 4.2));
            dcRingL.init ((int) (sr * 6.0)); dcRingR.init ((int) (sr * 6.0));
            for (auto& c : boilComb) c.init ((int) (sr * 0.012) + 8);
            for (auto& w : wow) w.init ((int) (sr * 0.01) + 8);
            for (auto& p : pop) p.reset();
            limiter.prepare (sr);
            spatial.prepare (sr);
            objL.prepare (sr); objR.prepare (sr);
            objL.set (-0.52, 0.0, 2.0); objR.set (0.52, 0.0, 2.0);   // binaural: the stereo pair, at your ears
            fastEnv.set (sr, 0.0008, 0.03);
            slowEnv.set (sr, 0.03, 0.35);
            cdInEnv.set (sr, 0.05, 0.4);
            cdOutEnv.set (sr, 0.05, 0.4);
            fishDrift.set (sr, 0.35);
            fishDrift2.set (sr, 1.3);
            chop.set (sr, 0.8);
            reset();
        }

        void reset()
        {
            rcL.clear(); rcR.clear(); dcRingL.clear(); dcRingR.clear();
            for (auto& c : boilComb) c.clear();
            for (auto& w : wow) w.clear();
            limiter.reset();
            for (auto& b : balls) b = Ball {};
            for (auto& v : voices) v.on = false;
            for (auto& h : hitList) h = Hit {};
            fsState = fsReeled; fsTimer = 0; depth = 0; tension = 0; caught = lost = 0; snapTimer = 0;
            svfL = svfR = Svf {};
            cutoffLog = std::log (18000.0);
            doses.fill (0.0);
            dcActive = false; rollCount = 0;
            beat = 0.0; lastRollIdx = -1; ctl = 0; fbL = fbR = 0;
            dirty = true;
        }

        int getLatencySamples() const { return limiter.latency(); }

        void setOutput (sk::OutMode m, double lfe)
        {
            spatial.setLfe (lfe);
            if (m != spatial.mode()) { spatial.setMode (m); dirty = true; }
        }

        void regenerate (unsigned int newSeed) { rng.seed (newSeed); }

        void setTransport (double newBpm, double ppq, bool playing)
        {
            bpm = sk::clampd (newBpm, 20.0, 400.0);
            if (playing)
            {
                const bool jump = ! hostPlaying || std::abs (ppq - beat) > 0.02;
                beat = ppq;
                if (jump)
                {
                    // starting (or looping) exactly on a roll point rolls there too
                    const double e = std::max (0.125, every);
                    const long long idx = (long long) std::floor (beat / e + 1e-9);
                    lastRollIdx = (beat / e - (double) idx) < 0.02 ? idx - 1 : idx;
                }
            }
            hostPlaying = playing;
        }

        void command (int c)
        {
            if (c == cmdDropBall) dropBall (rng.range (0.2, 0.8));
            else if (c == cmdNudge)
            {
                auto& b = balls[0];
                b.vx *= rng.range (0.85, 1.2); b.vy *= rng.range (0.85, 1.2);
                if (rng.chance (0.5)) b.vx = -b.vx;
                nudged = true;
            }
            else if (c == cmdFishAction) fishAction();
            else if (c >= cmdIngredient0 && c <= cmdIngredient4)
            {
                auto& d = doses[(size_t) (c - cmdIngredient0)];
                d = std::min (1.5, d + 0.6);
                pops += 3;
            }
            else if (c == cmdRoll) manualRoll = true;
        }

        //======================================================================
        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;

            // the chain: each game appears once (a repeat later in the chain is skipped)
            bool used[numGames] = {};
            for (int s = 0; s < 4; ++s)
            {
                int gm = (int) std::lround (v[pSlot1 + s]);
                if (gm < 0 || gm >= numGames) gm = gameOff;
                if (gm != gameOff && used[gm]) gm = gameOff;
                used[gm] = true;
                chain[(size_t) s] = gm;
                slotGame[(size_t) s] = (int) std::lround (v[pSlot1 + s]);
            }

            rcMode    = (int) std::lround (v[pRcMode]);
            rcSync    = v[pRcSync] > 0.5f;
            rcRate    = v[pRcRate];
            rcDiv     = (int) std::lround (v[pRcDiv]);
            rcPattern = (int) std::lround (v[pRcPattern]);
            rcEcho    = v[pRcEcho] * 0.001;
            rcGrain   = v[pRcGrain] * 0.001;
            rcFb      = v[pRcFeedback] / 100.0;
            rcBounce  = v[pRcBounce] / 100.0;
            rcGravity = v[pRcGravity] / 100.0;
            rcBumper  = v[pRcBumper] / 100.0;
            rcTone    = v[pRcTone] / 100.0;
            mixGains (v[pRcMix] / 100.0, rcDry, rcWet);

            fsAuto  = v[pFsAuto] > 0.5f;
            fsType  = (int) std::lround (v[pFsType]);
            fsCast  = v[pFsCast] / 100.0;
            fsReel  = v[pFsReel] / 100.0;
            fsBite  = v[pFsBite];
            fsFight = v[pFsFight] / 100.0;
            fsRes   = v[pFsRes] / 100.0;
            fsBob   = v[pFsBob] / 100.0;
            crossfade (v[pFsMix] / 100.0, fsDry, fsWet);

            cdHeat = v[pCdHeat] / 100.0;
            for (int i = 0; i < 5; ++i) cdIng[(size_t) i] = v[pCdEmber + i] / 100.0;
            cdStir = v[pCdStir] / 100.0;
            cdBoil = v[pCdBoil] / 100.0;
            cdDissolve = v[pCdDissolve];
            crossfade (v[pCdMix] / 100.0, cdDry, cdWet);
            cdPre = sk::dbToLin (cdHeat * 30.0);
            {
                const double t = v[pCdTone] / 100.0;
                for (int c = 0; c < 2; ++c)
                {
                    cdLow[(size_t) c].lowShelf (sr, 300.0, -t * 5.0);
                    cdHigh[(size_t) c].highShelf (sr, 3000.0, t * 6.0);
                }
            }

            dcDice   = std::max (1, std::min (3, (int) std::lround (v[pDcDice])));
            {
                const double ev[5] = { 0.5, 1.0, 2.0, 4.0, 8.0 };
                every = ev[std::max (0, std::min (4, (int) std::lround (v[pDcEvery])))];
            }
            dcLuck   = v[pDcLuck] / 100.0;
            dcHold   = v[pDcHold] / 100.0;
            dcSmooth = std::max (8.0, v[pDcSmooth] * 0.001 * sr);
            crossfade (v[pDcMix] / 100.0, dcDry, dcWet);

            width   = v[pWidth] / 100.0;
            mainMix = v[pMix] / 100.0;
            outGain = sk::dbToLin (v[pOutput]);
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));

            // stereo out: the chain sits front left / right in surround and binaural
            spatial.place (panL, -0.52, 0.0, 1.0, 0.0);
            spatial.place (panR, 0.52, 0.0, 0.0, 1.0);
            dirty = false;
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            // the shared clock: host beats while playing, free-running otherwise
            const double beatInc = bpm / 60.0 / sr;
            beat += beatInc;
            timeS += 1.0 / sr;

            const double mono = 0.5 * (inL + inR);
            const double fe = fastEnv.process (mono), se = slowEnv.process (mono);
            if (holdoff > 0) --holdoff;
            bool onset = false;
            if (holdoff <= 0 && fe > 0.015 && fe > se * 2.0) { onset = true; holdoff = (int) (0.09 * sr); }

            if (++ctl >= kCtl) { ctl = 0; control (onset); }
            else if (onset) pendingOnset = true;

            double l = inL, r = inR;
            for (int s = 0; s < 4; ++s)
            {
                const double pl = std::abs (l) + std::abs (r);
                switch (chain[(size_t) s])
                {
                    case gameRicochet: ricochet (l, r); break;
                    case gameFishing:  fishing (l, r);  break;
                    case gameCauldron: cauldron (l, r); break;
                    case gameDice:     dice (l, r);     break;
                    default: break;
                }
                const double a = std::abs (l) + std::abs (r);
                slotLvl[(size_t) s] = 0.9995 * slotLvl[(size_t) s] + 0.0005 * (chain[(size_t) s] == gameOff ? pl : a);
            }

            // width (mid / side), dry/wet, output
            const double m = 0.5 * (l + r), sd = 0.5 * (l - r) * width;
            l = m + sd; r = m - sd;
            l = inL + (l - inL) * mainMix;
            r = inR + (r - inR) * mainMix;
            l *= outGain; r *= outGain;

            spatial.begin (bus);
            if (spatial.binaural())
            {
                objL.process (l, 0.6, bus.earL, bus.earR);
                objR.process (r, 0.6, bus.earL, bus.earR);
            }
            else
            {
                bus.add (l, panL);
                bus.add (r, panR);
            }
            spatial.render (bus, out);
            limiter.process (out, spatial.outputs());
        }

        void fillView (View& vw) const
        {
            for (int s = 0; s < 4; ++s) { vw.slots[(size_t) s] = slotGame[(size_t) s]; vw.slotLevel[(size_t) s] = (float) std::min (1.0, slotLvl[(size_t) s] * 6.0); }
            for (int i = 0; i < NB; ++i)
            {
                const auto& b = balls[(size_t) i];
                vw.ball[(size_t) (i * 2)] = (float) b.x;
                vw.ball[(size_t) (i * 2 + 1)] = (float) b.y;
                vw.ballE[(size_t) i] = b.alive ? (float) b.energy : 0.0f;
            }
            for (int i = 0; i < NHIT; ++i)
            {
                const auto& h = hitList[(size_t) i];
                vw.hits[(size_t) (i * 3)] = (float) h.x;
                vw.hits[(size_t) (i * 3 + 1)] = (float) h.y;
                vw.hits[(size_t) (i * 3 + 2)] = h.t < 0 ? 99.0f : (float) (timeS - h.t);
            }
            for (int w = 0; w < 4; ++w) vw.wallFlash[(size_t) w] = (float) wallFlash[(size_t) w];
            vw.bumperR = (float) bumperRadius();
            vw.bumperFlash = (float) bumperFlash;
            vw.rcMode = rcMode; vw.pattern = rcPattern;

            vw.fsState = fsState; vw.caught = caught; vw.lost = lost;
            vw.depth = (float) depth; vw.castDepth = (float) fsCast; vw.tension = (float) tension;
            vw.cutoff = (float) std::exp (cutoffLog); vw.stateTime = (float) fsTimer; vw.fishDepth = (float) fishDepthShown;
            vw.bite = (float) biteShake; vw.fsAuto = fsAuto;

            for (int i = 0; i < 5; ++i) { vw.weights[(size_t) i] = (float) wNow[(size_t) i]; vw.doses[(size_t) i] = (float) doses[(size_t) i]; }
            vw.boil = (float) boilLevel; vw.heat = (float) cdHeat; vw.stirPhase = (float) stirPhase; vw.pops = popCount;
            vw.drive = (float) std::min (1.0, cdDriveShown);

            vw.dice = diceFaces; vw.numDice = dcDice; vw.rollCount = rollCount; vw.effect = dcEffect;
            vw.active = dcActive; vw.lucky = lastLucky;
            vw.sliceBeats = (float) sliceBeats; vw.holdBeats = (float) holdBeats;
            vw.progress = dcActive ? (float) sk::clampd ((double) dcPos / std::max (1.0, holdLen), 0.0, 1.0) : 0.0f;
            vw.beat = (float) beat; vw.every = (float) every; vw.bpm = (float) bpm;
        }

    private:
        static constexpr int kCtl = 16;

        enum FishState { fsReeled = 0, fsCasting, fsWaiting, fsBiting, fsFighting, fsLanded, fsSnapped };

        struct Ball { double x = 0.3, y = 0.2, vx = 0.5, vy = 0.3, energy = 1.0; double born = 0; bool alive = false; int hitsLeft = 0; };
        struct Voice
        {
            bool on = false;
            double delay = 0, gain = 0, gl = 1, gr = 1;
            int pos = 0, len = 1, att = 1;
            sk::Lp1 lpL, lpR, hpL, hpR;
        };
        struct Hit { double x = 0, y = 0, t = -1; };

        struct Svf
        {
            double ic1 = 0, ic2 = 0, a1 = 0, a2 = 0, a3 = 0, k = 1;
            void set (double sampleRate, double f, double q)
            {
                const double g = std::tan (sk::pi * sk::clampd (f, 15.0, sampleRate * 0.45) / sampleRate);
                k = 1.0 / std::max (0.3, q);
                a1 = 1.0 / (1.0 + g * (g + k)); a2 = g * a1; a3 = g * a2;
            }
            inline void process (double v0, double& lp, double& bp, double& hp)
            {
                const double v3 = v0 - ic2;
                const double v1 = a1 * ic1 + a2 * v3;
                const double v2 = ic2 + a2 * ic1 + a3 * v3;
                ic1 = 2.0 * v1 - ic1; ic2 = 2.0 * v2 - ic2;
                lp = v2; bp = v1; hp = v0 - k * v1 - v2;
            }
        };

        // echoes: the dry stays at full level up to 50 %, the wet comes up to full by 50 %
        static void mixGains (double m, double& dry, double& wet)
        {
            dry = std::min (1.0, 2.0 * (1.0 - m));
            wet = std::min (1.0, 2.0 * m);
        }
        // in-line effects: a plain crossfade
        static void crossfade (double m, double& dry, double& wet) { dry = 1.0 - m; wet = m; }

        //======================================================================
        // Control rate: game physics and state machines.
        void control (bool onset)
        {
            onset = onset || pendingOnset;
            pendingOnset = false;
            const double dt = kCtl / sr;
            if (usesGame (gameRicochet)) ricochetControl (dt, onset);
            if (usesGame (gameFishing))  fishingControl (dt);
            if (usesGame (gameCauldron)) cauldronControl (dt);
            if (usesGame (gameDice))     diceControl();
            const double fade = std::exp (-dt / 0.12);
            for (auto& w : wallFlash) w *= fade;
            bumperFlash *= fade;
        }

        bool usesGame (int gm) const { for (int g : chain) if (g == gm) return true; return false; }

        //======================================================================
        // Ricochet
        double divisionBeats() const
        {
            const double d[6] = { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
            return d[std::max (0, std::min (5, rcDiv))];
        }
        void patternMN (int& m, int& n) const
        {
            const int pm[7][2] = { { 1, 1 }, { 1, 2 }, { 2, 1 }, { 2, 3 }, { 3, 2 }, { 1, 3 }, { 3, 4 } };
            const int p = std::max (0, std::min (6, rcPattern));
            m = pm[p][0]; n = pm[p][1];
        }
        double bumperRadius() const { return rcBumper > 0.005 ? 0.05 + 0.22 * rcBumper : 0.0; }

        // position on a 0..1 bounce from a running coordinate (triangle wave)
        static double tri (double t) { const double f = t - std::floor (t); return ((long long) std::floor (t)) % 2 == 0 ? f : 1.0 - f; }

        void dropBall (double x)
        {
            int k = -1;
            double oldest = 1e30;
            for (int i = 0; i < NB; ++i)
            {
                if (! balls[(size_t) i].alive) { k = i; break; }
                if (balls[(size_t) i].born < oldest) { oldest = balls[(size_t) i].born; k = i; }
            }
            auto& b = balls[(size_t) k];
            b.alive = true; b.x = x; b.y = 0.0; b.vx = rng.range (-0.18, 0.18); b.vy = 0.0; b.energy = 1.0;
            b.born = timeS; b.hitsLeft = 40;
        }

        void ricochetControl (double dt, bool onset)
        {
            int m, n;
            patternMN (m, n);
            const double bumpR = bumperRadius();

            if (rcMode == 0)
            {
                // Pinball: one endless ball
                auto& b = balls[0];
                for (int i = 1; i < NB; ++i) balls[(size_t) i].alive = false;
                const double periodS = rcSync ? divisionBeats() * 60.0 / bpm : 1.0 / std::max (0.05, rcRate);
                const bool analytic = rcGravity < 0.005 && bumpR <= 0.0 && ! nudged;
                if (analytic)
                {
                    // locked to the clock: x walls every m pulses, y walls every n pulses
                    const double pulses = rcSync ? beat / divisionBeats() : timeS / periodS;
                    const double tx = pulses / m + 0.5, ty = pulses / n + 0.5;
                    const long long ix = (long long) std::floor (tx), iy = (long long) std::floor (ty);
                    if (b.alive && ix != lastIx) hit (ix % 2 == 0 ? 0 : 1, tri (tx), tri (ty), 1.0, rcEcho);
                    if (b.alive && iy != lastIy) hit (iy % 2 == 0 ? 2 : 3, tri (tx), tri (ty), 1.0, rcEcho);
                    lastIx = ix; lastIy = iy;
                    const double px = b.x, py = b.y;
                    b.x = tri (tx); b.y = tri (ty);
                    b.vx = (b.x - px) / dt; b.vy = (b.y - py) / dt;
                    b.alive = true; b.energy = 1.0;
                    return;
                }
                if (! b.alive) { b.alive = true; b.x = 0.3; b.y = 0.4; }
                const double sx = 1.0 / (m * periodS), sy = 1.0 / (n * periodS);
                if (std::abs (b.vx) < 1e-6) b.vx = sx;
                if (std::abs (b.vy) < 1e-6) b.vy = sy;
                // keep its speed near the pattern's speed (gravity bends, bumpers deflect)
                const double target = std::hypot (sx, sy), cur = std::hypot (b.vx, b.vy);
                if (cur > 1e-9) { const double k = 1.0 + (target / cur - 1.0) * 0.02; b.vx *= k; b.vy *= k; }
                b.vy += rcGravity * 6.0 * target * dt;
                moveBall (b, dt, bumpR, 1.0, false);
                b.energy = 1.0;
                return;
            }

            // Drop: input hits drop balls that replay that moment on every bounce
            nudged = false;
            if (onset) dropBall (rng.range (0.2, 0.8));
            const double fall = std::max (0.03, rcEcho);
            const double G = 2.0 / (fall * fall);   // the first bounce lands one Echo Time after the drop
            for (auto& b : balls)
            {
                if (! b.alive) continue;
                b.vy += G * dt;
                moveBall (b, dt, bumpR, rcBounce, true);
                if (b.energy < 0.03 || timeS - b.born > 3.9 || b.hitsLeft <= 0) b.alive = false;
            }
        }

        void moveBall (Ball& b, double dt, double bumpR, double restitution, bool carriesMoment)
        {
            b.x += b.vx * dt; b.y += b.vy * dt;
            auto delayFor = [&] { return carriesMoment ? timeS - b.born : rcEcho; };
            if (b.x < 0.0) { b.x = -b.x; b.vx = std::abs (b.vx); hit (0, b.x, b.y, b.energy * (carriesMoment ? 0.6 : 1.0), delayFor()); }
            if (b.x > 1.0) { b.x = 2.0 - b.x; b.vx = -std::abs (b.vx); hit (1, b.x, b.y, b.energy * (carriesMoment ? 0.6 : 1.0), delayFor()); }
            if (b.y < 0.0) { b.y = -b.y; b.vy = std::abs (b.vy); hit (2, b.x, b.y, b.energy, delayFor()); }
            if (b.y > 1.0)
            {
                b.y = 2.0 - b.y;
                const double e = b.energy;
                b.vy = -std::abs (b.vy) * restitution;
                if (carriesMoment) { b.energy *= restitution; --b.hitsLeft; }
                hit (3, b.x, b.y, e, delayFor());
                if (carriesMoment && std::abs (b.vy) < 0.05) b.alive = false;
            }
            if (bumpR > 0.0)
            {
                const double dx = b.x - 0.5, dy = b.y - 0.5, d = std::hypot (dx, dy);
                if (d < bumpR && d > 1e-6)
                {
                    const double nx = dx / d, ny = dy / d, dot = b.vx * nx + b.vy * ny;
                    if (dot < 0.0) { b.vx -= 2.0 * dot * nx; b.vy -= 2.0 * dot * ny; }
                    b.x = 0.5 + nx * bumpR; b.y = 0.5 + ny * bumpR;
                    hit (4, b.x, b.y, b.energy * 0.85, delayFor());
                }
            }
        }

        // A wall was hit: fire a grain of the delayed signal from there.
        void hit (int wall, double x, double y, double gain, double delayS)
        {
            if (wall < 4) wallFlash[(size_t) wall] = 1.0; else bumperFlash = 1.0;
            hitList[(size_t) hitPos] = { x, y, timeS };
            hitPos = (hitPos + 1) % NHIT;

            int k = 0;
            int oldestPos = -1;
            for (int i = 0; i < NV; ++i)
            {
                if (! voices[(size_t) i].on) { k = i; oldestPos = -1; break; }
                if (voices[(size_t) i].pos > oldestPos) { oldestPos = voices[(size_t) i].pos; k = i; }
            }
            auto& v = voices[(size_t) k];
            v.on = true;
            v.pos = 0;
            v.len = std::max (64, (int) (rcGrain * sr));
            v.att = std::max (16, std::min (v.len / 4, (int) (0.004 * sr)));
            v.delay = sk::clampd (delayS * sr, 1.0, rcL.size - 4.0);
            v.gain = gain;
            const double pan = (x - 0.5) * 1.8;
            sk::panGains (pan, v.gl, v.gr);
            // the wall colours the grain: floor darker, ceiling brighter
            const double tone = std::pow (2.0, rcTone * 2.0);
            double lpHz = 9000.0, hpHz = 90.0;
            if (wall == 3) { lpHz = 2600.0; hpHz = 60.0; }
            else if (wall == 2) { lpHz = 15000.0; hpHz = 450.0; }
            else if (wall == 4) { lpHz = 5200.0; hpHz = 260.0; }
            v.lpL.c = v.lpR.c = sk::lpCoef (lpHz * tone, sr);
            v.hpL.c = v.hpR.c = sk::lpCoef (hpHz * tone, sr);
            v.lpL.s = v.lpR.s = v.hpL.s = v.hpR.s = 0.0;
            (void) y;
        }

        inline void ricochet (double& l, double& r)
        {
            // the delay line hears the input plus the echoes fed back
            rcL.push (l + std::tanh (fbL * rcFb));
            rcR.push (r + std::tanh (fbR * rcFb));
            double wl = 0.0, wr = 0.0;
            for (auto& v : voices)
            {
                if (! v.on) continue;
                const double u = (double) v.pos;
                const double a = std::min (1.0, u / v.att);
                const double rel = std::max (1.0, (v.len - v.att) * 1.0);
                const double rr = std::max (0.0, 1.0 - (u - v.att) / rel);
                const double env = a * (u < v.att ? 1.0 : rr * rr) * v.gain;
                double sl = rcL.read (v.delay), sr2 = rcR.read (v.delay);
                sl = v.lpL.process (sl); sl -= v.hpL.process (sl);
                sr2 = v.lpR.process (sr2); sr2 -= v.hpR.process (sr2);
                const double mono = 0.5 * (sl + sr2);
                wl += (0.5 * sl + 0.5 * mono) * env * v.gl;
                wr += (0.5 * sr2 + 0.5 * mono) * env * v.gr;
                if (++v.pos >= v.len) v.on = false;
            }
            fbL = wl; fbR = wr;
            l = l * rcDry + wl * rcWet * 0.9;
            r = r * rcDry + wr * rcWet * 0.9;
        }

        //======================================================================
        // Fishing
        void fishAction()
        {
            if (fsState == fsReeled) { fsState = fsCasting; fsTimer = 0; }
            else if (fsState == fsBiting) hook();
            else if (fsState == fsWaiting && ! fsAuto) { fsState = fsReeled; fsTimer = 0; }   // reel in early
        }

        void hook()
        {
            fsState = fsFighting; fsTimer = 0;
            fishStrength = (0.3 + 0.7 * fsFight) * rng.range (0.6, 1.4);
            snapTimer = 0;
        }

        void fishingControl (double dt)
        {
            fsTimer += dt;
            const double castTarget = fsCast;
            double want = depth;
            biteShake *= 0.9;
            switch (fsState)
            {
                case fsReeled:
                    want = 0.0;
                    tension *= 0.9;
                    if (fsAuto && fsTimer > 0.9) { fsState = fsCasting; fsTimer = 0; }
                    break;
                case fsCasting:
                {
                    const double u = std::min (1.0, fsTimer / 0.5);
                    want = castTarget * (1.0 - (1.0 - u) * (1.0 - u));
                    depth = want;
                    if (u >= 1.0) { fsState = fsWaiting; fsTimer = 0; waitPhase = 0; }
                    break;
                }
                case fsWaiting:
                {
                    waitPhase += dt * 0.35;
                    const double c = chop.process (rng, kCtl) - 0.5;
                    want = castTarget + fsBob * (0.06 * sk::sin01 (waitPhase) + 0.05 * c);
                    depth = want;
                    tension *= 0.95;
                    if (rng.chance (fsBite / 60.0 * dt)) { fsState = fsBiting; fsTimer = 0; strikeAt = rng.range (0.15, 0.5); }
                    break;
                }
                case fsBiting:
                {
                    // nibbles: the bobber is jerked under
                    biteShake = 1.0;
                    want = castTarget + 0.1 * (0.5 + 0.5 * fsFight) * std::abs (sk::sin01 (fsTimer * 7.0)) + 0.03 * fsBob;
                    depth = want;
                    if (fsAuto && fsTimer > strikeAt) hook();
                    else if (fsTimer > (fsAuto ? 0.7 : 1.0)) { fsState = fsWaiting; fsTimer = 0; }   // missed it
                    break;
                }
                case fsFighting:
                {
                    const double d1 = fishDrift.process (rng, kCtl), d2 = fishDrift2.process (rng, kCtl);
                    double pull = fishStrength * (0.35 + 0.65 * d1);
                    if (rng.chance (dt * (3.0 + 5.0 * fsFight))) jerk = rng.range (0.4, 1.0) * fishStrength;
                    jerk *= 0.85;
                    pull += jerk;
                    const double reel = 0.1 + 0.9 * fsReel;
                    depth += (pull * 0.18 * (0.7 + 0.6 * d2) - reel * 0.5) * dt;
                    depth = sk::clampd (depth, 0.0, 1.15);
                    const double tgtT = sk::clampd (pull * (0.45 + 0.75 * fsReel) + 0.08, 0.0, 1.2);
                    tension += (tgtT - tension) * 0.25;
                    if (tension > 0.93) snapTimer += dt; else snapTimer = std::max (0.0, snapTimer - dt * 0.5);
                    want = depth;
                    if (snapTimer > 0.35) { fsState = fsSnapped; fsTimer = 0; ++lost; }
                    else if (depth <= 0.015) { fsState = fsLanded; fsTimer = 0; ++caught; }
                    break;
                }
                case fsLanded:
                    want = 0.0;
                    tension *= 0.92;
                    if (fsTimer > 1.3) { fsState = fsReeled; fsTimer = 0; }
                    break;
                case fsSnapped:
                    want = 0.0;
                    tension *= 0.7;
                    if (fsTimer > 1.0) { fsState = fsReeled; fsTimer = 0; }
                    break;
                default: break;
            }
            if (fsState == fsReeled || fsState == fsLanded || fsState == fsSnapped)
                depth += (want - depth) * (fsState == fsSnapped ? 0.2 : 0.06);
            fishDepthShown = fsState == fsFighting ? depth + 0.06 : (fsState == fsBiting ? depth + 0.05 : fishDepthShown + (castTarget + 0.2 - fishDepthShown) * 0.01);

            // the cutoff follows the hook
            const double u = sk::clampd (depth, 0.0, 1.15) / 1.15;
            double f;
            if (fsType == 2) f = 30.0 * std::pow (6000.0 / 30.0, u);
            else if (fsType == 1) f = 9000.0 * std::pow (180.0 / 9000.0, u);
            else f = 18000.0 * std::pow (140.0 / 18000.0, u);
            cutoffLog += (std::log (f) - cutoffLog) * 0.35;
            const double landedRing = fsState == fsLanded ? std::max (0.0, 1.0 - fsTimer / 0.6) : 0.0;
            const double q = 0.65 + fsRes * fsRes * 9.0 + tension * 7.0 * (0.4 + 0.6 * fsRes) + landedRing * 6.0;
            svfL.set (sr, std::exp (cutoffLog), q);
            svfR.set (sr, std::exp (cutoffLog), q);
        }

        inline void fishing (double& l, double& r)
        {
            double lp, bp, hp, yl, yr;
            svfL.process (std::tanh (l * 0.9) / 0.9, lp, bp, hp);
            yl = fsType == 0 ? lp : (fsType == 1 ? bp * svfL.k : hp);
            svfR.process (std::tanh (r * 0.9) / 0.9, lp, bp, hp);
            yr = fsType == 0 ? lp : (fsType == 1 ? bp * svfR.k : hp);
            l = l * fsDry + yl * fsWet;
            r = r * fsDry + yr * fsWet;
        }

        //======================================================================
        // Cauldron
        void cauldronControl (double dt)
        {
            stirPhase += dt * (0.05 + 0.6 * cdStir);
            if (stirPhase >= 1.0) stirPhase -= 1.0;
            const double dk = std::exp (-dt / std::max (0.05, cdDissolve));
            double sum = 0.0;
            for (int i = 0; i < 5; ++i)
            {
                doses[(size_t) i] *= dk;
                const double rot = 1.0 + cdStir * 0.95 * std::cos (sk::twoPi * (stirPhase - i / 5.0));
                const double w = std::max (0.0, (cdIng[(size_t) i] + doses[(size_t) i]) * rot);
                wNow[(size_t) i] = w;
                sum += w;
            }
            wSum = sum;
            const double lvl = cdInEnv.v;
            boilLevel += ((cdHeat * cdBoil * std::min (1.0, lvl * 8.0)) - boilLevel) * 0.05;
            // bubbles: pops get more frequent as it boils
            if (rng.chance (dt * (0.5 + 40.0 * boilLevel) * (cdBoil > 0.01 ? 1.0 : 0.0)))
            {
                auto& p = pop[(size_t) (popNext++ % pop.size())];
                const double hz = rng.range (180.0, 900.0) * (1.0 + cdHeat);
                p.set (sr, hz, rng.range (0.02, 0.07), 1.0);
                // an impulse sized so the pop peaks at about 'amp'
                const double amp = rng.range (0.3, 1.0) * boilLevel * 0.25;
                popKick[(size_t) ((popNext - 1) % pop.size())] = amp * std::sin (sk::twoPi * hz / sr) / std::max (1.0e-6, p.g);
                ++popCount;
            }
            if (pops > 0) { --pops; ++popCount; }
            combDelay = (4.0 + 5.0 * sk::sin01 (stirPhase * 3.0) * 0.5 + 2.5) * 0.001 * sr;
            wowPhase += dt * (0.6 + 0.25 * cdStir);
            if (wowPhase >= 1.0) wowPhase -= 1.0;
        }

        static inline double shapeEmber (double x) { return std::tanh (x + 0.3) - 0.29131261; }
        static inline double shapeBone (double x)  { return sk::clampd (x * 3.0, -1.0, 1.0) * 0.85 + 0.15 * std::tanh (x * 6.0); }
        static inline double shapeFrost (double x) { return sk::sin01 (x * 0.32) ; }
        static inline double shapeVenom (double x) { return std::tanh (0.75 * std::abs (x) * 1.6 + 0.45 * x) - 0.12; }
        static inline double shapeMoss (double x)  { return x / (1.0 + std::abs (x)); }

        inline void cauldron (double& l, double& r)
        {
            const double inMono = 0.5 * (l + r);
            const double inRms = cdInEnv.process (inMono);
            double y[2] = { l, r };
            if (wSum < 1e-4 && cdBoil < 0.001)
            {
                cdOutEnv.process (inMono);
                return;
            }
            const double inv = wSum > 1e-4 ? 1.0 / wSum : 0.0;
            const double mossW = wSum > 1e-4 ? wNow[4] * inv : 0.0;
            const double fb = cdBoil * cdHeat * 0.75;
            for (int c = 0; c < 2; ++c)
            {
                double x = y[c] * cdPre;
                x += boilComb[(size_t) c].read (combDelay) * fb;
                double s = 0.0;
                if (wSum > 1e-4)
                {
                    s = (wNow[0] * shapeEmber (x) + wNow[1] * shapeBone (x) + wNow[2] * shapeFrost (x)
                       + wNow[3] * shapeVenom (x) + wNow[4] * shapeMoss (x)) * inv;
                }
                else s = std::tanh (x);
                boilComb[(size_t) c].push (std::tanh (s));
                // DC block
                const double d = s - dcX[(size_t) c] + 0.995 * dcY[(size_t) c];
                dcX[(size_t) c] = s; dcY[(size_t) c] = d;
                s = d;
                // Moss: tape wow and a softened top
                if (mossW > 0.01)
                {
                    wow[(size_t) c].push (s);
                    const double dl = (1.0 + mossW * 1.5 * (1.0 + sk::sin01 (wowPhase + c * 0.07))) * 0.001 * sr;
                    s = wow[(size_t) c].read (dl);
                    tapeLp[(size_t) c].c = sk::lpCoef (14000.0 - 8000.0 * mossW, sr);
                    s = tapeLp[(size_t) c].process (s);
                }
                s = cdHigh[(size_t) c].process (cdLow[(size_t) c].process (s));
                y[c] = s;
            }
            // bubbles popping
            double pp = 0.0;
            for (size_t i = 0; i < pop.size(); ++i)
            {
                pp += pop[i].process (popKick[i]);
                popKick[i] = 0.0;
            }
            y[0] += pp; y[1] += pp;

            // keep the level near the input's
            const double outRms = cdOutEnv.process (0.5 * (y[0] + y[1]));
            const double want = sk::clampd (inRms / std::max (1e-5, outRms), 0.2, 1.5);
            cdMakeup += (want - cdMakeup) * 0.0005;
            cdDriveShown = 0.999 * cdDriveShown + 0.001 * std::min (1.0, std::abs (inMono) * cdPre * 2.0);
            l = l * cdDry + y[0] * cdMakeup * cdWet;
            r = r * cdDry + y[1] * cdMakeup * cdWet;
        }

        //======================================================================
        // Dice Tower
        void diceControl()
        {
            const long long idx = (long long) std::floor (beat / every + 1e-9);
            bool roll = false;
            if (idx != lastRollIdx)
            {
                if (lastRollIdx >= 0 || idx >= 0) roll = idx > lastRollIdx;
                lastRollIdx = idx;
            }
            if (manualRoll) { roll = true; manualRoll = false; }
            if (! roll) return;

            ++rollCount;
            for (int d = 0; d < 3; ++d) diceFaces[(size_t) d] = 1 + rng.below (6);
            lastLucky = rng.chance (dcLuck);
            if (! lastLucky) return;

            const double sliceTable[6] = { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
            sliceBeats = sliceTable[diceFaces[0] - 1];
            dcEffect = 0;
            if (dcDice >= 2)
            {
                const int fx[6] = { 0, 0, 1, 2, 3, 4 };   // repeat, repeat, reverse, down, up, fade
                dcEffect = fx[diceFaces[1] - 1];
            }
            if (dcDice >= 3)
            {
                const double hb[6] = { 0.5, 1.0, 1.0, 2.0, 2.0, 4.0 };
                holdBeats = std::min (hb[diceFaces[2] - 1], every * 2.0);
            }
            else holdBeats = std::max (sliceBeats, every * (0.25 + 0.75 * dcHold));

            const double spb = 60.0 / bpm * sr;
            sliceLen = std::max (64.0, std::min (sliceBeats * spb, dcRingL.size * 0.4));
            holdLen = std::max (sliceLen, holdBeats * spb);
            dcStart = writeCount;
            dcPos = 0;
            dcActive = true;
        }

        inline void dice (double& l, double& r)
        {
            dcRingL.push (l); dcRingR.push (r);
            ++writeCount;
            double target = 0.0, wl = l, wr = r;
            if (dcActive)
            {
                const double k = std::fmod ((double) dcPos, sliceLen);
                const int rep = (int) (dcPos / sliceLen);
                double off;   // position inside the captured slice (0 = its start)
                switch (dcEffect)
                {
                    case 1: off = sliceLen - 1.0 - k; break;                        // reverse
                    case 2: off = k * 0.5; break;                                   // half speed
                    case 3: off = std::fmod (k * 2.0, sliceLen); break;             // double speed
                    default: off = k; break;                                        // repeat / fade
                }
                // the slice is the audio just before the roll
                const double ago = (double) (writeCount - dcStart) + sliceLen - off - 1.0;
                const double rd = sk::clampd (ago, 0.0, dcRingL.size - 2.0);
                double gl = dcRingL.read (rd), gr = dcRingR.read (rd);
                // short fades at each repetition's edges
                double edge = std::min (1.0, std::min (k, sliceLen - 1.0 - k) / dcSmooth);
                if (dcEffect == 3) edge = std::min (edge, std::min (std::fmod (k * 2.0, sliceLen), sliceLen - std::fmod (k * 2.0, sliceLen)) / dcSmooth);
                double g = std::max (0.0, edge);
                if (dcEffect == 4) g *= std::pow (0.72, rep);
                wl = gl * g; wr = gr * g;
                target = 1.0;
                if (++dcPos >= (long long) holdLen) dcActive = false;
            }
            dcXf += (target - dcXf) * (1.0 / dcSmooth);
            const double ol = l + (wl - l) * dcXf, orr = r + (wr - r) * dcXf;
            l = l * dcDry + ol * dcWet;
            r = r * dcDry + orr * dcWet;
        }

        //======================================================================
        double sr = 48000.0, bpm = 120.0, beat = 0.0, timeS = 0.0, every = 1.0;
        bool hostPlaying = false;
        sk::Rng rng;
        sk::Env fastEnv, slowEnv;
        int holdoff = 0, ctl = 0;
        bool pendingOnset = false, dirty = true, manualRoll = false, nudged = false;
        std::array<int, 4> chain { gameDice, gameCauldron, gameFishing, gameRicochet }, slotGame { gameDice, gameCauldron, gameFishing, gameRicochet };
        std::array<double, 4> slotLvl {};
        std::array<float, kNumParams> last {};
        double width = 1.0, mainMix = 1.0, outGain = 1.0;
        sk::Spatial spatial;
        sk::Bus bus;
        sk::Pan panL, panR;
        sk::BinObj objL, objR;
        sk::Limiter limiter;

        // Ricochet
        sk::Ring rcL, rcR;
        std::array<Ball, NB> balls {};
        std::array<Voice, NV> voices {};
        std::array<Hit, NHIT> hitList {};
        std::array<double, 4> wallFlash {};
        double bumperFlash = 0.0;
        int hitPos = 0, rcMode = 0, rcDiv = 1, rcPattern = 3;
        long long lastIx = 0, lastIy = 0;
        bool rcSync = true;
        double rcRate = 4, rcEcho = 0.375, rcGrain = 0.18, rcFb = 0.35, rcBounce = 0.78, rcGravity = 0, rcBumper = 0, rcTone = 0;
        double rcDry = 1, rcWet = 1, fbL = 0, fbR = 0;

        // Fishing
        Svf svfL, svfR;
        sk::Drift fishDrift, fishDrift2, chop;
        int fsState = fsReeled, fsType = 0, caught = 0, lost = 0;
        bool fsAuto = true;
        double fsTimer = 0, depth = 0, tension = 0, snapTimer = 0, fishStrength = 0.5, jerk = 0, strikeAt = 0.3, waitPhase = 0;
        double fsCast = 0.7, fsReel = 0.45, fsBite = 10, fsFight = 0.55, fsRes = 0.35, fsBob = 0.4, fsDry = 0, fsWet = 1;
        double cutoffLog = 9.8, fishDepthShown = 0.8, biteShake = 0;

        // Cauldron
        std::array<double, 5> cdIng { 0.6, 0, 0, 0, 0.25 }, doses {}, wNow {};
        std::array<sk::Ring, 2> boilComb, wow;
        std::array<sk::Lp1, 2> tapeLp;
        std::array<sk::Biquad, 2> cdLow, cdHigh;
        std::array<sk::Resonator, 6> pop;
        std::array<double, 6> popKick {};
        std::array<double, 2> dcX {}, dcY {};
        sk::Env cdInEnv, cdOutEnv;
        double cdHeat = 0.4, cdStir = 0.15, cdBoil = 0.2, cdDissolve = 2, cdPre = 1, cdDry = 0, cdWet = 1, cdMakeup = 1;
        double wSum = 0.85, stirPhase = 0, boilLevel = 0, combDelay = 300, wowPhase = 0, cdDriveShown = 0;
        int pops = 0, popCount = 0, popNext = 0;

        // Dice Tower
        sk::Ring dcRingL, dcRingR;
        std::array<int, 3> diceFaces { 1, 1, 1 };
        int dcDice = 3, dcEffect = 0, rollCount = 0;
        bool dcActive = false, lastLucky = false;
        long long lastRollIdx = -1, writeCount = 0, dcStart = 0, dcPos = 0;
        double dcLuck = 0.35, dcHold = 0.5, dcSmooth = 144, dcDry = 0, dcWet = 1, dcXf = 0;
        double sliceBeats = 0.25, holdBeats = 1, sliceLen = 12000, holdLen = 48000;
    };
}
