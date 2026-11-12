#pragma once

// Inferno engine (plain C++, no JUCE): nine circles of processing.
//
//  1 Limbo      dull, distant, a pale reverb
//  2 Lust       chorus, slow tremolo, warm saturation
//  3 Gluttony   heavy compression and growth, bloated
//  4 Greed      a gate that hoards the sound and dumps it in bursts
//  5 Wrath      fuzz and bit-crush, spikes on every hit
//  6 Heresy     comb filter, detuned and octave-down doubles, split in stereo
//  7 Violence   ring modulator, hard clipper, stuttering gate
//  8 Fraud      ten tiny panned delays and glitch repeats
//  9 Treachery  a frozen, ever-longer reverb under a closing low-pass
//
// Descent: the circles stack. Circle i is blended in by clamp(Depth - i) and feeds the next.
// Abyss:   all nine process the dry input side by side; Depth tilts the blend from the
//          shallow circles to the deep ones.
// Spell:   you draw the wiring: every circle has a set of nodes (the input, or other circles) feeding it,
//          and the output has its own set. Depth opens the circles in order as in Descent. A loop runs as
//          feedback (one sample late, halved and soft-limited).
// Modulation: eight slots (source, target, amount) move Depth, Torment, Mix, Output and the circle levels.
// Every circle always runs (so its tails and filters are warm); only its blend changes.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "InfernoParams.h"
#include <array>

namespace inf
{
    // 2x oversampling around a nonlinearity: linear-interpolated up, f() twice, a 4th-order
    // low-pass at the doubled rate, keep every second sample. Wrath's fuzz and Violence's
    // ring and clipper go through it so their harmonics do not fold back.
    struct Over2
    {
        sk::Biquad a, b;
        double prev = 0.0;
        void prepare (double sr) { a.lowpass (2.0 * sr, 0.42 * sr, 0.5412); b.lowpass (2.0 * sr, 0.42 * sr, 1.3066); }
        void reset() { a.reset(); b.reset(); prev = 0.0; }
        // f (sample, sub): sub 0 is the extra sample half a step earlier, sub 1 the real one
        template <class F> inline double process (double x, bool on, F&& f)
        {
            if (! on) { prev = x; return f (x, 1); }
            const double m = 0.5 * (x + prev);
            prev = x;
            b.process (a.process (f (m, 0)));
            return b.process (a.process (f (x, 1)));
        }
    };

    class Dsp
    {
    public:
        struct View
        {
            float depth = 0, level = 0, gr = 0, ice = 0;
            int mode = 0;
            std::array<float, kCircles> w {};     // how much of each circle is blended in (0..1)
            std::array<float, kCircles> act {};   // how loud each circle is right now (0..1)
            std::array<float, 6> src {};          // the modulation sources right now (LFO 1, LFO 2, Env, Rand, Beat, Hit)
            std::array<float, 5> eff {};          // the modulated targets right now, 0..1 (Depth, Torment, Mix, Output, Levels)
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            limbo.prepare (sr);
            lust.prepare (sr);
            gluttony.prepare (sr);
            greed.prepare (sr);
            wrath.prepare (sr);
            heresy.prepare (sr);
            violence.prepare (sr);
            fraud.prepare (sr);
            treachery.prepare (sr);
            limiter.prepare (sr);
            beatInc = bpm / (60.0 * sr);
            inEnv.set (sr, 0.005, 0.15); hitFast.set (sr, 0.0008, 0.02); hitSlow.set (sr, 0.03, 0.25);
            hitC = sk::timeCoef (0.12, sr);
            randDrift.set (sr, 0.35);
            for (auto& e : actEnv) e.set (sr, 0.01, 0.25);
            lvlEnv.set (sr, 0.005, 0.2);
            regenerate (seedNow);
            reset();
            dirty = true;
        }

        void reset()
        {
            limbo.reset(); lust.reset(); gluttony.reset(); greed.reset(); wrath.reset();
            heresy.reset(); violence.reset(); fraud.reset(); treachery.reset();
            limiter.reset();
            for (auto& e : actEnv) e.v = 0.0;
            lvlEnv.v = 0.0;
            inEnv.v = hitFast.v = hitSlow.v = 0.0; hitV = 0.0;
            spellOut = {}; spellPrev = {};
            ctlCount = 0;
            snap = true;
        }

        int getLatencySamples() const { return limiter.latency(); }
        void setOutput (sk::OutMode, double) {}   // an insert effect: always stereo

        // host tempo for Tempo Sync (the engine keeps its own beat clock between blocks)
        void setTransport (double newBpm, double ppq, bool playing)
        {
            bpm = newBpm > 1.0 ? newBpm : 120.0;
            beatInc = bpm / (60.0 * sr);
            if (playing) beat = ppq;
        }

        // test only: switch the oversampling off to hear (and measure) what it does
        static inline bool useOversampling = true;
        void command (int) {}

