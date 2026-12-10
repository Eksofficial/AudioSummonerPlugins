#pragma once

// Corruption DSP: any sound, from clean to cursed, in five stages (plain C++).
//
// One dial (Corruption, 0..100) walks a sound through five stages. Stage k is
// at its fullest when the dial is at k/5; before and after it fades in and
// out, and stays a little (35%) once passed, so the sound gets worse, never
// back to better:
//   1 Wither   tape wow, a sagging pitch, the highs dying
//   2 Whisper  a noise vocoder: a ghost voice made of the sound's own spectrum
//   3 Rot      bit and sample decay, dropouts, a crackle that needs sound
//   4 Hunger   something vast answers from below: a many-throated growl two octaves down, a speaking throat, a black room
//   5 Void     the eclipse gates the sound, a backwards swell, a vast cavern
// Each stage has its own strength; Clean Bleed keeps some of the clean sound.
//
// It runs live on whatever comes in, and it plays a stored sound (ARM INPUT or
// a dropped file) through the same chain for auditioning and for rendering the
// stages as files. No allocation in process().

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkCapture.h"
#include "SkDelta.h"
#include "CorruptionParams.h"
#include <array>
#include <cmath>

namespace cor
{
    struct Sm
    {
        double v = 0.0;
        inline double step (double t, double k) { v += (t - v) * k; return v; }
    };

    class Dsp
    {
    public:
        static constexpr int SLOTS = 1;
        static constexpr double kMaxSeconds = 10.0;
        static constexpr int kBands = 8;

        struct View
        {
            float level = 0.0f, in = 0.0f, s = 0.0f, bleed = 0.0f;
            std::array<float, kStages> w {}, act {};
            bool playing = false, armed = false, recording = false, hasSound = false, voiced = false;
            int captures = 0, memVersion = 0;
            float recProgress = 0.0f, seconds = 0.0f, f0 = 0.0f, hit = 0.0f;
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            cap = (int) (kMaxSeconds * sr);
            mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
            mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            capture.prepare (sr, 6.0);
            yin.prepare (sr);
            limiter.prepareBassSafe (sr);
            delta.prepare (sr);
            spatial.prepare (sr);
            spatial.place (panL, -0.4, 0.0, 1.0, 0.0);
            spatial.place (panR, 0.4, 0.0, 0.0, 1.0);
            hungerRev.prepare (sr, 2.0, 70001u);
            hungerRev.set (1.3, 3.2, 2300.0, 1.2);
            voidRev.prepare (sr, 2.5, 90019u);
            voidRev.set (2.2, 6.0, 2600.0, 1.5);

            for (auto& r : witherRing) r.init ((int) (sr * 0.06));
            for (auto& r : dryRing) r.init ((int) (sr * 0.2));
            for (auto& r : ghostRing) r.init ((int) (sr * 0.25));
            revRing.init ((int) (sr * 1.5));
            for (auto& s : witherSh) s.setWindow (0.05 * sr);
            for (auto& s : ghostSh) s.setWindow (0.05 * sr);
            ghostSh[0].setCents (-1200.0); ghostSh[1].setCents (-1186.0);
            for (auto& s : deepSh) s.setWindow (0.07 * sr);
            deepSh[0].setCents (-2400.0); deepSh[1].setCents (-2377.0);
            for (auto& s : choirSh) s.setWindow (0.04 * sr);
            choirSh[0].setCents (-1900.0); choirSh[1].setCents (-1822.0);
            for (auto& b : coreDark) b.lowpass (sr, 1300.0, 0.6);
            hungerRev.set (1.9, 5.5, 1500.0, 1.4);

            static const double centres[kBands] = { 200, 320, 500, 800, 1250, 2000, 3200, 5000 };
            for (int b = 0; b < kBands; ++b)
            {
                anBp[(size_t) b].bandpass (sr, centres[b], 3.5);
                for (int c = 0; c < 2; ++c) carBp[(size_t) c][(size_t) b].bandpass (sr, centres[b] * (c ? 1.03 : 0.97), 3.5);
                bandEnv[(size_t) b].set (sr, 0.003, 0.03);
            }
            envFast.set (sr, 0.001, 0.03);
            envSlow.set (sr, 0.02, 0.25);
            envIn.set (sr, 0.005, 0.2);
            envOut.set (sr, 0.01, 0.15);
            envMeld.set (sr, 0.03, 0.5);
            witherLp[0].lowpass (sr, 12000.0, 0.7); witherLp[1] = witherLp[0];
            ghostLp[0].lowpass (sr, 2400.0, 0.7); ghostLp[1] = ghostLp[0];
            revLp[0].lowpass (sr, 3600.0, 0.7); revLp[1] = revLp[0];
            crackRes.set (sr, 3800.0, 0.005, 1.0);
            dcC = sk::lpCoef (15.0, sr);
            reset();
        }

