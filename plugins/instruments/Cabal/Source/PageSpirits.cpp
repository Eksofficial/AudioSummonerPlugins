// Cabal: SPIRITS, the voice. The layer strip, the chosen spirit with its own display for each engine, ties, filters and modulators.
// Every display is drawn from the engine's own state (SpiritView) or from the saved settings, as light (CabalLight.h). Only the faint light behind drifts by itself.
#include "CabalEditor.h"
#include "CabalLook.h"
#include "CabalLight.h"

namespace cnc::ui
{
    static void line (G& g, const juce::Path& p, Col k, float w) { g.setColour (k); g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::beveled, juce::PathStrokeType::rounded)); }
    static void lit (G& g, const juce::Path& p, Col k, float w) { line (g, p, k.withMultipliedAlpha (0.16f), w + 4); line (g, p, k, w); }
    static Col own_ (const Host& h, int l) { const int e = h.engineOf (l); return e < kEngines ? col (kEngineTint[e]) : slotCol (l); }      // the engine's colour, on the dark displays
    static void name_ (G& g, R r, const Str& n, const Str& live, const Host& h, int l) { headLine (g, r, n, live, own_ (h, l).interpolatedWith (col (Scr().text), 0.35f)); }      // a display's title line, its live value in the engine's colour
    static bool files (int e) { return e == eRelic || e == eDust || e == eWitness; }
    static int idolBody (Host& h, int l) { return juce::jlimit (0, (int) body::kBodies - 1, h.geti (layerS (l, sOpt + 4))); }

    // ---- the eleven engines, as light. Each has a picture of its own, made of what the engine reports; own: the picture of the second tab
    struct Stage                                                                            // what one display remembers between frames
    {
        Light L; Motes dust; Dots dots; static constexpr int kPast = 24; std::array<std::array<float, 256>, kPast> past {}; int newest = 0, many = 0; std::array<float, 256> a {}, b {}, c {}; std::array<float, 64> was {}; std::array<P2, 256> p {}, q {}; std::array<float, 256> s {}; std::uint64_t seen = 0; float drift = 0, loud = 0, rest = 1; int turn = 0;
        void keep (const float* y, int n) { newest = (newest + 1) % kPast; auto& d = past[(size_t) newest]; for (int i = 0; i < n; ++i) d[(size_t) i] = y[i]; many = juce::jmin (many + 1, kPast); }
        bool news (const float* y, int n) const { return many == 0 || std::memcmp (past[(size_t) newest].data(), y, sizeof (float) * (size_t) n) != 0; } const std::array<float, 256>& old (int age) const { return past[(size_t) ((newest - age + 2 * kPast) % kPast)]; }
        void ease (std::array<float, 256>& d, const float* y, int n, float up, float down) { for (int i = 0; i < n; ++i) { auto& x = d[(size_t) i]; const float to = y != nullptr ? y[i] : 0; x += (to - x) * (to > x ? up : down); if (x < 1.0e-4f && to <= 0 && x > -1.0e-4f) x = 0; } }
        const P2* wave (const float* y, int n, R r, float mid, float high) { for (int i = 0; i < n; ++i) p[(size_t) i] = { r.getX() + r.getWidth() * (float) i / (float) (n - 1), mid - high * y[i] }; return p.data(); }
        // a beam writes a curve: where it hurries it is thin and faint, where it turns it lingers and burns; the ends taper to nothing
        const float* beam (const P2* w, int n, float strength, float taper, float drag = 0.45f) { for (int i = 0; i < n; ++i) { const P2 d = w[juce::jmin (n - 1, i + 1)] - w[juce::jmax (0, i - 1)]; const float u = (float) i / (float) (n - 1), e = taper <= 0 ? 1.0f : juce::jlimit (0.0f, 1.0f, juce::jmin (u, 1 - u) / taper); s[(size_t) i] = strength * e * e * (3 - 2 * e) * (0.22f + 0.78f / (1 + drag * std::abs (d.y) / juce::jmax (0.01f, d.x))); } return s.data(); }
        std::uint64_t mark (Host& h, int l) const { std::uint64_t x = 1469598103934665603ull; auto mix = [&x] (float f) { std::uint32_t u; std::memcpy (&u, &f, 4); x = (x ^ u) * 1099511628211ull; }; for (int i = 0; i < kDials; ++i) mix (h.get (layerP (l, i))); for (int i = 0; i < kOpts; ++i) mix (h.get (layerS (l, sOpt + i))); mix ((float) h.st().sound[(size_t) l]); mix ((float) h.st().nZones[(size_t) l]); mix ((float) h.st().nSlices[(size_t) l]); if (CabalProcessor::takesSound (h.engineOf (l))) { mix (h.p.importProgress (l)); mix ((float) h.p.soundName (l).hashCode()); } return x; }
        bool wakes (Host& h, int l) { const auto m = mark (h, l); const bool n = m != seen; seen = m; return n || L.busy() || dust.any() || loud > 0.002f || rest < 0.98f; }      // in silence: only while a glow fades or a dial has moved
    };
    struct Shot { Host& h; int l; bool own, on; const SpiritView& v; R r; Tint t; float loud; float d (int i) const { return h.get (layerP (l, i)); } };
    static float hash (int i) { std::uint32_t x = (std::uint32_t) i * 2654435761u; x ^= x >> 15; x *= 2246822519u; x ^= x >> 13; return (float) (x >> 8) / 16777216.0f; }
    static void behind (Stage& S, const Shot& q)                                            // a slow drift of the layer's light, as strong as the layer sounds
    {
        S.drift += S.L.dt() * S.loud; const float t = S.drift * 0.22f, a = 0.004f + 0.014f * S.loud, W = q.r.getWidth(), H = q.r.getHeight(), x = q.r.getX(), y = q.r.getY(); S.L.haze ({ x + W * (0.30f + 0.16f * std::sin (t)), y + H * (0.62f + 0.2f * std::sin (t * 0.7f)) }, W * 0.42f, H * 0.95f, q.t.deep, a); S.L.haze ({ x + W * (0.72f + 0.14f * std::sin (t * 0.8f + 2)), y + H * (0.4f + 0.2f * std::cos (t * 0.6f)) }, W * 0.36f, H * 0.85f, q.t.main, a * 0.7f); S.L.haze ({ x + W * (0.52f + 0.3f * std::sin (t * 0.5f + 4)), y + H * 0.8f }, W * 0.26f, H * 0.6f, q.t.warm, a * 0.5f);
    }
    static void calm (Stage& S, const Shot& q, float y, float x0, float x1) { const P2 w[5] { { x0, y }, { x0 + (x1 - x0) * 0.25f, y }, { (x0 + x1) / 2, y }, { x0 + (x1 - x0) * 0.75f, y }, { x1, y } }; const float e = 0.42f * S.rest, s[5] { 0, e * 0.7f, e, e * 0.7f, 0 }; S.L.poly (w, s, 5, q.t.main, 1); }

    static void flameSpots (int a, R left, std::array<P2, 4>& c)                            // the operators, a modulator above what it bends
    {
        std::array<int, 4> row {}; for (int o = 0; o < 4; ++o) if (! (SpiritFlame::heard (a) >> o & 1)) { int d = 1; for (int q = 0; q < o; ++q) if (SpiritFlame::bends (a, q) >> o & 1) d = juce::jmax (d, row[(size_t) q] + 1); row[(size_t) o] = d; } std::array<int, 5> many {}, at {}; for (int o = 0; o < 4; ++o) ++many[(size_t) row[(size_t) o]]; for (int o = 0; o < 4; ++o) { const int q = row[(size_t) o]; c[(size_t) o] = { left.getX() + left.getWidth() * ((float) at[(size_t) q]++ + 0.5f) / (float) many[(size_t) q], left.getBottom() - 24 - 36.0f * (float) q }; }
    }
    static void lightStrings (Stage& S, const Shot& q)                                      // the string's own shape now, and the shapes of the last moments behind it: a sheaf of fine lines
    {
        const auto b = q.r.withTrimmedTop (16).reduced (26, 14); const float mid = b.getCentreY(); const auto& v = q.v; const int n = juce::jmin (96, v.na); if (! q.on || n < 2) { S.many = 0; calm (S, q, mid, b.getX(), b.getRight()); return; }
        float swing = 1.0e-4f; for (int i = 0; i < juce::jmin (n, v.nb); ++i) swing = juce::jmax (swing, v.b[(size_t) i], std::abs (v.a[(size_t) i])); const float hi = b.getHeight() * 0.5f * std::pow (juce::jmin (1.0f, swing), 0.2f) / swing; for (int i = 0; i < n; ++i) S.c[(size_t) i] = hi * v.a[(size_t) i]; if (S.news (S.c.data(), n)) S.keep (S.c.data(), n);      // kept as high as they were drawn
        for (int i = 0; i < n; ++i) { const float X = b.getX() + b.getWidth() * (float) i / (float) (n - 1), e = hi * v.b[(size_t) i]; S.p[(size_t) i] = { X, mid - e }; S.q[(size_t) i] = { X, mid + e }; } S.L.ribbon (S.p.data(), S.q.data(), n, q.t.deep, 0.05f, 0.05f, 0.06f); S.L.poly (S.p.data(), n, q.t.deep, 0.16f, 1, 0.08f); S.L.poly (S.q.data(), n, q.t.deep, 0.16f, 1, 0.08f);
        for (int k = S.many - 2; k >= 0; --k) for (int j = 3; j-- > 0;) { const float f = (float) j / 3, age = ((float) k + f) / Stage::kPast, a = (1 - age) * (1 - age); const auto &x = S.old (k), &y = S.old (k + 1); for (int i = 0; i < n; ++i) S.c[(size_t) i] = x[(size_t) i] + (y[(size_t) i] - x[(size_t) i]) * f; const auto* w = S.wave (S.c.data(), n, b, mid, 1); S.L.poly (w, S.beam (w, n, 0.05f + 0.2f * a, 0.12f), n, q.t.main.to (q.t.deep, juce::jmin (1.0f, age * 1.6f)), 1); }
        const auto* w = S.wave (v.a.data(), n, b, mid, hi); S.L.poly (w, S.beam (w, n, 0.8f, 0.05f, 0.2f), n, q.t.hot, 1.4f);
        for (int i = 0; i < v.np; ++i) { const auto& t = v.pt[(size_t) i]; const P2 c (b.getX() + b.getWidth() * t.x, mid - hi * t.y); S.L.point (c, i == 0 ? 7.0f : 5.0f, i == 0 ? q.t.hot : q.t.warm, i == 0 ? 0.5f + juce::jlimit (0.0f, 1.0f, t.s) : 0.7f); }
    }
    static void lightChoir (Stage& S, const Shot& q)                                        // the formant curve with streaks of light hanging from it, one singer each: a streak sways with that singer's pitch
    {
        if (q.own)                                                                          // each singer a light, across its pitch and down how late it comes; the afterglow draws where the pitch has been
        {
            const auto b = q.r.reduced (24, 18).withTrimmedTop (14); S.L.streak (b.getCentreX(), b.getY(), b.getBottom(), q.t.deep, 0.25f, 0.05f, 1); for (int i = 0; i < q.v.np && q.on; ++i) { const auto& s = q.v.pt[(size_t) i]; const P2 c (b.getCentreX() + b.getWidth() * 0.5f * juce::jlimit (-1.0f, 1.0f, s.x / 60), b.getY() + b.getHeight() * juce::jlimit (0.0f, 1.0f, s.y / 150)); const float a = juce::jlimit (0.0f, 1.0f, s.s); if (a <= 0.001f) continue; const Lux u = q.t.main.to (s.x > 0 ? q.t.warm : q.t.deep, juce::jmin (1.0f, std::abs (s.x) / 40)); S.L.line ({ b.getCentreX(), c.y }, c, u, 0.03f, 0.35f * a); S.L.streak (c.x, c.y, c.y + 34 * a, u, 0.8f * a, 0, 1.4f); S.L.point (c, 4 + 7 * a, u, 0.6f * a); S.L.point (c, 2 + a, q.t.hot, 1.1f * a); } return;
        }
        const auto box = q.r.withTrimmedRight (150), b = box.withTrimmedBottom (16).withTrimmedTop (22); const auto& v = q.v; const int n = juce::jmin (128, v.na); S.ease (S.a, q.on ? v.a.data() : nullptr, 128, 0.5f, 0.18f); S.ease (S.b, q.on ? v.b.data() : nullptr, 64, 0.6f, 0.2f); juce::ignoreUnused (n);
        const float H = b.getHeight(), W = b.getWidth(), floor = b.getBottom(); if (S.loud < 0.002f && ! q.on) { calm (S, q, floor - 6, b.getX(), b.getRight()); return; }
        const auto* w = S.wave (S.a.data(), 128, b, floor, H); S.L.drape (w, 128, floor, q.t.deep, 0.08f, 0.04f); const int m = 190; auto at = [&S] (float u) { const float f = juce::jlimit (0.0f, 126.99f, u * 127); const int i = (int) f; return S.a[(size_t) i] + (S.a[(size_t) i + 1] - S.a[(size_t) i]) * (f - (float) i); };
        for (int i = 0; i < m; ++i) { const float h1 = hash (i), h2 = hash (i + 777); const int k = v.np > 0 ? i % v.np : 0; const auto& s = v.pt[(size_t) k]; const float x = ((float) i + h1) / (float) m + (q.on ? s.x : 0.0f) * 0.0003f, y = at (x), lv = q.on && v.np > 0 ? juce::jlimit (0.0f, 1.0f, s.s) : 0.4f; if (x <= 0.005f || x >= 0.995f || y < 0.02f) continue; const float X = b.getX() + W * x, top = floor - y * H, len = (0.25f + 0.75f * h2 * h2) * y * H; S.L.streak (X, top, top + len, h2 > 0.7f ? q.t.warm : q.t.main, (0.05f + 0.75f * y * y * y) * (0.3f + 0.7f * lv), 0, h1 > 0.8f ? 2.0f : 1.0f); }
        S.L.poly (w, 128, q.t.main, 0.35f, 2.4f, 0.05f); S.L.poly (w, 128, q.t.hot, 0.55f, 1.1f, 0.08f);
        const R c (box.getRight() + 10, q.r.getY() + 26, 130, q.r.getHeight() - 36); int many = 16; for (int i = 0; i < 64; ++i) if (S.b[(size_t) i] > 0.02f) many = juce::jmax (many, i + 1); for (int i = 0; i < many; ++i) { const float a = S.b[(size_t) i], X = c.getX() + c.getWidth() * ((float) i + 0.5f) / (float) many; if (a < 0.01f) continue; S.L.streak (X, c.getBottom() - a * c.getHeight(), c.getBottom(), q.t.main, 0.2f + 0.7f * a, 0.03f, 1.4f); S.L.point ({ X, c.getBottom() - a * c.getHeight() }, 2.6f, q.t.hot, 0.3f + a); }
    }
    struct Sky                                                                              // what stands in front hides what lies behind: the highest light so far in each column, from the front row back
    {
        float x0, w; std::array<float, 192> y; explicit Sky (R r) : x0 (r.getX()), w (r.getWidth() / 192) { y.fill (1.0e6f); }
        bool open (P2 p) const { const int i = (int) ((p.x - x0) / w); return i < 0 || i > 191 || p.y < y[(size_t) i] + 0.6f; }
        void raise (P2 a, P2 b) { if (a.x > b.x) std::swap (a, b); const int i0 = juce::jmax (0, (int) ((a.x - x0) / w)), i1 = juce::jmin (191, (int) ((b.x - x0) / w)); const float dx = juce::jmax (0.01f, b.x - a.x); for (int i = i0; i <= i1; ++i) { const float t = juce::jlimit (0.0f, 1.0f, (x0 + w * ((float) i + 0.5f) - a.x) / dx); y[(size_t) i] = juce::jmin (y[(size_t) i], a.y + (b.y - a.y) * t); } }
    };
    static void lightIdol (Stage& S, const Shot& q)                                         // four cycles closed into a crown, seen from a little above: it turns and folds only as far as the oscillators drift against each other; the last moments sink away beneath it
    {
        const auto b = q.r.withTrimmedTop (22).reduced (10, 8); const float W = b.getWidth(), H = b.getHeight(), cx = b.getCentreX(), cy = b.getY() + H * 0.50f, rx = W * 0.40f, ry = juce::jmin (H * 0.17f, rx * 0.3f); const auto& v = q.v; const int n = juce::jmin (256, v.na); if (! q.on || n < 32) { S.many = 0; calm (S, q, cy, b.getX(), b.getRight()); return; }
        std::array<float, 256> y, z; const bool two = q.own && v.nb == v.na; const int fold = n / 12; for (int i = 0; i < n; ++i) { const float f = i < n - fold ? 0.0f : (float) (i - n + fold) / (float) fold; y[(size_t) i] = v.a[(size_t) i] * (1 - f) + v.a[0] * f; z[(size_t) i] = two ? v.b[(size_t) i] * (1 - f) + v.b[0] * f : 0; } S.keep (y.data(), n);      // the end is led back into the beginning
        float top = 0.1f; for (int i = 0; i < n; ++i) top = juce::jmax (top, std::abs (y[(size_t) i])); auto& hold = S.a[0]; hold = juce::jmax (top, hold * 0.96f); const float hi = H * 0.27f * std::pow (juce::jmin (1.0f, hold), -0.6f);
        static const auto turn = [] { std::array<P2, 257> t; for (int i = 0; i < 257; ++i) { const float a = 0.55f + 6.2831853f * (float) i / 256; t[(size_t) i] = { std::sin (a), std::cos (a) }; } return t; }(); auto round = [&] (const float* w, float size, float down, float tall) { for (int i = 0; i <= n; ++i) { const P2 t = turn[(size_t) (i * 256 / n)]; S.p[(size_t) juce::jmin (i, 255)] = { cx + rx * size * t.x, cy + down + ry * size * t.y - hi * tall * w[i % n] }; } }; const int m = juce::jmin (256, n + 1);
        auto lit_ = [&] (float s) { for (int i = 0; i < m; ++i) S.s[(size_t) i] = s * (0.42f + 0.58f * (0.5f + 0.5f * turn[(size_t) juce::jmin (256, i * 256 / n)].y)); return S.s.data(); };      // the near side is brighter
        for (int k = juce::jmin (S.many - 1, 17); k > 0; --k) { const float age = (float) k / 18; round (S.old (k).data(), 1 - 0.55f * age * age, H * 0.36f * age, 1 - 0.75f * age); S.L.poly (S.p.data(), lit_ (0.42f * (1 - age) * (1 - 0.6f * age)), m, q.t.main.to (q.t.deep, juce::jmin (1.0f, 1.3f * age)), 1); }
        if (two) { round (z.data(), 0.62f, 0, 0.8f); S.L.poly (S.p.data(), lit_ (0.9f), m, q.t.warm, 1.4f); }
        round (y.data(), 1, 0, 1); for (int i = 0; i < m; i += 2) { const P2 t = turn[(size_t) juce::jmin (256, i * 256 / n)], p = S.p[(size_t) i]; const float base = cy + ry * t.y, e = 0.5f + 0.5f * t.y; S.L.streak (p.x, p.y, base, y[(size_t) (i % n)] >= 0 ? q.t.main : q.t.deep, 0.10f + 0.34f * e, 0.02f, 1.6f); }      // the light hangs from the wave to the ring it rides on
        for (int i = 0; i < m; ++i) { const P2 t = turn[(size_t) juce::jmin (256, i * 256 / n)]; S.q[(size_t) i] = { cx + rx * t.x, cy + ry * t.y }; } S.L.poly (S.q.data(), lit_ (0.22f), m, q.t.main, 1); S.L.poly (S.p.data(), lit_ (0.38f), m, q.t.main, 2.4f); S.L.poly (S.p.data(), lit_ (0.85f), m, q.t.hot, 1.2f);
    }
    static void lightRelic (Stage& S, const Shot& q)                                        // the partials as mountains of light, and the last second of them as veils going back
    {
        const R r = q.r; const auto& v = q.v; const float W = r.getWidth(), H = r.getHeight(), bottom = r.getBottom(); auto place = [] (float ratio) { return std::log2 (juce::jmax (0.5f, ratio) / 0.5f) / 8.0f; };      // half to 128 times the note
        if (q.own) { for (int i = 0; i < v.na && q.on; ++i) { const float a = v.a[(size_t) i]; if (a < 0.01f) continue; const float X = r.getX() + 8 + (W - 16) * place (v.b[(size_t) i]), y = bottom - 16 - a * (H - 30); S.L.streak (X, y, bottom - 16, q.t.main.to (q.t.warm, hash (i)), 0.25f + 0.75f * a, 0.04f, 1.5f); S.L.point ({ X, y }, 2 + 2 * a, q.t.hot, 0.3f + 1.2f * a); } if (! q.on) calm (S, q, bottom - 17, r.getX() + 8, r.getRight() - 8); return; }
        static constexpr int N = 160; S.c.fill (0); if (q.on) for (int i = 0; i < v.na; ++i) { const float a = v.a[(size_t) i]; if (a < 0.01f) continue; const float x = place (v.b[(size_t) i]) * (N - 1); const int m = (int) x; for (int j = juce::jmax (0, m - 5); j <= juce::jmin (N - 1, m + 6); ++j) { const float d = ((float) j - x) / 1.9f, y = a / (1 + d * d * d * d * 0.5f + d * d * 0.5f); auto& c = S.c[(size_t) j]; c = juce::jmax (c, y); } }
        S.ease (S.a, S.c.data(), N, 0.6f, 0.22f); if (S.loud > 0 || S.many > 0) { if (++S.turn & 1) S.keep (S.a.data(), N); if (S.loud <= 0 && S.a[0] == 0) { float top = 0; for (int i = 0; i < N; ++i) top = juce::jmax (top, S.a[(size_t) i]); if (top <= 0.001f && S.many > 0) { S.many = 0; } } } if (S.loud <= 0) { calm (S, q, bottom - 14, r.getX() + 14, r.getRight() - 14); if (! q.on && S.many == 0) return; }
        const Floor fl { r.withTrimmedBottom (4), 0.24f, 2.6f, 0.97f, 0.01f }; const float hh = H * 0.66f; auto lay = [&] (const std::array<float, 256>& y, float d) { for (int i = 0; i < N; ++i) S.p[(size_t) i] = fl.at ((float) i / (N - 1), d, 18 + hh * y[(size_t) i]); }; S.L.haze (fl.at (0.5f, 1, 14), W * 0.36f, 20, q.t.main, 0.02f + 0.07f * S.loud);
        for (int k = S.many - 1; k >= 0; --k) { const float d = (float) k / Stage::kPast, a = (1 - d) * (1 - d); const auto& y = S.old (k); lay (y, d); const float foot = fl.at (0, d, 18).y; if (k == 0) S.L.drape (S.p.data(), N, foot, q.t.main, 0.30f, 0.04f); else if (k & 1) S.L.drape (S.p.data(), N, foot, q.t.deep, 0.04f + 0.08f * a, 0.06f); S.beam (S.p.data(), N, k == 0 ? 0.95f : 0.12f + 0.32f * a, 0.10f, 0.12f); for (int i = 0; i < N; ++i) S.s[(size_t) i] *= 0.2f + 0.8f * juce::jmin (1.0f, 4 * y[(size_t) i]); S.L.poly (S.p.data(), S.s.data(), N, k == 0 ? q.t.hot : k < 4 ? q.t.warm : q.t.main, k == 0 ? 1.4f : 1.0f); }      // now in front, time goes to the horizon
        for (int i = 0; i < v.na && q.on; ++i) { const float a = v.a[(size_t) i]; if (a < 0.12f) continue; S.L.point (fl.at (place (v.b[(size_t) i]), 0, 18 + hh * a), 2.4f, q.t.hot, a * 1.3f); }
    }
    static void lightCodex (Stage& S, const Shot& q)                                        // the table as one ribbon of frames going back; the frame that sounds burns. Beside it the cycle, and the light between it and the cycle before the warp
    {
        const R r = q.r; Host& h = q.h; const auto& v = q.v; const float W = r.getWidth(), H = r.getHeight(), bottom = r.getBottom(); const auto box = r.withWidth (W * 0.635f), cyc = q.own ? r : r.withTrimmedLeft (W * 0.65f);
        if (! q.own)
        {
            static std::array<float, 40 * 64> pic; static int have = -1; const int t = h.geti (layerS (q.l, sOpt)); const std::shared_ptr<LayerData> none; if (t < SpiritCodex::kTables) { if (have != t) { bool ok = true; for (int f = 0; f < 40 && ok; ++f) ok = SpiritCodex::picture (none.get(), t, 127.0f * (float) f / 39, pic.data() + f * 64, 64); have = ok ? t : -1; float top = 1.0e-4f; for (float x : pic) top = juce::jmax (top, std::abs (x)); for (float& x : pic) x /= top; } } else have = -1;
            const float at = q.on ? v.pos : warp (q.d (0), 0, 127, 0), now = 39 * juce::jlimit (0.0f, 1.0f, at / 127), dn = 0.17f + 0.34f * now / 39, high = H * 0.92f; const Floor fl { box, 0.38f, 2.7f, 1.05f, 0.20f };
            if (have >= 0)                                                                 // a landscape of dots, each row a frame of the table. The frame that sounds is the lit ridge; moving through the table is a flight over it
            {
                static std::array<float, 40 * 64> soft; static int softOf = -1; if (softOf != have) { softOf = have; soft = pic; for (int pass = 0; pass < 2; ++pass) { auto was = soft; for (int f = 0; f < 40; ++f) for (int i = 0; i < 64; ++i) { auto w = [&] (int y, int x) { return was[(size_t) (juce::jlimit (0, 39, y) * 64 + (x & 63))]; }; soft[(size_t) (f * 64 + i)] = 0.28f * w (f, i) + 0.2f * (w (f, i - 1) + w (f, i + 1)) + 0.08f * (w (f, i - 2) + w (f, i + 2)) + 0.08f * (w (f - 1, i) + w (f + 1, i)); } } }      // rounded a little, so that a step of the wave is a slope and not a wall
                auto z = [&] (float f, int i) { f = juce::jlimit (0.0f, 38.999f, f); const int f0 = (int) f; const float a = soft[(size_t) (f0 * 64 + (i & 63))]; return a + (soft[(size_t) (f0 * 64 + 64 + (i & 63))] - a) * (f - (float) f0); };
                const P2 hz = fl.at (0.5f, 1.5f, 0); S.L.haze ({ hz.x, hz.y - 6 }, box.getWidth() * 0.60f, H * 0.085f, q.t.main, 0.14f + 0.20f * S.loud); S.L.haze ({ hz.x, hz.y - 3 }, box.getWidth() * 0.34f, H * 0.03f, q.t.hot, 0.06f + 0.16f * S.loud);
                Sky sky (box); const float lo = box.getX() + 1, hi_ = box.getRight() - 1; const float k0 = std::ceil (2 * (now - dn / 1.15f * 39)) * 0.5f;
                auto spot = [&] (float u, float d, float y, float rise) { const float lat = u - 0.5f, close = juce::jlimit (0.0f, 1.0f, d / juce::jmax (0.05f, juce::jmin (0.3f, dn))); return fl.at (u, d, 5 + high * (0.25f + 0.75f * close * close * (3 - 2 * close)) * rise * std::exp (-1.3f * lat * lat) * (0.42f + 0.42f * y)); };
                auto ridge = [&] { int n = 0; for (int i = -96; i < 160 && n < 256; ++i) { const float y = z (now, i); const P2 p = spot (((float) i + 0.5f) / 64, dn, y, 1); if (p.x > lo && p.x < hi_) S.p[(size_t) n++] = p; } return n; };
                bool passed = false; for (float k = k0; ; k += k < now + 5 ? 0.5f : 1.0f)
                {
                    const float d = dn + (k - now) / 39 * 1.15f; if (d > 1.5f) break; if (d < 0) continue; if (! passed && k >= now) { passed = true; const int n = ridge(); for (int i = 1; i < n; ++i) sky.raise (S.p[(size_t) i - 1], S.p[(size_t) i]); }
                    const float out = std::abs (k - juce::jlimit (0.0f, 39.0f, k)) / 39, rise = std::exp (-4 * out), far = juce::jlimit (0.0f, 1.0f, (d - dn) / 1.1f), dim = fl.fade (d) * (1 - 0.72f * far) * (0.25f + 0.75f * rise) * (0.55f + 0.45f * S.loud), size = fl.size (d, 2.9f), slide = (d - dn) * 0.42f; const float width = fl.at (1, d, 0).x - fl.at (0, d, 0).x; const int m = juce::jmin (150, (int) (0.5f * box.getWidth() / juce::jmax (1.0f, width) * 64 + 30)), step = 2; P2 last; bool some = false; const Lux tone = q.t.main.to (q.t.deep, far);
                    for (int x = 2 * ((32 - m) / 2); x < 32 + m; x += step)
                    {
                        const float y = z (k, x); const P2 p = spot (((float) x + 0.5f) / 64 + slide, d, y, rise); if (p.x < lo || p.x > hi_) { some = false; continue; } const bool open = sky.open (p); if (some) sky.raise (last, p); last = p; some = true; if (! open) continue;
                        const float crest = 0.5f + 0.5f * y, lean = (z (k, x + 2) - z (k, x - 2)) * 1.1f + (z (k - 1, x) - z (k + 1, x)) * 2.0f, lum = juce::jlimit (0.03f, 1.0f, 0.10f + 0.62f * crest * crest * crest + 0.55f * lean); S.L.point (p, size, lum > 0.75f ? tone.to (q.t.hot, 0.35f) : tone, dim * 1.25f * lum);      // lit from behind on the left
                    }
                }
                const int n = ridge(); if (n > 2) { for (int i = 0; i < n; ++i) S.s[(size_t) i] = (0.35f + 0.75f * S.loud) * juce::jmin (1.0f, 0.15f + 5 * (float) juce::jmin (i, n - 1 - i) / (float) n); for (int i = 0; i < n; ++i) S.s[(size_t) i] *= 0.7f; S.L.poly (S.p.data(), S.s.data(), n, q.t.main, 2.4f); S.L.poly (S.p.data(), S.s.data(), n, q.t.hot, 1.2f); }
            }
        }
        const auto c = cyc.withTrimmedTop (18).reduced (12, 16); const float mid = c.getCentreY(), hi = juce::jmin (c.getHeight() * 0.46f, q.own ? 400.0f : c.getWidth() * 0.42f); if (! q.on || v.na < 2) { calm (S, q, mid, c.getX(), c.getRight()); return; } const int n = juce::jmin (256, v.na);
        if (S.news (v.a.data(), n)) S.keep (v.a.data(), n); for (int k = juce::jmin (S.many - 1, 9); k > 0; --k) { const auto* w = S.wave (S.old (k).data(), n, c, mid, hi); S.L.poly (w, S.beam (w, n, 0.22f * (1 - (float) k / 10), 0.12f), n, q.t.deep, 1); }
        std::array<P2, 256> z; const bool two = v.nb == v.na; for (int i = 0; i < n; ++i) z[(size_t) i] = { c.getX() + c.getWidth() * (float) i / (float) (n - 1), mid - (two ? hi * v.b[(size_t) i] : 0) }; const auto* w = S.wave (v.a.data(), n, c, mid, hi); S.L.ribbon (w, z.data(), n, q.t.main, 0.30f, 0.05f, 0.08f); if (two) S.L.poly (z.data(), n, q.t.warm, 0.4f, 1, 0.1f); const auto* s = S.beam (w, n, 1, 0.08f, 0.25f); S.L.poly (w, s, n, q.t.main * 0.7f, 2.8f); S.L.poly (w, s, n, q.t.hot * 1.2f, 1.2f);
    }
    static const std::array<float, 280>* outline (const std::shared_ptr<const Recording>& snd)      // of a sound, to its own peak; worked out once for each sound
    {
        static std::weak_ptr<const Recording> had; static std::array<float, 280> peak {}; if (snd == nullptr || snd->L.empty()) return nullptr; if (had.lock() == snd) return &peak; had = snd; const size_t len = snd->L.size(); float top = 1.0e-6f;
        for (size_t i = 0; i < peak.size(); ++i) { const size_t from = i * len / peak.size(), to = juce::jmax (from + 1, (i + 1) * len / peak.size()), hop = juce::jmax ((size_t) 1, (to - from) / 256); float m = 0; for (size_t q = from; q < to && q < len; q += hop) m = juce::jmax (m, std::abs (snd->L[q])); peak[i] = m; top = juce::jmax (top, m); } for (auto& m : peak) m /= top; return &peak;
    }
    // the sound as a tilted slab of dust: along it the recording, into it left to right, up the pitch
    struct Slab { R r; P2 at (float u, float z, float up) const { return { r.getX() + 34 + u * (r.getWidth() - 130) + z * 62, r.getY() + (0.49f - z * 0.245f) * r.getHeight() + u * 8 - up }; } };
    static void dustVolume (Stage& S, const Shot& q)                                        // pale where nothing plays; the grains that sound take the layer's colour and pour out of it in one stream, towards the place the scan reads
    {
        const Slab b { q.r }; const auto& v = q.v; const auto* pk = outline (q.h.p.sound (q.l)); const float dt = S.L.dt(), pos = juce::jlimit (0.0f, 1.0f, q.on ? v.pos : q.d (0)), foot = q.r.getBottom() - 18; const int n = q.on ? juce::jmin (64, v.np) : 0; std::array<P2, 64> g {}; std::array<float, 64> s {};
        for (int i = 0; i < n; ++i) { const auto& p = v.pt[(size_t) i]; s[(size_t) i] = juce::jlimit (0.0f, 1.0f, p.s); g[(size_t) i] = b.at (p.x, 0.5f - 0.5f * p.y, 8 + juce::jlimit (-24.0f, 24.0f, p.t) * 1.1f); }
        const int many = S.L.scale() > 1.2f ? 2000 : 1500; for (int i = 0; i < many; ++i)
        {
            const float u = ((float) i + hash (i)) / (float) many, z = hash (i + 5000), a = pk ? std::sqrt ((*pk)[(size_t) juce::jlimit (0, 279, (int) (u * 280))]) : 0.6f, h1 = hash (i + 9000); if (hash (i + 3000) > 0.25f + a) continue; const P2 p = b.at (u, z, (2 * h1 - 1) * (2 + 30 * a) + 6); float near = 0; for (int k = 0; k < n; ++k) { const float dx = (p.x - g[(size_t) k].x) / 15, dy = (p.y - g[(size_t) k].y) / 13, d = dx * dx + dy * dy; if (d < 5) near += s[(size_t) k] * std::exp (-d); }
            near = juce::jmin (1.0f, near); S.L.point (p, 1.35f - 0.5f * z + 0.5f * near, near > 0.12f ? q.t.main : q.t.pale, (0.25f + 0.95f * a) * (0.35f + 0.65f * hash (i + 700)) * (1 - 0.35f * z) + 1.1f * near);
        }
        const P2 top = b.at (pos, 0.5f, 0); S.L.streak (top.x, top.y - 40, foot, q.t.main, 0.02f, 0.22f + 0.2f * S.loud, 1);
        for (int i = 0; i < n; ++i) { const float a = s[(size_t) i]; const P2 c = g[(size_t) i]; S.L.point (c, 2.5f + 5 * a, q.t.main, 0.7f * a); S.L.point (c, 1.3f + 1.6f * a, q.t.hot, 1.4f * a); if (S.dust.rnd() < 0.9f * a) for (int j = 0; j < (a > 0.5f ? 2 : 1); ++j) S.dust.add (c.x + 5 * (S.dust.rnd() - 0.5f), c.y, 18 * (S.dust.rnd() - 0.5f), 10 + 30 * S.dust.rnd(), 1.5f, 0.6f + 0.9f * S.dust.rnd() * S.dust.rnd()); }
        S.dust.step (dt, [&] (Motes::M& m) { m.vy += 95 * dt; m.vx += ((top.x + 9 * (m.size - 1) - m.x) * 5.0f - m.vx * 2.4f) * dt; m.x += m.vx * dt; m.y += m.vy * dt; if (m.y > foot) { m.life = 0; return; } S.L.point ({ m.x, m.y }, 0.6f + m.size, q.t.main, 1.0f * juce::jmin (1.0f, 3 * m.life)); }); if (S.loud > 0) S.L.haze ({ top.x, foot }, 60, 12, q.t.main, 0.10f * S.loud);
    }
    static void lightDust (Stage& S, const Shot& q)                                         // every grain is a spark where it reads the sound; when it starts it throws up dust, which falls back to the line
    {
        if (! q.own) { dustVolume (S, q); return; } const R r = q.r; const auto& v = q.v; const float W = r.getWidth() - 12, H = r.getHeight(), mid = r.getCentreY(), x0 = r.getX() + 6, reach = H * 0.5f - 12;
        if (const auto* pk = outline (q.h.p.sound (q.l))) for (int i = 0; i < 280; ++i) { const float a = (*pk)[(size_t) i], X = x0 + W * ((float) i + 0.5f) / 280; S.L.streak (X, mid, mid - a * reach * 0.6f, q.t.deep, 0.13f, 0.02f, 1); S.L.streak (X, mid, mid + a * reach * 0.6f, q.t.deep, 0.13f, 0.02f, 1); }
        const float pos = q.on ? v.pos : q.d (0); S.L.streak (x0 + W * pos, r.getY(), mid, q.t.main, 0.05f, 0.5f, 1.2f); S.L.streak (x0 + W * pos, mid, r.getBottom(), q.t.main, 0.5f, 0.05f, 1.2f); const float dt = S.L.dt(); std::array<float, 64> now {}; int n = 0;
        if (q.on) for (int i = 0; i < juce::jmin (64, v.np); ++i)
        {
            const auto& p = v.pt[(size_t) i]; const float s = juce::jlimit (0.0f, 1.0f, p.s), off = q.own ? -juce::jlimit (-1.0f, 1.0f, p.t / 24) : p.y, y = mid + off * reach, X = x0 + W * p.x, id = p.y * 13.7f + p.t + 100; now[(size_t) n++] = id; bool known = false; for (float o : S.was) known = known || o == id; const Lux c = q.t.main.to (p.t > 0 ? q.t.warm : q.t.deep, juce::jmin (1.0f, std::abs (p.t) / 12));
            if (! known) for (int j = 0; j < 4; ++j) { const float up = (j & 1) ? 1.0f : -1.0f; S.dust.add (X + 6 * (S.dust.rnd() - 0.5f), mid, 46 * (S.dust.rnd() - 0.5f), up * (30 + 200 * reachOf (S.dust.rnd()) * (0.35f + 0.65f * S.loud)), 1.6f, 0.7f + 1.1f * S.dust.rnd()); }
            S.L.streak (X, mid, y, c, 0.04f, 0.4f * s, 1); S.L.point ({ X, y }, 3 + 7 * s, c, 0.9f * s); S.L.point ({ X, y }, 1.4f + 2.4f * s, q.t.hot, 1.7f * s);
        }
        S.was = now; S.dots.step (dt, [&] (const Dots::D& z) { float y = 0; if (q.on) for (int i = 0; i < juce::jmin (64, v.np); ++i) { const auto& p = v.pt[(size_t) i]; const float dx = (z.u - p.x) * W / 26; if (dx * dx < 9) y += juce::jlimit (0.0f, 1.0f, p.s) * std::exp (-dx * dx) * (q.own ? -juce::jlimit (-1.0f, 1.0f, p.t / 24) : p.y + (z.size > 0.75f ? 0.25f : -0.25f)); } return juce::jlimit (-1.0f, 1.0f, y * 1.3f); },
            [&] (const Dots::D& z) { const float a = std::abs (z.y); S.L.point ({ x0 + W * z.u, mid + z.y * z.reach * reach }, 0.7f + (0.7f + 1.6f * a) * z.size * z.taper, q.t.main.to (q.t.hot, a), (0.25f + 0.9f * a) * (0.3f + 0.7f * z.taper)); });
        S.dust.step (dt, [&] (Motes::M& m) { const bool below = m.y > mid || (m.y == mid && m.vy > 0); m.vy += (below ? -260.0f : 260.0f) * dt; const float was = m.y; m.x += m.vx * dt; m.y += m.vy * dt; if ((was - mid) * (m.y - mid) < 0) { m.life = 0; return; } const float a = juce::jmin (1.0f, m.life * 2.4f); S.L.point ({ m.x, m.y }, 1.0f + m.size, m.size > 1.4f ? q.t.hot : q.t.main, 0.9f * a); });
    }
    static void shards (Stage& S, const Shot& q, float fall, float floor) { const float dt = S.L.dt(); S.dust.step (dt, [&] (Motes::M& m) { m.vy += fall * dt; m.x += m.vx * dt; m.y += m.vy * dt; if (m.y > floor) { m.life = 0; return; } const float a = m.life * m.life; S.L.line ({ m.x, m.y }, { m.x - m.vx * 0.045f * m.size, m.y - m.vy * 0.045f * m.size }, q.t.hot, 1.2f * a, 0, 1.1f); }); }
    static std::array<juce::Path, 1> bodyOf (int b, R r) { const float W = r.getWidth(), H = r.getHeight(); const R q = R (W * 0.42f, H * 0.72f).withCentre (r.getCentre()); juce::Path p; if (b == 0) p.addRectangle (q.withSizeKeepingCentre (W * 0.8f, 22)); else if (b == 1) p.addRectangle (q); else if (b == 2) p.addEllipse (R (H * 0.8f, H * 0.8f).withCentre (r.getCentre())); else { const float cx = r.getCentreX(), t = r.getY() + 16, f = r.getBottom() - 14; p.startNewSubPath (cx - 72, f); p.quadraticTo (cx - 40, f - 30, cx - 36, t + 40); p.quadraticTo (cx - 30, t, cx, t); p.quadraticTo (cx + 30, t, cx + 36, t + 40); p.quadraticTo (cx + 40, f - 30, cx + 72, f); p.closeSubPath(); } return { p }; }
    static P2 bodySpot (const Shot& s, int b, int m, R bd) { const R r = s.r; const float at = s.d (6 + m); double x, y; SpiritIron::platePoint (at, m == 1, x, y); P2 c (bd.getX() + bd.getWidth() * (float) x, bd.getY() + bd.getHeight() * (float) y); if (b == 0) c.y = r.getCentreY(); if (b >= 2) c = { r.getCentreX() + (b == 2 ? bd.getWidth() * 0.46f * at * (m ? -1.0f : 1.0f) : (m ? -1.0f : 1.0f) * (36 + 30 * (1 - at))), b == 2 ? r.getCentreY() : bd.getBottom() - 12 - at * (bd.getHeight() - 30) }; return c; }
    static void outlineLight (Stage& S, const juce::Path& p, Lux c, float s, float w) { juce::PathFlatteningIterator i (p, {}, 0.3f); while (i.next()) S.L.line ({ i.x1, i.y1 }, { i.x2, i.y2 }, c, s, s, w); }
    static void lightIron (Stage& S, const Shot& q)                                         // each mode a rod of light at its pitch: it flares when struck, throws shards, and sinks as it rings out
    {
        const R r = q.r; const auto& v = q.v; const float W = r.getWidth(), H = r.getHeight(), base = r.getBottom() - 18;
        if (q.own)
        {
            const int b = q.h.geti (layerS (q.l, sOpt)); const auto p = bodyOf (b, r)[0]; const auto bd = p.getBounds(); const P2 hit = bodySpot (q, b, 0, bd), mic = bodySpot (q, b, 1, bd); outlineLight (S, p, q.t.main, 0.4f + 0.6f * S.loud, 1.4f); for (int k = 1; k <= 5; ++k) { const auto m = bd.getCentre(); const float f = 1 - 0.13f * (float) k; outlineLight (S, [&] { auto z = p; z.applyTransform (juce::AffineTransform::scale (f, f, m.x + (hit.x - m.x) * 0.8f, m.y + (hit.y - m.y) * 0.8f)); return z; }(), q.t.deep, (0.06f + 0.5f * S.loud) * (k < v.np && q.on ? 0.3f + v.a[(size_t) k] : 0.4f), 1); }
            S.L.point (hit, 14, q.t.main, 0.2f + 0.4f * S.loud); S.L.point (mic, 12, q.t.warm, 0.3f + 0.3f * S.loud); return;
        }
        S.L.line ({ r.getX() + 8, base }, { r.getCentreX(), base }, q.t.deep, 0, 0.25f); S.L.line ({ r.getCentreX(), base }, { r.getRight() - 8, base }, q.t.deep, 0.25f, 0);
        for (int i = 0; i < 64; ++i)
        {
            const bool live = q.on && i < v.np && v.pt[(size_t) i].x > 20; const float to = live ? v.a[(size_t) i] : 0; auto& a = S.a[(size_t) i]; const float jump = to - S.was[(size_t) i]; S.was[(size_t) i] = to; a = to > a ? a + (to - a) * 0.8f : a + (to - a) * 0.13f; if (a < 0.004f || i >= v.np) { a = 0; continue; }
            const float X = r.getX() + 8 + (W - 16) * juce::jlimit (0.0f, 1.0f, hzX (v.pt[(size_t) i].x, 40, 16000)), y = base - a * (H - 40), left = base - v.b[(size_t) i] * (H - 40); auto& fl = S.b[(size_t) i]; fl *= 0.86f; if (jump > 0.10f) { fl = 1; const int m = 2 + (int) (jump * 5); for (int j = 0; j < m; ++j) { const float an = (S.dust.rnd() - 0.5f) * 2.6f, sp = 60 + 260 * reachOf (S.dust.rnd()); S.dust.add (X, y, sp * std::sin (an), -sp * std::cos (an), 0.45f + 0.5f * S.dust.rnd(), 0.6f + 0.8f * S.dust.rnd()); } }
            S.L.streak (X, left, base, q.t.deep, 0.10f, 0.02f, 5); S.L.streak (X, y, base, q.t.main, 0.35f + 0.9f * a + fl, 0.10f + 0.12f * a, 1.6f); S.L.streak (X, y, y + (base - y) * 0.4f, q.t.hot, 0.5f * a + fl, 0, 1.2f); S.L.point ({ X, y }, 2.6f + 2 * a + 8 * fl, q.t.main, 0.6f + fl); S.L.point ({ X, y }, 2.0f + a, q.t.hot, 0.6f + 1.4f * a + fl);
        }
        shards (S, q, 330, base);
    }
    static R boreBox (R r) { r = r.withTrimmedTop (16); return r.reduced (30, 10).withTrimmedRight (r.getWidth() * 0.17f); }      // the pipe; the room at its right is for the sound that leaves it
    static float boreSize (R r) { return juce::jlimit (1.0f, 1.62f, r.getHeight() / 165); }
    static float boreAt (const Shot& q, float x) { return boreSize (q.r) * (9 + q.d (3) * 16 * x + warp (q.d (4), 10, 300, 80) / 300 * 40 * std::pow (x, 9.0f)); }
    static void lightBreath (Stage& S, const Shot& q)                                       // vapour in the pipe: lit by the pressure where it stands, drawn into streams by the wave, leaving at the bell
    {
        const auto b = boreBox (q.r); const float mid = b.getCentreY(), W = b.getWidth(); const auto& v = q.v; const int n = juce::jmin (96, v.na); std::array<float, 96> mag {}; if (q.on && n > 1) for (int i = 0; i < n; ++i) mag[(size_t) i] = juce::jmin (1.0f, std::abs (v.a[(size_t) i])); S.ease (S.a, mag.data(), 96, 0.6f, 0.2f); if (q.on && n > 1) for (int i = 0; i < n; ++i) mag[(size_t) i] = juce::jmin (1.0f, std::abs (v.b[(size_t) i])); S.ease (S.b, mag.data(), 96, 0.45f, 0.14f);
        S.ease (S.c, q.on && n > 1 ? v.a.data() : nullptr, 96, 0.5f, 0.5f); auto at = [] (const std::array<float, 256>& y, float u) { const float f = juce::jlimit (0.0f, 94.99f, u * 95); const int i = (int) f; return y[(size_t) i] + (y[(size_t) i + 1] - y[(size_t) i]) * (f - (float) i); };
        const int cells = 190; for (int i = 0; i < cells; ++i) { const float u = ((float) i + 0.5f) / (float) cells, a = at (S.a, u), z = at (S.c, u), X = b.getX() + W * u, h = boreAt (q, u) - 1; if (a < 0.004f) continue; const Lux c = z >= 0 ? q.t.main : q.t.deep; const float s = 0.10f * a + 0.55f * z * z / (0.25f + std::abs (z)), near = 0.75f + 0.5f * hash (i); S.L.streak (X, mid, mid - h, c, s * near, 0.03f * a, W / (float) cells); S.L.streak (X, mid, mid + h, c, s * near, 0.03f * a, W / (float) cells); }
        if (q.on) for (int i = 0; i < 34; ++i)                                                 // the pipe as hoops: each burns with the pressure where it stands, so the nodes stay dark
        {
            const float u = ((float) i + 0.5f) / 34, z = at (S.c, u), a = at (S.a, u), h = boreAt (q, u) - 1.5f, wd = h * 0.26f, X = b.getX() + W * u; P2 e[25]; float s[25]; for (int j = 0; j < 25; ++j) { const float an = 6.2831853f * (float) j / 24; e[j] = { X + wd * std::cos (an), mid + h * std::sin (an) }; s[j] = (0.05f + 0.85f * a * (0.45f + 0.55f * std::abs (z))) * (0.62f + 0.38f * std::cos (an)); } S.L.poly (e, s, 25, z >= 0 ? q.t.main.to (q.t.hot, 0.35f * a) : q.t.deep.to (q.t.main, 0.35f), 1.2f);
        }
        if (q.on && S.many > 1)                                                              // what the bell sends out: the pressure at its mouth in the last moments, each a front that has gone on since
        {
            const float rim0 = boreAt (q, 1), room = q.r.getRight() - b.getRight() - 6; float loudest = 0.1f; for (int k = 0; k < S.many; ++k) loudest = juce::jmax (loudest, std::abs (S.old (k)[90])); for (int k = 0; k < juce::jmin (S.many, 20); ++k) { const float f = ((float) k + 0.3f) / 20, pr = S.old (k)[90] / loudest, go = room * std::pow (f, 0.85f); P2 e[21]; float s[21]; for (int j = 0; j < 21; ++j) { const float an = (float) (j - 10) / 10 * 1.15f; e[j] = { b.getRight() + (go + rim0 * 0.26f) * std::cos (an) * 1.02f, mid + (rim0 * 0.95f + go * 0.75f) * std::sin (an) }; s[j] = 0.9f * std::abs (pr) * (1 - f) * std::cos (an * 1.2f); } S.L.poly (e, s, 21, pr >= 0 ? q.t.main.to (q.t.hot, 0.3f * (1 - f)) : q.t.deep, 1.4f); }
        }
        if (q.on) for (int i = 0; i < juce::jmin (7, v.np); ++i) if (v.pt[(size_t) i].y > 0.3f && S.dust.rnd() < 0.5f * at (S.a, v.pt[(size_t) i].x)) S.dust.add (b.getX() + W * v.pt[(size_t) i].x, mid - boreAt (q, v.pt[(size_t) i].x) - 10, 10 * (S.dust.rnd() - 0.3f), -14 - 34 * S.dust.rnd() * v.pt[(size_t) i].y, 0.9f, 0.8f + 1.6f * S.dust.rnd());      // an open hole lets some of it out
        constexpr int K = 96; if (! q.on) S.many = 0; else { if (S.news (v.a.data(), 96)) S.keep (v.a.data(), 96); float top = 0.15f; for (int k = 0; k < juce::jmin (6, S.many); ++k) for (int i = 0; i < K; ++i) top = juce::jmax (top, std::abs (S.old (k)[(size_t) i])); const float g = 0.92f / top;      // the waves standing in it, now and in the last moments, between the walls
            for (int k = juce::jmin (S.many - 2, 17); k >= 0; --k) for (int j = 2; j-- > 0;) { const float f = (float) j / 2, age = ((float) k + f) / 19; const auto &x = S.old (k), &y = S.old (k + 1); const bool front = k + j == 0; for (int i = 0; i < K; ++i) { const float u = (float) i / (K - 1); S.p[(size_t) i] = { b.getX() + W * u, mid - boreAt (q, u) * juce::jlimit (-1.0f, 1.0f, g * (x[(size_t) i] + (y[(size_t) i] - x[(size_t) i]) * f)) }; S.s[(size_t) i] = (front ? 1.0f : 0.10f + 0.34f * (1 - age) * (1 - age)) * juce::jmin (1.0f, 0.3f + 1.2f * at (S.b, u)); } S.L.poly (S.p.data(), S.s.data(), K, front ? q.t.hot : q.t.main.to (k & 1 ? q.t.deep : q.t.warm, age), front ? 1.4f : 1.0f); } }
        if (! q.on) calm (S, q, mid, b.getX(), b.getRight());
        const float out = juce::jmin (1.0f, S.b[95] + S.a[90]), rim = boreAt (q, 1); if (q.on && out > 0.02f) for (int j = 0; j < 3; ++j) if (S.dust.rnd() < out * 1.3f) S.dust.add (b.getRight() - 14, mid + rim * 0.9f * (2 * S.dust.rnd() - 1), 30 + 70 * out * S.dust.rnd(), 26 * (S.dust.rnd() - 0.5f), 0.9f, 1 + 3 * S.dust.rnd());
        const float dt = S.L.dt(); S.dust.step (dt, [&] (Motes::M& m) { m.x += m.vx * dt; m.y += m.vy * dt; m.vx *= 0.97f; S.L.point ({ m.x, m.y }, 1 + m.size * (2 - m.life), q.t.main, 0.4f * m.life); });
    }
    static void lightFlame (Stage& S, const Shot& q)                                        // four filaments, each the real wave of one operator with the others bending it; as wide as its level, a sheaf while the level moves. The spectrum stands under them
    {
        const R r = q.r; Host& h = q.h; const auto& v = q.v; const float W = r.getWidth(), H = r.getHeight();
        if (q.own) { const float w = W / 4; for (int o = 0; o < 4; ++o) { const auto b = R (r.getX() + w * (float) o, r.getY(), w, H).reduced (12, 26); const auto& c = h.st().opEnv[(size_t) q.l][(size_t) o]; const float s = q.on ? juce::jlimit (0.0f, 1.0f, v.pt[(size_t) o].s) : 0; auto& e = S.a[(size_t) o]; e += (s - e) * 0.5f; juce::Path p; if (c.n > 1) p = pathOf (c, b); else { p.startNewSubPath (b.getX(), b.getY()); p.lineTo (b.getRight(), b.getY()); } outlineLight (S, p, q.t.main, 0.55f, 1.3f); if (e > 0.003f) { const float y = b.getBottom() - e * b.getHeight(); for (int i = 0; i < 40; ++i) { const float u = ((float) i + hash (i + 50 * o)) / 40; S.L.streak (b.getX() + b.getWidth() * u, y, b.getBottom(), i % 3 ? q.t.main : q.t.warm, 0.32f, 0.01f + 0.05f * hash (i), 1); } S.L.line ({ b.getX(), y }, { b.getCentreX(), y }, q.t.hot, 0.1f, 1.2f, 1.3f); S.L.line ({ b.getCentreX(), y }, { b.getRight(), y }, q.t.hot, 1.2f, 0.1f, 1.3f); } } return; }
        const auto left = r.withWidth (W * 0.30f), right = r.withTrimmedLeft (W * 0.31f); const int al = juce::jlimit (0, SpiritFlame::kAlgos - 1, h.geti (layerS (q.l, sOpt))); std::array<P2, 4> c; flameSpots (al, left, c); std::array<float, 8> now {}; for (int o = 0; o < 4; ++o) { now[(size_t) o] = q.on ? juce::jlimit (0.0f, 1.0f, v.pt[(size_t) o].x) : 0; now[(size_t) o + 4] = q.on ? juce::jlimit (0.25f, 12.0f, v.pt[(size_t) o].y) : 1; }
        for (int o = 0; o < 4; ++o) { auto& e = S.b[(size_t) o]; e += (now[(size_t) o] - e) * 0.4f; for (int k = 0; k < 4; ++k) if (SpiritFlame::bends (al, o) >> k & 1) for (int j = -1; j <= 1; ++j) { const P2 a = c[(size_t) k], b = c[(size_t) o], side ((b.y - a.y) * 0.05f * (float) j, (a.x - b.x) * 0.05f * (float) j), m = (a + b) * 0.5f + side * 1.6f; S.L.line (a, m, q.t.main, 0.12f + 0.9f * S.b[(size_t) k], 0.12f + 0.9f * S.b[(size_t) k]); S.L.line (m, b, q.t.main, 0.12f + 0.9f * S.b[(size_t) k], 0.12f + 0.9f * S.b[(size_t) k]); } if (SpiritFlame::heard (al) >> o & 1) S.L.streak (c[(size_t) o].x, c[(size_t) o].y, r.getBottom() - 4, q.t.hot, 0.2f + 0.9f * e, 0, 1.4f); S.L.point (c[(size_t) o], 26, q.t.main, 0.05f + 0.55f * e); }
        S.ease (S.a, q.on ? v.a.data() : nullptr, 128, 0.6f, 0.2f); const auto b = right.reduced (8, 0); const float foot = r.getBottom() - 6, mid = r.getY() + H * 0.47f, hi = H * 0.36f; for (int i = 0; i < 128; ++i) { const float a = S.a[(size_t) i]; if (a > 0.01f) { const float X = b.getX() + b.getWidth() * ((float) i + 0.5f) / 128, y = foot - a * (H - 30); S.L.streak (X, y, foot, q.t.deep, 0.05f + 0.16f * a, 0.45f * a, b.getWidth() / 128 * 0.6f); } }
        if (! q.on) { S.many = 0; calm (S, q, mid, b.getX(), b.getRight()); return; } S.keep (now.data(), 8); constexpr int N = 220; static std::array<std::array<float, N>, 4> y;      // message thread only
        for (int k = juce::jmin (S.many - 1, 16); k >= 0; k -= 2) { const auto& z = S.old (k); const float age = (float) k / 18; for (int o = 3; o >= 0; --o) { const int mod = SpiritFlame::bends (al, o); const bool heard = SpiritFlame::heard (al) >> o & 1; const float lv = z[(size_t) o], w0 = 6.2831853f * 1.5f * z[(size_t) o + 4]; for (int i = 0; i < N; ++i) { float ph = w0 * (float) i / (N - 1); for (int m = o + 1; m < 4; ++m) if (mod >> m & 1) ph += 2.6f * z[(size_t) m] * y[(size_t) m][(size_t) i]; y[(size_t) o][(size_t) i] = std::sin (ph); }
            if (lv < 0.004f) continue; const float spread = 1 - 0.62f * age; const auto* w = S.wave (y[(size_t) o].data(), N, b, mid, hi * std::sqrt (lv) * spread * (heard ? 1.0f : 0.72f)); const float s = (heard ? 1.0f : 0.5f) * (k == 0 ? 1.0f : 0.26f * (1 - age)); S.L.poly (w, S.beam (w, N, s, 0.16f, 0.2f), N, o == 0 ? (k == 0 ? q.t.hot : q.t.main) : o == 1 ? q.t.warm : o == 2 ? q.t.deep : q.t.main, k == 0 ? 1.3f : 1.0f); } }
    }
    static void lightWitness (Stage& S, const Shot& q)                                      // the recording in the dark; the playhead lights it as it passes, and dust rises where it is loud
    {
        if (q.own) return; const R r = q.r; const auto& v = q.v; const float W = r.getWidth() - 12, H = r.getHeight(), mid = r.getCentreY(), x0 = r.getX() + 6, hi = H * 0.5f - 30; const auto* pk = outline (q.h.p.sound (q.l)); if (pk == nullptr) calm (S, q, mid, x0, x0 + W);
        const float from = juce::jmin (q.d (0), q.d (1)), to = juce::jmax (q.d (0), q.d (1)); if (pk) for (int i = 0; i < 280; ++i) { const float u = ((float) i + 0.5f) / 280, X = x0 + W * u, a = hi * (*pk)[(size_t) i] + 0.6f; float lit = u >= from && u <= to ? 0.30f : 0.10f; if (q.on) for (int k = 0; k < v.np; ++k) { const float d = (u - v.pt[(size_t) k].x) * W / 15; if (std::abs (d) < 3) lit += 1.6f * std::sqrt (juce::jlimit (0.0f, 1.0f, v.pt[(size_t) k].y)) * std::exp (-d * d); } const Lux c = q.t.main.to (q.t.hot, juce::jlimit (0.0f, 1.0f, (lit - 0.4f) * 0.7f)); const float g1 = lit * (0.55f + 0.9f * hash (i)); S.L.streak (X, mid, mid - a, c, g1 * 0.30f, g1, 1.2f); S.L.streak (X, mid, mid + a, c, g1 * 0.30f, g1, 1.2f); }
        if (q.on) for (int k = 0; k < v.np; ++k) { const auto& p = v.pt[(size_t) k]; const float s = std::sqrt (juce::jlimit (0.0f, 1.0f, p.y)), X = x0 + W * p.x, a = pk ? (*pk)[(size_t) juce::jlimit (0, 279, (int) (p.x * 280))] : 0.4f; auto& was = S.was[(size_t) k]; const float dx = X - was; was = X; if (std::abs (dx) > 0.5f && std::abs (dx) < 60) { S.L.streak (X - dx * 0.5f, r.getY() + 8, mid, q.t.main, 0, 0.35f * s, std::abs (dx)); S.L.streak (X - dx * 0.5f, mid, r.getBottom() - 8, q.t.main, 0.35f * s, 0, std::abs (dx)); } S.L.point ({ X, mid }, 5 + 14 * s, q.t.main, 0.5f * s); if (S.dust.rnd() < s * a * 2.5f) for (int j = 0; j < 4; ++j) S.dust.add (X, mid + (S.dust.rnd() - 0.5f) * 2 * hi * a, 70 * (S.dust.rnd() - 0.65f), -20 - 90 * S.dust.rnd() * s, 0.7f + 0.8f * S.dust.rnd(), 0.6f + S.dust.rnd()); }
        const float dt = S.L.dt(); if (pk) S.dots.step (dt, [&] (const Dots::D& z) { float y = 0; if (q.on) for (int k = 0; k < v.np; ++k) { const float d = (z.u - v.pt[(size_t) k].x) * W / 22; if (std::abs (d) < 3) y += std::sqrt (juce::jlimit (0.0f, 1.0f, v.pt[(size_t) k].y)) * std::exp (-d * d); } return juce::jmin (1.0f, y) * (*pk)[(size_t) juce::jlimit (0, 279, (int) (z.u * 280))] * (z.size > 0.75f ? 1.0f : -1.0f); },
            [&] (const Dots::D& z) { const float a = std::abs (z.y); if (a > 0.004f) S.L.point ({ x0 + W * z.u, mid - z.y * (0.35f + 1.1f * z.reach) * (hi + 10) }, 0.9f + 2.4f * z.size * a, q.t.hot, 1.6f * a); });
        S.dust.step (dt, [&] (Motes::M& m) { m.vy += 95 * dt; m.x += m.vx * dt; m.y += m.vy * dt; S.L.point ({ m.x, m.y }, 0.8f + m.size, q.t.hot, 0.8f * m.life); });
    }
    static void lightRods (Stage& S, const Shot& q)                                         // Water rods: fourteen rods round a bowl, long ones low; each burns with the sound heard at its own pitch and overtones, and the wave of the last moments runs over the water
    {
        static constexpr float step[14] = { 0, 1.8f, 3.7f, 5.9f, 7.6f, 9.8f, 11.5f, 13.6f, -1.9f, -3.7f, -5.8f, 15.4f, 17.5f, 19.3f }, jit[14] = { 0, -0.7f, 0.65f, -0.45f, 0.9f, -0.85f, 0.55f, -0.95f, 0.75f, -0.6f, 0.85f, 0.7f, -0.8f, 0.6f };      // as in SpiritWaterRods.h
        const auto& v = q.v; const auto b = q.r.withTrimmedTop (24).reduced (12, 8); const float H = b.getHeight(), cx = b.getCentreX(), cy = b.getY() + H * 0.70f, rx = juce::jmin (b.getWidth() * 0.36f, H * 0.95f), ry = rx * 0.27f, ragged = juce::jlimit (0.0f, 1.0f, q.d (2) * 0.01f), water = juce::jlimit (0.0f, 1.0f, q.d (0) * 0.01f), per = 255.0f / 119.6f; const int n = juce::jmin (256, v.na);
        std::array<float, 14> st {}; for (size_t r = 0; r < 14; ++r) st[r] = step[r] + ragged * jit[r]; auto heard = [&] (float semis) { const int i = juce::roundToInt (semis * per); float m = 0; for (int k = i - 1; k <= i + 1; ++k) if (k >= 0 && k < 256) m = juce::jmax (m, v.b[(size_t) k]); return m; };
        float best = -1, note = 40; for (int k = 12; k < 200; ++k) { const float t = (float) k / per; float s = 1.2f * heard (t); for (size_t r = 1; r < 14; ++r) s += 0.35f * heard (t + st[r]); s -= 0.4f * heard (t - 12); if (s > best) { best = s; note = t; } } auto& held = S.c[250]; held = std::abs (note - held) > 2 ? note : held + 0.25f * (note - held); float peak = 0.2f; for (float x : v.b) peak = juce::jmax (peak, x);      // the note is where the rods' own pattern fits the spectrum best: a bend moves it
        auto ring = [&] (float size, float down, Lux c, float s, float w) { for (int i = 0; i <= 96; ++i) { const float a = 6.2831853f * (float) i / 96; S.p[(size_t) i] = { cx + rx * size * std::sin (a), cy + down - ry * size * std::cos (a) }; S.s[(size_t) i] = s * (0.55f - 0.45f * std::cos (a)); } S.L.poly (S.p.data(), S.s.data(), 97, c, w); };
        auto rod = [&] (int at)
        {
            static constexpr int where[14] = { 7, 8, 6, 9, 5, 10, 4, 11, 3, 12, 2, 13, 1, 0 }; const size_t r = (size_t) where[at]; const float a = 6.2831853f * ((float) at + 0.5f) / 14, near = 0.5f - 0.5f * std::cos (a), x = cx + rx * 0.97f * std::sin (a), y = cy - ry * 0.97f * std::cos (a), tall = H * 0.34f * std::pow (2.0f, -st[r] / 30) * (0.82f + 0.3f * near);
            const float f0 = heard (held + st[r]), f1 = heard (held + st[r] + 31.8f), f2 = heard (held + st[r] + 49.6f), raw = q.on ? juce::jlimit (0.0f, 1.0f, (juce::jmax (f0, 0.9f * f1, 0.8f * f2) / peak - 0.64f) * 2.9f) * juce::jmin (1.0f, 0.2f + S.loud) : 0.0f; auto& e = S.a[r]; e += (raw - e) * (raw > e ? 0.6f : 0.14f); const float wide = 9 * e, lean = 0.10f * std::sin (a);
            for (int k = -2; k <= 2; ++k) { const float f = (float) k / 2; constexpr int M = 9; for (int i = 0; i < M; ++i) { const float u = (float) i / (M - 1), bend = u * u * (1.5f - 0.5f * u); S.q[(size_t) i] = { x + lean * tall * u + f * wide * bend, y - tall * u }; S.s[(size_t) i] = (k == 0 ? 0.12f + 0.12f * near + 0.75f * e : (0.55f - 0.18f * std::abs (f)) * e) * (0.45f + 0.55f * u); } if (k == 0 || e > 0.02f) S.L.poly (S.q.data(), S.s.data(), M, k == 0 ? q.t.main.to (q.t.hot, e) : q.t.main, k == 0 ? 1.5f + 0.8f * near : 1); }      // the fan is how far the free end swings
            if (e > 0.03f) { const P2 tip (x + lean * tall, y - tall); S.L.point (tip, 6 + 6 * near, q.t.main, 0.5f * e); S.L.point (tip, 1.8f, q.t.hot, 1.1f * e); S.L.haze ({ x, y }, 26, 9, q.t.main, 0.25f * e); }
        };
        for (int i : { 0, 13, 1, 12, 2, 11, 3 }) rod (i);
        if (q.on && n > 1 && S.news (v.a.data(), n)) S.keep (v.a.data(), n); float top = 0.05f; for (int i = 0; i < n; ++i) top = juce::jmax (top, std::abs (v.a[(size_t) i])); auto& hold = S.c[255]; hold = juce::jmax (top, hold * 0.93f);
        const int most = q.on ? juce::jmin (S.many, 15) : 0; for (int k = most - 1; k >= 0; --k) { const auto& y = S.old (k); const float age = (float) k / 15, size = 0.10f + 0.78f * std::pow (age, 0.8f), s = (0.75f * (1 - age) + 0.10f) * (0.3f + 0.7f * S.loud), amp = H * (0.018f + 0.055f * water) * juce::jmin (1.0f, 3 * age + 0.4f); for (int i = 0; i <= 96; ++i) { const float a = 6.2831853f * (float) i / 96, f = std::abs (2 * (float) i / 96 - 1), g1 = y[(size_t) juce::jmin (n - 1, (int) (f * (float) (n - 1)))] / hold; S.p[(size_t) i] = { cx + rx * size * std::sin (a), cy + 4 - ry * size * std::cos (a) - amp * g1 * S.loud }; S.s[(size_t) i] = s * (0.35f + 0.65f * juce::jlimit (0.0f, 1.0f, 0.5f + 0.5f * g1)); } S.L.poly (S.p.data(), S.s.data(), 97, q.t.deep.to (q.t.main, 1 - 0.6f * age), 1.1f); }
        S.L.haze ({ cx, cy + 4 }, rx * 0.9f, ry * 0.9f, q.t.deep, 0.10f + 0.35f * S.loud); ring (0.97f, 0, q.t.main, 0.42f, 1.4f); ring (0.90f, 4, q.t.deep, 0.35f, 1);
        ring (0.80f, H * 0.12f, q.t.deep, 0.30f, 1);
        for (int i : { 10, 4, 9, 5, 8, 6, 7 }) rod (i);
    }
    static void lightGeiger (Stage& S, const Shot& q)                                       // the counts of the last two seconds as needles of light, and the meter's arc over them
    {
        const R r = q.r; const auto& v = q.v; const auto b = r.reduced (10, 22); const float base = b.getBottom(), H = b.getHeight(); if (q.own) return;
        if (! q.on || v.na < 2) { calm (S, q, base, b.getX(), b.getRight()); return; }
        for (int i = 0; i < v.na; ++i) { const float u = v.a[(size_t) i]; if (u < 0.004f) continue; const float x = b.getX() + b.getWidth() * (float) i / (float) (v.na - 1), age = (float) i / (float) v.na; S.L.streak (x, base, base - H * 0.62f * std::sqrt (juce::jmin (1.0f, u)), q.t.main, 0.15f * age, 0.25f + 0.75f * age, 1.4f); }
        const P2 c (b.getCentreX(), b.getY() + H * 0.42f); const float rad = juce::jmin (H * 0.34f, b.getWidth() * 0.3f); auto on = [&] (float u, float k) { const float a = -1.15f + 2.3f * u; return P2 (c.x + std::sin (a) * rad * k, c.y - std::cos (a) * rad * k); };
        std::array<P2, 48> arc; for (int i = 0; i < 48; ++i) arc[(size_t) i] = on ((float) i / 47, 1.0f); S.L.poly (arc.data(), 48, q.t.pale, 0.45f, 1.2f);
        for (int i = 0; i <= 8; ++i) S.L.line (on ((float) i / 8, 1.0f), on ((float) i / 8, 1.1f), q.t.pale, 0.5f, 0.5f, 1.0f);
        S.L.line (c, on (v.pos, 0.94f), q.t.main, 0.3f, 1.0f, 1.8f); S.L.point (on (v.pos, 0.94f), 3.0f, q.t.main);
    }
    static void lightNoise (Stage& S, const Shot& q)                                        // the noise itself: its spectrum as a bank of motes that boils, with each crackle and sparkle where it falls
    {
        const R r = q.r; const auto& v = q.v; const auto b = r.reduced (8, 22); const float base = b.getBottom(), H = b.getHeight(), W = b.getWidth(); if (q.own) return;
        const int n = juce::jmin (192, v.na); S.ease (S.a, q.on && n > 1 ? v.a.data() : nullptr, 192, 0.6f, 0.15f); if (! q.on && S.loud <= 0) { calm (S, q, base, b.getX(), b.getRight()); return; }
        for (int i = 0; i < 192; ++i) S.p[(size_t) i] = P2 (b.getX() + W * (float) i / 191, base - H * 0.86f * juce::jlimit (0.0f, 1.0f, S.a[(size_t) i]));
        S.L.poly (S.p.data(), 192, q.t.main, 0.85f, 1.5f);
        const int seed = (int) (juce::Time::getMillisecondCounter() / 60);
        for (int i = 0; i < 420; ++i) { const int k = (int) (hash (i * 7 + 1) * 191); const float top = juce::jlimit (0.0f, 1.0f, S.a[(size_t) k]), u = hash (i * 131 + seed); if (top <= 0.02f) continue; S.L.point ({ b.getX() + W * (float) k / 191 + (hash (i + seed * 3) - 0.5f) * 4, base - H * 0.86f * top * u * u }, 0.7f + 1.1f * hash (i * 5), q.t.main, 0.15f + 0.45f * u); }
        for (int i = 0; i < v.np; ++i) { const auto& s = v.pt[(size_t) i]; const P2 at (b.getX() + W * s.x, b.getY() + H * (0.6f - 0.55f * s.y)); if (s.t > 0.5f) S.L.point (at, 1.5f + 5 * s.s, q.t.pale, juce::jmin (1.0f, 3 * s.s)); else S.L.streak (at.x, at.y - 10 * s.s - 2, at.y + 10 * s.s + 2, q.t.pale, 0.2f, juce::jmin (1.0f, 2 * s.s), 1.0f); }
    }
    static void lightLegion (Stage& S, const Shot& q)                                       // the model's wave, drawn after its family: tones as ribbons, noise as dust, bodies as a sheaf, drums as rings, voices as veils, digital ones as steps
    {
        const R r = q.r; const auto& v = q.v; const auto b = r.reduced (8, 20); const float mid = b.getCentreY(), W = b.getWidth(), H = b.getHeight();
        if (q.own) { const int n = 256; S.ease (S.a, q.on && v.nb > 1 ? v.b.data() : nullptr, n, 0.6f, 0.2f); if (S.loud <= 0) { calm (S, q, b.getBottom(), b.getX(), b.getRight()); return; } const auto* w = S.wave (S.a.data(), n, b, b.getBottom(), H); S.L.drape (w, n, b.getBottom(), q.t.deep, 0.14f, 0.02f); for (int i = 0; i < 180; ++i) { const float u = ((float) i + hash (i)) / 180, y = S.a[(size_t) (u * 255)], X = b.getX() + W * u; S.L.streak (X, b.getBottom() - y * H, b.getBottom() - y * H * (1 - 0.2f - 0.7f * hash (i + 99)), i % 3 ? q.t.main : q.t.warm, 0.1f + 0.7f * y, 0); } S.L.poly (w, n, q.t.main, 0.5f, 2.6f, 0.04f); S.L.poly (w, n, q.t.hot, 0.9f, 1.1f, 0.04f); return; }
        const int n = juce::jmin (256, v.na); if (! q.on || n < 2) { S.many = 0; calm (S, q, mid, b.getX(), b.getRight()); return; } const int m = modelIndex (q.h.get (layerS (q.l, sOpt))); const int group = m >= kFirstOrganic ? 2 : modelGroup (m); if (m == 40) { lightRods (S, q); return; }
        if (S.news (v.a.data(), n)) S.keep (v.a.data(), n); float top = 0.05f; for (int i = 0; i < n; ++i) top = juce::jmax (top, std::abs (v.a[(size_t) i])); auto& hold = S.c[255]; hold = juce::jmax (top, hold * 0.93f); const float hi = H * 0.5f / hold * juce::jmin (1.0f, 0.35f + 0.65f * S.loud); const auto& a = v.a;
        auto past = [&] (int most, float s, float rise, float shrink) { for (int k = juce::jmin (S.many - 1, most); k > 0; --k) { const float age = (float) k / (float) (most + 1); const auto* w = S.wave (S.old (k).data(), n, b, mid - rise * age, hi * (1 - shrink * age)); S.L.poly (w, S.beam (w, n, s * (1 - age) * (1 - age), 0.12f), n, q.t.main.to (q.t.deep, juce::jmin (1.0f, 1.5f * age)), 1); } };
        switch (group)
        {
            case 1: { for (int k = juce::jmin (S.many - 1, 4); k > 0; --k) { const auto& y = S.old (k); for (int i = k & 1; i < n; i += 2) { const float e = juce::jmin (1.0f, 6 * (float) juce::jmin (i, n - i) / (float) n); S.L.point ({ b.getX() + W * ((float) i + hash (i + 300 * k)) / (float) n, mid - hi * y[(size_t) i] * e }, 1.0f, q.t.deep, 0.5f * (1 - (float) k / 5) * e); } }
                S.dots.step (S.L.dt(), [&] (const Dots::D& z) { return a[(size_t) (z.u * (float) (n - 1))] / hold * juce::jmin (1.0f, 0.35f + 0.65f * S.loud); }, [&] (const Dots::D& z) { const float e = std::abs (z.y); S.L.streak (b.getX() + W * z.u, mid, mid - z.y * H * 0.5f, q.t.main, 0.02f, 0.30f * e, 1); S.L.point ({ b.getX() + W * z.u, mid - z.y * H * 0.5f }, 0.9f + 2.2f * z.size * (0.4f + 0.6f * e), q.t.main.to (q.t.hot, e), 0.5f + 0.8f * e); }); break; }
            case 2: { for (int k = juce::jmin (S.many - 2, 18); k >= 0; --k) for (int j = 2; j-- > 0;) { const float f = (float) j / 2, age = ((float) k + f) / 20; const auto &x = S.old (k), &y = S.old (k + 1); std::array<float, 256> z; for (int i = 0; i < n; ++i) z[(size_t) i] = (x[(size_t) i] + (y[(size_t) i] - x[(size_t) i]) * f) * std::sin (3.1415927f * (float) i / (float) (n - 1)); const auto* w = S.wave (z.data(), n, b, mid, hi * 1.1f); S.L.poly (w, S.beam (w, n, k + j == 0 ? 1.0f : 0.08f + 0.22f * (1 - age), 0.05f), n, k + j == 0 ? q.t.hot : q.t.main.to (q.t.deep, age), k + j == 0 ? 1.4f : 1.0f); } break; }
            case 3: { const P2 c = r.getCentre(); for (int k = juce::jmin (S.many - 1, 15); k >= 0; --k) { const auto& y = S.old (k); const float age = (float) k / 16, rad = 20 + 46 * age, s = k == 0 ? 1.1f : 0.36f * (1 - age); constexpr int M = 128; for (int i = 0; i <= M; ++i) { const float u = (float) i / M, f = std::abs (2 * u - 1), g1 = y[(size_t) juce::jmin (n - 1, (int) (f * (float) (n - 1)))] / hold, an = 6.2831853f * u, d = rad * (1 + 0.55f * g1 * S.loud); S.p[(size_t) i] = { c.x + d * 1.9f * std::sin (an), c.y - d * 0.92f * std::cos (an) }; } S.L.poly (S.p.data(), M + 1, k == 0 ? q.t.hot : q.t.main.to (q.t.deep, age), s, k == 0 ? 1.4f : 1.0f); } S.L.point (c, 34, q.t.main, 0.5f * S.loud * S.loud); break; }
            case 4: { past (12, 0.3f, 14, 0.2f); const auto* w = S.wave (a.data(), n, b, mid - H * 0.12f, hi * 0.8f); for (int i = 0; i < 200; ++i) { const float u = ((float) i + hash (i)) / 200, g1 = hash (i + 555), e = juce::jmin (1.0f, 8 * juce::jmin (u, 1 - u)); const int z = (int) (u * (float) (n - 1)); const P2 p = S.p[(size_t) z]; S.L.streak (p.x, p.y, p.y + (0.15f + 0.6f * g1 * g1) * H * (0.3f + 0.7f * S.loud), g1 > 0.6f ? q.t.warm : q.t.main, 0.5f * e, 0, 1); } S.L.poly (w, S.beam (w, n, 1.0f, 0.1f, 0.2f), n, q.t.hot, 1.4f); break; }
            case 5: { constexpr int M = 72; for (int k = juce::jmin (S.many - 1, 6); k >= 0; --k) { const auto& y = S.old (k); const float s = k == 0 ? 1.0f : 0.16f * (1 - (float) k / 7), w = W / M; for (int i = 0; i < M; ++i) { const float g1 = y[(size_t) (i * n / M)], X = b.getX() + w * ((float) i + 0.5f), Y = mid - hi * g1, e = juce::jmin (1.0f, 8 * juce::jmin ((float) i + 0.5f, (float) M - (float) i - 0.5f) / M); S.L.streak (X, Y, mid, g1 > 0 ? q.t.main : q.t.deep, 0.5f * s * e, 0.02f, w * 0.62f); S.L.line ({ X - w * 0.42f, Y }, { X + w * 0.42f, Y }, k == 0 ? q.t.hot : q.t.main, 1.2f * s * e, 1.2f * s * e, 1.6f); } } break; }
default:                                                                   // tones: the wave now in front, its last moments ranked behind it, each hidden where a nearer one stands
            {
                const auto f = r.withTrimmedTop (26).reduced (16, 10); Sky sky (f); const int most = juce::jmin (S.many, 20); const float up = f.getHeight() * 0.27f / hold * juce::jmin (1.0f, 0.35f + 0.65f * S.loud);
                for (int k = 0; k < most; ++k)
                {
                    const float age = (float) k / 20, in = f.getWidth() * 0.17f * std::pow (age, 0.8f), y0 = f.getBottom() - f.getHeight() * (0.27f + 0.50f * std::pow (age, 0.82f)), w = f.getWidth() - 2 * in, tall = up * (1 - 0.35f * age); const auto& y = S.old (k);
                    for (int i = 0; i < n; ++i) { const float u = (float) i / (float) (n - 1), e = juce::jlimit (0.0f, 1.0f, juce::jmin (u, 1 - u) * 9), ee = e * e * (3 - 2 * e); S.p[(size_t) i] = { f.getX() + in + w * u, y0 - tall * y[(size_t) i] * ee }; S.s[(size_t) i] = (sky.open (S.p[(size_t) i]) ? 1.0f : 0.0f) * (0.12f + 0.88f * ee) * (k == 0 ? 1.0f : 0.62f * (1 - age) * (1 - 0.4f * age)) * (0.55f + 0.45f * juce::jlimit (0.0f, 1.0f, 0.5f + 0.5f * y[(size_t) i] / hold)); }
                    if (k == 0) { S.L.drape (S.p.data(), n, f.getBottom(), q.t.deep, 0.07f, 0.1f); S.L.poly (S.p.data(), S.s.data(), n, q.t.main * 0.35f, 2.4f); } S.L.poly (S.p.data(), S.s.data(), n, k == 0 ? q.t.hot : q.t.main.to (q.t.deep, juce::jmin (1.0f, 1.2f * age)), k == 0 ? 1.4f : 1.1f); for (int i = 1; i < n; ++i) sky.raise (S.p[(size_t) i - 1], S.p[(size_t) i]);
                }
                break;
            }
        }
    }
    static void ticks (G& g, float x0, float x1, float y, int n, int big, float up)            // a hairline ruler; every big one longer
    {
        g.setColour (col (Scr().muted, 0.45f)); for (int i = 0; i <= n; ++i) { const float x = x0 + (x1 - x0) * (float) i / (float) n, l = i % big == 0 ? 5.0f : 2.5f; g.fillRect (R (x - 0.3f, up > 0 ? y - l : y, 0.6f, l)); }
    }
    static double secondsOf (Host& h, int l) { const auto s = h.p.sound (l); return s != nullptr ? (double) s->L.size() / juce::jmax (1.0, s->sr) : 0.0; }
    static void stillSpirit (G& g, R r, Host& h, int l, bool own)                           // what never moves, behind the light
    {
        const int e = h.engineOf (l); const float H = r.getHeight(), W = r.getWidth(); auto D = [&] (int d) { return h.get (layerP (l, d)); };
        auto hertz = [&] (R b, float lo, float hi, float y, float inset) { g.setColour (col (Scr().muted, 0.45f)); for (float dec : { 10.0f, 100.0f, 1000.0f, 10000.0f }) for (int i = 1; i < 10; ++i) { const float f = dec * (float) i; if (f < lo || f > hi) continue; const float x = b.getX() + inset + (b.getWidth() - 2 * inset) * hzX (f, lo, hi), z = i == 1 ? 5.0f : 2.5f; g.fillRect (R (x - 0.3f, y, 0.6f, z)); } };      // a ruler in Hz: 100, 200, 300 ...
        if (e == eIron && ! own) hertz (r, 40, 16000, r.getBottom() - 17, 8); if (e == eChoir && ! own) hertz (r.withTrimmedRight (150), 80, 5000, r.getBottom() - 15, 0);
        if ((e == eDust || e == eWitness) && ! own) if (const double sec = secondsOf (h, l); sec > 0) { const double step = sec > 60 ? 10 : sec > 12 ? 2 : sec > 3.5 ? 0.5 : sec > 0.8 ? 0.1 : 0.02; const float x0 = e == eDust ? r.getX() + 34 : r.getX() + 6, w = e == eDust ? W - 130 : W - 12, y = r.getBottom() - 8; g.setColour (col (Scr().muted, 0.45f)); int i = 0; for (double t = 0; t <= sec; t += step, ++i) { const float z = i % 5 == 0 ? 5.0f : 2.5f; g.fillRect (R (x0 + w * (float) (t / sec) - 0.3f, y - z, 0.6f, z)); } }
        if (e == eDust && ! own) { const Slab b { r }; juce::Path p; for (int i = 0; i < 4; ++i) for (int j = 0; j < 2; ++j) { const float u = i == 1 || i == 2 ? 1.0f : 0.0f, z = i > 1 ? 1.0f : 0.0f; const P2 c = b.at (u, z, -10), to = j == 0 ? b.at (u > 0 ? u - 0.04f : 0.04f, z, -10) : b.at (u, z > 0 ? 0.72f : 0.28f, -10); p.startNewSubPath (c); p.lineTo (to); } line (g, p, col (Scr().muted, 0.6f), 0.7f); }
        if (e == eRelic && ! own) { const Floor fl { r.withTrimmedBottom (4), 0.24f, 2.6f, 0.97f, 0.01f }; g.setColour (col (Scr().muted, 0.45f)); for (int i = 0; i <= 8; ++i) g.fillRect (R (fl.at ((float) i / 8, 0, 0).x - 0.3f, r.getBottom() - 9, 0.6f, i == 1 ? 5.0f : 3.0f)); }
        if (e == eCodex && ! own) ticks (g, r.getX() + 90, r.getX() + W * 0.65f - 14, r.getBottom() - 6, 32, 8, 1);
        if (e == eStrings) { const auto b = r.reduced (26, 18); g.setColour (col (Scr().text2, 0.8f)); g.fillRect (R (b.getX() - 3, b.getCentreY() - 24, 2, 48)); g.fillRect (R (b.getRight() + 1, b.getCentreY() - 24, 2, 48)); }
        if (e == eChoir && ! own) { g.setColour (col (Scr().line2, 0.5f)); g.fillRect (R (r.getRight() - 150, r.getY(), 1, H)); }
        if (e == eCodex && ! own) { g.setColour (col (Scr().line2, 0.6f)); g.fillRect (R (r.getX() + W * 0.65f, r.getY(), 1, H)); }
        if (e == eFlame) { g.setColour (col (Scr().line2, 0.5f)); if (own) for (int o = 1; o < 4; ++o) g.fillRect (R (r.getX() + W * 0.25f * (float) o, r.getY() + 8, 1, H - 16)); else g.fillRect (R (r.getX() + W * 0.31f, r.getY(), 1, H)); }
        if (e == eBreath) { const auto b = boreBox (r); const float z = boreSize (r), mid = b.getCentreY(), cone = D (3), bell = warp (D (4), 10, 300, 80) / 300; juce::Path t, u; for (int i = 0; i < 96; ++i) { const float x = (float) i / 95, X = b.getX() + b.getWidth() * x, q = z * (9 + cone * 16 * x + bell * 40 * std::pow (x, 9.0f)); if (i == 0) { t.startNewSubPath (X, mid - q); u.startNewSubPath (X, mid + q); } else { t.lineTo (X, mid - q); u.lineTo (X, mid + q); } } line (g, t, col (Scr().text2, 0.8f), 1.3f); line (g, u, col (Scr().text2, 0.8f), 1.3f); }
    }
    static float trailOf (int e) { return e == eDust || e == eWitness ? 0.8f : e == eIron ? 0.7f : e == eCodex || e == eStrings ? 0.25f : 0.45f; }      // seconds for the afterglow to fall to a tenth
    static void drawSpirit (G& g, R r, Host& h, int l, bool own, Stage& S)
    {
        const int e = h.engineOf (l); const auto& v = h.v.spirit[(size_t) l]; const bool on = h.sounding && v.level > 1e-5f; const float W = r.getWidth(), H = r.getHeight(), bottom = r.getBottom(); const Col k = own_ (h, l), ink = col (Scr().text), quiet = col (Scr().muted); auto D = [&] (int d) { return h.get (layerP (l, d)); }; juce::ignoreUnused (W, H, bottom, D);
        const Shot q { h, l, own, on, v, r, Tint (k), on ? juce::jlimit (0.0f, 1.0f, 1 + juce::Decibels::gainToDecibels (v.level, -54.0f) / 54) : 0.0f }; const bool grid = e == eCodex || e == eIron || e == eLegion || e == eIdol;
        if (S.L.begin (g, r, h.beat, S.mark (h, l) * 31 + (std::uint64_t) (own ? 1 : 0) + (&T() == &kLight ? 2u : 0u), [&] (G& z) { z.fillAll (col (T().inset)); plate (z, r, grid); stillSpirit (z, r, h, l, own); }, trailOf (e), e == eDust ? 0.8f : 0.5f))
        {
            S.loud += (q.loud - S.loud) * (q.loud > S.loud ? 0.5f : 0.12f); if (S.loud < 0.002f && ! on) S.loud = 0; S.rest += ((on ? 0.0f : 1.0f) - S.rest) * (on ? 0.5f : 0.12f); behind (S, q);
            switch (e) { case eRelic: lightRelic (S, q); break; case eCodex: lightCodex (S, q); break; case eDust: lightDust (S, q); break; case eIron: lightIron (S, q); break; case eStrings: lightStrings (S, q); break; case eGeiger: lightGeiger (S, q); break; case eNoise: lightNoise (S, q); break; case eBreath: lightBreath (S, q); break; case eChoir: lightChoir (S, q); break; case eFlame: lightFlame (S, q); break; case eIdol: lightIdol (S, q); break; case eWitness: lightWitness (S, q); break; case eLegion: lightLegion (S, q); break; default: break; }
        }
        S.L.show (g);
        switch (e)                                                                              // words, handles and the parts of an instrument, over the light
        {
            case eRelic: { int n = 0; if (on) for (int i = 0; i < v.na; ++i) n += v.a[(size_t) i] > 0.01f; name_ (g, r, own ? "Partials, over 72 dB" : "Partials, now in front", on ? Str (n) + " sound" : Str (h.p.soundName (l)), h, l); if (own) for (int o = 0; o < 8; ++o) text (g, "x" + Str (o == 0 ? "0.5" : Str (1 << (o - 1))), R (r.getX() + 8 + (W - 16) * (float) o / 8 - 2, bottom - 16, 40, 12), mono (9.5f), quiet); break; }
            case eCodex: if (! own) { name_ (g, r.withWidth (W * 0.65f), "Wavetable", "frame " + Str (on ? v.pos : warp (D (0), 0, 127, 0), 1), h, l); name_ (g, r.withTrimmedLeft (W * 0.65f), "One cycle", {}, h, l); } else name_ (g, r, "One cycle, after the warp", {}, h, l); break;
            case eDust: { const double sec = secondsOf (h, l); if (! own) { name_ (g, r, "Grains", sec > 0 ? (on ? Str (v.np) + " at " : Str()) + Str ((on ? (double) v.pos : (double) D (0)) * sec, 2) + " of " + Str (sec, 2) + " s" : on ? Str (v.np) + (v.np == 1 ? " grain" : " grains") : Str(), h, l); const Slab b { r }; const P2 a = b.at (1, 1, -10), z = b.at (1, 0, -10); text (g, "left", R (a.x + 5, a.y - 7, 40, 14), plex (10.5f), quiet); text (g, "right", R (z.x + 5, z.y - 7, 40, 14), plex (10.5f), quiet); break; } name_ (g, r, "Grains: along the sound, up the pitch", "+24 st", h, l); text (g, "-24 st", r.reduced (10, 5), mono (9.5f), quiet, Just::bottomRight); break; }
            case eIron: if (own) { const int b = h.geti (layerS (l, sOpt)); const auto bd = bodyOf (b, r)[0].getBounds(); for (int m = 0; m < 2; ++m) { const P2 c = bodySpot (q, b, m, bd); g.setColour (m ? col (T().inset) : ink); g.fillEllipse (R (8, 8).withCentre (c)); g.setColour (ink); g.drawEllipse (R (8, 8).withCentre (c), 1.3f); text (g, m ? "mic" : "hit", R (c.x + 8, c.y - 8, 40, 16), plex (11), col (Scr().text2)); } } else axisHz (g, r, 40, 16000); name_ (g, r, own ? "Body, seen from above" : r.getWidth() < 300 ? "Modes and their ring" : "Modes: level, and the ring that is left", on ? Str (v.np) + " ring" : Str(), h, l); break;
            case eStrings: text (g, h.mode (l) ? "bow" : "pluck", R (r.getX() + 26 + (W - 52) * warp (D (0), 0, 50, 0) * 0.01f - 20, bottom - 18, 40, 12), plex (11), col (Scr().text2), Just::centred); text (g, "pickup", R (r.getX() + 26 + (W - 52) * warp (D (4), 0, 50, 0) * 0.01f - 20, r.getY() + 24, 40, 12), plex (11), col (Scr().text2), Just::centred); name_ (g, r, own ? "The string, and how far it swings" : "One string, bridge to nut", Str (h.mode (l) ? "bow " : "pluck ") + Str (juce::roundToInt (warp (D (0), 0, 50, 0))) + " %", h, l); break;
            case eBreath:
            {
                const auto b = boreBox (r); const float mid = b.getCentreY(), open = on ? v.pos : 0.5f; const int kind = h.mode (l); g.setColour (ink); if (kind == 2) g.drawEllipse (R (10, 6).withCentre ({ b.getX() - 12, mid }), 1.3f); else { const float m9 = 9 * boreSize (r); g.drawLine (b.getX() - 22, mid + m9, b.getX(), mid + m9, 1.6f); g.drawLine (b.getX() - 22, mid + m9 - 1.8f * m9 * open, b.getX(), mid - m9, 1.6f); }
                if (kind != 1) for (int i = 0; i < 7; ++i) { const float o = juce::jlimit (0.0f, 1.0f, warp (D (5), 0, 7, 0) - (float) (6 - i)), x = 0.42f + 0.075f * (float) i; const P2 c (b.getX() + b.getWidth() * x, mid - boreAt (q, x) - 7); g.setColour (col (T().inset)); g.fillEllipse (R (9, 9).withCentre (c)); g.setColour (ink); g.drawEllipse (R (9, 9).withCentre (c), 1.2f); if (o < 1) { g.setColour (ink.withAlpha (1 - o)); g.fillEllipse (R (6, 6).withCentre (c)); } }
                { static const char* const kd[] = { "reed", "lips", "flute" }; name_ (g, r, "Air in the bore", kd[juce::jlimit (0, 2, kind)], h, l); } break;
            }
            case eChoir: if (own) { text (g, "-60 ct", r.reduced (10, 5), mono (9.5f), quiet, Just::bottomLeft); text (g, "+60 ct", r.reduced (10, 5), mono (9.5f), quiet, Just::bottomRight); name_ (g, r, "Singers: across the pitch, down how late they come", {}, h, l); } else { static const char* const vow[] = { "I", "E", "A", "O", "U" }; const auto box = r.withTrimmedRight (150); name_ (g, r.withTrimmedLeft (box.getWidth()), "Harmonics", {}, h, l); axisHz (g, box, 80, 5000); name_ (g, box, box.getWidth() < 160 ? "Mouth" : "The mouth's own resonances", Str (vow[juce::jlimit (0, 4, h.geti (layerS (l, sOpt + 1)))]) + juce::String::fromUTF8 (" \xe2\x86\x92 ") + vow[juce::jlimit (0, 4, h.geti (layerS (l, sOpt + 2)))], h, l); } break;
            case eFlame:
            {
                if (own) { const float w = W / 4; for (int o = 0; o < 4; ++o) { const R z = R (r.getX() + w * (float) o, r.getY(), w, H).reduced (12, 6); text (g, Str (o + 1), z, plex (12, 2), ink, Just::topLeft); text (g, "x " + Str (warp (D (6 + o), 0.25f, 32, 2), 2), z, plex (11), col (Scr().text2), Just::topRight); text (g, h.st().opEnv[(size_t) l][(size_t) o].n > 1 ? "own envelope" : "always full", z, mono (9.5f), quiet, Just::bottomLeft); } break; }
                std::array<P2, 4> c; flameSpots (juce::jlimit (0, SpiritFlame::kAlgos - 1, h.geti (layerS (l, sOpt))), r.withWidth (W * 0.30f), c); for (int o = 0; o < 4; ++o) { const float s = on ? juce::jlimit (0.0f, 1.0f, v.pt[(size_t) o].x) : 0; const R z = R (22, 18).withCentre (c[(size_t) o]); g.setColour (col (T().inset, 0.86f)); g.fillPath (tile (z, 3)); g.setColour (k.withAlpha (0.45f + 0.55f * s)); g.strokePath (tile (z, 3), juce::PathStrokeType (1.3f)); text (g, Str (o + 1), z, plex (12, 2), ink, Just::centred); } name_ (g, r.withWidth (W * 0.31f), "Operators", {}, h, l); name_ (g, r.withTrimmedLeft (W * 0.31f), "The wave and its spectrum", "algorithm " + Str (h.geti (layerS (l, sOpt)) + 1), h, l); break;
            }
            case eIdol: { const int bd = idolBody (h, l); name_ (g, r, bd > 0 ? "Four cycles of what the machine is doing" : own ? "Four cycles, and oscillator 2 before the sync" : "Two oscillators and their sum", bd > 0 ? Str (body::kName[bd]) : Str(), h, l); break; }
            case eWitness:
            {
                if (own) { const int n = h.st().nZones[(size_t) l]; const auto b = r.reduced (8, 20); for (int i = 0; i <= 10; ++i) { const float x = b.getX() + b.getWidth() * (float) (i * 12) / 127; g.setColour (col (Scr().line)); g.fillRect (R (x, b.getY(), 0.8f, b.getHeight())); text (g, "C" + Str (i - 1), R (x + 2, b.getBottom() + 3, 30, 12), mono (9.5f), quiet); } for (int i = 0; i < n; ++i) { const auto& z = h.st().zone[(size_t) l][(size_t) i]; const R y (b.getX() + b.getWidth() * z.keyLo / 127.0f, b.getBottom() - b.getHeight() * z.velHi / 127.0f, juce::jmax (2.0f, b.getWidth() * (float) (z.keyHi - z.keyLo + 1) / 127), juce::jmax (2.0f, b.getHeight() * (float) (z.velHi - z.velLo) / 127)); g.setColour (k.withAlpha (0.25f)); g.fillRect (y); g.setColour (k); g.drawRect (y, 1); } name_ (g, r, "Zones: across the keys, up the velocity", n == 0 ? Str ("none yet") : Str (n), h, l); break; }
                { const double sec = secondsOf (h, l); name_ (g, r, "The sound", sec <= 0 ? Str() : on ? Str ((double) v.pos * sec, 2) + " of " + Str (sec, 2) + " s" : Str (sec, 2) + " s", h, l); } for (float z : { D (0), D (1) }) { g.setColour (k); g.fillRect (R (r.getX() + 6 + (W - 12) * z, r.getY(), 1.4f, H)); } if (on) for (int i = 0; i < v.np; ++i) { g.setColour (ink.withAlpha (0.25f + 0.75f * juce::jlimit (0.0f, 1.0f, std::sqrt (v.pt[(size_t) i].y)))); g.fillRect (R (r.getX() + 6 + (W - 12) * v.pt[(size_t) i].x - 0.6f, r.getY() + 4, 1.2f, H - 8)); } break;
            }
            case eLegion: { const auto b = r.reduced (8, 20); if (own) for (float hz : { 100.0f, 1000.0f, 10000.0f }) { const float x = b.getX() + b.getWidth() * std::log10 (hz / 20) / 3; g.setColour (col (Scr().line)); g.fillRect (R (x, b.getY(), 0.8f, b.getHeight())); text (g, hz < 1000 ? "100 Hz" : Str (juce::roundToInt (hz / 1000)) + " kHz", R (x + 3, b.getBottom() + 3, 50, 12), plex (10), col (Scr().text2)); } name_ (g, r, kModel[modelIndex (h.get (layerS (l, sOpt)))].name, own ? "its spectrum" : modelIndex (h.get (layerS (l, sOpt))) == 40 ? "the rods that ring" : "the wave now", h, l); break; }
            case eNoise: { static const char* const fam[] = { "Colours", "Tape", "Vinyl", "Space", "Sand" }; name_ (g, r, "Spectrum", fam[juce::jlimit (0, 4, h.geti (layerS (l, sOpt)))], h, l); break; }
            case eGeiger: name_ (g, r, "Counts", on && v.np > 0 ? Str (juce::roundToInt (v.pt[0].x)) + " a second" : Str(), h, l); break;
            default: break;
        }
        if (files (e) && h.st().sound[(size_t) l] == 0 && h.st().nZones[(size_t) l] == 0) { const auto b = R (250, 40).withCentre (e == eRelic ? P2 (r.getX() + 140, r.getY() + 46) : r.getCentre().translated (0, own ? 0.0f : H * 0.5f - 28)); if (! own) { text (g, "Drop a sound here", b.withHeight (20), plex (14, 1), ink.withAlpha (0.85f), Just::centred); text (g, "or click to choose; until then a test tone plays", b.withTrimmedTop (20), plex (11), col (Scr().muted), Just::centred); } }
        if (CabalProcessor::takesSound (e))                                                  // what is loaded, what is wrong, how far a new one is
        {
            if (e == eWitness && ! own && h.geti (layerS (l, sOpt)) == 1) { const int n = h.st().nSlices[(size_t) l], m = n > 0 ? n : 16; for (int i = 0; i < m; ++i) { const float q = n > 0 ? h.st().slice[(size_t) l][(size_t) i] : (float) i / 16, x = r.getX() + 6 + (W - 12) * q; g.setColour (ink.withAlpha (n > 0 ? 0.5f : 0.2f)); g.fillRect (R (x, r.getY() + 16, 0.9f, H - 32)); if (n > 0 && ! h.st().sliceFx[(size_t) l][(size_t) i].flat()) { g.setColour (col (Scr().value)); g.fillEllipse (R (5, 5).withCentre ({ x + 6, r.getY() + H - 22 })); g.setColour (ink.withAlpha (0.5f)); } if (m <= 32) text (g, Str (i + 1), R (x + 2, r.getY() + 14, 20, 12), mono (9.5f), col (Scr().muted)); } }
            const Str bad = h.p.soundTrouble (l), n = h.p.soundName (l); const float at = h.p.importProgress (l); if (bad.isNotEmpty()) text (g, bad, R (r.getX() + 10, r.getBottom() - 36, W - 20, 16), plex (11.5f, 1), col (Scr().warn), Just::centred); else if (n.isNotEmpty() && ! own && (on || e != eRelic)) text (g, n, R (r.getX() + W * 0.5f, r.getBottom() - 20, W * 0.5f - 10, 14), plex (11.5f), col (Scr().text2), Just::centredRight);
            if (at >= 0) { const R b = R (240, 40).withCentre (r.getCentre()); g.setColour (col (T().inset, 0.92f)); g.fillRect (b); g.setColour (col (Scr().line2)); g.drawRect (b, 1); text (g, "Reading the sound, " + Str (juce::roundToInt (at * 100)) + " %. Click to cancel.", b.withHeight (26), plex (11.5f, 1), ink, Just::centred); g.setColour (k); g.fillRect (R (b.getX() + 10, b.getBottom() - 11, (b.getWidth() - 20) * at, 3)); }
        }
        if (S.rest > 0.6f && ! files (e) && e != eCodex && ! own) text (g, "Play a note", r.withTrimmedBottom (20), plex (11), col (Scr().muted, (S.rest - 0.6f) * 2.5f), Just::centredBottom);
    }

    // ---- a layer's sound: the picker, the menu, and the mouse on the display. A click opens the picker while there is none, right-click the menu.
    void chooseSound (Host& h, int l)
    {
        auto fc = std::make_shared<juce::FileChooser> ("Choose a sound for layer " + Str (l + 1), juce::File(), h.p.soundFiles()); auto* p = &h.p; const int many = h.engineOf (l) == eWitness ? juce::FileBrowserComponent::canSelectMultipleItems : 0; juce::Component::SafePointer<juce::Component> root (h.root);
        fc->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | many, [fc, p, l, root] (const juce::FileChooser& c) { if (root == nullptr) return; juce::StringArray f; for (const auto& x : c.getResults()) f.add (x.getFullPathName()); if (! f.isEmpty()) p->importSounds (f, l); });
    }
    // one slice's own level, pitch, fades and direction: drag a bar, double-click for flat
    struct SliceBar : Ctl
    {
        SliceBar (Host& x, int l_, int i_, int what_, const Str& n, float lo_, float hi_, const char* unit_) : Ctl (x), l (l_), i (i_), what (what_), name (n), unit (unit_), lo (lo_), hi (hi_) { setTitle (n); setMouseCursor (juce::MouseCursor::LeftRightResizeCursor); }
        int l, i, what; Str name, unit; float lo, hi;
        static float& of (SliceFx& q, int w) { return w == 0 ? q.gain : w == 1 ? q.tune : w == 2 ? q.attack : q.release; }
        float now() const { SliceFx q = h.st().sliceFx[(size_t) l][(size_t) i]; return of (q, what); }
        void put_ (float v) { v = std::round (juce::jlimit (lo, hi, v)); if (v == now()) return; const int l_ = l, i_ = i, w_ = what; h.edit ([=] (State& s) { of (s.sliceFx[(size_t) l_][(size_t) i_], w_) = v; }); repaint(); }
        void paint (G& g) override
        {
            const auto r = getLocalBounds().toFloat(); const R bar (86, r.getCentreY() - 3, r.getWidth() - 86 - 62, 6); g.setColour (col (T().inset)); g.fillRoundedRectangle (bar, 3);
            const float v = now(), zero = juce::jlimit (0.0f, 1.0f, -lo / (hi - lo)), at = juce::jlimit (0.0f, 1.0f, (v - lo) / (hi - lo)); g.setColour (col (T().accent)); g.fillRoundedRectangle (R (bar.getX() + bar.getWidth() * juce::jmin (zero, at), bar.getY(), bar.getWidth() * std::abs (at - zero), 6), 3);
            g.setColour (col (T().text)); g.fillEllipse (R (10, 10).withCentre ({ bar.getX() + bar.getWidth() * at, bar.getCentreY() }));
            text (g, name, R (0, 0, 80, r.getHeight()), plex (11.5f, 1), col (T().muted)); text (g, (v > 0 && lo < 0 ? "+" : "") + Str (juce::roundToInt (v)) + unit, R (r.getWidth() - 56, 0, 56, r.getHeight()), mono (11.5f), col (T().value), Just::centredRight);
        }
        void drag (float x) { const float w = (float) getWidth() - 86 - 62; put_ (lo + (hi - lo) * juce::jlimit (0.0f, 1.0f, (x - 86) / w)); }
        void mouseDown (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) drag (e.position.x); }
        void mouseDrag (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) drag (e.position.x); }
        void mouseUp (const juce::MouseEvent&) override { h.audition(); }
        void mouseDoubleClick (const juce::MouseEvent&) override { put_ (0); }
    };
    static void sliceSheet (Host& h, int l, int i)
    {
        sheet (h, R (390, 250, 500, 236), { { "Slice", col (T().accent) } }, [l, i] (Panel& p, int)
        {
            Host& H = p.h; sheetHead (p, ("Slice " + Str (i + 1)).toRawUTF8(), "Its own level, pitch, fades and direction.");
            p.add<SliceBar> (R (16, 46, 468, 24), l, i, 0, "Level", -24.0f, 12.0f, " dB"); p.add<SliceBar> (R (16, 76, 468, 24), l, i, 1, "Pitch", -24.0f, 24.0f, " st");
            p.add<SliceBar> (R (16, 106, 468, 24), l, i, 2, "Fade in", 0.0f, 100.0f, " %"); p.add<SliceBar> (R (16, 136, 468, 24), l, i, 3, "Fade out", 0.0f, 100.0f, " %");
            auto& rv = p.button (R (16, 178, 120, 28), "Reverse", [&H, l, i] { H.edit ([l, i] (State& s) { auto& q = s.sliceFx[(size_t) l][(size_t) i]; q.reverse = ! q.reverse; }); H.audition(); H.remake(); }); rv.on = [&H, l, i] { return H.st().sliceFx[(size_t) l][(size_t) i].reverse; };
            p.button (R (144, 178, 120, 28), "Flat", [&H, l, i] { H.edit ([l, i] (State& s) { s.sliceFx[(size_t) l][(size_t) i] = {}; }); H.audition(); H.remake(); }).tip = "Back to how the slice was cut.";
        }, 0);
    }
    void soundMenu (Host& h, int l, int slice)
    {
        juce::PopupMenu m; if (slice >= 0) { m.addItem ("Shape slice " + Str (slice + 1) + " ...", [&h, l, slice] { if (h.st().nSlices[(size_t) l] == 0) h.p.sliceEqual (l, 16); sliceSheet (h, l, slice); }); m.addSeparator(); } const bool has = h.st().sound[(size_t) l] != 0 || h.st().nZones[(size_t) l] > 0, one = h.p.sound (l) != nullptr; m.addItem ("Choose a sound ...", [&h, l] { chooseSound (h, l); }); m.addItem ("Remove the sound", has, false, [&h, l] { h.p.clearSound (l); h.remake(); });
        if (h.engineOf (l) == eWitness) { m.addSeparator(); m.addSectionHeader ("Slices, played from C2 up"); m.addItem ("One for each hit", one, false, [&h, l] { h.p.sliceHits (l); h.remake(); }); for (int n : { 4, 8, 16, 32, 64 }) m.addItem (Str (n) + " equal parts", [&h, l, n] { h.p.sliceEqual (l, n); h.remake(); }); { const bool any = h.st().sound[(size_t) l] != 0; m.addItem ("Spread them over the keys", any, false, [&h, l] { h.p.slicesOverKeys (l); h.remake(); }); m.addItem ("Send each to a layer of its own, up to eight", any, false, [&h, l] { h.p.slicesToLayers (l); h.remake(); }); } m.addItem ("Remove the slices", h.st().nSlices[(size_t) l] > 0, false, [&h, l] { h.p.clearSlices (l); h.remake(); }); }
        m.showMenuAsync (juce::PopupMenu::Options().withParentComponent (h.root));
    }
    static void soundHands (Panel& p, int l, int e, bool own)
    {
        Host& h = p.h; auto* d = dynamic_cast<Display*> (p.kids.back().get()); if (d == nullptr) return; auto held = std::make_shared<int> (-1); d->tip = e == eWitness ? "Drop sounds here or click to choose. In Slices: double-click adds or removes a slice, drag moves it. Right-click for more." : "Drop a sound here, or click to choose one. Right-click for more."; d->liveWhen = [&h, l] { return h.p.importProgress (l) >= 0; };
        d->mouse = [&h, l, e, own, held, d] (const juce::MouseEvent& m, int w)
        {
            const float W = (float) d->getWidth() - 12, at = juce::jlimit (0.0f, 1.0f, ((float) m.x - 6) / W); const bool slices = e == eWitness && ! own && h.geti (layerS (l, sOpt)) == 1 && h.p.sound (l) != nullptr;
            if (w == 0) { *held = -1; if (m.mods.isPopupMenu()) { int hit = -1; if (slices) { const int n = h.st().nSlices[(size_t) l]; if (n == 0) hit = juce::jlimit (0, 15, (int) (at * 16)); for (int i = 0; i < n; ++i) if (h.st().slice[(size_t) l][(size_t) i] <= at) hit = i; } soundMenu (h, l, hit); return; } if (slices) for (int i = 0; i < h.st().nSlices[(size_t) l]; ++i) if (std::abs (h.st().slice[(size_t) l][(size_t) i] - at) * W < 5) *held = i; }
            else if (w == 1) { if (*held >= 0 && m.mouseWasDraggedSinceMouseDown()) h.p.moveSlice (l, *held, at); }
            else if (w == 2) { *held = -1; if (m.mods.isPopupMenu() || m.mouseWasDraggedSinceMouseDown()) return; if (h.p.importProgress (l) >= 0) { h.p.cancelImport (l); h.status = "Reading is cancelled."; } else if (e != eCodex && h.st().sound[(size_t) l] == 0 && h.st().nZones[(size_t) l] == 0) chooseSound (h, l); }
            else if (w == 3 && slices) h.p.toggleSlice (l, at);
        };
    }

    static constexpr float kPad = 12, kRow2 = 26;
    // ---- the option row of each engine, and its own tab's
    static void options (Panel& p, int l, int e, bool own)
    {
        Host& h = p.h; auto o = [l] (int i) { return layerS (l, sOpt + i); }; const float y = 35; const Col k = engineAccent (h, l); auto num = [&] (R r, int i, const char* n, float hi, const char* unit) { auto& q = p.add<Num> (r, o (i), n, k); q.lo = 0; q.hi = hi; const Str u (unit); q.fmt = [u] (float v) { return Str (juce::roundToInt (v)) + u; }; q.tip = n; };
        auto redial = [&h, l] (int c, int v) { h.change (c, (float) v); const int en = h.engineOf (l); for (int d = 0; d < kDials; ++d) { const auto& i = dialInfo (en, d, v); h.change (layerP (l, d), unwarp (i.def, i.lo, i.hi, i.centre)); } };
        switch (e)
        {
            case eRelic: if (! own) { p.menu (R (214, y, 120, 21), o (0), { "Gilded", "Tapestry", "Voice", "Mirror" }); p.menu (R (340, y, 120, 21), o (1), { "No loop", "Forward", "Ping-pong", "Freeze" }); } else { p.menu (R (214, y, 130, 21), o (4), { "Level", "Pan", "Tune", "Decay" }).prefix = "Curve: "; auto& a = p.add<Num> (R (350, y, 110, 21), o (2), "Odd", k); auto& b = p.add<Num> (R (466, y, 110, 21), o (3), "Even", k); for (auto* q : { &a, &b }) { q->lo = 0; q->hi = 100; q->fmt = [] (float v) { return Str (100 - juce::roundToInt (v)) + " %"; }; } } break;
            case eCodex: if (! own) { juce::StringArray t; std::vector<std::pair<int, Str>> hd; for (int i = 0; i < SpiritCodex::kTables; ++i) { if (i % 8 == 0) hd.push_back ({ i, SpiritCodex::familyName (i) }); t.add (SpiritCodex::tableName (i)); } hd.push_back ({ SpiritCodex::kTables, "Your own" }); for (int i : { (int) SpiritCodex::kDrawn, (int) SpiritCodex::kFromSound }) t.add (SpiritCodex::tableName (i)); auto& m = p.menu (R (214, y, 180, 21), t, [&h, c = o (0)] { const int v = h.geti (c); return v >= SpiritCodex::kDrawn ? v - SpiritCodex::kDrawn + SpiritCodex::kTables : v; }, [&h, c = o (0)] (int v) { h.change (c, (float) (v >= SpiritCodex::kTables ? v - SpiritCodex::kTables + SpiritCodex::kDrawn : v)); }); m.heads = hd; p.seg (R (400, y, 150, 21), o (1), { "Cross-fade", "Spectral" }); } else { p.menu (R (214, y, 150, 21), o (2), { "Off", "Bend", "Sync", "Fold", "FM" }).prefix = "Second: "; num (R (370, y, 100, 21), 6, "Amount", 100, " %"); auto& q = p.add<Num> (R (476, y, 74, 21), o (3), "FM x", k); q.lo = 1; q.hi = 8; q.fmt = [] (float v) { return Str (juce::jmax (1, juce::roundToInt (v))); }; } break;
            case eDust: if (! own) { p.seg (R (214, y, 160, 21), o (0), { "Position", "Random", "Note" }); p.seg (R (380, y, 90, 21), o (1), { "Free", "Synced" }); p.menu (R (476, y, 104, 21), o (5), { "No horde", "Curious", "Mischief", "Panic", "Fury", "Joy" }); } else { p.seg (R (214, y, 200, 21), o (2), { "Bell", "Flat", "Pluck", "Swell" }); num (R (420, y, 78, 21), 3, "Hold", 100, " %"); num (R (504, y, 78, 21), 4, "Skew", 100, " %");
                auto& f = p.menu (R (214, y + kRow2, 130, 21), o (6), { "No grain filter", "Low pass", "Band pass", "High pass" }); f.tip = "A filter for every grain on its own.";
                auto& c = p.add<Num> (R (350, y + kRow2, 130, 21), o (7), "Cutoff", k); c.lo = -50; c.hi = 50; c.fmt = [] (float v) { const double hz = 1000.0 * std::pow (2.0, (double) v / 12.5); return hz < 1000 ? Str (juce::roundToInt (hz)) + " Hz" : Str (hz / 1000.0, 1) + " kHz"; }; c.tip = "Where the grain filter sits.";
                auto& sc = p.add<Num> (R (486, y + kRow2, 104, 21), o (8), "Scatter", k); sc.lo = 0; sc.hi = 100; sc.fmt = [] (float v) { return Str (juce::roundToInt (v)) + " %"; }; sc.tip = "How far each grain's cutoff strays, up to three octaves either way."; } break;
            case eIron: if (! own) { auto& x = p.menu (R (214, y, 92, 21), o (5), { "Struck", "Bowed", "Scraped" }); x.arrows = false; x.tip = "Struck once, bowed while the key is down, or scraped. With bowed and scraped, Hardness is the pressure and Noise the roughness."; p.menu (R (312, y, 112, 21), o (1), list (kIronMaterial, kIronMaterials)); p.seg (R (430, y, 192, 21), o (2), { "Mallet", "Stick", "Hammer", "Hand" }); } else { p.seg (R (214, y, 200, 21), o (0), { "Bar", "Plate", "Drum", "Bell" }); auto& q = p.add<Num> (R (420, y, 88, 21), o (4), "Side 1 :", k); q.lo = 0; q.hi = 20; q.fmt = [] (float v) { return Str (1 + v * 0.1f, 1); }; p.toggle (R (514, y, 70, 21), "Rings on", o (3)); } break;
            case eStrings: if (! own) { p.seg (R (214, y, 150, 21), { "Plucked", "Bowed" }, [&h, o] { return h.geti (o (0)); }, [redial, o] (int v) { redial (o (0), v); }); p.seg (R (372, y, 160, 21), o (4), { "Down", "Up", "Turns" }); auto& bx = p.menu (R (538, y, 84, 21), o (6), { "Wood", "Skin", "Gourd" }); bx.arrows = false; bx.tip = "What the body of the instrument is made of."; } else { p.seg (R (214, y, 190, 21), o (1), { "Gut", "Steel", "Nylon", "Wire" }); p.toggle (R (410, y, 64, 21), "Two", o (2)).tip = "Two strings side by side."; num (R (480, y, 66, 21), 3, "By", 100, " ct"); p.toggle (R (552, y, 40, 21), "Ring", o (5)); } break;
            case eBreath: if (! own) { p.seg (R (214, y, 170, 21), { "Reed", "Lips", "Flute" }, [&h, o] { return h.geti (o (0)); }, [redial, o] (int v) { redial (o (0), v); }); p.menu (R (392, y, 120, 21), o (1), { "Tongued", "Slurred", "Breath" }); auto& v = p.add<Num> (R (518, y, 104, 21), o (5), "Vib", k); v.lo = -50; v.hi = 50; v.fmt = [] (float x) { return Str (5.3 * std::pow (2.0, (double) x / 50.0), 1) + " Hz"; }; v.tip = "How fast the vibrato goes. Its depth is the Vibrato dial."; } else { p.seg (R (214, y, 150, 21), o (2), { "1st", "2nd", "3rd", "4th" }).tip = "Overblow: the register it speaks in."; num (R (372, y, 90, 21), 3, "Tip", 100, " %"); num (R (468, y, 90, 21), 4, "Mass", 100, " %"); } break;
            case eChoir: { const juce::StringArray vow { "I", "E", "A", "O", "U" }; if (! own) { p.note (R (214, y, 34, 21), "From", col (T().muted), 11); p.seg (R (244, y, 130, 21), o (1), vow); p.note (R (384, y, 20, 21), "to", col (T().muted), 11); p.seg (R (402, y, 130, 21), o (2), vow); auto& st = p.menu (R (538, y, 84, 21), o (5), { "Sung", "Chant", "Wail" }); st.arrows = false; st.tip = "Sung; a low throat chant; a desert wail that scoops and turns."; } else { p.seg (R (214, y, 170, 21), o (0), { "Bass", "Tenor", "Alto", "High" }); p.menu (R (390, y, 76, 21), o (3), { "Soft", "Hard", "Breath" }).arrows = false; p.menu (R (470, y, 76, 21), o (4), { "Soft end", "Breath", "Cut" }).arrows = false; auto& c = p.menu (R (550, y, 72, 21), o (6), { "Plain", "Pah", "Tah", "Kah", "Mixed" }); c.arrows = false; c.tip = "A consonant at the start of every note. Plain: the vowel alone."; } break; }
            case eFlame: if (! own) { juce::StringArray a; for (int i = 0; i < SpiritFlame::kAlgos; ++i) a.add ("Algorithm " + Str (i + 1) + " of " + Str ((int) SpiritFlame::kAlgos)); { const int l = h.layer, c = o (0); p.menu (R (214, y, 170, 21), a, [&h, c] { return h.geti (c); }, [&h, l] (int v) { pickAlgorithm (h, l, v); h.remake(); }); } p.toggle (R (392, y, 90, 21), "Phase reset", o (3)); } else for (int q = 0; q < 4; ++q) { juce::StringArray w; for (int i = 0; i < SpiritFlame::kWaves; ++i) w.add (SpiritFlame::waveName (i)); const int c = o (q < 2 ? 1 : 2), sh = (q & 1) * 3; p.menu (R (214 + 95.0f * (float) q, y, 92, 21), w, [&h, c, sh] { return h.geti (c) >> sh & 7; }, [&h, c, sh] (int v) { h.change (c, (float) ((h.geti (c) & ~(7 << sh)) | v << sh)); }).arrows = false; } break;
            case eIdol:
            {
                const int bd = idolBody (h, l);
                if (! own)
                {
                    juce::StringArray names_; for (int i = 0; i < body::kBodies; ++i) names_.add (body::kName[i]);
                    auto& m = p.menu (R (214, y, 160, 21), names_, [&h, l] { return idolBody (h, l); }, [&h, c = o (4)] (int v) { h.change (c, (float) v); h.remake(); }); m.arrows = false;
                    m.tip = "What makes the sound: the two oscillators, or one voice of Springald or of Deadfall played by the same twelve dials. A change is heard from the next note.";
                    if (bd == 0) { num (R (380, y, 90, 21), 3, "Start", 100, " %"); num (R (476, y, 90, 21), 2, "FM", 100, " %"); num (R (572, y, 78, 21), 5, "Fold", 100, " %"); }
                }
                else if (bd == 0) { p.toggle (R (214, y, 100, 21), "Sync 2 to 1", o (0)); p.toggle (R (320, y, 60, 21), "Ring", o (1)); num (R (386, y, 110, 21), 2, "FM 2 to 1", 100, " %"); }
                else p.note (R (214, y, 380, 21), "Sync, Ring and FM belong to the oscillators.", col (T().muted), 11);
                break;
            }
            case eWitness: if (! own) { p.menu (R (214, y, 130, 21), o (1), { "Forward", "Reverse", "Ping-pong" }); p.toggle (R (350, y, 60, 21), "Loop", o (2)); p.seg (R (416, y, 140, 21), o (4), { "Grains", "Smooth" }).tip = "How Stretch is done. Grains: short overlapping pieces. Smooth: a phase vocoder, cleaner on held tones."; } else { p.seg (R (214, y, 180, 21), o (0), { "Keys", "Slices", "Drums" }); p.menu (R (400, y, 130, 21), o (3), { "No round", "In turn", "Random" }); } break;
            case eGeiger: if (! own) { p.seg (R (214, y, 260, 21), o (0), { "Classic", "Scintillator", "Alarm" }).tip = "What each count sounds like: a click, a falling chirp, or clicks with a beeper that quickens as the source gets closer."; auto& t = p.menu (R (482, y, 140, 21), o (1), { "off", "1/4", "1/8", "1/8 triplet", "1/16", "1/32", "1/16 triplet" }); t.prefix = "Tempo: "; t.tip = "Off: counts come at random. A note value: they click in time with the host's tempo."; } break;
            case eNoise: if (! own) p.seg (R (214, y, 370, 21), o (0), { "Colours", "Tape", "Vinyl", "Space", "Sand" }).tip = "What kind of noise. Grain is dirt in Colours, dropouts on Tape, crackle on Vinyl, sparkles in Space and how many grains fall in Sand; Movement is swells, flutter, the turning swish, the wandering wind or gusts."; break;
            case eLegion:                                                       // Source: the models by group, one step back and one on beside them; the dials keep their places, so that models can be compared
            if (own)                                                            // the Models tab: the low-pass gate
            {
                p.seg (R (214, y, 150, 21), o (1), { "No gate", "Ping", "Held" }).tip = "A low-pass gate on the model: Ping plucks it on every hit, Held opens it while the key is down.";
                for (int i = 0; i < 2; ++i) { auto& q = p.add<Num> (R (372 + 112.0f * (float) i, y, 106, 21), o (2 + i), i == 0 ? "Decay" : "Colour", k); q.lo = -50; q.hi = 50; q.fmt = [] (float v) { return Str (juce::roundToInt (v + 50)) + " %"; }; q.tip = i == 0 ? "How long the gate takes to close." : "How bright the gate lets the model through."; }
                break;
            }
            else
            {
                std::vector<int> order; juce::StringArray t; std::vector<std::pair<int, Str>> hd; for (int k = 0; k < kModelGroups; ++k) for (int i = 0; i < kModels; ++i) if (modelGroup (i) == k) { if (hd.empty() || hd.back().second != kModelGroup[k].name) hd.push_back ({ (int) order.size(), kModelGroup[k].name }); order.push_back (i); t.add (kModel[i].name); }      // family by family, whatever their numbers are
                auto place = [&h, c = o (0), order] { const int m = h.geti (c); for (int i = 0; i < (int) order.size(); ++i) if (order[(size_t) i] == m) return i; return 0; }; auto go = [&h, c = o (0), order, place] (int by) { h.change (c, (float) order[(size_t) ((place() + by + kModels) % kModels)]); h.remake(); };
                p.button (R (214, y, 24, 21), "<", [go] { go (-1); }).tip = "The model before."; auto& m = p.menu (R (242, y, 200, 21), t, place, [&h, c = o (0), order] (int v) { h.change (c, (float) order[(size_t) v]); h.remake(); }); m.heads = hd; m.arrows = false; m.tip = "The model. The first three dials on Source change with it."; p.button (R (446, y, 24, 21), ">", [go] { go (1); }).tip = "The next model.";
                const int mi = modelIndex (h.get (o (0))); for (int i = 0; i < 2; ++i) if (const char* n = legionExtra (mi, i)) { auto& q = p.add<Num> (R (214 + 138.0f * (float) i, y + kRow2, 132, 21), o (4 + i), n, k); q.lo = -50; q.hi = 50; q.fmt = [] (float v) { return Str (juce::roundToInt (v + 50)) + " %"; }; q.tip = Str (n) + ": this model's own control. 50 % is the model as it was."; }
                break;
            }
            default: break;
        }
    }

    static float levelOf (float);
    static std::vector<Panel::Tab> spiritTabs (Host& h)
    {
        const int l = h.layer, e = h.engineOf (l); const Col k = engineAccent (h, l); if (e >= kEngines) return { { "Empty layer", k } }; const char* own = e == eBreath ? kBreathTab[juce::jlimit (0, 2, h.mode (l))] : kOwnTab[e]; return { { "Source", k }, { own, k }, { "Amp", k }, { "Unison", k, 0, [&h, l] { return h.geti (layerP (l, lUniVoices)) > 1; } }, { "Mix", k }, { "Notes", k }, { "Sub", k, 0, [&h, l] { return h.get (layerS (l, sSub)) > 0; } } };
    }
    static CurveBox& envBox (Panel& p, R r, int e, Col k)
    {
        Host& h = p.h; auto pic = [&h, e] (R q) { return EnvPic (envOf (h, e, h.layer), q); }; auto& c = p.add<CurveBox> (r, 8, [&h, e] { return widen (h.st().env[(size_t) e]); }, [&h, e] (const CurveBox::C& x) { h.edit ([&] (State& s) { narrow (x, s.env[(size_t) e]); }); }, k); auto* cb = &c; c.drawn = [&h, e] { return h.st().env[(size_t) e].n > 1; }; c.clearName = "Back to the dials"; c.clear = [&h, e] { h.edit ([e] (State& s) { s.env[(size_t) e].n = 0; }); };
        c.first = [&h, e] { const auto s = envOf (h, e, h.layer); CurveBox::C o; const EnvPic q (s, R (0, 0, 1, 1)); o.n = 4; o.p[0] = { 0, 0, s.curve }; o.p[1] = { juce::jmax (0.01f, q.x[2]), 1, s.curve }; o.p[2] = { juce::jmax (0.02f, q.x[4]), s.sustain, s.curve }; o.p[3] = { 1, 0, 0 }; return o; }; c.tip = "Drag its points, or double-click to draw this envelope by hand.";
        c.path = [pic] (R q) { return pic (q).path(); }; c.points = [&h, pic, e, cb] (R q, P2* at) { int n = 0; for (int i = 0; i < juce::jmin (8, h.v.cursors); ++i) { const auto& c2 = h.v.env[(size_t) e][(size_t) i]; if (c2.y <= 0.0005f) { if (i == 0) return 0; continue; } at[n++] = cb->drawn() ? P2 (q.getX() + c2.x * q.getWidth(), q.getBottom() - c2.y * q.getHeight()) : pic (q).dot (c2); } return n; };
        c.under = [pic, cb, k] (G& g, R q) { if (cb->drawn()) return; const auto n = pic (q); const float s = cb->hot ? 1.0f : 0.7f; for (float at : { 2.0f, 4.0f, 5.0f }) { g.setColour (col (T().inset)); const auto d = n.at (juce::jmin (at, 5.0f) - 0.0001f); g.fillEllipse (R (6.4f, 6.4f).withCentre (d)); g.setColour (k.withAlpha (s)); g.drawEllipse (R (6.4f, 6.4f).withCentre (d), 1.3f); } };
        auto grab = std::make_shared<std::array<float, 4>>(); c.setMouseCursor (juce::MouseCursor::NormalCursor);      // the three points move the dials: attack; decay and sustain; release and sustain
        c.handles = [&h, pic, e, cb, grab] (const juce::MouseEvent& m, int what)
        {
            auto& q = *grab; const int l = h.layer, cs[4] = { e ? envP (e, nA) : layerP (l, lA), e ? envP (e, nD) : layerP (l, lD), e ? envP (e, nR) : layerP (l, lR), e ? envP (e, nS) : layerP (l, lS) };
            if (what == 0) { q[0] = -1; const auto n = pic (cb->area()); float best = 12; for (int i = 0; i < 3; ++i) if (const float d = n.at ((i == 0 ? 2.0f : 3.0f + (float) i) - 0.0001f).getDistanceFrom (m.position); d < best) { best = d; q[0] = (float) i; } if (q[0] < 0) return false; const int i = (int) q[0]; q[1] = normOf (control (cs[i]), h.get (cs[i])); q[2] = h.get (cs[3]); h.touched = cs[i]; h.p.begin (cs[i]); if (i > 0) h.p.begin (cs[3]); return true; }
            if (q[0] < 0) return false; const int i = (int) q[0]; if (what == 2) { h.p.end (cs[i]); if (i > 0) h.p.end (cs[3]); q[0] = -1; return true; } const float fine = m.mods.isShiftDown() ? 0.1f : 1.0f; h.p.setValue (cs[i], valueOf (control (cs[i]), q[1] + (float) m.getDistanceFromDragStartX() * (i == 2 ? -fine : fine) / 260)); if (i > 0) h.p.setValue (cs[3], q[2] - (float) m.getDistanceFromDragStartY() * fine / cb->area().getHeight() * 100);
            h.status = h.destName (cs[i]) + ": " + show (h.get (cs[i]), control (cs[i]).unit, control (cs[i]).decimals, false) + (i > 0 ? ", sustain " + show (h.get (cs[3]), "%", 0, false) : Str()); return true;
        };
        c.top = kHead + 1; c.name = [&h, e] { return e == 0 ? "Layer " + Str (h.layer + 1) + " amp" : h.rowsFrom (mEnv1 + e) == 0 ? Str ("Free") : "Moves " + Str (h.rowsFrom (mEnv1 + e)); };
        c.says = [&h, e, cb] { if (cb->drawn()) return "drawn, " + Str (h.st().env[(size_t) e].n) + " points"; const auto s = envOf (h, e, h.layer); auto t = [] (float v) { return v < 1 ? Str (juce::roundToInt (v * 1000)) + "ms" : Str (v, v < 10 ? 2 : 1) + "s"; }; return t (s.attack) + " " + t (s.decay) + " " + Str (juce::roundToInt (s.sustain * 100)) + "% " + t (s.release); };
        return c;
    }

    // ---- the three things drawn by hand: Codex's own table, Relic's curve over the partials, Flame's envelope for each operator
    static int drawnFrame (Host& h, int l) { return juce::jlimit (0, 7, juce::roundToInt (h.get (layerP (l, 0)) * 7.0f)); }      // the one the Frame dial stands nearest
    static void drawnShape (std::array<float, 64>& f, int kind)
    {
        for (int i = 0; i < 64; ++i) { const float u = ((float) i + 0.5f) / 64.0f; f[(size_t) i] = kind == 0 ? std::sin (6.2831853f * u) : kind == 1 ? (u < 0.25f ? 4 * u : u < 0.75f ? 2 - 4 * u : 4 * u - 4) : kind == 2 ? 1 - 2 * u : u < 0.5f ? 1.0f : -1.0f; }
    }
    static R drawnArea (R r) { return r.reduced (12, 6).withTrimmedTop (22).withTrimmedBottom (58); }
    static R drawnThumb (R r, int k) { const R s = r.reduced (12, 8); const float w = (s.getWidth() - 7 * 5) / 8; return R (s.getX() + (w + 5) * (float) k, s.getBottom() - 46, w, 46); }
    static void drawnEditor (Panel& p, R where, int l)
    {
        Host& h = p.h; const Col k = own_ (h, l);
        auto& d = p.display (where, [&h, l, k] (G& g, R r)
        {
            const int cur = drawnFrame (h, l); const R a = drawnArea (r);
            auto line_ = [&h, l] (int f, R q) { juce::Path path; const auto& v = h.st().drawn[(size_t) l][(size_t) f]; for (int i = 0; i < 64; ++i) { const P2 at (q.getX() + q.getWidth() * ((float) i + 0.5f) / 64.0f, q.getCentreY() - juce::jlimit (-1.0f, 1.0f, v[(size_t) i]) * q.getHeight() * 0.5f); if (i == 0) path.startNewSubPath (at); else path.lineTo (at); } return path; };
            g.setColour (col (Scr().line2, 0.7f)); g.fillRect (R (a.getX(), a.getCentreY(), a.getWidth(), 0.8f)); for (int i = 0; i <= 8; ++i) g.fillRect (R (a.getX() + a.getWidth() * (float) i / 8, a.getY(), 0.5f, a.getHeight()));
            g.setColour (k); g.strokePath (line_ (cur, a), juce::PathStrokeType (1.8f));
            for (int f = 0; f < 8; ++f) { const R q = drawnThumb (r, f); g.setColour (col (T().inset)); g.fillPath (tile (q, 3)); g.setColour (f == cur ? k : col (Scr().line2)); g.strokePath (tile (q, 3), juce::PathStrokeType (f == cur ? 1.6f : 0.8f)); g.setColour (f == cur ? k : col (Scr().text2)); g.strokePath (line_ (f, q.reduced (4, 7)), juce::PathStrokeType (1.1f)); text (g, Str (f + 1), q.reduced (4, 2), mono (9.0f), col (Scr().muted), Just::topLeft); }
            bool empty = true; for (const auto& f : h.st().drawn[(size_t) l]) for (float v : f) empty = empty && std::abs (v) < 1.0e-4f;
            if (empty) text (g, "Draw one cycle with the mouse. Right-click for shapes to start from.", a.withHeight (22), plex (11.5f), col (Scr().muted), Just::centred);
        });
        d.head = "Your table, drawn by hand"; d.says = [&h, l] { return "frame " + Str (drawnFrame (h, l) + 1) + " of 8"; }; d.tip = "Draw the frame the Frame dial is on. Click a small frame to go to it. Right-click for shapes, smoothing and copying.";
        auto seen = std::make_shared<int> (-1); d.liveWhen = [&h, l, seen] { const int now = drawnFrame (h, l); const bool moved = now != *seen; *seen = now; return moved; };
        struct Pen { bool down = false, all = false; int at = 0; float v = 0; }; auto pen = std::make_shared<Pen>(); auto* dp = &d;
        d.mouse = [&h, l, pen, dp] (const juce::MouseEvent& m, int w)
        {
            const R r = dp->getLocalBounds().toFloat(), a = drawnArea (r); const size_t n = (size_t) l;
            if (w == 2) { if (pen->down) h.audition(); pen->down = false; return; }
            if (w == 0 && m.mods.isPopupMenu())
            {
                juce::PopupMenu menu; const int f = drawnFrame (h, l); juce::Component::SafePointer<juce::Component> safe (dp);
                auto shaped = [&h, n, f, safe] (int kind) { if (safe == nullptr) return; h.edit ([&] (State& s) { drawnShape (s.drawn[n][(size_t) f], kind); }); safe->repaint(); };
                menu.addSectionHeader ("Frame " + Str (f + 1)); static const char* const nm[] = { "Sine", "Triangle", "Saw", "Square" }; for (int i = 0; i < 4; ++i) menu.addItem (nm[i], [shaped, i] { shaped (i); });
                menu.addItem ("Smooth it", [&h, n, f, safe] { if (safe == nullptr) return; h.edit ([&] (State& s) { const auto was = s.drawn[n][(size_t) f]; for (int i = 0; i < 64; ++i) s.drawn[n][(size_t) f][(size_t) i] = 0.25f * was[(size_t) ((i + 63) & 63)] + 0.5f * was[(size_t) i] + 0.25f * was[(size_t) ((i + 1) & 63)]; }); safe->repaint(); });
                menu.addSeparator(); menu.addItem ("Copy this frame to all eight", [&h, n, f, safe] { if (safe == nullptr) return; h.edit ([&] (State& s) { const auto one = s.drawn[n][(size_t) f]; for (auto& q : s.drawn[n]) q = one; }); safe->repaint(); });
                menu.addItem ("Clear all eight", [&h, n, safe] { if (safe == nullptr) return; h.edit ([&] (State& s) { for (auto& q : s.drawn[n]) q.fill (0); }); safe->repaint(); });
                menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (dp).withParentComponent (h.root).withMousePosition()); return;
            }
            if (m.mods.isPopupMenu()) return;
            if (w == 0) { pen->down = false; for (int f = 0; f < 8; ++f) if (drawnThumb (r, f).contains (m.position)) { h.change (layerP (l, 0), (float) f / 7.0f); return; } if (! a.expanded (8).contains (m.position)) return; pen->all = true; for (const auto& f : h.st().drawn[n]) for (float v : f) pen->all = pen->all && std::abs (v) < 1.0e-4f; pen->down = true; }      // the first stroke of an empty table goes into all eight frames
            if (! pen->down || (w != 0 && w != 1)) return;
            const int i = juce::jlimit (0, 63, (int) ((m.position.x - a.getX()) / a.getWidth() * 64)); const float v = juce::jlimit (-1.0f, 1.0f, (a.getCentreY() - m.position.y) / (a.getHeight() * 0.5f));
            const int from = w == 0 ? i : pen->at; const float was = w == 0 ? v : pen->v; pen->at = i; pen->v = v; const int f = drawnFrame (h, l); const bool all = pen->all;
            h.edit ([&] (State& s) { const int lo = juce::jmin (from, i), hi = juce::jmax (from, i); for (int q = lo; q <= hi; ++q) { const float y = i == from ? v : was + (v - was) * (float) (q - from) / (float) (i - from); if (all) for (auto& fr : s.drawn[n]) fr[(size_t) q] = y; else s.drawn[n][(size_t) f][(size_t) q] = y; } });
            h.status = "Sample " + Str (i + 1) + " of 64, at " + Str (juce::roundToInt (v * 100)) + " %.";
        };
    }
    static juce::Path relicShape (const CurveBox::C& c, R r)      // as SpiritRelic reads it
    {
        juce::Path p; for (int i = 0; i <= 160; ++i)
        {
            const float x = (float) i / 160.0f; int k = 0; while (k + 1 < c.n && c.p[(size_t) k + 1].x <= x) ++k; float y = c.p[(size_t) k].y;
            if (k + 1 < c.n && x > c.p[(size_t) k].x) { const auto& a = c.p[(size_t) k]; const auto& b = c.p[(size_t) k + 1]; float t = (x - a.x) / juce::jmax (1.0e-5f, b.x - a.x); t = std::pow (t, std::pow (2.0f, -2.0f * juce::jlimit (-1.0f, 1.0f, a.bend))); y = a.y + (b.y - a.y) * t; }
            const P2 q (r.getX() + x * r.getWidth(), r.getBottom() - juce::jlimit (0.0f, 1.0f, y) * r.getHeight()); if (i == 0) p.startNewSubPath (q); else p.lineTo (q);
        }
        return p;
    }
    static void relicCurve (Panel& p, R where, int l)
    {
        Host& h = p.h; const size_t n = (size_t) l;
        auto& c = p.add<CurveBox> (where, 16, [&h, n] { return widen (h.st().layerCurve[n]); }, [&h, n] (const CurveBox::C& x) { h.edit ([&] (State& s) { narrow (x, s.layerCurve[n]); }); }, own_ (h, l));
        c.centre = true; c.top = kHead + 1; c.saysCol = col (Scr().text2); c.drawn = [&h, n] { return h.st().layerCurve[n].n > 0; }; c.clear = [&h, n] { h.edit ([n] (State& s) { s.layerCurve[n].n = 0; }); };
        c.first = [] { CurveBox::C o; o.n = 2; o.p[0] = { 0, 0.5f, 0 }; o.p[1] = { 1, 0.5f, 0 }; return o; }; c.path = [] (R q) { juce::Path z; z.startNewSubPath (q.getX(), q.getCentreY()); z.lineTo (q.getRight(), q.getCentreY()); return z; }; c.shape = relicShape;
        c.name = [&h, l, tight = where.getWidth() < 300] { static const char* const to[] = { "level", "pan", "tune", "decay" }; return Str (tight ? "Partials' " : "Your curve: each partial's ") + to[juce::jlimit (0, 3, h.geti (layerS (l, sOpt + 4)))]; };
        c.says = [&h, l, n] { static const char* const means[] = { "up +12 dB, down to silent", "up right, down left", "3 semitones up or down", "below the middle fades" }; return h.st().layerCurve[n].n > 0 ? Str (means[juce::jlimit (0, 3, h.geti (layerS (l, sOpt + 4)))]) : Str ("double-click to draw"); };
        c.behind = [] (G& g, R q) { for (int o = 0; o <= 8; ++o) { const float x = q.getX() + q.getWidth() * (float) o / 9.0f; g.setColour (col (Scr().line2, 0.5f)); g.fillRect (R (x, q.getY(), 0.6f, q.getHeight())); text (g, "x" + Str (1 << o), R (x + 3, q.getBottom() - 13, 34, 12), mono (9.0f), col (Scr().muted)); } };
        c.tip = "Across: the partials, by how far above the note they are. The middle changes nothing. Double-click adds or removes a point, drag a line to bend it.";
    }
    static float flameAt (const CurveBox::C& c, float x)      // the level SpiritFlame gives that far along the box, the key let go at the hold point
    {
        Curve<8> e; narrow (c, e); if (e.n >= 3 && x > e.p[(size_t) e.n - 2].x) { const float up = SpiritFlame::envSeconds (e.p[(size_t) e.n - 2].x); return SpiritFlame::envLevel (e, SpiritFlame::envSeconds (x), up, e.p[(size_t) e.n - 2].y); }
        return SpiritFlame::envLevel (e, SpiritFlame::envSeconds (x), -1.0f, 0.0f);
    }
    static void flameEnvelopes (Panel& p, R where, int l, bool square = false)      // square: two by two
    {
        Host& h = p.h; const size_t n = (size_t) l; const float w = where.getWidth() / (square ? 2.0f : 4.0f), t = square ? (where.getHeight() + 4) / 2 : where.getHeight();
        for (int o = 0; o < 4; ++o)
        {
            const size_t q = (size_t) o;
            auto& c = p.add<CurveBox> (square ? R (where.getX() + w * (float) (o % 2), where.getY() + t * (float) (o / 2), w - (o % 2 ? 0.0f : 4.0f), t - 4) : R (where.getX() + w * (float) o, where.getY(), w - (o < 3 ? 4.0f : 0.0f), t), 8, [&h, n, q] { return widen (h.st().opEnv[n][q]); }, [&h, n, q] (const CurveBox::C& x) { h.edit ([&] (State& s) { narrow (x, s.opEnv[n][q]); }); }, own_ (h, l));
            c.top = kHead + 1; c.saysCol = col (Scr().text2); c.freeEnd = true; c.head = "Op " + Str (o + 1); c.drawn = [&h, n, q] { return h.st().opEnv[n][q].n > 0; }; c.clearName = "Back to always full"; c.clear = [&h, n, q] { h.edit ([n, q] (State& s) { s.opEnv[n][q].n = 0; }); };
            c.first = [] { CurveBox::C e; e.n = 4; e.p[0] = { 0, 0, 0 }; e.p[1] = { 0.12f, 1, 0 }; e.p[2] = { 0.5f, 0.6f, 0 }; e.p[3] = { 0.64f, 0, 0 }; return e; }; c.path = [] (R z) { juce::Path t; t.startNewSubPath (z.getX(), z.getY()); t.lineTo (z.getRight(), z.getY()); return t; };
            c.shape = [] (const CurveBox::C& e, R z) { juce::Path t; const float from = e.p[0].x, to = e.p[(size_t) juce::jmax (0, e.n - 1)].x; for (int i = 0; i <= 120; ++i) { const float x = from + (to - from) * (float) i / 120.0f; const P2 at (z.getX() + x * z.getWidth(), z.getBottom() - juce::jlimit (0.0f, 1.0f, flameAt (e, x)) * z.getHeight()); if (i == 0) t.startNewSubPath (at); else t.lineTo (at); } return t; };
            c.under = [&h, n, q] (G& g, R z) { const auto& e = h.st().opEnv[n][q]; if (e.n < 3) return; const float x = z.getX() + z.getWidth() * e.p[(size_t) e.n - 2].x; g.setColour (col (Scr().muted, 0.6f)); for (float y = z.getY(); y < z.getBottom(); y += 6) g.fillRect (R (x - 0.4f, y, 0.8f, 3)); };
            c.says = [&h, n, q] { const auto& e = h.st().opEnv[n][q]; if (e.n == 0) return Str ("full"); const float last = SpiritFlame::envSeconds (e.p[(size_t) e.n - 1].x), at = e.n >= 3 ? last - SpiritFlame::envSeconds (e.p[(size_t) e.n - 2].x) : last; auto t = [] (float v) { return v < 1 ? Str (juce::roundToInt (v * 1000)) + " ms" : Str (v, 1) + " s"; }; return (e.n >= 3 ? "rel " : "") + t (at); };
            c.tip = "This operator's level over time, up to 10 s. Double-click to draw it. With three points or more the key is held at the dashed line, and the last stretch is the release.";
        }
    }

    static void spirit (Panel& p, int tab)
    {
        Host& h = p.h; const int l = h.layer, e = h.engineOf (l); const Col k = engineAccent (h, l), m = col (T().muted);
        if (e >= kEngines) { auto& b = p.button (R ((float) p.getWidth() / 2 - 100, (float) p.getHeight() / 2 - 20, 200, 40), "+ Choose an engine", [&h, &p, l] { openEnginePicker (h, p, l); }); b.dashed = true; b.px = 13; return; }
        const float Wd = (float) p.getWidth(), in = Wd - 2 * kPad, cy = (float) p.getHeight() - 68;
        const int lm = e == eLegion ? modelIndex (h.get (layerS (l, sOpt))) : 0; const float top = (e == eDust && tab == 1) || (e == eLegion && tab == 0 && (legionExtra (lm, 0) != nullptr || legionExtra (lm, 1) != nullptr)) ? 80 + kRow2 : 80;
        const bool byHand = e == eCodex && tab == 0 && h.geti (layerS (l, sOpt)) == SpiritCodex::kDrawn; p.lamp (Wd - kPad - 198, 25, [&h, l] { return ! h.on (layerP (l, lMute)); }, [&h, l] (bool o) { h.change (layerP (l, lMute), o ? 0.0f : 1.0f); }, k).tip = "On: this layer sounds."; auto& name = p.button (R (Wd - kPad - 184, 12, 184, 26), "", [&h, &p, l] { openEnginePicker (h, p, l); }); name.tip = "Click to choose another engine."; name.icon = [&h, l, e, k] (G& g, R r, Col) { text (g, Str (l + 1), r.withTrimmedLeft (10), mono (12), k); text (g, Str (names::engine[e]), r.withTrimmedLeft (24), plex (13.5f, 2), col (T().text)); text (g, kEngineKind[e], r.withTrimmedRight (22), plex (11.5f), col (T().muted), Just::centredRight); juce::Path t; const P2 d (r.getRight() - 11, r.getCentreY()); t.addTriangle (d.x - 3.4f, d.y - 2, d.x + 3.4f, d.y - 2, d.x, d.y + 2.4f); g.setColour (col (T().muted)); g.fillPath (t); };
        auto six = [&] (std::vector<std::pair<int, Str>> d, float r) { const float w = in / (float) d.size(); for (size_t i = 0; i < d.size(); ++i) p.dial (d[i].first, kPad + w * ((float) i + 0.5f), cy, r, d[i].second, k); }; const R big (kPad, top, in, cy - 38 - top); const float oy = 47;
        if (tab < 2) { const size_t first = p.kids.size(); options (p, l, e, tab == 1); for (size_t i = first; i < p.kids.size(); ++i) p.kids[i]->setBounds (p.kids[i]->getBounds().translated ((int) kPad - 214, (int) oy - 35).withHeight (24)); auto picture = [&] (R where) { auto stage = std::make_shared<Stage>(); stage->L.owner (&h); auto& pic = p.display (where, [&h, l, tab, stage] (G& g, R r) { drawSpirit (g, r, h, l, tab == 1, *stage); }); pic.lit = true; pic.liveWhen = [&h, l, stage] { return stage->wakes (h, l); }; if (CabalProcessor::takesSound (e)) soundHands (p, l, e, tab == 1); };
            if (byHand) drawnEditor (p, big, l);
            else if (tab == 1 && (e == eRelic || e == eFlame)) { const float up = std::round (big.getHeight() * (e == eRelic ? 0.46f : 0.40f)); picture (big.withHeight (up)); const R low = big.withTrimmedTop (up + 6); if (e == eRelic) relicCurve (p, low, l); else flameEnvelopes (p, low, l); }
            else if (tab == 0 && h.p.desk.toy) { p.add<BigToy> (big, l); if (! CABAL_BENCH) p.add<ModulePill> (R (kPad + 6, top + 6, 184, 22), l, -1); }      // the bench has the presets in its header else picture (big);
            if (tab == 0 && ! byHand) p.seg (R (kPad + in - 110, oy + 1, 110, 21), { "Inside", "Toy" }, [&h] { return h.p.desk.toy; }, [&h] (int v) { h.p.desk.toy = v; h.remake(); }).tip = "The engine as a toy to drag, or what happens inside it."; for (int d = 0; d < 6; ++d) { const auto& i = dialInfo (e, d + 6 * tab, h.mode (l)); const int bd = e == eIdol ? idolBody (h, l) : 0; auto& q = p.dial (layerP (l, d + 6 * tab), kPad + in / 6 * ((float) d + 0.5f), cy, 22, bd > 0 ? Str (body::dialName (bd, d + 6 * tab)) : Str (i.name), k, &i); if (bd > 0) q.tip = body::dialTip (bd, d + 6 * tab); } return; }
        switch (tab)
        {
            case 2: p.toggle (R (kPad, oy, 78, 24), "In beats", layerS (l, sAmpSync)); p.toggle (R (kPad + 84, oy, 60, 24), "Loop", layerS (l, sAmpLoop)); envBox (p, big, 0, own_ (h, l)).name = [] { return Str ("How this layer opens and closes"); }; six ({ { layerS (l, sDelay), "Delay" }, { layerP (l, lA), "Attack" }, { layerS (l, sHold), "Hold" }, { layerP (l, lD), "Decay" }, { layerP (l, lS), "Sustain" }, { layerP (l, lR), "Release" }, { layerS (l, sCurve), "Curve" }, { layerS (l, sVel), "Velocity" } }, 20); break;
            case 3: p.display (big, [&h, l] (G& g, R r) { const int n = juce::jlimit (1, 8, h.geti (layerP (l, lUniVoices))); const float det = h.moved (layerP (l, lUniDetune)), wide = h.moved (layerP (l, lUniWidth)) * 0.01f, bl = h.moved (layerP (l, lUniBlend)) * 0.01f, loud = h.sounding ? juce::jlimit (0.0f, 1.0f, 1 + juce::Decibels::gainToDecibels (h.v.layerLevel[(size_t) l], -48.0f) / 48) : 0; const auto b = r.reduced (40, 20); g.setColour (col (Scr().line2)); g.fillRect (R (b.getCentreX(), b.getY(), 0.8f, b.getHeight())); for (int i = 0; i < n; ++i) { const float q = n == 1 ? 0.0f : 2.0f * (float) i / (float) (n - 1) - 1, y = n == 1 ? 0.0f : (i % 2 ? 1.0f : -1.0f) * wide * std::abs (q); const bool mid = std::abs (q) < 1.01f / (float) n; const float a = n == 1 || mid ? 1.0f : 0.3f + 0.7f * bl; const P2 c (b.getCentreX() + b.getWidth() * 0.5f * q * std::sqrt (det * 0.01f), b.getCentreY() + b.getHeight() * 0.45f * y); halo (g, c, 14 + 12 * loud, slotCol (l), a * (0.25f + 0.75f * loud)); g.setColour (slotCol (l, a)); g.fillEllipse (R (10, 10).withCentre (c)); } name_ (g, r, "Voices: across the detune, up and down the sides", Str (n) + (n == 1 ? " voice, " : " voices, ") + show (h.get (layerP (l, lUniDetune)), "ct", 1, false), h, l); }); six ({ { layerP (l, lUniVoices), "Voices" }, { layerP (l, lUniDetune), "Detune" }, { layerP (l, lUniBlend), "Blend" }, { layerP (l, lUniWidth), "Width" } }, 22); break;
            case 4:
            {
                p.toggle (R (kPad, oy, 56, 24), "Mute", layerP (l, lMute)).fill = col (T().mute); p.toggle (R (kPad + 62, oy, 56, 24), "Solo", layerP (l, lSolo)).fill = col (T().solo);
                auto L = std::make_shared<Light>(); L->owner (&h); auto& pic = p.display (big, [&h, l, L] (G& g, R r) { const auto& y = h.v.layerWave[(size_t) l]; float pk = 0.02f; for (float x : y) pk = juce::jmax (pk, std::abs (x)); const float lv = h.v.layerLevel[(size_t) l]; lightScope (*L, g, r, y.data(), 96, pk * 1.35f, Tint (slotCol (l)), h.sounding && lv > 0.0005f ? levelOf (lv) : 0.0f, h.beat, T().inset); meterRow (g, R (r.getX() + 8, r.getBottom() - 12, r.getWidth() - 16, 5), h.sounding ? juce::jlimit (0.0f, 1.0f, 1 + juce::Decibels::gainToDecibels (h.v.layerLevel[(size_t) l], -60.0f) / 60) : 0.0f, slotCol (l), 60); name_ (g, r, "This layer, after its level and drive", show (juce::Decibels::gainToDecibels (lv, -80.0f), "dB", 1, false), h, l); }); pic.lit = true; pic.liveWhen = [L] { return L->busy(); };
                for (int i = 0; i < 4; ++i) { static const struct { int p; const char* n; } d[4] = { { lLevel, "Level" }, { lPan, "Pan" }, { lDrive, "Drive" }, { lBalance, "F1 / F2" } }; p.dial (layerP (l, d[i].p), kPad + in / 6 * ((float) i + 0.5f), cy, 22, d[i].n, k); } const float gx = kPad + in * 0.69f, gw = in * 0.31f; p.note (R (gx, cy - 32, 160, 15), "Goes to", m, 11.5f); static const char* const to[4] = { "Filter 1", "Filter 2", "Effects", "Direct" }; for (int i = 0; i < 4; ++i) p.toggle (R (gx + (gw + 6) / 2 * (float) (i % 2), cy - 12 + 30.0f * (float) (i / 2), (gw - 6) / 2, 24), to[i], layerS (l, sToF1 + i)); break;
            }
            case 6:       // the sub oscillator: a plain wave under the layer
            {
                p.seg (R (kPad, oy, 250, 24), list (names::subShape), [&h, c = layerS (l, sSubShape)] { return h.geti (c); }, [&h, c = layerS (l, sSubShape)] (int v) { h.change (c, (float) v); });
                p.seg (R (kPad + 260, oy, 150, 24), { "1 oct", "2 oct", "3 oct" }, [&h, c = layerS (l, sSubOct)] { return h.geti (c) - 1; }, [&h, c = layerS (l, sSubOct)] (int v) { h.change (c, (float) (v + 1)); }).tip = "How far below the layer's note the sub sits.";
                auto& pic = p.display (big, [&h, l] (G& g, R r)
                {
                    const auto b = r.reduced (14, 30); const float lv = h.moved (layerS (l, sSub)) * 0.01f, drive = h.moved (layerS (l, sSubDrive)) * 0.05f; const int shape = h.geti (layerS (l, sSubShape)), oct = h.geti (layerS (l, sSubOct));
                    g.setColour (col (Scr().text, 0.08f)); g.drawHorizontalLine (juce::roundToInt (b.getCentreY()), b.getX(), b.getRight());
                    auto wave = [&] (float cycles, float amp, bool sine) { juce::Path p; for (int i = 0; i <= 300; ++i) { const float u = (float) i / 300, q = u * cycles - std::floor (u * cycles); float x = std::sin (6.2831853f * q); if (! sine) { if (shape == 1) x = q < 0.25f ? 4 * q : q < 0.75f ? 2 - 4 * q : 4 * q - 4; else if (shape == 2) x = q < 0.5f ? 0.7f : -0.7f; else if (shape == 3) x = 0.8f * (2 * (q + 0.5f - std::floor (q + 0.5f)) - 1); x = x * (1 + drive) / (1 + drive * std::abs (x)); } const P2 at (b.getX() + u * b.getWidth(), b.getCentreY() - x * amp * b.getHeight() * 0.46f); if (i == 0) p.startNewSubPath (at); else p.lineTo (at); } return p; };
                    g.setColour (col (Scr().text, 0.18f)); g.strokePath (wave ((float) (2 << oct), 0.55f, true), juce::PathStrokeType (1.0f));      // the layer's note, for scale
                    g.setColour (own_ (h, l).withAlpha (lv > 0 ? 1.0f : 0.35f)); g.strokePath (wave (2.0f, 0.35f + 0.65f * lv, false), juce::PathStrokeType (1.8f));
                    headLine (g, r, "Under the layer's note", lv > 0 ? Str (oct) + (oct == 1 ? " octave down" : " octaves down") : Str ("Off"), own_ (h, l));
                });
                pic.tip = "The sub follows the layer's pitch, amp envelope and filters.";
                six ({ { layerS (l, sSub), "Sub level" }, { layerS (l, sSubDrive), "Drive" } }, 22); break;
            }
            default:
            {
                p.toggle (R (kPad, oy, 92, 24), "Takes notes", layerS (l, sRouteNotes)); p.display (big, [&h, l] (G& g, R r) { const auto b = r.reduced (10, 26); const float a = h.get (layerS (l, sKeyLo)) / 127, z = h.get (layerS (l, sKeyHi)) / 127, u = h.get (layerS (l, sVelLo)) / 127, w = h.get (layerS (l, sVelHi)) / 127; for (int i = 0; i <= 10; ++i) { const float x = b.getX() + b.getWidth() * (float) (i * 12) / 127; g.setColour (col (Scr().line, 0.7f)); g.fillRect (R (x, b.getY(), 0.8f, b.getHeight())); text (g, "C" + Str (i - 1), R (x + 2, b.getBottom() + 4, 30, 12), mono (9.5f), col (Scr().muted)); } const R q (b.getX() + b.getWidth() * a, b.getBottom() - b.getHeight() * w, juce::jmax (2.0f, b.getWidth() * (z - a)), juce::jmax (2.0f, b.getHeight() * (w - u))); g.setColour (slotCol (l, 0.18f)); g.fillRect (q); g.setColour (slotCol (l)); g.drawRect (q, 1.2f); if (h.sounding) for (int n = 0; n < 128; ++n) if (h.v.keyLit[(size_t) n]) { g.setColour (col (Scr().value)); g.fillRect (R (b.getX() + b.getWidth() * (float) n / 127, b.getY(), 1.6f, b.getHeight())); } name_ (g, r, "The keys across and the velocities up that it answers", noteName (h.geti (layerS (l, sKeyLo))) + " to " + noteName (h.geti (layerS (l, sKeyHi))), h, l); });
                six ({ { layerP (l, lOct), "Octave" }, { layerP (l, lSemi), "Semitone" }, { layerP (l, lFine), "Fine" }, { layerP (l, lKeyFollow), "Key follow" } }, 22); break;
            }
        }
        if (tab == 5) { for (auto it = p.kids.end() - 4; it != p.kids.end(); ++it) { auto& c = **it; c.setTopLeftPosition (juce::roundToInt ((float) (c.getX() + c.getWidth() / 2) * 0.62f) - c.getWidth() / 2, c.getY()); } auto key = [] (float v) { return noteName (juce::roundToInt (v)); }; const int c[5] = { layerS (l, sRoot), layerS (l, sKeyLo), layerS (l, sKeyHi), layerS (l, sVelLo), layerS (l, sVelHi) }; const char* n[5] = { "Root key", "Lowest key", "Highest key", "Softest", "Loudest" }; for (int i = 0; i < 5; ++i) { auto& q = p.add<Num> (i == 0 ? R (Wd - kPad - 200, cy - 30, 200, 24) : R (Wd - kPad - 200 + 103.0f * (float) ((i - 1) % 2), cy + 30.0f * (float) ((i - 1) / 2), 97, 24), c[i], n[i], k); if (i < 3) q.fmt = key; } }
    }

    static juce::StringArray filterNames() { return list (names::filter); }
    static const std::vector<std::pair<int, Str>>& filterHeads() { static const std::vector<std::pair<int, Str>> f { { 0, "Ladder" }, { 4, "OTA" }, { 8, "State" }, { 12, "Comb" }, { 16, "Formant" }, { 20, "Special" } }; return f; }
    static bool shifts (int type) { return filterNames()[type].containsIgnoreCase ("shift"); }        // the frequency shifter: Cutoff is its Shift, 0 to 5,000 Hz
    static float shiftHz (Host& h, int f) { const float x = normOf (control (filterP (f, fCutoff)), h.get (filterP (f, fCutoff))); return 5000 * x * x * x; }
    static Filters::Set setOf (Host& h, int f) { Filters::Set s; s.type = h.geti (filterS (f, gType)); s.on = h.on (filterS (f, gOn)); s.cutoffHz = h.get (filterP (f, fCutoff)); s.reso = h.get (filterP (f, fReso)) * 0.01f; s.driveDb = h.get (filterP (f, fDrive)); s.own = h.get (filterP (f, fOwn)) * 0.01f; s.mix = h.get (filterP (f, fMix)) * 0.01f; s.pan = h.get (filterP (f, fPan)) * 0.01f; s.levelDb = h.get (filterP (f, fLevel)); s.spread = h.get (spreadP (f)) * 0.01f; return s; }
    struct Sieve { Light L; std::array<float, 128> heard {}; };
    static void filterPic (G& g, R whole, Host& h, int f, Sieve& S)                         // the response as a line, lit where sound goes through it; the sound itself stands under it as faint light
    {
        const R r = whole.withTrimmedBottom (17).withTrimmedTop (22), b = r.reduced (0, 4); const Tint t (col (Scr().value)), low (col (Scr().trace)); const auto set = setOf (h, f); std::array<float, 128> hz, db {}; for (int i = 0; i < 128; ++i) hz[(size_t) i] = 20 * std::pow (1000.0f, (float) i / 127); if (set.on) Filters::response (set, 48000, hz.data(), db.data(), 128); const bool live = h.sounding && set.on; const auto& now = live ? h.v.filterCurve[(size_t) f] : db; auto yOf = [b] (float v) { return b.getBottom() - juce::jlimit (0.0f, 1.0f, (v + 42) / 66) * b.getHeight(); };
        std::uint64_t key = T().inset + (set.on ? 1u : 0u) + (std::uint64_t) (set.spread * 4000) * 2; for (int i = 0; i < 128; i += 5) key = (key ^ (std::uint64_t) (std::int64_t) (db[(size_t) i] * 32)) * 1099511628211ull;
        if (S.L.begin (g, whole, h.beat, key, [&] (G& k) { plate (k, whole, true); k.setColour (col (Scr().line2, 0.6f)); k.fillRect (R (r.getX(), r.getBottom(), r.getWidth(), 0.7f)); if (live) { juce::Path q; curvePath (q, db.data(), 128, b, -42, 24); line (k, q, col (Scr().muted, 0.45f), 1); } if (set.on && set.type == flt::stWide && set.spread > 0) { auto right = set; right.spread = -set.spread; std::array<float, 128> d2 {}; Filters::response (right, 48000, hz.data(), d2.data(), 128); juce::Path q; curvePath (q, d2.data(), 128, b, -42, 24); line (k, q, col (Scr().trace, 0.85f), 1.3f); } }, 0.3f, 0.4f))
        {
            std::array<P2, 128> p; std::array<float, 128> s; const float W = r.getWidth();
            for (int i = 0; i < 128; ++i) { auto& e = S.heard[(size_t) i]; const float to = h.sounding ? juce::jlimit (0.0f, 1.0f, (h.v.spectrum[(size_t) i] + 84) / 84) : 0; e += (to - e) * (to > e ? 0.6f : 0.18f); const float x = r.getX() + W * (float) i / 127; p[(size_t) i] = { x, yOf (now[(size_t) i]) }; if (e > 0.01f) { const float top = r.getBottom() - e * r.getHeight() * 0.82f; S.L.streak (x, top, r.getBottom(), low.main, 0.30f * e, 0.02f, W / 127 * 0.7f); } s[(size_t) i] = (set.on ? 0.40f : 0.14f) + 0.9f * e * e * juce::jlimit (0.0f, 1.0f, 1 + now[(size_t) i] / 36); }
            S.L.poly (p.data(), s.data(), 128, t.main, 1.7f); for (auto& x : s) x = juce::jmax (0.0f, x - 0.5f) * 1.5f; S.L.poly (p.data(), s.data(), 128, t.hot, 1.2f);
        }
        S.L.show (g); axisHz (g, whole, 20, 20000); if (set.on) { const float x = juce::jlimit (0.0f, 1.0f, hzX (set.cutoffHz, 20, 20000)); const P2 c (r.getX() + x * r.getWidth(), yOf (db[(size_t) (int) (x * 127)])); g.setColour (col (T().inset)); g.fillEllipse (R (8, 8).withCentre (c)); g.setColour (col (Scr().value)); g.drawEllipse (R (7, 7).withCentre (c), 1.6f); }
    }
    //========================================================================== the three small pictures MAIN stands beside its dials
    void mainInsideView (Panel& p, R r, int l)      // what happens inside the layer's engine, as on SPIRITS
    {
        Host& h = p.h; auto stage = std::make_shared<Stage>(); stage->L.owner (&h); auto& pic = p.display (r, [&h, l, stage] (G& g, R q) { drawSpirit (g, q, h, l, false, *stage); }); pic.lit = true; pic.liveWhen = [&h, l, stage] { return stage->wakes (h, l); };
    }
    void mainFilterView (Panel& p, R r, int f)      // the filter's response: across for the cutoff, up for the resonance
    {
        Host& h = p.h; auto& d = p.display (r, [&h, f] (G& g, R q)
        {
            g.setColour (col (T().inset)); g.fillRoundedRectangle (q, 6); const auto set = setOf (h, f); std::array<float, 96> hz, db {}; for (int i = 0; i < 96; ++i) hz[(size_t) i] = 20 * std::pow (1000.0f, (float) i / 95); if (set.on) Filters::response (set, 48000, hz.data(), db.data(), 96);
            const R in = q.reduced (5, 4); auto y = [in] (float v) { return in.getBottom() - juce::jlimit (0.0f, 1.0f, (v + 42) / 66) * in.getHeight(); }; juce::Path line_; for (int i = 0; i < 96; ++i) { const P2 at (in.getX() + in.getWidth() * (float) i / 95, y (db[(size_t) i])); if (i == 0) line_.startNewSubPath (at); else line_.lineTo (at); }
            if (set.on && set.type == flt::stWide && set.spread > 0) { auto other = set; other.spread = -set.spread; std::array<float, 96> d2 {}; Filters::response (other, 48000, hz.data(), d2.data(), 96); juce::Path right; for (int i = 0; i < 96; ++i) { const P2 at (in.getX() + in.getWidth() * (float) i / 95, y (d2[(size_t) i])); if (i == 0) right.startNewSubPath (at); else right.lineTo (at); } g.setColour (col (Scr().trace, 0.85f)); g.strokePath (right, juce::PathStrokeType (1.2f)); }
            g.setColour (col (Scr().value, set.on ? 0.95f : 0.3f)); g.strokePath (line_, juce::PathStrokeType (1.4f));
            if (set.on) { const float x = juce::jlimit (0.0f, 1.0f, hzX (set.cutoffHz, 20, 20000)); const P2 c (in.getX() + x * in.getWidth(), y (db[(size_t) (int) (x * 95)])); g.setColour (col (T().inset)); g.fillEllipse (R (7, 7).withCentre (c)); g.setColour (col (Scr().value)); g.drawEllipse (R (6.5f, 6.5f).withCentre (c), 1.5f); }
            text (g, set.on ? "Filter " + Str (f + 1) : "Filter " + Str (f + 1) + " off", q.reduced (6, 2).removeFromBottom (12), plex (10), col (Scr().muted));
        });
        d.grid = false; d.tip = "The filter every layer on it passes: drag across for the cutoff, up for the resonance.";
        d.mouse = [&h, f] (const juce::MouseEvent& e, int w)
        {
            const int c = filterP (f, fCutoff), q = filterP (f, fReso); if (e.mods.isPopupMenu()) return; if (w == 0) { if (! h.on (filterS (f, gOn))) h.change (filterS (f, gOn), 1); h.p.begin (c); h.p.begin (q); }
            if (w <= 1) { h.p.setValue (c, 20 * std::pow (1000.0f, juce::jlimit (0.0f, 1.0f, ((float) e.x - 5) / (float) juce::jmax (1, e.eventComponent->getWidth() - 10)))); if (w == 1) h.p.setValue (q, juce::jlimit (0.0f, 100.0f, 100 - (float) (e.y - 4) / (float) juce::jmax (1, e.eventComponent->getHeight() - 8) * 100)); h.status = "Cutoff " + show (h.get (c), "Hz", 0, false) + ",   Reso " + show (h.get (q), "%", 0, false); }
            if (w == 2) { h.p.end (c); h.p.end (q); }
        };
    }
    void mainEnvView (Panel& p, R r, int l)      // the layer's amp envelope; its three points are dragged
    {
        Host& h = p.h; auto& d = p.display (r, [&h, l] (G& g, R q)
        {
            g.setColour (col (T().inset)); g.fillRoundedRectangle (q, 6); const EnvPic pic (envOf (h, 0, l), q.reduced (6, 5)); const Col k = col (Scr().fam[famEnv]); g.setColour (k); g.strokePath (pic.path(), juce::PathStrokeType (1.4f));
            for (float at : { 2.0f, 4.0f, 5.0f }) { const auto c = pic.at (juce::jmin (at, 5.0f) - 0.0001f); g.setColour (col (T().inset)); g.fillEllipse (R (6.4f, 6.4f).withCentre (c)); g.setColour (k); g.drawEllipse (R (6.4f, 6.4f).withCentre (c), 1.3f); }
            text (g, "Envelope", q.reduced (6, 2).removeFromTop (12), plex (10), col (Scr().muted), Just::topRight);
        });
        d.grid = false; d.tip = "Drag the first point for the attack, the second for decay and sustain, the last for the release.";
        struct Grab { int which = -1; P2 at; float time = 0, sus = 0; }; auto gr = std::make_shared<Grab>();
        d.mouse = [&h, l, gr] (const juce::MouseEvent& e, int w)
        {
            const int cs[3] = { layerP (l, lA), layerP (l, lD), layerP (l, lR) }, sus = layerP (l, lS); if (e.mods.isPopupMenu()) return;
            if (w == 0)
            {
                const EnvPic pic (envOf (h, 0, l), e.eventComponent->getLocalBounds().toFloat().reduced (6, 5)); float best = 1.0e9f;
                for (int i = 0; i < 3; ++i) { const float at = i == 0 ? 2.0f : i == 1 ? 4.0f : 5.0f; const float far_ = std::abs (pic.at (juce::jmin (at, 5.0f) - 0.0001f).x - e.position.x); if (far_ < best) { best = far_; gr->which = i; } }
                gr->at = e.position; gr->time = normOf (control (cs[gr->which]), h.get (cs[gr->which])); gr->sus = normOf (control (sus), h.get (sus)); h.p.begin (cs[gr->which]); if (gr->which == 1) h.p.begin (sus); return;
            }
            if (gr->which < 0) return; const int c = cs[gr->which];
            if (w == 2) { h.p.end (c); if (gr->which == 1) h.p.end (sus); gr->which = -1; return; }
            h.p.setValue (c, valueOf (control (c), juce::jlimit (0.0f, 1.0f, gr->time + (e.position.x - gr->at.x) / 200))); h.status = h.destName (c) + ": " + show (h.get (c), control (c).unit, control (c).decimals, false);
            if (gr->which == 1) { h.p.setValue (sus, valueOf (control (sus), juce::jlimit (0.0f, 1.0f, gr->sus + (gr->at.y - e.position.y) / 80))); h.status << ",   " << h.destName (sus) << ": " << show (h.get (sus), control (sus).unit, control (sus).decimals, false); }
        };
    }

    static void filters (Panel& p, int tab)
    {
        Host& h = p.h; const Col k = col (T().value); const float W = (float) p.getWidth(), in = W - 2 * kPad, H = (float) p.getHeight();
        if (tab == 2)
        {
            p.seg (R (kPad, 47, in, 24), list (names::routing), [&h] { return h.geti (glob (uRouting)); }, [&h] (int v) { h.edit ([v] (State& s) { s.set (glob (uRouting), (float) v); for (int l = 0; l < kLayers; ++l) { const bool a = s.get (layerS (l, sToF1)) > 0.5f; if (a) s.set (layerS (l, sToF2), v > 0 ? 1.0f : 0.0f); } }); });
            p.display (R (kPad, 80, in, H - 80 - 160), [&h] (G& g, R r) { const int m = h.geti (glob (uRouting)); const Col c = col (Scr().value); auto box = [&] (P2 a, int f) { const R q = R (62, 22).withCentre (a); const bool on = h.on (filterS (f, gOn)); g.setColour (col (T().inset)); g.fillPath (tile (q, 3)); g.setColour (c.withAlpha (on ? 1.0f : 0.35f)); g.strokePath (tile (q, 3), juce::PathStrokeType (1.3f)); text (g, "Filter " + Str (f + 1), q, plex (11, 1), col (Scr().text, on ? 1.0f : 0.5f), Just::centred); }; const float y = r.getCentreY(), x0 = r.getX() + 16, x1 = r.getRight() - 16; g.setColour (col (Scr().text2, 0.7f)); if (m == 0) { g.fillRect (R (x0, y - 0.6f, x1 - x0, 1.2f)); box ({ r.getX() + 92, y }, 0); box ({ r.getRight() - 92, y }, 1); } else { for (float d : { -20.0f, 20.0f }) { g.drawLine (x0, y, x0 + 40, y + d, 1.2f); g.fillRect (R (x0 + 40, y + d - 0.6f, x1 - x0 - 80, 1.2f)); if (m == 1) g.drawLine (x1 - 40, y + d, x1, y, 1.2f); else text (g, d < 0 ? "L" : "R", R (x1 - 36, y + d - 8, 16, 16), plex (11, 1), col (Scr().text2), Just::centred); } box ({ r.getCentreX(), y - 20 }, 0); box ({ r.getCentreX(), y + 20 }, 1); } }, false).grid = false;
            p.dial (filterP (0, fCutoff), kPad + in / 6, H - 114, 24, "Filter 1", k); p.dial (filterP (1, fCutoff), W / 2, H - 114, 24, "Filter 2", k); auto& b = p.dial (pFilterBalance, W - kPad - in / 6, H - 114, 24, "Balance", k); b.enabled = [&h] { return h.geti (glob (uRouting)) > 0; }; p.toggle (R (kPad, H - 36, 84, 24), "Match level", glob (uMatch)); auto& q = p.menu (R (kPad + 90, H - 36, in - 90, 24), glob (uDriveQuality), list (names::over)); q.prefix = "Drive: "; return;
        }
        const int f = tab; p.lamp (W - kPad - 8, 25, filterS (f, gOn), col (T().value)).tip = "On: this filter is in the path."; auto& t = p.menu (R (kPad, 47, in, 24), filterNames(), [&h, f] { return h.geti (filterS (f, gType)); }, [&h, f] (int v) { h.edit ([&] (State& s) { s.set (filterS (f, gType), (float) v); s.set (filterS (f, gOn), 1); }); const auto i = flt::ownInfo (v); h.change (filterP (f, fOwn), Str (i.name) == "Size" ? 50.0f : Str (i.name) == "Direction" ? 100.0f : 0.0f); }); t.heads = filterHeads();
        auto sv = std::make_shared<Sieve>(); auto& fd = p.display (R (kPad, 80, in, H - 80 - 162), [&h, f, sv] (G& g, R r) { sv->L.owner (&h); filterPic (g, r, h, f, *sv); }); fd.lit = true; fd.turn = 0; fd.liveWhen = [sv] { return sv->L.busy(); }; fd.head = "Response"; fd.says = [&h, f] { return h.on (filterS (f, gOn)) ? show (h.moved (filterP (f, fCutoff)), "Hz", 0, false) : Str ("off"); }; fd.mouse = [&h, f] (const juce::MouseEvent& e, int w) { const int c = filterP (f, fCutoff), q = filterP (f, fReso); if (w == 0) { h.p.begin (c); h.p.begin (q); } if (w <= 1) { h.p.setValue (c, 20 * std::pow (1000.0f, juce::jlimit (0.0f, 1.0f, (float) e.x / (float) e.eventComponent->getWidth()))); if (w == 1) h.p.setValue (q, juce::jlimit (0.0f, 100.0f, 100 - (float) (e.y - 26) / (float) juce::jmax (1, e.eventComponent->getHeight() - 44) * 100)); h.status = "Cutoff " + show (h.get (c), "Hz", 0, false) + ", Reso " + show (h.get (q), "%", 0, false); } if (w == 2) { h.p.end (c); h.p.end (q); } };
        const auto own = flt::ownInfo (h.geti (filterS (f, gType))); auto on = [&h, f] { return h.on (filterS (f, gOn)); }; for (auto* d : { &p.dial (filterP (f, fCutoff), kPad + in / 6, H - 112, 24, "Cutoff", k), &p.dial (filterP (f, fReso), W / 2, H - 112, 24, "Reso", k), &p.dial (filterP (f, fDrive), W - kPad - in / 6, H - 112, 24, "Drive", k) }) d->enabled = on; if (shifts (h.geti (filterS (f, gType)))) { auto* c = dynamic_cast<Knob*> ((p.kids.end() - 3)->get()); c->label = "Shift"; c->fmt = [&h, f] (float) { const float z = shiftHz (h, f); return z < 10 ? Str (z, 2) + " Hz" : show (z, "Hz", 0, false); }; }
        const bool wide = h.geti (filterS (f, gType)) == flt::stWide; if (wide) p.quiet (R (kPad, H - 44, in, 34), { { filterP (f, fOwn), own.name }, { spreadP (f), "Spread" }, { filterP (f, fMix), "Mix" }, { filterP (f, fPan), "Pan" }, { filterP (f, fLevel), "Level" } }, k); else p.quiet (R (kPad, H - 44, in, 34), { { filterP (f, fOwn), own.name }, { filterP (f, fMix), "Mix" }, { filterP (f, fPan), "Pan" }, { filterP (f, fLevel), "Level" } }, k); auto* q = dynamic_cast<Quiet*> ((p.kids.end() - (wide ? 5 : 4))->get()); q->fmt = [own] (float v) { return show (own.lo + (own.hi - own.lo) * v * 0.01f, own.unit, own.decimals, own.lo < 0); };
    }

    // ---- the modulators
    // Each stands closed, as its picture under a one-line summary, or open, with its dials beside the picture. One is open at a time; a click on the title line or the arrow changes it.
    static constexpr float kModTop = 41;
    static bool isOpen (Panel& p) { return p.getWidth() > 500; }
    static R modPic (Panel& p, float dials) { return { 10, kModTop, (float) p.getWidth() - 20 - (isOpen (p) && dials > 0 ? dials + 6 : 0), (float) p.getHeight() - kModTop - 10 }; }
    static void modDials (Panel& p, float room, std::vector<std::pair<int, Str>> d, Col k) { const float w = room / (float) d.size(), x = (float) p.getWidth() - 10 - room; for (size_t i = 0; i < d.size(); ++i) p.dial (d[i].first, x + w * ((float) i + 0.5f), kModTop + 25, 17, d[i].second, k); }
    static void envs (Panel& p, int e)
    {
        Host& h = p.h; const int l = h.layer; const Col k = col (T().fam[famEnv]); auto& c = envBox (p, modPic (p, 350), e, col (Scr().fam[famEnv])); c.saysCol = col (Scr().fam[famEnv]); c.onHead = p.flip; if (isOpen (p)) modDials (p, 350, { { e ? envP (e, nA) : layerP (l, lA), "Attack" }, { e ? envP (e, nD) : layerP (l, lD), "Decay" }, { e ? envP (e, nS) : layerP (l, lS), "Sustain" }, { e ? envP (e, nR) : layerP (l, lR), "Release" }, { e ? envP (e, nCurve) : layerS (l, sCurve), "Curve" } }, k);
    }
    static void lfos (Panel& p, int n)
    {
        Host& h = p.h; const Col k = col (T().fam[famLfo]), d = col (Scr().fam[famLfo]); auto shape = [&h, n] { return h.geti (lfoS (n, hShape)); };
        auto& c = p.add<CurveBox> (modPic (p, 384), 32, [&h, n] { return h.st().lfo[(size_t) n]; }, [&h, n] (const CurveBox::C& x) { h.edit ([&] (State& s) { s.lfo[(size_t) n] = x; }); }, d); c.centre = true; auto* cb = &c; c.drawn = [&h, n, shape] { return shape() == 0 && h.st().lfo[(size_t) n].n > 0; }; c.first = [&h, n, shape] { const int was = shape(); CurveBox::C o; o.n = 9; for (int i = 0; i < 9; ++i) o.p[(size_t) i] = { (float) i / 8, 0.5f + 0.5f * md::lfoShape (was == 0 ? 1 : was, i / 8.0 * 0.9999, h.st().lfo[(size_t) n]), 0 }; h.change (lfoS (n, hShape), 0); return o; }; c.tip = "Double-click to draw this LFO by hand."; c.top = kHead + 1; c.saysCol = d; c.onHead = p.flip; c.name = [shape] { return Str (names::shape[juce::jlimit (0, 63, shape())]); }; c.says = [&h, n] { static const char* const md_[] = { "free", "retrig", "once" }; return (h.geti (lfoS (n, hSync)) > 0 ? Str (names::rate[juce::jlimit (0, 11, h.geti (lfoS (n, hSync)) - 1)]) : show (h.get (lfoP (n, oRate)), "Hz", 2, false)) + ", " + md_[juce::jlimit (0, 2, h.geti (lfoS (n, hMode)))]; }; c.clear = [&h, n] { h.edit ([n] (State& s) { s.lfo[(size_t) n].n = 0; }); };
        c.path = [&h, n, shape] (R r) { float y[161]; for (int i = 0; i <= 160; ++i) y[i] = md::lfoShape (shape(), i / 160.0 * 0.9999, h.st().lfo[(size_t) n]); juce::Path q; curvePath (q, y, 161, r, -1, 1); return q; }; c.ends = true; juce::ignoreUnused (cb);
        c.points = [&h, n] (R r, P2* at) { const int m = juce::jmin (8, h.v.cursors); for (int i = 0; i < m; ++i) { const auto& q = h.v.lfo[(size_t) n][(size_t) i]; at[i] = { r.getX() + q.x * r.getWidth(), r.getCentreY() - q.y * r.getHeight() * 0.5f }; } return m; };
        if (! isOpen (p)) return; const float x = (float) p.getWidth() - 10 - 384, y = kModTop + 25, w = 66; auto at = [x, w] (int i) { return x + w * ((float) i + 0.5f); };
        if (h.geti (lfoS (n, hSync)) > 0) { auto& r = p.dial (lfoS (n, hSync), at (0), y, 17, "Rate", k); r.lo = 1; r.fmt = [] (float v) { return Str (names::rate[juce::jlimit (0, 11, juce::roundToInt (v) - 1)]); }; } else p.dial (lfoP (n, oRate), at (0), y, 17, "Rate", k);
        p.dial (lfoP (n, oDepth), at (1), y, 17, "Depth", k); p.dial (lfoS (n, hRise), at (2), y, 17, "Rise", k); p.dial (lfoS (n, hSmooth), at (3), y, 17, "Smooth", k);
        const float bx = x + 4 * w + 4, bw = 116; p.menu (R (bx, kModTop, bw, 24), lfoS (n, hShape), list (names::shape)).arrows = false;
        {   // ready-made lines, written into the drawn shape where they can be bent further
            auto& sh = p.button (R ((float) c.getRight() - 78, (float) c.getBottom() - 21, 74, 18), "Shapes...", [&h, n]
            {
                struct Ready { const char* name; int n; CurvePt at[9]; };
                static const Ready ready[] = {
                    { "Swell", 3, { { 0, 0, 0.55f }, { 0.75f, 1, -0.4f }, { 1, 0, 0 } } }, { "Pluck", 2, { { 0, 1, -0.7f }, { 1, 0, 0 } } },
                    { "Bounce", 7, { { 0, 0, -0.6f }, { 0.22f, 1, 0.6f }, { 0.44f, 0, -0.6f }, { 0.6f, 0.62f, 0.6f }, { 0.76f, 0, -0.6f }, { 0.87f, 0.32f, 0.6f }, { 1, 0, 0 } } },
                    { "Heartbeat", 9, { { 0, 0, 0 }, { 0.06f, 1, -0.5f }, { 0.16f, 0.05f, 0 }, { 0.24f, 0.05f, 0 }, { 0.29f, 0.65f, -0.5f }, { 0.42f, 0, 0 }, { 0.6f, 0, 0 }, { 0.8f, 0, 0 }, { 1, 0, 0 } } },
                    { "Stairs up", 8, { { 0, 0, 0 }, { 0.249f, 0, 0 }, { 0.25f, 0.33f, 0 }, { 0.499f, 0.33f, 0 }, { 0.5f, 0.67f, 0 }, { 0.749f, 0.67f, 0 }, { 0.75f, 1, 0 }, { 1, 1, 0 } } },
                    { "Stutter", 9, { { 0, 1, 0 }, { 0.12f, 1, 0 }, { 0.121f, 0, 0 }, { 0.25f, 0, 0 }, { 0.251f, 1, 0 }, { 0.37f, 1, 0 }, { 0.371f, 0, 0 }, { 0.5f, 0, 0 }, { 1, 0, 0 } } },
                    { "Ramp and drop", 3, { { 0, 0, 0.3f }, { 0.98f, 1, 0 }, { 1, 0, 0 } } }, { "Wobble", 5, { { 0, 0.5f, -0.5f }, { 0.25f, 1, 0.5f }, { 0.5f, 0.5f, -0.5f }, { 0.75f, 0, 0.5f }, { 1, 0.5f, 0 } } } };
                juce::PopupMenu m; juce::Component::SafePointer<juce::Component> root (h.root);
                for (const auto& r : ready) m.addItem (r.name, [&h, n, &r, root] { if (root == nullptr) return; h.edit ([&] (State& s) { Curve<32> c_; c_.n = r.n; for (int i = 0; i < r.n; ++i) c_.p[(size_t) i] = r.at[i]; s.lfo[(size_t) n] = c_; }); h.change (lfoS (n, hShape), 0); h.status = Str (r.name) + " is drawn into LFO " + Str (n + 1) + "."; h.remake(); });
                m.showMenuAsync (juce::PopupMenu::Options().withParentComponent (h.root).withMousePosition());
            });
            sh.px = 10.5f; sh.tip = "Ready-made shapes for this LFO.";
        } p.seg (R (bx, kModTop + 30, bw, 24), lfoS (n, hMode), { "Free", "Retrig", "Once" }); auto& b = p.button (R (bx, kModTop + 60, 55, 24), "Beats", [&h, n] { h.change (lfoS (n, hSync), h.geti (lfoS (n, hSync)) > 0 ? 0.0f : 5.0f); h.remake(); }); b.on = [&h, n] { return h.geti (lfoS (n, hSync)) > 0; }; p.toggle (R (bx + 61, kModTop + 60, 55, 24), "Voice", lfoS (n, hPerVoice)).tip = "On: every note has its own LFO.";
    }
    static Display& bars (Panel& p, R r, int n, std::function<float (int)> get, std::function<Str (int)> name, std::function<Col (int)> colr)
    {
        auto& d = p.display (r, [n, get, name, colr] (G& g, R b) { const float w = b.getWidth() / (float) n; for (int i = 0; i < n; ++i) { const R q (b.getX() + w * (float) i + w * 0.2f, b.getY() + 24, w * 0.6f, b.getHeight() - 42); const float v = juce::jlimit (0.0f, 1.0f, get (i)); g.setColour (col (Scr().line, 0.5f)); g.fillRect (q); g.setColour (colr (i)); g.fillRect (q.withTop (q.getBottom() - v * q.getHeight())); text (g, name (i), R (b.getX() + w * (float) i, b.getBottom() - 18, w, 14), plex (11), col (Scr().text2), Just::centred); } }); d.grid = false; return d;
    }
    static void steps (Panel& p, int tab)
    {
        Host& h = p.h; const R big = modPic (p, tab < 4 ? 350 : tab == 6 ? 280 : 0); auto count = [&h] (int s) { const int n = h.rowsFrom (s); return n == 0 ? Str ("free") : Str (n) + (n == 1 ? " target" : " targets"); };
        if (tab < 2)
        {
            const int n = tab; const Col k = col (T().fam[famSeq]), d = col (Scr().fam[famSeq]); auto N = [&h, n] { return juce::jlimit (1, 64, h.geti (seqS (n, qSteps))); };
            struct Lit { Light L; std::array<float, 64> heat {}; int was = -1; std::uint64_t seen = 0; }; auto S = std::make_shared<Lit>(); S->L.owner (&h); const Tint t (d);
            auto& c = p.display (big, [&h, n, N, t, S] (G& g, R r)                          // each step a bar of light; the one that is reached flares and dies away
            {
                const int m = N(); const bool both = h.on (seqS (n, qBoth)); const auto b = r.reduced (8, 7).withTrimmedTop (15); const float w = b.getWidth() / (float) m, z = both ? b.getCentreY() : b.getBottom(), q = both ? b.getHeight() / 2 : b.getHeight(); std::uint64_t key = T().inset + (std::uint64_t) m; for (int i = 0; i < m; ++i) { const auto& s = h.st().seq[(size_t) n][(size_t) i]; key = (key ^ (std::uint64_t) (std::int64_t) (s.value * 4096 + s.chance * 16384 + (float) s.length * 1048576)) * 1099511628211ull; }
                if (S->L.begin (g, r, h.beat, key, [&] (G& k) { plate (k, r, true); k.setColour (col (Scr().line2, 0.8f)); for (int i = 0; i < m; ++i) k.fillRect (R (b.getX() + w * (float) i + 1, z - 0.4f, juce::jmax (1.0f, w - 2), 0.8f)); }, 0.3f, 0.35f))
                {
                    const float fall = std::exp (-S->L.dt() * 4.5f); for (auto& x : S->heat) x *= fall; const int now = h.sounding ? h.v.seqStep[(size_t) n] : -1; if (now != S->was && now >= 0 && now < 64) S->heat[(size_t) now] = 1; S->was = now;
                    for (int i = 0; i < m; ++i) { const auto& s = h.st().seq[(size_t) n][(size_t) i]; const float y = z - q * s.value, e = juce::jmax (S->heat[(size_t) i], i == now ? 0.35f : 0.0f), wd = juce::jmax (1.0f, (w - 2.4f) * juce::jlimit (0.05f, 1.0f, s.length * 0.01f)), x = b.getX() + w * (float) i + 1.2f, a = 0.3f + 0.7f * s.chance * 0.01f; S->L.streak (x + wd / 2, y, z, t.main, (0.055f + 0.40f * e) * a, 0.008f + 0.06f * e, wd); S->L.line ({ x, y }, { x + wd, y }, e > 0.3f ? t.hot : t.main, (0.36f + 1.1f * e) * a, (0.36f + 1.1f * e) * a, 1.5f); }
                }
                S->L.show (g);
            }); c.lit = true; c.turn = 1; c.liveWhen = [S] { return S->L.busy(); };
            c.tip = "Draw the steps with the mouse, Shift for eighths."; c.head = "Steps"; c.saysCol = d; c.onHead = p.flip; c.says = [&h, n, N] { return Str (N()) + " x " + names::rate[juce::jlimit (0, 11, h.geti (seqS (n, qRate)))] + ", swing " + Str (juce::roundToInt (h.get (seqS (n, qSwing)))) + "%"; }; c.mouse = [&h, n, N] (const juce::MouseEvent& e, int w) { if (w > 1) return; const auto big = e.eventComponent->getLocalBounds().toFloat(); const bool both = h.on (seqS (n, qBoth)); const int i = juce::jlimit (0, N() - 1, (int) (((float) e.x - 6) / (big.getWidth() - 12) * (float) N())); float v = juce::jlimit (0.0f, 1.0f, 1 - ((float) e.y - 22) / (big.getHeight() - 29)); if (both) v = 2 * v - 1; if (e.mods.isShiftDown()) v = std::round (v * 8) / 8; h.edit ([&] (State& s) { s.seq[(size_t) n][(size_t) i].value = v; }); h.status = "Step " + Str (i + 1) + ": " + Str (juce::roundToInt (v * 100)) + " %"; };
            if (isOpen (p)) modDials (p, 350, { { seqS (n, qSteps), "Steps" }, { seqS (n, qRate), "Rate" }, { seqS (n, qSwing), "Swing" }, { seqS (n, qSmooth), "Smooth" }, { seqS (n, qDepth), "Depth" } }, k); return;
        }
        if (tab < 4)
        {
            const int n = tab - 2; const Col k = col (T().fam[famRnd]), d = col (Scr().fam[famRnd]); auto past = std::make_shared<std::deque<float>>(); auto G_ = std::make_shared<Glim>(); G_->L.owner (&h); const Tint t (d);
            auto& c = p.display (big, [&h, n, d, past, G_, t] (G& g, R r) { const auto b = r.withTrimmedTop (16).reduced (6, 6).withTrimmedRight (8); std::vector<float> y; if (h.sounding) { past->push_back (h.v.mod[(size_t) (mRnd1 + n)]); while (past->size() > 90) past->pop_front(); y.assign (past->begin(), past->end()); } else for (int i = 0; i < 160; ++i) y.push_back (md::randomAt (h.st(), n, i / 10.0, 0)); const auto z = h.sounding ? b.withTrimmedLeft (b.getWidth() * (1 - (float) y.size() / 90)) : b; const int m = (int) y.size(); if (G_->L.begin (g, r, h.beat, T().inset + (h.sounding ? 0u : 1u + (unsigned) h.geti (rndS (n, rSeed)) * 7u + (unsigned) (y.empty() ? 0.0f : 1000 * (y[20] + y[60] + 2))), [&] (G& k) { plate (k, r, true); k.setColour (col (Scr().line2, 0.7f)); k.fillRect (R (b.getX(), b.getCentreY(), b.getWidth(), 0.7f)); }, 0.3f, 0.3f) && m > 1)
                {
                    std::vector<P2> w ((size_t) m); std::vector<float> s ((size_t) m); for (int i = 0; i < m; ++i) { const float u = (float) i / (float) (m - 1); w[(size_t) i] = { z.getX() + z.getWidth() * u, b.getCentreY() - juce::jlimit (-1.0f, 1.0f, y[(size_t) i]) * b.getHeight() / 2 }; s[(size_t) i] = h.sounding ? 0.08f + 0.75f * u * u * u : 0.34f; } G_->L.poly (w.data(), s.data(), m, t.main, 1.7f); if (h.sounding) { for (auto& x : s) x = juce::jmax (0.0f, x - 0.35f) * 1.6f; G_->L.poly (w.data(), s.data(), m, t.hot, 1.2f); G_->L.point (w.back(), 5, t.main, 0.8f); G_->L.point (w.back(), 2, t.hot, 1.6f); }
                } G_->L.show (g); headLine (g, r, h.sounding ? "The last three seconds" : "Sixteen steps", Str ("seed ") + Str (h.geti (rndS (n, rSeed))), d); }); c.lit = true; c.liveWhen = [G_] { return G_->L.busy(); }; c.onHead = p.flip;
            if (isOpen (p)) modDials (p, 350, { { rndS (n, rRate), "Rate" }, { rndS (n, rSpread), "Spread" }, { rndS (n, rSmooth), "Smooth" }, { rndS (n, rBias), "Bias" }, { rndS (n, rSeed), "Seed" } }, k); return;
        }
        if (tab == 6)      // the Plant: four related signals, its own dials and a touch
        {
            const Col d = srcCol (mPlant1, false); auto G_ = std::make_shared<Glim>(); G_->L.owner (&h);
            auto& c = p.display (big.withTrimmedBottom (28), [&h, d, G_] (G& g, R r)
            {
                const auto b = r.withTrimmedTop (16).reduced (6, 4); const plant::Set set { h.get (glob (uPlantSense)) * 0.01f, h.get (glob (uPlantSmooth)) * 0.01f, (std::uint32_t) h.get (glob (uPlantSeed)) };
                if (G_->L.begin (g, r, h.beat, (std::uint64_t) (set.sense * 1000) * 7919 + (std::uint64_t) (set.smooth * 1000) * 131 + set.seed, [&] (G& k) { plate (k, r, true); }, 0.3f, 0.35f))
                    for (int n = 0; n < 4; ++n)
                    {
                        std::array<P2, 100> q; for (int i = 0; i < 100; ++i) { const float u = (float) i / 99, v = plant::at (set, n, u * 10.0); q[(size_t) i] = { b.getX() + u * b.getWidth(), b.getBottom() - v * b.getHeight() }; }
                        G_->L.poly (q.data(), 100, Tint (d.withRotatedHue (0.09f * (float) (n - 1))).main, 0.9f, 1.2f);
                    }
                G_->L.show (g);
                if (h.sounding) for (int n = 0; n < 4; ++n) { const float v = juce::jlimit (0.0f, 1.0f, h.v.mod[(size_t) (mPlant1 + n)]); g.setColour (d.withRotatedHue (0.09f * (float) (n - 1))); g.fillEllipse (R (6, 6).withCentre ({ b.getRight() - 3, b.getBottom() - v * b.getHeight() })); }
                headLine (g, r, "Ten seconds of the plant", "seed " + Str (set.seed), d);
            }); c.liveWhen = [&h] { return h.sounding; }; c.onHead = p.flip;
            const float each = big.getWidth() / 5; for (int i = 0; i < 4; ++i) { auto& t = p.button (R (big.getX() + each * (float) i, big.getBottom() - 22, each - 4, 22), "Plant " + Str (i + 1), [&h, &p, i] { h.lastSrc = mPlant1 + i; pickDest (h, p, [&h, i] (int dest) { h.connect (mPlant1 + i, dest); }); }); t.px = 11; t.source = mPlant1 + i; t.tip = "Drag it onto a dial, or click it for a list."; }
            auto& touch = p.button (R (big.getX() + each * 4, big.getBottom() - 22, each, 22), "Touch", [&h] { h.p.engine().touchPlant(); }); touch.px = 11; touch.tip = "Touch the plant: all four signals jump and settle. Heard while a note sounds.";
            if (isOpen (p)) modDials (p, 280, { { glob (uPlantRate), "Rate" }, { glob (uPlantSense), "Sense" }, { glob (uPlantSmooth), "Smooth" }, { glob (uPlantSeed), "Seed" } }, col (T().fam[famRnd])); return;
        }
        const int first = tab == 4 ? (int) mVel : (int) mLayer1, n = tab == 4 ? 5 : 8; const bool wideOpen = isOpen (p); auto& bd = bars (p, wideOpen ? big.withTrimmedBottom (28) : big, n, [&h, first] (int i) { const float v = h.sounding ? h.v.mod[(size_t) (first + i)] : 0; return md::twoSided (first + i, h.st()) ? 0.5f * (v + 1) : v; }, [first] (int i) { return first == mVel ? srcName (first + i) : Str (i + 1); }, [first] (int i) { return srcCol (first + i, false); }); bd.head = first == mVel ? "What the hands do" : "How loud each layer is"; bd.onHead = p.flip; bd.says = [&h, first, n] { int z = 0; for (int i = 0; i < n; ++i) z += h.rowsFrom (first + i); return z == 0 ? Str ("free") : "moves " + Str (z); }; if (! wideOpen) return;
        const float w = big.getWidth() / (float) n; for (int i = 0; i < n; ++i) { auto& t = p.button (R (12 + w * (float) i, big.getBottom() - 22, w - 4, 22), tab == 4 ? count (first + i) : Str (h.rowsFrom (first + i)), [&h, &p, first, i] { h.lastSrc = first + i; pickDest (h, p, [&h, first, i] (int d) { h.connect (first + i, d); }); }); t.px = 11; t.source = first + i; t.tip = srcName (first + i) + ": how many controls it moves. Drag it onto a dial, or click it for a list."; }
    }

    // ---- the deep panels, hosted by the pop-ups on Main: the synth, the two filters, and the three kinds of modulator
    static int synthTab = 0, filterTab = 0; static std::array<int, 3> modTab {};
    std::unique_ptr<Panel> makeSynthPanel (Host& h)
    {
        auto u = std::make_unique<Panel> (h, spiritTabs (h), spirit); auto* p = u.get(); p->pad = 12; p->trayY = 12; p->trayH = 26; p->trayW = 340; auto* H = &h; p->retab = [H] { return spiritTabs (*H); }; p->cur = synthTab; p->onTab = [] (int t) { synthTab = t; }; return u;
    }
    std::unique_ptr<Panel> makeFilterPanel (Host& h)
    {
        const Col a = col (T().text2); auto* H = &h;
        auto u = std::make_unique<Panel> (h, std::vector<Panel::Tab> { { "Filter 1", a, 0, [H] { return H->on (filterS (0, gOn)); } }, { "Filter 2", a, 0, [H] { return H->on (filterS (1, gOn)); } }, { "Routing", a } }, filters);
        auto* p = u.get(); p->pad = 12; p->trayY = 12; p->trayH = 26; p->cur = filterTab; p->onTab = [] (int t) { filterTab = t; }; return u;
    }
    // ---- a layer opened on Main (PageMain.cpp, layerPop): the parts of it that are the engine's own. No tabs: all of them stand there at once
    // its pictures on top, what is drawn by hand beside them, and under them every choice it has
    void layerSound (Panel& p, int l)
    {
        Host& h = p.h; const int e = h.engineOf (l); if (e >= kEngines) return; const float W = (float) p.getWidth(), H = (float) p.getHeight();
        struct Row { size_t from, to; float at; }; std::vector<Row> rows; float used = 0;
        for (const bool own : { false, true })
        {
            const size_t first = p.kids.size(); options (p, l, e, own); if (p.kids.size() == first) continue; int low = 0; for (size_t i = first; i < p.kids.size(); ++i) low = juce::jmax (low, p.kids[i]->getY() - 35);
            rows.push_back ({ first, p.kids.size(), used }); used += 26.0f + (low > 10 ? kRow2 : 0.0f);
        }
        for (const auto& r : rows) for (size_t i = r.from; i < r.to; ++i) p.kids[i]->setBounds (p.kids[i]->getBounds().translated (-214, juce::roundToInt (H - used + r.at) - 35 + 3).withHeight (22));
        const R all (0, 0, W, H - used - 3), side = all.withTrimmedLeft (std::round (W * 0.42f) + 6);
        auto picture = [&] (R where) { auto stage = std::make_shared<Stage>(); stage->L.owner (&h); auto& pic = p.display (where, [&h, l, stage] (G& g, R r) { drawSpirit (g, r, h, l, false, *stage); }); pic.lit = true; pic.liveWhen = [&h, l, stage] { return stage->wakes (h, l); }; if (CabalProcessor::takesSound (e)) soundHands (p, l, e, false); };
        if (e == eCodex && h.geti (layerS (l, sOpt)) == SpiritCodex::kDrawn) { drawnEditor (p, all, l); return; }
        p.add<BigToy> (all.withRight (side.getX() - 6), l).corner = true;
        if (e == eFlame) flameEnvelopes (p, side, l, true);
        else if (e == eRelic) { const float up = std::round (side.getHeight() * 0.48f); picture (side.withHeight (up)); relicCurve (p, side.withTrimmedTop (up + 4), l); }
        else picture (side);
    }
    void layerEnvelope (Panel& p, int l) { envBox (p, p.getLocalBounds().toFloat(), 0, own_ (p.h, l)).name = [] { return Str ("How this layer opens and closes"); }; }
    // what one of the twelve dials is called: the bodies of the Idol have words of their own
    Str layerDialName (Host& h, int l, int d) { const int e = h.engineOf (l), bd = e == eIdol ? idolBody (h, l) : 0; return bd > 0 ? Str (body::dialName (bd, d)) : Str (dialInfo (e, d, h.mode (l)).name); }
    Str layerDialTip (Host& h, int l, int d) { const int bd = h.engineOf (l) == eIdol ? idolBody (h, l) : 0; return bd > 0 ? Str (body::dialTip (bd, d)) : Str(); }
    // a filter's kind and its lamp (its curve is mainFilterView)
    void layerFilter (Panel& p, int f)
    {
        Host& h = p.h; const float W = (float) p.getWidth();
        auto& t = p.menu (R (0, 0, W - 24, 22), filterNames(), [&h, f] { return h.geti (filterS (f, gType)); }, [&h, f] (int v) { h.edit ([&] (State& s) { s.set (filterS (f, gType), (float) v); s.set (filterS (f, gOn), 1); }); const auto i = flt::ownInfo (v); h.change (filterP (f, fOwn), Str (i.name) == "Size" ? 50.0f : Str (i.name) == "Direction" ? 100.0f : 0.0f); }); t.heads = filterHeads(); t.tip = "What kind of filter it is.";
        p.lamp (W - 9, 11, filterS (f, gOn), col (T().value)).tip = "On: this filter is in the path, for every layer sent to it.";
    }
    Str filterDialName (Host& h, int f, int which) { const int t = h.geti (filterS (f, gType)); return which == fOwn ? Str (flt::ownInfo (t).name) : which == fCutoff ? Str (shifts (t) ? "Shift" : "Cutoff") : Str(); }
    std::function<Str (float)> filterDialWords (Host& h, int f, int which)
    {
        const int t = h.geti (filterS (f, gType)); auto* H = &h;
        if (which == fOwn) return [own = flt::ownInfo (t)] (float v) { return show (own.lo + (own.hi - own.lo) * v * 0.01f, own.unit, own.decimals, own.lo < 0); };
        if (which == fCutoff && shifts (t)) return [H, f] (float) { const float z = shiftHz (*H, f); return z < 10 ? Str (z, 2) + " Hz" : show (z, "Hz", 0, false); };
        return {};
    }
    void layerRouting (Panel& p)      // how the two filters follow each other
    {
        Host& h = p.h; const float W = (float) p.getWidth();
        p.seg (R (0, 0, W, 22), list (names::routing), [&h] { return h.geti (glob (uRouting)); }, [&h] (int v) { h.edit ([v] (State& s) { s.set (glob (uRouting), (float) v); for (int l = 0; l < kLayers; ++l) { const bool a = s.get (layerS (l, sToF1)) > 0.5f; if (a) s.set (layerS (l, sToF2), v > 0 ? 1.0f : 0.0f); } }); }).tip = "How the two filters follow each other.";
    }
    static std::vector<Panel::Tab> modTabs (Host& h, int which)
    {
        auto* H = &h; std::vector<Panel::Tab> t;
        auto add = [&] (const char* n, int count, int first, Col k) { for (int i = 0; i < count; ++i) t.push_back ({ Str (n) + Str (i + 1), k, first + i, [H, s = first + i] { return H->rowsFrom (s) > 0; }, i == 0 ? Str() : Str (i + 1) }); };      // Env 1, 2, 3, 4: the family's name once
#if CABAL_BENCH
        // one panel holds all four: two envelopes (on a source ENV 1 is the volume; on the track, two free ones) and two LFOs
        juce::ignoreUnused (which);
        add ("Env ", 2, kFxBuild ? mEnv1 + 1 : mEnv1, col (T().fam[famEnv])); if (kFxBuild) { t[0].name = "Env 1"; t[1].name = "2"; }
        add ("LFO ", 2, mLfo1, col (T().fam[famLfo]));
#else
        if (which == 0) add ("Env ", 4, mEnv1, col (T().fam[famEnv]));
        else if (which == 1) add ("LFO ", 6, mLfo1, col (T().fam[famLfo]));
        else
        {
            add ("Steps ", 2, mSeq1, col (T().fam[famSeq])); add ("Random ", 2, mRnd1, col (T().fam[famRnd]));
            t.push_back ({ "Hands", col (T().fam[famPlayed]), 0, [H] { for (int s = mVel; s <= mWheel; ++s) if (H->rowsFrom (s)) return true; return false; } });
            t.push_back ({ "Layers", col (T().fam[famLayer]), 0, [H] { for (int s = mLayer1; s < mMacro1; ++s) if (H->rowsFrom (s)) return true; return false; } });
            t.push_back ({ "Plant", srcCol (mPlant1), 0, [H] { for (int s = mPlant1; s < kSources; ++s) if (H->rowsFrom (s)) return true; return false; } });
        }
#endif
        return t;
    }
    std::unique_ptr<Panel> makeModPanel (Host& h, int which)
    {
        which = juce::jlimit (0, 2, which); std::function<void (Panel&, int)> build = which == 0 ? envs : which == 1 ? lfos : steps;
#if CABAL_BENCH
        build = [] (Panel& p, int t) { if (t < 2) envs (p, t + (kFxBuild ? 1 : 0)); else lfos (p, t - 2); };      // on the track the envelopes begin at Cabal's ENV 2: its ENV 1 is a layer's volume
#endif
        auto u = std::make_unique<Panel> (h, modTabs (h, which), build);
        auto* p = u.get(); p->pad = 10; p->trayY = 10; p->trayH = 24; p->cur = modTab[(size_t) which]; p->onTab = [which] (int t) { modTab[(size_t) which] = t; }; return u;
    }
    void modulatorEditor (Panel& p, int s)
    {
        if (s >= mEnv1 && s < mLfo1) envs (p, s - mEnv1); else if (s >= mLfo1 && s < mRnd1) lfos (p, s - mLfo1); else if (s >= mRnd1 && s < mSeq1) steps (p, 2 + s - mRnd1); else if (s >= mSeq1 && s < mLayer1) steps (p, s - mSeq1);
        else if (s >= mPlant1) steps (p, 6); else if (s >= mLayer1 && s < mMacro1) steps (p, 5); else if (s >= mVel && s <= mWheel) steps (p, 4);
    }

    // ---- the strip of eight
    static constexpr float kLess = 149.0f - kCell;                                          // how much narrower a card is beside the Input
    static float levelOf (float gain) { return juce::jlimit (0.05f, 1.0f, 1 + juce::Decibels::gainToDecibels (gain, -48.0f) / 48); }
    static void card (G& g, R r, bool sel) { const R q = r.reduced (1.5f, 1).withTrimmedBottom (2); face (g, q, Face::key, 7, col (sel ? T().panel : T().card)); if (sel) { g.setColour (col (T().accent)); g.strokePath (tile (q.reduced (0.6f), 5.5f), juce::PathStrokeType (1.8f)); } }
    struct Cell : Ctl
    {
        Cell (Host& x, int n) : Ctl (x), l (n) { setWantsKeyboardFocus (true); setTitle ("Layer " + Str (n + 1)); tip = "Click to open a layer, double-click to change its engine, drag it onto another to swap them."; } int l; bool was = false; LiveToy toy;
        R toyBox() const { return { 6, 10, 44, 44 }; }
        void tick() override { const bool moved = toy.update (h, l, 88, 88); if (h.sounding || was) repaint(); else if (moved) repaint (toyBox().toNearestInt()); was = h.sounding; }
        void paint (G& g) override
        {
            const auto r = getLocalBounds().toFloat(); const int e = h.engineOf (l); const bool sel = h.layer == l && ! h.onInput, mute = h.on (layerP (l, lMute)); const Col k = slotPage (l), kd = slotCol (l);
            if (e >= kEngines) { juce::Path p = tile (r.reduced (1), 6), d; const float q[] = { 4, 4 }; juce::PathStrokeType (1).createDashedStroke (d, p, q, 2); g.setColour (col (sel ? T().accent : hot ? T().muted : T().line2)); g.fillPath (d); ring (g, r, 6); text (g, Str (l + 1) + " Empty", R (12, 7, 80, 16), plex (12.5f, 1), col (sel ? T().accentText : T().muted)); text (g, "+", r, plex (20), col (T().muted), Just::centred); return; }
            face (g, r.reduced (0.5f), Face::plate, 10, col (T().panel).interpolatedWith (k, sel ? 0.14f : hot ? 0.06f : 0.0f)); if (sel) { g.setColour (k.withAlpha (0.9f)); g.drawRoundedRectangle (r.reduced (1), 10, 1.3f); } ring (g, r, 8); const float a = mute ? 0.45f : 1.0f; const bool on = h.sounding && h.v.layerLevel[(size_t) l] > 0.0005f && ! mute; juce::ignoreUnused (kd);
            g.setColour (col (T().inset)); g.fillRoundedRectangle (toyBox(), 7); if (on) halo (g, toyBox().getCentre(), 26, k, 0.7f); g.setOpacity (a); toy.draw (g, toyBox()); g.setOpacity (1);
            const Str n = names::engine[e]; text (g, n, R (55, 7, r.getWidth() - 74 - kLess * 0.3f, 18), named (n, r.getWidth() - 74, 15), col (T().text, a)); text (g, Str (l + 1), R (r.getRight() - 20, 7, 14, 16), mono (10.5f), k, Just::centredRight);
            meterRow (g, R (56, 27, 56, 3), on ? juce::jlimit (0.0f, 1.0f, 1 + juce::Decibels::gainToDecibels (h.v.layerLevel[(size_t) l], -48.0f) / 48) : 0.0f, k, 14, col (T().line2, 0.6f));
        }
        void mouseDown (const juce::MouseEvent& e) override
        {
            if (! e.mods.isPopupMenu()) return; juce::PopupMenu m; const bool has = h.engineOf (l) < kEngines; m.addSectionHeader ("Layer " + Str (l + 1)); m.addItem ("Choose its engine", [this] { openEnginePicker (h, *this, l); }); m.addItem ("Mute", has, h.on (layerP (l, lMute)), [this] { h.change (layerP (l, lMute), h.on (layerP (l, lMute)) ? 0.0f : 1.0f); h.remake(); }); m.addItem ("Hear it alone", has, h.on (layerP (l, lSolo)), [this] { h.change (layerP (l, lSolo), h.on (layerP (l, lSolo)) ? 0.0f : 1.0f); h.remake(); });
            m.addItem ("Empty it", has, false, [this] { h.setEngine (l, eEmpty); }); m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withParentComponent (h.root).withMousePosition());
        }
        void mouseDrag (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu() && e.getDistanceFromDragStart() > 8) setMouseCursor (juce::MouseCursor::DraggingHandCursor); }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu()) return; setMouseCursor (juce::MouseCursor::NormalCursor); if (e.getDistanceFromDragStart() > 8) { for (auto* c = getParentComponent()->getComponentAt (getParentComponent()->getLocalPoint (this, e.getPosition())); c != nullptr; c = c->getParentComponent()) if (auto* o = dynamic_cast<Cell*> (c)) { if (o != this) swap (o->l); return; } return; }
            h.look (l, h.tie); if (h.engineOf (l) >= kEngines) openEnginePicker (h, *this, l); getParentComponent()->repaint();
        }
        void mouseDoubleClick (const juce::MouseEvent&) override { openEnginePicker (h, *this, l); }
        bool keyPressed (const juce::KeyPress& k) override { if (! k.isKeyCode (juce::KeyPress::returnKey)) return false; h.look (l, h.tie); getParentComponent()->repaint(); return true; }
        void swap (int o)                                                                    // two layers change places, their ties and modulation with them
        {
            const int a = l; std::array<float, kLayerP> A, B; for (int i = 0; i < kLayerP; ++i) { A[(size_t) i] = h.get (layerP (a, i)); B[(size_t) i] = h.get (layerP (o, i)); } auto turn = [a, o] (int x) { return x == a ? o : x == o ? a : x; };
            h.edit ([&] (State& s) { for (int i = 0; i < kLayerS; ++i) { const float t = s.get (layerS (a, i)); s.set (layerS (a, i), s.get (layerS (o, i))); s.set (layerS (o, i), t); } for (int k : { layerSend (0, 0), layerSend (0, 1) }) { const int x = k + 2 * a, y = k + 2 * o; const float t = s.get (x); s.set (x, s.get (y)); s.set (y, t); } { const float t = s.get (layerTone (a)); s.set (layerTone (a), s.get (layerTone (o))); s.set (layerTone (o), t); } std::swap (s.sound[(size_t) a], s.sound[(size_t) o]); std::swap (s.sliceFx[(size_t) a], s.sliceFx[(size_t) o]); std::swap (s.zone[(size_t) a], s.zone[(size_t) o]); std::swap (s.nZones[(size_t) a], s.nZones[(size_t) o]); std::swap (s.layerCurve[(size_t) a], s.layerCurve[(size_t) o]); std::swap (s.opEnv[(size_t) a], s.opEnv[(size_t) o]); std::swap (s.drawn[(size_t) a], s.drawn[(size_t) o]); std::swap (s.slice[(size_t) a], s.slice[(size_t) o]); std::swap (s.nSlices[(size_t) a], s.nSlices[(size_t) o]);
                for (auto& t : s.tie) if (t.used()) { t.from = (std::int8_t) turn (t.from); t.to = (std::int8_t) turn (t.to); } for (auto& r : s.row) if (r.used()) { if (r.dest < pFilters) r.dest = (std::int16_t) layerP (turn (r.dest / kLayerP), r.dest % kLayerP); else if (r.dest >= sLayers && r.dest < sFilters) r.dest = (std::int16_t) layerS (turn ((r.dest - sLayers) / kLayerS), (r.dest - sLayers) % kLayerS); for (auto* q : { &r.source, &r.via }) if (*q >= mLayer1 && *q < mMacro1) *q = (std::int16_t) (mLayer1 + turn (*q - mLayer1)); } });
            for (int i = 0; i < kLayerP; ++i) { h.change (layerP (a, i), B[(size_t) i]); h.change (layerP (o, i), A[(size_t) i]); } h.look (o, h.tie); h.status = "Layers " + Str (a + 1) + " and " + Str (o + 1) + " changed places, with their ties."; getParentComponent()->repaint();
        }
    };
