#pragma once

// Scour's spectral stage (plain C++): one STFT for Denoise, De-reverb and De-ess, both channels at once.
//
// Frames of N samples (2048 up to 50 kHz, 4096 up to 100 kHz, 8192 above), a hop of N / 4, a square-root Hann window in and out (they
// overlap-add back to the input exactly), the two channels packed into one complex FFT. In each frame the modules (all three, or those that stand together in the order) run in turn,
// each one a real gain per bin G (0..1): what it keeps is G X, what it removed is (1 - G) X. Three spectra are rebuilt: the scoured sound,
// the removed parts weighted for the main output (Delta, Morph, Ghost in the mix) and weighted for the ghost pair. Latency: N.
//   Denoise    noise power per bin from the chosen print (Adaptive: minimum statistics, the smoothed power's lowest over 1.5 s;
//              Learned: the mean power while LEARN is on; Dropped: a sound's mean power), x Print Level. G = sqrt (1 - a N / P), a = Remove x
//              Berouti's over-subtraction (4 at 0 dB SNR, down to 1 at 20 dB and up), held above the Floor (at 100 %; past it the floor sinks as Floor ^ Remove), smoothed over frames and neighbouring bins.
//   De-reverb  Lebart's late-reverb estimate: the smoothed power Tail Starts ago, times 10 ^ (-6 Tail / RT60) of the bin's band.
//              RT60 per band (8 octaves from 125 Hz) is Decay, or (Auto Decay) measured from free decays: 150 ms where a band falls
//              steadily by 6 dB or more, a straight line fitted, followed slowly. G as Denoise, a = Remove.
//   De-ess     linked: the share of the power above Ess Band (in the sound as it reaches De-ess), a fast-attack 60 ms-release follower;
//              over the threshold (0.55 at Sensitivity 0, 0.10 at 100) the band is turned down by up to Range x Remove dB, faded in
//              over the third of an octave below Ess Band.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <vector>
#include "ScourParams.h"

namespace scr
{
    struct Fft
    {
        int n = 0; std::vector<double> cs, sn; std::vector<int> rev;
        void init (int size)
        {
            n = size; cs.resize ((size_t) n / 2); sn.resize ((size_t) n / 2); rev.resize ((size_t) n);
            for (int i = 0; i < n / 2; ++i) { cs[(size_t) i] = std::cos (6.283185307179586 * i / n); sn[(size_t) i] = std::sin (6.283185307179586 * i / n); }
            int lg = 0; while ((1 << lg) < n) ++lg;
            for (int i = 0; i < n; ++i) { int r = 0; for (int b = 0; b < lg; ++b) if (i & (1 << b)) r |= 1 << (lg - 1 - b); rev[(size_t) i] = r; }
        }
        void run (double* re, double* im, bool inverse) const
        {
            for (int i = 0; i < n; ++i) { const int j = rev[(size_t) i]; if (j > i) { std::swap (re[i], re[j]); std::swap (im[i], im[j]); } }
            for (int len = 2; len <= n; len <<= 1)
            {
                const int half = len / 2, step = n / len;
                for (int i = 0; i < n; i += len)
                    for (int k = 0; k < half; ++k)
                    {
                        const double wr = cs[(size_t) (k * step)], wi = inverse ? sn[(size_t) (k * step)] : -sn[(size_t) (k * step)];
                        const int a = i + k, b = a + half;
                        const double tr = re[b] * wr - im[b] * wi, ti = re[b] * wi + im[b] * wr;
                        re[b] = re[a] - tr; im[b] = im[a] - ti; re[a] += tr; im[a] += ti;
                    }
            }
        }
    };

    inline int fftSizeFor (double sr) { return sr <= 50000.0 ? 2048 : (sr <= 100000.0 ? 4096 : 8192); }

    // a print given as dB per bin of an FFT of srcN at srcSr, read at the bins of dstN at dstSr (power per bin, normalised by the window).
    // The same noise reads higher per bin at a higher sample rate (by the ratio of the rates), so the level moves with it.
    inline void mapPrint (const float* srcDb, int srcK, double srcSr, int srcN, double* dstP, int dstK, double dstSr, int dstN)
    {
        const double rateDb = 10.0 * std::log10 (dstSr / srcSr);
        for (int k = 0; k < dstK; ++k)
        {
            const double f = (double) k * dstSr / dstN, x = f * srcN / srcSr;
            const int i = (int) std::floor (x);
            double d;
            if (i >= srcK - 1) d = srcDb[srcK - 1];
            else { const double fr = x - i; d = srcDb[i] * (1.0 - fr) + srcDb[i + 1] * fr; }
            dstP[k] = std::pow (10.0, (d + rateDb) / 10.0);
        }
    }

