#pragma once

// Chantry 2 DSP (plain C++, no JUCE): four places in a row, ten effects.
//
//   in -> place 1 -> place 2 -> place 3 -> place 4 -> Duck -> Output -> limiter
//
//   Each effect gives its wet sound alone; the place mixes it (dry and wet gains ramp sample by sample). One Amount per effect moves the mix and
//   the effect's own settings together (the laws in `laws()`), scaled by Intensity and by its Move.
//   At Amount 0 or Intensity 0 a place is exactly its input.
//   A change of effect, order or On: the places concerned fade to their input (12 ms), change, and fade in again. An effect that only moved
//   keeps what it was ringing with; one that was away starts empty.
//   `kHold` keeps the loudness level along each Amount (measured on five kinds of sound, tests/level.cpp).
// Stereo; a 5.1 or 7.1 track runs one of these per pair (sk::PairMulti in the processor) and the LFE passes.

#include "ChantryFx.h"
#include "ChantryParams.h"
#include "ChantryCrowd.h"
#include "SkPairMulti.h"
#include <cstring>

namespace chy
{
    // The Sweep: a flanger whose moving line passes the still one, so the comb closes to nothing in the middle of the sweep.
    struct SweepFx
    {
        sk::Ring rl, rr; double dm = 0.5; double sr = 48000.0, ph = 0.0, inc = 0.0, depth = 0.5, fb = 0.0, sign = 1.0, d0 = 100.0, fl = 0.0, fr = 0.0, dep = 0.5, fbS = 0.0, sgS = 1.0, k = 0.001;
        void prepare (double s) { sr = s; rl.init ((int) (0.02 * s) + 64); rr.init ((int) (0.02 * s) + 64); d0 = 0.0036 * s; k = 1.0 - sk::timeCoef (0.05, s); reset(); }
        void reset() { rl.clear(); rr.clear(); ph = 0.0; fl = fr = 0.0; dep = dm = depth; fbS = fb; sgS = sign; }
        void set (double hz, double x, double bite) { inc = hz / sr; depth = 0.35 + 0.62 * x; fb = 0.88 * std::abs (bite) * (0.35 + 0.65 * x); sign = bite < 0.0 ? -1.0 : 1.0; }
        inline void process (double& l, double& r)
        {
            dm += (depth - dm) * k; dep += (dm - dep) * k; fbS += (fb - fbS) * k; sgS += (sign - sgS) * k;
            ph += inc; if (ph >= 1.0) ph -= 1.0;
            rl.push (l + std::tanh (fl * fbS * sgS)); rr.push (r + std::tanh (fr * fbS * sgS));
            const double a = d0 * (1.0 + dep * sk::sin01 (ph)), b = d0 * (1.0 + dep * sk::sin01 (sk::frac (ph + 0.17)));
            fl = rl.read (std::max (1.5, a)); fr = rr.read (std::max (1.5, b));
            // tap 0 reads the same line, so its own feedback is in both and the comb is deep all the way
            l = 0.72 * (rl.read (d0) + sgS * fl); r = 0.72 * (rr.read (d0) + sgS * fr);
        }
    };

    // The Filter: two state-variable stages (24 dB an octave), zero-delay form, so the cutoff can move fast.
    struct FilterFx
    {
        struct Svf { double a = 0.0, b = 0.0; inline void run (double x, double g, double k, double h, double& lo, double& bd, double& hi) { hi = (x - (k + g) * a - b) * h; const double v = g * hi; bd = v + a; a = bd + v; const double u = g * bd; lo = u + b; b = lo + u; } };
        Svf s[2][2]; double sr = 48000.0, g = 1.0, lgT = 0.0, lgS = 0.0, gk = 0.002, wk = 0.001, q1 = 1.4, q2 = 1.4; int kind = 0; double w[3] { 1, 0, 0 };
        void prepare (double r) { sr = r; gk = 1.0 - sk::timeCoef (0.012, r); wk = 1.0 - sk::timeCoef (0.02, r); reset(); }
        void reset() { for (auto& c : s) for (auto& x : c) x = Svf(); lgS = lgT; for (int i = 0; i < 3; ++i) w[i] = i == kind ? 1.0 : 0.0; }
        void set (double hz, double x, int kd)
        {
            kind = kd; const double lo = std::log (24.0), hi = std::log (19000.0), c = std::log (hz), from = kd == 1 ? lo : hi;
            const double f = kd == 2 ? c : from + (c - from) * std::min (1.0, x * 1.25);
            lgT = std::log (std::tan (sk::pi * std::min (std::exp (f), 0.45 * sr) / sr));
            q1 = 1.85; q2 = 0.77 - 0.42 * x; if (kd == 2) { q1 = 1.3 - 0.7 * x; q2 = q1; }
        }
        inline void process (double& l, double& r)
        {
            lgS += (lgT - lgS) * gk; g = std::exp (lgS); const double h1 = 1.0 / (1.0 + g * (g + q1)), h2 = 1.0 / (1.0 + g * (g + q2));
            for (int i = 0; i < 3; ++i) w[i] += ((i == kind ? 1.0 : 0.0) - w[i]) * wk;
            for (int c = 0; c < 2; ++c)
            {
                double& x = c ? r : l; double lo, bd, hi, y = 0.0;
                s[c][0].run (x, g, q1, h1, lo, bd, hi); const double i2 = w[0] * lo + w[1] * hi + w[2] * bd * q1;
                s[c][1].run (i2, g, q2, h2, lo, bd, hi); y = w[0] * lo + w[1] * hi + w[2] * bd * q2;
                x = y;
            }
        }
    };

