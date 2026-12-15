#pragma once

// Penrose DSP: any sound made to rise (or fall) forever, like a Shepard tone
// (plain C++).
//
// A stair is V voices one octave apart that all move up together; the loudest
// are in the middle and the ones at the ends are silent, so a voice leaving the
// top is replaced by one arriving at the bottom and the ear never finds an end
// (SkShepard.h: layout). Two ways to make the voices:
//
//   Stack: each voice is a pitch-shifted copy of the input (Shifter: three
//          crossfading read heads on a delay line, window sized to the shift so
//          the grains stay a sensible length). Left and right have their own
//          banks, so a stereo input stays stereo; Spread moves them out of step.
//   Sweep: each voice is a resonant band-pass (or, with Notches, a notch)
//          whose frequency climbs through the sound itself. Nothing is shifted,
//          so drums and noise keep their hits.
// Weave blends the two (equal power). Everything sits behind a fixed 52 ms
// delay (reported as latency) so Stack, Sweep and the dry sound line up.
//
// Feedback sends the climbing sound round again (a delay line with a soft
// clipper), each repeat one step higher, so echoes rise forever. Freeze stops
// writing the input: the stack granulates the last moment and the sweep
// reads a looping, crossfaded copy of it. With Sync the climb phase is the
// song position, so it repeats exactly each time the song does. No allocation
// in process().

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkShepard.h"
#include "PenroseParams.h"
#include <array>
#include <cmath>

namespace pen
{
    class Dsp
    {
    public:
        static constexpr int kV = sk::shep::kMaxVoices;

        struct View
        {
            float level = 0.0f, in = 0.0f, weave = 0.0f, climb = 0.0f, echoMs = 0.0f, fb = 0.0f;
            int V = 0, dir = 0;
            std::array<float, kV> u {}, amp {};
            bool frozen = false, synced = false, playing = false;
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            L = (int) std::lround (0.052 * sr);
            Fz = (int) (0.30 * sr);
            for (int c = 0; c < 2; ++c)
            {
                ring[(size_t) c].init ((int) (0.62 * sr));
                dryRing[(size_t) c].init (L + 16);
                fbRing[(size_t) c].init ((int) (1.05 * sr) + 16);
            }
            limiter.prepare (sr);
            spatial.prepare (sr);
            spatial.place (panL, -0.4, 0.0, 1.0, 0.0);
            spatial.place (panR, 0.4, 0.0, 0.0, 1.0);
            envOut.set (sr, 0.01, 0.15);
            envIn.set (sr, 0.005, 0.2);
            reset();
        }

        void reset()
        {
            limiter.reset();
            for (int c = 0; c < 2; ++c)
            {
                ring[(size_t) c].clear(); dryRing[(size_t) c].clear(); fbRing[(size_t) c].clear();
                tone[(size_t) c].s = 0.0;
                for (int k = 0; k < kV; ++k)
                {
                    sh[(size_t) c][(size_t) k] = {};
                    sh[(size_t) c][(size_t) k].phi = sk::frac (0.6180339 * k + 0.31 * c);
                    svf[(size_t) c][(size_t) k].reset();
                    baseD[(size_t) c][(size_t) k] = (double) L;
                }
            }
            envOut.v = envIn.v = 0.0;
            ctl = 0; outLvl = inLvl = 0.0;
            acc = 0.0; fph = 0.0; frzMix = 0.0; feedS = 0.0;
            snap = true;
        }

        int getLatencySamples() const { return L + limiter.latency(); }

        void setOutput (sk::OutMode m, double lfe)
        {
            spatial.setLfe (lfe);
            if (m != spatial.mode()) spatial.setMode (m);
        }

        void regenerate (unsigned int) {}

        void command (int c) { if (c == cmdReset) acc = 0.0; }

        void setTransport (double bpm, double ppq, bool playing)
        {
            tBpm = bpm > 20.0 ? bpm : 120.0; tPpq = ppq; tPlaying = playing; snapPending = true;
        }

