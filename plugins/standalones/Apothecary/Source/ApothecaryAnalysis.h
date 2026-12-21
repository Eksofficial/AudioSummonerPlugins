#pragma once
// Apothecary - Mix: analysis (the DOCTOR's ears). Plain C++17, header-only, no JUCE.
//
// TapAnalyzer listens to one point of the chain (pre = the input, post = the output) and
// keeps slow statistics: BS.1770 loudness (M / S / I / LRA), true peak (post), sample peak,
// crest factor, a 10-band spectral balance against a gentle target curve (per speaker group
// too), the channel covariance (correlation, width, mono and stereo fold-down collapse and the
// pair that cancels), DC offset, flat-top clipping, inter-sample overs, LFE level / LFE highs,
// and a centre-vs-rest speech-band ratio (dialogue masking proxy).
// All memory is allocated in prepare(); process() does not allocate or lock.
// The engine copies both taps into an Analysis struct every 50 ms and hands it to the UI
// through a TripleBuffer (single writer = audio thread, single reader = message thread).
//
// Loudness, gating histogram, K-weighting and the true-peak FIR are copied from Loudmark
// (standalones are self-contained).

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>
#include "ApothecaryParams.h"

namespace apo
{
static constexpr int kMaxCh = 8;
static constexpr float kSilenceDb = -120.0f;
enum Chan : int { chL = 0, chR, chC, chLFE, chLs, chRs, chLsr, chRsr };

// ---- speaker layout: 1 (mono), 2 (stereo), 6 (5.1), 8 (7.1); engine order L R C LFE Ls Rs Lsr Rsr
struct Layout
{
    int nCh = 2;
    int group[kMaxCh] = {};       // Group of each channel
    bool isLfe[kMaxCh] = {};
    int centre = -1, lfe = -1;
    int pair[3][2] = { { -1, -1 }, { -1, -1 }, { -1, -1 } }; // front, sides, rears (L, R) or -1
    bool groupPresent[kNumGroups] = {};
    int nMain = 0, mains[kMaxCh] = {};   // non-LFE channels

