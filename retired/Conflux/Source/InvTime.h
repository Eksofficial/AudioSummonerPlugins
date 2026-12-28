#pragma once

// The four Conflux time Invocations (plain C++, no JUCE, no allocation in process()):
// The Halt, The Stammer, Rend, Stillness (Conflux 1.3.0).
//
// Contract (every Invocation): prepare (sr) allocates; reset() clears state; seed (s) sets random choices
// (same seed, same sound); control (e, clk) runs every kCtl samples with e = the effective parameter
// values (double[kNumParams], Sigil and macro modulation already added, in the parameter's own units),
// reading with nrm (e, p) for 0..1; process (l, r) works in place and includes the Invocation's own Mix.
// om[0], om[1] are its two Omens (0..1, smooth), named in kOmenNames[inv]. Hook fields are set by the
// engine from other Invocations' Omens before control() and are 0 when the Binding is off.
// Time: use clk.hz (sync, freeHz), clk.seconds (sync, freeSec), clk.phase (sync), clk.bpm, clk.beat.
// Latency: none (these must not delay the dry path).
//
// Notes shared by the four: each one is an exact pass-through while idle (Halt at 100% speed and not stopped,
// Stammer not triggered, Rend with Tear 0 and Scratch 0, Stillness at 1x / no pitch / no freeze); the beat position is
// advanced per sample from clk.beat (set at every control()) and clk.bpm, so grids are sample accurate.

#include "ConfluxCommon.h"
#include <vector>

namespace cfx
{
    namespace tdet
    {
        inline double herm (double ym1, double y0, double y1, double y2, double t)
        {
            const double c1 = 0.5 * (y1 - ym1), c2 = ym1 - 2.5 * y0 + 2.0 * y1 - 0.5 * y2, c3 = 0.5 * (y2 - ym1) + 1.5 * (y0 - y1);
            return ((c3 * t + c2) * t + c1) * t + y0;
        }
        // cubic read of a ring at a (fractional) lag; lag 0 = newest sample; lags below 2 are clamped (the cubic needs 2 newer points)
        inline double readH (const sk::Ring& r, double lag)
        {
            if (lag < 2.0) lag = 2.0;
            if (lag > (double) (r.size - 4)) lag = (double) (r.size - 4);
            double rp = (double) (r.pos - 1) - lag;
            while (rp < 0.0) rp += (double) r.size;
            const int i = (int) rp;
            const double t = rp - (double) i;
            const float* b = r.buf.data();
            const int m = r.mask;
            return herm (b[(i - 1) & m], b[i & m], b[(i + 1) & m], b[(i + 2) & m], t);
        }
        // cubic read of a linear array, position clamped to [1, n - 3]
        inline double readA (const float* b, int n, double p)
        {
            if (p < 1.0) p = 1.0;
            if (p > (double) (n - 3)) p = (double) (n - 3);
            const int i = (int) p;
            return herm (b[i - 1], b[i], b[i + 1], b[i + 2], p - (double) i);
        }
        // equal-power weights for t in 0..1: a = cos (fades out), b = sin (fades in)
        inline void epw (double t, double& a, double& b)
        {
            a = sk::sin01 (0.25 - 0.25 * t);
            b = sk::sin01 (0.25 * t);
        }
        inline double smooth01 (double x) { x = x < 0.0 ? 0.0 : (x > 1.0 ? 1.0 : x); return x * x * (3.0 - 2.0 * x); }
        inline double stepToward (double v, double target, double step)
        {
            const double d = target - v;
            return d > step ? v + step : (d < -step ? v - step : target);
        }
    }

    //==========================================================================
    // The Halt (tape stop): varispeed on a 2 s ring buffer.
    //  pHtMode: Manual (Speed sets the playback speed ratio directly, negative plays backwards) | Tape Stop (while
    //  pHtSwitch is on the speed glides to 0 over pHtStop seconds, when off it winds back to 100% over pHtWind) |
    //  Reverse (plays backwards at |Speed|) | Fwd-Rev (alternates forward and backward each time the speed passes 0).
    //  Wow (slow pitch drift, ~0.5 Hz) and Flutter (fast, ~7 Hz) modulate the speed. pHtUseSeq: pHtSeq is a 16-bit mask,
    //  step n on = stopped, one step per 1/16 of the shared beat.  The dry path is the buffer read position, so at speed
    //  1 it is the input (a short fixed delay is not allowed: keep zero latency by crossfading to the live input at speed 1).
    //  Omens: om[0] = Slowing (1 - |speed|), om[1] = Wow (wow + flutter depth in use).
    //
    //  As built: "stopped" = pHtSwitch (or the sequence bit). Tape Stop: stopped -> speed 0 (over pHtStop), else Speed
    //  (over pHtWind). Fwd-Rev: stopped -> -|Speed|, else +|Speed| (the glide passes through 0 each time). Reverse:
    //  -|Speed| (stopped -> 0). Manual: Speed with a quick 40 ms glide (stopped -> 0 with the stop/wind times).
    //  Wow and flutter only act while the Halt is engaged (speed away from 100%); wind-up ends with a small damped
    //  speed overshoot. Under ~3% speed the wet is silent; a stopped tape is silence (the dry is only the (1 - Mix) part).
    struct HaltInv
    {
        double om[2] {};