        void regenerate (unsigned int newSeed)
        {
            seedNow = newSeed ? newSeed : 1u;
            rng.seed (seedNow);
            modRng.seed (seedNow * 11u + 5u);
            greed.seed (seedNow * 3u + 1u);
            violence.seed (seedNow * 5u + 2u);
            fraud.seed (seedNow * 7u + 3u);
        }

        //======================================================================
        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;
            const bool first = dirty;   // the first call after prepare: take the mode without the duck
            dirty = false;

            modeT   = std::max (0, std::min (2, (int) std::lround (v[pMode])));
            if (first) modeNow = modeT;
            depthT  = v[pDepth];
            fallS   = v[pFall];
            tormT   = v[pTorment] * 0.01;
            mixT    = v[pMix] * 0.01;
            outDb   = v[pOutput];
            lfoR1   = v[pLfo1]; lfoR2 = v[pLfo2];
            wireOut = (int) std::lround (v[pWireOut]) & 1023;
            for (int i = 0; i < kCircles; ++i) wireIn[(size_t) i] = (int) std::lround (v[pWireIn (i)]) & 1023;
            for (int k = 0; k < kModSlots; ++k)
            {
                modSrc[(size_t) k] = std::max (0, std::min (kModSrcCount, (int) std::lround (v[pModSrc (k)])));
                modDst[(size_t) k] = std::max (0, std::min (kModDstCount - 1, (int) std::lround (v[pModDst (k)])));
                modAmt[(size_t) k] = v[pModAmt (k)] * 0.01;
            }
            buildWiring();
            syncBeats = kSyncBeats[std::max (0, std::min (4, (int) std::lround (v[pSync])))];
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));
            for (int i = 0; i < kCircles; ++i)
            {
                onv[(size_t) i]  = v[pOn (i)] > 0.5f ? 1.0 : 0.0;
                lvlC[(size_t) i] = v[pLvl (i)] * 0.01;
            }
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            if (ctlCount <= 0) { control(); ctlCount = kCtl; }
            --ctlCount;

            // the mode changes behind a short duck, never mid-sound
            if (modeT != modeNow)
            {
                duckT = 0.0;
                if (duck < 0.01) { modeNow = modeT; snap = true; ctlCount = 0; }
            }
            else duckT = 1.0;
            duck += (duckT - duck) * 0.01;

            for (int i = 0; i < kCircles; ++i) w[(size_t) i] += dw[(size_t) i];
            beat += beatInc;
            greed.beat = violence.beat = fraud.beat = beat;

            {   // what the modulation listens to
                const double pk = std::max (std::abs (inL), std::abs (inR));
                inEnv.process (pk);
                const double ef = hitFast.process (pk), es = hitSlow.process (pk);
                if (ef > 2.0 * es + 0.02 && hitV < 0.3) hitV = 1.0;
                hitV *= hitC;
            }

            double wl = 0.0, wr = 0.0;
            if (modeNow == 2)
            {
                // Spell: the circles in the order the wiring needs; a source not yet done this sample is a loop (one sample late)
                std::array<bool, kCircles> done {};
                for (int pIdx = 0; pIdx < kCircles; ++pIdx)
                {
                    const int i = wireOrder[(size_t) pIdx];
                    const int mask = wireIn[(size_t) i];
                    double xl = 0.0, xr = 0.0;
                    if (mask & 1) { xl += inL; xr += inR; }
                    for (int j = 0; j < kCircles; ++j)
                    {
                        if (! (mask & (2 << j))) continue;
                        if (done[(size_t) j]) { xl += spellOut[(size_t) j][0]; xr += spellOut[(size_t) j][1]; }
                        else { xl += 0.5 * sk::sat (spellPrev[(size_t) j][0]); xr += 0.5 * sk::sat (spellPrev[(size_t) j][1]); }
                    }
                    xl *= wireInScale[(size_t) i]; xr *= wireInScale[(size_t) i];
                    double sl, sr2;
                    circle (i, xl, xr, sl, sr2);
                    note (i, sl, sr2);
                    const double g = w[(size_t) i];
                    spellOut[(size_t) i][0] = xl + g * (sl - xl);
                    spellOut[(size_t) i][1] = xr + g * (sr2 - xr);
                    done[(size_t) i] = true;
                }
                if (wireOut == 0) { wl = inL; wr = inR; }          // nothing wired to the output: the signal passes dry
                else
                {
                    if (wireOut & 1) { wl += inL; wr += inR; }
                    for (int j = 0; j < kCircles; ++j)
                        if (wireOut & (2 << j)) { wl += spellOut[(size_t) j][0]; wr += spellOut[(size_t) j][1]; }
                    wl *= wireOutScale; wr *= wireOutScale;
                }
                spellPrev = spellOut;
            }
            else if (modeNow == 0)
            {
                double cl = inL, cr = inR;
                for (int i = 0; i < kCircles; ++i)
                {
                    double sl, sr2;
                    circle (i, cl, cr, sl, sr2);
                    note (i, sl, sr2);
                    const double g = w[(size_t) i];
                    cl += g * (sl - cl);
                    cr += g * (sr2 - cr);
                }
                wl = cl; wr = cr;
            }
            else
            {
                for (int i = 0; i < kCircles; ++i)
                {
                    double sl, sr2;
                    circle (i, inL, inR, sl, sr2);
                    note (i, sl, sr2);
                    const double g = w[(size_t) i];
                    wl += g * sl;
                    wr += g * sr2;
                }
            }

            mixC += (mixM - mixC) * 0.002;
            double l = inL + (wl - inL) * mixC;
            double r = inR + (wr - inR) * mixC;

            if (! (std::isfinite (l) && std::isfinite (r)))   // never let a runaway out
            {
                reset();
                l = r = 0.0;
            }

            outC += (outGain - outC) * 0.002;
            const double g = outC * duck;
            out[0] = l * g; out[1] = r * g;
            for (int c = 2; c < 8; ++c) out[c] = 0.0;
            limiter.process (out, 2);
            outLvl = lvlEnv.process (0.5 * (std::abs (out[0]) + std::abs (out[1])));
        }

        void fillView (View& vw) const
        {
            vw.depth = (float) depth;
            vw.mode = modeNow;
            vw.level = (float) std::min (1.0, outLvl * 3.0);
            vw.gr = (float) (1.0 - limiter.gainReduction());
            vw.ice = (float) treachery.ice;
            for (int i = 0; i < 6; ++i) vw.src[(size_t) i] = (float) srcV[(size_t) i];
            for (int i = 0; i < 5; ++i) vw.eff[(size_t) i] = (float) effView[(size_t) i];
            for (int i = 0; i < kCircles; ++i)
            {
                vw.w[(size_t) i] = (float) std::min (1.0, w[(size_t) i]);
                vw.act[(size_t) i] = (float) std::min (1.0, actEnv[(size_t) i].v * 3.0);
            }
        }

    private:
        static constexpr int kCtl = 32;

        // The order the circles run in (Kahn on the circle-to-circle lines; whatever is left is in a loop and
        // goes last in index order), and how each node's inputs are scaled (1 / sqrt of how many feed it).
        void buildWiring()
        {
            for (int i = 0; i < kCircles; ++i)
            {
                int n = (wireIn[(size_t) i] & 1) ? 1 : 0;
                for (int j = 0; j < kCircles; ++j)
                    if (j != i && (wireIn[(size_t) i] & (2 << j))) ++n;
                    else if (j == i) wireIn[(size_t) i] &= ~(2 << j);   // a circle never feeds itself
                wireInScale[(size_t) i] = n > 1 ? 1.0 / std::sqrt ((double) n) : 1.0;
            }
            std::array<bool, kCircles> placed {};
            int count = 0;
            for (bool progress = true; progress && count < kCircles;)
            {
                progress = false;
                for (int i = 0; i < kCircles; ++i)
                {
                    if (placed[(size_t) i]) continue;
                    bool ready = true;
                    for (int j = 0; j < kCircles && ready; ++j)
                        if ((wireIn[(size_t) i] & (2 << j)) && ! placed[(size_t) j]) ready = false;
                    if (ready) { placed[(size_t) i] = true; wireOrder[(size_t) count++] = i; progress = true; }
                }
            }
            for (int i = 0; i < kCircles; ++i)
                if (! placed[(size_t) i]) wireOrder[(size_t) count++] = i;   // loops
            int n = (wireOut & 1) ? 1 : 0;
            for (int j = 0; j < kCircles; ++j) if (wireOut & (2 << j)) ++n;
            wireOutScale = n > 1 ? 1.0 / std::sqrt ((double) n) : 1.0;
        }
        using Rng = sk::Rng;

        //======================================================================
        // 1 Limbo
        struct Limbo
        {
            sk::Biquad lpL, lpR;
            sk::Fdn8 verb;
            sk::Drift drift;
            double sr = 48000.0, t = 0.0;
            int slow = 0;

            void prepare (double s) { sr = s; verb.prepare (sr, 2.0, 4417u); drift.set (sr, 6.0); lpL.lowpass (sr, 2300.0, 0.6); lpR = lpL; verb.set (1.2, 3.0, 2800.0, 1.0); }
            void reset() { lpL.reset(); lpR.reset(); verb.reset(); }
            void control (Rng& rng, double torment)
            {
                t = torment;
                const double fc = 2300.0 * std::pow (2.0, (drift.process (rng, kCtl) - 0.5) * 2.4 * t);
                lpL.lowpass (sr, fc, 0.6); lpR.lowpass (sr, fc, 0.6);
                if ((++slow & 7) == 0) verb.set (1.2, 3.0 + 2.5 * t, 2800.0, 1.0);
            }
            inline void process (double l, double r, double& ol, double& orr)
            {
                const double a = lpL.process (l), b = lpR.process (r);
                double vl, vr;
                verb.process (0.4 * 0.5 * (l + r), vl, vr);
                ol = 0.85 * a + 0.55 * vl;
                orr = 0.85 * b + 0.55 * vr;
            }
        };

        // 2 Lust
        struct Lust
        {
            sk::Ring rl, rr;
            double p1 = 0.0, p2 = 0.31, p3 = 0.0, sr = 48000.0, t = 0.0;
            void prepare (double s) { sr = s; rl.init ((int) (0.06 * sr)); rr.init ((int) (0.06 * sr)); }
            void reset() { rl.clear(); rr.clear(); }
            void control (double torment) { t = torment; }
            inline void process (double l, double r, double& ol, double& orr)
            {
                rl.push (l); rr.push (r);
                p1 += 0.31 / sr; p2 += 0.47 / sr; p3 += (0.35 + 0.7 * t) / sr;
                if (p1 > 1.0) p1 -= 1.0;
                if (p2 > 1.0) p2 -= 1.0;
                if (p3 > 1.0) p3 -= 1.0;
                const double dep = (0.003 + 0.005 * t) * sr;
                const double a = rl.read (0.013 * sr + dep * sk::sin01 (p1)), b = rl.read (0.021 * sr + dep * sk::sin01 (p2 + 0.33));
                const double c = rr.read (0.013 * sr + dep * sk::sin01 (p2)), d = rr.read (0.021 * sr + dep * sk::sin01 (p1 + 0.33));
                const double trem = 1.0 - (0.15 + 0.35 * t) * 0.5 * (1.0 - sk::sin01 (p3));
                const double wl = (0.5 * l + 0.4 * a + 0.4 * b) * trem, wr = (0.5 * r + 0.4 * c + 0.4 * d) * trem;
                ol = sk::sat (wl * 1.7) / 1.7 * 1.15;
                orr = sk::sat (wr * 1.7) / 1.7 * 1.15;
            }
        };

        // 3 Gluttony
        struct Gluttony
        {
            sk::Env env;
            double t = 0.0;
            void prepare (double s) { env.set (s, 0.002, 0.2); }
            void reset() { env.v = 0.0; }
            void control (double torment) { t = torment; }
            inline void process (double l, double r, double& ol, double& orr)
            {
                const double e = env.process (std::max (std::abs (l), std::abs (r)));
                constexpr double thr = 0.05;
                const double ratio = 8.0 + 8.0 * t;
                const double g = e > thr ? std::pow (e / thr, 1.0 / ratio - 1.0) : 1.0;
                const double mk = (3.2 + 3.0 * t) * g;
                ol = sk::sat (l * mk * 1.2) / 1.2;
                orr = sk::sat (r * mk * 1.2) / 1.2;
            }
        };

        // 4 Greed
        struct Greed
        {
            Rng rng;
            double sr = 48000.0, t = 0.0, gate = 1.0, burst = 0.0, closedFrac = 0.4, interval = 0.0;
            double ca = 0.0, cr = 0.0, cb = 0.0;
            int timer = 1;
            bool open = true;
            double beat = 0.0, div = 0.0;   // Tempo Sync: the host beat and one cycle in beats (0 = free)
            void prepare (double s) { sr = s; ca = sk::timeCoef (0.003, sr); cr = sk::timeCoef (0.006, sr); cb = sk::timeCoef (0.06, sr); interval = 0.2 * sr; }
            void seed (uint32_t v) { rng.seed (v); }
            void reset() { gate = 1.0; burst = 0.0; open = true; timer = 1; }
            void control (double torment) { t = torment; }
            inline void process (double l, double r, double& ol, double& orr)
            {
                if (div > 0.0)
                {
                    // locked: closed for the first part of every cycle, a burst as it opens
                    closedFrac = 0.30 + 0.35 * t;
                    const double cyc = beat / div;
                    const bool wantOpen = (cyc - std::floor (cyc)) >= closedFrac;
                    if (wantOpen != open) { open = wantOpen; if (open) burst = 1.0; }
                }
                else if (--timer <= 0)
                {
                    if (open)
                    {
                        open = false;
                        interval = rng.range (0.10, 0.42) * sr;
                        closedFrac = 0.30 + 0.35 * t + rng.range (-0.08, 0.08);
                        timer = std::max (1, (int) (interval * closedFrac));
                    }
                    else
                    {
                        open = true;
                        timer = std::max (1, (int) (interval * (1.0 - closedFrac)));
                        burst = 1.0;
                    }
                }
                const double target = open ? 1.0 : 0.02;
                const double c = target > gate ? ca : cr;
                gate = c * gate + (1.0 - c) * target;
                burst *= cb;
                const double g = gate * (1.0 + (0.5 + 0.5 * t) * burst);
                ol = l * g; orr = r * g;
            }
        };

        // 5 Wrath
        struct Wrath
        {
            sk::Env fast, slow;
            sk::Biquad lpL, lpR;
            Over2 osL, osR;
            double sr = 48000.0, t = 0.0, spike = 0.0, cs = 0.99, heldL = 0.0, heldR = 0.0, levels = 1024.0;
            int hold = 1, holdN = 1;
            void prepare (double s) { sr = s; fast.set (sr, 0.0008, 0.02); slow.set (sr, 0.03, 0.25); cs = sk::timeCoef (0.04, sr); lpL.lowpass (sr, 6500.0); lpR = lpL; osL.prepare (sr); osR.prepare (sr); }
            void reset() { fast.v = slow.v = 0.0; lpL.reset(); lpR.reset(); spike = 0.0; heldL = heldR = 0.0; osL.reset(); osR.reset(); }
            void control (double torment)
            {
                t = torment;
                holdN = 1 + (int) (t * 4.0);
                levels = std::pow (2.0, 10.0 - 5.0 * t);
            }
            inline void process (double l, double r, double& ol, double& orr)
            {
                const double pk = std::max (std::abs (l), std::abs (r));
                const double ef = fast.process (pk), es = slow.process (pk);
                if (ef > 2.0 * es + 0.02 && spike < 0.3) spike = 1.0;
                spike *= cs;
                if (--hold <= 0) { hold = holdN; heldL = l; heldR = r; }
                const double drive = (6.0 + 22.0 * t) * (1.0 + 1.2 * spike);
                constexpr double bias = 0.12;
                const double base = sk::sat (bias);
                auto fuzz = [&] (double x, int) { return sk::clampd ((sk::sat (x * drive + bias) - base) * 1.3, -0.7, 0.7); };
                double a = osL.process (heldL, Dsp::useOversampling, fuzz), b = osR.process (heldR, Dsp::useOversampling, fuzz);
                a = std::floor (a * levels + 0.5) / levels; b = std::floor (b * levels + 0.5) / levels;
                ol = 0.4 * lpL.process (a);
                orr = 0.4 * lpR.process (b);
            }
        };

        // 6 Heresy
        struct Heresy
        {
            sk::Ring rl, rr, cl, cr;
            sk::Shifter dnL, dnR, dtL, dtR;
            sk::Drift drift;
            Rng rng;
            double sr = 48000.0, t = 0.0, dL = 0.0, dR = 0.0, fb = 0.6;
            void prepare (double s)
            {
                sr = s;
                rl.init ((int) (0.12 * sr)); rr.init ((int) (0.12 * sr));
                cl.init ((int) (0.03 * sr)); cr.init ((int) (0.03 * sr));
                for (auto* sh : { &dnL, &dnR, &dtL, &dtR }) sh->setWindow (0.06 * sr);
                dnL.setCents (-1200.0); dnR.setCents (-1200.0);
                dtL.setCents (23.0);    dtR.setCents (-23.0);
                dtR.phi = 0.5; dnR.phi = 0.25;
                drift.set (sr, 4.0);
                dL = 0.0041 * sr; dR = 0.0053 * sr;
            }
            void reset() { rl.clear(); rr.clear(); cl.clear(); cr.clear(); }
            void control (double torment)
            {
                t = torment;
                const double m = (drift.process (rng, kCtl) - 0.5) * 2.0 * t * 0.3;
                dL = 0.0041 * sr * (1.0 + m); dR = 0.0053 * sr * (1.0 - m);
                fb = 0.55 + 0.2 * t;
            }
            inline void process (double l, double r, double& ol, double& orr)
            {
                rl.push (l); rr.push (r);
                const double sl = 0.6 * l + 0.33 * dnL.process (rl, 64.0) + 0.33 * dtL.process (rl, 64.0);
                const double sR = 0.6 * r + 0.33 * dnR.process (rr, 64.0) + 0.33 * dtR.process (rr, 64.0);
                const double yl = sl + fb * cl.read (dL), yr = sR + fb * cr.read (dR);
                cl.push (yl); cr.push (yr);
                ol = yl * 0.55; orr = yr * 0.55;
            }
        };

        // 7 Violence
        struct Violence
        {
            Rng rng;
            std::array<bool, 8> pat {};
            double sr = 48000.0, t = 0.0, ph = 0.0, freq = 190.0, gate = 1.0, cg = 0.0;
            int step = 0, timer = 1, stepLen = 2400;
            sk::Drift drift;
            Over2 osL, osR;
            double beat = 0.0, div = 0.0;   // Tempo Sync: the host beat and one step in beats (0 = free)
            long lastIdx = -1;
            void prepare (double s) { sr = s; cg = sk::timeCoef (0.002, sr); drift.set (sr, 3.0); stepLen = (int) (0.06 * sr); osL.prepare (sr); osR.prepare (sr); }
            void seed (uint32_t v)
            {
                rng.seed (v);
                int on = 0;
                for (auto& b : pat) { b = rng.chance (0.6); on += b ? 1 : 0; }
                for (int i = 0; on < 5 && i < 8; ++i) if (! pat[(size_t) i]) { pat[(size_t) i] = true; ++on; }
                stepLen = (int) (rng.range (0.045, 0.09) * sr);
            }
            void reset() { gate = 1.0; step = 0; timer = 1; ph = 0.0; lastIdx = -1; osL.reset(); osR.reset(); }
            void control (double torment)
            {
                t = torment;
                freq = 190.0 * (1.0 + (drift.process (rng, kCtl) - 0.5) * 1.0 * t);
            }
            inline void process (double l, double r, double& ol, double& orr)
            {
                ph += freq / sr; if (ph > 1.0) ph -= 1.0;
                // the ring and the clipper, oversampled
                const double half = 0.5 * freq / sr;
                auto ringClip = [&] (double x, int sub)
                {
                    const double carr = 0.3 + 0.7 * sk::sin01 (sub == 0 ? ph - half : ph);
                    return sk::clampd (x * carr * 3.0, -0.45, 0.45) * 1.4;
                };
                const double a = osL.process (l, Dsp::useOversampling, ringClip), b = osR.process (r, Dsp::useOversampling, ringClip);
                bool advance = false;                                           // the stutter
                if (div > 0.0)
                {
                    const long idx = (long) std::floor (beat / div);
                    if (idx != lastIdx) { lastIdx = idx; step = (int) (idx & 7); advance = true; }
                }
                else if (--timer <= 0) { timer = std::max (1, stepLen); step = (step + 1) & 7; advance = true; }
                if (advance) gate = (pat[(size_t) step] && ! rng.chance (0.1 + 0.3 * t)) ? 1.0 : 0.0;
                gGate = cg * gGate + (1.0 - cg) * gate;
                ol = a * gGate; orr = b * gGate;
            }
            double gGate = 1.0;
        };

        // 8 Fraud
        struct Fraud
        {
            static constexpr int NT = 10, GL = 65536;
            Rng rng;
            sk::Ring rl, rr, rm;
            sk::Drift drift;
            std::array<double, NT> delay {}, gl {}, gr {};
            std::vector<float> bufL, bufR;
            double sr = 48000.0, t = 0.0, wob = 1.0, glFade = 0.0;
            double beat = 0.0, div = 0.0, beatSec = 0.5;   // Tempo Sync: host beat, one cycle in beats (0 = free), seconds a beat
            long lastIdx = -1;
            int glLen = 0, glPos = 0, glRemain = 0, glIdx = 0;
            bool glitch = false;
            void prepare (double s)
            {
                sr = s;
                rl.init (GL); rr.init (GL); rm.init ((int) (0.2 * sr));
                bufL.assign ((size_t) GL, 0.0f); bufR.assign ((size_t) GL, 0.0f);
                drift.set (sr, 2.0);
                seed (1u);
            }
            void seed (uint32_t v)
            {
                rng.seed (v);
                double sum = 0.0;
                for (int k = 0; k < NT; ++k)
                {
                    delay[(size_t) k] = std::exp (rng.range (std::log (0.005), std::log (0.15))) * sr;
                    const double lv = 0.5 * std::pow (0.84, (double) k);
                    double a, b;
                    sk::panGains (rng.bip(), a, b);
                    gl[(size_t) k] = lv * a * 0.7071; gr[(size_t) k] = lv * b * 0.7071;
                    sum += lv;
                }
                const double nrm = 0.7 / std::max (sum, 0.1);
                for (int k = 0; k < NT; ++k) { gl[(size_t) k] *= nrm; gr[(size_t) k] *= nrm; }
                glitch = false;
            }
            void reset() { rl.clear(); rr.clear(); rm.clear(); glitch = false; lastIdx = -1; }
            void startGlitch (int len, int reps)
            {
                glLen = std::max (64, std::min (len, GL - 1));
                glRemain = glLen * reps; glIdx = 0; glPos = 0; glitch = true;
                for (int j = 0; j < glLen; ++j)
                {
                    bufL[(size_t) j] = (float) rl.readInt (std::min (glLen - 1 - j, rl.size - 2));
                    bufR[(size_t) j] = (float) rr.readInt (std::min (glLen - 1 - j, rr.size - 2));
                }
            }
            void control (double torment) { t = torment; wob = 1.0 + (drift.process (rng, kCtl) - 0.5) * 0.1 * t; }
            inline void process (double l, double r, double& ol, double& orr)
            {
                rl.push (l); rr.push (r); rm.push (0.5 * (l + r));
                if (div > 0.0)
                {
                    // locked: on each new cycle the last cycle may repeat (a whole cycle long, 2 to 3 times)
                    const long idx = (long) std::floor (beat / div);
                    if (idx != lastIdx)
                    {
                        lastIdx = idx;
                        if (! glitch && rng.uni() < 0.1 + 0.6 * t)
                            startGlitch ((int) (div * beatSec * sr), 2 + rng.below (2));
                    }
                }
                else if (! glitch)
                {
                    const double rate = 0.3 + 5.0 * t * t;     // glitches a second
                    if (rng.uni() < rate / sr)
                        startGlitch ((int) (rng.range (0.02, 0.06) * sr), 2 + rng.below (4));
                }
                double xl = l, xr = r;
                if (glitch)
                {
                    const double f = std::min (1.0, std::min ((double) glRemain, (double) glIdx + 1.0) / 48.0);
                    xl = l + (bufL[(size_t) glPos] - l) * f;
                    xr = r + (bufR[(size_t) glPos] - r) * f;
                    if (++glPos >= glLen) glPos = 0;
                    ++glIdx;
                    if (--glRemain <= 0) glitch = false;
                }
                double tl = 0.0, tr = 0.0;
                for (int k = 0; k < NT; ++k)
                {
                    const double m = rm.read (std::min (delay[(size_t) k] * wob, (double) rm.size - 4.0));
                    tl += gl[(size_t) k] * m; tr += gr[(size_t) k] * m;
                }
                ol = 0.55 * xl + tl;
                orr = 0.55 * xr + tr;
            }
        };

        // 9 Treachery
        struct Treachery
        {
            sk::Fdn8 verb;
            sk::Biquad lpL, lpR;
            Rng rng;
            double sr = 48000.0, t = 0.0, ice = 0.0, lfo = 0.0;
            int slow = 0;
            void prepare (double s) { sr = s; verb.prepare (sr, 2.0, 9091u); verb.set (1.6, 6.0, 3500.0, 1.0); lpL.lowpass (sr, 6000.0); lpR = lpL; }
            void reset() { verb.reset(); lpL.reset(); lpR.reset(); ice = 0.0; }
            void control (double torment, bool active)
            {
                t = torment;
                ice += active ? (double) kCtl / sr / 20.0 : -(double) kCtl / sr / 5.0;
                ice = sk::clampd (ice, 0.0, 1.0);
                lfo += 0.04 * (double) kCtl / sr; if (lfo > 1.0) lfo -= 1.0;
                const double fc = std::max (700.0, 6000.0 - 5300.0 * ice + 300.0 * t * sk::sin01 (lfo));
                lpL.lowpass (sr, fc, 0.6); lpR.lowpass (sr, fc, 0.6);
                if ((++slow & 7) == 0)
                    verb.set (1.6, std::min (40.0, 5.0 * (1.0 + 8.0 * ice * ice)), 3500.0 - 2000.0 * ice, 1.0);
            }
            inline void process (double l, double r, double& ol, double& orr)
            {
                const double a = lpL.process (l), b = lpR.process (r);
                double vl, vr;
                verb.process (0.28 * 0.5 * (l + r) / (1.0 + 2.5 * ice), vl, vr);
                ol = 0.5 * a + 0.9 * vl;
                orr = 0.5 * b + 0.9 * vr;
            }
        };

        //======================================================================
        inline void circle (int i, double l, double r, double& ol, double& orr)
        {
            switch (i)
            {
                case cLimbo:     limbo.process (l, r, ol, orr);     break;
                case cLust:      lust.process (l, r, ol, orr);      break;
                case cGluttony:  gluttony.process (l, r, ol, orr);  break;
                case cGreed:     greed.process (l, r, ol, orr);     break;
                case cWrath:     wrath.process (l, r, ol, orr);     break;
                case cHeresy:    heresy.process (l, r, ol, orr);    break;
                case cViolence:  violence.process (l, r, ol, orr);  break;
                case cFraud:     fraud.process (l, r, ol, orr);     break;
                default:         treachery.process (l, r, ol, orr); break;
            }
        }

        inline void note (int i, double sl, double sr2) { actEnv[(size_t) i].process (0.5 * (std::abs (sl) + std::abs (sr2))); }

        // every 32 samples: depth, blends, and the slow parts of each circle
        void control()
        {
            const double fall = std::max (0.02, fallS);
            const double c = snap ? 0.0 : std::exp (-(double) kCtl / (fall * sr));
            // modulation: the sources now, summed per target
            {
                const double dt = (double) kCtl / sr;
                lfoP1 += lfoR1 * dt; lfoP1 -= std::floor (lfoP1);
                lfoP2 += lfoR2 * dt; lfoP2 -= std::floor (lfoP2);
                srcV[0] = sk::sin01 (lfoP1);
                srcV[1] = 4.0 * std::abs (lfoP2 - 0.5) - 1.0;
                srcV[2] = std::min (1.0, inEnv.v * 4.0);
                srcV[3] = randDrift.process (modRng, kCtl) * 2.0 - 1.0;
                srcV[4] = beat - std::floor (beat);
                srcV[5] = hitV;
                modSum.fill (0.0);
                for (int k = 0; k < kModSlots; ++k)
                    if (modSrc[(size_t) k] > 0) modSum[(size_t) modDst[(size_t) k]] += modAmt[(size_t) k] * srcV[(size_t) (modSrc[(size_t) k] - 1)];
            }
            const double depthM = sk::clampd (depthT + 4.5 * modSum[0], 0.0, 9.0);
            const double tormM = sk::clampd (tormT + 0.5 * modSum[1], 0.0, 1.0);
            mixM = sk::clampd (mixT + 0.5 * modSum[2], 0.0, 1.0);
            const double outDbM = sk::clampd (outDb + 18.0 * modSum[3], -24.0, 12.0);
            outGain = sk::dbToLin (outDbM);
            const double lvlScale = sk::clampd (1.0 + 0.5 * modSum[4], 0.0, 1.0);
            effView = { depthM / 9.0, tormM, mixM, (outDbM + 24.0) / 36.0, lvlScale };

            depth = depthM + (depth - depthM) * c;
            tormS += (tormM - tormS) * (snap ? 1.0 : 0.1);
            if (snap) { mixC = mixM; outC = outGain; }
            const double beatSec = 60.0 / bpm;
            greed.div = violence.div = fraud.div = syncBeats;
            fraud.beatSec = beatSec;

            std::array<double, kCircles> tgt {};
            if (modeNow != 1)   // Descent and Spell: Depth opens the circles in order
            {
                for (int i = 0; i < kCircles; ++i)
                {
                    const double x = sk::clampd (depth - (double) i, 0.0, 1.0);
                    tgt[(size_t) i] = onv[(size_t) i] * lvlC[(size_t) i] * lvlScale * x * x * (3.0 - 2.0 * x);
                }
            }
            else
            {
                const double tilt = depth / 4.5 - 1.0;
                double sum2 = 0.0;
                for (int i = 0; i < kCircles; ++i)
                {
                    const double g = onv[(size_t) i] * lvlC[(size_t) i] * lvlScale * std::exp (tilt * ((double) i - 4.0) / 4.0);
                    tgt[(size_t) i] = g;
                    sum2 += g * g;
                }
                const double nrm = 1.0 / std::max (1.0, std::sqrt (sum2));
                for (auto& g : tgt) g *= nrm;
            }
            for (int i = 0; i < kCircles; ++i)
            {
                auto& s = gS[(size_t) i];
                s += (tgt[(size_t) i] - s) * (snap ? 1.0 : 0.12);
                if (snap) w[(size_t) i] = s;
                dw[(size_t) i] = (s - w[(size_t) i]) / (double) kCtl;
            }

            const double t = tormS;
            limbo.control (rng, t);
            lust.control (t);
            gluttony.control (t);
            greed.control (t);
            wrath.control (t);
            heresy.control (t);
            violence.control (t);
            fraud.control (t);
            treachery.control (t, w[cTreachery] > 0.2);
            snap = false;
        }

        //======================================================================
        double sr = 48000.0;
        Rng rng;
        unsigned int seedNow = 1u;
        std::array<float, kNumParams> last {};
        bool dirty = true, snap = true;

        int modeT = 0, modeNow = 0;
        double depthT = 3.0, depth = 3.0, fallS = 0.5, tormT = 0.35, tormS = 0.35, mixT = 1.0, mixM = 1.0, mixC = 1.0, outDb = 0.0, outGain = 1.0, outC = 1.0;
        // Spell wiring (bit 0 = the input, bit n = circle n; the output has its own set, same bits) and its processing order
        int wireOut = 512;
        std::array<int, kCircles> wireIn {}, wireOrder {};
        std::array<double, kCircles> wireInScale {};
        double wireOutScale = 1.0;
        std::array<std::array<double, 2>, kCircles> spellOut {}, spellPrev {};
        // modulation
        std::array<int, kModSlots> modSrc {}, modDst {};
        std::array<double, kModSlots> modAmt {};
        std::array<double, 6> srcV {};
        std::array<double, 5> modSum {}, effView { 0.33, 0.35, 1.0, 0.67, 1.0 };
        double lfoR1 = 0.25, lfoR2 = 0.7, lfoP1 = 0.0, lfoP2 = 0.0, hitV = 0.0, hitC = 0.99;
        sk::Env inEnv, hitFast, hitSlow;
        sk::Drift randDrift;
        Rng modRng;   // its own, so modulation never changes what the circles draw from the seed
        double bpm = 120.0, beat = 0.0, beatInc = 2.0 / 48000.0, syncBeats = 0.0;
        double duck = 1.0, duckT = 1.0, outLvl = 0.0;
        std::array<double, kCircles> onv {}, lvlC {}, gS {}, w {}, dw {};
        int ctlCount = 0;

        Limbo limbo; Lust lust; Gluttony gluttony; Greed greed; Wrath wrath;
        Heresy heresy; Violence violence; Fraud fraud; Treachery treachery;
        std::array<sk::Env, kCircles> actEnv {};
        sk::Env lvlEnv;
        sk::Limiter limiter;
    };
}
