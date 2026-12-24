// Cabal: the light buffer (see CabalLight.h). Four 16-bit numbers a pixel (red, green, blue, nothing), kUnit = full strength, sums that cannot wrap.
#include "CabalLight.h"
#include "CabalSimd.h"
#include <cmath>

namespace cnc::ui
{
    using U16 = std::uint16_t; static constexpr float kUnit = 8192.0f, kGamma = 1.7f;
    static constexpr float kGlow = 0.18f; static constexpr int kReach = 26000;      // the bloom of every display: how strong it is, and how much of it is the widest, softest part (0 to 65535)

    // ---- one pixel (64 bits) and two pixels (128 bits) at once
   #if CNC_SSE
    struct X2 { __m128i v; }; static inline X2 get2 (const U16* p) { return { _mm_loadu_si128 (reinterpret_cast<const __m128i*> (p)) }; } static inline void put2 (U16* p, X2 a) { _mm_storeu_si128 (reinterpret_cast<__m128i*> (p), a.v); }
    static inline X2 get1 (const U16* p) { return { _mm_loadl_epi64 (reinterpret_cast<const __m128i*> (p)) }; } static inline void put1 (U16* p, X2 a) { _mm_storel_epi64 (reinterpret_cast<__m128i*> (p), a.v); }
    static inline X2 all (int x) { return { _mm_set1_epi16 ((short) x) }; } static inline X2 operator+ (X2 a, X2 b) { return { _mm_adds_epu16 (a.v, b.v) }; } static inline X2 operator- (X2 a, X2 b) { return { _mm_subs_epu16 (a.v, b.v) }; }
    static inline X2 mul (X2 a, X2 b) { return { _mm_mulhi_epu16 (a.v, b.v) }; } static inline X2 mean (X2 a, X2 b) { return { _mm_avg_epu16 (a.v, b.v) }; } static inline X2 low (X2 a, X2 b) { return { _mm_unpacklo_epi64 (a.v, b.v) }; } static inline X2 high (X2 a) { return { _mm_unpackhi_epi64 (a.v, a.v) }; }
    static inline X2 turn1 (X2 a) { return { _mm_shufflehi_epi16 (_mm_shufflelo_epi16 (a.v, _MM_SHUFFLE (3, 0, 2, 1)), _MM_SHUFFLE (3, 0, 2, 1)) }; }      // g b r, in both pixels
    static inline bool dark (X2 a) { return _mm_movemask_epi8 (_mm_cmpeq_epi8 (a.v, _mm_setzero_si128())) == 0xffff; } static inline X2 either (X2 a, X2 b) { return { _mm_or_si128 (a.v, b.v) }; }
   #elif CNC_NEON
    struct X2 { uint16x8_t v; }; static inline X2 get2 (const U16* p) { return { vld1q_u16 (p) }; } static inline void put2 (U16* p, X2 a) { vst1q_u16 (p, a.v); }
    static inline X2 get1 (const U16* p) { return { vcombine_u16 (vld1_u16 (p), vdup_n_u16 (0)) }; } static inline void put1 (U16* p, X2 a) { vst1_u16 (p, vget_low_u16 (a.v)); }
    static inline X2 all (int x) { return { vdupq_n_u16 ((U16) x) }; } static inline X2 operator+ (X2 a, X2 b) { return { vqaddq_u16 (a.v, b.v) }; } static inline X2 operator- (X2 a, X2 b) { return { vqsubq_u16 (a.v, b.v) }; }
    static inline X2 mul (X2 a, X2 b) { return { vcombine_u16 (vshrn_n_u32 (vmull_u16 (vget_low_u16 (a.v), vget_low_u16 (b.v)), 16), vshrn_n_u32 (vmull_u16 (vget_high_u16 (a.v), vget_high_u16 (b.v)), 16)) }; } static inline X2 mean (X2 a, X2 b) { return { vrhaddq_u16 (a.v, b.v) }; }
    static inline X2 low (X2 a, X2 b) { return { vcombine_u16 (vget_low_u16 (a.v), vget_low_u16 (b.v)) }; } static inline X2 high (X2 a) { return { vcombine_u16 (vget_high_u16 (a.v), vget_high_u16 (a.v)) }; }
    static inline X2 turn1 (X2 a) { const uint8x8_t t = vcreate_u8 (0x0706010005040302ull); return { vcombine_u16 (vreinterpret_u16_u8 (vtbl1_u8 (vreinterpret_u8_u16 (vget_low_u16 (a.v)), t)), vreinterpret_u16_u8 (vtbl1_u8 (vreinterpret_u8_u16 (vget_high_u16 (a.v)), t))) }; }
    static inline bool dark (X2 a) { const uint64x2_t q = vreinterpretq_u64_u16 (a.v); return (vgetq_lane_u64 (q, 0) | vgetq_lane_u64 (q, 1)) == 0; } static inline X2 either (X2 a, X2 b) { return { vorrq_u16 (a.v, b.v) }; }
   #else
    struct X2 { U16 v[8]; }; template <class F> static inline X2 each (X2 a, X2 b, F f) { X2 r; for (int i = 0; i < 8; ++i) r.v[i] = (U16) f ((int) a.v[i], (int) b.v[i]); return r; }
    static inline X2 get2 (const U16* p) { X2 r; std::memcpy (r.v, p, 16); return r; } static inline void put2 (U16* p, X2 a) { std::memcpy (p, a.v, 16); } static inline X2 get1 (const U16* p) { X2 r {}; std::memcpy (r.v, p, 8); return r; } static inline void put1 (U16* p, X2 a) { std::memcpy (p, a.v, 8); }
    static inline X2 all (int x) { X2 r; for (auto& q : r.v) q = (U16) x; return r; } static inline X2 operator+ (X2 a, X2 b) { return each (a, b, [] (int x, int y) { return std::min (65535, x + y); }); } static inline X2 operator- (X2 a, X2 b) { return each (a, b, [] (int x, int y) { return std::max (0, x - y); }); }
    static inline X2 mul (X2 a, X2 b) { return each (a, b, [] (int x, int y) { return (int) (((std::uint32_t) x * (std::uint32_t) y) >> 16); }); } static inline X2 mean (X2 a, X2 b) { return each (a, b, [] (int x, int y) { return (x + y + 1) >> 1; }); }
    static inline X2 low (X2 a, X2 b) { X2 r; std::memcpy (r.v, a.v, 8); std::memcpy (r.v + 4, b.v, 8); return r; } static inline X2 high (X2 a) { X2 r; std::memcpy (r.v, a.v + 4, 8); std::memcpy (r.v + 4, a.v + 4, 8); return r; }
    static inline X2 turn1 (X2 a) { return { { a.v[1], a.v[2], a.v[0], a.v[3], a.v[5], a.v[6], a.v[4], a.v[7] } }; } static inline bool dark (X2 a) { for (auto q : a.v) if (q) return false; return true; } static inline X2 either (X2 a, X2 b) { return each (a, b, [] (int x, int y) { return x | y; }); }
   #endif
    // light to colour, two pixels: y = x / sqrt (x x + a x + b), which is straight in the dark and bends to full strength; then over the ground (r g b 255, two of them), with a fine pattern n that hides the steps
    static constexpr float kBend = 0.36f * kUnit, kToe = 0.05f * kUnit * kUnit;
   #if CNC_SSE
    static inline __m128i tone4 (__m128i i) { const __m128 x = _mm_cvtepi32_ps (i), q = _mm_rsqrt_ps (_mm_add_ps (_mm_mul_ps (x, _mm_add_ps (x, _mm_set1_ps (kBend))), _mm_set1_ps (kToe))); return _mm_cvttps_epi32 (_mm_min_ps (_mm_mul_ps (_mm_mul_ps (x, q), _mm_set1_ps (32640.0f)), _mm_set1_ps (32640.0f))); }
    static inline X2 tone2 (X2 a) { const __m128i o0 = _mm_setzero_si128(); return { _mm_packs_epi32 (tone4 (_mm_unpacklo_epi16 (a.v, o0)), tone4 (_mm_unpackhi_epi16 (a.v, o0))) }; }
    static inline void over2 (X2 z, const std::uint8_t* g, const std::uint8_t* n, std::uint8_t* o)
    {
        const __m128i o0 = _mm_setzero_si128(), b = _mm_unpacklo_epi8 (o0, _mm_loadl_epi64 (reinterpret_cast<const __m128i*> (g))), d = _mm_unpacklo_epi8 (_mm_loadl_epi64 (reinterpret_cast<const __m128i*> (n)), o0);
        _mm_storel_epi64 (reinterpret_cast<__m128i*> (o), _mm_packus_epi16 (_mm_srli_epi16 (_mm_adds_epi16 (_mm_adds_epi16 (z.v, _mm_mulhi_epu16 (b, _mm_sub_epi16 (_mm_set1_epi16 (32767), z.v))), d), 7), o0));
    }
   #elif CNC_NEON
    static inline uint16x4_t tone4 (uint16x4_t i) { const float32x4_t x = vcvtq_f32_u32 (vmovl_u16 (i)), y = vaddq_f32 (vmulq_f32 (x, vaddq_f32 (x, vdupq_n_f32 (kBend))), vdupq_n_f32 (kToe)); float32x4_t q = vrsqrteq_f32 (y); q = vmulq_f32 (q, vrsqrtsq_f32 (vmulq_f32 (y, q), q)); return vmovn_u32 (vcvtq_u32_f32 (vminq_f32 (vmulq_n_f32 (vmulq_f32 (x, q), 32640.0f), vdupq_n_f32 (32640.0f)))); }
    static inline X2 tone2 (X2 a) { return { vcombine_u16 (tone4 (vget_low_u16 (a.v)), tone4 (vget_high_u16 (a.v))) }; }
    static inline void over2 (X2 q, const std::uint8_t* g, const std::uint8_t* n, std::uint8_t* o) { const uint16x8_t z = q.v, b = vshll_n_u8 (vld1_u8 (g), 8), r = mul ({ b }, { vsubq_u16 (vdupq_n_u16 (32767), z) }).v; vst1_u8 (o, vqmovn_u16 (vshrq_n_u16 (vaddq_u16 (vaddq_u16 (z, r), vmovl_u8 (vld1_u8 (n))), 7))); }
   #else
    static inline X2 tone2 (X2 a) { X2 q; for (int i = 0; i < 8; ++i) { const float x = a.v[i]; q.v[i] = (U16) std::min (32640.0f, 32640.0f * x / std::sqrt (x * x + kBend * x + kToe)); } return q; }
    static inline void over2 (X2 q, const std::uint8_t* g, const std::uint8_t* n, std::uint8_t* o) { for (int i = 0; i < 8; ++i) { const int z = q.v[i]; o[i] = (std::uint8_t) std::min (255, (z + ((g[i] * 256 * (32767 - z)) >> 16) + n[i]) >> 7); } }
   #endif
    static constexpr int kCell = 32; static inline std::uint64_t cellAt (int x) { return 1ull << (x >> 5); }
    static inline X2 most (X2 a, X2 b) { return (a - b) + b; }
    static inline int cover (float a) { return a <= 0 ? 0 : a >= 1 ? 65535 : (int) (a * 65535.0f); }
    static inline void add1 (U16* p, X2 c, float a) { put1 (p, get1 (p) + mul (c, all (cover (a)))); }