        void prepare (double s)
        {
            sr = s;
            rl.init ((int) (2.2 * sr)); rr.init ((int) (2.2 * sr));
            maxL = 1.9 * sr; hiL = 1.8 * sr; chunkL = 1.2 * sr; restartL = 0.04 * sr;
            reset();
        }
        void reset()
        {
            rl.clear(); rr.clear();
            La = Lb = 0.0; xfOn = false; xf = 0.0;
            sl = sp = tgt = 1.0; wfS = wfT = ovS = ovT = 0.0; ovAmp = ovPh = ovSign = 0.0; moveMax = 0.0;
            dryT = 1.0; dryTarget = 1.0; gW = gT = 0.0; wfEng = 0.0;
            lpL.s = lpR.s = 0.0; lpL.c = lpR.c = 0.0;
            om[0] = om[1] = 0.0; omWow = 0.0; aSp = 0.01; primed = false;
        }
        void seed (uint32_t s)
        {
            sk::Rng g; g.seed (s ^ 0x4841u);
            wowPh = g.uni(); wow2Ph = g.uni(); fluPh = g.uni(); flu2Ph = g.uni();
        }
        void control (const double* e, const Clock& clk)
        {
            const int mode = (int) std::lround (e[pHtMode]);
            const double speedP = clampd (e[pHtSpeed] / 100.0, -1.0, 1.0);
            const double stopT = std::max (0.02, e[pHtStop]), windT = std::max (0.02, e[pHtWind]);
            const double wowN = nrm (e, pHtWow), fluN = nrm (e, pHtFlutter);
            mix = nrm (e, pHtMix);
            if (! primed) { mixS = mix; primed = true; }

            bool stopped;
            if (e[pHtUseSeq] > 0.5)
            {
                double b4 = clk.beat * 4.0;
                long long st = (long long) std::floor (b4);
                const int step = (int) (((st % 16) + 16) % 16);
                stopped = (((int) std::lround (e[pHtSeq])) >> step) & 1;
            }
            else stopped = e[pHtSwitch] > 0.5;

            const double mag = std::abs (speedP);
            switch (mode)
            {
                case 0:  tgt = stopped ? 0.0 : speedP; break;
                case 1:  tgt = stopped ? 0.0 : speedP; break;
                case 2:  tgt = stopped ? 0.0 : -mag; break;
                default: tgt = stopped ? -mag : mag; break;
            }
            double T;
            if (mode == 0 && ! stopped) T = 0.04;
            else if (mode == 1 || mode == 3) T = stopped ? stopT : windT;
            else T = std::abs (tgt) < std::abs (sl) ? stopT : windT;

            moveMax = std::max (moveMax, std::abs (tgt - sl));
            sl = tdet::stepToward (sl, tgt, (double) kCtl / (T * sr));
            if (sl == tgt)
            {
                if (moveMax > 0.5 && std::abs (tgt) > 0.3) { ovAmp = 0.05 * std::min (1.0, moveMax); ovPh = 0.0; ovSign = tgt >= 0.0 ? 1.0 : -1.0; }
                moveMax = 0.0;
            }
            aSp = 1.0 - std::exp (-1.0 / (std::max (0.003, 0.05 * T) * sr));

            ovAmp *= std::exp (-(double) kCtl / (0.22 * sr));
            if (ovAmp < 1.0e-4) ovAmp = 0.0;
            ovPh += sk::twoPi * 5.5 * (double) kCtl / sr;
            if (ovPh > sk::twoPi) ovPh -= sk::twoPi;
            ovT = ovSign * ovAmp * std::sin (ovPh);

            const bool moving = std::abs (tgt - 1.0) > 1.0e-4 || std::abs (sl - 1.0) > 1.0e-4;
            const bool idleReady = ! moving && std::abs (sp - 1.0) < 2.0e-3 && ovAmp < 2.0e-3;
            dryTarget = idleReady ? 1.0 : 0.0;
            if (idleReady && dryT >= 1.0) { sp = 1.0; ovS = 0.0; }

            // wow and flutter only while engaged
            wfEng += ((idleReady ? 0.0 : 1.0) - wfEng) * 0.08;
            const double dt = (double) kCtl / sr;
            wowPh = std::fmod (wowPh + 0.5 * dt, 1.0); wow2Ph = std::fmod (wow2Ph + 0.5 * 2.3 * dt, 1.0);
            fluPh = std::fmod (fluPh + 7.0 * dt, 1.0); flu2Ph = std::fmod (flu2Ph + 7.0 * 1.9 * dt, 1.0);
            const double wowV = std::sin (sk::twoPi * wowPh) * 0.75 + 0.25 * std::sin (sk::twoPi * wow2Ph + 1.0);
            const double fluV = std::sin (sk::twoPi * fluPh) * 0.7 + 0.3 * std::sin (sk::twoPi * flu2Ph + 0.5);
            wfT = wfEng * (0.045 * wowN * wowV + 0.018 * fluN * fluV);

            const double sa = std::abs (sp);
            gT = tdet::smooth01 ((sa - 0.03) / 0.27);
            const double cut = 22000.0 * sa;
            const double c = cut > 0.45 * sr ? 0.0 : sk::lpCoef (std::max (cut, 40.0), sr);
            lpL.c = lpR.c = c;

            om[0] += (clampd (1.0 - sa, 0.0, 1.0) - om[0]) * 0.2;
            const double eng = 1.0 - dryT;
            omWow += (std::min (1.0, 0.5 * (wowN + fluN)) * eng - omWow) * 0.1;
            om[1] = omWow;
        }
        inline void process (double& l, double& r)
        {
            rl.push (l); rr.push (r);
            mixS += (mix - mixS) * 0.004;
            if (dryT >= 1.0 && dryTarget >= 1.0) { La = Lb = 0.0; xfOn = false; return; }

            dryT += dryTarget > 0.5 ? 1.0 / (0.06 * sr) : -1.0 / (0.012 * sr);
            dryT = dryT < 0.0 ? 0.0 : (dryT > 1.0 ? 1.0 : dryT);
            sp += (sl - sp) * aSp;
            wfS += (wfT - wfS) * 0.01;
            ovS += (ovT - ovS) * 0.02;
            gW += (gT - gW) * 0.01;
            const double v = sp * (1.0 + wfS) + ovS;
            const double dl = 1.0 - v;
            La += dl; Lb += dl;
            if (La < 0.0) La = 0.0;
            if (xfOn && Lb < 0.0) Lb = 0.0;
            if (gW < 1.0e-3 && gT < 1.0e-3)
            {
                La = std::min (La, restartL); Lb = La; xfOn = false;
            }
            else if (! xfOn && La > hiL) { Lb = La - chunkL; xfOn = true; xf = 0.0; }
            if (La > maxL) La = maxL;
            if (Lb > maxL) Lb = maxL;

            double wl, wr;
            if (xfOn)
            {
                double a, b; tdet::epw (xf, a, b);
                wl = a * tdet::readH (rl, La + 2.0) + b * tdet::readH (rl, Lb + 2.0);
                wr = a * tdet::readH (rr, La + 2.0) + b * tdet::readH (rr, Lb + 2.0);
                xf += 1.0 / (0.012 * sr);
                if (xf >= 1.0) { La = Lb; xfOn = false; }
            }
            else
            {
                wl = tdet::readH (rl, La + 2.0);
                wr = tdet::readH (rr, La + 2.0);
            }
            wl = lpL.process (wl) * gW; wr = lpR.process (wr) * gW;
            double dw, ww; tdet::epw (dryT, ww, dw);   // dryT 0 = all wet
            const double ol = dw * l + ww * wl, orr = dw * r + ww * wr;
            l = l * (1.0 - mixS) + ol * mixS;
            r = r * (1.0 - mixS) + orr * mixS;
        }

