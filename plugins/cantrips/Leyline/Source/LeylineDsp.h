#pragma once

// Leyline DSP: a simplified, look-ahead voice leveler. You set a loudness; every
// voice is brought to it before it plays.
//
//   Delay   - the audio is held back by the Look-ahead (150, 300 or 600 ms); the
//             analysis runs on the undelayed input, so it always knows the next
//             Look-ahead of sound before that sound is heard.
//   Frames  - 10 ms frames of K-weighted power (BS.1770 filters, both channels
//             summed). Speech = a frame 8 dB over the noise floor (minimum
//             statistics over 4 s) and over -62 LUFS. Pauses never count.
//   Loudness- the power mean of the speech frames in the coming Look-ahead,
//             blended (by Speed) with a one second memory of the phrase so far (dropped
//             when the level jumps after a short gap: another speaker), plus a small fixed
//             correction so a whole take reads Level on a BS.1770 meter.
//             Fewer than a fifth of the window being speech (a breath, the
//             tail of a word) changes nothing: the gain holds.
//   Gain    - Strength x (Level - loudness), limited to +-Range, in dB. It cuts
//             quickly (a loud phrase is already turned down as it arrives) and
//             lifts slowly while speech is playing, but in a pause it moves at
//             once, so the level is set before the next phrase and never swells
//             under a word. A pause never sits higher than the whole line before it asked for.
//   Output  - gain, Output, then a look-ahead limiter at the Ceiling. With
//             Strength 0 the output is the input delayed, bit for bit.
//   Hear Original - the delayed input, for comparing (10 ms crossfade).
//
// Latency = Look-ahead + the limiter's 1.5 ms (changing Look-ahead restarts the
// delay: a short gap while it fills).

