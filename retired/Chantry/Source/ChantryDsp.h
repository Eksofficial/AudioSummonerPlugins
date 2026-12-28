#pragma once

// Chantry DSP (plain C++, no JUCE): chorus, flanger, comb filter, choir and reverb in one bank of delay lines.
//
//   Density runs the bank from one short line (Flange), through a few voices (Chorus) and a resonant pair (Comb) and six singing lines (Choir)
//   to sixteen lines mixed together (Room). The count of lines, every line's length, how much they feed back and how strongly they are mixed
//   into each other change smoothly with it (a line that has not arrived yet fades in).
//   Each line: input, then a delay (its length moved by a slow wave), a damping low-pass, and the feedback matrix: every line feeds itself
//   (Feedback, signed) at low Density and all of them feed each other through a Householder matrix (Decay, so the loop is a reverb) at high.
//   Tune: a line's length can be snapped to an integer number of periods of a note of the scale (root + step), so it rings at that note.
//   Spread places the lines round the circle (left and right, or round a 5.1 / 7.1 room). Freeze holds the loop. Mix, Output, a look-ahead limiter.
// processMulti: in = 8 slots (L R C LFE Ls Rs Lsr Rsr), numIn = 1, 2, 6 or 8; out = the same slots. The dry channels pass through unchanged.

