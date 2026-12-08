#pragma once

// Fray DSP (plain C++, no JUCE): distortion, saturation and tremolo in one chain.
//
//   in -> [Tremolo] -> split (1 or 3 bands) -> per band: bias, drive (24 modes, 2x oversampled), DC block -> sum -> Tone -> [Tremolo] -> Mix -> Output
//
// Drive is kept at about the same level by a number measured when a setting changes (the RMS of the mode at its drive over a sine, matched to the sine).
// Tremolo: 13 modes, free or locked to the tempo, with a phase offset from speaker to speaker (Spread); it can move the drive (Tremolo to Drive),
// and the sound's own level can move the drive too (Follow). The random modes are pure functions of the cycle number and the Seed, so a seed repeats.
// Damage adds drive to every band and random dropouts (a gain dip of 2 to 40 ms; more of them as it rises), the same pattern for the same Seed.
// processMulti: in = 8 slots (L R C LFE Ls Rs Lsr Rsr), numIn = 1, 2, 6 or 8; out = the same slots. No latency. The LFE passes untouched unless asked.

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
            sr = sampleRate; cached = false; reset();
        }
        void reset()
        {
            for (auto& c : ch) c = Chan();
            ph = 0.0; envF = 0.0; dropG = 1.0; dropTarget = 1.0; dropLeft = 0; nextDrop = 0; dropRng.seed (seed);
            inPk = outPk = 0.0; sevS = hitE = 0.0; hitOn = false; hitCool = 0; for (auto& b : bandLv) b = 0.0; for (auto& m : lastM) m = 1.0;
            cached = false;
        }
        void regenerate (unsigned int s) { seed = s ? s : 1u; dropRng.seed (seed); cached = false; }
        void setOutput (sk::OutMode, double) {}
        void command (int c) { if (c == 0) firePending.v.store (true); }
        void setTransport (double bpm, double ppq, bool playing) { tBpm = bpm > 1.0 ? bpm : 120.0; tPpq = ppq; tPlaying = playing; tFresh = true; }
        int getLatencySamples() const { return 0; }
        int maxLatencySamples() const { return 0; }

        void setParams (const float* v)
        {
            if (cached && std::memcmp (v, last, sizeof last) == 0) return;
            std::memcpy (last, v, sizeof last); cached = true;
            nb = v[pBands] > 0.5f ? 3 : 1;
            for (int b = 0; b < 3; ++b) { mode[b] = std::clamp ((int) (v[pMode0 + b] + 0.5f), 0, 23); drv[b] = v[pDrv0 + b] * 0.01; }
            tone = v[pTone] * 0.01; mixA = v[pMix] * 0.01; outG = sk::dbToLin (v[pOutput]); over = v[pOver] > 0.5f; dmg = v[pDamage] * 0.01;
            trMode = std::clamp ((int) (v[pTrMode] + 0.5f), 0, 12); trRate = v[pTrRate]; trSync = v[pTrSync] > 0.5f; trNote = std::clamp ((int) (v[pTrNote] + 0.5f), 0, 7);
            trDepth = v[pTrDepth] * 0.01; trShape = v[pTrShape] * 0.01; trSpread = v[pTrSpread] / 360.0; trToDrv = v[pTrToDrv] * 0.01;
            x1 = v[pX1]; x2 = std::max ((double) v[pX2], x1 * 1.5); bias = v[pBias] * 0.01; follow = v[pFollow] * 0.01; order = v[pOrder] > 0.5f ? 1 : 0;
            const uint32_t ns = (uint32_t) std::max (1.0f, v[pSeed]);
            if (ns != seed || ! seeded) { seed = ns; seeded = true; dropRng.seed (seed); }
            lfeOn = v[pLfe] > 0.5f; delta = v[pDelta] > 0.5f;
            sevTgt = std::pow (1.0 - std::clamp (v[pHealth] * 0.01, 0.0, 1.0), 1.4);
            hDriveA = v[pHDrive] * 0.01; hTremA = v[pHTrem] * 0.01; hRateA = v[pHRate] * 0.01; hOutDb = v[pHOut]; hTrMode = std::clamp ((int) (v[pHTrMode] + 0.5f), 0, 13);
            glideK = 1.0 - std::exp (-1.0 / (std::max (20.0, (double) v[pHGlide]) * 0.001 * sr));
            hitAmt = v[pHitAmt] * 0.01; hitTimeS = std::max (20.0, (double) v[pHitTime]) * 0.001 * sr; hitCurve = std::clamp ((int) (v[pHitCurve] + 0.5f), 0, 2);
            hitThr = sk::dbToLin (v[pHitThr]); hitFollow = v[pHitFollow] > 0.5f; hitTremA = v[pHitTrem] * 0.01;
            for (auto& c : ch)
            {
                static const double q8[4] = { 0.5098, 0.6013, 0.9000, 2.5629 };      // an 8th-order Butterworth, for the oversampling
                for (int i = 0; i < 2; ++i)
                {
                    const double q = 0.70710678;                                  // Linkwitz-Riley 4th order: two Butterworth 2nd-order stages
                    c.a1l[i].lowpass (sr, x1, q); c.a1h[i].highpass (sr, x1, q);
                    c.a2l[i].lowpass (sr, x2, q); c.a2h[i].highpass (sr, x2, q);
                    c.apL[i].lowpass (sr, x2, q); c.apH[i].highpass (sr, x2, q);
                }
                for (int i = 0; i < 4; ++i) for (auto& b : c.os) { b.up[i].lowpass (sr * 2.0, 0.42 * sr, q8[i]); b.dn[i].lowpass (sr * 2.0, 0.42 * sr, q8[i]); }
                c.hLp.lowpass (sr, 800.0, 0.7071);
                if (std::abs (tone) > 0.005) { c.tHs.highShelf (sr, 3000.0, tone * 12.0); c.tLs.lowShelf (sr, 300.0, -tone * 4.0); }
                c.dc.highpass (sr, 14.0, 0.7071);
            }
            for (int b = 0; b < 3; ++b)                                             // level match
            {
                const double d = std::clamp (drv[b], 0.0, 1.0), g = std::pow (10.0, 1.7 * d);
                double e = 0.0; const int N = 128;
                for (int i = 0; i < N; ++i)
                {
                    const double u = 0.5 * std::sin (6.283185307179586 * (i + 0.5) / N), y = shape (mode[b], u + bias * 0.4, g, d) - shape (mode[b], bias * 0.4, g, d);
                    e += y * y;
                }
                const double r = std::sqrt (e / N);
                comp[b] = (mode[b] == 20 || mode[b] == 21) ? 1.0 : std::clamp (0.35355339 / std::max (1.0e-6, r), 0.15, 3.0);
            }
            const double beats = kNoteBeats[trNote];
            cps = trSync ? (tBpm / 60.0) / beats : trRate;
        }

        void fillView (View& v) const
        {
            v.bands = nb; v.slots = slotsUsed; v.dropG = (float) dropG; v.inLevel = (float) std::min (1.0, inPk); v.outLevel = (float) std::min (1.0, outPk);
            for (int b = 0; b < 3; ++b)
            {
                v.bandLevel[b] = (float) std::min (1.0, bandLv[b]);
                const double d = std::clamp (std::min (1.0, drv[b] + dmg * (1.0 - drv[b]) * 0.8 + extraDrive * (1.0 - drv[b])), 0.0, 1.0), g = std::pow (10.0, 1.7 * d);
                for (int i = 0; i < kCurve; ++i)
                {
                    const double u = -1.0 + 2.0 * i / (kCurve - 1);
                    v.curve[b][i] = d <= 0.0 ? (float) u : (float) std::clamp ((shape (mode[b], u + bias * 0.4, g, d) - shape (mode[b], bias * 0.4, g, d)) * comp[b], -2.0, 2.0);
                }
            }
            for (int c = 0; c < 8; ++c) v.trM[c] = (float) lastM[c];
            v.sev = (float) sevS; v.hitEnv = (float) hitE; v.extraDrive = (float) extraDrive; v.trDepthNow = (float) trDepthE; v.rateMul = (float) rateMul; v.outDb = (float) (20.0 * std::log10 (std::max (1.0e-6, hOutG))); v.trModeNow = trModeE;
        }

        void processMulti (const double* in, int numIn, double* out)
        {
            const int n = numIn >= 8 ? 8 : (numIn >= 6 ? 6 : std::max (1, std::min (2, numIn)));
            slotsUsed = n;
            {   // Health and the hit burst: what they add this sample
                sevS += (sevTgt - sevS) * glideK;
                double ip0 = 0.0; for (int c = 0; c < n; ++c) ip0 = std::max (ip0, std::abs (in[c]));
                slowH += (ip0 - slowH) * 0.0005; if (hitCool > 0) --hitCool;
                const bool fire = firePending.v.exchange (false);
                if (hitAmt > 0.0 && (fire || (hitCool <= 0 && ip0 > hitThr && ip0 > 2.2 * slowH + 1.0e-6)))
                {
                    hitT = 0.0; hitOn = true; hitScale = fire ? 1.0 : (hitFollow ? std::clamp (ip0 / 0.5, 0.35, 1.0) : 1.0); hitCool = (int) (0.25 * hitTimeS);
                }
                double e = 0.0;
                if (hitOn)
                {
                    if (hitFollow && hitT < 0.005 * sr) hitScale = std::max (hitScale, std::clamp (ip0 / 0.5, 0.35, 1.0));       // the hit's own peak, found over its first 5 ms
                    const double u = hitT / hitTimeS;
                    if (u >= 1.0) hitOn = false;
                    else e = hitCurve == 0 ? std::exp (-4.0 * u) : (hitCurve == 1 ? 1.0 - u : (1.0 - u) * (0.55 + 0.45 * std::cos (6.283185307179586 * 3.0 * u)));
                    hitT += 1.0;
                }
                hitE = e * hitScale * (hitAmt > 0.0 ? 1.0 : 0.0);
                extraDrive = hDriveA * sevS + hitAmt * hitE;
                trDepthE = std::clamp (trDepth + hTremA * sevS + hitTremA * hitE, 0.0, 1.0);
                trModeE = (hTrMode > 0 && sevS > 0.02) ? hTrMode - 1 : trMode;
                rateMul = 1.0 + hRateA * sevS * 2.0;
                hOutG = sk::dbToLin (hOutDb * sevS);
            }
            if (tFresh) { if (trSync && tPlaying) ph = std::fmod (tPpq / kNoteBeats[trNote], 3840.0); tFresh = false; }
            // the tremolo phase
            { const double cyc = trSync ? (tBpm / 60.0) / kNoteBeats[trNote] : trRate * rateMul; ph += cyc / sr; if (ph >= 3840.0) ph -= 3840.0; }
            double x[8] = {}, dry[8] = {}, y[8] = {};
            double ip = 0.0;
            for (int c = 0; c < n; ++c) { x[c] = std::isfinite (in[c]) ? in[c] : 0.0; ip = std::max (ip, std::abs (x[c])); }
            // the sound's own level (Follow)
            { const double a = ip; envF += (a - envF) * (a > envF ? 0.004 : 0.0003); }
            // the dropouts
            if (dmg > 0.0)
            {
                if (dropLeft > 0) { if (--dropLeft == 0) dropTarget = 1.0; }
                else if (--nextDrop <= 0)
                {
                    const double rate = 0.3 + 14.0 * dmg * dmg;
                    nextDrop = (int) (sr * dropRng.range (0.3, 1.7) / rate);
                    dropTarget = dropRng.uni() * 0.45; dropLeft = (int) (sr * dropRng.range (0.002, 0.04) * (0.5 + dmg));
                }
            }
            else { dropTarget = 1.0; dropLeft = 0; }
            dropG += (dropTarget - dropG) * (dropTarget < dropG ? 0.03 : 0.012);
            // the order of the speakers round the room (for Spread)
            static const int ringPos5[8] = { 0, 2, 1, -1, 4, 3, 0, 0 };            // 5.1: L C R . Ls Rs
            static const int ringPos7[8] = { 0, 2, 1, -1, 6, 3, 5, 4 };            // 7.1: L C R . Ls Rs Lsr Rsr
            const int ringN = n >= 8 ? 7 : 5;
            for (int c = 0; c < n; ++c)
            {
                dry[c] = x[c];
                const bool act = c != 3 || lfeOn;
                if (! act) { y[c] = x[c]; continue; }
                Chan& h = ch[(size_t) c];
                // this speaker's place in the Spread
                double off = 0.0;
                if (n == 2) off = c == 1 ? trSpread : 0.0;
                else if (n >= 6) off = trSpread * ((double) (n >= 8 ? ringPos7[c] : ringPos5[c])) / ringN;
                double m = 1.0, mLo = 1.0, mHi = 1.0;
                const bool tOn = trDepthE > 0.0;
                if (tOn) tremLevel (h, c, ph + off, x[c], m, mLo, mHi);
                lastM[c] = tOn ? m : 1.0;
                double s = x[c];
                if (order == 1 && tOn) s = tremApply (h, s, mLo, mHi);              // Tremolo then Drive
                const double dryT = s;
                // drive
                const double fol = std::max (0.0, 1.0 + follow * (2.0 * std::min (1.0, envF * 2.0) - 1.0));
                const double tm = tOn ? std::max (0.0, 1.0 + trToDrv * (2.0 * m - 1.0)) : 1.0;
                double w = 0.0;
                if (nb == 1) w = driveBand (h, 0, s, std::min (1.0, drv[0]), fol * tm);
                else
                {
                    double lo = h.a1l[1].process (h.a1l[0].process (s)), hi = h.a1h[1].process (h.a1h[0].process (s));
                    double mid = h.a2l[1].process (h.a2l[0].process (hi)), top = h.a2h[1].process (h.a2h[0].process (hi));
                    lo = h.apL[1].process (h.apL[0].process (lo)) + h.apH[1].process (h.apH[0].process (lo));        // the same phase as the others
                    w = driveBand (h, 0, lo, std::min (1.0, drv[0]), fol * tm) + driveBand (h, 1, mid, std::min (1.0, drv[1]), fol * tm) + driveBand (h, 2, top, std::min (1.0, drv[2]), fol * tm);
                }
                if (std::abs (tone) > 0.005) w = h.tHs.process (h.tLs.process (w));
                double o = dryT + (w - dryT) * mixA;
                if (order == 0 && tOn) o = tremApply (h, o, mLo, mHi);
                y[c] = o;
            }
            double op = 0.0;
            for (int k = 0; k < 8; ++k)
            {
                double o = 0.0;
                if (k < n)
                {
                    const bool act = k != 3 || lfeOn;
                    o = act ? y[k] * dropG * outG * hOutG : y[k];
                    if (delta && act) o = (y[k] * dropG * outG * hOutG) - dry[k];
                }
                out[k] = o; op = std::max (op, std::abs (o));
            }
            if (! std::isfinite (op)) { for (int k = 0; k < 8; ++k) out[k] = 0.0; reset(); return; }
            inPk = std::max (inPk * 0.9997, ip); outPk = std::max (outPk * 0.9997, op);
        }
        void process (double inL, double inR, double* out) { const double i2[2] = { inL, inR }; processMulti (i2, 2, out); }

    private:
        struct Os { sk::Biquad up[4], dn[4]; double upf (double x) { for (auto& f : up) x = f.process (x); return x; } double dnf (double x) { for (auto& f : dn) x = f.process (x); return x; } };
        struct Chan
        {
            sk::Biquad a1l[2], a1h[2], a2l[2], a2h[2], apL[2], apH[2], hLp, tHs, tLs, dc;
            Os os[3]; sk::Biquad dcB[3];
            double hold[3] = {}; int cnt[3] = {};
            double lamp = 0.0, duck = 0.0, slow = 0.0, sm = 1.0;
        };

        // one band's drive, with the bypass when its drive is zero (the Damage drive counts)
        double driveBand (Chan& h, int b, double s, double d0, double mult)
        {
            const double dd = std::clamp (d0 + dmg * (1.0 - d0) * 0.8 + extraDrive * (1.0 - d0), 0.0, 1.0);
            bandLv[b] += (std::min (1.0, dd * mult) - bandLv[b]) * 0.0004;
            if (dd <= 0.0) return s;
            const double d = std::clamp (dd * mult, 0.0, 1.0), g = std::pow (10.0, 1.7 * d), bi = bias * 0.4;
            double r;
            if (mode[b] == 20 || mode[b] == 21 || ! over)
            {
                double u = s;
                if (mode[b] == 21) { const int R = 1 + (int) std::lround (d * d * 30.0); if (h.cnt[b]++ % R == 0) h.hold[b] = s; u = h.hold[b]; }
                r = (shape (mode[b], u + bi, g, d) - shape (mode[b], bi, g, d)) * comp[b];
            }
            else
            {
                Os& o = h.os[b];
                const double s0 = o.upf (2.0 * s), s1 = o.upf (0.0);
                const double ref = shape (mode[b], bi, g, d);
                const double y0 = o.dnf (shape (mode[b], s0 + bi, g, d) - ref);
                const double y1 = o.dnf (shape (mode[b], s1 + bi, g, d) - ref);
                (void) y0;
                r = y1 * comp[b];
            }
            return std::isfinite (r) ? r : 0.0;
        }

        // the tremolo's level at phase t (cycles), for the whole sound (m) and for the low and high halves (Harmonic)
        void tremLevel (Chan& h, int c, double t, double xin, double& m, double& mLo, double& mHi)
        {
            (void) c;
            const double TP = 6.283185307179586;
            const int64_t cyc = (int64_t) std::floor (t); const double f = t - (double) cyc;
            const double e = std::pow (3.0, (0.5 - trShape) * 2.0);
            double u = 1.0; bool slew = false;
            switch (trModeE)
            {
                case 0: u = std::pow (0.5 - 0.5 * std::cos (TP * f), e); break;
                case 1: u = std::pow (1.0 - std::abs (2.0 * f - 1.0), e); break;
                case 2: u = f < 0.1 + 0.8 * trShape ? 1.0 : 0.0; slew = true; break;
                case 3: u = std::pow (f, e); break;
                case 4: u = std::pow (1.0 - f, e); break;
                case 5: { const double d0 = 0.5 - 0.5 * std::cos (TP * f); h.lamp += (d0 - h.lamp) * (d0 > h.lamp ? 1.0 - std::exp (-1.0 / (0.004 * sr)) : 1.0 - std::exp (-1.0 / (0.09 * sr))); u = h.lamp; break; }
                case 6: { const double z = 0.5 - 0.5 * std::cos (TP * f); u = z; break; }
                case 7: { const bool on = hash01 (((cyc % 8) + 8) % 8, seed) < 0.72; u = on && f < 0.1 + 0.8 * trShape ? 1.0 : 0.0; slew = true; break; }
                case 8: u = hash01 (cyc, seed); slew = true; break;
                case 9: { const double a = hash01 (cyc, seed), b = hash01 (cyc + 1, seed), k = 0.5 - 0.5 * std::cos (3.14159265358979 * f); u = a + (b - a) * k; break; }
                case 10: { const double a = std::abs (xin); h.duck += (a - h.duck) * (a > h.duck ? 1.0 - std::exp (-1.0 / (0.002 * sr)) : 1.0 - std::exp (-1.0 / (std::max (0.02, 0.5 / std::max (0.1, trRate)) * sr)));
                           h.slow += (a - h.slow) * (1.0 - std::exp (-1.0 / (1.5 * sr))); u = 1.0 - std::clamp (1.6 * (h.duck / (h.slow + 1.0e-4) - 1.0), 0.0, 1.0); break; }
                case 11: { const double amp = 0.8 + 0.2 * hash01 (cyc, seed); u = 0.5 + 0.5 * amp * (0.6 * std::sin (TP * f) + 0.4 * std::sin (TP * 2.0 * f + 1.3 + 2.0 * (hash01 (cyc, seed + 7u) - 0.5))); break; }
                default:
                {
                    const double P = 12.0, s = std::fmod (t, P) / P, w = P * (1.0 - std::pow (1.0 - s, 2.5)) / 2.5;
                    const double mm = 0.5 - 0.5 * std::cos (TP * w);
                    u = (1.0 - mm * (0.3 + 0.7 * s)) * (1.0 - s * s * s * s) ; break;
                }
            }
            if (slew) { h.sm += (u - h.sm) * (1.0 - std::exp (-1.0 / (0.001 * sr))); u = h.sm; }
            m = u;
            if (trModeE == 6) { mLo = u; mHi = 1.0 - u; }
            else { mLo = mHi = u; }
        }
        double tremApply (Chan& h, double s, double m, double mHi)
        {
            const double gL = 1.0 - trDepthE * (1.0 - m);
            if (trModeE == 6) { const double gH = 1.0 - trDepthE * (1.0 - mHi), lo = h.hLp.process (s); return lo * gL + (s - lo) * gH; }
            return s * gL;
        }

        double sevTgt = 0.0, sevS = 0.0, glideK = 0.01, hDriveA = 0.0, hTremA = 0.0, hRateA = 0.0, hOutDb = 0.0, hOutG = 1.0, extraDrive = 0.0, trDepthE = 0.0, rateMul = 1.0;
        double hitAmt = 0.0, hitTimeS = 16800.0, hitThr = 0.1, hitTremA = 0.0, hitT = 0.0, hitScale = 1.0, hitE = 0.0, slowH = 0.0; int hitCool = 0, hitCurve = 0, hTrMode = 0, trModeE = 0;
        bool hitFollow = true, hitOn = false; Flag firePending;
        double sr = 48000.0;
        std::array<Chan, 8> ch;
        float last[kNumParams] {}; bool cached = false, seeded = false;
        int nb = 1, mode[3] = {}, trMode = 0, trNote = 3, order = 0, slotsUsed = 2;
        double drv[3] = {}, comp[3] = { 1, 1, 1 }, tone = 0.0, mixA = 1.0, outG = 1.0, dmg = 0.0, trRate = 4.0, trDepth = 0.0, trShape = 0.5, trSpread = 0.0, trToDrv = 0.0;
        double x1 = 200.0, x2 = 3000.0, bias = 0.0, follow = 0.0, cps = 4.0;
        bool over = true, trSync = false, lfeOn = false, delta = false;
        double ph = 0.0, envF = 0.0, tBpm = 120.0, tPpq = 0.0; bool tPlaying = false, tFresh = false;
        double dropG = 1.0, dropTarget = 1.0; int dropLeft = 0, nextDrop = 0; sk::Rng dropRng; uint32_t seed = 1;
        double inPk = 0.0, outPk = 0.0, bandLv[3] = {}, lastM[8] = { 1, 1, 1, 1, 1, 1, 1, 1 };
    };
}
