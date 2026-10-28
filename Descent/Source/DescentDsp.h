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

#include "SkDsp.h"
#include "SkSpatial.h"
#include "DescentParams.h"
#include <array>

namespace dsc
{
    class Dsp
    {
    public:
        static constexpr int NU = kSlots + 1;

        struct View
        {
            float bpm = 120, beats = 0, inLevel = 0, outLevel = 0;
            bool playing = false;
            std::array<float, NU> slotLevel {};
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            for (auto& u : units) u.prepare (sr);
            limiter.prepare (sr);
            spatial.prepare (sr);
            inFast.set (sr, 0.001, 0.05);
            inSlow.set (sr, 0.02, 0.25);
            glueEnv.set (sr, 0.01, 0.15);
            reset();
        }

        void reset()
        {
            for (auto& u : units) u.reset();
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
                units[(size_t) s].configure (t, sk::clampd (a, 0.0, 1.3), relic, sr);
            }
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

            double l = inL, r = inR;
            for (int k = 0; k < NU; ++k)
            {
                auto& u = units[(size_t) k];
                if (u.type == mEmpty || u.a <= 0.0005) continue;
                const double bl = l, br = r;
                u.process (l, r, c, relic);
                u.meter = std::max (u.meter * 0.9995, std::abs (l - bl) + std::abs (r - br));
            }

            // Iron Lung: a gentle glue at the end
            if (relic.lung)
            {
                const double e = glueEnv.process (std::max (std::abs (l), std::abs (r)));
                const double db = 20.0 * std::log10 (e + 1.0e-9);
                const double over = std::max (0.0, db + 14.0);
                const double g = sk::dbToLin (-over * 0.5 + 3.0);
                l *= g; r *= g;
            }
            if (toneOn) { l = tiltHi[0].process (tiltLo[0].process (l)); r = tiltHi[1].process (tiltLo[1].process (r)); }
            if (std::abs (width - 1.0) > 0.001)
            {
                const double m = 0.5 * (l + r), sd = 0.5 * (l - r) * width;
                l = m + sd; r = m - sd;
            }
            // mix against the dry track
            l = inL + (l - inL) * mix;
            r = inR + (r - inR) * mix;
            l *= outGain; r *= outGain;
            if (! std::isfinite (l) || ! std::isfinite (r)) { l = r = 0.0; for (auto& u : units) u.reset(); }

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
        }

    private:
        struct Relics { bool fifthBell = false, skull = false, moon = false, lung = false, sigil = false, choir = false, candle = false; };
        struct Ctx { double beat = 24000, beatPh = 0, barPh = 0, pos = 0, trans = 0; sk::Rng* rng = nullptr; };

        //======================================================================
        // One slot: holds whatever rite it is given.
        struct Unit
        {
            int type = mEmpty;
            double a = 0.0, meter = 0.0;

            void prepare (double rate)
            {
                sr = rate;
                for (auto& d : dl) d.init ((int) (3.4 * sr));
                for (auto& d : sh) d.init ((int) (0.25 * sr));
                for (auto& d : sh2) d.init ((int) (0.25 * sr));
                verb.prepare (sr, 2.4, 1234u + (uint32_t) (rate));
                verb.setDiffusion (0.6);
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
            }

            void configure (int t, double amount, const Relics& rel, double rate)
            {
                if (t != type) { type = t; reset(); }
                a = amount;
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
        };

        double sr = 48000.0, bpm = 120.0, pos = 0.0, trans = 0.0;
        bool playing = false, dirty = true, placeDirty = true, toneOn = false;
        Relics relic;
        std::array<Unit, NU> units;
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