    // the mean power spectrum of a sound (mono), as Scour's prints keep it: N = 2048, square-root Hann, hop 512; dB per bin (1025 values)
    inline std::vector<float> printFromSound (const float* x, int n, double)
    {
        const int N = 2048, K = N / 2 + 1, hop = N / 4;
        Fft fft; fft.init (N);
        std::vector<double> re ((size_t) N), im ((size_t) N), w ((size_t) N), acc ((size_t) K, 0.0);
        for (int i = 0; i < N; ++i) w[(size_t) i] = std::sqrt (0.5 - 0.5 * std::cos (6.283185307179586 * i / N));
        int frames = 0;
        for (int st = 0; st == 0 || st + N <= n; st += hop)
        {
            for (int i = 0; i < N; ++i) { re[(size_t) i] = (st + i < n ? (double) x[st + i] : 0.0) * w[(size_t) i]; im[(size_t) i] = 0.0; }
            fft.run (re.data(), im.data(), false);
            for (int k = 0; k < K; ++k) acc[(size_t) k] += (re[(size_t) k] * re[(size_t) k] + im[(size_t) k] * im[(size_t) k]) / (0.5 * N);
            ++frames;
            if (frames > 20000) break;
        }
        std::vector<float> out ((size_t) K);
        for (int k = 0; k < K; ++k) out[(size_t) k] = (float) (10.0 * std::log10 (std::max (1.0e-20, acc[(size_t) k] / std::max (1, frames))));
        return out;
    }

    class Spectral
    {
    public:
        static constexpr int kBands = 96, kRt = 8, kHist = 64;
        static constexpr double kAdaptBias = 2.5;   // a minimum tracker reads low: this brings it up to the mean of steady noise (tests/t_scour.cpp)

        // what the engine sets (every block; sampled at each frame)
        struct Settings
        {
            bool on[kModules] = {};
            double remove[kModules] = {};                 // 1 = 100 %
            double wMain[kModules] = {}, wGhost[kModules] = {};
            bool ghostPair = false;
            int order[3] = { mNoise, mReverb, mEss }; int nOrder = 3;   // the modules this one runs (0.8.0: fewer when others stand between them)
            int source = 0; bool learn = false, freeze = false; double smooth = 0.5, floorDb = -30.0, printTrimDb = 0.0;
            double tailMs = 60.0, decay = 1.5; bool autoDecay = true; double rvFloorDb = -30.0, rvSmooth = 0.4;
            double esFreq = 5500.0, esRangeDb = 8.0, esSens = 0.5;
        };
        Settings set;