    private:
        double sr = 48000.0, maxL = 0, hiL = 0, chunkL = 0, restartL = 0;
        sk::Ring rl, rr;
        double La = 0, Lb = 0, xf = 0; bool xfOn = false;
        double sl = 1, sp = 1, tgt = 1, aSp = 0.01, moveMax = 0;
        double wfS = 0, wfT = 0, ovS = 0, ovT = 0, ovAmp = 0, ovPh = 0, ovSign = 0, wfEng = 0;
        double wowPh = 0.1, wow2Ph = 0.4, fluPh = 0.7, flu2Ph = 0.2;
        double dryT = 1, dryTarget = 1, gW = 0, gT = 0, mix = 1, mixS = 1, omWow = 0;
        bool primed = false;
        sk::Lp1 lpL, lpR;
    };

    //==========================================================================
    // The Stammer (stutter): captures the last slice and repeats it.
    //  pStDiv: repeat length (kStamDivs, in beats via the clock, 1/4 .. 1/16T). pStSlice: portion of the division actually
    //  played (10..100%). pStPitch: pitch step per repeat in semitones (each repeat is one step higher or lower, wraps after 8).
    //  pStGate: depth of a gate across the slice. pStTrig: Always (stutters constantly) | On Hits (a hit starts a burst
    //  of repeats that lasts a few divisions) | Switch (pStSwitch on = stuttering). pStSwing swings every second repeat.
    //  pStUseSeq: the sequence decides which repeats sound: pStLen steps (16/32/48/64), bits of pStSeq0..3 (16 each),
    //  one step per division. Captures from a rolling 2 s buffer.
    //  Omens: om[0] = Repeat (phase within the current repeat 0..1, 0 when idle), om[1] = Stack (how many repeats in this burst / 8).
    //
    //  As built: repeats sit on the beat grid (division n starts at beat n * division, so they land exactly on the beat
    //  at any tempo); Always / Switch start playing at once from the matching offset inside the slice; On Hits waits for the next division boundary (so the slice contains the hit; the hit itself is heard in the dry). A burst is 8 repeats
    //  (Always / Switch re-capture every 8 repeats), On Hits bursts last about 2 beats (2..8 repeats). Sequence step =
    //  absolute division count mod steps. Switch off ends the burst at the end of the current repeat. While stuttering
    //  the output is dry * (1 - Mix) + stutter * Mix, rests of the sequence are silent stutter (dry * (1 - Mix) remains).
    //  Swing delays the odd repeats by up to a third of a division.
    struct StammerInv
    {
        double om[2] {};

        void prepare (double s)
        {
            sr = s;
            rl.init ((int) (2.0 * sr) + 16); rr.init ((int) (2.0 * sr) + 16);
            capMax = (int) (1.9 * sr);
            capL.assign ((size_t) capMax + 8, 0.0f); capR.assign ((size_t) capMax + 8, 0.0f);
            envF.set (s, 0.0008, 0.03);
            slowLp.c = sk::lpCoef (1.5, s);
            reset();
        }
        void reset()
        {
            rl.clear(); rr.clear();
            std::fill (capL.begin(), capL.end(), 0.0f); std::fill (capR.begin(), capR.end(), 0.0f);
            active = false; hitPending = false; rep = 0; repId = INT64_MIN; capLen = 16; ratio = 1.0; sinceVoice = 1 << 30; repOn = true;
            act = 0.0; hitCool = (int) (0.4 * sr); phaseNow = 0.0; stackOm = 0.0; om[0] = om[1] = 0.0;
            envF.v = 0.0; slowLp.s = 0.0; primed = false; hitReps = 4;
        }
        void seed (uint32_t) {}
        void control (const double* e, const Clock& clk)
        {
            static const int syncOf[6] = { 3, 4, 5, 6, 8, 9 };
            const int di = (int) clampd (std::lround (e[pStDiv]), 0, 5);
            bp = Clock::beatsPer (syncOf[di]);
            invBp = 1.0 / bp;
            bpm = clampd (clk.bpm, 20.0, 400.0);
            Dsec = bp * 60.0 / bpm;
            inc = bpm / (60.0 * sr);
            beatPos = clk.beat;
            slice = clampd (e[pStSlice] / 100.0, 0.1, 1.0);
            gate = nrm (e, pStGate);
            swing = nrm (e, pStSwing);
            mix = nrm (e, pStMix);
            trig = (int) clampd (std::lround (e[pStTrig]), 0, 2);
            swOn = e[pStSwitch] > 0.5;
            const double st = e[pStPitch];
            pitchStep = st;
            useSeq = e[pStUseSeq] > 0.5;
            seqLen = 16 * (1 + (int) clampd (std::lround (e[pStLen]), 0, 3));
            seqW[0] = (unsigned) std::lround (e[pStSeq0]); seqW[1] = (unsigned) std::lround (e[pStSeq1]);
            seqW[2] = (unsigned) std::lround (e[pStSeq2]); seqW[3] = (unsigned) std::lround (e[pStSeq3]);
            hitReps = (int) clampd (std::lround (2.0 / bp), 2, 8);
            if (! primed) { mixS = mix; sliceS = slice; gateS = gate; swingS = swing; primed = true; }
            om[0] = active ? phaseNow : 0.0;
            stackOm += ((active ? std::min (1.0, (double) (rep + 1) / 8.0) : 0.0) - stackOm) * 0.4;
            om[1] = stackOm;
        }
        inline void process (double& l, double& r)
        {
            const double inL = l, inR = r;
            rl.push (inL); rr.push (inR);
            const double m = 0.5 * (inL + inR);
            const double fast = envF.process (m);
            const double slow = slowLp.process (std::abs (m));
            mixS += (mix - mixS) * 0.004; sliceS += (slice - sliceS) * 0.004;
            gateS += (gate - gateS) * 0.004; swingS += (swing - swingS) * 0.004;
            beatPos += inc;
            if (hitCool > 0) --hitCool;
            ++sinceVoice;

            const double u = beatPos * invBp;
            const double pairF = std::floor (u * 0.5);
            const double x = u - 2.0 * pairF;
            const double split = 1.0 + 0.33 * swingS;
            const bool odd = x >= split;
            const long long id = (long long) pairF * 2 + (odd ? 1 : 0);
            const double ltU = odd ? x - split : x;
            const double lenU = odd ? 2.0 - split : split;
            if (id != repId) { repId = id; boundary(); }

            if (! active)
            {
                bool go = false;
                if (trig == 0) go = true;
                else if (trig == 2) go = swOn;
                else if (hitCool == 0 && fast > 2.5 * slow + 0.03) { hitPending = true; hitCool = (int) (0.15 * sr); }
                if (go) start();
            }

            double wl = 0.0, wr = 0.0;
            if (active)
            {
                const double lt = ltU * Dsec, len = lenU * Dsec;
                const double Sx = std::min (Dsec * sliceS, len);
                phaseNow = clampd (ltU / lenU, 0.0, 1.0);
                if (repOn && lt < Sx)
                {
                    const double rp = lt * sr * ratio;
                    if (rp < (double) (capLen - 3))
                    {
                        const double fi = std::min (1.0, (double) sinceVoice / (0.0015 * sr));
                        const double fo = std::min (1.0, (Sx - lt) / 0.002);
                        const double fo2 = std::min (1.0, ((double) (capLen - 3) - rp) / (ratio * 0.002 * sr));
                        const double xs = lt / Sx;
                        const double g = (1.0 - gateS * xs * std::sqrt (xs)) * fi * fo * fo2;
                        wl = tdet::readA (capL.data(), capLen, rp) * g;
                        wr = tdet::readA (capR.data(), capLen, rp) * g;
                    }
                }
            }
            act += ((active ? 1.0 : 0.0) - act) * 0.004;
            if (! active && act < 1.0e-5) { act = 0.0; return; }
            const double k = act * mixS;
            l = inL + k * (wl - inL);
            r = inR + k * (wr - inR);
        }

