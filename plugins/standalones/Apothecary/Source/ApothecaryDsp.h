#pragma once
// Apothecary - Mix: the engine. Plain C++17, header-only, no JUCE.
// A mix-bus insert for mono, stereo, 5.1 and 7.1 (in = out), engine channel order
// L R C LFE Ls Rs Lsr Rsr (the processor maps the host's order onto it).
//
// Signal path (constant latency = getLatencySamples(), the limiter's look-ahead):
//   in -> [pre tap] -> TONE (rumble HP, tilt, per-group low shelf / two bells / high shelf / trim,
//   surround polarity) -> MACROS (Weight, Air, Depth, Punch, same-loudness compensated) -> GLUE
//   (feed-forward, linked across the groups with per-group sensitivity and depth) -> SPACE
//   (front / surround width, surround balance, mono bass) -> DIALOGUE LIFT (ducks 1-4 kHz of the
//   other channels while the centre speaks) -> LFE (bass redirect, LFE low-pass) -> SPEC MASTER
//   (slow loudness rider + output trim) -> true-peak look-ahead LIMITER (bus / spec ceiling, and a
//   separate LFE ceiling) -> bypass crossfade -> [post tap] -> out
// Every module is skipped while it sits at its neutral value, so with every control at its
// default and the Spec Master off the output is the input delayed by the latency, bit for bit.
//
// Threading: prepare()/reset() must not run concurrently with process(). setParams() and
// process() run on the audio thread. readAnalysis() is for ONE reader thread (the UI timer);
// resetMeters() may be called from any thread. process() never allocates or locks.

#include "ApothecaryAnalysis.h"

namespace apo
{
namespace detail
{
// One gain path of the look-ahead limiter (Loudmark's TpLimiter): sliding minimum of the
// required gain over W, instant attack / exponential release, then an L-sample moving average.
class GainPath
{
public:
    void prepare (int w, int l, double rel)
    {
        W = w; L = l; relCoef = rel;
        dqVal.assign ((size_t) W + 1, 1.0); dqIdx.assign ((size_t) W + 1, 0); box.assign ((size_t) L, 1.0);
        reset();
    }
    void reset()
    {
        std::fill (box.begin(), box.end(), 1.0);
        boxPos = 0; boxSum = (double) L; nonUnity = 0; dqHead = dqTail = 0; n = 0; r = 1.0; gain = 1.0;
    }
    inline double step (double req)
    {
        const int cap = W + 1;
        while (dqHead != dqTail)
        {
            const int last = (dqTail == 0 ? cap : dqTail) - 1;
            if (dqVal[(size_t) last] >= req) dqTail = last; else break;
        }
        dqVal[(size_t) dqTail] = req; dqIdx[(size_t) dqTail] = n;
        dqTail = (dqTail + 1 == cap) ? 0 : dqTail + 1;
        while (dqIdx[(size_t) dqHead] + (uint64_t) W <= n) dqHead = (dqHead + 1 == cap) ? 0 : dqHead + 1;
        const double m = dqVal[(size_t) dqHead];
        ++n;
        if (m <= r) r = m;
        else { r = m - (m - r) * relCoef; if (m - r < 1.0e-9) r = m; }
        const double old = box[(size_t) boxPos];
        if (old != 1.0) --nonUnity;
        if (r != 1.0) ++nonUnity;
        box[(size_t) boxPos] = r;
        boxPos = (boxPos + 1 == L) ? 0 : boxPos + 1;
        boxSum += r - old;
        if (nonUnity == 0) { boxSum = (double) L; gain = 1.0; }
        else gain = std::min (1.0, boxSum / (double) L);
        return gain;
    }
private:
    int W = 168, L = 144;
    double relCoef = 0.999;
    std::vector<double> dqVal, box;
    std::vector<uint64_t> dqIdx;
    int boxPos = 0, nonUnity = 0, dqHead = 0, dqTail = 0;
    uint64_t n = 0;
    double boxSum = 0.0, r = 1.0, gain = 1.0;
};

// True-peak look-ahead limiter, linked over all channels, plus a second path for the LFE only.
class Limiter
{
public:
    void prepare (double fs, int nCh, int lfeCh)
    {
        numCh = nCh; lfe = lfeCh;
        L = std::max (1, (int) std::lround (0.003 * fs));
        const int W = L + 2 * kH;
        D = L + kH + lm::TruePeak::kDelay - 1;
        const double rel = std::exp (-1.0 / (0.06 * fs));
        det.prepare (nCh);
        mainPath.prepare (W, L, rel); lfePath.prepare (W, L, rel);
        delay.assign ((size_t) nCh * (size_t) D, 0.0f);
        reset();
    }
    void reset() { det.reset(); mainPath.reset(); lfePath.reset(); std::fill (delay.begin(), delay.end(), 0.0f); dPos = 0; gMain = gLfe = 1.0; }
    int latency() const { return D; }
    double mainGain() const { return gMain; }
    double lfeGain() const { return gLfe; }

    inline void step (const float* in, float* out, double thr, bool active, double thrLfe, bool lfeActive)
    {
        float pk = 0.0f, pkL = 0.0f;
        for (int c = 0; c < numCh; ++c) { const float p = det.push (c, in[c]); pk = std::max (pk, p); if (c == lfe) pkL = p; }
        gMain = mainPath.step (active && pk > thr ? thr / pk : 1.0);
        gLfe = lfePath.step (lfeActive && lfe >= 0 && pkL > thrLfe ? thrLfe / pkL : 1.0);
        const float g = (float) gMain, gl = (float) (gMain * gLfe);
        for (int c = 0; c < numCh; ++c)
        {
            float* d = &delay[(size_t) c * (size_t) D];
            const float o = d[dPos];
            d[dPos] = in[c];
            out[c] = o * (c == lfe ? gl : g);
        }
        dPos = (dPos + 1 == D) ? 0 : dPos + 1;
    }
private:
    static constexpr int kH = 12;
    int numCh = 2, lfe = -1, L = 144, D = 161, dPos = 0;
    lm::TruePeak det;
    GainPath mainPath, lfePath;
    std::vector<float> delay;
    double gMain = 1.0, gLfe = 1.0;
};

// one-pole smoothed value; settles exactly on its target
struct Sm
{
    double v = 0.0, t = 0.0;
    void reset (double x) { v = t = x; }
    bool step (double a, double eps)
    {
        if (v == t) return false;
        v = t + (v - t) * a;
        if (std::fabs (v - t) < eps) v = t;
        return true;
    }
    bool idleAt (double x) const { return v == x && t == x; }
};

struct OnePole
{
    double z = 0.0, a = 0.0;
    void set (double fs, double f) { a = std::exp (-2.0 * dsp::kPi * std::min (f, 0.45 * fs) / fs); }
    inline double lp (double x) { z = x + (z - x) * a; return z; }
    inline double hp (double x) { return x - lp (x); }
    void reset() { z = 0.0; }
    void flush() { z = dsp::flushTiny (z); }
};

// phase-only decorrelator: a cascade of second-order all-passes
struct Decorrelator
{
    static constexpr int kN = 5;
    dsp::BQ c[kN]; dsp::BQS s[kN];
    void prepare (double fs, double scale)
    {
        static constexpr double f[kN] = { 180.0, 470.0, 1150.0, 2900.0, 7100.0 };
        for (int i = 0; i < kN; ++i) c[i] = dsp::allpass (fs, f[i] * scale, 0.55);
    }
    inline double tick (double x) { for (int i = 0; i < kN; ++i) x = s[i].tick (c[i], x); return x; }
    void reset() { for (auto& q : s) q.reset(); }
    void flush() { for (auto& q : s) q.flush(); }
};
} // namespace detail

class ApothecaryDsp
{
public:
    static constexpr int kSub = 32;              // control-rate sub-block (samples)
    static constexpr double kLimiterMarginDb = 0.1;