    static Layout make (int n)
    {
        Layout l;
        l.nCh = std::min (std::max (n, 1), kMaxCh);
        const bool surround = (l.nCh == 6 || l.nCh == 8);
        for (int c = 0; c < l.nCh; ++c)
        {
            int g = gFront;
            if (surround)
            {
                if (c == chC) g = gCentre;
                else if (c == chLFE) g = gLfe;
                else if (c == chLs || c == chRs) g = gSides;
                else if (c >= chLsr) g = gRears;
            }
            l.group[c] = g;
            l.groupPresent[g] = true;
            l.isLfe[c] = (g == gLfe);
            if (! l.isLfe[c]) l.mains[l.nMain++] = c;
        }
        if (l.nCh >= 2) { l.pair[0][0] = chL; l.pair[0][1] = chR; }
        if (surround) { l.centre = chC; l.lfe = chLFE; l.pair[1][0] = chLs; l.pair[1][1] = chRs; }
        if (l.nCh == 8) { l.pair[2][0] = chLsr; l.pair[2][1] = chRsr; }
        return l;
    }
};

// ---- small DSP basics (double precision state) ----------------------------------------------
namespace dsp
{
static constexpr double kPi = 3.14159265358979323846;
inline double db2lin (double db) { return std::pow (10.0, db / 20.0); }
inline float lin2db (double g) { return g > 1.0e-6 ? (float) (20.0 * std::log10 (g)) : kSilenceDb; }
inline float pow2db (double p) { return p > 1.0e-12 ? (float) (10.0 * std::log10 (p)) : kSilenceDb; }
inline double flushTiny (double v) { return std::fabs (v) < 1.0e-25 ? 0.0 : v; }
// rational tanh (Pade), exact +-1 from |x| = 3 on; used by the saturators
inline double fastTanh (double x) { x = std::min (3.0, std::max (-3.0, x)); const double x2 = x * x; return x * (27.0 + x2) / (27.0 + 9.0 * x2); }

struct BQ { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; };
struct BQS
{
    double z1 = 0, z2 = 0;
    inline double tick (const BQ& c, double x)
    {
        const double y = c.b0 * x + z1;
        z1 = c.b1 * x - c.a1 * y + z2;
        z2 = c.b2 * x - c.a2 * y;
        return y;
    }
    void reset() { z1 = z2 = 0; }
    void flush() { z1 = flushTiny (z1); z2 = flushTiny (z2); }
    void run (const BQ& c, double* x, int n) { for (int i = 0; i < n; ++i) x[i] = tick (c, x[i]); flush(); }
};

inline double clampF (double fs, double f) { return std::min (std::max (f, 5.0), 0.45 * fs); }
inline BQ norm (double b0, double b1, double b2, double a0, double a1, double a2)
{
    BQ c; c.b0 = b0 / a0; c.b1 = b1 / a0; c.b2 = b2 / a0; c.a1 = a1 / a0; c.a2 = a2 / a0; return c;
}
// RBJ cookbook
inline BQ lowpass (double fs, double f, double Q)
{
    const double w = 2 * kPi * clampF (fs, f) / fs, cw = std::cos (w), al = std::sin (w) / (2 * Q);
    return norm ((1 - cw) / 2, 1 - cw, (1 - cw) / 2, 1 + al, -2 * cw, 1 - al);
}
inline BQ highpass (double fs, double f, double Q)
{
    const double w = 2 * kPi * clampF (fs, f) / fs, cw = std::cos (w), al = std::sin (w) / (2 * Q);
    return norm ((1 + cw) / 2, -(1 + cw), (1 + cw) / 2, 1 + al, -2 * cw, 1 - al);
}
inline BQ bandpass (double fs, double f, double Q) // 0 dB peak
{
    const double w = 2 * kPi * clampF (fs, f) / fs, cw = std::cos (w), al = std::sin (w) / (2 * Q);
    return norm (al, 0, -al, 1 + al, -2 * cw, 1 - al);
}
inline BQ allpass (double fs, double f, double Q)
{
    const double w = 2 * kPi * clampF (fs, f) / fs, cw = std::cos (w), al = std::sin (w) / (2 * Q);
    return norm (1 - al, -2 * cw, 1 + al, 1 + al, -2 * cw, 1 - al);
}
inline BQ peaking (double fs, double f, double Q, double db)
{
    const double A = std::pow (10.0, db / 40.0), w = 2 * kPi * clampF (fs, f) / fs, cw = std::cos (w), al = std::sin (w) / (2 * Q);
    return norm (1 + al * A, -2 * cw, 1 - al * A, 1 + al / A, -2 * cw, 1 - al / A);
}
inline BQ lowShelf (double fs, double f, double db, double S = 0.8)
{
    const double A = std::pow (10.0, db / 40.0), w = 2 * kPi * clampF (fs, f) / fs, cw = std::cos (w), sw = std::sin (w);
    const double al = sw / 2 * std::sqrt ((A + 1 / A) * (1 / S - 1) + 2), sa = 2 * std::sqrt (A) * al;
    return norm (A * ((A + 1) - (A - 1) * cw + sa), 2 * A * ((A - 1) - (A + 1) * cw), A * ((A + 1) - (A - 1) * cw - sa),
                 (A + 1) + (A - 1) * cw + sa, -2 * ((A - 1) + (A + 1) * cw), (A + 1) + (A - 1) * cw - sa);
}
inline BQ highShelf (double fs, double f, double db, double S = 0.8)
{
    const double A = std::pow (10.0, db / 40.0), w = 2 * kPi * clampF (fs, f) / fs, cw = std::cos (w), sw = std::sin (w);
    const double al = sw / 2 * std::sqrt ((A + 1 / A) * (1 / S - 1) + 2), sa = 2 * std::sqrt (A) * al;
    return norm (A * ((A + 1) + (A - 1) * cw + sa), -2 * A * ((A - 1) + (A + 1) * cw), A * ((A + 1) + (A - 1) * cw - sa),
                 (A + 1) - (A - 1) * cw + sa, 2 * ((A - 1) - (A + 1) * cw), (A + 1) - (A - 1) * cw - sa);
}
// |H(f)|^2 of a biquad (for calibration)
inline double magSq (const BQ& c, double fs, double f)
{
    const double w = 2 * kPi * f / fs;
    const double cr = std::cos (w), ci = -std::sin (w), c2r = std::cos (2 * w), c2i = -std::sin (2 * w);
    const double nr = c.b0 + c.b1 * cr + c.b2 * c2r, ni = c.b1 * ci + c.b2 * c2i;
    const double dr = 1 + c.a1 * cr + c.a2 * c2r, di = c.a1 * ci + c.a2 * c2i;
    return (nr * nr + ni * ni) / (dr * dr + di * di);
}
} // namespace dsp

// ---- loudness (copied from Loudmark, namespace loudmark::detail) ---------------------------
namespace lm
{
static constexpr double kNoLoudness = -1.0e9;
inline double lufsFromPower (double p) { return p > 1.0e-30 ? -0.691 + 10.0 * std::log10 (p) : kNoLoudness; }
inline float toDisplay (double lufs) { return lufs < (double) kSilenceDb ? kSilenceDb : (float) lufs; }

inline void kWeighting (double fs, dsp::BQ& shelf, dsp::BQ& hp)
{
    const double pi = dsp::kPi;
    {
        const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
        const double K = std::tan (pi * f0 / fs);
        const double Vh = std::pow (10.0, G / 20.0);
        const double Vb = std::pow (Vh, 0.4996667741545416);
        const double a0 = 1.0 + K / Q + K * K;
        shelf.b0 = (Vh + Vb * K / Q + K * K) / a0;
        shelf.b1 = 2.0 * (K * K - Vh) / a0;
        shelf.b2 = (Vh - Vb * K / Q + K * K) / a0;
        shelf.a1 = 2.0 * (K * K - 1.0) / a0;
        shelf.a2 = (1.0 - K / Q + K * K) / a0;
    }
    {
        const double f0 = 38.13547087602444, Q = 0.5003270373238773;
        const double K = std::tan (pi * f0 / fs);
        const double a0 = 1.0 + K / Q + K * K;
        hp.b0 = 1.0; hp.b1 = -2.0; hp.b2 = 1.0;
        hp.a1 = 2.0 * (K * K - 1.0) / a0;
        hp.a2 = (1.0 - K / Q + K * K) / a0;
    }
}

struct GateHistogram
{
    static constexpr double kLo = -70.0, kStep = 0.02;
    static constexpr int kBins = 4000;
    std::vector<uint32_t> count;
    std::vector<double> power;
    uint64_t total = 0;
    double totalPower = 0.0;

    void allocate() { count.assign (kBins, 0u); power.assign (kBins, 0.0); total = 0; totalPower = 0.0; }
    void clear() { std::fill (count.begin(), count.end(), 0u); std::fill (power.begin(), power.end(), 0.0); total = 0; totalPower = 0.0; }
    void add (double p)
    {
        const double l = lufsFromPower (p);
        if (! (l > kLo)) return;
        int b = (int) ((l - kLo) / kStep);
        b = std::min (std::max (b, 0), kBins - 1);
        ++count[(size_t) b]; power[(size_t) b] += p;
        ++total; totalPower += p;
    }
    static double centre (int b) { return kLo + (b + 0.5) * kStep; }
    static int firstBinAbove (double gate)
    {
        if (gate < kLo) return 0;
        const int b = (int) std::floor ((gate - kLo) / kStep);
        if (b >= kBins) return kBins;
        return centre (b) > gate ? b : b + 1;
    }
    double integrated (double relLU) const
    {
        if (total == 0) return kNoLoudness;
        const double gate = lufsFromPower (totalPower / (double) total) + relLU;
        uint64_t n = 0; double s = 0.0;
        for (int b = firstBinAbove (gate); b < kBins; ++b) { n += count[(size_t) b]; s += power[(size_t) b]; }
        return n ? lufsFromPower (s / (double) n) : kNoLoudness;
    }
    double range() const
    {
        if (total == 0) return 0.0;
        const double gate = lufsFromPower (totalPower / (double) total) - 20.0;
        const int b0 = firstBinAbove (gate);
        uint64_t n = 0;
        for (int b = b0; b < kBins; ++b) n += count[(size_t) b];
        if (n < 2) return 0.0;
        const uint64_t k10 = (uint64_t) std::llround (0.10 * (double) (n - 1));
        const uint64_t k95 = (uint64_t) std::llround (0.95 * (double) (n - 1));
        double lo = 0.0, hi = 0.0; bool gotLo = false;
        uint64_t cum = 0;
        for (int b = b0; b < kBins; ++b)
        {
            cum += count[(size_t) b];
            if (! gotLo && cum > k10) { lo = centre (b); gotLo = true; }
            if (cum > k95) { hi = centre (b); break; }
        }
        return std::max (0.0, hi - lo);
    }
};

// K-weighted loudness: 10 ms sub-blocks; momentary = last 40, short-term = last 300.
class Analyzer
{
public:
    static constexpr int kRing = 300;

