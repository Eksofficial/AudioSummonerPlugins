#pragma once

// Thud DSP (plain C++, no JUCE): a low-end designer.
//
//   input -> detector (band-limited fast / slow followers) -> hit events -> thump voices (a tuned tone that moves in pitch, a soft or hard attack)
//         -> Swell (a tone that follows the sound's level, for whooshes) -> Make Room (the dry sound's lows go down while it plays)
//         -> route (front / centre / round / LFE) -> look-ahead true-peak limiter
//
// Every tone is held to the low end: a 4th-order low-pass at Lock x its note (never above 400 Hz; Punch opens it for its first 10 ms or so) and a 25 Hz high-pass. Click and Air are the only parts above it.
// The dry sound is delayed by Look-ahead (and Pre-roll in the Swell modes) so a thump starts on the front of its hit; the latency is reported.
// processMulti: in = 8 slots (L R C LFE Ls Rs Lsr Rsr), numIn = 1, 2, 6 or 8; out = the same slots.

#include "SkDsp.h"
#include "SkSpatial.h"
#include "ThudBass.h"
#include "ThudParams.h"
#include "ThudSize.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <vector>

namespace thd
{
    constexpr int kVoices = 12, kLive = 8;

    inline double polyblep (double t, double dt)
    {
        if (t < dt) { t /= dt; return t + t - t * t - 1.0; }
        if (t > 1.0 - dt) { t = (t - 1.0) / dt; return t * t + t + t + 1.0; }
        return 0.0;
    }

    // one tone source: five shapes, the low-end lock, three streams (left, centre, right)
    struct Osc
    {
        double ph = 0.0, ph2 = 0.0, pwm = 0.0, sp[7] = {}, detR[7] = {}, detAt = -1.0;
        bool wide = false;                       // the saw's left and right streams have sounded: they ring out when the shape changes
        sk::Biquad lp[3][2];
        void start (const double* phases, double sr, double lockHz)
        {
            ph = ph2 = pwm = 0.0; wide = false; for (int i = 0; i < 7; ++i) sp[i] = phases ? phases[i] : 0.0;
            setLock (sr, lockHz); for (auto& s : lp) for (auto& b : s) b.reset();
        }
        void setLock (double sr, double hz)
        {
            for (auto& s : lp) { s[0].lowpass (sr, hz, 0.5412); s[1].lowpass (sr, hz, 1.3066); }
        }
        // f in Hz; returns the three streams
        inline void process (int shape, double f, double sr, double pw, double pwmDepth, double pwmRate, double detune, double spread, double small,
                             double& l, double& c, double& r)
        {
            const double dt = std::min(0.45, f / sr);
            double lo = 0.0, ce = 0.0, ro = 0.0;
            switch (shape)
            {
                case 0: ce = std::sin (sk::twoPi * ph); break;
                case 1: ce = ph < 0.25 ? 4.0 * ph : (ph < 0.75 ? 2.0 - 4.0 * ph : 4.0 * ph - 4.0); break;
                case 2: ce = std::tanh (3.0 * std::sin (sk::twoPi * ph)) * 1.0050; break;
                case 3:
                {
                    pwm += pwmRate / sr; if (pwm >= 1.0) pwm -= 1.0;
                    const double w = std::clamp (pw + pwmDepth * std::sin (sk::twoPi * pwm), 0.05, 0.95);
                    double v = ph < w ? 1.0 : -1.0;
                    v += polyblep (ph, dt); v -= polyblep (sk::frac (ph + 1.0 - w), dt);
                    ce = v - (2.0 * w - 1.0);
                    break;
                }
                default:
                {
                    static const double det[7] = { -1.0, -0.6, -0.25, 0.0, 0.25, 0.6, 1.0 };
                    if (detune != detAt) { detAt = detune; for (int i = 0; i < 7; ++i) detR[i] = std::pow (2.0, det[i] * detune / 1200.0); }
                    double g[7];
                    for (int i = 0; i < 7; ++i)
                    {
                        const double fi = f * detR[i], d = std::min (0.45, fi / sr);
                        double& p = sp[i];
                        g[i] = 2.0 * p - 1.0 - polyblep (p, d);
                        p += d; if (p >= 1.0) p -= 1.0;
                    }
                    const double Lg = (g[0] + g[1] + g[2]) * (0.75 / 3.0), Rg = (g[4] + g[5] + g[6]) * (0.75 / 3.0), Cg = g[3];
                    lo = Lg * spread * 1.2; ro = Rg * spread * 1.2; ce = Cg + (Lg + Rg) * (1.0 - spread) * 1.2;
                    break;
                }
            }
            ph += dt; if (ph >= 1.0) ph -= 1.0;
            if (small > 0.0) { ph2 += 2.0 * dt; if (ph2 >= 1.0) ph2 -= 1.0; ce += small * 0.6 * std::sin (sk::twoPi * ph2); }
            c = lp[1][1].process (lp[1][0].process (ce));
            if (shape == 4) wide = true;
            if (wide)
            {
                l = lp[0][1].process (lp[0][0].process (lo)); r = lp[2][1].process (lp[2][0].process (ro));
                if (shape != 4 && std::abs (l) + std::abs (r) < 1.0e-7) { wide = false; for (int i = 0; i < 3; i += 2) for (auto& b : lp[i]) b.reset(); }
            }
            else l = r = 0.0;
        }
    };

    struct Voice
    {
        bool on = false; int dying = 0;
        double age = 0.0, att = 0.001, len = 0.2, f0 = 55.0, drop = 0.0, dropT = 0.04, amp = 1.0;
        double clickAmp = 0.0, airAmp = 0.0, airS = 0.0, prevN = 0.0, env = 0.0, sat = 0.0;
        double nPh = 1.0, c0 = 0.0, c1 = 0.0, a0 = 0.0;                      // Click and Air above 48 kHz: their noise runs on a 48 kHz clock
        double pk = 0.0, ampK = 1.0, ampS = 1.0, ampSign = 1.0, lockBase = 400.0, punch = 0.0; int pkLeft = 0;   // 1.7.0: the level follows the hit's own peak for its first 15 ms; Punch
        Osc osc;
    };

