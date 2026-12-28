#pragma once

// Aether engine: a live, formant-aware pitch shifter (plain C++, no JUCE).
//
// Three modes (Params::mode):
//  0 Spectral (the default; Laroche-Dolson peak shifting, extended with ideas from Signalsmith Stretch)
//  * STFT, Hann analysis and synthesis, 4x overlap (8x at Ultra). Latency = one frame. The frame is
//    analysed zero-phase (rotated by N/2), so a partial's main lobe has one phase across its bins.
//  * Spectral peaks are found in the mid spectrum (L + R, or L - R when the channels are out of phase)
//    when Stereo Link is on, else per channel; a peak is a window sidelobe only if a peak more than
//    two bins away is 28 dB louder, so weak harmonics next to loud ones are kept.
//  * Each peak's true frequency comes from the phase advance between frames. The peak and its region
//    of influence move by the exact (fractional) number of bins to the shifted frequency: every output
//    bin reads the input at its fractional position (6-point interpolation, with the level loss of the
//    interpolator undone), so there is no hop-rate wobble from rounding. The region is rotated by the
//    phase the peak must have there (its previous output phase plus hop * shifted frequency). Regions
//    that land on each other add.
//  * The same rotation is applied to L and R, so inter-channel phase differences survive.
//  * Transients: when spectral flux jumps, peak phases are reset to the input's own and every region is
//    turned by the phase slope that keeps the hit at its own time (the hit's delay is measured from the
//    phase slope across bins), so a hit stays sharp although each region moves by a different amount.
//  * Body (opt-in): between the partials (outside two bins round each shifted peak) the input's noise
//    floor read at the stretched position (bin / ratio), energy matched, with a neutral phase, so breath
//    and noise follow the shift and fill the gaps that pitching up leaves.
//  * Tonality Limit: above a corner frequency the spectrum passes 1:1 (cymbals, air, sibilance).
//  * Formants: a true-envelope (iterated cepstral) envelope of the input; the shifted spectrum gets the
//    gain that puts the formants where Formant Lock / Formant says. Formant Tracking (opt-in) sets the
//    envelope's detail from the voice's pitch (so it cannot follow single harmonics of a high voice) and
//    allows +-30 dB of smoothed formant gain (+-20 dB, unsmoothed, without it).
//  * Low Detail (opt-in): a second STFT twice as long handles the partials below 1 kHz (each partial is
//    shifted by one of the two, by its input frequency); latency doubles.
//  * Attack (1.6.0, off unless Params::attack > 0): a time-domain onset detector watches the input (a fast
//    against a slow envelope, full band and above 1.5 kHz). The engine's latency is its look-ahead: the
//    detector sees a hit one frame before the output reaches it, so the unshifted input is crossfaded in from
//    about 2 ms before the hit for about 5 ms and out again over 8 ms (the shifted body takes over). The
//    spectral transient handling stays as it was; this sits on top of it. Spectral and Voice only.
//  1 Voice: as Spectral, but while a pitch tracker (YIN on the low-passed mid, with a confidence gate and
//    octave-error protection) hears one voiced note, the regions are the harmonics n f0 +- f0 / 2 and
//    each moves to exactly n f0 ratio with its own continuous phase (harmonics stay locked). Unvoiced,
//    polyphonic or very low notes fall back to Spectral, frame by frame.
//    1.24.0, Params::natural (off by default: Masquerade and Aether's old sessions keep the Voice above): the pitch
//    moves and the throat stays. The harmonics are fitted and laid again at the new pitch, their levels read off the
//    original harmonics' own curve and their phases tied to one running phase (so a pulse stays a pulse); breath stays
//    where it was; a consonant beside a voiced sound passes above 2.5 kHz. What is not one voice is shifted as in
//    Spectral with the formants kept. Low Detail and Body do not apply (Params::lowDetail is ignored).
//  2 PSOLA: time-domain pitch-synchronous overlap-add for one voice. Grains two periods long (Hann) are
//    cut at pitch marks one tracked period apart and laid down period / ratio apart; formants stay where
//    they were by nature (Keep Formants off resamples the grains so they follow the pitch). Where no
//    voice is found (noise, effects, a drum, an instrument out of range) the marks come at a fixed
//    period (about 9 ms) and the same grains are laid down, so it shifts anything (1.7.0). Latency 2.5 longest periods (75 Hz): 33 ms at any rate. Tonality Limit,
//    Stereo Link, Quality, Body, Weight and Punch do not apply.
// Two real channels are transformed with one complex FFT. No allocation after prepare().
// Dry/wet is time aligned (the dry path has the same latency), and while nothing is shifted the output
// is the input delayed, bit for bit.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace aether
{
    struct Params
    {
        float semitones = 0.0f;     // -24..24
        float cents = 0.0f;         // -100..100
        float formant = 0.0f;       // -12..12 semitones
        bool formantLock = false;   // keep the original formants (else they follow the pitch, like a tape)
        float tonalityHz = 8000.0f; // above this the spectrum is left alone
        float transient = 0.7f;     // 0..1
        float weight = 0.0f;        // 0..1: low end added back when pitching down
        float punch = 0.0f;         // 0..1: extra low-end punch on hits when pitching down
        bool link = true;           // keep the stereo image
        float mix = 1.0f;           // 0..1
        int quality = 1;            // 0 Live, 1 Balanced, 2 Ultra
        // 1.2.0
        int mode = 0;               // 0 Spectral, 1 Voice (harmonic-locked), 2 PSOLA (pitch-synchronous grains)
        float body = 0.0f;          // 0..1: breath and noise between the partials follow the shift (Spectral, Voice)
        bool formantTrack = false;  // the formant envelope's detail follows the voice's pitch; +-30 dB of formant gain
        bool lowDetail = false;     // a second STFT twice as long below 1 kHz (Spectral, Voice); latency doubles
        bool natural = false;       // 1.24.0, Voice only: the harmonics laid again at the new pitch, the throat kept (see the top)
        float attack = 0.0f;        // 0..1: the unshifted attack of a hit is let through (Spectral, Voice); 0 = off
    };

    namespace detail
    {
        struct Cx { float re = 0.0f, im = 0.0f; };
        static constexpr float kPi = 3.14159265358979f;
        inline float wrap (float x) { return x - 2.0f * kPi * std::floor ((x + kPi) / (2.0f * kPi)); }

        // radix-2 complex FFT; buffers sized once (allocate), tables filled per size (init, no allocation)
        class Fft
        {
        public:
            void allocate (int maxN) { tw.assign ((size_t) maxN / 2, Cx()); rev.assign ((size_t) maxN, 0); }
            void init (int n)
            {
                N = n;
                for (int i = 0; i < N / 2; ++i) { const float a = -2.0f * kPi * (float) i / (float) N; tw[(size_t) i] = { std::cos (a), std::sin (a) }; }
                int lg = 0; while ((1 << lg) < N) ++lg;
                for (int i = 0; i < N; ++i) { int r = 0; for (int b = 0; b < lg; ++b) if (i & (1 << b)) r |= 1 << (lg - 1 - b); rev[(size_t) i] = r; }
            }
            // in place (inverse = conjugate trick, unscaled)
            void run (Cx* d, bool inverse) const
            {
                if (inverse) for (int i = 0; i < N; ++i) d[i].im = -d[i].im;
                for (int i = 0; i < N; ++i) { const int j = rev[(size_t) i]; if (j > i) std::swap (d[i], d[j]); }
                for (int len = 2; len <= N; len <<= 1)
                {
                    const int half = len >> 1, step = N / len;
                    for (int i = 0; i < N; i += len)
                        for (int j = 0, t = 0; j < half; ++j, t += step)
                        {
                            const Cx w = tw[(size_t) t];
                            Cx& u = d[i + j]; Cx& v = d[i + j + half];
                            const float vr = v.re * w.re - v.im * w.im, vi = v.re * w.im + v.im * w.re;
                            v.re = u.re - vr; v.im = u.im - vi;
                            u.re += vr; u.im += vi;
                        }
                }
                if (inverse) for (int i = 0; i < N; ++i) d[i].im = -d[i].im;
            }
            int N = 0;
        private:
            std::vector<Cx> tw;
            std::vector<int> rev;
        };

        // Pitch tracker for one voice: YIN (cumulative mean normalised difference) on the mid signal,
        // low-passed at 1.1 kHz and decimated to about 8 kHz, refined at the full rate. Every 16 decimated
        // samples it writes an estimate for the time lag() samples back (the middle of what it looked at).
        // Confidence gate: voiced when the normalised dip is below 0.25 (0.38 while the note goes on: hysteresis)
        // and the level is above -66 dBFS; a dropout of up to three estimates (6 ms) keeps the last period.
        // Continuity: a candidate that jumps away from the last voiced period (an octave, or anything over 7 %)
        // is taken only when the dip at the old period is clearly worse. at() takes the median of three
        // neighbouring estimates (one stray estimate cannot move the pitch) and interpolates in the log domain.
        class Tracker
        {
        public:
            static constexpr double kFmin = 75.0, kFmax = 1000.0;

            void prepare (double sampleRate)
            {
                sr = sampleRate;
                dec = std::max (1, (int) (sr / 8000.0));
                const double srd = sr / dec;
                pMax = (int) std::ceil (sr / kFmin);
                tauMaxD = (int) std::ceil (srd / kFmin) + 2;
                tauMinD = std::max (2, (int) std::floor (srd / kFmax));
                winD = tauMaxD;
                hopIn = dec * 16;
                int fr = 1; while (fr < 4 * pMax + 4 * dec + 64) fr <<= 1;
                fring.assign ((size_t) fr, 0.0f);
                dring.assign (1024, 0.0f);
                while ((int) dring.size() < 2 * (winD + tauMaxD) + 8) dring.assign (dring.size() * 2, 0.0f);
                d.assign ((size_t) tauMaxD + 2, 0.0f); dn = d;
                fine.assign ((size_t) (4 * dec + 8), 0.0f);
                hist.assign (kHist, Est());
                // two second-order Butterworth low-passes at 1.1 kHz
                const double w = 2.0 * 3.14159265358979 * 1100.0 / sr, cw = std::cos (w), al = std::sin (w) / (2.0 * 0.70710678);
                const double a0 = 1.0 + al;
                b0 = (float) ((1.0 - cw) * 0.5 / a0); b1 = (float) ((1.0 - cw) / a0); b2 = b0;
                a1 = (float) (-2.0 * cw / a0); a2 = (float) ((1.0 - al) / a0);
                reset();
            }

            void reset()
            {
                std::fill (fring.begin(), fring.end(), 0.0f);
                std::fill (dring.begin(), dring.end(), 0.0f);
                std::fill (hist.begin(), hist.end(), Est());
                for (auto& s : st) s[0] = s[1] = 0.0f;
                nd = 0; dcount = 0; hcount = 0; nHist = 0; prevTau = 0.0f; lastPeriod = 0.0f; hold = 0;
            }

            int lag() const { return pMax; }
            float lowpassed (int64_t t) const { return fring[(size_t) t & (fring.size() - 1)]; }   // the last 4 longest periods
            int maxPeriod() const { return pMax; }

            inline void push (float x, int64_t t)
            {
                float y = x;
                for (auto& s : st) { const float o = b0 * y + s[0]; s[0] = b1 * y - a1 * o + s[1]; s[1] = b2 * y - a2 * o; y = o; }
                if (! std::isfinite (y)) { for (auto& s : st) s[0] = s[1] = 0.0f; y = 0.0f; }
                fring[(size_t) t & (fring.size() - 1)] = y;
                if (++dcount >= dec) { dcount = 0; dring[(size_t) (nd & (int64_t) (dring.size() - 1))] = y; ++nd; }
                if (++hcount >= hopIn) { hcount = 0; analyse (t); }
            }

            // the estimate at time t (in input samples): period (input samples) and whether it is voiced
            void at (double t, float& period, bool& voiced) const
            {
                period = 0.0f; voiced = false;
                if (nHist == 0) return;
                const Est& L = hist[(size_t) ((nHist - 1) % kHist)];
                double back = ((double) L.t - t) / (double) hopIn;
                const int64_t maxBack = std::min<int64_t> (nHist - 1, kHist - 1);
                if (back <= 0.0) { period = steady (0, maxBack); voiced = L.voiced; return; }
                if (back >= (double) maxBack) back = (double) maxBack;
                const int64_t i0 = (int64_t) std::floor (back);
                const float f = (float) (back - (double) i0);
                const int64_t i1 = std::min (i0 + 1, maxBack);
                const Est& A = hist[(size_t) ((nHist - 1 - i0) % kHist)];
                const Est& B = hist[(size_t) ((nHist - 1 - i1) % kHist)];
                if (A.voiced && B.voiced)
                {
                    voiced = true;
                    const float pa = steady (i0, maxBack), pb = steady (i1, maxBack);
                    period = pa > 0.0f && pb > 0.0f ? pa * std::pow (pb / pa, f) : pa + f * (pb - pa);
                }
                else { const Est& n = f < 0.5f ? A : B; voiced = n.voiced; period = n.voiced ? steady (f < 0.5f ? i0 : i1, maxBack) : n.period; }
            }

        private:
            struct Est { int64_t t = 0; float period = 0.0f; bool voiced = false; };
            static constexpr int kHist = 256;

            // the period of the estimate j back from the newest, as the median of it and its two neighbours
            // while all three are voiced (a single stray estimate, such as an octave flip, is dropped)
            float steady (int64_t j, int64_t maxBack) const
            {
                const Est& c = hist[(size_t) ((nHist - 1 - j) % kHist)];
                if (! c.voiced || j < 1 || j + 1 > maxBack) return c.period;
                const Est& a = hist[(size_t) ((nHist - j) % kHist)];
                const Est& b = hist[(size_t) ((nHist - 2 - j) % kHist)];
                if (! a.voiced || ! b.voiced) return c.period;
                return std::max (std::min (a.period, b.period), std::min (std::max (a.period, b.period), c.period));
            }

            float dsample (int64_t i) const { return dring[(size_t) (i & (int64_t) (dring.size() - 1))]; }

            float localMin (int lo, int hi) const
            {
                lo = std::max (lo, tauMinD); hi = std::min (hi, tauMaxD - 1);
                int b = lo; for (int t = lo; t <= hi; ++t) if (dn[(size_t) t] < dn[(size_t) b]) b = t;
                return (float) b;
            }

            void analyse (int64_t t)
            {
                Est e; e.t = t - pMax;
                const int64_t base = nd - (int64_t) (winD + tauMaxD);
                if (base < 0) { record (e); return; }
                double energy = 0.0;
                for (int j = 0; j < winD + tauMaxD; ++j) { const float v = dsample (base + j); energy += (double) v * v; }
                if (energy / (double) (winD + tauMaxD) < 2.5e-7) { prevTau = 0.0f; hold = 0; record (e); return; }
                for (int tau = 1; tau <= tauMaxD; ++tau)
                {
                    float s = 0.0f;
                    for (int j = 0; j < winD; ++j) { const float df = dsample (base + j) - dsample (base + j + tau); s += df * df; }
                    d[(size_t) tau] = s;
                }
                dn[0] = 1.0f;
                double run = 0.0;
                for (int tau = 1; tau <= tauMaxD; ++tau) { run += d[(size_t) tau]; dn[(size_t) tau] = run > 0.0 ? (float) (d[(size_t) tau] * tau / run) : 1.0f; }
                int best = -1;
                for (int tau = tauMinD; tau < tauMaxD; ++tau)
                    if (dn[(size_t) tau] < 0.15f) { while (tau + 1 < tauMaxD && dn[(size_t) tau + 1] < dn[(size_t) tau]) ++tau; best = tau; break; }
                if (best < 0)
                {
                    best = (int) localMin (tauMinD, tauMaxD - 1);
                    // no clear dip: the deepest one is often the octave below (a lag of two periods looks as good, or
                    // better once the pitch moves), so the dip at half that lag wins when it is nearly as deep
                    const int h = (int) localMin ((int) (best * 0.47f), (int) (best * 0.53f + 1.0f));
                    if (best / 2 >= tauMinD && h >= tauMinD && dn[(size_t) h] < dn[(size_t) best] + 0.08f && dn[(size_t) h] < 0.3f) best = h;
                }
                else
                {
                    // a clear dip at tau, but one at a multiple that is much deeper means tau was the second harmonic of a
                    // weak fundamental (the period is the multiple)
                    int pick = best;
                    for (int m = 2; m <= 4 && best * m < tauMaxD - 1; ++m)
                    {
                        const int c = (int) localMin ((int) (best * m * 0.97f), (int) (best * m * 1.03f + 1.0f));
                        if (dn[(size_t) best] > 0.03f && dn[(size_t) c] < 0.5f * dn[(size_t) best] - 0.01f && dn[(size_t) c] < dn[(size_t) pick]) pick = c;
                    }
                    best = pick;
                }
                // continuity against the last voiced estimate: a candidate more than 7 % away from it (an octave error is
                // the usual one) is taken only when the dip near the old period is clearly worse
                if (prevTau > 0.0f && std::fabs ((float) best - prevTau) > 0.07f * prevTau)
                {
                    const int c = (int) localMin ((int) (prevTau * 0.93f), (int) (prevTau * 1.07f + 1.0f));
                    if (dn[(size_t) c] < dn[(size_t) best] + 0.12f && dn[(size_t) c] < 0.3f) best = c;
                }
                // hysteresis: a note that goes on stays voiced to a dip of 0.38 (a note starts below 0.25); a dropout
                // of up to three estimates (6 ms) keeps the last period, so a breath or a rough edge does not cut it
                const float dmin = dn[(size_t) best];
                const bool goes = prevTau > 0.0f && std::fabs ((float) best - prevTau) <= 0.07f * prevTau;
                if (dmin > (goes ? 0.38f : 0.25f))
                {
                    if (prevTau > 0.0f && lastPeriod > 0.0f && hold < 3 && dmin < 0.55f) { ++hold; e.period = lastPeriod; e.voiced = true; record (e); return; }
                    prevTau = 0.0f; hold = 0; record (e); return;
                }
                hold = 0;
                // parabolic refinement on the decimated curve, then on the full-rate difference function
                float tauD = (float) best;
                if (best > 1 && best < tauMaxD)
                {
                    const float y0 = dn[(size_t) best - 1], y1 = dn[(size_t) best], y2 = dn[(size_t) best + 1], den = y0 - 2.0f * y1 + y2;
                    if (den > 1.0e-9f) tauD += std::clamp (0.5f * (y0 - y2) / den, -0.5f, 0.5f);
                }
                const float tf = tauD * (float) dec;
                const int wf = std::clamp ((int) (2.0f * tf), 64, pMax);
                const int lo = std::max (2, (int) std::floor (tf) - dec - 1), hi = std::min (2 * pMax, (int) std::ceil (tf) + dec + 1);
                const size_t fm = fring.size() - 1;
                const int nv = std::min (hi - lo + 1, (int) fine.size());
                int bt = 0;
                for (int q = 0; q < nv; ++q)
                {
                    const int tau = lo + q;
                    float s = 0.0f;
                    for (int j = 0; j < wf; ++j) { const float df = fring[(size_t) (t - j) & fm] - fring[(size_t) (t - j - tau) & fm]; s += df * df; }
                    fine[(size_t) q] = s;
                    if (s < fine[(size_t) bt]) bt = q;
                }
                float period = tf;
                if (bt > 0 && bt < nv - 1)
                {
                    const float y0 = fine[(size_t) bt - 1], y1 = fine[(size_t) bt], y2 = fine[(size_t) bt + 1], den = y0 - 2.0f * y1 + y2;
                    period = (float) (lo + bt) + (den > 1.0e-12f ? std::clamp (0.5f * (y0 - y2) / den, -0.5f, 0.5f) : 0.0f);
                }
                if (std::fabs (period - tf) > (float) dec * 1.5f) period = tf;
                e.period = period; e.voiced = true;
                prevTau = tauD; lastPeriod = period;
                record (e);
            }

            void record (const Est& e) { hist[(size_t) (nHist % kHist)] = e; ++nHist; }

            double sr = 48000.0;
            int dec = 6, pMax = 640, tauMaxD = 108, tauMinD = 8, winD = 108, hopIn = 96;
            float b0 = 0, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
            float st[2][2] {};
            std::vector<float> fring, dring, d, dn, fine;
            std::vector<Est> hist;
            int64_t nd = 0, nHist = 0;
            int dcount = 0, hcount = 0;
            float prevTau = 0.0f, lastPeriod = 0.0f;
            int hold = 0;
        };
    }

    class Engine
    {
    public:
        static constexpr int kMaxN = 16384;   // the longest frame (Ultra with Low Detail at 96 kHz) and the most latency
        static constexpr float kCrossHz = 1000.0f;   // Low Detail: partials below this go to the long STFT

        void prepare (double sampleRate)
        {
            sr = sampleRate > 8000.0 ? sampleRate : 48000.0;
            if (ring[0].empty())
            {
                for (auto& r : ring) r.assign ((size_t) kRing, 0.0f);
                for (auto& r : pacc) r.assign ((size_t) kRing, 0.0f);
                gate.assign ((size_t) kRing, 0.0f);
                for (auto& c : core) c.allocate (this, kMaxN);
                cep.assign ((size_t) kMaxN, Cx());
                cepT.assign ((size_t) kMaxN / 2 + 2, 0.0f);
                marks.assign (kMarks, Mark());
                buildScallop();
            }
            trk.prepare (sr);
            configure();
            reset();
        }

        void reset()
        {
            for (auto& r : ring) std::fill (r.begin(), r.end(), 0.0f);
            for (auto& r : pacc) std::fill (r.begin(), r.end(), 0.0f);
            std::fill (gate.begin(), gate.end(), 0.0f);
            on = Onset(); lpW[0] = lpW[1] = lpD[0] = lpD[1] = 0.0f;
            lrCorr = lrEnergy = 0.0f; midSign = 1.0f;
            for (auto& c : core) c.reset();
            trk.reset();
            wp = 0; shiftUntil = 0; psCounter = 0;
            ratioSm = formantSm = 1.0f; mixSm = cur.mix;
            nMarks = 0; markScan = 0;
            markNext = 0.0; synNext = 0.0; chainOn = false;
        }

        void set (const Params& p)
        {
            const int q = std::clamp (p.quality, 0, 2), md = std::clamp (p.mode, 0, 2);
            const bool low = p.lowDetail && ! (md == 1 && p.natural);
            const bool restructure = q != cur.quality || low != cur.lowDetail || (md == 2) != (cur.mode == 2);
            const bool trackWas = tracking();
            cur = p; cur.quality = q; cur.mode = md; cur.lowDetail = low;
            cur.semitones = std::clamp (cur.semitones, -24.0f, 24.0f);
            cur.cents = std::clamp (cur.cents, -100.0f, 100.0f);
            cur.formant = std::clamp (cur.formant, -12.0f, 12.0f);
            cur.mix = std::clamp (cur.mix, 0.0f, 1.0f);
            cur.body = std::clamp (cur.body, 0.0f, 1.0f);
            cur.attack = std::clamp (cur.attack, 0.0f, 1.0f);
            // 1.7.0: above 70 % the crossover below which the low end stays shifted comes down from 250 Hz to 80 Hz (the whole attack)
            cHcross = 1.0f - std::exp (-2.0f * kPi * (250.0f - 170.0f * std::clamp ((cur.attack - 0.7f) / 0.3f, 0.0f, 1.0f)) / (float) sr);
            ratioT = std::pow (2.0f, (cur.semitones + cur.cents * 0.01f) / 12.0f);
            formantT = std::pow (2.0f, cur.formant / 12.0f);
            if (restructure) { configure(); reset(); }
            else if (tracking() && ! trackWas) trk.reset();
        }

        int latency() const { return L; }

        inline void process (float inL, float inR, float& outL, float& outR)
        {
            if (! std::isfinite (inL)) inL = 0.0f;
            if (! std::isfinite (inR)) inR = 0.0f;
            const size_t m = (size_t) kRing - 1;
            ring[0][wp & m] = inL; ring[1][wp & m] = inR;
            if (tracking())
            {
                // the pitch is read from L + R, or L - R while the channels are mostly out of phase (the mid would cancel)
                lrCorr += (inL * inR - lrCorr) * 0.0008f; lrEnergy += (0.5f * (inL * inL + inR * inR) - lrEnergy) * 0.0008f;
                if (lrEnergy > 1.0e-9f && lrCorr * midSign < -0.3f * lrEnergy) midSign = -midSign;
                trk.push (0.5f * (inL + midSign * inR), (int64_t) wp);
            }
            if (cur.attack > 0.0f && cur.mode != 2) detectOnset (inL, inR, (int64_t) wp);
            ++wp;
            const int64_t rpa = (int64_t) wp - 1 - (int64_t) L;   // the sample that is final now: exactly L samples late
            const size_t rp = (size_t) rpa & m;
            float wl, wr;
            if (cur.mode == 2)
            {
                if (++psCounter >= 512) { psCounter = 0; smoothStep(); }
                psola();
                wl = pacc[0][rp]; wr = pacc[1][rp];
                pacc[0][rp] = 0.0f; pacc[1][rp] = 0.0f;
            }
            else
            {
                wl = wr = 0.0f;
                for (int c = 0; c < nCores; ++c)
                {
                    Core& k = core[c];
                    if (++k.counter >= k.hop) { k.counter = 0; if (c == 0) smoothStep(); k.frame(); }
                    wl += k.acc[0][rp]; wr += k.acc[1][rp];
                    k.acc[0][rp] = 0.0f; k.acc[1][rp] = 0.0f;
                }
            }
            if (rpa >= shiftUntil) { wl = ring[0][rp]; wr = ring[1][rp]; }   // nothing shifted reaches this sample: the input, bit for bit
            mixSm += (cur.mix - mixSm) * 0.002f;
            const float dl = ring[0][rp], dr = ring[1][rp];
            const float ga = gate[rp]; gate[rp] = 0.0f;
            // (the high-pass states below follow every sample while Attack is on, so a gate never starts from stale ones)
            if (cur.attack > 0.0f && cur.mode != 2)
            {
                // a hit: above about 250 Hz the unshifted input replaces the shifted sound by the gate's amount; the low end
                // stays shifted (a thump that jumped from its own pitch to the shifted one would be heard as a seam)
                const float cH = cHcross;
                lpW[0] += cH * (wl - lpW[0]); lpW[1] += cH * (wr - lpW[1]); lpD[0] += cH * (dl - lpD[0]); lpD[1] += cH * (dr - lpD[1]);
                if (ga > 0.0f) { wl += ga * ((dl - lpD[0]) - (wl - lpW[0])); wr += ga * ((dr - lpD[1]) - (wr - lpW[1])); }
            }
            outL = dl + mixSm * (wl - dl);
            outR = dr + mixSm * (wr - dr);
        }

        // for the editor: what the engine is doing now
        float ratio() const { return ratioSm; }
        float transientAmount() const { return transientView; }
        int onsetCount() const { return on.count; }   // hits the time-domain detector has found (tests)
        // the tracked voice pitch now (Hz; 0 when unvoiced or not tracking)
        float voiceHz() const { if (! tracking()) return 0.0f; float P = 0.0f; bool v = false; trk.at (1.0e300, P, v); return v && P > 1.0f ? (float) (sr / P) : 0.0f; }
        int lifterNow() const { return core[0].lifterQ; }

    private:
        using Cx = detail::Cx;
        static constexpr float kPi = detail::kPi;
        static constexpr int kRing = kMaxN * 4;
        static constexpr int kMarks = 512;
        static constexpr int kHarm = 320;     // Voice, natural: the most harmonics that are read
        static float wrap (float x) { return detail::wrap (x); }

        bool tracking() const { return cur.mode >= 1 || cur.formantTrack; }

        // Time-domain onset detector (Attack). Two peak followers (full band, and above about 1.5 kHz) against a slow
        // average of themselves: a hit is a jump of the fast one to several times the slow one. t is the input
        // sample just written; the output reaches it one latency later, so the gate can be laid down ahead.
        struct Onset
        {
            float lpL = 0.0f, lpR = 0.0f, fB = 0.0f, sB = 0.0f, fH = 0.0f, sH = 0.0f;
            int dead = 0, count = 0;
        };

        void detectOnset (float inL, float inR, int64_t t)
        {
            const float cLp = 1.0f - std::exp (-2.0f * kPi * 1500.0f / (float) sr);
            on.lpL += cLp * (inL - on.lpL); on.lpR += cLp * (inR - on.lpR);
            const float aB = std::max (std::fabs (inL), std::fabs (inR));
            const float aH = std::max (std::fabs (inL - on.lpL), std::fabs (inR - on.lpR));
            const float dec = std::exp (-1.0f / (0.004f * (float) sr));
            const float up = 1.0f - std::exp (-1.0f / (0.040f * (float) sr)), dn = 1.0f - std::exp (-1.0f / (0.060f * (float) sr));
            on.fB = std::max (aB, on.fB * dec); on.fH = std::max (aH, on.fH * dec);
            const float k = 2.2f + 2.0f * (1.0f - cur.attack);                      // how far the jump must be: 2.8 at 70 %
            const bool hit = (on.fB > k * on.sB + 0.004f) || (on.fH > k * on.sH + 0.002f);
            on.sB += (on.fB - on.sB) * (on.fB > on.sB ? up : dn);
            on.sH += (on.fH - on.sH) * (on.fH > on.sH ? up : dn);
            if (on.dead > 0) { --on.dead; return; }
            if (! hit) return;
            on.dead = (int) (0.025 * sr); ++on.count;
            // the gate: a rise ending 0.5 ms before the sample that fired, a hold to 5 ms after it, a fall over 8 ms
            // 1.7.0: the higher Transient Focus, the longer the attack is let through (5 ms hold and 8 ms fall at 0 %, 25 and 30 ms at 100 %)
            const int rise = std::max (1, (int) (0.0015 * sr)), hold = (int) ((0.005 + 0.020 * cur.attack) * sr), fall = std::max (1, (int) ((0.008 + 0.022 * cur.attack) * sr));
            const int64_t t0 = t - (int64_t) (0.0005 * sr) - rise, t1 = t + hold + fall;
            const size_t m = (size_t) kRing - 1;
            for (int64_t j = t0; j <= t1; ++j)
            {
                float g = 1.0f;
                if (j < t0 + rise) g = 0.5f - 0.5f * std::cos (kPi * (float) (j - t0) / (float) rise);
                else if (j > t + hold) g = 0.5f + 0.5f * std::cos (kPi * (float) (j - (t + hold)) / (float) fall);
                g *= std::min (1.0f, 1.5f * cur.attack);   // 70 % and up lets the whole attack through
                float& d = gate[(size_t) j & m];
                d = std::max (d, g);
            }
        }

        void smoothStep()
        {
            // smooth the pitch and formant ratios (a glide of a few frames)
            ratioSm += (ratioT - ratioSm) * 0.35f;
            formantSm += (formantT - formantSm) * 0.35f;
            if (std::fabs (ratioSm - ratioT) < 1.0e-5f) ratioSm = ratioT;
            if (std::fabs (formantSm - formantT) < 1.0e-5f) formantSm = formantT;
        }

        void configure()
        {
            const int scale = sr >= 88200.0 ? 2 : 1;
            const int n = (cur.quality == 0 ? 1024 : cur.quality == 1 ? 2048 : 4096) * scale;
            const int ov = cur.quality == 2 ? 8 : 4;
            if (cur.mode == 2)
            {
                nCores = 0;
                L = (5 * trk.maxPeriod()) / 2 + 8;
            }
            else if (cur.lowDetail)
            {
                nCores = 2;
                core[0].configure (n, ov, n, kCrossHz, 1.0e9f, true);
                core[1].configure (2 * n, ov, 0, 0.0f, kCrossHz, false);
                L = 2 * n;
            }
            else
            {
                nCores = 1;
                core[0].configure (n, ov, 0, 0.0f, 1.0e9f, true);
                L = n;
            }
        }

        // the level loss of reading a Hann main lobe with the 6-point interpolator at fraction f, undone
        void buildScallop()
        {
            auto sinc = [] (double x) { return std::fabs (x) < 1.0e-9 ? 1.0 : std::sin (3.14159265358979 * x) / (3.14159265358979 * x); };
            auto lobe = [&] (double x) { return 0.5 * sinc (x) + 0.25 * sinc (x - 1.0) + 0.25 * sinc (x + 1.0); };
            for (int i = 0; i <= kScal; ++i)
            {
                const double f = (double) i / kScal;
                float w[6]; weights6 ((float) f, w);
                double ey = 0.0, et = 0.0;
                for (int mm = -12; mm <= 12; ++mm)
                {
                    double y = 0.0;
                    for (int t = 0; t < 6; ++t) y += w[t] * lobe ((double) (mm + t - 2));
                    ey += y * y; const double tv = lobe ((double) mm + f); et += tv * tv;
                }
                scal[i] = (float) std::sqrt (et / std::max (ey, 1.0e-12));
            }
            for (int i = 0; i <= kLobeN; ++i) lobeT[i] = (float) (lobe ((double) i / kLobeRes) / 0.5);
        }
        // the zero-phase Hann main lobe and sidelobes, 1 at 0 (x in bins)
        float lobe (float x) const { const float p = std::fabs (x) * kLobeRes; const int i = (int) p; if (i >= kLobeN) return 0.0f; return lobeT[i] + (p - (float) i) * (lobeT[i + 1] - lobeT[i]); }
        float scallop (float f) const { const float p = std::clamp (f, 0.0f, 1.0f) * kScal; const int i = std::min ((int) p, kScal - 1); return scal[i] + (p - (float) i) * (scal[i + 1] - scal[i]); }
        // 6-point Lagrange weights for nodes -2..3 at fraction f (the region reads)
        static void weights6 (float f, float* w)
        {
            for (int a = 0; a < 6; ++a)
            {
                float c = 1.0f;
                for (int b = 0; b < 6; ++b) if (b != a) c *= (f - (float) (b - 2)) / (float) (a - b);
                w[a] = c;
            }
        }
        static void weights (float f, float* w)
        {
            w[0] = -f * (f - 1.0f) * (f - 2.0f) / 6.0f;
            w[1] = (f + 1.0f) * (f - 1.0f) * (f - 2.0f) * 0.5f;
            w[2] = -(f + 1.0f) * f * (f - 2.0f) * 0.5f;
            w[3] = (f + 1.0f) * f * (f - 1.0f) / 6.0f;
        }

        //==============================================================================
        // One STFT pipeline. It reads the input ring 'pre' samples back and writes its own accumulator at the
        // same positions; it shifts the partials whose input frequency is in [ownLo, ownHi).
        struct Peak { int k = 0; float syn = 0.0f; };
        struct Group
        {
            std::vector<Cx> a;
            std::vector<float> prevAng, prevMag, mag, ang, env, logm, glSm, synH;
            std::vector<unsigned char> hasH;
            std::vector<Peak> peaks, prevPeaks;
            int nPeaks = 0, nPrev = 0;
            float fluxAvg = 0.0f, hPrev = 0.0f, punchEnv = 0.0f;
            bool voicePrev = false, glValid = false;
            // Voice, natural: the shape's phases of the last frame, the phase the voice is at, how long since a voiced frame, how much of a consonant passes
            std::vector<float> psPrev; int nPs = 0, quiet = 1 << 20; float thIn = 0.0f, cons = 0.0f;
        };

        struct Core
        {
            // The engine this core sits in, kept as a distance and not an address: a copied engine's cores then belong to the copy
            // (Lock Randomness copies a spare engine, and the cores went on reading the spare one's settings and sound).
            struct Owner
            {
                std::ptrdiff_t off = 0;
                void set (Engine* e) { off = reinterpret_cast<char*> (e) - reinterpret_cast<char*> (this); }
                Engine* operator->() const { return reinterpret_cast<Engine*> (reinterpret_cast<char*> (const_cast<Owner*> (this)) + off); }
            };
            Owner E;
            detail::Fft fft;
            int N = 2048, ov = 4, hop = 512, K = 1024, pre = 0, counter = 0, lifterQ = 218;
            float norm = 1.0f, ownLo = 0.0f, ownHi = 1.0e9f, f0Sm = 0.0f, linkSign = 1.0f;
            bool full = true;   // owns the whole band when nothing is shifted, and the band above the Tonality Limit
            std::vector<float> win, acc[2];
            std::vector<Cx> z, xl, xr, yl, yr;
            std::vector<unsigned char> tonal;
            std::vector<Cx> resA, resB;
            std::vector<float> hLm, hPs, hVal; std::vector<Cx> hL, hR;   // Voice, natural: the fitted harmonics (level, phase against the running phase, the valley above, left and right)
            std::vector<float> sinK;   // this frame's partials (input bins), for Body's residual
            int nSin = 0;
            Group grp[2];

            void allocate (Engine* e, int maxN)
            {
                E.set (e);
                fft.allocate (maxN);
                win.assign ((size_t) maxN, 0.0f);
                for (auto& r : acc) r.assign ((size_t) kRing, 0.0f);
                z.assign ((size_t) maxN, Cx());
                xl.assign ((size_t) maxN / 2 + 2, Cx()); xr = xl; yl = xl; yr = xl;
                tonal.assign ((size_t) maxN / 2 + 2, 0);
                resA.assign ((size_t) maxN / 2 + 2, Cx()); resB = resA;
                sinK.assign ((size_t) maxN / 4 + 2, 0.0f);
                hLm.assign ((size_t) kHarm + 2, 0.0f); hPs = hLm; hVal = hLm; hL.assign ((size_t) kHarm + 2, Cx()); hR = hL;
                for (auto& g : grp)
                {
                    g.a.assign ((size_t) maxN / 2 + 2, Cx());
                    g.prevAng.assign ((size_t) maxN / 2 + 2, 0.0f);
                    g.prevMag = g.prevAng; g.mag = g.prevAng; g.ang = g.prevAng;
                    g.env = g.prevAng; g.logm = g.prevAng; g.glSm = g.prevAng;
                    g.psPrev.assign ((size_t) kHarm + 2, 0.0f);
                    g.synH.assign ((size_t) maxN / 6 + 4, 0.0f);
                    g.hasH.assign ((size_t) maxN / 6 + 4, 0);
                    g.peaks.assign ((size_t) maxN / 4 + 2, Peak());
                    g.prevPeaks = g.peaks;
                }
            }

            void configure (int n, int ovl, int preOff, float lo, float hi, bool isFull)
            {
                N = n; ov = ovl; hop = N / ov; K = N / 2; pre = preOff; ownLo = lo; ownHi = hi; full = isFull;
                fft.init (N);
                for (int i = 0; i < N; ++i) win[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * kPi * (float) i / (float) N);
                norm = 1.0f / ((float) N * (float) ov * 0.375f);
                lifterQ = std::clamp ((int) (E->sr / 220.0), 8, N / 4);
            }

            void reset()
            {
                for (auto& r : acc) std::fill (r.begin(), r.end(), 0.0f);
                for (auto& g : grp)
                {
                    std::fill (g.prevAng.begin(), g.prevAng.end(), 0.0f);
                    std::fill (g.prevMag.begin(), g.prevMag.end(), 0.0f);
                    std::fill (g.hasH.begin(), g.hasH.end(), 0);
                    g.nPrev = 0; g.fluxAvg = 0.0f; g.punchEnv = 0.0f; g.voicePrev = false; g.glValid = false; g.hPrev = 0.0f;
                    g.nPs = 0; g.quiet = 1 << 20; g.thIn = g.cons = 0.0f;
                }
                counter = 0; f0Sm = 0.0f; linkSign = 1.0f;
                lifterQ = std::clamp ((int) (E->sr / 220.0), 8, N / 4);
            }

            // smooth log-magnitudes (k = 0..K) with an iterated cepstral "true envelope"
            void trueEnvelope (Group& g)
            {
                std::vector<Cx>& cep = E->cep; std::vector<float>& cepT = E->cepT;
                const int iters = 3;
                for (int k = 0; k <= K; ++k) g.env[(size_t) k] = g.logm[(size_t) k];
                for (int it = 0; it <= iters; ++it)
                {
                    if (it > 0) for (int k = 0; k <= K; ++k) g.env[(size_t) k] = std::max (g.logm[(size_t) k], cepT[(size_t) k]);
                    for (int k = 0; k <= K; ++k) { cep[(size_t) k] = { g.env[(size_t) k], 0.0f }; if (k > 0 && k < K) cep[(size_t) (N - k)] = { g.env[(size_t) k], 0.0f }; }
                    fft.run (cep.data(), true);                       // cepstrum (scaled by N)
                    const float s = 1.0f / (float) N;
                    for (int n = 0; n < N; ++n)
                    {
                        const int q = n <= N / 2 ? n : N - n;
                        float l = 0.0f;
                        if (q < lifterQ) l = 1.0f; else if (q < lifterQ * 3 / 2) l = 0.5f + 0.5f * std::cos (kPi * (float) (q - lifterQ) / (float) (lifterQ / 2));
                        cep[(size_t) n].re *= s * l; cep[(size_t) n].im = 0.0f;
                    }
                    fft.run (cep.data(), false);
                    for (int k = 0; k <= K; ++k) cepT[(size_t) k] = cep[(size_t) k].re;
                }
                for (int k = 0; k <= K; ++k) g.env[(size_t) k] = cepT[(size_t) k];
            }

            Cx mixed (int k) const { return { xl[(size_t) k].re + linkSign * xr[(size_t) k].re, xl[(size_t) k].im + linkSign * xr[(size_t) k].im }; }

            void frame()
            {
                const size_t m = (size_t) kRing - 1;
                const uint64_t end = (uint64_t) E->wp - (uint64_t) pre;   // this frame covers [end - N, end)
                const float* r0 = E->ring[0].data(); const float* r1 = E->ring[1].data();
                for (int n = 0; n < N; ++n)
                {
                    const size_t i = (size_t) (end - (uint64_t) N + (uint64_t) n) & m;
                    z[(size_t) n] = { r0[i] * win[(size_t) n], r1[i] * win[(size_t) n] };
                }
                fft.run (z.data(), false);
                for (int k = 0; k <= K; ++k)
                {
                    const Cx a = z[(size_t) k], b = z[(size_t) ((N - k) % N)];
                    const float sg = (k & 1) ? -1.0f : 1.0f;   // zero-phase: as if the frame were rotated by N / 2
                    xl[(size_t) k] = { sg * 0.5f * (a.re + b.re), sg * 0.5f * (a.im - b.im) };
                    xr[(size_t) k] = { sg * 0.5f * (a.im + b.im), -sg * 0.5f * (a.re - b.re) };
                }

                const bool ident = std::fabs (E->ratioSm - 1.0f) < 1.0e-4f && std::fabs (E->formantSm - 1.0f) < 1.0e-4f;
                const int groups = E->cur.link ? 1 : 2;
                if (E->cur.link) updateLinkSign();
                if (ident)
                {
                    if (full) { for (int k = 0; k <= K; ++k) { yl[(size_t) k] = xl[(size_t) k]; yr[(size_t) k] = xr[(size_t) k]; } }
                    else { std::fill (yl.begin(), yl.begin() + K + 1, Cx()); std::fill (yr.begin(), yr.begin() + K + 1, Cx()); }
                    // keep the phase and level history current so a later shift starts clean
                    for (int c = 0; c < groups; ++c)
                    {
                        Group& g = grp[(size_t) c];
                        for (int k = 0; k <= K; ++k)
                        {
                            const Cx a = E->cur.link ? mixed (k) : (c == 0 ? xl[(size_t) k] : xr[(size_t) k]);
                            g.prevAng[(size_t) k] = std::atan2 (a.im, a.re);
                            g.prevMag[(size_t) k] = std::sqrt (a.re * a.re + a.im * a.im);
                        }
                        g.nPrev = 0; g.voicePrev = false; g.glValid = false;
                    }
                }
                else
                {
                    for (int c = 0; c < groups; ++c)
                    {
                        Group& g = grp[(size_t) c];
                        for (int k = 0; k <= K; ++k) g.a[(size_t) k] = E->cur.link ? mixed (k) : (c == 0 ? xl[(size_t) k] : xr[(size_t) k]);
                        shiftGroup (g, c, groups, (double) end - 0.5 * N);
                    }
                    E->shiftUntil = std::max (E->shiftUntil, (int64_t) end);
                }

                // back to time: undo the zero-phase rotation, Z = YL + j YR with Hermitian halves
                for (int k = 0; k <= K; ++k)
                {
                    const float sg = (k & 1) ? -1.0f : 1.0f;
                    Cx a = { sg * yl[(size_t) k].re, sg * yl[(size_t) k].im }, b = { sg * yr[(size_t) k].re, sg * yr[(size_t) k].im };
                    if (k == 0 || k == K) { a.im = 0.0f; b.im = 0.0f; }
                    z[(size_t) k] = { a.re - b.im, a.im + b.re };
                    if (k > 0 && k < K) z[(size_t) (N - k)] = { a.re + b.im, -a.im + b.re };
                }
                fft.run (z.data(), true);
                for (int n = 0; n < N; ++n)
                {
                    const size_t i = (size_t) (end - (uint64_t) N + (uint64_t) n) & m;
                    const float w = win[(size_t) n] * norm;
                    acc[0][i] += z[(size_t) n].re * w;
                    acc[1][i] += z[(size_t) n].im * w;
                }
            }

            // Stereo Link: the mid is L + R, or L - R while the channels are mostly out of phase (with hysteresis)
            void updateLinkSign()
            {
                double c = 0.0, e = 0.0;
                const int kl = std::min (K, (int) (E->cur.tonalityHz * (float) N / (float) E->sr));
                for (int k = 1; k <= kl; ++k)
                {
                    const Cx a = xl[(size_t) k], b = xr[(size_t) k];
                    c += (double) a.re * b.re + (double) a.im * b.im;
                    e += std::sqrt (((double) a.re * a.re + (double) a.im * a.im) * ((double) b.re * b.re + (double) b.im * b.im));
                }
                if (e > 1.0e-12 && c * linkSign < -0.3 * e) linkSign = -linkSign;
            }

            // complex spectrum value at fractional bin s (cubic), mirrored at 0 and K
            Cx readAt (const std::vector<Cx>& x, float s) const
            {
                const int i = (int) std::floor (s); float w[4]; Engine::weights (s - (float) i, w);
                Cx o;
                for (int t = 0; t < 4; ++t)
                {
                    int j = i - 1 + t; bool cj = false;
                    if (j < 0) { j = -j; cj = true; }
                    if (j > K) { j = 2 * K - j; cj = true; if (j < 0) continue; }
                    const Cx v = x[(size_t) j];
                    o.re += w[t] * v.re; o.im += w[t] * (cj ? -v.im : v.im);
                }
                return o;
            }

            // Voice, natural: a vowel whose loudest harmonic is the second (or the third) can be read an octave (or a twelfth) too high, and
            // the harmonics in between would be lost. Clear peaks half way (or at the thirds) say so: 2 (or 3), else 1.
            int wholeSpacing (const Group& g, float h) const
            {
                const auto magAt = [&] (float c, float w) { float m = 0.0f; for (int k = std::max (1, (int) std::ceil (c - w)); k <= std::min (K, (int) std::floor (c + w)); ++k) m = std::max (m, g.mag[(size_t) k]); return m; };
                float top = 0.0f; for (int n = 1; n <= 8; ++n) top = std::max (top, magAt ((float) n * h, 1.0f));
                for (int d = 2; d <= 3; ++d)
                {
                    const float s = h / (float) d; if (s < 3.0f) break;
                    int seen = 0, of = 0;
                    for (int j = 1; of < 6 && (float) j * s < (float) K - 4.0f; ++j)
                    {
                        if (j % d == 0) continue;
                        ++of;
                        const float c = (float) j * s, pk = magAt (c, 0.6f + 0.08f * s);
                        const float lo = g.mag[(size_t) std::max (0, (int) std::lround (c - 0.5f * s))], hi = g.mag[(size_t) std::min (K, (int) std::lround (c + 0.5f * s))];
                        if (pk > 0.025f * top && pk > 1.8f * std::max (lo, hi)) ++seen;
                    }
                    if (seen >= 3) return d;
                }
                return 1;
            }

            // Voice, natural: one frame of one voice. h = its pitch in bins; hit = a hit in this frame (the phases start again).
            // Every harmonic is fitted (a Hann lobe, two bins either side) and taken out; what is left is the breath, which goes back
            // where it was. New harmonics are laid at n h ratio: level and phase are read at the place in the voice's own harmonics
            // that has the same frequency, so the throat stays (Formant moves the place).
            // Phases: arg c_n = n thIn + shape_n, where thIn is the phase of the voice's pulse. It runs on with the pitch and is put
            // right each frame by a fit over the strong harmonics (never from the first one alone: it may be weak or missing); the
            // output has its own running phase and the same shape, so a pulse stays a pulse.
            // (h may come back smaller: see wholeSpacing. False: this is not one voice.)
            bool layVoice (Group& g, float& h, bool hit, float ratio, int kLim, bool both,
                           const std::vector<Cx>& sa, const std::vector<Cx>& sb, std::vector<Cx>& oa, std::vector<Cx>& ob)
            {
                h /= (float) wholeSpacing (g, h);
                const bool cont = ! hit && g.voicePrev && std::fabs (g.hPrev - h) < 0.1f * h;      // the same note goes on
                const float hBar = cont ? 0.5f * (h + g.hPrev) : h;
                const int M = std::min (kHarm, (int) ((float) (K - 6) / h));
                const float hn = h * ratio, place = ratio / E->formantSm;      // a new harmonic n reads the old ones at n place
                if (M < 2 || hn < 1.0f || (float) (kLim + 4) < hn) return false;
                for (int k = 0; k <= K; ++k) { resA[(size_t) k] = sa[(size_t) k]; if (both) resB[(size_t) k] = sb[(size_t) k]; }
                Cx turn, last; float top = -100.0f;
                for (int n = 1; n <= M; ++n)
                {
                    const float c = (float) n * h; const int k0 = (int) std::lround (c);
                    float ww = 0.0f; Cx cm, cl, cr;
                    for (int k = std::max (0, k0 - 2); k <= std::min (K, k0 + 2); ++k)
                    {
                        const float w = E->lobe ((float) k - c); ww += w * w;
                        cm.re += w * g.a[(size_t) k].re; cm.im += w * g.a[(size_t) k].im;
                        cl.re += w * sa[(size_t) k].re; cl.im += w * sa[(size_t) k].im;
                        if (both) { cr.re += w * sb[(size_t) k].re; cr.im += w * sb[(size_t) k].im; }
                    }
                    const float iw = 1.0f / ww;
                    cm.re *= iw; cm.im *= iw; cl.re *= iw; cl.im *= iw; cr.re *= iw; cr.im *= iw;
                    for (int k = std::max (0, k0 - 4); k <= std::min (K, k0 + 4); ++k)
                    {
                        const float w = E->lobe ((float) k - c);
                        resA[(size_t) k].re -= w * cl.re; resA[(size_t) k].im -= w * cl.im;
                        if (both) { resB[(size_t) k].re -= w * cr.re; resB[(size_t) k].im -= w * cr.im; }
                    }
                    const float m2 = cm.re * cm.re + cm.im * cm.im + 1.0e-20f;
                    hLm[(size_t) n] = 0.5f * std::log (m2); hPs[(size_t) n] = std::atan2 (cm.im, cm.re);
                    top = std::max (top, hLm[(size_t) n]);
                    hL[(size_t) n] = { (cl.re * cm.re + cl.im * cm.im) / m2, (cl.im * cm.re - cl.re * cm.im) / m2 };      // the channel against the mid
                    hR[(size_t) n] = { (cr.re * cm.re + cr.im * cm.im) / m2, (cr.im * cm.re - cr.re * cm.im) / m2 };
                    const int v0 = std::min (K, (int) std::lround (c + 0.5f * h));
                    hVal[(size_t) n] = 0.5f * (g.mag[(size_t) (v0 - 1)] + g.mag[(size_t) v0]);
                    if (n > 1) { turn.re += cm.re * last.re + cm.im * last.im; turn.im += cm.im * last.re - cm.re * last.im; }
                    last = cm;
                }
                // one voice? Then its harmonics hold nearly everything below 3 kHz (a chord read as one note leaves its other notes over)
                {
                    const int k3 = std::min (K - 6, (int) (3000.0 * N / E->sr)); double left = 0.0, whole = 1.0e-20;
                    for (int k = 1; k <= k3; ++k)
                    {
                        const Cx& r = resA[(size_t) k]; const Cx& x = sa[(size_t) k]; left += (double) r.re * r.re + (double) r.im * r.im; whole += (double) x.re * x.re + (double) x.im * x.im;
                        if (both) { const Cx& q = resB[(size_t) k]; const Cx& y = sb[(size_t) k]; left += (double) q.re * q.re + (double) q.im * q.im; whole += (double) y.re * y.re + (double) y.im * y.im; }
                    }
                    if (left > (cont ? 0.30 : 0.18) * whole) { g.nPs = 0; return false; }
                }
                // the pulse's phase
                const float step = 2.0f * kPi * hBar * (float) hop / (float) N;
                if (cont && g.nPs > 0)
                {
                    float th = wrap (g.thIn + step);
                    for (int pass = 0; pass < 2; ++pass)      // (the low harmonics first: the high ones may be a whole turn off)
                    {
                        double num = 0.0, den = 0.0;
                        const int e = std::min (std::min (M, g.nPs), pass == 0 ? 6 : 24);
                        for (int n = 1; n <= e; ++n)
                        {
                            if (hLm[(size_t) n] < top - 4.0f) continue;
                            const float r = wrap (hPs[(size_t) n] - (float) n * th - g.psPrev[(size_t) n]);
                            const double w = std::exp (hLm[(size_t) n] - top) / (1.0 + 4.0 * r * r);
                            num += w * n * r; den += w * n * n;
                        }
                        if (den > 0.0) th = wrap (th + (float) (num / den));
                    }
                    g.thIn = th;
                    g.synH[0] = wrap (g.synH[0] + step * ratio);
                }
                else { g.thIn = std::atan2 (turn.im, turn.re); g.synH[0] = g.thIn; }      // a note starts: the turn from each harmonic to the next
                for (int n = 1; n <= M; ++n)
                {
                    const float s = wrap (hPs[(size_t) n] - (float) n * g.thIn);
                    hPs[(size_t) n] = s; g.psPrev[(size_t) n] = s;
                }
                g.nPs = M;
                // breath, held to the level of the valleys beside it: what is louder is a partial that moved too fast for the fit
                for (int k = 1; k <= K; ++k)
                {
                    const int n = std::clamp ((int) ((float) k / h), 1, M);
                    const float cap = 1.6f * std::max (hVal[(size_t) n], hVal[(size_t) std::max (1, n - 1)]);
                    const auto put = [cap] (const Cx& r, Cx& o) { const float m = std::sqrt (r.re * r.re + r.im * r.im), s = m > cap ? cap / m : 1.0f; o.re += r.re * s; o.im += r.im * s; };
                    put (resA[(size_t) k], oa[(size_t) k]);
                    if (both) put (resB[(size_t) k], ob[(size_t) k]);
                }
                // the new harmonics (their energy per hertz stays: closer together they are quieter)
                const float dense = 0.5f * std::log (ratio);
                const int No = (int) ((float) (kLim + 4) / hn);
                for (int n = 1; n <= No; ++n)
                {
                    const float m = (float) n * place;
                    if (m > (float) M) break;
                    const int m0 = std::clamp ((int) m, 1, M), m1 = std::min (M, m0 + 1);
                    const float f = std::clamp (m - (float) m0, 0.0f, 1.0f);
                    const float am = std::exp (hLm[(size_t) m0] + f * (hLm[(size_t) m1] - hLm[(size_t) m0]) + dense);
                    const size_t mi = (size_t) (f < 0.5f ? m0 : m1);
                    const float th = (float) n * g.synH[0] + hPs[mi];
                    const Cx s { am * std::cos (th), am * std::sin (th) };
                    const Cx a { s.re * hL[mi].re - s.im * hL[mi].im, s.re * hL[mi].im + s.im * hL[mi].re };
                    const Cx b { s.re * hR[mi].re - s.im * hR[mi].im, s.re * hR[mi].im + s.im * hR[mi].re };
                    const float c = (float) n * hn; const int k0 = (int) std::lround (c);
                    for (int k = std::max (0, k0 - 4); k <= std::min (K, k0 + 4); ++k)
                    {
                        const float w = E->lobe ((float) k - c);
                        oa[(size_t) k].re += w * a.re; oa[(size_t) k].im += w * a.im;
                        if (both) { ob[(size_t) k].re += w * b.re; ob[(size_t) k].im += w * b.im; }
                    }
                }
                return true;
            }

            // Voice, natural: S, T and their like have no pitch to move, so above 2.5 kHz they stay as they are. A frame counts as one
            // when no voice is heard and most of its energy is above 2.5 kHz; far from any voiced frame it takes much more (a hi-hat over a chord is none).
            void passConsonant (Group& g, bool voiced, bool both, const std::vector<Cx>& sa, const std::vector<Cx>& sb, std::vector<Cx>& oa, std::vector<Cx>& ob)
            {
                if (voiced) { g.quiet = 0; g.cons = 0.0f; return; }
                if (g.quiet < (1 << 20)) ++g.quiet;
                const float binHz = (float) (E->sr / N);
                const int kx = std::min (K, (int) (2500.0f / binHz));
                double lo = 0.0, hi = 0.0;
                for (int k = 1; k <= K; ++k) { const double e = (double) g.mag[(size_t) k] * g.mag[(size_t) k]; if (k < kx) lo += e; else hi += e; }
                const bool beside = (double) g.quiet * hop < 0.25 * E->sr;
                const bool on = hi > (beside ? 1.0 : 6.0) * lo && hi > 1.0e-12;
                g.cons += (on ? 0.6f : 0.4f) * ((on ? 1.0f : 0.0f) - g.cons);
                if (g.cons < 0.01f) return;
                const float iw = binHz / 800.0f;      // faded in over 800 Hz
                for (int k = kx; k <= K; ++k)
                {
                    const float w = g.cons * std::min (1.0f, (float) (k - kx) * iw);
                    oa[(size_t) k].re += w * (sa[(size_t) k].re - oa[(size_t) k].re); oa[(size_t) k].im += w * (sa[(size_t) k].im - oa[(size_t) k].im);
                    if (both) { ob[(size_t) k].re += w * (sb[(size_t) k].re - ob[(size_t) k].re); ob[(size_t) k].im += w * (sb[(size_t) k].im - ob[(size_t) k].im); }
                }
            }

            // Moves one group's peaks and regions; writes yl / yr (group 0 owns L, in unlinked mode group 1 owns R).
            void shiftGroup (Group& g, int index, int groups, double centreTime)
            {
                const Params& cur = E->cur;
                const double sr = E->sr;
                const float binHz = (float) (sr / N);
                const float omegaBin = 2.0f * kPi / (float) N;
                float maxMag = 0.0f, flux = 0.0f;
                for (int k = 0; k <= K; ++k)
                {
                    const float mg = std::sqrt (g.a[(size_t) k].re * g.a[(size_t) k].re + g.a[(size_t) k].im * g.a[(size_t) k].im);
                    g.mag[(size_t) k] = mg;
                    g.ang[(size_t) k] = std::atan2 (g.a[(size_t) k].im, g.a[(size_t) k].re);
                    maxMag = std::max (maxMag, mg);
                    flux += std::max (0.0f, std::sqrt (mg) - std::sqrt (g.prevMag[(size_t) k]));
                }
                float fl = 0.0f;
                { float base = 0.0f; for (int k = 0; k <= K; ++k) base += std::sqrt (g.mag[(size_t) k]); fl = flux / (base + 1.0e-9f); }
                bool transient = false;
                if (cur.transient > 0.0f && fl > 0.18f && fl > g.fluxAvg * (4.5f - 3.0f * cur.transient)) transient = true;
                // 1.7.0: Punch finds hits by itself (it used to need Transient Focus above 0) and keeps its lift for a few frames
                if (cur.punch > 0.0f && fl > 0.18f && fl > g.fluxAvg * (4.5f - 3.0f * std::max (cur.transient, 0.7f))) g.punchEnv = 1.0f;
                else g.punchEnv *= 0.65f;
                g.fluxAvg += 0.15f * (fl - g.fluxAvg);
                E->transientView = std::max (E->transientView * 0.9f, transient ? 1.0f : 0.0f);

                const float ratio = E->ratioSm;
                const bool natural = cur.mode == 1 && cur.natural;      // (the throat stays: formants kept and tracked, whatever the switches say)
                const bool track = cur.formantTrack || natural;
                const float target = cur.formantLock || natural ? E->formantSm : ratio * E->formantSm;
                const bool doFormant = std::fabs (std::log (target / ratio)) > 1.0e-3f;
                const int kLim = std::clamp ((int) (cur.tonalityHz / binHz), 4, K);
                const int fade = std::min (16, std::max (2, kLim / 2));
                const int kSearch = std::min (K - 1, kLim + 4);   // no peaks are needed where nothing is shifted

                // peaks: a local maximum that is not a sidelobe (nothing more than two bins away is 28 dB louder)
                const float thr = std::max (maxMag * 1.0e-3f, 1.0e-7f * (float) N);
                g.nPeaks = 0;
                for (int k = 2; k < kSearch && g.nPeaks < (int) g.peaks.size(); ++k)
                {
                    const float v = g.mag[(size_t) k];
                    if (v > thr && v > g.mag[(size_t) k - 1] && v >= g.mag[(size_t) k + 1])
                    {
                        float near = 0.0f;
                        for (int d = 2; d <= 4; ++d)
                        {
                            if (k - d >= 0) near = std::max (near, g.mag[(size_t) (k - d)]);
                            if (k + d <= K) near = std::max (near, g.mag[(size_t) (k + d)]);
                        }
                        if (v > 0.04f * near) g.peaks[(size_t) g.nPeaks++].k = k;
                    }
                }

                // the voice's pitch at the middle of this frame
                float f0 = 0.0f;
                if (E->tracking()) { float P = 0.0f; bool v = false; E->trk.at (centreTime, P, v); if (v && P > 1.0f) f0 = (float) (sr / P); }

                // a hit: its delay from the frame's middle, from the phase slope across bins
                float tau = 0.0f;
                if (transient)
                {
                    double re = 0.0, im = 0.0;
                    for (int k = 1; k < kLim; ++k)
                    {
                        const Cx a = g.a[(size_t) k + 1], b = g.a[(size_t) k];
                        re += (double) a.re * b.re + (double) a.im * b.im; im += (double) a.im * b.re - (double) a.re * b.im;
                    }
                    tau = -(float) std::atan2 (im, re) * (float) N / (2.0f * kPi);
                }

                const bool both = groups == 1;
                std::vector<Cx>& oa = index == 0 ? yl : yr;
                std::vector<Cx>& ob = yr;
                std::fill (oa.begin(), oa.begin() + K + 1, Cx());
                if (both) std::fill (ob.begin(), ob.begin() + K + 1, Cx());
                std::fill (tonal.begin(), tonal.begin() + K + 1, 0);
                nSin = 0;
                const std::vector<Cx>& sa = index == 0 ? xl : xr;
                const std::vector<Cx>& sb = xr;
                const float kOwnLo = ownLo / binHz, kOwnHi = ownHi / binHz;

                // a region [lo, hi] moved by delta bins (fractional) and turned by rot; kc = its partial (input bin)
                auto place = [&] (int lo, int hi, float delta, float rot, float kc)
                {
                    if (nSin < (int) sinK.size()) sinK[(size_t) nSin++] = kc;
                    if (kc < kOwnLo || kc >= kOwnHi || hi < lo) return;
                    const float cr = std::cos (rot), ci = std::sin (rot);
                    const float fl0 = std::floor (-delta);
                    const int off = (int) fl0;                 // s = d - delta = (d + off) + f
                    const float f = -delta - fl0;
                    float w[6]; Engine::weights6 (f, w);
                    const float sc = E->scallop (f);
                    const int d0 = std::max (0, (int) std::ceil ((float) lo + delta - 0.5f));
                    const int d1 = std::min (K, (int) std::ceil ((float) hi + delta + 0.5f) - 1);
                    for (int d = d0; d <= d1; ++d)
                    {
                        const int i = d + off;
                        float ar = 0.0f, ai = 0.0f, br = 0.0f, bi = 0.0f;
                        for (int t = 0; t < 6; ++t)
                        {
                            const int j = std::clamp (i - 2 + t, lo, hi);
                            const Cx va = sa[(size_t) j];
                            ar += w[t] * va.re; ai += w[t] * va.im;
                            if (both) { const Cx vb = sb[(size_t) j]; br += w[t] * vb.re; bi += w[t] * vb.im; }
                        }
                        ar *= sc; ai *= sc;
                        oa[(size_t) d].re += ar * cr - ai * ci; oa[(size_t) d].im += ar * ci + ai * cr;
                        if (both) { br *= sc; bi *= sc; ob[(size_t) d].re += br * cr - bi * ci; ob[(size_t) d].im += br * ci + bi * cr; }
                    }
                    const int kt = (int) std::lround (kc + delta);
                    for (int d = std::max (0, kt - 2); d <= std::min (K, kt + 2); ++d) tonal[(size_t) d] = 1;
                };

                bool laid = false;      // Voice, natural, wrote this frame's harmonics and breath
                bool voiced = cur.mode == 1 && f0 > 0.0f && f0 >= 3.0f * binHz;
                if (voiced)
                {
                    // harmonic-locked: refine the spacing from the strong harmonics' true frequencies
                    float h = f0 / binHz;
                    double num = 0.0, den = 0.0;
                    for (int n = 1; (float) n * h < (float) kSearch - 1.0f && n < 64; ++n)
                    {
                        const float c = (float) n * h;
                        const int a0 = std::max (1, (int) std::lround (c - 0.25f * h)), a1 = std::min (K - 1, (int) std::lround (c + 0.25f * h));
                        int kb = a0; for (int k = a0; k <= a1; ++k) if (g.mag[(size_t) k] > g.mag[(size_t) kb]) kb = k;
                        const float mb = g.mag[(size_t) kb];
                        if (mb < thr * 4.0f || g.prevMag[(size_t) kb] <= 0.0f) continue;
                        const float wk = omegaBin * (float) kb;
                        const float kT = (wk + wrap (g.ang[(size_t) kb] - g.prevAng[(size_t) kb] - wk * (float) hop) / (float) hop) / omegaBin;
                        if (std::fabs (kT - c) > 0.25f * h) continue;
                        const double wt = (double) mb * mb;
                        num += wt * kT * n; den += wt * (double) n * n;
                    }
                    if (den > 0.0) { const float hr = (float) (num / den); if (std::fabs (hr - h) < 0.05f * h) h = hr; }
                    const bool cont = g.voicePrev && g.hPrev > 0.0f && std::fabs (g.hPrev - h) < 0.1f * h;   // the same note goes on
                    const float hBar = cont ? 0.5f * (h + g.hPrev) : h;
                    const int nMax = std::min ((int) g.synH.size() - 1, (int) ((float) (kSearch - 1) / h));
                    if (natural) laid = layVoice (g, h, transient, ratio, kLim, both, sa, sb, oa, ob);
                    if (natural && ! laid) voiced = false;                    // (more than one voice: as in Spectral, the formants kept)
                    else if (laid) { g.nPeaks = 0; g.hPrev = h; g.voicePrev = true; }
                    else if (nMax < 1) voiced = false;
                    else
                    {
                        int jPrev = 0, np = 0;
                        for (int n = 1; n <= nMax; ++n)
                        {
                            const float c = (float) n * h;
                            const int lo = n == 1 ? 0 : (int) std::lround (((float) n - 0.5f) * h);
                            const int hi = n == nMax ? K : (int) std::lround (((float) n + 0.5f) * h) - 1;
                            const float delta = std::clamp (c * (ratio - 1.0f), -2.0f * (float) K, 2.0f * (float) K);
                            const Cx pc = readAt (g.a, c);
                            const float phIn = std::atan2 (pc.im, pc.re);
                            const float adv = 2.0f * kPi * (float) n * hBar * ratio * (float) hop / (float) N;
                            float theta;
                            if (transient) theta = phIn - 2.0f * kPi * delta * tau / (float) N;
                            else if (cont && g.hasH[(size_t) n]) theta = wrap (g.synH[(size_t) n] + adv);
                            else
                            {
                                const int kc = (int) std::lround (c);
                                while (jPrev + 1 < g.nPrev && std::abs (g.prevPeaks[(size_t) jPrev + 1].k - kc) <= std::abs (g.prevPeaks[(size_t) jPrev].k - kc)) ++jPrev;
                                if (g.nPrev > 0 && std::abs (g.prevPeaks[(size_t) jPrev].k - kc) <= 2) theta = wrap (g.prevPeaks[(size_t) jPrev].syn + 2.0f * kPi * c * ratio * (float) hop / (float) N);
                                else theta = phIn;
                            }
                            g.synH[(size_t) n] = theta; g.hasH[(size_t) n] = 1;
                            place (lo, hi, delta, theta - phIn, c);
                            if (np < (int) g.peaks.size()) { g.peaks[(size_t) np].k = (int) std::lround (c); g.peaks[(size_t) np].syn = theta; ++np; }
                        }
                        for (int n = nMax + 1; n < (int) g.hasH.size() && g.hasH[(size_t) n]; ++n) g.hasH[(size_t) n] = 0;
                        g.nPeaks = np; g.hPrev = h; g.voicePrev = true;
                    }
                }
                if (! voiced)
                {
                    int jPrev = 0;
                    for (int pi = 0; pi < g.nPeaks; ++pi)
                    {
                        const int kp = g.peaks[(size_t) pi].k;
                        const float wk = omegaBin * (float) kp;
                        const float dphi = wrap (g.ang[(size_t) kp] - g.prevAng[(size_t) kp] - wk * (float) hop);
                        const float kTrue = (wk + dphi / (float) hop) / omegaBin;            // true frequency, in bins
                        const float delta = std::clamp (kTrue * (ratio - 1.0f), -2.0f * (float) K, 2.0f * (float) K);
                        // match with a peak of the last frame
                        bool matched = false; float syn = 0.0f;
                        while (jPrev + 1 < g.nPrev && std::abs (g.prevPeaks[(size_t) jPrev + 1].k - kp) <= std::abs (g.prevPeaks[(size_t) jPrev].k - kp)) ++jPrev;
                        if (g.nPrev > 0 && std::abs (g.prevPeaks[(size_t) jPrev].k - kp) <= 2) { matched = true; syn = g.prevPeaks[(size_t) jPrev].syn; }
                        float theta;
                        if (transient) theta = g.ang[(size_t) kp] - 2.0f * kPi * delta * tau / (float) N;
                        else if (! matched) theta = g.ang[(size_t) kp];
                        else theta = wrap (syn + kTrue * omegaBin * ratio * (float) hop);
                        g.peaks[(size_t) pi].syn = theta;
                        const int lo = pi == 0 ? 0 : (g.peaks[(size_t) pi - 1].k + kp + 1) / 2;
                        const int hi = pi == g.nPeaks - 1 ? K : (kp + g.peaks[(size_t) pi + 1].k) / 2;
                        place (lo, hi, delta, theta - g.ang[(size_t) kp], kTrue);
                    }
                    g.voicePrev = false;
                }

                // Body: between the partials (outside two bins round each shifted peak) the residual (the input with every
                // partial's modelled main lobe and first sidelobes taken out) read at the stretched position, so breath and
                // noise follow the shift; equal-power blend with what the regions left there. Hits are left alone.
                if (cur.body > 0.0f && ! transient && ! natural)
                {
                    const float cb = std::cos (cur.body * 0.5f * kPi), sbd = std::sin (cur.body * 0.5f * kPi);
                    const int dEnd = std::min (K, kLim);
                    const int sEnd = std::min (K, (int) std::ceil ((float) dEnd / ratio) + 6);
                    for (int k = 0; k <= sEnd; ++k) { resA[(size_t) k] = sa[(size_t) k]; if (both) resB[(size_t) k] = sb[(size_t) k]; }
                    for (int p = 0; p < nSin; ++p)
                    {
                        const float kt = sinK[(size_t) p];
                        const int kp = std::clamp ((int) std::lround (kt), 0, K);
                        const float w0 = E->lobe ((float) kp - kt);
                        if (w0 < 0.2f) continue;
                        const Cx a = { sa[(size_t) kp].re / w0, sa[(size_t) kp].im / w0 };
                        const Cx b = both ? Cx { sb[(size_t) kp].re / w0, sb[(size_t) kp].im / w0 } : Cx();
                        for (int k = std::max (0, kp - 4); k <= std::min (sEnd, kp + 4); ++k)
                        {
                            const float w = E->lobe ((float) k - kt);
                            resA[(size_t) k].re -= a.re * w; resA[(size_t) k].im -= a.im * w;
                            if (both) { resB[(size_t) k].re -= b.re * w; resB[(size_t) k].im -= b.im * w; }
                        }
                    }
                    const float fg = kBodyGain;
                    for (int d = 1; d <= dEnd; ++d)
                    {
                        if (tonal[(size_t) d]) continue;
                        oa[(size_t) d].re *= cb; oa[(size_t) d].im *= cb;
                        if (both) { ob[(size_t) d].re *= cb; ob[(size_t) d].im *= cb; }
                        const float s = (float) d / ratio;
                        if (s < kOwnLo || s >= kOwnHi || s > (float) sEnd - 2.0f) continue;
                        const Cx va = readAt (resA, s);
                        oa[(size_t) d].re += sbd * fg * va.re; oa[(size_t) d].im += sbd * fg * va.im;
                        if (both) { const Cx vb = readAt (resB, s); ob[(size_t) d].re += sbd * fg * vb.re; ob[(size_t) d].im += sbd * fg * vb.im; }
                    }
                }

                // remember for the next frame
                for (int k = 0; k <= K; ++k) { g.prevAng[(size_t) k] = g.ang[(size_t) k]; g.prevMag[(size_t) k] = g.mag[(size_t) k]; }
                std::swap (g.peaks, g.prevPeaks); g.nPrev = g.nPeaks;

                // formants
                if (track && f0 > 0.0f)
                {
                    f0Sm = f0Sm > 0.0f ? f0Sm + 0.3f * (f0 - f0Sm) : f0;
                    lifterQ = std::clamp ((int) std::lround (0.5 * sr / f0Sm), std::max (8, (int) (sr / 1200.0)), std::min (N / 4, (int) (sr / 160.0)));
                }
                else if (! track) lifterQ = std::clamp ((int) (sr / 220.0), 8, N / 4);
                if (doFormant && ! laid)
                {
                    if (transient) g.glValid = false;   // a hit: the envelope starts again
                    for (int k = 0; k <= K; ++k) g.logm[(size_t) k] = std::log (g.mag[(size_t) k] + 1.0e-6f * (float) N * 0.01f + 1.0e-9f);
                    if (track && f0Sm > 0.0f)
                    {
                        // the envelope rests on the harmonic peaks: a running maximum one harmonic spacing wide
                        const int hw = std::clamp ((int) std::lround (0.5f * f0Sm / binHz), 1, 64);
                        for (int k = 0; k <= K; ++k)
                        {
                            float mx = g.logm[(size_t) k];
                            for (int j = std::max (0, k - hw); j <= std::min (K, k + hw); ++j) mx = std::max (mx, g.logm[(size_t) j]);
                            g.env[(size_t) k] = mx;
                        }
                        for (int k = 0; k <= K; ++k) g.logm[(size_t) k] = g.env[(size_t) k];
                    }
                    trueEnvelope (g);
                    auto env = [&] (float pos) { pos = std::clamp (pos, 0.0f, (float) K - 1.001f); const int i = (int) pos; const float f = pos - (float) i; return g.env[(size_t) i] + f * (g.env[(size_t) i + 1] - g.env[(size_t) i]); };
                    const float lim = track ? 3.45f : 2.3f;   // +-30 dB with tracking, else +-20 dB
                    for (int k = 0; k <= K; ++k)
                    {
                        float gl = env ((float) k / target) - env ((float) k / ratio);
                        gl = std::clamp (gl, -lim, lim);
                        {
                            // smoothed over frames (the cepstral envelope flutters from frame to frame, which is heard as warble)
                            float& s = g.glSm[(size_t) k];
                            s = g.glValid ? s + 0.5f * (gl - s) : gl;
                            gl = s;
                        }
                        const float gn = std::exp (gl);
                        oa[(size_t) k].re *= gn; oa[(size_t) k].im *= gn;
                        if (both) { ob[(size_t) k].re *= gn; ob[(size_t) k].im *= gn; }
                    }
                    g.glValid = true;
                }
                else g.glValid = false;
                if (natural) passConsonant (g, voiced, both, sa, sb, oa, ob);
                // pitching down thins the low end and softens hits: Weight adds a low shelf (1.7.0: up to +18 dB, full from -6 st down,
                // below about 150 Hz and fading out by 600 Hz), Punch lifts the lows of a frame that holds a hit (up to +15 dB, full
                // from -4 st down, below about 250 Hz and fading out by 1 kHz)
                if (ratio < 0.999f && (cur.weight > 0.0f || cur.punch > 0.0f))
                {
                    const float drop = std::clamp (-12.0f * std::log2 (ratio) / 12.0f, 0.0f, 2.0f);
                    const float shelfDb = cur.weight * 18.0f * std::min (1.0f, drop * 2.0f);
                    const float punchDb = cur.punch * 15.0f * std::min (1.0f, drop * 3.0f) * g.punchEnv;
                    const int kHi = std::min (K, (int) (1000.0f / binHz));
                    for (int k = 1; k <= kHi; ++k)
                    {
                        const float f = (float) k * binHz;
                        const float sh = std::clamp (std::log2 (600.0f / f) * 0.5f, 0.0f, 1.0f);          // 1 below 150 Hz, 0 at 600 Hz and up
                        const float pu = std::clamp (std::log2 (1000.0f / f) * 0.5f, 0.0f, 1.0f);         // 1 below 250 Hz, 0 at 1 kHz
                        const float gn = std::pow (10.0f, (shelfDb * sh + punchDb * pu) / 20.0f);
                        oa[(size_t) k].re *= gn; oa[(size_t) k].im *= gn;
                        if (both) { ob[(size_t) k].re *= gn; ob[(size_t) k].im *= gn; }
                    }
                }
                // above the tonality limit: the original spectrum (only the full-band STFT carries it)
                if (full)
                    for (int k = 0; k <= K; ++k)
                    {
                        const float w = k >= kLim ? 0.0f : k <= kLim - fade ? 1.0f : (float) (kLim - k) / (float) fade;
                        if (w >= 1.0f) continue;
                        oa[(size_t) k] = { oa[(size_t) k].re * w + sa[(size_t) k].re * (1.0f - w), oa[(size_t) k].im * w + sa[(size_t) k].im * (1.0f - w) };
                        if (both) ob[(size_t) k] = { ob[(size_t) k].re * w + sb[(size_t) k].re * (1.0f - w), ob[(size_t) k].im * w + sb[(size_t) k].im * (1.0f - w) };
                    }
                else
                    for (int k = kLim; k <= K; ++k) { oa[(size_t) k] = Cx(); if (both) ob[(size_t) k] = Cx(); }
            }
        };

        //==============================================================================
        // PSOLA: analysis marks one tracked period apart (while voiced); a grain for every synthesis mark,
        // period / ratio apart, cut at the nearest analysis mark. Unvoiced: grains at their own place (the input).
        struct Mark { double t = 0.0; float P = 0.0f; };

        void psola()
        {
            const double now = (double) wp - 1.0;
            const int pMax = trk.maxPeriod();
            const int pu = std::max (64, pMax / 2);
            // analysis marks up to where the tracker has spoken
            const double ready = now - (double) trk.lag();
            while (markNext <= ready)
            {
                float P = 0.0f; bool v = false; trk.at (markNext, P, v);
                if (v && P > 8.0f)
                {
                    // pitch-synchronous: the mark sits on the low-passed waveform's peak (within a sixth of a period of
                    // one period on from the last mark; anywhere in the period for the first mark of a voiced stretch)
                    const double span = chainOn ? P / 6.0 : P / 2.0;
                    const int64_t a = (int64_t) std::ceil (markNext - span), b = (int64_t) std::floor (markNext + span);
                    int64_t bt = (int64_t) std::lround (markNext); float bv = -1.0e30f;
                    for (int64_t t = a; t <= b; ++t) { const float x = trk.lowpassed (t); if (x > bv) { bv = x; bt = t; } }
                    marks[(size_t) (nMarks % kMarks)] = { (double) bt, P }; ++nMarks;
                    markNext = (double) bt + P; chainOn = true;
                }
                else
                {
                    // 1.7.0: no voice here: marks at a fixed period (a granular shift: the sound is still moved), no peak search
                    const double Pf = std::min ((double) pMax * 0.75, 0.009 * sr);
                    marks[(size_t) (nMarks % kMarks)] = { markNext, (float) Pf }; ++nMarks;
                    markNext += Pf; chainOn = false;
                }
            }
            const double tOut = (double) ((int64_t) wp - 1 - (int64_t) L);
            if (synNext < tOut) synNext = tOut + pMax;   // after a reset
            const bool ident = std::fabs (ratioSm - 1.0f) < 1.0e-4f && std::fabs (formantSm - 1.0f) < 1.0e-4f;
            while (synNext <= tOut + (double) pMax)
            {
                const double ts = synNext;
                float P = 0.0f; bool v = false; trk.at (ts, P, v);
                const Mark* best = nullptr;
                (void) v;
                if (! ident && nMarks > 0)
                {
                    if (markScan < nMarks - kMarks + 1) markScan = std::max<int64_t> (0, nMarks - kMarks + 1);
                    while (markScan + 1 < nMarks && marks[(size_t) ((markScan + 1) % kMarks)].t <= ts) ++markScan;
                    const Mark& a = marks[(size_t) (markScan % kMarks)];
                    best = &a;
                    if (markScan + 1 < nMarks) { const Mark& b = marks[(size_t) ((markScan + 1) % kMarks)]; if (std::fabs (b.t - ts) < std::fabs (a.t - ts)) best = &b; }
                    if (std::fabs (best->t - ts) > best->P) best = nullptr;
                }
                if (best != nullptr)
                {
                    const float ratio = ratioSm;
                    const float r = std::clamp (cur.formantLock ? formantSm : ratio * formantSm, 0.25f, 4.0f);
                    const float Pa = std::min (best->P, (float) pMax);
                    const float lh = Pa / std::max (r, 1.0f);
                    const float gain = 1.0f / std::sqrt (ratio / std::max (r, 1.0f));
                    grain (ts, best->t, lh, r, gain);
                    synNext += std::max (8.0f, Pa / ratio);
                    shiftUntil = std::max (shiftUntil, (int64_t) std::ceil (ts + lh) + 2);
                }
                else
                {
                    grain (ts, ts, (float) pu, 1.0f, 1.0f);
                    synNext += pu;
                    if (! ident) shiftUntil = std::max (shiftUntil, (int64_t) std::ceil (ts + pu) + 2);
                }
            }
        }

        // a Hann grain of half-length lh centred at output time ts, read from input time ta at rate r
        void grain (double ts, double ta, float lh, float r, float gain)
        {
            const size_t m = (size_t) kRing - 1;
            const int64_t j0 = (int64_t) std::ceil (ts - lh), j1 = (int64_t) std::floor (ts + lh);
            const float* r0 = ring[0].data(); const float* r1 = ring[1].data();
            for (int64_t j = j0; j <= j1; ++j)
            {
                const double u = ((double) j - ts) / lh;
                if (u <= -1.0 || u >= 1.0) continue;
                const float w = gain * (0.5f + 0.5f * std::cos (kPi * (float) u));
                const double pos = ta + r * ((double) j - ts);
                const double fp = std::floor (pos);
                const int64_t i = (int64_t) fp;
                const float f = (float) (pos - fp);
                float a, b;
                if (f < 1.0e-6f) { a = r0[(size_t) i & m]; b = r1[(size_t) i & m]; }
                else
                {
                    float wt[4]; weights (f, wt);
                    a = b = 0.0f;
                    for (int t = 0; t < 4; ++t) { const size_t q = (size_t) (i - 1 + t) & m; a += wt[t] * r0[q]; b += wt[t] * r1[q]; }
                }
                pacc[0][(size_t) j & m] += w * a;
                pacc[1][(size_t) j & m] += w * b;
            }
        }

        double sr = 48000.0;
        int L = 2048, nCores = 1, psCounter = 0;
        Params cur;
        float cHcross = 0.03f;
        float ratioT = 1.0f, ratioSm = 1.0f, formantT = 1.0f, formantSm = 1.0f, mixSm = 1.0f, transientView = 0.0f;
        uint64_t wp = 0;
        int64_t shiftUntil = 0;
        std::vector<float> ring[2], pacc[2], cepT, gate;
        Onset on;
        float lpW[2] {}, lpD[2] {};
        float lrCorr = 0.0f, lrEnergy = 0.0f, midSign = 1.0f;
        std::vector<Cx> cep;
        Core core[2];
        detail::Tracker trk;
        std::vector<Mark> marks;
        int64_t nMarks = 0, markScan = 0;
        double markNext = 0.0, synNext = 0.0;
        bool chainOn = false;
        static constexpr int kScal = 64, kLobeRes = 64, kLobeN = 6 * 64;
        static constexpr float kBodyGain = 1.5f;   // set on a synthetic voice with noise at -30 dB (valleys within 2.5 dB of the input)
        float scal[kScal + 1] {}, lobeT[kLobeN + 1] {};
    };
}