    // ---- colours
    static Lux linear (juce::Colour c) { return { std::pow (c.getFloatRed(), kGamma), std::pow (c.getFloatGreen(), kGamma), std::pow (c.getFloatBlue(), kGamma) }; }
    Tint::Tint (juce::Colour c)                                                             // the slots are soft pigments; as light they are the same hues with more colour
    {
        float hue, sat, v; c.getHSB (hue, sat, v); sat = juce::jlimit (0.0f, 0.86f, 0.18f + sat * 1.25f); auto at = [] (float h, float s, float b) { return linear (juce::Colour::fromHSV (h - std::floor (h), s, b, 1.0f)); };
        main = at (hue, sat, 1); deep = at (hue, juce::jmin (0.95f, sat + 0.18f), 0.8f); warm = at (hue, sat * 0.5f, 1); hot = at (hue, sat * 0.2f, 1); pale = at (hue, sat * 0.16f, 0.8f);
    }
    static void ink (U16* c, Lux x) { auto q = [] (float v) { return (U16) juce::jlimit (0.0f, 65535.0f, v * kUnit); }; c[juce::PixelRGB::indexR] = q (x.r); c[juce::PixelRGB::indexG] = q (x.g); c[juce::PixelRGB::indexB] = q (x.b); c[3] = 0; }      // in the order of the picture's own bytes