        void setParams (const float* v)
        {
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = v[i];
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            if (--ctl <= 0) { ctl = kCtl; control(); }
            if (snapPending)
            {
                snapPending = false;
                if (syncOn && tPlaying) acc = tPpq / (4.0 * bars);          // the song position is the climb
            }
            acc += incPerSample;
            if (acc > 840000.0) acc -= 840000.0;                              // (a multiple of every period)
            frzMix += ((frozen ? 1.0 : 0.0) - frzMix) * 0.0007;
            feedS += (feedT - feedS) * 0.002;
            mixS += (mixT - mixS) * 0.002;
            fph += 1.0 / (double) Fz; if (fph >= 1.0) fph -= 1.0;

            const double x[2] = { inL, inR };
            inLvl = envIn.process (0.5 * (inL + inR));
            double o[2];
            for (int c = 0; c < 2; ++c)
            {
                auto& rg = ring[(size_t) c];
                const double fbIn = fbRing[(size_t) c].read (fbDelay) * feedS;
                if (! frozen) rg.push (x[c] + fbIn);
                dryRing[(size_t) c].push (x[c]);
                const double dry = dryRing[(size_t) c].readInt (L);
                const auto& vx = vox[(size_t) c];

                double a = 0.0, b = 0.0;
                if (wA > 1.0e-4)
                    for (int k = 0; k < V; ++k)
                        a += vx[(size_t) k].amp * sh[(size_t) c][(size_t) k].process (rg, baseD[(size_t) c][(size_t) k]);
                if (wB > 1.0e-4)
                {
                    double xb = rg.readInt (L);
                    if (frzMix > 0.001)
                    {
                        const double p2 = sk::frac (fph + 0.5);
                        const double xf = rg.read ((double) L + fph * Fz) * sk::hann01 (fph) + rg.read ((double) L + p2 * Fz) * sk::hann01 (p2);
                        xb = xb * (1.0 - frzMix) + xf * frzMix;
                    }
                    double s = 0.0;
                    for (int k = 0; k < V; ++k) s += vx[(size_t) k].amp * svf[(size_t) c][(size_t) k].bp (xb, bpG[(size_t) c][(size_t) k], bpK);
                    b = notch ? (xb - s) : s * makeup;
                }

                double w = tone[(size_t) c].process (a * wA + b * wB);
                if (! (std::abs (w) < 16.0)) w = 0.0;
                fbRing[(size_t) c].push (sk::sat (w));
                o[c] = dry * (1.0 - mixS) + w * mixS;
            }

            const double oL = o[0] * kTrim * gainS, oR = o[1] * kTrim * gainS;
            spatial.begin (bus);
            bus.add (oL, panL);
            bus.add (oR, panR);
            spatial.render (bus, out);
            limiter.process (out, spatial.outputs());
            const double ol = std::abs (out[0]) + std::abs (out[1]);
            outLvl = std::max (outLvl * 0.9996, ol);
            envOut.process (ol);
        }

        void fillView (View& v) const
        {
            v.level = (float) std::min (1.0, outLvl * 1.6);
            v.in = (float) std::min (1.0, inLvl * 3.0);
            v.V = V; v.dir = dir;
            for (int k = 0; k < kV; ++k) { v.u[(size_t) k] = (float) vox[0][(size_t) k].u; v.amp[(size_t) k] = (float) vox[0][(size_t) k].amp; }
            v.climb = (float) (climbOct * 12.0);
            v.weave = (float) wvT; v.echoMs = (float) echoMsEff; v.fb = (float) feedT;
            v.frozen = frozen; v.synced = syncOn; v.playing = tPlaying;
        }

    private:
        static constexpr int kCtl = 32;
        static constexpr double kTrim = 0.8;