    void prepare (double fs, int nCh, const float* weights, bool withLra)
    {
        numCh = nCh;
        subLen = std::max (1, (int) std::lround (fs * 0.01));
        kWeighting (fs, shelf, hp);
        w.assign ((size_t) nCh, 1.0);
        for (int c = 0; c < nCh; ++c) w[(size_t) c] = weights[c];
        state.assign ((size_t) nCh * 4, 0.0);
        acc.assign ((size_t) nCh, 0.0);
        ring.assign (kRing, 0.0);
        hist.allocate();
        lraOn = withLra;
        if (lraOn) stHist.allocate();
        resetAll();
    }
    void resetAll()
    {
        std::fill (state.begin(), state.end(), 0.0);
        std::fill (acc.begin(), acc.end(), 0.0);
        std::fill (ring.begin(), ring.end(), 0.0);
        ringPos = 0; filled = 0; pos = 0; momPow = 0.0; stPow = 0.0;
        clearStats();
    }
    void clearStats()
    {
        hist.clear();
        if (lraOn) stHist.clear();
        subsSinceClear = 0; integ = kNoLoudness; lra = 0.0;
    }
    int process (const float* const* x, int offset, int n)
    {
        int done = 0;
        while (n > 0)
        {
            const int k = std::min (n, subLen - pos);
            for (int c = 0; c < numCh; ++c)
            {
                if (w[(size_t) c] == 0.0) continue;
                const float* src = x[c] + offset;
                double* st = &state[(size_t) c * 4];
                double z1 = st[0], z2 = st[1], q1 = st[2], q2 = st[3], a = acc[(size_t) c];
                const dsp::BQ s = shelf, h = hp;
                for (int i = 0; i < k; ++i)
                {
                    const double in = src[i];
                    const double y = s.b0 * in + z1;
                    z1 = s.b1 * in - s.a1 * y + z2;
                    z2 = s.b2 * in - s.a2 * y;
                    const double o = h.b0 * y + q1;
                    q1 = h.b1 * y - h.a1 * o + q2;
                    q2 = h.b2 * y - h.a2 * o;
                    a += o * o;
                }
                st[0] = dsp::flushTiny (z1); st[1] = dsp::flushTiny (z2); st[2] = dsp::flushTiny (q1); st[3] = dsp::flushTiny (q2);
                acc[(size_t) c] = a;
            }
            pos += k; offset += k; n -= k;
            if (pos == subLen) { finishSub(); pos = 0; ++done; }
        }
        return done;
    }
    double momentaryPower() const { return momPow; }
    double shortTermPower() const { return stPow; }
    double integratedLufs() const { return integ; }
    double lraLU() const { return lra; }
    uint64_t subs() const { return subsSinceClear; }

private:
    double windowSum (int k) const
    {
        double s = 0.0; int p = ringPos;
        for (int i = 0; i < k; ++i) { p = (p == 0 ? kRing : p) - 1; s += ring[(size_t) p]; }
        return s;
    }
    void finishSub()
    {
        double e = 0.0;
        for (int c = 0; c < numCh; ++c) { e += w[(size_t) c] * acc[(size_t) c]; acc[(size_t) c] = 0.0; }
        if (! std::isfinite (e)) { e = 0.0; std::fill (state.begin(), state.end(), 0.0); }
        ring[(size_t) ringPos] = e;
        ringPos = (ringPos + 1) % kRing;
        if (filled < kRing) ++filled;
        ++subsSinceClear;
        const int m = std::min (40, filled), s = std::min (300, filled);
        const double sum40 = windowSum (m);
        momPow = sum40 / ((double) m * subLen);
        stPow = windowSum (s) / ((double) s * subLen);
        if (subsSinceClear >= 40 && (subsSinceClear - 40) % 10 == 0) { hist.add (sum40 / (40.0 * subLen)); integ = hist.integrated (-10.0); }
        if (lraOn && subsSinceClear >= 300 && (subsSinceClear - 300) % 10 == 0) { stHist.add (stPow); lra = stHist.range(); }
    }