    class Dsp
    {
    public:
        enum Command { cmdNone = 0, cmdFire = 1, cmdFireStrong = 2, cmdWhoosh = 3, cmdFireHard = 4, cmdAutoSens = 5, cmdAutoStop = 6 };   // Fire is a typical hit; Fire Strong is full strength (old); Fire Hard is full strength AND the hardest case of Hard Hits
        struct View
        {
            float fastDb = -120.0f, slowDb = -120.0f, thrDb = -120.0f;     // the detector now
            float thump = 0.0f, swell = 0.0f, duck = 0.0f, pitchNow = 0.0f; // 0..1 levels, Hz
            unsigned int hits = 0; float lastStrength = 0.0f, lastPitch = 0.0f;
            float inLevel = 0.0f, outLevel = 0.0f, whoosh = 0.0f, limGr = 0.0f;
            int slots = 2, voices = 0;
            float bassIn = 0.0f, bassS1 = 0.0f, bassS2 = 0.0f, bassF = 0.0f, bassGr = 0.0f;   // Bass: the low range, the two subs' levels, the tracked Hz, Stabilise's reduction
            float lastHard = 0.0f;                                          // how hard the last hit was (0..1: deeper, lower, saturated)
            float effPitch = 55.0f, effLen = 0.22f, effDrop = 7.0f, effAtt = 0.001f;   // the thump as the controls and Weight make it
            float autoProgress = -1.0f;                                     // Auto Sensitivity: -1 idle, 0..1 listening
            float autoSens = -1.0f; unsigned int autoDone = 0;             // its answer (-1: too few hits heard) and a count that ticks once per answer
            float swellDb = -120.0f, swellLvl = 0.0f, lastPeakDb = -120.0f; // 1.7.0: what the whoosh follower hears (dB), how far up the swell is (0..1), the last hit's peak
        };

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            maxDelay = (int) std::lround (1.2605 * sr) + 16; aDly.assign ((size_t) maxDelay + 1, 0.0f); size.prepare (sr);
            for (auto& d : dly) d.assign ((size_t) maxDelay + 1, 0.0);
            lim.prepareBassSafe (sr, 3.0, 120.0); bass.prepare (sr);
            ampA = 1.0 - std::exp (-1.0 / (0.002 * sr));
            // these were tuned per sample at 48 kHz: the same times at every rate
            leadS = std::max (12, (int) std::lround (0.00025 * sr)); dyingS = std::max (150.0, std::round (0.003125 * sr)); followN = (int) (0.015 * sr);
            fadeN = std::max (1, (int) std::lround (0.010 * sr)); dipStep = 1.0 / std::max (1.0, std::round (0.003 * sr));
            lfK = at48 (0.06); duckUp = at48 (0.012); duckDn = at48 (0.0006); glideK = at48 (0.002); pkFall = 1.0 - at48 (1.0 - 0.9997); if (sr == 48000.0) pkFall = 0.9997;
            nStep = 48000.0 / sr;
            whGain = sr == 48000.0 ? 1.0 : std::sqrt (sr / 48000.0);
            swLockK = 1.0 - std::exp (-16.0 / (0.005 * sr));
            eUp = 1.0 - std::exp (-1.0 / (0.004 * sr)); eDn = 1.0 - std::exp (-1.0 / (0.040 * sr));
            cached = false;
            reset();
        }
        void reset()
        {
            for (auto& d : dly) std::fill (d.begin(), d.end(), 0.0);
            wp = 0;
            for (auto& v : voices) v = Voice();
            swellOsc = Osc(); swellOn = false; lvlSm = 0.0; eS = 0.0; swFade = 1.0;
            f = s = 0.0; lf = lf2 = 0.0; armed = true; cool = 0; for (auto& p : pend) p = Pend(); nPend = 0; ran = false;
            dNow = -1; dFade = 0; mixS = mix; outS = outG; roomG.snap(); swLin.snap(); stateA = stateT; routeA = route; yDip = thDip = 1.0;
            for (auto& b : roomLp) b.reset(); for (auto& b : hp25) b.reset(); lfeLp.reset(); detHp.reset(); detLp.reset(); bass.reset(); for (auto& b : swapLp) b.reset(); for (auto& b : swapLp2) b.reset();
            duckSm = 0.0; thumpEnv = 0.0; hits = 0; lastStrength = 0.0; lastPitch = 0.0; inPk = outPk = 0.0; limGr = 1.0;
            fireReq = fireStrongReq = fireHardReq = whooshReq = false; autoReq = 0; autoLeft = 0; lastHard = 0.0; lastPeak = 0.0; whooshT = -1.0; whLp = 0.0; vThump = vSwell = 0.0; pitchNow = 0.0;
            lim.reset(); rng.s = 2463534242u ^ (uint32_t) (seedV * 2654435761u); if (rng.s == 0) rng.s = 1;
            detLast = 0.0; std::fill (aDly.begin(), aDly.end(), 0.0f); size.reset (seedV);
        }
        void regenerate (unsigned int) {}
        void setOutput (sk::OutMode, double) {}
        void command (int c) { if (c == cmdFire) fireReq = true; else if (c == cmdFireStrong) fireStrongReq = true; else if (c == cmdWhoosh) whooshReq = true; else if (c == cmdFireHard) fireHardReq = true; else if (c == cmdAutoSens) autoReq = 1; else if (c == cmdAutoStop) autoReq = 2; }
        void setTransport (double, double, bool) {}
        int dryDelay() const { return lookS + (mode >= 1 ? preS : 0) + windS(); }
        int windS() const { return mode != 1 ? windupS : 0; }                 // Wind-up: the sound waits this long, so the wind can rise into a hit it knows is coming
        int getLatencySamples() const { return dryDelay() + lim.latency(); }
        int maxLatencySamples() const { return (int) std::lround (0.005 * sr) + (int) std::lround (0.250 * sr) + (int) std::lround (1.0 * sr) + lim.latency(); }

