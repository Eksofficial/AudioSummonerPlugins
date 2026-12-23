#include "LootEditor.h"
#include <algorithm>
#include <cmath>

using namespace lot;

namespace
{
    struct KindLook { juce::Colour accent, hi, second, glow; };

    KindLook kindLook (int k)
    {
        static const KindLook l[8] = {
            { juce::Colour (0xffeab63a), juce::Colour (0xffffdf85), juce::Colour (0xffffe9b0), juce::Colour (0xff2b2008) },   // Coin: gold and cream
            { juce::Colour (0xff4fd3ff), juce::Colour (0xff9fe8ff), juce::Colour (0xffb78cff), juce::Colour (0xff0d2233) },   // Gem: cyan and violet
            { juce::Colour (0xff3fd69a), juce::Colour (0xff8cf0c4), juce::Colour (0xffd8f06a), juce::Colour (0xff0b2a1f) },   // Level Up: emerald and lime
            { juce::Colour (0xff8fb2e0), juce::Colour (0xffc7dcf5), juce::Colour (0xff6f8fff), juce::Colour (0xff141e2c) },   // Menu: silver-blue
            { juce::Colour (0xffff4fc8), juce::Colour (0xffff9be0), juce::Colour (0xffff9a3c), juce::Colour (0xff2e0f2a) },   // Power-Up: magenta and orange
            { juce::Colour (0xffff7fa0), juce::Colour (0xffffb5c8), juce::Colour (0xff7fe8b4), juce::Colour (0xff2e1119) },   // Heal: rose and mint
            { juce::Colour (0xffffb23a), juce::Colour (0xffffd88a), juce::Colour (0xff2fd1c0), juce::Colour (0xff2a1d08) },   // Unlock: amber and teal
            { juce::Colour (0xffff4b3e), juce::Colour (0xffff9a6b), juce::Colour (0xffff8a2a), juce::Colour (0xff2e0f0c) } }; // Error: red and orange
        return l[juce::jlimit (0, 7, k)];
    }

    int kindIndex (float v) { return juce::jlimit (0, 7, (int) std::lround (v)); }

    juce::Colour rarityColour (int r)
    {
        const juce::Colour c[6] = { juce::Colour (0xffb9b4aa), juce::Colour (0xff62d36e), juce::Colour (0xff4f9dff),
                                    juce::Colour (0xffb763ff), juce::Colour (0xffffa63a), juce::Colour (0xffff4d66) };
        return c[juce::jlimit (0, 5, r)];
    }

    // a thin red-ish and cyan-ish ghost either side of a stroke: a cheap chromatic aberration
    const juce::Colour kWarmGhost (0xffff4d66), kCoolGhost (0xff35d2ff);
    constexpr float kGhostA = 0.2f;

    // the mark beside the title: a faceted gem
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        juce::Path p;
        p.startNewSubPath (r.getX() + 2.0f, r.getY() + 5.0f);
        p.lineTo (r.getCentreX() - 3.0f, r.getY() + 1.0f); p.lineTo (r.getCentreX() + 3.0f, r.getY() + 1.0f);
        p.lineTo (r.getRight() - 2.0f, r.getY() + 5.0f); p.lineTo (r.getCentreX(), r.getBottom() - 1.0f); p.closeSubPath();
        g.strokePath (p, juce::PathStrokeType (1.5f));
        g.drawLine (r.getX() + 2.0f, r.getY() + 5.0f, r.getRight() - 2.0f, r.getY() + 5.0f, 1.0f);
    }

    const char* const kAbout =
        "Loot turns any short sound into a pickup, a level-up, a menu blip, a power-up, a heal, an unlock or an error. It plays your sound (or a built-in tink) up a pattern of notes, with a chime, sparkle and shine layered on, a thump under it, and an 8-bit mode.\n\n"
        "Choose the Kind at the top: it sets the pattern and the colour of the window. Under it, the Rarity runs from Common to Mythic: the higher, the further the pattern climbs and the bigger it gets. Drag between two gems to stop between them. Legendary lands on a chord; Mythic lands twice, and its last notes answer an octave up.\n\n"
        "Click the card or press PLAY to hear it. PLAY always gives the same take, the one you drag out; ANOTHER TAKE rolls a new one.\n\n"
        "Layers: each has a level, and can be your own sound. ARM, then hit the input to record it; LOAD a file, or drop one on the row; RESET goes back to the built-in one. A file dropped anywhere else becomes Your Sound.\n\n"
        "Flavour is what has touched the loot. The dials set the key (Root), the time between notes (Step), Thump, 8-Bit, Width and Loot Level.\n\n"
        "Drag out this loot, all six rarities of it, or eight takes. For the last two, point at the scroll for a moment while the files are made.\n\n"
        "In the gear: light mode, Trigger (the Play button, or each hit on the input), Dry Input, Ceiling and the lock. Presets leave Trigger, Dry Input, Ceiling and Loot Level as you set them. Undo (Ctrl/Cmd + Z) also brings back a sound you replaced.";

    //==========================================================================
    void drawKindIcon (juce::Graphics& g, int kind, juce::Rectangle<float> r, juce::Colour c)
    {
        const auto ctr = r.getCentre();
        const float s = r.getWidth() * 0.5f;
        g.setColour (c);
        switch (kind)
        {
            case 0:   // coin
                g.fillEllipse (r.reduced (s * 0.15f));
                g.setColour (c.darker (0.6f));
                g.drawEllipse (r.reduced (s * 0.32f), 2.0f);
                g.fillRect (ctr.x - 2.0f, ctr.y - s * 0.4f, 4.0f, s * 0.8f);
                break;
            case 1:   // gem
            {
                juce::Path p;
                p.startNewSubPath (ctr.x - s * 0.7f, ctr.y - s * 0.2f); p.lineTo (ctr.x - s * 0.4f, ctr.y - s * 0.7f);
                p.lineTo (ctr.x + s * 0.4f, ctr.y - s * 0.7f); p.lineTo (ctr.x + s * 0.7f, ctr.y - s * 0.2f);
                p.lineTo (ctr.x, ctr.y + s * 0.8f); p.closeSubPath();
                g.fillPath (p);
                g.setColour (c.darker (0.6f));
                g.drawLine (ctr.x - s * 0.7f, ctr.y - s * 0.2f, ctr.x + s * 0.7f, ctr.y - s * 0.2f, 1.6f);
                g.drawLine (ctr.x - s * 0.2f, ctr.y - s * 0.7f, ctr.x - s * 0.35f, ctr.y - s * 0.2f, 1.2f);
                g.drawLine (ctr.x + s * 0.2f, ctr.y - s * 0.7f, ctr.x + s * 0.35f, ctr.y - s * 0.2f, 1.2f);
                break;
            }
            case 2:   // level up: an arrow climbing over a star
            {
                juce::Path a;
                a.addArrow (juce::Line<float> (ctr.x, ctr.y + s * 0.7f, ctr.x, ctr.y - s * 0.75f), s * 0.3f, s * 0.8f, s * 0.6f);
                g.fillPath (a);
                grimoire::star (g, ctr.x + s * 0.55f, ctr.y + s * 0.45f, s * 0.3f, c);
                break;
            }
            case 3:   // menu: a pointer
            {
                juce::Path p;
                p.addTriangle (ctr.x - s * 0.45f, ctr.y - s * 0.6f, ctr.x - s * 0.45f, ctr.y + s * 0.6f, ctr.x + s * 0.6f, ctr.y);
                g.fillPath (p);
                break;
            }
            case 4:   // power-up: a bolt
            {
                juce::Path b;
                b.startNewSubPath (ctr.x + s * 0.1f, ctr.y - s * 0.8f); b.lineTo (ctr.x - s * 0.45f, ctr.y + s * 0.1f);
                b.lineTo (ctr.x - s * 0.02f, ctr.y + s * 0.1f); b.lineTo (ctr.x - s * 0.15f, ctr.y + s * 0.85f);
                b.lineTo (ctr.x + s * 0.45f, ctr.y - s * 0.12f); b.lineTo (ctr.x + s * 0.02f, ctr.y - s * 0.12f); b.closeSubPath();
                g.fillPath (b);
                break;
            }
            case 5:   // heal: a flask
            {
                juce::Path f;
                f.addRectangle (ctr.x - s * 0.15f, ctr.y - s * 0.75f, s * 0.3f, s * 0.4f);
                f.addEllipse (ctr.x - s * 0.55f, ctr.y - s * 0.4f, s * 1.1f, s * 1.1f);
                g.fillPath (f);
                g.setColour (c.darker (0.6f));
                g.fillRect (ctr.x - s * 0.08f, ctr.y - s * 0.05f, s * 0.16f, s * 0.5f);
                g.fillRect (ctr.x - s * 0.25f, ctr.y + s * 0.12f, s * 0.5f, s * 0.16f);
                break;
            }
            case 6:   // unlock: a key
                g.drawEllipse (ctr.x - s * 0.7f, ctr.y - s * 0.3f, s * 0.6f, s * 0.6f, s * 0.14f);
                g.fillRect (ctr.x - s * 0.1f, ctr.y - s * 0.07f, s * 0.8f, s * 0.14f);
                g.fillRect (ctr.x + s * 0.45f, ctr.y, s * 0.12f, s * 0.3f);
                g.fillRect (ctr.x + s * 0.2f, ctr.y, s * 0.12f, s * 0.22f);
                break;
            default:  // error: a cross
                g.drawEllipse (r.reduced (s * 0.15f), s * 0.12f);
                g.drawLine (ctr.x - s * 0.35f, ctr.y - s * 0.35f, ctr.x + s * 0.35f, ctr.y + s * 0.35f, s * 0.14f);
                g.drawLine (ctr.x + s * 0.35f, ctr.y - s * 0.35f, ctr.x - s * 0.35f, ctr.y + s * 0.35f, s * 0.14f);
                break;
        }
    }

    double rarityOf (const sk::SkProcessorBase& p) { return juce::jlimit (0.0, 5.0, (double) std::lround (p.getParam (pRarity)) + (double) p.getParam (pRarityBlend) / 100.0); }
    void setEnabledLook (juce::Component& c, bool on) { if (c.isEnabled() != on) { c.setEnabled (on); c.setAlpha (on ? 1.0f : 0.42f); } }

    // one value, wrapped in a gesture (a click)
    void setOnce (sk::SkProcessorBase& p, int i, float v) { if (std::abs (p.getParam (i) - v) > 1.0e-6f) p.setParamFromUi (i, v); }

    // the drawer's card, for the plates of the main page
    void plate (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& name)
    {
        const auto& P = sk::rite::pal();
        const float k = 4.0f;
        juce::Path c;
        c.startNewSubPath (r.getX() + k, r.getY()); c.lineTo (r.getRight() - k, r.getY()); c.lineTo (r.getRight(), r.getY() + k); c.lineTo (r.getRight(), r.getBottom() - k);
        c.lineTo (r.getRight() - k, r.getBottom()); c.lineTo (r.getX() + k, r.getBottom()); c.lineTo (r.getX(), r.getBottom() - k); c.lineTo (r.getX(), r.getY() + k); c.closeSubPath();
        g.setGradientFill (juce::ColourGradient (P.panel.brighter (0.08f), 0.0f, r.getY(), P.panel.darker (0.15f), 0.0f, r.getBottom(), false));
        g.fillPath (c);
        g.setColour (P.line);
        g.strokePath (c, juce::PathStrokeType (1.0f));
        if (name.isEmpty()) return;
        juce::Path d;
        const float cx = r.getX() + 16.0f, cy = r.getY() + 13.0f;
        d.addQuadrilateral (cx, cy - 3.5f, cx + 3.5f, cy, cx, cy + 3.5f, cx - 3.5f, cy);
        g.setColour (P.accent);
        g.fillPath (d);
        g.setFont (sk::rite::cinzel (11.0f).withExtraKerningFactor (0.2f));
        g.drawText (name, r.withTrimmedLeft (28.0f).withHeight (26.0f), juce::Justification::centredLeft, false);
    }
}

