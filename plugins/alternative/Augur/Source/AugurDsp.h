#pragma once

// Augur DSP: a room-tone filler. Plain C++, no JUCE.
//
//   Learn   - a recording of the room's quiet sound (a dropped file, LEARN on the track, or Auto Learn from the
//             quiet moments of the input) is kept in memory slot 0 (up to 30 s). It is measured in nine octave
//             bands: how much power each band holds on average, and how steady it is.
//   Fill    - the input is measured in the same nine bands (power follower: it rises in about 6 ms and falls over
//             Return). Where a band holds less than the learned floor, the tone for that band is let in by the
//             missing share: gain = sqrt (1 - input power / floor power). Silence gets all of it, a band that
//             already holds the floor gets none, loud sound gets none. Fill scales it, Level sets the floor.
//   Tone    - the recording played without end: a grain reader that crossfades to another place every Grain
//             seconds, choosing among a few random places the one that lines up best with what is playing (so a
//             hum stays a hum) and crossfading by how well they match. The right side has its own reader; Width
//             blends them. Nine peaking filters set each band's gain; one overall gain follows the loudest band.
//   Output  - the sound on the track, delayed by Look-ahead so the tone can leave first, plus the tone.
// The seed (regenerate) decides where the grains start; the same seed repeats exactly.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "AugurParams.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace aug
{
    constexpr int kBands = 9, kCtl = 32;
    constexpr double kMaxSeconds = 30.0, kAutoSeconds = 20.0;

    class Dsp
    {
    public:
        static constexpr int SLOTS = 1;

        struct View
        {
            bool learning = false, hasSound = false, analysing = false, autoOn = false;
            int captures = 0, memVersion = 0;
            float recProgress = 0.0f, seconds = 0.0f, steady = 1.0f, fill = 0.0f;
            std::array<float, kBands> tone {}, in {}, gain {};   // dB of the learned floor, dB of the input, 0..1 gain
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            cap = (int) (kMaxSeconds * sr);
            mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
            mTone.assign ((size_t) cap, 0.0f); mNorm.assign ((size_t) cap, 0.0f);
            mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            sre.reserve (16384); sim.reserve (16384); swin.reserve (16384); smag.reserve (8193); smask.reserve ((size_t) cap + 16384); smagAll.reserve ((size_t) cap + 16384); smed.reserve (8193); scol.reserve (512);
            maxLa = (int) std::lround (kLookSeconds[kMaxLookIndex] * sr) + 4;
            dl.assign ((size_t) maxLa + 2, 0.0); dr.assign ((size_t) maxLa + 2, 0.0);
            frameLen = std::max (64, (int) std::lround (0.01 * sr));
            fbuf.assign ((size_t) (2 * frameLen), 0.0f);
            for (int b = 0; b < kBands; ++b)
            {
                centre[b] = std::min (62.5 * std::pow (2.0, b), sr * 0.45);
                bpIn[b].bandpass (sr, centre[b]);
                bpTone[b].bandpass (sr, centre[b]);
                cM[b] = sk::timeCoef (std::clamp (2.0 / centre[b], 0.003, 0.03), sr);   // a couple of periods of the band
            }
            reset();
        }

        void reset()
        {
            rng.seed (seedV * 2654435761u + 31u);
            std::fill (dl.begin(), dl.end(), 0.0); std::fill (dr.begin(), dr.end(), 0.0);
            wp = 0;
            for (int b = 0; b < kBands; ++b) { bpIn[b].reset(); bpTone[b].reset(); pIn[b] = 0.0; mIn[b] = 0.0; gS[b] = 0.0; eqL[b].bypass(); eqR[b].bypass(); eqL[b].reset(); eqR[b].reset(); eqDb[b] = 0.0; }
            gAll = gAllPrev = 0.0; ctl = 0; phase = 0; analysedVersion = -1; ready = false; N = 0; toneReady = false;
            learning = false; learnPos = 0; autoLen = 0; frameFill = 0; frameP = 0.0; prevFloorLike = false; lastAppended = false; floorDb = 0.0; haveFloor = false;
            nextPublish = 0;
            if (mMeta.size() >= 3 && mMeta[0] >= 4096.0f) startAnalysis();   // a sound restored with the session
        }

        int getLatencySamples() const { return la; }
        int maxLatencySamples() const { return maxLa; }

        void setOutput (sk::OutMode, double) {}

        void regenerate (unsigned int seed)
        {
            seedV = seed; rng.seed (seed * 2654435761u + 31u);
            if (ready) { initReader (rd[0]); initReader (rd[1]); }
        }

        void command (int c)
        {
            if (c == cmdLearn)
            {
                if (learning) finishLearn();
                else if (captureAllowed) { learning = true; learnPos = 0; learnPeak = 0.0; ready = false; autoOn = false; }
            }
            else if (c == cmdForget)
            {
                learning = false; ready = false; N = 0; mMeta[0] = mMeta[1] = mMeta[2] = 0.0f; autoLen = 0; nextPublish = 0; ++memVersion; analysedVersion = memVersion; phase = 0;
            }
        }

        // ---- your sound (saved with the session) ----
        int memSlots() const { return SLOTS; }
        int memSlotCap() const { return cap; }
        std::vector<float>& memAudio() { return mAudio; }
        std::vector<float>& memMeta() { return mMeta; }
        void setCaptureAllowed (bool b) { captureAllowed = b; if (! b && learning) finishLearn(); }
        void memorySwapped()
        {
            if ((int) mAudio.size() < SLOTS * cap || (int) mMeta.size() < SLOTS * 3)
            {
                mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
                mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            }
            if ((int) mTone.size() < cap) { mTone.assign ((size_t) cap, 0.0f); mNorm.assign ((size_t) cap, 0.0f); }
            toneReady = false;
            ++memVersion;
        }

        void setParams (const float* v)
        {
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = v[i];
            applied = false;
            la = std::max (1, (int) std::lround (kLookSeconds[std::clamp ((int) std::lround (v[pLook]), 0, kMaxLookIndex)] * sr));   // the host asks for the latency before the next block
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            if (! applied) applyParams();
            if (--ctl <= 0) { ctl = kCtl; control(); }

            const double mono = 0.5 * (inL + inR);
            if (learning) learnSample (mono);
            else if (autoOn) autoSample (mono);

            // the input in nine bands
            for (int b = 0; b < kBands; ++b)
            {
                const double y = bpIn[b].process (mono);
                mIn[b] += (y * y - mIn[b]) * (1.0 - cM[b]);                       // mean square over a few periods
                pIn[b] = std::max (mIn[b], pIn[b] * fDecay);                      // up at once, down 30 dB over Return
            }

            // the sound on the track, delayed so the tone can leave first
            dl[(size_t) wp] = inL; dr[(size_t) wp] = inR;
            int rp = wp - la; if (rp < 0) rp += (int) dl.size();
            const double dryL = dl[(size_t) rp], dryR = dr[(size_t) rp];
            if (++wp >= (int) dl.size()) wp = 0;

            double toneL = 0.0, toneR = 0.0;
            if (ready && ! learning)
            {
                gAllPrev += gAllStep;
                double a = readerNext (rd[0]), b2 = a;
                if (widthV > 0.0) { const double c = readerNext (rd[1]); b2 = cW * a + sW * c; }
                for (int b = 0; b < kBands; ++b) { a = eqL[b].process (a); b2 = eqR[b].process (b2); }
                if (toneRamp < 1.0) toneRamp = std::min (1.0, toneRamp + 1.0 / (0.05 * sr));
                toneL = a * gAllPrev * lvl * norm * toneRamp; toneR = b2 * gAllPrev * lvl * norm * toneRamp;
            }
            if (solo) { out[0] = toneL; out[1] = toneR; }
            else { out[0] = dryL + toneL; out[1] = dryR + toneR; }
            for (int i = 2; i < sk::MaxOut; ++i) out[i] = 0.0;
            toneMeter += (std::min (1.0, gAllPrev) - toneMeter) * 0.002;   // (the fill, not the level: the tone is now quiet by design)
        }

        void fillView (View& v) const
        {
            v.learning = learning; v.hasSound = ready; v.analysing = phase != 0; v.autoOn = autoOn;
            v.captures = captures; v.memVersion = memVersion;
            v.recProgress = learning ? (float) std::min (1.0, (double) learnPos / std::max (1, cap)) : 0.0f;
            v.seconds = (float) ((double) N / sr); v.steady = steady; v.fill = (float) toneMeter;
            for (int b = 0; b < kBands; ++b)
            {
                v.tone[(size_t) b] = (float) (10.0 * std::log10 (tPow[b] * norm * norm + 1.0e-12));
                v.in[(size_t) b] = (float) (10.0 * std::log10 (pIn[b] + 1.0e-12));
                v.gain[(size_t) b] = (float) gS[b];
            }
        }

        //======================================================================
        // for tests
        double bandPower (int b) const { return tPow[b]; }
        int memLength() const { return N; }
        bool isReady() const { return ready; }
        float steadiness() const { return steady; }

    private:
        //---- tiny filters ---------------------------------------------------
        struct Bq
        {
            double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
            inline double process (double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
            void reset() { z1 = z2 = 0; }
            void bypass() { b0 = 1; b1 = b2 = a1 = a2 = 0; }
            void bandpass (double sr, double f, double q = 1.4)
            {
                const double w = 6.283185307179586 * f / sr, al = std::sin (w) / (2.0 * q), a0 = 1.0 + al;
                b0 = al / a0; b1 = 0; b2 = -al / a0; a1 = -2.0 * std::cos (w) / a0; a2 = (1.0 - al) / a0;
            }
            void peaking (double sr, double f, double gainLin, double q = 1.4)
            {
                const double A = std::sqrt (std::max (1.0e-6, gainLin));
                const double w = 6.283185307179586 * f / sr, al = std::sin (w) / (2.0 * q), cs = std::cos (w), a0 = 1.0 + al / A;
                b0 = (1.0 + al * A) / a0; b1 = -2.0 * cs / a0; b2 = (1.0 - al * A) / a0; a1 = b1; a2 = (1.0 - al / A) / a0;
            }
        };

        //---- the tone reader ------------------------------------------------
        struct Reader
        {
            int a = 0, b = 0, segLeft = 0, fadeT = 0, segLen = 0, xfLen = 0, nUsed = 0;
            bool fading = false;
            double k = 0.0;                    // 0 = equal power, 1 = linear
        };

        void initReader (Reader& r)
        {
            r = Reader {};
            if (N < 4096) return;
            r.nUsed = N;
            r.xfLen = std::max (256, std::min ((int) (0.2 * sr), N / 8));
            r.segLen = std::max (r.xfLen, std::min ((int) (grainS * sr), N - 2 * r.xfLen - 4));
            const int range = std::max (1, N - 2 * r.xfLen - r.segLen - 1);
            r.a = (int) (rng.uni() * range);
            r.segLeft = r.segLen;
        }

        void beginFade (Reader& r)
        {
            // a few random places; the one that lines up best with what is playing wins
            const int range = std::max (1, N - 2 * r.xfLen - r.segLen - 1);
            const int step = 3, n = r.xfLen / step;
            const float* src = toneReady ? mTone.data() : mAudio.data();
            int best = -1; double bestC = -2.0;
            for (int t = 0; t < 6; ++t)
            {
                const int q = (int) (rng.uni() * range);
                if (range > r.segLen && std::abs (q - (r.a - r.segLen - r.xfLen)) < r.segLen / 2) continue;   // not near where it was
                double xy = 0.0, xx = 1.0e-12, yy = 1.0e-12;
                for (int i = 0; i < n; ++i)
                {
                    const double x = src[(size_t) (r.a + i * step)], y = src[(size_t) (q + i * step)];
                    xy += x * y; xx += x * x; yy += y * y;
                }
                const double c = xy / std::sqrt (xx * yy);
                if (c > bestC) { bestC = c; best = q; }
            }
            if (best < 0) best = (int) (rng.uni() * range);
            r.b = best; r.fadeT = 0; r.fading = true;
            r.k = std::clamp ((bestC - 0.2) / 0.6, 0.0, 1.0);
        }

        inline double readerNext (Reader& r)
        {
            if (r.nUsed != N) initReader (r);                  // the recording changed
            if (r.xfLen == 0) return 0.0;
            const float* src = toneReady ? mTone.data() : mAudio.data();
            double y = (double) src[(size_t) r.a++];
            if (r.fading)
            {
                const double w = (double) r.fadeT / r.xfLen, yb = (double) src[(size_t) r.b++];
                const double ea = std::cos (w * 1.5707963267948966), eb = std::sin (w * 1.5707963267948966);
                y = ((1.0 - r.k) * ea + r.k * (1.0 - w)) * y + ((1.0 - r.k) * eb + r.k * w) * yb;
                if (++r.fadeT >= r.xfLen) { r.a = r.b; r.fading = false; r.segLeft = r.segLen; }
            }
            else if (--r.segLeft <= 0) beginFade (r);
            return y;
        }

        //---- learning -------------------------------------------------------
        void learnSample (double x)
        {
            if (learnPos < cap) { mAudio[(size_t) learnPos++] = (float) x; learnPeak = std::max (learnPeak, std::abs (x)); }
            if (learnPos >= cap) finishLearn();
        }

        void finishLearn()
        {
            learning = false;
            const int n = learnPos;
            if (n >= 4096)
            {
                for (int i = 0; i < 128; ++i) { const float g = (float) (i / 128.0); mAudio[(size_t) i] *= g; mAudio[(size_t) (n - 1 - i)] *= g; }
                mMeta[0] = (float) n; mMeta[1] = (float) learnPeak; mMeta[2] = 1.0f;
                ++captures; ++memVersion;
            }
            else if (mMeta[0] >= 4096.0f) startAnalysis();     // too short: keep the old one
        }

        // Auto Learn: 10 ms frames of the input; a frame is floor-like when it is not silence and no more than 4 dB above
        // the running floor (a minimum that rises 0.3 dB a second). Runs of floor-like frames are appended to the memory.
        void autoSample (double x)
        {
            fbuf[(size_t) (frameFill + (frameCur ? frameLen : 0))] = (float) x;
            frameP += x * x;
            if (++frameFill < frameLen) return;
            const double lvlDb = 10.0 * std::log10 (frameP / frameLen + 1.0e-12);
            frameP = 0.0; frameFill = 0;
            const bool sound = lvlDb > -85.0;                          // digital silence says nothing about the room
            if (sound) { if (! haveFloor) { floorDb = lvlDb; haveFloor = true; } floorDb = std::min (lvlDb, floorDb + 0.003); }
            const bool like = sound && lvlDb < floorDb + 4.0;
            const bool append = like && prevFloorLike && autoLen + frameLen < std::min (cap, (int) (kAutoSeconds * sr));   // the first frame of a run is skipped
            if (append)
            {
                const int first = autoLen;
                const float* src = fbuf.data() + (frameCur ? frameLen : 0);
                for (int i = 0; i < frameLen; ++i) mAudio[(size_t) (autoLen + i)] = src[i];
                if (! lastAppended) for (int i = 0; i < 32; ++i) mAudio[(size_t) (first + i)] *= (float) (i / 32.0);   // a run starts
                autoLen += frameLen;
            }
            else if (lastAppended && autoLen >= 32)
                for (int i = 0; i < 32; ++i) mAudio[(size_t) (autoLen - 1 - i)] *= (float) (i / 32.0);                // a run ends
            lastAppended = append;
            prevFloorLike = like;
            frameCur = ! frameCur;
            // publish at 1, 2, 4, 8, 16 s and when full
            if (autoLen >= nextPublish && autoLen >= (int) sr)
            {
                nextPublish = std::max (autoLen * 2, (int) sr * 2);
                mMeta[0] = (float) autoLen; mMeta[1] = 0.0f; mMeta[2] = 2.0f;   // 2: learned from the track itself
                ++captures; ++memVersion;
            }
        }

        //---- analysis of the recording (a slice per control tick) -----------
        void startAnalysis()
        {
            analysedVersion = memVersion; toneReady = false; anTone = false;
            anTot = 0.0;
            phase = 1; anPos = 0; anN = std::min (cap, (int) mMeta[0]);
            for (int b = 0; b < kBands; ++b) { bpTone[b].reset(); anSum[b] = 0.0; }
            frameDb.clear(); anFrameP = 0.0; anFrameN = 0;
            if (anN < 4096) { phase = 0; ready = false; N = 0; }
        }

        void analyseSlice()
        {
            const int end = std::min (anN, anPos + 2048), settle = (int) (0.05 * sr), fl = (int) (0.05 * sr);
            for (int i = anPos; i < end; ++i)
            {
                const double x = (double) (anTone ? mTone[(size_t) i] : mAudio[(size_t) i]);
                for (int b = 0; b < kBands; ++b) { const double y = bpTone[b].process (x); if (i >= settle) anSum[b] += y * y; }
                anFrameP += x * x; if (i >= settle) anTot += x * x;
                if (++anFrameN >= fl) { frameDb.push_back ((float) (10.0 * std::log10 (anFrameP / anFrameN + 1.0e-12))); anFrameP = 0.0; anFrameN = 0; }
            }
            anPos = end;
            if (anPos < anN) return;
            const int count = std::max (1, anN - settle);
            for (int b = 0; b < kBands; ++b) tPow[b] = anSum[b] / count;
            if (anTone)   // the second look, at the tone that was made (no event in it): its floor is the floor, its level the level
            {
                recDb = 10.0 * std::log10 (anTot / count + 1.0e-14); anTone = false; phase = 0; applied = false;
                return;
            }
            std::vector<float> d = frameDb;
            d.erase (std::remove_if (d.begin(), d.end(), [] (float x) { return x < -90.0f; }), d.end());
            if (d.size() >= 4)
            {
                std::sort (d.begin(), d.end());
                const float spread = d[(size_t) (d.size() * 0.9)] - d[d.size() / 2];
                steady = std::clamp (1.0f - (spread - 2.0f) / 6.0f, 0.0f, 1.0f);
            }
            else steady = 1.0f;
            N = anN; ready = true;
            recDb = 10.0 * std::log10 (anTot / count + 1.0e-14);
            initReader (rd[0]); initReader (rd[1]);
            for (int b = 0; b < kBands; ++b) { gS[b] = 0.0; }
            applied = false;      // (the natural level depends on what was measured)
            synthBegin();
        }

        //---- the tone: a seamless texture made from the recording ------------------
        // The recording is re-synthesised, one frame per control tick, into a circular buffer of the same length: each frame (sine window,
        // half overlap, wrapping round the end) keeps its magnitudes, and the phases are made new, except at the steady partials (a hum and
        // its harmonics keep theirs, so they stay one steady tone). The result has the same spectrum from place to place but no event in it
        // (a cough, a bump, a click becomes a faint swell of noise) and no seam: it is periodic in N, and the reader's random hops in it
        // never repeat anything you can pick out.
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

        void synthBegin()
        {
            toneReady = false;
            if (N < 4096) { phase = 0; return; }
            synF = 2048; while (synF * 2 <= std::min (16384, N / 2)) synF *= 2;
            synM = 0; synPass = 0; synCount = std::max (2, (int) std::ceil ((double) N / (synF / 2))); synHop = (double) N / synCount;
            fft.init (synF);
            sre.assign ((size_t) synF, 0.0); sim.assign ((size_t) synF, 0.0); smag.assign ((size_t) synF / 2 + 1, 0.0); swin.assign ((size_t) synF, 0.0);
            smask.assign ((size_t) synCount * (size_t) (synF / 2 + 1), 0);
            smagAll.assign ((size_t) synCount * (size_t) (synF / 2 + 1), 0.0f); smed.assign ((size_t) synF / 2 + 1, 0.0f); medK = 0;
            for (int i = 0; i < synF; ++i) swin[(size_t) i] = std::sin (3.141592653589793 * (i + 0.5) / synF);
            std::fill (mTone.begin(), mTone.begin() + N, 0.0f); std::fill (mNorm.begin(), mNorm.begin() + N, 0.0f);
            phase = 2;
        }

        // frame m of the recording, windowed, transformed: its magnitudes in smag
        void synthAnalyse (int m)
        {
            const int s = (int) std::lround (m * synHop), K = synF / 2;
            for (int i = 0; i < synF; ++i) { sre[(size_t) i] = (double) mAudio[(size_t) ((s + i) % N)] * swin[(size_t) i]; sim[(size_t) i] = 0.0; }
            fft.run (sre.data(), sim.data(), false);
            for (int k = 0; k <= K; ++k) smag[(size_t) k] = std::hypot (sre[(size_t) k], sim[(size_t) k]);
        }

        void synthSlice()
        {
            const int K = synF / 2;
            const double noiseGain = std::sqrt (2.0 * ((double) synF / (2.0 * synHop)));   // power-complementary windows, summed with random phases
            for (int rep = 0; rep < 2 && synM < synCount && synPass != 1; ++rep, ++synM)
            {
                const int m = synM, s = (int) std::lround (m * synHop);
                synthAnalyse (m);
                if (synPass == 0)
                {
                    // pass 1: which bins hold a steady partial (a peak 15 dB over the bins around it, and the two bins either side of it)
                    char* mk = smask.data() + (size_t) m * (size_t) (K + 1);
                    float* ma = smagAll.data() + (size_t) m * (size_t) (K + 1);
                    for (int k = 0; k <= K; ++k) ma[k] = (float) smag[(size_t) k];
                    for (int k = 1; k < K; ++k)
                    {
                        double mean = 0.0; int c = 0;
                        for (int j = std::max (1, k - 6); j <= std::min (K - 1, k + 6); ++j) if (j != k) { mean += smag[(size_t) j]; ++c; }
                        if (c > 0 && smag[(size_t) k] > 6.0 * (mean / c) + 1.0e-9) for (int j = std::max (1, k - 2); j <= std::min (K - 1, k + 2); ++j) mk[j] = 1;
                    }
                    continue;
                }
                // pass 3: a bin keeps its phase only if it is a partial in the frame before and the frame after too (a hum is; a bump, a
                // click or a cough is in one or two frames only and is made into noise like everything else)
                const char* mc = smask.data() + (size_t) m * (size_t) (K + 1);
                const char* mp = smask.data() + (size_t) ((m + synCount - 1) % synCount) * (size_t) (K + 1);
                const char* mn = smask.data() + (size_t) ((m + 1) % synCount) * (size_t) (K + 1);
                for (int k = 1; k < K; ++k)
                {
                    const double cap2 = 1.5 * (double) smed[(size_t) k];
                    if (! (mc[k] && mp[k] && mn[k]))
                    {
                        const double ph = 6.283185307179586 * rng.uni(), mg = std::min (smag[(size_t) k], cap2 + 1.0e-12) * noiseGain;
                        sre[(size_t) k] = mg * std::cos (ph); sim[(size_t) k] = mg * std::sin (ph);
                    }
                    else if (smag[(size_t) k] > cap2)   // a steady partial that is far over its usual level (a bump that rode in on one) is brought down
                    {
                        const double sc = cap2 / smag[(size_t) k];
                        sre[(size_t) k] *= sc; sim[(size_t) k] *= sc;
                    }
                    sre[(size_t) (synF - k)] = sre[(size_t) k]; sim[(size_t) (synF - k)] = -sim[(size_t) k];
                }
                sim[0] = 0.0; sim[(size_t) K] = 0.0;
                fft.run (sre.data(), sim.data(), true);
                for (int i = 0; i < synF; ++i)
                {
                    const size_t idx = (size_t) ((s + i) % N);
                    mTone[idx] += (float) (sre[(size_t) i] / synF * swin[(size_t) i]);
                    mNorm[idx] += (float) (swin[(size_t) i] * swin[(size_t) i]);
                }
            }
            if (synPass == 1)
            {
                // the middle magnitude of every bin over all the frames (a few hundred bins a tick): the level a bin keeps to, so a bump or a cough
                // that is far over its bin's usual level comes out at about that level (a steady room is changed by a fraction of a dB)
                std::vector<float>& col = scol; col.resize ((size_t) synCount);
                for (int n = 0; n < 256 && medK <= K; ++n, ++medK)
                {
                    for (int m = 0; m < synCount; ++m) col[(size_t) m] = smagAll[(size_t) m * (size_t) (K + 1) + (size_t) medK];
                    std::nth_element (col.begin(), col.begin() + synCount / 2, col.end());
                    smed[(size_t) medK] = col[(size_t) (synCount / 2)];
                }
                if (medK > K) { synPass = 2; synM = 0; }
                return;
            }
            if (synM >= synCount)
            {
                if (synPass == 0) { synPass = 1; synM = 0; return; }
                for (int i = 0; i < N; ++i) mTone[(size_t) i] = mNorm[(size_t) i] > 1.0e-6f ? mTone[(size_t) i] / mNorm[(size_t) i] : 0.0f;
                toneReady = true; toneRamp = 0.0;
                initReader (rd[0]); initReader (rd[1]);
                // measure the room again, from the tone (a bump or a cough in the recording must not set its level)
                anTone = true; phase = 1; anPos = 0; anN = N;
                for (int b = 0; b < kBands; ++b) { bpTone[b].reset(); anSum[b] = 0.0; }
                anTot = 0.0; frameDb.clear(); anFrameP = 0.0; anFrameN = 0;
            }
        }

        //---- control rate ---------------------------------------------------
        void applyParams()
        {
            applied = true;
            lvl = std::pow (10.0, prm[pLevel] * 0.05);
            // Natural Level: the room tone is played at the Room Level whatever the recording's own level was (a room learned by Auto Learn
            // from the track keeps its level: it is already the track's room)
            norm = (prm[pNatural] > 0.5f && mMeta[2] < 1.5f && ready) ? std::clamp (std::pow (10.0, ((double) prm[pRoom] - recDb) * 0.05), 1.0e-3, 100.0) : 1.0;
            fill = prm[pFill] * 0.01;
            cDuck = 1.0 - std::exp (-4.6 * (double) kCtl / (std::max (0.001, (double) prm[pDuck] * 0.001) * sr));   // Duck: about the time to be 40 dB down
            cUp = 1.0 - std::exp (-(double) kCtl / (0.005 * sr));
            fDecay = std::pow (10.0, -3.0 / (std::max (0.001, (double) prm[pReturn] * 0.001) * sr));
            const int li = std::clamp ((int) std::lround (prm[pLook]), 0, kMaxLookIndex);
            la = std::max (1, (int) std::lround (kLookSeconds[li] * sr));
            tilt = prm[pTilt] * 0.01;
            widthV = prm[pWidth] * 0.01; cW = std::cos (widthV * 1.5707963267948966); sW = std::sin (widthV * 1.5707963267948966);
            grainS = prm[pGrain];
            solo = prm[pSolo] > 0.5f;
            const bool a = prm[pAuto] > 0.5f;
            if (a && ! autoOn && ! learning)
            {
                autoOn = true; autoLen = 0; nextPublish = (int) sr; haveFloor = false; prevFloorLike = false; lastAppended = false; frameFill = 0; frameP = 0.0; frameCur = false;
            }
            else if (! a) autoOn = false;
        }

        void control()
        {
            if (memVersion != analysedVersion && ! learning && (phase == 0 || phase == 2)) startAnalysis();
            if (phase == 1) analyseSlice();
            else if (phase == 2) synthSlice();

            double top = 0.0;
            for (int b = 0; b < kBands; ++b)
            {
                const double floorP = tPow[b] * lvl * lvl * norm * norm;
                double g = 0.0;
                if (ready && ! learning)
                {
                    g = floorP > 1.0e-14 ? std::sqrt (std::clamp (1.0 - pIn[b] / floorP, 0.0, 1.0)) * fill : 1.0 * fill;
                }
                gS[b] += (g - gS[b]) * (g < gS[b] ? cDuck : cUp);
                top = std::max (top, gS[b]);
            }
            gAllStep = (top - gAll) / kCtl; gAll = top; if (gAllPrev < 0.0) gAllPrev = 0.0;
            if (! ready) { gAllPrev = 0.0; gAllStep = 0.0; }
            for (int b = 0; b < kBands; ++b)
            {
                double rel = top > 1.0e-5 ? gS[b] / top : 1.0;
                rel = std::clamp (rel * std::pow (10.0, tilt * 6.0 * (b - 4.0) / 4.0 / 20.0), 1.0e-3, 4.0);
                const double db = 20.0 * std::log10 (rel);
                if (std::abs (db - eqDb[b]) > 0.05)
                {
                    eqDb[b] = db;
                    eqL[b].peaking (sr, centre[b], rel);
                    copyCoefs (eqR[b], eqL[b]);
                }
            }
        }

        static void copyCoefs (Bq& to, const Bq& from) { to.b0 = from.b0; to.b1 = from.b1; to.b2 = from.b2; to.a1 = from.a1; to.a2 = from.a2; }

        struct Xs
        {
            uint32_t s = 0x9e3779b9u;
            void seed (uint32_t v) { s = v ? v : 0x9e3779b9u; for (int i = 0; i < 4; ++i) uni(); }
            double uni() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (double) (s >> 8) * (1.0 / 16777216.0); }
        };

        //---- state ----------------------------------------------------------
        double sr = 48000.0;
        int cap = 0, N = 0, la = 1, maxLa = 1, wp = 0, ctl = 0, frameLen = 480, captures = 0, memVersion = 0, analysedVersion = -1, phase = 0;
        std::array<float, kNumParams> prm {};
        bool applied = false, ready = false, captureAllowed = true, learning = false, autoOn = false, solo = false;
        std::vector<float> mAudio, mMeta, mTone, mNorm;
        std::vector<double> dl, dr;
        bool toneReady = false, anTone = false;
        double norm = 1.0, recDb = -60.0, anTot = 0.0, toneRamp = 1.0, synHop = 8192.0;
        int synF = 0, synM = 0, synCount = 0, synPass = 0;
        Fft fft;
        std::vector<double> sre, sim, smag, swin;
        std::vector<char> smask;
        std::vector<float> smagAll, smed, scol;
        int medK = 0;
        Xs rng;
        unsigned int seedV = 1;

        double centre[kBands] {}, cM[kBands] {}, mIn[kBands] {}, pIn[kBands] {}, gS[kBands] {}, tPow[kBands] {}, eqDb[kBands] {}, anSum[kBands] {};
        Bq bpIn[kBands], bpTone[kBands], eqL[kBands], eqR[kBands];
        double lvl = 1.0, fill = 1.0, cDuck = 0.1, cUp = 0.1, fDecay = 0.9999, tilt = 0.0, widthV = 1.0, cW = 0.0, sW = 1.0, grainS = 3.0;
        double gAll = 0.0, gAllPrev = 0.0, gAllStep = 0.0, toneMeter = 0.0;
        float steady = 1.0f;
        Reader rd[2];

        // learning / auto learn / analysis
        int learnPos = 0, autoLen = 0, frameFill = 0, nextPublish = 0, anPos = 0, anN = 0, anFrameN = 0;
        double learnPeak = 0.0, frameP = 0.0, floorDb = 0.0, anFrameP = 0.0;
        bool prevFloorLike = false, lastAppended = false, haveFloor = false, frameCur = false;
        std::vector<float> fbuf, frameDb;
    };
}
