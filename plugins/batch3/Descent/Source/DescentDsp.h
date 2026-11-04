#pragma once

// Descent DSP: the chain you build on the way down.
//
// Six slots, played in order (slot 1 first), then the audition slot (a
// reward you are listening to before you take it). Each slot can hold any
// rite: drive, time, motion, space, pitch, filter, dynamics, or one of the
// heroes' "blessings" (curses). The sound-changing relics bend the rites
// (Profane Bell, Drummer's Skull, Blood Moon, Iron Lung, Black Sigil, Choir
// of Bones, Black Candle). Then Tone, Width, Mix, Output and the ceiling.
// Synced rites follow the host's tempo and position, and keep time on
// their own (at the last tempo) while the transport is stopped.
//
// 2.0: in a fight the enemy's curse (DescentCurse.h) goes on your track
// BEFORE the chain, and the Ear (DescentEar.h) compares the clean input with
// the chain's output (after Mix, before Tone, Width and Output) to score how
// well you undo it. With Quiet Fights (or Curse Level below 100%) the full
// curse goes only on a hidden copy through a second chain that the Ear
// listens to; you hear the gentler (or no) curse. Offline renders never get
// a curse or an invoke: a bounce is the chain you built. Rites have levels:
// II widens the effect, III adds a second voice. Invoking a slot boosts it
// for a bar with its family's gesture (an echo throw, a reverse swell, a
// filter sweep...). The game drives all of it with event().

#include "SkDsp.h"
#include "SkSpatial.h"
#include "DescentParams.h"
#include "DescentEar.h"
#include "DescentCurse.h"
#include <array>

namespace dsc
{
    // The processor tells the engine it is rendering offline (thread-local:
    // set on the audio thread right before each block, read in setTransport).
    inline bool& offlineHint() { static thread_local bool v = false; return v; }

    // Events from the game (Dsp::event (type, a, b, c)), posted by the editor.
    enum DspEvent
    {
        evAlive = 1,   // a: 1 a fight is on, 0 none. Send it every UI tick; without it for a second the curses leave
        evCurse,       // a: curse, b: depth 0..1, c: variant (CurseVariant)
        evIntent,      // a: next bar's curse mask, b: its multiplier, c: its move (echoed in the View)
        evInvoke,      // a: slot, b: strength (1, 2 = Perfect), c: length in beats
        evUnravel,     // a: slot, b: beats (the slot falls silent)
        evCleanse,     // the enemy died: curses wash out with a flourish
        evSurge,       // a: strength 1..3, lands on the next beat
        evStatus,      // a: your blood 0..1, b: the enemy's 0..1, c: Resolve pips (echoed in the View)
        evFightSeed,   // a: seed & 0xffff, b: seed >> 16 (the curse's own randomness for this fight)
        evFightEnd,    // curses off now (a fight left without a death: fled, died, sandbox)
    };

    class Dsp
    {
    public:
        static constexpr int NU = kSlots + 1;

        struct View
        {
            float bpm = 120, beats = 0, inLevel = 0, outLevel = 0;
            bool playing = false;
            std::array<float, NU> slotLevel {};
            // ---- 2.0 ----
            bool offline = false;            // the host is rendering: no curses, fights pause
            bool fight = false;              // a fight is on (curses and invokes are live)
            bool quiet = false;              // Quiet Fights (or Curse Level < 100%): the Ear scores a hidden copy
            float curseLevel = 1.0f;         // the heard curse's depth scale
            EarReading ear;                  // the last beat's verdict (feed it to Run::fightBeat once per new ear.count)
            std::array<float, kEarBands> specClean {}, specOut {};    // octave bands from 40 Hz, dB (fast)
            std::array<float, kShares> shareClean {}, shareOut {};    // low, low-mid, mid, presence, air (0..1, per beat)
            float crestClean = 0, crestOut = 0, widthClean = -30, widthOut = -30, loudClean = -100, loudOut = -100;
            float holesClean = 0, holesOut = 0;   // share of the last bar's 1/16 steps that are holes
            std::array<float, kNumCurses> curseDepth {};   // what the Ear's copy is cursed with now (0..1)
            float leakage = 0;               // the curses now on, depth-weighted leak (0 cured, 1 untouched)
            std::array<float, NU> invoke {}; // invoke boost now, per slot (0..2)
            int unravelMask = 0;             // slots silenced by the Archmage
            // echoed from the game (evIntent, evStatus)
            int intentMove = 0, intentMask = 0; float intentMul = 0;
            float hp = 0, enemyHp = 0; int resolve = 0;
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            for (auto& u : units) u.prepare (sr);
            for (auto& u : units2) u.prepare (sr);
            curseA.prepare (sr); curseH.prepare (sr);
            ear.prepare (sr);
            limiter.prepare (sr);
            spatial.prepare (sr);
            inFast.set (sr, 0.001, 0.05);
            inSlow.set (sr, 0.02, 0.25);
            glueEnv.set (sr, 0.01, 0.15);
            glueEnv2.set (sr, 0.01, 0.15);
            reset();
        }

        void reset()
        {
            for (auto& u : units) u.reset();
            for (auto& u : units2) u.reset();
            curseA.reset(); curseH.reset();
            ear.reset();
            fight = false; aliveLeft = 0;
            limiter.reset();
            for (auto& f : tiltLo) f.reset();
            for (auto& f : tiltHi) f.reset();
            dirty = true;
        }

        int getLatencySamples() const { return limiter.latency(); }
        void setOutput (sk::OutMode m, double lfe) { spatial.setLfe (lfe); if (m != spatial.mode()) { spatial.setMode (m); placeDirty = true; } }
        void regenerate (unsigned int s) { rng.seed (s); }
        void command (int) {}

        void setTransport (double bpmNow, double ppq, bool isPlaying)
        {
            bpm = std::max (30.0, std::min (300.0, bpmNow));
            if (isPlaying) pos = ppq;   // locked to the song
            playing = isPlaying;
            setOffline (offlineHint());
        }
        // an offline render or bounce: no curses, no invokes (tests call this directly)
        void setOffline (bool o)
        {
            if (o && ! offline) { curseA.reset(); curseH.reset(); for (auto& b : boost) b = Boost(); boostDirty = true; }
            offline = o;
        }

