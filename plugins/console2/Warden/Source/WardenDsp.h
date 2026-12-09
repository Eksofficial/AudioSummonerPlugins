#pragma once

// Warden DSP (plain C++, no JUCE): a gate / expander, a de-esser and a look-ahead true-peak limiter in one chain.
//
//   input -> [2 ms delay] -> gate / expander -> de-esser -> (Input push) -> character -> limiter (3 ms look-ahead, true peak) -> out
//
// Gate: a sidechain (high-pass, low-pass) level, a threshold with hysteresis and hold, Gate (to Range) or Expander (by Ratio); the audio is delayed 2 ms so it
//       opens before the sound. De-esser: a band-pass detector; Split Band takes the band off, Wide Band turns the whole sound down, Clicks catches short bright
//       bursts; Find moves the band to where the sibilance is strongest. Limiter: the requirement of every channel is the gain that brings its true peak (a cubic
//       through the last four samples at 1/4, 1/2 and 3/4 between samples) to the ceiling; Link blends each channel's requirement with the strictest of all;
//       a window minimum over the look-ahead, a release (fixed, or program dependent in Auto), and a boxcar over the look-ahead, so the gain ramps down before the peak.
// The gate and de-esser follow Link on their detector level (the loudest channel counts) and leave the LFE alone unless asked.
// processMulti: in = 8 slots (L R C LFE Ls Rs Lsr Rsr), numIn = 1, 2, 6 or 8; out = the same slots.

#include "SkDsp.h"
#include "SkMeter.h"
#include "SkSpatial.h"
#include "WardenParams.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <vector>

namespace wdn
{
    class Dsp
    {
    public:
        enum Command { cmdNone = 0 };
        static constexpr double kGateLookMs = 2.0, kLimLookMs = 3.0;
        struct View
        {
            float gateGr = 0.0f, deGr = 0.0f, limGr = 0.0f;      // dB taken off now
            float deFreq = 6500.0f;                              // where the de-esser listens now
            float inLevel = 0.0f, outLevel = 0.0f;
            float peakDb = -120.0f, maxGr = 0.0f, lufs = -70.0f; // what has gone out since the last reset: the highest peak, the most the limiter took off
            int slots = 2;
            // for the EXTRAS graphs (read only, they do not touch the sound)
            float inDb = -90.0f, outDb = -90.0f;                 // the average power of all channels, about 300 ms, in dB
            float gateLevelDb = -120.0f, deLevelDb = -120.0f;    // what the gate's sidechain and the de-esser's band measure now (the loudest channel)
            int gateOpen = 0;                                    // channels with the gate open now
            float chGate[8] = {}, chLim[8] = {};                 // dB taken off each channel by the gate and the limiter
            // 1.2.0: which channels the host has (bits 0 to 7 = L R C LFE Ls Rs Lsr Rsr, the real input layout: BIN's virtual 7.1 does not count) and which of them carried a signal (in or out) in the last 2 s
            int chMask = 3, chActive = 0;
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            gl = std::max (8, (int) std::lround (kGateLookMs * 0.001 * sr));
            ll = std::max (8, (int) std::lround (kLimLookMs * 0.001 * sr));
            for (auto& c : ch) { c.gd.assign ((size_t) gl, 0.0); c.lb.assign ((size_t) (ll + 1), 0.0); c.req.assign ((size_t) (ll + 1), 1.0); c.held.assign ((size_t) (ll + 1), 1.0); }
            actC = std::exp (-1.0 / (2.0 * sr)); meter.prepare (sr); pwC = 1.0 - std::exp (-1.0 / (0.3 * sr));
            cached = false;
            reset();
        }
        void reset()
        {
            for (auto& c : ch)
            {
                std::fill (c.gd.begin(), c.gd.end(), 0.0); std::fill (c.lb.begin(), c.lb.end(), 0.0);
                std::fill (c.req.begin(), c.req.end(), 1.0); std::fill (c.held.begin(), c.held.end(), 1.0);
                c.gdp = 0; c.lp = 0; c.minReq = 1.0; c.sum = (double) (ll + 1); c.rel = 1.0;
                c.gHp.reset(); c.gLp.reset(); c.gEnv = 0.0; c.gDb = 0.0; c.gOpen = false; c.gHold = 0;
                c.dBp.reset(); c.dHp.reset(); c.dHx.reset(); c.dEnv = 0.0; c.eF = c.eS = 0.0; c.cGr = 0.0;
                for (auto& b : c.fb) b.reset(); for (auto& e : c.fe) e = 0.0; for (auto& h : c.hist) h = 0.0;
            }
            findF = 6500.0; fcNow = -1.0; avgRed = 0.0; inPk = outPk = 0.0; tpMax = 0.0; grMax = 0.0; meter.reset(); tick = 0;
            vGate = vDe = vLim = 0.0; msIn = msOut = 0.0; gLev = dLev = -120.0; gOpenN = 0; for (int c = 0; c < 8; ++c) chG[c] = chL[c] = 0.0;
        }
        void regenerate (unsigned int) {}
        void setOutput (sk::OutMode, double) {}
        void command (int c) { if (c == 1) clearReport(); }
        void setTransport (double, double, bool) {}
        int getLatencySamples() const { return gl + ll; }
        int maxLatencySamples() const { return getLatencySamples(); }