        void prepare (double sampleRate, int size)
        {
            sr = sampleRate; N = size; K = N / 2 + 1; hop = N / 4; hopT = (double) hop / sr;
            fft.init (N);
            win.assign ((size_t) N, 0.0);
            for (int i = 0; i < N; ++i) win[(size_t) i] = std::sqrt (0.5 - 0.5 * std::cos (6.283185307179586 * i / N));
            for (int c = 0; c < 2; ++c)
            {
                inQ[c].assign ((size_t) N, 0.0);
                for (int o = 0; o < 3; ++o) { acc[o][c].assign ((size_t) N, 0.0); outQ[o][c].assign ((size_t) hop, 0.0); }
                xr[c].assign ((size_t) K, 0.0); xi[c].assign ((size_t) K, 0.0);
                pw[c].assign ((size_t) K, 0.0);
                nzS[c].assign ((size_t) K, 0.0); nzN[c].assign ((size_t) K, 0.0); nzG[c].assign ((size_t) K, 1.0); nzSub[c].assign ((size_t) K, 0.0);
                nzMins[c].assign ((size_t) (K * kSubs), 0.0);
                learnSum[c].assign ((size_t) K, 0.0); printL[c].assign ((size_t) K, 0.0);
                rvPs[c].assign ((size_t) K, 0.0); rvG[c].assign ((size_t) K, 1.0);
                rvHist[c].assign ((size_t) (K * kDmax ()), 0.0);
                for (int o = 0; o < 2; ++o) { yr[o][c].assign ((size_t) K, 0.0); yi[o][c].assign ((size_t) K, 0.0); }
            }
            dropP.assign ((size_t) K, 0.0); capN.assign ((size_t) K, 0.0); med.assign ((size_t) (K / 16 + 2), 0.0); scratch.assign (64, 0.0);
            gtmp.assign ((size_t) K, 1.0);
            re.assign ((size_t) N, 0.0); im.assign ((size_t) N, 0.0);
            bandOf.assign ((size_t) K, -1); rtOf.assign ((size_t) K, 0); esW.assign ((size_t) K, 0.0);
            for (int k = 1; k < K; ++k)
            {
                const double f = (double) k * sr / N;
                if (f >= 30.0 && f < 20000.0) bandOf[(size_t) k] = std::min (kBands - 1, (int) (kBands * std::log (f / 30.0) / std::log (20000.0 / 30.0)));
                rtOf[(size_t) k] = std::clamp ((int) std::floor (std::log2 (std::max (1.0, f / 88.4))), 0, kRt - 1);
            }
            lastEsFreq = -1.0;
            for (auto& s : src) if (s.db.size() < (size_t) kMaxPrint) s.db.resize ((size_t) kMaxPrint, -200.0f);   // (grows once; what it holds stays)
            subLen = std::max (2, (int) std::lround (0.25 / hopT));   // the adaptive tracker: the minimum over six quarter seconds
            esRel = std::exp (-hopT / 0.06);
            reset();
            wasLearning = false; learnFrames = 0.0;   // (a LEARN that was running starts over: its sum is gone)
            // the prints were just emptied: put them back from what was captured, at this sample rate
            if (learnedValid) for (int c = 0; c < 2; ++c) map (c, printL[c].data());
            if (dropValid) map (2, dropP.data());
        }
        // Lock Randomness restarts playback from the same state: the sound goes, the prints stay
        void restart() { reset(); wasLearning = false; learnFrames = 0.0; }
        void reset()
        {
            for (int c = 0; c < 2; ++c)
            {
                std::fill (inQ[c].begin(), inQ[c].end(), 0.0);
                for (int o = 0; o < 3; ++o) { std::fill (acc[o][c].begin(), acc[o][c].end(), 0.0); std::fill (outQ[o][c].begin(), outQ[o][c].end(), 0.0); }
                std::fill (nzS[c].begin(), nzS[c].end(), 0.0); std::fill (nzN[c].begin(), nzN[c].end(), 0.0); std::fill (nzG[c].begin(), nzG[c].end(), 1.0);
                std::fill (nzSub[c].begin(), nzSub[c].end(), 0.0); std::fill (nzMins[c].begin(), nzMins[c].end(), 0.0);
                std::fill (rvPs[c].begin(), rvPs[c].end(), 0.0); std::fill (rvG[c].begin(), rvG[c].end(), 1.0); std::fill (rvHist[c].begin(), rvHist[c].end(), 0.0);
            }
            cnt = 0; frame = 0; nzFirst = true; esEnv = 0.0; esRed = 0.0; subFrame = 0; subIdx = 0; trackFrames = 0;
            for (auto& r : rcur) r = 0.0;
            for (int b = 0; b < kRt; ++b) { rt[b] = set.decay; eH[b].fill (-200.0); floorB[b] = -200.0; }
            hpos = 0;
            for (auto& d : dIn) d = -120.0f;
            for (auto& d : dOut) d = -120.0f;
            for (auto& r : dRem) for (auto& d : r) d = -120.0f;
            for (auto& d : dPrint) d = -120.0f;
        }
        // empty the audio queues and the reverb memory but keep what the noise tracker has learned (a change of Order must not forget the room)
        void flushAudio()
        {
            for (int c = 0; c < 2; ++c)
            {
                std::fill (inQ[c].begin(), inQ[c].end(), 0.0);
                for (int o = 0; o < 3; ++o) { std::fill (acc[o][c].begin(), acc[o][c].end(), 0.0); std::fill (outQ[o][c].begin(), outQ[o][c].end(), 0.0); }
                std::fill (rvPs[c].begin(), rvPs[c].end(), 0.0); std::fill (rvG[c].begin(), rvG[c].end(), 1.0); std::fill (rvHist[c].begin(), rvHist[c].end(), 0.0);
            }
            cnt = 0; esEnv = 0.0; esRed = 0.0;
        }
        // 0.8.0, when a new order moves a module to another stage: it starts at its settings, and De-reverb takes the room it has measured along
        void settle() { for (int m = 0; m < kModules; ++m) rcur[m] = set.on[m] ? set.remove[m] : 0.0; }
        void takeRoom (const Spectral& o) { for (int b = 0; b < kRt; ++b) { rt[b] = o.rt[b]; eH[(size_t) b] = o.eH[(size_t) b]; floorB[b] = o.floorB[b]; } }
        void clearRemoved() { for (auto& r : dRem) for (auto& d : r) d = -120.0f; }
        int latency() const { return N; }
        int fftSize() const { return N; }

