#pragma once

// Liturgy DSP: a cold machine voice, intoned on a root note (plain C++).
//
// Your voice is analysed (a loudness envelope, 20 band energies, an onset
// detector; its pitch is ignored on purpose) and re-sung by three machine
// voices that all stand on one root note and scale:
//   Vocoder   20 bands of your speech shape a chant stack (saws, pulses, square
//             drone or pitched comb-noise) tuned to Root + Scale, with Detune
//             and Unison
//   Cant      an invented machine speech: seeded syllables (vowel formant pairs
//             and a nasal hum, no noise bursts) fired by your syllable rhythm, intoned on
//             the root, speaking at your Cadence without any words
//   Rite Choir a quiet, sustained formant choir on the root chord, gated by
//             your voice
// Then the depth stack (a sub-octave tone, a ring modulator and comb resonator
// tuned to the root, bit / sample-rate crush), a level match so the machine
// sits where your voice did, data glitches (stutter, freeze, skip, bit-noise
// burst, dropout; seeded; free or tempo-synced), and the chamber (a small
// metallic room, or a long cold one).
//
// Awakening is the macro: 0 passes your voice through untouched (delayed by
// the engine's latency), 100 is the full machine. Everything is smooth, the
// engine allocates nothing in process(), and one seed always gives the same
// sound.
//
// 1.7: it is an effect on your voice first. Generated (pSource, 0 to 100, 25)
// balances two sources:
//   Input side (weight 1 - Generated): your own voice, hard-tuned to Root + Scale
//             by a pitch-synchronous (PSOLA) shifter that keeps its formants
//             (Intone is how hard), with Robot (ring modulator on the root) and
//             Shift (frequency shifter); the Rite Choir is pitched copies of your
//             voice on the chord (Unison copies, Detune, each with its own formant
//             and timing); Depth is your voice an octave down; the Vocoder's
//             carrier and the Cant's excitation are your tuned voice, flattened.
//   Generated side (weight Generated): the 1.6 synth stack (chant-stack carrier,
//             saw cant, saw choir, sine sub).
// Both feed the same metal, crush, Might, glitch and chamber, so those damage
// your own voice. Nothing sounds without input at any setting: every generated
// layer is fired by your voice. Up to 50 % the Cant only speaks on your onsets
// and on your tuned pitch; above it, it drifts back to its own pace and contour.
// At 100 the sound is the 1.6 sound, delayed by the shifter's look-ahead.
// Latency: limiter look-ahead + 32 ms (the shifter reads ahead of the dry line).

#include "SkSlam.h"
#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkDelta.h"
#include "LiturgyParams.h"
#include "LiturgyWave.h"
#include <array>
#include <cmath>
#include <vector>

#define LTG_HAS_SOURCE 1
#define LTG_HAS_SINGER 1  // 1.20: Singer and Singer Size (the Cantor at 0 is the old sound)
#define LTG_HAS_WAVE 1    // 1.22: Tune To, the wavetable voice, vibrato and the finishing tools (every default is the old sound)
#define LTG_HAS_PAGE2 1   // 1.9: Choir Spread, Vault Pre-delay, Machine Tone, Glitch types (every default is the old sound)

namespace ltg
{
    constexpr int kBands = 20;
    constexpr int kOsc = 24;
    constexpr int kSyl = 64;
    constexpr int kVowels = 8;
    constexpr int kCogs = 12;
    constexpr int kCombs = 3;
    constexpr int kChoirV = 6;    // 1.7: pitched copies of your voice in the Rite Choir
    constexpr int kGr = 12;       // grains per shifter voice

    // 1.7: Niemitalo's Hilbert pair (two chains of four first-order-in-z^2 all-passes) for the frequency shifter
    struct Ap2
    {
        double c = 0.0, x1 = 0.0, x2 = 0.0, y1 = 0.0, y2 = 0.0;
        inline double process (double x) { const double y = c * (x + y2) - x2; x2 = x1; x1 = x; y2 = y1; y1 = y; return y; }
        void reset() { x1 = x2 = y1 = y2 = 0.0; }
    };

    struct Vowel { double f1, f2, f3; };
    inline const Vowel kVowelTab[kVowels] = {
        { 730, 1090, 2440 }, { 530, 1840, 2480 }, { 270, 2290, 3010 }, { 570, 840, 2410 },
        { 300, 870, 2240 }, { 660, 1720, 2410 }, { 400, 1400, 2500 }, { 850, 1250, 2700 } };

    // 1.20: who sings the generated voice (pSinger, pSingerSize). It used to be one singer in every preset: one saw, one vowel table.
    // Cantor is that singer, untouched. Every number is glided when the singer changes, so a switch morphs instead of clicking.
    struct SingerDef
    {
        double size;                 // formant scale: below 1 a bigger throat, above 1 a smaller one
        double saw, pulse, square;   // the throat's buzz
        double breath;               // noise through the same vowels
        double ring, ringRatio;      // the buzz times a sine at this ratio of the note: inharmonic, a bell or a sheet of iron
        double flutRate, flutDepth;  // a beat in the loudness (Hz, 0 to 1)
        double vibRate, vibCents;
        double q, q2;                // sharpness of all formants, and of the second one on top
        double g2, g3;               // level of the second and third formants against the Cantor's
        double glide;                // 1 = the Cantor's vowel glide, lower is slower and slurred
        double trimC, trimH, trimV;  // level of the cant, the choir and the chant against the Cantor's (set by tests/t_singer.cpp trim)
        int vowel[8];                // which vowel stands for each of the eight
        int choir[4];                // the choir's slow round of vowels
    };
    constexpr int kSingerN = 8;
    inline constexpr SingerDef kSingerDefs[kSingerN] =
    {
        //            size  saw  pulse square breath ring ratio  flutter     vibrato    q    q2    g2    g3  glide  trims
        /* Cantor   */ { 1.00, 1.0, 0.0, 0.0,  0.0, 0.0, 1.41,  0.0, 0.0,  0.0,  0.0, 1.0, 1.0, 1.0, 1.0, 1.0,  1.0, 1.0, 1.0, { 0, 1, 2, 3, 4, 5, 6, 7 }, { 0, 3, 4, 1 } },
        /* Colossus */ { 0.60, 0.5, 0.7, 0.0,  0.0, 0.0, 1.41,  0.0, 0.0,  0.0,  0.0, 1.1, 1.0, 1.1, 0.7, 0.35, 1.71, 1.72, 0.63, { 3, 0, 4, 3, 4, 7, 3, 0 }, { 0, 3, 4, 3 } },
        /* Hollow   */ { 0.85, 0.0, 0.0, 1.0,  0.0, 0.0, 1.41,  0.0, 0.0,  0.0,  0.0, 1.7, 1.0, 0.3, 0.12,0.6,  2.00, 2.50, 0.97, { 4, 3, 4, 3, 4, 4, 3, 4 }, { 4, 3, 4, 4 } },
        /* Cherub   */ { 1.42, 0.3, 0.8, 0.0,  0.0, 0.0, 1.41,  0.0, 0.0,  5.6, 38.0, 1.0, 1.0, 1.1, 0.9, 1.3,  1.24, 1.24, 0.93, { 2, 1, 2, 5, 6, 1, 2, 0 }, { 2, 1, 0, 1 } },
        /* Husk     */ { 1.15, 0.35,0.0, 0.5,  0.14,0.0, 1.41,  3.2, 0.55, 0.0,  0.0, 0.6, 1.0, 0.8, 0.2, 0.8,  2.87, 3.37, 1.15, { 7, 1, 6, 7, 6, 5, 6, 7 }, { 7, 6, 5, 6 } },
        /* Locust   */ { 1.18, 0.0, 1.0, 0.0,  0.0, 0.0, 1.41, 21.0, 0.6,  0.0,  0.0, 1.6, 1.0, 1.5, 0.9, 1.6,  1.32, 1.28, 0.74, { 2, 5, 2, 1, 6, 5, 2, 1 }, { 5, 2, 1, 6 } },
        /* Iron     */ { 0.95, 0.6, 0.0, 0.5,  0.0, 1.0, 2.76,  0.0, 0.0,  0.0,  0.0, 1.3, 1.0, 1.1, 0.8, 2.5,  2.46, 2.47, 0.66, { 0, 7, 1, 0, 6, 5, 6, 7 }, { 7, 6, 1, 0 } },
        /* Overtone */ { 0.90, 1.0, 0.0, 0.0,  0.0, 0.0, 1.41,  0.0, 0.0,  4.0, 10.0, 0.9, 4.0, 3.2, 0.25,0.45, 0.86, 0.80, 0.46, { 4, 6, 2, 3, 1, 4, 6, 3 }, { 4, 3, 6, 1 } },
    };

    // intervals (semitones) of each scale
    inline constexpr int kScaleN[5] = { 1, 2, 3, 4, 4 };
    inline constexpr int kScaleInt[5][4] = { { 0, 0, 0, 0 }, { 0, 7, 0, 0 }, { 0, 12, 24, 0 }, { 0, 3, 7, 12 }, { 0, 1, 2, 3 } };

    //==========================================================================
    inline double ss (double a, double b, double x)
    {
        const double t = sk::clampd ((x - a) / (b - a), 0.0, 1.0);
        return t * t * (3.0 - 2.0 * t);
    }

    // zero-delay state-variable filter, band-pass with a peak gain of 1
    struct SvfC { double k = 1.0, a1 = 0.5, a2 = 0.0, a3 = 0.0; };
    inline SvfC svfCoef (double f, double q, double sr)
    {
        SvfC c;
        const double g = std::tan (sk::pi * sk::clampd (f, 20.0, sr * 0.45) / sr);
        c.k = 1.0 / q;
        c.a1 = 1.0 / (1.0 + g * (g + c.k));
        c.a2 = g * c.a1;
        c.a3 = g * c.a2;
        return c;
    }
    struct Svf
    {
        double ic1 = 0.0, ic2 = 0.0;
        inline double bp (double v, const SvfC& c)
        {
            const double v3 = v - ic2;
            const double v1 = c.a1 * ic1 + c.a2 * v3;
            const double v2 = ic2 + c.a2 * ic1 + c.a3 * v3;
            ic1 = 2.0 * v1 - ic1;
            ic2 = 2.0 * v2 - ic2;
            return v1 * c.k;
        }
        void reset() { ic1 = ic2 = 0.0; }
    };

    inline double blep (double t, double dt)
    {
        if (t < dt) { t /= dt; return t + t - t * t - 1.0; }
        if (t > 1.0 - dt) { t = (t - 1.0) / dt; return t * t + t + t + 1.0; }
        return 0.0;
    }
    inline double sawOsc (double ph, double dt) { return 2.0 * ph - 1.0 - blep (ph, dt); }
    inline double pulseOsc (double ph, double dt, double w)
    {
        double v = ph < w ? 1.0 : -1.0;
        v += blep (ph, dt);
        double p2 = ph - w; if (p2 < 0.0) p2 += 1.0;
        v -= blep (p2, dt);
        return v - (2.0 * w - 1.0);
    }

    // linear ramp across one control block (no zipper noise)
    struct Ramp
    {
        double v = 0.0, d = 0.0;
        void to (double t, int n) { d = (t - v) / (double) n; }
        void snapTo (double t) { v = t; d = 0.0; }
        inline double step() { v += d; return v; }
        bool live() const { return std::abs (v) > 1.0e-5 || d != 0.0; }
    };

    //==========================================================================
    struct Syllable
    {
        int cons = 0;            // 0 none, 1 burst, 2 hiss, 3 nasal, 4 click, 5 buzz
        double consMs = 10.0, consFc = 3000.0;
        int vA = 0, vB = 0;
        double c0 = 0.0, c1 = 0.0;   // pitch contour (semitones), scaled by looseness
        bool alt = false;
        int degree = 0;
    };

