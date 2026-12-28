#pragma once

// Aether, Listen (1.24.0): reads the chord that just sounded, for Chord mode's note columns (plain C++, no JUCE).
//
//  * Ear: the last 4 seconds of the input (mid, or side while the channels are out of phase) at about 24 kHz. The audio thread
//    writes, a worker thread copies it out. No locks: a sample that is overwritten while it is read only makes a tick in the copy.
//  * hear(): runs on a worker thread, NEVER on the audio thread (it allocates and takes some tens of milliseconds).
//    It takes the longest quiet-of-hits stretch of the last seconds, finds the peaks of its spectrum, measures how far the
//    instrument is off A = 440, and scores every small set of notes that makes a known chord by how well the notes' own harmonics
//    and the sums and differences distortion makes of them explain the peaks. Below a level, or with a poor or an undecided score,
//    it says so and gives no notes.
//  * The notes come as root, fifth, third (or the note in its place), like the defaults and the presets, so a move set for the
//    third stays on the third. sure = false: the note's name is likely right, but its octave is a guess.
// The rates in tests/t_listen.cpp are for synthetic chords: they say nothing about a real guitar and amp.

#include "AetherEngine.h"
#include <atomic>
#include <memory>

namespace aether
{
    class Ear
    {
    public:
        static constexpr int kSize = 1 << 17;      // 4 s fit at any rate (24 to 27.6 kHz)
        Ear() : ring (new std::atomic<float>[(size_t) kSize]) { for (int i = 0; i < kSize; ++i) ring[(size_t) i].store (0.0f, std::memory_order_relaxed); }

        void prepare (double sampleRate)
        {
            const int m = std::max (1, (int) std::lround (sampleRate / 24000.0));
            if (m == M && sampleRate == host) return;
            host = sampleRate; M = m; fs.store (sampleRate / m, std::memory_order_relaxed);
            c = 1.0f - std::exp (-2.0f * detail::kPi * 4500.0f / (float) sampleRate); l1 = l2 = 0.0f; n = 0;
            w.store (0, std::memory_order_release);
        }
        inline void push (float l, float r)
        {
            corr += (l * r - corr) * 0.0002f; en += (0.5f * (l * l + r * r) - en) * 0.0002f;
            if (en > 1.0e-9f && corr * sign < -0.3f * en) sign = -sign;
            l1 += c * (0.5f * (l + sign * r) - l1); l2 += c * (l1 - l2);
            if (++n < M) return;
            n = 0;
            const int64_t p = w.load (std::memory_order_relaxed);
            ring[(size_t) (p & (kSize - 1))].store (std::isfinite (l2) ? l2 : 0.0f, std::memory_order_relaxed);
            if (! std::isfinite (l1) || ! std::isfinite (l2)) l1 = l2 = 0.0f;
            w.store (p + 1, std::memory_order_release);
        }
        double rate() const { return fs.load (std::memory_order_relaxed); }
        std::vector<float> last (double seconds) const
        {
            const int64_t e = w.load (std::memory_order_acquire);
            const int64_t k = std::min<int64_t> (std::min<int64_t> (e, kSize - 4096), (int64_t) (seconds * rate()));
            std::vector<float> x ((size_t) std::max<int64_t> (0, k));
            for (int64_t i = 0; i < k; ++i) x[(size_t) i] = ring[(size_t) ((e - k + i) & (kSize - 1))].load (std::memory_order_relaxed);
            return x;
        }

    private:
        std::unique_ptr<std::atomic<float>[]> ring;
        std::atomic<int64_t> w { 0 };
        std::atomic<double> fs { 24000.0 };
        double host = 0.0; int M = 0, n = 0;
        float c = 0.5f, l1 = 0.0f, l2 = 0.0f, corr = 0.0f, en = 0.0f, sign = 1.0f;
    };

    struct Heard
    {
        enum Why { chord = 0, silent, unclear };
        int why = silent;
        int note[3] = { 0, 0, 0 };                    // MIDI, 0 = none; root, fifth, third
        bool sure[3] = { true, true, true };          // is the octave certain?
        float cents = 0.0f;                           // how far the instrument is off
        float score = 0.0f, margin = 0.0f, held = 0.0f; int peaks = 0;      // (tests)
    };