        // one sample of each channel in; the scoured sound, the main-weighted removed sum and the ghost-weighted removed sum out (N late)
        inline void push (double a, double b, double* sOut, double* wm, double* wg)
        {
            inQ[0][(size_t) (N - hop + cnt)] = a; inQ[1][(size_t) (N - hop + cnt)] = b;
            sOut[0] = outQ[0][0][(size_t) cnt]; sOut[1] = outQ[0][1][(size_t) cnt];
            wm[0] = outQ[1][0][(size_t) cnt]; wm[1] = outQ[1][1][(size_t) cnt];
            wg[0] = outQ[2][0][(size_t) cnt]; wg[1] = outQ[2][1][(size_t) cnt];
            if (++cnt >= hop) { cnt = 0; runFrame(); }
        }

        // the prints
        // (db holds srcK = half the FFT size + 1 values, taken at srcSr)
        void setDropPrint (const float* db, int srcK, double srcSr) { keep (2, db, srcK, srcSr); map (2, dropP.data()); dropValid = true; }
        void setLearnedPrint (int c, const float* db, int srcK, double srcSr) { keep (c, db, srcK, srcSr); map (c, printL[c].data()); learnedValid = true; }
        void clearPrints (int which) { if (which & 1) learnedValid = false; if (which & 2) dropValid = false; }
        bool learnedValid = false, dropValid = false;
        bool hasLearned() const { return learnedValid; }
        // dB per bin of a print as it was captured, for saving (c = 0 or 1: learned; 2: dropped), and the rate it was captured at
        void printDb (int c, std::vector<float>& out) const { out.assign (src[c].db.begin(), src[c].db.begin() + src[c].k); }
        double printRate (int c) const { return src[c].sr; }
        int bins() const { return K; }

        // for the window
        float dIn[kBands] = {}, dOut[kBands] = {}, dRem[3][kBands] = {}, dPrint[kBands] = {};
        double rt[kRt] = {};
        double esRed = 0.0;
        int sourceInUse = 0;
        double learnFrames = 0.0;

    private:
        // a print as it was captured (dB per bin, at its own sample rate): prepare() and saving work from this, never from a mapped copy
        struct Print { std::vector<float> db; int k = 0; double sr = 48000.0; };
        static constexpr int kMaxPrint = 4097;
        Print src[3];
        void keep (int c, const float* db, int k, double rate)
        {
            auto& s = src[c];
            s.k = std::clamp (k, 0, (int) s.db.size()); s.sr = rate;
            std::copy (db, db + s.k, s.db.begin());
        }
        void map (int c, double* to) const { const auto& s = src[c]; if (s.k > 1) mapPrint (s.db.data(), s.k, s.sr, 2 * (s.k - 1), to, K, sr, N); }

        static constexpr int kDmax() { return 32; }   // the de-reverb history (frames): 300 ms at a 10.7 ms hop
        static double sqr (double x) { return x * x; }

