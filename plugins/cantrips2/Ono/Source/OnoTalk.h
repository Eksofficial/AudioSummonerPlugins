#pragma once

// ONO: TALK, the seventh sound (plain C++17, no JUCE; offline only). A creature speaks a language that never was.
//
// The creature gives the body (throat::kBody), the tongue gives the vowels and hisses (OnoTongues.h).
//   * Your Voice: the line stays your recording. Its mouth is replaced (each syllable's vowel and every hiss by the
//     language's), its syllables are put in another order, so nobody hears your words, and it goes through the
//     creature's throat as a grunt does: a longer tube, pitch moved cycle by cycle, the growl, the simulated throat underneath.
//   * Auto Voice: the simulated throat speaks a line it makes up.
//   * Retro: Tongues as it was; without a recording it speaks a made-up line too.

#include "OnoTake.h"
#include "OnoTongues.h"

namespace ono::talk
{
    using throat::Key;   // (OnoVoice.h has a Key of its own)

    struct Params
    {
        int creature = 3, tongue = 2, source = 0, takes = 8;
        bool retro = false;
        double size = 50, pitch = 0, lilt = 50, mumble = 30, rasp = 50, chirp = 0, variation = 60, breath = 50, body = 50;
    };

    //==========================================================================
    // A made-up line: how loud, how high, voiced or not, in the shape analyse() gives, so one planner serves both.
    inline void inventLine (Analysis& A, const Engine& E, Rng& r)
    {
        constexpr double hz = 120.0;
        A = {};
        A.hop = 0.005; A.nb = E.nb; A.f0med = hz; A.voicedFrac = 0.7;
        // fn (place 0..1, loudness, voice): one stretch of the line; st0 to st1: its pitch
        auto add = [&] (double seconds, double st0, double st1, auto fn)
        {
            const int n = std::max (1, (int) (seconds / A.hop));
            for (int i = 0; i < n; ++i)
            {
                const double x = (i + 0.5) / n;
                double a = 0.0, v = 0.0;
                fn (x, a, v);
                A.amp.push_back ((float) a);
                A.voice.push_back ((float) v);
                A.f0.push_back ((float) (hz * std::pow (2.0, (st0 + (st1 - st0) * x) / 12.0)));
            }
        };
        const int phrases = 1 + (int) (r.uni() * 2.6);
        const bool asks = r.uni() < 0.25;
        for (int p = 0; p < phrases; ++p)
        {
            const int count = 3 + (int) (r.uni() * 5.0), stress = (int) (r.uni() * count * 0.8);
            for (int s = 0; s < count; ++s)
            {
                const bool last = s == count - 1, strong = s == stress || (s > stress && (s - stress) % 3 == 0);
                const double u = (double) s / (count - 1), st = 3.0 - 6.0 * u + (strong ? 2.6 : 0.0) + r.bip();
                const double move = last ? (asks && p == phrases - 1 ? 6.0 : -3.5) : -0.6;
                const double loud = (strong ? 1.0 : 0.66) * (1.0 - 0.25 * u) * (0.9 + 0.2 * r.uni()), c = r.uni();
                if (c < 0.34)        // a hiss
                    add (0.055 + 0.05 * r.uni(), st, st, [&] (double x, double& a, double&) { a = loud * 0.22 * std::sin (kPiOno * x); });
                else if (c < 0.62)   // a stop and its burst
                {
                    add (0.045 + 0.03 * r.uni(), st, st, [] (double, double& a, double&) { a = 0.012; });
                    add (0.016, st, st, [&] (double x, double& a, double&) { a = loud * 0.35 * (1.0 - x); });
                }
                else                 // a hum
                    add (0.045 + 0.03 * r.uni(), st - 1.0, st - 1.0, [&] (double, double& a, double& v) { a = loud * 0.30; v = 0.9; });
                add ((strong ? 0.155 : 0.105) * (last ? 1.6 : 1.0) * (0.85 + 0.35 * r.uni()), st, st + move, [&] (double x, double& a, double& v)
                {
                    a = loud * smooth (x / 0.2) * smooth (0.15 + 0.85 * std::min (1.0, (1.0 - x) / (last ? 0.55 : 0.3)));
                    v = 1.0;
                });
            }
            if (p + 1 < phrases) add (0.22 + 0.2 * r.uni(), 0.0, 0.0, [] (double, double&, double&) {});
        }
        add (0.03, 0.0, 0.0, [] (double, double&, double&) {});
        A.nf = (int) A.amp.size();
        A.dur = A.nf * A.hop;
        A.f0fill = A.f0;
    }

