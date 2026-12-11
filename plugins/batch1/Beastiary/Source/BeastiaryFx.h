#pragma once

// Beastiary's finishes: the five cards are dealt like a hand of rare cards (each with its own finish: gilt, prism,
// spectral, void and moonsilver), the card faces and the plate are cut from grey stone, and an ominous glow breathes
// round the plate and the card rims. All of it is drawn here, procedurally, over the card faces and under the controls,
// so nothing covers a dial, a slider or its value.
//
// CPU: the stone and the finish textures are made once (the stone on a background thread) and only blitted. At rest the
// cards repaint only their thin rims, ten times a second; a card repaints whole only while the mouse is over it, while it
// pops, or during its glint (one card every few seconds, for about a second). The plate's glow rides on the plate's own repaint.

#include "SkUI.h"
#include <atomic>
#include <thread>
#include <mutex>
#include <array>
#include <vector>

namespace bstfx
{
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

    // The ominous light's two colours: the plugin's sickly green and the wine of the window's back
    inline juce::Colour bile()   { return skc::grimoireAccent().glow; }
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
    // The plate: stone and a miasma under the plot (drawn first), and an ominous rim (drawn last, at the edges only).
    // `t` = seconds, `level` = the input level 0..1 (the glow swells with what you feed it). The fog is worked out at a quarter of
    // the plate's size (it is soft anyway) and drawn stretched: one image, not five gradients, at the plate's thirty frames a second.
    class PlateFx
    {
    public:
        void under (juce::Graphics& g, juce::Rectangle<float> b, float t, float level)
        {
            // the stone, kept at the screen's resolution (once); the fog, laid over a copy of it ten times a second
            const bool stoneNow = Stone::get().ready.load();
            const bool fresh = stoneNow != stoneDone || t - fogT >= 0.1f || t < fogT;
            if (stoneNow != stoneDone) stone = {};
            stoneDone = stoneNow;
            if (fresh) fogT = t;
            layer.draw (g, b, [&] (juce::Graphics& lg, juce::Rectangle<float> area)
            {
                stone.draw (lg, area, [] (juce::Graphics& sg, juce::Rectangle<float> a) { Stone::get().drawPlate (sg, a); });
                makeFog (t, level, area);
                // the fog only lies along the lower part of the plate
                lg.drawImage (fog, area.withTop (area.getBottom() - (float) fog.getHeight() * kFogQ), juce::RectanglePlacement::stretchToFit);
            }, fresh);
        }

    private:
        static constexpr int kFogQ = 4;   // the fog is worked out at a quarter of the plate's size
        DeviceCache stone, layer;
        bool stoneDone = false;
        float fogT = -1.0f;