    int numCh = 0, subLen = 480, pos = 0;
    dsp::BQ shelf, hp;
    std::vector<double> w, state, acc, ring;
    int ringPos = 0, filled = 0;
    uint64_t subsSinceClear = 0;
    double momPow = 0.0, stPow = 0.0, integ = kNoLoudness, lra = 0.0;
    GateHistogram hist, stHist;
    bool lraOn = false;
};

// BS.1770-4 Annex 2 true-peak detector (4x, 48-tap polyphase FIR).
class TruePeak
{
public:
    static constexpr int kTaps = 12;
    static constexpr int kDelay = 6;
    void prepare (int nCh) { numCh = nCh; hist.assign ((size_t) nCh * 2 * kTaps, 0.0f); pos.assign ((size_t) nCh, 0); }
    void reset() { std::fill (hist.begin(), hist.end(), 0.0f); std::fill (pos.begin(), pos.end(), 0); }
    inline float push (int c, float x)
    {
        static constexpr float h[4][kTaps] = {
            {  0.0017089843750f,  0.0109863281250f, -0.0196533203125f,  0.0332031250000f, -0.0594482421875f,  0.1373291015625f,
               0.9721679687500f, -0.1022949218750f,  0.0476074218750f, -0.0266113281250f,  0.0148925781250f, -0.0083007812500f },
            { -0.0291748046875f,  0.0292968750000f, -0.0517578125000f,  0.0891113281250f, -0.1665039062500f,  0.4650878906250f,
               0.7797851562500f, -0.2003173828125f,  0.1015625000000f, -0.0582275390625f,  0.0330810546875f, -0.0189208984375f },
            { -0.0189208984375f,  0.0330810546875f, -0.0582275390625f,  0.1015625000000f, -0.2003173828125f,  0.7797851562500f,
               0.4650878906250f, -0.1665039062500f,  0.0891113281250f, -0.0517578125000f,  0.0292968750000f, -0.0291748046875f },
            { -0.0083007812500f,  0.0148925781250f, -0.0266113281250f,  0.0476074218750f, -0.1022949218750f,  0.9721679687500f,
               0.1373291015625f, -0.0594482421875f,  0.0332031250000f, -0.0196533203125f,  0.0109863281250f,  0.0017089843750f },
        };
        float* b = &hist[(size_t) c * 2 * kTaps];
        int p = pos[(size_t) c];
        b[p] = x; b[p + kTaps] = x;
        p = (p + 1 == kTaps) ? 0 : p + 1;
        pos[(size_t) c] = p;
        const float* wv = b + p;
        static const Transposed t (h);
        float y[4] = { 0, 0, 0, 0 };
        for (int m = 0; m < kTaps; ++m)
        {
            const float v = wv[m];
            for (int q = 0; q < 4; ++q) y[q] += t.h[m][q] * v;
        }
        const float pk = std::max (std::max (std::fabs (y[0]), std::fabs (y[1])), std::max (std::fabs (y[2]), std::fabs (y[3])));
        return std::max (pk, std::max (std::fabs (wv[5]), std::fabs (wv[6])));
    }
private:
    struct Transposed { float h[kTaps][4]; explicit Transposed (const float (&s)[4][kTaps]) { for (int m = 0; m < kTaps; ++m) for (int q = 0; q < 4; ++q) h[m][q] = s[q][m]; } };
    int numCh = 0;
    std::vector<float> hist;
    std::vector<int> pos;
};

// BS.1770 channel weights for a layout (LFE 0, surrounds 1.41)
inline void loudnessWeights (const Layout& l, float* w)
{
    for (int c = 0; c < kMaxCh; ++c) w[c] = 1.0f;
    if (l.nCh == 6 || l.nCh == 8) { w[chLFE] = 0.0f; for (int c = chLs; c < l.nCh; ++c) w[c] = 1.41f; }
}
} // namespace lm

// ---- spectral bands -------------------------------------------------------------------------
enum Band : int { bRumble = 0, bSub, bBass, bMud, bBoxy, bMid, bHarsh, bSibilance, bBrilliance, bAir, kNumBands };
inline constexpr float kBandEdges[kNumBands + 1] = { 15, 35, 80, 150, 400, 800, 2000, 5000, 9000, 14000, 20000 };
inline constexpr const char* kBandNames[kNumBands] = { "Rumble", "Sub", "Bass", "Mud", "Box", "Mids", "Harsh", "Sibilance", "Brilliance", "Air" };
// Target curve: dB relative to pink noise (pink = 0 everywhere). A gentle "mix" curve: a little
// fuller in the bass, falling about 1.5 dB per octave above 1 kHz, little below 30 Hz.
inline constexpr float kTargetDb[kNumBands] = { -4.0f, 0.0f, 0.5f, 0.5f, 0.0f, -0.5f, -2.5f, -4.0f, -5.5f, -6.5f };
inline float bandCentreHz (int b) { return std::sqrt (kBandEdges[b] * kBandEdges[b + 1]); }

// ---- what one tap reports -------------------------------------------------------------------
struct TapAnalysis
{
    bool valid = false;               // >= 3 s of non-silent audio since the last reset
    float activeSeconds = 0.0f;
    // loudness
    float momentary = kSilenceDb, shortTerm = kSilenceDb, integrated = kSilenceDb, lra = 0.0f;
    float truePeakDb = kSilenceDb;    // held 2 s then falling 20 dB/s (pre tap: sample peak)
    float maxTruePeakDb = kSilenceDb; // since reset
    float samplePeakDb = kSilenceDb, maxSamplePeakDb = kSilenceDb;
    float crestDb = 0.0f;             // held sample peak vs RMS of the loudest main channel
    // spectrum (main channels, LFE excluded)
    float bandDb[kNumBands] = {};     // level vs pink, normalised (median of bands 1..8 = target), for drawing
    float bandDevDb[kNumBands] = {};  // deviation from the target curve (+ = too much); centre left out while dialogueActive
    float target[kNumBands] = { -4.0f, 0.0f, 0.5f, 0.5f, 0.0f, -0.5f, -2.5f, -4.0f, -5.5f, -6.5f }; // the curve bandDevDb is measured against (the context's)
    float groupBandDevDb[kNumGroups][kNumBands] = {};
    float groupBandShare[kNumGroups][kNumBands] = {}; // share of the band's energy, 0..1
    // image
    float frontCorr = 1.0f, frontLowCorr = 1.0f; // L/R correlation, full band and below 150 Hz
    float frontWidthPct = 0.0f;       // side/mid amplitude ratio x100 (100 = uncorrelated)
    float frontMonoDb = 0.0f;         // (L+R)/2 vs the average of L and R: 0 same, -3 uncorrelated, very low = cancels
    float sideCorr = 1.0f, rearCorr = 1.0f;
    float foldStereoDb = 0.0f;        // 5.1/7.1 -> Lo/Ro (ITU, LFE dropped) vs the uncorrelated sum; < 0 = cancelling
    float foldMonoDb = 0.0f;          // -> mono (stereo: (L+R)*0.707), same measure; 0 for mono input
    int foldStereoPairA = -1, foldStereoPairB = -1; // the pair that cancels most in the stereo fold
    int foldMonoPairA = -1, foldMonoPairB = -1;
    float foldStereoPairDb = 0.0f, foldMonoPairDb = 0.0f; // what the worst pair keeps of its own two channels' sum (dB; < 0 = they cancel)
    float channelRmsDb[kMaxCh];
    // faults
    float dcDb = kSilenceDb; int dcChannel = -1;
    float flatTopsPerSec = 0.0f;      // runs of 3+ identical samples (|x| > 0.05): clipped before this point
    float oversPerSec = 0.0f;         // 10 ms blocks with a true (or sample) peak above 0 dBFS, per second
    // LFE and dialogue
    float lfeRmsDb = kSilenceDb, lfeVsMainsDb = 0.0f, lfeHighDb = kSilenceDb, lfePeakDb = kSilenceDb;
    bool dialogueActive = false;
    float dialogueDb = 0.0f;          // centre speech band (0.8-5 kHz) vs all other mains, dB
    float centreSpeechDb = kSilenceDb;

