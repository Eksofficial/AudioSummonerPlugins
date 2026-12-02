#pragma once

// Nimbus DSP (plain C++, no JUCE): a real-time granular processor with a built-in reverb, after Mutable Instruments' Clouds and Beads.
//
//   The input is recorded into a circular buffer (1 to 8 s, mono or stereo, or lo-fi: 8-bit mu-law at half the rate). Freeze stops the recording.
//   Granular      grains (a window over a piece of the buffer, played at a pitch ratio, maybe backwards, panned, maybe filtered) are started at random
//                 moments (Density below the middle) or on an even beat (above it); Position is how far back, Size how long, Texture the window.
//   Stretch       grains on an even beat with a read head that moves at its own speed (Density): time stretching and pitch shifting separately.
//   Looping Delay a delay (Position = time) made of crossfading grains, so it can shift pitch; with Freeze the buffer loops.
//   Spectral      a phase vocoder (1024 points, 75 % overlap) reading the buffer at Position: Pitch moves the bins, Size blurs, Density thins to the
//                 strongest partials, Texture scrambles phases and punches holes, Spread decorrelates the channels.
//   After the cloud: the feedback (back into the buffer, high-passed and soft-clipped), then the reverb (two eight-line FDNs, diffused and modulated,
//   with a pre-delay), Blend (equal power), Output and a look-ahead limiter. Only the front pair is processed; other channels pass through.
// processMulti: in = 8 slots (L R C LFE Ls Rs Lsr Rsr), numIn = 1, 2, 6 or 8; out = the same slots.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkSpectrum.h"
#include "NimbusParams.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstring>

namespace nmb
{
    constexpr int kMaxGrains = 40, kWave = 200, kFftN = 1024, kHop = 256, kBins = kFftN / 2 + 1;

    class Dsp
    {
    public:
        enum Command { cmdNone = 0, cmdFire = 1 };
        struct GrainView { float lag = 0.0f, prog = 0.0f, amp = 0.0f, pan = 0.0f, len = 0.0f; bool on = false; };
        struct View
        {
            int mode = 0, slots = 2, quality = 0;
            float headFrac = 0.0f, availSec = 0.0f, bufSec = 1.0f, overlap = 0.0f, fire = 0.0f;
            bool frozen = false, stereoBuf = true, lofi = false;
            std::array<GrainView, kMaxGrains> gr {};
            std::array<float, kWave> wave {};
            std::array<float, sk::SpecAnalyser::kCols> spec {};
            float inLevel = 0.0f, outLevel = 0.0f;
        };

        //==========================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            cap = (int) (8.0 * sr) + 8192;
            bufL.assign ((size_t) cap, 0.0f); bufR.assign ((size_t) cap, 0.0f);
            fdn[0].prepare (sr, 2.5, 987123u); fdn[1].prepare (sr, 2.5, 55512u);
            for (auto& r : pre) r.init ((int) (0.25 * sr) + 16);
            for (auto& b : fbHp) b.highpass (sr, 140.0);
            lim.prepare (sr, 1.5, 80.0, true);
            wetSpec.prepare (sr);
            initFft();
            for (int i = 0; i < kNumParams; ++i) pv[(size_t) i] = kParams[i].def;
            cached = false; qualityNow = -1; revCached = false;
            rng.seed (24680u);
            reset();
        }
        void reset()
        {
            std::fill (bufL.begin(), bufL.end(), 0.0f); std::fill (bufR.begin(), bufR.end(), 0.0f);
            wr = 0; filled = 0;
            for (auto& g : grains) g.on = false;
            for (auto& f : fdn) f.reset();
            for (auto& r : pre) r.clear();
            for (auto& b : fbHp) b.reset();
            lim.reset(); wetSpec.reset();
            countdown = 1.0; drift = 0.0; fbPrev[0] = fbPrev[1] = 0.0; holdL = holdR = 0.0; holdN = 0;
            for (auto& s : sp) s.reset();
            inPk = outPk = 0.0; tick = 0; fireNow = false; fireView = 0.0f;
        }
        void regenerate (unsigned int) {}
        void setOutput (sk::OutMode, double) {}
        void command (int c) { if (c == cmdFire) fireNow = true; }
        void setTransport (double, double, bool) {}
        int getLatencySamples() const { return lim.latency(); }
        int maxLatencySamples() const { return getLatencySamples(); }