        void setParams (const float* v)
        {
            if (cached && std::memcmp (v, last, sizeof last) == 0) return;
            const bool firstTime = ! cached;
            const int oldSeed = seedV;
            std::memcpy (last, v, sizeof last); cached = true;
            sens = v[pSens] * 0.01; retrigS = (int) std::lround (v[pRetrig] * 0.001 * sr);
            pitch = v[pPitch]; drop = v[pDrop]; attack = v[pAttack] * 0.001; length = v[pLength] * 0.001;
            mode = std::clamp ((int) (v[pMode] + 0.5f), 0, 2); shape = std::clamp ((int) (v[pShape] + 0.5f), 0, 4);
            weight = (v[pWeight] - 50.0) / 50.0; vel = std::clamp ((int) (v[pVelocity] + 0.5f), 0, 3);
            levelDb = v[pLevel]; roomG.t = sk::dbToLin (-v[pRoom]); mix = v[pMix] * 0.01; outG = sk::dbToLin (v[pOutput]);
            lim.setCeiling (sk::dbToLin (v[pCeiling]));
            lookS = std::max (8, (int) std::lround (v[pLook] * 0.001 * sr)); preS = (int) std::lround (v[pPreroll] * 0.001 * sr);
            snap = v[pSnap] * 0.01; root = (int) (v[pRoot] + 0.5f); scale = std::clamp ((int) (v[pScale] + 0.5f), 0, 4); fine = v[pFine];
            small = v[pSmall] * 0.01; click = v[pClick] * 0.01; air = v[pAir] * 0.01; human = v[pHuman] * 0.01; seedV = (int) v[pSeed];
            align = v[pAlign] > 0.5f; route = std::clamp ((int) (v[pRoute] + 0.5f), 0, 3); lfeSend = v[pLfeSend] <= -59.5f ? 0.0 : sk::dbToLin (v[pLfeSend]);
            listen = std::clamp ((int) (v[pListen] + 0.5f), 0, 2);
            punch = v[pPunch] * 0.01; gateLin = sk::dbToLin (v[pGate]);
            swFloor = v[pSwFloor]; swTop = std::max (swFloor + 6.0, (double) v[pSwTop]);
            lockMul = v[pLock]; pwidth = v[pPWidth] * 0.01; pwmRate = v[pPwmRate]; pwmDepth = v[pPwmDepth] * 0.01; detune = v[pDetune]; spread = v[pSawSpread] * 0.01;
            bass.s1On = v[pS1On] > 0.5f; bass.s1Gain.t = sk::dbToLin (v[pS1Gain]); bass.s1Freq = v[pS1Freq]; bass.s1Follow = v[pS1Mode] > 0.5f; bass.s1Att = v[pS1Att] * 0.001; bass.s1Dec = v[pS1Dec] * 0.001;
            bass.s2On = v[pS2On] > 0.5f; bass.s2Gain.t = sk::dbToLin (v[pS2Gain]) * (v[pS2Inv] > 0.5f ? -1.0 : 1.0); bass.s2Freq = v[pS2Freq]; bass.s2Width = v[pS2Width] * 0.01; bass.s2Smooth = v[pS2Smooth] * 0.01 * 0.2;
            bass.toneAmt.t = v[pToneAmt] * 0.01; bass.tube = v[pToneType] < 0.5f; bass.stabAmt.t = v[pStabAmt] * 0.01; swapAmt.t = v[pSwapAmt] * 0.01; bassSolo = std::clamp ((int) (v[pBassSolo] + 0.5f), 0, 5);
            bass.setBands(); for (auto& b : swapLp) b.highpass (sr, v[pSwapFreq]); for (auto& b : swapLp2) b.highpass (sr, v[pSwapFreq]);
            distance = v[pDistance] * 0.01; swellSet = v[pSwell] * 0.01; hardAmt = v[pHardHit] * 0.01; wetOnly = v[pWetOnly] > 0.5f;
            {
                auto& b = size.set; b.size = v[pSize] * 0.01; b.tail = v[pTail]; b.over = v[pBigOver]; b.slow = v[pSlowLv] * 0.01; b.speed = v[pSlowSpeed]; b.tone = v[pSlowTone]; b.late = v[pLate] * 0.001; b.wide = v[pWide] * 0.01;
                b.rumble = v[pRumbleLv] * 0.01; b.rumbleHz = v[pRumbleHz]; b.uneven = v[pUneven] * 0.01; b.shocks = v[pShockLv] * 0.01; b.many = v[pShockMany] * 0.01; b.ring = v[pRingLv] * 0.01;
                b.wind = v[pWindLv] * 0.01; b.windLo = v[pWindLo]; b.windHi = v[pWindHi]; b.gust = v[pGust] * 0.01; b.fall = v[pWindFall] * 0.001; b.push = v[pPushLv] * 0.01; b.windup = v[pWindup] * 0.001;
                windupS = (int) std::lround (v[pWindup] * 0.001 * sr); held = v[pHeldLv] * 0.01;
            }
            detHp.highpass (sr, v[pHpf]); detLp.lowpass (sr, v[pLpf]);
            for (auto& b : roomLp) { b.lowpass (sr, std::clamp (pitch * 4.0, 150.0, 400.0)); }
            for (auto& b : hp25) { b.highpass (sr, 25.0); }
            lfeLp.lowpass (sr, 120.0);
            fa = 1.0 - std::exp (-1.0 / (0.0003 * sr)); fr = 1.0 - std::exp (-1.0 / (0.008 * sr)); sa = 1.0 - std::exp (-1.0 / (0.020 * sr)); srl = 1.0 - std::exp (-1.0 / (0.120 * sr));
            swLin.t = sk::dbToLin (effLevelDb()); lockDirty = true;
            if (firstTime || ! ran) { mixS = mix; outS = outG; roomG.snap(); swLin.snap(); swapAmt.snap(); bass.snap(); stateA = stateNow(); routeA = route; yDip = thDip = 1.0; dNow = -1; dFade = 0; }
            if (firstTime || seedV != oldSeed) { rng.s = 2463534242u ^ (uint32_t) (seedV * 2654435761u); if (rng.s == 0) rng.s = 1; size.reset (seedV); }
        }

