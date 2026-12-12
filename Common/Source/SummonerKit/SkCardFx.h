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
    inline int readPref()
    {
        if (const char* e = std::getenv ("SK_CARD_FX")) return juce::jlimit (0, 2, std::atoi (e));   // (the screenshot tool)
        const auto s = prefFile().loadFileAsString();
        const int at = s.indexOf ("fx=");
        return at < 0 ? (int) off : juce::jlimit (0, 2, s.substring (at + 3, at + 4).getIntValue());
    }
    inline std::atomic<int>& modeRef() { static std::atomic<int> m { readPref() }; return m; }
    inline std::atomic<juce::int64>& readAt() { static std::atomic<juce::int64> t { juce::Time::currentTimeMillis() }; return t; }
    // the current mode (another plugin's window may have changed it: the file is read again every second and a half)
    inline int mode()
    {
        const auto now = juce::Time::currentTimeMillis();
        if (now - readAt().load() > 1500) { readAt() = now; modeRef() = readPref(); }
        return modeRef().load();
    }
    inline void setMode (int m)
    {
        m = juce::jlimit (0, 2, m);
        modeRef() = m;
        readAt() = juce::Time::currentTimeMillis();
        const auto f = prefFile();
        f.getParentDirectory().createDirectory();
        f.replaceWithText ("fx=" + juce::String (m));
    }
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

    // One slab of stone for the whole window, made once on a background thread (a fraction of a second) and shared by every
    // window; and the plate's own copy, with its darkened edges baked in, so the plate (which repaints all the time) draws one image.
    struct Stone
    {
        static constexpr float res = 2.0f;   // image pixels per window pixel (sharp at 200 %)
        static inline const juce::Rectangle<int> plateArea { 20, 62, 860, 212 };   // sk::ui::Editor::plateRect
        std::atomic<bool> ready { false };
        juce::Image img, plate;

        static Stone& get()
        {
            static Stone s;
            static std::once_flag once;
            std::call_once (once, [] { s.worker = std::thread ([] { s.build(); }); });
            return s;
        }
        ~Stone() { if (worker.joinable()) worker.join(); }   // (the plugin can be unloaded while it is still being made)

        // draw the stone that lies under `dest` (in window coordinates `windowArea`), at this strength
        void draw (juce::Graphics& g, juce::Rectangle<float> dest, juce::Rectangle<float> windowArea, float alpha) const
        {
            if (! ready.load()) return;
            const auto src = (windowArea * res).getSmallestIntegerContainer().getIntersection (img.getBounds());
            if (src.isEmpty()) return;
            g.setOpacity (alpha);
            g.drawImage (img, dest.getX(), dest.getY(), dest.getWidth(), dest.getHeight(), src.getX(), src.getY(), src.getWidth(), src.getHeight());
            g.setOpacity (1.0f);
        }

        void drawPlate (juce::Graphics& g, juce::Rectangle<float> dest) const
        {
            if (! ready.load()) return;
            g.drawImage (plate, dest, juce::RectanglePlacement::stretchToFit);
        }

    private:
        std::thread worker;

        void build()
        {
            auto stone = makeStone ((int) (900 * res), (int) (624 * res), res, 0x5701e5u);
            // the plate: the stone at 40 %, then the edges sinking into shadow (black up to 45 % at the corners)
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
                        const float as = sc.getFloatAlpha() * 0.40f, cs = sc.getFloatRed();
                        const float d = std::hypot ((float) x - cx, (float) y - cy) / rad;
                        const float av = 0.45f * juce::jlimit (0.0f, 1.0f, d);
                        const float ao = av + as * (1.0f - av);
                        const float co = ao > 0.0f ? cs * as * (1.0f - av) / ao : 0.0f;
                        const auto c8 = (juce::uint8) juce::jlimit (0, 255, (int) (co * 255.0f));
                        dst.setPixelColour (x, y, juce::Colour (c8, c8, c8, ao));
                    }
            }
            img = stone;
            plate = pl;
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
            const bool stoneNow = Stone::get().ready.load();
            if (calmMode) t = 0.0f;
            const float lq = std::round (level * 12.0f) / 12.0f;   // (the fog follows the level in small steps)
            const bool fresh = stoneNow != stoneDone || calmMode != wasCalm || (calmMode ? lq != fogL : (t - fogT >= 0.1f || t < fogT));
            if (stoneNow != stoneDone) stone = {};
            stoneDone = stoneNow;
            wasCalm = calmMode;
            if (fresh) { fogT = t; fogL = lq; }
            layer.draw (g, b, [&] (juce::Graphics& lg, juce::Rectangle<float> area)
            {
                stone.draw (lg, area, [] (juce::Graphics& sg, juce::Rectangle<float> a) { Stone::get().drawPlate (sg, a); });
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
                        const float near = 1.0f - juce::jlimit (0.0f, 1.0f, std::abs (pos - band) * 3.0f);
                        gr.addColour (juce::jlimit (0.0f, 1.0f, pos), juce::Colour::fromHSV (hue, 0.75f, 1.0f, (0.03f + (0.04f + 0.16f * lit) * near) * S));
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
    class EffectsSwitch : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
    {
    public:
        struct Colours { juce::Colour ink, dim, accent, line, fill; };
        EffectsSwitch (Colours c, std::function<juce::Font (float)> fontIn = {}, juce::String labelIn = "CARD EFFECTS")
            : col (c), font (std::move (fontIn)), label (std::move (labelIn))
        {
            setTooltip ("Card effects: finishes, stone and a glow that follows the sound. Full, Calm or Off; every Audio Summoner plugin on this computer follows this switch.");
            setSize (250, 26);
            shown = mode();
            startTimer (1000);   // (another window may change it)
        }
        std::function<void (int)> onChange;

        void paint (juce::Graphics& g) override
        {
            const int m = mode();
            auto f = [this] (float h) { return font ? font (h) : juce::Font (juce::FontOptions (h)); };
            const auto b = getLocalBounds().toFloat();
            const float lw = b.getWidth() * 0.40f;
            g.setColour (col.dim);
            g.setFont (f (10.0f));
            g.drawFittedText (label, b.withWidth (lw - 4.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
            const auto seg = b.withTrimmedLeft (lw).reduced (0.0f, 2.0f);
            const float sw = seg.getWidth() / 3.0f;
            static const int order[3] = { full, calm, off };
            for (int k = 0; k < 3; ++k)
            {
                const auto r = juce::Rectangle<float> (seg.getX() + sw * (float) k, seg.getY(), sw, seg.getHeight()).reduced (1.5f, 0.0f);
                const bool on = order[k] == m;
                g.setColour (on ? col.accent.withAlpha (0.28f) : col.fill);
                g.fillRoundedRectangle (r, 4.0f);
                g.setColour (on ? col.accent : col.line);
                g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
                g.setColour (on ? col.ink : col.dim);
                g.setFont (f (10.0f));
                g.drawText (juce::String (modeName (order[k])).toUpperCase(), r, juce::Justification::centred, false);
            }
        }
        void mouseUp (const juce::MouseEvent& e) override
        {
            const auto b = getLocalBounds().toFloat();
            const float lw = b.getWidth() * 0.40f, x = e.position.x - lw;
            if (x < 0.0f) return;
            static const int order[3] = { full, calm, off };
            const int k = juce::jlimit (0, 2, (int) (x / ((b.getWidth() - lw) / 3.0f)));
            setMode (order[k]);
            shown = order[k];
            repaint();
            if (onChange) onChange (order[k]);
        }

    private:
        Colours col;
        std::function<juce::Font (float)> font;
        juce::String label;
        int shown = 0;
        void timerCallback() override { if (mode() != shown) { shown = mode(); repaint(); } }
    };

    // A gear pop-up with the switch at its foot: wrap the pop-up's content (a CallOutBox takes the wrapper's size)
    class WithSwitch : public juce::Component
    {
    public:
        WithSwitch (std::unique_ptr<juce::Component> c, EffectsSwitch::Colours col, std::function<juce::Font (float)> font = {})
            : content (std::move (c)), sw (col, std::move (font))
        {
            addAndMakeVisible (*content);
            addAndMakeVisible (sw);
            line = col.line;
            setSize (juce::jmax (content->getWidth(), 240), content->getHeight() + 40);
        }
        void resized() override
        {
            content->setBounds (0, 0, getWidth(), getHeight() - 40);
            sw.setBounds (juce::Rectangle<int> (0, getHeight() - 34, juce::jmin (260, getWidth()), 26).withCentre ({ getWidth() / 2, getHeight() - 20 }));
        }
        void paint (juce::Graphics& g) override
        {
            g.setColour (line.withAlpha (0.6f));
            g.fillRect (8, getHeight() - 39, getWidth() - 16, 1);
        }
    private:
        std::unique_ptr<juce::Component> content;
        EffectsSwitch sw;
        juce::Colour line;
    };
}