        void reset()
        {
            for (auto& r : witherRing) r.clear();
            for (auto& r : dryRing) r.clear();
            for (auto& r : ghostRing) r.clear();
            revRing.clear();
            for (auto& b : anBp) b.reset();
            for (auto& c : carBp) for (auto& b : c) b.reset();
            for (auto& b : witherLp) b.reset();
            for (auto& b : ghostLp) b.reset();
            for (auto& s : deepSh) s.phi = 0.0;
            for (auto& s : choirSh) s.phi = 0.33;
            for (auto& c : throat) for (auto& b : c) b.reset();
            for (auto& b : coreDark) b.reset();
            growlPh = 0.0; growlPh2 = 0.3; breathPh = 0.0; throatPh = 0.0; throatTick = 0;
            for (auto& b : revLp) b.reset();
            crackRes.reset();
            hungerRev.reset(); voidRev.reset(); limiter.reset(); delta.reset(); yin.reset();
            capture.reset();
            for (auto& e : bandEnv) e.v = 0.0;
            envFast.v = envSlow.v = envIn.v = envOut.v = envMeld.v = 0.0;
            playing = false; playPos = 0; tailQuiet = 0; sinceEnd = 0;
            wowPh = sagPh = 0.0; crushPh = 0.0; crushL = crushR = 0.0;
            dropLeft = 0; dropNext = (int) (sr * 1.5); dropG = 1.0;
            gatePh = 0.3; gateG = 1.0; revPh = 0.0;
            dcS.fill (0.0); ctl = 0; outLvl = 0.0; hitPulse = 0.0; holdoff = 0;
            wS.fill (0.0);
            for (auto& a : actNow) a = 0.0;
            snap = true;
        }

        int getLatencySamples() const { return limiter.latency(); }

        void setOutput (sk::OutMode m, double lfe)
        {
            spatial.setLfe (lfe);
            if (m != spatial.mode()) spatial.setMode (m);
        }

        void regenerate (unsigned int seed) { rng.seed (seed); }

        void command (int c)
        {
            if (c == cmdPlay) startPlay();
            else if (c == cmdStop) playing = false;
            else if (c == cmdArm) capture.toggle();
        }

        // ---- your sound (saved with the session) ----
        int memSlots() const { return SLOTS; }
        int memSlotCap() const { return cap; }
        std::vector<float>& memAudio() { return mAudio; }
        std::vector<float>& memMeta() { return mMeta; }
        void setCaptureAllowed (bool b) { captureAllowed = b; }
        void memorySwapped()
        {
            if ((int) mAudio.size() < SLOTS * cap || (int) mMeta.size() < SLOTS * 3)
            {
                mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
                mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            }
            playing = false;
            ++memVersion;
        }

        // For offline renders: the stored sound has played and its tail has died away.
        bool finished() const { return ! playing && (tailQuiet > (int) (0.5 * sr) || sinceEnd > (int) (9.0 * sr)); }

