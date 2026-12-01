#pragma once

// Temper 2.0 DSP (plain C++, no JUCE): a spectral splitter, after Bitwig's Spectral Suite.
//
//   One STFT (Hann, 87.5 % overlap, 1024 / 2048 / 4096 points) of both channels with a single complex FFT. Every frame a mode gives every bin a share in each of
//   2 to 4 streams; the shares always add to 1, so the streams add back to the input exactly (the plugin with every stream at 0 dB is the input, delayed).
//     Transient (2: Transients, Tones): a bin whose magnitude jumps over a slow reference (the reference rises over Decay) is a hit; Tilt moves the
//                 threshold, Smoothing smooths the share over frequency and time.
//     Freq (4): the bins are dealt round-robin to four streams by position along the log spectrum: Splits cycles of four, Nudge slides the pattern, Spin turns it.
//     Loud (3: Loud, Mid, Quiet): each bin's level (smoothed with Rise and Fall, tilted by dB per octave, optionally against the loudest bin) against two levels.
//     Harmonic (3: Odds, Evens, Nons): the fundamental in Low..High from a harmonic product spectrum, each bin's harmonic number, a bin within Sensitivity
//                 of a harmonic and over the Threshold belongs to it; the first two streams are the groups (every 2nd, every 3rd, the fundamental), the third the rest.
//   Each stream has a Gain, a Pan, Mute and Solo, applied in the spectrum (one inverse FFT per frame). Mix blends with the input (the same delay).
//   Latency = N - 1 samples (21 / 43 / 85 ms at 48 kHz).
//   Stems: run a private Dsp with one stream soloed at 0 dB, Mix 100: its output is that stream.