    TapAnalysis() { for (auto& v : channelRmsDb) v = kSilenceDb; }
};

class TapAnalyzer
{
public:
    // the curve the band deviations are measured against (audio thread; takes effect at the next fill)
    void setTarget (const float* curve) { for (int b = 0; b < kNumBands; ++b) tgt[b] = curve[b]; }
    void prepare (double sampleRate, const Layout& lay, bool withTruePeak)
    {
        fs = sampleRate; L = lay; tpOn = withTruePeak;
        subLen = std::max (1, (int) std::lround (fs * 0.01));
        float wts[kMaxCh]; lm::loudnessWeights (L, wts);
        loud.prepare (fs, L.nCh, wts, true);
        tp.prepare (L.nCh);
        // band filters
        for (int b = 0; b < kNumBands; ++b)
        {
            const double f1 = kBandEdges[b], f2 = kBandEdges[b + 1];
            if (b == bAir) band[b] = dsp::highpass (fs, f1, 0.7071);
            else { const double fc = std::sqrt (f1 * f2); band[b] = dsp::bandpass (fs, fc, std::max (0.6, fc / (f2 - f1))); }
        }
        for (int b = 0; b < kNumBands; ++b) { cb0[b] = band[b].b0; cb1[b] = band[b].b1; cb2[b] = band[b].b2; ca1[b] = band[b].a1; ca2[b] = band[b].a2; }
        // pink calibration: integral of |H|^2 over ln f
        double tot = 0.0;
        for (int b = 0; b < kNumBands; ++b)
        {
            double s = 0.0;
            const double lo = std::log (10.0), hi = std::log (std::min (20000.0, 0.45 * fs));
            const int N = 600;
            for (int k = 0; k < N; ++k)
            {
                const double f = std::exp (lo + (hi - lo) * (k + 0.5) / N);
                s += dsp::magSq (band[b], fs, f) * (hi - lo) / N;
            }
            pinkRef[b] = s; tot += s;
        }
        for (int b = 0; b < kNumBands; ++b) pinkRefDb[b] = 10.0 * std::log10 (pinkRef[b] / tot);
        lowLp = dsp::lowpass (fs, 150.0, 0.7071);
        lfeHp = dsp::highpass (fs, 200.0, 0.7071);
        const double sub = 0.01;
        aBand = 1.0 - std::exp (-sub / 2.5);
        aCov = 1.0 - std::exp (-sub / 1.5);
        aRate = 1.0 - std::exp (-sub / 5.0);
        aDc = 1.0 - std::exp (-1.0 / (2.0 * fs));
        holdSubs = 200; fallPerSub = std::pow (10.0, -20.0 * sub / 20.0);
        reset();
    }

    void reset()
    {
        loud.resetAll(); tp.reset();
        std::memset (bz1, 0, sizeof bz1); std::memset (bz2, 0, sizeof bz2);
        for (auto& s : lowS) s.reset();
        lfeS.reset();
        std::memset (accBand, 0, sizeof accBand); std::memset (accCov, 0, sizeof accCov); std::memset (accLow, 0, sizeof accLow);
        accLfe = accLfeHigh = 0.0;
        std::memset (dc1, 0, sizeof dc1); std::memset (dc2, 0, sizeof dc2);
        std::memset (prevAbs, 0, sizeof prevAbs); std::memset (runLen, 0, sizeof runLen);
        pos = 0; subFlat = 0; subPk = 0.0f; subTp = 0.0f; subLfePk = 0.0f;
        clearStats();
    }

    // clears the slow statistics (spectrum, covariance, counters, maxima, integrated)
    void clearStats()
    {
        loud.clearStats();
        std::memset (sBand, 0, sizeof sBand); std::memset (sCov, 0, sizeof sCov); std::memset (sLow, 0, sizeof sLow);
        sLfe = sLfeHigh = 0.0; primed = false;
        flatRate = 0.0; overRate = 0.0; activeSubs = 0;
        pkHold = 0.0; pkHoldCnt = 0; tpHold = 0.0; tpHoldCnt = 0; lfePkHold = 0.0; lfePkCnt = 0;
        maxPk = 0.0; maxTp = 0.0;
    }

    void process (const float* const* x, int n)
    {
        loud.process (x, 0, n);
        int off = 0;
        while (off < n)
        {
            const int k = std::min (n - off, subLen - pos);
            run (x, off, k);
            pos += k; off += k;
            if (pos == subLen) { finishSub(); pos = 0; }
        }
    }

