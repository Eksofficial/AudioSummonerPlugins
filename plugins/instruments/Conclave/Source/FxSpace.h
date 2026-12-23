#pragma once
// Afterimage (after Ashes) and Reverb (after Vault).
#include "FxCore.h"
namespace cnc { namespace fx
{
    // ================================================================ Afterimage
    // The loudest tones of the input, found 47 times a second, are held by up to 96 sine waves that die away over Fade. One set of tones for all
    // speakers, each tone with its own level per speaker, so the picture stays whole.
    struct After : Module
    {
        static constexpr int kTones = 96; double sr = 48000; int N = 4096, hop = 1024, half = 2048, since = 0, job = -1, wpos = 0, chs = 2; Fft fft; std::vector<float> win, ring[8], re, im, pow_, amp_[8]; bool held = false;
        struct T { bool on = false; float hz = 0, hzT = 0, a[8] = {}, d[8] = {}, to[8] = {}, top = 0, wander = 0, wT = 0, aged = 0; std::uint32_t ph = 0, inc = 0; } tone[kTones]; Rng rng; std::uint32_t seedV = 1;
        float fade = 3, smear = 0.4f, focus = -38, bend = 0, tilt = 0, loud = 0, inSpec[256] = {}; int count = 0;
        void prepare (double s, std::uint32_t seed) override
        {
            sr = s; reseed (seed); N = s > 120000 ? 16384 : s > 60000 ? 8192 : 4096; hop = N / 4; half = N / 2; fft.prepare (N); win.resize ((size_t) N); for (int i = 0; i < N; ++i) win[(size_t) i] = (float) ((0.5 - 0.5 * std::cos (2 * kPi * i / N)) * 4.0 / N);
            for (auto& r : ring) r.assign ((size_t) N * 2, 0.0f);
            for (auto& a : amp_) a.assign ((size_t) half + 1, 0.0f); re.assign ((size_t) N, 0.0f); im = re; pow_.assign ((size_t) half + 1, 0.0f); cand.resize ((size_t) half); reset();
        }
        void reseed (std::uint32_t seed) override { seedV = seed + 131; }
        struct Cand { int k; float p; }; std::vector<Cand> cand;
        void reset() override { for (auto& t : tone) t = T(); rng.seed (seedV); since = 0; job = -1; wpos = 0; written = 0; loud = 0; held = false; count = 0; std::fill (inSpec, inSpec + 256, 0.0f); }
        std::int64_t written = 0;
        bool adds() const override { return true; }
        int hold() const override { return 2 * N; }
        void tick (const Ctx& c, bool) override
        {
            at = 0; fade = c.p (xAfter, 0); smear = c.p (xAfter, 1) * 0.01f; focus = c.p (xAfter, 2); bend = c.p (xAfter, 3); tilt = c.p (xAfter, 4); held = c.opt (xAfter, 0, 1) == 1;
            if (job >= 0) work();
            if (since >= hop && job < 0) { since -= hop; job = 0; from = written; }
            const float dt = (float) (kBlock / sr), dec = held ? 1.0f : std::exp (-6.9078f * dt / fade), up = 1.0f - std::exp (-dt / (0.006f + 0.7f * smear * smear)), dn = 1.0f - std::exp (-dt / 0.02f), slide = 1.0f - std::exp (-dt / (0.01f + 0.25f * smear)), older = 1.0f - std::exp (-dt / (0.35f * fade)); count = 0;
            for (auto& t : tone)
            {
                if (! t.on) continue;
                float most = 0;
                for (int k = 0; k < chs; ++k) { t.a[k] += t.d[k] * kBlock; const float tilted = t.to[k] * lean (t.hz); const float e = tilted - t.a[k]; const float next = t.a[k] + e * (e > 0 ? up : dn); t.d[k] = (next - t.a[k]) / kBlock; t.to[k] *= dec; most = std::max (most, std::max (t.to[k], next)); }
                t.aged += (1.0f - t.aged) * older; t.top = most; if (most < 6.0e-6f) { bool still = true; for (int k = 0; k < chs; ++k) still = still && t.a[k] < 6.0e-6f; if (still) { t.on = false; continue; } }
                if (rng.uni() < dt * 3.0f) t.wT = rng.bip(); t.wander += (t.wT - t.wander) * dt * 2.5f; t.hz += (t.hzT - t.hz) * slide;
                const double z = (smear * smear * 22.0f * t.wander + bend * t.aged) * 0.00057762265; t.inc = (std::uint32_t) std::min (2147483000.0, t.hz * (1.0 + z * (1.0 + z * (0.5 + z * 0.16666667))) / sr * 4294967296.0); ++count;
            }
        }
        float lean (float hz) const { return tilt == 0 ? 1.0f : dbToGain (std::clamp (tilt * std::log2 (hz / 700.0f) * 0.25f, -24.0f, 24.0f)); }
        std::int64_t from = 0;
        // one step per grid point: a pair of channels transformed, then the tones picked
        void work()
        {
            const int pairs = (chs + 1) / 2;
            if (job < pairs)
            {
                const int a = job * 2, b = a + 1; const std::int64_t s = from - N; for (int i = 0; i < N; ++i) { const size_t j = (size_t) ((s + i + 8LL * N) & (2 * N - 1)); re[(size_t) i] = s + i < 0 ? 0 : ring[a][j] * win[(size_t) i]; im[(size_t) i] = s + i < 0 || b >= chs ? 0 : ring[b][j] * win[(size_t) i]; }
                if (job == 0) std::fill (pow_.begin(), pow_.end(), 0.0f);
                fft.run (re.data(), im.data()); for (int k = 0; k < half; ++k) { float pa, pb; splitPower (re.data(), im.data(), N, k, pa, pb);
                if (b == 3) pb = 0; pow_[(size_t) k] += pa + pb; amp_[a][(size_t) k] = pa; if (b < 8) amp_[b][(size_t) k] = pb; }
                ++job; return;
            }
            job = -1; const double bin = sr / N; const int lo = std::max (2, (int) (35 / bin)), hi = std::min (half - 2, (int) (15000 / bin)); float top = 0; for (int k = lo; k < hi; ++k) top = std::max (top, pow_[(size_t) k]);
            for (int j = 0; j < 256; ++j) { const int k = std::clamp ((int) (20.0 * std::pow (1000.0, (j + 0.5) / 256.0) / bin + 0.5), 1, half - 1); const float v = std::clamp ((10.0f * std::log10 (pow_[(size_t) k] + 1.0e-12f) + 90.0f) / 90.0f, 0.0f, 1.0f); inSpec[j] = v > inSpec[j] ? v : inSpec[j] + (v - inSpec[j]) * 0.25f; }
            loud = std::max (top, loud * 0.97f); if (held) return;
            const float gate = std::max (1.0e-9f, loud * std::pow (10.0f, focus * 0.1f)); int nc = 0;
            for (int k = lo; k < hi; ++k) { const float p = pow_[(size_t) k]; if (p > gate && p > pow_[(size_t) k - 1] && p >= pow_[(size_t) k + 1]) cand[(size_t) nc++] = { k, p }; }
            const int keep = std::min (nc, 56); if (nc > keep) std::nth_element (cand.begin(), cand.begin() + keep, cand.begin() + nc, [] (const Cand& a, const Cand& b) { return a.p > b.p || (a.p == b.p && a.k < b.k); });
            std::sort (cand.begin(), cand.begin() + keep, [] (const Cand& a, const Cand& b) { return a.p > b.p || (a.p == b.p && a.k < b.k); });
            for (int i = 0; i < keep; ++i)
            {
                const int k = cand[(size_t) i].k; const float a = std::sqrt (pow_[(size_t) k - 1]), b = std::sqrt (pow_[(size_t) k]), c = std::sqrt (pow_[(size_t) k + 1]);
                // Hann window: the place between two bins follows exactly from the ratio to the larger neighbour
                const bool right = c > a; const float r = (right ? c : a) / b, x = std::clamp ((2 * r - 1) / (1 + r), 0.0f, 0.5f), off = right ? x : -x, hz = (float) ((k + off) * bin); const float pk = x < 1.0e-3f ? 1.0f : (float) (kPi * x / std::sin (kPi * x)) * (1.0f - x * x);
                int best = -1; float bd = 0.0204f; int freeT = -1; float quiet = 1e9f; int qi = -1;
                for (int j = 0; j < kTones; ++j) { const T& t = tone[j]; if (! t.on) { if (freeT < 0) freeT = j; continue; } const float d = std::abs (t.hzT / hz - 1.0f); if (d < bd) { bd = d; best = j; } if (t.top < quiet) { quiet = t.top; qi = j; } }
                if (best < 0) { best = freeT >= 0 ? freeT : -1; if (best < 0) { if (qi < 0 || quiet > 0.001f * b) continue; best = qi; if (quiet > 1.0e-4f) continue; } T& fresh = tone[best]; fresh = T(); fresh.on = true; fresh.hz = fresh.hzT = hz; fresh.ph = rng.next(); }
               
                T& t = tone[best]; bool louder = false; for (int q = 0; q < chs; ++q) { const float v = q == 3 ? 0 : std::sqrt (amp_[q][(size_t) k]) * pk; if (v >= t.to[q] * 0.98f) { if (v > 1.0e-6f) louder = true; t.to[q] = v; } } if (louder) { t.aged = 0; t.hzT = hz; }
            }
        }
        void run (const Ctx&, float* const* x, int nch, int n) override
        {
            if (nch != chs) { chs = nch; for (auto& t : tone) t = T(); }
            const int m = 2 * N - 1; for (int c = 0; c < nch; ++c) if (c != 3) { float* r = ring[c].data(); for (int i = 0; i < n; ++i) r[(wpos + i) & m] = x[c][i]; std::fill (x[c], x[c] + n, 0.0f); } wpos = (wpos + n) & m; written += n; since += n;
            if (n == kBlock) play (x, nch, std::integral_constant<int, kBlock>()); else play (x, nch, n);
            at += n;
        }
        // a whole grid step at once has a fixed length, which every compiler turns into vector code
        template <class Len> void play (float* const* x, int nch, const Len len)
        {
            const int n = len;
            for (auto& t : tone)
            {
                if (! t.on) continue;
                float s[kBlock]; const std::uint32_t p0 = t.ph, inc = t.inc; for (int i = 0; i < len; ++i) { const float z = (0.25f - std::abs ((float) (std::int32_t) (p0 + inc * (std::uint32_t) i) * 2.3283064e-10f)) * 6.2831853f, z2 = z * z; s[i] = z * (1.0f + z2 * (-0.16666667f + z2 * (0.0083333333f - z2 * 0.0001950f))); }      // a cosine, folded without a branch
                t.ph += inc * (std::uint32_t) n;
                for (int c = 0; c < nch; ++c) if (c != 3) { const float a = t.a[c], d = t.d[c]; if (a == 0 && d == 0) continue; float* o = x[c]; for (int i = 0; i < len; ++i) o[i] += s[i] * (a + d * (float) (at + i + 1)); }
            }
        }
        int at = 0;
        void view (float* a, float* b, float& pos) const override { std::fill (a, a + 256, 0.0f); for (const auto& t : tone) if (t.on) { float v = 0; for (int c = 0; c < chs; ++c) v = std::max (v, t.a[c]); const int j = (int) (256.0f * std::log10 (std::max (t.hz, 20.0f) / 20.0f) / 3.0f); if (j >= 0 && j < 256) a[j] = std::max (a[j], std::clamp ((20.0f * std::log10 (v + 1.0e-6f) + 90.0f) / 90.0f, 0.0f, 1.0f)); } std::copy (inSpec, inSpec + 256, b); pos = (float) count / kTones; }
    };

