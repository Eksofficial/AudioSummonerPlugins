#pragma once

// Masquerade engine: NPC variants from one voice actor. Plain C++17, no JUCE.
//
// The voice is moved in the TIME DOMAIN, pitch-synchronously (TD-PSOLA), not by a phase vocoder:
//  - Tracker (the detector: the centre for 5.1 / 7.1, else the channel mean): every 5 ms a frame
//    with level, share of energy above 3 kHz and pitch (NCCF on a 12 kHz copy, 55-550 Hz), octave
//    errors corrected against the neighbouring frames, a voiced / unvoiced decision with hysteresis
//    and a 3-frame clean-up. In voiced runs, PITCH MARKS one period apart: the first at the run's
//    strongest peak, each next one where the period around it best matches the previous period
//    (normalised cross-correlation within +-25 % of the predicted period), so every mark sits on the
//    same point of its cycle and the voice's own jitter is kept.
//  - Synthesis: output marks one input period / pitch ratio apart; each takes the analysis mark
//    nearest to where the time map puts it (marks repeat or drop: that is how pitch and Rate change).
//    Each grain is the input around its mark under an asymmetric Hann window (from the previous to
//    the next output mark, so the windows always sum to one, and never longer than one input period
//    on either side, so no grain holds two glottal pulses), resampled by the formant ratio (the grain
//    shape IS the vocal tract: unscaled grains keep the formants, scaled grains move them), and
//    overlap-added. Unvoiced and quiet parts (S, T, breaths, pauses, plosive bursts) are not
//    pitch-shifted or resampled: 5 ms grains are cut and put back where they were (exact
//    reconstruction), so bursts keep their attack and noise keeps its texture; with Rate they are
//    taken from the time map continuously (consonants keep about their length).
//  - Per-grain zero-phase EQ (only when asked): Tone (+-4 dB/oct about 1 kHz; half on unvoiced
//    grains), S Follow (unvoiced grains get the smoothed envelope moved by the S share of the formant
//    ratio, as an EQ, bounded +-9 dB), Breath (upper harmonics softened, and noise shaped by the
//    grain's own spectrum added to voiced grains: the only noise the engine ever adds, 0 at Breath 0).
//  - Intonation scales the f0 contour about the line's median (offline) or a 2 s tracked mean
//    (live); Pitch Drift and Timing Jitter are slow, smooth, bounded seeded wobbles (at most 25 cents
//    and 12 ms). Live loudness: the K-weighted output follows the aligned dry (2 s); takes are matched
//    exactly (integrated BS.1770). A floor guard keeps the output under the input +0.8 dB wherever the
//    input is near its own noise floor (pauses), so matching or Tone never lift the noise.
//    Output gain, then a 1.5 ms look-ahead limiter at the Ceiling.
//
// Live insert latency (constant, reported, = Engine::latency + the limiter's 1.5 ms): 48 kHz 5340 +
// 72 samples (112.8 ms). With nothing to do (Pitch 0, Formant 0, Breath 0, Tone 0, Intonation 100,
// Jitter 0, Drift 0, Output 0 dB, under the ceiling) the live output is the input delayed, bit for
// bit (a 20 ms crossfade to and from the engine). No allocation in process(). Takes are rendered by
// renderTake / renderTakes (render thread).

#include "SkDsp.h"
#include "SkSpatial.h"
#include "SkLayout.h"
#include "SkCapture.h"
#include "MasqueradeAnalysis.h"
#include "../../../plugins/alternative/Aether/Source/AetherEngine.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

namespace mum
{
    constexpr int MaxCh = 8;

    // bounded smooth wobble in -1..1 (three seeded sines)
    struct Wobble
    {
        double f[3] {}, ph[3] {}, a[3] { 0.55, 0.30, 0.15 };
        void seed (uint32_t s, double lo0, double hi0, double lo1, double hi1, double lo2, double hi2)
        {
            sk::Rng r; r.seed (s);
            const double lo[3] = { lo0, lo1, lo2 }, hi[3] = { hi0, hi1, hi2 };
            for (int i = 0; i < 3; ++i) { f[i] = r.range (lo[i], hi[i]); ph[i] = r.range (0.0, kTwoPi); }
        }
        double at (double t) const
        {
            double v = 0; for (int i = 0; i < 3; ++i) v += a[i] * std::sin (kTwoPi * f[i] * t + ph[i]);
            return v;
        }
    };
    // the wobbles' frequency bands (Hz): slow enough that small amounts never read as vibrato
    inline void seedDrift (Wobble& w, uint32_t s)  { w.seed (mix32 (s ^ 0x68e31da4u), 0.15, 0.45, 0.5, 1.1, 1.2, 2.2); }
    inline void seedJitter (Wobble& w, uint32_t s) { w.seed (mix32 (s ^ 0x2c1b3c6du), 0.2, 0.5, 0.6, 1.2, 1.3, 2.0); }

    //==========================================================================
    // The detector: frames (pitch, level, top share, class) and pitch marks, streaming.
    class Tracker
    {
    public:
        struct Frame { float f0 = 0, r = 0, rH = 0, rD = 0, levelDb = -120, hf = 0, f0c = 0, f0Final = 0; uint8_t vr = 0, cls = fcQuiet, onset = 0, active = 0; };
        struct Mark { int64_t pos = 0; float tl = 0, tr = 0; int32_t run = 0; };

        double sr = 48000.0;
        int Ha = 240, Lh = 480, Tmin = 87, Tmax = 873, fwd = 482;

        void prepare (double sampleRate, int sampleCap)
        {
            sr = sampleRate;
            Ha = std::max (1, (int) std::lround (0.005 * sr));
            Lh = std::max (8, (int) std::lround (0.010 * sr));
            Tmin = (int) std::floor (sr / 550.0); Tmax = (int) std::ceil (sr / 55.0);
            dec.prepare (sr);
            W = std::max (32, (int) std::lround (0.025 * dec.dsr));
            fwd = std::max (Lh, (W / 2 + 2) * dec.D) + 2;
            xcap = nextPow2 (std::max (1024, sampleCap)); xm = xcap - 1;
            x.assign ((size_t) xcap, 0.0); hp.assign ((size_t) xcap, 0.0);
            dcap = nextPow2 (xcap / dec.D + 64); dm = dcap - 1; dz.assign ((size_t) dcap, 0.0);
            fcap = nextPow2 (xcap / Ha + 16); fm = fcap - 1; fr.assign ((size_t) fcap, Frame{});
            mcap = nextPow2 ((int) (xcap / sr * 560.0) + 64); mm = mcap - 1; mk.assign ((size_t) mcap, Mark{});
            wl.resize ((size_t) (2 * Lh + 1));
            sumWl = 0.0;
            for (int i = 0; i <= 2 * Lh; ++i) { wl[(size_t) i] = 0.5 - 0.5 * std::cos (kTwoPi * (i + 1) / (2.0 * Lh + 2.0)); sumWl += wl[(size_t) i]; }
            h1.highpass (sr, 3000.0, 0.5412); h2.highpass (sr, 3000.0, 1.3066);
            rbuf.reserve ((size_t) (dec.dsr / 55.0) + 16);
            decay = 3.0 * Ha / sr;
            reset();
        }

        void reset()
        {
            std::fill (x.begin(), x.end(), 0.0); std::fill (hp.begin(), hp.end(), 0.0); std::fill (dz.begin(), dz.end(), 0.0);
            dec.reset(); h1.reset(); h2.reset();
            nIn = 0; nDec = 0; nRaw = 0; nS1 = 0; nCls = 0; nMarks = 0;
            peakDb = -120.0; lastVoicedF = -100; lastVoicedF0 = 0.0;
            inRun = false; lastPos = 0; lastT = 0.0; runId = 0; searchFrom = 0; scanF = 0; knownPos = -1;
        }

        // one detector sample (index nIn); the analysis runs when it is due
        inline void push (double v)
        {
            const int64_t i = nIn;
            x[(size_t) (i & xm)] = v;
            hp[(size_t) (i & xm)] = h2.process (h1.process (v));
            double o; if (dec.push (v, o)) { dz[(size_t) (nDec & dm)] = o; ++nDec; }
            ++nIn;
            if (nIn > nRaw * Ha + fwd) advance();
        }

        // ---- queries ----
        int64_t samples() const { return nIn; }
        int64_t known() const { return knownPos; }                         // marks and voicing are final up to here
        int64_t frames() const { return nCls; }                            // final frames
        const Frame& frame (int64_t f) const { return fr[(size_t) (std::clamp<int64_t> (f, 0, std::max<int64_t> (0, nCls - 1)) & fm)]; }
        int64_t marks() const { return nMarks; }
        int64_t firstMark() const { return std::max<int64_t> (0, nMarks - mcap + 1); }
        const Mark& mark (int64_t k) const { return mk[(size_t) (k & mm)]; }
        inline double sample (int64_t i) const { return i >= 0 && i < nIn && i > nIn - xcap ? x[(size_t) (i & xm)] : 0.0; }
        // final f0 at a sample position (0 = unvoiced there)
        double f0At (double p) const
        {
            if (nCls <= 0) return 0.0;
            const double fp = p / Ha;
            const int64_t f0i = (int64_t) std::floor (fp);
            const double a = frame (f0i).f0Final, b = frame (f0i + 1).f0Final, t = fp - f0i;
            if (a > 0 && b > 0) return a + (b - a) * t;
            return t < 0.5 ? a : b;
        }
        // 0 = the marks follow the detector exactly (as before); up to 1 = they follow it slowly and stay on the predicted grid
        void setSteady (double v) { steady = std::clamp (v, 0.0, 1.0); }
        // the mark nearest to p (-1 if none)
        int64_t nearest (double p) const
        {
            int64_t lo = firstMark(), hi = nMarks - 1;
            if (hi < lo) return -1;
            while (hi - lo > 1) { const int64_t md = (lo + hi) / 2; if ((double) mark (md).pos <= p) lo = md; else hi = md; }
            return std::abs ((double) mark (lo).pos - p) <= std::abs ((double) mark (hi).pos - p) ? lo : hi;
        }
        // the first mark after p (-1 if none)
        int64_t firstAfter (double p) const
        {
            int64_t lo = firstMark(), hi = nMarks;
            if (hi <= lo) return -1;
            while (lo < hi) { const int64_t md = (lo + hi) / 2; if ((double) mark (md).pos <= p) lo = md + 1; else hi = md; }
            return lo < nMarks ? lo : -1;
        }

