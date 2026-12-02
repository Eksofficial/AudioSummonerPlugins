#pragma once
// Loudmark engine: loudness meter + auto-matcher (ITU-R BS.1770-4 / EBU R128).
// Plain C++17, header-only, no JUCE. All memory is allocated in prepare();
// process() does not allocate or lock.
//
// Threading: process() runs on the audio thread. setSpec/setMode/startMeasure/
// stopMeasure/clearMeasure/readout may be called from any other thread: they
// only touch atomics; state changes they request are applied at the top of
// the next process() call. prepare()/reset() must not run concurrently with
// process().
//
// Signal path (all modes, constant latency = getLatencySamples()):
//   in -> [input analyzer: K-weighted loudness, for Match measurement / Ride]
//      -> pre-gain (Match: static gain, Ride: slow rider, Meter: exactly 1)
//      -> lookahead true-peak limiter (off in Meter mode and while measuring)
//      -> out -> [output analyzer: M, S, I, LRA, true peak -> readout()]
// Meter mode output is the input delayed by getLatencySamples(), bit-exact.

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

namespace loudmark
{
static constexpr float kSilenceDb = -120.0f;
static constexpr int kMaxChannels = 16;

struct Spec
{
    const char* name;
    float targetLufs;
    float ceilingDbtp;
    float toleranceLU;
};

enum SpecIndex { kSpecEbuR128 = 0, kSpecAtscA85, kSpecConsole, kSpecHandheld, kSpecStreaming, kSpecCustom,
                 // 1.2: more standards and targets, after Custom so saved sessions keep their choice
                 kSpecAppleMusic, kSpecPodcast, kSpecAes, kSpecNetflix, kSpecFilm, kSpecAribB32, kSpecAudiobook, kSpecVr, kSpecTrailer, kSpecQuietGame, kSpecLoudMaster, kSpecBroadcastNews, kNumSpecs };

inline constexpr Spec kSpecs[kNumSpecs] = {
    { "EBU R128",          -23.0f, -1.0f, 0.5f },
    { "ATSC A/85",         -24.0f, -2.0f, 2.0f },
    { "Console / TV game", -24.0f, -1.0f, 2.0f },
    { "Handheld / mobile", -16.0f, -1.0f, 2.0f },
    { "Streaming",         -14.0f, -1.0f, 1.0f },
    { "Custom",            -23.0f, -1.0f, 1.0f }, // defaults; values come from setSpec()
    { "Apple Music / Sound Check", -16.0f, -1.0f, 1.0f },
    { "Podcast / spoken word",     -16.0f, -1.0f, 1.0f },
    { "AES streaming (TD1004)",    -18.0f, -1.0f, 1.0f },
    { "Netflix (dialogue-gated)",  -27.0f, -2.0f, 2.0f },
    { "Film mix / dub stage",      -27.0f, -2.0f, 2.0f },
    { "ARIB TR-B32 (Japan TV)",    -24.0f, -1.0f, 1.0f },
    { "Audiobook (ACX approx.)",   -20.0f, -3.0f, 2.0f },
    { "VR / spatial (-18)",        -18.0f, -1.0f, 2.0f },
    { "Trailer / promo (-18)",     -18.0f, -1.0f, 1.0f },
    { "Quiet game (dynamic, -26)", -26.0f, -1.0f, 2.0f },
    { "Loud master (-9)",           -9.0f, -1.0f, 1.0f },
    { "Broadcast news (-24)",      -24.0f, -2.0f, 1.0f },
};

enum Mode { kModeMeter = 0, kModeMatch = 1, kModeRide = 2 };

struct Readout
{
    float momentary = kSilenceDb;     // LUFS, 400 ms window, updated every 10 ms
    float shortTerm = kSilenceDb;     // LUFS, 3 s window, updated every 10 ms
    float integrated = kSilenceDb;    // LUFS, gated (output), -120 until the first 400 ms block
    float lra = 0.0f;                 // LU (EBU Tech 3342), 0 until 3 s measured
    float truePeakDb = kSilenceDb;    // dBTP, current (peak hold falling 20 dB/s)
    float maxTruePeakDb = kSilenceDb; // dBTP, max since start/clear of the measurement
    float appliedGainDb = 0.0f;       // current pre-gain (Match static gain or Ride rider)
    float gainNeededDb = 0.0f;        // target - integrated(output); 0 while integrated is invalid
    bool pass = false;                // |I - target| <= tol and maxTP <= ceiling
    bool measuring = false;
    // extras
    float measuredLufs = kSilenceDb;  // input integrated: live while measuring, stored value after stop
    float limiterGrDb = 0.0f;         // limiter gain reduction in the last block (<= 0)
    float storedGainDb = 0.0f;        // static gain computed by stopMeasure()
};

namespace detail
{
static constexpr double kNoLoudness = -1.0e9;

inline double lufsFromPower (double p) { return p > 1.0e-30 ? -0.691 + 10.0 * std::log10 (p) : kNoLoudness; }
inline float toDisplay (double lufs) { return lufs < (double) kSilenceDb ? kSilenceDb : (float) lufs; }
inline float linToDb (double g) { return g > 1.0e-6 ? (float) (20.0 * std::log10 (g)) : kSilenceDb; }
inline double dbToLin (double db) { return std::pow (10.0, db / 20.0); }
inline double flushTiny (double v) { return std::fabs (v) < 1.0e-30 ? 0.0 : v; }

struct Biquad { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; };

// BS.1770 K-weighting for any sample rate (bilinear re-derivation of the
// 48 kHz coefficients; identical to them at 48 kHz).
inline void kWeighting (double fs, Biquad& shelf, Biquad& hp)
{
    const double pi = 3.14159265358979323846;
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

// Histogram of block loudness for gating: 0.02 LU bins from -70 to +10 LUFS
// (louder blocks land in the top bin with their exact power). Fixed memory
// for any measurement length.
struct GateHistogram
{
    static constexpr double kLo = -70.0, kStep = 0.02;
    static constexpr int kBins = 4000;
    std::vector<uint32_t> count;
    std::vector<double> power;
    uint64_t total = 0;
    double totalPower = 0.0;

    void allocate() { count.assign (kBins, 0u); power.assign (kBins, 0.0); total = 0; totalPower = 0.0; }
    void clear()
    {
        std::fill (count.begin(), count.end(), 0u);
        std::fill (power.begin(), power.end(), 0.0);
        total = 0; totalPower = 0.0;
    }
    void add (double p)
    {
        const double l = lufsFromPower (p);
        if (! (l > kLo)) return; // absolute gate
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
    // BS.1770-4 integrated loudness (relative gate relLU = -10)
    double integrated (double relLU) const
    {
        if (total == 0) return kNoLoudness;
        const double gate = lufsFromPower (totalPower / (double) total) + relLU;
        uint64_t n = 0; double s = 0.0;
        for (int b = firstBinAbove (gate); b < kBins; ++b) { n += count[(size_t) b]; s += power[(size_t) b]; }
        return n ? lufsFromPower (s / (double) n) : kNoLoudness;
    }
    // EBU Tech 3342 loudness range from short-term values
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

// K-weighted loudness analyzer: 10 ms sub-blocks; momentary = last 40,
// short-term = last 300; gating blocks (400 ms, 75 % overlap) every 10
// sub-blocks; short-term values for LRA every 10 sub-blocks (10 Hz).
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
        ringPos = 0; filled = 0; pos = 0;
        momPow = 0.0; stPow = 0.0;
        clearStats();
    }

    void clearStats()
    {
        hist.clear();
        if (lraOn) stHist.clear();
        subsSinceClear = 0;
        integ = kNoLoudness; lra = 0.0;
    }

    int samplesToSubEnd() const { return subLen - pos; }

    // Analyzes n samples starting at offset; returns the number of 10 ms
    // sub-blocks completed.
    int process (float* const* x, int offset, int n)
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
                const Biquad s = shelf, h = hp;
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
                st[0] = flushTiny (z1); st[1] = flushTiny (z2); st[2] = flushTiny (q1); st[3] = flushTiny (q2);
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

private:
    double windowSum (int k) const
    {
        double s = 0.0;
        int p = ringPos;
        for (int i = 0; i < k; ++i) { p = (p == 0 ? kRing : p) - 1; s += ring[(size_t) p]; }
        return s;
    }

    void finishSub()
    {
        double e = 0.0;
        for (int c = 0; c < numCh; ++c) { e += w[(size_t) c] * acc[(size_t) c]; acc[(size_t) c] = 0.0; }
        if (! std::isfinite (e)) { e = 0.0; std::fill (state.begin(), state.end(), 0.0); } // NaN/inf input guard
        ring[(size_t) ringPos] = e;
        ringPos = (ringPos + 1) % kRing;
        if (filled < kRing) ++filled;
        ++subsSinceClear;

        const int m = std::min (40, filled), s = std::min (300, filled);
        const double sum40 = windowSum (m);
        momPow = sum40 / ((double) m * subLen);
        stPow = windowSum (s) / ((double) s * subLen);

        if (subsSinceClear >= 40 && (subsSinceClear - 40) % 10 == 0)
        {
            hist.add (sum40 / (40.0 * subLen));
            integ = hist.integrated (-10.0);
        }
        if (lraOn && subsSinceClear >= 300 && (subsSinceClear - 300) % 10 == 0)
        {
            stHist.add (stPow);
            lra = stHist.range();
        }
    }

    int numCh = 0, subLen = 480, pos = 0;
    Biquad shelf, hp;
    std::vector<double> w, state, acc, ring;
    int ringPos = 0, filled = 0;
    uint64_t subsSinceClear = 0;
    double momPow = 0.0, stPow = 0.0, integ = kNoLoudness, lra = 0.0;
    GateHistogram hist, stHist;
    bool lraOn = false;
};

// 4x oversampled true-peak detector, BS.1770-4 Annex 2 (48-tap polyphase FIR,
// 12 taps per phase). push() returns the peak of the 4 interpolated points
// and the 2 surrounding samples, centred about 5.5 samples behind the newest.
class TruePeak
{
public:
    static constexpr int kTaps = 12;
    static constexpr int kDelay = 6; // samples the detection lags the input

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
        const float* wv = b + p; // wv[0] oldest .. wv[11] newest
        // The table is symmetric across phases (phase k reversed = phase 3-k),
        // so dotting the rows with oldest..newest gives the same 4 points.
        float y0 = 0, y1 = 0, y2 = 0, y3 = 0;
        for (int m = 0; m < kTaps; ++m)
        {
            const float v = wv[m];
            y0 += h[0][m] * v; y1 += h[1][m] * v; y2 += h[2][m] * v; y3 += h[3][m] * v;
        }
        float pk = std::max (std::max (std::fabs (y0), std::fabs (y1)), std::max (std::fabs (y2), std::fabs (y3)));
        return std::max (pk, std::max (std::fabs (wv[5]), std::fabs (wv[6])));
    }

private:
    int numCh = 0;
    std::vector<float> hist;
    std::vector<int> pos;
};

// Lookahead true-peak limiter. Required gain per sample (ceiling / detected
// true peak) -> sliding minimum over W = L + 2H -> instant-attack/exponential
// release -> L-sample moving average. The average at the output never exceeds
// the required gain of any sample within +-H of the one it scales.
class TpLimiter
{
public:
    void prepare (double fs, int nCh)
    {
        numCh = nCh;
        L = std::max (1, (int) std::lround (0.003 * fs)); // 3 ms ramp
        W = L + 2 * kH;
        D = L + kH + TruePeak::kDelay - 1;
        relCoef = std::exp (-1.0 / (0.06 * fs));          // 60 ms release
        det.prepare (nCh);
        delay.assign ((size_t) nCh * (size_t) D, 0.0f);
        dqVal.assign ((size_t) W + 1, 1.0);
        dqIdx.assign ((size_t) W + 1, 0);
        box.assign ((size_t) L, 1.0);
        reset();
    }

