#pragma once

// The six Conflux 1.4.0 Invocations (plain C++, no JUCE, no allocation in process()):
// Clang, Aether, Orbit, Tremor, Resonators, Gate.
// Same contract as InvTime.h (prepare, reset, seed, control (e, clk), process in place with own Mix, om[2]).
// Neutral states pass the input through unchanged (Mix 0, Tremor depth 0, Orbit width 0 + centre, Gate range 0 dB).

#include "ConfluxCommon.h"

namespace cfx
{
    namespace more
    {
        inline double noteHz (double n) { return 440.0 * std::pow (2.0, (n - 69.0) / 12.0); }
        inline double frac01 (double x) { return x - std::floor (x); }
        // the sin of a 0..1 phase (cycles)
        inline double sinC (double ph) { return sk::sin01 (ph); }
        // equal-power pan gains for a position -1..1 (unity at the centre), from the sine table
        inline void panG (double p, double& gl, double& gr)
        {
            if (p == 0.0) { gl = gr = 1.0; return; }
            p = clampd (p, -1.0, 1.0);
            const double ph = (p + 1.0) * 0.125;                  // (p + 1) * pi / 4 in cycles
            gl = sk::sin01 (ph + 0.25) * 1.41421356;
            gr = sk::sin01 (ph) * 1.41421356;
        }
    }

    // Clang (ring modulator): the carrier is a bell: pClPartials sine partials (1..8) tuned from pClTune (a note number,
    //  60 = middle C, plus pClFine cents), pClColour 0 = harmonic .. 100 = inharmonic (bell ratios), pClSpread detunes the
    //  left and right carriers (+-50 cents at 100). The bell is struck: each hit in the input (envelope jump) rings the carrier
    //  at full level (pClStrike = how much a hit counts) and it decays over pClDecay (50 ms .. 4 s, the high partials faster);
    //  between hits the carrier sits at a quiet floor (0.2) so it still colours sustained sound.
    //  pClFollow: how much the input's envelope also bends the carrier pitch (up to an octave).
    //  Hook: pitchIn (0..1, the Echo's Ghosts Omen): raises the carrier up to +12 semitones.
    //  Omens: om[0] = Ring (carrier level 0..1), om[1] = Pitch (carrier pitch, 0..1 over the 0..127 note range).
    struct ClangInv
    {
        double om[2] {};
        double pitchIn = 0.0;
        double ringOut = 0.0;     // = om[0]; read by the Resonators Binding

        static constexpr int NP = 8;
        static constexpr double kFloor = 0.2;
        sk::Env fast, slow, bend;
        double sr = 48000.0, holdoff = 0.0;
        double phL[NP] {}, phR[NP] {}, incL[NP] {}, incR[NP] {}, amp[NP] {}, pe[NP] {}, pdec[NP] {};
        double strike = 0.6, mix = 0.4, noteS = 60.0, gainOut = 1.6;
        int nP = 4;

