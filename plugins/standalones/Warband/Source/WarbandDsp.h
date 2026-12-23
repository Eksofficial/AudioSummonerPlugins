#pragma once

// Warband DSP v2 (plain C++, no JUCE).
//
// One input becomes up to 128 army voices plus 24 "giant" and 24 "octave up"
// layer voices. Each voice has its own personality (pitch, reaction time, rank
// depth, pan, timbre, swell, grit). Voices can be gathered into dispersed bands.
// Then: distance (air absorption + occlusion), Crowd Squash (with makeup),
// Voice Size tilt, Swarm, Smear, forest absorption, Murmur (a low babble bed),
// an outdoor space (tree scatter + a feedback-delay-network tail), a ping-pong
// hillside echo, and a look-ahead limiter at the ceiling.
//
// Output: the stereo path below is the original Warband, untouched. For 5.1,
// 7.1 and binaural a second path (processSpatial) runs the same chain on a
// bus of virtual channels, with each voice placed at its own angle; Surround
// Wrap sets how far the army reaches round the listener.

#include "WarbandParams.h"
#include "WarbandRecruits.h"
#include "WarbandVelvet.h"
#include "SummonerKit/SkSpatial.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <random>
#include <vector>

namespace wb
{
    // 2.2: a velvet-noise decorrelator (Alary, Politis and Valimaki, DAFx-17): a sparse, 25 ms burst of 30 pulses (one at
    // a random place in each 0.83 ms slot), fading over about 7 ms, unit energy, so the sound keeps its level but its fine
    // timing is scrambled: two different bursts give two copies of one sound that add like separate sources. Each pulse's
    // gain is tuned flat offline, as in the optimized decorrelator (Schlecht et al., DAFx-18): about 1.2 dB of ripple from
    // 300 Hz to 8 kHz, where plain random bursts have about 5.4 dB (WarbandVelvet.h, from tools/warband_velvet.py).
    // Thirty multiply-adds a sample; no latency.
    struct Velvet
    {
        std::vector<float> buf;
        int mask = 0, w = 0, nt = 0;
        int pos[kVelvetTaps] = {};
        float g[kVelvetTaps] = {};

        void make (double sr, int index)
        {
            int size = 1;
            while (size < (int) (0.028 * sr)) size <<= 1;
            buf.assign ((size_t) size, 0.0f);
            mask = size - 1; w = 0;
            const int f = std::max (0, std::min (kVelvetFilters - 1, index));
            nt = kVelvetTaps;
            for (int m = 0; m < nt; ++m)
            {
                pos[m] = std::min (mask, (int) std::lround (kVelvetT[f][m] * sr));
                g[m] = kVelvetG[f][m];
            }
        }
        void clear() { std::fill (buf.begin(), buf.end(), 0.0f); w = 0; }
        inline double process (double x)
        {
            buf[(size_t) w] = (float) x;
            double y = 0.0;
            for (int m = 0; m < nt; ++m) y += g[m] * buf[(size_t) ((w - pos[m]) & mask)];
            w = (w + 1) & mask;
            return y;
        }
    };

    class WarbandDsp
    {
    public:
        static constexpr int NV = 176;   // 128 army + 24 giants + 24 octave up
        static constexpr int GB = 128;   // first giant slot
        static constexpr int UB = 152;   // first octave-up slot
        static constexpr int LV = 24;    // voices per layer
        static constexpr int NS = 24;    // swarm taps
        static constexpr int NM = 10;    // murmur talkers
        static constexpr int NF = 8;     // reverb delay lines
        static constexpr int MaxBands = 8;

        struct VoiceView
        {
            float gain = 0, delayMs = 0, pan = 0, depthM = 0, level = 0;
            int kind = 0;   // 0 army, 1 deep, 2 giant, 3 octave up
            int src = -1;   // -1 your input, 0..7 the recruit it speaks with
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            BUF = nextPow2 ((int) (sr * 6.5));
            EB  = nextPow2 ((int) (sr * 1.4));
            ERB = nextPow2 ((int) (sr * 0.2));
            SB  = nextPow2 ((int) (sr * 0.25));
            FB  = nextPow2 ((int) (sr * 0.125));
            DB  = nextPow2 ((int) (sr * 0.03));
            MB  = nextPow2 ((int) (sr * 5.0));

            inBuf.assign ((size_t) BUF, 0.0);
            echoL.assign ((size_t) EB, 0.0);
            echoR.assign ((size_t) EB, 0.0);
            erBuf.assign ((size_t) ERB, 0.0);
            swBuf.assign ((size_t) SB, 0.0);
            muBuf.assign ((size_t) MB, 0.0);
            for (auto& d : fdn) d.assign ((size_t) FB, 0.0);
            for (auto& d : diff) d.assign ((size_t) DB, 0.0);
            for (auto& d : df) d.assign ((size_t) SB, 0.0);
            for (auto& d : ea) d.assign ((size_t) DB * 2, 0.0);

            initStatics();

            spatial.prepare (sr);
            limiterN.prepareBassSafe (sr);   // 8 ms look-ahead, 220 ms release, true-peak estimate
            for (int c = 0; c < sk::MaxV; ++c)
                for (int k = 0; k < 4; ++k)
                    dfV[(size_t) c][(size_t) k].init (dfLen[k + ((c & 1) ? 4 : 0)]);
            for (int c = 0; c < NBIN; ++c)
                for (int k = 0; k < 4; ++k)
                    dfB[(size_t) c][(size_t) k].init (dfLen[k + ((c & 1) ? 4 : 0)]);
            for (auto& o : binObj) o.prepare (sr);
            rbC     = std::exp (-2.0 * pi * 150.0 / sr);
            rbSC    = std::exp (-2.0 * pi * 70.0 / sr);
            rbRel   = std::exp (-1.0 / (0.05 * sr));
            rbSlowC = std::exp (-1.0 / (0.3 * sr));
            rbGC    = std::exp (-2.0 * pi * 40.0 / sr);
            placeSpatial();

            for (auto& pc : post8) { pc.bandLo.lowpass (sr, 250.0, 0.7071); pc.bandHi.highpass (sr, 4000.0, 0.7071); }
            detLo.lowpass (sr, 250.0, 0.7071); detHi.highpass (sr, 4000.0, 0.7071);
            tameEnvK = 1.0 - std::exp (-1.0 / (0.06 * sr));
            tameDown = 1.0 - std::exp (-1.0 / (0.03 * sr));
            tameUp = 1.0 - std::exp (-1.0 / (0.3 * sr));
            toneDirty = true;
            smK = 1.0 - std::exp (-1.0 / (0.020 * sr));
            smEK = 1.0 - std::exp (-1.0 / (0.120 * sr));
            gainK = 1.0 - std::exp (-1.0 / (0.0104 * sr));
            tnLoC = std::exp (-2.0 * pi * 250.0 / sr);
            tnHiC = std::exp (-2.0 * pi * 3500.0 / sr);
            duckAtkC = std::exp (-1.0 / (0.004 * sr));
            duckRefC = std::exp (-1.0 / (4.0 * sr));
            ctlN = std::max (1, (int) std::lround (16.0 * sr / 48000.0));

            // 2.0: the phrase detector, Rally and Enlist
            dtA = std::exp (-1.0 / (0.001 * sr));  dtR = std::exp (-1.0 / (0.060 * sr));
            dtFloorUp = 1.0 - std::exp (-1.0 / (5.0 * sr));
            dtHoldN = (int) (0.35 * sr);
            dtPeakC = std::exp (-1.0 / (3.0 * sr));
            rideC = std::exp (-1.0 / (0.3 * sr));  rideK = 1.0 - std::exp (-1.0 / (0.05 * sr));
            gfA = 1.0 - std::exp (-1.0 / (0.003 * sr)); gfR = 1.0 - std::exp (-1.0 / (0.25 * sr));
            rlA = std::exp (-1.0 / (0.015 * sr));  rlR = std::exp (-1.0 / (0.3 * sr));  rlRefC = std::exp (-1.0 / (30.0 * sr));
            rlK = 1.0 - std::exp (-(double) ctlN / (0.12 * sr));
            rallyGainK = 1.0 - std::exp (-1.0 / (0.12 * sr));
            xfStepK = 1.0 / (0.025 * sr);
            // one burst per voice group, the same on every channel of the group: the groups become separate people, each
            // keeping its place in the image (a burst per channel would also pull left from right and fold badly to mono)
            for (int gI = 0; gI < VG; ++gI) { vnL[gI].make (sr, gI); vnR[gI].make (sr, gI); }
            for (int gI = 0; gI < VGS; ++gI) for (int c = 0; c < sk::MaxV; ++c) vnV[gI][c].make (sr, VG + gI);
            for (int k = 0; k < NBIN; ++k) vnB[k].make (sr, VG + VGS + k);   // the binaural positions: a burst each
            enCap = (int) (12.0 * sr);
            enBuf.assign ((size_t) enCap, 0.0f);
            enPre.assign ((size_t) std::max (1, (int) (0.04 * sr)), 0.0f); enPrePos = enPreN = 0;
            bank = nullptr; rcN = 0;
            bank = nullptr; rcN = 0;
            for (int k = 0; k < kMaxRecruits; ++k) { rcRing[k] = rcRing[kMaxRecruits + k] = nullptr; rcData[k] = nullptr; rcLen[k] = 0; ghostLife[k] = 0; }

            reset();
        }

        // Everything drawn from the fixed generator (reverb, swarm and murmur phases and pans). Also run by reset(),
        // so a restart is exactly the state prepare() made.
        void initStatics()
        {
            std::mt19937 fixedRng (1234567u);
            auto r01 = [&fixedRng] { return std::uniform_real_distribution<double> (0.0, 1.0) (fixedRng); };

            // Reverb: 8 mutually prime-ish delay lines (ms) and 4 input diffusers
            const double fdnMs[NF]  = { 37.1, 43.7, 51.3, 59.9, 68.3, 77.9, 89.3, 101.9 };
            const double diffMs[4]  = { 4.7, 7.1, 11.3, 16.9 };
            for (int i = 0; i < NF; ++i)
            {
                fdnLen[i]  = fdnMs[i] * 0.001 * sr;
                fdnPh[i]   = r01();
                fdnInc[i]  = (0.07 + 0.25 * r01()) / sr;
            }
            for (int i = 0; i < 4; ++i) diffLen[i] = clampLen (diffMs[i] * 0.001 * sr, DB);

            // Swarm: 24 taps from 8 to 150 ms, each with two slow wobbles and its own pan
            for (int k = 0; k < NS; ++k)
            {
                swBase[k] = (8.0 + 142.0 * (k + r01() * 0.8) / NS) * 0.001 * sr;
                swInc1[k] = (0.15 + r01() * 0.9) / sr;
                swInc2[k] = (0.9 + r01() * 1.8) / sr;
                swPh1[k]  = r01();
                swPh2[k]  = r01();
                swDepK[k] = 0.6 + 0.8 * r01();
                const double pan = (2.0 * ((k * 0.6180339887) - std::floor (k * 0.6180339887)) - 1.0) * 0.95;
                swGL[k] = std::cos ((pan + 1.0) * pi * 0.25) * 1.41421356;
                swGR[k] = std::sin ((pan + 1.0) * pi * 0.25) * 1.41421356;
            }

            const double dfMs[8] = { 7.3, 11.9, 17.3, 23.7, 8.3, 13.1, 18.7, 25.9 };
            for (int i = 0; i < 8; ++i) dfLen[i] = clampLen (dfMs[i] * 0.001 * sr, SB);

            // Tree scatter: 12 sparse reflections between 8 and ~125 ms, alternating sides
            double ms = 8.0;
            for (int k = 0; k < 12; ++k)
            {
                erDly[k] = std::max (1, std::min ((int) std::floor (ms * 0.001 * sr), ERB - 2));
                const double g0 = 0.6 * std::exp (-ms / 60.0);
                const double ang = ((k % 2) ? (0.55 + 0.4 * r01()) : (0.05 + 0.4 * r01())) * pi * 0.5;
                erGL[k] = std::cos (ang) * g0;
                erGR[k] = std::sin (ang) * g0;
                ms = ms * 1.22 + 1.5;
            }

            // Murmur talkers: each wanders slowly through the recent past
            for (int k = 0; k < NM; ++k)
            {
                muPh[k]  = r01();
                muInc[k] = (0.025 + 0.09 * r01()) / sr;
                muOff[k] = r01();
                const double pan = -0.85 + 1.7 * (k + 0.5) / NM;
                muGL[k] = std::cos ((pan + 1.0) * pi * 0.25) * 1.41421356;
                muGR[k] = std::sin ((pan + 1.0) * pi * 0.25) * 1.41421356;
            }

            eaLen[0] = clampLen (0.0191 * sr, DB * 2);
            eaLen[1] = clampLen (0.0277 * sr, DB * 2);
        }

        double limiterGain() const { return limiterN.gainReduction(); }
        int getLatencySamples() const { return limiterN.latency(); }

        void reset()
        {
            for (auto* v : { &inBuf, &echoL, &echoR, &erBuf, &swBuf, &muBuf })
                std::fill (v->begin(), v->end(), 0.0);
            for (auto& d : fdn) std::fill (d.begin(), d.end(), 0.0);
            for (auto& d : diff) std::fill (d.begin(), d.end(), 0.0);
            for (auto& d : df) std::fill (d.begin(), d.end(), 0.0);
            for (auto& d : ea) std::fill (d.begin(), d.end(), 0.0);

            initStatics();
            rbSeed = 0x2545F491u; smSnap = true; laySnap = true; velvetSnap = true; spatial.reset(); duckEnv = duckRef = 0.0;
            wp = ewp = erW = sbp = fdnW = mbp = 0;
            diffPos.fill (0); dfPos.fill (0); fdnLp.fill (0.0);
            eaPos[0] = eaPos[1] = 0;
            echoLpL = echoLpR = ephase = rhpS = rlpS = revLpL = revLpR = 0.0;
            muLp1 = muLp2 = muHp = muEnv = 0.0;
            tlL = tlR = swD = agcEnv = agcRef = 0.0;
            fLpL = fLpR = fLp2L = fLp2R = 0.0;
            for (auto* b : { &occPkL, &occPkR, &occShL, &occShR, &occGrL, &occGrR }) b->reset();
            ctlCnt = 0; loopN = 0;
            limiterN.reset();
            resetRecruitState();
            for (auto& q : vnL) q.clear();
            for (auto& q : vnR) q.clear();
            for (auto& a : vnV) for (auto& q : a) q.clear();
            for (auto& q : vnB) q.clear();
            for (auto* b : { &preLo, &preMid, &preHi, &detLo, &detHi }) b->reset();
            for (auto& pc : post8) for (auto* b : { &pc.lo, &pc.mid, &pc.hi, &pc.bandLo, &pc.bandHi }) b->reset();
            eLo = eMid = eHi = 0.0; gLo = gHi = 1.0;
            for (auto& ch : dfV) for (auto& a : ch) a.clear();
            for (int c = 0; c < sk::MaxV; ++c) { tlV[c] = fLpV[c] = fLp2V[c] = revLpV[c] = 0.0; }
            for (auto* arr : { &occPkV, &occShV, &occGrV }) for (auto& b : *arr) b.reset();
            for (auto* arr : { &occPkB, &occShB, &occGrB }) for (auto& b : *arr) b.reset();
            for (auto& ch : dfB) for (auto& a : ch) a.clear();
            for (int c = 0; c < NBIN; ++c) { tlB[c] = fLpB[c] = fLp2B[c] = binSig[c] = 0.0; }
            for (auto& o : binObj) o.reset();
            lowSum = rbA = rbB = rbEnv = rbPrev = rbS1 = rbS2 = rbS3 = rbSlow = rbG1 = rbG2 = rbBrown = 0.0; rbFlip = 1.0;

            for (auto& v : voices)
            {
                v.gain = v.phi = v.hpS = v.z1 = v.z2 = v.lp1 = v.lp2 = v.lp3 = v.duck = 0.0;
                v.outL = v.outR = v.phiInc = v.still = v.stillT = v.tnA = v.tnB = 0.0;
                v.adOk = false; v.adx = v.adF = 0.0;
                v.babRng = v.babSeed; v.babOff = 0.0; v.babT = 0; v.babJump = false;
            }


            if (! traitsMade)
                regenerate (seed);

            snap = true;
            dirty = true;
        }