        void fillView (View& v) const
        {
            v.fastDb = (float) (20.0 * std::log10 (f + 1.0e-9)); v.slowDb = (float) (20.0 * std::log10 (s + 1.0e-9));
            v.thrDb = (float) (20.0 * std::log10 (s * thrRatio() + 1.0e-9));
            v.thump = (float) std::min (1.0, vThump); v.swell = (float) std::min (1.0, vSwell); v.duck = (float) duckSm; v.pitchNow = (float) pitchNow;
            v.hits = hits; v.lastStrength = (float) lastStrength; v.lastPitch = (float) lastPitch;
            v.inLevel = (float) std::min (1.0, inPk); v.outLevel = (float) std::min (1.0, outPk); v.whoosh = whooshT < 0.0 ? 0.0f : (float) (whooshT / kWhooshS);
            v.limGr = (float) (-20.0 * std::log10 (std::max (1.0e-3, lim.gainReduction()))); v.slots = slotsUsed;
            v.bassIn = (float) bass.vIn; v.bassS1 = (float) bass.vS1; v.bassS2 = (float) bass.vS2; v.bassF = (float) bass.vF; v.bassGr = (float) bass.vGr;
            v.lastHard = (float) lastHard; v.effPitch = (float) snapPitch (effPitch()); v.effLen = (float) effLength(); v.effDrop = (float) effDrop(); v.effAtt = (float) attack;
            int nv = 0; for (const auto& vo : voices) if (vo.on) ++nv; v.voices = nv;
            v.swellDb = (float) (20.0 * std::log10 (eS + 1.0e-9)); v.swellLvl = (float) lvlSm; v.lastPeakDb = (float) (20.0 * std::log10 (lastPeak + 1.0e-9));
            v.autoProgress = autoLeft > 0 ? (float) (1.0 - (double) autoLeft / autoLen) : -1.0f; v.autoSens = (float) autoResult; v.autoDone = autoDone;
        }

        // the settings as the engine reads them (for the window and the tests)
        double effPitch() const { return pitch * std::pow (2.0, -weight); }
        double effLength() const { return length * std::pow (2.0, weight * 1.2) * (1.0 - 0.4 * distance); }
        double effDrop() const { return drop + weight * 4.0; }
        double effLevelDb() const { return levelDb - 6.0 * distance; }
        // Snap to Key and Fine on a pitch (snap 0..1, fine in cents); the window's graph uses it too
        static double snapHz (double hz, double snap, int root, int scale, double fine)
        {
            double m = 69.0 + 12.0 * std::log2 (hz / 440.0);
            if (snap > 0.0) m += (quantMidi (m, root, scale) - m) * snap;
            m += fine * 0.01;
            return 440.0 * std::pow (2.0, (m - 69.0) / 12.0);
        }

