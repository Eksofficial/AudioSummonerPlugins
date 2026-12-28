#pragma once

// ONO 2: the takes (plain C++17, no JUCE; offline only).
//
// Your Voice: a take is built from ONE of your grunts, and it stays your recording all the way through:
//   * a bigger body is the recording played slower (a longer throat), the rest of the pitch is moved pitch by pitch
//     (PSOLA), so the fine detail of a real throat is kept;
//   * a false-fold flap gates it at a half or a third of its own pitch: the growl;
//   * the simulated throat (OnoThroat.h) follows its pitch and loudness underneath, and carries the sound on where the
//     sound type is longer than the grunt (the breath before a roar, the last air of a death).
// Auto Voice: the simulated throat performs the sound type alone.
// Retro is Ono 1: renderTakes() in OnoVoice.h.

#include "OnoThroat.h"

namespace ono
{
    inline constexpr int kMaxGrunts = 8;

    struct Grunt { int start = 0, end = 0; };

    // Finds the separate grunts in a recording: they are apart when it stays quiet for 180 ms. Allocates nothing (the audio
    // thread counts with it). Returns how many; the ends keep 10 ms before and 40 ms after.
    inline int splitGrunts (const float* x, int n, double sr, Grunt* out, int maxOut = kMaxGrunts)
    {
        const int B = std::max (8, (int) (0.005 * sr)), blocks = n / B;
        auto power = [&] (int b) { double s = 0.0; for (int i = b * B; i < (b + 1) * B; ++i) s += (double) x[i] * x[i]; return s / B; };
        double top = 0.0;
        for (int b = 0; b < blocks; ++b) top = std::max (top, power (b));
        if (top < 1.0e-8) return 0;
        const double thr = top * 2.5e-4;   // 36 dB under the loudest moment
        const int gap = (int) (0.18 * sr) / B, shortest = (int) (0.05 * sr) / B;
        int count = 0, first = -1, last = -1;
        auto close = [&]
        {
            if (first >= 0 && last - first + 1 >= shortest && count < maxOut)
                out[count++] = { std::max (0, first * B - (int) (0.010 * sr)), std::min (n, (last + 1) * B + (int) (0.040 * sr)) };
            first = -1;
        };
        for (int b = 0; b < blocks; ++b)
        {
            if (power (b) <= thr) continue;
            if (first >= 0 && b - last > gap) close();
            if (first < 0) first = b;
            last = b;
        }
        close();
        return count;
    }

    struct NewTake : Take { int grunt = -1; };   // which grunt it came from (-1: none)

    //==========================================================================
    // What each sound does with lungs, voice and mouth; the length it may have.
    struct Gesture { double lo, hi; std::vector<throat::Key> k; };