        void prepare (double s)
        {
            sr = s;
            fast.set (s, 0.001, 0.05); slow.set (s, 0.02, 0.4); bend.set (s, 0.05, 0.5);
            reset();
        }
        void reset()
        {
            fast.v = slow.v = bend.v = 0.0; holdoff = 0.0;
            for (int i = 0; i < NP; ++i) { phL[i] = 0.0; phR[i] = 0.13 * i; pe[i] = 0.0; }
            om[0] = om[1] = 0.0; ringOut = 0.0; noteS = -1.0;
        }
        void seed (uint32_t) {}
        void control (const double* e, const Clock& clk = Clock())
        {
            (void) clk;
            static const double harm[NP] = { 1, 2, 3, 4, 5, 6, 7, 8 };
            static const double bell[NP] = { 1.0, 1.504, 2.0, 2.52, 3.01, 3.76, 4.52, 5.43 };   // a bell-like (minor-third, tierce) set
            nP = std::max (1, std::min (NP, (int) std::lround (e[pClPartials])));
            const double col = nrm (e, pClColour), spreadC = nrm (e, pClSpread) * 50.0;
            strike = nrm (e, pClStrike); mix = nrm (e, pClMix);
            const double follow = nrm (e, pClFollow);
            const double tau = 0.05 * std::pow (80.0, nrm (e, pClDecay)) * 0.2;              // time constant (50 ms .. 4 s to -40 dB)
            double tgt = e[pClTune] + e[pClFine] * 0.01 + 12.0 * clampd (pitchIn, 0.0, 1.0) + follow * 12.0 * std::min (1.0, bend.v * 4.0);
            tgt = clampd (tgt, 0.0, 135.0);
            noteS = noteS < 0.0 ? tgt : noteS + (tgt - noteS) * 0.35;
            const double f0 = more::noteHz (noteS);
            const double dl = std::pow (2.0, -spreadC / 1200.0), dr = std::pow (2.0, spreadC / 1200.0);
            double sum = 0.0;
            for (int i = 0; i < NP; ++i)
            {
                const double ratio = harm[i] * (1.0 - col) + bell[i] * col;
                const double f = f0 * ratio;
                const bool ok = i < nP && f * dr < 0.45 * sr;
                amp[i] = ok ? 1.0 / std::pow (i + 1.0, 0.8) : 0.0;
                sum += amp[i];
                incL[i] = f * dl / sr; incR[i] = f * dr / sr;
                pdec[i] = sk::timeCoef (tau / (1.0 + 0.6 * i), sr);
            }
            const double nrmA = sum > 1e-9 ? 1.0 / sum : 0.0;
            for (int i = 0; i < NP; ++i) amp[i] *= nrmA;
            const double lvl = kFloor + (1.0 - kFloor) * pe[0];
            om[0] += (lvl - om[0]) * 0.5; ringOut = om[0];
            om[1] = clampd (noteS / 127.0, 0.0, 1.0);
        }
        inline void process (double& l, double& r)
        {
            const double m = 0.5 * (l + r);
            const double f = fast.process (m), sl = slow.process (m);
            bend.process (m);
            holdoff -= 1.0;
            if (holdoff <= 0.0 && f > 0.004 && f > sl * 1.6)
            {
                holdoff = 0.04 * sr;
                for (int i = 0; i < NP; ++i) pe[i] = std::max (pe[i], strike);
            }
            double cl = 0.0, cr = 0.0;
            for (int i = 0; i < NP; ++i)
            {
                pe[i] *= pdec[i];
                if (amp[i] == 0.0) continue;
                const double a = amp[i] * (kFloor + (1.0 - kFloor) * pe[i]);
                cl += a * more::sinC (phL[i]); cr += a * more::sinC (phR[i]);
                phL[i] += incL[i]; if (phL[i] >= 1.0) phL[i] -= 1.0;
                phR[i] += incR[i]; if (phR[i] >= 1.0) phR[i] -= 1.0;
            }
            l = l * (1.0 - mix) + l * cl * gainOut * mix;
            r = r * (1.0 - mix) + r * cr * gainOut * mix;
        }
    };

    // Aether (shimmer reverb): an Fdn8 tail with a pitch shifter (sk::Shifter, +interval) in its feedback, so each pass climbs.
    //  pAeInterval: Octave, Fifth, Octave + Fifth, Two Octaves. pAeRise: shifted feedback amount. pAeShine: level of the shifted
    //  tail in the output. pAeDecay, pAeSize, pAeDark: the usual reverb controls. pAePre: pre-delay ms. pAeWidth: stereo width.
    //  Must stay stable at Rise 100, Decay 100 (cap the loop gain below 1). Hooks: riseAdd (0..1) adds to Rise (the Void's
    //  Hollow Omen and the Stillness Hold Omen are added by the engine).
    //  Omens: om[0] = Rise (shifted energy), om[1] = Glow (tail level).
    //  Loop gain: the Fdn input is scaled so its tail has about the input's level whatever Decay is (energy of the impulse
    //  response of the 8 lines, measured, is about 0.26 * rt60^0.6 * (0.6 / size)^0.6); the shifted feedback is then added at an energy gain of at most
    //  0.84 per pass, and goes through a tanh (so nothing can run away).
    struct AetherInv
    {
        double om[2] {};
        double riseAdd = 0.0;