    void reset()
    {
        det.reset();
        std::fill (delay.begin(), delay.end(), 0.0f);
        std::fill (box.begin(), box.end(), 1.0);
        dPos = 0; boxPos = 0; boxSum = (double) L; nonUnity = 0;
        dqHead = dqTail = 0; n = 0;
        r = 1.0; gain = 1.0;
    }

    int latency() const { return D; }
    double currentGain() const { return gain; }

    // in/out: one value per channel. thrLin: ceiling (linear); active=false
    // means unity required gain (just delay, ramps back to exactly 1).
    inline void step (const float* in, float* out, double thrLin, bool active)
    {
        double req = 1.0;
        float pk = 0.0f;
        for (int c = 0; c < numCh; ++c) pk = std::max (pk, det.push (c, in[c]));
        if (active && pk > thrLin) req = thrLin / pk;

        // sliding minimum over the last W required gains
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

        // instant attack, exponential release (stays <= m)
        if (m <= r) r = m;
        else { r = m - (m - r) * relCoef; if (m - r < 1.0e-9) r = m; }

        // moving average over L
        const double old = box[(size_t) boxPos];
        if (old != 1.0) --nonUnity;
        if (r != 1.0) ++nonUnity;
        box[(size_t) boxPos] = r;
        boxPos = (boxPos + 1 == L) ? 0 : boxPos + 1;
        boxSum += r - old;
        if (nonUnity == 0) { boxSum = (double) L; gain = 1.0; }
        else gain = std::min (1.0, boxSum / (double) L);

        const float g = (float) gain;
        for (int c = 0; c < numCh; ++c)
        {
            float* d = &delay[(size_t) c * (size_t) D];
            const float o = d[dPos];
            d[dPos] = in[c];
            out[c] = o * g;
        }
        dPos = (dPos + 1 == D) ? 0 : dPos + 1;
    }

private:
    static constexpr int kH = 12;
    int numCh = 0, L = 144, W = 168, D = 161;
    double relCoef = 0.999;
    TruePeak det;
    std::vector<float> delay;
    std::vector<double> dqVal, box;
    std::vector<uint64_t> dqIdx;
    int dPos = 0, boxPos = 0, nonUnity = 0, dqHead = 0, dqTail = 0;
    uint64_t n = 0;
    double boxSum = 0.0, r = 1.0, gain = 1.0;
};
} // namespace detail

class LoudmarkDsp
{
public:
    // Limiter aims this far below the ceiling so the 4x true-peak reading of
    // the output stays under the ceiling despite gain modulation.
    static constexpr double kLimiterMarginDb = 0.1;
    static constexpr double kRideRangeDb = 12.0;
    static constexpr double kMatchRangeDb = 40.0;