    // Dirt at twice the rate, so the folds do not alias back down (8th-order filters up and down, no reported delay)
    struct DirtFx
    {
        cf::CorrInv c; sk::Biquad up[2][4], dn[2][4];
        void prepare (double sr)
        {
            c.prepare (2.0 * sr); static const double q8[4] = { 0.5098, 0.6013, 0.9000, 2.5629 };
            for (int h = 0; h < 2; ++h) for (int i = 0; i < 4; ++i) { up[h][i].lowpass (2.0 * sr, 0.42 * sr, q8[i]); dn[h][i].lowpass (2.0 * sr, 0.42 * sr, q8[i]); }
            reset();
        }
        void reset() { c.reset(); for (int h = 0; h < 2; ++h) for (int i = 0; i < 4; ++i) { up[h][i].reset(); dn[h][i].reset(); } }
        inline void process (double& l, double& r)
        {
            double ol = 0.0, orr = 0.0;
            for (int p = 0; p < 2; ++p)
            {
                double a = p == 0 ? 2.0 * l : 0.0, b = p == 0 ? 2.0 * r : 0.0;
                for (int i = 0; i < 4; ++i) { a = up[0][i].process (a); b = up[1][i].process (b); }
                c.process (a, b);
                for (int i = 0; i < 4; ++i) { a = dn[0][i].process (a); b = dn[1][i].process (b); }
                if (p == 0) { ol = a; orr = b; }
            }
            l = ol; r = orr;
        }
    };

    class Dsp
    {
    public:
        struct View
        {
            std::array<int, kPlaces> fx { -1, -1, -1, -1 };             // the effect at work in each place (-1 = none or off)
            std::array<float, kPlaces> amount {}, level {}, move {};    // the Amount now (after Intensity and the Move), the wet level, the Move's own value, 0..1
            float inLevel = 0.0f, outLevel = 0.0f, duck = 0.0f, beat = 0.0f;
            // the crowd and the journey, filled by Stage
            std::array<float, Crowd::kVoices> crowdLvl {}, crowdAng {};
            float crowdN = 0.0f, menace = 0.0f, crowdOut = 0.0f, journey = 0.0f, intensity = 100.0f; bool journeyOn = false;
        };