        sk::Fdn8 fdn;
        sk::Ring pre, tailL, tailR;
        sk::Shifter shL, shR;
        double sr = 48000.0, preS = 960.0, inGain = 0.01, riseG = 0.5, shine = 0.5, width = 1.0, mix = 0.4, fb = 0.0;
        double envS = 0.0, envT = 0.0, dither = 1.0e-16;
        double riseN = 0.5, ratio = 2.0, hpS = 0.0, fbLp = 0.0, hpC = 0.03, lpC = 0.4;

        void prepare (double s)
        {
            sr = s; hpC = 1.0 - sk::lpCoef (250.0, s); lpC = 1.0 - sk::lpCoef (7000.0, s);
            fdn.prepare (s, 2.5, 0xAE7E4u);
            pre.init ((int) (0.21 * s) + 8);
            tailL.init ((int) (0.12 * s) + 64); tailR.init ((int) (0.12 * s) + 64);
            shL.setWindow (0.06 * s); shR.setWindow (0.06 * s);
            reset();
        }
        void reset()
        {
            fdn.reset(); pre.clear(); tailL.clear(); tailR.clear();
            shL.phi = 0.0; shR.phi = 0.5; fb = 0.0; hpS = fbLp = 0.0; envS = envT = 0.0; om[0] = om[1] = 0.0; dither = 1.0e-16;
        }
        void seed (uint32_t) {}
        void control (const double* e, const Clock& clk = Clock())
        {
            (void) clk;
            static const double iv[4] = { 2.0, 1.5, 3.0, 4.0 };
            ratio = iv[std::max (0, std::min (3, (int) std::lround (e[pAeInterval])))];
            shL.setRatio (ratio); shR.setRatio (ratio);
            riseN = clampd (nrm (e, pAeRise) + riseAdd, 0.0, 1.0); riseG = riseN * 0.75;
            shine = nrm (e, pAeShine); mix = nrm (e, pAeMix);
            width = 1.5 * nrm (e, pAeWidth);
            preS = e[pAePre] * 0.001 * sr;
            const double dec = nrm (e, pAeDecay), size = 0.6 + 1.6 * nrm (e, pAeSize);
            const double rt60 = 0.6 * std::pow (25.0, dec);                 // 0.6 s .. 15 s
            fdn.set (size, rt60, 16000.0 * std::pow (0.1, nrm (e, pAeDark)), 1.0);
            // lines of length scale `size` lose more per second when short: the energy of the tail response still goes as rt60 * sr
            inGain = 0.45 / std::sqrt (0.26 * std::pow (rt60, 0.6) * std::pow (0.6 / size, 0.6));
        }
        inline void process (double& l, double& r)
        {
            const double m = 0.5 * (l + r);
            pre.push (m);
            const double x = preS >= 1.0 ? pre.read (preS) : m;
            dither = -dither;
            double tl, tr;
            fdn.process (inGain * (x + riseG * fb) + dither, tl, tr);
            tailL.push (tl); tailR.push (tr);
            const double sL = shL.process (tailL, 32.0), sR = shR.process (tailR, 32.0);
            // the feedback loses lows (a low resonance of the tail would otherwise ring up) and highs
            const double fi = 0.5 * (sL + sR);
            hpS += (fi - hpS) * hpC; fbLp += ((fi - hpS) - fbLp) * lpC;
            fb = std::tanh (fbLp);
            envS += (std::abs (sL) + std::abs (sR) - envS) * 0.0005;
            envT += (std::abs (tl) + std::abs (tr) - envT) * 0.0005;
            const double sg = shine * (0.4 + 0.6 * riseN);          // Rise also lifts the shifted tail in the output
            double wl = tl * (1.0 - 0.35 * shine) + sL * sg * 1.1, wr = tr * (1.0 - 0.35 * shine) + sR * sg * 1.1;
            const double md = 0.5 * (wl + wr), sd = 0.5 * (wl - wr) * width;
            wl = (md + sd) * 1.4; wr = (md - sd) * 1.4;
            l = l * (1.0 - mix) + wl * mix;
            r = r * (1.0 - mix) + wr * mix;
            om[0] = std::min (1.0, envS * 2.0); om[1] = std::min (1.0, envT * 2.0);
        }
    };

