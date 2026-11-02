#pragma once

// Gauntlet DSP: a chain of four effects, each one a small game you play in the
// editor. The games run in the editor and send what happens here as events
// (SkProcessorBase::postEvent); nothing plays by itself. When nobody plays, a
// game rests and lets the sound through.
//
//   Ricochet    - bat a wisp around with a paddle and break the runes. Every
//                 bounce fires a grain of delayed audio from where it hit, on
//                 the tempo grid (top brighter, paddle warmer, a rune an octave
//                 up). Miss the wisp and the echoes stop until you serve again.
//   Fishing     - a resonant filter. The cast's depth is the cutoff; in the
//                 fight the creature's height is (it darts on the tempo grid,
//                 the tugs here). Tension (how close it is to bound, or a
//                 squeal when it escapes the light) adds resonance; binding it
//                 rings the filter open.
//   Cauldron    - saturation brewed from what you drop in the pot (Ember tube,
//                 Bone fuzz, Frost fold, Venom octave, Moss tape). Stirring
//                 heats it; run it hot and it boils over. It all cools off.
//   Dice Tower  - roll three dice; on the next beat they become a stutter:
//                 slice length, effect and how long it holds. Pairs reverse,
//                 straights ratchet up, three of a kind stop the tape.
//   ???         - the Hungering Rune (secret). Every offering bites the sound
//                 on the beat (a short chop that sinks in pitch); climbing its
//                 tiers feeds it drive and a growl an octave down; falling
//                 behind lets it eat the sound (dark, sagging, further away),
//                 and when it devours, all of it collapses into a drone made of
//                 your sound before it sleeps.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "GauntletParams.h"
#include <array>
#include <algorithm>
#include <limits>

namespace gnt
{
    // What a roll of three dice does (shared by the engine and the editor).
    struct DicePlan
    {
        enum Kind { repeat = 0, reverse, halfSpeed, doubleSpeed, fading, tapeStop, ratchet };
        enum Combo { none = 0, pair, straight, triple };
        int kind = repeat, combo = none;
        double sliceBeats = 0.25, holdBeats = 1.0;

        static DicePlan from (int a, int b, int c)
        {
            DicePlan p;
            a = std::max (1, std::min (6, a)); b = std::max (1, std::min (6, b)); c = std::max (1, std::min (6, c));
            const double slices[6] = { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
            const int fx[6] = { repeat, repeat, halfSpeed, doubleSpeed, fading, reverse };
            const double holds[6] = { 0.5, 1.0, 1.0, 2.0, 2.0, 4.0 };
            p.sliceBeats = slices[a - 1];
            p.kind = fx[b - 1];
            p.holdBeats = std::max (p.sliceBeats, holds[c - 1]);

            int s[3] = { a, b, c };
            std::sort (s, s + 3);
            if (s[0] == s[2])
            {
                p.combo = triple; p.kind = tapeStop;
                p.holdBeats = s[0] == 6 ? 4.0 : 2.0;
                p.sliceBeats = p.holdBeats;
            }
            else if (s[1] == s[0] + 1 && s[2] == s[1] + 1)
            {
                p.combo = straight; p.kind = ratchet;
                p.holdBeats = 2.0; p.sliceBeats = 0.25;
            }
            else if (s[0] == s[1] || s[1] == s[2])
            {
                p.combo = pair; p.kind = reverse;
                p.holdBeats = std::max (p.holdBeats, 1.0);
            }
            return p;
        }

        static const char* kindName (int k)
        {
            static const char* n[7] = { "Repeat", "Reverse", "Half Speed", "Double Speed", "Fading Stutter", "Tape Stop", "Ratchet" };
            return n[std::max (0, std::min (6, k))];
        }
        static const char* comboName (int c)
        {
            static const char* n[4] = { "", "Pair!", "Straight!", "Three of a kind!" };
            return n[std::max (0, std::min (3, c))];
        }
    };

    class Dsp
    {
    public:
        static constexpr int NV = 64, NPEND = 96;

        struct View
        {
            std::array<int, 4> slots {};
            std::array<float, 4> slotLevel {};
            float bpm = 120, beat = 0;
            // Ricochet
            float echoSec = 0.375f;
            int echoesOn = 0;
            // Fishing
            float cutoff = 18000, tug = 0, q = 0.7f;
            int tugCount = 0;
            // Cauldron
            std::array<float, 5> pot {};
            float heat = 0, boil = 0, drive = 0;
            int pops = 0;
            // Dice Tower
            bool armed = false, active = false;
            float progress = 0, untilStart = 0;
            int kind = 0, combo = 0, rollCount = 0;
            float sliceBeats = 0.25f, holdBeats = 1;
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            rcL.init ((int) (sr * 4.6)); rcR.init ((int) (sr * 4.6));
            dcRingL.init ((int) (sr * 9.0)); dcRingR.init ((int) (sr * 9.0));
            rnL.init ((int) (sr * 4.0)); rnR.init ((int) (sr * 4.0));
            for (auto& w : rnWow) w.init ((int) (sr * 0.03) + 8);
            for (auto& sh : rnGrowl) sh.setWindow (0.08 * sr);
            for (auto& sh : rnDrone) { sh.setWindow (0.15 * sr); sh.setCents (-2400.0); }
            for (auto& sh : rnGrowl) sh.setCents (-1200.0);
            for (auto& c : boilComb) c.init ((int) (sr * 0.012) + 8);
            for (auto& w : wow) w.init ((int) (sr * 0.01) + 8);
            for (auto& p : pop) p.reset();
            limiter.prepare (sr);
            spatial.prepare (sr);
            objL.prepare (sr); objR.prepare (sr);
            objL.set (-0.52, 0.0, 2.0); objR.set (0.52, 0.0, 2.0);   // binaural: the stereo pair, at your ears
            cdInEnv.set (sr, 0.05, 0.4);
            cdOutEnv.set (sr, 0.05, 0.4);
            reset();
        }