    private:
        double sr = 48000.0, bp = 0.5, invBp = 2.0, bpm = 120.0, Dsec = 0.25, inc = 0.0, beatPos = 0.0;
        double slice = 1, gate = 0, swing = 0, mix = 0.6, mixS = 0.6, sliceS = 1, gateS = 0, swingS = 0, pitchStep = 0;
        int trig = 1; bool swOn = false, useSeq = false; int seqLen = 64; unsigned seqW[4] {};
        sk::Ring rl, rr; std::vector<float> capL, capR; int capMax = 0, capLen = 16;
        sk::Env envF; sk::Lp1 slowLp;
        bool active = false, repOn = true, primed = false, hitPending = false; int rep = 0, hitReps = 4, hitCool = 0; long long repId = INT64_MIN;
        double ratio = 1.0, act = 0.0, phaseNow = 0.0, stackOm = 0.0; int sinceVoice = 0;

        void capture()
        {
            int n = (int) (Dsec * slice * sr);
            n = n < 16 ? 16 : (n > capMax ? capMax : n);
            capLen = n;
            const int base = rl.pos - n;
            for (int i = 0; i < n; ++i)
            {
                capL[(size_t) i] = rl.buf[(size_t) ((base + i) & rl.mask)];
                capR[(size_t) i] = rr.buf[(size_t) ((base + i) & rr.mask)];
            }
        }
        void setRatio()
        {
            const double sem = clampd (pitchStep * (double) (rep & 7), -24.0, 24.0);
            ratio = std::exp2 (sem / 12.0);
        }
        void setRepOn()
        {
            if (! useSeq) { repOn = true; return; }
            const int n = (int) (((repId % seqLen) + seqLen) % seqLen);
            repOn = (seqW[n >> 4] >> (n & 15)) & 1u;
        }
        void start()
        {
            active = true; rep = 0; sinceVoice = 0;
            capture(); setRatio(); setRepOn();
        }
        void boundary()
        {
            if (! active)
            {
                if (trig == 1 && hitPending) { hitPending = false; start(); }   // On Hits: the burst starts on the next repeat boundary, so the slice holds the hit
                return;
            }
            ++rep; sinceVoice = 0;
            bool want;
            if (trig == 0) want = true;
            else if (trig == 2) want = swOn;
            else want = rep < hitReps;
            if (! want) { active = false; return; }
            if (trig != 1 && rep >= 8) { rep = 0; capture(); }
            setRatio(); setRepOn();
        }
    };

    //==========================================================================
    // Rend (circuit-bent buffer mangler): rolling 2 s buffer, seven zones (pRdZone: which seventh of the last 2 s is read),
    //  six modes (pRdMode): Reverse chunk | Skip (jump the read position) | Tear (random-length stutters/gaps) |
    //  Bit Shift (bit-reduce and xor the samples, pRdBits) | Pitch Drop (read speed falls then recovers) | Freeze.
    //  pRdTear: how often it happens, pRdRate/pRdSync: how fast events come (sync: on beat divisions), pRdSmear: crossfade length.
    //  pRdScratch: DJ scratch, bipolar speed of a read head dragged across the zone (a Sigil or the pad moves it).
    //  hookTear: from a Binding (0): none used by others. Omens: om[0] = Tear (activity 0..1), om[1] = Scratch (|scratch| 0..1).
    //  Seeded: the same seed and settings repeat the same pattern.
    //
    //  As built: events start on a tick (Free: pRdRate 0..100% = 0.5..16 Hz; synced: pRdSync grid on the shared beat);
    //  at a tick the event happens with probability Tear and lasts 1 tick (30%: 2). An event snapshots the chosen zone
    //  (lag z*2/7 .. (z+1)*2/7 s) and plays its mode inside it; two voices crossfade. Scratch speed = Scratch * 2 (so
    //  50% = normal speed), the head wraps inside the zone (read live from the ring, so the zone follows the input);
    //  it is silent when Scratch is ~0. Output = dry * (1 - Mix * activity) + wet * Mix.
    struct RendInv
    {
        double om[2] {};
        double hookTear = 0.0;     // unused (kept for the engine's hook table)