    ApothecaryDsp() { defaultValues (pv); }
    ApothecaryDsp (const ApothecaryDsp&) = delete;
    ApothecaryDsp& operator= (const ApothecaryDsp&) = delete;

    void prepare (double sampleRate, int numChannels)
    {
        fs = sampleRate > 0.0 ? sampleRate : 48000.0;
        lay = Layout::make (numChannels);
        nCh = lay.nCh;
        preTap.prepare (fs, lay, false);
        postTap.prepare (fs, lay, true);
        float wts[kMaxCh]; lm::loudnessWeights (lay, wts);
        riderAn.prepare (fs, nCh, wts, false);
        for (int c = 0; c < kMaxCh; ++c) kw[c] = wts[c];
        lim.prepare (fs, nCh, lay.lfe);
        dry.assign ((size_t) nCh * (size_t) lim.latency(), 0.0f);
        lm::kWeighting (fs, kShelf, kHp);
        aSm = std::exp (-(double) kSub / (0.03 * fs));
        aSmFast = std::exp (-(double) kSub / (0.01 * fs));
        preCoef = std::exp (-1.0 / (0.02 * fs));
        bypassStep = 1.0 / std::max (1.0, 0.02 * fs);
        publishEvery = std::max (1, (int) std::lround (0.05 * fs));
        for (int i = 0; i < 6; ++i) deco[i].prepare (fs, 0.83 + 0.09 * i);
        for (auto& o : bloomHp) o.set (fs, 150.0);
        for (auto& o : satDc) o.set (fs, 25.0);
        satLp = dsp::lowpass (fs, 120.0, 0.7071);
        excHp1 = dsp::highpass (fs, 3500.0, 0.7071);
        excHp2 = dsp::highpass (fs, 5000.0, 0.7071);
        dlgHp = dsp::highpass (fs, 1000.0, 0.7071);
        dlgLp = dsp::lowpass (fs, 4000.0, 0.7071);
        punchFa = std::exp (-1.0 / (0.0005 * fs)); punchFr = std::exp (-1.0 / (0.015 * fs));
        punchSa = std::exp (-1.0 / (0.025 * fs));  punchSr = std::exp (-1.0 / (0.15 * fs));
        punchAvg4 = std::exp (-4.0 / (1.0 * fs));
        glueRmsA = std::exp (-1.0 / (0.005 * fs));
        reset();
    }

    void reset()
    {
        preTap.reset(); postTap.reset(); riderAn.resetAll(); lim.reset();
        std::fill (dry.begin(), dry.end(), 0.0f); dryPos = 0;
        std::memset (fin, 0, sizeof fin); std::memset (fout, 0, sizeof fout); fifoPos = 0;
        resetTone(); resetMacros(); resetGlue(); resetSpace(); resetDialogue(); resetLfe();
        const float* v = pv;
        rumbleMix.reset (v[pRumbleHp] >= 10.0f ? 1.0 : 0.0); rumbleHz.reset (std::max (10.0f, v[pRumbleHp]));
        tilt.reset (v[pTilt]);
        for (int g = 0; g < kNumGroups; ++g)
        {
            for (int f = 0; f < kGF; ++f) gs[g][f].reset (groupTarget (g, f));
            pol[g].reset (polTarget (g));
            toneDirty[g] = true;
        }
        for (int m = 0; m < 4; ++m) macro[m].reset (v[pWeight + m] * 0.01);
        macroComp.reset (1.0); macroOn = false;
        glueThr.reset (v[pGlueThresh]); glueRatio.reset (v[pGlueRatio]); glueMakeup.reset (v[pGlueMakeup]);
        glueLink.reset (v[pGlueLink] * 0.01); glueMix.reset (v[pGlueMix] * 0.01);
        frontW.reset (v[pFrontWidth] * 0.01); surW.reset (v[pSurWidth] * 0.01); surBal.reset (v[pSurBalance]);
        monoMix.reset (v[pMonoBass] >= 20.0f ? 1.0 : 0.0); monoHz.reset (std::max (20.0f, v[pMonoBass]));
        dlgLift.reset (v[pDlgLift] * 0.01);
        redirMix.reset (v[pBassRedirect] >= 30.0f ? 1.0 : 0.0); redirHz.reset (std::max (30.0f, v[pBassRedirect]));
        lfeLpMix.reset (v[pLfeLowpass] >= 30.0f ? 1.0 : 0.0); lfeLpHz.reset (std::max (30.0f, v[pLfeLowpass]));
        lfeLpDirty = redirDirty = monoDirty = rumbleDirty = tiltDirty = true;
        rideDb = 0.0; corrDb = 0.0; riderPow = 0.0; riderInit = false; gPre = 1.0;
        outLoudAvg = -120.0; avgGrDb = 0.0; specState = kSpecOff; riderAtLimit = false;
        bypassMix = pv[pBypass] > 0.5f ? 1.0 : 0.0;
        sinceSpecOn = 0.0;
        publishCount = 0; serial = 0;
        resetDyn();
    }

    // the sound still on its way (the look-ahead), not the measurements: for a host that stops and starts again
    void clearAudio()
    {
        lim.reset();
        std::fill (dry.begin(), dry.end(), 0.0f); dryPos = 0;
        std::memset (fin, 0, sizeof fin); std::memset (fout, 0, sizeof fout); fifoPos = 0;
    }

    int getLatencySamples() const { return lim.latency() + kSub; }
    const Layout& layout() const { return lay; }
    double sampleRate() const { return fs; }

    // audio thread, before process(): the full parameter array (kNumParams values, real units)
    void setParams (const float* values)
    {
        for (int p = 0; p < kNumParams; ++p)
        {
            const float x = values[p];
            pv[p] = std::isfinite (x) ? clampParam (p, x) : kParams[p].def;
        }
    }
    const float* params() const { return pv; }

    // UI thread (one reader): copies the newest analysis; false if nothing new since the last read
    bool readAnalysis (Analysis& out) { return tb.read (out); }
    // UI thread: the measured reference curve (10 values, dB vs pink); used while the context is Reference
    void setReference (const float* curve)
    {
        for (int b = 0; b < kNumBands; ++b) refCurve[b].store (curve[b], std::memory_order_relaxed);
        refVersion.fetch_add (1, std::memory_order_release);
    }
    void resetMeters() { cmdReset.store (true); }

