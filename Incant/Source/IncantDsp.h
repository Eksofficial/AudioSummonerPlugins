#pragma once

// Incant DSP: speak or chant, and it becomes a sorcerer's voice.
//
//   Pitch     - a YIN tracker follows the voice; the Resonance layer (two
//               tuned combs at the voice's pitch and its octave) sings along.
//               A new note gets fresh combs that cross-fade in (no sliding,
//               no glitching), and single-frame octave jumps are ignored.
//   Octaves   - Warband's Giants / Octave Up layers, refined: -2, -1 oct,
//               a fifth and +1 oct, each its own grain shifter
//   Ghost     - two doubles around your head: detuned, half whispered (noise
//               vocoder). Closeness brings them right up to your ears.
//   Sync      - how tightly the other voices follow the original: 100 % is
//               locked; lower lets each layer lag, drift in pitch and breathe
//               on its own, like separate singers
//   Shimmer   - Warband's FDN tail with a pitch shifter in its feedback, so
//               the tail climbs (or falls) as it rings
//   Power     - a charge that builds while you speak and drains in silence.
//               It pushes the layers, the shimmer, drive, brightness and width.
//   Character - dark and demonic to bright and angelic

#include "SkDsp.h"
#include "SkSpatial.h"
#include "IncantParams.h"
#include <array>

namespace inc
{
    class Dsp
    {
    public:
        static constexpr int NL = 4, HIST = 96, NVOC = 8;

        struct View
        {
            float f0 = 0, voiced = 0, charge = 0, power = 0, shimmer = 0, resonance = 0, ghost = 0;
            std::array<float, NL> layer {};
            std::array<float, HIST> pitchHist {};   // MIDI note numbers, 0 = unvoiced
            int histPos = 0;
            std::array<float, 2> ghostAngle {};
            float ghostClose = 0;
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            inRing.init ((int) (sr * 0.5));
            ghostRing.init ((int) (sr * 0.5));
            shimRing.init ((int) (sr * 0.25));
            for (auto& c : comb) c.init ((int) (sr / 25.0) + 8);
            for (auto& o : objLayer) o.prepare (sr);
            for (auto& o : objGhost) o.prepare (sr);
            objRes.prepare (sr);
            for (auto& d : layerDrift) d.set (sr, 2.5);
            for (auto& d : layerDrift2) d.set (sr, 1.7);
            ghostBass.c = ghostBass2.c = sk::lpCoef (240.0, sr);
            reverb.prepare (sr, 2.0, 2718u);
            limiter.prepare (sr);
            spatial.prepare (sr);
            dec = std::max (1, (int) std::round (sr / 12000.0));
            srD = sr / dec;
            det.assign ((size_t) DW * 2, 0.0f);
            diff.assign ((size_t) TMAX + 2, 0.0);
            speakEnv.set (sr, 0.01, 0.15);
            peakEnv.set (sr, 0.005, 2.5);
            const double cents[NL] = { -2400.0, -1200.0, 700.0, 1200.0 };
            for (int k = 0; k < NL; ++k)
            {
                layers[(size_t) k].sh.setWindow ((k < 2 ? 0.055 : 0.032) * sr);
                layers[(size_t) k].sh.setCents (cents[k]);
                layers[(size_t) k].lp.c = sk::lpCoef (k == 0 ? 1400.0 : (k == 1 ? 4000.0 : 7000.0), sr);
            }
            for (auto& g : ghosts) g.sh.setWindow (0.04 * sr);
            shimSh.setWindow (0.08 * sr);
            for (int b = 0; b < NVOC; ++b)
            {
                const double f = 350.0 * std::pow (6500.0 / 350.0, b / (double) (NVOC - 1));
                anaBp[(size_t) b].bandpass (sr, f, 3.5);
                synBp[(size_t) b].bandpass (sr, f, 3.5);
                vEnv[(size_t) b].set (sr, 0.003, 0.03);
            }
            ghostAp[0].init ((int) (0.0071 * sr)); ghostAp[1].init ((int) (0.0113 * sr));
            ghostAp[2].init ((int) (0.0083 * sr)); ghostAp[3].init ((int) (0.0131 * sr));
            ghostHp.c = sk::lpCoef (250.0, sr);
            ghostLp.c = ghostLp2.c = sk::lpCoef (7000.0, sr);
            ghostHp2.c = sk::lpCoef (250.0, sr);
            shimLp.c = sk::lpCoef (7500.0, sr);
            shimHp.c = sk::lpCoef (180.0, sr);
            for (auto& l : combLp) l.c = sk::lpCoef (5000.0, sr);
            combHp.c = sk::lpCoef (120.0, sr);
            reset();
        }