    // The seed of take i's made-up line: with Variation at 0 every take says the same.
    inline Rng lineRng (unsigned int seed, int tongue, double variation, int i)
    {
        return Rng (((uint64_t) seed * 7919ull + (uint64_t) tongue * 131ull + 17ull) * 13ull + (variation > 2.0 ? (uint64_t) i * 101ull : 0ull) + 9ull);
    }

    // The throat's nearest mouth to a vowel.
    inline int mouthOf (const std::array<float, 4>& F)
    {
        using namespace throat;
        static const struct { double f1, f2; int mouth; } table[] = { { 740, 1120, mAh }, { 640, 1750, mAeh }, { 560, 860, mOh }, { 320, 900, mOo }, { 330, 2150, mSnarl }, { 500, 1500, mRest } };
        double best = 1.0e9;
        int m = mRest;
        for (const auto& q : table)
        {
            const double d = std::abs (std::log2 (F[0] / q.f1)) + 1.2 * std::abs (std::log2 (F[1] / q.f2));
            if (d < best) { best = d; m = q.mouth; }
        }
        return m;
    }

    //==========================================================================
    // Your line, ready to be spoken again: the part analyse() keeps, and one mark per cycle (every 5.5 ms where there is no voice).
    struct Line
    {
        std::vector<double> x;
        std::vector<int> marks;
        Analysis A;
        int frame (double sample, double sr) const { return std::clamp ((int) (sample / sr / A.hop), 0, A.nf - 1); }
        bool voiced (int k) const { return A.voice[(size_t) k] > 0.35f; }
        double period (int k, double sr) const { return voiced (k) ? sr / std::max (60.0f, A.f0fill[(size_t) k]) : 0.0055 * sr; }
    };

    inline bool openLine (const Engine& E, const float* src, int len, Line& l)
    {
        if (src == nullptr || len <= 0 || ! analyse (E, src, len, l.A)) return false;
        const double sr = E.sr;
        const int blk = std::max (8, (int) (0.01 * sr));   // (where analyse() started)
        std::vector<double> e;
        for (int i = 0; i + blk <= len; i += blk) { double s = 0.0; for (int j = 0; j < blk; ++j) s += (double) src[i + j] * src[i + j]; e.push_back (std::sqrt (s / blk)); }
        const double top = *std::max_element (e.begin(), e.end());
        int b = 0;
        while (b + 1 < (int) e.size() && e[(size_t) b] < top * 0.008) ++b;
        const int from = std::max (0, (b - 1) * blk), n = std::min (len - from, (int) std::lround (l.A.dur * sr));
        l.x.assign (src + from, src + from + n);
        double pk = 1.0e-9;
        for (double v : l.x) pk = std::max (pk, std::abs (v));
        for (double& v : l.x) v /= pk;

        auto lp = l.x;
        grunt::Biquad::make (false, 900.0, sr).both (lp);
        double up = 0.0, dn = 0.0;
        for (double v : lp) { up += v > 0.0 ? v * v * v : 0.0; dn += v < 0.0 ? -v * v * v : 0.0; }
        if (dn > up) for (double& v : lp) v = -v;
        for (int m = 0; m < n;)
        {
            l.marks.push_back (m);
            const int k = l.frame (m, sr);
            const double T = l.period (k, sr);
            int at = m + (int) T;
            if (l.voiced (k))
            {
                double best = -1.0e30;
                for (int i = m + (int) (0.75 * T); i < std::min (n, m + (int) (1.25 * T) + 1); ++i)
                {
                    const double q = (i - m - T) / (0.25 * T), v = lp[(size_t) i] * (lp[(size_t) i] > 0.0 ? 1.0 - 0.5 * q * q : 1.0 + 0.5 * q * q);
                    if (v > best) { best = v; at = i; }
                }
            }
            m = std::max (m + (int) (0.5 * T) + 1, at);
        }
        return ! l.marks.empty();
    }