        // Re-randomizes every voice personality and the band layout (Reroll).
        void regenerate (unsigned int newSeed)
        {
            seed = newSeed;
            std::mt19937 rng (seed);
            auto r01 = [&rng] { return std::uniform_real_distribution<double> (0.0, 1.0) (rng); };

            double offs[16];
            for (double& o : offs) o = r01();

            for (int vi = 0; vi < NV; ++vi)
            {
                auto& v = voices[(size_t) vi];
                const double n1 = vi + 1;
                auto spread = [&] (int k, double step) { return frac (offs[k] + n1 * step + 0.12 * (r01() - 0.5)); };
                v.rPitch = 2.0 * spread (0, 0.6180339887) - 1.0;
                v.rPan   = 2.0 * spread (1, 0.7548776662) - 1.0;
                v.rTime  = spread (2, 0.5698402910);
                v.rDepth = spread (3, 0.4142135624);
                v.rLvl   = 2.0 * spread (4, 0.7320508076) - 1.0;
                v.rTone  = 2.0 * spread (5, 0.6457513111) - 1.0;
                v.rEqF   = spread (6, 0.3166247904);
                v.rEqG   = 2.0 * spread (7, 0.6055512755) - 1.0;
                v.rHp    = r01();
                v.rGrit  = r01();
                v.rLfo   = r01();
                v.rAm    = r01();
                v.rDeep  = spread (8, 0.3588989435);
                v.lfoPh  = r01();
                v.amPh   = r01();
                v.babSeed = (seed * 2654435761u + (unsigned) vi * 40503u + 1u) | 1u;
                v.babRng = v.babSeed;
            }

            for (int b = 0; b < MaxBands; ++b)
            {
                bandJit[b]   = r01();
                bandDepth[b] = r01();
                bandTime[b]  = r01();
                bandOrder[b] = r01();
            }

            traitsMade = true;
            dirty = true;
        }

        unsigned int getSeed() const { return seed; }

        // Output format, LFE send and Surround Wrap (0..1: front line .. all around you).
        void setOutput (sk::OutMode m, double lfe, double wrapAmount)
        {
            spatial.setLfe (lfe);
            if (m != spatial.mode() || std::abs (wrapAmount - wrap) > 1.0e-6)
            {
                spatial.setMode (m);
                wrap = wrapAmount;
                placeSpatial();
                dirty = true;
            }
        }
        sk::OutMode outputMode() const { return spatial.mode(); }

        // Tone (outside the presets): a 3-band EQ before the army (what it hears)
        // and after it (the army, not your dry sound), Tame (keeps the lows and
        // highs from piling up over the mids) and Voice Scatter (each voice a
        // few ms apart, so unison voices don't phase).
        void setTone (const float* pre, const float* post, double tameAmount, double scatterMs)
        {
            bool eqChanged = false;
            for (int k = 0; k < 3; ++k)
                if (pre[k] != preDb[(size_t) k] || post[k] != postDb[(size_t) k]) { eqChanged = true; preDb[(size_t) k] = pre[k]; postDb[(size_t) k] = post[k]; }
            if (eqChanged || toneDirty)
            {
                preLo.lowShelf (sr, 220.0, preDb[0]);  preMid.peaking (sr, 1000.0, 0.7, preDb[1]);  preHi.highShelf (sr, 4500.0, preDb[2]);
                for (auto& q : rcPre) { copyBq (q[0], preLo); copyBq (q[1], preMid); copyBq (q[2], preHi); }   // 2.0.1: the recruits hear the Pre EQ too
                sk::Biquad lo, mid, hi;
                lo.lowShelf (sr, 220.0, postDb[0]);    mid.peaking (sr, 1000.0, 0.7, postDb[1]);   hi.highShelf (sr, 4500.0, postDb[2]);
                for (auto& pc : post8) { copyBq (pc.lo, lo); copyBq (pc.mid, mid); copyBq (pc.hi, hi); }
                preOn = preDb[0] != 0.0f || preDb[1] != 0.0f || preDb[2] != 0.0f;
                postOn = postDb[0] != 0.0f || postDb[1] != 0.0f || postDb[2] != 0.0f;
                toneDirty = false;
            }
            tame = tameAmount;
            // at 100%: lows no louder than the mids, highs 8 dB under them; at 0: off
            allowLow = std::pow (10.0, (6.0 - 6.0 * tame) / 20.0);
            allowHigh = std::pow (10.0, (-8.0 * tame) / 20.0);
            if (std::abs (scatterMs - scatter) > 1.0e-6) { scatter = scatterMs; dirty = true; }
        }

        // Babble: each voice now and then hops to a different moment of the input (a different word), through the
        // same fade the delay jumps use. Not part of the presets.
        void setBabble (bool on, double amount) { babbleOn = on; babbleAmt = amount; }

        // Layers: for each of Army, Deep, Giants and Octave Up, { level dB, low dB, high dB, solo, mute } (kNumLayers x 5 floats,
        // the order of layerParam). Solo and mute act on the voices only. Neutral settings leave the sound bit for bit as it was.
        void setLayers (const float* p)
        {
            bool anySolo = false;
            for (int l = 0; l < kNumLayers; ++l) anySolo = anySolo || p[l * 5 + lySolo] > 0.5f;
            layToneOn = false;
            for (int l = 0; l < kNumLayers; ++l)
            {
                const float* q = p + l * 5;
                const bool on = q[lyMute] < 0.5f && (! anySolo || q[lySolo] > 0.5f);
                layGT[(size_t) l] = on ? std::pow (10.0, q[lyLevel] / 20.0) : 0.0;
                layLo[(size_t) l] = std::pow (10.0, q[lyLow] / 20.0);
                layHi[(size_t) l] = std::pow (10.0, q[lyHigh] / 20.0);
                if (q[lyLow] != 0.0f || q[lyHigh] != 0.0f) layToneOn = true;
            }
            if (laySnap) { for (int l = 0; l < kNumLayers; ++l) layG[(size_t) l] = layGT[(size_t) l]; laySnap = false; }
        }

        // Duck: the army (everything but your dry sound) goes down while your input is playing. amount 0..1, release in ms.
        // Clean Voices: a short crossfade between a voice's two readings only when it hops back (see voiceTaps). Clean Echo: a clear echo.
        void setClean (bool voices, bool echo)
        {
            cleanVoices = voices;
            if (echo != cleanEcho) { cleanEcho = echo; dirty = true; }
        }

        void setDuck (double amount, double releaseMs)
        {
            duckAmt = amount;
            duckRelC = std::exp (-1.0 / (std::max (releaseMs, 10.0) * 0.001 * sr));
        }
        // 0: off, 1: cubic reads for small crowds, 2: cubic reads and three taps (the default); for tests
        void setSmallMode (int m) { smallMode = m; }

        // ===== 2.0: Recruits, Enlist and Rally =====
        // The recruit bank (audio thread, at a block's start; nullptr = none). The engine reads the sounds and writes the
        // bank's rings; the caller keeps the bank alive until the next call. A bank made for another sample rate is ignored.
        // 2.3.0: a recruit both banks share (same id) plays on; one that left or changed is crossfaded away (its ring is kept
        // for a moment as a "ghost", source 8 + slot); a new one starts at once when it has something to say. The old bank must
        // still be alive here: rings are exchanged with it, nothing is allocated.
        void setRecruits (RecruitBank* b)
        {
            RecruitBank* old = bank;
            bank = (b != nullptr && b->ringSize == BUF) ? b : nullptr;
            bool fresh[kMaxRecruits] = {};
            bool kept = false;
            rcN = 0;
            for (int k = 0; k < kMaxRecruits; ++k)
            {
                const auto z = (size_t) k;
                const bool had = old != nullptr && rcRing[k] != nullptr;
                const bool has = bank != nullptr && ! bank->slot[z].empty() && (int) bank->ring[z].size() == BUF;
                const bool same = had && has && old != bank && bank->id[z] != 0 && bank->id[z] == old->id[z] && rcLen[k] == (int) bank->slot[z].data.size();
                if (same) { std::swap (bank->ring[z], old->ring[z]); kept = true; }
                else
                {
                    if (had && old != bank)
                    {
                        for (auto& v : voices) if (v.src == kMaxRecruits + k) v.src = v.srcT;     // an older ghost of this slot
                        std::swap (ghost[z], old->ring[z]);
                        rcRing[kMaxRecruits + k] = ghost[z].data();
                        ghostLast[k] = ghost[z][(size_t) ((wp + BUF - 1) % BUF)];
                        ghostLife[k] = (int) (0.2 * sr);
                        for (auto& v : voices)
                        {
                            if (v.src == k) v.src = kMaxRecruits + k;
                            if (v.xf > 0.0 && v.xfSrc == k) v.xfSrc = kMaxRecruits + k;
                        }
                    }
                    rcA[k] = Head {}; rcB[k] = Head {}; rcBegun[k] = false;
                    for (auto& q : rcPre[z]) q.reset();
                    fresh[k] = has;
                }
                rcRing[k] = nullptr; rcData[k] = nullptr; rcLen[k] = 0;
                if (! has) continue;
                const auto& sd = bank->slot[z];
                rcRing[k] = bank->ring[z].data();
                rcData[k] = sd.data.data();
                rcLen[k]  = (int) sd.data.size();
                rcStep[k] = sd.rate / sr;
                rcIdx[rcN++] = k;
            }
            // Loop: a new recruit has been talking for a moment already, so nobody in the army waits for its first word
            const int want = std::min ((int) (0.35 * sr), BUF / 2);
            const int pre = rcLoop ? (kept ? std::min (want, (int) rcFresh) : want) : 0;
            bool any = false;
            for (int k = 0; k < kMaxRecruits; ++k)
            {
                if (! fresh[k]) continue;
                any = true;
                Head& a = rcA[k];
                if (rcLoop)
                {
                    if (rcFresh <= 0.0) continue;                     // before the first sample: as at the start of playback
                    a.on = true; a.g = 1.0; a.dg = 0.0; rcBegun[k] = true;
                    a.pos = std::fmod (k * 0.37, 1.0) * rcLen[k];
                    for (int i = 0; i < pre; ++i)
                    {
                        double y = readSnd (rcData[k], rcLen[k], a.pos);
                        if (preOn) { auto& q = rcPre[(size_t) k]; y = q[2].process (q[1].process (q[0].process (y))); }
                        rcRing[k][(size_t) ((wp - pre + i + BUF) % BUF)] = (float) y;
                        a.pos += rcStep[k];
                        if (a.pos >= rcLen[k] - 1) a.pos = 0.0;
                    }
                }
                else if (dtOpen)
                {
                    a.on = true; a.pos = 0.0; a.g = 0.0; a.dg = 1.0 / std::max (1.0, 0.002 * sr);
                }
            }
            if (any && ! kept && rcFresh > 0.0) rcFresh = std::max (rcFresh, (double) pre);
            if (any && dtOpen && rideMs < 1.0e-8)
            {
                rideMs = 0.5 * dtEnv * dtEnv;
                rideS = std::max (0.03, std::min (4.0, std::sqrt (rideMs) / kRecruitTargetRms));
            }
            assignSources();
        }
        // Recruits: the share of the army that speaks with the recruits (0..1); loop: they talk on their own, round and
        // round, instead of starting with each phrase of your input.
        void setRecruitMix (double share, bool loop)
        {
            rcLoop = loop;
            if (rcFresh <= 0.0) loopG = loop ? 1.0 : 0.0;
            if (share != rcShare) { rcShare = share; assignSources(); }
        }
        // Rally (0..1): the army grows with your loudness: a whisper brings a handful, a shout the whole host.
        void setRally (double amount) { rally = std::max (0.0, std::min (1.0, amount)); if (rally <= 0.0) nLive = nActive; }
        int liveVoices() const { return nLive; }
        // Velvet Spread (2.2): voices in groups, each group and channel through its own velvet-noise decorrelator
        void setVelvet (bool on) { velvetOn = on; }
        int recruitCount() const { return rcN; }

        // Enlist: arm, and the next phrase of the input (from its first sound to 0.35 s of quiet, at most 12 s) is captured.
        // State: 0 idle, 1 armed, 2 recording, 3 done (takeEnlist copies it out and goes back to idle). Any thread.
        void armEnlist() { int e = 0; enState.compare_exchange_strong (e, 1); }
        void cancelEnlist() { int e = 1; enState.compare_exchange_strong (e, 0); }
        // 2.3.0: ends a take that is being recorded: what was heard so far is kept (under 0.1 s is dropped). While audio runs the
        // audio thread does it at its next sample; audioStopped = true (no blocks are coming) does it here.
        void finishEnlist (bool audioStopped)
        {
            if (! audioStopped) { enStop.store (true); return; }
            int e = 2; enState.compare_exchange_strong (e, enLen > (int) (0.1 * sr) ? 3 : 0);
        }
        int enlistState() const { return enState.load (std::memory_order_acquire); }
        bool takeEnlist (std::vector<float>& dest)
        {
            if (enState.load (std::memory_order_acquire) != 3) return false;
            dest.assign (enBuf.begin(), enBuf.begin() + std::max (0, std::min (enLen, enCap)));
            enState.store (0, std::memory_order_release);
            return true;
        }
        double sampleRate() const { return sr; }
        int ringSize() const { return BUF; }
        bool phraseOpen() const { return dtOpen; }

        // v[] = plain parameter values in ParamIndex order. Call once per block.
        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }

            if (! changed && ! dirty)
                return;

