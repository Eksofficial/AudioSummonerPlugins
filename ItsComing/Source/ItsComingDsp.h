#pragma once

// It's Coming DSP: your track, deep in a labyrinth, and something hunting you.
//
//   The labyrinth - your track darkened, far away in stone halls (early
//                   corridor echoes and a long tail: cellar, catacomb, abyss).
//   It            - made of your track: its breath (your track pitched far
//                   down, breathing), its footsteps (thuds cut from your
//                   track, almost in time with your song but slightly off),
//                   whispers (your track backwards, at your ear) when it's
//                   close. In The Crawl, the game decides where it is: you
//                   fight skeletons in the editor, and it gains on you while
//                   you are slow (the sword and the bones are cut from your
//                   track too). Or it hunts by itself in waves: free, or one
//                   hunt every few bars, so a render always does the same thing.
//   You           - your heartbeat leads (you hear it before you see it); as
//                   it closes in your track hollows out (tunnel vision), sags
//                   in pitch, ducks, and your ears ring.
//   Caught        - rare, never on a fixed timer: your track sucked backwards
//                   into a slam made of your own sound, then silence.
//   Hide          - hold your breath: everything goes quiet and it may pass.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "ItsComingParams.h"
#include <array>

namespace itc
{
    class Dsp
    {
    public:
        struct View
        {
            float dist = 1, metres = 30, az = 0, heartRate = 60, sinceBeat = 9, sinceScare = 99, level = 0, closeness = 0;
            bool hidden = false, front = false, catching = false;
            int steps = 0, hunts = 0;
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            inRing.init ((int) (2.5 * sr));
            for (auto& r : echo) r.init ((int) (0.4 * sr));
            for (auto& r : sagRing) r.init ((int) (0.1 * sr));
            for (auto& s : sag) s.setWindow (0.05 * sr);
            reverb.prepare (sr, 2.8, 6666u);
            reverb.setDiffusion (0.65);
            entVerb.prepare (sr, 2.8, 7777u);
            limiter.prepare (sr);
            spatial.prepare (sr);
            obj.prepare (sr);
            peakEnv.set (sr, 0.01, 2.0);
            reset();
        }

        void reset()
        {
            inRing.clear(); reverb.reset(); entVerb.reset(); limiter.reset(); obj.reset();
            for (auto& r : echo) r.clear();
            for (auto& r : sagRing) r.clear();
            for (auto& f : lp) f.reset();
            for (auto& f : hp) f.reset();
            for (auto& g : grains) g.on = false;
            for (auto& v : tones) v.on = false;
            huntT = 0; huntIndex = 0; plan = Plan(); planned = false; scareT = -1; silenceT = 0; dist = 1.0; heartPh = 0.0; stepAcc = 0.0;
            lastScareParam = false;
            dirty = true;
        }

        int getLatencySamples() const { return limiter.latency(); }
        void setOutput (sk::OutMode m, double lfe) { spatial.setLfe (lfe); if (m != spatial.mode()) { spatial.setMode (m); obj.reset(); dirty = true; } }
        void regenerate (unsigned int newSeed) { seed = newSeed; rng.seed (newSeed); planned = false; }
        void command (int) {}

