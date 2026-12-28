#pragma once

// Cataclysm 3.0's engine (plain C++, no JUCE, no allocation in process()): one amount makes any sound heavier.
//
// "Heavier" is more low end for the same loudness. At every moment the engine compares the low band (under 120 Hz) with the body (120 to about
// 1200 Hz; hiss and "s" sounds count little), moves that balance toward "deep" by the dial, and fills the gap with what suits the sound:
//
//   Body    - a wide first-order lift under 260 Hz (every sound)
//   Thump   - the sound's own hits: its body, rectified, band-passed at 38 to 80 Hz (a sound with no clear note and few lows)
//   Octave  - a sine one, two or three octaves under the note the sound holds, read by a divider (a clear note, few lows)
//   Deep    - a sound that is deep already gets no layer: its own lows are lifted (up to 6 dB) and their tail is held up (up to 7 dB)
//   Top     - the highs ease down, 3 dB at 100 %
//   Hold    - the K-weighted loudness is held to the input's, less 30 % of what that takes off (1.5 dB at most), so a full mix does not go dull
//
// All channels share one decision and one level hold (the image stays put); each pair makes its layer from its own sound. The LFE counts as low
// end and only follows the level hold. At 0 the output is the input, delayed. The balance has a memory of about 0.1 s and the level hold of 1 s:
// nothing is learnt, so a passage renders the same wherever playback starts (give or take the octave's phase in a dense mix).
//
// The layer is made and added in step with the sound. Do not make the sound wait for it (4 ms was tried, to bring the thump closer to the hit):
// a voice's own lows then cancel with the layer and the low end goes down.