        //======================================================================
        // The game's events (message thread -> audio thread, in order)
        void event (int type, float a, float b, float c)
        {
            switch (type)
            {
                case evAlive:
                    aliveLeft = (long) (sr * 1.0);
                    if (a > 0.5f) fight = true;
                    else if (fight) { fight = false; curseA.allOff(); curseH.allOff(); clearBoosts(); }
                    break;
                case evCurse:
                {
                    const int cu = (int) std::lround (a);
                    curseA.setTarget (cu, b, (int) std::lround (c)); curseH.setTarget (cu, b, (int) std::lround (c));
                    if (cu >= 0 && cu < kNumCurses) curseTarget[(size_t) cu] = sk::clampd (b, 0.0, 1.0);
                    break;
                }
                case evIntent: vIntentMask = (int) std::lround (a); vIntentMul = b; vIntentMove = (int) std::lround (c); break;
                case evInvoke:
                {
                    const int s = (int) std::lround (a);
                    if (s < 0 || s >= NU || ! fight || offline) break;
                    auto& bo = boost[(size_t) s];
                    bo.on = true; bo.start = pos; bo.len = std::max (0.5, (double) c > 0.0 ? (double) c : 4.0); bo.strength = sk::clampd (b, 0.0, 2.0);
                    boostDirty = true;
                    break;
                }
                case evUnravel:
                {
                    const int s = (int) std::lround (a);
                    if (s < 0 || s >= NU) break;
                    unravelUntil[(size_t) s] = pos + std::max (0.5, (double) b);
                    break;
                }
                case evCleanse: curseA.cleanse(); curseH.cleanse(); for (auto& t : curseTarget) t = 0.0; clearBoosts(); unravelUntil.fill (0.0); break;
                case evSurge: curseA.surge (a); curseH.surge (a); break;
                case evStatus: vHp = a; vEnemyHp = b; vResolve = (int) std::lround (c); break;
                case evFightSeed:
                {
                    const uint32_t sd = (uint32_t) std::lround (a) | ((uint32_t) std::lround (b) << 16);
                    curseA.seed (sd); curseH.seed (sd);
                    break;
                }
                case evFightEnd: fight = false; curseA.allOff(); curseH.allOff(); for (auto& t : curseTarget) t = 0.0; clearBoosts(); unravelUntil.fill (0.0); break;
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

            relic.fifthBell = v[pFifthBell] > 0.5f; relic.skull = v[pDrummersSkull] > 0.5f; relic.moon = v[pMoonMirror] > 0.5f;
            relic.lung = v[pIronLung] > 0.5f; relic.sigil = v[pGoldenRatio] > 0.5f; relic.choir = v[pChoirStone] > 0.5f; relic.candle = v[pBlackCandle] > 0.5f;
            const double inten = v[pIntensity] / 100.0;
            for (int s = 0; s < NU; ++s)
            {
                const int t = std::max (0, std::min (kNumModules - 1, (int) std::lround (v[slotType (s)])));
                double a = v[slotAmount (s)] / 100.0 * inten;
                if (s == 0 && relic.sigil) a *= 1.25;
                if (t >= kFirstCurse && relic.candle) a *= 0.5;
                baseType[(size_t) s] = t;
                baseAmt[(size_t) s] = sk::clampd (a, 0.0, 1.3);
                baseLevel[(size_t) s] = 1 + std::max (0, std::min (2, (int) std::lround (v[slotLevel (s)])));
            }
            curseLevel = sk::clampd (v[pCurseLevel] / 100.0, 0.0, 1.0);
            quiet = v[pQuietFights] > 0.5f;
            configureAll();
            mix = v[pMix] / 100.0;
            width = v[pWidth] / 100.0;
            const double tilt = v[pTone] / 100.0 * 6.0;
            for (auto& f : tiltLo) f.lowShelf (sr, 300.0, -tilt);
            for (auto& f : tiltHi) f.highShelf (sr, 3500.0, tilt);
            toneOn = std::abs (tilt) > 0.01;
            outGain = sk::dbToLin (v[pOutput]);
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));
            dirty = false;
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            // where we are in the song (beats)
            pos += bpm / 60.0 / sr;
            Ctx c;
            c.beat = 60.0 / bpm * sr;
            c.beatPh = pos - std::floor (pos);
            c.barPh = pos / 4.0 - std::floor (pos / 4.0);
            c.pos = pos;
            const double xin = 0.5 * (std::abs (inL) + std::abs (inR));
            const double f = inFast.process (xin), s = inSlow.process (xin);
            trans += ((f > s * 1.4 ? 1.0 : 0.0) - trans) * (f > s * 1.4 ? 0.05 : 0.0004);
            c.trans = trans;
            c.rng = &rng;

            // the game's heartbeat: no word from it for a second and the curses leave
            if (fight && --aliveLeft <= 0) { fight = false; curseA.allOff(); curseH.allOff(); clearBoosts(); }
            const bool live = fight && ! offline;
            if ((ctlTick++ & 63) == 0) updateBoosts (live);

            // ---- the curse (before the chain) ----
            double al = inL, ar = inR;    // the copy the Ear scores (full depth)
            double hl = inL, hr = inR;    // what you hear
            const bool cursing = ! offline && (live || curseA.active());
            const bool split = cursing && (quiet || curseLevel < 0.999);
            if (cursing)
            {
                curseA.setScale (1.0);
                curseA.process (al, ar, pos, c.beat);
                if (! quiet) { curseH.setScale (curseLevel); curseH.process (hl, hr, pos, c.beat); }
                if (! split) { hl = al; hr = ar; }
            }

            // ---- the chain ----
            double l = hl, r = hr;
            runChain (units, l, r, c, true);
            // the Ear hears the chain after Mix, before Tone / Width / Output (those are yours)
            double ol = hl + (l - hl) * mix, orr = hr + (r - hr) * mix;
            if (split)
            {
                // the hidden copy through its own chain
                ol = al; orr = ar;
                runChain (units2, ol, orr, c, false);
                ol = al + (ol - al) * mix;
                orr = ar + (orr - ar) * mix;
            }
            ear.process (inL, inR, al, ar, ol, orr, pos, live && cursing);
            const auto& er = ear.last();
            if (er.count != lastEarCount) { lastEarCount = er.count; leakNow = weightedLeak (er); }

            if (toneOn) { l = tiltHi[0].process (tiltLo[0].process (l)); r = tiltHi[1].process (tiltLo[1].process (r)); }
            if (std::abs (width - 1.0) > 0.001)
            {
                const double m = 0.5 * (l + r), sd = 0.5 * (l - r) * width;
                l = m + sd; r = m - sd;
            }
            // mix against the dry track (in a fight: the cursed track you hear)
            l = hl + (l - hl) * mix;
            r = hr + (r - hr) * mix;
            l *= outGain; r *= outGain;
            if (! std::isfinite (l) || ! std::isfinite (r)) { l = r = 0.0; for (auto& u : units) u.reset(); for (auto& u : units2) u.reset(); curseA.reset(); curseH.reset(); }