        void processMulti (const double* in, int numIn, double* out)
        {
            ran = true;
            const int n = numIn >= 8 ? 8 : (numIn >= 6 ? 6 : std::max (1, std::min (2, numIn)));
            slotsUsed = n;
            double x[8] = {};
            for (int c = 0; c < n; ++c) x[c] = std::isfinite (in[c]) ? std::clamp (in[c], -kInMax, kInMax) : 0.0;
            // the whoosh test: a rising band of noise added to the front
            if (whooshReq) { whooshReq = false; whooshT = 0.0; }
            if (whooshT >= 0.0)
            {
                const double u = whooshT / kWhooshS, e = u < 0.85 ? std::pow (u / 0.85, 2.4) : std::max (0.0, 1.0 - (u - 0.85) / 0.15);
                const double cf = 1.0 - std::exp (-sk::twoPi * (300.0 + 3200.0 * u) / sr);
                whLp += (rng.bip() - whLp) * cf; const double wv = whLp * e * 1.6 * whGain;
                x[0] += wv; if (n >= 2) x[1] += wv;
                whooshT += 1.0 / sr; if (whooshT >= kWhooshS) whooshT = -1.0;
            }
            double ip = 0.0; for (int c = 0; c < n; ++c) ip = std::max (ip, std::abs (x[c]));
            const double m = n == 1 ? x[0] : 0.5 * (x[0] + x[1]) + (n >= 6 ? 0.5 * x[2] : 0.0);
            // the delayed dry sound
            const int D = std::min (maxDelay - 2, dryDelay());
            if (dNow < 0) dNow = D;
            if (D != dNow && dFade == 0) { for (auto& p : pend) if (p.on) p.left = std::max (1, p.left + D - dNow); dOld = dNow; dNow = D; dFade = fadeN; }   // Look-ahead, Pre-roll or the mode changed: the two delays cross over in 10 ms
            double dry[8] = {};
            for (int c = 0; c < n; ++c) { dly[c][(size_t) wp] = x[c]; int rp = wp - dNow; if (rp < 0) rp += maxDelay + 1; dry[c] = dly[c][(size_t) rp]; }
            if (dFade > 0)
            {
                const double w = (double) dFade / (fadeN + 1); --dFade;
                for (int c = 0; c < n; ++c) { int rp = wp - dOld; if (rp < 0) rp += maxDelay + 1; dry[c] += (dly[c][(size_t) rp] - dry[c]) * w; }
            }
            const int wp0 = wp; if (++wp > maxDelay) wp = 0;
            // the detector
            const double a = detLp.process (detHp.process (m)), aa = std::abs (a);
            f += (aa - f) * (aa > f ? fa : fr); s += (aa - s) * (aa > s ? sa : srl);
            lf += (m - lf) * lfK; lf2 += (lf - lf2) * lfK;                    // about 300 Hz
            if (cool > 0) --cool;
            autoListen();
            if (mode != 1)
            {
                if (armed && cool == 0 && f > s * thrRatio() && f > gateLin)
                {
                    armed = false; cool = retrigS;
                    for (auto& p : pend) if (! p.on) { p = Pend(); p.on = true; p.left = std::max (1, D - leadS); p.win = std::max (1, lookS - leadS); p.pk = f; p.dry = std::abs (m); ++nPend; break; }
                }
                if (! armed && f < s * 1.3) armed = true;
                // hits waiting for the delayed sound. A Pre-roll makes them wait up to a quarter of a second: each reads its own first milliseconds only
                // (as long as it would with no Pre-roll), and the next hits are taken while it waits
                if (nPend > 0) for (auto& p : pend)
                {
                    if (! p.on) continue;
                    if (p.age < p.win) { p.pk = std::max (p.pk, f); p.lf += lf2; }
                    if (p.age < p.win + followN) p.dry = std::max (p.dry, std::abs (m));
                    ++p.age;
                    if (--p.left <= 0) { startVoice (p.pk, p.lf, -1.0, p.dry, std::max (0, p.win + followN - p.age)); p.on = false; --nPend; }
                }
            }
            else { if (nPend > 0) { for (auto& p : pend) p.on = false; nPend = 0; } if (! armed && f < s * 1.3) armed = true; }
            firing = true;
            if (fireReq) { fireReq = false; startVoice (0.5, 1.0, -1.0, 0.5); }          // a typical hit (-6 dB, as in 1.0)
            if (fireStrongReq) { fireStrongReq = false; startVoice (1.0, 1.0, -1.0, 1.0); }
            if (fireHardReq) { fireHardReq = false; startVoice (1.0, 1.0, 1.0, 1.0); }
            firing = false;
            const double am = std::abs (m);
            // the thump voices
            double tl = 0.0, tc = 0.0, tr = 0.0, envSum = 0.0, pn = 0.0, duckT = 0.0;
            for (auto& v : voices)
            {
                if (! v.on) continue;
                const double t = v.age / sr, pkick = v.punch > 0.0 ? std::exp (-t / 0.011) : 0.0;
                const double semis = v.drop * std::exp (-t / v.dropT) + 24.0 * v.punch * pkick, fr2 = v.f0 * std::pow (2.0, semis / 12.0);
                if (v.punch > 0.0 && ((int) v.age & 31) == 0) v.osc.setLock (sr, std::clamp (lockMul * fr2, v.lockBase, 1600.0));   // the lock follows the punch up, then rests where it always was
                if (v.pkLeft > 0) { --v.pkLeft; if (am > v.pk) { v.pk = am; v.amp = v.ampSign * ampFor (v.pk, v.ampK); } }      // the level follows the hit's own peak
                v.ampS += (v.amp - v.ampS) * ampA;
                const double ramp = t < v.att ? 0.5 - 0.5 * std::cos (3.141592653589793 * t / v.att) : 1.0;
                const double te = std::max (0.0, t - v.att), dec = std::exp (-6.907755 * te / v.len);
                double e = ramp * dec * v.ampS * (1.0 + 0.3 * v.punch * pkick);
                if (v.dying > 0) { e *= (double) v.dying / dyingS; if (--v.dying == 0) { v.on = false; continue; } }
                double l, c, r;
                v.osc.process (shape, fr2, sr, pwidth, pwmDepth, pwmRate, detune, spread, small, l, c, r);
                if (v.sat > 0.0) { const double k = v.sat; auto sf = [k] (double x) { return (1.0 - k) * x + k * std::tanh (2.4 * x) * 1.0166; }; l = sf (l); c = sf (c); r = sf (r); }   // a hard hit: a saturated edge
                double cl = 0.0;
                if (sr > 48000.0)
                {
                    if (v.clickAmp != 0.0 || v.airAmp > 0.0)
                    {
                        for (; v.nPh >= 1.0; v.nPh -= 1.0)
                        {
                            if (v.clickAmp != 0.0 && t < 0.004) { const double nz = rng.bip(); v.c0 = v.c1; v.c1 = (nz - v.prevN) * 0.5; v.prevN = nz; }
                            if (v.airAmp > 0.0) { v.a0 = v.airS; v.airS += (rng.bip() - v.airS) * 0.12; }
                        }
                        if (t < 0.004) cl = (v.c0 + (v.c1 - v.c0) * v.nPh) * std::exp (-t / 0.0007) * v.clickAmp;
                        if (v.airAmp > 0.0) cl += (v.a0 + (v.airS - v.a0) * v.nPh) * std::exp (-6.907755 * t / (v.len * 0.7)) * v.airAmp;
                        v.nPh += nStep;
                    }
                }
                else if (v.clickAmp != 0.0 && t < 0.004) { const double nz = rng.bip(); cl = (nz - v.prevN) * 0.5 * std::exp (-t / 0.0007) * v.clickAmp; v.prevN = nz; }
                if (sr <= 48000.0 && v.airAmp > 0.0) { v.airS += (rng.bip() - v.airS) * 0.12; cl += v.airS * std::exp (-6.907755 * t / (v.len * 0.7)) * v.airAmp; }
                cl *= std::abs (v.ampS) * 1.41421356;                   // 1.15.0: Click and Air are as loud as the hit, the Velocity and the Level say (as they were for a hit of -6 dB at Level 0)
                tl += l * e; tc += c * e + cl; tr += r * e;
                envSum += e < 0.0 ? -e : e; pn = std::max (pn, fr2);
                duckT = std::max (duckT, ramp * std::clamp (1.6 * (1.0 - te / v.len), 0.0, 1.0) * std::min (1.0, std::abs (v.amp) * 12.0));
                v.env = e; v.age += 1.0;
                if (te > v.len * 1.05) v.on = false;
            }
            // the swell
            swLin.tick (glideK);
            const bool swells = mode >= 1;
            if (! swells) { swFade -= 1.0 / (0.005 * sr); if (swFade <= 0.0 || ! swellOn) { swellOn = false; lvlSm = 0.0; eS = 0.0; swFade = 1.0; } }   // leaving a whoosh mode: the tone goes in 5 ms, and starts from nothing next time
            else if (swFade < 1.0) swFade = std::min (1.0, swFade + 1.0 / (0.005 * sr));
            double blowNow = 0.0;
            aDly[(size_t) wp0] = (float) std::abs (a); const int wpA = wp0;
            if (swells)
            {
                double aE = std::abs (a);
                if (windS() > 0) { int rp = wpA - windS(); if (rp < 0) rp += maxDelay + 1; aE = aDly[(size_t) rp]; }     // the swell keeps to the sound, not to the Wind-up
                eS += (aE - eS) * (aE > eS ? eUp : eDn);
                const double lvDb = 20.0 * std::log10 (eS + 1.0e-9);
                // 1.13.0: a Swell value is a ceiling for the whoosh, not a tone of its own: it only sounds while the input is above the floor
                const double present = std::clamp ((lvDb - swFloor) / 6.0, 0.0, 1.0);
                double target = swellSet > 0.0 ? swellSet * present : std::pow (std::clamp ((lvDb - swFloor) / (swTop - swFloor), 0.0, 1.0), 1.2);
                blowNow = std::pow (std::clamp ((lvDb - swFloor) / (swTop - swFloor), 0.0, 1.0), 1.1); if (swellSet > 0.0) blowNow = swellSet * present;
                const double att = std::max (0.005, attack), len = std::max (0.02, effLength());
                lvlSm += (target - lvlSm) * (target > lvlSm ? 1.0 - std::exp (-1.0 / (att * sr)) : 1.0 - std::exp (-1.0 / (len * sr)));
            }
            {
                if (lvlSm > 1.0e-4)
                {
                    if (lockDirty) { lockDirty = false; swLockT = lockFor (effPitch(), std::max (0.0, effDrop())); }
                    if (swellOn && swLock != swLockT && ++swLockN >= 16)       // Weight, Pitch or the Lock moved while it sounds: the filter follows in about 5 ms
                    { swLockN = 0; swLock += (swLockT - swLock) * swLockK; if (std::abs (swLockT - swLock) < 0.05) swLock = swLockT; swellOsc.setLock (sr, swLock); }
                    if (! swellOn) { swellOn = true; swLock = swLockT; swellOsc.start (nullptr, sr, swLock); static const double ph[7] = { 0.1, 0.23, 0.37, 0.0, 0.52, 0.68, 0.84 }; for (int i = 0; i < 7; ++i) swellOsc.sp[i] = ph[i]; }
                    const double semis = effDrop() * (1.0 - lvlSm), fs = snapPitch (effPitch()) * std::pow (2.0, semis / 12.0);
                    double l, c, r; swellOsc.process (shape, fs, sr, pwidth, pwmDepth, pwmRate, detune, spread, small, l, c, r);
                    const double g = std::pow (lvlSm, 1.5) * 0.5 * swLin.v * swFade * held;   // 1.7.0: Level 0 dB here is the old -6 dB
                    tl += l * g; tc += c * g; tr += r * g; envSum += g; pn = std::max (pn, fs); vSwell = lvlSm;
                    duckT = std::max (duckT, lvlSm * std::min (1.0, 0.5 * swLin.v * 4.0) * swFade);
                }
                else { swellOn = false; vSwell = 0.0; }
            }
            // Size: the big layers, from the sound as it is heard now
            {
                double wu = 0.0;
                if (nPend > 0 && windS() > 0) for (const auto& p : pend) if (p.on && p.left < windS()) wu = std::max (wu, std::pow (1.0 - (double) p.left / windS(), 1.9) * std::min (1.0, 2.9 * std::min (1.0, p.dry) * swLin.v) * (20.0 * std::log10 (p.dry + 1.0e-9) > size.set.over ? 1.0 : 0.0));
                const double cc = n >= 6 ? 0.7071 * dry[2] : 0.0, dl = n == 1 ? dry[0] : dry[0] + cc + (n >= 6 ? 0.5 * (dry[4] + (n == 8 ? dry[6] : 0.0)) : 0.0), dr = n == 1 ? dry[0] : dry[1] + cc + (n >= 6 ? 0.5 * (dry[5] + (n == 8 ? dry[7] : 0.0)) : 0.0);
                size.process (dl, dr, am, blowNow, wu, swLin.v, tl, tr);
                if (size.level > 1.0e-5) envSum += size.level;
            }
            tl = hp25[0].process (tl); tc = hp25[1].process (tc); tr = hp25[2].process (tr);
            // Bass (1.13.0): Sub 1, Sub 2, Tone, Stabilise from the delayed dry sound's lows; Swap takes those lows out of the dry sound below
            swapAmt.tick (glideK); const double swp = swapAmt.v;
            stateT = stateNow();
            if (stateT != stateA) { yDip -= dipStep; if (yDip <= 0.0) { yDip = 0.0; stateA = stateT; } } else if (yDip < 1.0) yDip = std::min (1.0, yDip + dipStep);      // Listen, Wet Only, Solo: down and up in 3 ms each, no click
            if (route != routeA) { thDip -= dipStep; if (thDip <= 0.0) { thDip = 0.0; routeA = route; } } else if (thDip < 1.0) thDip = std::min (1.0, thDip + dipStep);
            const bool soloing = stateA > 10; const int solo = stateA - 10;
            if (soloing) { tl = tr = tc = 0.0; envSum = 0.0; }
            if (bass.any() || swp > 0.0)
            {
                const double dm = n == 1 ? dry[0] : 0.5 * (dry[0] + dry[1]) + (n >= 6 ? 0.5 * dry[2] : 0.0);
                const auto bo = bass.process (dm, 1.0 - swp);
                double add = bo.sum();
                if (soloing) add = solo == 1 ? bo.s1 : solo == 2 ? bo.s2 : solo == 3 ? bo.tone : solo == 4 ? bo.stab : bo.sum();
                tc += add;
            }
            // Make Room: the dry sound's lows go down while a thump plays
            mixS += (mix - mixS) * glideK; outS += (outG - outS) * glideK; roomG.tick (glideK);   // 1.13.3: Mix and Output glide (about 10 ms), no click when automated
            const double dt = duckT;
            duckSm += (dt - duckSm) * (dt > duckSm ? duckUp : duckDn);
            const double gRoom = 1.0 - duckSm * std::min (1.0, mixS) * (1.0 - roomG.v);   // 1.7.0: no thump (Mix 0), no duck
            double y[8] = {};
            for (int c = 0; c < n; ++c)
            {
                const double lo = roomLp[c].process (dry[c]);
                y[c] = dry[c] - lo * (1.0 - gRoom);
                if (swp > 0.0 && ! (n >= 6 && c == 3)) y[c] += (swapLp2[(size_t) c].process (swapLp[(size_t) c].process (dry[c])) - dry[c]) * swp;    // a 24 dB high-pass, blended in
            }
            // route the thump
            double th[8] = {};
            const double lfe = lfeLp.process (tc + 0.5 * (tl + tr)) * lfeSend;
            const bool surround = n >= 6;
            if (n == 1) th[0] = (tl + tc + tr) * 0.5;
            else if (routeA == 3 && surround) th[3] = lfe * 1.4;
            else if (routeA == 1 && surround) th[2] = tl + tc + tr;
            else
            {
                th[0] = tl + 0.7071 * tc; th[1] = tr + 0.7071 * tc;
                if (surround) th[3] = lfe;
                if (surround && routeA == 2)
                {
                    th[4] = 0.5 * th[0]; th[5] = 0.5 * th[1];
                    if (n == 8) { th[6] = 0.35 * th[0]; th[7] = 0.35 * th[1]; }
                }
            }
            if (thDip < 1.0) for (int c = 0; c < n; ++c) th[c] *= thDip;
            const int lis = soloing ? 1 : stateA;                  // WET ONLY: the thump alone, as Listen > Thump Only
            for (int c = 0; c < n; ++c) y[c] = lis == 1 ? th[c] * (soloing ? 1.0 : mixS) : y[c] + th[c] * mixS;
            if (lis == 2) { for (int c = 0; c < n; ++c) y[c] = c < 2 ? a * 4.0 : 0.0; }
            for (int c = 0; c < n; ++c) y[c] *= outS * yDip;
            lim.process (y, n);
            double op = 0.0;
            for (int k = 0; k < 8; ++k) { out[k] = k < n && std::isfinite (y[k]) ? y[k] : 0.0; op = std::max (op, std::abs (out[k])); }
            inPk = std::max (inPk * pkFall, ip); outPk = std::max (outPk * pkFall, op);
            vThump = envSum; pitchNow = pn;
        }
        void process (double inL, double inR, double* out) { const double i2[2] = { inL, inR }; processMulti (i2, 2, out); }

