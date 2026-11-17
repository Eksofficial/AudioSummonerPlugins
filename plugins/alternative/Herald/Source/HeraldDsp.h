#pragma once

// Herald engine: a dialogue rider for game and film voice-over. Plain C++17, no JUCE.
//
// Signal path (every channel gets the same gain; detection on the centre channel for 5.1 / 7.1,
// else on the channel mean; loudness on the centre, else the sum of L and R powers):
//   input -> look-ahead delay (LA = 250 ms, 600 ms or 1.5 s) -> line gain x ride (dB, one curve)
//         -> Output -> true-peak limiter (4x interpolated peaks, TP = 6 samples, LAl = 2 ms) at Ceiling
// Analysis runs on the undelayed input in 10 ms frames: K-weighted speech power, six octave bands
// (200 Hz .. 6.4 kHz), the band under 100 Hz, zero crossings, pitch strength (normalised
// autocorrelation at about 8 kHz, 70-400 Hz) and a minimum-statistics noise floor. Frames are
// voiced / whisper / sibilant / plosive / active / quiet; speech frames build LINES (a pause of
// Line gap ends one). Each line gets ONE base gain from the performance model (HeraldAnalysis.h)
// plus a slow ride from its voiced frames only. Pauses hold the gain (never lifted above Pause lift).
// Live: lines are decided from the look-ahead as they come. Scanned: a map of the lines, keyed by
// host timeline position (saved with the session), plays back its gains exactly; positions the
// map does not cover are ridden live. Auto (default): Live while the transport plays, and every line
// heard is learned into the map; where the map already knows the stretch it plays the map exactly.
// A map line whose audio no longer matches (each line keeps a 10 ms loudness print) is dropped and
// learned again, so an edit or a moved clip never gets an old gain.
// Latency (constant per Look-ahead choice, reported): LA + 6 + LAl samples
// (48 kHz: 12102 / 28902 / 72102 samples = 252.1 / 602.1 / 1502.1 ms).
// Level 0 and Ride 0 (Output 0 dB, under the Ceiling): the output is the input delayed, bit for bit.

#include "SkSpatial.h"
#include "SkLayout.h"
#include "HeraldAnalysis.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

namespace hrl
{
    constexpr double kPi = 3.14159265358979323846;
    constexpr int MaxCh = 8;
    inline int nextPow2 (int v) { int p = 1; while (p < v) p <<= 1; return p; }
    inline double dbp (double p) { return 10.0 * std::log10 (p + 1e-20); }
    inline double lufsOf (double p) { return -0.691 + dbp (p); }
    inline double cosLerp (double a, double b, double w) { w = std::clamp (w, 0.0, 1.0); return a + (b - a) * (0.5 - 0.5 * std::cos (kPi * w)); }

    // biquad, transposed direct form II
    struct Bq
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        inline double run (double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
        void reset() { z1 = z2 = 0; }
        void setLp (double sr, double f, double q = 0.70710678)
        {
            const double w = 2 * kPi * f / sr, c = std::cos (w), al = std::sin (w) / (2 * q), a0 = 1 + al;
            b0 = (1 - c) / 2 / a0; b1 = (1 - c) / a0; b2 = b0; a1 = -2 * c / a0; a2 = (1 - al) / a0;
        }
        void setHp (double sr, double f, double q = 0.70710678)
        {
            const double w = 2 * kPi * f / sr, c = std::cos (w), al = std::sin (w) / (2 * q), a0 = 1 + al;
            b0 = (1 + c) / 2 / a0; b1 = -(1 + c) / a0; b2 = b0; a1 = -2 * c / a0; a2 = (1 - al) / a0;
        }
        void setBp (double sr, double f, double q)
        {
            const double w = 2 * kPi * f / sr, c = std::cos (w), al = std::sin (w) / (2 * q), a0 = 1 + al;
            b0 = al / a0; b1 = 0; b2 = -al / a0; a1 = -2 * c / a0; a2 = (1 - al) / a0;
        }
        // BS.1770 K-weighting at any sample rate (as Loudmark)
        void setKShelf (double fs)
        {
            const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
            const double K = std::tan (kPi * f0 / fs), Vh = std::pow (10.0, G / 20.0), Vb = std::pow (Vh, 0.4996667741545416);
            const double a0 = 1.0 + K / Q + K * K;
            b0 = (Vh + Vb * K / Q + K * K) / a0; b1 = 2.0 * (K * K - Vh) / a0; b2 = (Vh - Vb * K / Q + K * K) / a0;
            a1 = 2.0 * (K * K - 1.0) / a0; a2 = (1.0 - K / Q + K * K) / a0;
        }
        void setKHp (double fs)
        {
            const double f0 = 38.13547087602444, Q = 0.5003270373238773;
            const double K = std::tan (kPi * f0 / fs), a0 = 1.0 + K / Q + K * K;
            b0 = 1.0; b1 = -2.0; b2 = 1.0; a1 = 2.0 * (K * K - 1.0) / a0; a2 = (1.0 - K / Q + K * K) / a0;
        }
    };

    //==========================================================================
    // The scanned map: lines keyed by host timeline position, their ride frames, the stretches scanned.
    struct MapLine
    {
        uint32_t id = 0;
        int64_t start = 0;          // map samples (host timeline at the map's sample rate)
        int32_t len = 0;
        float L = -70.0f, T = 0.0f, f0lg = 0.0f;   // raw features (saved)
        uint8_t type = ltVoiced, flags = 0;
        float nudge = 0.0f;         // saved
        int32_t fr0 = 0, nf = 0;    // ride frames in the pool (saved)
        float pred = 0.0f, E = 0.0f, G = 0.0f;     // derived from the features and the parameters
    };
    struct MapData
    {
        std::vector<MapLine> lines;
        std::vector<int8_t> dev;    // per 10 ms frame: smoothed word level against its line (0.5 dB steps)
        std::vector<uint8_t> lev;   // per 10 ms frame: the input's K-weighted level (the print Auto checks the audio against; 0 = none)
        int n = 0, nFrames = 0, nCover = 0;
        int64_t cover[kMaxCover][2] = {};
        double sr = 0.0;
        int hop = 0, preroll = 0;
        uint32_t nextId = 1;
        void alloc() { lines.assign ((size_t) kMaxLines, MapLine{}); dev.assign ((size_t) kMaxMapFrames, 0); lev.assign ((size_t) kMaxMapFrames, 0); }
        void clear() { n = 0; nFrames = 0; nCover = 0; sr = 0.0; hop = 0; preroll = 0; }
    };
    // Kept through the kit's Lock Randomness restart (dsp = *pristine): its assignment keeps its own content.
    struct MapStore
    {
        MapData map, staged;
        std::atomic<bool> stagedReady { false };
        MapStore() { map.alloc(); staged.alloc(); }
        MapStore (const MapStore& o) : map (o.map) { staged.alloc(); }
        MapStore& operator= (const MapStore&) { return *this; }
    };

    //==========================================================================
    class Dsp
    {
    public:
        using View = hrl::View;

        // commands (proc.sendCommand)
        enum Command { cmdClearMap = 0, cmdMatchLine = 1, cmdResetAnalysis = 2, cmdClearNudges = 3 };
        // events (proc.postEvent (type, a, b, c))
        enum Event { evNudge = 1, evDeleteLine = 2 };   // evNudge: a = line id, b = nudge dB (absolute, +-6); evDeleteLine: a = line id

        static constexpr int kFR = 512;          // frame ring (5.12 s)
        static constexpr int kLineFrames = 6000; // longest line (60 s; a longer one is split)
        static constexpr int kRefLines = 16;     // live references: the last 16 lines
        static constexpr int kLive = 16;         // live line ring (renderer)
        static constexpr int kDevHalf = 12;      // ride: word level over +-120 ms of voiced frames
        static constexpr int kSmoothHalf = 10;   // ... smoothed over +-100 ms
        static constexpr int kTpD = 6;           // true-peak interpolator delay (12 taps per phase)

        Dsp() { for (int i = 0; i < kNumParams; ++i) { last[i] = -1e30f; cur[i] = kParams[i].def; } }

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            H = std::max (16, (int) std::lround (0.01 * sr));
            preroll = (int) std::lround (0.03 * sr);
            hang = (int) std::lround (0.06 * sr);
            LAl = std::max (1, (int) std::lround (0.002 * sr));
            laMax = (int) std::lround (kLatencySeconds[2] * sr);
            setLaIndex (laIdx);
            dMask = nextPow2 (laMax + H + 4) - 1;
            for (int c = 0; c < MaxCh; ++c) { dly[c].assign ((size_t) dMask + 1, 0.0f); tpH[c].fill (0.0); }
            posRing.assign ((size_t) dMask + 1, -1);
            limMask = nextPow2 (LAl + 2) - 1;
            for (int c = 0; c < MaxCh; ++c) lim[c].assign ((size_t) limMask + 1, 0.0);
            dqV.assign ((size_t) limMask + 2, 0.0); dqI.assign ((size_t) limMask + 2, 0); mHist.assign ((size_t) limMask + 1, 1.0);
            frames.assign ((size_t) kFR, Frame{});
            lkp.assign ((size_t) kLineFrames, 0.0f); lhb.assign ((size_t) kLineFrames, 0.0f); lvb.assign ((size_t) kLineFrames, 0.0f);
            psum.assign ((size_t) kLineFrames + 1, 0.0); pcnt.assign ((size_t) kLineFrames + 1, 0);
            lf0.assign ((size_t) kLineFrames, 0.0f); lfl.assign ((size_t) kLineFrames, 0); ldev.assign ((size_t) kLineFrames, 0.0f);
            ldevOk.assign ((size_t) kLineFrames, 0); ldevS.assign ((size_t) kLineFrames, 0.0f);
            feat.assign ((size_t) kMaxLines + kRefLines + 1, LineFeat{}); scratch.assign ((size_t) kMaxLines + kRefLines + 1, 0.0f);

            // detector filters
            const double bc[6] = { 200, 400, 800, 1600, 3200, 6400 };
            for (int j = 0; j < 6; ++j) bands[j].setBp (sr, std::min (bc[j], 0.42 * sr), 1.41);
            lo100.setLp (sr, 100.0); hp80.setHp (sr, 80.0);
            for (int c = 0; c < MaxCh; ++c) { kS[c].setKShelf (sr); kH[c].setKHp (sr); oS[c].setKShelf (sr); oH[c].setKHp (sr); }
            dec = std::max (1, (int) std::lround (sr / 8000.0));
            fsP = sr / dec;
            dl1.setLp (sr, 0.4 * fsP, 0.5412); dl2.setLp (sr, 0.4 * fsP, 1.3066);
            Wp = (int) std::lround (0.03 * fsP);
            lagMin = std::max (4, (int) std::floor (fsP / 400.0)); lagMax = (int) std::ceil (fsP / 70.0);
            pMask = nextPow2 (Wp + lagMax + 8) - 1;
            pring.assign ((size_t) pMask + 1, 0.0);
            rbuf.assign ((size_t) lagMax + 3, 0.0);
            // true-peak interpolator: windowed sinc, phases 1/4, 2/4, 3/4 between x[n-6] and x[n-5]
            for (int k = 1; k < 4; ++k)
                for (int j = 0; j < 12; ++j)
                {
                    const double d = (double) (kTpD - j) + k / 4.0;   // tap j holds x[n - j]; target time n - 6 + k/4
                    const double s = std::abs (d) < 1e-12 ? 1.0 : std::sin (kPi * d) / (kPi * d);
                    const double w = 0.5 + 0.5 * std::cos (kPi * d / 6.5);
                    tpC[k - 1][j] = s * w;
                }
            goC = 1.0 - std::exp (-1.0 / (0.01 * sr));
            limRel = 1.0 - std::exp (-1.0 / (0.08 * sr));
            cFast = 1.0 - std::exp (-1.0 / (0.005 * sr));
            cFall = 1.0 - std::exp (-1.0 / (0.06 * sr));
            cLate = 1.0 - std::exp (-1.0 / (0.05 * sr));
            wStep = 1.0 / (0.05 * sr);
            for (int i = 0; i < kNumParams; ++i) last[i] = -1e30f;
            reset();
        }