    // Orbit (auto-pan): circles the sound: pOrRate/pOrSync (free Hz or beat division), pOrWidth, pOrShape (Sine/Triangle/
    //  Square/Random), pOrPhase (starting phase), pOrSmooth (smooths square and random), pOrOffset (-100..100, shifts the
    //  centre of the pan). Constant-power. Hooks: angleIn (0..1, the Displacement Plane Omen) adds up to a quarter turn of
    //  phase; widthAdd (0..1, the Many Crowd Omen) widens up to +30%.
    //  Omens: om[0] = Angle (pan position 0..1, left to right), om[1] = Sweep (|movement| 0..1).
    //  Synced: the phase is the clock's beat / the division (so 1/4 at 120 bpm = one left-right-left cycle per 0.5 s).
    struct OrbitInv
    {
        double om[2] {};
        double angleIn = 0.0, widthAdd = 0.0;

        sk::Rng rng;
        double sr = 48000.0, u = 0.0, inc = 0.0, widthE = 0.7, offset = 0.0, phase0 = 0.0, mix = 1.0, smC = 0.5;
        double held = 0.0, sv = 0.0, pPrev = 0.0, sweepE = 0.0, cycleIdx = -1.0;
        int shape = 0, sync = 0;

        void prepare (double s) { sr = s; seed (1u); reset(); }
        void reset() { u = 0.0; sv = 0.0; pPrev = 0.0; sweepE = 0.0; cycleIdx = -1.0; om[0] = 0.5; om[1] = 0.0; held = 0.0; }
        void seed (uint32_t s) { rng.seed (s ^ 0x0AB17u); }
        void control (const double* e, const Clock& clk = Clock())
        {
            sync = (int) std::lround (e[pOrSync]);
            shape = std::max (0, std::min (3, (int) std::lround (e[pOrShape])));
            const double hz = clk.hz (sync, e[pOrRate]);
            inc = hz / sr;
            if (sync > 0) u = clk.beat / Clock::beatsPer (sync);
            widthE = nrm (e, pOrWidth) * (1.0 + 0.3 * clampd (widthAdd, 0.0, 1.0));
            offset = e[pOrOffset] * 0.01; phase0 = nrm (e, pOrPhase); mix = nrm (e, pOrMix);
            const double tau = 0.0003 + nrm (e, pOrSmooth) * std::min (0.3, 0.15 / std::max (0.05, hz));
            smC = 1.0 - sk::timeCoef (tau, sr);
        }
        inline void process (double& l, double& r)
        {
            u += inc;
            const double ut = u + phase0 + 0.25 * clampd (angleIn, 0.0, 1.0);
            const double ci = std::floor (ut), ph = ut - ci;
            if (ci != cycleIdx) { cycleIdx = ci; held = rng.bip(); }
            double s;
            switch (shape)
            {
                case 0: s = more::sinC (ph); break;
                case 1: s = 2.0 * std::abs (2.0 * more::frac01 (ph + 0.75) - 1.0) - 1.0; break;
                case 2: sv += ((ph < 0.5 ? 1.0 : -1.0) - sv) * smC; s = sv; break;
                default: sv += (held - sv) * smC; s = sv; break;
            }
            const double p = clampd (offset + widthE * s, -1.0, 1.0);
            double gl, gr;
            more::panG (p, gl, gr);
            sweepE += (std::abs (p - pPrev) * sr / 6.0 - sweepE) * 0.002; pPrev = p;
            om[0] = 0.5 + 0.5 * p; om[1] = std::min (1.0, sweepE);
            l = l * (1.0 - mix) + l * gl * mix;
            r = r * (1.0 - mix) + r * gr * mix;
        }
    };

    // Tremor (tremolo): pTrRate/pTrSync, pTrDepth, pTrShape (Sine/Square/Saw/Random), pTrOffset (stereo phase offset, 0..100 = 0..180 deg),
    //  pTrSmooth (smooths edges). pTrUseSeq: pTrSeq is a 16-bit mask, one step per 1/16 note (a quarter of a beat, so the
    //  pattern is one bar of 4 beats): step on = level 1, off = reduced by depth (the offset moves the right channel along the
    //  pattern, 0..100 = 0..8 steps). Hook: phaseIn (0..1, the Orbit Angle Omen) shifts the LFO phase by up to one cycle.
    //  Omens: om[0] = Pulse (the LFO value 0..1), om[1] = Depth (depth in use).
    //  Gain = 1 - depth * (1 - lfo), lfo 1 at the cycle start (so a cycle starts loud).
    struct TremorInv
    {
        double om[2] {};
        double phaseIn = 0.0;