    void fill (TapAnalysis& a) const
    {
        a = TapAnalysis{};
        a.activeSeconds = (float) (activeSubs * 0.01);
        a.valid = a.activeSeconds >= 3.0f;
        a.momentary = lm::toDisplay (lm::lufsFromPower (loud.momentaryPower()));
        a.shortTerm = lm::toDisplay (lm::lufsFromPower (loud.shortTermPower()));
        a.integrated = lm::toDisplay (loud.integratedLufs());
        a.lra = (float) loud.lraLU();
        a.samplePeakDb = dsp::lin2db (pkHold); a.maxSamplePeakDb = dsp::lin2db (maxPk);
        a.truePeakDb = tpOn ? dsp::lin2db (tpHold) : a.samplePeakDb;
        a.maxTruePeakDb = tpOn ? dsp::lin2db (maxTp) : a.maxSamplePeakDb;
        a.flatTopsPerSec = (float) flatRate;
        a.oversPerSec = (float) overRate;

        // channel RMS, crest
        double maxDiag = 0.0;
        for (int c = 0; c < L.nCh; ++c)
        {
            const double p = L.isLfe[c] ? sLfe : sCov[c][c];
            a.channelRmsDb[c] = dsp::pow2db (p);
            if (! L.isLfe[c]) maxDiag = std::max (maxDiag, p);
        }
        a.crestDb = (maxDiag > 1.0e-12 && pkHold > 0.0) ? (float) (20.0 * std::log10 (pkHold) - 10.0 * std::log10 (maxDiag)) : 0.0f;

        // dialogue proxy (first: while the centre carries speech the balance below leaves it out)
        if (L.centre >= 0)
        {
            const double pc = sBand[gCentre][bMid] + sBand[gCentre][bHarsh];
            double po = 0.0, ctot = 0.0;
            for (int g : { gFront, gSides, gRears }) po += sBand[g][bMid] + sBand[g][bHarsh];
            for (int b = 0; b < kNumBands; ++b) ctot += sBand[gCentre][b];
            a.centreSpeechDb = dsp::pow2db (pc);
            a.dialogueActive = a.centreSpeechDb > -60.0f && ctot > 1.0e-14 && pc / ctot > 0.2;
            a.dialogueDb = (float) std::min (40.0, std::max (-40.0, 10.0 * std::log10 ((pc + 1.0e-14) / (po + 1.0e-14))));
        }

        // spectrum (the bed: the centre is left out of the total while it carries dialogue)
        double tot = 0.0, bandTot[kNumBands] = {}, groupTot[kNumGroups] = {};
        for (int g = 0; g < kNumGroups; ++g)
            for (int b = 0; b < kNumBands; ++b)
            {
                groupTot[g] += sBand[g][b];
                if (! (g == gCentre && a.dialogueActive)) bandTot[b] += sBand[g][b];
            }
        for (int b = 0; b < kNumBands; ++b) tot += bandTot[b];
        if (tot > 1.0e-14)
        {
            float raw[kNumBands];
            for (int b = 0; b < kNumBands; ++b)
                raw[b] = (float) (10.0 * std::log10 ((bandTot[b] + 1.0e-20) / tot) - pinkRefDb[b]) - tgt[b];
            const float ref = medianMid (raw);
            for (int b = 0; b < kNumBands; ++b) { a.bandDevDb[b] = raw[b] - ref; a.bandDb[b] = a.bandDevDb[b] + tgt[b]; a.target[b] = tgt[b]; }
            for (int g = 0; g < kNumGroups; ++g)
            {
                if (groupTot[g] < 1.0e-14 || g == gLfe) continue;
                float gr[kNumBands];
                for (int b = 0; b < kNumBands; ++b)
                    gr[b] = (float) (10.0 * std::log10 ((sBand[g][b] + 1.0e-20) / groupTot[g]) - pinkRefDb[b]) - tgt[b];
                const float gref = medianMid (gr);
                for (int b = 0; b < kNumBands; ++b)
                {
                    a.groupBandDevDb[g][b] = gr[b] - gref;
                    a.groupBandShare[g][b] = bandTot[b] > 1.0e-20 ? (float) (sBand[g][b] / bandTot[b]) : 0.0f;
                }
            }
        }

        // image
        auto corr = [this] (int i, int j) -> float
        {
            if (i < 0 || j < 0) return 1.0f;
            const double d = std::sqrt (sCov[i][i] * sCov[j][j]);
            return d > 1.0e-14 ? (float) (sCov[i][j] / d) : 1.0f;
        };
        if (L.nCh >= 2)
        {
            const double s00 = sCov[0][0], s11 = sCov[1][1], s01 = sCov[0][1];
            a.frontCorr = corr (0, 1);
            const double dl = std::sqrt (sLow[0] * sLow[1]);
            a.frontLowCorr = dl > 1.0e-14 ? (float) (sLow[2] / dl) : 1.0f;
            const double pm = s00 + s11 + 2 * s01, ps = s00 + s11 - 2 * s01;
            a.frontWidthPct = pm > 1.0e-14 ? (float) std::min (999.0, 100.0 * std::sqrt (std::max (0.0, ps) / pm)) : (ps > 1.0e-14 ? 999.0f : 0.0f);
            a.frontMonoDb = (s00 + s11) > 1.0e-14 ? std::max (-60.0f, dsp::pow2db (std::max (1.0e-12 * (s00 + s11), pm) / (2.0 * (s00 + s11)))) : 0.0f;
        }
        a.sideCorr = corr (L.pair[1][0], L.pair[1][1]);
        a.rearCorr = corr (L.pair[2][0], L.pair[2][1]);
        fold (a);

        // DC
        double dcMax = 0.0;
        for (int c = 0; c < L.nCh; ++c) if (std::fabs (dc2[c]) > dcMax) { dcMax = std::fabs (dc2[c]); a.dcChannel = c; }
        a.dcDb = dsp::lin2db (dcMax);

        // LFE
        if (L.lfe >= 0)
        {
            a.lfeRmsDb = dsp::pow2db (sLfe);
            double mainsLow = 0.0;
            for (int g = 0; g < kNumGroups; ++g) for (int b = bRumble; b <= bBass; ++b) mainsLow += sBand[g][b];
            a.lfeVsMainsDb = sLfe > 1.0e-12 ? (float) (10.0 * std::log10 (sLfe / std::max (mainsLow, 1.0e-10))) : -60.0f;
            a.lfeVsMainsDb = std::min (60.0f, std::max (-60.0f, a.lfeVsMainsDb));
            a.lfeHighDb = sLfe > 1.0e-12 ? std::max (-80.0f, dsp::pow2db (sLfeHigh / sLfe)) : -80.0f;
            a.lfePeakDb = dsp::lin2db (lfePkHold);
        }
    }

    double shortTermLufs() const { return lm::lufsFromPower (loud.shortTermPower()); }
    double momentaryLufs() const { return lm::lufsFromPower (loud.momentaryPower()); }
    double integratedLufs() const { return loud.integratedLufs(); }
    double lraLU() const { return loud.lraLU(); }
    double maxTruePeak() const { return maxTp; }
    bool primedStats() const { return primed; }

private:
    static float medianMid (const float* v)
    {
        float t[8];
        for (int i = 0; i < 8; ++i) t[i] = v[i + 1];
        std::sort (t, t + 8);
        return 0.5f * (t[3] + t[4]);
    }

    void fold (TapAnalysis& a) const
    {
        if (L.nCh < 2) return;
        const double h = 0.70710678118654752;
        double wLo[kMaxCh] = {}, wRo[kMaxCh] = {};
        if (L.nCh == 6 || L.nCh == 8)
        {
            wLo[chL] = 1; wLo[chC] = h; wLo[chLs] = h;
            wRo[chR] = 1; wRo[chC] = h; wRo[chRs] = h;
            if (L.nCh == 8) { wLo[chLsr] = h; wRo[chRsr] = h; }
            evalFold (wLo, wRo, 2, a.foldStereoDb, a.foldStereoPairA, a.foldStereoPairB, a.foldStereoPairDb);
        }
        else { wLo[chL] = 1; wRo[chR] = 1; }
        double wM[kMaxCh];
        for (int c = 0; c < kMaxCh; ++c) wM[c] = h * (wLo[c] + wRo[c]);
        evalFold (wM, nullptr, 1, a.foldMonoDb, a.foldMonoPairA, a.foldMonoPairB, a.foldMonoPairDb);
    }