    // Audio is processed on a fixed 32-sample grid (an internal FIFO), so the result does not
    // depend on the host's block size; this adds kSub samples to the latency.
    void process (float* const* ch, int n)
    {
        if (n <= 0) return;
        int i = 0;
        while (i < n)
        {
            const int k = std::min (n - i, kSub - fifoPos);
            for (int c = 0; c < nCh; ++c)
            {
                float* x = ch[c] + i;
                float* fi = fin[c] + fifoPos;
                const float* fo = fout[c] + fifoPos;
                for (int j = 0; j < k; ++j) { const float v = x[j]; x[j] = fo[j]; fi[j] = v; }
            }
            fifoPos += k; i += k;
            if (fifoPos == kSub) { processChunk(); fifoPos = 0; }
        }
    }

private:
    void processChunk()
    {
        const int len = kSub;
        if (cmdReset.exchange (false)) { preTap.clearStats(); postTap.clearStats(); outLoudAvg = -120.0; avgGrDb = 0.0; }
        const float* inPtr[kMaxCh];
        float* outPtr[kMaxCh];
        for (int c = 0; c < nCh; ++c) { inPtr[c] = fin[c]; outPtr[c] = fout[c]; }
        preTap.process (inPtr, len);
        updateTargets();
        for (int c = 0; c < nCh; ++c) { const float* s = fin[c]; double* d = w[c]; for (int i = 0; i < len; ++i) d[i] = s[i]; }

        stageTone (len);
        stageMacros (len);
        stageGlue (len);
        stageSpace (len);
        stageDialogue (len);
        stageLfe (len);
        stageRider (len);

        // output trim + rider gain, limiter, bypass crossfade
        float in[kMaxCh], out[kMaxCh];
        double blockMin = 1.0;
        const bool specOn = pv[pSpecOn] > 0.5f, busOn = pv[pBusLimit] > 0.5f;
        double ceil = 0.0;
        if (specOn && busOn) ceil = std::min (pv[pCeiling], pv[pBusCeiling]);
        else if (specOn) ceil = pv[pCeiling];
        else ceil = pv[pBusCeiling];
        const double thr = dsp::db2lin (ceil - kLimiterMarginDb);
        double lceil = 0.0; bool lfeOn = false;
        if (pv[pLfeLimit] > 0.5f) { lceil = pv[pLfeCeiling]; lfeOn = true; }
        if (specOn) { lceil = lfeOn ? std::min ((double) pv[pSpecLfeCeil], lceil) : pv[pSpecLfeCeil]; lfeOn = true; }
        const double thrL = dsp::db2lin (lceil - kLimiterMarginDb);
        const double gT = dsp::db2lin (rideDb + pv[pOutput]);
        const double bT = pv[pBypass] > 0.5f ? 1.0 : 0.0;
        const int D = lim.latency();
        for (int i = 0; i < len; ++i)
        {
            if (gPre != gT) { gPre = gT + (gPre - gT) * preCoef; if (std::fabs (gPre - gT) < 1.0e-9) gPre = gT; }
            if (gPre == 1.0) for (int c = 0; c < nCh; ++c) in[c] = (float) w[c][i];
            else for (int c = 0; c < nCh; ++c) in[c] = (float) (w[c][i] * gPre);
            lim.step (in, out, thr, specOn || busOn, thrL, lfeOn);
            blockMin = std::min (blockMin, lim.mainGain());
            minLfeGr = std::min (minLfeGr, lim.lfeGain());
            if (bypassMix != bT) { bypassMix += bT > bypassMix ? bypassStep : -bypassStep; if (std::fabs (bypassMix - bT) < bypassStep) bypassMix = bT; }
            for (int c = 0; c < nCh; ++c)
            {
                float* dl = &dry[(size_t) c * (size_t) D];
                const float d = dl[dryPos];
                dl[dryPos] = fin[c][i];
                if (bypassMix == 0.0) fout[c][i] = out[c];
                else if (bypassMix == 1.0) fout[c][i] = d;
                else fout[c][i] = (float) (out[c] + (d - out[c]) * bypassMix);
            }
            dryPos = (dryPos + 1 == D) ? 0 : dryPos + 1;
        }

        minGr = std::min (minGr, blockMin);
        postTap.process (outPtr, len);
        updateSpecReport (len, blockMin);
        publishCount += len;
        if (publishCount >= publishEvery) { publishCount = 0; publish(); }
    }

    // ------------------------------------------------------------------ targets
    float groupTarget (int g, int f) const
    {
        const float v = pv[gp (g, f)];
        return f == gfTrim ? (float) dsp::db2lin (v) : (f == gfDepth ? v * 0.01f : v);
    }
    double polTarget (int g) const
    {
        const int flip = (int) std::lround (pv[pSurFlip]);
        if (g == gSides && (flip & 1)) return -1.0;
        if (g == gRears && (flip & 2)) return -1.0;
        return 1.0;
    }

    // the doctor's tone curve: the context's, or the measured reference
    void updateContextCurve()
    {
        const int ctx = std::min ((int) kCtxReference, std::max (0, (int) std::lround (pv[pContext])));
        const uint32_t rv = refVersion.load (std::memory_order_acquire);
        if (ctx == ctxApplied && (ctx != kCtxReference || rv == refApplied)) return;
        float c[kNumBands];
        for (int b = 0; b < kNumBands; ++b)
            c[b] = (ctx == kCtxReference && rv > 0) ? refCurve[b].load (std::memory_order_relaxed) : kContextCurve[ctx][b];
        preTap.setTarget (c); postTap.setTarget (c);
        ctxApplied = ctx; refApplied = rv;
    }

    void updateTargets()
    {
        const float* v = pv;
        updateContextCurve();
        rumbleMix.t = v[pRumbleHp] >= 10.0f ? 1.0 : 0.0;
        if (v[pRumbleHp] >= 10.0f) rumbleHz.t = v[pRumbleHp];
        tilt.t = v[pTilt];
        for (int g = 0; g < kNumGroups; ++g)
        {
            for (int f = 0; f < kGF; ++f) gs[g][f].t = groupTarget (g, f);
            pol[g].t = polTarget (g);
        }
        for (int m = 0; m < 4; ++m) macro[m].t = v[pWeight + m] * 0.01;
        glueThr.t = v[pGlueThresh]; glueRatio.t = v[pGlueRatio]; glueMakeup.t = v[pGlueMakeup];
        glueLink.t = v[pGlueLink] * 0.01; glueMix.t = v[pGlueMix] * 0.01;
        frontW.t = v[pFrontWidth] * 0.01; surW.t = v[pSurWidth] * 0.01; surBal.t = v[pSurBalance];
        monoMix.t = v[pMonoBass] >= 20.0f ? 1.0 : 0.0; if (v[pMonoBass] >= 20.0f) monoHz.t = v[pMonoBass];
        dlgLift.t = lay.centre >= 0 ? v[pDlgLift] * 0.01 : 0.0;
        redirMix.t = (lay.lfe >= 0 && v[pBassRedirect] >= 30.0f) ? 1.0 : 0.0; if (v[pBassRedirect] >= 30.0f) redirHz.t = v[pBassRedirect];
        lfeLpMix.t = (lay.lfe >= 0 && v[pLfeLowpass] >= 30.0f) ? 1.0 : 0.0; if (v[pLfeLowpass] >= 30.0f) lfeLpHz.t = v[pLfeLowpass];
        const double gA = std::exp (-1.0 / (std::max (0.1, (double) v[pGlueAttack]) * 0.001 * fs));
        const double gR = std::exp (-1.0 / (std::max (20.0, (double) v[pGlueRelease]) * 0.001 * fs));
        glueAtt = gA; glueRel = gR;
    }

    // gain ramp across a sub-block (exact skip when it stays at 1)
    static void ramp (double* x, int n, double g0, double g1)
    {
        if (g0 == 1.0 && g1 == 1.0) return;
        const double d = (g1 - g0) / n;
        for (int i = 0; i < n; ++i) x[i] *= g0 + d * (i + 1);
    }

    // ------------------------------------------------------------------ TONE
    void resetTone()
    {
        for (auto& c : toneS) for (auto& s : c) s.reset();
        for (auto& c : rumbleS) for (auto& s : c) s.reset();
        for (auto& s : tiltS) s.reset();
        for (int g = 0; g < kNumGroups; ++g) for (int k = 0; k < 4; ++k) toneOn[g][k] = false;
        rumbleOn = tiltOn = false;
    }

