#pragma once
#include <map>

// Card effects (opt-in, off by default): a finish on each card that says what the card does, cut stone and an ominous glow.
// Made for the wide Hand from Beastiary 1.21.0's look; a plugin turns it on with one line (sk::ui::Editor::enableCardFx(),
// sk::rite::Editor::enableSeal(), sk::con::Console::enableGlass()). A plugin that does not call it looks exactly as before.
//
//   - One switch for every plugin on this computer: Full, Calm or Off (Off is the default), kept in
//     AudioSummoner/card-effects.txt; every open window follows a change within two seconds.
//   - The finishes have a meaning: gilt for the main card, prism for pitch and harmony, spectral for space and distance,
//     void for dark, low or destructive settings, moonsilver for output and level (guessFinish() reads the card's name).
//   - Motion only when it tells you something: a card pops when a control on it changes under your hand, every card pops on a
//     preset load, the glow follows the input level. At rest nothing moves but a rare slow shine (Full only).
//   - Calm: the same finishes at about half strength, smaller pops, no shine, the fog still.
//   - All drawing is procedural (no image from anywhere else). Plain JUCE: nothing from the rest of the kit.
//
// CPU: the stone and the finish textures are made once (the stone on a background thread) and only blitted; nothing repaints at rest.

#include <juce_gui_basics/juce_gui_basics.h>
#include <atomic>
#include <thread>
#include <mutex>
#include <array>
#include <vector>
#include <chrono>
#include <cstdlib>
#include <algorithm>
#include <functional>

namespace sk::fx
{
    //==========================================================================
    // The switch: 0 = Off (the default), 1 = Calm, 2 = Full. Saved for the user, shared by every plugin.
    enum Mode { off = 0, calm = 1, full = 2 };

