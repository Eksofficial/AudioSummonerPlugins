#pragma once
// Afterimage (after Ashes) and Reverb (after Vault).
#include "FxCore.h"
#include "CabalVault.h"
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
        // Noise: what is left beside the tones (breath, attacks), held as the level of 16 bands of noise that die away with them
        static constexpr int kBands = 16; static constexpr float kBandQ = 3.5f; static float bandHz (float b) { return 150.0f * std::pow (80.0f, b / (float) kBands); }
        float noise = 0, nTo[kBands][8] = {}, nA[kBands][8] = {}, nD[kBands][8] = {}; Glide nAmt; SvfC nC[kBands]; Svf nF[kBands][8]; Rng nRng; bool nLive = false; std::vector<char> taken;
        void clearNoise() { for (int b = 0; b < kBands; ++b) for (int k = 0; k < 8; ++k) { nTo[b][k] = nA[b][k] = nD[b][k] = 0; nF[b][k].clear(); } nLive = false; }
        void prepare (double s, std::uint32_t seed) override
        {
            sr = s; reseed (seed); N = s > 120000 ? 16384 : s > 60000 ? 8192 : 4096; hop = N / 4; half = N / 2; fft.prepare (N); win.resize ((size_t) N); for (int i = 0; i < N; ++i) win[(size_t) i] = (float) ((0.5 - 0.5 * std::cos (2 * kPi * i / N)) * 4.0 / N);
            for (auto& r : ring) r.assign ((size_t) N * 2, 0.0f);
            for (auto& a : amp_) a.assign ((size_t) half + 1, 0.0f); re.assign ((size_t) N, 0.0f); im = re; pow_.assign ((size_t) half + 1, 0.0f); cand.resize ((size_t) half); taken.assign ((size_t) half + 1, 0);
            for (int b = 0; b < kBands; ++b) nC[b].set (sr, bandHz ((float) b + 0.5f), kBandQ);
            reset();
        }
        void reseed (std::uint32_t seed) override { seedV = seed + 131; }
        struct Cand { int k; float p; }; std::vector<Cand> cand;
        void reset() override { for (auto& t : tone) t = T(); rng.seed (seedV); since = 0; job = -1; wpos = 0; written = 0; loud = 0; held = false; count = 0; std::fill (inSpec, inSpec + 256, 0.0f); clearNoise(); nRng.seed (seedV + 7); nAmt = Glide(); noise = 0; }
        std::int64_t written = 0;
        bool adds() const override { return true; }
        int hold() const override { return 2 * N; }
        void tick (const Ctx& c, bool snap) override
        {
            noise = c.m (xAfter, 0) * 0.01f; nAmt.aim (noise, c.k10, snap);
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
            if (nLive)
            {
                bool any = false;
                for (int b = 0; b < kBands; ++b) { const float l = lean (bandHz ((float) b + 0.5f)); for (int k = 0; k < chs; ++k) { nA[b][k] += nD[b][k] * kBlock; const float e = nTo[b][k] * l - nA[b][k], nx = nA[b][k] + e * (e > 0 ? up : dn); nD[b][k] = (nx - nA[b][k]) / kBlock; nTo[b][k] *= dec; any = any || nTo[b][k] > 6.0e-6f || nx > 6.0e-6f; } }
                if (! any) clearNoise();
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
            if (noise <= 0) return;
            // what the tones do not explain: the power in each band away from the peaks, as the level of a band of noise with the same power
            std::fill (taken.begin(), taken.end(), 0); for (int i = 0; i < keep; ++i) for (int k = std::max (0, cand[(size_t) i].k - 2); k <= std::min (half, cand[(size_t) i].k + 2); ++k) taken[(size_t) k] = 1;
            for (int b = 0; b < kBands; ++b)
            {
                const int from_ = std::clamp ((int) (bandHz ((float) b) / bin), 1, half), to_ = std::clamp ((int) (bandHz ((float) b + 1) / bin), from_ + 1, half);
                for (int q = 0; q < chs; ++q)
                {
                    if (q == 3) continue; float sum = 0; for (int k = from_; k < to_; ++k) if (! taken[(size_t) k]) sum += amp_[q][(size_t) k];
                    const float v = std::sqrt (sum * (float) (sr * kBandQ / (kPi * bandHz ((float) b + 0.5f)))); if (v > 1.0e-6f) nLive = true; if (v >= nTo[b][q] * 0.98f) nTo[b][q] = v;
                }
            }
        }
        void run (const Ctx&, float* const* x, int nch, int n) override
        {
            if (nch != chs) { chs = nch; for (auto& t : tone) t = T(); }
            const int m = 2 * N - 1; for (int c = 0; c < nch; ++c) if (c != 3) { float* r = ring[c].data(); for (int i = 0; i < n; ++i) r[(wpos + i) & m] = x[c][i]; std::fill (x[c], x[c] + n, 0.0f); } wpos = (wpos + n) & m; written += n; since += n;
            if (n == kBlock) play (x, nch, std::integral_constant<int, kBlock>()); else play (x, nch, n);
            if (nLive && (nAmt.v > 0 || nAmt.t > 0))
            {
                float white[kBlock];
                for (int c = 0; c < nch; ++c)
                {
                    if (c == 3) continue;
                    for (int i = 0; i < n; ++i) white[i] = nRng.bip();
                    for (int b = 0; b < kBands; ++b) { if (nA[b][c] == 0 && nD[b][c] == 0) continue; float v = nAmt.v; for (int i = 0; i < n; ++i) { v += nAmt.d; x[c][i] += (float) nF[b][c].bp (nC[b], white[i]) * (nA[b][c] + nD[b][c] * (float) (at + i + 1)) * v; } }
                }
            }
            nAmt.skip (n);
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
    // Vault's engine (CabalVault.h), wet only: the module's mix does the rest. Spring puts a chain of stretched all-passes in front of it (the chirp).
    struct Reverb : Module
    {
        static constexpr int kAp = 32, kChirp = 2;
        double sr = 48000; int kind = 0; std::unique_ptr<vlt::Dsp> vault; bool fresh = true; float v[vlt::kNumParams] {}; Glide level; History hw; Spectrum spec; float wetNow = 0; int tailHold = 0;
        int stretch = 5, apPos = 0; std::vector<float> apx, apy;
        void prepare (double s, std::uint32_t) override        // the room is the same for every seed
        {
            sr = s; vault = std::make_unique<vlt::Dsp>(); vault->prepare (s); hw.prepare (s); spec.prepare (s);
            stretch = std::max (2, (int) std::lround (s / 9200.0)); apx.assign ((size_t) kAp * kChirp * (size_t) stretch, 0.0f); apy = apx; reset();
        }
        void reset() override { fresh = true; hw.reset(); spec.reset(); wetNow = 0; apPos = 0; std::fill (apx.begin(), apx.end(), 0.0f); std::fill (apy.begin(), apy.end(), 0.0f); }
        int hard (const Ctx& c) const override { return c.opt (xReverb, 0, 4); }
        void apply (const Ctx& c) override { kind = c.opt (xReverb, 0, 4); reset(); }
        bool adds() const override { return true; }
        int hold() const override { return tailHold; }
        void tick (const Ctx& c, bool snap) override
        {
            const float size = c.p (xReverb, 0), dec = c.p (xReverb, 1), pre = c.p (xReverb, 2); const room::Kind& K = room::kind (kind);
            room::dials (v, kind, size, dec, pre, c.p (xReverb, 5), c.p (xReverb, 6));
            v[vlt::pFreeze] = c.m (xReverb, 0) > 0.5f ? 1.0f : 0.0f; v[vlt::pShim] = c.m (xReverb, 1); v[vlt::pDuck] = c.m (xReverb, 2);      // Vault's own, all off at 0
            vault->setBandTimes (c.p (xReverb, 3), c.p (xReverb, 4)); vault->setParams (v);
            if (fresh) { vault->reset(); vault->setParams (v); }       // everything stands at its dial from the first sample
            // a long decay holds more: the input is turned down to match, as before
            const double g2 = std::pow (10.0, -6.0 * room::meanSeconds (K, size) / std::max (0.1f, dec));
            level.aim ((float) (K.level * std::pow (std::max (1.0e-4, 1.0 - g2), 0.36)), c.k10, snap || fresh); fresh = false;
            tailHold = (int) ((pre * 0.001 + 0.3) * sr); hw.tick (dbTo01 (gainToDb (wetNow), -72)); wetNow *= 0.8f; spec.tick();
        }
        void run (const Ctx&, float* const* x, int nch, int n) override
        {
            double in[8] = {}, out[8];
            for (int i = 0; i < n; ++i)
            {
                const float g = level.next();
                for (int s = 0; s < nch; ++s) in[s] = x[s][i];
                if (kind == room::spring)
                {
                    for (int s = 0; s < nch; ++s)
                    {
                        if (s < 2 || s == 3) continue;
                        in[s] = 0; in[s & 1] += 0.7 * x[s][i];
                    }
                    for (int side = 0; side < kChirp; ++side)
                    {
                        float v_ = (float) in[side]; float *X = &apx[(size_t) (apPos * kAp * kChirp)] + side * kAp, *Y = &apy[(size_t) (apPos * kAp * kChirp)] + side * kAp;
                        for (int a = 0; a < kAp; ++a) { const float o = 0.62f * (v_ - Y[a]) + X[a]; X[a] = tiny (v_); Y[a] = tiny (o); v_ = o; }
                        in[side] = v_;
                    }
                    if (++apPos >= stretch) apPos = 0;
                }
                vault->processMulti (in, nch, out);
                for (int s = 0; s < nch; ++s) if (s != 3) x[s][i] = (float) out[s] * g;
                wetNow = std::max (wetNow, std::max (std::abs (x[0][i]), std::abs (x[1][i]))); spec.push (0.5f * (x[0][i] + x[1][i]), 0);
            }
        }
        void view (float* a, float* b, float& pos) const override { hw.copy (a); std::copy (spec.a, spec.a + 256, b); pos = std::min (1.0f, wetNow); }
    };
} }
