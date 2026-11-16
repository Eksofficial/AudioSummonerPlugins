#pragma once

// Ring-song DSP: a whispering choir grown from your voice. No pitch tracking.
//
//   Listen  - the mid signal goes through 16 band-pass filters (120 Hz to 7.5 kHz, log
//             spaced); each band's envelope is read 500 times a second and kept for
//             half a second. That is all the choir ever knows of you: the shape of the
//             sound in time and across the spectrum, never its pitch.
//   Voices  - each of up to 8 voices reads that history a little late (Stagger), moves
//             it across the bands (a formant shift of up to +-0.5 octave x Tongue),
//             blurs neighbouring bands (Tongue), lets it fall slowly (Swell) and wobbles
//             it with a slow mumble. The result is a gain for each of the 16 bands.
//   Carrier - each voice has its own: white noise (breath) mixed with a pulse train at a
//             fixed note of its own (Chant): fifths and octaves of Pitch, drifting a
//             little. Power-complementary, so Chant does not change the level.
//   Voice   - the gains times the carriers are summed per band and channel, then each
//             band passes the same band-pass filter again (so the carrier takes the
//             voice's spectral shape). Equal-power pans (Spread).
//   Output  - dry x Dry + choir x Choir (stepped back by Duck while you speak), Output,
//             a look-ahead limiter at the Ceiling. Latency: the limiter's 1.5 ms.
// The traits of the voices (delay, shift, pan, note, mumble) come from the seed
// (regenerate), so Lock Randomness and re-roll work as in the other plugins.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "RingSongParams.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace rsg
{
    constexpr int kBands = 16, kMaxVoices = 8, kHist = 512;
    constexpr double kLoHz = 120.0, kHiHz = 7500.0, kQ = 3.5;
    constexpr double kCal = 0.76;   // set from tests/t_rsg.cpp: choir power = input power at Choir 0 dB

    class Dsp
    {
    public:
        struct View
        {
            std::array<float, kMaxVoices> voice {};   // 0..1: how loudly each voice is whispering now
            std::array<float, kMaxVoices> pan {};     // -1 left .. 1 right (after Spread)
            float choir = 0;                          // 0..1
            float dry = 0;                            // 0..1
            int   voices = 5;
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            D = std::max (8, (int) std::lround (sr / 500.0));
            for (int k = 0; k < kBands; ++k)
            {
                fc[(size_t) k] = kLoHz * std::pow (kHiHz / kLoHz, (double) k / (kBands - 1));
                nrm[(size_t) k] = std::sqrt (kQ * sr / (sk::pi * fc[(size_t) k]));
                for (auto& b : ana) b[(size_t) k].bandpass (sr, fc[(size_t) k], kQ);
                for (auto& b : syn) b[(size_t) k].bandpass (sr, fc[(size_t) k], kQ);
                env[(size_t) k].set (sr, 0.004, 0.025);
            }
            dryEnv.set (sr, 0.005, 0.2);
            limiter.prepare (sr);
            cOut = sk::timeCoef (0.010, sr);
            dirty = true;
            regenerate (seedV);
            reset();
        }

        void reset()
        {
            for (auto& b : ana) for (auto& f : b) f.reset();
            for (auto& b : syn) for (auto& f : b) f.reset();
            for (auto& e : env) e.v = 0.0;
            dryEnv.v = 0.0;
            for (auto& h : hist) h.fill (0.0);
            wf = 0; frameCount = 0;
            for (auto& v : vs) { v.s.fill (0.0); v.cur.fill (0.0); v.step.fill (0.0); v.amp = 0.0; v.phase = 0.0; v.level = 0.0; }
            limiter.reset();
            outG = tOut; cgCur = cgTarget = 1.0; viewChoir = viewDry = 0.0;
        }

        int getLatencySamples() const { return limiter.latency(); }
        int maxLatencySamples() const { return limiter.latency(); }
        void setOutput (sk::OutMode, double) {}
        void command (int) {}

        // the choir's traits from the seed
        void regenerate (unsigned int seed)
        {
            seedV = seed;
            sk::Rng r; r.seed (seed * 2654435761u + 17u);
            static const double ratios[kMaxVoices] = { 1.0, 1.5, 0.5, 2.0, 1.25, 0.75, 1.3333, 3.0 };
            const int rot = r.below (kMaxVoices);
            for (int v = 0; v < kMaxVoices; ++v)
            {
                auto& t = vs[(size_t) v];
                t.delayFrac = 0.12 + 0.88 * ((v * 0.6180339 + r.uni() * 0.3) - std::floor (v * 0.6180339 + r.uni() * 0.3));
                t.shiftU = r.bip();
                t.panU = (v % 2 ? 1.0 : -1.0) * (0.25 + 0.75 * r.uni());
                t.ratio = ratios[(v + rot) % kMaxVoices] * std::pow (2.0, r.bip() * 8.0 / 1200.0);
                t.vibRate = 0.2 + 0.5 * r.uni(); t.vibDepth = 0.004 + 0.008 * r.uni(); t.vibPh = r.uni() * 6.2832;
                t.mumRate = 0.35 + 1.1 * r.uni(); t.mumPh = r.uni() * 6.2832;
                t.relF = 0.7 + 0.7 * r.uni();
                t.noise.seed (seed + 977u * (unsigned) (v + 1));
            }
            dirty = true;
        }

        //======================================================================
        void setParams (const float* p)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (p[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = p[i]; }
            if (! changed && ! dirty) return;
            dirty = false;
            nVoices = std::max (1, std::min (kMaxVoices, (int) std::lround (p[pChorus])));
            chant = p[pChant] * 0.01;
            pitch = p[pPitch];
            tongue = p[pTongue] * 0.01;
            swell = p[pSwell] * 0.01;
            stagger = p[pStagger] * 0.01;
            choirLin = sk::dbToLin (p[pChoir]);
            duck = p[pDuck] * 0.01;
            spread = p[pSpread] * 0.01;
            dryAmt = p[pDry] * 0.01;
            tOut = sk::dbToLin (p[pOutput]);
            limiter.setCeiling (sk::dbToLin (p[pCeiling]));
            for (int v = 0; v < kMaxVoices; ++v)
            {
                const double th = (vs[(size_t) v].panU * spread) * 0.25 * sk::pi + 0.25 * sk::pi;
                vs[(size_t) v].pl = std::cos (th); vs[(size_t) v].pr = std::sin (th);
            }
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            const double mid = 0.5 * (inL + inR);

            // listen
            for (int k = 0; k < kBands; ++k)
                env[(size_t) k].process (ana[0][(size_t) k].process (mid));
            dryEnv.process (mid);
            if (++frameCount >= D) { frameCount = 0; controlFrame(); }

            // the carriers and their gains, summed per band and channel
            std::array<double, kBands> exL {}, exR {};
            for (int v = 0; v < nVoices || vs[(size_t) v].amp > 1.0e-4; ++v)
            {
                if (v >= kMaxVoices) break;
                auto& t = vs[(size_t) v];
                const double f0 = pitch * t.ratio * (1.0 + t.vibDepth * std::sin (t.vibPh + t.vibT));
                t.vibT += sk::twoPi * t.vibRate / sr;
                const double inc = f0 / sr;
                t.phase += inc;
                double pulse = 0.0;
                if (t.phase >= 1.0) { t.phase -= 1.0; pulse = std::sqrt (1.0 / inc); }
                const double nz = t.noise.bip() * 1.7320508;   // unit variance
                const double c = std::sqrt (1.0 - chant) * nz + std::sqrt (chant) * pulse;
                for (int k = 0; k < kBands; ++k)
                {
                    t.cur[(size_t) k] += t.step[(size_t) k];
                    const double g = t.cur[(size_t) k] * c;
                    exL[(size_t) k] += g * t.pl;
                    exR[(size_t) k] += g * t.pr;
                }
            }
            double cl = 0.0, cr = 0.0;
            for (int k = 0; k < kBands; ++k)
            {
                cl += syn[0][(size_t) k].process (exL[(size_t) k]);
                cr += syn[1][(size_t) k].process (exR[(size_t) k]);
            }

            cgCur += (cgTarget - cgCur) * 0.002;
            outG += (tOut - outG) * (1.0 - cOut);
            double io[2] = { (inL * dryAmt + cl * cgCur * choirLin * kCal) * outG,
                             (inR * dryAmt + cr * cgCur * choirLin * kCal) * outG };
            limiter.process (io, 2);
            out[0] = io[0]; out[1] = io[1];
            for (int i = 2; i < sk::MaxOut; ++i) out[i] = 0.0;
            viewChoir += (std::min (1.0, std::sqrt (cl * cl + cr * cr) * 3.0) - viewChoir) * 0.0005;
        }

        void fillView (View& vw) const
        {
            for (int v = 0; v < kMaxVoices; ++v) vw.voice[(size_t) v] = (float) std::min (1.0, vs[(size_t) v].level * vs[(size_t) v].amp);
            for (int v = 0; v < kMaxVoices; ++v) vw.pan[(size_t) v] = (float) (vs[(size_t) v].panU * spread);
            vw.choir = (float) viewChoir;
            vw.dry = (float) viewDry;
            vw.voices = nVoices;
        }

    private:
        struct Voice
        {
            std::array<double, kBands> s {}, cur {}, step {};   // smoothed envelope, gain now, gain step per sample
            double amp = 0.0, phase = 0.0, level = 0.0, vibT = 0.0;
            double delayFrac = 0.5, shiftU = 0.0, panU = 0.0, ratio = 1.0, vibRate = 0.3, vibDepth = 0.006, vibPh = 0.0;
            double mumRate = 0.7, mumPh = 0.0, relF = 1.0, pl = 0.7071, pr = 0.7071;
            sk::Rng noise;
        };

        // every 2 ms: read the history, shape it for each voice, set the gain ramps
        void controlFrame()
        {
            // the band envelopes now go into the history (a floor keeps hiss from becoming a choir)
            auto& h = hist[(size_t) (wf & (kHist - 1))];
            for (int k = 0; k < kBands; ++k) h[(size_t) k] = std::max (0.0, env[(size_t) k].v * 1.25 - 0.0004);
            ++wf; tFrame += 1.0 / 500.0;

            const double dt = (double) D / sr;
            const double bandsPerOct = (kBands - 1) / std::log2 (kHiHz / kLoHz);
            const double perVoice = 1.0 / std::sqrt ((double) nVoices);
            for (int v = 0; v < kMaxVoices; ++v)
            {
                auto& t = vs[(size_t) v];
                t.amp += ((v < nVoices ? 1.0 : 0.0) - t.amp) * 0.04;
                const double dFrames = stagger * t.delayFrac * 250.0;
                const int di = (int) dFrames; const double fr = dFrames - di;
                const auto& a = hist[(size_t) ((wf - 1 - di) & (kHist - 1))];
                const auto& b = hist[(size_t) ((wf - 2 - di) & (kHist - 1))];
                std::array<double, kBands> e0;
                for (int k = 0; k < kBands; ++k) e0[(size_t) k] = a[(size_t) k] * (1.0 - fr) + b[(size_t) k] * fr;

                // move it across the bands, then blur
                const double shiftBands = t.shiftU * tongue * 0.5 * bandsPerOct;
                std::array<double, kBands> e1;
                for (int j = 0; j < kBands; ++j)
                {
                    const double pos = j - shiftBands;
                    const int i0 = (int) std::floor (pos); const double f = pos - i0;
                    const double x0 = (i0 >= 0 && i0 < kBands) ? e0[(size_t) i0] : 0.0;
                    const double x1 = (i0 + 1 >= 0 && i0 + 1 < kBands) ? e0[(size_t) (i0 + 1)] : 0.0;
                    e1[(size_t) j] = x0 * (1.0 - f) + x1 * f;
                }
                const double bl = 0.6 * tongue;
                const double mumD = 0.3 + 0.35 * tongue;
                const double mum = 1.0 - mumD + mumD * (0.5 + 0.5 * std::sin (t.mumPh + sk::twoPi * t.mumRate * tFrame));
                const double aCoef = 1.0 - std::exp (-dt / (0.012 * (0.8 + 0.5 * t.relF)));
                const double rCoef = 1.0 - std::exp (-dt / (0.04 + 2.5 * swell * swell * t.relF));
                double lev = 0.0;
                for (int j = 0; j < kBands; ++j)
                {
                    const double l = e1[(size_t) std::max (0, j - 1)], r = e1[(size_t) std::min (kBands - 1, j + 1)];
                    const double e = (1.0 - bl) * e1[(size_t) j] + bl * 0.5 * (l + r);
                    t.s[(size_t) j] += (e - t.s[(size_t) j]) * (e > t.s[(size_t) j] ? aCoef : rCoef);
                    lev += t.s[(size_t) j] * t.s[(size_t) j];
                    const double target = t.s[(size_t) j] * nrm[(size_t) j] * mum * t.amp * perVoice;
                    t.step[(size_t) j] = (target - t.cur[(size_t) j]) / (double) D;
                }
                t.level += (std::min (1.0, std::sqrt (lev) * 4.0) - t.level) * 0.3;
            }

            // Duck: the choir steps back while you speak
            const double dryDb = 20.0 * std::log10 (dryEnv.v + 1.0e-6);
            const double speak = std::min (1.0, std::max (0.0, (dryDb + 55.0) / 25.0));
            cgTarget = 1.0 - duck * speak;
            viewDry += (speak - viewDry) * 0.2;
        }

        double sr = 48000.0;
        int D = 96, frameCount = 0, nVoices = 5;
        long long wf = 0;
        double tFrame = 0.0;
        std::array<double, kBands> fc {}, nrm {};
        std::array<std::array<sk::Biquad, kBands>, 2> ana {}, syn {};
        std::array<sk::Env, kBands> env;
        sk::Env dryEnv;
        std::array<std::array<double, kBands>, kHist> hist {};
        std::array<Voice, kMaxVoices> vs;
        sk::Limiter limiter;
        unsigned int seedV = 20240917u;
        bool dirty = true;
        double chant = 0.35, pitch = 110.0, tongue = 0.55, swell = 0.4, stagger = 0.5, choirLin = 0.5, duck = 0.35, spread = 0.7, dryAmt = 1.0;
        double tOut = 1.0, outG = 1.0, cOut = 0.99, cgCur = 1.0, cgTarget = 1.0, viewChoir = 0.0, viewDry = 0.0;
        std::array<float, kNumParams> last {};
    };
}