        void prepare (double rate)
        {
            sr = rate; clk.sr = sr;
            rev.prepare (sr); shim.prepare (sr); echo.prepare (sr); stut.prepare (sr); gr.prepare (sr); dirt.prepare (sr); str.prepare (sr); choir.prepare (sr); swp.prepare (sr); filt.prepare (sr);
            lim.prepare (sr, 1.5, 80.0, true);
            diff[0][0].init ((int) (0.0071 * sr) + 2); diff[0][1].init ((int) (0.0107 * sr) + 2); diff[0][2].init ((int) (0.0163 * sr) + 2);
            diff[1][0].init ((int) (0.0079 * sr) + 2); diff[1][1].init ((int) (0.0113 * sr) + 2); diff[1][2].init ((int) (0.0151 * sr) + 2);
            early.init ((int) (0.06 * sr) + 16); toneK = 1.0 - sk::timeCoef (0.01, sr);
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = params()[i].def;
            for (int i = 0; i < cf::kNum; ++i) e[i] = cf::kParams[i].def;
            xK = 1.0 - std::exp (-(double) cf::kCtl / (0.012 * sr)); gateStep = (double) cf::kCtl / (0.012 * sr);
            eK = 1.0 - sk::timeCoef (0.4, sr); envA = 1.0 - sk::timeCoef (0.003, sr); envR = 1.0 - sk::timeCoef (0.16, sr); dkA = 1.0 - sk::timeCoef (0.004, sr); dkR = 1.0 - sk::timeCoef (0.12, sr); dkF = sk::timeCoef (0.05, sr); dkS = sk::timeCoef (3.0, sr);
            regenerate (seedNow); reset();
        }
        void reset()
        {
            for (int f = 0; f < kNumFx; ++f) resetFx (f);
            for (auto& c : diff) for (auto& a : c) a.clear();
            early.clear(); for (int c = 0; c < 2; ++c) { hp[c].reset(); lp[c].reset(); }
            lcS = prm[pLowCut]; hcS = prm[pHighCut]; lcMix = prm[pLowCut] > 20.5f ? 1.0 : 0.0; hcMix = prm[pHighCut] < 19999.0f ? 1.0 : 0.0; difS = prm[pDiffuse] * 0.01; earlyS = prm[pEarly] * 0.01; rearS = rear ? sk::dbToLin (prm[pRearLvl]) : 1.0; dkRel = -1.0f;
            lim.reset(); inEnv = duckEnv = dkPk = dkRef = 0.0; outG = sk::dbToLin (prm[pOutput]); duckS = prm[pDuck] * 0.01; inPk = outPk = 0.0;
            for (auto& v : wetEnv) v = 0.0;
            wanted (order); for (int k = 0; k < kPlaces; ++k) { gate[(size_t) k] = 1.0; dg[(size_t) k] = 1.0; wg[(size_t) k] = 0.0; dStep[(size_t) k] = wStep[(size_t) k] = 0.0; }
            ctl = 0; first = true; free = 0.0;
        }
        void regenerate (unsigned int seed)
        {
            seedNow = seed; echo.seed (seed + 7919u); stut.seed (seed + 15838u); gr.seed (seed + 23757u); dirt.c.seed (seed + 31676u); str.seed (seed + 39595u); choir.seed (seed + 47514u);
        }
        void setOutput (sk::OutMode, double) {}
        void command (int) {}
        int getLatencySamples() const { return lim.latency(); }
        int maxLatencySamples() const { return lim.latency(); }
        void setParams (const float* v) { for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = v[i]; lim.setCeiling (sk::dbToLin (prm[pCeiling])); }
        // what Stage adds from outside this pair: the journey's Intensity (below 0 = the dial), the crowd, and whether this is a rear pair
        void setJourney (double v) { journeyV = v; }
        void setCrowdIn (double l, double r) { crowdL = l; crowdR = r; }
        void setRear (bool r) { rear = r; }
        double intensityNow() const { return intens; }
        void setTransport (double b, double ppq, bool playing) { bpm = b > 20.0 && b < 999.0 ? b : 120.0; hostPpq = ppq; hostPlays = playing; since = 0; }

        void process (double inL, double inR, double* out)
        {
            if (! std::isfinite (inL)) inL = 0.0;
            if (! std::isfinite (inR)) inR = 0.0;
            if (--ctl <= 0) { ctl = cf::kCtl; control(); }
            ++since;
            const double pk = std::max (std::abs (inL), std::abs (inR));
            inEnv += (pk - inEnv) * (pk > inEnv ? envA : envR);
            double l = inL, r = inR, dryGain = 1.0;                  // dryGain: how much of the input itself is still in l and r
            for (int k = 0; k < kPlaces; ++k)
            {
                const int f = order[(size_t) k];
                if (f < 0) continue;
                double a = l, b = r;
                run (f, a, b);
                if (settles (f))
                {   // these three depend most on what comes in: their wet level is led slowly (0.4 s) toward the input's, and stays put in the gaps
                    const double ie = l * l + r * r, oe = a * a + b * b; const size_t q = (size_t) f;
                    if (ie > 1.0e-5 || inEnv > 0.01) { eIn[q] += (ie - eIn[q]) * eK; eOut[q] += (oe - eOut[q]) * eK; }
                    a *= setG[q]; b *= setG[q]; setG[q] += (setT[q] - setG[q]) * eK;
                }
                const double w = std::max (std::abs (a), std::abs (b)) * wg[(size_t) k];
                wetEnv[(size_t) k] += (w - wetEnv[(size_t) k]) * (w > wetEnv[(size_t) k] ? envA : envR);
                l = l * dg[(size_t) k] + a * wg[(size_t) k]; r = r * dg[(size_t) k] + b * wg[(size_t) k];
                dryGain *= dg[(size_t) k];
                dg[(size_t) k] += dStep[(size_t) k]; wg[(size_t) k] += wStep[(size_t) k];
            }
            room (inL, inR, dryGain, l, r);
            // Duck: what the row added steps back while the dry sound plays. It listens relative to the sound's own recent level, so quiet and loud recordings duck alike
            dkPk = std::max (pk, dkPk * dkF); dkRef = std::max (dkPk, dkRef * dkS); const double dt = std::min (1.0, dkPk / std::max (0.003, 0.2 * dkRef));
            duckEnv += (dt - duckEnv) * (dt > duckEnv ? dkA : dkR);
            if (duckS > 0.0) { const double g = 1.0 - duckS * duckEnv; l = inL + (l - inL) * g; r = inR + (r - inR) * g; }
            { const double g = 1.0 - duckS * duckEnv; l += crowdL * g; r += crowdR * g; }
            l *= outG; r *= outG;
            if (! std::isfinite (l) || ! std::isfinite (r)) { l = r = 0.0; reset(); }
            for (int i = 0; i < 8; ++i) out[i] = 0.0;
            lim.process (l, r, out[0], out[1]);
            inPk = std::max (inPk * 0.9998, pk); outPk = std::max (outPk * 0.9998, std::max (std::abs (out[0]), std::abs (out[1])));
        }

