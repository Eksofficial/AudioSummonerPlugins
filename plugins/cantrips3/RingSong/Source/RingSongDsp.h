#pragma once

// Ring-song DSP (2.0, Murmur): after each phrase you speak, whispered echoes of it come back
// behind you, stretched, some of them backwards, in a stone room. No pitch tracking.
//
//   Whisper  - the mid signal is whispered as it comes in: 14 band-pass bands (120 Hz to 7.5 kHz),
//              each band's envelope drives band-limited noise (the shape of your words, none of
//              your pitch), mixed with your own voice by Whisper.
//   Phrases  - a level follower finds where you start and, after Pause of quiet, where you stop
//              (at most 8 s). The whispered phrase is copied to a bank.
//   Echoes   - up to 8 voices read the bank at 1/Stretch of its speed (each a little different),
//              with overlap-added grains so the pitch of the breath does not change, some of them
//              backwards (Reverse), each starting a little after the last, each in its own place
//              (Spread). One murmur at a time: a new phrase fades the old murmur out.
//   Room     - a 4-line feedback delay network (Householder mix, damped by Tone) whose ring time is Room.
//   Output   - dry x Dry + murmur x Murmur, Output, a look-ahead limiter at the Ceiling.
// The traits of the echoes (stretch, order of play, start, place) come from the seed (regenerate).

