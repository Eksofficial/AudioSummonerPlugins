// Downmix Check engine: plain C++17, header-only, no JUCE, no allocation in process().
//
// 8 in / 8 out, channel order L R C LFE Ls Rs Lsr Rsr (0..7).
// Signal flow per sample:
//   input -> [bass management: LR4 split of the 7 mains, lows -> LFE] -> [LFE LR4 low-pass 120 Hz]
//         -> lookahead delay (all 8 channels, getLatencySamples()) with the LFE ceiling limiter
//         -> LFE polarity / mute  ("post-guard" signals)
//         -> fold-down for the listen mode (7.1 / 5.1 / Stereo / Mono), crossfaded on switch
//         -> optional peak-safe normalise -> output trim -> out
// Analysis runs on the post-guard signals for all four listen modes at once (the UI can show
// every mode while the listen switch picks what is heard), against the raw input.
//
// Threading: prepare/reset/setParams/process on the audio thread (or with the audio thread
// stopped). analysis() is lock-free (seqlock) and may be called from any thread.
#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace dmx
{
enum Channel : int { chL = 0, chR, chC, chLFE, chLs, chRs, chLsr, chRsr, kNumCh };
enum ListenMode : int { listen71 = 0, listen51, listenStereo, listenMono, listenQuad, kNumModes };   // Quad (L R Ls Rs) added last so saved sessions keep their meaning
enum CoefSet : int { coefItu = 0, coefLoudSurrounds, coefDolbyStyle, coefCustom, coefLtRt, kNumCoefSets };   // LtRt: Dolby Surround matrix (surrounds 90 degrees shifted, out of phase between Lt and Rt)
enum BassMode : int { bassOff = 0, bassSpeakers };
enum Flag : uint32_t { flagPhaseCollapse = 1u, flagMonoLoss = 2u, flagClipRisk = 4u, flagLfeLost = 8u };

// Bass-managed lows are sent to the LFE channel at -10 dB, so that the usual +10 dB LFE
// playback gain puts them back at their original level.
static constexpr float kBassToLfeGain = 0.31622777f;
static constexpr float kMinus3dB = 0.70710678f;       // exact 1/sqrt(2), used for "-3 dB"
static constexpr float kLfeLowpassHz = 120.0f;
static constexpr double kLookaheadSec = 0.001;
static constexpr double kAnalysisTauSec = 0.3;
static constexpr double kSmoothTauSec = 0.015;        // gains, coefficients, blends
static constexpr double kModeFadeSec = 0.030;         // listen-mode crossfade
static constexpr double kLimReleaseSec = 0.050;
static constexpr double kClipHoldSec = 1.0;
static constexpr float kClipAt = 1.0002f;              // over full scale; a peak of exactly 0 dBFS (a full-scale mix with Normalise) is no clip, whatever the rounding
static constexpr float kLfeLostThresholdDb = -50.0f;  // LFE RMS above this counts as "has energy"
static constexpr float kCancelDb = -6.0f;             // pair cancellation for "disappears"
static constexpr float kMonoLossDb = -6.0f;
static constexpr float kPhaseCorr = -0.3f;
static constexpr float kFloorDb = -120.0f;

// Activity history (1.10.0): the RMS of every input channel in 100 ms bins, the last 60 s, for the ACTIVITY view
static constexpr int kActBins = 600;
static constexpr double kActBinSec = 0.1;
static constexpr float kActiveThresholdDb = -50.0f;   // a bin at or above this RMS counts as "playing"

struct Params
{
    int listenMode = listen71;   // ListenMode
    int coefSet = coefItu;       // CoefSet
    float customCentreDb = -3.0f, customSideDb = -3.0f, customRearDb = -3.0f;  // [-60, +6], -60 = off
    int foldLfe = 0;             // add LFE (post guard) into the stereo / mono fold
    float lfeFoldDb = 0.0f;      // [-30, +10]
    int normalise = 0;           // peak-safe gain comp of the fold-down
    int bassMode = bassOff;      // BassMode
    float xoverHz = 80.0f;       // [60, 120]
    float lfeCeilingDb = -3.0f;  // [-24, 0] dBFS
    int lfeLowpass = 0;          // LR4 low-pass at 120 Hz on the LFE
    int lfePolarity = 0;         // 1 = inverted
    int lfeMute = 0;
    float outputTrimDb = 0.0f;   // [-24, +12]
    int polMask = 0;             // bit c = input channel c is inverted before the folds (1.15.0; the LFE has its own switch, its bit is ignored)

    bool operator== (const Params& o) const
    {
        return listenMode == o.listenMode && coefSet == o.coefSet && customCentreDb == o.customCentreDb
            && customSideDb == o.customSideDb && customRearDb == o.customRearDb && foldLfe == o.foldLfe
            && lfeFoldDb == o.lfeFoldDb && normalise == o.normalise && bassMode == o.bassMode
            && xoverHz == o.xoverHz && lfeCeilingDb == o.lfeCeilingDb && lfeLowpass == o.lfeLowpass
            && lfePolarity == o.lfePolarity && lfeMute == o.lfeMute && outputTrimDb == o.outputTrimDb && polMask == o.polMask;
    }
    bool operator!= (const Params& o) const { return ! (*this == o); }
};

struct ModeAnalysis
{
    float levelLossDb = 0.0f;     // fold power (emitted channels, sans LFE ch) vs input power sum sans LFE
    float correlation = 0.0f;     // fold L/R correlation (-1..1; mono = 1; 0 when silent)
    float monoCollapseDb = 0.0f;  // RMS((L+R)/2) vs RMS(L,R) of the fold's L/R (mono uses Lo/Ro)
    float foldPeakDb = kFloorDb;  // un-normalised, untrimmed fold peak (300 ms release)
    float outPeakDb = kFloorDb;   // the same peak as it leaves the plugin, after Normalise and Trim (300 ms release)
    float clipPeakDb = kFloorDb;  // while flagClipRisk is up: the peak that clipped (> 0 dBFS), held as long as the flag
    bool normaliseHelps = true;   // false for 7.1, which has no fold for Normalise to lower
    uint32_t flags = 0;           // Flag bits (flagClipRisk is judged on the sound as it leaves, after Normalise and Trim)
    uint32_t disappearMask = 0;   // bit c = input channel c cancels > 6 dB against another channel
    int pairA = -1, pairB = -1;   // the two input channels that cancel most in this fold (-1: none)
    float pairKeepDb = 0.0f;      // what those two keep of their own power when summed (dB, <= -2.2; -40 floor)
    float centreRelDb = 0.0f;     // the centre's share of the fold's power against its share of the input (dB; < 0: quieter in this fold than in the mix)
    float lfeLostDb = 0.0f;       // Stereo / Mono / Quad with Fold LFE off: how much the low end (below the crossover) drops because the LFE is left out, >= 0 dB; 0 when it is folded in or the mode keeps the LFE channel
};

struct Analysis
{
    ModeAnalysis mode[kNumModes];
    int listenMode = 0;                 // mode currently heard (mode[listenMode] is "the" result)
    float inPeakDb[kNumCh] {};          // input meters (pre-guard), 300 ms release
    float inRmsDb[kNumCh] {};           // 300 ms RMS
    float lfeRmsDb = kFloorDb;          // LFE after the guard (pre polarity/mute)
    float lfeGainReductionDb = 0.0f;    // LFE ceiling limiter, >= 0, 300 ms release
    float mainsLowDb = kFloorDb;        // power of the seven main channels below the crossover, summed (300 ms), input side
    float lfeVsMainsDb = 0.0f;          // LFE input power against that low end of the mains, dB (+ = the LFE carries more); 0 when either is silent
    float lfeSharePct = 0.0f;           // LFE input power as a share of (LFE + the mains' low end), 0..100; 0 when both are silent
    float lrImbalanceDb = 0.0f;         // |L - R| level over 3 s (0 when either is silent)
    float surImbalanceDb = 0.0f;        // the larger of |Ls - Rs| and |Lsr - Rsr| over 3 s
    uint32_t updates = 0;               // increments on every publish
};

// 90-degree all-pass pair (Niemitalo's 4 + 4 second-order sections): chain B and chain A differ by 90 degrees from about 30 Hz to 15 kHz.
// The matrix fold passes L, R and C through B and the surround sum through A, so their relative phase is what the Dolby Surround matrix asks for.
// What the ACTIVITY view shows for one channel: how much of the last minute it played, and how loud it was while it did
struct ActivityStats { float activePct = 0.0f; float meanDb = kFloorDb; float peakDb = kFloorDb; };
inline ActivityStats summariseActivity (const float* binsDb, int count, float thresholdDb = kActiveThresholdDb)
{
    ActivityStats s;
    if (count <= 0) return s;
    int active = 0; double pw = 0.0;
    for (int i = 0; i < count; ++i)
    {
        s.peakDb = std::max (s.peakDb, binsDb[i]);
        if (binsDb[i] >= thresholdDb) { ++active; pw += std::pow (10.0, binsDb[i] / 10.0); }
    }
    s.activePct = 100.0f * (float) active / (float) count;
    s.meanDb = active > 0 ? (float) (10.0 * std::log10 (pw / active)) : kFloorDb;
    return s;
}

struct Hilbert90
{
    static constexpr int N = 4;
    float a2[2][N] = {};
    float x1[2][N] = {}, x2[2][N] = {}, y1[2][N] = {}, y2[2][N] = {};
    float dly = 0.0f;   // chain A runs one sample late (that is part of the design: it then lags B by 90 degrees, 30 Hz to 15 kHz at 48 kHz)
    Hilbert90()
    {
        static const double ca[N] = { 0.6923878, 0.9360654322959, 0.9882295226860, 0.9987488452737 };
        static const double cb[N] = { 0.4021921162426, 0.8561710882420, 0.9722909545651, 0.9952884791278 };
        for (int i = 0; i < N; ++i) { a2[0][i] = (float) (cb[i] * cb[i]); a2[1][i] = (float) (ca[i] * ca[i]); }
    }
    void reset() { std::memset (x1, 0, sizeof x1); std::memset (x2, 0, sizeof x2); std::memset (y1, 0, sizeof y1); std::memset (y2, 0, sizeof y2); dly = 0.0f; }
    // chain 0 = B (the reference), chain 1 = A (-90 degrees); one object per signal
    inline float run (int chain, float x)
    {
        for (int i = 0; i < N; ++i)
        {
            const float y = a2[chain][i] * (x + y2[chain][i]) - x2[chain][i];
            x2[chain][i] = x1[chain][i]; x1[chain][i] = x;
            y2[chain][i] = y1[chain][i]; y1[chain][i] = y;
            x = y;
        }
        if (chain == 1) { const float o = dly; dly = x; return o; }
        return x;
    }
};

class Engine
{
public:
    Engine() { prepare (48000.0); }
    Engine (const Engine&) = delete;
    Engine& operator= (const Engine&) = delete;

    void prepare (double sampleRate)
    {
        sr = sampleRate > 1000.0 ? sampleRate : 48000.0;
        latency = std::max (1, (int) std::lround (sr * kLookaheadSec));
        W = latency + 1;
        delayBuf.assign ((size_t) (kNumCh * latency), 0.0f);
        dqVal.assign ((size_t) (W + 1), 1.0f);
        dqIdx.assign ((size_t) (W + 1), 0);
        boxBuf.assign ((size_t) W, 1.0f);

        smoothA = (float) (1.0 - std::exp (-1.0 / (kSmoothTauSec * sr)));
        subA = 1.0 - std::exp (-(double) kSub / (kSmoothTauSec * sr));
        relA = (float) (1.0 - std::exp (-1.0 / (kLimReleaseSec * sr)));
        fadeStep = (float) (1.0 / (kModeFadeSec * sr));
        clipHold = (int) (kClipHoldSec * sr);
        lfeLp.set (kLfeLowpassHz, sr);
        prepared = true;
        reset();
        for (auto& h : hil) h.reset();
    }

    void reset()
    {
        for (auto& x : xo) x = {};
        lfeLp1 = lfeLp2 = {};
        std::fill (delayBuf.begin(), delayBuf.end(), 0.0f);
        delayIdx = 0;
        for (auto& h : hil) h.reset();
        std::fill (boxBuf.begin(), boxBuf.end(), 1.0f);
        boxSum = (double) W; boxIdx = 0;
        dqHead = 0; dqCount = 0; limN = 0; limG = 1.0f;
        std::memset (covS, 0, sizeof (covS));
        std::memset (inPowS, 0, sizeof (inPowS)); std::memset (slowPow, 0, sizeof (slowPow));
        std::memset (inPkEnv, 0, sizeof (inPkEnv));
        std::memset (foldPkEnv, 0, sizeof (foldPkEnv));
        std::memset (outPkEnv, 0, sizeof (outPkEnv)); std::memset (clipPk, 0, sizeof (clipPk));
        std::memset (clipCount, 0, sizeof (clipCount));
        lfeGuardPowS = 0.0; grEnv = 0.0f;
        lowMainsPowS = 0.0; std::memset (foldLowA, 0, sizeof (foldLowA)); std::memset (foldLowB, 0, sizeof (foldLowB));
        clearActivity();
        work = Analysis {};
        computeTargets();
        snapAll();
        snapNext = true;
        publish();
    }

    // the sound still on its way (filters, look-ahead), not the readings: for a host that stops and starts again
    void clearAudio()
    {
        for (auto& x : xo) x = {};
        lfeLp1 = lfeLp2 = {};
        std::fill (delayBuf.begin(), delayBuf.end(), 0.0f);
        for (auto& h : hil) h.reset();
    }

    void setParams (const Params& np)
    {
        Params q = np;
        q.listenMode = std::clamp (q.listenMode, 0, kNumModes - 1);
        q.coefSet = std::clamp (q.coefSet, 0, kNumCoefSets - 1);
        q.customCentreDb = clampf (q.customCentreDb, -60.0f, 6.0f);
        q.customSideDb = clampf (q.customSideDb, -60.0f, 6.0f);
        q.customRearDb = clampf (q.customRearDb, -60.0f, 6.0f);
        q.lfeFoldDb = clampf (q.lfeFoldDb, -30.0f, 10.0f);
        q.bassMode = std::clamp (q.bassMode, 0, 1);
        q.xoverHz = clampf (q.xoverHz, 60.0f, 120.0f);
        q.lfeCeilingDb = clampf (q.lfeCeilingDb, -24.0f, 0.0f);
        q.outputTrimDb = clampf (q.outputTrimDb, -24.0f, 12.0f);
        q.foldLfe = q.foldLfe ? 1 : 0; q.normalise = q.normalise ? 1 : 0; q.lfeLowpass = q.lfeLowpass ? 1 : 0;
        q.lfePolarity = q.lfePolarity ? 1 : 0; q.lfeMute = q.lfeMute ? 1 : 0;
        q.polMask &= 0xFF & ~(1 << chLFE);
        if (q == p && ! snapNext) return;
        p = q;
        computeTargets();
        if (snapNext) { snapAll(); snapNext = false; }  // first params after prepare/reset: no glide
    }

    const Params& params() const { return p; }
    int getLatencySamples() const { return latency; }
    double sampleRate() const { return sr; }
    uint32_t limiterSafetyClampHits() const { return clampHits; }  // test/diagnostic only

    // Lock-free snapshot for the UI thread.
    Analysis analysis() const
    {
        Analysis a;
        for (int tries = 0; tries < 64; ++tries)
        {
            const uint32_t s1 = seq.load (std::memory_order_acquire);
            if (s1 & 1u) continue;
            std::memcpy (&a, &pub, sizeof (Analysis));
            std::atomic_thread_fence (std::memory_order_acquire);
            if (seq.load (std::memory_order_relaxed) == s1) break;
        }
        return a;
    }

    // The activity history (UI thread): out[ch][i] is the RMS in dB of 100 ms bin i, oldest first; returns how many bins are filled (the
    // newest bins are at the end). Safe while the audio thread runs: a bin read mid-write is at worst one old or new value.
    int activity (float out[kNumCh][kActBins]) const
    {
        const int head = actHead.load (std::memory_order_acquire), filled = std::min (actFilled.load (std::memory_order_acquire), kActBins);
        for (int c = 0; c < kNumCh; ++c)
            for (int i = 0; i < filled; ++i)
                out[c][i] = actBuf[c][(head - filled + i + 2 * kActBins) % kActBins].load (std::memory_order_relaxed);
        return filled;
    }
    // Any thread: forget the history (done on the audio thread at the next chunk).
    void requestClearActivity() { actClear.store (true, std::memory_order_release); }

    // in and out are 8 channel pointers each; they may alias (in-place).
    void process (const float* const* in, float** out, int n)
    {
        int done = 0;
        while (done < n)
        {
            const int len = std::min (kChunk, n - done);
            processChunk (in, out, done, len);
            done += len;
        }
    }

private:
    static constexpr int kSub = 16;     // crossover coefficient update interval
    static constexpr int kChunk = 256;  // analysis update interval

    struct SvfCoef
    {
        float a1 = 0, a2 = 0, a3 = 0, k = 1.41421356f;
        void set (double fc, double fs)
        {
            const double g = std::tan (3.14159265358979323846 * fc / fs);
            const double kk = 1.4142135623730951;
            const double d1 = 1.0 / (1.0 + g * (g + kk));
            a1 = (float) d1; a2 = (float) (g * d1); a3 = (float) (g * g * d1); k = (float) kk;
        }
    };
    struct Svf  // Simper TPT state-variable filter, Q = 1/sqrt2 (Butterworth)
    {
        float ic1 = 0, ic2 = 0;
        inline void tick (float v0, const SvfCoef& c, float& lp, float& hp)
        {
            const float v3 = v0 - ic2;
            const float v1 = c.a1 * ic1 + c.a2 * v3;
            const float v2 = ic2 + c.a2 * ic1 + c.a3 * v3;
            ic1 = 2.0f * v1 - ic1; ic2 = 2.0f * v2 - ic2;
            lp = v2; hp = v0 - c.k * v1 - v2;
        }
        inline float lp (float v0, const SvfCoef& c) { float l, h; tick (v0, c, l, h); return l; }
        void flush() { if (std::fabs (ic1) < 1e-20f) ic1 = 0; if (std::fabs (ic2) < 1e-20f) ic2 = 0; }
    };
    struct LR4  // Linkwitz-Riley 24 dB/oct split: lo = BW2^2 low-pass, hi = BW2^2 high-pass, lo + hi = allpass
    {
        Svf s1, sLo, sHi;
        inline void tick (float x, const SvfCoef& c, float& lo, float& hi)
        {
            float l1, h1, d;
            s1.tick (x, c, l1, h1);
            sLo.tick (l1, c, lo, d);
            sHi.tick (h1, c, d, hi);
        }
        void flush() { s1.flush(); sLo.flush(); sHi.flush(); }
    };
    struct Smooth
    {
        float y = 0, t = 0;
        inline float next (float a) { y += a * (t - y); return y; }
        void snap() { y = t; }
    };

    static float clampf (float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
    static float db2lin (float db) { return db <= -60.0f ? 0.0f : std::pow (10.0f, db / 20.0f); }
    static float lin2db (double v) { return v > 1e-6 ? (float) (20.0 * std::log10 (v)) : kFloorDb; }
    static float pow2db (double v) { return v > 1e-12 ? (float) (10.0 * std::log10 (v)) : kFloorDb; }
    static int covIndex (int i, int j) { if (i > j) std::swap (i, j); return i * kNumCh - i * (i - 1) / 2 + (j - i); }

    void computeTargets()
    {
        float c = kMinus3dB, s = kMinus3dB, r = kMinus3dB;
        switch (p.coefSet)
        {
            case coefLoudSurrounds: s = r = 0.84139514f; break;   // -1.5 dB
            case coefDolbyStyle:    s = 0.5f; break;              // -6 dB surrounds
            case coefLtRt: break;                                      // all at -3 dB, then the matrix
            case coefCustom: c = db2lin (p.customCentreDb); s = db2lin (p.customSideDb); r = db2lin (p.customRearDb); break;
            default: break;                                         // ITU-R BS.775
        }
        sC.t = c; sS.t = s; sR.t = r;
        { const bool on = p.coefSet == coefLtRt; if (on && ! ltrt && ltG <= 0.0f) { for (auto& h : hil) h.reset(); ltG = -1.0f; } ltrt = on; }
        sLf.t = p.foldLfe ? db2lin (p.lfeFoldDb) : 0.0f;
        lfeFoldLin = db2lin (p.lfeFoldDb);   // what the LFE would add to a fold, folded or not (for the "lost without it" reading)
        sNorm.t = p.normalise ? 1.0f : 0.0f;
        sTrim.t = std::pow (10.0f, p.outputTrimDb / 20.0f);
        sBass.t = p.bassMode == bassSpeakers ? 1.0f : 0.0f;
        sLpf.t = p.lfeLowpass ? 1.0f : 0.0f;
        sPol.t = p.lfePolarity ? -1.0f : 1.0f;
        for (int c = 0; c < kNumCh; ++c) polT[c] = (p.polMask >> c) & 1 ? -1.0f : 1.0f;
        sMute.t = p.lfeMute ? 0.0f : 1.0f;
        sCeil.t = std::pow (10.0f, p.lfeCeilingDb / 20.0f);
        xoverTarget = p.xoverHz;
        for (int m = 0; m < kNumModes; ++m) wTarget[m] = m == p.listenMode ? 1.0f : 0.0f;
    }

    void snapAll()
    {
        for (Smooth* q : { &sC, &sS, &sR, &sLf, &sNorm, &sTrim, &sBass, &sLpf, &sPol, &sMute, &sCeil }) q->snap();
        for (int m = 0; m < kNumModes; ++m) w[m] = wTarget[m];
        for (int c = 0; c < kNumCh; ++c) polY[c] = polT[c];
        xoverCur = xoverTarget;
        xoCoef.set (xoverCur, sr);
        ltG = ltrt ? 1.0f : 0.0f;
    }

    void processChunk (const float* const* in, float** out, int off, int len)
    {
        double inSq[kNumCh] = {}, cov[36] = {}, lfeSq = 0.0;
        double lowMainsSq = 0.0, fA[3] = {}, fB[3] = {};   // the low band (below the crossover): the mains, and the stereo / mono / quad folds without and with the LFE
        float inPk[kNumCh] = {}, foldPk[kNumModes] = {}, outPk[kNumModes] = {}, minG = 1.0f;
        float* const dl = delayBuf.data();

        for (int t = off; t < off + len; ++t)
        {
            if (((t - off) % kSub) == 0 && xoverCur != xoverTarget)
            {
                xoverCur += (float) ((xoverTarget - xoverCur) * subA);
                if (std::fabs (xoverCur - xoverTarget) < 1e-3f) xoverCur = xoverTarget;
                xoCoef.set (xoverCur, sr);
            }

            float x[kNumCh];
            for (int c = 0; c < kNumCh; ++c)
            {
                x[c] = in[c][t];
                inSq[c] += (double) x[c] * x[c];
                inPk[c] = std::max (inPk[c], std::fabs (x[c]));
            }

            const float a = smoothA;
            const float cC = sC.next (a), cS = sS.next (a), cR = sR.next (a), cLf = sLf.next (a);
            const float nB = sNorm.next (a), trim = sTrim.next (a), bB = sBass.next (a), lpB = sLpf.next (a);
            const float pol = sPol.next (a), mute = sMute.next (a), ceil = sCeil.next (a);

            // --- LFE Guard (a): bass management
            float y[kNumCh];
            float lowSum = 0.0f;
            float loV[kNumCh] = {};
            for (int c = 0; c < kNumCh; ++c)
            {
                if (c == chLFE) continue;
                float lo, hi;
                xo[c].tick (x[c], xoCoef, lo, hi);
                y[c] = x[c] + bB * (hi - x[c]);
                lowSum += lo;
                loV[c] = lo;
                lowMainsSq += (double) lo * lo;
            }
            {   // the same folds as below, on the low band only (plain matrix: the Lt/Rt phase shift is left out), without the LFE and with it
                const float ls = loV[chLs] + cR * loV[chLsr], rs = loV[chRs] + cR * loV[chRsr];
                const float aL = loV[chL] + cC * loV[chC] + cS * ls, aR = loV[chR] + cC * loV[chC] + cS * rs;
                const float g = lfeFoldLin * x[chLFE];
                const float aM = 0.5f * (aL + aR);
                fA[0] += (double) aL * aL + (double) aR * aR;                 fB[0] += (double) (aL + g) * (aL + g) + (double) (aR + g) * (aR + g);
                fA[1] += 2.0 * (double) aM * aM;                              fB[1] += 2.0 * (double) (aM + g) * (aM + g);
                const float qL = loV[chL] + cC * loV[chC], qR = loV[chR] + cC * loV[chC];
                const double qS = (double) ls * ls + (double) rs * rs;
                fA[2] += (double) qL * qL + (double) qR * qR + qS;            fB[2] += (double) (qL + g) * (qL + g) + (double) (qR + g) * (qR + g) + qS;
            }
            float lfe = x[chLFE] + bB * kBassToLfeGain * lowSum;
            // --- (c) LFE low-pass 120 Hz LR4
            const float lp = lfeLp2.lp (lfeLp1.lp (lfe, lfeLp), lfeLp);
            lfe += lpB * (lp - lfe);
            y[chLFE] = lfe;
            // --- (b) LFE ceiling: lookahead limiter (detect now, apply after the delay)
            const float g = limiterGain (lfe, ceil);
            minG = std::min (minG, g);

            // --- lookahead delay for all channels (same for every listen mode)
            float s[kNumCh];
            float* slot = dl + (size_t) delayIdx * kNumCh;
            for (int c = 0; c < kNumCh; ++c) { s[c] = slot[c]; slot[c] = y[c]; }
            if (++delayIdx == latency) delayIdx = 0;

            float l = s[chLFE] * g;
            if (std::fabs (l) > ceil) { l = l > 0 ? ceil : -ceil; ++clampHits; }
            lfeSq += (double) l * l;
            // --- (d) polarity / mute
            s[chLFE] = l * pol * mute;
            for (int c = 0; c < kNumCh; ++c)   // per-channel polarity (the fix for a cancelling pair): glides through zero in 15 ms
                if (c != chLFE) { polY[c] += a * (polT[c] - polY[c]); s[c] *= polY[c]; }

            // --- folds (un-normalised)
            const float ls5 = s[chLs] + cR * s[chLsr], rs5 = s[chRs] + cR * s[chRsr];
            const float lo0 = s[chL] + cC * s[chC] + cS * ls5 + cLf * s[chLFE];
            const float ro0 = s[chR] + cC * s[chC] + cS * rs5 + cLf * s[chLFE];
            const float loQ = s[chL] + cC * s[chC] + cLf * s[chLFE], roQ = s[chR] + cC * s[chC] + cLf * s[chLFE];   // quad: the surrounds stay as they are
            float lo = lo0, ro = ro0;
            // the matrix fades in and out (its phase shifters run for a moment first); switching it clicked
            if (ltrt) ltG = std::min (1.0f, ltG + fadeStep); else ltG = ltG > 0.0f ? std::max (0.0f, ltG - fadeStep) : 0.0f;
            if (ltrt || ltG > 0.0f)
            {
                // Dolby Surround matrix: the surround sum (-3 dB) is 90 degrees shifted and goes out of phase into Lt, in phase into Rt
                const float sS = 0.70710678f * (ls5 + rs5);
                const float fL = hil[0].run (0, s[chL]), fR = hil[1].run (0, s[chR]), fC = hil[2].run (0, s[chC]), fS = hil[3].run (1, sS), fF = hil[4].run (0, s[chLFE]);
                lo = fL + cC * fC - cS * fS + cLf * fF;
                ro = fR + cC * fC + cS * fS + cLf * fF;
                if (ltG < 1.0f) { const float q = std::max (0.0f, ltG); lo = lo0 + (lo - lo0) * q; ro = ro0 + (ro - ro0) * q; }
            }
            const float mo = 0.5f * (lo + ro);

            float pk0 = 0.0f;
            for (int c = 0; c < kNumCh; ++c) pk0 = std::max (pk0, std::fabs (s[c]));
            const float pk1 = std::max ({ std::fabs (s[chL]), std::fabs (s[chR]), std::fabs (s[chC]), std::fabs (s[chLFE]), std::fabs (ls5), std::fabs (rs5) });
            const float pks[kNumModes] = { pk0, pk1, std::max (std::fabs (lo), std::fabs (ro)), std::fabs (mo),
                                           std::max ({ std::fabs (loQ), std::fabs (roQ), std::fabs (ls5), std::fabs (rs5) }) };

            // --- each mode's gain with Normalise (1 without it)
            const float sumSt = 1.0f + cC + cS * (1.0f + cR) + cLf;
            const float sumQd = std::max (1.0f + cC + cLf, 1.0f + cR);
            const float sums[kNumModes] = { 1.0f, 1.0f + cR, sumSt, sumSt, sumQd };
            float gMode[kNumModes];
            for (int m = 0; m < kNumModes; ++m)
            {
                const float gN = sums[m] > 1.0f ? 1.0f / sums[m] : 1.0f;
                gMode[m] = 1.0f + nB * (gN - 1.0f);
                foldPk[m] = std::max (foldPk[m], pks[m]);
                outPk[m] = std::max (outPk[m], pks[m] * gMode[m] * trim);
            }

            for (int i = 0, k = 0; i < kNumCh; ++i)
                for (int j = i; j < kNumCh; ++j, ++k) cov[k] += (double) s[i] * s[j];

            // --- listen-mode crossfade (normalised weights, so overlapping switches stay continuous)
            float o[kNumCh] = {};
            float wsum = 0.0f;
            for (int m = 0; m < kNumModes; ++m)
            {
                if (w[m] < wTarget[m]) w[m] = std::min (wTarget[m], w[m] + fadeStep);
                else if (w[m] > wTarget[m]) w[m] = std::max (wTarget[m], w[m] - fadeStep);
                if (w[m] <= 0.0f) continue;
                wsum += w[m];
                const float gm = w[m] * gMode[m];
                switch (m)
                {
                    case listen71: for (int c = 0; c < kNumCh; ++c) o[c] += gm * s[c]; break;
                    case listen51:
                        o[chL] += gm * s[chL]; o[chR] += gm * s[chR]; o[chC] += gm * s[chC];
                        o[chLFE] += gm * s[chLFE]; o[chLs] += gm * ls5; o[chRs] += gm * rs5; break;
                    case listenStereo: o[chL] += gm * lo; o[chR] += gm * ro; break;
                    case listenQuad: o[chL] += gm * loQ; o[chR] += gm * roQ; o[chLs] += gm * ls5; o[chRs] += gm * rs5; break;
                    default: o[chL] += gm * mo; o[chR] += gm * mo; break;
                }
            }
            const float og = wsum > 0.0f ? trim / wsum : 0.0f;
            for (int c = 0; c < kNumCh; ++c) out[c][t] = o[c] * og;
        }

        for (auto& f : xo) f.flush();
        lfeLp1.flush(); lfeLp2.flush();
        pushActivity (len, inSq);
        chunkLowMainsSq = lowMainsSq;
        for (int k = 0; k < 3; ++k) { chunkFoldA[k] = fA[k]; chunkFoldB[k] = fB[k]; }
        updateAnalysis (len, inSq, inPk, cov, foldPk, outPk, lfeSq, minG);
    }

    // Hold-min over W samples then a W-sample box average: the gain applied to a sample that
    // has travelled through the (W-1)-sample delay is <= ceiling/|x| for every peak, with a
    // linear W-sample attack ramp; release is a one-pole that can only rise towards the target.
    inline float limiterGain (float x, float ceil)
    {
        const float ax = std::fabs (x);
        const float c = ceil * 0.99999f;  // -0.0001 dB margin so float rounding never reaches the ceiling
        const float r = ax > c ? c / ax : 1.0f;
        const int cap = W + 1;
        while (dqCount > 0)
        {
            const int back = (dqHead + dqCount - 1) % cap;
            if (dqVal[(size_t) back] >= r) --dqCount; else break;
        }
        const int pos = (dqHead + dqCount) % cap;
        dqVal[(size_t) pos] = r; dqIdx[(size_t) pos] = limN; ++dqCount;
        while (dqIdx[(size_t) dqHead] <= limN - W) { dqHead = (dqHead + 1) % cap; --dqCount; }
        const float m = dqVal[(size_t) dqHead];
        boxSum += (double) m - (double) boxBuf[(size_t) boxIdx];
        boxBuf[(size_t) boxIdx] = m;
        if (++boxIdx == W) boxIdx = 0;
        ++limN;
        float b = (float) (boxSum / (double) W);
        if (b > 1.0f) b = 1.0f;
        if (b < limG) limG = b; else limG += (b - limG) * relA;
        if (limG > b) limG = b;
        return limG;
    }

    void updateAnalysis (int len, const double* inSq, const float* inPk, const double* cov,
                         const float* foldPk, const float* outPk, double lfeSq, float minG)
    {
        const double a = std::exp (-(double) len / (kAnalysisTauSec * sr));
        const float af = (float) a;
        const double inv = 1.0 / len;
        for (int k = 0; k < 36; ++k) covS[k] = a * covS[k] + (1.0 - a) * cov[k] * inv;
        double pinSansLfe = 0.0;
        for (int c = 0; c < kNumCh; ++c)
        {
            inPowS[c] = a * inPowS[c] + (1.0 - a) * inSq[c] * inv;
            inPkEnv[c] = std::max (inPk[c], inPkEnv[c] * af);
            work.inPeakDb[c] = lin2db (inPkEnv[c]);
            work.inRmsDb[c] = pow2db (inPowS[c]);
            if (c != chLFE) pinSansLfe += inPowS[c];
        }
        {   // slow level of each channel (3 s) for the left / right balance readings
            const double a3 = std::exp (-(double) len / (3.0 * sr));
            for (int c = 0; c < kNumCh; ++c) slowPow[c] = a3 * slowPow[c] + (1.0 - a3) * inSq[c] * inv;
            auto imb = [this] (int l, int r) { return (slowPow[l] > 1e-8 && slowPow[r] > 1e-8) ? (float) std::fabs (10.0 * std::log10 (slowPow[l] / slowPow[r])) : 0.0f; };
            work.lrImbalanceDb = imb (chL, chR);
            work.surImbalanceDb = std::max (imb (chLs, chRs), imb (chLsr, chRsr));
        }
        lfeGuardPowS = a * lfeGuardPowS + (1.0 - a) * lfeSq * inv;
        work.lfeRmsDb = pow2db (lfeGuardPowS);
        lowMainsPowS = a * lowMainsPowS + (1.0 - a) * chunkLowMainsSq * inv;
        for (int k = 0; k < 3; ++k)
        {
            foldLowA[k] = a * foldLowA[k] + (1.0 - a) * chunkFoldA[k] * inv;
            foldLowB[k] = a * foldLowB[k] + (1.0 - a) * chunkFoldB[k] * inv;
        }
        {
            const double pl = inPowS[chLFE], pm = lowMainsPowS, lowFloor = 1e-10;
            work.mainsLowDb = pow2db (pm);
            work.lfeVsMainsDb = (pl > lowFloor && pm > lowFloor) ? std::clamp (pow2db (pl) - pow2db (pm), -40.0f, 40.0f) : 0.0f;
            work.lfeSharePct = (pl + pm) > lowFloor ? (float) (100.0 * pl / (pl + pm)) : 0.0f;
        }
        grEnv = std::max (-lin2db (minG), grEnv * af);
        work.lfeGainReductionDb = grEnv < 1e-4f ? 0.0f : grEnv;

        const float cC = sC.y, cS = sS.y, cR = sR.y, cLf = sLf.y;
        float aLo[kNumCh] = { 1, 0, cC, cLf, cS, 0, cS * cR, 0 };
        float aRo[kNumCh] = { 0, 1, cC, cLf, 0, cS, 0, cS * cR };
        float aM[kNumCh];
        for (int c = 0; c < kNumCh; ++c) aM[c] = 0.5f * (aLo[c] + aRo[c]);
        float e[kNumCh][kNumCh] = {};
        for (int c = 0; c < kNumCh; ++c) e[c][c] = 1.0f;
        if (p.coefSet == coefLtRt)   // the matrix, as far as a level analysis can see it: the surrounds in opposite signs (the 90 degree shift decorrelates them from the fronts)
        {
            const float k = cS * 0.70710678f;
            aLo[chLs] = -k; aLo[chRs] = -k; aLo[chLsr] = -k * cR; aLo[chRsr] = -k * cR;
            aRo[chLs] = k;  aRo[chRs] = k;  aRo[chLsr] = k * cR;  aRo[chRsr] = k * cR;
        }
        float aLq[kNumCh] = { 1, 0, cC, cLf, 0, 0, 0, 0 }, aRq[kNumCh] = { 0, 1, cC, cLf, 0, 0, 0, 0 };
        float aLs5[kNumCh] = { 0, 0, 0, 0, 1, 0, cR, 0 };
        float aRs5[kNumCh] = { 0, 0, 0, 0, 0, 1, 0, cR };

        const bool lfeHasEnergy = lfeGuardPowS > std::pow (10.0, kLfeLostThresholdDb / 10.0);
        const double floorP = 1e-10;
        const bool lossRefOk = pinSansLfe > floorP;

        for (int m = 0; m < kNumModes; ++m)
        {
            const float* buses[8]; float mult[8]; int nb = 0;
            const float *aL, *aR;
            switch (m)
            {
                case listen71:
                    for (int c = 0; c < kNumCh; ++c) if (c != chLFE) { buses[nb] = e[c]; mult[nb++] = 1; }
                    aL = e[chL]; aR = e[chR]; break;
                case listen51:
                    buses[nb] = e[chL]; mult[nb++] = 1; buses[nb] = e[chR]; mult[nb++] = 1; buses[nb] = e[chC]; mult[nb++] = 1;
                    buses[nb] = aLs5; mult[nb++] = 1; buses[nb] = aRs5; mult[nb++] = 1;
                    aL = e[chL]; aR = e[chR]; break;
                case listenQuad:
                    buses[nb] = aLq; mult[nb++] = 1; buses[nb] = aRq; mult[nb++] = 1; buses[nb] = aLs5; mult[nb++] = 1; buses[nb] = aRs5; mult[nb++] = 1;
                    aL = aLq; aR = aRq; break;
                case listenStereo:
                    buses[nb] = aLo; mult[nb++] = 1; buses[nb] = aRo; mult[nb++] = 1;
                    aL = aLo; aR = aRo; break;
                default:
                    buses[nb] = aM; mult[nb++] = 2;  // emitted on L and R
                    aL = aLo; aR = aRo; break;
            }
            ModeAnalysis& ma = work.mode[m];
            double pf = 0.0, pfC = 0.0;
            uint32_t mask = 0;
            double worstKeep = 1.0; int wA = -1, wB = -1;
            for (int b = 0; b < nb; ++b)
            {
                const float* v = buses[b];
                pf += mult[b] * quad (v, v);
                pfC += (double) mult[b] * v[chC] * v[chC] * covS[covIndex (chC, chC)];
                for (int i = 0; i < kNumCh; ++i)
                {
                    if (std::fabs (v[i]) < 1e-6f) continue;
                    const double pi = (double) v[i] * v[i] * covS[covIndex (i, i)];
                    for (int j = i + 1; j < kNumCh; ++j)
                    {
                        if (std::fabs (v[j]) < 1e-6f) continue;
                        const double pj = (double) v[j] * v[j] * covS[covIndex (j, j)];
                        const double mx = std::max (pi, pj);
                        if (mx < floorP) continue;
                        const double sum = pi + pj + 2.0 * v[i] * v[j] * covS[covIndex (i, j)];
                        if (sum < mx * std::pow (10.0, kCancelDb / 10.0))
                        {
                            mask |= (1u << i) | (1u << j);
                            const double keep = std::max (0.0, sum) / (pi + pj);
                            if (keep < worstKeep) { worstKeep = keep; wA = i; wB = j; }
                        }
                    }
                }
            }
            ma.levelLossDb = lossRefOk ? std::max (kFloorDb, pow2db (pf) - pow2db (pinSansLfe)) : 0.0f;
            const double pl = quad (aL, aL), pr = quad (aR, aR), plr = quad (aL, aR);
            const bool lrOk = pl > floorP && pr > floorP;
            if (m == listenMono) ma.correlation = quad (aM, aM) > floorP ? 1.0f : 0.0f;
            else ma.correlation = lrOk ? (float) std::clamp (plr / std::sqrt (pl * pr), -1.0, 1.0) : 0.0f;
            const double den = 0.5 * (pl + pr);
            const double num = 0.25 * (pl + pr + 2.0 * plr);
            const bool collOk = den > floorP;
            ma.monoCollapseDb = collOk ? std::max (kFloorDb, pow2db (std::max (num, 0.0)) - pow2db (den)) : 0.0f;
            if (! collOk) ma.monoCollapseDb = 0.0f;

            foldPkEnv[m] = std::max (foldPk[m], foldPkEnv[m] * af);
            ma.foldPeakDb = lin2db (foldPkEnv[m]);
            outPkEnv[m] = std::max (outPk[m], outPkEnv[m] * af);
            ma.outPeakDb = lin2db (outPkEnv[m]);
            if (outPk[m] > kClipAt) { clipPk[m] = std::max (outPk[m], clipPk[m] * af); clipCount[m] = clipHold; }
            else if ((clipCount[m] = std::max (0, clipCount[m] - len)) == 0) clipPk[m] = 0.0f;
            ma.clipPeakDb = lin2db (clipPk[m]);
            ma.normaliseHelps = m != listen71;

            uint32_t f = 0;
            const float corrForPhase = m == listenMono ? 1.0f : ma.correlation;
            if (mask != 0 || (lrOk && corrForPhase < kPhaseCorr)) f |= flagPhaseCollapse;
            if (collOk && ma.monoCollapseDb < kMonoLossDb) f |= flagMonoLoss;
            if (clipCount[m] > 0) f |= flagClipRisk;
            if ((m == listenStereo || m == listenMono || m == listenQuad) && sLf.t == 0.0f && lfeHasEnergy) f |= flagLfeLost;
            ma.flags = f;
            ma.disappearMask = mask;
            ma.pairA = wA; ma.pairB = wB; ma.pairKeepDb = wA >= 0 ? std::max (-40.0f, pow2db (worstKeep)) : 0.0f;
            {   // the centre's standing in this fold against its standing in the mix
                const double inC = inPowS[chC], pin = pinSansLfe;
                ma.centreRelDb = (inC > std::pow (10.0, kLfeLostThresholdDb / 10.0) && pf > floorP && pin > floorP && pfC > 1e-12)
                                     ? std::clamp (pow2db ((pfC / pf) / (inC / pin)), -40.0f, 40.0f) : 0.0f;
            }
            {   // what leaving the LFE out costs the low end (stereo = fold 0, mono = 1, quad = 2)
                const int k = m == listenStereo ? 0 : (m == listenMono ? 1 : (m == listenQuad ? 2 : -1));
                ma.lfeLostDb = 0.0f;
                if (k >= 0 && sLf.t == 0.0f && foldLowB[k] > 1e-10 && foldLowB[k] > foldLowA[k])   // nothing but the LFE down there: the whole low end is lost (capped at 40 dB)
                    ma.lfeLostDb = foldLowA[k] > 1e-10 ? std::min (40.0f, pow2db (foldLowB[k]) - pow2db (foldLowA[k])) : 40.0f;
            }
        }
        work.listenMode = p.listenMode;
        ++work.updates;
        publish();
    }

    double quad (const float* a, const float* b) const
    {
        double s = 0.0;
        for (int i = 0; i < kNumCh; ++i)
        {
            if (a[i] == 0.0f) continue;
            for (int j = 0; j < kNumCh; ++j)
                if (b[j] != 0.0f) s += (double) a[i] * b[j] * covS[covIndex (i, j)];
        }
        return s;
    }

    void publish()
    {
        const uint32_t s = seq.load (std::memory_order_relaxed);
        seq.store (s + 1, std::memory_order_relaxed);
        std::atomic_thread_fence (std::memory_order_release);
        std::memcpy (&pub, &work, sizeof (Analysis));
        std::atomic_thread_fence (std::memory_order_release);
        seq.store (s + 2, std::memory_order_release);
    }

    // config
    double sr = 48000.0;
    int latency = 48, W = 49;
    bool prepared = false, snapNext = true;
    float smoothA = 0.001f, relA = 0.001f, fadeStep = 0.001f;
    double subA = 0.01;
    int clipHold = 48000;
    Params p;

    // smoothed state
    Smooth sC, sS, sR, sLf, sNorm, sTrim, sBass, sLpf, sPol, sMute, sCeil;
    float polT[kNumCh] = { 1, 1, 1, 1, 1, 1, 1, 1 }, polY[kNumCh] = { 1, 1, 1, 1, 1, 1, 1, 1 };
    double slowPow[kNumCh] = {};
    float w[kNumModes] = { 1, 0, 0, 0, 0 }, wTarget[kNumModes] = { 1, 0, 0, 0, 0 };
    Hilbert90 hil[5];
    bool ltrt = false;
    float ltG = 0.0f;
    float xoverCur = 80.0f, xoverTarget = 80.0f;

    // filters
    SvfCoef xoCoef, lfeLp;
    LR4 xo[kNumCh];
    Svf lfeLp1, lfeLp2;

    // delay + limiter
    std::vector<float> delayBuf;
    int delayIdx = 0;
    std::vector<float> dqVal, boxBuf;
    std::vector<int64_t> dqIdx;
    int dqHead = 0, dqCount = 0, boxIdx = 0;
    int64_t limN = 0;
    double boxSum = 0.0;
    float limG = 1.0f;
    uint32_t clampHits = 0;

    // analysis
    double covS[36] = {}, inPowS[kNumCh] = {}, lfeGuardPowS = 0.0;
    double lowMainsPowS = 0.0, foldLowA[3] = {}, foldLowB[3] = {}, chunkLowMainsSq = 0.0, chunkFoldA[3] = {}, chunkFoldB[3] = {};
    float lfeFoldLin = 1.0f;
    float inPkEnv[kNumCh] = {}, foldPkEnv[kNumModes] = {}, outPkEnv[kNumModes] = {}, clipPk[kNumModes] = {}, grEnv = 0.0f;
    int clipCount[kNumModes] = {};
    Analysis work, pub;

    // activity history (audio thread writes, UI reads)
    std::atomic<float> actBuf[kNumCh][kActBins];
    std::atomic<int> actHead { 0 }, actFilled { 0 };
    std::atomic<bool> actClear { false };
    double actSq[kNumCh] = {};
    int actN = 0;
    void clearActivity()
    {
        for (int c = 0; c < kNumCh; ++c) { actSq[c] = 0.0; for (int i = 0; i < kActBins; ++i) actBuf[c][i].store (kFloorDb, std::memory_order_relaxed); }
        actN = 0; actHead.store (0, std::memory_order_release); actFilled.store (0, std::memory_order_release);
    }
    void pushActivity (int len, const double* inSq)
    {
        if (actClear.exchange (false, std::memory_order_acq_rel)) clearActivity();
        for (int c = 0; c < kNumCh; ++c) actSq[c] += inSq[c];
        actN += len;
        const int binLen = std::max (1, (int) std::lround (kActBinSec * sr));
        if (actN < binLen) return;
        const int h = actHead.load (std::memory_order_relaxed);
        for (int c = 0; c < kNumCh; ++c)
        {
            actBuf[c][h].store (pow2db (actSq[c] / actN), std::memory_order_relaxed);
            actSq[c] = 0.0;
        }
        actN = 0;
        actHead.store ((h + 1) % kActBins, std::memory_order_release);
        actFilled.store (std::min (kActBins, actFilled.load (std::memory_order_relaxed) + 1), std::memory_order_release);
    }
    mutable std::atomic<uint32_t> seq { 0 };
};
} // namespace dmx