        void reset()
        {
            resetAudio();
            resetAnalysis();
            noiseInit = false;
        }

        int getLatencySamples() const { return latency; }
        int maxLatencySamples() const { return laMax + kTpD + LAl; }
        double latencyMs (int idx) const { return 1000.0 * ((int) std::lround (kLatencySeconds[std::clamp (idx, 0, 2)] * sr) + kTpD + LAl) / sr; }
        void setOutput (sk::OutMode m, double) { outMode = m; }
        // the kit says which slots the host has (quad = L R Ls Rs: no centre to lead with)
        void setLayoutMask (int mask) { lay.set (mask); }
        void regenerate (unsigned int) {}

        // optional kit hook: the host's timeline position of this block's first sample
        void setPlayhead (long long samplePos, bool valid) { hostPos = samplePos; hostValid = valid; }

        void command (int c)
        {
            if (c == cmdClearMap) { store.map.clear(); mapDirty = true; cacheI = -1; cacheC = -1; chkId = 0; staleCount = 0; mapFull = false; nPend = 0; }
            else if (c == cmdMatchLine) matchLine();
            else if (c == cmdResetAnalysis) resetAnalysis();
            else if (c == cmdClearNudges) { for (int i = 0; i < store.map.n; ++i) store.map.lines[(size_t) i].nudge = 0.0f; mapDirty = true; }
        }

        void event (int type, float a, float b, float)
        {
            MapData& m = store.map;
            const uint32_t id = (uint32_t) std::lround (a);
            for (int i = 0; i < m.n; ++i)
                if (m.lines[(size_t) i].id == id)
                {
                    if (type == evNudge) { m.lines[(size_t) i].nudge = std::clamp (std::round (b * 10.0f) / 10.0f, -6.0f, 6.0f); mapDirty = true; }
                    else if (type == evDeleteLine) { removeLine (i); mapDirty = true; }
                    return;
                }
        }

        void setParams (const float* v)
        {
            // a state restore staged by loadExtra (message thread) lands here
            if (store.stagedReady.load (std::memory_order_acquire))
            {
                std::swap (store.map.lines, store.staged.lines);
                std::swap (store.map.dev, store.staged.dev);
                std::swap (store.map.lev, store.staged.lev);
                MapData& m = store.map; const MapData& s = store.staged;
                m.n = s.n; m.nFrames = s.nFrames; m.nCover = s.nCover; m.sr = s.sr; m.hop = s.hop; m.preroll = s.preroll; m.nextId = s.nextId;
                for (int i = 0; i < kMaxCover; ++i) { m.cover[i][0] = s.cover[i][0]; m.cover[i][1] = s.cover[i][1]; }
                store.stagedReady.store (false, std::memory_order_release);
                mapDirty = true; cacheI = -1; cacheC = -1; nPend = 0;
            }

            bool changed = false;
            for (int i = 0; i < kNumParams; ++i) if (v[i] != last[i]) { changed = true; break; }
            if (! changed) return;
            auto ch = [&] (int i) { return v[i] != last[i]; };
            if (ch (pTarget) || ch (pSpec) || ch (pCharacter) || ch (pKeep) || ch (pLevel) || ch (pMaxBoost) || ch (pMaxCut))
            {
                mapDirty = true;
                if (last[0] > -1e29f) paramRecent = 30;   // live lines follow a change quickly (0.3 s)
            }
            // Auto: a new Line gap splits lines differently: the map's lines are learned again (played live until then)
            if (ch (pLineGap) && last[pLineGap] > -1e29f && std::lround (v[pMode]) == kModeAuto && store.map.n > 0)
            {
                for (int i = 0; i < store.map.n; ++i) store.map.lines[(size_t) i].flags |= lfRelearn;
                ++mapSerial;
            }
            for (int i = 0; i < kNumParams; ++i) { last[i] = v[i]; cur[i] = v[i]; }
            gp = gainParams (v);
            ride = std::clamp (v[pRide] / 100.0, 0.0, 1.0);
            rideN = v[pRideRange];
            pauseCap = v[pPauseLift];
            gapF = std::max (1, (int) std::lround (v[pLineGap] * 100.0));
            ceilLin = v[pCeiling] >= 0.0f ? 1.0 : std::pow (10.0, v[pCeiling] / 20.0);
            outT = v[pOutput] == 0.0f ? 1.0 : std::pow (10.0, v[pOutput] / 20.0);
            mode = std::clamp ((int) std::lround (v[pMode]), 0, 2);
            modeScanned = mode == kModeScanned; modeAuto = mode == kModeAuto;
            scanParam = v[pScan] > 0.5f;
            const int li = std::clamp ((int) std::lround (v[pLatency]), 0, 2);
            if (li != laIdx) { setLaIndex (li); resetAudio(); }
        }

        // the kit's stereo entry
        inline void process (double inL, double inR, double* out)
        {
            const double in[MaxCh] = { inL, inR, 0, 0, 0, 0, 0, 0 };
            processMulti (in, 2, out);
        }

        // every input channel in kit order (L R C LFE Ls Rs Lsr Rsr); numIn = 1, 2, 6 or 8
        inline void processMulti (const double* in, int numIn, double* out)
        {
            const int want = lay.channelsFor (numIn);
            if (want != nch) { nch = want; resetAudio(); }
            if (mapDirty) recomputeMap();

            // host position of this input sample; a jump (seek, loop, stop) cuts the open line
            const int64_t pos = hostValid ? (int64_t) hostPos++ : -1;
            const bool jump = (pos >= 0) != (lastInPos >= 0) || (pos >= 0 && pos != lastInPos + 1);
            if (jump && started) inputJump();
            if (jump) runStartNow = now;
            lastInPos = pos; started = true;
            // Scanned: a pass while Scan is on; Auto: a pass whenever the transport plays
            const bool wantScan = pos >= 0 && ((modeScanned && scanParam) || modeAuto);
            if (scanOpen && (! wantScan || passAuto != modeAuto)) closePass();
            if (wantScan && ! scanOpen) openPass (pos);
            if (scanOpen) passLast = pos;

            // detector
            double det = 0.0;
            if (lay.hasC) det = in[2];
            else { for (int c = 0; c < nch; ++c) det += in[c]; det /= lay.count; }   // 5.1 and 7.1 lead with the centre; mono, stereo and quad use the mean
            if (lay.hasC) { const double k = kH[0].run (kS[0].run (in[2])); aK += k * k; }
            else for (int c = 0; c < nch; ++c) { const double k = kH[c].run (kS[c].run (in[c])); aK += k * k; }
            for (int j = 0; j < 6; ++j) { const double y = bands[j].run (det); aB[j] += y * y; }
            { const double y = lo100.run (det); aLo += y * y; }
            {
                const double y = hp80.run (det); aHp += y * y;
                const bool sg = y >= 0.0; if (sg != zSign) { ++zc; zSign = sg; }
            }
            {
                const double y = dl2.run (dl1.run (det));
                if (++decCnt >= dec) { decCnt = 0; pring[(size_t) (pW & pMask)] = y; ++pW; }
            }

            // look-ahead delay
            const int wi = (int) (now & dMask);
            for (int c = 0; c < nch; ++c) dly[c][(size_t) wi] = (float) in[c];
            posRing[(size_t) wi] = pos;

            if (++fPos >= H) { fPos = 0; doFrame(); }

            // the delayed sample and its host position
            const int64_t u = now - LA;
            double x[MaxCh];
            int64_t q = -1;
            if (u >= 0)
            {
                const int ri = (int) (u & dMask);
                for (int c = 0; c < nch; ++c) x[c] = (double) dly[c][(size_t) ri];
                q = posRing[(size_t) ri];
            }
            else for (int c = 0; c < nch; ++c) x[c] = 0.0;

            // the gain (dB): Live always runs; the map takes over where it covers the position
            const double liveDb = renderLive (u);
            double mapDb = 0.0;
            bool cov = false;
            double qm = -1.0;
            if (q >= 0 && store.map.n >= 0 && store.map.sr > 0.0)
            {
                qm = store.map.sr == sr ? (double) q : (double) q * (store.map.sr / sr);
                cov = modeScanned ? (! scanOpen && covered (qm)) : (modeAuto && autoUsable (qm));
            }
            const double wT = cov ? 1.0 : 0.0;
            const bool outJump = (q >= 0) != (lastOutQ >= 0) || (q >= 0 && q != lastOutQ + 1);
            lastOutQ = q;
            if (outJump) wMap = wT;
            else if (wMap != wT) { wMap += wT > wMap ? wStep : -wStep; if (wMap < 0.0) wMap = 0.0; if (wMap > 1.0) wMap = 1.0; if (std::abs (wMap - wT) < wStep) wMap = wT; }
            if (wMap > 0.0) mapDb = mapGainDb (qm);
            const double gdb = wMap == 1.0 ? mapDb : (wMap == 0.0 ? liveDb : liveDb + (mapDb - liveDb) * wMap);
            const double lin = gdb == 0.0 ? 1.0 : std::exp (gdb * 0.11512925464970229);
            if (go != outT) { go += (outT - go) * goC; if (std::abs (outT - go) < 1e-9) go = outT; }
            const double g = lin * go;
            nowGainDb = gdb; nowCovered = cov; nowQm = qm;
            if (modeScanned && q >= 0 && ! cov && ! scanOpen) notScanned += 1.0 / sr; else if (q >= 0 || ! modeScanned) notScanned = 0.0;

            // true-peak limiter (linked): 4x interpolated peaks, look-ahead LAl
            double pk = 0.0, z[MaxCh];
            for (int c = 0; c < nch; ++c)
            {
                const double y = g == 1.0 ? x[c] : x[c] * g;
                auto& h = tpH[c];
                for (int j = 11; j > 0; --j) h[(size_t) j] = h[(size_t) j - 1];
                h[0] = y;
                z[c] = h[(size_t) kTpD];
                double m = std::abs (z[c]);
                for (int k = 0; k < 3; ++k)
                {
                    double s = 0; for (int j = 0; j < 12; ++j) s += tpC[k][j] * h[(size_t) j];
                    m = std::max (m, std::abs (s));
                }
                pk = std::max (pk, m);
            }
            const double r = pk > ceilLin ? ceilLin / pk : 1.0;
            const double gl = limiterGain (r);
            nowLimit = gl;
            const int lw = (int) (now & limMask), lr = (int) ((now - LAl) & limMask);
            double o[MaxCh];
            for (int c = 0; c < nch; ++c)
            {
                lim[c][(size_t) lw] = z[c];
                o[c] = gl == 1.0 ? lim[c][(size_t) lr] : lim[c][(size_t) lr] * gl;
            }

            // output speech loudness (frames aligned to the input frames they came from)
            if (lay.hasC) { const double k = oH[0].run (oS[0].run (o[2])); aOut += k * k; }
            else for (int c = 0; c < nch; ++c) { const double k = oH[c].run (oS[c].run (o[c])); aOut += k * k; }
            if (++oPos >= H) { oPos = 0; outFrame(); }

            for (int c = 0; c < sk::MaxOut; ++c) out[c] = 0.0;
            if (outMode == sk::OutMode::stereo || outMode == sk::OutMode::binaural)
            {
                if (nch == 1) { out[0] = out[1] = o[0]; }
                else if (nch == 2) { out[0] = o[0]; out[1] = o[1]; }
                else
                {
                    const double k = 0.70710678;
                    out[0] = o[0] + k * o[2] + k * o[4] + (nch > 6 ? k * o[6] : 0.0);
                    out[1] = o[1] + k * o[2] + k * o[5] + (nch > 6 ? k * o[7] : 0.0);
                }
            }
            else if (outMode == sk::OutMode::surround51 && nch == 8)
            {
                for (int c = 0; c < 6; ++c) out[c] = o[c];
                out[4] += 0.70710678 * o[6]; out[5] += 0.70710678 * o[7];
            }
            else if (nch == 1) { out[0] = out[1] = o[0]; }
            else for (int c = 0; c < nch; ++c) out[c] = o[c];
            ++now;
        }