    inline const Gesture& gesture (int sound)
    {
        using namespace throat;
        static const Gesture g[kSounds] =
        {
            { 1.3, 3.2, { { 0, 0, -6, 0.3, 1.0, mOo }, { 0.10, 0.32, -5, 0.6, 0.7, mOo }, { 0.30, 0.55, -2, 0.9, 0.25, mOh }, { 0.42, 0.45, -3, 1.0, 0.3, mOh },
                          { 0.60, 0.85, 1, 0.7, 0.1, mAh }, { 0.78, 1.12, 4, 0.9, 0.04, mRoar }, { 0.90, 0.75, 0, 1.0, 0.2, mAh }, { 1, 0, -6, 0.8, 0.9, mOh } } },
            { 0.24, 0.60, { { 0, 0, 1, 0.5, 0.1, mAh }, { 0.06, 1.12, 5, 0.7, 0.02, mAeh }, { 0.28, 0.9, 2, 0.9, 0.08, mAh }, { 0.55, 0.45, -3, 0.7, 0.35, mOh },
                            { 0.78, 0.22, -6, 0.5, 0.8, mRest }, { 1, 0, -7, 0.4, 1.0, mRest } } },
            { 1.3, 3.6, { { 0, 0, 1, 0.5, 0.1, mAh }, { 0.04, 1.1, 5, 0.7, 0.03, mAeh }, { 0.20, 0.95, 3, 1.0, 0.1, mRoar }, { 0.34, 0.55, -3, 0.9, 0.3, mAh }, { 0.44, 0.72, -2, 1.0, 0.2, mOh },
                          { 0.62, 0.38, -8, 1.0, 0.5, mOh }, { 0.78, 0.26, -11, 0.9, 0.8, mRest }, { 0.88, 0.24, -12, 0.6, 1.1, mRest }, { 1, 0, -12, 0.4, 1.2, mRest } } },
            { 0.24, 0.60, { { 0, 0, -2, 0.7, 0.2, mShut }, { 0.08, 0.75, -1, 0.9, 0.05, mSnarl }, { 0.32, 1.08, 3, 0.9, 0.03, mAeh }, { 0.62, 0.7, 1, 0.8, 0.15, mAh },
                            { 0.85, 0.3, -3, 0.6, 0.6, mRest }, { 1, 0, -5, 0.4, 1.0, mRest } } },
            { 1.0, 2.3, { { 0, 0, -2, 0.1, 1.2, mRest }, { 0.09, 0.34, -2, 0.1, 1.2, mAh }, { 0.15, 0.10, -3, 0.3, 1.0, mOh }, { 0.20, 0.85, -2, 0.8, 0.1, mOh }, { 0.36, 1.12, 3, 0.75, 0.03, mRoar },
                          { 0.58, 1.18, 5, 1.0, 0.03, mRoar }, { 0.78, 0.95, 2, 1.1, 0.08, mAh }, { 0.90, 0.5, -3, 1.0, 0.3, mOh }, { 1, 0, -6, 0.6, 1.0, mRest } } },
            { 1.4, 3.6, { { 0, 0, -6, 0.4, 1.0, mRest }, { 0.12, 0.26, -6, 0.8, 0.55, mRest }, { 0.30, 0.42, -5, 1.1, 0.25, mOh }, { 0.44, 0.20, -7, 0.9, 0.7, mRest }, { 0.50, 0.02, -7, 0.3, 1.2, mRest },
                          { 0.62, 0.20, -5, 0.1, 1.3, mAeh }, { 0.70, 0.05, -6, 0.3, 1.2, mRest }, { 0.84, 0.38, -6, 1.2, 0.3, mOo }, { 1, 0, -8, 0.8, 1.0, mOo } } },
        };
        return g[(size_t) std::clamp (sound, 0, kSounds - 1)];
    }

    // The same gesture, performed a little differently every time.
    inline std::vector<throat::Key> vary (const std::vector<throat::Key>& in, double amount, Rng& r)
    {
        using namespace throat;
        auto k = in;
        for (size_t j = 1; j + 1 < k.size(); ++j)
        {
            const double room = std::min (k[j].t - k[j - 1].t, k[j + 1].t - k[j].t);
            k[j].t += 0.32 * room * r.bip() * amount;
            k[j].st += 1.3 * r.bip() * amount;
            k[j].p *= 1.0 + 0.13 * r.bip() * amount;
            k[j].rough = std::max (0.0, k[j].rough + 0.18 * r.bip() * amount);
            if (r.uni() < 0.18 * amount)
            {
                const int m = (int) k[j].mouth;
                k[j].mouth = m == mAh ? mOh : (m == mOh ? mAh : (m == mRoar ? mAeh : m));
            }
        }
        return k;
    }

    //==========================================================================
    namespace grunt
    {
        struct Biquad
        {
            double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
            static Biquad make (bool high, double hz, double sr)
            {
                const double w = 2.0 * kPiOno * std::min (hz, 0.45 * sr) / sr, c = std::cos (w), al = std::sin (w) / 1.41421356, a0 = 1.0 + al;
                Biquad q;
                const double e = high ? 1.0 + c : 1.0 - c;
                q.b0 = q.b2 = 0.5 * e / a0; q.b1 = (high ? -e : e) / a0;
                q.a1 = -2.0 * c / a0; q.a2 = (1.0 - al) / a0;
                return q;
            }
            void run (std::vector<double>& x) const
            {
                double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
                for (auto& v : x) { const double y = b0 * v + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2; x2 = x1; x1 = v; y2 = y1; y1 = y; v = y; }
            }
            // forwards and backwards: no phase shift
            void both (std::vector<double>& x) const { run (x); std::reverse (x.begin(), x.end()); run (x); std::reverse (x.begin(), x.end()); }
        };

        // 20 ms loudness (rms), scaled to a peak of 1
        inline std::vector<double> loudness (const std::vector<double>& x, double sr)
        {
            const int n = (int) x.size(), h = std::max (1, (int) (0.012 * sr));
            std::vector<double> cs ((size_t) n + 1, 0.0), e ((size_t) n, 0.0);
            for (int i = 0; i < n; ++i) cs[(size_t) i + 1] = cs[(size_t) i] + x[(size_t) i] * x[(size_t) i];
            double top = 1.0e-12;
            for (int i = 0; i < n; ++i)
            {
                const int a = std::max (0, i - h), b = std::min (n, i + h);
                e[(size_t) i] = std::sqrt (std::max (0.0, cs[(size_t) b] - cs[(size_t) a]) / (b - a));
                top = std::max (top, e[(size_t) i]);
            }
            for (auto& v : e) v /= top;
            return e;
        }

