#pragma once

// Dwindling DSP (plain C++): a signal or a machine losing power. It only damages the sound it is given.
//
//   Severity  - 0 healthy .. 1 dead: the larger of (1 - Health) and the Course (a run over Length: steady, slow then sudden,
//               intermittent, sudden death), kept above a floor of Scar x the worst it has been (REPAIR lowers the floor
//               by what is not scarred). Smoothed over 20 ms.
//   Radio     - Device (a band, a cavity resonance), then with severity: the band closes in (Dullness), a lower sample rate and
//               fewer bits (Grit), lost packets (Dropouts: silence, a repeated scrap, a scramble), static and crackle (Noise),
//               the battery sagging (Sag: the pitch droops, up to 3 semitones).
//   Machine   - transparent at full health; with severity: highs lost (Dullness), harmonics and a loose rattle (Grit), misfires
//               (Dropouts: the sound stutters and dips, a scrap of it repeating), electrical crackle and a flickering hum (Noise),
//               a falling speed (Sag, up to 7 semitones).
//   Flatline  - above severity 0.97 the sound spins down (two octaves in 1.2 s, the highs closing) and goes silent.
//   Pitch     - through Aether's engine (Live quality), which also carries the latency (1024 samples at 48 kHz + the limiter), the
//               same at any setting. Same seed, same dropouts and crackles.
// No allocation in process().

