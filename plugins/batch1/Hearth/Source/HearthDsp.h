#pragma once

// Hearth DSP: a tavern, village or camp built from a few seed sounds.
//
//   Voices    - the input is learned into a 16 s voice memory (only while
//               someone is actually speaking, so silences are skipped).
//               Patrons sit at tables and take turns: each phrase is a
//               re-pitched (sometimes reversed) slice of that memory, so
//               the talk is your voice made unintelligible and many.
//   Murmur    - Warband's Murmur engine on top: a low, continuous babble
//               of wandering taps through the crowd's own recent sound.
//   Fire      - five kinds (Hearth, Campfire, Torches, Bonfire, Brazier), each
//               with its own crackle, roar and events. Load a fire sound
//               (memory slot 1) and the crackles and the roar's texture are
//               cut from it instead of synthesised.
//   Cups      - tankards, glasses, plates and table knocks (modal), toasts.
//   Steps     - people walking between door, tables, bar and fire, on wood,
//               cobbles or dirt.
//   Wildlife  - birds by day, crickets and the odd owl by night.
// Everything is placed in the scene and heard from where you stand.
//
// It listens (v1.2): while the input is active (above the Voice Gate)
//   Follow  - the crowd talks and clatters less, and fills the pauses back in;
//   Duck    - the whole scene dips up to about 14 dB (the dry is never touched);
//   Clear   - the speech range (about 1-4 kHz) is carved out of the crowd.
// Settings: Tavern, Village, Camp, Hall (stone), Street (town).

#include "SkDsp.h"
#include "SkSpatial.h"
#include "HearthParams.h"
#include <array>

namespace hth
{
    class Dsp
    {
    public:
        static constexpr int NT = 64, MAXTAB = 8, NCUP = 8, NWALK = 4, NSTEP = 6, NCRIT = 6, NCRACK = 8, NM = 10;

        struct View
        {
            int setting = 0, tables = 0;
            float youX = 0, youY = 0, night = 0.7f, memSeconds = 0, recording = 0, fireLevel = 0, active = 0, duckDb = 0;
            std::array<float, NT> tx {}, ty {}, talk {};
            std::array<float, NCUP> cx {}, cy {}, cupAge {};
            std::array<float, NWALK> wx {}, wy {}, wStep {}, wOn {};
            std::array<float, NCRIT> crx {}, cry {}, crAge {};
            std::array<int, NCRIT> crType {};
        };

        struct Scene
        {
            double half;                       // metres from centre to edge
            int tables;
            double tabX[MAXTAB], tabY[MAXTAB];
            double fireX, fireY, doorX, doorY, barX, barY;
            double rt, size, damp, slap;
            int surface;                       // 0 wood, 1 cobbles, 2 dirt
            bool indoors;
        };

        static const Scene& scene (int i)
        {
            static const Scene s[5] =
            {
                { 10.0, 7, { -0.6, 0.0, 0.6, -0.55, 0.5, -0.2, 0.35, 0 }, { 0.5, 0.55, 0.45, -0.1, -0.05, -0.55, -0.6, 0 },
                  0.85, 0.2, -0.92, -0.8, -0.2, 0.86, 0.8, 0.7, 5000.0, 0.0, 0, true },
                { 22.0, 6, { -0.5, 0.4, 0.6, -0.6, 0.0, 0.05, 0, 0 }, { 0.4, 0.5, -0.3, -0.4, -0.7, 0.75, 0, 0 },
                  -0.8, 0.75, 0.9, -0.9, 0.0, 0.1, 1.3, 1.4, 6500.0, 0.35, 1, false },
                { 16.0, 4, { -0.38, 0.38, 0.42, -0.42, 0, 0, 0, 0 }, { 0.38, 0.42, -0.08, -0.04, 0, 0, 0, 0 },
                  0.0, 0.15, 0.0, -0.95, 0.0, 0.8, 0.6, 1.2, 3500.0, 0.0, 2, false },
                // Hall: a big stone hall, long reverb, braziers at the far end
                { 14.0, 6, { -0.55, 0.55, -0.6, 0.6, 0.0, 0.0, 0, 0 }, { 0.35, 0.35, -0.2, -0.2, 0.05, -0.55, 0, 0 },
                  0.0, 0.92, 0.0, -0.95, 0.75, 0.6, 2.6, 1.3, 4500.0, 0.0, 1, true },
                // Street: a town street between houses, so the walls throw it back
                { 20.0, 5, { -0.55, 0.5, -0.35, 0.35, 0.0, 0, 0, 0 }, { 0.3, 0.25, -0.35, -0.5, 0.65, 0, 0, 0 },
                  -0.9, 0.5, 0.9, -0.9, 0.0, 0.85, 1.1, 1.5, 6500.0, 0.5, 1, false },
            };
            return s[std::max (0, std::min (4, i))];
        }

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            cap = (int) (16.0 * sr);
            mAudio.assign ((size_t) (2 * cap), 0.0f);
            mMeta.assign (6, 0.0f);
            memLen = 0; memPos = 0;
            crowdRing.init ((int) (sr * 5.0));
            slapRing.init ((int) (sr * 0.12));
            reverb.prepare (sr, 1.8, 6060u);
            limiter.prepare (sr);
            spatial.prepare (sr);
            for (auto& o : objT) o.prepare (sr);
            for (auto& o : objCup) o.prepare (sr);
            for (auto& o : objStep) o.prepare (sr);
            for (auto& o : objCrit) o.prepare (sr);
            objFire.prepare (sr);
            makeBeds();
            gateEnv.set (sr, 0.005, 0.08);
            actEnv.set (sr, 0.01, 0.45);
            actK = 1.0 - std::exp (-1.0 / (0.01 * sr));
            for (auto& f : carve) f.bandpass (sr, 1900.0, 0.5);
            carveBab.bandpass (sr, 1900.0, 0.5);
            flicker.set (sr, 0.35);
            muLpC = sk::lpCoef (1100.0, sr);
            muHpC = sk::lpCoef (140.0, sr);
            muEnv.set (sr, 0.2, 0.8);
            crowdEnv.set (sr, 0.05, 1.5);
            hissBp.bandpass (sr, 6000.0, 0.7);
            roarLp.c = sk::lpCoef (250.0, sr);
            texLp.c = sk::lpCoef (1400.0, sr);
            whooshLp.c = sk::lpCoef (700.0, sr);
            crackHp.c = sk::lpCoef (1500.0, sr);
            outsideLp.c = outsideLp2.c = sk::lpCoef (1500.0, sr);
            revHp.c = sk::lpCoef (150.0, sr);
            sk::Rng r; r.seed (55u);
            for (int k = 0; k < NM; ++k)
            {
                muPh[k] = r.uni(); muInc[k] = (0.025 + 0.09 * r.uni()) / sr; muOff[k] = r.uni();
                sk::panGains (-0.85 + 1.7 * (k + 0.5) / NM, muGL[k], muGR[k]);
            }
            for (auto& t : talkers) { t.hp.c = sk::lpCoef (180.0, sr); }
            reset();
        }