        sk::Rng rng;
        double sr = 48000.0, u = 0.0, inc = 0.0, depth = 0.6, offCyc = 0.0, mix = 1.0, smC = 0.5;
        double held = 1.0, sv[2] {1.0, 1.0}, cycleIdx = -1.0, seqPos = 0.0, seqInc = 0.0;
        int shape = 0, sync = 0, mask = 0;
        bool useSeq = false;

        void prepare (double s) { sr = s; seed (1u); reset(); }
        void reset() { u = 0.0; sv[0] = sv[1] = 1.0; cycleIdx = -1.0; held = 1.0; om[0] = 1.0; om[1] = 0.0; }
        void seed (uint32_t s) { rng.seed (s ^ 0x7E3012u); }
        void control (const double* e, const Clock& clk = Clock())
        {
            sync = (int) std::lround (e[pTrSync]);
            shape = std::max (0, std::min (3, (int) std::lround (e[pTrShape])));
            const double hz = clk.hz (sync, e[pTrRate]);
            inc = hz / sr;
            if (sync > 0) u = clk.beat / Clock::beatsPer (sync);
            depth = nrm (e, pTrDepth); offCyc = nrm (e, pTrOffset) * 0.5; mix = nrm (e, pTrMix);
            useSeq = e[pTrUseSeq] > 0.5; mask = (int) std::lround (clampd (e[pTrSeq], 0.0, 65535.0));
            seqPos = std::fmod (clk.beat * 0.25, 1.0);          // position in the one-bar pattern (0..1), then advanced per sample
            if (seqPos < 0.0) seqPos += 1.0;
            seqInc = clk.bpm / 60.0 / sr * 0.25;
            const double tau = 0.0003 + nrm (e, pTrSmooth) * std::min (0.2, 0.2 / std::max (0.1, hz));
            smC = 1.0 - sk::timeCoef (tau, sr);
        }
        inline double lfo (double ph, int c)
        {
            switch (shape)
            {
                case 0: return 0.5 + 0.5 * more::sinC (ph + 0.25);
                case 1: sv[c] += ((ph < 0.5 ? 1.0 : 0.0) - sv[c]) * smC; return sv[c];
                case 2: sv[c] += ((1.0 - ph) - sv[c]) * smC; return sv[c];
                default: sv[c] += (held - sv[c]) * smC; return sv[c];
            }
        }
        inline void process (double& l, double& r)
        {
            u += inc;
            seqPos += seqInc; if (seqPos >= 1.0) seqPos -= 1.0;
            const double ut = u + clampd (phaseIn, 0.0, 1.0);
            const double ci = std::floor (ut), ph = ut - ci;
            if (ci != cycleIdx) { cycleIdx = ci; held = rng.uni(); }
            double ul, ur;
            if (useSeq)
            {
                const int stepL = (int) (seqPos * 16.0) & 15;
                const int stepR = (int) (more::frac01 (seqPos + offCyc * 0.5) * 16.0) & 15;
                sv[0] += ((((mask >> stepL) & 1) ? 1.0 : 0.0) - sv[0]) * smC;
                sv[1] += ((((mask >> stepR) & 1) ? 1.0 : 0.0) - sv[1]) * smC;
                ul = sv[0]; ur = sv[1];
            }
            else
            {
                ul = lfo (ph, 0);
                ur = offCyc > 0.0 ? lfo (more::frac01 (ph + offCyc), 1) : ul;
            }
            const double gl = 1.0 - depth * (1.0 - ul), gr = 1.0 - depth * (1.0 - ur);
            om[0] = 0.5 * (ul + ur); om[1] = depth;
            l = l * (1.0 - mix) + l * gl * mix;
            r = r * (1.0 - mix) + r * gr * mix;
        }
    };