#include "SkDsp.h"
#include "SkPlace.h"
#include "SkSpatial.h"
#include "SkSpectrum.h"
#include "ChantryParams.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace chn
{
    class Dsp
    {
    public:
        enum Command { cmdNone = 0 };
        struct View
        {
            float density = 0.0f, lines = 1.0f, roomness = 0.0f;
            std::array<float, kLines> lengthMs {}, level {}, note {};      // per line: the length now, its peak (0..1), the pitch class it is tuned to (0..12, 12 = free)
            std::array<float, sk::SpecAnalyser::kCols> spec {};             // the live spectrum of the wet sound, as Matterize draws it (SkSpectrum.h)
            float inLevel = 0.0f, outLevel = 0.0f;
            int slots = 2;
            std::array<float, 16> crowdLvl {}, crowdAng {};                 // the crowd: how loud each voice is now (0..1) and where it sits (degrees)
            float crowdN = 0.0f, menace = 0.0f, crowdOut = 0.0f;            // the voices on now, the menace now, the crowd's output level (0..1)
            float journey = 0.0f; bool journeyOn = false; std::array<float, kLines> lineAng {};   // where each line sits in the room, in degrees (0 = in front)
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            const int n = (int) (2.05 * sr) + 16;                                           // up to a 1/2 note at 60 bpm (it held 1.37 s, so a 1/2 note under 88 bpm came early)
            const int pn = (int) (0.30 * sr) + 16;
            for (auto& r : pd) r.init (pn);
            for (int k = 0; k < kLines; ++k) { trim[k] = 1.0; panT[k] = 0.0; }
            fast.set (sr, 0.003, 0.12);
            for (auto& l : ln) { l.ring.init (n); l.ring.filled = 0; l.lpState = 0.0; l.len = 0.0; l.level = 0.0; l.gain = 0.0; }
            for (auto& l : lim) l.prepare (sr, 1.5, 80.0, true);
            wetSpec.prepare (sr); yin.prepare (sr);
            for (auto& a : apd) { a[0].init ((int) (0.0071 * sr) + 2); a[1].init ((int) (0.0107 * sr) + 2); a[2].init ((int) (0.0163 * sr) + 2); }
            earlyRing.init ((int) (0.12 * sr) + 16); cring.init ((int) (0.25 * sr) + 16);
            for (int i = 0; i < kNumParams; ++i) pv[(size_t) i] = kParams[i].def;
            cached = false; snapped = false; gSnap = false; naRun = 0; smK = 1.0 - sk::timeCoef (0.010, sr); crowdK = 1.0 - std::exp (-1.0 / (0.03 * sr)); jStep = 1.0 / (0.01 * sr);
            // the small glides below were set by ear at 48 kHz: the same time at every rate
            auto at48 = [this] (double c) { return sr == 48000.0 ? c : 1.0 - std::pow (1.0 - c, 48000.0 / sr); };
            cPlace = at48 (0.003); cVoice = at48 (0.0008); cDuckAtt = at48 (0.01); cGain = at48 (0.2); cEnvUp = at48 (0.01); cEnvDn = at48 (0.0005); cPeak = 1.0 - at48 (0.0003);
            crowdSnap = false; lcS = 20.0; hcS = 20000.0;
            reset();
        }
        void reset()
        {
            for (auto& l : ln) { l.ring.filled = 0; l.lpState = 0.0; }
            for (auto& l : lim) l.reset();
            fast.v = 0.0;                                                                     // a non-finite level stayed in the follower for good
            wetSpec.reset(); yin.reset(); for (auto& a : apd) for (auto& x : a) x.clear(); earlyRing.clear(); cring.clear(); for (auto& c : cv) c = CVoice(); crowdOutPk = 0.0; frzAmt = 0.0; frzLoop = 0.0; preInit = false; difS = diffuse; earlyS = early; jT = 0.0; jRunning = false; inEnv = 0.0; quietFor = 0; trackedPC = 0; rearmed = true; for (auto& l : ln) { l.loSt = l.hiSt = l.hpSt = l.lp2 = 0.0; }
            for (auto& r : pd) r.clear(); for (auto& b : hp) b.reset(); for (auto& b : lp) b.reset(); duckSm = 1.0;
            tick = 0; lfoPhase = 0.0; dcIn = dcOut = 0.0; inPk = outPk = 0.0;
        }
        void regenerate (unsigned int) {}
        void setOutput (sk::OutMode, double) {}
        void command (int) {}
        void setTransport (double bpm, double, bool playing)
        {
            if (bpm > 20.0 && bpm < 400.0 && bpm != hostBpm) { hostBpm = bpm; cached = false; }
            if (playing && ! playingHost && jMode == 1) { jT = 0.0; jRunning = true; }
            playingHost = playing;
        }
        int getLatencySamples() const { return lim[0].latency(); }
        int maxLatencySamples() const { return getLatencySamples(); }

        void setParams (const float* v)
        {
            if (cached && std::memcmp (v, last, sizeof last) == 0) return;
            std::memcpy (last, v, sizeof last); cached = true;
            density = v[pDensity]; size = v[pSize] * 0.01; feedback = v[pFeedback] * 0.01; decay = v[pDecay]; damping = v[pDamping] * 0.01;
            sync = v[pSync] > 0.5f; noteIx = std::clamp ((int) (v[pSizeNote] + 0.5f), 0, 9); modIx = std::clamp ((int) (v[pModNote] + 0.5f), 0, 5);
            preMs = v[pPreDelay]; lowCut = v[pLowCut]; highCut = v[pHighCut]; duck = v[pDuck] * 0.01;
            for (int k = 0; k < kLines; ++k) { trim[k] = sk::dbToLin (v[pLvl0 + k]); panT[k] = v[pPan0 + k] * 0.01; }
            modRate = v[pModRate]; modDepth = v[pModDepth] * 0.01; spread = v[pSpread] * 0.01;
            root = std::clamp ((int) (v[pRoot] + 0.5f), 0, 11); scale = std::clamp ((int) (v[pScale] + 0.5f), 0, 9); tune = v[pTune] * 0.01; freeze = v[pFreeze] > 0.5f;
            mix = v[pMix] * 0.01; outG = sk::dbToLin (v[pOutput]);
            dryW = std::cos (mix * 1.5707963267948966); wetW = std::sin (mix * 1.5707963267948966); crowdW = std::max (0.75, wetW);
            for (auto& l : lim) l.setCeiling (sk::dbToLin (v[pCeiling]));
            mask = 0; for (int i = 0; i < 12; ++i) if (v[pNote0 + i] > 0.5f) mask |= 1 << i;
            glideMs = v[pGlide]; fineCt = v[pFine]; octSpread = v[pOctSpread] * 0.01; followRoot = v[pFollowRoot] > 0.5f;
            jMode = std::clamp ((int) (v[pJMode] + 0.5f), 0, 2); jFrom = v[pJFrom]; jTo = v[pJTo]; jBars = v[pJBars]; jCurve = v[pJCurve] * 0.01;
            place = std::clamp ((int) (v[pPlace] + 0.5f), 0, 3); rotateRad = v[pRotate] * 0.017453292519943295; rearLin = sk::dbToLin (v[pRearLvl]); send = std::clamp ((int) (v[pSend] + 0.5f), 0, 1);
            rtLow = v[pRtLow]; rtMid = v[pRtMid]; rtHigh = v[pRtHigh]; early = v[pEarly] * 0.01; diffuse = v[pDiffuse] * 0.01;
            crowdN = v[pCrowd]; crowdType = std::clamp ((int) (v[pCrowdType] + 0.5f), 0, 3); crowdLin = sk::dbToLin (v[pCrowdLvl]); crowdScat = v[pCrowdScatter] * 0.01; crowdDet = v[pCrowdDetune] * 0.01; menace = v[pMenace] * 0.01;
            if (! gSnap || ! snapped) { dryS = dryW; wetS = wetW; crowdS = crowdW; outS = outG; crowdLinS = crowdLin; for (int k = 0; k < kLines; ++k) trimS[k] = trim[k]; difS = diffuse; earlyS = early; gSnap = true; }
            loopHp = v[pLoopHp]; loopLp = v[pLoopLp]; frzIn = v[pFrzIn]; frzOut = v[pFrzOut]; frzSlow = v[pFrzMode] > 0.5f; duckRel = v[pDuckRel];
        }

        void fillView (View& v) const
        {
            v.density = (float) densSm; v.lines = (float) nAct; v.roomness = (float) room;
            for (int k = 0; k < kLines; ++k) { v.lengthMs[(size_t) k] = (float) (ln[(size_t) k].len * 1000.0 / sr); v.level[(size_t) k] = (float) std::min (1.0, ln[(size_t) k].level); v.note[(size_t) k] = (float) noteOf[k]; }
            v.spec = wetSpec.cols();
            v.inLevel = (float) std::min (1.0, inPk); v.outLevel = (float) std::min (1.0, outPk); v.slots = slotsUsed;
            for (int k = 0; k < kLines; ++k) v.lineAng[(size_t) k] = (float) lineAngDeg[k];
            for (int q = 0; q < 16; ++q) { v.crowdLvl[(size_t) q] = (float) std::min (1.0, cv[(size_t) q].lvl * 4.0); v.crowdAng[(size_t) q] = (float) crowdAngDeg[q]; }
            v.crowdN = (float) crowdN; v.menace = (float) menace; v.crowdOut = (float) std::min (1.0, crowdOutPk * 2.0);
            v.journeyOn = jMode > 0; v.journey = jMode > 0 && jRunning ? (float) std::min (1.0, jT / std::max (0.1, jBars * 4.0 * 60.0 / hostBpm)) : 0.0f;
        }

        // ---- the axis (also used by the window)
        static double kf (double d, const double* v5)
        {
            const double x = std::clamp (d, 0.0, 100.0) * 0.04; const int i = std::min (3, (int) x); const double f = x - i;
            return v5[i] + (v5[i + 1] - v5[i]) * f;
        }
        static double kfLog (double d, const double* v5)
        {
            const double x = std::clamp (d, 0.0, 100.0) * 0.04; const int i = std::min (3, (int) x); const double f = x - i;
            return std::exp (std::log (v5[i]) + (std::log (v5[i + 1]) - std::log (v5[i])) * f);
        }
        // a line's untuned length in ms at Density d (before Size)
        static double baseMs (int k, double d)
        {
            static const double prime[16] = { 21.3, 27.7, 31.9, 38.9, 43.7, 49.3, 53.1, 59.9, 64.7, 71.3, 77.9, 83.3, 89.1, 93.7, 101.9, 109.1 };
            const double v5[5] = { 3.0 + 1.7 * k, 14.0 + 4.3 * k, 5.0 + 2.5 * k, 12.0 + 5.7 * k, prime[k] };
            return kfLog (d, v5);
        }
        // the frequency a line rings at: its step of the scale, climbing, from the root (C2 up)
        static double pitchHz (int k, int rootNote, int scaleIx, int* pitchClass = nullptr)
        {
            static const int steps[9][7] = { { 0, 2, 4, 5, 7, 9, 11 }, { 0, 2, 3, 5, 7, 8, 10 }, { 0, 7, -1, -1, -1, -1, -1 }, { 0, -1, -1, -1, -1, -1, -1 },
                                              { 0, 2, 4, 7, 9, -1, -1 }, { 0, 2, 4, 6, 8, 10, -1 }, { 0, 3, 6, 9, -1, -1, -1 }, { 0, 4, 7, 11, -1, -1, -1 }, { 0, 3, 7, 10, -1, -1, -1 } };
            scaleIx = std::clamp (scaleIx, 0, 8);                                            // Custom (9) has no row here: the notes screen read past the table
            int n = 0; while (n < 7 && steps[scaleIx][n] >= 0) ++n;
            const int semis = steps[scaleIx][k % n] + 12 * (k / n);
            const int midi = 36 + rootNote + semis;
            double f = 440.0 * std::pow (2.0, (double) (midi - 69) / 12.0);
            while (f > 1800.0) f *= 0.5;
            if (pitchClass) *pitchClass = (rootNote + steps[scaleIx][k % n]) % 12;
            return f;
        }

        // a line's pitch with the page-2 settings: a custom scale (the ticked notes, from the root up), octave spread and fine tune
        double pitchHzX (int k, int rootNote, int scaleIx, int* pitchClass) const
        {
            int steps[12], n = 0;
            if (scaleIx == 9)
            {
                for (int i = 0; i < 12; ++i) { const int pcI = (rootNote + i) % 12; if (mask & (1 << pcI)) steps[n++] = i; }
                if (n == 0) { steps[0] = 0; n = 1; }
            }
            else
            {
                static const int sc[9][7] = { { 0, 2, 4, 5, 7, 9, 11 }, { 0, 2, 3, 5, 7, 8, 10 }, { 0, 7, -1, -1, -1, -1, -1 }, { 0, -1, -1, -1, -1, -1, -1 },
                                              { 0, 2, 4, 7, 9, -1, -1 }, { 0, 2, 4, 6, 8, 10, -1 }, { 0, 3, 6, 9, -1, -1, -1 }, { 0, 4, 7, 11, -1, -1, -1 }, { 0, 3, 7, 10, -1, -1, -1 } };
                while (n < 7 && sc[std::clamp (scaleIx, 0, 8)][n] >= 0) { steps[n] = sc[std::clamp (scaleIx, 0, 8)][n]; ++n; }
            }
            const int wraps = k / n, semis = steps[k % n] + 12 * (int) std::lround ((double) wraps * octSpread);
            const int midi = 36 + rootNote + semis;
            double f = 440.0 * std::pow (2.0, (double) (midi - 69) / 12.0 + fineCt / 1200.0);
            while (f > 1800.0) f *= 0.5;
            if (pitchClass) *pitchClass = (rootNote + steps[k % n]) % 12;
            return f;
        }

        void processMulti (const double* inRaw, int numIn, double* out)
        {
            const int n = numIn >= 8 ? 8 : (numIn >= 6 ? 6 : std::max (1, std::min (2, numIn)));
            double in[8] = {};                                                              // a non-finite or absurd (over +120 dBFS) sample silenced the lines for good
            for (int c = 0; c < n; ++c) in[c] = std::isfinite (inRaw[c]) ? std::clamp (inRaw[c], -1.0e6, 1.0e6) : 0.0;
            slotsUsed = n;
            if ((tick++ & 15) == 0) { if (tick > (1 << 30)) tick -= (1 << 30) - 256; update (n); }
            double inL = in[0], inR = n >= 2 ? in[1] : in[0];
            if (n > 2)                                                                  // 1.22.0: on 5.1 / 7.1 the centre and the surrounds feed the lines too (they used to hear L and R only)
            {
                double sl = in[4], sr2 = in[5]; if (n >= 8) { sl += in[6]; sr2 += in[7]; }
                inL += 0.7071 * (in[2] + sl); inR += 0.7071 * (in[2] + sr2);
            }
            const double mono = 0.5 * (inL + inR), peakIn = std::max (std::abs (inL), std::abs (inR));   // 1.22.0: Duck, On Play and Follow Pitch hear both sides (they heard the left only)
            // the pre-delay: the lines hear the sound a little late (1.22.0: a change crossfades to the new time instead of sweeping, which bent the pitch and clicked)
            pd[0].push (inL); pd[1].push (inR);
            {
                const double preT = std::clamp (preMs * 0.001 * sr, 0.0, (double) pd[0].size - 8.0);
                if (! preInit) { preA = preB = preT; preX = 1.0; preInit = true; }
                if (preX >= 1.0 && std::abs (preT - preA) > 0.5) { preB = preT; preX = 0.0; }
            }
            double sL, sR;
            if (preX < 1.0)
            {
                preX = std::min (1.0, preX + 1.0 / (0.02 * sr));
                const double g = std::sin (preX * 1.5707963267948966), h = std::cos (preX * 1.5707963267948966);
                sL = h * pd[0].read (preA) + g * pd[0].read (preB); sR = h * pd[1].read (preA) + g * pd[1].read (preB);
                if (preX >= 1.0) preA = preB;
            }
            else { sL = pd[0].read (preA); sR = pd[1].read (preA); }
            double sM = 0.5 * (sL + sR);
            const double dkLvl = fast.process (peakIn);
            { const double x = std::min (1.0, dkLvl * 7.0), tg = 1.0 - duck * x; duckSm += (tg - duckSm) * (tg < duckSm ? cDuckAtt : 1.0 - std::exp (-1.0 / (std::max (0.02, duckRel) * 0.001 * sr))); }
            // the input's level (a new note or hit starts a Journey) and pitch (Follow pitch moves the root); the rings turn
            { const double l = peakIn; const double c = l > inEnv ? cEnvUp : cEnvDn; inEnv = (1.0 - c) * inEnv + c * l; }
            if (inEnv > 0.04 && rearmed) { rearmed = false; if (jMode == 2) { jT = 0.0; jRunning = true; } }
            if (inEnv < 0.015) { if (quietFor <= (int) (0.25 * sr)) ++quietFor; else rearmed = true; } else quietFor = 0;
            if (followRoot) { yin.push (mono); if ((tick & 255) == 0 && yin.voiced && yin.conf > 0.6 && yin.f0 > 30.0) trackedPC = ((int) std::lround (12.0 * std::log2 (yin.f0 / 261.6255653)) % 12 + 12) % 12; }
            ringPh += 6.283185307179586 * 0.05 / sr; if (ringPh > 6.283185307179586) ringPh -= 6.283185307179586;
            { const double tgt = freeze ? 1.0 : 0.0, cf = tgt > frzAmt ? 1.0 - std::exp (-1.0 / (std::max (0.005, frzIn) * sr)) : 1.0 - std::exp (-1.0 / (std::max (0.005, frzOut) * sr)); frzAmt += (tgt - frzAmt) * cf;
              // 1.22.0: the loop closes in 2 ms when Freeze goes on (only the input fades over Freeze In), so nothing held is lost on the way in
              frzLoop += (tgt - frzLoop) * (freeze ? 1.0 - std::exp (-1.0 / (0.002 * sr)) : cf); }
            rfS += ((room > 0.5 ? 1.0 : 0.0) - rfS) * (1.0 - std::exp (-1.0 / (0.03 * sr)));
            // diffusion: the lines hear a smeared sound
            difS += (diffuse - difS) * smK;                                             // 1.22.0: Diffusion glides, and its all-passes always run (switching it on clicked)
            {
                const double g = 0.35 + 0.35 * difS;
                const double dL = apd[0][2].process (apd[0][1].process (apd[0][0].process (sL, g), g), g), dR = apd[1][2].process (apd[1][1].process (apd[1][0].process (sR, g), g), g);
                if (difS > 1.0e-4) { sL = sL * (1.0 - difS) + dL * difS; sR = sR * (1.0 - difS) + dR * difS; sM = 0.5 * (sL + sR); }
            }
            int na = std::max (1, (int) std::ceil (nAct - 1.0e-9));
            while (na < naRun && ln[(size_t) na].gain > 1.0e-4) ++na;                          // a line on its way out runs until its fade is done (a jump of Density cut it off)
            // 1.21.0: a line that comes back on starts empty (it used to keep the sound it held when it went off, and played it again)
            for (int k = naRun; k < na; ++k) { Line& l = ln[(size_t) k]; l.ring.filled = 0; l.lpState = l.loSt = l.hiSt = l.hpSt = l.lp2 = 0.0; l.level = 0.0; l.inj = tick > 1 ? 0.0 : 1.0; }
            naRun = na;
            // 1. what the lines say now
            double rd[kLines], sum = 0.0, gsq = 0.0;
            modS += (modSamples - modS) * crowdK;                                             // Mod Depth glides (it moved every line at once, a click)
            const double lfoS = std::sin (lfoPhase), lfoC = std::cos (lfoPhase);
            for (int k = 0; k < na; ++k)
            {
                Line& l = ln[(size_t) k];
                // 1.22.0: a length that has to move by more than an octave at once (Tempo Sync, Journey, a jump of Size or Density) dips the line for 10 ms and jumps,
                // instead of sweeping the whole delay in a few ms (a loud whoosh and a click); smaller moves still glide
                if (l.jumping) { l.jg -= jStep; if (l.jg <= 0.0) { l.jg = 0.0; l.len = l.target; l.jumping = false; } }
                else { if (l.jg < 1.0) l.jg = std::min (1.0, l.jg + jStep); l.len += (l.target - l.len) * lenK; }
                const double lfo = lfoS * l.lfoC + lfoC * l.lfoS;                       // sin (lfoPhase + 2 pi k / lines), 1.22.0: spaced by the smooth line count (a new line moved every line's wave at once)
                double d = l.len + modS * lfo;
                d = std::clamp (d, 2.0, (double) l.ring.size - 8.0);
                rd[k] = readLine (l, d) * l.jg;
                sum += rd[k] * l.gain; gsq += l.gain * l.gain;                          // 1.21.0: a line joins the room's matrix as it fades in
            }
            lfoPhase += 6.283185307179586 * modRateNow / sr; if (lfoPhase > 6.283185307179586) lfoPhase -= 6.283185307179586;
            // 2. the loop: each line feeds itself at low Density and all of them feed each other (a Householder matrix) at high
            double wet[8] = {};
            const double hh = gsq > 1.0e-9 ? 2.0 / gsq : 0.0;                           // a Householder reflection on the lines weighted by their fade: still lossless
            for (int k = 0; k < na; ++k)
            {
                Line& l = ln[(size_t) k];
                const double own = rd[k], mixed = rd[k] - hh * l.gain * sum;
                // the room's tone: the lows and the highs of the matrix decay at their own times
                l.loSt = l.loK * l.loSt + (1.0 - l.loK) * mixed; l.hiSt = l.hiK * l.hiSt + (1.0 - l.hiK) * mixed;
                const double mixedAdj = mixed + room * (l.rLow * l.loSt + l.rHigh * (mixed - l.hiSt));
                double fbv = (1.0 - room) * l.fbSelf * own + room * l.fbRoom * mixedAdj;                    // signed own feedback, then the room's matrix
                // 1.22.0: a frozen loop is lossless: each line on its own, or the whole room's matrix (a blend of the two lost the sound), with no tone tilt or loop filters
                if (frzLoop > 0.0005) { const double fz = ((1.0 - rfS) * own + rfS * mixed) * l.slowG; fbv = (1.0 - frzLoop) * fbv + frzLoop * fz; }
                if (lhA > 0.0) { l.hpSt = l.hpK * l.hpSt + (1.0 - l.hpK) * fbv; fbv -= (1.0 - frzLoop) * lhA * l.hpSt; }       // the loop's own high-pass
                l.lpState = l.lpK * l.lpState + (1.0 - l.lpK) * fbv; double fbd = (1.0 - frzLoop) * l.lpState + frzLoop * fbv;
                if (llA > 0.0) { l.lp2 = l.lpK2 * l.lp2 + (1.0 - l.lpK2) * fbd; const double a = (1.0 - frzLoop) * llA; fbd = a * l.lp2 + (1.0 - a) * fbd; }           // the loop's own low-pass
                fbd = softClip (fbd);
                // what the line hears: even lines lean to the left input, odd lines to the right, and a line with no partner (one line, or the last of an odd number) hears both
                // (1.22.0: a line that is joining its partner moves from both inputs to its own side as the partner fades in, and a change of side glides)
                l.sw += ((send == 0 ? sideR[k] : (double) (k & 1)) - l.sw) * cPlace;
                const double src = n < 2 ? sM : l.lam * 0.5 * (sL + sR) + (1.0 - l.lam) * ((0.75 - 0.5 * l.sw) * sL + (0.25 + 0.5 * l.sw) * sR);
                // while frozen, the input that still comes in over Freeze In adds up to about one pass, so a long Freeze In does not pile the sound up
                const double injF = (1.0 - frzLoop + frzLoop * l.frzInj) * l.inj;
                if (l.inj < 1.0) l.inj = std::min (1.0, l.inj + 2.0 * jStep);                // 1.22.0: a line that has just come on starts hearing the input over 5 ms (a hard start clicked a line-length later)
                l.ring.push (src * injG * (1.0 - frzAmt) * injF + fbd); if (l.ring.filled < l.ring.size) ++l.ring.filled;
                trimS[k] += (trim[k] - trimS[k]) * smK;                                   // 1.21.0: line levels glide
                const double lv = rd[k] * l.gain * trimS[k];
                l.level = std::max (l.level * cPeak, std::abs (lv));
                // place the line round the room
                for (int c = 0; c < n; ++c) { l.cur[c] += (l.pan[c] - l.cur[c]) * cPlace; wet[c] += lv * l.cur[c]; }      // a change of place glides over a few ms (1.22.0: Send = Pan too, it jumped)
            }
            // the crowd: a bank of voices, each a late, drifting, filtered copy of the input at its own place; they come in one by one
            // (1.20.0: on their own bus, heard at least at 75 % whatever the Mix, so a crowd is a crowd even on a mostly dry setting)
            double cb[8] = {};
            {
                const bool want = crowdN > 0.0, any = want || crowdAct > 0.0005;
                cring.push (mono);                                                      // 1.22.0: always listening, so a crowd that comes back on does not replay old sound
                crowdNormS += (crowdNorm - crowdNormS) * smK; crowdLinS += (crowdLin - crowdLinS) * smK;      // Crowd Level glides
                if (any)
                {
                    crowdAct = 0.0; double cp = 0.0;
                    for (int q = 0; q < 16; ++q)
                    {
                        CVoice& c = cv[(size_t) q];
                        const double tg = std::clamp (crowdN - q, 0.0, 1.0);
                        c.g += (tg - c.g) * cVoice; crowdAct = std::max (crowdAct, c.g);
                        c.d0 += (c.d0T - c.d0) * crowdK; c.depth += (c.depthT - c.depth) * crowdK; c.drive += (c.driveT - c.drive) * crowdK; c.hpK += (c.hpKT - c.hpK) * crowdK; c.lpK += (c.lpKT - c.lpK) * crowdK; c.trem += (c.tremT - c.trem) * crowdK;   // 1.22.0: Menace and Crowd Type glide (the voices jumped)
                        if (c.g < 0.0002) { c.lvl *= 0.999; c.turning = false; continue; }
                        // the three slow waves turn by a rotation, set right from their phases at every control step (the same waves for a fraction of the work)
                        if (! c.turning || (tick & 15) == 1)
                        {
                            c.turning = true; const double p0[3] = { c.ph, c.tph, c.bph }, r0[3] = { c.rate, c.trRate, c.bRate };
                            for (int w = 0; w < 3; ++w) { const double a = 6.283185307179586 * p0[w], b = 6.283185307179586 * r0[w] / sr; c.wS[w] = std::sin (a); c.wC[w] = std::cos (a); c.tS[w] = std::sin (b); c.tC[w] = std::cos (b); }
                        }
                        for (int w = 0; w < 3; ++w) { const double q0 = c.wS[w]; c.wS[w] = q0 * c.tC[w] + c.wC[w] * c.tS[w]; c.wC[w] = c.wC[w] * c.tC[w] - q0 * c.tS[w]; }
                        c.ph += c.rate / sr; if (c.ph > 1.0) c.ph -= 1.0; c.tph += c.trRate / sr; if (c.tph > 1.0) c.tph -= 1.0; c.bph += c.bRate / sr; if (c.bph > 1.0) c.bph -= 1.0;
                        double d = c.d0 + c.depth * c.wS[0];
                        d = std::clamp (d, 2.0, (double) cring.size - 8.0);
                        double y = readCubic (cring, d);
                        c.hpS = c.hpK * c.hpS + (1.0 - c.hpK) * y; y -= c.hpS;
                        c.lpS = c.lpK * c.lpS + (1.0 - c.lpK) * y; c.lpS2 = c.lpK * c.lpS2 + (1.0 - c.lpK) * c.lpS; y = c.lpS2;
                        const double s = c.wS[1], trem = 1.0 - c.trem * (0.5 + 0.5 * s) * (0.5 + 0.5 * s);
                        const double breath = 0.75 + 0.25 * c.wS[2];
                        y *= trem * breath;
                        if (c.drive > 1.001) y = std::tanh (y * c.drive) / std::sqrt (c.drive);
                        y *= c.g * crowdLinS * crowdNormS; c.lvl = std::max (c.lvl * cPeak, std::abs (y)); cp += std::abs (y);
                        for (int ch = 0; ch < n; ++ch) cb[ch] += y * c.pan[ch];
                    }
                    crowdOutPk = std::max (crowdOutPk * cPeak, cp);
                }
            }
            earlyRing.push (sM);                                                         // 1.22.0: always listening, and the amount glides
            earlyS += (early - earlyS) * smK;
            if (earlyS > 1.0e-4)
            {
                static const double tm[6] = { 0.0073, 0.0131, 0.0199, 0.0293, 0.0417, 0.0539 }, tg[6] = { 0.7, 0.6, 0.5, 0.4, 0.3, 0.25 };
                // the taps fall one by one, left first, so the left (and Ls) got 1.4 to 1.9 dB more: each pair of sides is levelled, its total power as before
                // (and they are read on whole samples: between two samples each lost a different part of its highs)
                static const double lv2[2] = { 0.922444, 1.101111 }, lvF[2] = { 0.929637, 1.089208 }, lvR[2] = { 0.905539, 1.131923 };
                for (int t = 0; t < 6; ++t)
                {
                    const double v = earlyRing.readInt ((int) std::lround (tm[t] * sr)) * tg[t] * earlyS * 1.6;
                    if (n == 1) wet[0] += v; else if (n == 2) wet[t & 1] += v * lv2[t & 1]; else { const int c = (t & 1) + ((t & 2) ? 4 : 0); wet[c] += v * (c >= 4 ? lvR[t & 1] * rearLin : lvF[t & 1]); }
                }
            }
            for (int c = 0; c < n; ++c)                                                  // Low Cut and High Cut: on the lines' sound only (1.22.0: always running, faded out at the ends instead of switched)
            {
                const double x0 = wet[c], x1 = lcDry * x0 + (1.0 - lcDry) * hp[(size_t) c].process (x0);
                wet[c] = hcDry * x1 + (1.0 - hcDry) * lp[(size_t) c].process (x1);
            }
            // the analyser hears the wet sound (before the mix)
            { double wm = 0.0; for (int c = 0; c < std::min (n, 2); ++c) wm += wet[c] * wetG; wetSpec.push (0.5 * wm); }
            // 3. mix, output, the limiter on each pair
            double o[8] = {};
            dryS += (dryW - dryS) * smK; wetS += (wetW - wetS) * smK; crowdS += (crowdW - crowdS) * smK; outS += (outG - outS) * smK;   // 1.21.0: Mix and Output glide
            bool sick = false;
            for (int c = 0; c < n; ++c)
            {
                if (! std::isfinite (wet[c]) || ! std::isfinite (cb[c])) sick = true;
                const double w = std::isfinite (wet[c]) ? wet[c] * wetG * duckSm : 0.0;
                const double cw = std::isfinite (cb[c]) ? cb[c] * wetG * duckSm : 0.0;
                o[c] = (in[c] * dryS + w * wetS + cw * crowdS) * outS;             // equal power (1.20.0): the effect is stronger through the middle of the Mix
            }
            for (int pr = 0; pr < 4; ++pr) lim[(size_t) pr].process (o[pr * 2], o[pr * 2 + 1], o[pr * 2], o[pr * 2 + 1]);
            double op = 0.0, ip = std::max (std::abs (inL), std::abs (inR));
            for (int k = 0; k < 8; ++k) { out[k] = k < n ? o[k] : 0.0; op = std::max (op, std::abs (out[k])); }
            if (sick || ! std::isfinite (op))                                               // start again (the wet sound used to stay silent); a journey under way goes on
            {
                const double t = jT; const bool run = jRunning; for (int k = 0; k < 8; ++k) out[k] = 0.0; op = 0.0; reset(); jT = t; jRunning = run;
            }
            if (n == 1) out[1] = out[0];                                                    // a mono track into a stereo output: the right side was silent
            inPk = std::max (inPk * cPeak, ip); outPk = std::max (outPk * cPeak, op);
        }
        void process (double inL, double inR, double* out) { const double i2[2] = { inL, inR }; processMulti (i2, 2, out); }

    private:
        // a line's ring: only the last `filled` samples count, older ones read as silence. A line that comes on (or a restart) empties it without
        // writing megabytes on the audio thread, and copying an empty one (the kit restarts from a clean copy of the engine) copies nothing.
        struct LineRing : sk::Ring
        {
            int filled = 0;
            LineRing() = default;
            LineRing (const LineRing&) = default;
            LineRing& operator= (const LineRing& o)
            {
                if (this == &o) return *this;
                if (o.filled > 0 || buf.size() != o.buf.size()) buf = o.buf;
                size = o.size; mask = o.mask; pos = o.pos; filled = o.filled; return *this;
            }
        };
        struct Line
        {
            LineRing ring; double lfoS = 0.0, lfoC = 1.0, decLen = -1.0, decGain = -1.0; bool jumping = false; double inj = 1.0, jg = 1.0, lam = 0.0, sw = 0.0, slowG = 1.0, frzInj = 1.0, loSt = 0.0, hiSt = 0.0, hpSt = 0.0, lp2 = 0.0, loK = 0.0, hiK = 0.0, hpK = 0.0, lpK2 = 0.0, rLow = 0.0, rHigh = 0.0, lpState = 0.0, len = 0.0, target = 0.0, level = 0.0, gain = 0.0, fbSelf = 0.0, fbRoom = 0.0, lpK = 0.0, pan[8] {}, cur[8] {};
        };
        // a four-point (Hermite) read: a fractional delay that keeps the highs, so a loop does not go dull as it goes round
        static double readCubic (const sk::Ring& r, double d)
        {
            double rp = (double) (r.pos - 1) - d;
            while (rp < 0.0) rp += r.size;
            const int i = (int) rp; const double f = rp - i;
            const double y0 = r.buf[(size_t) ((i - 1) & r.mask)], y1 = r.buf[(size_t) (i & r.mask)], y2 = r.buf[(size_t) ((i + 1) & r.mask)], y3 = r.buf[(size_t) ((i + 2) & r.mask)];
            const double c1 = 0.5 * (y2 - y0), c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3, c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
            return ((c3 * f + c2) * f + c1) * f + y1;
        }
        static double readLine (const Line& l, double d)
        {
            const sk::Ring& r = l.ring; const int have = l.ring.filled;
            if (have >= r.size || d + 4.0 < (double) have) return readCubic (r, d);
            if (d > (double) have + 2.0) return 0.0;
            double rp = (double) (r.pos - 1) - d;                                           // across the edge of what the line has heard
            while (rp < 0.0) rp += r.size;
            const int i = (int) rp; const double f = rp - i;
            auto at = [&] (int j) { return ((r.pos - 1 - j) & r.mask) < have ? (double) r.buf[(size_t) (j & r.mask)] : 0.0; };
            const double y0 = at (i - 1), y1 = at (i), y2 = at (i + 1), y3 = at (i + 2);
            const double c1 = 0.5 * (y2 - y0), c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3, c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
            return ((c3 * f + c2) * f + c1) * f + y1;
        }
        // one step of a glide by ratio that lands exactly on its goal
        static double glideLog (double now, double goal, double k)
        {
            if (k >= 1.0 || std::abs (now - goal) <= 1.0e-5 * goal) return goal;
            return now * std::pow (goal / now, k);
        }
        static double glideLin (double now, double goal, double k) { return k >= 1.0 || std::abs (now - goal) <= 1.0e-6 ? goal : now + (goal - now) * k; }
        // how long the loop's low-passes hold a tone of frequency w (radians per sample), in samples
        double loopHold (double w, double dampK) const
        {
            auto late = [w] (double c) { return c > 0.0 ? std::atan2 (c * std::sin (w), 1.0 - c * std::cos (w)) / w : 0.0; };
            double h = late (dampK);
            if (llA > 0.0) h += llA * late (lpK2All);                                        // (the loop's high-pass only bends the lowest partial: following it would put all the others out of tune)
            return h;
        }
        static double softClip (double x) { const double a = std::abs (x); return a <= 1.0 ? x : (x < 0 ? -1.0 : 1.0) * (1.0 + std::tanh (a - 1.0)); }

        void update (int n)
        {
            const double ds = 16.0 / sr;
            double dEff = density;
            if (jMode > 0)
            {
                if (jRunning) { jT += ds; const double dur = std::max (0.1, jBars * 4.0 * 60.0 / hostBpm), u = std::min (1.0, jT / dur), e = std::pow (u, std::exp ((0.5 - jCurve) * 2.0)); dEff = jFrom + (jTo - jFrom) * e; }
                else dEff = jFrom;
            }
            densSm += (dEff - densSm) * (1.0 - std::exp (-ds / 0.05)); if (! snapped) densSm = dEff;
            const int rootEff = followRoot ? trackedPC : root;
            static const double nk[5] = { 1.0, 3.0, 2.0, 6.0, 16.0 };
            nAct = kf (densSm, nk);
            const double x = std::clamp ((densSm - 78.0) / 20.0, 0.0, 1.0); room = x * x * (3.0 - 2.0 * x);   // the lines join into a room only near the top of the axis
            if (! snapped) rfS = room > 0.5 ? 1.0 : 0.0;
            double sizeF = 0.35 * std::pow (6.3, size);
            if (sync)                                                                   // the longest line is the note
            {
                const int nl = std::max (1, (int) std::ceil (nAct - 1.0e-9));
                double noteMs = kNoteBeats[noteIx] * 60000.0 / hostBpm;
                while (noteMs > 2000.5) noteMs *= 0.5;                                      // longer than a line can hold (a 1/2 note under 60 bpm): half the note, still in time
                sizeF = noteMs / baseMs (nl - 1, densSm);
            }
            modRateNow = sync ? hostBpm / 60.0 / kModBeats[modIx] : modRate;
            {
                const double kc = snapped ? 1.0 - std::exp (-ds / 0.03) : 1.0;
                const double lc0 = lcS, hc0 = hcS;
                lcS = glideLog (lcS, std::max (20.0, lowCut), kc); hcS = glideLog (hcS, std::max (20.0, highCut), kc);
                lcDry = std::clamp ((40.0 - lcS) / 20.0, 0.0, 1.0); hcDry = std::clamp ((hcS - 15000.0) / 5000.0, 0.0, 1.0);
                auto share = [] (std::array<sk::Biquad, 8>& f) { for (int c = 1; c < 8; ++c) { f[(size_t) c].b0 = f[0].b0; f[(size_t) c].b1 = f[0].b1; f[(size_t) c].b2 = f[0].b2; f[(size_t) c].a1 = f[0].a1; f[(size_t) c].a2 = f[0].a2; } };
                if (! snapped || lcS != lc0) { hp[0].highpass (sr, lcS, 0.707); share (hp); }
                if (! snapped || hcS != hc0) { lp[0].lowpass (sr, std::min (hcS, 0.45 * sr), 0.707); share (lp); }
            }
            const double dk[5] = { 5.5, 7.0, 0.4, 2.4, 1.4 };                 // 1.20.0: deeper (was 3, 4, 0.25, 1.5, 0.9)
            modSamples = kf (densSm, dk) * modDepth * 0.001 * sr * 1.0;
            lenK = 1.0 - std::exp (-1.0 / (std::max (0.002, glideMs * 0.001) * sr));            // (per sample: it ran 16 times too fast, Glide 1000 ms took 62)
            if (! snapped) lenK = 1.0;
            // the level into and out of the lines, kept even along the axis
            const double ik[5] = { 1.0, 0.8, 0.9, 0.55, 0.35 }, wk[5] = { 0.9, 0.85, 0.95, 1.1, 1.3 };
            injG = kf (densSm, ik); wetG = kf (densSm, wk) / std::sqrt (std::max (1.0, nAct * 0.5));
            {   // Feedback, Decay, Damping, the room's tone and the loop's filters glide (they stepped inside the loop, a click)
                const double kc = snapped ? 1.0 - std::exp (-ds / 0.02) : 1.0;
                feedS = glideLin (feedS, feedback, kc); dampS = glideLin (dampS, damping, kc); decayS = glideLog (decayS, decay, kc);
                rtLowS = glideLog (rtLowS, rtLow, kc); rtMidS = glideLog (rtMidS, rtMid, kc); rtHighS = glideLog (rtHighS, rtHigh, kc);
                lhS = glideLog (lhS, loopHp, kc); llS = glideLog (llS, loopLp, kc);
                lhA = std::clamp ((lhS - 20.0) / 5.0, 0.0, 1.0); llA = std::clamp ((20000.0 - llS) / 1000.0, 0.0, 1.0);
                hpKAll = std::exp (-6.283185307179586 * lhS / sr); lpK2All = std::exp (-6.283185307179586 * std::min (llS, 0.45 * sr) / sr);
                if (! snapped) modS = modSamples;
            }
            const double dampHz = 18000.0 * std::pow (0.07, dampS);
            const double lpk = std::exp (-6.283185307179586 * dampHz / sr);
            const int na = std::max (1, (int) std::ceil (nAct - 1.0e-9));
            // the lengths and the decay gains are worked out again only when something they depend on has moved (they cost most of the engine's control work)
            const std::array<double, 14> gk { densSm, sizeF, tune, tune > 0.0 ? frzLoop : 0.0, lpk, lpK2All, llA, (double) rootEff, (double) scale, (double) mask, octSpread, fineCt, nAct, sr };
            const std::array<double, 6> dkNow { decayS, rtLowS, rtMidS, rtHighS, frzIn, frzSlow ? 1.0 : 0.0 };
            const bool geo = ! snapped || gk != geoKey, dec = ! snapped || dkNow != decKey; geoKey = gk; decKey = dkNow;
            const double loK = std::exp (-6.283185307179586 * 250.0 / sr), hiK = std::exp (-6.283185307179586 * 3000.0 / sr);
            for (int k = 0; k < kLines; ++k)
            {
                Line& l = ln[(size_t) k];
                if (geo)
                {
                const double off = 6.283185307179586 * (double) k / std::max (1.0, nAct); l.lfoS = std::sin (off); l.lfoC = std::cos (off);
                double Ls = baseMs (k, densSm) * sizeF * 0.001 * sr;                         // untuned length, in samples
                int pc = 12;
                const double f = pitchHzX (k, rootEff, scale, &pc);
                const double period = sr / f;
                const double m = std::max (1.0, std::round (Ls / period));
                const double Lt = period * m;
                const double L = std::exp (std::log (Ls) + (std::log (Lt) - std::log (Ls)) * tune);
                // the loop is one sample longer than the delay, and its low-passes hold the sound a little more: without this a tuned line rang up to 40 cents flat
                const double w = 6.283185307179586 * f / sr, late = tune > 0.0 ? tune * (1.0 + (1.0 - frzLoop) * loopHold (w, lpk)) : 0.0;
                l.target = std::clamp (L - late, 4.0, (double) l.ring.size - 40.0);
                noteOf[k] = tune > 0.02 ? pc : 12;
                }
                if (! snapped) { l.len = l.target; l.jumping = false; l.jg = 1.0; }
                else if (! l.jumping && (l.target > 2.0 * l.len || l.target < 0.5 * l.len)) l.jumping = true;
                double gt = k < na ? std::clamp (nAct - k, 0.0, 1.0) : 0.0, lam = (k == na - 1) && (na & 1) ? 1.0 : 0.0;
                if (n <= 2 || send == 0)
                {
                    // 1.22.0: a pair comes in without a jump: the first line fades in alone in the middle, then moves out to its side while its partner fades in on the other
                    // (it used to drop from 1.0 to 0.7 and jump to a side the moment the partner started)
                    const double x = std::clamp (nAct - 2.0 * (k / 2), 0.0, 2.0);
                    // (the move takes the first 0.15 of a line's worth, so at rest a line is still on one side alone; the partner's level rises as the square root,
                    // and the moving line's place blends by power, so left and right stay level all the way)
                    const double t = std::clamp ((x - 1.0) / 0.15, 0.0, 1.0);
                    gt = (k & 1) ? std::sqrt (t) : std::clamp (x, 0.0, 1.0);
                    lam = (k & 1) ? 0.0 : 1.0 - t;
                }
                l.lam = lam;
                l.gain += (gt - l.gain) * cGain; if (! snapped) l.gain = gt;
                // feedback: signed, own (Feedback); and the room's, from Decay (the time to fall by 60 dB)
                l.fbSelf = std::clamp (feedS, -1.0, 1.0) * 0.97 * l.gain;
                if (dec || geo || l.len != l.decLen || l.gain != l.decGain)
                {
                l.decLen = l.len; l.decGain = l.gain;
                const double Lsec = l.len / sr;
                l.fbRoom = std::min (0.9995, std::pow (10.0, -3.0 * Lsec / std::max (0.05, decayS * rtMidS))) * l.gain;
                l.slowG = frzSlow ? std::pow (10.0, -3.0 * Lsec / 30.0) : 1.0;                   // 1.22.0: Slow Decay falls 60 dB in 30 s at every Density (it was a fixed amount per pass)
                l.frzInj = std::min (1.0, Lsec / std::max (Lsec, frzIn));
                { const double g0 = std::max (1.0e-6, l.fbRoom / std::max (1.0e-6, l.gain)); l.rLow = std::pow (g0, rtMidS / rtLowS - 1.0) - 1.0; l.rHigh = std::pow (g0, rtMidS / rtHighS - 1.0) - 1.0; }   // 1.21.0: right whatever Mid is (was 1 / Low - 1 / Mid)
                }
                l.loK = loK; l.hiK = hiK;
                l.hpK = hpKAll; l.lpK2 = lpK2All;
                l.lpK = lpk;
                // where the line sits: round the circle (a stereo pair, or the speakers)
                double a = (k + 0.5) / (double) na * 6.283185307179586 + 0.6;
                if (place == 1) { const int np = std::max (1, (na + 1) / 2); a = ((k / 2) + 0.5) / (double) np * 6.283185307179586 + 0.6 + ((k & 1) ? 0.3 : -0.3); }
                else if (place == 2) { a = (k & 1) ? 3.14159265358979 + ((k / 2) - 0.5 * (na / 2)) * 0.5 : ((k / 2) - 0.5 * ((na + 1) / 2)) * 0.5; }
                else if (place == 3) a += ((k & 1) ? 1.0 : -1.0) * ringPh;
                a += rotateRad; lineAngDeg[k] = a * 57.29577951308232;
                auto placeAs = [&] (bool lone)
                {
                    for (int c = 0; c < 8; ++c) l.pan[c] = 0.0;
                    sideR[k] = k & 1;
                    if (send == 0 && (n <= 2 || place != 3)) placeChannel (l, k, na, n, lone);
                    else if (send == 0) placeRingChannel (l, k, na, n, lone);
                    else if (n <= 2) placeStereo (l, k, na, lone); else placeLine (l, a + panT[k] * 1.5, n, panT[k]);
                };
                if (lam > 0.0 && lam < 1.0)
                {
                    placeAs (true); double pl[8]; std::copy (l.pan, l.pan + 8, pl); const double angL = lineAngDeg[k];
                    placeAs (false); for (int c = 0; c < 8; ++c) l.pan[c] = std::sqrt (lam * pl[c] * pl[c] + (1.0 - lam) * l.pan[c] * l.pan[c]);
                    if (lam > 0.5) lineAngDeg[k] = angL;
                }
                else placeAs (lam >= 1.0);
                if (! snapped) { for (int c = 0; c < 8; ++c) l.cur[c] = l.pan[c]; l.sw = send == 0 ? sideR[k] : (double) (k & 1); }
            }
            // the crowd's voices: the type's character, the menace, where each sits
            const std::array<double, 9> ck { crowdN, (double) crowdType, menace, crowdScat, crowdDet, spread, rotateRad, rearLin, (double) n };
            if ((crowdN > 0.0 || crowdAct > 0.0005) && (! crowdSnap || ck != crowdKey))
            {
                crowdKey = ck;
                struct Cfg { double d0, dSpan, rate0, rateSpan, depthMs, hp, lp, trem, trRate, drive; };
                static const Cfg cf[4] = { { 8.0, 40.0, 0.3, 0.7, 0.8, 900.0, 7500.0, 0.5, 9.0, 1.0 }, { 14.0, 55.0, 0.4, 0.8, 2.0, 150.0, 5000.0, 0.1, 0.5, 1.0 },
                                           { 10.0, 80.0, 0.6, 1.0, 2.8, 90.0, 2800.0, 0.15, 3.0, 1.5 }, { 2.0, 22.0, 5.5, 3.5, 3.5, 1800.0, 9000.0, 0.35, 14.0, 1.0 } };
                const Cfg& C = cf[crowdType]; const double m = menace;
                const int nv = std::max (1, (int) std::ceil (crowdN - 1.0e-9));
                crowdNorm = 5.0 / std::sqrt (std::max (1.0, crowdN));                 // 1.20.0: louder (was 3)
                if (! crowdSnap) crowdNormS = crowdNorm;
                for (int q = 0; q < 16; ++q)
                {
                    CVoice& c = cv[(size_t) q];
                    if (! c.init) { c.init = true; auto h = [&] (int a) { return hash01 (777u + (unsigned) q * 31u, a); }; c.r0 = h (1); c.r1 = h (2); c.r2 = h (3); c.r3 = h (4); c.ph = h (5); c.tph = h (6); c.bph = h (7); }
                    const double dm = C.d0 + 1.6 * C.dSpan * crowdScat * c.r0 + 0.6 * q;     // 1.20.0: the voices further apart in time
                    c.d0T = std::max (3.0, dm * 0.001 * sr * (1.0 + 0.4 * m));
                    c.rate = C.rate0 + C.rateSpan * c.r1;
                    c.depthT = 2.0 * C.depthMs * 0.001 * sr * crowdDet * (0.4 + 0.6 * c.r2) * (1.0 + 1.2 * m);   // 1.20.0: twice the drift in pitch
                    c.depthT = std::min (c.depthT, c.d0T - 2.0 > 0.0 ? c.d0T - 2.0 : 0.0);
                    c.hpKT = std::exp (-6.283185307179586 * C.hp * (crowdType == 2 ? 1.0 - 0.3 * m : 1.0) / sr);
                    c.lpKT = std::exp (-6.283185307179586 * std::min (0.45 * sr, C.lp * (crowdType == 3 ? 1.0 + 0.3 * m : 1.0 - 0.55 * m)) / sr);
                    c.tremT = std::min (0.95, C.trem + 0.5 * m * (1.0 - C.trem)); c.trRate = C.trRate * (0.7 + 0.6 * c.r3) * (1.0 + 0.5 * m);
                    c.bRate = 0.15 + 0.4 * c.r3; c.driveT = C.drive + 4.0 * m;
                    if (! crowdSnap) { c.d0 = c.d0T; c.depth = c.depthT; c.drive = c.driveT; c.hpK = c.hpKT; c.lpK = c.lpKT; c.trem = c.tremT; }
                    // 1.22.0: each voice keeps its own place (a golden-angle walk), so a change of the voice count does not move the others (it moved them all at once)
                    double a = 0.5 + (double) q * 2.399963229728653 + 0.9 * c.r1 + rotateRad; (void) nv;
                    crowdAngDeg[q] = sk::Place::wrap (a * 57.29577951308232);
                    for (int ch = 0; ch < 8; ++ch) c.pan[ch] = 0.0;
                    if (n <= 2) { const double p = std::clamp (std::sin (a) * (0.4 + 0.6 * spread), -1.0, 1.0), th = (p + 1.0) * 0.25 * 3.14159265358979323846; if (n == 1) c.pan[0] = 1.0; else { c.pan[0] = std::cos (th) * 1.4142; c.pan[1] = std::sin (th) * 1.4142; } }
                    else { double gg[8]; sk::Place::gains (n, crowdAngDeg[q], 1.0, gg); for (int ch = 0; ch < n; ++ch) c.pan[ch] = ch == 3 ? 0.0 : gg[ch] * (ch >= 4 ? rearLin : 1.0); }
                }
                crowdSnap = true;
            }
            snapped = true;
        }
        // a stereo room is mirrored: the lines go in pairs (an even line on the left, its odd partner the same distance on the right), so the wet
        // sound weighs the same on both sides; a line with no partner sits in the middle. Spread sets how far out the outermost pair sits.
        void placeStereo (Line& l, int k, int na, bool lone)
        {
            const int np = std::max (1, na / 2);
            double p = 0.0;
            if (! lone) { const double m = spread * (double) (k / 2 + 1) / (double) np; p = (k & 1) ? m : -m; }
            p = std::clamp (p + panT[k] * 2.0, -1.0, 1.0);                                                                 // -1 left .. 1 right
            const double a0 = std::asin (p);
            if (rotateRad != 0.0) p = std::sin (a0 + rotateRad);                                                          // Rotate turns the pair's picture: 90 moves every line to one side, 180 swaps left and right
            lineAngDeg[k] = (a0 + rotateRad) * 57.29577951308232;
            const double th = (p + 1.0) * 0.25 * 3.14159265358979323846;
            if (slotsUsed == 1) l.pan[0] = 1.0; else { l.pan[0] = std::cos (th) * 1.4142; l.pan[1] = std::sin (th) * 1.4142; }
        }
        // Send = Channel: a line is sent whole to one channel (stereo) or one speaker (5.1 / 7.1), never panned between them. The sides follow the Thue-Morse
        // order (L R R L R L L R ...), so every pair is one on each side and a rising scale does not lean to one side; a lone line (an odd count) goes to the
        // centre (both channels, or the centre speaker). Rotate moves the lines round the room: on a stereo track 45 to 135 sends every line right, 180 swaps
        // the sides, 225 to 315 sends every line left. Line Pan drags a line over to the side it points at.
        static int tmSide (int k) { int c = 0; for (unsigned v = (unsigned) k; v != 0; v &= v - 1) ++c; return c & 1; }                                    // 1 = right
        static double nearestSpeaker (double angDeg, int n, int skip, int& best)
        {
            static const double deg[8] = { -30, 30, 0, 0, -110, 110, -150, 150 };
            best = 0; double bd = 1.0e9;
            for (int c = 0; c < n; ++c)
            {
                if (c == skip) continue;
                double d = deg[c]; if (n >= 8 && (c == 4 || c == 5)) d = c == 4 ? -90.0 : 90.0;
                double e = std::fmod (std::abs (angDeg - d), 360.0); if (e > 180.0) e = 360.0 - e;
                if (e < bd - 1.0e-9) { bd = e; best = c; }
            }
            return bd;
        }
        void placeChannel (Line& l, int k, int na, int n, bool lone)
        {
            if (n <= 2)
            {
                if (n == 1) { l.pan[0] = 1.0; lineAngDeg[k] = 0.0; return; }
                const double bias = 0.999 * std::sin (rotateRad) + panT[k] * 2.0;
                if (lone && std::abs (bias) < 0.7) { l.pan[0] = l.pan[1] = 1.0; lineAngDeg[k] = rotateRad * 57.29577951308232; return; }       // a lone line is in the middle until Rotate or its own Pan sends it to a side
                const double s = lone ? 0.0 : (tmSide (k) ? 1.0 : -1.0);
                const bool right = s * std::cos (rotateRad) + bias > 0.0;
                sideR[k] = right ? 1.0 : 0.0;
                // 1.22.0: Spread narrows the sides below 50 (it did nothing with Send = Channel on a stereo track); from 50 up a line is on its side alone, as before
                const double w = std::min (1.0, 2.0 * spread), th = ((right ? 1.0 : -1.0) * w + 1.0) * 0.25 * 3.14159265358979323846;
                if (w >= 1.0) l.pan[right ? 1 : 0] = 1.4142; else { l.pan[0] = std::cos (th) * 1.4142; l.pan[1] = std::sin (th) * 1.4142; }
                lineAngDeg[k] = (right ? 90.0 : -90.0) * w; return;
            }
            const int np = std::max (1, na / 2);
            double th;                                                                       // the line's angle off the front, in degrees (the side comes after)
            int m = k >> 1, sd = tmSide (k >> 1) ^ (k & 1);                                  // the two lines of a pair are one on each side
            if (place == 2)                                                                  // a pair is one line in front and its partner behind you on the other side
                th = (k & 1) ? std::min (150.0, 120.0 + 15.0 * m) : std::min (90.0, 30.0 + 30.0 * m * spread);
            else
            {
                const double thj = place == 1 ? 180.0 * (m + 0.5) / np : 30.0 + 150.0 * m / np;
                th = 30.0 + (thj - 30.0) * spread;
            }
            double ang = lone ? 0.0 : (sd ? th : -th);
            ang = std::clamp (ang + panT[k] * 86.0, -179.0, 179.0) + rotateRad * 57.29577951308232;   // 1.22.0: Line Pan stops at the back (it wrapped round, so a right line could land on the left)
            ang = std::fmod (ang, 360.0); if (ang > 180.0) ang -= 360.0; if (ang < -180.0) ang += 360.0;
            if (lone && std::abs (ang) > 179.5)                                             // a lone line straight behind you is in both back speakers (it was in the left one alone)
            {
                l.pan[n >= 8 ? 6 : 4] = l.pan[n >= 8 ? 7 : 5] = rearLin; sideR[k] = 0.0; lineAngDeg[k] = 180.0; return;
            }
            int c; nearestSpeaker (ang, n, 3, c);
            l.pan[c] = 1.4142 * (c >= 4 ? rearLin : 1.0);
            sideR[k] = ang > 0.0; lineAngDeg[k] = ang;
        }
        // Rings with Channel: the cosine law is kept (a ring turns, so a line has to pass between speakers), but the layout is a mirror image, so it never leans
        void placeRingChannel (Line& l, int k, int na, int n, bool lone)
        {
            const int np = std::max (1, na / 2), m = k >> 1;
            const double s = tmSide (m) ^ (k & 1) ? 1.0 : -1.0;
            const double thj = 3.14159265358979 * (m + 0.5) / np;
            const double a = lone ? rotateRad : s * (thj + ringPh) + rotateRad + panT[k] * 1.5;
            lineAngDeg[k] = a * 57.29577951308232; sideR[k] = s > 0.0;
            if (lone && std::abs (std::remainder (a, 6.283185307179586)) > 3.1328)          // straight behind you: the same on both sides (Spread turned it to one)
            {
                placeLine (l, 3.14159, n, panT[k]); double p1[8]; std::copy (l.pan, l.pan + 8, p1); placeLine (l, -3.14159, n, panT[k]);
                for (int c = 0; c < n; ++c) l.pan[c] = std::sqrt (0.5 * (p1[c] * p1[c] + l.pan[c] * l.pan[c]));
                return;
            }
            placeLine (l, a, n, panT[k]);
        }
        void placeLine (Line& l, double a, int n, double panTrim)
        {
            (void) panTrim;
            a = std::remainder (a, 6.283185307179586);   // 1.24.1: wrapped before Spread scales it (Rotate 180 sent a ring's mirrored pair to one side: up to 8 dB lean)
            // a surround room: a cosine law over the speakers (not the LFE); Spread 0 is the front pair
            static const double deg[8] = { -30, 30, 0, 0, -110, 110, -150, 150 };
            double w[8] = {}, tot = 0.0;
            for (int c = 0; c < n; ++c)
            {
                if (c == 3) continue;
                double d = deg[c]; if (n >= 8 && (c == 4 || c == 5)) d = c == 4 ? -90.0 : 90.0;
                const double ang = a * spread + (1.0 - spread) * (c == 0 || c == 1 ? (c == 0 ? -0.52 : 0.52) : 0.0);
                const double v = std::max (0.0, std::cos (ang - d * 3.14159265358979323846 / 180.0));
                w[c] = v * v; tot += w[c] * w[c];
            }
            if (spread < 0.02) { w[0] = w[1] = 1.0; tot = 2.0; for (int c = 2; c < n; ++c) w[c] = 0.0; }
            const double norm = tot > 1.0e-9 ? 1.4142 / std::sqrt (tot) : 0.0;
            for (int c = 0; c < n; ++c) l.pan[c] = w[c] * norm * (c >= 4 ? rearLin : 1.0);
        }

        // page 2
        unsigned mask = 0; double glideMs = 30.0, fineCt = 0.0, octSpread = 1.0, jFrom = 5.0, jTo = 95.0, jBars = 8.0, jCurve = 0.5, rotateRad = 0.0, rearLin = 1.0, rtLow = 1.0, rtMid = 1.0, rtHigh = 1.0, early = 0.0, diffuse = 0.0,
               loopHp = 20.0, loopLp = 20000.0, frzIn = 0.05, frzOut = 0.05, duckRel = 20.0, frzAmt = 0.0, jT = 0.0, inEnv = 0.0, ringPh = 0.0;
        int jMode = 0, place = 0, send = 0, trackedPC = 0, quietFor = 0; bool followRoot = false, frzSlow = false, jRunning = false, playingHost = false, rearmed = true;
        struct CVoice { double wS[3] {}, wC[3] {}, tS[3] {}, tC[3] {}; bool turning = false; double tremT = 0.0, hpKT = 0.0, lpKT = 0.0, d0T = 800.0, depthT = 0.0, driveT = 1.0, d0 = 800.0, depth = 0.0, rate = 0.5, ph = 0.0, tph = 0.0, bph = 0.0, trRate = 5.0, bRate = 0.3, trem = 0.0, drive = 1.0, hpK = 0.0, lpK = 0.0, hpS = 0.0, lpS = 0.0, lpS2 = 0.0, g = 0.0, lvl = 0.0, r0 = 0, r1 = 0, r2 = 0, r3 = 0, pan[8] {}; bool init = false; };
        static double hash01 (unsigned s, int a) { unsigned long long z = ((unsigned long long) s * 0x9E3779B97F4A7C15ull) ^ ((unsigned long long) (a + 1) * 0xBF58476D1CE4E5B9ull); z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull; z = (z ^ (z >> 27)) * 0x94D049BB133111EBull; z ^= z >> 31; return (double) (z >> 11) * (1.0 / 9007199254740992.0); }
        std::array<CVoice, 16> cv; sk::Ring cring; double crowdN = 0.0, crowdLin = 0.5, crowdScat = 0.5, crowdDet = 0.4, menace = 0.0, crowdAct = 0.0, crowdNorm = 1.0, crowdOutPk = 0.0, crowdAngDeg[16] {}; int crowdType = 1;
        double lineAngDeg[kLines] {}, sideR[kLines] {}; sk::Yin yin; std::array<std::array<sk::Allpass, 3>, 2> apd; sk::Ring earlyRing;
        double dryW = 0.8, wetW = 0.59, crowdW = 0.75, dryS = 0.8, wetS = 0.59, crowdS = 0.75, outS = 1.0, smK = 0.002, trimS[kLines] {}; bool gSnap = false; int naRun = 0;
        double sr = 48000.0, density = 25.0, size = 0.5, feedback = 0.0, decay = 2.5, damping = 0.4, modRate = 0.6, modDepth = 0.4, spread = 0.7, tune = 0.0, mix = 0.4, outG = 1.0;
        double densSm = 25.0, nAct = 3.0, room = 0.0, modSamples = 0.0, lenK = 1.0, injG = 1.0, wetG = 1.0, lfoPhase = 0.0, dcIn = 0.0, dcOut = 0.0, inPk = 0.0, outPk = 0.0;
        int root = 0, scale = 0, tick = 0, slotsUsed = 2, noteOf[kLines] {};
        bool freeze = false, cached = false, snapped = false, sync = false;
        double hostBpm = 120.0, modRateNow = 0.6, preMs = 0.0, preSm = 0.0, lowCut = 20.0, highCut = 20000.0, duck = 0.0, duckSm = 1.0, trim[kLines] {}, panT[kLines] {};
        int noteIx = 4, modIx = 2;
        // the glides at this sample rate, and the smoothed settings of the loop
        std::array<double, 14> geoKey {}; std::array<double, 6> decKey {}; std::array<double, 9> crowdKey {};
        double cPlace = 0.003, cVoice = 0.0008, cDuckAtt = 0.01, cGain = 0.2, cEnvUp = 0.01, cEnvDn = 0.0005, cPeak = 0.9997, modS = 0.0, crowdLinS = 0.5;
        double feedS = 0.0, dampS = 0.4, decayS = 2.5, rtLowS = 1.0, rtMidS = 1.0, rtHighS = 1.0, lhS = 20.0, llS = 20000.0, lhA = 0.0, llA = 0.0, hpKAll = 0.0, lpK2All = 0.0;
        // 1.22.0
        double frzLoop = 0.0, rfS = 0.0, preA = 0.0, preB = 0.0, preX = 1.0, difS = 0.0, earlyS = 0.0, crowdNormS = 1.0, crowdK = 0.001, lcS = 20.0, hcS = 20000.0, lcDry = 1.0, hcDry = 1.0;
        bool preInit = false, crowdSnap = false; double jStep = 0.002;
        std::array<sk::Ring, 3> pd;
        std::array<sk::Biquad, 8> hp, lp;
        sk::Env fast;
        float last[kNumParams] {};
        std::array<float, kNumParams> pv {};
        std::array<Line, kLines> ln;
        std::array<sk::Limiter, 4> lim;
        sk::SpecAnalyser wetSpec;
    };
}
