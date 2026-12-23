#pragma once

// Conclave: Relic, the resynthesis engine. Plain C++, no JUCE.
// analyseRelic() reads a Recording off the audio thread into tracks of partials (up to 512 at once), 32 bands of noise, a
// spectral envelope and a root pitch; SpiritRelic plays it back by one of four methods: Gilded, Tapestry, Voice, Mirror.
// cnc::spec holds the small shared parts that SpiritDust.h and SpiritChoir.h use too.
//
// The sine bank works on 8 partials at a time in plain loops that a compiler can turn into vector code, with a 32-bit phase per
// partial (it never drifts) and one shared rate per sample, so bend, glide and the FM tie are exact inside a block.

#include "AshesAnalysis.h"      // ash::Fft
#include "ConclaveSpirit.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <map>
#include <mutex>
#if defined (__SSE2__) || defined (_M_X64) || (defined (_M_IX86_FP) && _M_IX86_FP >= 2)
 #define CNC_SSE 1
 #include <emmintrin.h>
#elif defined (__ARM_NEON) || defined (_M_ARM64)
 #define CNC_NEON 1
 #include <arm_neon.h>
#endif

namespace cnc
{
    namespace spec
    {
        constexpr double kPi = 3.14159265358979323846, kTau = 2.0 * kPi;
        constexpr float kFmIndex = 2.0f;     // tie FM at full depth: radians on the note's fundamental (harmonic k gets k times that)
        constexpr int kNB = 32;              // noise bands

        struct Rng
        {
            std::uint32_t s = 1;
            void seed (std::uint32_t x) { x += 0x9e3779b9u; x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; s = x | 1u; }
            std::uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
            float uni() { return (float) (next() >> 8) * (1.0f / 16777216.0f); }
            float bip() { return uni() * 2.0f - 1.0f; }
        };

        inline float velGain (float v) { return 0.4f + 0.762f * std::clamp (v, 0.0f, 1.0f); }   // 1 at velocity 100 of 127
        inline float okHz (float hz) { return hz > 4.0f ? (hz < 24000.0f ? hz : 24000.0f) : 4.0f; }  // (a NaN reads as 4)
        inline float pct (float v) { return v > 0.0f ? (v < 100.0f ? v * 0.01f : 1.0f) : 0.0f; }

        // sin (pi x) for x in -1..1, to 5e-8
        inline float sinPi (float x)
        {
            const float ax = x < 0.0f ? -x : x, b = 1.0f - ax, u = ax * b;
            return x * b * (3.14158603f + u * (3.14184888f + u * (1.1123956f + u * 0.21931601f)));
        }
        // 2^x, n a multiple of 8, x held in -100..40
        inline void exp2Lanes (const float* x, float* y, int n)
        {
            for (int i = 0; i < n; i += 8)
            {
                std::int32_t ib[8]; float p[8], fb[8];
                for (int k = 0; k < 8; ++k)
                {
                    float v = x[i + k]; v = v > -100.0f ? v : -100.0f; v = v < 40.0f ? v : 40.0f; v += 127.0f;
                    const std::int32_t e = (std::int32_t) v; const float f = v - (float) e;
                    ib[k] = e * (1 << 23);
                    p[k] = 0.9999999f + f * (0.69315449f + f * (0.24014182f + f * (0.05586034f + f * (0.00894959f + f * 0.00189375f))));
                }
                std::memcpy (fb, ib, sizeof fb);
                for (int k = 0; k < 8; ++k) y[i + k] = fb[k] * p[k];
            }
        }

        // Four floats at once. Compilers turn the plain loops into this only at some settings (gcc loses it at -O3), so the busy loops
        // say it outright; the last version is for machines without either.
       #if CNC_SSE
        struct V4 { __m128 v; static V4 at (const float* p) { return { _mm_loadu_ps (p) }; } static V4 all (float x) { return { _mm_set1_ps (x) }; } void to (float* p) const { _mm_storeu_ps (p, v); }
            static V4 phase (const std::uint32_t* p) { return { _mm_cvtepi32_ps (_mm_loadu_si128 (reinterpret_cast<const __m128i*> (p))) }; } static void turn (std::uint32_t* p, V4 d) { auto* q = reinterpret_cast<__m128i*> (p); _mm_storeu_si128 (q, _mm_add_epi32 (_mm_loadu_si128 (q), _mm_cvttps_epi32 (d.v))); }
            V4 abs() const { return { _mm_andnot_ps (_mm_set1_ps (-0.0f), v) }; } };
        inline V4 operator+ (V4 a, V4 b) { return { _mm_add_ps (a.v, b.v) }; } inline V4 operator- (V4 a, V4 b) { return { _mm_sub_ps (a.v, b.v) }; } inline V4 operator* (V4 a, V4 b) { return { _mm_mul_ps (a.v, b.v) }; }
        inline V4 least (V4 a, V4 b) { return { _mm_min_ps (a.v, b.v) }; } inline V4 most (V4 a, V4 b) { return { _mm_max_ps (a.v, b.v) }; }
       #elif CNC_NEON
        struct V4 { float32x4_t v; static V4 at (const float* p) { return { vld1q_f32 (p) }; } static V4 all (float x) { return { vdupq_n_f32 (x) }; } void to (float* p) const { vst1q_f32 (p, v); }
            static V4 phase (const std::uint32_t* p) { return { vcvtq_f32_s32 (vreinterpretq_s32_u32 (vld1q_u32 (p))) }; } static void turn (std::uint32_t* p, V4 d) { vst1q_u32 (p, vaddq_u32 (vld1q_u32 (p), vreinterpretq_u32_s32 (vcvtq_s32_f32 (d.v)))); }
            V4 abs() const { return { vabsq_f32 (v) }; } };
        inline V4 operator+ (V4 a, V4 b) { return { vaddq_f32 (a.v, b.v) }; } inline V4 operator- (V4 a, V4 b) { return { vsubq_f32 (a.v, b.v) }; } inline V4 operator* (V4 a, V4 b) { return { vmulq_f32 (a.v, b.v) }; }
        inline V4 least (V4 a, V4 b) { return { vminq_f32 (a.v, b.v) }; } inline V4 most (V4 a, V4 b) { return { vmaxq_f32 (a.v, b.v) }; }
       #else
        struct V4 { float v[4]; static V4 at (const float* p) { V4 r; for (int i = 0; i < 4; ++i) r.v[i] = p[i]; return r; } static V4 all (float x) { return { { x, x, x, x } }; } void to (float* p) const { for (int i = 0; i < 4; ++i) p[i] = v[i]; }
            static V4 phase (const std::uint32_t* p) { V4 r; for (int i = 0; i < 4; ++i) r.v[i] = (float) (std::int32_t) p[i]; return r; } static void turn (std::uint32_t* p, V4 d) { for (int i = 0; i < 4; ++i) p[i] += (std::uint32_t) (std::int32_t) d.v[i]; }
            V4 abs() const { V4 r; for (int i = 0; i < 4; ++i) r.v[i] = std::abs (v[i]); return r; } };
        template <class F> inline V4 each (V4 a, V4 b, F f) { V4 r; for (int i = 0; i < 4; ++i) r.v[i] = f (a.v[i], b.v[i]); return r; }
        inline V4 operator+ (V4 a, V4 b) { return each (a, b, [] (float x, float y) { return x + y; }); } inline V4 operator- (V4 a, V4 b) { return each (a, b, [] (float x, float y) { return x - y; }); } inline V4 operator* (V4 a, V4 b) { return each (a, b, [] (float x, float y) { return x * y; }); }
        inline V4 least (V4 a, V4 b) { return each (a, b, [] (float x, float y) { return x < y ? x : y; }); } inline V4 most (V4 a, V4 b) { return each (a, b, [] (float x, float y) { return x > y ? x : y; }); }
       #endif
        inline float sum4 (V4 a) { float t[4]; a.to (t); return (t[0] + t[1]) + (t[2] + t[3]); }

        // a partial of the bank; lists are padded with silent ones to a multiple of 8
        struct BankList
        {
            std::uint32_t ph[512]; float inc[512], a[512], da[512], gl[512], gr[512]; int slot[512]; int n = 0;
        };
        inline void sineBank (BankList& b, const float* rate, int n, float* L, float* R)
        {
            float sL[kBlock * 4], sR[kBlock * 4]; for (int i = 0; i < n * 4; ++i) sL[i] = sR[i] = 0.0f;
            const V4 one = V4::all (1), unit = V4::all (4.656612873e-10f), top = V4::all (2.0e9f), low = V4::all (-2.0e9f), k0 = V4::all (3.14158603f), k1 = V4::all (3.14184888f), k2 = V4::all (1.1123956f), k3 = V4::all (0.21931601f);
            auto sine = [&] (const std::uint32_t* p) { const V4 x = V4::phase (p) * unit, rest = one - x.abs(), u = x.abs() * rest; return x * rest * (k0 + u * (k1 + u * (k2 + u * k3))); };
            for (int g = 0; g < b.n; g += 8)
            {
                V4 a0 = V4::at (b.a + g), a1 = V4::at (b.a + g + 4); const V4 d0 = V4::at (b.da + g), d1 = V4::at (b.da + g + 4), i0 = V4::at (b.inc + g), i1 = V4::at (b.inc + g + 4);
                const V4 l0 = V4::at (b.gl + g), l1 = V4::at (b.gl + g + 4), r0 = V4::at (b.gr + g), r1 = V4::at (b.gr + g + 4); std::uint32_t* const p = b.ph + g;
                for (int j = 0; j < n; ++j)
                {
                    a0 = a0 + d0; a1 = a1 + d1; const V4 s0 = sine (p) * a0, s1 = sine (p + 4) * a1, rt = V4::all (rate[j]);
                    (V4::at (sL + j * 4) + (s0 * l0 + s1 * l1)).to (sL + j * 4); (V4::at (sR + j * 4) + (s0 * r0 + s1 * r1)).to (sR + j * 4);
                    V4::turn (p, most (least (i0 * rt, top), low)); V4::turn (p + 4, most (least (i1 * rt, top), low));
                }
                a0.to (b.a + g); a1.to (b.a + g + 4);
            }
            for (int j = 0; j < n; ++j) { L[j] += sum4 (V4::at (sL + j * 4)); R[j] += sum4 (V4::at (sR + j * 4)); }
        }