        void runFrame()
        {
            ++frame;
            // the frame, windowed, both channels packed
            for (int i = 0; i < N; ++i) { re[(size_t) i] = inQ[0][(size_t) i] * win[(size_t) i]; im[(size_t) i] = inQ[1][(size_t) i] * win[(size_t) i]; }
            fft.run (re.data(), im.data(), false);
            for (int k = 0; k < K; ++k)
            {
                const int j = (N - k) % N;
                const double zr = re[(size_t) k], zi = im[(size_t) k], wr = re[(size_t) j], wi = im[(size_t) j];
                xr[0][(size_t) k] = 0.5 * (zr + wr); xi[0][(size_t) k] = 0.5 * (zi - wi);
                xr[1][(size_t) k] = 0.5 * (zi + wi); xi[1][(size_t) k] = -0.5 * (zr - wr);
            }
            const double norm = 1.0 / (0.5 * N);
            for (int o = 0; o < 2; ++o) for (int c = 0; c < 2; ++c) { std::fill (yr[o][c].begin(), yr[o][c].end(), 0.0); std::fill (yi[o][c].begin(), yi[o][c].end(), 0.0); }
            // the removal amounts glide from frame to frame
            for (int m = 0; m < kModules; ++m) { const double t = set.on[m] ? set.remove[m] : 0.0; rcur[m] += (t - rcur[m]) * 0.35; if (std::abs (rcur[m] - t) < 1.0e-4) rcur[m] = t; }
            // the display: what comes in
            double bIn[kBands] = {}, bOut[kBands] = {}, bRem[3][kBands] = {}, bPr[kBands] = {}; int bN[kBands] = {};
            for (int k = 0; k < K; ++k)
            {
                const int b = bandOf[(size_t) k]; if (b < 0) continue;
                bIn[b] += (sqr (xr[0][(size_t) k]) + sqr (xi[0][(size_t) k]) + sqr (xr[1][(size_t) k]) + sqr (xi[1][(size_t) k])) * norm; ++bN[b];
            }
            // the modules, in order
            for (int s = 0; s < set.nOrder; ++s)
            {
                const int m = set.order[s];
                const int di = m == mNoise ? 0 : (m == mReverb ? 1 : 2);
                for (int c = 0; c < 2; ++c) for (int k = 0; k < K; ++k) pw[c][(size_t) k] = (sqr (xr[c][(size_t) k]) + sqr (xi[c][(size_t) k])) * norm;
                if (m == mNoise) noiseGains();                     // the noise tracker and LEARN run even with Denoise off
                if (rcur[m] <= 0.0) continue;
                if (m == mReverb) reverbGains();
                else if (m == mEss) essGains();
                for (int c = 0; c < 2; ++c)
                {
                    const auto& G = m == mNoise ? nzOut[c] : (m == mReverb ? rvOut[c] : esOut);
                    for (int k = 0; k < K; ++k)
                    {
                        const double g = G[(size_t) k], rr = (1.0 - g) * xr[c][(size_t) k], ri = (1.0 - g) * xi[c][(size_t) k];
                        xr[c][(size_t) k] -= rr; xi[c][(size_t) k] -= ri;
                        yr[0][c][(size_t) k] += set.wMain[m] * rr; yi[0][c][(size_t) k] += set.wMain[m] * ri;
                        yr[1][c][(size_t) k] += set.wGhost[m] * rr; yi[1][c][(size_t) k] += set.wGhost[m] * ri;
                        const int b = bandOf[(size_t) k]; if (b >= 0) bRem[di][b] += (rr * rr + ri * ri) * norm;
                    }
                }
            }
            for (int k = 0; k < K; ++k)
            {
                const int b = bandOf[(size_t) k]; if (b < 0) continue;
                bOut[b] += (sqr (xr[0][(size_t) k]) + sqr (xi[0][(size_t) k]) + sqr (xr[1][(size_t) k]) + sqr (xi[1][(size_t) k])) * norm;
                bPr[b] += 2.0 * lastNoise[(size_t) k];
            }
            auto toDb = [] (double p, int n) { return (float) (10.0 * std::log10 (std::max (1.0e-14, p / std::max (1, n)))); };
            for (int b = 0; b < kBands; ++b)
            {
                dIn[b] += (toDb (bIn[b], bN[b]) - dIn[b]) * 0.4f; dOut[b] += (toDb (bOut[b], bN[b]) - dOut[b]) * 0.4f;
                for (int i = 0; i < 3; ++i) dRem[i][b] += (toDb (bRem[i][b], bN[b]) - dRem[i][b]) * 0.4f;
                dPrint[b] += (toDb (bPr[b], bN[b]) - dPrint[b]) * 0.4f;
            }
            // rebuild: the scoured sound, the main removed sum, the ghost removed sum
            synth (xr[0], xi[0], xr[1], xi[1], 0);
            synth (yr[0][0], yi[0][0], yr[0][1], yi[0][1], 1);
            if (set.ghostPair) synth (yr[1][0], yi[1][0], yr[1][1], yi[1][1], 2);
            // move on by a hop
            for (int c = 0; c < 2; ++c)
            {
                std::memmove (inQ[c].data(), inQ[c].data() + hop, sizeof (double) * (size_t) (N - hop));
                for (int o = 0; o < 3; ++o)
                {
                    auto& a = acc[o][c];
                    std::memcpy (outQ[o][c].data(), a.data(), sizeof (double) * (size_t) hop);
                    std::memmove (a.data(), a.data() + hop, sizeof (double) * (size_t) (N - hop));
                    std::fill (a.begin() + (N - hop), a.end(), 0.0);
                    if (o == 2 && ! set.ghostPair) std::fill (outQ[o][c].begin(), outQ[o][c].end(), 0.0);
                }
            }
            hpos = (hpos + 1) % kDmax();
        }