        void fillView (View& v) const
        {
            v.gainDb = (float) nowGainDb; v.baseDb = (float) nowBase; v.rideDb = (float) nowRide;
            v.limitDb = (float) (-20.0 * std::log10 (std::max (nowLimit, 1e-6)));
            v.speech = speechNow; v.inLine = nowInLine;
            v.inSpeechLufs = (float) std::max (-70.0, lufsOf (stIn)); v.outSpeechLufs = (float) std::max (-70.0, lufsOf (stOut));
            v.inDialogLufs = dlgInN > 0 ? (float) std::max (-70.0, lufsOf (dlgIn / dlgInN)) : -70.0f;
            v.outDialogLufs = dlgOutN > 0 ? (float) std::max (-70.0, lufsOf (dlgOut / dlgOutN)) : -70.0f;
            v.floorDb = (float) noiseFloor; v.targetDb = gp.target;
            v.lastLufs = lastL; v.lastGainDb = lastG; v.lastEffort = lastE;
            v.matchTarget = matchT; v.matchSerial = matchSerial;
            for (int i = 0; i < kRecent; ++i)
            {
                v.recent[i] = recent[i];
                LineInfo& l = v.recent[i];
                l.offDb = (l.lufs + l.gainDb - l.nudgeDb) - (gp.target + gp.keep * l.effort);
            }
            v.recentHead = recentHead; v.recentCount = recentCount;
            const MapData& m = store.map;
            if (v.mapSerial != mapSerial)
            {
                for (int i = 0; i < m.n; ++i) v.map[i] = infoOf (m.lines[(size_t) i], m);
                v.mapCount = m.n; v.mapSerial = mapSerial; v.mapSampleRate = m.sr;
                v.coverCount = m.nCover;
                for (int i = 0; i < m.nCover; ++i) { v.cover[i][0] = m.cover[i][0]; v.cover[i][1] = m.cover[i][1]; }
                v.refLufs = mapRefs.L; v.refTilt = mapRefs.T; v.refF0 = mapRefs.F > 0.0f ? (float) std::exp2 (mapRefs.F) : 0.0f;
            }
            v.mapFull = mapFull;
            v.playPos = nowQm >= 0.0 ? (int64_t) nowQm : -1; v.posValid = nowQm >= 0.0; v.covered = nowCovered; v.usingMap = wMap > 0.5;
            v.scanning = scanOpen && ! passAuto; v.learning = scanOpen && passAuto; v.mode = mode; v.scanPassSerial = scanPassSerial;
            v.staleCount = staleCount;
            v.seconds = seconds; v.notScannedSeconds = notScanned;
            v.latency = latency; v.latencyMs = (float) (1000.0 * latency / sr);
            v.serial = v.serial + 1;
        }

        //======================================================================
        // Session state: the map (Gauntlet's pattern; message thread, under the kit's lock)
        std::string saveExtra() const
        {
            const MapData& m = store.map;
            if (m.n == 0 && m.nCover == 0) return {};
            std::string s;
            s.reserve ((size_t) (m.n * 96 + m.nFrames + 256));
            char b[256];
            std::snprintf (b, sizeof (b), "HRL2 %.17g %d %d %u %d %d\n", m.sr, m.hop, m.preroll, (unsigned) m.nextId, m.n, m.nCover); s += b;
            for (int i = 0; i < m.nCover; ++i) { std::snprintf (b, sizeof (b), "C %lld %lld\n", (long long) m.cover[i][0], (long long) m.cover[i][1]); s += b; }
            for (int i = 0; i < m.n; ++i)
            {
                const MapLine& l = m.lines[(size_t) i];
                std::snprintf (b, sizeof (b), "L %u %lld %d %d %d %.9g %.9g %.9g %.9g %d |", (unsigned) l.id, (long long) l.start, l.len, (int) l.type,
                               (int) (l.flags & (lfCut | lfRelearn)), (double) l.L, (double) l.T, (double) l.f0lg, (double) l.nudge, l.nf);
                s += b;
                for (int k = 0; k < l.nf; ++k) s += (char) ('0' + (m.dev[(size_t) (l.fr0 + k)] + 32));
                s += '|';
                static const char hx[] = "0123456789abcdef";
                for (int k = 0; k < l.nf; ++k) { const uint8_t q = m.lev[(size_t) (l.fr0 + k)]; s += hx[q >> 4]; s += hx[q & 15]; }
                s += '\n';
            }
            return s;
        }

        bool loadExtra (const std::string& text)
        {
            if (store.stagedReady.load (std::memory_order_acquire)) return false;
            MapData& m = store.staged;
            m.clear();
            if (! text.empty())
            {
                const char* p = text.c_str();
                double srr = 0; int hop = 0, pre = 0, n = 0, nc = 0; unsigned nid = 1; int used = 0;
                int ver = 0;
                if (std::sscanf (p, "HRL%d %lf %d %d %u %d %d\n%n", &ver, &srr, &hop, &pre, &nid, &n, &nc, &used) >= 7 && (ver == 1 || ver == 2) && srr > 0 && hop > 0)
                {
                    m.sr = srr; m.hop = hop; m.preroll = pre; m.nextId = nid;
                    p += used;
                    for (int i = 0; i < nc && *p == 'C'; ++i)
                    {
                        long long a = 0, e = 0; used = 0;
                        if (std::sscanf (p, "C %lld %lld\n%n", &a, &e, &used) < 2 || used == 0) break;
                        p += used;
                        if (m.nCover < kMaxCover) { m.cover[m.nCover][0] = a; m.cover[m.nCover][1] = e; ++m.nCover; }
                    }
                    for (int i = 0; i < n && *p == 'L'; ++i)
                    {
                        unsigned id = 0; long long st = 0; int len = 0, ty = 0, fl = 0, nf = 0; double L = 0, T = 0, F = 0, nu = 0; used = 0;
                        if (std::sscanf (p, "L %u %lld %d %d %d %lf %lf %lf %lf %d |%n", &id, &st, &len, &ty, &fl, &L, &T, &F, &nu, &nf, &used) < 10 || used == 0) break;
                        p += used;
                        if (nf < 0) nf = 0;
                        if (m.n >= kMaxLines || m.nFrames + nf > kMaxMapFrames) { p += nf; while (*p != 0 && *p != '\n') ++p; if (*p == '\n') ++p; continue; }
                        MapLine& l = m.lines[(size_t) m.n];
                        l = MapLine{};
                        l.id = id; l.start = st; l.len = len; l.type = (uint8_t) (ty == 1 ? ltWhisper : ltVoiced); l.flags = (uint8_t) (fl & (lfCut | lfRelearn));
                        l.L = (float) L; l.T = (float) T; l.f0lg = (float) F; l.nudge = (float) nu; l.fr0 = m.nFrames; l.nf = 0;
                        for (int k = 0; k < nf && p[k] != 0 && p[k] != '\n' && p[k] != '|'; ++k) { m.dev[(size_t) (m.nFrames + k)] = (int8_t) std::clamp ((int) p[k] - '0' - 32, -32, 31); m.lev[(size_t) (m.nFrames + k)] = 0; ++l.nf; }
                        p += l.nf;
                        if (*p == '|')   // HRL2: the loudness print, two hex digits a frame
                        {
                            ++p;
                            auto hv = [] (char c) { return c >= '0' && c <= '9' ? c - '0' : (c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1); };
                            for (int k = 0; k < l.nf; ++k)
                            {
                                const int a = hv (p[0]), b2 = a < 0 ? -1 : hv (p[1]);
                                if (a < 0 || b2 < 0) break;
                                m.lev[(size_t) (m.nFrames + k)] = (uint8_t) (a * 16 + b2);
                                p += 2;
                            }
                        }
                        m.nFrames += l.nf;
                        ++m.n;
                        while (*p != 0 && *p != '\n') ++p;
                        if (*p == '\n') ++p;
                    }
                }
            }
            store.stagedReady.store (true, std::memory_order_release);
            return true;
        }

        // for tests and the editor's offline checks
        const MapData& map() const { return store.map; }
        int lineFrameSamples() const { return H; }
        double nowGain() const { return nowGainDb; }
        bool scanning() const { return scanOpen; }
        void finishScan() { if (scanOpen) closePass(); }   // renderTake: the end of the file ends the pass
        void restartKeepMap() { resetAudio(); resetAnalysis(); }
        // tests: a frame's class bits (1 active, 2 voiced, 4 whisper, 8 S, 16 pop, 32 speech, 64 held tone) and K power
        int frameFlags (int64_t f, float* kp = nullptr) const
        {
            if (f < 0 || f >= fIdx || f < fIdx - kFR + 1) return -1;
            const Frame& fr = frames[(size_t) (f & (kFR - 1))];
            if (kp != nullptr) *kp = fr.kp;
            return fr.fl;
        }

    private:
        //======================================================================
        struct Frame
        {
            float kp = 0, eb = -120, v = 0, hb = 0, s = 0, f0lg = 0, r = 0, dev = 0, devS = 0;
            uint8_t fl = 0;
            bool devOk = false, devSOk = false;
            int32_t seq = -1;
        };
        enum FrameFlag : uint8_t { fActive = 1, fVoiced = 2, fWhisper = 4, fSib = 8, fPop = 16, fSpeech = 32, fSteady = 64 };

        struct CurLine
        {
            bool open = false, confirmed = false, cut = false, headCut = false;   // headCut: it began right after a jump (heard in part)
            int32_t seq = 0;
            int64_t f0 = 0, lastSpeech = 0, lastVW = -1, s = 0, hostStart = -1;
            int n = 0, voiced = 0, whisper = 0, wsyl = 0;
            bool wUp = false; float wMin = 0, wMax = 0;
            int64_t slot = -1;          // live ring counter
            int ageF = 0;               // speech frames seen
            float L = -70, Lv = -70, T = 0, f0lg = 0, pred = 0, E = 0, gEst = 0;
            uint8_t type = ltVoiced;
            uint32_t pass = 0;          // the scan pass it was opened in (0 = none)
        };
        struct LiveLine { int32_t seq = -1; int64_t s = 0, e = INT64_MAX; double B = 0; float Lv = -70; uint8_t type = ltVoiced; };