    LoudmarkDsp() = default;
    LoudmarkDsp (const LoudmarkDsp&) = delete;
    LoudmarkDsp& operator= (const LoudmarkDsp&) = delete;

    void prepare (double sr, int numCh)
    {
        fs = sr > 0.0 ? sr : 48000.0;
        nCh = std::min (std::max (numCh, 1), kMaxChannels);
        float wts[kMaxChannels];
        for (int c = 0; c < kMaxChannels; ++c) wts[c] = 1.0f;
        if (nCh == 6 || nCh == 8) // L R C LFE Ls Rs [Lsr Rsr]
        {
            wts[3] = 0.0f;
            for (int c = 4; c < nCh; ++c) wts[c] = (c >= 6 && ! rearWeighted) ? 1.0f : 1.41f;
        }
        inAn.prepare (fs, nCh, wts, false);
        outAn.prepare (fs, nCh, wts, true);
        outTp.prepare (nCh);
        lim.prepare (fs, nCh);
        preCoef = std::exp (-1.0 / (0.02 * fs));
        reset();
    }

    // 7.1 rear surrounds (Lsr, Rsr): weighted 1.41 by default (as Ls/Rs).
    // Strict BS.1770-4 azimuth rule (|az| > 120 deg -> 1.0): pass false.
    // Call before prepare().
    void setRearSurroundsWeighted (bool on) { rearWeighted = on; }