    void evalFold (const double* w0, const double* w1, int nOut, float& db, int& pa, int& pb, float& pairDb) const
    {
        pairDb = 0.0f;
        double P = 0.0, Pexp = 0.0, worst = 0.0;
        pa = pb = -1;
        for (int o = 0; o < nOut; ++o)
        {
            const double* w = o == 0 ? w0 : w1;
            for (int i = 0; i < L.nCh; ++i) { if (L.isLfe[i]) continue; Pexp += w[i] * w[i] * sCov[i][i]; P += w[i] * w[i] * sCov[i][i]; }
        }
        for (int i = 0; i < L.nCh; ++i)
            for (int j = i + 1; j < L.nCh; ++j)
            {
                if (L.isLfe[i] || L.isLfe[j]) continue;
                double t = 0.0;
                for (int o = 0; o < nOut; ++o) { const double* w = o == 0 ? w0 : w1; t += 2.0 * w[i] * w[j] * sCov[i][j]; }
                P += t;
                if (t < worst) { worst = t; pa = i; pb = j; }
            }
        if (Pexp < 1.0e-14) { db = 0.0f; pa = pb = -1; return; }
        db = std::max (-60.0f, dsp::pow2db (std::max (P, 1.0e-6 * Pexp) / Pexp));
        if (worst > -0.05 * Pexp) { pa = pb = -1; return; } // nothing meaningful cancels
        double own = 0.0;
        for (int o = 0; o < nOut; ++o) { const double* w = o == 0 ? w0 : w1; own += w[pa] * w[pa] * sCov[pa][pa] + w[pb] * w[pb] * sCov[pb][pb]; }
        if (own > 1.0e-14) pairDb = std::max (-60.0f, dsp::pow2db (std::max (1.0e-6 * own, own + worst) / own));
    }

    void run (const float* const* x, int off, int k)
    {
        // per channel: bands, DC, peaks, flat tops, true peak
        for (int c = 0; c < L.nCh; ++c)
        {
            const float* s = x[c] + off;
            double d1 = dc1[c], d2 = dc2[c];
            float prev = prevAbs[c]; int rl = runLen[c];
            float pk = 0.0f;
            for (int i = 0; i < k; ++i)
            {
                const float v = s[i];
                const float av = std::fabs (v);
                pk = std::max (pk, av);
                d1 += (v - d1) * aDc; d2 += (d1 - d2) * aDc;
                if (av > 0.05f && av == prev) { if (++rl == 2) ++subFlat; } else rl = 0;
                prev = av;
            }
            dc1[c] = dsp::flushTiny (d1); dc2[c] = dsp::flushTiny (d2); prevAbs[c] = prev; runLen[c] = rl;
            if (tpOn) { float t = subTp; for (int i = 0; i < k; ++i) t = std::max (t, tp.push (c, s[i])); subTp = t; }
            if (L.isLfe[c])
            {
                subLfePk = std::max (subLfePk, pk);
                double e = 0.0, eh = 0.0;
                for (int i = 0; i < k; ++i) { const double v = s[i]; e += v * v; const double hv = lfeS.tick (lfeHp, v); eh += hv * hv; }
                lfeS.flush();
                accLfe += e; accLfeHigh += eh;
                continue;
            }
            subPk = std::max (subPk, pk);
            const int g = L.group[c];
            // all bands of one sample side by side (independent lanes: vectorises)
            double z1[kNumBands], z2[kNumBands], e[kNumBands] = {};
            for (int b = 0; b < kNumBands; ++b) { z1[b] = bz1[c][b]; z2[b] = bz2[c][b]; }
            for (int i = 0; i < k; ++i)
            {
                const double xin = s[i];
                for (int b = 0; b < kNumBands; ++b)
                {
                    const double y = cb0[b] * xin + z1[b];
                    z1[b] = cb1[b] * xin - ca1[b] * y + z2[b];
                    z2[b] = cb2[b] * xin - ca2[b] * y;
                    e[b] += y * y;
                }
            }
            for (int b = 0; b < kNumBands; ++b) { bz1[c][b] = dsp::flushTiny (z1[b]); bz2[c][b] = dsp::flushTiny (z2[b]); accBand[g][b] += e[b]; }
        }
        // covariance of the mains
        for (int ii = 0; ii < L.nMain; ++ii)
        {
            const int i = L.mains[ii];
            const float* xi = x[i] + off;
            for (int jj = ii; jj < L.nMain; ++jj)
            {
                const int j = L.mains[jj];
                const float* xj = x[j] + off;
                double s = 0.0;
                for (int t = 0; t < k; ++t) s += (double) xi[t] * xj[t];
                accCov[i][j] += s;
            }
        }
        if (L.nCh >= 2)
        {
            double a0 = 0, a1 = 0, a2 = 0;
            for (int t = 0; t < k; ++t)
            {
                const double l = lowS[0].tick (lowLp, x[0][off + t]), r = lowS[1].tick (lowLp, x[1][off + t]);
                a0 += l * l; a1 += r * r; a2 += l * r;
            }
            lowS[0].flush(); lowS[1].flush();
            accLow[0] += a0; accLow[1] += a1; accLow[2] += a2;
        }
    }