        // A grunt with its pitch marked.
        struct Source
        {
            std::vector<double> x;         // peak 1, its room and hiss eased down between the sounds
            std::vector<double> f0;        // Hz every 5 ms, filled in where there is no pitch
            std::vector<int> marks;        // one per cycle
            double med = 200.0, voiced = 0.0;
            int hop = 240;
            double pitch (double i) const { return f0[(size_t) std::clamp ((int) (i / hop), 0, (int) f0.size() - 1)]; }
        };

        // YIN candidates per frame, then the smoothest way through them, so a rough voice does not jump octaves.
        inline void trackPitch (Source& s, double sr)
        {
            const int df = std::max (1, (int) (sr / 12000.0)), n = (int) s.x.size();
            const double fs = sr / df;
            std::vector<double> d;
            for (int i = 0; i + df <= n; i += df) { double v = 0.0; for (int j = 0; j < df; ++j) v += s.x[(size_t) (i + j)]; d.push_back (v / df); }
            const int lo = std::max (2, (int) (fs / 900.0)), hi = (int) (fs / 58.0), W = (int) (0.032 * fs), pad = W + hi;
            std::vector<double> p (d.size() + (size_t) (2 * pad), 0.0);
            std::copy (d.begin(), d.end(), p.begin() + pad);
            s.hop = std::max (1, (int) (0.005 * sr));
            const int nf = n / s.hop + 1;
            struct Cand { double f, cost; };
            std::vector<std::vector<Cand>> c ((size_t) nf);
            std::vector<double> cm ((size_t) hi + 2, 1.0);
            const auto e = loudness (s.x, sr);
            for (int t = 0; t < nf; ++t)
            {
                if (e[(size_t) std::min (n - 1, t * s.hop)] < 0.03) continue;
                const double* a = &p[(size_t) (pad + t * s.hop / df - W / 2)];
                double run = 0.0;
                for (int lag = 1; lag <= hi + 1; ++lag)
                {
                    double v = 0.0;
                    for (int j = 0; j < W; ++j) { const double q = a[j] - a[j + lag]; v += q * q; }
                    run += v;
                    cm[(size_t) lag] = run > 1.0e-12 ? v * lag / run : 1.0;
                }
                auto& cc = c[(size_t) t];
                for (int lag = lo; lag <= hi; ++lag)
                    if (cm[(size_t) lag] < 0.38 && cm[(size_t) lag] <= cm[(size_t) lag - 1] && cm[(size_t) lag] < cm[(size_t) lag + 1])
                    {
                        const double y0 = cm[(size_t) lag - 1], y1 = cm[(size_t) lag], y2 = cm[(size_t) lag + 1], den = y0 - 2.0 * y1 + y2;
                        cc.push_back ({ fs / (lag + (den > 1.0e-9 ? clampd (0.5 * (y0 - y2) / den, -1.0, 1.0) : 0.0)), y1 + 0.0022 * lag });   // (a shorter cycle wins a tie)
                    }
                std::sort (cc.begin(), cc.end(), [] (const Cand& q, const Cand& r) { return q.cost < r.cost; });
                if (cc.size() > 6) cc.resize (6);
            }
            // Where the voice lives as a whole: a rough shout has as good a match an octave up and down, moment by moment.
            {
                double centre = 200.0, least = 1.0e30;
                for (double q = 70.0; q < 800.0; q *= 1.03)
                {
                    double sum = 0.0;
                    for (const auto& cc : c)
                    {
                        double b = 0.6;
                        for (const auto& v : cc) b = std::min (b, v.cost + 0.45 * std::abs (std::log2 (v.f / q)));
                        if (! cc.empty()) sum += b;
                    }
                    if (sum < least) { least = sum; centre = q; }
                }
                for (auto& cc : c) for (auto& v : cc) v.cost += 0.22 * std::max (0.0, std::abs (std::log2 (v.f / centre)) - 0.35);
            }
            // the cheapest path
            std::vector<std::vector<int>> from ((size_t) nf);
            std::vector<double> best, now;
            int prev = -1;
            for (int t = 0; t < nf; ++t)
            {
                const auto& cc = c[(size_t) t];
                if (cc.empty()) continue;
                now.assign (cc.size(), 0.0);
                from[(size_t) t].assign (cc.size(), -1);
                for (size_t j = 0; j < cc.size(); ++j)
                {
                    double b = prev < 0 ? 0.0 : 1.0e30;
                    if (prev >= 0)
                        for (size_t i = 0; i < best.size(); ++i)
                        {
                            const double jump = std::min (1.0, std::abs (std::log2 (cc[j].f / c[(size_t) prev][i].f))), v = best[i] + 1.5 * jump / (double) std::min (12, t - prev);
                            if (v < b) { b = v; from[(size_t) t][j] = (int) i; }
                        }
                    now[j] = b + cc[j].cost;
                }
                best = now; prev = t;
            }
            s.f0.assign ((size_t) nf, 0.0);
            std::vector<double> all;
            int heard = 0;
            for (int t = 0; t < nf; ++t) if (e[(size_t) std::min (n - 1, t * s.hop)] >= 0.06) ++heard;
            if (prev >= 0)
            {
                int j = (int) (std::min_element (best.begin(), best.end()) - best.begin());
                for (int t = prev; t >= 0 && j >= 0; --t)
                {
                    if (c[(size_t) t].empty()) continue;
                    const auto& q = c[(size_t) t][(size_t) j];
                    if (q.cost < 0.45) { s.f0[(size_t) t] = q.f; all.push_back (q.f); }
                    j = from[(size_t) t][(size_t) j];
                }
            }
            s.voiced = heard > 0 ? std::min (1.0, (double) all.size() / heard) : 0.0;
            if (! all.empty()) { std::sort (all.begin(), all.end()); s.med = all[all.size() / 2]; }
            int last = -1;
            for (int t = 0; t < nf; ++t)
                if (s.f0[(size_t) t] > 0.0)
                {
                    const double b = s.f0[(size_t) t], a = last < 0 ? b : s.f0[(size_t) last];
                    for (int q = last + 1; q < t; ++q) s.f0[(size_t) q] = a + (b - a) * (q - last) / (t - last);
                    last = t;
                }
            for (int q = last + 1; q < nf; ++q) s.f0[(size_t) q] = last < 0 ? s.med : s.f0[(size_t) last];
        }

