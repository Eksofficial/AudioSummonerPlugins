#pragma once

// Anvil DSP (plain C++, no JUCE): a multiband transient shaper with a saturator in every band.
//
// The sound is split into four bands by three Linkwitz-Riley (24 dB per octave) crossovers; the bands add back flat (the two outer branches carry the
// all-pass of the crossover they do not cross). In every band and every channel two followers run on the band's level: a fast one and a slow one. The
// attack is the fast level running ahead of the slow one (in dB), so there is no threshold. A band's gain, in dB, is
//     Attack x Range x attack            (the hit)   +   Sustain x Range x (1 - attack) x presence      (the body: not while it is below Floor)
// and a slow smoothing keeps it clean. The gains of the channels are averaged (Linked), kept apart (Dual) or taken on the middle and the sides.
// The saturator (Tape, Tube, Diode, Fold) runs on the band either before or after the shaper; its drive can follow the hit (Hit Sat). Oversampling is
// done on the distortion's own part only: out = delayed band + the saturation's residue (what the saturator adds), so with Drive 0 the band passes
// bit for bit (a fixed delay of 20 samples). 1.11.0: 4x oversampling with an 81-tap Kaiser filter (aliases about 80 dB down from 30 kHz). Then Mix, Delta, Output and a look-ahead limiter on every pair.
// processMulti: in = 8 slots (L R C LFE Ls Rs Lsr Rsr), numIn = 1, 2, 6 or 8; out = the same slots.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "AnvilParams.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace anv
{
    class Dsp
    {
    public:
        enum Command { cmdNone = 0, cmdAnalyse = 1, cmdStopAnalyse = 2 };      // Analyse: listen to the input to place the crossovers (AUTO PLACE)
        static constexpr int kSpecN = 32;                          // the listening bank: 32 log-spaced bands from 30 Hz to 14 kHz
        static constexpr double kSpecLo = 30.0, kSpecHi = 14000.0;
        static constexpr double kInMax = 1000.0;                   // +60 dBFS: a wild input sample is held here, or the followers and the limiter stay away for many seconds
        static constexpr int kDelay = 20;                          // samples: the oversampler's round trip (1.11.0: 4x, was 2x and 7 samples)
        struct View
        {
            std::array<float, 4> gainDb {}, hit {}, drive {}, level {};   // per band: the gain it has now (dB), how much of an attack it is in (0..1), the drive now (0..1), its peak
            int slots = 2;
            float intens = 0.0f, rate = 0.0f, busyNorm = 0.0f;                  // the Intensity now, the hits in the last two seconds, how far Busy Mix is tightening
            std::array<float, 4> effAtk {}, effSus {}, effDrv {}, effLvl {};   // each band's Attack, Sustain, Drive (percent) and Level (dB) with the Intensity map and Busy Mix applied
            int weapon = 0;
            float inLevel = 0.0f, outLevel = 0.0f;
            float x[3] = { 150.0f, 900.0f, 4500.0f };
            bool analysing = false; float anaSec = 0.0f;                       // AUTO PLACE: listening now, and the seconds of sound heard so far
            std::array<float, kSpecN> spec {};                                 // the energy heard in each listening band
        };

        // AUTO PLACE: where the three crossovers should go for a heard spectrum (energy per listening band). The content is weighed in dB above 50 dB under
        // the loudest band, the three crossovers cut that weight in four equal parts along the frequency axis, then each is moved (up to about 3/4 of an
        // octave) to the quietest nearby spot so the split falls in a valley. Pure function, plain numbers (tests, window).
        struct Placement { bool ok = false; float x[3] = { 150.0f, 900.0f, 4500.0f }; };
        static double specFreq (double idx) { return kSpecLo * std::pow (kSpecHi / kSpecLo, idx / (double) (kSpecN - 1)); }
        static Placement autoPlace (const float* e)
        {
            Placement out;
            double emax = 0.0; for (int k = 0; k < kSpecN; ++k) emax = std::max (emax, (double) e[k]);
            if (! (emax > 1.0e-12)) return out;
            double db[kSpecN], w[kSpecN], cum[kSpecN + 1] = {};
            for (int k = 0; k < kSpecN; ++k)
            {
                db[k] = 10.0 * std::log10 (std::max ((double) e[k], emax * 1.0e-9) / emax);
                w[k] = std::clamp ((db[k] + 50.0) / 50.0, 0.0, 1.0); cum[k + 1] = cum[k] + w[k];
            }
            if (cum[kSpecN] < 3.0) return out;
            double idx[3];
            for (int j = 0; j < 3; ++j)
            {
                const double T = cum[kSpecN] * (j + 1) * 0.25; int k = 0;
                while (k < kSpecN - 1 && cum[k + 1] < T) ++k;
                const double fr = w[k] > 1.0e-9 ? std::clamp ((T - cum[k]) / w[k], 0.0, 1.0) : 0.5;
                idx[j] = (double) k + fr - 0.5;                                      // band k is centred on its own index
            }
            // the valley: the quietest of the smoothed bands near each target, a little penalised by the distance
            double sm[kSpecN];
            for (int k = 0; k < kSpecN; ++k) sm[k] = (db[std::max (0, k - 1)] + db[k] * 2.0 + db[std::min (kSpecN - 1, k + 1)]) * 0.25;
            int prev = -2;
            for (int j = 0; j < 3; ++j)
            {
                const int room = 2 * (2 - j);                                             // leave bands for the crossovers still to come
                const int minK = prev + 2, maxK = std::max (minK, kSpecN - 1 - room);       // at least two bands (1.4 x) apart
                const int t = std::clamp ((int) std::lround (idx[j]), minK, maxK); int best = t; double bs = sm[t];
                for (int k = std::max (minK, t - 3); k <= std::min (maxK, t + 3); ++k)
                {
                    const double sc = sm[k] + 0.6 * std::abs (k - t);
                    if (sc < bs - 1.5) { bs = sc; best = k; }
                }
                idx[j] = best == t && t == (int) std::lround (idx[j]) ? idx[j] : (double) best;
                prev = (int) std::lround (idx[j]);
            }
            static const double lo[3] = { 40.0, 200.0, 1500.0 }, hi[3] = { 400.0, 3000.0, 12000.0 };
            double f[3];
            for (int j = 0; j < 3; ++j) f[j] = std::clamp (specFreq (std::clamp (idx[j], 0.0, (double) (kSpecN - 1))), lo[j], hi[j]);
            f[1] = std::max (f[1], f[0] * 1.25); f[2] = std::max (f[2], f[1] * 1.25);
            f[1] = std::min (f[1], hi[1]); f[2] = std::clamp (f[2], lo[2], hi[2]);
            for (int j = 0; j < 3; ++j) out.x[j] = (float) std::round (f[j]);
            out.ok = true; return out;
        }

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            for (auto& l : lim) l.prepare (sr, 1.5, 80.0, true);
            for (int i = 0; i < kNumParams; ++i) pv[(size_t) i] = kParams[i].def;
            {   // the 4x low-pass: a Kaiser-windowed sinc (beta 7.86, about 80 dB), cut at the base Nyquist, passing to 0.375 of the rate and stopping from 0.625
                auto i0 = [] (double x) { double t = 1.0, s = 1.0; for (int k = 1; k < 30; ++k) { t *= (x / (2.0 * k)) * (x / (2.0 * k)); s += t; } return s; };
                const double beta = 7.857, den = i0 (beta); double s = 0.0;
                for (int k = 0; k < kTaps; ++k)
                {
                    const double n = (double) (k - kTaps / 2), x = n * 0.25 * 3.14159265358979323846, r = 2.0 * k / (kTaps - 1) - 1.0;
                    coef[k] = (n == 0.0 ? 0.25 : 0.25 * std::sin (x) / x) * i0 (beta * std::sqrt (std::max (0.0, 1.0 - r * r))) / den; s += coef[k];
                }
                for (auto& c : coef) c /= s;
                for (int m = 0; m < 4; ++m) for (int k = 0; k < kUpW; ++k) { const int j = m + 4 * k; coefU[m][kUpW - 1 - k] = j < kTaps ? coef[j] : 0.0; }
                for (int j = 0; j < kDnW; ++j) coefD[kDnW - 1 - j] = j < kTaps ? coef[j] : 0.0;
            }
            (void) antider (0, 0.0);                                   // fill the curve tables here: on first use they took about 20 ms on the audio thread
            ana = false; smK = 1.0 - sk::timeCoef (0.010, sr);
            dcK = 1.0 - 240.0 / sr;                                    // the residue's DC blocker: about 38 Hz at every rate (was 0.995 at every rate: 153 Hz at 192 kHz)
            onStep = 1.0 / (0.003 * sr); xfStep = 1.0 / (0.010 * sr);   // a saturator fades in and out over 3 ms when it starts or stops (Drive or Sat Blend to 0); a new type crossfades over 10 ms
            reset();
        }
        void reset()
        {
            for (auto& c : ch) c = Chan();
            for (auto& l : lim) l.reset();
            xS[0] = x1; xS[1] = x2; xS[2] = x3; xMoving = false; setupCrossovers();
            inPk = outPk = 0.0; tick = 0; intS = busyS = rate = 0.0; hitOn = false; msFlip = 0; lfeS = 0.0; lfeWarm = 0;
            for (auto& x : lfeRaw) x = 0.0;
            for (int i = 0; i < 4; ++i) vGain[i] = vHit[i] = vDrive[i] = vLvl[i] = 0.0;
            cached = false; snapped = false; ran = false;               // the next setParams takes every dial at once, as after prepare()
        }
        void regenerate (unsigned int) {}
        void setOutput (sk::OutMode, double) {}
        void command (int c)
        {
            if (c == cmdAnalyse)
            {
                for (int k = 0; k < kSpecN; ++k)
                {
                    anaBank[k].bandpass (sr, specFreq (k), 5.0); anaBank[k].reset(); anaE[k] = 0.0;
                }
                anaEnv = 0.0; anaSamples = 0.0; ana = true;
            }
            else if (c == cmdStopAnalyse) ana = false;
        }
        void setTransport (double, double, bool) {}
        // for a host that has a limiter of its own (Cabal's Transient): no limiter and none of its delay. On in Anvil itself.
        void setLimiter (bool on) { limOn = on; }
        int getLatencySamples() const { return kDelay + (limOn ? lim[0].latency() : 0); }
        int maxLatencySamples() const { return getLatencySamples(); }

        void setParams (const float* v)
        {
            if (cached && std::memcmp (v, last, sizeof last) == 0) return;
            std::memcpy (last, v, sizeof last); cached = true;
            for (int i = 0; i < 4; ++i)
            {
                atkB[i] = v[pAtk0 + i] * 0.01; susB[i] = v[pSus0 + i] * 0.01; drvB[i] = v[pDrv0 + i] * 0.01; lvlB[i] = v[pLvl0 + i];
                atk[i] = atkB[i]; sus[i] = susB[i]; drv[i] = drvB[i]; lvl[i] = sk::dbToLin (lvlB[i]);
                type[i] = std::clamp ((int) (v[pType0 + i] + 0.5f), 0, kTypes - 1); depth[i] = v[pDepth0 + i] * 0.01;
                muted[i] = v[pMute0 + i] > 0.5f; solo[i] = v[pSolo0 + i] > 0.5f;
            }
            weapon = std::clamp ((int) (v[pWeapon] + 0.5f), 0, 5); intTgt = v[pIntens] * 0.01; busyAmt = v[pBusy] * 0.01;
            for (int i = 0; i < 4; ++i)
            {
                const float* gr = weapon > 0 ? kWeaponGrid[weapon] : nullptr;
                gA[i] = (gr ? gr[i] : v[pIgA0 + i]) * 0.01; gS[i] = (gr ? gr[4 + i] : v[pIgS0 + i]) * 0.01;
                gD[i] = (gr ? gr[8 + i] : v[pIgD0 + i]) * 0.01; gL[i] = (gr ? gr[12 + i] : v[pIgL0 + i]) * 0.06;     // gL in dB at Intensity 100
            }
            dynMap = intTgt > 0.0 || intS > 1.0e-4 || busyAmt > 0.0 || busyS > 1.0e-4;
            anySolo = solo[0] || solo[1] || solo[2] || solo[3];
            x1 = v[pX1]; x2 = std::max ((double) v[pX2], x1 * 1.25); x3 = std::max ((double) v[pX3], x2 * 1.25);
            speed = std::pow (2.0, (50.0 - v[pSpeed]) / 25.0);
            mix = v[pMix] * 0.01; outG = sk::dbToLin (v[pOutput]);
            satAfter = v[pSatPos] > 0.5f; hitSat = v[pHitSat] * 0.01; satMix = v[pSatMix] * 0.01; over = v[pOver] > 0.5f;
            range = v[pRange]; floorDb = v[pFloor]; fastMs = v[pFast]; slowMs = v[pSlow];
            {   // a switch into or out of Mid / Side: the filters' and delays' memories are carried over into the new pair (they are linear), so it does not click
                const int nm = std::clamp ((int) (v[pStMode] + 0.5f), 0, 2);
                if (ran && (nm == 2) != (stMode == 2)) msFlip = nm == 2 ? 1 : -1;
                stMode = nm;
            }
            centreAmt = v[pCentre] * 0.01; rearAmt = v[pRear] * 0.01; lfeOn = v[pLfe] > 0.5f; delta = v[pDelta] > 0.5f;
            for (auto& l : lim) l.setCeiling (sk::dbToLin (v[pCeiling]));
            if (! snapped || ! ran)
            {   // the first values after a start: no glide (the Intensity map too: the first hit of a render used to be lighter than the next)
                intS = intTgt;
                for (int i = 0; i < 4; ++i) if (intS > 0.0) { drv[i] = std::clamp (drvB[i] + gD[i] * intS, 0.0, 1.0); lvl[i] = sk::dbToLin (lvlB[i] + gL[i] * intS); }
                xS[0] = x1; xS[1] = x2; xS[2] = x3; xMoving = false; setupCrossovers();
                centreS = centreAmt; rearS = rearAmt; hitSatS = hitSat; posS = satAfter ? 1.0 : 0.0; overS = over ? 1.0 : 0.0; deltaS = delta ? 1.0 : 0.0; lfeS = lfeOn ? 1.0 : 0.0; lfeWarm = 0;
                for (int i = 0; i < 4; ++i) depthS[i] = depth[i];
                for (int i = 0; i < 4; ++i) { lvlS[i] = lvl[i]; drvS[i] = drv[i]; audS[i] = (anySolo ? solo[i] : ! muted[i]) ? 1.0 : 0.0; } mixS = mix; outS = outG; satMixS = satMix; snapped = true;
            }
            if (xS[0] != x1 || xS[1] != x2 || xS[2] != x3) xMoving = true;       // the crossovers glide there (a jump clicked)
            static const double bs[4] = { 4.0, 2.0, 1.0, 0.6 };      // the lows need longer followers (a bass cycle is long)
            for (int i = 0; i < 4; ++i)
            {
                const double s = bs[i] * speed;
                fA[i] = sk::timeCoef (fastMs * 0.001 * s, sr); fR[i] = sk::timeCoef (std::max (5.0, fastMs * 6.0) * 0.001 * s, sr);
                sA[i] = sk::timeCoef (slowMs * 0.001 * s, sr); sR[i] = sk::timeCoef (slowMs * 3.0 * 0.001 * s, sr);
                gK[i] = sk::timeCoef (0.002 * s, sr);
            }
            hitK = sk::timeCoef (0.002, sr);
            holdN[0] = (int) (sr / (2.0 * 40.0)); holdN[1] = (int) (sr / (2.0 * 80.0));      // band 1 holds half as long (half a cycle of 80 Hz) so a fast-falling tail keeps its level
            intK = sk::timeCoef (0.02, sr); busyK = sk::timeCoef (0.05, sr); rateDecay = std::exp (-1.0 / (2.0 * sr));
        }

        void fillView (View& v) const
        {
            for (int i = 0; i < 4; ++i) { v.gainDb[(size_t) i] = (float) vGain[i]; v.hit[(size_t) i] = (float) vHit[i]; v.drive[(size_t) i] = (float) vDrive[i]; v.level[(size_t) i] = (float) std::min (1.0, vLvl[i]); }
            v.intens = (float) intS; v.rate = (float) rate; v.busyNorm = (float) busyS; v.weapon = weapon;
            for (int i = 0; i < 4; ++i) { v.effAtk[(size_t) i] = (float) (atk[i] * 100.0); v.effSus[(size_t) i] = (float) (sus[i] * 100.0); v.effDrv[(size_t) i] = (float) (drv[i] * 100.0); v.effLvl[(size_t) i] = (float) (20.0 * std::log10 (std::max (1.0e-6, lvl[i]))); }
            v.slots = slotsUsed; v.inLevel = (float) std::min (1.0, inPk); v.outLevel = (float) std::min (1.0, outPk);
            v.x[0] = (float) x1; v.x[1] = (float) x2; v.x[2] = (float) x3;
            v.analysing = ana; v.anaSec = (float) (anaSamples / sr);
            for (int k = 0; k < kSpecN; ++k) v.spec[(size_t) k] = (float) anaE[k];
        }

        void processMulti (const double* in, int numIn, double* out)
        {
            const int n = numIn >= 8 ? 8 : (numIn >= 6 ? 6 : std::max (1, std::min (2, numIn)));
            slotsUsed = n;
            if (dynMap)
            {
                intS = intTgt + intK * (intS - intTgt);
                const double rn = std::clamp ((rate - 1.7) / 4.5, 0.0, 1.0);          // one hit a second or slower: nothing; five or more in two seconds: all
                busyS = busyAmt * rn + busyK * (busyS - busyAmt * rn);
                for (int i = 0; i < 4; ++i)
                {
                    atk[i] = std::clamp (atkB[i] + gA[i] * intS, -1.0, 1.0);
                    sus[i] = std::clamp (susB[i] + gS[i] * intS - (i == 0 ? 0.9 * busyS : (i == 1 ? 0.6 * busyS : 0.0)), -1.0, 1.0);
                    drv[i] = std::clamp (drvB[i] + gD[i] * intS, 0.0, 1.0);
                    lvl[i] = sk::dbToLin (lvlB[i] + gL[i] * intS);
                }
            }
            rate *= rateDecay;
            double x[8] = {}, dry[8] = {};
            double ip = 0.0;
            for (int c = 0; c < n; ++c) { x[c] = std::isfinite (in[c]) ? std::clamp (in[c], -kInMax, kInMax) : 0.0; ip = std::max (ip, std::abs (x[c])); }
            if (ana)                                                               // AUTO PLACE listens (the sound itself is not touched)
            {
                double m = n >= 2 ? 0.5 * (x[0] + x[1]) : x[0];
                if (n >= 6) { m += x[2]; for (int c = 4; c < n; ++c) m += 0.5 * x[c]; }          // the centre and the surrounds too (dialogue on 5.1 was not heard at all)
                anaEnv = std::max (std::abs (m), anaEnv * 0.9995);
                if (anaEnv > 0.0015)                                              // about -57 dBFS: silence is not listened to
                {
                    anaSamples += 1.0;
                    for (int k = 0; k < kSpecN; ++k) { const double y = anaBank[k].process (m); anaE[k] += y * y; }
                }
            }
            const bool ms = stMode == 2 && n >= 2;
            if (msFlip != 0) { if (n >= 2) msState (msFlip > 0 ? 0.5 : 1.0); msFlip = 0; }
            if (ms) { const double m = 0.5 * (x[0] + x[1]), s = 0.5 * (x[0] - x[1]); x[0] = m; x[1] = s; }
            // the switches and the amounts glide (about 10 ms), so none of them clicks
            auto ramp = [this] (double& v, bool on) { if (on) v = std::min (1.0, v + xfStep); else v = std::max (0.0, v - xfStep); };
            ramp (posS, satAfter); ramp (overS, over); ramp (deltaS, delta);
            centreS += (centreAmt - centreS) * smK; rearS += (rearAmt - rearS) * smK; hitSatS += (hitSat - hitSatS) * smK;
            for (int i = 0; i < 4; ++i) depthS[i] += (depth[i] - depthS[i]) * smK;
            if (xMoving && (tick++ & 7) == 0) glideCrossovers();
            if (n >= 6)
            {
                if (lfeOn && lfeS <= 0.0 && lfeWarm == 0) { wake (ch[3]); lfeWarm = (int) (0.03 * sr); }     // Shape the LFE switched on: from empty filters, heard once they have settled
                if (lfeWarm > 0) { --lfeWarm; if (! lfeOn) lfeWarm = 0; }
                if (lfeWarm == 0) ramp (lfeS, lfeOn);
            }
            // which channels are shaped, and by how much
            double amt[8], amtD[8]; bool act[8];
            for (int c = 0; c < n; ++c)
            {
                act[c] = c != 3 || lfeS > 0.0 || lfeWarm > 0;
                amt[c] = c == 2 ? centreAmt : (c >= 4 ? rearAmt : 1.0);
                amtD[c] = c == 2 ? centreS : (c >= 4 ? rearS : 1.0);
            }
            // the dry sound, delayed to line up with the bands; on a shaped channel it also goes through the all-pass the four bands add up to, so Mix
            // and Delta do not comb at the crossovers
            double rawL = 0.0;                                                      // the LFE as it came in, for when it is not shaped
            for (int c = 0; c < n; ++c)
            {
                Chan& h = ch[(size_t) c];
                const double ap = h.apD[2].process (h.apD[1].process (h.apD[0].process (x[c])));
                h.dry[h.dp] = ap; dry[c] = h.dry[(h.dp + 32 - kDelay) & 31];
                if (c == 3) { lfeRaw[h.dp] = x[c]; rawL = lfeRaw[(h.dp + 32 - kDelay) & 31]; if (! act[c]) dry[c] = rawL; }
                h.dp = (h.dp + 1) & 31;
            }
            // 1. split; 2. each band's followers and gain; 3. saturate; 4. sum
            double band[8][4]; double gTgt[4][8]; double hitNow[4][8]; double wgt[4][8] = {}; double sumG[4] = {}, sumW[4] = {}; int nAct = 0;
            for (int c = 0; c < n; ++c)
            {
                if (! act[c]) continue;
                ++nAct; split (ch[(size_t) c], x[c], band[c]);
                for (int i = 0; i < 4; ++i)
                {
                    Chan::Band& b = ch[(size_t) c].b[i];
                    double a = std::abs (band[c][i]);
                    if (i < 2)                                                          // 1.11.0: the low bands follow the peak of the last 12.5 to 25 ms, band 1 half that (two blocks
                    {                                                                   // of half a cycle of 40 Hz), so the followers do not ripple with the bass (it added distortion)
                        b.hold = std::max (b.hold, a);
                        if (--b.holdLeft <= 0) { b.holdPrev = b.hold; b.hold = 0.0; b.holdLeft = holdN[i]; }
                        a = std::max (b.hold, b.holdPrev);
                    }
                    b.f = a > b.f ? fA[i] * b.f + (1.0 - fA[i]) * a : fR[i] * b.f + (1.0 - fR[i]) * a;
                    b.s = a > b.s ? sA[i] * b.s + (1.0 - sA[i]) * a : sR[i] * b.s + (1.0 - sR[i]) * a;
                    if (c == 3 && lfeWarm > 0) b.s = b.f;                               // switching the LFE on is not a hit
                    const double d = 20.0 * std::log10 ((b.f + 1.0e-9) / (b.s + 1.0e-9));          // dB: positive while a hit is coming in
                    const double t = std::clamp (d / 8.0, 0.0, 1.0), tr = t * t * (3.0 - 2.0 * t);
                    const double sDb = 20.0 * std::log10 (b.s + 1.0e-9), pres = std::clamp ((sDb - floorDb) / 12.0, 0.0, 1.0);
                    gTgt[i][c] = (atk[i] * range * tr + sus[i] * range * (1.0 - tr) * pres) * depth[i];
                    // Linked: a channel counts by whether it has sound in this band (fully above -80 dB, not at all under -100 dB), so silent slots
                    // (a stereo track run as 7.1 for the monitor key, a quiet centre) do not water the gain down
                    double w = std::clamp ((b.f - 1.0e-5) * (1.0 / 9.0e-5), 0.0, 1.0);
                    if (c == 3) w *= lfeS;
                    wgt[i][c] = w; hitNow[i][c] = tr; sumG[i] += gTgt[i][c] * w; sumW[i] += w;
                }
            }
            for (int i = 0; i < 4; ++i)                                             // 1.11.0: Level, Drive and Mute / Solo glide (about 10 ms)
            {
                lvlS[i] += (lvl[i] - lvlS[i]) * smK; drvS[i] += (drv[i] - drvS[i]) * smK; if (drv[i] == 0.0 && drvS[i] < 1.0e-5) drvS[i] = 0.0;
                audS[i] += (((anySolo ? solo[i] : ! muted[i]) ? 1.0 : 0.0) - audS[i]) * smK;
            }
            ran = true; mixS += (mix - mixS) * smK; outS += (outG - outS) * smK;
            satMixS += (satMix - satMixS) * smK; if (satMix == 0.0 && satMixS < 1.0e-5) satMixS = 0.0;     // Sat Blend glides too
            const double link = stMode == 0 ? 1.0 : 0.0;
            double wet[8] = {};
            double vg[4] = {}, vh[4] = {}, vd[4] = {}, vl[4] = {}, vgw[4] = {};
            for (int c = 0; c < n; ++c)
            {
                if (! act[c]) { wet[c] = dry[c]; continue; }
                double acc = 0.0;
                for (int i = 0; i < 4; ++i)
                {
                    Chan::Band& b = ch[(size_t) c].b[i];
                    const double mean = sumW[i] > 1.0e-9 ? sumG[i] / sumW[i] : 0.0;
                    const double g = (gTgt[i][c] * (1.0 - link) + mean * link) * amt[c];
                    b.g = g + gK[i] * (b.g - g);
                    b.tr = hitNow[i][c] + hitK * (b.tr - hitNow[i][c]);
                    // the drive, following the hit if asked
                    const double k = 1.0 + hitSatS * (2.0 * b.tr - 1.0);
                    const double dEff = std::clamp (drvS[i] * depthS[i] * amtD[c] * k, 0.0, 1.5);
                    double y;
                    if (posS >= 1.0)      y = saturate (ch[(size_t) c], i, band[c][i] * sk::dbToLin (b.g), dEff);
                    else if (posS <= 0.0) y = saturate (ch[(size_t) c], i, band[c][i], dEff) * sk::dbToLin (b.g);
                    else                  y = saturate (ch[(size_t) c], i, band[c][i] * sk::dbToLin (b.g * posS), dEff) * sk::dbToLin (b.g * (1.0 - posS));   // moving over
                    y *= lvlS[i];
                    acc += y * audS[i];
                    vg[i] += b.g; vgw[i] += b.g * wgt[i][c]; vh[i] += b.tr * wgt[i][c]; vd[i] += dEff; vl[i] = std::max (vl[i], std::abs (y));
                }
                wet[c] = acc;
            }
            for (int i = 0; i < 4; ++i)
            {
                // a channel counts by whether it has sound in this band, as in the linked gain: with a silent side, centre or surround no hit was ever counted
                const double d = nAct > 0 ? 1.0 / nAct : 0.0, dw = sumW[i] > 1.0e-3 ? 1.0 / sumW[i] : 0.0;
                vGain[i] = dw > 0.0 ? vgw[i] * dw : vg[i] * d; vHit[i] = vh[i] * dw; vDrive[i] = std::min (1.0, vd[i] * d); vLvl[i] = std::max (vLvl[i] * 0.9997, vl[i]);
            }
            {   // hits per two seconds: a rising edge of the low bands' hit light
                const double h = std::max (vHit[0], vHit[1]);
                if (! hitOn && h > 0.6) { hitOn = true; rate += 1.0; } else if (hitOn && h < 0.3) hitOn = false;
            }
            double o[8] = {};
            for (int c = 0; c < n; ++c)
            {
                const double df = wet[c] - dry[c];
                double s = deltaS >= 1.0 ? df : dry[c] * (1.0 - mixS) + wet[c] * mixS;
                if (deltaS > 0.0 && deltaS < 1.0) s += (df - s) * deltaS;
                if (c == 3 && act[c] && lfeS < 1.0) { const double u = rawL * (1.0 - deltaS); s = u + (s - u) * lfeS; }
                o[c] = s;
            }
            if (ms) { const double m = o[0], s = o[1]; o[0] = m + s; o[1] = m - s; }
            for (int c = 0; c < n; ++c) o[c] *= outS;
            if (limOn) for (int pr = 0; pr < 4; ++pr) lim[(size_t) pr].process (o[pr * 2], o[pr * 2 + 1], o[pr * 2], o[pr * 2 + 1]);
            double op = 0.0;
            if (n == 1) o[1] = o[0];                                                // a mono track into a stereo output: both sides (the right was silent)
            for (int k = 0; k < 8; ++k) { out[k] = k < std::max (2, n) ? o[k] : 0.0; op = std::max (op, std::abs (out[k])); }
            if (! std::isfinite (op)) { for (int k = 0; k < 8; ++k) out[k] = 0.0; reset(); }
            inPk = std::max (inPk * 0.9997, ip); outPk = std::max (outPk * 0.9997, op);
        }
        void process (double inL, double inR, double* out) { const double i2[2] = { inL, inR }; processMulti (i2, 2, out); }

        // the gain a band has in dB for the first channel (tests, window)
        double bandGain (int i) const { return vGain[i]; }
        // a saturator's curve (the window's picker draws it): the shape at a gain, with the make-up the band uses
        static double curveAt (int type, double u, double drive01)
        {
            const double g = sk::dbToLin (36.0 * drive01), ref = g * 0.25;
            const double comp = type == 3 ? 0.63662 * std::pow (g, -0.37) : 0.25 / std::max (0.1, 0.5 * (std::abs (shape (type, ref)) + std::abs (shape (type, -ref))));
            return shape (type, u * g) * comp - shape (type, 0.0) * comp;
        }

    private:
        static constexpr int kTaps = 81, kUpN = 32, kDnN = 128;      // the filter, and the rings of the base-rate input and of the 4x residue
        static constexpr int kUpW = 24, kDnW = 84;               // (each ring is written twice, so the filters read one unbroken run of this many)
        struct Chan
        {
            struct Band { double f = 0.0, s = 0.0, g = 0.0, tr = 0.0, dc = 0.0, dcPrev = 0.0, hu[2 * kUpN] = {}, hd[2 * kDnN] = {}; int pu = 0, pd = 0;
                          double hold = 0.0, holdPrev = 0.0; int holdLeft = 0; double cD = -1.0, cG = 1.0, cComp = 1.0; int cType = -1; double av = 0.0, aF = 0.0, au = 0.0, on = 0.0, oComp = 1.0, aFo = 0.0, xf = 0.0; int oType = 0; bool cold = true, live = false; };
            sk::Biquad lp2[2], hp2[2], lp1[2], hp1[2], lp3[2], hp3[2], ap1, ap3, apD[3];
            Band b[4]; double dry[32] = {}; int dp = 0;
            double sig[8][4] = {}; double dl[4][32] = {}; int dlp[4] = {};
        };
        static double allpassCoef (sk::Biquad& q, double sr, double f, double qq = 0.70710678)
        {
            const double w0 = 6.283185307179586 * std::clamp (f, 10.0, sr * 0.47) / sr, al = std::sin (w0) / (2.0 * qq), cs = std::cos (w0), a0 = 1.0 + al;
            q.b0 = (1.0 - al) / a0; q.b1 = -2.0 * cs / a0; q.b2 = (1.0 + al) / a0; q.a1 = -2.0 * cs / a0; q.a2 = (1.0 - al) / a0; return 0.0;
        }
        void setupCrossovers()
        {
            Chan& c = ch[0]; const double f1 = xS[0], f2 = xS[1], f3 = xS[2];
            c.lp2[0].lowpass (sr, f2); c.hp2[0].highpass (sr, f2);
            c.lp1[0].lowpass (sr, f1); c.hp1[0].highpass (sr, f1);
            c.lp3[0].lowpass (sr, f3); c.hp3[0].highpass (sr, f3);
            allpassCoef (c.ap1, sr, f1); allpassCoef (c.ap3, sr, f3);
            allpassCoef (c.apD[0], sr, f1, 0.7071); allpassCoef (c.apD[1], sr, f2, 0.7071); allpassCoef (c.apD[2], sr, f3, 0.7071);   // the bands' sum (same Q as the splits)
            auto cp = [] (sk::Biquad& to, const sk::Biquad& q) { to.b0 = q.b0; to.b1 = q.b1; to.b2 = q.b2; to.a1 = q.a1; to.a2 = q.a2; };
            for (auto& d : ch)
            {
                for (int k = 0; k < 2; ++k)
                {
                    cp (d.lp2[k], c.lp2[0]); cp (d.hp2[k], c.hp2[0]); cp (d.lp1[k], c.lp1[0]); cp (d.hp1[k], c.hp1[0]); cp (d.lp3[k], c.lp3[0]); cp (d.hp3[k], c.hp3[0]);
                }
                cp (d.ap1, c.ap1); cp (d.ap3, c.ap3); for (int k = 0; k < 3; ++k) cp (d.apD[k], c.apD[k]);
            }
        }
        // the crossovers move to where they are set in about 10 ms (a step every 8 samples); at rest nothing is worked out
        void glideCrossovers()
        {
            const double to[3] = { x1, x2, x3 }, k = 1.0 - std::pow (1.0 - smK, 8.0); bool more = false;
            for (int j = 0; j < 3; ++j)
            {
                xS[j] *= std::pow (to[j] / xS[j], k);
                if (std::abs (xS[j] / to[j] - 1.0) < 1.0e-4) xS[j] = to[j]; else more = true;
            }
            xMoving = more; setupCrossovers();
        }
        // a channel that starts being shaped: empty bands (what they held is from the last time)
        static void wake (Chan& c)
        {
            for (int k = 0; k < 2; ++k) { c.lp2[k].reset(); c.hp2[k].reset(); c.lp1[k].reset(); c.hp1[k].reset(); c.lp3[k].reset(); c.hp3[k].reset(); }
            c.ap1.reset(); c.ap3.reset();
            for (int i = 0; i < 4; ++i) { c.b[i] = Chan::Band(); c.dlp[i] = 0; for (auto& x : c.dl[i]) x = 0.0; }
        }
        static void split (Chan& c, double x, double* b)
        {
            double lo = x, hi = x;
            for (int k = 0; k < 2; ++k) { lo = c.lp2[k].process (lo); hi = c.hp2[k].process (hi); }
            lo = c.ap3.process (lo); hi = c.ap1.process (hi);
            double l0 = lo, l1 = lo, h2 = hi, h3 = hi;
            for (int k = 0; k < 2; ++k) { l0 = c.lp1[k].process (l0); l1 = c.hp1[k].process (l1); h2 = c.lp3[k].process (h2); h3 = c.hp3[k].process (h3); }
            b[0] = l0; b[1] = l1; b[2] = h2; b[3] = h3;
        }
        // the saturators: the shape of a signal already multiplied by the drive's gain
        static double shape (int type, double u)
        {
            switch (type)
            {
                case 1:  return std::tanh (u + 0.3) - 0.2913126;                                   // Tube: biased, so even harmonics (the DC is taken out later)
                case 2:  return u >= 0.0 ? 1.0 - std::exp (-u) : -0.75 * (1.0 - std::exp (1.6 * u));   // Diode: a hard side and a soft side
                case 3:  return std::sin (u * 1.5707963267948966);                                 // Fold: the wave turns back on itself
                case 4:  return u / std::pow (1.0 + std::pow (std::abs (u), 10.0), 0.1);           // Clip: flat tops with only a small knee (hard, bright)
                case 5:  { const double t = std::tanh (1.6 * u); return 0.62 * t + 0.38 * std::abs (t) * t * t + 0.25 * std::abs (t); }   // Fuzz: rectified in part, an octave and a buzz
                default: return std::tanh (u);                                                      // Tape
            }
        }
        // a curve's anti-derivative F (F' = shape, F (0) = 0): Fold in closed form, the others from a table filled once (Hermite, slopes from the curve itself,
        // so it is accurate to about 1e-9); past +-12 the curves are flat, so F carries on as a straight line
        struct AntiTable
        {
            static constexpr int N = 4096; static constexpr double R = 12.0;
            double F[6][N + 1] {}, S[6][N + 1] {};
            AntiTable()
            {
                for (int t = 0; t < 6; ++t)
                {
                    if (t == 3) continue;
                    for (int k = 0; k <= N; ++k) S[t][k] = shape (t, -R + k * 2.0 * R / N);
                    const int mid = N / 2; const double h = 2.0 * R / N; F[t][mid] = 0.0;
                    auto seg = [&] (double a, double b2) { double acc = 0.0; const int m = 16; const double hh = (b2 - a) / m; for (int k = 0; k < m; ++k) { const double x0 = a + k * hh; acc += hh / 6.0 * (shape (t, x0) + 4.0 * shape (t, x0 + 0.5 * hh) + shape (t, x0 + hh)); } return acc; };
                    for (int k = mid; k < N; ++k) F[t][k + 1] = F[t][k] + seg (-R + k * h, -R + (k + 1) * h);
                    for (int k = mid; k > 0; --k) F[t][k - 1] = F[t][k] - seg (-R + (k - 1) * h, -R + k * h);
                }
            }
        };
        static double antider (int type, double v)
        {
            if (type == 3) return (1.0 - std::cos (v * 1.5707963267948966)) * 0.6366197723675814;
            static const AntiTable tab;
            constexpr double R = AntiTable::R, h = 2.0 * R / AntiTable::N;
            if (v >= R) return tab.F[type][AntiTable::N] + tab.S[type][AntiTable::N] * (v - R);
            if (v <= -R) return tab.F[type][0] + tab.S[type][0] * (v + R);
            const double x = (v + R) / h; const int k = std::min (AntiTable::N - 1, (int) x); const double t = x - k, x0 = -R + k * h;
            const double f0 = tab.F[type][k], f1 = tab.F[type][k + 1], m0 = tab.S[type][k] * h, m1 = tab.S[type][k + 1] * h; (void) x0;
            const double t2 = t * t, t3 = t2 * t;
            return (2 * t3 - 3 * t2 + 1) * f0 + (t3 - 2 * t2 + t) * m0 + (-2 * t3 + 3 * t2) * f1 + (t3 - t2) * m1;
        }
        // the band after saturation: the band, delayed by kDelay, plus what the saturator adds (oversampled when asked)
        double saturate (Chan& c, int i, double x, double d)
        {
            Chan::Band& b = c.b[i];
            // the delay of the clean signal (same for every path)
            c.dl[i][c.dlp[i]] = x; const double xd = c.dl[i][(c.dlp[i] + 32 - kDelay) & 31]; c.dlp[i] = (c.dlp[i] + 1) & 31;
            // keep the oversampler's history moving
            b.hu[b.pu] = b.hu[b.pu + kUpN] = x; const int p0 = b.pu; b.pu = (b.pu + 1) & (kUpN - 1);
            // the saturator fades in and out (3 ms) instead of starting and stopping at once (Drive 0, Sat Blend 0, Hit Sat between hits)
            b.on = d >= 1.0e-4 && satMixS >= 1.0e-4 ? std::min (1.0, b.on + onStep) : std::max (0.0, b.on - onStep);
            if (b.on <= 0.0)
            {
                b.cold = true; b.live = false; b.xf = 0.0; for (int m = 0; m < 4; ++m) { push (b, 0.0); b.pd = (b.pd + 1) & (kDnN - 1); }
                const double tail = dcBlock (b, 0.0);                                 // the DC blocker's own tail rings out (cutting it clicked)
                if (std::abs (b.dc) < 1.0e-15) b.dc = 0.0;
                return xd + tail;
            }
            const double sm = satMixS * b.on;
            // the drive (0 to 36 dB; 54 dB at the top of the Hit Sat range) and the make-up (a -12 dBFS sine keeps its level; the lopsided shapes are weighed
            // by both of their halves): worked out again only when the drive or the type moves (1.11.0)
            if (d != b.cD || type[i] != b.cType)
            {
                if (type[i] != b.cType)                                   // a new type crossfades from the old curve over 10 ms, and the
                {                                                          // anti-aliasing step starts on the new curve (it clicked on a type change)
                    if (b.cType >= 0 && b.live) { b.oType = b.cType; b.oComp = b.cComp; b.aFo = b.aF; b.xf = 1.0; }
                    b.aF = antider (type[i], b.av);
                }
                b.cD = d; b.cType = type[i]; b.cG = sk::dbToLin (36.0 * d);
                const double ref = b.cG * 0.25;
                b.cComp = type[i] == 3 ? 0.63662 * std::pow (b.cG, -0.37) : 0.25 / std::max (0.1, 0.5 * (std::abs (shape (type[i], ref)) + std::abs (shape (type[i], -ref))));
            }
            const double g = b.cG, comp = b.cComp;
            b.live = true;
            double yOver = 0.0;
            if (overS > 0.0)
            {
                // up: four slots per sample (the sample and three zeros) through the low-pass, in its four phases (x4 for the zero stuffing)
                int dOut = 0;
                for (int m = 0; m < 4; ++m)
                {
                    double u = dot (coefU[m], b.hu + p0 + kUpN - (kUpW - 1), kUpW);
                    u *= 4.0;
                    if (b.cold) { b.au = u; b.av = u * g; b.aF = antider (type[i], b.av); if (b.xf > 0.0) b.aFo = antider (b.oType, b.av); b.cold = false; }   // starting again: no stale step
                    // the residue (what the saturator adds) with first-order anti-derivative anti-aliasing: the curve's mean over the step from the
                    // last 4x sample to this one (1.11.0); half a 4x sample late, so the plain part is taken half a sample late too
                    const double v = u * g, Fv = antider (type[i], v), dv = v - b.av;
                    const double sh = std::abs (dv) > 1.0e-4 ? (Fv - b.aF) / dv : shape (type[i], 0.5 * (v + b.av));
                    double shc = sh * comp;
                    if (b.xf > 0.0)
                    {
                        const double Fo = antider (b.oType, v), so = std::abs (dv) > 1.0e-4 ? (Fo - b.aFo) / dv : shape (b.oType, 0.5 * (v + b.av));
                        b.aFo = Fo; shc += (so * b.oComp - shc) * b.xf;
                    }
                    push (b, shc - 0.5 * (u + b.au));
                    b.av = v; b.aF = Fv; b.au = u;
                    if (m == 0) dOut = b.pd;
                    b.pd = (b.pd + 1) & (kDnN - 1);
                }
                // down: the residue through the same low-pass, one output in four (taken at the first slot, so the round trip is 80 / 4 = 20 samples)
                const double y = dot (coefD, b.hd + dOut + kDnN - (kDnW - 1), kDnW);
                if (overS >= 1.0) { b.xf = std::max (0.0, b.xf - xfStep); return xd + dcBlock (b, y * sm); }
                yOver = y;
            }
            else { b.cold = true; for (int m = 0; m < 4; ++m) { push (b, 0.0); b.pd = (b.pd + 1) & (kDnN - 1); } }      // an empty ring for when it is switched on again
            // not oversampled (or fading to or from it): on the delayed signal itself
            double s0 = shape (type[i], xd * g) * comp;
            if (b.xf > 0.0) { s0 += (shape (b.oType, xd * g) * b.oComp - s0) * b.xf; b.xf = std::max (0.0, b.xf - xfStep); }
            double r0 = s0 - xd; if (overS > 0.0) r0 += (yOver - r0) * overS;
            return xd + dcBlock (b, r0 * sm);
        }
        static void push (Chan::Band& b, double y) { b.hd[b.pd] = b.hd[b.pd + kDnN] = y; }
        // the filters' sum in four strands (n a multiple of 4): the same result to the last digit or two, and faster
        static double dot (const double* a, const double* b, int n)
        {
            double s0 = 0.0, s1 = 0.0, s2 = 0.0, s3 = 0.0;
            for (int k = 0; k < n; k += 4) { s0 += a[k] * b[k]; s1 += a[k + 1] * b[k + 1]; s2 += a[k + 2] * b[k + 2]; s3 += a[k + 3] * b[k + 3]; }
            return (s0 + s1) + (s2 + s3);
        }
        double dcBlock (Chan::Band& b, double y) const { const double o = y - b.dcPrev + dcK * b.dc; b.dcPrev = y; b.dc = o; return o; }
        // Linked / Dual <-> Mid / Side: turn the linear memories of channels 0 and 1 into the new pair (k 0.5: L R to M S; k 1: M S to L R)
        void msState (double k)
        {
            Chan& A = ch[0]; Chan& B = ch[1];
            auto mx = [k] (double& a, double& b2) { const double p = a, q = b2; a = k * (p + q); b2 = k * (p - q); };
            auto bq = [&] (sk::Biquad& p, sk::Biquad& q) { mx (p.z1, q.z1); mx (p.z2, q.z2); };
            for (int j = 0; j < 2; ++j) { bq (A.lp2[j], B.lp2[j]); bq (A.hp2[j], B.hp2[j]); bq (A.lp1[j], B.lp1[j]); bq (A.hp1[j], B.hp1[j]); bq (A.lp3[j], B.lp3[j]); bq (A.hp3[j], B.hp3[j]); }
            bq (A.ap1, B.ap1); bq (A.ap3, B.ap3); for (int j = 0; j < 3; ++j) bq (A.apD[j], B.apD[j]);
            for (int j = 0; j < 32; ++j) mx (A.dry[j], B.dry[j]);
            for (int i = 0; i < 4; ++i)
            {
                for (int j = 0; j < 32; ++j) mx (A.dl[i][j], B.dl[i][j]);
                Chan::Band& a = A.b[i]; Chan::Band& b2 = B.b[i];
                for (int j = 0; j < 2 * kUpN; ++j) mx (a.hu[j], b2.hu[j]);
                for (int j = 0; j < 2 * kDnN; ++j) mx (a.hd[j], b2.hd[j]);
                mx (a.dc, b2.dc); mx (a.dcPrev, b2.dcPrev); mx (a.au, b2.au);
                a.av = a.au * a.cG; b2.av = b2.au * b2.cG;
                if (a.cType >= 0) a.aF = antider (a.cType, a.av);
                if (b2.cType >= 0) b2.aF = antider (b2.cType, b2.av);
            }
        }

        double dcK = 0.995, onStep = 0.007, xfStep = 0.002, satMixS = 1.0; int msFlip = 0;
        double xS[3] = { 150.0, 900.0, 4500.0 }, centreS = 1.0, rearS = 1.0, hitSatS = 0.0, depthS[4] { 1, 1, 1, 1 }, posS = 1.0, overS = 1.0, deltaS = 0.0, lfeS = 0.0, lfeRaw[32] = {};
        int lfeWarm = 0; bool xMoving = false, limOn = true;
        double sr = 48000.0, x1 = 150.0, x2 = 900.0, x3 = 4500.0, speed = 1.0, mix = 1.0, outG = 1.0, hitSat = 0.0, satMix = 1.0, range = 12.0, floorDb = -60.0, fastMs = 1.0, slowMs = 35.0, centreAmt = 1.0, rearAmt = 1.0;
        double atkB[4] {}, susB[4] {}, drvB[4] {}, lvlB[4] {}, gA[4] {}, gS[4] {}, gD[4] {}, gL[4] {}, intTgt = 0.0, intS = 0.0, busyAmt = 0.0, busyS = 0.0, intK = 0.9, busyK = 0.9, rate = 0.0, rateDecay = 1.0;
        int weapon = 0; bool dynMap = false, hitOn = false;
        double lvlS[4] { 1, 1, 1, 1 }, drvS[4] {}, audS[4] { 1, 1, 1, 1 }, mixS = 1.0, outS = 1.0, smK = 0.002; int holdN[2] { 600, 160 };
        double atk[4] {}, sus[4] {}, drv[4] {}, lvl[4] { 1, 1, 1, 1 }, depth[4] { 1, 1, 1, 1 }, fA[4] {}, fR[4] {}, sA[4] {}, sR[4] {}, gK[4] {}, hitK = 0.9;
        double vGain[4] {}, vHit[4] {}, vDrive[4] {}, vLvl[4] {}, inPk = 0.0, outPk = 0.0, coef[kTaps] {}, coefU[4][kUpW] {}, coefD[kDnW] {};
        int type[4] {}, stMode = 0, tick = 0, slotsUsed = 2;
        bool muted[4] {}, solo[4] {}, anySolo = false, satAfter = true, over = true, lfeOn = false, delta = false, cached = false, snapped = false, ran = false;
        float last[kNumParams] {};
        sk::Biquad anaBank[kSpecN]; double anaE[kSpecN] {}, anaEnv = 0.0, anaSamples = 0.0; bool ana = false;
        std::array<float, kNumParams> pv {};
        std::array<Chan, 8> ch;
        std::array<sk::Limiter, 4> lim;
    };
}