        void fillView (View& v) const
        {
            for (int k = 0; k < kPlaces; ++k)
            {
                const int f = order[(size_t) k]; v.fx[(size_t) k] = f;
                v.amount[(size_t) k] = f < 0 ? 0.0f : (float) (xS[(size_t) f] * gate[(size_t) k]); v.level[(size_t) k] = f < 0 ? 0.0f : (float) loud (wetEnv[(size_t) k]); v.move[(size_t) k] = f < 0 ? 0.0f : (float) mv[(size_t) f];
            }
            v.inLevel = (float) std::min (1.0, inPk); v.outLevel = (float) std::min (1.0, outPk); v.duck = (float) (duckS * duckEnv); v.beat = (float) sk::frac (clk.beat);
        }

        // the loudness hold along the Amount, dB at 25, 50, 75 and 100 %
        static constexpr double kHold[kNumFx][4] = {
            { -0.1, -1.2, -2.5, -1.9 },   // Reverb
            { -0.0, -0.3, -0.1, 3.1 },   // Shimmer
            { -0.1, -0.3, -0.1, 2.1 },   // Echo
            { 0.1, 0.7, 1.7, 2.5 },   // Stutter
            { 0.2, 1.0, 2.7, 3.7 },   // Grains
            { -0.9, -1.7, -1.9, -1.9 },   // Dirt
            { -0.4, -1.5, -1.9, 0.1 },   // Strings
            { 0.5, 1.7, 3.7, 4.9 },   // Choir
            { 0.6, 0.9, 0.3, -0.8 },   // Sweep
            { 0.2, 1.0, 3.1, 3.2 }    // Filter
        };
        bool holdOn = true;                                                             // tests/level.cpp turns it off to measure the table

    private:
        static double loud (double env) { return sk::clampd ((20.0 * std::log10 (env + 1.0e-6) + 48.0) / 42.0, 0.0, 1.0); }      // -48 dB is 0, -6 dB is 1
        static bool settles (int f) { return f == fDirt || f == fStrings || f == fFilter; }
        static double L (double a, double b, double x) { return a + (b - a) * x; }

        // EXTRAS: diffusion, the tone and the rear level on what the row added, and the first echoes of a room. All of it is skipped when at rest
        inline void room (double inL, double inR, double dryGain, double& l, double& r)
        {
            early.push (0.5 * (inL + inR));
            const bool tone = lcMix > 1.0e-5 || hcMix > 1.0e-5 || prm[pLowCut] > 20.5f || prm[pHighCut] < 19999.0f;
            const bool dif = difS > 1.0e-5 || prm[pDiffuse] > 0.0f, er = earlyS > 1.0e-5 || prm[pEarly] > 0.0f, back = rear && (prm[pRearLvl] != 0.0f || std::abs (rearS - 1.0) > 1.0e-5);
            difS += (prm[pDiffuse] * 0.01 - difS) * toneK; earlyS += (prm[pEarly] * 0.01 - earlyS) * toneK;
            if (! (tone || dif || er || back)) return;
            double w[2] = { l - inL * dryGain, r - inR * dryGain };
            if (dif)
            {
                const double g = 0.35 + 0.35 * difS;
                for (int c = 0; c < 2; ++c) { const double d = diff[c][2].process (diff[c][1].process (diff[c][0].process (w[c], g), g), g); w[c] += (d - w[c]) * difS; }
            }
            if (er)
            {   // six taps, left and right in turn, each side's total levelled
                static const double tm[6] = { 0.0073, 0.0131, 0.0199, 0.0293, 0.0417, 0.0539 }, tg[6] = { 0.7, 0.6, 0.5, 0.4, 0.3, 0.25 }, lv[2] = { 0.922444, 1.101111 };
                for (int t = 0; t < 6; ++t) w[t & 1] += early.read (tm[t] * sr) * tg[t] * lv[t & 1] * earlyS * 0.9;
            }
            if (tone)
                for (int c = 0; c < 2; ++c)
                {
                    const double a = hp[c].process (w[c]); w[c] += (a - w[c]) * lcMix;
                    const double b = lp[c].process (w[c]); w[c] += (b - w[c]) * hcMix;
                }
            if (back) w[0] *= rearS, w[1] *= rearS;
            l = inL * dryGain + w[0]; r = inR * dryGain + w[1];
        }

