#pragma once

// Cantrips: the small Audio Summoner plugins. A compact window (480 x 420)
// with the seal, "AUDIO SUMMONER" above the title and a gold CANTRIP ribbon,
// a pixel-art scene (drawn at 224 x 126 and shown at whole-pixel scales),
// a few pixel-font controls, one big button and a settings drawer.
// The engine side is the same Summoner Kit processor as the big plugins.

#include "SkUI.h"
#include "SkLight.h"
#include "SkAnim.h"
#include "SkRenderer.h"
#ifdef SK_GRIMOIRE_CANTRIP
 #include "SkGrimoire.h"       // opt-in look (summoner_grimoire_cantrip in plugin.cmake)
 #include "SkGrimoireHand.h"   // (its keys and rules)
#endif
#include <map>

namespace sk::cantrip
{
    //==========================================================================
    struct Palette
    {
        juce::Colour panel { 0xff1b140d }, edge { 0xff5a4527 }, gold { 0xffd9a441 }, ink { 0xfff3e7cc }, dim { 0xffa8977a },
                     well { 0xff0f0b07 }, btn { 0xffb8402c }, btnInk { 0xfffff3dc };
    };
    inline Palette& pal() { static Palette p; return p; }
   #ifdef SK_LIGHT_PARCHMENT
    // opt-in parchment Light skin (docs/design-system/light-skin.md): the window and its controls turn to paper; the pixel scene stays a dark plate.
    inline Palette& darkPal() { static Palette p; return p; }
    inline Palette parchmentOf (const Palette& d)
    {
        Palette l = d;
        l.panel = juce::Colour (0xfff2ebda); l.edge = juce::Colour (0xff8c7a58); l.gold = juce::Colour (0xff946a12);
        l.ink = juce::Colour (0xff2b2018); l.dim = juce::Colour (0xff5c4c38); l.well = juce::Colour (0xfffbf7ec);
        l.btn = d.btn.darker (0.1f); l.btnInk = juce::Colour (0xfffdf6e6);
       #ifdef SK_GRIMOIRE_CANTRIP
        const auto& t = sk::gm::kLight;   // the grimoire parchment
        l.panel = juce::Colour (t.bg); l.edge = juce::Colour (t.track).darker (0.15f); l.gold = juce::Colour (t.gold);
        l.ink = juce::Colour (t.ink); l.dim = juce::Colour (t.dim); l.well = juce::Colour (t.card);
       #endif
        return l;
    }
   #endif

    inline juce::Font cinzel (float height)
    {
       #ifdef SK_GRIMOIRE_CANTRIP
        return sk::gm::book (height * 1.25f);
       #endif
       #if SK_HAS_CINZEL
        static const juce::Typeface::Ptr face = juce::Typeface::createSystemTypefaceFor (SkFonts::CinzelBold_ttf, (size_t) SkFonts::CinzelBold_ttfSize);
        height *= sk::kTextScale;   // SkText.h (the pixel scene's own font is not scaled)
        if (face != nullptr) return juce::Font (juce::FontOptions (face).withHeight (height));
       #endif
        return juce::Font (juce::FontOptions ("Georgia", height, juce::Font::bold));
    }

    //==========================================================================
    // A 5 x 7 pixel font (capitals, digits and a little punctuation; '#' is a
    // diamond, '<' and '>' are small arrows).
    inline const std::array<uint8_t, 7>* glyph (char ch)
    {
        static const std::map<char, std::array<uint8_t, 7>> table = []
        {
            std::map<char, std::array<uint8_t, 7>> t;
            auto add = [&t] (char c, std::initializer_list<const char*> rows)
            {
                std::array<uint8_t, 7> g {};
                int i = 0;
                for (auto* r : rows) { uint8_t v = 0; for (int k = 0; k < 5; ++k) v = (uint8_t) ((v << 1) | (r[k] == '1' ? 1 : 0)); g[(size_t) i++] = v; }
                t[c] = g;
            };
            add ('A', { "01110","10001","10001","11111","10001","10001","10001" });
            add ('B', { "11110","10001","10001","11110","10001","10001","11110" });
            add ('C', { "01110","10001","10000","10000","10000","10001","01110" });
            add ('D', { "11110","10001","10001","10001","10001","10001","11110" });
            add ('E', { "11111","10000","10000","11110","10000","10000","11111" });
            add ('F', { "11111","10000","10000","11110","10000","10000","10000" });
            add ('G', { "01110","10001","10000","10111","10001","10001","01111" });
            add ('H', { "10001","10001","10001","11111","10001","10001","10001" });
            add ('I', { "01110","00100","00100","00100","00100","00100","01110" });
            add ('J', { "00111","00010","00010","00010","00010","10010","01100" });
            add ('K', { "10001","10010","10100","11000","10100","10010","10001" });
            add ('L', { "10000","10000","10000","10000","10000","10000","11111" });
            add ('M', { "10001","11011","10101","10101","10001","10001","10001" });
            add ('N', { "10001","10001","11001","10101","10011","10001","10001" });
            add ('O', { "01110","10001","10001","10001","10001","10001","01110" });
            add ('P', { "11110","10001","10001","11110","10000","10000","10000" });
            add ('Q', { "01110","10001","10001","10001","10101","10010","01101" });
            add ('R', { "11110","10001","10001","11110","10100","10010","10001" });
            add ('S', { "01111","10000","10000","01110","00001","00001","11110" });
            add ('T', { "11111","00100","00100","00100","00100","00100","00100" });
            add ('U', { "10001","10001","10001","10001","10001","10001","01110" });
            add ('V', { "10001","10001","10001","10001","10001","01010","00100" });
            add ('W', { "10001","10001","10001","10101","10101","10101","01010" });
            add ('X', { "10001","10001","01010","00100","01010","10001","10001" });
            add ('Y', { "10001","10001","01010","00100","00100","00100","00100" });
            add ('Z', { "11111","00001","00010","00100","01000","10000","11111" });
            add ('0', { "01110","10001","10011","10101","11001","10001","01110" });
            add ('1', { "00100","01100","00100","00100","00100","00100","01110" });
            add ('2', { "01110","10001","00001","00010","00100","01000","11111" });
            add ('3', { "11110","00001","00001","01110","00001","00001","11110" });
            add ('4', { "00010","00110","01010","10010","11111","00010","00010" });
            add ('5', { "11111","10000","11110","00001","00001","10001","01110" });
            add ('6', { "00110","01000","10000","11110","10001","10001","01110" });
            add ('7', { "11111","00001","00010","00100","01000","01000","01000" });
            add ('8', { "01110","10001","10001","01110","10001","10001","01110" });
            add ('9', { "01110","10001","10001","01111","00001","00010","01100" });
            add ('.', { "00000","00000","00000","00000","00000","01100","01100" });
            add (',', { "00000","00000","00000","00000","01100","00100","01000" });
            add (':', { "00000","01100","01100","00000","01100","01100","00000" });
            add ('!', { "00100","00100","00100","00100","00100","00000","00100" });
            add ('?', { "01110","10001","00001","00010","00100","00000","00100" });
            add ('-', { "00000","00000","00000","11111","00000","00000","00000" });
            add ('+', { "00000","00100","00100","11111","00100","00100","00000" });
            add ('%', { "11000","11001","00010","00100","01000","10011","00011" });
            add ('/', { "00001","00010","00010","00100","01000","01000","10000" });
            add ('\'', { "00100","00100","01000","00000","00000","00000","00000" });
            add ('(', { "00010","00100","01000","01000","01000","00100","00010" });
            add (')', { "01000","00100","00010","00010","00010","00100","01000" });
            add ('<', { "00010","00110","01110","11110","01110","00110","00010" });
            add ('>', { "01000","01100","01110","01111","01110","01100","01000" });
            add ('*', { "00000","10101","01110","11111","01110","10101","00000" });
            add ('=', { "00000","00000","11111","00000","11111","00000","00000" });
            add ('#', { "00000","00100","01110","11111","01110","00100","00000" });
            add ('&', { "01100","10010","10100","01000","10101","10010","01101" });
            add (' ', { "00000","00000","00000","00000","00000","00000","00000" });
            return t;
        }();
        const char c = (ch >= 'a' && ch <= 'z') ? (char) (ch - 32) : ch;
        auto it = table.find (c);
        return it == table.end() ? nullptr : &it->second;
    }