//==============================================================================
namespace lootui
{
    using namespace sk::rite;

    // A level: a thin track you click or drag, its value at the right. Only the track answers.
    class Level : public juce::Slider
    {
    public:
        Level (sk::SkProcessorBase& p, int param) : info (p.info (param))
        {
            setSliderStyle (juce::Slider::LinearHorizontal);
            setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            setTooltip (p.paramHelp (param));
            sk::help::setTipTitle (*this, juce::String (info.name));
            attachment = std::make_unique<juce::SliderParameterAttachment> (*p.state->getParameter (info.id), *this, nullptr);
            setDoubleClickReturnValue (true, info.def);
        }
        void paint (juce::Graphics& g) override
        {
            const auto& P = pal();
            const float x0 = 6.0f, x1 = right(), cy = (float) getHeight() * 0.5f;
            const bool hot = isMouseOverOrDragging();
            const float norm = juce::jlimit (0.0f, 1.0f, sk::motion::animate (*this, (float) valueToProportionOfLength (getValue()), 0.002f).v), hx = x0 + (x1 - x0) * norm;
            g.setColour (P.line); g.fillRect (x0, cy - 1.5f, x1 - x0, 3.0f);
            g.setColour (P.accent); g.fillRect (x0, cy - 1.5f, hx - x0, 3.0f);
            glow (g, { hx, cy }, 10.0f, P.glow, hot ? 0.6f : 0.3f);
            g.setColour (P.accent2); g.fillEllipse (hx - 4.5f, cy - 4.5f, 9.0f, 9.0f);
            g.setColour (hot ? P.ink : P.accent2);
            g.setFont (mono (10.5f, 0.0f));
            g.drawText (skc::formatValue (info, getValue()), juce::Rectangle<float> (x1 + 8.0f, 0.0f, (float) getWidth() - x1 - 8.0f, (float) getHeight()), juce::Justification::centredRight, false);
        }
        void mouseDown (const juce::MouseEvent& e) override { off = e.position.x > right() + 7.0f; if (! off) { juce::Slider::mouseDown (e); put (e); } }
        void mouseDrag (const juce::MouseEvent& e) override { if (! off) put (e); }
        void mouseUp (const juce::MouseEvent& e) override { if (! off) juce::Slider::mouseUp (e); }
    private:
        float right() const { return (float) getWidth() - 50.0f; }
        void put (const juce::MouseEvent& e) { if (! e.mods.isPopupMenu()) setValue (proportionOfLengthToValue (juce::jlimit (0.0, 1.0, (double) (e.position.x - 6.0f) / (double) (right() - 6.0f))), juce::sendNotificationSync); }
        const sk::ParamInfo& info;
        std::unique_ptr<juce::SliderParameterAttachment> attachment;
        bool off = false;
    };