#include "SkDsp.h"
#include "SkSpatial.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace cat
{
    class Heavy
    {
    public:
        // what it is doing, for the window's sentence
        enum Doing { silent, untouched, fromHits, octave, liftingLows, deepSound, pureLow };
        struct View { float in = 0.0f, out = 0.0f; int doing = silent; float octaveHz = 0.0f; };   // in, out: 0 light .. 1 heavy

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            limiter.prepareBassSafe (sr);
            for (auto& p : pairs) p.prepare (sr);
            for (auto& k : kIn) k.prepare (sr);
            for (auto& k : kOut) k.prepare (sr);
            eKi.set (sr, 0.01, 1.0); eKo.set (sr, 0.01, 1.0); ePkL.set (sr, 0.002, 0.5);
            cSlow = coef (0.08); cTail = coef (0.04); cHold = coef (0.02); cMean = coef (0.02); cDial = coef (0.02); cOut = coef (0.010);
            gOpen = coef (0.0007); gShut = coef (0.0104);
            cSee = coef (0.4); cSay = coef (0.25);
            for (auto* s : { &seeIn, &seeOut }) s->prepare (sr);
            first = true;
            reset();
        }

        void reset()
        {
            limiter.reset();
            for (auto& p : pairs) p.reset();
            for (auto& k : kIn) k.reset();
            for (auto& k : kOut) k.reset();
            eKi.v = eKo.v = ePkL.v = mKi = mKo = 0.0;
            for (auto* s : { &seeIn, &seeOut }) s->reset();
            gate = 0.0; gTail = gLift = hold = 1.0; tick = 0;
            tGate = 0.0; tTail = tLift = 1.0; tHold = 1.0; want = 0.0; deep = 0.0;
            sHits = sOct = sDeep = 0.0; eLfe = 0.0;
            first = true;
        }

        int latency() const { return limiter.latency(); }

        void set (double heavier01, double outputDb, double ceilingDb, bool hearAdded)
        {
            tDial = std::max (0.0, std::min (1.0, heavier01));
            tOut = sk::dbToLin (outputDb); ceil = sk::dbToLin (ceilingDb); tSolo = hearAdded ? 1.0 : 0.0;
            if (first) { dial = tDial; out = tOut; solo = tSolo; shape(); first = false; }
        }

        // n = 2 (L R), 6 or 8 channels in kit order: L R C LFE Ls Rs Lsr Rsr
        inline void process (const double* in, int n, double* io)
        {
            const int np = n >= 8 ? 4 : (n >= 6 ? 3 : 1);
            const bool lfe = n >= 6;

            // ---- the dial glides (20 ms)
            if (dial != tDial) { dial += (tDial - dial) * cDial; if (std::abs (dial - tDial) < 1.0e-5) dial = tDial; shape(); }

            // ---- listening
            double low = 0.0, body = 0.0;
            for (int p = 0; p < np; ++p) { pairs[(size_t) p].listen (in[kA[p]], in[kB[p]]); low += pairs[(size_t) p].low(); body += pairs[(size_t) p].body(); }
            double lowLfe = 0.0;
            if (lfe) { eLfe += (in[3] * in[3] * 0.5 - eLfe) * (in[3] * in[3] * 0.5 > eLfe ? pairs[0].eLow.a : pairs[0].eLow.r); lowLfe = eLfe; }
            const double pkL = ePkL.process (low + lowLfe);

            // ---- deciding (every 8 samples)
            if (--tick < 0) { tick = kEvery - 1; decide (low + lowLfe, body, pkL); }
            gate += (tGate - gate) * (tGate > gate ? gOpen : gShut);
            gTail += (tTail - gTail) * (tTail > gTail ? cSlow : cTail);
            gLift += (tLift - gLift) * cSlow;
            const double lows = gTail * gLift - 1.0;

            // ---- making: each pair from its own sound
            double kp = 0.0, kq = 0.0, y[kSlots] {}, dry[kSlots] {};
            for (int p = 0; p < np; ++p)
            {
                auto& q = pairs[(size_t) p];
                const double layer = q.layer (np == 1 ? want : want * q.share, dial);
                const int a = kA[p], b = kB[p];
                for (int s = 0; s < (a == b ? 1 : 2); ++s)
                {
                    const int c = s == 0 ? a : b;
                    dry[c] = in[c];
                    const double lw = q.lw[s], bd = q.bodyLp[s].process (in[c]), dk = q.topLp[s].process (in[c]);
                    y[c] = dry[c] + gBody * bd - gTop * (dry[c] - dk) + lows * lw + layer;
                    const double ki = kIn[(size_t) c].process (dry[c]), ko = kOut[(size_t) c].process (y[c]);
                    kp += ki * ki; kq += ko * ko;
                }
            }
            if (lfe) y[3] = dry[3] = in[3];
            mKi += (kp - mKi) * cMean; mKo += (kq - mKo) * cMean;                                     // (the mean first: a bright, peaky sound is not louder than its power)
            kp = eKi.process (mKi); kq = eKo.process (mKo);
            if (tick == 0) tHold = holdGain ((kp + 1.0e-10) / (kq + 1.0e-10));
            hold += (tHold - hold) * cHold;

            // ---- out
            out += (tOut - out) * cOut; solo += (tSolo - solo) * cOut;
            if (std::abs (solo - tSolo) < 1.0e-6) solo = tSolo;
            if (std::abs (out - tOut) < 1.0e-9) out = tOut;
            const bool untouchedNow = dial <= 0.0 && out <= 1.0 && solo <= 0.0;
            if (untouchedNow) hold = 1.0;
            limiter.setCeiling (untouchedNow ? 1000.0 : ceil);
            double mi = 0.0, mo = 0.0;
            for (int c = 0; c < n; ++c)
            {
                const double w = y[c] * hold;
                io[c] = (solo > 0.0 ? w - solo * dry[c] * hold : w) * out;
                mi += dry[c]; mo += w;
            }
            limiter.process (io, n);
            for (int c = 0; c < n; ++c) if (! std::isfinite (io[c])) io[c] = 0.0;


            // ---- the picture
            seeIn.process (mi, cSee); seeOut.process (mo, cSee);
        }

        void fillView (View& v) const
        {
            v.in = seeIn.place(); v.out = dial <= 0.0 ? v.in : seeOut.place();
            const double lvl = 10.0 * std::log10 (seeIn.low + seeIn.rest + 1.0e-14);
            v.octaveHz = (float) (pairs[0].dph * sr);
            if (lvl < -75.0) v.doing = silent;
            else if (dial <= 0.0) v.doing = untouched;
            else if (sDeep > 0.5) v.doing = seeIn.rest < seeIn.low * 0.002 ? pureLow : deepSound;
            else if (std::max (sHits, sOct) < 0.35) v.doing = liftingLows;
            else v.doing = sOct > sHits ? octave : fromHits;
        }

        double holdDb() const { return 20.0 * std::log10 (std::max (1.0e-4, hold)); }   // for tests
        double limiterGain() const { return limiter.gainReduction(); }

    private:
        static constexpr int kSlots = 8, kEvery = 8;
        static constexpr int kA[4] = { 0, 2, 4, 6 }, kB[4] = { 1, 2, 5, 7 };   // (L R) (C) (Ls Rs) (Lsr Rsr)

        double coef (double seconds) const { return 1.0 - std::exp (-1.0 / (seconds * sr)); }
        static double db (double power) { return 10.0 * std::log10 (power + 1.0e-14); }
        static double clamp (double x, double a, double b) { return std::max (a, std::min (b, x)); }

        struct Follow   // a follower of power
        {
            double a = 0.0, r = 0.0, v = 0.0;
            void set (double sr, double attack, double release) { a = 1.0 - std::exp (-1.0 / (attack * sr)); r = 1.0 - std::exp (-1.0 / (release * sr)); }
            inline double process (double p) { v += (p - v) * (p > v ? a : r); return v; }
        };
        struct Pole
        {
            double c = 0.0, z = 0.0;
            void set (double sr, double hz) { c = 1.0 - std::exp (-6.283185307179586 * hz / sr); }
            inline double process (double x) { z += c * (x - z); return z; }
        };
        struct KWeight   // BS.1770, as SkMeter.h
        {
            sk::Biquad shelf, hp;
            void prepare (double sr)
            {
                const double pi = 3.14159265358979323846;
                {
                    const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196, K = std::tan (pi * f0 / sr), Vh = std::pow (10.0, G / 20.0), Vb = std::pow (Vh, 0.4996667741545416), a0 = 1.0 + K / Q + K * K;
                    shelf.b0 = (Vh + Vb * K / Q + K * K) / a0; shelf.b1 = 2.0 * (K * K - Vh) / a0; shelf.b2 = (Vh - Vb * K / Q + K * K) / a0;
                    shelf.a1 = 2.0 * (K * K - 1.0) / a0; shelf.a2 = (1.0 - K / Q + K * K) / a0;
                }
                {
                    const double f0 = 38.13547087602444, Q = 0.5003270373238773, K = std::tan (pi * f0 / sr), a0 = 1.0 + K / Q + K * K;
                    hp.b0 = 1.0; hp.b1 = -2.0; hp.b2 = 1.0; hp.a1 = 2.0 * (K * K - 1.0) / a0; hp.a2 = (1.0 - K / Q + K * K) / a0;
                }
                reset();
            }
            void reset() { shelf.reset(); hp.reset(); }
            inline double process (double x) { return hp.process (shelf.process (x)); }
        };

        // One pair of channels: its two bands, the note it holds, its thump and its layer.
        struct Pair
        {
            void prepare (double rate)
            {
                sr = rate;
                for (int s = 0; s < 2; ++s)
                {
                    for (auto& f : lo[s]) f.lowpass (sr, 120.0, 0.7071);
                    for (auto& f : hi[s]) f.highpass (sr, 120.0, 0.7071);
                    drvLp[s].set (sr, 1200.0); bodyLp[s].set (sr, 260.0); topLp[s].set (sr, 4000.0);
                }
                det[0].highpass (sr, 45.0, 0.7071); det[1].lowpass (sr, 170.0, 0.7071); det[2].lowpass (sr, 170.0, 0.7071); det[3].lowpass (sr, 400.0, 0.7071);
                thump[0].highpass (sr, 38.0, 0.7071); thump[1].highpass (sr, 38.0, 0.7071); thump[2].lowpass (sr, 72.0, 0.7071); thump[3].lowpass (sr, 80.0, 0.7071);
                layLp.lowpass (sr, 240.0, 0.7071); layHp.highpass (sr, 28.0, 0.7071);
                eLow.set (sr, 0.006, 0.09); eBody.set (sr, 0.004, 0.08); eThump.set (sr, 0.006, 0.08); eDet.set (sr, 0.004, 0.06);
                eFast.set (sr, 0.001, 0.03); eSlow.set (sr, 0.03, 0.2);
                cGain = 1.0 - std::exp (-1.0 / (0.006 * sr)); cConf = 1.0 - std::exp (-1.0 / (0.0139 * sr)); cLost = 1.0 - std::exp (-1.0 / (0.0104 * sr));
                reset();
            }
            void reset()
            {
                for (int s = 0; s < 2; ++s) { for (auto& f : lo[s]) f.reset(); for (auto& f : hi[s]) f.reset(); drvLp[s].z = bodyLp[s].z = topLp[s].z = 0.0; lw[s] = 0.0; }
                for (auto& f : det) f.reset();
                for (auto& f : thump) f.reset();
                layLp.reset(); layHp.reset();
                for (auto* e : { &eLow, &eBody, &eThump, &eDet, &eFast, &eSlow }) e->v = 0.0;
                up = on = false; fresh = true; since = period = 0.0; jitter = 1.0; conf = tConf = 0.0; ph = dph = 0.0; oct = 1; gT = gO = eS = 0.0; punch = 0.0; share = 1.0; t = tl = 0.0;
            }

            double low() const { return eLow.v; }
            double body() const { return eBody.v; }

            inline void listen (double l, double r)
            {
                const double x[2] = { l, r }; double dv[2];
                for (int s = 0; s < 2; ++s)
                {
                    lw[s] = lo[s][1].process (lo[s][0].process (x[s]));
                    dv[s] = drvLp[s].process (hi[s][1].process (hi[s][0].process (x[s])));
                }
                eLow.process (0.5 * (lw[0] * lw[0] + lw[1] * lw[1])); eBody.process (0.5 * (dv[0] * dv[0] + dv[1] * dv[1]));
                eFast.process (eLow.v + eBody.v); eSlow.process (eLow.v + eBody.v);

                // the note: a divider's trigger on the lows, and how even its periods are
                double d = det[3].process (det[2].process (det[1].process (det[0].process (0.5 * (l + r)))));
                const double th = std::max (2.0e-5, 0.35 * std::sqrt (eDet.process (d * d)));
                since += 1.0;
                if (! up && d > th)
                {
                    up = true;
                    const double p = since, f = sr / p; since = 0.0;
                    if (f > 42.0 && f < 560.0)
                    {
                        if (period <= 0.0) period = p;
                        const double j = std::min (1.0, std::abs (p - period) / period);
                        jitter += (j - jitter) * 0.35;
                        period += (p - period) * (j < 0.25 ? 0.4 : 0.7);
                        const double ff = sr / period, sf = ff / (double) (1 << oct);
                        const bool holds = oct == 0 ? ff < 92.0 : (sf > 36.0 && sf < 92.0 && ff > 78.0);   // (the octave stays through vibrato and slides)
                        if (! holds || fresh) oct = ff < 80.0 ? 0 : (ff < 150.0 ? 1 : (ff < 300.0 ? 2 : 3));
                        if (fresh && jitter < 0.5) { ph = 0.0; fresh = false; }                            // every note starts it at the same place
                        dph = ff / (double) (1 << std::max (1, oct)) / sr;
                    }
                    else jitter += (1.0 - jitter) * 0.35;
                }
                else if (up && d < -th) up = false;
                if (since > sr / 40.0) jitter += (1.0 - jitter) * cLost;

                // the thump: the body and the lows, rectified and band-passed
                t = 0.5 * (std::abs (dv[0]) + std::abs (dv[1])) + 0.25 * std::abs (lw[0] + lw[1]);
                for (auto& f : thump) t = f.process (t);
                tl = eThump.process (t * t);
            }

            // (at the control rate) balance: the low band against the whole, dB
            void decide (double balance, double dial)
            {
                const double r = 10.0 * std::log10 ((eFast.v + 1.0e-14) / (eSlow.v + 1.0e-14));
                if (r > 5.0 && ! on) { on = true; fresh = true; jitter = 1.0; period = 0.0; } else if (r < 2.0) on = false;
                punch = 1.0 + 0.5 * dial * std::max (0.0, std::min (1.0, (r - 1.0) / 8.0));
                tConf = oct == 0 ? 0.0 : std::max (0.0, std::min (1.0, 1.4 - jitter * 9.0)) * std::max (0.0, std::min (1.0, (-5.0 - balance) / 8.0));
                rT = 1.0 / (std::sqrt (tl) + 1.0e-6);
                aT = std::sqrt (std::max (0.0, 1.0 - conf * 0.8)); aO = std::sqrt (std::max (0.0, conf));
            }

            inline double layer (double level, double dial)
            {
                conf += (tConf - conf) * cConf;
                ph += dph; if (ph >= 1.0) ph -= 1.0;
                gT += (std::min (level * aT * rT, 24.0) - gT) * cGain; gO += (level * aO - gO) * cGain; eS += (level - eS) * cGain;
                if (eS < 1.0e-9 && level <= 0.0) { layHp.process (layLp.process (0.0)); return 0.0; }
                double v = (t * gT + std::sin (6.283185307179586 * ph) * 1.4142 * gO) * punch;
                const double e = eS + 1.0e-6;   // a soft bend round its own level: weight that small speakers can play
                v = 2.2 * e * std::tanh (v / (2.2 * e) * (1.0 + dial)) / (1.0 + 0.6 * dial) + 0.12 * dial * (std::abs (v) - 0.8 * e);
                return layHp.process (layLp.process (v));
            }

            double sr = 48000.0;
            sk::Biquad lo[2][2], hi[2][2], det[4], thump[4], layLp, layHp;
            Pole drvLp[2], bodyLp[2], topLp[2];
            Follow eLow, eBody, eThump, eDet, eFast, eSlow;
            double lw[2] {}, since = 0.0, period = 0.0, jitter = 1.0, conf = 0.0, tConf = 0.0, ph = 0.0, dph = 0.0, gT = 0.0, gO = 0.0, eS = 0.0, punch = 1.0, share = 1.0;
            double t = 0.0, tl = 0.0, rT = 0.0, aT = 1.0, aO = 0.0, cGain = 0.0, cConf = 0.0, cLost = 0.0;
            int oct = 1;
            bool up = false, on = false, fresh = true;
        };

        // where a sound stands between light and heavy: its lows against the rest, 0.4 s
        struct See
        {
            sk::Biquad lp[2], hp[2]; Pole top; double low = 0.0, rest = 0.0;
            void prepare (double sr) { for (auto& f : lp) f.lowpass (sr, 130.0, 0.7071); for (auto& f : hp) f.highpass (sr, 130.0, 0.7071); top.set (sr, 3000.0); }
            void reset() { for (auto& f : lp) f.reset(); for (auto& f : hp) f.reset(); top.z = 0.0; low = rest = 0.0; }
            inline void process (double x, double c)
            {
                const double a = lp[1].process (lp[0].process (x)), b = top.process (hp[1].process (hp[0].process (x)));
                low += (a * a - low) * c; rest += (b * b - rest) * c;
            }
            float place() const { return (float) clamp ((db (low) - db (rest) + 32.0) / 50.0, 0.0, 1.0); }
        };

        // the loudness is held, less 30 % of what that takes off (1.5 dB at most)
        static double holdGain (double ratio) { const double g = std::min (0.0, 10.0 * std::log10 (ratio)); return std::pow (10.0, std::max (-14.0, g + std::min (1.5, -0.3 * g)) / 20.0); }

        void shape() { gBody = std::pow (10.0, 5.5 * dial / 20.0) - 1.0; gTop = 1.0 - std::pow (10.0, -3.0 * dial / 20.0); }

        void decide (double lowAll, double body, double pkL)
        {
            const double all = lowAll + body, total = db (all);
            tGate = clamp ((total + 92.0) / 12.0, 0.0, 1.0);
            const double bal = clamp (db (lowAll) - total, -24.0, 0.0), aim = bal + dial * std::max (9.0, 0.9 * (3.0 - bal));
            deep = clamp ((bal + 5.0) / 4.0, 0.0, 1.0);
            // a deep sound: its tail held up, its own lows lifted
            tTail = std::pow (10.0, clamp ((db (pkL) - db (lowAll)) * 0.35, 0.0, 7.0) * dial * clamp ((bal + 9.0) / 6.0, 0.0, 1.0) * gate / 20.0);
            const double lift = (1.0 + 0.9 * gBody) * gTail, own = lowAll * lift * lift;
            tLift = std::pow (10.0, clamp (0.5 * (db (lowAll * std::pow (10.0, (aim - bal) / 10.0)) - db (own)), 0.0, 6.0) * deep * gate / 20.0);
            // the others: the gap, filled by a layer
            want = std::sqrt (std::max (0.0, all * std::pow (10.0, aim / 10.0) - own) * (1.0 - deep)) * std::min (1.0, dial / 0.08) * gate;
            double sum = 0.0;
            for (auto& p : pairs) sum += p.low() + p.body();
            double tw = 0.0, ow = 0.0;
            for (auto& p : pairs)
            {
                p.share = sum > 0.0 ? std::sqrt ((p.low() + p.body()) / sum) : 0.0;
                p.decide (bal, dial);
                tw += p.share * p.gT * std::sqrt (p.tl); ow += p.share * p.gO;
            }
            // for the window: how much of the low end now is layer, and which
            const double ref = std::sqrt (own + want * want) + 1.0e-9, c = cSay * kEvery;
            sHits += (std::min (1.0, tw / ref) - sHits) * c; sOct += (std::min (1.0, ow / ref) - sOct) * c;
            if (total > -75.0) sDeep += (deep - sDeep) * c;
        }

        double sr = 48000.0;
        std::array<Pair, 4> pairs;
        std::array<KWeight, 8> kIn, kOut;
        sk::Limiter limiter;
        int tick = 0;
        Follow eKi, eKo, ePkL;
        See seeIn, seeOut;
        double dial = 0.5, tDial = 0.5, out = 1.0, tOut = 1.0, ceil = 0.89, solo = 0.0, tSolo = 0.0;
        double gBody = 0.0, gTop = 0.0, gate = 0.0, tGate = 0.0, gTail = 1.0, tTail = 1.0, gLift = 1.0, tLift = 1.0, hold = 1.0, tHold = 1.0, want = 0.0, deep = 0.0, eLfe = 0.0;
        double cMean = 0.0, mKi = 0.0, mKo = 0.0, cSlow = 0.0, cTail = 0.0, cHold = 0.0, cDial = 0.0, cOut = 0.0, gOpen = 0.0, gShut = 0.0, cSee = 0.0, cSay = 0.0;
        double sHits = 0.0, sOct = 0.0, sDeep = 0.0;
        bool first = true;
    };
}