            if (placeDirty) { spatial.bed (panL, -1, 1.0, 0.0); spatial.bed (panR, 1, 0.0, 1.0); placeDirty = false; }
            spatial.begin (bus);
            bus.add (l, panL);
            bus.add (r, panR);
            spatial.render (bus, out);
            limiter.process (out, spatial.outputs());
            inLvl = std::max (inLvl * 0.9997, xin);
            outLvl = std::max (outLvl * 0.9997, 0.5 * (std::abs (out[0]) + std::abs (out[1])));
        }

        void fillView (View& v) const
        {
            v.bpm = (float) bpm; v.beats = (float) pos; v.playing = playing;
            v.inLevel = (float) std::min (1.0, inLvl); v.outLevel = (float) std::min (1.0, outLvl);
            for (int k = 0; k < NU; ++k) v.slotLevel[(size_t) k] = (float) std::min (1.0, units[(size_t) k].meter * 4.0);
            v.offline = offline; v.fight = fight && ! offline; v.quiet = quiet || curseLevel < 0.999; v.curseLevel = (float) (quiet ? 0.0 : curseLevel);
            v.ear = ear.last();
            if (! v.fight) v.ear.valid = false;
            for (int b = 0; b < kEarBands; ++b) { v.specClean[(size_t) b] = ear.cleanBandDb (b); v.specOut[(size_t) b] = ear.outBandDb (b); }
            const auto& mc = ear.cleanMetrics(); const auto& mo = ear.outMetrics();
            for (int k = 0; k < kShares; ++k) { v.shareClean[(size_t) k] = (float) mc.share[(size_t) k]; v.shareOut[(size_t) k] = (float) mo.share[(size_t) k]; }
            v.crestClean = (float) mc.crest; v.crestOut = (float) mo.crest; v.widthClean = (float) mc.width; v.widthOut = (float) mo.width;
            v.loudClean = (float) mc.loud; v.loudOut = (float) mo.loud;
            v.holesClean = (float) mc.holes; v.holesOut = (float) mo.holes;
            for (int k = 0; k < kNumCurses; ++k) v.curseDepth[(size_t) k] = (float) curseA.depthOf (k);
            v.leakage = (float) leakNow;
            for (int k = 0; k < NU; ++k) v.invoke[(size_t) k] = (float) boostNow[(size_t) k];
            int um = 0; for (int k = 0; k < NU; ++k) if (pos < unravelUntil[(size_t) k]) um |= 1 << k;
            v.unravelMask = um;
            v.intentMove = vIntentMove; v.intentMask = vIntentMask; v.intentMul = vIntentMul;
            v.hp = vHp; v.enemyHp = vEnemyHp; v.resolve = vResolve;
        }

        // for tests: the Ear and the curse stage
        const Ear& earRef() const { return ear; }
        bool cursingNow() const { return fight && ! offline; }

    private:
        struct Relics { bool fifthBell = false, skull = false, moon = false, lung = false, sigil = false, choir = false, candle = false; };
        struct Ctx { double beat = 24000, beatPh = 0, barPh = 0, pos = 0, trans = 0; sk::Rng* rng = nullptr; };
        struct Boost { bool on = false; double start = 0, len = 4, strength = 1; };

        //======================================================================
        // One slot: holds whatever rite it is given.
        struct Unit
        {
            int type = mEmpty, level = 1;
            double a = 0.0, meter = 0.0, wetG = 1.0, wetTarget = 1.0;

            void prepare (double rate)
            {
                sr = rate;
                for (auto& d : dl) d.init ((int) (3.4 * sr));
                for (auto& d : sh) d.init ((int) (0.25 * sr));
                for (auto& d : sh2) d.init ((int) (0.25 * sr));
                verb.prepare (sr, 2.4, 1234u + (uint32_t) (rate));
                verb.setDiffusion (0.6);
                for (auto& d : v2) d.init ((int) (1.6 * sr));
                vEnvF.set (sr, 0.003, 0.06); vEnvS.set (sr, 0.03, 0.4);
                wetC = 1.0 - std::exp (-1.0 / (0.006 * sr));
                pink[0] = sk::Pink(); pink[1] = sk::Pink();
                fastE.set (sr, 0.001, 0.05); slowE.set (sr, 0.02, 0.2); compE.set (sr, 0.003, 0.12);
                reset();
            }
            void reset()
            {
                for (auto& d : dl) d.clear();
                for (auto& d : sh) d.clear();
                for (auto& d : sh2) d.clear();
                verb.reset();
                for (auto& c : bq) for (auto& b : c) b.reset();
                for (auto& c : ap) for (auto& x : c) x = 0.0;
                for (auto& c : lp) for (auto& x : c) x.s = 0.0;
                ph = ph2 = 0.0; fbk[0] = fbk[1] = 0.0; held[0] = held[1] = 0.0; holdN = 0; gate = 1.0; shimFb = 0.0; meter = 0.0; ctl = 0;
                fastE.v = slowE.v = compE.v = 0.0;
                for (auto& d : v2) d.clear();
                for (auto& b : vb) b.reset();
                for (auto& x : vlp) x.s = 0.0;
                for (auto& x : wap) x = 0.0;
                vEnvF.v = vEnvS.v = 0.0; vph = 0.0; vctl = 0;
            }

