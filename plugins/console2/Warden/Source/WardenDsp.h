#pragma once

// Warden DSP (plain C++, no JUCE): a gate / expander, a de-esser and a look-ahead true-peak limiter in one chain.
//
//   input -> [2 ms delay] -> gate / expander -> de-esser -> (Input push) -> character -> limiter (3 ms look-ahead, true peak) -> out
//
// Gate: a sidechain (high-pass, low-pass) level, a threshold with hysteresis and hold, Gate (to Range) or Expander (by Ratio); the audio is delayed 2 ms so it
//       opens before the sound. De-esser: a band-pass detector; Split Band takes the band off, Wide Band turns the whole sound down, Clicks catches short bright
//       bursts; Find moves the band to where the sibilance is strongest. Limiter: the requirement of every channel is the gain that brings its true peak (a windowed
//       sinc over 32 samples, at eighths between samples) to the ceiling; Link blends each channel's requirement with the strictest of all;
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
            ll = std::max (kTpHalf + 8, (int) std::lround (kLimLookMs * 0.001 * sr));
            // the requirement of a sample is known kTpHalf samples after it: the ramp is that much shorter, so the gain is down in time; the window also holds the interval before the sample
            la = ll - kTpHalf + 1; lw = la + 1;
            for (auto& c : ch) { c.gd.assign ((size_t) gl, 0.0); c.lb.assign ((size_t) (ll + 1), 0.0); c.db.assign ((size_t) (ll + 1), 0.0); c.qv.assign ((size_t) (lw + 1), 1.0); c.qi.assign ((size_t) (lw + 1), 0); c.held.assign ((size_t) la, 1.0); }
            ceilB.assign ((size_t) (ll + 1), 1.0);
            // the fixed detector speeds were set per sample at 48 kHz: the same times at every rate (exactly the same numbers at 48 kHz)
            kGUp = perSample (0.2); kGDn = perSample (0.002); kEfUp = perSample (0.12); kEfDn = perSample (0.008); kSlow = perSample (0.0007); kFind = perSample (0.0004);
            kCUp = perSample (0.5); kCDn = perSample (0.05); kAvg = perSample (0.00007); kVg = perSample (0.0005); kVd = perSample (0.001); kPk = 1.0 - perSample (0.0003);
            if (sr == 48000.0) kPk = 0.9997;
            fadeStep = 1.0 / std::max (1.0, 0.005 * sr); rampN = std::max (1, (int) std::lround (0.01 * sr)); kOff = std::exp (-1.0 / (0.002 * sr));
            for (auto& c : ch) for (int i = 0; i < 3; ++i) c.fb[i].bandpass (sr, kFindHz[i], 2.0);
            makeTruePeak();
            actC = std::exp (-1.0 / (2.0 * sr)); meter.prepare (sr); for (auto& m : meterX) m.prepare (sr); pwC = 1.0 - std::exp (-1.0 / (0.3 * sr));
            cached = false;
            reset();
        }
        void reset()
        {
            for (auto& c : ch)
            {
                std::fill (c.gd.begin(), c.gd.end(), 0.0); std::fill (c.lb.begin(), c.lb.end(), 0.0); std::fill (c.db.begin(), c.db.end(), 0.0);
                c.qh = c.qn = 0; c.hp = 0; std::fill (c.held.begin(), c.held.end(), 1.0);
                c.gdp = 0; c.ap = 0; c.sum = (double) la; c.rel = 1.0;
                c.gHp.reset(); c.gLp.reset(); c.gEnv = 0.0; c.gDb = 0.0; c.gOpen = false; c.gHold = 0;
                c.dBp.reset(); c.dHp.reset(); c.dHx.reset(); c.dEnv = 0.0; c.eF = c.eS = 0.0; c.cGr = 0.0;
                for (auto& b : c.fb) b.reset(); for (auto& e : c.fe) e = 0.0; for (auto& h : c.hist) h = 0.0;
            }
            lp = 0; clock = 0; fresh = true; snap();
            findF = 6500.0; fcNow = -1.0; avgRed = 0.0; inPk = outPk = 0.0; tpMax = 0.0; grMax = 0.0; meter.reset(); for (auto& m : meterX) m.reset();
            for (auto& a : actEnv) a = 0.0;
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
            dMode = std::clamp ((int) (v[pDMode] + 0.5f), 0, 3); dFreq = v[pDFreq];
            dAtk = sk::timeCoef (v[pDAtk] * 0.001, sr); dRel = sk::timeCoef (v[pDRel] * 0.001, sr); dListen = v[pDListen] > 0.5f; dFind = v[pDFind] > 0.5f;
            click = v[pClick] * 0.01;
            lOn = v[pLOn] > 0.5f; double ceilDb = v[pCeiling]; if (v[pSafe] > 0.5f) ceilDb = std::min (ceilDb, -1.0);
            // what would step at a block's edge glides over 10 ms instead (nothing glides before the first sample)
            inR.to (sk::dbToLin (v[pInput]), rampN); ceilR.to (sk::dbToLin (ceilDb), rampN);
            thrR.to (v[pDThr], rampN); slopeR.to (1.0 - 1.0 / v[pDRatio], rampN); rangeR.to (v[pDRange], rampN); freqR.to (dFreq, rampN); widthR.to (v[pDWidth], rampN);
            relMs = v[pLRel]; lAuto = v[pLAuto] > 0.5f; lChar = std::clamp ((int) (v[pLChar] + 0.5f), 0, 2); link = v[pLink] * 0.01;
            dynLfe = v[pDynLfe] > 0.5f;
            fcNow = -1.0;                                   // the detector's band is set again
            if (fresh) snap();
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
            v.peakDb = (float) (20.0 * std::log10 (tpMax + 1.0e-9)); v.maxGr = (float) grMax; v.lufs = (float) loudness();
        }

        void processMulti (const double* in, int numIn, double* out)
        {
            const int n = numIn >= 8 ? 8 : (numIn >= 6 ? 6 : std::max (1, std::min (2, numIn)));
            slotsUsed = n;
            double x[8] = {}, y[8] = {};
            double ip = 0.0;
            const bool bandMoves = freqR.left > 0 || widthR.left > 0;
            fresh = false; inR.step(); ceilR.step(); thrR.step(); slopeR.step(); rangeR.step(); freqR.step(); widthR.step();
            const double inG = inR.v, ceil = ceilR.v, dThr = thrR.v, dSlope = slopeR.v, dRange = rangeR.v;
            // +60 dBFS at the most: one broken sample (1e30) held the gate open and the meters up for many seconds
            for (int c = 0; c < n; ++c) { x[c] = std::isfinite (in[c]) ? std::clamp (in[c], -1000.0, 1000.0) : 0.0; ip = std::max (ip, std::abs (x[c])); }
            bool act[8];
            for (int c = 0; c < n; ++c) act[c] = c != 3 || dynLfe;

            // 1. the gate / expander, on the sound delayed by 2 ms
            {
                double L[8] = {}, lmax = -200.0;
                for (int c = 0; c < n; ++c)
                {
                    Chan& h = ch[(size_t) c];
                    const double a = std::abs (h.gLp.process (h.gHp.process (x[c])));
                    h.gEnv += (a - h.gEnv) * (a > h.gEnv ? kGUp : kGDn);
                    L[c] = 20.0 * std::log10 (h.gEnv + 1.0e-9);
                    if (act[c]) lmax = std::max (lmax, L[c]);
                }
                double gSum = 0.0; int gN = 0; gLev = lmax; gOpenN = 0;
                for (int c = 0; c < n; ++c)
                {
                    Chan& h = ch[(size_t) c];
                    chG[c] = -h.gDb; if (h.gOpen) ++gOpenN;
                    const double dly = h.gd[(size_t) h.gdp]; h.gd[(size_t) h.gdp] = x[c]; h.gdp = (h.gdp + 1) % gl;
                    if (gMode == 0 || ! act[c]) 
                    {   // switched off while it was shut: it opens over a few ms instead of a jump
                        h.gOpen = false; h.gHold = 0; h.gDb = h.gDb < -0.001 ? h.gDb * kOff : 0.0;
                        y[c] = h.gDb == 0.0 ? dly : dly * std::exp (h.gDb * 0.11512925464970229); continue;
                    }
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
                vGate += ((gN > 0 ? gSum / gN : 0.0) - vGate) * kVg;
            }

            // 2. the de-esser
            // a change of mode, Listen or Find fades to the untouched sound, switches there, and fades in again (5 ms each)
            if (cMode != dMode || cListen != dListen || cFind != dFind)
            {
                bool busy = false; if (cMode != 0) for (int c = 0; c < n; ++c) busy = busy || dAmt[c] > 0.0;
                if (! busy)
                {
                    if (cMode != dMode) for (auto& c : ch) { c.dBp.reset(); c.dHp.reset(); c.dHx.reset(); c.dEnv = c.eF = c.eS = c.cGr = 0.0; }
                    cMode = dMode; cListen = dListen; cFind = dFind; fcNow = -1.0;
                }
            }
            if (cMode != 0)
            {
                const bool leaving = cMode != dMode || cListen != dListen || cFind != dFind;
                if (cFind) findStep (y, n);
                const double fc = cFind ? findF : freqR.v;
                if (std::abs (fc - fcNow) > 1.0 || bandMoves) { fcNow = fc; const double q = std::clamp (1.0 / (std::max (0.2, widthR.v) * 0.7), 0.25, 6.0); for (auto& c : ch) c.dBp.bandpass (sr, fc, q); }
                double lv[8] = {}, band[8] = {}, hf[8] = {}, lmax = -200.0;
                for (int c = 0; c < n; ++c)
                {
                    Chan& h = ch[(size_t) c];
                    band[c] = h.dBp.process (y[c]);
                    if (cMode == 3)
                    {
                        hf[c] = h.dHp.process (y[c]);                                // what is taken off (the delayed sound)
                        const double a = std::abs (h.dHx.process (x[c]));            // what is measured: the sound 2 ms ahead, so the click is caught before it arrives
                        h.eF += (a - h.eF) * (a > h.eF ? kEfUp : kEfDn); h.eS += (a - h.eS) * kSlow;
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
                    const double tgt = ! leaving && (act[c] || cListen) ? 1.0 : 0.0;
                    dAmt[c] = dAmt[c] < tgt ? std::min (tgt, dAmt[c] + fadeStep) : std::max (tgt, dAmt[c] - fadeStep);
                    if (dAmt[c] == 0.0) continue;
                    Chan& h = ch[(size_t) c];
                    double gr = 0.0;
                    if (cMode == 3)
                    {
                        const double T = 6.0 - 4.0 * click;                                 // how many times its own average a burst has to be
                        const double base = std::max (h.eS, 1.0e-4) * T;
                        const double over = h.eF > 1.0e-3 && h.eF > base ? 20.0 * std::log10 (h.eF / base) : 0.0;
                        const double want = dRange > 0.0 ? std::min (dRange + 6.0, over) : 0.0;
                        h.cGr += (want - h.cGr) * (want > h.cGr ? kCUp : kCDn); gr = h.cGr;
                    }
                    else
                    {
                        const double l = lv[c] + (lmax - lv[c]) * link, over = l - dThr;
                        gr = over > 0.0 ? std::min (dRange, over * dSlope) : 0.0;
                    }
                    const double g = std::exp (-gr * 0.11512925464970229);
                    double w = y[c];
                    if (cListen) w = ! act[c] ? 0.0 : (cMode == 3 ? hf[c] : band[c]);          // (the LFE is not listened to: silent)
                    else if (cMode == 2) w *= g;
                    else if (cMode == 1) w -= band[c] * (1.0 - g);
                    else w -= hf[c] * (1.0 - g);
                    y[c] = dAmt[c] >= 1.0 ? w : y[c] + (w - y[c]) * dAmt[c];
                    if (! act[c]) continue;
                    dSum += gr; ++dN;
                }
                vDe += ((dN > 0 ? dSum / dN : 0.0) - vDe) * kVd;
            }
            else { vDe *= 1.0 - kVd; dLev = -120.0; }

            // 3. the limiter. It also runs while it is off (not heard, not shown), so switching it on or off is a 5 ms fade between two sounds in time with each other
            double o[8] = {};
            {
                { const double t = lOn ? 1.0 : 0.0; lAmt = lAmt < t ? std::min (t, lAmt + fadeStep) : std::max (t, lAmt - fadeStep); }
                if (cAmt < 1.0) cAmt = std::min (1.0, cAmt + fadeStep);
                else if (cChar != lChar) { oldChar = cChar; cChar = lChar; cAmt = fadeStep; }
                const int len = ll + 1, rd = (lp + 1) % len;
                ceilB[(size_t) lp] = ceil; const double top = ceilB[(size_t) rd];       // the ceiling the sound now leaving was measured with
                double req[8], rmin = 1.0;
                for (int c = 0; c < n; ++c)
                {
                    Chan& h = ch[(size_t) c];
                    double u = y[c] * inG;
                    if (cAmt < 1.0) { const double p = character (u, oldChar, ceil), q = character (u, cChar, ceil); u = p + (q - p) * cAmt; }
                    else if (cChar != 0) u = character (u, cChar, ceil);
                    const double pk = truePeak (h, u, ceil);
                    h.lb[(size_t) lp] = u; h.db[(size_t) lp] = y[c];
                    req[c] = pk > ceil ? ceil / pk : 1.0; rmin = std::min (rmin, req[c]);
                }
                double ms = relMs;                                             // release: fixed, or longer after a long loud stretch
                if (lAuto) { const double w = std::clamp (avgRed * 12.0, 0.0, 1.0); ms = relMs * (0.25 + 1.75 * w); }
                const double relC = sk::timeCoef (std::max (0.5, ms) * 0.001, sr);
                double worst = 1.0;
                for (int c = 0; c < n; ++c)
                {
                    Chan& h = ch[(size_t) c];
                    const double r = req[c] + (rmin - req[c]) * link;
                    const double hh = h.windowMin (r, clock, lw);
                    h.rel = hh < h.rel ? hh : relC * h.rel + (1.0 - relC) * hh;
                    h.sum += h.rel - h.held[(size_t) h.ap]; h.held[(size_t) h.ap] = h.rel; if (++h.ap >= la) h.ap = 0;
                    const double gg = std::min (h.sum / la, 1.0), dry = h.db[(size_t) rd];
                    const double wet = std::clamp (h.lb[(size_t) rd] * gg, -top, top);
                    o[c] = lAmt >= 1.0 ? wet : (lAmt <= 0.0 ? dry : dry + (wet - dry) * lAmt);
                    worst = std::min (worst, gg); chL[c] = lAmt > 0.0 && gg < 1.0 ? -20.0 * std::log10 (std::max (1.0e-6, gg)) : 0.0;
                }
                lp = rd; ++clock;
                avgRed += ((1.0 - worst) - avgRed) * kAvg;
                vLim = lAmt > 0.0 && worst < 1.0 ? -20.0 * std::log10 (std::max (1.0e-6, worst)) : 0.0;
                grMax = std::max (grMax, vLim);
            }
            double op = 0.0;
            for (int k = 0; k < 8; ++k) { const double a = k < n ? std::max (std::abs (x[k]), std::abs (o[k])) : 0.0; actEnv[k] = std::max (std::min (a, 1.0), actEnv[k] * actC); }
            for (int k = 0; k < 8; ++k) { out[k] = k < n ? o[k] : 0.0; op = std::max (op, std::abs (out[k])); }
            if (! std::isfinite (op)) { for (int k = 0; k < 8; ++k) out[k] = 0.0; reset(); return; }
            { double pi = 0.0, po = 0.0; for (int c = 0; c < n; ++c) { pi += x[c] * x[c]; po += out[c] * out[c]; } msIn += (pi / n - msIn) * pwC; msOut += (po / n - msOut) * pwC; }
            meter.process (out[0], n >= 2 ? out[1] : out[0]);
            if (n >= 6)
            {   // surround: the centre too, the surrounds weighted as BS.1770 says (the sides at 1.41, the rears of 7.1 at 1), the LFE not counted
                meterX[0].process (out[2], 0.0); meterX[1].process (out[4] * 1.18742, out[5] * 1.18742);
                if (n >= 8) meterX[2].process (out[6], out[7]);
            }
            tpMax = std::max (tpMax, op);
            inPk = std::max (inPk * kPk, ip); outPk = std::max (outPk * kPk, op);
        }
        void process (double inL, double inR, double* out) { const double i2[2] = { inL, inR }; processMulti (i2, 2, out); }

        // tests and the window
        void clearReport() { tpMax = 0.0; grMax = 0.0; }
        double gateReduction() const { return vGate; }
        double deessReduction() const { return vDe; }
        double limiterReduction() const { return vLim; }
        double findFrequency() const { return findF; }

    private:
        static constexpr int kTpHalf = 16;
        static constexpr double kFindHz[3] = { 5000.0, 7000.0, 9500.0 };
        struct Chan
        {
            std::vector<double> gd, lb, db, held, qv; std::vector<long long> qi;
            int gdp = 0, ap = 0, qh = 0, qn = 0, hp = 0; double sum = 1.0, rel = 1.0;

            // the smallest of the last w values (a queue of rising values: the same few steps for every sample, whatever the sound)
            double windowMin (double v, long long now, int w)
            {
                const int cap = (int) qv.size();
                auto at = [&] (int k) { const int i = qh + k; return (size_t) (i >= cap ? i - cap : i); };
                while (qn > 0 && qv[at (qn - 1)] >= v) --qn;
                qv[at (qn)] = v; qi[at (qn)] = now; ++qn;
                while (qi[(size_t) qh] <= now - w) { if (++qh >= cap) qh = 0; --qn; }
                return qv[(size_t) qh];
            }
            sk::Biquad gHp, gLp, dBp, dHp, dHx, fb[3];
            double gEnv = 0.0, gDb = 0.0, dEnv = 0.0, eF = 0.0, eS = 0.0, cGr = 0.0, fe[3] = {};
            bool gOpen = false; int gHold = 0;
            double hist[4 * kTpHalf] = {};     // the last 2 * kTpHalf samples, written twice so they can be read in one run
        };

        // a value that glides to its target in n steps and then is exactly the target
        struct Ramp
        {
            double v = 0.0, t = 0.0, d = 0.0; int left = 0;
            void to (double x, int n) { if (x == t) return; t = x; left = n; d = (t - v) / n; }
            void step() { if (left > 0) { v += d; if (--left == 0) v = t; } }
            void snap() { v = t; left = 0; }
        };
        void snap()
        {
            for (auto* r : { &inR, &ceilR, &thrR, &slopeR, &rangeR, &freqR, &widthR }) r->snap();
            cMode = dMode; cListen = dListen; cFind = dFind; cChar = oldChar = lChar; cAmt = 1.0; lAmt = lOn ? 1.0 : 0.0;
            for (int c = 0; c < 8; ++c) dAmt[c] = dMode != 0 && (c != 3 || dynLfe || dListen) ? 1.0 : 0.0;
            std::fill (ceilB.begin(), ceilB.end(), ceilR.v);
        }
        double perSample (double c48) const { return sr == 48000.0 ? c48 : 1.0 - std::pow (1.0 - c48, 48000.0 / sr); }

        // The true peak. Between samples kTpHalf and kTpHalf + 1 back the wave is rebuilt with a windowed sinc (the old four-point cubic read a 12 kHz tone at
        // 48 kHz 1.1 dB low, and higher ones lower still). Long enough to read what Soft and Warm add near the top of the range too: within about 0.1 dB.
        void makeTruePeak()
        {
            tpGain = 1.0;
            auto bessel = [] (double x) { double s = 1.0, t = 1.0; for (int k = 1; k < 30; ++k) { t *= (x / (2.0 * k)) * (x / (2.0 * k)); s += t; } return s; };
            for (int p = 0; p < tpPhases; ++p)
            {
                const double f = (p + 1.0) / (tpPhases + 1.0); double sum = 0.0, ab = 0.0;
                for (int k = 0; k < 2 * kTpHalf; ++k)
                {
                    const double t = k - (kTpHalf - 1) - f, w = t / kTpHalf, s = std::sin (sk::pi * t) / (sk::pi * t);
                    tpC[p][k] = s * bessel (2.2 * std::sqrt (std::max (0.0, 1.0 - w * w))) / bessel (2.2); sum += tpC[p][k];
                }
                for (double& q : tpC[p]) { q /= sum; ab += std::abs (q); }
                tpGain = std::max (tpGain, ab);
            }
        }
        double truePeak (Chan& h, double u, double limit) const
        {
            constexpr int T = 2 * kTpHalf;
            h.hist[h.hp] = h.hist[h.hp + T] = u; if (++h.hp >= T) h.hp = 0;
            const double* z = h.hist + h.hp;                                   // oldest first
            double pk = std::abs (z[kTpHalf - 1]), m[4] = {};
            for (int k = 0; k < T; k += 4) for (int j = 0; j < 4; ++j) { const double a = std::abs (z[k + j]); m[j] = a > m[j] ? a : m[j]; }
            const double mx = std::max (std::max (m[0], m[1]), std::max (m[2], m[3]));
            if (mx * tpGain <= limit) return pk;                               // nothing between these samples can reach the ceiling
            for (int p = 0; p < tpPhases; ++p)
            {
                const double* q = tpC[p]; double a = 0.0, b = 0.0, d = 0.0, e = 0.0;
                for (int k = 0; k < T; k += 4) { a += q[k] * z[k]; b += q[k + 1] * z[k + 1]; d += q[k + 2] * z[k + 2]; e += q[k + 3] * z[k + 3]; }
                pk = std::max (pk, std::abs (a + b + d + e));
            }
            return pk;
        }
        double loudness() const
        {
            if (slotsUsed < 6) return meter.momentary();
            auto pw = [] (const sk::LoudMeter& m) { return std::pow (10.0, 0.1 * (m.momentary() + 0.691)); };
            double p = pw (meter) + pw (meterX[0]) + pw (meterX[1]); if (slotsUsed >= 8) p += pw (meterX[2]);
            return -0.691 + 10.0 * std::log10 (p + 1.0e-12);
        }

        // a rounded-off peak: below 0.6 of the ceiling nothing changes; above it the level eases toward the ceiling. Warm adds a small bias (even harmonics).
        static double character (double v, int kind, double c)
        {
            if (kind == 0) return v;
            const double k = 0.6 * c;
            if (kind == 2) v = std::max (v, -12.5 * c);        // where the bias turns round: below it a loud negative peak came out positive
            const double s = kind == 2 ? v + 0.04 * v * v / c : v;
            const double a = std::abs (s);
            if (a <= k) return s;
            const double r = k + (c - k) * std::tanh ((a - k) / (c - k));
            return s < 0.0 ? -r : r;
        }

        // Find: three band-pass detectors; the band's centre moves to where the energy is
        void findStep (const double* y, int n)
        {
            double e[3] = {};
            for (int c = 0; c < n; ++c)                 // every channel but the LFE (it heard only left and right: nothing on a voice in the centre)
              if (c != 3)
                for (int i = 0; i < 3; ++i) { Chan& h = ch[(size_t) c]; const double a = std::abs (h.fb[i].process (y[c])); h.fe[i] += (a - h.fe[i]) * kSlow; e[i] += h.fe[i]; }
            double sw = 0.0, lf = 0.0;
            for (int i = 0; i < 3; ++i) { const double w = e[i] * e[i]; sw += w; lf += w * std::log (kFindHz[i]); }
            if (sw > 1.0e-10) { const double target = std::clamp (std::exp (lf / sw), 4000.0, 11000.0); findF += (target - findF) * kFind; }
        }

        double sr = 48000.0; int gl = 96, ll = 144, la = 129, lw = 130, lp = 0; long long clock = 0;
        std::vector<double> ceilB; Ramp inR, ceilR, thrR, slopeR, rangeR, freqR, widthR; bool fresh = true;
        static constexpr int tpPhases = 7; double tpC[tpPhases][2 * kTpHalf] = {}, tpGain = 1.0;
        double kGUp = 0.2, kGDn = 0.002, kEfUp = 0.12, kEfDn = 0.008, kSlow = 0.0007, kFind = 0.0004, kCUp = 0.5, kCDn = 0.05, kAvg = 0.00007, kVg = 0.0005, kVd = 0.001, kPk = 0.9997, kOff = 0.99, fadeStep = 0.004;
        int rampN = 480, cMode = 0, cChar = 0, oldChar = 0; bool cListen = false, cFind = false; double dAmt[8] = {}, lAmt = 1.0, cAmt = 1.0;
        std::array<Chan, 8> ch;
        float last[kNumParams] {}; bool cached = false;
        int gMode = 0, dMode = 0, lChar = 0, gHoldS = 0, slotsUsed = 2;
        double gThr = -50.0, gRange = 40.0, gRatio = 2.5, gHyst = 4.0, gAtk = 0.9, gRel = 0.99;
        double dFreq = 6500.0, dAtk = 0.9, dRel = 0.99, click = 0.5, findF = 6500.0, fcNow = -1.0;
        bool dListen = false, dFind = false, lOn = true, lAuto = true, dynLfe = false;
        double relMs = 100.0, link = 1.0, avgRed = 0.0;
        double inPk = 0.0, outPk = 0.0, tpMax = 0.0, grMax = 0.0, vGate = 0.0, vDe = 0.0, vLim = 0.0;
        int layMask = 3; double actEnv[8] = {}, actC = 0.99998;     // actC: the activity envelope falls by 1/e in about 2 s at 48 kHz (set in prepare)
        double msIn = 0.0, msOut = 0.0, pwC = 0.0001, gLev = -120.0, dLev = -120.0, chG[8] = {}, chL[8] = {}; int gOpenN = 0;
        sk::LoudMeter meter, meterX[3];     // left and right; the centre, the sides, the rears
    };
}