    void stageTone (int len)
    {
        // global: rumble high-pass (crossfaded in), tilt
        if (rumbleHz.step (aSm, 0.01)) rumbleDirty = true;
        const double rm0 = rumbleMix.v; rumbleMix.step (aSmFast, 1.0e-4); const double rm1 = rumbleMix.v;
        if (rumbleDirty) { rumbleC[0] = dsp::highpass (fs, rumbleHz.v, 0.5411961); rumbleC[1] = dsp::highpass (fs, rumbleHz.v, 1.3065630); rumbleDirty = false; }
        const bool rOn = ! (rm0 == 0.0 && rm1 == 0.0);
        if (! rOn && rumbleOn) for (auto& c : rumbleS) for (auto& s : c) s.reset();
        rumbleOn = rOn;
        if (tilt.step (aSm, 1.0e-4)) tiltDirty = true;
        const bool tOn = tilt.v != 0.0;
        if (! tOn && tiltOn) for (auto& s : tiltS) s.reset();
        tiltOn = tOn;
        if (tOn && tiltDirty) { tiltC = dsp::highShelf (fs, 1000.0, tilt.v, 0.4); tiltG = dsp::db2lin (-0.5 * tilt.v); tiltDirty = false; }

        for (int g = 0; g < kNumGroups; ++g)
        {
            if (! lay.groupPresent[g]) continue;
            detail::Sm* s = gs[g];
            const double trim0 = s[gfTrim].v;
            bool dl = false, d1 = false, d2 = false, dh = false;
            dl |= s[gfLowDb].step (aSm, 1.0e-4); dl |= s[gfLowHz].step (aSm, 0.01);
            d1 |= s[gfB1Db].step (aSm, 1.0e-4); d1 |= s[gfB1Hz].step (aSm, 0.01); d1 |= s[gfB1Q].step (aSm, 1.0e-4);
            d2 |= s[gfB2Db].step (aSm, 1.0e-4); d2 |= s[gfB2Hz].step (aSm, 0.01); d2 |= s[gfB2Q].step (aSm, 1.0e-4);
            dh |= s[gfHighDb].step (aSm, 1.0e-4); dh |= s[gfHighHz].step (aSm, 0.01);
            s[gfTrim].step (aSm, 1.0e-7);
            s[gfSens].step (aSm, 1.0e-4); s[gfDepth].step (aSm, 1.0e-5);
            if (toneDirty[g]) { dl = d1 = d2 = dh = true; toneDirty[g] = false; }
            const bool on[4] = { s[gfLowDb].v != 0.0, s[gfB1Db].v != 0.0, s[gfB2Db].v != 0.0, s[gfHighDb].v != 0.0 };
            if (on[0] && dl) toneC[g][0] = dsp::lowShelf (fs, s[gfLowHz].v, s[gfLowDb].v);
            if (on[1] && d1) toneC[g][1] = dsp::peaking (fs, s[gfB1Hz].v, s[gfB1Q].v, s[gfB1Db].v);
            if (on[2] && d2) toneC[g][2] = dsp::peaking (fs, s[gfB2Hz].v, s[gfB2Q].v, s[gfB2Db].v);
            if (on[3] && dh) toneC[g][3] = dsp::highShelf (fs, s[gfHighHz].v, s[gfHighDb].v);
            for (int k = 0; k < 4; ++k)
            {
                if (! on[k] && toneOn[g][k]) for (int c = 0; c < nCh; ++c) if (lay.group[c] == g) toneS[c][k].reset();
                toneOn[g][k] = on[k];
            }
            const double trim1 = s[gfTrim].v;
            const double p0 = pol[g].v; pol[g].step (aSmFast, 1.0e-6); const double p1 = pol[g].v;

            for (int c = 0; c < nCh; ++c)
            {
                if (lay.group[c] != g) continue;
                double* x = w[c];
                if (! lay.isLfe[c])
                {
                    if (rOn)
                    {
                        const double d = (rm1 - rm0) / len;
                        for (int i = 0; i < len; ++i) { const double h = rumbleS[c][1].tick (rumbleC[1], rumbleS[c][0].tick (rumbleC[0], x[i])); x[i] += (rm0 + d * (i + 1)) * (h - x[i]); }
                        rumbleS[c][0].flush(); rumbleS[c][1].flush();
                    }
                    if (tOn) { tiltS[c].run (tiltC, x, len); for (int i = 0; i < len; ++i) x[i] *= tiltG; }
                }
                for (int k = 0; k < 4; ++k) if (on[k]) toneS[c][k].run (toneC[g][k], x, len);
                ramp (x, len, trim0 * p0, trim1 * p1);
            }
        }
    }

    // ------------------------------------------------------------------ MACROS
    void resetMacros()
    {
        for (auto& c : kS) for (auto& s : c) s.reset();
        for (auto& c : kS2) for (auto& s : c) s.reset();
        for (auto& c : macS) for (auto& s : c) s.reset();
        for (auto& o : bloomHp) o.reset();
        for (auto& o : satDc) o.reset();
        for (auto& d : deco) d.reset();
        envF = envS = 0.0; envAvgDb = -60.0; punchPrev = punchNext = 1.0;
        pinS = poutS = 0.0; compPrimed = false;
    }

    // K-weighted power of the main channels of the work buffer (st: per-channel state, 2 biquads)
    double kPower (dsp::BQS (*st)[2], int len)
    {
        double e = 0.0;
        for (int k = 0; k < lay.nMain; ++k)
        {
            const int c = lay.mains[k];
            double a = 0.0;
            for (int i = 0; i < len; ++i) { const double y = st[c][1].tick (kHp, st[c][0].tick (kShelf, w[c][i])); a += y * y; }
            st[c][0].flush(); st[c][1].flush();
            e += kw[c] * a;
        }
        return e / len;
    }