    // ---- memory
    static std::vector<Light*>& lights() { static std::vector<Light*> v; return v; }        // message thread only
    Light::Light() { lights().push_back (this); }
    Light::~Light() { auto& v = lights(); v.erase (std::remove (v.begin(), v.end(), this), v.end()); }
    void Light::dropAll (const void* w) { for (auto* l : lights()) if (l->window == w) l->drop(); }
    void Light::drop() { for (auto* l : { &now, &trail, &l2, &l4, &l8, &l16, &tmp, &spread }) l->none(); for (auto& s : sum) std::vector<U16>().swap (s); std::vector<U16>().swap (half); std::vector<U16>().swap (glow); std::vector<U16>().swap (vert); std::vector<std::uint8_t>().swap (under); for (auto* m : { &lit, &old, &was }) std::vector<std::uint64_t>().swap (*m); ground = {}; out = {}; bw = bh = pw = ph = 0; beatAt = -1; z = 0; glowing = false; }
    void Light::Level::size (int a, int b) { w = a; h = b; stride = (w + 2) * 4; d.assign ((size_t) ((h + 2) * stride + 8), 0); }      // 8 more: two pixels are read at once, also when a row has an odd number
    void Light::Level::edges() { for (int y = 0; y < h; ++y) { U16* p = row (y); std::memcpy (p - 4, p, 8); std::memcpy (p + 4 * w, p + 4 * (w - 1), 8); } std::memcpy (row (-1) - 4, row (0) - 4, (size_t) stride * 2); std::memcpy (row (h) - 4, row (h - 1) - 4, (size_t) stride * 2); }

    bool Light::begin (juce::Graphics& g, R where, int beat, std::uint64_t key, const std::function<void (juce::Graphics&)>& still, float tail, float after)
    {
        const float zz = juce::jlimit (0.25f, 8.0f, g.getInternalContext().getPhysicalPixelScaleFactor()); const int w = juce::jmax (1, juce::roundToInt (where.getWidth() * zz)), hh = juce::jmax (1, juce::roundToInt (where.getHeight() * zz)); fresh = false;
        if (w != pw || hh != ph || zz != z || out.isNull())
        {
            z = zz; pw = w; ph = hh; k = z < 1.7f ? 1 : z < 3.4f ? 2 : 4; while (pw / k > 2000) k *= 2; sc = z / (float) k; bw = ((pw + k - 1) / k + 15) & ~15; bh = ((ph + k - 1) / k + 15) & ~15; now.size (bw, bh); trail.size (bw, bh); l2.size (bw / 2, bh / 2); l4.size (bw / 4, bh / 4); l8.size (bw / 8, bh / 8); l16.size (bw / 16, bh / 16); tmp.size (bw / 4, bh / 4); spread.size (bw / 8, bh / 8);
            for (auto& s : sum) s.assign ((size_t) (bw + 2) * 4, 0); half.assign ((size_t) (bw + 24) * 4, 0); glow.assign ((size_t) (bw + 24) * 4, 0); vert.assign ((size_t) (bw + 24) * 4, 0); lit.assign ((size_t) bh, 0); old.assign ((size_t) bh, 0); was.assign ((size_t) ph, ~0ull); out = juce::Image (juce::Image::RGB, pw, ph, false, juce::SoftwareImageType()); keyAt = ~key; beatAt = -1; fresh = true;
        }
        area = where; if (key != keyAt)
        {
            keyAt = key; if (ground.isNull() || ground.getWidth() != pw || ground.getHeight() != ph) ground = juce::Image (juce::Image::RGB, pw, ph, false, juce::SoftwareImageType()); { juce::Graphics q (ground); q.addTransform (juce::AffineTransform::translation (-where.getX(), -where.getY()).scaled (z)); still (q); } { under.resize ((size_t) (pw * ph) * 4 + 8); const juce::Image::BitmapData G (ground, juce::Image::BitmapData::readOnly); for (int y = 0; y < ph; ++y) { const std::uint8_t* p = G.getLinePointer (y); std::uint8_t* o = under.data() + (size_t) (y * pw) * 4; for (int x = 0; x < pw; ++x, p += G.pixelStride, o += 4) { o[0] = p[0]; o[1] = p[1]; o[2] = p[2]; o[3] = 255; } } } std::fill (was.begin(), was.end(), ~0ull); dirty = true;
        }
        if (beat == beatAt && ! dirty) return false;
        const int gone = beatAt < 0 ? 1 : juce::jlimit (1, 6, beat - beatAt); seconds = (float) gone / 30.0f; beatAt = beat; age (std::pow (0.1f, seconds / juce::jmax (0.02f, tail)), after); if (hazy) { std::fill (spread.d.begin(), spread.d.end(), (U16) 0); hazy = false; } dirty = true; return true;
    }

