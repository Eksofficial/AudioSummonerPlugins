#pragma once

// Weathercaller DSP: wind, rain and storm, synthesised or sculpted from the
// input (Synth / Input blends the two: the input becomes the wind's breath,
// the raindrops are tiny grains of it and the thunder is it slowed right down).
//
//   Wind     - body, gusts that arrive from the Gust Direction and sweep past,
//              howl through gaps, leaves and grass, a tent's canvas flapping
//   Rain     - individual drops plus a dense wash, in five types:
//                Classic     - modal plips and ticks
//                Soft Patter - soft filtered ticks on earth and grass
//                Downpour    - heavy drops (a dull thud and a splash) over a roar
//                Puddles     - rain on water: tiny rising bubble "plinks"
//                Drizzle     - very fine, dense, airy hiss with faint ticks
//              what they land on also depends on the shelter (leaves, canvas,
//              roof and windows, cave drips)
//   Thunder  - strikes at the storm's distance and bearing. With Speed of
//              Sound on, the thunder arrives after the true delay (3 s per km)
//              - the map shows the flash and the wave coming. Near strikes
//              crack; far ones only roll and rumble.
//   Shelter  - Warband's occlusion approach on everything outside, plus the
//              shelter's own reverb.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "WeathercallerParams.h"
#include <array>

namespace wth
{
    class Dsp
    {
    public:
        static constexpr int MAXD = 96, MAXT = 4, NROLL = 10, NFLASH = 6;

        struct View
        {
            float windSpeed = 0, gust = 0, gustDir = 0, rain = 0, stormDist = 4, stormBearing = 0;
            int shelter = 0;
            std::array<float, NFLASH> flashAge {}, flashBearing {}, flashDist {};
            float thunder = 0;
            std::array<float, 12> dropX {}, dropY {}, dropAge {};
        };

        struct Shelter { double occ, lpHz, outGain, windK, rustle, size, rt, send, drips; };
        static const Shelter& shelter (int i)
        {
            static const Shelter s[6] =
            {
                { 0.00, 20000.0, 1.00, 1.00, 0.4, 1.2, 1.2, 0.15, 0.0 },   // open field
                { 0.25, 12000.0, 0.85, 0.60, 1.0, 1.4, 1.6, 0.20, 0.0 },   // forest
                { 0.90,  3000.0, 0.60, 0.55, 0.0, 0.8, 0.6, 0.10, 0.0 },   // tent
                { 0.55,  5000.0, 0.60, 0.60, 0.0, 1.8, 3.2, 0.50, 1.5 },   // cave mouth
                { 1.30,   700.0, 0.35, 0.15, 0.0, 2.5, 5.5, 0.80, 3.0 },   // deep cave
                { 1.00,  2200.0, 0.45, 0.30, 0.0, 1.5, 2.4, 0.60, 0.0 },   // stone hall
            };
            return s[std::max (0, std::min (5, i))];
        }

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            inRing.init ((int) (sr * 1.0));
            smear[0].init ((int) (0.0213 * sr)); smear[1].init ((int) (0.0377 * sr));
            smear[2].init ((int) (0.0531 * sr)); smear[3].init ((int) (0.0719 * sr));
            reverb.prepare (sr, 2.2, 9090u);
            limiter.prepare (sr);
            spatial.prepare (sr);
            for (auto& o : objDrop) o.prepare (sr);
            for (auto& o : objThA) o.prepare (sr);
            for (auto& o : objThB) o.prepare (sr);
            for (auto* o : { &objWindA, &objWindB, &objHowlO, &objHowlI }) o->prepare (sr);
            turb.set (sr, 0.4);
            inEnv.set (sr, 0.01, 0.4);
            smearEnv.set (sr, 0.02, 0.4);
            thSh.setWindow (0.09 * sr);
            thSh.setCents (-2400.0);
            washHp.c = washHp2.c = sk::lpCoef (400.0, sr);
            washLp.c = washLp2.c = sk::lpCoef (6500.0, sr);
            rustleLp.c = rustleLp2.c = sk::lpCoef (5200.0, sr);
            washDrift.set (sr, 0.8);
            roarL.c = roarR.c = sk::lpCoef (420.0, sr);
            airL.c = airR.c = sk::lpCoef (2600.0, sr);
            rustleHp.c = sk::lpCoef (1500.0, sr);
            flapLp.c = sk::lpCoef (300.0, sr);
            grainHp.c = sk::lpCoef (300.0, sr);
            revHp.c = sk::lpCoef (120.0, sr);
            reset();
        }

        void reset()
        {
            inRing.clear();
            for (auto& a : smear) a.clear();
            reverb.reset(); limiter.reset();
            for (auto& d : drops) d.on = false;
            for (auto& t : thunders) t.on = false;
            for (auto& f : flashes) f.age = 99.0;
            gustEnv = 0.0; gustState = 0; gustTimer = 1.0; ctl = 0;
            dirty = true;
        }

        int getLatencySamples() const { return limiter.latency(); }