        void reset()
        {
            inRing.clear(); ghostRing.clear(); shimRing.clear();
            for (auto& c : comb) c.clear();
            reverb.reset(); limiter.reset();
            std::fill (det.begin(), det.end(), 0.0f);
            detPos = 0; decAcc = 0.0; decN = 0; hopCount = 0; ctl = 0;
            charge = 0.0; f0 = 0.0; period = sr / 110.0; voiced = false;
            for (auto& o : objLayer) o.reset();
            for (auto& o : objGhost) o.reset();
            objRes.reset();
            combGain = { 1.0, 0.0 }; combActive = 0; combPeriod = { sr / 110.0, sr / 110.0 };
            noteCount = 0; pendF = 0.0;
            layerLag = { 0.0, 0.0, 0.0, 0.0 };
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

        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;

            power      = v[pPower] / 100.0;
            chargeT    = v[pChargeTime];
            releaseT   = v[pRelease];
            layerAmt   = { v[pAbyss] / 100.0, v[pDeep] / 100.0, v[pFifth] / 100.0, v[pHigh] / 100.0 };
            ghostAmt   = v[pGhost] / 100.0;
            ghostMs    = v[pGhostOffset];
            resAmt     = v[pResonance] / 100.0;
            resFb      = 0.8 + 0.19 * (v[pResRing] / 100.0);
            shimAmt    = v[pShimmer] / 100.0;
            interval   = (int) std::floor (v[pInterval] + 0.5f);
            character  = v[pCharacter] / 100.0;
            width      = v[pWidth] / 100.0;
            dryAmt     = v[pDry] / 100.0;
            wetAmt     = v[pWet] / 100.0;
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));
            sync       = v[pSync] / 100.0;
            closeK     = v[pClose] / 100.0;
            ghostDist  = 2.0 * std::pow (0.08, closeK);        // 2 m .. 16 cm from your head

            const double ic[4] = { 1200.0, 700.0, 1900.0, -1200.0 };
            shimSh.setCents (ic[std::max (0, std::min (3, interval))]);
            reverb.set (1.6, v[pTail], 9000.0, 1.3);

            // character: dark/demonic (-) .. bright/angelic (+)
            const double c = character;
            chLow[0].lowShelf (sr, 250.0, c < 0 ? -c * 8.0 : -c * 4.0);
            chForm[0].peaking (sr, c < 0 ? 420.0 : 3000.0, 1.0, std::abs (c) * 4.0);
            for (int i = 1; i < sk::MaxV; ++i) { chLow[(size_t) i] = chLow[0]; chForm[(size_t) i] = chForm[0]; }
            baseBright = c > 0 ? c * 6.0 : c * 4.0;
            eDirty = true;

            const double pans[NL] = { 0.0, -0.35, 0.45, 0.6 };
            for (int k = 0; k < NL; ++k)
            {
                auto& L = layers[(size_t) k];
                sk::panGains (pans[k] * width, L.gL, L.gR);
                spatial.place (L.pz, pans[k] * width * sk::pi * 0.5, 0.0, L.gL, L.gR);
            }
            // the ghosts stand around you; the resonance sings from the centre
            const double ghk = ghostAmt * 1.2 * 0.7071;
            spatial.place (ghostPanA, -2.3, 0.0, ghk, 0.0);
            spatial.place (ghostPanB, 2.3, 0.0, 0.0, ghk);
            spatial.place (resPan, 0.0, 0.0, 1.0, 1.0);
            dirty = false;
            brightDirty = true;
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            const double x = 0.5 * (inL + inR);
            const bool st = spatial.stereo(), bin = spatial.binaural();
            spatial.begin (bus);
            inRing.push (x);
            analyse (x);
            if (++ctl >= kCtl) { ctl = 0; control(); }

            const double pm = powerMul;   // 0.4 .. 1.6 with full power

