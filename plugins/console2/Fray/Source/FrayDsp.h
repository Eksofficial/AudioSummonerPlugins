#pragma once

// Fray DSP (plain C++, no JUCE): distortion, saturation and tremolo in one chain.
//
//   in -> [Tremolo] -> split (1 or 3 bands) -> per band: bias, drive (24 modes, 2x oversampled) -> sum -> DC block -> Tone -> Mix -> [Tremolo] -> Output
//
// Drive is kept at about the same level by a number measured when a setting changes (the RMS of the mode at its drive over a sine, matched to the sine).
// Tremolo: 13 modes, free or locked to the tempo, with a phase offset from speaker to speaker (Spread); it can move the drive (Tremolo to Drive),
// and the sound's own level can move the drive too (Follow). The random modes are pure functions of the cycle number and the Seed, so a seed repeats.
// Damage adds drive to every band and random dropouts (a gain dip of 2 to 40 ms; more of them as it rises), the same pattern for the same Seed.
// processMulti: in = 8 slots (L R C LFE Ls Rs Lsr Rsr), numIn = 1, 2, 6 or 8; out = the same slots. The LFE passes untouched unless asked.
// Reported latency 0. The oversampling and band-split filters turn the phase (about 4 samples at 48 kHz below 5 kHz), so the dry side of Mix and Delta, and a clean band
// next to a driven one, go through the same filters: they add up without a comb. At Mix 0 the dry sound is untouched.
// A change of a mode or a switch plays the old and the new chain together for 15 ms (Voice); dials glide over 10 ms. The first setting after a reset is taken at once.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "FrayParams.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace fry
{
    // a stateless hash to 0..1 (for the random tremolo modes)
    inline double hash01 (int64_t n, uint32_t seed)
    {
        uint64_t z = (uint64_t) n * 0x9E3779B97F4A7C15ull + (uint64_t) seed * 0xBF58476D1CE4E5B9ull + 0x94D049BB133111EBull;
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull; z = (z ^ (z >> 27)) * 0x94D049BB133111EBull; z ^= z >> 31;
        return (double) (z >> 11) * (1.0 / 9007199254740992.0);
    }

    // The drive curves. u = the input (-1..1 or more), g = the drive gain, d = the drive 0..1, b = bias.
    inline double shape (int mode, double u, double g, double d)
    {
        const double x = g * u;
        switch (mode)
        {
            case 0:  return std::tanh (x);                                                                       // Tape
            case 1:  return x >= 0.0 ? 1.0 - std::exp (-x) : -0.9 * (1.0 - std::exp (1.3 * x));                  // Tube
            case 2:  return x >= 0.0 ? x / (1.0 + 0.9 * x) : -0.85 * (1.0 - std::exp (0.7 * x));                 // Triode
            case 3:  { const double a = std::abs (x), r = a / std::pow (1.0 + a * a * a * a, 0.25); return x < 0.0 ? -0.9 * r : r; }   // Pentode
            case 4:  return x / std::sqrt (1.0 + x * x);                                                          // Transformer
            case 5:  { const double a = std::log (1.0 + 3.0 * std::abs (x)) / std::log (4.0); return x < 0.0 ? -a : a; }   // Soft Diode
            case 6:  return x >= 0.0 ? 1.0 - std::exp (-3.0 * x) : -0.3 * (1.0 - std::exp (3.0 * x));            // Hard Diode
            case 7:  return std::clamp (x, -1.0, 1.0);                                                            // Hard Clip
            case 8:  { if (x >= 1.0) return 1.0; if (x <= -1.0) return -1.0; return 1.5 * (x - x * x * x / 3.0); }   // Soft Clip
            case 9:  return std::sin (1.5707963267948966 * x);                                                   // Sine Fold
            case 10: { double t = x * 0.25 + 0.25; t -= std::floor (t); return 1.0 - 4.0 * std::abs (t - 0.5); } // Triangle Fold (so that the slope at 0 is 1)
            case 11: return x > 0.0 ? std::tanh (x) : 0.0;                                                        // Half Rectify
            case 12: return std::tanh (std::abs (x));                                                             // Full Rectify
            case 13: return x >= 0.0 ? 0.8 * std::tanh (x / 0.8) : 0.35 * std::tanh (x / 0.35);                  // Rails
            case 14: return std::tanh (4.0 * x + 0.3) - std::tanh (0.3);                                          // Fuzz
            case 15: return 0.6 * std::tanh (3.0 * std::abs (x)) + 0.4 * std::tanh (3.0 * x);                     // Octave Fuzz
            case 16: return std::sin (1.8 * std::tanh (x)) / std::sin (1.8);                                      // Sine Shaper
            case 17: { const double t = std::tanh (x); return 0.6 * t + 0.5 * (2.0 * t * t - 1.0); }              // Chebyshev 2 (even)
            case 18: { const double t = std::tanh (x); return 0.6 * t + 0.4 * (4.0 * t * t * t - 3.0 * t); }      // Chebyshev 3 (odd)
            case 19: { const double t = std::tanh (x), t2 = t * t; return 0.5 * t + 0.25 * (2.0 * t2 - 1.0) + 0.15 * (4.0 * t2 * t - 3.0 * t) + 0.1 * (8.0 * t2 * t2 - 8.0 * t2 + 1.0); }   // Stack
            case 20: { const double q = std::pow (2.0, 10.0 - 8.5 * std::pow (d, 0.7)); return std::round (u * q) / q; }          // Bit Crush (not scaled by g)
            case 21: return u;                                                                                    // Sample Reduce (held outside)
            case 22: { const double t = 0.02 + 0.3 * d, a = std::abs (u) - t; return a <= 0.0 ? 0.0 : (u < 0.0 ? -a : a) / (1.0 - t); }   // Dead Zone
            case 23: { const double v = std::tanh (x), n = 3.0 + 12.0 * (1.0 - d); return 0.7 * std::round (v * n) / n + 0.3 * v; }      // Staircase
            default: return u;
        }
    }

    // a flag the window sets and the audio thread takes; copyable, because the processor copies its engine
    struct Flag { std::atomic<bool> v { false }; Flag() = default; Flag (const Flag&) {} Flag& operator= (const Flag&) { return *this; } };

    class Dsp
    {
    public:
        enum Command { cmdNone = 0 };
        static constexpr int kCurve = 33;
        struct View
        {
            float curve[3][kCurve] = {};        // the transfer curve of each band (-1..1 in)
            float trM[8] = {};                  // the tremolo's level now, per slot (1 = full, 0 = dipped)
            float dropG = 1.0f;                 // the Damage dropout gain
            float sev = 0.0f, hitEnv = 0.0f, extraDrive = 0.0f, trDepthNow = 0.0f, rateMul = 1.0f, outDb = 0.0f;   // Health's severity, the burst now, the drive added, the tremolo depth now
            int trModeNow = 0;
            float inLevel = 0.0f, outLevel = 0.0f;
            float bandLevel[3] = {};            // how hard each band is playing (0..1)
            int bands = 1, slots = 2;
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate > 1.0 ? sampleRate : 48000.0;
            // the followers were set by ear at 48 kHz: the same speed at every rate
            kEnvUp = at48 (0.004); kEnvDn = at48 (0.0003); kSlow = at48 (0.0005); kDropDn = at48 (0.03); kDropUp = at48 (0.012); kBand = at48 (0.0004); kPeak = 1.0 - at48 (0.0003);
            kSlew = 1.0 - std::exp (-1.0 / (0.001 * sr)); kLampUp = 1.0 - std::exp (-1.0 / (0.004 * sr)); kLampDn = 1.0 - std::exp (-1.0 / (0.09 * sr));
            kDuckUp = 1.0 - std::exp (-1.0 / (0.002 * sr)); kDuckSlow = 1.0 - std::exp (-1.0 / (1.5 * sr));
            kDc = 1.0 - std::exp (-6.283185307179586 * 10.0 / sr); kLim = 1000.0 / sr; kOn = 1.0 / (0.004 * sr); kGate = 1.0 / (0.01 * sr);
            nRamp = std::max (1, (int) (0.010 * sr)); nFade = std::max (1, (int) (0.015 * sr));
            static const double q8[4] = { 0.5098, 0.6013, 0.9000, 2.5629 };      // an 8th-order Butterworth, for the oversampling
            proto = Chan();
            for (int i = 0; i < 4; ++i) for (Os* o : { &proto.os[0], &proto.os[1], &proto.os[2], &proto.osN, &proto.osD, &proto.osX }) { o->up[i].lowpass (sr * 2.0, 0.42 * sr, q8[i]); o->dn[i].lowpass (sr * 2.0, 0.42 * sr, q8[i]); }
            proto.hLp.lowpass (sr, 800.0, 0.7071);
            cached = false; reset();
        }
        void reset()
        {
            for (auto& c : V.ch) c = proto;
            V.ph = 0.0; fade = 0; startV = true; pend = true;
            envF = 0.0; dropG = 1.0; dropTarget = 1.0; dropLeft = 0; nextDrop = 0; dropFirst = true; dropRng.seed (seed);
            inPk = outPk = 0.0; sevS = hitE = hitT = slowH = 0.0; hitScale = 1.0; hitOn = false; hitCool = 0; for (auto& b : bandLv) b = 0.0; for (auto& m : lastM) m = 1.0;
            cached = false;
        }
        void regenerate (unsigned int s) { seed = s ? s : 1u; dropRng.seed (seed); cached = false; }
        void setOutput (sk::OutMode, double) {}
        void command (int c) { if (c == 0) firePending.v.store (true); }
        void setTransport (double bpm, double ppq, bool playing) { tBpm = bpm > 1.0 ? bpm : 120.0; tPpq = std::isfinite (ppq) ? ppq : 0.0; tPlaying = playing; tFresh = true; }
        int getLatencySamples() const { return 0; }
        int maxLatencySamples() const { return 0; }

        void setParams (const float* v)
        {
            if (cached && std::memcmp (v, last, sizeof last) == 0) return;
            std::memmove (last, v, sizeof last); cached = true;
            // the switches: a change is taken with a short crossfade (processMulti)
            want.nb = v[pBands] > 0.5f ? 3 : 1;
            for (int b = 0; b < 3; ++b) { want.mode[b] = std::clamp ((int) (v[pMode0 + b] + 0.5f), 0, 23); tgt[sDrv0 + b] = v[pDrv0 + b] * 0.01; }
            want.over = v[pOver] > 0.5f; want.sync = v[pTrSync] > 0.5f; want.note = std::clamp ((int) (v[pTrNote] + 0.5f), 0, 7); want.order = v[pOrder] > 0.5f ? 1 : 0;
            want.lfe = v[pLfe] > 0.5f; want.delta = v[pDelta] > 0.5f; trMode = std::clamp ((int) (v[pTrMode] + 0.5f), 0, 12);
            const uint32_t ns = (uint32_t) std::max (1.0f, v[pSeed]);
            if (ns != seed || ! seeded) { seed = ns; seeded = true; dropRng.seed (seed); }
            want.seed = seed; pend = true;
            // the dials: they glide
            tgt[sTone] = v[pTone] * 0.01; tgt[sMix] = v[pMix] * 0.01; tgt[sOut] = sk::dbToLin (v[pOutput]); tgt[sDmg] = v[pDamage] * 0.01;
            tgt[sDepth] = v[pTrDepth] * 0.01; tgt[sShape] = v[pTrShape] * 0.01; tgt[sSpread] = v[pTrSpread] / 360.0; tgt[sToDrv] = v[pTrToDrv] * 0.01;
            tgt[sX1] = v[pX1]; tgt[sX2] = std::max ((double) v[pX2], tgt[sX1] * 1.5); tgt[sBias] = v[pBias] * 0.01; tgt[sFollow] = v[pFollow] * 0.01;
            tgt[sHDrive] = v[pHDrive] * 0.01; tgt[sHTrem] = v[pHTrem] * 0.01; tgt[sHOut] = v[pHOut]; tgt[sHit] = v[pHitAmt] * 0.01; tgt[sHitTrem] = v[pHitTrem] * 0.01;
            trRate = v[pTrRate]; hRateA = v[pHRate] * 0.01; hTrMode = std::clamp ((int) (v[pHTrMode] + 0.5f), 0, 13);
            sevTgt = std::pow (1.0 - std::clamp (v[pHealth] * 0.01, 0.0, 1.0), 1.4);
            glideK = 1.0 - std::exp (-1.0 / (std::max (20.0, (double) v[pHGlide]) * 0.001 * sr));
            hitTimeS = std::max (20.0, (double) v[pHitTime]) * 0.001 * sr; hitCurve = std::clamp ((int) (v[pHitCurve] + 0.5f), 0, 2);
            hitThr = sk::dbToLin (v[pHitThr]); hitFollow = v[pHitFollow] > 0.5f;
            kDuckDn = 1.0 - std::exp (-1.0 / (std::max (0.02, 0.5 / std::max (0.1, trRate)) * sr));
            if (startV)                                                          // nothing has played yet
            {
                for (int i = 0; i < nS; ++i) cur[i] = tgt[i];
                sevS = sevTgt;                                                  // Health glides when it changes, not at every start of playback
                rampN = 0; filters (true, true);
                V.s = want; for (int b = 0; b < 3; ++b) { levelMatch (V, b); V.comp[b] = V.compT[b]; }
                return;
            }
            bool moved = false; for (int i = 0; i < nS; ++i) { inc[i] = (tgt[i] - cur[i]) / nRamp; moved = moved || tgt[i] != cur[i]; }
            for (int b = 0; b < 3; ++b) { levelMatch (V, b); V.compInc[b] = (V.compT[b] - V.comp[b]) / nRamp; moved = moved || V.compT[b] != V.comp[b]; }
            rampN = moved ? nRamp : 0;
        }

        void fillView (View& v) const
        {
            v.bands = V.s.nb; v.slots = slotsUsed; v.dropG = (float) dropG; v.inLevel = (float) std::min (1.0, inPk); v.outLevel = (float) std::min (1.0, outPk);
            const double bi = cur[sBias] * 0.4, dmg = cur[sDmg];
            for (int b = 0; b < 3; ++b)
            {
                v.bandLevel[b] = (float) std::min (1.0, bandLv[b]);
                const double dr = cur[sDrv0 + b], d = std::clamp (std::min (1.0, dr + dmg * (1.0 - dr) * 0.8 + extraDrive * (1.0 - dr)), 0.0, 1.0), g = std::pow (10.0, 1.7 * d);
                for (int i = 0; i < kCurve; ++i)
                {
                    const double u = -1.0 + 2.0 * i / (kCurve - 1);
                    v.curve[b][i] = d <= 0.0 ? (float) u : (float) std::clamp ((shape (V.s.mode[b], u + bi, g, d) - shape (V.s.mode[b], bi, g, d)) * V.comp[b], -2.0, 2.0);
                }
            }
            for (int c = 0; c < 8; ++c) v.trM[c] = (float) lastM[c];
            v.sev = (float) sevS; v.hitEnv = (float) hitE; v.extraDrive = (float) extraDrive; v.trDepthNow = (float) trDepthE; v.rateMul = (float) rateMul; v.outDb = (float) (20.0 * std::log10 (std::max (1.0e-6, hOutG))); v.trModeNow = V.s.tr;
        }

        void processMulti (const double* in, int numIn, double* out)
        {
            const int n = numIn >= 8 ? 8 : (numIn >= 6 ? 6 : std::max (1, std::min (2, numIn)));
            for (int c = slotsUsed; c < n; ++c) V.ch[(size_t) c].clear();          // a speaker that was not playing starts clean
            slotsUsed = n;
            double x[8] = {}, ip = 0.0;
            for (int c = 0; c < n; ++c) { x[c] = std::isfinite (in[c]) ? std::clamp (in[c], -1000.0, 1000.0) : 0.0; ip = std::max (ip, std::abs (x[c])); }   // a broken sample (NaN, 1e30) must not stay in the filters and followers
            // the dials glide
            if (rampN > 0)
            {
                const bool end = --rampN == 0;
                for (int i = 0; i < nS; ++i) cur[i] = end ? tgt[i] : cur[i] + inc[i];
                for (int b = 0; b < 3; ++b) V.comp[b] = end ? V.compT[b] : V.comp[b] + V.compInc[b];
                if ((rampN & 3) == 0) filters (cur[sX1] != atX1 || cur[sX2] != atX2, cur[sTone] != atTone);
            }
            {   // Health and the hit burst: what they add this sample
                sevS += (sevTgt - sevS) * glideK; if (sevTgt == 0.0 && sevS < 1.0e-3) sevS = 0.0;      // back at 100: clean again, not almost
                slowH += (ip - slowH) * kSlow; if (hitCool > 0) --hitCool;
                const bool fire = firePending.v.load (std::memory_order_relaxed) && firePending.v.exchange (false);
                const double hitAmt = tgt[sHit];
                if (hitAmt > 0.0 && (fire || (hitCool <= 0 && ip > hitThr && ip > 2.2 * slowH + 1.0e-6)))
                {
                    hitT = 0.0; hitOn = true; hitScale = fire ? 1.0 : (hitFollow ? std::clamp (ip / 0.5, 0.35, 1.0) : 1.0); hitCool = (int) (0.25 * hitTimeS);
                }
                double e = 0.0;
                if (hitOn)
                {
                    if (hitFollow && hitT < 0.005 * sr) hitScale = std::max (hitScale, std::clamp (ip / 0.5, 0.35, 1.0));       // the hit's own peak, found over its first 5 ms
                    const double u = hitT / hitTimeS;
                    if (u >= 1.0) hitOn = false;
                    else e = hitCurve == 0 ? std::exp (-4.0 * u) : (hitCurve == 1 ? 1.0 - u : (1.0 - u) * (0.55 + 0.45 * std::cos (6.283185307179586 * 3.0 * u)));
                    hitT += 1.0;
                }
                hitE += std::clamp (e * hitScale * (hitAmt > 0.0 ? 1.0 : 0.0) - hitE, -kLim, kLim);       // full in 1 ms, not in one sample (a click on a held sound)
                extraDrive = cur[sHDrive] * sevS + cur[sHit] * hitE;
                trDepthE = std::clamp (cur[sDepth] + cur[sHTrem] * sevS + cur[sHitTrem] * hitE, 0.0, 1.0);
                const int tr = (hTrMode > 0 && sevS > 0.02) ? hTrMode - 1 : trMode;
                if (tr != want.tr) { want.tr = tr; pend = true; }
                rateMul = 1.0 + hRateA * sevS * 2.0;
                const double hd = cur[sHOut] * sevS; if (hd != hOutAt) { hOutAt = hd; hOutG = sk::dbToLin (hd); }
            }
            // a switch was changed: the old chain plays on while the new one comes in
            if (pend && (startV || fade == 0))
            {
                pend = false;
                if (startV) V.s = want;
                else if (want != V.s) { O = V; fade = nFade; change(); }
                startV = false;
            }
            if (tFresh) { place (V); if (fade > 0) place (O); tFresh = false; }
            advance (V); if (fade > 0) advance (O);
            // the sound's own level (Follow)
            envF += (ip - envF) * (ip > envF ? kEnvUp : kEnvDn);
            // the dropouts
            if (tgt[sDmg] > 0.0)
            {
                const double dmg = tgt[sDmg];
                if (dropLeft > 0) { if (--dropLeft == 0) dropTarget = 1.0; }
                else if (--nextDrop <= 0)
                {
                    const double rate = 0.3 + 14.0 * dmg * dmg;
                    nextDrop = (int) (sr * dropRng.range (0.3, 1.7) / rate);
                    dropTarget = dropRng.uni() * 0.45; dropLeft = (int) (sr * dropRng.range (0.002, 0.04) * (0.5 + dmg));
                    if (dropFirst) { dropFirst = false; dropTarget = 1.0; }          // the first one fell on the very first sample and took the attack of every render (the rest of the pattern is as it was)
                }
            }
            else { dropTarget = 1.0; dropLeft = 0; }
            dropG += (dropTarget - dropG) * (dropTarget < dropG ? kDropDn : kDropUp);
            double y[8] = {};
            render (V, x, n, y, true);
            if (fade > 0)
            {
                double z[8] = {}; render (O, x, n, z, false);
                const double k = 0.5 - 0.5 * std::cos (3.14159265358979 * (double) fade / nFade);
                for (int c = 0; c < n; ++c) y[c] += (z[c] - y[c]) * k;
                --fade;
            }
            double op = 0.0; bool good = true;
            for (int k = 0; k < 8; ++k) { out[k] = y[k]; op = std::max (op, std::abs (y[k])); good = good && std::isfinite (y[k]); }
            if (! good) { for (int k = 0; k < 8; ++k) out[k] = 0.0; reset(); setParams (last); return; }
            inPk = std::max (inPk * kPeak, ip); outPk = std::max (outPk * kPeak, op);
        }
        void process (double inL, double inR, double* out) { const double i2[2] = { inL, inR }; processMulti (i2, 2, out); }

    private:
        // the dials that glide
        enum Smooth { sDrv0, sDrv1, sDrv2, sTone, sMix, sOut, sDmg, sDepth, sShape, sSpread, sToDrv, sX1, sX2, sBias, sFollow, sHDrive, sHTrem, sHOut, sHit, sHitTrem, nS };
        // the switches
        struct Set
        {
            int nb = 1, mode[3] = {}, order = 0, tr = 0, note = 3; bool over = true, sync = false, lfe = false, delta = false; uint32_t seed = 1;
            bool operator!= (const Set& o) const { return nb != o.nb || mode[0] != o.mode[0] || mode[1] != o.mode[1] || mode[2] != o.mode[2] || order != o.order || tr != o.tr || note != o.note || over != o.over || sync != o.sync || lfe != o.lfe || delta != o.delta || seed != o.seed; }
        };
        struct Os
        {
            sk::Biquad up[4], dn[4];
            double upf (double x) { for (auto& f : up) x = f.process (x); return x; } double dnf (double x) { for (auto& f : dn) x = f.process (x); return x; }
            double lin (double x) { const double a = upf (2.0 * x), b = upf (0.0); dnf (a); return dnf (b); }      // the same filters with nothing between them
            void clear() { for (auto& f : up) f.reset(); for (auto& f : dn) f.reset(); }
        };
        struct Chan
        {
            sk::Biquad a1l[2], a1h[2], a2l[2], a2h[2], apL[2], apH[2], hLp, tHs, tLs, ap1, ap2;
            Os os[3], osN, osD, osX;                                              // the bands; the clean part beside them; the dry side; the dry side before a tremolo (Delta)
            double on[3] = {}, hold[3] = {}, cnt[3] = {}, dcZ = 0.0, trOn = 0.0, mixOn = 0.0;
            double lamp = 0.0, duck = 0.0, slow = 0.0, sm = 1.0, lim = -1.0;
            bool run = false, nUsed = false, dUsed = false, xUsed = false;
            void split() { for (int i = 0; i < 2; ++i) { a1l[i].reset(); a1h[i].reset(); a2l[i].reset(); a2h[i].reset(); apL[i].reset(); apH[i].reset(); } ap1.reset(); ap2.reset(); }
            void clear()
            {
                split(); hLp.reset(); tHs.reset(); tLs.reset(); for (auto& o : os) o.clear(); osN.clear(); osD.clear(); osX.clear();
                for (int b = 0; b < 3; ++b) on[b] = hold[b] = cnt[b] = 0.0;
                dcZ = trOn = mixOn = lamp = duck = slow = 0.0; sm = 1.0; lim = -1.0; run = nUsed = dUsed = xUsed = false;
            }
        };
        struct Voice
        {
            Set s; std::array<Chan, 8> ch; double ph = 0.0, comp[3] = { 1, 1, 1 }, compT[3] = { 1, 1, 1 }, compInc[3] = {};
            int cMode[3] = { -1, -1, -1 }; double cDrv[3] = {}, cBias[3] = {};     // what compT was measured for
            double gD[3] = { -1, -1, -1 }, g[3] = {}, rD[3] = { -1, -1, -1 }, rB[3] = {}, ref[3] = {};      // the last gain and offset worked out (every channel mostly asks for the same)
        };

        double at48 (double k) const { return sr == 48000.0 ? k : 1.0 - std::pow (1.0 - k, 48000.0 / sr); }
        static bool crush (int m) { return m == 20 || m == 21; }                   // the two that are never oversampled

        void levelMatch (Voice& w, int b) const
        {
            const int m = w.s.mode[b]; const double dr = tgt[sDrv0 + b], bi = tgt[sBias] * 0.4;
            if (m == w.cMode[b] && dr == w.cDrv[b] && bi == w.cBias[b]) return;
            w.cMode[b] = m; w.cDrv[b] = dr; w.cBias[b] = bi;
            const double d = std::clamp (dr, 0.0, 1.0), g = std::pow (10.0, 1.7 * d);
            double e = 0.0; const int N = 128;
            for (int i = 0; i < N; ++i)
            {
                const double u = 0.5 * std::sin (6.283185307179586 * (i + 0.5) / N), y = shape (m, u + bi, g, d) - shape (m, bi, g, d);
                e += y * y;
            }
            w.compT[b] = crush (m) ? 1.0 : std::clamp (0.35355339 / std::max (1.0e-6, std::sqrt (e / N)), 0.15, 3.0);
        }

        static void take (sk::Biquad& d, const sk::Biquad& s) { d.b0 = s.b0; d.b1 = s.b1; d.b2 = s.b2; d.a1 = s.a1; d.a2 = s.a2; }
        void filters (bool split, bool tilt)
        {
            sk::Biquad l1, h1, l2, h2, hs, ls;
            if (split) { const double q = 0.70710678; atX1 = cur[sX1]; atX2 = cur[sX2]; l1.lowpass (sr, atX1, q); h1.highpass (sr, atX1, q); l2.lowpass (sr, atX2, q); h2.highpass (sr, atX2, q); }   // Linkwitz-Riley 4th order: two Butterworth 2nd-order stages
            if (tilt) { atTone = cur[sTone]; const double t = std::abs (atTone) > 0.005 ? atTone : 0.0; hs.highShelf (sr, 3000.0, t * 12.0); ls.lowShelf (sr, 300.0, -t * 4.0); }
            if (! split && ! tilt) return;
            for (Voice* w : { &V, &O }) if (w == &V || fade > 0) for (auto& c : w->ch)       // (O is a copy of V when it starts)
            {
                if (split)
                {
                    for (int i = 0; i < 2; ++i) { take (c.a1l[i], l1); take (c.a1h[i], h1); take (c.a2l[i], l2); take (c.a2h[i], h2); take (c.apL[i], l2); take (c.apH[i], h2); }
                    c.ap1.b0 = l1.a2; c.ap1.b1 = l1.a1; c.ap1.b2 = 1.0; c.ap1.a1 = l1.a1; c.ap1.a2 = l1.a2;          // what the two halves of a split add up to
                    c.ap2.b0 = l2.a2; c.ap2.b1 = l2.a1; c.ap2.b2 = 1.0; c.ap2.a1 = l2.a1; c.ap2.a2 = l2.a2;
                }
                if (tilt) { take (c.tHs, hs); take (c.tLs, ls); }
            }
        }

        // V goes over to the new switches: parts that were not running start clean
        void change()
        {
            const Set o = V.s; V.s = want;
            for (int b = 0; b < 3; ++b)
            {
                const bool other = crush (o.mode[b]) != crush (V.s.mode[b]) || o.over != V.s.over || o.nb != V.s.nb;
                if (other) for (auto& c : V.ch) { c.os[b].clear(); c.hold[b] = c.cnt[b] = 0.0; }
                if (o.mode[b] != V.s.mode[b]) { levelMatch (V, b); V.comp[b] = V.compT[b]; V.compInc[b] = 0.0; V.gD[b] = V.rD[b] = -1.0; }
            }
            for (auto& c : V.ch)
            {
                if (o.nb != V.s.nb) { c.split(); c.run = false; }
                if (o.over != V.s.over) c.run = false;
                if (o.tr != V.s.tr) { c.hLp.reset(); c.lim = -1.0; }
            }
        }
        static double wrap (double p) { p = std::fmod (p, 3840.0); return p < 0.0 ? p + 3840.0 : p; }      // (before bar 1 the beat is negative)
        void place (Voice& w) { if (w.s.sync && tPlaying) w.ph = wrap (tPpq / kNoteBeats[w.s.note]); }
        void advance (Voice& w) const { w.ph += (w.s.sync ? (tBpm / 60.0) / kNoteBeats[w.s.note] : trRate * rateMul) / sr; if (w.ph >= 3840.0) w.ph -= 3840.0; }

        // the whole chain for one sample of every channel, with the switches of w
        void render (Voice& w, const double* x, int n, double* y, bool main)
        {
            // the order of the speakers round the room (for Spread)
            static const int ringPos5[8] = { 0, 2, 1, -1, 4, 3, 0, 0 };            // 5.1: L C R . Ls Rs
            static const int ringPos7[8] = { 0, 2, 1, -1, 6, 3, 5, 4 };            // 7.1: L C R . Ls Rs Lsr Rsr
            const int ringN = n >= 8 ? 7 : 5;
            const double mixA = cur[sMix], spread = cur[sSpread], toDrv = cur[sToDrv], follow = cur[sFollow];
            const bool needDry = mixA < 1.0 || tgt[sMix] < 1.0 || w.s.delta, tOn = trDepthE > 0.0;
            const double fol = std::max (0.0, 1.0 + follow * (2.0 * std::min (1.0, envF * 2.0) - 1.0));
            for (int c = 0; c < n; ++c)
            {
                if (c == 3 && ! w.s.lfe) { y[c] = w.s.delta ? 0.0 : x[c]; if (main) lastM[c] = 1.0; continue; }
                Chan& h = w.ch[(size_t) c];
                const bool first = ! h.run; h.run = true;
                // this speaker's place in the Spread
                double off = 0.0;
                if (n == 2) off = c == 1 ? spread : 0.0;
                else if (n >= 6) off = spread * ((double) (n >= 8 ? ringPos7[c] : ringPos5[c])) / ringN;
                double m = 1.0, mLo = 1.0, mHi = 1.0;
                if (tOn) tremLevel (w, h, w.ph + off, x[c], m, mLo, mHi); else h.lim = -1.0;
                if (main) lastM[c] = m;
                h.trOn = first ? (tOn ? 1.0 : 0.0) : std::clamp (h.trOn + (tOn ? kGate : -kGate), 0.0, 1.0);
                double s = x[c];
                if (w.s.order == 1 && tOn) s = tremApply (w, h, s, mLo, mHi);        // Tremolo then Drive
                const double dryT = s;
                // drive
                const double tm = tOn ? std::max (0.0, 1.0 + toDrv * h.trOn * (2.0 * m - 1.0)) : 1.0;
                double wet = 0.0, plain = 0.0, al = 0.0, lin = s; bool part = false;
                if (w.s.nb == 1) driveBand (w, h, 0, s, fol * tm, first, main, wet, plain, al, part);
                else
                {
                    double lo = h.a1l[1].process (h.a1l[0].process (s)), hi = h.a1h[1].process (h.a1h[0].process (s));
                    double mid = h.a2l[1].process (h.a2l[0].process (hi)), top = h.a2h[1].process (h.a2h[0].process (hi));
                    lo = h.apL[1].process (h.apL[0].process (lo)) + h.apH[1].process (h.apH[0].process (lo));        // the same phase as the others
                    driveBand (w, h, 0, lo, fol * tm, first, main, wet, plain, al, part); driveBand (w, h, 1, mid, fol * tm, first, main, wet, plain, al, part); driveBand (w, h, 2, top, fol * tm, first, main, wet, plain, al, part);
                    lin = lo + mid + top;
                }
                // what was not oversampled keeps step with what was
                if (part && al > 0.0) { if (! h.nUsed) { h.osN.clear(); h.nUsed = true; } plain += (h.osN.lin (plain) - plain) * al; } else h.nUsed = false;
                double o = wet + plain;
                h.dcZ += (o - lin - h.dcZ) * kDc; o -= h.dcZ;                         // the drive's own DC (what it added below 10 Hz)
                o = h.tHs.process (h.tLs.process (o));
                // the dry side goes through the same filters, except at Mix 0
                double dry = dryT; const bool dOn = tgt[sMix] > 0.0;
                h.mixOn = first ? (dOn ? 1.0 : 0.0) : std::clamp (h.mixOn + (dOn ? kGate : -kGate), 0.0, 1.0);
                if (needDry)
                {
                    double a = lin;
                    if (al > 0.0) { if (! h.dUsed) { h.osD.clear(); h.dUsed = true; } a += (h.osD.lin (lin) - lin) * al; } else h.dUsed = false;
                    dry = dryT + (a - dryT) * h.mixOn;
                }
                else h.dUsed = false;
                o = dry + (o - dry) * mixA;
                if (w.s.order == 0 && tOn) o = tremApply (w, h, o, mLo, mHi);
                o = o * dropG * cur[sOut] * hOutG;
                if (w.s.delta)
                {
                    if (w.s.order == 1 && tOn)                                       // the sound before the tremolo, through the same filters
                    {
                        if (! h.xUsed) { h.ap1.reset(); h.ap2.reset(); h.osX.clear(); h.xUsed = true; }
                        double a = w.s.nb == 1 ? x[c] : h.ap2.process (h.ap1.process (x[c]));
                        const double b = h.osX.lin (a); a += (b - a) * al; dry = x[c] + (a - x[c]) * h.mixOn;
                    }
                    else h.xUsed = false;
                    o -= dry;
                }
                y[c] = o;
            }
        }

        // One band's drive, with the bypass when its drive is zero (the Damage, Health and Hit drive count). Adds to wet (oversampled) or to plain (not); al = how far the filters are in use;
        // part = plain holds something. The drive comes and goes over 4 ms.
        void driveBand (Voice& w, Chan& h, int b, double s, double mult, bool first, bool main, double& wet, double& plain, double& al, bool& part)
        {
            const double d0 = std::min (1.0, cur[sDrv0 + b]), dd = std::clamp (d0 + cur[sDmg] * (1.0 - d0) * 0.8 + extraDrive * (1.0 - d0), 0.0, 1.0);
            if (main) bandLv[b] += (std::min (1.0, dd * mult) - bandLv[b]) * kBand;
            const bool was = h.on[b] > 0.0; const int md = w.s.mode[b]; const bool os = w.s.over && ! crush (md);
            h.on[b] = first ? (dd > 0.0 ? 1.0 : 0.0) : std::clamp (h.on[b] + (dd > 0.0 ? kOn : -kOn), 0.0, 1.0);
            const double k = h.on[b] >= 1.0 ? 1.0 : h.on[b] * h.on[b] * (3.0 - 2.0 * h.on[b]);
            if (k <= 0.0) { plain += s; part = true; return; }
            if (! was) { h.os[b].clear(); h.cnt[b] = 0.0; }
            const double d = std::clamp (dd * mult, 0.0, 1.0), bi = cur[sBias] * 0.4;
            if (d != w.gD[b]) { w.gD[b] = d; w.g[b] = std::pow (10.0, 1.7 * d); w.rD[b] = -1.0; }
            const double g = w.g[b];
            if (d != w.rD[b] || bi != w.rB[b]) { w.rD[b] = d; w.rB[b] = bi; w.ref[b] = shape (md, bi, g, d); }
            const double ref = w.ref[b];
            double r;
            if (! os)
            {
                double u = s;
                if (md == 21)                                                       // held for 1 to 31 samples of 48 kHz, whatever the rate; each hold is as long as the drive says when it starts
                {
                    if (h.cnt[b] <= 0.0) { h.hold[b] = s; h.cnt[b] += std::max (1.0, (1 + (int) std::lround (d * d * 30.0)) * (sr / 48000.0)); }
                    h.cnt[b] -= 1.0; u = h.hold[b];
                }
                r = (shape (md, u + bi, g, d) - ref) * w.comp[b];
                plain += k >= 1.0 ? r : s + (r - s) * k; part = true;
            }
            else
            {
                Os& o = h.os[b];
                const double s0 = o.upf (2.0 * s), s1 = o.upf (0.0);
                o.dnf (shape (md, s0 + bi, g, d) - ref);
                r = o.dnf (shape (md, s1 + bi, g, d) - ref) * w.comp[b];
                if (k >= 1.0) { wet += r; al = 1.0; }
                else { wet += r * k; plain += s * (1.0 - k); part = true; al = std::max (al, k); }
            }
        }

        // the tremolo's level at phase t (cycles), for the whole sound (m) and for the low and high halves (Harmonic)
        void tremLevel (Voice& w, Chan& h, double t, double xin, double& m, double& mLo, double& mHi)
        {
            const double TP = 6.283185307179586, trShape = cur[sShape]; const int md = w.s.tr; const uint32_t sd = w.s.seed;
            const int64_t cyc = (int64_t) std::floor (t); const double f = t - (double) cyc;
            auto rnd = [] (int64_t c, uint32_t q) { return hash01 (((c % 3840) + 3840) % 3840, q); };      // the phase starts again every 3840 cycles, for every speaker
            const double e = md <= 4 ? std::pow (3.0, (0.5 - trShape) * 2.0) : 1.0;
            double u = 1.0; bool slew = false;
            switch (md)
            {
                case 0: u = std::pow (0.5 - 0.5 * std::cos (TP * f), e); break;
                case 1: u = std::pow (1.0 - std::abs (2.0 * f - 1.0), e); break;
                case 2: u = f < 0.1 + 0.8 * trShape ? 1.0 : 0.0; slew = true; break;
                case 3: u = std::pow (f, e); break;
                case 4: u = std::pow (1.0 - f, e); break;
                case 5: { const double d0 = 0.5 - 0.5 * std::cos (TP * f); h.lamp += (d0 - h.lamp) * (d0 > h.lamp ? kLampUp : kLampDn); u = h.lamp; break; }
                case 6: { const double z = 0.5 - 0.5 * std::cos (TP * f); u = z; break; }
                case 7: { const bool on = hash01 (((cyc % 8) + 8) % 8, sd) < 0.72; u = on && f < 0.1 + 0.8 * trShape ? 1.0 : 0.0; slew = true; break; }
                case 8: u = rnd (cyc, sd); slew = true; break;
                case 9: { const double a = rnd (cyc, sd), b = rnd (cyc + 1, sd), k = 0.5 - 0.5 * std::cos (3.14159265358979 * f); u = a + (b - a) * k; break; }
                case 10: { const double a = std::abs (xin); h.duck += (a - h.duck) * (a > h.duck ? kDuckUp : kDuckDn);
                           h.slow += (a - h.slow) * kDuckSlow; u = 1.0 - std::clamp (1.6 * (h.duck / (h.slow + 1.0e-4) - 1.0), 0.0, 1.0); break; }
                case 11: { const double amp = 0.8 + 0.2 * rnd (cyc, sd); u = 0.5 + 0.5 * amp * (0.6 * std::sin (TP * f) + 0.4 * std::sin (TP * 2.0 * f + 1.3 + 2.0 * (rnd (cyc, sd + 7u) - 0.5))); break; }
                default:
                {
                    const double P = 12.0, q = std::fmod (wrap (t), P) / P, v = P * (1.0 - std::pow (1.0 - q, 2.5)) / 2.5;
                    const double mm = 0.5 - 0.5 * std::cos (TP * v);
                    u = (1.0 - mm * (0.3 + 0.7 * q)) * (1.0 - q * q * q * q) ; break;
                }
            }
            if (slew) { h.sm += (u - h.sm) * kSlew; u = h.sm; }
            else if (md != 10)                                                      // never faster than full to dipped in 1 ms: the saws' edge, the engine's next stroke, a jump of the playhead
            {
                if (h.lim >= 0.0) u = h.lim + std::clamp (u - h.lim, -kLim, kLim);
                h.lim = u;
            }
            m = u;
            if (md == 6) { mLo = u; mHi = 1.0 - u; }
            else { mLo = mHi = u; }
        }
        double tremApply (const Voice& w, Chan& h, double s, double m, double mHi) const
        {
            const double gL = 1.0 - trDepthE * (1.0 - m);
            if (w.s.tr == 6) { const double gH = 1.0 - trDepthE * (1.0 - mHi), lo = h.hLp.process (s); return lo * gL + (s - lo) * gH; }
            return s * gL;
        }

        double sr = 48000.0, kEnvUp = 0.004, kEnvDn = 0.0003, kSlow = 0.0005, kDropDn = 0.03, kDropUp = 0.012, kBand = 0.0004, kPeak = 0.9997, kSlew = 0.02, kLampUp = 0.01, kLampDn = 0.001,
               kDuckUp = 0.01, kDuckDn = 0.001, kDuckSlow = 1.0e-5, kDc = 0.001, kLim = 0.02, kOn = 0.01, kGate = 0.002;
        int nRamp = 480, nFade = 720;
        Voice V, O; Chan proto;                                                   // the chain, the one that is fading out, a clean channel
        Set want; bool pend = true, startV = true; int fade = 0;
        double cur[nS] = {}, tgt[nS] = {}, inc[nS] = {}; int rampN = 0;
        double atX1 = 0.0, atX2 = 0.0, atTone = 9.0;
        float last[kNumParams] {}; bool cached = false, seeded = false;
        int trMode = 0, hTrMode = 0, slotsUsed = 2; double trRate = 4.0;
        double sevTgt = 0.0, sevS = 0.0, glideK = 0.01, hRateA = 0.0, hOutAt = 0.0, hOutG = 1.0, extraDrive = 0.0, trDepthE = 0.0, rateMul = 1.0;
        double hitTimeS = 16800.0, hitThr = 0.1, hitT = 0.0, hitScale = 1.0, hitE = 0.0, slowH = 0.0; int hitCool = 0, hitCurve = 0;
        bool hitFollow = true, hitOn = false; Flag firePending;
        double envF = 0.0, tBpm = 120.0, tPpq = 0.0; bool tPlaying = false, tFresh = false;
        double dropG = 1.0, dropTarget = 1.0; int dropLeft = 0, nextDrop = 0; bool dropFirst = true; sk::Rng dropRng; uint32_t seed = 1;
        double inPk = 0.0, outPk = 0.0, bandLv[3] = {}, lastM[8] = { 1, 1, 1, 1, 1, 1, 1, 1 };
    };
}