    // The eight kinds, one click each.
    class KindStrip : public juce::Component, public juce::TooltipClient
    {
    public:
        explicit KindStrip (sk::SkProcessorBase& p) : proc (p) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        juce::String getTooltip() override
        {
            static const char* t[8] = { "the classic two-note bling", "glassy, for gems and crystals", "a major arpeggio", "one or two short blips", "a fast rising run", "soft and round", "metallic, for locks and chests", "a falling tritone" };
            return hover < 0 ? juce::String() : juce::String (kKinds[hover]) + ": " + t[hover] + ". The Kind sets the notes and the chime.";
        }
        void paint (juce::Graphics& g) override
        {
            const auto& P = pal();
            const int cur = kindIndex (proc.getParam (pKind));
            for (int i = 0; i < 8; ++i)
            {
                const auto r = tile (i);
                const bool on = i == cur, over = i == hover;
                const auto c = skc::parch() ? kindLook (i).accent.darker (0.5f) : kindLook (i).accent;
                g.setColour (on ? c.withAlpha (0.2f) : P.panel.withAlpha (0.9f)); g.fillRoundedRectangle (r, 4.0f);
                g.setColour (on ? c : (over ? c.withAlpha (0.7f) : P.line)); g.drawRoundedRectangle (r, 4.0f, on ? 1.8f : 1.1f);
                drawKindIcon (g, i, juce::Rectangle<float> (24.0f, 24.0f).withCentre ({ r.getX() + 20.0f, r.getCentreY() }), c.withAlpha (on || over ? 1.0f : 0.6f));
                g.setColour (on || over ? P.ink : P.dim);
                g.setFont (cinzel (11.0f).withExtraKerningFactor (0.05f));
                g.drawFittedText (juce::String (kKinds[i]).toUpperCase(), r.withTrimmedLeft (36.0f).withTrimmedRight (4.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
            }
        }
        void mouseMove (const juce::MouseEvent& e) override { setHover (at (e.position)); }
        void mouseExit (const juce::MouseEvent&) override { setHover (-1); }
        void mouseDown (const juce::MouseEvent& e) override { const int i = at (e.position); if (i >= 0) { setOnce (proc, pKind, (float) i); repaint(); } }
    private:
        juce::Rectangle<float> tile (int i) const { const float w = ((float) getWidth() - 42.0f) / 8.0f; return juce::Rectangle<float> ((float) i * (w + 6.0f), 0.0f, w, (float) getHeight()).reduced (1.0f); }
        int at (juce::Point<float> p) const { for (int i = 0; i < 8; ++i) if (tile (i).contains (p)) return i; return -1; }
        void setHover (int h) { if (h != hover) { hover = h; repaint(); } }
        sk::SkProcessorBase& proc;
        int hover = -1;
    };

    // Rarity and Rarity Blend as one track: a gem for each rarity, and the places between them.
    class RarityTrack : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit RarityTrack (sk::SkProcessorBase& p) : proc (p)
        {
            setMouseCursor (juce::MouseCursor::PointingHandCursor);
            sk::help::setTipTitle (*this, "Rarity");
            setTooltip (juce::String (p.paramHelp (pRarity)) + " Click a gem, or drag between two to stop between them (the notes change halfway, the size and the ring smoothly). Double-click for Rare.");
        }
        void paint (juce::Graphics& g) override
        {
            const auto& P = pal();
            const double f = rarityOf (proc);
            const int cur = juce::jlimit (0, 5, (int) std::lround (f));
            const float cy = 13.0f, hx = xOf (f);
            auto col = [] (int i) { return skc::parch() ? rarityColour (i).darker (0.45f) : rarityColour (i); };
            g.setColour (P.line); g.fillRect (xOf (0), cy - 1.5f, xOf (5) - xOf (0), 3.0f);
            for (int i = 0; i < 5; ++i)
            {   // the lit part runs through the rarities' own colours
                const float a = xOf (i), b = juce::jmin (hx, xOf (i + 1));
                if (b <= a) break;
                g.setGradientFill (juce::ColourGradient (col (i), a, 0.0f, col (i + 1), xOf (i + 1), 0.0f, false));
                g.fillRect (a, cy - 1.5f, b - a, 3.0f);
            }
            for (int i = 0; i < 6; ++i)
            {
                const float x = xOf (i), r = i == cur ? 8.5f : 6.5f;
                juce::Path d; d.addQuadrilateral (x, cy - r, x + r, cy, x, cy + r, x - r, cy);
                g.setColour ((double) i <= f + 0.01 ? col (i) : P.panel); g.fillPath (d);
                g.setColour (col (i)); g.strokePath (d, juce::PathStrokeType (1.3f));
                g.setColour (i == cur ? P.ink : P.dim);
                g.setFont (cinzel (i == cur ? 12.0f : 11.0f).withExtraKerningFactor (0.08f));
                g.drawText (juce::String (kRarities[i]).toUpperCase(), juce::Rectangle<float> (x - 70.0f, 24.0f, 140.0f, 16.0f), juce::Justification::centred, false);
            }
            const double part = f - std::floor (f);
            glow (g, { hx, cy }, 16.0f, col (cur), 0.7f);
            g.setColour (P.ink); g.drawEllipse (hx - 11.0f, cy - 11.0f, 22.0f, 22.0f, 1.6f);
            if (part > 0.005 && part < 0.995)
            {
                g.setFont (mono (10.0f, 0.0f));
                // beside the handle, on the side with more room
                const bool left = part > 0.5;
                g.drawText ("+" + juce::String ((int) std::lround (part * 100.0)) + " %", juce::Rectangle<float> (left ? hx - 60.0f : hx + 14.0f, cy - 14.0f, 46.0f, 11.0f), left ? juce::Justification::centredRight : juce::Justification::centredLeft, false);
            }
        }
        void mouseDown (const juce::MouseEvent& e) override { for (int i : { (int) pRarity, (int) pRarityBlend }) if (auto* q = par (i)) q->beginChangeGesture(); held = true; put (e); }
        void mouseDrag (const juce::MouseEvent& e) override { put (e); }
        void mouseUp (const juce::MouseEvent&) override { if (held) for (int i : { (int) pRarity, (int) pRarityBlend }) if (auto* q = par (i)) q->endChangeGesture(); held = false; }
        void mouseDoubleClick (const juce::MouseEvent&) override { set (2.0); }
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
        {
            if (held || w.deltaY == 0.0f) return;
            const double f = std::round ((rarityOf (proc) + (w.deltaY > 0 ? 0.1 : -0.1)) * 10.0) / 10.0;
            for (int i : { (int) pRarity, (int) pRarityBlend }) if (auto* q = par (i)) q->beginChangeGesture();
            set (f);
            for (int i : { (int) pRarity, (int) pRarityBlend }) if (auto* q = par (i)) q->endChangeGesture();
        }
    private:
        float xOf (double f) const { const float w = (float) getWidth() / 6.0f; return w * (0.5f + (float) f); }
        juce::RangedAudioParameter* par (int i) const { return proc.state->getParameter (proc.info (i).id); }
        void put (const juce::MouseEvent& e)
        {
            double f = juce::jlimit (0.0, 5.0, (double) e.position.x / ((double) getWidth() / 6.0) - 0.5);
            if (std::abs (f - std::round (f)) < 0.09) f = std::round (f);
            set (f);
        }
        void set (double f)
        {
            f = juce::jlimit (0.0, 5.0, f);
            const int r = (int) std::lround (f);
            const float v[2] = { (float) r, (float) std::lround ((f - r) * 100.0) };
            const int id[2] = { pRarity, pRarityBlend };
            for (int k = 0; k < 2; ++k) if (auto* q = par (id[k])) q->setValueNotifyingHost (q->convertTo0to1 (v[k]));
            repaint();
        }
        sk::SkProcessorBase& proc;
        bool held = false;
    };

    // Pure, Cursed, Corrupted, Divine, Ancient.
    class FlavourStrip : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit FlavourStrip (sk::SkProcessorBase& p) : proc (p) { setMouseCursor (juce::MouseCursor::PointingHandCursor); sk::help::setTipTitle (*this, "Flavour"); setTooltip (p.paramHelp (pFlavour)); }
        void paint (juce::Graphics& g) override
        {
            const auto& P = pal();
            const int cur = juce::jlimit (0, 4, (int) std::lround (proc.getParam (pFlavour)));
            for (int i = 0; i < 5; ++i)
            {
                const auto r = tile (i);
                const bool on = i == cur, over = i == hover;
                g.setColour (on ? P.accent.withAlpha (0.24f) : P.bg.withAlpha (0.8f)); g.fillRoundedRectangle (r, 3.0f);
                g.setColour (on || over ? P.accent : P.line); g.drawRoundedRectangle (r, 3.0f, on ? 1.6f : 1.0f);
                g.setColour (on || over ? P.ink : P.dim); g.setFont (cinzel (11.0f).withExtraKerningFactor (0.05f));
                g.drawFittedText (juce::String (kFlavours[i]).toUpperCase(), r.toNearestInt().reduced (3, 0), juce::Justification::centred, 1, 0.8f);
            }
        }
        void mouseMove (const juce::MouseEvent& e) override { setHover (at (e.position)); }
        void mouseExit (const juce::MouseEvent&) override { setHover (-1); }
        void mouseDown (const juce::MouseEvent& e) override { const int i = at (e.position); if (i >= 0) { setOnce (proc, pFlavour, (float) i); repaint(); } }
    private:
        juce::Rectangle<float> tile (int i) const { const float w = ((float) getWidth() - 16.0f) / 5.0f; return juce::Rectangle<float> ((float) i * (w + 4.0f), 0.0f, w, (float) getHeight()).reduced (1.0f); }
        int at (juce::Point<float> p) const { for (int i = 0; i < 5; ++i) if (tile (i).contains (p)) return i; return -1; }
        void setHover (int h) { if (h != hover) { hover = h; repaint(); } }
        sk::SkProcessorBase& proc;
        int hover = -1;
    };