    private:
        static constexpr double kWhooshS = 2.0;
        static constexpr double kInMax = 1000.0;       // +60 dBFS: a wild input sample is held here, or the detector would hear nothing for many seconds
        double at48 (double k) const { return sr == 48000.0 ? k : 1.0 - std::pow (1.0 - k, 48000.0 / sr); }   // a one-pole step tuned at 48 kHz, for this rate

        // a hit the detector took, waiting for its place in the delayed sound
        struct Pend { bool on = false; int left = 0, age = 0, win = 1; double pk = 0.0, dry = 0.0, lf = 0.0; };
        std::array<Pend, 160> pend;                    // the longest wait (Pre-roll and Wind-up) over the shortest Retrigger is 126
        // what is heard: 0 all, 1 the thump alone, 2 the detector, 11 to 15 one of the Bass parts
        int stateNow() const { return bassSolo > 0 && (bass.any() || swapAmt.on()) ? 10 + bassSolo : (wetOnly && listen == 0) ? 1 : listen; }

        // Auto Sensitivity: for up to 8 s, the highest fast / slow ratio of the detector in every 40 ms (while there is sound); then the threshold is set
        // between the usual ratio (the median: the sound between hits) and the third-highest (the hits), 45 % of the way up, so the hits clear it and
        // the rest does not. Fewer than three windows well above the median: nothing is changed (autoSens -1).
        void autoListen()
        {
            if (autoReq == 1 && autoLeft == 0) { autoReq = 0; autoLen = (int) std::lround (8.0 * sr); autoLeft = autoLen; autoWin = 0; autoMax = 0.0; autoN = 0; }
            if (autoLeft <= 0) { autoReq = 0; return; }
            if (f > 0.003) autoMax = std::max (autoMax, f / (s + 1.0e-9));
            if (++autoWin >= (int) (0.04 * sr)) { if (autoMax > 0.0 && autoN < (int) autoWins.size()) autoWins[(size_t) autoN++] = 20.0 * std::log10 (autoMax); autoWin = 0; autoMax = 0.0; }
            if (autoReq == 2 || --autoLeft == 0) { autoReq = 0; autoLeft = 0; autoFinish(); }
        }
        void autoFinish()
        {
            autoResult = -1.0; ++autoDone;
            if (autoN < 8) return;
            std::array<double, 256> w {}; std::copy (autoWins.begin(), autoWins.begin() + autoN, w.begin());
            std::sort (w.begin(), w.begin() + autoN);
            const double med = w[(size_t) (autoN / 2)], top = w[(size_t) (autoN - 3)];
            if (top - med < 4.0) return;
            const double thr = std::clamp (med + 0.45 * (top - med), 3.0, 18.0);
            autoResult = std::clamp ((18.0 - thr) / 0.15, 0.0, 100.0);
        }
        double thrRatio() const { return sk::dbToLin (18.0 - 0.15 * (sens * 100.0)); }
        double lockFor (double f0, double dropSemis) const { return std::clamp (lockMul * f0 * std::pow (2.0, dropSemis / 12.0), 60.0, 400.0); }