        void reset()
        {
            rcL.clear(); rcR.clear(); dcRingL.clear(); dcRingR.clear();
            for (auto& c : boilComb) c.clear();
            for (auto& w : wow) w.clear();
            limiter.reset();
            for (auto& v : voices) v.on = false;
            for (auto& p : pend) p.on = false;
            svfL = svfR = Svf {};
            cutoffLog = std::log (18000.0);
            fsTarget = fsDepthSm = fsTension = fsTensionSm = 0.0; fsState = fsIdle; fsAct = 0.0; tug = ring = 0.0;
            pot.fill (0.0); wNow.fill (0.0); heat = 0.0; cdAct = 0.0;
            dcActive = dcArmed = false;
            rnL.clear(); rnR.clear(); for (auto& w : rnWow) w.clear();
            for (auto& b : rnBites) b.on = false;
            rnAct = rnHungerSm = rnTierSm = 0.0; rnDevour = -1;
            ctl = 0; fbL = fbR = 0;
            dirty = true;
        }

        int getLatencySamples() const { return limiter.latency(); }

        void setOutput (sk::OutMode m, double lfe)
        {
            spatial.setLfe (lfe);
            if (m != spatial.mode()) { spatial.setMode (m); dirty = true; }
        }

        void regenerate (unsigned int newSeed) { rng.seed (newSeed); }
        void command (int) {}

        void setTransport (double newBpm, double ppq, bool playing)
        {
            bpm = sk::clampd (newBpm, 20.0, 400.0);
            if (playing) beat = ppq;
            hostPlaying = playing;
        }

        //======================================================================
        // What happened in the games (audio thread, at the start of a block).
        void event (int type, float a, float b, float c)
        {
            switch (type)
            {
                case evRcHit:
                {
                    const double q = quantBeats();
                    long long at = samples;
                    if (q > 0.0)
                    {
                        const double next = std::ceil (beat / q - 1e-6) * q;
                        at += (long long) std::max (0.0, (next - beat) * 60.0 / bpm * sr);
                    }
                    for (auto& p : pend)
                        if (! p.on) { p = { true, at, (double) a, (int) b, (double) c }; nextDue = std::min (nextDue, at); break; }
                    break;
                }
                case evFsLine:
                    fsTarget = sk::clampd (a, 0.0, 1.0);
                    fsTension = sk::clampd (b, 0.0, 1.0);
                    fsState = (int) c;
                    fsHeard = timeS;
                    break;
                case evFsLanded:
                    ring = 0.6 + 0.4 * sk::clampd (a, 0.0, 1.0);
                    fsHeard = timeS;
                    break;
                case evCdAdd:
                {
                    const int i = std::max (0, std::min (4, (int) a));
                    pot[(size_t) i] = std::min (1.6, pot[(size_t) i] + (double) b);
                    pops += 4;
                    break;
                }
                case evCdStir:
                    stirSpeed = sk::clampd (a, 0.0, 1.0);
                    stirHeard = timeS;
                    break;
                case evCdEmpty:
                    pot.fill (0.0); heat = 0.0;
                    break;
                case evDcRoll:
                {
                    plan = DicePlan::from ((int) a, (int) b, (int) c);
                    const double e = landsBeats();
                    const double next = std::ceil (beat / e - 1e-6) * e;
                    dcStartAt = samples + (long long) std::max (0.0, (next - beat) * 60.0 / bpm * sr);
                    dcArmed = true;
                    ++rollCount;
                    break;
                }
                case evDcCancel:
                    dcArmed = false; dcActive = false;
                    break;
                case evRnBite:
                {
                    const double q[4] = { 0.125, 0.25, 0.5, 1.0 };
                    const double len = q[std::max (0, std::min (3, rnBiteIdx))];
                    const double grid = std::min (0.25, len);
                    const double next = std::ceil (beat / grid - 1e-6) * grid;
                    for (auto& b : rnBites)
                        if (! b.on)
                        {
                            b = {};
                            b.on = true;
                            b.at = samples + (long long) std::max (0.0, (next - beat) * 60.0 / bpm * sr);
                            b.len = std::max (256, (int) (len * 60.0 / bpm * sr));
                            b.n = -1;
                            break;
                        }
                    rnHeard = timeS;
                    break;
                }
                case evRnState:
                    rnHunger = sk::clampd (a, 0.0, 1.0);
                    rnTier = sk::clampd (b / 6.0, 0.0, 1.0);
                    rnAwake = c > 0.5f;
                    rnHeard = timeS;
                    break;
                case evRnDevour:
                    rnDevour = 0;
                    rnHeard = timeS;
                    break;
                default: break;
            }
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
                slotGame[(size_t) s] = gm;
                if (gm != gameOff && used[gm]) gm = gameOff;
                used[gm] = true;
                chain[(size_t) s] = gm;
            }