        // The crawl (from the editor's game)
        void event (int type, float a, float b, float c)
        {
            const double L = fightLv * 0.5;
            switch (type)
            {
                case evCrawl: crawlDist = sk::clampd (a, 0.0, 1.0); crawlHeard = timeS; break;
                case evSwing:
                    aimFight (a);
                    grain (2.2, 0.11, 0.35 * L, 2500.0, 2, 0.0, 2, 0.0, true);            // your track, whipped past
                    tone (900.0, 0.07, 0.25 * L, 0.0, true, 2);
                    break;
                case evHit:
                {
                    aimFight (a);
                    const double tough = sk::clampd (c, 0.0, 1.0);
                    tone (2300.0 + 900.0 * rng.uni(), 0.05, 0.35 * L, 0.0, true, 2);          // steel on bone
                    tone (170.0 - 50.0 * tough, 0.09, 0.45 * L, 0.0, false, 2);
                    grain (0.6, 0.13, 0.6 * L, 1300.0, 1, 0.0, 2, 2.0);                       // a thud of your track
                    if (b > 0.5f)   // it falls apart: a clatter of bones
                        for (int k = 0; k < 9; ++k)
                            tone (rng.range (1800.0, 6200.0), rng.range (0.008, 0.03), rng.range (0.08, 0.3) * L, 0.04 + rng.range (0.0, 0.4) * (k / 9.0 + 0.2), true, 2);
                    break;
                }
                case evHurt:
                    grain (0.5, 0.25, 0.8 * L, 900.0, 1, 0.0, 0, 4.0);
                    tone (58.0, 0.18, 0.7 * L, 0.0, false, 0);
                    heartPh = 0.98;   // your heart jumps
                    break;
                case evRattle:
                    aimFight (a);
                    for (int k = 0; k < 4; ++k)
                        tone (rng.range (2500.0, 5200.0), 0.006, (0.04 + 0.12 * b) * L, rng.range (0.0, 0.15), true, 2);
                    break;
                case evCaught: startScare(); break;
                case evGasp: tone (1300.0, 0.35, 0.3, 0.0, true, 0); grain (1.0, 0.3, 0.2, 2000.0, 2, 0.0, 0, 0.0, true); break;
                default: break;
            }
        }
        void setTransport (double newBpm, double ppq, bool playing)
        {
            bpm = newBpm > 1.0 ? newBpm : 120.0;
            hostPlaying = playing;
            if (playing) ppqNow = ppq;
        }

        //======================================================================
        void setParams (const float* v)
        {
            const bool sn = v[pScareNow] > 0.5f;
            if (sn && ! lastScareParam) startScare();
            lastScareParam = sn;
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;
            dread  = v[pDread] / 100.0;
            dark   = v[pDark] / 100.0;
            maze   = std::max (0, std::min (2, (int) std::lround (v[pMaze])));
            const int hunt = std::max (0, std::min (5, (int) std::lround (v[pCycle])));
            crawl  = hunt == 0;
            cycle  = std::max (0, hunt - 1);   // the automatic hunts: 0 free, 1.. every few bars
            fightLv = v[pFight] / 100.0;
            scare  = v[pScare] / 100.0;
            hide   = v[pHide] > 0.5f;
            entLv  = v[pEntity] / 100.0;
            heartLv = v[pHeart] / 100.0;
            mix    = v[pMix] / 100.0;
            outGain = sk::dbToLin (v[pOutput]);
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));
            static const double rv[3][3] = { { 1.0, 1.3, 2500.0 }, { 1.8, 2.8, 3500.0 }, { 2.6, 6.5, 1500.0 } };
            reverb.set (rv[maze][0], rv[maze][1], rv[maze][2], 0.6);
            entVerb.set (rv[maze][0], rv[maze][1] * 0.8, rv[maze][2] * 0.8, 0.6);
            static const double ed[3][2] = { { 0.021, 0.037 }, { 0.045, 0.081 }, { 0.093, 0.161 } };
            echoD[0] = ed[maze][0] * sr; echoD[1] = ed[maze][1] * sr;
            dirty = false;
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            const double mono = 0.5 * (inL + inR);
            inRing.push (mono);
            timeS += 1.0 / sr;
            inPeak = std::max (peakEnv.process (mono), 0.02);
            if (hostPlaying) ppqNow += bpm / 60.0 / sr;
            if (--ctl <= 0) { ctl = kCtl; control(); }