    // One layer: its name and where its sound comes from, its level, and ARM, LOAD and RESET (back to the built-in sound).
    class LayerRow : public juce::Component
    {
    public:
        LayerRow (sk::SkProcessorBase& p, int param, const juce::String& n) : level (p, param), name (n)
        {
            for (auto* c : { &arm, &load, &builtIn }) addAndMakeVisible (*c);
            addAndMakeVisible (level);
            load.setTooltip ("Load a sound file into this layer (or drop one on the row).");
            builtIn.setTooltip ("Go back to this layer's built-in sound. Undo brings yours back.");
            setInterceptsMouseClicks (false, true);
        }
        // state: 0 idle, 1 armed, 2 recording
        void show (bool own, const juce::String& src, int state, bool locked, bool dropHere)
        {
            const juce::String key = juce::String ((int) own) + src + juce::String (state) + juce::String ((int) locked) + juce::String ((int) dropHere);
            if (key == shown) return;
            shown = key; isOwn = own; source = src; dropping = dropHere;
            arm.setButtonText (state == 2 ? "REC..." : (state == 1 ? "DISARM" : "ARM"));
            arm.setToggleState (state != 0, juce::dontSendNotification);
            arm.setTooltip (locked ? "Lock random is on (in the gear), so nothing is recorded. Turn it off to record."
                                   : "Arm, then hit the input: that hit is recorded into this layer. Click again to cancel.");
            setEnabledLook (arm, ! locked);
            setEnabledLook (builtIn, own);
            repaint();
        }
        void resized() override
        {
            const int h = getHeight(), w = getWidth(), y = (h - 26) / 2;
            level.setBounds (152, 0, w - 152 - 200, h);
            arm.setBounds (w - 192, y, 64, 26);
            load.setBounds (w - 124, y, 52, 26);
            builtIn.setBounds (w - 68, y, 68, 26);
        }
        void paint (juce::Graphics& g) override
        {
            const auto& P = pal();
            const float cy = (float) getHeight() * 0.5f;
            if (dropping) { g.setColour (P.accent.withAlpha (0.2f)); g.fillRoundedRectangle (getLocalBounds().toFloat(), 4.0f); }
            juce::Path d; d.addQuadrilateral (6.0f, cy - 5.0f, 10.0f, cy, 6.0f, cy + 5.0f, 2.0f, cy);
            g.setColour (isOwn ? P.accent : P.line);
            if (isOwn) g.fillPath (d); else g.strokePath (d, juce::PathStrokeType (1.2f));
            g.setColour (P.ink); g.setFont (cinzel (12.0f).withExtraKerningFactor (0.06f));
            g.drawText (name.toUpperCase(), juce::Rectangle<float> (18.0f, cy - 16.0f, 130.0f, 16.0f), juce::Justification::centredLeft, false);
            g.setColour (isOwn ? P.accent : P.dim); g.setFont (mono (10.0f, 0.0f));
            g.drawText (dropping ? juce::String ("drop it here") : source, juce::Rectangle<float> (18.0f, cy, 130.0f, 14.0f), juce::Justification::centredLeft, true);
        }
        Level level;
        RiteButton arm { "ARM" }, load { "LOAD" }, builtIn { "RESET" };
    private:
        juce::String name, source, shown;
        bool isOwn = false, dropping = false;
    };

    class Arrow : public juce::Button
    {
    public:
        explicit Arrow (bool isRedo) : juce::Button (isRedo ? "Redo" : "Undo"), redo (isRedo) {}
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const auto& P = pal();
            const auto b = getLocalBounds().toFloat().reduced (1.5f);
            g.setColour (down ? P.accent.withAlpha (0.25f) : P.bg.withAlpha (0.9f)); g.fillEllipse (b);
            g.setColour (over && isEnabled() ? P.accent : P.line); g.drawEllipse (b, 1.2f);
            const auto c = b.getCentre(); const float d = redo ? -1.0f : 1.0f;
            auto at = [&] (float x, float y) { return juce::Point<float> (c.x + d * x * 0.72f, c.y + y * 0.72f); };
            juce::Path a, h;
            a.startNewSubPath (at (-4, -3.5f)); a.lineTo (at (1.5f, -3.5f)); a.quadraticTo (at (7, -3.5f), at (7, 1.5f)); a.quadraticTo (at (7, 6.5f), at (1.5f, 6.5f)); a.lineTo (at (-3, 6.5f));
            h.addTriangle (at (-8.5f, -3.5f), at (-3.5f, -8), at (-3.5f, 1));
            g.setColour (skc::parch() ? P.ink : P.accent2); g.strokePath (a, juce::PathStrokeType (1.5f)); g.fillPath (h);
        }
    private:
        bool redo;
    };

    //==========================================================================
    // A set of files made when you point at it: the six rarities of this loot, or eight takes. Each set has a folder of its own;
    // one that never went to the DAW is deleted when a newer one is made or the window closes.
    class SetChip : public DragSet
    {
    public:
        struct Item { std::vector<float> params; unsigned int seed; juce::String name; };
        struct Order { juce::uint64 key = 0; double rate = 48000.0; std::vector<float> audio, meta; std::vector<Item> items; };
        std::function<juce::uint64()> key;
        std::function<Order()> order;

        explicit SetChip (const juce::String& t) : label (t)
        {
            readyText = t; busyText = "MINTING...";
            files = [this] { const juce::ScopedLock sl (made->lock); return key && made->key == key() ? made->files : std::vector<juce::File>(); };
            busy = [this] { return renderer.busy(); };
            onDragged = [this] (const std::vector<juce::File>& fs) { const juce::ScopedLock sl (made->lock); if (! fs.empty()) made->kept.addIfNotAlreadyThere (fs[0].getParentDirectory().getFullPathName()); };
        }
        ~SetChip() override
        {
            renderer.stop();
            const juce::ScopedLock sl (made->lock);
            for (auto& f : made->folders) if (! made->kept.contains (f)) juce::File (f).deleteRecursively();
        }
        void mouseEnter (const juce::MouseEvent& e) override { prepare(); DragSet::mouseEnter (e); }
        void mouseDown (const juce::MouseEvent& e) override { prepare(); DragSet::mouseDown (e); }
        void prepare()
        {
            if (! key || ! order) return;
            const auto k = key();
            { const juce::ScopedLock sl (made->lock); if (made->key == k) return; }
            if (renderer.busy() && asked == k) return;
            asked = k;
            total = 0; made->count.store (0);
            auto o = std::make_shared<Order> (order());
            total = (int) o->items.size();
            const auto folder = sk::render::renderFolder ("Loot").getChildFile ("Sets").getChildFile (juce::Time::getCurrentTime().formatted ("%Y%m%d-%H%M%S-") + juce::String::toHexString (juce::Random::getSystemRandom().nextInt (0xffff)));
            renderer.request ([o, folder, m = made] (juce::File& out, const std::atomic<bool>& cancel)
            {
                { const juce::ScopedLock sl (m->lock); m->folders.add (folder.getFullPathName()); }
                std::vector<juce::File> fs;
                for (auto& it : o->items)
                {
                    std::vector<float> L, R;
                    const bool ok = sk::render::renderOneShot<Dsp> (it.params, it.seed, o->rate, o->audio, o->meta, cmdPlay, 60.0, cancel, L, R);
                    const auto f = folder.getChildFile (juce::File::createLegalFileName (it.name) + ".wav");
                    if (! ok || ! sk::render::writeWav (f, L, R, o->rate)) { folder.deleteRecursively(); return false; }
                    fs.push_back (f);
                    m->count.fetch_add (1);
                }
                const juce::ScopedLock sl (m->lock);
                m->files = fs; m->key = o->key; out = fs.empty() ? juce::File() : fs[0];
                for (int i = m->folders.size(); --i >= 0;)   // the sets before this one, if nobody took them
                    if (m->folders[i] != folder.getFullPathName() && ! m->kept.contains (m->folders[i])) { juce::File (m->folders[i]).deleteRecursively(); m->folders.remove (i); }
                return true;
            });
            poll();
        }
        void poll()   // from the window's timer
        {
            if (isMouseOver()) prepare();
            const bool b = renderer.busy();
            if (b) busyText = "MINTING " + juce::String (juce::jmin (total, made->count.load() + 1)) + " / " + juce::String (total);
            if (b || wasBusy || isMouseOver()) repaint();
            wasBusy = b;
        }
    private:
        struct Made { juce::CriticalSection lock; std::vector<juce::File> files; juce::uint64 key = 0; juce::StringArray folders, kept; std::atomic<int> count { 0 }; };
        juce::String label;
        std::shared_ptr<Made> made = std::make_shared<Made>();
        juce::uint64 asked = 0;
        int total = 0;
        bool wasBusy = false;
        sk::render::Renderer renderer;
    };
}