        // N band-passes side by side, each two two-pole sections: coefficients and the gain that brings white noise (rms 1) to rms 1
        template <int N> struct BankCoef { float b0[N], a1[N], a2[N], norm[N]; float hz[N]; };
        template <int N> struct BankState
        {
            float z[4][N];
            void clear() { std::memset (z, 0, sizeof z); }
            void flush() { for (auto& r : z) for (auto& x : r) if (std::abs (x) < 1.0e-15f) x = 0.0f; }
        };
        template <int N> std::shared_ptr<const BankCoef<N>> bankFor (double sr, double lo, double hi)   // lo and hi: the outer edges
        {
            static std::mutex m; static std::map<std::int64_t, std::weak_ptr<const BankCoef<N>>> made;
            const std::lock_guard<std::mutex> g (m); auto& w = made[(std::int64_t) std::llround (sr * 16.0) * 100003 + (std::int64_t) (lo + hi)];
            if (auto have = w.lock()) return have;
            auto c = std::make_shared<BankCoef<N>>();
            const double step = std::pow (hi / lo, 1.0 / N), q = 0.62 / (std::sqrt (step) - 1.0 / std::sqrt (step));
            for (int b = 0; b < N; ++b)
            {
                const double f = lo * std::pow (step, b + 0.5), ff = std::min (f, 0.47 * sr); c->hz[b] = (float) f;
                const double wn = kTau * ff / sr, al = std::sin (wn) / (2.0 * q), a0 = 1.0 + al;
                c->b0[b] = (float) (al / a0); c->a1[b] = (float) (-2.0 * std::cos (wn) / a0); c->a2[b] = (float) ((1.0 - al) / a0);
                // the power of its impulse response = the gain for white noise
                double z[4] = {}, e = 0.0; const int len = (int) (sr * 6.0 * q / ff) + 16;
                for (int i = 0; i < len; ++i)
                {
                    double x = i == 0 ? 1.0 : 0.0;
                    for (int s = 0; s < 2; ++s)
                    {
                        const double y = c->b0[b] * x + z[2 * s]; z[2 * s] = z[2 * s + 1] - c->a1[b] * y; z[2 * s + 1] = -c->b0[b] * x - c->a2[b] * y; x = y;
                    }
                    e += x * x;
                }
                c->norm[b] = f < 0.47 * sr ? (float) (1.0 / std::sqrt (e + 1.0e-30)) : 0.0f;
            }
            w = c; return c;
        }
        // eight bands at a time over n samples: in (j, x) fills the eight inputs, out (j, y) takes the eight outputs
        template <int N, class In, class Out> inline void bankGroup (const BankCoef<N>& c, BankState<N>& s, int g, int n, In&& in, Out&& out)
        {
            struct Q { V4 b0, a1, a2, z0, z1, z2, z3; } q[2];
            for (int h = 0; h < 2; ++h) { const int i = g + 4 * h; q[h] = { V4::at (c.b0 + i), V4::at (c.a1 + i), V4::at (c.a2 + i), V4::at (s.z[0] + i), V4::at (s.z[1] + i), V4::at (s.z[2] + i), V4::at (s.z[3] + i) }; }
            for (int j = 0; j < n; ++j)
            {
                float x[8], y[8]; in (j, x);
                for (int h = 0; h < 2; ++h)
                {
                    auto& t = q[h]; const V4 bx = t.b0 * V4::at (x + 4 * h), v = bx + t.z0; t.z0 = t.z1 - t.a1 * v; t.z1 = V4::all (0) - bx - t.a2 * v;
                    const V4 bv = t.b0 * v, w = bv + t.z2; t.z2 = t.z3 - t.a1 * w; t.z3 = V4::all (0) - bv - t.a2 * w; w.to (y + 4 * h);
                }
                out (j, y);
            }
            for (int h = 0; h < 2; ++h) { const int i = g + 4 * h; q[h].z0.to (s.z[0] + i); q[h].z1.to (s.z[1] + i); q[h].z2.to (s.z[2] + i); q[h].z3.to (s.z[3] + i); }
        }
        // one input through all bands with gains that ramp, summed
        template <int N> inline void bankFilter (const BankCoef<N>& c, BankState<N>& s, const float* in, float* g, const float* dg, float* out, int n)
        {
            float sum[kBlock][8] = {};
            for (int i = 0; i < N; i += 8)
            {
                float a[8], d[8]; for (int k = 0; k < 8; ++k) { a[k] = g[i + k]; d[k] = dg[i + k]; }
                bankGroup (c, s, i, n, [&] (int j, float* x) { const float v = in[j]; for (int k = 0; k < 8; ++k) x[k] = v; }, [&] (int j, const float* y) { float* t = sum[j]; for (int k = 0; k < 8; ++k) { a[k] += d[k]; t[k] += y[k] * a[k]; } });
                for (int k = 0; k < 8; ++k) g[i + k] = a[k];
            }
            for (int j = 0; j < n; ++j) { const float* a = sum[j]; out[j] = (a[0] + a[1]) + (a[2] + a[3]) + ((a[4] + a[5]) + (a[6] + a[7])); }
        }
        // white noise in 32 bands, each with its own level
        struct NoiseBank
        {
            std::uint32_t r[kNB]; float g[kNB]; BankState<kNB> st;
            void start (std::uint32_t seed) { for (int b = 0; b < kNB; ++b) { Rng q; q.seed (seed + 7919u * (std::uint32_t) b); r[b] = q.next(); } for (auto& x : g) x = 0; st.clear(); }
            void render (const BankCoef<kNB>& c, const float* target, int n, float* out)
            {
                float dg[kNB]; float top = 0;
                for (int b = 0; b < kNB; ++b) { const float t = target[b] * c.norm[b]; dg[b] = (t - g[b]) / (float) n; top = std::max (top, std::max (t, g[b])); }
                if (top < 1.0e-7f) { for (auto& x : g) x = 0; return; }
                float sum[kBlock][8] = {};
                for (int i = 0; i < kNB; i += 8)
                {
                    float a[8], d[8]; std::uint32_t q[8]; float most = 0;
                    for (int k = 0; k < 8; ++k) { a[k] = g[i + k]; d[k] = dg[i + k]; q[k] = r[i + k]; most = std::max (most, std::max (a[k], a[k] + d[k] * (float) n)); }
                    if (most < 1.0e-6f) { for (int k = 0; k < 8; ++k) g[i + k] = 0; continue; }
                    bankGroup (c, st, i, n, [&] (int, float* x) { for (int k = 0; k < 8; ++k) { std::uint32_t v = q[k]; v ^= v << 13; v ^= v >> 17; v ^= v << 5; q[k] = v; x[k] = (float) (std::int32_t) v * (4.656612873e-10f * 1.7320508f); } },
                                   [&] (int j, const float* y) { float* t = sum[j]; for (int k = 0; k < 8; ++k) { a[k] += d[k]; t[k] += y[k] * a[k]; } });
                    for (int k = 0; k < 8; ++k) { g[i + k] = a[k]; r[i + k] = q[k]; }
                }
                for (int j = 0; j < n; ++j) { const float* a = sum[j]; out[j] += (a[0] + a[1]) + (a[2] + a[3]) + ((a[4] + a[5]) + (a[6] + a[7])); }
            }
        };
        // an engine's own spectrum in the 24 bands of the Vocode fallback: a filter bank on its output that only runs while it is asked for
        struct Ear
        {
            std::shared_ptr<const BankCoef<kBands>> c; BankState<kBands> st; float pw[kBands]; mutable int wanted = 0; double sr = 48000;
            void prepare (double rate) { sr = rate; c = bankFor<kBands> (rate, 80.0, 12000.0); reset(); }
            void reset() { st.clear(); for (auto& x : pw) x = 0; wanted = 0; }
            void run (const float* L, const float* R, int n)
            {
                if (wanted <= 0 || c == nullptr) return;
                if (--wanted == 0) { st.clear(); for (auto& x : pw) x = 0; return; }
                const float k = (float) (1.0 - std::exp (-1.0 / (0.012 * sr)));
                for (int i = 0; i < kBands; i += 8)
                {
                    float p[8]; for (int b = 0; b < 8; ++b) p[b] = pw[i + b];
                    bankGroup (*c, st, i, n, [&] (int j, float* x) { const float m = 0.5f * (L[j] + R[j]); for (int b = 0; b < 8; ++b) x[b] = m; }, [&] (int, const float* y) { for (int b = 0; b < 8; ++b) p[b] += (y[b] * y[b] - p[b]) * k; });
                    for (int b = 0; b < 8; ++b) pw[i + b] = p[b];
                }
                st.flush(); for (auto& x : pw) if (x < 1.0e-20f) x = 0;
            }
            void get (float out[kBands]) const { wanted = 1500; for (int b = 0; b < kBands; ++b) out[b] = std::sqrt (pw[b]) * 1.2f; }
        };

        // stereo low-pass, 12 dB an octave, whose cutoff glides across a block
        struct Lp2
        {
            float g = -1, s1[2] = {}, s2[2] = {};
            void reset() { g = -1; s1[0] = s1[1] = s2[0] = s2[1] = 0; }
            void run (float* L, float* R, int n, double fc, double sr)
            {
                const float t = (float) std::tan (kPi * std::clamp (fc, 10.0, 0.46 * sr) / sr); if (g < 0) g = t;
                const float dg = (t - g) / (float) n;
                for (int i = 0; i < n; ++i)
                {
                    g += dg; const float a1 = 1.0f / (1.0f + g * (g + 1.4142135f)), a2 = g * a1, a3 = g * a2; float* const ch[2] = { L, R };
                    for (int c = 0; c < 2; ++c)
                    {
                        const float v3 = ch[c][i] - s2[c], v1 = a1 * s1[c] + a2 * v3, v2 = s2[c] + a2 * s1[c] + a3 * v3;
                        s1[c] = 2 * v1 - s1[c]; s2[c] = 2 * v2 - s2[c]; ch[c][i] = v2;
                    }
                }
                for (int c = 0; c < 2; ++c) { if (std::abs (s1[c]) < 1.0e-15f) s1[c] = 0; if (std::abs (s2[c]) < 1.0e-15f) s2[c] = 0; }
            }
        };

        // how a held engine ends: after release() the layer's own amp envelope is in charge, so the engine only leans down by 3 dB a
        // second (gone within 30 s, the longest release); choke() damps it in about 40 ms.
        struct Ending
        {
            bool released = false, choked = false, done = false; double fade = 1, damp = 1, kFade = 1, kDamp = 1; float peak = 0; int quiet = 0; double sr = 48000;
            void prepare (double rate) { sr = rate; kFade = std::pow (10.0, -3.0 / 20.0 / sr); kDamp = std::exp (-1.0 / (0.006 * sr)); }
            void start() { released = choked = done = false; fade = damp = 1; peak = 0; quiet = 0; }
            void strike() { choked = done = false; quiet = 0; }
            void run (float* L, float* R, int n)
            {
                float top = 0;
                for (int i = 0; i < n; ++i)
                {
                    if (released) fade *= kFade;
                    if (choked) damp *= kDamp; else if (damp < 1) damp = std::min (1.0, damp + 1.0 / (0.002 * sr));
                    const float g = (float) (fade * damp); L[i] = guard (L[i] * g); R[i] = guard (R[i] * g); top = std::max (top, std::max (std::abs (L[i]), std::abs (R[i])));
                }
                if (fade < 1.0e-6) fade = 0;
                if (damp < 1.0e-7) damp = 0;
                peak = std::max (top, peak * 0.93f); if (peak < 1.0e-9f) peak = 0;
                quiet = top < 3.1623e-5f ? std::min (quiet + n, 1 << 28) : 0;
            }
            // untouched up to 0 dBFS; beyond it, bent so that nothing passes +5.6 dBFS. A note at sensible settings never gets there.
            static float guard (float x) { const float a = std::abs (x); return a <= 1 ? x : (x < 0 ? -1.0f : 1.0f) * (1 + 0.9f * (1 - 1 / (1 + (a - 1) / 0.9f))); }
            bool over() const { return quiet > (int) (0.05 * sr) && (done || choked || fade < 3.0e-5); }
        };

        // the pitch of a sound: the median over its voiced moments of the normalised autocorrelation's first strong peak; 0 = none
        inline double detectPitch (const std::vector<float>& x, double sr, std::atomic<float>* progress = nullptr, float share = 0)
        {
            int n = 4096; while (n < sr * 0.08) n *= 2;
            const int len = (int) x.size(), hop = std::max (n / 4, len / 600);
            ash::Fft fft; fft.prepare (2 * n); std::vector<double> re, im, sq ((size_t) n + 1); std::vector<float> nsdf ((size_t) n / 2); std::vector<std::pair<double, double>> got;
            for (int at = 0; at == 0 || at + n / 2 < len; at += hop)
            {
                if (progress != nullptr) progress->store (share * (float) at / (float) std::max (1, len));
                re.assign ((size_t) (2 * n), 0.0); im.assign ((size_t) (2 * n), 0.0); double e = 0;
                for (int i = 0; i < n && at + i < len; ++i) { re[(size_t) i] = x[(size_t) (at + i)]; e += re[(size_t) i] * re[(size_t) i]; }
                if (e / n < 1.0e-8) continue;
                sq[0] = 0; for (int i = 0; i < n; ++i) sq[(size_t) i + 1] = sq[(size_t) i] + re[(size_t) i] * re[(size_t) i];
                fft.forward (re.data(), im.data());
                for (int i = 0; i < 2 * n; ++i) { re[(size_t) i] = re[(size_t) i] * re[(size_t) i] + im[(size_t) i] * im[(size_t) i]; im[(size_t) i] = 0; }
                fft.forward (re.data(), im.data());
                const int maxLag = std::min (n / 2 - 2, (int) (sr / 25.0)), minLag = std::max (2, (int) (sr / 3000.0));
                for (int t = 0; t <= maxLag + 1; ++t) { const double m = sq[(size_t) (n - t)] + sq[(size_t) n] - sq[(size_t) t]; nsdf[(size_t) t] = m > 1.0e-12 ? (float) (2.0 * re[(size_t) t] / (2 * n) / m) : 0; }
                int t = 1; while (t < maxLag && nsdf[(size_t) t] > 0) ++t;
                float best = 0; std::vector<int> pk;
                for (t = std::max (t, minLag); t < maxLag; ++t) if (nsdf[(size_t) t] > nsdf[(size_t) t - 1] && nsdf[(size_t) t] >= nsdf[(size_t) t + 1] && nsdf[(size_t) t] > 0) { pk.push_back (t); best = std::max (best, nsdf[(size_t) t]); }
                if (best < 0.8f) continue;
                for (int p : pk) if (nsdf[(size_t) p] >= 0.9f * best)
                {
                    const double a = nsdf[(size_t) p - 1], b = nsdf[(size_t) p], c = nsdf[(size_t) p + 1], den = a - 2 * b + c;
                    got.push_back ({ sr / (p + (den < 0 ? std::clamp (0.5 * (a - c) / den, -0.5, 0.5) : 0.0)), e * best }); break;
                }
            }
            if (got.empty()) return 0;
            std::sort (got.begin(), got.end()); double sum = 0, run = 0; for (auto& g : got) sum += g.second;
            for (auto& g : got) { run += g.second; if (run >= 0.5 * sum) return g.first; }
            return got.back().first;
        }

