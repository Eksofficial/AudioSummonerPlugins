#pragma once

// What the two windows of Reaver share: the look of a mode, the switch under the name, the line on the field, the gear.

#include "ReaverProcessor.h"
#include "SkUI.h"

namespace rvl
{
    // The colours and the Book are globals of the plugin's binary, shared by every open window of it. Each window puts its own on before it
    // paints (wear() does nothing when they are on already), so a Swing and a Spell window stand side by side.
    struct Look
    {
        int mode = 0, element = 0;
        bool operator== (const Look& o) const { return mode == o.mode && (mode == rvm::mSwing || element == o.element); }
    };

    // Spell's window follows the Element: accent, bright accent, a second (complementary) colour and the dark glow
    struct ElementLook { juce::Colour accent, hi, second, glow; };
    inline ElementLook elementLook (int e)
    {
        static const ElementLook l[6] = {
            { juce::Colour (0xffa98aff), juce::Colour (0xffcfbcff), juce::Colour (0xff4fd3ff), juce::Colour (0xff1a1433) },   // Arcane: violet and cyan
            { juce::Colour (0xffff7a2e), juce::Colour (0xffffb26b), juce::Colour (0xffffd45c), juce::Colour (0xff331408) },   // Fire: ember and gold
            { juce::Colour (0xff6fd8ff), juce::Colour (0xffbaf0ff), juce::Colour (0xffc7a4ff), juce::Colour (0xff0e2433) },   // Frost: ice and lilac
            { juce::Colour (0xff8f7bff), juce::Colour (0xffc3a6ff), juce::Colour (0xffff62b8), juce::Colour (0xff1c1236) },   // Shadow: indigo and magenta
            { juce::Colour (0xfff2e45c), juce::Colour (0xfffff5ae), juce::Colour (0xffa57cff), juce::Colour (0xff2a2808) },   // Storm: yellow-white and violet
            { juce::Colour (0xffffd98a), juce::Colour (0xfffff0c9), juce::Colour (0xfff2a9c9), juce::Colour (0xff332a10) } }; // Holy: pale gold and rose
        return l[juce::jlimit (0, 5, e)];
    }

    inline void wear (Look l)
    {
        static Look on { -1, -1 };
        if (on == l) return;
        on = l;
        if (l.mode == rvm::mSwing)
        {
            skc::grimoireAccent() = { juce::Colour (0xffe0566a), juce::Colour (0xfff7d9a8), juce::Colour (0xffb08c8c), juce::Colour (0xff1c1416) };
            skc::bookNo = 3;
        }
        else
        {
            const auto e = elementLook (l.element);
            skc::grimoireAccent() = { e.accent, e.hi, e.second, e.glow };
            skc::bookNo = 2;
        }
        skc::applyStyle();
    }

    inline Look lookOf (const ReaverProcessor& p, int mode) { return { mode, mode == rvm::mSpell ? juce::jlimit (0, 5, juce::roundToInt (p.getParam (rvm::sp::pElement))) : 0 }; }

    inline void repaintAll (juce::Component& c)
    {
        c.repaint();
        for (auto* k : c.getChildren()) repaintAll (*k);
    }

    // a box of the window: its corners are cut in the grimoire look (SkGrimoireHand.h)
    inline juce::Path boxPath (juce::Rectangle<float> r, float radius)
    {
       #ifdef SK_GRIMOIRE_HAND
        return sk::gm::cut (r, radius * 1.7f);
       #else
        juce::Path p; p.addRoundedRectangle (r, radius); return p;
       #endif
    }