        inline bool open (Source& s, const float* x, int n, double sr)
        {
            if (n < (int) (0.05 * sr)) return false;
            s.x.assign (x, x + n);
            Biquad::make (true, 45.0, sr).both (s.x);
            double top = 1.0e-9;
            for (double v : s.x) top = std::max (top, std::abs (v));
            if (top < 1.0e-5) return false;
            for (double& v : s.x) v /= top;
            {   // what lies more than 34 dB under the grunt is its room, not its voice
                const auto e = loudness (s.x, sr);
                double g = 1.0;
                const double k = 1.0 - std::exp (-1.0 / (0.008 * sr));
                for (size_t i = 0; i < s.x.size(); ++i) { const double q = std::min (1.0, e[i] / 0.02); g += (q - g) * k; s.x[i] *= g; }
            }
            trackPitch (s, sr);
            // one mark per cycle, on the same side of the wave all the way
            auto lp = s.x;
            Biquad::make (false, 900.0, sr).both (lp);
            double up = 0.0, dn = 0.0;
            for (double v : lp) { up += v > 0.0 ? v * v * v : 0.0; dn += v < 0.0 ? -v * v * v : 0.0; }
            if (dn > up) for (double& v : lp) v = -v;
            const int len = (int) lp.size();
            auto peak = [&] (int a, int b, double centre, double width)
            {
                int at = std::clamp ((int) centre, 0, len - 1);
                double bv = -1.0e30;
                for (int i = std::max (0, a); i < std::min (len, b); ++i)
                {
                    const double q = (i - centre) / width, v = lp[(size_t) i] * (lp[(size_t) i] > 0.0 ? 1.0 - 0.5 * q * q : 1.0 + 0.5 * q * q);
                    if (v > bv) { bv = v; at = i; }
                }
                return at;
            };
            double T = sr / s.pitch (0.0);
            int m = peak (0, (int) T, 0.5 * T, T);
            while (m < len)
            {
                s.marks.push_back (m);
                T = sr / s.pitch (m);
                m = std::max (m + (int) (0.5 * T) + 1, peak (m + (int) (0.75 * T), m + (int) (1.25 * T) + 1, m + T, 0.25 * T));
            }
            return ! s.marks.empty();
        }