        // The pitch every `hop` samples, near f0 (within half an octave): four periods at a time. Empty when the sound does not hold one pitch.
        inline std::vector<float> pitchLine (const std::vector<float>& x, double sr, double f0, int hop)
        {
            const int len = (int) x.size(), count = len / hop + 2, lo = (int) (sr / f0 / 1.42), hi = (int) (sr / f0 * 1.42) + 2; int n = 512; while (n < 4.2 * sr / f0) n *= 2;
            const int win = std::min (n, (int) (4.2 * sr / f0)); ash::Fft fft; fft.prepare (2 * n); std::vector<double> re, im, sq ((size_t) win + 1); std::vector<float> f ((size_t) count, 0.0f); double good = 0, all = 0;
            for (int k = 0; k < count; ++k)
            {
                re.assign ((size_t) (2 * n), 0.0); im.assign ((size_t) (2 * n), 0.0); const int at = k * hop - win / 2; double e = 0;
                for (int i = 0; i < win; ++i) if (at + i >= 0 && at + i < len) { re[(size_t) i] = x[(size_t) (at + i)]; e += re[(size_t) i] * re[(size_t) i]; }
                all += e; if (e / win < 1.0e-9) continue;
                sq[0] = 0; for (int i = 0; i < win; ++i) sq[(size_t) i + 1] = sq[(size_t) i] + re[(size_t) i] * re[(size_t) i];
                fft.forward (re.data(), im.data()); for (int i = 0; i < 2 * n; ++i) { re[(size_t) i] = re[(size_t) i] * re[(size_t) i] + im[(size_t) i] * im[(size_t) i]; im[(size_t) i] = 0; } fft.forward (re.data(), im.data());
                auto at2 = [&] (int t) { const double m = sq[(size_t) (win - t)] + sq[(size_t) win] - sq[(size_t) t]; return m > 1.0e-12 ? re[(size_t) t] / n / m : 0.0; };
                double best = 0.75; int bt = 0; for (int t = std::max (2, lo); t <= std::min (hi, win - 2); ++t) { const double v = at2 (t); if (v > best && v >= at2 (t - 1) && v >= at2 (t + 1)) { best = v; bt = t; } }
                if (bt == 0) continue;
                const double a = at2 (bt - 1), c = at2 (bt + 1), den = a - 2 * best + c; f[(size_t) k] = (float) (sr / (bt + (den < 0 ? std::clamp (0.5 * (a - c) / den, -0.5, 0.5) : 0.0))); good += e;
            }
            if (good < 0.6 * all) return {};
            int last = -1; for (int k = 0; k < count; ++k) if (f[(size_t) k] > 0) { for (int j = last + 1; j < k; ++j) f[(size_t) j] = last < 0 ? f[(size_t) k] : f[(size_t) last] + (f[(size_t) k] - f[(size_t) last]) * (float) (j - last) / (float) (k - last); last = k; }
            for (int j = last + 1; j < count; ++j) f[(size_t) j] = f[(size_t) last];
            std::vector<float> g = f; for (int k = 1; k + 1 < count; ++k) { const float a = f[(size_t) k - 1], b = f[(size_t) k], c = f[(size_t) k + 1]; g[(size_t) k] = std::max (std::min (a, b), std::min (std::max (a, b), c)); }
            for (int k = 1; k + 1 < count; ++k) f[(size_t) k] = 0.25f * g[(size_t) k - 1] + 0.5f * g[(size_t) k] + 0.25f * g[(size_t) k + 1];
            return f;
        }

        // The sound a layer has before one is dropped on it: a 5 s sung glass tone on C3 with breath, slowly turning. Made once.
        inline std::shared_ptr<const Recording> builtInSound()
        {
            static const std::shared_ptr<const Recording> made = []
            {
                auto r = std::make_shared<Recording>(); r->name = "Built in"; r->sr = 48000; r->rootHz = 130.8127827; r->id = 1;
                const int n = 5 * 48000; r->L.assign ((size_t) n, 0); r->R.assign ((size_t) n, 0); Rng q; q.seed (77);
                for (int h = 1; h <= 96; ++h)
                {
                    const double pan = h == 1 ? 0 : 0.5 * q.bip(), gl = std::sqrt (0.5 - 0.5 * pan), gr = std::sqrt (0.5 + 0.5 * pan);
                    const double sr1 = 0.11 + 0.5 * q.uni(), sp = kTau * q.uni(), f = r->rootHz * h; double ph = q.uni();
                    double a = 0, da = 0;
                    for (int i = 0; i < n; ++i)
                    {
                        if ((i & 63) == 0)
                        {
                            const double t = i / 48000.0, v = 0.5 - 0.5 * std::cos (kTau * t / 3.7);
                            auto bump = [&] (double c, double w, double g) { const double d = std::log2 (f / c) / w; return g * std::exp (-0.5 * d * d); };
                            const double env = 0.35 * std::pow (h, -1.1) + (bump (330 + 370 * v, 0.55, 1.0) + bump (900 + 700 * v, 0.4, 0.55) + bump (2700, 0.35, 0.22) + bump (3700, 0.3, 0.13) + bump (7000, 0.5, 0.03)) * std::pow (h, -0.25);
                            const double to = env * (1 + 0.35 * std::sin (kTau * sr1 * t + sp)) * (1 - std::exp (-t / (0.004 + 0.05 / h))) * (1 + 1.2 * std::exp (-t * (2.0 + 0.5 * h)));
                            da = (to - a) / 64;
                        }
                        a += da; const double s = a * std::sin (kTau * ph); ph += f / 48000.0; if (ph >= 1) ph -= 1;
                        r->L[(size_t) i] += (float) (s * gl); r->R[(size_t) i] += (float) (s * gr);
                    }
                }
                double l1 = 0, l2 = 0, r1 = 0, r2 = 0, pk = 0;
                for (int i = 0; i < n; ++i)
                {
                    auto air = [&] (double& a, double& b) { const double x = q.bip(); a += (x - a) * 0.45; b += (a - b) * 0.12; return 0.05 * (a - b) * (1 + 3 * std::exp (-i / 2400.0)); };
                    const double end = std::min (1.0, (n - i) / 9600.0);
                    r->L[(size_t) i] = (float) ((r->L[(size_t) i] + air (l1, l2)) * end); r->R[(size_t) i] = (float) ((r->R[(size_t) i] + air (r1, r2)) * end);
                    pk = std::max (pk, (double) std::max (std::abs (r->L[(size_t) i]), std::abs (r->R[(size_t) i])));
                }
                for (auto* c : { &r->L, &r->R }) for (auto& x : *c) x = (float) (x * 0.5 / pk);
                return r;
            }();
            return made;
        }
    }

    //==========================================================================
    namespace relic
    {
        constexpr int kSlots = 512, kEnv = 48;
        constexpr float kLfLo = 4.0f, kLfStep = 11.0f / 65535.0f;         // log2 Hz of the stored frequencies: 16 Hz to 32 kHz in 0.2 cent steps
        constexpr float kEnvLo = 5.9f, kEnvStep = 8.1f / (kEnv - 1);      // the envelope's points: 60 Hz to 16 kHz
        constexpr std::uint32_t kMagic = 0x52454c31;

        struct Analysis
        {
            std::uint32_t magic = kMagic;                                  // first, so that another engine's analysis is never read as ours
            int frames = 0, stride = 0; double hopSec = 0.00533, seconds = 0, rootHz = 0; float gain = 1; bool builtIn = false;
            float aScale = 1;                                              // amplitude = aScale x (stored / 65535)^4
            std::vector<std::uint16_t> lf, am; std::vector<std::int8_t> pn; // [frame * stride + slot]; the strongest tracks have the lowest slots
            std::vector<float> env, noise, tone, pack;                     // [frame * kEnv]: log2 amplitude; [frame * kNB]: rms; per frame: power of the partials
            size_t bytes() const { return lf.size() * 5 + (env.size() + noise.size() + tone.size()) * 4; }
        };

        struct Peak { float f, a, err, pan, e; int own; };
        struct Track { int first = 0; std::vector<Peak> p; double e = 0; };
    }