        // which effect each place wants now (-1 = empty, off, or already standing further left)
        void wanted (std::array<int, kPlaces>& w) const
        {
            unsigned seen = 0;
            for (int k = 0; k < kPlaces; ++k)
            {
                const int f = (int) std::lround (prm[(size_t) (pPlace0 + k)]) - 1;
                w[(size_t) k] = -1;
                if (f < 0 || f >= kNumFx || (seen & (1u << f)) != 0) continue;
                seen |= 1u << f;
                if (prm[(size_t) (pOn0 + k)] > 0.5f) w[(size_t) k] = f;
            }
        }
        void resetFx (int f)
        {
            eIn[(size_t) f] = eOut[(size_t) f] = 0.0; setG[(size_t) f] = setT[(size_t) f] = 1.0;
            switch (f)
            {
                case fReverb: rev.reset(); break;    case fShimmer: shim.reset(); break;  case fEcho: echo.reset(); break;    case fStutter: stut.reset(); break; case fGrains: gr.reset(); break;
                case fDirt: dirt.reset(); break;     case fStrings: str.reset(); break;   case fChoir: choir.reset(); break;  case fSweep: swp.reset(); break;    default: filt.reset(); break;
            }
        }
        inline void run (int f, double& a, double& b)
        {
            switch (f)
            {
                case fReverb: rev.process (a, b); break;   case fShimmer: shim.process (a, b); break; case fEcho: echo.process (a, b); break;   case fStutter: stut.process (a, b); break; case fGrains: gr.process (a, b); break;
                case fDirt: dirt.process (a, b); break;    case fStrings: str.process (a, b); break;  case fChoir: choir.process (a, b); break; case fSweep: swp.process (a, b); break;    default: filt.process (a, b); break;
            }
        }

        void control()
        {
            clk.bpm = bpm;
            if (hostPlays) free = hostPpq + (double) since * bpm / (60.0 * sr); else free += (double) cf::kCtl * bpm / (60.0 * sr);
            clk.beat = free; clk.playing = hostPlays;
            const double s1 = first ? 1.0 : xK;
            outG += (sk::dbToLin (prm[pOutput]) - outG) * s1; duckS += (prm[pDuck] * 0.01 - duckS) * s1; intens += ((journeyV >= 0.0 ? journeyV : (double) prm[pIntensity]) * 0.01 - intens) * s1;
            if (prm[pDuckRel] != dkRel) { dkRel = prm[pDuckRel]; dkR = 1.0 - sk::timeCoef (dkRel / 1000.0, sr); }
            lcS += (prm[pLowCut] - lcS) * s1; hcS += (prm[pHighCut] - hcS) * s1;
            lcMix += ((prm[pLowCut] > 20.5f ? 1.0 : 0.0) - lcMix) * s1; hcMix += ((prm[pHighCut] < 19999.0f ? 1.0 : 0.0) - hcMix) * s1; rearS += ((rear ? sk::dbToLin (prm[pRearLvl]) : 1.0) - rearS) * s1;
            if (prm[pLowCut] <= 20.5f && lcMix < 1.0e-5) lcMix = 0.0;
            if (prm[pHighCut] >= 19999.0f && hcMix < 1.0e-5) hcMix = 0.0;
            if (lcMix > 0.0) for (auto& f : hp) f.highpass (sr, std::max (20.0, lcS), 0.707);
            if (hcMix > 0.0) for (auto& f : lp) f.lowpass (sr, std::min (hcS, 0.45 * sr), 0.707);
            if (duckS < 1.0e-5) duckS = 0.0;

            // the row: places that change fade out together, change, and fade in
            std::array<int, kPlaces> w; wanted (w);
            bool allOut = true, any = false;
            for (int k = 0; k < kPlaces; ++k) if (w[(size_t) k] != order[(size_t) k]) { any = true; if (order[(size_t) k] >= 0 && gate[(size_t) k] > 0.0) allOut = false; }
            if (any && allOut)
            {
                for (int f = 0; f < kNumFx; ++f)
                {
                    bool was = false, is = false;
                    for (int k = 0; k < kPlaces; ++k) { was = was || order[(size_t) k] == f; is = is || w[(size_t) k] == f; }
                    if (is && ! was) { laws (f, target (f, 0), true); resetFx (f); xS[(size_t) f] = -1.0; }
                }
                for (int k = 0; k < kPlaces; ++k) if (w[(size_t) k] != order[(size_t) k]) { gate[(size_t) k] = 0.0; wetEnv[(size_t) k] = 0.0; dg[(size_t) k] = 1.0; wg[(size_t) k] = 0.0; }
                order = w; any = false;
            }
            double before = loud (inEnv);
            for (int k = 0; k < kPlaces; ++k)
            {
                const int f = order[(size_t) k];
                const bool leaving = any && w[(size_t) k] != f;
                double& g = gate[(size_t) k];
                g = first ? 1.0 : sk::clampd (g + (leaving ? -gateStep : gateStep), 0.0, 1.0);
                if (f < 0) { dStep[(size_t) k] = wStep[(size_t) k] = 0.0; continue; }
                const double xt = target (f, before);
                double& x = xS[(size_t) f];
                if (first || x < 0.0) x = xt; else { x += (xt - x) * xK; if (std::abs (xt - x) < 1.0e-6) x = xt; }
                laws (f, x, false);
                if (settles (f) && eIn[(size_t) f] > 1.0e-6 && eOut[(size_t) f] > 1.0e-9) setT[(size_t) f] = std::pow (sk::clampd (eIn[(size_t) f] / eOut[(size_t) f], 0.06, 12.0), 0.4);      // 80 % of the way, -10 to +8.6 dB
                double d, wt; mixOf (f, x, d, wt);
                const double sm = g * g * (3.0 - 2.0 * g); d = 1.0 + (d - 1.0) * sm; wt *= sm;
                if (first) { dg[(size_t) k] = d; wg[(size_t) k] = wt; dStep[(size_t) k] = wStep[(size_t) k] = 0.0; }
                else { dStep[(size_t) k] = (d - dg[(size_t) k]) / cf::kCtl; wStep[(size_t) k] = (wt - wg[(size_t) k]) / cf::kCtl; if (d == 1.0 && wt == 0.0 && std::abs (dStep[(size_t) k]) < 1.0e-12 && std::abs (wStep[(size_t) k]) < 1.0e-12) { dg[(size_t) k] = 1.0; wg[(size_t) k] = 0.0; dStep[(size_t) k] = wStep[(size_t) k] = 0.0; } }
                before = loud (wetEnv[(size_t) k]);
            }
            first = false;
        }