            // ---- octave layers ----
            for (int k = 0; k < NL; ++k)
            {
                auto& L = layers[(size_t) k];
                if (layerAmt[(size_t) k] < 0.001) { L.level *= 0.999; continue; }
                layerLag[(size_t) k] += (lagTgt[(size_t) k] - layerLag[(size_t) k]) * 0.0004;
                double s = L.lp.process (L.sh.process (inRing, 1.0 + layerLag[(size_t) k])) * layerAmt[(size_t) k] * pm * (k == 0 ? 1.3 : 1.0) * L.breath;
                L.level = 0.999 * L.level + 0.001 * std::abs (s);
                if (bin) objLayer[(size_t) k].process (s, 1.0, bus.earL, bus.earR);
                else bus.add (s, L.pz);
            }

            // ---- ghost double: detuned, half whispered, wide ----
            double wh = 0.0;
            if (ghostAmt > 0.001)
                for (int b = 0; b < NVOC; ++b)
                    wh += synBp[(size_t) b].process (rng.bip()) * vEnv[(size_t) b].process (anaBp[(size_t) b].process (x));
            ghostRing.push (wh * 7.0);
            if (ghostAmt > 0.001)
            {
                const double dL = ghostMs * 0.001 * sr, dR = ghostMs * 1.37 * 0.001 * sr;
                const double sL = ghosts[0].sh.process (inRing, dL) * 0.6 + ghostRing.read (dL) * 0.5;
                const double sR = ghosts[1].sh.process (inRing, dR) * 0.6 + ghostRing.read (dR) * 0.5;
                double a = ghostAp[1].process (ghostAp[0].process (sL, 0.5), 0.5);
                double b = ghostAp[3].process (ghostAp[2].process (sR, 0.5), 0.5);
                a = ghostLp.process (a); a -= ghostHp.process (a);
                b = ghostLp2.process (b); b -= ghostHp2.process (b);
                // closeness: wider, warmer (proximity), and right at the ears in binaural
                if (! bin) { a += ghostBass.process (a) * closeK; b += ghostBass2.process (b) * closeK; }   // (binaural objects do their own)
                const double gw = std::min (1.0, (0.3 + 0.7 * width * (0.8 + 0.2 * pm)) * (1.0 - closeK) + closeK);
                const double gL = (a * (0.5 + 0.5 * gw) + b * (0.5 - 0.5 * gw)) * ghostAmt * 1.2;
                const double gR = (b * (0.5 + 0.5 * gw) + a * (0.5 - 0.5 * gw)) * ghostAmt * 1.2;
                ghostLevel = 0.999 * ghostLevel + 0.001 * std::abs (gL + gR);
                if (st) { bus.v[0] += gL; bus.v[1] += gR; }
                else if (bin)
                {
                    objGhost[0].process (a, ghostAmt * 0.95, bus.earL, bus.earR);
                    objGhost[1].process (b, ghostAmt * 0.95, bus.earL, bus.earR);
                }
                else { bus.add (a, ghostPanA); bus.add (b, ghostPanB); }
            }

            // ---- resonance: combs tuned to the voice's pitch and its octave ----
            double res = 0.0;
            if (resAmt > 0.001)
            {
                // two pairs of combs (pitch + octave): the active pair is fed,
                // the other one rings out, and they cross-fade on a new note
                const double xin = (x - combHp.process (x)) * resGate;
                for (int set = 0; set < 2; ++set)
                {
                    combGain[(size_t) set] += ((set == combActive ? 1.0 : 0.0) - combGain[(size_t) set]) * combFade;
                    if (combGain[(size_t) set] < 1.0e-4 && set != combActive) continue;
                    const double feed = set == combActive ? xin : 0.0;
                    double part = 0.0;
                    for (int k = 0; k < 2; ++k)
                    {
                        const int ci = set * 2 + k;
                        const double d = std::max (2.0, (k == 0 ? combPeriod[(size_t) set] : combPeriod[(size_t) set] * 0.5) - 1.0);
                        const double fb = combLp[(size_t) ci].process (comb[(size_t) ci].read (d));
                        comb[(size_t) ci].push (std::tanh (feed + fb * resFb));
                        part += fb * (k == 0 ? 1.0 : 0.7);
                    }
                    res += part * combGain[(size_t) set];
                }
                res *= (1.0 - resFb) * 2.2 * resAmt * pm;
                resLevel = 0.999 * resLevel + 0.001 * std::abs (res);
            }

            if (st) { bus.v[0] += res; bus.v[1] += res; }
            else if (bin) objRes.process (res, 1.0, bus.earL, bus.earR);
            else bus.add (res, resPan);