    // Reads a recording. Off the audio thread; about 1 s for 10 s of sound. Null if there is nothing to read.
    inline std::shared_ptr<const void> analyseRelic (const Recording& rec, std::atomic<float>* progress)
    {
        using namespace relic; using spec::kNB; using spec::kTau;
        if (progress != nullptr) progress->store (0);
        const double sr = rec.sr > 1000.0 ? rec.sr : 48000.0;
        const int len = (int) std::min (rec.L.size(), (size_t) (30.0 * sr)); const bool stereo = rec.R.size() >= rec.L.size() && ! rec.R.empty();
        double energy = 0; std::vector<float> mono ((size_t) len);
        for (int i = 0; i < len; ++i) { float l = rec.L[(size_t) i], r = stereo ? rec.R[(size_t) i] : l; if (! std::isfinite (l)) l = 0; if (! std::isfinite (r)) r = 0; mono[(size_t) i] = 0.5f * (l + r); energy += l * l + r * r; }
        if (len < 64 || energy < 1.0e-9) { if (progress != nullptr) progress->store (1); return nullptr; }
        auto out = std::make_shared<Analysis>(); auto& s = *out;
        const double given = rec.rootHz > 10.0 ? rec.rootHz : 0.0, heard = given > 0 ? given : spec::detectPitch (mono, sr, progress, 0.08f);

        // ---- window: seven periods if there is a pitch, so that neighbouring harmonics stand apart
        const int k = sr > 130000 ? 4 : sr > 60000 ? 2 : 1, hop = 256 * k;
        int N = 4096 * k; if (heard > 0) { N = 2048 * k; while (N < 7.0 * sr / heard && N < 8192 * k) N *= 2; }
        const int half = N / 2, frames = std::max (2, (len + hop - 1) / hop + 1); const double df = sr / N;
        ash::Fft fl; fl.prepare (N);
        std::vector<double> wl ((size_t) N), re ((size_t) N), im ((size_t) N), pl ((size_t) half + 1), pr ((size_t) half + 1), pw ((size_t) half + 1);
        double sw = 0, sw2 = 0;
        for (int i = 0; i < N; ++i) { wl[(size_t) i] = 0.5 - 0.5 * std::cos (kTau * i / N); sw += wl[(size_t) i]; sw2 += wl[(size_t) i] * wl[(size_t) i]; }
        auto lobe = [] (double x) { x = std::abs (x); if (x < 1.0e-6) return 1.0; if (std::abs (x - 1) < 1.0e-6) return 0.5; const double p = spec::kPi * x; return std::sin (p) / (p * (1 - x * x)); };
        std::vector<float> in[2]; for (int c = 0; c < (stereo ? 2 : 1); ++c) { in[c].assign ((size_t) len, 0.0f); const auto& v = c == 0 ? rec.L : rec.R; for (int i = 0; i < len; ++i) in[c][(size_t) i] = std::isfinite (v[(size_t) i]) ? v[(size_t) i] : 0.0f; }

        // ---- a pitch that moves (a voice, a bowed string) is ironed flat first: the sound is read at a changing speed so that its
        // harmonics stand still for the long window, and the movement is put back on the partials that are found
        std::vector<double> centre ((size_t) frames), bend ((size_t) frames, 1.0); for (int fr = 0; fr < frames; ++fr) centre[(size_t) fr] = fr * hop;
        std::vector<float> flat[2]; const std::vector<float>* src[2] = { &in[0], stereo ? &in[1] : &in[0] };
        if (heard > 0)
        {
            const auto line = spec::pitchLine (mono, sr, heard, hop); float lo = 1.0e9f, hi = 0; for (float f : line) { lo = std::min (lo, f); hi = std::max (hi, f); }
            if (! line.empty() && hi / lo > 1.0015f)
            {
                static const std::vector<float> table = [] { std::vector<float> t (16 * 256 + 2); for (int i = 0; i < (int) t.size(); ++i) { const double x = i / 256.0, w = x < 16 ? 0.5 + 0.5 * std::cos (spec::kPi * x / 16) : 0; t[(size_t) i] = (float) (x < 1.0e-9 ? 1 : w * std::sin (spec::kPi * x) / (spec::kPi * x)); } return t; }();
                double t = 0; int fr = 0; size_t w = 0;
                while (t < len + 1 && w < (size_t) len * 2 + 64)
                {
                    const double q = t / hop; const int i = std::min ((int) q, (int) line.size() - 2); const double f = line[(size_t) i] + (line[(size_t) i + 1] - line[(size_t) i]) * std::min (1.0, q - i), step = heard / f, cut = std::min (1.0, 1.0 / step);
                    while (fr < frames && fr * hop <= t) { centre[(size_t) fr] = (double) w - (t - fr * hop) / step; bend[(size_t) fr] = f / heard; ++fr; }
                    const int r = (int) std::ceil (16 / cut), at = (int) t;
                    for (int c = 0; c < (stereo ? 2 : 1); ++c)
                    {
                        double y = 0; for (int j = std::max (0, at - r + 1); j <= std::min (len - 1, at + r); ++j) { const float x = (float) (std::abs (j - t) * cut * 256.0); const int xi = (int) x; if (xi < 16 * 256) y += in[c][(size_t) j] * (table[(size_t) xi] + (table[(size_t) xi + 1] - table[(size_t) xi]) * (x - xi)); }
                        flat[c].push_back ((float) (y * cut));
                    }
                    t += step; ++w;
                }
                for (; fr < frames; ++fr) { centre[(size_t) fr] = (double) w; bend[(size_t) fr] = line.back() / heard; }
                src[0] = &flat[0]; src[1] = stereo ? &flat[1] : &flat[0];
            }
        }
        const int srcLen = (int) src[0]->size(); auto sample = [&] (int j, int c) { return j < 0 || j >= srcLen ? 0.0 : (double) (*src[c])[(size_t) j]; };

        // near the ends the long window stays inside the sound; the short measure below puts the attack and the end back in place
        std::vector<int> seen ((size_t) frames); for (int fr = 0; fr < frames; ++fr) { const double edge = 0.42 * N, c = centre[(size_t) fr], in2 = srcLen > 2 * edge ? std::clamp (c, edge, srcLen - edge) : 0.5 * srcLen; centre[(size_t) fr] = in2; seen[(size_t) fr] = std::clamp (fr + (int) std::lround ((in2 - c) / hop), 0, frames - 1); }

        constexpr int kG = 5; const double gEdge[kG + 1] = { 0, 350, 1000, 2800, 7000, 1.0e9 }, gMid[kG] = { 180, 600, 1700, 4500, 10000 };
        std::vector<float> shortP ((size_t) (frames * kG)); std::vector<double> resid ((size_t) (frames * kNB), 0.0);
        std::vector<Peak> all; std::vector<int> firstOf ((size_t) frames + 1, 0);
        std::vector<int> bandOf ((size_t) half + 1, -1), bins ((size_t) (frames * kNB), 0), shut ((size_t) (frames * kNB), 0); double bandsFor = 0;
        std::vector<std::uint8_t> mask ((size_t) half + 1); std::vector<Peak> pk; const double top = std::min (20000.0, 0.475 * sr);
        for (int fr = 0; fr < frames; ++fr)
        {
            if (progress != nullptr && (fr & 15) == 0) progress->store (0.08f + 0.72f * (float) fr / (float) frames);
            const int c = (int) std::lround (centre[(size_t) fr]); const double bd = bend[(size_t) fr];
            if (std::abs (bd / std::max (1.0e-9, bandsFor) - 1) > 0.002) { bandsFor = bd; for (int b = 1; b <= half; ++b) { const double p = ash::bandPos (b * df * bd) + 0.5; bandOf[(size_t) b] = p >= 0 && p < kNB ? (int) p : -1; } }
            for (int i = 0; i < N; ++i) { re[(size_t) i] = sample (c - half + i, 0) * wl[(size_t) i]; im[(size_t) i] = sample (c - half + i, 1) * wl[(size_t) i]; }
            fl.forward (re.data(), im.data()); double most = 0;
            for (int b = 0; b <= half; ++b)
            {
                const int m = (N - b) & (N - 1); const double ar = 0.5 * (re[(size_t) b] + re[(size_t) m]), ai = 0.5 * (im[(size_t) b] - im[(size_t) m]), br = 0.5 * (im[(size_t) b] + im[(size_t) m]), bi = -0.5 * (re[(size_t) b] - re[(size_t) m]);
                pl[(size_t) b] = ar * ar + ai * ai; pr[(size_t) b] = br * br + bi * bi; pw[(size_t) b] = 0.5 * (pl[(size_t) b] + pr[(size_t) b]); most = std::max (most, pw[(size_t) b]);
                mask[(size_t) b] = 0;
            }
            // ---- peaks: place and level from the two highest bins of a Hann lobe, and how well the five bins round it fit that lobe
            const double floorP = std::max (most * 1.0e-8, std::pow (2.0e-6 * sw / 2, 2)); pk.clear();
            for (int b = 2; b < half - 2; ++b)
            {
                const double y = pw[(size_t) b]; if (y < floorP || y <= pw[(size_t) b - 1] || y < pw[(size_t) b + 1]) continue;
                const double m = std::sqrt (y), up = std::sqrt (pw[(size_t) b + 1]), dn = std::sqrt (pw[(size_t) b - 1]);
                const double al = std::max (up, dn) / m, d = std::clamp ((2 * al - 1) / (1 + al), 0.0, 0.5) * (up > dn ? 1 : -1), A = m / lobe (d), f = (b + d) * df;
                if (f * bd < 18 || f * bd > top) continue;
                double er = 0, sum = 0; for (int j = -2; j <= 2; ++j) { const double g = std::sqrt (pw[(size_t) (b + j)]), e = g - A * std::abs (lobe (j - d)); er += e * e; sum += g * g; }
                const double lv = std::sqrt (pl[(size_t) b]), rv = std::sqrt (pr[(size_t) b]);
                pk.push_back ({ (float) f, (float) (A * 2 / sw), (float) (er / (sum + 1.0e-30)), (float) ((rv - lv) / (lv + rv + 1.0e-30)), 0, b });
            }
            if ((int) pk.size() > kSlots) { std::nth_element (pk.begin(), pk.begin() + kSlots, pk.end(), [] (const Peak& a, const Peak& b) { return a.a > b.a; }); pk.resize (kSlots); std::sort (pk.begin(), pk.end(), [] (const Peak& a, const Peak& b) { return a.f < b.f; }); }
            // each peak owns the bins within three of it (the nearer peak wins); what nobody owns is noise already
            for (auto& p : pk) for (int j = -3; j <= 3; ++j) { const int b = p.own + j; if (b < 1 || b > half || mask[(size_t) b]) continue; bool nearer = false; if (&p != &pk.back()) nearer = std::abs ((&p)[1].own - b) < std::abs (j); if (nearer) continue; mask[(size_t) b] = 1; p.e += (float) pw[(size_t) b]; }
            for (auto& p : pk) p.own = 0;
            for (int b = 1; b <= half; ++b) { const int q = bandOf[(size_t) b]; if (q >= 0) { ++bins[(size_t) (fr * kNB + q)]; if (! mask[(size_t) b]) resid[(size_t) (fr * kNB + q)] += pw[(size_t) b]; } }
            all.insert (all.end(), pk.begin(), pk.end()); firstOf[(size_t) fr + 1] = (int) all.size();
        }
        // ---- the level in a few wide bands, one period (or 6 ms) before and after each frame. Where there was next to nothing before,
        // the sound has not begun, however much the long window already sees of it.
        {
            const int P = heard > 0 ? std::clamp ((int) (sr / heard), (int) (0.004 * sr), (int) (0.03 * sr)) : (int) (0.006 * sr); std::vector<double> run ((size_t) len + 1);
            for (int g = 0; g < kG; ++g)
            {
                double st[2][4] = {}; run[0] = 0; const double gl = g > 0 ? std::tan (spec::kPi * std::min (gEdge[g] / sr, 0.45)) : 0, gh = g < kG - 1 ? std::tan (spec::kPi * std::min (gEdge[g + 1] / sr, 0.45)) : 0;
                auto svf = [] (double* z, double x, double w, bool high) { const double k = 1.41421356, a1 = 1 / (1 + w * (w + k)), v3 = x - z[1], v1 = a1 * z[0] + w * a1 * v3, v2 = z[1] + w * v1; z[0] = 2 * v1 - z[0]; z[1] = 2 * v2 - z[1]; return high ? x - k * v1 - v2 : v2; };
                for (int i = 0; i < len; ++i) { double p = 0; for (int c = 0; c < (stereo ? 2 : 1); ++c) { double x = in[c][(size_t) i]; if (g > 0) x = svf (st[c], x, gl, true); if (g < kG - 1) x = svf (st[c] + 2, x, gh, false); p += x * x; } run[(size_t) i + 1] = run[(size_t) i] + p; }
                for (int fr = 0; fr < frames; ++fr)
                {
                    const int c = std::min (len, fr * hop), a = std::max (0, c - P), b = std::min (len, c + P); const double before = (run[(size_t) c] - run[(size_t) a]) / P, after = (run[(size_t) b] - run[(size_t) c]) / P;
                    shortP[(size_t) (fr * kG + g)] = (float) std::max (fr == 0 ? after : after * std::min (1.0, before / (0.02 * after + 1.0e-14)), 0.5 * before);
                }
            }
        }

        // ---- attacks: the short level against what the long window made of it
        std::vector<float> sharpA ((size_t) (frames * kG), 1), sharpP ((size_t) (frames * kG), 1); const int reach = half / hop;
        for (int fr = 0; fr < frames; ++fr) for (int g = 0; g < kG; ++g)
        {
            double a = 0, wa = 0, p = 0, wp = 0;
            for (int j = -reach; j <= reach; ++j)
            {
                const double w = 0.5 + 0.5 * std::cos (spec::kPi * j / (reach + 1)); const int q = seen[(size_t) fr] + j; const double v = q >= 0 && q < frames ? shortP[(size_t) (q * kG + g)] : 0.0;
                a += w * std::sqrt (v); wa += w; p += w * w * v; wp += w * w;
            }
            const double now = shortP[(size_t) (fr * kG + g)] + 1.0e-14; a = a / wa + 1.0e-7; p = p / wp + 1.0e-14;
            auto ease = [] (double x, double dead) { return x > dead ? x - dead : x < -dead ? x + dead : 0.0; };   // small differences are beating, not attacks
            sharpA[(size_t) (fr * kG + g)] = (float) std::exp (std::clamp (ease (std::log (std::sqrt (now) / a), 0.35), -6.0, 1.1));
            sharpP[(size_t) (fr * kG + g)] = (float) std::exp (std::clamp (ease (std::log (now / p), 0.5), -12.0, 2.2));
        }
        auto sharp = [&] (const std::vector<float>& v, int fr, double f)
        {
            int g = 0; while (g < kG - 2 && f > gMid[g + 1]) ++g;
            const double t = std::clamp (std::log (std::max (1.0, f) / gMid[g]) / std::log (gMid[g + 1] / gMid[g]), 0.0, 1.0); return (float) (v[(size_t) (fr * kG + g)] * (1 - t) + v[(size_t) (fr * kG + g + 1)] * t);
        };

        // ---- tracks: every peak carries on the nearest one of the frame before, loudest first
        std::vector<Track> tracks; std::vector<int> live, next, order; std::vector<std::uint8_t> taken;
        for (int fr = 0; fr < frames; ++fr)
        {
            const int a = firstOf[(size_t) fr], b = firstOf[(size_t) fr + 1]; taken.assign ((size_t) (b - a), 0); next.clear();
            std::sort (live.begin(), live.end(), [&] (int x, int y) { return tracks[(size_t) x].p.back().a > tracks[(size_t) y].p.back().a; });
            for (int t : live)
            {
                const float f = tracks[(size_t) t].p.back().f; const double tol = std::max (1.2 * df, std::min (0.025 * f, heard > 0 ? 0.35 * heard : 1.0e9));
                int i = (int) (std::lower_bound (all.begin() + a, all.begin() + b, f, [] (const Peak& p, float v) { return p.f < v; }) - all.begin()), best = -1; double bd = tol;
                for (int j = i; j < b && all[(size_t) j].f - f < bd; ++j) if (! taken[(size_t) (j - a)]) { bd = all[(size_t) j].f - f; best = j; break; }
                for (int j = i - 1; j >= a && f - all[(size_t) j].f < bd; --j) if (! taken[(size_t) (j - a)]) { bd = f - all[(size_t) j].f; best = j; break; }
                if (best >= 0) { taken[(size_t) (best - a)] = 1; tracks[(size_t) t].p.push_back (all[(size_t) best]); next.push_back (t); }
            }
            for (int j = a; j < b; ++j) if (! taken[(size_t) (j - a)]) { Track t; t.first = fr; t.p.push_back (all[(size_t) j]); next.push_back ((int) tracks.size()); tracks.push_back (std::move (t)); }
            live.swap (next);
        }
        std::vector<Peak>().swap (all);
        if (progress != nullptr) progress->store (0.86f);
        // ---- a tone fits its lobe and lasts; everything else goes to the noise
        for (auto& t : tracks)
        {
            double err = 0, w = 0, wob = 0; for (size_t i = 0; i < t.p.size(); ++i) { const double e = (double) t.p[i].a * t.p[i].a; err += e * t.p[i].err; w += e; t.e += e; if (i > 0) wob += std::abs (t.p[i].f - t.p[i - 1].f); }
            err /= w + 1.0e-30; wob = t.p.size() > 1 ? wob / (t.p.size() - 1) / df : 1;
            const bool tone = t.p.size() >= 4 && err < 0.03 + 0.05 * std::min (1.0, t.p.size() / 60.0) && (wob < 0.16 || err < 0.004);
            if (! tone) t.e = -1;
        }
        std::vector<int> byE; for (int i = 0; i < (int) tracks.size(); ++i) if (tracks[(size_t) i].e > 0) byE.push_back (i);
        std::sort (byE.begin(), byE.end(), [&] (int a, int b) { return tracks[(size_t) a].e != tracks[(size_t) b].e ? tracks[(size_t) a].e > tracks[(size_t) b].e : a < b; });
        std::vector<std::map<int, int>> used ((size_t) kSlots); std::vector<int> slotOf (tracks.size(), -1); int slots = 0;
        for (int i : byE)
        {
            const auto& t = tracks[(size_t) i]; const int a = t.first - 1, b = t.first + (int) t.p.size();   // one empty frame on each side
            for (int q = 0; q < kSlots; ++q)
            {
                auto& u = used[(size_t) q]; auto it = u.lower_bound (a);
                if (it != u.end() && it->first <= b) continue;
                if (it != u.begin() && std::prev (it)->second >= a) continue;
                u[a] = b; slotOf[(size_t) i] = q; slots = std::max (slots, q + 1); break;
            }
        }
        auto noiseBand = [&] (int fr, const Peak& p) { const double q = ash::bandPos (p.f * bend[(size_t) fr]) + 0.5; return q >= 0 && q < kNB ? fr * kNB + (int) q : -1; };
        s.frames = frames; s.stride = std::max (8, (slots + 7) / 8 * 8); s.hopSec = hop / sr; s.seconds = len / sr;
        const size_t cells = (size_t) frames * (size_t) s.stride; s.lf.assign (cells, 0); s.am.assign (cells, 0); s.pn.assign (cells, 0);
        s.env.assign ((size_t) (frames * kEnv), -20.0f); s.noise.assign ((size_t) (frames * kNB), 0); s.tone.assign ((size_t) frames, 0);
        std::vector<float> amp (cells, 0.0f); float most = 1.0e-9f; std::vector<std::pair<double, double>> roots;
        for (size_t i = 0; i < tracks.size(); ++i)
        {
            const auto& t = tracks[i]; const int q = slotOf[i]; if (q < 0) { for (size_t j = 0; j < t.p.size(); ++j) { const int at = noiseBand (t.first + (int) j, t.p[j]); if (at >= 0) resid[(size_t) at] += t.p[j].e; } continue; }
            double pan = 0; for (auto& p : t.p) pan += (double) p.a * p.a * p.pan; const auto pn8 = (std::int8_t) std::lround (std::clamp (pan / t.e, -1.0, 1.0) * 127.0);
            for (size_t j = 0; j < t.p.size(); ++j)
            {
                const int fr = t.first + (int) j; const size_t at = (size_t) fr * (size_t) s.stride + (size_t) q; const auto& p = t.p[j]; const double f = p.f * bend[(size_t) fr]; const int nb = noiseBand (fr, p); if (nb >= 0) shut[(size_t) nb] += 7;
                amp[at] = p.a * sharp (sharpA, fr, f); most = std::max (most, amp[at]); s.pn[at] = pn8;
                s.lf[at] = (std::uint16_t) std::clamp (std::lround ((std::log2 (f) - kLfLo) / kLfStep), 0L, 65535L); s.tone[(size_t) fr] += 0.5f * amp[at] * amp[at];
            }
        }
        // ---- the root, fitted to the harmonics round the pitch that was heard
        s.rootHz = given;
        if (given <= 0 && heard > 0)
        {
            double f0 = heard;
            for (int pass = 0; pass < 2; ++pass)
            {
                roots.clear();
                for (int fr = 0; fr < frames; ++fr)
                {
                    double num = 0, den = 0, e = 0;
                    for (int q = 0; q < s.stride; ++q)
                    {
                        const size_t at = (size_t) fr * (size_t) s.stride + (size_t) q; const double a = amp[at]; if (a <= 0) continue; const double f = std::exp2 (kLfLo + kLfStep * s.lf[at]), h = std::round (f / f0);
                        if (h < 1 || h > 20 || std::abs (f / f0 - h) > (pass == 0 ? 0.03 * h + 0.02 : 0.012 * h)) continue;
                        const double w = a * a / h; num += w * f * h; den += w * h * h; e += a * a;
                    }
                    if (den > 0) roots.push_back ({ num / den, e });
                }
                std::sort (roots.begin(), roots.end()); double sum = 0, run = 0; for (auto& r : roots) sum += r.second;
                for (auto& r : roots) { run += r.second; if (run >= 0.5 * sum) { f0 = r.first; break; } }
            }
            s.rootHz = f0;
        }
        std::vector<Track>().swap (tracks); if (progress != nullptr) progress->store (0.93f);
        s.aScale = most; std::vector<std::pair<float, float>> node, cell; std::vector<float> loud ((size_t) frames);
        for (int fr = 0; fr < frames; ++fr)
        {
            node.clear(); cell.clear();
            for (int q = 0; q < s.stride; ++q)
            {
                const size_t at = (size_t) fr * (size_t) s.stride + (size_t) q; if (amp[at] <= 0) continue;
                s.am[at] = (std::uint16_t) std::clamp (std::lround (std::sqrt (std::sqrt (amp[at] / most)) * 65535.0), 1L, 65535L);
                cell.push_back ({ kLfLo + kLfStep * s.lf[at], std::log2 (amp[at] + 1.0e-9f) });
            }
            double total = s.tone[(size_t) fr];
            for (int b = 0; b < kNB; ++b) { const size_t at = (size_t) (fr * kNB + b); const double p = resid[at] * 2.0 / (N * sw2) * bins[at] / std::max (0.2 * bins[at] + 1, (double) (bins[at] - shut[at])) * sharp (sharpP, fr, ash::bandCentre (b)); s.noise[(size_t) (fr * kNB + b)] = (float) std::sqrt (p); total += p; if (bins[at] == 0 && b > 0) s.noise[at] = s.noise[at - 1]; }
            loud[(size_t) fr] = (float) std::sqrt (total);
            // the envelope: a line over the tops, one top for each stretch a harmonic or a quarter octave wide
            std::sort (cell.begin(), cell.end());
            for (size_t i = 0; i < cell.size();)
            {
                const double f = std::exp2 (cell[i].first), wide = std::log2 (f + std::max (0.19 * f, s.rootHz * 0.8)); auto best = cell[i];
                for (; i < cell.size() && cell[i].first <= wide; ++i) if (cell[i].second > best.second) best = cell[i];
                node.push_back (best);
            }
            float* E = &s.env[(size_t) (fr * kEnv)]; size_t at = 0;
            for (int i = 0; i < kEnv && ! node.empty(); ++i)
            {
                const float x = kEnvLo + kEnvStep * i; while (at + 1 < node.size() && node[at + 1].first < x) ++at;
                if (x <= node.front().first) E[i] = node.front().second - (node.front().first - x) * 0.7f;
                else if (at + 1 >= node.size()) E[i] = node.back().second - (x - node.back().first) * 3.0f;
                else E[i] = node[at].second + (node[at + 1].second - node[at].second) * (x - node[at].first) / std::max (1.0e-4f, node[at + 1].first - node[at].first);
                E[i] = std::max (E[i], -26.0f);
            }
        }
        for (int i = 0; i < kEnv; ++i) { float a = s.env[(size_t) i]; for (int fr = 1; fr < frames; ++fr) { float& e = s.env[(size_t) (fr * kEnv + i)]; a += (e - a) * 0.5f; e = a; } }
        std::sort (loud.begin(), loud.end()); s.gain = (float) (0.066 / std::max ({ 1.0e-6, (double) loud[(size_t) ((frames - 1) * 9 / 10)], 0.3 * loud.back() }));
        if (progress != nullptr) progress->store (1);
        return out;
    }

