#pragma once

// Congregation DSP: a murmuring cult, built from formant voices (plain C++).
//
// Up to 32 people. Each has a voice (a sawtooth and breath noise through three
// formant filters), a place around you, a distance, a pitch they chant on and
// a syllable rhythm they mutter in. Fervour moves every person, one by one,
// from a whisper (breath), through a murmur (unintelligible syllables) to a
// chant (a held note in the key and scale, with vibrato and drift). The whole
// crowd breathes together on the Cadence (Swell), a little out of step.
// Distance sets level, brightness, reverb send and how far around you they
// stand. Output is a stereo pair through the Summoner Kit's spatial renderer,
// so 5.1, 7.1 and binaural put them around you.
//
// It generates its own sound, so an offline render with no input gives a loop.
//
// Your Voice: a recording (memory slot 0, saved with the session) can sing the
// chant instead of the invented voices. It is analysed in small steps in the
// background (20 ms hops of level and YIN pitch), the steadiest, most voiced
// stretch is chosen (about 0.8 s), made into a seamless loop (an equal-power
// crossfade, its tail slid to the best match in phase) and played into one
// shared ring. Every person reads that ring through their own pitch shifter,
// at the ratio of their note to the voice's pitch (folded to within a fifth or so,
// then their own octave), with a little slow drift in delay for a chorus. With no
// voice loaded none of this runs and the sound is exactly as before.
// No allocation in process().