        struct Plan
        {
            double size = 1.0;       // under 1: a longer throat (played slower)
            double pitch = 1.0;      // on top of that, formants kept
            double stretch = 1.0;    // longer or shorter, pitch kept
            double gesture = 0.0;    // how much of the sound type's pitch it follows
            double uAt = 0.0, uLen = 1.0;   // where in the sound type it stands
            const std::vector<throat::Key>* keys = nullptr;
        };

        // The recording, enlarged. f: its pitch afterwards, per sample.
        inline std::vector<double> enlarge (const Source& s, const Plan& p, double sr, Rng& r, std::vector<double>& f)
        {
            const int n = (int) s.x.size(), m = (int) (n * p.stretch) + 1;
            const bool voiced = s.voiced > 0.15;
            std::vector<double> y;
            auto pitchAt = [&] (double u)
            {
                throat::Key k; throat::Mouth mo;
                throat::evalKeys (*p.keys, clampd (p.uAt + p.uLen * u, 0.0, 1.0), k, mo);
                return p.pitch * std::pow (2.0, p.gesture * k.st / 12.0);
            };
            if (! voiced && std::abs (p.stretch - 1.0) < 0.02) y = s.x;
            else
            {
                // the top goes round the grains when its timing is unchanged: every overlap would soften it
                const bool split = std::abs (p.stretch - 1.0) < 0.02;
                std::vector<double> body = s.x, top;
                if (split) { top = s.x; Biquad::make (true, 3500.0, sr).both (top); Biquad::make (false, 3500.0, sr).both (body); }
                y.assign ((size_t) m, 0.0);
                double t = s.marks.front() * p.stretch;
                size_t at = 0;
                while (t < m)
                {
                    const double src = t / p.stretch + (voiced ? 0.0 : 0.004 * sr * r.bip());
                    while (at + 1 < s.marks.size() && std::abs (s.marks[at + 1] - src) <= std::abs (s.marks[at] - src)) ++at;
                    while (at > 0 && std::abs (s.marks[at - 1] - src) < std::abs (s.marks[at] - src)) --at;
                    const int c = s.marks[at];
                    const double T = sr / s.pitch (c), pr = clampd (pitchAt (t / m), 0.3, 2.5);
                    const int L = std::max (8, (int) (T * std::min (1.9, std::pow (pr, -0.6))));
                    const int o = (int) std::lround (t);
                    for (int i = -L; i < L; ++i)
                        if (c + i >= 0 && c + i < n && o + i >= 0 && o + i < m) y[(size_t) (o + i)] += body[(size_t) (c + i)] * (0.5 + 0.5 * std::cos (kPiOno * i / L));
                    t += T / pr;
                }
                if (split) for (int i = 0; i < std::min (n, m); ++i) y[(size_t) i] += 0.8 * top[(size_t) i];
            }
            auto o = throat::resample (y, p.size);
            f.resize (o.size());
            for (size_t i = 0; i < o.size(); ++i) f[i] = s.pitch ((double) i * p.size / p.stretch) * p.size * (voiced ? pitchAt ((double) i / o.size()) : 1.0);
            return o;
        }
    }