    //==========================================================================
    class SpiritRelic final : public Spirit
    {
    public:
        enum { mGilded, mTapestry, mVoice, mMirror };

        static std::shared_ptr<const relic::Analysis> builtIn()   // made once, on the first prepare()
        {
            static const std::shared_ptr<const relic::Analysis> a = []
            {
                auto got = std::static_pointer_cast<const relic::Analysis> (analyseRelic (*spec::builtInSound(), nullptr));
                auto c = std::make_shared<relic::Analysis> (*got); c->builtIn = true; return std::shared_ptr<const relic::Analysis> (c);
            }();
            return a;
        }

        void prepare (double rate, int) override
        {
            sr = rate; tickLen = sr > 60000 ? 128 : 64; tickSec = tickLen / sr; lfInc = (float) std::log2 (4294967296.0 / sr); lfTop = (float) std::log2 (0.47 * sr); fallback = builtIn(); bank = spec::bankFor<spec::kNB> (sr, ash::kBandLo, ash::kBandHi);
            for (int i = 0; i < kSlots; ++i) lfK[i] = (float) std::log2 (i + 1.0);
            end.prepare (sr); start (NoteInfo(), nullptr, 1);
        }

        void start (const NoteInfo& ni, const LayerData* ld, std::uint32_t seed) override
        {
            info = ni; an = fallback.get(); hasCurve = false;
            if (ld != nullptr && ld->sound != nullptr && ld->sound->analysis != nullptr) { const auto* a = static_cast<const relic::Analysis*> (ld->sound->analysis.get()); if (a->magic == relic::kMagic && a->frames > 1) an = a; }
            if (ld != nullptr && ld->curve.n > 0) readCurve (ld->curve);
            rng.seed (seed); for (int i = 0; i < kSlots; ++i) { ph[i] = rng.next(); sm[i] = amp[i] = pan[i] = wa[i] = wb[i] = 0; lfS[i] = 0; mAmp[i] = mO[i] = mPan[i] = mFrom[i] = 0; zr[i] = zi[i] = 0; aNow[i] = wa[i]; lfOut[i] = 0; }
            wSeed[0] = rng.next(); for (int i = 1; i < 8; ++i) wSeed[i] = wSeed[i - 1] * 747796405u + 2891336453u;
            list.n = 0; tickAt = tickLen; first = true; posSet = false; u = 0; dir = 1; tNote = 0; jit = jitTo = 0; jitLeft = 0; fmLp = fmLast = 0; pTone = pRef = 0; hadGen = 0; mClock = 0; lastMethod = -1;
            for (int i = 0; i < kGens; ++i) genLevel[i] = genTo[i] = 0;
            for (int i = 0; i < spec::kNB; ++i) nLev[i] = nOut[i] = 0;
            noise.start (rng.next()); noiseS.start (rng.next());
            tone.reset(); for (int c = 0; c < 2; ++c) { sx[c] = 0; dcX[c] = dcY[c] = 0; hs[c] = 0; bodySt[c].clear(); bodyG[c][0] = -1; } warm = -1; bodyCalls = 0; stop = 1; lastM = 0; genDrop = 0; wLive = turned = false; uRead = 0; nRow = nullptr; uRow = { &an->env[0], &an->env[0], 0 }; lfNote = 8;
            vel = spec::velGain (ni.velocity); velNow = vel; end.start(); method = mGilded;
        }
        void release() override { end.released = true; }
        void choke() override { end.choked = true; }
        bool silent() const override { return end.over(); }
        unsigned accepts() const override { return acStrike | acFM | acBody; }