#include "SkDsp.h"
#include "SkCapture.h"
#include "SkSpatial.h"
#include "DwindlingParams.h"
#include "../../../alternative/Aether/Source/AetherEngine.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace bro
{
    class Dsp
    {
    public:
        static constexpr int SLOTS = 1;
        static constexpr double kMaxSeconds = 10.0;

        struct View
        {
            float severity = 0, health = 1, run = 0, floorSev = 0, death = 0;
            bool running = false, ended = false, dropping = false, armed = false, recording = false;
            int captures = 0, memVersion = 0, drops = 0;
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            cap = (int) (kMaxSeconds * sr);
            mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
            mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            capture.prepare (sr, 6.0);
            eng.prepare (sr);
            { aether::Params p; p.quality = 0; p.tonalityHz = 20000.0f; p.link = true; eng.set (p); }
            aeLat = eng.latency();
            dryL.assign ((size_t) aeLat, 0.0); dryR.assign ((size_t) aeLat, 0.0);
            histN = 1; while (histN < (int) (0.4 * sr)) histN <<= 1;
            histL.assign ((size_t) histN, 0.0f); histR.assign ((size_t) histN, 0.0f);
            combN = (int) (0.006 * sr) + 8;
            for (auto& c : comb) c.assign ((size_t) combN, 0.0);
            limiter.prepare (sr);
            cOut = sk::timeCoef (0.010, sr);
            last.fill (-1.0e9f);
            dirty = true;
            reset();
        }

        void reset()
        {
            std::fill (dryL.begin(), dryL.end(), 0.0); std::fill (dryR.begin(), dryR.end(), 0.0);
            std::fill (histL.begin(), histL.end(), 0.0f); std::fill (histR.begin(), histR.end(), 0.0f);
            for (auto& c : comb) std::fill (c.begin(), c.end(), 0.0);
            for (auto& ch : bq) for (auto& b : ch) b.reset();
            eng.reset(); limiter.reset(); capture.reset();
            wp = 0; dp = 0; combW = 0; tick = 0; outG = tOut;
            dropLeft = 0; dropType = 0; crackleL = crackleR = 0.0; noiseL = noiseR = 0.0; holdCount = 0; hold = 1.0; holdFrac = 0.0;
            bitSrcL = bitSrcR = 0.0; surge = 0.0;
            for (int i = 0; i < 3; ++i) pinkL[i] = pinkR[i] = 0.0;
            humPh = humSlow = buzzPh = sawL = whinePh = sparkEnv = rattlePh = rLp = windPh = windLpL = windLpR = 0.0;
            repairNow (true);
            rng = hash ((uint32_t) prm[pSeed] * 2654435761u + 5u);
        }

        void repairNow (bool all)
        {
            running = false; ended = false; runT = 0.0; deathT = 0.0;
            if (all) maxSev = 0.0; else maxSev *= prm[pScar] * 0.01;
            sevSm = 0.0; ++repairs;
        }

        int getLatencySamples() const { return aeLat + limiter.latency(); }
        int maxLatencySamples() const { return getLatencySamples(); }
        void setOutput (sk::OutMode, double) {}
        void regenerate (unsigned int) {}
        void command (int c)
        {
            if (c == cmdArm) capture.toggle();
            else if (c == cmdRun) { if (prm[pCourse] > 0.5f) { running = true; ended = false; runT = 0.0; } }
            else if (c == cmdRepair) repairNow (false);
        }
        void setTransport (double, double, bool playing)
        {
            if (playing && ! wasPlaying && prm[pRunOnPlay] > 0.5f) { repairNow (true); command (cmdRun); }
            wasPlaying = playing;
        }

        // ---- the sound the exports are made from (saved with the session) ----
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

        //======================================================================
        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;
            dirty = false;
            if (v[pSeed] != prm[pSeed]) rng = hash ((uint32_t) v[pSeed] * 2654435761u + 5u);
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = v[i];
            radio = v[pMode] < 0.5f;
            mix = v[pMix] * 0.01;
            tOut = sk::dbToLin (v[pOutput]);
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));
            tick = 0;
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            if ((capture.armed || capture.recording) && capture.process (0.5 * (inL + inR), captureAllowed, mAudio.data(), mMeta.data(), cap))
                ++memVersion;
            const double dl = dryL[(size_t) dp], dr = dryR[(size_t) dp];
            dryL[(size_t) dp] = inL; dryR[(size_t) dp] = inR;
            if (++dp >= aeLat) dp = 0;

            if (--tick <= 0) { tick = kTick; control(); }
            sevSm += (sevT - sevSm) * 0.003;

            float eL, eR;
            eng.process ((float) inL, (float) inR, eL, eR);
            double l = eL, r = eR;

            // the tone: the device and the closing band
            if (toneOn) { for (int k = 0; k < nBq; ++k) { l = bq[0][(size_t) k].process (l); r = bq[1][(size_t) k].process (r); } }

            // grit
            if (radio)
            {
                if (holdFrac > 0.0 || bitsOn)
                {   // a lower sample rate and fewer bits
                    holdCount += 1.0;
                    if (holdCount >= hold) { holdCount -= hold; bitSrcL = l; bitSrcR = r; if (bitsOn) { bitSrcL = std::round (bitSrcL * levels) / levels; bitSrcR = std::round (bitSrcR * levels) / levels; } }
                    l = bitSrcL; r = bitSrcR;
                }
            }
            else if (gritAmt > 0.001)
            {
                const double dr_ = 1.0 + 6.0 * gritAmt;
                l = std::tanh (dr_ * l) / std::tanh (dr_); r = std::tanh (dr_ * r) / std::tanh (dr_);
                const double x = 0.5 * (l + r); double y = 0.0;
                for (int k = 0; k < 3; ++k)
                {
                    auto& c = comb[(size_t) k];
                    const int rp = (combW - combD[(size_t) k] + combN) % combN;
                    const double fb = std::tanh (1.4 * c[(size_t) rp]) / 1.4;
                    c[(size_t) combW] = bq[0][7].process (x) + 0.3 * fb; y += fb;
                }
                if (++combW >= combN) combW = 0;
                l += gritAmt * 0.35 * y; r += gritAmt * 0.35 * y;
            }

            // what it said a moment ago, for the dropouts
            const size_t m = (size_t) (histN - 1);
            histL[(size_t) wp & m] = (float) l; histR[(size_t) wp & m] = (float) r;

            // dropouts: lost packets (a radio) or misfires (a machine)
            if (dropLeft > 0)
            {
                --dropLeft;
                const double fade = std::min (1.0, std::min ((double) (dropLen - dropLeft), (double) dropLeft) / (0.003 * sr));
                if (radio)
                {
                    if (dropType == 0) { l *= 1.0 - fade; r *= 1.0 - fade; }
                    else if (dropType == 1)
                    {   // a scrap of what it just said, over and over
                        const int idx = (int) (((int64_t) wp - (int64_t) (0.05 * sr) + (int64_t) ((dropLen - dropLeft) % (int) (0.045 * sr))) & (int64_t) m);
                        l += fade * (histL[(size_t) idx] - l); r += fade * (histR[(size_t) idx] - r);
                    }
                    else
                    {   // a scramble: it is read backwards from a place a little back
                        const int back = (int) (0.02 * sr) + garbleOff + (int) ((dropLen - dropLeft) % (int) (0.06 * sr));
                        const int idx = (int) (((int64_t) wp - (int64_t) back) & (int64_t) m);
                        l += fade * (histL[(size_t) idx] - l); r += fade * (histR[(size_t) idx] - r);
                    }
                }
                else
                {
                    if (dropType == 0) { const double g = 1.0 - 0.9 * fade; l *= g; r *= g; }
                    else
                    {
                        const int idx = (int) (((int64_t) wp - (int64_t) (0.04 * sr) + (int64_t) ((dropLen - dropLeft) % (int) (0.035 * sr))) & (int64_t) m);
                        l += fade * (histL[(size_t) idx] - l); r += fade * (histR[(size_t) idx] - r);
                    }
                }
                if (dropLeft == 0) dropping = false;
            }
            else if (dropRate > 0.0 && rnd() < dropRate / sr) startDrop();
            ++wp;

            // noise: static and crackle (a radio), crackle and a flickering hum (a machine)
            if (noiseAmt > 0.0005)
            {
                if (rnd() < crackleRate / sr) { crackleL = (rnd() * 2.0 - 1.0) * 0.8; crackleR = (rnd() * 2.0 - 1.0) * 0.8; }
                crackleL *= 0.9; crackleR *= 0.9;
                const int nType = (int) std::lround (prm[pNoiseType]);
                if (nType > 0 && nType <= 9)
                {
                    // 1.1.0: a chosen noise (the same loudness law as Auto: noiseAmt rises as health falls; a machine has its own, lower scale)
                    double nl = 0.0, nr = 0.0;
                    const double w0 = rnd() * 2.0 - 1.0, w1 = rnd() * 2.0 - 1.0;
                    constexpr double tp = 6.283185307179586;
                    switch (nType)
                    {
                        case 1: noiseL += 0.5 * (w0 - noiseL); noiseR += 0.5 * (w1 - noiseR); nl = noiseL * 0.8 + crackleL * 0.6; nr = noiseR * 0.8 + crackleR * 0.6; break;      // static
                        case 2:   // pink hiss (Paul Kellet's filter)
                            pinkL[0] = 0.99765 * pinkL[0] + w0 * 0.0990460; pinkL[1] = 0.96300 * pinkL[1] + w0 * 0.2965164; pinkL[2] = 0.57000 * pinkL[2] + w0 * 1.0526913;
                            pinkR[0] = 0.99765 * pinkR[0] + w1 * 0.0990460; pinkR[1] = 0.96300 * pinkR[1] + w1 * 0.2965164; pinkR[2] = 0.57000 * pinkR[2] + w1 * 1.0526913;
                            nl = 0.35 * (pinkL[0] + pinkL[1] + pinkL[2] + w0 * 0.1848); nr = 0.35 * (pinkR[0] + pinkR[1] + pinkR[2] + w1 * 0.1848); break;
                        case 3:   // mains hum: 50 Hz and its harmonics, drifting a little
                            humPh += tp * (50.0 + 0.4 * std::sin (0.7 * humSlow)) / sr; if (humPh > tp) humPh -= tp; humSlow += tp * 0.1 / sr;
                            nl = nr = 0.55 * (std::sin (humPh) + 0.5 * std::sin (2.0 * humPh) + 0.33 * std::sin (3.0 * humPh) + 0.2 * std::sin (5.0 * humPh)); break;
                        case 4:   // buzz: a 100 Hz saw, softened, swelling
                            buzzPh += 100.0 / sr; if (buzzPh >= 1.0) buzzPh -= 1.0;
                            sawL += 0.2 * ((2.0 * buzzPh - 1.0) - sawL);
                            nl = nr = 0.9 * sawL * (0.7 + 0.3 * std::sin (2.0 * buzzPh * 3.14159265 + 0.4 * humSlow)); humSlow += tp * 0.3 / sr; break;
                        case 5: nl = crackleL * 1.8; nr = crackleR * 1.8; break;   // only pops
                        case 6:   // whine: a squeal that climbs as it fails
                            whinePh += tp * (1500.0 + 2600.0 * sevSm + 120.0 * std::sin (0.9 * humSlow)) / sr; if (whinePh > tp) whinePh -= tp; humSlow += tp * 0.5 / sr;
                            nl = nr = 0.5 * std::sin (whinePh); break;
                        case 7:   // sparks: short bursts of bright noise
                            if (rnd() < (0.6 + 0.5 * crackleRate) / sr) sparkEnv = 0.6 + 0.4 * rnd();
                            sparkEnv *= 0.9985; nl = w0 * sparkEnv * 1.4; nr = w1 * sparkEnv * 1.4; break;
                        case 8:   // rattle: low chatter at about 24 Hz
                            rattlePh += 24.0 * (1.0 + 0.3 * std::sin (0.8 * humSlow)) / sr; if (rattlePh >= 1.0) rattlePh -= 1.0; humSlow += tp * 0.2 / sr;
                            rLp += 0.06 * (w0 - rLp); nl = nr = 2.2 * rLp * std::max (0.0, std::sin (tp * rattlePh)); break;
                        default:  // wind: a slow gusting hiss
                            windPh += 0.27 / sr; if (windPh >= 1.0) windPh -= 1.0; windLpL += 0.03 * (w0 - windLpL); windLpR += 0.03 * (w1 - windLpR);
                            nl = 2.0 * windLpL * (0.55 + 0.45 * std::sin (tp * windPh)); nr = 2.0 * windLpR * (0.55 + 0.45 * std::sin (tp * windPh + 0.9)); break;
                    }
                    const double k = noiseAmt * (radio ? 1.0 : 0.35);
                    l += k * nl; r += k * nr;
                }
                else if (radio)
                {
                    noiseL += 0.5 * ((rnd() * 2.0 - 1.0) - noiseL); noiseR += 0.5 * ((rnd() * 2.0 - 1.0) - noiseR);
                    l += noiseAmt * (noiseL * 0.8 + crackleL * 0.6); r += noiseAmt * (noiseR * 0.8 + crackleR * 0.6);
                }
                else
                {
                    hum += 2.0 * 3.14159265358979 * 100.0 / sr; if (hum > 6.2831853) hum -= 6.2831853;
                    const double g = 1.0 - 0.5 * noiseAmt * 4.0 * (0.5 + 0.5 * std::sin (hum + 2.0 * std::sin (0.5 * hum)));
                    l = l * g + 0.5 * noiseAmt * crackleL; r = r * g + 0.5 * noiseAmt * crackleR;
                }
            }
            // surges (a machine)
            if (! radio && surgeRate > 0.0)
            {
                if (rnd() < surgeRate / sr) surge = 0.4 + 0.5 * rnd();
                surge *= 0.9993; l *= 1.0 + surge; r *= 1.0 + surge;
            }

            // the end
            l *= deathGain; r *= deathGain;

            const double zl = (1.0 - mix) * dl + mix * l, zr = (1.0 - mix) * dr + mix * r;
            outG += (tOut - outG) * (1.0 - cOut);
            double io[2] = { zl * outG, zr * outG };
            limiter.process (io, 2);
            out[0] = std::isfinite (io[0]) ? io[0] : 0.0; out[1] = std::isfinite (io[1]) ? io[1] : 0.0;
            for (int i = 2; i < sk::MaxOut; ++i) out[i] = 0.0;
        }

        void fillView (View& vw) const
        {
            vw.severity = (float) sevSm; vw.health = (float) (1.0 - sevSm); vw.run = running || ended ? (float) std::min (1.0, runT / std::max (1.0, (double) prm[pLength])) : 0.0f;
            vw.floorSev = (float) (prm[pScar] * 0.01 * maxSev); vw.death = (float) std::min (1.0, deathT / 1.6);
            vw.running = running; vw.ended = ended; vw.dropping = dropping; vw.drops = drops;
            vw.armed = capture.armed; vw.recording = capture.recording;
            vw.captures = capture.captures; vw.memVersion = memVersion;
        }

        // the severity a Course asks for at u (0..1 of its Length)
        static double course (int c, double u)
        {
            u = std::clamp (u, 0.0, 1.0);
            switch (c)
            {
                case 1: return u;
                case 2: return 0.25 * u + 0.75 * std::pow (u, 6.0);
                case 3: { const double base = std::pow (u, 0.85), wob = 0.5 + 0.5 * std::sin (2.0 * 3.14159265358979 * 4.0 * u - 1.2); return u > 0.95 ? 1.0 : std::clamp (base * (0.45 + 0.55 * wob), 0.0, 0.97); }
                case 4: return u < 0.8 ? 0.06 * u / 0.8 : 1.0;
                default: return 0.0;
            }
        }

    private:
        static constexpr int kTick = 64;
        static uint32_t hash (uint32_t x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return x; }
        double rnd() { rng = rng * 1664525u + 1013904223u; return (double) (rng >> 8) * (1.0 / 16777216.0); }

        void startDrop()
        {
            ++drops; dropping = true;
            const double r = rnd();
            dropLen = (int) ((0.02 + 0.10 * rnd() * (0.4 + sevSm)) * sr * (radio ? 1.0 : 1.4));
            dropLeft = dropLen;
            if (radio) dropType = r < 0.4 ? 0 : (r < 0.7 ? 1 : 2); else dropType = r < 0.6 ? 0 : 1;
            garbleOff = (int) (rnd() * 0.15 * sr);
        }

        // every 64 samples: severity, and everything that follows it
        void control()
        {
            const double dt = (double) kTick / sr;
            const int cs = std::clamp ((int) std::lround (prm[pCourse]), 0, 4);
            if (running)
            {
                runT += dt;
                if (runT >= prm[pLength]) { running = false; ended = true; runT = prm[pLength]; }
            }
            const double u = runT / std::max (1.0, (double) prm[pLength]);
            const double courseS = (running || ended) ? course (cs, ended ? 1.0 : u) : 0.0;
            const double s0 = std::max (1.0 - prm[pHealth] * 0.01, courseS);
            maxSev = std::max (maxSev, s0);
            sevT = std::max (s0, prm[pScar] * 0.01 * maxSev);
            const double s = sevSm;

            // the end
            if (prm[pFlat] > 0.5f && s > 0.97) deathT += dt; else if (s < 0.9) deathT = 0.0;
            deathGain = deathT <= 0.9 ? 1.0 : std::max (0.0, 1.0 - (deathT - 0.9) / 0.7);
            const double deathSemis = -24.0 * std::min (1.0, deathT / 1.2);

            // the pitch: a sagging battery, a falling speed, the spin-down
            const double sag = prm[pSag] * 0.01, dull = prm[pDull] * 0.01;
            const double semis = std::max (-24.0, -sag * (radio ? 3.0 : 7.0) * std::pow (s, 1.6) + deathSemis);
            aether::Params p;
            p.semitones = (float) semis; p.quality = 0; p.tonalityHz = 20000.0f; p.transient = 0.5f; p.link = true;
            p.mix = std::abs (semis) > 0.02 ? 1.0f : 0.0f;
            eng.set (p);

            // the tone
            const double closing = std::min (1.0, s * dull * 1.15);
            int k = 0; toneOn = false;
            const double deathClose = std::min (1.0, deathT / 1.2);
            if (radio)
            {
                static const double hp0[4] = { 320, 400, 450, 150 }, lp0[4] = { 3400, 4200, 2800, 6500 }, pkHz[4] = { 1800, 900, 1400, 2500 }, pkDb[4] = { 4, 7, 5, 1.5 };
                const int d = std::clamp ((int) std::lround (prm[pDevice]), 0, 3);
                const double hp = hp0[d] * std::pow (2.4, closing), lp = std::max (350.0, lp0[d] * std::pow (0.38, closing)) * std::pow (0.04, deathClose);
                for (int ch = 0; ch < 2; ++ch)
                {
                    bq[(size_t) ch][0].highpass (sr, hp, 0.7071); bq[(size_t) ch][1].highpass (sr, hp, 0.7071);
                    bq[(size_t) ch][2].lowpass (sr, lp, 0.7071); bq[(size_t) ch][3].lowpass (sr, lp, 0.7071);
                    bq[(size_t) ch][4].peaking (sr, pkHz[d], 1.1, pkDb[d]);
                }
                nBq = 5; toneOn = true;
                // grit
                const double grit = prm[pGrit] * 0.01 * s;
                hold = 1.0 + 11.0 * grit; holdFrac = grit > 0.02 ? 1.0 : 0.0;
                const int bits = (int) std::lround (16.0 - 12.0 * grit);
                bitsOn = grit > 0.02; levels = std::pow (2.0, (double) bits - 1.0);
                // noise and dropouts
                noiseAmt = prm[pNoise] * 0.01 * s > 0.002 ? sk::dbToLin (-66.0 + 48.0 * s * prm[pNoise] * 0.01) : 0.0;
                crackleRate = (2.0 + 60.0 * s) * prm[pNoise] * 0.01;
                dropRate = s > 0.05 ? 0.2 + 7.0 * s * prm[pDrop] * 0.01 : 0.0;
            }
            else
            {
                const double lp = 16000.0 * std::pow (2200.0 / 16000.0, std::min (1.0, closing * 1.1)) * std::pow (0.03, deathClose);
                for (int ch = 0; ch < 2; ++ch) { bq[(size_t) ch][0].lowpass (sr, lp, 0.7071); bq[(size_t) ch][1].lowpass (sr, lp, 0.7071); bq[(size_t) ch][7].bandpass (sr, 2200.0, 1.2); }
                nBq = 2; toneOn = lp < 15500.0;
                gritAmt = prm[pGrit] * 0.01 * s;
                noiseAmt = prm[pNoise] * 0.01 * s * 0.25;
                crackleRate = 3.0 + 40.0 * s * prm[pNoise] * 0.01;
                dropRate = s > 0.05 ? 0.15 + 6.0 * s * prm[pDrop] * 0.01 : 0.0;
                surgeRate = s > 0.1 ? 0.4 + 2.0 * s * prm[pNoise] * 0.01 : 0.0;
            }
            if (! radio && holdFrac > 0.0) holdFrac = 0.0;
        }

        // ------------------------------------------------------------------------------------------------------
        double sr = 48000.0;
        std::array<float, kNumParams> prm {}, last {};
        bool dirty = true, radio = true, wasPlaying = false, captureAllowed = true;
        double mix = 1.0, tOut = 1.0, outG = 1.0, cOut = 0.99;
        aether::Engine eng;
        int aeLat = 1024, dp = 0, histN = 1, combN = 1, combW = 0, tick = 0;
        std::vector<double> dryL, dryR;
        std::vector<float> histL, histR;
        std::array<std::vector<double>, 3> comb;
        std::array<int, 3> combD { 31, 83, 151 };
        std::array<std::array<sk::Biquad, 8>, 2> bq;
        int nBq = 0;
        bool toneOn = false;
        sk::Limiter limiter;
        sk::Capture capture;
        std::vector<float> mAudio, mMeta;
        int memVersion = 0, cap = 480000;
        // severity
        bool running = false, ended = false;
        double runT = 0.0, maxSev = 0.0, sevSm = 0.0, sevT = 0.0, deathT = 0.0, deathGain = 1.0;
        int repairs = 0, drops = 0;
        // the damage
        uint32_t rng = 1u;
        int64_t wp = 0;
        int dropLeft = 0, dropLen = 0, dropType = 0, garbleOff = 0;
        bool dropping = false, bitsOn = false;
        double dropRate = 0.0, crackleRate = 0.0, noiseAmt = 0.0, gritAmt = 0.0, surgeRate = 0.0, surge = 0.0, hum = 0.0;
        double crackleL = 0.0, crackleR = 0.0, noiseL = 0.0, noiseR = 0.0;
        double pinkL[3] {}, pinkR[3] {}, humPh = 0.0, humSlow = 0.0, buzzPh = 0.0, sawL = 0.0, whinePh = 0.0, sparkEnv = 0.0, rattlePh = 0.0, rLp = 0.0, windPh = 0.0, windLpL = 0.0, windLpR = 0.0;
        double holdCount = 0.0, hold = 1.0, holdFrac = 0.0, levels = 32768.0, bitSrcL = 0.0, bitSrcR = 0.0;
    };
}