    void stageMacros (int len)
    {
        double m0[4], m1[4];
        bool any = false;
        for (int m = 0; m < 4; ++m) { m0[m] = macro[m].v; macro[m].step (aSm, 1.0e-5); m1[m] = macro[m].v; any |= (m0[m] != 0.0 || m1[m] != 0.0 || macro[m].t != 0.0); }
        if (! any && macroComp.idleAt (1.0))
        {
            if (macroOn) { resetMacros(); macroOn = false; }
            return;
        }
        if (! macroOn) { macroOn = true; compPrimed = false; }
        const double wt = m1[0], ai = m1[1], de = m1[2], pu = m1[3];

        const double pin = kPower (kS, len);

        // WEIGHT: low shelf 110 Hz (+4.5 dB), sub shelf 45 Hz (+2 dB), low-band saturation; LFE +3 dB
        if (wt > 0.0 || m0[0] > 0.0)
        {
            if (wt != wtCoefFor) { wShelf = dsp::lowShelf (fs, 110.0, 4.5 * wt, 0.7); wSub = dsp::lowShelf (fs, 45.0, 2.0 * wt, 0.7); wtCoefFor = wt; }
            const double d = (m1[0] - m0[0]) / len;
            for (int k = 0; k < lay.nMain; ++k)
            {
                const int c = lay.mains[k];
                double* x = w[c];
                macS[c][0].run (wShelf, x, len);
                macS[c][1].run (wSub, x, len);
                for (int i = 0; i < len; ++i)
                {
                    const double b = macS[c][2].tick (satLp, x[i]);
                    const double h = satDc[c].hp (dsp::fastTanh (2.5 * b) * 0.4 - b + 0.25 * b * b);
                    x[i] += (m0[0] + d * (i + 1)) * h;
                }
                macS[c][2].flush(); satDc[c].flush();
            }
            if (lay.lfe >= 0) ramp (w[lay.lfe], len, dsp::db2lin (3.0 * m0[0]), dsp::db2lin (3.0 * m1[0]));
        }
        // AIR: high shelf 9 kHz (+5 dB), exciter above 3.5 kHz
        if (ai > 0.0 || m0[1] > 0.0)
        {
            if (ai != aiCoefFor) { aShelf = dsp::highShelf (fs, 9000.0, 5.0 * ai, 0.7); aiCoefFor = ai; }
            const double d = (m1[1] - m0[1]) / len;
            for (int k = 0; k < lay.nMain; ++k)
            {
                const int c = lay.mains[k];
                double* x = w[c];
                macS[c][3].run (aShelf, x, len);
                for (int i = 0; i < len; ++i)
                {
                    const double hb = macS[c][4].tick (excHp1, x[i]);
                    const double h = macS[c][5].tick (excHp2, dsp::fastTanh (8.0 * hb) * 0.125 - hb + 0.5 * hb * hb);
                    x[i] += (m0[1] + d * (i + 1)) * 2.0 * h;
                }
                macS[c][4].flush(); macS[c][5].flush();
            }
        }
        // DEPTH: wider pairs, surrounds up, decorrelated bloom (phase only, no echoes)
        if (de > 0.0 || m0[2] > 0.0)
        {
            const double d = (m1[2] - m0[2]) / len;
            for (int pr = 0; pr < 3; ++pr)
            {
                const int a = lay.pair[pr][0], b = lay.pair[pr][1];
                if (a < 0) continue;
                const double wAmt = pr == 0 ? 0.4 : 0.25;
                for (int i = 0; i < len; ++i)
                {
                    const double dd = m0[2] + d * (i + 1);
                    const double M = 0.5 * (w[a][i] + w[b][i]);
                    double S = 0.5 * (w[a][i] - w[b][i]) * (1.0 + wAmt * dd);
                    if (pr == 0) S += dd * 0.30 * deco[0].tick (bloomHp[0].hp (M));
                    w[a][i] = M + S; w[b][i] = M - S;
                }
            }
            deco[0].flush(); bloomHp[0].flush();
            if (lay.pair[1][0] >= 0)
            {
                const double g0 = dsp::db2lin (2.5 * m0[2]), g1 = dsp::db2lin (2.5 * m1[2]);
                for (int i = 0; i < len; ++i)
                {
                    const double dd = m0[2] + d * (i + 1);
                    const double gg = g0 + (g1 - g0) * (i + 1) / len;
                    const double l = w[chL][i], r = w[chR][i];
                    w[chLs][i] = gg * w[chLs][i] + dd * 0.25 * deco[1].tick (bloomHp[1].hp (l));
                    w[chRs][i] = gg * w[chRs][i] + dd * 0.25 * deco[2].tick (bloomHp[2].hp (r));
                    if (lay.pair[2][0] >= 0)
                    {
                        w[chLsr][i] = gg * w[chLsr][i] + dd * 0.20 * deco[3].tick (bloomHp[3].hp (l));
                        w[chRsr][i] = gg * w[chRsr][i] + dd * 0.20 * deco[4].tick (bloomHp[4].hp (r));
                    }
                }
                for (int k = 1; k < 5; ++k) { deco[k].flush(); bloomHp[k].flush(); }
            }
        }
        // PUNCH: linked transient shaper + parallel compression (one gain for every main channel)
        if (pu > 0.0 || m0[3] > 0.0)
        {
            const double d = (m1[3] - m0[3]) / len;
            for (int i = 0; i < len; ++i)
            {
                double pk = 0.0;
                for (int k = 0; k < lay.nMain; ++k) pk = std::max (pk, std::fabs (w[lay.mains[k]][i]));
                envF = pk > envF ? pk + (envF - pk) * punchFa : pk + (envF - pk) * punchFr;
                envS = pk > envS ? pk + (envS - pk) * punchSa : pk + (envS - pk) * punchSr;
                if ((i & 3) == 0) // gain computer at a quarter rate, interpolated
                {
                    const double sDb = 20.0 * std::log10 (envS + 1.0e-9);
                    envAvgDb = sDb + (envAvgDb - sDb) * punchAvg4;
                    const double pp = m0[3] + d * (i + 4);
                    const double trans = std::min (12.0, std::max (0.0, 20.0 * std::log10 ((envF + 1.0e-9) / (envS + 1.0e-9))));
                    const double over = sDb - (envAvgDb - 6.0);
                    const double gc = over > 0.0 ? std::pow (10.0, -0.75 * over / 20.0) : 1.0; // 4:1 above the running level - 6 dB
                    const double k2 = 0.5 * pp;
                    punchPrev = punchNext;
                    punchNext = std::pow (10.0, 0.6 * pp * trans / 20.0) * (1.0 + k2 * 2.0 * gc) / (1.0 + k2 * 2.0);
                    punchMax = std::max (punchMax, punchNext);
                }
                const double g = punchPrev + (punchNext - punchPrev) * ((i & 3) + 1) * 0.25;
                for (int k = 0; k < lay.nMain; ++k) w[lay.mains[k]][i] *= g;
            }
        }
        envF = dsp::flushTiny (envF); envS = dsp::flushTiny (envS);

        // same-loudness compensation (K-weighted power in vs out, about 1 s)
        const double pout = kPower (kS2, len);
        if (pin > 1.0e-9 && std::isfinite (pin) && std::isfinite (pout))
        {
            if (! compPrimed) { pinS = pin; poutS = pout; compPrimed = true; }
            else { pinS += (pin - pinS) * aComp(); poutS += (pout - poutS) * aComp(); }
        }
        const bool idle = ! (m1[0] > 0 || m1[1] > 0 || m1[2] > 0 || m1[3] > 0 || macro[0].t > 0 || macro[1].t > 0 || macro[2].t > 0 || macro[3].t > 0);
        if (idle) macroComp.t = 1.0;
        else if (compPrimed && poutS > 1.0e-12) macroComp.t = std::min (4.0, std::max (0.25, std::sqrt (pinS / poutS)));
        const double c0 = macroComp.v; macroComp.step (aSm, 1.0e-6); const double c1 = macroComp.v;
        for (int k = 0; k < lay.nMain; ++k) ramp (w[lay.mains[k]], len, c0, c1);
        compDbNow = 20.0 * std::log10 (c1);
    }
    double aComp() const { return 1.0 - std::exp (-(double) kSub / (1.0 * fs)); }

    // ------------------------------------------------------------------ GLUE
    void resetGlue()
    {
        for (auto& r : glueRms) r = 0.0;
        for (auto& g : grOwn) g = 0.0;
        grShared = 0.0; glueOn = false;
        for (int g = 0; g < kNumGroups; ++g) gmPrev[g] = gmNext[g] = 1.0;
    }

    static double gainComputer (double lvl, double thr, double ratio)
    {
        const double K = 6.0, over = lvl - thr, sl = 1.0 / ratio - 1.0;
        if (2.0 * over < -K) return 0.0;
        if (2.0 * over > K) return sl * over;
        const double t = over + 0.5 * K;
        return sl * t * t / (2.0 * K);
    }

