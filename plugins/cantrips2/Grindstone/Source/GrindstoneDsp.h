#pragma once

// Grindstone DSP: scrub through a stored sound and the slice under the
// playhead keeps playing (plain C++).
//
// The main stream is a granular scrubber: Hann grains of the Slice length, a
// quarter-window apart (the windows add to a constant), each started at the
// playhead and read forward at the pitch ratio. Each grain is centred on where
// the playhead was when it started, so moving the playhead at exactly the
// sound's own speed with no pitch shift gives back the recording unchanged (all
// the grains agree with each other); standing still repeats the slice (with a
// little jitter, so it shimmers rather than buzzes); moving backwards or at any
// other speed reads the slice you are on. Pitch is independent of the speed.
//
// Moths are extra streams: each has long, soft grains (half-window hop), its
// own slow wandering offset from the playhead, a small detune, a place in the
// stereo field and a slow breath, so as the Moths dial rises the slice becomes
// a drone that keeps changing. Run is a motor that moves the playhead from
// Position at Speed (turning it off returns to Position). No allocation in
// process().

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkCapture.h"
#include "SkShepard.h"
#include "GrindstoneParams.h"
#include <array>
#include <cmath>

namespace grn
{
    // a few overlapping grains, read with 4-point interpolation
    class Granulator
    {
    public:
        static constexpr int MAXG = 10;

        void clear() { for (auto& g : gr) g.on = false; countdown = 0; }

        // n: the sound's length. 1.14.0: a grain that would run off either end of the sound is moved inside it (it used to read silence
        // there, so the level dipped at Position 0 and each time a running playhead wrapped); the grains overlap, so near the wrap they
        // crossfade from the end of the sound to its start
        void start (double pos, double inc, int len, double gl, double gr_, double mul, int n)
        {
            {
                const int L = std::max (16, len);
                const double span = L * inc * std::max (1.0, std::pow (mul, (double) L)) + 4.0;
                if (n > span + 8.0) pos = std::max (1.0, std::min (pos, (double) n - 3.0 - span));
            }
            int slot = 0, oldest = -1;
            for (int i = 0; i < MAXG; ++i)
            {
                if (! gr[(size_t) i].on) { slot = i; oldest = -2; break; }
                if (gr[(size_t) i].age > oldest) { oldest = gr[(size_t) i].age; slot = i; }
            }
            auto& g = gr[(size_t) slot];
            g.on = true; g.pos = pos; g.inc = inc; g.mul = mul; g.age = 0; g.len = std::max (16, len); g.gl = gl; g.gr = gr_;
        }

        inline void mix (const float* src, int n, double& l, double& r)
        {
            for (auto& g : gr)
            {
                if (! g.on) continue;
                const double w = sk::hann01 ((double) g.age / (double) g.len);
                const double x = readCubic (src, n, g.pos) * w;
                l += x * g.gl; r += x * g.gr;
                g.pos += g.inc;
                g.inc *= g.mul;
                if (++g.age >= g.len) g.on = false;
            }
        }

        int countdown = 0;

        int active() const { int c = 0; for (auto& g : gr) if (g.on) ++c; return c; }

    private:
        struct Grain { bool on = false; double pos = 0.0, inc = 1.0, mul = 1.0, gl = 1.0, gr = 1.0; int age = 0, len = 16; };
        std::array<Grain, MAXG> gr;

        static inline double readCubic (const float* s, int n, double p)
        {
            if (p < 1.0 || p > (double) (n - 3)) return 0.0;
            const int i = (int) p;
            const double f = p - i;
            const double y0 = s[i - 1], y1 = s[i], y2 = s[i + 1], y3 = s[i + 2];
            return y1 + 0.5 * f * (y2 - y0 + f * (2.0 * y0 - 5.0 * y1 + 4.0 * y2 - y3 + f * (3.0 * (y1 - y2) + y3 - y0)));
        }
    };