        //======================================================================
        void setLaIndex (int li)
        {
            laIdx = li;
            LA = (int) std::lround (kLatencySeconds[li] * sr);
            latency = LA + kTpD + LAl;
        }

        void resetAudio()
        {
            for (int c = 0; c < MaxCh; ++c) { std::fill (dly[c].begin(), dly[c].end(), 0.0f); tpH[c].fill (0.0); std::fill (lim[c].begin(), lim[c].end(), 0.0); }
            std::fill (posRing.begin(), posRing.end(), (int64_t) -1);
            for (auto& f : frames) f = Frame{};
            for (auto* b : { &bands[0], &bands[1], &bands[2], &bands[3], &bands[4], &bands[5], &lo100, &hp80, &dl1, &dl2 }) b->reset();
            for (int c = 0; c < MaxCh; ++c) { kS[c].reset(); kH[c].reset(); oS[c].reset(); oH[c].reset(); }
            std::fill (pring.begin(), pring.end(), 0.0);
            pW = 0; decCnt = 0; aK = aLo = aHp = aOut = 0; for (double& a : aB) a = 0; zc = 0; zSign = false;
            now = 0; fPos = 0; oPos = 0; fIdx = 0;
            cl = CurLine{}; seqNext = 1;
            liveCount = 0; for (auto& l : live) l = LiveLine{};
            rCur = -1; Gl = 0.0; pauseInit = false; pauseVal = 0.0; rampOn = false; lateEntry = false; lastRide = 0.0;
            wMap = 0.0; lastOutQ = -1; lastInPos = -1; started = false;
            if (nPend > 0) commitPend();
            if (scanOpen) { scanOpen = false; ++scanPassSerial; }
            chkId = 0; runStartNow = 0;
            go = outT;
            gL = 1.0; dqH = dqT = 0; redSum = 0.0; redCount = 0; mPos = 0; std::fill (mHist.begin(), mHist.end(), 1.0);
            runStart = 0; runMax = -120; inRun = false;
            nowGainDb = 0; nowBase = 0; nowRide = 0; nowLimit = 1; nowInLine = false; nowCovered = false; nowQm = -1; speechNow = false;
            notScanned = 0.0;
        }

        void resetAnalysis()
        {
            for (auto& l : recent) l = LineInfo{};
            recentHead = recentCount = 0;
            refN = 0; refHead = 0; lref = Refs{};
            dlgIn = dlgOut = 0; dlgInN = dlgOutN = 0; stIn = stOut = 1e-12;
            seconds = 0.0;
        }

        //======================================================================
        // one 10 ms frame of the undelayed input
        void doFrame()
        {
            const int64_t f = fIdx++;
            seconds += H / sr;
            const double iH = 1.0 / H;
            Frame fr;
            fr.kp = (float) (aK * iH);
            double bp[6]; for (int j = 0; j < 6; ++j) bp[j] = aB[j] * iH;
            const double loP = aLo * iH, hpP = aHp * iH;
            const double zr = zc * iH;
            aK = aLo = aHp = 0; for (double& a : aB) a = 0; zc = 0;
            fr.v = (float) (bp[0] + bp[1] + bp[2]); fr.hb = (float) (bp[3] + bp[4]); fr.s = (float) bp[5];
            fr.eb = (float) dbp (hpP);
            double f0 = 0.0;
            fr.r = (float) pitch (f0);
            fr.f0lg = f0 > 0.0 ? (float) std::log2 (f0) : 0.0f;

            // noise floor: minimum statistics of the smoothed frame energy (8 x 0.375 s)
            if (! noiseInit) { es = fr.eb; for (double& m : subMin) m = es; subCur = es; subCnt = 0; subI = 0; noiseFloor = es; statFloor = es; ebH.fill (es); noiseInit = true; }
            es = 0.7 * es + 0.3 * fr.eb;
            subCur = std::min (subCur, es);
            if (++subCnt >= 37) { subMin[subI] = subCur; subI = (subI + 1) % 8; subCur = es; subCnt = 0; }
            double mn = subCur; for (double m : subMin) mn = std::min (mn, m);
            // a stationary stretch (300 ms within 1.5 dB) is noise: the floor rises to it at once
            // (after digital silence, a jump, or a louder room) instead of waiting for the 3 s minimum
            ebH[(size_t) (f % 30)] = fr.eb;
            if (f >= 29)
            {
                double mu = 0, v2 = 0; for (double e : ebH) mu += e; mu /= 30.0;
                for (double e : ebH) v2 += (e - mu) * (e - mu);
                if (std::sqrt (v2 / 30.0) < 1.5 && mu - 1.5 > statFloor) statFloor += (mu - 1.5 - statFloor) * 0.2;
            }
            statFloor = std::min (statFloor, es);
            noiseFloor = std::max ({ -100.0, mn, statFloor });

            // frame class
            const bool active = fr.eb > noiseFloor + 6.0 && fr.eb > -72.0;
            const bool pop = active && loP > 3.0 * fr.v;
            const bool sib = active && (fr.s > 0.5 * fr.v || zr > 0.3);
            bool voiced = active && fr.r >= 0.6f && ! pop && ! sib;
            // a voiced run of 1.5 s without a 6 dB dip is a held tone (music, drone), not speech
            if (voiced)
            {
                if (! inRun || fr.eb < runMax - 6.0) { inRun = true; runStart = f; runMax = fr.eb; }
                runMax = std::max (runMax, (double) fr.eb);
            }
            else inRun = false;
            const bool steady = voiced && f - runStart > 150;
            if (steady) voiced = false;
            const bool whisper = active && ! voiced && ! pop && ! sib && ! steady && fr.eb > noiseFloor + 9.0;
            fr.fl = (uint8_t) ((active ? fActive : 0) | (voiced ? fVoiced : 0) | (whisper ? fWhisper : 0) | (sib ? fSib : 0) | (pop ? fPop : 0) | (steady ? fSteady : 0));
            const bool speech = active && ! steady;
            if (speech) fr.fl |= fSpeech;
            speechNow = speech;
            if (voiced) stIn += (fr.kp - stIn) * 0.0033;
            if (voiced) { dlgIn += fr.kp; ++dlgInN; }

            // lines
            if (speech && ! cl.open) openLine (f);
            fr.seq = cl.open ? cl.seq : -1;
            frames[(size_t) (f & (kFR - 1))] = fr;
            if (cl.open) lineFrame (f, fr, speech);
            if (modeAuto && scanOpen && passAuto) autoCheck (f, fr);

            // ride, two stages behind the input (needs +-kDevHalf and +-kSmoothHalf frames)
            rideDev (f - kDevHalf);
            rideSmooth (f - kDevHalf - kSmoothHalf);
            if (paramRecent > 0) --paramRecent;
        }

        // normalised autocorrelation of the decimated detector: pitch strength 0..1 and F0 (Hz)
        double pitch (double& f0)
        {
            f0 = 0.0;
            if (pW < (int64_t) (Wp + lagMax + 2)) return 0.0;
            const int64_t e = pW;
            auto X = [&] (int64_t i) { return pring[(size_t) (i & pMask)]; };
            double e0 = 0; for (int64_t n = e - Wp; n < e; ++n) e0 += X (n) * X (n);
            if (e0 < 1e-12 * Wp) return 0.0;
            double rmax = 0;
            for (int l = lagMin; l <= lagMax; ++l)
            {
                double c = 0, el = 0;
                for (int64_t n = e - Wp; n < e; ++n) { const double a = X (n - l); c += X (n) * a; el += a * a; }
                rbuf[(size_t) l] = c / std::sqrt (e0 * el + 1e-30);
                rmax = std::max (rmax, rbuf[(size_t) l]);
            }
            if (rmax <= 0.0) return 0.0;
            int bl = -1;
            for (int l = lagMin + 1; l < lagMax; ++l)
                if (rbuf[(size_t) l] >= rbuf[(size_t) l - 1] && rbuf[(size_t) l] >= rbuf[(size_t) l + 1] && rbuf[(size_t) l] >= 0.85 * rmax) { bl = l; break; }
            if (bl < 0) return rmax;
            const double a = rbuf[(size_t) bl - 1], b = rbuf[(size_t) bl], c = rbuf[(size_t) bl + 1];
            const double den = a - 2 * b + c;
            const double d = std::abs (den) > 1e-12 ? std::clamp (0.5 * (a - c) / den, -0.5, 0.5) : 0.0;
            f0 = fsP / (bl + d);
            return b;
        }

        //======================================================================
        // the open line (input side)
        void openLine (int64_t f)
        {
            cl = CurLine{};
            cl.open = true; cl.seq = seqNext++;
            cl.f0 = f; cl.lastSpeech = f;
            cl.s = f * H - preroll;
            cl.hostStart = lastInPos >= 0 ? lastInPos - (now - cl.s) : -1;
            cl.wMin = 1e9f;
            cl.pass = scanOpen ? passNo : 0;
            cl.headCut = lastInPos >= 0 && cl.s - runStartNow < (int64_t) (0.15 * sr);
        }

        void lineFrame (int64_t f, const Frame& fr, bool speech)
        {
            if (cl.n < kLineFrames)
            {
                const int i = cl.n++;
                lkp[(size_t) i] = fr.kp; lhb[(size_t) i] = fr.hb; lvb[(size_t) i] = fr.v;
                lf0[(size_t) i] = fr.r >= 0.7f ? fr.f0lg : 0.0f; lfl[(size_t) i] = fr.fl;
            }
            if (speech) { cl.lastSpeech = f; ++cl.ageF; }
            if ((fr.fl & fVoiced) != 0) ++cl.voiced;
            if ((fr.fl & (fVoiced | fWhisper)) != 0) cl.lastVW = f;
            if (! cl.confirmed && f - std::max (cl.f0, cl.lastVW) >= 30) { cl.open = false; return; }   // noise, a breath, a click: not a line
            if ((fr.fl & fWhisper) != 0)
            {
                ++cl.whisper;
                if (! cl.wUp) { cl.wMin = std::min (cl.wMin, fr.eb); if (fr.eb > cl.wMin + 6.0f) { cl.wUp = true; cl.wMax = fr.eb; ++cl.wsyl; } }
                else { cl.wMax = std::max (cl.wMax, fr.eb); if (fr.eb < cl.wMax - 6.0f) { cl.wUp = false; cl.wMin = fr.eb; } }
            }
            else if (cl.wUp) { cl.wUp = false; cl.wMin = fr.eb; }
            else cl.wMin = std::min (cl.wMin, fr.eb);

            if (! cl.confirmed && (cl.voiced >= 8 || (cl.whisper >= 60 && cl.wsyl >= 3)))
            {
                cl.confirmed = true;
                measure();
                LiveLine& ll = live[(size_t) (liveCount & (kLive - 1))];
                ll = LiveLine{}; ll.seq = cl.seq; ll.s = cl.s; ll.e = INT64_MAX; ll.B = cl.gEst; ll.Lv = cl.Lv; ll.type = cl.type;
                cl.slot = liveCount++;
                if (modeAuto && scanOpen && passAuto && cl.pass == passNo) autoNewSpeech();
            }
            else if (cl.confirmed)
            {
                measure();
                LiveLine& ll = live[(size_t) (cl.slot & (kLive - 1))];
                // one base gain per line: it converges within the first 1.5 s (6 dB/s), then only creeps (1.5 dB/s)
                const double rate = paramRecent > 0 ? 24.0 : (cl.ageF < 150 ? 6.0 : 1.5);
                const double step = rate * 0.01;
                ll.B += std::clamp ((double) cl.gEst - ll.B, -step, step);
                ll.Lv = cl.Lv; ll.type = cl.type;
            }

            if (f - cl.lastSpeech >= gapF || cl.n >= kLineFrames) closeLine (false);
        }

