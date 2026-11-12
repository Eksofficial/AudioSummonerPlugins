// Conjure's editor: ten pages in the Grimoire look (soot and bone, ember accents, sigil knobs).
//   Summon   the sound at a glance: trigger, macros, master, last hit, keyboard, Rune codes and spell names
//   Layers   the four layers, one at a time (generator, envelopes, pitch, filter, depth, four FX), and your Feed sample
//   Vary     variation, takes, gate, loop, live control, choke, auto-repeat, audio trigger
//   Evolve   eight mutations of the sound; click one to hear it
//   Chain    up to five sounds that follow the main one (one chain, or one per kit key)
//   RTPC     the eight lanes and where they go
//   Mod      the two LFOs and eight mods (source -> parameter)
//   Switch   two switches, four states each, eight overrides per state
//   Rack     your own Summoner FX (3 slots)
//   Render   batch, ladder, loop and switch renders to WAV files (stereo, mono, 5.1, 7.1)
// A fixed-ratio window that scales (everything is laid out in 1040 x 700 and scaled).

#include "ConjureProcessor.h"
#include <juce_audio_formats/juce_audio_formats.h>   // loading a file for the Feed generator
#include "Grimoire.h"
#include "SkSigilUI.h"
#include "ConjureRune.h"
#include "ConjureEvolve.h"
#include "ConjureRender.h"
#include "ConjureRtpc.h"
#include "ConjureHum.h"
#include <thread>

using namespace conjure;
namespace gc = grimoire::col;

namespace
{
    constexpr int kW = 1040, kH = 700;
    enum Page { pgSummon = 0, pgLayers, pgVary, pgEvolve, pgChain, pgRtpc, pgMod, pgSwitch, pgRack, pgRender, kPages };
    const char* const kPageNames[kPages] = { "Summon", "Layers", "Vary", "Evolve", "Chain", "RTPC", "Mod", "Switch", "Rack", "Render" };

    //==========================================================================
    // The look of the new Summon page: a dark, layered window with a gilt frame, a seal in the middle,
    // pills instead of outlined boxes, bookmark tabs. Shared by every page.
    namespace skin
    {
        // text boxes as rounded dark wells with a gold hairline
        struct TextLnF : public juce::LookAndFeel_V4
        {
            void fillTextEditorBackground (juce::Graphics& g, int w, int h, juce::TextEditor&) override
            {
                g.setColour (juce::Colour (0xcc0a0605));
                g.fillRoundedRectangle (0.0f, 0.0f, (float) w, (float) h, h < 40 ? (float) h * 0.5f : 6.0f);
            }
            void drawTextEditorOutline (juce::Graphics& g, int w, int h, juce::TextEditor& te) override
            {
                g.setColour (gc::bone.withAlpha (te.hasKeyboardFocus (true) ? 0.9f : 0.4f));
                g.drawRoundedRectangle (0.5f, 0.5f, (float) w - 1.0f, (float) h - 1.0f, h < 40 ? (float) h * 0.5f : 6.0f, 1.0f);
            }
        };