    // Resonators: eight tuned resonators (sk::Resonator or equivalent) in a key (pRsKey) and scale (pRsScale), spread over
    //  octaves by pRsSpread, detuned by pRsDetune. pRsBody: Bell (inharmonic partial ratios), Chamber (harmonic series, long),
    //  Strings (octaves and fifths, plucked-string damping). pRsRing: decay time, pRsDamp: high-frequency loss. pRsExcite: how
    //  strongly hits in the input excite them (an envelope jump injects an impulse). Hook: exciteIn (0..1, the Clang Ring Omen)
    //  injects excitation. Must be stable at maximum Ring.
    //  Omens: om[0] = Ring (resonator energy), om[1] = Glow (a slow average of it).
    //  Built from 8 notes x (the note + two body partials) two-pole resonators (r < 1 always: decay at most 8 s). The input also
    //  feeds them continuously at unit white-noise gain; hits inject impulses on top.
    struct ResonInv
    {
        double om[2] {};
        double exciteIn = 0.0;

        static constexpr int NN = 8, NM = 3, NR = NN * NM;
        struct Mode { double c1 = 0, c2 = 0, y1 = 0, y2 = 0, bIn = 0, bImp = 0, og = 0; };
        std::array<Mode, NR> md;
        double pl[NN] {}, pr[NN] {}, rnd[NN] {};
        sk::Rng rng;
        sk::Env fast, slow;
        double sr = 48000.0, holdoff = 0.0, excite = 0.5, mix = 0.4, feed = 0.35, envW = 0.0, glow = 0.0;
        double cache[8] { -1, -1, -1, -1, -1, -1, -1, -1 };
        bool dirty = true;

        static constexpr double kScales[6][NN] = {
            { 0, 2, 3, 5, 7, 8, 10, 12 }, { 0, 2, 4, 5, 7, 9, 11, 12 }, { 0, 2, 3, 5, 7, 9, 10, 12 },
            { 0, 7, 12, 14, 19, 21, 24, 26 }, { 0, 2, 4, 6, 8, 10, 12, 14 }, { 0, 1, 2, 3, 4, 5, 6, 7 } };

