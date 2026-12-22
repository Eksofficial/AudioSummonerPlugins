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
//   Latency = N - 1 samples (21 / 43 / 85 ms at 48 kHz). At 88.2 / 96 kHz N is doubled and at 176.4 / 192 kHz it is four times as long, so the bins and the
//   frames cover the same hertz and milliseconds (the split is the same) at every rate.
//   Stems: run a private Dsp with one stream soloed at 0 dB, Mix 100: its output is that stream.

#include "SkDsp.h"
#include "SkCapture.h"
#include "SkSpatial.h"
#include "SkPlace.h"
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
            std::array<std::array<float, kDisp>, kStreams> matDb {};     // the material's shaping of each stream across the display bands (dB)
            std::array<float, kStreams> layer {};                         // how far each stream is in at the Intensity now (0..1)
            float intens = 1.0f;
            int mode = 0, frames = 0;
            bool armed = false, recording = false;
            int captures = 0, memVersion = 0;
            float inLevel = 0, outLevel = 0;
            int slots = 2; float motionAngle = 0.0f;
            std::array<float, kStreams> audible {};                       // 2.17: the stream's gain now (0 when muted or not soloed), capped at 1
            std::array<float, kStreams> maskAct {};                       // 2.17: how much the stream's mask is moving (0..1)
            std::array<float, kStreams> pan {};                           // 2.17: the stream's stereo pan now, with the Orbit (-1..1)
            float loudRef = 0.0f, intensEff = 1.0f, distGainDb = 0.0f, follow = 0.0f, envLevel = 0.0f;
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            cap = (int) (kMaxSeconds * sr);
            mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
            mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            capture.prepare (sr, 6.0);
            cOut = sk::timeCoef (0.010, sr); fCa = sk::timeCoef (0.004, sr); fCr = sk::timeCoef (0.150, sr); followEnv = 0.0;
            last.fill (-1.0e9f);
            rateShift = sr >= 150000.0 ? 2 : (sr >= 75000.0 ? 1 : 0); overlapOpt = 1; pending = false; curveKey.fill (-1.0);
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = kParams[i].def;
            configure (2);          // the longest first: a change of Quality on the audio thread then never allocates
            configure (1);
            derive();
            reset();
        }

        void reset()
        {
            std::fill (inL.begin(), inL.end(), 0.0); std::fill (inR.begin(), inR.end(), 0.0);
            std::fill (olaL.begin(), olaL.end(), 0.0); std::fill (olaR.begin(), olaR.end(), 0.0);
            std::fill (refMag.begin(), refMag.end(), 0.0); std::fill (tSm.begin(), tSm.end(), 0.0); std::fill (lv.begin(), lv.end(), -200.0);
            for (auto& v : inX) std::fill (v.begin(), v.end(), 0.0);
            for (auto& v : olaX) std::fill (v.begin(), v.end(), 0.0);
            first = true; tIdx = 0; spinPh = 0.0; f0s = 0.0; f0Hold = 0; peakLv = -100.0;
            followEnv = 0.0; motionPh = 0.0; snapShares = true; smMode = -1; drain = 0; fade = 1.0; fadeFrom = 0;
            if (motionAng != 0.0) { motionAng = 0.0; placeStreams(); }
            if (follow > 0.0) { intensEff = 1.0; gainsDirty = true; }
            capture.reset(); outG = tOut; mixG = mix;
            viewIn = viewOut = 0.0; viewStream.fill (0.0); view = {};
        }

        int getLatencySamples() const { return N - 1; }
        int maxLatencySamples() const { return (4096 << rateShift) - 1; }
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
            const int q = std::clamp ((int) std::lround (prm[pQuality]), 0, 2), ov = std::clamp ((int) std::lround (prm[pOverlap]), 0, 1);
            wantQ = q; wantOv = ov;
            pending = q != quality;                                              // (processMulti fades out, changes the frame length and fades in; an Overlap waits for its frame)
            if (tIdx == 0) applyPending();                                       // nothing has played yet: at once
            follow = prm[pIntensFollow] * 0.01; if (follow <= 0.0) intensEff = prm[pIntens] * 0.01;
            shareMs = prm[pShareMs]; binSm = prm[pBinSmooth] * 0.01; bleed = prm[pBleed] * 0.01; { const int e = std::clamp ((int) std::lround (prm[pEdge]), 0, 2); edgeP = e == 0 ? 3.0 : (e == 2 ? 0.5 : 1.0); }
            motion = std::clamp ((int) std::lround (prm[pMotion]), 0, 1); motionRate = 0.02 + 0.5 * prm[pMotionRate] * 0.01; distance = prm[pDistance] * 0.01; distGain = 1.0 / std::max (distance, kDistFloor); rearLin = sk::dbToLin (prm[pRearLvl]);
            derive();
            gainsDirty = true;                                                    // the next frame builds them (the kit may call this every 32 samples)
            if (tIdx == 0) { outG = tOut; mixG = mix; buildGains(); }
        }

        //======================================================================
        inline void process (double l, double r, double* out) { const double i2[2] = { l, r }; processMulti (i2, 2, out); }

        inline void processMulti (const double* in, int numIn, double* out)
        {
            const int n = numIn >= 8 ? 8 : (numIn >= 6 ? 6 : std::max (1, std::min (2, numIn)));
            const int os = n >= 6 ? n : 2;
            if (os != outSlots)
            {   // the frames begun for the old layout play out under the ones for the new: a crossfade
                if ((os > 2) != (outSlots > 2) && tIdx > 0) drain = N;
                outSlots = os; placeStreams();
            }
            if (pending)
            {
                fade -= 1.0 / (0.005 * sr);
                if (fade <= 0.0) { fade = 0.0; applyPending(); }
            }
            else if (fade < 1.0 && tIdx >= fadeFrom) fade = std::min (1.0, fade + 1.0 / (0.005 * sr));
            const double l = clean (in[0]), r = n >= 2 ? clean (in[1]) : l;
            { const double a = std::min (8.0, std::max (std::abs (l), std::abs (r))); followEnv += (a - followEnv) * (a > followEnv ? 1.0 - fCa : 1.0 - fCr); }
            if ((capture.armed || capture.recording) && capture.process (0.5 * (l + r), captureAllowed, mAudio.data(), mMeta.data(), cap)) ++memVersion;
            if (motion == 1) { motionPh += motionRate / sr; if (motionPh > 1.0e6) motionPh = 0.0; motionAng = std::fmod (motionPh, 1.0) * 360.0; if ((tIdx & 255) == 0) placeStreams(); }
            else if (motionAng != 0.0) { motionAng = 0.0; placeStreams(); }

            const int64_t t = tIdx++;
            inL[(size_t) (t % N)] = l; inR[(size_t) (t % N)] = r;
            if (os > 2) for (int c = 2; c < n; ++c) inX[(size_t) c][(size_t) (t % N)] = clean (in[c]);
            if (wantOv != overlapOpt && ! pending && (t + 1) % (N / 4) == 0) changeHop (t);
            else if ((t + 1) % hop == 0) frame (t);

            double wet[8] = {}, dry[8] = {};
            const int64_t o = t - (N - 1);
            if (o >= 0)
            {
                const size_t idx = (size_t) (o % N);
                if (os <= 2) { wet[0] = olaL[idx]; wet[1] = olaR[idx]; olaL[idx] = 0.0; olaR[idx] = 0.0; }
                else for (int c = 0; c < 8; ++c) { wet[c] = olaX[(size_t) c][idx]; olaX[(size_t) c][idx] = 0.0; }
                dry[0] = inL[idx]; dry[1] = inR[idx];
                if (os > 2) for (int c = 2; c < n; ++c) dry[c] = inX[(size_t) c][idx];
                if (drain > 0)
                {
                    --drain;
                    if (os > 2) { wet[0] += olaL[idx]; wet[1] += olaR[idx]; olaL[idx] = 0.0; olaR[idx] = 0.0; }
                    else for (int c = 0; c < 8; ++c)                             // (a stereo track has no other speakers: what is left in them is folded in)
                    {
                        const double y = olaX[(size_t) c][idx]; olaX[(size_t) c][idx] = 0.0;
                        if (c == 2) { wet[0] += 0.70710678 * y; wet[1] += 0.70710678 * y; }
                        else if (c != 3) wet[c & 1] += (c < 2 ? 1.0 : 0.70710678) * y;
                    }
                }
            }
            outG += (tOut - outG) * (1.0 - cOut);
            mixG = std::abs (mix - mixG) < 1.0e-6 ? mix : mixG + (mix - mixG) * (1.0 - cOut);
            double peak = 0.0;
            for (int c = 0; c < 8; ++c)
            {
                double y = c < n ? ((1.0 - mixG) * dry[c] + mixG * wet[c]) * outG : 0.0;
                if (fade < 1.0) y *= fade;
                if (! std::isfinite (y)) y = 0.0;
                out[c] = y; peak = std::max (peak, std::abs (y));
            }
            if (n == 1) out[0] = 0.5 * (out[0] + out[1]), out[1] = 0.0;
            for (int i = 8; i < sk::MaxOut; ++i) out[i] = 0.0;
            viewIn = std::max (viewIn * 0.9997, std::abs (l) + std::abs (r));
            viewOut = std::max (viewOut * 0.9997, peak * 1.4);
        }

        void fillView (View& vw) const
        {
            vw = view;
            vw.loudRef = prm[pLdRel] > 0.5f ? (float) peakLv : 0.0f;             // what the Loud Split's two levels are measured from (dB)
            vw.mode = mode; vw.slots = outSlots; vw.motionAngle = (float) motionAng; vw.armed = capture.armed; vw.recording = capture.recording;
            vw.captures = capture.captures; vw.memVersion = memVersion;
            {
                const double amount = curveMat > 0 ? prm[pMatAmount] * 0.01 : 0.0;
                for (int s = 0; s < kStreams; ++s)
                {
                    vw.layer[(size_t) s] = (float) layerMul[(size_t) s];
                    for (int b = 0; b < kDisp; ++b)
                        vw.matDb[(size_t) s][(size_t) b] = curveMat > 0 ? (float) (amount * prm[(size_t) (pMatS0 + s)] * 0.01 * curveDisp[(size_t) b]) : 0.0f;
                }
                vw.intens = (float) (follow > 0.0 ? intensEff : prm[pIntens] * 0.01);
                vw.intensEff = vw.intens; vw.follow = (float) follow; vw.envLevel = (float) envLevel01();
                vw.distGainDb = (float) (20.0 * std::log10 (distGain));
                for (int s = 0; s < kStreams; ++s)
                {
                    vw.audible[(size_t) s] = (float) std::min (1.0, streamGain[(size_t) s]);
                    vw.pan[(size_t) s] = (float) stereoPan (s);
                }
            }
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

        // a broken sample (NaN, infinity, 1e30) must not stay in the followers
        static double clean (double x) { return std::isfinite (x) ? std::clamp (x, -1000.0, 1000.0) : 0.0; }

        void applyPending()
        {
            pending = false;
            if (wantQ != quality || (wantOv != overlapOpt && tIdx == 0)) { overlapOpt = wantOv; configure (wantQ); }
        }
        // a new Overlap while playing: no gap. Called where both spacings have a frame; that frame is weighed with the mean of the two, so the windows
        // still add up (to a fraction of a dB while the change passes)
        void changeHop (int64_t t)
        {
            const int h0 = hop, h1 = N / (wantOv == 0 ? 4 : 8);
            hopW = 0.5 * (h0 + h1); frame (t);
            overlapOpt = wantOv; hop = h1; hopW = h1;
        }

        void configure (int q)
        {
            quality = q;
            N = (q == 0 ? 1024 : (q == 1 ? 2048 : 4096)) << rateShift; hop = N / (overlapOpt == 0 ? 4 : 8); hopW = hop; K = N / 2;                  // 87.5 % overlap: each bin's share changes in smaller steps, so muting or soloing does not warble
            fft.init (N);
            win.assign ((size_t) N, 0.0);
            for (int i = 0; i < N; ++i) win[(size_t) i] = 0.5 - 0.5 * std::cos (6.283185307179586 * i / N);
            inL.assign ((size_t) N, 0.0); inR.assign ((size_t) N, 0.0); olaL.assign ((size_t) N, 0.0); olaR.assign ((size_t) N, 0.0);
            re.assign ((size_t) N, 0.0); im.assign ((size_t) N, 0.0);
            xlr.assign ((size_t) K + 1, 0.0); xli.assign ((size_t) K + 1, 0.0); xrr.assign ((size_t) K + 1, 0.0); xri.assign ((size_t) K + 1, 0.0);
            mag.assign ((size_t) K + 1, 0.0); gl.assign ((size_t) K + 1, 0.0); gr.assign ((size_t) K + 1, 0.0); tmp.assign ((size_t) K + 1, 0.0); lm.assign ((size_t) K + 1, 0.0);
            for (auto& w : wts) w.assign ((size_t) K + 1, 0.0);
            for (auto& w : prevW) w.assign ((size_t) K + 1, 0.0);
            for (auto& v : inX) v.assign ((size_t) N, 0.0);
            for (auto& v : olaX) v.assign ((size_t) N, 0.0);
            for (auto& v : gaX) v.assign ((size_t) K + 1, 0.0);
            for (auto& v : gbX) v.assign ((size_t) K + 1, 0.0);
            snapShares = true;
            refMag.assign ((size_t) K + 1, 0.0); tSm.assign ((size_t) K + 1, 0.0); lv.assign ((size_t) K + 1, -200.0);
            pos.assign ((size_t) K + 1, 0.0);
            const double binHz = sr / N;
            for (int k = 1; k <= K; ++k) pos[(size_t) k] = std::clamp (std::log2 (std::max (k * binHz, 20.0) / 20.0) / std::log2 (20000.0 / 20.0), 0.0, 1.0);
            for (int b = 0; b < kDisp; ++b) { dispLo[(size_t) b] = 40.0 * std::pow (16000.0 / 40.0, (double) b / kDisp); dispHi[(size_t) b] = 40.0 * std::pow (16000.0 / 40.0, (double) (b + 1) / kDisp); }
            for (auto& v : sg) v.assign ((size_t) K + 1, 1.0);
            for (auto& v : mg) v.assign ((size_t) K + 1, 1.0);
            curve.assign ((size_t) K + 1, 0.0); curveKey.fill (-1.0); mgAmt.fill (0.0); drain = 0;
            gActive = false; buildGains();
            first = true; tIdx = 0; fadeFrom = N - 1;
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
                streamGain[(size_t) s] = g; streamPan[(size_t) s] = pan;
            }
            placeStreams();
        }

        // where each stream goes on a surround track: the Main Mix places it round the room by its angle (the left and right of the stream a little either side),
        // an output pair keeps its stereo image
        // a stereo track: the Pan, swung round by the Orbit (the pan is the sine of the stream's place; Orbit turns that place). With no Orbit it is the Pan itself.
        double stereoPan (int s) const
        {
            const double pan = streamPan[(size_t) s];
            if (motionAng == 0.0) return pan;
            return std::sin (std::asin (std::clamp (pan, -1.0, 1.0)) + motionAng * 0.017453292519943295);
        }
        double envLevel01() const { return std::clamp ((20.0 * std::log10 (followEnv + 1.0e-9) + 48.0) / 38.0, 0.0, 1.0); }

        void placeStreams()
        {
            const double off = 24.0;
            for (int s = 0; s < kStreams; ++s)
            {
                for (int c = 0; c < 8; ++c) pa[(size_t) s][c] = pb[(size_t) s][c] = 0.0;
                const double g = streamGain[(size_t) s], pan = streamPan[(size_t) s];
                int d = std::clamp ((int) std::lround (prm[pDest0 + s]), 0, 3);
                if (2 * d + 1 >= outSlots) d = 0;                                 // a pair this track does not have (Out 7-8 on 5.1): the Main Mix, as on a stereo track
                if (g == 0.0) continue;
                if (d == 0)
                {
                    if (outSlots <= 2)
                    {
                        const double pe = stereoPan (s);
                        pa[(size_t) s][0] = g * (pe > 0.0 ? 1.0 - pe : 1.0) * distGain; pb[(size_t) s][1] = g * (pe < 0.0 ? 1.0 + pe : 1.0) * distGain; continue;
                    }
                    const double ang = prm[pAngle0 + s] + motionAng + pan * 90.0;
                    sk::Place::gains (outSlots, ang - off, distance, pa[(size_t) s].data()); sk::Place::gains (outSlots, ang + off, distance, pb[(size_t) s].data());
                    for (int c = 0; c < 8; ++c) { const double r = (c >= 4 ? rearLin : 1.0) * distGain; pa[(size_t) s][c] *= g * r; pb[(size_t) s][c] *= g * r; }
                }
                else
                {
                    const int c1 = 2 * d, c2 = 2 * d + 1;
                    pa[(size_t) s][c1] = g * (pan > 0.0 ? 1.0 - pan : 1.0); pb[(size_t) s][c2] = g * (pan < 0.0 ? 1.0 + pan : 1.0);
                }
            }
        }


        //---- the material and the Intensity layers (page 3) ----------------------
        // what a material does to a spectrum, in dB at full amount: peaks where a piece of that material rings (modes in the ratios of a bar, a plate, a block...), and dull highs
        // the material's response, level-matched: its average power over 100 Hz to 8 kHz is 0 dB, so a stronger material changes the colour, not the loudness
        static double matResp (int mat, double size01, double damp01, double f)
        {
            if (mat <= 0 || mat > 6) return 0.0;
            return std::clamp (matRaw (mat, size01, damp01, f) - matLevel (mat, size01, damp01), -40.0, 18.0);
        }
        static double matLevel (int mat, double size01, double damp01)
        {
            double p = 0.0;
            for (int i = 0; i < 32; ++i) p += std::pow (10.0, 0.1 * matRaw (mat, size01, damp01, 100.0 * std::pow (80.0, i / 31.0)));
            return 10.0 * std::log10 (p / 32.0);
        }
        static double matRaw (int mat, double size01, double damp01, double f)
        {
            if (mat <= 0 || mat > 6) return 0.0;
            static const int cnt[7] = { 0, 5, 6, 5, 3, 5, 1 };
            static const double ratio[7][6] = { { 0 }, { 1, 2.4, 4.1, 6.3, 8.9, 0 }, { 1, 2.76, 5.4, 8.93, 13.34, 18.64 }, { 1, 1.9, 3.1, 4.7, 6.8, 0 }, { 1, 1.6, 2.5, 0, 0, 0 }, { 1, 2.32, 4.25, 6.63, 9.38, 0 }, { 1, 0, 0, 0, 0, 0 } };
            static const double amp[7][6] = { { 0 }, { 1, 0.7, 0.5, 0.3, 0.2, 0 }, { 1, 0.8, 0.7, 0.5, 0.4, 0.3 }, { 1, 0.5, 0.4, 0.3, 0.2, 0 }, { 1, 0.6, 0.2, 0, 0, 0 }, { 1, 0.9, 0.8, 0.6, 0.4, 0 }, { 1, 0, 0, 0, 0, 0 } };
            static const double q0[7] = { 0, 8, 40, 5, 2, 60, 1 };
            const double f0 = 80.0 * std::pow (15.0, size01), q = q0[mat] * (1.6 - 1.4 * damp01);
            double R = 0.0;
            for (int i = 0; i < cnt[mat]; ++i) { const double fi = f0 * ratio[mat][i], bw = fi / (2.0 * q), d = (f - fi) / bw; R += amp[mat][i] / (1.0 + d * d); }
            // 2.21.0: about twice as strong (the rings stand out, the rest dips, Flesh and Cloth dull much more)
            double db = 28.0 * (std::min (R, 1.3) - 0.3);
            if (mat == 4) db -= 10.0 * std::max (0.0, std::log2 (f / 1200.0));
            if (mat == 6) db = -16.0 * std::max (0.0, std::log2 (f / 700.0)) + 5.0 * std::min (R, 1.0);
            return std::clamp (db, -40.0, 22.0);
        }
        double layerFor (int s) const
        {
            const double st = prm[(size_t) (pLayStart0 + s)] * 0.01, w = std::max (0.01, (double) prm[pLayWidth] * 0.01), I = follow > 0.0 ? intensEff : prm[pIntens] * 0.01;
            return st <= 0.0 ? 1.0 : ss ((I - (st - w)) / w);
        }
        // Intensity Follow: the Intensity is scaled by the input's level, every frame; only the layer gains are redone (the material part is kept)
        void followLayers()
        {
            const double base = prm[pIntens] * 0.01, target = base * ((1.0 - follow) + follow * envLevel01());
            if (std::abs (target - intensEff) < 0.002) return;
            intensEff = target;
            for (int s = 0; s < kStreams; ++s)
            {
                layerMul[(size_t) s] = layerFor (s);
                auto& v = sg[(size_t) s]; auto& m = mg[(size_t) s];
                if ((int) v.size() != K + 1 || (int) m.size() != K + 1) continue;
                for (int k = 0; k <= K; ++k) v[(size_t) k] = layerMul[(size_t) s] * m[(size_t) k];
            }
        }
        // The material's curve (dB per bin, before the amounts) is worked out only when the material, its size or its damping moves, and a stream's gains
        // only when its amount or the curve does: it is by far the dearest part of a frame.
        void buildCurve (int mat, double size, double damp)
        {
            const std::array<double, 3> key { (double) mat, size, damp };
            if (key == curveKey) return;
            curveKey = key; curveMat = mat; mgAmt.fill (-1.0);
            const double binHz = sr / N, lev = mat > 0 ? matLevel (mat, size, damp) : 0.0;
            for (int k = 0; k <= K; ++k) curve[(size_t) k] = mat > 0 ? std::clamp (matRaw (mat, size, damp, std::max (1.0, k * binHz)) - lev, -40.0, 18.0) : 0.0;
            for (int b = 0; b < kDisp; ++b) curveDisp[(size_t) b] = matResp (mat, size, damp, std::sqrt (dispLo[(size_t) b] * dispHi[(size_t) b]));
        }
        void buildGains()
        {
            gainsDirty = false;
            const int mat = std::clamp ((int) std::lround (prm[pMaterial]), 0, 6);
            const double amount = prm[pMatAmount] * 0.01;
            bool any = false;
            for (int s = 0; s < kStreams; ++s) { layerMul[(size_t) s] = layerFor (s); if (layerMul[(size_t) s] != 1.0) any = true; }
            const bool matOn = mat > 0 && amount > 0.0;
            gActive = any || matOn || follow > 0.0;
            buildCurve (mat, prm[pMatSize] * 0.01, prm[pMatDamp] * 0.01);
            if (! gActive) return;
            for (int s = 0; s < kStreams; ++s)
            {
                const double a = matOn ? amount * prm[(size_t) (pMatS0 + s)] * 0.01 : 0.0;
                auto& v = sg[(size_t) s]; auto& m = mg[(size_t) s];
                if (a != mgAmt[(size_t) s])
                {
                    mgAmt[(size_t) s] = a;
                    for (int k = 0; k <= K; ++k) m[(size_t) k] = a > 0.0 ? sk::dbToLin (a * curve[(size_t) k]) : 1.0;
                }
                for (int k = 0; k <= K; ++k) v[(size_t) k] = layerMul[(size_t) s] * m[(size_t) k];
            }
        }

        //---- one frame ---------------------------------------------------------
        void frame (int64_t t)
        {
            const double dt = (double) hop / sr, binHz = sr / N;
            if (gainsDirty) buildGains();
            if (follow > 0.0 && gActive) followLayers();
            const int64_t base = t + 1 - N; frameBase = base;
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
                // how loud the bin is: the middle, or the sides where they are louder (a wide sound, or one with a side turned over, cancels in the middle and
                // would count as silence)
                const double mr = 0.5 * (xlr[(size_t) k] + xrr[(size_t) k]), mi = 0.5 * (xli[(size_t) k] + xri[(size_t) k]);
                const double dr = 0.5 * (xlr[(size_t) k] - xrr[(size_t) k]), di = 0.5 * (xli[(size_t) k] - xri[(size_t) k]);
                mag[(size_t) k] = dr * dr + di * di > mr * mr + mi * mi ? std::hypot (dr, di) : std::hypot (mr, mi);
            }
            // a sound level per bin in dB (a full-scale sine is N / 4 in this window)
            for (int k = 0; k <= K; ++k) lm[(size_t) k] = 20.0 * std::log10 (mag[(size_t) k] / (0.25 * N) + 1.0e-9);

            if (mode != smMode && smMode >= 0) first = true;                      // the followers of this mode are as old as its last use: they start from the sound now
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
            shareA = 1.0 - std::exp (-dt / std::max (0.001, shareMs * 0.001));
            // the masks' edge, frequency smoothing and bleed (page 2)
            if (binSm > 0.0) for (int s = 0; s < nS; ++s) smoothAcross (wts[(size_t) s], (int) std::lround (binSm * 10.0));
            if (edgeP != 1.0) for (int s = 0; s < nS; ++s) for (int k = 0; k <= K; ++k) wts[(size_t) s][(size_t) k] = std::pow (std::max (0.0, wts[(size_t) s][(size_t) k]), edgeP);
            if (bleed > 0.0)
            {
                for (int k = 0; k <= K; ++k)
                {
                    double tot = 0.0; for (int s = 0; s < nS; ++s) tot += wts[(size_t) s][(size_t) k];
                    if (tot < 1.0e-9) continue;
                    for (int s = 0; s < nS; ++s) wts[(size_t) s][(size_t) k] = (1.0 - bleed) * wts[(size_t) s][(size_t) k] / tot + bleed / nS;
                }
            }
            actAcc.fill (0.0);
            // the shares add to 1 (a safeguard: they do by construction)
            for (int k = 0; k <= K; ++k)
            {
                double tot = 0.0; for (int s = 0; s < nS; ++s) tot += wts[(size_t) s][(size_t) k];
                if (tot < 1.0e-9) { wts[0][(size_t) k] = 1.0; tot = 1.0; }
                const double inv = 1.0 / tot;
                double a = 0.0, b = 0.0;
                for (int s = 0; s < nS; ++s) { double w = wts[(size_t) s][(size_t) k] * inv;
                    if (snapShares) prevW[(size_t) s][(size_t) k] = w; else { actAcc[(size_t) s] += std::abs (w - prevW[(size_t) s][(size_t) k]); w = prevW[(size_t) s][(size_t) k] + (w - prevW[(size_t) s][(size_t) k]) * shareA; prevW[(size_t) s][(size_t) k] = w; }   // a little smoothing over time (the shares still add to 1)
                    wts[(size_t) s][(size_t) k] = w; const double G = gActive ? sg[(size_t) s][(size_t) k] : 1.0; a += (w * G) * pa[(size_t) s][0]; b += (w * G) * pb[(size_t) s][1]; }
                gl[(size_t) k] = a; gr[(size_t) k] = b;
                if (outSlots > 2) for (int c = 0; c < 8; ++c) { double ga = 0.0, gb = 0.0; for (int s = 0; s < nS; ++s) { ga += wts[(size_t) s][(size_t) k] * (gActive ? sg[(size_t) s][(size_t) k] : 1.0) * pa[(size_t) s][c]; gb += wts[(size_t) s][(size_t) k] * (gActive ? sg[(size_t) s][(size_t) k] : 1.0) * pb[(size_t) s][c]; } gaX[(size_t) c][(size_t) k] = ga; gbX[(size_t) c][(size_t) k] = gb; }
            }
            if (outSlots > 2) { applySurround(); first = false; snapShares = false; updateView (nS, binHz); return; }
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
            const double scale = 1.0 / (0.375 * N * ((double) N / hopW));     // the Hann squared adds up to 3/8 x (N / hop) over the overlapping frames
            for (int i = (int) std::max<int64_t> (0, -base); i < N; ++i)          // (before the first sample there is no place: it would come out a whole frame late)
            {
                const size_t idx = (size_t) ((base + i) % N);
                olaL[idx] += re[(size_t) i] * win[(size_t) i] * scale;
                olaR[idx] += im[(size_t) i] * win[(size_t) i] * scale;
            }
            first = false; snapShares = false;
            updateView (nS, binHz);
        }

        // a surround track: every output pair gets its own inverse FFT (the real part is one channel, the imaginary part the next)
        void applySurround()
        {
            const int64_t base = frameBase;
            for (int pr = 0; pr < 4; ++pr)
            {
                const int c1 = 2 * pr, c2 = 2 * pr + 1;
                bool any = false; for (int k = 0; k <= K && ! any; k += 8) if (gaX[(size_t) c1][(size_t) k] != 0.0 || gbX[(size_t) c1][(size_t) k] != 0.0 || gaX[(size_t) c2][(size_t) k] != 0.0 || gbX[(size_t) c2][(size_t) k] != 0.0) any = true;
                if (! any) { bool sparse = false; for (int k = 0; k <= K; ++k) if (gaX[(size_t) c1][(size_t) k] != 0.0 || gbX[(size_t) c1][(size_t) k] != 0.0 || gaX[(size_t) c2][(size_t) k] != 0.0 || gbX[(size_t) c2][(size_t) k] != 0.0) { sparse = true; break; } if (! sparse) continue; }
                for (int k = 0; k < N; ++k)
                {
                    const int kk = k <= K ? k : N - k; const double sgn = k <= K ? 1.0 : -1.0;
                    const double lr = xlr[(size_t) kk], li = sgn * xli[(size_t) kk], rr = xrr[(size_t) kk], ri = sgn * xri[(size_t) kk];
                    const double o1r = gaX[(size_t) c1][(size_t) kk] * lr + gbX[(size_t) c1][(size_t) kk] * rr, o1i = gaX[(size_t) c1][(size_t) kk] * li + gbX[(size_t) c1][(size_t) kk] * ri;
                    const double o2r = gaX[(size_t) c2][(size_t) kk] * lr + gbX[(size_t) c2][(size_t) kk] * rr, o2i = gaX[(size_t) c2][(size_t) kk] * li + gbX[(size_t) c2][(size_t) kk] * ri;
                    re[(size_t) k] = o1r - o2i; im[(size_t) k] = o1i + o2r;
                }
                fft.run (re.data(), im.data(), true);
                const double scale = 1.0 / (0.375 * N * ((double) N / hopW));
                for (int i = (int) std::max<int64_t> (0, -base); i < N; ++i)
                {
                    const size_t idx = (size_t) ((base + i) % N);
                    olaX[(size_t) c1][idx] += re[(size_t) i] * win[(size_t) i] * scale;
                    olaX[(size_t) c2][idx] += im[(size_t) i] * win[(size_t) i] * scale;
                }
            }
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
            for (int s = 0; s < kStreams; ++s)                                   // how much each mask is moving: the mean change of a bin's share between two frames (before its smoothing)
            {
                const float v = s < nS ? (float) std::min (1.0, actAcc[(size_t) s] / (double) K * 12.0) : 0.0f;
                view.maskAct[(size_t) s] += (v - view.maskAct[(size_t) s]) * 0.3f;
            }
            view.f0 = mode == mHarmonic ? viewF0 : 0.0f;
            ++view.frames;
        }

        //---- state -------------------------------------------------------------
        double sr = 48000.0;
        std::array<std::vector<double>, kStreams> prevW;
        double shareA = 0.4; bool snapShares = true; int smMode = -1;
        int rateShift = 0, wantQ = 1, wantOv = 1, drain = 0; bool pending = false, gainsDirty = false; double hopW = 256.0, fade = 1.0, mixG = 1.0; int64_t fadeFrom = 0;
        std::vector<double> curve; std::array<double, 3> curveKey { -1.0, -1.0, -1.0 }; std::array<double, kDisp> curveDisp {}; int curveMat = 0; std::array<double, kStreams> mgAmt {};
        // page 2
        int overlapOpt = 1, outSlots = 2, motion = 0; int64_t frameBase = 0;
        double shareMs = 10.0, binSm = 0.0, bleed = 0.0, edgeP = 1.0, motionRate = 0.17, motionPh = 0.0, motionAng = 0.0, distance = 1.0, rearLin = 1.0;
        std::array<double, kStreams> streamGain {}, streamPan {};
        std::array<std::array<double, 8>, kStreams> pa {}, pb {};
        std::array<std::vector<double>, 8> inX, olaX, gaX, gbX;
        int quality = 1, N = 2048, hop = 512, K = 1024, mode = 0, cap = 480000;
        Fft fft;
        std::vector<double> win, inL, inR, olaL, olaR, re, im, xlr, xli, xrr, xri, mag, gl, gr, tmp, lm, refMag, tSm, lv, pos;
        std::array<std::vector<double>, kStreams> wts;
        std::array<double, kStreams> sl {}, sr2 {};
        std::array<double, kDisp> dispLo {}, dispHi {};
        std::array<std::vector<double>, kStreams> mg;
        static constexpr double kDistFloor = 0.35;                                  // nearer than this adds no more level (+9.1 dB)
        std::array<double, kStreams> actAcc {};
        double distGain = 1.0, followEnv = 0.0, fCa = 0.0, fCr = 0.0, follow = 0.0, intensEff = 1.0;
        std::array<std::vector<double>, kStreams> sg; std::array<double, kStreams> layerMul { 1, 1, 1, 1 }; bool gActive = false;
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