            void configure (int t, double amount, int lvl, const Relics& rel, double rate)
            {
                if (t != type) { type = t; reset(); }
                level = std::max (1, std::min (3, lvl));
                fam = familyOf (type);
                // level II reaches further on the rites that shape (drive, filter, dynamics)
                a = amount * (level >= 2 && (fam == famDrive || fam == famFilter || fam == famDynamics) ? 1.15 : 1.0);
                a = std::min (1.3, a);
                if (fam == famTime || fam == famSpace) { vs[0].setWindow (0.05 * rate); vs[0].setCents (1200.0); vs[1].setWindow (0.05 * rate); vs[1].setCents (1200.0); }
                if (fam == famPitch) { vs[0].setWindow (0.035 * rate); vs[0].setCents (14.0); vs[1].setWindow (0.037 * rate); vs[1].setCents (-14.0); }
                if (fam == famDrive) for (auto& x : vlp) x.c = sk::lpCoef (4500.0, rate);
                if (fam == famSpace) for (auto& x : vlp) x.c = sk::lpCoef (3200.0, rate);
                moon = rel.moon; bell = rel.fifthBell; skull = rel.skull; choir = rel.choir;
                sr = rate;
                switch (type)
                {
                    case mRottingFuzz: for (auto& c : bq) c[0].lowpass (sr, 5200.0, 0.7); break;
                    case mFever: for (auto& c : bq) c[0].highpass (sr, 3000.0, 0.7); break;
                    case mDamnedEcho: for (auto& c : lp) c[0].c = sk::lpCoef (5000.0, sr); for (auto& p : ps) { p.setWindow (0.05 * sr); p.setCents (700.0); } break;
                    case mGraveEcho: for (auto& c : lp) c[0].c = sk::lpCoef (2200.0, sr); for (auto& p : ps) { p.setWindow (0.05 * sr); p.setCents (700.0); } break;
                    case mChainSlap: for (auto& c : lp) c[0].c = sk::lpCoef (6000.0, sr); for (auto& p : ps) { p.setWindow (0.05 * sr); p.setCents (700.0); } break;
                    case mBlackCathedral: verb.set (2.2, 1.8 + 5.0 * a, 6500.0, 0.8); break;
                    case mCrypt: verb.set (0.6, 0.5 + 1.4 * a, 2800.0, 0.5); break;
                    case mFallenChoir: verb.set (1.8, 2.0 + 4.0 * a, 7000.0, 0.6); ps[0].setWindow (0.08 * sr); ps[0].setCents (choir ? 1900.0 : 1200.0); break;
                    case mDemonVoice: for (auto& p : ps) { p.setWindow (0.06 * sr); p.setCents (-1200.0); } break;
                    case mImpVoice: for (auto& p : ps) { p.setWindow (0.04 * sr); p.setCents (1200.0); } break;
                    case mUnholyFifth: for (auto& p : ps) { p.setWindow (0.05 * sr); p.setCents (700.0); } break;
                    case mPossession: ps[0].setWindow (0.03 * sr); ps[1].setWindow (0.031 * sr); ps[0].setCents (6.0 + 20.0 * a); ps[1].setCents (-6.0 - 20.0 * a); break;
                    case mBloodletting: for (auto& c : bq) { c[0].highpass (sr, 20.0 * std::pow (2.0, 5.1 * std::min (1.0, a)), 0.7); c[1] = c[0]; } break;
                    case mBurialShroud: for (auto& c : bq) { c[0].lowpass (sr, 18000.0 * std::pow (0.05, std::min (1.0, a)), 0.7); c[1] = c[0]; } break;
                    case mMud: for (auto& c : bq) { c[0].peaking (sr, 280.0, 0.9, 3.0 + 9.0 * a); c[1].highShelf (sr, 5000.0, -6.0 * a); } break;
                    case mInfernalBells: break;
                    default: break;
                }
            }

            inline double lfoRate (double freeHz, double syncBeats, const Ctx& c) const
            {
                // Blood Moon: locked to the beat (cycles per sample)
                return moon ? 1.0 / (syncBeats * c.beat) : freeHz / sr;
            }

            // the rite, then its level: II widens what it adds, III adds a second voice
            inline void processFull (double& l, double& r, const Ctx& c, const Relics& rel)
            {
                const double bl = l, br = r;
                process (l, r, c, rel);
                if (level >= 2 && fam != famCurse) secondVoice (bl, br, l, r, c);
                wetG += (wetTarget - wetG) * wetC;
                if (wetG < 0.9999) { l = bl + (l - bl) * wetG; r = br + (r - br) * wetG; }
            }

            inline void secondVoice (double bl, double br, double& l, double& r, const Ctx& c)
            {
                const double A = std::min (1.0, a);
                // II: what the rite adds spreads wider (rites that add something: time, motion, space, pitch)
                if (fam == famTime || fam == famMotion || fam == famSpace || fam == famPitch)
                {
                    const double dl = l - bl, dr = r - br;
                    const double dm = 0.5 * (dl + dr), ds = 0.5 * (dl - dr);
                    double x = dm;
                    for (int k = 0; k < 2; ++k) { const double y = -0.6 * x + wap[k]; wap[k] = x + 0.6 * y; x = y; }
                    const double ds2 = ds * 1.3 + x * 0.35;
                    l = bl + dm + ds2; r = br + dm - ds2;
                }
                if (level < 3) return;
                switch (fam)
                {
                    case famDrive:   // a tape-saturated parallel
                    {
                        const double xl = vlp[0].process (bl), xr = vlp[1].process (br);
                        l += std::tanh (xl * (2.0 + 3.0 * A)) * 0.3 * A; r += std::tanh (xr * (2.0 + 3.0 * A)) * 0.3 * A;
                        break;
                    }
                    case famTime:    // a pitched ghost repeat, half a beat behind
                    {
                        v2[0].push (l - bl); v2[1].push (r - br);
                        const double d = std::min (0.5 * c.beat, 1.4 * sr);
                        const double gl = vs[0].process (v2[1], d), gr = vs[1].process (v2[0], d + 0.012 * sr);
                        l += gl * (0.22 + 0.15 * A); r += gr * (0.22 + 0.15 * A);
                        break;
                    }
                    case famMotion:  // a second voice moving against the first
                    {
                        vph += 0.43 / sr; if (vph >= 1.0) vph -= 1.0;
                        v2[0].push (l); v2[1].push (r);
                        const double d = (0.009 + 0.004 * sk::sin01 (vph)) * sr;
                        const double cl = v2[1].read (d), cr = v2[0].read (d * 1.07);
                        l = l * 0.85 + cl * 0.28 * (0.5 + A); r = r * 0.85 + cr * 0.28 * (0.5 + A);
                        break;
                    }
                    case famSpace:   // a ghost tail an eighth behind, crossed over and darkened
                    {
                        v2[0].push (l - bl); v2[1].push (r - br);
                        const double d = std::min (0.5 * c.beat, 1.4 * sr);
                        l += vlp[0].process (v2[1].read (d)) * 0.4 * (0.4 + A);
                        r += vlp[1].process (v2[0].read (d)) * 0.4 * (0.4 + A);
                        break;
                    }
                    case famPitch:   // a detuned choir
                    {
                        v2[0].push (l); v2[1].push (r);
                        const double ql = vs[0].process (v2[0], 0.0), qr = vs[1].process (v2[1], 0.0);
                        l = l * 0.85 + ql * 0.4; r = r * 0.85 + qr * 0.4;
                        break;
                    }
                    case famFilter:  // a second resonance sweeping the bar
                    {
                        if ((vctl++ & 31) == 0)
                        {
                            const double fc = 500.0 * std::pow (2.0, 3.0 * (0.5 + 0.5 * std::sin (sk::twoPi * c.barPh)));
                            vb[0].bandpass (sr, fc, 4.0); const double z1 = vb[1].z1, z2 = vb[1].z2; vb[1] = vb[0]; vb[1].z1 = z1; vb[1].z2 = z2;
                        }
                        l += vb[0].process (l) * 0.35 * (0.5 + A); r += vb[1].process (r) * 0.35 * (0.5 + A);
                        break;
                    }
                    case famDynamics:   // a crushed parallel voice
                    {
                        const double x = std::max (std::abs (bl), std::abs (br));
                        const double f = vEnvF.process (x), s = vEnvS.process (x);
                        const double g = std::min (6.0, (s * 0.6 + 1.0e-4) / (f + 1.0e-4) * 1.8);
                        l += std::tanh (bl * g) * 0.25 * A; r += std::tanh (br * g) * 0.25 * A;
                        break;
                    }
                    default: break;
                }
            }