        void setParams (const float* v)
        {
            if (cached && std::memcmp (v, last, sizeof last) == 0) return;
            std::memcpy (last, v, sizeof last); cached = true;
            gMode = std::clamp ((int) (v[pGMode] + 0.5f), 0, 2); gThr = v[pGThr]; gRange = v[pGRange]; gRatio = v[pGRatio]; gHyst = v[pGHyst];
            gAtk = sk::timeCoef (v[pGAtk] * 0.001, sr); gRel = sk::timeCoef (v[pGRel] * 0.001, sr); gHoldS = (int) std::lround (v[pGHold] * 0.001 * sr);
            for (auto& c : ch) { c.gHp.highpass (sr, v[pGScHP]); c.gLp.lowpass (sr, v[pGScLP]); c.dHp.highpass (sr, 3500.0); c.dHx.highpass (sr, 3500.0); }
            dMode = std::clamp ((int) (v[pDMode] + 0.5f), 0, 3); dFreq = v[pDFreq]; dWidth = v[pDWidth]; dThr = v[pDThr]; dRatio = v[pDRatio]; dRange = v[pDRange];
            dAtk = sk::timeCoef (v[pDAtk] * 0.001, sr); dRel = sk::timeCoef (v[pDRel] * 0.001, sr); dListen = v[pDListen] > 0.5f; dFind = v[pDFind] > 0.5f;
            click = v[pClick] * 0.01;
            lOn = v[pLOn] > 0.5f; inG = sk::dbToLin (v[pInput]); ceilDb = v[pCeiling]; if (v[pSafe] > 0.5f) ceilDb = std::min (ceilDb, -1.0);
            ceil = sk::dbToLin (ceilDb); relMs = v[pLRel]; lAuto = v[pLAuto] > 0.5f; lChar = std::clamp ((int) (v[pLChar] + 0.5f), 0, 2); link = v[pLink] * 0.01;
            dynLfe = v[pDynLfe] > 0.5f;
            fcNow = -1.0;                                   // the detector's band is set again
        }

        void setLayoutMask (int m) { layMask = m & 0xFF; if (layMask == 0) layMask = 1; }

        void fillView (View& v) const
        {
            v.chMask = layMask; v.chActive = 0;
            for (int c = 0; c < 8; ++c) if (actEnv[c] > 1.0e-4) v.chActive |= 1 << c;
            v.gateGr = (float) vGate; v.deGr = (float) vDe; v.limGr = (float) vLim; v.deFreq = (float) (dFind ? findF : dFreq);
            v.slots = slotsUsed; v.inLevel = (float) std::min (1.0, inPk); v.outLevel = (float) std::min (1.0, outPk);
            v.inDb = (float) (10.0 * std::log10 (msIn + 1.0e-12)); v.outDb = (float) (10.0 * std::log10 (msOut + 1.0e-12));
            v.gateLevelDb = (float) gLev; v.deLevelDb = (float) dLev; v.gateOpen = gOpenN;
            for (int c = 0; c < 8; ++c) { v.chGate[c] = (float) chG[c]; v.chLim[c] = (float) chL[c]; }
            v.peakDb = (float) (20.0 * std::log10 (tpMax + 1.0e-9)); v.maxGr = (float) grMax; v.lufs = (float) meter.momentary();
        }