    class Dsp
    {
    public:
        struct View
        {
            float level = 0.0f, in = 0.0f, awaken = 0.0f, cant = 0.0f, choir = 0.0f, vocoder = 0.0f, glitch = 0.0f, rootHz = 0.0f;
            int syllables = 0, glitchType = 0, glitchCount = 0;
            // 1.9: how much of each path is in the mix right now (the engine's own smoothed weights), for page 2's flow
            float wOwn = 1.0f, wGen = 0.0f, wLead = 0.0f, wChoirIn = 0.0f, wDepth = 0.0f, wRobot = 0.0f;
            std::array<float, kCogs> band {};
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            limiter.prepare (sr);
            spatial.prepare (sr);
            delta.prepare (sr);
            spatial.place (panL, -0.4, 0.0, 1.0, 0.0);
            spatial.place (panR, 0.4, 0.0, 0.0, 1.0);

            tuneBands (0);
            for (int b = 0; b < kBands; ++b) bandEnv[(size_t) b].set (sr, 0.003, 0.03);
            slam.prepare (sr);
            envFast.set (sr, 0.002, 0.03);
            envSlow.set (sr, 0.02, 0.2);
            peakC = sk::timeCoef (1.5, sr);
            aSylAtt = 1.0 - sk::timeCoef (0.006, sr);
            aSylRel = 1.0 - sk::timeCoef (0.035, sr);
            aChAtt = 1.0 - sk::timeCoef (0.12, sr);
            aChRel = 1.0 - sk::timeCoef (0.5, sr);
            aSubAtt = 1.0 - sk::timeCoef (0.02, sr);
            aSubRel = 1.0 - sk::timeCoef (0.12, sr);
            pK = 1.0 / (0.12 * sr);
            dcC = sk::lpCoef (22.0, sr);
            for (auto& r : combRing) r.init ((int) (sr * 0.06));
            armCombL.init ((int) (sr * 0.02)); armCombR.init ((int) (sr * 0.02)); armRng.seed (4242u);
            for (auto& b : armHelBp) b.bandpass (sr, 280.0, 0.9);
            for (auto& r : voiceComb) r.init ((int) (sr * 0.06));
            preRing.init ((int) (sr * 0.1));
            aTone = 1.0 - std::exp (-sk::twoPi * 1200.0 / sr);
            gN = sk::nextPow2 ((int) (sr * 1.3));
            gMask = gN - 1;
            for (auto& g : gBuf) g.assign ((size_t) gN, 0.0f);
            rvA.prepare (sr, 2.5, 52361u);
            rvA.set (0.42, 1.2, 7800.0, 0.35);
            rvA.setDiffusion (0.35);
            rvB.prepare (sr, 2.5, 83341u);
            rvB.set (2.2, 7.5, 3600.0, 1.0);
            rvB.setDiffusion (0.7);

            // 1.7 input voice: look-ahead, history, pitch detector, Hilbert pair
            dLat = (int) std::ceil (0.032 * sr);
            xN = sk::nextPow2 ((int) (sr * 0.14));
            xMask = xN - 1;
            xb.assign ((size_t) xN, 0.0f);
            xl.assign ((size_t) xN, 0.0f);
            dryL.init (dLat + 4); dryR.init (dLat + 4);
            decF = std::max (1, (int) std::lround (sr / 12000.0));
            decSr = sr / decF;
            yinW = (int) (0.022 * decSr);
            yinMax = (int) (decSr / 65.0);
            yinMin = std::max (2, (int) (decSr / 900.0));
            decN = sk::nextPow2 (yinW + yinMax + 8);
            decBuf.assign ((size_t) decN, 0.0f);
            seg.assign ((size_t) (yinW + yinMax + 2), 0.0);
            yd.assign ((size_t) (yinMax + 2), 0.0);
            hop = std::max (32, (int) (sr * 256.0 / 48000.0));
            for (int c = 0; c < 2; ++c) { xLp[(size_t) c].lowpass (sr, 1500.0); }
            T0u = 0.005 * sr;
            maxT0 = sr / 65.0;
            for (int i = 0; i <= 1024; ++i) hannT[(size_t) i] = (float) (0.5 - 0.5 * std::cos (sk::twoPi * i / 1024.0));
            {
                static constexpr double ca[4] = { 0.6923878, 0.9360654322959, 0.9882295226860, 0.9987488452737 };
                static constexpr double cb[4] = { 0.4021921162426, 0.8561710882420, 0.9722909545651, 0.9952884791278 };
                for (int i = 0; i < 4; ++i) { hA[(size_t) i].c = ca[i] * ca[i]; hB[(size_t) i].c = cb[i] * cb[i]; }
            }
            aPow = 1.0 - sk::timeCoef (0.015, sr);
            wave.prepare (sr, hop);
            for (auto& r : widRing) r.init ((int) (sr * 0.03) + 4);
            aDs = 1.0 - std::exp (-sk::twoPi * 5000.0 / sr);
            dsAtt = 1.0 - sk::timeCoef (0.002, sr); dsRel = 1.0 - sk::timeCoef (0.06, sr);
            clAtt = 1.0 - sk::timeCoef (0.002, sr); clRel = 1.0 - sk::timeCoef (0.08, sr);
            regenerate (1u);
            reset();
        }

        void reset()
        {
            slam.reset();
            for (auto& b : anBp) b.reset();
            for (auto& c : carBp) for (auto& b : c) b.reset();
            for (auto& c : sgBp) for (auto& b : c) b.reset();
            sgFlPh = sgViPh = sgRingC = sgRingV = 0.0; sgRingH.fill (0.0); sgNz.fill (0.0);
            for (auto& e : bandEnv) e.v = 0.0;
            envFast.v = envSlow.v = 0.0; peak = 0.0;
            for (auto& r : combRing) r.clear();
            armCombL.clear(); armCombR.clear(); armEnv = armSquelch = armNoise = armWhinePh = armGrindPh = 0.0; armWasOn = false;
            for (auto& b : armHelBp) b.reset();
            for (auto& r : voiceComb) r.clear();
            preRing.clear(); tlL = tlR = 0.0;
            for (auto& g : gBuf) std::fill (g.begin(), g.end(), 0.0f);
            for (auto& s : cf) for (auto& x : s) x.reset();
            for (auto& s : hf) for (auto& x : s) x.reset();
            conSvf.reset();
            tin[0].bypass(); tin[1].bypass(); tin[0].reset(); tin[1].reset();
            rvA.reset(); rvB.reset(); limiter.reset(); delta.reset();
            act = false; sinceTrig = 1 << 20; sylT = 0.0; sylEnv = 0.0; conEnv = 0.0; conTimer = 0; sylIdx = 0; cur = &tab[0];
            wander = 0.0; chEnv = 0.0; subEnv = 0.0; subPh = 0.0;
            for (auto& p : ph) p = 0.0;
            for (auto& p : hph) p = 0.0;
            cphL = cphR = 0.0; ringPh = 0.0;
            crushL = crushR = 0.0; crushPh = 0.0;
            pin = pw = pwHi = 0.0; agc = 1.0;
            gActive = false; gEnv = 0.0; gW = 0; gPos = 0; gLeft = 0; gCount = (int) (0.2 * sr);
            dcS.fill (0.0);
            outLvl = inLvl = 0.0; vocView = cantView = choirView = 0.0;
            vowelPh = vowelPh0;
            std::fill (xb.begin(), xb.end(), 0.0f);
            std::fill (xl.begin(), xl.end(), 0.0f);
            std::fill (decBuf.begin(), decBuf.end(), 0.0f);
            dryL.clear(); dryR.clear();
            for (auto& b : xLp) b.reset();
            wIdx = 0; decCnt = 0; decPos = 0; hopCnt = hop;
            voiced = false; f0 = 0.0; f0h = { 0.0, 0.0, 0.0 }; unvoicedHops = 99; heldNote = -1000; tuneSt = 0.0; leadRatio = 1.0; tunedHz = 0.0;
            lead.reset(); depthV.reset(); for (auto& v : chV) v.reset();
            for (auto& a : hA) a.reset();
            for (auto& a : hB) a.reset();
            hBz = 0.0; shPh = 0.0; robPh = 0.0; leadPow = 0.0; shX = 0.0;
            spreadApplied = 1.0;   // (the gains just drawn are the original width)
            seedStreams();
            wave.reset();
            vibPh = vibSt = 0.0; vibR = 1.0; tuneMask = 0; tuneMode = 0;
            for (auto& b : cutLo) b.reset();
            for (auto& b : cutHi) b.reset();
            lowNow = 20.0; highNow = 20000.0; lowOn = highOn = false;
            for (auto& r : widRing) r.clear();
            widPh = 0.0; dsLp = {}; dsHiEnv = dsAllEnv = 0.0; clG = 1.0; clHold = false;
            snap = true; ctl = 0;
        }

        int getLatencySamples() const { return limiter.latency() + dLat; }

        // offline tests only: 1 mutes the generated side, 2 mutes everything taken from your input (dry line included)
        // testAgc > 0 holds the level match at that gain, so the two muted renders can be compared
        int testMute = 0;
        double testAgc = 0.0;
        double agcGain() const { return agc; }
        void singerNow (double& breath, double& size) const { breath = sg.breath; size = sg.size; }   // where the glide is now

        void setOutput (sk::OutMode m, double lfe)
        {
            spatial.setLfe (lfe);
            if (m != spatial.mode())
            {
                spatial.setMode (m);
                spatial.place (panL, -0.4, 0.0, 1.0, 0.0);
                spatial.place (panR, 0.4, 0.0, 0.0, 1.0);
            }
        }

        void command (int) {}
        void event (int, float, float, float) {}

        void setTransport (double bpm, double, bool) { hostBpm = bpm > 20.0 ? bpm : 120.0; }

        void regenerate (unsigned int seed)
        {
            curSeed = seed ? seed : 1u;
            sk::Rng r; r.seed (curSeed * 2654435761u + 77u);
            for (int i = 0; i < kSyl; ++i)
            {
                auto& s = tab[(size_t) i];
                const double u = r.uni();
                s.cons = u < 0.22 ? 0 : (u < 0.42 ? 1 : (u < 0.57 ? 2 : (u < 0.72 ? 3 : (u < 0.84 ? 4 : 5))));
                switch (s.cons)
                {
                    case 1: s.consMs = r.range (10.0, 24.0); s.consFc = r.range (1800.0, 5200.0); break;
                    case 2: s.consMs = r.range (40.0, 90.0); s.consFc = r.range (5500.0, 8500.0); break;
                    case 3: s.consMs = r.range (50.0, 90.0); s.consFc = 400.0; break;
                    case 4: s.consMs = r.range (6.0, 10.0); s.consFc = r.range (1500.0, 3500.0); break;
                    case 5: s.consMs = r.range (50.0, 80.0); s.consFc = r.range (3500.0, 7000.0); break;
                    default: s.consMs = 10.0; s.consFc = 3000.0; break;
                }
                s.vA = r.below (kVowels);
                s.vB = r.chance (0.7) ? (s.vA + 1 + r.below (kVowels - 1)) % kVowels : s.vA;
                s.c0 = r.range (-2.5, 2.5); s.c1 = r.range (-2.5, 2.5);
                s.alt = r.chance (0.35);
                s.degree = r.below (4);
            }
            for (int i = 0; i < kOsc; ++i)
            {
                slotSpread[(size_t) i] = r.bip();
                slotPw[(size_t) i] = r.range (0.22, 0.5);
                slotLfoRate[(size_t) i] = r.range(0.05, 0.4);
                slotLfoPh[(size_t) i] = r.uni();
                const double pan = r.bip();
                double a, b; sk::panGains (pan * 0.8, a, b);
                slotGl[(size_t) i] = a; slotGr[(size_t) i] = b;
                ph[(size_t) i] = r.uni();
            }
            for (int i = 0; i < 8; ++i)
            {
                hDet[(size_t) i] = r.range (-7.0, 7.0);
                hPh0[(size_t) i] = r.uni();
                hph[(size_t) i] = hPh0[(size_t) i];
                const double pan = (i & 1 ? 1.0 : -1.0) * r.range (0.3, 0.9);
                double a, b; sk::panGains (pan, a, b);
                hGl[(size_t) i] = a; hGr[(size_t) i] = b; hPan[(size_t) i] = pan;
            }
            vowelPh0 = r.uni();
            vowelPh = vowelPh0;
            // 1.7: the choir of your voice (drawn after the 1.6 values, so old seeds are unchanged)
            for (int i = 0; i < kChoirV; ++i)
            {
                chDet[(size_t) i] = (i & 1 ? 1.0 : -1.0) * r.range (0.4, 1.0);
                chForm[(size_t) i] = std::pow (2.0, r.range (-0.16, 0.16));
                chOff[(size_t) i] = r.range (0.002, 0.016);
                const double pan = (i & 1 ? 1.0 : -1.0) * r.range (0.35, 0.95);
                double a, b; sk::panGains (pan, a, b);
                chGl[(size_t) i] = a; chGr[(size_t) i] = b; chPan[(size_t) i] = pan;
            }
            seedStreams();
            snap = true;
        }