    class Dsp
    {
    public:
        static constexpr int SLOTS = 1;
        static constexpr double kMaxSeconds = 30.0;

        struct View
        {
            float level = 0.0f, in = 0.0f, pos = 0.0f, speed = 0.0f;
            std::array<float, kMoths> mothPos {}, mothAmp {}, mothPan {};
            std::array<float, sk::shep::kMaxVoices> stairU {}, stairAmp {};   // the stack: where each voice stands on the stair, and how loud
            int stairV = 0;
            float climb = 0.0f;
            bool running = false, armed = false, recording = false, hasSound = false;
            int captures = 0, memVersion = 0;
            float recProgress = 0.0f, seconds = 0.0f;
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            cap = (int) (kMaxSeconds * sr);
            mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
            mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            capture.prepare (sr, kMaxSeconds);
            limiter.prepareBassSafe (sr);
            spatial.prepare (sr);
            spatial.place (panL, -0.4, 0.0, 1.0, 0.0);
            spatial.place (panR, 0.4, 0.0, 0.0, 1.0);
            envOut.set (sr, 0.01, 0.15);
            envIn.set (sr, 0.005, 0.2);
            regenerate (1234567u);
            reset();
        }

        void reset()
        {
            capture.reset();
            limiter.reset();
            main.clear();
            for (auto& m : moth) m.gr.clear();
            for (auto& g : stair) g.clear();
            stairU = 0.0;
            envOut.v = envIn.v = 0.0;
            ctl = 0; outLvl = inLvl = 0.0;
            phU = -1.0; motor = 0.0; wasRun = false; jitterState = 0.0;
            t = 0.0;
            snap = true;
        }

        int getLatencySamples() const { return limiter.latency(); }

        void setOutput (sk::OutMode m, double lfe)
        {
            spatial.setLfe (lfe);
            if (m != spatial.mode()) spatial.setMode (m);
        }

        // new moths: new wander paths, places and breaths
        void regenerate (unsigned int seed)
        {
            sk::Rng r; r.seed (seed);
            for (int i = 0; i < kMoths; ++i)
            {
                auto& m = moth[(size_t) i];
                m.f1 = r.range (0.03, 0.17); m.f2 = r.range (0.11, 0.41);
                m.p1 = r.uni(); m.p2 = r.uni();
                m.a2 = r.range(0.25, 0.6);
                m.pan = r.bip();
                m.detune = r.bip();
                m.lenK = r.range (0.8, 1.6);
                m.fb = r.range (0.04, 0.22); m.pb = r.uni();
                m.jit = r.range (0.2, 0.5);
                m.rng.seed (seed * 2654435761u + (uint32_t) i * 40503u + 1u);
            }
            jr.seed (seed ^ 0xa5a5a5a5u);
        }

        void command (int c) { if (c == cmdArm) capture.toggle(); }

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
            main.clear();
            for (auto& m : moth) m.gr.clear();
            for (auto& g : stair) g.clear();
            ++memVersion;
        }