#include "SkDsp.h"
#include "SkSpatial.h"
#include "LeylineParams.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace lyl
{
    // ITU-R BS.1770 K-weighting for any sample rate (shelf, then high-pass).
    struct KWeight
    {
        sk::Biquad shelf, hp;
        void prepare (double sr)
        {
            {
                const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
                const double K = std::tan (sk::pi * f0 / sr), Vh = std::pow (10.0, G / 20.0), Vb = std::pow (Vh, 0.4996667741545416);
                const double a0 = 1.0 + K / Q + K * K;
                shelf.b0 = (Vh + Vb * K / Q + K * K) / a0; shelf.b1 = 2.0 * (K * K - Vh) / a0; shelf.b2 = (Vh - Vb * K / Q + K * K) / a0;
                shelf.a1 = 2.0 * (K * K - 1.0) / a0; shelf.a2 = (1.0 - K / Q + K * K) / a0;
            }
            {
                const double f0 = 38.13547087602444, Q = 0.5003270373238773;
                const double K = std::tan (sk::pi * f0 / sr), a0 = 1.0 + K / Q + K * K;
                hp.b0 = 1.0; hp.b1 = -2.0; hp.b2 = 1.0;
                hp.a1 = 2.0 * (K * K - 1.0) / a0; hp.a2 = (1.0 - K / Q + K * K) / a0;
            }
            reset();
        }
        void reset() { shelf.reset(); hp.reset(); }
        inline double process (double x) { return hp.process (shelf.process (x)); }
    };

    class Dsp
    {
    public:
        static constexpr bool kMonoAsStereo = true;    // a mono track comes in as a pair (SkProcessor.h): the right side was silent
        struct View
        {
            float gain = 0;        // dB being applied now
            float inDb = -120;     // loudness of what is playing now, before the gain (LUFS, 40 ms)
            float outDb = -120;    // the same after the gain
            float ahead = -120;    // loudness it is aiming for the coming audio (-120: none heard)
            float level = -20;     // the Level set
            float floorDb = -120;  // the noise floor it has measured
            float lookMs = 300;
            int   speech = 0;      // 1 while speech is playing
            float shortBy = 0;     // dB Range keeps the coming audio away from Level (0: none)
            int   hearing = 0;     // 1 while a phrase is in the look-ahead window
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            frameLen = std::max (16, (int) std::lround (sr * 0.01));
            maxLa = (int) std::lround (kLookSeconds[kMaxLookIndex] * sr) + 4;
            dl.assign ((size_t) maxLa + 2, 0.0); dr.assign ((size_t) maxLa + 2, 0.0);
            for (auto& k : kw) k.prepare (sr);
            limiter.prepare (sr);
            cOutSmooth = sk::timeCoef (0.010, sr);
            frameDtCoefMem = 1.0 - std::exp (-0.010 / 1.0);
            setLook (curLook);
            dirty = true;
            reset();
        }

        void reset()
        {
            std::fill (dl.begin(), dl.end(), 0.0); std::fill (dr.begin(), dr.end(), 0.0);
            wp = 0;
            for (auto& k : kw) k.reset();
            limiter.reset();
            acc = 0.0; accN = 0;
            frame = 0;
            pw.fill (0.0); act.fill (0); es.fill (-120.0); lineP = 0.0; lineN = 0; turnAt = 0; shortBy = 0.0; quietAt = frame; soundLen = 0; wasSound = false;
            p1 = p2 = 0.0; filled = false; phraseStart = 0;
            blockMin.fill (0.0); curMin = 1.0e9; blockCount = 0; blockPos = 0;
            floorDb = 0.0;
            memValid = false; memP = 0.0; inGap = 1000000;
            g = 0.0; tg = 0.0; playActive = false; haveWindow = false; aheadDb = -120.0;
            cOut = tOut; cOrig = tOrig;
        }

        int getLatencySamples() const { return la + limiter.latency(); }
        int maxLatencySamples() const { return maxLa + limiter.latency(); }

        void setOutput (sk::OutMode, double) {}
        void regenerate (unsigned int) {}
        void command (int) {}

        //======================================================================
        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;
            dirty = false;

            const int look = std::max (0, std::min (kMaxLookIndex, (int) std::lround (v[pLook])));
            if (look != curLook) { setLook (look); resetDelay(); }

            level = v[pLevel];
            strength = v[pStrength] / 100.0;
            range = v[pRange];
            speed = v[pSpeed] / 100.0;
            const double scale = 2.0 - 1.5 * speed;   // slow 2.0 ... fast 0.5 (the lift and the cut)
            cCut = sk::timeCoef (0.030 * scale, sr);
            cLift = sk::timeCoef (0.150 * scale, sr);
            cPause = sk::timeCoef (0.035, sr);
            mixNow = 0.3 + 0.7 * speed;   // how much the coming window counts against the phrase so far
            {   // the engine's measure against a BS.1770 meter on speech, by Look-ahead and Speed (0, 25, 50, 75, 100 %)
                static constexpr double kT[3][5] = { { -0.29, -0.75, -1.06, -1.22, -1.11 }, { -0.11, -0.43, -0.62, -0.65, -0.48 }, { 0.03, -0.14, -0.22, -0.20, -0.06 } };
                const double q = std::max (0.0, std::min (4.0, speed * 4.0)); const int a = std::min (3, (int) q);
                trim = kT[curLook][a] + (q - a) * (kT[curLook][a + 1] - kT[curLook][a]);
            }
            tOut = sk::dbToLin (v[pOutput]);
            tOrig = v[pOriginal] > 0.5f ? 1.0 : 0.0;
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));
        }


        // Surround (Multi below): the front pair's engine hears every pair and sets one gain; the other pairs only delay and apply it.
        double extraPower = 0.0;   // set before process (): the K-weighted power of the other pairs this sample
        double lastGain = 1.0;     // the linear gain process () applied to its pair
        inline double detectPower (double inL, double inR) { const double kl = kw[0].process (inL), kr = kw[1].process (inR); return kl * kl + kr * kr; }
        inline void applyLinked (double inL, double inR, double gain, double* out)
        {
            dl[(size_t) wp] = inL; dr[(size_t) wp] = inR;
            int rp = wp - la; if (rp < 0) rp += (int) dl.size();
            const double xl = dl[(size_t) rp], xr = dr[(size_t) rp];
            if (++wp >= (int) dl.size()) wp = 0;
            double io[2] = { xl * gain, xr * gain };
            limiter.process (io, 2);
            out[0] = io[0]; out[1] = io[1];
            for (int i = 2; i < sk::MaxOut; ++i) out[i] = 0.0;
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            // delay line
            dl[(size_t) wp] = inL; dr[(size_t) wp] = inR;
            int rp = wp - la; if (rp < 0) rp += (int) dl.size();
            const double xl = dl[(size_t) rp], xr = dr[(size_t) rp];
            if (++wp >= (int) dl.size()) wp = 0;

            // detector (on the undelayed input)
            const double kl = kw[0].process (inL), kr = kw[1].process (inR);
            acc += kl * kl + kr * kr + extraPower;   // (extraPower: the other channel pairs' power in a surround track, 0 otherwise)
            if (++accN >= frameLen) { endFrame(); acc = 0.0; accN = 0; }

            // gain, in dB, smoothed toward the target
            const double c = tg < g ? (playActive ? cCut : cPause) : (playActive ? cLift : cPause);
            g = tg + (g - tg) * c;
            if (std::abs (g - tg) < 1.0e-7) g = tg;
            const double lin = g == 0.0 ? 1.0 : std::exp (g * 0.11512925464970229);

            cOut += (tOut - cOut) * (1.0 - cOutSmooth);
            cOrig += (tOrig - cOrig) * (1.0 - cOutSmooth);
            const double m = (1.0 - cOrig) * lin + cOrig;
            lastGain = m * cOut;
            double io[2] = { xl * m * cOut, xr * m * cOut };
            limiter.process (io, 2);
            out[0] = io[0]; out[1] = io[1];
            for (int i = 2; i < sk::MaxOut; ++i) out[i] = 0.0;
        }

        void fillView (View& vw) const
        {
            vw.gain = (float) g;
            const double p = playingPower (4);
            vw.inDb = (float) dbOf (p);
            vw.outDb = (float) (dbOf (p) + g);
            vw.ahead = (float) aheadDb;
            vw.level = (float) level;
            vw.floorDb = (float) floorDb;
            vw.lookMs = (float) (1000.0 * la / sr);
            vw.speech = playActive ? 1 : 0;
            vw.hearing = haveWindow ? 1 : 0;
            vw.shortBy = (float) shortBy;
        }

    private:
        static constexpr int HF = 128;   // frames kept (a power of two; the longest look-ahead is 60)
        static constexpr int kBlocks = 8, kBlockFrames = 50;
        static constexpr int kShortGap = 10;             // frames of pause (0.1 s) after which a level jump is another speaker
        static constexpr double kNewVoiceDb = 5.0;       // and how big that jump is

        static double dbOf (double p) { return 10.0 * std::log10 (p + 1.0e-12) - 0.691; }

        double gainFor (double loudness) const { return std::max (-range, std::min (range, strength * (level - loudness))); }

        void setLook (int look)
        {
            curLook = look;
            la = std::max (1, (int) std::lround (kLookSeconds[look] * sr));
            laFrames = std::max (4, (int) std::lround ((double) la / frameLen));
        }
        void resetDelay()
        {
            std::fill (dl.begin(), dl.end(), 0.0); std::fill (dr.begin(), dr.end(), 0.0);
            pw.fill (0.0); act.fill (0); es.fill (-120.0); lineP = 0.0; lineN = 0; turnAt = 0; shortBy = 0.0; quietAt = frame; soundLen = 0; wasSound = false;
            memValid = false; haveWindow = false; playActive = false; inGap = 1000000; phraseStart = frame;
        }

        // power of the last n frames at the playing position (the frame laFrames behind the newest)
        double playingPower (int n) const
        {
            double s = 0.0;
            for (int i = 0; i < n; ++i) s += pw[(size_t) ((frame - laFrames - i) & (HF - 1))];
            return s / n;
        }

        void endFrame()
        {
            const double p = acc / frameLen;
            ++frame;
            pw[(size_t) (frame & (HF - 1))] = p;
            const double pS = (p + p1 + p2) / 3.0;
            p2 = p1; p1 = p;
            const double eS = dbOf (pS);

            // noise floor: the minimum of the smoothed level over the last four seconds
            curMin = std::min (curMin, eS);
            if (++blockCount >= kBlockFrames)
            {
                blockMin[(size_t) blockPos] = curMin;
                blockPos = (blockPos + 1) % kBlocks;
                curMin = 1.0e9; blockCount = 0;
                if (! filled && blockPos == 0) filled = true;
            }
            double fl = curMin;
            for (int b = 0; b < kBlocks; ++b)
                if (filled || b < blockPos) fl = std::min (fl, blockMin[(size_t) b]);
            floorDb = std::max (-100.0, fl);

            es[(size_t) (frame & (HF - 1))] = eS;
            const double gate = std::max (-62.0, floorDb + 8.0);
            const bool a = eS > gate;
            act[(size_t) (frame & (HF - 1))] = a ? 1 : 0;
            // a file cut tight on the sound has no pause before it, so its first frames passed for the floor; the silence after it is in the
            // look-ahead before they play, so frames that now stand well clear of the floor (6 dB over the gate) count after all. Only in the
            // first second of a sound: room tone that has run longer and is cut to silence is not a word
            bool late = false;
            if (eS <= -62.0) { if (wasSound) soundLen = frame - quietAt; wasSound = false; quietAt = frame; }
            else { wasSound = true; soundLen = frame - quietAt; }
            for (int i = 1; i < laFrames && soundLen <= 100; ++i)
            {
                const size_t k = (size_t) ((frame - i) & (HF - 1));
                if (! act[k] && es[k] > gate + 6.0) { act[k] = 1; late = true; }
            }

            // a new phrase after a pause: forget the phrase before it
            if (a)
            {
                if (inGap >= 50) { memValid = false; phraseStart = frame; lineP = 0.0; lineN = 0; }
                if (inGap >= kShortGap) turnAt = frame;
                inGap = 0;
            }
            else if (inGap < 1000000) ++inGap;

            // the frame that has just reached the output joins the phrase memory
            const long long m = frame - laFrames;
            if (m > 0 && m >= phraseStart && act[(size_t) (m & (HF - 1))])
            {
                const double pm = pw[(size_t) (m & (HF - 1))];
                if (memValid) memP += (pm - memP) * frameDtCoefMem; else { memP = pm; memValid = true; }
                lineP += pm; ++lineN;
            }
            playActive = m > 0 && act[(size_t) (m & (HF - 1))] != 0;

            // the coming look-ahead: speech frames in (m, frame]
            int nA = 0; double sum = 0.0;
            for (int i = 0; i < laFrames; ++i)
            {
                const size_t k = (size_t) ((frame - i) & (HF - 1));
                if (act[k]) { ++nA; sum += pw[k]; }
            }
            haveWindow = nA >= std::max (3, laFrames / 5);
            if (haveWindow && (inGap < kShortGap || late))   // (a phrase that is running out is set already: its fading end must not raise the pause)
            {
                const double pf = sum / nA;
                // the level jumps after a short break: someone else speaks, the one before is forgotten
                if (memValid && turnAt > m && std::abs (dbOf (pf) - dbOf (memP)) > kNewVoiceDb) { memP = pf; lineP = 0.0; lineN = 0; phraseStart = turnAt; }
                const double P = memValid ? mixNow * pf + (1.0 - mixNow) * memP : pf;
                aheadDb = dbOf (P) + trim;
                tg = gainFor (aheadDb);
                shortBy = std::max (0.0, std::abs (strength * (level - aheadDb)) - range);
            }
            else if (! haveWindow)
            {
                aheadDb = -120.0;   // (the gain holds; in a pause at most at the whole line's gain, not at what its last fading word asked for)
                if (! playActive && lineN > 0) tg = std::min (tg, gainFor (dbOf (lineP / (double) lineN) + trim));
            }
        }

        double sr = 48000.0;
        int frameLen = 480, la = 14400, laFrames = 30, maxLa = 28804, curLook = 1;
        std::vector<double> dl, dr;
        int wp = 0;
        std::array<KWeight, 2> kw;
        sk::Limiter limiter;
        double acc = 0.0; int accN = 0;
        long long frame = 0;
        std::array<double, HF> pw {};
        std::array<unsigned char, HF> act {};
        std::array<double, HF> es {};                              // the smoothed level each frame was judged by
        double lineP = 0.0; long long lineN = 0, turnAt = 0;       // the line playing: its power summed, its frames; where the last short gap ended
        long long quietAt = 0, soundLen = 0; bool wasSound = false;   // the last silent frame; how long the sound after it is or was
        double trim = 0.0, shortBy = 0.0;
        double p1 = 0.0, p2 = 0.0;
        std::array<double, kBlocks> blockMin {};
        double curMin = 1.0e9; int blockCount = 0, blockPos = 0; bool filled = false;
        double floorDb = 0.0;
        bool memValid = false; double memP = 0.0, frameDtCoefMem = 0.01; int inGap = 1000000; long long phraseStart = 0;
        double g = 0.0, tg = 0.0; bool playActive = false, haveWindow = false; double aheadDb = -120.0;
        double level = -20.0, strength = 1.0, range = 12.0, speed = 0.5, mixNow = 0.65;
        double cCut = 0.99, cLift = 0.99, cPause = 0.99, cOutSmooth = 0.99;
        double tOut = 1.0, cOut = 1.0, tOrig = 0.0, cOrig = 0.0;
        std::array<float, kNumParams> last {};
        bool dirty = true;
    };

    // Surround: the front pair's engine (the leveler) hears every channel except the LFE and sets one gain, and every other pair
    // (C, LFE, Ls Rs, Lsr Rsr) is delayed by the same look-ahead and gets that gain, so the balance of the mix is kept. Stereo and mono are the bare engine.
    class Multi
    {
    public:
        using View = Dsp::View;
        static constexpr bool kMonoAsStereo = true;   // (SkProcessor.h asks this class, not Dsp) a mono track plays on both sides
        static constexpr int kPairs = 5;   // (L R) (C) (LFE) (Ls Rs) (Lsr Rsr)

        void prepare (double sr) { for (auto& e : eng) e.prepare (sr); }
        void reset() { for (auto& e : eng) e.reset(); }
        void setParams (const float* v) { for (auto& e : eng) e.setParams (v); }
        void regenerate (unsigned int) {}
        void setOutput (sk::OutMode, double) {}
        void command (int) {}
        int getLatencySamples() const { return eng[0].getLatencySamples(); }
        int maxLatencySamples() const { return eng[0].maxLatencySamples(); }
        void fillView (View& v) const { eng[0].fillView (v); }

        inline void processMulti (const double* in, int numIn, double* out)
        {
            const int n = numIn >= 8 ? 8 : (numIn >= 6 ? 6 : std::max (1, std::min (2, numIn)));
            const int pairs = n >= 8 ? 5 : (n >= 6 ? 4 : 1);
            static const int a[kPairs] = { 0, 2, 3, 4, 6 }, b[kPairs] = { 1, -1, -1, 5, 7 };
            double o[8] = {}, ev[sk::MaxOut];
            double extra = 0.0;
            for (int p = 1; p < pairs; ++p)
                if (p != 2) extra += (p == 3 ? 1.41 : 1.0) * eng[(size_t) p].detectPower (in[a[p]], b[p] >= 0 ? in[b[p]] : 0.0);   // (a mono slot counts once; the sides count 1.41 as in BS.1770; the LFE is not measured)
            eng[0].extraPower = extra;
            eng[0].process (in[0], n >= 2 ? in[1] : in[0], ev);
            o[0] = ev[0]; if (n >= 2) o[1] = ev[1];
            const double g = eng[0].lastGain;
            for (int p = 1; p < pairs; ++p)
            {
                const double l = in[a[p]], r = b[p] >= 0 ? in[b[p]] : l;
                eng[(size_t) p].applyLinked (l, r, g, ev);
                o[a[p]] = ev[0];
                if (b[p] >= 0) o[b[p]] = ev[1];
            }
            for (int k = 0; k < 8; ++k) out[k] = k < n ? o[k] : 0.0;
        }
        void process (double inL, double inR, double* out) { const double i2[2] = { inL, inR }; processMulti (i2, 2, out); }

        Dsp& engine (int p) { return eng[(size_t) p]; }

    private:
        std::array<Dsp, kPairs> eng;
    };
}