        void render (SpiritBlock& b) override
        {
            bodyCalls = 0; const int at = b.strikeAt >= 0 && b.strikeAt < kBlock ? b.strikeAt : -1;
            for (int i = 0; i < kBlock; ++i) b.outL[i] = b.outR[i] = 0;
            if (at != 0) segment (b, 0, at > 0 ? at : kBlock);
            if (at >= 0) { strike (b.strikeVel); segment (b, at, kBlock - at); }
            finish (b);
        }

        void view (SpiritView& v) const override
        {
            v.na = v.nb = std::min (256, methodCount()); v.np = 0; const float ref = 1.0f / 0.066f;
            for (int i = 0; i < v.na; ++i) { v.a[(size_t) i] = amp[i] > 0 ? std::clamp (1.0f + 20.0f * std::log10 (amp[i] * ref + 1.0e-9f) / 72.0f, 0.0f, 1.0f) : 0; v.b[(size_t) i] = amp[i] > 0 ? std::exp2 (lfOut[i] - lfNote) : 0; }
            v.pos = (float) uRead; v.level = end.peak;
        }
        void bands (float out[kBands]) const override
        {
            float p[kBands] = {}; const float lo = std::log2 (80.0f), k = kBands / (std::log2 (12000.0f) - lo); const float g2 = (float) (end.fade * end.damp * vel); const int m = methodCount();
            for (int i = 0; i < m; ++i) if (amp[i] > 0) { const float x = (lfOut[i] - lo) * k; if (x >= 0 && x < kBands) p[(int) x] += 0.5f * amp[i] * amp[i]; }
            for (int b = 0; b < spec::kNB; ++b) { const float x = (std::log2 (bank->hz[b]) - lo) * k; if (x >= 0 && x < kBands) p[(int) x] += nOut[b] * nOut[b]; }
            for (int b = 0; b < kBands; ++b) out[b] = std::sqrt (p[b]) * g2;
        }
        // tie Vocode: the input through the spectrum of the moment being read, at about the input's own level. Up to two channels a block.
        void bodyFilter (const float* in, float* out, int n) override
        {
            const int c = std::min (1, bodyCalls++); float* g = bodyG[c]; float to[spec::kNB], sum = 1.0e-12f;
            for (int b = 0; b < spec::kNB; ++b)
            {
                const float x = (std::log2 (bank->hz[b]) - relic::kEnvLo) / relic::kEnvStep; const float t = envAt (uRow, x) + 0.5f * std::log2 (bank->hz[b] * 0.001f);   // a band's level: denser partials higher up
                to[b] = std::exp2 (std::clamp (t, -26.0f, 6.0f)) + (nRow != nullptr ? nRow[b] : 0); sum += to[b] * to[b];
            }
            const float k = 2.2f * std::sqrt (spec::kNB / sum); const bool fresh = g[0] < 0;
            float dg[spec::kNB]; for (int b = 0; b < spec::kNB; ++b) { const float t = std::min (8.0f, to[b] * k) * (bank->norm[b] > 0 ? 1.0f : 0.0f); if (fresh) g[b] = t; dg[b] = (t - g[b]) / (float) std::max (1, n); }
            spec::bankFilter (*bank, bodySt[c], in, g, dg, out, n);
            bodySt[c].flush();
        }
        int partialsPlayed() const { return list.n; }   // tests

    private:
        static constexpr int kSlots = relic::kSlots, kGens = 6, kGen = 64;

        int methodCount() const { return an == nullptr ? 0 : method == mGilded ? std::min (an->stride, kSlots) : method == mMirror ? kGens * kGen : kSlots; }
        void strike (float v)
        {
            end.strike(); vel = spec::velGain (v > 0 ? v : info.velocity); posSet = false; tNote = 0; dir = 1; forceTick(); jitLeft = 0; pTone = pRef = 0;
        }
        void forceTick() { if (tickAt < tickLen) harvest(); }

        void readCurve (const Curve<16>& c)
        {
            hasCurve = true; const int n = std::min (c.n, 16);
            for (int i = 0; i < 129; ++i)
            {
                const float x = i / 128.0f; int k = 0; while (k + 1 < n && c.p[(size_t) k + 1].x <= x) ++k;
                float y = c.p[(size_t) k].y;
                if (k + 1 < n && x > c.p[(size_t) k].x) { const auto& a = c.p[(size_t) k]; const auto& b = c.p[(size_t) k + 1]; float t = (x - a.x) / std::max (1.0e-5f, b.x - a.x); t = std::pow (t, std::exp2 (-2.0f * std::clamp (a.bend, -1.0f, 1.0f))); y = a.y + (b.y - a.y) * t; }
                curve[i] = std::clamp (y, 0.0f, 1.0f);
            }
        }
        // the curve lies over nine octaves above the note, 0.5 = no change
        float curveAt (float o) const { const float x = std::clamp (o * (128.0f / 9.0f), 0.0f, 127.99f); const int i = (int) x; return curve[i] + (curve[i + 1] - curve[i]) * (x - i); }

        struct Row { const float* e0; const float* e1; float t; };
        static float envAt (const Row& r, float x)
        {
            float over = 0; if (x < 0) { over = x * relic::kEnvStep * 0.7f; x = 0; } else if (x > relic::kEnv - 1.001f) { over = -(x - relic::kEnv + 1.001f) * relic::kEnvStep * 3.0f; x = relic::kEnv - 1.001f; }
            const int i = (int) x; const float f = x - i, a = r.e0[i] + (r.e0[i + 1] - r.e0[i]) * f, b = r.e1[i] + (r.e1[i + 1] - r.e1[i]) * f; return a + (b - a) * r.t + over;
        }

        void harvest()   // the levels and phases reached go back to their slots
        {
            const bool midway = tickAt < tickLen;
            for (int i = 0; i < list.n; ++i) if (list.slot[i] >= 0) { ph[list.slot[i]] = list.ph[i]; if (midway) aNow[list.slot[i]] = list.a[i]; }
            tickAt = tickLen;
        }

        void advance (const SpiritBlock& b)
        {
            const float pos = spec::pct (b.dial[0]), speed = std::clamp (b.dial[1], -400.0f, 400.0f) * 0.01f; int loop = (int) std::lround (b.opt[1]); double lo = std::min (0.95f, pos), hi = 1.0; const bool own = an->builtIn && loop == 0;
            if (own) loop = 2;   // the built-in sound turns to and fro for as long as the key is held
            if (! posSet) { u = speed < 0 && pos <= 0.001f && loop != 3 ? 1.0 : pos; posSet = true; posLast = pos; end.done = false; }
            else { u += pos - posLast; posLast = pos; u += tickSec * speed * dir / std::max (0.01, an->seconds); }
            if (own) { lo = 0.2; hi = 0.93; }
            const double way = speed * dir;
            if (loop == 3) u = pos;
            else if (loop == 1) { if (u > hi && way >= 0) u = lo + std::fmod (u - hi, hi - lo); else if (u < lo && way < 0) u = hi - std::fmod (lo - u, hi - lo); }
            else if (loop == 2) { if (u > hi && way > 0) { u = std::max (lo, 2 * hi - u); dir = -dir; } else if (u < lo && way < 0) { u = std::min (hi, 2 * lo - u); dir = -dir; } }
            else if ((u >= 1.0 && speed > 0) || (u <= 0.0 && speed < 0)) end.done = true;
            u = std::clamp (u, 0.0, 1.0);
            // Jitter: the place wanders, faster and further as it goes up
            const float j = spec::pct (b.dial[2]); jitLeft -= 1;
            if (jitLeft <= 0) { jitLeft = (int) ((0.03 + 0.09 * rng.uni()) / tickSec) + 1; jitTo = rng.bip(); }
            jit += (jitTo - jit) * (float) (1.0 - std::exp (-tickSec / 0.012));
            uRead = std::clamp (u + jit * j * j * std::min (0.5, 1.5 / an->seconds) + fmLp * std::min (0.2, 0.5 / an->seconds), 0.0, 1.0);
        }