        void prepare (double s)
        {
            sr = s;
            rl.init ((int) (2.05 * sr)); rr.init ((int) (2.05 * sr));
            Z = (int) (2.0 / 7.0 * sr);
            for (auto& v : vo)
            {
                v.sL.assign ((size_t) Z + 8, 0.0f); v.sR.assign ((size_t) Z + 8, 0.0f);
            }
            reset();
        }
        void reset()
        {
            rl.clear(); rr.clear();
            for (auto& v : vo) { v.on = false; v.g = 0.0; v.gT = 0.0; std::fill (v.sL.begin(), v.sL.end(), 0.0f); std::fill (v.sR.begin(), v.sR.end(), 0.0f); }
            scrOn = false; scrG = 0.0; scrV = 0.0; scrLag = 0.0; scrX = false; scrXf = 0.0; scrLagB = 0.0;
            evLeft = 0; tickPh = 0.0; tickId = INT64_MIN; slot = 0; A = 0.0; actOm = 0.0; scrOm = 0.0;
            om[0] = om[1] = 0.0; primed = false;
        }
        void seed (uint32_t s) { rng.seed (s ^ 0x52454e44u); }
        void control (const double* e, const Clock& clk)
        {
            mode = (int) clampd (std::lround (e[pRdMode]), 0, 5);
            zone = (int) clampd (std::lround (e[pRdZone]), 0, 6);
            tear = nrm (e, pRdTear);
            mix = nrm (e, pRdMix);
            bits = nrm (e, pRdBits);
            smear = nrm (e, pRdSmear);
            scratchP = clampd (e[pRdScratch] / 100.0, -1.0, 1.0);
            sync = (int) clampd (std::lround (e[pRdSync]), 0, 11);
            const double rate = nrm (e, pRdRate);
            bpm = clampd (clk.bpm, 20.0, 400.0);
            inc = bpm / (60.0 * sr);
            beatPos = clk.beat;
            if (sync > 0) { tickSec = 60.0 * Clock::beatsPer (sync) / bpm; invBp = 1.0 / Clock::beatsPer (sync); }
            else { const double hz = 0.5 * std::pow (32.0, rate); tickSec = 1.0 / hz; tickInc = hz / sr; }
            tickSec = clampd (tickSec, 0.01, 4.0);
            xfN = (int) ((0.002 + 0.12 * smear * smear) * sr);
            xfN = std::max (24, std::min (xfN, (int) (0.5 * tickSec * sr)));
            if (! primed) { mixS = mix; primed = true; }
            actOm += (A - actOm) * 0.3;
            om[0] = std::min (1.0, actOm);
            scrOm += (std::abs (scratchP) - scrOm) * 0.3;
            om[1] = std::min (1.0, scrOm);
        }
        inline void process (double& l, double& r)
        {
            const double inL = l, inR = r;
            rl.push (inL); rr.push (inR);
            mixS += (mix - mixS) * 0.004;
            if (evLeft > 0) --evLeft;
            const bool scratching = std::abs (scratchP) > 0.01;
            const bool anyVoice = vo[0].on || vo[1].on;

            // ticks
            if (tear > 0.0 || anyVoice)
            {
                bool tick = false;
                if (sync > 0)
                {
                    beatPos += inc;
                    const long long id = (long long) std::floor (beatPos * invBp);
                    if (id != tickId) { tickId = id; tick = true; }
                }
                else
                {
                    tickPh += tickInc;
                    if (tickPh >= 1.0) { tickPh -= 1.0; tick = true; }
                }
                if (tick && tear > 0.0 && evLeft <= 0 && rng.uni() < tear) startEvent();
            }
            else if (sync > 0) { beatPos += inc; tickId = (long long) std::floor (beatPos * invBp); }

            double wl = 0.0, wr = 0.0, act = 0.0;
            for (auto& v : vo)
            {
                if (! v.on) continue;
                double a, b;
                stepVoice (v, a, b);
                if (! v.on) continue;
                const double ww = sk::sin01 (0.25 * v.g) * v.gapG;
                wl += a * ww; wr += b * ww;
                act += v.g;
            }
            // scratch head
            {
                const double scrT = scratching ? 1.0 : 0.0;
                scrG += (scrT - scrG) * 0.002;
                if (scrG < 1.0e-4 && ! scratching) { scrG = 0.0; scrOn = false; }
                else
                {
                    if (! scrOn) { scrOn = true; scrX = false; scrLag = zoneLo() + 4.0; }
                    stepScratch (wl, wr, act);
                }
            }
            if (act <= 0.0 && ! anyVoice) { A *= 0.99; return; }
            A = std::min (1.0, act);
            const double k = mixS * A;
            l = inL * (1.0 - k) + wl * mixS;
            r = inR * (1.0 - k) + wr * mixS;
        }

    private:
        struct Head
        {
            double pa = 0, pb = 0, xf = 0, xi = 0; bool x = false;
            void jump (double np, int n) { if (x) pa = pb; pb = np; x = true; xf = 0.0; xi = 1.0 / (double) std::max (1, n); }
            void advance (double v) { pa += v; if (x) { pb += v; xf += xi; if (xf >= 1.0) { pa = pb; x = false; } } }
        };
        struct Voice
        {
            bool on = false; int mode = 0; Head h; std::vector<float> sL, sR;
            double v = 1, g = 0, gT = 1, gapG = 1, gapT = 1;
            long long age = 0, dur = 0;
            long long subLeft = 0, sub = 1, loopLen = 1, loopLeft = 1, gapLeft = 0; int loopsLeft = 0; bool gap = false;
            double s0 = 0, loA = 0, loB = 0, dropDepth = 0; int xorK = 3, xfN = 64;
        };

        double sr = 48000.0, bpm = 120.0, inc = 0, beatPos = 0, invBp = 1, tickSec = 0.25, tickPh = 0, tickInc = 0.001;
        long long tickId = INT64_MIN; int Z = 1000, xfN = 64, slot = 0, sync = 3, mode = 0, zone = 0;
        double tear = 0, mix = 0.6, mixS = 0.6, bits = 0, smear = 0, scratchP = 0, A = 0, actOm = 0, scrOm = 0;
        long long evLeft = 0; bool primed = false;
        sk::Ring rl, rr; sk::Rng rng; Voice vo[2];
        bool scrOn = false, scrX = false; double scrG = 0, scrV = 0, scrLag = 0, scrLagB = 0, scrXf = 0;