    private:
        void advance()
        {
            while (nIn > nRaw * Ha + fwd) { computeRaw (nRaw); ++nRaw; }
            while (nS1 + 1 < nRaw) { stage1 (nS1); ++nS1; }
            while (nCls + 1 < nS1) { stage2 (nCls); ++nCls; }
            placeMarks();
        }
        Frame& F (int64_t f) { return fr[(size_t) (f & fm)]; }

        void computeRaw (int64_t f)
        {
            Frame& fr0 = F (f);
            fr0 = Frame{};
            const int64_t c = f * Ha;
            double e = 0.0, eh = 0.0;
            for (int i = -Lh; i <= Lh; ++i)
            {
                const int64_t j = c + i;
                if (j < 0 || j >= nIn || j <= nIn - xcap) continue;
                const double w = wl[(size_t) (i + Lh)], v = x[(size_t) (j & xm)], h = hp[(size_t) (j & xm)];
                e += w * v * v; eh += w * h * h;
            }
            fr0.levelDb = (float) dbp (2.0 * e / sumWl);
            fr0.hf = (float) (e > 1e-30 ? std::min (1.0, eh / e) : 0.0);
            auto get = [this] (int64_t j) -> double { return j >= 0 && j < nDec && j > nDec - dcap ? dz[(size_t) (j & dm)] : 0.0; };
            const PitchResult pr = nccfPitch (get, c / dec.D, dec.dsr, rbuf);
            fr0.f0 = (float) pr.f0; fr0.r = (float) pr.r;
            if (pr.f0 > 0.0)
            {
                const double lag = dec.dsr / pr.f0;
                auto rAt = [this] (double t) -> double
                {
                    const int a = (int) std::floor (t);
                    if (a < 1 || a + 2 >= (int) rbuf.size()) return 0.0;
                    return std::max (rbuf[(size_t) a], rbuf[(size_t) a + 1]);
                };
                fr0.rH = (float) rAt (0.5 * lag);
                fr0.rD = (float) rAt (2.0 * lag);
            }
        }

        // octave check against the neighbours, level gate, onset, voicing with hysteresis
        void stage1 (int64_t f)
        {
            Frame& a = F (f);
            double f0 = a.f0;
            if (f0 > 0.0)
            {
                double ref[3]; int nr = 0;
                if (f > 0) { const Frame& p = F (f - 1); if (p.f0 > 0 && p.r >= 0.5f) ref[nr++] = p.f0c > 0 ? p.f0c : p.f0; }
                { const Frame& q = F (f + 1); if (q.f0 > 0 && q.r >= 0.5f) ref[nr++] = q.f0; }
                if (f - lastVoicedF <= 3 && lastVoicedF0 > 0.0) ref[nr++] = lastVoicedF0;
                if (nr > 0)
                {
                    std::sort (ref, ref + nr);
                    const double rf = nr == 3 ? ref[1] : (nr == 2 ? std::sqrt (ref[0] * ref[1]) : ref[0]);
                    const double q = f0 / rf;
                    if (q > 0.42 && q < 0.6 && a.rH >= 0.8f * a.r && f0 * 2.0 <= 550.0) f0 *= 2.0;        // a period too long
                    else if (q > 1.7 && q < 2.4 && a.rD >= 0.85f * a.r && f0 * 0.5 >= 55.0) f0 *= 0.5;    // a period too short
                }
            }
            a.f0c = (float) f0;
            peakDb = std::max ((double) a.levelDb, peakDb - decay);
            const bool active = a.levelDb > -58.0f && a.levelDb > peakDb - 40.0;
            const float prev2 = f >= 2 ? F (f - 2).levelDb : -120.0f;
            const bool onset = active && a.levelDb - prev2 > 15.0f && a.hf > 0.15f;
            const bool wasV = f > 0 && F (f - 1).vr != 0;
            const bool v = active && ! onset && f0 > 0.0 && a.hf < 0.45f && (a.r >= 0.6f || (wasV && a.r >= 0.45f));
            a.active = active ? 1 : 0; a.onset = onset ? 1 : 0; a.vr = v ? 1 : 0;
        }

        // isolated voiced frames out, single gaps in a voiced run filled
        void stage2 (int64_t f)
        {
            Frame& a = F (f);
            const bool pv = f > 0 && F (f - 1).vr, nv = F (f + 1).vr;
            bool v = a.vr ? (pv || nv) : (pv && nv && a.f0c > 0 && a.active && ! a.onset);
            a.f0Final = v ? a.f0c : 0.0f;
            if (v) { lastVoicedF = f; lastVoicedF0 = a.f0c; }
            a.cls = v ? (uint8_t) fcVoiced : (a.active ? (uint8_t) fcUnvoiced : (uint8_t) fcQuiet);
        }

        double ncc (int64_t p, int64_t q, int L) const
        {
            double c = 0, ep = 0, eq = 0;
            const int64_t p0 = p - L / 2, q0 = q - L / 2;
            for (int i = 0; i < L; ++i) { const double u = sample (p0 + i), v = sample (q0 + i); c += u * v; ep += u * u; eq += v * v; }
            return c / std::sqrt (ep * eq + 1e-30);
        }

        void addMark (int64_t pos, double tl, bool newRun)
        {
            if (newRun) ++runId;
            else if (nMarks > 0) mk[(size_t) ((nMarks - 1) & mm)].tr = (float) tl;
            Mark& m = mk[(size_t) (nMarks & mm)];
            m.pos = pos; m.tl = (float) tl; m.tr = (float) tl; m.run = runId;
            ++nMarks;
            lastPos = pos; lastT = tl;
        }

        void placeMarks()
        {
            for (int guard = 0; guard < 64; ++guard)
            {
                if (inRun)
                {
                    const double pf = (lastPos + lastT) / Ha;
                    const int64_t fn = (int64_t) std::floor (pf) + 1;
                    if (fn >= nCls) { knownPos = lastPos; return; }
                    const int64_t fi = (int64_t) std::lround (pf);
                    double f0p = f0At (lastPos + lastT);
                    if (frame (fi).f0Final <= 0.0f || f0p <= 0.0)
                    {
                        inRun = false;
                        searchFrom = lastPos + (int64_t) std::lround (0.6 * lastT);
                        scanF = fi;
                        continue;
                    }
                    double T = std::clamp (sr / f0p, (double) Tmin, (double) Tmax);
                    T = std::clamp (T, 0.75 * lastT, 1.33 * lastT);
                    if (steady > 0.0) T = lastT + (T - lastT) * (1.0 - 0.6 * steady);        // slew: detector flicker does not become warble
                    const int R = std::max (2, (int) std::lround (0.25 * T * (1.0 - 0.5 * steady))), Lt = std::max (8, (int) std::lround (T));
                    const int64_t q0 = lastPos + (int64_t) std::lround (T);
                    if (q0 + R + Lt / 2 + 2 >= nIn) { knownPos = lastPos; return; }
                    const int st = std::max (1, (int) std::lround (sr / 24000.0));
                    double best = -1e9; int64_t bq = q0;
                    auto score = [&] (int64_t q) { const double d = (double) (q - q0) / R; return ncc (lastPos, q, Lt) - 0.15 * d * d; };
                    for (int64_t q = q0 - R; q <= q0 + R; q += st) { const double s = score (q); if (s > best) { best = s; bq = q; } }
                    if (st > 1)
                    {
                        const int64_t c0 = bq;
                        for (int64_t q = c0 - st + 1; q <= c0 + st - 1; ++q) if (q != c0 && std::abs (q - q0) <= R) { const double s = score (q); if (s > best) { best = s; bq = q; } }
                    }
                    addMark (bq, (double) (bq - lastPos), false);
                }
                else
                {
                    while (scanF < nCls && frame (scanF).f0Final <= 0.0f) ++scanF;
                    if (scanF >= nCls) { knownPos = std::max (knownPos, std::max (searchFrom, scanF * Ha - Ha / 2) - 1); return; }
                    const int64_t start = std::max (searchFrom, scanF * Ha - Ha / 2);
                    const double T = std::clamp (sr / frame (scanF).f0Final, (double) Tmin, (double) Tmax);
                    const int Ti = (int) std::lround (T);
                    if (start + Ti + Ti / 2 + 2 >= nIn) { knownPos = std::max (knownPos, start - 1); return; }
                    double mx = -1.0; int64_t at = start;
                    for (int64_t i = start; i < start + Ti; ++i) { const double v = std::abs (sample (i)); if (v > mx) { mx = v; at = i; } }
                    addMark (at, T, true);
                    inRun = true;
                }
            }
        }

        std::vector<double> x, hp, dz, rbuf, wl;
        std::vector<Frame> fr;
        std::vector<Mark> mk;
        Decimator dec;
        sk::Biquad h1, h2;
        int W = 300, xcap = 0, xm = 0, dcap = 0, dm = 0, fcap = 0, fm = 0, mcap = 0, mm = 0;
        double steady = 0.0, sumWl = 1.0, decay = 0.015, peakDb = -120.0, lastT = 0.0, lastVoicedF0 = 0.0;
        int64_t nIn = 0, nDec = 0, nRaw = 0, nS1 = 0, nCls = 0, nMarks = 0, lastPos = 0, searchFrom = 0, scanF = 0, knownPos = -1, lastVoicedF = -100;
        bool inRun = false; int32_t runId = 0;
    };

    //==========================================================================
    // The grain engine (shared by the live insert and the take renderer).
    class Engine
    {
    public:
        static constexpr double kNoise = 0.9, kSoften = 0.6;   // Breath 100 %: noise 0.9 x the grain's spectrum (rising 6 dB / oct from 1 kHz), upper harmonics -8 dB
        static constexpr double kGuardDb = 0.8;                 // the floor guard: output at most this over the input near its noise floor