        // the Amount an effect should have now: its dial, Intensity and its Move
        double target (int f, double before)
        {
            const double a = prm[(size_t) fxParam (f, oAmount)] * 0.01, m = prm[(size_t) fxParam (f, oMoveAmt)] * 0.01; const int mode = (int) std::lround (prm[(size_t) fxParam (f, oMove)]);
            double v = 1.0;
            if (mode == mBreathes)     { const double b = kBreathBeats[std::clamp ((int) std::lround (prm[pBreath]), 0, 5)]; v = 0.5 - 0.5 * std::cos (sk::twoPi * sk::frac (clk.beat / b + 0.13 * f)); }
            else if (mode == mFollows) v = loud (inEnv);
            else if (mode == mAnswers) v = before;
            mv[(size_t) f] = mode == mStill ? 0.0 : v;
            return mode == mStill ? a * intens : a * intens * (1.0 - m + m * v);
        }

        // how much dry and how much wet at an Amount: nothing at 0, a touch at 25, mostly the effect at 100
        void mixOf (int f, double x, double& d, double& w) const
        {
            const double u = std::pow (x, curve (f));
            switch (f)
            {
                case fReverb: case fShimmer: case fEcho: case fStrings: w = std::sin (u * sk::pi * 0.5); d = std::cos (std::pow (u, 1.8) * sk::pi * 0.5 * (f == fEcho ? 0.75 : 0.9)); break;      // these are heard beside the sound
                case fFilter: { const double t = std::min (1.0, x * 12.0); w = t; d = 1.0 - t; break; }                                                                                          // this one replaces it, and is open at the bottom
                default:      w = std::sin (u * sk::pi * 0.5); d = std::cos (u * sk::pi * 0.5); break;
            }
            if (holdOn)
            {
                const double p = x * 4.0; const int i = std::min (3, (int) p); const double t = p - i, a = i == 0 ? 0.0 : kHold[f][i - 1], db = a + (kHold[f][i] - a) * t, g = sk::dbToLin (db);
                d *= g; w *= g;
            }
        }
        static double curve (int f) { static constexpr double c[kNumFx] = { 1.7, 1.7, 1.5, 1.2, 1.3, 1.3, 1.5, 1.0, 1.15, 1.0 }; return c[f]; }