        void setParams (const float* v)
        {
            if (cached && std::memcmp (v, last, sizeof last) == 0) return;
            std::memcpy (last, v, sizeof last); cached = true;
            for (int i = 0; i < kNumParams; ++i) pv[(size_t) i] = v[i];
            mode = std::clamp ((int) (v[pMode] + 0.5f), 0, 3);
            position = v[pPosition] * 0.01; size = v[pSize] * 0.01; pitch = v[pPitch]; density = v[pDensity] * 0.01; texture = v[pTexture] * 0.01;
            scatter = v[pScatter] * 0.01; jitter = v[pJitter] * 0.01; reverseP = v[pReverse] * 0.01; quant = std::clamp ((int) (v[pQuant] + 0.5f), 0, 6);
            spread = v[pSpread] * 0.01; inG = sk::dbToLin (v[pGain]); feedback = v[pFeedback] * 0.01; mix = v[pMix] * 0.01;
            frozenReq = v[pFreeze] > 0.5f;
            const int q = std::clamp ((int) (v[pQuality] + 0.5f), 0, 3);
            if (q != qualityNow) { qualityNow = q; bufLen = std::min (cap, (int) (kQualitySeconds[q] * sr)); stereoBuf = (q % 2) == 0; lofi = q >= 2; wr = 0; filled = 0; std::fill (bufL.begin(), bufL.end(), 0.0f); std::fill (bufR.begin(), bufR.end(), 0.0f); for (auto& g : grains) g.on = false; for (auto& s : sp) s.reset(); }
            rev = v[pReverb] * 0.01;
            fdn[0].set (v[pRevSize] * 0.01 * 1.3, v[pRevTime], 20000.0 * std::pow (0.07, v[pRevDamp] * 0.01) , 0.3 + 2.4 * v[pRevMod] * 0.01);
            fdn[1].set (v[pRevSize] * 0.01 * 1.3 * 1.07, v[pRevTime], 20000.0 * std::pow (0.07, v[pRevDamp] * 0.01), 0.3 + 2.4 * v[pRevMod] * 0.01);
            for (auto& f : fdn) f.setDiffusion (0.72);
            preSamples = v[pRevPre] * 0.001 * sr;
            outG = sk::dbToLin (v[pOutput]);
            lim.setCeiling (sk::dbToLin (v[pCeiling]));
        }

        //==========================================================================
        void fillView (View& v) const
        {
            v.mode = mode; v.slots = slotsUsed; v.quality = qualityNow < 0 ? 0 : qualityNow; v.frozen = frozen; v.stereoBuf = stereoBuf; v.lofi = lofi;
            const double av = (double) avail();
            v.availSec = (float) (av / sr); v.bufSec = (float) (bufLen / sr);
            v.headFrac = av > 1.0 ? (float) std::clamp (headLagNow / av, 0.0, 1.0) : 0.0f;
            v.overlap = (float) overlapNow; v.fire = fireView;
            for (int i = 0; i < kMaxGrains; ++i)
            {
                const Grain& g = grains[(size_t) i]; auto& o = v.gr[(size_t) i];
                o.on = g.on;
                if (g.on && av > 1.0)
                {
                    double lag = (double) wr - g.src; while (lag < 0.0) lag += bufLen; while (lag >= bufLen) lag -= bufLen;
                    o.lag = (float) std::clamp (lag / av, 0.0, 1.0); o.prog = (float) g.age / (float) std::max (1, g.len); o.amp = (float) std::min (1.0, g.amp * 1.2); o.pan = (float) g.pan;
                    o.len = (float) std::min (1.0, (double) g.len * std::abs (g.inc) / av);
                }
            }
            // the buffer as a picture: oldest on the left, the newest on the right (a few samples of each column)
            const int a = (int) av;
            for (int c = 0; c < kWave; ++c)
            {
                if (a < 2) { v.wave[(size_t) c] = 0.0f; continue; }
                const int s0 = (int) ((double) c * a / kWave), s1 = std::max (s0 + 1, (int) ((double) (c + 1) * a / kWave)), step = std::max (1, (s1 - s0) / 12);
                float pk = 0.0f;
                for (int s = s0; s < s1; s += step)
                {
                    int idx = wr - a + s; while (idx < 0) idx += bufLen; while (idx >= bufLen) idx -= bufLen;
                    pk = std::max (pk, std::abs (bufL[(size_t) idx]));
                }
                v.wave[(size_t) c] = std::min (1.0f, pk);
            }
            v.spec = wetSpec.cols();
            v.inLevel = (float) std::min (1.0, inPk); v.outLevel = (float) std::min (1.0, outPk);
        }