        void setParams (const float* v)
        {
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = v[i];
            delta.set (v[pDelta] > 0.5f);
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            if (--ctl <= 0) { ctl = kCtl; control(); }

            // ARM INPUT: the next thing you play on the track becomes your sound
            const double liveMono = 0.5 * (inL + inR);
            if ((capture.armed || capture.recording) && capture.process (liveMono, captureAllowed, mAudio.data(), mMeta.data(), cap))
            {
                ++memVersion;
                startPlay();
            }

            // the stored sound, when it is playing
            double pl = 0.0;
            if (playing)
            {
                const int len = std::min (cap, (int) mMeta[0]);
                if (playPos < len) pl = mAudio[(size_t) playPos++];
                else { playing = false; sinceEnd = 0; tailQuiet = 0; }
            }
            double xl = inL + pl, xr = inR + pl;
            const double mono = 0.5 * (xl + xr);

            dryRing[0].push (xl); dryRing[1].push (xr);
            revRing.push (mono);
            yin.push (mono);
            const double fe = envFast.process (mono), se = envSlow.process (mono);
            const double eIn = envIn.process (mono);
            if (holdoff > 0) --holdoff;
            if (holdoff == 0 && fe > se * 2.0 && fe > 0.02) { hitPulse = 1.0; holdoff = (int) (0.08 * sr); }
            hitPulse *= 0.9993;

            // stage weights, smoothed
            for (int k = 0; k < kStages; ++k) wS[(size_t) k] += (wT[(size_t) k] - wS[(size_t) k]) * 0.004;
            bleedS += (bleedT - bleedS) * 0.004;
            gainS += (gainT - gainS) * 0.004;

            // ---- 1 Wither ----
            double ml = xl, mr = xr;
            double refL = xl, refR = xr;   // the clean sound, delayed as far as Wither delays it (so blending the two never combs)
            const double w1 = wS[0];
            if (w1 > 0.003)
            {
                wowPh += 1.0 / sr; sagPh += 1.0 / sr;
                const double wow = 0.0011 * sr * (0.6 * std::sin (sk::twoPi * 0.45 * wowPh) + 0.2 * std::sin (sk::twoPi * 5.4 * wowPh) + 0.25 * std::sin (sk::twoPi * 0.13 * wowPh + 1.1));
                const double d = w1 * (0.004 * sr + wow);
                witherRing[0].push (xl); witherRing[1].push (xr);
                double wl = witherRing[0].read (std::max (1.0, d)), wr = witherRing[1].read (std::max (1.0, d * 0.94));
                refL = wl; refR = wr;
                const double cents = -(25.0 + 55.0 * w1) * (0.65 + 0.35 * std::sin (sk::twoPi * 0.21 * sagPh));
                witherSh[0].setCents (cents); witherSh[1].setCents (cents * 0.9);
                const double sl = witherSh[0].process (witherRing[0], 1.0), sr2 = witherSh[1].process (witherRing[1], 1.0);
                wl = wl * 0.45 + sl * 0.55; wr = wr * 0.45 + sr2 * 0.55;
                wl = witherLp[0].process (wl); wr = witherLp[1].process (wr);
                wl = sk::sat (wl * (1.0 + 0.6 * w1)); wr = sk::sat (wr * (1.0 + 0.6 * w1));
                ml = refL + (wl - refL) * std::min (1.0, w1); mr = refR + (wr - refR) * std::min (1.0, w1);
            }
            else { witherRing[0].push (xl); witherRing[1].push (xr); }

            // ---- 3 Rot ----
            const double w3 = wS[2];
            double crack = 0.0;
            if (w3 > 0.003)
            {
                const double bits = 14.0 - 9.0 * w3, q = std::pow (2.0, bits - 1.0);
                const double step = 1.0 + 6.0 * w3 * w3;
                crushPh += 1.0;
                if (crushPh >= step) { crushPh -= step; crushL = std::floor (ml * q + 0.5) / q; crushR = std::floor (mr * q + 0.5) / q; }
                double rl = crushL, rr = crushR;
                if (--dropNext <= 0)
                {
                    dropLeft = (int) (rng.range (0.004, 0.05) * sr);
                    dropNext = (int) (-std::log (std::max (1.0e-4, rng.uni())) / (0.4 + 5.0 * w3) * sr);
                }
                if (dropLeft > 0) --dropLeft;
                dropG += ((dropLeft > 0 ? 0.12 : 1.0) - dropG) * 0.005;   // 1.14: a softer edge (was 0.02, a click)
                rl *= dropG; rr *= dropG;
                // 1.14: fewer ticks (28 a second at most, was 55), and each one follows the sound's level instead of a fixed 0.2
                if (rng.uni() < w3 * std::min (1.0, eIn * 9.0) * 28.0 / sr) crackRes.y1 += rng.bip() * std::min (0.08, 0.35 * eIn);
                crack = crackRes.process (0.0) * 1.0;
                ml = ml + (rl - ml) * std::min (1.0, w3) + crack;
                mr = mr + (rr - mr) * std::min (1.0, w3) + crack;
                actNow[2] = std::max (actNow[2] * 0.9996, std::abs (crack) * 4.0 + (1.0 - dropG));
            }

            // clean bleed: the sound is never gone
            double coreL = refL * bleedS + ml * (1.0 - bleedS);
            double coreR = refR * bleedS + mr * (1.0 - bleedS);

            // ---- 5 Void: the eclipse gate ----
            const double w5 = wS[4];
            if (w5 > 0.003)
            {
                gatePh += (0.17 + 0.4 * (0.5 + 0.5 * std::sin (sk::twoPi * 0.05 * revPh))) / sr;
                revPh += 1.0 / sr;
                const double lfo = 0.5 - 0.5 * std::cos (sk::twoPi * gatePh);
                const double gt = 1.0 - 0.88 * w5 * std::pow (lfo, 0.8);
                gateG += (gt - gateG) * 0.003;
                coreL *= gateG; coreR *= gateG;
            }
            else gateG = 1.0;

            double oL = coreL, oR = coreR;

            // ---- 2 Whisper: a noise vocoder ----
            const double w2 = wS[1];
            if (w2 > 0.003)
            {
                double wl = 0.0, wr = 0.0;
                for (int b = 0; b < kBands; ++b)
                {
                    const double e = bandEnv[(size_t) b].process (anBp[(size_t) b].process (mono));
                    wl += carBp[0][(size_t) b].process (rng.bip()) * e;
                    wr += carBp[1][(size_t) b].process (rng.bip()) * e;
                }
                const double g = w2 * 7.0;
                oL += wl * g; oR += wr * g;
                actNow[1] = std::max (actNow[1] * 0.9995, std::abs (wl) * g * 2.0);
            }
            else for (int b = 0; b < kBands; ++b) { bandEnv[(size_t) b].process (anBp[(size_t) b].process (mono)); }

            // ---- 4 Hunger: something vast answers from below ----
            // The sound is pulled two octaves down into a many-throated growl: three layers of
            // shifted copies, a slow-moving throat (formants) that seems to speak, a rough
            // growl in the amplitude, a breath that swells and falls, dark teeth (drive) and
            // a long black room. The clean sound itself goes dull and far behind it.
            const double w4 = wS[3];
            ghostRing[0].push (xl); ghostRing[1].push (xr);
            if (w4 > 0.003)
            {
                const double gate = std::min (1.0, envMeld.process (mono) * 14.0);
                double al = ghostSh[0].process (ghostRing[0], 0.02 * sr) * 0.55 + deepSh[0].process (ghostRing[0], 0.03 * sr) * 1.0 + choirSh[0].process (ghostRing[0], 0.015 * sr) * 0.4;
                double ar = ghostSh[1].process (ghostRing[1], 0.02 * sr) * 0.55 + deepSh[1].process (ghostRing[1], 0.03 * sr) * 1.0 + choirSh[1].process (ghostRing[1], 0.015 * sr) * 0.4;

                // the throat: three slow formants (every 32 samples)
                if (--throatTick <= 0)
                {
                    throatTick = 32;
                    throatPh += 32.0 / sr;
                    const double l1 = 0.5 + 0.5 * std::sin (sk::twoPi * 0.07 * throatPh);
                    const double l2 = 0.5 + 0.5 * std::sin (sk::twoPi * 0.113 * throatPh + 1.7);
                    const double l3 = 0.5 + 0.5 * std::sin (sk::twoPi * 0.171 * throatPh + 3.1);
                    for (int c = 0; c < 2; ++c)
                    {
                        const double w = c ? 1.07 : 0.94;
                        throat[(size_t) c][0].bandpass (sr, (95.0 + 110.0 * l1) * w, 2.6);
                        throat[(size_t) c][1].bandpass (sr, (300.0 + 420.0 * l2) * w, 3.2);
                        throat[(size_t) c][2].bandpass (sr, (820.0 + 900.0 * l3) * w, 4.0);
                    }
                }
                double tl = 0.0, tr = 0.0;
                for (int k = 0; k < 3; ++k) { const double g = k == 0 ? 1.0 : (k == 1 ? 0.9 : 0.55); tl += g * throat[0][(size_t) k].process (al); tr += g * throat[1][(size_t) k].process (ar); }

                // growl: a rough, uneven amplitude; and a slow breathing
                growlPh += 24.0 / sr; growlPh -= std::floor (growlPh);
                growlPh2 += 37.3 / sr; growlPh2 -= std::floor (growlPh2);
                breathPh += 0.11 / sr; breathPh -= std::floor (breathPh);
                const double growl = 1.0 - 0.5 * (0.5 + 0.5 * sk::sin01 (growlPh)) * (0.6 + 0.4 * sk::sin01 (growlPh2));
                const double breath = 0.55 + 0.45 * (0.5 - 0.5 * std::cos (sk::twoPi * breathPh));

                double gl = ghostLp[0].process (sk::sat ((al * 0.7 + tl * 1.6) * growl * breath * 2.2)) * 0.5;
                double gr = ghostLp[1].process (sk::sat ((ar * 0.7 + tr * 1.6) * growl * breath * 2.2)) * 0.5;
                gl *= w4 * (0.55 + 0.45 * gate); gr *= w4 * (0.55 + 0.45 * gate);
                // the clean sound is swallowed: duller and further away
                const double dl = coreDark[0].process (coreL), dr = coreDark[1].process (coreR);
                oL += (dl - coreL) * 0.55 * w4 + gl; oR += (dr - coreR) * 0.55 * w4 + gr;
                double hl, hr;
                hungerRev.process ((gl + gr) * 0.45 + (dl + dr) * 0.12 * w4, hl, hr);
                oL += hl * w4 * 1.0; oR += hr * w4 * 1.0;
                actNow[3] = std::max (actNow[3] * 0.9996, std::abs (gl) * 2.0 + std::abs (hl) * 0.6);
            }
            else envMeld.process (mono);

            // ---- 5 Void: a backwards swell, and the cavern ----
            if (w5 > 0.003)
            {
                revGrain += 1.0 / (0.7 * sr); if (revGrain >= 1.0) revGrain -= 1.0;
                const double p2 = revGrain < 0.5 ? revGrain + 0.5 : revGrain - 0.5;
                const double span = 0.7 * sr * 1.8;
                const double h1 = sk::hann01 (revGrain), h2 = sk::hann01 (p2);
                const double rv = revRing.read (revGrain * span) * h1 + revRing.read (p2 * span) * h2;
                const double rvL = revLp[0].process (rv), rvR = revLp[1].process (revRing.read (p2 * span + 900.0) * h1 + revRing.read (revGrain * span + 900.0) * h2);
                oL += rvL * w5 * 1.3; oR += rvR * w5 * 1.3;
                double cl, cr;
                voidRev.process ((coreL + coreR) * 0.25 * w5 + (rvL + rvR) * 0.2 * w5 + mono * 0.15 * w5, cl, cr);
                oL += cl * w5 * 1.5; oR += cr * w5 * 1.5;
                actNow[4] = std::max (actNow[4] * 0.9997, std::abs (rvL) * 1.5 + std::abs (cl) * 1.2 + (1.0 - gateG) * 0.5);
            }
            for (auto& a : actNow) a *= 0.99985;

            // DC, output
            dcS[0] = dcC * dcS[0] + (1.0 - dcC) * oL; oL -= dcS[0];
            dcS[1] = dcC * dcS[1] + (1.0 - dcC) * oR; oR -= dcS[1];
            oL *= gainS; oR *= gainS;

            spatial.begin (bus);
            bus.add (oL, panL);
            bus.add (oR, panR);
            spatial.render (bus, out);
            limiter.process (out, spatial.outputs());
            delta.process (xl, xr, getLatencySamples(), gainS, out[0], out[1]);   // (the dry is what the corruption was fed, your bound sound included)
            const double ol = std::abs (out[0]) + std::abs (out[1]);
            outLvl = std::max (outLvl * 0.9996, ol);
            inLvl = eIn;
            const double eo = envOut.process (ol);
            if (! playing)
            {
                ++sinceEnd;
                if (eo < 3.0e-4 && std::abs (inL) + std::abs (inR) < 1.0e-5) ++tailQuiet; else tailQuiet = 0;
            }
        }