            const double close = 1.0 - dist;
            const double c2 = close * close;
            // ---- your track in the labyrinth ----
            double l = inL, r = inR;
            {
                // corridor echoes
                const double e0 = echo[0].read (echoD[0]), e1 = echo[1].read (echoD[1]);
                echo[0].push (l + e1 * 0.3);
                echo[1].push (r + e0 * 0.3);
                l += e0 * 0.35 * dark; r += e1 * 0.35 * dark;
                // darkness and tunnel vision
                l = hp[1].process (hp[0].process (lp[1].process (lp[0].process (l))));
                r = hp[3].process (hp[2].process (lp[3].process (lp[2].process (r))));
                // pitch sags as it closes in
                if (sagMix > 0.001)
                {
                    sagRing[0].push (l); sagRing[1].push (r);
                    l += (sag[0].process (sagRing[0], 0.0) * 1.4 - l) * sagMix;
                    r += (sag[1].process (sagRing[1], 0.0) * 1.4 - r) * sagMix;
                }
                double vl, vr;
                reverb.process ((l + r) * 0.5 * (0.25 + 0.75 * dark), vl, vr);
                l += vl * (0.3 + 0.5 * dark); r += vr * (0.3 + 0.5 * dark);
                const double g = duckNow * (1.0 + 1.2 * dark);   // (making up for the dark)
                l *= g; r *= g;
            }
            double outL = inL * (1.0 - mix) + l * mix, outR = inR * (1.0 - mix) + r * mix;
            const double silence = silenceT > 0 ? 0.0 : 1.0;
            silGain += (silence * (hide ? 0.25 : 1.0) - silGain) * (silence > 0.5 ? 0.00008 : 0.01);
            outL *= silGain; outR *= silGain;

            spatial.begin (bus);
            // ---- it (and the fight) ----
            double ent = 0.0, fight = 0.0;
            for (auto& gr : grains)
            {
                if (! gr.on) continue;
                if (gr.wait > 0) { --gr.wait; continue; }
                const double u = (double) gr.n / gr.len;
                gr.delay -= gr.rate - 1.0;
                double y = inRing.read (std::max (1.0, gr.delay)) * gr.norm;
                const double e = gr.shape == 1 ? std::exp (-u * 6.0) * std::min (1.0, gr.n / (0.003 * sr)) : (gr.shape == 2 ? u * u : std::sin (sk::pi * u));
                y = gr.f.process (y) * e * gr.amp;
                if (gr.drive > 0.0) y = std::tanh (y * (1.0 + gr.drive)) / (1.0 + 0.3 * gr.drive);
                if (gr.dest == 1) ent += y; else if (gr.dest == 2) fight += y; else bus.add (y, centre);
                if (++gr.n >= gr.len) gr.on = false;
            }
            for (auto& t : tones)
            {
                if (! t.on) continue;
                if (t.wait > 0) { --t.wait; continue; }
                const double tt = t.n / sr;
                t.ph += t.f * (1.0 + t.glide * tt) / sr; if (t.ph >= 1.0) t.ph -= 1.0;
                double y = (t.noise ? t.bp.process (rng.bip()) * 2.0 : sk::sin01 (t.ph)) * std::exp (-tt / t.decay) * std::min (1.0, t.n / (0.002 * sr)) * t.amp;
                if (t.dest == 1) ent += y; else if (t.dest == 2) fight += y; else bus.add (y, centre);
                if (++t.n > (int) (t.decay * 7.0 * sr)) t.on = false;
            }
            // breath
            {
                breathPh += 1.0 / (breathPeriod * sr);
                if (breathPh >= 1.0) { breathPh -= 1.0; breathWrap = true; }
                const double b = std::pow (std::max (0.0, sk::sin01 (breathPh)), 2.0);
                const double n = breathBp.process (rng.bip()) * b;
                breathLow = breathLp.process (n);
                ent += (n * 0.5 + breathLow * 0.8) * entAmp * 0.6;
            }
            // tinnitus
            if (c2 > 0.05)
            {
                tinPh += 7200.0 / sr; if (tinPh >= 1.0) tinPh -= 1.0;
                tinPh2 += 7256.0 / sr; if (tinPh2 >= 1.0) tinPh2 -= 1.0;
                const double tn = (sk::sin01 (tinPh) + sk::sin01 (tinPh2)) * 0.008 * c2 * c2 * silGain;
                bus.add (tn, centre);
            }
            bus.add (fight * silGain, fightPan);
            // place it, from where it is
            ent *= entLv * silGain * entDistG;
            ent = entAir.process (ent);
            if (spatial.binaural()) obj.process (ent, 1.0, bus.earL, bus.earR);
            else bus.add (ent, entPan);
            double o[8], rl, rr;
            entVerb.processMulti (ent * (0.3 + 0.7 * dist), o, rl, rr);
            spatial.reverb (bus, o, rl * 0.6, rr * 0.6);