juce::AudioProcessorEditor* LootTraits::createEditor (sk::SkProcessorBase& p)
{
    return sk::rite::makeEditor<LootEditor> (static_cast<LootProcessor&> (p));
}

//==============================================================================
LootStage::LootStage (LootProcessor& p) : Stage (p), typed (p) {}

void LootStage::stageDown (juce::Point<float> p, const juce::MouseEvent&)
{
    if (cardRect().contains (p)) typed.sendCommand (cmdPlay);
}

bool LootStage::wantsRepaint()
{
    const juce::String key = juce::String (param (pKind)) + "," + juce::String (rarityOf (typed)) + "," + juce::String (param (pFlavour)) + "," + juce::String ((int) cardHover)
                           + "," + juce::String (view.current) + juce::String ((int) view.active) + caption + juce::String ((int) sk::lightmode::on());
    const bool wants = moving || captionLit || key != drawn;
    drawn = key;
    return wants;
}

void LootStage::update (float)
{
    haveView = typed.copyView (view) || haveView;
    if (polled) polled();
    if (view.playCount != lastPlay) { lastPlay = view.playCount; burst = 1.0f; }
    burst = burst < 0.01f ? 0.0f : burst * 0.92f;
    moving = burst > 0.0f;

    // sparkles fly off the card while it plays
    const auto card = cardRect();
    const int want = view.active ? (int) (2.0f + 8.0f * view.sparkle + 6.0f * burst) : 0;
    int spawned = 0;
    for (auto& s : sparks)
    {
        if (s.life > 0.0f)
        {
            s.x += s.vx; s.y += s.vy; s.vy += 0.05f; s.life -= 0.025f;
            moving = true;
            continue;
        }
        if (spawned >= want) continue;
        ++spawned;
        moving = true;
        s.x = card.getCentreX() + (rnd.nextFloat() - 0.5f) * card.getWidth() * 0.6f;
        s.y = card.getCentreY() + (rnd.nextFloat() - 0.5f) * card.getHeight() * 0.4f;
        const float a = rnd.nextFloat() * juce::MathConstants<float>::twoPi, sp = 1.0f + rnd.nextFloat() * 3.0f;
        s.vx = std::cos (a) * sp; s.vy = std::sin (a) * sp - 1.0f;
        s.life = 1.0f;
    }
}

void LootStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    const auto& P = screenOrPal();   // (light mode: the loot card is a dark screen on the paper)
    const int kind = kindIndex (param (pKind)), rarity = juce::jlimit (0, 5, (int) std::lround (rarityOf (typed)));   // rounded as the engine rounds it (the notes change halfway)
    const int flavour = juce::jlimit (0, 4, (int) std::lround (param (pFlavour)));
    const auto rc = rarityColour (rarity);
    const auto onPaper = skc::parch() ? rc.darker (0.45f) : rc;
    const auto card = cardRect();

    glow (g, card.getCentre(), card.getWidth() * (0.72f + 0.1f * burst), rc, 0.10f + 0.35f * burst + 0.05f * (float) rarity);
    g.setColour (P.panel);
    g.fillRoundedRectangle (card, 9.0f);
    for (int sgn : { -1, 1 })
    {
        g.setColour ((sgn < 0 ? kWarmGhost : kCoolGhost).withAlpha (kGhostA));
        g.drawRoundedRectangle (card.reduced (1.0f).translated ((float) sgn, 0.0f), 9.0f, 2.0f + (float) rarity * 0.4f);
    }
    g.setColour (rc.withAlpha (cardHover ? 1.0f : 0.85f));
    g.drawRoundedRectangle (card.reduced (1.0f), 9.0f, 2.0f + (float) rarity * 0.4f);
    g.drawRoundedRectangle (card.reduced (7.0f), 5.0f, 0.8f);
    const auto iconR = juce::Rectangle<float> (74.0f, 74.0f).withCentre ({ card.getCentreX(), card.getY() + 64.0f });
    drawKindIcon (g, kind, iconR.translated (-1.0f, 0.0f), kWarmGhost.withAlpha (kGhostA));
    drawKindIcon (g, kind, iconR.translated (1.0f, 0.0f), kCoolGhost.withAlpha (kGhostA));
    drawKindIcon (g, kind, iconR, rc);
    g.setColour (P.ink); g.setFont (cinzel (17.0f));
    g.drawText (juce::String (kKinds[kind]).toUpperCase(), card.withTrimmedTop (114.0f).withHeight (22.0f), juce::Justification::centred, false);
    g.setColour (rc); g.setFont (cinzel (12.0f).withExtraKerningFactor (0.1f));
    g.drawText (juce::String (kRarities[rarity]).toUpperCase(), card.withTrimmedTop (138.0f).withHeight (16.0f), juce::Justification::centred, false);
    if (flavour > 0)
    {
        g.setColour (P.dim); g.setFont (cinzel (11.0f).withExtraKerningFactor (0.1f));
        g.drawText (juce::String (kFlavours[flavour]).toUpperCase(), card.withTrimmedTop (157.0f).withHeight (15.0f), juce::Justification::centred, false);
    }
    g.setColour (P.dim); g.setFont (mono (9.5f));
    g.drawText ("click to play", card.withTrimmedTop (182.0f).withHeight (13.0f), juce::Justification::centred, false);

    // the notes it will climb, lit as it plays
    {
        const juce::Rectangle<float> lr (14.0f, 230.0f, 222.0f, 74.0f);
        std::array<float, Dsp::MAXN> notes {};
        bool chord = false;
        const int n = Dsp::pattern (kind, juce::jmin (4, rarity), notes, chord), ans = Dsp::answersFor (kind, rarity);
        const float up = kind == 7 ? 0.0f : 12.0f;
        float lo = 0.0f, hi = 12.0f;
        for (int i = 0; i < n; ++i) { lo = juce::jmin (lo, notes[(size_t) i]); hi = juce::jmax (hi, notes[(size_t) i] + (ans > 0 ? up : 0.0f)); }
        const int cn = n + (chord ? 1 : 0), all = cn + ans;
        auto at = [&] (int i, float semi)
        {
            return juce::Point<float> (lr.getX() + 8.0f + (lr.getWidth() - 16.0f) * (all > 1 ? (float) i / (float) (all - 1) : 0.5f),
                                       lr.getY() + 8.0f + (lr.getHeight() - 16.0f) * (1.0f - (semi - lo) / juce::jmax (1.0f, hi - lo)));
        };
        auto gem = [&] (juce::Point<float> p, bool lit, float size)
        {
            const float r = size * (lit ? 1.35f : 1.0f);
            if (lit) glow (g, p, 14.0f, rc, 0.5f);
            juce::Path d;
            d.addQuadrilateral (p.x, p.y - r, p.x + r * 0.8f, p.y, p.x, p.y + r, p.x - r * 0.8f, p.y);
            g.setColour (lit ? rc : P.panel.brighter (0.3f)); g.fillPath (d);
            g.setColour (onPaper); g.strokePath (d, juce::PathStrokeType (1.0f));
        };
        juce::Path climb;
        for (int i = 0; i < n; ++i) { const auto p = at (i, notes[(size_t) i]); if (i == 0) climb.startNewSubPath (p); else climb.lineTo (p); }
        g.setColour (onPaper.withAlpha (0.4f));
        g.strokePath (climb, juce::PathStrokeType (1.2f));
        for (int i = 0; i < n; ++i) gem (at (i, notes[(size_t) i]), view.active && i <= view.current, 4.5f);
        if (chord)
        {
            const auto p = at (n, notes[(size_t) (n - 1)]);
            for (int k = 0; k < 3; ++k)
            {
                g.setColour (view.active && view.current >= n ? rc : onPaper.withAlpha (0.5f));
                g.fillEllipse (p.x - 3.5f, p.y + (float) k * 9.0f - 3.5f, 7.0f, 7.0f);
            }
        }
        for (int k = 0; k < ans; ++k) gem (at (cn + k, notes[(size_t) juce::jmax (0, n - ans + k)] + up), view.active && view.current >= cn + k, 3.2f);
    }

    for (auto& s : sparks)
        if (s.life > 0.0f)
            grimoire::star (g, s.x, s.y, 2.0f + 3.0f * s.life, onPaper.brighter (skc::parch() ? 0.0f : 0.4f).withAlpha (s.life));

    // armed, recording, or nothing to say
    const auto& Q = pal();
    const juce::Rectangle<float> lr (4.0f, 316.0f, (float) getWidth() - 8.0f, 22.0f);
    if (captionLit)
    {
        const float a = 0.5f + 0.5f * std::sin ((float) time * 6.0f);
        g.setColour (Q.accent.withAlpha (0.12f + 0.16f * a)); g.fillRoundedRectangle (lr, 4.0f);
        g.setColour (Q.accent); g.drawRoundedRectangle (lr, 4.0f, 1.2f);
    }
    g.setColour (captionLit ? Q.ink : Q.dim);
    g.setFont (cinzel (11.0f).withExtraKerningFactor (0.05f));
    g.drawFittedText (caption.toUpperCase(), lr.toNearestInt().reduced (4, 0), juce::Justification::centred, 1, 0.8f);
}