    void stageGlue (int len)
    {
        const double r0 = glueRatio.v, mk0 = glueMakeup.v, mx0 = glueMix.v;
        glueThr.step (aSm, 1.0e-4); glueRatio.step (aSm, 1.0e-5); glueMakeup.step (aSm, 1.0e-5);
        glueLink.step (aSm, 1.0e-5); glueMix.step (aSm, 1.0e-5);
        bool reducing = grShared < -1.0e-4;
        for (int g = 0; g < kNumGroups; ++g) reducing |= grOwn[g] < -1.0e-4;
        const bool on = glueRatio.v > 1.00001 || glueRatio.t > 1.00001 || r0 > 1.00001 || reducing
                        || mk0 != 0.0 || glueMakeup.v != 0.0;
        if (! on) { if (glueOn) resetGlue(); return; }
        glueOn = true;
        const double thr = glueThr.v, ratio = glueRatio.v, link = glueLink.v;
        const double mk1 = glueMakeup.v, mx1 = glueMix.v;
        double sens[kNumGroups], depth[kNumGroups];
        for (int g = 0; g < kNumGroups; ++g) { sens[g] = gs[g][gfSens].v; depth[g] = gs[g][gfDepth].v; }
        const double att4 = glueAtt * glueAtt * glueAtt * glueAtt, rel4 = glueRel * glueRel * glueRel * glueRel;
        for (int i = 0; i < len; ++i)
        {
            for (int g = 0; g < kNumGroups; ++g)
            {
                if (! lay.groupPresent[g]) continue;
                double m = 0.0;
                for (int c = 0; c < nCh; ++c) if (lay.group[c] == g) m = std::max (m, w[c][i] * w[c][i]);
                glueRms[g] = m + (glueRms[g] - m) * glueRmsA;
            }
            if ((i & 3) == 0) // gain computer at a quarter rate, interpolated
            {
                const double fr = (i + 4.0) / len;
                const double mk = mk0 + (mk1 - mk0) * fr, mx = mx0 + (mx1 - mx0) * fr;
                double shared = -200.0, lvl[kNumGroups] = {};
                for (int g = 0; g < kNumGroups; ++g)
                {
                    if (! lay.groupPresent[g]) continue;
                    lvl[g] = 10.0 * std::log10 (glueRms[g] + 1.0e-20) + 3.0 + sens[g]; // +3: RMS of a sine reads as its peak
                    if (depth[g] > 0.0) shared = std::max (shared, lvl[g]);
                }
                const double tS = gainComputer (shared, thr, ratio);
                grShared = tS < grShared ? tS + (grShared - tS) * att4 : tS + (grShared - tS) * rel4;
                for (int g = 0; g < kNumGroups; ++g)
                {
                    if (! lay.groupPresent[g]) continue;
                    const double t = gainComputer (lvl[g], thr, ratio);
                    grOwn[g] = t < grOwn[g] ? t + (grOwn[g] - t) * att4 : t + (grOwn[g] - t) * rel4;
                    const double gr = depth[g] * (link * grShared + (1.0 - link) * grOwn[g]);
                    glueMin[g] = std::min (glueMin[g], gr);
                    gmPrev[g] = gmNext[g];
                    gmNext[g] = 1.0 + mx * (std::pow (10.0, (gr + mk) / 20.0) - 1.0);
                }
            }
            const double fq = ((i & 3) + 1) * 0.25;
            for (int c = 0; c < nCh; ++c) { const int g = lay.group[c]; w[c][i] *= gmPrev[g] + (gmNext[g] - gmPrev[g]) * fq; }
        }
        grShared = dsp::flushTiny (grShared);
        for (auto& g : grOwn) g = dsp::flushTiny (g);
        for (auto& r : glueRms) r = dsp::flushTiny (r);
    }

    // ------------------------------------------------------------------ SPACE
    void resetSpace() { for (auto& p : monoLp) for (auto& o : p) o.reset(); }

    void stageSpace (int len)
    {
        const double fw0 = frontW.v, sw0 = surW.v, sb0 = surBal.v, mm0 = monoMix.v;
        frontW.step (aSm, 1.0e-5); surW.step (aSm, 1.0e-5); surBal.step (aSm, 1.0e-4); monoMix.step (aSmFast, 1.0e-4);
        if (monoHz.step (aSm, 0.01)) monoDirty = true;
        if (monoDirty) { for (auto& p : monoLp) for (auto& o : p) o.set (fs, monoHz.v); monoDirty = false; }
        const double fw1 = frontW.v, sw1 = surW.v, sb1 = surBal.v, mm1 = monoMix.v;
        const bool monoOn = ! (mm0 == 0.0 && mm1 == 0.0);
        if (! monoOn && monoWasOn) resetSpace();
        monoWasOn = monoOn;

        for (int pr = 0; pr < 3; ++pr)
        {
            const int a = lay.pair[pr][0], b = lay.pair[pr][1];
            if (a < 0) continue;
            const double w0 = pr == 0 ? fw0 : sw0, w1 = pr == 0 ? fw1 : sw1;
            const bool widthOn = ! (w0 == 1.0 && w1 == 1.0);
            if (! widthOn && ! monoOn) continue;
            for (int i = 0; i < len; ++i)
            {
                const double fr = (i + 1.0) / len;
                const double M = 0.5 * (w[a][i] + w[b][i]);
                double S = 0.5 * (w[a][i] - w[b][i]) * (w0 + (w1 - w0) * fr);
                if (monoOn) { const double lo = monoLp[pr][1].lp (monoLp[pr][0].lp (S)); S -= (mm0 + (mm1 - mm0) * fr) * lo; }
                w[a][i] = M + S; w[b][i] = M - S;
            }
            monoLp[pr][0].flush(); monoLp[pr][1].flush();
        }
        if (lay.pair[1][0] >= 0 && ! (sb0 == 0.0 && sb1 == 0.0))
        {
            const double s0 = dsp::db2lin (0.5 * sb0), s1 = dsp::db2lin (0.5 * sb1);
            const double f0 = dsp::db2lin (-0.5 * sb0), f1 = dsp::db2lin (-0.5 * sb1);
            for (int c = 0; c < nCh; ++c)
            {
                const int g = lay.group[c];
                if (g == gSides || g == gRears) ramp (w[c], len, s0, s1);
                else if (g == gFront) ramp (w[c], len, f0, f1);
            }
        }
    }

    // ------------------------------------------------------------------ DIALOGUE LIFT
    void resetDialogue()
    {
        for (auto& c : dlgS) for (auto& s : c) s.reset();
        for (auto& s : duckS) s.reset();
        ecS = eoS = 0.0; duckDb = 0.0; duckCoefFor = 0.0; dlgOn = false;
    }