        // an effect's Amount and its two dials, turned into the settings of its engine
        void laws (int f, double x, bool)
        {
            const double a = prm[(size_t) fxParam (f, oA)], b = prm[(size_t) fxParam (f, oB)];
            switch (f)
            {
                case fReverb:
                {   // Conflux's own: rt = 0.7 + 3.5 depth + 15 hold^2, size 0.5 + 1.2 depth. Depth up to 0.6 first, then Hold
                    const double depth = sk::clampd ((a - 0.7) / 3.5, 0.0, 0.75), hold = std::sqrt (std::max (0.0, a - 0.7 - 3.5 * depth) / 15.0);
                    e[cf::pVdDepth] = depth * 100.0; e[cf::pVdHold] = hold * 100.0; e[cf::pVdHunger] = 0.0; e[cf::pVdBloom] = 0.0; e[cf::pVdDark] = b; rev.widthSel = 0.6; rev.control (e, clk);
                    if (a < 0.7) rev.fdn.set (0.3 + 0.2 * a / 0.7, a, 14000.0 * std::pow (0.08, b * 0.01), 1.0);
                    break;
                }
                case fShimmer: e[cf::pAeRise] = b * (0.35 + 0.5 * x); e[cf::pAeShine] = b; e[cf::pAeDecay] = 100.0 * std::log (a / 0.6) / std::log (25.0); e[cf::pAeSize] = 60.0; e[cf::pAeDark] = 35.0; e[cf::pAePre] = 12.0; e[cf::pAeWidth] = 85.0; shim.control (e, clk); break;
                case fEcho:
                    e[cf::pEcSync] = 0.0; e[cf::pEcTime] = std::min (1600.0, kEchoBeats[std::clamp ((int) std::lround (a), 0, 8)] * 60000.0 / bpm); e[cf::pEcSpawn] = 0.0;
                    e[cf::pEcLife] = 15.0 + 0.8 * b; e[cf::pEcDrift] = L (2.0, 14.0, x); e[cf::pEcDecay] = L (10.0, 34.0, x); echo.control (e, clk); break;
                case fStutter:
                { static constexpr double dv[6] = { 0, 1, 4, 2, 5, 3 }; e[cf::pStDiv] = dv[std::clamp ((int) std::lround (a), 0, 5)]; e[cf::pStSlice] = 100.0; e[cf::pStPitch] = b; e[cf::pStTrig] = 0.0; e[cf::pStGate] = 25.0 * x; stut.control (e, clk); break; }
                case fGrains:
                    e[cf::pFgSize] = 100.0 * std::pow (std::max (0.0, a - 15.0) / 400.0, 1.0 / 1.6); e[cf::pFgPitch] = b; e[cf::pFgDensity] = L (45.0, 85.0, x); e[cf::pFgScatter] = L (12.0, 70.0, x); e[cf::pFgReverse] = std::max (0.0, 90.0 * (x - 0.45)); gr.control (e, clk); break;
                case fDirt:
                    e[cf::pCoMode] = 3.0; e[cf::pCoDrive] = 4.0 + 60.0 * std::pow (x, 1.4); e[cf::pCoFold] = b * (0.25 + 0.75 * x); e[cf::pCoRot] = 0.0; e[cf::pCoTone] = 100.0 * std::log (sk::clampd (a, 1200.0, 19200.0) / 1200.0) / std::log (16.0); dirt.c.control (e, clk); break;
                case fStrings:
                    e[cf::pRsBody] = b; e[cf::pRsKey] = prm[pKey]; e[cf::pRsScale] = prm[pScale]; e[cf::pRsRing] = 100.0 * std::log (a / 0.1) / std::log (80.0); e[cf::pRsDamp] = 35.0; e[cf::pRsSpread] = 65.0; e[cf::pRsDetune] = 12.0; e[cf::pRsExcite] = 65.0; str.control (e, clk); break;
                case fChoir:
                    e[cf::pMnVoices] = 100.0 * (a - 1.0) / 7.0; e[cf::pMnUnrest] = L (12.0, 75.0, x); e[cf::pMnSpread] = 85.0; e[cf::pMnLag] = L (20.0, 80.0, x); e[cf::pMnHarm] = b; e[cf::pMnScale] = prm[pScale]; e[cf::pMnDetune] = L (15.0, 45.0, x); choir.control (e, clk); break;
                case fSweep:  swp.set (a, x, b * 0.01); break;
                default:      filt.set (a, x, std::clamp ((int) std::lround (b), 0, 2)); break;
            }
        }

        double sr = 48000.0; std::array<float, kNumParams> prm {}; double e[cf::kNum] {}; cf::Clock clk;
        cf::VoidInv rev; cf::AetherInv shim; cf::EchoInv echo; cf::StammerInv stut; cf::FragInv gr; DirtFx dirt; cf::ResonInv str; cf::ManyInv choir; SweepFx swp; FilterFx filt;
        sk::Limiter lim;
        std::array<int, kPlaces> order { -1, -1, -1, -1 };
        std::array<double, kPlaces> gate {}, dg {}, wg {}, dStep {}, wStep {}, wetEnv {};
        std::array<double, kNumFx> xS {}, mv {}, eIn {}, eOut {}, setG {}, setT {}; double eK = 0.0001;
        double dkPk = 0.0, dkRef = 0.0, dkS = 0.9999, dkF = 0.999, inEnv = 0.0, duckEnv = 0.0, duckS = 0.0, outG = 1.0, intens = 1.0, inPk = 0.0, outPk = 0.0, xK = 0.05, gateStep = 0.05, envA = 0.01, envR = 0.001, dkA = 0.01, dkR = 0.001;
        sk::Allpass diff[2][3]; sk::Ring early; sk::Biquad hp[2], lp[2];
        double journeyV = -1.0, crowdL = 0.0, crowdR = 0.0, difS = 0.0, earlyS = 0.0, lcS = 20.0, hcS = 20000.0, lcMix = 0.0, hcMix = 0.0, rearS = 1.0, toneK = 0.002;
        float dkRel = -1.0f; bool rear = false;
        double bpm = 120.0, hostPpq = 0.0, free = 0.0; bool hostPlays = false, first = true; int ctl = 0, since = 0; unsigned int seedNow = 1;
    };