        //==========================================================================
        // the pitch of a grain in semitones, after Jitter and Quantize
        static double quantise (double semis, int q)
        {
            static const int sc[7][8] = { { 0 }, { 0 }, { 0, 12 }, { 0, 7, 12 }, { 0, 2, 4, 7, 9, 12 }, { 0, 2, 4, 5, 7, 9, 11, 12 }, { 0, 2, 3, 5, 7, 8, 10, 12 } };
            static const int cnt[7] = { 0, 0, 2, 3, 6, 8, 8 };
            if (q == 0) return semis;
            if (q == 1) return std::round (semis);
            const double oct = std::floor (semis / 12.0), r = semis - oct * 12.0;
            double best = 0.0, bd = 1.0e9;
            for (int i = 0; i < cnt[q]; ++i) { const double d = std::abs (r - sc[q][i]); if (d < bd) { bd = d; best = sc[q][i]; } }
            return oct * 12.0 + best;
        }

        void processMulti (const double* in, int numIn, double* out)
        {
            const int n = numIn >= 8 ? 8 : (numIn >= 6 ? 6 : std::max (1, std::min (2, numIn)));
            slotsUsed = n;
            ++tick;
            frozen = isFrozen();
            const double inL = in[0], inR = n >= 2 ? in[1] : in[0];
            // ---- record (the input and the feedback), unless frozen
            {
                double xl = inL * inG + fbPrev[0], xr = inR * inG + fbPrev[1];
                if (! stereoBuf) { xl = 0.5 * (xl + xr); xr = xl; }
                if (lofi) { if ((holdN++ & 1) == 0) { holdL = mulaw (xl); holdR = mulaw (xr); } xl = holdL; xr = holdR; }
                if (! frozen)
                {
                    bufL[(size_t) wr] = (float) xl; bufR[(size_t) wr] = (float) xr;
                    if (++wr >= bufLen) wr = 0;
                    if (filled < bufLen) ++filled;
                }
            }
            // ---- the cloud
            double gl = 0.0, gr = 0.0;
            if (mode == 3) spectral (gl, gr); else granular (gl, gr);
            // ---- the feedback: the cloud goes round again, without its lows, soft-clipped
            if (feedback > 0.0)
            {
                fbPrev[0] = softClip (fbHp[0].process (gl)) * feedback * 1.05; fbPrev[1] = softClip (fbHp[1].process (gr)) * feedback * 1.05;
            }
            else { fbPrev[0] = fbPrev[1] = 0.0; }
            // ---- the reverb
            double rl = 0.0, rr = 0.0;
            if (rev > 0.001)
            {
                pre[0].push (gl); pre[1].push (gr);
                double sl = gl, sr2 = gr;
                if (preSamples > 1.0) { const double d = std::min (preSamples, (double) pre[0].size - 8.0); sl = pre[0].read (d); sr2 = pre[1].read (d); }
                double aL, aR, bL, bR;
                fdn[0].process (sl, aL, aR); fdn[1].process (sr2, bL, bR);
                rl = aL * 0.72 + bL * 0.28; rr = bR * 0.72 + aR * 0.28;
            }
            double wl = gl * (1.0 - 0.35 * rev) + rl * rev * 1.25, wr2 = gr * (1.0 - 0.35 * rev) + rr * rev * 1.25;
            wetSpec.push (0.5 * (wl + wr2));
            // ---- blend, output, limiter
            const double dryG = std::cos (mix * 1.5707963267948966), wetG = std::sin (mix * 1.5707963267948966);
            double o[8] = {};
            for (int c = 0; c < n; ++c) o[c] = in[c];
            o[0] = (inL * dryG + (std::isfinite (wl) ? wl : 0.0) * wetG) * outG;
            if (n >= 2) o[1] = (inR * dryG + (std::isfinite (wr2) ? wr2 : 0.0) * wetG) * outG;
            else o[0] = (inL * dryG + (std::isfinite (wl + wr2) ? 0.5 * (wl + wr2) : 0.0) * wetG) * outG;
            if (n >= 2) lim.process (o[0], o[1], o[0], o[1]); else { double dummy = 0.0, dl = o[0]; lim.process (dl, dl, o[0], dummy); }
            double op = 0.0;
            for (int k = 0; k < 8; ++k) { out[k] = k < n ? o[k] : 0.0; op = std::max (op, std::abs (out[k])); }
            if (! std::isfinite (op)) { for (int k = 0; k < 8; ++k) out[k] = 0.0; reset(); }
            inPk = std::max (inPk * 0.9997, std::max (std::abs (inL), std::abs (inR))); outPk = std::max (outPk * 0.9997, op);
            fireView *= 0.9995f;
        }
        void process (double inL, double inR, double* out) { const double i2[2] = { inL, inR }; processMulti (i2, 2, out); }