    void stageDialogue (int len)
    {
        if (lay.centre < 0) return;
        dlgLift.step (aSm, 1.0e-5);
        if (dlgLift.idleAt (0.0) && duckDb == 0.0) { if (dlgOn) resetDialogue(); return; }
        dlgOn = true;
        // detection on the stage input: centre speech band vs the other mains
        double pc = 0.0, po = 0.0;
        for (int k = 0; k < lay.nMain; ++k)
        {
            const int c = lay.mains[k];
            double e = 0.0;
            for (int i = 0; i < len; ++i) { const double y = dlgS[c][1].tick (dlgLp, dlgS[c][0].tick (dlgHp, w[c][i])); e += y * y; }
            dlgS[c][0].flush(); dlgS[c][1].flush();
            if (c == lay.centre) pc += e / len; else po += e / len;
        }
        const double aDet = 1.0 - std::exp (-(double) len / (0.15 * fs));
        ecS += (pc - ecS) * aDet; eoS += (po - eoS) * aDet;
        double target = 0.0;
        if (ecS > 1.0e-7)
        {
            const double ratioDb = 10.0 * std::log10 ((eoS + 1.0e-20) / ecS);
            target = dlgLift.v * pv[pDlgDepth] * std::min (1.0, std::max (0.0, (ratioDb + 9.0) / 9.0));
        }
        const double tau = target > duckDb ? 0.06 : 0.4;
        duckDb = target + (duckDb - target) * std::exp (-(double) len / (tau * fs));
        if (std::fabs (duckDb - target) < 1.0e-3) duckDb = target;
        if (duckDb < 1.0e-3 && target == 0.0) duckDb = 0.0;
        duckMax = std::max (duckMax, duckDb);
        if (duckDb == 0.0) { for (auto& s : duckS) s.reset(); duckCoefFor = 0.0; return; }
        if (std::fabs (duckDb - duckCoefFor) > 0.01) { duckC = dsp::peaking (fs, 2000.0, 0.7, -duckDb); duckCoefFor = duckDb; }
        for (int k = 0; k < lay.nMain; ++k)
        {
            const int c = lay.mains[k];
            if (c == lay.centre) continue;
            duckS[c].run (duckC, w[c], len);
        }
    }

    // ------------------------------------------------------------------ LFE
    void resetLfe()
    {
        for (auto& c : redirS) for (auto& s : c) s.reset();
        for (auto& s : lfeLpS) s.reset();
        redirOn = lfeLpOn = false;
    }

    void stageLfe (int len)
    {
        if (lay.lfe < 0) return;
        const double rm0 = redirMix.v; redirMix.step (aSmFast, 1.0e-4); const double rm1 = redirMix.v;
        if (redirHz.step (aSm, 0.01)) redirDirty = true;
        const double lm0 = lfeLpMix.v; lfeLpMix.step (aSmFast, 1.0e-4); const double lm1 = lfeLpMix.v;
        if (lfeLpHz.step (aSm, 0.01)) lfeLpDirty = true;
        const bool rOn = ! (rm0 == 0.0 && rm1 == 0.0), lOn = ! (lm0 == 0.0 && lm1 == 0.0);
        if (! rOn && redirOn) for (auto& c : redirS) for (auto& s : c) s.reset();
        if (! lOn && lfeLpOn) for (auto& s : lfeLpS) s.reset();
        redirOn = rOn; lfeLpOn = lOn;
        if (rOn)
        {
            if (redirDirty) { redirLp = dsp::lowpass (fs, redirHz.v, 0.7071); redirHp = dsp::highpass (fs, redirHz.v, 0.7071); redirDirty = false; }
            double add[kSub] = {};
            for (int k = 0; k < lay.nMain; ++k)
            {
                const int c = lay.mains[k];
                double* x = w[c];
                for (int i = 0; i < len; ++i)
                {
                    const double lo = redirS[c][1].tick (redirLp, redirS[c][0].tick (redirLp, x[i]));
                    const double hi = redirS[c][3].tick (redirHp, redirS[c][2].tick (redirHp, x[i]));
                    const double m = rm0 + (rm1 - rm0) * (i + 1.0) / len;
                    x[i] += m * (hi - x[i]);
                    add[i] += m * lo;
                }
                for (int q = 0; q < 4; ++q) redirS[c][q].flush();
            }
            for (int i = 0; i < len; ++i) w[lay.lfe][i] += 0.31622776601683794 * add[i]; // -10 dB
        }
        if (lOn)
        {
            if (lfeLpDirty) { lfeLpC = dsp::lowpass (fs, lfeLpHz.v, 0.7071); lfeLpDirty = false; }
            double* x = w[lay.lfe];
            for (int i = 0; i < len; ++i)
            {
                const double lo = lfeLpS[1].tick (lfeLpC, lfeLpS[0].tick (lfeLpC, x[i]));
                x[i] += (lm0 + (lm1 - lm0) * (i + 1.0) / len) * (lo - x[i]);
            }
            lfeLpS[0].flush(); lfeLpS[1].flush();
        }
    }

    // ------------------------------------------------------------------ SPEC MASTER (rider)
    void stageRider (int len)
    {
        const bool specOn = pv[pSpecOn] > 0.5f;
        if (! specOn)
        {
            if (rideDb != 0.0 || corrDb != 0.0)
            {
                const double k = std::exp (-(double) len / (0.3 * fs));
                rideDb *= k; corrDb *= k;
                if (std::fabs (rideDb) < 1.0e-4) rideDb = 0.0;
                if (std::fabs (corrDb) < 1.0e-4) corrDb = 0.0;
            }
            if (riderInit) { riderAn.resetAll(); riderInit = false; }
            specState = kSpecOff; sinceSpecOn = 0.0; outPowAvg = 0.0;
            return;
        }
        float buf[kMaxCh][kSub];
        const float* ptr[kMaxCh];
        for (int c = 0; c < nCh; ++c) { for (int i = 0; i < len; ++i) buf[c][i] = (float) w[c][i]; ptr[c] = buf[c]; }
        const int subs = riderAn.process (ptr, 0, len);
        sinceSpecOn += (double) len / fs;
        for (int s = 0; s < subs; ++s) updateRider();
    }

    void updateRider()
    {
        const double tgt = pv[pTarget];
        const int speed = std::min (2, std::max (0, (int) std::lround (pv[pRiderSpeed])));
        static constexpr double kAvg[3] = { 3.0, 1.6, 0.6 }, kAtt[3] = { 1.5, 0.8, 0.3 }, kRel[3] = { 4.0, 2.2, 0.8 };
        if (pv[pHold] > 0.5f) { specState = kSpecHolding; return; }
        const double mp = riderAn.momentaryPower();
        if (lm::lufsFromPower (mp) < std::max (-70.0, tgt - 30.0)) { specState = kSpecListening; return; }
        specState = kSpecRiding;
        double tau = kAvg[speed];
        const double maxLra = pv[pMaxLra], outLra = postTap.lraLU();
        if (maxLra > 0.0 && outLra > maxLra) tau *= std::min (1.0, std::max (0.25, maxLra / outLra));
        if (! riderInit) { riderPow = mp; riderInit = true; }
        else riderPow += (mp - riderPow) * (1.0 - std::exp (-0.01 / tau));
        // slow correction for what the limiter and the averaging take away (output short-term vs target)
        const double outM = postTap.momentaryLufs();
        if (bypassMix == 0.0 && sinceSpecOn > 2.0 && outM > tgt - 20.0)
        {
            const double mp2 = std::pow (10.0, (outM + 0.691) / 10.0);
            outPowAvg = outPowAvg <= 0.0 ? mp2 : outPowAvg + (mp2 - outPowAvg) * (1.0 - std::exp (-0.01 / 4.0));
            if (sinceSpecOn > 4.0)
                corrDb = std::min (4.0, std::max (-3.0, corrDb + (tgt - lm::lufsFromPower (outPowAvg)) * (0.01 / 12.0)));
        }
        const double range = pv[pRiderRange];
        const double need = tgt - lm::lufsFromPower (riderPow);
        const double raw = need + corrDb;
        const double want = std::min (range, std::max (-range, raw));
        riderAtLimit = std::fabs (need) > range + 0.5; // the material itself is out of the rider's range
        const double k = std::exp (-0.01 / (want < rideDb ? kAtt[speed] : kRel[speed]));
        rideDb = want + (rideDb - want) * k;
    }