    namespace listen
    {
        static constexpr double kMaxScore = 16.0, kMinMargin = 0.2, kLone = 0.5;
        struct Shape { int n; int step[3]; };         // the steps above the root: root, fifth, third
        inline const Shape kShapes[] = { { 2, { 0, 7, 0 } }, { 3, { 0, 7, 4 } }, { 3, { 0, 7, 3 } }, { 3, { 0, 7, 5 } }, { 3, { 0, 7, 2 } }, { 3, { 0, 6, 3 } }, { 3, { 0, 8, 4 } }, { 3, { 0, 10, 4 } }, { 3, { 0, 10, 3 } } };
        struct Peak { double f; double m; float db; };
        struct Line { int8_t n[3]; float db; };

        // every sum and difference up to the sixth order, and each note's harmonics up to the 20th, with the level a smooth distortion gives them
        inline const std::vector<Line>& lines()
        {
            static const std::vector<Line> v = []
            {
                std::vector<Line> o;
                for (int a = -6; a <= 6; ++a) for (int b = -6; b <= 6; ++b) for (int c = -6; c <= 6; ++c)
                {
                    const int s = std::abs (a) + std::abs (b) + std::abs (c), k = (a != 0) + (b != 0) + (c != 0);
                    if (a + b + c <= 0 && ! (k > 1)) continue;
                    if (s < 2 || s > 6 || k < 2) continue;
                    o.push_back ({ { (int8_t) a, (int8_t) b, (int8_t) c }, -8.0f - 5.0f * (float) (s - 2) });
                }
                for (int j = 0; j < 3; ++j) for (int k = 1; k <= 20; ++k) { Line l { { 0, 0, 0 }, -7.0f * std::log2 ((float) k) }; l.n[j] = (int8_t) k; o.push_back (l); }
                return o;
            }();
            return v;
        }

        // the longest stretch with no hit in it, the newest of about equals; starts 50 ms after its hit
        inline void stretch (const std::vector<float>& x, double fs, size_t& from, size_t& to)
        {
            const size_t h = (size_t) (0.01 * fs); std::vector<float> e (x.size() / h);
            for (size_t i = 0; i < e.size(); ++i) { float s = 0; for (size_t j = 0; j < h; ++j) s += x[i * h + j] * x[i * h + j]; e[i] = std::sqrt (s / (float) h); }
            std::vector<size_t> cut { 0 };
            for (size_t i = 4; i + 1 < e.size(); ++i)
            {
                const float before = std::max (std::max (e[i - 1], e[i - 2]), std::max (e[i - 3], e[i - 4]));
                if (e[i] > 1.6f * before + 3.0e-4f && i > cut.back() + 8) cut.push_back (i);
            }
            cut.push_back (e.size());
            size_t best = 0; from = to = 0;
            for (size_t i = cut.size() - 1; i-- > 0;)
            {
                const size_t a = cut[i] * h + (cut[i] > 0 ? 5 * h : 0); size_t b = cut[i + 1] * h;
                if (b > a) { float p = 0; for (size_t j = a / h; j < b / h; ++j) p = std::max (p, e[j]); while (b > a + h && e[b / h - 1] < 0.03f * p) b -= h; }      // (not the silence after it)
                const size_t len = std::min<size_t> (b > a ? b - a : 0, (size_t) (1.6 * fs));
                if (len > best + best / 4) { best = len; from = a; to = a + len; }
            }
        }
    }