        void setParams (const float* v)
        {
            for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = v[i];
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            if (--ctl <= 0) { ctl = kCtl; control(); }

            const double liveMono = 0.5 * (inL + inR);
            if ((capture.armed || capture.recording) && capture.process (liveMono, captureAllowed, mAudio.data(), mMeta.data(), cap))
            {
                ++memVersion;
                phU = -1.0;
            }
            inLvl = envIn.process (liveMono);
            t += 1.0 / sr;

            double l = 0.0, r = 0.0;
            const int n = mMeta.size() >= 3 ? std::min (cap, (int) mMeta[0]) : 0;
            if (n >= 512 && ! capture.recording)
            {
                const float* src = mAudio.data();
                // the playhead, in samples (unwrapped), smoothed
                if (run) motor += speed / 100.0 * 1.0;
                const double target = pos01 * n + motor;
                if (phU < -0.5 || snap) phU = target;
                phU += (target - phU) * glideC;
                const double ph = wrapN (phU, n);

                // ---- the main stream ----
                if (--main.countdown <= 0)
                {
                    main.countdown = std::max (1, hopMain);
                    // standing still (or moving at another speed): a little jitter keeps the repeating slice from buzzing
                    const double jit = jitterAmt > 0.0 ? jr.bip() * jitterAmt * W : 0.0;
                    const double centre = ph + jit - 0.5 * W * pitchRatio;
                    main.start (centre, pitchRatio, W, 1.0, 1.0, 1.0, n);
                }
                double ml = 0.0, mr = 0.0;
                main.mix (src, n, ml, mr);
                l += ml * mainG; r += mr * mainG;

                // ---- the moths ----
                for (int i = 0; i < activeMoths; ++i)
                {
                    auto& m = moth[(size_t) i];
                    if (--m.gr.countdown <= 0)
                    {
                        const int Wm = std::max (64, (int) (mothLen * m.lenK));
                        m.gr.countdown = std::max (1, Wm / 2 + (int) (m.rng.bip() * m.jit * 0.25 * Wm));
                        const double wob = (std::sin (sk::twoPi * (m.f1 * t + m.p1)) + m.a2 * std::sin (sk::twoPi * (m.f2 * t + m.p2))) / (1.0 + m.a2);
                        m.offset = wob * wanderSamples;
                        const double pr = pitchRatio * std::pow (2.0, m.detune * detuneCents / 1200.0);
                        double pg, pgl, pgr;
                        pg = 0.5 + 0.5 * m.pan * spread;
                        pgl = std::cos (pg * sk::pi * 0.5); pgr = std::sin (pg * sk::pi * 0.5);
                        const double centre = wrapN (ph + m.offset, n) + m.rng.bip() * m.jit * 0.3 * Wm - 0.5 * Wm * pr;
                        m.gr.start (centre, pr, Wm, pgl * 1.4142, pgr * 1.4142, 1.0, n);
                    }
                    double sl = 0.0, sr_ = 0.0;
                    m.gr.mix (src, n, sl, sr_);
                    const double breath = 1.0 - breathDepth * (0.5 + 0.5 * std::sin (sk::twoPi * (m.fb * t + m.pb)));
                    const double fade = std::max (0.0, std::min (1.0, mothAmt * (double) kMoths - (double) i));
                    const double g = breath * fade * mothG;
                    l += sl * g; r += sr_ * g;
                    m.lvl = m.lvl * 0.999 + 0.001 * std::min (1.0, (std::abs (sl) + std::abs (sr_)) * g * 6.0);
                }

                // ---- the stairs: an endless-rise stack of the slice ----
                if (stairX > 0.0)
                {
                    stairU += climbOct / sr;
                    for (int k = 0; k < stairV; ++k)
                    {
                        auto& g = stair[(size_t) k];
                        if (--g.countdown <= 0)
                        {
                            g.countdown = std::max (1, hopMain);
                            const double pr = pitchRatio * std::exp2 (sv[(size_t) k].oct);
                            const double a = sv[(size_t) k].amp * stairX * 0.5;
                            const double pg = 0.5 + 0.5 * stairPan[(size_t) k] * 0.6;
                            g.start (ph + jr.bip() * 0.10 * W - 0.5 * W * pr, pr, W, a * std::cos (pg * sk::pi * 0.5) * 1.4142, a * std::sin (pg * sk::pi * 0.5) * 1.4142, stairMul, n);
                        }
                        double sl = 0.0, sr_ = 0.0;
                        g.mix (src, n, sl, sr_);
                        l += sl; r += sr_;
                    }
                }
            }
            else main.clear();

            const double pass = glidePass (prm[pPass] > 0.5f ? 1.0 : 0.0);
            const double oL = (inL * pass + l) * kTrim * gainS, oR = (inR * pass + r) * kTrim * gainS;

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
            const double n = mMeta.size() >= 3 ? std::max (1.0, (double) mMeta[0]) : 1.0;
            v.pos = (float) (wrapN (std::max (0.0, phU), (int) n) / n);
            v.speed = (float) velNow;
            for (int i = 0; i < kMoths; ++i)
            {
                const auto& m = moth[(size_t) i];
                v.mothPos[(size_t) i] = (float) (wrapN (std::max (0.0, phU) + m.offset, (int) n) / n);
                v.mothAmp[(size_t) i] = (float) (std::max (0.0, std::min (1.0, mothAmt * (double) kMoths - (double) i)) * (0.35 + 0.65 * m.lvl));
                v.mothPan[(size_t) i] = (float) m.pan;
            }
            v.stairV = stairX > 0.0 ? stairV : 0;
            v.climb = (float) (climbOct * 12.0);
            for (int k = 0; k < sk::shep::kMaxVoices; ++k) { v.stairU[(size_t) k] = (float) sv[(size_t) k].u; v.stairAmp[(size_t) k] = (float) sv[(size_t) k].amp; }
            v.running = run;
            v.armed = capture.armed; v.recording = capture.recording;
            v.hasSound = mMeta.size() >= 3 && mMeta[0] >= 512.0f;
            v.captures = capture.captures; v.memVersion = memVersion;
            v.recProgress = capture.progress();
            v.seconds = mMeta.size() >= 3 ? (float) (mMeta[0] / sr) : 0.0f;
        }