        void fillView (View& v) const
        {
            v.level = (float) std::min (1.0, outLvl * 1.6);
            v.in = (float) std::min (1.0, inLvl * 3.0);
            v.s = (float) (sNow * kStages);
            v.bleed = (float) bleedS;
            for (int k = 0; k < kStages; ++k) { v.w[(size_t) k] = (float) wS[(size_t) k]; v.act[(size_t) k] = (float) std::min (1.0, actNow[(size_t) k]); }
            v.playing = playing; v.armed = capture.armed; v.recording = capture.recording;
            v.hasSound = mMeta.size() >= 3 && mMeta[0] >= 64.0f;
            v.voiced = yin.voiced;
            v.captures = capture.captures; v.memVersion = memVersion;
            v.recProgress = capture.progress();
            v.seconds = mMeta.size() >= 3 ? (float) (mMeta[0] / sr) : 0.0f;
            v.f0 = (float) yin.f0;
            v.hit = (float) hitPulse;
        }

    private:
        static constexpr int kCtl = 64;
        static constexpr double kTrim = 0.8;

        void startPlay()
        {
            if (mMeta.size() < 3 || mMeta[0] < 64.0f) return;
            playing = true; playPos = 0; tailQuiet = 0; sinceEnd = 0;
        }

        void control()
        {
            const auto P = [this] (int i) { return (double) prm[(size_t) i]; };
            sNow += (P (pCorruption) * 0.01 - sNow) * (snap ? 1.0 : 0.5);
            const double s = sNow * kStages;   // 0..5
            for (int k = 1; k <= kStages; ++k)
            {
                double w;
                if (s < k - 1) w = 0.0;
                else if (s < k) w = s - (k - 1);
                else if (s < k + 1) w = 1.0 - 0.65 * (s - k);
                else w = 0.35;
                wT[(size_t) (k - 1)] = w * P (pWither + k - 1) * 0.01;
            }
            // the clean sound comes back in under the later stages, up to Clean Bleed
            const double u = std::max (0.0, std::min (1.0, (sNow - 0.35) / 0.65));
            bleedT = P (pBleed) * 0.01 * (u * u * (3.0 - 2.0 * u));
            // 1.14: the trim (kTrim) comes in with the first stage, so at 0 % the sound is exactly the bypassed sound
            gainT = sk::dbToLin (P (pOutput)) * (1.0 - (1.0 - kTrim) * std::min (1.0, sNow * 5.0));
            limiter.setCeiling (sk::dbToLin (P (pCeiling)));
            witherLp[0].lowpass (sr, 15000.0 - 12500.0 * wT[0], 0.7); witherLp[1] = witherLp[0];
            if (snap) { for (int k = 0; k < kStages; ++k) wS[(size_t) k] = wT[(size_t) k]; bleedS = bleedT; gainS = gainT; snap = false; }
        }