#include "SkDsp.h"
#include "SkSpatial.h"
#include "CongregationParams.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace cng
{
    class Dsp
    {
    public:
        static constexpr int kMax = 32;

        struct MemberView { float az = 0.0f, rad = 0.0f, amp = 0.0f; float wW = 0.0f, wM = 0.0f, wC = 0.0f; };
        struct View
        {
            float level = 0.0f, cycle = 0.0f, swell = 0.0f, hush = 0.0f, root = 0.0f;
            float voiceHz = 0.0f, voiceSec = 0.0f, analyseFrac = 1.0f, voiceAmt = 0.0f;
            bool voiceReady = false, analysing = false;
            int members = 12, memVersion = 0;
            std::array<MemberView, kMax> m {};
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            limiter.prepare (sr);
            spatial.prepare (sr);
            reverb.prepare (sr, 2.5, 41041u);
            envIn.set (sr, 0.01, 0.4);
            dcC = sk::lpCoef (18.0, sr);
            // (1.14.0) per-sample glides scaled to the rate, so timings and levels match 48 kHz at any rate; the control tick keeps its length in time
            const double q = 48000.0 / sr;
            auto per = [q] (double k48) { return 1.0 - std::pow (1.0 - k48, q); };
            kAct = per (0.0006); kHush = per (0.0008); kFollow = per (0.0015); kSylUp = per (0.0016); kSylDn = per (0.0007);
            kEnv = per (0.0012); kPan = per (0.003); kAmpFall = std::pow (0.9997, q); kAmpOff = std::pow (0.99, q); kOutFall = std::pow (0.9996, q);
            kGlide = 1.0 - std::exp (-1.0 / (0.02 * sr));   // Level and Dry: 20 ms
            nScale = std::sqrt (sr / 48000.0);
            ctlN = std::max (16, (int) std::lround (64.0 * sr / 48000.0));
            cap = (int) (kMaxSeconds * sr);
            mAudio.assign ((size_t) cap, 0.0f);
            mMeta.assign ((size_t) 3, 0.0f);
            loopBuf.assign ((size_t) (1.0 * sr) + 64, 0.0f);
            hRms.assign ((size_t) kMaxHops, 0.0f);
            hF0.assign ((size_t) kMaxHops, 0.0f);
            voiceRing.init ((int) (0.5 * sr) + 64);
            regenerate (1u);
            reset();
        }

        void reset()
        {
            for (auto& m : mem) { for (auto& f : m.f) f.reset(); m.lpS = 0.0; m.env = 0.0; m.amp = 0.0; }
            reverb.reset(); limiter.reset();
            envIn.v = 0.0; hush = 0.0; follow = 1.0; dcS.fill (0.0); outLvl = 0.0;
            snap = true; ctl = 0; gNow = -1.0; dryNow = -1.0;
            voiceRing.clear(); loopPos = 0; voxHold = 0;
            for (auto& m : mem) { m.vEnv = 0.0; m.vMix = 0.0; }
        }

        int getLatencySamples() const { return limiter.latency(); }

        void setOutput (sk::OutMode m, double lfe)
        {
            spatial.setLfe (lfe);
            if (m != spatial.mode()) { spatial.setMode (m); snap = true; }
        }

        void command (int) {}
        void event (int, float, float, float) {}

        void regenerate (unsigned int seed)
        {
            rng.seed (seed);
            for (int i = 0; i < kMax; ++i)
            {
                auto& m = mem[(size_t) i];
                m.rank = rng.uni();
                m.rank2 = rng.uni();
                m.size = 0.88 + 0.28 * rng.uni();
                m.speechF = 85.0 + 120.0 * rng.uni();
                m.detune = rng.bip();
                m.vibRate = 4.4 + 1.8 * rng.uni();
                m.vibPh = rng.uni(); m.vibDepth = 0.5 + 0.5 * rng.uni();
                m.ph = rng.uni();
                m.swellOff = rng.uni();
                m.azBase = sk::wrapPi ((double) i * 2.399963229728653 + rng.bip() * 0.2);
                m.degree = rng.below (6);
                m.octave = m.rank < 0.28 ? -12.0 : (m.rank > 0.86 ? 12.0 : 0.0);
                m.holdT = rng.range (2.0, 18.0);
                m.sylT = rng.range (0.0, 0.5); m.sylTarget = 0.0; m.sylEnv = 0.0;
                m.vowelA = rng.below (5); m.vowelB = rng.below (5); m.vowelMix = rng.uni();
                m.f0Speech = m.speechF;
                m.lead = rng.uni();
                m.noiseSeed = rng.next() | 1u;
                m.semiNow = m.semiTgt = 0.0;
                m.freshPitch = true;
            }
            // the voice's own draws (a second generator, so the invented voices stay exactly as they were)
            sk::Rng vr; vr.seed (seed * 2246822519u + 3266489917u);
            for (int i = 0; i < kMax; ++i)
            {
                auto& m = mem[(size_t) i];
                m.vBase = sr * vr.range (0.06, 0.34);
                m.vDepth = sr * vr.range (0.0004, 0.0016);
                m.vLfoRate = vr.range (0.15, 0.6);
                m.vLfoPh = vr.uni();
                m.vSh.phi = vr.uni();
                m.vRatio = 1.0;
            }
            snap = true;
        }

        void setParams (const float* v) { for (int i = 0; i < kNumParams; ++i) prm[(size_t) i] = v[i]; }

        // ---- your voice (memory slot 0, saved with the session) ----
        static constexpr int SLOTS = 1;
        static constexpr double kMaxSeconds = 20.0;
        int memSlots() const { return SLOTS; }
        int memSlotCap() const { return cap; }
        std::vector<float>& memAudio() { return mAudio; }
        std::vector<float>& memMeta() { return mMeta; }
        void setCaptureAllowed (bool) {}
        void memorySwapped()
        {
            if ((int) mAudio.size() < SLOTS * cap || (int) mMeta.size() < SLOTS * 3)
            {
                mAudio.assign ((size_t) (SLOTS * cap), 0.0f);
                mMeta.assign ((size_t) (SLOTS * 3), 0.0f);
            }
            ++memVersion;
            startAnalysis();
        }
        // offline use: the voice as the processor packs it (rate, slots, length, peak, flag), analysed at once
        void setVoice (const std::vector<float>& packedAudio, const std::vector<float>& packedMeta)
        {
            if (packedMeta.size() >= 5 && packedMeta[2] > 0.0f)
            {
                const double ratio = packedMeta[0] > 1000.0f ? packedMeta[0] / sr : 1.0;
                const int srcLen = std::min ((int) packedMeta[2], (int) packedAudio.size());
                const int len = std::min (cap, (int) (srcLen / ratio));
                sk::resampleSinc (packedAudio.data(), srcLen, ratio, mAudio.data(), len);
                mMeta[0] = (float) len; mMeta[1] = packedMeta[3]; mMeta[2] = packedMeta[4];
            }
            else { mMeta[0] = mMeta[1] = mMeta[2] = 0.0f; }
            memorySwapped();
            while (analysing) analyseStep (1 << 30);   // (it never stops part-way: each stage moves on once its work is done)
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            if (--ctl <= 0) { ctl = ctlN; control(); }

            const double e = envIn.process (0.5 * (inL + inR));
            const double eLvl = std::min (1.0, e * 8.0);
            hush += ((1.0 - reactAmt * eLvl) - hush) * kHush;
            follow += ((1.0 - followAmt + followAmt * eLvl) - follow) * kFollow;

            spatial.begin (bus);
            const int nv = bus.n;
            double revIn = 0.0, sumOut = 0.0, actSum = 0.0;

            // your voice: one loop into one ring, shared by everyone
            const bool voxOn = voiceReady && voxHold > 0;
            if (voxOn)
            {
                voiceRing.push (loopBuf[(size_t) loopPos]);
                if (++loopPos >= loopLen) loopPos = 0;
            }

            for (int i = 0; i < kMax; ++i)
            {
                auto& m = mem[(size_t) i];
                m.act += ((i < members ? 1.0 : 0.0) - m.act) * kAct;
                actSum += m.act;
                if (m.act < 0.0005) { m.amp *= kAmpOff; continue; }

                // the source: a saw and breath
                m.ph += m.f0Now / sr; if (m.ph >= 1.0) m.ph -= 1.0;
                m.noiseSeed ^= m.noiseSeed << 13; m.noiseSeed ^= m.noiseSeed >> 17; m.noiseSeed ^= m.noiseSeed << 5;
                const double noise = ((m.noiseSeed >> 8) * (1.0 / 16777216.0)) * 2.0 - 1.0;
                const double saw = 2.0 * m.ph - 1.0;
                m.sylEnv += ((m.sylTarget) - m.sylEnv) * (m.sylTarget > m.sylEnv ? kSylUp : kSylDn);
                m.env += (m.envT - m.env) * kEnv;
                const double src = saw * m.av + noise * nScale * m.an;   // (the breath keeps the same level per Hz at any rate)

                double y = m.f[0].process (src) + 0.7 * m.f[1].process (src) + 0.45 * m.f[2].process (src);
                y *= m.env * m.gain * m.act * hush * follow;
                if (voxOn)
                {
                    const double v = m.vSh.process (voiceRing, m.vBaseNow);
                    m.vEnv += (m.vEnvT - m.vEnv) * kEnv;
                    m.vMix += (m.vMixT - m.vMix) * kEnv;
                    y = y * (1.0 - m.vMix) + v * m.vEnv * m.gain * m.act * hush * follow * kVoiceGain;
                }
                m.lpS = m.lpC * m.lpS + (1.0 - m.lpC) * y;
                y = m.lpS;

                if (moving) sk::approach (m.pan, m.tgt, kPan, nv);
                bus.add (y, m.pan);
                revIn += y * m.send;
                sumOut += y * y;
                m.amp = std::max (m.amp * kAmpFall, std::abs (y) * 6.0);
            }
            levelNow = std::max (levelNow * kAmpFall, std::sqrt (sumOut) * 3.0);

            // the room
            double rev[8], rL, rR;
            reverb.processMulti (revIn * 0.3, rev, rL, rR);
            const double rg = roomGain;
            for (auto& r : rev) r *= rg;
            spatial.reverb (bus, rev, rL * 0.5 * rg, rR * 0.5 * rg);

            // (1.14.0) Level and Dry glide, and the crowd is scaled by how many are really singing (members fade in and out),
            // so neither a Level jump nor a Faithful change steps or dips
            if (gNow < 0.0) gNow = gainT;
            gNow += (gainT - gNow) * kGlide;
            if (dryNow < 0.0) dryNow = dryAmt;
            dryNow += (dryAmt - dryNow) * kGlide;
            bus.scaleAll (gNow / std::sqrt (std::max (1.0, actSum)));
            bus.dryL = bus.dryR = 0.0;
            spatial.render (bus, out);
            // the 18 Hz DC filter is on the crowd only: the track passes untouched (1.14.0)
            for (int c = 0; c < 2; ++c) { dcS[(size_t) c] = dcC * dcS[(size_t) c] + (1.0 - dcC) * out[c]; out[c] -= dcS[(size_t) c]; }
            out[0] += inL * dryNow; out[1] += inR * dryNow;
            limiter.process (out, spatial.outputs());
            outLvl = std::max (outLvl * kOutFall, std::abs (out[0]) + std::abs (out[1]));
        }

        void fillView (View& v) const
        {
            v.level = (float) std::min (1.0, outLvl * 1.6);
            v.cycle = (float) cyc;
            v.swell = (float) swellNow;
            v.hush = (float) hush;
            v.root = (float) rootHz;
            v.members = members;
            v.voiceReady = voiceReady; v.analysing = analysing; v.voiceHz = (float) voiceHz; v.voiceAmt = (float) voxAmt;
            v.voiceSec = (float) (loopLen / sr); v.memVersion = memVersion;
            v.analyseFrac = analysing && nHops > 0 ? (float) hopI / (float) nHops : 1.0f;
            for (int i = 0; i < kMax; ++i)
            {
                const auto& m = mem[(size_t) i];
                auto& o = v.m[(size_t) i];
                o.az = (float) m.az; o.rad = (float) m.radius;
                o.amp = (float) std::min (1.0, m.amp * m.act);
                o.wW = (float) m.wW; o.wM = (float) m.wM; o.wC = (float) m.wC;
            }
        }

    private:
        static constexpr int kCtl = 64;   // the control tick at 48 kHz (ctlN keeps its length in time at other rates)
        static constexpr double kTrim = 0.7;

        // the kit's grain pitch shifter with a table for the window (32 of them run at once)
        struct VShift
        {
            double phi = 0.0, inc = 0.0, win = 2000.0;
            void setWindow (double samples) { win = std::max (64.0, samples); }
            void setRatio (double ratio) { inc = (1.0 - ratio) / win; }
            static const std::array<float, 1026>& table()
            {
                static const std::array<float, 1026> t = [] { std::array<float, 1026> a {}; for (int i = 0; i < 1026; ++i) a[(size_t) i] = (float) (0.5 - 0.5 * std::cos (6.283185307179586 * i / 1024.0)); return a; }();
                return t;
            }
            static inline double hann (double p, const float* t) { const double x = p * 1024.0; const int i = (int) x; const double f = x - i; return t[i] + (t[i + 1] - t[i]) * f; }
            inline double process (const sk::Ring& r, double baseDelay)
            {
                double p = phi + inc;
                if (p >= 1.0) p -= 1.0;
                if (p < 0.0) p += 1.0;
                phi = p;
                double p2 = p + 0.33333333; if (p2 >= 1.0) p2 -= 1.0;
                double p3 = p + 0.66666667; if (p3 >= 1.0) p3 -= 1.0;
                const float* t = table().data();
                return (r.read (baseDelay + p * win) * hann (p, t) + r.read (baseDelay + p2 * win) * hann (p2, t) + r.read (baseDelay + p3 * win) * hann (p3, t)) * 0.66666667;
            }
        };

        struct Member
        {
            double rank = 0, rank2 = 0, size = 1, speechF = 120, detune = 0, vibRate = 5, vibPh = 0, vibDepth = 1, ph = 0, swellOff = 0;
            double azBase = 0, az = 0, radius = 0.5, holdT = 8;
            int degree = 0;
            double octave = 0, semiNow = 0, semiTgt = 0;
            double sylT = 0, sylEnv = 0, sylTarget = 0, f0Speech = 120, vowelMix = 0, lead = 0;
            int vowelA = 0, vowelB = 0;
            std::array<sk::Biquad, 3> f;
            std::array<double, 3> ff { 700.0, 1100.0, 2500.0 };
            double f0Now = 120.0, av = 0, an = 0, env = 0, envT = 0, gain = 1.0, act = 0.0, amp = 0.0;
            double wW = 0, wM = 0, wC = 0;
            double lpC = 0.5, lpS = 0.0, send = 0.2;
            unsigned int noiseSeed = 1;
            bool freshPitch = true;
            sk::Pan pan, tgt;
            // your voice
            VShift vSh;
            double vBase = 0.0, vBaseNow = 0.0, vDepth = 0.0, vLfoRate = 0.3, vLfoPh = 0.0, vRatio = 1.0;
            double vEnv = 0.0, vEnvT = 0.0, vMix = 0.0, vMixT = 0.0;
        };

        // Formants (F1, F2, F3) of A, O, U, E, I.
        static void vowelFormants (double pos, double* f)
        {
            static const double tab[5][3] = { { 730, 1090, 2440 }, { 570, 840, 2410 }, { 300, 870, 2240 }, { 530, 1840, 2480 }, { 270, 2290, 3010 } };
            pos = sk::clampd (pos, 0.0, 4.0);
            const int i = std::min (3, (int) pos);
            const double t = pos - i;
            for (int k = 0; k < 3; ++k) f[k] = tab[i][k] + (tab[i + 1][k] - tab[i][k]) * t;
        }

        void control()
        {
            const auto P = [this] (int i) { return (double) prm[(size_t) i]; };
            members = std::max (1, std::min (kMax, (int) std::lround (P (pFaithful))));
            fervour = P (pFervour) * 0.01;
            dist = P (pDistance) * 0.01;
            discord = P (pDiscord) * 0.01;
            const int key = std::max (0, std::min (11, (int) std::lround (P (pKey))));
            scaleIdx = std::max (0, std::min (4, (int) std::lround (P (pScale))));
            vowelPos = P (pVowel) * 0.04;
            period = P (pCadence);
            swellAmt = P (pSwell) * 0.01;
            reactAmt = P (pReact) * 0.01;
            followAmt = P (pFollow) * 0.01;
            voxAmt = P (pVoice) * 0.01;
            if (voiceReady && voxAmt > 0.001) voxHold = 200; else if (voxHold > 0) --voxHold;
            analyseStep (2048 * ctlN / kCtl);   // (the same share of each second at any rate)
            dryAmt = P (pDry) * 0.01;
            gainT = sk::dbToLin (P (pLevel)) * kTrim * 4.2;   // (over the square root of the members singing, in process)
            limiter.setCeiling (sk::dbToLin (P (pCeiling)));
            rootHz = 440.0 * std::pow (2.0, (36.0 + key - 69.0) / 12.0);

            const double dt = (double) ctlN / sr;
            cyc += dt / std::max (1.0, period);
            cyc -= std::floor (cyc);
            swellNow = 0.5 - 0.5 * std::cos (sk::twoPi * cyc);

            // the room: far is bigger, longer and duller
            roomGain = 0.45 + 0.8 * dist;
            reverb.set (0.85 + 1.5 * dist, 1.5 + 4.8 * dist, 5200.0 - 3000.0 * dist, 1.0);

            static const double scales[5][6] = {
                { 0, 7, 12, 0, 7, -5 }, { 0, 3, 7, 10, 12, 5 }, { 0, 1, 3, 7, 8, 12 }, { 0, 2, 3, 7, 8, 11 }, { 0, 1, 2, 6, 7, 13 } };

            const double spreadAz = sk::pi * (1.0 - 0.62 * dist);
            bool placeAgain = snap || std::abs (dist - lastDist) > 1.0e-4;
            lastDist = dist;

            for (int i = 0; i < kMax; ++i)
            {
                auto& m = mem[(size_t) i];
                if (i >= members && m.act < 0.0005) continue;

                // fervour, member by member: 0 whisper, 1 murmur, 2 chant
                const double x = sk::clampd (fervour * 2.0 + (m.rank - 0.5) * 0.9, 0.0, 2.0);
                m.wW = std::max (0.0, 1.0 - x);
                m.wM = std::max (0.0, 1.0 - std::abs (x - 1.0));
                m.wC = std::max (0.0, x - 1.0);

                // chant pitch: a note of the scale, wandering slowly
                m.holdT -= dt;
                if (m.holdT <= 0.0)
                {
                    m.holdT = rng.range (0.6, 1.4) * std::max (4.0, period) * (0.5 + rng.uni());
                    m.degree = rng.below (6);
                    if (rng.chance (0.18 + 0.5 * discord)) m.degree = rng.below (6);
                }
                const double leak = discord * 1.6 * (m.detune);   // strays off the scale
                m.semiTgt = scales[scaleIdx][m.degree] + m.octave + (discord > 0.5 && m.rank2 > 0.75 ? leak : 0.0);
                if (m.freshPitch) { m.semiNow = m.semiTgt; m.freshPitch = false; }
                m.semiNow += (m.semiTgt - m.semiNow) * 0.02;
                m.vibPh += dt * m.vibRate; m.vibPh -= std::floor (m.vibPh);
                const double vib = m.vibDepth * (0.12 + 0.35 * fervour) * sk::sin01 (m.vibPh);
                const double cents = m.detune * (6.0 + 45.0 * discord);
                const double fChant = rootHz * std::pow (2.0, (m.semiNow + vib + cents * 0.01) / 12.0);

                // murmur: syllables
                m.sylT -= dt;
                if (m.sylT <= 0.0)
                {
                    const bool speak = m.sylTarget < 0.5 ? rng.chance (0.75) : rng.chance (0.12);
                    if (speak)
                    {
                        m.sylTarget = 1.0; m.sylT = rng.range (0.07, 0.24);
                        m.vowelA = rng.below (5); m.vowelB = rng.below (5); m.vowelMix = rng.uni();
                        m.f0Speech = m.speechF * rng.range (0.85, 1.25);
                    }
                    else { m.sylTarget = 0.0; m.sylT = rng.range (0.05, 0.55); }
                }

                // source mix
                const double chantFrac = m.wC;
                m.f0Now = std::exp (std::log (m.f0Speech) * (1.0 - chantFrac) + std::log (fChant) * chantFrac);
                m.av = m.wM * 0.85 + m.wC * 1.0;
                m.an = m.wW * 1.0 + m.wM * 0.28 + m.wC * 0.10;
                const double sw = std::pow (0.5 - 0.5 * std::cos (sk::twoPi * sk::frac (cyc + 0.3 * m.swellOff)), 1.25);
                const double sustain = (1.0 - swellAmt) + swellAmt * sw;
                m.envT = (m.wW * m.sylEnv * 1.0 + m.wM * m.sylEnv * 1.0 + m.wC * sustain) * (0.35 + 0.65 * (0.4 + 0.6 * (m.wC + m.wM * 0.5 + m.wW * 0.3)));
                m.gain = (m.wW * 1.7 + m.wM * 1.1 + m.wC * 1.0);

                // your voice: their note over the voice's pitch (folded near it), then their own octave
                if (voiceReady && voxHold > 0)
                {
                    double r = fChant / (voiceHz > 0.0 ? voiceHz : rootHz);
                    while (r < 0.75) r *= 2.0;
                    while (r >= 1.5) r *= 0.5;
                    // low and creepy: everyone sings at least an octave under the recording, none above it
                    r *= 0.5 * std::pow (2.0, std::min (0.0, m.octave) / 12.0);
                    m.vRatio += (r - m.vRatio) * (snap ? 1.0 : 0.1);
                    m.vSh.setWindow (0.05 * sr);
                    m.vSh.setRatio (m.vRatio);
                    m.vLfoPh += dt * m.vLfoRate; m.vLfoPh -= std::floor (m.vLfoPh);
                    m.vBaseNow = m.vBase + m.vDepth * sk::sin01 (m.vLfoPh);
                    m.vEnvT = voxAmt * (m.wC * sustain + 0.7 * m.wM * m.sylEnv) * (0.35 + 0.65 * (0.4 + 0.6 * (m.wC + m.wM * 0.5 + m.wW * 0.3)));
                    m.vMixT = voxAmt * std::min (1.0, m.wC + 0.7 * m.wM);
                }
                else { m.vEnvT = 0.0; m.vMixT = 0.0; }

                // distance of this person
                const double r = sk::clampd (dist * (0.55 + 0.9 * m.rank2), 0.0, 1.0);
                m.radius = r;
                const double dg = std::pow (1.0 - 0.82 * r, 1.25);
                m.gain *= dg;
                m.lpC = sk::lpCoef (17000.0 - 15500.0 * r, sr);
                m.send = 0.10 + 0.9 * r;

                // formants: the chosen vowel for chant, a random pair for speech
                double fa[3], fb[3], fv[3];
                vowelFormants (vowelPos + (m.size - 1.0) * 0.2, fa);
                vowelFormants ((double) m.vowelA, fb);
                double fc[3]; vowelFormants ((double) m.vowelB, fc);
                for (int k = 0; k < 3; ++k)
                {
                    const double speech = fb[k] + (fc[k] - fb[k]) * m.vowelMix;
                    fv[k] = (speech * (1.0 - chantFrac) + fa[k] * chantFrac) * m.size;
                    m.ff[(size_t) k] += (fv[k] - m.ff[(size_t) k]) * 0.35;
                }
                const double q = 10.0 - 6.0 * m.wW;
                m.f[0].bandpass (sr, m.ff[0], q);
                m.f[1].bandpass (sr, m.ff[1], q * 1.2);
                m.f[2].bandpass (sr, m.ff[2], q * 1.4);

                // where they stand
                if (placeAgain || snap || moving)
                {
                    m.az = sk::wrapPi (m.azBase * spreadAz / sk::pi);
                    const double stereoPan = std::sin (m.az) * (1.0 - 0.3 * dist);
                    spatial.placePan (m.tgt, m.az, 0.0, stereoPan);
                    if (snap) m.pan = m.tgt;
                }
            }
            moving = placeAgain || moveTicks > 0;
            moveTicks = placeAgain ? 120 : std::max (0, moveTicks - 1);
            snap = false;
        }

        //----------------------------------------------------------------------
        // your voice: find the steadiest stretch and make it a loop (in small steps)
        static constexpr int kMaxHops = 1100;
        static constexpr double kVoiceGain = 0.4;

        void startAnalysis()
        {
            voiceReady = false; analysing = false; hopI = 0; aPos = 0; loopLen = 0; voiceHz = 0.0;
            aStage = 0; hIn = 0; hE = 0.0;
            const int n = std::min ((int) mMeta[0], cap);
            if (mMeta[2] <= 0.0f || n < (int) (0.08 * sr)) return;
            hop = std::max (64, (int) (0.02 * sr));
            aN = n;
            nHops = std::min (kMaxHops, aN / hop);
            yin.prepare (sr);
            analysing = true;
        }

        // (1.14.0) all of the analysis and the loop-making runs a little per control tick, in stages, with the same results as before:
        // it used to finish its last hop and build the loop inside one tick (20 ms of work at 192 kHz)
        void analyseStep (int budget)
        {
            int done = 0;
            while (analysing && done < budget)
            {
                switch (aStage)
                {
                    case 0:   // level and YIN pitch, hop by hop (a hop may be split across ticks)
                    {
                        if (hopI >= nHops) { aStage = 1; sI = 0; bestScore = -1.0; best = 0; W = std::min (nHops, 40); if (nHops < 5) sI = nHops; break; }
                        const float* a = mAudio.data() + aPos;
                        const int k = std::min (hop - hIn, std::max (1, budget - done));
                        for (int i = hIn; i < hIn + k; ++i) { const double x = a[i]; hE += x * x; yin.push (x); }
                        hIn += k; done += k;
                        if (hIn >= hop)
                        {
                            hRms[(size_t) hopI] = (float) std::sqrt (hE / hop);
                            hF0[(size_t) hopI] = yin.voiced && yin.f0 > 40.0 ? (float) yin.f0 : 0.0f;
                            aPos += hop; ++hopI; hIn = 0; hE = 0.0;
                        }
                        break;
                    }
                    case 1:   // the steadiest, most voiced stretch
                    {
                        if (sI + W > nHops || nHops < 5) { loopSetup(); break; }
                        const int s = sI++;
                        double m = 0.0, v2 = 0.0, lm = 0.0, lv = 0.0; int vc = 0;
                        for (int h = s; h < s + W; ++h) m += hRms[(size_t) h];
                        m /= W;
                        for (int h = s; h < s + W; ++h)
                        {
                            const double d = hRms[(size_t) h] - m; v2 += d * d;
                            if (hF0[(size_t) h] > 0.0f) { lm += std::log2 ((double) hF0[(size_t) h]); ++vc; }
                        }
                        if (vc > 0) lm /= vc;
                        for (int h = s; h < s + W; ++h)
                            if (hF0[(size_t) h] > 0.0f) { const double d = std::log2 ((double) hF0[(size_t) h]) - lm; lv += d * d; }
                        const double cv = m > 1.0e-6 ? std::sqrt (v2 / W) / m : 9.0;
                        const double sd = vc > 1 ? std::sqrt (lv / vc) : 1.0;
                        const double vf = (double) vc / W;
                        const double score = std::sqrt (m + 1.0e-6) * (0.15 + vf) / (0.15 + cv + 4.0 * sd);
                        if (score > bestScore) { bestScore = score; best = s; }
                        done += 6 * W + 64;
                        break;
                    }
                    case 2:   // the tail slides in phase to meet the head: one lag at a time
                    {
                        if (dI > dHi) { aStage = 3; bI = 0; bMean = 0.0; break; }
                        const float* in = mAudio.data();
                        double c = 0.0;
                        for (int i = 0; i < X; i += 4) c += (double) in[a0 + i] * (double) in[a0 + N + dI + i];
                        if (c > bestC) { bestC = c; dBest = dI; }
                        ++dI; done += X / 64 + 1;   // (cheap per lag: a strided dot product)
                        break;
                    }
                    case 3:   // the loop: the head crossfaded with the slid tail
                    {
                        const float* in = mAudio.data();
                        const int e = std::min (N, bI + std::max (64, budget - done));
                        for (int i = bI; i < e; ++i)
                        {
                            double x = in[a0 + i];
                            if (i < X)
                            {
                                const double u = ((double) i + 0.5) / (double) X;
                                x = x * std::sin (u * 1.5707963267948966) + (double) in[a0 + N + dBest + i] * std::cos (u * 1.5707963267948966);
                            }
                            loopBuf[(size_t) i] = (float) x; bMean += x;
                        }
                        done += 4 * (e - bI); bI = e;
                        if (bI >= N) { bMean /= std::max (1, N); aStage = 4; bI = 0; bE = 0.0; }
                        break;
                    }
                    case 4:   // no DC
                    {
                        const int e = std::min (N, bI + std::max (64, budget - done));
                        for (int i = bI; i < e; ++i) { loopBuf[(size_t) i] -= (float) bMean; bE += (double) loopBuf[(size_t) i] * loopBuf[(size_t) i]; }
                        done += e - bI; bI = e;
                        if (bI >= N) { bG = bE > 1.0e-12 ? 0.25 / std::sqrt (bE / N) : 0.0; aStage = 5; bI = 0; }
                        break;
                    }
                    default:  // to a set level, then ready
                    {
                        const int e = std::min (N, bI + std::max (64, budget - done));
                        for (int i = bI; i < e; ++i) loopBuf[(size_t) i] = (float) std::max (-1.5, std::min (1.5, loopBuf[(size_t) i] * bG));
                        done += e - bI; bI = e;
                        if (bI >= N) { loopLen = std::max (1, N); loopPos = 0; voiceReady = bG > 0.0; analysing = false; }
                        break;
                    }
                }
            }
        }

        // the stretch is chosen: its pitch, and where the loop's crossfade search runs
        void loopSetup()
        {
            a0 = nHops >= 5 ? best * hop : 0;
            const int Lw = nHops >= 5 ? W * hop : aN;
            voiceHz = 0.0;
            if (nHops >= 5)
            {
                std::array<float, 64> fv {}; int nf = 0;
                for (int h = best; h < best + W && nf < 64; ++h) if (hF0[(size_t) h] > 0.0f) fv[(size_t) nf++] = hF0[(size_t) h];
                if (nf >= W / 4) { std::sort (fv.begin(), fv.begin() + nf); voiceHz = fv[(size_t) (nf / 2)]; }
            }
            X = (int) (Lw * 0.3); N = Lw - X;
            dBest = 0; bestC = -1.0e30; dI = 1; dHi = 0;
            if (X > 64 && voiceHz > 0.0)
            {
                const int dmax = std::min ((int) (1.5 * sr / voiceHz), (int) (0.02 * sr));
                dHi = std::min (dmax, aN - (a0 + Lw));
                dI = -std::min (dmax, N - X > 0 ? N - X : 0);
            }
            aStage = 2;
        }

        //======================================================================
        double sr = 48000.0;
        int cap = 0, memVersion = 0, nHops = 0, hopI = 0, aPos = 0, aN = 0, hop = 960, loopLen = 0, loopPos = 0, voxHold = 0;
        bool voiceReady = false, analysing = false;
        double voiceHz = 0.0, voxAmt = 1.0;
        std::vector<float> mAudio, mMeta, loopBuf, hRms, hF0;
        int aStage = 0, hIn = 0, sI = 0, W = 1, best = 0, a0 = 0, X = 0, N = 0, dI = 1, dHi = 0, dBest = 0, bI = 0;
        double hE = 0.0, bestScore = -1.0, bestC = -1.0e30, bMean = 0.0, bE = 0.0, bG = 0.0;
        sk::Ring voiceRing;
        sk::Yin yin;
        int ctl = 0, members = 12, scaleIdx = 0, moveTicks = 0;
        bool snap = true, moving = false;
        std::array<float, kNumParams> prm {};
        std::array<Member, kMax> mem;
        double fervour = 0.55, dist = 0.35, discord = 0.25, vowelPos = 1.0, period = 14.0, swellAmt = 0.55, reactAmt = 0.0, followAmt = 0.0, follow = 1.0;
        double dryAmt = 1.0, outGain = 0.5, rootHz = 73.4, roomGain = 0.6, cyc = 0.0, swellNow = 0.0, lastDist = -1.0;
        double hush = 1.0, levelNow = 0.0, outLvl = 0.0, dcC = 0.999;
        double kAct = 0.0006, kHush = 0.0008, kFollow = 0.0015, kSylUp = 0.0016, kSylDn = 0.0007, kEnv = 0.0012, kPan = 0.003;
        double kAmpFall = 0.9997, kAmpOff = 0.99, kOutFall = 0.9996, kGlide = 0.001, gainT = 1.0, gNow = -1.0, dryNow = -1.0;
        int ctlN = kCtl;
        double nScale = 1.0;
        std::array<double, 2> dcS {};
        sk::Env envIn;
        sk::Fdn8 reverb;
        sk::Limiter limiter;
        sk::Spatial spatial;
        sk::Bus bus;
        sk::Rng rng;
    };
}