        void setParams (const float* v)
        {
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = v[i];
            delta.set (v[pDelta] > 0.5f);
        }

        //======================================================================
        inline void process (double inL0, double inR0, double* out)
        {
            if (--ctl <= 0) { ctl = kCtl; control(); }

            dn = -dn;
            // 1.7: the shifter reads ahead, so everything else hears the input dLat samples late
            {
                const double mu = 0.5 * (inL0 + inR0);
                ++wIdx;
                xb[(size_t) (wIdx & xMask)] = (float) mu;
                const double lp = xLp[1].process (xLp[0].process (mu + dn));
                xl[(size_t) (wIdx & xMask)] = (float) lp;
                if (++decCnt >= decF) { decCnt = 0; decBuf[(size_t) (decPos & (decN - 1))] = (float) lp; ++decPos; }
                if (--hopCnt <= 0)
                {
                    hopCnt = hop; detect();
                    if (waveOn)
                        wave.analyse ({ f0, tunedHz, voiced }, xb, xMask, wIdx - dLat + hop / 2, waveTable, sWavePos, gForm, vibR);
                }
                dryL.push (inL0); dryR.push (inR0);
            }
            const double inL = dryL.readInt (dLat), inR = dryR.readInt (dLat);
            const double m = 0.5 * (inL + inR);
            const double ef = envFast.process (m), es = envSlow.process (m);
            peak = std::max (ef, peak * peakC);
            if (! act) { if (ef > gateLin) act = true; }
            else if (ef < gateLin * 0.5) act = false;
            ++sinceTrig;
            // 1.7: up to Generated 50 % the cant only speaks on your onsets (no free-running syllables)
            if (act && ((ef > es * 1.4 + gateLin * 0.2 && sinceTrig > minGap) || (freeRun && sinceTrig > maxLen))) triggerSyl();

            const double gV = rV.step(), gC = rC.step(), gH = rH.step(), gD = rD.step();
            const double mMetal = rMetal.step(), mCrush = rCrush.step(), gCh = rChamber.step();
            const double kDry = rDry.step(), kMix = rMix.step(), kOut = rOut.step();
            const double rA = rRoomA.step(), rB = rRoomB.step();
            const double kGen = rGen.step(), kIn = rIn.step();
            const double gLead = rLead.step(), gChIn = rChIn.step(), gDepIn = rDepIn.step(), kRob = rRobot.step();
            const double kWave = rWave.step(), kWiden = rWiden.step(), kDeEss = rDeEss.step();

            double vL = 0.0, vR = 0.0, cL = 0.0, cR = 0.0, hL = 0.0, hR = 0.0, sb = 0.0;

            //---------------- 1.7 your voice: tuned lead, choir of copies, octave down, robot, shift ----------------
            double iL = 0.0, iR = 0.0, selfCar = 0.0;
            const bool inOn = kIn > 1.0e-6 || rIn.live();
            if (inOn)
            {
                double leadRaw = voiceTick (lead, leadRatio * vibR, gForm, 0.0);
                if (waveOn) leadRaw += (wave.process (xb[(size_t) ((wIdx - dLat) & xMask)], sWaveFm) - leadRaw) * kWave;
                double chL = 0.0, chR = 0.0, chM = 0.0;
                if (gChIn > 1.0e-6 || rChIn.live())
                {
                    for (int i = 0; i < nCh; ++i)
                    {
                        const double y = voiceTick (chV[(size_t) i], chRatio[(size_t) i] * vibR, chFormNow[(size_t) i], chOff[(size_t) i] * sr);
                        chL += y * chGl[(size_t) i]; chR += y * chGr[(size_t) i]; chM += y;
                    }
                    const double nrm = kTrimChIn / std::sqrt ((double) nCh);
                    chL *= nrm; chR *= nrm; chM *= nrm;
                }
                else for (auto& v : chV) v.reset();
                double dep = 0.0;
                if (gDepIn > 1.0e-6 || rDepIn.live()) dep = voiceTick (depthV, leadRatio * vibR * 0.5, gForm * 0.85, 0.0) * kTrimDin;
                else depthV.reset();

                // the carrier for the vocoder and the cant: your tuned voice (and its choir), flattened to a buzz
                const double cs = leadRaw + 0.6 * chM;
                leadPow += (cs * cs - leadPow) * aPow;
                selfCar = std::tanh (3.0 * cs / (std::sqrt (leadPow) + 1.0e-4)) * 0.45;

                double mono = leadRaw * gLead + dep * gDepIn;
                if (kRob > 1.0e-5)
                {
                    robPh += robInc; if (robPh >= 1.0) robPh -= 1.0;
                    mono += kRob * (mono * std::sin (sk::twoPi * robPh) * 1.41 - mono);
                }
                shX += ((shOn ? 1.0 : 0.0) - shX) * aShX;
                if (shX > 1.0e-4)
                {
                    double re = mono, im = hBz;
                    for (auto& a : hA) re = a.process (re);
                    double q = mono; for (auto& a : hB) q = a.process (q);
                    hBz = q;
                    shPh += shInc; shPh -= std::floor (shPh);
                    const double sh = re * std::cos (sk::twoPi * shPh) - im * std::sin (sk::twoPi * shPh);
                    mono += (sh - mono) * shX;
                }
                else shX = 0.0;
                iL = (mono + chL * gChIn) * kIn;
                iR = (mono + chR * gChIn) * kIn;
                selfCar *= kIn;
            }
            else { lead.reset(); depthV.reset(); for (auto& v : chV) v.reset(); }

            //---------------- vocoder ----------------
            if (rV.live() || gV > 1.0e-5)
            {
                double carL = 0.0, carR = 0.0;
                if (carrierType < 3)
                {
                    for (int i = 0; i < kOsc; ++i)
                    {
                        const double a = slotA[(size_t) i];
                        if (a < 1.0e-5) continue;
                        double p = ph[(size_t) i] + slotInc[(size_t) i];
                        if (p >= 1.0) p -= 1.0;
                        ph[(size_t) i] = p;
                        const double dt = slotInc[(size_t) i];
                        const double o = carrierType == 0 ? sawOsc (p, dt)
                                       : (carrierType == 1 ? pulseOsc (p, dt, slotPw[(size_t) i]) : pulseOsc (p, dt, 0.5));
                        carL += o * a * slotGl[(size_t) i];
                        carR += o * a * slotGr[(size_t) i];
                    }
                }
                else
                {
                    const double nL = rngN.bip(), nR = rngN.bip();
                    for (int c = 0; c < nCombs; ++c)
                    {
                        const double yl = nL * combW[(size_t) c] + combFb * voiceComb[(size_t) (c * 2)].read (combD[(size_t) (c * 2)]);
                        const double yr = nR * combW[(size_t) c] + combFb * voiceComb[(size_t) (c * 2 + 1)].read (combD[(size_t) (c * 2 + 1)]);
                        voiceComb[(size_t) (c * 2)].push (yl);
                        voiceComb[(size_t) (c * 2 + 1)].push (yr);
                        carL += yl * combNorm; carR += yr * combNorm;
                    }
                }
                // 1.20: another singer: the synth part of the chant gets that throat's buzz and goes through bands moved to its size
                double sgL = 0.0, sgR = 0.0;
                if (sgOn)
                {
                    sgRingV += sg.ringRatio * rootHz / sr; sgRingV -= std::floor (sgRingV);
                    if (carrierType == 3)
                    {   // Comb Noise is mostly hiss: another singer keeps a little of it over a hollow buzz on the same notes
                        double bL = 0.0, bR = 0.0;
                        for (int i = 0; i < kOsc; ++i)
                        {
                            const double a = slotA[(size_t) i], dt = slotInc[(size_t) i];
                            if (a < 1.0e-5) continue;
                            double p = ph[(size_t) i] + dt; if (p >= 1.0) p -= 1.0;
                            ph[(size_t) i] = p;
                            const double o = pulseOsc (p, dt, 0.5) * a;
                            bL += o * slotGl[(size_t) i]; bR += o * slotGr[(size_t) i];
                        }
                        const double h = 1.0 - 0.75 * sgW;
                        carL = carL * h + bL * sgW; carR = carR * h + bR * sgW;
                    }
                    const double rg = sg.ring * std::sin (sk::twoPi * sgRingV) * 1.41, bk = 1.0 - 0.75 * sg.breath;
                    sgNz[0] += (sgRng.bip() - sgNz[0]) * aTone; sgNz[1] += (sgRng.bip() - sgNz[1]) * aTone;   // (breath is dull air, not white noise)
                    carL = (carL + (carL * rg - carL * sg.ring) * 0.8) * bk + sgNz[0] * sg.breath * 0.6;
                    carR = (carR + (carR * rg - carR * sg.ring) * 0.8) * bk + sgNz[1] * sg.breath * 0.6;
                    sgL = carL * kGen * sgW * sg.trimV * sgFlut; sgR = carR * kGen * sgW * sg.trimV * sgFlut;
                    carL *= 1.0 - sgW; carR *= 1.0 - sgW;
                }
                carL = carL * kGen + selfCar; carR = carR * kGen + selfCar;
                const double sib = kGen * (1.0 - 0.65 * sgW);   // 1.20: less hiss in the consonants of every singer but the Cantor
                const double nzL = rngN.bip() * sib, nzR = rngN.bip() * sib;
                const double hiNoise = 0.7 + 0.3 * sibilant;
                for (int b = 0; b < kBands; ++b)
                {
                    const double a = anBp[(size_t) b].process (m + dn);
                    const double e = bandEnv[(size_t) b].process (a);
                    const double w = wn[(size_t) b] * hiNoise;
                    vL += carBp[0][(size_t) b].process (carL * (1.0 - w) + nzL * w * 0.6) * e;
                    vR += carBp[1][(size_t) b].process (carR * (1.0 - w) + nzR * w * 0.6) * e;
                    if (sgOn)
                    {
                        const double t = e * sgTilt[(size_t) b];
                        vL += sgBp[0][(size_t) b].process (sgL * (1.0 - w)) * t;
                        vR += sgBp[1][(size_t) b].process (sgR * (1.0 - w)) * t;
                    }
                }
                vL *= kTrimV; vR *= kTrimV;
            }
            else
            {
                for (int b = 0; b < kBands; ++b) bandEnv[(size_t) b].process (anBp[(size_t) b].process (m + dn));
            }

            //---------------- cant ----------------
            sylEnv += ((act ? 1.0 : 0.0) - sylEnv) * (act ? aSylAtt : aSylRel);
            if (! act && sylEnv < 2.0e-4) sylEnv = 0.0;
            conEnv *= conDecay;
            if (conEnv < 1.0e-4) conEnv = 0.0;
            if ((rC.live() || gC > 1.0e-5) && (sylEnv > 0.0 || conEnv > 0.0))
            {
                cphL += incL; if (cphL >= 1.0) cphL -= 1.0;
                cphR += incR; if (cphR >= 1.0) cphR -= 1.0;
                double bzL = sawOsc (cphL, incL), bzR = sawOsc (cphR, incR);
                if (sgOn) { sgRingC += sg.ringRatio * incL; sgRingC -= std::floor (sgRingC); const double rg = std::sin (sk::twoPi * sgRingC); bzL = throat (cphL, incL, bzL, rg) * sg.trimC; bzR = throat (cphR, incR, bzR, rg) * sg.trimC; }   // (the trim is for this buzz only: your own voice sings the cant at its own level)
                const double sL = bzL * 0.6 * kGen + selfCar + dn, sR = bzR * 0.6 * kGen + selfCar + dn;
                const double amp = sylEnv * loudSm * vowelAmp;
                cL = (cf[0][0].bp (sL, cC1) + 0.7 * sg.g2 * cf[0][1].bp (sL, cC2) + 0.4 * sg.g3 * cf[0][2].bp (sL, cC3)) * amp;
                cR = (cf[1][0].bp (sR, cC1) + 0.7 * sg.g2 * cf[1][1].bp (sR, cC2) + 0.4 * sg.g3 * cf[1][2].bp (sR, cC3)) * amp;
                if (conEnv > 0.0)
                {
                    const double cn = conSvf.bp (rngN.bip(), cConC) * conEnv * conGain * loudSm * kGen;
                    cL += cn; cR += cn;
                }
                cL *= kTrimC; cR *= kTrimC;
            }

            //---------------- rite choir ----------------
            chEnv += ((act ? (0.35 + 0.65 * loudSm) : 0.0) - chEnv) * (act ? aChAtt : aChRel);
            if (chEnv < 1.0e-5 && ! act) chEnv = 0.0;
            if ((rH.live() || gH > 1.0e-5) && chEnv > 0.0)
            {
                double aL = 0.0, aR = 0.0;
                for (int i = 0; i < 8; ++i)
                {
                    double p = hph[(size_t) i] + hInc[(size_t) i];
                    if (p >= 1.0) p -= 1.0;
                    hph[(size_t) i] = p;
                    double o = sawOsc (p, hInc[(size_t) i]);
                    if (sgOn) { double& rp = sgRingH[(size_t) i]; rp += sg.ringRatio * hInc[(size_t) i]; rp -= std::floor (rp); o = throat (p, hInc[(size_t) i], o, std::sin (sk::twoPi * rp)); }
                    o *= (i < 4 ? 1.0 : 0.45);
                    aL += o * hGl[(size_t) i]; aR += o * hGr[(size_t) i];
                }
                aL = aL * 0.35 + dn; aR = aR * 0.35 + dn;
                hL = (hf[0][0].bp (aL, hC1) + 0.8 * sg.g2 * hf[0][1].bp (aL, hC2) + 0.5 * sg.g3 * hf[0][2].bp (aL, hC3)) * chEnv * kTrimH * sg.trimH;
                hR = (hf[1][0].bp (aR, hC1) + 0.8 * sg.g2 * hf[1][1].bp (aR, hC2) + 0.5 * sg.g3 * hf[1][2].bp (aR, hC3)) * chEnv * kTrimH * sg.trimH;
            }

            //---------------- sub-octave ----------------
            subEnv += ((act ? loudSm : 0.0) - subEnv) * (act ? aSubAtt : aSubRel);
            if (subEnv < 1.0e-5 && ! act) subEnv = 0.0;
            if ((rD.live() || gD > 1.0e-5) && subEnv > 0.0)
            {
                subPh += subInc; if (subPh >= 1.0) subPh -= 1.0;
                sb = (std::sin (sk::twoPi * subPh) + 0.3 * std::sin (sk::twoPi * 2.0 * subPh)) * subEnv * kTrimD;
            }

            double bL = vL * gV + cL * gC + (hL * gH + sb * gD) * kGen + iL;
            double bR = vR * gV + cR * gC + (hR * gH + sb * gD) * kGen + iR;

            //---------------- metal: ring modulator + comb + tin ----------------
            {
                ringPh += ringInc; if (ringPh >= 1.0) ringPh -= 1.0;
                const double rm = std::sin (sk::twoPi * ringPh) * 1.35;
                const double cl = bL + metalFb * combRing[0].read (metalD);
                const double cr = bR + metalFb * combRing[1].read (metalD);
                combRing[0].push (cl + dn); combRing[1].push (cr + dn);
                if (mMetal > 1.0e-4)
                {
                    const double n = 1.0 - metalFb * 0.6;
                    double ol = bL * (1.0 - mMetal) + mMetal * (0.6 * cl * n + 0.4 * bL * rm);
                    double or_ = bR * (1.0 - mMetal) + mMetal * (0.6 * cr * n + 0.4 * bR * rm);
                    bL = tin[0].process (ol); bR = tin[1].process (or_);
                }
            }

            //---------------- crush ----------------
            if (mCrush > 1.0e-4)
            {
                crushPh += crushStep;
                if (crushPh >= 1.0)
                {
                    crushPh -= 1.0;
                    crushL = std::round (bL * crushLevels) / crushLevels;
                    crushR = std::round (bR * crushLevels) / crushLevels;
                }
                const double k = std::min(1.0, mCrush * 10.0);
                bL += (crushL - bL) * k; bR += (crushR - bR) * k;
            }

            slam.process (bL, bR);   // 1.6 Might (skipped exactly at 0)

            //---------------- level match ----------------
            pin += (m * m - pin) * pK;
            pw += (0.5 * (bL * bL + bR * bR) - pw) * pK;
            if (testAgc > 0.0) agc = testAgc;
            bL *= agc; bR *= agc;

            //---------------- 1.9 machine tone: a tilt around 1.2 kHz on the machine voice (exactly off at 0) ----------------
            tlL += (bL - tlL) * aTone; tlR += (bR - tlR) * aTone;
            { const double hi = 0.5 * (bL - tlL + bR - tlR); pwHi += (hi * hi - pwHi) * pK; }
            if (std::abs (sTone) > 1.0e-4)
            {
                const double g = 0.6 * sTone;
                bL = tlL * (1.0 - g) + (bL - tlL) * (1.0 + g);
                bR = tlR * (1.0 - g) + (bR - tlR) * (1.0 + g);
            }

            //---------------- 1.15 ARMOUR: helmet, helmet (exactly off at 0) ----------------
            armour (bL, bR);

            //---------------- 1.22 clean gate: the machine falls silent under the threshold (exactly off at -80) ----------------
            if (cleanLin > 0.0 || clG < 1.0)
            {
                if (ef > cleanLin) clHold = true; else if (ef < cleanLin * 0.6) clHold = false;
                const double t = cleanLin <= 0.0 || clHold ? 1.0 : 0.0;
                clG += (t - clG) * (t > clG ? clAtt : clRel);
                if (t >= 1.0 && clG > 0.9999) clG = 1.0;
                bL *= clG; bR *= clG;
            }

            //---------------- glitch ----------------
            glitchStep (bL, bR);

            //---------------- chamber ----------------
            {
                double ri = 0.5 * (bL + bR) * kRevIn + dn;
                preRing.push (ri);                                                  // 1.9: pre-delay (the ring always follows, so a change never plays old sound)
                if (sPre > 0.01) ri = preRing.read (sPre * 0.001 * sr);
                double aL, aR, bL2, bR2;
                rvA.process (ri * rA, aL, aR);
                rvB.process (ri * rB, bL2, bR2);
                bL += gCh * (aL + bL2); bR += gCh * (aR + bR2);
            }

            finishing (bL, bR, kWiden, kDeEss);

            // wet DC, then mix with your own voice
            dcS[0] = dcC * dcS[0] + (1.0 - dcC) * bL; bL -= dcS[0];
            dcS[1] = dcC * dcS[1] + (1.0 - dcC) * bR; bR -= dcS[1];
            const double kD = testMute == 2 ? 0.0 : kDry;
            double oL = (inL * kD + bL * kMix) * kOut;
            double oR = (inR * kD + bR * kMix) * kOut;

            spatial.begin (bus);
            bus.add (oL, panL);
            bus.add (oR, panR);
            spatial.render (bus, out);
            limiter.process (out, spatial.outputs());
            delta.process (inL0, inR0, getLatencySamples(), sOut, out[0], out[1]);

            const double ol = std::abs (out[0]) + std::abs (out[1]);
            outLvl = std::max (outLvl * 0.9996, ol);
            inLvl = std::max (inLvl * 0.9996, std::abs (inL0) + std::abs (inR0));
            vocView = std::max (vocView * 0.9995, std::abs (vL * gV));
            cantView = std::max (cantView * 0.9995, std::abs (cL * gC));
            choirView = std::max (choirView * 0.9997, std::abs (hL * gH));
        }