    inline Heard hear (const std::vector<float>& x, double fs)
    {
        using namespace listen;
        Heard out;
        size_t from = 0, to = 0; stretch (x, fs, from, to);
        if (to < from + (size_t) (0.12 * fs)) return out;
        const int len = (int) (to - from);
        double e = 0.0; for (size_t i = from; i < to; ++i) e += (double) x[i] * x[i];
        if (e / len < 1.0e-6) return out;                                             // under -60 dBFS: nothing to read
        out.why = Heard::unclear;
        if (len < (int) (0.3 * fs)) return out;

        // the spectrum (Blackman), 0 dB at its top
        const int N = 65536; std::vector<detail::Cx> z ((size_t) N); detail::Fft fft; fft.allocate (N); fft.init (N);
        for (int i = 0; i < len; ++i) { const double a = 6.283185307179586 * (i + 0.5) / len; z[(size_t) i].re = x[from + (size_t) i] * (float) (0.42 - 0.5 * std::cos (a) + 0.08 * std::cos (2.0 * a)); }
        fft.run (z.data(), false);
        const double bin = fs / N; const int k1 = (int) (2600.0 / bin); std::vector<float> d ((size_t) k1 + 2); float top = -200.0f;
        for (int k = 0; k < k1 + 2; ++k) { d[(size_t) k] = 10.0f * std::log10 (z[(size_t) k].re * z[(size_t) k].re + z[(size_t) k].im * z[(size_t) k].im + 1.0e-12f); if (k * bin > 35.0) top = std::max (top, d[(size_t) k]); }
        std::vector<Peak> pk; double inPeaks = 0.0, all = 0.0; const int lobe = (int) std::ceil (3.0 * fs / len / bin);
        for (int k = (int) (35.0 / bin); k <= k1; ++k)
        {
            all += std::pow (10.0, 0.1 * (d[(size_t) k] - top));
            const float v = d[(size_t) k] - top;
            if (v < -45.0f || d[(size_t) k] <= d[(size_t) k - 1] || d[(size_t) k] < d[(size_t) k + 1]) continue;
            const float a = d[(size_t) k - 1], c = d[(size_t) k + 1], q = a - 2.0f * d[(size_t) k] + c;
            const double f = (k + (q < 0.0f ? 0.5 * (a - c) / q : 0.0)) * bin;
            pk.push_back ({ f, 69.0 + 12.0 * std::log2 (f / 440.0), v });
            for (int j = std::max (0, k - lobe); j <= std::min (k1, k + lobe); ++j) { const float w = d[(size_t) j] - top; if (v > -30.0f && w <= v) inPeaks += std::pow (10.0, 0.1 * w); }
        }
        out.held = (float) (inPeaks / std::max (1.0e-30, all)); out.peaks = (int) pk.size();
        if (pk.empty() || pk.size() > 600 || inPeaks < 0.4 * all) return out;            // noise has peaks everywhere and none that hold the energy

        // the instrument's tuning, from the strong peaks (a circular mean of how far each is off its note)
        double cr = 0.0, ci = 0.0;
        for (const auto& p : pk) if (p.db > -26.0f && p.f < 700.0) { const double w = std::pow (10.0, p.db / 40.0), a = 6.283185307179586 * (p.m - std::floor (p.m)); cr += w * std::cos (a); ci += w * std::sin (a); }
        const double off = std::atan2 (ci, cr) / 6.283185307179586; out.cents = (float) (100.0 * off);

        // the notes that may sound: strong peaks between E1 and E5
        struct Cand { int m; double f; float db; }; std::vector<Cand> cand;
        for (const auto& p : pk)
        {
            const double m = p.m - off; const int r = (int) std::lround (m);
            if (p.db < -26.0f || std::fabs (m - r) > 0.3 || r < 28 || r > 76) continue;
            bool had = false; for (auto& c : cand) if (c.m == r) { had = true; if (p.db > c.db) { c.f = p.f; c.db = p.db; } }
            if (! had) cand.push_back ({ r, p.f, p.db });
        }
        std::sort (cand.begin(), cand.end(), [] (const Cand& a, const Cand& b) { return a.db > b.db; });
        if (cand.size() > 12) cand.resize (12);
        const auto find = [&] (int m) -> const Cand* { for (const auto& c : cand) if (c.m == m) return &c; return nullptr; };

        double wsum = 0.0; std::vector<double> pw; for (const auto& p : pk) { pw.push_back (std::pow (10.0, p.db / 40.0)); wsum += pw.back(); }
        struct Try { double s = 1.0e9; int names = 0, m[3] = { 0, 0, 0 }; }; Try best; std::vector<Try> tries;
        struct At { double f; float db; }; std::vector<At> at;
        const int nc = (int) cand.size();
        // (tried twice: as a distorted chord, and as a clean one, whose sums and differences are next to nothing)
        const auto fit = [&] (const Cand* const* c, int n, bool clean)
        {
            at.clear();
            for (const auto& l : lines())
            {
                if (n < 3 && l.n[2] != 0) continue;
                if (n < 2 && l.n[1] != 0) continue;
                const bool sum = (l.n[0] != 0) + (l.n[1] != 0) + (l.n[2] != 0) > 1; if (sum && clean) continue;
                double f = 0.0; for (int j = 0; j < n; ++j) f += l.n[j] * c[j]->f;
                if (f > 35.0 && f < 2600.0) at.push_back ({ f, l.db });
            }
            std::sort (at.begin(), at.end(), [] (const At& a, const At& b) { return a.f < b.f; });
            double e1 = 0.0, e2 = 0.0; size_t lo = 0;
            for (size_t i = 0; i < pk.size(); ++i)
            {
                const double tol = std::max (3.0, pk[i].f * 0.012); while (lo < at.size() && at[lo].f <= pk[i].f - tol) ++lo;
                float pr = -60.0f; for (size_t j = lo; j < at.size() && at[j].f < pk[i].f + tol; ++j) pr = std::max (pr, at[j].db);
                e1 += pw[i] * (std::clamp (pk[i].db - pr, 0.0f, 30.0f) + 0.35 * std::clamp (pr - pk[i].db, 0.0f, 30.0f));
            }
            int ns = 0; size_t pl = 0;
            for (const auto& a : at)
            {
                const double tol = std::max (3.0, a.f * 0.012); while (pl < pk.size() && pk[pl].f <= a.f - tol) ++pl;
                if (a.db <= -14.0f) continue;
                float got = -45.0f; for (size_t j = pl; j < pk.size() && pk[j].f < a.f + tol; ++j) got = std::max (got, pk[j].db);
                e2 += std::clamp (a.db - got - 6.0f, 0.0f, 30.0f); ++ns;
            }
            return e1 / wsum + 0.6 * e2 / std::max (1, ns) + 0.5 * n;
        };
        const auto score = [&] (const Cand* const* c, int n) { return std::min (fit (c, n, false), n > 1 ? fit (c, n, true) : 1.0e9); };
        for (int a = 0; a < nc; ++a)
        {
            const Cand* one[1] = { &cand[(size_t) a] }; Try t1; t1.s = score (one, 1) + kLone; tries.push_back (t1);      // one note by itself is no chord: it only stands in the way
            for (int b = 0; b < nc; ++b) for (int c = -1; c < nc; ++c)
            {
                if (b == a || c == a || c == b) continue;
                const int r = cand[(size_t) a].m, u = ((cand[(size_t) b].m - r) % 12 + 12) % 12, v = c < 0 ? 0 : ((cand[(size_t) c].m - r) % 12 + 12) % 12;
                bool known = false; for (const auto& s : kShapes) known = known || (s.n == (c < 0 ? 2 : 3) && s.step[1] == u && s.step[2] == v);
                if (! known) continue;
                const Cand* set[3] = { &cand[(size_t) a], &cand[(size_t) b], c < 0 ? nullptr : &cand[(size_t) c] };
                Try t; t.s = score (set, c < 0 ? 2 : 3) + (u == 7 ? 0.0 : 0.4);
                t.names = (1 << (r % 12)) | (1 << ((r + u) % 12)) | (c < 0 ? 0 : 1 << ((r + v) % 12));
                t.m[0] = r; t.m[1] = cand[(size_t) b].m; t.m[2] = c < 0 ? 0 : cand[(size_t) c].m; tries.push_back (t);
            }
        }
        for (const auto& t : tries) if (t.s < best.s) best = t;
        double second = 1.0e9; for (const auto& t : tries) if (t.names != best.names) second = std::min (second, t.s);
        out.score = (float) best.s; out.margin = (float) std::min (99.0, second - best.s);
        if (best.names == 0 || best.s > kMaxScore || out.margin < kMinMargin) return out;

        out.why = Heard::chord;
        for (int j = 0; j < 3; ++j)
        {
            int m = best.m[j]; if (m == 0) continue;
            // the lowest octave that really sounds: a string an octave lower that is nearly as strong
            const Cand* c = find (m);
            while (const Cand* l = find (m - 12)) { if (c == nullptr || l->db < c->db - 9.0f) break; m -= 12; c = l; }
            out.note[j] = m;
            for (int o = -12; o <= 12; o += 24) if (const Cand* q = find (m + o)) if (q->db > (o < 0 ? -26.0f : (c != nullptr ? c->db - 6.0f : 0.0f))) out.sure[j] = false;
        }
        return out;
    }
}