        // sampleCap: input history kept (live) or the whole line + padding (offline)
        void prepare (double sampleRate, int sampleCap)
        {
            sr = sampleRate;
            tr.prepare (sr, sampleCap);
            hU = std::max (16, (int) std::lround (0.005 * sr));
            Tm = std::max (2 * hU, (int) std::lround (0.020 * sr));
            minStep = std::max (4, (int) std::lround (0.0015 * sr));
            guardN = std::max (16, (int) std::lround (0.004 * sr));
            Jmax = (int) std::lround (kJitterMaxSeconds * sr);
            const int Mh = tr.Tmax + std::max (3 * tr.Ha + tr.fwd, (int) std::ceil (0.8 * tr.Tmax)) + 4;
            Dc = 2 * Tm + Jmax + tr.Tmax + Mh + 8;
            look = Tm + 2;
            cap = nextPow2 (std::max (1024, sampleCap)); cm = cap - 1;
            for (int c = 0; c < MaxCh; ++c) ring[c].assign ((size_t) cap, 0.0);
            nfMin = nextPow2 (2 * hU + 2 + 2 * guardN); nfMax = nextPow2 (2 * Tm + 4 + 2 * guardN);
            ocap = nextPow2 (2 * Tm + nfMax + 2 * guardN + 64); om = ocap - 1;
            for (int c = 0; c < MaxCh; ++c) ola[c].assign ((size_t) ocap, 0.0);
            lgMin = 0; while ((1 << lgMin) < nfMin) ++lgMin;
            int lgMax = lgMin; while ((1 << lgMax) < nfMax) ++lgMax;
            tabs.clear();
            for (int l = lgMin; l <= lgMax; ++l)
            {
                Tab t; t.N = 1 << l; t.fft.init (t.N);
                const int half = t.N / 2;
                for (auto* v : { &t.oct, &t.toneV, &t.toneU, &t.soft, &t.shape, &t.breathS }) v->assign ((size_t) half + 1, 0.0);
                for (int k = 0; k <= half; ++k)
                {
                    const double hz = k * sr / t.N;
                    t.oct[(size_t) k] = std::log2 (std::max (125.0, hz) / 1000.0);
                    double s = 0.0;
                    if (hz > 300.0) { const double u = std::clamp (std::log2 (hz / 300.0) / std::log2 (2000.0 / 300.0), 0.0, 1.0); s = u * u * (3 - 2 * u); }
                    if (hz > 7000.0) s *= std::max (0.3, 1.0 - 0.7 * std::log2 (hz / 7000.0) / std::log2 (12000.0 / 7000.0));
                    t.breathS[(size_t) k] = s;
                    t.shape[(size_t) k] = s * std::clamp (hz / 1000.0, 0.3, 6.0);   // the glottal noise is flatter than the harmonics
                    t.toneV[(size_t) k] = t.toneU[(size_t) k] = t.soft[(size_t) k] = 1.0;
                }
                tabs.push_back (std::move (t));
            }
            zr.assign ((size_t) nfMax, 0.0); zi.assign ((size_t) nfMax, 0.0); nr.assign ((size_t) nfMax, 0.0); ni.assign ((size_t) nfMax, 0.0);
            for (int p = 0; p < MaxCh / 2; ++p) { spR[p].assign ((size_t) nfMax, 0.0); spI[p].assign ((size_t) nfMax, 0.0); }
            pw.assign ((size_t) nfMax / 2 + 1, 0.0); es.assign ((size_t) nfMax / 2 + 1, 0.0); gn.assign ((size_t) nfMax / 2 + 1, 0.0);
            wv.assign ((size_t) (2 * Tm + 8), 0.0);
            for (int c = 0; c < MaxCh; ++c) gb[c].assign ((size_t) (2 * Tm + 8), 0.0);
            lastTone = -1e9; lastBreath = -1e9;
            reset();
        }

        void setChannels (int n) { nch = std::clamp (n, 1, MaxCh); }
        int latency() const { return Dc; }          // the live core latency
        int lookAhead() const { return look; }      // decide output marks this far ahead of the output
        int jitterMax() const { return Jmax; }
        int64_t late() const { return nLate; }      // decisions made before the analysis was final (should stay 0)
        const Tracker& tracker() const { return tr; }
        double lastPitchSt() const { return 12.0 * std::log2 (lastR); }

        void reset()
        {
            tr.reset();
            for (int c = 0; c < MaxCh; ++c) { std::fill (ring[c].begin(), ring[c].end(), 0.0); std::fill (ola[c].begin(), ola[c].end(), 0.0); }
            nIn = 0; floorT = 0; nLate = 0;
            lgInit = false; lgMean = 0.0;
            ext = false;
            refInit = false; refLg = 0.0; corrSt = 0.0; lastR = 1.0;
            rng.seed (set.seed ^ 0xb5297a4du);
            q[0] = OutMark{}; q[1] = OutMark{}; started = false;
            std::fill (shSt.begin(), shSt.end(), 0.0f); std::fill (shW.begin(), shW.end(), 0.0f);
        }

        void setTake (const TakeSettings& s)
        {
            const bool newSeed = s.seed != set.seed;
            set = s;
            tr.setSteady (s.steady);
            fRatio = 1.0 + s.formantPct / 100.0;
            sRatio = std::pow (fRatio, s.sFollow / 100.0);
            breath = s.breath / 100.0;
            if (s.tone != lastTone)
            {
                lastTone = s.tone;
                const double tilt = s.tone / 100.0 * 4.0;     // dB / octave about 1 kHz
                for (auto& t : tabs)
                    for (size_t k = 0; k < t.oct.size(); ++k)
                    {
                        const double db = std::clamp (tilt * t.oct[k], -15.0, 12.0);
                        t.toneV[k] = std::exp (db * 0.11512925464970229);
                        t.toneU[k] = std::exp (0.5 * db * 0.11512925464970229);
                    }
            }
            if (s.breath != lastBreath)
            {
                lastBreath = s.breath;
                for (auto& t : tabs) for (size_t k = 0; k < t.soft.size(); ++k) t.soft[k] = 1.0 - kSoften * breath * t.breathS[k];
            }
            seedDrift (drift, s.seed);
            if (newSeed) rng.seed (s.seed ^ 0xb5297a4du);
        }
        // External shift (the Dsp and the take renderer set it): the grains are cut at the voice's own pitch and
        // formants, and the pitch to apply (Pitch + Intonation + Drift + mood, in semitones) and how voiced the
        // sound is (0..1) are logged every kShHop samples of output time for the shifter that follows
        static constexpr int kShHop = 64, kShLog = 8192;
        void setExternalShift (bool b) { extShift = b; if (b && shSt.empty()) { shSt.assign ((size_t) kShLog, 0.0f); shW.assign ((size_t) kShLog, 0.0f); } }
        // the shifter works on frames: its ratio set at time t acts on sound centred aeLat / 2 earlier, and its mix on
        // sound aeLat earlier (its own delay): so each is read from there
        void shiftFor (int64_t t, int aeLat, double& st, double& w) const
        {
            double s0, w0, s1, w1;
            shiftAt (t - aeLat / 2, s0, w0); shiftAt (t - aeLat, s1, w1);
            st = s0; w = w1;
        }
        void shiftAt (int64_t t, double& st, double& w) const
        {
            if (! extShift || t < 0) { st = 0.0; w = 0.0; return; }
            const size_t i = (size_t) ((t / kShHop) & (kShLog - 1));
            st = shSt[i]; w = shW[i];
        }
        double formantRatio() const { return fRatio; }
        void setFixedRef (double f0Hz) { fixedRefLg = f0Hz > 0.0 ? std::log2 (f0Hz) : 0.0; }

        // ---- input ----
        // live: every processed channel's sample and the detector's, at index nIn
        inline void push (const double* xs, double det)
        {
            const size_t i = (size_t) (nIn & cm);
            for (int c = 0; c < nch; ++c) ring[c][i] = xs[c];
            ++nIn;
            tr.push (det);
        }
        // offline: the channels are read from these arrays (length n); only the detector is pushed
        void useArrays (const float* const* chans, int n) { ext = true; for (int c = 0; c < nch; ++c) ea[c] = chans[c]; en = n; }
        inline void pushDetector (double det) { ++nIn; tr.push (det); }

        // ---- synthesis: decide output marks until they reach target and render each grain once its
        // neighbours are known. amap: output time -> analysis time (monotonic). ----
        template <class Map>
        void synth (double target, const Map& amap)
        {
            if (! started)
            {
                // two unvoiced marks before the start
                q[0] = unvoicedAt (-2.0 * hU, amap); q[1] = unvoicedAt (-1.0 * hU, amap);
                started = true;
            }
            while (q[1].s < target)
            {
                const OutMark c = next (q[1], amap);
                render (q[0], q[1], c);
                q[0] = q[1]; q[1] = c;
            }
        }

        // the finished output sample at t (all grains over it are rendered); read once, in order
        inline double take (int c, int64_t t) { double& v = ola[c][(size_t) (t & om)]; const double o = v; v = 0.0; return o; }
        inline void advanceFloor (int64_t t) { floorT = t + 1; }

        // the input of channel c at sample i (0 outside)
        inline double in (int c, int64_t i) const
        {
            if (ext) return i >= 0 && i < en ? (double) ea[c][(size_t) i] : 0.0;
            return i >= 0 && i < nIn && i > nIn - cap ? ring[c][(size_t) (i & cm)] : 0.0;
        }

    private:
        struct OutMark { double s = 0, a = 0, tl = 0, tr = 0, ps = 0, r = 1, st = 0; int64_t m = -1; bool voiced = false; };   // ps: the period the output spacing follows (tr, smoothed by Glide)
        struct Tab { int N = 0; Fft fft; std::vector<double> oct, toneV, toneU, soft, shape, breathS; };

        template <class Map>
        OutMark unvoicedAt (double s, const Map& amap) const { OutMark o; o.s = s; o.a = amap (s); o.voiced = false; return o; }

        bool voicedMark (int64_t k, double a) const
        {
            if (k < 0) return false;
            const Tracker::Mark& m = tr.mark (k);
            return std::abs ((double) m.pos - a) <= 0.55 * std::max (m.tl, m.tr);
        }

        template <class Map>
        OutMark next (const OutMark& b, const Map& amap)
        {
            OutMark c;
            if (b.voiced)
            {
                const double step = std::clamp (b.ps / b.r, (double) minStep, (double) Tm);
                c.s = b.s + step; c.a = amap (c.s);
                checkLate (c.a);
                const int64_t k = tr.nearest (c.a);
                if (voicedMark (k, c.a)) makeVoiced (c, k, b);
                else c.voiced = false;
            }
            else
            {
                c.s = b.s + hU; c.a = amap (c.s);
                checkLate (c.a + 0.5 * hU);
                const int64_t k = tr.firstAfter (b.a + 0.25 * hU);
                if (k >= 0 && (double) tr.mark (k).pos <= c.a + 0.5 * hU)
                {
                    const double slope = std::max (0.05, (c.a - b.a) / hU);
                    const double step = std::clamp (((double) tr.mark (k).pos - b.a) / slope, 0.25 * hU, 1.75 * hU);
                    c.s = b.s + step; c.a = amap (c.s);
                    makeVoiced (c, k, b);
                }
                else c.voiced = false;
            }
            if (! c.voiced) corrSt *= 0.8;
            if (extShift) logSpan (b, c);
            return c;
        }