            rcSync  = v[pRcSync] > 0.5f;
            rcDiv   = (int) std::lround (v[pRcDiv]);
            rcEcho  = v[pRcEcho] * 0.001;
            rcQuant = (int) std::lround (v[pRcQuant]);
            rcGrain = v[pRcGrain] * 0.001;
            rcFb    = v[pRcFeedback] / 100.0;
            rcTone  = v[pRcTone] / 100.0;
            mixGains (v[pRcMix] / 100.0, rcDry, rcWet);

            fsType   = (int) std::lround (v[pFsType]);
            fsRange  = v[pFsDepth] / 100.0;
            fsRes    = v[pFsRes] / 100.0;
            fsStrength = v[pFsFight] / 100.0;
            fsGroove = (int) std::lround (v[pFsGroove]);
            fsMix    = v[pFsMix] / 100.0;

            cdBase = v[pCdHeat] / 100.0;
            cdBoil = v[pCdBoil] / 100.0;
            cdCool = v[pCdCool];
            cdMix  = v[pCdMix] / 100.0;
            {
                const double t = v[pCdTone] / 100.0;
                for (int c = 0; c < 2; ++c)
                {
                    cdLow[(size_t) c].lowShelf (sr, 300.0, -t * 5.0);
                    cdHigh[(size_t) c].highShelf (sr, 3000.0, t * 6.0);
                }
            }

            {
                const double ev[4] = { 0.5, 1.0, 2.0, 4.0 };
                lands = ev[std::max (0, std::min (3, (int) std::lround (v[pDcLands])))];
            }
            dcSmooth = std::max (8.0, v[pDcSmooth] * 0.001 * sr);
            dcLoop = v[pDcLoop] > 0.5f;
            crossfade (v[pDcMix] / 100.0, dcDry, dcWet);
            rnBiteIdx = (int) std::lround (v[pRnBite]);
            rnEat = v[pRnEat] / 100.0;
            rnMix = v[pRnMix] / 100.0;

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
            beat += bpm / 60.0 / sr;
            timeS += 1.0 / sr;
            ++samples;

            if (++ctl >= kCtl) { ctl = 0; control(); }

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
                    case gameRune:     rune (l, r);     break;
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
            for (int s = 0; s < 4; ++s)
            {
                vw.slots[(size_t) s] = slotGame[(size_t) s];
                vw.slotLevel[(size_t) s] = (float) std::min (1.0, slotLvl[(size_t) s] * 6.0);
            }
            vw.bpm = (float) bpm; vw.beat = (float) beat;

            vw.echoSec = (float) echoSeconds();
            int on = 0;
            for (const auto& v : voices) if (v.on) ++on;
            vw.echoesOn = on;

            vw.cutoff = (float) std::exp (cutoffLog); vw.tug = (float) tug; vw.q = (float) qNow; vw.tugCount = tugCount;

            for (int i = 0; i < 5; ++i) vw.pot[(size_t) i] = (float) pot[(size_t) i];
            vw.heat = (float) std::min (1.0, heat); vw.boil = (float) boilLevel; vw.pops = popCount;
            vw.drive = (float) std::min (1.0, cdDriveShown);

            vw.armed = dcArmed; vw.active = dcActive; vw.kind = plan.kind; vw.combo = plan.combo; vw.rollCount = rollCount;
            vw.progress = dcActive ? (float) sk::clampd ((double) dcPos / std::max (1.0, holdLen), 0.0, 1.0) : 0.0f;
            vw.untilStart = dcArmed ? (float) ((double) (dcStartAt - samples) / sr * bpm / 60.0) : 0.0f;
            vw.sliceBeats = (float) plan.sliceBeats; vw.holdBeats = (float) plan.holdBeats;
        }

    private:
        static constexpr int kCtl = 16;

        struct Voice
        {
            bool on = false, octave = false;
            double delay = 0, gain = 0, gl = 1, gr = 1;
            int pos = 0, len = 1, att = 1;
            sk::Lp1 lpL, lpR, hpL, hpR;
        };
        struct Pending { bool on = false; long long at = 0; double x = 0.5; int surface = 0; double energy = 1.0; };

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
        static void crossfade (double m, double& dry, double& wet) { dry = 1.0 - m; wet = m; }