        void fillView (View& v) const
        {
            v.level = (float) std::min (1.0, outLvl * 1.6);
            v.in = (float) std::min (1.0, inLvl * 2.0);
            v.awaken = (float) sA;
            v.vocoder = (float) std::min (1.0, vocView * 4.0);
            v.cant = (float) std::min (1.0, cantView * 4.0);
            v.choir = (float) std::min (1.0, choirView * 6.0);
            v.glitch = (float) gEnv;
            v.glitchType = gType;
            v.glitchCount = gCountTotal;
            v.rootHz = (float) rootHz;
            v.syllables = sylCount;
            v.wOwn = (float) (1.0 - sSource); v.wGen = (float) sSource; v.wLead = (float) (ss (0.0, 0.5, sA) * sLead);
            v.wChoirIn = (float) (ss (0.25, 0.9, sA) * sChoir); v.wDepth = (float) std::min (1.0, sDepth); v.wRobot = (float) sRobot;
            const double ref = peak * 0.35 + 1.0e-5;
            for (int j = 0; j < kCogs; ++j)
                v.band[(size_t) j] = (float) std::min (1.0, bandEnv[(size_t) (1 + (int) (j * 1.6))].v / ref);
        }

    private:
        // 1.22: de-ess, widen and the two cuts on the machine voice and its room. Each is skipped exactly while off.
        inline void finishing (double& L, double& R, double widen, double deEss)
        {
            if (deEss > 1.0e-4)
            {
                dsLp[0] += (L - dsLp[0]) * aDs; dsLp[1] += (R - dsLp[1]) * aDs;
                const double hL = L - dsLp[0], hR = R - dsLp[1];
                const double hi = std::abs (hL) + std::abs (hR), all = std::abs (L) + std::abs (R);
                dsHiEnv += (hi - dsHiEnv) * (hi > dsHiEnv ? dsAtt : dsRel);
                dsAllEnv += (all - dsAllEnv) * (all > dsAllEnv ? dsAtt : dsRel);
                const double limit = 0.35 * dsAllEnv;
                const double g = dsHiEnv > limit ? std::max (1.0 - 0.8 * deEss, std::pow (limit / dsHiEnv, deEss * 2.0)) : 1.0;
                L = dsLp[0] + hL * g; R = dsLp[1] + hR * g;
            }
            widRing[0].push (L); widRing[1].push (R);
            if (widen > 1.0e-4)
            {
                widPh += 0.35 / sr; if (widPh >= 1.0) widPh -= 1.0;
                const double m = std::sin (sk::twoPi * widPh);
                const double dl = widRing[0].read ((0.009 + 0.0025 * m) * sr), dr = widRing[1].read ((0.016 - 0.0025 * m) * sr);
                const double keep = 1.0 - 0.25 * widen;
                L = L * keep + 0.55 * widen * (dl - 0.5 * dr);
                R = R * keep + 0.55 * widen * (dr - 0.5 * dl);
            }
            if (lowOn)  { L = cutLo[0].process (L); R = cutLo[1].process (R); }
            if (highOn) { L = cutHi[0].process (L); R = cutHi[1].process (R); }
        }