        void control()
        {
            const auto P = [this] (int i) { return (double) prm[(size_t) i]; };
            gainT = sk::dbToLin (P (pOutput));
            gainS += (gainT - gainS) * (snap ? 1.0 : 0.3);
            limiter.setCeiling (sk::dbToLin (P (pCeiling)));

            wvT = std::max (0.0, std::min (1.0, P (pWeave) * 0.01));
            wA = std::cos (wvT * sk::pi * 0.5); wB = std::sin (wvT * sk::pi * 0.5);
            V = std::max (3, std::min (kV, (int) std::lround (P (pReach))));
            const double narrow = P (pBell) * 0.01;
            const double centreOct = P (pCentre) / 12.0;
            dir = std::max (0, std::min (2, (int) std::lround (P (pDir))));
            syncOn = P (pSync) > 0.5;
            bars = kBarValues[std::max (0, std::min (5, (int) std::lround (P (pBars))))];
            climbOct = syncOn ? (tBpm / 60.0 / 4.0) / bars : P (pClimb) / 12.0;      // octaves per second
            incPerSample = climbOct / sr;
            frozen = P (pFreeze) > 0.5;
            spreadOct = P (pSpread) * 0.01 * 0.25;

            // grains: tight (30 ms) to smooth (100 ms) at the slowest shifts
            const double g = P (pGrain) * 0.01;
            const double wMax = (0.03 + 0.07 * g) * sr, wMin = 0.4 * wMax;

            // sweep: Q 0.7 to 14, with a make-up for the narrow bands
            const double sharp = P (pSharp) * 0.01;
            const double Q = 0.7 * std::pow (20.0, sharp);
            bpK = 1.0 / Q;
            makeup = std::max (1.0, std::min (4.0, 1.1 * std::sqrt (Q)));
            notch = P (pNotch) > 0.5;

            // tone, feedback, echo
            const double tc = sk::lpCoef (P (pTone), sr);
            tone[0].c = tone[1].c = tc;
            feedT = std::max (0.0, std::min (0.9, P (pFeed) * 0.01));
            mixT = std::max (0.0, std::min (1.0, P (pMix) * 0.01));
            double ms = P (pEcho);
            if (syncOn)
            {
                static const double beats[] = { 0.125, 0.25, 0.375, 0.5, 0.75, 1.0, 1.5, 2.0 };
                const double beatMs = 60000.0 / tBpm;
                double best = beats[0], err = 1.0e9;
                for (double b : beats) { const double e = std::abs (std::log (ms / (b * beatMs))); if (e < err) { err = e; best = b; } }
                ms = best * beatMs;
            }
            echoMsEff = std::max (60.0, std::min (1000.0, ms));
            fbDelay = std::max (32.0, echoMsEff * 0.001 * sr - (double) L);    // the climbing sound itself takes L to come back

            // the voices, per side (Spread moves left and right out of step)
            for (int c = 0; c < 2; ++c)
            {
                const double U = sk::shep::phaseOf (acc, dir) + (c == 0 ? -spreadOct : spreadOct);
                sk::shep::layout (U, V, narrow, centreOct, vox[(size_t) c].data());
                for (int k = 0; k < V; ++k)
                {
                    const double oct = vox[(size_t) c][(size_t) k].oct;
                    const double r = std::exp2 (oct);
                    const double win = std::max (wMin, std::min (wMax, wMin / std::max (1.0e-3, std::abs (1.0 - r))));
                    sh[(size_t) c][(size_t) k].setWindow (win);
                    sh[(size_t) c][(size_t) k].setRatio (r);
                    baseD[(size_t) c][(size_t) k] = std::max (0.0, (double) L - 0.5 * win);
                    bpG[(size_t) c][(size_t) k] = sk::shep::Svf::gOf (800.0 * r, sr);
                }
            }
            snap = false;
        }

        //======================================================================
        double sr = 48000.0;
        int L = 2496, Fz = 14400, ctl = 0, V = 6, dir = 0;
        bool snap = true, snapPending = false, syncOn = false, frozen = false, notch = false, tPlaying = false;
        std::array<float, kNumParams> prm {};

        std::array<sk::Ring, 2> ring, dryRing, fbRing;
        std::array<sk::Lp1, 2> tone;
        std::array<std::array<sk::Shifter, kV>, 2> sh;
        std::array<std::array<sk::shep::Svf, kV>, 2> svf;
        std::array<std::array<sk::shep::Voice, kV>, 2> vox {};
        std::array<std::array<double, kV>, 2> baseD {}, bpG {};

        double acc = 0.0, incPerSample = 0.0, climbOct = 0.0, bars = 1.0, spreadOct = 0.0, fph = 0.0, frzMix = 0.0;
        double wA = 1.0, wB = 0.0, wvT = 0.0, bpK = 1.0, makeup = 1.0;
        double feedT = 0.0, feedS = 0.0, mixT = 1.0, mixS = 1.0, fbDelay = 1000.0, echoMsEff = 300.0;
        double tBpm = 120.0, tPpq = 0.0;

        double gainT = 1.0, gainS = 1.0, outLvl = 0.0, inLvl = 0.0;
        sk::Env envOut, envIn;
        sk::Limiter limiter;
        sk::Spatial spatial;
        sk::Bus bus;
        sk::Pan panL, panR;
    };
}