    inline juce::File prefFile()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("AudioSummoner").getChildFile ("card-effects.txt");
    }
    // The file holds the switch and the choices under it: "fx=2", "tex=1", "embers=1", "circle=0", "cracks=1" (one per line; a missing key = its default)
    enum Texture { stoneTex = 0, boneTex = 1, obsidianTex = 2 };
    enum Extra { embersFx = 1, circleFx = 2, cracksFx = 4 };
    struct Prefs { int fx = off, tex = stoneTex, extras = 0; };
    inline int prefKey (const juce::String& s, const char* key, int def, int hi)
    {
        const juce::String k (juce::String (key) + "=");
        int at = 0;
        while ((at = s.indexOf (at, k)) >= 0)
        {
            if (at == 0 || ! juce::CharacterFunctions::isLetter (s[at - 1])) return juce::jlimit (0, hi, s.substring (at + k.length(), at + k.length() + 1).getIntValue());
            at += k.length();
        }
        return def;
    }
    inline Prefs readPrefs()
    {
        const auto s = prefFile().loadFileAsString();
        Prefs p;
        p.fx = prefKey (s, "fx", off, 2);
        p.tex = prefKey (s, "tex", stoneTex, 2);
        p.extras = (prefKey (s, "embers", 0, 1) ? embersFx : 0) | (prefKey (s, "circle", 0, 1) ? circleFx : 0) | (prefKey (s, "cracks", 0, 1) ? cracksFx : 0);
        // (the screenshot tool)
        if (const char* e = std::getenv ("SK_CARD_FX")) p.fx = juce::jlimit (0, 2, std::atoi (e));
        if (const char* e = std::getenv ("SK_CARD_TEX")) { const juce::String t (e); p.tex = t == "bone" ? boneTex : (t == "obsidian" ? obsidianTex : stoneTex); }
        if (const char* e = std::getenv ("SK_CARD_EXTRA")) { const juce::String t (e); p.extras = (t.contains ("embers") ? embersFx : 0) | (t.contains ("circle") ? circleFx : 0) | (t.contains ("cracks") ? cracksFx : 0); }
        return p;
    }
    inline int readPref() { return readPrefs().fx; }
    inline std::atomic<int>& modeRef()   { static std::atomic<int> m { readPrefs().fx }; return m; }
    inline std::atomic<int>& texRef()    { static std::atomic<int> m { readPrefs().tex }; return m; }
    inline std::atomic<int>& extrasRef() { static std::atomic<int> m { readPrefs().extras }; return m; }
    inline std::atomic<juce::int64>& readAt() { static std::atomic<juce::int64> t { juce::Time::currentTimeMillis() }; return t; }
    // the current mode (another plugin's window may have changed it: the file is read again every second and a half)
    inline int mode()
    {
        const auto now = juce::Time::currentTimeMillis();
        if (now - readAt().load() > 1500) { readAt() = now; const auto p = readPrefs(); modeRef() = p.fx; texRef() = p.tex; extrasRef() = p.extras; }
        return modeRef().load();
    }
    inline int texture() { mode(); return texRef().load(); }
    inline bool extra (int e) { return (mode() != off) && (extrasRef().load() & e) != 0; }
    inline void writePrefs()
    {
        readAt() = juce::Time::currentTimeMillis();
        const auto f = prefFile();
        f.getParentDirectory().createDirectory();
        const int x = extrasRef().load();
        f.replaceWithText ("fx=" + juce::String (modeRef().load()) + "\ntex=" + juce::String (texRef().load())
                           + "\nembers=" + juce::String ((x & embersFx) ? 1 : 0) + "\ncircle=" + juce::String ((x & circleFx) ? 1 : 0)
                           + "\ncracks=" + juce::String ((x & cracksFx) ? 1 : 0) + "\n");
    }
    inline void setMode (int m)     { modeRef() = juce::jlimit (0, 2, m); writePrefs(); }
    inline void setTexture (int t)  { texRef() = juce::jlimit (0, 2, t); writePrefs(); }
    inline void setExtra (int e, bool on) { extrasRef() = on ? (extrasRef().load() | e) : (extrasRef().load() & ~e); writePrefs(); }
    // how lit the obsidian's ember veins are (0..1: the input level; the window that draws them sets it)
    inline std::atomic<float>& glowLevel() { static std::atomic<float> v { 0.0f }; return v; }
    inline const char* modeName (int m) { return m == full ? "Full" : (m == calm ? "Calm" : "Off"); }

    // this plugin's window asked for the plate's stone and fog (sk::ui::Editor::enableCardFx sets it; one binary per plugin)
    inline bool& plateWanted() { static bool b = false; return b; }
    // The opt-in plugin's knobs and sliders are carved stone (a stone cap and thumb with a glowing groove, cut tracks, a cast shadow) while the effects
    // are on (SkUI.h ringKnob3d, slider3d); the same shapes and colours. Off, or in any plugin that does not opt in, they are drawn exactly as before.
    inline bool controls3d() { return plateWanted() && mode() != off; }

    //==========================================================================
    // Noise (deterministic: a fixed integer hash, no random state)
    inline juce::uint32 hash3 (juce::int32 x, juce::int32 y, juce::uint32 s)
    {
        juce::uint32 h = (juce::uint32) x * 0x8da6b343u ^ (juce::uint32) y * 0xd8163841u ^ s * 0xcb1ab31fu;
        h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
        return h;
    }
    inline float hash01 (juce::int32 x, juce::int32 y, juce::uint32 s) { return (float) (hash3 (x, y, s) & 0xffffffu) / 16777215.0f; }

    inline float valueNoise (float x, float y, juce::uint32 s)
    {
        const float fx = std::floor (x), fy = std::floor (y);
        const auto ix = (juce::int32) fx, iy = (juce::int32) fy;
        float tx = x - fx, ty = y - fy;
        tx = tx * tx * (3.0f - 2.0f * tx);
        ty = ty * ty * (3.0f - 2.0f * ty);
        const float a = hash01 (ix, iy, s), b = hash01 (ix + 1, iy, s), c = hash01 (ix, iy + 1, s), d = hash01 (ix + 1, iy + 1, s);
        return a + (b - a) * tx + (c - a) * ty + (a - b - c + d) * tx * ty;
    }

    inline float fbm (float x, float y, juce::uint32 s, int octaves)
    {
        float sum = 0.0f, amp = 0.5f, norm = 0.0f;
        for (int o = 0; o < octaves; ++o)
        {
            sum += amp * valueNoise (x, y, s + (juce::uint32) o * 101u);
            norm += amp;
            x = x * 2.03f + 17.1f; y = y * 2.03f + 9.7f; amp *= 0.5f;
        }
        return sum / norm;
    }

    // A small carved-stone disc for a knob cap or a slider thumb (SkUI.h ringKnob3d, slider3d): grit, a few pits, a slightly chipped edge, lit from the
    // top left. Made once per size and colour on the message thread; `d` is in pixels (the caller asks for twice its drawn size).
    inline const juce::Image& stoneDisc (int d, juce::Colour base)
    {
        static std::map<juce::int64, juce::Image> cache;
        const auto key = ((juce::int64) d << 32) | (juce::int64) base.getARGB();
        if (auto it = cache.find (key); it != cache.end()) return it->second;
        juce::Image im (juce::Image::ARGB, juce::jmax (1, d), juce::jmax (1, d), true);
        const float R = (float) d * 0.5f;
        for (int y = 0; y < d; ++y)
            for (int x = 0; x < d; ++x)
            {
                const float dx = (float) x + 0.5f - R, dy = (float) y + 0.5f - R, dist = std::sqrt (dx * dx + dy * dy);
                const float edge = R - 0.6f - 1.2f * valueNoise (std::atan2 (dy, dx) * 3.0f + 10.0f, 0.0f, 77u);
                if (dist > edge) continue;
                const float n = fbm ((float) x * 0.35f, (float) y * 0.35f, 91u, 4);
                const float pit = hash01 (x, y, 5u) > 0.985f ? -0.25f : 0.0f;
                const float shade = 0.75f + 0.5f * n + pit - 0.21f * (dy / R) - 0.08f * (dx / R);
                im.setPixelAt (x, y, base.withMultipliedBrightness (juce::jlimit (0.2f, 2.2f, shade * 1.6f)).withAlpha (juce::jlimit (0.0f, 1.0f, edge - dist)));
            }
        return cache[key] = im;
    }

    //==========================================================================
    // Stone: an overlay of light and shade (white where the grain catches the light, black in its pits and cracks),
    // so it lays over any face: a lumpy height field lit from the upper left, coarse and fine grain, pits, hairline
    // cracks with a lit lip, and specks of mica and dark mineral.
    inline juce::Image makeStone (int w, int h, float px, juce::uint32 seed)
    {
        juce::Image img (juce::Image::ARGB, w, h, true);
        std::vector<float> ht ((size_t) (w * h));
        const float k = 1.0f / px;   // noise is laid out in window pixels, whatever the image's resolution
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                const float wx = (float) x * k, wy = (float) y * k;
                float v = 0.45f * fbm (wx / 38.0f, wy / 38.0f, seed, 4)            // lumps
                        + 0.30f * fbm (wx / 4.5f, wy / 4.5f, seed + 7u, 3)          // grain
                        + 0.25f * hash01 (x, y, seed + 13u);                        // grit
                const float pit = valueNoise (wx / 2.4f, wy / 2.4f, seed + 29u);
                if (pit > 0.88f) v -= (pit - 0.88f) * 2.4f;                        // small pits
                ht[(size_t) (y * w + x)] = v;
            }
        const juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
        for (int y = 1; y < h - 1; ++y)
            for (int x = 1; x < w - 1; ++x)
            {
                const float* row = &ht[(size_t) (y * w + x)];
                const float dx = (row[1] - row[-1]) * px, dy = (row[w] - row[-w]) * px;
                float v = -(dx + dy) * 0.9f;                                       // light from the upper left
                v += (row[0] - 0.5f) * 0.5f;                                       // hollows hold shadow
                const float wx = (float) x * k, wy = (float) y * k;
                // hairline cracks: thin, wandering, broken into runs (a warped contour, kept only where a second field allows)
                const float wq = fbm (wx / 30.0f, wy / 30.0f, seed + 61u, 2) * 40.0f;
                const float cn = std::abs (fbm ((wx + wq) / 130.0f, (wy - wq) / 130.0f, seed + 41u, 4) - 0.5f);
                const float runs = valueNoise (wx / 90.0f, wy / 90.0f, seed + 71u);
                if (runs > 0.55f)
                {
                    const float cw = 0.0028f * (runs - 0.55f) / 0.45f + 0.0008f;
                    if (cn < cw) v -= 0.75f;                                       // the crack ...
                    else if (cn < cw * 2.2f && dy < 0.0f) v += 0.25f;              // ... with a lit lip
                }
                const float sp = hash01 (x, y, seed + 53u);
                if (sp > 0.9985f) v += 0.8f;                                      // mica
                else if (sp < 0.01f) v -= 0.45f;                                  // dark mineral
                v = juce::jlimit (-1.0f, 1.0f, v);
                // light lifts a dark face far more than shade darkens it: keep the light side lower, so the face stays as dark as it was
                const float a = v > 0.0f ? v * 0.38f : -v;
                const juce::uint8 c = v > 0.0f ? 255 : 0;
                bd.setPixelColour (x, y, juce::Colour (c, c, c, (juce::uint8) juce::jlimit (0, 255, (int) (a * 255.0f))));
            }
        return img;
    }

    //==========================================================================
    // The other textures (the TEXTURE row under the switch): overlays like makeStone, but in colour.
    struct Px { float r, g, b, a; };
    inline Px over (Px top, Px bot)   // straight-alpha "over"
    {
        const float a = top.a + bot.a * (1.0f - top.a);
        if (a <= 0.0f) return { 0, 0, 0, 0 };
        auto ch = [&] (float t, float b) { return (t * top.a + b * bot.a * (1.0f - top.a)) / a; };
        return { ch (top.r, bot.r), ch (top.g, bot.g), ch (top.b, bot.b), a };
    }
    inline void putPx (const juce::Image::BitmapData& bd, int x, int y, Px p)
    {
        auto u8 = [] (float v) { return (juce::uint8) juce::jlimit (0, 255, (int) (v * 255.0f + 0.5f)); };
        bd.setPixelColour (x, y, juce::Colour (u8 (p.r), u8 (p.g), u8 (p.b), u8 (juce::jlimit (0.0f, 1.0f, p.a))));
    }
    // light from the upper left on a height field: >0 lit, <0 shade
    inline float litAt (const std::vector<float>& ht, int w, int x, int y, float px, float gain)
    {
        const float* row = &ht[(size_t) (y * w + x)];
        return -((row[1] - row[-1]) + (row[w] - row[-w])) * px * gain;
    }

    // Ossuary bone: yellowed, fibrous grain running across, pores, faint carved ridges, fine brown cracks
    inline juce::Image makeBone (int w, int h, float px, juce::uint32 seed)
    {
        juce::Image img (juce::Image::ARGB, w, h, true);
        std::vector<float> ht ((size_t) (w * h)), wash ((size_t) (w * h));
        const float k = 1.0f / px;
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                const float wx = (float) x * k, wy = (float) y * k;
                const float warp = fbm (wx / 70.0f, wy / 70.0f, seed, 2) * 36.0f;
                const float fibre = fbm ((wx + warp) / 110.0f, (wy + warp) / 3.2f, seed + 3u, 3);
                const float lumps = fbm (wx / 55.0f, wy / 55.0f, seed + 5u, 4);
                const float zone = juce::jlimit (0.0f, 1.0f, (valueNoise (wx / 210.0f, wy / 210.0f, seed + 31u) - 0.55f) * 4.0f);
                const float ridge = std::pow (0.5f + 0.5f * std::sin ((wy + warp * 1.6f) / 24.0f * 6.2832f), 4.0f) * zone;
                float v = 0.50f * lumps + 0.10f * fibre - 0.22f * ridge + 0.10f * hash01 (x, y, seed + 9u);
                const float pore = valueNoise (wx / 2.6f, wy / 2.6f, seed + 21u) * (0.6f + 0.4f * valueNoise (wx / 30.0f, wy / 30.0f, seed + 23u));
                if (pore > 0.70f) v -= (pore - 0.70f) * 1.6f;
                ht[(size_t) (y * w + x)] = v;
                wash[(size_t) (y * w + x)] = lumps;
            }
        const juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
        const Px ivory { 0.86f, 0.78f, 0.58f, 0.0f }, umber { 0.16f, 0.10f, 0.04f, 0.0f };
        for (int y = 1; y < h - 1; ++y)
            for (int x = 1; x < w - 1; ++x)
            {
                const float wx = (float) x * k, wy = (float) y * k;
                const float hv = ht[(size_t) (y * w + x)];
                float v = litAt (ht, w, x, y, px, 0.8f) + (hv - 0.5f) * 0.45f;
                const float wq = fbm (wx / 24.0f, wy / 24.0f, seed + 61u, 2) * 30.0f;
                const float cn = std::abs (fbm ((wx + wq) / 80.0f, (wy - wq) / 80.0f, seed + 41u, 4) - 0.5f);
                const float runs = valueNoise (wx / 60.0f, wy / 60.0f, seed + 71u);
                bool crack = false;
                if (runs > 0.5f && cn < 0.0016f + 0.002f * (runs - 0.5f)) { v -= 0.7f; crack = true; }
                v = juce::jlimit (-1.0f, 1.0f, v);
                Px p = ivory; p.a = 0.20f + 0.14f * wash[(size_t) (y * w + x)];       // a yellowed wash
                Px s = v > 0.0f ? Px { 1.0f, 0.95f, 0.82f, v * 0.42f } : Px { umber.r, umber.g, umber.b, -v * (crack ? 1.0f : 0.85f) };
                putPx (bd, x, y, over (s, p));
            }
        return img;
    }

    // Obsidian: black glass in conchoidal facets (rippled shells meeting at sharp lit edges), hard pinpoint highlights; its ember veins go in
    // their own image (`veins`), drawn over it as bright as the sound is loud
    inline juce::Image makeObsidian (int w, int h, float px, juce::uint32 seed, juce::Image& veins)
    {
        juce::Image img (juce::Image::ARGB, w, h, true);
        std::vector<float> ht ((size_t) (w * h)), edge ((size_t) (w * h));
        const float k = 1.0f / px, cell = 120.0f;
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                const float wx = (float) x * k, wy = (float) y * k;
                const int cx = (int) std::floor (wx / cell), cy = (int) std::floor (wy / cell);
                float d1 = 1.0e9f, d2 = 1.0e9f, ox = 0, oy = 0;
                for (int j = -1; j <= 1; ++j)
                    for (int i = -1; i <= 1; ++i)
                    {
                        const float fx = ((float) (cx + i) + hash01 (cx + i, cy + j, seed + 1u)) * cell;
                        const float fy = ((float) (cy + j) + hash01 (cx + i, cy + j, seed + 2u)) * cell;
                        const float d = std::hypot (wx - fx, wy - fy);
                        if (d < d1) { d2 = d1; d1 = d; ox = fx; oy = fy; } else if (d < d2) d2 = d;
                    }
                juce::ignoreUnused (ox, oy);
                const float shell = std::sin (d1 / 6.5f) * std::exp (-d1 / 70.0f);   // the rippled shell of a fracture
                ht[(size_t) (y * w + x)] = 0.35f * shell + 0.5f * fbm (wx / 160.0f, wy / 160.0f, seed + 4u, 3) + 0.02f * hash01 (x, y, seed + 5u);
                edge[(size_t) (y * w + x)] = d2 - d1;
            }
        veins = juce::Image (juce::Image::ARGB, w, h, true);
        const juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
        const juce::Image::BitmapData vd (veins, juce::Image::BitmapData::writeOnly);
        for (int y = 1; y < h - 1; ++y)
            for (int x = 1; x < w - 1; ++x)
            {
                const float wx = (float) x * k, wy = (float) y * k;
                const float l = litAt (ht, w, x, y, px, 1.4f);
                Px p { 0.01f, 0.01f, 0.02f, 0.34f };                                  // the glass darkens the face
                const float spec = std::pow (juce::jlimit (0.0f, 1.0f, l * 1.8f), 6.0f);
                if (spec > 0.0f) p = over ({ 0.85f, 0.88f, 1.0f, spec * 0.75f }, p);   // hard glassy highlight
                if (l < 0.0f) p = over ({ 0, 0, 0, juce::jmin (0.6f, -l * 0.6f) }, p);
                const float e = edge[(size_t) (y * w + x)];
                if (e < 0.9f) p = over ({ 0.75f, 0.78f, 0.9f, 0.12f * (1.0f - e / 0.9f) }, p);   // a sharp facet edge catches the light
                // ember veins
                const float wq = fbm (wx / 40.0f, wy / 40.0f, seed + 61u, 2) * 50.0f;
                const float cn = std::abs (fbm ((wx + wq) / 170.0f, (wy - wq) / 170.0f, seed + 41u, 4) - 0.5f);
                const float runs = valueNoise (wx / 110.0f, wy / 110.0f, seed + 71u);
                if (runs > 0.56f)
                {
                    const float r = (runs - 0.56f) / 0.44f;
                    const float core = 0.0007f + 0.0010f * r, glow = 0.004f + 0.010f * r;
                    if (cn < core) putPx (vd, x, y, { 1.0f, 0.78f, 0.35f, 1.0f });
                    else if (cn < glow) { const float t = 1.0f - (cn - core) / (glow - core); putPx (vd, x, y, { 1.0f, 0.22f, 0.04f, 0.9f * t * t }); }
                    if (cn < glow * 1.3f) p = over ({ 0.05f, 0.0f, 0.0f, 0.5f }, p);   // the vein's dark bed, seen when it is unlit
                }
                putPx (bd, x, y, p);
            }
        return img;
    }

    // One slab of the chosen texture for the whole window, made on a background thread (about a second) the first time that texture is shown,
    // and shared by every window; and the plate's own copy, with its darkened edges baked in, so the plate (which repaints all the time)
    // draws one image. Obsidian also has its ember veins, drawn over it as bright as the input is loud (glowLevel()).
    struct Stone
    {
        static constexpr float res = 2.0f;   // image pixels per window pixel (sharp at 200 %)
        static inline const juce::Rectangle<int> plateArea { 20, 62, 860, 212 };   // sk::ui::Editor::plateRect
        std::atomic<bool> ready { false };
        juce::Image img, plate, veins, plateVeins;

        static Stone& get() { return get (texture()); }
        static Stone& get (int tex)
        {
            static Stone s[3];
            auto& st = s[juce::jlimit (0, 2, tex)];
            std::call_once (st.once, [&st, tex]
            {
                st.material = juce::jlimit (0, 2, tex);
                if (std::getenv ("SK_CARD_TEX") != nullptr) st.build();   // (the screenshot tool: ready before the first frame)
                else st.worker = std::thread ([&st] { st.build(); });
            });
            return st;
        }
        ~Stone() { if (worker.joinable()) worker.join(); }   // (the plugin can be unloaded while it is still being made)

        // draw the texture that lies under `dest` (in window coordinates `windowArea`), at this strength
        void draw (juce::Graphics& g, juce::Rectangle<float> dest, juce::Rectangle<float> windowArea, float alpha) const
        {
            if (! ready.load()) return;
            const auto src = (windowArea * res).getSmallestIntegerContainer().getIntersection (img.getBounds());
            if (src.isEmpty()) return;
            g.setOpacity (alpha);
            g.drawImage (img, dest.getX(), dest.getY(), dest.getWidth(), dest.getHeight(), src.getX(), src.getY(), src.getWidth(), src.getHeight());
            if (veins.isValid())
            {
                g.setOpacity (juce::jlimit (0.0f, 1.0f, alpha * 1.4f * (0.30f + 0.70f * glowLevel().load())));
                g.drawImage (veins, dest.getX(), dest.getY(), dest.getWidth(), dest.getHeight(), src.getX(), src.getY(), src.getWidth(), src.getHeight());
            }
            g.setOpacity (1.0f);
        }

        void drawPlate (juce::Graphics& g, juce::Rectangle<float> dest) const
        {
            if (! ready.load()) return;
            g.drawImage (plate, dest, juce::RectanglePlacement::stretchToFit);
        }
        void drawPlateVeins (juce::Graphics& g, juce::Rectangle<float> dest, float level) const
        {
            if (! ready.load() || ! plateVeins.isValid()) return;
            g.setOpacity (juce::jlimit (0.0f, 1.0f, 0.55f * (0.30f + 0.70f * level)));
            g.drawImage (plateVeins, dest, juce::RectanglePlacement::stretchToFit);
            g.setOpacity (1.0f);
        }

    private:
        std::thread worker;
        std::once_flag once;
        int material = stoneTex;

        void build()
        {
            const int w = (int) (900 * res), h = (int) (624 * res);
            juce::Image v;
            auto stone = material == boneTex     ? makeBone (w, h, res, 0xb0e5u)
                       : material == obsidianTex ? makeObsidian (w, h, res, 0x0b51u, v)
                                                 : makeStone (w, h, res, 0x5701e5u);
            // the plate: the texture at 40 %, then the edges sinking into shadow (black up to 45 % at the corners)
            const auto pa = (plateArea.toFloat() * res).toNearestInt();
            juce::Image pl (juce::Image::ARGB, pa.getWidth(), pa.getHeight(), true);
            {
                const juce::Image::BitmapData src (stone, juce::Image::BitmapData::readOnly);
                const juce::Image::BitmapData dst (pl, juce::Image::BitmapData::writeOnly);
                const float cx = (float) pa.getWidth() * 0.5f, cy = (float) pa.getHeight() * 0.5f;
                const float ex = (float) pa.getWidth() * 0.52f, ey = (float) pa.getHeight() * 0.75f, rad = std::sqrt (ex * ex + ey * ey);
                for (int y = 0; y < pa.getHeight(); ++y)
                    for (int x = 0; x < pa.getWidth(); ++x)
                    {
                        const auto sc = src.getPixelColour (pa.getX() + x, pa.getY() + y);
                        const float d = std::hypot ((float) x - cx, (float) y - cy) / rad;
                        const Px top { sc.getFloatRed(), sc.getFloatGreen(), sc.getFloatBlue(), sc.getFloatAlpha() * 0.40f };
                        putPx (dst, x, y, over (top, { 0, 0, 0, 0.45f * juce::jlimit (0.0f, 1.0f, d) }));
                    }
            }
            img = stone;
            plate = pl;
            if (v.isValid()) { veins = v; plateVeins = v.getClippedImage (pa).createCopy(); }
            ready = true;
        }
    };

    // The spectral finish: a field of drifting hues (made once), slid about under the light
    inline const juce::Image& iridescence()
    {
        static const juce::Image img = []
        {
            const int w = 360, h = 440;
            juce::Image im (juce::Image::ARGB, w, h, true);
            const juce::Image::BitmapData bd (im, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                {
                    const float n = fbm ((float) x / 90.0f, (float) y / 90.0f, 0x1ade5u, 3);
                    const float hue = std::fmod ((float) (x + y) / 520.0f + n * 1.6f, 1.0f);
                    const float sw = 0.55f + 0.45f * std::sin (n * 19.0f);                 // bands of more and less colour
                    bd.setPixelColour (x, y, juce::Colour::fromHSV (hue, 0.85f, 1.0f, juce::jlimit (0.0f, 1.0f, sw)));
                }
            return im;
        }();
        return img;
    }

    // The gilt and moonsilver finishes: fine brushed streaks (made once)
    inline const juce::Image& brushed()
    {
        static const juce::Image img = []
        {
            const int w = 360, h = 440;
            juce::Image im (juce::Image::ARGB, w, h, true);
            const juce::Image::BitmapData bd (im, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                {
                    // streaks along a slight diagonal: long in one direction, fine across
                    const float u = (float) x * 0.96f + (float) y * 0.28f, v = (float) y * 0.96f - (float) x * 0.28f;
                    const float s = valueNoise (u / 60.0f, v / 0.9f, 0xb2u) * 0.7f + valueNoise (u / 14.0f, v / 2.2f, 0xb3u) * 0.3f;
                    bd.setPixelColour (x, y, juce::Colours::white.withAlpha (juce::jlimit (0.0f, 1.0f, (s - 0.35f) * 1.6f)));
                }
            return im;
        }();
        return img;
    }

    // A four-pointed glint
    inline void glint (juce::Graphics& g, juce::Point<float> p, float r, juce::Colour c)
    {
        juce::Path s;
        s.startNewSubPath (p.x, p.y - r);
        s.quadraticTo (p.x, p.y, p.x + r, p.y);
        s.quadraticTo (p.x, p.y, p.x, p.y + r);
        s.quadraticTo (p.x, p.y, p.x - r, p.y);
        s.quadraticTo (p.x, p.y, p.x, p.y - r);
        g.setColour (c);
        g.fillPath (s);
        g.setColour (c.withMultipliedAlpha (0.35f));
        g.fillEllipse (p.x - r * 0.45f, p.y - r * 0.45f, r * 0.9f, r * 0.9f);
    }

    // The ominous light's two colours, Beastiary's for every plugin (its glow green and the wine of its window's back)
    inline juce::Colour bile()   { return juce::Colour (0xff18200f); }
    inline juce::Colour wine()   { return juce::Colour (0xff8a1a3c); }

    //==========================================================================
    // A picture kept at the screen's own resolution, so drawing it is a plain copy (no resampling every frame); remade when the
    // scale changes (another monitor, the window's size) or when asked.
    struct DeviceCache
    {
        juce::Image img;
        float scale = 0.0f;
        juce::Rectangle<float> size;

        template <class Fn>
        void draw (juce::Graphics& g, juce::Rectangle<float> dest, Fn&& build, bool rebuild = false)
        {
            const float s = juce::jmax (0.25f, g.getInternalContext().getPhysicalPixelScaleFactor());
            if (rebuild || ! img.isValid() || std::abs (s - scale) > 1.0e-3f || size.getWidth() != dest.getWidth() || size.getHeight() != dest.getHeight())
            {
                scale = s; size = dest.withZeroOrigin();
                img = juce::Image (juce::Image::ARGB, juce::jmax (1, juce::roundToInt (dest.getWidth() * s)), juce::jmax (1, juce::roundToInt (dest.getHeight() * s)), true);
                juce::Graphics ig (img);
                ig.addTransform (juce::AffineTransform::scale (s));
                build (ig, size);
            }
            g.setOpacity (1.0f);   // (whatever colour the caller left set must not fade the copy)
            g.drawImageTransformed (img, juce::AffineTransform::scale (1.0f / scale).translated (dest.getX(), dest.getY()));
        }
    };

    //==========================================================================
    // The plate: stone and a low fog under the plot (drawn first), and an ominous rim (drawn last, at the edges only).
    // `t` = seconds, `level` = the input level 0..1 (the fog and the rim swell with what you feed it). Calm: the fog stands still.
    // The fog is worked out at a quarter of the plate's size (it is soft anyway) and kept with the stone in one picture, remade ten
    // times a second (Full) or only when the level moves (Calm).
    class PlateFx
    {
    public:
        void under (juce::Graphics& g, juce::Rectangle<float> b, float t, float level, bool calmMode)
        {
            const int texNow = texture();
            const bool stoneNow = Stone::get().ready.load();
            if (calmMode) t = 0.0f;
            const float lq = std::round (level * 12.0f) / 12.0f;   // (the fog follows the level in small steps)
            const bool fresh = stoneNow != stoneDone || texNow != texDone || calmMode != wasCalm || (calmMode ? lq != fogL : (t - fogT >= 0.1f || t < fogT));
            if (stoneNow != stoneDone || texNow != texDone) stone = {};
            stoneDone = stoneNow;
            texDone = texNow;
            wasCalm = calmMode;
            if (fresh) { fogT = t; fogL = lq; }
            layer.draw (g, b, [&] (juce::Graphics& lg, juce::Rectangle<float> area)
            {
                stone.draw (lg, area, [] (juce::Graphics& sg, juce::Rectangle<float> a) { Stone::get().drawPlate (sg, a); });
                Stone::get().drawPlateVeins (lg, area, (calmMode ? 0.5f : 1.0f) * lq);
                makeFog (t, (calmMode ? 0.5f : 1.0f) * lq, area, calmMode ? 0.6f : 1.0f);
                lg.drawImage (fog, area.withTop (area.getBottom() - (float) fog.getHeight() * kFogQ), juce::RectanglePlacement::stretchToFit);
            }, fresh);
        }

        // the rim: lit by the sound only (no breathing at rest)
        void over (juce::Graphics& g, juce::Rectangle<float> b, float level, bool calmMode)
        {
            const auto c = bile().interpolatedWith (wine(), 0.35f);
            for (int i = 0; i < 4; ++i)
            {
                const float a = (0.10f + (calmMode ? 0.18f : 0.35f) * level) * (1.0f - (float) i * 0.24f);
                g.setColour (c.withAlpha (a * 0.6f));
                g.drawRoundedRectangle (b.reduced (1.0f + (float) i * 2.0f), 10.0f, 2.0f);
            }
        }

    private:
        static constexpr int kFogQ = 4;
        DeviceCache stone, layer;
        bool stoneDone = false, wasCalm = false;
        int texDone = -1;
        float fogT = -1.0f, fogL = -1.0f;
        juce::Image fog;

        void makeFog (float t, float level, juce::Rectangle<float> b, float strength)
        {
            constexpr int q = kFogQ;
            const float top = b.getHeight() * 0.30f;   // (nothing above this: the banks stay low)
            const int w = juce::jmax (2, (int) b.getWidth() / q), h = juce::jmax (2, (int) (b.getHeight() - top) / q);
            if (fog.getWidth() != w || fog.getHeight() != h) fog = juce::Image (juce::Image::ARGB, w, h, true);
            struct Blob { float x, y, rx, ry, a; juce::Colour c; };
            std::array<Blob, 5> bl {};
            for (int i = 0; i < 5; ++i)   // slow banks of fog along the foot, wine and bile
            {
                const float ph = t * (0.05f + 0.013f * (float) i) + (float) i * 1.7f;
                const float r = (110.0f + 40.0f * std::sin (ph * 0.9f)) / (float) q;
                bl[(size_t) i] = { (float) w * (0.5f + 0.48f * std::sin (ph)),
                                   (float) h - (10.0f + 26.0f * (0.5f + 0.5f * std::sin (ph * 1.7f + 1.0f))) / (float) q,
                                   r, r * 0.6f,
                                   ((i % 2 ? 0.20f : 0.10f) * 0.8f + 0.14f * level) * strength,
                                   i % 2 ? wine() : bile() };
            }
            const juce::Image::BitmapData bd (fog, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                {
                    float r = 0.0f, gg = 0.0f, bb = 0.0f, a = 0.0f;
                    for (const auto& o : bl)
                    {
                        const float dx = ((float) x - o.x) / o.rx, dy = ((float) y - o.y) / o.ry;
                        const float k = 1.0f - std::sqrt (dx * dx + dy * dy);
                        if (k <= 0.0f) continue;
                        const float wgt = o.a * k;
                        r += o.c.getFloatRed() * wgt; gg += o.c.getFloatGreen() * wgt; bb += o.c.getFloatBlue() * wgt; a += wgt;
                    }
                    if (a > 1.0f) { r /= a; gg /= a; bb /= a; a = 1.0f; }
                    auto* px = reinterpret_cast<juce::PixelARGB*> (bd.getPixelPointer (x, y));
                    px->setARGB ((juce::uint8) (a * 255.0f), (juce::uint8) juce::jmin (255.0f, r * 255.0f),
                                 (juce::uint8) juce::jmin (255.0f, gg * 255.0f), (juce::uint8) juce::jmin (255.0f, bb * 255.0f));   // (premultiplied)
                }
        }
    };

    // A slow ring of runes round a point, lit by the input (Beastiary's listener)
    inline void sigil (juce::Graphics& g, juce::Point<float> c, float t, float level)
    {
        const float r = 24.0f, a = 0.18f + 0.55f * level;
        g.setColour (bile().withAlpha (a * 0.5f));
        g.drawEllipse (c.x - r, c.y - r * 0.55f, r * 2.0f, r * 1.1f, 0.8f);
        for (int i = 0; i < 9; ++i)
        {
            const float ang = t * 0.25f + (float) i / 9.0f * juce::MathConstants<float>::twoPi;
            const juce::Point<float> p (c.x + r * std::cos (ang), c.y + r * 0.55f * std::sin (ang));
            juce::Path rune;
            const float s = 2.6f;
            rune.startNewSubPath (p.x - s, p.y + s);
            rune.lineTo (p.x, p.y - s);
            rune.lineTo (p.x + s * (i % 2 ? 1.0f : 0.2f), p.y + s * (i % 3 ? 1.0f : -0.2f));
            g.setColour (bile().withAlpha (a));
            g.strokePath (rune, juce::PathStrokeType (0.9f));
        }
    }

    //==========================================================================
    // What a card's finish says about it
    enum Finish { none = 0, gilt, prism, spectral, voidFinish, moonsilver };

    // A guess from the card's name and subtitle: the first card (or the Grand Hand's big card) is gilt; the rest by their words.
    // A card the words do not place keeps the stone and the glow and no finish.
    inline Finish guessFinish (const juce::String& name, const juce::String& sub, int index, bool big)
    {
        if (index == 0 || big) return gilt;
        juce::StringArray words;
        words.addTokens ((name + " " + sub).toLowerCase().retainCharacters ("abcdefghijklmnopqrstuvwxyz "), " ", "");
        words.removeEmptyStrings();
        auto has = [&] (std::initializer_list<const char*> keys)
        {
            for (auto& w : words) for (auto* k : keys) if (w.startsWith (k)) return true;
            return false;
        };
        if (has ({ "output", "out", "level", "loud", "ceiling", "limit", "gain", "mix", "master", "meter", "export", "leave", "volume" })) return moonsilver;
        if (has ({ "space", "room", "reverb", "distance", "place", "echo", "delay", "air", "where", "wide", "width", "stereo", "surround", "pan",
                   "hall", "far", "near", "around", "orbit", "field", "scene", "ambien", "spatial", "position", "travel", "move", "path" })) return spectral;
        if (has ({ "dark", "low", "sub", "bass", "crush", "rot", "grit", "drive", "distort", "corrupt", "doom", "death", "dead", "break", "shatter",
                   "weight", "drop", "menace", "decay", "ruin", "damage", "wound", "blood", "rumble", "thud", "doom", "chaos", "dirt", "saturat" })) return voidFinish;
        if (has ({ "pitch", "harmon", "tune", "tuning", "tone", "voice", "chord", "scale", "formant", "shift", "octave", "note", "key", "melod",
                   "sing", "choir", "vowel", "timbre", "colour", "color", "character", "speech", "word" })) return prism;
        return none;
    }

    // One card's state: everything that moves on its face
    struct Face
    {
        float t = 0.0f;                         // the card's own clock (it stops while the card rests)
        float hover = 0.0f;                     // the pointer over it, 0..1, eased
        float sweep = -1.0f;                    // the rare shine crossing it, 0..1 (< 0: none)
        float pop = 0.0f;                       // a control on it changed (or a preset loaded): a flash and a burst of glints
        float level = 0.0f;                     // the input level, 0..1 (the rim)
        float strength = 1.0f;                  // Full 1, Calm about half
        juce::Point<float> light { 0.3f, 0.2f };   // where the light falls, 0..1 across the card
        int index = 0;
        bool big = false;                       // the Grand Hand's big card: more glints
    };

    // A card's face, over its own paint and under its controls. `r` = the card, `shape` = its outline, `art` = its picture
    // (left alone but for the pop), `win` = where the card is in the window (the stone is one slab under the whole window).
    // `ctrlTop` / `ctrlBottom` = the band of controls (a quiet veil keeps their labels readable).
    inline void paintFace (juce::Graphics& g, juce::Rectangle<float> r, const juce::Path& shape, juce::Rectangle<float> art,
                           juce::Rectangle<float> win, Finish finish, const Face& c, float ctrlTop, float ctrlBottom)
    {
        const int i = c.index;
        const float S = c.strength;
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (shape);
        {
            juce::Graphics::ScopedSaveState s2 (g);
            if (! art.isEmpty()) g.excludeClipRegion (art.expanded (1.0f).toNearestInt());

            Stone::get().draw (g, r, win, 0.55f * (0.4f + 0.6f * S));

            const float t = c.t, hv = c.hover * (0.5f + 0.5f * S), sw = c.sweep;
            const juce::Point<float> L (r.getX() + r.getWidth() * c.light.x, r.getY() + r.getHeight() * c.light.y);
            const float lit = juce::jmax (hv, sw >= 0.0f ? std::sin (sw * juce::MathConstants<float>::pi) : 0.0f, c.pop * 0.8f);
            const float band = sw >= 0.0f ? -0.25f + 1.5f * sw : (c.hover > 0.0f ? c.light.x * 0.7f + c.light.y * 0.3f : 0.18f);
            const juce::Point<float> d0 (r.getX() - r.getHeight() * 0.35f, r.getY()), d1 (r.getRight() + r.getHeight() * 0.35f, r.getBottom());
            auto bandGrad = [&] (juce::Colour col, float width, float alpha)
            {
                juce::ColourGradient gr (col.withAlpha (0.0f), d0, col.withAlpha (0.0f), d1, false);
                gr.addColour (juce::jlimit (0.001f, 0.998f, band - width), col.withAlpha (0.0f));
                gr.addColour (juce::jlimit (0.002f, 0.999f, band), col.withAlpha (alpha * S));
                gr.addColour (juce::jlimit (0.003f, 0.9995f, band + width), col.withAlpha (0.0f));
                g.setGradientFill (gr);
                g.fillRect (r);
            };

            switch (finish)
            {
                case gilt:   // gold leaf: brushed streaks in gold, a warm band of light
                {
                    const auto gold = juce::Colour (0xffe8c46a);
                    g.setColour (gold.withAlpha ((0.05f + 0.07f * lit) * S));
                    g.drawImage (brushed(), r, juce::RectanglePlacement::fillDestination, true);
                    bandGrad (gold.brighter (0.4f), 0.10f, 0.10f + 0.20f * lit);
                    bandGrad (juce::Colours::white, 0.025f, 0.06f + 0.22f * lit);
                    break;
                }
                case prism:   // a hologram: rainbow bands that slide as the light moves, a white core
                {
                    juce::ColourGradient gr (juce::Colours::red.withAlpha (0.0f), d0, juce::Colours::red.withAlpha (0.0f), d1, false);
                    const float shift = band * 2.0f + t * 0.03f;
                    for (int k = 0; k <= 28; ++k)
                    {
                        const float pos = (float) k / 28.0f;
                        const float hue = std::fmod (pos * 3.0f + shift + 10.0f, 1.0f);
                        const float nearBand = 1.0f - juce::jlimit (0.0f, 1.0f, std::abs (pos - band) * 3.0f);
                        gr.addColour (juce::jlimit (0.0f, 1.0f, pos), juce::Colour::fromHSV (hue, 0.75f, 1.0f, (0.03f + (0.04f + 0.16f * lit) * nearBand) * S));
                    }
                    g.setGradientFill (gr);
                    g.fillRect (r);
                    bandGrad (juce::Colours::white, 0.03f, 0.05f + 0.18f * lit);
                    break;
                }
                case spectral:   // oil on water: a field of hues slid about under the light
                {
                    const auto& ir = iridescence();
                    const float ox = 40.0f + 120.0f * (sw >= 0.0f ? sw : c.light.x) + 10.0f * std::sin (t * 0.2f);
                    const float oy = 40.0f + 80.0f * c.light.y;
                    const int w = juce::jmin ((int) r.getWidth(), ir.getWidth() - (int) ox), h = juce::jmin ((int) r.getHeight(), ir.getHeight() - (int) oy);
                    g.setOpacity ((0.06f + 0.12f * lit) * S);
                    g.drawImage (ir, (int) r.getX(), (int) r.getY(), (int) r.getWidth(), (int) r.getHeight(), (int) ox, (int) oy, juce::jmax (1, w), juce::jmax (1, h));
                    g.setOpacity (1.0f);
                    bandGrad (juce::Colours::white, 0.04f, 0.04f + 0.14f * lit);
                    break;
                }
                case voidFinish:   // the void: a darker glass, a violet edge, cold stars that wake under the light
                {
                    g.setColour (juce::Colours::black.withAlpha (0.16f * S));
                    g.fillRect (r);
                    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff7a4cff).withAlpha (0.0f), r.getCentreX(), r.getCentreY(),
                                                             juce::Colour (0xff7a4cff).withAlpha ((0.10f + 0.12f * lit) * S), r.getX(), r.getY(), true));
                    g.fillRect (r);
                    const int stars = c.big ? 48 : 26;
                    for (int k = 0; k < stars; ++k)
                    {
                        const float sx = r.getX() + 6.0f + hash01 (k, i, 7u) * (r.getWidth() - 12.0f);
                        const float sy = r.getY() + 6.0f + hash01 (k, i, 9u) * (r.getHeight() - 12.0f);
                        const float tw = 0.5f + 0.5f * std::sin (t * (1.0f + hash01 (k, i, 3u) * 2.0f) + (float) k);
                        g.setColour (juce::Colour (0xffd8ccff).withAlpha ((0.10f + 0.35f * lit) * tw * S));
                        const float s = 0.6f + hash01 (k, i, 5u) * 0.9f;
                        g.fillEllipse (sx - s, sy - s, s * 2.0f, s * 2.0f);
                    }
                    bandGrad (juce::Colour (0xffcbb8ff), 0.05f, 0.03f + 0.14f * lit);
                    break;
                }
                case moonsilver:   // cold silver streaks, a band of light, glitter
                {
                    g.setColour (juce::Colour (0xffdfe8ff).withAlpha ((0.04f + 0.07f * lit) * S));
                    g.drawImage (brushed(), r, juce::RectanglePlacement::fillDestination, true);
                    bandGrad (juce::Colour (0xffdfe8ff), 0.08f, 0.06f + 0.16f * lit);
                    for (int k = 0; k < 18; ++k)
                    {
                        const float sx = r.getX() + 6.0f + hash01 (k, i, 21u) * (r.getWidth() - 12.0f);
                        const float sy = r.getY() + 6.0f + hash01 (k, i, 23u) * (r.getHeight() - 12.0f);
                        const float tw = std::pow (0.5f + 0.5f * std::sin (t * 2.3f + (float) k * 2.1f), 6.0f);
                        if (tw * lit > 0.05f) glint (g, { sx, sy }, 2.0f + 2.5f * tw, juce::Colours::white.withAlpha (0.55f * tw * lit * S));
                    }
                    break;
                }
                default: break;
            }

            // a quiet veil where the controls stand, so labels and tracks keep their contrast
            if (ctrlBottom > ctrlTop)
            {
                juce::ColourGradient vg (juce::Colours::black.withAlpha (0.0f), 0.0f, ctrlTop - 6.0f, juce::Colours::black.withAlpha (0.0f), 0.0f, ctrlBottom + 10.0f, false);
                vg.addColour (0.12, juce::Colours::black.withAlpha (0.16f * S));
                vg.addColour (0.88, juce::Colours::black.withAlpha (0.16f * S));
                g.setGradientFill (vg);
                g.fillRect (r.getX(), ctrlTop - 6.0f, r.getWidth(), ctrlBottom - ctrlTop + 16.0f);
            }

            // the light under the pointer (the card seems to tip towards you)
            if (hv > 0.01f)
            {
                g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.13f * hv), L.x, L.y,
                                                         juce::Colours::white.withAlpha (0.0f), L.x + r.getWidth() * 0.75f, L.y, true));
                g.fillRect (r);
                g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.0f), L.x, L.y,
                                                         juce::Colours::black.withAlpha (0.18f * hv), r.getCentreX() * 2.0f - L.x, r.getCentreY() * 2.0f - L.y, false));
                g.fillRect (r);
            }

            // the ominous rim: lit by the sound, the pointer and a pop (nothing at rest but a faint line)
            {
                const auto col = bile().interpolatedWith (wine(), 0.35f);
                const auto bounds = shape.getBounds();
                const float rad = juce::jmin (24.0f, bounds.getWidth() * 0.1f);
                for (int k = 0; k < 4; ++k)
                {
                    const float a = (0.06f + 0.30f * c.hover + 0.25f * c.pop + 0.35f * c.level) * (0.5f + 0.5f * S) * (1.0f - (float) k * 0.24f);
                    g.setColour (col.withAlpha (juce::jmin (1.0f, a)));
                    g.drawRoundedRectangle (r.reduced (0.8f + (float) k * 1.6f), rad, 1.6f);
                }
            }
        }

        // the pop: a flash and a burst of glints out of the picture
        if (c.pop > 0.01f)
        {
            const float p = c.pop * (0.4f + 0.6f * S);
            g.setColour (juce::Colours::white.withAlpha (0.10f * p * p));
            g.fillRect (r);
            const auto o = art.isEmpty() ? r.getCentre() : art.getCentre();
            const float spread = 1.0f - c.pop, reach = c.big ? 1.8f : 1.0f;
            const int n = c.big ? 15 : 9;
            for (int k = 0; k < n; ++k)
            {
                const float a = (float) k / (float) n * juce::MathConstants<float>::twoPi + (float) i;
                const float dist = (18.0f + 22.0f * hash01 (k, i, 31u)) + spread * (40.0f + 30.0f * hash01 (k, i, 33u));
                glint (g, { o.x + std::cos (a) * dist * 1.2f * reach, o.y + std::sin (a) * dist * 0.8f }, 1.5f + 3.0f * p,
                       (k % 3 == 0 ? bile().brighter (2.0f) : juce::Colour (0xfffff3c8)).withAlpha (0.85f * p));
            }
        }
    }

    //==========================================================================
    // The switch: CARD EFFECTS  [FULL] [CALM] [OFF]. Colours from the window that holds it.
    //==========================================================================
    // The extras under the switch (EXTRAS row): embers and ash rising from the bottom edge, a chalk ritual circle that traces itself round a
    // dial while you turn it or load a preset, and cracks across the slab when the output reaches the top (-1 dBFS) that slowly heal.
    // A painter, not a component: the window's layer under its controls steps it 30 times a second and paints it, so nothing it draws ever
    // lies over a control. It asks only for the small areas that changed to be repainted.
    class Extras
    {
    public:
        juce::Colour chalk { 0xffece6d4 }, glow { 0xffa8e070 };   // the circle's chalk and the light where it is being drawn

        // dt in seconds; `area` = where embers rise and cracks run (the layer's coordinates); `root` = the component whose rotary sliders
        // get circles; `layer` = the layer itself (for coordinates and repaints); `inLevel` 0..1; `peak` = the output's absolute peak since the last step;
        // `presetClock` = the kit's preset clock (a change = a preset was loaded: every dial it moves draws its circle, one after another)
        void step (float dt, juce::Rectangle<float> area, juce::Component& root, juce::Component& layer, float inLevel, float peak, juce::int64 presetClock)
        {
            presetNow = presetClock;
            const bool calmMode = mode() == calm;
            dirty = {};
            t += dt;
            stepEmbers (dt, area, inLevel, calmMode, extra (embersFx));
            stepCircles (dt, root, layer, extra (circleFx));
            stepCracks (dt, area, peak, calmMode, extra (cracksFx));
            if (! dirty.isEmpty()) layer.repaint (dirty.getSmallestIntegerContainer().expanded (2));
        }
        bool active() const { return ! embers.empty() || ! circles.empty() || ! cracks.empty(); }

        void paint (juce::Graphics& g) const
        {
            paintCracks (g);
            paintCircles (g);
            paintEmbers (g);
        }

        // (the screenshot tool: fill the window with what a few seconds would show)
        void demo (juce::Rectangle<float> area, juce::Component& root, juce::Component& layer)
        {
            demoMode = true;
            for (int i = 0; i < 150; ++i) step (1.0f / 30.0f, area, root, layer, 0.6f, i == 2 ? 1.0f : 0.0f, presetNow);
            if (extra (circleFx))
            {
                std::vector<juce::Slider*> all;
                collect (root, all);
                int k = 0;
                for (auto* sl : all)
                {
                    bool vis = true;
                    for (juce::Component* q = sl; q != nullptr && q != &root; q = q->getParentComponent()) vis = vis && q->isVisible();
                    if (! vis || k >= 3) continue;
                    Circle c;
                    c.s = sl;
                    c.seed = 0x9e37u * (juce::uint32) (k + 1);
                    const auto b = layer.getLocalArea (sl, sl->getLocalBounds()).toFloat();
                    c.c = b.getCentre();
                    c.R = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f * 1.04f + 5.0f;
                    c.p = k == 0 ? 0.62f : 1.0f; c.fade = 1.0f; c.hold = 99.0f;
                    circles.push_back (c);
                    touch (circleBounds (c));
                    ++k;
                }
            }
            layer.repaint();
        }

    private:
        float t = 0.0f;
        juce::int64 presetNow = 0;
        juce::Random rnd { 0x5e1du };
        juce::Rectangle<float> dirty;
        bool demoMode = false;
        void touch (juce::Rectangle<float> r) { dirty = dirty.isEmpty() ? r : dirty.getUnion (r); }

        // ---- embers and ash ----
        struct Mote { float x, y, vx, vy, age, life, r, ph; bool ember; };
        std::vector<Mote> embers;
        float spawnDebt = 0.0f;

        void stepEmbers (float dt, juce::Rectangle<float> area, float level, bool calmMode, bool on)
        {
            if (on && ! area.isEmpty())
            {
                const float rate = (calmMode ? 0.5f : 1.0f) * (3.0f + 22.0f * level);   // motes a second: a few at rest, a flurry when loud
                spawnDebt += rate * dt;
                while (spawnDebt >= 1.0f && (int) embers.size() < (calmMode ? 40 : 90))
                {
                    spawnDebt -= 1.0f;
                    Mote m;
                    m.ember = rnd.nextFloat() < 0.45f;
                    m.x = area.getX() + rnd.nextFloat() * area.getWidth();
                    m.y = area.getBottom() - rnd.nextFloat() * 6.0f;
                    m.vx = (rnd.nextFloat() - 0.5f) * 8.0f;
                    m.vy = -(m.ember ? 24.0f + 30.0f * rnd.nextFloat() : 12.0f + 14.0f * rnd.nextFloat()) * (calmMode ? 0.6f : 1.0f);
                    m.age = 0.0f;
                    m.life = (m.ember ? 2.0f + 3.5f * rnd.nextFloat() : 4.0f + 4.0f * rnd.nextFloat());
                    m.r = m.ember ? 0.6f + 0.9f * rnd.nextFloat() : 0.6f + 0.7f * rnd.nextFloat();
                    m.ph = rnd.nextFloat() * 6.28f;
                    embers.push_back (m);
                }
                spawnDebt = juce::jmin (spawnDebt, 2.0f);
            }
            for (auto& m : embers)
            {
                touch (moteBounds (m));
                m.age += dt;
                m.vx += std::sin (t * 1.7f + m.ph) * 10.0f * dt;   // the air turns them
                m.vy += (m.ember ? -4.0f : -1.5f) * dt;            // heat lifts the embers
                m.x += m.vx * dt;
                m.y += m.vy * dt;
                touch (moteBounds (m));
            }
            embers.erase (std::remove_if (embers.begin(), embers.end(), [&] (const Mote& m)
                          { return m.age >= m.life || m.y < area.getY() - 4.0f || (! on && ! demoMode); }), embers.end());
        }
        static juce::Rectangle<float> moteBounds (const Mote& m) { const float e = m.ember ? m.r * 5.0f + 2.0f : m.r * 2.0f + 1.0f; return { m.x - e, m.y - e, e * 2.0f, e * 2.0f }; }
        static float moteAlpha (const Mote& m) { const float u = m.age / m.life; return juce::jlimit (0.0f, 1.0f, juce::jmin (u * 6.0f, 1.0f - u)); }
        static const juce::Image& emberSprite()
        {
            static const juce::Image img = []
            {
                juce::Image im (juce::Image::ARGB, 32, 32, true);
                juce::Graphics g (im);
                g.setGradientFill (juce::ColourGradient (juce::Colour (0xffff5a14).withAlpha (0.55f), 16.0f, 16.0f, juce::Colour (0x00ff3000), 32.0f, 16.0f, true));
                g.fillEllipse (0.0f, 0.0f, 32.0f, 32.0f);
                return im;
            }();
            return img;
        }
        void paintEmbers (juce::Graphics& g) const
        {
            for (const auto& m : embers)
            {
                const float a = moteAlpha (m);
                if (a <= 0.01f) continue;
                if (m.ember)
                {
                    const float flick = 0.75f + 0.25f * std::sin (t * 13.0f + m.ph * 3.0f);
                    const float gr = m.r * 5.0f;
                    g.setOpacity (a * flick);
                    g.drawImage (emberSprite(), juce::Rectangle<float> (m.x - gr, m.y - gr, gr * 2.0f, gr * 2.0f));
                    g.setOpacity (1.0f);
                    const float cool = m.age / m.life;   // yellow, then orange, then a dull red
                    g.setColour (juce::Colour (0xffffd070).interpolatedWith (juce::Colour (0xffc02008), cool).withAlpha (a));
                    g.fillEllipse (m.x - m.r, m.y - m.r, m.r * 2.0f, m.r * 2.0f);
                }
                else
                {
                    g.setColour (juce::Colour (0xff9a948c).withAlpha (a * 0.55f));
                    juce::Path p;
                    p.addTriangle (m.x - m.r * 1.6f, m.y, m.x + m.r * 0.4f, m.y - m.r, m.x + m.r * 1.2f, m.y + m.r * 0.8f);
                    g.fillPath (p, juce::AffineTransform::rotation (t * 0.8f + m.ph, m.x, m.y));
                }
            }
        }

        // ---- the ritual circle ----
        struct Circle
        {
            juce::Component::SafePointer<juce::Slider> s;
            juce::Point<float> c;
            float R = 0, p = 0, fade = 0, hold = 0, delay = 0;
            juce::uint32 seed = 0;
        };
        std::vector<Circle> circles;
        std::vector<std::pair<juce::Component::SafePointer<juce::Slider>, double>> watched;
        float rescan = 0.0f, presetWindow = 0.0f;
        juce::int64 lastPreset = -1;
        int presetOrder = 0;

        static void collect (juce::Component& c, std::vector<juce::Slider*>& out)
        {
            for (auto* ch : c.getChildren())
            {
                if (auto* sl = dynamic_cast<juce::Slider*> (ch))
                {
                    const auto st = sl->getSliderStyle();
                    if ((st == juce::Slider::Rotary || st == juce::Slider::RotaryHorizontalDrag || st == juce::Slider::RotaryVerticalDrag
                         || st == juce::Slider::RotaryHorizontalVerticalDrag) && juce::jmin (sl->getWidth(), sl->getHeight()) < 170)
                        out.push_back (sl);
                }
                collect (*ch, out);
            }
        }

        void stepCircles (float dt, juce::Component& root, juce::Component& layer, bool on)
        {
            rescan -= dt;
            if (rescan <= 0.0f || ! on)
            {
                rescan = 2.0f;
                std::vector<juce::Slider*> all;
                if (on) collect (root, all);
                std::vector<std::pair<juce::Component::SafePointer<juce::Slider>, double>> next;
                for (auto* sl : all)
                {
                    double v = sl->getValue();
                    for (auto& w : watched) if (w.first.getComponent() == sl) v = w.second;
                    next.emplace_back (sl, v);
                }
                watched.swap (next);
            }
            const auto pc = presetNow;
            if (pc != lastPreset) { if (lastPreset >= 0) { presetWindow = 0.4f; presetOrder = 0; } lastPreset = pc; }
            presetWindow -= dt;
            if (on)
                for (auto& w : watched)
                {
                    auto* sl = w.first.getComponent();
                    if (sl == nullptr || ! sl->isShowing()) continue;
                    const double v = sl->getValue();
                    if (v == w.second) continue;
                    w.second = v;
                    const bool byHand = sl->isMouseButtonDown();
                    if (! byHand && presetWindow <= 0.0f && ! demoMode) continue;   // (automation does not draw circles)
                    Circle* c = nullptr;
                    for (auto& k : circles) if (k.s.getComponent() == sl) c = &k;
                    if (c == nullptr)
                    {
                        circles.push_back ({});
                        c = &circles.back();
                        c->s = sl;
                        c->seed = (juce::uint32) (reinterpret_cast<juce::pointer_sized_uint> (sl) >> 4);
                        c->delay = byHand ? 0.0f : 0.07f * (float) (presetOrder++);
                        c->p = 0.0f;
                    }
                    const auto b = layer.getLocalArea (sl, sl->getLocalBounds()).toFloat();
                    c->c = b.getCentre();
                    c->R = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f * 1.04f + 5.0f;
                    c->hold = byHand ? 0.35f : 0.5f;
                }
            for (auto& c : circles)
            {
                touch (circleBounds (c));
                if (c.delay > 0.0f) { c.delay -= dt; continue; }
                if (auto* sl = c.s.getComponent(); sl != nullptr && sl->isMouseButtonDown()) c.hold = juce::jmax (c.hold, 0.2f);
                c.p = juce::jmin (1.0f, c.p + dt / 0.45f);
                if (c.p < 1.0f || c.hold > 0.0f) { c.fade = juce::jmin (1.0f, c.fade + dt / 0.12f); if (c.p >= 1.0f) c.hold -= dt; }
                else c.fade -= dt / 0.8f;
            }
            circles.erase (std::remove_if (circles.begin(), circles.end(), [&] (const Circle& c)
                           { return (c.fade <= 0.0f && c.p >= 1.0f) || c.s.getComponent() == nullptr || ! on; }), circles.end());
        }
        static juce::Rectangle<float> circleBounds (const Circle& c) { const float e = c.R * 1.18f + 12.0f; return { c.c.x - e, c.c.y - e, e * 2.0f, e * 2.0f }; }

        void paintCircles (juce::Graphics& g) const
        {
            const bool calmMode = mode() == calm;
            for (const auto& c : circles)
            {
                if (c.delay > 0.0f || c.fade <= 0.0f) continue;
                juce::Random r ((juce::int64) c.seed);
                const float a = juce::jlimit (0.0f, 1.0f, c.fade);
                const float end = c.p * juce::MathConstants<float>::twoPi;   // clockwise from the top
                // chalk: broken, uneven arcs on two rings
                for (int ring = 0; ring < 2; ++ring)
                {
                    const float rr = ring == 0 ? c.R : c.R * 0.87f, wd = ring == 0 ? 1.6f : 1.0f;
                    float ang = 0.0f;
                    while (ang < end)
                    {
                        const float seg = juce::jmin (end - ang, 0.07f + 0.10f * r.nextFloat());
                        const float j = (r.nextFloat() - 0.5f) * 0.8f;
                        juce::Path arc;
                        arc.addCentredArc (c.c.x, c.c.y, rr + j, rr + j, 0.0f, ang, ang + seg, true);
                        g.setColour (chalk.withAlpha (a * (0.55f + 0.35f * r.nextFloat())));
                        g.strokePath (arc, juce::PathStrokeType (wd * (0.75f + 0.4f * r.nextFloat()), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                        ang += seg + 0.02f * r.nextFloat();
                    }
                }
                // runes between the rings, and the five points of the sigil just outside
                const int n = 12;
                for (int i = 0; i < n; ++i)
                {
                    const float ang = ((float) i + 0.5f) / (float) n * juce::MathConstants<float>::twoPi;
                    const int kind = r.nextInt (5);
                    if (ang > end) continue;
                    const float rr = c.R * 0.935f, x = c.c.x + std::sin (ang) * rr, y = c.c.y - std::cos (ang) * rr, h = 2.6f;
                    juce::Path gl;
                    gl.startNewSubPath (0.0f, -h); gl.lineTo (0.0f, h);
                    if (kind & 1) { gl.startNewSubPath (0.0f, -h * 0.4f); gl.lineTo (h * 0.7f, -h); }
                    if (kind & 2) { gl.startNewSubPath (-h * 0.6f, h * 0.3f); gl.lineTo (h * 0.6f, h * 0.3f); }
                    if (kind == 4) { gl.startNewSubPath (0.0f, h * 0.2f); gl.lineTo (-h * 0.7f, h); }
                    g.setColour (chalk.withAlpha (a * 0.8f));
                    g.strokePath (gl, juce::PathStrokeType (0.9f), juce::AffineTransform::rotation (ang).translated (x, y));
                }
                for (int i = 0; i < 5; ++i)
                {
                    const float ang = (float) i / 5.0f * juce::MathConstants<float>::twoPi;
                    if (ang > end) continue;
                    const float x = c.c.x + std::sin (ang) * c.R * 1.12f, y = c.c.y - std::cos (ang) * c.R * 1.12f;
                    juce::Path d;
                    d.addQuadrilateral (x, y - 2.6f, x + 1.8f, y, x, y + 2.6f, x - 1.8f, y);
                    g.setColour (chalk.withAlpha (a * 0.8f));
                    g.strokePath (d, juce::PathStrokeType (0.9f));
                }
                // the light where the chalk is being drawn, with a short fading trail
                if (c.p < 1.0f && ! calmMode)
                    for (int k = 12; k >= 0; --k)
                    {
                        const float ang = end - (float) k * 0.06f;
                        if (ang < 0.0f) continue;
                        const float x = c.c.x + std::sin (ang) * c.R, y = c.c.y - std::cos (ang) * c.R;
                        const float rr = k == 0 ? 7.0f : 3.5f, al = (k == 0 ? 0.9f : 0.55f * (1.0f - (float) k / 13.0f)) * a;
                        g.setGradientFill (juce::ColourGradient (glow.withAlpha (al), x, y, glow.withAlpha (0.0f), x + rr, y, true));
                        g.fillEllipse (x - rr, y - rr, rr * 2.0f, rr * 2.0f);
                    }
            }
        }

        // ---- overload cracks ----
        struct Crack
        {
            std::vector<juce::Point<float>> pts;   // one polyline per branch, branches separated by a point at -1e9
            std::vector<float> at;                 // when each point appears (0..1 of the growth)
            juce::Rectangle<float> bounds;
            float grow = 0, age = 0;
        };
        std::vector<Crack> cracks;
        float crackCool = 0.0f;
        int healStep = -1;

        void branch (Crack& k, juce::Point<float> p, float ang, float len, float t0, int depth, juce::Rectangle<float> area)
        {
            const int steps = juce::jmax (2, (int) (len / 6.0f));
            k.pts.push_back ({ -1.0e9f, -1.0e9f }); k.at.push_back (t0);
            k.pts.push_back (p); k.at.push_back (t0);
            for (int i = 1; i <= steps; ++i)
            {
                ang += (rnd.nextFloat() - 0.5f) * 0.56f;
                p += juce::Point<float> (std::cos (ang), std::sin (ang)) * 6.0f;
                if (! area.expanded (4.0f).contains (p)) break;
                const float ti = t0 + (1.0f - t0) * (float) i / (float) steps;
                k.pts.push_back (p); k.at.push_back (ti);
                k.bounds = k.bounds.getUnion (juce::Rectangle<float> (p.x - 6.0f, p.y - 6.0f, 12.0f, 12.0f));
                if (depth < 3 && rnd.nextFloat() < 0.06f)
                    branch (k, p, ang + (rnd.nextBool() ? 1.0f : -1.0f) * (0.5f + 0.6f * rnd.nextFloat()), len * (0.3f + 0.3f * rnd.nextFloat()), ti, depth + 1, area);
            }
        }

        void stepCracks (float dt, juce::Rectangle<float> area, float peak, bool calmMode, bool on)
        {
            crackCool -= dt;
            if (on && peak >= 0.891f && crackCool <= 0.0f && (int) cracks.size() < 3 && ! area.isEmpty())   // -1 dBFS
            {
                crackCool = 1.5f;
                Crack k;
                // from a point on one of the edges, inward
                const int side = rnd.nextInt (4);
                const float u = 0.15f + 0.7f * rnd.nextFloat();
                juce::Point<float> p; float ang;
                switch (side)
                {
                    case 0:  p = { area.getX() + u * area.getWidth(), area.getY() };      ang =  1.57f; break;
                    case 1:  p = { area.getRight(), area.getY() + u * area.getHeight() }; ang =  3.14f; break;
                    case 2:  p = { area.getX() + u * area.getWidth(), area.getBottom() }; ang = -1.57f; break;
                    default: p = { area.getX(), area.getY() + u * area.getHeight() };     ang =  0.0f;  break;
                }
                k.bounds = juce::Rectangle<float> (p.x - 6.0f, p.y - 6.0f, 12.0f, 12.0f);
                const float len = (calmMode ? 0.6f : 1.0f) * juce::jmin (area.getWidth(), area.getHeight()) * (0.5f + 0.5f * rnd.nextFloat());
                for (int b = 0; b < 3; ++b) branch (k, p, ang + (rnd.nextFloat() - 0.5f) * 1.6f, len * (0.6f + 0.6f * rnd.nextFloat()), 0.0f, 0, area);
                cracks.push_back (std::move (k));
            }
            bool healing = false;
            for (auto& k : cracks)
            {
                k.age += dt;
                if (k.grow < 1.0f) { k.grow = juce::jmin (1.0f, k.grow + dt / 0.45f); touch (k.bounds); }
                else if (k.age > 2.0f) healing = true;
                if (k.age < 1.2f) touch (k.bounds);   // (the fresh glow cools)
            }
            // healing: repaint in small steps, four times a second (a slow fade needs no more)
            const int hs = (int) (t * 4.0f);
            if (healing && hs != healStep) { healStep = hs; for (auto& k : cracks) if (k.age > 2.0f) touch (k.bounds); }
            cracks.erase (std::remove_if (cracks.begin(), cracks.end(), [&] (const Crack& k)
                          { const bool gone = k.age > 8.0f || (! on && ! demoMode); if (gone) touch (k.bounds); return gone; }), cracks.end());
        }

        void paintCracks (juce::Graphics& g) const
        {
            const bool calmMode = mode() == calm;
            for (const auto& k : cracks)
            {
                if (! g.clipRegionIntersects (k.bounds.getSmallestIntegerContainer())) continue;
                const float heal = k.age < 2.0f ? 1.0f : juce::jlimit (0.0f, 1.0f, 1.0f - (std::floor ((k.age - 2.0f) * 4.0f) / 4.0f) / 6.0f);
                const float hot = calmMode ? 0.0f : juce::jlimit (0.0f, 1.0f, 1.0f - k.age / 1.2f);
                juce::Path p;
                for (size_t i = 0; i < k.pts.size(); ++i)
                {
                    if (k.at[i] > k.grow) continue;
                    if (k.pts[i].x < -1.0e8f) { if (i + 1 < k.pts.size()) p.startNewSubPath (k.pts[i + 1]); ++i; continue; }
                    if (p.isEmpty()) p.startNewSubPath (k.pts[i]); else p.lineTo (k.pts[i]);
                }
                if (hot > 0.0f)
                {
                    g.setColour (juce::Colour (0xffff4010).withAlpha (0.22f * hot * heal));
                    g.strokePath (p, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                }
                g.setColour (juce::Colours::black.withAlpha (0.85f * heal));
                g.strokePath (p, juce::PathStrokeType (1.4f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
                g.setColour (juce::Colour (0xffe8dcc4).withAlpha (0.22f * heal));   // the lit lip
                g.strokePath (p, juce::PathStrokeType (0.6f), juce::AffineTransform::translation (0.0f, -1.2f));
                if (hot > 0.0f)
                {
                    g.setColour (juce::Colour (0xffffa040).withAlpha (0.7f * hot * heal));   // still glowing inside
                    g.strokePath (p, juce::PathStrokeType (0.5f));
                }
            }
        }
    };

    // The switch and the rows under it: kind 0 = the mode (FULL / CALM / OFF), 1 = TEXTURE (STONE / BONE / OBSIDIAN), 2 = EXTRAS (EMBERS,
    // CIRCLE, CRACKS: each on or off). Every plugin that opted in follows the same choices.
    class EffectsSwitch : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
    {
    public:
        struct Colours { juce::Colour ink, dim, accent, line, fill; };
        enum Kind { modeRow = 0, textureRow = 1, extrasRow = 2 };
        EffectsSwitch (Colours c, std::function<juce::Font (float)> fontIn = {}, juce::String labelIn = {}, int kindIn = modeRow)
            : col (c), font (std::move (fontIn)), label (std::move (labelIn)), kind (kindIn)
        {
            if (label.isEmpty()) label = kind == textureRow ? "TEXTURE" : (kind == extrasRow ? "EXTRAS" : "CARD EFFECTS");
            setTooltip (kind == textureRow ? "The texture of the window while the card effects are on: carved stone, ossuary bone or obsidian with ember veins that glow with the sound."
                      : kind == extrasRow  ? "Extras while the card effects are on: embers and ash rising from the bottom, a chalk circle round a dial you turn, cracks when the output reaches the top. Click each to turn it on or off."
                                           : "Card effects: finishes, stone and a glow that follows the sound. Full, Calm or Off; every Audio Summoner plugin on this computer follows this switch.");
            setSize (250, 26);
            shown = state();
            startTimer (1000);   // (another window may change it)
        }
        std::function<void (int)> onChange;

        void paint (juce::Graphics& g) override
        {
            auto f = [this] (float h) { return font ? font (h) : juce::Font (juce::FontOptions (h)); };
            const auto b = getLocalBounds().toFloat();
            const float lw = b.getWidth() * (kind == modeRow ? 0.40f : 0.30f);
            const bool live = kind == modeRow || mode() != off;   // (the rows under the switch are dimmed while it is off)
            g.setColour (col.dim);
            g.setFont (f (10.0f));
            g.drawFittedText (label, b.withWidth (lw - 4.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
            const auto seg = b.withTrimmedLeft (lw).reduced (0.0f, 2.0f);
            const float sw = seg.getWidth() / 3.0f;
            for (int k = 0; k < 3; ++k)
            {
                const auto r = juce::Rectangle<float> (seg.getX() + sw * (float) k, seg.getY(), sw, seg.getHeight()).reduced (1.5f, 0.0f);
                const bool on = isOn (k);
                g.setColour ((on ? col.accent.withAlpha (0.28f) : col.fill).withMultipliedAlpha (live ? 1.0f : 0.5f));
                g.fillRoundedRectangle (r, 4.0f);
                g.setColour ((on ? col.accent : col.line).withMultipliedAlpha (live ? 1.0f : 0.5f));
                g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
                g.setColour ((on ? col.ink : col.dim).withMultipliedAlpha (live ? 1.0f : 0.6f));
                g.setFont (f (10.0f));
                g.drawFittedText (name (k), r.reduced (2.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.75f);
            }
        }
        void mouseUp (const juce::MouseEvent& e) override
        {
            const auto b = getLocalBounds().toFloat();
            const float lw = b.getWidth() * (kind == modeRow ? 0.40f : 0.30f), x = e.position.x - lw;
            if (x < 0.0f) return;
            const int k = juce::jlimit (0, 2, (int) (x / ((b.getWidth() - lw) / 3.0f)));
            static const int order[3] = { full, calm, off };
            static const int bits[3] = { embersFx, circleFx, cracksFx };
            if (kind == modeRow)         setMode (order[k]);
            else if (kind == textureRow) setTexture (k);
            else                         setExtra (bits[k], (extrasRef().load() & bits[k]) == 0);
            shown = state();
            repaint();
            if (auto* p = getParentComponent()) p->repaint();   // (the rows under the switch dim with it)
            if (onChange) onChange (kind == modeRow ? order[k] : k);
        }

    private:
        Colours col;
        std::function<juce::Font (float)> font;
        juce::String label;
        int kind = modeRow, shown = 0;
        int state() const { return mode() + 4 * texRef().load() + 16 * extrasRef().load(); }
        bool isOn (int k) const
        {
            static const int order[3] = { full, calm, off };
            static const int bits[3] = { embersFx, circleFx, cracksFx };
            if (kind == modeRow) return order[k] == mode();
            if (kind == textureRow) return texRef().load() == k;
            return (extrasRef().load() & bits[k]) != 0;
        }
        juce::String name (int k) const
        {
            static const char* m[3] = { "FULL", "CALM", "OFF" };
            static const char* t[3] = { "STONE", "BONE", "OBSIDIAN" };
            static const char* x[3] = { "EMBERS", "CIRCLE", "CRACKS" };
            return kind == modeRow ? m[k] : (kind == textureRow ? t[k] : x[k]);
        }
        void timerCallback() override { if (state() != shown) { shown = state(); repaint(); } }
    };

    // A gear pop-up with the switch and its two rows at its foot: wrap the pop-up's content (a CallOutBox takes the wrapper's size)
    class WithSwitch : public juce::Component
    {
    public:
        static constexpr int kFoot = 40 + 2 * 30;   // the switch, then the TEXTURE and EXTRAS rows
        WithSwitch (std::unique_ptr<juce::Component> c, EffectsSwitch::Colours col, std::function<juce::Font (float)> font = {})
            : content (std::move (c)), sw (col, font), tex (col, font, {}, EffectsSwitch::textureRow), ext (col, font, {}, EffectsSwitch::extrasRow)
        {
            addAndMakeVisible (*content);
            addAndMakeVisible (sw);
            addAndMakeVisible (tex);
            addAndMakeVisible (ext);
            line = col.line;
            setSize (juce::jmax (content->getWidth(), 260), content->getHeight() + kFoot);
        }
        void resized() override
        {
            content->setBounds (0, 0, getWidth(), getHeight() - kFoot);
            const int w = juce::jmin (270, getWidth() - 8), x = (getWidth() - w) / 2;
            int y = getHeight() - kFoot + 6;
            for (auto* r : { (juce::Component*) &sw, (juce::Component*) &tex, (juce::Component*) &ext }) { r->setBounds (x, y, w, 26); y += 30; }
        }
        void paint (juce::Graphics& g) override
        {
            g.setColour (line.withAlpha (0.6f));
            g.fillRect (8, getHeight() - kFoot + 1, getWidth() - 16, 1);
        }
    private:
        std::unique_ptr<juce::Component> content;
        EffectsSwitch sw, tex, ext;
        juce::Colour line;
    };
}