    inline int textWidth (const juce::String& s, int scale) { return s.length() * 6 * scale - scale; }

    // Pixel text into a Graphics context, at 'scale' screen pixels per font pixel.
    inline int drawText (juce::Graphics& g, const juce::String& s, int x, int y, int scale, juce::Colour c, bool shadow = true)
    {
        auto pass = [&] (int ox, int oy, juce::Colour col)
        {
            g.setColour (col);
            int cx = x;
            for (auto ch : s)
            {
                if (auto* gl = glyph ((char) ch))
                    for (int r = 0; r < 7; ++r)
                        for (int k = 0; k < 5; ++k)
                            if ((*gl)[(size_t) r] & (1 << (4 - k))) g.fillRect (cx + k * scale + ox, y + r * scale + oy, scale, scale);
                cx += 6 * scale;
            }
        };
        if (shadow && c.getPerceivedBrightness() > 0.5f) pass (scale / 2 + (scale > 1 ? 0 : 1), scale / 2 + (scale > 1 ? 0 : 1), juce::Colours::black.withAlpha (0.6f));
        pass (0, 0, c);
        return textWidth (s, scale);
    }

    //==========================================================================
    // Writable pixels of a scene image, plus sprites with a 1-pixel outline.
    inline uint32_t argb (juce::Colour c) { return c.getARGB(); }
    inline uint32_t rgb (uint32_t hex) { return 0xff000000u | hex; }

    struct Sprite
    {
        int w = 0, h = 0;
        std::vector<uint32_t> px;   // 0 = transparent
    };

    // rows: one string per row; pal: colour per character ('.' = nothing).
    inline Sprite makeSpriteFrom (std::vector<std::string> r, const std::map<char, uint32_t>& colours, uint32_t outline)
    {
        int w = 0;
        for (auto& s : r) w = std::max (w, (int) s.size());
        const int h = (int) r.size();
        Sprite sp;
        sp.w = w + 2; sp.h = h + 2;
        sp.px.assign ((size_t) (sp.w * sp.h), 0u);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < (int) r[(size_t) y].size(); ++x)
            {
                auto it = colours.find (r[(size_t) y][(size_t) x]);
                if (it != colours.end()) sp.px[(size_t) ((y + 1) * sp.w + x + 1)] = it->second;
            }
        if (outline != 0u)
        {
            auto copy = sp.px;
            for (int y = 0; y < sp.h; ++y)
                for (int x = 0; x < sp.w; ++x)
                {
                    if (copy[(size_t) (y * sp.w + x)] != 0u) continue;
                    bool near = false;
                    const int d[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
                    for (auto& o : d)
                    {
                        const int xx = x + o[0], yy = y + o[1];
                        if (xx >= 0 && yy >= 0 && xx < sp.w && yy < sp.h && copy[(size_t) (yy * sp.w + xx)] != 0u) near = true;
                    }
                    if (near) sp.px[(size_t) (y * sp.w + x)] = outline;
                }
        }
        return sp;
    }
    inline Sprite makeSpriteRows (const std::vector<const char*>& rows, const std::map<char, uint32_t>& colours, uint32_t outline = 0xff1a100a)
    {
        std::vector<std::string> r;
        for (auto* s : rows) r.emplace_back (s);
        return makeSpriteFrom (std::move (r), colours, outline);
    }
    inline Sprite makeSprite (std::initializer_list<const char*> rows, const std::map<char, uint32_t>& colours, uint32_t outline = 0xff1a100a)
    {
        std::vector<std::string> r;
        for (auto* s : rows) r.emplace_back (s);
        return makeSpriteFrom (std::move (r), colours, outline);
    }


    // A sprite into a Graphics context, 'scale' screen pixels per sprite pixel.
    inline void drawSprite (juce::Graphics& g, const Sprite& s, int x, int y, int scale)
    {
        for (int j = 0; j < s.h; ++j)
            for (int i = 0; i < s.w; ++i)
            {
                const uint32_t c = s.px[(size_t) (j * s.w + i)];
                if (c == 0u) continue;
                g.setColour (juce::Colour (c));
                g.fillRect (x + i * scale, y + j * scale, scale, scale);
            }
    }

    class Pix
    {
    public:
        Pix (juce::Image& img) : data (img, juce::Image::BitmapData::readWrite), w (img.getWidth()), h (img.getHeight()) {}
        int width() const { return w; }
        int height() const { return h; }

        inline void set (int x, int y, uint32_t c)
        {
            if ((unsigned) x >= (unsigned) w || (unsigned) y >= (unsigned) h) return;
            data.setPixelColour (x, y, juce::Colour (c));
        }
        inline juce::Colour get (int x, int y) const
        {
            if ((unsigned) x >= (unsigned) w || (unsigned) y >= (unsigned) h) return {};
            return data.getPixelColour (x, y);
        }
        // a translucent colour over what's there
        inline void blend (int x, int y, juce::Colour c, float a)
        {
            if ((unsigned) x >= (unsigned) w || (unsigned) y >= (unsigned) h || a <= 0.0f) return;
            const auto o = data.getPixelColour (x, y);
            data.setPixelColour (x, y, o.interpolatedWith (c, juce::jlimit (0.0f, 1.0f, a)).withAlpha (1.0f));
        }
        void rect (int x, int y, int rw, int rh, uint32_t c) { for (int j = 0; j < rh; ++j) for (int i = 0; i < rw; ++i) set (x + i, y + j, c); }
        void blendRect (int x, int y, int rw, int rh, juce::Colour c, float a) { for (int j = 0; j < rh; ++j) for (int i = 0; i < rw; ++i) blend (x + i, y + j, c, a); }
        void fill (uint32_t c) { rect (0, 0, w, h, c); }

        void sprite (const Sprite& s, int x, int y, bool flip = false, uint32_t tint = 0u)
        {
            for (int j = 0; j < s.h; ++j)
                for (int i = 0; i < s.w; ++i)
                {
                    const uint32_t c = s.px[(size_t) (j * s.w + (flip ? s.w - 1 - i : i))];
                    if (c != 0u) set (x + i, y + j, tint != 0u ? juce::Colour (c).interpolatedWith (juce::Colour (tint), 0.6f).getARGB() : c);
                }
        }
        void spriteScaled (const Sprite& s, int x, int y, int k, bool flip = false, uint32_t tint = 0u)
        {
            for (int j = 0; j < s.h; ++j)
                for (int i = 0; i < s.w; ++i)
                {
                    const uint32_t c = s.px[(size_t) (j * s.w + (flip ? s.w - 1 - i : i))];
                    if (c != 0u) rect (x + i * k, y + j * k, k, k, tint != 0u ? juce::Colour (c).interpolatedWith (juce::Colour (tint), 0.6f).getARGB() : c);
                }
        }
        // squashed vertically (0..1 of its height, from the feet up)
        void spriteSquash (const Sprite& s, int x, int y, float k, bool flip = false)
        {
            const int nh = std::max (1, (int) std::lround (s.h * k));
            for (int j = 0; j < nh; ++j)
            {
                const int sj = std::min (s.h - 1, (int) (j / k));
                for (int i = 0; i < s.w; ++i)
                {
                    const uint32_t c = s.px[(size_t) (sj * s.w + (flip ? s.w - 1 - i : i))];
                    if (c != 0u) set (x + i, y + (s.h - nh) + j, c);
                }
            }
        }
        void text (const juce::String& s, int x, int y, uint32_t c, uint32_t shadow = 0xff000000u)
        {
            for (int pass = shadow != 0u ? 0 : 1; pass < 2; ++pass)
            {
                int cx = x + (pass == 0 ? 1 : 0);
                for (auto ch : s)
                {
                    if (auto* gl = glyph ((char) ch))
                        for (int r = 0; r < 7; ++r)
                            for (int k = 0; k < 5; ++k)
                                if ((*gl)[(size_t) r] & (1 << (4 - k))) set (cx + k, y + r + (pass == 0 ? 1 : 0), pass == 0 ? shadow : c);
                    cx += 6;
                }
            }
        }
        // darkens toward black by 'a' (0..1)
        inline void shade (int x, int y, float a)
        {
            if ((unsigned) x >= (unsigned) w || (unsigned) y >= (unsigned) h || a <= 0.0f) return;
            const auto o = data.getPixelColour (x, y);
            const float k = 1.0f - juce::jlimit (0.0f, 1.0f, a);
            data.setPixelColour (x, y, juce::Colour::fromFloatRGBA (o.getFloatRed() * k, o.getFloatGreen() * k, o.getFloatBlue() * k, 1.0f));
        }