#if CABAL_FX
    struct InputCell : Ctl
    {
        explicit InputCell (Host& x) : Ctl (x) { setWantsKeyboardFocus (true); setTitle ("Input"); tip = "The track itself. Click to open it: its level, how it strikes notes, and how to record it."; } bool was = false; Light L; std::pair<Col, Tint> tint;
        void tick() override { if (h.sounding || was || L.busy()) repaint(); was = h.sounding; }
        void paint (G& g) override
        {
            const auto r = getLocalBounds().toFloat(); const bool sel = h.onInput, mute = h.on (pInMute); const Col k = slotPage (kInput), kd = slotCol (kInput); const float a = mute ? 0.4f : 1.0f; const bool on = h.sounding && h.v.inputLevel > 0.0005f && ! mute;
card (g, r, sel); ring (g, r, 6);
            if (on && &T() == &kDark) halo (g, { 15, 16 }, 9, k, 0.8f); g.setColour (mute ? col (T().line2) : k); g.fillEllipse (R (8, 8).withCentre ({ 15, 16 })); text (g, "Input", R (24, 7, 60, 18), plex (13, 2), col (sel ? T().accentText : T().text, a));
            const R w (10, 28, 68 - kLess, 28); { float pk = 0.02f; for (float x : h.v.inputWave) pk = juce::jmax (pk, std::abs (x)); if (tint.first != kd) tint = { kd, Tint (kd) }; L.owner (&h); lightScope (L, g, w, h.v.inputWave.data(), 96, pk, tint.second, on ? levelOf (h.v.inputLevel) : 0.0f, h.beat, T().inset); }
            corners (g, w, 4, col (sel ? T().panel : T().card)); meterRow (g, R (87 - kLess, 51, 52, 4), on ? juce::jlimit (0.0f, 1.0f, 1 + juce::Decibels::gainToDecibels (h.v.inputLevel, -48.0f) / 48) : 0.0f, k, 14, col (T().line2, 0.6f));
        }
        void mouseUp (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) { h.lookInput(); getParentComponent()->repaint(); } }
        bool keyPressed (const juce::KeyPress& k) override { if (! k.isKeyCode (juce::KeyPress::returnKey)) return false; h.lookInput(); getParentComponent()->repaint(); return true; }
    };