            nActive     = std::min ((int) std::floor (v[pSize] + 0.5f), GB);
            if (rally <= 0.0) nLive = nActive;
            nLive = std::min (nLive, nActive);
            smallCrowd  = nActive <= 16 && smallMode > 0;
            distM       = v[pDistance];
            depthM      = v[pDepth];
            pitchSpread = v[pPitch];
            timeSpread  = v[pTiming];
            toneVar     = v[pTone] / 100.0;
            wobble      = v[pWobble];
            width       = v[pWidth] / 100.0;
            gritAmt     = v[pGrit] / 100.0;
            revAmt      = v[pReverb] / 100.0;
            revT        = v[pDecay];
            echoAmt     = v[pEcho] / 100.0;
            echoSamp    = std::max (1.0, std::min (std::floor (v[pEchoTime] * 0.001 * sr), (double) EB - 64.0));
            armyLin     = std::pow (10.0, v[pLevel] / 20.0);
            dryAmt      = v[pDry] / 100.0;
            ceilingLin  = std::pow (10.0, v[pCeiling] / 20.0);
            szRatio     = std::pow (2.0, v[pVoiceSize] / 12.0);
            chantOn     = v[pChant] > 0.5f;
            chantLock   = v[pChantLock] / 100.0;
            nGroups     = std::max (1, (int) std::floor (v[pChantGroups] + 0.5f));
            deepAmt     = v[pDeep] / 100.0;
            giantAmt    = v[pGiants] / 100.0;
            upAmt       = v[pOctUp] / 100.0;
            nGiant      = (int) std::ceil (giantAmt * LV);
            nUp         = (int) std::ceil (upAmt * LV);
            forestK     = v[pForest] / 100.0;
            airK        = v[pAir] / 100.0;
            efbS        = std::sqrt (std::min (v[pEchoFb] / 100.0, 0.8));
            makeupLin   = std::pow (10.0, v[pMakeup] / 20.0);
            nBands      = std::max (1, std::min (MaxBands, (int) std::floor (v[pBands] + 0.5f)));
            bandSpread  = v[pBandSpread] / 100.0;

            massK    = v[pMass] / 100.0;
            swarmEff = std::min (v[pSwarm] / 100.0 + 0.7 * massK, 1.6);
            swDt     = v[pSwarmDepth] * 0.001 * sr * 2.2;
            crowdEff = std::min (v[pSquash] / 100.0 + 0.8 * massK, 1.0);
            smearEff = std::min (v[pSmear] / 100.0 + 0.5 * massK, 1.0);

            timeSpread  *= (1.0 + 1.0 * massK);
            pitchSpread *= (1.0 + 0.5 * massK);
            width        = std::min (1.0, width + 0.3 * massK);
            depthM      *= (1.0 + 0.5 * massK);

            // Chant: the lock tightens timing AND pulls pitch and vibrato together (unison)
            if (chantOn)
            {
                pitchSpread *= (1.0 - 0.8 * chantLock);
                wobble      *= (1.0 - 0.6 * chantLock);
            }

            tShape = (int) std::floor (v[pShape] + 0.5f);

            // Murmur: a low babble of many talkers
            muEff    = std::min (v[pMurmur] / 100.0 + 0.4 * massK, 1.0);
            muSpanS  = 0.6 + 3.2 * v[pMurmurLen] / 100.0;
            muLpC    = std::exp (-2.0 * pi * 1100.0 / sr);
            muHpC    = std::exp (-2.0 * pi * 140.0 / sr);
            muEA     = std::exp (-1.0 / (0.2 * sr));
            muER     = std::exp (-1.0 / (0.8 * sr));

            agA = std::exp (-1.0 / (0.010 * sr));
            agR = std::exp (-1.0 / (0.120 * sr));
            agS = std::exp (-1.0 / (1.5 * sr));

            amDepth = 0.35 * toneVar * (chantOn ? (1.0 - 0.5 * chantLock) : 1.0);

            tiltC  = std::exp (-2.0 * pi * 900.0 / sr);
            tiltLo = std::pow (10.0, -v[pVoiceSize] * 0.4 / 20.0);
            tiltHi = 1.0 / tiltLo;

            // Distance: occlusion and air (on top of the per-voice absorption)
            const double occ = std::min (1.0, distM / 150.0);
            peaking (occPkL, 2600.0, 0.8, -8.0 * occ);   peaking (occPkR, 2600.0, 0.8, -8.0 * occ);
            highShelf (occShL, 3500.0, -10.0 * occ);     highShelf (occShR, 3500.0, -10.0 * occ);
            peaking (occGrL, 450.0, 1.0, -3.5 * occ);    peaking (occGrR, 450.0, 1.0, -3.5 * occ);
            for (int c = 0; c < sk::MaxV; ++c)
            {
                copyCoeffs (occPkV[(size_t) c], occPkL); copyCoeffs (occShV[(size_t) c], occShL); copyCoeffs (occGrV[(size_t) c], occGrL);
            }
            for (int c = 0; c < NBIN; ++c)
            {
                copyCoeffs (occPkB[(size_t) c], occPkL); copyCoeffs (occShB[(size_t) c], occShL); copyCoeffs (occGrB[(size_t) c], occGrL);
            }

            // Forest: trees absorb the top end and scatter more
            forestLpC = std::exp (-2.0 * pi * (16500.0 - 12500.0 * std::pow (forestK, 0.8)) / sr);
            erK       = forestK * 2.6;

            limRelC  = std::exp (-1.0 / (0.080 * sr));
            const double farDark = 0.5 + 0.5 * std::exp (-distM / 120.0);   // a far army's echo and tail are darker too
            echoLpC  = std::exp (-2.0 * pi * std::max (900.0, (3600.0 - 1900.0 * airK - 800.0 * forestK) * farDark) / sr);
            if (cleanEcho) echoLpC = std::exp (-2.0 * pi * 9000.0 / sr);   // Clean Echo: only a light roll-off
            echoDiffG = 0.5 + 0.25 * forestK;
            revLpC   = std::exp (-2.0 * pi * (10000.0 - 7000.0 * airK) / sr);
            rhpC     = std::exp (-2.0 * pi * 90.0 / sr);
            rlpC     = std::exp (-2.0 * pi * 7000.0 / sr);
            pdSamp   = std::max (1, std::min ((int) std::floor ((8.0 + std::min (distM, 200.0) * 0.16) * 0.001 * sr), ERB - 2));
            emDepth  = 0.0004 * sr;

            revSend = revAmt * (0.3 + 0.9 * std::min (distM / 200.0, 1.0)) * (1.0 + 0.6 * massK);

            // Reverb tail: decay per line from the RT60, damping from Air and Forest
            const double rt = revT * (1.0 - 0.25 * forestK);
            for (int i = 0; i < NF; ++i)
                fdnG[i] = std::pow (10.0, -3.0 * (fdnLen[i] / sr) / std::max (rt, 0.1));
            fdnDampC = std::exp (-2.0 * pi * std::max (1500.0, (7500.0 - 4500.0 * airK - 1500.0 * forestK) * farDark) / sr);
            fdnModDepth = 0.0007 * sr;