        // 1.22: read at control rate
        template <class Put> void waveAndFinishControl (const Put& put, double k)
        {
            const auto P = [this] (int i) { return (double) prm[(size_t) i]; };
            const double w = P (pWave) * 0.01;
            put (rWave, w);
            const bool was = waveOn;
            waveOn = w > 1.0e-4 || rWave.live();
            if (waveOn && ! was) wave.reset();
            waveTable = juceClampInt ((int) std::lround (P (pTable)), 0, kWaveTables - 1);
            sWavePos += (P (pWavePos) * 0.01 - sWavePos) * k;
            sWaveFm += (P (pWaveFm) * 0.01 - sWaveFm) * k;
            if (sWaveFm < 1.0e-4) sWaveFm = 0.0;

            const double depth = P (pVibrato) * 0.01;
            vibPh += P (pVibRate) * kCtl / sr; vibPh -= std::floor (vibPh);
            vibSt = depth > 0.0 ? depth * std::sin (sk::twoPi * vibPh) : 0.0;
            vibR = vibSt != 0.0 ? std::pow (2.0, vibSt / 12.0) : 1.0;

            put (rWiden, P (pWiden) * 0.01);
            put (rDeEss, P (pDeEss) * 0.01);
            const double cl = P (pClean);
            cleanLin = cl > -79.5 ? sk::dbToLin (cl) : 0.0;

            const double lo = P (pLowCut), hi = P (pHighCut);
            lowNow = snap ? lo : lowNow * std::pow (std::max (lo, 20.0) / lowNow, 0.07);
            highNow = snap ? hi : highNow * std::pow (std::max (hi, 1000.0) / highNow, 0.07);
            const bool lw = lowOn, hw = highOn;
            lowOn = lo > 20.5 || lowNow > 21.0;
            highOn = (hi > 0.0 && hi < 19990.0) || (highOn && highNow < 19900.0);
            for (int c = 0; c < 2; ++c)
            {
                if (lowOn && ! lw) cutLo[(size_t) c].reset();
                if (highOn && ! hw) cutHi[(size_t) c].reset();
                if (lowOn) cutLo[(size_t) c].highpass (sr, sk::clampd (lowNow, 20.0, sr * 0.4), 0.707);
                if (highOn) cutHi[(size_t) c].lowpass (sr, sk::clampd (highNow, 200.0, sr * 0.45), 0.707);
            }
        }

        // 1.22: which notes (bit = pitch class, C = 0) the tuned voice may snap to under Tune To; 0 = As Scale, or none
        unsigned noteMask (int mode, int key) const
        {
            unsigned m = 0;
            if (mode == kTuneOwn) { for (int i = 0; i < 12; ++i) if (prm[(size_t) (pNote + i)] > 0.5f) m |= 1u << i; }
            else for (int i = 0; i < 12; ++i) if (kTuneMask[mode] & (1u << i)) m |= 1u << ((key + i) % 12);
            return m;
        }

        // 1.20: the buzz of a singer's throat from one oscillator phase (saw is that phase's saw, already made)
        inline double throat (double ph1, double dt, double saw, double ringSine)
        {
            double o = saw * sg.saw;
            if (sg.pulse > 1.0e-4) o += pulseOsc (ph1, dt, 0.14) * sg.pulse * 0.9;
            if (sg.square > 1.0e-4) o += pulseOsc (ph1, dt, 0.5) * sg.square * 0.7;
            if (sg.ring > 1.0e-4) o += sg.ring * (o * ringSine * 1.41 - o) * 0.8;
            if (sg.breath > 1.0e-4) o += sgRng.bip() * sg.breath * 0.9;
            return o * sgFlut;
        }

        // the singer's numbers glide to the chosen one; for the Cantor at size 0 everything below is exactly the older engine
        void singerControl()
        {
            const int n = juceClampInt ((int) std::lround (prm[pSinger]), 0, kSingerN - 1);
            const SingerDef& d = kSingerDefs[n];
            const double k = snap ? 1.0 : 0.07;
            const double size = d.size * std::pow (2.0, -0.6 * prm[pSingerSize] * 0.01);
            double* a[] = { &sg.saw, &sg.pulse, &sg.square, &sg.breath, &sg.ring, &sg.ringRatio, &sg.flutRate, &sg.flutDepth, &sg.vibRate, &sg.vibCents, &sg.q, &sg.q2, &sg.g2, &sg.g3, &sg.glide, &sg.trimC, &sg.trimH, &sg.trimV, &sg.size };
            const double t[] = { d.saw, d.pulse, d.square, d.breath, d.ring, d.ringRatio, d.flutRate, d.flutDepth, d.vibRate, d.vibCents, d.q, d.q2, d.g2, d.g3, d.glide, d.trimC, d.trimH, d.trimV, size };
            bool there = true;
            for (int i = 0; i < 19; ++i)
            {
                *a[i] += (t[i] - *a[i]) * k;
                if (std::abs (*a[i] - t[i]) < 1.0e-4) *a[i] = t[i]; else there = false;
            }
            for (int i = 0; i < 8; ++i) sg.vowel[i] = d.vowel[i];
            for (int i = 0; i < 4; ++i) sg.choir[i] = d.choir[i];
            const bool plain = n == 0 && std::abs (size - 1.0) < 1.0e-9;
            sgW += ((plain ? 0.0 : 1.0) - sgW) * k;
            if (plain && sgW < 1.0e-4) sgW = 0.0;
            const bool was = sgOn;
            sgOn = ! plain || ! there || sgW > 0.0;
            if (! sgOn) { sgFlut = 1.0; sgVib = 0.0; return; }
            if (! was) for (auto& c : sgBp) for (auto& b : c) b.reset();
            if (! was || std::abs (sg.size - sgSizeApplied) > 1.0e-4 || voiceApplied != sgVoiceApplied)
            {
                sgSizeApplied = sg.size; sgVoiceApplied = voiceApplied;
                for (int b = 0; b < kBands; ++b)
                    for (int c = 0; c < 2; ++c) sgBp[(size_t) c][(size_t) b].bandpass (sr, std::min (fc[(size_t) b] * sg.size, sr * 0.42), 4.5);
            }
            // the chant leans the way the singer's formants do, and rings in the singer's own chest (the first vowel of the choir round)
            const Vowel& body = kVowelTab[sg.choir[0]];
            const double bf[3] = { body.f1 * sg.size, body.f2 * sg.size, body.f3 * sg.size }, bg[3] = { 1.0, 0.8 * sg.g2, 0.6 * sg.g3 };
            for (int b = 0; b < kBands; ++b)
            {
                const double f = fc[(size_t) b] * sg.size, m2 = ss (700.0, 1400.0, f), m3 = ss (1900.0, 2800.0, f);
                double peakG = 0.0;
                for (int i = 0; i < 3; ++i) { const double o = std::log2 (f / bf[i]) / 0.42; peakG += std::min (1.6, bg[i]) * std::exp (-0.5 * o * o); }
                const double tg = std::pow (sg.g2, m2 * (1.0 - m3)) * std::pow (sg.g3, m3) * (0.45 + 1.6 * peakG);
                sgTilt[(size_t) b] = was ? sgTilt[(size_t) b] + (tg - sgTilt[(size_t) b]) * k : tg;
            }
            sgFlPh += sg.flutRate * kCtl / sr; sgFlPh -= std::floor (sgFlPh);
            sgViPh += sg.vibRate * kCtl / sr; sgViPh -= std::floor (sgViPh);
            sgFlut = 1.0 - sg.flutDepth * (0.5 - 0.5 * std::cos (sk::twoPi * sgFlPh));
            sgVib = sg.vibCents * 0.01 * std::sin (sk::twoPi * sgViPh);
        }

        SingerDef sg = kSingerDefs[0];
        bool sgOn = false;
        double sgW = 0.0, sgSizeApplied = 1.0, sgFlPh = 0.0, sgViPh = 0.0, sgFlut = 1.0, sgVib = 0.0, sgRingC = 0.0, sgRingV = 0.0;
        int sgVoiceApplied = -1;
        std::array<double, 8> sgRingH {};
        std::array<double, 2> sgNz {};
        std::array<double, kBands> sgTilt {};
        std::array<std::array<sk::Biquad, kBands>, 2> sgBp;
        sk::Rng sgRng;

        static constexpr int kCtl = 32;
        // engine trims, calibrated offline so each voice alone sits near the level of the input
        static constexpr double kTrimV = 1.5, kTrimC = 1.0, kTrimH = 1.0, kTrimD = 0.35, kRevIn = 0.3;

        // 1.6: the voice type moves the 20 bands (and the breath in the carrier) to suit the speaker. 0 is the original layout.
        void tuneBands (int v)
        {
            static constexpr double lo[5]  = { 70.0, 55.0, 110.0, 170.0, 90.0 };
            static constexpr double hi[5]  = { 8500.0, 7000.0, 9500.0, 10500.0, 9000.0 };
            static constexpr double wmx[5] = { 0.65, 0.65, 0.7, 0.75, 0.9 };
            static constexpr double wfl[5] = { 0.0, 0.0, 0.0, 0.0, 0.35 };
            voiceApplied = v;
            for (int b = 0; b < kBands; ++b)
            {
                fc[(size_t) b] = lo[v] * std::pow (hi[v] / lo[v], (double) b / (double) (kBands - 1));
                anBp[(size_t) b].bandpass (sr, fc[(size_t) b], 4.5);
                for (int c = 0; c < 2; ++c) carBp[(size_t) c][(size_t) b].bandpass (sr, fc[(size_t) b], 4.5);
                wn[(size_t) b] = std::max (wfl[v], wmx[v] * ss (3500.0, 6500.0, fc[(size_t) b]));
            }
        }

        //---------------- 1.7 the pitch-synchronous shifter ----------------
        struct Grain { double pos = 0.0, inc = 1.0, wp = 0.0, wi = 0.0, g = 0.0; bool on = false; };
        struct PVoice
        {
            std::array<Grain, kGr> gr {};
            double next = 0.0, am = -1.0e18;
            void reset() { for (auto& g : gr) g.on = false; next = 0.0; am = -1.0e18; }
        };

        inline double readX (double pos) const
        {
            const double fl = std::floor (pos);
            const long long i = (long long) fl;
            const double fr = pos - fl;
            return xb[(size_t) (i & xMask)] * (1.0 - fr) + xb[(size_t) ((i + 1) & xMask)] * fr;
        }

        // the strongest low-passed peak near c (a pitch epoch), never in the future
        double epoch (double c, double T) const
        {
            long long lo = (long long) (c - T / 3.0), hi = (long long) (c + T / 3.0);
            hi = std::min (hi, wIdx - 1);
            lo = std::min (lo, hi);
            long long best = lo; float bv = -1.0e30f;
            for (long long i = lo; i <= hi; ++i) { const float v = xl[(size_t) (i & xMask)]; if (v > bv) { bv = v; best = i; } }
            return (double) best;
        }

        // one output sample of a shifter voice: grains two periods long, taken at your pitch epochs and laid
        // down at the new period (PSOLA, so the formants stay); form > 1 also squeezes each grain (formants up)
        inline double voiceTick (PVoice& v, double ratio, double form, double off)
        {
            v.next -= 1.0;
            if (v.next <= 0.0)
            {
                const double T = voiced ? T0 : T0u;
                const double r = voiced ? sk::clampd (ratio, 0.25, 3.0) : 1.0;
                const double f = sk::clampd (form, 0.62, 1.6);
                const double L = 2.0 * T / f;
                const double p = (double) wIdx + 0.5 * L - (double) dLat - off;
                if (voiced)
                {
                    if (v.am < p - 2.0 * T || v.am > p + T) v.am = epoch (p, T);
                    int guard = 0;
                    while (v.am < p - 0.5 * T && ++guard < 8) v.am = epoch (v.am + T, T);
                }
                else v.am = std::floor (p);
                int k = 0; double oldest = -1.0;
                for (int i = 0; i < kGr; ++i)
                {
                    if (! v.gr[(size_t) i].on) { k = i; oldest = 2.0; break; }
                    if (v.gr[(size_t) i].wp > oldest) { oldest = v.gr[(size_t) i].wp; k = i; }
                }
                auto& g = v.gr[(size_t) k];
                g.on = true; g.pos = v.am - T; g.inc = f; g.wp = 0.0; g.wi = 1.0 / L; g.g = f / r;
                v.next += std::max (8.0, T / r);
            }
            double y = 0.0;
            for (auto& g : v.gr)
            {
                if (! g.on) continue;
                const double wq = g.wp * 1024.0;
                const int wi = (int) wq;
                const double w = hannT[(size_t) wi] + (hannT[(size_t) std::min (1024, wi + 1)] - hannT[(size_t) wi]) * (wq - wi);
                y += readX (g.pos) * w * g.g;
                g.pos += g.inc; g.wp += g.wi;
                if (g.wp >= 1.0) g.on = false;
            }
            return y;
        }