    private:
        //==========================================================================
        struct Grain
        {
            bool on = false; double src = 0.0, inc = 1.0, gl = 1.0, gr = 1.0, amp = 1.0, pan = 0.0, wa = 0.5, wd = 2.0, fk = 0.0, sL = 0.0, sR = 0.0;
            int len = 1, age = 0, wtype = 0, ftype = 0;
        };

        // Freeze takes hold once there is something to hold (half a second recorded): a preset that is frozen from the start records first
        bool isFrozen() const { return frozenReq && filled >= std::min (bufLen, (int) (0.5 * sr)); }
        int avail() const { return std::max(0, std::min (filled, bufLen)); }
        static double softClip (double x) { const double a = std::abs (x); return a <= 1.0 ? x : (x < 0 ? -1.0 : 1.0) * (1.0 + std::tanh (a - 1.0)); }
        static double mulaw (double x)
        {
            const double mu = 255.0, a = std::min (1.0, std::abs (x));
            double y = std::log (1.0 + mu * a) / std::log (1.0 + mu);
            y = std::round (y * 127.0) / 127.0;
            const double e = (std::pow (1.0 + mu, y) - 1.0) / mu;
            return x < 0 ? -e : e;
        }
        int wrapI (int i) const { while (i < 0) i += bufLen; while (i >= bufLen) i -= bufLen; return i; }
        double readCubic (const std::vector<float>& b, double idx) const
        {
            while (idx < 0.0) idx += bufLen; while (idx >= bufLen) idx -= bufLen;
            const int i = (int) idx; const double f = idx - i;
            const double y0 = b[(size_t) wrapI (i - 1)], y1 = b[(size_t) i], y2 = b[(size_t) wrapI (i + 1)], y3 = b[(size_t) wrapI (i + 2)];
            const double c1 = 0.5 * (y2 - y0), c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3, c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
            return ((c3 * f + c2) * f + c1) * f + y1;
        }
        static double ramp (double u) { u = std::clamp (u, 0.0, 1.0); return 0.5 - 0.5 * std::cos (3.141592653589793 * u); }
        static double windowOf (const Grain& g)
        {
            const double x = (double) g.age / (double) std::max (1, g.len);
            if (g.wtype == 0)
            {
                const double a = std::max (0.001, g.wa);
                return x < a ? ramp (x / a) : (x > 1.0 - a ? ramp ((1.0 - x) / a) : 1.0);
            }
            const double atk = 0.04;
            return x < atk ? ramp (x / atk) : std::pow (std::max (0.0, 1.0 - (x - atk) / (1.0 - atk)), g.wd);
        }

        // the lag (samples behind the write head) a grain starts at: forward grains from `lag` upwards in time, reversed ones from the newer end downwards
        double lagFor (double p, double regionLen, double ratio, bool rev, int len) const
        {
            const double av = (double) avail();
            if (rev)
            {
                const double top = 64.0, maxTop = std::max (top, av - regionLen - 4.0);
                return top + p * (maxTop - top);
            }
            const double minLag = frozen ? regionLen + 64.0 : (ratio > 1.0 ? (double) len * (ratio - 1.0) + 64.0 : 64.0);
            const double maxLag = std::max (minLag, av - 2.0);
            return minLag + p * (maxLag - minLag);
        }