            // ---- character, power drive and brightness on the wet bus ----
            if (bin)
            {
                // the objects get the same character and drive as the speakers
                double el = chBrightE[0].process (chFormE[0].process (chLowE[0].process (bus.earL)));
                double er = chBrightE[1].process (chFormE[1].process (chLowE[1].process (bus.earR)));
                if (drive > 1.001) { el = sk::sat (el * drive) / std::sqrt (drive); er = sk::sat (er * drive) / std::sqrt (drive); }
                bus.earL = el; bus.earR = er;
            }
            for (int i = 0; i < bus.n; ++i)
            {
                double y = chBright[(size_t) i].process (chForm[(size_t) i].process (chLow[(size_t) i].process (bus.v[i])));
                if (drive > 1.001) y = sk::sat (y * drive) / std::sqrt (drive);
                bus.v[i] = y;
            }

            // ---- shimmer tail ----
            const double send = (0.5 * (st ? bus.v[0] + bus.v[1] : bus.sum() + (bus.earL + bus.earR) * 0.7071) + x * 0.35) * (0.25 + 0.75 * shimAmt) * (0.6 + 0.4 * pm);
            const double back = shimLp.process (shimSh.process (shimRing, 1.0));
            const double loop = std::tanh ((back - shimHp.process (back)) * shimAmt * 0.6 * (0.7 + 0.3 * pm));
            double rL = 0.0, rR = 0.0, lines[8];
            reverb.processMulti (send + loop, lines, rL, rR);
            shimRing.push (0.5 * (rL + rR));
            shimLevel = 0.9995 * shimLevel + 0.0005 * std::abs (rL + rR);
            const double rk = 0.25 + 0.9 * shimAmt;