    // ================================================================ Reverb
    enum { rvHall, rvRoom, rvPlate, rvCave, rvSpring };
    struct RevKind { float lo, hi; float spread; float early; float inLp; float level; };   // line lengths over Size / 343 m/s; diffusion; early level; brightness going in; level
    inline const RevKind& revKind (int k) { static const RevKind r[5] = { { 0.42f, 1.15f, 0.62f, 1.0f, 20000, 1.45f }, { 0.24f, 0.72f, 0.66f, 1.5f, 15000, 1.4f }, { 0.11f, 0.36f, 0.72f, 0.0f, 20000, 1.15f }, { 0.65f, 1.75f, 0.35f, 0.7f, 7000, 2.0f }, { 0.4f, 0.6f, 0, 0.3f, 4400, 1.0f } }; return r[std::clamp (k, 0, 4)]; }
    // the decay time at a pitch, as the display draws it (seconds): what one pass round a room of this size takes off, through the loop's own filter
    inline float revDecayAt (float hz, float decay, float low, float high, float size = 25)
    {
        const double pass = std::max (0.004, size / 343.0 * 0.75); auto g = [&] (double t) { return std::pow (10.0, -3.0 * pass / std::max (0.03, t)); }; const double l = g (decay * low), m = g (decay), h = g (decay * high), u = hz / 200.0, v = hz / 5000.0;
        const double re = h + (m - h) / (1 + v * v) + (l - m) / (1 + u * u), im = -(m - h) * v / (1 + v * v) - (l - m) * u / (1 + u * u); return (float) std::min (120.0, -3.0 * pass / std::log10 (std::min (0.99999, std::sqrt (re * re + im * im))));
    }