    // Replaces the line's mouth with the language's, moment by moment: the difference between the two spectra is put on
    // your recording, so its pulses and its breath stay. whisper: how much of it loses its voice.
    inline std::vector<double> newMouth (const Engine& E, const Line& l, const tongues::TonguePerf& P, const tongues::Lang& L, double whisper, Rng& r, const std::atomic<bool>* cancel)
    {
        const Analysis& A = l.A;
        const int M = E.sr > 60000.0 ? (E.sr > 120000.0 ? 4096 : 2048) : 1024, H = M / 4, n = (int) l.x.size();
        Fft fft;
        fft.init (M);
        std::vector<Fft::C> X ((size_t) M);
        std::vector<double> y ((size_t) (n + 2 * M), 0.0), win ((size_t) M), vowel ((size_t) E.nb), target ((size_t) E.nb), hiss ((size_t) E.nb), g ((size_t) (M / 2 + 1));
        for (int i = 0; i < M; ++i) win[(size_t) i] = 0.5 - 0.5 * std::cos (2.0 * kPiOno * (i + 0.5) / M);
        VoiceCfg nose;
        nose.nasal = L.nasal;
        for (int c = 0; c < n + H; c += H)
        {
            if (cancel != nullptr && cancel->load()) return {};
            const int k = l.frame (c, E.sr), cons = P.consAt[(size_t) k];
            for (int i = 0; i < M; ++i) { const int q = c - M / 2 + i; X[(size_t) i] = q >= 0 && q < n ? l.x[(size_t) q] * win[(size_t) i] : 0.0; }
            fft.run (X.data(), false);
            const auto& F = P.formant[(size_t) k];
            const double Fd[4] = { F[0], F[1], F[2], F[3] };
            humanEnv (E, Fd, vowel.data());
            shapeEnv (E, vowel.data(), target.data(), 1.0, 0.0, nose);
            if (cons >= 0)
                for (int b = 0; b < E.nb; ++b)
                {
                    const double hz = b * E.sr / E.N, q = (hz - L.cons[cons].fc) / L.cons[cons].bw;
                    hiss[(size_t) b] = (L.cons[cons].gain * 1.4 / (1.0 + q * q) - (hz < 500.0 ? 12.0 : 0.0)) * 0.11512925;
                }
            const float* own = &A.ln[(size_t) k * (size_t) A.nb];
            const double w = smooth ((A.voice[(size_t) k] - 0.25) / 0.45), depth = cons >= 0 ? 1.0 : 0.15 + 0.85 * w;   // a hiss too soft for the planner stays yours
            // the difference; its average over speech (200 to 5000 Hz) is level, not mouth
            double mean = 0.0;
            int count = 0;
            for (int b = 0; b <= M / 2; ++b)
            {
                const double pos = std::min (E.nb - 1.001, (double) b * E.N / M), hz = b * E.sr / M;
                const size_t i = (size_t) pos;
                const double a = pos - (double) i;
                double t = target[i] * (1.0 - a) + target[i + 1] * a;
                if (cons >= 0) t = w * t + (1.0 - w) * (hiss[i] * (1.0 - a) + hiss[i + 1] * a);
                g[(size_t) b] = t - (own[i] * (1.0 - a) + own[i + 1] * a);
                if (hz > 200.0 && hz < 5000.0) { mean += g[(size_t) b]; ++count; }
            }
            mean /= std::max (1, count);
            for (int b = 0; b <= M / 2; ++b)
            {
                const double hz = b * E.sr / M, top = 1.0 - smooth ((hz - 4200.0) / 1800.0) * w, low = smooth ((hz - 90.0) / 120.0);
                Fft::C v = X[(size_t) b] * std::exp (clampd (g[(size_t) b] - mean, -2.3, 2.1) * depth * top * low);
                const double turn = r.uni();
                if (whisper > 0.0) v = v * (1.0 - whisper) + std::polar (std::abs (v) * whisper, 2.0 * kPiOno * turn);
                X[(size_t) b] = v;
                if (b > 0 && b < M / 2) X[(size_t) (M - b)] = std::conj (v);
            }
            fft.run (X.data(), true);
            for (int i = 0; i < M; ++i) { const int q = c + M / 2 + i; if (q >= 0 && q < (int) y.size()) y[(size_t) q] += X[(size_t) i].real() * win[(size_t) i] / 1.5; }
        }
        return { y.begin() + M, y.begin() + M + n };
    }