        void reset()
        {
            crowdRing.clear(); slapRing.clear();
            reverb.reset(); limiter.reset();
            for (auto& t : talkers) t.on = false;
            for (auto& c : cups) c.on = false;
            for (auto& s : steps) s.on = false;
            for (auto& c : crits) { c.on = false; c.age = 99.0; }
            for (auto& c : cracks) c.left = 0;
            for (auto& g : fgrain) g.on = false;
            gateHold = 0; ctl = 0;
            actEnv.v = 0.0; actT = actS = 0.0; duckG = 1.0;
            for (auto& f : carve) f.reset();
            carveBab.reset();
            dirty = true;
        }

        int getLatencySamples() const { return limiter.latency(); }

        void setOutput (sk::OutMode m, double lfe)
        {
            spatial.setLfe (lfe);
            if (m != spatial.mode())
            {
                spatial.setMode (m);
                makeBeds();
                placeDirty = true;
                for (auto& c : cups) c.on = false;
                for (auto& st : steps) st.on = false;
                for (auto& c : crits) c.on = false;
                for (auto& b : outsideLpV) b.s = 0.0;
            }
        }

        void regenerate (unsigned int newSeed)
        {
            rng.seed (newSeed);
            sk::Rng r; r.seed (newSeed * 7u + 3u);
            for (int i = 0; i < NT; ++i)
            {
                auto& t = talkers[(size_t) i];
                t.gender = r.uni(); t.vary = r.bip();
                t.voice = 0.75 + 0.5 * r.uni();
                t.seatA = r.uni() * sk::twoPi;
            }
            for (auto& w : walkers) { w.x = 0; w.y = -0.9; w.tx = w.x; w.ty = w.y; w.wait = r.uni() * 4.0; }
            for (int k = 0; k < NCRIT; ++k) { crits[(size_t) k].baseX = r.bip() * 0.9; crits[(size_t) k].baseY = r.bip() * 0.9; }
            dirty = true;
        }

        void command (int c)
        {
            if (c == cmdForget)
            {
                memLen = 0; memPos = 0;
                setMetaFromState();
                for (auto& t : talkers) t.on = false;
            }
        }

        // ---- the learned voices (saved with the session) ----
        int memSlots() const { return 2; }   // 0: the learned voices, 1: your fire sound
        int memSlotCap() const { return cap; }
        std::vector<float>& memAudio() { return mAudio; }
        std::vector<float>& memMeta() { setMetaFromState(); return mMeta; }
        void setCaptureAllowed (bool b) { captureAllowed = b; }
        void memorySwapped()
        {
            if ((int) mAudio.size() < 2 * cap || mMeta.size() < 6)
            {
                mAudio.resize ((size_t) (2 * cap), 0.0f);
                mMeta.resize (6, 0.0f);
            }
            memLen = std::max (0, std::min (cap, (int) mMeta[0]));
            memPos = memLen % cap;
            for (auto& t : talkers) t.on = false;
        }

        //======================================================================
        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;