        void spawn (double p, int len, double lagOverride, bool forceRegular)
        {
            // find a free voice (or steal the oldest)
            int ix = -1, oldest = 0, oldAge = -1;
            for (int i = 0; i < kMaxGrains; ++i) { if (! grains[(size_t) i].on) { ix = i; break; } if (grains[(size_t) i].age > oldAge) { oldAge = grains[(size_t) i].age; oldest = i; } }
            if (ix < 0) ix = oldest;
            Grain& g = grains[(size_t) ix];
            // pitch
            double semis = pitch;
            if (jitter > 0.0) semis += rng.bip() * jitter * 12.0;
            semis = quantise (semis, quant);
            semis = std::clamp (semis, -36.0, 36.0);
            const double ratio = std::pow (2.0, semis / 12.0);
            const bool rev = reverseP > 0.0 && rng.uni() < reverseP;
            if (scatter > 0.0 && ! forceRegular) p = std::clamp (p + rng.bip() * scatter * 0.5, 0.0, 1.0);
            const double regionLen = (double) len * ratio;
            const double lag = lagOverride >= 0.0 ? lagOverride : lagFor (p, regionLen, ratio, rev, len);
            g.on = true; g.age = 0; g.len = std::max (16, len);
            g.src = (double) wr - lag; while (g.src < 0.0) g.src += bufLen; while (g.src >= bufLen) g.src -= bufLen;
            g.inc = rev ? -ratio : ratio;
            // window: Texture 0 is a Hann, the middle a flat-topped trapezoid, above it a pluck that decays
            const double t = std::clamp (texture / 0.6, 0.0, 1.0);
            if (mode == 2 && frozen) { g.wtype = 0; g.wa = xfadeFrac; }
            else if (t < 0.5) { const double u = t * 2.0; g.wtype = 0; g.wa = 0.5 * (1.0 - u) + 0.06 * u; }
            else { const double u = (t - 0.5) * 2.0; g.wtype = 1; g.wd = 1.0 + 3.5 * u; }
            // pan: a stereo buffer is balanced, a mono one is panned
            g.pan = spread * rng.bip(); sk::panGains (g.pan, g.gl, g.gr);
            // a filter for the high Textures
            g.ftype = 0; g.sL = g.sR = 0.0;
            if (texture > 0.6)
            {
                const double u = (texture - 0.6) / 0.4;
                if (rng.uni() < 0.25 + 0.75 * u)
                {
                    g.ftype = rng.chance (0.5) ? 1 : 2;
                    const double f = 220.0 * std::pow (40.0, rng.uni());
                    g.fk = std::exp (-6.283185307179586 * std::min (f, sr * 0.45) / sr);
                }
            }
            g.amp = ampFor (overlapNow);
        }
        static double ampFor (double ovl) { return 1.0 / std::sqrt (std::max (1.0, ovl * 0.5)); }

        double sizeSamples() const
        {
            const double ms = 5.0 * std::pow (200.0, size);                 // 5 ms to 1 s
            return std::min (ms * 0.001 * sr, (double) std::max (64, avail() / 2));
        }

        void granular (double& outL, double& outR)
        {
            const double av = (double) avail();
            if (av < 64.0) { outL = outR = 0.0; headLagNow = 0.0; render (outL, outR); return; }
            const int len = (int) std::max (32.0, sizeSamples());
            double p = position;
            if (mode == 1)
            {
                // Stretch: the read head moves at its own speed; Position is where it starts, Density the speed (left of the middle faster, right slower)
                const double s = (0.5 - density) * 2.0;
                const double speed = s > 0.0 ? 1.0 + 3.0 * s : 1.0 + s;
                drift += (frozen ? 0.0 : 1.0) - speed;
                const double base = 64.0 + p * std::max (0.0, av - 64.0 - 2.0 * len), span = std::max (4.0 * len, av - base - 2.0 * len);
                while (drift >= span) drift -= span; while (drift < 0.0) drift += span;
                headLagNow = std::min (av, base + drift);
                overlapNow = 3.0;
                if (--countdown <= 0.0) { spawn (0.0, len, std::min (av - 2.0, headLagNow + (frozen ? (double) len * 1.2 : 0.0)), true); countdown += std::max (4.0, (double) len / overlapNow); }
            }
            else if (mode == 2)
            {
                // Looping Delay: a delay made of crossfading grains (Position is its time); frozen, the buffer between Position and Size loops
                const double minT = 0.02 * sr;
                if (frozen)
                {
                    const double loop = std::clamp (minT * 2.0 + size * size * av, minT * 2.0, std::max (minT * 2.0, av * 0.98));
                    xfadeFrac = std::clamp (0.06 * sr / (loop + 0.12 * sr), 0.01, 0.2);
                    const double xf = loop * xfadeFrac;
                    const double startLag = std::min (av - 2.0, loop + xf + position * std::max (0.0, av - loop - 2.0 * xf - 4.0));
                    headLagNow = startLag;
                    overlapNow = 1.0 + 2.0 * xfadeFrac;
                    if (--countdown <= 0.0) { spawn (0.0, (int) (loop + 2.0 * xf), startLag + xf, true); countdown += loop; }
                }
                else
                {
                    const double t = std::min (av - 2.0, minT + position * position * std::max (0.0, 0.97 * (double) bufLen - minT));
                    const double wobble = scatter > 0.0 ? rng.bip() * scatter * 0.004 * sr : 0.0;
                    headLagNow = t;
                    overlapNow = 2.0;
                    const int xl = std::max (64, (int) std::min (sizeSamples() * 1.6, t * 0.9 + 256.0));
                    if (--countdown <= 0.0)
                    {
                        const double ratio = std::pow (2.0, quantise (pitch, quant) / 12.0);
                        const double lag = std::max (t + wobble, ratio > 1.0 ? (double) xl * (ratio - 1.0) + 64.0 : 64.0);
                        spawn (0.0, xl, std::min (av - 2.0, lag), true); countdown += std::max (4.0, (double) xl * 0.5);
                    }
                }
            }
            else
            {
                // Granular: Density below the middle is random and sparse, above it an even beat with more and more overlap
                const double ovl = 0.12 + 8.0 * density * density;
                overlapNow = ovl;
                headLagNow = frozen ? p * av : p * av;
                if (--countdown <= 0.0 || fireNow)
                {
                    if (fireNow) { fireNow = false; fireView = 1.0f; spawn (p, len, -1.0, false); }
                    else
                    {
                        spawn (p, len, -1.0, false);
                        const double mean = std::clamp ((double) len / ovl, 8.0, 4.0 * sr);
                        const double randomness = std::clamp ((0.55 - density) * 2.0, 0.0, 1.0);
                        const double e = -std::log (std::max (1.0e-4, rng.uni()));
                        countdown += mean * ((1.0 - randomness) + randomness * e);
                    }
                }
            }
            if (fireNow) { fireNow = false; fireView = 1.0f; spawn (position, len, -1.0, false); }
            render (outL, outR);
        }