        // the open line's loudness, effort cues and gain from what has been seen of it.
        // L (the gain's loudness) reads like a meter on the line: BS.1770 blocks (400 ms, 100 ms
        // step, -70 / -10 gates) over the line's frames with sibilant and plosive frames left out.
        // Lv (the ride's reference) and the effort cues use the voiced (whisper) frames only.
        void measure()
        {
            cl.type = (cl.voiced >= 8 && cl.voiced * 4 >= cl.whisper) ? ltVoiced : ltWhisper;
            const uint8_t w = cl.type == ltVoiced ? fVoiced : fWhisper;
            const int nl = (int) std::min<int64_t> (cl.n, cl.lastSpeech - cl.f0 + 1);
            double sum = 0; int m = 0;
            for (int i = 0; i < nl; ++i) if ((lfl[(size_t) i] & w) != 0) { sum += lkp[(size_t) i]; ++m; }
            if (m == 0 || nl <= 0) return;
            const double gate = std::max (0.1 * sum / m, 1.17e-7);   // -10 dB under the frames' mean, -70 LUFS absolute
            double gs = 0, sH = 0, sV = 0, fs = 0; int gm = 0, fm = 0;
            for (int i = 0; i < nl; ++i)
            {
                if ((lfl[(size_t) i] & w) == 0 || lkp[(size_t) i] < gate) continue;
                gs += lkp[(size_t) i]; ++gm; sH += lhb[(size_t) i]; sV += lvb[(size_t) i];
                if (lf0[(size_t) i] > 0.0f) { fs += lf0[(size_t) i]; ++fm; }
            }
            if (gm == 0) return;
            cl.Lv = (float) std::max (-70.0, lufsOf (gs / gm));
            cl.T = (float) (dbp (sH) - dbp (sV));
            cl.f0lg = cl.type == ltVoiced && fm > 0 ? (float) (fs / fm) : 0.0f;

            // meter-like line loudness
            // an S or a pop frame counts as the quieter of the frames on either side of it (as if it were not there)
            psum[0] = 0.0; pcnt[0] = 0;
            double prevOk = -1.0; int nextAt = -1; double nextOk = -1.0;
            for (int i = 0; i < nl; ++i)
            {
                double v = lkp[(size_t) i];
                if ((lfl[(size_t) i] & (fSib | fPop)) != 0)
                {
                    if (nextAt <= i) { nextAt = i + 1; while (nextAt < nl && (lfl[(size_t) nextAt] & (fSib | fPop)) != 0) ++nextAt; nextOk = nextAt < nl ? lkp[(size_t) nextAt] : -1.0; }
                    v = prevOk < 0.0 ? (nextOk < 0.0 ? 0.0 : nextOk) : (nextOk < 0.0 ? prevOk : std::min (prevOk, nextOk));
                }
                else prevOk = v;
                psum[(size_t) i + 1] = psum[(size_t) i] + v;
                pcnt[(size_t) i + 1] = pcnt[(size_t) i] + 1;
            }
            const int B = std::min (40, nl);
            double bs = 0; int bn = 0;
            for (int a = 0; a + B <= nl; a += 10)
            {
                const int c = pcnt[(size_t) (a + B)] - pcnt[(size_t) a];
                if (c * 4 < B) continue;
                const double bp = (psum[(size_t) (a + B)] - psum[(size_t) a]) / c;
                if (bp >= 1.17e-7) { bs += bp; ++bn; }
            }
            double Lm = cl.Lv;
            if (bn > 0)
            {
                const double rg = 0.1 * bs / bn;
                double gs2 = 0; int gn = 0;
                for (int a = 0; a + B <= nl; a += 10)
                {
                    const int c = pcnt[(size_t) (a + B)] - pcnt[(size_t) a];
                    if (c * 4 < B) continue;
                    const double bp = (psum[(size_t) (a + B)] - psum[(size_t) a]) / c;
                    if (bp >= 1.17e-7 && bp >= rg) { gs2 += bp; ++gn; }
                }
                if (gn > 0) Lm = lufsOf (gs2 / gn);
            }
            cl.L = (float) std::max (-70.0, Lm);

            const LineFeat lf { cl.L, cl.T, cl.f0lg, cl.type };
            Refs r = lref;
            if (refN == 0) { r.T = cl.T; r.F = cl.f0lg; r.L = cl.L - predictEffort (lf, r, gp.character); }
            cl.pred = predictEffort (lf, r, gp.character);
            cl.E = effortPart (cl.L - r.L, cl.pred, gp.character);
            cl.gEst = lineGainDb (cl.L, cl.E, gp, 0.0f);
        }

        int64_t lineEnd() const { return std::min ((cl.lastSpeech + 1) * H + hang, now + 1); }

        void closeLine (bool cut)
        {
            if (! cl.open) return;
            cl.cut = cut;
            const int64_t e = cut ? std::min ((cl.lastSpeech + 1) * H + hang, now + 1) : (cl.lastSpeech + 1) * H + hang;
            if (cl.confirmed)
            {
                measure();
                LiveLine& ll = live[(size_t) (cl.slot & (kLive - 1))];
                ll.e = e;
                // the recent list and the live references
                LineInfo& li = recent[(size_t) (recentHead & (kRecent - 1))];
                li = LineInfo{};
                li.id = (uint32_t) cl.seq; li.start = cl.hostStart; li.length = (int32_t) (e - cl.s);
                li.lufs = cl.L; li.tilt = cl.T; li.f0Hz = cl.f0lg > 0.0f ? (float) std::exp2 (cl.f0lg) : 0.0f;
                li.pred = cl.pred; li.effort = cl.E; li.gainDb = (float) ll.B; li.outLufs = cl.L + (float) ll.B;
                li.type = cl.type; li.flags = cut ? lfCut : 0;
                recentHead = (recentHead + 1) & (kRecent - 1); recentCount = std::min (kRecent, recentCount + 1);
                lastL = cl.L; lastG = (float) ll.B; lastE = cl.E;
                refRing[(size_t) refHead] = { cl.L, cl.T, cl.f0lg, cl.type };
                refHead = (refHead + 1) % kRefLines; refN = std::min (kRefLines, refN + 1);
                for (int i = 0; i < refN; ++i) feat[(size_t) i] = refRing[(size_t) i];
                lref = computeRefs (feat.data(), refN, gp.character, scratch.data());
                if (scanOpen && cl.pass == passNo && lastInPos >= 0) insertLine (e);
            }
            cl.open = false;
        }

        // a jump of the host position (seek, loop, stop): the open line ends here
        void inputJump()
        {
            closeLine (true);
            if (scanOpen) closePass();
        }

        //======================================================================
        // scan passes
        void openPass (int64_t pos)
        {
            scanOpen = true; passAuto = modeAuto; passA = pos; passLast = pos; ++passNo; chkId = 0;
            MapData& m = store.map;
            if (m.sr != sr || m.hop != H)
            {
                if (m.n > 0 && m.sr > 0.0 && m.sr != sr) { m.clear(); }   // a map from another sample rate is not mixed with this one
                m.sr = sr; m.hop = H; m.preroll = preroll;
            }
            passFirstId = m.nextId;
        }

        void closePass()
        {
            if (! scanOpen) return;
            // a confirmed line still open is recorded as it is (cut)
            if (cl.open && cl.confirmed && cl.pass == passNo)
            {
                measure();
                insertLine (std::min ((cl.lastSpeech + 1) * H + hang, now + 1), true);
            }
            if (nPend > 0) commitPend();
            scanOpen = false;
            MapData& m = store.map;
            const int64_t a = passA, b = passLast + 1;
            if (b > a)
            {
                // Scanned: older lines that start inside this pass are replaced by it
                // (Auto keeps them: their print matched the audio, or they were dropped already)
                if (! passAuto) for (int i = m.n - 1; i >= 0; --i)
                {
                    const MapLine& l = m.lines[(size_t) i];
                    if (l.id < passFirstId && l.start >= a && l.start < b) removeLine (i);
                }
                addCover (a, b);
            }
            ++scanPassSerial;
            mapDirty = true;
        }

        void addCover (int64_t a, int64_t b)
        {
            MapData& m = store.map;
            int64_t A = a, B = b;
            int k = 0;
            for (int i = 0; i < m.nCover; ++i)
            {
                if (m.cover[i][1] < A || m.cover[i][0] > B) { m.cover[k][0] = m.cover[i][0]; m.cover[k][1] = m.cover[i][1]; ++k; }
                else { A = std::min (A, m.cover[i][0]); B = std::max (B, m.cover[i][1]); }
            }
            m.nCover = k;
            if (m.nCover >= kMaxCover)
            {
                // full: the new stretch replaces the one nearest to it
                int best = 0; for (int i = 1; i < m.nCover; ++i) if (std::abs (m.cover[i][0] - A) < std::abs (m.cover[best][0] - A)) best = i;
                for (int i = best; i + 1 < m.nCover; ++i) { m.cover[i][0] = m.cover[i + 1][0]; m.cover[i][1] = m.cover[i + 1][1]; }
                --m.nCover; mapFull = true;
            }
            int at = m.nCover;
            while (at > 0 && m.cover[at - 1][0] > A) { m.cover[at][0] = m.cover[at - 1][0]; m.cover[at][1] = m.cover[at - 1][1]; --at; }
            m.cover[at][0] = A; m.cover[at][1] = B; ++m.nCover;
            cacheC = -1;
        }

        void removeLine (int i)
        {
            MapData& m = store.map;
            if (i < 0 || i >= m.n) return;
            const int fr0 = m.lines[(size_t) i].fr0, nf = m.lines[(size_t) i].nf;
            if (nf > 0)
            {
                std::copy (m.dev.begin() + fr0 + nf, m.dev.begin() + m.nFrames, m.dev.begin() + fr0);
                m.nFrames -= nf;
                for (int k = 0; k < m.n; ++k) if (m.lines[(size_t) k].fr0 > fr0) m.lines[(size_t) k].fr0 -= nf;
                for (int k = 0; k < nPend; ++k) if (pend[k].fr0 > fr0) pend[k].fr0 -= nf;
            }
            if (nf > 0) std::copy (m.lev.begin() + fr0 + nf, m.lev.begin() + m.nFrames + nf, m.lev.begin() + fr0);
            for (int k = i; k + 1 < m.n; ++k) m.lines[(size_t) k] = m.lines[(size_t) k + 1];
            --m.n;
            cacheI = -1;
            mapChanged();
        }