        void makeFog (float t, float level, juce::Rectangle<float> b)
        {
            constexpr int q = kFogQ;
            const float top = b.getHeight() * 0.30f;   // (nothing above this: the banks stay low)
            const int w = juce::jmax (2, (int) b.getWidth() / q), h = juce::jmax (2, (int) (b.getHeight() - top) / q);
            if (fog.getWidth() != w || fog.getHeight() != h) fog = juce::Image (juce::Image::ARGB, w, h, true);
            struct Blob { float x, y, rx, ry, a; juce::Colour c; };
            std::array<Blob, 5> bl {};
            const float breathe = 0.5f + 0.5f * std::sin (t * 0.7f);
            for (int i = 0; i < 5; ++i)   // slow banks of fog rolling along the foot and up the sides, wine and bile
            {
                const float ph = t * (0.05f + 0.013f * (float) i) + (float) i * 1.7f;
                const float r = (110.0f + 40.0f * std::sin (ph * 0.9f)) / (float) q;
                bl[(size_t) i] = { (float) w * (0.5f + 0.48f * std::sin (ph)),
                                   (float) h - (10.0f + 26.0f * (0.5f + 0.5f * std::sin (ph * 1.7f + 1.0f))) / (float) q,   // (y within the low band)
                                   r, r * 0.6f,
                                   (i % 2 ? 0.20f : 0.10f) * (0.6f + 0.4f * breathe) + 0.12f * level,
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

    public:
        void over (juce::Graphics& g, juce::Rectangle<float> b, float t, float level)
        {
            // a faint light breathes along the rim, stronger with the sound (the shadowed edges are in the stone)
            const float breathe = 0.5f + 0.5f * std::sin (t * 1.05f);
            const auto c = bile().interpolatedWith (wine(), 0.25f + 0.25f * std::sin (t * 0.31f));
            for (int i = 0; i < 4; ++i)
            {
                const float a = (0.10f + 0.10f * breathe + 0.25f * level) * (1.0f - (float) i * 0.24f);
                g.setColour (c.withAlpha (a * 0.6f));
                g.drawRoundedRectangle (b.reduced (1.0f + (float) i * 2.0f), 10.0f, 2.0f);
            }
        }

    private:
        juce::Image fog;
    };

    // A slow ring of runes round the listener, lit by the input
    inline void listenerSigil (juce::Graphics& g, juce::Point<float> c, float t, float level)
    {
        const float r = 24.0f, a = 0.18f + 0.55f * level;
        g.setColour (bile().withAlpha (a * 0.5f));
        g.drawEllipse (c.x - r, c.y - r * 0.55f, r * 2.0f, r * 1.1f, 0.8f);
        for (int i = 0; i < 9; ++i)
        {
            const float ang = t * 0.25f + (float) i / 9.0f * juce::MathConstants<float>::twoPi;
            const juce::Point<float> p (c.x + r * std::cos (ang), c.y + r * 0.55f * std::sin (ang));
            juce::Path rune;   // a small angular mark, a different one for each place on the ring
            const float s = 2.6f;
            rune.startNewSubPath (p.x - s, p.y + s);
            rune.lineTo (p.x, p.y - s);
            rune.lineTo (p.x + s * (i % 2 ? 1.0f : 0.2f), p.y + s * (i % 3 ? 1.0f : -0.2f));
            g.setColour (bile().withAlpha (a));
            g.strokePath (rune, juce::PathStrokeType (0.9f));
        }
    }

    //==========================================================================
    // The cards' finishes. A transparent layer laid over the row of cards, above their pictures and under every control
    // (it is the page's child just above the pictures). It takes no clicks.
    class CardFx : public juce::Component, private juce::Timer
    {
    public:
        enum Finish { gilt, prism, spectral, voidFinish, moonsilver };

        // `params[i]` = the parameters on card i (a change pops the card); `editor` = whose mouse to follow
        CardFx (sk::SkProcessorBase& p, juce::Component& editorIn, std::vector<std::vector<int>> paramsIn)
            : proc (p), editor (editorIn), params (std::move (paramsIn))
        {
            setInterceptsMouseClicks (false, false);
            last.resize (params.size());
            for (size_t i = 0; i < params.size(); ++i) for (int q : params[i]) last[i].push_back (p.getParam (q));
            cards.resize (params.size());
            for (size_t i = 0; i < cards.size(); ++i) cards[i].delay = 0.25f + 0.09f * (float) i;   // the hand is dealt as the window opens
            editor.addMouseListener (this, true);
            Stone::get();
            startTimerHz (30);
        }
        ~CardFx() override { stopTimer(); editor.removeMouseListener (this); }

        // Put the layer on the page that holds the cards: over the pictures, under the controls. The pictures are the page's ArtBoxes.
        void attachTo (juce::Component& page, int numCards)
        {
            n = numCards;
            for (int i = 0; i < page.getNumChildComponents(); ++i)
                if (auto* a = dynamic_cast<sk::ui::ArtBox*> (page.getChildComponent (i))) arts.push_back (a);
            // the pictures were added card by card between the controls: send them all to the back (they overlap nothing), then this
            // layer goes just above them, under every control
            for (auto it = arts.rbegin(); it != arts.rend(); ++it) (*it)->toBack();
            page.addChildComponent (this, (int) arts.size());
            setBounds (page.getLocalBounds());
            setVisible (true);
            for (size_t i = 0; i < arts.size(); ++i) artHome.push_back (arts[i]->getBounds().toFloat());
        }

        void paint (juce::Graphics& g) override
        {
            for (int i = 0; i < n; ++i) paintCard (g, i);
        }

    private:
        struct Card
        {
            float pop = 0.0f, ang = 0.0f, angV = 0.0f, sc = 0.0f, scV = 0.0f;   // the pop: a flash, a wobble and a squash, as springs
            float delay = -1.0f;                                                // a pop waiting to start (the dealt hand, a preset)
            float hover = 0.0f;                                                 // 0..1, eased
            float sweep = -1.0f;                                                // the idle glint crossing the card, 0..1 (< 0: none)
            float faceT = 0.0f;                                                 // the card's own clock: it stops while the card rests, so a
                                                                                // control that repaints at rest finds the same face under it
            juce::Point<float> light { 0.3f, 0.2f };                            // where the light falls, 0..1 across the card
            bool live = false;                                                  // repainting whole this frame
        };

        juce::Rectangle<float> cardRect (int i) const
        {
            const float gap = (float) sk::ui::Editor::kPosterGap;
            const float unit = std::floor (((float) getWidth() - gap * (float) (n - 1)) / (float) n);
            return juce::Rectangle<float> ((float) i * (unit + gap), 0.0f, unit, (float) getHeight()).reduced (3.0f, 3.0f);
        }
        juce::Rectangle<float> artRect (int i) const { return juce::isPositiveAndBelow (i, (int) artHome.size()) ? artHome[(size_t) i] : juce::Rectangle<float>(); }

        void paintCard (juce::Graphics& g, int i)
        {
            const auto r = cardRect (i);
            if (! g.clipRegionIntersects (r.toNearestInt().expanded (2))) return;
            const auto& c = cards[(size_t) i];
            const float rad = skc::softRadius;
            juce::Graphics::ScopedSaveState ss (g);
            juce::Path clip; clip.addRoundedRectangle (r, rad);
            g.reduceClipRegion (clip);

            const auto art = artRect (i);
            const auto win = r.translated ((float) getParentComponent()->getX(), (float) getParentComponent()->getY());

            // nothing but the pop touches the picture's dark glass: it repaints on its own, only when its settings change
            {
            juce::Graphics::ScopedSaveState s2 (g);
            if (! art.isEmpty()) g.excludeClipRegion (art.expanded (1.0f).toNearestInt());

            // stone on the face
            Stone::get().draw (g, r, win, 0.55f);

            const float t = c.faceT;
            const float hv = c.hover, sw = c.sweep;
            const juce::Point<float> L (r.getX() + r.getWidth() * c.light.x, r.getY() + r.getHeight() * c.light.y);
            const float lit = juce::jmax (hv, sw >= 0.0f ? std::sin (sw * juce::MathConstants<float>::pi) : 0.0f);
            // where the band of light lies along the card's diagonal: follows the mouse, or crosses with the glint, or rests
            const float band = sw >= 0.0f ? -0.25f + 1.5f * sw : (hv > 0.0f ? c.light.x * 0.7f + c.light.y * 0.3f : 0.18f);
            const juce::Point<float> d0 (r.getX() - r.getHeight() * 0.35f, r.getY()), d1 (r.getRight() + r.getHeight() * 0.35f, r.getBottom());
            auto bandGrad = [&] (juce::Colour col, float width, float alpha)
            {
                juce::ColourGradient gr (col.withAlpha (0.0f), d0, col.withAlpha (0.0f), d1, false);
                gr.addColour (juce::jlimit (0.001f, 0.998f, band - width), col.withAlpha (0.0f));
                gr.addColour (juce::jlimit (0.002f, 0.999f, band), col.withAlpha (alpha));
                gr.addColour (juce::jlimit (0.003f, 0.9995f, band + width), col.withAlpha (0.0f));
                g.setGradientFill (gr);
                g.fillRect (r);
            };

            switch ((Finish) (i % 5))
            {
                case gilt:   // gold leaf: brushed streaks in gold, a warm band of light
                {
                    const auto gold = juce::Colour (0xffe8c46a);
                    g.setColour (gold.withAlpha (0.05f + 0.07f * lit));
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
                        gr.addColour (juce::jlimit (0.0f, 1.0f, pos), juce::Colour::fromHSV (hue, 0.75f, 1.0f, 0.03f + (0.04f + 0.16f * lit) * near));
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
                    g.setOpacity (0.06f + 0.12f * lit);
                    g.drawImage (ir, (int) r.getX(), (int) r.getY(), (int) r.getWidth(), (int) r.getHeight(),
                                 (int) ox, (int) oy, (int) r.getWidth(), (int) r.getHeight());
                    g.setOpacity (1.0f);
                    bandGrad (juce::Colours::white, 0.04f, 0.04f + 0.14f * lit);
                    break;
                }
                case voidFinish:   // the void: a darker glass, a violet edge, cold stars that wake under the light
                {
                    g.setColour (juce::Colours::black.withAlpha (0.16f));
                    g.fillRect (r);
                    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff7a4cff).withAlpha (0.0f), r.getCentreX(), r.getCentreY(),
                                                             juce::Colour (0xff7a4cff).withAlpha (0.10f + 0.12f * lit), r.getX(), r.getY(), true));
                    g.fillRect (r);
                    for (int k = 0; k < 26; ++k)
                    {
                        const float sx = r.getX() + 6.0f + hash01 (k, i, 7u) * (r.getWidth() - 12.0f);
                        const float sy = r.getY() + 6.0f + hash01 (k, i, 9u) * (r.getHeight() - 12.0f);
                        const float tw = 0.5f + 0.5f * std::sin (t * (1.0f + hash01 (k, i, 3u) * 2.0f) + (float) k);
                        g.setColour (juce::Colour (0xffd8ccff).withAlpha ((0.10f + 0.35f * lit) * tw));
                        const float s = 0.6f + hash01 (k, i, 5u) * 0.9f;
                        g.fillEllipse (sx - s, sy - s, s * 2.0f, s * 2.0f);
                    }
                    bandGrad (juce::Colour (0xffcbb8ff), 0.05f, 0.03f + 0.14f * lit);
                    break;
                }
                default:   // moonsilver: cold silver streaks, two bands of light, glitter
                {
                    g.setColour (juce::Colour (0xffdfe8ff).withAlpha (0.04f + 0.07f * lit));
                    g.drawImage (brushed(), r, juce::RectanglePlacement::fillDestination, true);
                    bandGrad (juce::Colour (0xffdfe8ff), 0.08f, 0.06f + 0.16f * lit);
                    for (int k = 0; k < 18; ++k)
                    {
                        const float sx = r.getX() + 6.0f + hash01 (k, i, 21u) * (r.getWidth() - 12.0f);
                        const float sy = r.getY() + 6.0f + hash01 (k, i, 23u) * (r.getHeight() - 12.0f);
                        const float tw = std::pow (0.5f + 0.5f * std::sin (t * 2.3f + (float) k * 2.1f), 6.0f);
                        if (tw * lit > 0.05f) glint (g, { sx, sy }, 2.0f + 2.5f * tw, juce::Colours::white.withAlpha (0.55f * tw * lit));
                    }
                    break;
                }
            }

            // a quiet veil where the controls stand (from under the picture to above the name), so labels and tracks keep their contrast
            {
                const float y0 = art.isEmpty() ? r.getY() + 70.0f : art.getBottom() + 4.0f, y1 = r.getBottom() - 46.0f;
                juce::ColourGradient vg (juce::Colours::black.withAlpha (0.0f), 0.0f, y0 - 6.0f, juce::Colours::black.withAlpha (0.0f), 0.0f, y1 + 10.0f, false);
                vg.addColour (0.12, juce::Colours::black.withAlpha (0.16f));
                vg.addColour (0.88, juce::Colours::black.withAlpha (0.16f));
                g.setGradientFill (vg);
                g.fillRect (r.getX(), y0 - 6.0f, r.getWidth(), y1 - y0 + 16.0f);
            }

            // the light itself, under the mouse (the card seems to tip towards you)
            if (hv > 0.01f)
            {
                g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.13f * hv), L.x, L.y,
                                                         juce::Colours::white.withAlpha (0.0f), L.x + r.getWidth() * 0.75f, L.y, true));
                g.fillRect (r);
                // and the far edge falls into shadow
                g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.0f), L.x, L.y,
                                                         juce::Colours::black.withAlpha (0.18f * hv), r.getCentreX() * 2.0f - L.x, r.getCentreY() * 2.0f - L.y, false));
                g.fillRect (r);
            }

            // the ominous rim: a light that breathes round each card, brighter under the mouse
            {
                const float breathe = 0.5f + 0.5f * std::sin (t * 1.1f + (float) i * 1.3f);
                const auto col = bile().interpolatedWith (wine(), 0.35f + 0.35f * std::sin (t * 0.37f + (float) i));
                for (int k = 0; k < 4; ++k)
                {
                    const float a = (0.06f + 0.07f * breathe + 0.30f * hv + 0.25f * c.pop) * (1.0f - (float) k * 0.24f);
                    g.setColour (col.withAlpha (a));
                    g.drawRoundedRectangle (r.reduced (0.8f + (float) k * 1.6f), rad, 1.6f);
                }
            }
            }

            // the pop: a flash and a burst of glints out of the picture (it wobbles, so the picture repaints too)
            if (c.pop > 0.01f)
            {
                g.setColour (juce::Colours::white.withAlpha (0.10f * c.pop * c.pop));
                g.fillRect (r);
                const auto o = art.isEmpty() ? r.getCentre() : art.getCentre();
                const float spread = 1.0f - c.pop;
                for (int k = 0; k < 9; ++k)
                {
                    const float a = (float) k / 9.0f * juce::MathConstants<float>::twoPi + (float) i;
                    const float dist = (18.0f + 22.0f * hash01 (k, i, 31u)) + spread * (40.0f + 30.0f * hash01 (k, i, 33u));
                    glint (g, { o.x + std::cos (a) * dist * 1.2f, o.y + std::sin (a) * dist * 0.8f }, 1.5f + 3.0f * c.pop,
                           (k % 3 == 0 ? bile() : juce::Colour (0xfffff3c8)).withAlpha (0.85f * c.pop));
                }
            }
        }

        //======================================================================
        void timerCallback() override
        {
            constexpr float dt = 1.0f / 30.0f;
            time += dt;
            if (! isShowing()) return;
            const bool stoneNow = Stone::get().ready.load();
            if (stoneNow && ! stoneShown) { stoneShown = true; repaint(); }

            // a change on a card pops it (a preset changes several: they pop one after another)
            int changed = 0;
            for (size_t i = 0; i < params.size() && (int) i < n; ++i)
                for (size_t q = 0; q < params[i].size(); ++q)
                {
                    const float v = proc.getParam (params[i][q]);
                    if (v != last[i][q])
                    {
                        last[i][q] = v;
                        auto& c = cards[i];
                        if (c.delay < 0.0f) c.delay = 0.07f * (float) changed;
                        ++changed;
                        break;
                    }
                }

            // the idle glint: one card at a time, every few seconds
            sweepWait -= dt;
            if (sweepWait <= 0.0f && n > 0)
            {
                cards[(size_t) sweepNext].sweep = 0.0f;
                sweepNext = (sweepNext + 2) % n;   // (II, IV, I, III, V ...: never two neighbours in a row)
                sweepWait = 7.0f;
            }

            for (int i = 0; i < n; ++i)
            {
                auto& c = cards[(size_t) i];
                bool live = false;
                if (c.delay >= 0.0f)
                {
                    c.delay -= dt;
                    if (c.delay < 0.0f) kick (c, changed > 2 ? 0.8f : 0.6f);
                    live = true;
                }
                const float target = (i == hovered) ? 1.0f : 0.0f;
                if (std::abs (c.hover - target) > 0.002f) { c.hover += (target - c.hover) * 0.22f; live = true; }
                else c.hover = target;
                if (i == hovered)
                {
                    c.light += (mouse - c.light) * 0.35f;
                    live = true;
                }
                if (c.sweep >= 0.0f) { c.sweep += dt / 1.1f; if (c.sweep > 1.0f) c.sweep = -1.0f; live = true; }
                // the springs
                c.pop = juce::jmax (0.0f, c.pop - dt * 2.2f);
                c.angV += (-120.0f * c.ang - 9.0f * c.angV) * dt;  c.ang += c.angV * dt;
                c.scV  += (-160.0f * c.sc  - 11.0f * c.scV) * dt;  c.sc  += c.scV * dt;
                if (c.pop > 0.0f || std::abs (c.ang) > 1.0e-4f || std::abs (c.angV) > 1.0e-3f || std::abs (c.sc) > 1.0e-4f) live = true;
                c.live = live;
                placeArt (i);
                if (live)
                {
                    c.faceT += dt;
                    repaintAround (i);
                }
            }
        }

        // a card's face, all round its picture but not the picture itself (by far the dearest part of a card to paint)
        void repaintAround (int i)
        {
            const auto r = cardRect (i).expanded (2.0f).toNearestInt();
            const auto a = artRect (i).expanded (1.0f).getSmallestIntegerContainer();
            if (a.isEmpty() || ! r.contains (a)) { repaint (r); return; }
            repaint (r.withBottom (a.getY()));
            repaint (r.withTop (a.getBottom()));
            repaint (r.withTop (a.getY()).withBottom (a.getBottom()).withRight (a.getX()));
            repaint (r.withTop (a.getY()).withBottom (a.getBottom()).withLeft (a.getRight()));
        }

        static void kick (Card& c, float strength)
        {
            c.pop = juce::jmax (c.pop, strength);
            c.angV += (c.angV >= 0.0f ? -1.0f : 1.0f) * 2.2f * strength;   // a little shake, alternating
            c.scV += 2.4f * strength;                                       // and a squash
        }

        // the picture wobbles and squashes with the pop (its own transform: the picture repaints, nothing else moves)
        void placeArt (int i)
        {
            if (! juce::isPositiveAndBelow (i, (int) arts.size())) return;
            const auto& c = cards[(size_t) i];
            const auto home = artHome[(size_t) i];
            const float s = 1.0f + c.sc * 0.5f;
            const auto ctr = home.getCentre();
            const bool active = std::abs (c.ang) + std::abs (c.sc) > 1.0e-3f;
            const auto tf = active ? juce::AffineTransform::rotation (c.ang * 0.12f, ctr.x, ctr.y).scaled (s, s, ctr.x, ctr.y) : juce::AffineTransform();
            if (tf != arts[(size_t) i]->getTransform()) arts[(size_t) i]->setTransform (tf);
        }

        //======================================================================
        // (the editor's mouse, through addMouseListener: this layer itself takes no clicks)
        void track (const juce::MouseEvent& e)
        {
            auto* parent = getParentComponent();
            if (parent == nullptr) return;
            const auto p = e.getEventRelativeTo (this).position;
            hovered = -1;
            if (! parent->isShowing() || ! getLocalBounds().toFloat().contains (p)) return;
            for (int i = 0; i < n; ++i)
            {
                const auto r = cardRect (i);
                if (r.contains (p)) { hovered = i; mouse = { (p.x - r.getX()) / r.getWidth(), (p.y - r.getY()) / r.getHeight() }; return; }
            }
        }
        void mouseMove  (const juce::MouseEvent& e) override { track (e); }
        void mouseEnter (const juce::MouseEvent& e) override { track (e); }
        void mouseDrag  (const juce::MouseEvent& e) override { track (e); }
        void mouseExit  (const juce::MouseEvent& e) override
        {
            // leaving one child for another also sends an exit: only a pointer outside the window clears the hover
            if (! editor.getLocalBounds().contains (e.getEventRelativeTo (&editor).getPosition())) hovered = -1;
        }
        void mouseDown  (const juce::MouseEvent& e) override
        {
            track (e);
            if (hovered >= 0) kick (cards[(size_t) hovered], 0.45f);
        }

        sk::SkProcessorBase& proc;
        juce::Component& editor;
        std::vector<std::vector<int>> params;
        std::vector<std::vector<float>> last;
        std::vector<Card> cards;
        std::vector<sk::ui::ArtBox*> arts;
        std::vector<juce::Rectangle<float>> artHome;
        int n = 0, hovered = -1, sweepNext = 1;
        float sweepWait = 2.5f;
        double time = 0.0;
        juce::Point<float> mouse { 0.5f, 0.5f };
        bool stoneShown = false;
    };
}