    private:
        juce::Image::BitmapData data;
        int w, h;
    };

    //==========================================================================
    // The pixel scene. Derived classes update() their state and render() into
    // the pixels; mouse positions arrive in scene pixels.
    class Scene : public juce::Component, private juce::Timer
    {
    public:
        static constexpr int W = 224, H = 126;
        explicit Scene (SkProcessorBase& p) : Scene (p, W, H, 30) {}
        // Opt-in: a scene with its own pixel size and frame rate (Sporedom: 448 x 252, drawn 1:1 in the same frame).
        // Mouse positions and render() then work in that size. Cantrips that use the constructor above are unchanged.
        Scene (SkProcessorBase& p, int w, int h, int fps) : proc (p), sw (w), sh (h), image (juce::Image::RGB, w, h, true)
        {
            setOpaque (true);
            fpsNow = fps < 1 ? 30 : fps;
            startTimerHz (fpsNow);
        }
        ~Scene() override { stopTimer(); }

        void paint (juce::Graphics& g) override
        {
            g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);
            g.drawImage (image, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
        }

        void mouseDown (const juce::MouseEvent& e) override { sceneDown (toScene (e.position), e); }
        void mouseDrag (const juce::MouseEvent& e) override { sceneDrag (toScene (e.position), e); }
        void mouseUp (const juce::MouseEvent& e) override { sceneUp (toScene (e.position), e); }
        void mouseMove (const juce::MouseEvent& e) override { sceneMove (toScene (e.position)); }

    protected:
        virtual void update (float dt) = 0;
        virtual void render (Pix& px) = 0;
        virtual void sceneDown (juce::Point<float>, const juce::MouseEvent&) {}
        virtual void sceneDrag (juce::Point<float>, const juce::MouseEvent&) {}
        virtual void sceneUp (juce::Point<float>, const juce::MouseEvent&) {}
        virtual void sceneMove (juce::Point<float>) {}

        float param (int i) const { return proc.getParam (i); }
        SkProcessorBase& proc;
        double time = 0.0;
        int sw = W, sh = H;   // the scene's size in pixels (W x H unless the opt-in constructor was used)

    private:
        juce::Point<float> toScene (juce::Point<float> p) const
        {
            return { p.x * (float) sw / (float) juce::jmax (1, getWidth()), p.y * (float) sh / (float) juce::jmax (1, getHeight()) };
        }
        void timerCallback() override
        {
            const float dt = 1.0f / (float) fpsNow;
            time += dt;
            update (dt);
            {
                Pix px (image);
                render (px);
            }
            repaint();
        }
        juce::Image image;
        int fpsNow = 30;
    };

    //==========================================================================
    // A parameter as a pixel bar (continuous), "< value >" (choice) or [x] (toggle).
    class Bar : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        Bar (SkProcessorBase& p, int param, juce::String label) : proc (p), index (param), name (std::move (label))
        {
            setTooltip (proc.paramHelp (index));
            sk::help::setTipTitle (*this, juce::String (proc.info (index).name));   // the tip card's heading
            if (name.isEmpty()) name = proc.info (index).name;
        }

        // the width kept for the value at the bar's right end: 52 px (four characters) at least, more when the widest value this
        // control can show (its lowest, highest and default, like "-12.0ST" or "2.00X") needs it, so a value never runs over the bar
        int valueW() const
        {
            const auto& in = proc.info (index);
            int w = 52;
            for (double x : { (double) in.lo, (double) in.hi, (double) in.def })
            {
                auto t = skc::formatValue (in, x).toUpperCase().removeCharacters (" ");
                if (t.length() > 7) t = t.substring (0, 7);
                w = juce::jmax (w, textWidth (t, 2) + 6);
            }
            return w;
        }

        void paint (juce::Graphics& g) override
        {
            const auto& P = pal();
            const auto& in = proc.info (index);
            const float v = proc.getParam (index);
            drawText (g, name.toUpperCase(), 0, 4, 2, hover ? P.ink : P.dim);
            const int bx = juce::jmax (labelW, 2), bw = getWidth() - bx;   // (a bar without a label keeps its left border inside the component)
            if (in.kind == 2)
            {
                const auto s = juce::String ("<  ") + skc::formatValue (in, v).toUpperCase() + "  >";
                drawText (g, s, bx, 4, 2, P.ink);
            }
            else if (in.kind == 1)
            {
                g.setColour (P.well); g.fillRect (bx, 3, 16, 16);
                g.setColour (P.edge); g.drawRect (bx, 3, 16, 16, 2);
                // toggle snap (SkAnim.h): the mark pops in with a small overshoot, in steps of a pixel
                mark.to (v > 0.5f ? 1.0f : 0.0f);
                const int ms = (int) std::lround (6.0f * juce::jmax (0.0f, mark.get()));
                if (ms > 0) { g.setColour (P.gold); g.fillRect (bx + 8 - ms / 2, 11 - ms / 2, ms, ms); }
            }
            else
            {
                const int barW = bw - valueW();
                auto* prm = proc.state->getParameter (in.id);
                const float n = prm != nullptr ? prm->getValue() : 0.0f;
                g.setColour (P.well); g.fillRect (bx, 6, barW, 10);
                g.setColour (P.edge); g.drawRect (bx - 2, 4, barW + 4, 14, 2);
                // preset flip (SkAnim.h): a loaded preset (a big jump) slides the bar to its new length; a drag follows exactly
                if (dragging || (! sk::motion::presetRecent() && std::abs (n - fillPos.get()) < 0.15f)) fillPos.snap (n); else fillPos.to (n);
                const int fw = (int) std::lround ((barW) * juce::jlimit (0.0f, 1.0f, fillPos.get()));
                g.setColour (P.gold); g.fillRect (bx, 6, fw, 10);
                g.setColour (P.gold.brighter (0.5f)); g.fillRect (bx, 6, fw, 2);
                // notches every 8 px, like a gauge
                g.setColour (P.well.withAlpha (0.6f));
                for (int x = bx + 8; x < bx + fw; x += 8) g.fillRect (x, 6, 2, 10);
                auto val = skc::formatValue (in, v).toUpperCase().removeCharacters (" ");
                if (val.length() > 7) val = val.substring (0, 7);
                drawText (g, val, getWidth() - textWidth (val, 2), 4, 2, P.ink);
            }
        }