        // the open line becomes a map line (its ride frames from the whole line, with its final loudness)
        void insertLine (int64_t e, bool cut = false)
        {
            MapData& m = store.map;
            const int lastI = (int) std::min<int64_t> (cl.n - 1, cl.lastSpeech - cl.f0 + hang / H);
            const int nf = std::max (0, lastI + 1);
            // overlapped older lines go (a nudge carries over to the new line that covers most of it)
            const int64_t s = cl.hostStart, len = e - cl.s;
            float carried = 0.0f;
            const bool whole = ! (cut || cl.cut || cl.headCut);
            if (passAuto)
            {
                // Auto: a line the map already holds stands (its print matched the audio, or it would
                // have been dropped); only lines heard in part, or marked to learn again, give way to a
                // whole hearing.
                bool any = false, solid = false;
                for (int i = 0; i < m.n; ++i)
                {
                    const MapLine& l = m.lines[(size_t) i];
                    if (l.id >= passFirstId || std::min (s + len, l.start + l.len) <= std::max (s, l.start)) continue;
                    any = true;
                    if ((l.flags & (lfCut | lfRelearn)) == 0) solid = true;
                }
                if (solid || (any && ! whole)) return;
                // a whole hearing of a line the map holds in part: it takes over when the pass ends, so the
                // part playing now keeps its gain (no step mid-line)
                bool partPlays = false;
                for (int i = 0; i < m.n; ++i)
                {
                    const MapLine& l = m.lines[(size_t) i];
                    if (l.id < passFirstId && std::min (s + len, l.start + l.len) > std::max (s, l.start) && (l.flags & lfRelearn) == 0) partPlays = true;
                }
                if (partPlays && nPend < kPend && m.nFrames + nf <= kMaxMapFrames) deferNext = true;
            }
            for (int i = m.n - 1; i >= 0; --i)
            {
                const MapLine& l = m.lines[(size_t) i];
                if (l.id >= passFirstId) continue;
                const int64_t ov = std::min (s + len, l.start + l.len) - std::max (s, l.start);
                if (ov > 0)
                {
                    if (l.nudge != 0.0f && ov * 2 >= std::min<int64_t> (len, l.len)) carried = l.nudge;
                    removeLine (i);
                }
            }
            if (m.n >= kMaxLines || m.nFrames + nf > kMaxMapFrames) { mapFull = true; mapChanged(); return; }

            // ride frames: word level (voiced frames, +-12) against the line, smoothed (+-10), holes filled
            const uint8_t w = cl.type == ltVoiced ? fVoiced : fWhisper;
            const double Lp = std::pow (10.0, (cl.Lv + 0.691) / 10.0);
            for (int i = 0; i < nf; ++i)
            {
                double sum = 0, mx = 0; int c = 0;
                const int k0 = std::max (0, i - kDevHalf), k1 = std::min (cl.n - 1, i + kDevHalf);
                for (int k = k0; k <= k1; ++k) if ((lfl[(size_t) k] & w) != 0) mx = std::max (mx, (double) lkp[(size_t) k]);
                for (int k = k0; k <= k1; ++k) if ((lfl[(size_t) k] & w) != 0 && lkp[(size_t) k] >= 0.1 * mx) { sum += lkp[(size_t) k]; ++c; }
                ldevOk[(size_t) i] = c > 0 ? 1 : 0;
                ldev[(size_t) i] = c > 0 ? (float) (dbp (sum / c) - dbp (Lp)) : 0.0f;
            }
            int firstOk = -1; float prev = 0.0f;
            for (int i = 0; i < nf; ++i)
            {
                double sum = 0; int c = 0;
                for (int k = std::max (0, i - kSmoothHalf); k <= std::min (nf - 1, i + kSmoothHalf); ++k) if (ldevOk[(size_t) k] != 0) { sum += ldev[(size_t) k]; ++c; }
                if (c > 0) { prev = (float) (sum / c); if (firstOk < 0) firstOk = i; }
                ldevS[(size_t) i] = prev;
            }
            for (int i = 0; i < firstOk; ++i) ldevS[(size_t) i] = ldevS[(size_t) firstOk];

            const bool defer = deferNext;
            deferNext = false;
            int at = m.n;
            if (! defer) while (at > 0 && m.lines[(size_t) at - 1].start > s) { m.lines[(size_t) at] = m.lines[(size_t) at - 1]; --at; }
            MapLine& l = defer ? pend[nPend] : m.lines[(size_t) at];
            l = MapLine{};
            l.id = m.nextId++; l.start = s; l.len = (int32_t) len; l.type = cl.type; l.flags = (uint8_t) (whole ? 0 : lfCut);
            l.L = cl.L; l.T = cl.T; l.f0lg = cl.f0lg; l.nudge = carried; l.fr0 = m.nFrames; l.nf = nf;
            for (int i = 0; i < nf; ++i)
            {
                m.dev[(size_t) (m.nFrames + i)] = (int8_t) std::clamp ((int) std::lround (ldevS[(size_t) i] * 2.0f), -32, 31);
                m.lev[(size_t) (m.nFrames + i)] = levQ (dbp (lkp[(size_t) i]));
            }
            m.nFrames += nf;
            if (defer) { deriveLine (l); ++nPend; return; }   // its frames wait at the end of the pool
            ++m.n;
            cacheI = -1;
            if (passAuto) deriveLine (l);
            mapChanged();
        }

        // Auto, the end of a pass: the whole hearings take the place of the lines held in part
        void commitPend()
        {
            MapData& m = store.map;
            for (int k = 0; k < nPend; ++k)
            {
                const int64_t s = pend[k].start, e = s + pend[k].len;
                for (int i = m.n - 1; i >= 0; --i)
                {
                    const MapLine& l = m.lines[(size_t) i];
                    const int64_t ov = std::min (e, l.start + l.len) - std::max (s, l.start);
                    if (ov <= 0) continue;
                    if (l.nudge != 0.0f && ov * 2 >= std::min<int64_t> (pend[k].len, l.len)) pend[k].nudge = l.nudge;
                    removeLine (i);   // shifts the pool (and the pending lines' frames)
                }
                if (m.n >= kMaxLines) { mapFull = true; continue; }
                int at = m.n;
                while (at > 0 && m.lines[(size_t) at - 1].start > s) { m.lines[(size_t) at] = m.lines[(size_t) at - 1]; --at; }
                m.lines[(size_t) at] = pend[k];
                ++m.n;
            }
            nPend = 0;
            cacheI = -1;
            mapDirty = true;
        }

        // the loudness print: 0.5 dB steps from -127.5 dB (0 = no print)
        static uint8_t levQ (double db) { return (uint8_t) std::clamp ((int) std::lround ((db + 127.5) * 2.0), 1, 255); }
        static double levDb (uint8_t q) { return 0.5 * q - 127.5; }

        // a map change: Scanned (and outside a pass) recomputes every gain at once; during an Auto pass the
        // gains of the lines playing stay as they are (no step mid-line) and the map is recomputed when the pass ends
        void mapChanged()
        {
            if (scanOpen && passAuto) ++mapSerial;
            else mapDirty = true;
        }

        // one new line's gain from the map's references as they are (Auto, during a pass)
        void deriveLine (MapLine& l)
        {
            const Refs& r = mapRefs.valid ? mapRefs : lref;
            const LineFeat lf { l.L, l.T, l.f0lg, l.type };
            l.pred = predictEffort (lf, r, gp.character);
            l.E = effortPart (l.L - r.L, l.pred, gp.character);
            l.G = lineGainDb (l.L, l.E, gp, l.nudge, &l.flags);
        }

        //======================================================================
        // Auto: is the map good for the output at qm? Covered, and not inside a line marked to learn
        // again or learned in this very pass (that one plays from the next pass on). A line heard in part
        // (cut by a loop end or a jump) plays from the map as it was heard, until a whole hearing replaces it.
        bool autoUsable (double qm) const
        {
            if (! covered (qm)) return false;
            const MapData& m = store.map;
            const int i = findLine (qm);
            if (i >= 0)
            {
                const MapLine& l = m.lines[(size_t) i];
                if (qm < (double) (l.start + l.len) && ((l.flags & lfRelearn) != 0 || (scanOpen && passAuto && l.id >= passFirstId))) return false;
            }
            return true;
        }

        // the map line under host position qm (no cache: the input side)
        int lineAt (double qm) const
        {
            const MapData& m = store.map;
            int lo = 0, hi = m.n - 1, r = -1;
            while (lo <= hi) { const int mid = (lo + hi) / 2; if ((double) m.lines[(size_t) mid].start <= qm) { r = mid; lo = mid + 1; } else hi = mid - 1; }
            return r >= 0 && qm < (double) (m.lines[(size_t) r].start + m.lines[(size_t) r].len) ? r : -1;
        }

        // Auto, every input frame of a pass: does the audio still match the map line's print here?
        // Compared on the frames where either is within 20 dB of the line's level; after 12 such frames
        // a mean difference over 2 dB (a gain change) or a mean absolute difference over 5 dB (other audio,
        // moved audio) drops the line, and its stretch is ridden live and learned again.
        void autoCheck (int64_t f, const Frame& fr)
        {
            MapData& m = store.map;
            if (m.sr != sr || m.hop != H || m.n == 0) return;
            const int64_t s0 = f * H;
            const int64_t pa = posRing[(size_t) (s0 & dMask)], pb = posRing[(size_t) ((s0 + H - 1) & dMask)];
            if (pa < 0 || pb != pa + H - 1) { chkId = 0; return; }
            const double hp = (double) pa + 0.5 * H;
            const int i = lineAt (hp);
            if (i < 0) { chkId = 0; return; }
            const MapLine& l = m.lines[(size_t) i];
            if (l.id >= passFirstId || l.nf <= 0) return;
            if (l.id != chkId) { chkId = l.id; chkN = 0; chkSum = chkAbs = chkEma = 0.0; }
            const double k = (hp - (double) (l.start + m.preroll)) / (double) m.hop - 0.5;
            if (k < 0.0 || k > (double) (l.nf - 1)) return;
            const int k0 = (int) std::floor (k), k1 = std::min (k0 + 1, l.nf - 1);
            const uint8_t qa = m.lev[(size_t) (l.fr0 + k0)], qb = m.lev[(size_t) (l.fr0 + k1)];
            if (qa == 0 || qb == 0) return;
            double st = levDb (qa) + (levDb (qb) - levDb (qa)) * (k - k0);
            double cu = dbp (fr.kp);
            const double ref = (double) l.L + 0.691;
            if (std::max (st, cu) < ref - 20.0) return;
            st = std::max (st, ref - 40.0); cu = std::max (cu, ref - 40.0);
            const double d = cu - st;
            ++chkN; chkSum += d; chkAbs += std::abs (d); chkEma += (std::abs (d) - chkEma) / 16.0;
            if ((chkN >= kChkMin && (std::abs (chkSum / chkN) > kChkGain || chkAbs / chkN > kChkAbs)) || (chkN >= 2 * kChkMin && chkEma > kChkEma))
                staleLine (i);
        }

        // Auto: the audio under a map line changed: drop it, ride its stretch live, learn it again
        void staleLine (int i)
        {
            MapData& m = store.map;
            const int64_t a = m.lines[(size_t) i].start, b = a + m.lines[(size_t) i].len;
            removeLine (i);
            const int64_t pad = (int64_t) (0.25 * sr);
            uncover (a - pad, b + pad);
            ++staleCount;
            chkId = 0;
        }