        double quantBeats() const { const double q[4] = { 0.0, 0.5, 0.25, 0.125 }; return q[std::max (0, std::min (3, rcQuant))]; }
        double landsBeats() const { return lands; }
        double echoSeconds() const
        {
            const double d[7] = { 2.0, 1.0, 1.5, 0.5, 0.75, 1.0 / 3.0, 0.25 };
            const double s = rcSync ? d[std::max (0, std::min (6, rcDiv))] * 60.0 / bpm : rcEcho;
            return sk::clampd (s, 0.005, 4.3);
        }

        //======================================================================
        // Control rate
        void control()
        {
            const double dt = kCtl / sr;
            if (usesGame (gameFishing))  fishingControl (dt);
            if (usesGame (gameCauldron)) cauldronControl (dt);
            if (usesGame (gameRune))     runeControl (dt);
        }

        bool usesGame (int gm) const { for (int g : chain) if (g == gm) return true; return false; }

        //======================================================================
        // Ricochet
        void fireGrain (double x, int surface, double gain)
        {
            int k = 0, oldestPos = -1;
            for (int i = 0; i < NV; ++i)
            {
                if (! voices[(size_t) i].on) { k = i; break; }
                if (voices[(size_t) i].pos > oldestPos) { oldestPos = voices[(size_t) i].pos; k = i; }
            }
            auto& v = voices[(size_t) k];
            v.on = true;
            v.pos = 0;
            v.octave = surface == 3;
            v.delay = sk::clampd (echoSeconds() * sr, 2.0, rcL.size - 4.0);
            v.len = std::max (64, (int) (rcGrain * sr * (v.octave ? 1.3 : 1.0)));
            if (v.octave) v.len = std::min (v.len, (int) (rcL.size - v.delay - 8.0));
            v.att = std::max (16, std::min (v.len / 4, (int) (0.004 * sr)));
            v.gain = sk::clampd (gain, 0.0, 1.0) * (v.octave ? 0.9 : 1.0);
            sk::panGains ((x - 0.5) * 1.8, v.gl, v.gr);
            // the surface colours the grain: top brighter, paddle warmer, a rune bright and an octave up
            const double tone = std::pow (2.0, rcTone * 2.0);
            double lpHz = 9000.0, hpHz = 110.0;
            if (surface == 0)      { lpHz = 15000.0; hpHz = 380.0; }
            else if (surface == 2) { lpHz = 3200.0;  hpHz = 60.0; }
            else if (surface == 3) { lpHz = 16000.0; hpHz = 250.0; }
            v.lpL.c = v.lpR.c = sk::lpCoef (std::min (lpHz * tone, sr * 0.45), sr);
            v.hpL.c = v.hpR.c = sk::lpCoef (hpHz * tone, sr);
            v.lpL.s = v.lpR.s = v.hpL.s = v.hpR.s = 0.0;
        }