        void synth (const std::vector<double>& ar, const std::vector<double>& ai, const std::vector<double>& br, const std::vector<double>& bi, int o)
        {
            for (int k = 0; k < K; ++k)
            {
                re[(size_t) k] = ar[(size_t) k] - bi[(size_t) k]; im[(size_t) k] = ai[(size_t) k] + br[(size_t) k];
                if (k > 0 && k < N / 2) { re[(size_t) (N - k)] = ar[(size_t) k] + bi[(size_t) k]; im[(size_t) (N - k)] = -ai[(size_t) k] + br[(size_t) k]; }
            }
            fft.run (re.data(), im.data(), true);
            const double sc = 0.5 / N;                     // the inverse FFT's 1 / N, and the window's overlap (two at a quarter hop)
            for (int i = 0; i < N; ++i)
            {
                acc[o][0][(size_t) i] += re[(size_t) i] * win[(size_t) i] * sc;
                acc[o][1][(size_t) i] += im[(size_t) i] * win[(size_t) i] * sc;
            }
        }

        // the floor of a module at a Remove r: Floor at 100 %, closer to 1 below, deeper (Floor ^ r) past it
        static double floorAt (double floorDb, double r)
        {
            const double f = std::pow (10.0, floorDb / 20.0);
            return r <= 1.0 ? 1.0 - r * (1.0 - f) : std::pow (f, r);
        }
        // time smoothing per bin, then a little across neighbouring bins
        void smoothGains (std::vector<double>& state, std::vector<double>& out, double sm)
        {
            const double up = 1.0 - 0.6 * sm, down = 1.0 - 0.85 * sm;
            for (int k = 0; k < K; ++k) { const double g = gtmp[(size_t) k], s = state[(size_t) k]; state[(size_t) k] = s + (g - s) * (g > s ? up : down); }
            const double a = 0.25 * sm;
            out[0] = state[0];
            out[(size_t) (K - 1)] = state[(size_t) (K - 1)];
            for (int k = 1; k < K - 1; ++k) out[(size_t) k] = (1.0 - 2.0 * a) * state[(size_t) k] + a * (state[(size_t) (k - 1)] + state[(size_t) (k + 1)]);
        }

        void noiseGains()
        {
            const double r = rcur[mNoise];
            const bool learnNow = set.learn;
            if (learnNow && ! wasLearning) { for (int c = 0; c < 2; ++c) std::fill (learnSum[c].begin(), learnSum[c].end(), 0.0); learnFrames = 0.0; }
            if (! learnNow && wasLearning && learnFrames >= 4.0)
            {
                for (int c = 0; c < 2; ++c)
                {
                    for (int k = 0; k < K; ++k) printL[c][(size_t) k] = learnSum[c][(size_t) k] / learnFrames;
                    src[c].k = K; src[c].sr = sr;
                    for (int k = 0; k < K; ++k) src[c].db[(size_t) k] = (float) (10.0 * std::log10 (std::max (1.0e-20, printL[c][(size_t) k])));
                }
                learnedValid = true;
            }
            wasLearning = learnNow;
            if (learnNow) { for (int c = 0; c < 2; ++c) for (int k = 0; k < K; ++k) learnSum[c][(size_t) k] += pw[c][(size_t) k]; learnFrames += 1.0; }
            // which print
            int src = set.source;
            if (learnNow && learnFrames >= 1.0) src = 1;
            else if (src == 1 && ! learnedValid) src = 0;
            else if (src == 2 && ! dropValid) src = 0;
            sourceInUse = src;
            const double trim = std::pow (10.0, set.printTrimDb / 10.0), fl = floorAt (set.floorDb, r);
            // Freeze Print holds the tracker's estimate; until the tracker has run for a full minimum window it has nothing to hold, so it keeps following
            // (0.4.1: a preset that freezes at once, or a freeze after a reset, no longer holds an empty print and removes nothing)
            const bool freezeNow = set.freeze && trackFrames >= kSubs * subLen;
            const bool newSub = ! freezeNow && ++subFrame >= subLen;
            if (newSub) subFrame = 0;
            for (int c = 0; c < 2; ++c)
            {
                auto& S = nzS[c]; auto& Nn = nzN[c]; auto& Sub = nzSub[c]; auto& Mins = nzMins[c];
                for (int k = 0; k < K; ++k)
                {
                    const double P = pw[c][(size_t) k];
                    if (nzFirst) { S[(size_t) k] = P; Sub[(size_t) k] = P; for (int u = 0; u < kSubs; ++u) Mins[(size_t) (u * K + k)] = 1.0e30; }   // (the past windows are empty until they fill: a loud first frame is forgotten in a quarter second, not a second and a half)
                    else if (! freezeNow)
                    {
                        // minimum statistics: the smoothed power's minimum in this quarter second and the five before it
                        S[(size_t) k] = 0.85 * S[(size_t) k] + 0.15 * P;
                        Sub[(size_t) k] = std::min (Sub[(size_t) k], S[(size_t) k]);
                        double mn = Sub[(size_t) k];
                        for (int u = 0; u < kSubs; ++u) mn = std::min (mn, Mins[(size_t) (u * K + k)]);
                        Nn[(size_t) k] = mn;
                        if (newSub) { Mins[(size_t) (subIdx * K + k)] = Sub[(size_t) k]; Sub[(size_t) k] = S[(size_t) k]; }
                    }
                }
                if (src == 0) capTones (Nn);
                for (int k = 0; k < K; ++k)
                {
                    const double P = pw[c][(size_t) k];
                    double nP;
                    if (src == 1) nP = learnNow ? learnSum[c][(size_t) k] / std::max (1.0, learnFrames) : printL[c][(size_t) k];
                    else if (src == 2) nP = dropP[(size_t) k];
                    else nP = kAdaptBias * std::min (Nn[(size_t) k], 2.0 * capN[(size_t) k]);
                    nP *= trim;
                    if (c == 0) lastNoise[(size_t) k] = nP;
                    // Berouti's over-subtraction: more where the bin is near the noise, less where the sound stands well above it
                    const double snr = 10.0 * std::log10 (std::max (1.0e-12, P / std::max (1.0e-30, nP)));
                    const double alpha = r * std::clamp (4.0 - 0.15 * snr, 1.0, 6.0);
                    const double g0 = std::sqrt (std::max (0.0, 1.0 - alpha * nP / std::max (P, 1.0e-30)));
                    gtmp[(size_t) k] = r <= 0.0 ? 1.0 : std::max (g0, fl);
                }
                smoothGains (nzG[c], nzOut[c], set.smooth);
            }
            if (newSub) subIdx = (subIdx + 1) % kSubs;
            if (! freezeNow && ! nzFirst) ++trackFrames;
            if (frame > N / hop) nzFirst = false;   // (the first frames are part empty: their tiny power would be the "minimum" for a second and a half)
        }

