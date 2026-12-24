#pragma once
// Conclave: four floats at once, for x64 (SSE2), ARM (NEON) and, plain, anything else. Used by the busy loops of the engines, the filters, the ties and the voices.
#include <cstring>
#include <algorithm>
#include <cmath>
#include <cstdint>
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
        // Four floats at once. Compilers turn the plain loops into this only at some settings (gcc loses it at -O3), so the busy loops
        // say it outright; the last version is for machines without either.
       #if CNC_SSE
        struct V4 { __m128 v; static V4 at (const float* p) { return { _mm_loadu_ps (p) }; } static V4 all (float x) { return { _mm_set1_ps (x) }; } void to (float* p) const { _mm_storeu_ps (p, v); }
            static V4 phase (const std::uint32_t* p) { return { _mm_cvtepi32_ps (_mm_loadu_si128 (reinterpret_cast<const __m128i*> (p))) }; } static void turn (std::uint32_t* p, V4 d) { auto* q = reinterpret_cast<__m128i*> (p); _mm_storeu_si128 (q, _mm_add_epi32 (_mm_loadu_si128 (q), _mm_cvttps_epi32 (d.v))); }
            V4 abs() const { return { _mm_andnot_ps (_mm_set1_ps (-0.0f), v) }; } };
        inline V4 operator+ (V4 a, V4 b) { return { _mm_add_ps (a.v, b.v) }; } inline V4 operator- (V4 a, V4 b) { return { _mm_sub_ps (a.v, b.v) }; } inline V4 operator* (V4 a, V4 b) { return { _mm_mul_ps (a.v, b.v) }; }
        inline V4 least (V4 a, V4 b) { return { _mm_min_ps (a.v, b.v) }; } inline V4 most (V4 a, V4 b) { return { _mm_max_ps (a.v, b.v) }; }
        inline V4 operator/ (V4 a, V4 b) { return { _mm_div_ps (a.v, b.v) }; }
        inline V4 clean (V4 a, V4 lo, V4 hi) { const __m128 m = a.abs().v; return { _mm_and_ps (a.v, _mm_and_ps (_mm_cmpge_ps (m, lo.v), _mm_cmplt_ps (m, hi.v))) }; }     // 0 where |a| is under lo, over hi or not a number
        inline V4 above (V4 a, V4 b, V4 yes, V4 no) { const __m128 m = _mm_cmpgt_ps (a.v, b.v); return { _mm_or_ps (_mm_and_ps (m, yes.v), _mm_andnot_ps (m, no.v)) }; }
        inline V4 signed4 (V4 size, V4 sign) { const __m128 m = _mm_set1_ps (-0.0f); return { _mm_or_ps (_mm_andnot_ps (m, size.v), _mm_and_ps (m, sign.v)) }; }
        inline V4 upper (V4 a) { return { _mm_movehl_ps (a.v, a.v) }; }                     // lanes 2 3 2 3
        inline V4 join (V4 a, V4 b) { return { _mm_movelh_ps (a.v, b.v) }; }                // lanes 0 1 of a, 0 1 of b
        inline V4 pair (float a, float b) { return { _mm_unpacklo_ps (_mm_set_ss (a), _mm_set_ss (b)) }; }   // lanes 0 1, the rest 0
        inline V4 twice (float a, float b) { return { _mm_setr_ps (a, a, b, b) }; }
        inline void split (V4 a, float& x, float& y) { _mm_store_ss (&x, a.v); _mm_store_ss (&y, _mm_shuffle_ps (a.v, a.v, 1)); }
       #elif CNC_NEON
        struct V4 { float32x4_t v; static V4 at (const float* p) { return { vld1q_f32 (p) }; } static V4 all (float x) { return { vdupq_n_f32 (x) }; } void to (float* p) const { vst1q_f32 (p, v); }
            static V4 phase (const std::uint32_t* p) { return { vcvtq_f32_s32 (vreinterpretq_s32_u32 (vld1q_u32 (p))) }; } static void turn (std::uint32_t* p, V4 d) { vst1q_u32 (p, vaddq_u32 (vld1q_u32 (p), vreinterpretq_u32_s32 (vcvtq_s32_f32 (d.v)))); }
            V4 abs() const { return { vabsq_f32 (v) }; } };
        inline V4 operator+ (V4 a, V4 b) { return { vaddq_f32 (a.v, b.v) }; } inline V4 operator- (V4 a, V4 b) { return { vsubq_f32 (a.v, b.v) }; } inline V4 operator* (V4 a, V4 b) { return { vmulq_f32 (a.v, b.v) }; }
        inline V4 least (V4 a, V4 b) { return { vminq_f32 (a.v, b.v) }; } inline V4 most (V4 a, V4 b) { return { vmaxq_f32 (a.v, b.v) }; }
        inline V4 operator/ (V4 a, V4 b) { return { vdivq_f32 (a.v, b.v) }; }
        inline V4 clean (V4 a, V4 lo, V4 hi) { const float32x4_t m = vabsq_f32 (a.v); return { vreinterpretq_f32_u32 (vandq_u32 (vreinterpretq_u32_f32 (a.v), vandq_u32 (vcgeq_f32 (m, lo.v), vcltq_f32 (m, hi.v)))) }; }
        inline V4 above (V4 a, V4 b, V4 yes, V4 no) { return { vbslq_f32 (vcgtq_f32 (a.v, b.v), yes.v, no.v) }; }
        inline V4 signed4 (V4 size, V4 sign) { return { vbslq_f32 (vdupq_n_u32 (0x80000000u), sign.v, size.v) }; }
        inline V4 upper (V4 a) { return { vcombine_f32 (vget_high_f32 (a.v), vget_high_f32 (a.v)) }; }
        inline V4 join (V4 a, V4 b) { return { vcombine_f32 (vget_low_f32 (a.v), vget_low_f32 (b.v)) }; }
        inline V4 pair (float a, float b) { const float t[4] = { a, b, 0, 0 }; return V4::at (t); }
        inline V4 twice (float a, float b) { return { vcombine_f32 (vdup_n_f32 (a), vdup_n_f32 (b)) }; }
        inline void split (V4 a, float& x, float& y) { x = vgetq_lane_f32 (a.v, 0); y = vgetq_lane_f32 (a.v, 1); }
       #else
        struct V4 { float v[4]; static V4 at (const float* p) { V4 r; for (int i = 0; i < 4; ++i) r.v[i] = p[i]; return r; } static V4 all (float x) { return { { x, x, x, x } }; } void to (float* p) const { for (int i = 0; i < 4; ++i) p[i] = v[i]; }
            static V4 phase (const std::uint32_t* p) { V4 r; for (int i = 0; i < 4; ++i) r.v[i] = (float) (std::int32_t) p[i]; return r; } static void turn (std::uint32_t* p, V4 d) { for (int i = 0; i < 4; ++i) p[i] += (std::uint32_t) (std::int32_t) d.v[i]; }
            V4 abs() const { V4 r; for (int i = 0; i < 4; ++i) r.v[i] = std::abs (v[i]); return r; } };
        template <class F> inline V4 each (V4 a, V4 b, F f) { V4 r; for (int i = 0; i < 4; ++i) r.v[i] = f (a.v[i], b.v[i]); return r; }
        inline V4 operator+ (V4 a, V4 b) { return each (a, b, [] (float x, float y) { return x + y; }); } inline V4 operator- (V4 a, V4 b) { return each (a, b, [] (float x, float y) { return x - y; }); } inline V4 operator* (V4 a, V4 b) { return each (a, b, [] (float x, float y) { return x * y; }); }
        inline V4 least (V4 a, V4 b) { return each (a, b, [] (float x, float y) { return x < y ? x : y; }); } inline V4 most (V4 a, V4 b) { return each (a, b, [] (float x, float y) { return x > y ? x : y; }); }
        inline V4 operator/ (V4 a, V4 b) { return each (a, b, [] (float x, float y) { return x / y; }); }
        inline V4 clean (V4 a, V4 lo, V4 hi) { V4 r; for (int i = 0; i < 4; ++i) { const float m = std::abs (a.v[i]); r.v[i] = m >= lo.v[i] && m < hi.v[i] ? a.v[i] : 0.0f; } return r; }
        inline V4 above (V4 a, V4 b, V4 yes, V4 no) { V4 r; for (int i = 0; i < 4; ++i) r.v[i] = a.v[i] > b.v[i] ? yes.v[i] : no.v[i]; return r; }
        inline V4 signed4 (V4 size, V4 sign) { return each (size, sign, [] (float x, float y) { return std::copysign (x, y); }); }
        inline V4 upper (V4 a) { return { { a.v[2], a.v[3], a.v[2], a.v[3] } }; }
        inline V4 join (V4 a, V4 b) { return { { a.v[0], a.v[1], b.v[0], b.v[1] } }; }
        inline V4 pair (float a, float b) { return { { a, b, 0, 0 } }; }
        inline V4 twice (float a, float b) { return { { a, a, b, b } }; }
        inline void split (V4 a, float& x, float& y) { x = a.v[0]; y = a.v[1]; }
       #endif
        // four 32-bit numbers: a xorshift generator each, and an index
       #if CNC_SSE
        struct U4 { __m128i v; static U4 at (const std::uint32_t* p) { return { _mm_loadu_si128 (reinterpret_cast<const __m128i*> (p)) }; } static U4 all (std::uint32_t x) { return { _mm_set1_epi32 ((int) x) }; } void to (std::uint32_t* p) const { _mm_storeu_si128 (reinterpret_cast<__m128i*> (p), v); }
            void step() { v = _mm_xor_si128 (v, _mm_slli_epi32 (v, 13)); v = _mm_xor_si128 (v, _mm_srli_epi32 (v, 17)); v = _mm_xor_si128 (v, _mm_slli_epi32 (v, 5)); }
            template <int N> U4 down() const { return { _mm_srli_epi32 (v, N) }; } U4 operator& (U4 b) const { return { _mm_and_si128 (v, b.v) }; } U4 operator+ (U4 b) const { return { _mm_add_epi32 (v, b.v) }; }
            V4 real() const { return { _mm_cvtepi32_ps (v) }; } static U4 whole (V4 x) { return { _mm_cvttps_epi32 (x.v) }; } };       // both signed
       #elif CNC_NEON
        struct U4 { uint32x4_t v; static U4 at (const std::uint32_t* p) { return { vld1q_u32 (p) }; } static U4 all (std::uint32_t x) { return { vdupq_n_u32 (x) }; } void to (std::uint32_t* p) const { vst1q_u32 (p, v); }
            void step() { v = veorq_u32 (v, vshlq_n_u32 (v, 13)); v = veorq_u32 (v, vshrq_n_u32 (v, 17)); v = veorq_u32 (v, vshlq_n_u32 (v, 5)); }
            template <int N> U4 down() const { return { vshrq_n_u32 (v, N) }; } U4 operator& (U4 b) const { return { vandq_u32 (v, b.v) }; } U4 operator+ (U4 b) const { return { vaddq_u32 (v, b.v) }; }
            V4 real() const { return { vcvtq_f32_s32 (vreinterpretq_s32_u32 (v)) }; } static U4 whole (V4 x) { return { vreinterpretq_u32_s32 (vcvtq_s32_f32 (x.v)) }; } };
       #else
        struct U4 { std::uint32_t v[4]; static U4 at (const std::uint32_t* p) { return { { p[0], p[1], p[2], p[3] } }; } static U4 all (std::uint32_t x) { return { { x, x, x, x } }; } void to (std::uint32_t* p) const { for (int i = 0; i < 4; ++i) p[i] = v[i]; }
            void step() { for (auto& x : v) { x ^= x << 13; x ^= x >> 17; x ^= x << 5; } }
            template <int N> U4 down() const { U4 r; for (int i = 0; i < 4; ++i) r.v[i] = v[i] >> N; return r; } U4 operator& (U4 b) const { U4 r; for (int i = 0; i < 4; ++i) r.v[i] = v[i] & b.v[i]; return r; } U4 operator+ (U4 b) const { U4 r; for (int i = 0; i < 4; ++i) r.v[i] = v[i] + b.v[i]; return r; }
            V4 real() const { V4 r; for (int i = 0; i < 4; ++i) r.v[i] = (float) (std::int32_t) v[i]; return r; } static U4 whole (V4 x) { U4 r; for (int i = 0; i < 4; ++i) r.v[i] = (std::uint32_t) (std::int32_t) x.v[i]; return r; } };
       #endif
        inline float sum4 (V4 a) { float t[4]; a.to (t); return (t[0] + t[1]) + (t[2] + t[3]); }
        inline void tidy (float* p, int n, float lo = 1.0e-15f, float hi = 3.0e38f)      // tiny numbers (and, over hi, runaways) to 0; n a multiple of 4
        { const V4 l = V4::all (lo), h = V4::all (hi); for (int i = 0; i < n; i += 4) clean (V4::at (p + i), l, h).to (p + i); }
        // p times a gain that goes in a straight line from a to b over the n values
        inline void scale (float* p, int n, float a, float b)
        {
            const float d = (b - a) / (float) n; int i = 0; if (a == 1 && b == 1) return; static const float upTo[4] = { 1, 2, 3, 4 }; V4 g = V4::all (a) + V4::at (upTo) * V4::all (d); const V4 up = V4::all (4 * d);
            for (; i + 4 <= n; i += 4, g = g + up) (V4::at (p + i) * g).to (p + i); for (; i < n; ++i) p[i] *= a + d * (float) (i + 1);
        }
        inline void fill (float* p, int n, float v) { const V4 x = V4::all (v); int i = 0; for (; i + 4 <= n; i += 4) x.to (p + i); for (; i < n; ++i) p[i] = v; }
        inline void sum (const float* a, const float* b, float* o, int n) { if (! b) { std::memcpy (o, a, sizeof (float) * (size_t) n); return; } int i = 0; for (; i + 4 <= n; i += 4) (V4::at (a + i) + V4::at (b + i)).to (o + i); for (; i < n; ++i) o[i] = a[i] + b[i]; }
        inline V4 tanh4 (V4 x)
        {
            const V4 m = least (x.abs(), V4::all (6.6f)), q = m * m;
            const V4 a = m * (V4::all (34459425.0f) + q * (V4::all (4729725.0f) + q * (V4::all (135135.0f) + q * (V4::all (990.0f) + q))));
            const V4 b = V4::all (34459425.0f) + q * (V4::all (16216200.0f) + q * (V4::all (945945.0f) + q * (V4::all (13860.0f) + q * V4::all (45.0f))));
            return signed4 (least (a / b, V4::all (1)), x);
        }
    }
}