        // the shift and the voicing between two output marks, per kShHop block (a voiced mark carries its own pitch, an unvoiced one takes its neighbour's)
        void logSpan (const OutMark& b, const OutMark& c)
        {
            const int64_t h0 = (int64_t) std::ceil (b.s / kShHop), h1 = (int64_t) std::ceil (c.s / kShHop);
            if (h1 <= h0) return;
            const double sb = b.voiced ? b.st : (c.voiced ? c.st : 0.0), sc = c.voiced ? c.st : sb;
            const double wb = b.voiced ? 1.0 : 0.0, wc = c.voiced ? 1.0 : 0.0, span = std::max (1.0, c.s - b.s);
            for (int64_t h = std::max<int64_t> (h0, 0); h < h1; ++h)
            {
                const double f = std::clamp ((double) (h * kShHop) - b.s, 0.0, span) / span;
                const size_t i = (size_t) (h & (kShLog - 1));
                shSt[i] = (float) (sb + (sc - sb) * f); shW[i] = (float) (wb + (wc - wb) * f);
            }
        }

        void checkLate (double a) { if (! ext && a + tr.Tmax > (double) tr.known()) ++nLate; }

        void makeVoiced (OutMark& c, int64_t k, const OutMark& b)
        {
            const Tracker::Mark& m = tr.mark (k);
            c.voiced = true; c.m = k; c.a = (double) m.pos; c.tl = m.tl; c.tr = m.tr;
            // the period the output spacing follows: the mark's own (Glide 0, tracking on: exactly as before),
            // rounded off by Glide, or only the slow mean of the voice with tracking off
            c.ps = m.tr;
            if (set.trackOff || set.glide > 0.0f)
            {
                const double lr = std::log (std::max (1.0, (double) m.tr)), dt = std::max (0.0, (c.s - b.s) / sr);
                if (set.trackOff)
                {
                    if (! lgInit) { lgMean = lr; lgInit = true; } else lgMean += (lr - lgMean) * (1.0 - std::exp (-dt / 1.0));
                    c.ps = std::exp (lgMean);
                }
                else if (b.voiced && b.ps > 0.0)
                {
                    const double tau = 0.005 + 0.45 * std::pow ((double) set.glide, 1.5), lb = std::log (b.ps);
                    c.ps = std::exp (lb + (lr - lb) * (1.0 - std::exp (-dt / tau)));
                }
            }
            // the pitch ratio: Pitch + Intonation + Drift
            double corr = 0.0;
            if (set.intonation != 100.0f)
            {
                double f0 = tr.f0At ((double) m.pos);
                if (f0 <= 0.0) f0 = sr / std::max (1.0, 0.5 * (m.tl + m.tr));
                const double lgf = std::log2 (std::max (40.0, f0));
                const double dt = (c.s - b.s) / sr;
                if (fixedRefLg != 0.0) refLg = fixedRefLg;
                else if (! refInit) { refLg = lgf; refInit = true; }
                else refLg += (lgf - refLg) * std::min (1.0, dt / 2.0);
                const double target = std::clamp (12.0 * (set.intonation / 100.0 - 1.0) * (lgf - refLg), -7.0, 7.0);
                corrSt = b.voiced ? corrSt + (target - corrSt) * std::min (1.0, dt / 0.015) : target;
                corr = corrSt;
            }
            else corrSt = 0.0;
            const double cents = set.drift > 0.0f ? set.drift / 100.0 * 25.0 * drift.at (c.s / sr) : 0.0;
            // the mood's tremor (a shake of the pitch at 4 to 6.5 Hz) and unevenness (a different pitch every 10 ms or so, smoothly)
            double mood = 0.0;
            if (set.tremorCents > 0.0f)
                mood += (double) set.tremorCents * std::sin (2.0 * 3.14159265358979 * (4.0 + 2.5 * (double) (set.seed & 255u) / 255.0) * c.s / sr + (double) (set.seed >> 24) * 0.0245);
            if (set.rough > 0.0f)
            {
                const double qr = c.s / (0.01 * sr); const int64_t i0 = (int64_t) std::floor (qr); const double f = qr - (double) i0;
                auto h = [&] (int64_t n) { uint32_t x = (uint32_t) n * 2654435761u ^ set.seed; x ^= x >> 15; x *= 0x2c1b3c6du; x ^= x >> 12; return (double) (x >> 8) * (2.0 / 16777216.0) - 1.0; };
                mood += (double) set.rough * ((1.0 - f) * h (i0) + f * h (i0 + 1));
            }
            const double st = (double) set.pitchSt + corr + (cents + mood) / 100.0;
            c.st = st;
            lastR = st == 0.0 ? 1.0 : std::pow (2.0, st / 12.0);
            c.r = extShift ? 1.0 : lastR;   // external shift: the grains stay at the voice's own pitch and formants (Aether moves them after)
        }

        static inline double cubic (double ym1, double y0, double y1, double y2, double t)
        {
            const double c1 = 0.5 * (y1 - ym1), c2 = ym1 - 2.5 * y0 + 2.0 * y1 - 0.5 * y2, c3 = 0.5 * (y2 - ym1) + 1.5 * (y0 - y1);
            return ((c3 * t + c2) * t + c1) * t + y0;
        }
        inline double interp (int c, double p) const
        {
            const double fl = std::floor (p);
            const int64_t i = (int64_t) fl; const double t = p - fl;
            if (t == 0.0) return in (c, i);
            return cubic (in (c, i - 1), in (c, i), in (c, i + 1), in (c, i + 2), t);
        }

        void olaAdd (int c, int64_t t, double v) { if (t >= floorT) ola[c][(size_t) (t & om)] += v; }

        // Plosives: an onset that dies away within 15 ms (a burst; an S that starts and stays is not one) and the
        // 25 ms after it; Sibilance: other unvoiced frames with most of their energy up high.
        // Plosives -1 = -12 dB, Sibilance -1 = -30 dB, +1 = +6 dB for both; anything else is as recorded. (Only frames up to 15 ms ahead are read, so a live
        // insert and a render decide the same.)
        double unvoicedGain (double a) const
        {
            const int64_t f = (int64_t) std::floor (a / tr.Ha);
            bool burst = false;
            for (int d = 0; d <= 5; ++d)
                if (tr.frame (f - d).onset)
                {
                    const int64_t fo = f - d;
                    const double peak = std::max (tr.frame (fo).levelDb, tr.frame (fo + 1).levelDb);
                    burst = tr.frame (fo + 3).levelDb < peak - 3.0;
                    break;
                }
            const Tracker::Frame& fr = tr.frame (f);
            double db = 0.0;
            if (burst) db = set.plos < 0.0f ? 12.0 * set.plos : 6.0 * set.plos;
            else if (fr.cls == fcUnvoiced && fr.hf >= 0.35f) db = set.sib < 0.0f ? 30.0 * set.sib : 6.0 * set.sib;   // the de-esser goes much further: -30 dB
            return db == 0.0 ? 1.0 : sk::dbToLin (db);
        }

        void render (const OutMark& A, const OutMark& B, const OutMark& C)
        {
            const double DL = B.s - A.s, DR = C.s - B.s;
            double hL = DL, hR = DR, Fr = 1.0, g = 1.0;
            if (B.voiced)
            {
                Fr = extShift ? 1.0 : fRatio;
                hL = std::min (DL, B.tl / Fr); hR = std::min (DR, B.tr / Fr);
                g = std::clamp (std::sqrt ((DL + DR) / std::max (1e-9, hL + hR)), 1.0, 2.0);
            }
            if (! B.voiced && (set.sib != 0.0f || set.plos != 0.0f)) g *= unvoicedGain (B.a);
            hL = std::max (hL, 1.0); hR = std::max (hR, 1.0);
            const int64_t t0 = (int64_t) std::ceil (B.s - hL), t1 = (int64_t) std::floor (B.s + hR);
            const int Lg = (int) std::min<int64_t> (t1 - t0 + 1, (int64_t) wv.size());
            if (Lg <= 0) return;
            for (int j = 0; j < Lg; ++j)
            {
                const double u = (double) (t0 + j) - B.s;
                wv[(size_t) j] = g * (u < 0.0 ? 0.5 + 0.5 * std::cos (kPi * u / hL) : 0.5 + 0.5 * std::cos (kPi * u / hR));
            }
            for (int c = 0; c < nch; ++c)
            {
                double* G = gb[c].data();
                for (int j = 0; j < Lg; ++j) G[j] = wv[(size_t) j] == 0.0 ? 0.0 : wv[(size_t) j] * interp (c, B.a + Fr * ((double) (t0 + j) - B.s));
            }
            const bool eq = B.voiced ? (set.tone != 0.0f || breath > 0.0) : (set.tone != 0.0f || sRatio != 1.0);
            if (! eq)
            {
                for (int c = 0; c < nch; ++c) { const double* G = gb[c].data(); for (int j = 0; j < Lg; ++j) olaAdd (c, t0 + j, G[j]); }
                return;
            }
            equalise (B, t0, Lg);
        }