        void prepare (double s)
        {
            sr = s; fast.set (s, 0.001, 0.05); slow.set (s, 0.02, 0.4);
            seed (1u); reset();
        }
        void seed (uint32_t s)
        {
            rng.seed (s ^ 0x4E50u);
            for (auto& x : rnd) x = rng.bip();
            for (int i = 0; i < NN; ++i)
            {
                const double side = (i & 1) ? 1.0 : -1.0, p = side * (0.2 + 0.7 * (double) (i / 2) / 3.0);
                pl[i] = std::cos ((p + 1.0) * sk::pi * 0.25); pr[i] = std::sin ((p + 1.0) * sk::pi * 0.25);
            }
            dirty = true; for (auto& c : cache) c = -1.0;
        }
        void reset()
        {
            for (auto& m : md) m.y1 = m.y2 = 0.0;
            fast.v = slow.v = 0.0; holdoff = 0.0; envW = glow = 0.0; om[0] = om[1] = 0.0;
        }
        void control (const double* e, const Clock& clk = Clock())
        {
            (void) clk;
            excite = nrm (e, pRsExcite); mix = nrm (e, pRsMix);
            feed = 0.35 + 1.0 * clampd (exciteIn, 0.0, 1.0);
            const double key = e[pRsKey], sc = e[pRsScale], body = e[pRsBody], ring = e[pRsRing], damp = e[pRsDamp], spr = e[pRsSpread], det = e[pRsDetune];
            const double now[8] = { key, sc, body, ring, damp, spr, det, sr };
            bool same = true;
            for (int i = 0; i < 8; ++i) if (now[i] != cache[i]) same = false;
            if (same) return;
            for (int i = 0; i < 8; ++i) cache[i] = now[i];

            const int sci = std::max (0, std::min (5, (int) std::lround (sc))), bi = std::max (0, std::min (2, (int) std::lround (body)));
            static const double ratios[3][2] = { { 2.76, 5.40 }, { 2.0, 3.0 }, { 2.0, 3.0 } };          // Bell, Chamber, Strings
            static const double gains[3][2]  = { { 0.55, 0.30 }, { 0.50, 0.35 }, { 0.45, 0.30 } };
            static const double dscale[3][2] = { { 0.55, 0.30 }, { 0.90, 0.75 }, { 0.45, 0.25 } };       // partial decay relative to the note's
            const double ringS = 0.1 * std::pow (80.0, nrm (e, pRsRing)) * (bi == 1 ? 1.5 : 1.0);          // 0.1 s .. 8 s (Chamber up to 12 s)
            const double dampN = nrm (e, pRsDamp), spreadN = nrm (e, pRsSpread), detN = nrm (e, pRsDetune);
            const double base = 48.0 + std::max (0.0, std::min (11.0, key));
            for (int i = 0; i < NN; ++i)
            {
                const int oct = (int) std::floor (spreadN * 3.0 * i / 7.0 + 1e-4);
                double note = base + kScales[sci][i] + 12.0 * oct + rnd[i] * detN * 0.25;   // detune in semitones: up to +-25 cents at 100 %
                while (note > 100.0) note -= 12.0;
                const double f0 = more::noteHz (note);
                for (int j = 0; j < NM; ++j)
                {
                    auto& m = md[(size_t) (i * NM + j)];
                    const double f = std::min (f0 * (j == 0 ? 1.0 : ratios[bi][j - 1]), 0.45 * sr);
                    // high-frequency loss: shorter decay for higher modes (strings lose their highs fastest)
                    const double loss = 1.0 / (1.0 + dampN * (bi == 2 ? 10.0 : 6.0) * f / 2000.0);
                    const double dec = std::max (0.03, ringS * (j == 0 ? 1.0 : dscale[bi][j - 1]) * loss);
                    const double rr = std::exp (-6.9078 / (dec * sr)), w = sk::twoPi * f / sr;
                    m.c1 = 2.0 * rr * std::cos (w); m.c2 = -rr * rr;
                    const double sw = std::sin (w);
                    m.bIn = sw * std::sqrt (2.0 * (1.0 - rr * rr));         // unit-variance output for unit white noise in
                    m.bImp = sw;                                            // a unit impulse rings at about 1
                    m.og = (j == 0 ? 1.0 : gains[bi][j - 1]) * 0.35;
                }
            }
        }
        inline void process (double& l, double& r)
        {
            const double m = 0.5 * (l + r);
            const double f = fast.process (m), sl = slow.process (m);
            holdoff -= 1.0;
            double imp = 0.0;
            if (holdoff <= 0.0 && f > 0.004 && f > sl * 1.5)
            {
                holdoff = 0.03 * sr;
                imp = excite * (1.0 + clampd (exciteIn, 0.0, 1.0)) * std::min (1.0, (f - sl) * 6.0) * 0.5;
            }
            double wl = 0.0, wr = 0.0;
            const double xin = m * feed;
            for (int i = 0; i < NN; ++i)
            {
                double acc = 0.0;
                for (int j = 0; j < NM; ++j)
                {
                    auto& k = md[(size_t) (i * NM + j)];
                    double y = k.bIn * xin + k.bImp * imp + k.c1 * k.y1 + k.c2 * k.y2;
                    if (std::abs (y) < 1.0e-25) y = 0.0;
                    k.y2 = k.y1; k.y1 = y;
                    acc += y * k.og;
                }
                wl += acc * pl[i]; wr += acc * pr[i];
            }
            wl = std::tanh (wl * 1.4); wr = std::tanh (wr * 1.4);
            envW += ((std::abs (wl) + std::abs (wr)) - envW) * 0.0008;
            glow += (envW - glow) * 0.0002;
            om[0] = std::min (1.0, envW * 2.0); om[1] = std::min (1.0, glow * 2.0);
            l = l * (1.0 - mix) + wl * mix;
            r = r * (1.0 - mix) + wr * mix;
        }
    };

    // Gate: pGtThresh dB, pGtHold ms, pGtRelease ms, pGtRange dB (how far it closes), pGtLook (0..100 = 0..2 ms look-ahead, the dry
    //  path is delayed by the same amount so only Gate has this latency: lookSamples() says how many samples, set in control()
    //  from pGtLook only), pGtFilter (high-pass on the detector, Hz), pGtFlip (duck instead of gate: opens when quiet). Detector
    //  linking: pLink on = the larger of left and right. Hook: threshAdd dB (0..12, from the Suppression Weight Omen) raises the
    //  threshold so it closes harder.
    //  Omens: om[0] = Open (gate opening 0..1), om[1] = Chatter (how often it opened and closed recently, 0..1).
    //  Opening takes ~0.3 ms, so with the full 2 ms look-ahead the gain is up before the delayed transient arrives.
    struct GateInv
    {
        double om[2] {};
        double threshAdd = 0.0;