    void Light::age (float keep, float after)                                              // the last frame goes into the afterglow, which fades
    {
        const X2 f = all (cover (keep)), n = all (cover (after)), none = all (0); std::uint64_t all_ = 0;
        for (int y = 0; y < bh; ++y)
        {
            const std::uint64_t m = lit[(size_t) y] | old[(size_t) y]; if (m == 0) continue; std::uint64_t left = 0; U16 *a = now.row (y), *t = trail.row (y);
            for (int c = 0; c * kCell < bw; ++c) if (m >> c & 1) { X2 any = none; for (int x = c * kCell * 4, e = juce::jmin (bw, (c + 1) * kCell) * 4; x < e; x += 8) { const X2 r = most (mul (get2 (a + x), n), mul (get2 (t + x), f)); any = either (any, r); put2 (t + x, r); put2 (a + x, none); } if (! dark (any)) left |= 1ull << c; }
            lit[(size_t) y] = 0; old[(size_t) y] = left; all_ |= left;
        }
        glowing = all_ != 0;
    }

    // ---- strokes. Inside, everything is in buffer pixels
    void Light::seg (float x0, float y0, float x1, float y1, const U16* col, float a0, float a1, float w)
    {
        const X2 c = get1 (col); if (w < 1) { a0 *= w; a1 *= w; w = 1; } const bool steep = std::abs (y1 - y0) > std::abs (x1 - x0); if (steep) { std::swap (x0, y0); std::swap (x1, y1); } if (x0 > x1) { std::swap (x0, x1); std::swap (y0, y1); std::swap (a0, a1); }
        const float d = x1 - x0; if (! (d > 1.0e-6f)) return; const float gy = (y1 - y0) / d, ga = (a1 - a0) / d, hw = 0.5f * w * std::sqrt (1 + gy * gy); const int along = steep ? bh : bw, across = steep ? bw : bh; int i = juce::jmax (0, (int) std::ceil (x0 - 0.5f)); const int e = juce::jmin (along, (int) std::ceil (x1 - 0.5f)); if (i >= e) return;
        const std::ptrdiff_t sa = steep ? now.stride : 4, sb = steep ? 4 : now.stride; U16* p = now.row (0) + sa * i; float n = y0 + gy * ((float) i + 0.5f - x0), a = a0 + ga * ((float) i + 0.5f - x0);
        for (; i < e; ++i, p += sa, n += gy, a += ga) { const float lo = n - hw, hi = n + hw; int j = (int) std::floor (lo); const int je = (int) std::ceil (hi); if (je <= 0 || j >= across) continue; j = juce::jmax (0, j); const int m = juce::jmin (across, je); for (; j < m; ++j) { const float s = juce::jmin (hi, (float) j + 1) - juce::jmax (lo, (float) j); add1 (p + sb * j, c, s * a); lit[(size_t) (steep ? i : j)] |= cellAt (steep ? j : i); } }
    }
    static float ends (float u, float taper) { if (taper <= 0) return 1; const float q = juce::jmin (u, 1 - u) / taper; return q >= 1 ? 1.0f : q <= 0 ? 0.0f : q * q * (3 - 2 * q); }
    void Light::line (P2 a, P2 b, Lux x, float a0, float a1, float w) { U16 c[4]; const float m = juce::jmax (1.0f, a0, a1); ink (c, x * m); seg ((a.x - area.getX()) * sc, (a.y - area.getY()) * sc, (b.x - area.getX()) * sc, (b.y - area.getY()) * sc, c, a0 / m, a1 / m, w * sc); }
    void Light::poly (const P2* p, int n, Lux x, float s, float w, float taper)
    {
        if (n < 2 || s <= 0) return; U16 c[4]; ink (c, x * s); const float ox = area.getX(), oy = area.getY(), u = 1 / (float) (n - 1); float a = ends (0, taper); for (int i = 1; i < n; ++i) { const float b = ends (u * (float) i, taper); seg ((p[i - 1].x - ox) * sc, (p[i - 1].y - oy) * sc, (p[i].x - ox) * sc, (p[i].y - oy) * sc, c, a, b, w * sc); a = b; }
    }
    void Light::poly (const P2* p, const float* s, int n, Lux x, float w)
    {
        float m = 0; for (int i = 0; i < n; ++i) m = juce::jmax (m, s[i]); if (n < 2 || m <= 0.0005f) return; U16 c[4]; ink (c, x * m); const float ox = area.getX(), oy = area.getY(), q = 1 / m; for (int i = 1; i < n; ++i) if (s[i - 1] > 0 || s[i] > 0) seg ((p[i - 1].x - ox) * sc, (p[i - 1].y - oy) * sc, (p[i].x - ox) * sc, (p[i].y - oy) * sc, c, s[i - 1] * q, s[i] * q, w * sc);
    }
    void Light::ribbon (const P2* p, const P2* q, int n, Lux x, float sa, float sb, float taper)
    {
        const float m = juce::jmax (sa, sb); if (n < 2 || m <= 0) return; U16 col[4]; ink (col, x * m); const X2 c = get1 (col); sa /= m; sb /= m; const float ox = area.getX(), oy = area.getY(); int i = 1;
        for (int X = juce::jmax (0, (int) std::ceil ((p[0].x - ox) * sc - 0.5f)); X < bw; ++X)
        {
            const float at = ((float) X + 0.5f) / sc + ox; while (i < n - 1 && p[i].x < at) ++i; if (at > p[n - 1].x) break; const float f = juce::jlimit (0.0f, 1.0f, (at - p[i - 1].x) / juce::jmax (1.0e-4f, p[i].x - p[i - 1].x)); float y0 = (p[i - 1].y + (p[i].y - p[i - 1].y) * f - oy) * sc, y1 = (q[i - 1].y + (q[i].y - q[i - 1].y) * f - oy) * sc, a0 = sa, a1 = sb; if (y0 > y1) { std::swap (y0, y1); std::swap (a0, a1); }
            const float t = ends (((float) (i - 1) + f) / (float) (n - 1), taper); a0 *= t; a1 *= t; const float ga = (a1 - a0) / juce::jmax (0.5f, y1 - y0); const int j0 = juce::jmax (0, (int) std::floor (y0)), j1 = juce::jmin (bh, (int) std::ceil (y1)); U16* o = now.row (0) + 4 * X + (std::ptrdiff_t) now.stride * j0;
            for (int j = j0; j < j1; ++j, o += now.stride) { const float s = juce::jmin (y1, (float) j + 1) - juce::jmax (y0, (float) j); add1 (o, c, s * (a0 + ga * juce::jmax (0.0f, (float) j + 0.5f - y0))); lit[(size_t) j] |= cellAt (X); }
        }
    }
    void Light::drape (const P2* p, int n, float base, Lux x, float s, float taper)
    {
        if (n < 2 || s <= 0) return; U16 col[4]; ink (col, x * s); const X2 c = get1 (col); const float ox = area.getX(), oy = area.getY(), yb = (base - oy) * sc; int i = 1;
        for (int X = juce::jmax (0, (int) std::ceil ((p[0].x - ox) * sc - 0.5f)); X < bw; ++X)
        {
            const float at = ((float) X + 0.5f) / sc + ox; while (i < n - 1 && p[i].x < at) ++i; if (at > p[n - 1].x) break; const float f = juce::jlimit (0.0f, 1.0f, (at - p[i - 1].x) / juce::jmax (1.0e-4f, p[i].x - p[i - 1].x)), y = (p[i - 1].y + (p[i].y - p[i - 1].y) * f - oy) * sc, len = std::abs (yb - y); if (len < 0.5f) continue;
            const float t = ends (((float) (i - 1) + f) / (float) (n - 1), taper), lo = juce::jmin (y, yb), hi = juce::jmax (y, yb); const int j0 = juce::jmax (0, (int) std::floor (lo)), j1 = juce::jmin (bh, (int) std::ceil (hi)); U16* o = now.row (0) + 4 * X + (std::ptrdiff_t) now.stride * j0;
            for (int j = j0; j < j1; ++j, o += now.stride) { const float q = juce::jlimit (0.0f, 1.0f, 1 - std::abs ((float) j + 0.5f - y) / len), v = juce::jmin (hi, (float) j + 1) - juce::jmax (lo, (float) j); add1 (o, c, t * v * q * q); lit[(size_t) j] |= cellAt (X); }
        }
    }
    void Light::streak (float x, float y0, float y1, Lux l, float a0, float a1, float w)
    {
        const float m = juce::jmax (a0, a1); if (m <= 0) return; U16 col[4]; ink (col, l * m); a0 /= m; a1 /= m; x = (x - area.getX()) * sc; y0 = (y0 - area.getY()) * sc; y1 = (y1 - area.getY()) * sc; w *= sc; if (w < 1) { a0 *= w; a1 *= w; w = 1; } if (y0 > y1) { std::swap (y0, y1); std::swap (a0, a1); }
        const float lo = x - w * 0.5f, hi = x + w * 0.5f, ga = (a1 - a0) / juce::jmax (0.5f, y1 - y0); const int i0 = juce::jmax (0, (int) std::floor (lo)), i1 = juce::jmin (bw, (int) std::ceil (hi)), j0 = juce::jmax (0, (int) std::floor (y0)), j1 = juce::jmin (bh, (int) std::ceil (y1)); if (i0 >= i1 || j0 >= j1) return; const X2 c = get1 (col);
        for (int j = j0; j < j1; ++j) { const float v = (juce::jmin (y1, (float) j + 1) - juce::jmax (y0, (float) j)) * (a0 + ga * juce::jmax (0.0f, (float) j + 0.5f - y0)); for (int i = i0; i < i1; i += kCell) lit[(size_t) j] |= cellAt (i); lit[(size_t) j] |= cellAt (i1 - 1); U16* o = now.row (j); for (int i = i0; i < i1; ++i) add1 (o + 4 * i, c, v * (juce::jmin (hi, (float) i + 1) - juce::jmax (lo, (float) i))); }
    }
    void Light::point (P2 p, float r, Lux l, float s)
    {
        if (s <= 0 || r <= 0) return; const float x = (p.x - area.getX()) * sc, y = (p.y - area.getY()) * sc; r *= sc; if (r < 1.2f) { s *= r * r / 1.44f; r = 1.2f; } if (x + r <= 0 || y + r <= 0 || x - r >= (float) bw || y - r >= (float) bh) return; U16 col[4]; ink (col, l * s); const X2 c = get1 (col); const int i0 = juce::jmax (0, (int) std::floor (x - r)), i1 = juce::jmin (bw, (int) std::ceil (x + r)), j0 = juce::jmax (0, (int) std::floor (y - r)), j1 = juce::jmin (bh, (int) std::ceil (y + r)); const float q = 1 / (r * r);
        for (int j = j0; j < j1; ++j) { const float dy = (float) j + 0.5f - y; for (int i = i0; i < i1; i += kCell) lit[(size_t) j] |= cellAt (i); lit[(size_t) j] |= cellAt (i1 - 1); U16* o = now.row (j); for (int i = i0; i < i1; ++i) { const float dx = (float) i + 0.5f - x, a = 1 - (dx * dx + dy * dy) * q; if (a > 0) add1 (o + 4 * i, c, a * a); } }
    }
    void Light::haze (P2 p, float rx, float ry, Lux l, float s)
    {
        if (s <= 0.0002f) return; hazy = true; U16 col[4]; ink (col, l * s); const X2 c = get1 (col); const float u = sc / 8, x = (p.x - area.getX()) * u, y = (p.y - area.getY()) * u; rx *= u; ry *= u; const int i0 = juce::jmax (0, (int) std::floor (x - rx)), i1 = juce::jmin (spread.w, (int) std::ceil (x + rx)), j0 = juce::jmax (0, (int) std::floor (y - ry)), j1 = juce::jmin (spread.h, (int) std::ceil (y + ry));
        for (int j = j0; j < j1; ++j) { const float dy = ((float) j + 0.5f - y) / ry; U16* o = spread.row (j); for (int i = i0; i < i1; ++i) { const float dx = ((float) i + 0.5f - x) / rx, a = 1 - dx * dx - dy * dy; if (a > 0) add1 (o + 4 * i, c, a * a); } }
    }