    void reset()
    {
        inAn.resetAll(); outAn.resetAll(); outTp.reset(); lim.reset();
        gPre = 1.0; rideDb = 0.0; riderPow = 0.0; riderInit = false;
        tpCur = 0.0; tpMax = 0.0; outClearCountdown = 0;
        pending.store (0);
        measuring.store (false);
        storedGainDb.store (0.0f);
        measuredLufs.store (kSilenceDb);
        aMom.store (kSilenceDb); aSt.store (kSilenceDb); aInt.store (kSilenceDb); aLra.store (0.0f);
        aTp.store (kSilenceDb); aTpMax.store (kSilenceDb); aGain.store (0.0f); aGr.store (0.0f);
        aInInt.store (kSilenceDb);
    }

    void setSpec (float targetLufs, float ceilingDbtp, float tolLU)
    {
        target.store (std::min (0.0f, std::max (-70.0f, targetLufs)));
        ceiling.store (std::min (0.0f, std::max (-30.0f, ceilingDbtp)));
        tolerance.store (std::max (0.0f, tolLU));
    }
    void setSpec (const Spec& s) { setSpec (s.targetLufs, s.ceilingDbtp, s.toleranceLU); }

    void setMode (int m) { mode.store (std::min (2, std::max (0, m))); }
    int getMode() const { return mode.load(); }