        static double quantMidi (double m, int root, int scale)
        {
            static const int sc[5][12] = { { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 }, { 0, 2, 4, 5, 7, 9, 11, -1 }, { 0, 2, 3, 5, 7, 8, 10, -1 }, { 0, 3, 5, 7, 10, -1 }, { 0, 7, -1 } };
            const double base = std::floor ((m - root) / 12.0) * 12.0 + root; double best = m, bd = 1.0e9;
            for (int j = -1; j <= 1; ++j) for (int k = 0; k < 12 && sc[scale][k] >= 0; ++k) { const double c = base + sc[scale][k] + 12.0 * j, d = std::abs (c - m); if (d < bd) { bd = d; best = c; } }
            return best;
        }
        double snapPitch (double hz) const { return snapHz (hz, snap, root, scale, fine); }

        // 1.7.0: the thump's peak against the hit's peak. Level 0 dB: a thump as loud as the hit (Linear); Soft lifts quiet hits, Hard favours loud ones, Fixed is
        // the same every time (as loud as a -6 dBFS hit).
        static double ampFor (double peak, double k) { const double ref = 0.5; return 1.4142 * ref * std::pow (std::clamp (peak, 1.0e-4, 2.0) / ref, k); }   // x 1.41: the thump is panned centre (-3 dB a side)
        double velK() const { return vel == 0 ? 0.6 : (vel == 1 ? 1.0 : (vel == 2 ? 1.6 : 0.0)); }