    //==========================================================================
    // Renders the whole set. src: your grunts, one after another (null: Auto Voice). False when cancelled.
    inline bool renderNewTakes (const Params& p, const float* src, int srcLen, double sr, unsigned int seed, std::vector<NewTake>& takes, const std::atomic<bool>* cancel)
    {
        using namespace throat;
        const int cr = std::clamp (p.creature, 0, kCreatures - 1), so = std::clamp (p.sound, 0, kSounds - 1), nT = std::clamp (p.takes, 1, kMaxTakes);
        const Gesture& ge = gesture (so);
        auto stop = [cancel] { return cancel != nullptr && cancel->load(); };

        std::vector<grunt::Source> own;
        std::vector<int> ownIdx;
        if (p.source == 1 && src != nullptr && srcLen > 0)
        {
            Grunt g[kMaxGrunts];
            const int c = splitGrunts (src, srcLen, sr, g);
            for (int i = 0; i < c; ++i)
            {
                if (stop()) return false;
                grunt::Source s;
                if (grunt::open (s, src + g[i].start, g[i].end - g[i].start, sr)) { own.push_back (std::move (s)); ownIdx.push_back (i); }
            }
        }

        const double sizeK = (p.size - 50.0) / 50.0, rasp = clampd (p.rasp / 50.0, 0.0, 2.0), breath = clampd (p.breath / 50.0, 0.0, 2.0), body = clampd (p.body / 50.0, 0.0, 2.0);
        const double var = clampd (p.variation / 60.0, 0.0, 1.67), lenScale = std::pow (2.0, (p.length - 50.0) / 50.0 * 0.6);

        Rng set ((uint64_t) seed * 7919ull + (uint64_t) cr * 131ull + (uint64_t) so * 17ull + 29ull);
        auto shuffled = [&set] (int n)
        {
            std::vector<int> v ((size_t) n);
            for (int i = 0; i < n; ++i) v[(size_t) i] = i;
            for (int i = n - 1; i > 0; --i) std::swap (v[(size_t) i], v[(size_t) (set.next() % (uint64_t) (i + 1))]);
            return v;
        };
        const auto byLen = shuffled (nT), byPitch = shuffled (nT);
        const auto byGrunt = shuffled (std::max (1, (int) own.size()));

        takes.assign ((size_t) nT, NewTake());
        for (int i = 0; i < nT; ++i)
        {
            if (stop()) return false;
            Rng r ((uint64_t) seed * 1000003ull + (uint64_t) i * 7919ull + (uint64_t) cr * 31ull + (uint64_t) so * 977ull + 43ull);

            // this take's own body
            Body w = kBody[cr];
            const double wob = std::min (1.0, var);
            w.len *= std::pow (2.0, 0.45 * sizeK) * (1.0 + 0.11 * r.bip() * var);
            w.f0 *= std::pow (2.0, -0.75 * sizeK);
            w.unequal *= 1.0 + 0.5 * r.bip() * wob;
            w.flap *= 1.0 + 0.4 * r.bip() * wob;
            w.twang *= 1.0 + 0.4 * r.bip() * wob;
            w.wet *= 1.0 + 0.6 * r.bip() * wob;
            w.breath *= 1.0 + 0.3 * r.bip() * wob;
            w.len = clampd (w.len, 9.0, 60.0);
            const Knobs kn { 0.35 + 0.65 * rasp + (rasp > 1.0 ? 0.6 * (rasp - 1.0) : 0.0), breath, body };
            const double under = std::max (0.0, w.under * body + (body > 1.0 ? 0.3 * (body - 1.0) : 0.0));

            const double lf = nT == 1 ? 0.5 : (byLen[(size_t) i] + 0.5 + 0.4 * r.bip() * wob) / nT;
            const double pf = nT == 1 ? 0.0 : (byPitch[(size_t) i] + 0.5) / nT * 2.0 - 1.0;
            double D = clampd (ge.lo * std::pow (ge.hi / ge.lo, clampd (lf, 0.0, 1.0)) * lenScale, 0.12, 9.5);
            auto keys = vary (ge.k, wob, r);
            NewTake& T = takes[(size_t) i];
            std::vector<double> a;

            if (own.empty())
            {
                const double st = p.pitch + pf * p.spread / 100.0 * 5.0 + 0.4 * r.bip() * wob;
                a = render (w, kn, keys, D, st, sr, r.next(), cancel);
                if (a.empty() && stop()) return false;
                if (under > 0.02)
                {
                    Body u = w;
                    const bool low = w.underRatio < 1.0;
                    u.f0 *= w.underRatio; u.len *= low ? 1.28 : 0.8; u.nasal = 0.0; u.wet *= 0.5; u.breath *= low ? 0.5 : 1.0; u.top *= 0.6;
                    auto k2 = keys;
                    for (auto& q : k2) { q.st = q.st * 0.8 + 0.5 * r.bip() * wob; q.p *= 1.0 + 0.1 * r.bip() * wob; }
                    auto b = render (u, kn, k2, D * (0.97 + 0.06 * r.uni()), st, sr, r.next(), cancel);
                    if (b.empty() && stop()) return false;
                    const double g = under * rmsOf (a) / std::max (1.0e-9, rmsOf (b));
                    const size_t late = (size_t) ((0.004 + 0.02 * r.uni()) * sr);
                    a.resize (std::max (a.size(), b.size() + late), 0.0);
                    for (size_t q = 0; q < b.size(); ++q) a[q + late] += g * b[q];
                }
                T.f0 = w.f0 * std::pow (2.0, st / 12.0);
            }
            else
            {
                const int gi = byGrunt[(size_t) i % own.size()];
                const auto& s = own[(size_t) gi];
                T.grunt = ownIdx[(size_t) gi];
                const double st = p.pitch + pf * p.spread / 100.0 * 7.0 + 0.6 * r.bip() * wob;
                grunt::Plan pl;
                pl.keys = &keys;
                pl.size = clampd (17.5 / w.len, 0.36, 1.7);
                const double want = 1.45 * w.f0 * std::pow (2.0, st / 12.0);
                if (s.voiced > 0.15)
                {
                    pl.pitch = clampd (want / (s.med * pl.size), 0.42, 1.45);
                    pl.size = clampd (pl.size * clampd (std::sqrt (want / (s.med * pl.size * pl.pitch)), 0.8, 1.25), 0.36, 1.9);   // out of reach: the body gives a little
                }
                const double nat = s.x.size() / pl.size / sr;
                const bool quick = so == 1 || so == 3;
                pl.stretch = s.voiced > 0.15 ? clampd (D / nat, quick ? 0.7 : 0.8, quick ? 1.15 : 1.5) * std::pow (lenScale, 0.3) : 1.0;
                if (std::abs (pl.stretch - 1.0) < 0.08) pl.stretch = 1.0;
                double L = nat * pl.stretch;
                if (L > D) { if (quick) D = std::max (D, std::min (L, 0.75 * lenScale)); else D = std::min (9.5, L + 0.05); L = std::min (L, D); }
                // where it stands: a roar has a breath before it, a creature rises before it speaks
                const double at = so == 0 ? std::max (0.0, 0.96 * D - L) : (so == 4 ? std::min (0.17 * D, D - L) : (so == 5 ? std::min (0.12 * D, D - L) : 0.0));
                pl.uAt = at / D; pl.uLen = L / D; pl.gesture = 0.45;
                std::vector<double> f;
                auto y = grunt::enlarge (s, pl, sr, r, f);
                if (stop()) return false;
                y.resize ((size_t) std::min ((double) y.size(), L * sr));
                {   // cut in the middle: let it die away
                    const int fo = std::min ((int) y.size(), (int) ((nat * pl.stretch > L + 0.01 ? 0.09 : 0.01) * sr));
                    for (int q = 0; q < fo; ++q) y[y.size() - 1 - (size_t) q] *= smooth ((double) q / fo);
                }
                const auto e = grunt::loudness (y, sr);

                // the false folds flap at a fraction of its own pitch
                {
                    const double depth = clampd (0.85 * w.flap * (0.15 + 0.85 * rasp), 0.0, 0.95), k = 1.0 - std::exp (-2.0 * kPiOno * 9.0 / sr);
                    double ph = r.uni(), nz = 0.0, want2 = r.gauss();
                    int left = 0;
                    for (size_t q = 0; q < y.size(); ++q)
                    {
                        if (--left <= 0) { left = (int) (0.05 * sr); want2 = r.gauss(); }
                        nz += (want2 - nz) * k;
                        ph += f[q] * w.flapRatio * (1.0 + 0.12 * nz) / sr;
                        const double c = 0.5 - 0.5 * std::cos (2.0 * kPiOno * ph), op = c * std::sqrt (c);
                        y[q] *= 1.0 - depth * clampd (0.55 + 0.35 * nz, 0.0, 1.0) * std::min (1.0, 1.6 * e[q]) * (1.0 - op);
                    }
                }
                // the sound type leans on its loudness
                for (size_t q = 0; q < y.size(); ++q)
                {
                    throat::Key k; throat::Mouth mo;
                    if (q % 64 == 0) { evalKeys (keys, pl.uAt + pl.uLen * q / (double) y.size(), k, mo); T.gain = 0.55 + 0.45 * std::min (1.0, k.p / (so == 5 ? 0.45 : 1.0)); }
                    y[q] *= T.gain;
                }

                // the throat follows it, and goes on where it ends
                const int nk = std::clamp ((int) (D / 0.025), 24, 240);
                std::vector<throat::Key> k2;
                for (int q = 0; q <= nk; ++q)
                {
                    const double t = D * q / nk, in = (t - at) * sr;
                    throat::Key k; throat::Mouth mo;
                    evalKeys (keys, t / D, k, mo);
                    int mouth = k.p > 0.8 ? mRoar : (k.p > 0.4 ? mAh : (k.air > 0.6 ? mRest : mOh));
                    k.t = (double) q / nk; k.p *= 0.72;
                    if (in >= 0.0 && in < (double) y.size())
                    {
                        // where the grunt is loud the throat does what it does; where it is quiet or over, the sound type goes on
                        const double ee = e[(size_t) in], hold = smooth (ee / 0.16), own12 = 12.0 * std::log2 (std::max (20.0, f[(size_t) in]) / (1.45 * w.f0));
                        const double pp = std::min (1.15, 1.2 * std::pow (ee, 0.7));
                        k.st += ((clampd (own12, -14.0, 14.0) - 3.0) - k.st) * hold;
                        k.rough += (0.45 + 0.5 * pp - k.rough) * hold;
                        k.air += (std::max (0.03, 0.5 - 0.45 * pp) - k.air) * hold;
                        k.p += (pp - k.p) * hold;
                        if (hold > 0.5) mouth = pp > 0.6 ? mRoar : (pp > 0.25 ? mAh : mOh);
                    }
                    k.mouth = mouth;
                    if (q == 0 || q == nk) k.p = 0.0;
                    k2.push_back (k);
                }
                auto b = render (w, kn, k2, D, 0.0, sr, r.next(), cancel);
                if (b.empty() && stop()) return false;
                auto dark = b;
                grunt::Biquad::make (false, 900.0, sr).both (dark);
                const size_t o0 = (size_t) (at * sr);
                double eb = 1.0e-12, ey = 0.0;
                for (size_t q = 0; q < y.size(); ++q) { ey += y[q] * y[q]; if (q + o0 < dark.size()) eb += dark[q + o0] * dark[q + o0]; }
                const double g = std::sqrt (ey / eb) * clampd (0.18 + under, 0.0, 1.1) * (body < 1.0 ? 0.3 + 0.7 * body : 1.0), gOut = std::sqrt (ey / eb) * 0.75;
                a.assign (std::max (b.size(), o0 + y.size()), 0.0);
                double in = 0.0;
                const double inK = 1.0 - std::exp (-1.0 / (0.02 * sr));
                for (size_t q = 0; q < b.size(); ++q)
                {
                    const double want3 = q >= o0 && q - o0 < e.size() ? smooth (e[q - o0] / 0.16) : 0.0;
                    in += (want3 - in) * inK;
                    a[q] = in * g * dark[q] + (1.0 - in) * gOut * b[q];
                }
                for (size_t q = 0; q < y.size(); ++q) a[o0 + q] += y[q];
                T.f0 = s.voiced > 0.15 ? s.med * pl.size * pl.pitch : want;
            }

            // rumble out, a little heat, the level
            grunt::Biquad::make (true, own.empty() ? 110.0 : 45.0, sr).run (a);
            double pk = 1.0e-9;
            for (double v : a) pk = std::max (pk, std::abs (v));
            const double drive = (own.empty() ? 2.6 : 1.7) * (0.7 + 0.3 * rasp);
            double dc = 0.0;
            const double dk = 1.0 - std::exp (-2.0 * kPiOno * 32.0 / sr);
            for (double& v : a) { const double x = v / pk * drive, y = x > 0.0 ? std::tanh (x) : std::tanh (1.15 * x) / 1.08; dc += dk * (y - dc); v = y - dc; }
            pk = 1.0e-9;
            for (double v : a) pk = std::max (pk, std::abs (v));
            size_t end = a.size();
            while (end > 64 && std::abs (a[end - 1]) < 0.0015 * pk) --end;   // no dead air after it
            a.resize (end);
            const size_t fi = std::min (end, (size_t) (0.002 * sr)), fo = std::min (end, (size_t) (0.03 * sr));
            for (size_t q = 0; q < fi; ++q) a[q] *= (double) q / fi;
            for (size_t q = 0; q < fo; ++q) a[end - 1 - q] *= (double) q / fo;
            // As loud as Ono 1: the sound type's peak, or less where the take is dense (its loud 50 ms steps at most 11 dB under that peak).
            double loud = 0.0;
            {
                const size_t B = (size_t) (0.05 * sr);
                std::vector<double> e;
                for (size_t q = 0; q < a.size(); q += B) { double m = 0.0; const size_t z = std::min (a.size(), q + B); for (size_t j = q; j < z; ++j) m += a[j] * a[j]; e.push_back (m / B); }
                const double top = *std::max_element (e.begin(), e.end());
                int c = 0;
                for (double v : e) if (v > 0.1 * top) { loud += v; ++c; }
                loud = std::sqrt (loud / std::max (1, c));
            }
            T.gain = kSound[so].level / std::max (pk, loud / 0.28);
            T.audio.resize (end);
            for (size_t q = 0; q < end; ++q) T.audio[q] = (float) (a[q] * T.gain);
            T.seconds = (double) end / sr;
        }
        return true;
    }
}