        // the grain through a zero-phase EQ (two channels per FFT), plus breath noise on voiced grains
        void equalise (const OutMark& B, int64_t t0, int Lg)
        {
            const int Nf = std::min (nfMax, std::max (nfMin, nextPow2 (Lg + 2 * guardN)));
            int l = 0; while ((1 << l) < Nf) ++l;
            Tab& T = tabs[(size_t) std::clamp (l - lgMin, 0, (int) tabs.size() - 1)];
            const int N = T.N, half = N / 2, o = (N - Lg) / 2;
            const int np = (nch + 1) / 2;
            for (int p = 0; p < np; ++p)
            {
                double* R = spR[p].data(); double* I = spI[p].data();
                std::fill (R, R + N, 0.0); std::fill (I, I + N, 0.0);
                const double* A = gb[2 * p].data();
                for (int j = 0; j < Lg; ++j) R[o + j] = A[j];
                if (2 * p + 1 < nch) { const double* Bq = gb[2 * p + 1].data(); for (int j = 0; j < Lg; ++j) I[o + j] = Bq[j]; }
                T.fft.run (R, I, false);
            }
            // gains
            double* Gk = gn.data();
            if (B.voiced) for (int k = 0; k <= half; ++k) Gk[k] = T.toneV[(size_t) k] * (breath > 0.0 ? T.soft[(size_t) k] : 1.0);
            else
            {
                for (int k = 0; k <= half; ++k) Gk[k] = T.toneU[(size_t) k];
                if (sRatio != 1.0)
                {
                    // S Follow: the smoothed envelope of the grain moved by the S ratio, as an EQ
                    for (int k = 0; k <= half; ++k)
                    {
                        double s = 0.0;
                        for (int p = 0; p < np; ++p)
                        {
                            const double* R = spR[p].data(); const double* I = spI[p].data();
                            const int m = (N - k) & (N - 1);
                            const double ar = 0.5 * (R[k] + R[m]), ai = 0.5 * (I[k] - I[m]), br = 0.5 * (I[k] + I[m]), bi = -0.5 * (R[k] - R[m]);
                            s += ar * ar + ai * ai + (2 * p + 1 < nch ? br * br + bi * bi : 0.0);
                        }
                        pw[(size_t) k] = s;
                    }
                    const int w = std::max (1, (int) std::lround (400.0 / (sr / N)));
                    double acc = 0.0; int cnt = 0;
                    for (int k = 0; k <= std::min (half, w); ++k) { acc += pw[(size_t) k]; ++cnt; }
                    for (int k = 0; k <= half; ++k)
                    {
                        es[(size_t) k] = std::log (std::max (0.0, acc) / std::max (1, cnt) + 1e-24);   // (the running sum can drift a hair below 0)
                        if (k + w + 1 <= half) { acc += pw[(size_t) (k + w + 1)]; ++cnt; }
                        if (k - w >= 0) { acc -= pw[(size_t) (k - w)]; --cnt; }
                    }
                    const double lnMax = 9.0 * 0.11512925464970229;
                    for (int k = 0; k <= half; ++k)
                    {
                        const double b = k / sRatio; const int k0 = std::min (half - 1, (int) b); const double t = b - k0;
                        const double e2 = es[(size_t) k0] + (es[(size_t) k0 + 1] - es[(size_t) k0]) * t;
                        Gk[k] *= std::exp (std::clamp (0.5 * (e2 - es[(size_t) k]), -lnMax, lnMax));
                    }
                }
            }
            const bool noise = B.voiced && breath > 0.0;
            double sw2 = 0.0; if (noise) for (int j = 0; j < Lg; ++j) sw2 += wv[(size_t) j] * wv[(size_t) j];
            const double nScale = noise ? kNoise * breath * std::sqrt ((double) N / std::max (1e-9, sw2)) : 0.0;
            for (int p = 0; p < np; ++p)
            {
                double* R = spR[p].data(); double* I = spI[p].data();
                const bool two = 2 * p + 1 < nch;
                if (noise)
                {
                    // noise shaped by each channel's own grain spectrum (before the gains), random phase
                    std::fill (nr.begin(), nr.begin() + N, 0.0); std::fill (ni.begin(), ni.begin() + N, 0.0);
                    for (int k = 1; k < half; ++k)
                    {
                        const int m = N - k;
                        const double ar = 0.5 * (R[k] + R[m]), ai = 0.5 * (I[k] - I[m]), br = 0.5 * (I[k] + I[m]), bi = -0.5 * (R[k] - R[m]);
                        const double sh = T.shape[(size_t) k] * T.toneV[(size_t) k] * nScale;
                        const double th1 = kTwoPi * rng.uni(), th2 = two ? kTwoPi * rng.uni() : 0.0;
                        if (sh <= 0.0) continue;
                        const double ma = sh * std::sqrt (ar * ar + ai * ai), mb = two ? sh * std::sqrt (br * br + bi * bi) : 0.0;
                        const double nar = ma * std::cos (th1), nai = ma * std::sin (th1), nbr = mb * std::cos (th2), nbi = mb * std::sin (th2);
                        nr[(size_t) k] = nar - nbi; ni[(size_t) k] = nai + nbr;
                        nr[(size_t) m] = nar + nbi; ni[(size_t) m] = nbr - nai;
                    }
                    T.fft.run (nr.data(), ni.data(), true);
                    const double inv = 1.0 / N;
                    for (int j = 0; j < Lg; ++j)
                    {
                        const double w = wv[(size_t) j] * inv;
                        olaAdd (2 * p, t0 + j, nr[(size_t) (o + j)] * w);
                        if (two) olaAdd (2 * p + 1, t0 + j, ni[(size_t) (o + j)] * w);
                    }
                }
                for (int k = 0; k <= half; ++k)
                {
                    R[k] *= Gk[k]; I[k] *= Gk[k];
                    if (k > 0 && k < half) { R[N - k] *= Gk[k]; I[N - k] *= Gk[k]; }
                }
                T.fft.run (R, I, true);
                const double inv = 1.0 / N;
                const int64_t b0 = t0 - o;
                for (int j = 0; j < N; ++j)
                {
                    olaAdd (2 * p, b0 + j, R[j] * inv);
                    if (two) olaAdd (2 * p + 1, b0 + j, I[j] * inv);
                }
            }
        }

        double sr = 48000.0;
        Tracker tr;
        TakeSettings set;
        Wobble drift;
        double lgMean = 0.0; bool lgInit = false;   // Pitch Tracking off: the slow mean of the voice's period (log)
        sk::Rng rng;
        int hU = 240, Tm = 960, minStep = 72, guardN = 192, Jmax = 576, Dc = 5000, look = 962;
        int cap = 0, cm = 0, ocap = 0, om = 0, nfMin = 1024, nfMax = 4096, lgMin = 10, nch = 1;
        std::vector<double> ring[MaxCh], ola[MaxCh], gb[MaxCh], spR[MaxCh / 2], spI[MaxCh / 2];
        std::vector<double> zr, zi, nr, ni, pw, es, gn, wv;
        std::vector<Tab> tabs;
        const float* ea[MaxCh] {}; int en = 0; bool ext = false;
        int64_t nIn = 0, floorT = 0, nLate = 0;
        double fRatio = 1.0, sRatio = 1.0, breath = 0.0, lastTone = -1e9, lastBreath = -1e9;
        bool extShift = false; std::vector<float> shSt, shW;
        bool refInit = false; double refLg = 0.0, fixedRefLg = 0.0, corrSt = 0.0, lastR = 1.0;
        OutMark q[2]; bool started = false;
    };

    //==========================================================================
    // The floor guard: wherever the input is near its own noise floor, the output may be at most
    // kGuardDb over it (smoothed powers, a held reference so word tails are never cut).
    struct FloorGuard
    {
        double aP = 0.001, hold = 0.999, rise = 1.0, att = 0.01, rel = 0.002;
        double pd = 0, pw = 0, ph = 0, fl = -1.0, g = 1.0;
        void prepare (double sr)
        {
            aP = 1.0 - std::exp (-1.0 / (0.02 * sr));
            hold = std::exp (-1.0 / (0.04 * sr));
            rise = std::pow (10.0, 3.0 / 10.0 / sr);       // the floor estimate rises at most 3 dB / s
            att = 1.0 - std::exp (-1.0 / (0.01 * sr)); rel = 1.0 - std::exp (-1.0 / (0.06 * sr));
            reset();
        }
        void reset() { pd = pw = ph = 0.0; fl = -1.0; g = 1.0; }
        // ref: input power (aligned), out: output power; returns the gain for this sample
        inline double run (double ref, double out)
        {
            pd += (ref - pd) * aP; pw += (out - pw) * aP;
            ph = std::max (pd, ph * hold);
            if (fl < 0.0) { if (pd > 1e-14) fl = pd; }
            else fl = std::min (pd > 1e-14 ? pd : fl, fl * rise);
            double gt = 1.0;
            if (fl > 0.0 && ph > 0.0)
            {
                const double above = 10.0 * std::log10 (ph / fl);            // dB over the floor
                const double qn = std::clamp ((12.0 - above) / 6.0, 0.0, 1.0);   // 1 within 6 dB of the floor, 0 past 12 dB
                if (qn > 0.0 && pw > ph * 1.2022644346174131)                  // 10^(0.8 / 10)
                    gt = 1.0 - qn * (1.0 - std::max (0.25, std::sqrt (ph * 1.2022644346174131 / pw)));
            }
            g += (gt - g) * (gt < g ? att : rel);
            return g;
        }
    };

    //==========================================================================
    // The plugin engine: take playback, ARM INPUT, and the live insert.
    //==========================================================================
    // The shift: Aether's Voice mode (harmonic-locked partials, a true-envelope formant, formants kept while the
    // pitch moves), tuned for what an NPC voice needs, up to about an octave either way. One engine per channel pair
    // (a centre or a lone channel is fed to both sides). The engine decides the pitch (Pitch + Intonation + Drift + mood)
    // and how voiced each moment is; the unvoiced part (S, T, breaths) is not shifted (Aether's mix follows the voicing).
    class Shifter
    {
    public:
        static constexpr int kPairs = MaxCh / 2;
        void prepare (double sampleRate)
        {
            for (auto& e : e_) { e.prepare (sampleRate); }
            base = aether::Params();
            base.mode = 1;             // Voice
            base.quality = 1;          // Balanced: 2048-sample frames, enough bins between the harmonics of a low male voice
            base.formantLock = true;   // the formants stay where they are unless Formant moves them
            base.formantTrack = true;  // the envelope follows the pitch (clean up to an octave)
            base.tonalityHz = 8000.0f;
            base.transient = 0.5f;
            base.link = true;
            base.mix = 1.0f;
            for (auto& e : e_) e.set (base);
            reset();
        }
        void reset() { for (auto& e : e_) e.reset(); }
        int latency() const { return e_[0].latency(); }
        void setChannels (int n) { np = std::clamp ((n + 1) / 2, 1, kPairs); }
        // st semitones, w voicing 0..1, fRatio the formant ratio (1 = as recorded)
        void setShift (double st, double w, double fRatio)
        {
            aether::Params p = base;
            p.semitones = (float) std::clamp (st, -24.0, 24.0);
            p.formant = (float) std::clamp (12.0 * std::log2 (std::max (0.25, fRatio)), -12.0, 12.0);
            p.mix = (float) std::clamp (w, 0.0, 1.0);
            for (int i = 0; i < np; ++i) e_[i].set (p);
        }
        // in / out: the nProc processed channels in order (pairs: 0-1, 2-3 ...)
        inline void process (const double* in, double* out, int nProc)
        {
            for (int i = 0; i < np; ++i)
            {
                const int a = 2 * i, b = a + 1 < nProc ? a + 1 : a;
                float ol = 0.0f, orr = 0.0f;
                e_[i].process ((float) in[a], (float) in[b], ol, orr);
                out[a] = ol; if (b != a) out[b] = orr;
            }
        }
    private:
        aether::Engine e_[kPairs];
        aether::Params base;
        int np = 1;
    };