    // ---- bloom: halves of halves, each blurred, added back on the way up
    template <class L> static void down (L& a, L& b) { for (int y = 0; y < b.h; ++y) { const U16 *p = a.row (2 * y), *q = a.row (2 * y + 1); U16* o = b.row (y); for (int x = 0; x < b.w; ++x) { const X2 v = mean (get2 (p + 8 * x), get2 (q + 8 * x)); put1 (o + 4 * x, mean (v, high (v))); } } }
    template <class L> static void blur (L& a, L& t)                                        // 1 2 1 both ways
    {
        a.edges(); for (int y = 0; y < a.h; ++y) { const U16 *p = a.row (y - 1), *q = a.row (y), *r = a.row (y + 1); U16* o = t.row (y); for (int x = -4; x < a.w * 4 + 4; x += 8) put2 (o + x, mean (get2 (q + x), mean (get2 (p + x), get2 (r + x)))); }
        for (int y = 0; y < a.h; ++y) { const U16* q = t.row (y); U16* o = a.row (y); for (int x = 0; x < a.w * 4; x += 8) put2 (o + x, mean (get2 (q + x), mean (get2 (q + x - 4), get2 (q + x + 4)))); }
    }
    static void across2 (const U16* a, int n, U16* o) { for (int x = 0; x < n; ++x) { const X2 c = get1 (a + 4 * x), m = low (c, c), s = low (get1 (a + 4 * x - 4), get1 (a + 4 * x + 4)); put2 (o + 8 * x, mean (m, mean (m, s))); } }      // twice as wide, straight lines between; a needs a pixel at each side
    template <class L> static void up (L& a, L& b, U16* line, int gain)                     // b += a, twice as large
    {
        a.edges(); const X2 g = all (gain); for (int y = 0; y < b.h; ++y) { const U16 *p = a.row (y >> 1), *q = a.row ((y >> 1) + (y & 1 ? 1 : -1)); for (int x = -4; x < a.w * 4 + 4; x += 8) put2 (line + 4 + x, mean (get2 (p + x), mean (get2 (p + x), get2 (q + x)))); U16* o = b.row (y); for (int x = 0; x < a.w; ++x) { const X2 c = get1 (line + 4 + 4 * x), m = low (c, c), s = low (get1 (line + 4 * x), get1 (line + 8 + 4 * x)); put2 (o + 8 * x, get2 (o + 8 * x) + mul (mean (m, mean (m, s)), g)); } }
    }
    void Light::bloomUp()
    {
        for (int y = 0; y < l2.h; ++y) { const U16 *a = now.row (2 * y), *b = now.row (2 * y + 1), *c = trail.row (2 * y), *d = trail.row (2 * y + 1); U16* o = l2.row (y); const std::uint64_t m = lit[(size_t) (2 * y)] | lit[(size_t) (2 * y + 1)] | old[(size_t) (2 * y)] | old[(size_t) (2 * y + 1)]; if (m == 0) { std::memset (o, 0, (size_t) l2.w * 8); continue; } for (int u = 0; u < l2.w; u += kCell / 2) { const int e = juce::jmin (l2.w, u + kCell / 2); if (! (m & cellAt (2 * u))) { std::memset (o + 4 * u, 0, (size_t) (e - u) * 8); continue; } for (int x = u; x < e; ++x) { const X2 v = mean (get2 (a + 8 * x) + get2 (c + 8 * x), get2 (b + 8 * x) + get2 (d + 8 * x)); put1 (o + 4 * x, mean (v, high (v))); } } }
        tmp.w = l4.w; tmp.h = l4.h; tmp.stride = l4.stride; down (l2, l4); blur (l4, tmp); blur (l4, tmp); down (l4, l8); if (hazy) for (int y = 0; y < l8.h; ++y) { U16* o = l8.row (y); const U16* s = spread.row (y); for (int x = 0; x < l8.w * 4; x += 8) put2 (o + x, get2 (o + x) + get2 (s + x)); }
        auto small = [this] (Level& l) { tmp.w = l.w; tmp.h = l.h; tmp.stride = l.stride; blur (l, tmp); blur (l, tmp); }; small (l8); down (l8, l16); small (l16); small (l16); up (l16, l8, vert.data(), kReach); small (l8); up (l8, l4, vert.data(), 46000); l4.edges();
    }