            inline void process (double& l, double& r, const Ctx& c, const Relics&)
            {
                const double A = std::min (1.3, a);
                switch (type)
                {
                    // ---------------- drive ----------------
                    case mEmberPact: case mBoneCrusher: case mTwistedFold: case mRottingFuzz: case mFever:
                    {
                        double k = A;
                        if (skull) k *= 0.45 + 1.0 * c.trans;   // follows your track's hits
                        drive (l, r, k);
                        break;
                    }
                    // ---------------- time ----------------
                    case mDamnedEcho:
                    {
                        const double d = 0.75 * c.beat;
                        double el = lp[0][0].process (dl[1].read (d)), er = lp[1][0].process (dl[0].read (d));
                        const double fb = std::min (0.78, 0.25 + 0.4 * A);
                        dl[0].push (l + el * fb);
                        dl[1].push (r + er * fb);
                        if (bell) { sh[0].push (el); sh[1].push (er); el = el * 0.35 + ps[0].process (sh[0], 0.0) * 1.0; er = er * 0.35 + ps[1].process (sh[1], 0.0) * 1.0; }
                        const double m = 0.22 + 0.3 * std::min (1.0, A);
                        l += el * m; r += er * m;
                        break;
                    }
                    case mGraveEcho:
                    {
                        ph += 0.55 / sr; if (ph >= 1.0) ph -= 1.0;
                        const double d = c.beat + 0.0025 * sr * sk::sin01 (ph);
                        double el = lp[0][0].process (dl[0].read (d)), er = lp[1][0].process (dl[1].read (d * 1.003));
                        const double fb = std::min (0.75, 0.3 + 0.35 * A);
                        dl[0].push (std::tanh ((l + el * fb) * 1.2) / 1.2);
                        dl[1].push (std::tanh ((r + er * fb) * 1.2) / 1.2);
                        if (bell) { sh[0].push (el); sh[1].push (er); el = el * 0.35 + ps[0].process (sh[0], 0.0); er = er * 0.35 + ps[1].process (sh[1], 0.0); }
                        const double m = 0.25 + 0.3 * std::min (1.0, A);
                        l += el * m; r += er * m;
                        break;
                    }
                    case mChainSlap:
                    {
                        const double d = 0.09 * sr;
                        double el = lp[0][0].process (dl[0].read (d)), er = lp[1][0].process (dl[1].read (d * 1.08));
                        dl[0].push (l + el * 0.12); dl[1].push (r + er * 0.12);
                        if (bell) { sh[0].push (el); sh[1].push (er); el = el * 0.35 + ps[0].process (sh[0], 0.0); er = er * 0.35 + ps[1].process (sh[1], 0.0); }
                        const double m = 0.3 + 0.4 * A;
                        l += el * m; r += er * m;
                        break;
                    }
                    case mDeathRattle:
                    {
                        const double sixteenth = c.pos * 4.0;
                        const int st = (int) std::fmod (sixteenth, 16.0);
                        const double p16 = sixteenth - std::floor (sixteenth);
                        static const bool pat[16] = { 1, 1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 1, 0, 1, 1, 0 };
                        const double duty = 1.0 - 0.5 * std::min (1.0, A);
                        const double g = (pat[st] || A < 0.35) ? (p16 < duty ? 1.0 : 0.0) : std::max (0.0, 1.0 - A);
                        gate += (g - gate) * 0.02;
                        l *= gate; r *= gate;
                        break;
                    }
                    case mBackwardPrayer:
                    {
                        dl[0].push (l); dl[1].push (r);
                        const double win = c.beat;
                        const double phs = c.beatPh;
                        const double d = 2.0 * phs * win + 4.0;
                        const double w = std::sin (sk::pi * phs);
                        const double m = 0.35 + 0.45 * A;
                        l += dl[0].read (d) * w * m; r += dl[1].read (d) * w * m;
                        break;
                    }
                    // ---------------- motion ----------------
                    case mShudder:
                    {
                        const double t = std::fmod (c.pos * 2.0, 1.0);   // the 8ths
                        const double g = 1.0 - std::min (0.95, A * 0.85) * (0.5 + 0.5 * sk::sin01 (t));
                        l *= g; r *= g;
                        break;
                    }
                    case mWhispers:
                    {
                        const double t = std::fmod (c.pos * 0.5, 1.0);   // across and back every two beats
                        const double p = sk::sin01 (t) * std::min (1.0, A);
                        double gl, gr; sk::panGains (p, gl, gr);
                        const double m = 0.5 * (l + r), sd = 0.5 * (l - r);
                        l = (m + sd) * gl; r = (m - sd) * gr;
                        break;
                    }
                    case mSeasick:
                    {
                        ph += lfoRate (5.0, 0.25, c); if (ph >= 1.0) ph -= 1.0;
                        sh[0].push (l); sh[1].push (r);
                        const double d = 0.005 * sr + 0.0035 * sr * std::min (1.0, A) * (1.0 + sk::sin01 (ph));
                        const double wl = sh[0].read (d), wr = sh[1].read (d);
                        const double m = std::min (1.0, 0.5 + 0.5 * A);
                        l += (wl - l) * m; r += (wr - r) * m;
                        break;
                    }
                    case mWraithWind:
                    {
                        ph += lfoRate (0.18, 8.0, c); if (ph >= 1.0) ph -= 1.0;
                        const double d = 0.001 * sr + 0.006 * sr * (0.5 + 0.5 * sk::sin01 (ph));
                        const double fl = sh[0].read (d), fr = sh[1].read (d * 1.02);
                        const double fb = std::min (0.85, 0.3 + 0.45 * A);
                        sh[0].push (l + fl * fb); sh[1].push (r + fr * fb);
                        const double m = 0.35 + 0.25 * std::min (1.0, A);
                        l = l * (1.0 - m) + fl * m * 1.3; r = r * (1.0 - m) + fr * m * 1.3;
                        break;
                    }
                    case mPhantasm:
                    {
                        ph += lfoRate (0.35, 4.0, c); if (ph >= 1.0) ph -= 1.0;
                        const double fc = 250.0 * std::pow (12.0, 0.5 + 0.5 * sk::sin01 (ph));
                        const double t = std::tan (sk::pi * std::min (fc, sr * 0.45) / sr);
                        const double coef = (t - 1.0) / (t + 1.0);
                        const double fb = std::min (0.8, 0.2 + 0.45 * A);
                        for (int ch = 0; ch < 2; ++ch)
                        {
                            double x = (ch == 0 ? l : r) + fbk[ch] * fb;
                            for (int k = 0; k < 4; ++k) { const double y = coef * x + ap[ch][k]; ap[ch][k] = x - coef * y; x = y; }
                            fbk[ch] = x;
                            const double m = 0.5 * std::min (1.0, A * 1.5);
                            (ch == 0 ? l : r) = (ch == 0 ? l : r) * (1.0 - m * 0.5) + x * m;
                        }
                        break;
                    }
                    // ---------------- space ----------------
                    case mBlackCathedral: case mCrypt:
                    {
                        double vl, vr;
                        verb.process ((l + r) * 0.5, vl, vr);
                        const double m = (type == mCrypt ? 0.2 : 0.15) + 0.45 * A;
                        l += vl * m; r += vr * m;
                        break;
                    }
                    case mFallenChoir:
                    {
                        double in = (l + r) * 0.5;
                        sh[0].push (shimFb);
                        in += ps[0].process (sh[0], 0.0) * 0.6 * std::min (1.0, A);
                        double vl, vr;
                        verb.process (in, vl, vr);
                        shimFb = (vl + vr) * 0.5;
                        const double m = 0.18 + 0.4 * A;
                        l += vl * m; r += vr * m;
                        break;
                    }
                    case mTwinSouls:
                    {
                        ph += lfoRate (0.6, 2.0, c); if (ph >= 1.0) ph -= 1.0;
                        sh[0].push (l); sh[1].push (r);
                        const double dep = 0.004 * sr * std::min (1.0, A);
                        const double cl = sh[0].read (0.012 * sr + dep * (1.0 + sk::sin01 (ph)));
                        const double cr = sh[1].read (0.014 * sr + dep * (1.0 + sk::sin01 (ph + 0.25)));
                        l = l * 0.75 + cl * 0.55; r = r * 0.75 + cr * 0.55;
                        break;
                    }
                    case mTheVoid:
                    {
                        const double w = std::min (1.0, A);
                        sh[0].push (r);
                        const double hr = sh[0].read (0.004 * sr + 0.012 * sr * w);
                        const double mid = (l + r) * 0.5, side = (l - r) * 0.5 * (1.0 + 1.2 * w);
                        l = mid + side; r = (mid - side) * (1.0 - 0.5 * w) + hr * 0.5 * w;
                        break;
                    }
                    // ---------------- pitch ----------------
                    case mDemonVoice: case mImpVoice: case mUnholyFifth:
                    {
                        sh[0].push (l); sh[1].push (r);
                        const double pl = ps[0].process (sh[0], 0.0) * 1.5, pr = ps[1].process (sh[1], 0.0) * 1.5;
                        if (type == mUnholyFifth) { const double m = 0.3 + 0.5 * std::min (1.0, A); l += pl * m; r += pr * m; l *= 0.8; r *= 0.8; }
                        else { const double m = 0.45 + 0.55 * std::min (1.0, A); l += (pl - l) * m; r += (pr - r) * m; }
                        break;
                    }
                    case mPossession:
                    {
                        sh[0].push (l); sh[1].push (r);
                        const double pl = ps[0].process (sh[0], 0.0) * 1.5, pr = ps[1].process (sh[1], 0.0) * 1.5;
                        l = l * 0.7 + pl * 0.45; r = r * 0.7 + pr * 0.45;
                        break;
                    }
                    case mInfernalBells:
                    {
                        ph += 80.0 * std::pow (2.0, 4.0 * std::min (1.0, A)) / sr; if (ph >= 1.0) ph -= 1.0;
                        const double cm = sk::sin01 (ph) * 1.4, m = 0.3 + 0.45 * std::min (1.0, A);
                        l += (l * cm - l) * m; r += (r * cm - r) * m;
                        break;
                    }
                    // ---------------- filter ----------------
                    case mBloodletting: case mBurialShroud:
                        l = bq[0][1].process (bq[0][0].process (l)); r = bq[1][1].process (bq[1][0].process (r));
                        break;
                    case mRitualSweep:
                    {
                        if ((ctl++ & 31) == 0)
                        {
                            const double lfo = moon ? 0.5 - 0.5 * std::cos (sk::twoPi * c.barPh) : 0.5 - 0.5 * sk::sin01 (ph);
                            const double fc = 9000.0 * std::pow (0.04, std::min (1.0, A) * lfo);
                            for (auto& ch : bq) ch[0].lowpass (sr, fc, 1.0 + 4.0 * std::min (1.0, A));
                        }
                        if (! moon) { ph += 0.25 / sr; if (ph >= 1.0) ph -= 1.0; }
                        l = bq[0][0].process (l) * 0.8; r = bq[1][0].process (r) * 0.8;
                        break;
                    }
                    case mTongues:
                    {
                        if ((ctl++ & 31) == 0)
                        {
                            static const double f1[5] = { 800, 400, 300, 500, 330 }, f2[5] = { 1150, 2000, 2300, 900, 750 };
                            const double v = moon ? std::fmod (c.pos, 5.0) : std::fmod (ph * 5.0, 5.0);
                            const int i = (int) v, j = (i + 1) % 5;
                            const double f = v - i;
                            for (auto& ch : bq) { ch[0].bandpass (sr, f1[i] + (f1[j] - f1[i]) * f, 6.0); ch[1].bandpass (sr, f2[i] + (f2[j] - f2[i]) * f, 8.0); }
                        }
                        if (! moon) { ph += 0.3 / sr; if (ph >= 1.0) ph -= 1.0; }
                        const double m = 0.3 + 0.6 * std::min (1.0, A);
                        const double vl = (bq[0][0].process (l) + bq[0][1].process (l) * 0.7) * 4.0;
                        const double vr = (bq[1][0].process (r) + bq[1][1].process (r) * 0.7) * 4.0;
                        l += (vl - l) * m; r += (vr - r) * m;
                        break;
                    }
                    case mIronMaiden:
                    {
                        const double hz = 110.0 * std::pow (2.0, 2.0 * std::min (1.0, A));
                        const double d = sr / hz;
                        const double cl = sh[0].read (d), cr = sh[1].read (d * 1.01);
                        const double fb = std::min (0.9, 0.55 + 0.3 * A);
                        sh[0].push (l + cl * fb); sh[1].push (r + cr * fb);
                        l = l * 0.6 + cl * 0.45; r = r * 0.6 + cr * 0.45;
                        break;
                    }
                    // ---------------- dynamics ----------------
                    case mStrangle: case mSquash:
                    {
                        const bool sq = type == mSquash;
                        const double e = compE.process (std::max (std::abs (l), std::abs (r)));
                        const double db = 20.0 * std::log10 (e + 1.0e-9);
                        const double thr = sq ? -26.0 : -8.0 - 22.0 * std::min (1.0, A);
                        const double ratio = sq ? 20.0 : 4.0 + 6.0 * std::min (1.0, A);
                        const double over = std::max (0.0, db - thr);
                        const double makeup = sq ? 10.0 * A : 0.45 * -thr * (1.0 - 1.0 / ratio);
                        const double g = sk::dbToLin (-over * (1.0 - 1.0 / ratio) + makeup);
                        l *= g; r *= g;
                        if (sq) { l = std::tanh (l * 1.5) / 1.2; r = std::tanh (r * 1.5) / 1.2; }
                        break;
                    }
                    case mHeartbeat:
                    {
                        const double depth = std::min (0.92, 0.3 + 0.55 * A);
                        const double g = 1.0 - depth * std::min (1.0, c.beatPh * 60.0) * std::exp (-c.beatPh * 5.0);   // ducks just after each beat, then breathes back
                        l *= g; r *= g;
                        break;
                    }
                    case mBoneSnap:
                    {
                        const double x = std::max (std::abs (l), std::abs (r));
                        const double f = fastE.process (x), s = slowE.process (x);
                        const double boost = 1.0 + std::min (3.0, A * 3.0 * std::max (0.0, f - s) / (s + 1.0e-4));
                        l = sk::sat (l * boost); r = sk::sat (r * boost);
                        break;
                    }
                    // ---------------- the heroes' blessings ----------------
                    case mHiss:
                    {
                        const double n = sk::dbToLin (-56.0 + 22.0 * std::min (1.0, A));
                        l += pink[0].process (c.rng->bip()) * n; r += pink[1].process (c.rng->bip()) * n;
                        break;
                    }
                    case mWow:
                    {
                        ph += 0.35 / sr; if (ph >= 1.0) ph -= 1.0;
                        sh[0].push (l); sh[1].push (r);
                        const double d = 0.004 * sr + (0.002 + 0.006 * std::min (1.0, A)) * sr * (1.0 + sk::sin01 (ph));
                        l = sh[0].read (d); r = sh[1].read (d);
                        break;
                    }
                    case mMud:
                        l = bq[0][1].process (bq[0][0].process (l)) * 0.8; r = bq[1][1].process (bq[1][0].process (r)) * 0.8;
                        break;
                    case mCrackle:
                    {
                        if (c.rng->chance (0.0003 * (0.5 + A))) { held[0] = c.rng->bip() * 0.06 * A; held[1] = held[0] * c.rng->range (0.4, 1.0); holdN = 3 + (int) (c.rng->uni() * 20); }
                        if (holdN > 0) { --holdN; l += held[0]; r += held[1]; held[0] *= 0.7; held[1] *= 0.7; }
                        break;
                    }
                    default: break;
                }
            }