        void tick (const SpiritBlock& b, float hz)
        {
            using namespace relic; const auto& s = *an;
            method = std::clamp ((int) std::lround (b.opt[0]), 0, 3);
            if (method != lastMethod) { if (lastMethod >= 0) { for (int i = 0; i < kSlots; ++i) sm[i] = 0; } lastMethod = method; for (auto& x : genLevel) x = 0; for (auto& x : genTo) x = 0; mClock = 0; hadGen = 0; first = true; for (auto& x : mAmp) x = 0; }
            advance (b);
            const double fp = uRead * (s.frames - 1); const int f0 = std::clamp ((int) fp, 0, s.frames - 2); const float t = (float) (fp - f0);
            uRow = { &s.env[(size_t) (f0 * kEnv)], &s.env[(size_t) ((f0 + 1) * kEnv)], t };
            lfNote = std::log2 (hz); const float rootLf = (float) std::log2 (s.rootHz > 10 ? s.rootHz : 261.6256), move = lfNote - rootLf;
            const float smooth = spec::pct (b.dial[3]), formant = std::clamp (b.dial[4], -24.0f, 24.0f) / 12.0f, count = std::clamp (b.dial[6], 1.0f, 512.0f), tilt = std::clamp (b.dial[7], -12.0f, 12.0f) / 6.0206f;
            const float stretch = std::clamp (b.dial[8], -5.0f, 5.0f) * 0.01f, blur = spec::pct (b.dial[9]);
            const float cS = first ? 1.0f : (float) (1.0 - std::exp (-tickSec / (0.0015 + 0.6 * smooth * smooth * std::sqrt (smooth))));
            const float power = (s.tone[(size_t) f0] + (s.tone[(size_t) f0 + 1] - s.tone[(size_t) f0]) * t) * s.gain * s.gain;

            // ---- what each slot wants: how many octaves over the root it is, and its level
            int m = 0; float o[kSlots], g2[kSlots], keep[kSlots]; float want[kSlots]; double ref = 0;
            if (method == mGilded)
            {
                m = std::min (s.stride, (int) std::ceil (count / 8.0f) * 8); const auto* F0 = &s.lf[(size_t) f0 * (size_t) s.stride]; const auto* F1 = F0 + s.stride; const auto* A0 = &s.am[(size_t) f0 * (size_t) s.stride]; const auto* A1 = A0 + s.stride; const auto* P0 = &s.pn[(size_t) f0 * (size_t) s.stride]; const auto* P1 = P0 + s.stride;
                const float ga = s.aScale * s.gain, q = 1.0f / 65535.0f; float f[kSlots], a[kSlots];
                for (int i = 0; i < m; ++i)
                {
                    float x = (float) (int) A0[i] * q, y = (float) (int) A1[i] * q; x *= x; x *= x; y *= y; y *= y;
                    const float fa = kLfLo + kLfStep * (float) (int) F0[i], fb = kLfLo + kLfStep * (float) (int) F1[i], fc = fa + (fb - fa) * t, fd = y > 0.0f ? fc : fa;
                    f[i] = x > 0.0f ? fd : fb; a[i] = (x + (y - x) * t) * ga;
                }
                for (int i = 0; i < m; ++i)
                {
                    if (a[i] > 0) pan[i] = (float) (t < 0.5f ? (A0[i] ? P0[i] : P1[i]) : (A1[i] ? P1[i] : P0[i])) * (1.0f / 127.0f);
                    if (i + 1 > count) a[i] *= std::max (0.0f, count - i);
                    if (a[i] <= 0) { sm[i] -= sm[i] * cS; if (sm[i] < 1.0e-8f) sm[i] = 0; }
                    else if (sm[i] > 0.01f * a[i] + 1.0e-6f && std::abs (f[i] - lfS[i]) > 0.045f) sm[i] *= 0.4f;    // another partial has the slot now: let the old one go first
                    else { if (sm[i] <= 0.01f * a[i] + 1.0e-6f) lfS[i] = f[i]; else lfS[i] += (f[i] - lfS[i]) * std::max (cS, 0.25f); sm[i] += (a[i] - sm[i]) * cS; }
                    want[i] = sm[i]; o[i] = lfS[i] - rootLf; ref += sm[i] * sm[i];
                }
            }
            else if (method == mMirror) { m = kGens * kGen; mirror (b, s, f0, t, count, smooth, blur, rootLf); for (int i = 0; i < m; ++i) { want[i] = i / kGen == hadGen ? mFrom[i] + (mAmp[i] - mFrom[i]) * genLevel[i / kGen] : mAmp[i] * genLevel[i / kGen]; o[i] = mO[i]; pan[i] = mPan[i]; ref += want[i] * want[i]; } }
            else
            {
                m = std::min (kSlots, (int) std::ceil (count / 8.0f) * 8); const float most = std::exp2 (lfTop - lfNote); m = std::min (m, ((int) most + 8) / 8 * 8);
                const float x0 = (lfNote - kEnvLo) / kEnvStep;
                for (int i = 0; i < m; ++i)
                {
                    float a = 0; if (i < most) { a = std::exp2 (envAt (uRow, x0 + lfK[i] / kEnvStep)) * s.gain * std::clamp (count - i, 0.0f, 1.0f); }
                    sm[i] += (a - sm[i]) * cS; if (sm[i] < 1.0e-9f) sm[i] = 0; want[i] = sm[i]; o[i] = lfK[i]; pan[i] = method == mTapestry && i > 0 ? (((i * 2654435761u) >> 24) / 127.5f - 1.0f) * 0.6f : 0;
                }
                ref = 2.0 * power;
            }

            // ---- the tools, all in octaves of pitch and level
            wander (m, blur);
            const float det = 45.0f / 1200.0f * blur * std::sqrt (blur), envK = 1.0f / kEnvStep; const int over = (int) std::lround (b.opt[4]); const bool odd = b.opt[2] > 0 || b.opt[3] > 0; const float noOdd = 1 - spec::pct (b.opt[2]), noEven = 1 - spec::pct (b.opt[3]);
            const bool ownForm = method == mGilded || method == mMirror, form = ownForm ? (std::abs (move) > 1.0e-4f || formant != 0 || stretch != 0) : formant != 0 || stretch != 0;
            for (int i = 0; i < m; ++i) { const float up = o[i] > -2.0f ? o[i] : -2.0f; lfOut[i] = lfNote + o[i] + stretch * o[i] + det * wa[i]; g2[i] = tilt * up + blur * 1.2f * wb[i]; }
            const bool thin = odd || (hasCurve && (over == 0 || over == 3)); if (thin) for (int i = 0; i < kSlots; ++i) keep[i] = 0;   // what Odd, Even and the curve take or add: in octaves of level, left out of the level hold
            if (hasCurve) for (int i = 0; i < m; ++i)
            {
                const float y = curveAt (o[i]);
                if (over == 0) keep[i] += y >= 0.5f ? (y - 0.5f) * 4.0f : y > 0.004f ? std::log2 (y * 2.0f) * 1.5f : -40.0f;     // +12 dB at the top, silence at the bottom
                else if (over == 1) pan[i] = std::clamp (pan[i] + (y - 0.5f) * 2.0f, -1.0f, 1.0f);
                else if (over == 2) lfOut[i] += (y - 0.5f) * 2.0f / 12.0f * 3.0f;                                          // three semitones either way
                else if (y < 0.5f) keep[i] -= (float) tNote * 0.6f * std::exp2 ((0.5f - y) * 14.0f);                            // from slow to a tick; above the middle nothing fades
            }
            if (form)
            {
                const float from = ownForm ? rootLf : lfNote;
                for (int i = 0; i < m; ++i) if (want[i] > 0) { const float d = envAt (uRow, (lfOut[i] - formant - kEnvLo) * envK) - envAt (uRow, (from + o[i] - kEnvLo) * envK); g2[i] += d > -8.0f ? (d < 6.0f ? d : 6.0f) : -8.0f; }
            }
            if (blur > 0 && method == mGilded) for (int i = 0; i < m; ++i) if (want[i] > 1.0e-7f) g2[i] += 0.55f * blur * std::clamp (envAt (uRow, (rootLf + o[i] - kEnvLo) * envK) - std::log2 (want[i] / s.gain), -1.0f, 5.0f);   // weak partials rise to the envelope
            for (int i = m; i & 7; ++i) { g2[i] = -100; want[i] = 0; }
            spec::exp2Lanes (g2, g2, m);
            if (thin) { spec::exp2Lanes (keep, keep, m); if (odd) for (int i = 0; i < m; ++i) { const int hh = std::max (1, (int) (std::exp2 (o[i]) + 0.5f)); keep[i] *= (hh & 1) ? noOdd : noEven; } }
            double sum = 0; const float inv = 1.0f / 0.045f;
            for (int i = 0; i < m; ++i)
            {
                float a = want[i] * g2[i]; const float room = (lfTop - lfOut[i]) * inv; a *= room > 0 ? (room < 1 ? room : 1.0f) : 0.0f; a = lfOut[i] > 3.6f ? a : 0.0f; want[i] = a; sum += (double) a * a;
            }
            // the level hold: whatever the tools do to single partials, the whole keeps the sound's own loudness
            { const double k = first || pRef <= 0 ? 1.0 : 1.0 - std::exp (-tickSec / 0.03); pTone += (sum - pTone) * k; pRef += (ref - pRef) * k; }
            const float h = pTone > 1.0e-18 && pRef > 1.0e-18 ? (float) std::clamp (std::sqrt (pRef / pTone), 1.0e-4, 60.0) : 1.0f;
            if (thin) for (int i = 0; i < m; ++i) want[i] *= keep[i];

            // ---- into the bank: only what is heard
            float top = 0; for (int i = 0; i < m; ++i) { want[i] *= h; top = want[i] > top ? want[i] : top; }
            const float quiet = std::max (1.0e-6f, top * 1.0e-4f), step = 1.0f / tickLen; int n = 0; const int was = lastM; lastM = m;
            for (int i = 0; i < std::max (m, was); ++i)
            {
                const float to = i < m && want[i] > quiet ? want[i] : 0; amp[i] = to; if (to <= 0 && aNow[i] <= 0) continue;
                const float p = std::clamp (pan[i], -1.0f, 1.0f); list.slot[n] = i; list.ph[n] = ph[i]; list.a[n] = aNow[i]; list.da[n] = (to - aNow[i]) * step; list.inc[n] = lfOut[i] + lfInc;
                list.gl[n] = std::sqrt (1.0f - p); list.gr[n] = std::sqrt (1.0f + p); aNow[i] = to; ++n;
            }
            for (; n & 7; ++n) { list.slot[n] = -1; list.ph[n] = 0; list.a[n] = list.da[n] = 0; list.inc[n] = 0; list.gl[n] = list.gr[n] = 0; }
            for (int i = 0; i < n; ++i) list.inc[i] = std::min (list.inc[i], 30.9f);
            spec::exp2Lanes (list.inc, list.inc, n); list.n = n;
            if (method == mTapestry) tuneThreads (smooth, hz);

            // ---- the noise
            const float* N0 = &s.noise[(size_t) (f0 * spec::kNB)]; const float* N1 = N0 + spec::kNB; const float breath = std::clamp (b.dial[10], 0.0f, 200.0f) * 0.01f * s.gain * (method == mMirror ? 0.6f : 1.0f);
            const float shift = formant / (float) ash::bandOct(), cN = method == mMirror ? cS * 0.05f : cS; double nr = 0, nt = 0;
            for (int i = 0; i < spec::kNB; ++i) { const float x = N0[i] + (N1[i] - N0[i]) * t; nLev[i] += (x - nLev[i]) * cN; if (nLev[i] < 1.0e-9f) nLev[i] = 0; nr += nLev[i] * nLev[i]; }
            for (int i = 0; i < spec::kNB; ++i)
            {
                const float x = i - shift; const int k = (int) std::floor (x); const float fr = x - k; auto at = [&] (int j) { return j >= 0 && j < spec::kNB ? nLev[j] : 0.0f; };
                nOut[i] = (at (k) * (1 - fr) + at (k + 1) * fr) * std::exp2 (tilt * std::clamp (std::log2 (bank->hz[i]) - lfNote, -2.0f, 8.0f)); nt += nOut[i] * nOut[i];
            }
            const float nh = nt > 1.0e-16 ? (float) std::clamp (std::sqrt (nr / nt), 0.0, 4.0) : 0.0f; for (auto& x : nOut) x *= nh * breath;
            nRow = N0; first = false; tNote += tickSec;
        }

        // slow random lines for Blur, one pair for each slot, about -1..1
        void wander (int m, float blur)
        {
            if (blur <= 0) { if (wLive) { for (int i = 0; i < kSlots; ++i) wa[i] = wb[i] = 0; wLive = false; } return; }
            wLive = true; const float k = (float) (1.0 - std::exp (-tickSec / 0.05)), up = std::sqrt (3.0f * (2 - k) / k) * 0.6f * k;
            for (int g = 0; g < m; g += 8) for (int j = 0; j < 8; ++j)
            {
                std::uint32_t v = wSeed[j]; v ^= v << 13; v ^= v >> 17; v ^= v << 5; wSeed[j] = v;
                const float x = (float) (std::int32_t) (v << 16) * 4.656612873e-10f, y = (float) (std::int32_t) (v & 0xffff0000u) * 4.656612873e-10f;
                wa[g + j] += x * up - wa[g + j] * k; wb[g + j] += y * up - wb[g + j] * k;
            }
        }

        // Mirror: every so often a picture of the loudest tones, held as it is while older pictures fade under it
        void mirror (const SpiritBlock& b, const relic::Analysis& s, int f0, float t, float count, float smooth, float blur, float rootLf)
        {
            const float every = 0.07f * std::exp2 (4.2f * smooth), smear = every * (1.2f + 7.0f * blur) + 0.05f; mClock -= (float) tickSec; (void) b;
            if (mClock <= 0 || first)
            {
                mClock = every; hadGen = (hadGen + 1) % kGens; const int base = hadGen * kGen; const auto* A = &s.am[(size_t) (f0 + (t > 0.5f ? 1 : 0)) * (size_t) s.stride]; const auto* F = &s.lf[(size_t) (f0 + (t > 0.5f ? 1 : 0)) * (size_t) s.stride]; const auto* P = &s.pn[(size_t) (f0 + (t > 0.5f ? 1 : 0)) * (size_t) s.stride];
                int idx[kSlots], n = 0; for (int i = 0; i < s.stride; ++i) if (A[i] > 0) idx[n++] = i;
                const int keep = std::clamp ((int) std::ceil (count / 8.0f), 1, kGen), look = std::min (n, keep * 3); std::partial_sort (idx, idx + look, idx + n, [&] (int x, int y) { return A[x] != A[y] ? A[x] > A[y] : x < y; });
                int k = 0; double got = 0;
                for (int i = 0; i < look && k < keep; ++i)
                {
                    const float f = relic::kLfLo + relic::kLfStep * F[idx[i]] - rootLf; bool near = false; for (int j = 0; j < k && ! near; ++j) near = std::abs (mO[base + j] - f) < 0.035f; if (near) continue;
                    float a = A[idx[i]] * (1.0f / 65535.0f); a *= a; a *= a; mO[base + k] = f; mAmp[base + k] = a * s.aScale * s.gain; mPan[base + k] = P[idx[i]] / 127.0f; got += 0.5 * mAmp[base + k] * mAmp[base + k]; ++k;
                }
                const double all = (s.tone[(size_t) f0]) * s.gain * s.gain; const float fill = got > 1.0e-14 ? (float) std::min (2.0, std::sqrt (all / got)) : 0;
                for (int j = 0; j < kGen; ++j)
                {
                    const int q = base + j; if (j < k) mAmp[q] *= fill; else mAmp[q] = 0; mFrom[q] = 0; aNow[q] = 0; ph[q] = rng.next(); if (j >= k || first) continue;
                    // a tone that is still there from the picture before goes on as it is, phase and all
                    const int past = (hadGen + kGens - 1) % kGens * kGen; for (int i = past; i < past + kGen; ++i) if (mAmp[i] > 0 && std::abs (mO[i] - mO[q]) < 0.004f) { mFrom[q] = mAmp[i] * genLevel[i / kGen]; ph[q] = ph[i]; aNow[q] = aNow[i]; mAmp[i] = 0; aNow[i] = 0; break; }
                }
                for (int g = 0; g < kGens; ++g) genTo[g] = g == hadGen ? 1.0f : 0.0f;
                genLevel[hadGen] = first ? 1.0f : 0.0f;
                const int oldest = (hadGen + 1) % kGens; genDrop = oldest;
            }
            const float in = (float) (tickSec / std::min (0.25, every * 0.6)), out = (float) std::exp (-tickSec / (smear * 0.5)), drop = (float) std::exp (-tickSec / (every * 0.1)); float e = 0;
            for (int g = 0; g < kGens; ++g) { if (genTo[g] > 0) genLevel[g] = std::min (1.0f, genLevel[g] + in); else { genLevel[g] *= g == genDrop ? drop : out; if (genLevel[g] < 1.0e-4f) genLevel[g] = 0; } e += genLevel[g] * genLevel[g]; }
            (void) e;
        }