        void processMulti (const double* in, int numIn, double* out)
        {
            const int n = numIn >= 8 ? 8 : (numIn >= 6 ? 6 : std::max (1, std::min (2, numIn)));
            slotsUsed = n;
            double x[8] = {}, y[8] = {};
            double ip = 0.0;
            for (int c = 0; c < n; ++c) { x[c] = std::isfinite (in[c]) ? in[c] : 0.0; ip = std::max (ip, std::abs (x[c])); }
            bool act[8];
            for (int c = 0; c < n; ++c) act[c] = c != 3 || dynLfe;

            // 1. the gate / expander, on the sound delayed by 2 ms
            {
                double L[8] = {}, lmax = -200.0;
                for (int c = 0; c < n; ++c)
                {
                    Chan& h = ch[(size_t) c];
                    const double a = std::abs (h.gLp.process (h.gHp.process (x[c])));
                    h.gEnv += (a - h.gEnv) * (a > h.gEnv ? 0.2 : 0.002);
                    L[c] = 20.0 * std::log10 (h.gEnv + 1.0e-9);
                    if (act[c]) lmax = std::max (lmax, L[c]);
                }
                double gSum = 0.0; int gN = 0; gLev = lmax; gOpenN = 0;
                for (int c = 0; c < n; ++c)
                {
                    Chan& h = ch[(size_t) c];
                    chG[c] = -h.gDb; if (h.gOpen) ++gOpenN;
                    const double dly = h.gd[(size_t) h.gdp]; h.gd[(size_t) h.gdp] = x[c]; h.gdp = (h.gdp + 1) % gl;
                    if (gMode == 0 || ! act[c]) { h.gDb = 0.0; h.gOpen = false; y[c] = dly; continue; }
                    const double l = L[c] + (lmax - L[c]) * link;
                    if (l > gThr) { h.gOpen = true; h.gHold = gHoldS; }
                    else if (l > gThr - gHyst) { if (h.gOpen) h.gHold = gHoldS; }
                    else if (h.gOpen) { if (h.gHold > 0) --h.gHold; else h.gOpen = false; }
                    double target = 0.0;
                    if (! h.gOpen) target = gMode == 1 ? -gRange : -std::min (gRange, std::max (0.0, gThr - l) * (gRatio - 1.0));
                    const double k = target > h.gDb ? gAtk : gRel;
                    h.gDb = target + (h.gDb - target) * k;
                    y[c] = dly * std::exp (h.gDb * 0.11512925464970229);
                    gSum += -h.gDb; ++gN;
                }
                vGate += ((gN > 0 ? gSum / gN : 0.0) - vGate) * 0.0005;
            }

            // 2. the de-esser
            if (dMode != 0)
            {
                if (dFind) findStep (y, n);
                const double fc = dFind ? findF : dFreq;
                if (std::abs (fc - fcNow) > 1.0) { fcNow = fc; const double q = std::clamp (1.0 / (std::max (0.2, dWidth) * 0.7), 0.25, 6.0); for (auto& c : ch) c.dBp.bandpass (sr, fc, q); }
                double lv[8] = {}, band[8] = {}, hf[8] = {}, lmax = -200.0;
                for (int c = 0; c < n; ++c)
                {
                    Chan& h = ch[(size_t) c];
                    band[c] = h.dBp.process (y[c]);
                    if (dMode == 3)
                    {
                        hf[c] = h.dHp.process (y[c]);                                // what is taken off (the delayed sound)
                        const double a = std::abs (h.dHx.process (x[c]));            // what is measured: the sound 2 ms ahead, so the click is caught before it arrives
                        h.eF += (a - h.eF) * (a > h.eF ? 0.12 : 0.008); h.eS += (a - h.eS) * 0.0007;
                        lv[c] = 20.0 * std::log10 (h.eF + 1.0e-9);
                    }
                    else
                    {
                        const double a = std::abs (band[c]);
                        h.dEnv = a > h.dEnv ? h.dEnv + (a - h.dEnv) * (1.0 - dAtk) : h.dEnv + (a - h.dEnv) * (1.0 - dRel);
                        lv[c] = 20.0 * std::log10 (h.dEnv + 1.0e-9);
                    }
                    if (act[c]) lmax = std::max (lmax, lv[c]);
                }
                double dSum = 0.0; int dN = 0; dLev = lmax;
                for (int c = 0; c < n; ++c)
                {
                    if (! act[c]) continue;
                    Chan& h = ch[(size_t) c];
                    double gr = 0.0;
                    if (dMode == 3)
                    {
                        const double T = 6.0 - 4.0 * click;                                 // how many times its own average a burst has to be
                        const double base = std::max (h.eS, 1.0e-4) * T;
                        const double over = h.eF > 1.0e-3 && h.eF > base ? 20.0 * std::log10 (h.eF / base) : 0.0;
                        const double want = dRange > 0.0 ? std::min (dRange + 6.0, over) : 0.0;
                        h.cGr += (want - h.cGr) * (want > h.cGr ? 0.5 : 0.05); gr = h.cGr;
                    }
                    else
                    {
                        const double l = lv[c] + (lmax - lv[c]) * link, over = l - dThr;
                        gr = over > 0.0 ? std::min (dRange, over * (1.0 - 1.0 / dRatio)) : 0.0;
                    }
                    const double g = std::exp (-gr * 0.11512925464970229);
                    if (dListen) { y[c] = dMode == 3 ? hf[c] : band[c]; }
                    else if (dMode == 2) y[c] *= g;
                    else if (dMode == 1) y[c] -= band[c] * (1.0 - g);
                    else y[c] -= hf[c] * (1.0 - g);
                    dSum += gr; ++dN;
                }
                vDe += ((dN > 0 ? dSum / dN : 0.0) - vDe) * 0.001;
            }
            else { vDe *= 0.999; dLev = -120.0; }

            // 3. the limiter
            double o[8] = {};
            {
                double req[8];
                for (int c = 0; c < n; ++c)
                {
                    Chan& h = ch[(size_t) c];
                    double u = lOn ? y[c] * inG : y[c];
                    if (lOn && lChar != 0) u = character (u);
                    double pk = std::abs (u);                                  // the true peak: a cubic through the last four samples, at 1/4, 1/2 and 3/4 between the middle two
                    {
                        const double p0 = h.hist[2], p1 = h.hist[1], p2 = h.hist[0], p3 = u;
                        for (int q = 1; q <= 3; ++q)
                        {
                            const double f = 0.25 * q;
                            pk = std::max (pk, std::abs (p1 + 0.5 * f * (p2 - p0 + f * (2.0 * p0 - 5.0 * p1 + 4.0 * p2 - p3 + f * (3.0 * (p1 - p2) + p3 - p0)))));
                        }
                        h.hist[2] = h.hist[1]; h.hist[1] = h.hist[0]; h.hist[0] = u;
                    }
                    h.u = u; req[c] = lOn && pk > ceil ? ceil / pk : 1.0;
                }
                double rmin = 1.0; for (int c = 0; c < n; ++c) rmin = std::min (rmin, req[c]);
                double ms = relMs;                                             // release: fixed, or longer after a long loud stretch
                if (lAuto) { const double w = std::clamp (avgRed * 12.0, 0.0, 1.0); ms = relMs * (0.25 + 1.75 * w); }
                const double relC = sk::timeCoef (std::max (0.5, ms) * 0.001, sr);
                const int len = ll + 1; double worst = 1.0;
                for (int c = 0; c < n; ++c)
                {
                    Chan& h = ch[(size_t) c];
                    const double r = req[c] + (rmin - req[c]) * link;
                    const double oldReq = h.req[(size_t) h.lp];
                    h.req[(size_t) h.lp] = r;
                    if (r <= h.minReq) h.minReq = r;
                    else if (oldReq <= h.minReq) { h.minReq = 1.0; for (int i = 0; i < len; ++i) h.minReq = std::min (h.minReq, h.req[(size_t) i]); }
                    const double hh = h.minReq;
                    h.rel = hh < h.rel ? hh : relC * h.rel + (1.0 - relC) * hh;
                    h.sum += h.rel - h.held[(size_t) h.lp]; h.held[(size_t) h.lp] = h.rel;
                    const double gg = std::min (h.sum / len, 1.0);
                    const int rd = (h.lp + 1) % len;
                    h.lb[(size_t) h.lp] = h.u;
                    const double d = h.lb[(size_t) rd];
                    o[c] = lOn ? std::clamp (d * gg, -ceil, ceil) : d;
                    h.lp = (h.lp + 1) % len;
                    worst = std::min (worst, gg); chL[c] = -20.0 * std::log10 (std::max (1.0e-6, gg));
                }
                avgRed += ((1.0 - worst) - avgRed) * 0.00007;
                vLim = -20.0 * std::log10 (std::max (1.0e-6, worst));
                grMax = std::max (grMax, vLim);
            }
            double op = 0.0;
            for (int k = 0; k < 8; ++k) { const double a = k < n ? std::max (std::abs (x[k]), std::abs (o[k])) : 0.0; actEnv[k] = std::max (a, actEnv[k] * actC); }
            for (int k = 0; k < 8; ++k) { out[k] = k < n ? o[k] : 0.0; op = std::max (op, std::abs (out[k])); }
            if (! std::isfinite (op)) { for (int k = 0; k < 8; ++k) out[k] = 0.0; reset(); return; }
            { double pi = 0.0, po = 0.0; for (int c = 0; c < n; ++c) { pi += x[c] * x[c]; po += out[c] * out[c]; } msIn += (pi / n - msIn) * pwC; msOut += (po / n - msOut) * pwC; }
            meter.process (out[0], n >= 2 ? out[1] : out[0]);
            tpMax = std::max (tpMax, op);
            inPk = std::max (inPk * 0.9997, ip); outPk = std::max (outPk * 0.9997, op);
        }
        void process (double inL, double inR, double* out) { const double i2[2] = { inL, inR }; processMulti (i2, 2, out); }