        double zoneLo() const { return (double) zone * 2.0 / 7.0 * sr; }
        double zoneHi() const { return (double) (zone + 1) * 2.0 / 7.0 * sr; }

        void startEvent()
        {
            // the previous voice fades out, the other slot takes the new event
            Voice& old = vo[slot];
            if (old.on) old.gT = 0.0;
            slot ^= 1;
            Voice& V = vo[slot];
            V.on = true; V.mode = mode; V.age = 0; V.g = 0.0; V.gT = 1.0; V.gapG = 1.0; V.gapT = 1.0; V.gap = false;
            V.xfN = xfN; V.v = 1.0; V.h = Head();
            const int ticks = rng.chance (0.3) ? 2 : 1;
            V.dur = (long long) (tickSec * ticks * sr);
            evLeft = V.dur;
            // snapshot of the zone: index j holds lag zoneLo + (Z - 1 - j)
            const int zlo = (int) zoneLo();
            for (int j = 0; j < Z; ++j)
            {
                V.sL[(size_t) j] = (float) rl.readInt (zlo + Z - 1 - j);
                V.sR[(size_t) j] = (float) rr.readInt (zlo + Z - 1 - j);
            }
            const double zmax = (double) (Z - 8);
            switch (mode)
            {
                case 0:   // reverse chunk
                {
                    double N = std::min (zmax, (double) V.dur * (rng.chance (0.5) ? 0.5 : 1.0));
                    N = std::max (N, (double) (4 * V.xfN));
                    N = std::min (N, zmax);
                    const double e = rng.range (N, zmax + 4.0);
                    V.loB = std::min (e, zmax); V.loA = V.loB - N; V.v = -1.0; V.h.pa = V.loB;
                    break;
                }
                case 1: case 3:   // skip / bit shift
                {
                    const int nsub = mode == 1 ? (1 << rng.below (3)) : 1;
                    V.sub = std::max<long long> (64, V.dur / nsub); V.subLeft = V.sub;
                    V.h.pa = rng.range (4.0, std::max (5.0, zmax - (double) V.sub));
                    V.xorK = 2 + rng.below (5);
                    break;
                }
                case 2:   // tear
                    newTearSlice (V);
                    break;
                case 4:   // pitch drop
                    V.dropDepth = rng.range (0.6, 0.9);
                    V.h.pa = rng.range (4.0, std::max (5.0, zmax - (double) V.dur));
                    break;
                default:  // freeze
                {
                    const double ell = std::exp (rng.range (std::log (0.03), std::log (0.12))) * sr;
                    V.loopLen = std::min<long long> ((long long) ell, Z / 2);
                    V.loopLeft = V.loopLen;
                    V.s0 = rng.range (4.0, std::max (5.0, zmax - (double) V.loopLen)); V.h.pa = V.s0;
                    break;
                }
            }
        }
        void newTearSlice (Voice& V)
        {
            const double ell = std::exp (rng.range (std::log (0.012), std::log (0.16))) * sr;
            V.loopLen = std::max<long long> (64, std::min<long long> ((long long) ell, Z - 16));
            V.loopsLeft = 2 + rng.below (5);
            V.s0 = rng.range (4.0, std::max (5.0, (double) (Z - 8) - (double) V.loopLen));
            V.loopLeft = V.loopLen;
            V.h.jump (V.s0, V.xfN);
            V.gap = false; V.gapT = 1.0;
        }
        inline void stepVoice (Voice& V, double& oL, double& oR)
        {
            const double gs = 1.0 / (double) V.xfN;
            V.g = tdet::stepToward (V.g, V.gT, gs);
            V.gapG = tdet::stepToward (V.gapG, V.gapT, gs);
            ++V.age;
            if (V.age >= V.dur) V.gT = 0.0;
            if (V.g <= 0.0 && V.gT <= 0.0) { V.on = false; oL = oR = 0.0; return; }
            const double zmax = (double) (Z - 8);
            switch (V.mode)
            {
                case 0:
                    V.v = -1.0;
                    if (V.h.pa < V.loA + (double) V.xfN + 1.0 && ! V.h.x) V.h.jump (V.loB, V.xfN);
                    break;
                case 1: case 3:
                    if (--V.subLeft <= 0 || (V.h.pa > zmax - (double) V.xfN && ! V.h.x))
                    {
                        V.subLeft = V.sub;
                        V.h.jump (rng.range (4.0, std::max (5.0, zmax - (double) V.sub)), V.xfN);
                    }
                    break;
                case 2:
                    if (V.gap)
                    {
                        if (--V.gapLeft <= 0) newTearSlice (V);
                    }
                    else if (--V.loopLeft <= 0)
                    {
                        if (--V.loopsLeft > 0) { V.loopLeft = V.loopLen; V.h.jump (V.s0, std::max<int> (V.xfN, (int) (V.loopLen / 4))); }
                        else if (rng.chance (0.4)) { V.gap = true; V.gapT = 0.0; V.gapLeft = (long long) (rng.range (0.03, 0.16) * sr); }
                        else newTearSlice (V);
                    }
                    break;
                case 4:
                {
                    const double x = std::min (1.0, (double) V.age / (double) std::max<long long> (1, V.dur));
                    V.v = 1.0 - V.dropDepth * sk::sin01 (0.5 * x);
                    if (V.h.pa > zmax && ! V.h.x) V.h.jump (zmax * 0.5, V.xfN);
                    break;
                }
                default:
                    if (--V.loopLeft <= 0)
                    {
                        V.loopLeft = V.loopLen;
                        V.h.jump (V.s0 + rng.bip() * 0.002 * sr, std::max<int> (V.xfN, (int) (V.loopLen / 3)));
                    }
                    break;
            }
            V.h.advance (V.v);
            double a, b;
            if (V.h.x)
            {
                double wa, wb; tdet::epw (V.h.xf, wa, wb);
                a = wa * tdet::readA (V.sL.data(), Z, V.h.pa) + wb * tdet::readA (V.sL.data(), Z, V.h.pb);
                b = wa * tdet::readA (V.sR.data(), Z, V.h.pa) + wb * tdet::readA (V.sR.data(), Z, V.h.pb);
            }
            else
            {
                a = tdet::readA (V.sL.data(), Z, V.h.pa);
                b = tdet::readA (V.sR.data(), Z, V.h.pa);
            }
            if (V.mode == 3) { a = mangle (a, V.xorK); b = mangle (b, V.xorK); }
            oL = a; oR = b;
        }
        inline double mangle (double x, int k) const
        {
            int q = (int) std::lround (clampd (x, -1.0, 1.0) * 32767.0);
            const int red = (int) (bits * 11.0);
            q &= ~((1 << red) - 1);
            const int xq = q ^ (q >> k);
            const double amt = std::min(1.0, bits * 1.5 + 0.15);
            const double y = ((double) q + ((double) xq - (double) q) * amt) / 32767.0;
            return clampd (y, -1.0, 1.0);
        }
        inline void stepScratch (double& wl, double& wr, double& act)
        {
            const double lo = zoneLo() + 4.0, hi = zoneHi();
            scrV += (scratchP * 2.0 - scrV) * 0.0007;
            const double dl = 1.0 - scrV;
            scrLag += dl; if (scrX) scrLagB += dl;
            if (! scrX && (scrLag > hi || scrLag < lo))
            {
                scrLagB = scrLag > hi ? lo + (scrLag - hi) : hi - (lo - scrLag);
                scrLagB = clampd (scrLagB, lo, hi);
                scrX = true; scrXf = 0.0;
            }
            double a, b;
            if (scrX)
            {
                double wa, wb; tdet::epw (scrXf, wa, wb);
                a = wa * tdet::readH (rl, scrLag) + wb * tdet::readH (rl, scrLagB);
                b = wa * tdet::readH (rr, scrLag) + wb * tdet::readH (rr, scrLagB);
                scrXf += 1.0 / (double) std::max (24, xfN);
                if (scrXf >= 1.0) { scrLag = scrLagB; scrX = false; }
            }
            else { a = tdet::readH (rl, scrLag); b = tdet::readH (rr, scrLag); }
            const double sg = scrG * tdet::smooth01 (std::abs (scrV) / 0.15);
            wl += a * sg; wr += b * sg; act += sg;
        }
    };