            // the five drives, by type (k: 0..1.3)
            inline void drive (double& l, double& r, double k)
            {
                switch (type)
                {
                    case mEmberPact:
                    {
                        const double g = 1.0 + 8.0 * k, n = 1.0 / std::tanh (std::min (3.0, g * 0.5));
                        const double m = 0.4 + 0.5 * std::min (1.0, k), comp = sk::dbToLin (-7.0 * std::min (1.0, k));
                        l += (std::tanh (l * g) * n * 0.5 - l) * m; r += (std::tanh (r * g) * n * 0.5 - r) * m;
                        l *= comp; r *= comp;
                        break;
                    }
                    case mRottingFuzz:
                    {
                        const double g = 1.0 + 25.0 * k;
                        auto fz = [g, k] (double x) { const double y = x * g + 0.12 * k; return (y > 0.6 ? 0.6 : (y < -1.0 ? -1.0 : y)) - 0.12 * k * 0.6; };
                        const double m = 0.45 + 0.45 * std::min (1.0, k);
                        const double lv = 0.42 / (1.0 + 1.3 * k);
                        const double yl = bq[0][0].process (fz (l)) * lv, yr = bq[1][0].process (fz (r)) * lv;
                        l += (yl - l) * m; r += (yr - r) * m;
                        break;
                    }
                    case mBoneCrusher:
                    {
                        const double bits = std::pow (2.0, 12.0 - 8.0 * std::min (1.0, k));
                        const int hold = 1 + (int) (std::min (1.0, k) * 7.0);
                        if (++holdN >= hold) { holdN = 0; held[0] = std::round (l * bits) / bits; held[1] = std::round (r * bits) / bits; }
                        const double m = 0.5 + 0.5 * std::min (1.0, k);
                        l += (held[0] - l) * m; r += (held[1] - r) * m;
                        break;
                    }
                    case mTwistedFold:
                    {
                        const double g = (1.0 + 5.0 * k) * sk::pi * 0.5;
                        const double m = 0.3 + 0.6 * std::min (1.0, k);
                        const double lv = 0.5 / (1.0 + 0.9 * k);
                        l += (std::sin (l * g) * lv - l) * m; r += (std::sin (r * g) * lv - r) * m;
                        break;
                    }
                    case mFever:
                    {
                        const double hl = bq[0][0].process (l), hr = bq[1][0].process (r);
                        l += std::tanh (hl * (2.0 + 8.0 * k)) * 0.22 * k; r += std::tanh (hr * (2.0 + 8.0 * k)) * 0.22 * k;
                        break;
                    }
                    default: break;
                }
            }