    //==========================================================================
    // SWING | SPELL, under the plugin's name
    class ModeSwitch : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit ModeSwitch (ReaverProcessor& p) : proc (p)
        {
            setTooltip (p.paramHelp (rvm::pMode));
            sk::help::setTipTitle (*this, "Mode");
            setMouseCursor (juce::MouseCursor::PointingHandCursor);
        }
        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat().reduced (0.75f);
            const int on = proc.side();
            const float half = b.getWidth() * 0.5f;
            g.setColour (skc::bg.withAlpha (0.55f));
            g.fillPath (boxPath (b, 3.5f));
            for (int i = 0; i < 2; ++i)
            {
                const juce::Rectangle<float> r (b.getX() + half * (float) i, b.getY(), half, b.getHeight());
                if (i == on)
                {
                    g.setColour (skc::brass.withAlpha (0.42f));
                    g.fillPath (boxPath (r.reduced (2.0f), 2.5f));
                    const juce::Point<float> c (r.getX() + 15.0f, r.getCentreY());
                    juce::Path d;
                    d.addQuadrilateral (c.x, c.y - 4.0f, c.x + 4.0f, c.y, c.x, c.y + 4.0f, c.x - 4.0f, c.y);
                    g.setColour (skc::brass);
                    g.fillPath (d);
                }
                g.setColour (i == on ? skc::text : (i == over ? skc::text.withAlpha (0.85f) : skc::dim.brighter (0.15f)));
                g.setFont (skc::title (13.5f));
                g.drawText (rvm::kModes[i], i == on ? r.withTrimmedLeft (12.0f) : r, juce::Justification::centred, false);
            }
            g.setColour (skc::brass.withAlpha (0.95f));
            g.strokePath (boxPath (b, 3.5f), juce::PathStrokeType (1.3f));
        }
        void mouseMove (const juce::MouseEvent& e) override { hover (e.x < getWidth() / 2 ? 0 : 1); }
        void mouseExit (const juce::MouseEvent&) override { hover (-1); }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (getLocalBounds().contains (e.getPosition())) proc.setSide (e.x < getWidth() / 2 ? 0 : 1);   // (the window follows by itself: ReaverEditor)
        }
    private:
        void hover (int i) { if (i != over) { over = i; repaint(); } }
        ReaverProcessor& proc;
        int over = -1;
    };
    inline constexpr int kSwitchX = 75, kSwitchY = 38, kSwitchW = 176, kSwitchH = 20;   // (clear of the name above it)

    //==========================================================================
    // Two short lines on the field: how this mode works, and what happens to the track
    inline void drawFieldNote (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& a, const juce::String& b)
    {
        g.setColour (skc::bg.withAlpha (0.82f));
        g.fillPath (boxPath (r, 3.5f));
        g.setColour (skc::brass.withAlpha (0.4f));
        g.strokePath (boxPath (r.reduced (0.5f), 3.5f), juce::PathStrokeType (1.0f));
        g.setFont (skc::sans (10.5f));
        g.setColour (skc::text.withAlpha (0.86f));
        const auto t = r.reduced (8.0f, 2.0f).toNearestInt();
        g.drawFittedText (a, t.withHeight (t.getHeight() / 2), juce::Justification::centredLeft, 1, 0.8f);
        g.drawFittedText (b, t.withTrimmedTop (t.getHeight() / 2), juce::Justification::centredLeft, 1, 0.8f);
    }

    //==========================================================================
    class GearButton : public juce::Button
    {
    public:
        GearButton() : juce::Button ("extras") {}
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const auto b = getLocalBounds().toFloat().reduced (3.0f);
            const auto c = b.getCentre();
            const float r = b.getWidth() * 0.5f;
            g.setColour (down || over ? skc::text : skc::brass);
            for (int i = 0; i < 8; ++i)
            {
                const float a = (float) i / 8.0f * juce::MathConstants<float>::twoPi;
                g.drawLine (c.x + std::cos (a) * r * 0.7f, c.y + std::sin (a) * r * 0.7f, c.x + std::cos (a) * r, c.y + std::sin (a) * r, 2.2f);
            }
            g.drawEllipse (c.x - r * 0.68f, c.y - r * 0.68f, r * 1.36f, r * 1.36f, 1.4f);
            g.drawEllipse (c.x - r * 0.26f, c.y - r * 0.26f, r * 0.52f, r * 0.52f, 1.2f);
        }
    };

    // a button for a call-out: rows of 26 px, then its buttons
    class PanelBase : public juce::Component, protected juce::Timer
    {
    public:
        explicit PanelBase (ReaverProcessor& p)
            : proc (p), phones (p, p.headphonesParam(), "Headphones (Binaural)"), lfe (p, p.lfeParam(), "LFE Send"),
              lock (p, p.lockParam(), "Lock Randomness (repeatable)") {}
        void paint (juce::Graphics& g) override { g.fillAll (skc::bg); }
    protected:
        void timerCallback() override
        {
            // the same rule as the kit's output section: LFE and Headphones only matter in some output modes
            const bool surround = proc.getOutputMode() >= 2;
            lfe.setDimmed (! surround, "5.1 / 7.1 only");
            phones.setAlpha (surround ? 0.4f : 1.0f);
            phones.setInterceptsMouseClicks (! surround, ! surround);
        }
        void stack (std::initializer_list<juce::Component*> rows, int& y)
        {
            for (auto* c : rows) { addAndMakeVisible (c); c->setBounds (10, y, 300, 22); y += 26; }
        }
        ReaverProcessor& proc;
        sk::ui::ToggleRow phones;
        sk::ui::Row lfe;
        sk::ui::ToggleRow lock;
    };
}