    void updateSpecReport (int n, double blockMin)
    {
        const double st = postTap.shortTermLufs();
        const double dt = (double) n / fs;
        if (st > -70.0) outLoudAvg = outLoudAvg < -100.0 ? st : st + (outLoudAvg - st) * std::exp (-dt / 10.0);
        const double grDb = 20.0 * std::log10 (std::max (1.0e-6, blockMin));
        avgGrDb = grDb + (avgGrDb - grDb) * std::exp (-dt / 3.0);
    }

    // ------------------------------------------------------------------ publish
    void resetDyn()
    {
        for (auto& g : glueMin) g = 0.0;
        duckMax = 0.0; punchMax = 1.0; minGr = 1.0; minLfeGr = 1.0; compDbNow = 0.0;
    }

    void publish()
    {
        Analysis& a = tb.back();
        a.serial = ++serial;
        a.numChannels = nCh; a.sampleRate = fs; a.latencySamples = getLatencySamples();
        preTap.fill (a.pre);
        postTap.fill (a.post);
        SpecReport& s = a.spec;
        const int si = std::min (kNumSpecs - 1, std::max (0, (int) std::lround (pv[pSpec])));
        s.state = specState;
        s.target = pv[pTarget]; s.ceiling = pv[pCeiling]; s.maxLra = pv[pMaxLra]; s.tolerance = kSpecs[si].tolerance;
        s.riderGainDb = (float) rideDb; s.correctionDb = (float) corrDb;
        s.limiterGrDb = dsp::lin2db (minGr); s.avgLimiterGrDb = (float) avgGrDb; s.lfeLimiterGrDb = dsp::lin2db (minLfeGr);
        s.outLoudness = (float) std::max (-120.0, outLoudAvg);
        s.outIntegrated = a.post.integrated; s.outLra = a.post.lra; s.outMaxTpDb = a.post.maxTruePeakDb;
        s.riderAtLimit = riderAtLimit && specState == kSpecRiding;
        // headroom: the limiter works hard (average GR past 3 dB) or, settled and not pinned by the
        // rider range, the output still sits under the target: both mean the ceiling is too low for it
        s.headroomNeededDb = 0.0f;
        if (pv[pSpecOn] > 0.5f && specState == kSpecRiding && sinceSpecOn > 10.0)
        {
            const double crush = std::max (0.0, -avgGrDb - 3.0);
            const double shortfall = riderAtLimit ? 0.0 : std::max (0.0, (double) (s.target - s.outLoudness) - s.tolerance);
            s.headroomNeededDb = (float) (std::round ((crush + shortfall) * 10.0) / 10.0);
        }
        s.onTarget = pv[pSpecOn] > 0.5f && std::fabs (s.outLoudness - s.target) <= s.tolerance && s.outMaxTpDb <= s.ceiling + 0.05f;
        Dynamics& d = a.dyn;
        for (int g = 0; g < kNumGroups; ++g) d.glueGrDb[g] = (float) glueMin[g];
        d.duckDb = (float) -duckMax; d.macroCompDb = (float) compDbNow; d.punchDb = dsp::lin2db (punchMax);
        d.bypassMix = (float) bypassMix;
        tb.publish();
        resetDyn();
    }

    // ------------------------------------------------------------------ state
    double fs = 48000.0;
    Layout lay;
    int nCh = 2;
    float pv[kNumParams];
    double w[kMaxCh][kSub] = {};
    float fin[kMaxCh][kSub] = {}, fout[kMaxCh][kSub] = {};
    int fifoPos = 0;

    TapAnalyzer preTap, postTap;
    int ctxApplied = 0; uint32_t refApplied = 0;
    std::atomic<uint32_t> refVersion { 0 };
    std::atomic<float> refCurve[kNumBands];
    lm::Analyzer riderAn;
    detail::Limiter lim;
    std::vector<float> dry; int dryPos = 0;
    double aSm = 0.9, aSmFast = 0.8, preCoef = 0.999, bypassStep = 0.001, bypassMix = 0.0;
    int publishEvery = 2400, publishCount = 0;
    uint32_t serial = 0;
    TripleBuffer<Analysis> tb;
    std::atomic<bool> cmdReset { false };

    // tone
    detail::Sm rumbleMix, rumbleHz, tilt, gs[kNumGroups][kGF], pol[kNumGroups];
    dsp::BQ rumbleC[2], tiltC, toneC[kNumGroups][4];
    dsp::BQS rumbleS[kMaxCh][2], tiltS[kMaxCh], toneS[kMaxCh][4];
    double tiltG = 1.0;
    bool toneOn[kNumGroups][4] = {}, toneDirty[kNumGroups] = {}, rumbleOn = false, tiltOn = false, rumbleDirty = true, tiltDirty = true;

    // macros
    detail::Sm macro[4], macroComp;
    bool macroOn = false, compPrimed = false;
    float kw[kMaxCh] = {};
    dsp::BQ kShelf, kHp, wShelf, wSub, aShelf, satLp, excHp1, excHp2;
    double wtCoefFor = -1.0, aiCoefFor = -1.0;
    dsp::BQS kS[kMaxCh][2], kS2[kMaxCh][2], macS[kMaxCh][6];
    detail::OnePole bloomHp[5], satDc[kMaxCh];
    detail::Decorrelator deco[6];
    double envF = 0, envS = 0, envAvgDb = -60, punchFa = 0, punchFr = 0, punchSa = 0, punchSr = 0, punchAvg4 = 0, punchPrev = 1, punchNext = 1;
    double pinS = 0, poutS = 0, compDbNow = 0;

    // glue
    detail::Sm glueThr, glueRatio, glueMakeup, glueLink, glueMix;
    double gmPrev[kNumGroups] = { 1, 1, 1, 1, 1 }, gmNext[kNumGroups] = { 1, 1, 1, 1, 1 };
    double glueRms[kNumGroups] = {}, grOwn[kNumGroups] = {}, grShared = 0.0, glueAtt = 0.99, glueRel = 0.999, glueRmsA = 0.99;
    bool glueOn = false;

    // space
    detail::Sm frontW, surW, surBal, monoMix, monoHz;
    detail::OnePole monoLp[3][2];
    bool monoDirty = true, monoWasOn = false;

    // dialogue
    detail::Sm dlgLift;
    dsp::BQ dlgHp, dlgLp, duckC;
    dsp::BQS dlgS[kMaxCh][2], duckS[kMaxCh];
    double ecS = 0, eoS = 0, duckDb = 0, duckCoefFor = 0;
    bool dlgOn = false;

    // LFE
    detail::Sm redirMix, redirHz, lfeLpMix, lfeLpHz;
    dsp::BQ redirLp, redirHp, lfeLpC;
    dsp::BQS redirS[kMaxCh][4], lfeLpS[2];
    bool redirOn = false, lfeLpOn = false, redirDirty = true, lfeLpDirty = true;

    // spec master
    double outPowAvg = 0, rideDb = 0, corrDb = 0, riderPow = 0, gPre = 1.0, outLoudAvg = -120, avgGrDb = 0, sinceSpecOn = 0;
    bool riderInit = false, riderAtLimit = false;
    int specState = kSpecOff;

    // meters between publishes
    double glueMin[kNumGroups] = {}, duckMax = 0, punchMax = 1, minGr = 1, minLfeGr = 1;
};
} // namespace apo