        // pitch (YIN on a 12 kHz copy, every ~5 ms) and the hard tune to Root + Scale
        void detect()
        {
            const int N = yinW + yinMax;
            double e = 0.0;
            for (int j = 0; j < N; ++j) { const double x = decBuf[(size_t) ((decPos - N + j) & (decN - 1))]; seg[(size_t) j] = x; e += x * x; }
            const double rms = std::sqrt (e / N);
            double fNew = 0.0;
            if (rms > gateLin * 0.35)
            {
                double run = 0.0; int tau = -1;
                yd[0] = 1.0;
                for (int t = 1; t <= yinMax; ++t)
                {
                    double d = 0.0;
                    for (int j = 0; j < yinW; ++j) { const double q = seg[(size_t) j] - seg[(size_t) (j + t)]; d += q * q; }
                    run += d;
                    yd[(size_t) t] = run > 0.0 ? d * t / run : 1.0;
                }
                for (int t = yinMin; t < yinMax; ++t)
                    if (yd[(size_t) t] < 0.2) { while (t + 1 < yinMax && yd[(size_t) (t + 1)] < yd[(size_t) t]) ++t; tau = t; break; }
                if (tau > 0)
                {
                    const double a = yd[(size_t) (tau - 1)], b = yd[(size_t) tau], c = yd[(size_t) (tau + 1)];
                    const double den = a - 2.0 * b + c;
                    const double tf = tau + (std::abs (den) > 1.0e-12 ? sk::clampd (0.5 * (a - c) / den, -0.5, 0.5) : 0.0);
                    fNew = decSr / tf;
                }
            }
            if (fNew > 0.0)
            {
                f0h[0] = f0h[1]; f0h[1] = f0h[2]; f0h[2] = fNew;
                if (unvoicedHops > 2) f0h[0] = f0h[1] = fNew;
                const double a = f0h[0], b = f0h[1], c = f0h[2];
                f0 = std::max (std::min (a, b), std::min (std::max (a, b), c));   // median of three
                voiced = true; unvoicedHops = 0;
                T0 = sk::clampd (sr / f0, 8.0, maxT0);

                // hard tune: nearest note of the chord in any octave, held with 0.6 semitone of hysteresis
                const double midi = 69.0 + 12.0 * std::log2 (f0 / 440.0);
                int best = -1000; double bd = 1.0e9;
                if (tuneMode == 0)
                {
                    for (int o = -1; o <= 10; ++o)
                        for (int k = 0; k < kScaleN[curScale]; ++k)
                        {
                            const int n = 12 * o + curKey + kScaleInt[curScale][k] % 12;
                            if (std::abs (n - midi) < bd) { bd = std::abs (n - midi); best = n; }
                        }
                }
                else
                {
                    const int lo = (int) std::floor (midi) - 12;
                    for (int n = lo; n <= lo + 25; ++n)
                        if ((tuneMask >> (((n % 12) + 12) % 12)) & 1u)
                            if (std::abs (n - midi) < bd) { bd = std::abs (n - midi); best = n; }
                }
                if (heldNote < -100 || std::abs (midi - heldNote) > bd + 0.6) heldNote = best;
                const double want = heldNote < -100 ? 0.0 : (heldNote - midi) * sIntone;   // (every Own Note off: not tuned)
                const double glide = 0.04 + 0.96 * sIntone * sIntone * sIntone;
                tuneSt += (want - tuneSt) * glide;
                leadRatio = std::pow (2.0, tuneSt / 12.0);
                tunedHz = f0 * leadRatio;
            }
            else
            {
                if (++unvoicedHops > 20) heldNote = -1000;
                if (unvoicedHops >= 2) voiced = false;   // one missed frame inside a vowel is not a consonant
            }
        }

        void seedStreams()
        {
            rngN.seed (curSeed * 40503u + 5u);
            sgRng.seed (curSeed * 30011u + 17u);
            grng.seed (curSeed * 69069u + 11u);
        }

        void triggerSyl()
        {
            sinceTrig = 0; ++sylCount;
            sylIdx = (sylIdx * 5 + 3) & (kSyl - 1);
            cur = &tab[(size_t) sylIdx];
            sylT = 0.0;
            sylEnv *= 0.35;
            conTimer = (int) (cur->consMs * 0.001 * sr);
            conSvfQ = 1.2;
            conEnv = 0.0;
            // no noise bursts (the struck, snare-like sounds): the consonants are only the nasal hum
            conEnv = 0.0;
            const double tau = std::max (0.001, cur->consMs * 0.001 / 3.0);
            conDecay = std::exp (-1.0 / (tau * sr));
            cConC = svfCoef (cur->consFc, conSvfQ, sr);
        }

        //---------------- glitch ----------------
        inline void glitchStep (double& L, double& R)
        {
            gBuf[0][(size_t) (gW & gMask)] = (float) L;
            gBuf[1][(size_t) (gW & gMask)] = (float) R;
            ++gW;
            if (--gCount <= 0)
            {
                const double beats = kSyncBeats[syncIdx];
                double interval = beats > 0.0 ? 60.0 / hostBpm * beats * sr : sr / std::max(0.05, glitchHz);
                if (beats <= 0.0) interval *= grng.range (0.85, 1.15);
                gCount = std::max (32, (int) interval);
                if (! gActive && gI > 0.01 && grng.uni() < glitchChance) startGlitch();
            }
            if (gActive || gEnv > 1.0e-3)
            {
                gEnv += ((gActive ? 1.0 : 0.0) - gEnv) * (gActive ? gAtt : gRel);
                double eL = 0.0, eR = 0.0;
                switch (gType)
                {
                    case 0:   // stutter, ratcheting down
                    {
                        if (gPos >= gSlice) { gPos = 0; gSlice = std::max ((int) (0.006 * sr), (int) (gSlice * 0.72)); }
                        const double fade = std::min (1.0, std::min ((double) gPos, (double) (gSlice - gPos)) / 24.0);
                        const int idx = gStart + gPos;
                        eL = gBuf[0][(size_t) (idx & gMask)] * fade; eR = gBuf[1][(size_t) (idx & gMask)] * fade;
                        break;
                    }
                    case 1:   // freeze: two overlapping windowed heads on one slice
                    {
                        const double p1 = (double) (gPos % gSlice) / (double) gSlice;
                        const double p2 = p1 < 0.5 ? p1 + 0.5 : p1 - 0.5;
                        const double h1 = sk::hann01 (p1), h2 = sk::hann01 (p2);
                        const int i1 = gStart + (int) (p1 * gSlice), i2 = gStart + (int) (p2 * gSlice);
                        eL = gBuf[0][(size_t) (i1 & gMask)] * h1 + gBuf[0][(size_t) (i2 & gMask)] * h2;
                        eR = gBuf[1][(size_t) (i1 & gMask)] * h1 + gBuf[1][(size_t) (i2 & gMask)] * h2;
                        break;
                    }
                    case 2:   // skip: an earlier moment plays again
                    {
                        const int idx = gW - gSlice;
                        eL = gBuf[0][(size_t) (idx & gMask)]; eR = gBuf[1][(size_t) (idx & gMask)];
                        break;
                    }
                    case 3:   // data burst: a bit pattern at the level of the sound
                    {
                        gBitAcc += gBitRate;
                        if (gBitAcc >= 1.0)
                        {
                            gBitAcc -= 1.0;
                            const uint32_t bit = ((gLfsr >> 0) ^ (gLfsr >> 2) ^ (gLfsr >> 3) ^ (gLfsr >> 5)) & 1u;
                            gLfsr = (gLfsr >> 1) | (bit << 15);
                            gBit = (gLfsr & 1u) ? 1.0 : -1.0;
                        }
                        // 1.20: pw is the machine's level before the level match, so without agc the burst came out up to 16 times too loud;
                        // and full-band bits at the voice's own level still sting, so they sit 9 dB under it,
                        // and lower still when most of that level is sub (pwHi: what the voice has above about 1.2 kHz)
                        const double a = std::min (std::sqrt (std::max (pw, 0.0)) * agc * 0.35, 1.5 * std::sqrt (std::max (pwHi, 0.0)));
                        eL = eR = gBit * a;
                        break;
                    }
                    default: break;   // dropout
                }
                ++gPos;
                if (--gLeft <= 0) gActive = false;
                const double w = gEnv * gAmt;
                L += (eL - L) * w; R += (eR - R) * w;
                glitchLimit (L, R);
            }
            else { gEnv = 0.0; if (gLim < 0.9999) glitchLimit (L, R); else gLim = 1.0; }
        }
        // glitches can be far louder than the voice (bit bursts, a stutter on a peak): a fast peak limiter, active while a glitch runs and until its gain has recovered
        inline void glitchLimit (double& L, double& R)
        {
            constexpr double ceil = 0.5;                                   // -6 dBFS
            const double pk = std::max (std::abs (L), std::abs (R));
            if (pk * gLim > ceil) gLim = ceil / pk;                         // instant attack
            else gLim += (1.0 - gLim) * 0.0005;                             // release, about 40 ms
            L *= gLim; R *= gLim;
        }
        double gLim = 1.0;

        void startGlitch()
        {
            const double u = grng.uni();
            if (gtMask == 31) gType = u < 0.30 ? 0 : (u < 0.48 ? 1 : (u < 0.68 ? 2 : (u < 0.82 ? 3 : 4)));
            else
            {
                // 1.9: the same weights (30, 18, 20, 14, 18 %), among the allowed types only; none allowed means no glitch
                static constexpr double w[5] = { 0.30, 0.18, 0.20, 0.14, 0.18 };
                double tot = 0.0;
                for (int t = 0; t < 5; ++t) if (gtMask & (1 << t)) tot += w[t];
                if (tot <= 0.0) return;
                double acc = 0.0; gType = -1;
                for (int t = 0; t < 5 && gType < 0; ++t) if (gtMask & (1 << t)) { acc += w[t]; if (u * tot < acc) gType = t; }
                for (int t = 4; t >= 0 && gType < 0; --t) if (gtMask & (1 << t)) gType = t;
            }
            const double dm = 0.4 + 0.8 * gI;
            gAmt = 0.55 + 0.45 * gI;
            gPos = 0;
            switch (gType)
            {
                case 0: gSlice = (int) (grng.range (0.015, 0.12) * sr); gLeft = (int) (grng.range (0.08, 0.4) * dm * sr); gStart = gW - gSlice; break;
                case 1: gSlice = (int) (grng.range (0.03, 0.09) * sr); gLeft = (int) (grng.range (0.1, 0.5) * dm * sr); gStart = gW - gSlice; gAmt = 0.8 + 0.2 * gI; break;
                case 2: gSlice = (int) (grng.range (0.08, 0.4) * sr); gLeft = (int) (grng.range (0.06, 0.25) * dm * sr); break;
                case 3: gSlice = 0; gLeft = (int) (grng.range (0.006, 0.06) * dm * sr); gBitRate = grng.range (2000.0, 12000.0) / sr; gBitAcc = 0.0; gLfsr = 0xACE1u + (uint32_t) grng.below (4000); gAmt = 0.4 + 0.6 * gI; break;
                default: gSlice = 0; gLeft = (int) (grng.range (0.015, 0.14) * dm * sr); gAmt = std::min (1.0, 0.5 + 0.5 * gI) ; break;
            }
            if (gType == 4) { gAmt = 0.6 + 0.4 * gI; }
            gSlice = std::max (gSlice, 16);
            gLeft = std::max (gLeft, 32);
            gActive = true;
            ++gCountTotal;
        }