        void setOutput (sk::OutMode m, double lfe)
        {
            spatial.setLfe (lfe);
            if (m != spatial.mode())
            {
                spatial.setMode (m);
                dirty = true;
                for (auto& d : drops) d.on = false;
                for (auto& t : thunders) t.on = false;
            }
        }
        void regenerate (unsigned int newSeed) { rng.seed (newSeed); rngR.seed (newSeed * 3u + 1u); }
        void command (int c) { if (c == cmdStrike) strike (true); }

        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;

            source    = v[pSource] / 100.0;
            wind      = v[pWind] / 100.0;
            gustK     = v[pGust] / 100.0;
            gustDir   = v[pGustDir] * sk::pi / 180.0;
            howl      = v[pHowl] / 100.0;
            width     = v[pWidth] / 100.0;
            rain      = v[pRain] / 100.0;
            dropSize  = v[pDrop] / 100.0;
            rainType  = std::max (0, std::min (4, (int) std::floor (v[pRainType] + 0.5f)));
            thunder   = v[pThunder] / 100.0;
            stormDist = v[pStormDist];
            bearing   = v[pStormBearing] * sk::pi / 180.0;
            trueDelay = v[pTrueDelay] > 0.5f;
            shelterIdx = std::max (0, std::min (5, (int) std::floor (v[pShelter] + 0.5f)));
            spaceK    = v[pSpace] / 100.0;
            dryAmt    = v[pDry] / 100.0;
            levelLin  = sk::dbToLin (v[pLevel]);
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));

            const auto& S = shelter (shelterIdx);
            occL.set (sr, S.occ); occR.set (sr, S.occ);
            outLpA.c = outLpB.c = outLpA2.c = outLpB2.c = sk::lpCoef (S.lpHz, sr);
            for (auto& o : occV) o.set (sr, S.occ);
            for (auto& o : occE) o.set (sr, S.occ);
            for (auto& l : lpEA) l.c = outLpA.c;
            for (auto& l : lpEB) l.c = outLpA.c;
            for (auto& l : lpVA) l.c = outLpA.c;
            for (auto& l : lpVB) l.c = outLpA.c;
            // wide beds: the rain wash falls from above in binaural
            spatial.bed (washL, -1, 0.5 + 0.5 * width, 0.5 - 0.5 * width, 0.4);
            spatial.bed (washR, 1, 0.5 - 0.5 * width, 0.5 + 0.5 * width, 0.4);
            spatial.bed (flapL, -1, 1.0, 0.0, 0.5);
            spatial.bed (flapR, 1, 0.0, 0.9, 0.5);
            reverb.set (S.size, S.rt, 6000.0, 1.0);
            dirty = false;
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            const double x = 0.5 * (inL + inR);
            const bool st = spatial.stereo(), bin = spatial.binaural();
            if (! st) { spatial.begin (ob); spatial.begin (ib); }
            inRing.push (x);
            inEnv.process (x);
            if (++ctl >= kCtl) { ctl = 0; control(); }

            const auto& S = shelter (shelterIdx);

            // ---- the input, smeared into breath (for sculpting) ----
            double sculpt = 0.0;
            if (source > 0.001)
            {
                double s = x;
                for (int k = 0; k < 4; ++k) s = smear[(size_t) k].process (s, 0.7);
                if (--flipLeft <= 0) { flipSign = rng.chance (0.5) ? 1.0 : -1.0; flipLeft = (int) (0.002 * sr); }
                s *= flipSign;
                const double e = smearEnv.process (s);
                sculpt = s / std::max (e, 0.002) * 0.25;   // level-normalised: it keeps the input's colour, not its loudness
            }

            // ---- wind ----
            double oL = 0.0, oR = 0.0;
            if (wind > 0.001)
            {
                const double nL = pinkL.process (rng.bip()) * 0.7 + brownL.process (rng.bip()) * 0.5;
                const double nR = pinkR.process (rngR.bip()) * 0.7 + brownR.process (rngR.bip()) * 0.5;
                const double eL = nL * (1.0 - source) + sculpt * source;
                const double eR = nR * (1.0 - source) + sculpt * source * 0.8 + nR * source * 0.2;
                const double bL = bodyLpL.process (bodyBpL.process (eL));
                const double bR = bodyLpR.process (bodyBpR.process (eR));
                const double amp = std::pow (speed, 1.5) * 1.6 * S.windK;
                double wL = (0.65 * bL + 0.35 * bR) * amp * windGL;
                double wR = (0.65 * bR + 0.35 * bL) * amp * windGR;
                if (bin)
                {
                    // the gust, at your ears from where it comes
                    objWindA.process ((0.65 * bL + 0.35 * bR) * amp, windGL * 0.7071, ob.earL, ob.earR);
                    objWindB.process ((0.65 * bR + 0.35 * bL) * amp, windGR * 0.7071, ob.earL, ob.earR);
                }
                else if (! st) { ob.add ((0.65 * bL + 0.35 * bR) * amp, windPanA); ob.add ((0.65 * bR + 0.35 * bL) * amp, windPanB); }

                // howl: resonant gaps singing in the strong gusts
                const double hk = howl * speed * speed * (shelterIdx == 5 ? 1.6 : 1.0) * (shelterIdx == 4 ? 0.3 : 1.0);
                if (hk > 0.0005)
                {
                    const double h = (howl1.process (eL) + howl2.process (eR) * 0.7) * hk * 2.2;
                    // the howl comes through the gaps, so part of it is heard inside
                    const double inside = shelterIdx == 5 ? 0.8 : (shelterIdx == 3 ? 0.4 : (shelterIdx == 2 ? 0.3 : 0.0));
                    wL += h * windGL * (1.0 - inside); wR += h * windGR * (1.0 - inside);
                    inL_ += h * windGL * inside * 0.5; inR_ += h * windGR * inside * 0.5;
                    if (bin)
                    {
                        const double hg = std::sqrt (windGL * windGL + windGR * windGR) * 0.7071;
                        objHowlO.process (h * (1.0 - inside), hg, ob.earL, ob.earR);
                        objHowlI.process (h * inside * 0.5, hg, ib.earL, ib.earR);
                    }
                    else if (! st) { ob.add (h * (1.0 - inside), howlPan); ib.add (h * inside * 0.5, howlPan); }
                }

                // leaves and grass
                if (S.rustle > 0.0)
                {
                    // a rustle that swells and settles with the wind (band-limited, never a hiss)
                    const double n = rng.bip();
                    rustleEnv += (rustleTgt - rustleEnv) * 0.0015;
                    double r = rustleLp.process (n - rustleHp.process (n));
                    r = rustleLp2.process (r) * rustleEnv * speed * speed * S.rustle * 0.16;
                    wL += r * (0.6 + 0.4 * windGL); wR += r * (0.6 + 0.4 * windGR);
                    if (! st) { ob.add (r, rustleL); ob.add (r, rustleR); }
                }
                oL += wL; oR += wR;

                // the tent's canvas flapping in the gusts
                if (shelterIdx == 2)
                {
                    flapPh += (3.5 + 6.0 * speed) / sr;
                    if (flapPh >= 1.0) flapPh -= 1.0;
                    const double f = flapLp.process (rng.bip()) * (0.5 + 0.5 * sk::sin01 (flapPh)) * gustEnv * wind * 0.9;
                    inL_ += f; inR_ += f * 0.9;
                    if (! st) { ib.add (f, flapL); ib.add (f, flapR); }
                }
            }

            // ---- rain wash ----
            if (rain > 0.001)
            {
                static constexpr double washK[5] = { 0.22, 0.26, 0.30, 0.16, 0.30 };
                const double k = std::pow (rain, 1.5) * washK[rainType] * washMod * 0.8;
                const double pa = pinkL2.process (rng.bip()), pb = pinkR2.process (rngR.bip());
                double a = washLp.process (pa); a -= washHp.process (a);
                double b = washLp2.process (pb); b -= washHp2.process (b);
                if (rainType == 2)        // downpour: a low roar under the hiss
                {
                    a += roarL.process (pa) * 0.8 * (0.5 + 0.5 * rain);
                    b += roarR.process (pb) * 0.8 * (0.5 + 0.5 * rain);
                }
                else if (rainType == 4)   // drizzle: airy, only the top
                {
                    a -= airL.process (a); b -= airR.process (b);
                    a *= 1.05; b *= 1.05;
                }
                oL += (a * (0.5 + 0.5 * width) + b * (0.5 - 0.5 * width)) * k;
                oR += (b * (0.5 + 0.5 * width) + a * (0.5 - 0.5 * width)) * k;
                if (! st) { ob.add (a * k, washL); ob.add (b * k, washR); }
            }

            // ---- drops ----
            for (auto& d : drops)
            {
                if (! d.on) continue;
                if (d.wait > 0) { --d.wait; continue; }
                double y;
                if (d.grain)
                {
                    const double u = d.t / d.len;
                    if (u >= 1.0) { d.on = false; continue; }
                    y = inRing.read (d.at) * sk::hann01 (u) * d.amp;
                    y -= grainHp.process (y);
                    d.t += 1.0; d.at += 1.0 - d.rate;
                }
                else if (d.kind == 1)     // soft tick: a filtered puff of noise
                {
                    const double n = rngR.bip();
                    y = (d.lp.process (n) - d.hp.process (n)) * d.env * d.amp;
                    d.env *= d.dec;
                    if (d.env < 1.0e-3) { d.on = false; continue; }
                }
                else if (d.kind == 2)     // heavy drop: dull thud plus a splash
                {
                    const double n = rngR.bip();
                    y = (d.lp.process (n) * d.env * 3.0 + (n - d.hp.process (n)) * d.env2 * 0.6) * d.amp;
                    d.env *= d.dec; d.env2 *= d.dec2;
                    if (d.env < 1.0e-3 && d.env2 < 1.0e-3) { d.on = false; continue; }
                }
                else if (d.kind == 3)     // on water: a tiny bubble, rising a little
                {
                    d.ph += d.f / sr;
                    if (d.ph >= 1.0) d.ph -= 1.0;
                    d.f += (d.fEnd - d.f) * d.glide;
                    d.att += (1.0 - d.att) * 0.2;
                    y = sk::sin01 (d.ph) * d.env * d.att * d.amp;
                    if (d.left > 0) { --d.left; y += rngR.bip() * d.amp * 0.15; }
                    d.env *= d.dec;
                    if (d.env < 1.0e-3) { d.on = false; continue; }
                }
                else
                {
                    const double e = d.left > 0 ? (--d.left, rng.bip() * d.amp) : 0.0;
                    y = d.res.process (e) + e * d.tick;
                    if (d.left <= 0 && d.res.quiet()) { d.on = false; continue; }
                }
                if (bin)
                {
                    auto& o = objDrop[(size_t) (&d - &drops[0])];
                    if (d.inside) o.process (y, 1.0, ib.earL, ib.earR); else o.process (y, 1.0, ob.earL, ob.earR);
                }
                else if (d.inside) { inL_ += y * d.gL; inR_ += y * d.gR; if (! st) ib.add (y, d.pz); }
                else { oL += y * d.gL; oR += y * d.gR; if (! st) ob.add (y, d.pz); }
            }

            // ---- thunder ----
            double tl = 0.0, tr = 0.0;
            const double thEx = source > 0.001 ? thSh.process (inRing, 1.0) * 3.0 * source : 0.0;
            for (auto& t : thunders)
            {
                if (! t.on) continue;
                if (t.wait > 0) { --t.wait; continue; }
                t.t += 1.0 / sr;
                double env = 0.0;
                for (int k = 0; k < t.nRolls; ++k)
                {
                    const double u = t.t - t.rStart[k];
                    if (u <= 0.0) continue;
                    env += t.rAmp[k] * (u < t.rAtt[k] ? u / t.rAtt[k] : std::exp (-(u - t.rAtt[k]) / t.rDec[k]));
                }
                if (t.t > t.dur) { t.on = false; continue; }
                // one rumble with a little width (the two sides mostly the same sound)
                const double nA = brownL.process (rng.bip()), nB = brownR.process (rngR.bip());
                const double nL = (nA * 0.88 + nB * 0.12) * (1.0 - source) + thEx;
                const double nR = (nA * 0.7 + nB * 0.3) * (1.0 - source) + thEx;
                if (++t.panTick >= 256)
                {
                    // it rolls slowly across the sky instead of jumping
                    t.panTick = 0;
                    const double u = std::min (1.0, t.t / std::max (0.5, t.dur * 0.6));
                    sk::panGains (sk::clampd (t.pan0 + (t.pan1 - t.pan0) * u, -1.0, 1.0), t.gL, t.gR);
                }
                double a = t.lpB_L.process (t.lpA_L.process (nL)) * env;
                double b = t.lpB_R.process (t.lpA_R.process (nR)) * env;
                if (t.t < t.crackLen)
                {
                    // the crack: a band of noise that snaps and fades (not a white burst)
                    const double u = t.t / t.crackLen;
                    const double c = rng.bip() * t.crack * std::exp (-u * 5.0) * std::min (1.0, t.t * 2000.0);
                    const double hc = t.crackLp.process (c - t.crackHp.process (c));
                    a += hc; b += hc * 0.92;
                }
                tl += (a * t.gL) * t.amp;
                tr += (b * t.gR) * t.amp;
                if (bin)
                {
                    const auto ti = (size_t) (&t - &thunders[0]);
                    objThA[ti].process (a * t.amp, t.gL * 0.7071, ob.earL, ob.earR);
                    objThB[ti].process (b * t.amp, t.gR * 0.7071, ob.earL, ob.earR);
                }
                else if (! st) { ob.add (a * t.amp, t.pzA); ob.add (b * t.amp, t.pzB); }
                t.level = 0.999 * t.level + 0.001 * std::abs (a);
            }
            // rounded, so big strikes boom instead of slamming the limiter
            oL += std::tanh (tl * 0.7) / 0.7; oR += std::tanh (tr * 0.7) / 0.7;

            if (! st)
            {
                // ---- shelter, surround / binaural: occlusion on every channel ----
                for (int i = 0; i < ob.n; ++i)
                    ob.v[i] = lpVB[(size_t) i].process (lpVA[(size_t) i].process (occV[(size_t) i].process (ob.v[i]))) * S.outGain;
                if (bin)
                {
                    ob.earL = lpEB[0].process (lpEA[0].process (occE[0].process (ob.earL))) * S.outGain;
                    ob.earR = lpEB[1].process (lpEA[1].process (occE[1].process (ob.earR))) * S.outGain;
                }
                ob.mix (ib);
                inL_ = inR_ = 0.0;
                double rl = 0.0, rr = 0.0, lines[8];
                const double rin = 0.5 * (ob.sum() + (ob.earL + ob.earR) * 0.7071) * S.send * spaceK * 2.0;
                reverb.processMulti (rin - revHp.process (rin), lines, rl, rr);
                spatial.reverb (ob, lines, rl, rr);
                ob.scaleAll (levelLin);
                ob.dryL = inL * dryAmt;
                ob.dryR = inR * dryAmt;
                spatial.render (ob, out);
                limiter.process (out, spatial.outputs());
                return;
            }

            // ---- shelter: everything outside is occluded ----
            oL = outLpB.process (outLpA.process (occL.process (oL))) * S.outGain;
            oR = outLpB2.process (outLpA2.process (occR.process (oR))) * S.outGain;

            const double busL = oL + inL_, busR = oR + inR_;
            inL_ = inR_ = 0.0;

            double rl = 0.0, rr = 0.0;
            const double rin = 0.5 * (busL + busR) * S.send * spaceK * 2.0;
            reverb.process (rin - revHp.process (rin), rl, rr);

            for (int c = 0; c < sk::MaxOut; ++c) out[c] = 0.0;
            out[0] = inL * dryAmt + (busL + rl) * levelLin;
            out[1] = inR * dryAmt + (busR + rr) * levelLin;
            limiter.process (out, 2);
        }

        void fillView (View& vw) const
        {
            vw.windSpeed = (float) speed;
            vw.gust = (float) gustEnv;
            vw.gustDir = (float) gustDir;
            vw.rain = (float) rain;
            vw.stormDist = (float) stormDist;
            vw.stormBearing = (float) bearing;
            vw.shelter = shelterIdx;
            for (int i = 0; i < NFLASH; ++i)
            {
                vw.flashAge[(size_t) i] = (float) flashes[(size_t) i].age;
                vw.flashBearing[(size_t) i] = (float) flashes[(size_t) i].bearing;
                vw.flashDist[(size_t) i] = (float) flashes[(size_t) i].dist;
            }
            double th = 0.0;
            for (auto& t : thunders) if (t.on) th = std::max (th, t.level * t.amp);
            vw.thunder = (float) std::min (1.0, th * 8.0);
            for (int i = 0; i < 12; ++i) { vw.dropX[(size_t) i] = (float) shownDrops[(size_t) i].x; vw.dropY[(size_t) i] = (float) shownDrops[(size_t) i].y; vw.dropAge[(size_t) i] = (float) shownDrops[(size_t) i].age; }
        }

    private:
        static constexpr int kCtl = 32;

        struct Drop
        {
            bool on = false, grain = false, inside = false;
            int wait = 0, left = 0, kind = 0;
            sk::Resonator res;
            sk::Lp1 lp, hp;
            double env = 0, env2 = 0, dec = 0, dec2 = 0, ph = 0, f = 1000, fEnd = 1000, glide = 0, att = 0;
            double amp = 0, tick = 0, gL = 1, gR = 1, t = 0, len = 0, at = 0, rate = 0;
            sk::Pan pz;
        };
        struct Thunder
        {
            bool on = false;
            int wait = 0, nRolls = 0;
            double t = 0, dur = 0, amp = 0, gL = 1, gR = 1, crack = 0, crackLen = 0, level = 0, pan0 = 0, pan1 = 0;
            int panTick = 0;
            double rStart[NROLL] = {}, rAtt[NROLL] = {}, rDec[NROLL] = {}, rAmp[NROLL] = {};
            sk::Lp1 lpA_L, lpB_L, lpA_R, lpB_R, crackHp, crackLp;
            sk::Pan pzA, pzB;
        };
        struct Flash { double age = 99.0, bearing = 0, dist = 4; };
        struct DropMark { double x = 0, y = 0, age = 99.0; };

        void control()
        {
            const double dt = kCtl / sr;
            const auto& S = shelter (shelterIdx);

            // ---- gusts: wait, swell, fade ----
            gustTimer -= dt;
            if (gustState == 0 && gustTimer <= 0.0)
            {
                gustState = 1;
                gustPeak = (0.3 + 0.7 * rng.uni()) * gustK;
                gustAtt = 0.5 + 1.5 * rng.uni();
                gustDec = 1.0 + 3.0 * rng.uni();
            }
            if (gustState == 1)
            {
                gustEnv += (gustPeak - gustEnv) * dt / (gustAtt * 0.35);
                if (gustEnv >= gustPeak * 0.95) gustState = 2;
            }
            else if (gustState == 2)
            {
                gustEnv *= std::exp (-dt / gustDec);
                if (gustEnv < 0.03) { gustState = 0; gustTimer = (3.0 + 9.0 * rng.uni()) * (1.3 - gustK); }
            }
            const double tb = turb.process (rng, kCtl);
            speed = wind * (0.45 + 0.55 * gustEnv + 0.15 * (tb - 0.5));
            speed = std::max (0.0, speed);

            // the gust arrives from its direction and sweeps past you
            const double sweep = gustState == 2 ? std::min (1.0, (gustPeak - gustEnv) / std::max (gustPeak, 0.01)) : 0.0;
            const double pan = sk::clampd (std::sin (gustDir) * (1.0 - 1.4 * sweep * gustK) * 0.8 * width, -1.0, 1.0);
            sk::panGains (pan, windGL, windGR);
            if (! spatial.stereo())
            {
                // the gust comes from its direction and rolls round past you
                const double az = gustDir + sweep * gustK * 2.4 * (std::sin (gustDir) >= 0.0 ? -1.0 : 1.0);
                spatial.place (windPanA, az - 0.6, 0.0, windGL, 0.0);
                spatial.place (windPanB, az + 0.6, 0.0, 0.0, windGR);
                spatial.place (howlPan, az, 0.15, windGL, windGR);
                if (spatial.binaural())
                {
                    objWindA.set (az - 0.6, 0.0, 6.0); objWindB.set (az + 0.6, 0.0, 6.0);
                    objHowlO.set (az, 0.15, 4.0); objHowlI.set (az, 0.15, 2.0);
                }
                spatial.bed (rustleL, -1, 0.6 + 0.4 * windGL, 0.0);
                spatial.bed (rustleR, 1, 0.0, 0.6 + 0.4 * windGR);
            }
            const double rear = std::max (0.0, -std::cos (gustDir));
            bodyBpL.bandpass (sr, 250.0 + 700.0 * speed, 0.6); bodyBpR = bodyBpL;
            bodyLpL.c = bodyLpR.c = sk::lpCoef ((450.0 + 2000.0 * speed) * (1.0 - 0.35 * rear), sr);
            // leaves: little rushes come and go with the gusts
            rustleTgt = rng.chance (dt * (2.0 + 10.0 * speed)) ? 0.4 + 0.6 * rng.uni() * (0.5 + gustEnv) : rustleTgt * std::exp (-dt * 2.5);
            washMod = 0.72 + 0.28 * washDrift.process (rng, kCtl);
            howl1.bandpass (sr, 420.0 + 900.0 * speed + 40.0 * (tb - 0.5), 28.0);
            howl2.bandpass (sr, (420.0 + 900.0 * speed) * 1.51, 30.0);

            // ---- raindrops ----
            for (auto& m : shownDrops) if (m.age < 99.0) m.age += dt;
            if (rain > 0.001)
            {
                static constexpr double rateK[5] = { 1.0, 1.4, 0.7, 0.45, 2.4 };
                const double rate = (rain * rain * 2200.0 + rain * 100.0) * rateK[rainType];
                const double expect = rate * dt;
                int n = (int) expect + (rng.uni() < expect - std::floor (expect) ? 1 : 0);
                for (int k = 0; k < n; ++k) spawnDrop (false);
                // shelter-specific drops: canvas, roof, windows, leaves
                if (shelterIdx == 2 && rng.chance (std::min (1.0, rate * 0.12 * dt))) spawnDrop (true);
                if (shelterIdx == 5 && rng.chance (std::min (1.0, rate * 0.08 * dt))) spawnDrop (true);
                if (shelterIdx == 1 && rng.chance (rain * 4.0 * dt)) spawnDrop (true);
            }
            if (S.drips > 0.0 && rng.chance (S.drips * (0.3 + rain) * dt)) spawnDrip();

            // ---- storm ----
            for (auto& f : flashes) if (f.age < 99.0) f.age += dt;
            if (thunder > 0.001 && rng.chance (thunder * thunder * 0.2 * dt)) strike (false);
        }

        void spawnDrop (bool special)
        {
            Drop* d = nullptr;
            for (auto& q : drops) if (! q.on) { d = &q; break; }
            if (d == nullptr) return;
            d->on = true;
            d->wait = (int) (rng.uni() * kCtl);
            d->inside = false;
            const double a = rng.uni() * sk::twoPi;
            const double dist = special ? 0.8 + 1.5 * rng.uni() : 1.0 + 25.0 * rng.uni() * rng.uni();
            sk::panGains (std::sin (a) * width, d->gL, d->gR);
            const double g = sk::distanceGain (dist, 2.0, 0.8);
            const double sz = dropSize;

            if (! special && source > 0.001 && rng.chance (source))
            {
                // a grain of the input
                d->grain = true;
                d->t = 0.0;
                d->len = (0.005 + 0.015 * rng.uni()) * sr * (0.6 + 0.8 * sz);
                d->at = d->len + 1.0 + rng.uni() * 0.5 * sr;
                d->rate = std::pow (2.0, rng.bip() * 0.5);
                d->amp = g * (0.3 + 0.7 * rng.uni()) * (0.5 + 0.5 * sz) * 2.0 / std::max (0.05, inEnv.v * 4.0);
                d->amp = std::min (d->amp, 4.0);
            }
            else if (! special && rainType > 0)
            {
                d->grain = false;
                d->kind = rainType == 4 ? 1 : rainType;
                const double u = rng.uni(), big = u * u * u;
                if (d->kind == 1)
                {
                    // soft tick (Drizzle: smaller, brighter, fainter)
                    const bool fine = rainType == 4;
                    const double fc = fine ? 5000.0 + 6000.0 * rng.uni() : (1800.0 + 4500.0 * rng.uni()) * (1.3 - 0.6 * sz);
                    d->lp.c = sk::lpCoef (fc, sr); d->lp.s = 0.0;
                    d->hp.c = sk::lpCoef (fine ? 2500.0 : 500.0, sr); d->hp.s = 0.0;
                    d->env = 1.0;
                    d->dec = sk::timeCoef ((fine ? 0.0006 : 0.0012) + (fine ? 0.001 : 0.003) * rng.uni() * (0.5 + sz), sr);
                    d->amp = (0.12 + 0.88 * big) * g * (0.4 + 0.6 * sz) * (fine ? 1.6 : 1.9);
                }
                else if (d->kind == 2)
                {
                    // heavy drop
                    d->lp.c = sk::lpCoef (250.0 + 450.0 * rng.uni(), sr); d->lp.s = 0.0;
                    d->hp.c = sk::lpCoef (1800.0 + 2000.0 * rng.uni(), sr); d->hp.s = 0.0;
                    d->env = d->env2 = 1.0;
                    d->dec = sk::timeCoef (0.012 + 0.025 * rng.uni() * (0.5 + sz), sr);
                    d->dec2 = sk::timeCoef (0.008 + 0.03 * rng.uni(), sr);
                    d->amp = (0.2 + 0.8 * big) * g * (0.5 + 0.7 * sz) * 0.55;
                }
                else
                {
                    // bubble on water (Minnaert): bigger drops ring lower
                    d->f = 650.0 * std::pow (6.0, rng.uni()) * (1.35 - 0.6 * sz);
                    d->fEnd = d->f * (1.1 + 0.3 * rng.uni());
                    d->glide = 1.0 - std::exp (-1.0 / (0.005 * sr));
                    d->ph = 0.0; d->att = 0.0; d->env = 1.0;
                    d->dec = sk::timeCoef (0.006 + 0.018 * rng.uni(), sr);
                    d->left = (int) (sr * 0.0005);
                    d->amp = (0.15 + 0.85 * big) * g * (0.4 + 0.6 * sz) * 0.5;
                }
            }
            else
            {
                d->grain = false;
                d->kind = 0;
                double f, dec, amp;
                if (special && shelterIdx == 2) { f = 140.0 + 180.0 * rng.uni(); dec = 0.03 + 0.02 * rng.uni(); amp = 0.35; d->inside = true; }      // tent canvas drum
                else if (special && shelterIdx == 5) { f = 2400.0 + 3600.0 * rng.uni(); dec = 0.006; amp = 0.55; d->inside = true; } // stone hall slap
                else if (special && shelterIdx == 1) { f = 600.0 + 800.0 * rng.uni(); dec = 0.012; amp = 0.85; }                                     // forest leaves
                else if (shelterIdx == 3 || shelterIdx == 4) { f = 800.0 + 1200.0 * rng.uni(); dec = 0.045; amp = 0.65; d->inside = true; }          // cave mineral drip
                else { f = (1200.0 + 4800.0 * rng.uni()) * (1.4 - 0.8 * sz); dec = 0.002 + 0.008 * rng.uni(); const double u = rng.uni(); amp = 0.15 + 0.85 * u * u * u; }
                d->res.set (sr, f, dec, 1.0);
                d->left = (int) (sr * 0.0006);
                d->amp = amp * g * (0.3 + 0.7 * sz) * 2.5;
                d->tick = shelterIdx == 1 ? 0.6 : 0.25;
            }
            spatial.place (d->pz, a, d->inside ? 0.7 : 0.0, d->gL, d->gR);   // canvas and roof drops land above you
            if (spatial.binaural())
            {
                auto& o = objDrop[(size_t) (d - &drops[0])];
                o.reset();
                o.set (a, d->inside ? 0.7 : 0.0, dist);
            }
            // remember a few for the map
            auto& m = shownDrops[(size_t) (dropMark++ % 12)];
            if (m.age > 0.4) { m.x = std::sin (a) * dist; m.y = std::cos (a) * dist; m.age = 0.0; }
        }

        void spawnDrip()
        {
            Drop* d = nullptr;
            for (auto& q : drops) if (! q.on) { d = &q; break; }
            if (d == nullptr) return;
            d->on = true; d->grain = false; d->inside = true; d->wait = 0; d->kind = 0;
            d->res.set (sr, 900.0 + 1500.0 * rng.uni(), 0.04 + 0.04 * rng.uni(), 1.0);
            d->left = (int) (sr * 0.0008);
            d->amp = 0.5;
            d->tick = 0.1;
            const double pp = rng.bip() * 0.8;
            sk::panGains (pp, d->gL, d->gR);
            spatial.place (d->pz, pp * sk::pi, 0.3, d->gL, d->gR);
            if (spatial.binaural())
            {
                auto& o = objDrop[(size_t) (d - &drops[0])];
                o.reset();
                o.set (pp * sk::pi, 0.3, 1.5);
            }
        }

        void strike (bool forced)
        {
            Thunder* t = nullptr;
            for (auto& q : thunders) if (! q.on) { t = &q; break; }
            if (t == nullptr) return;
            const double D = std::max (0.1, stormDist * (0.75 + 0.5 * rng.uni()));
            const double brg = bearing + rng.bip() * 0.45;
            Flash* oldest = &flashes[0];
            for (auto& f : flashes) if (f.age > oldest->age) oldest = &f;
            *oldest = { 0.0, brg, D };

            const double delayS = trueDelay ? D * 1000.0 / 343.0 : 0.3 + D * 0.15;
            t->on = true;
            t->wait = (int) (delayS * sr);
            t->t = 0.0;
            t->dur = std::min (14.0, 2.5 + D * 1.1);
            t->nRolls = 3 + rng.below (NROLL - 2);
            for (int k = 0; k < t->nRolls; ++k)
            {
                t->rStart[k] = k == 0 ? 0.0 : rng.uni() * (0.3 + 0.55 * D) * (k < 3 ? 0.4 : 1.0);
                t->rAtt[k] = 0.03 + 0.25 * rng.uni() * std::min (1.0, D);
                t->rDec[k] = 0.3 + 1.2 * rng.uni() * (0.6 + 0.4 * std::min (D, 3.0));
                t->rAmp[k] = (k == 0 ? 1.0 : 0.35 + 0.65 * rng.uni());
            }
            const double cut = 70.0 + 3200.0 / (1.0 + D * 1.8);
            t->lpA_L.c = t->lpB_L.c = t->lpA_R.c = t->lpB_R.c = sk::lpCoef (cut, sr);
            t->crack = D < 2.5 ? (2.5 - D) * 0.26 : 0.0;
            t->crackLen = 0.06 + 0.1 * rng.uni();
            t->crackHp.c = sk::lpCoef (1200.0, sr);
            t->crackLp.c = sk::lpCoef (6000.0, sr);
            t->amp = std::pow (1.0 + D, -0.7) * (forced ? 1.0 : 0.6 + 0.4 * rng.uni()) * 1.3 * (0.5 + 0.5 * std::max (thunder, forced ? 0.6 : 0.0));
            const double jit = rng.bip() * 0.06;
            const double centre = std::sin (brg) * 0.8 * width + jit;
            const double roll = (rng.chance (0.5) ? 1.0 : -1.0) * (0.08 + 0.12 * std::min (1.0, D));
            t->pan0 = centre - roll * 0.5; t->pan1 = centre + roll * 0.5; t->panTick = 0;
            sk::panGains (sk::clampd (t->pan0, -1.0, 1.0), t->gL, t->gR);
            spatial.place (t->pzA, brg + jit - 0.12, 0.3, t->gL, 0.0);   // a little width across the sky
            spatial.place (t->pzB, brg + jit + 0.12, 0.3, 0.0, t->gR);
            if (spatial.binaural())
            {
                const auto ti = (size_t) (t - &thunders[0]);
                objThA[ti].reset(); objThB[ti].reset();
                objThA[ti].set (brg + jit - 0.12, 0.3, D * 1000.0);
                objThB[ti].set (brg + jit + 0.12, 0.3, D * 1000.0);
            }
            t->level = 0.0;
        }

        double sr = 48000.0;
        sk::Ring inRing;
        std::array<sk::Allpass, 4> smear;
        sk::Fdn8 reverb;
        sk::Limiter limiter;
        sk::Drift turb;
        sk::Env inEnv, smearEnv;
        sk::Shifter thSh;
        sk::Pink pinkL, pinkR, pinkL2, pinkR2;
        sk::Brown brownL, brownR;
        sk::Biquad bodyBpL, bodyBpR, howl1, howl2;
        sk::Lp1 roarL, roarR, airL, airR;
        int rainType = 0;
        sk::Lp1 bodyLpL, bodyLpR, washHp, washHp2, washLp, washLp2, rustleHp, flapLp, grainHp, revHp, rustleLp, rustleLp2;
        sk::Drift washDrift;
        double rustleEnv = 0.0, rustleTgt = 0.0, washMod = 1.0;
        sk::Lp1 outLpA, outLpB, outLpA2, outLpB2;
        sk::Occluder occL, occR;
        sk::Spatial spatial;
        sk::Bus ob, ib;
        sk::Pan windPanA, windPanB, howlPan, rustleL, rustleR, washL, washR, flapL, flapR;
        std::array<sk::Occluder, sk::MaxV> occV;
        // binaural: drops, gusts, howl and thunder rendered at the ears
        std::array<sk::BinObj, MAXD> objDrop;
        std::array<sk::BinObj, MAXT> objThA, objThB;
        sk::BinObj objWindA, objWindB, objHowlO, objHowlI;
        std::array<sk::Occluder, 2> occE;
        std::array<sk::Lp1, 2> lpEA, lpEB;
        std::array<sk::Lp1, sk::MaxV> lpVA, lpVB;
        sk::Rng rng, rngR;
        std::array<Drop, MAXD> drops {};
        std::array<Thunder, MAXT> thunders {};
        std::array<Flash, NFLASH> flashes {};
        std::array<DropMark, 12> shownDrops {};
        std::array<float, kNumParams> last {};
        bool dirty = true, trueDelay = true;
        int ctl = 0, gustState = 0, shelterIdx = 0, flipLeft = 0, dropMark = 0;
        double flipSign = 1.0, flapPh = 0.0, inL_ = 0.0, inR_ = 0.0;
        double gustEnv = 0, gustTimer = 1, gustPeak = 0, gustAtt = 1, gustDec = 2, speed = 0, windGL = 1, windGR = 1;
        double source = 0, wind = 0.5, gustK = 0.5, gustDir = -1.0, howl = 0.25, width = 0.9, rain = 0.4, dropSize = 0.5;
        double thunder = 0.3, stormDist = 4, bearing = 0.7, spaceK = 0.5, dryAmt = 0, levelLin = 1;
    };
}