            bus.scaleAll (outGain);
            bus.dryL = outL * outGain;
            bus.dryR = outR * outGain;
            spatial.render (bus, out);
            limiter.process (out, spatial.outputs());
            lvl = std::max (lvl * 0.9997, std::abs (out[0]) + std::abs (out[1]));
            if (scareT >= 0) scareStep();
            if (silenceT > 0) --silenceT;
        }

        void fillView (View& vw) const
        {
            vw.dist = (float) dist;
            vw.closeness = (float) (1.0 - dist);
            vw.metres = (float) (1.0 + 29.0 * std::pow (dist, 1.4));
            vw.az = (float) entAz;
            vw.front = std::abs (entAz) < 0.6;
            vw.heartRate = (float) heartBpm;
            vw.sinceBeat = (float) (sinceBeat / sr);
            vw.sinceScare = (float) (sinceScare / sr);
            vw.hidden = hide;
            vw.catching = scareT >= 0;
            vw.steps = steps; vw.hunts = hunts;
            vw.level = (float) std::min (1.0, lvl);
        }

    private:
        static constexpr int kCtl = 64;

        struct Plan
        {
            double len = 30, rest = 8;
            int n = 0;
            std::array<double, 7> d {}, t {};
            bool caught = false;
            double az = 3.0;
        };
        // dest: 0 at you (centre), 1 it (placed where it is), 2 the fight (in front of you)
        struct Grain { bool on = false; int dest = 1, n = 0, len = 1, wait = 0, shape = 0; double delay = 0, rate = 1, amp = 1, norm = 1, drive = 0; sk::Biquad f; };
        struct Tone { bool on = false, noise = false; int dest = 1, n = 0, wait = 0; double f = 50, ph = 0, decay = 0.1, amp = 1, glide = 0; sk::Biquad bp; };

        void aimFight (double pan)
        {
            const double p = sk::clampd (pan, -1.0, 1.0);
            spatial.placePan (fightPan, p * 0.7, 0.0, p * 0.6);
        }

        // A hunt, the same every time for the same hunt number (and seed).
        Plan makePlan (int index) const
        {
            Plan p;
            sk::Rng r; r.seed (seed * 2654435761u + (unsigned) index * 40503u + 17u);
            static const double bars[5] = { 0, 4, 8, 16, 32 };
            const double beatS = 60.0 / std::max (40.0, bpm);
            p.len = cycle > 0 ? bars[cycle] * 4.0 * beatS * 0.75 : r.range (24.0, 60.0) * (1.25 - 0.8 * dread);
            p.rest = cycle > 0 ? bars[cycle] * 4.0 * beatS * 0.25 : r.range (5.0, 14.0) * (1.25 - 0.8 * dread);
            p.n = 3 + r.below (3);
            double d = 1.0;
            for (int k = 0; k < p.n; ++k)
            {
                const double base = 1.0 - (double) (k + 1) / (p.n + 1);
                d = (k % 2 == 1 && r.chance (0.6)) ? std::min (0.95, base + r.range (0.15, 0.35)) : std::max (0.08, base * r.range (0.6, 1.0));
                p.d[(size_t) k] = d;
                p.t[(size_t) k] = (k + 1) / (double) (p.n + 1) * (1.0 + r.bip() * 0.08);
            }
            p.caught = r.uni() < scare * (0.3 + 0.55 * dread);
            const double z = r.uni();
            p.az = z < 0.5 ? sk::pi * r.range (0.7, 1.0) * (r.chance (0.5) ? 1.0 : -1.0) : (z < 0.85 ? r.range (0.9, 1.8) * (r.chance (0.5) ? 1.0 : -1.0) : r.range (-0.4, 0.4));
            return p;
        }

        void control()
        {
            const double dt = kCtl / sr;
            sinceBeat += kCtl; sinceScare += kCtl;

            // where it is: the crawl decides, or the automatic hunt
            double target = 1.0;
            if (crawl)
            {
                const bool playing = timeS - crawlHeard < 0.5;   // nobody playing: it stays away
                target = playing ? crawlDist : 1.0;
                plan.az = sk::pi * (0.85 + 0.15 * std::sin (wowPh * 0.37)) * (std::sin (wowPh * 0.11) > 0.0 ? 1.0 : -1.0);   // behind you, hunting
            }
            else
            {
            double phase;   // seconds into this hunt
            if (cycle > 0 && hostPlaying)
            {
                static const double bars[5] = { 0, 4, 8, 16, 32 };
                const double cyc = bars[cycle] * 4.0;
                const int idx = (int) std::floor (ppqNow / cyc);
                if (idx != huntIndex || ! planned) { huntIndex = idx; plan = makePlan (idx); planned = true; ++hunts; scareFired = false; }
                phase = sk::frac (ppqNow / cyc) * (plan.len + plan.rest);
            }
            else
            {
                if (! planned) { plan = makePlan (huntIndex); planned = true; huntT = 0.0; scareFired = false; }
                huntT += dt;
                if (huntT > plan.len + plan.rest) { ++huntIndex; ++hunts; plan = makePlan (huntIndex); huntT = 0.0; scareFired = false; }
                phase = huntT;
            }

            const double u = phase / plan.len;
            if (u < 1.0)
            {
                double prevT = 0.0, prevD = 1.0;
                target = prevD;
                bool found = false;
                for (int k = 0; k < plan.n; ++k)
                {
                    if (u < plan.t[(size_t) k])
                    {
                        const double w = (u - prevT) / std::max (1e-6, plan.t[(size_t) k] - prevT);
                        const double s = w * w * (3.0 - 2.0 * w);
                        target = prevD + (plan.d[(size_t) k] - prevD) * s;
                        found = true;
                        break;
                    }
                    prevT = plan.t[(size_t) k]; prevD = plan.d[(size_t) k];
                }
                if (! found)   // the end: it catches you, or it leaves
                {
                    const double w = (u - prevT) / std::max (1e-6, 1.0 - prevT);
                    const double s = w * w * (3.0 - 2.0 * w);
                    const bool catches = plan.caught && ! hide && scare > 0.001;
                    target = prevD + ((catches ? 0.0 : 1.0) - prevD) * s;
                    if (catches && w > 0.97 && ! scareFired) { scareFired = true; startScare(); }
                }
                if (hide) target = std::max (target, 0.2);
            }
            }
            if (scareT >= 0) target = 0.0;
            dist += (target - dist) * std::min (1.0, dt * 1.5);
            const double close = 1.0 - dist, c2 = close * close;

            // where it is around you
            entAz += (plan.az - entAz) * dt * 0.2;
            const double metres = 1.0 + 29.0 * std::pow (dist, 1.4);
            entDistG = 1.6 / (1.0 + metres / 3.0);
            entAir.c = sk::lpCoef (sk::airCutoff (metres * 4.0, 1.0), sr);
            if (spatial.binaural()) obj.set (entAz, -0.1, metres);
            else spatial.placePan (entPan, entAz, 0.0, std::sin (entAz) * 0.9);
            spatial.placePan (centre, 0.0, 0.0, 0.0);
            entAmp = 0.3 + 0.7 * std::pow (close, 1.2);

            // your track hollows out
            const double cut = 14000.0 * std::pow (0.1, dark) * (1.0 - 0.6 * c2) * (hide ? 0.3 : 1.0);
            const double hpf = 30.0 + 420.0 * c2;
            for (int i = 0; i < 4; ++i) { if (i % 2 == 0) lp[(size_t) i].lowpass (sr, cut, 0.6); else lp[(size_t) i].lowpass (sr, cut, 0.6); hp[(size_t) i].highpass (sr, hpf, 0.6); }
            wowPh += dt * 0.7;
            for (auto& s : sag) s.setCents (-90.0 * c2 + 12.0 * std::sin (wowPh * sk::twoPi) * c2);
            sagMix = c2 > 0.02 ? std::min (1.0, c2 * 1.5) : 0.0;
            duckNow += ((1.0 - 0.55 * c2) * (hide ? 0.3 : 1.0) - duckNow) * 0.2;

            // each breath also carries your track, pitched far down
            if (breathWrap) { breathWrap = false; if (scareT < 0) grain (0.5, breathPeriod * 0.45, 0.45 * entAmp, 420.0, 0, 0.0, 1, 0.6); }
            // breath quickens as it nears
            breathPeriod = 3.6 - 1.8 * close;
            breathBp.bandpass (sr, 700.0 + 500.0 * close, 1.4);
            breathLp.c = sk::lpCoef (300.0, sr);

            // its footsteps: almost in time with your song
            const double beat = 60.0 / std::max (40.0, bpm);
            stepAcc += dt / (beat * (dist > 0.6 ? 2.0 : 1.0) * (1.0 + 0.06 * std::sin (wowPh * 3.1)));
            if (stepAcc >= 1.0 && scareT < 0 && dist < 0.97)
            {
                stepAcc -= 1.0;
                ++steps;
                const double lag = (0.06 + 0.06 * rng.uni()) * beat;
                grain (0.5, 0.09, 0.9 * entAmp, 260.0, 1, lag, 1, 1.5);
                tone (68.0, 0.07, 0.5 * entAmp, lag, false, 1);
                tone (1800.0, 0.03, 0.1 * entAmp, lag, true, 1);   // grit underfoot
            }
            // whispers at your ear when it's close
            if (close > 0.7 && scareT < 0 && rng.chance (dt * 1.5 * close))
            {
                grain (-1.0, rng.range (0.2, 0.5), 0.5, 2500.0, 0, 0.0, 1, 0.0, true);   // backwards
            }

            // your heart leads
            const double lead = std::max (0.0, close + 0.15);
            heartBpm = 62.0 + 88.0 * std::pow (std::min (1.0, lead), 1.5) + (scareT >= 0 ? 30.0 : 0.0);
            heartPh += dt * heartBpm / 60.0;
            if (heartPh >= 1.0)
            {
                heartPh -= 1.0;
                sinceBeat = 0;
                const double a = heartLv * (0.35 + 0.65 * std::min (1.0, lead)) * (silenceT > 0 ? 1.4 : 1.0);
                tone (54.0, 0.09, a, 0.0, false, 0); tone (108.0, 0.04, a * 0.3, 0.0, false, 0);
                tone (47.0, 0.08, a * 0.7, 60.0 / heartBpm * 0.3, false, 0);
            }
        }

        Grain* grain (double rate, double lenS, double amp, double filterHz, int shape, double delayS, int dest, double drive, bool high = false)
        {
            Grain* g = nullptr;
            for (auto& q : grains) if (! q.on) { g = &q; break; }
            if (g == nullptr) return nullptr;
            g->on = true; g->n = 0; g->len = std::max (64, (int) (lenS * sr)); g->wait = (int) (delayS * sr); g->shape = shape;
            g->rate = rate; g->amp = amp; g->drive = drive; g->dest = dest;
            if (rate < 0.0) g->delay = 8.0 + rng.uni() * 0.2 * sr;   // backwards: the read runs back into the past
            else g->delay = std::min ((double) inRing.size - 8.0, g->len * std::max (0.0, rate - 1.0) + 8.0 + rng.uni() * 0.5 * sr);
            g->norm = 0.5 / inPeak;
            if (high) g->f.highpass (sr, filterHz, 0.7); else g->f.lowpass (sr, filterHz, 0.7);
            return g;
        }
        void tone (double f, double decay, double amp, double delayS, bool noise, int dest, double glide = 0.0)
        {
            Tone* t = nullptr;
            for (auto& q : tones) if (! q.on) { t = &q; break; }
            if (t == nullptr) return;
            t->on = true; t->n = 0; t->wait = (int) (delayS * sr); t->f = f; t->decay = decay; t->amp = amp; t->noise = noise; t->dest = dest; t->ph = 0.0; t->glide = glide;
            if (noise) t->bp.bandpass (sr, f, 1.0);
        }

        // caught: your track sucked backwards into a slam, then silence
        void startScare()
        {
            if (scareT >= 0 || silenceT > 0) return;
            scareT = 0;
            sinceScare = 0;
        }
        void scareStep()
        {
            const int t = scareT++;
            const int hit = (int) (0.7 * sr);
            const double L = std::max (0.15, scare) * 1.2;
            if (t == 0)
            {
                grain (-1.0, 0.7, 0.6 * L, 9000.0, 2, 0.0, 0, 0.0);   // backwards, swelling
                tone (300.0, 0.4, 0.25 * L, 0.3, true, 0);       // a rising rush
            }
            if (t == hit)
            {
                grain (0.5, 0.5, 1.0 * L, 1500.0, 1, 0.0, 0, 6.0);
                grain (2.0, 0.3, 0.6 * L, 9000.0, 1, 0.0, 0, 3.0);
                tone (42.0, 0.8, 1.0 * L, 0.0, false, 0);
                tone (1500.0, 0.25, 0.7 * L, 0.0, true, 0);
            }
            if (t == hit + (int) (0.15 * sr)) silenceT = (int) (1.4 * sr);
            if (t > hit + (int) (1.6 * sr)) { scareT = -1; dist = 1.0; ++huntIndex; planned = false; crawlDist = 1.0; }
        }

        //======================================================================
        double sr = 48000.0, bpm = 120.0, ppqNow = 0.0;
        sk::Rng rng;
        unsigned int seed = 1;
        std::array<float, kNumParams> last {};
        bool dirty = true, breathWrap = false, hostPlaying = false, hide = false, lastScareParam = false, planned = false, scareFired = false;
        int ctl = 0, maze = 1, cycle = 0, huntIndex = 0, steps = 0, hunts = 0;
        bool crawl = true;
        double timeS = 0.0, crawlHeard = -10.0, crawlDist = 1.0, fightLv = 0.6;
        double dread = 0.5, dark = 0.6, scare = 0.5, entLv = 0.7, heartLv = 0.6, mix = 0.8, outGain = 1;
        Plan plan;
        double huntT = 0, dist = 1, entAz = 3.0, entDistG = 0.1, entAmp = 0.3, duckNow = 1, sagMix = 0, wowPh = 0, silGain = 1;
        double breathPh = 0, breathPeriod = 3.6, breathLow = 0, stepAcc = 0, heartPh = 0, heartBpm = 62, tinPh = 0, tinPh2 = 0, inPeak = 0.1, lvl = 0;
        long long sinceBeat = 1 << 20, sinceScare = 1 << 26;
        int scareT = -1, silenceT = 0;

        sk::Ring inRing;
        std::array<sk::Ring, 2> echo, sagRing;
        std::array<double, 2> echoD { 2000, 4000 };
        std::array<sk::Shifter, 2> sag;
        std::array<sk::Biquad, 4> lp, hp;
        sk::Biquad breathBp;
        sk::Lp1 breathLp, entAir;
        sk::Env peakEnv;
        std::array<Grain, 24> grains;
        std::array<Tone, 48> tones;
        sk::Pan entPan, centre, fightPan;
        sk::BinObj obj;
        sk::Fdn8 reverb, entVerb;
        sk::Spatial spatial;
        sk::Bus bus;
        sk::Limiter limiter;
    };
}