        //---------------- control rate ----------------
        void control()
        {
            const auto P = [this] (int i) { return (double) prm[(size_t) i]; };
            const double k = snap ? 1.0 : 0.07;
            const auto sm = [k] (double& s, double t) { s += (t - s) * k; };

            sm (sA, P (pAwakening) * 0.01);
            sm (sIntone, P (pIntone) * 0.01);
            sm (sVoc, P (pVocoder) * 0.01);
            sm (sCant, P (pCant) * 0.01);
            sm (sChoir, P (pChoir) * 0.01);
            sm (sDepth, P (pDepth) * 0.01);
            sm (sMetal, P (pMetal) * 0.01);
            sm (sCrush, P (pCrush) * 0.01);
            sm (sGlitch, P (pGlitch) * 0.01);
            sm (sChamber, P (pChamber) * 0.01);
            sm (sSpread, P (pSpread) * 0.02);   // 1.9: 1 is the original choir width
            sm (sPre, P (pPreDelay));
            sm (sTone, P (pTone) * 0.01);
            gtMask = (P (pGtStutter) > 0.5 ? 1 : 0) | (P (pGtFreeze) > 0.5 ? 2 : 0) | (P (pGtSkip) > 0.5 ? 4 : 0) | (P (pGtBit) > 0.5 ? 8 : 0) | (P (pGtDrop) > 0.5 ? 16 : 0);
            if (std::abs (sSpread - spreadApplied) > 1.0e-6)
            {
                spreadApplied = sSpread;
                for (int i = 0; i < kChoirV; ++i) sk::panGains (chPan[(size_t) i] * sSpread, chGl[(size_t) i], chGr[(size_t) i]);
                for (int i = 0; i < 8; ++i) sk::panGains (hPan[(size_t) i] * sSpread, hGl[(size_t) i], hGr[(size_t) i]);
            }
            sm (sMix, P (pMix) * 0.01);
            sm (sOut, sk::dbToLin (P (pOutput)));
            sm (sDetune, P (pDetune));
            const double A = sA;
            const int n = kCtl;
            const double wFx = ss (0.1, 0.9, A);

            const auto put = [&] (Ramp& r, double t) { if (snap) r.snapTo (t); else r.to (t, n); };
            put (rV, ss (0.0, 0.55, A) * sVoc);
            put (rC, ss (0.2, 0.8, A) * sCant);
            put (rH, ss (0.4, 1.0, A) * sChoir * 0.55);
            sMight += ((P (pMight) * 0.01) - sMight) * k;
            sMightPrev = sMight;
            put (rD, wFx * std::min (1.5, sDepth + 0.4 * sMight));
            put (rMetal, wFx * sMetal);
            put (rCrush, wFx * sCrush);
            put (rChamber, wFx * sChamber * 0.8);
            put (rDry, 1.0 - sMix * ss (0.05, 0.9, A));
            put (rMix, sMix);
            put (rOut, sOut);
            const int room = (int) std::lround (P (pRoom));
            put (rRoomA, room == 0 ? 1.0 : 0.0);
            put (rRoomB, room == 1 ? 1.0 : 0.0);

            // 1.7: Generated vs your voice
            sm (sSource, P (pSource) * 0.01);
            sm (sLead, P (pLead) * 0.01);
            sm (sRobot, P (pRobot) * 0.01);
            sm (sShift, P (pShift));
            sm (sForm, P (pFormant) * 0.01);
            {
                const double G = sSource;
                put (rGen, testMute == 1 ? 0.0 : G);
                put (rIn, testMute == 2 ? 0.0 : 1.0 - G);
                put (rLead, ss (0.0, 0.5, A) * sLead);
                put (rChIn, ss (0.25, 0.9, A) * sChoir);
                put (rDepIn, wFx * std::min (1.5, sDepth + 0.4 * sMightPrev));
                put (rRobot, sRobot);
                follow = 1.0 - ss (0.5, 1.0, G);
                freeRun = G > 0.5;
                gForm = sk::clampd (std::pow (2.0, sForm * 0.5), 0.62, 1.6);
                shOn = std::abs (sShift) > 0.5;
                shInc = sShift / sr;
                aShX = 1.0 - sk::timeCoef (0.02, sr);
            }

            gI = sGlitch * wFx;
            glitchHz = P (pGlitchRate);
            glitchChance = P (pGlitchChance) * 0.01;
            syncIdx = juceClampInt ((int) std::lround (P (pGlitchSync)), 0, 4);
            gAtt = 1.0 - sk::timeCoef (0.0015, sr);
            gRel = 1.0 - sk::timeCoef (0.004, sr);

            limiter.setCeiling (sk::dbToLin (P (pCeiling)));
            {
                static constexpr double gateOff[5] = { 0.0, 0.0, -2.0, -4.0, -8.0 };
                const int vt = juceClampInt ((int) std::lround (P (pVoice)), 0, 4);
                if (vt != voiceApplied) tuneBands (vt);
                gateLin = sk::dbToLin (P (pGate) + gateOff[vt]);
                const double mt = sMight * wFx;
                slam.set (mt * 0.8, mt * 0.7, mt * 0.5, mt);
            }
            carrierType = juceClampInt ((int) std::lround (P (pCarrier)), 0, 3);

            singerControl();
            waveAndFinishControl (put, k);

            // the note
            const int key = juceClampInt ((int) std::lround (P (pRoot)), 0, 11);
            const int oct = juceClampInt ((int) std::lround (P (pOctave)), 1, 4);
            const double midi = 12.0 * (oct + 1) + key;
            rootHz = 440.0 * std::pow (2.0, (midi - 69.0) / 12.0);
            const int scale = juceClampInt ((int) std::lround (P (pScale)), 0, 4);
            const int nN = kScaleN[scale];
            const double loose = 1.0 - sIntone;
            curKey = key; curScale = scale;
            {
                const int mode = juceClampInt ((int) std::lround (P (pTune)), 0, kTuneN - 1);
                const unsigned mask = mode == 0 ? 0u : noteMask (mode, key);
                if (mode != tuneMode || mask != tuneMask) heldNote = -1000;
                tuneMode = mode; tuneMask = mask;
            }
            robInc = rootHz / sr;

            // 1.7 the choir of your voice: Unison copies on the chord tones (odd ones an octave down), Detune spreads them
            {
                nCh = std::max (1, std::min ((int) std::lround (P (pUnison)), kChoirV));
                for (int i = 0; i < kChoirV; ++i)
                {
                    int iv = kScaleInt[scale][(i + 1) % nN];
                    if (i & 1) iv -= 12;
                    if (iv > 12) iv -= 12;
                    chRatio[(size_t) i] = leadRatio * std::pow (2.0, (iv + sDetune * chDet[(size_t) i] * 0.01) / 12.0);
                    chFormNow[(size_t) i] = gForm * chForm[(size_t) i] * (iv < 0 ? 0.9 : 1.0);
                }
            }

            // syllable machine: pace, progress and the wandering inflection
            const double rate = 2.0 + 10.0 * P (pCadence) * 0.01;
            minGap = (int) (0.55 / rate * sr);
            maxLen = (int) (1.5 / rate * sr);
            sylT += kCtl / sr;
            const double dur = 0.8 / rate;
            const double u = std::min (1.0, sylT / dur);
            const double tgtWander = cur->c0 + (cur->c1 - cur->c0) * u;
            wander += (tgtWander - wander) * 0.15;
            const double wanderSt = wander * loose * 1.6;

            // vocoder chant stack
            {
                const int uni = std::max (1, std::min ((int) std::lround (P (pUnison)), kOsc / nN));
                const double cents = sDetune;
                for (int i = 0; i < kOsc; ++i)
                {
                    const int note = i % nN, uidx = i / nN;
                    const bool active = uidx < uni;
                    double spread = uidx == 0 ? 0.0 : slotSpread[(size_t) i];
                    slotLfoPh[(size_t) i] += slotLfoRate[(size_t) i] * kCtl / sr;
                    slotLfoPh[(size_t) i] -= std::floor (slotLfoPh[(size_t) i]);
                    const double drift = std::sin (sk::twoPi * slotLfoPh[(size_t) i]) * 4.0 * loose;
                    const double st = kScaleInt[scale][note] + wanderSt * 0.8 + (cents * spread + drift) * 0.01 + sgVib + vibSt;
                    const double fT = sk::clampd (rootHz * std::pow (2.0, st / 12.0), 20.0, sr * 0.2);
                    const double wgt = note == 0 ? 1.0 : 0.7;
                    const double aT = active ? wgt / std::sqrt ((double) (uni * nN)) : 0.0;
                    if (snap) { slotF[(size_t) i] = fT; slotA[(size_t) i] = aT; }
                    else { slotF[(size_t) i] += (fT - slotF[(size_t) i]) * 0.2; slotA[(size_t) i] += (aT - slotA[(size_t) i]) * 0.12; }
                    if (slotA[(size_t) i] < 1.0e-5 && aT == 0.0) slotA[(size_t) i] = 0.0;
                    slotInc[(size_t) i] = slotF[(size_t) i] / sr;
                }
                // comb-noise carrier: pitched hiss on the first notes
                nCombs = std::min (kCombs, nN);
                combFb = 0.975;
                combNorm = std::sqrt (1.0 - combFb * combFb) / std::sqrt ((double) nCombs) * 0.8;
                for (int c = 0; c < nCombs; ++c)
                {
                    combW[(size_t) c] = 1.0;
                    for (int s = 0; s < 2; ++s)
                    {
                        const double f = slotF[(size_t) c] * std::pow (2.0, (s ? 1.0 : -1.0) * cents * 0.004 / 12.0);
                        const double d = sk::clampd (sr / std::max (f, 20.0), 8.0, sr * 0.05);
                        combD[(size_t) (c * 2 + s)] = d;
                    }
                }
                // the high bands hiss a little more when the voice is sibilant
                sibilant = sk::clampd (bandEnv[(size_t) (kBands - 3)].v / (bandEnv[(size_t) (kBands / 2)].v + 1.0e-6) * 0.5, 0.0, 1.0);
            }

            // cant voice
            {
                double degSt = (loose > 0.12 && cur->alt) ? (double) kScaleInt[scale][cur->degree % nN] : 0.0;
                const double st = degSt + wander * loose * 1.6 + sgVib + vibSt;
                double fT = sk::clampd (rootHz * std::pow (2.0, st / 12.0), 20.0, sr * 0.2);
                // 1.7: the cant sings on your tuned pitch (up to Generated 50 %, then back to its own contour)
                if (follow > 1.0e-3 && tunedHz > 20.0) fT = std::exp (std::log (fT) * (1.0 - follow) + std::log (sk::clampd (tunedHz, 20.0, sr * 0.2)) * follow);
                if (snap) cF = fT; else cF += (fT - cF) * 0.25;
                incL = cF * (1.0 - 0.0012) / sr; incR = cF * (1.0 + 0.0012) / sr;
                double v1, v2, v3;
                const Vowel& a = kVowelTab[sg.vowel[cur->vA]];
                const Vowel& b = kVowelTab[sg.vowel[cur->vB]];
                const double vu = ss (0.0, 1.0, u);
                v1 = a.f1 + (b.f1 - a.f1) * vu; v2 = a.f2 + (b.f2 - a.f2) * vu; v3 = a.f3 + (b.f3 - a.f3) * vu;
                double tgtAmp = 1.0;
                if (cur->cons == 3 && conTimer > 0) { v1 = 270.0; v2 = 1100.0; v3 = 2300.0; tgtAmp = 0.55; }
                conTimer -= kCtl;
                for (int i = 0; i < 3; ++i) {}
                if (snap) { vNow[0] = v1; vNow[1] = v2; vNow[2] = v3; vowelAmp = tgtAmp; }
                else { const double gl = 0.3 * sg.glide; vNow[0] += (v1 - vNow[0]) * gl; vNow[1] += (v2 - vNow[1]) * gl; vNow[2] += (v3 - vNow[2]) * gl; vowelAmp += (tgtAmp - vowelAmp) * 0.3; }
                cC1 = svfCoef (vNow[0] * sg.size, 6.0 * sg.q, sr);
                cC2 = svfCoef (vNow[1] * sg.size, 9.0 * sg.q * sg.q2, sr);
                cC3 = svfCoef (vNow[2] * sg.size, 12.0 * sg.q, sr);
                // how loud your voice is now against its recent peak
                const double nl = sk::clampd (envFast.v / std::max (peak, 1.0e-4), 0.0, 1.0);
                loudSm += (std::sqrt (nl) - loudSm) * 0.25;
            }

            // choir
            {
                const double vph = vowelPh;
                vowelPh += kCtl / sr / 14.0; vowelPh -= std::floor (vowelPh);
                const int* seq = sg.choir;
                const double pos = vph * 4.0;
                const int i0 = (int) pos % 4, i1 = (i0 + 1) % 4;
                const double fr = ss (0.0, 1.0, pos - std::floor (pos));
                const Vowel& a = kVowelTab[seq[i0]];
                const Vowel& b = kVowelTab[seq[i1]];
                hC1 = svfCoef ((a.f1 + (b.f1 - a.f1) * fr) * sg.size, 7.0 * sg.q, sr);
                hC2 = svfCoef ((a.f2 + (b.f2 - a.f2) * fr) * sg.size, 8.0 * sg.q * sg.q2, sr);
                hC3 = svfCoef ((a.f3 + (b.f3 - a.f3) * fr) * sg.size, 10.0 * sg.q, sr);
                for (int i = 0; i < 8; ++i)
                {
                    const int note = i % nN;
                    const double st = kScaleInt[scale][note] + hDet[(size_t) i] * 0.01 + wanderSt * 0.3 + sgVib + vibSt;
                    const double f = sk::clampd (rootHz * std::pow (2.0, st / 12.0) * (i < 4 ? 1.0 : 2.0), 20.0, sr * 0.2);
                    if (snap) hF[(size_t) i] = f; else hF[(size_t) i] += (f - hF[(size_t) i]) * 0.2;
                    hInc[(size_t) i] = hF[(size_t) i] / sr;
                }
            }

            // sub-octave
            {
                double f = rootHz * 0.5;
                if (f < 28.0) f = rootHz;
                subInc = f / sr;
            }

            // metal: tuned to the root
            {
                ringInc = rootHz * 4.0 / sr;
                metalD = sk::clampd (sr / rootHz, 8.0, sr * 0.05);
                metalFb = 0.45 + 0.4 * sMetal;
                if (sMetal > 0.01)
                    for (int c = 0; c < 2; ++c) tin[c].peaking (sr, std::min (rootHz * 7.0, 7000.0), 6.0, 9.0 * sMetal);
                else for (int c = 0; c < 2; ++c) tin[c].bypass();
            }

            // crush
            {
                const double c = sCrush;
                const double bits = 16.0 - 11.0 * c;
                crushLevels = std::pow (2.0, bits - 1.0);
                const double hold = 1.0 + 11.0 * std::pow (c, 1.5);
                crushStep = 1.0 / hold;
            }

            // level match: the machine sits where your voice did
            if (pin > 1.0e-8 && pw > 1.0e-10)
            {
                const double tgt = sk::clampd (std::sqrt (pin / pw) * 0.85, 0.05, 10.0);
                agc += (tgt - agc) * (tgt < agc ? 0.08 : 0.012);
            }
            snap = false;
        }