        void render (double& outL, double& outR)
        {
            double sl = 0.0, sr2 = 0.0;
            for (auto& g : grains)
            {
                if (! g.on) continue;
                const double w = windowOf (g) * g.amp;
                double a = readCubic (bufL, g.src), b = stereoBuf ? readCubic (bufR, g.src) : a;
                if (g.ftype == 1) { g.sL = g.fk * g.sL + (1.0 - g.fk) * a; g.sR = g.fk * g.sR + (1.0 - g.fk) * b; a = g.sL; b = g.sR; }
                else if (g.ftype == 2) { g.sL = g.fk * g.sL + (1.0 - g.fk) * a; g.sR = g.fk * g.sR + (1.0 - g.fk) * b; a -= g.sL; b -= g.sR; }
                sl += a * w * g.gl; sr2 += b * w * g.gr;
                g.src += g.inc; while (g.src < 0.0) g.src += bufLen; while (g.src >= bufLen) g.src -= bufLen;
                if (++g.age >= g.len) g.on = false;
            }
            outL = std::isfinite (sl) ? sl : 0.0; outR = std::isfinite (sr2) ? sr2 : 0.0;
        }

        //==========================================================================
        // ---- Spectral: a phase vocoder per channel
        struct Fft
        {
            int n = kFftN; std::vector<double> c, s; std::vector<int> rev;
            void init() { c.resize ((size_t) n / 2); s.resize ((size_t) n / 2); rev.resize ((size_t) n); for (int i = 0; i < n / 2; ++i) { c[(size_t) i] = std::cos (6.283185307179586 * i / n); s[(size_t) i] = std::sin (6.283185307179586 * i / n); }
                int bits = 0; while ((1 << bits) < n) ++bits; for (int i = 0; i < n; ++i) { int r = 0; for (int b = 0; b < bits; ++b) if (i & (1 << b)) r |= 1 << (bits - 1 - b); rev[(size_t) i] = r; } }
            void run (double* re, double* im, bool inverse) const
            {
                for (int i = 0; i < n; ++i) { const int j = rev[(size_t) i]; if (j > i) { std::swap (re[i], re[j]); std::swap (im[i], im[j]); } }
                for (int len = 2; len <= n; len <<= 1)
                {
                    const int half = len / 2, step = n / len;
                    for (int i = 0; i < n; i += len)
                        for (int k = 0; k < half; ++k)
                        {
                            const double wr = c[(size_t) (k * step)], wi = inverse ? s[(size_t) (k * step)] : -s[(size_t) (k * step)];
                            const double xr = re[i + k + half] * wr - im[i + k + half] * wi, xi = re[i + k + half] * wi + im[i + k + half] * wr;
                            re[i + k + half] = re[i + k] - xr; im[i + k + half] = im[i + k] - xi; re[i + k] += xr; im[i + k] += xi;
                        }
                }
            }
        };
        struct SpChan
        {
            std::vector<double> ola, synPh, magS, outMag, outW;
            int opos = 0;
            void reset() { ola.assign ((size_t) kFftN, 0.0); synPh.assign ((size_t) kBins, 0.0); magS.assign ((size_t) kBins, 0.0); outMag.assign ((size_t) kBins, 0.0); outW.assign ((size_t) kBins, 0.0); opos = 0; }
        };
        void initFft()
        {
            fft.init(); win.resize ((size_t) kFftN);
            for (int i = 0; i < kFftN; ++i) win[(size_t) i] = 0.5 - 0.5 * std::cos (6.283185307179586 * i / kFftN);
            for (auto& s : sp) s.reset();
            fre.assign ((size_t) kFftN, 0.0); fim.assign ((size_t) kFftN, 0.0); are.assign ((size_t) kFftN, 0.0); aim.assign ((size_t) kFftN, 0.0);
            phA.assign ((size_t) kBins, 0.0); magB.assign ((size_t) kBins, 0.0); phB.assign ((size_t) kBins, 0.0); trueW.assign ((size_t) kBins, 0.0);
            spCount = 0;
        }
        // a Hann-windowed frame of the buffer ending at `endIdx` (an absolute index), transformed
        void analyse (const std::vector<float>& b, int endIdx, std::vector<double>& re, std::vector<double>& im) const
        {
            for (int i = 0; i < kFftN; ++i) { re[(size_t) i] = b[(size_t) wrapI (endIdx - kFftN + i)] * win[(size_t) i]; im[(size_t) i] = 0.0; }
            fft.run (re.data(), im.data(), false);
        }
        void spectral (double& outL, double& outR)
        {
            const double av = (double) avail();
            if (--spCount <= 0)
            {
                spCount = kHop;
                const double minLag = (double) (kFftN + kHop) + 16.0;
                const double lag = av > minLag + 8.0 ? minLag + position * (av - minLag - 4.0) : minLag;
                headLagNow = std::min (av, lag);
                overlapNow = 1.0;
                if (av > minLag + 8.0)
                {
                    const int endB = wrapI (wr - (int) lag), endA = wrapI (endB - kHop);
                    double ratio = 1.0;
                    { double semis = pitch + (jitter > 0.0 ? rng.bip() * jitter * 12.0 : 0.0); ratio = std::pow (2.0, quantise (semis, quant) / 12.0); }
                    for (int c = 0; c < 2; ++c)
                        spectralFrame (c, stereoBuf || c == 0 ? (c == 0 ? bufL : bufR) : bufL, endA, endB, ratio);
                }
                else for (int c = 0; c < 2; ++c) { /* nothing recorded yet: silence */ }
            }
            double o[2];
            for (int c = 0; c < 2; ++c) { auto& s = sp[(size_t) c]; o[c] = s.ola[(size_t) s.opos]; s.ola[(size_t) s.opos] = 0.0; s.opos = (s.opos + 1) % kFftN; }
            outL = o[0]; outR = o[1];
            if (grains[0].on) for (auto& g : grains) g.on = false;
        }
        void spectralFrame (int c, const std::vector<float>& b, int endA, int endB, double ratio)
        {
            auto& s = sp[(size_t) c];
            analyse (b, endA, are, aim);
            for (int k = 0; k < kBins; ++k) phA[(size_t) k] = std::atan2 (aim[(size_t) k], are[(size_t) k]);
            analyse (b, endB, fre, fim);
            double maxMag = 1.0e-9;
            const double wk0 = 6.283185307179586 / kFftN;
            for (int k = 0; k < kBins; ++k)
            {
                const double m = std::hypot (fre[(size_t) k], fim[(size_t) k]), ph = std::atan2 (fim[(size_t) k], fre[(size_t) k]);
                double d = ph - phA[(size_t) k] - wk0 * k * kHop;
                d -= 6.283185307179586 * std::round (d / 6.283185307179586);
                trueW[(size_t) k] = wk0 * k + d / kHop;
                magB[(size_t) k] = m; maxMag = std::max (maxMag, m);
            }
            // Size: the spectrum smears in time (and a little across the bins)
            const double a = std::clamp (size, 0.0, 1.0) * 0.96;
            for (int k = 0; k < kBins; ++k) s.magS[(size_t) k] = a * s.magS[(size_t) k] + (1.0 - a) * magB[(size_t) k];
            // Density: a low setting keeps only the strongest partials
            const double thr = std::pow (1.0 - std::clamp (density, 0.0, 1.0), 1.5) * 0.6 * maxMag;
            std::fill (s.outMag.begin(), s.outMag.end(), 0.0);
            for (int k = 0; k < kBins; ++k) s.outW[(size_t) k] = wk0 * k;
            for (int k = 0; k < kBins; ++k)
            {
                double m = s.magS[(size_t) k];
                if (m < thr) continue;
                int k2 = (int) std::lround (k * ratio);
                if (k2 < 0 || k2 >= kBins) continue;
                if (m > s.outMag[(size_t) k2]) { s.outMag[(size_t) k2] = m; s.outW[(size_t) k2] = trueW[(size_t) k] * ratio; }
            }
            // Texture: phases scramble (a whisper), then holes appear
            const double scr = std::clamp (texture * 2.0, 0.0, 1.0), holes = std::clamp ((texture - 0.5) * 1.6, 0.0, 0.8);
            for (int k = 0; k < kBins; ++k)
            {
                s.synPh[(size_t) k] += s.outW[(size_t) k] * kHop;
                s.synPh[(size_t) k] -= 6.283185307179586 * std::floor (s.synPh[(size_t) k] / 6.283185307179586);
                double ph = s.synPh[(size_t) k], m = s.outMag[(size_t) k];
                if (scr > 0.0) ph += rng.bip() * 3.141592653589793 * scr;
                if (holes > 0.0 && rng.uni() < holes) m = 0.0;
                if (c == 1 && spread > 0.0) ph += spreadPh (k) * spread;
                fre[(size_t) k] = m * std::cos (ph); fim[(size_t) k] = m * std::sin (ph);
            }
            fim[0] = 0.0; fim[(size_t) kBins - 1] = 0.0;
            for (int k = 1; k < kBins - 1; ++k) { fre[(size_t) (kFftN - k)] = fre[(size_t) k]; fim[(size_t) (kFftN - k)] = -fim[(size_t) k]; }
            fft.run (fre.data(), fim.data(), true);
            const double sc = 1.0 / kFftN / 1.5;
            for (int i = 0; i < kFftN; ++i) s.ola[(size_t) ((s.opos + i) % kFftN)] += fre[(size_t) i] * win[(size_t) i] * sc;
        }
        static double spreadPh (int k) { unsigned h = (unsigned) k * 2654435761u; h ^= h >> 15; return ((h & 0xffff) / 65535.0 * 2.0 - 1.0) * 3.141592653589793; }