    class Dsp
    {
    public:
        static constexpr int SLOTS = 1 + kMaxTakes;     // slot 0: your line, 1..8: the takes
        static constexpr double kSourceSeconds = 8.0;   // longest line (loads and ARM INPUT)
        static constexpr double kSlotSeconds = 12.0;    // longest take (8 s at 0.7x is 11.4 s)
        static constexpr int kHist = 128;

        struct View
        {
            // the live insert, now
            bool live = false, neutral = true;
            float inF0 = 0, pitchSt = 0, levelDb = -120, matchDb = 0, limitDb = 0, outLevel = 0;
            uint8_t cls = fcQuiet;
            int liveTake = 0;
            // the last kHist frames of the live insert (oldest first): f0 (Hz, 0 none), class, input level dB, applied pitch st
            std::array<float, kHist> histF0 {}, histLevel {}, histPitch {};
            std::array<uint8_t, kHist> histCls {};
            // takes and playback
            bool playing = false, armed = false, recording = false, hasSource = false;
            int playSlot = 0, captures = 0, memVersion = 0, takesInMemory = 0;
            float playPos = 0, sourceSeconds = 0, recProgress = 0;
            std::array<float, kMaxTakes> takeSeconds {};
            // latency
            int latency = 0; float latencyMs = 0;
            uint32_t serial = 0;
        };

        Dsp() { for (int i = 0; i < kNumParams; ++i) { last[i] = -1e30f; cur[i] = kParams[i].def; } }

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            eng = std::make_shared<Engine>();
            eng->prepare (sr, (int) std::lround (0.25 * sr));
            eng->setExternalShift (true);
            sh = std::make_shared<Shifter>();
            sh->prepare (sr);
            sh->setChannels (nProc);
            aeLat = sh->latency();
            Jmax = eng->jitterMax();
            coreLatency = eng->latency();
            limiter.prepare (sr, 1.5);
            latency = coreLatency + aeLat + limiter.latency();
            ringSize = nextPow2 (coreLatency + aeLat + 2 * Jmax + 64); rMask = ringSize - 1;
            for (int c = 0; c < MaxCh; ++c) ring[c].assign ((size_t) ringSize, 0.0);
            histEvery = 2 * eng->tracker().Ha;
            cap = (int) (kSlotSeconds * sr);
            mAudio.assign ((size_t) SLOTS * (size_t) cap, 0.0f);
            mMeta.assign ((size_t) SLOTS * 3, 0.0f);
            capture.prepare (sr, kSourceSeconds); capture.setTidy (true);
            xfStep = 1.0 / (0.02 * sr);
            corrStep = 1.0 / (0.2 * sr);
            kdS.setShelf (sr); kdH.setHp (sr); kwS.setShelf (sr); kwH.setHp (sr);
            fg.prepare (sr);
            gStep = std::exp (-1.0 / (0.01 * sr));
            for (int i = 0; i < kNumParams; ++i) last[i] = -1e30f;
            reset();
        }

        void reset()
        {
            limiter.reset(); capture.reset();
            resetLive();
            playing = false; playPos = 0; playSlot = 0;
            outLvl = 0.0;
        }

        int getLatencySamples() const { return latency; }
        void setOutput (sk::OutMode m, double) { outMode = m; }
        // the kit says which slots the host has (quad = L R Ls Rs: only those are processed, the take goes to the front pair)
        void setLayoutMask (int mask) { lay.set (mask); if (lay.nch != nch) { nch = lay.nch; setChannels(); resetLive(); } }
        void regenerate (unsigned int) {}       // the takes come from the Seed parameter (renders repeat)

        void command (int c)
        {
            if (c == cmdStop) playing = false;
            else if (c == cmdArm) capture.toggle();
            else if (c == cmdPlaySource) startPlay (0);
            else if (c == cmdResetLive) resetLive();
            else if (c >= cmdTake0 && c < cmdTake0 + kMaxTakes) startPlay (1 + (c - cmdTake0));
        }

        // ---- stored sounds (saved with the session) ----
        int memSlots() const { return SLOTS; }
        int memSlotCap() const { return cap; }
        std::vector<float>& memAudio() { return mAudio; }
        std::vector<float>& memMeta() { return mMeta; }
        void setCaptureAllowed (bool b) { captureAllowed = b; }
        void memorySwapped()
        {
            if (mAudio.size() < (size_t) SLOTS * (size_t) cap || mMeta.size() < (size_t) SLOTS * 3)
            {
                mAudio.assign ((size_t) SLOTS * (size_t) cap, 0.0f);
                mMeta.assign ((size_t) SLOTS * 3, 0.0f);
            }
            playing = false;
            ++memVersion;
        }
        bool finished() const { return ! playing; }

        void setParams (const float* v)
        {
            bool changed = false;
            for (int i = 0; i < kNumParams; ++i) if (v[i] != last[i]) { changed = true; break; }
            if (! changed) return;
            for (int i = 0; i < kNumParams; ++i) { last[i] = v[i]; cur[i] = v[i]; }
            const int m = std::clamp ((int) std::lround (v[pMode]), 0, 1);
            if (m != mode) { mode = m; resetLive(); }
            liveTake = std::clamp ((int) std::lround (v[pLiveTake]), 0, kMaxTakes);
            const TakeSettings s = takeSettings (cur, liveTake);
            eng->setTake (s);
            jitterAmt = s.jitter / 100.0;
            seedJitter (jit, s.seed);
            neutral = isNeutral (s);
            matchOn = s.match;
            gT = sk::dbToLin ((double) v[pOutput]);
            if (v[pOutput] == 0.0f) gT = 1.0;
            limiter.setCeiling (sk::dbToLin ((double) v[pCeiling]));
        }

        inline void process (double inL, double inR, double* out)
        {
            const double in[MaxCh] = { inL, inR, 0, 0, 0, 0, 0, 0 };
            processMulti (in, 2, out);
        }

        // every input channel in kit order (L R C LFE Ls Rs Lsr Rsr); numIn = 1, 2, 6 or 8
        inline void processMulti (const double* in, int numIn, double* out)
        {
            const int want = lay.channelsFor (numIn);
            if (want != nch) { nch = want; setChannels(); resetLive(); }

            // ARM INPUT: the next line you play becomes your line (slot 0)
            double mono = 0.0; for (int c = 0; c < nch; ++c) if (! (lay.hasLfe && c == 3)) mono += in[c];
            mono /= (double) nProc;
            if (capture.process (mono, captureAllowed, mAudio.data(), mMeta.data(), cap))
                ++memVersion;

            // take playback
            double pb = 0.0;
            if (playing)
            {
                const int len = std::min (cap, (int) mMeta[(size_t) playSlot * 3]);
                if (playPos < len) pb = mAudio[(size_t) playSlot * (size_t) cap + (size_t) playPos++];
                else playing = false;
            }

            double o[MaxCh] {};
            if (mode == kModeLive)
            {
                const int wi = (int) (now & rMask);
                for (int c = 0; c < nch; ++c) ring[c][(size_t) wi] = in[c];
                double px[MaxCh];
                for (int q = 0; q < nProc; ++q) px[q] = in[procCh[q]];
                eng->push (px, lay.hasC ? in[2] : mono);
                const auto amap = [this] (double s) { return liveMap (s); };
                eng->synth ((double) now + eng->lookAhead(), amap);
                double wet[MaxCh] {};
                {
                    // the grains, then the shift (Aether's Voice mode) at the pitch and voicing the engine decided for this moment
                    double g[MaxCh] {}, sg[MaxCh] {};
                    for (int q = 0; q < nProc; ++q) g[q] = eng->take (q, now);
                    if ((now & (Engine::kShHop - 1)) == 0) { double st, w; eng->shiftFor (now, aeLat, st, w); sh->setShift (st, w, eng->formantRatio()); }
                    sh->process (g, sg, nProc);
                    for (int q = 0; q < nProc; ++q) wet[procCh[q]] = sg[q];
                }
                eng->advanceFloor (now);
                if (now % histEvery == 0) pushHist();
                const int ri = (int) ((now - coreLatency - aeLat) & rMask);
                // to and from the engine: a 20 ms crossfade; at rest on the dry side it is exactly the delayed input
                const double tgt = neutral ? 0.0 : 1.0;
                if (xf < tgt) xf = std::min (tgt, xf + xfStep); else if (xf > tgt) xf = std::max (tgt, xf - xfStep);
                // loudness, measured where it is heard: the K-weighted speech power of the wet output against the (aligned) dry
                double dd = 0.0, ww = 0.0;
                if (lay.hasC) { dd = now >= coreLatency + aeLat ? ring[2][(size_t) ri] : 0.0; ww = wet[2]; }
                else
                {
                    for (int q = 0; q < nProc; ++q) { const int c = procCh[q]; dd += now >= coreLatency + aeLat ? ring[c][(size_t) ri] : 0.0; ww += wet[c]; }
                    dd /= nProc; ww /= nProc;
                }
                { const double yd = kdH.run (kdS.run (dd)), yw = kwH.run (kwS.run (ww)); aD += yd * yd; aW += yw * yw; }
                if (++aN >= hopM)
                {
                    const double lv = dbp (aD / aN);
                    pkD = std::max (lv, pkD - 3.0 * hopM / sr);
                    if (matchOn && lv > -60.0 && lv > pkD - 40.0 && aW > 1e-20)
                    {
                        if (! tdInit) { avD = aD; avW = aW; tdInit = true; }
                        const double a = std::min (1.0, (hopM / sr) / 2.0);
                        avD += (aD - avD) * a; avW += (aW - avW) * a;
                    }
                    corrT = matchOn && tdInit ? std::clamp (std::sqrt (avD / std::max (avW, 1e-30)), 0.5, 2.0) : 1.0;
                    aD = aW = 0.0; aN = 0;
                }
                corrS += (corrT - corrS) * corrStep;
                // the floor guard against the input the output was made from (jitter included)
                double pr = 0.0, po = 0.0;
                {
                    const int64_t ai = (int64_t) std::lround (liveMap ((double) (now - aeLat)));
                    const bool ok = ai >= 0 && ai > now - ringSize && ai <= now;
                    for (int q = 0; q < nProc; ++q)
                    {
                        const int c = procCh[q];
                        const double d = ok ? ring[c][(size_t) (ai & rMask)] : 0.0, w = wet[c] * corrS;
                        pr += d * d; po += w * w;
                    }
                }
                const double gg = fg.run (pr, po) * corrS;
                for (int c = 0; c < nch; ++c)
                {
                    const double dry = now >= coreLatency + aeLat ? ring[c][(size_t) ri] : 0.0;
                    if (lay.hasLfe && c == 3) { o[c] = dry; continue; }
                    const double w = wet[c] * gg;
                    o[c] = xf == 0.0 ? dry : (xf == 1.0 ? w : dry + (w - dry) * xf);
                }
                ++now;
            }
            // output gain (10 ms; exactly 1 at 0 dB once settled)
            if (gS != gT) { gS = gT + (gS - gT) * gStep; if (std::abs (gS - gT) < 1e-9) gS = gT; }
            const int nOut = nch;
            if (gS != 1.0) for (int c = 0; c < nOut; ++c) o[c] *= gS;
            if (pb != 0.0)
            {
                if (nch == 1) o[0] += pb;
                else if (nch == 2) { o[0] += pb * 0.70710678; o[1] += pb * 0.70710678; }
                else if (lay.hasC) o[2] += pb;
                else { o[0] += pb * 0.70710678; o[1] += pb * 0.70710678; }   // quad: no centre, the take goes to the front pair
            }
            limiter.process (o, nOut);
            outLvl = std::max (outLvl * 0.9997, std::abs (o[0]) + (nOut > 1 ? std::abs (o[1]) : 0.0));

            for (int c = 0; c < sk::MaxOut; ++c) out[c] = 0.0;
            if (outMode == sk::OutMode::stereo || outMode == sk::OutMode::binaural)
            {
                if (nch == 1) { out[0] = out[1] = o[0]; }
                else if (nch == 2) { out[0] = o[0]; out[1] = o[1]; }
                else
                {
                    const double k = 0.70710678;
                    out[0] = o[0] + k * o[2] + k * o[4] + (nch > 6 ? k * o[6] : 0.0);
                    out[1] = o[1] + k * o[2] + k * o[5] + (nch > 6 ? k * o[7] : 0.0);
                }
            }
            else if (outMode == sk::OutMode::surround51 && nch == 8)
            {
                for (int c = 0; c < 6; ++c) out[c] = o[c];
                out[4] += 0.70710678 * o[6]; out[5] += 0.70710678 * o[7];
            }
            else if (nch == 1) { out[0] = out[1] = o[0]; }
            else for (int c = 0; c < nch; ++c) out[c] = o[c];
        }