        static int juceClampInt (int x, int lo, int hi) { return x < lo ? lo : (x > hi ? hi : x); }

        //======================================================================
        double sr = 48000.0;
        int ctl = 0;
        bool snap = true;
        std::array<float, kNumParams> prm {};
        unsigned int curSeed = 1u;
        double hostBpm = 120.0;

        // smoothed parameters and ramps
        double sA = 0.7, sIntone = 0.85, sVoc = 0.8, sCant = 0.45, sChoir = 0.35, sDepth = 0.35, sMetal = 0.25, sCrush = 0.0,
               sGlitch = 0.15, sChamber = 0.3, sMix = 1.0, sOut = 1.0, sDetune = 25.0;
        Ramp rV, rC, rH, rD, rMetal, rCrush, rChamber, rDry, rMix, rOut, rRoomA, rRoomB;

        // analysis
        sk::Env envFast, envSlow;
        std::array<sk::Env, kBands> bandEnv;
        std::array<sk::Biquad, kBands> anBp;
        std::array<std::array<sk::Biquad, kBands>, 2> carBp;
        std::array<double, kBands> fc {}, wn {};
        double peak = 0.0, peakC = 0.9999, gateLin = 0.004, sibilant = 0.0;
        bool act = false;
        int sinceTrig = 1 << 20, minGap = 4000, maxLen = 10000;
        double dn = 1.0e-13;

        // note
        double rootHz = 73.4;
        double wander = 0.0;

        // chant stack
        int carrierType = 0, nCombs = 2;
        std::array<double, kOsc> ph {}, slotInc {}, slotA {}, slotF {}, slotSpread {}, slotPw {}, slotLfoRate {}, slotLfoPh {}, slotGl {}, slotGr {};
        std::array<sk::Ring, kCombs * 2> voiceComb;
        std::array<double, kCombs> combW {};
        std::array<double, kCombs * 2> combD {};
        double combFb = 0.975, combNorm = 0.1;

        // cant
        std::array<Syllable, kSyl> tab {};
        const Syllable* cur = nullptr;
        int sylIdx = 0, sylCount = 0, conTimer = 0, conType = 0;
        double sylT = 0.0, sylEnv = 0.0, conEnv = 0.0, conDecay = 0.99, conGain = 1.0, conSvfQ = 1.0, loudSm = 0.0, vowelAmp = 1.0;
        double aSylAtt = 0.01, aSylRel = 0.001;
        double cF = 73.4, cphL = 0.0, cphR = 0.0, incL = 0.001, incR = 0.001;
        std::array<double, 3> vNow { 600.0, 1200.0, 2400.0 };
        SvfC cC1, cC2, cC3, cConC;
        std::array<std::array<Svf, 3>, 2> cf;
        Svf conSvf;

        // choir
        std::array<double, 8> hph {}, hInc {}, hF {}, hDet {}, hPh0 {}, hGl {}, hGr {};
        std::array<std::array<Svf, 3>, 2> hf;
        SvfC hC1, hC2, hC3;
        double chEnv = 0.0, aChAtt = 0.001, aChRel = 0.0001, vowelPh = 0.0, vowelPh0 = 0.0;

        // sub
        double subPh = 0.0, subInc = 0.001, subEnv = 0.0, aSubAtt = 0.001, aSubRel = 0.0002;

        // 1.15 armour
        void armour (double& bL, double& bR)
        {
            armHmS += (prm[pHelmet] * 0.01 - armHmS) * 0.0015;   // (about 14 ms: a preset switch never clicks)
            const double hm = armHmS < 1.0e-4 ? 0.0 : armHmS;
            if (hm <= 0.0) { armEnv = 0.0; armHold = 0.0; return; }
            const double lvl = std::max (std::abs (bL), std::abs (bR));
            armEnv += (lvl - armEnv) * (lvl > armEnv ? 0.02 : 0.0004);
            const double e = std::min (1.0, armEnv * 4.0);
            if (hm > 0.0)
            {   // a short cavity: a ringing 3.1 ms comb and a thickening round 280 Hz
                const double dL = armCombL.read (sr * 0.0031), dR = armCombR.read (sr * 0.0031);
                const double yL = bL + 0.55 * hm * dL, yR = bR + 0.55 * hm * dR;
                armCombL.push (yL * 0.9); armCombR.push (yR * 0.9);
                const double lo = armHelBp[0].process (yL), ro = armHelBp[1].process (yR);
                bL = yL * (1.0 - 0.15 * hm) + 1.4 * hm * lo; bR = yR * (1.0 - 0.15 * hm) + 1.4 * hm * ro;
            }
        }
        double armHmS = 0.0, armHold = 0.0, armEnv = 0.0, armSquelch = 0.0, armNoise = 0.0, armWhinePh = 0.0, armGrindPh = 0.0; bool armWasOn = false;
        sk::Ring armCombL, armCombR; std::array<sk::Biquad, 2> armHelBp; sk::Rng armRng;

        // metal, crush
        std::array<sk::Ring, 2> combRing;
        std::array<sk::Biquad, 2> tin;
        double ringPh = 0.0, ringInc = 0.01, metalD = 100.0, metalFb = 0.5;
        double crushL = 0.0, crushR = 0.0, crushPh = 0.0, crushStep = 1.0, crushLevels = 32768.0;

        // level match
        sk::Slam slam;
        int voiceApplied = 0;
        double sMight = 0.0;
        double pin = 0.0, pw = 0.0, pwHi = 0.0, pK = 0.0005, agc = 1.0;

        // glitch
        sk::Rng grng, rngN;
        std::array<std::vector<float>, 2> gBuf;
        int gN = 65536, gMask = 65535, gW = 0, gCount = 1000, gPos = 0, gLeft = 0, gSlice = 1000, gStart = 0, gType = 0, gCountTotal = 0, syncIdx = 0;
        bool gActive = false;
        double gEnv = 0.0, gAmt = 1.0, gI = 0.0, glitchHz = 2.0, glitchChance = 0.5, gAtt = 0.05, gRel = 0.02, gBitRate = 0.2, gBitAcc = 0.0, gBit = 1.0;
        uint32_t gLfsr = 0xACE1u;

        // chamber, output
        sk::Fdn8 rvA, rvB;
        sk::Limiter limiter;
        sk::Delta delta;
        sk::Spatial spatial;
        sk::Bus bus;
        sk::Pan panL, panR;
        double dcC = 0.999;
        std::array<double, 2> dcS {};
        double outLvl = 0.0, inLvl = 0.0, vocView = 0.0, cantView = 0.0, choirView = 0.0;

        // 1.7 your voice
        int dLat = 1536, xN = 8192, xMask = 8191;
        std::vector<float> xb, xl, decBuf;
        std::vector<double> seg, yd;
        long long wIdx = 0;
        sk::Ring dryL, dryR;
        std::array<sk::Biquad, 2> xLp;
        int decF = 4, decN = 1024, decCnt = 0, hop = 256, hopCnt = 256, yinW = 264, yinMax = 184, yinMin = 13, unvoicedHops = 99, heldNote = -1000;
        long long decPos = 0;
        double decSr = 12000.0, f0 = 0.0, T0 = 240.0, T0u = 240.0, maxT0 = 738.0, tuneSt = 0.0, leadRatio = 1.0, tunedHz = 0.0;
        std::array<double, 3> f0h {};
        bool voiced = false;
        int curKey = 2, curScale = 1, nCh = 3;
        std::array<float, 1025> hannT {};
        PVoice lead, depthV;
        std::array<PVoice, kChoirV> chV;
        std::array<double, kChoirV> chDet {}, chForm {}, chOff {}, chGl {}, chGr {}, chRatio {}, chFormNow {};
        std::array<Ap2, 4> hA, hB;
        double hBz = 0.0, shPh = 0.0, shInc = 0.0, shX = 0.0, aShX = 0.001, robPh = 0.0, robInc = 0.001, leadPow = 0.0, aPow = 0.001;
        bool shOn = false, freeRun = false;
        // 1.9
        std::array<double, kChoirV> chPan {};
        std::array<double, 8> hPan {};
        double sSpread = 1.0, spreadApplied = 1.0, sPre = 0.0, sTone = 0.0, aTone = 0.1, tlL = 0.0, tlR = 0.0;
        sk::Ring preRing;
        int gtMask = 31;
        double sSource = 0.25, sLead = 0.7, sRobot = 0.0, sShift = 0.0, sForm = 0.0, gForm = 1.0, follow = 1.0, sMightPrev = 0.0;
        Ramp rGen, rIn, rLead, rChIn, rDepIn, rRobot;
        static constexpr double kTrimChIn = 0.9, kTrimDin = 0.8;
        // 1.22
        WaveVoice wave;
        bool waveOn = false, lowOn = false, highOn = false, clHold = false;
        int waveTable = 0, tuneMode = 0;
        unsigned tuneMask = 0;
        double sWavePos = 0.0, sWaveFm = 0.0, vibPh = 0.0, vibSt = 0.0, vibR = 1.0;
        Ramp rWave, rWiden, rDeEss;
        std::array<sk::Biquad, 2> cutLo, cutHi;
        double lowNow = 20.0, highNow = 20000.0, widPh = 0.0, cleanLin = 0.0, clG = 1.0, clAtt = 0.01, clRel = 0.001;
        double aDs = 0.5, dsAtt = 0.01, dsRel = 0.001, dsHiEnv = 0.0, dsAllEnv = 0.0;
        std::array<double, 2> dsLp {};
        std::array<sk::Ring, 2> widRing;
    };
}