        //======================================================================
        double sr = 48000.0;
        int cap = 480000, ctl = 0;
        bool snap = true, captureAllowed = true;
        std::array<float, kNumParams> prm {};
        std::vector<float> mAudio, mMeta;
        int memVersion = 0;
        sk::Capture capture;
        bool playing = false;
        int playPos = 0, tailQuiet = 0, sinceEnd = 0;

        double sNow = 0.45;
        std::array<double, kStages> wT {}, wS {};
        double bleedT = 0.25, bleedS = 0.25, gainT = 1.0, gainS = 1.0;

        sk::Yin yin;
        sk::Env envFast, envSlow, envIn, envOut, envMeld;
        std::array<sk::Env, kBands> bandEnv;
        int holdoff = 0;
        double hitPulse = 0.0, inLvl = 0.0, outLvl = 0.0, dcC = 0.999;
        std::array<double, 2> dcS {};
        std::array<double, kStages> actNow {};

        std::array<sk::Ring, 2> witherRing, dryRing, ghostRing;
        sk::Ring revRing;
        std::array<sk::Shifter, 2> witherSh, ghostSh, deepSh, choirSh;
        std::array<std::array<sk::Biquad, 3>, 2> throat;
        std::array<sk::Biquad, 2> coreDark;
        double growlPh = 0.0, growlPh2 = 0.3, breathPh = 0.0, throatPh = 0.0;
        int throatTick = 0;
        std::array<sk::Biquad, 2> witherLp, ghostLp, revLp;
        std::array<sk::Biquad, kBands> anBp;
        std::array<std::array<sk::Biquad, kBands>, 2> carBp;
        sk::Resonator crackRes;
        double wowPh = 0.0, sagPh = 0.0;
        double crushPh = 0.0, crushL = 0.0, crushR = 0.0;
        int dropLeft = 0, dropNext = 48000;
        double dropG = 1.0, gatePh = 0.3, gateG = 1.0, revPh = 0.0, revGrain = 0.0;

        sk::Fdn8 hungerRev, voidRev;
        sk::Limiter limiter;
        sk::Delta delta;
        sk::Spatial spatial;
        sk::Bus bus;
        sk::Pan panL, panR;
        sk::Rng rng;
    };
}