        // a steady tone is a minimum too: cap the adaptive estimate at twice the median of the bins around it (48 bins), so tones stay
        void capTones (const std::vector<double>& Nn)
        {
            const int B = 16, nb = (K + B - 1) / B;
            for (int b = 0; b < nb; ++b)
            {
                int m = 0;
                for (int k = std::max (0, b * B - B); k < std::min (K, b * B + 2 * B); ++k) scratch[(size_t) m++] = Nn[(size_t) k];
                std::nth_element (scratch.begin(), scratch.begin() + m / 2, scratch.begin() + m);
                med[(size_t) b] = scratch[(size_t) (m / 2)];
            }
            for (int k = 0; k < K; ++k)
            {
                const double x = ((double) k - 0.5 * B) / B;
                const int b0 = std::clamp ((int) std::floor (x), 0, nb - 1), b1 = std::min (nb - 1, b0 + 1);
                const double fr = std::clamp (x - b0, 0.0, 1.0);
                capN[(size_t) k] = med[(size_t) b0] * (1.0 - fr) + med[(size_t) b1] * fr;
            }
        }

        void reverbGains()
        {
            const double r = rcur[mReverb];
            const int D = std::clamp ((int) std::lround (set.tailMs * 0.001 / hopT), 1, kDmax() - 1);
            const double Tl = D * hopT;
            const int rd = (hpos - D + kDmax()) % kDmax();
            // the decay of each band: Decay, or measured from free decays
            {
                double e[kRt] = {};
                for (int k = 1; k < K; ++k) e[rtOf[(size_t) k]] += pw[0][(size_t) k] + pw[1][(size_t) k];
                const int win = std::max (4, (int) std::lround (0.15 / hopT));
                for (int b = 0; b < kRt; ++b)
                {
                    const double db = 10.0 * std::log10 (std::max (1.0e-20, e[b]));
                    auto& h = eH[b];
                    for (int i = kHist - 1; i > 0; --i) h[(size_t) i] = h[(size_t) (i - 1)];
                    h[0] = db;
                    floorB[b] = db < floorB[b] || floorB[b] < -150.0 ? db : floorB[b] + 0.05;
                    if (! set.autoDecay) { rt[b] = set.decay; continue; }
                    if (frame < 3) rt[b] = set.decay;
                    // a steady fall over the last 150 ms, at least 6 dB, well above the floor
                    bool fall = h[(size_t) (win - 1)] > floorB[b] + 20.0 && h[(size_t) (win - 1)] - h[0] >= 6.0;
                    for (int i = 0; fall && i < win - 1; ++i) if (h[(size_t) i] > h[(size_t) (i + 1)] + 0.5) fall = false;
                    if (fall)
                    {
                        double sx = 0, sy = 0, sxx = 0, sxy = 0;
                        for (int i = 0; i < win; ++i) { const double x = -i * hopT, y = h[(size_t) i]; sx += x; sy += y; sxx += x * x; sxy += x * y; }
                        const double slope = (win * sxy - sx * sy) / std::max (1.0e-12, win * sxx - sx * sx);   // dB a second
                        if (slope < -1.0) { const double t = std::clamp (-60.0 / slope, 0.1, 12.0); rt[b] += (t - rt[b]) * 0.15; }
                    }
                }
            }
            const double alpha = r, fl = floorAt (set.rvFloorDb, r);
            for (int c = 0; c < 2; ++c)
            {
                auto& Ps = rvPs[c]; auto& H = rvHist[c];
                for (int k = 0; k < K; ++k)
                {
                    const double P = pw[c][(size_t) k];
                    Ps[(size_t) k] = 0.6 * Ps[(size_t) k] + 0.4 * P;
                    H[(size_t) (hpos * K + k)] = Ps[(size_t) k];
                    const double late = std::pow (10.0, -6.0 * Tl / std::max (0.05, rt[rtOf[(size_t) k]])) * H[(size_t) (rd * K + k)];
                    const double g0 = std::sqrt (std::max (0.0, 1.0 - alpha * late / std::max (P, 1.0e-30)));
                    gtmp[(size_t) k] = r <= 0.0 ? 1.0 : std::max (g0, fl);
                }
                smoothGains (rvG[c], rvOut[c], set.rvSmooth);
            }
        }