        //==========================================================================
        double sr = 48000.0;
        int cap = 0, bufLen = 48000, wr = 0, filled = 0, qualityNow = -1, slotsUsed = 2, tick = 0, holdN = 0, spCount = 0;
        std::vector<float> bufL, bufR;
        bool stereoBuf = true, lofi = false, frozenReq = false, frozen = false, cached = false, revCached = false, fireNow = false;
        std::array<Grain, kMaxGrains> grains;
        double countdown = 1.0, drift = 0.0, xfadeFrac = 0.1, overlapNow = 1.0, headLagNow = 0.0;
        double fbPrev[2] = { 0.0, 0.0 }, holdL = 0.0, holdR = 0.0;
        std::array<sk::Biquad, 2> fbHp;
        std::array<sk::Fdn8, 2> fdn;
        std::array<sk::Ring, 2> pre;
        sk::Limiter lim;
        sk::SpecAnalyser wetSpec;
        sk::Rng rng;
        Fft fft; std::vector<double> win, fre, fim, are, aim, phA, magB, phB, trueW;
        std::array<SpChan, 2> sp;
        float last[kNumParams] = {}; std::array<float, kNumParams> pv {};
        int mode = 0, quant = 0;
        double position = 0.4, size = 0.45, pitch = 0.0, density = 0.55, texture = 0.3, scatter = 0.15, jitter = 0.0, reverseP = 0.0, spread = 0.5, inG = 1.0,
               feedback = 0.0, mix = 0.5, rev = 0.25, preSamples = 0.0, outG = 1.0;
        double inPk = 0.0, outPk = 0.0; float fireView = 0.0f;
    };
}