#include "SkDsp.h"
#include "SkSpatial.h"
#include "RingSongParams.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace rsg
{
    constexpr int kBands = 14, kMaxVoices = 8;
    constexpr double kLoHz = 120.0, kHiHz = 7500.0, kQ = 3.5, kMaxPhrase = 8.0;
    constexpr double kCal = 6.58;   // set from tests/t_rsg.cpp: the whisper keeps the level of the voice it came from

    class Dsp
    {
    public:
        struct View
        {
            std::array<float, kMaxVoices> voice {};   // 0..1: how loudly each echo is whispering now
            std::array<float, kMaxVoices> pan {};     // -1 left .. 1 right (after Spread)
            float choir = 0;                          // 0..1: the murmur
            float dry = 0;                            // 0..1
            int   voices = 5;
        };

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            for (int k = 0; k < kBands; ++k)
            {
                fc[(size_t) k] = kLoHz * std::pow (kHiHz / kLoHz, (double) k / (kBands - 1));
                nrm[(size_t) k] = std::sqrt (kQ * sr / (sk::pi * fc[(size_t) k]));
                ana[(size_t) k].bandpass (sr, fc[(size_t) k], kQ);
                syn[(size_t) k].bandpass (sr, fc[(size_t) k], kQ);
            }
            envA = sk::timeCoef (0.004, sr); envR = sk::timeCoef (0.030, sr);
            lvA = sk::timeCoef (0.005, sr); lvR = sk::timeCoef (0.040, sr);
            cap = (size_t) (kMaxPhrase * sr) + 8;
            bank.assign (cap, 0.0f); rec.assign (cap, 0.0f);
            grainLen = std::max (64, (int) std::lround (0.09 * sr));
            win.assign ((size_t) grainLen, 0.0f);
            for (int i = 0; i < grainLen; ++i) win[(size_t) i] = (float) (0.5 - 0.5 * std::cos (sk::twoPi * (i + 0.5) / grainLen));
            // the room: four lines (a few primes scaled to the rate)
            static const int base[4] = { 1559, 2063, 2539, 3067 };
            for (int i = 0; i < 4; ++i) { dl[(size_t) i].assign ((size_t) std::lround (base[i] * sr / 48000.0) + 1, 0.0); dp[(size_t) i] = 0; }
            limiter.prepare (sr);
            cOut = sk::timeCoef (0.010, sr);
            dirty = true;
            regenerate (seedV);
            reset();
        }

        void reset()
        {
            for (auto& f : ana) f.reset();
            for (auto& f : syn) f.reset();
            for (auto& e : env) e = 0.0;
            lvl = 0.0; floorLvl = 1.0e-4;
            std::fill (rec.begin(), rec.end(), 0.0f); std::fill (bank.begin(), bank.end(), 0.0f);
            wp = 0; inPhrase = false; quiet = 0; phraseStart = 0; bankN = 0; playing = false;
            for (auto& v : vs) { v.on = false; v.level = 0.0; v.fade = 0.0; }
            for (auto& d : dl) { std::fill (d.begin(), d.end(), 0.0); }
            for (auto& l : dp) l = 0;
            lpR[0] = lpR[1] = lpR[2] = lpR[3] = 0.0; toneL = toneR = 0.0;
            limiter.reset();
            outG = tOut; viewChoir = viewDry = 0.0;
        }

        int getLatencySamples() const { return limiter.latency(); }
        int maxLatencySamples() const { return limiter.latency(); }
        void setOutput (sk::OutMode, double) {}
        void command (int) {}

        // the echoes' traits from the seed
        void regenerate (unsigned int seed)
        {
            seedV = seed;
            sk::Rng r; r.seed (seed * 2654435761u + 17u);
            for (int v = 0; v < kMaxVoices; ++v)
            {
                auto& t = vs[(size_t) v];
                t.stretchU = r.bip();
                t.revU = r.uni();
                t.delayU = 0.3 + 0.9 * (v * 0.6180339 - std::floor (v * 0.6180339)) + 0.3 * r.uni();
                t.panU = (v % 2 ? 1.0 : -1.0) * (0.25 + 0.75 * r.uni());
                t.gainU = 0.65 + 0.35 * r.uni();
                t.jit.seed (seed + 977u * (unsigned) (v + 1));
            }
            dirty = true;
        }

        //======================================================================
        void setParams (const float* p)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (p[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = p[i]; }
            if (! changed && ! dirty) return;
            dirty = false;
            nVoices = std::max (1, std::min (kMaxVoices, (int) std::lround (p[pEchoes])));
            stretch = p[pStretch];
            reverse = p[pReverse] * 0.01;
            whisper = p[pWhisper] * 0.01;
            room = p[pRoom];
            tone = p[pTone] * 0.01;
            murLin = sk::dbToLin (p[pMurmur]);
            pauseS = (int) std::lround (p[pPause] * 0.001 * sr);
            spread = p[pSpread] * 0.01;
            dryAmt = p[pDry] * 0.01;
            tOut = sk::dbToLin (p[pOutput]);
            limiter.setCeiling (sk::dbToLin (p[pCeiling]));
            for (int v = 0; v < kMaxVoices; ++v)
            {
                const double th = (vs[(size_t) v].panU * spread) * 0.25 * sk::pi + 0.25 * sk::pi;
                vs[(size_t) v].pl = std::cos (th); vs[(size_t) v].pr = std::sin (th);
            }
            // the room's feedback: each line decays by 60 dB in `room` seconds; Tone sets the damping in the loop
            for (int i = 0; i < 4; ++i)
                fb[(size_t) i] = std::pow (10.0, -3.0 * (double) dl[(size_t) i].size() / (std::max (0.2, room) * sr));
            damp = 0.15 + 0.8 * (1.0 - tone);      // 0 bright .. ~1 dark (one-pole weight on the previous sample)
            toneC = 1.0 - std::exp (-sk::twoPi * (800.0 + 9000.0 * tone) / sr);
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            const double mid = 0.5 * (inL + inR);

            // whisper it as it comes in: the band envelopes drive band-limited noise
            double ws = 0.0;
            for (int k = 0; k < kBands; ++k)
            {
                const double b = ana[(size_t) k].process (mid), a = std::abs (b);
                double& e = env[(size_t) k];
                e = a > e ? a + (e - a) * envA : a + (e - a) * envR;
                ws += syn[(size_t) k].process (noise.bip() * 1.7320508 * e * 1.4142);   // (the noise takes the band's own envelope)
            }
            ws *= kCal * 0.58;
            const double rv = ws * whisper + mid * (1.0 - whisper);

            // find the phrases
            const double a = std::abs (mid);
            lvl = a > lvl ? a + (lvl - a) * lvA : a + (lvl - a) * lvR;
            if (! inPhrase) floorLvl += (std::max (lvl, 1.0e-5) - floorLvl) * (lvl < floorLvl ? 0.01 : 0.00002);
            const double thr = std::max (0.003, floorLvl * 3.5);
            rec[wp] = (float) rv;
            if (! inPhrase)
            {
                if (lvl > thr) { inPhrase = true; quiet = 0; phraseStart = wp; phraseLen = 0; }
            }
            else
            {
                ++phraseLen;
                quiet = lvl > thr * 0.6 ? 0 : quiet + 1;
                if (quiet >= pauseS || phraseLen >= (int) (kMaxPhrase * sr) - 1) endPhrase();
            }
            if (++wp >= cap) wp = 0;

            // the echoes
            double ml = 0.0, mr = 0.0, act = 0.0;
            if (playing)
            {
                bool any = false;
                for (int v = 0; v < nVoices || vs[(size_t) v].on; ++v)
                {
                    if (v >= kMaxVoices) break;
                    auto& t = vs[(size_t) v];
                    if (! t.on) continue;
                    any = true;
                    const double o = voiceSample (t);
                    const double g = o * t.amp * t.fade;
                    ml += g * t.pl; mr += g * t.pr;
                    t.level += (std::min (1.0, std::abs (g) * 6.0) - t.level) * 0.002;
                    act += t.level;
                }
                if (! any) playing = false;
            }
            else for (auto& t : vs) t.level *= 0.999;

            // the room
            double wl = 0.0, wr = 0.0;
            {
                const double x = 0.5 * (ml + mr) * 0.5;
                double y[4];
                for (int i = 0; i < 4; ++i)
                {
                    auto& d = dl[(size_t) i];
                    y[i] = d[(size_t) dp[(size_t) i]];
                    lpR[i] += (y[i] - lpR[i]) * (1.0 - damp);   // damped in the loop
                    y[i] = lpR[i];
                }
                const double s = 0.5 * (y[0] + y[1] + y[2] + y[3]);   // Householder: y - (2/4) sum
                for (int i = 0; i < 4; ++i)
                {
                    auto& d = dl[(size_t) i];
                    d[(size_t) dp[(size_t) i]] = x + (y[i] - s) * fb[(size_t) i];
                    if (++dp[(size_t) i] >= (int) d.size()) dp[(size_t) i] = 0;
                }
                wl = y[0] + y[2]; wr = y[1] + y[3];
            }
            // Tone: the murmur and the room, dark to bright
            const double cl = ml * 0.6 + wl * 0.7, cr = mr * 0.6 + wr * 0.7;
            toneL += (cl - toneL) * toneC; toneR += (cr - toneR) * toneC;

            outG += (tOut - outG) * (1.0 - cOut);
            double io[2] = { (inL * dryAmt + toneL * murLin) * outG, (inR * dryAmt + toneR * murLin) * outG };
            limiter.process (io, 2);
            out[0] = io[0]; out[1] = io[1];
            for (int i = 2; i < sk::MaxOut; ++i) out[i] = 0.0;
            viewChoir += (std::min (1.0, std::sqrt (toneL * toneL + toneR * toneR) * 4.0) - viewChoir) * 0.0005;
            (void) act;
        }

        void fillView (View& vw) const
        {
            for (int v = 0; v < kMaxVoices; ++v) vw.voice[(size_t) v] = (float) std::min (1.0, vs[(size_t) v].level);
            for (int v = 0; v < kMaxVoices; ++v) vw.pan[(size_t) v] = (float) (vs[(size_t) v].panU * spread);
            vw.choir = (float) viewChoir;
            vw.dry = (float) viewDry;
            vw.voices = nVoices;
        }

    private:
        struct Voice
        {
            bool on = false;
            double stretchU = 0.0, revU = 0.5, delayU = 0.5, panU = 0.0, gainU = 1.0, pl = 0.7071, pr = 0.7071;
            double sF = 3.0, amp = 1.0, fade = 0.0, level = 0.0;
            bool rev = false;
            long long t = -1;           // output samples since the murmur began (negative: waiting to start)
            double g0 = 0.0, g1 = 0.0;  // the two grains' start positions in the bank
            int c0 = 0, c1 = 0;         // samples into each grain
            long long nextHop = 0;
            sk::Rng jit;
        };

        // the phrase is over: copy it, and start the murmur
        void endPhrase()
        {
            inPhrase = false;
            int n = phraseLen - std::min (quiet, phraseLen - 1) + (int) (0.08 * sr);   // the quiet tail is dropped, a breath kept
            n = std::max (1, std::min (n, (int) cap - 1));
            if (phraseLen - std::min (quiet, phraseLen - 1) < (int) (0.3 * sr)) return;   // a click or a cough, not a phrase
            const size_t s0 = (phraseStart + cap - (size_t) (0.04 * sr)) % cap;   // a little before the start
            for (int i = 0; i < n; ++i) bank[(size_t) i] = rec[(s0 + (size_t) i) % cap];
            bankN = n;
            for (int v = 0; v < kMaxVoices; ++v)
            {
                auto& t = vs[(size_t) v];
                t.on = v < nVoices;
                if (! t.on) continue;
                t.sF = std::max (1.2, stretch * (1.0 + 0.3 * t.stretchU));
                t.rev = t.revU < reverse;
                t.t = -(long long) std::lround ((0.04 + t.delayU * 0.30 * (double) v / std::max (1, nVoices - 1) + 0.05 * t.delayU) * sr);
                t.amp = t.gainU * 0.8;
                t.fade = 0.0;
                t.g0 = t.g1 = 0.0; t.c0 = 0; t.c1 = grainLen / 2; t.nextHop = 0;
                startGrain (t, 0);
            }
            playing = true;
        }

        // the nominal read position in the bank after `tt` output samples
        double nominal (const Voice& v, long long tt) const
        {
            const double p = std::max (0.0, (double) tt) / v.sF;
            return v.rev ? (double) bankN - 1.0 - p : p;
        }
        void startGrain (Voice& v, int which)
        {
            const double j = (v.jit.bip()) * 0.08 * grainLen;
            const double g = nominal (v, std::max (0LL, v.t)) + j;
            if (which == 0) { v.g0 = g; v.c0 = 0; } else { v.g1 = g; v.c1 = 0; }
        }
        inline double readBank (double pos) const
        {
            if (pos < 0.0 || pos >= (double) (bankN - 1)) return 0.0;
            const int i = (int) pos; const double f = pos - i;
            return (double) bank[(size_t) i] * (1.0 - f) + (double) bank[(size_t) i + 1] * f;
        }
        inline double voiceSample (Voice& v)
        {
            if (v.t < 0) { ++v.t; return 0.0; }
            const double end = (double) bankN * v.sF + grainLen;
            if ((double) v.t > end) { v.on = false; return 0.0; }
            v.fade += (1.0 - v.fade) * 0.002;
            if (v.t >= (double) bankN * v.sF - 0.2 * sr) v.fade *= 0.9995;   // the last 200 ms fade
            double o = 0.0;
            const double dir = v.rev ? -1.0 : 1.0;
            if (v.c0 < grainLen) { o += readBank (v.g0 + dir * v.c0) * win[(size_t) v.c0]; ++v.c0; }
            if (v.c1 < grainLen) { o += readBank (v.g1 + dir * v.c1) * win[(size_t) v.c1]; ++v.c1; }
            ++v.t;
            const int half = grainLen / 2;
            if (v.c0 >= grainLen && v.c1 >= half && v.c1 < grainLen) startGrain (v, 0);   // a new grain every half grain, alternating
            else if (v.c1 >= grainLen && v.c0 >= half && v.c0 < grainLen) startGrain (v, 1);
            return o;
        }

        double sr = 48000.0;
        std::array<double, kBands> fc {}, nrm {}, env {};
        std::array<sk::Biquad, kBands> ana, syn;
        double envA = 0.9, envR = 0.99, lvA = 0.9, lvR = 0.99, lvl = 0.0, floorLvl = 1.0e-4;
        sk::Rng noise;
        std::vector<float> bank, rec, win;
        size_t cap = 0, wp = 0, phraseStart = 0;
        int phraseLen = 0, quiet = 0, bankN = 0, grainLen = 4096, pauseS = 20000;
        bool inPhrase = false, playing = false;
        std::array<Voice, kMaxVoices> vs;
        std::array<std::vector<double>, 4> dl;
        std::array<int, 4> dp {};
        std::array<double, 4> fb {}, lpR {};
        double damp = 0.5, toneC = 0.3, toneL = 0.0, toneR = 0.0;
        sk::Limiter limiter;
        unsigned int seedV = 12345u;
        bool dirty = true;
        std::array<float, kNumParams> last { { 1e9f, 1e9f, 1e9f, 1e9f, 1e9f, 1e9f, 1e9f, 1e9f, 1e9f, 1e9f, 1e9f, 1e9f } };
        int nVoices = 5;
        double stretch = 3.0, reverse = 0.6, whisper = 0.85, room = 3.0, tone = 0.45, murLin = 0.6, spread = 0.75, dryAmt = 1.0;
        double tOut = 1.0, outG = 1.0, cOut = 0.99, viewChoir = 0.0, viewDry = 0.0;
    };
}