            double sr = 48000.0;
            std::array<sk::Ring, 2> dl, sh, sh2;
            std::array<sk::Shifter, 2> ps;
            sk::Fdn8 verb;
            std::array<std::array<sk::Biquad, 2>, 2> bq;
            double ap[2][4] = {};
            std::array<std::array<sk::Lp1, 1>, 2> lp;
            std::array<sk::Pink, 2> pink;
            sk::Env fastE, slowE, compE;
            double ph = 0, ph2 = 0, fbk[2] = {}, held[2] = {}, gate = 1, shimFb = 0;
            int holdN = 0, ctl = 0;
            bool moon = false, bell = false, skull = false, choir = false;
            // 2.0: the second voice and the unravel fade
            int fam = famNone, vctl = 0;
            std::array<sk::Ring, 2> v2;
            std::array<sk::Shifter, 2> vs;
            std::array<sk::Biquad, 2> vb;
            std::array<sk::Lp1, 2> vlp;
            double wap[2] = {}, vph = 0.0, wetC = 0.01;
            sk::Env vEnvF, vEnvS;
        };

        //======================================================================
        void runChain (std::array<Unit, NU>& us, double& l, double& r, const Ctx& c, bool meter)
        {
            for (int k = 0; k < NU; ++k)
            {
                auto& u = us[(size_t) k];
                if (u.type == mEmpty || u.a <= 0.0005) continue;
                const double bl = l, br = r;
                u.processFull (l, r, c, relic);
                if (meter) u.meter = std::max (u.meter * 0.9995, std::abs (l - bl) + std::abs (r - br));
            }
            // Iron Lung: a gentle glue at the end
            if (relic.lung)
            {
                auto& env = meter ? glueEnv : glueEnv2;
                const double e = env.process (std::max (std::abs (l), std::abs (r)));
                const double db = 20.0 * std::log10 (e + 1.0e-9);
                const double over = std::max (0.0, db + 14.0);
                const double g = sk::dbToLin (-over * 0.5 + 3.0);
                l *= g; r *= g;
            }
        }