    void startMeasure()
    {
        measuring.store (true);
        measuredLufs.store (kSilenceDb);
        pending.fetch_or (kCmdStart);
    }

    // Ends the measure pass and stores static gain = target - integrated(input).
    // In Match mode the output meters restart once the new gain reaches the output.
    void stopMeasure()
    {
        if (! measuring.exchange (false)) return;
        const float I = aInInt.load();
        measuredLufs.store (I);
        if (I > -70.0f)
        {
            const double g = std::min (kMatchRangeDb, std::max (-kMatchRangeDb, (double) target.load() - I));
            storedGainDb.store ((float) g);
        }
        pending.fetch_or (kCmdStop);
    }

    void clearMeasure()
    {
        measuring.store (false);
        storedGainDb.store (0.0f);
        measuredLufs.store (kSilenceDb);
        pending.fetch_or (kCmdClear);
    }

    int getLatencySamples() const { return lim.latency(); }

    void process (float** ch, int n)
    {
        if (n <= 0) return;
        handleCommands();

        const int md = mode.load();
        const bool meas = measuring.load();
        const double tgt = target.load();
        const double thr = detail::dbToLin ((double) ceiling.load() - kLimiterMarginDb);
        const bool limOn = (md == kModeRide) || (md == kModeMatch && ! meas);
        const double matchLin = detail::dbToLin ((double) storedGainDb.load());
        const double rideAtt = std::exp (-0.01 / 0.8), rideRel = std::exp (-0.01 / 2.2);   // 1.4: quicker (was 1.5 s down, 4 s up, 3 s average)
        const double riderAvg = 1.0 - std::exp (-0.01 / 1.6);
        double minGain = 1.0;
        float blockPk = 0.0f;
        float in[kMaxChannels], out[kMaxChannels];

        int off = 0;
        while (off < n)
        {
            const int seg = std::min (n - off, inAn.samplesToSubEnd());
            if (inAn.process (ch, off, seg) > 0 && md == kModeRide)
                updateRider (tgt, rideAtt, rideRel, riderAvg);

            double gT = 1.0;
            if (md == kModeMatch && ! meas) gT = matchLin;
            else if (md == kModeRide) gT = detail::dbToLin (rideDb);

            for (int i = off; i < off + seg; ++i)
            {
                if (gPre != gT) { gPre = gT + (gPre - gT) * preCoef; if (std::fabs (gPre - gT) < 1.0e-9) gPre = gT; }
                const float g = (float) gPre;
                for (int c = 0; c < nCh; ++c) in[c] = ch[c][i] * g;
                lim.step (in, out, thr, limOn);
                minGain = std::min (minGain, lim.currentGain());
                for (int c = 0; c < nCh; ++c) ch[c][i] = out[c];
            }

            outAn.process (ch, off, seg);
            for (int c = 0; c < nCh; ++c)
            {
                const float* x = ch[c] + off;
                for (int i = 0; i < seg; ++i) blockPk = std::max (blockPk, outTp.push (c, x[i]));
            }
            if (outClearCountdown > 0 && (outClearCountdown -= seg) <= 0)
            {
                outClearCountdown = 0;
                outAn.clearStats(); tpMax = 0.0;
            }
            off += seg;
        }

        // meters
        tpCur = std::max ((double) blockPk, tpCur * std::pow (10.0, -1.0 * n / fs)); // -20 dB/s
        if (tpCur < 1.0e-7) tpCur = 0.0;
        tpMax = std::max (tpMax, (double) blockPk);
        aMom.store (detail::toDisplay (detail::lufsFromPower (outAn.momentaryPower())));
        aSt.store (detail::toDisplay (detail::lufsFromPower (outAn.shortTermPower())));
        aInt.store (detail::toDisplay (outAn.integratedLufs()));
        aLra.store ((float) outAn.lraLU());
        aTp.store (detail::linToDb (tpCur));
        aTpMax.store (detail::linToDb (tpMax));
        aGain.store ((float) (20.0 * std::log10 (gPre)));
        aGr.store (detail::linToDb (minGain));
        aInInt.store (detail::toDisplay (inAn.integratedLufs()));
        if (meas) measuredLufs.store (detail::toDisplay (inAn.integratedLufs()));
    }