    //==========================================================================
    // Stillness (stretch and freeze): granular time-stretch of a rolling buffer, pitch independent.
    //  pSlStretch 0.25..8x (1 = plays the live input through unchanged, crossfading to the stretched grain cloud as it moves
    //  away from 1 so there is no latency at 1), pSlFreeze holds the buffer, pSlGrain size in ms (pSlSync: when not Free the
    //  grain size is one beat division from the clock), pSlSmear: randomised grain position/density, pSlPitch semitones,
    //  pSlPos: how far back in the buffer the cloud sits (0 = just now), pSlWidth: stereo spread of the grains.
    //  Hook: holdIn (0..1, from the Echo's Ghosts Omen): blends the freeze in even when pSlFreeze is off.
    //  Omens: om[0] = Hold (freeze amount in use), om[1] = Smear (grain activity).
    //
    //  As built: Hann grains (4..6 overlapping, spawn spacing and source position jittered), levels normalised by the
    //  live window power. The source head moves at 1/stretch of real time inside a 1.5 s window starting
    //  (grain + Pos * 1.5 s) behind the input (it wraps in that window). Hold above 0.2 stops recording (the cloud then
    //  sits on the frozen buffer); the wet weight is max(distance of stretch from 1, pitch, hold). Output =
    //  dry * (1 - W * Mix) + cloud * W * Mix.
    struct StillInv
    {
        double om[2] {};
        double holdIn = 0.0;

