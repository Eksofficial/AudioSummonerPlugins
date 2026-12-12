#pragma once

// Lich DSP: turns a voice (or anything) into a creature.
//
//   Clean in - a noise gate, a de-esser, and (at the end) Auto Level, which
//              keeps the creature about as loud as you.
//   Tracking - your pitch is tracked (YIN on a 12 kHz copy) and a mark is put on
//              every period of your voice. All voices read the same marks and
//              re-speak you pulse by pulse (PSOLA-style): the pitch moves, the
//              formants stay unless Throat or the pitch link moves them. The
//              pitch also drives a synthesised sub and the Construct's monotone.
//              (Instrument input uses plain overlapping grains instead.)
//              The engine has a fixed latency (kLatMs); the dry is delayed to match.
//   Throat   - moves the voice's own spectral shape (by resampling the grains;
//              a 20-band envelope shifter takes whatever is left over). The
//              creature's own resonances sit on top and open up as you get
//              louder. The Ribcage is a few damped chest resonances.
//   Growl    - Vocal Fry, Death Growl, Roar, Gargle (the pulses themselves go
//              irregular: alternating, jittered, uneven) or Hiss (a whisper
//              vocoder). It grows with how loud you are.
//   Voices   - Sub, Doubles, Harmony, Spirit, and a whole Second Voice (another
//              creature at its own pitch).
//   The Dead - four detuned echoes of you, each at its own delay and place.
//   Spells   - Chorus, Tremble, Hex (ring modulation) and Grave Echo.
//   Beyond   - Pre-Whisper (your words, reversed and whispered, arriving just
//              before you say them: needs a 0.4 s look-ahead) and Possession
//              (pitch jumps, octave drops, stutters).
//   Rot      - tape wow and flutter, dropouts, lost bits and a falling lowpass.
//
// 1.18, mix-ready (how creature voices are made for games: level, layer, weight, glue, limit; few spectral tricks):
//   Polish   - an adaptive noise expander on what the creature hears (it learns the room's noise floor, so breaths and room
//              tone never become monsters), band-limited hiss in Spirit / Hiss / Pre-Whisper / Idle, gentler Rot crushing,
//              and a soft top (air shelf and low-pass) on the wet voice.
//   Leveler  - a slow gain rider before the creature, so every take gives the same creature.
//   Weight   - body and harmonics on the bass (audible on small speakers).
//   Glue     - a dynamics-relative compressor on the creature after the layers.
//   Output   - Auto Level now measures loudness the way the ear does (K-weighted) and lands a little above you; the limiter
//              is the bass-safe one (8 ms look-ahead, true peak).

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkSlam.h"
#include "SkCapture.h"
#include "LichParams.h"
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>

namespace lch
{
    //==========================================================================
    // Pulse marks: one mark per period of your voice, snapped to the strongest
    // peak of a low-passed copy. Every voice that re-speaks you reads the same
    // marks, so they all stay in step (no combing between copies).
    struct PulseMarks
    {
        static constexpr int kN = 256, kS = 8192;

        void prepare (double sampleRate) { sr = sampleRate; lp.lowpass (sr, 1100.0, 0.7); reset(); }
        void reset()
        {
            sl.fill (0.0f); t.fill (-1.0e12); per.fill (0.0);
            lp.reset(); n = 0; last = -1.0e12; head = 0; count = 0;
        }

        // the period (samples) the marks follow for this f0
        double period (bool voiced, double f0) const
        {
            return voiced ? sk::clampd (sr / f0, 0.0014 * sr, 0.019 * sr) : 0.008 * sr;
        }

        // n is the index of the next sample; the newest pushed one is n - 1
        inline void push (double x, bool voiced, double f0)
        {
            sl[(size_t) (n & (kS - 1))] = (float) lp.process (x);
            const double T = period (voiced, f0);
            if (last < -1.0e11 || (double) n - last > 6.0 * T) last = (double) n - T;
            for (int g = 0; g < 4; ++g)
            {
                const double next = last + T;
                if ((double) n < next + 0.4 * T + 1.0) break;
                double m = next;
                if (voiced)
                {
                    const int64_t a = (int64_t) std::ceil (next - 0.35 * T), b = (int64_t) std::floor (next + 0.35 * T);
                    float best = -1.0f;
                    int64_t bi = a;
                    for (int64_t i = a; i <= b; ++i)
                    {
                        const float v = std::abs (sl[(size_t) (i & (kS - 1))]);
                        if (v > best) { best = v; bi = i; }
                    }
                    m = (double) bi;
                }
                t[(size_t) head] = m; per[(size_t) head] = T;
                head = (head + 1) & (kN - 1);
                count = std::min (count + 1, kN);
                last = m;
            }
            ++n;
        }

        // the mark nearest to time tIn (a sample index) and its period
        bool nearest (double tIn, double& mt, double& mp) const { double mi; return nearest (tIn, mt, mp, mi); }

        // ... and mi, the real distance to the mark before it (your own pulse-to-pulse timing; the period if there is none)
        bool nearest (double tIn, double& mt, double& mp, double& mi) const
        {
            if (count == 0) return false;
            int idx = (head - 1) & (kN - 1), k = 0;
            while (k < count - 1 && t[(size_t) idx] > tIn) { idx = (idx - 1) & (kN - 1); ++k; }
            if (k > 0)
            {
                const int nx = (idx + 1) & (kN - 1);
                if (t[(size_t) nx] - tIn < tIn - t[(size_t) idx]) idx = nx;
            }
            mt = t[(size_t) idx]; mp = per[(size_t) idx]; mi = mp;
            if (k < count - 1)
            {
                const double d = mt - t[(size_t) ((idx - 1) & (kN - 1))];
                if (d > 0.75 * mp && d < 1.33 * mp) mi = d;
            }
            return true;
        }

        int64_t n = 0;

    private:
        double sr = 48000.0, last = -1.0e12;
        int head = 0, count = 0;
        sk::Biquad lp;
        std::array<float, kS> sl {};
        std::array<double, kN> t {}, per {};
    };

    //==========================================================================
    // One voice that re-speaks you (pulse-synchronous overlap-add, like PSOLA).
    //  sync = true  (Voice input): a Hann grain, two periods wide, is cut round
    //    each mark and laid down every 1/ratio of a period: the pitch moves, the
    //    formants stay (they move only by 'beta', which resamples the grain).
    //  sync = false (Instrument input): plain 50%-overlap grains; the pitch is
    //    the resampling ratio.
    // fry / jitter / shimmer make the pulses themselves irregular (real growls).
    struct PsolaVoice
    {
        static constexpr int kG = 12;

        double ratio = 1.0, beta = 1.0, delay = 0.0, level = 1.0;
        double fry = 0.0, jitter = 0.0, shimmer = 0.0;

        void reset() { for (auto& g : gr) g.on = false; nextEmit = -1.0; alt = false; jz = sz = 0.0; fz = 0.5; }
        void sleep() { if (nextEmit >= 0.0) reset(); }

        inline double process (const PulseMarks& M, const sk::Ring& in, int64_t n, double lat, bool sync,
                               bool voiced, double T, double sr, sk::Rng& rng)
        {
            const double nd = (double) n;
            if (nextEmit < 0.0 || nextEmit < nd - 8192.0) { reset(); nextEmit = nd + 1.0; }
            const double hNom = sync ? T : 0.02 * sr;
            for (int guard = 0; guard < 2 && nextEmit - hNom <= nd; ++guard)
            {
                const double tIn = nextEmit - lat - delay;
                double c = tIn, hh = hNom, step = ratio, gain = level, ts = hNom;
                if (sync)
                {
                    double mt = tIn, mp = T;
                    const double ra = voiced ? ratio : 1.0;
                    double mi = T;
                    if (M.nearest (tIn, mt, mp, mi)) { c = mt; hh = sk::clampd (mp, 0.0014 * sr, 0.019 * sr); }
                    else mi = T;
                    mi = sk::clampd (mi, 0.75 * T, 1.33 * T);
                    if (ra > 1.0) hh /= ra;                       // up: grains no wider than the new period (no doubled pulses)
                    step = beta;
                    if (ra > 1.8) gain *= std::pow (ra / 1.8, -0.35);
                    if (ra < 1.0) gain *= std::pow (std::max (0.25, ra), -0.62);   // down: fewer pulses, keep the level
                    // 3.0.0: the unevenness is linked from one pulse to the next (a real throat), not white per pulse
                    jz += (rng.bip() - jz) * 0.35;
                    sz += (rng.bip() - sz) * 0.35;
                    double fryT = 1.0;
                    if (fry > 0.0)
                    {
                        alt = ! alt;
                        fz += (rng.uni() - fz) * 0.25;
                        if (alt) gain *= 1.0 - fry * (0.5 + 0.45 * fz);   // every other pulse weaker ...
                        fryT = 1.0 + (alt ? 0.05 : -0.05) * fry;          // ... and a little later (long-short pairs)
                    }
                    if (shimmer > 0.0) gain *= 1.0 + shimmer * 0.9 * sz;
                    // voiced: your own pulse-to-pulse timing (mi), scaled by the shift
                    ts = (voiced ? mi / ratio : T) * fryT * (1.0 + jitter * 0.2 * jz);
                }
                for (auto& g : gr)
                    if (! g.on) { g.c = c; g.s = nextEmit - hh; g.len = 2.0 * hh; g.g = gain; g.step = step; g.on = true; break; }
                nextEmit += std::max (8.0, ts);
            }

            double y = 0.0;
            for (auto& g : gr)
            {
                if (! g.on) continue;
                const double k = nd - g.s;
                if (k >= g.len) { g.on = false; continue; }
                if (k < 0.0) continue;
                const double pos = g.c + (k - 0.5 * g.len) * g.step;
                y += read4 (in, std::max (0.0, nd - pos)) * sk::hann01 (k / g.len) * g.g;
            }
            return y;
        }

    private:
        // 4-point (Hermite) read: cleaner highs than the ring's linear read when the grains are resampled
        static inline double read4 (const sk::Ring& in, double d)
        {
            const int D = (int) d;
            const double t = d - D;
            const double ym = in.readInt (D > 0 ? D - 1 : 0), y0 = in.readInt (D), y1 = in.readInt (D + 1), y2 = in.readInt (D + 2);
            const double c1 = 0.5 * (y1 - ym), c2 = ym - 2.5 * y0 + 2.0 * y1 - 0.5 * y2, c3 = 0.5 * (y2 - ym) + 1.5 * (y0 - y1);
            return ((c3 * t + c2) * t + c1) * t + y0;
        }
        struct Grain { double c = 0, s = 0, len = 1, g = 0, step = 1; bool on = false; };
        std::array<Grain, kG> gr {};
        double nextEmit = -1.0, jz = 0.0, sz = 0.0, fz = 0.5;
        bool alt = false;
    };

    //==========================================================================
    // YIN pitch tracker on a decimated (about 12 kHz) copy, 55 to 700 Hz.
    struct PitchTracker
    {
        static constexpr int kBuf = 2048, kMaxLag = 480;

        void prepare (double sr)
        {
            M = std::max (1, (int) std::lround (sr / 12000.0));
            dsr = sr / M;
            tMin = std::max (2, (int) std::floor (dsr / 700.0));
            tMax = std::min (kMaxLag, (int) std::ceil (dsr / 55.0));
            W = tMax;
            aa1.lowpass (sr, 1400.0); aa2.lowpass (sr, 1400.0);
            reset();
        }
        void reset()
        {
            buf.fill (0.0f); pos = cnt = hop = 0;
            aa1.reset(); aa2.reset();
            f0 = 120.0; lf = std::log (120.0); conf = 0.0; voiced = false; jumpN = 0;
        }

        inline void push (double x)
        {
            const double y = aa2.process (aa1.process (x));
            if (++cnt < M) return;
            cnt = 0;
            buf[(size_t) pos] = (float) y;
            pos = (pos + 1) & (kBuf - 1);
            if (++hop >= 64) { hop = 0; analyse(); }
        }

        double f0 = 120.0, conf = 0.0;
        bool voiced = false;

    private:
        void analyse()
        {
            const int n = W + tMax;
            for (int i = 0; i < n; ++i) s[(size_t) i] = buf[(size_t) ((pos - n + i) & (kBuf - 1))];
            double e = 0.0;
            for (int j = 0; j < W; ++j) e += s[(size_t) j] * s[(size_t) j];
            if (e / W < 2.0e-6) { voiced = false; conf = 0.0; return; }

            double run = 0.0;
            d[0] = 1.0;
            for (int t = 1; t <= tMax; ++t)
            {
                double acc = 0.0;
                for (int j = 0; j < W; ++j) { const double q = s[(size_t) j] - s[(size_t) (j + t)]; acc += q * q; }
                run += acc;
                d[(size_t) t] = run > 0.0 ? acc * t / run : 1.0;
            }
            int best = -1;
            for (int t = tMin; t < tMax; ++t)
                if (d[(size_t) t] < 0.15)
                {
                    while (t + 1 < tMax && d[(size_t) (t + 1)] < d[(size_t) t]) ++t;
                    best = t;
                    break;
                }
            if (best < 0)
            {
                double m = 1.0e9;
                for (int t = tMin; t < tMax; ++t) if (d[(size_t) t] < m) { m = d[(size_t) t]; best = t; }
            }
            double tt = best;
            if (best > tMin && best < tMax - 1)
            {
                const double a = d[(size_t) (best - 1)], b = d[(size_t) best], c = d[(size_t) (best + 1)];
                const double den = a - 2.0 * b + c;
                if (den > 1.0e-12) tt += sk::clampd (0.5 * (a - c) / den, -0.5, 0.5);
            }
            const double dm = d[(size_t) best];
            conf = sk::clampd (1.0 - dm, 0.0, 1.0);
            voiced = dm < 0.25;
            if (voiced)
            {
                const double l = std::log (dsr / tt);
                if (std::abs (l - lf) > 0.4)
                {   // a jump of more than about a fifth is taken only when the next hop agrees (no one-hop octave errors)
                    if (jumpN > 0 && std::abs (l - jumpL) < 0.15) { lf = l; jumpN = 0; }
                    else { jumpL = l; jumpN = 1; }
                }
                else { lf += (l - lf) * 0.6; jumpN = 0; }
                f0 = std::exp (lf);
            }
        }

        int M = 4, tMin = 17, tMax = 219, W = 219, pos = 0, cnt = 0, hop = 0;
        double dsr = 12000.0, lf = 4.8, jumpL = 0.0;
        int jumpN = 0;
        sk::Biquad aa1, aa2;
        std::array<float, kBuf> buf {};
        std::array<double, 2 * kMaxLag + 2> s {};
        std::array<double, kMaxLag + 2> d {};
    };

    //==========================================================================
    // Moves the voice's spectral envelope by some semitones (Throat): each of
    // 20 bands is scaled by the envelope found 'shift' further down (or up).
    struct FormantBank
    {
        static constexpr int NB = 20;

        void prepare (double sr)
        {
            lr = std::log (8000.0 / 90.0) / (NB - 1);
            for (int k = 0; k < NB; ++k)
            {
                bp[(size_t) k].bandpass (sr, 90.0 * std::exp (lr * k), 2.6);
                env[(size_t) k].set (sr, 0.004, 0.035);
            }
            reset();
        }
        void reset() { for (auto& b : bp) b.reset(); for (auto& e : env) e.v = 0.0; g.fill (1.0); gt.fill (1.0); }