    private:
        static constexpr int kCtl = 32;
        static constexpr double kTrim = 0.8;

        static inline double wrapN (double x, int n)
        {
            if (n <= 0) return 0.0;
            x = std::fmod (x, (double) n);
            return x < 0.0 ? x + n : x;
        }

        void control()
        {
            const auto P = [this] (int i) { return (double) prm[(size_t) i]; };
            gainT = sk::dbToLin (P (pOutput));
            gainS += (gainT - gainS) * (snap ? 1.0 : 0.3);
            limiter.setCeiling (sk::dbToLin (P (pCeiling)));

            pos01 = std::max (0.0, std::min (1.0, P (pPos) * 0.01));
            const bool wantRun = P (pRun) > 0.5;
            if (wantRun && ! wasRun) motor = 0.0;
            if (! wantRun) motor = 0.0;
            wasRun = wantRun; run = wantRun;
            speed = P (pSpeed);

            const double wMs = P (pWindow);
            W = std::max (64, ((int) (wMs * 0.001 * sr) / 4) * 4);
            hopMain = W / 4;
            pitchRatio = std::pow (2.0, P (pPitch) / 12.0);
            const double glideS = P (pGlide) * 0.001;
            glideC = glideS < 1.0e-4 ? 1.0 : 1.0 - std::exp (-1.0 / (glideS * sr));

            // how fast the playhead is really moving (sound seconds per second): when it is exactly 1 there is no jitter
            const double vel = (run ? speed / 100.0 : 0.0);
            velNow = vel;
            jitterAmt = run ? std::min(0.12, std::abs (1.0 - std::abs (vel)) * 0.12) : (lastPos == pos01 ? 0.12 : 0.0);
            if (! run)
            {
                // moved by hand or automation: velocity from the change in Position
                const double dv = (pos01 - lastPos) * (mMeta.size() >= 3 ? (double) mMeta[0] : 0.0) / (kCtl);
                velHand += (dv - velHand) * 0.3;
                velNow = velHand;
                jitterAmt = std::min (0.12, std::abs (1.0 - std::abs (velHand)) * 0.12);
            }
            lastPos = pos01;

            const double m = P (pMoths) * 0.01;
            mothAmt = m;
            activeMoths = std::max (0, std::min (kMoths, (int) std::ceil (m * kMoths - 1.0e-9)));
            mainG = 0.5 * (1.0 - 0.5 * std::min (1.0, m * 1.4));            // the windows add to 2
            const double sa = std::max (0.0, std::min (1.0, P (pStairs) * 0.01));
            stairX = std::sin (sa * sk::pi * 0.5);                           // equal power between the plain slice and the stack
            mainG *= std::cos (sa * sk::pi * 0.5);
            if (stairX <= 0.0 && stairLive) { for (auto& g : stair) g.clear(); stairLive = false; }
            if (stairX > 0.0) stairLive = true;
            stairV = std::max (3, std::min (sk::shep::kMaxVoices, (int) std::lround (P (pReach))));
            climbOct = P (pClimb) / 12.0;
            stairMul = std::exp2 (climbOct / sr);
            stairU = std::fmod (stairU, (double) stairV);
            if (stairU < 0.0) stairU += stairV;
            sk::shep::layout (stairU, stairV, 0.35, 0.0, sv.data());
            mothG = m > 0.0 ? 1.15 * std::sqrt (std::min (1.0, m * 1.5)) / std::sqrt (std::max (1.0, m * kMoths)) : 0.0;
            mothLen = std::max (0.06, std::min (1.2, wMs * 0.001 * (3.0 + 4.0 * m))) * sr;
            wanderSamples = P (pWander) * 0.01 * 1.5 * sr;
            detuneCents = 6.0 + 22.0 * m;
            spread = 0.35 + 0.65 * m;
            breathDepth = 0.55 * m;
            snap = false;
        }