        void essGains()
        {
            const double r = rcur[mEss];
            if (set.esFreq != lastEsFreq)
            {
                lastEsFreq = set.esFreq;
                for (int k = 0; k < K; ++k)
                {
                    const double f = std::max (1.0, (double) k * sr / N);
                    esW[(size_t) k] = std::clamp ((std::log2 (f / set.esFreq) + 1.0 / 3.0) * 3.0, 0.0, 1.0);
                }
            }
            double hi = 0.0, all = 0.0;
            for (int k = 0; k < K; ++k)
            {
                const double f = (double) k * sr / N;
                if (f < 100.0) continue;
                const double p = pw[0][(size_t) k] + pw[1][(size_t) k];
                all += p; if (esW[(size_t) k] >= 1.0) hi += p;
            }
            const double ratio = all > 1.0e-12 && hi > 1.0e-9 ? hi / all : 0.0;
            esEnv = std::max (ratio, esEnv * esRel);
            const double thr = 0.55 - 0.45 * std::clamp (set.esSens, 0.0, 1.0);
            const double over = std::clamp ((esEnv - thr) / std::max (0.05, 1.0 - thr) * 2.5, 0.0, 1.0);
            esRed = set.esRangeDb * r * over;
            const double gb = std::pow (10.0, -esRed / 20.0);
            for (int k = 0; k < K; ++k) esOut[(size_t) k] = 1.0 - esW[(size_t) k] * (1.0 - gb);
        }

        double sr = 48000.0, hopT = 0.0107;
        int N = 2048, K = 1025, hop = 512, cnt = 0;
        long long frame = 0;
        Fft fft;
        std::vector<double> win, re, im, gtmp;
        std::array<std::vector<double>, 2> inQ, xr, xi, pw;
        std::array<std::array<std::vector<double>, 2>, 3> acc, outQ;
        std::array<std::array<std::vector<double>, 2>, 2> yr, yi;
        // Denoise
        static constexpr int kSubs = 5;
        std::array<std::vector<double>, 2> nzS, nzN, nzG, nzSub, nzMins, learnSum, printL;
        int subLen = 23, subFrame = 0, subIdx = 0, trackFrames = 0;
        std::array<std::vector<double>, 2> nzOut { std::vector<double> (8193, 1.0), std::vector<double> (8193, 1.0) };
        std::vector<double> capN, med, scratch;
        std::vector<double> dropP, lastNoise = std::vector<double> (8193, 0.0);
        bool nzFirst = true, wasLearning = false;
        // De-reverb
        std::array<std::vector<double>, 2> rvPs, rvG, rvHist;
        std::array<std::vector<double>, 2> rvOut { std::vector<double> (8193, 1.0), std::vector<double> (8193, 1.0) };
        std::array<std::array<double, kHist>, kRt> eH {};
        double floorB[kRt] = {};
        int hpos = 0;
        std::vector<int> bandOf, rtOf;
        // De-ess
        std::vector<double> esW, esOut = std::vector<double> (8193, 1.0);
        double esEnv = 0.0, esRel = 0.9, lastEsFreq = -1.0;
        double rcur[kModules] = {};
    };
}
