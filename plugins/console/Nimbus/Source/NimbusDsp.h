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
//   Notes (scale or chord) and Rhythm (a gate on the cloud after the feedback tap) work the same in all four.
//   After the cloud: the feedback (back into the buffer, high-passed and soft-clipped), then the reverb (two eight-line FDNs, diffused and modulated,
//   with a pre-delay), Blend (equal power), Output and a look-ahead limiter. The cloud is recorded from the front pair (or, with Fold, the whole room) and placed
//   round the speakers; the other channels pass through dry. Tempo Sync sets the delay time / grain size from the song's tempo; Freeze can wait for a beat or a bar.
// processMulti: in = 8 slots (L R C LFE Ls Rs Lsr Rsr), numIn = 1 (heard as two equal sides), 2, 6 or 8; out = the same slots.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkPlace.h"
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
        enum Command { cmdNone = 0, cmdFire = 1, cmdDischarge = 2 };
        struct GrainView { float lag = 0.0f, prog = 0.0f, amp = 0.0f, pan = 0.0f, len = 0.0f, ang = 0.0f; bool on = false; };
        struct View
        {
            int mode = 0, slots = 2, quality = 0;
            float headFrac = 0.0f, availSec = 0.0f, bufSec = 1.0f, overlap = 0.0f, fire = 0.0f, motionAngle = 0.0f, env = 0.0f, mod1 = 0.0f, mod2 = 0.0f, walk = 0.0f;
            int step = 0, steps = 16, pulses = 5, rotate = 0; bool pattern[32] = {}; bool gate = true;
            bool frozen = false, stereoBuf = true, lofi = false;
            std::array<GrainView, kMaxGrains> gr {};
            std::array<float, kWave> wave {};
            std::array<float, sk::SpecAnalyser::kCols> spec {};
            float inLevel = 0.0f, outLevel = 0.0f;
            float charge = 0.0f, discharge = 0.0f, stability = 0.0f; bool chargeOn = false;
            float live[4] = {}, folLv = 0.0f, rhOpen = 0.0f; bool playing = false; int rhMode = 0, heard = -1;     // 1.26.0: Position, Size, Pitch and Density as they are now, Follow, the Rhythm's gate, the note heard
        };

        //==========================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate; rateM = (double) std::max (1L, std::lround (sr / 48000.0));   // 1 at 44.1 / 48, 2 at 88.2 / 96, 4 at 176.4 / 192 kHz
            cap = (int) (8.0 * sr) + 8192; ringLen = cap;                             // 1.18.0: the ring is always 8 s long; Quality sets how much of it is played
            bufL.assign ((size_t) cap, 0.0f); bufR.assign ((size_t) cap, 0.0f); pcAt.assign ((size_t) (cap / 256 + 2), 0);
            fdn[0].prepare (sr, 2.8, 987123u); fdn[1].prepare (sr, 2.8, 55512u);     // 1.23.0: 2.8, so Room Size reaches its 200 % (the lines used to stop at about 180 %)
            seamCap = std::max (16, (int) (0.010 * sr)); seamL.assign ((size_t) seamCap, 0.0f); seamR.assign ((size_t) seamCap, 0.0f);
            for (auto& r : pre) r.init ((int) (0.25 * sr) + 16);
            fbFc = -1.0; for (auto& b : fbHp) b.highpass (sr, 20.0);
            for (int k = 0; k < 8; ++k) for (int j = 0; j < 4; ++j) { const int base = (k & 1) ? kDiffR[j] : kDiffL[j]; diff[k].ap[j].init (std::max (8, (int) (base * sr / 32000.0 + 0.5))); }
            freezeLp = 0.0; freezeK = 1.0 - sk::timeCoef (1.5, sr); glideOn = false;
            cntS = 0.0; cntRiseK = 1.0 - sk::timeCoef (0.004, sr); cntFallK = 1.0 - sk::timeCoef (0.040, sr);
            for (auto& l : lim) l.prepare (sr, 1.5, 80.0, true);
            wetSpec.prepare (sr); yin.prepare (sr);
            initFft();
            for (int i = 0; i < kNumParams; ++i) pv[(size_t) i] = kParams[i].def;
            cached = false; qualityNow = -1; revCached = false; gSnap = false; ran = false; modePrev = -1; smK = 1.0 - sk::timeCoef (0.010, sr); sizeK = 1.0 - sk::timeCoef (0.150, sr);
            reset();
        }
        void reset()
        {
            std::fill (bufL.begin(), bufL.end(), 0.0f); std::fill (bufR.begin(), bufR.end(), 0.0f);
            wr = 0; filled = 0; frozenWas = false; revHold = 0;
            for (auto& g : grains) g.on = false;
            for (auto& g : tails) g.on = false;
            // 1.23.0: everything that moves by itself starts again too, so a second prepare() renders the same as the first
            rng.seed (24680u); lastReg = -1; frozenLatch = false; qBeat = 0.0; beatIdx = 0; seamN = seamAt = seamLen = 0; spLeft = 0; spCount = 0; lastNrm = 1.0; aOff = aNow = 0.0; difIn = 1.0; texJump = false; preX = 0.0;
            motionAng = 0.0; headLagNow = 0.0; overlapNow = 1.0; xfadeFrac = 0.1; curStep = 0; for (int i = 0; i < 2; ++i) lfoPrev[i] = lfoRnd[i] = 0.0; lastPh = 0.0;
            for (auto& f : fdn) f.reset();
            for (auto& r : pre) r.clear();
            for (auto& b : fbHp) b.reset();
            for (auto& b : texLp) b.reset();
            for (auto& b : texHp) b.reset();
            for (auto& d : diff) d.clear();
            freezeLp = 0.0; cntS = 0.0; tS = 0.0; tapeV = 0.0; glideOn = false;
            for (auto& l : lim) l.reset();
            wetSpec.reset(); yin.reset();
            env = 0.0; duckEnv = 0.0; motionPh = 0.0; lfoPh[0] = lfoPh[1] = 0.0; lfoSh[0] = lfoSh[1] = 0.0; walkV = walkT = 0.0; modTick = 0; gateOpen = true; rearmed = true; burstLeft = 0; burstCd = 0;
            ppqNow = 0.0; lastStep = -1000000; pendingDelay = -1; rhOrigin = 0.0; spawned = 0; trackedPC = 0; std::fill (pcAt.begin(), pcAt.end(), (signed char) 0); rhOpen = 0.0; rhGate = 1.0; rhSwap = 0.0; folTop = -30.0; folLv = 0.0; for (int& x : voiceReg) x = -1;
            countdown = 1.0; drift = 0.0; fbPrev[0] = fbPrev[1] = 0.0; holdL = holdR = 0.0; holdN = 0;
            for (auto& s : sp) s.reset();
            inPk = outPk = 0.0; tick = 0; fireNow = false; fireView = 0.0f; charge = 0.0; dischargeLeft = 0; dischargeCd = 0; dischargeReq = false; dischView = 0.0f; dischargeActive = false; dischargeSpread = 0.0;
        }
        void regenerate (unsigned int) {}
        void setOutput (sk::OutMode, double) {}
        void command (int c) { if (c == cmdFire) fireNow = true; else if (c == cmdDischarge) dischargeReq = true; }
        void setTransport (double bpm, double ppq, bool playing)
        {
            if (bpm >= 1.0 && bpm <= 2000.0) bpmHost = bpm;                           // 1.23.0: was 20 to 400, outside it the last tempo stayed
            if (! std::isfinite (ppq)) ppq = 0.0;
            if (playing && ! playingHost) { rhOrigin = ppq; lastStep = -1000000; }     // where the song started (On Play counts from it)
            playingHost = playing;
            if (playing)
            {
                // 1.23.0: a jump of the playhead (a loop) counts as a beat only when it lands on one
                const double bps = bpmHost / 60.0 / sr;
                if (std::abs (ppq - qBeat) > 0.01 + 4.0 * bps) beatIdx = beatOf (ppq - 0.5 * bps);
                ppqNow = ppq; qBeat = ppq;
            }
        }
        int getLatencySamples() const { return lim[0].latency(); }
        int maxLatencySamples() const { return getLatencySamples(); }

        void setParams (const float* v)
        {
            if (cached && std::memcmp (v, last, sizeof last) == 0) return;
            std::memcpy (last, v, sizeof last); cached = true;
            for (int i = 0; i < kNumParams; ++i) pv[(size_t) i] = v[i];
            mode = std::clamp ((int) (v[pMode] + 0.5f), 0, 3);
            stability = v[pStability] * 0.01; chargeTime = v[pChargeTime]; dischAmt = v[pDischarge] * 0.01; dischAuto = v[pDischargeAuto] > 0.5f;
            position = v[pPosition] * 0.01; size = v[pSize] * 0.01; pitch = v[pPitch]; density = v[pDensity] * 0.01; texture = v[pTexture] * 0.01;
            scatter = v[pScatter] * 0.01; jitter = v[pJitter] * 0.01; reverseP = v[pReverse] * 0.01; quant = std::clamp ((int) (v[pQuant] + 0.5f), 0, 12); rhLen = v[pRhLen] * 0.01; folAuto = v[pFolAuto] > 0.5f; rhDry = v[pRhDry] > 0.5f;
            spread = v[pSpread] * 0.01; inG = sk::dbToLin (v[pGain]); feedback = v[pFeedback] * 0.01; mix = v[pMix] * 0.01;
            frozenReq = v[pFreeze] > 0.5f; syncOn = v[pSync] > 0.5f; syncNote = std::clamp ((int) (v[pNote] + 0.5f), 0, 7); freezeQ = std::clamp ((int) (v[pFreezeQ] + 0.5f), 0, 2); foldIn = v[pFold] > 0.5f;
            {
                // 1.23.0: a change of mode or of Clouds Texture crosses over (it cut the grains, the filters and the smear off at once, or let the old mode's grains
                // sound on at the wrong level: up to 11 dB louder for a second)
                const bool ct = v[pCloudsTex] > 0.5f;
                if (modePrev < 0) { fMix = ct && (mode == 1 || mode == 2) ? 1.0 : 0.0; texJump = false; aOff = 0.0; texFirst = true; for (auto& b : texLp) b.reset(); for (auto& b : texHp) b.reset(); for (auto& d : diff) d.clear(); }
                else if (ct != cloudsTex || mode != modePrev) texJump = true;
                if (modePrev >= 0 && mode != modePrev)
                {
                    retireAll (modePrev, (int) (0.020 * sr)); countdown = 1.0; cntS = 0.0; lastReg = -1;
                    if (modePrev == 3) spLeft = kFftN;
                    if (mode == 3) spCount = 0;
                }
                cloudsTex = ct; modePrev = mode;
            }
            delGlideMs = v[pDelGlide];
            { const double fc = 20.0 + 100.0 * feedback * feedback; if (fc != fbFc) { fbFc = fc; for (auto& b : fbHp) b.highpass (sr, fc); } }       // 1.19.0: after Clouds, 20 Hz at no feedback up to 120 Hz at full (it was 140 Hz)
            setTexFilters();
            const int q = std::clamp ((int) (v[pQuality] + 0.5f), 0, kQualities - 1);
            if (q != qualityNow)
            {
                const int newLen = std::min (cap, (int) (kQualitySeconds[q] * sr));
                if (qualityNow < 0) { wr = 0; filled = 0; std::fill (bufL.begin(), bufL.end(), 0.0f); std::fill (bufR.begin(), bufR.end(), 0.0f); for (auto& g : grains) g.on = false; }
                // 1.18.0: a new Quality keeps all that is recorded, with nothing moved: the ring stays 8 s long, so the grains read on (before, a shorter
                // Quality rotated and copied the buffer on the audio thread, up to 11 ms at 192 kHz, and stopped the grains outside what was kept: a click)
                // 1.23.0: the spectrum plays on too (it was cut off), and the first held sample of a lo-fi Quality is a new one
                qualityNow = q; bufLen = newLen; stereoBuf = kQualityStereo[q]; lofiLvl = kQualityLofi[q]; lofi = lofiLvl > 0; holdN = 0;
            }
            rev = v[pReverb] * 0.01;
            revSizeT = v[pRevSize] * 0.01 * 1.3; revTimeT = v[pRevTime]; revDampHz = 20000.0 * std::pow (0.07, v[pRevDamp] * 0.01); revModT = 0.3 + 2.4 * v[pRevMod] * 0.01;
            if (! gSnap || ! ran) { revSizeS = revSizeT; revTimeV = revTimeT; revModV = revModT; }
            setFdn();
            for (auto& f : fdn) f.setDiffusion (0.72);
            preSamples = v[pRevPre] * 0.001 * sr;
            outG = sk::dbToLin (v[pOutput]);
            for (auto& l : lim) l.setCeiling (sk::dbToLin (v[pCeiling]));
            // page 2
            motionMode = std::clamp ((int) (v[pMotion] + 0.5f), 0, 2); motionRate = 0.03 * std::pow (40.0, v[pMotionRate] * 0.01); distance = v[pDistance] * 0.01; rearLin = sk::dbToLin (v[pRearLvl]);
            lfoTgt[0] = std::clamp ((int) (v[pL1Tgt] + 0.5f), 0, 3); lfoShape[0] = std::clamp ((int) (v[pL1Shape] + 0.5f), 0, 4); lfoRate[0] = v[pL1Rate]; lfoDepth[0] = v[pL1Depth] * 0.01;
            lfoTgt[1] = std::clamp ((int) (v[pL2Tgt] + 0.5f), 0, 3); lfoShape[1] = std::clamp ((int) (v[pL2Shape] + 0.5f), 0, 4); lfoRate[1] = v[pL2Rate]; lfoDepth[1] = v[pL2Depth] * 0.01;
            wkTgt = std::clamp ((int) (v[pWkTgt] + 0.5f), 0, 3); wkSpeed = 0.05 * std::pow (60.0, v[pWkSpeed] * 0.01); wkDepth = v[pWkDepth] * 0.01;
            rhMode = std::clamp ((int) (v[pRhMode] + 0.5f), 0, 3); rhSteps = std::clamp ((int) (v[pRhSteps] + 0.5f), 1, 32); rhPulses = std::clamp ((int) (v[pRhPulses] + 0.5f), 0, rhSteps);
            rhRot = std::clamp ((int) (v[pRhRotate] + 0.5f), 0, 31); rhRate = std::clamp ((int) (v[pRhRate] + 0.5f), 0, 6); rhSwing = v[pRhSwing] * 0.01; rhSkip = v[pRhSkip] * 0.01;
            folAmt = v[pFolAmt] * 0.01; folAtk = sk::timeCoef (v[pFolAtk] * 0.001, sr); folRel = sk::timeCoef (v[pFolRel] * 0.001, sr); folThr = sk::dbToLin (v[pFolThr]); folTgt = std::clamp ((int) (v[pFolTgt] + 0.5f), 0, 2); trig = std::clamp ((int) (v[pTrig] + 0.5f), 0, 2);
            chord = std::clamp ((int) (v[pChord] + 0.5f), 0, 7); chordRoot = std::clamp ((int) (v[pRoot] + 0.5f), 0, 11); chordOct = v[pChordSpread] * 0.01; followPitch = v[pFollowPitch] * 0.01;
            rvWidth = v[pRvWidth] * 0.01; rvRear = sk::dbToLin (v[pRvRear]); rvDuck = v[pRvDuck] * 0.01; rvPlace = std::clamp ((int) (v[pRvPlace] + 0.5f), 0, 2);
            if (! gSnap || ! ran) { mixS = mix; outS = outG; inGS = inG; fbS = feedback; revS = rev; rvWidthS = rvWidth; rvDuckS = rvDuck; foldS = foldIn ? 1.0 : 0.0; monoS = stereoBuf ? 0.0 : 1.0; rvPlaceGains (rvFs, rvBs, rvCs); preCur = preNew = preSamples; preX = 0.0; gSnap = true; }
            position0 = position; size0 = size; pitch0 = pitch; density0 = density;
            modUpdate (false);                                                    // 1.18.0: the new knob values at once, without moving the LFOs and the Walk on
        }

        //==========================================================================
        void fillView (View& v) const
        {
            v.mode = mode; v.slots = slotsUsed; v.quality = qualityNow < 0 ? 0 : qualityNow; v.frozen = frozen; v.stereoBuf = stereoBuf; v.lofi = lofi;
            const double av = (double) avail();
            v.availSec = (float) (av / sr); v.bufSec = (float) (bufLen / sr);
            v.headFrac = av > 1.0 ? (float) std::clamp (headLagNow / av, 0.0, 1.0) : 0.0f;
            v.overlap = (float) overlapNow; v.fire = fireView; v.motionAngle = (float) motionAng; v.env = (float) std::min (1.0, env * 2.0); v.mod1 = (float) modV1; v.mod2 = (float) modV2; v.walk = (float) walkV;
            v.charge = (float) charge; v.discharge = dischView; v.stability = (float) stability; v.chargeOn = chargeTime > 0.0f; v.step = curStep; v.steps = rhSteps; v.pulses = rhPulses; v.rotate = rhRot; v.gate = gateOpen;
            for (int i = 0; i < 32; ++i) v.pattern[i] = i < rhSteps && rhPulses > 0 && ((((i + rhRot) % rhSteps) * rhPulses) % rhSteps) < rhPulses;
            for (int i = 0; i < kMaxGrains; ++i)
            {
                const Grain& g = grains[(size_t) i]; auto& o = v.gr[(size_t) i];
                o.on = g.on;
                if (g.on && av > 1.0)
                {
                    double lag = (double) wr - g.src; while (lag < 0.0) lag += ringLen; while (lag >= ringLen) lag -= ringLen;
                    o.lag = (float) std::clamp (lag / av, 0.0, 1.0); o.ang = (float) g.ang; o.prog = (float) g.age / (float) std::max (1, g.len); o.amp = (float) std::min (1.0, g.amp * 1.2); o.pan = (float) g.pan;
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
                    int idx = wr - a + s; while (idx < 0) idx += ringLen; while (idx >= ringLen) idx -= ringLen;
                    pk = std::max (pk, std::abs (bufL[(size_t) idx]));
                }
                v.wave[(size_t) c] = std::min (1.0f, pk);
            }
            v.live[0] = (float) position; v.live[1] = (float) size; v.live[2] = (float) pitch; v.live[3] = (float) density; v.folLv = (float) folLv; v.rhOpen = rhMode != 0 ? (float) rhGate : 1.0f; v.playing = playingHost; v.rhMode = rhMode; v.heard = yin.voiced ? trackedPC : -1;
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
            // 1.23.0: a mono input plays as a stereo one with both sides the same: the kit's mono input goes to a stereo track (the right side was silent)
            const double twin[2] = { in[0], in[0] };
            const int n = numIn >= 8 ? 8 : (numIn >= 6 ? 6 : 2);
            if (numIn < 2) in = twin;
            slotsUsed = numIn < 2 ? 1 : n; outSlots = n >= 6 ? n : 2;
            ++tick;
            // Freeze waits for the beat or the bar when asked to (the song's position, or a clock at its tempo when stopped)
            // 1.23.0: the beat's number is kept from sample to sample; a beat that fell exactly between two of the host's blocks was often missed
            { const double bps = bpmHost / 60.0 / sr; qBeat += bps;
              const long long bt = beatOf (qBeat + 0.01 * bps), was = beatIdx; beatIdx = bt;
              if (freezeQ == 0) frozenLatch = frozenReq;
              else if (frozenLatch != frozenReq && bt != was && (freezeQ == 1 || bt % 4 == 0)) frozenLatch = frozenReq; }
            frozen = isFrozen();
            if (frozen != frozenWas)
            {
                guardEnds();                                                      // 1.18.0: grains that would run into the write head fade out first
                if (frozen) { seamN = 0; seamLen = 0; }
                else
                {
                    seamLen = seamN; seamAt = 0;                                  // 1.23.0: the recording goes on with a crossfade (it left a click in the buffer)
                    if (mode == 2) { retireAll (2, (int) (0.020 * sr)); countdown = 1.0; }     // 1.23.0: the delay is back at once (the loop played on to its end, up to 8 s)
                }
            }
            frozenWas = frozen;
            double inL = in[0], inR = in[1];
            foldS = glide (foldS, foldIn ? 1.0 : 0.0);
            if (foldS > 0.0 && n >= 6)       // the centre and the surrounds go into the cloud too
            {
                const double c = 0.7071 * in[2];
                const double fl = 0.62 * (in[0] + c + 0.7071 * in[4] + (n >= 8 ? 0.7071 * in[6] : 0.0));
                const double fr = 0.62 * (in[1] + c + 0.7071 * in[5] + (n >= 8 ? 0.7071 * in[7] : 0.0));
                if (foldS >= 1.0) { inL = fl; inR = fr; } else { inL += foldS * (fl - inL); inR += foldS * (fr - inR); }
            }
            // 1.23.0: what the cloud hears stops at +36 dBFS, so one broken sample cannot ring in the buffer, the followers and the reverb for a long time
            inL = std::clamp (inL, -64.0, 64.0); inR = std::clamp (inR, -64.0, 64.0);
            const double mono = 0.5 * (inL + inR);
            // ---- the input's level (the follower), its pitch, the motion of the room, the modulators
            { const double l = std::abs (mono); env = l > env ? folAtk * env + (1.0 - folAtk) * l : folRel * env + (1.0 - folRel) * l; }
            // ---- Charge: fills while there is sound, leaks when quiet; released in a burst by FIRE or when full
            if (chargeTime > 0.0f)
            {
                const double dt = 1.0 / sr;
                if (env > 0.03) charge += dt / (double) chargeTime; else charge -= dt / ((double) chargeTime * 3.0);
                charge = std::clamp (charge, 0.0, 1.0);
                if ((charge >= 1.0 && dischAuto) || (dischargeReq && charge > 0.02))
                {
                    dischargeLeft = 6 + (int) (charge * dischAmt * 30.0); dischargeSpread = 3.0 + dischAmt * charge * 12.0; dischargeCd = 0; dischView = 1.0f; charge = 0.0;
                }
                dischargeReq = false;
            }
            else
            {
                charge = 0.0;
                if (dischargeReq) { dischargeLeft = 6 + (int) (0.3 * dischAmt * 30.0); dischargeSpread = 3.0 + dischAmt * 0.3 * 12.0; dischargeCd = 0; dischView = 1.0f; }   // 1.18.0: FIRE with Charge off: a small burst
                dischargeReq = false;
            }
            dischView *= 0.9997f;
            duckEnv += (std::abs (mono) - duckEnv) * (std::abs (mono) > duckEnv ? 0.01 : 0.0006) / rateM;    // 1.23.0: the same speed at every sample rate
            if (followPitch > 0.0) { yin.push (mono); if ((tick & 255) == 0 && yin.voiced && yin.conf > 0.6 && yin.f0 > 30.0) { const int pc = ((int) std::lround (12.0 * std::log2 (yin.f0 / 261.6255653)) % 12 + 12) % 12; trackedPC = pc; }
              if ((tick & 255) == 0 && ! frozen) for (int k = 0; k <= (int) (0.055 * sr) / 256; ++k) pcAt[(size_t) (wrapI (wr - k * 256) / 256)] = (signed char) trackedPC; }
            if ((modTick++ & 31) == 0) modUpdate (true);
            if (motionMode == 1) motionPh += motionRate / sr; else if (motionMode == 2) motionPh += motionRate / sr * 0.5;
            if (motionPh > 1.0e6) motionPh = 0.0;
            motionAng = motionMode == 1 ? std::fmod (motionPh, 1.0) * 360.0 : (motionMode == 2 ? 80.0 * std::sin (motionPh * 6.283185307179586) : 0.0);
            // ---- record (the input and the feedback), unless frozen
            {
                inGS += (inG - inGS) * smK;                                        // 1.18.0: In Gain glides
                double xl = inL * inGS + fbPrev[0], xr = inR * inGS + fbPrev[1];
                monoS = glide (monoS, stereoBuf ? 0.0 : 1.0);                         // 1.23.0: crosses over, no step recorded
                if (monoS >= 1.0) { xl = 0.5 * (xl + xr); xr = xl; }
                else if (monoS > 0.0) { const double m = 0.5 * (xl + xr); xl += monoS * (m - xl); xr += monoS * (m - xr); }
                if (lofiLvl == 1) { if ((holdN++ & 1) == 0) { holdL = mulaw (xl); holdR = mulaw (xr); } xl = holdL; xr = holdR; }
                else if (lofiLvl == 2) { if ((holdN++ & 3) == 0) { holdL = crush (xl); holdR = crush (xr); } xl = holdL; xr = holdR; }
                if (frozen) { if (seamN < seamCap) { seamL[(size_t) seamN] = (float) xl; seamR[(size_t) seamN] = (float) xr; ++seamN; } }     // how the sound went on, for the crossfade at the end of the freeze
                else
                {
                    if (seamAt < seamLen) { const double w = (double) (seamAt + 1) / (double) (seamLen + 1); xl = seamL[(size_t) seamAt] * (1.0 - w) + xl * w; xr = seamR[(size_t) seamAt] * (1.0 - w) + xr * w; ++seamAt; }
                    bufL[(size_t) wr] = (float) xl; bufR[(size_t) wr] = (float) xr;
                    if (++wr >= ringLen) wr = 0;
                    if (filled < ringLen) ++filled;
                }
            }
            // ---- the cloud
            for (auto& x : acc) x = 0.0;
            rhHit = rhMode != 0 && avail() >= 64 && rhStep();
            if (rhMode != 0 && (rhLen > 0.0 || mode != 0))
            {
                if (rhHit) { rhOpen = std::max (0.030 * sr, rhLen * kRhBeats[rhRate] * 60.0 / bpmHost * sr); if (mode == 0) countdown = std::min (countdown, 1.0); }
                if (rhOpen > 0.0) rhOpen -= 1.0;
                const bool o = rhOpen > 0.0; rhGate += ((o ? 1.0 : 0.0) - rhGate) * (o ? 1.0 / (0.0015 * sr) : 1.0 / (0.008 * sr));
            }
            else rhGate = glide (rhGate, 1.0);
            if (mode == 3) spectral(); else { granular(); if (spLeft > 0) { spectralOut(); if (--spLeft == 0) for (auto& s : sp) s.reset(); } }
            // ---- 1.19.0 Clouds Texture: Stretch and Looping Delay sweep a low-pass / high-pass with Texture; Density (Granular: Texture above 75 %) smears the cloud
            // through a diffuser. It sits before the feedback tap, as on Clouds, so the feedback carries the filter and the smear too.
            const double fTo = cloudsTex && (mode == 1 || mode == 2) ? 1.0 : 0.0, aTo = ! cloudsTex || mode == 3 ? 0.0 : (mode == 0 ? (texture > 0.75 ? (texture - 0.75) * 4.0 : 0.0) : density);
            if (texJump) { texJump = false; if (! texFirst) { if (aNow <= 0.001 && aTo > 0.001) { difIn = 0.0; for (auto& d : diff) d.clear(); } aOff = aNow - aTo; } }
            texFirst = false; difIn = glide (difIn, 1.0); aOff = glide (aOff, 0.0); aNow = aTo + aOff;     // (an empty diffuser is filled softly)
            if (fMix > 0.0 || fTo > 0.0 || aNow > 0.001)
            {
                if (fMix != fTo) { fMix = glide (fMix, fTo); if (fMix == 0.0) { for (auto& b : texLp) b.reset(); for (auto& b : texHp) b.reset(); } }
                if (fMix > 0.0) for (int k = 0; k < outSlots; ++k) { const double y = texHp[(size_t) k].process (texLp[(size_t) k].process (acc[k])); acc[k] = fMix >= 1.0 ? y : acc[k] + fMix * (y - acc[k]); }
                const double amt = aNow;
                if (amt > 0.001) for (int k = 0; k < outSlots; ++k) acc[k] += amt * (diff[k].process (acc[k] * difIn) - acc[k]);
            }
            // ---- the feedback: the cloud goes round again, without its lows, soft-clipped
            const double cl = acc[0] + 0.5 * (acc[2] + acc[4] + acc[6]), cr = acc[1] + 0.5 * (acc[2] + acc[5] + acc[7]);
            // 1.18.0: Feedback glides, and Stretch's send is divided by its window level (1.5), so 100 % fades in every mode (in Stretch it held for good from about 78 %)
            fbS = glide (fbS, feedback);
            // 1.23.0: and in a surround room by what the fold of the speakers adds (1.26: a stereo grain sits between L, C and R), or the delay held for good from about 76 % (it is about 96 % in stereo)
            const double trimTo = (mode == 1 ? 1.0 / 1.5 : 1.0) * (outSlots > 2 && mode != 3 && stereoBuf ? 1.0 / 1.26 : 1.0);
            fbTrim = ran ? glide (fbTrim, trimTo) : trimTo;
            if (fbS > 0.0) { const double fg = fbS * 1.05 * fbTrim; fbPrev[0] = softClip (fbHp[0].process (cl)) * fg; fbPrev[1] = softClip (fbHp[1].process (cr)) * fg; }
            else { fbPrev[0] = fbPrev[1] = 0.0; }
            double gl = cl, gr = cr; if (rhGate != 1.0) { gl *= rhGate; gr *= rhGate; for (auto& x : acc) x *= rhGate; }
            // ---- the reverb, placed in the room
            // 1.18.0: Reverb, its Width and Duck glide; Room Size glides (about 150 ms); turned to 0 the reverb goes on running (silent) until its tail has died, so it
            // never comes back with an old tail
            // 1.19.0, after Clouds: a frozen buffer cannot take feedback, so Feedback opens the reverb instead (the freeze blooms, over about 1.5 s)
            freezeLp += ((frozen ? 1.0 : 0.0) - freezeLp) * freezeK;
            revS = glide (revS, std::min (1.0, rev + feedback * (2.0 - feedback) * freezeLp)); rvWidthS = glide (rvWidthS, rvWidth); rvDuckS = glide (rvDuckS, rvDuck);
            // Room Size, Reverb Time and Shimmer Mod glide sample by sample (a step in any of them clicked)
            if (revSizeS != revSizeT || revTimeV != revTimeT || revModV != revModT)
            {
                auto to = [this] (double& x, double t) { x += (t - x) * sizeK; if (std::abs (t - x) < 1.0e-5) x = t; };
                const double was = revSizeS, most = 0.25 / (0.11 * sr);     // no line changes length by more than a quarter of a sample in a sample
                to (revSizeS, revSizeT); revSizeS = std::max (was - most, std::min (was + most, revSizeS)); to (revTimeV, revTimeT); to (revModV, revModT); setFdn();
            }
            if (revS > 0.001) revHold = (int) ((1.5 * revTimeT + 0.5) * sr);
            else if (revHold > 0 && --revHold == 0) { for (auto& f : fdn) f.reset(); for (auto& r : pre) r.clear(); }
            double wet[8]; for (int k = 0; k < 8; ++k) wet[k] = acc[k] * (1.0 - 0.35 * revS);
            if (revS > 0.001 || revHold > 0)
            {
                pre[0].push (gl); pre[1].push (gr);
                double sl = gl, sr2 = gr;
                auto preAt = [&] (double t, double& a, double& b) { a = gl; b = gr; if (t > 1.0) { const double d = std::min (t, (double) pre[0].size - 8.0); a = pre[0].read (d); b = pre[1].read (d); } };
                if (preX <= 0.0 && preCur != preSamples) { preNew = preSamples; preX = 1.0; }                    // 1.23.0: a new Pre-Delay crosses over in 20 ms (it jumped)
                preAt (preCur, sl, sr2);
                if (preX > 0.0) { double a = 0.0, b = 0.0; preAt (preNew, a, b); sl = a + (sl - a) * preX; sr2 = b + (sr2 - b) * preX; preX -= 1.0 / (0.020 * sr); if (preX <= 0.0) preCur = preNew; }
                double aL, aR, bL, bR;
                fdn[0].process (sl, aL, aR); fdn[1].process (sr2, bL, bR);
                double rl = aL * 0.72 + bL * 0.28, rr = bR * 0.72 + aR * 0.28;
                const double m = 0.5 * (rl + rr); rl = m + (rl - m) * rvWidthS; rr = m + (rr - m) * rvWidthS;
                const double dk = 1.0 - rvDuckS * std::min (1.0, duckEnv * 6.0), g0 = revS * 2.2 * dk;
                if (outSlots == 2) { wet[0] += rl * g0; wet[1] += rr * g0; }
                else
                {
                    double fr, rg, ce; rvPlaceGains (fr, rg, ce);
                    fr = rvFs = glide (rvFs, fr); rg = rvBs = glide (rvBs, rg); ce = rvCs = glide (rvCs, ce);     // 1.23.0: Placement and Reverb Rear glide
                    wet[0] += rl * g0 * fr; wet[1] += rr * g0 * fr; wet[4] += rl * g0 * rg; wet[5] += rr * g0 * rg;
                    if (outSlots == 8) { wet[6] += rl * g0 * rg * 0.7; wet[7] += rr * g0 * rg * 0.7; }
                    if (ce > 0.0) wet[2] += ce * (rl + rr) * g0;
                }
            }
            wetSpec.push (0.5 * (wet[0] + wet[1]));
            // ---- blend, output, a limiter on each pair
            ran = true; mixS += (mix - mixS) * smK; outS += (outG - outS) * smK;                   // 1.15.0: Blend and Output glide
            const double dryG = std::cos (mixS * 1.5707963267948966), wetG = std::sin (mixS * 1.5707963267948966);
            double o[8] = {};
            // 1.26.0: the dry sound dips by 12 dB in the rests, so the pattern is heard at any Blend (not the LFE)
            rhSwap = glide (rhSwap, rhDry && rhMode != 0 && rhLen > 0.0 ? 1.0 : 0.0); const double dryN = dryG * (1.0 - 0.75 * rhSwap * (1.0 - rhGate));
            for (int c = 0; c < n; ++c) o[c] = in[c] * (c == 3 ? dryG : dryN);
            for (int c = 0; c < n; ++c) o[c] = (o[c] + (std::isfinite (wet[c]) ? wet[c] : 0.0) * wetG) * outS;
            for (int pr = 0; pr < (n >= 8 ? 4 : (n >= 6 ? 3 : 1)); ++pr) lim[(size_t) pr].process (o[pr * 2], o[pr * 2 + 1], o[pr * 2], o[pr * 2 + 1]);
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
            bool on = false; double gA[8] = {}, gB[8] = {}, ang = 0.0; double src = 0.0, inc = 1.0, gl = 1.0, gr = 1.0, amp = 1.0, pan = 0.0, wa = 0.5, wd = 2.0, fk = 0.0, sL = 0.0, sR = 0.0;
            int len = 1, age = 0, wtype = 0, ftype = 0; bool reg = false;
            bool solo = false, st = true; int fadeAt = 0, fadeN = 0;                                              // 1.18.0: a fade-out from age fadeAt over fadeN samples (0: none)
        };

        // Freeze takes hold once there is something to hold (half a second recorded): a preset that is frozen from the start records first
        bool isFrozen() const { return frozenLatch && filled >= std::min (bufLen, (int) (0.5 * sr)); }
        int avail() const { return std::max(0, std::min (filled, bufLen)); }
        static double softClip (double x) { const double a = std::abs (x); return a <= 1.0 ? x : (x < 0 ? -1.0 : 1.0) * (1.0 + std::tanh (a - 1.0)); }
        static double crush (double x) { const double a = std::clamp (x, -1.0, 1.0); return std::round (a * 15.0) / 15.0; }      // 5 bits (31 steps)
        int availRing() const { return std::max (0, std::min (filled, ringLen - 8)); }       // all that is recorded, whatever the Quality (Tempo Sync reads it)
        double glide (double s, double t) const { s += (t - s) * smK; return std::abs (t - s) < 1.0e-7 ? t : s; }          // about 10 ms, then exactly there
        long long beatOf (double q) const { return (long long) std::floor (q); }
        void rvPlaceGains (double& front, double& back, double& centre) const { front = rvPlace == 2 ? 0.0 : 1.0; back = rvPlace == 0 ? 0.0 : (rvPlace == 1 ? 0.8 : 1.0) * rvRear; centre = rvPlace == 0 ? 0.3 : 0.0; }
        // 1.23.0: a grain that has to go (its mode ended, or its voice is needed) keeps the level it has now and fades out on its own
        void retire (Grain& g, int fromMode, int fade)
        {
            if (! g.solo) { g.amp *= fromMode == 0 ? ampFor (cntS) : (g.reg ? lastNrm : 1.0); g.solo = true; g.reg = false; }
            if (g.fadeN <= 0 || g.age + fade < g.fadeAt + g.fadeN) { if (g.fadeN <= 0 || g.age < g.fadeAt) { g.fadeAt = g.age; g.fadeN = std::max (1, fade); } }
        }
        void retireAll (int fromMode, int fade) { for (auto& g : grains) if (g.on) retire (g, fromMode, fade); }
        // 1.18.0: at the moment Freeze takes hold, a forward grain that would read past the newest sample (the write head stops there) fades out just before
        // (1.23.0: and at its end, one that would fall behind the oldest)
        void guardEnds()
        {
            const int fl = std::max (8, (int) (0.005 * sr));
            for (auto& g : grains)
            {
                if (! g.on) continue;
                const double toHead = g.inc - (frozen ? 0.0 : 1.0);         // how fast its read nears the newest sample (below 0: falls back to the oldest)
                if (toHead == 0.0) continue;
                double lag = (double) wr - g.src; while (lag < 0.0) lag += ringLen; while (lag >= ringLen) lag -= ringLen;
                const double room = std::max (0.0, toHead > 0.0 ? (lag - 3.0) / toHead : ((double) ringLen - 8.0 - lag) / -toHead);     // samples until it gets there
                if (room >= (double) (g.len - g.age)) continue;
                if (g.fadeN > 0 && (double) (g.fadeAt + g.fadeN - g.age) <= room) continue;
                const int n = std::max (1, std::min (fl, (int) room));
                g.fadeAt = g.age + std::max (0, (int) room - n); g.fadeN = n;
            }
        }
        static double mulaw (double x)
        {
            const double mu = 255.0, a = std::min (1.0, std::abs (x));
            double y = std::log (1.0 + mu * a) / std::log (1.0 + mu);
            y = std::round (y * 127.0) / 127.0;
            const double e = (std::pow (1.0 + mu, y) - 1.0) / mu;
            return x < 0 ? -e : e;
        }
        int wrapI (int i) const { while (i < 0) i += ringLen; while (i >= ringLen) i -= ringLen; return i; }
        double readCubic (const std::vector<float>& b, double idx) const
        {
            while (idx < 0.0) idx += ringLen; while (idx >= ringLen) idx -= ringLen;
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
                const double lag = top + p * (maxTop - top);
                // 1.18.0: while recording, a reversed grain falls back (1 + ratio) samples a sample: it must start a grain-length newer than the oldest, or it
                // runs past the oldest sample into the write head (clicks at Position near 100, or Position moved up by Scatter, the Walk or an LFO)
                return frozen ? lag : std::min (lag, std::max (top, av - regionLen - (double) len - 4.0));
            }
            const double minLag = frozen ? regionLen + 64.0 : (ratio > 1.0 ? (double) len * (ratio - 1.0) + 64.0 : 64.0);
            const double maxLag = std::max (minLag, av - 2.0);
            return minLag + p * (maxLag - minLag);
        }

        // ---- one control for the notes (1.26.0): a scale snaps each grain, a chord gives it one of its notes; both counted from the sound itself, or in a key
        int pcBehind (double lag) const { return pcAt[(size_t) (wrapI (wr - (int) std::max (0.0, lag)) / 256)]; }
        bool chordSet() const { return quant >= 7; }
        int chordTones() const { return quant == 10 || quant == 11 ? 4 : 3; }
        bool keyed() const { return followPitch > 0.0; }
        double note (double x, int tone, double lag) const
        {
            static const int ch[6][4] = { { 0, 4, 7, 0 }, { 0, 3, 7, 0 }, { 0, 5, 7, 0 }, { 0, 4, 7, 11 }, { 0, 3, 7, 10 }, { 0, 3, 6, 0 } };
            const int in = keyed() ? pcBehind (lag) : 0, root = keyed() ? chordRoot : 0;
            if (chordSet()) { double d = root + ch[quant - 7][tone] - in - x; d -= 12.0 * std::round (d / 12.0); return x + d; }
            if (quant <= 1 || ! keyed()) return quantise (x, quant);
            return quantise (x + in - root + 24.0, quant) - 24.0 - in + root;
        }
        void spawn (double p, int len, double lagOverride, bool forceRegular, int voice = -1, double semisGiven = 1.0e9)
        {
            // find a free voice (or steal the oldest)
            int ix = -1, oldest = 0, oldAge = -1;
            for (int i = 0; i < kMaxGrains; ++i) { if (! grains[(size_t) i].on) { ix = i; break; } if (grains[(size_t) i].age > oldAge) { oldAge = grains[(size_t) i].age; oldest = i; } }
            if (ix < 0)
            {
                // 1.23.0: the oldest gives up its voice, but fades out over 3 ms among the leavers (it was cut off: clicks in a full cloud with a burst)
                ix = oldest; int t = 0, least = 1 << 30;
                for (int i = 0; i < kTails; ++i) { const auto& q = tails[(size_t) i]; const int left = q.on ? q.fadeAt + q.fadeN - q.age : 0; if (left < least) { least = left; t = i; } }
                tails[(size_t) t] = grains[(size_t) ix]; retire (tails[(size_t) t], mode, (int) (0.003 * sr));
            }
            Grain& g = grains[(size_t) ix];
            // pitch: Pitch, a random jitter, then either a note of the chord (built over the input's pitch) or the scale
            double semis = pitch; int tone = 0; bool fresh = false;
            if (jitter > 0.0) semis += rng.bip() * jitter * (1.0 - 0.9 * stability) * 12.0;
            if (dischargeActive) semis += rng.bip() * dischargeSpread;
            if (chord > 0 && quant == 0)
            {
                static const int iv[8][4] = { { 0 }, { 0, 4, 7, 7 }, { 0, 3, 7, 7 }, { 0, 7, 12, 7 }, { 0, 5, 7, 7 }, { 0, 4, 7, 11 }, { 0, 3, 7, 10 }, { 0, 3, 6, 6 } };
                const int tone = iv[chord][rng.below (4)], inPC = followPitch > 0.0 ? pcBehind (lagOverride >= 0.0 ? lagOverride - len * 0.5 : p * (double) avail() - len * 0.5) : 0;
                int rel = (chordRoot + tone - inPC) % 12; if (rel < 0) rel += 12; if (rel > 6) rel -= 12;
                semis += rel + 12.0 * std::round (rng.bip() * chordOct * 2.0);
            }
            else if (semisGiven < 1.0e8) semis = semisGiven;
            else if (chordSet() || (keyed() && quant > 1)) { fresh = true; if (chordSet()) { tone = voice >= 0 ? voice : (int) rng.below (chordTones()); semis += 12.0 * std::round (rng.bip() * chordOct * 2.0); } }
            else semis = quantise (semis, quant);
            const bool rev = reverseP > 0.0 && rng.uni() < reverseP;
            { const double sc = dischargeActive ? 1.0 : scatter * (1.0 - 0.8 * stability); if (sc > 0.0 && ! forceRegular) p = std::clamp (p + rng.bip() * sc * 0.5, 0.0, 1.0); }
            if (fresh) semis = note (semis, tone, (lagOverride >= 0.0 ? lagOverride : lagFor (p, len, 1.0, rev, len)) - len * 0.5);
            semis = std::clamp (semis, -36.0, 36.0);
            const double ratio = std::pow (2.0, semis / 12.0);
            const double regionLen = (double) len * ratio;
            double lag = lagOverride >= 0.0 ? lagOverride : lagFor (p, regionLen, ratio, rev, len);
            g.on = true; g.age = 0; g.len = std::max (16, len); g.solo = false; g.st = stereoBuf;
            {
                // 1.23.0: a grain never crosses the write head: what lies beyond it is sound from 8 s ago. Its start moves, or, when the ring is too short for it, its end.
                // (Stretch with Pitch up near Position 0, a pitched frozen loop, slow or reversed long grains in the 8 s Qualities, long pitched grains with Tempo Sync)
                const double maxL = (double) ringLen - 8.0, drift1 = (frozen ? 0.0 : 1.0) - (rev ? -ratio : ratio);     // how the lag changes with every sample
                lag = std::min (lag, maxL);
                if (drift1 < 0.0 && lag + drift1 * g.len < -0.5)
                {
                    lag = -drift1 * g.len + 4.0;
                    if (lag > maxL) { lag = maxL; g.len = std::max (16, (int) ((maxL - 4.0) / -drift1)); }
                }
                else if (drift1 > 0.0 && lag + drift1 * g.len > maxL)
                {
                    lag = maxL - drift1 * g.len;
                    if (lag < 4.0) { lag = 4.0; g.len = std::max (16, (int) ((maxL - 4.0) / drift1)); }
                }
            } g.reg = forceRegular; g.fadeAt = g.fadeN = 0; if (forceRegular) { lastReg = ix; if (voice >= 0) voiceReg[voice] = ix; }
            g.src = (double) wr - lag; while (g.src < 0.0) g.src += ringLen; while (g.src >= ringLen) g.src -= ringLen;
            g.inc = rev ? -ratio : ratio;
            // window: Texture 0 is a Hann, the middle a flat-topped trapezoid, above it a pluck that decays
            const double t = std::clamp (texture / 0.6, 0.0, 1.0);
            if (mode == 2 && frozen) { g.wtype = 0; g.wa = xfadeFrac; }
            else if (t < 0.5) { const double u = t * 2.0; g.wtype = 0; g.wa = 0.5 * (1.0 - u) + 0.06 * u; }
            else { const double u = (t - 0.5) * 2.0; g.wtype = 1; g.wd = 1.0 + 3.5 * u; }
            // pan: a stereo buffer is balanced, a mono one is panned
            // placement: on a stereo track the old pan; in a surround room an angle round the listener (the cloud's centre plus Spread), the left and right of a
            // stereo buffer a little either side of it
            for (int k = 0; k < 8; ++k) g.gA[k] = g.gB[k] = 0.0;
            if (outSlots == 2) { g.pan = spread * rng.bip(); g.ang = g.pan * 90.0 + motionAng; sk::panGains (std::clamp (g.pan + std::sin (motionAng * 0.017453292519943295), -1.0, 1.0), g.gl, g.gr); g.gA[0] = g.gl; g.gB[1] = g.gr; }
            else
            {
                g.ang = sk::Place::wrap (motionAng + rng.bip() * spread * 180.0); g.pan = std::sin (g.ang * 0.017453292519943295);
                const double off = stereoBuf ? 24.0 : 0.0;
                sk::Place::gains (outSlots, g.ang - off, distance, g.gA);
                if (stereoBuf) sk::Place::gains (outSlots, g.ang + off, distance, g.gB); else for (int k = 0; k < 8; ++k) { g.gA[k] *= 1.0; g.gB[k] = 0.0; }
                for (int k = 4; k < 8; ++k) { g.gA[k] *= rearLin; g.gB[k] *= rearLin; }
            }
            ++spawned;
            // a filter for the high Textures
            g.ftype = 0; g.sL = g.sR = 0.0;
            if (texture > 0.6 && ! cloudsTex)
            {
                const double u = (texture - 0.6) / 0.4;
                if (rng.uni() < 0.25 + 0.75 * u)
                {
                    g.ftype = rng.chance (0.5) ? 1 : 2;
                    const double f = 220.0 * std::pow (40.0, rng.uni());
                    g.fk = std::exp (-6.283185307179586 * std::min (f, sr * 0.45) / sr);
                }
            }
            g.amp = mode == 0 ? 1.0 : ampFor (overlapNow); if (voice >= 0) g.amp *= std::sqrt ((double) chordTones()); if (dischargeActive) g.amp *= mode == 0 ? 1.65 : 1.4;      // 1.19.0 (Granular's burst is 1.65, to keep it as loud as before the count levelling): Granular is levelled by the grains sounding (render), the other modes by the expected overlap
        }
        // the even modes play every note of the chord at once (a random note at a time would warble)
        double evenSemis (int voice, double lag, int len) { double x = pitch; if (jitter > 0.0) x += rng.bip() * jitter * (1.0 - 0.9 * stability) * 12.0; if (chordSet()) x += 12.0 * std::round (rng.bip() * chordOct * 2.0); return note (x, voice, lag - len * 0.5); }
        static double ampFor (double ovl) { return 1.0 / std::sqrt (std::max (1.0, ovl * 0.5)); }

        double noteSamples() const { return kNoteBeats[syncNote] * 60.0 / bpmHost * sr; }
        double sizeSamples() const
        {
            if (syncOn && mode != 2) return std::min (std::max (64.0, noteSamples()), (double) std::max (64, availRing() / 2));   // 1.18.0: up to half of all that is recorded, whatever the Quality
            const double ms = 5.0 * std::pow (200.0, size);                 // 5 ms to 1 s
            return std::min (ms * 0.001 * sr, (double) std::max (64, avail() / 2));
        }

        // the effective Position, Size, Pitch and Density: the knobs plus the two LFOs, the random walk and the follower (every 32 samples)
        static double lfoWave (int shape, double ph, double& sh, double& target, Dsp& d, bool advance)
        {
            switch (shape)
            {
                case 0: return std::sin (ph * 6.283185307179586);
                case 1: return 4.0 * std::abs (ph - 0.5) - 1.0;
                case 2: return 2.0 * ph - 1.0;
                case 3: return ph < 0.5 ? 1.0 : -1.0;
                default: { if (advance) { if (ph < d.lastPh) target = d.rng.bip(); sh += (target - sh) * 0.002 * 32.0 * 4.0 / d.rateM; } return sh; }
            }
        }
        double lastPh = 0.0, rhLen = 0.0, rhOpen = 0.0, rhGate = 1.0, folTop = -30.0, folLv = 0.0; bool folAuto = false, rhDry = false; double rhSwap = 0.0; int voiceReg[4] = { -1, -1, -1, -1 }; std::vector<signed char> pcAt;
        // advance: every 32 samples the LFOs, the Walk and the trigger move on; from setParams (advance false) only the targets are worked out again, so
        // automation (or Summoner Link, every 32 samples) no longer speeds the LFOs up (1.18.0)
        void modUpdate (bool advance)
        {
            double v[2];
            for (int i = 0; i < 2; ++i)
            {
                if (advance) { lfoPh[i] += lfoRate[i] * 32.0 / sr; lfoPh[i] -= std::floor (lfoPh[i]); }
                lastPh = lfoPrev[i]; v[i] = lfoWave (lfoShape[i], lfoPh[i], lfoSh[i], lfoRnd[i], *this, advance); if (advance) lfoPrev[i] = lfoPh[i];
            }
            // 1.23.0: the Walk and the Random LFO move as far and as fast at every sample rate (at 192 kHz the Walk went half as far)
            if (advance) { walkT += wkSpeed * 32.0 / sr * (rng.uni() - 0.5) * 8.0 * std::sqrt (rateM); walkV += (std::clamp (walkT, -1.0, 1.0) - walkV) * 0.002 * 32.0 * (0.2 + wkSpeed) / rateM; if (std::abs (walkT) > 1.0) walkT *= 0.5; }
            const double lv = std::min (1.0, std::max (0.0, (20.0 * std::log10 (std::max (env, 1.0e-6)) + 60.0) / 60.0));
            double p = position0, z = size0, pt = pitch0, d = density0;
            auto add = [&] (int tgt, double amt) { if (tgt == 0) p += amt * 0.5; else if (tgt == 1) z += amt * 0.5; else if (tgt == 2) pt += amt * 12.0; else d += amt * 0.5; };
            add (lfoTgt[0], lfoDepth[0] * v[0]); add (lfoTgt[1], lfoDepth[1] * v[1]); add (wkTgt, wkDepth * walkV);
            if (advance) { const double L = 20.0 * std::log10 (std::max (env, 1.0e-6)); folTop = std::max (-50.0, L > folTop ? folTop + (L - folTop) * 0.02 * rateM : folTop - 2.0 * 32.0 / sr); folLv = std::clamp ((L - (folTop - 24.0)) / 24.0, 0.0, 1.0); }
            if (folAmt > 0.0 && folAuto) { const double m = folAmt * (folLv - 0.5) * 0.9; (folTgt == 0 ? d : folTgt == 1 ? z : p) += m; }
            else if (folAmt > 0.0) { if (folTgt == 0) d += folAmt * lv * 0.6; else if (folTgt == 1) z += folAmt * lv * 0.5; else p += folAmt * lv * 0.5; }
            position = std::clamp (p, 0.0, 1.0); size = std::clamp (z, 0.0, 1.0); pitch = std::clamp (pt, -24.0, 24.0); density = std::clamp (d, 0.0, 1.0);
            modV1 = v[0]; modV2 = v[1];
            if (! advance) return;
            // the transient trigger
            const bool above = env > folThr;
            if (trig == 2) gateOpen = above || (gateOpen && env > folThr * 0.5); else gateOpen = true;
            if (above && rearmed) { rearmed = false; if (trig == 1) { burstLeft = 3; burstCd = 0; } }
            if (env < folThr * 0.5) rearmed = true;
        }

        bool rhHit = false;
        // the pattern's clock, the same in every mode; true on a pulse. With the song stopped, Sync and On Play run on at its tempo (they were silent)
        bool rhStep()
        {
            const double bps = bpmHost / 60.0 / sr; ppqNow += bps;
            const double stepBeats = kRhBeats[rhRate], pos = (ppqNow - (rhMode == 3 ? rhOrigin : 0.0)) / stepBeats;
            const long long st = (long long) std::floor (pos);
            if (st != lastStep)
            {
                lastStep = st; const int idx = (int) (((st % rhSteps) + rhSteps) % rhSteps);
                const bool pulse = rhPulses > 0 && ((((idx + rhRot) % rhSteps) * rhPulses) % rhSteps) < rhPulses; curStep = idx;
                if (pulse && rng.uni() >= rhSkip) pendingDelay = (st & 1) ? (int) (rhSwing * 0.5 * stepBeats / bps) : 0;
            }
            return pendingDelay >= 0 && --pendingDelay < 0;
        }
        void granular()
        {
            const double av = (double) avail();
            if (mode != 2) { glideOn = false; tapeV = 0.0; }
            if (av < 64.0) { headLagNow = 0.0; render(); return; }
            const int len = (int) std::max (32.0, sizeSamples());
            double p = position;
            // a burst of grains for a hit
            if (dischargeLeft > 0 && --dischargeCd <= 0) { dischargeActive = true; spawn (p, len, -1.0, false); dischargeActive = false; --dischargeLeft; dischargeCd = (int) (0.006 * sr); fireView = 1.0f; }
            if (burstLeft > 0 && --burstCd <= 0) { spawn (p, len, -1.0, false); --burstLeft; burstCd = (int) (0.012 * sr); fireView = 1.0f; }
            if (mode == 1)
            {
                // Stretch: the read head moves at its own speed; Position is where it starts, Density the speed (left of the middle faster, right slower)
                const double s = (0.5 - density) * 2.0;
                const double speed = s > 0.0 ? 1.0 + 3.0 * s : 1.0 + s;
                drift += (frozen ? 0.0 : 1.0) - speed;
                const double base = 64.0 + p * std::max (0.0, av - 64.0 - 2.0 * len), span = std::max (4.0 * len, av - base - 2.0 * len);
                while (drift >= span) drift -= span; while (drift < 0.0) drift += span;
                headLagNow = std::min (av, base + drift);
                overlapNow = 3.0 + 2.5 * stability;                                 // 1.18.0: Stability thickens the overlap here too (the level is kept by render())
                if (countIn (std::max (4.0, (double) len / overlapNow))) { if (gateOpen && chordSet()) { const double at = std::min (av - 2.0, headLagNow + (frozen ? (double) len * 1.2 : 0.0)); for (int k = 0; k < chordTones(); ++k) { const double sm = evenSemis (k, at, len); lastReg = voiceReg[k]; spawn (0.0, len, aligned (at, len, av), true, k, sm); } } else if (gateOpen) spawn (0.0, len, aligned (std::min (av - 2.0, headLagNow + (frozen ? (double) len * 1.2 : 0.0)), len, av), true); countdown += std::max (4.0, (double) len / overlapNow); }
            }
            else if (mode == 2)
            {
                // Looping Delay: a delay made of crossfading grains (Position is its time); frozen, the buffer between Position and Size loops
                const double minT = 0.02 * sr;
                const double avS = syncOn ? (double) availRing() : av;                // 1.18.0: a synced time may be longer than the Quality (all 8 s that are recorded)
                if (frozen)
                {
                    glideOn = false; tapeV = 0.0;
                    double loop = syncOn ? std::clamp (noteSamples(), minT * 2.0, std::max (minT * 2.0, avS * 0.98)) : std::clamp (minT * 2.0 + size * size * av, minT * 2.0, std::max (minT * 2.0, av * 0.98));
                    // 1.23.0: pitched up, the loop reads more than its own length: it must fit in what is recorded
                    const double up = std::pow (2.0, (chordSet() ? pitch + 6.0 : quantise (pitch, quant)) / 12.0);
                    if (up > 1.0) loop = std::min (loop, std::max (minT * 2.0, ((double) availRing() - 8.0) / up - 0.12 * sr));
                    xfadeFrac = std::clamp (0.06 * sr / (loop + 0.12 * sr), 0.01, 0.2);
                    const double xf = loop * xfadeFrac;
                    const double startLag = std::min (avS - 2.0, loop + xf + position * std::max (0.0, av - loop - 2.0 * xf - 4.0));
                    headLagNow = startLag;
                    overlapNow = 1.0 + 2.0 * xfadeFrac;
                    if (countdown > 2.0 * loop) { retireAll (2, (int) (0.020 * sr)); countdown = 1.0; }     // 1.23.0: a much shorter loop starts now, not when the long one ends
                    if (--countdown <= 0.0) { if (chordSet()) for (int k = 0; k < chordTones(); ++k) spawn (0.0, (int) (loop + 2.0 * xf), startLag + xf, true, k, evenSemis (k, startLag + xf, (int) loop)); else spawn (0.0, (int) (loop + 2.0 * xf), startLag + xf, true); countdown += loop; }
                }
                else
                {
                    const double tTarget = syncOn ? std::min (avS - 2.0, std::max (minT, noteSamples())) : std::min (av - 2.0, minT + position * position * std::max (0.0, 0.97 * (double) bufLen - minT));
                    // 1.19.0 Delay Glide: the time follows its target over Glide ms, and the grains in flight are read at a speed that follows it, so it bends the
                    // pitch like a tape delay (longer: lower, shorter: higher); 0 jumps at once, as before
                    if (delGlideMs > 0.0f && glideOn) { const double k = 1.0 / std::max (1.0, (double) delGlideMs * 0.001 * sr), d = (tTarget - tS) * k; tS += d; tapeV = std::clamp (d, -1.5, 1.5); }
                    else { tS = tTarget; tapeV = 0.0; }
                    glideOn = delGlideMs > 0.0f;
                    const double t = tS;
                    const double wobble = scatter > 0.0 ? rng.bip() * scatter * 0.004 * sr * (1.0 - 0.8 * stability) : 0.0;    // 1.18.0: Stability calms the wobble
                    headLagNow = t;
                    overlapNow = 2.0;
                    const int xl = std::max (64, (int) std::min (sizeSamples() * 1.6, t * 0.9 + 256.0));
                    if (countIn (std::max (4.0, (double) xl * 0.5)))
                    {
                        if (chordSet()) { for (int k = 0; k < chordTones(); ++k) { const double sm = evenSemis (k, t, xl), q = std::pow (2.0, sm / 12.0); spawn (0.0, xl, std::min (avS - 2.0, std::max (t + wobble, q > 1.0 ? (double) xl * (q - 1.0) + 64.0 : 64.0)), true, k, sm); } countdown += std::max (4.0, (double) xl * 0.5); render(); return; }
                        const double ratio = std::pow (2.0, quantise (pitch, std::min (quant, 6)) / 12.0);
                        const double lag = std::max (t + wobble, ratio > 1.0 ? (double) xl * (ratio - 1.0) + 64.0 : 64.0);
                        spawn (0.0, xl, std::min (avS - 2.0, lag), true); countdown += std::max (4.0, (double) xl * 0.5);
                    }
                }
            }
            else
            {
                double ovl = 0.12 + 8.0 * density * density;
                if (stability > 0.0) ovl += 2.5 * stability;
                if (chargeTime > 0.0f) ovl *= 1.0 + 1.5 * charge;
                overlapNow = ovl;
                headLagNow = p * av;
                if (rhMode != 0 && rhLen <= 0.0) { if (rhHit && gateOpen) spawn (p, len, -1.0, false); }     // one grain a pulse, as before 1.26.0
                else
                {
                    const double mean = std::clamp ((double) len / ovl, 8.0, 4.0 * sr);
                    const double randomness = std::clamp ((0.55 - density) * 2.0, 0.0, 1.0) * (1.0 - stability);
                    if (countdown > 2.0 * mean * (1.0 + 8.3 * randomness)) countdown = mean;      // 1.23.0: Density or Size turned up is heard at once (a wait drawn at Density 0 could last 30 s)
                    if (--countdown <= 0.0 || fireNow)
                    {
                        if (fireNow) { fireNow = false; fireView = 1.0f; spawn (p, len, -1.0, false); }
                        else
                        {
                            if (gateOpen) spawn (p, len, -1.0, false);
                            const double e = -std::log (std::max (1.0e-4, rng.uni()));
                            countdown += mean * ((1.0 - randomness) + randomness * e);
                        }
                    }
                }
            }
            if (fireNow) { fireNow = false; fireView = 1.0f; spawn (position, len, -1.0, false); }
            render();
        }

        // the even beat of Stretch and the delay; a wait left from a much longer step is cut short (1.23.0)
        bool countIn (double step) { if (countdown > 2.0 * step) countdown = step; return --countdown <= 0.0; }

        // 1.15.0, Stretch: the new grain starts where the sound best continues the grain that is playing (a search of +-12 ms by correlation), so
        // overlapping grains add up in phase instead of phasing (WSOLA)
        // 1.18.0: the search runs in two steps whose cost does not grow with the sample rate: first every q-th offset with every q-th sample (q about
        // sr / 12 kHz), then each offset next to the best with every q/2-th sample. Before, it grew with the square of the rate: a single join took
        // longer than a whole 256-sample block at 96 and 192 kHz (a dropout)
        double aligned (double lag, int len, double av) const
        {
            if (lastReg < 0 || reverseP > 0.0) return lag;
            const Grain& p = grains[(size_t) lastReg];
            if (! p.on || ! p.reg || p.inc <= 0.0) return lag;
            const int L = std::max (16, std::min ((int) (0.006 * sr), len / 4)), D = std::max (8, std::min ((int) (0.012 * sr), len / 4));
            const double s0 = (double) wr - lag, inc = p.inc;
            const double minLag = 64.0 + std::max (0.0, (double) len * (inc - 1.0)), maxLag = av - 2.0;
            const int q = std::max (1, (int) std::lround (sr / 12000.0)), qf = std::max (1, q / 2);
            auto score = [&] (int o, int step)
            {
                double xy = 0.0, yy = 1.0e-12;
                for (int j = 0; j < L; j += step)
                {
                    const int a = wrapI ((int) (p.src + j * inc)), b = wrapI ((int) (s0 + o + j * inc));
                    const double x = (double) bufL[(size_t) a] + bufR[(size_t) a], y = (double) bufL[(size_t) b] + bufR[(size_t) b];
                    xy += x * y; yy += y * y;
                }
                return xy / std::sqrt (yy);
            };
            auto ok = [&] (int o) { const double lg = lag - o; return lg >= minLag && lg <= maxLag; };
            double best = -1.0e30; int bo = 0; bool any = false;
            for (int o = -D; o <= D; o += q) { if (! ok (o)) continue; const double sc = score (o, q); if (! any || sc > best) { best = sc; bo = o; any = true; } }
            if (! any) return lag;
            const int c = bo; best = -1.0e30;
            for (int o = c - q + 1; o <= c + q - 1; ++o) { if (o < -D || o > D || ! ok (o)) continue; const double sc = score (o, qf); if (sc > best) { best = sc; bo = o; } }
            return lag - bo;
        }

        void render()
        {
            // 1.15.0: in Stretch and Looping Delay the overlapping grains are kept at a steady sum whatever the Texture (their windows used to add up to a
            // level that swung with the grain rate: a flutter of up to 9 dB at Texture 30); Texture still shapes how the grains cross over
            double nrm = 1.0;
            if (mode == 1 || mode == 2)
            {
                double ws = 0.0; for (const auto& g : grains) if (g.on && g.reg) ws += windowOf (g);
                const double tgt = mode == 1 ? 1.5 : 1.0;                       // what Hann windows add up to at Texture 0 (the sound there is unchanged)
                nrm = tgt / std::max (ws, 0.25 * tgt); lastNrm = nrm;
            }
            // 1.19.0: in Granular the level follows the grains that are sounding (their count, smoothed: quick up, slow down), after Clouds, not the overlap the
            // settings expect, so Scatter, Density moves and bursts no longer swing the level
            const bool byCount = mode == 0;
            double tmp[8] = {}; double* dst = byCount ? tmp : acc; int cnt = 0;
            const double tape = (mode == 2 && glideOn) ? tapeV : 0.0;
            auto play = [&] (Grain& g, double* to, double level)
            {
                double w = windowOf (g) * g.amp * level;
                if (g.fadeN > 0 && g.age >= g.fadeAt) w *= std::max (0.0, 1.0 - (double) (g.age - g.fadeAt + 1) / (double) g.fadeN);
                double a = readCubic (bufL, g.src), b = g.st ? readCubic (bufR, g.src) : a;            // 1.23.0: a grain keeps the stereo or mono it started with
                if (g.ftype == 1) { g.sL = g.fk * g.sL + (1.0 - g.fk) * a; g.sR = g.fk * g.sR + (1.0 - g.fk) * b; a = g.sL; b = g.sR; }
                else if (g.ftype == 2) { g.sL = g.fk * g.sL + (1.0 - g.fk) * a; g.sR = g.fk * g.sR + (1.0 - g.fk) * b; a -= g.sL; b -= g.sR; }
                a *= w; b *= w;
                for (int k = 0; k < outSlots; ++k) to[k] += a * g.gA[k] + b * g.gB[k];
                double step = g.reg ? g.inc - tape : g.inc;
                if (mode == 2 && ! frozen && step != 1.0 && (glideOn || g.inc > 1.0))
                {
                    // 1.23.0: the bend of Delay Glide could push a grain past the newest or the oldest sample: there it goes on at normal speed
                    const double lag = (double) wrapI (wr - (int) g.src);
                    if (step > 1.0 && lag < 12.0) step = 1.0; else if (step < 1.0 && lag > (double) ringLen - 16.0) step = 1.0;
                }
                g.src += step; while (g.src < 0.0) g.src += ringLen; while (g.src >= ringLen) g.src -= ringLen;
                if (++g.age >= g.len || (g.fadeN > 0 && g.age >= g.fadeAt + g.fadeN)) g.on = false;
            };
            for (auto& g : grains)
            {
                if (! g.on) continue;
                if (g.solo) { play (g, acc, 1.0); continue; }
                if (byCount) ++cnt;
                play (g, dst, g.reg ? nrm : 1.0);
            }
            for (auto& g : tails) if (g.on) play (g, acc, 1.0);
            if (byCount)
            {
                cntS += ((double) cnt - cntS) * ((double) cnt > cntS ? cntRiseK : cntFallK);
                const double gn = ampFor (cntS);
                for (int k = 0; k < outSlots; ++k) acc[k] += tmp[k] * gn;
            }
            for (int k = 0; k < 8; ++k) if (! std::isfinite (acc[k])) acc[k] = 0.0;
        }

        // 1.19.0 Clouds Texture: the low-pass and high-pass on Texture (Stretch, Looping Delay). Texture 0.5 is open; below it the low-pass closes (down to
        // about 47 Hz), above it the high-pass rises; the low-pass rings more when Feedback is low. A diffuser of four allpasses per channel.
        void setTexFilters()
        {
            const double t = texture, oct = 18.0;
            const double fs = sr / rateM;                                          // 1.23.0: the same cutoffs at 96 and 192 kHz (they were one and two octaves higher)
            const double lp = 0.5 * fs * std::pow (2.0, (t < 0.5 ? t - 0.5 : 0.0) * oct), hp = 0.25 * fs * std::pow (2.0, (t < 0.5 ? -0.5 : t - 1.0) * oct);
            const double lpC = std::min (lp, sr * 0.45), hpC = std::min (hp, sr * 0.45);
            const double q = 1.0 + 3.0 * (1.0 - feedback) * std::max (0.0, 0.5 - lpC / fs);
            for (auto& b : texLp) b.lowpass (sr, lpC, q);
            for (auto& b : texHp) b.highpass (sr, hpC, 1.0);
        }
        struct Allpass
        {
            std::vector<double> b; int i = 0;
            void init (int n) { b.assign ((size_t) n, 0.0); i = 0; }
            double process (double x) { const double k = 0.625, d = b[(size_t) i], w = x + k * d; b[(size_t) i] = w; if (++i >= (int) b.size()) i = 0; return d - k * w; }
        };
        struct Diffuser { Allpass ap[4]; double process (double x) { for (auto& a : ap) x = a.process (x); return x; } void clear() { for (auto& a : ap) std::fill (a.b.begin(), a.b.end(), 0.0); } };
        static constexpr int kDiffL[4] = { 126, 180, 269, 444 }, kDiffR[4] = { 151, 205, 245, 405 };      // Clouds' lengths at 32 kHz, scaled to the rate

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
        void spectral()
        {
            const double av = (double) avail();
            // 1.18.0: TRIGGER (it stayed pending here and fired a grain after a change of mode) and a discharge (FIRE, Auto Discharge) play here too: a burst
            // of frames thrown in pitch, about 6 ms a step
            if (fireNow) { fireNow = false; fireView = 1.0f; if (dischargeLeft < 4) { dischargeLeft = 4; dischargeSpread = 3.0; dischargeCd = 0; } }
            if (dischargeLeft > 0 && --dischargeCd <= 0) { --dischargeLeft; dischargeCd = (int) (0.006 * sr); fireView = 1.0f; }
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
                    const bool burst = dischargeLeft > 0;
                    { double semis = pitch + (jitter > 0.0 ? rng.bip() * jitter * (1.0 - 0.9 * stability) * 12.0 : 0.0); spN = chordSet() ? chordTones() : 1; for (int k = 0; k < spN; ++k) { double x = semis; if (chordSet()) x += 12.0 * std::round (rng.bip() * chordOct * 2.0); spR4[k] = std::pow (2.0, (chordSet() || keyed() ? note (x, k, lag + kFftN * 0.5) : quantise (semis, quant)) / 12.0); } ratio = 1.0;
                      if (burst) ratio *= std::pow (2.0, rng.bip() * dischargeSpread / 12.0); }
                    for (int c = 0; c < 2; ++c)
                        spectralFrame (c, stereoBuf || c == 0 ? (c == 0 ? bufL : bufR) : bufL, endA, endB, ratio, burst ? 1.4 : 1.0);
                }
                else for (int c = 0; c < 2; ++c) { /* nothing recorded yet: silence */ }
            }
            spectralOut();
            render();                                                             // the grains of the mode before, fading out
        }
        void spectralOut()
        {
            double o[2];
            for (int c = 0; c < 2; ++c) { auto& s = sp[(size_t) c]; o[c] = s.ola[(size_t) s.opos]; s.ola[(size_t) s.opos] = 0.0; s.opos = (s.opos + 1) % kFftN; }
            if (outSlots == 2) { acc[0] += o[0]; acc[1] += o[1]; }
            else
            {
                if ((tick & 63) == 0 || spSlots != outSlots) { sk::Place::gains (outSlots, motionAng - 30.0, distance, spLt); sk::Place::gains (outSlots, motionAng + 30.0, distance, spRt); for (int k = 4; k < 8; ++k) { spLt[k] *= rearLin; spRt[k] *= rearLin; } if (spSlots != outSlots) { spSlots = outSlots; for (int k = 0; k < 8; ++k) { spL[k] = spLt[k]; spR[k] = spRt[k]; } } }
                for (int k = 0; k < outSlots; ++k) { spL[k] = glide (spL[k], spLt[k]); spR[k] = glide (spR[k], spRt[k]); acc[k] += o[0] * spL[k] + o[1] * spR[k]; }     // 1.23.0: Motion, Radius and Rear glide here too
            }
        }
        void spectralFrame (int c, const std::vector<float>& b, int endA, int endB, double ratio, double gainMul)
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
            double a = std::clamp (size, 0.0, 1.0) * 0.96;
            if (stability > 0.0 && a < 0.97) a += (0.97 - a) * 0.6 * stability;    // 1.18.0: Stability holds the spectrum steadier (a longer smear)
            if (rateM > 1.0) a = std::pow (a, 1.0 / rateM);                            // 1.23.0: the frames come faster at 96 kHz: the same smear in time
            for (int k = 0; k < kBins; ++k) s.magS[(size_t) k] = a * s.magS[(size_t) k] + (1.0 - a) * magB[(size_t) k];
            // Density: a low setting keeps only the strongest partials
            const double thr = std::pow (1.0 - std::clamp (density, 0.0, 1.0), 1.5) * 0.6 * maxMag * (1.0 - 0.7 * charge);   // 1.18.0: the charge thickens it (more partials kept)
            std::fill (s.outMag.begin(), s.outMag.end(), 0.0);
            for (int k = 0; k < kBins; ++k) s.outW[(size_t) k] = wk0 * k;
            for (int k = 0; k < kBins; ++k)
            {
                double m = s.magS[(size_t) k];
                if (m < thr) continue;
              for (int vv = 0; vv < spN; ++vv)
              {
                const double ratioV = ratio * spR4[vv]; int k2 = (int) std::lround (k * ratioV);
                if (k2 < 0 || k2 >= kBins) continue;
                if (m > s.outMag[(size_t) k2]) { s.outMag[(size_t) k2] = m; s.outW[(size_t) k2] = trueW[(size_t) k] * ratioV; }
              }
            }
            // Texture: phases scramble (a whisper), then holes appear
            const double scr = std::clamp (texture * 2.0, 0.0, 1.0) * (1.0 - 0.8 * stability), holes = std::clamp ((texture - 0.5) * 1.6, 0.0, 0.8) * (1.0 - stability);   // 1.18.0: Stability steadies the scramble
            for (int k = 0; k < kBins; ++k)
            {
                s.synPh[(size_t) k] += s.outW[(size_t) k] * kHop;
                s.synPh[(size_t) k] -= 6.283185307179586 * std::floor (s.synPh[(size_t) k] / 6.283185307179586);
                double ph = s.synPh[(size_t) k], m = s.outMag[(size_t) k];
                if (scr > 0.0) ph += rng.bip() * 3.141592653589793 * scr;
                if (holes > 0.0 && rng.uni() < holes) m = 0.0;
                if (c == 1 && spread > 0.0) ph += spreadPh (k) * spread;
                m *= gainMul * (spN == 4 ? 0.5 : spN == 3 ? 0.577 : 1.0);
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
        // page 2
        int outSlots = 2, motionMode = 0, lfoTgt[2] = { 0, 1 }, lfoShape[2] = { 0, 1 }, wkTgt = 2, rhMode = 0, rhSteps = 16, rhPulses = 5, rhRot = 0, rhRate = 0, folTgt = 0, trig = 0, chord = 0, chordRoot = 0, rvPlace = 1, trackedPC = 0, burstLeft = 0, burstCd = 0, curStep = 0, pendingDelay = -1;
        double motionRate = 0.5, motionPh = 0.0, motionAng = 0.0, distance = 1.0, rearLin = 1.0, lfoRate[2] = { 0.3, 0.5 }, lfoDepth[2] = { 0.0, 0.0 }, lfoPh[2] = { 0.0, 0.0 }, lfoSh[2] = { 0.0, 0.0 }, lfoRnd[2] = { 0.0, 0.0 }, lfoPrev[2] = { 0.0, 0.0 }, modV1 = 0.0, modV2 = 0.0,
               wkSpeed = 0.5, wkDepth = 0.0, walkV = 0.0, walkT = 0.0, rhSwing = 0.0, rhSkip = 0.0, folAmt = 0.0, folAtk = 0.99, folRel = 0.999, folThr = 0.06, env = 0.0, duckEnv = 0.0,
               chordOct = 0.0, followPitch = 0.0, rvWidth = 1.0, rvRear = 0.7, rvDuck = 0.0, bpmHost = 120.0, ppqNow = 0.0, rhOrigin = 0.0, position0 = 0.4, size0 = 0.45, pitch0 = 0.0, density0 = 0.55;
        long long lastStep = -1000000;
        bool playingHost = false, gateOpen = true, rearmed = true;
        double acc[8] = {}, spL[8] = {}, spR[8] = {};
        sk::Yin yin;
        int spawned = 0;
    public:
        int grainsSpawned() const { return spawned; }
        int currentStep() const { return curStep; }
    private:
        int lofiLvl = 0; unsigned tick = 0, modTick = 0, holdN = 0;               // unsigned: they may wrap round
        int cap = 0, ringLen = 48000, revHold = 0, bufLen = 48000, wr = 0, filled = 0, qualityNow = -1, slotsUsed = 2, spCount = 0;
        std::vector<float> bufL, bufR;
        bool syncOn = false, foldIn = false, frozenLatch = false; int syncNote = 1, freezeQ = 0; double qBeat = 0.0;
        bool stereoBuf = true, lofi = false, frozenReq = false, frozen = false, cached = false, revCached = false, fireNow = false;
        static constexpr int kTails = 24;
        std::array<Grain, kMaxGrains> grains; std::array<Grain, kTails> tails;
        // 1.23.0: the crossovers
        double rateM = 1.0, lastNrm = 1.0, fMix = 0.0, fbTrim = 1.0, difIn = 1.0, aOff = 0.0, aNow = 0.0, foldS = 0.0, monoS = 0.0, rvFs = 1.0, rvBs = 0.0, rvCs = 0.0, preCur = 0.0, preNew = 0.0, preX = 0.0, spLt[8] = {}, spRt[8] = {};
        bool texJump = false, texFirst = true; int spLeft = 0, spSlots = 0, seamCap = 0, seamN = 0, seamLen = 0, seamAt = 0; long long beatIdx = 0; std::vector<float> seamL, seamR;
        double countdown = 1.0, drift = 0.0, xfadeFrac = 0.1, overlapNow = 1.0, headLagNow = 0.0;
        double fbPrev[2] = { 0.0, 0.0 }, holdL = 0.0, holdR = 0.0;
        std::array<sk::Biquad, 2> fbHp;
        std::array<sk::Biquad, 8> texLp, texHp; std::array<Diffuser, 8> diff;
        bool cloudsTex = false; int modePrev = -1; float delGlideMs = 0.0f; double fbFc = -1.0, freezeLp = 0.0, freezeK = 1.0, cntS = 0.0, cntRiseK = 0.1, cntFallK = 0.01, tS = 0.0, tapeV = 0.0; bool glideOn = false;
        std::array<sk::Fdn8, 2> fdn;
        std::array<sk::Ring, 2> pre;
        std::array<sk::Limiter, 4> lim;
        sk::SpecAnalyser wetSpec;
        sk::Rng rng;
        int spN = 1; double spR4[4] = { 1.0, 1.0, 1.0, 1.0 };
        Fft fft; std::vector<double> win, fre, fim, are, aim, phA, magB, phB, trueW;
        std::array<SpChan, 2> sp;
        float last[kNumParams] = {}; std::array<float, kNumParams> pv {};
        int mode = 0, quant = 0;
        double position = 0.4, size = 0.45, pitch = 0.0, density = 0.55, texture = 0.3, scatter = 0.15, jitter = 0.0, reverseP = 0.0, spread = 0.5, inG = 1.0,
               feedback = 0.0, mix = 0.5, rev = 0.25, preSamples = 0.0, outG = 1.0;
        double inPk = 0.0, outPk = 0.0; float fireView = 0.0f; double mixS = 0.5, outS = 1.0, smK = 0.002; bool gSnap = false, ran = false; int lastReg = -1;
        double inGS = 1.0, fbS = 0.0, revS = 0.25, rvWidthS = 1.0, rvDuckS = 0.0, revSizeT = 1.3, revSizeS = 1.3, sizeK = 0.0004, revTimeV = 3.0, revDampHz = 7000.0, revModV = 1.0, revTimeT = 3.0, revModT = 1.0; bool frozenWas = false;
        void setFdn() { fdn[0].set (revSizeS, revTimeV, revDampHz, revModV); fdn[1].set (revSizeS * 1.07, revTimeV, revDampHz, revModV); }
        double stability = 0.0, charge = 0.0, dischargeSpread = 0.0; float chargeTime = 0.0f, dischAmt = 0.6f, dischView = 0.0f; bool dischAuto = true, dischargeReq = false, dischargeActive = false; int dischargeLeft = 0, dischargeCd = 0;
    };
}