    // What the processor runs: one Dsp a channel pair (sk::PairMulti), and over them what has to be shared: the crowd, which sits round the
    // whole room, and the journey, which moves every pair's Intensity together.
    class Stage : public sk::PairMulti<Dsp, true>
    {
    public:
        using Base = sk::PairMulti<Dsp, true>;
        void prepare (double rate)
        {
            for (int p : { 3, 4 }) engine (p).setRear (true);       // the two rear pairs
            sr = rate; Base::prepare (rate); crowd.prepare (rate);
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = params()[i].def;
            resetOwn();
        }
        void reset() { resetOwn(); crowd.reset(); Base::reset(); }
        void setParams (const float* v)
        {
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = v[i];
            Base::setParams (v); crowd.setParams (v);
        }
        void setTransport (double b, double ppq, bool playing)
        {
            if (b > 20.0 && b < 999.0) bpm = b;
            hostPlays = playing; Base::setTransport (b, ppq, playing);       // (On Play is started in journeyStep: a render's first block brings this before the settings)
        }
        void processMulti (const double* in, int numIn, double* out)
        {
            const int n = numIn >= 8 ? 8 : (numIn >= 6 ? 6 : std::max (1, std::min (2, numIn)));
            double mono = 0.0, peak = 0.0; int heard = 0;
            for (int c = 0; c < n; ++c) { if (c == 3) continue; const double x = std::isfinite (in[c]) ? in[c] : 0.0; mono += x; peak = std::max (peak, std::abs (x)); ++heard; }
            mono /= (double) std::max (1, std::min (2, heard));      // a mono or stereo track as before; on surround every speaker's sound reaches the crowd
            journeyStep (peak);
            double cb[8]; crowd.process (mono, n, cb);
            static const int a[5] = { 0, 2, 3, 4, 6 }, b[5] = { 1, -1, -1, 5, 7 };
            for (int p = 0; p < 5; ++p) { engine (p).setJourney (jv); engine (p).setCrowdIn (cb[a[p]], b[p] >= 0 && n >= 2 ? cb[b[p]] : 0.0); }
            Base::processMulti (in, numIn, out);
        }
        void process (double inL, double inR, double* out) { const double i2[2] = { inL, inR }; processMulti (i2, 2, out); }
        void fillView (View& v) const
        {
            Base::fillView (v); crowd.fillView (v.crowdLvl, v.crowdAng, v.crowdN, v.menace, v.crowdOut);
            v.journeyOn = mode() > 0; v.journey = mode() > 0 && running ? (float) std::min (1.0, jT / duration()) : 0.0f;
            v.intensity = (float) (engine (0).intensityNow() * 100.0);
        }

    private:
        int mode() const { return std::clamp ((int) std::lround (prm[pJMode]), 0, 2); }
        double duration() const { return std::max (0.1, prm[pJBars] * 4.0 * 60.0 / bpm); }
        void resetOwn() { jT = 0.0; running = false; env = 0.0; quiet = 0; armed = true; jv = -1.0; wasPlaying = false; }
        void journeyStep (double peak)
        {
            if (hostPlays && ! wasPlaying && mode() == 1) { jT = 0.0; running = true; }
            wasPlaying = hostPlays;
            env += (peak - env) * (peak > env ? 0.01 : 0.0005);
            if (env > 0.04 && armed) { armed = false; if (mode() == 2) { jT = 0.0; running = true; } }
            if (env < 0.015) { if (quiet <= (int) (0.25 * sr)) ++quiet; else armed = true; } else quiet = 0;
            if (mode() == 0) { jv = -1.0; running = false; return; }
            if (! running) { jv = prm[pJFrom]; return; }
            jT += 1.0 / sr;
            const double u = std::min (1.0, jT / duration()), e = std::pow (u, std::exp ((0.5 - prm[pJCurve] * 0.01) * 2.0));
            jv = prm[pJFrom] + (prm[pJTo] - prm[pJFrom]) * e;
        }

        Crowd crowd; std::array<float, kNumParams> prm {};
        double sr = 48000.0, bpm = 120.0, jT = 0.0, env = 0.0, jv = -1.0; int quiet = 0; bool armed = true, running = false, wasPlaying = false, hostPlays = false;
    };
}