        // the invoke gesture over its bar, by family (0..1)
        static double gesture (int fam, double t)
        {
            t = sk::clampd (t, 0.0, 1.0);
            switch (fam)
            {
                case famDrive:    return std::exp (-3.0 * t);                                    // a punch
                case famTime:     return t < 0.25 ? 1.0 : std::exp (-3.0 * (t - 0.25));          // an echo throw
                case famMotion:   return std::sin (sk::pi * t);
                case famSpace:    return t < 0.9 ? (t / 0.9) * (t / 0.9) : (1.0 - t) / 0.1;    // a reverse swell
                case famPitch:    return std::sqrt (std::sin (sk::pi * t));
                case famFilter:   return 0.5 - 0.5 * std::cos (sk::twoPi * t);                    // a filter sweep
                case famDynamics: return std::min (1.0, std::min (t, 1.0 - t) * 20.0);            // a squeeze
                default:          return 0.0;
            }
        }

        void clearBoosts() { for (auto& b : boost) b = Boost(); boostDirty = true; }

        void updateBoosts (bool live)
        {
            for (int k = 0; k < NU; ++k)
            {
                bool any = boostDirty;
                auto& b = boost[(size_t) k];
                double now = 0.0;
                if (b.on && live)
                {
                    const double t = (pos - b.start) / b.len;
                    if (t >= 1.0 || t < -0.01) b.on = false;
                    else now = b.strength * gesture (familyOf (baseType[(size_t) k]), t);
                }
                if (std::abs (now - boostNow[(size_t) k]) > 1.0e-4) any = true;
                boostNow[(size_t) k] = now;
                if (unravelUntil[(size_t) k] - pos > 64.0) unravelUntil[(size_t) k] = 0.0;   // the song jumped back
                const double wt = pos < unravelUntil[(size_t) k] && live ? 0.0 : 1.0;
                units[(size_t) k].wetTarget = wt; units2[(size_t) k].wetTarget = wt;
                if (any) configureSlot (k);
            }
            boostDirty = false;
        }

        void configureAll() { for (int s = 0; s < NU; ++s) configureSlot (s); }
        void configureSlot (int s)
        {
            {
                const double a = sk::clampd (baseAmt[(size_t) s] + 0.3 * boostNow[(size_t) s], 0.0, 1.3);
                const int t = baseType[(size_t) s];
                const int lv = baseLevel[(size_t) s];
                units[(size_t) s].configure (t, t >= kFirstCurse ? baseAmt[(size_t) s] : a, lv, relic, sr);
                units2[(size_t) s].configure (t, t >= kFirstCurse ? baseAmt[(size_t) s] : a, lv, relic, sr);
            }
        }

        double weightedLeak (const EarReading& e) const
        {
            double w = 0.0, sum = 0.0;
            for (int k = 0; k < kNumCurses; ++k) { const double d = curseTarget[(size_t) k]; if (d > 0.0) { w += d; sum += d * e.leak[(size_t) k]; } }
            return w > 0.0 ? sum / w : 0.0;
        }

        double sr = 48000.0, bpm = 120.0, pos = 0.0, trans = 0.0;
        bool playing = false, dirty = true, placeDirty = true, toneOn = false;
        Relics relic;
        std::array<Unit, NU> units, units2;   // units2: the hidden copy's chain (Quiet Fights / Curse Level)
        std::array<int, NU> baseType {}, baseLevel {};
        std::array<double, NU> baseAmt {}, boostNow {}, unravelUntil {};
        std::array<Boost, NU> boost {};
        std::array<double, kNumCurses> curseTarget {};
        CurseFx curseA, curseH;   // A: the Ear's copy (full depth), H: what you hear (Curse Level)
        Ear ear;
        bool fight = false, offline = false, quiet = false, boostDirty = true;
        long aliveLeft = 0;
        unsigned ctlTick = 0;
        int lastEarCount = -1;
        double curseLevel = 1.0, leakNow = 0.0;
        int vIntentMove = 0, vIntentMask = 0, vResolve = 0;
        float vIntentMul = 0, vHp = 0, vEnemyHp = 0;
        sk::Env glueEnv2;
        std::array<float, kNumParams> last = [] { std::array<float, kNumParams> a {}; a.fill (-1.0e30f); return a; }();
        double mix = 1.0, width = 1.0, outGain = 1.0, inLvl = 0.0, outLvl = 0.0;
        std::array<sk::Biquad, 2> tiltLo, tiltHi;
        sk::Env inFast, inSlow, glueEnv;
        sk::Rng rng;
        sk::Limiter limiter;
        sk::Spatial spatial;
        sk::Bus bus;
        sk::Pan panL, panR;
    };
}