        // Auto: a line confirmed where the map has a pause (new audio): ride it live until the pass ends
        void autoNewSpeech()
        {
            MapData& m = store.map;
            if (m.sr != sr || cl.hostStart < 0 || lastInPos < 0) return;
            const int64_t a = cl.hostStart, b = lastInPos;
            if (! covered ((double) a) && ! covered ((double) b)) return;
            int64_t next = INT64_MAX;
            for (int i = 0; i < m.n; ++i)
            {
                const MapLine& l = m.lines[(size_t) i];
                if (l.id >= passFirstId) continue;
                if (l.start <= b && l.start + l.len > a) return;   // the map has a line here: its print is the judge
                if (l.start > b) { next = l.start; break; }
            }
            const int64_t pad = (int64_t) (0.25 * sr);
            uncover (a - pad, next == INT64_MAX ? b + (int64_t) (60.0 * sr) : next);
            ++staleCount;
        }

        // take [A, B) out of the covered stretches (a split that does not fit keeps the left part only)
        void uncover (int64_t A, int64_t B)
        {
            MapData& m = store.map;
            int64_t t[kMaxCover][2]; int k = 0;
            for (int i = 0; i < m.nCover; ++i)
            {
                const int64_t c0 = m.cover[i][0], c1 = m.cover[i][1];
                if (c1 <= A || c0 >= B) { if (k < kMaxCover) { t[k][0] = c0; t[k][1] = c1; ++k; } continue; }
                if (c0 < A && k < kMaxCover) { t[k][0] = c0; t[k][1] = A; ++k; }
                if (c1 > B && k < kMaxCover) { t[k][0] = B; t[k][1] = c1; ++k; }
            }
            for (int i = 0; i < k; ++i) { m.cover[i][0] = t[i][0]; m.cover[i][1] = t[i][1]; }
            m.nCover = k;
            cacheC = -1;
            ++mapSerial;
        }

        // the map's references and every line's gain (also after a parameter change or a nudge)
        void recomputeMap()
        {
            mapDirty = false;
            MapData& m = store.map;
            for (int i = 0; i < m.n; ++i) { const MapLine& l = m.lines[(size_t) i]; feat[(size_t) i] = { l.L, l.T, l.f0lg, l.type }; }
            mapRefs = computeRefs (feat.data(), m.n, gp.character, scratch.data());
            for (int i = 0; i < m.n; ++i)
            {
                MapLine& l = m.lines[(size_t) i];
                l.pred = predictEffort (feat[(size_t) i], mapRefs, gp.character);
                l.E = effortPart (l.L - mapRefs.L, l.pred, gp.character);
                l.G = lineGainDb (l.L, l.E, gp, l.nudge, &l.flags);
            }
            ++mapSerial;
        }

        LineInfo infoOf (const MapLine& l, const MapData& m) const
        {
            LineInfo i;
            i.id = l.id; i.start = l.start; i.length = l.len; i.lufs = l.L; i.tilt = l.T; i.f0Hz = l.f0lg > 0.0f ? (float) std::exp2 (l.f0lg) : 0.0f;
            i.pred = l.pred; i.effort = l.E; i.gainDb = l.G; i.nudgeDb = l.nudge; i.outLufs = l.L + l.G;
            i.offDb = (l.L + l.G - l.nudge) - (gp.target + gp.keep * l.E);
            i.type = l.type; i.flags = l.flags;
            (void) m;
            return i;
        }

        //======================================================================
        // map lookup (a pure function of the position, the map and the parameters)
        bool covered (double qm) const
        {
            const MapData& m = store.map;
            if (cacheC >= 0 && cacheC < m.nCover && qm >= (double) m.cover[cacheC][0] && qm < (double) m.cover[cacheC][1]) return true;
            for (int i = 0; i < m.nCover; ++i) if (qm >= (double) m.cover[i][0] && qm < (double) m.cover[i][1]) { cacheC = i; return true; }
            return false;
        }

        int findLine (double qm) const
        {
            const MapData& m = store.map;
            if (m.n == 0) return -1;
            if (cacheI >= 0 && cacheI < m.n && (double) m.lines[(size_t) cacheI].start <= qm && (cacheI + 1 == m.n || (double) m.lines[(size_t) cacheI + 1].start > qm)) return cacheI;
            int lo = 0, hi = m.n - 1, r = -1;
            while (lo <= hi) { const int mid = (lo + hi) / 2; if ((double) m.lines[(size_t) mid].start <= qm) { r = mid; lo = mid + 1; } else hi = mid - 1; }
            cacheI = r;
            return r;
        }

        double rideMap (const MapLine& l, double qm) const
        {
            const MapData& m = store.map;
            if (l.nf <= 0 || ride <= 0.0) return 0.0;
            const double k = (qm - (double) (l.start + m.preroll)) / (double) m.hop - 0.5;
            const double kf = std::floor (k);
            const int k0 = (int) std::clamp (kf, 0.0, (double) (l.nf - 1)), k1 = (int) std::clamp (kf + 1.0, 0.0, (double) (l.nf - 1));
            const double w = std::clamp (k - kf, 0.0, 1.0);
            const double a = std::clamp (-ride * 0.5 * m.dev[(size_t) (l.fr0 + k0)], -rideN, rideN);
            const double b = std::clamp (-ride * 0.5 * m.dev[(size_t) (l.fr0 + k1)], -rideN, rideN);
            return a + (b - a) * w;
        }

        double mapGainDb (double qm) const
        {
            const MapData& m = store.map;
            const int i = findLine (qm);
            if (i >= 0 && qm < (double) (m.lines[(size_t) i].start + m.lines[(size_t) i].len))
            {
                const MapLine& l = m.lines[(size_t) i];
                nowBase = l.G; nowRide = rideMap (l, qm); nowInLine = true;
                return l.G + nowRide;
            }
            nowInLine = false;
            const MapLine* a = i >= 0 ? &m.lines[(size_t) i] : nullptr;
            const MapLine* b = i + 1 < m.n ? &m.lines[(size_t) i + 1] : nullptr;
            const double va = a ? a->G + rideMap (*a, (double) (a->start + a->len - 1)) : 0.0;
            const double vb = b ? b->G + rideMap (*b, (double) b->start) : 0.0;
            const double pa = a ? a->G + std::min (0.0, va - a->G) : 0.0;
            const double pb = b ? b->G + std::min (0.0, vb - b->G) : 1e9;
            const double P = std::min ({ pa, pb, pauseCap });
            const double gs = a ? (double) (a->start + a->len) : -1e18, ge = b ? (double) b->start : 1e18;
            const double R = std::min (0.2 * m.sr, 0.5 * (ge - gs));
            nowBase = P; nowRide = 0.0;
            if (a && qm - gs < R) return cosLerp (va, P, (qm - gs) / R);
            if (b && ge - qm <= R) return cosLerp (P, vb, 1.0 - (ge - qm) / R);
            return P;
        }

        //======================================================================
        // Live: the gain at the delayed sample u, from the lines the look-ahead has found
        double rideLive (int64_t u, int32_t seq) const
        {
            if (ride <= 0.0) return 0.0;
            const double fc = ((double) u - 0.5 * H) / H;
            const double ff = std::floor (fc);
            const int64_t f0 = (int64_t) ff;
            auto rg = [&] (int64_t f) -> double
            {
                if (f < 0 || f > fIdx - 1 || f < fIdx - kFR + 1) return 0.0;
                const Frame& fr = frames[(size_t) (f & (kFR - 1))];
                if (fr.seq != seq || ! fr.devSOk) return 0.0;
                return std::clamp (-ride * fr.devS, -rideN, rideN);
            };
            const double a = rg (f0), b = rg (f0 + 1), w = fc - ff;
            return a + (b - a) * w;
        }

        double renderLive (int64_t u)
        {
            if (u < 0) return Gl;
            while (rCur + 1 < liveCount && live[(size_t) ((rCur + 1) & (kLive - 1))].s <= u)
            {
                ++rCur;
                lateEntry = true;   // cleared at once when the ramp got there, else the gain slews to the line
                rampOn = false; pauseInit = false;
            }
            if (rCur >= 0 && rCur < liveCount - kLive) rCur = liveCount - kLive;   // fell behind the ring (cannot happen with LA <= 1.5 s)
            const LiveLine* a = rCur >= 0 ? &live[(size_t) (rCur & (kLive - 1))] : nullptr;
            double T, c = cFast;
            if (a != nullptr && u < a->e)
            {
                lastRide = rideLive (u, a->seq);
                T = a->B + lastRide;
                nowBase = a->B; nowRide = lastRide; nowInLine = true;
                if (lateEntry)
                {
                    // a line found after its start (a whisper, a short look-ahead): reach its gain at 10 dB/s
                    c = 0.0;
                    const double st = 10.0 / sr;
                    Gl += std::clamp (T - Gl, -st, st);
                    if (std::abs (T - Gl) < st) { Gl = T; lateEntry = false; }
                }
                pauseInit = false;
            }
            else
            {
                nowInLine = false;
                if (! pauseInit) { pauseVal = std::min (a ? a->B + std::min (0.0, lastRide) : 0.0, pauseCap); pauseInit = true; }
                pauseVal = std::min (pauseVal, pauseCap);
                const LiveLine* b = rCur + 1 < liveCount ? &live[(size_t) ((rCur + 1) & (kLive - 1))] : nullptr;
                if (b != nullptr)
                {
                    pauseVal = std::min (pauseVal, b->B);
                    if (! rampOn && u >= b->s - (int64_t) (0.2 * sr)) { rampOn = true; rampT0 = u; rampT1 = std::max (b->s, u + (int64_t) (0.03 * sr)); rampFrom = pauseVal; }
                }
                if (rampOn && b != nullptr) T = cosLerp (rampFrom, b->B, (double) (u - rampT0) / (double) (rampT1 - rampT0));
                else { T = pauseVal; c = T < Gl ? cFall : 0.0; }   // in a pause the gain only falls
                nowBase = T; nowRide = 0.0;
            }
            if (c > 0.0 && Gl != T) { Gl += (T - Gl) * c; if (std::abs (T - Gl) < 1e-9) Gl = T; }
            return Gl;
        }

        // ride stage 1: the word level of frame g against its line's loudness (as known now)
        void rideDev (int64_t g)
        {
            if (g < 0 || g < fIdx - kFR + kDevHalf + 1) return;
            Frame& fr = frames[(size_t) (g & (kFR - 1))];
            fr.devOk = false;
            if (fr.seq < 0) return;
            const LiveLine* ll = nullptr;
            for (int k = 0; k < kLive && k < liveCount; ++k) { const LiveLine& l = live[(size_t) ((liveCount - 1 - k) & (kLive - 1))]; if (l.seq == fr.seq) { ll = &l; break; } }
            if (ll == nullptr) return;
            const uint8_t w = ll->type == ltVoiced ? fVoiced : fWhisper;
            double sum = 0, mx = 0; int c = 0;
            for (int64_t k = g - kDevHalf; k <= g + kDevHalf; ++k)
            {
                if (k < 0 || k >= fIdx) continue;
                const Frame& o = frames[(size_t) (k & (kFR - 1))];
                if (o.seq == fr.seq && (o.fl & w) != 0) mx = std::max (mx, (double) o.kp);
            }
            for (int64_t k = g - kDevHalf; k <= g + kDevHalf; ++k)
            {
                if (k < 0 || k >= fIdx) continue;
                const Frame& o = frames[(size_t) (k & (kFR - 1))];
                if (o.seq == fr.seq && (o.fl & w) != 0 && o.kp >= 0.1 * mx) { sum += o.kp; ++c; }   // decays between words do not count
            }
            if (c == 0) return;
            fr.dev = (float) (dbp (sum / c) - (ll->Lv + 0.691));
            fr.devOk = true;
        }