    void finishSub()
    {
        const double inv = 1.0 / subLen;
        double tot = 0.0;
        for (int i = 0; i < L.nMain; ++i) tot += accCov[L.mains[i]][L.mains[i]] * inv;
        if (L.lfe >= 0) tot += accLfe * inv;
        bool finite = std::isfinite (tot);
        if (! finite)
        {
            std::memset (bz1, 0, sizeof bz1); std::memset (bz2, 0, sizeof bz2);
            for (auto& s : lowS) s.reset();
            lfeS.reset();
        }
        const bool active = finite && tot > 1.0e-7; // about -70 dBFS
        if (active)
        {
            ++activeSubs;
            const double ab = primed ? aBand : 1.0, ac = primed ? aCov : 1.0;
            for (int g = 0; g < kNumGroups; ++g) for (int b = 0; b < kNumBands; ++b) sBand[g][b] += (accBand[g][b] * inv - sBand[g][b]) * ab;
            for (int i = 0; i < L.nCh; ++i) for (int j = i; j < L.nCh; ++j) { sCov[i][j] += (accCov[i][j] * inv - sCov[i][j]) * ac; sCov[j][i] = sCov[i][j]; }
            for (int t = 0; t < 3; ++t) sLow[t] += (accLow[t] * inv - sLow[t]) * ac;
            sLfe += (accLfe * inv - sLfe) * ac; sLfeHigh += (accLfeHigh * inv - sLfeHigh) * ac;
            primed = true;
        }
        std::memset (accBand, 0, sizeof accBand); std::memset (accCov, 0, sizeof accCov); std::memset (accLow, 0, sizeof accLow);
        accLfe = accLfeHigh = 0.0;

        if (! finite) { subPk = subTp = subLfePk = 0.0f; subFlat = 0; return; }
        flatRate += ((double) subFlat * 100.0 - flatRate) * aRate;
        const bool over = (tpOn ? subTp : subPk) > 1.0f;
        overRate += ((over ? 100.0 : 0.0) - overRate) * aRate;
        if (flatRate < 1.0e-6) flatRate = 0.0;
        if (overRate < 1.0e-6) overRate = 0.0;
        hold (pkHold, pkHoldCnt, subPk);
        hold (tpHold, tpHoldCnt, tpOn ? subTp : subPk);
        hold (lfePkHold, lfePkCnt, subLfePk);
        maxPk = std::max (maxPk, (double) subPk);
        maxTp = std::max (maxTp, (double) (tpOn ? subTp : subPk));
        subPk = subTp = subLfePk = 0.0f; subFlat = 0;
    }

    void hold (double& h, int& cnt, float v) const
    {
        if (v >= h) { h = v; cnt = holdSubs; }
        else if (cnt > 0) --cnt;
        else { h *= fallPerSub; if (h < 1.0e-7) h = 0.0; }
    }

    double fs = 48000.0;
    Layout L;
    bool tpOn = false;
    int subLen = 480, pos = 0;
    lm::Analyzer loud;
    lm::TruePeak tp;
    dsp::BQ band[kNumBands], lowLp, lfeHp;
    dsp::BQS lowS[2], lfeS;
    double cb0[kNumBands] = {}, cb1[kNumBands] = {}, cb2[kNumBands] = {}, ca1[kNumBands] = {}, ca2[kNumBands] = {};
    double bz1[kMaxCh][kNumBands] = {}, bz2[kMaxCh][kNumBands] = {};
    double pinkRef[kNumBands] = {}, pinkRefDb[kNumBands] = {};
    float tgt[kNumBands] = { -4.0f, 0.0f, 0.5f, 0.5f, 0.0f, -0.5f, -2.5f, -4.0f, -5.5f, -6.5f };
    double aBand = 0.004, aCov = 0.007, aRate = 0.002, aDc = 0.0001, fallPerSub = 0.977;
    int holdSubs = 200;
    // accumulators (one 10 ms sub-block) and smoothed statistics
    double accBand[kNumGroups][kNumBands] = {}, accCov[kMaxCh][kMaxCh] = {}, accLow[3] = {}, accLfe = 0, accLfeHigh = 0;
    double sBand[kNumGroups][kNumBands] = {}, sCov[kMaxCh][kMaxCh] = {}, sLow[3] = {}, sLfe = 0, sLfeHigh = 0;
    bool primed = false;
    double dc1[kMaxCh] = {}, dc2[kMaxCh] = {};
    float prevAbs[kMaxCh] = {}; int runLen[kMaxCh] = {};
    int subFlat = 0; float subPk = 0, subTp = 0, subLfePk = 0;
    double flatRate = 0, overRate = 0;
    uint64_t activeSubs = 0;
    double pkHold = 0, tpHold = 0, lfePkHold = 0, maxPk = 0, maxTp = 0;
    int pkHoldCnt = 0, tpHoldCnt = 0, lfePkCnt = 0;
};

// ---- what the engine reports besides the taps -----------------------------------------------
enum SpecState : int { kSpecOff = 0, kSpecListening, kSpecRiding, kSpecHolding };

struct SpecReport
{
    int state = kSpecOff;            // SpecState
    float target = -14.0f, ceiling = -1.0f, maxLra = 0.0f, tolerance = 1.0f;
    float riderGainDb = 0.0f;        // the rider's current gain
    float correctionDb = 0.0f;       // its slow trim that makes up for the limiter (part of riderGainDb)
    float limiterGrDb = 0.0f;        // limiter gain reduction now (<= 0, dB) and its 3 s average
    float avgLimiterGrDb = 0.0f;
    float lfeLimiterGrDb = 0.0f;
    float outLoudness = kSilenceDb;  // output short-term loudness averaged over ~10 s (what the rider steers)
    float outIntegrated = kSilenceDb, outLra = 0.0f, outMaxTpDb = kSilenceDb; // since reset meters
    float headroomNeededDb = 0.0f;   // > 0: the target cannot be met under the ceiling; this much more headroom is needed
    bool riderAtLimit = false;       // the rider is pinned at its range
    bool onTarget = false;           // |outLoudness - target| <= tolerance and max TP <= ceiling
};

struct Dynamics
{
    float glueGrDb[kNumGroups] = {}; // glue gain reduction per group (<= 0), deepest in the last 50 ms
    float duckDb = 0.0f;             // dialogue lift duck (<= 0)
    float macroCompDb = 0.0f;        // same-loudness compensation of the macros
    float punchDb = 0.0f;            // punch gain, highest in the last 50 ms
    float bypassMix = 0.0f;          // 0 = processing, 1 = bypassed
};

struct Analysis
{
    uint32_t serial = 0;             // increments every publish
    int numChannels = 2;
    double sampleRate = 48000.0;
    int latencySamples = 0;
    TapAnalysis pre, post;
    SpecReport spec;
    Dynamics dyn;
};

// Lock-free single-writer / single-reader triple buffer.
template <typename T>
class TripleBuffer
{
public:
    T& back() { return buf[backIdx]; }
    void publish() { backIdx = mid.exchange (backIdx | kNew, std::memory_order_acq_rel) & 3; }
    // reader: copies the newest published value into out; returns false if nothing new
    bool read (T& out)
    {
        bool fresh = false;
        if (mid.load (std::memory_order_acquire) & kNew)
        {
            frontIdx = mid.exchange (frontIdx, std::memory_order_acq_rel) & 3;
            fresh = true;
        }
        out = buf[frontIdx];
        return fresh;
    }
private:
    static constexpr int kNew = 4;
    T buf[3];
    std::atomic<int> mid { 1 };
    int backIdx = 0, frontIdx = 2;
};
} // namespace apo