//==============================================================================
namespace
{
    constexpr int kWide = 880, kHigh = 640;
    const juce::Rectangle<int> kStageR { 20, 172, 250, 346 }, kLayersR { 280, 172, 580, 180 }, kFlavourR { 280, 358, 580, 54 }, kShapeR { 280, 418, 580, 100 };

    sk::rite::Spec lootSpec()
    {
        sk::rite::Spec s;
        s.title = "Loot"; s.about = kAbout; s.mark = drawMark;
        s.w = kWide; s.h = kHigh;
        s.keyR = { 416, 17, 108, 22 };
        s.gearTip = "Light mode, Trigger, Dry Input, Ceiling and Lock random";
        s.trackOnly = true;
        return s;
    }

    bool sameSound (const LootSound& a, const LootSound& b)
    {
        if (a.names != b.names || a.meta.size() != b.meta.size() || a.audio.size() != b.audio.size()) return false;
        for (size_t i = 0; i < a.meta.size(); ++i) if (std::abs (a.meta[i] - b.meta[i]) > 1.0e-4f) return false;
        for (size_t i = 0; i < a.audio.size(); ++i) if (std::abs (a.audio[i] - b.audio[i]) > 1.0e-4f) return false;
        return true;
    }
    const juce::Identifier& nameId (int slot) { static const juce::Identifier n[4] = { "soundName", "soundName1", "soundName2", "soundName3" }; return n[juce::jlimit (0, 3, slot)]; }
}

LootEditor::LootEditor (LootProcessor& p)
    : Editor (p, lootSpec()), typed (p), stage (p),
      shot (p, "Loot", cmdPlay, Dsp::kMaxSeconds, [] (std::vector<float>& v) { v[(size_t) pDry] = 0.0f; v[(size_t) pTrigger] = 0.0f; })
{
    applyLook (kindIndex (p.getParam (pKind)));
    enableLightMode ([this] { applyLook (lastKind); });   // the Light mode row, first in the settings
    shot.latestMemory = true;
    shot.labelFn = [this] { return lootName(); };

    kinds = std::make_unique<lootui::KindStrip> (p);
    rarity = std::make_unique<lootui::RarityTrack> (p);
    flavours = std::make_unique<lootui::FlavourStrip> (p);
    flavourAmount = std::make_unique<lootui::Level> (p, pFlavourAmt);
    for (auto* c : std::initializer_list<juce::Component*> { kinds.get(), rarity.get(), flavours.get(), flavourAmount.get() }) addAndMakeVisible (c);

    static const struct { int param; const char* name; } lay[4] = { { pSeed, "Your Sound" }, { pChime, "Chime" }, { pSparkle, "Sparkle" }, { pShimmer, "Shine" } };
    for (int i = 0; i < 4; ++i)
    {
        auto& r = layers[(size_t) i];
        r = std::make_unique<lootui::LayerRow> (p, lay[i].param, lay[i].name);
        addAndMakeVisible (*r);
        r->arm.onClick = [this, i] { typed.sendCommand (i == 0 ? (int) cmdArm : cmdArmChime + i - 1); };
        r->load.onClick = [this, i] { browse (i); };
        r->builtIn.onClick = [this, i] { forget (i); };
    }
    static const struct { int param; const char* label; } d[6] = { { pRoot, "Root" }, { pSpeed, "Step" }, { pSub, "Thump" }, { pRetro, "8-Bit" }, { pWidth, "Width" }, { pOutput, "Loot Level" } };
    for (auto& x : d) dials.push_back (node (x.param, x.label, 0.0f));

    playButton = button ("PLAY", [this] { typed.sendCommand (cmdPlay); });
    playButton->setTooltip ("Play the loot now (or click the card). It is always the take you drag out.");
    takeButton = button ("ANOTHER TAKE", [this] { typed.reroll(); typed.sendCommand (cmdPlay); });
    takeButton->setTooltip ("Roll another take and hear it: its timing, tuning, balance, sparkles and stutter are new, the settings stay. Undo goes back.");

    drag.readyText = "DRAG THIS LOOT";
    drag.busyText = "MINTING...";
    drag.files = [this] { std::vector<juce::File> v; const auto f = shot.latestRender(); if (f != juce::File()) v.push_back (f); return v; };
    drag.busy = [this] { return shot.renderBusy(); };
    drag.onDragged = [this] (const std::vector<juce::File>& fs) { for (auto& f : fs) shot.keepRender (f); };
    drag.setTooltip ("The finished loot, as a file: drag it onto a track in your DAW or into your game project. Right-click to save a copy.");
    setDragSet (drag);

    auto common = [this] (lootui::SetChip::Order& o, std::vector<float>& v, juce::String& tail)
    {
        o.rate = typed.engineSampleRate() > 1000.0 ? typed.engineSampleRate() : 48000.0;
        typed.readLatestMemory (o.audio, o.meta);
        v.resize ((size_t) typed.numParams());
        for (int i = 0; i < (int) v.size(); ++i) v[(size_t) i] = typed.getParam (i);
        v[(size_t) pDry] = 0.0f; v[(size_t) pTrigger] = 0.0f;
        const int fl = juce::jlimit (0, 4, (int) std::lround (typed.getParam (pFlavour)));
        tail = baseName() + " " + kKinds[kindIndex (typed.getParam (pKind))] + (fl > 0 ? " " + juce::String (kFlavours[fl]) : juce::String());
    };
    auto key = [this] (bool rar)
    {
        juce::uint64 h = 1469598103934665603ull;
        auto mix = [&h] (const void* x, size_t n) { auto* b = static_cast<const unsigned char*> (x); for (size_t i = 0; i < n; ++i) { h ^= b[i]; h *= 1099511628211ull; } };
        for (int i = 0; i < typed.numParams(); ++i)
        {
            if (i == pDry || i == pTrigger || (rar && (i == pRarity || i == pRarityBlend))) continue;
            const float v = typed.getParam (i); mix (&v, sizeof v);
        }
        const auto sd = typed.currentSeed(); mix (&sd, sizeof sd);
        const double sr = typed.engineSampleRate(); mix (&sr, sizeof sr);
        const auto* s = typed.now.sound.get(); mix (&s, sizeof s);
        return h | 1ull;
    };
    raritySet = std::make_unique<lootui::SetChip> ("ALL 6 RARITIES");
    raritySet->setTooltip ("All six rarities of this loot, Common to Mythic, as six files with the same take. Point at it while they are made, then drag them out together. Right-click to save copies.");
    raritySet->key = [key] { return key (true); };
    raritySet->order = [this, key, common]
    {
        lootui::SetChip::Order o; std::vector<float> v; juce::String n; common (o, v, n); o.key = key (true);
        v[(size_t) pRarityBlend] = 0.0f;
        for (int r = 0; r < 6; ++r) { v[(size_t) pRarity] = (float) r; o.items.push_back ({ v, typed.currentSeed(), n + " " + juce::String (r + 1) + " " + kRarities[r] }); }
        return o;
    };
    takeSet = std::make_unique<lootui::SetChip> ("8 TAKES");
    takeSet->setTooltip ("Eight takes of this loot, so it does not sound the same every time in the game. The first is the one PLAY gives. Point at it while they are made, then drag them out together. Right-click to save copies.");
    takeSet->key = [key] { return key (false); };
    takeSet->order = [this, key, common]
    {
        lootui::SetChip::Order o; std::vector<float> v; juce::String n; common (o, v, n); o.key = key (false);
        n << " " << kRarities[juce::jlimit (0, 5, (int) std::lround (rarityOf (typed)))];
        for (int k = 0; k < 8; ++k) o.items.push_back ({ v, k == 0 ? typed.currentSeed() : (typed.currentSeed() ^ ((unsigned int) k * 0x9e3779b9u)), n + " take " + juce::String (k + 1) });
        return o;
    };
    addAndMakeVisible (*raritySet);
    addAndMakeVisible (*takeSet);

    undoButton = std::make_unique<lootui::Arrow> (false);
    redoButton = std::make_unique<lootui::Arrow> (true);
    undoButton->setTooltip ("Undo (Ctrl/Cmd + Z): the settings, the take, and a sound you replaced.");
    redoButton->setTooltip ("Redo (Ctrl/Cmd + Shift + Z)");
    undoButton->onClick = [this] { step (true); };
    redoButton->onClick = [this] { step (false); };
    addAndMakeVisible (*undoButton);
    addAndMakeVisible (*redoButton);
    addMouseListener (this, true);       // to know when you touched something (for Undo)
    setWantsKeyboardFocus (true);

    setting (pTrigger, "Trigger");
    setting (pDry, "Dry input");
    setting (pCeiling, "Ceiling");
    outputSettings();

    stage.polled = [this] { shot.poll (stage.currentView().memVersion); };
    setStage (stage);
    gen = typed.stateGen.load();
    readSound (false);
    if (typed.now.params.empty()) typed.now = snapshot(); else { const auto s = typed.now.sound; typed.now = snapshot(); typed.now.sound = s; }
    tick();
}