        inline void ricochet (double& l, double& r)
        {
            if (samples >= nextDue)
            {
                nextDue = std::numeric_limits<long long>::max();
                for (auto& p : pend)
                {
                    if (! p.on) continue;
                    if (p.at <= samples) { fireGrain (p.x, p.surface, p.energy); p.on = false; }
                    else nextDue = std::min (nextDue, p.at);
                }
            }

            // the delay line hears the input plus the echoes fed back
            rcL.push (l + std::tanh (fbL * rcFb));
            rcR.push (r + std::tanh (fbR * rcFb));
            double wl = 0.0, wr = 0.0;
            for (auto& v : voices)
            {
                if (! v.on) continue;
                const double u = (double) v.pos;
                const double a = std::min (1.0, u / v.att);
                const double rel = std::max (1.0, (double) (v.len - v.att));
                const double rr = std::max (0.0, 1.0 - (u - v.att) / rel);
                const double env = a * (u < v.att ? 1.0 : rr * rr) * v.gain;
                const double ago = v.octave ? v.delay + (double) v.len - u : v.delay;   // a rune reads twice as fast: an octave up
                double sl = rcL.read (ago), sr2 = rcR.read (ago);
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
        void fishingControl (double dt)
        {
            // nobody fishing (or the editor is closed): the line comes in
            if (timeS - fsHeard > 0.5) { fsTarget = 0.0; fsTension = 0.0; fsState = fsIdle; }

            const double kS = 1.0 - std::exp (-dt / 0.03);
            fsDepthSm += (fsTarget - fsDepthSm) * kS;
            fsTensionSm += (fsTension - fsTensionSm) * kS;

            // the fish tugs on the tempo grid while you fight it
            const double tugDecay = std::exp (-dt / 0.13);
            tug *= tugDecay;
            if (fsState == fsFight)
            {
                const double gv[4] = { 0.0, 1.0, 0.5, 0.25 };
                const double g = gv[std::max (0, std::min (3, fsGroove))];
                if (g > 0.0)
                {
                    const long long idx = (long long) std::floor (beat / g);
                    if (idx != lastTugIdx)
                    {
                        lastTugIdx = idx;
                        if (rng.chance (0.25 + 0.3 * fsStrength)) { tug = 1.0; ++tugCount; }
                    }
                }
                else if (rng.chance (dt * (2.0 + 4.0 * fsStrength))) { tug = 1.0; ++tugCount; }
            }
            ring *= std::exp (-dt / 0.45);

            // the cutoff follows the hook (and the tugs pull it deeper)
            const double d = sk::clampd (fsDepthSm + tug * 0.16 * (0.4 + 0.6 * fsStrength), 0.0, 1.0);
            const double f = fishCutoff (fsType, fsRange, d);
            cutoffLog += (std::log (f) - cutoffLog) * (1.0 - std::exp (-dt / 0.02));

            // in the water the filter comes in; reeled in, it is out of the way
            const double wantAct = (fsDepthSm > 0.01 || fsState == fsFight || ring > 0.05) ? 1.0 : 0.0;
            fsAct += (wantAct - fsAct) * (1.0 - std::exp (-dt / 0.08));

            const double resAmt = fsRes * fsRes * 8.0 * std::min (1.0, fsDepthSm * 5.0 + ring);
            qNow = 0.707 + resAmt + fsTensionSm * 6.0 * (0.35 + 0.65 * fsRes) + ring * 7.0;
            svfL.set (sr, std::exp (cutoffLog), qNow);
            svfR.set (sr, std::exp (cutoffLog), qNow);
        }

        inline void fishing (double& l, double& r)
        {
            if (fsAct < 1e-4) return;
            double lp, bp, hp, yl, yr;
            svfL.process (std::tanh (l * 0.9) / 0.9, lp, bp, hp);
            yl = fsType == 0 ? lp : (fsType == 1 ? bp * svfL.k : hp);
            svfR.process (std::tanh (r * 0.9) / 0.9, lp, bp, hp);
            yr = fsType == 0 ? lp : (fsType == 1 ? bp * svfR.k : hp);
            const double w = fsAct * fsMix;
            l += (yl - l) * w;
            r += (yr - r) * w;
        }

        //======================================================================
        // Cauldron
        void cauldronControl (double dt)
        {
            const double cool = std::exp (-dt / std::max (0.5, cdCool));
            double sum = 0.0;
            const double kW = 1.0 - std::exp (-dt / 0.06);
            for (int i = 0; i < 5; ++i)
            {
                pot[(size_t) i] *= cool;
                if (pot[(size_t) i] < 1e-4) pot[(size_t) i] = 0.0;
                wNow[(size_t) i] += (pot[(size_t) i] - wNow[(size_t) i]) * kW;
                sum += wNow[(size_t) i];
            }
            wSum = sum;
            if (timeS - stirHeard < 0.15) heat = std::min (1.2, heat + stirSpeed * dt * 0.45);
            heat *= std::exp (-dt / std::max (0.5, cdCool * 0.6));
            if (heat < 1e-7) heat = 0.0;

            const double fire = std::min (1.2, cdBase * 0.6 + heat);
            driveDb += ((cdBase * 16.0 + heat * 26.0 + std::min (1.0, sum) * 6.0) - driveDb) * kW;
            cdPre = sk::dbToLin (driveDb);

            const double wantAct = (sum > 0.01 || cdBase > 0.004 || heat > 0.01) ? 1.0 : 0.0;
            cdAct += (wantAct - cdAct) * (1.0 - std::exp (-dt / 0.15));

            const double lvl = cdInEnv.v;
            boilLevel += ((std::max (0.0, fire - 0.55) / 0.65 * cdBoil * std::min (1.0, lvl * 8.0 + 0.3)) - boilLevel) * 0.04;
            stirPhase += dt * (0.08 + 1.2 * (timeS - stirHeard < 0.15 ? stirSpeed : 0.0));
            if (stirPhase >= 1.0) stirPhase -= 1.0;

            // bubbles: pops get more frequent as it boils (and when you drop things in)
            if (pops > 0 || rng.chance (dt * 40.0 * boilLevel))
            {
                const bool dropped = pops > 0;
                if (pops > 0) --pops;
                auto& p = pop[(size_t) (popNext % pop.size())];
                const double hz = rng.range (180.0, 900.0) * (1.0 + heat);
                p.set (sr, hz, rng.range (0.02, 0.06), 1.0);
                const double amp = rng.range (0.3, 1.0) * (dropped ? 0.05 : boilLevel * 0.22) * cdMix;
                popKick[(size_t) (popNext % pop.size())] = amp * std::sin (sk::twoPi * hz / sr) / std::max (1.0e-6, p.g);
                ++popNext;
                ++popCount;
            }
            combDelay = (4.0 + 2.5 * sk::sin01 (stirPhase * 3.0) + 2.5) * 0.001 * sr;
            wowPhase += dt * 0.7;
            if (wowPhase >= 1.0) wowPhase -= 1.0;
        }

        static inline double shapeEmber (double x) { return std::tanh (x + 0.3) - 0.29131261; }
        static inline double shapeBone (double x)  { return sk::clampd (x * 3.0, -1.0, 1.0) * 0.85 + 0.15 * std::tanh (x * 6.0); }
        static inline double shapeFrost (double x) { return sk::sin01 (x * 0.32); }
        static inline double shapeVenom (double x) { return std::tanh (0.75 * std::abs (x) * 1.6 + 0.45 * x) - 0.12; }
        static inline double shapeMoss (double x)  { return x / (1.0 + std::abs (x)); }

        inline void cauldron (double& l, double& r)
        {
            const double inMono = 0.5 * (l + r);
            const double inRms = cdInEnv.process (inMono);
            if (cdAct < 1e-4)
            {
                cdOutEnv.process (inMono);
                cdDriveShown *= 0.999;
                return;
            }
            double y[2] = { l, r };
            const double inv = wSum > 1e-4 ? 1.0 / wSum : 0.0;
            const double mossW = wSum > 1e-4 ? wNow[4] * inv : 0.0;
            const double fb = boilLevel * 0.7;
            for (int c = 0; c < 2; ++c)
            {
                double x = y[c] * cdPre;
                x += boilComb[(size_t) c].read (combDelay) * fb;
                double s;
                if (wSum > 1e-3)
                {
                    const double plain = std::max (0.0, 1.0 - wSum * 4.0);   // a nearly empty pot is still mostly plain heat
                    s = ((wNow[0] * shapeEmber (x) + wNow[1] * shapeBone (x) + wNow[2] * shapeFrost (x)
                         + wNow[3] * shapeVenom (x) + wNow[4] * shapeMoss (x)) * inv) * (1.0 - plain) + std::tanh (x) * plain;
                }
                else s = std::tanh (x);
                boilComb[(size_t) c].push (std::tanh (s));
                const double d = s - dcX[(size_t) c] + 0.995 * dcY[(size_t) c];
                dcX[(size_t) c] = s; dcY[(size_t) c] = d;
                s = d;
                if (mossW > 0.01)
                {
                    wow[(size_t) c].push (s);
                    const double dl = (1.0 + mossW * 1.5 * (1.0 + sk::sin01 (wowPhase + c * 0.07))) * 0.001 * sr;
                    s = wow[(size_t) c].read (dl);
                    tapeLp[(size_t) c].c = sk::lpCoef (14000.0 - 8000.0 * mossW, sr);
                    s = tapeLp[(size_t) c].process (s);
                }
                y[c] = cdHigh[(size_t) c].process (cdLow[(size_t) c].process (s));
            }
            double pp = 0.0;
            for (size_t i = 0; i < pop.size(); ++i)
            {
                pp += pop[i].process (popKick[i]);
                popKick[i] = 0.0;
            }

            // keep the level near the input's
            const double outRms = cdOutEnv.process (0.5 * (y[0] + y[1]));
            const double want = sk::clampd (inRms / std::max (1e-5, outRms), 0.15, 1.5);
            cdMakeup += (want - cdMakeup) * 0.0005;
            cdDriveShown = 0.999 * cdDriveShown + 0.001 * std::min (1.0, std::abs (inMono) * cdPre * 2.0);
            const double w = cdAct * cdMix;
            l += (y[0] * cdMakeup - l) * w + pp;
            r += (y[1] * cdMakeup - r) * w + pp;
        }

        //======================================================================
        // Dice Tower
        void startRoll()
        {
            const double spb = 60.0 / bpm * sr;
            sliceLen = std::max (64.0, std::min (plan.sliceBeats * spb, dcRingL.size * 0.4));
            holdLen = std::max (sliceLen, plan.holdBeats * spb);
            if (plan.kind == DicePlan::tapeStop) { sliceLen = holdLen; readHead = 0.0; }
            if (plan.kind == DicePlan::ratchet) sliceLen = std::max (64.0, std::min (0.25 * spb, dcRingL.size * 0.4));
            dcPos = 0;
            dcActive = true;
            dcArmed = false;
        }

        inline void dice (double& l, double& r)
        {
            dcRingL.push (l); dcRingR.push (r);
            if (dcArmed && samples >= dcStartAt) startRoll();

            double target = 0.0, wl = l, wr = r;
            if (dcActive)
            {
                // Most effects repeat the audio from the moment the roll lands (the
                // first pass is live). Reverse and double speed need the whole slice
                // up front, so they play the slice just before it.
                const double pos = (double) dcPos;
                double g = 1.0, ago = 0.0;
                if (plan.kind == DicePlan::tapeStop)
                {
                    const double p = pos / holdLen;
                    readHead += std::pow (std::max (0.0, 1.0 - p), 1.6);
                    ago = pos - readHead;
                    g = std::min (1.0, (1.0 - p) * 8.0);
                }
                else
                {
                    double slice = sliceLen, k;
                    if (plan.kind == DicePlan::ratchet)
                    {
                        // halve the slice every half beat: 1/4, 1/8, 1/16, 1/32
                        const double seg = holdLen / 4.0;
                        const int si = std::min (3, (int) (pos / seg));
                        slice = std::max (32.0, sliceLen / (double) (1 << si));
                        k = std::fmod (pos - si * seg, slice);
                    }
                    else k = std::fmod (pos, slice);
                    const int rep = (int) (pos / slice);
                    const bool before = plan.kind == DicePlan::reverse || plan.kind == DicePlan::doubleSpeed;
                    double off;
                    switch (plan.kind)
                    {
                        case DicePlan::reverse:     off = slice - 1.0 - k; break;
                        case DicePlan::halfSpeed:   off = k * 0.5; break;
                        case DicePlan::doubleSpeed: off = std::fmod (k * 2.0, slice); break;
                        default:                    off = k; break;
                    }
                    ago = before ? pos + slice - off : pos - off;
                    double edge = std::min (1.0, std::min (k, slice - 1.0 - k) / dcSmooth);
                    if (plan.kind == DicePlan::doubleSpeed)
                    {
                        const double k2 = std::fmod (k * 2.0, slice);
                        edge = std::min (edge, std::min (k2, slice - k2) / dcSmooth);
                    }
                    if (! before && rep == 0 && plan.kind != DicePlan::halfSpeed) edge = 1.0;   // the first pass is the live sound
                    g = std::max (0.0, edge);
                    if (plan.kind == DicePlan::fading) g *= std::pow (0.72, rep);
                }
                ago = sk::clampd (ago, 0.0, dcRingL.size - 2.0);
                if (ago < 1.0 && ago != std::floor (ago)) ago = 1.0;   // never interpolate into the sample not yet written
                wl = dcRingL.read (ago) * g; wr = dcRingR.read (ago) * g;
                target = 1.0;
                if (++dcPos >= (long long) holdLen)
                {
                    if (dcLoop) dcPos = 0;   // Keep Playing: again, with a fresh slice
                    else dcActive = false;
                }
            }
            dcXf += (target - dcXf) * (1.0 / dcSmooth);
            const double ol = l + (wl - l) * dcXf, orr = r + (wr - r) * dcXf;
            l = l * dcDry + ol * dcWet;
            r = r * dcDry + orr * dcWet;
        }

        //======================================================================
        // ??? (the Hungering Rune)
        void runeControl (double dt)
        {
            const bool alive = (rnAwake && timeS - rnHeard < 0.5) || rnDevour >= 0;
            rnAct += ((alive ? 1.0 : 0.0) - rnAct) * (1.0 - std::exp (-dt / (alive ? 0.05 : 0.6)));
            const double k = 1.0 - std::exp (-dt / 0.08);
            rnHungerSm += ((alive ? rnHunger : 0.0) - rnHungerSm) * k;
            rnTierSm += ((alive ? rnTier : 0.0) - rnTierSm) * k;
            // it eats the sound: the dark closes in
            const double eat = rnHungerSm * rnEat;
            const double cut = 18000.0 * std::pow (260.0 / 18000.0, eat);
            rnLpC = sk::lpCoef (cut, sr);
            rnWowPh += dt * (0.4 + 1.6 * eat);
            if (rnWowPh >= 1.0) rnWowPh -= 1.0;
            rnDroneLpC = sk::lpCoef (220.0, sr);
        }

        inline void rune (double& l, double& r)
        {
            rnL.push (l); rnR.push (r);
            bool anyBite = false;
            for (auto& b : rnBites) if (b.on) { anyBite = true; break; }
            if (rnAct < 1e-4 && ! anyBite && rnDevour < 0) return;

            const double dry[2] = { l, r };
            double y[2] = { l, r };
            // fed: drive and a growl of your sound an octave down
            const double g = 1.0 + 4.0 * rnTierSm;
            for (int c = 0; c < 2; ++c)
            {
                const double growl = rnGrowl[(size_t) c].process (c == 0 ? rnL : rnR, 1.0) * rnTierSm * 0.9;
                y[c] = std::tanh ((y[c] + growl) * g) / (0.6 + 0.4 * g);
            }
            // bites: a chop of the sound from the moment it lands, sinking in pitch
            double duck = 0.0, bl = 0.0, br = 0.0;
            for (auto& b : rnBites)
            {
                if (! b.on) continue;
                if (b.n < 0) { if (samples < b.at) continue; b.n = 0; b.head = 0.0; }
                const double u = (double) b.n / b.len;
                b.head += 1.0 - 0.45 * u * u;   // it swallows: the pitch sinks
                const double ago = std::max (1.0, (double) b.n - b.head);
                const double env = std::min (1.0, b.n / 64.0) * (u > 0.75 ? (1.0 - u) / 0.25 : 1.0);
                bl += rnL.read (ago) * env * 1.2;
                br += rnR.read (ago) * env * 1.2;
                duck = std::max (duck, env);
                if (++b.n >= b.len) b.on = false;
            }
            y[0] = y[0] * (1.0 - 0.8 * duck) + std::tanh (bl * g) / (0.6 + 0.4 * g);
            y[1] = y[1] * (1.0 - 0.8 * duck) + std::tanh (br * g) / (0.6 + 0.4 * g);
            // hunger: dark, sagging, further away
            const double eat = rnHungerSm * rnEat;
            for (int c = 0; c < 2; ++c)
            {
                rnWow[(size_t) c].push (y[c]);
                if (eat > 0.002)
                    y[c] = rnWow[(size_t) c].read ((3.0 + 9.0 * eat * (0.5 + 0.5 * sk::sin01 (rnWowPh + c * 0.13))) * 0.001 * sr);
                rnLp1[(size_t) c].c = rnLpC; rnLp2[(size_t) c].c = rnLpC;
                y[c] = rnLp2[(size_t) c].process (rnLp1[(size_t) c].process (y[c])) * (1.0 - 0.45 * eat);
            }
            // devoured: everything falls into a drone of your sound, then it sleeps
            if (rnDevour >= 0)
            {
                const double t = rnDevour / sr;
                const double dv = t < 0.25 ? t / 0.25 : (t < 1.8 ? 1.0 : std::max (0.0, 1.0 - (t - 1.8) / 1.2));
                for (int c = 0; c < 2; ++c)
                {
                    double d = rnDrone[(size_t) c].process (c == 0 ? rnL : rnR, 1.0);
                    rnDroneLp[(size_t) c].c = rnDroneLpC;
                    d = std::tanh (rnDroneLp[(size_t) c].process (d) * 3.0);
                    y[c] = y[c] * (1.0 - dv) + d * dv * 0.8;
                }
                if (++rnDevour > (long long) (3.0 * sr)) rnDevour = -1;
            }
            const double w = rnMix * std::max (rnAct, anyBite ? 1.0 : 0.0);
            l = dry[0] + (y[0] - dry[0]) * w;
            r = dry[1] + (y[1] - dry[1]) * w;
        }

        //======================================================================
        double sr = 48000.0, bpm = 120.0, beat = 0.0, timeS = 0.0;
        long long samples = 0;
        bool hostPlaying = false, dirty = true;
        sk::Rng rng;
        int ctl = 0;
        std::array<int, 4> chain { gameFishing, gameCauldron, gameDice, gameRicochet }, slotGame { gameFishing, gameCauldron, gameDice, gameRicochet };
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
        std::array<Voice, NV> voices {};
        std::array<Pending, NPEND> pend {};
        long long nextDue = 0;
        int rcDiv = 4, rcQuant = 2;
        bool rcSync = true;
        double rcEcho = 0.375, rcGrain = 0.22, rcFb = 0.4, rcTone = 0, rcDry = 1, rcWet = 1, fbL = 0, fbR = 0;

        // Fishing
        Svf svfL, svfR;
        int fsType = 0, fsGroove = 2, fsState = fsIdle, tugCount = 0;
        long long lastTugIdx = -1;
        double fsRange = 0.75, fsRes = 0.4, fsStrength = 0.5, fsMix = 1.0;
        double fsTarget = 0, fsDepthSm = 0, fsTension = 0, fsTensionSm = 0, fsHeard = -10.0, fsAct = 0;
        double tug = 0, ring = 0, qNow = 0.707, cutoffLog = 9.85;

        // Cauldron
        std::array<double, 5> pot {}, wNow {};
        std::array<sk::Ring, 2> boilComb, wow;
        std::array<sk::Lp1, 2> tapeLp;
        std::array<sk::Biquad, 2> cdLow, cdHigh;
        std::array<sk::Resonator, 6> pop;
        std::array<double, 6> popKick {};
        std::array<double, 2> dcX {}, dcY {};
        sk::Env cdInEnv, cdOutEnv;
        double cdBase = 0, cdBoil = 0.4, cdCool = 12, cdMix = 1, cdPre = 1, cdMakeup = 1, cdAct = 0, driveDb = 0;
        double heat = 0, stirSpeed = 0, stirHeard = -10.0, wSum = 0, stirPhase = 0, boilLevel = 0, combDelay = 300, wowPhase = 0, cdDriveShown = 0;
        int pops = 0, popCount = 0, popNext = 0;

        // Dice Tower
        sk::Ring dcRingL, dcRingR;
        DicePlan plan;
        int rollCount = 0;
        bool dcActive = false, dcArmed = false;
        long long dcPos = 0, dcStartAt = 0;
        double lands = 1.0, dcSmooth = 144, dcDry = 0, dcWet = 1, dcXf = 0;
        bool dcLoop = false;
        double sliceLen = 12000, holdLen = 48000, readHead = 0;

        // ??? (the Hungering Rune)
        struct Bite { bool on = false; long long at = 0; int n = -1, len = 1; double head = 0; };
        sk::Ring rnL, rnR;
        std::array<sk::Ring, 2> rnWow;
        std::array<sk::Shifter, 2> rnGrowl, rnDrone;
        std::array<sk::Lp1, 2> rnLp1, rnLp2, rnDroneLp;
        std::array<Bite, 8> rnBites {};
        int rnBiteIdx = 1;
        bool rnAwake = false;
        long long rnDevour = -1;
        double rnHunger = 0, rnTier = 0, rnHungerSm = 0, rnTierSm = 0, rnAct = 0, rnHeard = -10.0, rnEat = 0.6, rnMix = 1.0;
        double rnLpC = 0.0, rnDroneLpC = 0.97, rnWowPh = 0;
    };
}
