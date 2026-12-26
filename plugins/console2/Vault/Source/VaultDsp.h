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
        inline double readInt (int d) const { int i = w - std::clamp (d, 1, n - 2); if (i < 0) i += n; return b[(size_t) i]; }
        // the same place read through 8 points (Lagrange): a straight line between two samples dulls the sound a little on every pass round the room, so the
        // top died up to five times sooner than the decay map says, and differently at every sample rate. Never louder than 1 at any frequency.
        inline double readFine (double d) const                   // d >= 4
        {
            d = std::clamp (d, 4.0, (double) (n - 6));
            const int di = (int) d; const double x = d - di;
            if (x == 0.0) return readInt (di);
            const double a3 = x + 3.0, a2 = x + 2.0, a1 = x + 1.0, m1 = x - 1.0, m2 = x - 2.0, m3 = x - 3.0, m4 = x - 4.0;
            const double lo = a3 * a2 * a1, hi = m1 * m2 * m3 * m4, l2 = a3 * a2, h3 = m2 * m3 * m4;
            const double c[8] = { -(a2 * a1 * x * hi) / 5040.0, (a3 * a1 * x * hi) / 720.0, -(l2 * x * hi) / 240.0, (lo * hi) / 144.0,
                                  -(lo * x * h3) / 144.0, (lo * x * m1 * m3 * m4) / 240.0, -(lo * x * m1 * m2 * m4) / 720.0, (lo * x * m1 * m2 * m3) / 5040.0 };
            int i = w - di + 3; if (i < 0) i += n; else if (i >= n) i -= n;      // 3 samples newer, then older one by one
            double y = 0.0;
            if (i >= 7) { const double* q = b.data() + i; for (int k = 0; k < 8; ++k) y += c[k] * q[-k]; }
            else for (int k = 0; k < 8; ++k) { y += c[k] * b[(size_t) i]; if (--i < 0) i += n; }
            return y;
        }
    };

    struct AllPass
    {
        Delay d; int len = 1;
        void alloc (int L) { len = std::max (2, L); d.alloc (len + 2); }
        inline double process (double x, double g) { const double z = d.readInt (len), v = x - g * z; d.push (v); return z + g * v; }
    };

    // a pitch shifter for the feedback: two crossfaded read heads on a delay line. A head that starts again (at zero gain) picks the place, up to 20 ms further
    // back, where the sound lines up with the other head: without that a held note came out as two notes beside the right one (110 Hz an octave up: 204 and 251 Hz).
    struct Shifter
    {
        Delay d; double W = 2048.0, ph = 0.0, ratio = 2.0, off1 = 0.0, off2 = 0.0;
        std::vector<double> dc; int dw = 0, dn = 1, q = 6, qn = 0, span = 160, win = 160; double qs = 0.0;      // the sound at about 8 kHz, for the search
        void alloc (double sr)
        {
            W = std::round (sr * 0.0427); d.alloc ((int) W * 2 + 8);
            q = std::max (1, (int) std::lround (sr / 8000.0)); span = win = (int) (0.02 * sr / q);
            dn = ((int) W * 2) / q + 8; dc.assign ((size_t) dn, 0.0); clear();
        }
        void clear() { d.clear(); std::fill (dc.begin(), dc.end(), 0.0); dw = qn = 0; qs = 0.0; ph = off1 = off2 = 0.0; }
        inline void put (double x) { d.push (x); qs += x; if (++qn >= q) { dc[(size_t) dw] = qs / q; if (++dw >= dn) dw = 0; qs = 0.0; qn = 0; } }
        inline void skip (double x) { put (x); ph += (1.0 - ratio) / W; ph -= std::floor (ph); }       // the same without the output (a voice at 0)
        inline double process (double x)
        {
            put (x);
            const double was = ph;
            ph += (1.0 - ratio) / W; ph -= std::floor (ph);
            const double p2 = ph + 0.5 >= 1.0 ? ph - 0.5 : ph + 0.5;
            if (std::abs (ph - was) > 0.5) off1 = lineUp (1.0 + W * ph, 1.0 + W * p2 + off2);
            else if ((ph < 0.5) != (was < 0.5)) off2 = lineUp (1.0 + W * p2, 1.0 + W * ph + off1);
            const double s1 = std::sin (3.141592653589793 * ph), s2 = std::sin (3.141592653589793 * p2);
            return d.read (1.0 + W * ph + off1) * s1 * s1 + d.read (1.0 + W * p2 + off2) * s2 * s2;
        }
        // how much further back than `from` the sound is most like the sound at `other` (samples): a coarse search at 8 kHz, then a fine one
        double lineUp (double from, double other) const
        {
            const int a = (int) (from / q), o = (int) (other / q);
            auto at = [this] (int k) { int i = dw - 1 - k; while (i < 0) i += dn; return dc[(size_t) i]; };
            double ref[512], tst[1024]; const int wn = std::min ({ win, 511, dn - 2 - o, dn - 2 - a - span });
            if (wn < 16) return 0.0;
            double eo = 0.0; for (int j = 0; j < wn; ++j) { ref[j] = at (o + j); eo += ref[j] * ref[j]; }
            if (! (eo > 1.0e-18)) return 0.0;
            const int tn = std::min (1023, wn + span); double e = 0.0;
            for (int j = 0; j < tn; ++j) tst[j] = at (a + j);
            for (int j = 0; j < wn; ++j) e += tst[j] * tst[j];
            double best = -1.0; int bk = 0;
            for (int k = 0; k + wn < tn; ++k)
            {
                double c = 0.0; for (int j = 0; j < wn; ++j) c += ref[j] * tst[j + k];
                const double sc = c / std::sqrt (e * eo + 1.0e-24);
                if (sc > best + 1.0e-6) { best = sc; bk = k; }
                e = std::max (0.0, e + tst[k + wn] * tst[k + wn] - tst[k] * tst[k]);
            }
            const int fr = (int) from, ot = (int) other, st = std::max (1, q / 3), fn = wn * q / st; double fb = -1.0e300; int fk = bk * q;
            const double fx = (other - ot) - (from - fr);
            for (int k = std::max (0, bk * q - q); k <= bk * q + q; ++k)
            {
                double c = 0.0, ee = 1.0e-24; for (int j = 0; j < fn; ++j) { const double u = d.readInt (fr + k + j * st), v = d.readInt (ot + j * st); c += u * v; ee += u * u; }
                c /= std::sqrt (ee); if (c > fb) { fb = c; fk = k; }
            }
            return std::max (0.0, fk + fx);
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
            static const int dl[3] = { 113, 167, 241 };      // the diffusers (allocated here, not at the first setParams on the audio thread)
            for (int c = 0; c < 8; ++c) for (int a = 0; a < 3; ++a) diffs[(size_t) c][(size_t) a].alloc ((int) std::lround (dl[a] * (1.0 + 0.11 * c) * (sr / 48000.0)));
            // speeds that were tuned at 48 kHz, the same in seconds at every rate
            auto k48 = [this] (double k) { return sr == 48000.0 ? k : 1.0 - std::pow (1.0 - k, 48000.0 / sr); };
            kSize = k48 (0.00015); kEnvUp = k48 (0.05); kEnvDn = k48 (0.0005); kGateUp = k48 (0.004); kGateDn = k48 (0.0015); kLv = k48 (0.0004); kPk = 1.0 - k48 (0.0003);
            kFrz = 1.0 - std::exp (-1.0 / (0.05 * sr)); kGlide = 1.0 - std::exp (-1.0 / (0.01 * sr)); kWob = 1.0 - std::exp (-1.0 / (0.05 * sr)); kHp = 1.0 - std::exp (-6.283185307179586 * 30.0 / sr);
            wall.prepare (sr);
            ready = false; reset();
        }
        void reset()
        {
            wall.reset(); wallCnt = 31;
            for (auto& l : line) l.clear();
            for (auto& l : pre) l.clear();
            erLine.clear(); for (auto& f : shifter) f.clear();
            for (auto& d : diffs) for (auto& a : d) a.d.clear();
            for (auto& f : lp1) f = 0.0;
            for (auto& f : lp2) f = 0.0;
            for (auto& f : lp3) f = 0.0;
            for (auto& o : out) o.reset();
            lfoT = 0.0; env = duckEnv = duckAmt = 0.0; bloomG = 0.0; quiet = 0; hold = 0; gateG = 1.0; inPk = outPk = shHp = 0.0;
            frz = 0.0;                                                   // always from open: with Freeze already on, the first moment is caught (after a restart it used to hold nothing at all)
            for (int i = 0; i < N; ++i) { lineLv[i] = holdW[i] = wobOff[i] = 0.0; gCur[i] = -1.0; }
            mCnt = 0; snap = fresh = true; cached = false;
            if (ready) { mCur = mT; derive(); }                          // everything stands at its dial (the lengths used to stay where they were on their way)
        }
        void regenerate (unsigned int s) { seedV = s ? s : 1u; cached = false; }
        // for a host that sets the decay as two multiples of Decay (Cabal's Reverb): the low band and the top band, the two between them half way.
        // 0 (Vault itself): the four bands come from Bass Decay and Damping.
        void setBandTimes (double low, double high) { if (low != lowMul || high != highMul) { lowMul = low; highMul = high; cached = false; } }
        void setOutput (sk::OutMode, double) {}
        void command (int) {}
        void setTransport (double, double, bool) {}
        int getLatencySamples() const { return 0; }
        int maxLatencySamples() const { return 0; }

        void setParams (const float* v0)
        {
            if (cached && std::memcmp (v0, last, sizeof last) == 0) return;
            std::memcpy (last, v0, sizeof last); cached = ready = true;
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
                const int al = std::clamp ((int) (v[pAlgo] + 0.5f), 0, 2);
                auto bands = [al] (double dec, double bass, double dmp, float* r)
                {
                    const double bm = std::pow (2.0, (bass - 50.0) / 25.0), dp = dmp * 0.01;
                    r[0] = (float) std::max (0.02, dec * bm); r[1] = (float) std::max (0.02, dec * std::sqrt (bm));
                    r[2] = (float) std::max (0.02, dec * (1.0 - (al == 1 ? 0.35 : 0.6) * dp)); r[3] = (float) std::max (0.02, dec * (1.0 - (al == 1 ? 0.6 : 0.93) * dp));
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
            for (int i = 0; i < N; ++i) tgt[i] = (msLo[algo] + msSpan[algo] * hash01 (seedV, i)) * 0.001 * sr * sz;
            if (snap || seedV != patSeed)
            {
                // another room: the 0.25s change sign over 20 ms, the wobble goes from where it was to where it is now
                Pat np; double ph[N], sp[N];
                for (int i = 0; i < N; ++i)
                {
                    for (int k = 0; k < 8; ++k) { np.inj[k][i] = sgn (seedV, 100 + k, i) * 0.25; np.osg[k][i] = sgn (seedV, 200 + k, i) * 0.25; }
                    np.shIn[i] = sgn (seedV, 300, i) * 0.25; np.shOut[i] = sgn (seedV, 301, i) * 0.25; ph[i] = hash01 (seedV, 400, i); sp[i] = 0.7 + 0.6 * hash01 (seedV, 401, i);
                    if (! snap) wobOff[i] += depthS * (wobble (lfoPh[i], lfoSp[i]) - wobble (ph[i], sp[i]));
                    lfoPh[i] = ph[i]; lfoSp[i] = sp[i];
                }
                if (snap) pat = np; else { patA = pat; patB = np; patT = 0.0; }
                patSeed = seedV;
            }
            tapT.pd = std::round (std::max (1.0, preMs * 0.001 * sr));       // whole samples: half-way between two (15 ms at 44.1 kHz) the whole reverb came out dull
            for (int t = 0; t < 8; ++t)
            {
                tapT.d[t] = tapT.pd + (5.0 + 80.0 * hash01 (seedV, 500, t)) * 0.001 * sr * (0.3 + 0.55 * sz);
                tapT.g[t] = (0.9 - 0.08 * t) * sgn (seedV, 501, t); tapT.pos[t] = (int) (hash01 (seedV, 502, t) * 64.0);
            }
            // the four-band decay times
            rt[0] = std::max (0.02, decay * bassM); rt[1] = std::max (0.02, decay * std::sqrt (bassM)); rt[2] = std::max (0.02, decay * (1.0 - (algo == 1 ? 0.35 : 0.6) * damp)); rt[3] = std::max (0.02, decay * (1.0 - (algo == 1 ? 0.6 : 0.93) * damp));
            if (lowMul > 0.0 && highMul > 0.0) { rt[0] = std::max (0.02, decay * lowMul); rt[1] = std::max (0.02, decay * std::sqrt (lowMul)); rt[2] = std::max (0.02, decay * std::sqrt (highMul)); rt[3] = std::max (0.02, decay * highMul); }
            {   // a guard (1.1.0): the shimmer is fed back into the lines, so at a long decay and a high Shimmer the tail used to grow without end (decay 20 s with Shimmer 45, or decay 6 s with Shimmer 100).
                // One pass round the room loses 10^(-3 * pass / decay); the fed-back copy may add back only a little under that (measured: about a tenth of its gain, here with a margin).
                const double pass = (msLo[algo] + 0.5 * msSpan[algo]) * 0.001, gm = std::pow (10.0, -3.0 * pass * sz / rt[1]);
                shGuard = std::max (0.0, (1.0 / gm - 1.0) / 0.12);
            }
            const double fc[3] = { 250.0, 1000.0, 4000.0 };
            for (int k = 0; k < 3; ++k) aLp[k] = 1.0 - std::exp (-6.283185307179586 * fc[k] / sr);
            diffG = algo == 1 ? std::max (0.6, 0.75 * diff) : 0.75 * diff;
            shG = std::min (shim * 0.85, shGuard); depth = mod01 * 0.002 * sr; lfeT = lfeOn ? 1.0 : 0.0; thruT = dryG > 0.0 ? 1.0 : 0.0;
            if (snap)
            {
                for (int i = 0; i < N; ++i) cur[i] = tgt[i];
                glideAll (true); setCuts(); tapA = tapT; tapX = -1.0; patT = -1.0; snap = false;
            }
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
            glideAll (false);
            if (lowS != lowCut || highS != highCut)
            {
                auto go = [k = kGlide] (double& now, double to) { now *= std::pow (to / now, k); if (std::abs (to / now - 1.0) < 1.0e-4) now = to; };
                go (lowS, lowCut); go (highS, highCut); setCuts();
            }
            if (patT >= 0.0)
            {
                patT += 1.0 / (0.02 * sr);
                if (patT >= 1.0) { pat = patB; patT = -1.0; }
                else { const double* a = &patA.inj[0][0]; const double* b = &patB.inj[0][0]; double* p = &pat.inj[0][0]; for (int i = 0; i < 18 * N; ++i) p[i] = a[i] + (b[i] - a[i]) * patT; }
            }
            if (tapX >= 0.0) { tapX += 1.0 / (0.02 * sr); if (tapX >= 1.0) { tapA = tapB; tapX = -1.0; } }
            if (tapX < 0.0 && tapA != tapT) { tapB = tapT; tapX = 0.0; }
            double x[8] = {}, ip = 0.0;
            for (int c = 0; c < n; ++c) { x[c] = std::abs (in[c]) <= 1.0e6 ? in[c] : 0.0; ip = std::max (ip, std::abs (x[c])); }      // not a number, infinite or absurd: silence
            // activity (for Bloom, Cut and Duck)
            env += (ip - env) * (ip > env ? kEnvUp : kEnvDn);
            const bool active = env > 0.003;
            if (active) { quiet = 0; hold = gateLen; if (bloomMs >= 1.0) bloomG = std::min (1.0, bloomG + 1.0 / (bloomMs * 0.001 * sr)); }
            else { if (++quiet > (int) (0.15 * sr) && bloomMs >= 1.0) bloomG = 0.0; if (hold > 0) --hold; }
            if (bloomMs < 1.0) bloomG = fresh ? 1.0 : std::min (1.0, bloomG + 1.0 / (0.01 * sr));      // Bloom turned to 0 in the middle of a swell opens in 10 ms
            fresh = false;
            const double gTarget = gateLen > 0 ? (hold > 0 || active ? 1.0 : 0.0) : 1.0;
            gateG += (gTarget - gateG) * (gTarget > gateG ? kGateUp : kGateDn);
            duckEnv += (ip - duckEnv) * (ip > duckEnv ? duckA : duckR);
            duckAmt = duckS * std::min (1.0, duckEnv * 3.0);
            frz += (frzT - frz) * kFrz; if (std::abs (frzT - frz) < 1.0e-9) frz = frzT;
            // into the room: pre-delay, diffusers
            const double injG = (1.0 - frz) * bloomG;
            const bool lfe = lfeS > 0.0;
            double mono = 0.0, cm = 0.0;
            double dif[8] = {};
            for (int c = 0; c < n; ++c)
            {
                pre[c].push (x[c]);
                if (c == 3 && ! lfe) continue;
                double s = pre[c].readInt ((int) tapA.pd);
                if (tapX >= 0.0) s += (pre[c].readInt ((int) tapB.pd) - s) * tapX;
                for (int a = 0; a < 3; ++a) s = diffs[c][a].process (s, diffS);
                if (c == 3 && lfeS < 1.0) { dif[c] = s * lfeS; mono += x[c] * lfeS; cm += lfeS; }
                else { dif[c] = s; mono += x[c]; cm += 1.0; }
            }
            mono = cm > 0.0 ? mono / std::sqrt (std::max (cm, 1.0)) : 0.0;
            erLine.push (mono);
            // the lines
            double d[N], f[N], mix16[N];
            lfoT += modRate / sr;                                          // never wrapped: each line has its own speed, so a wrap (after 55 minutes at 3 Hz) jumped
            double sh = 0.0;
            for (int i = 0; i < N; ++i)
            {
                if (cur[i] != tgt[i]) { cur[i] += (tgt[i] - cur[i]) * kSize; if (std::abs (tgt[i] - cur[i]) < 1.0e-6) cur[i] = tgt[i]; }
                double wo = depthS * wobble (lfoPh[i], lfoSp[i]);
                if (wobOff[i] != 0.0) { wo += wobOff[i]; wobOff[i] -= wobOff[i] * kWob; if (std::abs (wobOff[i]) < 1.0e-7) wobOff[i] = 0.0; }
                const double dl = std::max (4.0, cur[i] + wo);
                double own = d[i] = line[i].readFine (dl);
                // Freeze: the room itself goes round on whole, still delays, so nothing is lost however long it is held; the wobble is only in what you hear
                const bool still = frzT > 0.5 && std::abs (tgt[i] - cur[i]) < 0.5;
                if (holdW[i] > 0.0 || still)
                {
                    if (holdW[i] <= 0.0) holdD[i] = (int) std::lround (std::max (4.0, tgt[i]));
                    if (still && holdD[i] != (int) std::lround (std::max (4.0, tgt[i]))) holdW[i] = std::max (0.0, holdW[i] - kHold);
                    else holdW[i] = still ? std::min (1.0, holdW[i] + kHold) : std::max (0.0, holdW[i] - kHold);
                    own += (line[i].readInt (holdD[i]) - own) * holdW[i];
                }
                // the decay filter
                if (cur[i] != gCur[i])
                {
                    gCur[i] = cur[i]; const double dsec = std::max (2.0, cur[i]) / sr;
                    for (int b = 0; b < 4; ++b) gLine[i][b] = std::pow (10.0, -3.0 * dsec / rtS[b]);
                }
                lp1[i] += (own - lp1[i]) * aLp[0]; lp2[i] += (own - lp2[i]) * aLp[1]; lp3[i] += (own - lp3[i]) * aLp[2];
                const double b0 = lp1[i], b1 = lp2[i] - lp1[i], b2 = lp3[i] - lp2[i], b3 = own - lp3[i];
                double gb[4];
                for (int b = 0; b < 4; ++b) { const double g = gLine[i][b]; gb[b] = g + (1.0 - g) * frz; }
                f[i] = b0 * gb[0] + b1 * gb[1] + b2 * gb[2] + b3 * gb[3];
                heard[i] = holdW[i] > 0.0 ? f[i] + (d[i] - own) * frz : f[i];
                sh += f[i] * pat.shIn[i];
            }
            shHp += (sh - shHp) * kHp; sh -= shHp;                          // nothing under 30 Hz goes round the shimmer: four voices at once piled up there without end
            // Hadamard mix
            for (int i = 0; i < N; ++i) mix16[i] = f[i];
            for (int len = 1; len < N; len <<= 1)
                for (int i = 0; i < N; i += len << 1)
                    for (int j = i; j < i + len; ++j) { const double a = mix16[j], b = mix16[j + len]; mix16[j] = a + b; mix16[j + len] = a - b; }
            double shifted = 0.0;
            for (int k = 0; k < 4; ++k) { if (shimS > 0.0 && voiceS[k] > 0.0) shifted += shifter[(size_t) k].process (sh) * voiceS[k]; else shifter[(size_t) k].skip (sh); }      // fed with Shimmer at 0 too: turned up, it used to start with a hard edge
            const double shF = shGS * (1.0 - frz);
            for (int i = 0; i < N; ++i)
            {
                double in16 = 0.0;
                for (int c = 0; c < n; ++c) in16 += dif[c] * pat.inj[c][i];
                line[i].push (std::isfinite (mix16[i]) ? mix16[i] * 0.25 + in16 * injG + shifted * pat.shOut[i] * shF : 0.0);
                lineLv[i] += (std::abs (f[i]) - lineLv[i]) * kLv;
            }
            // the outputs
            double w[8] = {};
            for (int k = 0; k < n; ++k)
            {
                if (k == 3 && ! lfe) continue;
                double s = 0.0;
                for (int i = 0; i < N; ++i) s += heard[i] * pat.osg[k][i];
                w[k] = s;
            }
            // 1.9.0: the shimmer is heard directly too (not only fed back into the lines), so it is clearly there at moderate settings
            // (as loud on the right as on the left: the right had 0.92 of it, 0.7 dB less)
            if (shimS > 0.0 && shifted != 0.0) { const double sd = shifted * shimS * 1.4 * (1.0 - frz); for (int k = 0; k < n; ++k) if (k != 3) w[k] += sd * (n > 2 && k == 2 ? 1.0 : 0.96083); }
            // early reflections
            if (earlyS > 0.0)
            {
                static const int ring5[5] = { 0, 2, 1, 5, 4 }, ring7[7] = { 0, 2, 1, 5, 7, 6, 4 };
                auto reflect = [&] (const Taps& tp, double g)
                {
                    for (int t = 0; t < 8; ++t)
                    {
                        const double tap = erLine.read (tp.d[t]) * tp.g[t] * earlyS * 0.5 * g; const int p = t + tp.pos[t];
                        w[n == 1 ? 0 : n == 2 ? p % 2 : (n >= 8 ? ring7[p % 7] : ring5[p % 5])] += tap;
                    }
                };
                if (tapX < 0.0) reflect (tapA, 1.0); else { reflect (tapA, 1.0 - tapX); reflect (tapB, tapX); }
            }
            // wet chain
            const double wetGate = (1.0 - duckAmt) * gateG;
            for (int k = 0; k < n; ++k)
            {
                if (k == 3 && ! lfe) continue;
                double s = w[k];
                s = out[k].lp.process (out[k].hp.process (s));
                w[k] = s * wetGate;
            }
            if (widthS != 1.0)
            {
                auto ms = [&] (int a, int b) { const double m = 0.5 * (w[a] + w[b]), s = 0.5 * (w[a] - w[b]) * widthS; w[a] = m + s; w[b] = m - s; };
                if (n >= 2) ms (0, 1);
                if (n >= 6) ms (4, 5);
                if (n >= 8) ms (6, 7);
            }
            double op = 0.0;
            for (int k = 0; k < 8; ++k)
            {
                double r = 0.0;
                if (k < n) r = (x[k] * dryS + w[k] * wetS) * outS;
                if (k == 3 && lfeS < 1.0 && k < n) r = (x[k] * thruS * (1.0 - lfeS) + (x[k] * dryS + w[k] * wetS) * lfeS) * outS;      // not reverbed: dry (and out with the dry at Mix 100)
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
            inPk = std::max (inPk * kPk, ip); outPk = std::max (outPk * kPk, op);
        }
        void process (double inL, double inR, double* o) { const double i2[2] = { inL, inR }; processMulti (i2, 2, o); }

        static constexpr double kWetScale = 1.6;

    private:
        struct Out { sk::Biquad hp, lp; void reset() { hp.reset(); lp.reset(); } };
        struct Pat { double inj[8][N] {}, osg[8][N] {}, shIn[N] {}, shOut[N] {}; };      // the signs of a room (18 x N numbers in a row)
        static_assert (sizeof (Pat) == 18 * N * sizeof (double), "Pat is read as one row of numbers");
        struct Taps                                                                      // the pre-delay and the reflections; a change crosses over in 20 ms
        {
            double pd = 1.0, d[8] {}, g[8] {}; int pos[8] {};
            bool operator!= (const Taps& o) const { if (pd != o.pd) return true; for (int t = 0; t < 8; ++t) if (d[t] != o.d[t] || g[t] != o.g[t] || pos[t] != o.pos[t]) return true; return false; }
        };
        double wobble (double ph, double sp) const { return std::sin (6.283185307179586 * (ph + lfoT * sp)); }
        void setCuts()
        {
            out[0].hp.highpass (sr, lowS, 0.7071); out[0].lp.lowpass (sr, highS, 0.7071);
            auto same = [] (sk::Biquad& b, const sk::Biquad& a) { b.b0 = a.b0; b.b1 = a.b1; b.b2 = a.b2; b.a1 = a.a1; b.a2 = a.a2; };      // the numbers, not what is in the filter
            for (size_t i = 1; i < 8; ++i) { same (out[i].hp, out[0].hp); same (out[i].lp, out[0].lp); }
        }
        // every dial glides to its place in about 10 ms (they used to jump, with a click), then stands exactly on it
        void glideAll (bool jump)
        {
            auto go = [&] (double& now, double to, double k) { if (now == to) return false; now += (to - now) * k; if (jump || std::abs (to - now) < 1.0e-6 * (1.0 + std::abs (to))) now = to; return true; };
            go (dryS, dryG, kGlide); go (wetS, wetG, kGlide); go (outS, outG, kGlide); go (duckS, duck, kGlide); go (earlyS, early, kGlide); go (widthS, width, kGlide);
            go (shimS, shim, kGlide); go (shGS, shG, kGlide); go (diffS, diffG, kGlide); go (thruS, thruT, kGlide); go (depthS, depth, kWob);
            for (int k = 0; k < 4; ++k) go (voiceS[k], voiceG[k], kGlide);
            if (lfeS == 0.0 && lfeT > 0.0) { for (auto& a : diffs[3]) a.d.clear(); out[3].reset(); }      // the LFE's own path has stood still since it was last on
            go (lfeS, lfeT, kGlide);
            bool mv = false; for (int b = 0; b < 4; ++b) if (go (rtS[b], rt[b], kGlide)) mv = true;
            if (mv) for (auto& g : gCur) g = -1.0;
            if (jump) { lowS = lowCut; highS = highCut; }
        }
        double sr = 48000.0;
        sk::occ::Wall wall; int wallCnt = 31;
        std::array<Delay, N> line; std::array<Delay, 8> pre; Delay erLine; std::array<Shifter, 4> shifter; double voiceG[4] = { 1, 0, 0, 0 }, duckA = 0.003, duckR = 0.0003, shGuard = 1.0e9;
        std::array<std::array<AllPass, 3>, 8> diffs;
        std::array<Out, 8> out;
        float last[kNumParams] {}, pv[kNumParams] {}; double mCur = 0.0, mT = 0.0, doorK = 0.0, sizeA = 1.0, sizeB = 1.0; float rtA[4] = { 2, 2, 2, 2 }, rtB[4] = { 2, 2, 2, 2 }; int mCnt = 0; bool cached = false, snap = true;
        uint32_t seedV = 1;
        double lowMul = 0.0, highMul = 0.0;
        int algo = 0; double sz = 1.0, decay = 2.5, diff = 0.7, damp = 0.4, bassM = 1.0, mod01 = 0.3, modRate = 0.4, dryG = 1.0, wetG = 1.0, outG = 1.0, preMs = 15.0, early = 0.5, width = 1.0, shim = 0.0;
        double bloomMs = 0.0, frzT = 0.0, frz = 0.0, duck = 0.0, place = 0.0, lowCut = 20.0, highCut = 20000.0, rt[4] = { 2, 2, 2, 2 }, aLp[3] = {};
        int gateLen = 0, slotsUsed = 2; bool lfeOn = false;
        double tgt[N] = {}, cur[N] = {}, lfoPh[N] = {}, lfoSp[N] = {};
        Pat pat, patA, patB; double patT = -1.0; uint32_t patSeed = 0; Taps tapA, tapB, tapT; double tapX = -1.0;
        // where the dials are now (glideAll), and the speeds for this sample rate (prepare)
        double dryS = 1.0, wetS = 1.0, outS = 1.0, duckS = 0.0, earlyS = 0.5, widthS = 1.0, shimS = 0.0, shG = 0.0, shGS = 0.0, diffG = 0.5, diffS = 0.5, thruT = 1.0, thruS = 1.0, depth = 0.0, depthS = 0.0, voiceS[4] = {};
        double lfeT = 0.0, lfeS = 0.0, rtS[4] = { 2, 2, 2, 2 }, lowS = 20.0, highS = 20000.0; bool ready = false, fresh = true;
        double kSize = 0.00015, kEnvUp = 0.05, kEnvDn = 0.0005, kGateUp = 0.004, kGateDn = 0.0015, kLv = 0.0004, kPk = 0.9997, kFrz = 0.0004, kGlide = 0.002, kWob = 0.0004, kHp = 0.004;
        static constexpr double kHold = 1.0 / 1024.0;
        double holdW[N] = {}, wobOff[N] = {}, gCur[N] = {}, gLine[N][4] = {}, heard[N] = {}, shHp = 0.0; int holdD[N] = {};
        double lp1[N] = {}, lp2[N] = {}, lp3[N] = {}, lineLv[N] = {};
        double lfoT = 0.0, env = 0.0, duckEnv = 0.0, duckAmt = 0.0, bloomG = 0.0, gateG = 1.0; int quiet = 0, hold = 0;
        double inPk = 0.0, outPk = 0.0;
    };
}