    // ---- to the picture. What is over full strength spills into the other two channels and turns white
    void Light::output (float bloom)
    {
        static const auto mesh = [] { const int m[4][4] = { { 8, 136, 40, 168 }, { 200, 72, 232, 104 }, { 56, 184, 24, 152 }, { 248, 120, 216, 88 } }; std::array<std::array<std::uint8_t, 16>, 4> t {}; for (size_t y = 0; y < 4; ++y) for (size_t i = 0; i < 16; ++i) t[y][i] = (std::uint8_t) (m[y][i / 4] / 2 + 1); return t; }();
        juce::Image::BitmapData O (out, juce::Image::BitmapData::writeOnly); const X2 knee = all ((int) (1.0f * kUnit)), spill = all (cover (0.45f)), gain = all (cover (bloom * kGlow)), faint = all (200); const int os = O.pixelStride;
        auto make = [&] (int y) -> U16*                                                    // one row of the sum: light, afterglow and bloom
        {
            U16* o = sum[(size_t) ((y + 3) % 3)].data() + 4; const int s = juce::jlimit (0, bh - 1, y); const U16 *a = now.row (s), *t = trail.row (s); const float q = ((float) s + 0.5f) / 4 - 0.5f; const int r = (int) std::floor (q); const X2 f1 = all (cover (q - (float) r)), f0 = all (cover (1 - q + (float) r)); const U16 *u = l4.row (r), *v = l4.row (r + 1);
            U16 *m = vert.data() + 4, *h2 = half.data() + 4; for (int x = -4; x < l4.w * 4 + 4; x += 8) put2 (m + x, (mul (get2 (u + x), f0) + mul (get2 (v + x), f1)) - faint);
            const std::uint64_t sharp = lit[(size_t) s] | old[(size_t) s]; std::uint64_t some = 0; sumSharp[(y + 3) % 3] = sharp; for (int c = 0; c * kCell < bw; ++c)
            {
                const int q0 = c * kCell / 4, q1 = juce::jmin (l4.w, q0 + kCell / 4), x0 = q0 * 2, x1 = q1 * 2; const bool own = sharp >> c & 1; X2 any = get1 (m + 4 * q0 - 4); for (int x = q0; x < q1; x += 2) any = either (any, get2 (m + 4 * x)); any = either (any, get1 (m + 4 * q1)); if (! own && dark (any)) { std::memset (o + 4 * c * kCell, 0, (size_t) (juce::jmin (bw, (c + 1) * kCell) - c * kCell) * 8); continue; } some |= 1ull << c;
                for (int x = q0 - 1; x <= q1; ++x) { const X2 n = get1 (m + 4 * x), w = low (n, n), e = low (get1 (m + 4 * juce::jmax (-1, x - 1)), get1 (m + 4 * juce::jmin (l4.w, x + 1))); put2 (h2 + 8 * x + 8, mean (w, mean (w, e))); }
                for (int x = x0; x < x1; ++x) { const U16* h = h2 + 8 + 4 * x; const X2 n0 = get1 (h), n = low (n0, n0), e = low (get1 (h - 4), get1 (h + 4)), b = mul (mean (n, mean (n, e)), gain); put2 (o + 8 * x, own ? get2 (a + 8 * x) + get2 (t + 8 * x) + b + b : b + b); }
            }
            sumLit[(y + 3) % 3] = some; std::memcpy (o - 4, o, 8); std::memcpy (o + 4 * bw, o + 4 * (bw - 1), 8); return o;
        };
        // one cell of a row of the picture, from light at the picture's own size
        // (soft: only the glow, already toned; half as many tones are worked out for it, which nobody can see)
        auto print = [&] (const U16* s, const U16* soft, int x0, int n, int y) { std::uint8_t e[kCell * 4 + 8]; const auto* d = mesh[(size_t) (y & 3)].data(); const std::uint8_t* from = under.data() + (size_t) (y * pw + x0) * 4; if (s != nullptr) { for (int i = 0; i < n; i += 2) { X2 v = get2 (s + 4 * i); const X2 r1 = turn1 (v), m = most (most (v, r1), turn1 (r1)); v = v + mul (m - knee, spill); over2 (tone2 (v), from + 4 * i, d + 4 * (i & 3), e + 4 * i); } from = e; }
            else if (soft != nullptr) { for (int i = 0; i < n; i += 2) over2 (get2 (soft + 4 * i), from + 4 * i, d + 4 * (i & 3), e + 4 * i); from = e; } std::uint8_t* t = O.getLinePointer (y) + x0 * os; if (os == 4) std::memcpy (t, from, (size_t) n * 4); else { for (int i = 0; i < n - 1; ++i) std::memcpy (t + 3 * i, from + 4 * i, 4); std::memcpy (t + 3 * (n - 1), from + 4 * (n - 1), 3); } };
        if (k == 1) { for (int y = 0; y < ph; ++y) { const U16* s = make (y); const std::uint64_t m = sumLit[(y + 3) % 3], w = m | was[(size_t) y]; was[(size_t) y] = m; for (int c = 0; c * kCell < pw; ++c) if (w >> c & 1) { const bool on = m >> c & 1, own = sumSharp[(y + 3) % 3] >> c & 1; U16 e[kCell * 4 + 16]; const U16* q = s + 4 * c * kCell; if (on && ! own) for (int i = 0, e4 = juce::jmin (kCell, bw - c * kCell); i < e4; i += 4) { const X2 z = tone2 (low (get1 (q + 4 * i), get1 (q + 4 * i + 8))); put2 (e + 4 * i, low (z, z)); put2 (e + 4 * i + 8, low (high (z), high (z))); } print (on && own ? q : nullptr, on ? e : nullptr, c * kCell, juce::jmin (kCell, pw - c * kCell), y); } } return; }
        U16 *a = make (-1), *b = make (0), *c = make (1); const int steps = juce::roundToInt (std::log2 ((float) k)); U16 one[(kCell + 4) * 4 + 8], two[(kCell * 2 + 8) * 4 + 8];
        for (int y = 0; y * k < ph; ++y)
        {
            const std::uint64_t m = sumLit[0] | sumLit[1] | sumLit[2], own = sumSharp[0] | sumSharp[1] | sumSharp[2]; for (int q = 0; q * kCell < bw; ++q) if (m >> q & 1 && ! (own >> q & 1)) for (int x = q * kCell, e = juce::jmin (bw, x + kCell); x < e; x += 2) put2 (glow.data() + 4 * x, tone2 (get2 (b + 4 * x)));
            for (int s = 0; s < k; ++s)
            {
                const int py = y * k + s; if (py >= ph) break; const U16* side = s < k / 2 ? a : c; const float far = std::abs (((float) s + 0.5f) / (float) k - 0.5f); const X2 f1 = all (cover (far)), f0 = all (cover (1 - far)); const std::uint64_t w = m | was[(size_t) py]; was[(size_t) py] = m; const int piece = kCell / k;
                for (int q = 0; q * kCell < bw; ++q)
                {
                    if (! (w >> q & 1)) continue; const bool on = m >> q & 1; for (int u = 0; u < k; ++u)       // k pieces of a cell, each one cell wide in the picture
                    {
                        const int x0 = q * kCell + u * piece, X = x0 * k, n = juce::jmin (kCell, pw - X); if (n <= 0) break; if (! on) { print (nullptr, nullptr, X, n, py); continue; } if (! (own >> q & 1)) { U16 e[kCell * 4 + 8]; const U16* z = glow.data() + 4 * x0; if (k == 2) for (int i = 0; i < piece; i += 2) { const X2 v = get2 (z + 4 * i); put2 (e + 8 * i, low (v, v)); put2 (e + 8 * i + 8, low (high (v), high (v))); } else for (int i = 0; i < kCell; ++i) std::memcpy (e + 4 * i, z + 4 * (i / k), 8); print (nullptr, e, X, n, py); continue; }
                        U16* z = one + 8; for (int x = -2; x < piece + 2; x += 2) { const int from = juce::jlimit (-1, bw - 1, x0 + x); put2 (z + 4 * x, k == 2 ? mean (get2 (b + 4 * from), mean (get2 (b + 4 * from), get2 (side + 4 * from))) : mul (get2 (b + 4 * from), f0) + mul (get2 (side + 4 * from), f1)); }
                        if (x0 == 0) std::memcpy (z - 4, z, 8); int wide_ = piece; U16* src = z; U16* dst = two + 8; for (int i = 0; i < steps; ++i) { across2 (src, wide_, dst); wide_ *= 2; if (i + 1 < steps) { std::memcpy (dst - 4, dst, 8); std::memcpy (dst + 4 * wide_, dst + 4 * (wide_ - 1), 8); std::swap (src, dst); } } print (dst, nullptr, X, n, py);
                    }
                }
            }
            a = b; b = c; c = make (y + 2);
        }
    }