        void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
        void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }

        void mouseDown (const juce::MouseEvent& e) override
        {
            const auto& in = proc.info (index);
            auto* prm = proc.state->getParameter (in.id);
            if (prm == nullptr) return;
            if (in.kind == 2)
            {
                const int n = in.numChoices;
                const int cur = (int) std::lround (proc.getParam (index));
                const int step = e.x < labelW + (getWidth() - labelW) / 2 ? -1 : 1;
                proc.setParamFromUi (index, (float) ((cur + step + n) % n));
                repaint();
                return;
            }
            if (in.kind == 1) { proc.setParamFromUi (index, proc.getParam (index) > 0.5f ? 0.0f : 1.0f); repaint(); return; }
            prm->beginChangeGesture();
            dragging = true;
            mouseDrag (e);
        }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (! dragging) return;
            auto* prm = proc.state->getParameter (proc.info (index).id);
            const int barW = getWidth() - juce::jmax (labelW, 2) - valueW();
            prm->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, (float) (e.x - juce::jmax (labelW, 2)) / (float) juce::jmax (1, barW)));
            repaint();
        }
        void mouseUp (const juce::MouseEvent&) override
        {
            if (! dragging) return;
            dragging = false;
            if (auto* prm = proc.state->getParameter (proc.info (index).id)) prm->endChangeGesture();
        }
        void mouseDoubleClick (const juce::MouseEvent&) override
        {
            if (proc.info (index).kind != 0) return;
            if (auto* prm = proc.state->getParameter (proc.info (index).id))
            {
                prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->getDefaultValue()); prm->endChangeGesture();
            }
        }
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
        {
            if (proc.info (index).kind != 0) return;
            if (auto* prm = proc.state->getParameter (proc.info (index).id))
            {
                prm->beginChangeGesture();
                prm->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, prm->getValue() + w.deltaY * 0.05f));
                prm->endChangeGesture();
            }
        }

        int labelW = 104;   // (was 96: too tight for eight-letter labels like STRENGTH, PRESENCE, FOOTWEAR)

    private:
        SkProcessorBase& proc;
        int index;
        juce::String name;
        bool hover = false, dragging = false;
        sk::anim::Spring mark { *this }, fillPos { *this, 0.8f };
    };

    //==========================================================================
    class BigButton : public juce::Button
    {
    public:
        explicit BigButton (const juce::String& t) : juce::Button (t) {}
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const auto& P = pal();
            auto r = getLocalBounds();
           #ifdef SK_GRIMOIRE_CANTRIP
            {
                // a cut-corner key filled with the plugin's button colour
                const auto q = r.toFloat().withTrimmedBottom (2.0f).translated (0.0f, down ? 1.0f : 0.0f);
                g.setColour (juce::Colours::black.withAlpha (0.22f)); g.fillPath (sk::gm::cut (q.translated (0.0f, 2.0f), 8.0f));
                g.setColour (down ? P.btn.darker (0.3f) : (over ? P.btn.brighter (0.12f) : P.btn)); g.fillPath (sk::gm::cut (q, 8.0f));
                g.setColour (P.gold.withAlpha (over ? 1.0f : 0.85f)); g.strokePath (sk::gm::cut (q.reduced (0.6f), 8.0f), juce::PathStrokeType (1.2f));
                g.setColour (P.btnInk.withAlpha (0.28f)); g.strokePath (sk::gm::cut (q.reduced (3.5f), 6.5f), juce::PathStrokeType (0.8f));
                g.setColour (P.btnInk);
                g.setFont (cinzel (getHeight() < 34 ? 13.0f : 17.0f));
                g.drawText (sk::gm::hand::titled (getButtonText()), q, juce::Justification::centred, false);
                return;
            }
           #endif
            g.setColour (P.edge); g.fillRect (r);
            r.reduce (2, 2);
            g.setColour (down ? P.btn.darker (0.3f) : (over ? P.btn.brighter (0.15f) : P.btn));
            g.fillRect (r);
            g.setColour (juce::Colours::white.withAlpha (down ? 0.05f : 0.18f)); g.fillRect (r.getX(), r.getY(), r.getWidth(), 2);
            g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRect (r.getX(), r.getBottom() - 3, r.getWidth(), 3);
            g.setColour (P.btnInk);
            g.setFont (cinzel (getHeight() < 34 ? 13.0f : 17.0f));
            g.drawText (getButtonText(), r.translated (0, down ? 1 : 0), juce::Justification::centred, false);
        }
    };

    // A small square pixel button (settings, help, close).
    class IconButton : public juce::Button
    {
    public:
        IconButton (const juce::String& t, char g) : juce::Button (t), ch (g) {}
        void paintButton (juce::Graphics& g, bool over, bool) override
        {
            const auto& P = pal();
           #ifdef SK_GRIMOIRE_CANTRIP
            {
                const auto q = getLocalBounds().toFloat().reduced (0.5f);
                g.setColour (P.well); g.fillPath (sk::gm::cut (q, 6.0f));
                g.setColour (P.gold.withAlpha (over ? 1.0f : 0.7f)); g.strokePath (sk::gm::cut (q.reduced (0.5f), 6.0f), juce::PathStrokeType (1.0f));
                g.setColour (P.ink);
                if (ch == '*')   // the settings: a diamond in a diamond
                {
                    g.strokePath (sk::gm::diamondPath (q.getCentre(), 7.5f), juce::PathStrokeType (1.3f));
                    g.fillPath (sk::gm::diamondPath (q.getCentre(), 3.0f));
                }
                else { g.setFont (cinzel (15.0f)); g.drawText (juce::String::charToString (ch), q, juce::Justification::centred, false); }
                return;
            }
           #endif
            g.setColour (P.edge); g.drawRect (getLocalBounds(), 2);
            drawText (g, juce::String::charToString (ch), getWidth() / 2 - 5, getHeight() / 2 - 7, 2, over ? P.ink : P.dim, false);
        }
    private:
        char ch;
    };

    //==========================================================================
    // Presets in the header: "< NAME >"; click the name for the full menu.
    class PresetChip : public juce::Component
    {
    public:
        explicit PresetChip (SkProcessorBase& p) : proc (p) {}

        void paint (juce::Graphics& g) override
        {
            const auto& P = pal();
            const int idx = proc.getPresetIndex();
            juce::String name = juce::isPositiveAndBelow (idx, proc.numPresets()) ? proc.presetName (idx) : juce::String ("Custom");
            if (proc.presetIsEdited()) name += "*";
           #ifdef SK_GRIMOIRE_CANTRIP
            {
                const auto q = getLocalBounds().toFloat().reduced (0.5f);
                g.setColour (P.well); g.fillPath (sk::gm::cut (q, 7.0f));
                g.setColour (P.gold.withAlpha (0.75f)); g.strokePath (sk::gm::cut (q.reduced (0.5f), 7.0f), juce::PathStrokeType (1.0f));
                juce::Path arrows;
                const float cy = q.getCentreY(), w = q.getRight();
                arrows.addTriangle (13.0f, cy - 4.5f, 13.0f, cy + 4.5f, 6.0f, cy);
                arrows.addTriangle (w - 13.0f, cy - 4.5f, w - 13.0f, cy + 4.5f, w - 6.0f, cy);
                g.setColour (P.ink.withAlpha (0.8f)); g.fillPath (arrows);
                const float iw = (float) getHeight() - 10.0f;
                sk::sigilui::draw (g, juce::isPositiveAndBelow (idx, proc.numPresets()) ? proc.presetName (idx) : juce::String ("Custom"),
                                   { 21.0f, 5.0f, iw, iw }, P.gold, 1.0f);
                g.setColour (P.ink); g.setFont (cinzel (12.0f));
                g.drawFittedText (name, juce::Rectangle<float> (21.0f + iw, 0.0f, w - 42.0f - iw, (float) getHeight()).toNearestInt(), juce::Justification::centred, 1, 0.7f);
                return;
            }
           #endif
            g.setColour (P.well); g.fillRect (getLocalBounds());
            g.setColour (P.edge); g.drawRect (getLocalBounds(), 2);
            drawText (g, "<", 6, getHeight() / 2 - 7, 2, P.dim, false);
            drawText (g, ">", getWidth() - 16, getHeight() / 2 - 7, 2, P.dim, false);
            name = name.toUpperCase();
            // A name that does not fit at full size is drawn at half size (not cut to "APPRENTIC."); only past that is it cut.
            int sc = 2;
            if (name.length() > (getWidth() - 84) / 12) sc = 1;
            const int maxChars = (getWidth() - 66) / (6 * sc);
            if (name.length() > maxChars) name = name.substring (0, maxChars - 1) + ".";
            const int iw = getHeight() - 8;
            sk::sigilui::draw (g, juce::isPositiveAndBelow (idx, proc.numPresets()) ? proc.presetName (idx) : juce::String ("Custom"),
                               { 22.0f, 4.0f, (float) iw, (float) iw }, P.gold, 1.0f);
            drawText (g, name, (getWidth() - textWidth (name, sc)) / 2 + iw / 2, getHeight() / 2 - (sc == 2 ? 7 : 4), sc, P.ink, false);
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            const int n = proc.numPresets();
            if (e.x < 22 || e.x > getWidth() - 22)
            {
                const int cur = proc.getPresetIndex(), step = e.x < 22 ? -1 : 1;
                const int from = juce::isPositiveAndBelow (cur, n) ? cur : (step > 0 ? -1 : 0);
                if (n > 0) proc.applyPreset ((from + step + n) % n);
                repaint();
                return;
            }
            proc.refreshUserPresets();
            const int f = proc.numFactoryPresets(), total = proc.numPresets(), cur = proc.getPresetIndex();
            juce::PopupMenu m;
            m.addSectionHeader ("Presets");
            for (int i = 0; i < f; ++i) sk::sigilui::menuItem (m, i + 1, proc.presetName (i), i == cur, pal().gold);
            if (total > f)
            {
                m.addSectionHeader ("Your presets");
                for (int i = f; i < total; ++i) sk::sigilui::menuItem (m, i + 1, proc.presetName (i), i == cur, pal().gold);
            }
            m.addSeparator();
            m.addItem (kSave, "Save as new preset...");
            if (proc.isUserPreset (cur)) m.addItem (kDelete, "Delete \"" + proc.presetName (cur) + "\"");
            m.setLookAndFeel (&getLookAndFeel());   // the menu takes the window's look (a menu has none of its own)
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                             [safe = juce::Component::SafePointer<PresetChip> (this)] (int r) { if (safe != nullptr) safe->chosen (r); });
        }

    private:
        enum { kSave = 100001, kDelete };
        void chosen (int r)
        {
            if (r <= 0) return;
            if (r == kSave)
            {
                auto* w = new juce::AlertWindow ("Save preset", "Name your preset.", juce::MessageBoxIconType::NoIcon, this);
                w->addTextEditor ("name", "My " + proc.presetName (juce::jmax (0, proc.getPresetIndex())));
                w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
                w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
                w->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<PresetChip> (this), w] (int res)
                {
                    if (safe == nullptr || res != 1) return;
                    const auto name = w->getTextEditorContents ("name").trim();
                    if (name.isNotEmpty()) safe->proc.saveUserPreset (name);
                    safe->repaint();
                }), true);
                return;
            }
            if (r == kDelete) { proc.deleteUserPreset (proc.getPresetIndex()); repaint(); return; }
            proc.applyPreset (r - 1);
            repaint();
        }
        SkProcessorBase& proc;
    };

    //==========================================================================
    // Dark popup menus and dialogs to match.
    class LookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        LookAndFeel() { refresh(); }
        void refresh()
        {
            const auto& P = pal();
            setColour (juce::PopupMenu::backgroundColourId, P.panel);
            setColour (juce::PopupMenu::textColourId, P.ink);
            setColour (juce::PopupMenu::headerTextColourId, P.gold);
            setColour (juce::PopupMenu::highlightedBackgroundColourId, P.edge);
            setColour (juce::PopupMenu::highlightedTextColourId, P.ink);
            setColour (juce::AlertWindow::backgroundColourId, P.panel);
            setColour (juce::AlertWindow::textColourId, P.ink);
            setColour (juce::AlertWindow::outlineColourId, P.gold);
            setColour (juce::TextEditor::backgroundColourId, P.well);
            setColour (juce::TextEditor::textColourId, P.ink);
            setColour (juce::TextEditor::outlineColourId, P.edge);
            setColour (juce::TextButton::buttonColourId, P.well);
            setColour (juce::TextButton::textColourOffId, P.ink);
            setColour (juce::TooltipWindow::backgroundColourId, P.well);
            setColour (juce::TooltipWindow::textColourId, P.ink);
            setColour (juce::TooltipWindow::outlineColourId, P.gold);
        }
        juce::Font getPopupMenuFont() override { return grimoire::body (15.0f); }   // menus in the house serif, as the Hand windows
       #ifdef SK_GRIMOIRE_CANTRIP
        // the dialogs (the licence key, save a preset) in the grimoire lettering, with its keys
        juce::Font getAlertWindowTitleFont() override { return cinzel (17.0f); }
        juce::Font getAlertWindowMessageFont() override { return grimoire::body (14.0f); }
        juce::Font getAlertWindowFont() override { return grimoire::body (14.0f); }
        juce::Font getTextButtonFont (juce::TextButton&, int) override { return grimoire::body (14.0f); }
        void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
        {
            const auto r = b.getLocalBounds().toFloat().reduced (1.5f);
            const auto& P = pal();
            g.setColour (P.well); g.fillPath (sk::gm::cut (r, 5.0f));
            g.setColour (P.gold.withAlpha (over || down ? 1.0f : 0.7f)); g.strokePath (sk::gm::cut (r.reduced (0.5f), 5.0f), juce::PathStrokeType (1.0f));
        }
       #endif
    };

    //==========================================================================
    struct Spec
    {
        juce::String title;
        sk::ui::Emblem emblem = sk::ui::Emblem::none;
        juce::String about;   // shown when you press "?"
        bool ribbonUp = false;   // opt-in, for long titles: the CANTRIP ribbon sits beside "AUDIO SUMMONER" instead of after the title
    };

    // The whole Cantrip window.
    class Editor : public juce::Component, private juce::Timer
    {
    public:
        static constexpr int kW = 480, kH = 420;
        static inline const juce::Rectangle<int> sceneRect { 16, 52, Scene::W * 2, Scene::H * 2 };

        Editor (SkProcessorBase& p, Spec s) : proc (p), spec (std::move (s)), presets (p), tips (this, 600)
        {
           #ifdef SK_LIGHT_PARCHMENT
            darkPal() = pal();   // the plugin has just set its dark palette
            if (sk::lightmode::on()) pal() = parchmentOf (darkPal());
            lnf.refresh();
            drawer.addButton ("LIGHT MODE", [this]
            {
                sk::lightmode::set (! sk::lightmode::on());
                pal() = sk::lightmode::on() ? parchmentOf (darkPal()) : darkPal();
                lnf.refresh();
                std::function<void (juce::Component&)> all = [&] (juce::Component& c) { c.repaint(); for (auto* k : c.getChildren()) all (*k); };
                all (*this);
            });
           #endif
            setLookAndFeel (&lnf);
            addAndMakeVisible (presets);
            addAndMakeVisible (gearButton);
            addAndMakeVisible (helpButton);
            gearButton.setTooltip ("Output, ceiling and listening settings");
            helpButton.setTooltip ("What this cantrip does");
            licenseButton.onClick = [this]
            {
                sk::lic::showDialog (*this, juce::String (proc.getName()),
                                     [this] (const juce::String& k) { return proc.activateLicense (k); },
                                     [this] { licenseButton.setVisible (false); });
            };
            licenseButton.setTooltip ("This copy isn't activated: every 50 seconds the sound goes silent for 5 seconds. Click to enter your key.");
            proc.recheckLicense();
            addChildComponent (licenseButton);
            licenseButton.setVisible (! proc.licensed.load());
            gearButton.onClick = [this]
            {
                drawer.setVisible (! drawer.isVisible()); about.setVisible (false);
                // a drawer taller than the scene (paged, or more than 8 rows) covers the rows under it too,
                // so its lower settings are on top and can be reached
                if (drawer.isVisible() && (! drawer.pages.isEmpty() || drawer.rowComps.size() > 8)) drawer.toFront (false);
            };
            helpButton.onClick = [this] { about.setVisible (! about.isVisible()); drawer.setVisible (false); };
            addChildComponent (drawer);
            addChildComponent (about);
            about.text = spec.about;
            drawer.close.onClick = [this] { drawer.setVisible (false); };
            setSize (kW, kH);
            startTimerHz (10);
        }
        ~Editor() override
        {
            stopTimer();
            setLookAndFeel (nullptr);
            sk::fx::Stone::joinAll();   // (see Stone: no thread may outlive the editor, or the host hangs on unload)
        }

        // ---- building (call in the constructor) ----
        void setScene (Scene& s) { scene = &s; addAndMakeVisible (s); s.toBack(); resized(); }
        Bar* bar (int param, const juce::String& label = {})
        {
            bars.push_back (std::make_unique<Bar> (proc, param, label));
            addAndMakeVisible (*bars.back());
            rows.push_back (bars.back().get());
            resized();
            return bars.back().get();
        }
        BigButton& button (const juce::String& text, std::function<void()> onClick)
        {
            big.setButtonText (text);
            big.onClick = std::move (onClick);
            addAndMakeVisible (big);
            resized();
            return big;
        }
        Bar* underButton (int param)
        {
            under = std::make_unique<Bar> (proc, param, " ");
            under->labelW = 0;
            addAndMakeVisible (*under);
            resized();
            return under.get();
        }
        // any component as a row under the scene, or under the big button
        void row (juce::Component& c) { addAndMakeVisible (c); rows.push_back (&c); resized(); }
        void placeUnder (juce::Component& c) { addAndMakeVisible (c); underComp = &c; resized(); }
        Bar* setting (int param, const juce::String& label = {}) { return drawer.add (proc, param, label); }
        void settingButton (const juce::String& text, std::function<void()> fn) { drawer.addButton (text, std::move (fn)); }
        // any component as a row in the drawer
        void settingRow (juce::Component& c) { drawer.addRow (c); }
        // Opt-in: when there are more settings than fit, start a named page;
        // the drawer then shows tabs instead of "SETTINGS", and each page's
        // buttons sit under its rows. Cantrips that never call it look the same.
        void settingPage (const juce::String& name) { drawer.addPage (name); }
        // opt-in: the rows added after this go in a new card in the drawer with this name (without it, a page's rows share one card)
        void settingGroup (const juce::String& name) { drawer.addGroup (name); }
        void outputSettings()
        {
            setting (proc.lockParam(), "Lock random");
        }

        void resized() override
        {
            presets.setBounds (kW - 16 - 66 - 168, 12, 168, 28);
            gearButton.setBounds (kW - 16 - 62, 12, 28, 28);
            helpButton.setBounds (kW - 16 - 28, 12, 28, 28);
            licenseButton.setBounds (sceneRect.getRight() - 118, sceneRect.getY() + 4, 114, 18);   // over the scene's top-right corner, only while unlicensed
            licenseButton.toFront (false);
            if (scene != nullptr) scene->setBounds (sceneRect);
            drawer.setBounds (sceneRect.withBottom (kH - 30));   // (over the scene and the controls)
            about.setBounds (sceneRect);
            // four or more rows would run into the footer line: tighter rows start a little higher
            const bool tight = rows.size() > 3;
            const int top = sceneRect.getBottom() + (tight ? 6 : 10), pitch = tight ? 19 : 24, rowH = tight ? 18 : 22;
            for (size_t i = 0; i < rows.size(); ++i) rows[i]->setBounds (16, top + (int) i * pitch, 262, rowH);
            big.setBounds (294, top, 170, 40);
            if (under != nullptr) under->setBounds (294, top + 48, 170, 22);
            if (underComp != nullptr) underComp->setBounds (294, top + 48, 170, 22);
        }

       #ifdef SK_GRIMOIRE_CANTRIP
        // the grimoire look: the mark in a diamond, the name, a rule, a cut frame round the scene and the credit under a rule
        void paintGrimoire (juce::Graphics& g)
        {
            const auto& P = pal();
            const bool day = sk::lightmode::on();
            if (day) sk::gm::paintGround (g, (float) kW, (float) kH);
            else
            {
                g.fillAll (P.panel);
                g.setGradientFill (juce::ColourGradient (P.gold.withAlpha (0.07f), kW * 0.5f, kH * 0.55f, P.gold.withAlpha (0.0f), kW * 0.5f + 300.0f, kH * 0.55f, true));
                g.fillRect (0, 0, kW, kH);
            }
            const juce::Point<float> m (33.0f, 26.0f);
            constexpr float half = 19.0f;
            g.setColour (P.well); g.fillPath (sk::gm::diamondPath (m, half));
            g.setColour (P.gold); g.strokePath (sk::gm::diamondPath (m, half), juce::PathStrokeType (1.4f));
            g.setColour (P.gold.withAlpha (0.35f)); g.strokePath (sk::gm::diamondPath (m, half - 3.0f), juce::PathStrokeType (0.8f));
            for (float dy : { -half, half }) sk::gm::diamond (g, { m.x, m.y + dy }, 2.4f, P.gold);
            sk::ui::drawEmblem (g, spec.emblem, juce::Rectangle<float> (15.0f, 15.0f).withCentre (m), P.gold);
            brand::mark (brand::logo, juce::Rectangle<float> (38.0f, 38.0f).withCentre (m));
            brand::mark (brand::name, { 60.0f, 35.0f, 150.0f, 14.0f });
            {
                const auto vr = juce::Rectangle<float> ((float) kW - 16.0f - 64.0f, 0.0f, 64.0f, 11.0f);
                g.setColour (P.dim.withAlpha (0.85f)); g.setFont (cinzel (8.5f));
                g.drawText (brand::versionLabel(), vr, juce::Justification::centredRight, false);
                brand::mark (brand::versionTag, vr);
            }
            g.setColour (P.ink); g.setFont (cinzel (21.0f));
            g.drawText (sk::gm::hand::titled (spec.title), 59, 6, 200, 28, juce::Justification::centredLeft, false);
            g.setColour (P.dim); g.setFont (sk::gm::italic (10.5f));
            g.drawText ("an Audio Summoner cantrip", 60, 34, 200, 14, juce::Justification::centredLeft, false);
            sk::gm::hand::fadingRule (g, 16.0f, (float) kW - 16.0f, 51.0f, P.gold.withAlpha (0.5f));

            const float fy = (float) kH - 26.0f;
            sk::gm::hand::fadingRule (g, 16.0f, kW * 0.5f - 8.0f, fy, P.gold.withAlpha (0.6f));
            sk::gm::hand::fadingRule (g, kW * 0.5f + 8.0f, (float) kW - 16.0f, fy, P.gold.withAlpha (0.6f));
            sk::gm::hollowDiamond (g, { kW * 0.5f, fy }, 3.8f, P.gold, P.panel);
            juce::String left, right;
            footer (left, right);
            g.setColour (P.dim); g.setFont (sk::gm::italic (11.0f));
            g.drawText (sk::gm::hand::titled (left), 16, (int) fy + 6, 300, 16, juce::Justification::centredLeft, false);
            g.drawText (sk::gm::hand::titled (right), kW - 216, (int) fy + 6, 200, 16, juce::Justification::centredRight, false);
        }
        // the frame round the scene goes over it: cut corners and a fine line, a diamond on the long edges
        void paintOverChildren (juce::Graphics& g) override
        {
            if (drawer.isVisible() || about.isVisible()) return;
            const auto& P = pal();
            const auto r = sceneRect.expanded (2).toFloat();
            const auto inner = sk::gm::cut (r.reduced (0.5f), 9.0f);
            {
                juce::Path corners;   // the scene's square corners, covered with the window's ground
                corners.addRectangle (r.expanded (0.5f)); corners.addPath (inner); corners.setUsingNonZeroWinding (false);
                juce::Graphics::ScopedSaveState s (g);
                if (sk::lightmode::on()) { g.reduceClipRegion (corners); sk::gm::paintGround (g, (float) kW, (float) kH); }
                else { g.setColour (P.panel); g.fillPath (corners); }
            }
            g.setColour (P.gold.withAlpha (0.85f)); g.strokePath (inner, juce::PathStrokeType (1.2f));
            for (float y : { r.getY() + 0.5f, r.getBottom() - 0.5f }) sk::gm::hollowDiamond (g, { r.getCentreX(), y }, 4.0f, P.gold, P.panel);
        }
       #endif

        void paint (juce::Graphics& g) override
        {
           #ifdef SK_GRIMOIRE_CANTRIP
            paintGrimoire (g);
            return;
           #endif
            const auto& P = pal();
            g.fillAll (P.panel);
            g.setColour (P.edge);
            g.drawRect (getLocalBounds(), 1);
            // gilt corners
            g.setColour (P.gold);
            const int c = 16;
            g.fillRect (0, 0, c, 2); g.fillRect (0, 0, 2, c);
            g.fillRect (kW - c, 0, c, 2); g.fillRect (kW - 2, 0, 2, c);
            g.fillRect (0, kH - 2, c, 2); g.fillRect (0, kH - c, 2, c);
            g.fillRect (kW - c, kH - 2, c, 2); g.fillRect (kW - 2, kH - c, 2, c);
            // the family detail (Book II's corner dot), as one pixel square
            g.fillRect (6, 6, 3, 3); g.fillRect (kW - 9, 6, 3, 3); g.fillRect (6, kH - 9, 3, 3); g.fillRect (kW - 9, kH - 9, 3, 3);

            // the seal
            const juce::Rectangle<float> seal (16.0f, 9.0f, 34.0f, 34.0f);
            g.setColour (P.gold.withAlpha (0.14f));   // gold wax
            g.fillEllipse (seal.reduced (1.0f));
            g.setColour (P.gold);
            g.drawEllipse (seal.reduced (1.0f), 1.6f);
            g.drawEllipse (seal.reduced (4.5f), 1.0f);
            sk::ui::drawEmblem (g, spec.emblem, seal.reduced (9.0f), P.gold);
            // the logo, "AUDIO SUMMONER" and the version are a link to the website (see Brand.h)
            brand::mark (brand::logo, seal.expanded (2.0f));
            brand::mark (brand::name, { 58.0f, 8.0f, spec.ribbonUp ? 104.0f : 168.0f, 14.0f });
            {
                const auto vr = juce::Rectangle<float> ((float) kW - 16.0f - 64.0f, 1.0f, 64.0f, 11.0f);
                g.setColour (P.dim.withAlpha (0.85f));
                g.setFont (cinzel (8.5f));
                g.drawText (brand::versionLabel(), vr, juce::Justification::centredRight, false);
                brand::mark (brand::versionTag, vr);
            }
            // eyebrow, title, ribbon
            const float tw = juce::GlyphArrangement::getStringWidth (cinzel (19.0f), spec.title.toUpperCase());
            juce::Path rib;
            if (spec.ribbonUp)
            {
                g.setColour (P.dim);
                g.setFont (cinzel (10.5f));
                g.drawText ("AUDIO SUMMONER", 58, 9, 200, 12, juce::Justification::centredLeft, false);
                g.setColour (P.ink);
                g.setFont (cinzel (19.0f));
                g.drawText (spec.title.toUpperCase(), 58, 22, 220, 22, juce::Justification::centredLeft, false);
                const float ex = 58.0f + juce::GlyphArrangement::getStringWidth (cinzel (10.5f), "AUDIO SUMMONER") + 8.0f, ey = 9.0f, ew = 56.0f, eh = 12.0f;
                rib.startNewSubPath (ex, ey); rib.lineTo (ex + ew, ey); rib.lineTo (ex + ew - 5.0f, ey + eh * 0.5f); rib.lineTo (ex + ew, ey + eh);
                rib.lineTo (ex, ey + eh); rib.closeSubPath();
                g.setColour (P.gold); g.fillPath (rib);
                g.setColour (P.panel); g.setFont (cinzel (8.5f));
                g.drawText ("CANTRIP", juce::Rectangle<float> (ex, ey, ew - 5.0f, eh), juce::Justification::centred, false);
            }
            else
            {
            g.setColour (P.dim);
            g.setFont (cinzel (10.5f));
            g.drawText ("A U D I O   S U M M O N E R", 58, 10, 200, 12, juce::Justification::centredLeft, false);
            g.setColour (P.ink);
            g.setFont (cinzel (19.0f));
            g.drawText (spec.title.toUpperCase(), 58, 22, 220, 22, juce::Justification::centredLeft, false);
            const float rx = 58.0f + tw + 10.0f, ry = 26.0f, rw = 70.0f, rh = 16.0f;
            rib.startNewSubPath (rx, ry); rib.lineTo (rx + rw, ry); rib.lineTo (rx + rw - 6.0f, ry + rh * 0.5f); rib.lineTo (rx + rw, ry + rh);
            rib.lineTo (rx, ry + rh); rib.closeSubPath();
            g.setColour (P.gold); g.fillPath (rib);
            g.setColour (P.panel); g.setFont (cinzel (10.5f));
            g.drawText ("CANTRIP", juce::Rectangle<float> (rx, ry, rw - 6.0f, rh), juce::Justification::centred, false);
            }

            // scene border
            g.setColour (P.edge);
            g.drawRect (sceneRect.expanded (2), 2);

            // footer
            const int fy = kH - 26;
            g.setColour (P.edge); g.fillRect (16, fy, kW - 32, 1);
            juce::String left, right;
            footer (left, right);
            g.setColour (P.dim);
            g.setFont (cinzel (10.5f));
            g.drawText (juce::String (juce::CharPointer_UTF8 ("\xe2\x97\x86  ")) + left.toUpperCase(), 16, fy + 5, 300, 16, juce::Justification::centredLeft, false);
            g.drawText (right.toUpperCase() + juce::String (juce::CharPointer_UTF8 ("  \xe2\x97\x86")), kW - 216, fy + 5, 200, 16, juce::Justification::centredRight, false);
        }

    protected:
        virtual void tick() {}
        virtual void footer (juce::String& left, juce::String& right)
        {
            const int idx = proc.getPresetIndex();
            left = "Preset: " + (juce::isPositiveAndBelow (idx, proc.numPresets()) ? proc.presetName (idx) : juce::String ("Custom"));
            static const char* modes[4] = { "Stereo", "Binaural", "5.1", "7.1" };
            right = modes[juce::jlimit (0, 3, proc.getOutputMode())];
        }
        juce::String fmt (int param) const { return skc::formatValue (proc.info (param), proc.getParam (param)); }
        SkProcessorBase& proc;

    private:
        void timerCallback() override
        {
            tick();
            presets.repaint();
            for (auto* b : rows) b->repaint();
            if (under != nullptr) under->repaint();
            if (underComp != nullptr) underComp->repaint();
            if (drawer.isVisible()) drawer.repaintBars();
            repaint (0, kH - 28, kW, 28);
        }

        // The settings drawer (over the scene).
        struct Drawer : public juce::Component
        {
            struct Group { juce::String name; size_t firstRow; };
            struct CardRect { juce::String name; int y0, y1; };
            std::vector<Group> groups;
            std::vector<CardRect> cardRects;
            Drawer() { addAndMakeVisible (close); }
            Bar* add (SkProcessorBase& p, int param, const juce::String& label)
            {
                items.push_back (std::make_unique<Bar> (p, param, label));
                items.back()->labelW = 150;
                addAndMakeVisible (*items.back());
                rowComps.push_back (items.back().get());
                rowPage.push_back (currentPage());
                resized();
                return items.back().get();
            }
            void addRow (juce::Component& c)
            {
                addAndMakeVisible (c);
                rowComps.push_back (&c);
                rowPage.push_back (currentPage());
                resized();
            }
            void addButton (const juce::String& text, std::function<void()> fn)
            {
                buttons.push_back (std::make_unique<BigButton> (text));
                buttons.back()->onClick = std::move (fn);
                addAndMakeVisible (*buttons.back());
                buttonPage.push_back (currentPage());
                resized();
            }
            void addPage (const juce::String& name) { pages.add (name); resized(); }
            void addGroup (const juce::String& name) { groups.push_back ({ name, rowComps.size() }); }
            int currentPage() const { return juce::jmax (0, pages.size() - 1); }

            void repaintBars() { for (auto* b : rowComps) b->repaint(); }
            void paint (juce::Graphics& g) override
            {
                const auto& P = pal();
                g.fillAll (P.panel.withAlpha (0.96f));
                for (size_t i = 0; i < cardRects.size(); ++i) paintCard (g, cardRects[i], (int) i + 1);
                if (pages.isEmpty()) { drawText (g, "SETTINGS", 14, 12, 2, P.gold); return; }
                int x = 14;
                for (int i = 0; i < pages.size(); ++i)
                {
                    const auto t = pages[i].toUpperCase();
                    const int w = textWidth (t, 2);
                    drawText (g, t, x, 12, 2, i == shown ? P.gold : P.dim);
                    if (i == shown) { g.setColour (P.gold); g.fillRect (x, 29, w, 2); }
                    x += w + 18;
                }
            }
            // a group of rows in a card: chamfered pixel corners, a gold diamond, the numeral and the name
            void paintCard (juce::Graphics& g, const CardRect& c, int number)
            {
                const auto& P = pal();
                const float x0 = 10.0f, x1 = (float) getWidth() - 10.0f, y0 = (float) c.y0, y1 = (float) c.y1, k = 3.0f;
                juce::Path p;
                p.startNewSubPath (x0 + k, y0); p.lineTo (x1 - k, y0); p.lineTo (x1, y0 + k); p.lineTo (x1, y1 - k); p.lineTo (x1 - k, y1);
                p.lineTo (x0 + k, y1); p.lineTo (x0, y1 - k); p.lineTo (x0, y0 + k); p.closeSubPath();
                g.setGradientFill (juce::ColourGradient (P.panel.brighter (0.12f), 0.0f, y0, P.panel.darker (0.25f), 0.0f, y1, false));
                g.fillPath (p);
                g.setColour (P.edge);
                g.strokePath (p, juce::PathStrokeType (1.0f));
                const int hx = (int) x0 + 10, hy = c.y0 + 7;
                g.setColour (P.gold);
                g.fillRect (hx + 2, hy, 2, 6); g.fillRect (hx, hy + 2, 6, 2);   // the pip: a small plus-shaped diamond
                const auto num = sk::ui::romanNumeral (number);
                drawText (g, num, hx + 12, hy - 1, 2, P.gold);
                drawText (g, c.name.toUpperCase(), hx + 12 + textWidth (num, 2) + 8, hy - 1, 2, P.ink);
                g.setColour (P.gold.withAlpha (0.35f));
                g.fillRect ((int) x0 + 8, c.y0 + 21, (int) (x1 - x0) - 16, 1);
            }
            void mouseDown (const juce::MouseEvent& e) override
            {
                if (pages.isEmpty() || e.y > 32) return;
                int x = 14;
                for (int i = 0; i < pages.size(); ++i)
                {
                    const int w = textWidth (pages[i].toUpperCase(), 2);
                    if (e.x >= x - 6 && e.x < x + w + 6) { shown = i; resized(); repaint(); return; }
                    x += w + 18;
                }
            }
            void resized() override
            {
                close.setBounds (getWidth() - 34, 8, 26, 26);
                cardRects.clear();
                const bool paged = ! pages.isEmpty();
                int y = 40;
                for (size_t i = 0; i < rowComps.size(); ++i)
                {
                    const bool on = ! paged || rowPage[i] == shown;
                    rowComps[i]->setVisible (on);
                    if (! on) continue;
                    // a group starts at its first row; a page (or the drawer) with no groups is one card
                    const Group* start = nullptr;
                    for (auto& gr : groups) if (gr.firstRow == i) start = &gr;
                    if (cardRects.empty() || start != nullptr)
                    {
                        if (! cardRects.empty()) { cardRects.back().y1 = y + 2; y += 8; }
                        cardRects.push_back ({ start != nullptr ? start->name : (paged ? pages[shown] : juce::String ("SETTINGS")), y, y });
                        y += 26;
                    }
                    rowComps[i]->setBounds (22, y, getWidth() - 44, 22);
                    y += 25;
                }
                if (! cardRects.empty()) cardRects.back().y1 = y + 2;
                if (! paged)
                {
                    int x = getWidth() - 34 - 8;
                    for (auto& b : buttons) { x -= 110; b->setBounds (x, 6, 104, 28); x -= 6; }
                    return;
                }
                int x = 14;
                for (size_t i = 0; i < buttons.size(); ++i)
                {
                    const bool on = buttonPage[i] == shown;
                    buttons[i]->setVisible (on);
                    if (on) { buttons[i]->setBounds (x, y + 8, 130, 28); x += 136; }
                }
            }
            IconButton close { "Close", 'X' };
            std::vector<std::unique_ptr<Bar>> items;
            std::vector<juce::Component*> rowComps;
            std::vector<int> rowPage, buttonPage;
            std::vector<std::unique_ptr<BigButton>> buttons;
            juce::StringArray pages;
            int shown = 0;
        };

        struct About : public juce::Component
        {
            void paint (juce::Graphics& g) override
            {
                const auto& P = pal();
                g.fillAll (P.panel.withAlpha (0.96f));
                drawText (g, "ABOUT THIS CANTRIP", 14, 12, 2, P.gold);
                g.setColour (P.ink);
                g.setFont (grimoire::body (15.0f));
                g.drawFittedText (text, getLocalBounds().reduced (14).withTrimmedTop (26), juce::Justification::topLeft, 12);
            }
            void mouseDown (const juce::MouseEvent&) override { setVisible (false); }
            juce::String text;
        };

        Spec spec;
        LookAndFeel lnf;
        PresetChip presets;
        brand::Hook brandHook { *this };
        IconButton gearButton { "Settings", '*' }, helpButton { "Help", '?' };
        juce::TextButton licenseButton { "ENTER KEY" };   // shown only while the plugin is unlicensed
        // 1.x: the tip is a window of its own (no parent): as a child of the scaled editor it was painted under or over its neighbours and left blocks (Reaver, Vessel, Slumber)
        struct SoftTip : sk::help::StyledTipWindow { using sk::help::StyledTipWindow::StyledTipWindow; };   // always on (no "?" gate), the kit's tip card
        SoftTip tips;
        Scene* scene = nullptr;
        std::vector<std::unique_ptr<Bar>> bars;
        std::vector<juce::Component*> rows;
        juce::Component* underComp = nullptr;
        BigButton big { "" };
        std::unique_ptr<Bar> under;
        Drawer drawer;
        About about;
    };

    //==========================================================================
    // The window: scales in half steps (1x, 1.5x, 2x...) so the pixel art stays crisp.
    class Window : public juce::AudioProcessorEditor
    {
    public:
        Window (SkProcessorBase& p, std::unique_ptr<juce::Component> c)
            : juce::AudioProcessorEditor (&p), proc (p), content (std::move (c))
        {
            const float sc = snap (p.uiScale < 0.99f ? 1.0f : p.uiScale);
            content->setBounds (0, 0, Editor::kW, Editor::kH);
            addAndMakeVisible (*content);
            setResizable (true, false);
            setConstrainer (&cons);
            cons.setSizeLimits (Editor::kW, Editor::kH, Editor::kW * 3, Editor::kH * 3);
            cons.setFixedAspectRatio ((double) Editor::kW / (double) Editor::kH);
            setSize (juce::roundToInt (Editor::kW * sc), juce::roundToInt (Editor::kH * sc));
            ready = true;
        }
        void parentHierarchyChanged() override { sk::useSoftwareRenderer (*this); }

        void resized() override
        {
            sk::useSoftwareRenderer (*this);   // see SkRenderer.h
            const float sc = (float) getWidth() / (float) Editor::kW;
            content->setTransform (juce::AffineTransform::scale (sc));
            if (ready) proc.uiScale = sc;
        }

    private:
        static float snap (float s) { return juce::jlimit (1.0f, 3.0f, std::round (s * 2.0f) / 2.0f); }
        struct Snapper : public juce::ComponentBoundsConstrainer
        {
            void checkBounds (juce::Rectangle<int>& b, const juce::Rectangle<int>& prev, const juce::Rectangle<int>& limits,
                              bool top, bool left, bool bottom, bool right) override
            {
                juce::ComponentBoundsConstrainer::checkBounds (b, prev, limits, top, left, bottom, right);
                const float sc = snap ((float) b.getWidth() / (float) Editor::kW);
                b.setSize (juce::roundToInt (Editor::kW * sc), juce::roundToInt (Editor::kH * sc));
            }
        };
        SkProcessorBase& proc;
        std::unique_ptr<juce::Component> content;
        Snapper cons;
        bool ready = false;
    };

    template <class E, class P>
    juce::AudioProcessorEditor* makeEditor (P& p) { return new Window (p, std::make_unique<E> (p)); }
}