        // tests and the window
        void clearReport() { tpMax = 0.0; grMax = 0.0; }
        double gateReduction() const { return vGate; }
        double deessReduction() const { return vDe; }
        double limiterReduction() const { return vLim; }
        double findFrequency() const { return findF; }

    private:
        struct Chan
        {
            std::vector<double> gd, lb, req, held; int gdp = 0, lp = 0; double minReq = 1.0, sum = 1.0, rel = 1.0, u = 0.0;
            sk::Biquad gHp, gLp, dBp, dHp, dHx, fb[3];
            double gEnv = 0.0, gDb = 0.0, dEnv = 0.0, eF = 0.0, eS = 0.0, cGr = 0.0, fe[3] = {};
            bool gOpen = false; int gHold = 0;
            double hist[3] = {};
        };

        // a rounded-off peak: below 0.6 of the ceiling nothing changes; above it the level eases toward the ceiling. Warm adds a small bias (even harmonics).
        double character (double v) const
        {
            const double c = ceil, k = 0.6 * c;
            const double s = lChar == 2 ? v + 0.04 * v * v / c : v;
            const double a = std::abs (s);
            if (a <= k) return s;
            const double r = k + (c - k) * std::tanh ((a - k) / (c - k));
            return s < 0.0 ? -r : r;
        }