            setting  = std::max (0, std::min (4, (int) std::floor (v[pSetting] + 0.5f)));
            crowd    = v[pCrowd];
            night    = v[pDayNight] / 100.0;
            murmur   = v[pMurmur] / 100.0;
            chatter  = v[pChatter] / 100.0;
            babble   = v[pBabble] / 100.0;
            fire     = v[pFire] / 100.0;
            voiceMix = v[pVoiceMix] / 100.0; variety = v[pVariety] / 100.0; distK = v[pDistance] / 100.0;
            followK  = v[pFollow] / 100.0;
            duckK    = v[pDuck] / 100.0;
            clearK   = v[pClear] / 100.0;
            fireType = std::max (0, std::min (4, (int) std::lround (v[pFireType])));
            cupsK    = v[pCups] / 100.0;
            stepsK   = v[pSteps] / 100.0;
            wild     = v[pWildlife] / 100.0;
            youX     = v[pYouX];
            youY     = v[pYouY];
            roomK    = v[pRoom] / 100.0;
            learn    = v[pLearn] > 0.5f;
            gateLin  = sk::dbToLin (v[pGate]);
            levelLin = sk::dbToLin (v[pLevel]);
            roarC = sk::lpCoef (fireKind (fireType).roarHz, sr);
            dryAmt   = v[pDry] / 100.0;
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));

            const auto& S = scene (setting);
            reverb.set (S.size, S.rt, S.damp, 1.0);
            slapA = (int) (0.045 * sr); slapB = (int) (0.085 * sr);

            // who is out at this hour
            const double n = night;
            double f = (setting == 0 || setting == 3) ? 0.5 + 0.7 * n : ((setting == 1 || setting == 4) ? 1.1 - 0.8 * n : 0.4 + 0.6 * n);
            activeTalkers = std::max (0, std::min (NT, (int) std::round (crowd * std::min (1.2, f))));
            // who is in the crowd: each person is low or high, with a pitch spread
            for (auto& t : talkers) t.pitchSt = (t.gender < voiceMix ? 3.5 : -3.5) + t.vary * (0.4 + 5.5 * variety);
            dirty = false;
            placeDirty = true;
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            const double x = 0.5 * (inL + inR);
            const bool st = spatial.stereo(), bin = spatial.binaural();
            learnVoice (x);
            actEnv.process (x);
            actS += (actT - actS) * actK;
            duckG = 1.0 - 0.8 * duckK * actS;
            if (++ctl >= kCtl) { ctl = 0; control(); }

            spatial.begin (bus);
            spatial.begin (crowdBus);
            double rev = 0.0;

            // ---- patrons ----
            int speaking = 0;
            if (memLen > (int) (0.3 * sr))
            {
                const float* m = mAudio.data();
                const int len = memLen;
                for (auto& t : talkers)
                {
                    if (! t.on) continue;
                    ++speaking;
                    double p = t.pos;
                    while (p < 0.0) p += len;
                    while (p >= len) p -= len;
                    const int i0 = (int) p;
                    const double fr = p - i0;
                    double s = m[(size_t) i0] * (1.0 - fr) + m[(size_t) ((i0 + 1) % len)] * fr;
                    t.pos += t.rate;
                    const double age = t.played++, left = t.length - age;
                    const double fade = std::min (1.0, std::min (age, left) / (0.04 * sr));
                    if (left <= 0.0) { t.on = false; continue; }
                    s -= t.hp.process (s);
                    s = t.lp.process (s);
                    double g = t.gain * fade;
                    if (t.laugh) { t.amPh += 5.5 / sr; if (t.amPh >= 1.0) t.amPh -= 1.0; const double a = sk::sin01 (t.amPh); g *= 0.4 + 0.6 * a * a; }
                    s *= g;
                    t.level = 0.995 * t.level + 0.005 * std::abs (s);
                    if (bin) objT[(size_t) (&t - &talkers[0])].process (s, 1.0, crowdBus.earL, crowdBus.earR);
                    else crowdBus.add (s, t.pz);
                }
            }
            const double cn = murmur * 1.6 / std::pow (std::max (1.0, (double) speaking), 0.3) * (1.0 - followK * 0.45 * actS + followK * 0.2 * (1.0 - actS));
            crowdBus.scaleAll (cn);
            const double cd = 0.85 * clearK * actS;
            if (clearK > 0.001)   // make room for speech on the track: cut the crowd's speech band while the input is active
            {
                for (int i = 0; i < crowdBus.n; ++i) crowdBus.v[i] -= carve[(size_t) i].process (crowdBus.v[i]) * cd;
                crowdBus.earL -= carve[sk::MaxV].process (crowdBus.earL) * cd;
                crowdBus.earR -= carve[sk::MaxV + 1].process (crowdBus.earR) * cd;
            }
            bus.mix (crowdBus);
            const double crowdSum = st ? crowdBus.v[0] + crowdBus.v[1] : crowdBus.sum() + crowdBus.earL + crowdBus.earR;
            rev += crowdSum * (0.5 + 0.9 * distK);

            // ---- Warband's Murmur: a low babble through the crowd's recent sound ----
            const double cm = 0.5 * crowdSum;
            crowdRing.push (cm);
            crowdEnv.process (cm);
            if (babble > 0.001)
            {
                double mL = 0.0, mR = 0.0;
                const double span = 2.6 * sr;
                for (int k = 0; k < NM; ++k)
                {
                    double ph = muPh[k] + muInc[k];
                    if (ph >= 1.0) ph -= 1.0;
                    muPh[k] = ph;
                    const double d = 0.25 * sr + span * (0.5 * muOff[k] + 0.5 * (0.5 + 0.5 * sk::sin01 (ph)));
                    const double s = crowdRing.read (std::min (d, (double) crowdRing.size - 4.0));
                    mL += s * muGL[k]; mR += s * muGR[k];
                }
                const double mono = 0.5 * (mL + mR);
                muLp1 = muLpC * muLp1 + (1.0 - muLpC) * mono;
                muLp2 = muLpC * muLp2 + (1.0 - muLpC) * muLp1;
                muHp  = muHpC * muHp + (1.0 - muHpC) * muLp2;
                double band = muLp2 - muHp;
                if (clearK > 0.001) band -= carveBab.process (band) * cd;
                const double e = muEnv.process (band);
                const double g = std::max (std::min (0.9 * crowdEnv.v / std::max (e, 1.0e-5), 3.0), 0.1) * babble * 0.8;
                const double side = (mL - mR) * 0.25;
                bus.add ((band + side) * g, bedL);
                bus.add ((band - side) * g, bedR);
                rev += band * g * 0.5;
            }

            // ---- fire ----
            if (fire > 0.001)
            {
                const double fs = fireSample() * fireGain * 1.6;
                fireLevel = 0.999 * fireLevel + 0.001 * std::abs (fs);
                if (bin) objFire.process (fs, 1.0, bus.earL, bus.earR); else bus.add (fs, firePan);
                rev += fs * 0.4;
            }

            // ---- cups and clatter ----
            for (auto& c : cups)
            {
                if (! c.on) continue;
                double e = 0.0;
                if (c.left > 0) { e = rng.bip() * c.amp; --c.left; }
                const double s = (c.r[0].process (e) + c.r[1].process (e) * 0.7 + c.r[2].process (e) * 0.5) * c.gain;
                if (c.left <= 0 && c.r[0].quiet() && c.r[1].quiet() && c.r[2].quiet()) c.on = false;
                if (bin) objCup[(size_t) (&c - &cups[0])].process (s, 1.0, bus.earL, bus.earR); else bus.add (s, c.pz);
                rev += s * 0.6;
            }

            // ---- footsteps ----
            for (auto& s : steps)
            {
                if (! s.on) continue;
                s.env *= s.dec;
                double y = s.f.process (rng.bip()) * s.env + s.thump.process (s.left > 0 ? rng.bip() * 0.5 : 0.0);
                if (s.left > 0) --s.left;
                if (s.env < 1.0e-4 && s.thump.quiet()) s.on = false;
                y *= s.gain;
                if (bin) objStep[(size_t) (&s - &steps[0])].process (y, 1.0, bus.earL, bus.earR); else bus.add (y, s.pz);
                rev += y * 0.5;
            }

            // ---- wildlife ----
            spatial.begin (wildBus);
            for (auto& c : crits)
            {
                if (! c.on) continue;
                double y = 0.0;
                c.t += 1.0 / sr;
                if (c.type == 0)   // cricket: bursts of pulses
                {
                    const double inChirp = std::fmod (c.t, c.period);
                    const double pulse = std::fmod (inChirp, 0.032);
                    const bool on = inChirp < 0.032 * c.pulses && pulse < 0.016;
                    c.env += ((on ? 1.0 : 0.0) - c.env) * 0.01;
                    c.ph += c.f / sr; if (c.ph >= 1.0) c.ph -= 1.0;
                    y = sk::sin01 (c.ph) * c.env * c.amp;
                    if (c.t > c.life) c.on = false;
                }
                else if (c.type == 1)   // bird: a phrase of quick sweeps
                {
                    const double ct = std::fmod (c.t, 0.14);
                    const int note = (int) (c.t / 0.14);
                    if (note >= c.pulses) { c.on = false; continue; }
                    const double u = ct / 0.09;
                    const double env = u < 1.0 ? std::sin (sk::pi * u) : 0.0;
                    const double f = c.f * (1.0 + (c.sweep * ((note % 2) ? -1.0 : 1.0)) * u);
                    c.ph += f / sr; if (c.ph >= 1.0) c.ph -= 1.0;
                    y = sk::sin01 (c.ph) * env * c.amp;
                }
                else   // owl: hoo .. hoo-hoo
                {
                    const double hoots[3] = { 0.0, 0.75, 1.05 };
                    double env = 0.0;
                    for (double h : hoots) { const double u = (c.t - h) / 0.35; if (u > 0.0 && u < 1.0) env = std::max (env, std::sin (sk::pi * u)); }
                    c.ph += (c.f * (1.0 + 0.01 * std::sin (c.t * 30.0))) / sr; if (c.ph >= 1.0) c.ph -= 1.0;
                    y = sk::sin01 (c.ph) * env * c.amp;
                    if (c.t > 1.6) c.on = false;
                }
                if (bin) objCrit[(size_t) (&c - &crits[0])].process (y, 1.0, wildBus.earL, wildBus.earR);
                else wildBus.add (y, c.pz);
            }
            if (scene (setting).indoors)
            {
                if (st) { wildBus.v[0] = outsideLp.process (wildBus.v[0]) * 0.35; wildBus.v[1] = outsideLp2.process (wildBus.v[1]) * 0.35; }
                else for (int i = 0; i < wildBus.n; ++i) wildBus.v[i] = outsideLpV[(size_t) i].process (wildBus.v[i]) * 0.35;
                if (bin) { wildBus.earL = outsideLp.process (wildBus.earL) * 0.35; wildBus.earR = outsideLp2.process (wildBus.earR) * 0.35; }
            }
            bus.mix (wildBus);
            rev += (st ? wildBus.v[0] + wildBus.v[1] : wildBus.sum() + wildBus.earL + wildBus.earR) * 0.3;

            // ---- the place ----
            double rl = 0.0, rr = 0.0, lines[8];
            const double rin = rev * roomK;
            reverb.processMulti (rin - revHp.process (rin), lines, rl, rr);
            spatial.begin (tailBus);
            const double slap = scene (setting).slap;
            if (slap > 0.0)
            {
                slapRing.push (0.5 * (st ? bus.v[0] + bus.v[1] : bus.sum() + bus.earL + bus.earR));
                const double sa = slapRing.readInt (slapA) * slap * roomK, sb = slapRing.readInt (slapB) * slap * roomK;
                if (st) { rl += sa; rr += sb; }
                else { tailBus.add (sa * 0.8, slapPanA); tailBus.add (sb * 0.8, slapPanB); }   // the house fronts either side
            }

            for (auto& l : lines) l *= 0.8;
            spatial.reverb (tailBus, lines, rl * 0.8, rr * 0.8);
            bus.mix (tailBus);
            bus.scaleAll (levelLin * duckG);
            bus.dryL = inL * dryAmt;
            bus.dryR = inR * dryAmt;
            spatial.render (bus, out);
            limiter.process (out, spatial.outputs());
        }

        void fillView (View& vw) const
        {
            const auto& S = scene (setting);
            vw.setting = setting;
            vw.tables = S.tables;
            vw.youX = (float) youX; vw.youY = (float) youY;
            vw.night = (float) night;
            vw.memSeconds = (float) (memLen / sr);
            vw.recording = recordingNow ? 1.0f : 0.0f;
            vw.fireLevel = (float) std::min (1.0, fireLevel * 30.0);
            vw.active = (float) actS;
            vw.duckDb = (float) (20.0 * std::log10 (std::max (1.0e-3, duckG)));
            for (int i = 0; i < NT; ++i)
            {
                const auto& t = talkers[(size_t) i];
                vw.tx[(size_t) i] = (float) t.x; vw.ty[(size_t) i] = (float) t.y;
                vw.talk[(size_t) i] = i < activeTalkers ? (float) std::min (1.0, (t.on ? 0.25 : 0.0) + t.level * 40.0) : -1.0f;
            }
            for (int i = 0; i < NCUP; ++i) { vw.cx[(size_t) i] = (float) cups[(size_t) i].x; vw.cy[(size_t) i] = (float) cups[(size_t) i].y; vw.cupAge[(size_t) i] = (float) cups[(size_t) i].age; }
            for (int i = 0; i < NWALK; ++i)
            {
                const auto& w = walkers[(size_t) i];
                vw.wx[(size_t) i] = (float) w.x; vw.wy[(size_t) i] = (float) w.y;
                vw.wStep[(size_t) i] = (float) w.stepFlash; vw.wOn[(size_t) i] = i < activeWalkers ? 1.0f : 0.0f;
            }
            for (int i = 0; i < NCRIT; ++i)
            {
                const auto& c = crits[(size_t) i];
                vw.crx[(size_t) i] = (float) c.x; vw.cry[(size_t) i] = (float) c.y; vw.crAge[(size_t) i] = (float) (c.on ? c.t : 99.0); vw.crType[(size_t) i] = c.type;
            }
        }

    private:
        static constexpr int kCtl = 64;

        struct Talker
        {
            bool on = false, laugh = false;
            int table = 0;
            double x = 0, y = 0, pos = 0, rate = 1, played = 0, length = 0, gain = 0, level = 0, amPh = 0;
            double gender = 0.5, vary = 0, pitchSt = 0, voice = 1, seatA = 0, gL = 1, gR = 1, rest = 0;
            sk::Lp1 hp, lp;
            sk::Pan pz;
        };
        struct Table { double timer = 0; };
        struct Cup { bool on = false; std::array<sk::Resonator, 3> r; int left = 0; double amp = 0, gain = 1, gL = 1, gR = 1, x = 0, y = 0, age = 99; sk::Pan pz; };
        struct Walker { double x = 0, y = -0.9, tx = 0, ty = -0.9, wait = 0, stepT = 0, stepFlash = 0; bool foot = false; };
        struct Step { bool on = false; sk::Biquad f; sk::Resonator thump; double env = 0, dec = 0.99, gain = 1, gL = 1, gR = 1; int left = 0; sk::Pan pz; };
        struct Crit { bool on = false; int type = 0, pulses = 3; double t = 0, life = 0, period = 1, f = 4500, sweep = 0, ph = 0, env = 0, amp = 0, gL = 1, gR = 1, x = 0, y = 0, baseX = 0, baseY = 0, age = 99; sk::Pan pz; };
        struct Crack { int left = 0; double env = 0, dec = 0.9; };

        void setMetaFromState()
        {
            if (mMeta.size() < 3) return;
            mMeta[0] = (float) memLen; mMeta[1] = 1.0f; mMeta[2] = 1.0f;
        }

        //======================================================================
        // The fire
        struct FireKind { double crackRate, crackAmp, crackLenMs, roar, roarHz, hiss, flutter; };
        static const FireKind& fireKind (int i)
        {
            static const FireKind k[5] = {
                //  rate  amp   len ms  roar  roarHz hiss   flutter
                {  25.0, 1.0,  1.2,   0.18, 250.0, 0.025, 0.0 },   // Hearth: steady crackle, low roar
                {   8.0, 1.8,  2.5,   0.10, 300.0, 0.015, 0.0 },   // Campfire: sparse, bigger pops
                {   5.0, 0.5,  0.8,   0.14, 420.0, 0.035, 1.0 },   // Torches: flutter and whooshes
                {  55.0, 1.3,  1.6,   0.36, 180.0, 0.03,  0.0 },   // Bonfire: roar, dense crackle
                {   6.0, 0.6,  0.6,   0.07, 320.0, 0.03,  0.0 },   // Brazier: ticks as the iron heats
            };
            return k[std::max (0, std::min (4, i))];
        }

        int fireLen() const { return mMeta.size() >= 6 && mMeta[3] >= 64.0f ? std::min (cap, (int) mMeta[3]) : 0; }
        double fireNorm() const { const double pk = mMeta.size() >= 6 ? (double) mMeta[4] : 0.0; return pk > 1.0e-4 ? 0.7 / pk : 1.0; }
        inline double fireSmp (double pos) const
        {
            const int n = fireLen();
            if (n == 0 || pos < 0.0 || pos >= n - 1) return 0.0;
            const float* d = mAudio.data() + (size_t) cap;
            const int i = (int) pos;
            const double f = pos - i;
            return d[i] + (d[i + 1] - d[i]) * f;
        }

        void spawnFireGrain (double lenS, double amp, double ratio, int shape)
        {
            for (auto& g : fgrain)
                if (! g.on)
                {
                    const int n = fireLen();
                    g.on = true; g.n = 0; g.len = std::max (24, (int) (lenS * sr)); g.amp = amp; g.inc = ratio; g.shape = shape;
                    g.pos = rng.range (0.0, std::max (1.0, n - g.len * ratio - 2.0));
                    return;
                }
        }

        void spawnCrack (double amp, double lenMs)
        {
            if (fireLen() > 0) { spawnFireGrain (lenMs * 0.001 * rng.range (3.0, 12.0), amp * 1.4, rng.range (0.8, 1.5), 1); return; }
            for (auto& c : cracks)
                if (c.left <= 0)
                {
                    const double u = rng.uni();
                    c.env = (0.05 + 0.6 * u * u * u) * 1.5 * amp;
                    c.left = (int) (sr * (0.0002 + 0.002 * rng.uni()) * lenMs);
                    c.dec = sk::timeCoef ((0.0003 + 0.0025 * rng.uni()) * lenMs, sr);
                    break;
                }
        }

        void fireControl (double dt)
        {
            const auto& K = fireKind (fireType);
            if (rng.chance (fire * (K.crackRate * (0.2 + 0.8 * fire)) * dt)) spawnCrack (K.crackAmp, K.crackLenMs);
            // your fire's texture under the crackle: long soft grains of it
            if (fireLen() > 0 && rng.chance ((6.0 + 10.0 * fire) * dt))
                spawnFireGrain (rng.range (0.08, 0.25), 0.35 * K.roar / 0.18, rng.range (0.6, 1.0), 0);
            switch (fireType)
            {
                case 1:   // campfire: a pocket of sap hisses now and then
                    if (steamT <= 0.0 && rng.chance (dt * 0.12 * fire)) steamT = rng.range (0.6, 1.8), steamLen = steamT;
                    break;
                case 2:   // torches: the wind licks the flames
                    if (whooshT <= 0.0 && rng.chance (dt * 0.25)) whooshT = rng.range (0.3, 0.9), whooshLen = whooshT;
                    break;
                case 3:   // bonfire: logs collapse, sparks shower
                    if (rng.chance (dt * 0.06 * fire))
                    {
                        logThump.set (sr, rng.range (55.0, 110.0), rng.range (0.25, 0.6), 1.0);
                        logKick = 0.5 * std::sin (sk::twoPi * 80.0 / sr) / std::max (1.0e-6, logThump.g);
                        sparkBurst = 12 + rng.below (14);
                    }
                    if (sparkBurst > 0 && rng.chance (dt * 60.0)) { --sparkBurst; spawnCrack (0.5, 0.4); }
                    break;
                case 4:   // brazier: the iron ticks as it heats
                    if (rng.chance (dt * (0.8 + 3.0 * fire)))
                    {
                        auto& r = ping[(size_t) (pingNext % ping.size())];
                        const double hz = rng.range (2200.0, 5200.0);
                        r.set (sr, hz, rng.range (0.03, 0.12), 1.0);
                        pingKick[(size_t) (pingNext % ping.size())] = rng.range (0.05, 0.18) * std::sin (sk::twoPi * hz / sr) / std::max (1.0e-6, r.g);
                        ++pingNext;
                    }
                    break;
                default: break;
            }
            if (steamT > 0.0) steamT -= dt;
            if (whooshT > 0.0) whooshT -= dt;
        }

        inline double fireSample()
        {
            const auto& K = fireKind (fireType);
            double fs = 0.0;
            for (auto& c : cracks)
            {
                if (c.left <= 0) continue;
                --c.left;
                c.env *= c.dec;
                fs += rng.bip() * c.env;
            }
            fs -= crackHp.process (fs);
            // grains of your fire sound
            const double fn = fireNorm();
            double tex = 0.0;
            for (auto& g : fgrain)
            {
                if (! g.on) continue;
                const double u = (double) g.n / g.len;
                const double w = g.shape == 1 ? std::min (1.0, g.n / 12.0) * std::exp (-u * 4.0) : sk::hann01 (u);
                const double v = fireSmp (g.pos) * w * g.amp * fn;
                if (g.shape == 1) fs += v; else tex += v;
                g.pos += g.inc;
                if (++g.n >= g.len) g.on = false;
            }
            const double fl = flickerNow;
            double flut = 1.0;
            if (K.flutter > 0.0)
            {
                flutPh += (8.0 + 6.0 * fl) / sr;
                if (flutPh >= 1.0) flutPh -= 1.0;
                flut = 0.65 + 0.35 * sk::sin01 (flutPh) * (0.6 + 0.4 * fl);
            }
            double hissK = K.hiss;
            if (steamT > 0.0) hissK += 0.08 * std::sin (sk::pi * (1.0 - steamT / steamLen));
            fs += hissBp.process (rng.bip()) * (0.6 * hissK + hissK * fl) * fire;
            roarLp.c = roarC;
            const double roar = roarLp.process (brownFire.process (rng.bip())) * (fireLen() > 0 ? 0.45 : 1.0);
            fs += (roar + texLp.process (tex) * 1.3) * (0.4 + 0.6 * fl) * std::pow (fire, 1.5) * K.roar * flut;
            if (whooshT > 0.0)
            {
                const double w = std::sin (sk::pi * (1.0 - whooshT / whooshLen));
                fs += whooshLp.process (rng.bip()) * w * w * 0.25 * fire;
            }
            if (fireType == 3) { fs += logThump.process (logKick) * fire; logKick = 0.0; }
            for (size_t i = 0; i < ping.size(); ++i) { fs += ping[i].process (pingKick[i]) * fire; pingKick[i] = 0.0; }
            return fs;
        }

        // Learn voices from the input, but only while someone is speaking.
        inline void learnVoice (double x)
        {
            const double e = gateEnv.process (x);
            if (e > gateLin) gateHold = (int) (0.25 * sr);
            else if (gateHold > 0) --gateHold;
            recordingNow = learn && captureAllowed && gateHold > 0;
            if (! recordingNow) return;
            mAudio[(size_t) memPos] = (float) x;
            memPos = (memPos + 1) % cap;
            if (memLen < cap) ++memLen;
        }

        // Positions are in scene units (-1..1). Gains/pans relative to you.
        void hear (double sx, double sy, double& gL, double& gR, double& gain, double ref, double& lpHz, sk::Pan& pz, sk::BinObj* ob = nullptr, bool fresh = false)
        {
            const double half = scene (setting).half;
            const double dx = (sx - youX) * half, dy = (sy - youY) * half;
            const double d = std::max (0.6, std::hypot (dx, dy));
            const double rear = sk::clampd (-dy / d, 0.0, 1.0);
            sk::panGains (sk::clampd (dx / d, -1.0, 1.0) * 0.9, gL, gR);
            gain = sk::distanceGain (d, ref, 0.85) * (1.0 - 0.15 * rear);
            lpHz = sk::airCutoff (d * 3.0, 1.0) * (1.0 - 0.4 * rear);
            spatial.place (pz, std::atan2 (dx, dy), 0.0, gL, gR);
            if (ob != nullptr && spatial.binaural())
            {
                if (fresh) ob->reset();
                ob->set (std::atan2 (dx, dy), 0.0, d);
            }
        }

        void placeTalkers()
        {
            const auto& S = scene (setting);
            for (int i = 0; i < NT; ++i)
            {
                auto& t = talkers[(size_t) i];
                t.table = i % S.tables;
                const double seat = 0.7 / S.half;
                const double a = t.seatA + (i / S.tables) * 2.39996;
                t.x = S.tabX[t.table] + std::sin (a) * seat * (1.0 + 0.3 * (i / S.tables % 2));
                t.y = S.tabY[t.table] + std::cos (a) * seat * (1.0 + 0.3 * (i / S.tables % 2));
                double lp;
                hear (t.x, t.y, t.gL, t.gR, t.gain, 3.0, lp, t.pz, &objT[(size_t) i]);
                t.gain *= t.voice / (1.0 + 2.2 * distK);
                t.lp.c = sk::lpCoef (std::min (lp, 4200.0) * (1.0 - 0.65 * distK), sr);
                if (i >= activeTalkers) t.on = false;
            }
            const auto& Sx = S;
            double lp;
            hear (Sx.fireX, Sx.fireY, fireGL, fireGR, fireGain, 3.0, lp, firePan, &objFire);
            placeDirty = false;
        }

        void control()
        {
            const double dt = kCtl / sr;
            if (placeDirty) placeTalkers();
            flickerNow = flicker.process (rng, kCtl);
            const auto& S = scene (setting);
            // the scene listens: quieter while the input is active, filling the pauses
            actT = sk::clampd ((actEnv.v / std::max (gateLin, 1.0e-6) - 1.0) * 0.5, 0.0, 1.0);
            const double busy = 1.0 - followK * (0.75 * actS) + followK * 0.25 * (1.0 - actS);
            const double liveliness = (0.25 + 1.5 * chatter) * busy;

            // ---- conversation: turn-taking at each table ----
            if (memLen > (int) (0.3 * sr) && activeTalkers > 0)
            {
                for (int tb = 0; tb < S.tables; ++tb)
                {
                    auto& T = tables[(size_t) tb];
                    T.timer -= dt;
                    int talking = 0;
                    for (int i = tb; i < activeTalkers; i += S.tables) if (talkers[(size_t) i].on) ++talking;
                    const int seated = (activeTalkers - tb + S.tables - 1) / S.tables;
                    if (seated <= 0) continue;
                    const int allow = 1 + seated / 5 + (rng.chance (0.25 * chatter) ? 1 : 0);   // big tables hold more than one conversation
                    if (T.timer <= 0.0 && talking < allow)
                    {
                        const int pick = tb + S.tables * rng.below (seated);
                        if (pick < activeTalkers && ! talkers[(size_t) pick].on)
                            startPhrase (talkers[(size_t) pick], rng.chance (0.04 * chatter * chatter));
                        T.timer = (0.15 + 1.4 * rng.uni()) / liveliness;
                    }
                }
            }

            // ---- fire events ----
            if (fire > 0.001) fireControl (dt);

            // ---- cups ----
            for (auto& c : cups) if (c.age < 99.0) c.age += dt;
            const double crowdFrac = activeTalkers / 40.0;
            if (cupsK > 0.001 && rng.chance (cupsK * (0.3 + 3.0 * crowdFrac) * busy * dt))
            {
                const int tb = rng.below (S.tables);
                spawnCup (S.tabX[tb] + rng.bip() * 0.05, S.tabY[tb] + rng.bip() * 0.05, -1);
                if (rng.chance (0.25)) { toastTimer = 0.05 + 0.07 * rng.uni(); toastX = S.tabX[tb]; toastY = S.tabY[tb]; }
            }
            if (toastTimer > 0.0) { toastTimer -= dt; if (toastTimer <= 0.0) spawnCup (toastX + 0.03, toastY, 1); }

            // ---- walkers ----
            activeWalkers = std::min (NWALK, (int) std::round (stepsK * 4.0 * ((setting == 1 || setting == 4) ? 1.2 - 0.6 * night : 1.0)));
            for (int i = 0; i < NWALK; ++i)
            {
                auto& w = walkers[(size_t) i];
                w.stepFlash = std::max (0.0, w.stepFlash - dt * 3.0);
                if (i >= activeWalkers) continue;
                const double dx = w.tx - w.x, dy = w.ty - w.y, d = std::hypot (dx, dy) * S.half;
                if (d < 0.4)
                {
                    w.wait -= dt;
                    if (w.wait <= 0.0)
                    {
                        const int choice = rng.below (S.tables + 3);
                        if (choice < S.tables) { w.tx = S.tabX[choice] + rng.bip() * 0.08; w.ty = S.tabY[choice] - 0.1; }
                        else if (choice == S.tables) { w.tx = S.doorX; w.ty = S.doorY; }
                        else if (choice == S.tables + 1) { w.tx = S.barX + rng.bip() * 0.2; w.ty = S.barY - 0.06; }
                        else { w.tx = rng.bip() * 0.8; w.ty = rng.bip() * 0.8; }
                        w.wait = 2.0 + 8.0 * rng.uni();
                    }
                    continue;
                }
                const double step = 1.3 * dt / S.half;
                w.x += dx / (d / S.half) * step;
                w.y += dy / (d / S.half) * step;
                w.stepT -= dt;
                if (w.stepT <= 0.0)
                {
                    w.stepT = 0.5 + 0.1 * rng.uni();
                    w.foot = ! w.foot;
                    w.stepFlash = 1.0;
                    spawnStep (w.x, w.y);
                }
            }

            // ---- wildlife: birds by day, crickets and owls by night ----
            for (auto& c : crits) if (c.age < 99.0) c.age += dt;
            const double nightK = sk::clampd ((night - 0.45) / 0.35, 0.0, 1.0);
            const double dayK = sk::clampd ((0.6 - night) / 0.4, 0.0, 1.0);
            if (wild > 0.001)
            {
                if (rng.chance (wild * nightK * 0.8 * dt)) spawnCrit (0);
                if (rng.chance (wild * dayK * 0.5 * dt)) spawnCrit (1);
                if (! S.indoors && rng.chance (wild * nightK * nightK * 0.03 * dt)) spawnCrit (2);
            }
        }

        void startPhrase (Talker& t, bool laugh)
        {
            const double lenS = laugh ? 0.5 + 0.6 * rng.uni() : (0.4 + 2.1 * rng.uni()) * (0.7 + 0.6 * chatter);
            t.length = lenS * sr;
            t.played = 0.0;
            const double st = t.pitchSt + rng.bip() * 0.6 + (laugh ? 2.5 : 0.0);
            t.rate = std::pow (2.0, st / 12.0) * (rng.chance (0.3) ? -1.0 : 1.0);
            const int span = memLen;
            t.pos = rng.uni() * span;
            t.laugh = laugh;
            t.amPh = 0.0;
            t.on = true;
        }

        void spawnCup (double x, double y, int forceType)
        {
            Cup* c = nullptr;
            for (auto& q : cups) if (! q.on) { c = &q; break; }
            if (c == nullptr) return;
            const int type = forceType >= 0 ? forceType : rng.below (4);
            double f[3], d[3];
            switch (type)
            {
                case 0:  f[0] = 520; f[1] = 1150; f[2] = 1960; d[0] = 0.15; d[1] = 0.1; d[2] = 0.08; break;   // pewter tankard
                case 1:  f[0] = 2100; f[1] = 3900; f[2] = 5600; d[0] = 0.5; d[1] = 0.35; d[2] = 0.25; break;  // glass
                case 2:  f[0] = 180; f[1] = 340; f[2] = 610; d[0] = 0.06; d[1] = 0.04; d[2] = 0.03; break;   // knock on wood
                default: f[0] = 1400; f[1] = 2250; f[2] = 3300; d[0] = 0.25; d[1] = 0.18; d[2] = 0.12; break; // plate
            }
            const double k = 0.85 + 0.3 * rng.uni();
            for (int i = 0; i < 3; ++i) c->r[(size_t) i].set (sr, f[i] * k, d[i], 1.0);
            c->left = (int) (sr * 0.001);
            c->amp = (type == 2 ? 0.8 : 0.5) * (0.5 + 0.5 * rng.uni());
            double lp;
            hear (x, y, c->gL, c->gR, c->gain, 3.0, lp, c->pz, &objCup[(size_t) (c - &cups[0])], true);
            c->gain *= cupsK * 2.0;
            c->x = x; c->y = y; c->age = 0.0;
            c->on = true;
        }

        void spawnStep (double x, double y)
        {
            Step* s = nullptr;
            for (auto& q : steps) if (! q.on) { s = &q; break; }
            if (s == nullptr) return;
            const int surf = scene (setting).surface;
            if (surf == 0)      { s->f.highpass (sr, 2000.0, 0.7); s->dec = sk::timeCoef (0.004, sr); s->thump.set (sr, 120.0 + 60.0 * rng.uni(), 0.07, 1.0); s->env = 0.25; }
            else if (surf == 1) { s->f.lowpass (sr, 2500.0, 0.9); s->dec = sk::timeCoef (0.012, sr); s->thump.set (sr, 90.0, 0.03, 0.6); s->env = 0.35; }
            else                { s->f.lowpass (sr, 1200.0, 0.7); s->dec = sk::timeCoef (0.025, sr); s->thump.set (sr, 70.0, 0.03, 0.4); s->env = 0.3; }
            s->left = (int) (0.004 * sr);
            double lp;
            hear (x, y, s->gL, s->gR, s->gain, 3.0, lp, s->pz, &objStep[(size_t) (s - &steps[0])], true);
            s->gain *= stepsK * (0.7 + 0.3 * rng.uni()) * 2.0;
            s->on = true;
        }

        void spawnCrit (int type)
        {
            Crit* c = nullptr;
            for (auto& q : crits) if (! q.on) { c = &q; break; }
            if (c == nullptr) return;
            c->type = type;
            c->t = 0.0; c->ph = 0.0; c->env = 0.0;
            // creatures stay out at the edges
            const double a = rng.uni() * sk::twoPi;
            c->x = sk::clampd (std::sin (a) * (0.85 + 0.3 * rng.uni()), -1.1, 1.1);
            c->y = sk::clampd (std::cos (a) * (0.85 + 0.3 * rng.uni()), -1.1, 1.1);
            if (type == 0) { c->f = 4300.0 + 600.0 * rng.uni(); c->pulses = 2 + rng.below (3); c->period = 0.5 + 0.7 * rng.uni(); c->life = 4.0 + 8.0 * rng.uni(); c->amp = 0.035; }
            else if (type == 1) { c->f = 2500.0 + 2500.0 * rng.uni(); c->pulses = 3 + rng.below (6); c->sweep = 0.2 + 0.5 * rng.uni(); c->amp = 0.05; }
            else { c->f = 360.0 + 40.0 * rng.uni(); c->amp = 0.08; }
            double g, lp;
            hear (c->x, c->y, c->gL, c->gR, g, 5.0, lp, c->pz, &objCrit[(size_t) (c - &crits[0])], true);
            c->amp *= g * wild * 4.0;
            c->age = 0.0;
            c->on = true;
        }

        double sr = 48000.0;
        int cap = 768000, memLen = 0, memPos = 0;
        std::vector<float> mAudio, mMeta;
        sk::Ring crowdRing, slapRing;
        sk::Fdn8 reverb;
        sk::Limiter limiter;
        sk::Spatial spatial;
        sk::Bus bus, crowdBus, wildBus, tailBus;
        sk::Pan bedL, bedR, slapPanA, slapPanB;
        sk::Pan firePan { { 1.0, 1.0 } };   // same start as the old fire gains
        // per-ear objects for the binaural mode (beds, babble and room stay on the virtual speakers)
        std::array<sk::BinObj, NT> objT;
        std::array<sk::BinObj, NCUP> objCup;
        std::array<sk::BinObj, NSTEP> objStep;
        std::array<sk::BinObj, NCRIT> objCrit;
        sk::BinObj objFire;
        std::array<sk::Lp1, sk::MaxV> outsideLpV;

        void makeBeds()
        {
            spatial.bed (bedL, -1, 1.0, 0.0);
            spatial.bed (bedR, 1, 0.0, 1.0);
            spatial.place (slapPanA, -1.3, 0.0, 1.0, 0.0);
            spatial.place (slapPanB, 1.3, 0.0, 0.0, 1.0);
            for (auto& b : outsideLpV) b.c = outsideLp.c;
        }
        sk::Env gateEnv, muEnv, crowdEnv, actEnv;
        std::array<sk::Biquad, sk::MaxV + 2> carve;
        sk::Biquad carveBab;
        double actT = 0, actS = 0, actK = 0.002, duckG = 1, followK = 0.6, duckK = 0.45, clearK = 0.5;
        sk::Drift flicker;
        sk::Biquad hissBp;
        sk::Lp1 roarLp, crackHp, outsideLp, outsideLp2, revHp;
        sk::Brown brownFire;
        sk::Rng rng;
        std::array<Talker, NT> talkers {};
        std::array<Table, MAXTAB> tables {};
        std::array<Cup, NCUP> cups {};
        std::array<Walker, NWALK> walkers {};
        std::array<Step, NSTEP> steps {};
        std::array<Crit, NCRIT> crits {};
        std::array<Crack, NCRACK> cracks {};
        struct FireGrain { bool on = false; double pos = 0, inc = 1, amp = 0; int n = 0, len = 1, shape = 0; };
        std::array<FireGrain, 24> fgrain {};
        std::array<sk::Resonator, 6> ping;
        std::array<double, 6> pingKick {};
        sk::Resonator logThump;
        sk::Lp1 texLp, whooshLp;
        int fireType = 0, pingNext = 0, sparkBurst = 0;
        double steamT = 0, steamLen = 1, whooshT = 0, whooshLen = 1, flutPh = 0, logKick = 0, roarC = 0.97;
        std::array<float, kNumParams> last {};
        double muPh[NM] = {}, muInc[NM] = {}, muOff[NM] = {}, muGL[NM] = {}, muGR[NM] = {};
        double muLpC = 0, muHpC = 0, muLp1 = 0, muLp2 = 0, muHp = 0;
        bool dirty = true, placeDirty = true, learn = true, captureAllowed = true, recordingNow = false;
        int ctl = 0, gateHold = 0, setting = 0, activeTalkers = 0, activeWalkers = 0, slapA = 2000, slapB = 4000;

        double voiceMix = 0.5, variety = 0.5, distK = 0, crowd = 14, night = 0.7, murmur = 0.7, chatter = 0.5, babble = 0.3, fire = 0.5, cupsK = 0.4, stepsK = 0.35, wild = 0.4;
        double youX = 0, youY = -0.3, roomK = 0.5, gateLin = 0.005, levelLin = 1, dryAmt = 0;
        double flickerNow = 0.5, fireGain = 0.5, fireGL = 1, fireGR = 1, fireLevel = 0, toastTimer = 0, toastX = 0, toastY = 0;
    };
}