    // The syllables in another order, with as few old neighbours as it can.
    inline std::vector<int> shuffled (int n, Rng& r)
    {
        std::vector<int> v ((size_t) n);
        for (int i = 0; i < n; ++i) v[(size_t) i] = i;
        auto best = v;
        for (int tries = 0, least = n + 1; tries < 40 && least > 0; ++tries)
        {
            for (int i = n - 1; i > 0; --i) std::swap (v[(size_t) i], v[(size_t) (r.next() % (uint64_t) (i + 1))]);
            int old = 0;
            for (int i = 0; i + 1 < n; ++i) old += v[(size_t) i + 1] == v[(size_t) i] + 1;
            if (old < least) { least = old; best = v; }
        }
        return best;
    }

    //==========================================================================
    // Renders the set. line: your recording (null: a made-up line). False when cancelled, or when the line holds no sound.
    inline bool renderTalk (const Params& p, const float* line, int lineLen, double sr, unsigned int seed, std::vector<NewTake>& takes, const std::atomic<bool>* cancel)
    {
        using namespace throat;
        auto stop = [cancel] { return cancel != nullptr && cancel->load(); };
        const bool own = p.source == 1 && line != nullptr && lineLen > 0;
        const int nT = std::clamp (p.takes, 1, kMaxTakes), cr = std::clamp (p.creature, 0, kCreatures - 1), tg = std::clamp (p.tongue, 0, tongues::kLanguages - 1);
        Engine E;
        E.init (sr);

        tongues::Params tp;
        tp.language = tg; tp.takes = nT; tp.size = p.size; tp.pitch = p.pitch; tp.lilt = p.lilt; tp.mumble = p.mumble; tp.rasp = p.rasp; tp.chirp = p.chirp; tp.variety = p.variation;
        if (p.retro)
        {
            std::vector<tongues::Take> old;
            if (! tongues::renderTakes (tp, own ? line : nullptr, own ? lineLen : 0, sr, seed, old, cancel,
                                        [&] (int i, Analysis& A) { Rng r = lineRng (seed, tg, p.variation, i); inventLine (A, E, r); })) return false;
            takes.assign (old.size(), NewTake());
            for (size_t i = 0; i < old.size(); ++i) { takes[i].audio = std::move (old[i].audio); takes[i].seconds = old[i].seconds; takes[i].f0 = old[i].f0; }
            return true;
        }

        const auto& L = tongues::kLang[tg];
        Line l;
        if (own && ! openLine (E, line, lineLen, l)) return false;
        const Analysis& A = l.A;
        const double sizeK = (p.size - 50.0) / 50.0, rasp = clampd (p.rasp / 50.0, 0.0, 2.0), var = clampd (p.variation / 100.0, 0.0, 1.0), bodyK = clampd (p.body / 50.0, 0.0, 2.0);
        const double whisper = tg == 5 ? 0.75 : 0.0;   // Spirit
        const Knobs kn { 0.35 + 0.65 * rasp, clampd (p.breath / 50.0, 0.0, 2.0), bodyK };

        takes.assign ((size_t) nT, NewTake());
        for (int i = 0; i < nT; ++i)
        {
            if (stop()) return false;
            const uint64_t base = (uint64_t) seed * 7919ull + (uint64_t) tg * 131ull + (uint64_t) cr * 7ull + 17ull;
            Rng shared (base), mine (base * 1000003ull + (uint64_t) i * 7919ull + 11ull), pick (base ^ (0x9E3779B97F4A7C15ull * (uint64_t) (i + 1))), wan (base + (uint64_t) i * 31ull + 5ull);
            Rng r (base * 31ull + (uint64_t) i * 977ull + 3ull);
            if (! own) { Rng q = lineRng (seed, tg, p.variation, i); inventLine (l.A, E, q); }

            Body w = kBody[cr];
            w.len = clampd (w.len * std::pow (2.0, 0.45 * sizeK) * (1.0 + 0.05 * r.bip() * var), 7.0, 60.0);
            w.f0 *= std::pow (2.0, -0.75 * sizeK);
            const double pace = L.pace * (0.85 + 0.15 * std::sqrt (w.len / 17.5));   // big ones take their time
            const double D = clampd (A.dur * pace * (1.0 + 0.06 * r.bip() * var), 0.12, 9.5);
            tongues::TonguePerf P (E, A, L, tp, D, shared, mine, pick, wan);
            const double yours = std::max (60.0, A.f0med);
            // your pitch and the creature's meet half way
            const double centre = (own ? w.f0 * std::sqrt (1.05 * yours / 120.0) : 1.05 * w.f0) * std::pow (2.0, (p.pitch + 0.35 * r.bip() * var) / 12.0);

            // the throat's own performance of the line
            auto performed = [&] (double push)
            {
                std::vector<Key> keys;
                const int nk = std::max (8, (int) (D / 0.0125));
                for (int q = 0; q <= nk; ++q)
                {
                    Frame f;
                    P.frame (D * q / nk, f);
                    const size_t k = (size_t) std::round (P.srcPos (D * q / nk));
                    const int cons = P.consAt[k];
                    Key K {};
                    K.t = (double) q / nk;
                    if (own) K.p = std::min (1.05, push * std::pow (f.amp, 0.6)) * (f.voice > 0.5 ? 1.0 : 0.75);
                    else     K.p = push * (0.80 + 0.22 * f.amp) * (f.voice > 0.5 ? 1.0 : 0.8);   // the folds only speak well when pushed; the loudness comes afterwards
                    K.st = 12.0 * std::log2 (std::max (0.2, f.f0 / yours) * centre / w.f0) - 2.9 - 2.2 * (K.p - 0.7);   // (render() raises the pitch by the same)
                    K.rough = 0.15 + 0.55 * f.amp;
                    K.air = 0.04 + 0.9 * (1.0 - f.voice) + 0.5 * whisper;
                    if (f.amp < 0.03) K.mouth = mShut;
                    else if (cons >= 0) K.mouth = L.cons[cons].fc > 2600.0 ? mSnarl : mOo;
                    else if (! own && f.amp < 0.33 && f.voice > 0.6 && P.chirpK < 0.3) K.mouth = mShut;   // a hum
                    else K.mouth = mouthOf (P.formant[k]);
                    if (q == 0 || q == nk) K.p = 0.0;
                    keys.push_back (K);
                }
                return keys;
            };

            std::vector<double> a;
            if (! own)
            {
                a = throat::render (w, kn, performed (0.86), D, 0.0, sr, r.next(), cancel);
                if (a.empty()) return false;
                if (w.under * bodyK > 0.02)
                {
                    Body u = w;
                    const bool low = w.underRatio < 1.0;
                    u.f0 *= w.underRatio; u.len *= low ? 1.28 : 0.8; u.nasal = 0.0; u.breath *= 0.5; u.top *= 0.6;
                    const auto b = throat::render (u, kn, performed (0.8), D, 0.0, sr, r.next(), cancel);
                    if (b.empty()) return false;
                    const double g = 0.7 * w.under * bodyK * rmsOf (a) / std::max (1.0e-9, rmsOf (b));
                    const size_t late = (size_t) (0.008 * sr);
                    a.resize (std::max (a.size(), b.size() + late), 0.0);
                    for (size_t q = 0; q < b.size(); ++q) a[q + late] += g * b[q];
                }
                const auto e = grunt::loudness (a, sr);
                const double k = 1.0 - std::exp (-1.0 / (0.004 * sr));
                double sm = 0.0;
                Frame f;
                for (size_t q = 0; q < a.size(); ++q)
                {
                    if (q % 32 == 0) P.frame (std::min (D, q / sr), f);
                    sm += (std::min (6.0, std::pow (f.amp, 0.9) / std::max (0.12, std::pow (e[q], 0.8))) - sm) * k;
                    a[q] *= sm;
                }
            }
            else
            {
                const auto z = newMouth (E, l, P, L, whisper, r, cancel);
                if (z.empty()) return false;
                const int nS = P.syllables(), n = (int) z.size();
                Rng mix (base * 17ull + (var > 0.02 ? (uint64_t) i * 1009ull : 0ull) + 1ull);
                const auto order = shuffled (nS, mix);
                auto startOf = [&] (int s) { return P.sylStart[(size_t) order[(size_t) s]] * A.hop * sr; };
                std::vector<double> cut ((size_t) nS + 1, 0.0);
                for (int s = 0; s < nS; ++s) cut[(size_t) s + 1] = cut[(size_t) s] + (P.sylEnd[(size_t) order[(size_t) s]] - P.sylStart[(size_t) order[(size_t) s]]) * A.hop * sr;

                // written 'size' times too fast and too high, then played at that speed: the longer throat
                const double size = clampd (17.0 / w.len, 0.40, 1.75), all = std::max (1.0, cut.back());
                const int m = (int) (D * sr * size);
                std::vector<double> y ((size_t) m + 1, 0.0);
                int syl = 0;
                size_t at = 0;
                for (double t = 0.0; t < m;)
                {
                    const double now = t / m * D, along = t * all / m;
                    Frame f;
                    P.frame (now, f);
                    while (syl + 1 < nS && along >= cut[(size_t) syl + 1]) ++syl;
                    double s = std::min (n - 1.0, startOf (syl) + along - cut[(size_t) syl]);
                    if (P.chirpK >= 0.3)   // a blip is the heart of one of your syllables, held; the line's own beat says when
                    {
                        const double pos = P.srcPos (now);
                        const int here = P.sylOf[(size_t) std::round (pos)], heart = P.nuclei[(size_t) order[(size_t) here]];
                        int a0 = heart, a1 = heart;
                        while (a0 > 0 && heart - a0 < 8 && A.voice[(size_t) a0 - 1] > 0.5f) --a0;
                        while (a1 + 1 < A.nf && a1 - heart < 14 && A.voice[(size_t) a1 + 1] > 0.5f) ++a1;
                        s = clampd (a0 + pos - P.sylStart[(size_t) here], a0, a1) * A.hop * sr;
                    }
                    const int k = l.frame (s, sr);
                    const bool voiced = l.voiced (k);
                    if (! voiced) s += 0.005 * sr * r.bip();   // a hiss read twice must not ring
                    while (at + 1 < l.marks.size() && std::abs (l.marks[at + 1] - s) <= std::abs (l.marks[at] - s)) ++at;
                    while (at > 0 && std::abs (l.marks[at - 1] - s) < std::abs (l.marks[at] - s)) --at;
                    const double T = l.period (k, sr), pr = voiced ? clampd (centre * f.f0 / yours * T / (sr * size), 0.35, 2.6) : 1.0;
                    double g = 1.0;
                    if (P.chirpK > 0.001) g = std::min (4.0, f.amp / std::max (0.05, std::pow (std::max (1.0e-4, A.amp[(size_t) k] / P.ampPeak), 0.85)));
                    const int G = std::max (8, (int) (T * std::min (1.9, std::pow (pr, -0.6)))), c = l.marks[at], o = (int) std::lround (t);
                    for (int q = -G; q < G; ++q)
                        if (c + q >= 0 && c + q < n && o + q >= 0 && o + q < m) y[(size_t) (o + q)] += g * z[(size_t) (c + q)] * (0.5 + 0.5 * std::cos (kPiOno * q / G));
                    t += T / pr;
                }
                a = throat::resample (y, size);
                if (stop()) return false;
                const auto e = grunt::loudness (a, sr);
                {   // the false folds: the growl
                    const double depth = clampd (0.85 * w.flap * (0.05 + 0.70 * rasp), 0.0, 0.95), k = 1.0 - std::exp (-2.0 * kPiOno * 9.0 / sr);
                    double ph = r.uni(), nz = 0.0, want = r.gauss(), hz = centre;
                    int left = 0;
                    Frame f;
                    for (size_t q = 0; q < a.size(); ++q)
                    {
                        if (q % 64 == 0) { P.frame (std::min (D, q / sr), f); hz = centre * f.f0 / yours; }
                        if (--left <= 0) { left = (int) (0.05 * sr); want = r.gauss(); }
                        nz += (want - nz) * k;
                        ph += hz * w.flapRatio * (1.0 + 0.12 * nz) / sr;
                        const double c = 0.5 - 0.5 * std::cos (2.0 * kPiOno * ph);
                        a[q] *= 1.0 - depth * clampd (0.5 + 0.35 * nz, 0.0, 1.0) * std::min (1.0, 1.6 * e[q]) * f.voice * (1.0 - c * std::sqrt (c));
                    }
                }
                const double under = std::min (0.6, (0.10 + w.under) * bodyK * (whisper > 0.0 ? 0.3 : 1.0));
                if (under > 0.02 && w.len > 18.0)   // a big chest underneath
                {
                    auto b = throat::render (w, kn, performed (0.8), D, 0.0, sr, r.next(), cancel);
                    if (b.empty()) return false;
                    grunt::Biquad::make (false, 800.0, sr).both (b);
                    b.resize (a.size(), 0.0);
                    for (size_t q = 0; q < b.size(); ++q) b[q] *= smooth (e[q] / 0.2);
                    const double g = under * rmsOf (a) / std::max (1.0e-9, rmsOf (b));
                    for (size_t q = 0; q < b.size(); ++q) a[q] += g * b[q];
                }
            }

            // rumble out, a little heat, soft ends, the level of Tongues (about -20 dBFS rms, never over -1 dBFS)
            grunt::Biquad::make (true, own ? 45.0 : 80.0, sr).run (a);
            double pk = 1.0e-9;
            for (double v : a) pk = std::max (pk, std::abs (v));
            const double drive = (own ? 1.1 : 1.8) * (0.7 + 0.3 * rasp) * (1.0 + 0.8 * L.sat);
            for (double& v : a) v = std::tanh (v / pk * drive);
            const size_t fo = std::min (a.size(), (size_t) (0.02 * sr)), fi = fo / 8;
            for (size_t q = 0; q < fo; ++q) a[a.size() - 1 - q] *= (double) q / fo;
            for (size_t q = 0; q < fi; ++q) a[q] *= (double) q / fi;
            pk = 1.0e-9;
            for (double v : a) pk = std::max (pk, std::abs (v));
            NewTake& T = takes[(size_t) i];
            T.gain = std::min (0.1 / std::max (1.0e-9, rmsOf (a)), 0.9 / pk);
            T.audio.resize (a.size());
            for (size_t q = 0; q < a.size(); ++q) T.audio[q] = (float) (a[q] * T.gain);
            T.seconds = (double) a.size() / sr;
            T.f0 = centre;
        }
        return true;
    }
}
