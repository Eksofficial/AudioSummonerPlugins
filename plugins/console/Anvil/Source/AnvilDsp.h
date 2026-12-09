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
// bit for bit (a fixed delay of 7 samples). Then Mix, Delta, Output and a look-ahead limiter on every pair.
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
        static constexpr int kDelay = 7;                           // samples: the oversampler's round trip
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
            double s = 0.0;
            for (int k = 0; k < kTaps; ++k)                         // a halfband low-pass for the 2x stage: Blackman-windowed sinc, summed to 1
            {
                const double n = (double) (k - kTaps / 2), x = n * 0.5 * 3.14159265358979323846;
                const double w = 0.42 - 0.5 * std::cos (6.283185307179586 * k / (kTaps - 1)) + 0.08 * std::cos (12.566370614359172 * k / (kTaps - 1));
                coef[k] = (n == 0.0 ? 0.5 : 0.5 * std::sin (x) / x) * w; s += coef[k];
            }
            for (auto& c : coef) c /= s;
            cached = false; snapped = false; ana = false;
            reset();
        }
        void reset()
        {
            for (auto& c : ch) c = Chan();
            for (auto& l : lim) l.reset();
            setupCrossovers();
            inPk = outPk = 0.0; tick = 0; intS = busyS = rate = 0.0; hitOn = false;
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
        int getLatencySamples() const { return kDelay + lim[0].latency(); }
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
            stMode = std::clamp ((int) (v[pStMode] + 0.5f), 0, 2);
            centreAmt = v[pCentre] * 0.01; rearAmt = v[pRear] * 0.01; lfeOn = v[pLfe] > 0.5f; delta = v[pDelta] > 0.5f;
            for (auto& l : lim) l.setCeiling (sk::dbToLin (v[pCeiling]));
            setupCrossovers();
            static const double bs[4] = { 4.0, 2.0, 1.0, 0.6 };      // the lows need longer followers (a bass cycle is long)
            for (int i = 0; i < 4; ++i)
            {
                const double s = bs[i] * speed;
                fA[i] = sk::timeCoef (fastMs * 0.001 * s, sr); fR[i] = sk::timeCoef (std::max (5.0, fastMs * 6.0) * 0.001 * s, sr);
                sA[i] = sk::timeCoef (slowMs * 0.001 * s, sr); sR[i] = sk::timeCoef (slowMs * 3.0 * 0.001 * s, sr);
                gK[i] = sk::timeCoef (0.002 * s, sr);
            }
            hitK = sk::timeCoef (0.002, sr);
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
            for (int c = 0; c < n; ++c) { x[c] = std::isfinite (in[c]) ? in[c] : 0.0; ip = std::max (ip, std::abs (x[c])); }
            if (ana)                                                               // AUTO PLACE listens (the sound itself is not touched)
            {
                const double m = n >= 2 ? 0.5 * (x[0] + x[1]) : x[0];
                anaEnv = std::max (std::abs (m), anaEnv * 0.9995);
                if (anaEnv > 0.0015)                                              // about -57 dBFS: silence is not listened to
                {
                    anaSamples += 1.0;
                    for (int k = 0; k < kSpecN; ++k) { const double y = anaBank[k].process (m); anaE[k] += y * y; }
                }
            }
            const bool ms = stMode == 2 && n >= 2;
            if (ms) { const double m = 0.5 * (x[0] + x[1]), s = 0.5 * (x[0] - x[1]); x[0] = m; x[1] = s; }
            // the dry sound, delayed to line up with the bands
            for (int c = 0; c < n; ++c) { Chan& h = ch[(size_t) c]; h.dry[h.dp] = x[c]; dry[c] = h.dry[(h.dp + 8 - kDelay) & 7]; h.dp = (h.dp + 1) & 7; }
            // which channels are shaped, and by how much
            double amt[8]; bool act[8];
            for (int c = 0; c < n; ++c)
            {
                act[c] = c != 3 || lfeOn;
                amt[c] = c == 2 ? centreAmt : (c >= 4 ? rearAmt : 1.0);
            }
            // 1. split; 2. each band's followers and gain; 3. saturate; 4. sum
            double band[8][4]; double gTgt[4][8]; double hitNow[4][8]; double sumG[4] = {}; int nAct = 0;
            for (int c = 0; c < n; ++c)
            {
                if (! act[c]) continue;
                ++nAct; split (ch[(size_t) c], x[c], band[c]);
                for (int i = 0; i < 4; ++i)
                {
                    Chan::Band& b = ch[(size_t) c].b[i];
                    const double a = std::abs (band[c][i]);
                    b.f = a > b.f ? fA[i] * b.f + (1.0 - fA[i]) * a : fR[i] * b.f + (1.0 - fR[i]) * a;
                    b.s = a > b.s ? sA[i] * b.s + (1.0 - sA[i]) * a : sR[i] * b.s + (1.0 - sR[i]) * a;
                    const double d = 20.0 * std::log10 ((b.f + 1.0e-9) / (b.s + 1.0e-9));          // dB: positive while a hit is coming in
                    const double t = std::clamp (d / 8.0, 0.0, 1.0), tr = t * t * (3.0 - 2.0 * t);
                    const double sDb = 20.0 * std::log10 (b.s + 1.0e-9), pres = std::clamp ((sDb - floorDb) / 12.0, 0.0, 1.0);
                    gTgt[i][c] = (atk[i] * range * tr + sus[i] * range * (1.0 - tr) * pres) * depth[i];
                    hitNow[i][c] = tr; sumG[i] += gTgt[i][c];
                }
            }
            const double link = stMode == 0 ? 1.0 : 0.0;
            double wet[8] = {};
            double vg[4] = {}, vh[4] = {}, vd[4] = {}, vl[4] = {};
            for (int c = 0; c < n; ++c)
            {
                if (! act[c]) { wet[c] = dry[c]; continue; }
                double acc = 0.0;
                for (int i = 0; i < 4; ++i)
                {
                    Chan::Band& b = ch[(size_t) c].b[i];
                    const double mean = nAct > 0 ? sumG[i] / nAct : 0.0;
                    const double g = (gTgt[i][c] * (1.0 - link) + mean * link) * amt[c];
                    b.g = g + gK[i] * (b.g - g);
                    b.tr = hitNow[i][c] + hitK * (b.tr - hitNow[i][c]);
                    const double lin = sk::dbToLin (b.g);
                    // the drive, following the hit if asked
                    const double k = 1.0 + hitSat * (2.0 * b.tr - 1.0);
                    const double dEff = std::clamp (drv[i] * depth[i] * amt[c] * k, 0.0, 1.5);
                    double y;
                    if (satAfter) y = saturate (ch[(size_t) c], i, band[c][i] * lin, dEff);
                    else          y = saturate (ch[(size_t) c], i, band[c][i], dEff) * lin;
                    y *= lvl[i];
                    const bool audible = anySolo ? solo[i] : ! muted[i];
                    if (audible) acc += y;
                    vg[i] += b.g; vh[i] += b.tr; vd[i] += dEff; vl[i] = std::max (vl[i], std::abs (y));
                }
                wet[c] = acc;
            }
            for (int i = 0; i < 4; ++i)
            {
                const double d = nAct > 0 ? 1.0 / nAct : 0.0;
                vGain[i] = vg[i] * d; vHit[i] = vh[i] * d; vDrive[i] = std::min (1.0, vd[i] * d); vLvl[i] = std::max (vLvl[i] * 0.9997, vl[i]);
            }
            {   // hits per two seconds: a rising edge of the low bands' hit light
                const double h = std::max (vHit[0], vHit[1]);
                if (! hitOn && h > 0.6) { hitOn = true; rate += 1.0; } else if (hitOn && h < 0.3) hitOn = false;
            }
            double o[8] = {};
            for (int c = 0; c < n; ++c)
            {
                double s = delta ? wet[c] - dry[c] : dry[c] * (1.0 - mix) + wet[c] * mix;
                o[c] = s;
            }
            if (ms) { const double m = o[0], s = o[1]; o[0] = m + s; o[1] = m - s; }
            for (int c = 0; c < n; ++c) o[c] *= outG;
            for (int pr = 0; pr < 4; ++pr) lim[(size_t) pr].process (o[pr * 2], o[pr * 2 + 1], o[pr * 2], o[pr * 2 + 1]);
            double op = 0.0;
            for (int k = 0; k < 8; ++k) { out[k] = k < n ? o[k] : 0.0; op = std::max (op, std::abs (out[k])); }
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
        static constexpr int kTaps = 15;
        struct Chan
        {
            struct Band { double f = 0.0, s = 0.0, g = 0.0, tr = 0.0, dc = 0.0, dcPrev = 0.0, hu[kTaps] = {}, hd[kTaps] = {}; int pu = 0, pd = 0; };
            sk::Biquad lp2[2], hp2[2], lp1[2], hp1[2], lp3[2], hp3[2], ap1, ap3;
            Band b[4]; double dry[8] = {}; int dp = 0;
            double sig[8][4] = {}; double dl[4][8] = {}; int dlp[4] = {};
        };
        static double allpassCoef (sk::Biquad& q, double sr, double f)
        {
            const double w0 = 6.283185307179586 * std::clamp (f, 10.0, sr * 0.47) / sr, al = std::sin (w0) / (2.0 * 0.70710678), cs = std::cos (w0), a0 = 1.0 + al;
            q.b0 = (1.0 - al) / a0; q.b1 = -2.0 * cs / a0; q.b2 = (1.0 + al) / a0; q.a1 = -2.0 * cs / a0; q.a2 = (1.0 - al) / a0; return 0.0;
        }
        void setupCrossovers()
        {
            for (auto& c : ch)
            {
                for (int k = 0; k < 2; ++k)
                {
                    c.lp2[k].lowpass (sr, x2); c.hp2[k].highpass (sr, x2);
                    c.lp1[k].lowpass (sr, x1); c.hp1[k].highpass (sr, x1);
                    c.lp3[k].lowpass (sr, x3); c.hp3[k].highpass (sr, x3);
                }
                allpassCoef (c.ap1, sr, x1); allpassCoef (c.ap3, sr, x3);
            }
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
        // the band after saturation: the band, delayed by kDelay, plus what the saturator adds (oversampled when asked)
        double saturate (Chan& c, int i, double x, double d)
        {
            Chan::Band& b = c.b[i];
            // the delay of the clean signal (same for every path)
            c.dl[i][c.dlp[i]] = x; const double xd = c.dl[i][(c.dlp[i] + 8 - kDelay) & 7]; c.dlp[i] = (c.dlp[i] + 1) & 7;
            // keep the oversampler's history moving
            b.hu[b.pu] = x; b.hu[(b.pu + 1) % kTaps] = 0.0;                                         // two slots per sample: the sample, then a zero
            const int p0 = b.pu; b.pu = (b.pu + 2) % kTaps;
            if (d < 1.0e-4 || satMix < 1.0e-4)
            {
                b.dc = 0.0; b.hd[b.pd] = 0.0; b.hd[(b.pd + 1) % kTaps] = 0.0; b.pd = (b.pd + 2) % kTaps;
                return xd;
            }
            const double g = sk::dbToLin (36.0 * d);                                                // 0 to 36 dB of drive (54 dB at the top of the Hit Sat range)
            // the make-up: a -12 dBFS sine keeps its level (the lopsided shapes are weighed by both of their halves)
            const double ref = g * 0.25;
            const double comp = type[i] == 3 ? 0.63662 * std::pow (g, -0.37) : 0.25 / std::max (0.1, 0.5 * (std::abs (shape (type[i], ref)) + std::abs (shape (type[i], -ref))));
            double r0, r1;
            if (over)
            {
                // up: the sample, then a zero, through the halfband (x2 for the zero stuffing)
                double u0 = 0.0, u1 = 0.0;
                {
                    // history is a ring: hu[(p0 + 1 - k) mod] is the newest slot at tap 0 for the first output, and one slot later for the second
                    for (int k = 0; k < kTaps; ++k) u0 += coef[k] * b.hu[((p0 - k) % kTaps + kTaps) % kTaps];
                    for (int k = 0; k < kTaps; ++k) u1 += coef[k] * b.hu[((p0 + 1 - k) % kTaps + kTaps) % kTaps];
                    u0 *= 2.0; u1 *= 2.0;
                }
                r0 = shape (type[i], u0 * g) * comp - u0; r1 = shape (type[i], u1 * g) * comp - u1;
                // down: the residue of both slots through the halfband, one output
                // (the output is taken when the first slot is in, so the whole round trip is 7 samples)
                b.hd[b.pd] = r0;
                double y = 0.0;
                for (int k = 0; k < kTaps; ++k) y += coef[k] * b.hd[((b.pd - k) % kTaps + kTaps) % kTaps];
                b.hd[(b.pd + 1) % kTaps] = r1; b.pd = (b.pd + 2) % kTaps;
                return xd + dcBlock (b, y * satMix);
            }
            // not oversampled: on the delayed signal itself
            r0 = shape (type[i], xd * g) * comp - xd;
            return xd + dcBlock (b, r0 * satMix);
        }
        static double dcBlock (Chan::Band& b, double y) { const double o = y - b.dcPrev + 0.995 * b.dc; b.dcPrev = y; b.dc = o; return o; }

        double sr = 48000.0, x1 = 150.0, x2 = 900.0, x3 = 4500.0, speed = 1.0, mix = 1.0, outG = 1.0, hitSat = 0.0, satMix = 1.0, range = 12.0, floorDb = -60.0, fastMs = 1.0, slowMs = 35.0, centreAmt = 1.0, rearAmt = 1.0;
        double atkB[4] {}, susB[4] {}, drvB[4] {}, lvlB[4] {}, gA[4] {}, gS[4] {}, gD[4] {}, gL[4] {}, intTgt = 0.0, intS = 0.0, busyAmt = 0.0, busyS = 0.0, intK = 0.9, busyK = 0.9, rate = 0.0, rateDecay = 1.0;
        int weapon = 0; bool dynMap = false, hitOn = false;
        double atk[4] {}, sus[4] {}, drv[4] {}, lvl[4] { 1, 1, 1, 1 }, depth[4] { 1, 1, 1, 1 }, fA[4] {}, fR[4] {}, sA[4] {}, sR[4] {}, gK[4] {}, hitK = 0.9;
        double vGain[4] {}, vHit[4] {}, vDrive[4] {}, vLvl[4] {}, inPk = 0.0, outPk = 0.0, coef[kTaps] {};
        int type[4] {}, stMode = 0, tick = 0, slotsUsed = 2;
        bool muted[4] {}, solo[4] {}, anySolo = false, satAfter = true, over = true, lfeOn = false, delta = false, cached = false, snapped = false;
        float last[kNumParams] {};
        sk::Biquad anaBank[kSpecN]; double anaE[kSpecN] {}, anaEnv = 0.0, anaSamples = 0.0; bool ana = false;
        std::array<float, kNumParams> pv {};
        std::array<Chan, 8> ch;
        std::array<sk::Limiter, 4> lim;
    };
}