        // ride stage 2: smoothed over +-kSmoothHalf, held through gaps
        void rideSmooth (int64_t h)
        {
            if (h < 0 || h < fIdx - kFR + kDevHalf + kSmoothHalf + 1) return;
            Frame& fr = frames[(size_t) (h & (kFR - 1))];
            double sum = 0; int c = 0;
            for (int64_t k = h - kSmoothHalf; k <= h + kSmoothHalf; ++k)
            {
                if (k < 0) continue;
                const Frame& o = frames[(size_t) (k & (kFR - 1))];
                if (o.seq == fr.seq && o.devOk) { sum += o.dev; ++c; }
            }
            if (c > 0) fr.devS = (float) (sum / c);
            else
            {
                const Frame& p = frames[(size_t) ((h - 1) & (kFR - 1))];
                fr.devS = (h > 0 && p.seq == fr.seq && p.devSOk) ? p.devS : 0.0f;
            }
            fr.devSOk = fr.seq >= 0;
        }

        // the output's speech loudness (frames of the input it came from)
        void outFrame()
        {
            const double p = aOut / H; aOut = 0;
            const int64_t src = (now - latency) / H;
            if (src < 0 || src < fIdx - kFR + 1 || src >= fIdx) return;
            const Frame& fr = frames[(size_t) (src & (kFR - 1))];
            if ((fr.fl & fVoiced) != 0) { stOut += (p - stOut) * 0.0033; dlgOut += p; ++dlgOutN; }
        }

        void matchLine()
        {
            // the line under the output in the map, else the open live line, else the last one
            float L = -70.0f, E = 0.0f; bool have = false;
            if (wMap > 0.5 && nowQm >= 0.0)
            {
                const int i = findLine (nowQm);
                if (i >= 0) { const MapLine& l = store.map.lines[(size_t) i]; L = l.L; E = l.E; have = true; }
            }
            if (! have && cl.open && cl.confirmed) { L = cl.L; E = cl.E; have = true; }
            if (! have && recentCount > 0) { L = lastL; E = lastE; have = true; }
            if (! have) return;
            const int c = std::clamp ((int) std::lround (cur[pCharacter]), 0, kNumCharacters - 1);
            matchT = std::clamp (L - gp.keep * E - kCharacters[c].targetOffsetDb, kParams[pTarget].lo, kParams[pTarget].hi);
            ++matchSerial;
        }

        //======================================================================
        // limiter: min over the last LAl + 1 required gains, then their moving average (never above any of them)
        inline double limiterGain (double r)
        {
            const int Lw = LAl + 1, cap = limMask + 2;
            while (dqH != dqT && dqV[(size_t) ((dqT - 1 + cap) % cap)] >= r) dqT = (dqT - 1 + cap) % cap;
            dqV[(size_t) dqT] = r; dqI[(size_t) dqT] = now; dqT = (dqT + 1) % cap;
            while (dqI[(size_t) dqH] <= now - Lw) dqH = (dqH + 1) % cap;
            const double m = dqV[(size_t) dqH];
            const double old = mHist[(size_t) mPos];
            mHist[(size_t) mPos] = m; mPos = (mPos + 1) % Lw;
            if (old < 1.0) { redSum -= 1.0 - old; --redCount; }
            if (m < 1.0) { redSum += 1.0 - m; ++redCount; }
            if (redCount == 0) redSum = 0.0;
            const double avg = redCount == 0 ? 1.0 : 1.0 - redSum / Lw;
            if (avg <= gL) gL = avg;
            else
            {
                gL += (avg - gL) * limRel;
                if (avg >= 1.0 && 1.0 - gL < 1e-7) gL = 1.0;
                if (gL > avg) gL = avg;
            }
            return gL;
        }

        //======================================================================
        // parameters
        float last[kNumParams], cur[kNumParams];
        GainParams gp;
        double ride = 0.4, rideN = 3.0, pauseCap = 0.0, ceilLin = 1.0, outT = 1.0, go = 1.0, goC = 0.002;
        int gapF = 60, laIdx = 1, paramRecent = 0;
        bool modeScanned = false, modeAuto = true, scanParam = false;
        int mode = kModeAuto;
        // Auto's print check
        static constexpr int kChkMin = 12;
        static constexpr double kChkGain = 2.0, kChkAbs = 5.0, kChkEma = 7.0;
        uint32_t chkId = 0, staleCount = 0; int chkN = 0; double chkSum = 0, chkAbs = 0, chkEma = 0;
        bool passAuto = false, deferNext = false;
        static constexpr int kPend = 16;
        MapLine pend[kPend];   // Auto: whole hearings of lines the map holds in part (they take over when the pass ends)
        int nPend = 0;
        int64_t runStartNow = 0;   // the input sample where the current run of valid positions began
        sk::OutMode outMode = sk::OutMode::stereo;

        // sizes
        double sr = 48000.0, fsP = 8000.0;
        int H = 480, preroll = 1440, hang = 2880, LA = 28800, laMax = 72000, LAl = 96, latency = 28902;
        int dMask = 0, limMask = 0, pMask = 0, dec = 6, Wp = 240, lagMin = 20, lagMax = 115;
        int nch = 2;
        sk::Layout lay;

        // audio path
        std::vector<float> dly[MaxCh];
        std::vector<int64_t> posRing;
        std::array<double, 12> tpH[MaxCh];
        double tpC[3][12] = {};
        std::vector<double> lim[MaxCh], dqV, mHist;
        std::vector<int64_t> dqI;
        int dqH = 0, dqT = 0, mPos = 0, redCount = 0;
        double redSum = 0.0, gL = 1.0, limRel = 0.0003;
        int64_t now = 0;

        // detector
        Bq bands[6], lo100, hp80, dl1, dl2, kS[MaxCh], kH[MaxCh], oS[MaxCh], oH[MaxCh];
        double aK = 0, aB[6] = {}, aLo = 0, aHp = 0, aOut = 0;
        int zc = 0, fPos = 0, oPos = 0, decCnt = 0;
        bool zSign = false;
        std::vector<double> pring, rbuf;
        int64_t pW = 0, fIdx = 0;
        double es = -120, subMin[8] = {}, subCur = -120, noiseFloor = -100, statFloor = -120;
        std::array<double, 30> ebH {};
        int subCnt = 0, subI = 0;
        bool noiseInit = false, inRun = false, speechNow = false;
        int64_t runStart = 0; double runMax = -120;
        std::vector<Frame> frames;

        // lines
        CurLine cl;
        int32_t seqNext = 1;
        std::vector<float> lkp, lhb, lvb, lf0, ldev, ldevS;
        std::vector<uint8_t> lfl, ldevOk;
        std::vector<double> psum;
        std::vector<int> pcnt;
        LiveLine live[kLive];
        int64_t liveCount = 0;
        LineFeat refRing[kRefLines];
        int refN = 0, refHead = 0;
        Refs lref;
        std::vector<LineFeat> feat;
        std::vector<float> scratch;
        LineInfo recent[kRecent];
        int recentHead = 0, recentCount = 0;
        float lastL = -70.0f, lastG = 0.0f, lastE = 0.0f, matchT = -24.0f;
        uint32_t matchSerial = 0;

        // live renderer
        int64_t rCur = -1, rampT0 = 0, rampT1 = 1;
        double Gl = 0.0, pauseVal = 0.0, rampFrom = 0.0, lastRide = 0.0, cFast = 0.004, cFall = 0.0003, cLate = 0.0004;
        bool pauseInit = false, rampOn = false, lateEntry = false;

        // transport and the map
        long long hostPos = 0; bool hostValid = false;
        int64_t lastInPos = -1, lastOutQ = -1, passA = 0, passLast = 0;
        bool started = false, scanOpen = false, mapDirty = true, mapFull = false;
        uint32_t passFirstId = 1, scanPassSerial = 0, mapSerial = 0, passNo = 0;
        double wMap = 0.0, wStep = 1.0 / 2400.0;
        MapStore store;
        Refs mapRefs;
        mutable int cacheI = -1, cacheC = -1;

        // the view
        mutable double nowBase = 0, nowRide = 0;
        mutable bool nowInLine = false;
        double nowGainDb = 0, nowLimit = 1, nowQm = -1, notScanned = 0.0, seconds = 0.0;
        bool nowCovered = false;
        double dlgIn = 0, dlgOut = 0, stIn = 1e-12, stOut = 1e-12;
        long long dlgInN = 0, dlgOutN = 0;
    };

    //==========================================================================
    // Offline render of a whole take (the editor's drop-a-take chip): a scan pass records the
    // lines into a map (timeline 0 .. n), then a second pass plays the map back exactly, as a
    // Scanned playback would. The latency is removed: out has the same length as in.
    // in / out: channels x samples (1, 2, 6 or 8 channels; kit order for surround).
    // linesOut: the lines found (map order). Run it off the audio thread (it allocates).
    inline bool renderTake (const float* params, const std::vector<std::vector<float>>& in, double sampleRate,
                            std::vector<LineInfo>& linesOut, std::vector<std::vector<float>>& out,
                            const std::atomic<bool>* cancel = nullptr)
    {
        const int nc = (int) in.size();
        if (nc < 1 || nc > MaxCh) return false;
        const long long n = (long long) in[0].size();
        auto d = std::make_unique<Dsp>();
        d->prepare (sampleRate);
        float p[kNumParams];
        for (int i = 0; i < kNumParams; ++i) p[i] = params[i];
        p[pMode] = (float) kModeScanned; p[pScan] = 1.0f;
        d->setParams (p);
        d->setOutput (nc >= 8 ? sk::OutMode::surround71 : (nc >= 6 ? sk::OutMode::surround51 : sk::OutMode::stereo), 0.0);
        double x[MaxCh], o[sk::MaxOut];
        d->setPlayhead (0, true);
        for (long long i = 0; i < n; ++i)
        {
            for (int c = 0; c < MaxCh; ++c) x[c] = c < nc ? (double) in[(size_t) c][(size_t) i] : 0.0;
            d->processMulti (x, nc, o);
            if (cancel != nullptr && (i & 65535) == 0 && cancel->load()) return false;
        }
        d->setPlayhead (0, false);
        d->processMulti (x, nc, o);   // the position stops: the pass (and its open line) ends
        p[pScan] = 0.0f;
        d->setParams (p);
        d->restartKeepMap();
        d->setParams (p);
        const int lat = d->getLatencySamples();
        out.assign ((size_t) nc, std::vector<float> ((size_t) n, 0.0f));
        d->setPlayhead (0, true);
        for (long long i = 0; i < n + lat; ++i)
        {
            for (int c = 0; c < MaxCh; ++c) x[c] = (c < nc && i < n) ? (double) in[(size_t) c][(size_t) i] : 0.0;
            d->processMulti (x, nc, o);
            const long long j = i - lat;
            if (j >= 0) for (int c = 0; c < nc; ++c) out[(size_t) c][(size_t) j] = (float) o[nc == 1 ? 0 : c];
            if (cancel != nullptr && (i & 65535) == 0 && cancel->load()) return false;
        }
        View* v = new View();
        d->fillView (*v);
        linesOut.assign (v->map, v->map + v->mapCount);
        delete v;
        return true;
    }
}