    Readout readout() const
    {
        Readout r;
        r.momentary = aMom.load(); r.shortTerm = aSt.load(); r.integrated = aInt.load();
        r.lra = aLra.load(); r.truePeakDb = aTp.load(); r.maxTruePeakDb = aTpMax.load();
        r.appliedGainDb = aGain.load(); r.limiterGrDb = aGr.load();
        r.measuring = measuring.load(); r.measuredLufs = measuredLufs.load(); r.storedGainDb = storedGainDb.load();
        const float tgt = target.load();
        const bool valid = r.integrated > -70.0f;
        r.gainNeededDb = valid ? tgt - r.integrated : 0.0f;
        r.pass = valid && std::fabs (r.integrated - tgt) <= tolerance.load() + 1.0e-4f
                 && r.maxTruePeakDb <= ceiling.load() + 1.0e-4f;
        return r;
    }

private:
    enum { kCmdStart = 1, kCmdStop = 2, kCmdClear = 4 };

    void handleCommands()
    {
        const int cmd = pending.exchange (0);
        if (cmd & kCmdClear) { inAn.clearStats(); outAn.clearStats(); tpMax = 0.0; outClearCountdown = 0; }
        if (cmd & kCmdStart) { inAn.clearStats(); outAn.clearStats(); tpMax = 0.0; outClearCountdown = 0; }
        if ((cmd & kCmdStop) && mode.load() == kModeMatch && ! measuring.load())
            outClearCountdown = lim.latency() + (int) (0.1 * fs); // let the new gain reach the output first
    }

    void updateRider (double tgt, double att, double rel, double avg)
    {
        const double mp = inAn.momentaryPower();
        const double gate = std::max (-70.0, tgt - 30.0);
        if (detail::lufsFromPower (mp) < gate) return; // freeze on silence / very quiet input
        if (! riderInit) { riderPow = mp; riderInit = true; }
        else riderPow += (mp - riderPow) * avg;
        const double want = std::min (kRideRangeDb, std::max (-kRideRangeDb, tgt - detail::lufsFromPower (riderPow)));
        const double k = want < rideDb ? att : rel;
        rideDb = want + (rideDb - want) * k;
    }

    double fs = 48000.0;
    int nCh = 2;
    bool rearWeighted = true;
    detail::Analyzer inAn, outAn;
    detail::TruePeak outTp;
    detail::TpLimiter lim;
    double preCoef = 0.999, gPre = 1.0, rideDb = 0.0, riderPow = 0.0;
    bool riderInit = false;
    double tpCur = 0.0, tpMax = 0.0;
    int outClearCountdown = 0;

    std::atomic<int> mode { kModeMeter };
    std::atomic<float> target { -23.0f }, ceiling { -1.0f }, tolerance { 0.5f };
    std::atomic<int> pending { 0 };
    std::atomic<bool> measuring { false };
    std::atomic<float> storedGainDb { 0.0f }, measuredLufs { kSilenceDb };
    std::atomic<float> aMom { kSilenceDb }, aSt { kSilenceDb }, aInt { kSilenceDb }, aLra { 0.0f };
    std::atomic<float> aTp { kSilenceDb }, aTpMax { kSilenceDb }, aGain { 0.0f }, aGr { 0.0f }, aInInt { kSilenceDb };
};
} // namespace loudmark
