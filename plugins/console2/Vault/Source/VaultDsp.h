#pragma once

// Vault DSP (plain C++, no JUCE): a 16-line feedback-delay reverb with extras.
//
//   in -> [pre-delay] -> [3 all-pass diffusers] -> inject into 16 delay lines (own pattern per input channel)
//   lines: read (wobbling) -> four-band decay filter -> 16x16 Hadamard mix -> (+ shimmer, + input) -> write
//   out: every speaker takes its own +-1 mix of the 16 lines (decorrelated tails), plus 8 early reflections spread round the speakers
//   wet: low cut, high cut (and Place) -> duck / cut gate -> Width -> Mix
//
// The decay is four bands (below 250 Hz, 250 to 1000, 1000 to 4000, above 4000) from Decay, Bass Decay and Damping. The Seed gives the 16 delay lengths, the
// injection and output patterns and the reflection times, so a seed is a room and repeats. Bloom fades the tail in, Cut gates it, Freeze holds it,
// Shimmer feeds a pitch-shifted copy of the tail back in. processMulti: in = 8 slots (L R C LFE Ls Rs Lsr Rsr), numIn = 1, 2, 6 or 8. No latency.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "VaultParams.h"
#include "SkOcclusion.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace vlt
{
    inline double hash01 (uint32_t seed, int a, int b = 0)
    {
        uint64_t z = ((uint64_t) seed * 0x9E3779B97F4A7C15ull) ^ ((uint64_t) (a + 1) * 0xBF58476D1CE4E5B9ull) ^ ((uint64_t) (b + 1) * 0x94D049BB133111EBull);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull; z = (z ^ (z >> 27)) * 0x94D049BB133111EBull; z ^= z >> 31;
        return (double) (z >> 11) * (1.0 / 9007199254740992.0);
    }
    inline double sgn (uint32_t seed, int a, int b) { return hash01 (seed, a, b) < 0.5 ? -1.0 : 1.0; }

    struct Delay
    {
        std::vector<double> b; int w = 0, n = 1;
        void alloc (int len) { n = std::max (4, len); b.assign ((size_t) n, 0.0); w = 0; }
        void clear() { std::fill (b.begin(), b.end(), 0.0); w = 0; }
        inline void push (double x) { b[(size_t) w] = x; if (++w >= n) w = 0; }
        inline double read (double d) const                       // d samples back (d >= 1)
        {
            d = std::clamp (d, 1.0, (double) (n - 2));
            const double p = (double) w - d; const double q = p < 0 ? p + n : p;
            const int i0 = (int) q; const double f = q - i0; const int i1 = i0 + 1 >= n ? 0 : i0 + 1;
            return b[(size_t) i0] * (1.0 - f) + b[(size_t) i1] * f;
        }
    };

    struct AllPass
    {
        Delay d; int len = 1; double g = 0.5;
        void alloc (int L) { len = std::max (2, L); d.alloc (len + 2); }
        inline double process (double x) { const double z = d.read ((double) len), v = x - g * z; d.push (v); return z + g * v; }
    };

    // a pitch shifter for the feedback: two crossfaded read heads on a delay line
    struct Shifter
    {
        Delay d; double W = 2048.0, ph = 0.0, ratio = 2.0;
        inline void skip (double x) { d.push (x); ph += (1.0 - ratio) / W; ph -= std::floor (ph); }       // the same state as process (), without the output (a voice at 0)
        void alloc (double sr) { W = std::round (sr * 0.0427); d.alloc ((int) W * 2 + 8); ph = 0.0; }
        inline double process (double x)
        {
            d.push (x);
            ph += (1.0 - ratio) / W; ph -= std::floor (ph);
            const double p2 = ph + 0.5 >= 1.0 ? ph - 0.5 : ph + 0.5;
            const double s1 = std::sin (3.141592653589793 * ph), s2 = std::sin (3.141592653589793 * p2);
            return d.read (1.0 + W * ph) * s1 * s1 + d.read (1.0 + W * p2) * s2 * s2;
        }
    };

    class Dsp
    {
    public:
        enum Command { cmdNone = 0 };
        static constexpr int N = 16;
        struct View
        {
            float inLevel = 0.0f, outLevel = 0.0f, duck = 0.0f, bloom = 1.0f, freeze = 0.0f, gate = 1.0f;
            float rt[4] = { 2, 2, 2, 2 };           // the decay time of the four bands, in seconds
            float rtA[4] = { 2, 2, 2, 2 }, rtB[4] = { 2, 2, 2, 2 };   // the same for scene A and scene B
            float morph = 0.0f, doorK = 0.0f, sizeA = 1.0f, sizeB = 1.0f;
            float lineE[N] = {};                    // how loud each delay line is now (0..1)
            float sizeMult = 1.0f;
            int slots = 2;
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            const int maxLine = (int) (0.30 * sr) + 64;
            for (auto& l : line) l.alloc (maxLine);
            for (int c = 0; c < 8; ++c) { pre[c].alloc ((int) (0.40 * sr)); }
            erLine.alloc ((int) (0.60 * sr));
            for (auto& f : shifter) f.alloc (sr);
            wall.prepare (sr);
            cached = false; reset();
        }
        void reset()
        {
            wall.reset();
            for (auto& l : line) l.clear();
            for (auto& l : pre) l.clear();
            erLine.clear(); for (auto& f : shifter) { f.d.clear(); f.ph = 0.0; }
            for (auto& d : diffs) for (auto& a : d) a.d.clear();
            for (auto& f : lp1) f = 0.0;
            for (auto& f : lp2) f = 0.0;
            for (auto& f : lp3) f = 0.0;
            for (auto& o : out) o.reset();
            lfoT = 0.0; env = duckEnv = 0.0; bloomG = 0.0; quiet = 0; hold = 0; gateG = 1.0; frz = frzT; inPk = outPk = 0.0;
            for (auto& e : lineLv) e = 0.0;
            snap = true;
            for (int i = 0; i < N; ++i) mem[i] = 0.0;
        }
        void regenerate (unsigned int s) { seedV = s ? s : 1u; cached = false; }
        void setOutput (sk::OutMode, double) {}
        void command (int) {}
        void setTransport (double, double, bool) {}
        int getLatencySamples() const { return 0; }
        int maxLatencySamples() const { return 0; }

        void setParams (const float* v0)
        {
            if (cached && std::memcmp (v0, last, sizeof last) == 0) return;
            std::memcpy (last, v0, sizeof last); cached = true;
            std::memcpy (pv, v0, sizeof pv);
            mT = std::clamp ((double) pv[pMorph] * 0.01, 0.0, 1.0);
            if (snap) mCur = mT;
            wall.set (pv[pOcc] * 0.01, pv[pOccSide], pv[pOccWidth], pv[pOccLeak] * 0.01);
            derive();
        }

        // the room for the morph position now: scene A (the main controls) to scene B, with a door in between
        void derive()
        {
            float v[kNumParams]; std::memcpy (v, pv, sizeof v);
            const float m = (float) mCur;
            auto mixp = [&] (int a, int b) { v[a] = v[a] + (v[b] - v[a]) * m; };
            if (mCur > 0.0)
            {
                mixp (pSize, pBSize); mixp (pDecay, pBDecay); mixp (pPre, pBPre); mixp (pDamp, pBDamp); mixp (pBass, pBBass); mixp (pEarly, pBEarly); mixp (pDiff, pBDiff); mixp (pPlace, pBPlace);
            }
            doorK = (double) pv[pDoor] * 0.01 * 4.0 * mCur * (1.0 - mCur);
            if (doorK > 0.0) v[pHighCut] = (float) std::max (400.0, (double) v[pHighCut] * std::pow (0.08, doorK));
            {
                auto bands = [] (double dec, double bass, double dmp, float* r)
                {
                    const double bm = std::pow (2.0, (bass - 50.0) / 25.0), dp = dmp * 0.01;
                    r[0] = (float) std::max (0.02, dec * bm); r[1] = (float) std::max (0.02, dec * std::sqrt (bm));
                    r[2] = (float) std::max (0.02, dec * (1.0 - 0.6 * dp)); r[3] = (float) std::max (0.02, dec * (1.0 - 0.93 * dp));
                };
                bands (pv[pDecay], pv[pBass], pv[pDamp], rtA); bands (pv[pBDecay], pv[pBBass], pv[pBDamp], rtB);
                sizeA = 0.25 + 2.75 * std::pow (pv[pSize] * 0.01, 1.4); sizeB = 0.25 + 2.75 * std::pow (pv[pBSize] * 0.01, 1.4);
            }
            seedV = (uint32_t) std::max (1.0f, v[pSeed]);
            const double s01 = v[pSize] * 0.01;
            sz = 0.25 + 2.75 * std::pow (s01, 1.4);
            decay = v[pDecay]; diff = v[pDiff] * 0.01; damp = v[pDamp] * 0.01; bassM = std::pow (2.0, (v[pBass] - 50.0) / 25.0);
            mod01 = v[pMod] * 0.01; modRate = v[pModRate];
            const double mix = v[pMix] * 0.01; place = v[pPlace] * 0.01;
            dryG = v[pWetOnly] > 0.5f ? 0.0 : std::min (1.0, 2.0 * (1.0 - mix)) * (1.0 - 0.5 * place);
            wetG = std::min (1.0, 2.0 * mix) * kWetScale * (1.0 - 0.35 * doorK); outG = sk::dbToLin (v[pOutput]);
            algo = std::clamp ((int) (v[pAlgo] + 0.5f), 0, 2);
            preMs = v[pPre] + place * 30.0; early = v[pEarly] * 0.01 * (1.0 - 0.7 * place) * (algo == 1 ? 0.0 : algo == 2 ? 1.5 : 1.0);
            width = v[pWidth] * 0.01; shim = v[pShim] * 0.01; for (int k = 0; k < 4; ++k) shifter[k].ratio = kVoiceRatio[k];
            {   // the four voices, each at its own mix (1.9.0: a voice at 0 is silent; the old Shimmer Pitch choice is no longer added in)
                double m[4] = { v[pVoiceUp12] * 0.01, v[pVoiceUp7] * 0.01, v[pVoiceDn12] * 0.01, v[pVoiceDn7] * 0.01 };
                double ss = 0.0; for (int k = 0; k < 4; ++k) ss += m[k] * m[k];
                const double nrm = ss > 1.0 ? 1.0 / std::sqrt (ss) : 1.0;
                for (int k = 0; k < 4; ++k) voiceG[k] = m[k] * nrm;
            }
            const double b01 = v[pBloom] * 0.01; bloomMs = b01 * b01 * 1500.0; frzT = v[pFreeze] > 0.5f ? 1.0 : 0.0; duck = v[pDuck] * 0.01;
            duckA = std::min (1.0, 1.0 / (std::max (0.1, (double) v[pDuckAtk]) * 0.001 * sr)); duckR = std::min (1.0, 1.0 / (std::max (1.0, (double) v[pDuckRel]) * 0.001 * sr));
            gateLen = (int) std::lround (v[pGateLen] * 0.001 * sr); lfeOn = v[pLfe] > 0.5f;
            lowCut = v[pLowCut]; highCut = std::min ((double) v[pHighCut], 20000.0 - 14500.0 * place);
            // the room
            // the line lengths by algorithm: Hall 18 to 80 ms, Plate 5 to 27 ms (dense at once), Chamber 9 to 39 ms
            static const double msLo[3] = { 18.0, 5.0, 9.0 }, msSpan[3] = { 62.0, 22.0, 30.0 };
            for (int i = 0; i < N; ++i) { baseMs[i] = msLo[algo] + msSpan[algo] * hash01 (seedV, i); tgt[i] = baseMs[i] * 0.001 * sr * sz; }
            for (int i = 0; i < N; ++i) for (int k = 0; k < 8; ++k) { inj[k][i] = sgn (seedV, 100 + k, i) * 0.25; osg[k][i] = sgn (seedV, 200 + k, i) * 0.25; }
            for (int i = 0; i < N; ++i) { shIn[i] = sgn (seedV, 300, i) * 0.25; shOut[i] = sgn (seedV, 301, i) * 0.25; lfoPh[i] = hash01 (seedV, 400, i); lfoSp[i] = 0.7 + 0.6 * hash01 (seedV, 401, i); }
            for (int t = 0; t < 8; ++t) { erMs[t] = 5.0 + 80.0 * hash01 (seedV, 500, t); erG[t] = (0.9 - 0.08 * t) * sgn (seedV, 501, t); erPos[t] = (int) (hash01 (seedV, 502, t) * 64.0); }
            // the four-band decay times
            rt[0] = std::max (0.02, decay * bassM); rt[1] = std::max (0.02, decay * std::sqrt (bassM)); rt[2] = std::max (0.02, decay * (1.0 - (algo == 1 ? 0.35 : 0.6) * damp)); rt[3] = std::max (0.02, decay * (1.0 - (algo == 1 ? 0.6 : 0.93) * damp));
            {   // a guard (1.1.0): the shimmer is fed back into the lines, so at a long decay and a high Shimmer the tail used to grow without end (decay 20 s with Shimmer 45, or decay 6 s with Shimmer 100).
                // One pass round the room loses 10^(-3 * pass / decay); the fed-back copy may add back only a little under that (measured: about a tenth of its gain, here with a margin).
                const double pass = (msLo[algo] + 0.5 * msSpan[algo]) * 0.001, gm = std::pow (10.0, -3.0 * pass * sz / rt[1]);
                shGuard = std::max (0.0, (1.0 / gm - 1.0) / 0.12);
            }
            const double fc[3] = { 250.0, 1000.0, 4000.0 };
            for (int k = 0; k < 3; ++k) aLp[k] = 1.0 - std::exp (-6.283185307179586 * fc[k] / sr);
            for (int g = 0; g < 8; ++g)
            {
                out[g].hp.highpass (sr, lowCut, 0.7071); out[g].lp.lowpass (sr, highCut, 0.7071);
            }
            const double dd = 1.0 - diff * 0.0;
            (void) dd;
            const double scale = sr / 48000.0;
            static const int dl[3] = { 113, 167, 241 };
            for (int c = 0; c < 8; ++c) for (int a = 0; a < 3; ++a) { auto& ap = diffs[c][a]; if (ap.len != std::max (2, (int) std::lround (dl[a] * (1.0 + 0.11 * c) * scale))) ap.alloc ((int) std::lround (dl[a] * (1.0 + 0.11 * c) * scale)); ap.g = algo == 1 ? std::max (0.6, 0.75 * diff) : 0.75 * diff; }
            if (snap) { for (int i = 0; i < N; ++i) cur[i] = tgt[i]; snap = false; }
        }

        void fillView (View& v) const
        {
            v.inLevel = (float) std::min (1.0, inPk); v.outLevel = (float) std::min (1.0, outPk); v.duck = (float) duckAmt; v.bloom = (float) bloomG; v.freeze = (float) frz; v.gate = (float) gateG;
            for (int b = 0; b < 4; ++b) { v.rt[b] = (float) rt[b]; v.rtA[b] = rtA[b]; v.rtB[b] = rtB[b]; }
            v.morph = (float) mCur; v.doorK = (float) doorK; v.sizeA = sizeA; v.sizeB = sizeB;
            for (int i = 0; i < N; ++i) v.lineE[i] = (float) std::min (1.0, lineLv[i] * 4.0);
            v.sizeMult = (float) sz; v.slots = slotsUsed;
        }

        void processMulti (const double* in, int numIn, double* o)
        {
            const int n = numIn >= 8 ? 8 : (numIn >= 6 ? 6 : std::max (1, std::min (2, numIn)));
            slotsUsed = n;
            if (mCur != mT)
            {
                const double st = 1.0 / std::max (1.0, (double) pv[pTravel] * sr);
                mCur = mCur < mT ? std::min (mT, mCur + st) : std::max (mT, mCur - st);
                if (++mCnt >= 32 || mCur == mT) { mCnt = 0; derive(); }
            }
            double x[8] = {}, ip = 0.0;
            for (int c = 0; c < n; ++c) { x[c] = std::isfinite (in[c]) ? in[c] : 0.0; ip = std::max (ip, std::abs (x[c])); }
            // activity (for Bloom, Cut and Duck)
            env += (ip - env) * (ip > env ? 0.05 : 0.0005);
            const bool active = env > 0.003;
            if (active) { quiet = 0; hold = gateLen; if (bloomMs < 1.0) bloomG = 1.0; else bloomG = std::min (1.0, bloomG + 1.0 / (bloomMs * 0.001 * sr)); }
            else { if (++quiet > (int) (0.15 * sr)) bloomG = 0.0; if (hold > 0) --hold; }
            if (bloomMs < 1.0) bloomG = 1.0;
            const double gTarget = gateLen > 0 ? (hold > 0 || active ? 1.0 : 0.0) : 1.0;
            gateG += (gTarget - gateG) * (gTarget > gateG ? 0.004 : 0.0015);
            duckEnv += (ip - duckEnv) * (ip > duckEnv ? duckA : duckR);
            duckAmt = duck * std::min (1.0, duckEnv * 3.0);
            frz += (frzT - frz) * (1.0 - std::exp (-1.0 / (0.05 * sr)));
            // into the room: pre-delay, diffusers
            const double pd = std::max (1.0, preMs * 0.001 * sr);
            const double injG = (1.0 - frz) * bloomG;
            double mono = 0.0; int cm = 0;
            double dif[8] = {};
            for (int c = 0; c < n; ++c)
            {
                if (c == 3 && ! lfeOn) continue;
                pre[c].push (x[c]);
                double s = pre[c].read (pd);
                for (int a = 0; a < 3; ++a) s = diffs[c][a].process (s);
                dif[c] = s; mono += x[c]; ++cm;
            }
            mono = cm > 0 ? mono / std::sqrt ((double) cm) : 0.0;
            erLine.push (mono);
            // the lines
            double d[N], f[N], mix16[N];
            lfoT += modRate / sr; if (lfoT > 1.0e4) lfoT -= 1.0e4;
            const double depth = mod01 * 0.002 * sr;
            double sh = 0.0;
            for (int i = 0; i < N; ++i)
            {
                cur[i] += (tgt[i] - cur[i]) * 0.00015;
                const double dl = std::max (2.0, cur[i] + depth * std::sin (6.283185307179586 * (lfoPh[i] + lfoT * lfoSp[i])));
                d[i] = line[i].read (dl);
                // the decay filter
                lp1[i] += (d[i] - lp1[i]) * aLp[0]; lp2[i] += (d[i] - lp2[i]) * aLp[1]; lp3[i] += (d[i] - lp3[i]) * aLp[2];
                const double b0 = lp1[i], b1 = lp2[i] - lp1[i], b2 = lp3[i] - lp2[i], b3 = d[i] - lp3[i];
                const double dsec = std::max (2.0, cur[i]) / sr;
                double gb[4];
                for (int b = 0; b < 4; ++b) { const double g = std::pow (10.0, -3.0 * dsec / rt[b]); gb[b] = g + (0.99998 - g) * frz; }
                f[i] = b0 * gb[0] + b1 * gb[1] + b2 * gb[2] + b3 * gb[3];
                sh += f[i] * shIn[i];
            }
            // Hadamard mix
            for (int i = 0; i < N; ++i) mix16[i] = f[i];
            for (int len = 1; len < N; len <<= 1)
                for (int i = 0; i < N; i += len << 1)
                    for (int j = i; j < i + len; ++j) { const double a = mix16[j], b = mix16[j + len]; mix16[j] = a + b; mix16[j + len] = a - b; }
            double shifted = 0.0;
            if (shim > 0.0) { for (int k = 0; k < 4; ++k) { if (voiceG[k] > 0.0) shifted += shifter[k].process (sh) * voiceG[k]; else shifter[k].skip (sh); } }
            else for (auto& f : shifter) f.process (0.0);
            const double shG = std::min (shim * 0.85, shGuard) * (1.0 - frz);
            for (int i = 0; i < N; ++i)
            {
                double in16 = 0.0;
                for (int c = 0; c < n; ++c) in16 += dif[c] * inj[c][i];
                line[i].push (std::isfinite (mix16[i]) ? mix16[i] * 0.25 + in16 * injG + shifted * shOut[i] * shG : 0.0);
                lineLv[i] += (std::abs (f[i]) - lineLv[i]) * 0.0004;
            }
            // the outputs
            double w[8] = {};
            for (int k = 0; k < n; ++k)
            {
                if (k == 3 && ! lfeOn) continue;
                double s = 0.0;
                for (int i = 0; i < N; ++i) s += f[i] * osg[k][i];
                w[k] = s;
            }
            // 1.9.0: the shimmer is heard directly too (not only fed back into the lines), so it is clearly there at moderate settings
            if (shim > 0.0 && shifted != 0.0) { const double sd = shifted * shim * 1.4 * (1.0 - frz); for (int k = 0; k < n; ++k) if (k != 3) w[k] += sd * (k % 2 == 0 ? 1.0 : 0.92); }
            // early reflections
            if (early > 0.0)
            {
                static const int ring5[5] = { 0, 2, 1, 5, 4 }, ring7[7] = { 0, 2, 1, 5, 7, 6, 4 };
                for (int t = 0; t < 8; ++t)
                {
                    const double tap = erLine.read (pd + erMs[t] * 0.001 * sr * (0.3 + 0.55 * sz)) * erG[t] * early * 0.5;
                    const int k = n == 1 ? 0 : n == 2 ? (t + erPos[t]) % 2 : (n >= 8 ? ring7[(t + erPos[t]) % 7] : ring5[(t + erPos[t]) % 5]);
                    w[k] += tap;
                }
            }
            // wet chain
            const double wetGate = (1.0 - duckAmt) * gateG;
            for (int k = 0; k < n; ++k)
            {
                if (k == 3 && ! lfeOn) continue;
                double s = w[k];
                s = out[k].lp.process (out[k].hp.process (s));
                w[k] = s * wetGate;
            }
            if (std::abs (width - 1.0) > 0.005)
            {
                auto ms = [&] (int a, int b) { const double m = 0.5 * (w[a] + w[b]), s = 0.5 * (w[a] - w[b]) * width; w[a] = m + s; w[b] = m - s; };
                if (n >= 2) ms (0, 1);
                if (n >= 6) ms (4, 5);
                if (n >= 8) ms (6, 7);
            }
            double op = 0.0;
            for (int k = 0; k < 8; ++k)
            {
                double r = 0.0;
                if (k < n) r = ((k == 3 && ! lfeOn) ? x[k] : x[k] * dryG + w[k] * wetG) * outG;
                if (k == 3 && ! lfeOn && k < n) r = x[k] * (dryG > 0.0 ? 1.0 : 0.0) * outG;
                o[k] = r; op = std::max (op, std::abs (r));
            }
            // the wall (Occlusion): the speakers behind it go dull and quieter
            if (wall.active())
            {
                if (++wallCnt >= 32) { wallCnt = 0; wall.control (n, 32); }
                wall.process (o, n);
                op = 0.0; for (int k = 0; k < n; ++k) op = std::max (op, std::abs (o[k]));
            }
            if (! std::isfinite (op)) { for (int k = 0; k < 8; ++k) o[k] = 0.0; reset(); return; }
            inPk = std::max (inPk * 0.9997, ip); outPk = std::max (outPk * 0.9997, op);
        }
        void process (double inL, double inR, double* o) { const double i2[2] = { inL, inR }; processMulti (i2, 2, o); }

        static constexpr double kWetScale = 1.6;

    private:
        struct Out { sk::Biquad hp, lp; void reset() { hp.reset(); lp.reset(); } };
        double sr = 48000.0;
        sk::occ::Wall wall; int wallCnt = 31;
        std::array<Delay, N> line; std::array<Delay, 8> pre; Delay erLine; std::array<Shifter, 4> shifter; double voiceG[4] = { 1, 0, 0, 0 }, duckA = 0.003, duckR = 0.0003, shGuard = 1.0e9;
        std::array<std::array<AllPass, 3>, 8> diffs;
        std::array<Out, 8> out;
        float last[kNumParams] {}, pv[kNumParams] {}; double mCur = 0.0, mT = 0.0, doorK = 0.0, sizeA = 1.0, sizeB = 1.0; float rtA[4] = { 2, 2, 2, 2 }, rtB[4] = { 2, 2, 2, 2 }; int mCnt = 0; bool cached = false, snap = true;
        uint32_t seedV = 1;
        int algo = 0; double sz = 1.0, decay = 2.5, diff = 0.7, damp = 0.4, bassM = 1.0, mod01 = 0.3, modRate = 0.4, dryG = 1.0, wetG = 1.0, outG = 1.0, preMs = 15.0, early = 0.5, width = 1.0, shim = 0.0;
        double bloomMs = 0.0, frzT = 0.0, frz = 0.0, duck = 0.0, place = 0.0, lowCut = 20.0, highCut = 20000.0, rt[4] = { 2, 2, 2, 2 }, aLp[3] = {};
        int gateLen = 0, slotsUsed = 2; bool lfeOn = false;
        double baseMs[N] = {}, tgt[N] = {}, cur[N] = {}, lfoPh[N] = {}, lfoSp[N] = {}, shIn[N] = {}, shOut[N] = {}, inj[8][N] = {}, osg[8][N] = {};
        double erMs[8] = {}, erG[8] = {}; int erPos[8] = {};
        double lp1[N] = {}, lp2[N] = {}, lp3[N] = {}, mem[N] = {}, lineLv[N] = {};
        double lfoT = 0.0, env = 0.0, duckEnv = 0.0, duckAmt = 0.0, bloomG = 0.0, gateG = 1.0; int quiet = 0, hold = 0;
        double inPk = 0.0, outPk = 0.0;
    };
}