        struct Ch { double lvl = 0.0, o = 0.0, holdLeft = 0.0; bool open = false; };
        sk::Ring dl, dr;
        sk::Biquad hpL, hpR;
        Ch c[2];
        double sr = 48000.0, thr = 0.01, lnFloor = 0.0, holdS = 0.0, attC = 0.9, relC = 0.999, detRel = 0.99, mix = 1.0, chatter = 0.0, chatC = 0.99995;
        double lastHz = -1.0;
        int lookN = 0;
        bool flip = false, link = true;

        void prepare (double s) { sr = s; dl.init (512); dr.init (512); attC = sk::timeCoef (0.0003, s); detRel = sk::timeCoef (0.004, s); chatC = sk::timeCoef (1.5, s); reset(); }
        void reset()
        {
            dl.clear(); dr.clear(); hpL.reset(); hpR.reset(); c[0] = Ch(); c[1] = Ch(); chatter = 0.0; om[0] = om[1] = 0.0; lastHz = -1.0;
        }
        void seed (uint32_t) {}
        void control (const double* e, const Clock& clk = Clock())
        {
            (void) clk;
            thr = dbToLin (e[pGtThresh] + clampd (threshAdd, 0.0, 12.0));
            lnFloor = e[pGtRange] * 0.11512925465;
            holdS = e[pGtHold] * 0.001 * sr;
            relC = sk::timeCoef (e[pGtRelease] * 0.001 / 3.0, sr);
            mix = nrm (e, pGtMix); flip = e[pGtFlip] > 0.5; link = e[pLink] > 0.5;
            lookN = (int) std::lround (nrm (e, pGtLook) * 0.002 * sr);
            const double hz = e[pGtFilter];
            if (hz != lastHz)
            {
                lastHz = hz;
                hpL.highpass (sr, hz, 0.7071);
                hpR.b0 = hpL.b0; hpR.b1 = hpL.b1; hpR.b2 = hpL.b2; hpR.a1 = hpL.a1; hpR.a2 = hpL.a2;
            }
        }
        int lookSamples() const { return lookN; }
        int maxLookSamples() const { return (int) std::lround (0.002 * sr); }
        inline void step (Ch& s, double a)
        {
            s.lvl = std::max (a, s.lvl * detRel);
            const bool was = s.open;
            if (s.lvl > thr) { s.open = true; s.holdLeft = holdS; }
            else if (s.lvl < thr * 0.7)
            {
                if (s.holdLeft > 0.0) s.holdLeft -= 1.0;
                else s.open = false;
            }
            if (s.open != was) chatter = std::min (8.0, chatter + 1.0);
            const double tgt = (s.open != flip) ? 1.0 : 0.0;           // flip: open when quiet
            s.o += (tgt - s.o) * (s.open ? 1.0 - attC : 1.0 - relC);
        }
        inline void process (double& l, double& r)
        {
            const double al = std::abs (hpL.process (l)), ar = std::abs (hpR.process (r));
            double dL = l, dR = r;
            if (lookN > 0)
            {
                dl.push (l); dr.push (r);
                dL = dl.readInt (lookN); dR = dr.readInt (lookN);
            }
            double ol, orr;
            if (link) { step (c[0], std::max (al, ar)); c[1] = c[0]; ol = orr = c[0].o; }
            else { step (c[0], al); step (c[1], ar); ol = c[0].o; orr = c[1].o; }
            chatter *= chatC;
            const double gl = ol >= 1.0 ? 1.0 : std::exp (lnFloor * (1.0 - ol)), gr = orr >= 1.0 ? 1.0 : std::exp (lnFloor * (1.0 - orr));
            l = dL * (1.0 - mix) + dL * gl * mix;
            r = dR * (1.0 - mix) + dR * gr * mix;
            om[0] = 0.5 * (ol + orr); om[1] = std::min (1.0, chatter * 0.2);
        }
    };
}