        void prepare (double s)
        {
            sr = s;
            rl.init ((int) (5.0 * sr)); rr.init ((int) (5.0 * sr));
            tab.assign (1026, 0.0f);
            for (int i = 0; i <= 1024; ++i) tab[(size_t) i] = (float) (0.5 - 0.5 * std::cos (sk::twoPi * i / 1024.0));
            reset();
        }
        void reset()
        {
            rl.clear(); rr.clear();
            for (auto& g : gr) g.on = false;
            running = false; paused = false; Wcx = 0.0; Wbase = 0.0; hs = 0.0; hT = 0.0; Ss = 1.0; ps = 0.0; Gs = 0.09;
            Lc = 0.0; spawnCd = 0.0; om[0] = om[1] = 0.0; omS = 0.0; primed = false; mixS = 0.0; mix = 0.0;
        }
        void seed (uint32_t s) { rng.seed (s ^ 0x5354494cu); }
        void control (const double* e, const Clock& clk)
        {
            const double S = clampd (e[pSlStretch], 0.25, 8.0);
            const double pitch = e[pSlPitch];
            mix = nrm (e, pSlMix);
            smear = nrm (e, pSlSmear); pos = nrm (e, pSlPos); width = nrm (e, pSlWidth);
            const int sync = (int) clampd (std::lround (e[pSlSync]), 0, 11);
            double G = sync > 0 ? clk.seconds (sync, 0.09) : e[pSlGrain] / 1000.0;
            G = clampd (G, 0.01, 0.8);
            if (! primed) { Ss = S; ps = pitch; Gs = G; mixS = mix; primed = true; }
            Ss += (S - Ss) * 0.08; ps += (pitch - ps) * 0.15; Gs += (G - Gs) * 0.15;
            const double lg = std::abs (std::log2 (Ss));
            Wbase = std::max (tdet::smooth01 (lg / 0.08), tdet::smooth01 (std::abs (ps) / 0.15));
            hT = std::max (e[pSlFreeze] > 0.5 ? 1.0 : 0.0, clampd (holdIn, 0.0, 1.0));

            rat = std::exp2 (ps / 12.0);
            // keep grain * ratio <= 1 s of source
            Gsamp = std::min (Gs * sr, 1.0 * sr / std::max (1.0, rat));
            overlap = 4.0 + 2.0 * smear;
            jit = (0.004 + 0.25 * smear) * sr;
            const double margin = Gsamp * std::max (1.0, rat) * 1.05 + 8.0;
            Lmin = margin + pos * 1.5 * sr;
            Lhi = Lmin + 1.5 * sr;
            if (! paused) Lc += (double) kCtl * (1.0 - 1.0 / Ss);
            if (Lc > Lhi) Lc = Lmin + std::fmod (Lc - Lmin, Lhi - Lmin);
            if (Lc < Lmin) Lc = Lhi - std::fmod (Lmin - Lc, Lhi - Lmin);
            Lc = clampd (Lc, Lmin, Lhi);
            omS += ((std::max (Wbase, hs) * (0.25 + 0.75 * smear)) - omS) * 0.2;
            om[0] = clampd (hs, 0.0, 1.0);
            om[1] = clampd (omS, 0.0, 1.0);
        }
        inline void process (double& l, double& r)
        {
            const double inL = l, inR = r;
            hs += (hT - hs) * 0.0003;
            if (hs < 1.0e-5 && hT == 0.0) hs = 0.0;
            if (! paused && hs > 0.2) paused = true;
            else if (paused && hs < 0.1) paused = false;
            if (! paused) { rl.push (inL); rr.push (inR); }
            mixS += (mix - mixS) * 0.004;

            const double Wt = std::max (Wbase, hs);
            if (! running)
            {
                if (Wt <= 0.0 && Wcx <= 0.0) return;
                startCloud();
            }
            Wcx += (Wt - Wcx) * 0.002;
            if (Wt <= 0.0 && Wcx < 1.0e-4)
            {
                Wcx = 0.0; running = false;
                for (auto& g : gr) g.on = false;
                return;
            }
            // spawn
            spawnCd -= 1.0;
            while (spawnCd <= 0.0)
            {
                spawn (0.0);
                const double hop = Gsamp / overlap;
                spawnCd += hop * (1.0 + (0.15 + 0.35 * smear) * rng.bip());
            }
            double sl = 0.0, sr_ = 0.0, w2 = 0.0;
            for (auto& g : gr)
            {
                if (! g.on) continue;
                const double fi = (double) g.age * g.invLen * 1024.0;
                const int i = (int) fi;
                const double w = (double) tab[(size_t) i] + ((double) tab[(size_t) i + 1] - (double) tab[(size_t) i]) * (fi - i);
                sl += w * g.gl * tdet::readH (rl, g.lag);
                sr_ += w * g.gr * tdet::readH (rr, g.lag);
                w2 += w * w;
                g.lag += paused ? -g.r : 1.0 - g.r;
                if (g.lag < 2.0) g.lag = 2.0;
                if (++g.age >= g.len) g.on = false;
            }
            const double nrmv = 1.0 / std::sqrt (std::max (w2, 0.35));
            sl *= nrmv; sr_ *= nrmv;
            const double k = Wcx * mixS;
            l = inL * (1.0 - k) + sl * k;
            r = inR * (1.0 - k) + sr_ * k;
        }

    private:
        static constexpr int kCorr = 384;
        struct Grain { bool on = false; double lag = 0, r = 1, invLen = 0; int age = 0, len = 1; double gl = 1, gr = 1; };
        double sr = 48000.0;
        sk::Ring rl, rr; sk::Rng rng; std::vector<float> tab; std::array<Grain, 32> gr;
        bool running = false, paused = false, primed = false;
        double Wcx = 0, Wbase = 0, hs = 0, hT = 0, Ss = 1, ps = 0, Gs = 0.09, Gsamp = 4000, rat = 1, overlap = 4, jit = 0;
        double smear = 0, pos = 0, width = 0, mix = 0, mixS = 0, Lc = 0, Lmin = 0, Lhi = 0, spawnCd = 0, omS = 0;

        void spawn (double age0)
        {
            Grain* g = nullptr;
            for (auto& x : gr) if (! x.on) { g = &x; break; }
            if (! g) return;
            const int len = std::max (32, (int) Gsamp);
            const double cLo = (double) len * rat + 8.0, cHi = (double) (rl.size - len - 16);
            double c0 = clampd (Lc + rng.bip() * jit, cLo, cHi);
            // WSOLA-like: of a few random candidate positions take the one that continues the youngest grain in phase,
            // so tonal material sums coherently (steady level) while the position stays random (shimmer, no buzz)
            const Grain* ref = nullptr;
            for (const auto& x : gr) if (x.on && x.age + kCorr + 8 < x.len && (! ref || x.age < ref->age)) ref = &x;
            if (ref && age0 == 0.0)
            {
                const double dl = paused ? -rat : 1.0 - rat;
                float rf[kCorr];
                for (int k = 0; k < kCorr; ++k) rf[k] = (float) (tdet::readH (rl, ref->lag + dl * k) + tdet::readH (rr, ref->lag + dl * k));
                double bestS = -1.0e30;
                for (int cnd = 0; cnd < 10; ++cnd)
                {
                    const double c = cnd == 0 ? c0 : clampd (Lc + rng.bip() * jit, cLo, cHi);
                    double sxy = 0.0, sxx = 1.0e-9;
                    for (int k = 0; k < kCorr; k += 2)
                    {
                        const double lag = c + dl * k;
                        const double x = tdet::readH (rl, lag) + tdet::readH (rr, lag);
                        sxy += x * rf[k]; sxx += x * x;
                    }
                    const double sc = sxy / std::sqrt (sxx);
                    if (sc > bestS) { bestS = sc; c0 = c; }
                }
            }
            g->on = true; g->len = len; g->invLen = 1.0 / (double) len; g->age = (int) age0; g->r = rat;
            g->lag = c0 + age0 * (paused ? -rat : 1.0 - rat);
            if (g->lag < 2.0) g->lag = 2.0;
            if (width > 0.0)
            {
                const double th = (width * rng.bip() + 1.0) * sk::pi * 0.25;
                g->gl = 1.4142135623730951 * std::cos (th); g->gr = 1.4142135623730951 * std::sin (th);
            }
            else g->gl = g->gr = 1.0;
        }
        void startCloud()
        {
            running = true;
            const double hop = Gsamp / overlap;
            const int n = (int) std::ceil (overlap);
            for (int k = 0; k < n; ++k) spawn ((double) k * hop);
            spawnCd = hop * (1.0 + 0.2 * rng.bip());
        }
    };
}