        //======================================================================
        double sr = 48000.0;
        // the track's own level glides over 10 ms (it clicked when switched); the first value is taken at once
        double passG = -1.0;
        inline double glidePass (double to) { const double st = 100.0 / sr; if (passG < 0.0) passG = to; else passG += std::max (-st, std::min (st, to - passG)); return passG; }
        int cap = 1440000, ctl = 0;
        bool snap = true, captureAllowed = true;
        std::array<float, kNumParams> prm {};
        std::vector<float> mAudio, mMeta;
        int memVersion = 0;
        sk::Capture capture;

        struct Moth
        {
            Granulator gr;
            double f1 = 0.1, f2 = 0.2, p1 = 0.0, p2 = 0.0, a2 = 0.4, pan = 0.0, detune = 0.0, lenK = 1.0, fb = 0.1, pb = 0.0, jit = 0.3;
            double offset = 0.0, lvl = 0.0;
            sk::Rng rng;
        };
        Granulator main;
        std::array<Granulator, sk::shep::kMaxVoices> stair;
        std::array<sk::shep::Voice, sk::shep::kMaxVoices> sv {};
        std::array<double, sk::shep::kMaxVoices> stairPan { -0.62, 0.38, -0.24, 0.76, -0.86, 0.14, -0.48, 0.58 };
        double stairU = 0.0, climbOct = 0.0, stairMul = 1.0, stairX = 0.0;
        bool stairLive = false;
        int stairV = 6;
        std::array<Moth, kMoths> moth;
        sk::Rng jr;
        double pos01 = 0.0, phU = -1.0, motor = 0.0, speed = 100.0, lastPos = 0.0, velHand = 0.0, velNow = 0.0, jitterAmt = 0.0, jitterState = 0.0;
        bool run = false, wasRun = false;
        int W = 2880, hopMain = 720, activeMoths = 0;
        double pitchRatio = 1.0, glideC = 1.0, mainG = 0.5, mothG = 0.0, mothLen = 9000.0, wanderSamples = 0.0, detuneCents = 6.0, spread = 0.4, breathDepth = 0.0, mothAmt = 0.0;
        double t = 0.0;

        double gainT = 1.0, gainS = 1.0, outLvl = 0.0, inLvl = 0.0;
        sk::Env envOut, envIn;
        sk::Limiter limiter;
        sk::Spatial spatial;
        sk::Bus bus;
        sk::Pan panL, panR;
    };
}