        // Tapestry: resonators on the harmonics, fed with noise; Smooth draws them from breathy to pure
        void tuneThreads (float smooth, float hz)
        {
            const double bw = 14.0 * std::exp2 (-6.5 * smooth) * std::sqrt (std::max (0.2f, hz / 200.0f)), r = std::exp (-spec::kPi * bw / sr); feed = (float) std::sqrt (1.0 - r * r) * 0.8f;
            for (int i = 0; i < list.n; ++i)
            {
                const float x = list.inc[i] * (1.0f / 2147483648.0f), y = x + 0.5f; cr[i] = (float) r * spec::sinPi (y > 1.0f ? y - 2.0f : y); ci[i] = (float) r * spec::sinPi (x);
                const int q = list.slot[i]; if (q < 0) { tr[i] = ti[i] = 0; continue; }
                if (zr[q] == 0 && zi[q] == 0) { const float a = std::sqrt (-std::log (rng.uni() + 1.0e-6f)), p = rng.bip(), pc = p + 0.5f; zr[q] = a * spec::sinPi (pc > 1 ? pc - 2 : pc); zi[q] = a * spec::sinPi (p); }
                tr[i] = zr[q]; ti[i] = zi[q];
            }
        }
        void threads (const float* rate, int n, bool fm, float* L, float* R)
        {
            // under the FM tie each thread is turned by its share of the shift; plain notes do without
            if (fm && ! turned) { turned = true; for (int i = 0; i < kSlots; ++i) ph[i] = 0; for (int i = 0; i < list.n; ++i) list.ph[i] = 0; }
            float x[kBlock]; for (int j = 0; j < n; ++j) x[j] = rng.bip() * 1.7320508f * feed;
            using spec::V4; float aL[kBlock * 4] = {}, aR[kBlock * 4] = {};
            for (int g = 0; g < list.n; g += 4)
            {
                V4 re = V4::at (tr + g), im = V4::at (ti + g), a = V4::at (list.a + g); const V4 c = V4::at (cr + g), s = V4::at (ci + g), da = V4::at (list.da + g), gl = V4::at (list.gl + g), gr = V4::at (list.gr + g);
                for (int j = 0; j < n; ++j)
                {
                    const V4 nr = c * re - s * im + V4::all (x[j]); im = s * re + c * im; re = nr; a = a + da; V4 y = im * a;
                    if (turned)
                    {
                        std::uint32_t* const p = list.ph + g; const std::uint32_t q[4] = { p[0] + 0x40000000u, p[1] + 0x40000000u, p[2] + 0x40000000u, p[3] + 0x40000000u }; float a0[4], a1[4], s0[4], s1[4];
                        V4::phase (p).to (a0); V4::phase (q).to (a1); for (int k = 0; k < 4; ++k) { s0[k] = spec::sinPi (a0[k] * 4.656612873e-10f); s1[k] = spec::sinPi (a1[k] * 4.656612873e-10f); }
                        y = (im * V4::at (s1) + re * V4::at (s0)) * a; V4::turn (p, spec::most (spec::least (V4::at (list.inc + g) * V4::all (rate[j] - 1), V4::all (2.0e9f)), V4::all (-2.0e9f)));
                    }
                     (V4::at (aL + j * 4) + y * gl).to (aL + j * 4); (V4::at (aR + j * 4) + y * gr).to (aR + j * 4);
                }
                re.to (tr + g); im.to (ti + g); a.to (list.a + g);
            }
            for (int j = 0; j < n; ++j) { L[j] += spec::sum4 (V4::at (aL + j * 4)); R[j] += spec::sum4 (V4::at (aR + j * 4)); }
            for (int i = 0; i < list.n; ++i) if (list.slot[i] >= 0) { zr[list.slot[i]] = tr[i]; zi[list.slot[i]] = ti[i]; }
        }

        void segment (const SpiritBlock& b, int from, int n)
        {
            while (n > 0)
            {
                if (tickAt >= tickLen) { harvest(); hzTick = spec::okHz (b.pitchHz != nullptr ? b.pitchHz[from] : info.hz); tick (b, hzTick); tickAt = 0; }
                const int run = std::min (n, tickLen - tickAt); float rate[kBlock], L[kBlock] = {}, R[kBlock] = {}, mid[kBlock] = {}, side[kBlock] = {};
                for (int j = 0; j < run; ++j) rate[j] = b.pitchHz != nullptr ? spec::okHz (b.pitchHz[from + j]) / hzTick : 1.0f;
                if (b.fm != nullptr)
                {
                    // the reading position shifts: slowly through the sound, and at audio rate as the phase of every partial
                    const float d = (float) (spec::kFmIndex * sr / (spec::kTau * hzTick)), k = (float) (1.0 - std::exp (-1.0 / (0.02 * sr)));
                    for (int j = 0; j < run; ++j) { float f = b.fm[from + j]; f = f > -4.0f ? (f < 4.0f ? f : 4.0f) : -4.0f; rate[j] += std::clamp (d * (f - fmLast), -4.0f, 4.0f); fmLast = f; fmLp += (std::clamp (f, -1.0f, 1.0f) - fmLp) * k; }
                }
                else { fmLast = 0; fmLp *= 0.96f; if (std::abs (fmLp) < 1.0e-6f) fmLp = 0; }
                if (method == mTapestry) threads (rate, run, b.fm != nullptr, L, R); else spec::sineBank (list, rate, run, L, R);
                noise.render (*bank, nOut, run, mid); noiseS.render (*bank, nOut, run, side);
                for (int j = 0; j < run; ++j) { velNow += (vel - velNow) * 0.02f; b.outL[from + j] = (L[j] + 0.94f * mid[j] + 0.34f * side[j]) * velNow; b.outR[from + j] = (R[j] + 0.94f * mid[j] - 0.34f * side[j]) * velNow; }
                tickAt += run; from += run; n -= run;
            }
        }

        // Warmth (an even and odd bend of the wave, its highs rounded), Tone, no DC, the ending
        void finish (SpiritBlock& b)
        {
            const float w = spec::pct (b.dial[11]), w0 = warm < 0 ? w : warm; warm = w; float* const ch[2] = { b.outL, b.outR };
            if (w > 0 || w0 > 0)
            {
                const float hk = (float) (1.0 - std::exp (-spec::kTau * 2800.0 / sr));
                for (int c = 0; c < 2; ++c) for (int j = 0; j < kBlock; ++j)
                {
                    const double ww = w0 + (w - w0) * (j + 1) / kBlock, dr = 1.5 + 9.0 * ww, bias = 0.35, x = ch[c][j] * dr + bias, x0 = sx[c]; sx[c] = x; const double F1 = std::sqrt (1 + x * x), F0 = std::sqrt (1 + x0 * x0);
                    const double y = std::abs (x - x0) > 1.0e-5 ? (F1 - F0) / (x - x0) : x / F1;             // x / sqrt (1 + x^2) through its integral: little aliasing
                    double v = (y - 0.3303504) / (0.84093 * dr) * (1 + 0.22 * ww * 9.0 * 0.35); hs[c] += ((float) v - hs[c]) * hk; v -= 0.55 * ww * (v - hs[c]);
                    const double mix = std::min (1.0, ww * 5.0); ch[c][j] = (float) (ch[c][j] + (v - ch[c][j]) * mix);
                }
                for (auto& x : hs) if (std::abs (x) < 1.0e-15f) x = 0;
            }
            else for (int c = 0; c < 2; ++c) { sx[c] = 0.35 + 1.5 * ch[c][kBlock - 1]; hs[c] = ch[c][kBlock - 1]; }
            tone.run (b.outL, b.outR, kBlock, b.dial[5] > 0 ? b.dial[5] : 20000.0f, sr);
            const float r = (float) (1.0 - spec::kTau * 6.0 / sr);
            for (int c = 0; c < 2; ++c) { for (int j = 0; j < kBlock; ++j) { const float x = ch[c][j]; float y = x - dcX[c] + r * dcY[c]; dcX[c] = x; dcY[c] = y; ch[c][j] = y; } if (std::abs (dcY[c]) < 1.0e-15f) dcY[c] = 0; }
            if (end.done) for (int j = 0; j < kBlock; ++j) { stop = std::max (0.0f, stop - 1.0f / (0.03f * (float) sr)); b.outL[j] *= stop; b.outR[j] *= stop; } else if (stop < 1) for (int j = 0; j < kBlock; ++j) { stop = std::min (1.0f, stop + 1.0f / (0.002f * (float) sr)); b.outL[j] *= stop; b.outR[j] *= stop; }
            end.run (b.outL, b.outR, kBlock);
        }

        double sr = 48000, tickSec = 0.00133; int tickLen = 64, tickAt = 64; float lfInc = 0, lfTop = 14; std::shared_ptr<const relic::Analysis> fallback; const relic::Analysis* an = nullptr; std::shared_ptr<const spec::BankCoef<spec::kNB>> bank;
        NoteInfo info; spec::Rng rng; spec::Ending end; spec::Lp2 tone; int method = 0, lastMethod = -1, lastM = 0; bool first = true, posSet = false, hasCurve = false, wLive = false, turned = false;
        double u = 0, uRead = 0, dir = 1, tNote = 0, pTone = 0, pRef = 0; float posLast = 0, jit = 0, jitTo = 0, fmLp = 0, fmLast = 0, lfNote = 8, hzTick = 261, vel = 1, velNow = 1, warm = -1, stop = 1, feed = 0; int jitLeft = 0;
        float curve[130] = {}, lfK[kSlots] = {}; Row uRow {}; const float* nRow = nullptr;
        std::uint32_t ph[kSlots] = {}, wSeed[8] = {}; float sm[kSlots] = {}, lfS[kSlots] = {}, amp[kSlots] = {}, aNow[kSlots] = {}, pan[kSlots] = {}, wa[kSlots] = {}, wb[kSlots] = {}, lfOut[kSlots] = {};
        float mO[kSlots] = {}, mAmp[kSlots] = {}, mPan[kSlots] = {}, mFrom[kSlots] = {}, genLevel[kGens] = {}, genTo[kGens] = {}, mClock = 0; int hadGen = 0, genDrop = 0;
        float zr[kSlots] = {}, zi[kSlots] = {}, tr[kSlots] = {}, ti[kSlots] = {}, cr[kSlots] = {}, ci[kSlots] = {};
        spec::BankList list; spec::NoiseBank noise, noiseS; float nLev[spec::kNB] = {}, nOut[spec::kNB] = {};
        double sx[2] = {}; float hs[2] = {}, dcX[2] = {}, dcY[2] = {}; spec::BankState<spec::kNB> bodySt[2]; float bodyG[2][spec::kNB] = {}; int bodyCalls = 0;
    };
}