        void fillView (View& v) const
        {
            v.live = mode == kModeLive; v.neutral = neutral; v.liveTake = liveTake;
            v.inF0 = lastF.f0Final; v.cls = lastF.cls; v.levelDb = lastF.levelDb;
            v.pitchSt = (float) eng->lastPitchSt(); v.matchDb = (float) (20.0 * std::log10 (std::max (1e-9, corrS)));
            v.limitDb = (float) (20.0 * std::log10 (std::max (1e-6, limiter.gainReduction())));
            v.outLevel = (float) std::min (1.0, outLvl);
            for (int i = 0; i < kHist; ++i)
            {
                const int j = (histHead + i) % kHist;
                v.histF0[(size_t) i] = histF0[(size_t) j]; v.histLevel[(size_t) i] = histLevel[(size_t) j];
                v.histPitch[(size_t) i] = histPitch[(size_t) j]; v.histCls[(size_t) i] = histCls[(size_t) j];
            }
            v.playing = playing; v.playSlot = playSlot;
            const int len = (int) mMeta[(size_t) std::clamp (playSlot, 0, SLOTS - 1) * 3];
            v.playPos = (playing && len > 0) ? (float) playPos / (float) len : 0.0f;
            v.armed = capture.armed; v.recording = capture.recording; v.recProgress = capture.progress();
            v.hasSource = mMeta.size() >= 3 && mMeta[0] >= 64.0f;
            v.captures = capture.captures; v.memVersion = memVersion;
            v.sourceSeconds = mMeta.size() >= 3 ? (float) (mMeta[0] / sr) : 0.0f;
            int nt = 0;
            for (int t = 0; t < kMaxTakes; ++t)
            {
                const float l = mMeta.size() >= (size_t) (t + 2) * 3 ? mMeta[(size_t) (t + 1) * 3] : 0.0f;
                v.takeSeconds[(size_t) t] = (float) (l / sr);
                if (l >= 64.0f) ++nt;
            }
            v.takesInMemory = nt;
            v.latency = latency; v.latencyMs = (float) (1000.0 * latency / sr);
            v.serial = ++serial;
        }

        // tests
        int coreLatencySamples() const { return coreLatency + aeLat; }
        int64_t lateDecisions() const { return eng->late(); }

    private:
        double liveMap (double s) const { return s - coreLatency + (jitterAmt > 0.0 ? jitterAmt * Jmax * jit.at (s / sr) : 0.0); }

        void setChannels()
        {
            nProc = 0;
            for (int c = 0; c < nch; ++c) if (lay.processed (c)) procCh[nProc++] = c;
            eng->setChannels (nProc);
            if (sh) sh->setChannels (nProc);
        }

        void resetLive()
        {
            for (int c = 0; c < MaxCh; ++c) std::fill (ring[c].begin(), ring[c].end(), 0.0);
            eng->setChannels (nProc);
            eng->reset();
            if (sh) { sh->setChannels (nProc); sh->reset(); }
            now = 0; xf = neutral ? 0.0 : 1.0;
            lastF = Tracker::Frame{};
            kdS.reset(); kdH.reset(); kwS.reset(); kwH.reset();
            aD = aW = 0.0; aN = 0; pkD = -120.0; avD = avW = 0.0; tdInit = false; corrT = corrS = 1.0;
            fg.reset();
            histHead = 0; histF0.fill (0.0f); histLevel.fill (-120.0f); histPitch.fill (0.0f); histCls.fill (0);
        }

        // what is heard now: the frame at the output's analysis time
        void pushHist()
        {
            const Tracker& t = eng->tracker();
            const int64_t f = (int64_t) std::lround (liveMap ((double) (now - aeLat)) / t.Ha);
            lastF = f >= 0 && f < t.frames() ? t.frame (f) : Tracker::Frame{};
            histF0[(size_t) histHead] = lastF.cls == fcVoiced ? lastF.f0Final : 0.0f;
            histLevel[(size_t) histHead] = lastF.levelDb;
            histPitch[(size_t) histHead] = (float) eng->lastPitchSt();
            histCls[(size_t) histHead] = lastF.cls;
            histHead = (histHead + 1) % kHist;
        }

        void startPlay (int slot)
        {
            if (slot < 0 || slot >= SLOTS || mMeta.size() < (size_t) SLOTS * 3 || mMeta[(size_t) slot * 3] < 64.0f) return;
            playSlot = slot; playPos = 0; playing = true;
        }

        double sr = 48000.0;
        int Jmax = 576, coreLatency = 5340, aeLat = 0, latency = 5412, histEvery = 480, hopM = 512;
        int nch = 2, nProc = 2, procCh[MaxCh] { 0, 1, 2, 3, 4, 5, 6, 7 };
        sk::Layout lay;
        int mode = kModeTakes, liveTake = 0;
        bool neutral = true;
        float last[kNumParams], cur[kNumParams];
        sk::OutMode outMode = sk::OutMode::stereo;

        std::shared_ptr<Engine> eng = std::make_shared<Engine>();   // shared so a test can copy a Dsp cheaply
        std::shared_ptr<Shifter> sh;
        Wobble jit; double jitterAmt = 0.0;
        std::vector<double> ring[MaxCh];
        int ringSize = 0, rMask = 0;
        int64_t now = 0;
        double xf = 0.0, xfStep = 0.001, gS = 1.0, gT = 1.0, gStep = 0.99, outLvl = 0.0;
        Tracker::Frame lastF;
        Kbq kdS, kdH, kwS, kwH;
        FloorGuard fg;
        double aD = 0, aW = 0, pkD = -120, avD = 0, avW = 0, corrT = 1.0, corrS = 1.0, corrStep = 1e-4; int aN = 0; bool tdInit = false, matchOn = true;
        std::array<float, kHist> histF0 {}, histLevel {}, histPitch {};
        std::array<uint8_t, kHist> histCls {};
        int histHead = 0;
        mutable uint32_t serial = 0;