        // Find: three band-pass detectors; the band's centre moves to where the energy is
        void findStep (const double* y, int n)
        {
            static const double fr[3] = { 5000.0, 7000.0, 9500.0 };
            if ((tick++ & 31) == 0) { for (auto& c : ch) for (int i = 0; i < 3; ++i) c.fb[i].bandpass (sr, fr[i], 2.0); }
            double e[3] = {};
            for (int c = 0; c < std::min (n, 2); ++c)
                for (int i = 0; i < 3; ++i) { Chan& h = ch[(size_t) c]; const double a = std::abs (h.fb[i].process (y[c])); h.fe[i] += (a - h.fe[i]) * 0.0007; e[i] += h.fe[i]; }
            double sw = 0.0, lf = 0.0;
            for (int i = 0; i < 3; ++i) { const double w = e[i] * e[i]; sw += w; lf += w * std::log (fr[i]); }
            if (sw > 1.0e-10) { const double target = std::clamp (std::exp (lf / sw), 4000.0, 11000.0); findF += (target - findF) * 0.0004; }
        }

        double sr = 48000.0; int gl = 96, ll = 144;
        std::array<Chan, 8> ch;
        float last[kNumParams] {}; bool cached = false;
        int gMode = 0, dMode = 0, lChar = 0, gHoldS = 0, slotsUsed = 2, tick = 0;
        double gThr = -50.0, gRange = 40.0, gRatio = 2.5, gHyst = 4.0, gAtk = 0.9, gRel = 0.99;
        double dFreq = 6500.0, dWidth = 1.5, dThr = -30.0, dRatio = 4.0, dRange = 10.0, dAtk = 0.9, dRel = 0.99, click = 0.5, findF = 6500.0, fcNow = -1.0;
        bool dListen = false, dFind = false, lOn = true, lAuto = true, dynLfe = false;
        double inG = 1.0, ceilDb = -1.0, ceil = 0.89, relMs = 100.0, link = 1.0, avgRed = 0.0;
        double inPk = 0.0, outPk = 0.0, tpMax = 0.0, grMax = 0.0, vGate = 0.0, vDe = 0.0, vLim = 0.0;
        int layMask = 3; double actEnv[8] = {}, actC = 0.99998;     // actC: the activity envelope falls by 1/e in about 2 s at 48 kHz (set in prepare)
        double msIn = 0.0, msOut = 0.0, pwC = 0.0001, gLev = -120.0, dLev = -120.0, chG[8] = {}, chL[8] = {}; int gOpenN = 0;
        sk::LoudMeter meter;
    };
}