#include "SkDsp.h"
#include "SkCapture.h"
#include "SkSpatial.h"
#include "TemperParams.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace tpr
{
    class Dsp
    {
    public:
        static constexpr int SLOTS = 1;
        static constexpr double kMaxSeconds = 10.0;
        static constexpr int kDisp = 48;

        struct View
        {
            std::array<float, kDisp> level {};                          // 0..1 per display band (40 Hz .. 16 kHz, log)
            std::array<std::array<float, kDisp>, kStreams> share {};    // how much of each band is in each stream
            std::array<float, kStreams> stream {};                      // 0..1: how loud each stream is now
            float f0 = 0.0f;                                            // the fundamental found (Harmonic), 0 when none
            int mode = 0, frames = 0;
            bool armed = false, recording = false;
            int captures = 0, memVersion = 0;
            float inLevel = 0, outLevel = 0;
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            cap = (int) (kMaxSeconds * sr);
            mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
            mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            capture.prepare (sr, 6.0);
            cOut = sk::timeCoef (0.010, sr);
            last.fill (-1.0e9f);
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = kParams[i].def;
            configure (1);
            derive();
            reset();
        }

        void reset()
        {
            std::fill (inL.begin(), inL.end(), 0.0); std::fill (inR.begin(), inR.end(), 0.0);
            std::fill (olaL.begin(), olaL.end(), 0.0); std::fill (olaR.begin(), olaR.end(), 0.0);
            std::fill (refMag.begin(), refMag.end(), 0.0); std::fill (tSm.begin(), tSm.end(), 0.0); std::fill (lv.begin(), lv.end(), -200.0);
            first = true; tIdx = 0; spinPh = 0.0; f0s = 0.0; f0Hold = 0; peakLv = -100.0;
            capture.reset(); outG = tOut;
            viewIn = viewOut = 0.0; viewStream.fill (0.0); view = {};
        }

        int getLatencySamples() const { return N - 1; }
        int maxLatencySamples() const { return 4095; }
        void setOutput (sk::OutMode, double) {}
        void regenerate (unsigned int) {}
        void setTransport (double, double, bool) {}
        void command (int c) { if (c == 0) capture.toggle(); }

        // ---- the sound the stems are rendered from (saved with the session) ----
        int memSlots() const { return SLOTS; }
        int memSlotCap() const { return cap; }
        std::vector<float>& memAudio() { return mAudio; }
        std::vector<float>& memMeta() { return mMeta; }
        void setCaptureAllowed (bool b) { captureAllowed = b; }
        void memorySwapped()
        {
            if ((int) mAudio.size() < SLOTS * cap || (int) mMeta.size() < SLOTS * 3)
            {
                mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
                mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            }
            ++memVersion;
        }

        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed) return;
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = v[i];
            const int q = std::clamp ((int) std::lround (prm[pQuality]), 0, 2);
            if (q != quality) configure (q);
            derive();
        }

        //======================================================================
        inline void process (double l, double r, double* out)
        {
            if (! std::isfinite (l)) l = 0.0;
            if (! std::isfinite (r)) r = 0.0;
            if ((capture.armed || capture.recording) && capture.process (0.5 * (l + r), captureAllowed, mAudio.data(), mMeta.data(), cap)) ++memVersion;

            const int64_t t = tIdx++;
            inL[(size_t) (t % N)] = l; inR[(size_t) (t % N)] = r;
            if ((t + 1) % hop == 0) frame (t);

            double wl = 0.0, wr = 0.0, dl = 0.0, dr = 0.0;
            const int64_t o = t - (N - 1);
            if (o >= 0)
            {
                const size_t idx = (size_t) (o % N);
                wl = olaL[idx]; wr = olaR[idx]; olaL[idx] = 0.0; olaR[idx] = 0.0;
                dl = inL[idx]; dr = inR[idx];
            }
            outG += (tOut - outG) * (1.0 - cOut);
            double yl = ((1.0 - mix) * dl + mix * wl) * outG, yr = ((1.0 - mix) * dr + mix * wr) * outG;
            if (! std::isfinite (yl)) yl = 0.0;
            if (! std::isfinite (yr)) yr = 0.0;
            out[0] = yl; out[1] = yr;
            for (int i = 2; i < sk::MaxOut; ++i) out[i] = 0.0;
            viewIn = std::max (viewIn * 0.9997, std::abs (l) + std::abs (r));
            viewOut = std::max (viewOut * 0.9997, std::abs (yl) + std::abs (yr));
        }

        void fillView (View& vw) const
        {
            vw = view;
            vw.mode = mode; vw.armed = capture.armed; vw.recording = capture.recording;
            vw.captures = capture.captures; vw.memVersion = memVersion;
            vw.inLevel = (float) std::min (1.0, viewIn * 1.5); vw.outLevel = (float) std::min (1.0, viewOut * 1.5);
        }

    private:
        //---- FFT (radix 2) ---------------------------------------------------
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
            void run (double* re, double* im, bool inverse)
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

        static double ss (double x) { x = std::clamp (x, 0.0, 1.0); return x * x * (3.0 - 2.0 * x); }

        void configure (int q)
        {
            quality = q;
            N = q == 0 ? 1024 : (q == 1 ? 2048 : 4096); hop = N / 8; K = N / 2;                  // 87.5 % overlap: each bin's share changes in smaller steps, so muting or soloing does not warble
            fft.init (N);
            win.assign ((size_t) N, 0.0);
            for (int i = 0; i < N; ++i) win[(size_t) i] = 0.5 - 0.5 * std::cos (6.283185307179586 * i / N);
            inL.assign ((size_t) N, 0.0); inR.assign ((size_t) N, 0.0); olaL.assign ((size_t) N, 0.0); olaR.assign ((size_t) N, 0.0);
            re.assign ((size_t) N, 0.0); im.assign ((size_t) N, 0.0);
            xlr.assign ((size_t) K + 1, 0.0); xli.assign ((size_t) K + 1, 0.0); xrr.assign ((size_t) K + 1, 0.0); xri.assign ((size_t) K + 1, 0.0);
            mag.assign ((size_t) K + 1, 0.0); gl.assign ((size_t) K + 1, 0.0); gr.assign ((size_t) K + 1, 0.0); tmp.assign ((size_t) K + 1, 0.0); lm.assign ((size_t) K + 1, 0.0);
            for (auto& w : wts) w.assign ((size_t) K + 1, 0.0);
            for (auto& w : prevW) w.assign ((size_t) K + 1, 0.0);
            snapShares = true;
            refMag.assign ((size_t) K + 1, 0.0); tSm.assign ((size_t) K + 1, 0.0); lv.assign ((size_t) K + 1, -200.0);
            pos.assign ((size_t) K + 1, 0.0);
            const double binHz = sr / N;
            for (int k = 1; k <= K; ++k) pos[(size_t) k] = std::clamp (std::log2 (std::max (k * binHz, 20.0) / 20.0) / std::log2 (20000.0 / 20.0), 0.0, 1.0);
            for (int b = 0; b < kDisp; ++b) { dispLo[(size_t) b] = 40.0 * std::pow (16000.0 / 40.0, (double) b / kDisp); dispHi[(size_t) b] = 40.0 * std::pow (16000.0 / 40.0, (double) (b + 1) / kDisp); }
            first = true; tIdx = 0;
        }

        void derive()
        {
            mode = std::clamp ((int) std::lround (prm[pMode]), 0, kNumModes - 1);
            mix = prm[pMix] * 0.01;
            tOut = sk::dbToLin (prm[pOutput]);
            bool anySolo = false;
            const int nS = kStreamCount[mode];
            for (int s = 0; s < nS; ++s) if (prm[streamParam (s, fSolo)] > 0.5f) anySolo = true;
            for (int s = 0; s < kStreams; ++s)
            {
                const double gdb = prm[streamParam (s, fGain)];
                double g = gdb <= -59.9 ? 0.0 : sk::dbToLin (gdb);
                if (prm[streamParam (s, fMute)] > 0.5f || s >= nS) g = 0.0;
                if (anySolo && prm[streamParam (s, fSolo)] < 0.5f) g = 0.0;
                const double pan = prm[streamParam (s, fPan)] * 0.01;
                sl[(size_t) s] = g * (pan > 0.0 ? 1.0 - pan : 1.0);
                sr2[(size_t) s] = g * (pan < 0.0 ? 1.0 + pan : 1.0);
            }
        }

        //---- one frame ---------------------------------------------------------
        void frame (int64_t t)
        {
            const double dt = (double) hop / sr, binHz = sr / N;
            const int64_t base = t + 1 - N;
            for (int i = 0; i < N; ++i)
            {
                const size_t idx = (size_t) (((base + i) % N + N) % N);
                re[(size_t) i] = inL[idx] * win[(size_t) i]; im[(size_t) i] = inR[idx] * win[(size_t) i];
            }
            fft.run (re.data(), im.data(), false);
            for (int k = 0; k <= K; ++k)
            {
                const int kk = (N - k) % N;
                const double zr = re[(size_t) k], zi = im[(size_t) k], cr = re[(size_t) kk], ci = -im[(size_t) kk];
                xlr[(size_t) k] = 0.5 * (zr + cr); xli[(size_t) k] = 0.5 * (zi + ci);
                xrr[(size_t) k] = 0.5 * (zi - ci); xri[(size_t) k] = -0.5 * (zr - cr);
                mag[(size_t) k] = std::hypot (0.5 * (xlr[(size_t) k] + xrr[(size_t) k]), 0.5 * (xli[(size_t) k] + xri[(size_t) k]));
            }
            // a sound level per bin in dB (a full-scale sine is N / 4 in this window)
            for (int k = 0; k <= K; ++k) lm[(size_t) k] = 20.0 * std::log10 (mag[(size_t) k] / (0.25 * N) + 1.0e-9);

            const int nS = kStreamCount[mode];
            for (int s = 0; s < kStreams; ++s) std::fill (wts[(size_t) s].begin(), wts[(size_t) s].end(), 0.0);
            switch (mode)
            {
                case mTransient: weightsTransient (dt); break;
                case mFreq:      weightsFreq (dt); break;
                case mLoud:      weightsLoud (dt); break;
                default:         weightsHarmonic (binHz); break;
            }
            if (mode != smMode) { smMode = mode; snapShares = true; }
            shareA = 1.0 - std::exp (-dt / 0.010);
            // the shares add to 1 (a safeguard: they do by construction)
            for (int k = 0; k <= K; ++k)
            {
                double tot = 0.0; for (int s = 0; s < nS; ++s) tot += wts[(size_t) s][(size_t) k];
                if (tot < 1.0e-9) { wts[0][(size_t) k] = 1.0; tot = 1.0; }
                const double inv = 1.0 / tot;
                double a = 0.0, b = 0.0;
                for (int s = 0; s < nS; ++s) { double w = wts[(size_t) s][(size_t) k] * inv;
                    if (snapShares) prevW[(size_t) s][(size_t) k] = w; else { w = prevW[(size_t) s][(size_t) k] + (w - prevW[(size_t) s][(size_t) k]) * shareA; prevW[(size_t) s][(size_t) k] = w; }   // a little smoothing over time (the shares still add to 1)
                    wts[(size_t) s][(size_t) k] = w; a += w * sl[(size_t) s]; b += w * sr2[(size_t) s]; }
                gl[(size_t) k] = a; gr[(size_t) k] = b;
            }
            // apply, one inverse FFT for both channels
            for (int k = 0; k < N; ++k)
            {
                const int kk = k <= K ? k : N - k;
                const double sgn = k <= K ? 1.0 : -1.0;
                const double lr = xlr[(size_t) kk], li = sgn * xli[(size_t) kk], rr = xrr[(size_t) kk], ri = sgn * xri[(size_t) kk];
                const double g1 = gl[(size_t) kk], g2 = gr[(size_t) kk];
                re[(size_t) k] = g1 * lr - g2 * ri;
                im[(size_t) k] = g1 * li + g2 * rr;
            }
            fft.run (re.data(), im.data(), true);
            const double scale = 1.0 / (0.375 * N * ((double) N / hop));      // the Hann squared adds up to 3/8 x (N / hop) over the overlapping frames
            for (int i = 0; i < N; ++i)
            {
                const size_t idx = (size_t) (((base + i) % N + N) % N);
                olaL[idx] += re[(size_t) i] * win[(size_t) i] * scale;
                olaR[idx] += im[(size_t) i] * win[(size_t) i] * scale;
            }
            first = false; snapShares = false;
            updateView (nS, binHz);
        }

        //---- the four splitters ------------------------------------------------
        void smoothAcross (std::vector<double>& x, int w)
        {
            if (w <= 0) return;
            for (int k = 0; k <= K; ++k)
            {
                double s = 0.0; int c = 0;
                for (int j = std::max (0, k - w); j <= std::min (K, k + w); ++j) { s += x[(size_t) j]; ++c; }
                tmp[(size_t) k] = s / c;
            }
            x.swap (tmp);
        }

        void weightsTransient (double dt)
        {
            const double decay = std::max (0.005, (double) prm[pTrDecay] * 0.001), tilt = prm[pTrTilt] * 0.01, sm = prm[pTrSmooth] * 0.01;
            const double aUp = 1.0 - std::exp (-dt / decay);
            const double thrLo = 0.25 - 0.2 * tilt, thrHi = thrLo + 0.3;
            for (int k = 0; k <= K; ++k)
            {
                const double m = mag[(size_t) k];
                double& ref = refMag[(size_t) k];
                if (first) ref = m;
                const double mt = ref > 1.0e-12 ? std::max (0.0, m - ref) / (m + 1.0e-12) : (m > 1.0e-9 ? 1.0 : 0.0);
                ref += (m - ref) * (m > ref ? aUp : 0.5);
                const double T = ss ((mt - thrLo) / (thrHi - thrLo));
                double& s = tSm[(size_t) k];
                s = T > s ? T : s + (T - s) * (1.0 - 0.7 * sm);
            }
            std::vector<double>& w0 = wts[0];
            for (int k = 0; k <= K; ++k) w0[(size_t) k] = tSm[(size_t) k];
            smoothAcross (w0, (int) std::lround (sm * 6.0));
            for (int k = 0; k <= K; ++k) { const double t = std::clamp (w0[(size_t) k], 0.0, 1.0); w0[(size_t) k] = t; wts[1][(size_t) k] = 1.0 - t; }
        }

        void weightsFreq (double dt)
        {
            const double splits = prm[pFqSplits], nudge = prm[pFqNudge] * 0.005, spin = prm[pFqSpin] * 0.01;
            spinPh += spin * 0.5 * dt; spinPh -= std::floor (spinPh);
            for (int k = 0; k <= K; ++k)
            {
                const double ph = splits * pos[(size_t) k] + nudge + spinPh;
                const double p = (ph - std::floor (ph)) * 4.0;
                const int c0 = (int) std::floor (p) & 3, c1 = (c0 + 1) & 3;
                const double f = p - std::floor (p), s = ss ((f - 0.35) / 0.3);
                wts[(size_t) c0][(size_t) k] += 1.0 - s; wts[(size_t) c1][(size_t) k] += s;
            }
        }

        void weightsLoud (double dt)
        {
            const double binHz = sr / N, tilt = prm[pLdTilt];
            const double loudDb = prm[pLdLoud], quietDb = std::min ((double) prm[pLdQuiet], loudDb - 3.0);
            const double aR = 1.0 - std::exp (-dt / std::max (0.001, prm[pLdRise] * 0.001)), aF = 1.0 - std::exp (-dt / std::max (0.001, prm[pLdFall] * 0.001));
            double pk = -200.0;
            for (int k = 0; k <= K; ++k)
            {
                double L = lm[(size_t) k];
                if (k > 0) L += tilt * std::log2 (std::max (k * binHz, 20.0) / 1000.0);
                double& l = lv[(size_t) k];
                if (first || l < -150.0) l = L; else l += (L - l) * (L > l ? aR : aF);
                pk = std::max (pk, l);
            }
            peakLv += (pk - peakLv) * (pk > peakLv ? 0.5 : 0.1);
            const double rel = prm[pLdRel] > 0.5f ? peakLv : 0.0;
            for (int k = 0; k <= K; ++k)
            {
                const double l = lv[(size_t) k] - rel;
                const double a = ss ((l - loudDb) / 6.0 + 0.5), b = ss ((l - quietDb) / 6.0 + 0.5);
                wts[0][(size_t) k] = a; wts[1][(size_t) k] = std::max (0.0, b - a); wts[2][(size_t) k] = 1.0 - b;
            }
        }

        void weightsHarmonic (double binHz)
        {
            const double thr = prm[pHaThresh], tilt = prm[pHaTilt], sens = prm[pHaSens] * 0.01;
            const int kLo = std::max (2, (int) std::ceil (prm[pHaLow] / binHz)), kHi = std::min (K / 2, std::max (kLo + 1, (int) std::floor (prm[pHaHigh] / binHz)));
            // the fundamental: a harmonic product spectrum over Low..High
            int bestK = 0; double best = -1.0e30;
            for (int k = kLo; k <= kHi; ++k)
            {
                if (lm[(size_t) k] < thr) continue;
                double sc = 0.0; int h = 1;
                for (; h <= 5 && h * k <= K; ++h)
                {   // (the bin of the harmonic can be off by a little for every step of k: take the strongest nearby)
                    const int w = h / 2 + 1; double mx = 0.0;
                    for (int j = std::max (1, h * k - w); j <= std::min (K, h * k + w); ++j) mx = std::max (mx, mag[(size_t) j]);
                    sc += std::log (mx + 1.0e-9);
                }
                sc /= h - 1;
                // a peak of its own (not a slope of a bigger one)
                if (mag[(size_t) k] < mag[(size_t) (k - 1)] || mag[(size_t) k] < mag[(size_t) (k + 1)]) continue;
                if (sc > best) { best = sc; bestK = k; }
            }
            double f0 = 0.0;
            if (bestK > 0)
            {
                const double a = std::log (mag[(size_t) (bestK - 1)] + 1.0e-9), b = std::log (mag[(size_t) bestK] + 1.0e-9), c = std::log (mag[(size_t) (bestK + 1)] + 1.0e-9);
                const double den = a - 2.0 * b + c, d = std::abs (den) > 1.0e-9 ? 0.5 * (a - c) / den : 0.0;
                f0 = ((double) bestK + std::clamp (d, -0.5, 0.5)) * binHz;
            }
            if (f0 > 0.0) { f0s = (f0s > 0.0 && std::abs (std::log (f0 / f0s)) < 0.06) ? 0.5 * (f0s + f0) : f0; f0Hold = 6; }
            else if (f0Hold > 0) --f0Hold;
            else f0s = 0.0;
            const int groups = std::clamp ((int) std::lround (prm[pHaGroups]), 0, 2);
            const double tol = 0.9 + 3.2 * sens;
            for (int k = 0; k <= K; ++k)
            {
                double harm = 0.0, grp1 = 0.0;
                if (f0s > 0.0 && k > 0)
                {
                    const double f = k * binHz, x = f / f0s;
                    const int h = (int) std::lround (x);
                    if (h >= 1 && h <= 60)
                    {
                        const double dist = std::abs (f - h * f0s) / binHz;
                        const double m = dist < tol ? 1.0 - (dist / tol) * (dist / tol) : 0.0;
                        const double L = lm[(size_t) k] + tilt * std::log2 (std::max (f, 20.0) / 1000.0);
                        harm = m * ss ((L - thr) / 6.0 + 0.5);
                        grp1 = groups == gEvery2 ? (h % 2 == 1 ? 1.0 : 0.0) : (groups == gEvery3 ? (h % 3 == 1 ? 1.0 : 0.0) : (h == 1 ? 1.0 : 0.0));
                    }
                }
                wts[0][(size_t) k] = harm * grp1; wts[1][(size_t) k] = harm * (1.0 - grp1); wts[2][(size_t) k] = 1.0 - harm;
            }
            viewF0 = (float) f0s;
        }

        //---- what the plate shows ---------------------------------------------
        void updateView (int nS, double binHz)
        {
            std::array<double, kStreams> es {};
            for (int b = 0; b < kDisp; ++b)
            {
                const int k0 = std::max (1, (int) std::floor (dispLo[(size_t) b] / binHz)), k1 = std::min (K, std::max (k0, (int) std::ceil (dispHi[(size_t) b] / binHz)));
                double mx = -200.0, tot = 0.0; std::array<double, kStreams> sh {};
                for (int k = k0; k <= k1; ++k)
                {
                    mx = std::max (mx, lm[(size_t) k]);
                    const double e = mag[(size_t) k] * mag[(size_t) k];
                    tot += e;
                    for (int s = 0; s < nS; ++s) sh[(size_t) s] += wts[(size_t) s][(size_t) k] * e;
                }
                const float lvl = (float) std::clamp ((mx + 90.0) / 80.0, 0.0, 1.0);
                float& cur = view.level[(size_t) b];
                cur = lvl > cur ? lvl : cur + (lvl - cur) * 0.25f;
                for (int s = 0; s < kStreams; ++s)
                {
                    const float v = tot > 1.0e-18 && s < nS ? (float) (sh[(size_t) s] / tot) : 0.0f;
                    view.share[(size_t) s][(size_t) b] += (v - view.share[(size_t) s][(size_t) b]) * 0.5f;
                    es[(size_t) s] += sh[(size_t) s];
                }
            }
            double all = 0.0; for (int s = 0; s < nS; ++s) all += es[(size_t) s];
            for (int s = 0; s < kStreams; ++s)
            {
                const double db = s < nS ? 10.0 * std::log10 (es[(size_t) s] / ((0.25 * N) * (0.25 * N)) + 1.0e-12) : -120.0;
                const float v = (float) std::clamp ((db + 90.0) / 80.0, 0.0, 1.0);
                float& cur = view.stream[(size_t) s]; cur = v > cur ? v : cur + (v - cur) * 0.15f;
            }
            view.f0 = mode == mHarmonic ? viewF0 : 0.0f;
            ++view.frames;
        }

        //---- state -------------------------------------------------------------
        double sr = 48000.0;
        std::array<std::vector<double>, kStreams> prevW;
        double shareA = 0.4; bool snapShares = true; int smMode = -1;
        int quality = 1, N = 2048, hop = 512, K = 1024, mode = 0, cap = 480000;
        Fft fft;
        std::vector<double> win, inL, inR, olaL, olaR, re, im, xlr, xli, xrr, xri, mag, gl, gr, tmp, lm, refMag, tSm, lv, pos;
        std::array<std::vector<double>, kStreams> wts;
        std::array<double, kStreams> sl {}, sr2 {};
        std::array<double, kDisp> dispLo {}, dispHi {};
        double mix = 1.0, tOut = 1.0, outG = 1.0, cOut = 0.99, spinPh = 0.0, f0s = 0.0, peakLv = -100.0, viewIn = 0.0, viewOut = 0.0;
        float viewF0 = 0.0f;
        std::array<double, kStreams> viewStream {};
        int f0Hold = 0;
        int64_t tIdx = 0;
        bool first = true;
        View view {};
        std::array<float, kNumParams> prm {}, last {};
        sk::Capture capture;
        bool captureAllowed = true;
        std::vector<float> mAudio, mMeta;
        int memVersion = 0;
    };
}