        void control (double semis, double blend)
        {
            const double o = semis / 12.0 * std::log (2.0) / lr;   // in bands
            double mx = 0.0;
            for (auto& e : env) mx = std::max (mx, e.v);
            const double fl = 1.0e-5 + 0.03 * mx;
            for (int k = 0; k < NB; ++k)
            {
                const double src = k - o;
                double e;
                if (src <= 0.0) e = env[0].v;
                else if (src >= NB - 1) e = src > NB ? 0.0 : env[NB - 1].v * (NB - src);
                else
                {
                    const int i0 = (int) src;
                    const double fr = src - i0;
                    e = env[(size_t) i0].v * (1.0 - fr) + env[(size_t) (i0 + 1)].v * fr;
                }
                const double r = sk::clampd ((e + fl) / (env[(size_t) k].v + fl), 0.06, 6.0);
                gt[(size_t) k] = std::pow (r, blend);
            }
        }

        inline double process (double x)
        {
            double y = 0.0;
            for (int k = 0; k < NB; ++k)
            {
                const double b = bp[(size_t) k].process (x);
                env[(size_t) k].process (b);
                g[(size_t) k] += (gt[(size_t) k] - g[(size_t) k]) * 0.01;
                y += b * g[(size_t) k];
            }
            return y * 0.442;   // the 20 bands sum to +7.1 dB, flat within 0.7 dB
        }

        double lr = 0.236;
        std::array<sk::Biquad, NB> bp;
        std::array<sk::Env, NB> env;
        std::array<double, NB> g {}, gt {};
    };

    //==========================================================================
    // Whisper vocoder: noise shaped by the input's band envelopes.
    struct Whisperer
    {
        static constexpr int NB = 14;

        void prepare (double sr)
        {
            for (int k = 0; k < NB; ++k)
            {
                const double f = 250.0 * std::pow (40.0, (double) k / (NB - 1)), q = 3.0;
                an[(size_t) k].bandpass (sr, f, q);
                nz[(size_t) k].bandpass (sr, f, q);
                env[(size_t) k].set (sr, 0.003, 0.03);
                // unit-RMS noise bands (uniform noise, variance 1/3), lows thinner (it's a whisper)
                const double enbw = sk::pi * f / (2.0 * q);
                wgt[(size_t) k] = 0.55 / std::sqrt ((1.0 / 3.0) * enbw / (sr * 0.5)) * (f < 600.0 ? 0.35 : 1.0);
            }
        }
        void reset() { for (auto& b : an) b.reset(); for (auto& b : nz) b.reset(); for (auto& e : env) e.v = 0.0; }

        inline double process (double x, double noise)
        {
            double y = 0.0;
            for (int k = 0; k < NB; ++k)
            {
                const double e = env[(size_t) k].process (an[(size_t) k].process (x));
                y += nz[(size_t) k].process (noise) * e * wgt[(size_t) k];
            }
            return y;
        }

        std::array<sk::Biquad, NB> an, nz;
        std::array<sk::Env, NB> env;
        std::array<double, NB> wgt {};
    };

    //==========================================================================
    // K-weighting (BS.1770: a high shelf and a high-pass), so Auto Level measures loudness as heard and a deep creature is not
    // quieter than a thin one at the same power.
    struct KWeight
    {
        sk::Biquad shelf, hpf;
        void prepare (double sr) { shelf.highShelf (sr, 1681.0, 4.0); hpf.highpass (sr, 38.1, 0.5); reset(); }
        void reset() { shelf.reset(); hpf.reset(); }
        inline double process (double x) { return hpf.process (shelf.process (x)); }
    };

    //==========================================================================
    // The Beast (3.2.0): your own animal recordings (memory slots 1 to 4) played as grains under the voice.
    // It sounds only while you do, as loud as you are; its grains are resampled to bend with your pitch, and a
    // 16-band vocoder gives it the shape of your words (Shape). The same 16 bands on the voice give the vowel
    // (F1, F2) that moves the creature's resonances (Mouth).
    struct Beast
    {
        static constexpr int NB = 16;

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            const double lr = std::log (7000.0 / 110.0) / (NB - 1);
            for (int k = 0; k < NB; ++k)
            {
                hz[(size_t) k] = 110.0 * std::exp (lr * k);
                bpV[(size_t) k].bandpass (sr, hz[(size_t) k], 3.0);
                bpB[(size_t) k].bandpass (sr, hz[(size_t) k], 3.0);
                bpS[(size_t) k].bandpass (sr, hz[(size_t) k], 3.0);
                envV[(size_t) k].set (sr, 0.006, 0.05);
                envB[(size_t) k].set (sr, 0.006, 0.05);
            }
            vEnv.set (sr, 0.005, 0.07);
            rawEnv.set (sr, 0.008, 0.09);
            mixEnv.set (sr, 0.006, 0.07);
            glen = (int) (0.08 * sr);
            reset();
        }
        void reset()
        {
            for (auto* a : { &bpV, &bpB, &bpS }) for (auto& b : *a) b.reset();
            for (auto& e : envV) e.v = 0.0;
            for (auto& e : envB) e.v = 0.0;
            vEnv.v = rawEnv.v = mixEnv.v = 0.0;
            for (auto& g : gr) g.on = false;
            head = 0.0; nextGrain = 0; quietN = 1 << 30; f1 = 500.0; f2 = 1500.0;
        }

        // the voice's bands (call every sample while the Beast or Mouth is on); x = the voice, aligned with the creature
        inline double listen (double x)
        {
            for (int k = 0; k < NB; ++k) envV[(size_t) k].process (bpV[(size_t) k].process (x));
            return vEnv.process (x);
        }

        // the vowel from the voice's bands: F1 = the strongest band from 250 Hz to 1 kHz (after a +6 dB / octave lift: the voice's
        // source falls off), F2 the strongest above it up to 2.8 kHz; each placed between bands by a parabola on the log levels
        void vowel()
        {
            auto peakIn = [this] (double lo, double hi, double lift, double& out)
            {
                int bi = -1; double bv = -1.0e9;
                std::array<double, NB> lv {};
                for (int k = 0; k < NB; ++k) lv[(size_t) k] = std::log (envV[(size_t) k].v * std::pow (hz[(size_t) k] / 1000.0, lift) + 1.0e-9);
                for (int k = 0; k < NB; ++k) if (hz[(size_t) k] >= lo && hz[(size_t) k] <= hi && lv[(size_t) k] > bv) { bv = lv[(size_t) k]; bi = k; }
                if (bi < 0 || envV[(size_t) bi].v < 1.0e-6) return;
                double off = 0.0;
                if (bi > 0 && bi < NB - 1)
                {
                    const double a = lv[(size_t) (bi - 1)], b = lv[(size_t) bi], c = lv[(size_t) (bi + 1)], den = a - 2.0 * b + c;
                    if (den < -1.0e-9) off = sk::clampd (0.5 * (a - c) / den, -0.5, 0.5);
                }
                const double lr = std::log (hz[1] / hz[0]);
                out += (hz[(size_t) bi] * std::exp (off * lr) - out) * 0.25;
            };
            peakIn (250.0, 1000.0, 1.0, f1);
            peakIn (std::max (950.0, 1.5 * f1), 2800.0, 1.5, f2);   // F2 above F1 (+9 dB / octave: the voice falls off fast up there)
        }

        // src: the recording (len samples); ratio: the grains' resampling (pitch); shape 0..1. Returns the Beast's sample.
        // onset: a new phrase begins (the recording starts again from its attack).
        inline double process (const float* src, int len, double ratio, double shape, bool onset, sk::Rng& rng)
        {
            if (src == nullptr || len < glen * 3) return 0.0;
            if (onset) { head = 0.0; for (auto& g : gr) g.on = false; nextGrain = 0; }
            // a grain every half grain length, round the play head (a little jitter, so it never sounds looped)
            if (--nextGrain <= 0)
            {
                nextGrain = glen / 2;
                for (auto& g : gr)
                    if (! g.on)
                    {
                        const double span = glen * ratio + 4.0;
                        double st = head + (head > 0.0 ? rng.bip() * 0.012 * sr : 0.0);
                        st = std::max (0.0, std::min ((double) len - span - 2.0, st));
                        g.pos = st; g.k = 0; g.step = ratio; g.on = true;
                        break;
                    }
            }
            head += 1.0;
            const double loopStart = 0.15 * len, loopEnd = (double) len - glen * ratio - 8.0;
            if (head > loopEnd) head = loopStart + rng.uni() * 0.1 * len;

            double y = 0.0;
            for (auto& g : gr)
            {
                if (! g.on) continue;
                if (g.k >= glen) { g.on = false; continue; }
                const double w = sk::hann01 ((double) g.k / glen);
                y += read4 (src, len, g.pos) * w;
                g.pos += g.step; ++g.k;
            }
            // its own loudness taken out, so it follows yours (at most x 12)
            const double re = rawEnv.process (y);
            y *= std::min (12.0, 1.0 / (re + 1.0e-4));
            // the vocoder: each band of the Beast scaled to the voice's band
            double voc = 0.0;
            if (shape > 0.001)
                for (int k = 0; k < NB; ++k)
                {
                    const double b = bpB[(size_t) k].process (y);
                    const double eb = envB[(size_t) k].process (b);
                    const double gk = std::min (8.0, (envV[(size_t) k].v + 1.0e-6) / (eb + 1.0e-4));
                    voc += bpS[(size_t) k].process (b * gk);
                }
            const double z = y * (1.0 - shape) + voc * shape * 2.2;
            const double me = mixEnv.process (z);
            return z * std::min (10.0, vEnv.v / (me + 1.0e-4));
        }

        double f1 = 500.0, f2 = 1500.0;
        int quietN = 1 << 30;