    void Light::show (juce::Graphics& g, float bloom)
    {
        if (out.isNull()) return; if (dirty) { bloomUp(); output (bloom); dirty = false; } g.setOpacity (1); g.drawImageTransformed (out, juce::AffineTransform::scale (1 / z).translated (area.getX(), area.getY()));
    }

    void lightScope (Light& L, juce::Graphics& g, juce::Rectangle<float> r, const float* y, int n, float peak, const Tint& t, float level, int beat, std::uint32_t inset, bool)
    {
        if (L.begin (g, r, beat, inset, [&] (juce::Graphics& z) { z.fillAll (juce::Colour (0xff000000u | inset)); }, 0.30f, 0.45f))
        {
            using P2 = Light::P2; const auto b = r.reduced (2, 3); const float mid = b.getCentreY(), hi = b.getHeight() * 0.5f / juce::jmax (0.02f, peak), k = 0.4f + 0.6f * level; std::array<P2, 256> p, q; std::array<float, 256> s; n = juce::jmin (n, 256);
            if (level <= 0 || n < 2) { const P2 w[3] { { b.getX(), mid }, { b.getCentreX(), mid }, { b.getRight(), mid } }; const float a[3] { 0, 0.4f, 0 }; L.poly (w, a, 3, t.main); }
            else
            {
                for (int side = 0; side < 2; ++side) { for (int i = 0; i < n; ++i) { const float x = b.getX() + b.getWidth() * (float) i / (float) (n - 1); p[(size_t) i] = { x, mid - hi * (side ? juce::jmin (0.0f, y[i]) : juce::jmax (0.0f, y[i])) }; q[(size_t) i] = { x, mid }; } L.ribbon (p.data(), q.data(), n, side ? t.deep : t.warm, 0.24f * k, 0.02f, 0.14f); }
                for (int i = 0; i < n; ++i) { const float u = (float) i / (float) (n - 1), e = juce::jlimit (0.0f, 1.0f, juce::jmin (u, 1 - u) * 9), d = hi * std::abs (y[juce::jmin (n - 1, i + 1)] - y[juce::jmax (0, i - 1)]) / (2 * b.getWidth() / (float) n); p[(size_t) i] = { b.getX() + b.getWidth() * u, mid - hi * y[i] }; s[(size_t) i] = k * e * (0.25f + 0.75f / (1 + 0.35f * d)); }
                L.poly (p.data(), s.data(), n, t.main * 0.7f, 2.4f); L.poly (p.data(), s.data(), n, t.hot, 1.1f);
            }
        }
        L.show (g);
    }
}
