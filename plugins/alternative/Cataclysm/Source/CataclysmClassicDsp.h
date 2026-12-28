#pragma once

// The engine of Cataclysm 2.x, kept whole and unchanged: sessions and presets made with 2.x play on it, bit for bit (CataclysmDsp.h picks the
// engine). Do not tune it. Known and left on purpose: with Drop up, the cooldown of a hit sits inside a comment further down, so the drop
// restarts for as long as a hit lasts; putting it right would change old sessions.

// Cataclysm 2.0 DSP (plain C++, no JUCE, no allocation in process()): an FX that adds low end and weight to the sound that goes through it.
// Nothing is played on top of the sound. Everything added is made from the sound's own low band:
//
//   split     - the sound is split at Low Band Top by a Linkwitz-Riley crossover (two cascaded 2nd-order Butterworth filters each way: the
//               two halves add back to the same loudness at every frequency, only the phase turns once round near the crossover). Above
//               the crossover nothing is touched but that phase; below it is what Cataclysm works on.
//   Sub       - an analogue-style octave divider: the lows (below Sub Source) are read by a Schmitt trigger, a flip-flop toggles on every
//               rising crossing (a square at half the pitch), a 4-pole low-pass at Sub Tone rounds it, and the level follows the sound's
//               own low-band level (so it is silent when the sound is, and gated below Sub Gate). The second octave is a second flip-flop.
//   Harmonics - the low band is level-normalised, bent (a full-wave rectifier for the octave above, a cubic for the fifth above it),
//               band-passed (60 Hz .. Harmonic Top) and scaled back by the level: the ear hears the missing fundamental.
//   Body      - a low shelf at Body Freq on the low band (what the shelf adds is what is mixed in).
//   Punch     - the attack of the lows (a fast follower over a slow one) adds a copy of the low band's own waveform on the hit.
//   Drop      - optional: on a hit, a short tone that falls onto Drop Pitch (the only part that is made, not taken).
//   low bus   - Dry Lows (the sound's own lows) + all of the above x Amount -> Tight (a compressor on the whole low band) -> Saturation
//               (parallel soft clip). Lows Mono puts the low band in the centre.
//   low limit - the low bus alone goes through a true-peak look-ahead limiter (4 ms) set below the Ceiling, and the highs wait the same 4 ms, so
//               the weight never makes the limiter take the highs down with it.
//   output    - highs + low bus, Output, a bass-safe true-peak limiter at the Ceiling (a safety net: it rarely works). Solo Added gives
//               what it adds to the low band.
// A 12-band analyser of the input and the output (25 .. 320 Hz) feeds the window.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "CataclysmClassic.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace cat2
{
    class Dsp
    {
    public:
        struct View
        {
            std::array<float, kBands> specIn {}, specOut {};   // dB
            float sub = 0, harm = 0, body = 0, punch = 0, drop = 0;   // what each part is adding now (0..1)
            float subHz = 0, gr = 0, tightGr = 0;
            int hits = 0;
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            limiter.prepareBassSafe (sr);
            lowLim.prepare (sr, 4.0, 150.0, true);
            dlen = lowLim.latency() + 1;
            for (auto* d : { &dHiL, &dHiR, &dLoL, &dLoR }) d->assign ((size_t) dlen, 0.0);
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = kParams[i].def;
            last.fill (-1.0e9f);
            cOut = sk::timeCoef (0.010, sr);
            for (int b = 0; b < kBands; ++b)
            {
                for (auto* a : { &anIn[(size_t) b], &anOut[(size_t) b] }) a->bp.bandpass (sr, kBandHz[b], 2.6);
            }
            cSpec = 1.0 - std::exp (-1.0 / (0.12 * sr));
            cPk = std::exp (-1.0 / (0.15 * sr));
            envDet.set (sr, 0.003, 0.05); envH.set (sr, 0.005, 0.04);
            fast.set (sr, 0.0003, 0.012); slow.set (sr, 0.025, 0.15);
            subEnvA = sk::timeCoef (0.004, sr); subEnvR = sk::timeCoef (0.06, sr);
            dirty = true;
            reset();
        }

        void reset()
        {
            for (auto& f : lp) { f[0].reset(); f[1].reset(); }
            for (auto& f : hp) { f[0].reset(); f[1].reset(); }
            for (auto* f : { &subLp, &subHp, &hHp, &hPostHp, &shelf, &dcHp }) f->reset();
            for (auto& f : subRound) { f[0].reset(); f[1].reset(); }
            for (auto& f : hPostLp) f.reset();
            for (auto& a : anIn) { a.bp.reset(); a.e = 0.0; }
            for (auto& a : anOut) { a.bp.reset(); a.e = 0.0; }
            limiter.reset(); lowLim.reset(); dpos = 0;
            for (auto* d : { &dHiL, &dHiR, &dLoL, &dLoR }) std::fill (d->begin(), d->end(), 0.0);
            envDet.v = envH.v = fast.v = slow.v = 0.0;
            subHi = false; flip1 = flip2 = false; subLevel = 0.0; gateG = 0.0; punchEnv = 0.0;
            dropT = 99.0; dropPh = 0.0; dropAmp = 0.0; cool = 0; hits = 0;
            tightEnv = 0.0; tightG = 1.0; outG = tOut; pkH = 0.0;
            zeroCross = 0; sinceCross = 0; subHz = 0.0;
            vSub = vHarm = vBody = vPunch = vDrop = 0.0;
        }

        int getLatencySamples() const { return limiter.latency() + lowLim.latency(); }
        int maxLatencySamples() const { return getLatencySamples(); }
        void setOutput (sk::OutMode, double) {}
        void regenerate (unsigned int) {}
        void command (int) {}
        void setTransport (double, double, bool) {}

        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;
            dirty = false;
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = v[i];
            amount = (double) v[pAmount] * 0.01;
            gSub = (double) v[pSub] * 0.01; gHarm = (double) v[pHarm] * 0.01;
            bodyDb = (double) v[pBody]; gPunch = (double) v[pPunch] * 0.01;
            tight = (double) v[pTight] * 0.01; sat = (double) v[pSat] * 0.01;
            subOct = std::max (0, std::min (2, (int) std::lround (v[pSubOct])));
            subShape = std::max (0, std::min (5, (int) std::lround (v[pSubShape])));
            gateLin = sk::dbToLin (v[pSubGate]);
            colour = (double) v[pHarmColour] * 0.01;
            gDrop = (double) v[pDrop] * 0.01; dropF = (double) v[pDropFreq]; dropLen = (double) v[pDropTime]; dropSens = (double) v[pDropSens] * 0.01;
            dryG = v[pDryLows] <= -59.9f ? 0.0 : sk::dbToLin (v[pDryLows]);
            mono = v[pMono] > 0.5f; listen = v[pListen] > 0.5f;
            tOut = sk::dbToLin (v[pOutput]);
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));
            ceilLin = sk::dbToLin (v[pCeiling]); lowLim.setCeiling (ceilLin);
            // the filters (set here, not every sample)
            const double cross = (double) v[pCross];
            for (auto& f : lp) { f[0].lowpass (sr, cross, 0.7071); f[1].lowpass (sr, cross, 0.7071); }
            for (auto& f : hp) { f[0].highpass (sr, cross, 0.7071); f[1].highpass (sr, cross, 0.7071); }
            subLp.lowpass (sr, (double) v[pSubSource], 0.7071); subHp.highpass (sr, 28.0, 0.7071);
            for (auto& f : subRound) { f[0].lowpass (sr, (double) v[pSubTone], 0.62); f[1].lowpass (sr, (double) v[pSubTone] * 1.05, 0.9); }
            {   // the shaped sub: Sub Tone still limits the brightness, by a factor per shape
                static const double k[6] = { 1.0, 1.6, 2.5, 3.5, 3.5, 4.0 }, g[6] = { 1.0, 1.2, 1.1, 1.5, 0.75, 0.85 };
                const double fc = std::min (900.0, (double) v[pSubTone] * k[subShape]);
                for (auto& f : shapeLp) { f[0].lowpass (sr, fc, 0.62); f[1].lowpass (sr, fc * 1.05, 0.9); }
                shapeGain = g[subShape];
            }
            hHp.highpass (sr, 30.0, 0.7071);
            hPostHp.highpass (sr, 62.0, 0.7071);
            for (auto& f : hPostLp) f.lowpass (sr, (double) v[pHarmTop], 0.7071);
            shelf.lowShelf (sr, (double) v[pBodyFreq], bodyDb);
            dcHp.highpass (sr, 18.0, 0.7071);
            tightRatio = 1.0 + 3.0 * tight;
        }

        inline void process (double inL, double inR, double* out)
        {
            // ---- the split
            const double lowL = lp[0][1].process (lp[0][0].process (inL)), lowR = lp[1][1].process (lp[1][0].process (inR));
            const double highL = hp[0][1].process (hp[0][0].process (inL)), highR = hp[1][1].process (hp[1][0].process (inR));
            const double mLow = 0.5 * (lowL + lowR), mIn = 0.5 * (inL + inR);

            // ---- listening: the levels the parts follow
            const double F = fast.process (mLow), S = slow.process (mLow);
            const double ratio = F / (S + 1.0e-6);
            const double active = smooth01 (S, 0.0015, 0.006);   // the low band has something in it

            // ---- Sub: an octave divider
            double subOut = 0.0;
            {
                const double det = subHp.process (subLp.process (mIn));
                const double eD = envDet.process (det);
                const double th = std::max (2.0e-5, 0.22 * eD);
                if (! subHi) { if (det > th) { subHi = true; flip1 = ! flip1; if (flip1) { flip2 = ! flip2; ph1 = 0.0; if (flip2) ph2 = 0.0; } markCross(); } }
                else if (det < -th) subHi = false;
                ++sinceCross;
                const double q1 = flip1 ? 1.0 : -1.0, q2 = flip2 ? 1.0 : -1.0;
                const double s1 = subRound[0][1].process (subRound[0][0].process (q1)), s2 = subRound[1][1].process (subRound[1][0].process (q2));
                double tone = subOct == 0 ? s1 : (subOct == 1 ? s2 : 0.72 * (s1 + s2));
                if (subShape > 0)
                {
                    // the divider's own phase: one cycle of the sub is two input cycles (octave 1) or four (octave 2), restarted at the flip-flop's rising edge
                    ph1 += dph1; if (ph1 >= 1.0) ph1 -= 1.0;
                    ph2 += 0.5 * dph1; if (ph2 >= 1.0) ph2 -= 1.0;
                    const double w1 = shapeLp[0][1].process (shapeLp[0][0].process (shapeAt (ph1))), w2 = shapeLp[1][1].process (shapeLp[1][0].process (shapeAt (ph2)));
                    tone = shapeGain * (subOct == 0 ? w1 : (subOct == 1 ? w2 : 0.72 * (w1 + w2)));
                }
                subLevel += (eD - subLevel) * (eD > subLevel ? (1.0 - subEnvA) : (1.0 - subEnvR));
                const double gt = std::max (0.0, std::min (1.0, (eD / gateLin - 1.0)));
                gateG += (gt * gt * (3.0 - 2.0 * gt) - gateG) * 0.004;
                subOut = dcHp.process (tone * subLevel * gateG * (1.0 / 1.2));
            }

            // ---- Harmonics: bend the level-normalised low band, then band-pass
            double harmOut = 0.0;
            {
                const double hb = hHp.process (mLow);
                const double eH = envH.process (hb);
                const double xn = std::max (-1.4, std::min (1.4, hb / std::max (eH, 1.0e-5) * 0.92));
                const double w = 0.5 * (colour + 1.0);
                const double y2 = (std::abs (xn) - 0.64) * 1.6;                 // the octave above
                const double y3 = (xn * xn * xn - 0.75 * xn) * 2.2;              // the fifth above that (the fundamental taken out)
                double y = ((1.0 - w) * y2 + w * y3) * eH;
                y = hPostHp.process (y); for (auto& f : hPostLp) y = f.process (y);
                harmOut = y * smooth01 (eH, 0.0008, 0.004);
            }

            // ---- Body, Punch, Drop
            const double bodyOut = shelf.process (mLow) - mLow;
            const double tr = std::max (0.0, std::min (1.0, (ratio - 1.15) / 1.5));
            punchEnv += (tr - punchEnv) * (tr > punchEnv ? 0.04 : 0.0016);
            const double punchOut = mLow * punchEnv * active;
            double dropOut = 0.0;
            {
                if (cool > 0) --cool;
                const double thr = 3.2 - 2.0 * dropSens, minF = 0.004 + (1.0 - dropSens) * 0.03;
                if (gDrop > 0.0 && cool == 0 && ratio > thr && F > minF)
                {
                    dropT = 0.0; dropPh = 0.0; dropAmp = std::max (0.05, std::min (1.0, F * 2.2));   // (it follows the level of the hit) cool = (int) (0.12 * sr); ++hits;
                }
                else if (gDrop <= 0.0 && cool == 0 && ratio > 2.6 && F > 0.02) { cool = (int) (0.12 * sr); ++hits; }
                if (dropT < 12.0)
                {
                    const double f = dropF * (1.0 + 1.8 * std::exp (-dropT / 0.07));
                    dropPh += f / sr; if (dropPh >= 1.0) dropPh -= 1.0;
                    const double env = dropAmp * std::exp (-dropT / (dropLen / 3.5)) * std::min (1.0, dropT / 0.003);
                    dropOut = std::sin (6.28318530718 * dropPh) * env * 0.8;
                    dropT += 1.0 / sr;
                }
            }

            // ---- the low bus
            const double wetSub = subOut * gSub * 1.35, wetHarm = harmOut * gHarm * 1.0, wetBody = bodyOut, wetPunch = punchOut * gPunch * 1.4, wetDrop = dropOut * gDrop;
            const double added = amount * (wetSub + wetHarm + wetBody + wetPunch + wetDrop);
            double busL = (mono ? mLow : lowL) * dryG + added, busR = (mono ? mLow : lowR) * dryG + added;
            // Tight: a compressor on the whole low band
            double grDb = 0.0;
            if (tight > 0.001)
            {
                const double lvl = 0.5 * (std::abs (busL) + std::abs (busR));
                tightEnv += (lvl * lvl - tightEnv) * (1.0 - std::exp (-1.0 / (0.03 * sr)));
                const double dbv = 10.0 * std::log10 (tightEnv + 1.0e-12);
                const double over = dbv - (-20.0);
                grDb = over > 0.0 ? over * (1.0 - 1.0 / tightRatio) : 0.0;
                // (the make-up is half of what the compressor takes off at the threshold, so tightening does not thin the low end out)
                const double tg = std::pow (10.0, (-grDb + 10.0 * (1.0 - 1.0 / tightRatio)) / 20.0);
                tightG += (tg - tightG) * (tg < tightG ? (1.0 - std::exp (-1.0 / (0.008 * sr))) : (1.0 - std::exp (-1.0 / (0.12 * sr))));
                busL *= tightG; busR *= tightG;
            }
            if (sat > 0.001)
            {
                const double d = 1.0 + 6.0 * sat;
                busL = (1.0 - sat) * busL + sat * std::tanh (d * busL) / d;
                busR = (1.0 - sat) * busR + sat * std::tanh (d * busR) / d;
            }
            // the low bus alone is limited, to what the ceiling leaves over after the highs' own peaks; the highs and the dry lows wait for it
            const double pkNow = std::max (std::abs (highL), std::abs (highR));
            pkH = pkNow > pkH ? pkNow : pkH * cPk;
            lowLim.setCeiling (std::max (0.25 * ceilLin, ceilLin - 0.7 * pkH));
            double lio[2] = { busL, busR };
            lowLim.process (lio, 2);
            dHiL[(size_t) dpos] = highL; dHiR[(size_t) dpos] = highR; dLoL[(size_t) dpos] = lowL; dLoR[(size_t) dpos] = lowR;
            if (++dpos >= dlen) dpos = 0;
            const double hL = dHiL[(size_t) dpos], hR = dHiR[(size_t) dpos], lL = dLoL[(size_t) dpos], lR = dLoR[(size_t) dpos];
            double oL = hL + lio[0], oR = hR + lio[1];
            if (listen) { oL -= hL + lL; oR -= hR + lR; }   // what it adds to the low band (the dry sound, put back together, taken away)

            // ---- the output
            outG += (tOut - outG) * (1.0 - cOut);
            double io[2] = { oL * outG, oR * outG };
            limiter.process (io, 2);
            out[0] = std::isfinite (io[0]) ? io[0] : 0.0; out[1] = std::isfinite (io[1]) ? io[1] : 0.0;
            for (int i = 2; i < sk::MaxOut; ++i) out[i] = 0.0;

            // ---- the picture
            const double mOut = 0.5 * (oL + oR);
            for (int b = 0; b < kBands; ++b)
            {
                const double xi = anIn[(size_t) b].bp.process (mIn), xo = anOut[(size_t) b].bp.process (mOut);
                anIn[(size_t) b].e += (xi * xi - anIn[(size_t) b].e) * cSpec; anOut[(size_t) b].e += (xo * xo - anOut[(size_t) b].e) * cSpec;
            }
            auto lv = [] (double x) { return (float) std::min (1.0, std::abs (x) * 3.0); };
            vSub += (std::abs (wetSub * amount) - vSub) * 0.002; vHarm += (std::abs (wetHarm * amount) - vHarm) * 0.002; vBody += (std::abs (wetBody * amount) - vBody) * 0.002;
            vPunch += (std::abs (wetPunch * amount) - vPunch) * 0.002; vDrop += (std::abs (wetDrop * amount) - vDrop) * 0.002;
            vGr = grDb;
            (void) lv;
        }

        void fillView (View& vw) const
        {
            auto db = [] (double e) { return (float) (10.0 * std::log10 (e + 1.0e-12)); };
            for (int b = 0; b < kBands; ++b) { vw.specIn[(size_t) b] = db (anIn[(size_t) b].e); vw.specOut[(size_t) b] = db (anOut[(size_t) b].e); }
            auto lvl = [] (double x) { return (float) std::min (1.0, x * 4.0); };
            vw.sub = lvl (vSub); vw.harm = lvl (vHarm); vw.body = lvl (vBody); vw.punch = lvl (vPunch); vw.drop = lvl (vDrop);
            vw.gr = (float) (-20.0 * std::log10 (std::max (1.0e-4, limiter.gainReduction())));
            vw.tightGr = (float) vGr; vw.hits = hits;
            vw.subHz = subHz > 0.0 ? (float) subHz : 0.0f;
        }

    private:
        // one cycle of the chosen sub waveform at phase p (0..1)
        double shapeAt (double p) const
        {
            switch (subShape)
            {
                case 1: return std::sin (6.283185307179586 * p);
                case 2: return p < 0.5 ? 4.0 * p - 1.0 : 3.0 - 4.0 * p;
                case 3: return 2.0 * p - 1.0;
                case 4: return p < 0.5 ? 1.0 : -1.0;
                default: return p < 0.25 ? 1.0 : -1.0;
            }
        }
        static double smooth01 (double x, double a, double b) { const double t = std::max (0.0, std::min (1.0, (x - a) / (b - a))); return t * t * (3.0 - 2.0 * t); }

        // the rate of the divider's input crossings, for the display (half of it is the sub's pitch)
        void markCross()
        {
            if (sinceCross > 0)
            {
                const double hz = sr / (double) sinceCross;
                if (hz > 15.0 && hz < 400.0) { tin += ((double) sinceCross - tin) * (tin > 0.0 ? 0.3 : 1.0); dph1 = 0.5 / tin; }
                if (hz > 15.0 && hz < 400.0) subHz += (0.5 * hz - subHz) * (subHz > 0.0 ? 0.15 : 1.0);
            }
            sinceCross = 0;
        }

        struct An { sk::Biquad bp; double e = 0.0; };

        double sr = 48000.0;
        sk::Limiter limiter, lowLim;
        std::vector<double> dHiL, dHiR, dLoL, dLoR;
        int dlen = 1, dpos = 0;
        double ceilLin = 0.89, pkH = 0.0, cPk = 0.9998;
        sk::Env envDet, envH, fast, slow;
        std::array<float, kNumParams> prm {}, last {};
        std::array<std::array<sk::Biquad, 2>, 2> lp {}, hp {};
        sk::Biquad subLp, subHp, hHp, hPostHp, shelf, dcHp;
        std::array<std::array<sk::Biquad, 2>, 2> subRound {};
        std::array<sk::Biquad, 2> hPostLp {};
        std::array<std::array<sk::Biquad, 2>, 2> shapeLp {};
        double ph1 = 0.0, ph2 = 0.0, dph1 = 0.0, tin = 0.0, shapeGain = 1.0;
        std::array<An, kBands> anIn {}, anOut {};
        double amount = 1.0, gSub = 0.55, gHarm = 0.35, bodyDb = 3.0, gPunch = 0.25, tight = 0.2, sat = 0.15, gateLin = 0.005, colour = 0.0;
        double gDrop = 0.0, dropF = 50.0, dropLen = 0.4, dropSens = 0.6, dryG = 1.0, tOut = 1.0, outG = 1.0, cOut = 0.99, cSpec = 0.0002;
        double tightRatio = 2.0, tightEnv = 0.0, tightG = 1.0, subLevel = 0.0, gateG = 0.0, punchEnv = 0.0, subEnvA = 0.9, subEnvR = 0.999;
        double dropT = 99.0, dropPh = 0.0, dropAmp = 0.0, subHz = 0.0, vSub = 0, vHarm = 0, vBody = 0, vPunch = 0, vDrop = 0, vGr = 0;
        int subOct = 0, subShape = 0, cool = 0, hits = 0, zeroCross = 0, sinceCross = 0;
        bool subHi = false, flip1 = false, flip2 = false, mono = true, listen = false, dirty = true;
    };
}