        sk::Limiter limiter;
        sk::Capture capture;
        bool captureAllowed = true, playing = false;
        int playPos = 0, playSlot = 0, memVersion = 0, cap = 0;
        std::vector<float> mAudio, mMeta;
    };

    //==========================================================================
    // Offline renders (render thread; they allocate).

    struct Take
    {
        std::vector<float> audio;   // mono
        TakeInfo info;
    };

    // One take (take 0 = the character itself, 1..16 = a take) of a line of any channel count
    // (channels x samples; LFE (index 3 of 6 / 8) is copied, time-scaled). Output: same channel count,
    // length = input length / rate. rep: the line's report (analyseLine of the channel mean); null = made here.
    inline bool renderTake (const float* params, int take, const std::vector<std::vector<float>>& in, double sampleRate,
                            std::vector<std::vector<float>>& out, TakeInfo* info = nullptr, const LineReport* rep = nullptr,
                            const std::atomic<bool>* cancel = nullptr)
    {
        const int nc = (int) in.size();
        if (nc < 1 || nc > MaxCh || in[0].size() < 64 || sampleRate < 8000.0) return false;
        const int n = (int) in[0].size();
        for (auto& c : in) if ((int) c.size() != n) return false;
        const TakeSettings s = takeSettings (params, take);
        const int H = frameSizeFor (sampleRate) / 4;          // the report's hop: the time map is built on it
        const int Jmax = (int) std::lround (kJitterMaxSeconds * sampleRate);
        const bool surround = nc >= 6;
        int procCh[MaxCh], nProc = 0;
        for (int c = 0; c < nc; ++c) if (! (surround && c == 3)) procCh[nProc++] = c;

        // detector: the centre for 5.1 / 7.1, else the mean
        std::vector<float> det ((size_t) n);
        for (int i = 0; i < n; ++i)
        {
            double d = 0;
            if (surround) d = in[2][(size_t) i];
            else { for (int q = 0; q < nProc; ++q) d += in[(size_t) procCh[q]][(size_t) i]; d /= nProc; }
            det[(size_t) i] = (float) d;
        }
        LineReport own;
        if (rep == nullptr || ! rep->ok || std::abs (rep->sr - sampleRate) > 0.5 || rep->nFrames != n / H + 1)
        {
            analyseLine (det.data(), n, sampleRate, own);
            rep = &own;
        }
        if (cancel != nullptr && cancel->load()) return false;

        // the time map: vowels (and pauses) stretch, S / T / breaths keep about their length
        const bool timeChange = s.rate != 1.0f;
        const double sTot = 1.0 / s.rate;
        const int L = timeChange ? std::max (64, (int) std::lround (n * sTot)) : n;
        double sv = sTot, su = sTot;
        if (timeChange)
        {
            int nu = 0, nv = 0;
            for (int f = 0; f < rep->nFrames; ++f) (rep->cls[(size_t) f] == fcUnvoiced ? nu : nv)++;
            if (nv > 0)
            {
                su = 1.0 + 0.3 * (sTot - 1.0);
                sv = ((nu + nv) * sTot - nu * su) / nv;
                if (sv < 0.45 || sv > 2.2) { sv = std::clamp (sv, 0.45, 2.2); su = nu > 0 ? ((nu + nv) * sTot - nv * sv) / nu : su; }
            }
        }
        auto clsAt = [&] (double c) -> uint8_t
        {
            const int f = std::clamp ((int) std::lround (c / H), 0, rep->nFrames - 1);
            return rep->cls[(size_t) f];
        };
        const int m0 = -8;
        const int mEnd = (L - 1) / H + 9;
        std::vector<double> path ((size_t) (mEnd - m0 + 1));
        if (! timeChange) for (int m = m0; m <= mEnd; ++m) path[(size_t) (m - m0)] = (double) m * H;
        else
        {
            // advance per output hop = H / stretch (smoothed); scaled until the line ends exactly at L
            double kappa = 1.0;
            for (int it = 0; it < 8; ++it)
            {
                double c = 0.0, adv = H / sv * kappa;
                for (int m = 0; m <= mEnd; ++m)
                {
                    path[(size_t) (m - m0)] = c;
                    const double want = H / (clsAt (c) == fcUnvoiced ? su : sv) * kappa;
                    adv += (want - adv) * 0.5;
                    c += adv;
                }
                const double mL = (double) L / H;
                const int ma = std::min (mEnd - 1, (int) mL);
                const double cl = path[(size_t) (ma - m0)] + (path[(size_t) (ma + 1 - m0)] - path[(size_t) (ma - m0)]) * (mL - ma);
                if (cl <= 1.0) break;
                kappa *= (double) n / cl;
            }
            for (int m = m0; m < 0; ++m) path[(size_t) (m - m0)] = (double) m * H * (path[(size_t) (1 - m0)] / H);
        }
        Wobble jit; seedJitter (jit, s.seed);
        const double jAmt = s.jitter / 100.0 * Jmax;
        auto amap = [&] (double t) -> double
        {
            const double mf = t / H;
            const int ma = std::clamp ((int) std::floor (mf), m0, mEnd - 1);
            const double p = path[(size_t) (ma - m0)] + (path[(size_t) (ma + 1 - m0)] - path[(size_t) (ma - m0)]) * (mf - ma);
            return p + (jAmt > 0.0 ? jAmt * jit.at (t / sampleRate) : 0.0);
        };

        auto eng = std::make_unique<Engine>();
        const int pad = (int) std::lround (0.25 * sampleRate);
        eng->prepare (sampleRate, n + pad + 4096);
        eng->setExternalShift (true);
        Shifter sh; sh.prepare (sampleRate); sh.setChannels (nProc);
        const int aeLat = sh.latency();
        eng->setChannels (nProc);
        eng->setTake (s);
        eng->reset();
        eng->setFixedRef (rep->medianF0);
        const float* ptrs[MaxCh];
        for (int q = 0; q < nProc; ++q) ptrs[q] = in[(size_t) procCh[q]].data();
        eng->useArrays (ptrs, n);
        for (int i = 0; i < n + pad; ++i) eng->pushDetector (i < n ? (double) det[(size_t) i] : 0.0);
        if (cancel != nullptr && cancel->load()) return false;

        std::vector<std::vector<double>> acc ((size_t) nc, std::vector<double> ((size_t) L, 0.0));
        std::vector<float> refP ((size_t) L);
        // the grains at the voice's own pitch run aeLat samples ahead of the shifter's output (its latency)
        for (int t = 0; t < L + aeLat; ++t)
        {
            if (cancel != nullptr && (t & 16383) == 0 && cancel->load()) return false;
            eng->synth ((double) t + eng->lookAhead(), amap);
            double g[MaxCh] {}, sg[MaxCh] {};
            for (int q = 0; q < nProc; ++q) g[q] = eng->take (q, t);
            eng->advanceFloor (t);
            if ((t & (Engine::kShHop - 1)) == 0) { double st, w; eng->shiftFor (t, aeLat, st, w); sh.setShift (st, w, eng->formantRatio()); }
            sh.process (g, sg, nProc);
            const int j = t - aeLat;
            if (j < 0 || j >= L) continue;
            for (int q = 0; q < nProc; ++q) acc[(size_t) procCh[q]][(size_t) j] = sg[q];
            const int64_t ai = (int64_t) std::lround (amap ((double) j));
            double pr = 0.0;
            if (ai >= 0 && ai < n) for (int q = 0; q < nProc; ++q) { const double v = in[(size_t) procCh[q]][(size_t) ai]; pr += v * v; }
            refP[(size_t) j] = (float) pr;
            if (surround) acc[3][(size_t) j] = ai >= 0 && ai < n ? (double) in[3][(size_t) ai] : 0.0;   // LFE: follows the map, untouched
        }

        // loudness: the take's speech loudness = the line's (integrated, on the detector channel)
        auto detOf = [&] (const std::vector<std::vector<double>>& a, int len) -> std::vector<float>
        {
            std::vector<float> d ((size_t) len);
            for (int i = 0; i < len; ++i)
            {
                double v = 0;
                if (surround) v = a[2][(size_t) i];
                else { for (int q = 0; q < nProc; ++q) v += a[(size_t) procCh[q]][(size_t) i]; v /= nProc; }
                d[(size_t) i] = (float) v;
            }
            return d;
        };
        const double inL = integratedLufs (det.data(), n, sampleRate);
        double gMatch = 1.0, outLraw = -100.0;
        {
            const auto d = detOf (acc, L);
            outLraw = integratedLufs (d.data(), L, sampleRate);
            if (s.match && inL > -90.0 && outLraw > -90.0) gMatch = std::pow (10.0, std::clamp (inL - outLraw, -12.0, 12.0) / 20.0);
        }
        // the floor guard (after the match, before the user's Output gain)
        {
            FloorGuard fg; fg.prepare (sampleRate);
            for (int t = 0; t < L; ++t)
            {
                double po = 0.0;
                for (int q = 0; q < nProc; ++q) { const double v = acc[(size_t) procCh[q]][(size_t) t] * gMatch; po += v * v; }
                const double gg = fg.run ((double) refP[(size_t) t], po) * gMatch;
                for (int q = 0; q < nProc; ++q) acc[(size_t) procCh[q]][(size_t) t] *= gg;
            }
        }
        const double g = s.outputDb == 0.0f ? 1.0 : sk::dbToLin ((double) s.outputDb);

        // output gain, then the limiter (its delay removed)
        sk::Limiter lim; lim.prepare (sampleRate, 1.5); lim.setCeiling (sk::dbToLin ((double) s.ceilingDb));
        const int ld = lim.latency();
        out.assign ((size_t) nc, std::vector<float> ((size_t) L, 0.0f));
        double io[MaxCh], minG = 1.0, pk = 0.0;
        for (int i = 0; i < L + ld; ++i)
        {
            for (int c = 0; c < nc; ++c) io[c] = i < L ? acc[(size_t) c][(size_t) i] * g : 0.0;
            lim.process (io, nc);
            minG = std::min (minG, lim.gainReduction());
            if (i >= ld) for (int c = 0; c < nc; ++c) { out[(size_t) c][(size_t) (i - ld)] = (float) io[c]; pk = std::max (pk, std::abs (io[c])); }
        }
        if (info != nullptr)
        {
            TakeInfo& t = *info;
            t.s = s; t.seconds = L / sampleRate;
            t.inLufs = (float) inL;
            std::vector<float> d ((size_t) L);
            for (int i = 0; i < L; ++i)
            {
                double v = 0;
                if (surround) v = out[2][(size_t) i];
                else { for (int q = 0; q < nProc; ++q) v += out[(size_t) procCh[q]][(size_t) i]; v /= nProc; }
                d[(size_t) i] = (float) v;
            }
            t.outLufs = (float) integratedLufs (d.data(), L, sampleRate);
            t.peakDb = (float) (20.0 * std::log10 (pk + 1e-12));
            t.limitDb = (float) (20.0 * std::log10 (std::max (1e-6, minG)));
            t.matchDb = (float) (20.0 * std::log10 (gMatch));
            for (int b = 0; b < 64; ++b)
            {
                const int s0 = (int) ((int64_t) L * b / 64), s1 = std::max (s0 + 1, (int) ((int64_t) L * (b + 1) / 64));
                float m = 0.0f; for (int k = s0; k < s1 && k < L; ++k) m = std::max (m, std::abs (d[(size_t) k]));
                t.peaks[(size_t) b] = std::min (1.0f, m);
            }
            t.ok = true;
        }
        return true;
    }

    // The whole set: takes 1..Takes of a mono line, plus the line's report (rep may be null).
    inline bool renderTakes (const float* params, const float* src, int n, double sampleRate, std::vector<Take>& takes,
                             LineReport* repOut = nullptr, const std::atomic<bool>* cancel = nullptr)
    {
        takes.clear();
        if (src == nullptr || n < 64) return false;
        std::vector<std::vector<float>> in (1, std::vector<float> (src, src + n));
        LineReport rep;
        if (! analyseLine (src, n, sampleRate, rep)) return false;
        const int nT = std::clamp ((int) std::lround (params[pTakes]), 1, kMaxTakes);
        takes.resize ((size_t) nT);
        for (int i = 0; i < nT; ++i)
        {
            std::vector<std::vector<float>> out;
            if (! renderTake (params, i + 1, in, sampleRate, out, &takes[(size_t) i].info, &rep, cancel)) { takes.clear(); return false; }
            takes[(size_t) i].audio = std::move (out[0]);
        }
        if (repOut != nullptr) *repOut = std::move (rep);
        return true;
    }
}