        inline juce::Colour accent = gc::ember;      // follows the Magic macro: gold (negative) <- ember -> violet (positive)
        inline void setAccent (float magic)
        {
            accent = magic >= 0.0f ? gc::ember.interpolatedWith (juce::Colour (0xffa078ff), magic * 0.7f)
                                   : gc::ember.interpolatedWith (juce::Colour (0xffd9a84a), -magic * 0.8f);
        }
        inline juce::Font cap (float h, float kern = 0.1f) { return grimoire::display (h).withExtraKerningFactor (kern); }
        inline void diamond (juce::Graphics& g, float x, float y, float r)
        {
            juce::Path p; p.addQuadrilateral (x, y - r, x + r, y, x, y + r, x - r, y); g.fillPath (p);
        }
        // a card behind a section: a dark rounded panel with a hairline, drawn before the section's heading (the Book look)
        inline void card (juce::Graphics& g, float x, float y, float w, float h)
        {
            const juce::Rectangle<float> r (x, y, w, h);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0x8c281812), 0.0f, y, juce::Colour (0x8c140b09), 0.0f, y + h, false));
            g.fillRoundedRectangle (r, 2.0f);   // radius-sharp (docs/design-system)
            g.setColour (gc::bone.withAlpha (0.16f));
            g.drawRoundedRectangle (r.reduced (0.5f), 2.0f, 1.0f);
        }
        // a section heading: diamond, small caps, and a rule that fades out (y is the top)
        inline void heading (juce::Graphics& g, const juce::String& text, float x, float y, float w, juce::Colour c = gc::ember)
        {
            g.setColour (c == gc::ember ? accent : c);
            diamond (g, x + 4.0f, y + 8.0f, 3.6f);
            const auto f = cap (12.5f, 0.13f);
            g.setColour (gc::fg.withAlpha (0.92f));
            g.setFont (f);
            const auto t = text.toUpperCase();
            g.drawText (t, juce::Rectangle<float> (x + 15.0f, y, w, 16.0f), juce::Justification::centredLeft, false);
            const float lx = x + 15.0f + juce::GlyphArrangement::getStringWidth (f, t) + 10.0f;
            if (x + w > lx)
            {
                g.setGradientFill (juce::ColourGradient (gc::bone.withAlpha (0.45f), lx, y, gc::bone.withAlpha (0.0f), x + w, y, false));
                g.fillRect (lx, y + 8.0f, x + w - lx, 1.0f);
            }
        }
        inline void backdrop (juce::Graphics& g, juce::Rectangle<float> r)
        {
            const juce::Point<float> c (520.0f, 320.0f);
            juce::ColourGradient gr (juce::Colour (0xff2a1612), c, juce::Colour (0xff070303), c.translated (640.0f, 0.0f), true);
            gr.addColour (0.55, juce::Colour (0xff150b09));
            g.setGradientFill (gr);
            g.fillRect (r);
            static const juce::Image grain = []
            {
                juce::Image im (juce::Image::ARGB, 128, 128, true);
                juce::Random rnd (7);
                for (int y = 0; y < 128; ++y) for (int x = 0; x < 128; ++x) im.setPixelAt (x, y, juce::Colour::fromRGBA (255, 255, 255, (juce::uint8) (rnd.nextInt (13))));
                return im;
            }();
            g.setTiledImageFill (grain, 0, 0, 1.0f);
            g.fillRect (r);
            // the gilt frame
            const auto f = r.reduced (8.5f);
            g.setColour (gc::bone.withAlpha (0.28f));
            g.drawRect (f, 1.0f);
            g.setColour (gc::bone.withAlpha (0.85f));
            const float L = 22.0f;
            for (int k = 0; k < 4; ++k)
            {
                const float x = k % 2 ? f.getRight() : f.getX(), y = k / 2 ? f.getBottom() : f.getY();
                const float sx = k % 2 ? -1.0f : 1.0f, sy = k / 2 ? -1.0f : 1.0f;
                juce::Path p; p.startNewSubPath (x, y + sy * L); p.lineTo (x, y); p.lineTo (x + sx * L, y);
                g.strokePath (p, juce::PathStrokeType (1.6f));
                g.fillRect (x + sx * 5.0f - 1.5f, y + sy * 5.0f - 1.5f, 3.0f, 3.0f);   // the family's corner dot
            }
            // a hairline under the tabs
            g.setGradientFill (juce::ColourGradient (gc::bone.withAlpha (0.5f), 28.0f, 0.0f, gc::bone.withAlpha (0.5f), r.getRight() - 28.0f, 0.0f, false));
            g.fillRect (juce::Rectangle<float> (28.0f, 108.0f, r.getWidth() - 56.0f, 1.0f));
        }
    }

    //==========================================================================
    // The ten events as cards with a small glyph each. Click one to load its first preset.
    class EventCards : public juce::Component
    {
    public:
        std::function<int()> current;
        std::function<void (int)> pick;

        void paint (juce::Graphics& g) override
        {
            static const char* const names[10] = { "Hit", "Pickup", "Cast", "Creature", "UI", "Door", "Explosion", "Whoosh", "Power-up", "Fail" };
            const float cw = ((float) getWidth() - 8.0f) / 2.0f, ch = 48.0f;
            const int cur = current ? current() : -1;
            for (int i = 0; i < 10; ++i)
            {
                const juce::Rectangle<float> r ((float) (i % 2) * (cw + 8.0f), (float) (i / 2) * (ch + 6.0f), cw, ch);
                const bool sel = i == cur, hov = i == hover;
                const auto acc = skin::accent;
                g.setGradientFill (juce::ColourGradient (sel ? acc.withAlpha (0.32f) : juce::Colour (0xc0281812), 0.0f, r.getY(),
                                                         sel ? acc.withAlpha (0.12f) : juce::Colour (0xc0160d0a), 0.0f, r.getBottom(), false));
                g.fillRoundedRectangle (r, 6.0f);
                if (sel) { g.setColour (acc.withAlpha (0.28f)); g.drawRoundedRectangle (r.expanded (1.5f), 7.0f, 3.0f); }
                g.setColour (sel ? acc : gc::bone.withAlpha (hov ? 0.6f : 0.25f));
                g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, sel ? 1.4f : 1.0f);
                glyph (g, i, r.getCentreX(), r.getY() + 17.0f, sel ? gc::fg : gc::bone.withAlpha (hov ? 1.0f : 0.8f));
                g.setColour (gc::fg.withAlpha (sel ? 1.0f : 0.72f));
                g.setFont (skin::cap (12.0f, 0.05f));
                g.drawText (juce::String (names[i]).toUpperCase(), r.withTrimmedTop (r.getHeight() - 17.0f), juce::Justification::centred, false);
            }
        }
        void mouseMove (const juce::MouseEvent& e) override { const int i = indexAt (e.position); if (i != hover) { hover = i; repaint(); } }
        void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
        void mouseDown (const juce::MouseEvent& e) override { const int i = indexAt (e.position); if (i >= 0 && pick) pick (i); }

    private:
        int hover = -1;
        int indexAt (juce::Point<float> p) const
        {
            const float cw = ((float) getWidth() - 8.0f) / 2.0f, ch = 48.0f;
            for (int i = 0; i < 10; ++i)
                if (juce::Rectangle<float> ((float) (i % 2) * (cw + 8.0f), (float) (i / 2) * (ch + 6.0f), cw, ch).contains (p)) return i;
            return -1;
        }
        static void glyph (juce::Graphics& g, int i, float x, float y, juce::Colour c)
        {
            juce::Path p;
            auto star = [&] (int pts, float r1, float r2) { for (int k = 0; k < pts; ++k) { const float a = (float) k / (float) pts * juce::MathConstants<float>::twoPi, r = k % 2 ? r2 : r1;
                                                                 if (k == 0) p.startNewSubPath (x + std::cos (a) * r, y + std::sin (a) * r); else p.lineTo (x + std::cos (a) * r, y + std::sin (a) * r); } p.closeSubPath(); };
            switch (i)
            {
                case 0: star (8, 11.0f, 5.0f); break;
                case 1: p.addEllipse (x - 9.0f, y - 9.0f, 18.0f, 18.0f); p.addEllipse (x - 4.5f, y - 4.5f, 9.0f, 9.0f); break;
                case 2: for (int k = 0; k < 4; ++k) { const float a = (float) k / 4.0f * juce::MathConstants<float>::twoPi; p.startNewSubPath (x, y); p.lineTo (x + std::cos (a) * 11.0f, y + std::sin (a) * 11.0f); }
                        p.addEllipse (x - 4.0f, y - 4.0f, 8.0f, 8.0f); break;
                case 3: for (int k = -1; k <= 1; ++k) { p.startNewSubPath (x + (float) k * 6.0f - 3.0f, y - 10.0f); p.quadraticTo (x + (float) k * 6.0f + 4.0f, y, x + (float) k * 6.0f - 1.0f, y + 10.0f); } break;
                case 4: p.addRectangle (x - 9.0f, y - 7.0f, 18.0f, 14.0f); p.addTriangle (x - 3.0f, y - 1.0f, x + 3.0f, y + 5.0f, x + 4.0f, y - 3.0f); break;
                case 5: p.startNewSubPath (x - 7.0f, y + 10.0f); p.lineTo (x - 7.0f, y - 4.0f); p.addCentredArc (x, y - 4.0f, 7.0f, 7.0f, 0.0f, -juce::MathConstants<float>::halfPi * 2.0f, 0.0f);
                        p.lineTo (x + 7.0f, y + 10.0f); p.closeSubPath(); break;
                case 6: star (14, 11.0f, 4.0f); break;
                case 7: for (int k = -1; k <= 1; ++k) { p.startNewSubPath (x - 11.0f, y + (float) k * 5.0f); p.cubicTo (x - 3.0f, y + (float) k * 5.0f - 6.0f, x + 3.0f, y + (float) k * 5.0f + 6.0f, x + 11.0f, y + (float) k * 5.0f); } break;
                case 8: p.startNewSubPath (x, y + 10.0f); p.lineTo (x, y - 9.0f); p.startNewSubPath (x - 7.0f, y - 2.0f); p.lineTo (x, y - 10.0f); p.lineTo (x + 7.0f, y - 2.0f); break;
                default: p.startNewSubPath (x - 8.0f, y - 8.0f); p.lineTo (x + 8.0f, y + 8.0f); p.startNewSubPath (x + 8.0f, y - 8.0f); p.lineTo (x - 8.0f, y + 8.0f); break;
            }
            g.setColour (c);
            g.strokePath (p, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    };

    //==========================================================================
    // A choice parameter as a grid of small pills (Era, Mode).
    class Chips : public juce::Component
    {
    public:
        juce::StringArray names;
        int cols = 3;
        juce::String help;
        std::function<int()> current;
        std::function<void (int)> pick;
        std::function<void (const juce::String&)> onHelp;

        void paint (juce::Graphics& g) override
        {
            const int cur = current ? current() : -1;
            for (int i = 0; i < names.size(); ++i)
            {
                const auto r = cell (i);
                const bool sel = i == cur, hov = i == hover;
                const auto acc = skin::accent;
                g.setColour (sel ? acc.withAlpha (0.32f) : juce::Colour (0xc0160d0a));
                g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
                g.setColour (sel ? acc : gc::bone.withAlpha (hov ? 0.6f : 0.25f));
                g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() * 0.5f, 1.0f);
                g.setColour (gc::fg.withAlpha (sel ? 1.0f : 0.72f));
                g.setFont (skin::cap (names[i].length() > 6 ? 10.5f : 12.0f, 0.03f));
                g.drawText (names[i], r, juce::Justification::centred, false);
            }
        }
        void mouseMove (const juce::MouseEvent& e) override { const int i = indexAt (e.position); if (i != hover) { hover = i; repaint(); if (onHelp) onHelp (i >= 0 ? help : juce::String()); } }
        void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); if (onHelp) onHelp ({}); }
        void mouseDown (const juce::MouseEvent& e) override { const int i = indexAt (e.position); if (i >= 0 && pick) pick (i); }

    private:
        int hover = -1;
        juce::Rectangle<float> cell (int i) const
        {
            const int rows = (names.size() + cols - 1) / cols;
            const float w = ((float) getWidth() - 4.0f * (float) (cols - 1)) / (float) cols, h = 28.0f;
            const float gapY = rows > 1 ? ((float) getHeight() - h * (float) rows) / (float) (rows - 1) : 0.0f;
            return { (float) (i % cols) * (w + 4.0f), (float) (i / cols) * (h + gapY), w, h };
        }
        int indexAt (juce::Point<float> p) const { for (int i = 0; i < names.size(); ++i) if (cell (i).contains (p)) return i; return -1; }
    };

    //==========================================================================
    // A line of small italic text that repaints only when it changes.
    class Readout : public juce::Component
    {
    public:
        juce::String text;
        void set (const juce::String& t) { if (t != text) { text = t; repaint(); } }
        void paint (juce::Graphics& g) override
        {
            g.setColour (gc::muted);
            g.setFont (grimoire::italic (13.0f));
            g.drawText (text, getLocalBounds().toFloat(), juce::Justification::centredLeft, false);
        }
    };

    //==========================================================================
    // What to do on a page that has nothing on it yet (no routes, no mods).
    class Hint : public juce::Component
    {
    public:
        juce::String text;
        Hint() { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override
        {
            const auto r = getLocalBounds().toFloat();
            g.setColour (gc::bone.withAlpha (0.35f));
            skin::diamond (g, r.getCentreX(), r.getCentreY() - 22.0f, 4.0f);
            g.setColour (gc::bone.withAlpha (0.15f));
            g.fillRect (r.getCentreX() - 90.0f, r.getCentreY() - 22.5f, 70.0f, 1.0f);
            g.fillRect (r.getCentreX() + 20.0f, r.getCentreY() - 22.5f, 70.0f, 1.0f);
            g.setColour (gc::muted);
            g.setFont (grimoire::italic (16.0f));
            g.drawFittedText (text, getLocalBounds().withTrimmedTop ((int) r.getCentreY() - 8), juce::Justification::centredTop, 3, 0.9f);
        }
    };

    //==========================================================================
    // The seal: the SUMMON button at the centre of a ring that draws each hit as it sweeps round,
    // with the six macros standing at its sides (they are separate knobs; this draws the lines to them).
    class Seal : public juce::Component, private juce::Timer
    {
    public:
        static constexpr int ox = 230, oy = 112, sw = 580, sh = 424;     // where it sits in the window
        static constexpr float cx = 520.0f - (float) ox, cy = 320.0f - (float) oy;
        std::function<float (int)> macro;                               // -1..1 (Weight, Sparkle, Grit, Size, Decay, Magic)
        std::function<void()> onDown, onUp;
        const Dsp::View* view = nullptr;
        const bool* haveView = nullptr;
        bool loopOn = false;

        Seal() { startTimerHz (30); }
        ~Seal() override { stopTimer(); }

        bool hitTest (int x, int y) override { return std::hypot ((float) x - cx, (float) y - cy) <= 64.0f; }
        void mouseEnter (const juce::MouseEvent&) override { hover = true; }
        void mouseExit (const juce::MouseEvent&) override { hover = false; }
        void mouseDown (const juce::MouseEvent&) override { down = true; press = 1.0f; if (onDown) onDown(); }
        void mouseUp (const juce::MouseEvent&) override { down = false; if (onUp) onUp(); }

        static juce::Point<float> nodePos (int i)
        {
            static const juce::Point<float> p[6] = { { 292.0f, 186.0f }, { 262.0f, 320.0f }, { 292.0f, 454.0f }, { 748.0f, 186.0f }, { 778.0f, 320.0f }, { 748.0f, 454.0f } };
            return p[i];
        }

        void paint (juce::Graphics& g) override
        {
            const auto acc = skin::accent;
            const float w = m (0), spark = m (1), grit = m (2), size = m (3), dec = m (4);
            const bool anim = sk::motion::on();
            const juce::Point<float> c (cx, cy);
            const float R = 118.0f + w * 10.0f;
            const float life = loopOn ? 1.0f : (hitting ? std::exp (-age / (0.7f + (dec + 1.0f) * 1.3f)) : 0.0f);
            juce::ignoreUnused (spark);

            // glow behind everything
            {
                const float rad = 300.0f + size * 70.0f;
                g.setGradientFill (juce::ColourGradient (acc.withAlpha (0.10f + 0.26f * life), c, acc.withAlpha (0.0f), c.translated (rad, 0.0f), true));
                g.fillEllipse (c.x - rad, c.y - rad, rad * 2.0f, rad * 2.0f);
            }

            // the lines to the macros, with a small light travelling along each
            for (int i = 0; i < 6; ++i)
            {
                const auto n = nodePos (i) - juce::Point<float> ((float) ox, (float) oy);
                const float side = n.x < cx ? -1.0f : 1.0f;
                const juce::Point<float> a (n.x - side * 27.0f, n.y), b (cx + side * 136.0f, cy + (n.y - cy) * 0.55f);
                const juce::Point<float> mid ((a.x + b.x) * 0.5f, a.y + (cy - a.y) * 0.15f);
                juce::Path p; p.startNewSubPath (a); p.quadraticTo (mid, b);
                g.setColour (acc.withAlpha (0.16f + 0.3f * life));
                g.strokePath (p, juce::PathStrokeType (1.0f));
                const float t = anim ? std::fmod (time * 0.18f + (float) i * 0.17f, 1.0f) : 0.5f;
                const juce::Point<float> q ((1 - t) * (1 - t) * a.x + 2 * (1 - t) * t * mid.x + t * t * b.x, (1 - t) * (1 - t) * a.y + 2 * (1 - t) * t * mid.y + t * t * b.y);
                g.setColour (acc.withAlpha (0.55f));
                g.fillEllipse (q.x - 1.8f, q.y - 1.8f, 3.6f, 3.6f);
            }

            // rings: ticks, a dashed ring turning the other way, the seal's edge, a pentagram
            const float rot = anim ? time * 0.05f * (1.0f + juce::jmax (0.0f, m (5)) * 1.5f) : 0.0f, Rt = R + 26.0f + size * 8.0f;
            for (int i = 0; i < 96; ++i)
            {
                const float a = (float) i / 96.0f * juce::MathConstants<float>::twoPi + rot;
                const bool lng = i % 8 == 0, mid = i % 4 == 0;
                const float r2 = Rt + (lng ? 11.0f : mid ? 7.0f : 4.0f);
                g.setColour (gc::bone.withAlpha (lng ? 0.85f : mid ? 0.45f : 0.28f));
                g.drawLine (c.x + std::cos (a) * Rt, c.y + std::sin (a) * Rt, c.x + std::cos (a) * r2, c.y + std::sin (a) * r2, lng ? 1.4f : 1.0f);
            }
            {
                juce::Path ring, dashed;
                ring.addEllipse (c.x - (R + 12.0f), c.y - (R + 12.0f), (R + 12.0f) * 2.0f, (R + 12.0f) * 2.0f);
                ring.applyTransform (juce::AffineTransform::rotation (-rot * 1.6f, c.x, c.y));
                const float dashes[] = { 2.0f, 9.0f };
                juce::PathStrokeType (1.2f).createDashedStroke (dashed, ring, dashes, 2);
                g.setColour (acc.withAlpha (0.55f));
                g.fillPath (dashed);
                g.setColour (gc::bone.withAlpha (0.7f));
                g.drawEllipse (c.x - (R + 3.0f), c.y - (R + 3.0f), (R + 3.0f) * 2.0f, (R + 3.0f) * 2.0f, 1.3f);
                juce::Path pent;
                for (int i = 0; i <= 5; ++i)
                {
                    const float a = (float) ((i * 2) % 5) / 5.0f * juce::MathConstants<float>::twoPi - juce::MathConstants<float>::halfPi - (anim ? time * 0.03f : 0.0f), r = R - 12.0f;
                    if (i == 0) pent.startNewSubPath (c.x + std::cos (a) * r, c.y + std::sin (a) * r); else pent.lineTo (c.x + std::cos (a) * r, c.y + std::sin (a) * r);
                }
                g.setColour (gc::bone.withAlpha (0.22f + 0.3f * life));
                g.strokePath (pent, juce::PathStrokeType (1.0f));
                g.drawEllipse (c.x - (R - 12.0f), c.y - (R - 12.0f), (R - 12.0f) * 2.0f, (R - 12.0f) * 2.0f, 1.0f);
            }

            // the last hit, round the ring: time runs clockwise from the top
            {
                constexpr int N = 240;
                float peak = 0.0f;
                int used = 8;     // the ring spans the sound itself: up to its last audible bin
                const bool have = haveView != nullptr && *haveView && view != nullptr;
                if (have)
                {
                    for (int i = 0; i < kWaveBins; ++i) peak = juce::jmax (peak, std::sqrt (view->wave[i]));
                    for (int i = kWaveBins - 1; i >= 0; --i) if (std::sqrt (view->wave[i]) > peak * 0.04f) { used = juce::jmax (8, i + 2); break; }
                    used = juce::jmin (used, kWaveBins);
                }
                const bool real = have && peak > 0.003f;
                const float shown = real ? juce::jmax (life, 0.25f) : 0.0f;
                const float prog = hitting && anim ? juce::jlimit (0.0f, 1.0f, age / 0.45f) : 1.0f;
                const float scale = 52.0f * (1.0f + w * 0.5f) * (1.0f + size * 0.25f);
                const float idle = anim ? 0.5f + 0.5f * std::sin (time * 1.3f) : 0.5f;
                juce::Path outer, inner;
                for (int i = 0; i <= N; ++i)
                {
                    const int k = i % N;
                    const float x = (float) i / (float) N, a = -juce::MathConstants<float>::halfPi + x * juce::MathConstants<float>::twoPi;
                    float amp;
                    if (real)
                    {
                        const float fp = x * (float) (used - 1);
                        const int i0 = juce::jlimit (0, used - 1, (int) fp), i1 = juce::jmin (used - 1, i0 + 1);
                        const float v = juce::jmap (fp - (float) i0, std::sqrt (view->wave[i0]), std::sqrt (view->wave[i1])) / peak;
                        amp = x <= prog ? v * (0.86f + 0.14f * std::sin ((float) k * 0.9f + 1.7f)) * shown : 0.0f;
                    }
                    else amp = (0.05f + 0.04f * std::sin (x * 40.0f + (anim ? time * 1.5f : 0.0f))) * (0.6f + idle * 0.4f);
                    float j = 0.0f;
                    if (real && grit > 0.0f) { float s = std::sin ((float) k * 12.9898f + (anim ? time * 9.0f : 0.0f)) * 43758.5453f; s -= std::floor (s); j = (s - 0.5f) * grit * 9.0f * amp; }
                    const float ro = R + 3.0f + amp * scale + j, ri = R - 6.0f - amp * 20.0f * (1.0f + w * 0.4f);
                    const juce::Point<float> po (c.x + std::cos (a) * ro, c.y + std::sin (a) * ro), pi (c.x + std::cos (a) * ri, c.y + std::sin (a) * ri);
                    if (i == 0) { outer.startNewSubPath (po); inner.startNewSubPath (pi); } else { outer.lineTo (po); inner.lineTo (pi); }
                }
                outer.closeSubPath();
                juce::ColourGradient gr (acc.withAlpha (0.0f), c, acc.withAlpha (0.0f), c.translated (R + scale, 0.0f), true);
                gr.addColour ((double) (R / (R + scale)), acc.withAlpha (0.55f * juce::jmax (shown, 0.25f)));
                gr.addColour (1.0, gc::emberHi.withAlpha (0.05f));
                g.setGradientFill (gr);
                g.fillPath (outer);
                g.setColour (acc.withAlpha (0.18f + 0.2f * life));
                g.strokePath (outer, juce::PathStrokeType (5.0f));                     // a soft glow under the line
                g.setColour (acc.interpolatedWith (gc::fg, 0.35f).withAlpha (real ? 0.95f : 0.5f));
                g.strokePath (outer, juce::PathStrokeType (1.5f));
                g.setColour (acc.withAlpha (0.45f));
                g.strokePath (inner, juce::PathStrokeType (1.0f));
            }

            // embers
            for (const auto& p : parts)
            {
                const float k = 1.0f - p.life / p.max, al = (p.burst ? 0.9f : 0.5f) * k * (0.6f + 0.4f * std::sin (p.life * 9.0f + p.x));
                if (al <= 0.01f) continue;
                const float rr = p.size * (0.6f + k * 0.6f);
                g.setColour ((p.burst ? acc.interpolatedWith (gc::fg, 0.3f) : acc).withAlpha (al * 0.2f));
                g.fillEllipse (p.x - rr * 3.2f, p.y - rr * 3.2f, rr * 6.4f, rr * 6.4f);
                g.setColour ((p.burst ? acc.interpolatedWith (gc::fg, 0.3f) : acc).withAlpha (al));
                g.fillEllipse (p.x - rr, p.y - rr, rr * 2.0f, rr * 2.0f);
            }

            // the button
            const float br = anim ? std::sin (time * 1.8f) * 0.5f + 0.5f : 0.0f;
            const float sr = (58.0f + (hover ? 2.0f : 0.0f) + br * 1.5f) * (1.0f - 0.05f * press);
            for (int k = 4; k >= 1; --k)
            {
                g.setColour (acc.withAlpha (0.07f * (float) (5 - k) * (0.8f + 0.3f * br + 0.8f * press + 0.6f * life)));
                g.fillEllipse (c.x - sr - 3.0f - (float) k * 5.0f, c.y - sr - 3.0f - (float) k * 5.0f, (sr + 3.0f + (float) k * 5.0f) * 2.0f, (sr + 3.0f + (float) k * 5.0f) * 2.0f);
            }
            juce::ColourGradient bg (gc::emberHi.interpolatedWith (gc::fg, 0.25f * press), c.x - 14.0f, c.y - 18.0f, acc.interpolatedWith (juce::Colour (0xff140806), 0.6f), c.x + sr * 0.9f, c.y + sr * 0.9f, true);
            bg.addColour (0.55, acc);
            g.setGradientFill (bg);
            g.fillEllipse (c.x - sr, c.y - sr, sr * 2.0f, sr * 2.0f);
            g.setColour (gc::bone);
            g.drawEllipse (c.x - sr - 3.0f, c.y - sr - 3.0f, (sr + 3.0f) * 2.0f, (sr + 3.0f) * 2.0f, 1.8f);
            g.setColour (juce::Colour (0x59ffe1be));
            g.drawEllipse (c.x - sr + 6.0f, c.y - sr + 6.0f, (sr - 6.0f) * 2.0f, (sr - 6.0f) * 2.0f, 1.0f);
            const auto tf = skin::cap (19.0f, 0.12f);
            g.setFont (tf);
            g.setColour (juce::Colours::black.withAlpha (0.45f));
            g.drawText ("SUMMON", juce::Rectangle<float> (c.x - 70.0f, c.y - 11.0f, 140.0f, 24.0f), juce::Justification::centred, false);
            g.setColour (juce::Colour (0xfffff0dc));
            g.drawText ("SUMMON", juce::Rectangle<float> (c.x - 70.0f, c.y - 12.0f, 140.0f, 24.0f), juce::Justification::centred, false);
        }

    private:
        struct P { float x, y, vx, vy, life, max, size; bool burst; };
        std::vector<P> parts;
        juce::Random rnd { 11 };
        float time = 0.0f, age = 0.0f, press = 0.0f, idleAcc = 0.0f;
        int lastHits = -1;
        bool hitting = false, hover = false, down = false;

        float m (int i) const { return macro ? macro (i) : 0.0f; }

        void burst()
        {
            const float spark = (m (1) + 1.0f) * 0.5f, R = 118.0f + m (0) * 10.0f + 8.0f;
            const int n = (int) (16.0f + spark * 70.0f);
            for (int i = 0; i < n; ++i)
            {
                const float a = rnd.nextFloat() * juce::MathConstants<float>::twoPi, sp = (50.0f + rnd.nextFloat() * 150.0f) * (1.0f + m (3) * 0.4f);
                parts.push_back ({ cx + std::cos (a) * R, cy + std::sin (a) * R, std::cos (a) * sp, std::sin (a) * sp - 20.0f, 0.0f, 0.8f + rnd.nextFloat() * 1.6f, 0.8f + rnd.nextFloat() * 2.0f, true });
            }
            if (parts.size() > 400) parts.erase (parts.begin(), parts.begin() + (long) (parts.size() - 400));
        }

        void timerCallback() override
        {
            constexpr float dt = 1.0f / 30.0f;
            skin::setAccent (m (5));
            if (! isShowing()) return;
            const bool anim = sk::motion::on();
            time += dt; age += dt; press = juce::jmax (0.0f, press - dt * 4.0f);
            if (view != nullptr && haveView != nullptr && *haveView)
            {
                if (lastHits >= 0 && view->hits != lastHits) { hitting = true; age = 0.0f; burst(); }
                lastHits = view->hits;
            }
            const float spark = (m (1) + 1.0f) * 0.5f;
            if (anim)
            {
                idleAcc += dt * (2.0f + spark * 8.0f);
                while (idleAcc > 1.0f)
                {
                    idleAcc -= 1.0f;
                    const float a = rnd.nextFloat() * juce::MathConstants<float>::twoPi, r = 126.0f + rnd.nextFloat() * 30.0f;
                    parts.push_back ({ cx + std::cos (a) * r, cy + std::sin (a) * r * 0.9f, (rnd.nextFloat() - 0.5f) * 12.0f, -(10.0f + rnd.nextFloat() * 22.0f), 0.0f, 2.5f + rnd.nextFloat() * 2.5f, 0.8f + rnd.nextFloat() * 1.4f, false });
                }
            }
            for (auto& p : parts)
            {
                p.life += dt;
                if (p.burst) { p.vx *= std::exp (-1.8f * dt); p.vy *= std::exp (-1.8f * dt); p.vy -= 10.0f * dt; }
                p.x += p.vx * dt; p.y += p.vy * dt;
            }
            parts.erase (std::remove_if (parts.begin(), parts.end(), [] (const P& p) { return p.life >= p.max; }), parts.end());
            repaint();
        }
    };

    //==========================================================================
    // A sigil knob with a label and a value. Drag up/down (shift: fine), double-click: default, wheel: nudge.
    class Knob : public juce::Component
    {
    public:
        explicit Knob (juce::String l = {}, bool bigKnob = false) : label (std::move (l)), big (bigKnob) { setSize (big ? 110 : 90, big ? 112 : 88); }

        std::function<void (float)> onChange;
        std::function<void (const juce::String&)> onHelp;
        juce::String label, help, unit;
        int decimals = 0;
        bool signedShow = false, big = false, gem = true;
        juce::Colour accent = gc::ember;

        void setRange (float lo, float hi, float def, float step = 0.0f, float skewCentre = 0.0f)
        {
            range = juce::NormalisableRange<float> (lo, hi, step);
            if (skewCentre > lo && skewCentre < hi) range.setSkewForCentre (skewCentre);
            dflt = def;
            value = juce::jlimit (lo, hi, value);
        }
        void setValue (float v)
        {
            v = juce::jlimit (range.start, range.end, v);
            if (v != value) { value = v; repaint(); }
        }
        float getValue() const { return value; }
        bool isDragging() const { return dragging; }

        // the macros: a dark gem in a gold bezel with a glowing arc (bipolar ones grow from the top), name and value below
        void paintGem (juce::Graphics& g)
        {
            const auto r = getLocalBounds().toFloat();
            const float rad = big ? 27.0f : 19.0f, prop = range.convertTo0to1 (value);
            const juce::Point<float> c (r.getCentreX(), r.getY() + (big ? 34.0f : 29.0f));
            const auto mo = tween.update (*this, prop, prop, hovering || dragging, dragging, 0.002f);
            const auto acc = skin::accent;
            const bool hot = hovering || dragging;
            sk::motion::drawHalo (g, c, rad + 8.0f, acc, mo.hot, mo.flash);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a2018), c.x - 6.0f, c.y - 8.0f, juce::Colour (0xff120a08), c.x + rad, c.y + rad, true));
            g.fillEllipse (c.x - (rad - 3.0f), c.y - (rad - 3.0f), (rad - 3.0f) * 2.0f, (rad - 3.0f) * 2.0f);
            g.setColour (gc::bone.withAlpha (hot ? 1.0f : 0.7f));
            g.drawEllipse (c.x - (rad - 3.0f), c.y - (rad - 3.0f), (rad - 3.0f) * 2.0f, (rad - 3.0f) * 2.0f, 1.2f);
            constexpr float span = juce::MathConstants<float>::pi * 0.78f;
            const bool bipolar = range.start < 0.0f && range.end > 0.0f;
            const float aMid = bipolar ? 0.0f : -span, aVal = bipolar ? (mo.v * 2.0f - 1.0f) * span : (mo.v * 2.0f - 1.0f) * span;
            juce::Path track, val;
            track.addCentredArc (c.x, c.y, rad + 4.0f, rad + 4.0f, 0.0f, -span, span, true);
            val.addCentredArc (c.x, c.y, rad + 4.0f, rad + 4.0f, 0.0f, juce::jmin (aMid, aVal), juce::jmax (aMid, aVal), true);
            g.setColour (juce::Colour (0xb3503024));
            g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (acc.withAlpha (hot ? 0.35f : 0.22f));
            g.strokePath (val, juce::PathStrokeType (big ? 7.0f : 6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (acc);
            g.strokePath (val, juce::PathStrokeType (big ? 3.0f : 2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (gc::fg);
            g.drawLine (c.x + std::sin (aVal) * 5.0f, c.y - std::cos (aVal) * 5.0f, c.x + std::sin (aVal) * (rad - 6.0f), c.y - std::cos (aVal) * (rad - 6.0f), big ? 2.0f : 1.8f);
            g.setColour (acc);
            g.fillEllipse (c.x - 2.2f, c.y - 2.2f, 4.4f, 4.4f);
            g.setColour (gc::fg);
            g.setFont (skin::cap (big ? 13.5f : 11.5f, 0.1f));
            g.drawFittedText (label.toUpperCase(), juce::Rectangle<int> ((int) r.getX(), (int) (c.y + rad + (big ? 11.0f : 9.0f)), (int) r.getWidth(), 15), juce::Justification::centred, 1, 0.7f);
            g.setColour (hot ? gc::emberHi : gc::muted);
            g.setFont (grimoire::body (big ? 13.0f : 12.0f));
            g.drawText (text(), juce::Rectangle<float> (r.getX(), c.y + rad + (big ? 28.0f : 24.0f), r.getWidth(), 15.0f), juce::Justification::centred, true);
        }

        void paint (juce::Graphics& g) override
        {
            if (gem) { paintGem (g); return; }
            auto r = getLocalBounds().toFloat();
            const float rad = big ? 30.0f : 19.0f;
            const juce::Point<float> c (r.getCentreX(), r.getY() + rad + 10.0f);
            const float prop = range.convertTo0to1 (value);
            const auto mo = tween.update (*this, prop, prop, hovering || dragging, dragging, 0.002f);   // glides, glows, rings (SkMotion.h)
            sk::motion::drawHalo (g, c, rad + 4.0f, accent, mo.hot, mo.flash);
            grimoire::sigilKnob (g, c, rad, mo.v, hovering || dragging, big, accent);
            g.setColour (gc::fg);
            g.setFont (grimoire::display (big ? 13.0f : 11.0f));
            g.drawText (label, juce::Rectangle<float> (r.getX(), c.y + rad + 9.0f, r.getWidth(), 14.0f), juce::Justification::centred, true);
            g.setColour (gc::muted);
            g.setFont (grimoire::body (11.0f));
            g.drawText (text(), juce::Rectangle<float> (r.getX(), c.y + rad + 22.0f, r.getWidth(), 13.0f), juce::Justification::centred, true);
        }

        void mouseEnter (const juce::MouseEvent&) override { hovering = true; if (onHelp) onHelp (help); repaint(); }
        void mouseExit (const juce::MouseEvent&) override { hovering = false; if (onHelp) onHelp ({}); repaint(); }
        void mouseDown (const juce::MouseEvent&) override { dragging = true; startProp = range.convertTo0to1 (value); }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            const float sens = e.mods.isShiftDown() ? 1200.0f : 220.0f;
            change (range.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, startProp - (float) e.getDistanceFromDragStartY() / sens)));
        }
        void mouseUp (const juce::MouseEvent&) override { dragging = false; repaint(); }
        void mouseDoubleClick (const juce::MouseEvent&) override { change (dflt); }
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
        {
            change (range.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, range.convertTo0to1 (value) + w.deltaY * 0.1f)));
        }

    private:
        void change (float v)
        {
            v = range.snapToLegalValue (juce::jlimit (range.start, range.end, v));
            if (v == value) return;
            value = v;
            if (onChange) onChange (v);
            repaint();
        }
        juce::String text() const
        {
            juce::String s = juce::String (value, decimals);
            if (signedShow && value > 0.0f) s = "+" + s;
            return s + (unit.isNotEmpty() ? " " + unit : juce::String());
        }

        juce::NormalisableRange<float> range { 0.0f, 1.0f };
        sk::motion::Tween tween;
        float value = 0.0f, dflt = 0.0f, startProp = 0.0f;
        bool hovering = false, dragging = false;
    };

    //==========================================================================
    // A horizontal bar: drag to set (continuous), click to step (switch / choice).
    class Bar : public juce::Component
    {
    public:
        std::function<void (float)> onChange;
        std::function<void (const juce::String&)> onHelp;
        juce::String label, help, unit;
        juce::StringArray choices;       // not empty: a choice (click steps through it)
        bool toggle = false;
        int decimals = 0;
        bool signedShow = false, slim = false;

        void setRange (float lo, float hi, float def, float step = 0.0f, float skewCentre = 0.0f)
        {
            range = juce::NormalisableRange<float> (lo, hi, step);
            if (skewCentre > lo && skewCentre < hi) range.setSkewForCentre (skewCentre);
            dflt = def;
            value = juce::jlimit (lo, hi, value);
        }
        void setValue (float v) { v = juce::jlimit (range.start, range.end, v); if (v != value) { value = v; repaint(); } }
        float getValue() const { return value; }

        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat();
            if (slim)      // the master strip: name and value above a thin track with a round thumb
            {
                const float prop = range.convertTo0to1 (value);
                const auto mo = tween.update (*this, prop, prop, hovering, dragging, 0.002f);
                const auto acc = skin::accent;
                g.setColour (gc::fg.withAlpha (0.82f));
                g.setFont (skin::cap (11.5f, 0.1f));
                g.drawText (label.toUpperCase(), r.withHeight (14.0f), juce::Justification::centredLeft, false);
                g.setColour (gc::muted);
                g.setFont (grimoire::body (12.0f));
                g.drawText (text(), r.withHeight (14.0f), juce::Justification::centredRight, false);
                const float ty = r.getBottom() - 9.0f, x0 = r.getX() + 5.0f, x1 = r.getRight() - 5.0f, xv = x0 + (x1 - x0) * mo.v;
                g.setColour (juce::Colour (0xb3503024));
                g.fillRoundedRectangle (x0, ty - 1.5f, x1 - x0, 3.0f, 1.5f);
                g.setColour (acc.withAlpha (0.3f));
                g.fillRoundedRectangle (x0, ty - 3.0f, xv - x0, 6.0f, 3.0f);
                g.setColour (acc);
                g.fillRoundedRectangle (x0, ty - 1.5f, xv - x0, 3.0f, 1.5f);
                sk::motion::drawHalo (g, { xv, ty }, 7.0f, acc, mo.hot, mo.flash);
                g.setColour (gc::fg);
                g.fillEllipse (xv - 5.0f, ty - 5.0f, 10.0f, 10.0f);
                g.setColour (gc::bone);
                g.drawEllipse (xv - 5.0f, ty - 5.0f, 10.0f, 10.0f, 1.2f);
                return;
            }
            const auto acc = skin::accent;
            const bool pick = choices.size() > 0 || toggle;
            const float lw = labelWidth();
            g.setColour (gc::fg.withAlpha (0.78f));
            g.setFont (skin::cap (juce::jmin (11.5f, r.getHeight() - 3.0f), 0.08f));
            g.drawFittedText (label.toUpperCase(), juce::Rectangle<int> (0, 0, (int) lw - 6, getHeight()), juce::Justification::centredLeft, 1, 0.75f);
            auto area = r.withTrimmedLeft (lw);
            if (pick)      // a choice or a switch: a pill you click
            {
                const bool lit = toggle && value > 0.5f;
                auto pr = area.reduced (0.0f, juce::jmax (1.0f, r.getHeight() * 0.1f));
                g.setGradientFill (juce::ColourGradient (lit ? acc.withAlpha (0.38f) : juce::Colour (0xc0281812), 0.0f, pr.getY(), lit ? acc.withAlpha (0.14f) : juce::Colour (0xc0160d0a), 0.0f, pr.getBottom(), false));
                g.fillRoundedRectangle (pr, pr.getHeight() * 0.5f);
                g.setColour (lit ? acc : gc::bone.withAlpha (hovering ? 0.8f : 0.4f));
                g.drawRoundedRectangle (pr.reduced (0.5f), pr.getHeight() * 0.5f, 1.0f);
                g.setColour (gc::fg);
                g.setFont (skin::cap (juce::jmin (12.0f, r.getHeight() - 4.0f), 0.05f));
                g.drawText (text(), pr.reduced (8.0f, 0.0f), juce::Justification::centred, true);
                return;
            }
            // a value: name, a thin track with a glowing fill and a round thumb, the number at the end
            const float prop = range.convertTo0to1 (value);
            const auto mo = tween.update (*this, prop, prop, hovering, dragging, 0.002f);
            const float vw = 54.0f;
            const float ty = r.getCentreY(), x0 = area.getX() + 5.0f, x1 = area.getRight() - vw - 4.0f, xv = x0 + (x1 - x0) * mo.v;
            g.setColour (juce::Colour (0xb3503024));
            g.fillRoundedRectangle (x0, ty - 1.5f, x1 - x0, 3.0f, 1.5f);
            g.setColour (acc.withAlpha (0.3f));
            g.fillRoundedRectangle (x0, ty - 3.0f, xv - x0, 6.0f, 3.0f);
            g.setColour (acc);
            g.fillRoundedRectangle (x0, ty - 1.5f, xv - x0, 3.0f, 1.5f);
            sk::motion::drawHalo (g, { xv, ty }, 7.0f, acc, mo.hot, mo.flash);
            g.setColour (gc::fg);
            g.fillEllipse (xv - 5.0f, ty - 5.0f, 10.0f, 10.0f);
            g.setColour (gc::bone);
            g.drawEllipse (xv - 5.0f, ty - 5.0f, 10.0f, 10.0f, 1.2f);
            g.setColour (hovering ? gc::emberHi : gc::muted);
            g.setFont (grimoire::body (12.0f));
            g.drawText (text(), juce::Rectangle<float> (x1 + 6.0f, r.getY(), vw + 2.0f, r.getHeight()), juce::Justification::centredRight, true);
        }

        void mouseEnter (const juce::MouseEvent&) override { hovering = true; if (onHelp) onHelp (help); repaint(); }
        void mouseExit (const juce::MouseEvent&) override { hovering = false; if (onHelp) onHelp ({}); repaint(); }
        void mouseDown (const juce::MouseEvent& e) override
        {
            if (toggle) { change (value > 0.5f ? 0.0f : 1.0f); return; }
            if (choices.size() > 0)
            {
                const int n = choices.size();
                change ((float) (((int) std::lround (value) + (e.mods.isRightButtonDown() ? n - 1 : 1)) % n));
                return;
            }
            set (e);
        }
        void mouseDrag (const juce::MouseEvent& e) override { dragging = true; if (choices.size() == 0 && ! toggle) set (e); }
        void mouseUp (const juce::MouseEvent&) override { dragging = false; repaint(); }
        void mouseDoubleClick (const juce::MouseEvent&) override { if (choices.size() == 0 && ! toggle) change (dflt); }

    private:
        // short names (A, B, Mix) take just their own width; longer ones the usual share of the bar
        float labelWidth() const
        {
            if (label.length() <= 4) return (float) juce::GlyphArrangement::getStringWidthInt (skin::cap (11.5f, 0.08f), label.toUpperCase()) + 14.0f;
            return juce::jmin (150.0f, (float) getWidth() * 0.45f);
        }
        void set (const juce::MouseEvent& e)
        {
            const float lw = slim ? 5.0f : labelWidth() + 5.0f;
            const float p = (e.position.x - lw) / juce::jmax (1.0f, (float) getWidth() - lw - (slim ? 5.0f : 58.0f));
            change (range.convertFrom0to1 (juce::jlimit (0.0f, 1.0f, p)));
        }
        void change (float v)
        {
            v = range.snapToLegalValue (juce::jlimit (range.start, range.end, v));
            if (v == value) return;
            value = v;
            if (onChange) onChange (v);
            repaint();
        }
        juce::String text() const
        {
            if (toggle) return value > 0.5f ? "On" : "Off";
            if (choices.size() > 0) return choices[juce::jlimit (0, choices.size() - 1, (int) std::lround (value))];
            juce::String s = juce::String (value, decimals);
            if (signedShow && value > 0.0f) s = "+" + s;
            return s + (unit.isNotEmpty() ? " " + unit : juce::String());
        }
        juce::NormalisableRange<float> range { 0.0f, 1.0f };
        sk::motion::Tween tween;
        float value = 0.0f, dflt = 0.0f;
        bool hovering = false, dragging = false;
    };

    //==========================================================================
    class Btn : public juce::Component
    {
    public:
        explicit Btn (juce::String t = {}, bool prim = false) : text (std::move (t)), primary (prim) {}
        std::function<void()> onClick, onDown, onUp;
        juce::String text;
        bool primary = false, on = false, flat = false;

        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat().reduced (1.0f);
            if (flat)      // a bare chevron (preset arrows)
            {
                g.setColour ((hovering ? gc::emberHi : gc::fg).withAlpha (0.85f));
                g.setFont (grimoire::body (26.0f));
                g.drawText (text, r, juce::Justification::centred, false);
                return;
            }
            const bool lit = primary || on || down;
            const float rad = juce::jmin (r.getHeight() * 0.5f, 16.0f);
            const auto acc = skin::accent;
            g.setGradientFill (juce::ColourGradient (lit ? acc.withAlpha (0.38f) : juce::Colour (0xc0281812), 0.0f, r.getY(),
                                                     lit ? acc.withAlpha (0.14f) : juce::Colour (0xc0160d0a), 0.0f, r.getBottom(), false));
            g.fillRoundedRectangle (r, rad);
            if (lit) { g.setColour (acc.withAlpha (0.25f)); g.drawRoundedRectangle (r.expanded (1.5f), rad + 1.5f, 3.0f); }
            g.setColour (lit ? acc : gc::bone.withAlpha (hovering ? 0.8f : 0.45f));
            g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);
            g.setColour (gc::fg.withAlpha (lit || hovering ? 1.0f : 0.88f));
            g.setFont (skin::cap (juce::jmin (13.0f, r.getHeight() - 8.0f), 0.1f));
            g.drawText (text.toUpperCase(), r.reduced (4.0f, 0.0f), juce::Justification::centred, true);
        }
        void mouseEnter (const juce::MouseEvent&) override { hovering = true; repaint(); }
        void mouseExit (const juce::MouseEvent&) override { hovering = false; repaint(); }
        void mouseDown (const juce::MouseEvent&) override { down = true; repaint(); if (onDown) onDown(); }
        void mouseUp (const juce::MouseEvent& e) override
        {
            const bool was = down;
            down = false; repaint();
            if (onUp) onUp();
            if (was && onClick && getLocalBounds().contains (e.getPosition())) onClick();
        }

    private:
        bool hovering = false, down = false;
    };

    // A page tab: small caps, and a glowing underline with a diamond when it is the open page.
    class Tab : public Btn
    {
    public:
        explicit Tab (juce::String t) : Btn (std::move (t)) {}
        static int widthFor (const juce::String& t) { return juce::GlyphArrangement::getStringWidthInt (skin::cap (15.0f, 0.08f), t.toUpperCase()) + 34; }
        void paint (juce::Graphics& g) override
        {
            const auto r = getLocalBounds().toFloat();
            const auto acc = skin::accent;
            g.setFont (skin::cap (15.0f, 0.08f));
            g.setColour (on ? gc::fg : gc::muted.withAlpha (isMouseOver() ? 1.0f : 0.85f));
            g.drawText (text.toUpperCase(), r.withTrimmedBottom (6.0f), juce::Justification::centred, false);
            if (on)
            {
                g.setColour (acc.withAlpha (0.3f));
                g.fillRoundedRectangle (r.getX() + 6.0f, r.getBottom() - 6.0f, r.getWidth() - 12.0f, 5.0f, 2.5f);
                g.setColour (acc);
                g.fillRect (r.getX() + 8.0f, r.getBottom() - 4.5f, r.getWidth() - 16.0f, 2.4f);
                skin::diamond (g, r.getCentreX(), r.getBottom() - 3.4f, 4.0f);
            }
        }
    };

    // A labelled button that opens a menu.
    class Pick : public juce::Component
    {
    public:
        explicit Pick (juce::String l = {}) : label (std::move (l)) {}
        juce::String label;
        std::function<juce::String()> text;
        std::function<void (juce::PopupMenu&)> build;
        std::function<void (int)> picked;
        std::function<void (const juce::String&)> onHelp;
        juce::String help;
        bool dim = false, pill = false;

        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat();
            if (pill)      // the preset name, centred in a rounded bar
            {
                g.setColour (juce::Colour (0xcc140b09));
                g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
                g.setColour (hovering ? gc::bone.withAlpha (0.8f) : gc::bone.withAlpha (0.5f));
                g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() * 0.5f, 1.0f);
                g.setColour (gc::fg);
                g.setFont (skin::cap (16.0f, 0.06f));
                const auto pn = text ? text() : juce::String();
                sk::sigilui::draw (g, pn.trimCharactersAtEnd (" *"), { r.getX() + 38.0f, r.getY() + 5.0f, r.getHeight() - 10.0f, r.getHeight() - 10.0f }, skin::accent, 1.0f);   // the preset's sigil
                g.drawText (pn, r.reduced (40.0f, 0.0f).withTrimmedLeft (r.getHeight() - 6.0f), juce::Justification::centred, true);
                return;
            }
            const float rad = r.getHeight() <= 36.0f ? r.getHeight() * 0.5f : 8.0f;
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xc0281812), 0.0f, r.getY(), juce::Colour (0xc0120a08), 0.0f, r.getBottom(), false));
            g.fillRoundedRectangle (r, rad);
            g.setColour (hovering ? gc::bone.withAlpha (0.8f) : gc::bone.withAlpha (0.4f));
            g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);
            const bool two = label.isNotEmpty() && r.getHeight() >= 32.0f;
            if (two)
            {
                g.setColour (gc::muted);
                g.setFont (grimoire::italic (11.5f));
                g.drawText (label, r.withHeight (r.getHeight() * 0.42f).reduced (rad * 0.6f + 4.0f, 0.0f).translated (0.0f, 2.0f), juce::Justification::centredLeft, true);
            }
            g.setColour (dim ? gc::muted : gc::fg);
            g.setFont (skin::cap (13.0f, 0.04f));
            g.drawText (text ? text() : juce::String(), two ? r.withTrimmedTop (r.getHeight() * 0.38f).reduced (rad * 0.6f + 4.0f, 0.0f) : r.reduced (rad * 0.6f + 4.0f, 0.0f),
                        juce::Justification::centredLeft, true);
            g.setColour (gc::ember);
            g.fillPath ([&] { juce::Path p; const float x = r.getRight() - 12.0f, y = r.getCentreY(); p.addTriangle (x - 4, y - 2, x + 4, y - 2, x, y + 3); return p; }());
        }
        void mouseEnter (const juce::MouseEvent&) override { hovering = true; if (onHelp) onHelp (help); repaint(); }
        void mouseExit (const juce::MouseEvent&) override { hovering = false; if (onHelp) onHelp ({}); repaint(); }
        void mouseDown (const juce::MouseEvent&) override
        {
            if (! build) return;
            juce::PopupMenu m;
            build (m);
            juce::Component::SafePointer<Pick> safe (this);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()),
                             [safe] (int r) { if (safe != nullptr && r > 0 && safe->picked) safe->picked (r); });
        }

    private:
        bool hovering = false;
    };

    //==========================================================================
    // The last hit's loudness shape.
    class Scope : public juce::Component
    {
    public:
        float wave[kWaveBins] = {};
        juce::String info;
        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat();
            grimoire::panel (g, r);
            auto a = r.reduced (10.0f, 8.0f);
            g.setColour (gc::muted);
            g.setFont (grimoire::italic (12.0f));
            g.drawText ("Last hit", a.withHeight (14.0f), juce::Justification::centredLeft, false);
            g.drawText (info, a.withHeight (14.0f), juce::Justification::centredRight, false);
            a.removeFromTop (16.0f);
            const float bw = a.getWidth() / (float) kWaveBins;
            for (int i = 0; i < kWaveBins; ++i)
            {
                const float h = juce::jlimit (0.0f, 1.0f, std::sqrt (wave[i])) * a.getHeight();
                g.setColour (gc::ember.withAlpha (0.35f + 0.65f * (h / juce::jmax (1.0f, a.getHeight()))));
                g.fillRect (a.getX() + (float) i * bw, a.getBottom() - h, juce::jmax (1.0f, bw - 0.5f), h);
            }
        }
    };

    //==========================================================================
    // Clickable keys. In Kit mode the sixteen kit keys are numbered; right-click one to assign it.
    class Keyboard : public juce::Component
    {
    public:
        static constexpr int low = 36, high = 84;
        std::function<void (int, int)> noteOn;
        std::function<void (int)> noteOff, context;
        bool kit = false;
        int kitLow = 36;

        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat();
            const auto acc = skin::accent;
            g.setColour (juce::Colour (0xff080403));
            g.fillRoundedRectangle (r.expanded (2.0f, 3.0f), 6.0f);
            g.setColour (gc::bone.withAlpha (0.35f));
            g.drawRoundedRectangle (r.expanded (2.0f, 3.0f), 6.0f, 1.0f);
            const int whites = countWhites();
            const float ww = r.getWidth() / (float) whites;
            int wi = 0;
            for (int n = low; n <= high; ++n)
            {
                if (isBlack (n)) continue;
                auto k = juce::Rectangle<float> (r.getX() + (float) wi * ww, r.getY(), ww, r.getHeight());
                const bool dn = down == n, kit = inKit (n);
                g.setGradientFill (juce::ColourGradient (dn ? acc.interpolatedWith (gc::fg, 0.4f) : (kit ? juce::Colour (0xffcdb98f) : juce::Colour (0xffd9ccb0)), 0.0f, k.getY(),
                                                         dn ? acc : (kit ? juce::Colour (0xffa8946a) : juce::Colour (0xffb3a384)), 0.0f, k.getBottom(), false));
                g.fillRoundedRectangle (k.reduced (0.5f, 0.0f).withTrimmedBottom (-3.0f), 3.0f);
                if (kit)
                {
                    g.setColour (gc::ink);
                    g.setFont (grimoire::display (12.0f));
                    g.drawText (juce::String (n - kitLow + 1), k.withTrimmedTop (k.getHeight() - 22.0f), juce::Justification::centred, false);
                }
                else if (n % 12 == 0)
                {
                    g.setColour (juce::Colour (0xcc3c2819));
                    g.setFont (grimoire::body (10.5f));
                    g.drawText ("C" + juce::String (n / 12 - 1), k.withTrimmedTop (k.getHeight() - 18.0f), juce::Justification::centred, false);
                }
                ++wi;
            }
            for (int n = low; n <= high; ++n)
                if (isBlack (n))
                {
                    const auto k = blackRect (n);
                    const bool dn = down == n;
                    g.setGradientFill (juce::ColourGradient (dn ? acc : (inKit (n) ? juce::Colour (0xff6a5a40) : juce::Colour (0xff2a1a14)), 0.0f, k.getY(),
                                                             dn ? acc.withAlpha (0.7f) : juce::Colour (0xff0c0605), 0.0f, k.getBottom(), false));
                    g.fillRoundedRectangle (k, 2.5f);
                    g.setColour (juce::Colour (0x1fffe6c8));
                    g.fillRect (k.getX() + 2.0f, k.getY(), k.getWidth() - 4.0f, 3.0f);
                    if (inKit (n))
                    {
                        g.setColour (gc::fg);
                        g.setFont (grimoire::display (10.0f));
                        g.drawText (juce::String (n - kitLow + 1), k.withTrimmedTop (k.getHeight() - 18.0f), juce::Justification::centred, false);
                    }
                }
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            const int n = noteAt (e.position);
            if (n < 0) return;
            if (e.mods.isRightButtonDown()) { if (context && inKit (n)) context (n - kitLow); return; }
            press (n, e.position.y);
        }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (e.mods.isRightButtonDown()) return;
            const int n = noteAt (e.position);
            if (n != down) { release(); if (n >= 0) press (n, e.position.y); }
        }
        void mouseUp (const juce::MouseEvent&) override { release(); }

    private:
        static bool isBlack (int n) { const int k = n % 12; return k == 1 || k == 3 || k == 6 || k == 8 || k == 10; }
        bool inKit (int n) const { return kit && n >= kitLow && n < kitLow + 16; }
        int countWhites() const { int c = 0; for (int n = low; n <= high; ++n) c += isBlack (n) ? 0 : 1; return c; }
        juce::Rectangle<float> blackRect (int n) const
        {
            int wi = 0;
            for (int m = low; m < n; ++m) if (! isBlack (m)) ++wi;
            const float ww = (float) getWidth() / (float) countWhites();
            return { (float) wi * ww - ww * 0.3f, 0.0f, ww * 0.6f, (float) getHeight() * 0.6f };
        }
        int noteAt (juce::Point<float> p) const
        {
            for (int n = low; n <= high; ++n)
                if (isBlack (n) && blackRect (n).contains (p)) return n;
            const float ww = (float) getWidth() / (float) countWhites();
            const int wIdx = (int) (p.x / ww);
            int wi = 0;
            for (int n = low; n <= high; ++n)
                if (! isBlack (n)) { if (wi == wIdx) return n; ++wi; }
            return -1;
        }
        void press (int n, float y)
        {
            down = n;
            const int vel = juce::jlimit (30, 127, 40 + (int) (87.0f * y / juce::jmax (1.0f, (float) getHeight())));
            if (noteOn) noteOn (n, vel);
            repaint();
        }
        void release()
        {
            if (down >= 0 && noteOff) noteOff (down);
            down = -1;
            repaint();
        }
        int down = -1;
    };

    //==========================================================================
    // One Evolve child: its loudness shape. Click to hear it; the star pins it as the second parent.
    class Tile : public juce::Component
    {
    public:
        std::array<float, 48> env {};
        bool filled = false, pinned = false, current = false;
        int index = 0;
        std::function<void (int)> onClick, onPin;

        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat();
            const auto acc = skin::accent;
            g.setGradientFill (juce::ColourGradient (current ? acc.withAlpha (0.26f) : juce::Colour (0xc0281812), 0.0f, r.getY(), current ? acc.withAlpha (0.1f) : juce::Colour (0xc0160d0a), 0.0f, r.getBottom(), false));
            g.fillRoundedRectangle (r, 8.0f);
            if (hovering) { g.setColour (acc.withAlpha (0.1f)); g.fillRoundedRectangle (r, 8.0f); }
            if (current) { g.setColour (acc.withAlpha (0.28f)); g.drawRoundedRectangle (r.expanded (1.5f), 9.0f, 3.0f); }
            g.setColour (current ? acc : gc::bone.withAlpha (hovering ? 0.6f : 0.3f));
            g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, current ? 1.4f : 1.0f);
            g.setColour (gc::muted);
            g.setFont (grimoire::display (13.0f));
            g.drawText (juce::String (index + 1), r.reduced (10.0f, 6.0f).withHeight (16.0f), juce::Justification::centredLeft, false);
            if (! filled) return;
            auto a = r.reduced (12.0f, 28.0f);
            const float bw = a.getWidth() / (float) env.size();
            for (size_t i = 0; i < env.size(); ++i)
            {
                const float h = juce::jlimit (0.0f, 1.0f, std::sqrt (env[i])) * a.getHeight();
                g.setColour (gc::ember.withAlpha (0.4f + 0.6f * h / juce::jmax (1.0f, a.getHeight())));
                g.fillRect (a.getX() + (float) i * bw, a.getBottom() - h, juce::jmax (1.0f, bw - 1.0f), h);
            }
            grimoire::star (g, r.getRight() - 16.0f, r.getY() + 14.0f, pinned ? 7.0f : 5.0f, pinned ? gc::emberHi : gc::line);
        }
        void mouseEnter (const juce::MouseEvent&) override { hovering = true; repaint(); }
        void mouseExit (const juce::MouseEvent&) override { hovering = false; repaint(); }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (! filled || ! getLocalBounds().contains (e.getPosition())) return;
            if (e.mods.isRightButtonDown() || (e.position.x > (float) getWidth() - 30.0f && e.position.y < 28.0f)) { if (onPin) onPin (index); }
            else if (onClick) onClick (index);
        }

    private:
        bool hovering = false;
    };

    //==========================================================================
    class Content : public juce::Component, private juce::Timer
    {
    public:
        explicit Content (ConjureProcessor& p) : proc (p)
        {
            groups.resize (kPages);
            buildHeader();
            buildSummon();
            buildLayers();
            buildVary();
            buildEvolve();
            buildChain();
            buildRtpc();
            buildMod();
            buildSwitch();
            buildRack();
            buildRender();
            helpText = {};
            showPage (page);
            setLookAndFeel (&textLnF);
            nameBox->setIndents (16, 0);
            nameBox->applyFontToAllText (grimoire::italic (16.0f));
            runeBox->setIndents (10, 8);
            ambient.setLook (sk::motion::lookFor ("Conjure"));
            addAndMakeVisible (ambient);   // quiet animated graphics behind everything (SkMotion.h)
            ambient.setBounds (0, 0, kW, kH);
            ambient.toBack();
            startTimerHz (20);
        }

        ~Content() override
        {
            setLookAndFeel (nullptr);
            stopTimer();
            cancelRender = true;
            if (worker.joinable()) worker.join();
        }

        void paint (juce::Graphics& g) override
        {
            skin::backdrop (g, getLocalBounds().toFloat());
            {
                // the wordmark: an ember C, then "onjure" in ivory fading to gold
                const auto acc = skin::accent;
                g.setColour (acc.withAlpha (0.22f));
                g.setFont (grimoire::display (44.0f));
                g.drawText ("C", juce::Rectangle<float> (26.0f, 8.0f, 40.0f, 52.0f), juce::Justification::centredLeft, false);
                g.setColour (acc);
                g.drawText ("C", juce::Rectangle<float> (28.0f, 8.0f, 40.0f, 52.0f), juce::Justification::centredLeft, false);
                g.setGradientFill (juce::ColourGradient (gc::fg, 0.0f, 22.0f, gc::bone, 0.0f, 52.0f, false));
                g.setFont (grimoire::display (34.0f));
                g.drawText ("onjure", juce::Rectangle<float> (60.0f, 14.0f, 200.0f, 42.0f), juce::Justification::centredLeft, false);
            }
            brand::mark (brand::name, juce::Rectangle<float> (24.0f, 10.0f, 150.0f, 44.0f));
            g.setColour (gc::bone.withAlpha (0.85f));
            g.setFont (grimoire::italic (13.0f));
            g.drawText ("sounds for games, summoned", juce::Rectangle<float> (30.0f, 58.0f, 260.0f, 16.0f), juce::Justification::centredLeft, false);

            // page title
            g.setColour (gc::muted);
            g.setFont (grimoire::italic (13.0f));
            const auto status = helpText.isNotEmpty() ? helpText : statusText();
            g.drawFittedText (status, juce::Rectangle<int> (24, kH - 26, 640, 22), juce::Justification::centredLeft, 2, 0.9f);
            grimoire::credit (g, juce::Rectangle<float> (640.0f, (float) kH - 26.0f, (float) kW - 664.0f, 22.0f), gc::muted);

            if (page == 0)
            {
                skin::heading (g, "Event", 26.0f, 124.0f, 184.0f);
                skin::heading (g, "Era", 26.0f, 424.0f, 184.0f);
                skin::heading (g, "Spell", 830.0f, 124.0f, 184.0f);
                skin::heading (g, "Rune code", 830.0f, 280.0f, 184.0f);
                skin::heading (g, "Last hit", 830.0f, 440.0f, 184.0f);
                skin::heading (g, "Mode", 830.0f, 494.0f, 184.0f);
                skin::heading (g, "Master", 26.0f, 536.0f, 100.0f);
            }
            else if (page == 1)
            {
                skin::card (g, 12.0f, 156.0f, 1016.0f, 188.0f); skin::card (g, 12.0f, 345.0f, 1016.0f, (float) (46 + kFx * 66));
                skin::heading (g, "Effects", 20.0f, 353.0f, 960.0f, gc::bone);
            }
            else if (page == 2)
            {
                skin::card (g, 12.0f, 110.0f, 1016.0f, 134.0f); skin::card (g, 12.0f, 246.0f, 1016.0f, 134.0f); skin::card (g, 12.0f, 382.0f, 500.0f, 130.0f); skin::card (g, 522.0f, 382.0f, 506.0f, 130.0f);
                skin::heading (g, "Variation: how much each hit differs", 20.0f, 118.0f, 960.0f);
                skin::heading (g, "Takes and holding", 20.0f, 252.0f, 960.0f, gc::bone);
                skin::heading (g, "Auto-repeat (while a key is held)", 20.0f, 386.0f, 470.0f);
                skin::heading (g, "Audio trigger (from the plugin's input)", 530.0f, 386.0f, 450.0f, gc::bone);
            }
            else if (page == 3)
            {
                g.setColour (gc::muted);
                g.setFont (grimoire::italic (13.0f));
                g.drawFittedText ("Evolve breeds eight new sounds from this one (from subtle to wild). Click a tile to hear it and load it; the star pins a tile "
                                  "as a second parent, and the next Evolve crosses it with the current sound. Undo in your host brings the old sound back.",
                                  juce::Rectangle<int> (20, 608, 1000, 52), juce::Justification::topLeft, 3, 0.95f);
            }
            else if (page == 4)
            {
                skin::card (g, 12.0f, 150.0f, 1016.0f, 516.0f);
                g.setColour (gc::muted);
                g.setFont (grimoire::italic (13.0f));
                g.drawFittedText (chainKey < 0 ? "A chain plays more sounds after the main one: a chest opens (creak), clicks (latch), then coins sparkle. "
                                                 "Each follow-up is any preset or a snapshot of the current sound. This chain plays in Chromatic mode."
                                               : "Kit mode: this key's own chain. Each follow-up is another kit key, played after a delay (a follow-up does not start its own chain).",
                                  juce::Rectangle<int> (20, 120, 1000, 34), juce::Justification::topLeft, 2, 0.95f);
            }
            else if (page == 5)
            {
                skin::card (g, 12.0f, 110.0f, 1016.0f, 120.0f); skin::card (g, 12.0f, 232.0f, 1016.0f, (float) juce::jmin (432, 46 + kRoutes * 25));
                skin::heading (g, "Lanes (automate these from your host)", 20.0f, 118.0f, 960.0f);
                skin::heading (g, "Routes: where each lane goes", 20.0f, 232.0f, 960.0f, gc::bone);
            }
            else if (page == pgMod)
            {
                skin::card (g, 12.0f, 110.0f, 500.0f, 128.0f); skin::card (g, 522.0f, 110.0f, 506.0f, 128.0f); skin::card (g, 12.0f, 236.0f, 1016.0f, (float) (46 + kMods * 34));
                skin::heading (g, "LFOs", 20.0f, 118.0f, 470.0f);
                skin::heading (g, "Sources right now", 530.0f, 118.0f, 450.0f, gc::bone);
                // the sources as small meters (the per-hit ones show the last hit)
                for (int i = 0; i < mSourceCount; ++i)
                {
                    const auto r = juce::Rectangle<float> (530.0f + (float) (i % 5) * 98.0f, 146.0f + (float) (i / 5) * 40.0f, 90.0f, 30.0f);
                    g.setColour (gc::fg.withAlpha (0.8f)); g.setFont (skin::cap (11.0f, 0.06f));
                    g.drawText (juce::String (kModSources[i]).toUpperCase(), r.withHeight (13.0f), juce::Justification::centredLeft, false);
                    auto bar = r.withTrimmedTop (17.0f).withHeight (7.0f);
                    g.setColour (juce::Colour (0xb3503024)); g.fillRoundedRectangle (bar, 3.5f);
                    const float v = juce::jlimit (-1.0f, 1.0f, lastView.src[i]);
                    const bool both = i == mRandom || i == mLfo1 || i == mLfo2;
                    const auto fill = both ? juce::Rectangle<float> (bar.getCentreX() + juce::jmin (0.0f, v) * bar.getWidth() * 0.5f, bar.getY(), std::abs (v) * bar.getWidth() * 0.5f, bar.getHeight())
                                           : bar.withWidth (juce::jmax (0.0f, v) * bar.getWidth());
                    if (fill.getWidth() > 0.5f)
                    {
                        g.setColour (skin::accent.withAlpha (0.3f)); g.fillRoundedRectangle (fill.expanded (0.0f, 2.0f), 4.5f);
                        g.setColour (skin::accent); g.fillRoundedRectangle (fill, 3.5f);
                    }
                    g.setColour (gc::bone.withAlpha (0.3f)); g.drawRoundedRectangle (bar, 3.5f, 1.0f);
                }
                skin::heading (g, "Mods: a source moves a parameter", 20.0f, 244.0f, 960.0f);
                g.setColour (gc::muted); g.setFont (grimoire::italic (13.0f));
                g.drawFittedText ("Velocity, Note, Random, Take and Combo belong to each hit. Beat, the LFOs and Input keep moving: a one-shot reads them when it starts, "
                                  "a held sound (Gate or Loop, with Live Control on) follows them. Amount is a share of the parameter's whole range, up or down.",
                                  juce::Rectangle<int> (20, 560, 1000, 50), juce::Justification::topLeft, 3, 0.95f);
            }
            else if (page == pgSwitch)
            {
                for (int sw = 0; sw < kSwitches; ++sw)
                    { skin::card (g, 12.0f + (float) sw * 505.0f, 110.0f, 506.0f, (float) (136 + kSwOver * 39));
                    skin::heading (g, sw == 0 ? "Switch A" : "Switch B", 20.0f + (float) sw * 505.0f, 118.0f, 480.0f, sw == 0 ? gc::ember : gc::bone); }
                g.setColour (gc::muted); g.setFont (grimoire::italic (13.0f));
                g.drawFittedText ("A switch has four states; each state replaces up to eight parameters (a generator, an FX, a macro...). Pick the state with the buttons "
                                  "(or automate Switch A / B). Learn: press it, change the sound until this state is right, press it again; the changes become the "
                                  "state's overrides and the sound goes back to how it was. Names fills all four states with a starting point made from the current sound.",
                                  juce::Rectangle<int> (20, 560, 1000, 66), juce::Justification::topLeft, 4, 0.95f);
            }
            else if (page == pgRender)
            {
                skin::card (g, 12.0f, 110.0f, 1016.0f, 350.0f); skin::card (g, 12.0f, 462.0f, 500.0f, 120.0f); skin::card (g, 522.0f, 462.0f, 506.0f, 120.0f);
                skin::heading (g, "Batch render", 20.0f, 118.0f, 960.0f);
                skin::heading (g, "Ladder: one lane at 0 / 25 / 50 / 75 / 100 %", 20.0f, 470.0f, 470.0f, gc::bone);
                skin::heading (g, "Seamless loop, and every switch state", 530.0f, 470.0f, 450.0f, gc::bone);
                // progress
                auto pr = juce::Rectangle<float> (20.0f, 436.0f, 960.0f, 10.0f);
                g.setColour (juce::Colour (0xb3503024)); g.fillRoundedRectangle (pr, 5.0f);
                const auto pf = pr.withWidth (juce::jmax (0.0f, pr.getWidth() * progress.load()));
                if (pf.getWidth() > 1.0f) { g.setColour (skin::accent.withAlpha (0.3f)); g.fillRoundedRectangle (pf.expanded (0.0f, 3.0f), 8.0f); g.setColour (skin::accent); g.fillRoundedRectangle (pf, 5.0f); }
                g.setColour (gc::bone.withAlpha (0.35f)); g.drawRoundedRectangle (pr, 5.0f, 1.0f);
            }
        }

    private:
        //======================================================================
        template <class T, class... A>
        T* make (int pg, A&&... a)
        {
            auto* c = new T (std::forward<A> (a)...);
            owned.add (c);
            addChildComponent (c);
            if (pg >= 0) groups[(size_t) pg].push_back (c); else always.push_back (c);
            return c;
        }

        struct Bind { Knob* knob = nullptr; Bar* bar = nullptr; Pick* pick = nullptr; Btn* btn = nullptr; int param = 0; };

        void setParam (int i, float plain)
        {
            if (auto* p = proc.state->getParameter (params()[i].id))
            {
                const float nv = p->convertTo0to1 (plain);
                if (std::abs (p->getValue() - nv) < 1.0e-7f) return;
                p->beginChangeGesture();
                p->setValueNotifyingHost (nv);
                p->endChangeGesture();
            }
        }
        std::vector<float> allParams() const
        {
            std::vector<float> v ((size_t) kNumParams);
            for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = proc.getParam (i);
            return v;
        }
        void applyVector (const std::vector<float>& v, const std::function<bool (int)>& which)
        {
            for (int i = 0; i < kNumParams; ++i) if (which (i)) setParam (i, v[(size_t) i]);
        }
        void playNote (int ms = 250)
        {
            const bool kit = proc.getParam (pMode) > 0.5f;
            const int note = kit ? (int) std::lround (proc.getParam (pKitLow)) : (int) std::lround (proc.getParam (pRoot));
            proc.postEvent (2, (float) note, 100.0f);
            juce::Timer::callAfterDelay (ms, [this, note, safe = juce::Component::SafePointer<Content> (this)] { if (safe != nullptr) proc.postEvent (3, (float) note); });
        }
        // plays one layer alone (the Layers page), or everything (the header Play button)
        void playLayer (int layer, int ms = 450)
        {
            const bool kit = proc.getParam (pMode) > 0.5f;
            const int note = kit ? (int) std::lround (proc.getParam (pKitLow)) : (int) std::lround (proc.getParam (pRoot));
            proc.postEvent (41, (float) layer, (float) note);
            juce::Timer::callAfterDelay (ms, [this, note, safe = juce::Component::SafePointer<Content> (this)] { if (safe != nullptr) proc.postEvent (3, (float) note); });
        }
        void hover (const juce::String& s) { if (s != helpText) { helpText = s; repaint (0, kH - 30, kW, 30); } }

        Knob* pk (int pg, int param, const juce::String& label, bool big = false)
        {
            auto* k = make<Knob> (pg, label, big);
            const auto& inf = proc.info (param);
            k->setRange (inf.lo, inf.hi, inf.def, inf.step >= 1.0f ? 1.0f : 0.01f, inf.skewCentre);
            k->decimals = inf.decimals; k->unit = inf.unit; k->signedShow = inf.signedDisplay;
            k->help = proc.paramHelp (param);
            k->onHelp = [this] (const juce::String& s) { hover (s); };
            k->setValue (proc.getParam (param));
            const int bi = (int) binds.size();
            binds.push_back ({ k, nullptr, nullptr, nullptr, param });
            k->onChange = [this, bi] (float v) { setParam (binds[(size_t) bi].param, v); };
            return k;
        }
        Bar* pb (int pg, int param, const juce::String& label)
        {
            auto* b = make<Bar> (pg);
            const auto& inf = proc.info (param);
            b->label = label;
            b->setRange (inf.lo, inf.hi, inf.def, inf.step >= 1.0f ? 1.0f : 0.01f, inf.skewCentre);
            b->decimals = inf.decimals; b->unit = inf.unit; b->signedShow = inf.signedDisplay;
            b->help = proc.paramHelp (param);
            b->onHelp = [this] (const juce::String& s) { hover (s); };
            b->setValue (proc.getParam (param));
            const int bi = (int) binds.size();
            binds.push_back ({ nullptr, b, nullptr, nullptr, param });
            b->onChange = [this, bi] (float v) { setParam (binds[(size_t) bi].param, v); };
            return b;
        }
        Pick* pc (int pg, int param, const juce::String& label, bool byRole = false)
        {
            auto* p = make<Pick> (pg, label);
            const int bi = (int) binds.size();
            binds.push_back ({ nullptr, nullptr, p, nullptr, param });
            p->help = proc.paramHelp (param);
            p->onHelp = [this] (const juce::String& s) { hover (s); };
            p->text = [this, bi] { const auto& inf = proc.info (binds[(size_t) bi].param); return juce::String (inf.choices[juce::jlimit (0, inf.numChoices - 1, (int) std::lround (proc.getParam (binds[(size_t) bi].param)))]); };
            p->build = [this, bi, byRole] (juce::PopupMenu& m)
            {
                const auto& inf = proc.info (binds[(size_t) bi].param);
                const int cur = (int) std::lround (proc.getParam (binds[(size_t) bi].param));
                int lastRole = -1;
                for (int i = 0; i < inf.numChoices; ++i)
                {
                    if (byRole && i > 0)
                    {
                        const int role = (int) roleOf (i);
                        if (role != lastRole) { m.addSeparator(); m.addSectionHeader (kRoles[role]); lastRole = role; }
                    }
                    m.addItem (i + 1, inf.choices[i], true, i == cur);
                }
            };
            p->picked = [this, bi] (int id) { setParam (binds[(size_t) bi].param, (float) (id - 1)); };
            return p;
        }
        Btn* pt (int pg, int param, const juce::String& label)
        {
            auto* b = make<Btn> (pg, label);
            const int bi = (int) binds.size();
            binds.push_back ({ nullptr, nullptr, nullptr, b, param });
            b->onClick = [this, bi] { const int pi = binds[(size_t) bi].param; setParam (pi, proc.getParam (pi) > 0.5f ? 0.0f : 1.0f); };
            return b;
        }

        //======================================================================
        void buildHeader()
        {
            auto* prev = make<Btn> (-1, juce::String (juce::CharPointer_UTF8 ("\xe2\x80\xb9")));
            auto* next = make<Btn> (-1, juce::String (juce::CharPointer_UTF8 ("\xe2\x80\xba")));
            prev->onClick = [this] { stepPreset (-1); };
            next->onClick = [this] { stepPreset (1); };
            presetPick = make<Pick> (-1, juce::String());
            presetPick->text = [this] { const int i = proc.getPresetIndex(); return (i >= 0 ? proc.presetName (i) : juce::String ("(edited)")) + (proc.presetIsEdited() && i >= 0 ? " *" : ""); };
            presetPick->build = [this] (juce::PopupMenu& m)
            {
                for (int i = 0; i < proc.numPresets(); ++i)
                {
                    if (i == proc.numFactoryPresets()) { m.addSeparator(); m.addSectionHeader ("Yours"); }
                    sk::sigilui::menuItem (m, i + 1, proc.presetName (i), i == proc.getPresetIndex(), skin::accent);
                }
            };
            presetPick->picked = [this] (int id) { proc.applyPreset (id - 1); };
            auto* save = make<Btn> (-1, juce::String ("Save"));
            save->onClick = [this]
            {
                auto* aw = new juce::AlertWindow ("Save sound", "Name your preset:", juce::MessageBoxIconType::NoIcon);
                aw->addTextEditor ("name", proc.getPresetIndex() >= 0 ? proc.presetName (proc.getPresetIndex()) : juce::String ("My sound"));
                aw->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
                aw->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
                aw->enterModalState (true, juce::ModalCallbackFunction::create ([this, aw] (int r)
                {
                    if (r == 1) proc.saveUserPreset (aw->getTextEditorContents ("name"));
                }), true);
            };
            prev->flat = next->flat = true;
            presetPick->pill = true;
            auto* playBtn = make<Btn> (-1, juce::String ("Play"), true);
            playBtn->onClick = [this] { playNote (400); };
            headerWidgets = { prev, presetPick, next, save, playBtn };
            prev->toFront (false); next->toFront (false);   // (the arrows sit on the ends of the preset bar)
            for (int i = 0; i < kPages; ++i)
            {
                auto* b = make<Tab> (-1, juce::String (kPageNames[i]));
                b->onClick = [this, i] { showPage (i); };
                tabs.push_back (b);
            }
        }

        void stepPreset (int d)
        {
            const int n = proc.numPresets();
            if (n <= 0) return;
            const int cur = proc.getPresetIndex();
            proc.applyPreset (((cur < 0 ? 0 : cur) + d + n) % n);
        }

        //-------------------------------------------------------------------- Summon
        void buildSummon()
        {
            seal = make<Seal> (0);
            seal->view = &lastView;
            seal->haveView = &haveView;
            seal->macro = [this] (int i) { static const int mp[6] = { pWeight, pSparkle, pGrit, pSize, pDecay, pMagic }; return proc.getParam (mp[i]) / 100.0f; };
            // a Loop sound latches: one click starts it, the next stops it
            seal->onDown = [this] { const bool loop = proc.getParam (pLoop) > 0.5f; setParam (pTrigger, loop && proc.getParam (pTrigger) > 0.5f ? 0.0f : 1.0f); };
            seal->onUp = [this] { if (proc.getParam (pLoop) < 0.5f) setParam (pTrigger, 0.0f); };
            events = make<EventCards> (0);
            events->current = [this] { const int i = proc.getPresetIndex() - 1; return (i >= 0 && i < kPresetsPerEvent * evCount) ? i / kPresetsPerEvent : -1; };
            events->pick = [this] (int e) { proc.applyPreset (eventPreset (e)); playNote(); };
            for (int k = 0; k < 2; ++k)
            {
                auto* ch = make<Chips> (0);
                const int prm = k == 0 ? pEra : pMode;
                const auto& inf = proc.info (prm);
                for (int i = 0; i < inf.numChoices; ++i) ch->names.add (inf.choices[i]);
                ch->cols = k == 0 ? 3 : 2;
                ch->help = proc.paramHelp (prm);
                ch->onHelp = [this] (const juce::String& t) { hover (t); };
                ch->current = [this, prm] { return (int) std::lround (proc.getParam (prm)); };
                ch->pick = [this, prm] (int i) { setParam (prm, (float) i); };
                (k == 0 ? eraChips : modeChips) = ch;
            }
            const char* mac[6] = { "Weight", "Sparkle", "Grit", "Size", "Decay", "Magic" };
            const int mp[6] = { pWeight, pSparkle, pGrit, pSize, pDecay, pMagic };
            for (int i = 0; i < 6; ++i) pk (0, mp[i], mac[i], true)->gem = true;
            const char* mas[6] = { "Tone", "Punch", "Space", "Width", "Occlude", "Gain" };
            const int ma[6] = { pTilt, pPunch, pSpace, pWidth, pOcclude, pGain };
            for (int i = 0; i < 6; ++i) pb (0, ma[i], mas[i])->slim = true;
            readout = make<Readout> (0);
            keys = make<Keyboard> (0);
            keys->noteOn = [this] (int n, int v) { proc.postEvent (2, (float) n, (float) v); };
            keys->noteOff = [this] (int n) { proc.postEvent (3, (float) n); };
            keys->context = [this] (int key) { keyMenu (key); };

            nameBox = make<juce::TextEditor> (0);
            nameBox->setText ("Fireball of Doom", false);
            nameBox->setColour (juce::TextEditor::backgroundColourId, gc::bg);
            nameBox->setColour (juce::TextEditor::textColourId, gc::fg);
            nameBox->setColour (juce::TextEditor::outlineColourId, gc::line);
            nameBox->setFont (grimoire::body (15.0f));
            auto* cast = make<Btn> (0, juce::String ("Cast"));
            cast->onClick = [this]
            {
                std::vector<float> v ((size_t) kNumParams); uint32_t seed = 0;
                rune::fromName (nameBox->getText().toStdString(), v.data(), seed);
                applyVector (v, [] (int i) { return rune::isSoundParam (i); });
                proc.setSeed (seed);
                runeBox->setText (juce::String (rune::encode (v.data(), seed)), false);
                playNote();
            };
            runeBox = make<juce::TextEditor> (0);
            runeBox->setMultiLine (true, true);
            runeBox->setReturnKeyStartsNewLine (false);
            runeBox->setColour (juce::TextEditor::backgroundColourId, gc::bg);
            runeBox->setColour (juce::TextEditor::textColourId, gc::bone);
            runeBox->setColour (juce::TextEditor::outlineColourId, gc::line);
            runeBox->setFont (grimoire::body (13.0f));
            auto* make1 = make<Btn> (0, juce::String ("Make"));
            make1->onClick = [this]
            {
                const auto v = allParams();
                runeBox->setText (juce::String (rune::encode (v.data(), proc.currentSeed())), false);       // the seed that decides the takes
            };
            auto* copy = make<Btn> (0, juce::String ("Copy"));
            copy->onClick = [this] { juce::SystemClipboard::copyTextToClipboard (runeBox->getText()); hover ("Code copied."); };
            auto* load = make<Btn> (0, juce::String ("Load"));
            load->onClick = [this]
            {
                std::vector<float> v ((size_t) kNumParams); uint32_t seed = 0;
                if (! rune::decode (runeBox->getText().toStdString(), v.data(), seed)) { hover ("That is not a Conjure rune code (or it is damaged)."); return; }
                applyVector (v, [] (int i) { return rune::isSoundParam (i); });
                proc.setSeed (seed);                 // the same takes as where the code was made
                playNote();
            };
            summonButtons = { cast, make1, copy, load };
            humBtn = make<Btn> (0, juce::String ("Record hum"));
            humBtn->onClick = [this] { toggleHum(); };
        }

        // Hum-to-sound: records the plugin's audio input; stopping analyses it and loads the sound it found
        void toggleHum()
        {
            if (proc.isRecording()) { if (recFor == 1) finishHum(); return; }
            if (! proc.startRecording())
            {
                hover ("No audio input: enable this plugin's input (sidechain) in your host, route your mic or track to it, and record again.");
                return;
            }
            recFor = 1;
            humBtn->text = "Stop";
            humBtn->on = true;
            humBtn->repaint();
        }

        void finishHum()
        {
            double sr = 48000.0;
            const auto audio = proc.stopRecording (sr);
            recFor = 0;
            humBtn->text = "Record hum";
            humBtn->on = false;
            humBtn->repaint();
            hum::Result res;
            if (audio.size() < 100 || ! hum::analyse (audio.data(), (int) audio.size(), sr, res))
            {
                hover ("Could not find a sound in that recording. Try again, louder and closer.");
                return;
            }
            std::vector<float> v ((size_t) kNumParams);
            hum::toParams (res, v.data());
            applyVector (v, [] (int i) { return evolve::isGenome (i); });
            hover (juce::String (res.pitched ? "Found a pitched sound" : "Found an unpitched sound") + (res.sharp ? " with a sharp start" : "") + ". Played back at the root key.");
            playNote (400);
        }

        void keyMenu (int key)
        {
            juce::PopupMenu m, sub;
            m.addSectionHeader ("Kit key " + juce::String (key + 1));
            m.addItem (1, "Use the current sound");
            for (int i = 0; i < proc.numFactoryPresets(); ++i) sub.addItem (100 + i, proc.presetName (i));
            m.addSubMenu ("Use a preset", sub);
            m.showMenuAsync (juce::PopupMenu::Options(), [this, key] (int r)
            {
                if (r == 1) proc.postEvent (13, (float) key);
                else if (r >= 100) proc.postEvent (1, (float) key, (float) (r - 100));
            });
        }

        //-------------------------------------------------------------------- Layers
        void buildLayers()
        {
            for (int l = 0; l < kLayers; ++l)
            {
                auto* b = make<Btn> (1, juce::String (kRoles[l]));
                b->onClick = [this, l] { selectLayer (l); };
                layerTabs.push_back (b);
                auto* pb2 = make<Btn> (1, juce::String (juce::CharPointer_UTF8 ("\xe2\x96\xb6")));
                pb2->onClick = [this, l] { playLayer (l); };
                layerPlay.push_back (pb2);
            }
            struct K { int k; const char* name; };
            const K knobs[] = { { lLevel, "Level" }, { lPan, "Pan" }, { lDelay, "Delay" }, { lLength, "Length" }, { lAttack, "Attack" }, { lCurve, "Curve" },
                                { lP1, "Control 1" }, { lP2, "Control 2" }, { lPitch, "Pitch" }, { lPenvSemis, "Pitch Env" }, { lPenvMs, "Env Time" },
                                { lCutoff, "Cutoff" }, { lRes, "Resonance" }, { lFenv, "Filter Env" }, { lDepth, "Depth" } };
            layerGen = pc (1, pl (0, lGen), "Generator", true);
            layerFType = pc (1, pl (0, lFType), "Filter");
            layerKey = pt (1, pl (0, lKeyFollow), "Key follow");
            for (const auto& k : knobs) layerKnobs.push_back ({ pk (1, pl (0, k.k), k.name), k.k });
            for (int s = 0; s < kFx; ++s)
            {
                fxPick[s] = pc (1, pfx (0, s, 0), "FX " + juce::String (s + 1));
                fxBars[s][0] = pb (1, pfx (0, s, 1), "A");
                fxBars[s][1] = pb (1, pfx (0, s, 2), "B");
                fxBars[s][2] = pb (1, pfx (0, s, 3), "Mix");
            }
            feedRec = make<Btn> (pgLayers, juce::String ("Record"));
            feedRec->onClick = [this] { toggleFeedRecord(); };
            feedLoad = make<Btn> (pgLayers, juce::String ("Load file"));
            feedLoad->onClick = [this] { loadFeedFile(); };
            selectLayer (1);
        }

        //-------------------------------------------------------------------- Feed: your own sample in a layer
        // Records the plugin's audio input (like Hum), or loads an audio file; the layer shown then plays it.
        void toggleFeedRecord()
        {
            if (proc.isRecording()) { if (recFor == 2) finishFeedRecord(); return; }
            if (! proc.startRecording())
            {
                hover ("No audio input: enable this plugin's input (sidechain) in your host, route your mic or track to it, and record again.");
                return;
            }
            recFor = 2;
            feedRec->text = "Stop"; feedRec->on = true; feedRec->repaint();
        }
        void finishFeedRecord()
        {
            double sr = 48000.0;
            auto audio = proc.stopRecording (sr);
            recFor = 0;
            feedRec->text = "Record"; feedRec->on = false; feedRec->repaint();
            useFeed (std::move (audio), sr);
        }
        void loadFeedFile()
        {
            chooser = std::make_unique<juce::FileChooser> ("A sound for the Feed generator (the first 6 seconds are used)", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3");
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc)
            {
                const auto f = fc.getResult();
                if (f == juce::File()) return;
                juce::AudioFormatManager fm; fm.registerBasicFormats();
                std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (f));
                if (rd == nullptr) { hover ("That file could not be read."); return; }
                const int n = (int) juce::jmin ((juce::int64) (rd->sampleRate * kFeedSeconds), rd->lengthInSamples);
                if (n < 64) { hover ("That file is empty."); return; }
                juce::AudioBuffer<float> buf ((int) juce::jmax (1u, rd->numChannels), n);
                rd->read (&buf, 0, n, 0, true, true);
                std::vector<float> mono ((size_t) n, 0.0f);
                for (int c = 0; c < buf.getNumChannels(); ++c)
                    for (int i = 0; i < n; ++i) mono[(size_t) i] += buf.getSample (c, i) / (float) buf.getNumChannels();
                useFeed (std::move (mono), rd->sampleRate);
            });
        }
        // trims the silence before the sound, brings it to a healthy level, hands it to the engine and points this layer at it
        void useFeed (std::vector<float> a, double sr)
        {
            float pk = 0.0f; for (float x : a) pk = juce::jmax (pk, std::abs (x));
            if (a.size() < 64 || pk < 1.0e-4f) { hover ("That sound is silent."); return; }
            size_t start = 0; while (start < a.size() && std::abs (a[start]) < pk * 0.02f) ++start;
            start = start > (size_t) (0.003 * sr) ? start - (size_t) (0.003 * sr) : 0;
            a.erase (a.begin(), a.begin() + (long) start);
            const float g = 0.9f / pk;
            for (auto& x : a) x *= g;
            const float len = (float) a.size();
            proc.loadMemory (std::move (a), { (float) sr, 1.0f, len, 0.9f, 1.0f });
            setParam (pl (layer, lGen), (float) gFeed);
            setParam (pl (layer, lP1), 0.0f); setParam (pl (layer, lP2), 0.0f);
            setParam (pl (layer, lPitch), 0.0f); setParam (pl (layer, lPenvSemis), 0.0f);
            if (proc.getParam (pl (layer, lLength)) < 400.0f) setParam (pl (layer, lLength), juce::jlimit (400.0f, 8000.0f, len / (float) sr * 1000.0f));
            hover ("Your sound is in the " + juce::String (kRoles[layer]) + " layer (generator: Feed). Control 1 is where it starts, Control 2 how far each hit strays; pitch, filter and FX work as usual.");
            playNote (400);
        }

        void selectLayer (int l)
        {
            layer = l;
            for (int i = 0; i < (int) layerTabs.size(); ++i) layerTabs[(size_t) i]->on = (i == l);
            // every layer widget keeps its slot in `binds`: move them to this layer
            for (auto& b : binds)
                if (b.param >= kGlobal)   // a layer parameter
                    b.param = pl (l, (b.param - kGlobal) % kLayerStride);
            refreshAll();
            repaint();
        }

        //-------------------------------------------------------------------- Vary
        void buildVary()
        {
            pk (2, pVPitch, "Pitch", true); pk (2, pVTime, "Timing", true); pk (2, pVTone, "Tone", true); pk (2, pVLevel, "Level", true); pk (2, pVSwap, "Swap", true);
            pc (2, pTakeMode, "Take mode");
            pk (2, pTakes, "Takes"); pk (2, pTake, "Locked take");
            pt (2, pGate, "Gate (hold)");
            pk (2, pChoke, "Choke group"); pk (2, pTrigVel, "Trigger velocity");
            pt (2, pLoop, "Loop (latch)");
            pt (2, pLive, "Live control");
            pc (2, pRepeat, "Auto-repeat");
            pk (2, pRepRate, "Rate"); pc (2, pRepDiv, "Sync to"); pk (2, pRepJitter, "Jitter");
            pt (2, pAudioTrig, "Audio trigger");
            pk (2, pTrigThresh, "Threshold");
        }

        //-------------------------------------------------------------------- Evolve
        void buildEvolve()
        {
            evolveBtn = make<Btn> (3, juce::String ("EVOLVE"), true);
            evolveBtn->onClick = [this] { evolveNow(); };
            auto* clear = make<Btn> (3, juce::String ("Clear pin"));
            clear->onClick = [this] { pinned = -1; for (auto* t : tiles) { t->pinned = false; t->repaint(); } };
            evolveButtons = { evolveBtn, clear };
            for (int i = 0; i < 8; ++i)
            {
                auto* t = make<Tile> (3);
                t->index = i;
                t->onClick = [this] (int k) { hearChild (k); };
                t->onPin = [this] (int k) { pinned = (pinned == k ? -1 : k); for (auto* o : tiles) { o->pinned = (o->index == pinned); o->repaint(); } };
                tiles.push_back (t);
            }
        }

        void evolveNow()
        {
            if (evoEngine == nullptr) { evoEngine = std::make_unique<Engine>(); evoEngine->prepare (44100.0); }
            const auto parent = allParams();
            std::vector<float> other;
            if (pinned >= 0 && pinned < (int) kids.size()) other = kids[(size_t) pinned];
            const uint32_t seed = (uint32_t) juce::Random::getSystemRandom().nextInt (0x7fffffff) | 1u;
            std::vector<std::vector<float>> next;
            evolve::generation (parent.data(), other.empty() ? nullptr : other.data(), next, 8, seed);
            Rng r; r.seed (seed ^ 0x5bd1e995u);
            std::vector<std::vector<float>> audio;
            for (int i = 0; i < 8; ++i)
            {
                auto a = evolve::audition (*evoEngine, next[(size_t) i].data(), 7, 44100.0, 2.5);
                for (int tries = 0; tries < 3 && ! evolve::viable (a); ++tries)
                {
                    evolve::mutate (parent.data(), next[(size_t) i].data(), r, 0.25);
                    a = evolve::audition (*evoEngine, next[(size_t) i].data(), 7, 44100.0, 2.5);
                }
                audio.push_back (std::move (a));
            }
            kids = std::move(next);
            pinned = -1;
            for (int i = 0; i < 8; ++i)
            {
                auto& t = *tiles[(size_t) i];
                const auto& a = audio[(size_t) i];
                t.env.fill (0.0f);
                const size_t frames = a.size() / 2;
                for (size_t f = 0; f < frames; ++f)
                {
                    const size_t bin = std::min (t.env.size() - 1, f * t.env.size() / std::max<size_t> (1, frames));
                    t.env[bin] = std::max (t.env[bin], std::abs (a[f * 2]));
                }
                t.filled = true; t.pinned = false; t.current = false;
                t.repaint();
            }
        }

        void hearChild (int k)
        {
            if (k < 0 || k >= (int) kids.size()) return;
            applyVector (kids[(size_t) k], [] (int i) { return evolve::isGenome (i); });
            for (auto* t : tiles) { t->current = (t->index == k); t->repaint(); }
            playNote();
        }

        //-------------------------------------------------------------------- Chain
        void buildChain()
        {
            chainMinus = make<Btn> (4, juce::String ("-"));
            chainPlus = make<Btn> (4, juce::String ("+"));
            chainMinus->onClick = [this] { setChainLength (chainLength() - 1); };
            chainPlus->onClick = [this] { setChainLength (chainLength() + 1); };
            chainWhich = make<Pick> (4, juce::String ("Chain of"));
            chainWhich->text = [this] { return chainKey < 0 ? juce::String ("The current sound (Chromatic mode)") : "Kit key " + juce::String (chainKey + 1) + ": " + kitKeyName (chainKey); };
            chainWhich->build = [this] (juce::PopupMenu& m)
            {
                m.addItem (1, "The current sound (Chromatic mode)", true, chainKey < 0);
                m.addSeparator();
                for (int k = 0; k < kKitKeys; ++k) m.addItem (10 + k, "Kit key " + juce::String (k + 1) + ": " + kitKeyName (k), true, chainKey == k);
            };
            chainWhich->picked = [this] (int id) { chainKey = id == 1 ? -1 : id - 10; repaint(); };
            for (int i = 0; i < kChainMax; ++i)
            {
                auto& row = chainRows[i];
                row.pick = make<Pick> (4, "Follow-up " + juce::String (i + 1));
                row.pick->text = [this, i]
                {
                    if (chainKey >= 0) { const int k = lastView.kc.step[chainKey][i].slot; return "Kit key " + juce::String (k + 1) + ": " + kitKeyName (k); }
                    return lastView.chainSnap[i] ? juce::String ("Current sound (snapshot)") : proc.presetName (juce::jlimit (0, proc.numFactoryPresets() - 1, lastView.chainPreset[i]));
                };
                row.pick->build = [this] (juce::PopupMenu& m)
                {
                    if (chainKey >= 0) { for (int k = 0; k < kKitKeys; ++k) m.addItem (1000 + k, "Kit key " + juce::String (k + 1) + ": " + kitKeyName (k)); return; }
                    m.addItem (1, "Snapshot of the current sound");
                    m.addSeparator();
                    for (int p = 0; p < proc.numFactoryPresets(); ++p) m.addItem (100 + p, proc.presetName (p));
                };
                row.pick->picked = [this, i] (int id)
                {
                    if (id >= 1000) { if (chainKey >= 0) proc.postEvent (14, (float) (chainKey * 8 + i), 4.0f, (float) (id - 1000)); }
                    else if (id == 1) proc.postEvent (7, (float) i);
                    else proc.postEvent (4, (float) i, (float) (id - 100));
                };
                auto knob = [this, i] (const char* name, float lo, float hi, float def, int dec, const char* unit, int field, float skew) -> Knob*
                {
                    auto* k = make<Knob> (4, juce::String (name));
                    k->setRange (lo, hi, def, 0.0f, skew); k->decimals = dec; k->unit = unit; k->signedShow = lo < 0;
                    k->onChange = [this, i, field] (float v)
                    {
                        if (chainKey >= 0) proc.postEvent (14, (float) (chainKey * 8 + i), (float) field, v);
                        else proc.postEvent (5, (float) i, (float) field, v);
                    };
                    k->onHelp = [this] (const juce::String& s) { hover (s); };
                    return k;
                };
                row.delay = knob ("Delay", 1.0f, 4000.0f, 120.0f * (float) (i + 1), 0, "ms", 0, 400.0f);
                row.semis = knob ("Pitch", -36.0f, 36.0f, 0.0f, 1, "st", 1, 0.0f);
                row.gain = knob ("Level", -36.0f, 12.0f, 0.0f, 1, "dB", 2, 0.0f);
                row.chance = knob ("Chance", 0.0f, 1.0f, 1.0f, 2, "", 3, 0.0f);
            }
        }

        int chainLength() const { return chainKey >= 0 ? lastView.kc.n[chainKey] : lastView.chainN; }
        void setChainLength (int n)
        {
            n = juce::jlimit (0, (int) kChainMax, n);
            if (chainKey >= 0) proc.postEvent (15, (float) chainKey, (float) n); else proc.postEvent (6, (float) n);
        }
        const ChainStep& chainStepShown (int i) const { return chainKey >= 0 ? lastView.kc.step[chainKey][i] : lastView.chainStep[i]; }
        juce::String kitKeyName (int k) const
        {
            return lastView.kitSnap[k] ? juce::String ("your sound") : proc.presetName (juce::jlimit (0, proc.numFactoryPresets() - 1, lastView.kitPreset[k]));
        }

        //-------------------------------------------------------------------- RTPC
        void buildRtpc()
        {
            for (int k = 0; k < kLanes; ++k)
            {
                auto* kn = pk (5, laneParam (k), laneName (k));
                kn->onHelp = [this] (const juce::String& s) { hover (s.isNotEmpty() ? s + "  Double-click the name to rename (right-click)." : s); };
                laneKnobs.push_back (kn);
            }
            routeHint = make<Hint> (5);
            routeHint->text = "No routes yet. Press + Route to send a lane (automate it from your host) to any parameter.";
            addRoute = make<Btn> (5, juce::String ("+ Route"));
            addRoute->onClick = [this]
            {
                if (lastView.routeN >= kRoutes) return;
                const int n = lastView.routeN;
                proc.postEvent (9, (float) (n + 1));
                proc.postEvent (8, (float) n, 0.0f, 0.0f);
                proc.postEvent (8, (float) n, 1.0f, (float) pl (1, lPitch));
                proc.postEvent (8, (float) n, 2.0f, 0.0f);
                proc.postEvent (8, (float) n, 3.0f, 1.0f);
                proc.postEvent (8, (float) n, 4.0f, 0.0f);
            };
            for (int i = 0; i < kRoutes; ++i)
            {
                auto& row = routeRows[i];
                row.lane = make<Pick> (5, juce::String());
                row.lane->text = [this, i] { return "Lane " + juce::String (lastView.route[i].lane + 1); };
                row.lane->build = [] (juce::PopupMenu& m) { for (int k = 0; k < kLanes; ++k) m.addItem (k + 1, "Lane " + juce::String (k + 1)); };
                row.lane->picked = [this, i] (int id) { proc.postEvent (8, (float) i, 0.0f, (float) (id - 1)); };
                row.target = make<Pick> (5, juce::String());
                row.target->text = [this, i] { const int t = lastView.route[i].target; return t >= 0 ? targetName (t) : juce::String ("(choose a parameter)"); };
                row.target->build = [this] (juce::PopupMenu& m) { buildTargetMenu (m); };
                row.target->picked = [this, i] (int id) { proc.postEvent (8, (float) i, 1.0f, (float) (id - 1)); };
                row.lo = make<Bar> (5); row.hi = make<Bar> (5);
                row.lo->label = "from"; row.hi->label = "to";
                for (auto* b : { row.lo, row.hi }) { b->setRange (0.0f, 1.0f, 0.0f, 0.01f); b->decimals = 2; }
                row.hi->setRange (0.0f, 1.0f, 1.0f, 0.01f);
                row.lo->onChange = [this, i] (float v) { proc.postEvent (8, (float) i, 2.0f, v); };
                row.hi->onChange = [this, i] (float v) { proc.postEvent (8, (float) i, 3.0f, v); };
                row.curve = make<Pick> (5, juce::String());
                row.curve->text = [this, i] { return juce::String (kCurveNames[juce::jlimit (0, (int) cCurveCount - 1, lastView.route[i].curve)]); };
                row.curve->build = [] (juce::PopupMenu& m) { for (int c = 0; c < cCurveCount; ++c) m.addItem (c + 1, kCurveNames[c]); };
                row.curve->picked = [this, i] (int id) { proc.postEvent (8, (float) i, 4.0f, (float) (id - 1)); };
                row.remove = make<Btn> (5, juce::String ("x"));
                row.remove->onClick = [this, i]
                {
                    // shift the later routes up, then shorten the list
                    for (int k = i; k + 1 < lastView.routeN; ++k)
                    {
                        const auto& n = lastView.route[k + 1];
                        proc.postEvent (8, (float) k, 0.0f, (float) n.lane); proc.postEvent (8, (float) k, 1.0f, (float) n.target);
                        proc.postEvent (8, (float) k, 2.0f, n.lo); proc.postEvent (8, (float) k, 3.0f, n.hi); proc.postEvent (8, (float) k, 4.0f, (float) n.curve);
                    }
                    proc.postEvent (9, (float) juce::jmax (0, lastView.routeN - 1));
                };
            }
        }

        juce::String laneName (int k) const
        {
            const auto s = proc.state->state.getProperty ("laneName" + juce::String (k + 1), "").toString();
            return s.isNotEmpty() ? s : "Lane " + juce::String (k + 1);
        }
        juce::String targetName (int p) const
        {
            if (p < 0 || p >= kNumParams) return {};
            return proc.info (p).name;
        }
        void buildTargetMenu (juce::PopupMenu& m) const
        {
            juce::PopupMenu macros, master;
            for (int p : { pWeight, pSparkle, pGrit, pSize, pDecay, pMagic }) macros.addItem (p + 1, proc.info (p).name);
            for (int p : { pTilt, pPunch, pSpace, pRoomSize, pRoomDecay, pDamp, pWidth, pOcclude, pGain, pVPitch, pVTime, pVTone, pVLevel, pVSwap })
                if (isRouteTarget (p)) master.addItem (p + 1, proc.info (p).name);
            m.addSubMenu ("Macros", macros);
            m.addSubMenu ("Master and variation", master);
            for (int l = 0; l < kLayers; ++l)
            {
                juce::PopupMenu sub;
                for (int k = 0; k < kLayerStride; ++k)
                    if (isRouteTarget (pl (l, k))) sub.addItem (pl (l, k) + 1, proc.info (pl (l, k)).name);
                m.addSubMenu (kRoles[l], sub);
            }
        }

        //-------------------------------------------------------------------- Mod
        void buildMod()
        {
            pk (pgMod, pLfo1Rate, "LFO 1 rate"); pc (pgMod, pLfo1Shape, "LFO 1 shape");
            pk (pgMod, pLfo2Rate, "LFO 2 rate"); pc (pgMod, pLfo2Shape, "LFO 2 shape");
            modHint = make<Hint> (pgMod);
            modHint->text = "No mods yet. Press + Mod to let a source (velocity, an LFO, the input level) move any parameter.";
            addMod = make<Btn> (pgMod, juce::String ("+ Mod"));
            addMod->onClick = [this]
            {
                if (lastView.mods.n >= kMods) return;
                const int n = lastView.mods.n;
                proc.postEvent (17, (float) (n + 1));
                proc.postEvent (16, (float) n, 0.0f, (float) mVelocity);
                proc.postEvent (16, (float) n, 1.0f, (float) pl (1, lPitch));
                proc.postEvent (16, (float) n, 2.0f, 0.1f);
                proc.postEvent (16, (float) n, 3.0f, 0.0f);
            };
            for (int i = 0; i < kMods; ++i)
            {
                auto& row = modRows[i];
                row.source = make<Pick> (pgMod, juce::String());
                row.source->text = [this, i] { return juce::String (kModSources[juce::jlimit (0, (int) mSourceCount - 1, lastView.mods.m[i].source)]); };
                row.source->build = [] (juce::PopupMenu& m)
                {
                    m.addSectionHeader ("Of each hit");
                    for (int k = 0; k < mSourceCount; ++k) if (! isRunningSource (k)) m.addItem (k + 1, kModSources[k]);
                    m.addSectionHeader ("Keeps moving");
                    for (int k = 0; k < mSourceCount; ++k) if (isRunningSource (k)) m.addItem (k + 1, kModSources[k]);
                };
                row.source->picked = [this, i] (int id) { proc.postEvent (16, (float) i, 0.0f, (float) (id - 1)); };
                row.target = make<Pick> (pgMod, juce::String());
                row.target->text = [this, i] { const int t = lastView.mods.m[i].target; return t >= 0 ? targetName (t) : juce::String ("(choose a parameter)"); };
                row.target->build = [this] (juce::PopupMenu& m) { buildTargetMenu (m); };
                row.target->picked = [this, i] (int id) { proc.postEvent (16, (float) i, 1.0f, (float) (id - 1)); };
                row.amount = make<Bar> (pgMod);
                row.amount->label = "amount"; row.amount->setRange (-100.0f, 100.0f, 0.0f, 1.0f); row.amount->unit = "%"; row.amount->signedShow = true;
                row.amount->onChange = [this, i] (float v) { proc.postEvent (16, (float) i, 2.0f, v * 0.01f); };
                row.curve = make<Pick> (pgMod, juce::String());
                row.curve->text = [this, i] { return juce::String (kCurveNames[juce::jlimit (0, (int) cCurveCount - 1, lastView.mods.m[i].curve)]); };
                row.curve->build = [] (juce::PopupMenu& m) { for (int c = 0; c < cCurveCount; ++c) m.addItem (c + 1, kCurveNames[c]); };
                row.curve->picked = [this, i] (int id) { proc.postEvent (16, (float) i, 3.0f, (float) (id - 1)); };
                row.remove = make<Btn> (pgMod, juce::String ("x"));
                row.remove->onClick = [this, i]
                {
                    for (int k = i; k + 1 < lastView.mods.n; ++k)
                    {
                        const auto& n = lastView.mods.m[k + 1];
                        proc.postEvent (16, (float) k, 0.0f, (float) n.source); proc.postEvent (16, (float) k, 1.0f, (float) n.target);
                        proc.postEvent (16, (float) k, 2.0f, n.amount); proc.postEvent (16, (float) k, 3.0f, (float) n.curve);
                    }
                    proc.postEvent (17, (float) juce::jmax (0, lastView.mods.n - 1));
                };
            }
        }

        //-------------------------------------------------------------------- Switch
        void buildSwitch()
        {
            for (int sw = 0; sw < kSwitches; ++sw)
            {
                auto& col = swCols[sw];
                col.names = make<Pick> (pgSwitch, juce::String ("Names"));
                col.names->text = [this, sw] { return juce::String (kSwitchSets[juce::jlimit (0, (int) swSetCount - 1, lastView.sw.set[sw])]); };
                col.names->build = [this, sw] (juce::PopupMenu& m)
                {
                    m.addSectionHeader ("Fills all four states (replaces what is there)");
                    for (int k = 1; k < swSetCount; ++k) m.addItem (k + 1, kSwitchSets[k], true, lastView.sw.set[sw] == k);
                    m.addSeparator();
                    m.addItem (1, "Clear this switch");
                };
                col.names->picked = [this, sw] (int id) { proc.postEvent (21, (float) sw, (float) (id - 1)); };
                col.names->help = "What this switch stands for. Surface, Size and Element fill the four states with starting points made from the current sound.";
                col.names->onHelp = [this] (const juce::String& h) { hover (h); };
                for (int st = 0; st < kSwStates; ++st)
                {
                    col.state[st] = make<Btn> (pgSwitch, juce::String());
                    col.state[st]->onClick = [this, sw, st] { setParam (pSwitchA + sw, (float) st); };
                }
                col.learn = make<Btn> (pgSwitch, juce::String ("Learn"));
                col.learn->onClick = [this, sw] { learnSwitch (sw); };
                for (int i = 0; i < kSwOver; ++i)
                {
                    auto& row = col.rows[i];
                    row.target = make<Pick> (pgSwitch, juce::String());
                    row.target->text = [this, sw, i] { const int t = shownOverride (sw, i).param; return t >= 0 ? targetName (t) : juce::String ("(nothing)"); };
                    row.target->build = [this] (juce::PopupMenu& m)
                    {
                        m.addItem (1, "(nothing)");
                        juce::PopupMenu macros, master;
                        for (int p : { pWeight, pSparkle, pGrit, pSize, pDecay, pMagic, pEra }) macros.addItem (p + 2, proc.info (p).name);
                        for (int p : { pTilt, pPunch, pSpace, pRoomSize, pRoomDecay, pDamp, pWidth, pOcclude, pGain, pVPitch, pVTime, pVTone, pVLevel, pVSwap, pGate, pLoop, pChoke })
                            master.addItem (p + 2, proc.info (p).name);
                        m.addSubMenu ("Macros and Era", macros);
                        m.addSubMenu ("Master, variation, holding", master);
                        for (int l = 0; l < kLayers; ++l)
                        {
                            juce::PopupMenu sub;
                            for (int k = 0; k < kLayerStride; ++k) sub.addItem (pl (l, k) + 2, proc.info (pl (l, k)).name);
                            m.addSubMenu (kRoles[l], sub);
                        }
                    };
                    row.target->picked = [this, sw, i] (int id)
                    {
                        const int param = id - 2;
                        proc.postEvent (20, (float) overrideIndex (sw, i), (float) param, param >= 0 ? proc.getParam (param) : 0.0f);     // starts at the sound's own value
                    };
                    row.value = make<Bar> (pgSwitch);
                    row.value->onChange = [this, sw, i] (float v) { const int t = shownOverride (sw, i).param; if (t >= 0) proc.postEvent (20, (float) overrideIndex (sw, i), (float) t, v); };
                }
            }
        }
        int switchState (int sw) const { return juce::jlimit (0, (int) kSwStates - 1, (int) std::lround (proc.getParam (pSwitchA + sw))); }
        int overrideIndex (int sw, int i) const { return sw * 32 + switchState (sw) * 8 + i; }
        const Override& shownOverride (int sw, int i) const { return lastView.sw.o[sw][switchState (sw)][i]; }

        // Learn: first press remembers the sound; second press turns what changed since into this state's overrides
        // (the first eight changes) and puts the sound back.
        void learnSwitch (int sw)
        {
            auto& col = swCols[sw];
            if (learning != sw)
            {
                learning = sw; learnRef = allParams(); learnState = switchState (sw);
                for (int k = 0; k < kSwitches; ++k) { swCols[k].learn->on = (k == sw); swCols[k].learn->text = k == sw ? "Store changes" : "Learn"; swCols[k].learn->repaint(); }
                hover ("Learning: now change the sound until this state is right, then press Store changes.");
                return;
            }
            const auto now = allParams();
            int n = 0;
            for (int i = 0; i < kSwOver; ++i) proc.postEvent (20, (float) (sw * 32 + learnState * 8 + i), -1.0f, 0.0f);
            for (int p = 0; p < kNumParams && n < kSwOver; ++p)
            {
                if (! isSwitchTarget (p)) continue;
                const auto& inf = proc.info (p);
                if (std::abs (now[(size_t) p] - learnRef[(size_t) p]) <= (inf.hi - inf.lo) * 1.0e-4f) continue;
                proc.postEvent (20, (float) (sw * 32 + learnState * 8 + n), (float) p, now[(size_t) p]);
                ++n;
            }
            applyVector (learnRef, [] (int p) { return isSwitchTarget (p); });
            setParam (pSwitchA + sw, (float) learnState);
            learning = -1;
            col.learn->on = false; col.learn->text = "Learn"; col.learn->repaint();
            hover (n == 0 ? juce::String ("Nothing changed: the state has no overrides now.") : juce::String (n) + " override" + (n == 1 ? "" : "s") + " stored (a state holds eight).");
        }

        //-------------------------------------------------------------------- Rack
        void buildRack()
        {
            rackHint = make<Hint> (pgRack);
            rackHint->text = "Pick one of your Summoner FX in a slot. Its controls appear here. The Rack processes the front pair only.";
            for (int s = 0; s < rack::kSlots; ++s)
            {
                auto& col = rackCols[s];
                col.entry = make<Pick> (pgRack, "Slot " + juce::String (s + 1));
                col.entry->text = [this, s] { const int e = lastView.rack.entry[s]; return e >= 0 ? juce::String (rack::entries()[e].name) : juce::String ("Empty"); };
                col.entry->build = [this, s] (juce::PopupMenu& m)
                {
                    m.addItem (1, "Empty", true, lastView.rack.entry[s] < 0);
                    m.addSeparator();
                    for (int e = 0; e < rack::kEntries; ++e)
                    {
                        const bool owned = (lastView.rackOwned & (1u << e)) != 0;
                        m.addItem (100 + e, juce::String (rack::entries()[e].name) + (owned ? "" : "  (not installed)"), owned, lastView.rack.entry[s] == e);
                    }
                };
                col.entry->picked = [this, s] (int id) { proc.postEvent (10, (float) s, id == 1 ? -1.0f : (float) (id - 100)); };
                col.preset = make<Pick> (pgRack, "Preset");
                col.preset->text = [] { return juce::String ("Load a preset..."); };
                col.preset->build = [this, s] (juce::PopupMenu& m)
                {
                    const int e = lastView.rack.entry[s];
                    if (e < 0) return;
                    const auto& list = rack::entries()[e].presets();
                    for (size_t i = 0; i < list.size(); ++i) m.addItem ((int) i + 1, list[i].name);
                };
                col.preset->picked = [this, s] (int id) { proc.postEvent (12, (float) s, (float) (id - 1)); };
                for (int i = 0; i < rack::kMaxParams; ++i)
                {
                    auto* b = make<Bar> (pgRack);
                    b->onChange = [this, s, i] (float v) { proc.postEvent (11, (float) s, (float) i, v); };
                    b->onHelp = [this] (const juce::String& h) { hover (h); };
                    col.bars[i] = b;
                }
            }
        }

        //-------------------------------------------------------------------- Render
        void buildRender()
        {
            folderBtn = make<Btn> (pgRender, juce::String());
            folderBtn->onClick = [this]
            {
                chooser = std::make_unique<juce::FileChooser> ("Where should the files go?", juce::File (opt.folder.empty() ? juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getFullPathName() : juce::String (opt.folder)));
                chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [this] (const juce::FileChooser& fc)
                {
                    const auto f = fc.getResult();
                    if (f != juce::File()) { opt.folder = f.getFullPathName().toStdString(); proc.state->state.setProperty ("renderFolder", f.getFullPathName(), nullptr); }
                });
            };
            const auto saved = proc.state->state.getProperty ("renderFolder", "").toString();
            opt.folder = saved.isNotEmpty() ? saved.toStdString() : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Conjure").getFullPathName().toStdString();
            nameTemplate = make<juce::TextEditor> (pgRender);
            soundName = make<juce::TextEditor> (pgRender);
            for (auto* t : { nameTemplate, soundName })
            {
                t->setColour (juce::TextEditor::backgroundColourId, gc::bg);
                t->setColour (juce::TextEditor::textColourId, gc::fg);
                t->setColour (juce::TextEditor::outlineColourId, gc::line);
                t->setFont (grimoire::body (14.0f));
            }
            nameTemplate->setText ("{name}_{nn}", false);
            soundName->setText ("conjure", false);
            auto knob = [this] (const char* name, float lo, float hi, float def, int dec, const char* unit, std::function<void (float)> f) -> Knob*
            {
                auto* k = make<Knob> (pgRender, juce::String (name));
                k->setRange (lo, hi, def, dec == 0 ? 1.0f : 0.1f); k->decimals = dec; k->unit = unit; k->setValue (def);
                k->onChange = std::move (f);
                return k;
            };
            knobCount = knob ("Takes", 1.0f, 64.0f, 8.0f, 0, "", [this] (float v) { opt.count = (int) v; });
            knobSeed = knob ("Start seed", 1.0f, 9999.0f, 1.0f, 0, "", [this] (float v) { opt.seed = (uint32_t) v; });
            knobPeak = knob ("Peak", -12.0f, 0.0f, -1.0f, 1, "dB", [this] (float v) { opt.peakDb = v; });
            knobTrim = knob ("Trim at", -90.0f, -30.0f, -60.0f, 0, "dB", [this] (float v) { opt.trimDb = v; });
            knobFade = knob ("Fade out", 0.0f, 300.0f, 15.0f, 0, "ms", [this] (float v) { opt.fadeMs = v; });
            auto cyc = [this] (const char* label, std::function<juce::String()> txt, std::function<void (juce::PopupMenu&)> menu, std::function<void (int)> pick) -> Pick*
            {
                auto* p = make<Pick> (pgRender, juce::String (label));
                p->text = std::move (txt); p->build = std::move (menu); p->picked = std::move (pick);
                return p;
            };
            cyc ("Sample rate", [this] { return juce::String ((int) opt.sr) + " Hz"; },
                 [this] (juce::PopupMenu& m) { m.addItem (1, "44100 Hz", true, opt.sr == 44100.0); m.addItem (2, "48000 Hz", true, opt.sr == 48000.0); m.addItem (3, "96000 Hz", true, opt.sr == 96000.0); },
                 [this] (int id) { opt.sr = id == 1 ? 44100.0 : id == 2 ? 48000.0 : 96000.0; });
            cyc ("Bit depth", [this] { return opt.bits == 32 ? juce::String ("32-bit float") : juce::String (opt.bits) + "-bit"; },
                 [this] (juce::PopupMenu& m) { m.addItem (1, "16-bit", true, opt.bits == 16); m.addItem (2, "24-bit", true, opt.bits == 24); m.addItem (3, "32-bit float", true, opt.bits == 32); },
                 [this] (int id) { opt.bits = id == 1 ? 16 : id == 2 ? 24 : 32; });
            cyc ("Channels", [this]
                 {
                     if (opt.layout == 0) return opt.stereo ? juce::String ("Stereo") : juce::String ("Mono");
                     return juce::String (opt.layout == 1 ? "5.1" : "7.1") + (opt.splitSpeakers ? ", a file per speaker" : ", one file");
                 },
                 [this] (juce::PopupMenu& m)
                 {
                     m.addItem (1, "Stereo", true, opt.layout == 0 && opt.stereo); m.addItem (2, "Mono", true, opt.layout == 0 && ! opt.stereo);
                     m.addSeparator();
                     m.addItem (3, "5.1, one file", true, opt.layout == 1 && ! opt.splitSpeakers); m.addItem (4, "5.1, a file per speaker", true, opt.layout == 1 && opt.splitSpeakers);
                     m.addItem (5, "7.1, one file", true, opt.layout == 2 && ! opt.splitSpeakers); m.addItem (6, "7.1, a file per speaker", true, opt.layout == 2 && opt.splitSpeakers);
                 },
                 [this] (int id) { opt.layout = id <= 2 ? 0 : (id <= 4 ? 1 : 2); if (id <= 2) opt.stereo = id == 1; opt.splitSpeakers = id == 4 || id == 6; });
            cyc ("Level", [this] { return opt.normalise ? juce::String ("Normalise to peak") : juce::String ("As played"); },
                 [this] (juce::PopupMenu& m) { m.addItem (1, "Normalise to peak", true, opt.normalise); m.addItem (2, "As played", true, ! opt.normalise); },
                 [this] (int id) { opt.normalise = id == 1; });
            renderBtn = make<Btn> (pgRender, juce::String ("RENDER"), true);
            renderBtn->onClick = [this] { startRender (0, 0); };
            cancelBtn = make<Btn> (pgRender, juce::String ("Cancel"));
            cancelBtn->onClick = [this] { cancelRender = true; };
            ladderLane = cyc ("Lane", [this] { return "Lane " + juce::String (ladderIndex + 1); },
                              [this] (juce::PopupMenu& m) { for (int k = 0; k < kLanes; ++k) m.addItem (k + 1, "Lane " + juce::String (k + 1), true, k == ladderIndex); },
                              [this] (int id) { ladderIndex = id - 1; });
            ladderBtn = make<Btn> (pgRender, juce::String ("RENDER LADDER"), true);
            ladderBtn->onClick = [this] { startRender (1, ladderIndex); };
            knobLoopLen = knob ("Loop length", 0.5f, 30.0f, 4.0f, 1, "s", [this] (float v) { opt.loopSeconds = v; });
            knobLoopFade = knob ("Crossfade", 10.0f, 2000.0f, 250.0f, 0, "ms", [this] (float v) { opt.loopFadeMs = v; });
            loopBtn = make<Btn> (pgRender, juce::String ("RENDER LOOP"), true);
            loopBtn->onClick = [this] { startRender (2, 0); };
            switchBtn = make<Btn> (pgRender, juce::String ("SWITCHES"), true);
            switchBtn->onClick = [this] { startRender (3, 0); };
        }

        std::string currentExtra() const
        {
            juce::MemoryBlock mb;
            proc.getStateInformation (mb);
            if (auto xml = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize()))
                return xml->getStringAttribute ("extra").toStdString();
            return {};
        }

        // kind: 0 batch, 1 ladder (of `lane`), 2 seamless loops, 3 every switch state
        void startRender (int kind, int lane)
        {
            if (running.load()) return;
            if (worker.joinable()) worker.join();
            render::Job job;
            job.params = allParams();
            job.extra = currentExtra();
            job.opt = opt;
            job.opt.count = (int) knobCount->getValue();
            job.opt.seed = (uint32_t) knobSeed->getValue();
            job.opt.name = nameTemplate->getText().toStdString();
            job.opt.soundName = soundName->getText().toStdString();
            job.opt.loopSeconds = knobLoopLen->getValue(); job.opt.loopFadeMs = knobLoopFade->getValue();
            job.opt.lfe = proc.getParam (kNumParams + 1) / 100.0;        // the kit's LFE amount
            {
                std::vector<float> fa, fm;                               // the Feed sample, if there is one
                if (proc.readMemory (fa, fm) && fm.size() >= 5 && fm[2] >= 64.0f && fa.size() >= (size_t) fm[2])
                { fa.resize ((size_t) fm[2]); job.feed = std::move (fa); job.feedSr = fm[0]; }
            }
            proc.state->state.setProperty ("renderFolder", juce::String (job.opt.folder), nullptr);
            running = true; cancelRender = false; progress = 0.0f;
            resultText = "Rendering...";
            worker = std::thread ([this, job, kind, lane]
            {
                const auto items = kind == 1 ? render::renderLadder (job, lane, &progress, &cancelRender)
                                 : kind == 2 ? render::renderLoops (job, &progress, &cancelRender)
                                 : kind == 3 ? render::renderSwitches (job, &progress, &cancelRender)
                                             : render::renderBatch (job, &progress, &cancelRender);
                static const char* const what[4] = { " (manifest.csv)", " (ladder json)", " (seamless, with loop markers)", " (switches json)" };
                juce::String t;
                if (items.empty()) t = cancelRender.load() ? "Cancelled." : (kind == 3 ? "Nothing was rendered: no switch has overrides (Switch page)."
                                                                                       : "Nothing was rendered (is the sound silent, or the folder not writable?).");
                else t = juce::String ((int) items.size()) + " sound" + (items.size() == 1 ? "" : "s") + " written to " + juce::String (job.opt.folder) + what[kind];
                {
                    const juce::SpinLock::ScopedLockType lock (resultLock);
                    pendingResult = t;
                }
                running = false;
            });
        }

        //======================================================================
        void showPage (int p)
        {
            page = p;
            for (int i = 0; i < kPages; ++i)
                for (auto* c : groups[(size_t) i]) c->setVisible (i == p);
            for (auto* c : always) c->setVisible (true);
            for (int i = 0; i < kPages; ++i) tabs[(size_t) i]->on = (i == p);
            layout();
            refreshAll();
            if (haveView) timerCallback();
            repaint();
        }

        void resized() override { layout(); }

        static juce::Rectangle<int> cell (juce::Rectangle<int> area, int cols, int i, int rows = 1, int row = 0)
        {
            const int w = area.getWidth() / cols, h = area.getHeight() / rows;
            return { area.getX() + (i % cols) * w, area.getY() + row * h, w, h };
        }

        void layout()
        {
            ambient.setBounds (0, 0, kW, kH);
            // header
            headerWidgets[1]->setBounds (330, 18, 404, 34);
            headerWidgets[0]->setBounds (334, 18, 34, 34);
            headerWidgets[2]->setBounds (696, 18, 34, 34);
            headerWidgets[3]->setBounds (752, 18, 82, 34);
            headerWidgets[4]->setBounds (842, 18, 82, 34);   // Play: on every page
            for (int i = 0, x = 24; i < kPages; ++i)
            {
                const int w = Tab::widthFor (kPageNames[i]);
                tabs[(size_t) i]->setBounds (x, 76, w, 32);
                x += w;
            }

            if (page == 0)
            {
                seal->setBounds (Seal::ox, Seal::oy, Seal::sw, Seal::sh);
                events->setBounds (26, 148, 184, 264);
                eraChips->setBounds (26, 448, 184, 62);
                modeChips->setBounds (830, 512, 184, 28);
                const int mp[6] = { pWeight, pSparkle, pGrit, pSize, pDecay, pMagic };
                const int ma[6] = { pTilt, pPunch, pSpace, pWidth, pOcclude, pGain };
                for (auto& b : binds)
                {
                    if (b.knob != nullptr)
                        for (int i = 0; i < 6; ++i)
                            if (b.param == mp[i]) { const auto n = Seal::nodePos (i); b.knob->setBounds ((int) n.x - 60, (int) n.y - 34, 120, 100); }
                    if (b.bar != nullptr)
                        for (int i = 0; i < 6; ++i)
                            if (b.param == ma[i]) b.bar->setBounds (130 + i * 148 - 5, 556, 138, 32);
                }
                keys->setBounds (26, 610, 988, 58);
                nameBox->setBounds (830, 148, 184, 34);
                summonButtons[0]->setBounds (830, 192, 184, 32);         // Cast
                humBtn->setBounds (830, 230, 184, 32);
                runeBox->setBounds (830, 304, 184, 84);
                summonButtons[2]->setBounds (830, 396, 58, 28);          // Copy
                summonButtons[3]->setBounds (893, 396, 58, 28);          // Load
                summonButtons[1]->setBounds (956, 396, 58, 28);          // Make
                readout->setBounds (830, 460, 184, 20);
            }
            else if (page == 1)
            {
                for (int i = 0; i < (int) layerTabs.size(); ++i)
                {
                    layerTabs[(size_t) i]->setBounds (20 + i * 130, 120, 94, 30);
                    layerPlay[(size_t) i]->setBounds (20 + i * 130 + 96, 120, 28, 30);   // plays this layer alone
                }
                layerGen->setBounds (548, 118, 180, 34);
                layerKey->setBounds (736, 120, 100, 30);
                feedRec->setBounds (844, 120, 80, 30);
                feedLoad->setBounds (930, 120, 90, 30);
                const juce::Rectangle<int> row1 (20, 160, 1000, 90), row2 (20, 252, 1000, 90);
                for (int i = 0; i < 8; ++i) layerKnobs[(size_t) i].knob->setBounds (cell (row1, 8, i).reduced (13, 0));
                for (int i = 0; i < 3; ++i) layerKnobs[(size_t) (8 + i)].knob->setBounds (cell (row2, 8, i).reduced (13, 0));      // pitch, pitch env, env time
                layerFType->setBounds (cell (row2, 8, 3).reduced (6, 22));
                for (int i = 0; i < 4; ++i) layerKnobs[(size_t) (11 + i)].knob->setBounds (cell (row2, 8, 4 + i).reduced (13, 0));  // cutoff, resonance, filter env, depth
                for (int s = 0; s < kFx; ++s)
                {
                    const int y = 380 + s * 66;
                    fxPick[s]->setBounds (20, y, 220, 40);
                    fxBars[s][0]->setBounds (260, y + 6, 235, 28);
                    fxBars[s][1]->setBounds (505, y + 6, 235, 28);
                    fxBars[s][2]->setBounds (750, y + 6, 235, 28);
                }
            }
            else if (page == 2)
            {
                int i = 0;
                for (auto& b : binds)
                {
                    if (b.knob != nullptr && (b.param == pVPitch || b.param == pVTime || b.param == pVTone || b.param == pVLevel || b.param == pVSwap))
                        b.knob->setBounds (cell (juce::Rectangle<int> (20, 144, 1000, 112), 5, i++).reduced (45, 0));
                }
                for (auto& b : binds)
                {
                    if (b.pick != nullptr && b.param == pTakeMode) b.pick->setBounds (30, 290, 220, 44);
                    if (b.knob != nullptr && b.param == pTakes) b.knob->setBounds (290, 270, 90, 88);
                    if (b.knob != nullptr && b.param == pTake) b.knob->setBounds (400, 270, 90, 88);
                    if (b.btn != nullptr && b.param == pGate) b.btn->setBounds (510, 280, 130, 30);
                    if (b.btn != nullptr && b.param == pLoop) b.btn->setBounds (510, 318, 130, 30);
                    if (b.btn != nullptr && b.param == pLive) b.btn->setBounds (650, 280, 130, 30);
                    if (b.knob != nullptr && b.param == pChoke) b.knob->setBounds (800, 270, 90, 88);
                    if (b.knob != nullptr && b.param == pTrigVel) b.knob->setBounds (900, 270, 100, 88);
                    if (b.pick != nullptr && b.param == pRepeat) b.pick->setBounds (30, 424, 150, 44);
                    if (b.knob != nullptr && b.param == pRepRate) b.knob->setBounds (200, 408, 90, 88);
                    if (b.pick != nullptr && b.param == pRepDiv) b.pick->setBounds (300, 424, 90, 44);
                    if (b.knob != nullptr && b.param == pRepJitter) b.knob->setBounds (400, 408, 90, 88);
                    if (b.btn != nullptr && b.param == pAudioTrig) b.btn->setBounds (540, 430, 150, 32);
                    if (b.knob != nullptr && b.param == pTrigThresh) b.knob->setBounds (710, 408, 90, 88);
                }
            }
            else if (page == 3)
            {
                evolveButtons[0]->setBounds (20, 122, 170, 40);
                evolveButtons[1]->setBounds (200, 122, 110, 40);
                for (int i = 0; i < 8; ++i)
                {
                    auto c = cell (juce::Rectangle<int> (20, 174, 1000, 420), 4, i, 2, i / 4);
                    tiles[(size_t) i]->setBounds (c.reduced (6));
                }
            }
            else if (page == 4)
            {
                chainMinus->setBounds (20, 162, 40, 30);
                chainPlus->setBounds (66, 162, 40, 30);
                chainWhich->setBounds (130, 158, 420, 38);
                for (int i = 0; i < kChainMax; ++i)
                {
                    const int y = 200 + i * 94;
                    auto& r = chainRows[i];
                    r.pick->setBounds (20, y + 22, 300, 40);
                    r.delay->setBounds (350, y, 90, 88);
                    r.semis->setBounds (460, y, 90, 88);
                    r.gain->setBounds (570, y, 90, 88);
                    r.chance->setBounds (680, y, 90, 88);
                }
            }
            else if (page == 5)
            {
                for (int k = 0; k < kLanes; ++k) laneKnobs[(size_t) k]->setBounds (cell (juce::Rectangle<int> (20, 140, 1000, 92), 8, k).reduced (17, 0));
                addRoute->setBounds (880, 230, 120, 24);
                routeHint->setBounds (20, 330, 1000, 120);
                for (int i = 0; i < kRoutes; ++i)
                {
                    const int y = 262 + i * 25;
                    auto& r = routeRows[i];
                    r.lane->setBounds (20, y, 90, 23);
                    r.target->setBounds (116, y, 330, 23);
                    r.lo->setBounds (454, y, 170, 23);
                    r.hi->setBounds (632, y, 170, 23);
                    r.curve->setBounds (810, y, 130, 23);
                    r.remove->setBounds (948, y, 40, 23);
                }
            }
            else if (page == pgMod)
            {
                modHint->setBounds (20, 330, 1000, 120);
                for (auto& b : binds)
                {
                    if (b.knob != nullptr && b.param == pLfo1Rate) b.knob->setBounds (30, 140, 90, 88);
                    if (b.pick != nullptr && b.param == pLfo1Shape) b.pick->setBounds (126, 160, 120, 44);
                    if (b.knob != nullptr && b.param == pLfo2Rate) b.knob->setBounds (266, 140, 90, 88);
                    if (b.pick != nullptr && b.param == pLfo2Shape) b.pick->setBounds (362, 160, 120, 44);
                }
                addMod->setBounds (880, 242, 120, 24);
                for (int i = 0; i < kMods; ++i)
                {
                    const int y = 276 + i * 34;
                    auto& r = modRows[i];
                    r.source->setBounds (20, y, 130, 28);
                    r.target->setBounds (158, y, 330, 28);
                    r.amount->setBounds (498, y, 290, 28);
                    r.curve->setBounds (798, y, 140, 28);
                    r.remove->setBounds (948, y, 40, 28);
                }
            }
            else if (page == pgSwitch)
            {
                for (int sw = 0; sw < kSwitches; ++sw)
                {
                    auto& c = swCols[sw];
                    const int x = 20 + sw * 505;
                    c.names->setBounds (x, 144, 200, 40);
                    c.learn->setBounds (x + 350, 148, 130, 32);
                    for (int st = 0; st < kSwStates; ++st) c.state[st]->setBounds (x + st * 121, 194, 116, 30);
                    for (int i = 0; i < kSwOver; ++i)
                    {
                        c.rows[i].target->setBounds (x, 236 + i * 39, 250, 32);
                        c.rows[i].value->setBounds (x + 258, 236 + i * 39, 222, 32);
                    }
                }
            }
            else if (page == pgRack)
            {
                rackHint->setBounds (20, 280, 1000, 120);
                for (int s = 0; s < rack::kSlots; ++s)
                {
                    auto& c = rackCols[s];
                    const int x = 20 + s * 340;
                    c.entry->setBounds (x, 118, 320, 38);
                    c.preset->setBounds (x, 160, 320, 32);
                    for (int i = 0; i < rack::kMaxParams; ++i) c.bars[i]->setBounds (x, 198 + i * 15, 320, 14);
                }
            }
            else if (page == pgRender)
            {
                folderBtn->setBounds (20, 146, 960, 30);
                nameTemplate->setBounds (20, 188, 400, 28);
                soundName->setBounds (440, 188, 300, 28);
                knobCount->setBounds (cell (juce::Rectangle<int> (20, 226, 1000, 92), 5, 0).reduced (20, 0));
                knobSeed->setBounds (cell (juce::Rectangle<int> (20, 226, 1000, 92), 5, 1).reduced (20, 0));
                knobPeak->setBounds (cell (juce::Rectangle<int> (20, 226, 1000, 92), 5, 2).reduced (20, 0));
                knobTrim->setBounds (cell (juce::Rectangle<int> (20, 226, 1000, 92), 5, 3).reduced (20, 0));
                knobFade->setBounds (cell (juce::Rectangle<int> (20, 226, 1000, 92), 5, 4).reduced (20, 0));
                int pi = 0;
                for (auto* c : groups[pgRender])
                    if (auto* p = dynamic_cast<Pick*> (c))
                    {
                        if (p == ladderLane) continue;
                        p->setBounds (20 + pi * 245, 330, 230, 40); ++pi;
                    }
                renderBtn->setBounds (20, 384, 230, 44);
                cancelBtn->setBounds (262, 384, 110, 44);
                ladderLane->setBounds (20, 506, 200, 40);
                ladderBtn->setBounds (232, 502, 250, 44);
                knobLoopLen->setBounds (530, 488, 90, 88);
                knobLoopFade->setBounds (626, 488, 90, 88);
                loopBtn->setBounds (730, 502, 150, 44);
                switchBtn->setBounds (890, 502, 110, 44);
            }
            repaint();
        }

        //======================================================================
        void refreshAll()
        {
            for (auto& b : binds)
            {
                const float v = proc.getParam (b.param);
                if (b.knob != nullptr && ! b.knob->isDragging()) { b.knob->setValue (v); if (b.param >= kGlobal) b.knob->label = layerLabel (b.param); b.knob->help = proc.paramHelp (b.param); }
                if (b.bar != nullptr) { b.bar->setValue (v); if (b.param >= kGlobal) b.bar->label = layerLabel (b.param); }
                if (b.pick != nullptr) b.pick->repaint();
                if (b.btn != nullptr) { b.btn->on = v > 0.5f; if (b.param >= kGlobal) b.btn->text = "Key follow"; b.btn->repaint(); }
            }
            if (page == 1) { for (auto& lk : layerKnobs) lk.knob->repaint(); }
        }

        // a short label for a layer parameter: the name without the role prefix
        juce::String layerLabel (int param) const
        {
            auto n = juce::String (proc.info (param).name);
            const auto role = juce::String (kRoles[layer]) + " ";
            if (n.startsWith (role)) n = n.fromFirstOccurrenceOf (role, false, false);
            if (n.startsWith ("FX")) n = n.fromFirstOccurrenceOf (" ", false, false);
            return n;
        }

        juce::String statusText() const
        {
            if (proc.isRecording())
                return "Recording... " + juce::String (proc.recordedSeconds(), 1) + (recFor == 2 ? " s. Make your sound, then press Stop (the first 6 seconds are kept)." : " s. Hum, sing or tap, then press Stop.");
            if (! haveView) return "Press SUMMON, or play a key.";
            return "voices " + juce::String (lastView.voices) + "    take " + juce::String (lastView.take) + "    seed " + juce::String ((juce::int64) lastView.seed)
                   + (lastView.loopOn ? "    LOOP playing (same key or SUMMON stops it)" : "") + (lastView.surround ? "    surround" : "")
                   + (lastView.feedSeconds > 0.0f ? "    your sample: " + juce::String (lastView.feedSeconds, 1) + " s" : juce::String())
                   + (proc.getParam (pMode) > 0.5f ? "    Kit mode: keys " + juce::String ((int) proc.getParam (pKitLow)) + "-" + juce::String ((int) proc.getParam (pKitLow) + 15) : juce::String());
        }

        void timerCallback() override
        {
            haveView = proc.copyView (lastView) || haveView;
            if (! proc.isRecording())      // the buffer filled up
            {
                if (recFor == 1) finishHum();
                else if (recFor == 2) finishFeedRecord();
            }
            if (seal != nullptr) seal->loopOn = haveView && lastView.loopOn;
            if (juce::SpinLock::ScopedTryLockType l (resultLock); l.isLocked() && pendingResult.isNotEmpty())
            {
                resultText = pendingResult; pendingResult = {};
                hover (resultText);
            }
            refreshAll();
            if (presetPick != nullptr && presetPick->text)   // the preset name always shows the current sound (it used to go stale)
            {
                const auto t = presetPick->text();
                if (t != lastPresetText) { lastPresetText = t; presetPick->repaint(); if (auto* par = presetPick->getParentComponent()) par->repaint (presetPick->getBounds()); }
            }
            if (page == 0) { eraChips->repaint(); modeChips->repaint(); events->repaint(); }
            if (haveView)
            {
                if (readout != nullptr) readout->set ("take " + juce::String (lastView.take) + "    voices " + juce::String (lastView.voices) + "    seed " + juce::String ((int) lastView.seed));
                keys->kit = proc.getParam (pMode) > 0.5f;
                keys->kitLow = (int) std::lround (proc.getParam (pKitLow));
            }
            // pages fed by the engine's state
            if (page == 4 && haveView)
            {
                chainWhich->repaint();
                for (int i = 0; i < kChainMax; ++i)
                {
                    auto& r = chainRows[i];
                    const bool live = i < chainLength();
                    for (auto* c : { (juce::Component*) r.pick, (juce::Component*) r.delay, (juce::Component*) r.semis, (juce::Component*) r.gain, (juce::Component*) r.chance })
                        c->setAlpha (live ? 1.0f : 0.4f);
                    const ChainStep& cs = chainStepShown (i);
                    if (! r.delay->isDragging()) r.delay->setValue (cs.delayMs);
                    if (! r.semis->isDragging()) r.semis->setValue (cs.semis);
                    if (! r.gain->isDragging()) r.gain->setValue (cs.gainDb);
                    if (! r.chance->isDragging()) r.chance->setValue (cs.chance);
                    r.pick->repaint();
                }
            }
            if (page == 5 && haveView)
            {
                for (int k = 0; k < kLanes; ++k) laneKnobs[(size_t) k]->label = laneName (k);
                for (int i = 0; i < kRoutes; ++i)
                {
                    auto& r = routeRows[i];
                    const bool live = i < lastView.routeN;
                    for (auto* c : { (juce::Component*) r.lane, (juce::Component*) r.target, (juce::Component*) r.lo, (juce::Component*) r.hi, (juce::Component*) r.curve, (juce::Component*) r.remove })
                        c->setVisible (live && page == 5);
                    if (live)
                    {
                        r.lo->setValue (lastView.route[i].lo); r.hi->setValue (lastView.route[i].hi);
                        r.lane->repaint(); r.target->repaint(); r.curve->repaint();
                    }
                }
                addRoute->setVisible (lastView.routeN < kRoutes);
            }
            if (page == pgMod && haveView)
            {
                for (int i = 0; i < kMods; ++i)
                {
                    auto& r = modRows[i];
                    const bool live = i < lastView.mods.n;
                    for (auto* c : { (juce::Component*) r.source, (juce::Component*) r.target, (juce::Component*) r.amount, (juce::Component*) r.curve, (juce::Component*) r.remove })
                        c->setVisible (live && page == pgMod);
                    if (live)
                    {
                        r.amount->setValue (lastView.mods.m[i].amount * 100.0f);
                        r.source->repaint(); r.target->repaint(); r.curve->repaint();
                    }
                }
                addMod->setVisible (lastView.mods.n < kMods);
                repaint (530, 140, 500, 90);
            }
            if (page == pgSwitch && haveView)
            {
                for (int sw = 0; sw < kSwitches; ++sw)
                {
                    auto& c = swCols[sw];
                    const int cur = switchState (sw), set = lastView.sw.set[sw];
                    c.names->repaint();
                    for (int st = 0; st < kSwStates; ++st)
                    {
                        const auto name = juce::String (switchStateName (set, st));
                        if (c.state[st]->text != name || c.state[st]->on != (st == cur)) { c.state[st]->text = name; c.state[st]->on = (st == cur); c.state[st]->repaint(); }
                    }
                    for (int i = 0; i < kSwOver; ++i)
                    {
                        auto& r = c.rows[i];
                        const Override& o = shownOverride (sw, i);
                        r.target->repaint();
                        r.value->setVisible (o.param >= 0);
                        if (o.param < 0) continue;
                        const auto& inf = proc.info (o.param);
                        r.value->label = {}; r.value->unit = inf.unit; r.value->decimals = inf.decimals; r.value->signedShow = inf.signedDisplay;
                        r.value->toggle = inf.kind == 1;
                        r.value->choices.clear();
                        if (inf.kind == 2) for (int k = 0; k < inf.numChoices; ++k) r.value->choices.add (inf.choices[k]);
                        r.value->setRange (inf.lo, inf.hi, inf.def, inf.step >= 1.0f ? 1.0f : 0.01f, inf.skewCentre);
                        r.value->setValue (o.value);
                        r.value->repaint();
                    }
                }
            }
            if (page == 5 && haveView) routeHint->setVisible (lastView.routeN == 0);
            if (page == pgMod && haveView) modHint->setVisible (lastView.mods.n == 0);
            if (page == pgRack && haveView)
            {
                bool anyRack = false;
                for (int s = 0; s < rack::kSlots; ++s) anyRack = anyRack || lastView.rack.entry[s] >= 0;
                rackHint->setVisible (! anyRack);
                for (int s = 0; s < rack::kSlots; ++s)
                {
                    auto& c = rackCols[s];
                    const int e = lastView.rack.entry[s];
                    c.entry->repaint();
                    c.preset->setVisible (e >= 0);
                    for (int i = 0; i < rack::kMaxParams; ++i)
                    {
                        auto* b = c.bars[i];
                        const bool used = e >= 0 && i < rack::entries()[e].numParams;
                        b->setVisible (used);
                        if (! used) continue;
                        const auto& inf = rack::entries()[e].params[i];
                        b->label = inf.name; b->unit = inf.unit; b->decimals = inf.decimals; b->signedShow = inf.signedDisplay;
                        b->toggle = inf.kind == 1;
                        b->choices.clear();
                        if (inf.kind == 2) for (int k = 0; k < inf.numChoices; ++k) b->choices.add (inf.choices[k]);
                        b->setRange (inf.lo, inf.hi, inf.def, inf.step >= 1.0f ? 1.0f : 0.01f, inf.skewCentre);
                        b->setValue (lastView.rack.v[s][i]);
                    }
                }
            }
            if (page == pgRender)
            {
                folderBtn->text = "Folder: " + juce::String (opt.folder);
                for (auto* b : { renderBtn, ladderBtn, loopBtn, switchBtn }) { b->setEnabled (! running.load()); b->setAlpha (running.load() ? 0.4f : 1.0f); }
                cancelBtn->setVisible (running.load());
                repaint (20, 430, 960, 20);
            }
            repaint (0, kH - 30, kW, 30);
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            // right-click a lane's name to rename it
            if (page == 5 && e.mods.isRightButtonDown())
                for (int k = 0; k < kLanes; ++k)
                    if (laneKnobs[(size_t) k]->getBounds().contains (e.getPosition()))
                    {
                        auto* aw = new juce::AlertWindow ("Rename lane", "Name this lane (Speed, Health, Distance...):", juce::MessageBoxIconType::NoIcon);
                        aw->addTextEditor ("name", laneName (k));
                        aw->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
                        aw->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
                        aw->enterModalState (true, juce::ModalCallbackFunction::create ([this, aw, k] (int r)
                        {
                            if (r == 1) proc.state->state.setProperty ("laneName" + juce::String (k + 1), aw->getTextEditorContents ("name"), nullptr);
                        }), true);
                        return;
                    }
        }

        //======================================================================
        ConjureProcessor& proc;
        int page = 0, layer = 1;
        juce::OwnedArray<juce::Component> owned;
        std::vector<std::vector<juce::Component*>> groups;
        std::vector<juce::Component*> always;
        std::vector<Bind> binds;
        std::vector<Btn*> tabs;
        std::vector<juce::Component*> headerWidgets;
        std::vector<Btn*> layerPlay;
        Pick* presetPick = nullptr;
        juce::String lastPresetText;

        Dsp::View lastView {};
        bool haveView = false;
        juce::String helpText;

        // Summon
        Seal* seal = nullptr;
        EventCards* events = nullptr;
        Chips *eraChips = nullptr, *modeChips = nullptr;
        Readout* readout = nullptr;
        Hint *routeHint = nullptr, *modHint = nullptr, *rackHint = nullptr;
        Keyboard* keys = nullptr;
        juce::TextEditor *nameBox = nullptr, *runeBox = nullptr;
        std::vector<Btn*> summonButtons;
        Btn* humBtn = nullptr;
        int recFor = 0;                       // who is recording the input: 0 nobody, 1 Hum, 2 the Feed sample
        // Layers
        Btn *feedRec = nullptr, *feedLoad = nullptr;
        std::vector<Btn*> layerTabs;
        struct LK { Knob* knob; int local; };
        std::vector<LK> layerKnobs;
        Pick *layerGen = nullptr, *layerFType = nullptr;
        Btn* layerKey = nullptr;
        Pick* fxPick[kFx] = {};
        Bar* fxBars[kFx][3] = {};
        // Evolve
        Btn* evolveBtn = nullptr;
        std::vector<Btn*> evolveButtons;
        std::vector<Tile*> tiles;
        std::vector<std::vector<float>> kids;
        int pinned = -1;
        std::unique_ptr<Engine> evoEngine;
        // Chain
        Btn *chainMinus = nullptr, *chainPlus = nullptr;
        Pick* chainWhich = nullptr;
        int chainKey = -1;                    // -1: the Chromatic chain; 0..15: that kit key's chain
        struct ChainRow { Pick* pick; Knob *delay, *semis, *gain, *chance; } chainRows[kChainMax] = {};
        // RTPC
        std::vector<Knob*> laneKnobs;
        Btn* addRoute = nullptr;
        struct RouteRow { Pick *lane, *target, *curve; Bar *lo, *hi; Btn* remove; } routeRows[kRoutes] = {};
        // Mod
        Btn* addMod = nullptr;
        struct ModRow { Pick *source, *target, *curve; Bar* amount; Btn* remove; } modRows[kMods] = {};
        // Switch
        struct SwRow { Pick* target; Bar* value; };
        struct SwCol { Pick* names; Btn* state[kSwStates]; Btn* learn; SwRow rows[kSwOver]; } swCols[kSwitches] = {};
        int learning = -1, learnState = 0;
        std::vector<float> learnRef;
        // Rack
        struct RackCol { Pick *entry, *preset; Bar* bars[rack::kMaxParams]; } rackCols[rack::kSlots] = {};
        // Render
        render::Options opt;
        Btn *folderBtn = nullptr, *renderBtn = nullptr, *cancelBtn = nullptr, *ladderBtn = nullptr, *loopBtn = nullptr, *switchBtn = nullptr;
        Knob *knobLoopLen = nullptr, *knobLoopFade = nullptr;
        juce::TextEditor *nameTemplate = nullptr, *soundName = nullptr;
        Knob *knobCount = nullptr, *knobSeed = nullptr, *knobPeak = nullptr, *knobTrim = nullptr, *knobFade = nullptr;
        Pick* ladderLane = nullptr;
        int ladderIndex = 0;
        std::unique_ptr<juce::FileChooser> chooser;
        std::thread worker;
        std::atomic<bool> running { false }, cancelRender { false };
        std::atomic<float> progress { 0.0f };
        juce::SpinLock resultLock;
        juce::String pendingResult, resultText;

        skin::TextLnF textLnF;
        sk::motion::Ambient ambient { [] { return gc::ember; }, {}, [] { return gc::fg; } };

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Content)
    };

    //==========================================================================
    class ConjureEditor : public juce::AudioProcessorEditor
    {
    public:
        explicit ConjureEditor (ConjureProcessor& p) : AudioProcessorEditor (p), content (p), proc (p)
        {
            addAndMakeVisible (content);
            setResizable (true, true);
            setResizeLimits (kW * 6 / 10, kH * 6 / 10, kW * 2, kH * 2);
            getConstrainer()->setFixedAspectRatio ((double) kW / (double) kH);
            const float s = juce::jlimit (0.6f, 2.0f, proc.uiScale);
            setSize (juce::roundToInt ((float) kW * s), juce::roundToInt ((float) kH * s));
        }

        void resized() override
        {
            const float s = (float) getWidth() / (float) kW;
            content.setBounds (0, 0, kW, kH);
            content.setTransform (juce::AffineTransform::scale (s));
            proc.uiScale = s;
        }

    private:
        brand::Hook brandHook { *this };
        Content content;
        ConjureProcessor& proc;
    };
}

juce::AudioProcessorEditor* ConjureTraits::createEditor (sk::SkProcessorBase& p)
{
    return new ConjureEditor (static_cast<ConjureProcessor&> (p));
}