        void startVoice (double strength, double lfSign, double hardForce, double peak, int follow = 0)
        {
            const double sDb = 20.0 * std::log10 (strength + 1.0e-9), s01 = std::clamp ((sDb + 50.0) / 50.0, 0.0, 1.0);
            int ix = -1, oldest = -1; double oldAge = -1.0; int live = 0;
            for (int i = 0; i < kVoices; ++i) { if (voices[(size_t) i].on && voices[(size_t) i].dying == 0) { ++live; if (voices[(size_t) i].age > oldAge) { oldAge = voices[(size_t) i].age; oldest = i; } } }
            if (live >= kLive && oldest >= 0) voices[(size_t) oldest].dying = (int) dyingS;
            for (int i = 0; i < kVoices; ++i) if (! voices[(size_t) i].on) { ix = i; break; }
            if (ix < 0) return;
            Voice& v = voices[(size_t) ix]; v = Voice(); v.on = true;
            const double hu = human, hs = rng.bip() * 3.0 * hu, hl = rng.bip() * 3.0 * hu;
            const double hard = hardForce >= 0.0 ? hardForce : hardAmt * s01 * s01 * s01;           // Hard Hits: the harder the hit, the lower, the deeper and the more saturated
            const double base = effPitch() * std::pow (2.0, (hs - 3.0 * hard) / 12.0);
            v.sat = hard; lastHard = hard;
            v.f0 = snapPitch (base); v.drop = effDrop() + 5.0 * hard; v.att = std::max (0.001, attack); v.len = std::max (0.02, effLength());
            v.dropT = std::max (v.len / 5.0, v.drop < 0.0 ? v.att * 0.5 : 0.0);
            v.ampK = velK(); v.ampSign = sk::dbToLin (effLevelDb() + hl) * (align && lfSign < 0.0 ? -1.0 : 1.0);
            v.pk = peak; v.pkLeft = follow; v.amp = v.ampSign * ampFor (v.pk, v.ampK); v.ampS = v.amp; v.punch = punch;
            v.clickAmp = click * (1.0 - distance) * 0.5 * (align && lfSign < 0.0 ? -1.0 : 1.0); v.airAmp = air * (1.0 - distance) * 0.5;
            double ph[7]; for (auto& p : ph) p = rng.uni();
            v.lockBase = std::clamp (lockMul * (1.0 - 0.35 * distance) * v.f0 * std::pow (2.0, std::max (0.0, v.drop) / 12.0), 60.0, 400.0);
            v.osc.start (ph, sr, v.punch > 0.0 ? std::clamp (lockMul * v.f0 * std::pow (2.0, (v.drop + 24.0 * v.punch) / 12.0), v.lockBase, 1600.0) : v.lockBase);
            size.hit (! firing, peak, sk::dbToLin (effLevelDb() + hl), v.ampK, follow, snapPitch (effPitch() * std::pow (2.0, -size.set.size)));
            ++hits; lastStrength = s01; lastPitch = v.f0; lastPeak = peak;
        }

        double sr = 48000.0, ampA = 0.01, punch = 0.0, gateLin = 0.003, swFloor = -54.0, swTop = -6.0, lastPeak = 0.0;
        bool cached = false; float last[kNumParams] = {};
        int slotsUsed = 2, maxDelay = 0, wp = 0;
        std::array<std::vector<double>, 8> dly;
        sk::Limiter lim;
        std::array<Voice, kVoices> voices;
        int autoReq = 0, autoLen = 1, autoLeft = 0, autoWin = 0, autoN = 0; double autoMax = 0.0, autoResult = -1.0; unsigned int autoDone = 0;
        std::array<double, 256> autoWins {};
        Osc swellOsc; bool swellOn = false; double lvlSm = 0.0, eS = 0.0;
        sk::Rng rng;
        big::Engine size; std::vector<float> aDly; int windupS = 0; double held = 1.0; bool firing = false;
        Bass bass; std::array<sk::Biquad, 8> swapLp, swapLp2; Glide swapAmt { 0.0 }; int bassSolo = 0;
        Glide roomG { 1.0 }, swLin { 1.0 };            // Make Room and the whoosh's Level, without steps
        int leadS = 12, followN = 720, fadeN = 480, dNow = -1, dOld = 0, dFade = 0, stateA = 0, stateT = 0, routeA = 0; bool lockDirty = false;
        double dyingS = 150.0, dipStep = 1.0 / 144.0, yDip = 1.0, thDip = 1.0, lfK = 0.06, duckUp = 0.012, duckDn = 0.0006, glideK = 0.002, pkFall = 0.9997, whGain = 1.0, eUp = 0.005, eDn = 0.0005, swFade = 1.0, swLock = 220.0, swLockT = 220.0, swLockK = 0.065;  int swLockN = 0, nPend = 0; bool ran = false; double nStep = 1.0;
        sk::Biquad detHp, detLp, lfeLp; std::array<sk::Biquad, 8> roomLp; std::array<sk::Biquad, 3> hp25;
        double f = 0.0, s = 0.0, lf = 0.0, lf2 = 0.0, fa = 0.01, fr = 0.001, sa = 0.001, srl = 0.0002;
        bool armed = true, fireReq = false, fireStrongReq = false, whooshReq = false; int cool = 0;
        double duckSm = 0.0, thumpEnv = 0.0, inPk = 0.0, outPk = 0.0, limGr = 1.0, vThump = 0.0, vSwell = 0.0, pitchNow = 0.0, whooshT = -1.0, whLp = 0.0, detLast = 0.0;
        unsigned int hits = 0; double lastStrength = 0.0, lastPitch = 0.0, lastHard = 0.0, hardAmt = 0.0; bool wetOnly = false, fireHardReq = false;
        // settings
        double sens = 0.55, pitch = 55.0, drop = 7.0, attack = 0.001, length = 0.22, weight = 0.0, levelDb = 0.0, mix = 1.0, outG = 1.0, mixS = 1.0, outS = 1.0;
        int retrigS = 2880, mode = 0, shape = 0, vel = 1, lookS = 144, preS = 0, root = 0, scale = 0, seedV = 1, route = 0, listen = 0;
        double snap = 0.0, fine = 0.0, small = 0.0, click = 0.0, air = 0.0, human = 0.0, lfeSend = 0.5, lockMul = 4.0, pwidth = 0.5, pwmRate = 1.0, pwmDepth = 0.0;
        double detune = 25.0, spread = 0.6, distance = 0.0, swellSet = 0.0; bool align = true;
    };
}