#endif
    struct Spirits : Page
    {
        explicit Spirits (Host& x) : Page (x)
        {
            for (int l = 0; l < kLayers; ++l)
            {
                const float X = 16 + kCellStep * (float) l - kLess; add<Cell> (R (X + kLess, kCards, kCell, 64), l); auto& m = add<Button> (R (X + kLess + kCell - 42, kCards + 39, 18, 17), "M", [this, l] { h.change (layerP (l, lMute), h.on (layerP (l, lMute)) ? 0.0f : 1.0f); }); m.on = [this, l] { return h.on (layerP (l, lMute)); }; m.fill = col (T().mute); m.tip = "Mute layer " + Str (l + 1); auto& s = add<Button> (R (X + kLess + kCell - 23, kCards + 39, 18, 17), "S", [this, l] { h.change (layerP (l, lSolo), h.on (layerP (l, lSolo)) ? 0.0f : 1.0f); }); s.on = [this, l] { return h.on (layerP (l, lSolo)); }; s.fill = col (T().solo); s.tip = "Hear layer " + Str (l + 1) + " alone"; m.px = s.px = 11; m.onCard = s.onCard = true;
                auto& pan = add<Slider> (R (X + kLess + 56, kCards + 39, kCell - 104, 16), layerP (l, lLevel), "Level", slotPage (l)); pan.setTitle ("Level of layer " + Str (l + 1)); side[(size_t) l] = { &m, &s, &pan };
            }
#if CABAL_FX
            {
                const float X = 16 + kCellStep * 8 - kLess; add<InputCell> (R (X + kLess, kCards, kCell, 64)); auto key = [&] (float x, const char* n, int c, Col k, const char* tip) { auto& b = add<Button> (R (X + x, kCards + 7, 18, 17), n, [this, c] { h.change (c, h.on (c) ? 0.0f : 1.0f); }); b.on = [this, c] { return h.on (c); }; b.fill = k; b.tip = tip; b.px = 11; b.onCard = true; };
                key (103, "M", pInMute, col (T().mute), "Mute the input"); key (123, "S", pInSolo, col (T().solo), "Hear the input alone"); add<Slider> (R (X + 81, kCards + 30, 64, 16), pInPan, "Pan", slotPage (kInput)).setTitle ("Pan of the input");
            }
#endif
            auto roomy = [] (Panel& p) -> Panel& { p.pad = 12; p.trayY = 12; p.trayH = 26; return p; };
            const Col a = col (T().text2);
            auto& ti = roomy (panel (R (16, kMid, 618, 100), { { "Ties", a }, { "All 0", a } }, [] (Panel& p, int t)
            {
                const float W = (float) p.getWidth(), hh = (float) p.getHeight(); if (t == 0) p.add<TieCircle> (R (kPad, 47, W - 2 * kPad, hh - 47 - kPad), false); else tieList (p, 48, 34);
            })); ti.retab = [this, a] { return std::vector<Panel::Tab> { { "Ties", a }, { "All " + Str (tieCount (h)), a } }; };
            auto& mp = roomy (panel (R (646, kMid, 618, 100), { { "Mix pad", a, 0, [this] { return h.rowsOf (pPadX) + h.rowsOf (pPadY) > 0 || h.get (pPadX) != 0 || h.get (pPadY) != 0; } } }, [] (Panel& p, int)
            {
                Host& H = p.h; const float W = (float) p.getWidth(), hh = (float) p.getHeight(); p.note (R (kPad + 6, 14, 200, 22), "Mix pad", col (T().text), 12).f = fell (19);
                { const R r (kPad, 47, W - 2 * kPad, hh - 47 - 106); auto& d = p.display (r, [&H] (G& g, R q) { drawPad (g, q.withTrimmedTop (18), H, true); }); d.head = "Drag the dot between the layers"; d.mouse = [&H, r] (const juce::MouseEvent& e, int w) { padMouse (H, e.withNewPosition (e.position.translated (0, -18)), w, r.withZeroOrigin().withTrimmedBottom (18)); }; const int c[4] = { pCloseness, pPadSpread, pPadSmooth, pPadDepth }; const char* n[4] = { "Closeness", "Spread", "Smooth", "Depth" }; for (int i = 0; i < 4; ++i) p.dial (c[i], kPad + (W - 2 * kPad) / 4 * ((float) i + 0.5f), hh - 68, 22, n[i], col (T().value)); }
            })); top = { &ti, &mp };
            auto mod = [this] (const char* n, int count, int first, Col k) { std::vector<Panel::Tab> t; for (int i = 0; i < count; ++i) t.push_back ({ Str (n) + Str (i + 1), k, first + i, [this, s = first + i] { return h.rowsFrom (s) > 0; }, i == 0 ? Str() : Str (i + 1) }); return t; };      // Env 1, 2, 3, 4: the family's name once
            auto low = [this] (int i, std::vector<Panel::Tab> t, std::function<void (Panel&, int)> b) { auto& p = panel (R (16, kMid + 10, 100, 100), std::move (t), std::move (b)); p.pad = 10; p.trayY = 10; p.trayH = 24; p.flip = [this, i] { juce::Component::SafePointer<juce::Component> q (this); juce::MessageManager::callAsync ([q, this, i] { if (q != nullptr) open (opened == i ? -1 : i); }); }; mods[(size_t) i] = &p; };
            auto t = mod ("Steps ", 2, mSeq1, col (T().fam[famSeq])); for (auto& q : mod ("Random ", 2, mRnd1, col (T().fam[famRnd]))) t.push_back (q); t.push_back ({ "Hands", col (T().fam[famPlayed]), 0, [this] { for (int s = mVel; s <= mWheel; ++s) if (h.rowsFrom (s)) return true; return false; } }); t.push_back ({ "Layers", col (T().fam[famLayer]), 0, [this] { for (int s = mLayer1; s < mMacro1; ++s) if (h.rowsFrom (s)) return true; return false; } }); t.push_back ({ "Plant", srcCol (mPlant1), 0, [this] { for (int s = mPlant1; s < kSources; ++s) if (h.rowsFrom (s)) return true; return false; } });
            low (0, mod ("Env ", 4, mEnv1, col (T().fam[famEnv])), envs); low (1, mod ("LFO ", 6, mLfo1, col (T().fam[famLfo])), lfos); low (2, t, steps);
            for (int i = 0; i < 3; ++i) { auto& b = add<Button> (R (0, 0, 24, 24), "Dials", mods[(size_t) i]->flip); b.icon = [this, i] (G& g, R r, Col c) { const bool o = opened == i; const float d = o ? -1.0f : 1.0f, x = r.getCentreX(), y = r.getCentreY(); juce::Path q; q.startNewSubPath (x - 2.4f * d, y - 4.5f); q.lineTo (x + 2.4f * d, y); q.lineTo (x - 2.4f * d, y + 4.5f); g.setColour (c); g.strokePath (q, juce::PathStrokeType (1.6f)); }; static const char* const nm[] = { "Envelope dials", "LFO dials", "Steps dials" }; b.setTitle (nm[i]); b.tip = "Opens and closes the dials. A click on the title line in the picture does the same."; arrow[(size_t) i] = &b; }
            foot = &footBar (*this, R (16, 756, 1248, 44), 0, true); foot->onTab = [this] (int) { layout(); for (auto* p : top) p->make(); for (auto* p : mods) p->make(); }; opened = savedOpen(); layout();
        }
        static constexpr float kCards = 58, kMid = 134; std::array<Panel*, 2> top {}; std::array<Panel*, 3> mods {}; std::array<Button*, 3> arrow {}; Panel* foot = nullptr; int opened = -1;
        void layout()                                                                        // the strip at the foot takes 44, or 104 with a player open; the modulators 136; the displays have the rest
        {
            const int hf = foot->cur == 0 ? 44 : 104, yf = 798 - hf, hm = 232, ym = yf - 12 - hm; foot->setBounds (16, yf, 1248, hf); for (auto* p : top) p->setBounds (p->getX(), (int) kMid, p->getWidth(), ym - 12 - (int) kMid);
            static const int w[4][3] = { { 392, 392, 440 }, { 674, 244, 306 }, { 244, 674, 306 }, { 275, 275, 674 } }; int x = 16; for (int i = 0; i < 3; ++i) { const int q = w[opened + 1][i]; mods[(size_t) i]->trayW = (float) q - 20 - 28; mods[(size_t) i]->setBounds (x, ym, q, hm); arrow[(size_t) i]->setBounds (x + q - 32, ym + 10, 24, 24); arrow[(size_t) i]->toFront (false); x += q + 12; }
        }
        void open (int m) { opened = m; saveOpen (m); layout(); for (auto* p : mods) p->make(); repaint(); }
        struct Side { Button *m, *s; Slider* pan; }; std::array<Side, 8> side {};
        void tick() override { for (int l = 0; l < kLayers; ++l) { const bool on = h.engineOf (l) < kEngines; side[(size_t) l].m->setVisible (on); side[(size_t) l].s->setVisible (on); side[(size_t) l].pan->setVisible (on); } Page::tick(); }
    };
    std::unique_ptr<Page> makeSpirits (Host& h) { return std::make_unique<Spirits> (h); }
}