    struct Reverb : Module
    {
        static constexpr int L = 16; double sr = 48000; int kind = 0; std::uint32_t seedV = 1;
        std::vector<float> mem; int mask = 0; std::int64_t w = 0, valid = 0;       // 16 lines side by side: mem[(place & mask) * 16 + line]
        float sinc[257][8];
        Ring pre[2]; struct Ap { std::vector<float> b; int len = 1, p = 0; } ap[2][4]; Svf lpIn[2], hpIn[2]; SvfC cIn, cHp; Glide preG;
        double lenA[L] = {}, lenB[L] = {}; int xf = 0, xfLen = 2000; float gL[L] = {}, gM[L] = {}, gH[L] = {}, s1[L] = {}, s2[L] = {}; Glide mL[L], mM[L], mH[L], wob[L]; double ph[L] = {}, sp[L] = {}, jit[L] = {}; int perm[L] = {}; float inj[2][L] = {}, outS[8][L] = {}; float k1 = 0, k2 = 0; float sizeNow = -1, dNow = -1, lNow = -1, hNow = -1; Glide drive, early, motion;
        struct Tap { double at; float g; int side; } taps[8][6]; double preNow = 0, preOld = 0, erNow = 0, erOld = 0; int preXf = 0; History hw; Spectrum spec; float wetNow = 0; int tailHold = 0;
        // springs: four coils, each a loop of a delay, 32 stretched all-passes (the chirp) and a loss
        static constexpr int kAp = 32, kSp = 4; std::vector<float> sBuf[kSp]; int sMask = 0; std::int64_t sw = 0; int stretch = 5; std::vector<float> apx, apy; int apPos = 0; SvfC cSp; Svf spLp[kSp][2]; double spLen[kSp] = {};
        void prepare (double s, std::uint32_t) override        // the room is the same for every seed
        {
            sr = s; seedV = 212; int n = 64; while (n < (int) (0.46 * s) + 64) n <<= 1; mask = n - 1; mem.assign ((size_t) n * L, 0.0f);
            for (int f = 0; f <= 256; ++f) { const double x = f / 256.0; for (int k = 0; k < 8; ++k) { double c = 1; const double t = 3.0 + x; for (int j = 0; j < 8; ++j) if (j != k) c *= (t - j) / (double) (k - j); sinc[f][k] = (float) c; } }   // 8 point Lagrange: never louder than 1 at any pitch
            for (auto& p : pre) p.alloc (0.62 * s); static const int dl[4] = { 113, 167, 241, 379 }; for (int c = 0; c < 2; ++c) for (int a = 0; a < 4; ++a) { ap[c][a].len = std::max (8, (int) std::lround (dl[a] * (1.0 + 0.09 * c) * s / 48000)); ap[c][a].b.assign ((size_t) ap[c][a].len, 0.0f); }
            cHp.set (s, 18); k1 = (float) poleK (200, s); k2 = (float) poleK (5000, s); xfLen = (int) (0.07 * s); hw.prepare (s); spec.prepare (s);
            int m = 64; while (m < (int) (0.2 * s)) m <<= 1; for (auto& b : sBuf) b.assign ((size_t) m, 0.0f); sMask = m - 1; stretch = std::max (2, (int) std::lround (s / 9200.0)); apx.assign ((size_t) kAp * kSp * (size_t) stretch, 0.0f); apy = apx; cSp.set (s, 4300, 0.6);
            Rng r; r.seed (seedV); for (int i = 0; i < L; ++i) { jit[i] = r.uni(); ph0[i] = r.uni(); sp[i] = 0.6 + 0.8 * r.uni(); perm[i] = i; } for (int i = L - 1; i > 0; --i) std::swap (perm[i], perm[r.next() % (std::uint32_t) (i + 1)]);
            // the signs come from a Walsh table with random columns: every speaker hears a mix that has nothing in common with the next one's
            float col[L]; for (auto& c : col) c = r.uni() < 0.5f ? -1.0f : 1.0f; auto walsh = [] (int a, int b) { int v = a & b, c = 0; while (v) { c ^= v & 1; v >>= 1; } return c ? -1.0f : 1.0f; };
            for (int i = 0; i < L; ++i) { for (int c = 0; c < 2; ++c) inj[c][i] = 0.25f * walsh (9 + c * 3, i) * (((i * 7 + 3) % 5) < 2 ? -1.0f : 1.0f); for (int c = 0; c < 8; ++c) outS[c][i] = 0.25f * walsh (c + 1, perm[i]) * col[i]; }
            for (int c = 0; c < 8; ++c) for (int t = 0; t < 6; ++t) taps[c][t] = { (0.08 + 0.92 * std::pow ((t + r.uni()) / 6.0, 1.2)), (0.8f - 0.09f * (float) t) * (r.uni() < 0.5f ? -1.0f : 1.0f), (c + (r.uni() < 0.3f ? 1 : 0)) & 1 };
            reset();
        }
        double ph0[L] = {};
        void reset() override
        {
            valid = 0; for (auto& p : pre) p.reset(); for (auto& a : ap) for (auto& b : a) std::fill (b.b.begin(), b.b.end(), 0.0f); for (int c = 0; c < 2; ++c) { lpIn[c].clear(); hpIn[c].clear(); }
            for (int i = 0; i < L; ++i) { s1[i] = s2[i] = 0; ph[i] = ph0[i]; } sizeNow = -1; hw.reset(); spec.reset(); wetNow = 0; xf = preXf = 0;
            std::fill (apx.begin(), apx.end(), 0.0f); std::fill (apy.begin(), apy.end(), 0.0f); for (auto& b : sBuf) std::fill (b.begin(), b.end(), 0.0f); for (auto& a : spLp) for (auto& f : a) f.clear(); apPos = 0; sw = 0;
        }
        int hard (const Ctx& c) const override { return c.opt (xReverb, 0, 4); }
        void apply (const Ctx& c) override { kind = c.opt (xReverb, 0, 4); reset(); }
        bool adds() const override { return true; }
        int hold() const override { return tailHold; }
        void lengths (double* o, float size) const
        {
            const RevKind& K = revKind (kind); const double u = size / 343.0 * sr, lo = std::max (46.0, u * K.lo), hi = std::max (lo * 2.4, u * K.hi); double last = 0;
            for (int i = 0; i < L; ++i) { double v = std::floor (lo * std::pow (hi / lo, (i + 0.15 + 0.7 * jit[i]) / L)); v = std::max (v, last + 1); if (((std::int64_t) v & 1) == 0) v += 1; last = v; o[perm[i]] = std::min (v, 0.45 * sr); }
        }
        // the three gains of a loop of `len` samples; the middle one is corrected so that 800 Hz dies in exactly `decay`
        void gains (double len, float decay, float low, float high, float& a, float& b, float& c) const
        {
            auto g = [&] (double rt) { return std::pow (10.0, -3.0 * len / sr / std::clamp (rt, 0.03, 120.0)); };
            const double gl = g (decay * low), gm = g (decay), gh = g (decay * high); double m = gm;
            const double w = 2 * kPi * 800 / sr, cw = std::cos (w), sw_ = std::sin (w); auto lp = [&] (double k, double& r, double& i) { const double q = 1 - k, dr = 1 - q * cw, di = q * sw_, d = dr * dr + di * di; r = k * dr / d; i = -k * di / d; }; double r1, i1, r2, i2; lp (k1, r1, i1); lp (k2, r2, i2);
            for (int t = 0; t < 4; ++t) { const double hr = gh + (m - gh) * r2 + (gl - m) * r1, hi = (m - gh) * i2 + (gl - m) * i1; m = std::clamp (m * gm / std::sqrt (hr * hr + hi * hi), gm * 0.5, 0.99995); }
            a = (float) gl; b = (float) m; c = (float) gh;
        }
        void tick (const Ctx& c, bool snap) override
        {
            const float size = c.p (xReverb, 0), dec = c.p (xReverb, 1), lowX = c.p (xReverb, 3), highX = c.p (xReverb, 4), k = c.k10; const RevKind& K = revKind (kind); snap = snap || sizeNow < 0;
            if (xf > 0 && xf <= kBlock) { std::copy (lenB, lenB + L, lenA); xf = 0; } else if (xf > 0) xf -= kBlock;
            bool re = snap || dec != dNow || lowX != lNow || highX != hNow;
            if (snap) { lengths (lenA, size); std::copy (lenA, lenA + L, lenB); sizeNow = size; xf = 0; } else if (xf == 0 && std::abs (size - sizeNow) > 0.002f * sizeNow) { lengths (lenB, size); sizeNow = size; xf = xfLen; re = true; }
            if (re) { for (int i = 0; i < L; ++i) gains (lenB[i], dec, lowX, highX, gL[i], gM[i], gH[i]); for (int j = 0; j < kSp; ++j) { static const double base[4] = { 0.0331, 0.0413, 0.0372, 0.0457 }; spLen[j] = std::floor (base[j] * std::sqrt (size / 25.0) * sr); const double chirp = kAp * stretch * (1 - 0.62) / (1 + 0.62); gains (spLen[j] + chirp, dec, lowX, highX, sL[j], sM[j], sH[j]); } dNow = dec; lNow = lowX; hNow = highX; }
            const bool sprg = kind == rvSpring; for (int i = 0; i < L; ++i) { const int j = i & 3; mL[i].aim (sprg ? sL[j] : gL[i], 0.3f, snap); mM[i].aim (sprg ? sM[j] : gM[i], 0.3f, snap); mH[i].aim (sprg ? sH[j] : gH[i], 0.3f, snap); s1[i] = tiny (s1[i]); s2[i] = tiny (s2[i]); }
            motion.aim (c.p (xReverb, 6) * 0.01f, k, snap); const double depth = motion.t * motion.t * 0.0011 * sr; for (int i = 0; i < L; ++i) { ph[i] += (0.23 + 0.5 * motion.t) * sp[i] * kBlock / sr; ph[i] -= std::floor (ph[i]); wob[i].aim ((float) (std::min (depth, lenB[i] * 0.08) * (1.0 + sinTurn ((float) ph[i]))), 1, snap); }
            const double pd = std::floor (c.p (xReverb, 2) * 0.001 * sr), er = std::min (0.33 * sr, size / 343.0 * sr * (kind == rvCave ? 2.2 : 1.3)); if (snap) { preNow = preOld = pd; erNow = erOld = er; preXf = 0; } else if (preXf > 0) preXf = std::max (0, preXf - kBlock); else if (pd != preNow || std::abs (er - erNow) > 0.002 * erNow) { preOld = preNow; preNow = pd; erOld = erNow; erNow = er; preXf = xfLen / 2; }
            early.aim (dbToGainOff (c.p (xReverb, 5)) * K.early * 0.55f, k, snap); double mean = 0; for (double v : lenB) mean += v / L; if (sprg) mean = spLen[0] + 100; const double g2 = std::pow (10.0, -6.0 * mean / sr / dec); drive.aim ((float) (K.level * std::pow (1.0 - g2, 0.36) * (sprg ? 1.5 : 1.25)), 0.3f, snap);
            cIn.set (sr, K.inLp); double longest = 0; for (double v : lenB) longest = std::max (longest, v); tailHold = (int) (pd + longest * 1.3 + 0.15 * sr); hw.tick (dbTo01 (gainToDb (wetNow), -72)); wetNow *= 0.8f; spec.tick(); if (valid > mask) valid = mask + 1;
            for (int s = 0; s < 2; ++s) { lpIn[s].flush(); hpIn[s].flush(); } for (auto& a : spLp) for (auto& f : a) f.flush();
        }
        float sL[4] = {}, sM[4] = {}, sH[4] = {};
        void run (const Ctx& c, float* const* x, int nch, int n) override
        {
            const RevKind& K = revKind (kind); float bus[2][kBlock]; const float nrm = nch > 6 ? 0.62f : nch > 2 ? 0.72f : 1.0f;
            for (int i = 0; i < n; ++i) { float a = x[0][i], b = x[1][i]; if (nch >= 6) { a += 0.7f * x[2][i] + x[4][i]; b += 0.7f * x[2][i] + x[5][i]; } if (nch >= 8) { a += x[6][i]; b += x[7][i]; } pre[0].push (a * nrm); pre[1].push (b * nrm); }
            const std::int64_t at0 = pre[0].w - n;
            // early reflections straight from the pre-delay line
            float eb[8][kBlock]; const bool hasEarly = early.t > 0 || early.v > 0; if (hasEarly) for (int s = 0; s < nch; ++s) { std::fill (eb[s], eb[s] + n, 0.0f); if (s == 3) continue; for (const Tap& t : taps[s]) { const Ring& R = pre[t.side]; const std::int64_t d = (std::int64_t) (preNow + t.at * erNow), o = (std::int64_t) (preOld + t.at * erOld); if (preXf > 0) for (int i = 0; i < n; ++i) { const float f = (float) (preXf - c.at - i) / (float) (xfLen / 2), u = std::clamp (f, 0.0f, 1.0f); eb[s][i] += t.g * (R.at (at0 + i - d) * (1 - u) + R.at (at0 + i - o) * u); } else for (int i = 0; i < n; ++i) eb[s][i] += t.g * R.at (at0 + i - d); } }
            float dv = drive.v; for (int s = 0; s < 2; ++s) for (int i = 0; i < n; ++i) { float v = pre[s].at (at0 + i - (std::int64_t) preNow); if (preXf > 0) { const float u = std::clamp ((float) (preXf - c.at - i) / (float) (xfLen / 2), 0.0f, 1.0f); v += (pre[s].at (at0 + i - (std::int64_t) preOld) - v) * u; } v = (float) hpIn[s].hp (cHp, v); if (K.inLp < 19000) v = (float) lpIn[s].lp (cIn, v); bus[s][i] = v; }
            for (int s = 0; s < 2; ++s) { float d = dv; for (int i = 0; i < n; ++i) { d += drive.d; bus[s][i] *= d; } } drive.skip (n);
            if (kind == rvSpring) springs (bus, x, nch, n); else
            {
                for (int s = 0; s < 2; ++s) for (Ap& a : ap[s]) { int p = a.p; for (int i = 0; i < n; ++i) { const float z = a.b[(size_t) p], v = bus[s][i] - K.spread * z; a.b[(size_t) p] = tiny (v); bus[s][i] = z + K.spread * v; if (++p >= a.len) p = 0; } a.p = p; }
                lines (bus, x, nch, n, c.at);
            }
            motion.skip (n);
            if (hasEarly) for (int s = 0; s < nch; ++s) if (s != 3) { float e = early.v; for (int i = 0; i < n; ++i) { e += early.d; x[s][i] += eb[s][i] * e; } } early.skip (n);
            for (int i = 0; i < n; ++i) { wetNow = std::max (wetNow, std::max (std::abs (x[0][i]), std::abs (x[1][i]))); spec.push (0.5f * (x[0][i] + x[1][i]), 0); }
        }
        void lines (float bus[2][kBlock], float* const* x, int nch, int n, int at)
        {
            float y[L][kBlock]; const float* M = mem.data();
            for (int l = 0; l < L; ++l)
            {
                auto read = [&] (double len, float* o) { float wv = wob[l].v; const float wd = wob[l].d; for (int i = 0; i < n; ++i) { wv += wd; const double d = len + wv; const std::int64_t di = (std::int64_t) d; const float f = (float) (d - (double) di) * 256.0f; const std::int64_t p = w + i - di; if (f == 0) { o[i] = di > valid + i ? 0.0f : M[(size_t) (p & mask) * L + (size_t) l]; continue; } const int r = std::min (255, (int) f); const float t = f - (float) r; const float *a = sinc[r], *b = sinc[r + 1]; float s = 0; for (int k = 0; k < 8; ++k) { const std::int64_t q = p + 3 - k; if (w - q <= valid) s += (a[k] + (b[k] - a[k]) * t) * M[(size_t) (q & mask) * L + (size_t) l]; } o[i] = s; } };
                read (lenA[l], y[l]); if (xf > 0) { float z[kBlock]; read (lenB[l], z); for (int i = 0; i < n; ++i) { const float u = std::clamp ((float) (xf - at - i) / (float) xfLen, 0.0f, 1.0f); y[l][i] = z[i] + (y[l][i] - z[i]) * u; } } wob[l].skip (n);
            }
            float a[L], b[L], cc[L]; for (int l = 0; l < L; ++l) { a[l] = mL[l].v; b[l] = mM[l].v; cc[l] = mH[l].v; }
            for (int i = 0; i < n; ++i)
            {
                float f[L]; for (int l = 0; l < L; ++l) { a[l] += mL[l].d; b[l] += mM[l].d; cc[l] += mH[l].d; const float v = y[l][i]; s1[l] += (v - s1[l]) * k1; s2[l] += (v - s2[l]) * k2; f[l] = cc[l] * v + (b[l] - cc[l]) * s2[l] + (a[l] - b[l]) * s1[l]; }
                for (int s = 0; s < nch; ++s) { if (s == 3) continue; float o = 0; for (int l = 0; l < L; ++l) o += f[l] * outS[s][l]; x[s][i] = o; }
                for (int h = 1; h < L; h <<= 1) for (int p = 0; p < L; p += h * 2) for (int q = p; q < p + h; ++q) { const float u = f[q], v = f[q + h]; f[q] = u + v; f[q + h] = u - v; }
                float* o = &mem[(size_t) ((w + i) & mask) * L]; for (int l = 0; l < L; ++l) o[l] = f[l] * 0.25f + bus[0][i] * inj[0][l] + bus[1][i] * inj[1][l] + 1.0e-20f; 
            }
            w += n; valid += n; for (int l = 0; l < L; ++l) { mL[l].skip (n); mM[l].skip (n); mH[l].skip (n); }
        }
        void springs (float bus[2][kBlock], float* const* x, int nch, int n)
        {
            const float g = 0.62f; const float in[4][2] = { { 1, 0.25f }, { 0.25f, 1 }, { 0.8f, -0.4f }, { -0.4f, 0.8f } };
            for (int i = 0; i < n; ++i)
            {
                float v[kSp];
                for (int j = 0; j < kSp; ++j)
                {
                    const double d = spLen[j] + wob[j].next(), fl = std::floor (d); const std::int64_t p = sw - (std::int64_t) fl; const float f = (float) (d - fl) * 256.0f; const int r = std::min (255, (int) f); const float t = f - (float) r; float s = 0; for (int k = 0; k < 8; ++k) s += (sinc[r][k] + (sinc[r + 1][k] - sinc[r][k]) * t) * sBuf[j][(size_t) ((p + 3 - k) & sMask)];
                    s1[j] += (s - s1[j]) * k1; s2[j] += (s - s2[j]) * k2; v[j] = mH[j].next() * s + (mM[j].v - mH[j].v) * s2[j] + (mL[j].v - mM[j].v) * s1[j]; mM[j].v += mM[j].d; mL[j].v += mL[j].d; v[j] += bus[0][i] * in[j][0] + bus[1][i] * in[j][1];
                }
                float *X = &apx[(size_t) apPos * kAp * kSp], *Y = &apy[(size_t) apPos * kAp * kSp];
                for (int a = 0; a < kAp; ++a) { float *px = X + a * kSp, *py = Y + a * kSp; for (int j = 0; j < kSp; ++j) { const float o = g * (v[j] - py[j]) + px[j]; px[j] = v[j] + 1.0e-20f; py[j] = o; v[j] = o; } }
                if (++apPos >= stretch) apPos = 0;
                for (int j = 0; j < kSp; ++j) sBuf[j][(size_t) (sw & sMask)] = v[j] + 1.0e-20f;
                float o[kSp]; for (int j = 0; j < kSp; ++j) o[j] = (float) spLp[j][1].lp (cSp, spLp[j][0].lp (cSp, v[j]));
                ++sw; x[0][i] = 0.7f * (o[0] + 0.7f * o[2] - 0.2f * o[3]); x[1][i] = 0.7f * (o[1] + 0.7f * o[3] - 0.2f * o[2]);
                if (nch >= 6) { x[2][i] = 0.35f * (o[2] - o[3]); x[4][i] = 0.6f * (o[2] - 0.5f * o[1]); x[5][i] = 0.6f * (o[3] - 0.5f * o[0]); } if (nch >= 8) { x[6][i] = 0.5f * (o[0] - o[3]); x[7][i] = 0.5f * (o[1] - o[2]); }
            }
            for (int j = kSp; j < L; ++j) { wob[j].skip (n); mL[j].skip (n); mM[j].skip (n); mH[j].skip (n); }
        }
        void view (float* a, float* b, float& pos) const override { hw.copy (a); std::copy (spec.a, spec.a + 256, b); pos = std::min (1.0f, wetNow); }
    };
} }
