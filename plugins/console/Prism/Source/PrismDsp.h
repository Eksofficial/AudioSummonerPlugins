#pragma once

// Prism 3.0 DSP (plain C++, no JUCE): one network of up to eight echoes.
//
//   Parallel / Ping Pong - one stereo tape. Echo k is read from it at its place in the pattern (echoPos x Time). What goes back into the tape
//                          is the read at Time (the whole pattern), times Feedback; Ping Pong swaps its sides. So the echoes move as one.
//   Cascade / Adrift     - a chain of eight short tapes: each echo is the sound after that stage, and feeds the next, so pitch and reverse add
//                          up along the way. The last feeds the first, times Feedback. Adrift also crosses the sides and wanders in time.
//   Colour               - one effect in the loop, on what is written to the (first) tape, so every repeat gets it once more. Never more than
//                          unity gain for quiet sound (the loop cannot run away); what a driven colour takes off is given back on the output.
//   Pitch                - EchoReader: one read head that runs faster or slower and, when it gets to the end of its window, jumps to where the
//                          waveform lines up and crossfades. A steady tone comes out at the exact pitch.
//   Freeze               - nothing new goes in; the last Time of the tape is copied round (a beat repeat whose length follows Time).
// Latency is the output limiter's (1.5 ms). No allocation in process().

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkPlace.h"
#include "SkSpectrum.h"
#include "PrismParams.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace prm
{
    // a stereo ring that can be emptied without writing over it (reads further back than what is new give silence)
    struct Tape
    {
        sk::Ring l, r; int fresh = kAll;
        static constexpr int kAll = 1 << 30;
        void init (int len) { l.init (len); r.init (len); fresh = kAll; }
        void clear() { l.clear(); r.clear(); fresh = kAll; }
        void empty() { for (int i = 0; i < 4; ++i) { l.push (0.0); r.push (0.0); } fresh = 0; }
        void push (double a, double b) { l.push (a); r.push (b); if (fresh < kAll && ++fresh >= l.size) fresh = kAll; }
        inline bool has (double d) const { return d < (double) fresh + 1.0; }
        inline void read (double d, double& a, double& b) const
        {
            if (! has (d)) { a = b = 0.0; return; }
            a = l.readCubic (d); b = r.readCubic (d);
        }
        inline double mono (int d) const { return d <= fresh ? l.readInt (d) + r.readInt (d) : 0.0; }
        double maxDelay() const { return (double) l.size - 8.0; }
    };

    // Reads a tape `base` samples back at another speed (and, as a blend, backwards). advance() moves the heads once a sample; at() may then be
    // asked for more than one base (a time crossfade).
    struct EchoReader
    {
        double off = 0.0, off2 = 0.0, x = 1.0, xInc = 0.0, gph = 0.0, rev = 0.0, gLen = 1000.0, ratio = 1.0, aN = 1.0, aR = 0.0, W = 960.0;

        void reset() { off = off2 = 0.0; x = 1.0; gph = 0.0; }
        void advance (const Tape& t, double base, double newRatio, double newRev, double grain, double sr, int srMul)
        {
            ratio = newRatio;
            if (std::abs (newRev - rev) > 1.0e-9) { rev = newRev; aN = std::cos (rev * 1.5707963267948966); aR = std::sin (rev * 1.5707963267948966); }
            if (rev > 0.001)
            {
                gLen = std::max (32.0, std::min (grain, 2.0 * (std::min (base, t.maxDelay() - base) - 6.0) / (1.0 + ratio)));
                gph += 1.0 / gLen; if (gph >= 1.0) gph -= std::floor (gph);
            }
            if (ratio == 1.0)
            {
                if (off != 0.0) off = std::abs (off) <= 0.5 ? 0.0 : off - std::copysign (0.5, off);   // back to the exact read
                x = 1.0; return;
            }
            W = std::max (64.0, std::min (0.040 * sr, 0.9 * base));
            const double d = ratio - 1.0;
            off -= d;
            if (x < 1.0) { off2 -= d; x += xInc; if (x >= 1.0) { x = 1.0; off = off2; } }
            else if ((d > 0.0 && off <= -0.5 * W) || (d < 0.0 && off >= 0.5 * W))
            {
                off2 = splice (t, base, off + (d > 0.0 ? W : -W), sr, srMul);
                const double len = std::max (32.0, std::min (0.008 * sr, 0.2 * W / std::max (0.25, std::abs (d))));
                x = 0.0; xInc = 1.0 / len;
            }
        }
        inline void at (const Tape& t, double base, double& a, double& b) const
        {
            if (rev <= 0.001) { pitched (t, base, a, b); return; }
            double fa = 0.0, fb = 0.0;
            if (rev < 0.999) pitched (t, base, fa, fb);
            const double sweep = (1.0 + ratio) * gLen;
            double ph2 = gph + 0.5; if (ph2 >= 1.0) ph2 -= 1.0;
            double a1, b1, a2, b2;
            t.read (base + sweep * (gph - 0.5), a1, b1);
            t.read (base + sweep * (ph2 - 0.5), a2, b2);
            const double w1 = sk::hann01 (gph), w2 = sk::hann01 (ph2);
            a = aN * fa + aR * (w1 * a1 + w2 * a2); b = aN * fb + aR * (w1 * b1 + w2 * b2);
        }
    private:
        inline void pitched (const Tape& t, double base, double& a, double& b) const
        {
            t.read (std::max (2.0, base + off), a, b);
            if (x < 1.0)
            {
                double c, d; t.read (std::max (2.0, base + off2), c, d);
                const double w = 0.5 - 0.5 * std::cos (x * 3.141592653589793);
                a += w * (c - a); b += w * (d - b);
            }
        }
        // the lag near `want` where the tape looks most like what the head is on now
        double splice (const Tape& t, double base, double want, double sr, int srMul) const
        {
            const int sp = 4 * srMul, N = 96;
            const int now = (int) std::lround (std::max (2.0, base + off));
            const int c0 = (int) std::lround (base + want), S = (int) std::min (0.012 * sr, 0.45 * W);
            auto score = [&] (int cand)
            {
                double ab = 0.0, bb = 1.0e-9;
                for (int k = 0; k < N; ++k)
                {
                    const double p = t.mono (now + k * sp), q = t.mono (cand + k * sp);
                    ab += p * q; bb += q * q;
                }
                return ab / std::sqrt (bb);
            };
            int best = std::max (2, c0); double bs = score (best);
            for (int lag = -S; lag <= S; lag += sp)
            {
                const int c = c0 + lag; if (c < 2) continue;
                const double s = score (c);
                if (s > bs) { bs = s; best = c; }
            }
            const int mid = best;
            for (int c = std::max (2, mid - sp + 1); c < mid + sp; ++c) { const double s = score (c); if (s > bs) { bs = s; best = c; } }
            // the fraction of the lag that the rounding of `now` lost
            return (double) best - base + ((base + off) - (double) now);
        }
    };

    // the one colour of the loop, stereo
    struct ColourFx
    {
        int type = 0, srMul = 1; double depth = 0.0, g = 1.0, make = 1.0, q = 32768.0, hold = 1.0, ph = 0.0, h[2] = {};
        sk::Biquad f[2][2]; sk::Biquad bp[2][4];
        void reset() { for (auto& c : f) for (auto& b : c) b.reset(); for (auto& c : bp) for (auto& b : c) b.reset(); ph = 0.0; h[0] = h[1] = 0.0; }
        void set (int newType, double d, double sr)
        {
            type = newType; depth = d; make = 1.0;
            if (type == cDark) for (int c = 0; c < 2; ++c) { const double hz = std::min (0.45 * sr, 20000.0 * std::pow (0.02, d)); f[c][0].lowpass (sr, hz, 0.7071); f[c][1].lowpass (sr, hz, 0.7071); }
            else if (type == cThin) for (int c = 0; c < 2; ++c) { const double hz = 20.0 * std::pow (150.0, d); f[c][0].highpass (sr, hz, 0.7071); f[c][1].highpass (sr, hz, 0.7071); }
            else if (type == cCrush) { q = std::pow (2.0, 15.0 - 12.0 * d); hold = 1.0 + 11.0 * d * d; }
            else if (type == cWarm) { g = 1.0 + 5.0 * d; make = std::pow (g, 0.4); }
            else if (type == cFold) { g = 1.0 + 4.0 * d; make = std::sqrt (std::max (1.0, g * 1.5707963 * d + (1.0 - d))); }
            else if (type == cDistort) { g = 1.0 + 24.0 * d * d; make = std::pow (g, 0.65); }
            else
            {
                static constexpr double hz[4][4] = { { 420, 1130, 1970, 3100 }, { 730, 1870, 3460, 5900 }, { 190, 430, 910, 1600 }, { 2100, 3800, 6100, 9200 } };
                static constexpr double qq[4] = { 8.0, 30.0, 10.0, 40.0 };
                const int s = std::max (0, std::min (3, type - cStone));
                for (int c = 0; c < 2; ++c) for (int k = 0; k < 4; ++k) bp[c][k].bandpass (sr, std::min (0.45 * sr, hz[s][k] * (c ? 1.011 : 1.0)), qq[s]);
                make = 1.0 + 1.5 * d;
            }
        }
        inline void process (double& l, double& r)
        {
            if (depth < 0.004) return;
            double* v[2] = { &l, &r };
            if (type == cCrush)
            {
                ph += 1.0 / (hold * srMul);
                const bool take = ph >= 1.0; if (take) ph -= std::floor (ph);
                for (int c = 0; c < 2; ++c) { if (take || hold * srMul <= 1.0) h[c] = *v[c]; *v[c] = std::trunc (h[c] * q) / q; }   // toward 0, so a quiet echo dies
                return;
            }
            for (int c = 0; c < 2; ++c)
            {
                double x = *v[c];
                switch (type)
                {
                    case cDark: case cThin: x = f[c][1].process (f[c][0].process (x)); break;
                    case cWarm: x = std::tanh (x * g) / g; break;
                    case cFold: { const double k = g * 1.5707963267948966; const double y = std::sin (x * k) / k; x += std::min (1.0, depth * 8.0) * (y - x); break; }
                    case cDistort: x = std::max (-1.0, std::min (1.0, x * g)) / g; break;
                    default:
                    {
                        const double y = 0.4 * bp[c][0].process (x) + 0.3 * bp[c][1].process (x) + 0.2 * bp[c][2].process (x) + 0.1 * bp[c][3].process (x);
                        x += depth * (y - x); break;
                    }
                }
                *v[c] = x;
            }
        }
    };

    class Dsp
    {
    public:
        struct View
        {
            float inLevel = 0, wetLevel = 0, duckGain = 1, loopMs = 500;
            std::array<float, kEchoes> echoMs {}, echoLevel {}, echoAngle {};
            int echoes = 4, routing = 0, mode = 0, hits = 0, slots = 2;
            bool frozen = false;
            std::array<float, sk::SpecAnalyser::kCols> spec {};
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            srMul = (int) std::max (1.0, std::round (sr / 48000.0));
            tape.init ((int) (5.6 * sr));
            chain[0].init ((int) (5.0 * sr));
            for (int i = 1; i < kEchoes; ++i) chain[(size_t) i].init ((int) (2.7 * sr));
            limiter.prepare (sr); wetSpec.prepare (sr);
            fast.set (sr, 0.003, 0.12); slowEnv.set (sr, 0.004, 0.25);
            cOut = sk::timeCoef (0.010, sr); gK = 1.0 - sk::timeCoef (0.015, sr); xfStep = 1.0 / (0.09 * sr);
            col.srMul = srMul;
            for (int i = 0; i < kNumParams; ++i) pv[(size_t) i] = kParams[i].def;
            last.fill (-1.0e9f);
            reset();
        }

        void reset()
        {
            tape.clear(); for (auto& c : chain) c.clear();
            for (auto& e : ec) e = Echo();
            loopRead.reset(); col.reset();
            dc[0] = dc[1] = 0.0; dcIn[0] = dcIn[1] = 0.0; aa[0].reset(); aa[1].reset();
            limiter.reset(); wetSpec.reset();
            fast.v = slowEnv.v = 0.0; duckSm = 1.0; duckF.reset(); duckF2.reset();
            lfo = 0.0; wetEnv = inEnv = 0.0; hits = hitHold = 0;
            ctl = 0; clk = 0; rng.seed (0x50524953u);
            loopD = loopFrom = loopTo = 0.0; loopXf = 1.0;
            tailGain = 1.0; tailFading = false; cutting = false; frzAge = 0.0; frozenWas = false; frzOut = false;
            routeGain = 1.0; ran = false; primed = false; dirty = true; purgeWas = pv[pPurge] > 0.5f;
        }

        int getLatencySamples() const { return limiter.latency(); }
        int maxLatencySamples() const { return getLatencySamples(); }
        void setOutput (sk::OutMode, double) {}
        void regenerate (unsigned int) {}
        void command (int) {}
        void setTransport (double bpm, double, bool playing)
        {
            if (bpm >= 1.0 && bpm <= 2000.0 && bpm != hostBpm) { hostBpm = bpm; dirty = true; }
            const int tail = (int) std::lround (pv[pTail]);
            if (wasPlaying && ! playing && tail == 1) cutting = true;
            if (wasPlaying && ! playing && tail == 2) tailFading = true;
            if (playing) endFade();
            wasPlaying = playing;
        }

        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i) if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;
            dirty = false;
            for (int i = 0; i < kNumParams; ++i) pv[(size_t) i] = v[i];
            mode = std::clamp ((int) std::lround (v[pMode]), 0, 3);
            routeT = std::clamp ((int) std::lround (v[pRouting]), 0, 3);
            n = std::clamp ((int) std::lround (v[pEchoes]), 1, kEchoes);
            frozen = v[pFreeze] > 0.5f;
            if (frozen && ! frozenWas) { frzAge = 0.0; frzOut = false; }
            if (! frozen) frzOut = false;
            frozenWas = frozen;
            const bool purge = v[pPurge] > 0.5f;
            if (purge && ! purgeWas) cutting = true;
            purgeWas = purge;
            if ((int) std::lround (v[pTail]) != 2 && tailFading) endFade();
            duck = v[pDuck] * 0.01;
            duckKey = std::clamp ((int) std::lround (v[pDuckKey]), 0, 3); duckSens = sk::dbToLin (v[pDuckSens]);
            if (duckKey == 1) duckF.lowpass (sr, 200.0, 0.7071); else if (duckKey == 2) { duckF.highpass (sr, 250.0, 0.7071); duckF2.lowpass (sr, 3500.0, 0.7071); } else if (duckKey == 3) duckF.highpass (sr, 3500.0, 0.7071);
            duckAtk = 1.0 - std::exp (-1.0 / (std::max (1.0, (double) v[pDuckAtk]) * 0.001 * sr));
            duckRel = 1.0 - std::exp (-1.0 / (std::max (5.0, (double) v[pDuckRel]) * 0.001 * sr));
            const double m = v[pMix] * 0.01;
            dryG = std::min (1.0, 2.0 * (1.0 - m)); wetG = std::min (1.0, 2.0 * m);
            tOut = sk::dbToLin (v[pOutput]);
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));
            rearT = sk::dbToLin (v[pRearLvl]);
            glideK = 1.0 - std::exp (-1.0 / (std::max (0.1, (double) v[pGlide]) * sr * 0.22));
            colourT = std::clamp ((int) std::lround (v[pColour]), 0, (int) kColours - 1);
            const float fbv = v[pFeedback];
            fbT = fbv * 0.0098 + (fbv >= 99.5f ? 0.02 : 0.0);
            if (! ran)
            {
                route = routeT; dryS = dryG; wetS = wetG; outG = tOut; rearS = rearT; fbS = fbT; depthS = v[pDepth] * 0.01; colourNow = colourT;
                col.set (colourNow, depthS, sr);
            }
            ctl = 0;
        }

        inline void process (double inL, double inR, double* out) { const double i2[2] = { inL, inR }; processMulti (i2, 2, out); }

        void processMulti (const double* inRaw, int numIn, double* out)
        {
            const int ns = numIn >= 8 ? 8 : (numIn >= 6 ? 6 : 2);
            double in[8] = {};
            for (int c = 0; c < ns; ++c) { const double x = inRaw[numIn == 1 ? 0 : c]; in[c] = std::isfinite (x) ? x : 0.0; }
            if (ns != slots) { slots = ns; ctl = 0; for (auto& e : ec) e.snap = true; }
            if (ctl <= 0) { control(); ctl = 32; }
            --ctl; ++clk;
            const double inL = in[0], inR = in[1], inMono = 0.5 * (inL + inR);

            if (frozen && pv[pFrzBars] >= 0.5f) { frzAge += 1.0 / sr; if (frzAge > pv[pFrzBars] * 240.0 / hostBpm) frzOut = true; }
            const bool frz = frozen && ! frzOut;
            gin += ((frz ? 0.0 : 1.0) - gin) * gK;

            // a new routing: the echoes fade out, the tapes are emptied, they fade in again
            if (route != routeT)
            {
                routeGain -= 1.0 / (0.02 * sr);
                if (routeGain <= 0.0) { routeGain = 0.0; route = routeT; emptyTapes(); ctl = 0; }
            }
            else if (routeGain < 1.0) routeGain = std::min (1.0, routeGain + 1.0 / (0.02 * sr));
            const bool serial = route >= rCascade;

            fbS += (fbT - fbS) * gK;
            const double fb = frz ? 1.0 : fbS;
            lfo += pv[pWobRate] / sr;
            const double wobAmt = pv[pWobble] * 0.01 * 0.0016 * sr;

            // the pattern length (the loop of the one tape, and the piece Freeze repeats)
            if (mode == mDoppler) { loopD += (loopTo - loopD) * glideK; loopFrom = loopTo; loopXf = 1.0; }
            else
            {
                if (loopXf >= 1.0 && std::abs (loopTo - loopD) > 0.5) { loopFrom = loopD; loopD = loopTo; loopXf = 0.0; }
                if (loopXf < 1.0) loopXf = std::min (1.0, loopXf + xfStep);
            }

            double wet[8] = {};                                          // the speakers
            double pass[kEchoes][2] = {};                                // Cascade / Adrift: what each stage hands on
            const bool shimmer = mode >= mShimmer && ! frz;
            const double loopRatio = shimmer ? std::pow (2.0, (mode == mShimmer ? 1.0 : -1.0) * pv[pInterval] / 12.0) : 1.0;

            for (int i = 0; i < kEchoes; ++i)
            {
                Echo& e = ec[(size_t) i];
                e.g += (e.gT - e.g) * gK;
                const bool heard = i < n || e.g > 1.0e-5;
                if (! heard) { e.lvl = 0.0; e.on = false; continue; }
                if (mode == mDoppler) { e.d += (e.dT - e.d) * glideK; e.xf = 1.0; }
                else
                {
                    if (e.xf >= 1.0)
                    {
                        const double diff = e.dT - e.d;
                        if (std::abs (diff) > 0.0015 * sr) { e.dFrom = e.d; e.d = e.dT; e.xf = 0.0; }
                        else e.d += diff * gK;
                    }
                    if (e.xf < 1.0) e.xf = std::min (1.0, e.xf + xfStep);
                }
                double wob = 0.0;
                if (wobAmt > 0.0) wob = wobAmt * (std::sin (6.2831853 * 0.63 * lfo + i * 1.9) + 0.55 * std::sin (6.2831853 * 1.71 * lfo + 1.3 + i) + 0.3 * std::sin (6.2831853 * 3.1 * lfo + 0.4 * i));
                const Tape& t = serial ? chain[(size_t) i] : tape;
                const double base = clampD (e.d + wob, t);
                const double rev = std::max (0.0, std::min (1.0, pv[pReverse] * 0.01 * n - i));
                e.revS += (rev - e.revS) * gK; if (std::abs (rev - e.revS) < 1.0e-4) e.revS = rev;
                e.rd.advance (t, base, e.ratio, e.revS, pv[pGrain] * 0.001 * sr, sr, srMul);
                double a, b; e.rd.at (t, base, a, b);
                if (e.xf < 1.0)
                {
                    double c, d; e.rd.at (t, clampD (e.dFrom + wob, t), c, d);
                    const double s = std::sin (e.xf * 1.5707963267948966), k = std::cos (e.xf * 1.5707963267948966);
                    a = k * c + s * a; b = k * d + s * b;
                }
                if (serial)
                {
                    if (frz) t.read (base, pass[i][0], pass[i][1]); else { pass[i][0] = a; pass[i][1] = b; }
                }
                if (e.filt != 0) { a = e.f[0].process (a); b = e.f[1].process (b); }
                e.lvl = std::max ((std::abs (a) + std::abs (b)) * e.g, e.lvl * 0.9995);
                a *= e.g; b *= e.g;
                if (ns <= 2)
                {
                    wet[0] += a * e.balL; wet[1] += b * e.balR;
                }
                else
                    for (int c = 0; c < ns; ++c)
                    {
                        e.gA[c] += (e.tA[c] - e.gA[c]) * 0.01; e.gB[c] += (e.tB[c] - e.gB[c]) * 0.01;
                        wet[c] += (a * e.gA[c] + b * e.gB[c]) * (c >= 4 ? rearS : 1.0);
                    }
            }

            // what goes round again, and into the tapes
            double retL = 0.0, retR = 0.0;
            if (! serial)
            {
                const double base = clampD (loopD, tape);
                if (shimmer)
                {
                    loopRead.advance (tape, base, loopRatio, 0.0, 0.0, sr, srMul);
                    loopRead.at (tape, base, retL, retR);
                    if (loopXf < 1.0) { double c, d; loopRead.at (tape, clampD (loopFrom, tape), c, d); retL = c + loopXf * (retL - c); retR = d + loopXf * (retR - d); }
                }
                else
                {
                    tape.read (base, retL, retR);
                    if (loopXf < 1.0) { double c, d; tape.read (clampD (loopFrom, tape), c, d); retL = c + loopXf * (retL - c); retR = d + loopXf * (retR - d); }
                }
            }
            else
            {
                const int lastI = n - 1;
                retL = pass[lastI][0]; retR = pass[lastI][1];
                if (shimmer)
                {
                    const Tape& t = chain[(size_t) lastI];
                    const double base = clampD (ec[(size_t) lastI].d, t);
                    loopRead.advance (t, base, ec[(size_t) lastI].ratio * loopRatio, 0.0, 0.0, sr, srMul);
                    loopRead.at (t, base, retL, retR);
                }
            }
            if (shimmer && loopRatio > 1.0) { retL = aa[0].process (retL); retR = aa[1].process (retR); }   // what would fold over is taken off first

            double wl, wr;
            if (frz) { wl = retL; wr = retR; }
            else
            {
                if (route == rPingPong) { wl = inMono * gin + fb * retR; wr = fb * retL; }
                else { wl = inL * gin + fb * retL; wr = inR * gin + fb * retR; }
                col.process (wl, wr);
                double* v[2] = { &wl, &wr };
                for (int k = 0; k < 2; ++k)
                {
                    const double x = *v[k], y = x - dcIn[k] + dcR * dc[k];          // no DC in the loop
                    dcIn[k] = x; dc[k] = std::abs (y) < 1.0e-15 ? 0.0 : y;
                    *v[k] = soft (y);
                }
            }
            if (! serial) tape.push (wl, wr);
            else
                for (int i = 0; i < kEchoes; ++i)
                {
                    if (i == 0) chain[0].push (wl, wr);
                    else if (i < n || ec[(size_t) i].on)
                    {
                        if (route == rAdrift) chain[(size_t) i].push (pass[i - 1][1], pass[i - 1][0]);
                        else chain[(size_t) i].push (pass[i - 1][0], pass[i - 1][1]);
                    }
                }

            // duck, tail, mix
            const double key = duckKey == 0 ? inMono : (duckKey == 2 ? duckF2.process (duckF.process (inMono)) : duckF.process (inMono));
            const double lv = fast.process (key);
            const double dt = 1.0 - duck * std::min (1.0, lv * 7.0 * duckSens);
            duckSm += (dt - duckSm) * (dt < duckSm ? duckAtk : duckRel);
            const double tg = tailGain;
            if (cutting)
            {
                tailGain = std::max (0.0, tailGain - 1.0 / (0.005 * sr));
                if (tailGain <= 0.0) { cutting = false; tailGain = 1.0; emptyTapes(); }
            }
            else if (tailFading) tailGain = std::max (0.0, tailGain - 1.0 / (std::max (0.1, (double) pv[pFade]) * sr));
            else if (tailGain < 1.0) tailGain = std::min (1.0, tailGain + 1.0 / (0.03 * sr));
            dryS += (dryG - dryS) * (1.0 - cOut); wetS += (wetG - wetS) * (1.0 - cOut);
            outG += (tOut - outG) * (1.0 - cOut); rearS += (rearT - rearS) * gK;
            const double wg = wetS * duckSm * tg * routeGain * col.make;
            double io[8];
            for (int c = 0; c < ns; ++c) { wet[c] *= wg; io[c] = (in[c] * dryS + wet[c]) * outG; }
            limiter.process (io, ns);
            for (int c = 0; c < 8; ++c) out[c] = (c < ns && std::isfinite (io[c])) ? io[c] : 0.0;
            for (int i = 8; i < sk::MaxOut; ++i) out[i] = 0.0;
            ran = true;

            wetSpec.push (0.5 * (wet[0] + wet[1]));
            wetEnv = std::max (std::abs (wet[0]) + std::abs (wet[1]), wetEnv * 0.9995);
            inEnv = std::max (std::abs (inMono), inEnv * 0.9995);
            if (hitHold > 0) --hitHold;
            else if (slowEnv.process (inMono) > 0.02 && lv > 0.04) { ++hits; hitHold = (int) (0.18 * sr); }
        }

        void fillView (View& vw) const
        {
            vw.inLevel = (float) std::min (1.0, inEnv * 2.0); vw.wetLevel = (float) std::min (1.0, wetEnv); vw.duckGain = (float) duckSm;
            vw.hits = hits; vw.frozen = frozen && ! frzOut; vw.echoes = n; vw.routing = route; vw.mode = mode; vw.slots = slots;
            vw.loopMs = (float) (patternLen / sr * 1000.0);
            for (int i = 0; i < kEchoes; ++i)
            {
                vw.echoMs[(size_t) i] = (float) (ec[(size_t) i].atSamples / sr * 1000.0);
                vw.echoLevel[(size_t) i] = (float) std::min (1.0, ec[(size_t) i].lvl);
                vw.echoAngle[(size_t) i] = (float) ec[(size_t) i].ang;
            }
            vw.spec = wetSpec.cols();
        }

        // for tests: echo i's place in time, in samples
        double echoSamples (int i) const { return ec[(size_t) i].atSamples; }

    private:
        struct Echo
        {
            EchoReader rd; sk::Biquad f[2]; int filt = 0; float filtAt = 0.0f;
            double d = 0.0, dFrom = 0.0, dT = 0.0, xf = 1.0, g = 0.0, gT = 0.0, ratio = 1.0, revS = 0.0, atSamples = 0.0;
            double drift = 0.0, driftT = 0.0, driftWait = 0.0, path = 0.0, pathT = 0.0, pathWait = 0.0, ang = 0.0, balL = 1.0, balR = 1.0, lvl = 0.0;
            double gA[8] = {}, gB[8] = {}, tA[8] = {}, tB[8] = {};
            bool snap = true, on = false;
        };

        static double soft (double x) { const double a = std::abs (x); return a <= 0.8 ? x : std::copysign (0.8 + 0.2 * std::tanh ((a - 0.8) * 5.0), x); }
        static double clampD (double d, const Tape& t) { return std::max (2.0, std::min (t.maxDelay() - 2.0, d - 1.0)); }   // read before the push: d - 1
        void emptyTapes() { tape.empty(); for (auto& c : chain) c.empty(); for (auto& e : ec) e.rd.reset(); loopRead.reset(); col.reset(); dc[0] = dc[1] = dcIn[0] = dcIn[1] = 0.0; }
        void endFade()
        {
            if (tailFading && tailGain <= 0.0 && ! frozen) { emptyTapes(); tailGain = 1.0; }
            tailFading = false;
        }

        // every 32 samples (and at once after a change): the pattern, the echoes' times, pitches, filters and places
        void control()
        {
            const bool first = ! primed;
            const double step = 32.0 / sr;
            dcR = 1.0 - 62.8 / sr;
            double ms = pv[pSync] > 0.5f ? kDivBeats[std::clamp ((int) std::lround (pv[pDiv]), 0, 8)] * 60000.0 / hostBpm : (double) pv[pTime];
            while (pv[pSync] > 0.5f && ms > 4300.0) ms *= 0.5;
            patternLen = std::max (10.0, std::min (4300.0, ms)) * 0.001 * sr;
            loopTo = patternLen;
            if (first) { loopD = loopFrom = loopTo; loopXf = 1.0; }

            // the colour glides; a new type starts at no depth
            const double want = colourNow == colourT ? pv[pDepth] * 0.01 : 0.0;
            depthS += (want - depthS) * (first ? 1.0 : 0.08);
            if (std::abs (want - depthS) < 0.003) depthS = want;
            if (colourNow != colourT && depthS <= 0.003) { colourNow = colourT; col.reset(); }
            col.set (colourNow, depthS, sr);
            const double shim = mode == mShimmer ? std::pow (2.0, pv[pInterval] / 12.0) : 1.0;
            for (int k = 0; k < 2; ++k) aa[k].lowpass (sr, std::min (0.45 * sr, 0.45 * sr / std::max (1.0, shim)), 0.7071);

            const bool serial = route >= rCascade;
            const double width = pv[pWidth] * 0.01, hum = pv[pHumanize] * 0.01, norm = std::pow ((double) n, -0.35);
            double prev = 0.0;
            for (int i = 0; i < kEchoes; ++i)
            {
                Echo& e = ec[(size_t) i];
                const bool active = i < n;
                const double pos = echoPos (std::min (i, n - 1), n, pv[pPattern] * 0.01, pv[pTime0 + i]);
                double at = std::max (0.005 * sr, pos * patternLen);
                double seg = serial ? std::max (0.005 * sr, at - prev) : at;
                prev = serial ? prev + seg : prev;
                e.atSamples = serial ? prev : at;
                if (! active) { e.gT = 0.0; continue; }              // it keeps its time while it fades out
                // slow wandering: Humanize, and Adrift
                e.driftWait -= step;
                if (e.driftWait <= 0.0) { e.driftWait = 0.3 + rng.uni() * 1.2; e.driftT = rng.bip(); }
                e.drift += (e.driftT - e.drift) * 0.004;
                seg *= 1.0 + e.drift * (0.02 * hum + (route == rAdrift ? 0.07 : 0.0));
                e.dT = seg;
                if (! e.on)
                {
                    if (serial && i > 0 && primed) chain[(size_t) i].empty();
                    e.d = e.dFrom = seg; e.xf = 1.0; e.on = true; e.snap = true; e.rd.reset();
                }
                const double lv = pv[pLevel0 + i] * 0.01;
                e.gT = std::pow (lv, 1.6) * norm;
                if (first) e.g = e.gT;
                const float semi = pv[pPitch0 + i];
                e.ratio = std::abs (semi) < 0.05f ? 1.0 : std::pow (2.0, semi / 12.0);
                const float fl = pv[pFilter0 + i];
                const int ft = fl < -0.5f ? -1 : (fl > 0.5f ? 1 : 0);
                if (ft != 0 && (ft != e.filt || fl != e.filtAt))
                {
                    for (int k = 0; k < 2; ++k)
                    {
                        if (ft < 0) e.f[k].lowpass (sr, std::min (0.45 * sr, 20000.0 * std::pow (2.0, fl * 0.01 * 6.6)), 0.7071);
                        else e.f[k].highpass (sr, 20.0 * std::pow (2.0, fl * 0.01 * 7.6), 0.7071);
                    }
                    e.filtAt = fl;
                }
                if (ft != e.filt && e.filt == 0) { e.f[0].reset(); e.f[1].reset(); }
                e.filt = ft;

                // its place, and the Echo Path
                const double base = pv[pPlace0 + i] * width, per = std::max (0.02, patternLen / sr);
                const int path = std::clamp ((int) std::lround (pv[pPath]), 0, 3);
                double a = base;
                if (path == 1) { e.path = std::fmod (e.path + pv[pStep] * step / per, 360.0); a += e.path; }
                else if (path == 2) { e.path = std::fmod (e.path + step / (2.0 * per), 1.0); a += 0.5 * pv[pStep] * std::sin (6.283185307179586 * e.path + 1.3 * i); }
                else if (path == 3)
                {
                    e.pathWait -= step; if (e.pathWait <= 0.0) { e.pathWait = per; e.pathT = rng.bip() * pv[pStep]; }
                    e.path += (e.pathT - e.path) * 0.02; a += e.path;
                }
                else e.path = 0.0;
                if (route == rAdrift) a += 25.0 * e.drift * width;
                e.ang = sk::Place::wrap (a);
                const double s = std::sin (e.ang * 0.017453292519943295);
                const double amt = route == rPingPong ? 0.3 : 1.0;                  // Ping Pong keeps most of its two sides
                const double bal = std::max (-1.0, std::min (1.0, s * amt));
                const double bl = 1.0 - std::max (0.0, bal), br = 1.0 + std::min (0.0, bal);
                e.balL = e.snap ? bl : e.balL + (bl - e.balL) * 0.1;
                e.balR = e.snap ? br : e.balR + (br - e.balR) * 0.1;
                if (slots > 2)
                {
                    const double off = (route == rPingPong ? 60.0 : 22.0) * width, radius = pv[pDistance] * 0.01;
                    sk::Place::gains (slots, e.ang - off, radius, e.tA); sk::Place::gains (slots, e.ang + off, radius, e.tB);
                    if (e.snap) { std::copy (e.tA, e.tA + 8, e.gA); std::copy (e.tB, e.tB + 8, e.gB); }
                }
                e.snap = false;
            }
            for (int i = n; i < kEchoes; ++i) if (ec[(size_t) i].g < 1.0e-5) ec[(size_t) i].on = false;
            primed = true;
        }

        double sr = 48000.0, hostBpm = 120.0; int srMul = 1;
        Tape tape; std::array<Tape, kEchoes> chain;
        std::array<Echo, kEchoes> ec;
        EchoReader loopRead;
        ColourFx col;
        sk::Limiter limiter; sk::SpecAnalyser wetSpec; sk::Env fast, slowEnv; sk::Biquad duckF, duckF2, aa[2]; sk::Rng rng;
        std::array<float, kNumParams> pv {}, last {};
        int mode = 0, route = 0, routeT = 0, n = 4, slots = 2, duckKey = 0, colourT = 0, colourNow = 0, ctl = 0, hits = 0, hitHold = 0;
        unsigned int clk = 0;
        double patternLen = 24000.0, loopD = 0.0, loopFrom = 0.0, loopTo = 0.0, loopXf = 1.0, xfStep = 0.001, gK = 0.001, glideK = 0.0004, cOut = 0.99;
        double fbS = 0.0, fbT = 0.0, depthS = 0.0, gin = 1.0, routeGain = 1.0, duck = 0.0, duckSm = 1.0, duckSens = 1.0, duckAtk = 0.01, duckRel = 0.001;
        double dryS = 1.0, dryG = 1.0, wetS = 0.7, wetG = 0.7, outG = 1.0, tOut = 1.0, rearS = 1.0, rearT = 1.0, lfo = 0.0, tailGain = 1.0, frzAge = 0.0;
        double wetEnv = 0.0, inEnv = 0.0, dc[2] = {}, dcIn[2] = {}, dcR = 0.999;
        bool frozen = false, frozenWas = false, frzOut = false, wasPlaying = false, tailFading = false, cutting = false, ran = false, primed = false, dirty = true, purgeWas = false;
    };
}