            for (auto& l : lines) l *= rk;
            spatial.begin (tailBus);
            spatial.reverb (tailBus, lines, rL * rk, rR * rk);
            bus.mix (tailBus);
            bus.scaleAll (wetAmt);
            bus.dryL = inL * dryAmt;
            bus.dryR = inR * dryAmt;
            spatial.render (bus, out);
            limiter.process (out, spatial.outputs());
        }

        void fillView (View& vw) const
        {
            vw.f0 = (float) f0;
            vw.voiced = voiced ? 1.0f : 0.0f;
            vw.charge = (float) charge;
            vw.power = (float) power;
            vw.shimmer = (float) std::min (1.0, shimLevel * 10.0);
            vw.resonance = (float) std::min (1.0, resLevel * 30.0);
            vw.ghost = (float) std::min (1.0, ghostLevel * 15.0);
            for (int k = 0; k < NL; ++k) vw.layer[(size_t) k] = (float) std::min (1.0, layers[(size_t) k].level * 20.0);
            vw.pitchHist = hist;
            vw.histPos = histPos;
            vw.ghostAngle = { (float) ghostAz[0], (float) ghostAz[1] };
            vw.ghostClose = (float) closeK;
        }

    private:
        static constexpr int kCtl = 64, DW = 512, TMIN = 10, TMAX = 240, HOP = 256;

        struct Layer { sk::Shifter sh; sk::Lp1 lp; double gL = 1, gR = 1, level = 0, breath = 1; sk::Pan pz; };
        struct Ghost { sk::Shifter sh; double ph = 0, orbit = 0; };

        // YIN pitch tracking on a 12 kHz copy of the input.
        inline void analyse (double x)
        {
            const double e = speakEnv.process (x);
            peakEnv.process (x);
            decAcc += x;
            if (++decN >= dec)
            {
                const float s = (float) (decAcc / dec);
                det[(size_t) detPos] = s;
                det[(size_t) (detPos + DW)] = s;
                detPos = (detPos + 1) % DW;
                decAcc = 0.0; decN = 0;
            }
            if (++hopCount >= HOP)
            {
                hopCount = 0;
                if (e > 0.002) yin();
                else voiced = false;
            }
        }

        void yin()
        {
            const float* buf = det.data() + detPos;   // the last DW samples, oldest first
            const int W = DW - TMAX;
            double run = 0.0;
            diff[0] = 1.0;
            int best = -1;
            for (int tau = 1; tau <= TMAX; ++tau)
            {
                double d = 0.0;
                for (int i = 0; i < W; ++i) { const double q = buf[i] - buf[i + tau]; d += q * q; }
                run += d;
                diff[(size_t) tau] = d * tau / std::max (run, 1.0e-12);
                if (best < 0 && tau > TMIN + 1 && diff[(size_t) (tau - 1)] < 0.18 && diff[(size_t) (tau - 1)] <= diff[(size_t) tau])
                    best = tau - 1;
            }
            if (best < 0) { voiced = false; return; }
            // parabolic refinement
            const double a = diff[(size_t) (best - 1)], b = diff[(size_t) best], c = diff[(size_t) (best + 1)];
            const double den = a - 2.0 * b + c;
            const double tau = best + (std::abs (den) > 1.0e-12 ? 0.5 * (a - c) / den : 0.0);
            const double f = srD / tau;
            if (f < 50.0 || f > 1100.0) { voiced = false; return; }
            // a lone frame an octave away is almost always a tracking error
            if (voiced && f0 > 0.0)
            {
                const double r = std::abs (std::log2 (f / f0));
                if (std::abs (r - 1.0) < 0.08 && ++octaveMiss < 3) return;
            }
            octaveMiss = 0;
            voiced = true;
            f0 = f0 <= 0.0 ? f : f0 * std::pow (f / f0, 0.5);
        }

        void control()
        {
            const double dt = kCtl / sr;

            // the resonance follows the tracked pitch: small moves glide, a new
            // note (over ~1.5 semitones, held for a moment) gets fresh combs
            combFade = 1.0 - std::exp (-1.0 / (0.035 * sr));
            resGate += ((voiced ? 1.0 : 0.0) - resGate) * (voiced ? 0.3 : 0.05);
            if (voiced && f0 > 0.0)
            {
                const double want = sr / f0;
                auto& cur = combPeriod[(size_t) combActive];
                const double semis = 12.0 * std::abs (std::log2 (want / cur));
                if (semis < 1.5) { cur += (want - cur) * 0.08; noteCount = 0; }
                else if (++noteCount >= 10)
                {
                    combActive = 1 - combActive;
                    combPeriod[(size_t) combActive] = want;
                    for (int k = 0; k < 2; ++k) comb[(size_t) (combActive * 2 + k)].clear();
                    noteCount = 0;
                }
            }
            period = combPeriod[(size_t) combActive];

            // power: charge while speaking, drain in silence
            const bool speaking = speakEnv.v > std::max (0.002, peakEnv.v * 0.12);
            if (speaking) charge = std::min (1.0, charge + dt / std::max (chargeT, 0.05));
            else charge = std::max (0.0, charge - dt / std::max (releaseT, 0.05));
            const double pc = power * charge;
            powerMul = 1.0 + power * (2.0 * charge - 1.0) * 0.6;
            drive = 1.0 + 5.0 * pc * pc;

            const double bright = baseBright + 6.0 * pc;
            if (brightDirty || std::abs (bright - lastBright) > 0.25)
            {
                chBright[0].highShelf (sr, 5000.0, bright);
                for (int i = 1; i < sk::MaxV; ++i) chBright[(size_t) i] = chBright[0];
                eDirty = true;
                lastBright = bright;
                brightDirty = false;
            }

            // ghost drift
            for (int k = 0; k < 2; ++k)
            {
                auto& g = ghosts[(size_t) k];
                g.ph += dt * (0.13 + 0.07 * k);
                if (g.ph >= 1.0) g.ph -= 1.0;
                g.sh.setCents ((k == 0 ? -1.0 : 1.0) * (6.0 + 10.0 * (0.5 + 0.5 * sk::sin01 (g.ph))) * (0.4 + 2.2 * (1.0 - sync)));
            }

            // sync: how loosely each layer follows you (its own lag, pitch drift
            // and breathing). At 100 % they are locked to the original.
            {
                const double loose = 1.0 - sync;
                const double lagMs[NL] = { 70.0, 38.0, 55.0, 26.0 };
                const double driftC[NL] = { 22.0, 16.0, 14.0, 12.0 };
                const double baseC[NL] = { -2400.0, -1200.0, 700.0, 1200.0 };
                for (int k = 0; k < NL; ++k)
                {
                    const double d1 = layerDrift[(size_t) k].process (rng, kCtl), d2 = layerDrift2[(size_t) k].process (rng, kCtl);
                    lagTgt[(size_t) k] = loose * lagMs[k] * (0.5 + d1) * 0.001 * sr;
                    layers[(size_t) k].sh.setCents (baseC[k] + loose * driftC[k] * (d2 - 0.5) * 2.0);
                    layers[(size_t) k].breath = 1.0 - loose * 0.45 * d1 * d1;
                }
            }

            // the ghosts wander around your head (binaural), one each side
            for (int k = 0; k < 2; ++k)
            {
                auto& gh = ghosts[(size_t) k];
                gh.orbit += dt * (0.05 + 0.03 * k) * (0.4 + 0.6 * (1.0 - sync));
                if (gh.orbit >= 1.0) gh.orbit -= 1.0;
                ghostAz[(size_t) k] = (k == 0 ? -1.0 : 1.0) * (1.55 + 0.95 * sk::sin01 (gh.orbit));   // ear .. behind .. front
            }
            if (spatial.binaural())
            {
                for (int k = 0; k < 2; ++k) objGhost[(size_t) k].set (ghostAz[(size_t) k], 0.0, ghostDist);
                const double pans[NL] = { 0.0, -0.35, 0.45, 0.6 };
                for (int k = 0; k < NL; ++k) objLayer[(size_t) k].set (pans[k] * width * sk::pi * 0.5, 0.0, 1.6);
                objRes.set (0.0, 0.0, 1.0);
                if (eDirty)
                {
                    for (int e = 0; e < 2; ++e) { chLowE[(size_t) e] = chLow[0]; chFormE[(size_t) e] = chForm[0]; chBrightE[(size_t) e] = chBright[0]; }
                    eDirty = false;
                }
            }

            // pitch history for the circle
            if (++histTick >= (int) (0.05 * sr / kCtl))
            {
                histTick = 0;
                hist[(size_t) histPos] = voiced && f0 > 0.0 ? (float) (69.0 + 12.0 * std::log2 (f0 / 440.0)) : 0.0f;
                histPos = (histPos + 1) % HIST;
            }
        }

        double sr = 48000.0, srD = 12000.0;
        int dec = 4;
        sk::Ring inRing, ghostRing, shimRing;
        std::array<sk::Ring, 4> comb;
        std::array<sk::Lp1, 4> combLp;
        std::array<double, 2> combGain { 1.0, 0.0 }, combPeriod { 436.0, 436.0 };
        int combActive = 0, noteCount = 0, octaveMiss = 0;
        double combFade = 0.0006, resGate = 0.0, pendF = 0.0;
        std::array<sk::BinObj, NL> objLayer;
        std::array<sk::BinObj, 2> objGhost;
        sk::BinObj objRes;
        std::array<sk::Drift, NL> layerDrift, layerDrift2;
        std::array<double, NL> layerLag {}, lagTgt {};
        std::array<double, 2> ghostAz { -1.6, 1.6 };
        std::array<sk::Biquad, 2> chLowE, chFormE, chBrightE;
        sk::Lp1 ghostBass, ghostBass2;
        double sync = 0.8, closeK = 0.4, ghostDist = 0.73;
        bool eDirty = true;
        sk::Lp1 combHp, ghostHp, ghostLp, ghostHp2, ghostLp2, shimLp, shimHp;
        sk::Fdn8 reverb;
        sk::Limiter limiter;
        sk::Shifter shimSh;
        sk::Env speakEnv, peakEnv;
        sk::Rng rng;
        std::array<Layer, NL> layers {};
        std::array<Ghost, 2> ghosts {};
        std::array<sk::Allpass, 4> ghostAp;
        std::array<sk::Biquad, NVOC> anaBp, synBp;
        std::array<sk::Env, NVOC> vEnv;
        std::array<sk::Biquad, sk::MaxV> chLow, chForm, chBright;
        sk::Spatial spatial;
        sk::Bus bus, tailBus;
        sk::Pan ghostPanA, ghostPanB, resPan;
        std::vector<float> det;
        std::vector<double> diff;
        std::array<float, HIST> hist {};
        std::array<float, kNumParams> last {};
        int detPos = 0, decN = 0, hopCount = 0, ctl = 0, histPos = 0, histTick = 0, interval = 0;
        double decAcc = 0.0;
        bool dirty = true, voiced = false, brightDirty = true;

        double power = 0.5, chargeT = 2.5, releaseT = 1.5, ghostAmt = 0.35, ghostMs = 28, resAmt = 0.25, resFb = 0.9;
        std::array<double, NL> layerAmt { 0.0, 0.4, 0.0, 0.15 };
        double shimAmt = 0.3, character = 0, width = 0.7, dryAmt = 0.85, wetAmt = 0.8, baseBright = 0, lastBright = -99;
        double charge = 0, powerMul = 1, drive = 1, f0 = 0, period = 400;
        double ghostLevel = 0, resLevel = 0, shimLevel = 0;
    };
}