LootEditor::~LootEditor() { removeMouseListener (this); }

void LootEditor::resized()
{
    Editor::resized();
    if (kinds == nullptr || redoButton == nullptr) return;   // (the base window lays out before Loot's own parts are there)
    stage.setBounds (kStageR);
    kinds->setBounds (20, 72, 840, 44);
    rarity->setBounds (20, 122, 840, 44);
    for (int i = 0; i < 4; ++i) layers[(size_t) i]->setBounds (kLayersR.getX() + 12, kLayersR.getY() + 27 + i * 37, kLayersR.getWidth() - 24, 36);
    flavours->setBounds (kFlavourR.getX() + 12, kFlavourR.getY() + 20, 384, 27);
    flavourAmount->setBounds (kFlavourR.getRight() - 12 - 160, kFlavourR.getY() + 20, 160, 27);
    for (int i = 0; i < (int) dials.size(); ++i)
        dials[(size_t) i]->setBounds (kShapeR.getX() + kShapeR.getWidth() * (2 * i + 1) / 12 - 42, kShapeR.getY() + 10, 84, 84);
    undoButton->setBounds (540, 14, 28, 28);
    redoButton->setBounds (572, 14, 28, 28);
    int x = 20;
    auto place = [&x] (juce::Component& c, int w) { c.setBounds (x, 528, w, 36); x += w + 8; };
    place (*playButton, 84); place (*takeButton, 140); place (drag, 220); place (*raritySet, 188); place (*takeSet, 176);
}

void LootEditor::look()
{
    // The palette is one per plugin binary: with two Loot windows open, each paints with its own Kind (3.0.0).
    applyLook (lastKind);
    if (auto* l = dynamic_cast<sk::rite::LookAndFeel*> (&getLookAndFeel())) l->refresh();   // menus and tips too
}

void LootEditor::paint (juce::Graphics& g)
{
    look();
    Editor::paint (g);
    plate (g, kLayersR.toFloat(), "LAYERS");
    plate (g, kFlavourR.toFloat(), {});
    plate (g, kShapeR.toFloat(), {});
    const auto& P = sk::rite::pal();
    g.setFont (sk::rite::cinzel (10.0f).withExtraKerningFactor (0.15f));
    g.setColour (P.accent);
    g.drawText ("FLAVOUR", kFlavourR.getX() + 14, kFlavourR.getY() + 4, 120, 14, juce::Justification::centredLeft, false);
    g.setColour (P.accent.withMultipliedAlpha (shownFlavour > 0 ? 1.0f : 0.42f));
    g.drawText ("AMOUNT", kFlavourR.getRight() - 12 - 154, kFlavourR.getY() + 4, 120, 14, juce::Justification::centredLeft, false);
    if (drop == 0) { g.setColour (P.accent.withAlpha (0.14f)); g.fillRoundedRectangle (kStageR.toFloat(), 8.0f); }
}

void LootEditor::applyLook (int kind)
{
    lastKind = kind;
    const auto l = kindLook (kind);
    auto& P = sk::rite::pal();
    P.bg = grimoire::col::bg;
    P.panel = juce::Colour (0xff17120c);
    P.line = l.accent.withMultipliedBrightness (0.35f);
    P.ink = juce::Colour (0xfff5ecd8);
    P.dim = juce::Colour (0xffa3957a);
    P.accent = l.accent;
    P.accent2 = l.hi;
    P.glow = l.accent;
    sk::rite::applyLight();   // light mode (SkLight.h), if the person has it on
}

//==============================================================================
bool LootEditor::locked() const { return typed.getParam (typed.lockParam()) > 0.5f; }

bool LootEditor::slotLoaded (int s) const
{
    const auto* q = typed.now.sound.get();
    return q != nullptr && q->meta.size() > (size_t) (2 + s * 3) && q->meta[(size_t) (2 + s * 3)] >= 32.0f;
}

juce::String LootEditor::slotName (int s) const
{
    if (! slotLoaded (s)) return s == 0 ? "built-in tink" : "built-in";
    const auto n = typed.state->state.getProperty (nameId (s), "").toString();
    return n.isNotEmpty() ? n : juce::String ("your own sound");
}

juce::String LootEditor::baseName() const { return slotLoaded (0) ? slotName (0) : juce::String ("Loot"); }