    private:
        static inline double read4 (const float* s, int len, double p)
        {
            const int i = (int) p;
            const double t = p - i;
            auto at = [&] (int j) { return (double) s[std::max (0, std::min (len - 1, j))]; };
            const double ym = at (i - 1), y0 = at (i), y1 = at (i + 1), y2 = at (i + 2);
            const double c1 = 0.5 * (y1 - ym), c2 = ym - 2.5 * y0 + 2.0 * y1 - 0.5 * y2, c3 = 0.5 * (y2 - ym) + 1.5 * (y0 - y1);
            return ((c3 * t + c2) * t + c1) * t + y0;
        }
        struct Grain { double pos = 0, step = 1; int k = 0; bool on = false; };
        double sr = 48000.0, head = 0.0;
        int glen = 3840, nextGrain = 0;
        std::array<Grain, 4> gr {};
        std::array<double, NB> hz {};
        std::array<sk::Biquad, NB> bpV, bpB, bpS;
        std::array<sk::Env, NB> envV, envB;
        sk::Env vEnv, rawEnv, mixEnv;
    };

    //==========================================================================
    // 3.2.2: Squash / Punch / Crunch / Slam on every output of a 5.1 / 7.1 track (the voice is in the centre there),
    // sk::Slam's stage with one set of detectors linked across the channels (the LFE follows, it is not detected).
    // Stereo and binaural still use sk::Slam::process exactly.
    struct SlamMulti : sk::Slam
    {
        double loN[8] {}, mLPN[8] {}, dcXN[8] {}, dcYN[8] {};
        void reset() { sk::Slam::reset(); for (int c = 0; c < 8; ++c) loN[c] = mLPN[c] = dcXN[c] = dcYN[c] = 0.0; }
        inline void processMulti (double* x, int n)
        {
            n = std::min (n, 8);
            const double k = 0.0005;
            sq += (tsq - sq) * k; pn += (tpn - pn) * k; cr += (tcr - cr) * k; sl += (tsl - sl) * k;
            if (sq < 1.0e-5 && pn < 1.0e-5 && cr < 1.0e-5 && sl < 1.0e-5 && tsq == 0.0 && tpn == 0.0 && tcr == 0.0 && tsl == 0.0)
            {
                if (active) { sq = pn = cr = sl = 0.0; active = false; gLow = gMid = gHigh = 1.0; }
                return;
            }
            active = true;
            double low[8], mid[8], high[8], dL = 0.0, dM = 0.0, dH = 0.0;
            for (int c = 0; c < n; ++c)
            {
                loN[c] += (x[c] - loN[c]) * aLo;
                const double rest = x[c] - loN[c];
                mLPN[c] += (rest - mLPN[c]) * aHi;
                mid[c] = mLPN[c]; low[c] = loN[c]; high[c] = rest - mLPN[c];
                if (c == 3) continue;   // the LFE
                dL = std::max (dL, std::abs (low[c])); dM = std::max (dM, std::abs (mid[c])); dH = std::max (dH, std::abs (high[c]));
            }
            eLow += (dL - eLow) * (dL > eLow ? atk : relLow);
            eMid += (dM - eMid) * (dM > eMid ? atk : relMid);
            eHigh += (dH - eHigh) * (dH > eHigh ? atk : relHi);
            const double ratio = 1.0 + 9.0 * sq;
            const double thrLow = 0.5 - 0.4 * sq, thrMid = 0.45 - 0.35 * sq, thrHi = 0.4 - 0.3 * sq;
            gLow = reduce (std::max (eLow, 1.0e-6), thrLow, ratio);
            gMid = reduce (std::max (eMid, 1.0e-6), thrMid, ratio);
            gHigh = reduce (std::max (eHigh, 1.0e-6), thrHi, ratio);
            const double mk = std::pow (3.0 / (thrLow + thrMid + thrHi), 0.75 * (1.0 - 1.0 / ratio));
            const double tot = std::max (dM + dH, 1.0e-9);
            fast += (tot - fast) * (tot > fast ? 0.5 : 0.01);
            slow += (tot - slow) * 0.0006;
            const double punch = 1.0 + pn * 2.2 * std::min (1.5, std::max (0.0, (fast - slow) / (slow + 1.0e-5)));
            const double push = 1.0 + 2.2 * sl;
            for (int c = 0; c < n; ++c)
            {
                double l = low[c] * gLow * mk, m = mid[c] * gMid * mk, h = high[c] * gHigh * mk;
                {
                    const double s = std::tanh (3.2 * m + 0.9 * m * std::abs (m)) * 0.55;
                    const double y = m + cr * (s - m);
                    const double yd = y - dcXN[c] + dcA * dcYN[c]; dcXN[c] = y; dcYN[c] = yd;
                    m = yd;
                }
                double y = (l + m + h) * punch * push;
                if (sl > 1.0e-4) { const double sc = std::tanh (y * 1.1) / 1.1 * 1.05; y = y + sl * (sc - y); }
                x[c] = y;
            }
        }
    };

    //==========================================================================
    class Dsp
    {
    public:
        static constexpr int NDEAD = 4, NDBL = 8;
        static constexpr double kLatMs = 40.0;      // the voices' look-ahead (the dry is delayed by the same)

        struct View
        {
            float level = 0, jaw = 0, rasp = 0, doubles = 0, dead = 0, rotNow = 0, spirit = 0, hex = 0;
            float growl = 0, f0 = 0, possessed = 0, whisper = 0, second = 0;
            float bark = 0, idle = 0, distance = 0;
            int doubleCount = 0, growlType = 0, secondCreature = -1, barkKind = 0, tier = 0, size = 1;
            int creature = 2;
            bool voiced = false, gated = false;
            std::array<float, NDEAD> deadLevel {};
            int dropouts = 0;
            // 3.2.0: the take (slot 0, for renders) and the Beast's recordings (slots 1 to 4)
            int memVersion = 0, captures = 0, beastMask = 0, beastPlaying = -1;
            bool armed = false, recording = false;
            float recProgress = 0, beast = 0, mouthF1 = 500, mouthF2 = 1500;
        };

        // memory: slot 0 = the take you render, slots 1 to 4 = the Beast's recordings (10 s each, saved with the session)
        static constexpr int SLOTS = 5;
        static constexpr double kMemSeconds = 10.0;

        //======================================================================
        void prepare (double sampleRate)
        {
            sr = sampleRate;
            pwL = (int) std::lround (0.2 * sr);
            pwD = 2 * pwL;
            latD = (int) std::lround (kLatMs * 0.001 * sr);
            liveRing.init (pwD + 64);
            dryRingL.init (pwD + latD + 64);
            dryRingR.init (pwD + latD + 64);
            gainRing.init (pwD + latD + 64); nzRing.init (pwD + latD + 64); rawRing.init (pwD + 64); actRing.init (pwD + 64);
            inRing.init ((int) (0.5 * sr));
            voiceRing.init ((int) (0.3 * sr));
            for (auto& r : tape) r.init ((int) (0.03 * sr));
            powK = 1.0 / (0.3 * sr);
            fadeK = 1.0 - std::exp (-1.0 / (0.01 * sr));   // 3.2.2: about 10 ms, for what switches on and off
            echoXStep = 1.0 / (0.02 * sr);
            for (auto& d : deadDrift) d.set (sr, 1.7);
            for (auto& d : mouthDrift) d.set (sr, 2.3);
            for (int i = 0; i < 2; ++i) vMouth[(size_t) i].delay = 0.006 * sr * i;
            marks.prepare (sr);
            idleBp.bandpass (sr, 1100.0, 0.7);
            idleBp2.bandpass (sr, 800.0, 7.0);
            purrLp.c = sk::lpCoef (260.0, sr);
            fxRing.init ((int) (0.12 * sr));
            stutRing.init ((int) (1.0 * sr));
            combRing.init ((int) (0.03 * sr));
            echoRing.init ((int) (1.3 * sr));
            for (auto& d : dblDrift) d.set (sr, 1.1);
            subLpA.lowpass (sr, 180.0, 0.7); subLpB.lowpass (sr, 180.0, 0.7);
            spiritHp.highpass (sr, 900.0, 0.7);
            deEssHp.highpass (sr, 4500.0, 0.7);
            breathBp.bandpass (sr, 1800.0, 0.8);
            growlLp.lowpass (sr, 4200.0, 0.7);
            whisperLp.lowpass (sr, 3800.0, 0.7);
            whisperHp.highpass (sr, 800.0, 0.7);
            echoLp.c = sk::lpCoef (3200.0, sr);
            echoHp.c = sk::lpCoef (120.0, sr);
            growlDrift.set (sr, 0.4);
            wowDrift.set (sr, 2.0);
            reverb.prepare (sr, 2.4, 6661u);
            reverb.setDiffusion (0.6);
            limiter.prepareBassSafe (sr);
            spatial.prepare (sr);
            kwIn.prepare (sr); kwL.prepare (sr); kwR.prepare (sr);
            nzAtk = 1.0 - sk::timeCoef (0.002, sr); nzRel = 1.0 - sk::timeCoef (0.060, sr);
            nzBlockLen = (int) (0.5 * sr);
            lvAtk = 1.0 - sk::timeCoef (0.020, sr); lvRel = 1.0 - sk::timeCoef (0.250, sr);
            lvDown16 = 1.0 - sk::timeCoef (0.030 / 16.0, sr); lvUp16 = 1.0 - sk::timeCoef (0.350 / 16.0, sr);
            glFast = 1.0 - sk::timeCoef (0.012, sr); glRel = 1.0 - sk::timeCoef (0.090, sr); glSlowC = 1.0 - sk::timeCoef (1.2, sr);
            glDown = 1.0 - sk::timeCoef (0.004, sr); glUp = 1.0 - sk::timeCoef (0.140, sr);
            wLpA.lowpass (sr, 170.0, 0.7071); wLpB.lowpass (sr, 170.0, 0.7071);
            wBpHi.lowpass (sr, 900.0, 0.7071); wBpLo.highpass (sr, 90.0, 0.7071);
            wEnvA = 1.0 - sk::timeCoef (0.005, sr); wEnvR = 1.0 - sk::timeCoef (0.060, sr);
            spiritLp.lowpass (sr, 7000.0, 0.7071);
            pwLp.lowpass (sr, 5200.0, 0.7071); pwHp.highpass (sr, 260.0, 0.7071);
            idleLp.c = sk::lpCoef (3600.0, sr);
            for (auto& b : polShelf) b.highShelf (sr, 5500.0, 0.0);
            env.set (sr, 0.004, 0.12);
            jawEnv.set (sr, 0.01, 0.08);
            gateEnv.set (sr, 0.001, 0.08);
            liveEnv.set (sr, 0.002, 0.06);
            dsEnvHf.set (sr, 0.001, 0.04);
            dsEnvAll.set (sr, 0.001, 0.04);
            voiceEnv.set (sr, 0.005, 0.06);
            for (auto& l : deadTone) l.c = sk::lpCoef (4500.0, sr);
            for (auto& l : rotLp) l.c = sk::lpCoef (16000.0, sr);
            tracker.prepare (sr);
            clHp.highpass (sr, 2400.0, 0.7071);
            slam.prepare (sr);
            bank.prepare (sr);
            hissW.prepare (sr);
            preW.prepare (sr);
            beast.prepare (sr);
            cap = (int) (kMemSeconds * sr);
            mAudio.assign ((size_t) SLOTS * (size_t) cap, 0.0f);
            mMeta.assign ((size_t) SLOTS * 3, 0.0f);
            capture.prepare (sr, kMemSeconds);
            reset();
        }

        // ---- memory (the kit's hasMemory contract) ----
        int memSlots() const { return SLOTS; }
        int memSlotCap() const { return cap; }
        std::vector<float>& memAudio() { return mAudio; }
        std::vector<float>& memMeta() { return mMeta; }
        void setCaptureAllowed (bool b) { captureAllowed = b; }
        void memorySwapped()
        {
            if ((int) mAudio.size() < SLOTS * cap || (int) mMeta.size() < SLOTS * 3)
            {
                mAudio.assign ((size_t) SLOTS * (size_t) cap, 0.0f);
                mMeta.assign ((size_t) SLOTS * 3, 0.0f);
            }
            ++memVersion;
        }
        // for renders: the processor's packed memory (audio = slots one after another; meta = [rate, slots, (length, peak, flag) each]),
        // at the rate it was packed at (the caller renders at that rate)
        void loadPacked (const std::vector<float>& audio, const std::vector<float>& meta)
        {
            std::fill (mAudio.begin(), mAudio.end(), 0.0f);
            std::fill (mMeta.begin(), mMeta.end(), 0.0f);
            if (meta.size() < 2) return;
            const int inSlots = std::min ((int) meta[1], (int) (meta.size() - 2) / 3);
            size_t off = 0;
            for (int sl = 0; sl < inSlots; ++sl)
            {
                const int len = (int) meta[(size_t) (2 + sl * 3)];
                if (sl < SLOTS && len > 0 && off + (size_t) len <= audio.size())
                {
                    const int n = std::min (cap, len);
                    std::copy (audio.begin() + (long) off, audio.begin() + (long) off + n, mAudio.begin() + (long) sl * cap);
                    mMeta[(size_t) (sl * 3)] = (float) n;
                    mMeta[(size_t) (sl * 3 + 1)] = meta[(size_t) (3 + sl * 3)];
                    mMeta[(size_t) (sl * 3 + 2)] = meta[(size_t) (4 + sl * 3)];
                }
                off += (size_t) std::max (0, len);
            }
            ++memVersion;
        }
        int slotLength (int sl) const { return (int) mMeta.size() >= SLOTS * 3 ? (int) mMeta[(size_t) (sl * 3)] : 0; }
        const float* slotData (int sl) const { return mAudio.empty() ? nullptr : mAudio.data() + (size_t) sl * (size_t) cap; }

        // Renders: a pitch track worked out over the whole take (LichRender.h) replaces the live tracker.
        // f0 and voiced hold one value per 'hop' samples of the input; nullptr goes back to the live tracker.
        void setPitchTrack (const std::vector<float>* f0s, const std::vector<unsigned char>* vs, int hopSamples)
        {
            trackF0 = f0s; trackV = vs; trackHop = std::max (1, hopSamples);
        }

        void reset()
        {
            liveRing.clear(); dryRingL.clear(); dryRingR.clear(); gainRing.clear(); nzRing.clear(); rawRing.clear(); actRing.clear();
            inRing.clear(); voiceRing.clear();
            for (auto& r : tape) r.clear();
            marks.reset();
            for (auto* v : { &vMain, &vHarm, &vSub2, &vSec, &vSubR, &vGrowl, &vSpirit }) v->reset();
            for (auto& v : vMouth) v.reset();
            for (auto& v : vDead) v.reset();
            for (auto& r : ribRes) r.reset();
            for (auto* f : { &tiltLo, &tiltHi, &hp, &lp, &secHp, &secLp }) f->reset();
            idleBp.reset(); idleBp2.reset(); purrLp.s = 0.0;
            for (auto& l : distLp) l.s = 0.0;
            clHp.reset(); slam.reset();
            kwIn.reset(); kwL.reset(); kwR.reset();
            nzFast = 0.0; nzFloor = 3.0e-6; nzOpen = true; nzHold = 0; nzG = 1.0;
            nzBlocks.fill (1.0); nzBlockMin = 1.0; nzBlockN = 0; nzBlockPos = 0; nzWarm = (int) (0.2 * sr);
            lvE = 0.0; lvDb = 0.0; lvG = lvGt = 1.0; lvAct = false; lvN = 0;
            glFastE = glSlowE = 0.0; glG = glT = 1.0; glN = 0;
            for (auto* f : { &wLpA, &wLpB, &wBpHi, &wBpLo, &spiritLp, &pwLp, &pwHp }) f->reset();
            wEnv = 0.0; idleLp.s = 0.0;
            for (auto& l : polLp) l.s = 0.0;
            for (auto& b : polShelf) b.reset();
            gestOn = false; fireBark = false; gP = gT = gG = gR = 0.0; silentT = 10.0; idleG = 0.0; distS = 0.0;
            varPitch = varThroat = varGrowl = 0.0;
            snap = true; wgS = dgS = 0.0; dynS = 0.0; lvlSlow = 0.0; onsetHold = 0;
            reverb.reset(); limiter.reset();
            for (auto& f : formant) f.reset();
            for (auto& f : secFormant) f.reset();
            fxRing.clear(); echoRing.clear(); stutRing.clear(); combRing.clear();
            for (auto* f : { &subLpA, &subLpB, &spiritHp, &deEssHp, &breathBp, &gargleBp, &growlLp, &whisperLp, &whisperHp }) f->reset();
            voicedS = 0.0; voicedNow = false; voicedHold = 0; orgW1 = orgW2 = orgTgt = 0.0; orgT = roarT = 0;
            roarTgt = roarAmS = gargleS = 0.5; spMod = 0.0;
            echoLp.s = echoHp.s = 0.0;
            tracker.reset(); bank.reset(); hissW.reset(); preW.reset();
            beast.reset(); capture.reset(); beastRatio = 1.0; beastLf = 0.0; beastLfSet = false; beastCur = 1; beastOut = 0.0;
            mouthR1 = mouthR2 = 1.0; liveN = 0;
            dropT = 0; dropGain = 1.0; dropTgt = 1.0; holdN = 0;
            gateG = 1.0; dsG = 1.0; silentN = 0; pwK = -1; pwWait = 0;
            inPow = wetPow = 0.0; makeup = 1.0; mkTime = 0.0;
            possT = 0; possCents = possTgt = 0.0; stutLeft = 0;
            dryNzHold = 0;
            ctl = 0;
            dirty = true;
        }

        // Pre-Whisper needs 2 x 0.2 s of look-ahead while it's on (on top of the engine's own).
        // The voices re-speak you pulse by pulse, which needs a fixed look-ahead; the dry is delayed to match.
        int getLatencySamples() const { return limiter.latency() + latD + (pwOn ? pwD : 0); }
        int maxLatencySamples() const { return limiter.latency() + latD + pwD; }

        void setOutput (sk::OutMode m, double lfe)
        {
            spatial.setLfe (lfe);
            if (m != spatial.mode()) { spatial.setMode (m); dirty = true; }
        }

        void regenerate (unsigned int newSeed) { rng.seed (newSeed); }

        void command (int c) { if (c == cmdRestore) rotRamp = 0.0; if (c == cmdArm) capture.toggle(); }

        //======================================================================
        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i)
                if (v[i] != last[(size_t) i]) { changed = true; last[(size_t) i] = v[i]; }
            if (! changed && ! dirty) return;

            creature = std::max (0, std::min (kNumCreatures - 1, (int) std::lround (v[pCreature])));
            const auto& c = cr();
            // game parameters first: Size and Tier are macros that add to the knobs
            sizeIdx  = std::max (0, std::min (3, (int) std::lround (v[pSize])));
            tier     = std::max (0, std::min (2, (int) std::lround (v[pTier])));
            vary     = v[pVary] / 100.0;
            organic  = v[pOrganic] / 100.0;
            bark = 0; barkAmt = 0.0;   // (1.13: Bark was removed; the gesture code below stays dormant)
            creatureAmt = v[pCreatureAmt] / 100.0; clarity = v[pClarity] / 100.0;
            slam.set (v[pSquash] / 100.0, v[pPunch] / 100.0, v[pCrunch] / 100.0, v[pSlam] / 100.0);
            tDist    = v[pDistance] / 100.0;
            roomIdx = std::max (0, std::min (4, (int) std::lround (v[pEnv])));
            idleType = std::max (0, std::min (4, (int) std::lround (v[pIdle])));
            idleLvl  = v[pIdleLevel] / 100.0;
            auto c01 = [] (double x) { return std::max (0.0, std::min (1.0, x)); };
            // 3.4.0: a module whose power button is off plays none of what Tier / Size add (it kept playing them)
            const int mute = std::max (0, std::min (31, (int) std::lround (v[pMacroMute])));
            auto on = [mute] (int bit) { return (mute & (1 << bit)) == 0 ? 1.0 : 0.0; };

            pitchSt  = v[pPitch] + kSizePitch[sizeIdx];
            throat   = v[pThroat] + kSizeThroat[sizeIdx];
            tRib     = c01 (v[pRibcage] / 100.0 + kSizeRib[sizeIdx]);
            tRasp    = std::min (1.0, v[pRasp] / 100.0 + c.raspBias * (v[pRasp] > 0.5f ? 1.0 : 0.0));
            tDead    = c01 (v[pDead] / 100.0 + kTierDead[tier]);
            rotKnob  = v[pRot] / 100.0;
            decay    = std::max (0, std::min (2, (int) std::lround (v[pDecay])));
            width    = v[pWidth] / 100.0;
            mix      = v[pMix] / 100.0;
            outGain  = sk::dbToLin (v[pOutput]);
            limiter.setCeiling (sk::dbToLin (v[pCeiling]));
            tSub     = c01 (v[pSub] / 100.0 + on (kMuteSub) * (kSizeSub[sizeIdx] + kTierSub[tier]));
            subOct   = v[pSubOct] > 0.5f ? 2 : 1;
            tDbl     = c01 (v[pDoubles] / 100.0 + on (kMuteDbl) * kTierDbl[tier]);
            dblCount = std::max (1, std::min (NDBL, (int) std::lround (v[pDoubleCount])));
            if (tier == 2 && on (kMuteDbl) > 0.5) dblCount = std::max (3, dblCount);
            loose    = v[pLoose] / 100.0;
            tHarm    = c01 (v[pHarmony] / 100.0 + on (kMuteHarm) * kTierHarm[tier]);
            interval = std::max (0, std::min (5, (int) std::lround (v[pInterval])));
            tSpirit  = v[pSpirit] / 100.0;
            tChorus  = v[pChorus] / 100.0;
            chorusHz = v[pChorusRate];
            tremble  = v[pTremble] / 100.0;
            trembleHz = v[pTrembleRate];
            tHex     = v[pHex] / 100.0;
            hexHz    = v[pHexFreq];
            tEcho    = v[pEcho] / 100.0;
            echoD    = std::min (1.25 * sr, v[pEchoTime] * 0.001 * sr);
            echoFb   = v[pEchoFb] / 100.0;
            tGrowl   = c01 (v[pGrowl] / 100.0 + on (kMuteGrowl) * kTierGrowl[tier]);
            growlType = std::max (0, std::min (4, (int) std::lround (v[pGrowlType])));
            gateDb   = v[pGate];
            gateOn   = gateDb > -89.5;
            deEss    = v[pDeEss] / 100.0;
            autoLevel = v[pAutoLevel] > 0.5f;
            second   = std::max (0, std::min (kNumCreatures, (int) std::lround (v[pSecond]))) - 1;
            secSt    = v[pSecondPitch];
            secLvl   = v[pSecondLevel] / 100.0;
            if (tier == 2 && second < 0 && on (kMuteSecond) > 0.5) { second = creature; secSt = -12.0; secLvl = 0.4; }   // a boss has a lower voice under it
            preWhisper = v[pPreWhisper] / 100.0;
            pwOn     = preWhisper > 0.005;
            possess  = v[pPossess] / 100.0;
            levelerAmt = v[pLeveler] / 100.0; polish = v[pPolish] / 100.0; glueAmt = v[pGlue] / 100.0; tWeight = v[pWeight] / 100.0;
            beastAmt = v[pBeast] / 100.0;
            beastSel = std::max (0, std::min (4, (int) std::lround (v[pBeastSound])));
            beastFollow = v[pBeastFollow] / 100.0; beastShape = v[pBeastShape] / 100.0; beastPitch = v[pBeastPitch];
            mouthAmt = v[pMouth] / 100.0;
            tracking = v[pTracking] > 0.5f;
            inputVoice = v[pInput] < 0.5f && tracking;   // Voice mode re-speaks pulses at the tracked pitch; without tracking: plain grains
            if (tracking != trackingPrev) { trackingPrev = tracking; tracker.reset(); voicedS = 0.0; voicedNow = false; voicedHold = 0; }

            for (int i = 0; i < NDBL; ++i)
                dblBase[(size_t) i] = (0.012 + (0.006 + 0.05 * loose) * (0.35 + 0.65 * ((i * 0.618034) - std::floor (i * 0.618034)))) * sr;
            for (int i = 0; i < NDEAD; ++i)
            {
                const double sign = (i % 2 == 0) ? -1.0 : 1.0;
                deadCents[(size_t) i] = sign * c.spread * (0.6 + 0.4 * i)
                                      + (i == 3 ? c.deadOct * 100.0 : 0.0);
                deadDelay[(size_t) i] = (0.025 + 0.03 * i + c.deadLag * i) * sr;
                vDead[(size_t) i].delay = deadDelay[(size_t) i];
            }
            {
                const auto& e = kEnv[roomIdx];
                reverb.set (std::min (2.4, e.size * kSizeRoom[sizeIdx]), e.rt + e.rtDead * tDead, e.damp, e.mod);
                envSend = e.send; envMain = e.main;
            }
            // Polish: the soft top of the wet voice, the airy layers' band limits
            {
                const double fc = 20000.0 - 9000.0 * polish;
                for (auto& l : polLp) l.c = sk::lpCoef (fc, sr);
                for (auto& b : polShelf) b.highShelf (sr, 5500.0, -3.0 * polish);
                spiritLp.lowpass (sr, 14000.0 - 8000.0 * polish, 0.7071);
            }
            dirty = false;
        }

        //======================================================================
        inline void process (double inL, double inR, double* out)
        {
            // ---- clean input: gate (on everything), de-ess (on what becomes the creature) ----
            const double raw = 0.5 * (inL + inR);
            ++liveN;
            if ((capture.armed || capture.recording) && (int) mMeta.size() >= 3
                && capture.process (raw, captureAllowed, mAudio.data(), mMeta.data(), cap)) ++memVersion;   // ARM INPUT: the take, slot 0
            if (gateOn)
            {
                const double gl = gateEnv.process (raw);
                const double thr = sk::dbToLin (gateDb);
                if (gl > thr * 1.5) gateOpen = true;
                else if (gl < thr) gateOpen = false;
                gateG += ((gateOpen ? 1.0 : 0.0) - gateG) * (gateOpen ? 0.02 : 0.0004);
            }
            else gateG = 1.0;
            double xc = raw * gateG;
            // Polish: an adaptive expander that learns the room's noise floor (creature path only; the dry keeps its own gate)
            xc = cleanIn (xc);
            if (deEss > 0.001)
            {
                const double hf = deEssHp.process (xc);
                const double eh = dsEnvHf.process (hf), ea = dsEnvAll.process (xc);
                const double ratio = eh / (ea + 1.0e-6);
                const double thr = 0.55 - 0.3 * deEss;
                const double tgt = ratio > thr ? std::max (0.12, std::pow (thr / ratio, 1.0 + 2.0 * deEss)) : 1.0;
                dsG += (tgt - dsG) * (tgt < dsG ? 0.05 : 0.002);
                xc += (dsG - 1.0) * hf;
            }
            const double xRaw = xc;                        // cleaned, not yet levelled (Auto Level measures this)
            xc = level (xc);
            gainRing.push (nzG * lvG);   // what the creature path was given, to follow the delayed dry
            nzRing.push (nzG);
            rawRing.push (xRaw); actRing.push (nzOpen && lvE > 4.0e-4 ? 1.0 : 0.0);
            liveRing.push (xc);
            dryRingL.push (inL * gateG);
            dryRingR.push (inR * gateG);

            // with Pre-Whisper on, the creature (and the dry) runs pwD late; the whisper reads ahead
            double x, dL, dR;
            if (pwOn) x = liveRing.readInt (pwD);
            else      x = xc;
            if (! pwOn) { dL = dryRingL.readInt (latD); dR = dryRingR.readInt (latD); }
            else        { dL = dryRingL.readInt (pwD + latD); dR = dryRingR.readInt (pwD + latD); }

            inRing.push (x);
            if (tracking && trackF0 == nullptr) tracker.push (x);
            marks.push (x, voicedNow, trackF0 != nullptr ? trackF0At() : tracker.f0);
            const double lvl = env.process (x);
            {   // (with Pre-Whisper the creature runs 0.4 s late: what it is matched to is delayed the same)
                const double k = kwIn.process (pwOn ? rawRing.readInt (pwD) : xRaw);
                inPow += (k * k - inPow) * powK;
                actNow = (pwOn ? actRing.readInt (pwD) : (nzOpen && lvE > 4.0e-4 ? 1.0 : 0.0)) > 0.5;
            }

            if (--ctl <= 0) { ctl = kCtl; control (lvl); }

            const auto& c = cr();
            // ---- the voice, shifted (window sized to your pitch) ----
            double v = run (vMain);
            voiceRing.push (v);   // always, so a vibrato that comes in reads a filled ring
            if (tkVibMix > 0.0)   // (eased: a creature change or Tremble from 0 fades the vibrato in and out, no jump)
            {
                const double vs = vibSample();
                v = tkVibMix >= 1.0 ? vs : v + (vs - v) * tkVibMix;
            }
            if (idleG > 0.0) v += idleSample();
            if (harmAmt > 0.001) v += run (vHarm) * harmAmt * 0.8; else vHarm.sleep();
            // ---- the Beast: your animal recordings, following the voice (aligned with it: the input latD ago) ----
            if (beastAmt > 0.001 || mouthAmt > 0.001)
            {
                const double xd = inRing.readInt (latD);
                const double ve = beast.listen (xd);
                beastOut = 0.0;
                if (beastAmt > 0.001)
                {
                    bool onset = false;
                    if (ve < 0.004) ++beast.quietN;
                    else { onset = beast.quietN > (int) (0.15 * sr); beast.quietN = 0; }
                    if (onset && beastSel == 4)   // Cycle: the next recording that is there
                        for (int t = 0; t < 4; ++t) { beastCur = beastCur % 4 + 1; if (slotLength (beastCur) > 0) break; }
                    const int sl = beastSel == 4 ? beastCur : beastSel + 1;
                    const int len = slotLength (sl);
                    if (len > 0) beastOut = beast.process (slotData (sl), len, beastRatio, beastShape, onset, rng) * beastAmt * 1.1;
                    v += beastOut;
                }
            }
            if (tkMouths > 0.0)
                for (int i = 0; i < 2; ++i) v += run (vMouth[(size_t) i]) * tkMouths * 0.38;
            else for (auto& m : vMouth) m.sleep();

            // ---- throat: the voice's own shape moved, then the creature's resonances ----
            if (bankOn || bankX > 0.0)
            {
                bankX += ((bankOn ? 1.0 : 0.0) - bankX) * 0.002;
                if (bankX < 1.0e-4 && ! bankOn) bankX = 0.0;
                const double b = bank.process (v);
                v += (b - v) * bankX;
            }
            v = hp.process (v);
            for (auto& f : formant) v = f.process (v);
            v = tiltHi.process (tiltLo.process (v));

            // ---- ribcage: a few damped chest resonances (they ring a little after each syllable) ----
            if (ribAmt > 0.001)
            {
                double rb = 0.0;
                for (int i = 0; i < 4; ++i) rb += ribRes[(size_t) i].process (v) * kRibW[i];
                v += rb * ribAmt;
            }

            // ---- rasp ----
            if (rasp > 0.001)
            {
                growlPh += (c.growlHz * (1.0 + 0.15 * growlNow)) / sr;
                if (growlPh >= 1.0) growlPh -= 1.0;
                const double flutter = c.growlHz > 0.0 ? 1.0 - 0.55 * rasp * (0.5 + 0.5 * sk::sin01 (growlPh)) : 1.0;
                const double drive = 1.0 + 5.0 * rasp;   // (was 14: gentler, so Rasp stays clean longer)
                double r = std::tanh (v * drive) / std::sqrt (drive) * flutter;
                if (tkSub > 0.0) r += run (vSubR) * tkSub * rasp * 0.9; else vSubR.sleep();
                v = v + (r * 1.3 - v) * rasp;
            }

            // ---- growl ----
            const double vl = voiceEnv.process (v);
            if (growl > 0.001) v = growlSample (v);
            if (! (growl > 0.001 && growlType == 1)) vGrowl.sleep();

            // ---- the creature's own tricks ----
            // (3.2.2: the tricks are eased from one creature to the next, like its tone, instead of swapping on the spot)
            if (tkBuzz > 0.0)
            {
                buzzPh += tkBuzzHz * (1.0 + 0.04 * growlNow) / sr;
                if (buzzPh >= 1.0) buzzPh -= 1.0;
                const double sq = 0.5 + 0.5 * std::tanh (4.0 * sk::sin01 (buzzPh));
                v *= 1.0 - tkBuzz + tkBuzz * sq * 1.7;
            }
            if (tkComb > 0.0)
            {
                const double cb = combRing.read (combD);
                combRing.push (sk::clampd (v + cb * 0.55, -3.0, 3.0));
                const double wet = v * 0.6 + cb * 0.5;
                v = tkComb >= 1.0 ? wet : v + (wet - v) * tkComb;
                if (tkCrush > 0.0)
                {
                    const double q = 48.0;
                    v += (std::round (v * q) / q - v) * tkCrush;
                }
            }
            v = lp.process (v);

            // ---- the second voice (3.2.2: faded in and out over about 10 ms; another creature fades out first) ----
            {
                const int want = secondWanted();
                if (want != secCur && (secCur < 0 || secG < 1.0e-4))
                {
                    secCur = want;
                    if (secCur >= 0) secondTone (std::pow (2.0, throatS / 12.0));
                }
                const double t = secCur >= 0 && secCur == want ? secLvl : 0.0;
                secG += (t - secG) * fadeK;
                if (std::abs (t - secG) < 1.0e-7) secG = t;
            }
            if (secCur >= 0 && secG > 0.0)
            {
                const auto& s = table()[secCur];
                double w = run (vSec);
                w = secHp.process (w);
                for (auto& f : secFormant) w = f.process (w);
                const double r2 = std::min (1.0, rasp * 0.6 + s.raspBias * 2.0);
                if (r2 > 0.001)
                {
                    secGrowlPh += (s.growlHz > 0.0 ? s.growlHz : 0.0) / sr;
                    if (secGrowlPh >= 1.0) secGrowlPh -= 1.0;
                    const double drive = 1.0 + 4.5 * r2;
                    const double fl = s.growlHz > 0.0 ? 1.0 - 0.5 * r2 * (0.5 + 0.5 * sk::sin01 (secGrowlPh)) : 1.0;
                    w = w + (std::tanh (w * drive) / std::sqrt (drive) * fl * 1.3 - w) * r2;
                }
                if (s.buzz > 0.0)
                {
                    secBuzzPh += s.buzzHz / sr;
                    if (secBuzzPh >= 1.0) secBuzzPh -= 1.0;
                    w *= 1.0 - s.buzz + s.buzz * (0.5 + 0.5 * std::tanh (4.0 * sk::sin01 (secBuzzPh))) * 1.7;
                }
                w = secLp.process (w);
                v += w * secG * 0.85;
                secLvlNow = std::max (secLvlNow * 0.9995, std::abs (w * secG));
            }
            else vSec.sleep();

            // ---- hex: ring modulation ----
            if (hex > 0.001)
            {
                hexPh += hexHz / sr;
                if (hexPh >= 1.0) hexPh -= 1.0;
                const double hx = hex * (1.0 - 0.3 * polish);
                v = v * (1.0 - hx) + v * sk::sin01 (hexPh) * hx * 1.4;
            }

            // ---- sub (synthesised from your tracked pitch while you sing; shifted otherwise) and spirit ----
            if (subAmt > 0.001)
            {
                const double sh = subLpB.process (subLpA.process (run (vSub2)));
                subPh += subHz / sr;
                if (subPh >= 1.0) subPh -= 1.0;
                const double s1 = sk::sin01 (subPh);
                const double syn = (s1 + 0.18 * sk::sin01 (2.0 * subPh)) * vl * 1.6;
                const double sb = sh + (syn - sh) * voicedS * (1.0 - 0.8 * organic);   // organic: the sub is mostly your own voice, an octave down
                subWob += (rng.bip() * 0.02 - subWob) * 0.0004; subPh += subHz / sr * organic * subWob;   // and its pitch wanders a little
                v += std::tanh (sb * 3.0) * subAmt * 0.75;
            }
            else vSub2.sleep();
            if (spirit > 0.001)
            {
                spMod += (rng.bip() - spMod) * 0.0026;   // the same flutter depth as before, but slow (about 20 Hz)
                v += spiritLp.process (spiritHp.process (run (vSpirit))) * spirit * (0.9 + 0.25 * sk::clampd (spMod * 28.0, -1.0, 1.0));
            }
            else vSpirit.sleep();

            // ---- weight: body on the bass and harmonics that carry it (level-independent saturation of the low band) ----
            if (weightAmt > 0.001)
            {
                const double lo = wLpB.process (wLpA.process (v));
                wEnv += (std::abs (lo) - wEnv) * (std::abs (lo) > wEnv ? wEnvA : wEnvR);
                const double n = lo / (wEnv + 2.0e-3);
                const double h = (std::tanh (2.2 * n + 0.45) - 0.4219) * wEnv;
                const double hb = wBpLo.process (wBpHi.process (h));
                v += hb * weightAmt * 0.9 + lo * weightAmt * 0.28;
            }

            // ---- possession: stutters ----
            stutRing.push (v);
            if (stutLeft > 0)
            {
                const int k = stutK % stutS;
                const double fade = std::min (1.0, std::min ((double) k, (double) (stutS - k)) / (0.003 * sr));
                v = stutRing.read ((double) (stutS + stutK - k)) * fade;
                ++stutK;
                --stutLeft;
            }

            // the voice so far feeds the chorus, the doubles and the echo
            // 1.13: Creature (a crossfade to your own voice, latency-aligned) and Clarity (your own consonants over the top)
            const double dg = gainRing.readInt (pwOn ? pwD + latD : latD);
            crAmtS += (creatureAmt - crAmtS) * fadeK;   // 3.2.2: smoothed (it is the A/B control: flipping it never clicks)
            if (std::abs (creatureAmt - crAmtS) < 1.0e-7) crAmtS = creatureAmt;
            if (crAmtS < 1.0) v += (0.5 * (dL + dR) * dg - v) * (1.0 - crAmtS);
            if (clarity > 0.001) v += clHp.process (0.5 * (dL + dR) * dg) * clarity * 0.9;
            fxRing.push (v);
            double wL = 0.0, wR = 0.0;

            // ---- chorus ----
            if (chorus > 0.001)
            {
                chPh += chorusHz / sr;
                if (chPh >= 1.0) chPh -= 1.0;
                const double depth = 0.0035 * sr, base = 0.011 * sr;
                const double a = fxRing.read (base + depth * (0.5 + 0.5 * sk::sin01 (chPh)));
                const double b2 = fxRing.read (base + depth * (0.5 + 0.5 * sk::sin01 (chPh + 0.5)));
                wL += a * chorus * 0.8;
                wR += b2 * chorus * 0.8;
                v *= 1.0 - 0.3 * chorus;
            }

            // ---- echo ----
            double echoOut = 0.0;
            if (echoAmt > 0.001 || echoTail > 1.0e-5)
            {
                if (echoD != echoTo && echoX >= 1.0) { echoFrom = echoTo; echoTo = echoD; echoX = 0.0; }   // 3.2.2: a new time crossfades over 20 ms
                double e = echoRing.read (echoTo);
                if (echoX < 1.0) { e = echoRing.read (echoFrom) + (e - echoRing.read (echoFrom)) * echoX; echoX = std::min (1.0, echoX + echoXStep); }
                double fbk = echoLp.process (e);
                fbk -= echoHp.process (fbk);
                echoRing.push (sk::clampd (v * echoAmt + fbk * echoFb, -3.0, 3.0));
                echoOut = e;
                echoTail = std::max (echoTail * 0.99995, std::abs (e));
            }

            // ---- the dead ----
            spatial.begin (bus);
            double deadSum = 0.0;
            if (dead > 0.001)
            {
                for (int i = 0; i < NDEAD; ++i)
                {
                    double d = run (vDead[(size_t) i]);
                    d = deadTone[(size_t) i].process (d);
                    const double g = dead * 0.42 * deadGain[(size_t) i];
                    bus.add (d * g, deadPan[(size_t) i]);
                    deadSum += d * g;
                    deadLvl[(size_t) i] = std::max (deadLvl[(size_t) i] * 0.9995, std::abs (d * g));
                }
            }
            else for (auto& d : vDead) d.sleep();

            // ---- doubles ----
            double dblSum = 0.0;
            if (dblAmt > 0.001)
            {
                const double g = dblAmt * 0.75 / std::sqrt ((double) dblCount);
                for (int i = 0; i < dblCount; ++i)
                {
                    const double d = fxRing.read (dblBase[(size_t) i] + dblMod[(size_t) i]) * g;
                    bus.add (d, dblPan[(size_t) i]);
                    dblSum += d;
                }
            }

            // ---- pre-whisper: the coming words, reversed and whispered, swelling into them ----
            double pw = 0.0;
            if (pwOn) pw = preWhisperSample (xc);
            if (pw != 0.0) bus.add (pw, pwPan);

            // ---- the main voice, centred; the chorus and echo at the sides ----
            bus.add (v, centre);
            bus.add (wL + echoOut * 0.6, sideL);
            bus.add (wR + echoOut * 0.6, sideR);

            // the room (Environment), and how far away you are (Distance: quieter, duller, more room)
            double o[8], rl, rr;
            reverb.processMulti (deadSum * 0.6 + dblSum * 0.15 + echoOut * 0.25 + v * 0.05 * dead + pw * 0.5 + v * envMain + (v + wL + wR) * 0.5 * distS, o, rl, rr);
            const double rs = envSend * (1.0 + 1.2 * distS);
            for (double& oo : o) oo *= rs;
            spatial.reverb (bus, o, rl * 0.5 * rs, rr * 0.5 * rs);

            // ---- rot ----
            if (rotNow > 0.002) rotBus();

            // ---- out: the wet alone, level-matched to you (Auto Level), then the dry ----
            spatial.render (bus, out);
            const int no = spatial.outputs();
            {   // the soft top of the wet voice (3.2.2: faded in and out, so Polish to or from 0 never jumps)
                const double pt = polish > 0.001 ? 1.0 : 0.0;
                polMix += (pt - polMix) * fadeK;
                if (std::abs (pt - polMix) < 1.0e-6) polMix = pt;
                if (polMix > 0.0)
                    for (int i = 0; i < no && i < (int) polLp.size(); ++i)
                    {
                        const double f = polLp[(size_t) i].process (polShelf[(size_t) i].process (out[i]));
                        out[i] = polMix >= 1.0 ? f : out[i] + (f - out[i]) * polMix;
                    }
            }
            glue (out, no);
            double wp = 0.0;
            {
                const double kl = kwL.process (out[0]), kr = kwR.process (out[1]);
                wp = kl * kl + kr * kr;
                for (int i = 2; i < no; ++i) wp += out[i] * out[i];
            }
            wetPow += (wp * 0.5 - wetPow) * powK;
            wgS += (outGain * mix * (autoLevel ? makeup : 1.0) * std::pow (10.0, -14.0 * distS / 20.0) - wgS) * 0.003;   // far away is quieter (after Auto Level, which would undo it)
            dgS += (outGain * (1.0 - mix) - dgS) * 0.003;
            for (int i = 0; i < no; ++i) out[i] *= wgS;
            if (distS > 0.001) for (int i = 0; i < no && i < (int) distLp.size(); ++i) out[i] = distLp[(size_t) i].process (out[i]);
            // the dry follows the expander too (3.2.2: after Polish goes to 0, until its delayed gain is back at 1: no jump)
            if (polish > 0.001 || nzG < 1.0) dryNzHold = pwD + latD + 2; else if (dryNzHold > 0) --dryNzHold;
            const double dN = dryNzHold > 0 ? nzRing.readInt (pwOn ? pwD + latD : latD) : 1.0;
            out[0] += dL * dgS * dN;
            out[1] += dR * dgS * dN;
            if (no > 2) slam.processMulti (out, no);       // 3.2.2: on every output in 5.1 / 7.1 (the voice is in the centre)
            else if (no == 2) slam.process (out[0], out[1]);   // 1.13: Squash, Punch, Crunch and Slam (skipped when all are 0)
            limiter.process (out, no);
            outLvl = std::max (outLvl * 0.9997, std::abs (out[0]) + std::abs (out[1]));
            jawNow = jawEnv.process (v);
        }

        void fillView (View& vw) const
        {
            vw.level = (float) std::min (1.0, outLvl * 2.0);
            vw.jaw = (float) std::min (1.0, jawNow * 6.0);
            vw.rasp = (float) rasp;
            vw.doubles = (float) dblAmt;
            vw.doubleCount = dblCount;
            vw.spirit = (float) spirit;
            vw.hex = (float) hex;
            vw.dead = (float) dead;
            vw.rotNow = (float) rotNow;
            vw.creature = creature;
            vw.growl = (float) growl;
            vw.growlType = growlType;
            vw.f0 = tracker.voiced ? (float) tracker.f0 : 0.0f;   // (a render's track is not shown)
            vw.voiced = tracker.voiced;
            vw.gated = gateOn && gateG < 0.1;
            vw.possessed = (float) possFlash;
            vw.whisper = pwK >= 0 ? (float) std::min (1.0, (double) pwK / pwL) : 0.0f;
            vw.secondCreature = second;
            vw.second = (float) std::min (1.0, secLvlNow * 6.0);
            for (int i = 0; i < NDEAD; ++i) vw.deadLevel[(size_t) i] = (float) std::min (1.0, deadLvl[(size_t) i] * 8.0);
            vw.dropouts = dropCount;
            vw.memVersion = memVersion; vw.captures = capture.captures; vw.armed = capture.armed; vw.recording = capture.recording;
            vw.recProgress = (float) capture.progress();
            vw.beastMask = 0;
            for (int sl = 1; sl < SLOTS; ++sl) if (slotLength (sl) > 0) vw.beastMask |= 1 << (sl - 1);
            vw.beastPlaying = beastAmt > 0.001 ? (beastSel == 4 ? beastCur : beastSel + 1) : -1;
            vw.beast = (float) std::min (1.0, std::abs (beastOut) * 4.0);
            vw.mouthF1 = (float) beast.f1; vw.mouthF2 = (float) beast.f2;
            vw.bark = (float) std::min (1.0, std::abs (gP) / 500.0 + std::abs (gT) / 5.0);
            vw.barkKind = gestOn ? bark : 0;
            vw.idle = (float) (idleG * std::min (1.0, idleEnv + 0.2));
            vw.distance = (float) distS;
            vw.tier = tier; vw.size = sizeIdx;
        }

        // 3.4.0: the bits of Tier Mute (a module's power button off also mutes what Tier / Size add to it)
        enum { kMuteGrowl = 0, kMuteSub = 1, kMuteDbl = 2, kMuteHarm = 3, kMuteSecond = 4 };
        static int muteBit (int param)
        {
            switch (param)
            {
                case pGrowl: return kMuteGrowl; case pSub: return kMuteSub; case pDoubles: return kMuteDbl;
                case pHarmony: return kMuteHarm; case pSecondLevel: return kMuteSecond; default: return -1;
            }
        }

        // What Size and Tier add on top of a module's knob (0 to 1; the chain shows it). Second Voice: a Boss with none set gets 0.4.
        static double macroAdd (int param, int tierIdx, int size)
        {
            tierIdx = std::max (0, std::min (2, tierIdx)); size = std::max (0, std::min (3, size));
            switch (param)
            {
                case pSub:     return kSizeSub[size] + kTierSub[tierIdx];
                case pDoubles: return kTierDbl[tierIdx];
                case pHarmony: return kTierHarm[tierIdx];
                case pGrowl:   return kTierGrowl[tierIdx];
                default:       return 0.0;
            }
        }

    private:
        static constexpr int kCtl = 64;
        static constexpr double kAutoLift = 1.259;   // Auto Level lands 2 dB above your voice
        static constexpr double kLink = 0.8;        // how far the formants follow the pitch (a lower voice is a bigger creature)
        // Size (Small, Medium, Large, Colossal) and Tier (Minion, Elite, Boss) add to the knobs
        static constexpr double kSizePitch[4] = { 4.0, 0.0, -4.0, -9.0 }, kSizeThroat[4] = { 4.0, 0.0, -4.0, -8.0 };
        static constexpr double kSizeRib[4] = { -0.15, 0.0, 0.10, 0.25 }, kSizeSub[4] = { 0.0, 0.0, 0.10, 0.30 }, kSizeRoom[4] = { 0.75, 1.0, 1.2, 1.5 };
        static constexpr double kTierSub[3] = { 0.0, 0.25, 0.45 }, kTierDead[3] = { 0.0, 0.15, 0.25 }, kTierGrowl[3] = { 0.0, 0.10, 0.20 };
        static constexpr double kTierDbl[3] = { 0.0, 0.0, 0.35 }, kTierHarm[3] = { 0.0, 0.0, 0.25 };
        // The rooms: reverb size, RT60 (+ more with the Dead), damping, movement, and how much of it you hear. Tomb is the original room.
        struct Room { double size, rt, rtDead, damp, mod, send, main; };   // main: how much of your voice goes to the room (Tomb: only the Dead, as before)
        static constexpr Room kEnv[5] = { { 1.6, 2.2, 1.5, 3800.0, 0.8, 1.00, 0.00 }, { 2.3, 4.2, 1.0, 2600.0, 1.0, 1.30, 0.30 }, { 0.7, 1.2, 0.8, 5200.0, 0.4, 0.90, 0.20 },
                                          { 1.2, 0.9, 0.5, 6500.0, 1.2, 0.55, 0.14 }, { 2.0, 0.5, 0.2, 9000.0, 0.3, 0.25, 0.04 } };
        static constexpr double kRibW[4] = { 0.9, 0.7, 0.5, 0.4 };
        static constexpr double kRibDecay[4] = { 0.020, 0.016, 0.012, 0.010 };

        struct Creature
        {
            double f[3], g[3], tilt, rib[2], growlHz, raspBias, sub, spread, deadOct, deadLag, lp, hp, vib, vibHz, rotBias;
            double buzz, buzzHz, mouths, monoHz, crush;
        };

        static const Creature* table()
        {
            static const Creature t[kNumCreatures] =
            {
                //  formants Hz             gains dB        tilt  ribcage ms      growl  rasp+ sub   spread oct    lag     lp       hp     vib   vibHz rot+   buzz  buzzHz mouths mono  crush
                { { 380, 1100, 2400 },  { 13, 10, 8 },  -3.0, { 3.8, 5.8 },    55.0, 0.35, 0.2, 18.0,  0.0, 0.004,  6800.0,  70.0,  0.0, 0.0, 0.0,   0.0,   0.0, 0.0,   0.0, 0.0 },  // Ghoul
                { { 600, 1800, 3800 },  { 8, 14, 15 },   7.0, { 1.8, 3.0 },     0.0, 0.00, 0.0, 38.0, 12.0, 0.012, 13000.0, 220.0, 22.0, 4.5, 0.0,   0.0,   0.0, 0.0,   0.0, 0.0 },  // Wraith
                { { 260, 920, 2200 },   { 15, 9, 11 },  -4.0, { 7.2, 11.5 },   40.0, 0.18, 0.65, 24.0,-12.0, 0.024,  8500.0,  40.0,  0.0, 0.0, 0.0,   0.0,   0.0, 0.0,   0.0, 0.0 },  // Lich
                { { 1100, 2900, 4800 }, { 14, 18, 16 },  8.0, { 1.4, 2.2 },     0.0, 0.08, 0.0, 50.0, 12.0, 0.010, 15000.0, 320.0, 42.0, 6.5, 0.0,   0.0,   0.0, 0.0,   0.0, 0.0 },  // Banshee
                { { 420, 1200, 2600 },  { 11, 10, 7 },  -1.0, { 4.5, 6.8 },    48.0, 0.30, 0.2, 14.0,  0.0, 0.006,  5500.0, 100.0,  0.0, 0.0, 0.40,  0.0,   0.0, 0.0,   0.0, 0.0 },  // Revenant
                { { 180, 580, 1600 },   { 17, 12, 8 },  -8.0, { 8.5, 12.8 },   46.0, 0.45, 0.95, 20.0,-12.0, 0.018,  7500.0,  30.0,  0.0, 0.0, 0.0,   0.0,   0.0, 0.0,   0.0, 0.0 },  // Demon
                { { 160, 520, 1400 },   { 18, 14, 9 },  -9.0, { 10.5, 15.6 },  32.0, 0.35, 0.85, 16.0,-12.0, 0.025,  7000.0,  25.0,  0.0, 0.0, 0.0,   0.0,   0.0, 0.0,   0.0, 0.0 },  // Dragon
                { { 320, 780, 1900 },   { 14, 11, 7 },  -4.0, { 6.2, 9.4 },    52.0, 0.40, 0.5, 16.0,  0.0, 0.008,  7500.0,  45.0,  0.0, 0.0, 0.0,   0.0,   0.0, 0.0,   0.0, 0.0 },  // Orc / Troll
                { { 850, 2100, 4100 },  { 12, 17, 14 },  6.0, { 1.5, 2.5 },    68.0, 0.28, 0.0, 22.0, 12.0, 0.006, 13500.0, 240.0, 14.0, 8.5, 0.0,   0.0,   0.0, 0.0,   0.0, 0.0 },  // Goblin
                { { 1300, 3100, 5600 }, { 14, 16, 15 },  4.0, { 1.1, 1.8 },     0.0, 0.18, 0.2, 38.0,  0.0, 0.003, 12500.0, 200.0,  0.0, 0.0, 0.0,   0.75, 185.0, 0.0,  0.0, 0.0 },  // Insectoid
                { { 240, 880, 2300 },   { 15, 8, 12 },  -3.0, { 9.5, 14.2 },   35.0, 0.22, 0.6, 45.0,-12.0, 0.028,  8500.0,  35.0, 12.0, 1.5, 0.0,   0.0,   0.0, 1.0,   0.0, 0.0 },  // Eldritch
                { { 750, 1650, 2800 },  { 14, 12, 13 },  2.0, { 3.2, 4.8 },     0.0, 0.10, 0.0,  6.0,  0.0, 0.004,  8000.0,  90.0,  0.0, 0.0, 0.0,   0.0,   0.0, 0.0, 110.0, 0.75 }, // Construct
            };
            return t;
        }
        const Creature& cr() const { return table()[creature]; }

        static double rt (double cents) { return sk::clampd (std::pow (2.0, cents / 1200.0), 0.2, 4.0); }

        // the second voice that should sound (-1: none); its tone (k: the throat's frequency ratio)
        int secondWanted() const { return second >= 0 && secLvl > 0.001 ? second : -1; }
        void secondTone (double k)
        {
            const auto& sc2 = table()[secCur];
            for (int i = 0; i < 3; ++i)
                secFormant[(size_t) i].peaking (sr, std::min (0.45 * sr, sc2.f[i] * k), 1.6 + 0.4 * i, std::min (9.0, sc2.g[i] * 0.6) * (0.5 + 0.5 * dynS));
            secHp.highpass (sr, sc2.hp, 0.7);
            secLp.lowpass (sr, sc2.lp, 0.7);
        }

        // makes a Resonator peak at 1 (its own peak gain depends on pitch and decay)
        double resNorm (double hz, double decayS) const
        {
            hz = sk::clampd (hz, 20.0, sr * 0.45);
            const double r = std::exp (-6.9078 / (std::max (decayS, 0.001) * sr)), w = sk::twoPi * hz / sr;
            const std::complex<double> z1 = std::polar (1.0, -w), z2 = std::polar (1.0, -2.0 * w);
            const double den = std::abs (1.0 - 2.0 * r * std::cos (w) * z1 + r * r * z2);
            return den > 1.0e-9 ? den / ((1.0 - r) * 2.0) : 1.0;
        }

        inline double run (PsolaVoice& pv)
        {
            return pv.process (marks, inRing, marks.n - 1, (double) latD, inputVoice, voicedNow, periodNow, sr, rng);
        }

        //======================================================================
        void control (double lvl)
        {
            const auto& c = cr();
            const double dt = kCtl / sr;
            growlNow = growlDrift.process (rng, kCtl);

            // ---- phrases: a new take (Variation) and a reaction (Bark) start when a word follows a silence ----
            {
                if (lvl < 0.006) silentT += dt;
                if (lvl > 0.02)
                {
                    if (silentT > 0.3)
                    {
                        if (vary > 0.001) { varPitch = vary * 1.2 * rng.bip(); varThroat = vary * 1.0 * rng.bip(); varGrowl = vary * 0.12 * rng.bip(); }
                        if (bark > 0) { gestOn = true; gestT = 0.0; }
                    }
                    silentT = 0.0;
                }
                if (vary < 0.001) varPitch = varThroat = varGrowl = 0.0;
                if (fireBark) { fireBark = false; if (bark > 0) { gestOn = true; gestT = 0.0; } }
                updateGesture (dt);
            }

            // ---- smooth what the knobs move (no zipper noise, no clicks on preset or creature changes) ----
            const double cf = snap ? 1.0 : 0.12, tf = snap ? 1.0 : 0.03;
            snap = false;
            auto sm = [cf] (double& x, double t) { x += (t - x) * cf; if (t == 0.0 && x < 0.0015) x = 0.0; };
            sm (ribAmt, tRib); sm (rasp, tRasp); sm (dead, tDead); sm (dblAmt, tDbl); sm (subAmt, tSub);
            sm (harmAmt, tHarm); sm (spirit, tSpirit); sm (chorus, tChorus); sm (echoAmt, tEcho);
            sm (hex, tHex); sm (growl, std::max (0.0, std::min (1.0, tGrowl + varGrowl + gG)));
            sm (distS, tDist); sm (weightAmt, tWeight);
            if (cf >= 1.0)   // a fresh start: everything at its setting at once
            {
                crAmtS = creatureAmt; polMix = polish > 0.001 ? 1.0 : 0.0;
                echoFrom = echoTo = echoD; echoX = 1.0;
                secCur = secondWanted(); secG = secCur >= 0 ? secLvl : 0.0;
            }
            pitchS += (pitchSt + varPitch + gP * 0.01 - pitchS) * (cf > 0.5 ? 1.0 : 0.08);
            throatS += (throat + varThroat + gT - throatS) * (cf > 0.5 ? 1.0 : 0.08);
            {
                const double fcD = 20000.0 * std::pow (0.09, distS);   // far away: duller
                for (auto& l : distLp) l.c = sk::lpCoef (fcD, sr);
                const bool wantIdle = idleType > 0 && silentT > 0.35;
                idleG += ((wantIdle ? 1.0 : 0.0) - idleG) * (wantIdle ? 0.03 : 0.25);
                if (! wantIdle && idleG < 0.002) idleG = 0.0;
                if (idleType == 2) idleBp2.bandpass (sr, 650.0 + 450.0 * idleEnv, 7.0);
            }
            {
                const double ldb = 20.0 * std::log10 (lvl + 1.0e-6);
                dynS += (sk::clampd ((ldb + 40.0) / 30.0, 0.0, 1.0) - dynS) * 0.08;   // -40 dB .. -10 dB
            }
            growlE = growl * (0.55 + 0.45 * dynS);

            // ---- the creature's tone, eased from one creature to the next ----
            auto ease = [tf] (double& x, double t) { x += (t - x) * tf; };
            for (int i = 0; i < 3; ++i) { ease (tn.f[i], c.f[i]); ease (tn.g[i], c.g[i]); }
            ease (tn.tilt, c.tilt); ease (tn.rib0, c.rib[0]); ease (tn.rib1, c.rib[1]);
            ease (tn.lp, c.lp); ease (tn.hp, c.hp);
            {   // 3.2.2: and its tricks (buzz, comb, crush, the rasp's sub, mouths, vibrato), which used to swap on the spot
                auto easeTo = [tf] (double& x, double t) { x += (t - x) * tf; if (std::abs (t - x) < 1.0e-6) x = t; };
                if (c.monoHz > 0.0 && tkComb == 0.0) combRing.clear();   // the comb comes in from silence
                easeTo (tkBuzz, c.buzz); if (c.buzzHz > 0.0) tkBuzzHz = c.buzzHz;
                easeTo (tkComb, c.monoHz > 0.0 ? 1.0 : 0.0); easeTo (tkCrush, c.crush);
                easeTo (tkSub, c.sub); easeTo (tkMouths, c.mouths); easeTo (tkVib, c.vib);
                easeTo (tkVibMix, c.vib > 0.0 || tremble > 0.001 ? 1.0 : 0.0);
            }
            const double k = std::pow (2.0, throatS / 12.0);
            const double wob = 1.0 + 0.05 * (growlNow - 0.5);
            for (int i = 0; i < 3; ++i)   // the resonances open up as you get louder
            {
                // Mouth (3.2.0): the first resonance follows your F1, the others your F2 (the third half as far)
                const double mm[3] = { std::pow (mouthR1, mouthAmt), std::pow (mouthR2, mouthAmt), std::pow (mouthR2, 0.5 * mouthAmt) };
                formant[(size_t) i].peaking (sr, std::min (0.45 * sr, tn.f[i] * k * wob * mm[i]), 1.6 + 0.4 * i, std::min (9.0, tn.g[i] * 0.6) * (0.5 + 0.5 * dynS));
            }
            tiltLo.lowShelf (sr, 250.0, -throatS * 0.35 + tn.tilt * -0.9);
            tiltHi.highShelf (sr, 3200.0, throatS * 0.4 + tn.tilt * 1.4);
            hp.highpass (sr, tn.hp, 0.7);
            lp.lowpass (sr, tn.lp, 0.7);
            if (ribAmt > 0.001)
            {
                const double fk = std::pow (2.0, throatS / 24.0);
                const double f0r = 1000.0 / std::max (0.8, tn.rib1) * fk, f1r = 1000.0 / std::max (0.8, tn.rib0) * fk;
                const double fr[4] = { f0r, f1r, f0r * 2.37, f1r * 2.91 };
                for (int i = 0; i < 4; ++i) ribRes[(size_t) i].set (sr, fr[i], kRibDecay[i], resNorm (fr[i], kRibDecay[i]));
            }
            if (secCur >= 0) secondTone (k);
            if (c.monoHz > 0.0) combD = std::min (0.025 * sr, sr / (c.monoHz * std::pow (2.0, pitchS / 12.0)));

            // ---- pitch: your voice is tracked, every voice follows (Construct: a dead monotone) ----
            const double f0 = trackF0 != nullptr ? trackF0At() : tracker.f0;
            const bool trkVoiced = tracking && (trackF0 != nullptr ? trackVoicedAt() : tracker.voiced);
            // the Beast bends with your pitch around its own long average; Mouth reads the vowel while you are voiced
            if (trkVoiced)
            {
                const double l2 = std::log2 (std::max (40.0, f0));
                if (! beastLfSet) { beastLf = l2; beastLfSet = true; }
                beastLf += (l2 - beastLf) * 0.002;
                const double tgt = std::pow (2.0, sk::clampd ((l2 - beastLf) * beastFollow, -1.0, 1.0) + beastPitch / 12.0);
                beastRatio += (tgt - beastRatio) * 0.2;
                if (beastAmt > 0.001 || mouthAmt > 0.001)
                {
                    beast.vowel();
                    mouthR1 += (sk::clampd (beast.f1 / 520.0, 0.6, 1.6) - mouthR1) * 0.12;
                    mouthR2 += (sk::clampd (beast.f2 / 1450.0, 0.65, 1.6) - mouthR2) * 0.12;
                }
            }
            else beastRatio += (std::pow (2.0, beastPitch / 12.0) - beastRatio) * 0.02;
            if (mouthAmt <= 0.001) { mouthR1 = mouthR2 = 1.0; }   // Off: never voiced, f0 stays at its fixed 120 Hz and nothing reads it
            voicedS += ((trkVoiced ? 1.0 : 0.0) - voicedS) * (trkVoiced ? 0.25 : 0.08);
            // 3.0.0: on above 0.6, off below 0.35, and each state held at least 30 ms (no flicker at syllable edges)
            if (voicedHold > 0) voicedHold -= kCtl;
            else if (! voicedNow && voicedS > 0.6)  { voicedNow = true;  voicedHold = (int) (0.03 * sr); }
            else if (voicedNow && voicedS < 0.35)   { voicedNow = false; voicedHold = (int) (0.03 * sr); }
            periodNow = marks.period (voicedNow, f0);

            updatePossession (lvl);
            double mainC = pitchS * 100.0 + possCents;
            if (c.monoHz > 0.0 && trkVoiced)
                monoC += (1200.0 * std::log2 (c.monoHz / f0) + pitchS * 100.0 - monoC) * 0.35;
            else
                monoC += (pitchS * 100.0 - monoC) * 0.1;
            if (c.monoHz > 0.0) mainC = monoC + possCents;

            // where the voice's formants should sit: they follow the pitch most of the way (a lower voice is a bigger
            // creature), plus Throat. The grains' resampling does as much as it can; the 20-band shifter takes the rest.
            const double fSemis = kLink * pitchS + throatS;
            double beta, residual;
            if (inputVoice) { const double bs = sk::clampd (fSemis, -12.0, 10.0); beta = std::pow (2.0, bs / 12.0); residual = fSemis - bs; }
            else            { beta = 1.0; residual = fSemis - mainC / 100.0; }
            bankOn = std::abs (residual) > 0.05;
            bankBlend = std::min (1.0, std::abs (residual) / 3.0);
            if (bankOn) bank.control (residual, bankBlend);

            if ((orgT -= kCtl) <= 0) { orgT = (int) (rng.range (0.12, 0.35) * sr); orgTgt = rng.bip(); }
            orgW1 += (orgTgt - orgW1) * 0.02; orgW2 += (orgW1 - orgW2) * 0.02;   // two smoothings: a wander, never a step
            vMain.ratio = rt (mainC + 9.0 * organic * orgW2);      vMain.beta = beta;
            vHarm.ratio = rt (mainC + kIntervalCents[interval]);   vHarm.beta = beta;
            vSub2.ratio = rt (mainC - 1200.0 * subOct);            vSub2.beta = 1.0;
            subHz = f0 * std::pow (2.0, (mainC - 1200.0 * subOct) / 1200.0);
            vSpirit.ratio = rt (pitchS * 100.0 + 1200.0);          vSpirit.beta = 1.0;
            vSubR.ratio = rt (pitchS * 100.0 - 1200.0);            vSubR.beta = 1.0;
            vGrowl.ratio = rt (pitchS * 100.0 - 1200.0);           vGrowl.beta = 1.0;
            for (int i = 0; i < 2; ++i)
            {
                const double dr = mouthDrift[(size_t) i].process (rng, kCtl);
                vMouth[(size_t) i].ratio = rt (mainC + (i == 0 ? -1900.0 : 500.0) + (dr - 0.5) * 40.0);
                vMouth[(size_t) i].beta = beta;
            }
            if (secCur >= 0)
            {
                const auto& sc2 = table()[secCur];
                double sc = secSt * 100.0 + possCents * 0.5;
                if (sc2.monoHz > 0.0 && trkVoiced) sc += 1200.0 * std::log2 (sc2.monoHz / f0);
                vSec.ratio = rt (sc);
                vSec.beta = std::pow (2.0, sk::clampd (kLink * secSt, -12.0, 10.0) / 12.0);
            }

            // growls live in the pulses: alternating, jittered, uneven
            vMain.fry = vMain.jitter = vMain.shimmer = 0.0;
            if (growl > 0.001)
                switch (growlType)
                {
                    case 0:  vMain.fry = 0.85 * growlE; vMain.jitter = 0.35 * growlE; vMain.shimmer = 0.30 * growlE; break;
                    case 1:  vMain.fry = 0.55 * growlE; vMain.jitter = 0.10 * growlE; vMain.shimmer = 0.25 * growlE; break;
                    case 2:  vMain.shimmer = 0.35 * growlE; vMain.jitter = 0.05 * growlE; break;
                    case 3:  vMain.jitter = 0.20 * growlE; vMain.shimmer = 0.20 * growlE; break;
                    default: break;
                }

            // organic (2.0.0): the small unevenness of a real throat on every pulse
            if (organic > 0.0) { vMain.jitter = std::max (vMain.jitter, 0.09 * organic); vMain.shimmer = std::max (vMain.shimmer, 0.14 * organic); }

            // rot creeps in while you play
            if (decay == 0) rotRamp = 1.0;
            else if (lvl > 0.003) rotRamp = std::min (1.0, rotRamp + dt / (decay == 1 ? 90.0 : 15.0));
            rotNow = std::min (1.0, rotKnob * rotRamp + (rotKnob > 0.001 ? c.rotBias * rotRamp : 0.0) + gR);

            // the dead drift
            for (int i = 0; i < NDEAD; ++i)
            {
                const double dr = deadDrift[(size_t) i].process (rng, kCtl);
                vDead[(size_t) i].ratio = rt (pitchS * 100.0 + deadCents[(size_t) i] + dr * 9.0);
                vDead[(size_t) i].beta = beta;
                const double base = (i - 1.5) / 1.5;
                const double pan = sk::clampd (base * width + dr * 0.08, -1.0, 1.0);
                spatial.placePan (deadPan[(size_t) i], pan * (0.6 + 2.2 * width), 0.15, pan);
                deadGain[(size_t) i] = 0.8 + 0.2 * dr;
            }
            for (int i = 0; i < NDBL; ++i)
            {
                const double dr = dblDrift[(size_t) i].process (rng, kCtl);
                dblMod[(size_t) i] = dr * (0.0008 + 0.006 * loose) * sr;
                const double base = dblCount > 1 ? (double) i / (dblCount - 1) * 2.0 - 1.0 : 0.0;
                const double pan = sk::clampd ((base * 0.9 + (dr - 0.5) * 0.2 * loose) * width, -1.0, 1.0);
                spatial.placePan (dblPan[(size_t) i], pan * (0.5 + 2.4 * width), 0.05, pan);
            }
            spatial.placePan (centre, 0.0, 0.0, 0.0);
            spatial.placePan (sideL, -1.4 * width - 0.2, 0.1, -0.85 * width);
            spatial.placePan (sideR, 1.4 * width + 0.2, 0.1, 0.85 * width);
            {
                // the whisper comes in from the side and closes in on you
                const double prog = pwK >= 0 ? std::min (1.0, (double) pwK / pwL) : 0.0;
                const double pan = pwSide * (1.0 - prog) * (0.4 + 0.6 * width);
                spatial.placePan (pwPan, pan * 2.6, 0.1 + 0.2 * (1.0 - prog), sk::clampd (pan, -1.0, 1.0));
            }

            // vibrato
            vibPhInc = (tremble > 0.001 ? (c.vibHz > 0.0 ? 0.5 * (c.vibHz + trembleHz) : trembleHz) : c.vibHz) / sr;
            vibDepth = tkVib + tremble * 45.0;

            // growl helpers
            gargleNow += (gargleTgt - gargleNow) * 0.06;
            if ((gargleT -= kCtl) <= 0) { gargleT = (int) (rng.range (0.035, 0.09) * sr); gargleTgt = rng.range (0.05, 1.0); }
            gargleBp.peaking (sr, 300.0 + 1100.0 * gargleNow, 3.0, 9.0 * growlE);
            if ((roarT -= kCtl) <= 0) { roarT = (int) (rng.range (0.04, 0.12) * sr); roarTgt = rng.uni(); }
            roarAmNow += (roarTgt - roarAmNow) * 0.12;

            // auto level: the wet follows your level (only while you're there)
            // (K-weighted, while your voice is there, and a little above you: +2 dB)
            if (inPow > 3.0e-7 && wetPow > 1.0e-9 && actNow)
            {
                const double tgt = sk::clampd (std::sqrt (inPow / wetPow) * kAutoLift, 0.03, 10.0);
                // the first second of voice locks on fast (the creature is at the right level from its first word), then it rides slowly
                mkTime += dt;
                makeup += (tgt - makeup) * (dt / (mkTime < 1.2 ? 0.12 : 0.7));
            }

            // rot: dropouts, wow
            wowNow = wowDrift.process (rng, kCtl);
            if (dropT > 0) { dropT -= kCtl; if (dropT <= 0) dropTgt = 1.0; }
            else if (rotNow > 0.15 && lvl > 0.003 && rng.chance (rotNow * rotNow * dt * 2.5))
            {
                dropT = (int) (rng.range (0.03, 0.25) * sr);
                dropTgt = rng.range (0.0, 0.3);
                ++dropCount;
            }
            const double cut = 16000.0 * std::pow (0.12, rotNow);
            rotLpC = sk::lpCoef (cut, sr);
            bits = rotNow > 0.25 ? std::pow (2.0, 16.0 - (12.0 - 5.0 * polish) * (rotNow - 0.25) / 0.75) : 0.0;
            holdLen = rotNow > 0.4 ? 1 + (int) ((5.0 - 3.5 * polish) * (rotNow - 0.4) / 0.6) : 1;
            possFlash *= 0.93;
        }

        // Barks: what the creature does when a word starts (cents, throat semitones, growl and rot, all added to the knobs).
        void updateGesture (double dt)
        {
            if (! gestOn || bark == 0) { gP = gT = gG = gR = 0.0; return; }
            gestT += dt;
            const double t = gestT, A = barkAmt, tp = sk::twoPi;
            auto ex = [] (double x) { return std::exp (-x); };
            gP = gT = gG = gR = 0.0;
            switch (bark)
            {
                case 1:   // attack: a sharp snap up, then it settles
                    gP = A * 350.0 * ex (t / 0.10);
                    gT = -2.0 * A * ex (t / 0.25);
                    gG = 0.35 * A * ex (t / 0.40);
                    break;
                case 2:   // pain: a yelp that falls under itself and shakes
                    gP = A * (700.0 * ex (t / 0.08) - 250.0 * (1.0 - ex (t / 0.08)) * ex (t / 0.5)) + A * 60.0 * std::sin (tp * 9.0 * t) * ex (t / 0.6);
                    gT = 2.0 * A * ex (t / 0.3);
                    gG = 0.20 * A * ex (t / 0.5);
                    break;
                case 3:   // death: a long dive, the throat falls open, it rots away
                    gP = -A * 1200.0 * (1.0 - ex (t / 1.0));
                    gT = -5.0 * A * (1.0 - ex (t / 1.2));
                    gG = 0.50 * A * (1.0 - ex (t / 0.8));
                    gR = 0.60 * A * (1.0 - ex (t / 1.2));
                    break;
                case 4:   // alert: a rise and hold
                    gP = A * 700.0 * (1.0 - ex (t / 0.06)) * ex (t / 1.5);
                    gT = 1.5 * A * ex (t / 1.0);
                    gG = 0.10 * A * ex (t / 1.0);
                    break;
                default:  // taunt: a slow mocking wobble
                    gP = A * 180.0 * std::sin (tp * 1.6 * t) * (1.0 - ex (t / 0.3)) * ex (t / 3.0);
                    gT = 1.5 * A * std::sin (tp * 0.8 * t) * ex (t / 3.0);
                    gG = 0.25 * A * (1.0 - ex (t / 0.3)) * ex (t / 3.0);
                    break;
            }
            if (bark != 3 && t > 5.0) gestOn = false;            // the others fade by themselves
            if (bark == 3 && silentT > 1.0) gestOn = false;       // a death holds until the voice stops
        }

        // Idle: breath, wheeze, purr or snore while you are silent (through the same throat and chest).
        inline double idleSample()
        {
            idlePh += idleRate / sr;
            if (idlePh >= 1.0)
            {
                idlePh -= 1.0;
                const double base = idleType == 3 ? 0.40 : idleType == 4 ? 0.22 : idleType == 2 ? 0.30 : 0.28;
                idleRate = base * (0.85 + 0.3 * rng.uni());
                idleAmp = 0.8 + 0.4 * rng.uni();
            }
            const double p = idlePh;
            double e = 0.0;                                            // inhale small, then exhale big
            if (p < 0.38) { const double q = sk::sin01 (0.5 * p / 0.38); e = 0.55 * q * q; }
            else if (p >= 0.46 && p < 0.92) { const double q = sk::sin01 (0.5 * (p - 0.46) / 0.46); e = q * q; }
            idleEnv = e;
            const double n = rng.bip();
            double y = 0.0;
            switch (idleType)
            {
                case 1: y = idleBp.process (n) * e * 1.6; break;
                case 2: y = (idleBp2.process (n) * 2.4 + idleBp.process (n) * 0.35) * e; break;
                case 3:
                {
                    purrPh += 26.0 * (1.0 + 0.04 * growlNow) / sr;
                    if (purrPh >= 1.0) { purrPh -= 1.0; purrAlt = ! purrAlt; }
                    purrOsc += 88.0 / sr;
                    if (purrOsc >= 1.0) purrOsc -= 1.0;
                    const double pulse = std::exp (-purrPh * 9.0) * (purrAlt ? 1.0 : 0.6);
                    y = purrLp.process (pulse * (0.9 * sk::sin01 (purrOsc) + 0.5 * n)) * (0.65 + 0.35 * sk::sin01 (p)) * 2.2;
                    break;
                }
                default:
                {
                    snorePh += 30.0 / sr;
                    if (snorePh >= 1.0) snorePh -= 1.0;
                    const double fl = 0.35 + 0.65 * (0.5 + 0.5 * sk::sin01 (snorePh));
                    y = idleBp.process (n) * (p < 0.46 ? e * fl * 2.8 : e * 0.8);
                    break;
                }
            }
            static constexpr double kIdleGain[5] = { 0.0, 0.9, 1.0, 0.55, 1.0 };   // (1.18: Wheeze and Snore were 1.5 and 1.4)
            y = y + (idleLp.process (y) - y) * polish;
            return y * idleAmp * idleLvl * idleG * 0.16 * kIdleGain[idleType] * (1.0 - 0.4 * polish);
        }

        // Possession: pitch jumps, octave drops, stutters, more and wilder with the knob.
        void updatePossession (double lvl)
        {
            // it strikes as a syllable starts (an onset), not at random moments
            const bool onset = lvl > 0.02 && lvl > 1.8 * lvlSlow && onsetHold <= 0;
            lvlSlow += (lvl - lvlSlow) * (kCtl / (0.12 * sr));
            if (onsetHold > 0) onsetHold -= kCtl;
            if (onset) onsetHold = (int) (0.12 * sr);
            if (possess < 0.001) { possTgt = 0.0; possT = 0; }
            else if (possT > 0) { if ((possT -= kCtl) <= 0) possTgt = 0.0; }
            else if (onset && rng.chance (0.2 + 0.75 * possess))
            {
                const double kind = rng.uni();
                possFlash = 1.0;
                if (kind < 0.42)
                {
                    const double amt = rng.range (250.0, 900.0) * (0.5 + possess);
                    possTgt = rng.chance (0.6) ? -amt : amt;
                    possT = (int) (rng.range (0.08, 0.4) * sr);
                }
                else if (kind < 0.67)
                {
                    possTgt = -1200.0 * (possess > 0.7 && rng.chance (0.3) ? 2.0 : 1.0);
                    possT = (int) (rng.range (0.15, 0.6) * sr);
                }
                else if (stutLeft <= 0)
                {
                    stutS = std::max (64, (int) (rng.range (0.05, 0.14) * sr));
                    const int reps = 2 + rng.below (2 + (int) (4.0 * possess));
                    stutLeft = stutS * reps;
                    stutK = 0;
                    possT = stutLeft;
                }
            }
            possCents += (possTgt - possCents) * 0.4;
        }

        // The growl's pulses (alternating, jittered, uneven) are made in the main voice; this adds the rest.
        inline double growlSample (double v)
        {
            const double g = growlE;
            switch (growlType)
            {
                case 0:   // vocal fry: creaking pulses (made in the voice), a little drive
                {
                    const double y = std::tanh (v * (1.0 + 0.9 * g));
                    return v + (y - v) * g * 0.6;
                }
                case 1:   // death growl: the false cords, an octave down, warmly driven
                {
                    const double y = v + run (vGrowl) * 0.55;
                    const double driven = growlLp.process (std::tanh (y * (1.0 + 2.2 * g)));
                    return v + (driven * 1.2 - v) * g;
                }
                case 2:   // roar: deep chest drive and cavernous swell
                {
                    const double drive = 1.0 + 4.0 * g;
                    double lowV = subLpA.process (v);
                    double y = std::tanh ((v + lowV * 1.3) * drive) / std::sqrt (drive);
                    roarAmS += (roarAmNow - roarAmS) * 0.003;
                    y *= 1.0 - 0.25 * g * roarAmS;
                    y = growlLp.process (y);
                    return v + (y * 1.35 - v) * g;
                }
                case 3:   // gargle: bubbling, wet undead throat
                {
                    gargleS += (gargleNow - gargleS) * 0.003;
                    double y = v * (1.0 - 0.7 * gargleS * g + 0.3);
                    y = gargleBp.process (y);
                    y = std::tanh (y * 1.5);
                    return v + (y - v) * g;
                }
                default:  // hiss: a whisper vocoder
                {
                    double y = hissW.process (v, rng.bip());
                    y = whisperLp.process (whisperHp.process (y));
                    return v + (y * 1.4 - v) * g;
                }
            }
        }

        // The reversed whisper: at an onset (after a silence) on the live input,
        // the next pwL samples are played backwards, whispered, swelling, so it
        // ends exactly where the (delayed) word begins.
        inline double preWhisperSample (double xLive)
        {
            const double el = liveEnv.process (xLive);
            if (pwK < 0 && pwWait <= 0)
            {
                if (el > 0.02)
                {
                    if (silentN > (int) (0.25 * sr)) { pwWait = pwL; pwSide = rng.chance (0.5) ? -1.0 : 1.0; }
                    silentN = 0;
                }
                else if (el < 0.006) ++silentN;
                return 0.0;
            }
            if (pwWait > 0) { if (--pwWait == 0) pwK = 0; return 0.0; }
            // pwK samples into the swell: the input from pwL - pwK samples after the onset
            const int k = pwK;
            const double r = liveRing.readInt (2 * k);
            const double sw = std::pow ((double) k / pwL, 1.6);
            const double fadeOut = std::min (1.0, (pwL - k) / (0.01 * sr));
            double yw = preW.process (r, rng.bip());
            yw += (pwLp.process (pwHp.process (yw)) - yw) * polish;
            const double y = yw * sw * fadeOut * preWhisper * 1.6 * (1.0 - 0.65 * polish);
            if (++pwK >= pwL) { pwK = -1; silentN = 0; }
            return y;
        }

        // Polish: the noise expander on what the creature hears. It learns the floor (it follows dips fast and rises at most
        // 6 s window), opens 12 dB above it and closes by up to 20 dB, so room tone and breaths never become monsters.
        inline double cleanIn (double x)
        {
            const double a = std::abs (x);
            nzFast += (a - nzFast) * (a > nzFast ? nzAtk : nzRel);
            // the floor: the quietest the voice's envelope got in the last 6 s (twelve half-second blocks)
            if (nzWarm > 0) --nzWarm; else nzBlockMin = std::min (nzBlockMin, nzFast);   // (not while the envelope is still rising from zero)
            if (++nzBlockN >= nzBlockLen)
            {
                nzBlockN = 0; nzBlocks[(size_t) nzBlockPos] = nzBlockMin; nzBlockPos = (nzBlockPos + 1) % 12; nzBlockMin = 1.0;
            }
            if (nzBlockN == 0 || (nzBlockN & 255) == 0)
            {
                double m = nzBlockMin;
                for (double b : nzBlocks) m = std::min (m, b);
                nzFloor = std::max (m, 3.0e-6);
            }
            if (polish < 0.001) { nzG += (1.0 - nzG) * 0.01; if (nzG > 1.0 - 1.0e-6) nzG = 1.0; nzOpen = true; return x * nzG; }
            const double thr = nzFloor * 4.0;
            if (nzFast > thr) { nzOpen = true; nzHold = (int) (0.12 * sr); }
            else if (nzFast < thr * 0.7 && --nzHold <= 0) { nzOpen = false; nzHold = 0; }
            const double closed = std::pow (10.0, -34.0 * polish / 20.0);
            const double tgt = nzOpen ? 1.0 : closed;
            nzG += (tgt - nzG) * (nzOpen ? 0.012 : 0.0006);
            return x * nzG;
        }

        // Leveler: a slow gain rider (down in 30 ms, up in 350 ms), only while the voice is there, toward a steady level.
        inline double level (double x)
        {
            const double a = std::abs (x);
            lvE += (a - lvE) * (a > lvE ? lvAtk : lvRel);
            if ((lvN = (lvN + 1) & 15) == 0)   // the slow part, every 16 samples
            {
                lvAct = nzOpen && lvE > 4.0e-4;
                if (levelerAmt > 0.001)
                {
                    if (lvAct)
                    {
                        const double want = sk::clampd (-19.0 - 20.0 * std::log10 (lvE * 1.1), -12.0, 18.0) * levelerAmt;
                        lvDb += (want - lvDb) * (want < lvDb ? lvDown16 : lvUp16);
                    }
                    else if (lvE < 4.0e-5) lvDb *= 0.9998;
                }
                else lvDb *= 0.98;
                lvGt = std::pow (10.0, lvDb / 20.0);
            }
            lvG += (lvGt - lvG) * 0.05;
            return x * lvG;
        }

        // Glue: compresses against the voice's own running level (so it works at any level): a 12 ms power detector against a
        // 1.2 s one, 2 dB above it the compressor starts, ratio 1.4 to 3.2. Linked over all channels.
        inline void glue (double* o, int n)
        {
            if (glueAmt < 0.001 && glG > 0.9999) { glG = 1.0; return; }
            double pk = 0.0;
            for (int i = 0; i < n; ++i) pk = std::max (pk, std::abs (o[i]));
            const double p2 = pk * pk;
            glFastE += (p2 - glFastE) * (p2 > glFastE ? glFast : glRel);
            if (glFastE > 1.0e-6) glSlowE += (glFastE - glSlowE) * glSlowC;   // only while there is a voice (-60 dB)
            if ((glN = (glN + 1) & 7) == 0)   // the logs and powers every 8 samples
            {
                double tgt = 1.0;
                if (glueAmt > 0.001 && glFastE > 1.0e-6)
                {
                    const double thr = std::max (glSlowE, 1.0e-6) * 1.6;
                    if (glFastE > thr)
                    {
                        const double over = 10.0 * std::log10 (glFastE / thr);
                        const double ratio = 1.4 + 1.8 * glueAmt;
                        tgt = std::pow (10.0, -over * (1.0 - 1.0 / ratio) * (0.6 + 0.4 * glueAmt) / 20.0);
                    }
                }
                glT = tgt;
            }
            glG += (glT - glG) * (glT < glG ? glDown : glUp);
            for (int i = 0; i < n; ++i) o[i] *= glG;
        }

        double vibSample()
        {
            vibPh += vibPhInc;
            if (vibPh >= 1.0) vibPh -= 1.0;
            const double d = (1.0 + sk::sin01 (vibPh)) * vibDepth * 0.0006 * sr * 0.05 + 2.0;
            return voiceRing.read (d);
        }

        void rotBus()
        {
            wowPh += (0.55 + 0.2 * wowNow) / sr;
            if (wowPh >= 1.0) wowPh -= 1.0;
            flutPh += 7.3 / sr;
            if (flutPh >= 1.0) flutPh -= 1.0;
            const double d = 0.004 * sr + rotNow * (0.0025 * sr * (0.5 + 0.5 * sk::sin01 (wowPh)) + 0.00025 * sr * sk::sin01 (flutPh));
            dropGain += (dropTgt - dropGain) * 0.004;
            const int n = bus.n;
            for (int i = 0; i < n && i < (int) tape.size(); ++i)
            {
                tape[(size_t) i].push (bus.v[i]);
                double y = tape[(size_t) i].read (d) * rotNow + bus.v[i] * (1.0 - rotNow);
                rotLp[(size_t) i].c = rotLpC;
                y = rotLp[(size_t) i].process (y);
                bus.v[i] = y * dropGain;
            }
            bus.earL *= dropGain; bus.earR *= dropGain;
            if (bits > 0.0 || holdLen > 1)
            {
                if (++holdN >= holdLen) { holdN = 0; for (int i = 0; i < n; ++i) held[(size_t) i] = bits > 0.0 ? std::round (bus.v[i] * bits) / bits : bus.v[i]; }
                for (int i = 0; i < n; ++i) bus.v[i] = held[(size_t) i];
            }
        }

        //======================================================================
        double sr = 48000.0;
        sk::Rng rng;
        int ctl = 0, creature = 2, decay = 0, dropCount = 0;
        std::array<float, kNumParams> last {};
        bool dirty = true;

        // what the knobs ask for (t...), and the smoothed values the engine runs on
        double pitchSt = -5, throat = -3, pitchS = -5, throatS = -3, rotKnob = 0.15;
        double tRib = 0.35, tRasp = 0.3, tDead = 0.3, tDbl = 0, tSub = 0, tHarm = 0, tSpirit = 0, tChorus = 0, tEcho = 0, tHex = 0, tGrowl = 0;
        double ribAmt = 0.35, rasp = 0.3, dead = 0.3;
        double subAmt = 0, dblAmt = 0, loose = 0.4, harmAmt = 0, spirit = 0, chorus = 0, chorusHz = 0.6, tremble = 0, trembleHz = 5;
        double hex = 0, hexHz = 90, echoAmt = 0, echoD = 18000, echoFb = 0.4, echoTail = 0, vibDepth = 0, hexPh = 0, chPh = 0;
        bool snap = true, inputVoice = true, voicedNow = false, tracking = true, trackingPrev = true;
        // game: takes, barks, size and tier, place, idle
        double organic = 0.0, subWob = 0.0;
        double vary = 0, barkAmt = 0.7, tDist = 0, distS = 0, idleLvl = 0.5, envSend = 1.0, envMain = 0.0, silentT = 10.0, idleG = 0;
        int bark = 0, sizeIdx = 1, tier = 0, roomIdx = 0, idleType = 0;
        double varPitch = 0, varThroat = 0, varGrowl = 0;
        bool gestOn = false, fireBark = false;
        double gestT = 0, gP = 0, gT = 0, gG = 0, gR = 0;     // the bark now: cents, throat semitones, growl and rot added
        double idlePh = 0, idleRate = 0.3, idleAmp = 1, idleEnv = 0, idleOut = 0, purrPh = 0, purrOsc = 0, snorePh = 0;
        bool purrAlt = false;
        sk::Biquad idleBp, idleBp2;
        sk::Lp1 purrLp;
        std::array<sk::Lp1, sk::MaxV> distLp;
        double wgS = 0, dgS = 0, dynS = 0, growlE = 0, periodNow = 400, lvlSlow = 0;
        int latD = 1920, onsetHold = 0;
        struct Tone { double f[3] { 260, 920, 2200 }, g[3] { 15, 9, 11 }, tilt = -4, rib0 = 7.2, rib1 = 11.5, lp = 8500, hp = 40; } tn;
        int subOct = 1, dblCount = 4, interval = 1;
        double width = 0.7, mix = 1, outGain = 1;
        double creatureAmt = 1.0, clarity = 0.0;
        sk::Biquad clHp;
        SlamMulti slam;
        double rotRamp = 1.0, rotNow = 0.0;

        // clean input and auto level
        double gateDb = -60, gateG = 1, deEss = 0.4, dsG = 1;
        bool gateOn = true, gateOpen = true, autoLevel = true;
        sk::Env gateEnv, dsEnvHf, dsEnvAll, liveEnv, voiceEnv;
        sk::Biquad deEssHp;
        double inPow = 0, wetPow = 0, makeup = 1, mkTime = 0;

        // 1.18: mix-ready
        double levelerAmt = 0.6, polish = 0.8, glueAmt = 0.4, tWeight = 0.25, weightAmt = 0.0;
        bool actNow = false;
        KWeight kwIn, kwL, kwR;
        double nzFast = 0, nzFloor = 1.0e-5, nzG = 1, nzAtk = 0.1, nzRel = 0.001, nzBlockMin = 1.0;
        std::array<double, 12> nzBlocks {};
        int nzBlockLen = 24000, nzBlockN = 0, nzBlockPos = 0, nzWarm = 9600;
        bool nzOpen = true;
        int nzHold = 0;
        double lvE = 0, lvDb = 0, lvG = 1, lvAtk = 0.1, lvRel = 0.001, lvDown16 = 0.01, lvUp16 = 0.001, lvGt = 1;
        int lvN = 0;
        bool lvAct = false;
        int glN = 0;
        double glT = 1, glFastE = 0, glSlowE = 0, glG = 1, glFast = 0.01, glRel = 0.001, glSlowC = 0.0001, glDown = 0.01, glUp = 0.001;
        sk::Biquad wLpA, wLpB, wBpHi, wBpLo, spiritLp, pwLp, pwHp;
        double wEnv = 0, wEnvA = 0.01, wEnvR = 0.001;
        sk::Lp1 idleLp;
        std::array<sk::Lp1, sk::MaxV> polLp;
        std::array<sk::Biquad, sk::MaxV> polShelf;
        double powK = 1.0 / 14400.0;   // ~0.3 s

        // pitch, throat
        PitchTracker tracker;
        FormantBank bank;
        bool bankOn = true;
        double bankBlend = 1, bankX = 0, voicedS = 0, monoC = 0, subHz = 60, subPh = 0;
        int voicedHold = 0;
        double orgW1 = 0, orgW2 = 0, orgTgt = 0, roarTgt = 0.5, roarAmS = 0.5, gargleS = 0.5, spMod = 0;
        int orgT = 0, roarT = 0;

        // growl
        double growl = 0, roarAmNow = 0;
        double gargleNow = 0.5, gargleTgt = 0.5;
        int growlType = 1, gargleT = 0;
        sk::Biquad breathBp, gargleBp, growlLp, whisperLp, whisperHp;
        Whisperer hissW;

        // second voice, creature tricks
        int second = -1;
        double secSt = -12, secLvl = 0.6, secGrowlPh = 0, secBuzzPh = 0, secLvlNow = 0, buzzPh = 0, combD = 200;
        // 3.2.2: what switches on and off, faded (fadeK: about 10 ms per sample); the creature's tricks, eased per control tick
        int secCur = -1, dryNzHold = 0;
        double fadeK = 0.002, secG = 0, crAmtS = 1, polMix = 0, echoFrom = 18000, echoTo = 18000, echoX = 1, echoXStep = 0.001;
        double tkBuzz = 0, tkBuzzHz = 0, tkComb = 0, tkCrush = 0, tkSub = 0, tkMouths = 0, tkVib = 0, tkVibMix = 0;
        std::array<sk::Biquad, 3> secFormant;
        sk::Biquad secHp, secLp;
        std::array<sk::Drift, 2> mouthDrift;
        sk::Ring combRing;

        // pre-whisper
        double preWhisper = 0, pwSide = 1;
        bool pwOn = false;
        int pwL = 9600, pwD = 19200, pwK = -1, pwWait = 0, silentN = 0;
        sk::Ring liveRing, dryRingL, dryRingR, gainRing, nzRing, rawRing, actRing;
        Whisperer preW;
        sk::Pan pwPan;

        // possession
        double possess = 0, possCents = 0, possTgt = 0, possFlash = 0;
        int possT = 0, stutS = 4800, stutK = 0, stutLeft = 0;
        sk::Ring stutRing;

        sk::Ring inRing, voiceRing;
        PulseMarks marks;
        Beast beast;
        sk::Capture capture;
        std::vector<float> mAudio, mMeta;
        int cap = 480000, memVersion = 0, beastSel = 4, beastCur = 1, trackHop = 1;
        long long liveN = 0;
        bool captureAllowed = true, beastLfSet = false;
        double beastAmt = 0, beastFollow = 0.7, beastShape = 0.6, beastPitch = 0, mouthAmt = 0.5;
        double beastRatio = 1.0, beastLf = 0.0, beastOut = 0.0, mouthR1 = 1.0, mouthR2 = 1.0;
        const std::vector<float>* trackF0 = nullptr;
        const std::vector<unsigned char>* trackV = nullptr;
        // the render's pitch track at the input sample the creature is working on (3.2.2: with Pre-Whisper that is pwD late)
        long long trackPos() const { return liveN - 1 - (pwOn ? pwD : 0); }
        double trackF0At() const
        {
            if (trackF0 == nullptr || trackF0->empty()) return 120.0;
            const size_t i = (size_t) std::min ((long long) trackF0->size() - 1, std::max (0LL, trackPos() / trackHop));
            return std::max (40.0, (double) (*trackF0)[i]);
        }
        bool trackVoicedAt() const
        {
            if (trackV == nullptr || trackV->empty()) return false;
            const size_t i = (size_t) std::min ((long long) trackV->size() - 1, std::max (0LL, trackPos() / trackHop));
            return (*trackV)[i] != 0;
        }
        PsolaVoice vMain, vHarm, vSub2, vSec, vSubR, vGrowl, vSpirit;
        std::array<PsolaVoice, 2> vMouth;
        std::array<PsolaVoice, NDEAD> vDead;
        sk::Env env, jawEnv;
        std::array<sk::Biquad, 3> formant;
        sk::Biquad tiltLo, tiltHi, hp, lp;
        std::array<sk::Resonator, 4> ribRes;
        double growlPh = 0, growlNow = 0;
        sk::Drift growlDrift;
        double vibPh = 0, vibPhInc = 0;

        sk::Biquad subLpA, subLpB, spiritHp;
        sk::Ring fxRing, echoRing;
        sk::Lp1 echoLp, echoHp;
        std::array<sk::Drift, NDBL> dblDrift;
        std::array<double, NDBL> dblBase {}, dblMod {};
        std::array<sk::Pan, NDBL> dblPan {};

        std::array<sk::Drift, NDEAD> deadDrift;
        std::array<sk::Lp1, NDEAD> deadTone;
        std::array<double, NDEAD> deadCents {}, deadDelay {}, deadGain { 1, 1, 1, 1 }, deadLvl {};
        std::array<sk::Pan, NDEAD> deadPan {};
        sk::Pan centre, sideL, sideR;

        std::array<sk::Ring, sk::MaxV> tape;
        std::array<sk::Lp1, sk::MaxV> rotLp;
        std::array<double, sk::MaxV> held {};
        double wowPh = 0, flutPh = 0, wowNow = 0, dropGain = 1, dropTgt = 1, rotLpC = 0.0, bits = 0;
        int dropT = 0, holdLen = 1, holdN = 0;
        sk::Drift wowDrift;

        sk::Fdn8 reverb;
        sk::Spatial spatial;
        sk::Bus bus;
        sk::Limiter limiter;
        double outLvl = 0, jawNow = 0;
    };
}