            rebuildVoices();
            if (smSnap)
            {
                sArmy = armyLin; sDry = dryAmt; sMake = makeupLin; sRev = revSend; sEcho = echoAmt; sSwarm = swarmEff;
                sSmear = smearEff; sForest = forestK; sCrowd = crowdEff; sMur = muEff; sEchoT = echoSamp;
                smSnap = false;
            }
        }

        // One sample: out has 8 channels (L R C LFE Ls Rs Lsr Rsr).
        inline void process (double inL, double inR, double* out)
        {
            if (! spatial.stereo()) { processSpatial (inL, inR, out); return; }
            for (int c = 2; c < sk::MaxOut; ++c) out[c] = 0.0;
            processStereo (inL, inR, out[0], out[1]);
        }

        // The original stereo Warband.
        inline void processStereo (double inL, double inR, double& ioL, double& ioR)
        {
            smoothStep();
            inBuf[(size_t) wp] = preEq (0.5 * (inL + inR));
            recruitStep (inBuf[(size_t) wp], 0.5 * (inL + inR));

            double busL = 0.0, busR = 0.0, sumG = 0.0;

            if (++ctlCnt >= ctlN)
            {
                ctlCnt = 0;
                controlUpdate();
            }

            // ===== Voices =====
            const int nLoop = std::max (std::max (loopN, nActive),
                                        std::max (nGiant > 0 ? GB + nGiant : 0, nUp > 0 ? UB + nUp : 0));
            const bool velvetNow = velvetStep();
            for (int vi = 0; vi < nLoop; ++vi)
            {
                auto& v = voices[(size_t) vi];
                const double tgt = (vi < GB) ? (vi < nLive ? 1.0 : 0.0)
                                 : ((vi < UB) ? (vi - GB < nGiant ? 1.0 : 0.0) : (vi - UB < nUp ? 1.0 : 0.0));
                v.gain += (tgt - v.gain) * ((vi >= nLive && vi < nActive) ? rallyGainK : gainK);   // Rally lets voices go slowly
                const double vgn = v.gain;
                if (vi < GB) sumG += vgn;

                if (vgn <= 0.0005) { v.adOk = false; continue; }

                double phi = v.phi + v.phiInc;
                if (phi >= 1.0) phi -= 1.0;
                if (phi < 0.0) phi += 1.0;
                v.phi = phi;

                v.delay += v.dInc;   // 2.3.0: a moving delay glides every sample (it stepped every 16)
                double sv = readVoice (v, vi >= GB || (smallCrowd && smallMode > 1), smallCrowd || vi >= GB, phi);

                v.hpS = v.hpC * v.hpS + (1.0 - v.hpC) * sv;
                sv -= v.hpS;

                const double yq = v.b0 * sv + v.z1;
                v.z1 = v.b1 * sv - v.a1 * yq + v.z2;
                v.z2 = v.b2 * sv - v.a2 * yq;

                const double lpc = v.lpC;
                v.lp1 = lpc * v.lp1 + (1.0 - lpc) * yq;
                v.lp2 = lpc * v.lp2 + (1.0 - lpc) * v.lp1;

                sv = satV (v, v.lp2 * v.drv) * v.drvC * vgn;
                if (layActive) sv = layerShape (v, vi, sv);
                if (v.kind == 1 || v.kind == 2)
                {
                    v.lp3 = lpc * v.lp3 + (1.0 - lpc) * sv;   // no fizz from the grit above their muffled top
                    sv = v.lp3;
                    lowSum += sv * 0.5 * (v.outL + v.outR) * (v.kind == 2 ? 1.0 : 0.6);
                }
                if (velvetNow) { vgL[vi & (VG - 1)] += sv * v.outL; vgR[vi & (VG - 1)] += sv * v.outR; }
                else { busL += sv * v.outL; busR += sv * v.outR; }
            }
            if (velvetNow)
                for (int gI = 0; gI < VG; ++gI)
                {
                    busL += velvetMix (vnL[gI].process (vgL[gI]), vgL[gI]); busR += velvetMix (vnR[gI].process (vgR[gI]), vgR[gI]);
                    vgL[gI] = vgR[gI] = 0.0;
                }

            const double normG = sArmy / std::pow (std::max (sumG, 1.0), 0.3);
            busL *= normG;
            busR *= normG;
            lowSum *= normG;

            // ===== Distance: occlusion =====
            busL = occGrL.process (occShL.process (occPkL.process (busL)));
            busR = occGrR.process (occShR.process (occPkR.process (busR)));

            // ===== Crowd Squash (with makeup) =====
            const double lvb = std::max (std::abs (busL), std::abs (busR));
            agcEnv = (lvb > agcEnv) ? (agA * agcEnv + (1.0 - agA) * lvb) : (agR * agcEnv + (1.0 - agR) * lvb);
            agcRef = agS * agcRef + (1.0 - agS) * lvb;
            double gC = std::pow (std::max (agcEnv, 0.00001) / std::max (agcRef, 0.00001), -sCrowd * 0.8);
            gC = std::max (std::min (gC, 2.5), 0.3) * sMake;
            busL *= gC;
            busR *= gC;

            // ===== Voice Size tilt =====
            tlL = tiltC * tlL + (1.0 - tiltC) * busL;
            tlR = tiltC * tlR + (1.0 - tiltC) * busR;
            busL = tlL * tiltLo + (busL - tlL) * tiltHi;
            busR = tlR * tiltLo + (busR - tlR) * tiltHi;

            // ===== Giants' rumble: their low end, a sub octave and ground shake =====
            {
                const double r = rumble (lowSum * gC);
                busL += r; busR += r;
                lowSum = 0.0;
            }

            // ===== Swarm: 24 detuned, wandering copies spread across the field =====
            swBuf[(size_t) sbp] = 0.5 * (busL + busR);
            if (sSwarm > 0.001)
            {
                swD += (swDt - swD) * gainK;
                double sL = 0.0, sR = 0.0;
                for (int k = 0; k < NS; ++k)
                {
                    double p1 = swPh1[k] + swInc1[k]; if (p1 >= 1.0) p1 -= 1.0; swPh1[k] = p1;
                    double p2 = swPh2[k] + swInc2[k]; if (p2 >= 1.0) p2 -= 1.0; swPh2[k] = p2;
                    const double m = 0.5 + 0.35 * sin01 (p1) + 0.15 * sin01 (p2);
                    const double s = readRing (swBuf, SB, sbp, swBase[k] + swD * swDepK[k] * m);
                    sL += s * swGL[k];
                    sR += s * swGR[k];
                }
                const double sg = sSwarm * 1.5 / std::sqrt ((double) NS);
                busL += sL * sg;
                busR += sR * sg;
            }
            if (++sbp >= SB) sbp = 0;

            // ===== Smear =====
            if (sSmear > 0.001)
            {
                double dL = busL, dR = busR;
                for (int k = 0; k < 4; ++k) dL = allpass (df[(size_t) k], dfPos[(size_t) k], dfLen[k], dL, 0.6);
                for (int k = 4; k < 8; ++k) dR = allpass (df[(size_t) k], dfPos[(size_t) k], dfLen[k], dR, 0.6);
                busL = busL * (1.0 - sSmear) + dL * sSmear;
                busR = busR * (1.0 - sSmear) + dR * sSmear;
            }

            // ===== Forest absorption =====
            fLpL = forestLpC * fLpL + (1.0 - forestLpC) * busL;
            fLpR = forestLpC * fLpR + (1.0 - forestLpC) * busR;
            fLp2L = forestLpC * fLp2L + (1.0 - forestLpC) * fLpL;
            fLp2R = forestLpC * fLp2R + (1.0 - forestLpC) * fLpR;
            busL = busL + (fLp2L - busL) * sForest;
            busR = busR + (fLp2R - busR) * sForest;

            // ===== Murmur: a low, continuous babble of talkers =====
            muBuf[(size_t) mbp] = 0.5 * (busL + busR);
            if (sMur > 0.001)
            {
                double mL = 0.0, mR = 0.0;
                const double span = muSpanS * sr;
                for (int k = 0; k < NM; ++k)
                {
                    double ph = muPh[k] + muInc[k];
                    if (ph >= 1.0) ph -= 1.0;
                    muPh[k] = ph;
                    const double d = 0.25 * sr + span * (0.5 * muOff[k] + 0.5 * (0.5 + 0.5 * sin01 (ph)));
                    const double s = readRing (muBuf, MB, mbp, std::min (d, (double) MB - 4.0));
                    mL += s * muGL[k];
                    mR += s * muGR[k];
                }
                // band-limit to a low rumble (about 140 Hz to 1.1 kHz)
                const double mono = 0.5 * (mL + mR);
                muLp1 = muLpC * muLp1 + (1.0 - muLpC) * mono;
                muLp2 = muLpC * muLp2 + (1.0 - muLpC) * muLp1;
                muHp  = muHpC * muHp + (1.0 - muHpC) * muLp2;
                const double band = muLp2 - muHp;
                const double side = (mL - mR) * 0.5;
                const double lvl = std::abs (band);
                muEnv = (lvl > muEnv) ? (muEA * muEnv + (1.0 - muEA) * lvl) : (muER * muEnv + (1.0 - muER) * lvl);
                const double gMu = std::max (std::min (0.45 * agcRef / std::max (muEnv, 0.00001), 3.0), 0.1);
                const double sideLp = side * 0.25;   // a touch of width, mostly low
                busL += (band + sideLp) * gMu * sMur * 0.7;
                busR += (band - sideLp) * gMu * sMur * 0.7;
            }
            if (++mbp >= MB) mbp = 0;

            // ===== Outdoor space =====
            const double rin = 0.5 * (busL + busR) * sRev;
            rhpS = rhpC * rhpS + (1.0 - rhpC) * rin;
            rlpS = rlpC * rlpS + (1.0 - rlpC) * (rin - rhpS);
            erBuf[(size_t) erW] = rlpS;

            double tsL = 0.0, tsR = 0.0;
            for (int k = 0; k < 12; ++k)
            {
                int tp = erW - erDly[k];
                if (tp < 0) tp += ERB;
                const double tv = erBuf[(size_t) tp];
                tsL += tv * erGL[k];
                tsR += tv * erGR[k];
            }
            int pdp = erW - pdSamp;
            if (pdp < 0) pdp += ERB;
            double rtail = erBuf[(size_t) pdp];
            if (++erW >= ERB) erW = 0;

            for (int k = 0; k < 4; ++k)
                rtail = allpass (diff[(size_t) k], diffPos[(size_t) k], diffLen[k], rtail, 0.6);

            double revL, revR;
            fdnProcess (rtail, revL, revR);

            revL += tsL * erK;
            revR += tsR * erK;
            revLpL = revLpC * revLpL + (1.0 - revLpC) * revL;
            revLpR = revLpC * revLpR + (1.0 - revLpC) * revR;
            revL = revLpL;
            revR = revLpR;

            // ===== Echo: ping-pong, darker and blurrier each bounce =====
            ephase += 0.31 / sr;
            if (ephase >= 1.0) ephase -= 1.0;
            const double em = cleanEcho ? 0.0 : sin01 (ephase) * emDepth;
            const double yEL = readRing (echoL, EB, ewp, sEchoT + em);
            const double yER = readRing (echoR, EB, ewp, sEchoT - em);
            echoLpL = echoLpC * echoLpL + (1.0 - echoLpC) * yEL;
            echoLpR = echoLpC * echoLpR + (1.0 - echoLpC) * yER;

            echoL[(size_t) ewp] = cleanEcho ? 0.5 * (busL + busR) + echoLpR * efbS : allpass (ea[0], eaPos[0], eaLen[0], 0.5 * (busL + busR) + echoLpR * efbS, echoDiffG);
            echoR[(size_t) ewp] = cleanEcho ? echoLpL * efbS : allpass (ea[1], eaPos[1], eaLen[1], echoLpL * efbS, echoDiffG);
            if (++ewp >= EB) ewp = 0;
            const double echoOutL = (echoLpL + 0.35 * echoLpR) * sEcho;
            const double echoOutR = (echoLpR + 0.35 * echoLpL) * sEcho;

            // ===== Mix and limit =====
            double wet[2] = { busL + revL + echoOutL, busR + revR + echoOutR };
            postChain (wet, 2, -1);
            { const double dg = duckGain (inL, inR); wet[0] *= dg; wet[1] *= dg; }
            const double outL = inL * sDry + wet[0];
            const double outR = inR * sDry + wet[1];

            outLevel = std::max (outLevel, std::max (std::abs (outL), std::abs (outR)));
            double lo[2] = { outL, outR };
            limiterN.setCeiling (ceilingLin);
            limiterN.process (lo, 2);
            ioL = lo[0]; ioR = lo[1];

            if (++wp >= BUF) wp = 0;
        }

        // The same chain as processStereo, on a bus of virtual channels.
        inline void processSpatial (double inL, double inR, double* out)
        {
            smoothStep();
            inBuf[(size_t) wp] = preEq (0.5 * (inL + inR));
            recruitStep (inBuf[(size_t) wp], 0.5 * (inL + inR));
            spatial.begin (bus);
            for (auto& b : vgBus) b.n = bus.n;
            const int nv = bus.n;
            const bool binMode = spatial.binaural();
            double sumG = 0.0;

            if (++ctlCnt >= ctlN) { ctlCnt = 0; controlUpdate(); }

            // ===== Voices =====
            const int nLoop = std::max (std::max (loopN, nActive),
                                        std::max (nGiant > 0 ? GB + nGiant : 0, nUp > 0 ? UB + nUp : 0));
            const bool velvetNow = velvetStep();
            for (int vi = 0; vi < nLoop; ++vi)
            {
                auto& v = voices[(size_t) vi];
                const double tgt = (vi < GB) ? (vi < nLive ? 1.0 : 0.0)
                                 : ((vi < UB) ? (vi - GB < nGiant ? 1.0 : 0.0) : (vi - UB < nUp ? 1.0 : 0.0));
                v.gain += (tgt - v.gain) * ((vi >= nLive && vi < nActive) ? rallyGainK : gainK);   // Rally lets voices go slowly
                const double vgn = v.gain;
                if (vi < GB) sumG += vgn;
                if (vgn <= 0.0005) { v.adOk = false; continue; }

                double phi = v.phi + v.phiInc;
                if (phi >= 1.0) phi -= 1.0;
                if (phi < 0.0) phi += 1.0;
                v.phi = phi;

                v.delay += v.dInc;   // 2.3.0: a moving delay glides every sample (it stepped every 16)
                double sv = readVoice (v, vi >= GB || (smallCrowd && smallMode > 1), smallCrowd || vi >= GB, phi);
                v.hpS = v.hpC * v.hpS + (1.0 - v.hpC) * sv;
                sv -= v.hpS;
                const double yq = v.b0 * sv + v.z1;
                v.z1 = v.b1 * sv - v.a1 * yq + v.z2;
                v.z2 = v.b2 * sv - v.a2 * yq;
                const double lpc = v.lpC;
                v.lp1 = lpc * v.lp1 + (1.0 - lpc) * yq;
                v.lp2 = lpc * v.lp2 + (1.0 - lpc) * v.lp1;
                sv = satV (v, v.lp2 * v.drv) * v.drvC * vgn;
                if (layActive) sv = layerShape (v, vi, sv);
                if (v.kind == 1 || v.kind == 2)
                {
                    v.lp3 = lpc * v.lp3 + (1.0 - lpc) * sv;
                    sv = v.lp3;
                    lowSum += sv * v.outG * (v.kind == 2 ? 1.0 : 0.6);
                }
                if (binMode)
                {
                    // binaural: each voice goes to the two nearest of NBIN ear-rendered positions
                    binSig[v.binA] += sv * v.outG * v.wA;
                    binSig[v.binB] += sv * v.outG * v.wB;
                }
                else if (velvetNow) vgBus[vi & (VGS - 1)].add (sv * v.outG, v.panCur);
                else bus.add (sv * v.outG, v.panCur);
            }
            if (velvetNow)
            {
                if (binMode)
                    for (int k = 0; k < NBIN; ++k) binSig[k] = velvetMix (vnB[k].process (binSig[k]), binSig[k]);
                else
                    for (int gI = 0; gI < VGS; ++gI)
                    {
                        for (int c = 0; c < nv; ++c) { bus.v[c] += velvetMix (vnV[gI][c].process (vgBus[gI].v[c]), vgBus[gI].v[c]); vgBus[gI].v[c] = 0.0; }
                    }
            }
            const double armyG = sArmy / std::pow (std::max (sumG, 1.0), 0.3);
            bus.scale (armyG);
            lowSum *= armyG;
            if (binMode) for (int k = 0; k < NBIN; ++k) binSig[k] *= armyG;

            // ===== Distance: occlusion =====
            for (int c = 0; c < nv; ++c)
                bus.v[c] = occGrV[(size_t) c].process (occShV[(size_t) c].process (occPkV[(size_t) c].process (bus.v[c])));
            if (binMode)
                for (int k = 0; k < NBIN; ++k)
                    binSig[k] = occGrB[(size_t) k].process (occShB[(size_t) k].process (occPkB[(size_t) k].process (binSig[k])));

            // ===== Crowd Squash (with makeup) =====
            double lvb = 0.0;
            for (int c = 0; c < nv; ++c) lvb = std::max (lvb, std::abs (bus.v[c]));
            if (binMode) for (int k = 0; k < NBIN; ++k) lvb = std::max (lvb, std::abs (binSig[k]) * 1.4142);
            agcEnv = (lvb > agcEnv) ? (agA * agcEnv + (1.0 - agA) * lvb) : (agR * agcEnv + (1.0 - agR) * lvb);
            agcRef = agS * agcRef + (1.0 - agS) * lvb;
            double gC = std::pow (std::max (agcEnv, 0.00001) / std::max (agcRef, 0.00001), -sCrowd * 0.8);
            const double sqG = std::max (std::min (gC, 2.5), 0.3) * sMake;
            bus.scale (sqG);

            // ===== Voice Size tilt =====
            for (int c = 0; c < nv; ++c)
            {
                tlV[c] = tiltC * tlV[c] + (1.0 - tiltC) * bus.v[c];
                bus.v[c] = tlV[c] * tiltLo + (bus.v[c] - tlV[c]) * tiltHi;
            }
            if (binMode)
                for (int k = 0; k < NBIN; ++k)
                {
                    double x = binSig[k] * sqG;
                    tlB[k] = tiltC * tlB[k] + (1.0 - tiltC) * x;
                    binSig[k] = tlB[k] * tiltLo + (x - tlB[k]) * tiltHi;
                }

            // ===== Giants' rumble =====
            {
                const double r = rumble (lowSum * sqG);
                if (binMode) { bus.earL += r; bus.earR += r; }
                else bus.add (r, rumblePan);
                lowSum = 0.0;
            }
            const double binMono = binMode ? binSum() * 1.4142 : 0.0;   // the army's mono, for the swarm

            // ===== Swarm =====
            swBuf[(size_t) sbp] = 0.5 * (bus.sum() + binMono);
            if (sSwarm > 0.001)
            {
                swD += (swDt - swD) * gainK;
                const double sg = sSwarm * 1.5 / std::sqrt ((double) NS);
                for (int k = 0; k < NS; ++k)
                {
                    double p1 = swPh1[k] + swInc1[k]; if (p1 >= 1.0) p1 -= 1.0; swPh1[k] = p1;
                    double p2 = swPh2[k] + swInc2[k]; if (p2 >= 1.0) p2 -= 1.0; swPh2[k] = p2;
                    const double m = 0.5 + 0.35 * sin01 (p1) + 0.15 * sin01 (p2);
                    bus.add (readRing (swBuf, SB, sbp, swBase[k] + swD * swDepK[k] * m) * sg, swPan[k]);
                }
            }
            if (++sbp >= SB) sbp = 0;

            // ===== Smear =====
            if (sSmear > 0.001)
            {
                for (int c = 0; c < nv; ++c)
                {
                    double d = bus.v[c];
                    for (int k = 0; k < 4; ++k) d = dfV[(size_t) c][(size_t) k].process (d, 0.6);
                    bus.v[c] = bus.v[c] * (1.0 - sSmear) + d * sSmear;
                }
                if (binMode)
                    for (int c = 0; c < NBIN; ++c)
                    {
                        double d = binSig[c];
                        for (int k = 0; k < 4; ++k) d = dfB[(size_t) c][(size_t) k].process (d, 0.6);
                        binSig[c] = binSig[c] * (1.0 - sSmear) + d * sSmear;
                    }
            }

            // ===== Forest absorption =====
            for (int c = 0; c < nv; ++c)
            {
                fLpV[c] = forestLpC * fLpV[c] + (1.0 - forestLpC) * bus.v[c];
                fLp2V[c] = forestLpC * fLp2V[c] + (1.0 - forestLpC) * fLpV[c];
                bus.v[c] = bus.v[c] + (fLp2V[c] - bus.v[c]) * sForest;
            }
            if (binMode)
            {
                for (int c = 0; c < NBIN; ++c)
                {
                    fLpB[c] = forestLpC * fLpB[c] + (1.0 - forestLpC) * binSig[c];
                    fLp2B[c] = forestLpC * fLp2B[c] + (1.0 - forestLpC) * fLpB[c];
                    binSig[c] = binSig[c] + (fLp2B[c] - binSig[c]) * sForest;
                }
                // the army, rendered at the ears from where each part of it stands
                for (int c = 0; c < NBIN; ++c) { binObj[(size_t) c].process (binSig[c], 1.0, bus.earL, bus.earR); }
            }
            const double armyMono = binMode ? binSum() * 1.4142 : 0.0;
            if (binMode) for (int c = 0; c < NBIN; ++c) binSig[c] = 0.0;

            // ===== Murmur =====
            muBuf[(size_t) mbp] = 0.5 * (bus.sum() + armyMono);
            if (sMur > 0.001)
            {
                double mL = 0.0, mR = 0.0;
                const double span = muSpanS * sr;
                for (int k = 0; k < NM; ++k)
                {
                    double ph = muPh[k] + muInc[k];
                    if (ph >= 1.0) ph -= 1.0;
                    muPh[k] = ph;
                    const double d = 0.25 * sr + span * (0.5 * muOff[k] + 0.5 * (0.5 + 0.5 * sin01 (ph)));
                    const double s = readRing (muBuf, MB, mbp, std::min (d, (double) MB - 4.0));
                    mL += s * muGL[k];
                    mR += s * muGR[k];
                }
                const double mono = 0.5 * (mL + mR);
                muLp1 = muLpC * muLp1 + (1.0 - muLpC) * mono;
                muLp2 = muLpC * muLp2 + (1.0 - muLpC) * muLp1;
                muHp  = muHpC * muHp + (1.0 - muHpC) * muLp2;
                const double band = muLp2 - muHp;
                const double side = (mL - mR) * 0.5;
                const double lvl = std::abs (band);
                muEnv = (lvl > muEnv) ? (muEA * muEnv + (1.0 - muEA) * lvl) : (muER * muEnv + (1.0 - muER) * lvl);
                const double gMu = std::max (std::min (0.45 * agcRef / std::max (muEnv, 0.00001), 3.0), 0.1);
                const double sideLp = side * 0.25;
                bus.add ((band + sideLp) * gMu * sMur * 0.7, bedL);
                bus.add ((band - sideLp) * gMu * sMur * 0.7, bedR);
            }
            if (++mbp >= MB) mbp = 0;

            // ===== Outdoor space =====
            const double busMono = 0.5 * (bus.sum() + armyMono);
            const double rin = busMono * sRev;
            rhpS = rhpC * rhpS + (1.0 - rhpC) * rin;
            rlpS = rlpC * rlpS + (1.0 - rlpC) * (rin - rhpS);
            erBuf[(size_t) erW] = rlpS;

            spatial.begin (revBus);
            for (int k = 0; k < 12; ++k)
            {
                int tp = erW - erDly[k];
                if (tp < 0) tp += ERB;
                revBus.add (erBuf[(size_t) tp] * erK, erPan[k]);
            }
            int pdp = erW - pdSamp;
            if (pdp < 0) pdp += ERB;
            double rtail = erBuf[(size_t) pdp];
            if (++erW >= ERB) erW = 0;
            for (int k = 0; k < 4; ++k)
                rtail = allpass (diff[(size_t) k], diffPos[(size_t) k], diffLen[k], rtail, 0.6);
            double revL, revR, lines[NF];
            fdnProcess (rtail, revL, revR, lines);
            spatial.reverb (revBus, lines, revL, revR);
            for (int c = 0; c < nv; ++c)
            {
                revLpV[c] = revLpC * revLpV[c] + (1.0 - revLpC) * revBus.v[c];
                revBus.v[c] = revLpV[c];
            }

            // ===== Echo: from the hillsides either side of the line =====
            ephase += 0.31 / sr;
            if (ephase >= 1.0) ephase -= 1.0;
            const double em = cleanEcho ? 0.0 : sin01 (ephase) * emDepth;
            const double yEL = readRing (echoL, EB, ewp, sEchoT + em);
            const double yER = readRing (echoR, EB, ewp, sEchoT - em);
            echoLpL = echoLpC * echoLpL + (1.0 - echoLpC) * yEL;
            echoLpR = echoLpC * echoLpR + (1.0 - echoLpC) * yER;
            echoL[(size_t) ewp] = cleanEcho ? busMono + echoLpR * efbS : allpass (ea[0], eaPos[0], eaLen[0], busMono + echoLpR * efbS, echoDiffG);
            echoR[(size_t) ewp] = cleanEcho ? echoLpL * efbS : allpass (ea[1], eaPos[1], eaLen[1], echoLpL * efbS, echoDiffG);
            if (++ewp >= EB) ewp = 0;
            bus.add ((echoLpL + 0.35 * echoLpR) * sEcho, echoPanL);
            bus.add ((echoLpR + 0.35 * echoLpL) * sEcho, echoPanR);

            // ===== Mix and limit =====
            bus.mix (revBus);
            bus.dryL = bus.dryR = 0.0;   // the dry sound goes around the tone chain
            spatial.render (bus, out);
            const int no = spatial.outputs();
            postChain (out, no, no >= 6 ? 3 : -1);
            { const double dg = duckGain (inL, inR); if (dg != 1.0) for (int c = 0; c < no; ++c) out[c] *= dg; }
            out[0] += inL * sDry;
            out[1] += inR * sDry;
            for (int c = 0; c < no; ++c) outLevel = std::max (outLevel, std::abs (out[c]));
            limiterN.setCeiling (ceilingLin);
            limiterN.process (out, spatial.outputs());

            if (++wp >= BUF) wp = 0;
        }

        double outLevel = 0.0;
        long reseats = 0, dropouts = 0;   // counts for the tests: crossfaded re-seats, and dips (Babble's jumps)

        void fillView (std::array<VoiceView, NV>& dest) const
        {
            for (int vi = 0; vi < NV; ++vi)
            {
                const auto& v = voices[(size_t) vi];
                auto& d = dest[(size_t) vi];
                d.gain    = (float) v.gain;
                d.delayMs = (float) (v.delayT * 1000.0 / sr);
                d.pan     = (float) v.panEff;
                d.depthM  = (float) v.totD;
                d.level   = (float) v.lvlT;
                d.kind    = v.kind;
                d.src     = v.src >= kMaxRecruits ? v.srcT : v.src;
            }
        }

    private:
        static constexpr double pi = 3.14159265358979323846;

        struct Biquad
        {
            double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
            inline double process (double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
            void reset() { z1 = z2 = 0; }
        };

        struct Voice
        {
            double rPitch = 0, rPan = 0, rTime = 0, rDepth = 0, rLvl = 0, rTone = 0, rEqF = 0, rEqG = 0;
            double rHp = 0, rGrit = 0, rLfo = 0, rAm = 0, rDeep = 0;
            double pitch = 0, delayT = 0, lvlT = 0, panLT = 1, panRT = 1, lpT = 0, hpC = 0;
            double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, drv = 1, drvC = 1, lfoInc = 0, amInc = 0, win = 2000;
            double delay = 0, lvlC = 0, panLC = 1, panRC = 1, lpC = 0, outL = 0, outR = 0, phiInc = 0;
            double gain = 0, phi = 0, lfoPh = 0, amPh = 0, hpS = 0, z1 = 0, z2 = 0, lp1 = 0, lp2 = 0, duck = 0;
            double panEff = 0, totD = 0, still = 0, stillT = 0, tnA = 0, tnB = 0, xfE = 0.5;
            int kind = 0;
            int src = -1, srcT = -1;   // what the voice reads: -1 the input, else a recruit's ring (srcT: where it is going)
            double dInc = 0.0;
            double xf = 0.0, xfDelay = 0.0; int xfSrc = -1;   // 2.0.1: a re-seat crossfades from the old reading (xf: its weight, 1 -> 0)
            double outG = 0, lp3 = 0, adx = 0, adF = 0;
            bool adOk = false, babJump = false;
            double babOff = 0;
            int babT = 0;
            uint32_t babRng = 1, babSeed = 1;
            int binA = 0, binB = 0, binAT = 0, binBT = 0;
            double wA = 0, wB = 0, wAT = 0, wBT = 0;
            sk::Pan panCur, panTgt;
        };

        static int nextPow2 (int n) { int p = 1; while (p < n) p <<= 1; return p; }

        // ---- tone chain ----
        struct PostCh { sk::Biquad lo, mid, hi, bandLo, bandHi; };
        static void copyBq (sk::Biquad& d, const sk::Biquad& s) { d.b0 = s.b0; d.b1 = s.b1; d.b2 = s.b2; d.a1 = s.a1; d.a2 = s.a2; }

        inline double preEq (double x)
        {
            return preOn ? preHi.process (preMid.process (preLo.process (x))) : x;
        }

        // The army after the voices: post EQ, then Tame (the lows and highs are
        // held under the mids when they pile up). skip: a channel
        // left alone (the LFE).
        inline void postChain (double* ch, int n, int skip)
        {
            double mono = 0.0;
            int cnt = 0;
            for (int c = 0; c < n; ++c)
            {
                if (c == skip) continue;
                auto& pc = post8[(size_t) c];
                if (postOn) ch[c] = pc.hi.process (pc.mid.process (pc.lo.process (ch[c])));
                mono += ch[c]; ++cnt;
            }
            if (tame > 0.001)
            {
                mono /= std::max (1, cnt);
                const double l = detLo.process (mono), h = detHi.process (mono), m = mono - l - h;
                eLo += (l * l - eLo) * tameEnvK; eMid += (m * m - eMid) * tameEnvK; eHi += (h * h - eHi) * tameEnvK;
                double tl = 1.0, th = 1.0;
                if (eMid > 1.0e-9)
                {
                    const double rl = std::sqrt (eLo / eMid), rh = std::sqrt (eHi / eMid);
                    if (rl > allowLow) tl = std::max (0.18, std::pow (allowLow / rl, std::min (1.0, 0.4 + tame)));
                    if (rh > allowHigh) th = std::max (0.18, std::pow (allowHigh / rh, std::min (1.0, 0.4 + tame)));
                }
                gLo += (tl - gLo) * (tl < gLo ? tameDown : tameUp);
                gHi += (th - gHi) * (th < gHi ? tameDown : tameUp);
            }
            else { gLo = gHi = 1.0; }
            for (int c = 0; c < n; ++c)
            {
                if (c == skip) continue;
                auto& pc = post8[(size_t) c];
                const double lo = pc.bandLo.process (ch[c]), hi = pc.bandHi.process (ch[c]);
                ch[c] += (gLo - 1.0) * lo + (gHi - 1.0) * hi;
            }
        }

        static void copyCoeffs (Biquad& d, const Biquad& s) { d.b0 = s.b0; d.b1 = s.b1; d.b2 = s.b2; d.a1 = s.a1; d.a2 = s.a2; }

        // Pans for everything that isn't a voice, for the current output format.
        void placeSpatial()
        {
            const double reach = (75.0 + 105.0 * wrap) * pi / 180.0;
            spatial.place (rumblePan, 0.0, 0.0, 1.0, 1.0);
            for (int k = 0; k < NS; ++k)
            {
                const double pan = (2.0 * ((k * 0.6180339887) - std::floor (k * 0.6180339887)) - 1.0) * 0.95;
                spatial.place (swPan[k], pan * reach, 0.0, swGL[k], swGR[k]);
            }
            for (int k = 0; k < 12; ++k)   // tree scatter: reflections from all round, behind too
                spatial.place (erPan[k], ((k % 2) ? 1.0 : -1.0) * (0.5 + 0.9 * (double) (k % 6) / 5.0 + (k >= 6 ? 1.2 : 0.0)), 0.0, erGL[k], erGR[k]);
            spatial.bed (bedL, -1, 1.0, 0.0);
            spatial.bed (bedR, 1, 0.0, 1.0);
            spatial.place (echoPanL, -0.9, 0.0, 1.0, 0.0);
            spatial.place (echoPanR, 0.9, 0.0, 0.0, 1.0);
        }
        static int clampLen (double len, int cap) { return std::max (16, std::min ((int) std::floor (len), cap - 1)); }
        static double frac (double x) { return x - std::floor (x); }

        static inline double sin01 (double phase)
        {
            static const std::array<double, 4097> table = []
            {
                std::array<double, 4097> t {};
                for (int i = 0; i <= 4096; ++i) t[(size_t) i] = std::sin (2.0 * pi * i / 4096.0);
                return t;
            }();
            const double x = (phase - std::floor (phase)) * 4096.0;
            const int i = (int) x;
            const double f = x - i;
            return table[(size_t) i] + (table[(size_t) (i + 1)] - table[(size_t) i]) * f;
        }

        static inline double hann01 (double phase) { return 0.5 - 0.5 * sin01 (phase + 0.25); }

        static inline double sat (double x)
        {
            return x > 3.0 ? 1.0 : (x < -3.0 ? -1.0 : x * (27.0 + x * x) / (27.0 + 9.0 * x * x));
        }

        void peaking (Biquad& b, double f, double q, double db) const
        {
            const double A = std::pow (10.0, db / 40.0), w0 = 2.0 * pi * f / sr, al = std::sin (w0) / (2.0 * q), cs = std::cos (w0);
            const double a0 = 1.0 + al / A;
            b.b0 = (1.0 + al * A) / a0; b.b1 = -2.0 * cs / a0; b.b2 = (1.0 - al * A) / a0;
            b.a1 = -2.0 * cs / a0;      b.a2 = (1.0 - al / A) / a0;
        }

        void highShelf (Biquad& b, double f, double db) const
        {
            const double A = std::pow (10.0, db / 40.0), w0 = 2.0 * pi * f / sr, cs = std::cos (w0);
            const double al = std::sin (w0) / 2.0 * std::sqrt (2.0);
            const double sq = 2.0 * std::sqrt (A) * al;
            const double a0 = (A + 1) - (A - 1) * cs + sq;
            b.b0 = A * ((A + 1) + (A - 1) * cs + sq) / a0;
            b.b1 = -2 * A * ((A - 1) + (A + 1) * cs) / a0;
            b.b2 = A * ((A + 1) + (A - 1) * cs - sq) / a0;
            b.a1 = 2 * ((A - 1) - (A + 1) * cs) / a0;
            b.a2 = ((A + 1) - (A - 1) * cs - sq) / a0;
        }

        inline double readIn (double d) const
        {
            double rp = wp - d;
            if (rp < 0.0) rp += BUF;
            const int ri = (int) rp;
            const double fr = rp - ri;
            return inBuf[(size_t) (ri & (BUF - 1))] * (1.0 - fr) + inBuf[(size_t) ((ri + 1) & (BUF - 1))] * fr;
        }

        inline double rdIn (bool cubic, double d) const { return cubic ? readInC (d) : readIn (d); }

        // four-point cubic (Catmull-Rom): less top-end droop and imaging than the linear read, for small crowds
        inline double readInC (double d) const
        {
            double rp = wp - d;
            if (rp < 0.0) rp += BUF;
            const int ri = (int) rp, m = BUF - 1;
            const double f = rp - ri;
            const double ym = inBuf[(size_t) ((ri - 1) & m)], y0 = inBuf[(size_t) (ri & m)], y1 = inBuf[(size_t) ((ri + 1) & m)], y2 = inBuf[(size_t) ((ri + 2) & m)];
            const double c1 = 0.5 * (y1 - ym), c2 = ym - 2.5 * y0 + 2.0 * y1 - 0.5 * y2, c3 = 0.5 * (y2 - ym) + 1.5 * (y0 - y1);
            return ((c3 * f + c2) * f + c1) * f + y0;
        }

        // A recruit's ring: the same reads as the input's, in float.
        inline double readRc (const float* b, double d) const
        {
            double rp = wp - d;
            if (rp < 0.0) rp += BUF;
            const int ri = (int) rp;
            const double fr = rp - ri;
            return b[(size_t) (ri & (BUF - 1))] * (1.0 - fr) + b[(size_t) ((ri + 1) & (BUF - 1))] * fr;
        }
        inline double readRcC (const float* b, double d) const
        {
            double rp = wp - d;
            if (rp < 0.0) rp += BUF;
            const int ri = (int) rp, m = BUF - 1;
            const double f = rp - ri;
            const double ym = b[(size_t) ((ri - 1) & m)], y0 = b[(size_t) (ri & m)], y1 = b[(size_t) ((ri + 1) & m)], y2 = b[(size_t) ((ri + 2) & m)];
            const double c1 = 0.5 * (y1 - ym), c2 = ym - 2.5 * y0 + 2.0 * y1 - 0.5 * y2, c3 = 0.5 * (y2 - ym) + 1.5 * (y0 - y1);
            return ((c3 * f + c2) * f + c1) * f + y0;
        }
        // What a voice hears: your input, or its recruit.
        inline double tapReadS (int src, bool cubic, double d) const
        {
            if (src < 0) return rdIn (cubic, d);
            const float* b = rcRing[src];
            if (b == nullptr || d >= rcFresh - 3.0) return 0.0;   // nothing written there since the last restart (2.0.1: the rings are not cleared)
            return cubic ? readRcC (b, d) : readRc (b, d);
        }

        // Which layer a voice belongs to: 0 army, 1 deep voices, 2 giants, 3 octave up.
        static inline int layerOf (const Voice& v, int vi) { return vi >= UB ? 3 : (vi >= GB ? 2 : (v.kind == 1 ? 1 : 0)); }

        // The layer's level (with solo and mute) and its tone: lows below about 250 Hz and highs above about 3.5 kHz.
        inline double layerShape (Voice& v, int vi, double sv)
        {
            const int l = layerOf (v, vi);
            if (layToneOn)
            {
                v.tnA = tnLoC * v.tnA + (1.0 - tnLoC) * sv;
                v.tnB = tnHiC * v.tnB + (1.0 - tnHiC) * sv;
                sv += v.tnA * (layLo[(size_t) l] - 1.0) + (sv - v.tnB) * (layHi[(size_t) l] - 1.0);
            }
            return sv * layG[(size_t) l];
        }

        // The ducking gain for this sample, from the input level against its own recent loudness.
        inline double duckGain (double inL, double inR)
        {
            if (duckAmt <= 0.0) { duckEnv = 0.0; return 1.0; }
            const double x = std::max (std::abs (inL), std::abs (inR));
            duckEnv = x > duckEnv ? duckAtkC * duckEnv + (1.0 - duckAtkC) * x : duckRelC * duckEnv + (1.0 - duckRelC) * x;
            duckRef = std::max (duckEnv, duckRef * duckRefC);
            const double rel = duckEnv / std::max (duckRef, 0.02);
            const double t = std::min (1.0, std::max (0.0, (rel - 0.15) / 0.5));
            return 1.0 - duckAmt * (1.0 - 0.126) * t * t * (3.0 - 2.0 * t);   // down to -18 dB
        }

        // Weight of the reading at phase p (the other reading, half a turn on, has the rest): 1 for most of the turn, with a raised-cosine
        // crossfade of width e at each end. e = 0.5 is the old Hann blend.
        static inline double trapGain (double p, double e)
        {
            if (e >= 0.5) return hann01 (p);
            if (p < e) return 0.5 - 0.5 * std::cos (pi * p / e);
            if (p <= 0.5) return 1.0;
            if (p < 0.5 + e) return 0.5 + 0.5 * std::cos (pi * (p - 0.5) / e);
            return 0.0;
        }

        // The voice's read of the input: a pair or triple of crossfading taps (the pitch shift), or, when the voice is not
        // shifted at all (Pitch Spread and Wobble both 0), one plain read at the taps' average delay. Standing still the taps
        // would only make a comb filter and a hollow, delayed sound; a plain read keeps the voice's timing and stays clean.
        inline double voiceTaps (const Voice& v, bool three, bool cubic, double phi) const { return voiceTapsAt (v, three, cubic, phi, v.delay, v.src); }

        // A voice's reading, with the crossfade from its old reading while it re-seats (2.0.1).
        inline double readVoice (Voice& v, bool three, bool cubic, double phi)
        {
            double sv = voiceTaps (v, three, cubic, phi);
            if (v.xf > 0.0)
            {
                const double so = voiceTapsAt (v, three, cubic, phi, v.xfDelay, v.xfSrc);
                const double w = v.xf;   // equal power: two readings far apart in time are not alike
                sv = sv * sin01 (0.25 * (1.0 - w)) + so * sin01 (0.25 * w);
                v.xf = std::max (0.0, v.xf - xfStepK);
            }
            return sv;
        }

        inline double voiceTapsAt (const Voice& v, bool three, bool cubic, double phi, double delay, int src) const
        {
            const double vw = v.win;
            const double plain = (v.still > 0.0) ? tapReadS (src, true, delay + 0.5 * vw) : 0.0;
            if (v.still >= 1.0) return plain;

            if (cleanVoices)
            {
                // One reading carries the voice; the other takes over only for a few ms when the first has to hop back by a
                // grain (the pitch shift). Two readings blended all the time make a comb filter that barely moves for a small shift.
                const double g = trapGain (phi, v.xfE);
                double q = phi + 0.5;
                if (q >= 1.0) q -= 1.0;
                const double a = g > 0.0 ? tapReadS (src, cubic, delay + phi * vw) : 0.0;
                const double b = g < 1.0 ? tapReadS (src, cubic, delay + q * vw) : 0.0;
                const double mc = a * g + b * (1.0 - g);
                return v.still > 0.0 ? mc + (plain - mc) * v.still : mc;
            }
            const double s1 = tapReadS (src, cubic, delay + phi * vw);
            double ph2 = phi + (three ? 0.33333333 : 0.5);
            if (ph2 >= 1.0) ph2 -= 1.0;
            const double s2 = tapReadS (src, cubic, delay + ph2 * vw);
            const double g1 = hann01 (phi);
            double m;
            if (three)
            {
                double ph3 = phi + 0.66666667;
                if (ph3 >= 1.0) ph3 -= 1.0;
                const double s3 = tapReadS (src, cubic, delay + ph3 * vw);
                m = (s1 * g1 + s2 * hann01 (ph2) + s3 * hann01 (ph3)) * 0.66666667;
            }
            else m = s1 * g1 + s2 * (1.0 - g1);
            return v.still > 0.0 ? m + (plain - m) * v.still : m;
        }

        static inline uint32_t xs32 (uint32_t& x) { x ^= x << 13; x ^= x >> 17; x ^= x << 5; return x; }

        static inline double readRing (const std::vector<double>& buf, int size, int pos, double d)
        {
            double rp = pos - d;
            while (rp < 0.0) rp += size;
            const int ri = (int) rp;
            const double fr = rp - ri;
            return buf[(size_t) (ri & (size - 1))] * (1.0 - fr) + buf[(size_t) ((ri + 1) & (size - 1))] * fr;
        }

        static inline double allpass (std::vector<double>& buf, int& pos, int len, double x, double g)
        {
            const double bo = buf[(size_t) pos];
            const double v = x - g * bo;
            buf[(size_t) pos] = v;
            if (++pos >= len) pos = 0;
            return bo + g * v;
        }

        // 8-line feedback delay network with a Householder mix: dense and smooth,
        // with slowly moving delay lengths so nothing rings.
        inline void fdnProcess (double in, double& outL, double& outR, double* lines = nullptr)
        {
            double o[NF];
            double sum = 0.0;
            for (int i = 0; i < NF; ++i)
            {
                double ph = fdnPh[i] + fdnInc[i];
                if (ph >= 1.0) ph -= 1.0;
                fdnPh[i] = ph;
                const double d = fdnLen[i] + fdnModDepth * (1.0 + sin01 (ph));
                double x = readRing (fdn[(size_t) i], FB, fdnW, d);
                fdnLp[(size_t) i] = fdnDampC * fdnLp[(size_t) i] + (1.0 - fdnDampC) * x;   // air absorption per pass
                o[i] = fdnLp[(size_t) i] * fdnG[i];
                sum += o[i];
            }
            const double hh = sum * (2.0 / NF);
            for (int i = 0; i < NF; ++i)
            {
                const double inj = in * ((i & 1) ? -0.5 : 0.5);
                fdn[(size_t) i][(size_t) fdnW] = (o[i] - hh) + inj;
            }
            if (++fdnW >= FB) fdnW = 0;

            outL = (o[0] - o[2] + o[4] - o[6] + 0.5 * (o[1] - o[7])) * 0.55;
            outR = (o[1] - o[3] + o[5] - o[7] + 0.5 * (o[2] - o[4])) * 0.55;
            if (lines != nullptr) for (int i = 0; i < NF; ++i) lines[i] = o[i];
        }

        inline void smoothStep()
        {
            sArmy += (armyLin - sArmy) * smK;   sDry += (dryAmt - sDry) * smK;      sMake += (makeupLin - sMake) * smK;
            sRev += (revSend - sRev) * smK;     sEcho += (echoAmt - sEcho) * smK;    sSwarm += (swarmEff - sSwarm) * smK;
            sSmear += (smearEff - sSmear) * smK; sForest += (forestK - sForest) * smK; sCrowd += (crowdEff - sCrowd) * smK;
            {
                bool act = layToneOn;
                for (size_t l = 0; l < (size_t) kNumLayers; ++l)
                {
                    layG[l] += (layGT[l] - layG[l]) * smK;
                    if (std::abs (layG[l] - layGT[l]) < 1.0e-6) layG[l] = layGT[l];
                    if (layG[l] != 1.0) act = true;
                }
                layActive = act;
            }
            sMur += (muEff - sMur) * smK;       sEchoT += (echoSamp - sEchoT) * smEK;   // Echo Time glides like a tape
        }

        // Grit: the rational tanh. With a high drive it is first-order antiderivative anti-aliased (the integral is closed form),
        // so the harmonics the drive makes do not fold back below Nyquist at 44.1 / 48 kHz.
        static inline double satF (double x)
        {
            x = std::abs (x);
            return x < 3.0 ? x * x * (1.0 / 18.0) + (4.0 / 3.0) * std::log (3.0 + x * x)
                           : 0.5 + (4.0 / 3.0) * std::log (12.0) + (x - 3.0);
        }
        inline double satV (Voice& v, double x)
        {
            if (v.drv <= 1.0) { v.adOk = false; return x; }   // Grit 0: the voice is not saturated at all
            if (v.drv < 2.5) { v.adOk = false; return sat (x); }
            const double F = satF (x);
            double y;
            if (! v.adOk) { y = sat (x); v.adOk = true; }
            else
            {
                const double dx = x - v.adx;
                y = std::abs (dx) > 1.0e-6 ? (F - v.adF) / dx : sat (0.5 * (x + v.adx));
            }
            v.adx = x; v.adF = F;
            return y;
        }

        void controlUpdate()
        {
            rallyUpdate();
            const int nvSp = spatial.channels();
            int hiV = 0;
            for (int vc = 0; vc < NV; ++vc)
            {
                auto& v = voices[(size_t) vc];
                if (v.gain > 0.0005)
                {
                    double lph = v.lfoPh + v.lfoInc * ctlN;
                    if (lph >= 1.0) lph -= 1.0;
                    v.lfoPh = lph;
                    const double cents = v.pitch + sin01 (lph) * wobble * (v.kind >= 2 ? 0.6 : 1.0);
                    v.phiInc = (1.0 - std::pow (2.0, cents / 1200.0)) / v.win;
                    v.stillT = (cents == 0.0) ? 1.0 : 0.0;
                    v.still += (v.stillT - v.still) * 0.15;
                    if (v.still > 0.995) v.still = 1.0; else if (v.still < 0.005) v.still = 0.0;

                    // Babble: a hop to another moment of the input every half second to two seconds
                    if (babbleOn)
                    {
                        if (--v.babT <= 0)
                        {
                            const double span = babbleAmt * 0.007 * (chantOn ? 1.0 - 0.8 * chantLock : 1.0) * sr;   // up to 0.7 s
                            v.babOff = (xs32 (v.babRng) * (1.0 / 4294967296.0)) * span;
                            v.babT = std::max (1, (int) ((0.5 + 1.5 * (xs32 (v.babRng) * (1.0 / 4294967296.0))) * sr / ctlN));
                            v.babJump = true;
                        }
                    }
                    else if (v.babOff != 0.0) { v.babOff = 0.0; v.babJump = true; }
                    const double tgtD = std::min (v.delayT + v.babOff, (double) BUF - 0.12 * sr - 8.0);

                    double dd = tgtD - v.delay;
                    v.dInc = 0.0;
                    if ((std::abs (dd) > 0.04 * sr || v.src != v.srcT) && ! v.babJump && v.xf <= 0.0)
                    {
                        // 2.0.1: a re-seat (Charge, Timing or Depth moved far, or a new recruit) crossfades from the old reading
                        // instead of dipping the voice out (a sweep of Charge used to drop each soldier for ~10 ms)
                        v.xfDelay = v.delay; v.xfSrc = v.src; v.xf = 1.0;
                        v.delay = tgtD; v.src = v.srcT;
                        ++reseats;
                    }
                    else if (std::abs (dd) > 0.04 * sr || v.babJump || v.src != v.srcT)
                    {
                        v.duck = std::min (v.duck + 0.12, 1.0);
                        if (v.duck >= 1.0) { v.delay = tgtD; v.babJump = false; v.src = v.srcT; ++dropouts; }
                    }
                    else
                    {
                        v.duck = std::max (v.duck - 0.06, 0.0);
                        v.dInc = std::max (std::min (dd * 0.05, 1.5 * ctlN / 16.0), -1.5 * ctlN / 16.0) / ctlN;
                    }

                    v.lvlC  += (v.lvlT  - v.lvlC)  * 0.15;
                    v.panLC += (v.panLT - v.panLC) * 0.15;
                    v.panRC += (v.panRT - v.panRC) * 0.15;
                    v.lpC   += (v.lpT   - v.lpC)   * 0.15;

                    double aph = v.amPh + v.amInc * ctlN;
                    if (aph >= 1.0) aph -= 1.0;
                    v.amPh = aph;
                    const double fl = 1.0 + amDepth * sin01 (aph);

                    const double dk = 1.0 - v.duck;
                    v.outL = v.lvlC * fl * v.panLC * dk;
                    v.outR = v.lvlC * fl * v.panRC * dk;
                    if (nvSp > 2) { v.outG = v.lvlC * fl * dk; sk::approach (v.panCur, v.panTgt, 0.15, nvSp); }
                    if (v.binA == v.binAT && v.binB == v.binBT) { v.wA += (v.wAT - v.wA) * 0.15; v.wB += (v.wBT - v.wB) * 0.15; }
                    else { v.binA = v.binAT; v.binB = v.binBT; v.wA = v.wAT; v.wB = v.wBT; }
                    hiV = vc + 1;
                }
                else
                {
                    v.delay = std::min (v.delayT + v.babOff, (double) BUF - 0.12 * sr - 8.0);
                    v.babJump = false;
                    v.dInc = 0.0;
                    v.src = v.srcT;
                    v.xf = 0.0;
                    v.lvlC  = v.lvlT;
                    v.panLC = v.panLT;
                    v.panRC = v.panRT;
                    v.lpC   = v.lpT;
                    v.panCur = v.panTgt;
                    v.binA = v.binAT; v.binB = v.binBT; v.wA = v.wAT; v.wB = v.wBT;
                }
            }
            loopN = hiV;
            if (spatial.binaural())
            {
                const double reach = (75.0 + 105.0 * wrap) * pi / 180.0;
                const double d = std::max (0.3, distM + depthM * 0.5);
                for (int k = 0; k < NBIN; ++k) binObj[(size_t) k].set (binAz (k, reach), 0.0, d);
            }
        }

        void rebuildVoices()
        {
            // Band centres: spread across the field in a shuffled order
            double bandPan[MaxBands], bandD[MaxBands], bandT[MaxBands];
            for (int b = 0; b < nBands; ++b)
            {
                int rank = 0;
                for (int c = 0; c < nBands; ++c)
                    if (bandOrder[c] < bandOrder[b]) ++rank;
                bandPan[b] = -0.9 + 1.8 * (rank + 0.5) / nBands + (bandJit[b] - 0.5) * 0.6 / nBands;
                bandD[b]   = bandDepth[b];
                bandT[b]   = bandTime[b];
            }
            const double bs = nBands > 1 ? bandSpread : 0.0;

            for (int vi = 0; vi < NV; ++vi)
            {
                auto& v = voices[(size_t) vi];
                const int band = (vi * 5 + vi / 7) % nBands;

                const bool isG = vi >= GB && vi < UB;
                const bool isU = vi >= UB;
                const bool isDeep = ! isG && ! isU && v.rDeep < deepAmt;

                // Position: free, or gathered into its band
                double depthFrac = v.rDepth;
                double pan = v.rPan * width;
                if (bs > 0.0)
                {
                    depthFrac = depthFrac + (std::min (1.0, std::max (0.0, bandD[band] + (v.rDepth - 0.5) * 0.22)) - depthFrac) * bs;
                    pan = pan + (std::max (-1.0, std::min (1.0, bandPan[band] * width + v.rPan * 0.14)) - pan) * bs;
                }
                if (isG) depthFrac = std::min (1.0, depthFrac * 0.6 + 0.4);   // giants stand at the back

                const double depthOff = depthFrac * depthM;
                const double totD = distM + depthOff;
                v.totD = totD;
                v.panEff = pan;

                const double semis = isG ? -1200.0 : (isU ? 1200.0 : (isDeep ? -1200.0 : 0.0));
                const double tfac = std::pow (2.0, semis / 1200.0);
                v.kind = isG ? 2 : (isU ? 3 : (isDeep ? 1 : 0));
                v.win = sr * (isG ? 0.075 : (isU ? 0.034 : (isDeep ? 0.06 : 0.05))) * (0.85 + 0.3 * v.rHp);
                v.pitch = semis + v.rPitch * pitchSpread * (isU ? 1.4 : (isG ? 0.7 : 1.0));
                {
                    // the crossfade lasts about 12 ms at the fastest the voice's pitch can move (Pitch Spread and Wobble together)
                    const double cmax = std::abs (v.pitch) + wobble * (v.kind >= 2 ? 0.6 : 1.0);
                    const double rmax = std::max (std::abs (1.0 - std::pow (2.0, cmax / 1200.0)), std::abs (1.0 - std::pow (2.0, -cmax / 1200.0)));
                    v.xfE = std::min (0.5, 0.012 * sr * rmax / v.win);
                }

                // Reaction time
                double tMs;
                if (chantOn)
                {
                    // Groups spaced evenly across the spread; the lock squeezes each group to unison
                    const int grp = vi % nGroups;
                    const double centre = nGroups > 1 ? (double) grp / (nGroups - 1) * timeSpread : 0.0;
                    const double within = std::pow (1.0 - chantLock, 1.5) * (timeSpread / nGroups) * 0.9 + 4.0;
                    tMs = centre + v.rTime * within;
                }
                else
                {
                    double ru = v.rTime;
                    if (tShape == 1) ru = std::pow (ru, 2.6);
                    else if (tShape == 2) ru = 0.8 * depthFrac + 0.2 * ru;
                    else if (tShape == 3) ru = 0.8 * (pan / std::max (width, 0.05) + 1.0) * 0.5 + 0.2 * ru;
                    else if (tShape == 4) ru = (std::floor (ru * 4.0) + 0.3 * frac (ru * 4.0)) / 4.0;
                    else if (tShape == 5) { ru = frac (v.rLfo * 7.31 + v.rAm * 3.17); ru = ru * ru * (3.0 - 2.0 * ru); }
                    tMs = std::max (0.0, ru) * timeSpread;
                }
                tMs += bandT[band] * bs * 260.0;   // dispersed bands answer at different moments
                // Voice Scatter: each voice its own few ms, so unison voices don't comb
                tMs += frac (v.rLfo * 7.77 + v.rAm * 3.33 + vi * 0.6180339887) * scatter;
                v.delayT = std::min ((tMs * 0.001 + depthOff / 343.0) * sr, (double) BUF - 0.12 * sr - 8.0);

                // Distance: level falls off and the top end is absorbed
                // (giants and deep voices carry further: low sound travels)
                const double att = std::pow (1.0 + totD / 25.0, (isG || isDeep) ? -0.42 : -0.55);
                const double layK = isG ? (giantAmt * 0.95 * std::sqrt (std::max (nActive, 1) / (double) std::max (nGiant, 1)))
                                  : (isU ? (upAmt * 0.45 * std::sqrt (std::max (nActive, 1) / (double) std::max (nUp, 1))) : 1.0);
                v.lvlT = att * std::pow (10.0, v.rLvl * 6.0 * toneVar / 20.0) * std::min (std::pow (tfac, 0.3), 1.0) * layK;

                v.panLT = std::cos ((pan + 1.0) * pi * 0.25) * 1.41421356;
                v.panRT = std::sin ((pan + 1.0) * pi * 0.25) * 1.41421356;
                // surround / binaural: the battle line spreads round you with Surround Wrap
                spatial.place (v.panTgt, pan * (75.0 + 105.0 * wrap) * pi / 180.0, 0.0, v.panLT, v.panRT);
                {
                    // binaural: between the two nearest ear-rendered positions
                    const double f = std::max (0.0, std::min (1.0, (pan + 1.0) * 0.5)) * (NBIN - 1);
                    const int a = std::min ((int) f, NBIN - 2);
                    const double t = f - a;
                    v.binAT = a; v.binBT = a + 1;
                    v.wAT = std::cos (t * pi * 0.5); v.wBT = std::sin (t * pi * 0.5);
                }

                const double hpF = isU ? 350.0 : (isG ? 22.0 + 14.0 * v.rHp
                                                 : (isDeep ? 32.0 + 30.0 * v.rHp : (60.0 + v.rHp * 110.0) * std::pow (tfac, 0.5)));
                v.hpC = std::exp (-2.0 * pi * hpF / sr);

                // Timbre: a vowel-ish bump, or a big chest for the giants
                double eqF, eqDb, q = 1.4;
                if (isG)       { eqF = 85.0 + 35.0 * v.rEqF; eqDb = 7.0; q = 0.7; }
                else           { eqF = std::min (500.0 * std::pow (2.0, v.rEqF * 2.6) * szRatio * std::pow (tfac, 0.6), sr * 0.4);
                                 eqDb = v.rEqG * 9.0 * toneVar; }
                const double A = std::pow (10.0, eqDb / 40.0);
                const double w0 = 2.0 * pi * eqF / sr;
                const double cs = std::cos (w0);
                const double al = std::sin (w0) / (2.0 * q);
                const double a0 = 1.0 + al / A;
                v.b0 = (1.0 + al * A) / a0;
                v.b1 = (-2.0 * cs) / a0;
                v.b2 = (1.0 - al * A) / a0;
                v.a1 = (-2.0 * cs) / a0;
                v.a2 = (1.0 - al / A) / a0;

                double lpF = 17000.0 * std::exp (-totD / 55.0) * std::pow (2.0, v.rTone * toneVar * 0.7)
                             * std::sqrt (szRatio) * std::pow (tfac, 0.3);
                lpF = std::max (std::min (lpF, sr * 0.45), 500.0);
                if (isG) lpF = std::min (lpF, 2400.0);
                if (isU) lpF = std::min (lpF, 6000.0);
                if (isDeep) lpF = std::min (lpF, 5500.0);
                v.lpT = std::exp (-2.0 * pi * lpF / sr);

                const double gr = isG ? std::max (gritAmt, 0.25) : gritAmt;
                v.drv  = 1.0 + gr * 6.0 * (0.5 + v.rGrit);
                v.drvC = 1.0 / std::sqrt (v.drv);

                v.lfoInc = (isG ? (2.0 + v.rLfo * 1.5) : (3.5 + v.rLfo * 3.0)) / sr;
                v.amInc  = (0.25 + v.rAm * 1.25) / sr;
            }

            if (snap)
            {
                for (auto& v : voices)
                {
                    v.delay = v.delayT; v.dInc = 0.0;
                    v.lvlC = v.lvlT;
                    v.panLC = v.panLT;
                    v.panRC = v.panRT;
                    v.lpC = v.lpT;
                    v.panCur = v.panTgt;
                    v.binA = v.binAT; v.binB = v.binBT; v.wA = v.wAT; v.wB = v.wBT;
                }
                snap = false;
            }

            dirty = false;
        }

        double sr = 44100.0;
        int BUF = 0, EB = 0, ERB = 0, SB = 0, FB = 0, DB = 0, MB = 0;

        std::vector<double> inBuf, echoL, echoR, erBuf, swBuf, muBuf;
        std::array<std::vector<double>, NF> fdn;
        std::array<std::vector<double>, 4> diff;
        std::array<std::vector<double>, 8> df;
        std::array<std::vector<double>, 2> ea;

        std::array<Voice, NV> voices {};
        std::array<float, kNumParams> last {};
        unsigned int seed = 20240917u;
        bool traitsMade = false, snap = true, dirty = true;

        int wp = 0, ewp = 0, erW = 0, sbp = 0, ctlCnt = 0, loopN = 0, fdnW = 0, mbp = 0;
        std::array<int, 4> diffPos {};
        std::array<int, 8> dfPos {};
        int diffLen[4] = {}, dfLen[8] = {};
        double fdnLen[NF] = {}, fdnPh[NF] = {}, fdnInc[NF] = {}, fdnG[NF] = {};
        std::array<double, NF> fdnLp {};
        double fdnDampC = 0.5, fdnModDepth = 10.0;
        int eaLen[2] = { 16, 16 }, eaPos[2] = { 0, 0 };
        int erDly[12] = {};
        double erGL[12] = {}, erGR[12] = {};
        double swBase[NS] = {}, swInc1[NS] = {}, swInc2[NS] = {}, swPh1[NS] = {}, swPh2[NS] = {}, swDepK[NS] = {};
        double swGL[NS] = {}, swGR[NS] = {};
        double muPh[NM] = {}, muInc[NM] = {}, muOff[NM] = {}, muGL[NM] = {}, muGR[NM] = {};
        double bandJit[MaxBands] = {}, bandDepth[MaxBands] = {}, bandTime[MaxBands] = {}, bandOrder[MaxBands] = {};

        Biquad occPkL, occPkR, occShL, occShR, occGrL, occGrR;

        // tone chain
        sk::Biquad preLo, preMid, preHi, detLo, detHi;
        std::array<PostCh, sk::MaxOut> post8;
        std::array<float, 3> preDb {}, postDb {};
        bool preOn = false, postOn = false, toneDirty = true;
        double tame = 0.6, allowLow = 1.0, allowHigh = 0.5, scatter = 6.0;
        double eLo = 0, eMid = 0, eHi = 0, gLo = 1, gHi = 1, tameEnvK = 0.001, tameDown = 0.001, tameUp = 0.0001;

        // surround / binaural
        sk::Spatial spatial;
        sk::Limiter limiterN;
        sk::Bus bus, revBus;
        sk::Pan swPan[NS], erPan[12], bedL, bedR, echoPanL, echoPanR;
        std::array<Biquad, sk::MaxV> occPkV, occShV, occGrV;

        // binaural: the army rendered at the ears from NBIN positions across its line
        static constexpr int NBIN = 24;
        std::array<sk::BinObj, NBIN> binObj;
        std::array<Biquad, NBIN> occPkB, occShB, occGrB;
        std::array<std::array<sk::Allpass, 4>, NBIN> dfB;
        double binSig[NBIN] = {}, tlB[NBIN] = {}, fLpB[NBIN] = {}, fLp2B[NBIN] = {};
        double binSum() const { double s = 0.0; for (int k = 0; k < NBIN; ++k) s += binSig[k]; return s; }
        static double binAz (int k, double reach) { return -reach + 2.0 * reach * k / (NBIN - 1); }

        // giants' rumble
        sk::Pan rumblePan;
        double lowSum = 0, rbA = 0, rbB = 0, rbEnv = 0, rbPrev = 0, rbFlip = 1, rbS1 = 0, rbS2 = 0, rbS3 = 0, rbSlow = 0;
        double rbG1 = 0, rbG2 = 0, rbBrown = 0, rbC = 0, rbSC = 0, rbRel = 0, rbSlowC = 0, rbGC = 0;
        uint32_t rbSeed = 0x2545F491u;

        // The giants' and deep voices' low end, made to carry: their own
        // 40-150 Hz again, a sub octave below them (an octave divider that
        // follows their level), and a slow ground shake while they sound.
        inline double rumble (double g)
        {
            if (giantAmt + deepAmt < 0.001) return 0.0;
            rbA = rbC * rbA + (1.0 - rbC) * g;
            rbB = rbC * rbB + (1.0 - rbC) * rbA;
            const double lvl = std::abs (rbB);
            rbEnv = lvl > rbEnv ? lvl : rbEnv * rbRel;
            if (rbB > 0.0 && rbPrev <= 0.0) rbFlip = -rbFlip;
            rbPrev = rbB;
            const double sub = rbFlip * rbEnv;
            rbS1 = rbSC * rbS1 + (1.0 - rbSC) * sub;
            rbS2 = rbSC * rbS2 + (1.0 - rbSC) * rbS1;
            rbS3 = rbSC * rbS3 + (1.0 - rbSC) * rbS2;
            rbSlow = rbSlowC * rbSlow + (1.0 - rbSlowC) * rbEnv;
            rbSeed ^= rbSeed << 13; rbSeed ^= rbSeed >> 17; rbSeed ^= rbSeed << 5;
            rbBrown = 0.995 * rbBrown + ((rbSeed >> 8) * (1.0 / 8388608.0) - 1.0) * 0.06;
            rbG1 = rbGC * rbG1 + (1.0 - rbGC) * rbBrown;
            rbG2 = rbGC * rbG2 + (1.0 - rbGC) * rbG1;
            const double carry = 1.0 + std::min (distM / 200.0, 0.75);   // the further, the more of it is low end
            return (rbB * 0.45 + rbS3 * 0.2 + rbG2 * rbSlow * 2.5) * carry;
        }
        std::array<std::array<sk::Allpass, 4>, sk::MaxV> dfV;
        double tlV[sk::MaxV] = {}, fLpV[sk::MaxV] = {}, fLp2V[sk::MaxV] = {}, revLpV[sk::MaxV] = {};
        double wrap = 0.3;

        int nActive = 24, nGroups = 3, nGiant = 0, nUp = 0, tShape = 0, pdSamp = 1, nBands = 1;
        double distM = 30, depthM = 45, pitchSpread = 40, timeSpread = 90, toneVar = 0.7, wobble = 15, width = 0.85;
        double gritAmt = 0.15, revAmt = 0.12, revT = 1.0, echoAmt = 0, echoSamp = 1000, armyLin = 1, dryAmt = 0.1;
        double ceilingLin = 0.89, szRatio = 1, chantLock = 0.7, deepAmt = 0.25, giantAmt = 0, upAmt = 0;
        double forestK = 0.4, airK = 0.6, efbS = 0.6, massK = 0, swarmEff = 0, swDt = 300, crowdEff = 0, smearEff = 0;
        double makeupLin = 1, bandSpread = 0.6;
        double muEff = 0, muSpanS = 2.0, muLpC = 0, muHpC = 0, muEA = 0, muER = 0, agA = 0, agR = 0, agS = 0;
        double amDepth = 0, tiltC = 0, tiltLo = 1, tiltHi = 1, limRelC = 0, echoLpC = 0, echoDiffG = 0.5, revLpC = 0;
        double rhpC = 0, rlpC = 0, erK = 0, emDepth = 0, revSend = 0, forestLpC = 0;
        bool chantOn = false, smallCrowd = false, babbleOn = false;
        double babbleAmt = 0.5;
        int smallMode = 2;
        // smoothed copies of the parameters that act as plain gains (20 ms), and Echo Time (120 ms)
        double sArmy = 1, sDry = 0.1, sMake = 1, sRev = 0, sEcho = 0, sSwarm = 0, sSmear = 0, sForest = 0.4, sCrowd = 0, sMur = 0, sEchoT = 1000;
        double smK = 0.001, smEK = 0.0002, gainK = 0.002;
        int ctlN = 16;
        bool smSnap = true;
        // layers and duck
        double layG[kNumLayers] = { 1, 1, 1, 1 }, layGT[kNumLayers] = { 1, 1, 1, 1 }, layLo[kNumLayers] = { 1, 1, 1, 1 }, layHi[kNumLayers] = { 1, 1, 1, 1 };
        bool layToneOn = false, layActive = false, laySnap = true;
        bool cleanVoices = true, cleanEcho = false;
        double tnLoC = 0.97, tnHiC = 0.6;
        double duckAmt = 0.0, duckEnv = 0.0, duckRef = 0.0, duckAtkC = 0.99, duckRelC = 0.999, duckRefC = 0.99999;

        double echoLpL = 0, echoLpR = 0, ephase = 0, rhpS = 0, rlpS = 0, revLpL = 0, revLpR = 0;
        double muLp1 = 0, muLp2 = 0, muHp = 0, muEnv = 0;
        double tlL = 0, tlR = 0, swD = 0, agcEnv = 0, agcRef = 0;
        double fLpL = 0, fLpR = 0, fLp2L = 0, fLp2R = 0;

        // ===== 2.0: Recruits, Enlist and Rally =====
        struct Head { double pos = 0.0, g = 0.0, dg = 0.0; bool on = false; };
        RecruitBank* bank = nullptr;
        float* rcRing[2 * kMaxRecruits] = {};      // 8..15: ghosts (2.3.0): recruits on their way out
        std::array<std::vector<float>, kMaxRecruits> ghost;
        double ghostLast[kMaxRecruits] = {};
        int ghostLife[kMaxRecruits] = {};
        bool rcBegun[kMaxRecruits] = {};
        double loopG = 0.0;                        // Loop's switch, over 20 ms
        const float* rcData[kMaxRecruits] = {};
        int rcLen[kMaxRecruits] = {}, rcIdx[kMaxRecruits] = {}, rcN = 0;
        double rcStep[kMaxRecruits] = {};
        Head rcA[kMaxRecruits], rcB[kMaxRecruits];
        double rcShare = 1.0;
        bool rcLoop = false;
        double rcFresh = 0.0;          // samples written into the rings since the last restart (they are not cleared)
        double rcLevel = 0.0;          // the recruits' own level (Rally hears it in Loop)
        double xfStepK = 0.001;
        std::array<std::array<sk::Biquad, 3>, kMaxRecruits> rcPre;
        // Velvet Spread
        static constexpr int VG = 8, VGS = 4;      // voice groups: stereo, and surround (each with a decorrelator per channel)
        bool velvetOn = false;
        double velvetG = 0.0;                      // 2.3.0: switched over 20 ms
        bool velvetSnap = true;
        double velvetMix (double wet, double dry) const { return velvetG >= 1.0 ? wet : dry + (wet - dry) * std::max (0.0, velvetG); }
        // once a sample: is the velvet path running?
        bool velvetStep()
        {
            const double t = velvetOn ? 1.0 : 0.0;
            if (velvetSnap) { velvetG = t; velvetSnap = false; }
            if (velvetG == t) return velvetOn;
            if (velvetG == 0.0)                    // coming on: nothing left from the last time, and the bursts fill (28 ms) before the fade
            {
                velvetG = -1.4;
                for (auto& q : vnL) q.clear();
                for (auto& q : vnR) q.clear();
                for (auto& a : vnV) for (auto& q : a) q.clear();
                for (auto& q : vnB) q.clear();
            }
            const double st = 1.0 / (0.02 * sr);
            velvetG = velvetOn ? std::min (1.0, velvetG + st) : std::max (0.0, velvetG - st);
            if (velvetG == 0.0) velvetG = velvetOn ? 1.0e-9 : 0.0;
            return true;
        }
        std::array<Velvet, VG> vnL, vnR;
        double vgL[VG] = {}, vgR[VG] = {};
        std::array<std::array<Velvet, sk::MaxV>, VGS> vnV;
        std::array<sk::Bus, VGS> vgBus;
        std::array<Velvet, NBIN> vnB;
        // the phrase detector (on what the army hears)
        double dtEnv = 0, dtFloor = 0.0005, dtA = 0, dtR = 0, dtFloorUp = 0, dtPeak = 0, dtPeakC = 0;
        bool dtOpen = false;
        int dtHold = 0, dtQuiet = 1 << 30, dtHoldN = 1;
        double rideMs = 0, rideS = 1, rideC = 0, rideK = 0, gF = 0, gfA = 0, gfR = 0;
        // Rally
        double rally = 0, rlEnv = 0, rlRef = 0.2, rlA = 0, rlR = 0, rlRefC = 0, rlK = 0, rlCount = 24, rallyGainK = 0.0001;
        int nLive = 24;
        // Enlist
        std::vector<float> enBuf;
        int enCap = 0, enLen = 0;
        std::vector<float> enPre;                 // 2.3.0: the last 40 ms of your voice before the Pre EQ (it is applied to a take when it plays)
        int enPrePos = 0, enPreN = 0;
        std::atomic<bool> enStop { false };
        std::atomic<int> enState { 0 };

        // Which voices speak with which recruit: a share of the army (spread evenly through it by the golden ratio), each
        // of those taking the recruits in turn. With no recruits every voice reads your input, as in 1.x.
        void assignSources()
        {
            // 2.4.0: dealt in shuffled rounds (every recruit once before any comes twice). Taken in plain turn they fell in step
            // with the places in the line, so a recruit stood at one spot, and some got no soldier at all.
            int order[kMaxRecruits] = {}, dealt = 0;
            uint32_t rs = 0x9E3779B9u;
            for (int vi = 0; vi < NV; ++vi)
            {
                auto& v = voices[(size_t) vi];
                int s = -1;
                if (rcN > 0 && rcShare > 0.0 && frac (vi * 0.6180339887 + 0.23) < rcShare)
                {
                    const int at = dealt++ % rcN;
                    if (at == 0)
                    {
                        for (int k = 0; k < rcN; ++k) order[k] = rcIdx[k];
                        for (int k = rcN - 1; k > 0; --k) std::swap (order[k], order[xs32 (rs) % (uint32_t) (k + 1)]);
                    }
                    s = order[at];
                }
                v.srcT = s;
                if (v.gain <= 0.0005 || (s >= 0 && rcRing[s] == nullptr)) v.src = s;
                if (v.src >= 0 && rcRing[v.src] == nullptr) v.src = s;   // never read a ring that has gone
            }
        }

        void resetRecruitState()
        {
            for (int k = 0; k < kMaxRecruits; ++k)
            {
                rcA[k] = Head {}; rcB[k] = Head {}; rcBegun[k] = false;
                for (auto& q : rcPre[(size_t) k]) q.reset();
            }
            loopG = rcLoop ? 1.0 : 0.0;
            // 2.0.1: the rings are not cleared here (up to 16 MB on the audio thread at every Lock Randomness restart): the
            // voices read nothing older than what has been written since (rcFresh)
            rcFresh = 0.0; rcLevel = 0.0;
            dtEnv = 0.0; dtFloor = 0.0005; dtOpen = false; dtHold = 0; dtQuiet = 1 << 30; dtPeak = 0.0;
            rideMs = 0.0; rideS = 1.0; gF = 0.0;
            rlEnv = 0.0; rlRef = 0.2; rlCount = nActive; nLive = nActive;
            if (enState.load() == 2) enState.store (enLen > (int) (0.1 * sr) ? 3 : 1);
        }

        static inline double readSnd (const float* d, int len, double pos)
        {
            const int i = (int) pos;
            if (i < 0 || i >= len - 1) return 0.0;
            const double f = pos - i;
            const double y0 = d[i], y1 = d[i + 1];
            const double ym = i > 0 ? d[i - 1] : y0, y2 = i + 2 < len ? d[i + 2] : y1;
            const double c1 = 0.5 * (y1 - ym), c2 = ym - 2.5 * y0 + 2.0 * y1 - 0.5 * y2, c3 = 0.5 * (y2 - ym) + 1.5 * (y0 - y1);
            return ((c3 * f + c2) * f + c1) * f + y0;
        }

        // One sample of the 2.0 machinery: the phrase detector, Rally's ear, Enlist's capture and the recruits' rings.
        // None of it touches the sound when nothing is loaded, Rally is 0 and Enlist is idle.
        inline void recruitStep (double x, double dry)
        {
            const double ax = std::abs (x);
            dtEnv = ax > dtEnv ? dtA * dtEnv + (1.0 - dtA) * ax : dtR * dtEnv + (1.0 - dtR) * ax;
            // 2.3.0: the noise floor stands still while a phrase is open (it used to climb until a held shout counted as silence after
            // about 2 s), and a phrase ends 20 dB under its own recent peak
            dtFloor = dtEnv < dtFloor ? dtEnv : (dtOpen ? dtFloor : dtFloor + (dtEnv - dtFloor) * dtFloorUp);
            const double openT = std::max (0.004, dtFloor * 8.0), closeT = std::max (openT * 0.5, dtPeak * 0.1);
            dtPeak = dtOpen ? std::max (dtEnv, dtPeak * dtPeakC) : 0.0;
            bool onset = false, phraseEnd = false;
            if (! dtOpen)
            {
                if (dtQuiet < (1 << 30)) ++dtQuiet;
                if (dtEnv > openT && dtQuiet >= dtHoldN) { dtOpen = true; dtHold = 0; onset = true; }
            }
            else if (dtEnv < closeT)
            {
                if (++dtHold >= dtHoldN) { dtOpen = false; dtQuiet = dtHold; phraseEnd = true; dtFloor = std::max (dtFloor, dtEnv); }
            }
            else dtHold = 0;

            // Rally hears the input too
            const double rx = (rcLoop && rcN > 0) ? std::max (ax, rcLevel) : ax;   // 2.0.1: in Loop, Rally hears the recruits too
            rlEnv = rx > rlEnv ? rlA * rlEnv + (1.0 - rlA) * rx : rlR * rlEnv + (1.0 - rlR) * rx;
            // 2.4.0: your loudest is remembered for about 30 s and starts at a normal speaking level, so a first whisper is a whisper
            rlRef = std::max (std::max (rlEnv, rlRef * rlRefC), 0.02);

            // Enlist: from the phrase's first sound (with 40 ms before it) to its end
            // (2.3.0: the voice before the Pre EQ: the recruits go through it when they play, so a take was equalised twice)
            const int es = enState.load (std::memory_order_relaxed);
            if (es == 1)
            {
                const int cap = (int) enPre.size();
                enPre[(size_t) enPrePos] = (float) dry;
                if (++enPrePos >= cap) enPrePos = 0;
                enPreN = std::min (enPreN + 1, cap);
                if (onset)
                {
                    const int pre = std::min (enPreN, enCap);
                    for (int i = 0; i < pre; ++i) enBuf[(size_t) i] = enPre[(size_t) ((enPrePos - pre + i + cap) % cap)];
                    enLen = pre; enPreN = 0;
                    enStop.store (false, std::memory_order_relaxed);
                    int one = 1; enState.compare_exchange_strong (one, 2);
                }
            }
            else if (es == 2)
            {
                if (enLen < enCap) enBuf[(size_t) enLen++] = (float) dry;
                if (phraseEnd || enLen >= enCap) enState.store (3, std::memory_order_release);
                else if (enStop.exchange (false, std::memory_order_relaxed)) enState.store (enLen > (int) (0.1 * sr) ? 3 : 0, std::memory_order_release);
            }
            else enPreN = 0;

            for (int k = 0; k < kMaxRecruits; ++k)
            {
                if (ghostLife[k] <= 0) continue;
                rcRing[kMaxRecruits + k][(size_t) wp] = (float) (ghostLast[k] *= 0.995);
                if (--ghostLife[k] == 0)
                    for (auto& v : voices)
                    {
                        if (v.src == kMaxRecruits + k) v.src = v.srcT;
                        if (v.xfSrc == kMaxRecruits + k) v.xf = 0.0;
                    }
            }
            if (rcN <= 0) return;
            if (rcFresh < BUF) rcFresh += 1.0;

            // how loud you are while you speak: the recruits follow it
            if (dtOpen && dtHold == 0)   // (2.4.0: not in the pause that ends a phrase)
            {
                if (onset && rideMs < 1.0e-8) rideMs = 0.5 * dtEnv * dtEnv;
                rideMs = rideC * rideMs + (1.0 - rideC) * x * x;
            }
            const double ride = std::max (0.03, std::min (4.0, std::sqrt (rideMs) / kRecruitTargetRms));
            rideS += (ride - rideS) * rideK;
            gF += ((dtOpen ? 1.0 : 0.0) - gF) * (dtOpen ? gfA : gfR);

            const double xfIn = 1.0 / std::max (1.0, 0.002 * sr), xfOut = 1.0 / std::max (1.0, 0.025 * sr);
            const double loopXf = std::max (1.0, 0.03 * sr);
            loopG = std::max (0.0, std::min (1.0, loopG + (rcLoop ? 1.0 : -1.0) / (0.02 * sr)));
            const double drive = loopG >= 1.0 ? 1.0 : (loopG <= 0.0 ? rideS * gF : loopG + (1.0 - loopG) * rideS * gF);
            double lvl = 0.0;
            for (int j = 0; j < rcN; ++j)
            {
                const int k = rcIdx[j];
                Head& a = rcA[k]; Head& b = rcB[k];
                const int len = rcLen[k];
                const double step = rcStep[k];
                if (rcLoop)
                {
                    if (! a.on) { a.on = true; a.pos = rcBegun[k] ? 0.0 : std::fmod (k * 0.37, 1.0) * len; rcBegun[k] = true; a.g = 0.0; a.dg = 1.0 / loopXf; }
                    if (a.pos >= len - 2 - loopXf * step && ! b.on && len > 4 * loopXf * step)
                    {
                        b = a; b.dg = -1.0 / loopXf;
                        a.pos = 0.0; a.g = 0.0; a.dg = 1.0 / loopXf;
                    }
                }
                else if (onset)
                {
                    if (a.on) { b = a; b.dg = -xfOut; }
                    a.on = true; a.pos = 0.0; a.g = 0.0; a.dg = xfIn;
                }
                double val = 0.0;
                for (Head* h : { &a, &b })
                {
                    if (! h->on) continue;
                    val += h->g * readSnd (rcData[k], len, h->pos);
                    h->g = std::max (0.0, std::min (1.0, h->g + h->dg));
                    h->pos += step;
                    if ((h->dg < 0.0 && h->g <= 0.0) || h->pos >= len - 1) h->on = false;
                    // 2.4.0: your phrase is longer than the recruit's line: they say it again (the army fell silent)
                    if (h == &a && ! h->on && h->dg >= 0.0 && ! rcLoop && dtOpen) { h->on = true; h->pos = 0.0; h->g = 0.0; h->dg = xfIn; }
                }
                double y = val * drive;
                if (preOn) { auto& q = rcPre[(size_t) k]; y = q[2].process (q[1].process (q[0].process (y))); }
                rcRing[k][(size_t) wp] = (float) y;
                lvl = std::max (lvl, std::abs (y));
            }
            rcLevel = lvl;
        }

        // Rally: how many of the army's voices are in, from how loud you are against your recent loudest
        void rallyUpdate()
        {
            if (rally <= 0.0 || nActive <= 1) { nLive = nActive; rlCount = nActive; return; }
            const double rel = 20.0 * std::log10 (std::max (rlEnv, 1.0e-6) / rlRef);   // <= 0 dB
            double g = std::max (0.0, std::min (1.0, (rel + 30.0) / 24.0));            // -30 dB: a handful, -6 dB: everyone
            g = g * g * (3.0 - 2.0 * g);
            const double few = std::max (1.0, std::floor (nActive * 0.12 + 0.5));
            const double tgt = nActive - rally * (nActive - (few + (nActive - few) * g));
            rlCount += (tgt - rlCount) * rlK;
            nLive = std::max (1, std::min (nActive, (int) std::lround (rlCount)));
        }
    };
}