juce::String LootEditor::lootName() const
{
    const int f = juce::jlimit (0, 4, (int) std::lround (typed.getParam (pFlavour)));
    return juce::String (kKinds[kindIndex (typed.getParam (pKind))]) + " " + kRarities[juce::jlimit (0, 5, (int) std::lround (rarityOf (typed)))] + (f > 0 ? " " + juce::String (kFlavours[f]) : juce::String());
}

// The sounds as they are now (a load the audio thread has not taken in yet counts). yours: a change goes on the Undo list.
void LootEditor::readSound (bool yours)
{
    auto s = std::make_shared<LootSound>();
    typed.readLatestMemory (s->audio, s->meta);
    for (int i = 0; i < 4; ++i) s->names[(size_t) i] = typed.state->state.getProperty (nameId (i), "").toString();
    if (typed.now.sound != nullptr && sameSound (*typed.now.sound, *s)) return;
    if (yours && ! typed.now.params.empty())
    {
        typed.done.push_back (typed.now);
        if (typed.done.size() > 60) typed.done.erase (typed.done.begin());
        typed.undone.clear();
    }
    typed.now.sound = s;
}

void LootEditor::loadFile (int slot, const juce::File& f)
{
    juce::String e;
    trackUndo();
    if (! (slot == 0 ? shot.load (f, e) : shot.loadSlot (f, slot, e))) { error = e.isNotEmpty() ? e : juce::String ("Could not read that file."); errorTicks = 50; return; }
    readSound (true);
    tick();
}

void LootEditor::browse (int slot)
{
    chooser = std::make_unique<juce::FileChooser> ("Choose a sound", juce::File(), "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.m4a");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe = juce::Component::SafePointer<LootEditor> (this), slot] (const juce::FileChooser& fc)
        { const auto f = fc.getResult(); if (safe != nullptr && f != juce::File()) safe->loadFile (slot, f); });
}

void LootEditor::forget (int slot)
{
    trackUndo();
    if (slot == 0) shot.forget(); else shot.forgetSlot (slot);
    readSound (true);
    tick();
}

//==============================================================================
bool LootEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (sk::render::isAudioFile (f)) return true;
    return false;
}

int LootEditor::slotAt (int x, int y) const
{
    for (int i = 1; i < 4; ++i) if (layers[(size_t) i]->isShowing() && layers[(size_t) i]->getBounds().contains (x, y)) return i;
    return 0;
}

void LootEditor::showDrop (int x, int y)
{
    const int d = x < 0 && y < 0 ? -1 : slotAt (x, y);
    if (d == drop) return;
    drop = d;
    tick();
    repaint (kStageR);
}

void LootEditor::filesDropped (const juce::StringArray& files, int x, int y)
{
    const int slot = slotAt (x, y);
    showDrop (-1, -1);
    for (auto& f : files) if (sk::render::isAudioFile (f)) { loadFile (slot, juce::File (f)); break; }
}

//==============================================================================
LootSnap LootEditor::snapshot() const
{
    LootSnap s;
    s.params.resize ((size_t) typed.numParams() + 3);   // (and headphones, LFE send, the lock)
    for (int i = 0; i < (int) s.params.size(); ++i) s.params[(size_t) i] = typed.getParam (i);
    s.seed = typed.currentSeed();
    s.sound = typed.now.sound;
    return s;
}

// A change of yours goes on the list when the mouse is let go; automation and host changes fold in silently.
void LootEditor::trackUndo()
{
    if (juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown()) return;
    if (juce::ModalComponentManager::getInstance()->getNumModalComponents() > 0) { touch = kTouch; return; }
    auto cur = snapshot();
    if (cur.params != typed.now.params || cur.seed != typed.now.seed)
    {
        if (touch > 0)
        {
            typed.done.push_back (typed.now);
            if (typed.done.size() > 60) typed.done.erase (typed.done.begin());
            typed.undone.clear();
        }
        typed.now = cur;
    }
}

void LootEditor::step (bool back)
{
    trackUndo();
    auto& from = back ? typed.done : typed.undone;
    auto& to = back ? typed.undone : typed.done;
    if (from.empty()) return;
    const auto t = from.back();
    from.pop_back();
    to.push_back (typed.now);
    for (int i = 0; i < (int) t.params.size(); ++i)
        if (t.params[(size_t) i] != typed.getParam (i)) typed.setParamFromUi (i, t.params[(size_t) i]);
    if (t.seed != typed.currentSeed()) typed.setSeed (t.seed);
    if (t.sound != nullptr && t.sound != typed.now.sound)
    {
        typed.loadMemory (t.sound->audio, t.sound->meta);
        for (int i = 0; i < 4; ++i) typed.state->state.setProperty (nameId (i), t.sound->names[(size_t) i], nullptr);
        shot.touch();
    }
    touch = 0;
    typed.now = t;
    for (int i = 0; i < (int) t.params.size(); ++i) typed.now.params[(size_t) i] = typed.getParam (i);
    tick();
}

bool LootEditor::keyPressed (const juce::KeyPress& k)
{
    const auto m = k.getModifiers();
    if (! m.isCommandDown()) return false;
    if (k.getKeyCode() == 'Z' || k.getKeyCode() == 'z') { step (! m.isShiftDown()); return true; }
    if (k.getKeyCode() == 'Y' || k.getKeyCode() == 'y') { step (false); return true; }
    return false;
}

//==============================================================================
void LootEditor::tick()
{
    if (redoButton == nullptr) return;
    const auto& v = stage.currentView();

    if (const int g = typed.stateGen.load(); g != gen)
    {   // the host restored a session
        gen = g;
        typed.done.clear(); typed.undone.clear(); touch = 0;
        typed.now = snapshot();
        readSound (false);
    }
    if (stage.hasView())
    {
        bool took = false;
        for (int i = 0; i < 4; ++i)
            if (v.slotCaptures[(size_t) i] != typed.namedCaptures[(size_t) i])
            {
                typed.namedCaptures[(size_t) i] = v.slotCaptures[(size_t) i];
                if (v.slotCaptures[(size_t) i] > 0) { typed.state->state.setProperty (nameId (i), "Recorded from input", nullptr); took = true; }
            }
        if (took || v.memVersion != lastMem) { lastMem = v.memVersion; readSound (took); }
    }
    trackUndo();
    if (touch > 0) --touch;
    if (errorTicks > 0) --errorTicks;

    const int k = kindIndex (typed.getParam (pKind));
    const bool light = sk::lightmode::on();
    if (k != lastKind || light != lightNow) { lightNow = light; applyLook (k); refreshLight(); }

    const bool lk = locked();
    if (lk && v.armed) typed.sendCommand (cmdDisarm);   // nothing would be recorded, and Input Hits would wait for it
    const int state = v.recording ? 2 : (v.armed ? 1 : 0);
    for (int i = 0; i < 4; ++i) layers[(size_t) i]->show (slotLoaded (i), slotName (i), v.armSlot == i ? state : 0, lk, drop == i);

    static const char* target[4] = { "your sound", "the chime", "the sparkle", "the shine" };
    const juce::String into = target[juce::jlimit (0, 3, v.armSlot)];
    stage.captionLit = state != 0;
    stage.caption = state == 2 ? "Recording " + into : (state == 1 ? "Hit the input: " + into : juce::String());

    const int f = (int) std::lround (typed.getParam (pFlavour));
    if (f != shownFlavour) { shownFlavour = f; setEnabledLook (*flavourAmount, f > 0); repaint (kFlavourR); }
    setEnabledLook (*undoButton, ! typed.done.empty());
    setEnabledLook (*redoButton, ! typed.undone.empty());
    if (const juce::String key = juce::String (k) + "," + juce::String (rarityOf (typed)) + "," + juce::String (f); key != shownTop) { shownTop = key; kinds->repaint(); rarity->repaint(); flavours->repaint(); }
    raritySet->poll();
    takeSet->poll();
}

void LootEditor::status (juce::String& s)
{
    if (errorTicks > 0) { s = error; return; }
    s = "Sound: " + slotName (0) + "   .   click the card to hear it, or drop a sound on a layer";
    if (typed.getParam (pTrigger) > 0.5f) s << "   .   plays on input hits";
    if (locked()) s << "   .   locked: recording is off";
}
