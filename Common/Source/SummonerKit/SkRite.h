#pragma once

// Rites: Cantrips II. The small Audio Summoner plugins with a ritual circle for
// a face. No pixels: everything is vector, and the window scales smoothly.
//
//   - A dark window with a circle stage (rings, ticks) that each plugin fills
//     with its own scene (Stage), and sigil dials (Node) standing on the ring
//   - one row of big buttons and a drag-out chip along the bottom
//   - the settings drawer (gear) and the about page (?), vector too
//   - DragSet: a handle for dragging one or several rendered files into your DAW
// The engine side is the same Summoner Kit processor as everything else.
// Palette and look are set per plugin through pal() in createEditor.

#include "SkUI.h"
#include "SkRenderer.h"
#include "SkPresetPanel.h"
#include "SkLight.h"
#ifdef SK_GRIMOIRE
 #include "SkGrimoire.h"   // opt-in look (summoner_grimoire in plugin.cmake)
#endif
#include <algorithm>
#include <functional>
#include <vector>

namespace sk::rite
{
    //==========================================================================
    struct Palette
    {
        juce::Colour bg { 0xff120d0f }, panel { 0xff15101a }, line { 0xff3a2f3e }, ink { 0xffeee3d4 }, dim { 0xff9a8a98 },
                     accent { 0xffe0482f }, accent2 { 0xffefe3cf }, glow { 0xffff7a4a };
    };
    inline Palette& pal() { static Palette p; return p; }
    inline bool& dialsOnCard() { static bool v = false; return v; }   // light mode: the dials and the stage sit on a dark card (the plugin draws it)
    inline Palette& screenPal() { static Palette p; return p; }   // light mode: the dark palette, for the dark screens a plugin keeps
   #ifdef SK_GRIMOIRE
    inline const Palette& screenOrPal() { return screenPal(); }   // the screens have their own ground in both looks
   #else
    inline const Palette& screenOrPal() { return sk::lightmode::on() ? screenPal() : pal(); }   // light mode: a plugin's own dark screen (its dials stay on the paper)
   #endif
   #ifdef SK_GRIMOIRE_KEEP
    inline const Palette& cardOrPal() { return sk::lightmode::on() ? screenPal() : pal(); }   // the stage draws on a dark disc in both looks
    void keepPalette();
   #else
    inline const Palette& cardOrPal() { return sk::lightmode::on() && dialsOnCard() ? screenPal() : pal(); }
   #endif

    // Light mode (SkLight.h): a plugin calls this last in its palette function; with the mode on the dark greys become light greys (accents stay)
    inline void applyLight()
    {
       #ifdef SK_GRIMOIRE_KEEP
        keepPalette();
        return;
       #endif
        if (! sk::lightmode::on()) return;
        auto& P = pal();
        screenPal() = P;
        P.bg = sk::lightmode::toneCream (0.66f); P.panel = sk::lightmode::toneCream (0.80f); P.line = sk::lightmode::toneCream (0.50f);
        P.ink = sk::lightmode::toneCream (0.06f); P.dim = sk::lightmode::toneCream (0.30f); P.accent2 = sk::lightmode::toLight (P.accent2);
       #ifdef SK_LIGHT_PARCHMENT
        P.accent = P.accent.darker (0.55f); P.glow = P.glow.darker (0.4f);   // a pale accent must read on paper (the dark screens keep screenPal)
       #endif
    }

   #ifdef SK_GRIMOIRE
    // The grimoire skin's greys with a plugin's own accent (a shade deeper on paper). screenPal() keeps the dark ones for the screens.
    inline void grimoirePalette (juce::Colour accent, juce::Colour glowCol)
    {
        auto set = [&] (Palette& p, const sk::gm::Theme& t, bool paper)
        {
            p.bg = juce::Colour (t.bg); p.panel = juce::Colour (t.card); p.line = juce::Colour (t.track); p.ink = juce::Colour (t.ink); p.dim = juce::Colour (t.dim);
            p.accent = paper ? sk::gm::deeper (accent) : accent; p.accent2 = juce::Colour (t.ink); p.glow = paper ? sk::gm::deeper (glowCol) : glowCol;
        };
        set (screenPal(), sk::gm::screenTheme(), false);
        screenPal().bg = juce::Colour (sk::gm::screenTheme().panel); screenPal().line = juce::Colour (0xff4a4436);
        set (pal(), sk::gm::theme(), sk::gm::day());
    }
   #endif

   #ifdef SK_GRIMOIRE_KEEP
    // Called (through applyLight) once a plugin has set its own palette: Dark is that palette with the grimoire shapes; Light is the parchment.
    inline void keepPalette()
    {
        const auto own = pal();
        if (sk::gm::day()) { grimoirePalette (own.accent, own.glow); return; }
        auto& t = sk::gm::ownDark();
        const auto argb = [] (juce::Colour c) { return (juce::uint32) c.getARGB(); };
        t.bg = argb (own.bg); t.panel = argb (own.panel); t.card = argb (own.panel.interpolatedWith (own.line, 0.25f)); t.well = argb (own.bg.darker (0.4f));
        t.track = argb (own.line); t.ink = argb (own.ink); t.dim = argb (own.dim); t.gold = argb (own.accent.interpolatedWith (own.bg, 0.2f));
        t.ember = argb (own.accent); t.emberHi = argb (own.glow); t.fill = argb (own.accent); t.fillInk = argb (own.bg);
        screenPal() = own;
    }
   #endif

    constexpr float kPi = juce::MathConstants<float>::pi;
    constexpr float kTwoPi = juce::MathConstants<float>::twoPi;

    // Rites use the shared Summoner fonts (docs/design-system): IM Fell English SC for labels and titles,
    // Spectral for values. (cinzel() and mono() keep their names; the plugins call them everywhere.)
   #ifdef SK_GRIMOIRE
    inline juce::Font cinzel (float height) { return sk::gm::book (height * 1.18f); }
    inline juce::Font mono (float height, float kern = 0.08f) { return sk::gm::book ((height + 1.0f) * 1.1f).withExtraKerningFactor (kern * 0.2f); }
   #else
    inline juce::Font cinzel (float height) { return grimoire::display (height * 1.12f); }

    inline juce::Font mono (float height, float kern = 0.08f)
    {
        return grimoire::body (height + 1.0f).withExtraKerningFactor (kern * 0.4f);
    }
   #endif

    // A point on a circle: 0 is straight up, angles run clockwise (radians).
    inline juce::Point<float> onCircle (juce::Point<float> c, float r, float a) { return { c.x + std::sin (a) * r, c.y - std::cos (a) * r }; }

    inline void glow (juce::Graphics& g, juce::Point<float> p, float radius, juce::Colour c, float alpha)
    {
        if (alpha <= 0.004f) return;
        g.setGradientFill (juce::ColourGradient (c.withAlpha (juce::jlimit (0.0f, 1.0f, alpha)), p.x, p.y, c.withAlpha (0.0f), p.x + radius, p.y, true));
        g.fillEllipse (p.x - radius, p.y - radius, radius * 2.0f, radius * 2.0f);
    }

    // A ring of ticks; every majorEvery-th is longer.
    inline void tickRing (juce::Graphics& g, juce::Point<float> c, float r, int n, float len, juce::Colour col, float rot = 0.0f, int majorEvery = 0, float thick = 1.0f)
    {
        g.setColour (col);
        for (int i = 0; i < n; ++i)
        {
            const bool major = majorEvery > 0 && i % majorEvery == 0;
            const float a = rot + kTwoPi * (float) i / (float) n;
            g.drawLine (juce::Line<float> (onCircle (c, r, a), onCircle (c, r + len * (major ? 2.0f : 1.0f), a)), major ? thick * 1.4f : thick);
        }
    }

    inline void arc (juce::Graphics& g, juce::Point<float> c, float r, float from, float to, juce::Colour col, float thick)
    {
        if (to <= from) return;
        juce::Path p;
        p.addCentredArc (c.x, c.y, r, r, 0.0f, from, to, true);
        g.setColour (col);
        g.strokePath (p, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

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
            setColour (juce::PopupMenu::headerTextColourId, P.accent);
            setColour (juce::PopupMenu::highlightedBackgroundColourId, P.line);
            setColour (juce::PopupMenu::highlightedTextColourId, P.ink);
            setColour (juce::AlertWindow::backgroundColourId, P.panel);
            setColour (juce::AlertWindow::textColourId, P.ink);
            setColour (juce::AlertWindow::outlineColourId, P.accent);
            setColour (juce::TextEditor::backgroundColourId, P.bg);
            setColour (juce::TextEditor::textColourId, P.ink);
            setColour (juce::TextEditor::outlineColourId, P.line);
            setColour (juce::TextButton::buttonColourId, P.bg);
            setColour (juce::TextButton::textColourOffId, P.ink);
            setColour (juce::TooltipWindow::backgroundColourId, P.panel);   // the tip card (SkHelp.h)
            setColour (juce::TooltipWindow::textColourId, P.ink);
            setColour (juce::TooltipWindow::outlineColourId, P.accent);
        }
       #ifdef SK_GRIMOIRE
        juce::Font getPopupMenuFont() override { return sk::gm::book (menuFont * 0.95f); }
       #else
        juce::Font getPopupMenuFont() override { return grimoire::body (menuFont); }   // menus in the house serif, as the Hand windows
       #endif
       #ifdef SK_GRIMOIRE
        // the dialogs (the licence key, save a preset) in the grimoire lettering, with its keys
        juce::Font getAlertWindowTitleFont() override { return sk::gm::book (18.0f); }
        juce::Font getAlertWindowMessageFont() override { return sk::gm::book (13.5f); }
        juce::Font getAlertWindowFont() override { return sk::gm::book (13.5f); }
        juce::Font getTextButtonFont (juce::TextButton& b, int h) override { return b.findParentComponentOfClass<juce::AlertWindow>() != nullptr ? sk::gm::book (13.5f) : juce::LookAndFeel_V4::getTextButtonFont (b, h); }
        void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& c, bool over, bool down) override
        {
            if (! (b.findParentComponentOfClass<juce::AlertWindow>() != nullptr)) { juce::LookAndFeel_V4::drawButtonBackground (g, b, c, over, down); return; }
            const auto r = b.getLocalBounds().toFloat().reduced (1.5f);
            sk::gm::key (g, r, false, over, down);
        }
       #endif
        // opt-in (Editor::menuSize): a bigger font and taller rows for the preset menu; 0 keeps JUCE's own row height
        float menuFont = 15.0f;
        int menuRowH = 0;
        void getIdealPopupMenuItemSize (const juce::String& text, bool isSeparator, int standardHeight, int& w, int& h) override
        {
            juce::LookAndFeel_V4::getIdealPopupMenuItemSize (text, isSeparator, menuRowH > 0 && ! isSeparator ? menuRowH : standardHeight, w, h);
        }
    };

    //==========================================================================
    // A sigil dial: a ring of light that fills with the value. Drag up and down
    // (or left and right), double-click for the default. Choices step.
    class Node : public juce::Slider
    {
    public:
        Node (SkProcessorBase& p, int param, juce::String label)
            : info (p.info (param)), name (label.isEmpty() ? juce::String (p.info (param).name) : std::move (label)), proc (p), index (param)
        {
            if (p.linkOn()) ring.start (*this);   // Summoner Link: a ring shows how far Puppeteer moves the dial
            setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            setMouseDragSensitivity (190);
            setTooltip (p.paramHelp (param));
            sk::help::setTipTitle (*this, juce::String (p.info (param).name));   // the tip card's heading
            attachment = std::make_unique<juce::SliderParameterAttachment> (*p.state->getParameter (info.id), *this, nullptr);
            setDoubleClickReturnValue (true, info.def);
        }

        float lit = 0.0f;   // 0..1: set by the plugin to make the dial glow with what the stage is doing
        // opt-in: the dial shows and turns values that are no parameters (Caltrop's rows 2 and 3): read and write take a parameter's
        // number, the dial's own or that of its random amount. retarget (nullptr, nullptr) goes back to the parameter.
        std::function<float (int)> read; std::function<void (int, float)> write;
        void retarget (std::function<float (int)> r, std::function<void (int, float)> w)
        {
            if (! r && ! read) return;
            onValueChange = nullptr; read = std::move (r); write = std::move (w);
            if (read) { attachment.reset(); setValue (read (index), juce::dontSendNotification); onValueChange = [this] { write (index, (float) getValue()); }; }
            else attachment = std::make_unique<juce::SliderParameterAttachment> (*proc.state->getParameter (info.id), *this, nullptr);
            repaint();
        }
        void sync() { if (read && ! isMouseButtonDown()) if (const float v = read (index); std::abs (v - (float) getValue()) > 1.0e-4f) { setValue (v, juce::dontSendNotification); repaint(); } }
        float amount() const { return read ? read (scatter) : proc.getParam (scatter); }
        // opt-in: a dial whose meaning changes with another setting. labelFn gives the name now,
        // valueFn the text for a value (set both before the dial is shown; null = the parameter's own name and format)
        std::function<juce::String()> labelFn;
        std::function<juce::String (double)> valueFn;
        // opt-in: the parameter of the dial's random amount (SkScatter.h): a right-drag turns it, a pale arc shows how far a hit may move the dial
        int scatter = -1;
        void mouseDown (const juce::MouseEvent& e) override { if (scatter < 0 || ! e.mods.isPopupMenu()) { juce::Slider::mouseDown (e); return; } if (auto* q = proc.state->getParameter (proc.info (scatter).id)) { scattering = true; scatterFrom = read ? q->convertTo0to1 (amount()) : q->getValue(); if (! read) q->beginChangeGesture(); } }
        void mouseDrag (const juce::MouseEvent& e) override { if (! scattering) { juce::Slider::mouseDrag (e); return; } if (auto* q = proc.state->getParameter (proc.info (scatter).id)) { const float to = juce::jlimit (0.0f, 1.0f, scatterFrom + (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) / 170.0f); if (read) write (scatter, q->convertFrom0to1 (to)); else q->setValueNotifyingHost (to); } repaint(); }
        void mouseUp (const juce::MouseEvent& e) override { if (! scattering) { juce::Slider::mouseUp (e); return; } scattering = false; if (auto* q = proc.state->getParameter (proc.info (scatter).id)) { const bool clear = ! e.mouseWasDraggedSinceMouseDown(); if (read) { if (clear) write (scatter, 0.0f); } else { if (clear) q->setValueNotifyingHost (0.0f); q->endChangeGesture(); } } repaint(); }
        int param() const { return index; }
        void pollScatter() { if (scatter >= 0) if (const float s = amount(); s != scatterSeen) { scatterSeen = s; repaint(); } }
        float choiceFont = 9.5f, choiceBoxW = 40.0f;   // opt-in: a smaller, wider value for a choice dial with a long word
       #ifdef SK_GRIMOIRE
        // the dial's size in the grimoire look. number: the value stands in it; else a needle, and the value only under the hand
        float gmR = 22.0f, gmCy = 33.0f, gmLabelY = 71.0f, gmScale = 1.0f;
       #ifdef SK_GRIMOIRE_KEEP
        bool gmNumber = true;   // the released Rites keep their value in the dial
       #else
        bool gmNumber = false;
       #endif
        void paintGrimoire (juce::Graphics& g)
        {
            const auto& P = pal();
            const auto& T = sk::gm::theme();
            const auto b = getLocalBounds().toFloat();
            const juce::Point<float> c (b.getCentreX(), gmCy);
            const float norm = juce::jlimit (0.0f, 1.0f, sk::motion::animate (*this, (float) valueToProportionOfLength (getValue()), 0.002f).v);
            const bool hot = isMouseOverOrDragging(), big = gmR > 28.0f;
            const float from = -kPi * 0.75f, to = kPi * 0.75f, R = gmR, r = gmR - (big ? 5.0f : 2.5f);
            const auto face = juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c);
           #ifdef SK_GRIMOIRE_SLEEK
            if (info.kind != 2)
            {
                sk::gm::softKnob (g, c, r - 4.0f, from, to, from + (to - from) * norm);
                arc (g, c, R + 4.5f, from, from + (to - from) * norm, P.accent.withAlpha (hot ? 0.95f : 0.7f), 2.0f);
                if (ringOff != 0.0f) { const float a0 = from + (to - from) * norm, a1 = from + (to - from) * juce::jlimit (0.0f, 1.0f, norm + ringOff); arc (g, c, R + 8.0f, juce::jmin (a0, a1), juce::jmax (a0, a1), P.accent.withAlpha (0.85f), 2.0f); }
                g.setColour (P.ink); g.setFont (sk::gm::book (big ? 13.0f : 10.5f));
                g.drawFittedText (valueFn ? valueFn (getValue()) : skc::formatValue (info, getValue()), juce::Rectangle<float> (r * 1.4f, 16.0f).withCentre (c).toNearestInt(), juce::Justification::centred, 1, 0.6f);
                g.setColour (P.dim); g.setFont (sk::gm::book ((big ? 12.5f : 11.0f) / gmScale));
                g.drawFittedText (labelFn ? labelFn() : name, juce::Rectangle<float> (b.getWidth() + 12.0f, 16.0f).withCentre ({ c.x, gmLabelY }).toNearestInt(), juce::Justification::centred, 1, 0.75f);
                return;
            }
           #endif

            g.setColour (juce::Colours::black.withAlpha (sk::gm::day() ? 0.07f : 0.16f)); g.fillEllipse (face.expanded (5.0f).translated (0.0f, 4.0f));
            g.setColour (juce::Colours::black.withAlpha (sk::gm::day() ? 0.08f : 0.22f)); g.fillEllipse (face.expanded (2.0f).translated (0.0f, 3.0f));
            glow (g, c, R * 1.5f, P.glow, 0.22f * lit + (hot ? 0.09f : 0.0f));
            g.setColour (juce::Colour (T.card)); g.fillEllipse (face);
            g.setColour (sk::gm::gold (0.7f)); g.drawEllipse (face, 1.0f);
            g.setColour (sk::gm::gold (0.22f)); g.drawEllipse (face.reduced (big ? 4.0f : 2.8f), 0.8f);
            const float across = gmNumber ? juce::GlyphArrangement::getStringWidth (sk::gm::book (15.5f), valueFn ? valueFn (getValue()) : skc::formatValue (info, getValue())) : 0.0f;
            for (int i = 0; i < 4; ++i)
                if (i % 2 == 0 || across < r * 1.46f - 9.0f)   // (the ones at the sides make way for a long value)
                    sk::gm::diamond (g, onCircle (c, r * 0.73f, (float) i * kPi * 0.5f), big ? 2.0f : 1.1f, sk::gm::gold (0.75f));
            arc (g, c, R, from, to, P.line.withAlpha (0.75f), 1.4f);
            const auto tip = onCircle (c, R, from + (to - from) * norm);
            if (info.kind == 2)
            {
                const int n = juce::jmax (2, info.numChoices), cur = (int) std::lround (getValue());
                for (int i = 0; i < n; ++i)
                {
                    const auto pt = onCircle (c, R, from + (to - from) * (float) i / (float) (n - 1));
                    sk::gm::diamond (g, pt, i == cur ? (big ? 5.0f : 3.6f) : 2.2f, i == cur ? P.ink : P.line);
                }
            }
            else
            {
                if (hot || lit > 0.0f) arc (g, c, R, from, from + (to - from) * norm, P.accent.withAlpha (0.3f), big ? 6.5f : 5.0f);
                arc (g, c, R, from, from + (to - from) * norm, P.accent, big ? 3.0f : 2.4f);
                sk::gm::diamond (g, tip, big ? 6.0f : 4.2f, P.ink);
            }
            if (scatter >= 0)
                if (const float by = 0.005f * amount(); by > 0.0f)
                    arc (g, c, r - 3.0f, from + (to - from) * juce::jmax (0.0f, norm - by), from + (to - from) * juce::jmin (1.0f, norm + by), P.accent.withAlpha (scattering ? 0.9f : 0.55f), 2.0f);
            if (ringOff != 0.0f)
            {
                const float a0 = from + (to - from) * norm, a1 = from + (to - from) * juce::jlimit (0.0f, 1.0f, norm + ringOff);
                arc (g, c, R + 4.0f, juce::jmin (a0, a1), juce::jmax (a0, a1), P.accent.withAlpha (0.85f), 2.0f);
                sk::gm::diamond (g, onCircle (c, R + 4.0f, a1), 2.6f, P.ink);
            }
            {
                auto& tac = sk::tactile::of (*this);
                tac.maxed (info.kind != 2 && ! valueFn && norm >= 0.995f);
                sk::tactile::drawRunes (g, tac, c, R, from, to, 9.0f, P.glow, P.accent2, b);
            }
            const auto txt = scattering ? juce::String (juce::CharPointer_UTF8 ("\xc2\xb1")) + juce::String (juce::roundToInt (amount() * 0.5f)) + " %" : valueFn ? valueFn (getValue()) : skc::formatValue (info, getValue());
            vtick.changed (txt);
            const bool choice = info.kind == 2 || (bool) valueFn;
            const bool words = gmNumber || scattering || info.kind == 2 || isMouseOverOrDragging();
            if (words)
            {
                g.setColour (vtick.colour (P.ink, P.ink));
                const float px = big ? 15.5f : (txt.length() > 6 ? 9.5f : 11.5f);
                g.setFont (sk::gm::book (px));
                const float w = big ? juce::jmax (52.0f, choiceBoxW) : juce::jmax (36.0f, choiceBoxW - 2.0f);
                g.drawFittedText (txt, juce::Rectangle<float> (w, big ? 24.0f : 22.0f).withCentre (c.translated (0.0f, vtick.offset() - 1.0f)).toNearestInt(), juce::Justification::centred, choice ? 2 : 1, 0.7f);
            }
            else
            {
                const float a = from + (to - from) * norm;
                g.setColour (P.ink);
                g.drawLine (juce::Line<float> (onCircle (c, r * 0.12f, a), onCircle (c, r * 0.64f, a)), 1.8f);
            }
            const auto label = labelFn ? labelFn() : name;
            g.setFont (sk::gm::book ((big ? 13.8f : 12.0f) / gmScale).withExtraKerningFactor (0.06f));
            const float lh = 16.0f, lw = juce::jmin (b.getWidth(), juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), label) + 16.0f);
            const auto lr = juce::Rectangle<float> (lw, lh).withCentre ({ c.x, gmLabelY });
            if (! big)   // a small plate under the name: the machines' dials stand on the rings
            {
                const auto plate = lr.withWidth (juce::jmax (lw, 50.0f)).withCentre (lr.getCentre()).reduced (0.0f, 0.5f);
                g.setColour (juce::Colour (T.panel).withAlpha (sk::gm::day() ? 0.8f : 0.85f));
                g.fillRoundedRectangle (plate, 5.0f);
            }
            g.setColour (P.ink);
            g.drawFittedText (label, lr.expanded (6.0f, 1.0f).toNearestInt(), juce::Justification::centred, 1, 0.75f);
        }
       #endif

        void paint (juce::Graphics& g) override
        {
           #ifdef SK_GRIMOIRE
            paintGrimoire (g);
            return;
           #endif
            const auto& P = cardOrPal();
            const auto b = getLocalBounds().toFloat();
            const juce::Point<float> c (b.getCentreX(), 33.0f);
            const float R = 24.0f;
            // a preset glides the dial slowly to its new place (preset flip, SkAnim.h); a drag follows the hand exactly
            const float norm = juce::jlimit (0.0f, 1.0f, sk::motion::animate (*this, (float) valueToProportionOfLength (getValue()), 0.002f).v);
            const bool hot = isMouseOverOrDragging();
            const float from = -kPi * 0.75f, to = kPi * 0.75f;

            // (the dials stay as they are with card effects on: a Rite's effects are the stone behind them and the embers)
            g.setColour (P.bg.withAlpha (0.88f));
            g.fillEllipse (c.x - R - 5.0f, c.y - R - 5.0f, (R + 5.0f) * 2.0f, (R + 5.0f) * 2.0f);
            glow (g, c, R * 1.7f, P.glow, 0.10f + 0.4f * lit + (hot ? 0.12f : 0.0f));
            arc (g, c, R, from, to, P.line, 1.8f);
            for (int t = 0; t <= 6; ++t)
            {
                const float a = from + (to - from) * (float) t / 6.0f;
                g.setColour (P.line.withAlpha (0.9f));
                g.drawLine (juce::Line<float> (onCircle (c, R + 4.0f, a), onCircle (c, R + 7.0f, a)), 1.0f);
            }
            if (info.kind == 2)
            {
                // a choice: a dot on each step
                const int n = juce::jmax (2, info.numChoices);
                const int cur = (int) std::lround (getValue());
                for (int i = 0; i < n; ++i)
                {
                    const auto pt = onCircle (c, R, from + (to - from) * (float) i / (float) (n - 1));
                    g.setColour (i == cur ? P.accent : P.line);
                    g.fillEllipse (pt.x - (i == cur ? 3.2f : 1.8f), pt.y - (i == cur ? 3.2f : 1.8f), i == cur ? 6.4f : 3.6f, i == cur ? 6.4f : 3.6f);
                }
            }
            else
            {
                arc (g, c, R, from, from + (to - from) * norm, P.accent.withAlpha (0.55f), 5.0f);
                arc (g, c, R, from, from + (to - from) * norm, P.accent, 2.2f);
                const auto tip = onCircle (c, R, from + (to - from) * norm);
                glow (g, tip, 9.0f, P.glow, 0.7f);
                g.setColour (P.accent2);
                g.fillEllipse (tip.x - 2.6f, tip.y - 2.6f, 5.2f, 5.2f);
            }

            if (scatter >= 0)
                if (const float by = 0.005f * amount(); by > 0.0f)
                    arc (g, c, R - 5.0f, from + (to - from) * juce::jmax (0.0f, norm - by), from + (to - from) * juce::jmin (1.0f, norm + by), P.accent2.withAlpha (scattering ? 0.9f : 0.5f), 2.0f);

            // Summoner Link (only on a linked plugin): Puppeteer's offset as a thin outer arc from the setting
            if (ringOff != 0.0f)
            {
                const float a0 = from + (to - from) * norm;
                const float a1 = from + (to - from) * juce::jlimit (0.0f, 1.0f, norm + ringOff);
                arc (g, c, R + 4.0f, juce::jmin (a0, a1), juce::jmax (a0, a1), P.accent2.withAlpha (0.85f), 2.0f);
                const auto mt = onCircle (c, R + 4.0f, a1);
                g.setColour (P.ink);
                g.fillEllipse (mt.x - 2.0f, mt.y - 2.0f, 4.0f, 4.0f);
            }

            // a dial at its maximum gives off a few small runes (SkTactile.h)
            {
                auto& tac = sk::tactile::of (*this);
                tac.maxed (info.kind != 2 && ! valueFn && norm >= 0.995f);
                sk::tactile::drawRunes (g, tac, c, R, from, to, 9.0f, P.glow, P.accent2);
            }

            // the value, in the middle
            g.setColour (hot ? P.ink : P.accent2.withAlpha (0.9f));
            const auto txt = scattering ? juce::String (juce::CharPointer_UTF8 ("\xc2\xb1")) + juce::String (juce::roundToInt (amount() * 0.5f)) + " %" : valueFn ? valueFn (getValue()) : skc::formatValue (info, getValue());
            vtick.changed (txt);   // value tick: the number hops and brightens when it changes
            g.setColour (vtick.colour (hot ? P.ink : P.accent2.withAlpha (0.9f), P.ink));
            if (info.kind == 2 || valueFn)
            {
                g.setFont (cinzel (choiceFont));
                g.drawFittedText (valueFn ? txt : txt.toUpperCase(), juce::Rectangle<int> ((int) (c.x - choiceBoxW * 0.5f), (int) (c.y - 11 + vtick.offset()), (int) choiceBoxW, 22), juce::Justification::centred, 2, 0.8f);
            }
            else
            {
                g.setFont (mono (txt.length() > 6 ? 8.5f : 10.0f, 0.0f));
                g.drawText (txt, juce::Rectangle<float> (c.x - 22.0f, c.y - 7.0f + vtick.offset(), 44.0f, 14.0f), juce::Justification::centred, false);
            }

            g.setColour (hot ? P.ink : P.dim);
            g.setFont (cinzel (10.0f).withExtraKerningFactor (0.1f));
            g.drawFittedText ((labelFn ? labelFn() : name).toUpperCase(), juce::Rectangle<float> (0.0f, 64.0f, b.getWidth(), 14.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
        }

    private:
        struct Ring : juce::Timer
        {
            Node* n = nullptr;
            void start (Node& node) { n = &node; startTimerHz (30); }
            void timerCallback() override
            {
                const float o = n->proc.linkOffset (n->index);
                if (std::abs (o - n->ringOff) > 0.002f || (o == 0.0f) != (n->ringOff == 0.0f)) { n->ringOff = o; n->repaint(); }
            }
        };
        const ParamInfo& info;
        juce::String name;
        std::unique_ptr<juce::SliderParameterAttachment> attachment;
        SkProcessorBase& proc;
        int index = 0;
        float ringOff = 0.0f, scatterFrom = 0.0f, scatterSeen = 0.0f;
        bool scattering = false;
        Ring ring;
        sk::anim::ValueTick vtick { *this };
    };

    //==========================================================================
    // A big button: a thin lit outline and spaced capitals.
    class RiteButton : public juce::Button
    {
    public:
        explicit RiteButton (const juce::String& text) : juce::Button (text) {}
        bool busy = false;
        int wantW = 0;   // opt-in: a width of its own in the bottom row (the others share what is left)
        sk::tactile::CornerFx corners { *this };

       #ifdef SK_GRIMOIRE
        bool gmFramed = false;   // opt-in: a panel with a double line and an ember diamond (the machines' Cast lots)
       #endif
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const auto& P = pal();
            const auto b = getLocalBounds().toFloat().reduced (1.5f);
            const bool on = getToggleState();
           #ifdef SK_GRIMOIRE
            {
                const auto q = b.withTrimmedBottom (1.5f);
                const float alpha = isEnabled() ? 1.0f : 0.45f;
                if (gmFramed && ! on)
                    sk::gm::panel (g, q.translated (0.0f, down ? 1.0f : 0.0f), 7.0f, juce::Colour (sk::gm::theme().panel), over ? 0.95f : 0.62f, 0.25f);
                else sk::gm::key (g, q, on, over, down, alpha);
                g.setColour (sk::gm::keyInk (on).withMultipliedAlpha (alpha));
                g.setFont (sk::gm::book (gmFramed ? 16.0f : 13.5f));
                auto t = q.reduced (6.0f, 0.0f);
                if (gmFramed)
                {
                    const float tw = juce::jmin (t.getWidth() - 20.0f, juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), getButtonText()));
                    const float x = t.getCentreX() - (tw + 20.0f) * 0.5f;
                    sk::gm::diamond (g, { x + 5.0f, t.getCentreY() }, 5.5f, juce::Colour (sk::gm::theme().emberHi));
                    g.setColour (sk::gm::keyInk (on));
                    g.drawFittedText (getButtonText(), juce::Rectangle<float> (x + 20.0f, t.getY(), tw + 2.0f, t.getHeight()).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
                }
                else g.drawFittedText (getButtonText(), t.toNearestInt(), juce::Justification::centred, 1, 0.75f);
                if (busy)
                {
                    const float a = (float) (juce::Time::getMillisecondCounter() % 1200) / 1200.0f * kTwoPi;
                    sk::gm::diamond (g, { q.getRight() - 10.0f, q.getCentreY() }, 3.0f, P.accent.withAlpha (0.55f + 0.4f * std::sin (a)));
                }
                return;
            }
           #endif
            if (skc::parch())
            {
                skc::raisedKey (g, b, 5.0f, on, over, down, P.accent, P.panel);
                g.setColour (on ? skc::parchInk() : P.ink);
                g.setFont (cinzel (11.5f).withExtraKerningFactor (0.14f));
                g.drawFittedText (getButtonText().toUpperCase(), b.toNearestInt().reduced (6, 0), juce::Justification::centred, 1, 0.75f);
                if (busy)
                {
                    const float a = (float) (juce::Time::getMillisecondCounter() % 1200) / 1200.0f * kTwoPi;
                    g.setColour ((on ? skc::parchInk() : P.accent).withAlpha (0.5f + 0.4f * std::sin (a)));
                    g.fillEllipse (b.getRight() - 12.0f, b.getCentreY() - 2.5f, 5.0f, 5.0f);
                }
                return;
            }
            corners.set (over, down);   // four small runes in the corners wake on hover (SkTactile.h); drawn last
            juce::ScopeGuard cornersLast { [&] { corners.paint (g, b, P.line, P.accent, on); } };
            g.setColour (on ? P.accent.withAlpha (0.28f) : (down ? P.accent.withAlpha (0.2f) : P.bg.withAlpha (0.9f)));
            g.fillRoundedRectangle (b, 4.0f);
            g.setColour (on || over || down ? P.accent : P.line);
            g.drawRoundedRectangle (b, 4.0f, on ? 1.8f : 1.2f);
            if (on || over) glow (g, b.getCentre(), b.getWidth() * 0.55f, P.glow, on ? 0.12f : 0.06f);
            g.setColour (on || over ? P.ink : P.accent2.withAlpha (0.85f));
            g.setFont (cinzel (11.5f).withExtraKerningFactor (0.14f));
            g.drawFittedText (getButtonText().toUpperCase(), b.toNearestInt().reduced (6, 0), juce::Justification::centred, 1, 0.75f);
            if (busy)
            {
                const float a = (float) (juce::Time::getMillisecondCounter() % 1200) / 1200.0f * kTwoPi;
                g.setColour (P.accent.withAlpha (0.5f + 0.4f * std::sin (a)));
                g.fillEllipse (b.getRight() - 12.0f, b.getCentreY() - 2.5f, 5.0f, 5.0f);
            }
        }
    };

    // Gear and question mark.
    class Glyph : public juce::Button
    {
    public:
        enum Kind { gear, help, close };
        explicit Glyph (Kind k) : juce::Button (k == gear ? "Settings" : (k == help ? "Help" : "Close")), kind (k) {}

        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const auto& P = pal();
            const auto b = getLocalBounds().toFloat().reduced (1.5f);
           #ifdef SK_GRIMOIRE
            {
                sk::gm::key (g, b.withTrimmedBottom (0.5f), false, over, down);
                const auto m = b.getCentre().translated (0.0f, -0.5f);
                g.setColour (P.ink);
                if (kind == gear)
                {
                    g.strokePath (sk::gm::diamondPath (m, 6.2f), juce::PathStrokeType (1.3f));
                    g.fillPath (sk::gm::diamondPath (m, 2.4f));
                }
                else if (kind == help) { g.setFont (sk::gm::book (17.0f)); g.drawText ("?", b, juce::Justification::centred, false); }
                else
                {
                    g.drawLine (m.x - 5.0f, m.y - 5.0f, m.x + 5.0f, m.y + 5.0f, 1.4f);
                    g.drawLine (m.x + 5.0f, m.y - 5.0f, m.x - 5.0f, m.y + 5.0f, 1.4f);
                }
                return;
            }
           #endif
            const bool pc = skc::parch();
            if (pc)
            {
                g.setColour (juce::Colours::black.withAlpha (down ? 0.05f : 0.12f)); g.fillEllipse (b.translated (0.0f, 1.6f));
                g.setGradientFill (juce::ColourGradient (P.panel, 0.0f, b.getY(), juce::Colour (0xffeee5cf), 0.0f, b.getBottom(), false));
                g.fillEllipse (b);
                g.setColour (over ? P.accent : skc::parchEdge()); g.drawEllipse (b, 1.0f);
            }
            else
            {
                g.setColour (down ? P.accent.withAlpha (0.25f) : P.bg.withAlpha (0.9f));
                g.fillEllipse (b);
                g.setColour (over ? P.accent : P.line);
                g.drawEllipse (b, 1.2f);
            }
            const auto c = b.getCentre();
            const auto ink = pc ? P.ink : (over ? P.ink : P.accent2.withAlpha (0.85f));
            g.setColour (ink);
            if (kind == gear)
            {
                tickRing (g, c, 5.0f, 8, 2.8f, ink, 0.0f, 0, 1.8f);
                g.setColour (ink);
                g.drawEllipse (c.x - 4.6f, c.y - 4.6f, 9.2f, 9.2f, 1.4f);
            }
            else if (kind == help)
            {
                g.setFont (cinzel (15.0f));
                g.drawText ("?", b, juce::Justification::centred, false);
            }
            else
            {
                g.drawLine (c.x - 5.0f, c.y - 5.0f, c.x + 5.0f, c.y + 5.0f, 1.6f);
                g.drawLine (c.x + 5.0f, c.y - 5.0f, c.x - 5.0f, c.y + 5.0f, 1.6f);
            }
        }

    private:
        Kind kind;
    };

    //==========================================================================
    // Preset chip: < name >, click the name for the list and for saving.
    class Chip : public juce::Component
    {
    public:
        explicit Chip (SkProcessorBase& p) : proc (p) {}

        void paint (juce::Graphics& g) override
        {
            const auto& P = pal();
            const auto b = getLocalBounds().toFloat().reduced (1.0f);
           #ifdef SK_GRIMOIRE
            {
                sk::gm::key (g, b.withTrimmedBottom (0.5f), false, isMouseOver(), false);
                const int at = proc.getPresetIndex();
                juce::String word = juce::isPositiveAndBelow (at, proc.numPresets()) ? proc.presetName (at) : juce::String ("Custom");
                if (proc.presetIsEdited()) word += "*";
                g.setColour (P.ink);
                g.setFont (sk::gm::book (13.5f));
                const float room = b.getWidth() - 52.0f;   // the name stays between the two zones that step (mouseDown)
                g.drawFittedText (word, juce::Rectangle<float> (b.getCentreX() - room * 0.5f, b.getY(), room, b.getHeight() - 1.0f).toNearestInt(), juce::Justification::centred, 1, 0.75f);
                g.setFont (sk::gm::book (16.0f));
                for (int side = 0; side < 2; ++side)
                {
                    const float x = side == 0 ? b.getX() + 12.0f : b.getRight() - 12.0f;   // always here, whatever the name's length, over the zones that step
                    g.drawText (juce::String::charToString ((juce::juce_wchar) (side == 0 ? 0x2039 : 0x203a)), juce::Rectangle<float> (x - 8.0f, b.getY() - 1.0f, 16.0f, b.getHeight() - 1.0f), juce::Justification::centred, false);
                }
                return;
            }
           #endif
            const bool pc = skc::parch();
            if (pc) skc::raisedKey (g, b, 5.0f, true, false, false, P.accent, P.panel);   // the name on an accent key
            else
            {
            g.setColour (P.bg.withAlpha (0.92f));
            g.fillRoundedRectangle (b, 4.0f);
            g.setColour (P.line);
            g.drawRoundedRectangle (b, 4.0f, 1.2f);
            }
            g.setColour (pc ? skc::parchInk() : P.dim);
            for (int side = 0; side < 2; ++side)
            {
                const float x = side == 0 ? 12.0f : b.getRight() - 12.0f, d = side == 0 ? 1.0f : -1.0f;
                juce::Path a;
                a.startNewSubPath (x + 3.0f * d, b.getCentreY() - 4.5f);
                a.lineTo (x - 2.0f * d, b.getCentreY());
                a.lineTo (x + 3.0f * d, b.getCentreY() + 4.5f);
                g.strokePath (a, juce::PathStrokeType (1.5f));
            }
            const int idx = proc.getPresetIndex();
            juce::String name = juce::isPositiveAndBelow (idx, proc.numPresets()) ? proc.presetName (idx) : juce::String ("Custom");
            if (proc.presetIsEdited()) name += "*";
            const float iconW = b.getHeight() - 6.0f;
            sk::sigilui::draw (g, juce::isPositiveAndBelow (idx, proc.numPresets()) ? proc.presetName (idx) : juce::String ("Custom"),
                               { b.getX() + 24.0f, b.getY() + 3.0f, iconW, iconW }, pc ? skc::parchInk() : P.accent, 1.0f);
            g.setColour (pc ? skc::parchInk() : P.ink);
            g.setFont (cinzel (11.0f).withExtraKerningFactor (0.06f));
            g.drawFittedText (name.toUpperCase(), getLocalBounds().reduced (26, 0).withTrimmedLeft ((int) iconW + 2), juce::Justification::centred, 1, 0.7f);
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            const int n = proc.numPresets();
           #if defined (SK_GRIMOIRE) && ! defined (SK_GRIMOIRE_R2)
            const int arm = 27;   // all the room beside the name: a click there steps, a click on the name opens the list
           #else
            const int arm = 22;
           #endif
            if (e.x < arm || e.x > getWidth() - arm)
            {
                const int cur = proc.getPresetIndex(), step = e.x < arm ? -1 : 1;
                if (const auto walk = grouped(); ! walk.empty())   // (in the order of the menu)
                {
                    const auto at = std::find (walk.begin(), walk.end(), cur);
                    const int k = at == walk.end() ? (step > 0 ? -1 : 0) : (int) (at - walk.begin()), all = (int) walk.size();
                    proc.applyPreset (walk[(size_t) ((k + step + all) % all)]);
                    repaint();
                    return;
                }
                const int from = juce::isPositiveAndBelow (cur, n) ? cur : (step > 0 ? -1 : 0);
                if (n > 0) proc.applyPreset ((from + step + n) % n);
                repaint();
                return;
            }
            proc.refreshUserPresets();
            const int f = proc.numFactoryPresets(), total = proc.numPresets(), cur = proc.getPresetIndex();
            juce::PopupMenu m;
            if (! grouped().empty())
            {
                // opt-in (Traits presetGroupTitle): the plugin's own headings
                for (const auto& title : proc.presetGroupTitles())
                {
                    const auto letter = title[0]; auto head = title.substring (2);
                    const bool sub = head.startsWithChar ('>'); if (sub) head = head.substring (1);
                    juce::PopupMenu in; bool holds = false;
                    if (! sub) m.addSectionHeader (head);
                    for (int i = 0; i < f; ++i)
                        if ((juce::juce_wchar) (unsigned char) proc.presetGroup (i) == letter) { sk::sigilui::menuItem (sub ? in : m, i + 1, proc.presetName (i), i == cur, pal().accent); holds = holds || i == cur; }
                    if (sub) { in.setLookAndFeel (&getLookAndFeel()); m.addSubMenu (head, in, true, nullptr, holds); }
                }
            }
            else if (groupByComma)
            {
                // opt-in (Editor::groupPresets): "Category, Name" presets in a submenu per category, in the order the categories first appear
                std::vector<std::pair<juce::String, juce::PopupMenu>> cats;
                for (int i = 0; i < f; ++i)
                {
                    const auto full = proc.presetName (i);
                    const auto cat = full.contains (", ") ? full.upToFirstOccurrenceOf (", ", false, false) : juce::String ("Other");
                    auto it = std::find_if (cats.begin(), cats.end(), [&] (const auto& c) { return c.first == cat; });
                    if (it == cats.end()) { cats.emplace_back (cat, juce::PopupMenu()); it = cats.end() - 1; }
                    sk::sigilui::menuItem (it->second, i + 1, full.contains (", ") ? full.fromFirstOccurrenceOf (", ", false, false) : full, i == cur, pal().accent, full);
                }
                for (auto& c : cats) { c.second.setLookAndFeel (&getLookAndFeel()); m.addSubMenu (c.first, c.second, true, nullptr, cur >= 0 && cur < f && proc.presetName (cur).startsWith (c.first + ", ")); }
            }
            else
            {
                m.addSectionHeader ("Presets");
                for (int i = 0; i < f; ++i) sk::sigilui::menuItem (m, i + 1, proc.presetName (i), i == cur, pal().accent);
            }
            if (total > f)
            {
                m.addSectionHeader ("Your presets");
                for (int i = f; i < total; ++i) sk::sigilui::menuItem (m, i + 1, proc.presetName (i), i == cur, pal().accent);
            }
            m.addSeparator();
            m.addItem (kSave, "Save as new preset...");
            if (proc.isUserPreset (cur)) m.addItem (kDelete, "Delete \"" + proc.presetName (cur) + "\"");
            m.setLookAndFeel (&getLookAndFeel());   // the menu takes the window's look (a menu has none of its own)
            sk::presetPanel::show (m, *this,
                             [safe = juce::Component::SafePointer<Chip> (this)] (int r) { if (safe != nullptr) safe->chosen (r); });
        }

    public:
        bool groupByComma = false;   // opt-in: the menu groups "Category, Name" presets into submenus
    private:
        // every preset in the order of the menu, when the plugin has headings of its own (else empty)
        std::vector<int> grouped() const
        {
            std::vector<int> v; const int f = proc.numFactoryPresets(), n = proc.numPresets();
            for (const auto& title : proc.presetGroupTitles()) for (int i = 0; i < f; ++i) if ((juce::juce_wchar) (unsigned char) proc.presetGroup (i) == title[0]) v.push_back (i);
            if ((int) v.size() != f) return {};
            for (int i = f; i < n; ++i) v.push_back (i);
            return v;
        }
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
                w->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<Chip> (this), w] (int res)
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
    // A settings row (a thin line you drag), for the drawer.
    class Row : public juce::Slider
    {
    public:
        int paramIndex = -1;
        std::function<juce::String (double)> valueFn;   // opt-in: the value's text of its own (null = the parameter's format)
        bool trackOnly = false;                          // opt-in (Spec::trackOnly): a click on the name or the value does nothing
        bool lists = false;                              // opt-in (Editor::listChoices): a choice opens as a list instead of stepping along a track
       #ifdef SK_GRIMOIRE
        float gmX0 = 156.0f;                             // where the track starts
        void paintGrimoire (juce::Graphics& g)
        {
            const auto& P = pal();
            const auto b = getLocalBounds().toFloat();
            const bool hot = isMouseOverOrDragging();
            g.setColour (P.ink);
            g.setFont (sk::gm::book (13.0f));
            g.drawFittedText (name, juce::Rectangle<float> (0.0f, 0.0f, gmX0 - 8.0f, b.getHeight()).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
            if (asList())
            {
                sk::gm::key (g, juce::Rectangle<float> (gmX0, 1.0f, b.getWidth() - gmX0 - 2.0f, b.getHeight() - 3.0f), false, hot);
                g.setColour (P.ink); g.setFont (sk::gm::book (12.5f));
                g.drawText (skc::formatValue (info, getValue()), juce::Rectangle<float> (gmX0, 0.0f, b.getWidth() - gmX0, b.getHeight() - 2.0f), juce::Justification::centred, false);
                sk::gm::diamond (g, { b.getWidth() - 14.0f, b.getCentreY() - 1.0f }, 3.0f, sk::gm::gold());
                return;
            }
            const float x0 = gmX0, x1 = b.getWidth() - 64.0f, cy = b.getCentreY();
            const float real = juce::jlimit (0.0f, 1.0f, (float) valueToProportionOfLength (getValue()));
            const float norm = juce::jlimit (0.0f, 1.0f, sk::motion::animate (*this, real, 0.002f).v);
            auto& tac = sk::tactile::of (*this);
            tac.detents (real, isMouseButtonDown());
            const float lift = tac.bump * 2.2f, hx = x0 + (x1 - x0) * norm;
            g.setColour (P.line.withAlpha (0.8f));
            g.fillRoundedRectangle (x0, cy - 1.0f, x1 - x0, 2.0f, 1.0f);
            g.setColour (P.accent);
            g.fillRoundedRectangle (x0, cy - 1.1f, juce::jmax (0.0f, hx - x0), 2.2f, 1.0f);
            if (hot) glow (g, { hx, cy - lift }, 10.0f, P.glow, 0.5f);
            sk::gm::diamond (g, { hx, cy - lift }, 5.2f, P.ink);
            sk::gm::diamond (g, { hx, cy - lift }, 2.0f, P.accent);
            const auto vt = valueFn ? valueFn (getValue()) : skc::formatValue (info, getValue());
            vtick.changed (vt);
            g.setColour (vtick.colour (P.dim, P.ink));
            g.setFont (sk::gm::book (12.5f));
            g.drawText (vt, juce::Rectangle<float> (b.getWidth() - 62.0f, vtick.offset() - 1.0f, 62.0f, b.getHeight()), juce::Justification::centredRight, false);
        }
       #endif
        Row (SkProcessorBase& p, int param, juce::String label)
            : paramIndex (param), info (p.info (param)), name (label.isEmpty() ? juce::String (p.info (param).name) : std::move (label))
        {
            setSliderStyle (juce::Slider::LinearHorizontal);
            setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            setTooltip (p.paramHelp (param));
            sk::help::setTipTitle (*this, juce::String (p.info (param).name));   // the tip card's heading
            attachment = std::make_unique<juce::SliderParameterAttachment> (*p.state->getParameter (info.id), *this, nullptr);
            setDoubleClickReturnValue (true, info.def);
        }

        void paint (juce::Graphics& g) override
        {
           #ifdef SK_GRIMOIRE
            paintGrimoire (g);
            return;
           #endif
            const auto& P = cardOrPal();
            const auto b = getLocalBounds().toFloat();
            const bool hot = isMouseOverOrDragging();
            g.setColour (hot ? P.ink : P.dim);
            g.setFont (cinzel (11.0f).withExtraKerningFactor (0.08f));
            g.drawText (name.toUpperCase(), juce::Rectangle<float> (0.0f, 0.0f, 150.0f, b.getHeight()), juce::Justification::centredLeft, false);
            if (asList())
            {
                g.setColour (P.line); g.fillRect (156.0f, b.getCentreY() + 9.0f, b.getWidth() - 156.0f, 1.0f);
                g.setColour (hot ? P.accent2 : P.ink); g.setFont (cinzel (11.5f).withExtraKerningFactor (0.06f)); g.drawText (skc::formatValue (info, getValue()), juce::Rectangle<float> (160.0f, 0.0f, b.getWidth() - 182.0f, b.getHeight()), juce::Justification::centredLeft, false);
                const float ax = b.getWidth() - 10.0f, ay = b.getCentreY() - 1.5f; juce::Path a; a.startNewSubPath (ax - 4.0f, ay); a.lineTo (ax, ay + 4.0f); a.lineTo (ax + 4.0f, ay); g.setColour (hot ? P.accent : P.dim); g.strokePath (a, juce::PathStrokeType (1.4f));
                return;
            }
            const float x0 = 156.0f, x1 = b.getWidth() - 64.0f;
            const float real = juce::jlimit (0.0f, 1.0f, (float) valueToProportionOfLength (getValue()));
            const float norm = juce::jlimit (0.0f, 1.0f, sk::motion::animate (*this, real, 0.002f).v);   // preset flip: a slow glide to a loaded preset
            // ten detents: the one the thumb crosses flashes and the thumb gives a small bump (SkTactile.h)
            auto& tac = sk::tactile::of (*this);
            tac.detents (real, isMouseButtonDown());
            sk::tactile::drawDetents (g, tac, x0, x1, b.getCentreY(), P.line, P.accent2);
            const float lift = tac.bump * 2.2f;
            g.setColour (P.line);
            g.fillRect (x0, b.getCentreY() - 1.0f, x1 - x0, 2.0f);
            g.setColour (P.accent);
            g.fillRect (x0, b.getCentreY() - 1.0f, (x1 - x0) * norm, 2.0f);
            const float hx = x0 + (x1 - x0) * norm;
            glow (g, { hx, b.getCentreY() - lift }, 8.0f, P.glow, hot ? 0.6f : 0.3f);
            g.setColour (P.accent2);
            g.fillEllipse (hx - 4.0f, b.getCentreY() - 4.0f - lift, 8.0f, 8.0f);
            const auto vt = valueFn ? valueFn (getValue()) : skc::formatValue (info, getValue());
            vtick.changed (vt);   // value tick
            g.setColour (vtick.colour (P.accent2, P.ink));
            g.setFont (mono (10.0f, 0.0f));
            g.drawText (vt, juce::Rectangle<float> (b.getWidth() - 62.0f, vtick.offset(), 62.0f, b.getHeight()), juce::Justification::centredRight, false);
        }

        // The painted track runs from x 156 to width - 64, so the value must follow THAT track, not JUCE's own slider track (the whole
        // component), which put the knob offset from the mouse. It jumps to where you click, so a choice is one click, and a drag follows
        // the mouse exactly (a choice kind snaps to a step).
        double valueAt (float x)
        {
           #ifdef SK_GRIMOIRE
            return proportionOfLengthToValue (juce::jlimit (0.0, 1.0, (x - (double) gmX0) / juce::jmax (1.0, (double) getWidth() - 64.0 - (double) gmX0)));
           #endif
            return proportionOfLengthToValue (juce::jlimit (0.0, 1.0, (x - 156.0) / juce::jmax (1.0, (double) getWidth() - 220.0)));
        }
        // (since 1.x a choice and an on / off row are dragged like any other row: a click jumps to the nearest step, a drag follows)
        void mouseDown (const juce::MouseEvent& e) override
        {
            if (asList()) { offTrack = true; openList(); return; }
            offTrack = trackOnly && (e.position.x < 146.0f || e.position.x > (float) getWidth() - 58.0f);
            if (offTrack) return;
            if (e.mods.isPopupMenu()) { setValue (juce::jlimit (info.lo, info.hi, (float) valueAt (e.position.x)), juce::sendNotificationSync); return; }
            juce::Slider::mouseDown (e);                       // starts the gesture (and the double-click reset)
            setValue (valueAt (e.position.x), juce::sendNotificationSync);
        }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (offTrack || e.mods.isPopupMenu()) return;
            setValue (valueAt (e.position.x), juce::sendNotificationSync);   // not Slider::mouseDrag: its track is not ours
        }
        void mouseUp (const juce::MouseEvent& e) override { if (! offTrack) juce::Slider::mouseUp (e); }

    private:
        bool asList() const { return lists && info.numChoices > 1; }
        void openList()
        {
            juce::PopupMenu m; const int now = juce::roundToInt (getValue());
            for (int i = 0; i < info.numChoices; ++i) m.addItem (i + 1, info.choices[i], true, i == now);
            m.setLookAndFeel (&getLookAndFeel());
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (getLocalBounds().withTrimmedLeft (156))).withStandardItemHeight (24).withItemThatMustBeVisible (now + 1),
                             [safe = juce::Component::SafePointer<Row> (this)] (int r) { if (safe != nullptr && r > 0) { safe->startedDragging(); safe->setValue (r - 1, juce::sendNotificationSync); safe->stoppedDragging(); } });
        }
        bool offTrack = false;
        const ParamInfo& info;
        juce::String name;
        std::unique_ptr<juce::SliderParameterAttachment> attachment;
        sk::anim::ValueTick vtick { *this };
    };

    class ToggleRow : public juce::Button
    {
    public:
        int paramIndex = -1;
        ToggleRow (SkProcessorBase& p, int param, juce::String label)
            : juce::Button (label.isEmpty() ? juce::String (p.info (param).name) : label), paramIndex (param)
        {
            setClickingTogglesState (true);
            setTooltip (p.paramHelp (param));
            sk::help::setTipTitle (*this, juce::String (p.info (param).name));   // the tip card's heading
            attachment = std::make_unique<juce::ButtonParameterAttachment> (*p.state->getParameter (p.info (param).id), *this, nullptr);
        }

        void paintButton (juce::Graphics& g, bool over, bool) override
        {
            const auto& P = cardOrPal();
            const auto b = getLocalBounds().toFloat();
            g.setColour (over ? P.ink : P.dim);
            g.setFont (cinzel (11.0f).withExtraKerningFactor (0.08f));
            g.drawText (getButtonText().toUpperCase(), juce::Rectangle<float> (0.0f, 0.0f, 200.0f, b.getHeight()), juce::Justification::centredLeft, false);
            const juce::Rectangle<float> box (156.0f, b.getCentreY() - 8.0f, 16.0f, 16.0f);
            g.setColour (skc::parch() ? skc::parchEdge() : P.line);
            g.drawRoundedRectangle (box, 3.0f, 1.2f);
            // toggle snap (SkAnim.h): the mark springs in (and overshoots a little) and a ring leaves the box
            const bool on = getToggleState();
            if (seen && on != wasOn) ring.fire();
            wasOn = on; seen = true;
            pop.to (on ? 1.0f : 0.0f);
            const float sc = juce::jmax (0.0f, pop.get());
            if (sc > 0.01f)
            {
                glow (g, box.getCentre(), 12.0f, P.glow, 0.5f * juce::jmin (1.0f, sc));
                g.setColour (P.accent);
                g.fillRoundedRectangle (box.reduced (4.0f).withSizeKeepingCentre (8.0f * sc, 8.0f * sc), 2.0f);
            }
            if (ring.get() > 0.01f)
            {
                const float rr = 9.0f + (1.0f - ring.get()) * 10.0f * sk::anim::k();
                g.setColour (P.accent.withAlpha (0.6f * ring.get()));
                g.drawEllipse (box.getCentreX() - rr, box.getCentreY() - rr, rr * 2.0f, rr * 2.0f, 1.2f);
            }
        }

    private:
        std::unique_ptr<juce::ButtonParameterAttachment> attachment;
        sk::anim::Spring pop { *this };
        sk::anim::Pulse ring { *this, 0.55f };
        bool wasOn = false, seen = false;
    };

    //==========================================================================
    // "Drag it to your DAW": one or several rendered files you pick up and drop on a track.
    class DragSet : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        std::function<std::vector<juce::File>()> files;
        std::function<bool()> busy;
        std::function<void (const std::vector<juce::File>&)> onDragged;   // they went to the DAW: keep them
        juce::String readyText = "DRAG TO DAW", busyText = "BINDING...";
        bool monoFace = false;                                            // the slate consoles: the title's bold mono instead of Cinzel
       #ifdef SK_GRIMOIRE
        bool gmPrimary = false;                                           // opt-in: the filled key (the machines' Render takes)
        void paintGrimoire (juce::Graphics& g)
        {
            const auto& P = pal();
            const auto b = getLocalBounds().toFloat().reduced (1.5f).withTrimmedBottom (1.5f);
            const auto list = files ? files() : std::vector<juce::File>();
            const bool ready = ! list.empty() && list[0].existsAsFile(), isBusy = busy && busy();
            sk::gm::key (g, b, gmPrimary, dragging || isMouseOver(), false);
            const juce::String t = (isBusy && ! ready) ? busyText : readyText;
            if (gmPrimary)
            {
                g.setColour (sk::gm::keyInk (true));
                g.setFont (sk::gm::book (13.5f));
                g.drawFittedText (t, b.reduced (18.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
            }
            else
            {
                const float dx = b.getX() + juce::jmin (26.0f, b.getWidth() * 0.09f);
                sk::gm::diamond (g, { dx, b.getCentreY() - 1.0f }, 5.5f, ready ? juce::Colour (sk::gm::theme().emberHi) : P.dim.withAlpha (0.55f));
                g.setColour (ready ? P.ink : P.dim);
                g.setFont (sk::gm::book (13.5f).withExtraKerningFactor (0.09f));
                g.drawFittedText (t.toUpperCase(), b.withTrimmedLeft (dx - b.getX() + 10.0f).withTrimmedRight (16.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
            }
            const auto side = sk::gm::keyInk (gmPrimary);
            if (ready && list.size() > 1)
            {
                g.setColour (side.withAlpha (0.7f));
                g.setFont (sk::gm::book (11.5f));
                g.drawText (juce::String ((int) list.size()), b.withTrimmedRight (7.0f), juce::Justification::centredRight, false);
            }
            if (isBusy)
            {
                const float a = (float) (juce::Time::getMillisecondCounter() % 1200) / 1200.0f * kTwoPi;
                sk::gm::diamond (g, { b.getRight() - 10.0f, b.getY() + 8.0f }, 3.0f, P.accent.withAlpha (0.55f + 0.4f * std::sin (a)));
            }
        }
       #endif

        DragSet()
        {
            setMouseCursor (juce::MouseCursor::DraggingHandCursor);
            setTooltip ("Drag this onto a track in your DAW. Right-click for more.");
        }

        void paint (juce::Graphics& g) override
        {
           #ifdef SK_GRIMOIRE
            paintGrimoire (g);
            return;
           #endif
            const auto& P = pal();
            const auto b = getLocalBounds().toFloat().reduced (1.5f);
            const auto list = files ? files() : std::vector<juce::File>();
            const bool ready = ! list.empty() && list[0].existsAsFile();
            const bool isBusy = busy && busy();
            g.setColour (P.bg.withAlpha (0.92f));
            g.fillRoundedRectangle (b, 4.0f);
            g.setColour (dragging || isMouseOver() ? P.accent : (skc::parch() ? skc::parchEdge() : P.line));
            g.drawRoundedRectangle (b, 4.0f, 1.2f);

            // stacked sheets
            const int n = juce::jlimit (1, 3, (int) list.size());
            for (int i = n - 1; i >= 0; --i)
            {
                const juce::Rectangle<float> sh (b.getX() + 10.0f + 3.0f * (float) i, b.getCentreY() - 10.0f - 1.5f * (float) i, 13.0f, 18.0f);
                g.setColour (P.panel);
                g.fillRoundedRectangle (sh, 1.5f);
                g.setColour (ready ? P.accent2.withAlpha (0.8f) : P.dim.withAlpha (0.5f));
                g.drawRoundedRectangle (sh, 1.5f, 1.0f);
            }
            g.setColour (ready ? P.ink : P.dim);
            g.setFont (monoFace ? juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 10.5f, juce::Font::bold)) : cinzel (11.0f).withExtraKerningFactor (0.1f));
            const juce::String t = (isBusy && ! ready) ? busyText : readyText;
            g.drawFittedText (t.toUpperCase(), b.withTrimmedLeft (36.0f).withTrimmedRight (20.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
            if (ready && list.size() > 1)
            {
                g.setColour (P.accent);
                g.setFont (mono (10.0f, 0.0f));
                g.drawText (juce::String ((int) list.size()), b.withTrimmedRight (8.0f), juce::Justification::centredRight, false);
            }
            if (isBusy)
            {
                const float a = (float) (juce::Time::getMillisecondCounter() % 1200) / 1200.0f * kTwoPi;
                g.setColour (P.accent.withAlpha (0.4f + 0.4f * std::sin (a)));
                g.fillEllipse (b.getRight() - 14.0f, b.getY() + 7.0f, 5.0f, 5.0f);
            }
        }

        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        void mouseUp (const juce::MouseEvent&) override { dragging = false; repaint(); }
        void mouseDown (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu()) showMenu(); }

        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (dragging || e.mods.isPopupMenu() || e.getDistanceFromDragStart() < 5 || ! files) return;
            const auto list = files();
            juce::StringArray paths;
            for (auto& f : list) if (f.existsAsFile()) paths.add (f.getFullPathName());
            if (paths.isEmpty()) return;
            dragging = true;
            repaint();
            if (onDragged) onDragged (list);
            juce::DragAndDropContainer::performExternalDragDropOfFiles (paths, false, this,
                [safe = juce::Component::SafePointer<DragSet> (this)] { if (safe != nullptr) { safe->dragging = false; safe->repaint(); } });
        }

    private:
        void showMenu()
        {
            const auto list = files ? files() : std::vector<juce::File>();
            const bool ok = ! list.empty() && list[0].existsAsFile();
            juce::PopupMenu m;
            m.addItem (1, list.size() > 1 ? "Save copies to a folder..." : "Save a copy as...", ok);
            m.addItem (2, "Show renders folder", ok);
            m.setLookAndFeel (&getLookAndFeel());   // the menu takes the window's look (a menu has none of its own)
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                [safe = juce::Component::SafePointer<DragSet> (this), list] (int r)
                {
                    if (safe == nullptr || r == 0 || list.empty()) return;
                    if (r == 2) { list[0].revealToUser(); return; }
                    if (safe->onDragged) safe->onDragged (list);
                    safe->chooser = std::make_unique<juce::FileChooser> ("Save the render", juce::File::getSpecialLocation (juce::File::userDesktopDirectory));
                    safe->chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                        [list] (const juce::FileChooser& fc)
                        {
                            const auto dir = fc.getResult();
                            if (dir == juce::File()) return;
                            for (auto& f : list) f.copyFileTo (dir.getChildFile (f.getFileName()));
                        });
                });
        }

        bool dragging = false;
        std::unique_ptr<juce::FileChooser> chooser;
    };

    // one carved rune of a small alphabet of eight (strokes on a 2 x 3 grid), turned to face outward; the same for the same index
    inline void drawRuneGlyph (juce::Graphics& g, juce::Point<float> c, float s, int index, float rot)
    {
        static const float K[8][6][4] = {
            { { 0, -1, 0, 1 }, { 0, -0.2f, 0.8f, -1 }, { 0, 0.2f, 0.8f, -0.6f }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 } },
            { { -0.7f, -1, -0.7f, 1 }, { -0.7f, -1, 0.7f, 0 }, { 0.7f, 0, -0.7f, 1 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 } },
            { { 0, -1, 0, 1 }, { -0.8f, -0.4f, 0.8f, -0.4f }, { -0.8f, 0.4f, 0.8f, 0.4f }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 } },
            { { -0.8f, 1, 0, -1 }, { 0, -1, 0.8f, 1 }, { -0.5f, 0.3f, 0.5f, 0.3f }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 } },
            { { -0.7f, -1, 0.7f, -1 }, { 0.7f, -1, -0.7f, 1 }, { -0.7f, 1, 0.7f, 1 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 } },
            { { 0, -1, 0, 1 }, { 0, -1, 0.8f, -0.3f }, { 0, 1, -0.8f, 0.3f }, { -0.8f, -0.3f, 0.8f, 0.3f }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 } },
            { { -0.8f, -1, 0.8f, 0 }, { -0.8f, 0, 0.8f, 1 }, { 0.8f, -1, 0.8f, 1 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 }, { 0, 0, 0, 0 } },
            { { 0, -1, 0.8f, 0 }, { 0.8f, 0, 0, 1 }, { 0, 1, -0.8f, 0 }, { -0.8f, 0, 0, -1 }, { 0, -0.3f, 0, 0.3f }, { 0, 0, 0, 0 } } };
        const int k = (index * 5 + index / 3) & 7;
        const auto xf = juce::AffineTransform::rotation (rot).scaled (s * 0.7f, s).translated (c.x, c.y);
        for (int i = 0; i < 6; ++i)
        {
            if (K[k][i][0] == 0 && K[k][i][1] == 0 && K[k][i][2] == 0 && K[k][i][3] == 0) continue;
            float x1 = K[k][i][0], y1 = K[k][i][1], x2 = K[k][i][2], y2 = K[k][i][3];
            xf.transformPoint (x1, y1); xf.transformPoint (x2, y2);
            g.drawLine (x1, y1, x2, y2, 1.3f);
        }
    }

    //==========================================================================
    // The circle: each plugin draws its scene here. Centre and ring are fixed so
    // the dials around it always line up.
    class Stage : public juce::Component, private juce::Timer
    {
    public:
        static constexpr float kCx = 260.0f, kCy = 202.0f, kRing = 150.0f;

        explicit Stage (SkProcessorBase& p) : proc (p) { startTimerHz (30); }
        ~Stage() override { stopTimer(); }

        void paint (juce::Graphics& g) override
        {
           #ifndef SK_GRIMOIRE_KEEP
            if (sk::lightmode::on() && dialsOnCard())
           #else
            if (false)
           #endif
            {
                // light mode: the ring and the dials sit on a dark card (like Beastiary's plate), drawn with the dark palette
                const auto& P = screenPal();
                const auto c0 = centre();
                const auto card0 = getLocalBounds().toFloat().reduced (10.0f);
                const auto card = card0.withSizeKeepingCentre (card0.getWidth(), card0.getHeight() * 1.05f);
                g.setGradientFill (juce::ColourGradient (P.bg.brighter (0.25f), c0.x, c0.y, P.bg.darker (0.6f), card.getX(), card.getY(), true));
                g.fillRoundedRectangle (card, 18.0f);
                g.setColour (juce::Colours::black.withAlpha (0.5f)); g.drawRoundedRectangle (card.reduced (0.5f), 18.0f, 1.5f);
                g.setColour (juce::Colours::white.withAlpha (0.06f)); g.drawRoundedRectangle (card.expanded (0.5f), 18.5f, 1.0f);
            }
            drawBase (g);
           #ifdef SK_GRIMOIRE_KEEP
            {
                // the dark disc the machine's picture stands on, with a fine rim
                const auto c = centre();
                const auto& S = screenPal();
                const auto rim = sk::gm::day() ? juce::Colour (sk::gm::kLight.gold) : S.accent.withAlpha (0.55f);
                constexpr float d = 140.0f;
                g.setColour (sk::gm::day() ? S.bg : S.bg.darker (0.25f)); g.fillEllipse (c.x - d, c.y - d, d * 2.0f, d * 2.0f);
                g.setColour (rim); g.drawEllipse (c.x - d, c.y - d, d * 2.0f, d * 2.0f, 1.4f);
                g.setColour (rim.withMultipliedAlpha (0.35f)); g.drawEllipse (c.x - d + 4.0f, c.y - d + 4.0f, d * 2.0f - 8.0f, d * 2.0f - 8.0f, 0.8f);
            }
           #endif
            draw (g);
            // the rune ring (replaces the meter embers): 24 carved runes all round the circle. They wake clockwise from the top as the output
            // gets louder, the leading rune burns brightest, and the ones asleep flicker slowly in the plugin's own colours.
           #ifdef SK_GRIMOIRE_KEEP
            const auto& P = pal();   // the ring lies on the window's own ground (paper in Light), outside the dark disc
           #else
            const auto& P = cardOrPal();
           #endif
            const float level = std::min (1.0f, std::sqrt (proc.envAgo (0.0f, true)) * 1.7f);
            runeLevel += (level - runeLevel) * (level > runeLevel ? 0.35f : 0.06f);
            const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
            constexpr int N = 24;
            const float R = kRing + 22.0f, lead = runeLevel * (float) N;
            for (int i = 0; i < N; ++i)
            {
                const float ang = -kPi * 0.5f + 2.0f * kPi * (float) i / (float) N;
                const juce::Point<float> c { kCx + std::cos (ang) * R, kCy + std::sin (ang) * R };
                if (! runeShows (c)) continue;
                const float on = juce::jlimit (0.0f, 1.0f, lead - (float) i + 0.5f);           // 0 asleep .. 1 awake
                const float head = juce::jlimit (0.0f, 1.0f, 1.0f - std::abs (lead - 0.5f - (float) i) * 0.7f) * (runeLevel > 0.02f ? 1.0f : 0.0f);
                const float flick = 0.5f + 0.5f * (float) std::sin (now * (0.7 + 0.13 * (double) (i % 5)) + (double) i * 1.7);
                const float a = 0.16f + 0.10f * flick + 0.5f * on + 0.34f * head;
                if (head > 0.2f) glow (g, c, 15.0f, P.glow, 0.28f * head);
                g.setColour ((on > 0.3f ? P.accent2 : P.accent).withAlpha (juce::jlimit (0.0f, 1.0f, a)));
                drawRuneGlyph (g, c, 5.6f + 1.8f * head, i, ang + kPi * 0.5f);
            }
        }

        void mouseDown (const juce::MouseEvent& e) override { stageDown (e.position, e); }
        void mouseDrag (const juce::MouseEvent& e) override { stageDrag (e.position, e); }
        void mouseUp (const juce::MouseEvent& e) override { stageUp (e.position, e); }
        void mouseMove (const juce::MouseEvent& e) override { stageMove (e.position); }
        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override { stageWheel (e.position, w); }
        void mouseDoubleClick (const juce::MouseEvent& e) override { stageDouble (e.position); }

        static juce::Point<float> centre() { return { kCx, kCy }; }

    protected:
        virtual void update (float dt) = 0;
        virtual bool wantsRepaint() { return true; }   // opt-in: false = nothing on the stage has changed since the last frame
        virtual void draw (juce::Graphics& g) = 0;
        virtual bool runeShows (juce::Point<float>) const { return true; }   // opt-in: false = no rune of the ring is drawn at this place
        virtual void stageDown (juce::Point<float>, const juce::MouseEvent&) {}
        virtual void stageDrag (juce::Point<float>, const juce::MouseEvent&) {}
        virtual void stageUp (juce::Point<float>, const juce::MouseEvent&) {}
        virtual void stageMove (juce::Point<float>) {}
        virtual void stageWheel (juce::Point<float>, const juce::MouseWheelDetails&) {}
        virtual void stageDouble (juce::Point<float>) {}

        float param (int i) const { return proc.getParam (i); }

        // the shared ring: a circle, a ring of ticks, and a quieter outer circle
        void drawBase (juce::Graphics& g) const
        {
            const auto& P = pal();
            const auto c = centre();
            g.setColour (P.line.withAlpha (0.55f));
            g.drawEllipse (c.x - kRing - 38.0f, c.y - kRing - 38.0f, (kRing + 38.0f) * 2.0f, (kRing + 38.0f) * 2.0f, 1.0f);
            tickRing (g, c, kRing + 22.0f, 72, 3.5f, P.line.withAlpha (0.85f), 0.0f, 6, 1.0f);
            g.setColour (P.line.withAlpha (0.8f));
            g.drawEllipse (c.x - kRing - 14.0f, c.y - kRing - 14.0f, (kRing + 14.0f) * 2.0f, (kRing + 14.0f) * 2.0f, 1.0f);
        }

        // one drag gesture over a parameter (set values with dragSet)
        void dragBegin (int index)
        {
            dragIndex = index;
            dragStartValue = param (index);
            if (auto* p = proc.state->getParameter (proc.info (index).id)) p->beginChangeGesture();
        }
        void dragSet (float plain)
        {
            if (dragIndex < 0) return;
            const auto& in = proc.info (dragIndex);
            if (auto* p = proc.state->getParameter (in.id)) p->setValueNotifyingHost (p->convertTo0to1 (juce::jlimit (in.lo, in.hi, plain)));
        }
        void dragEnd()
        {
            if (dragIndex < 0) return;
            if (auto* p = proc.state->getParameter (proc.info (dragIndex).id)) p->endChangeGesture();
            dragIndex = -1;
        }
        void setParam (int index, float plain)
        {
            const auto& in = proc.info (index);
            if (auto* p = proc.state->getParameter (in.id))
            {
                p->beginChangeGesture();
                p->setValueNotifyingHost (p->convertTo0to1 (juce::jlimit (in.lo, in.hi, plain)));
                p->endChangeGesture();
            }
        }
        void resetParam (int index)
        {
            if (auto* p = proc.state->getParameter (proc.info (index).id))
            {
                p->beginChangeGesture();
                p->setValueNotifyingHost (p->getDefaultValue());
                p->endChangeGesture();
            }
        }

        SkProcessorBase& proc;
        double time = 0.0;
        int dragIndex = -1;
        float dragStartValue = 0.0f;
        float runeLevel = 0.0f;

    private:
        void timerCallback() override
        {
            const float dt = 1.0f / 30.0f;
            time += dt;
            update (dt);
            if (wantsRepaint()) repaint();
        }
    };

    //==========================================================================
    struct Spec
    {
        juce::String title;
        juce::String about;                                                  // shown when you press "?"
        std::function<void (juce::Graphics&, juce::Rectangle<float>, juce::Colour)> mark;   // the little sigil beside the title
        int w = 0, h = 0;                                                    // opt-in: a wider window (Conflagration); 0 = the usual 560 x 612. The stage grows with it.
        // opt-in, for a window that lays itself out (Loot): where the ENTER KEY button stands, the gear's tip, and settings rows that only answer on their track
        juce::Rectangle<int> keyR {};
        juce::String gearTip {};
        bool trackOnly = false;
        int panelBottom = 0;                                                 // opt-in: how far down the settings and help panels reach (0 = the stage)
        juce::String sub {};                                                 // the grimoire look: a line under the name
        bool rings = false;                                                  // and the two rings round a machine
        int stripY = 0;                                                      // the step strip's top, for the dark screen under it (0: none)
        juce::Rectangle<int> chipR {};                                       // opt-in: where the preset chip stands (empty: its usual place)
        // (new fields go here, at the end: most windows fill this in by position)
    };

    // The whole Rite window.
    class Editor : public juce::Component, private juce::Timer
    {
    public:
        static constexpr int kW = 560, kH = 612;
        static inline const juce::Rectangle<int> stageRect { 20, 70, 520, 420 };

        Editor (SkProcessorBase& p, Spec s) : proc (p), spec (std::move (s)), chip (p), tips (this, 600)
        {
            setLookAndFeel (&lnf);
            addAndMakeVisible (chip);
            addAndMakeVisible (gear);
            addAndMakeVisible (help);
            gear.setTooltip (spec.gearTip.isNotEmpty() ? spec.gearTip : juce::String ("Output, ceiling and listening settings"));
            help.setTooltip ("What this rite does");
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
            gear.onClick = [this] { drawer.setVisible (! drawer.isVisible()); about.setVisible (false); if (drawer.isVisible()) drawer.toFront (false); };
            help.onClick = [this] { about.setVisible (! about.isVisible()); drawer.setVisible (false); if (about.isVisible()) about.toFront (false); };
            addChildComponent (drawer);
            addChildComponent (about);
            about.text = spec.about;
            drawer.close.onClick = [this] { drawer.setVisible (false); };
            if (spec.w > 0 && spec.h > 0) { W = spec.w; H = spec.h; stageR = { 20, 70, W - 40, H - 192 }; }
            setSize (W, H);
            startTimerHz (10);
        }
        ~Editor() override
        {
            stopTimer();
            setLookAndFeel (nullptr);
            sk::fx::Stone::joinAll();   // (see Stone: no thread may outlive the editor, or the host hangs on unload)
        }

        // ---- building (call in the constructor) ----
        void setStage (Stage& s) { stage = &s; addAndMakeVisible (s); s.toBack(); if (fxLayer != nullptr) fxLayer->toBack(); s.toBack(); resized(); }

        // a dial standing on the ring at 'degrees' (0 = top, clockwise)
        Node* node (int param, const juce::String& label, float degrees, float radius = 164.0f)
        {
            claimMain (param);
            nodes.push_back (std::make_unique<Node> (proc, param, label));
            addAndMakeVisible (*nodes.back());
            const auto pt = onCircle ({ stageRect.getX() + Stage::kCx, stageRect.getY() + Stage::kCy }, radius, degrees * kPi / 180.0f);
            nodes.back()->setBounds ((int) pt.x - 42, (int) pt.y - 33, 84, 84);
            return nodes.back().get();
        }

        // the bottom row: up to two buttons, then the drag chip
        RiteButton* button (const juce::String& text, std::function<void()> onClick)
        {
            buttons.push_back (std::make_unique<RiteButton> (text));
            buttons.back()->onClick = std::move (onClick);
            addAndMakeVisible (*buttons.back());
            resized();
            return buttons.back().get();
        }
        void menuSize (float font, int rowH) { lnf.menuFont = font; lnf.menuRowH = rowH; }   // opt-in: a bigger preset menu (default 15 pt, JUCE's rows)
        void groupPresets (bool on = true) { chip.groupByComma = on; }   // opt-in: the preset menu in submenus by the name before the first ", "
        void setDragSet (DragSet& d) { dragSet = &d; addAndMakeVisible (d); resized(); }

        // A setting that is already on the main page (a dial, or a button the plugin has told us about with claimMain) is never also
        // in the settings drawer: claimMain removes it if it was added first, and setting() skips it if it comes later.
        void claimMain (int param)
        {
            if (std::find (mainParams.begin(), mainParams.end(), param) == mainParams.end()) mainParams.push_back (param);
            for (auto it = rows.begin(); it != rows.end();) { if ((*it)->paramIndex == param) { drawer.remove (**it); it = rows.erase (it); } else ++it; }
            for (auto it = toggles.begin(); it != toggles.end();) { if ((*it)->paramIndex == param) { drawer.remove (**it); it = toggles.erase (it); } else ++it; }
        }
        // a setting is a row you click or drag, on or off included (an on / off setting is a two-step slider)
        void setting (int param, const juce::String& label = {})
        {
            if (std::find (mainParams.begin(), mainParams.end(), param) != mainParams.end()) return;
            rows.push_back (std::make_unique<Row> (proc, param, label));
            rows.back()->trackOnly = spec.trackOnly;
            drawer.add (*rows.back());
        }
        RiteButton* settingButton (const juce::String& text, std::function<void()> fn)
        {
            dButtons.push_back (std::make_unique<RiteButton> (text));
            dButtons.back()->onClick = std::move (fn);
            drawer.addButton (*dButtons.back());
            return dButtons.back().get();
        }
        // opt-in: every choice in the drawer opens as a list (call it after the last setting())
        void listChoices() { for (auto& q : rows) q->lists = true; }
        // opt-in: start a second page of settings (only if the first is full)
        void settingsPage() { drawer.newPage(); }
        // opt-in: card effects (SkCardFx.h), shared with the Hand windows: stone, a glow and a fog, and carved stone dials with a finish each,
        // all behind a Full / Calm / Off switch in the drawer (off by default, kept for every plugin). Delete this call and the window is as it was.
        // fixedLook (opt-in): this window always draws that mode (sk::fx::calm or full) and those extras (sk::fx::embersFx), with no switch
        // or rows in the drawer; the shared switch of the other plugins is neither read nor changed.
        void enableCardFx (int fixedMode = -1, int fixedExtras = 0)
        {
            sk::fx::plateWanted() = true;
            cardFx = true;
            if (fixedMode >= 0)
            {
                sk::fx::fixLook (fixedMode, fixedExtras);
                fxLayer = std::make_unique<FxLayer> (*this);
                addAndMakeVisible (*fxLayer);
                fxLayer->toBack();
                if (stage != nullptr) stage->toBack();
                fxLayer->setBounds (getLocalBounds());
                return;
            }
            const auto& P = pal();
            fxSwitch = std::make_unique<sk::fx::EffectsSwitch> (sk::fx::EffectsSwitch::Colours { P.ink, P.ink.withAlpha (0.6f), P.accent, P.line, P.bg.withAlpha (0.6f) },
                                                                [] (float h) { return cinzel (h); });
            fxSwitch->onChange = [this] (int) { fxShown = -1; };
            drawer.add (*fxSwitch);
            // the EMBERS row under the switch (a Rite is always stone: no texture row)
            const sk::fx::EffectsSwitch::Colours fc { P.ink, P.ink.withAlpha (0.6f), P.accent, P.line, P.bg.withAlpha (0.6f) };
            extSwitch = std::make_unique<sk::fx::EffectsSwitch> (fc, [] (float h) { return cinzel (h); }, juce::String(), sk::fx::EffectsSwitch::extrasRow);
            extSwitch->onChange = [this] (int) { fxShown = -1; };
            fxSwitch->onChange = [this] (int) { fxShown = -1; if (extSwitch) extSwitch->repaint(); };
            drawer.add (*extSwitch);
            // the embers are drawn on a layer just above the stage and under every dial
            fxLayer = std::make_unique<FxLayer> (*this);
            addAndMakeVisible (*fxLayer);
            fxLayer->toBack();
            if (stage != nullptr) stage->toBack();
            fxLayer->setBounds (getLocalBounds());
        }
        // opt-in light mode: a row in the settings drawer. `palette` is the plugin's palette function (it sets every colour and ends with applyLight()).
        void enableLightMode (std::function<void()> palette)
        {
            lightPalette = std::move (palette);
            lightButton = settingButton ("", [this]
            {
                sk::lightmode::set (! sk::lightmode::on());
                if (lightPalette) lightPalette();
                lnf.refresh();
                refreshLight();
            });
            lightButton->setTooltip ("Light mode: the dark greys become light greys (kept for every Audio Summoner plugin that has it).");
            refreshLight();
        }
        void refreshLight()
        {
            if (lightButton != nullptr)
            {
                lightButton->setButtonText (sk::lightmode::on() ? "Light mode: ON" : "Light mode: OFF");
                lightButton->setToggleState (sk::lightmode::on(), juce::dontSendNotification);
            }
            std::function<void (juce::Component&)> all = [&] (juce::Component& c) { c.repaint(); for (auto* k : c.getChildren()) all (*k); };
            all (*this);
        }
        void outputSettings()
        {
            setting (proc.lockParam(), "Lock random");
        }

        void resized() override
        {
            if (fxLayer != nullptr) fxLayer->setBounds (getLocalBounds());
            chip.setBounds (W - 18 - 28 - 6 - 28 - 8 - 182, 14, 182, 28);   // 182 wide (was 172): a little more room for long preset names, still clear of the "RITE" tag (196 clipped it)
            if (! spec.chipR.isEmpty()) chip.setBounds (spec.chipR);
            gear.setBounds (W - 18 - 28 - 6 - 28, 14, 28, 28);
            help.setBounds (W - 18 - 28, 14, 28, 28);
            licenseButton.setBounds (stageR.getRight() - 150, stageR.getY() + 16, 108, 20);   // inside the card's top-right corner (clear of the corner flourish), only while unlicensed
            if (! spec.keyR.isEmpty()) licenseButton.setBounds (spec.keyR);
            licenseButton.toFront (false);
            if (stage != nullptr) stage->setBounds (stageR);
            drawer.setBounds (stageR);
            about.setBounds (stageR);
            if (spec.panelBottom > 0) { drawer.setBounds (stageR.withBottom (spec.panelBottom)); about.setBounds (stageR.withBottom (spec.panelBottom)); }
            // the buttons keep clear of the drag chip: narrower when there is not room for 150 each
            const int nb = (int) buttons.size();
            const int room = (dragSet != nullptr ? W - 18 - 214 - 10 : W - 18) - 18;
            const int by = stageR.getBottom() + 10;
            int fixedW = 0, nFree = 0;
            for (auto& b : buttons) { if (b->wantW > 0) fixedW += b->wantW; else ++nFree; }
            const int bw = nb > 0 ? juce::jlimit (60, dragSet != nullptr ? 150 : 200, (room - 8 * (nb - 1) - fixedW) / juce::jmax (1, nFree)) : 150;   // with no drag chip the buttons fill more of the row (up to 200 each)
            int x = 18;
            for (auto& b : buttons) { const int w = b->wantW > 0 ? b->wantW : bw; b->setBounds (x, by, w, 36); x += w + 8; }
            if (dragSet != nullptr) dragSet->setBounds (W - 18 - 214, by, 214, 36);
        }

       #ifdef SK_GRIMOIRE
        // what stands still behind the controls (rings, the step strip's screen): drawn once with the ground and kept
        virtual void groundArt (juce::Graphics& g)
        {
            if (spec.rings)
            {
                const juce::Point<float> c (280.0f, 269.6f);
                g.setColour (sk::gm::gold (0.34f)); g.drawEllipse (c.x - 228.7f, c.y - 228.7f, 457.4f, 457.4f, 1.0f);
                g.setColour (sk::gm::gold (0.20f)); g.drawEllipse (c.x - 246.0f, c.y - 246.0f, 492.0f, 492.0f, 1.0f);
            }
            if (spec.stripY > 0)   // the pattern stands on a screen: dark in both looks, hollow diamonds on its long edges
            {
                const auto s = juce::Rectangle<float> (11.0f, (float) spec.stripY - 5.0f, (float) W - 22.0f, 97.0f);
                const auto fill = juce::Colour (sk::gm::screenTheme().panel);
                sk::gm::panel (g, s, 10.0f, fill, 0.66f, 0.16f);
                for (float y : { s.getY() + 0.5f, s.getBottom() - 0.5f }) sk::gm::hollowDiamond (g, { s.getCentreX(), y }, 4.0f, sk::gm::gold (0.85f), fill);
            }
        }
        void paintGrimoire (juce::Graphics& g)
        {
            const auto& P = pal();
            sk::gm::ground (g, W, H, 1, [this] (juce::Graphics& q) { groundArt (q); });
            sk::gm::header (g, spec.title, spec.sub, spec.mark, P.accent, (float) (chip.getX() - 65 - 8));
            brand::mark (brand::logo, { 16.0f, 10.0f, 42.0f, 40.0f });
            brand::mark (brand::name, {});
            brand::mark (brand::versionTag, {});
            sk::gm::rule (g, 18.0f, (float) W - 18.0f, 57.5f, 0.42f, 0.0f);
            juce::String st;
            status (st);
            g.setColour (P.dim);
            g.setFont (sk::gm::italic (11.0f));
           #ifdef SK_GRIMOIRE_R2
            g.drawFittedText (sk::gm::tidy (st), juce::Rectangle<int> (18, H - 71, W - 36, 16), juce::Justification::centredLeft, 1, 0.7f);   // (nothing stands beside it)
           #else
            g.drawFittedText (sk::gm::tidy (st), juce::Rectangle<int> (18, H - 71, 244, 16), juce::Justification::centredLeft, 2, 0.8f);
           #endif
            sk::gm::rule (g, 18.0f, (float) W - 18.0f, (float) H - 37.5f, 0.45f);
            juce::String left, right;
            footer (left, right);
            sk::gm::footer (g, (float) W, (float) H - 19.0f, right);
        }
       #endif

        void paint (juce::Graphics& g) override
        {
           #ifdef SK_GRIMOIRE
            paintGrimoire (g);
            return;
           #endif
            const auto& P = pal();
            g.fillAll (P.bg);
            if (skc::parch()) { g.setTiledImageFill (skc::parchGrain(), 0, 0, 1.0f); g.fillRect (getLocalBounds()); }   // paper
            else
            {
            g.setGradientFill (juce::ColourGradient (P.panel.withAlpha (0.9f), (float) W * 0.5f, 270.0f, P.bg, 0.0f, 0.0f, true));
            g.fillRect (getLocalBounds());
            }
            if (sk::fx::controls3d() && ! skc::parch())   // card effects on (opt-in; not on parchment, where the stone would grey the paper): the window in stone, a glow behind the middle and a low fog
            {
                const bool calm = sk::fx::mode() == sk::fx::calm;
                const auto wb = getLocalBounds().toFloat();
                {   // (a Rite is always stone; lighter, and fading out toward the middle of the dial)
                    juce::Graphics::ScopedSaveState ss (g);
                    if (! stoneMask.isValid() || stoneMask.getWidth() != W || stoneMask.getHeight() != H) stoneMask = makeStoneMask();
                    g.reduceClipRegion (stoneMask, {});
                    sk::fx::Stone::get (sk::fx::stoneTex).draw (g, wb, wb, calm ? 0.30f : 0.42f);
                }
                const float cy = (float) stageR.getCentreY() + 2.0f;
                g.setGradientFill (juce::ColourGradient (P.glow.withAlpha (calm ? 0.10f : 0.16f), (float) W * 0.5f, cy, P.glow.withAlpha (0.0f), (float) W * 0.5f + 260.0f, cy, true));
                g.fillRect (getLocalBounds());
                g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, (float) W * 0.5f, (float) H * 0.45f, juce::Colours::black.withAlpha (0.45f), 0.0f, (float) H, true));
                g.fillRect (getLocalBounds());
                for (int i = 0; i < 6; ++i)   // the fog: the plugin's own glow and a deep violet
                {
                    const float fx = (float) W * (0.12f + 0.16f * (float) i), fy = (float) stageR.getBottom() - 30.0f + 10.0f * std::sin ((float) i * 1.7f);
                    const float rx = 110.0f + 25.0f * std::sin ((float) i * 2.3f);
                    const auto fc = i % 2 ? juce::Colour (0xff5a3cc8) : P.glow;
                    juce::Graphics::ScopedSaveState fs (g);
                    g.addTransform (juce::AffineTransform::scale (1.0f, 0.45f, fx, fy));
                    g.setGradientFill (juce::ColourGradient (fc.withAlpha (calm ? 0.07f : 0.13f), fx, fy, fc.withAlpha (0.0f), fx + rx, fy, true));
                    g.fillEllipse (fx - rx, fy - rx, rx * 2.0f, rx * 2.0f);
                }
            }
            g.setColour (P.line.withAlpha (0.7f));
            if (! skc::parch()) g.drawRect (getLocalBounds(), 1);
            if (skc::parch()) { g.setColour (P.dim); g.drawRect (getLocalBounds().toFloat().reduced (5.0f), 1.6f); g.setColour (P.dim.withAlpha (0.55f)); g.drawRect (getLocalBounds().toFloat().reduced (9.0f), 0.8f); }
            // the family's gilt corners with their dot (the circle itself is unchanged)
            else
            {
                g.setColour (P.accent.withAlpha (0.8f));
                const float L = 16.0f, m = 6.0f, w = (float) W, h = (float) H;
                const float xs[2] = { m, w - m }, ys[2] = { m, h - m };
                for (int i = 0; i < 4; ++i)
                {
                    const float x = xs[i & 1], y = ys[i >> 1], dx = (i & 1) ? -1.0f : 1.0f, dy = (i >> 1) ? -1.0f : 1.0f;
                    g.drawLine (x, y, x + dx * L, y, 1.5f);
                    g.drawLine (x, y, x, y + dy * L, 1.5f);
                    g.fillRect (x + dx * 4.0f - 1.5f, y + dy * 4.0f - 1.5f, 3.0f, 3.0f);
                }
            }

            grimoire::credit (g, juce::Rectangle<float> (18.0f, (float) H - 24.0f, (float) W - 36.0f, 16.0f), P.dim.withAlpha (0.8f));

            // the mark, eyebrow and title
            const juce::Rectangle<float> markR (18.0f, 12.0f, 36.0f, 36.0f);
            g.setColour (P.accent.withAlpha (0.14f));   // wax
            g.fillEllipse (markR.reduced (1.0f));
            g.setColour (P.accent);
            g.drawEllipse (markR.reduced (1.0f), 1.3f);
            tickRing (g, markR.getCentre(), 15.5f, 24, 2.2f, P.accent.withAlpha (0.55f), 0.0f, 6, 0.9f);
            if (spec.mark) spec.mark (g, markR.reduced (9.0f), P.accent2);
            g.setColour (P.dim);
            g.setFont (cinzel (9.5f).withExtraKerningFactor (0.3f));
            g.drawText ("AUDIO SUMMONER   .   RITE", 64, 12, 260, 12, juce::Justification::centredLeft, false);
            // the logo, "AUDIO SUMMONER" and the version are a link to the website (see Brand.h)
            brand::mark (brand::logo, markR.expanded (2.0f));
            brand::mark (brand::name, { 64.0f, 10.0f, 112.0f, 14.0f });
            {
                const auto vr = skc::parch() ? juce::Rectangle<float> ((float) W - 18.0f - 64.0f, 10.0f, 64.0f, 9.0f)   // (inside the double rule)
                                             : juce::Rectangle<float> ((float) W - 18.0f - 64.0f, 1.0f, 64.0f, 11.0f).translated (spec.keyR.isEmpty() ? 0.0f : -10.0f, 0.0f);   // (opt-in: clear of the corner mark)
                g.setFont (cinzel (skc::parch() ? 8.0f : 8.5f));
                if (! skc::parch()) g.drawText (brand::versionLabel(), vr, juce::Justification::centredRight, false);   // (parchment: the credit line at the foot already carries it)
                brand::mark (brand::versionTag, vr);
            }
            g.setColour (P.ink);
            {
                // shrink a long title until it clears the preset chip
                const auto ttl = spec.title.toUpperCase();
                const float room = (float) juce::jmax (120, chip.getX() - 64 - 10);
                float fs = 22.0f;
                auto f = cinzel (fs).withExtraKerningFactor (0.12f);
                while (fs > 13.0f && f.getStringWidthFloat (ttl) > room) { fs -= 0.5f; f = cinzel (fs).withExtraKerningFactor (0.12f); }
                g.setFont (f);
                g.drawText (ttl, 64, 24, (int) room, 26, juce::Justification::centredLeft, false);
            }

            // the status line and the footer
            juce::String st;
            status (st);
            g.setColour (P.dim);
            g.setFont (mono (10.0f));
            g.drawText (st.toUpperCase(), 18, H - 69, W - 36, 14, juce::Justification::centredLeft, false);
            g.setColour (P.line);
            g.fillRect (18, H - 46, W - 36, 1);
            juce::String left, right;
            footer (left, right);
            g.setColour (P.dim);
            g.setFont (cinzel (10.0f).withExtraKerningFactor (0.12f));
            g.drawText (left.toUpperCase(), 18, H - 42, 320, 16, juce::Justification::centredLeft, false);
            g.drawText (right.toUpperCase(), W - 18 - 200, H - 42, 200, 16, juce::Justification::centredRight, false);
        }

    protected:
        virtual void tick() {}
        virtual void status (juce::String&) {}
        virtual void footer (juce::String& left, juce::String& right)
        {
            const int idx = proc.getPresetIndex();
            left = "Preset: " + (juce::isPositiveAndBelow (idx, proc.numPresets()) ? proc.presetName (idx) : juce::String ("Custom"));
            static const char* modes[4] = { "Stereo", "Binaural", "5.1", "7.1" };
            right = modes[juce::jlimit (0, 3, proc.getOutputMode())];
        }
        juce::String fmt (int param) const { return skc::formatValue (proc.info (param), proc.getParam (param)); }
        SkProcessorBase& proc;
        int W = kW, H = kH;                                          // this window's size (kW x kH unless Spec asks for a wider one)
        juce::Rectangle<int> stageR = stageRect;

        std::vector<std::unique_ptr<Node>> nodes;
        std::vector<std::unique_ptr<RiteButton>> buttons;
        std::unique_ptr<sk::fx::EffectsSwitch> fxSwitch, extSwitch;
        int fxShown = 0;
        bool cardFx = false;
        juce::Image stoneMask;   // the stone's reach: 40 % at the middle of the dial, full from about 260 px out
        juce::Image makeStoneMask() const
        {
            juce::Image m (juce::Image::SingleChannel, W, H, true);
            juce::Graphics mg (m);
            const juce::Point<float> c ((float) W * 0.5f, (float) stageR.getY() + (float) stageR.getHeight() * 0.47f);
            juce::ColourGradient gr (juce::Colours::white.withAlpha (0.40f), c, juce::Colours::white, c.translated (260.0f, 0.0f), true);
            gr.addColour (0.30, juce::Colours::white.withAlpha (0.45f));   // (faint over the inner dial)
            gr.addColour (0.65, juce::Colours::white.withAlpha (0.80f));
            mg.setGradientFill (gr);
            mg.fillAll();
            return m;
        }

        // the embers (the EMBERS row): no clicks; ten frames a second to watch the input, thirty while a burst rises
        struct FxLayer : public juce::Component, private juce::Timer
        {
            explicit FxLayer (Editor& e) : ed (e) { setInterceptsMouseClicks (false, false); extras.steady = sk::fx::lookFixed(); startTimerHz (10); }
            ~FxLayer() override { stopTimer(); }
            void paint (juce::Graphics& g) override { extras.paint (g); }
            void timerCallback() override
            {
                if (! sk::fx::extra (sk::fx::embersFx) && ! extras.active()) return;
                if (! demoDone && std::getenv ("SK_CARD_DEMO") != nullptr) { demoDone = true; extras.demo (riseArea(), ed, *this); return; }   // (the screenshot tool)
                if (! isShowing()) return;
                const float rdt = (float) juce::jmax (1, getTimerInterval()) * 0.001f;
                float inPeak = 0.0f;
                const int hops = juce::jlimit (1, 12, (int) (rdt * 100.0f) + 1);   // (10 ms each)
                for (int k = 0; k < hops; ++k) inPeak = juce::jmax (inPeak, ed.proc.envAgo (10.0f * (float) k, false));
                extras.step (rdt, riseArea(), ed, *this, inPeak);
                const int want = extras.active() ? 30 : 10;
                if (getTimerInterval() != 1000 / want) startTimerHz (want);
            }
            // where a burst starts and rises: the whole window, or (steady) the stage above the buttons, where the motes are not hidden
            juce::Rectangle<float> riseArea() const
            {
                const auto b = getLocalBounds().toFloat();
                return extras.steady ? b.withBottom (juce::jmin (b.getBottom(), (float) ed.stageR.getBottom())) : b;
            }
            Editor& ed;
            sk::fx::Extras extras;
            bool demoDone = false;
        };
        std::unique_ptr<FxLayer> fxLayer;

    private:
        void timerCallback() override
        {
            tick();
            if (cardFx)   // card effects: a full repaint when the switch moves, and once more when the stone is ready
            {
                const int on = sk::fx::controls3d() ? (sk::fx::Stone::get (sk::fx::stoneTex).ready.load() ? 2 : 1) : 0;
                if (on != fxShown) { fxShown = on; repaint(); }
            }
            repaint (0, H - 74, W, 24);
            repaint (0, H - 48, W, 48);
            chip.repaint();
            if (dragSet != nullptr) dragSet->repaint();
            for (auto& b : buttons) if (b->busy) b->repaint();
        }

        // The settings drawer, over the circle.
        struct Drawer : public juce::Component
        {
            Drawer()
            {
                addAndMakeVisible (close);
                addChildComponent (more);
                more.onClick = [this] { page = (page + 1) % (int) pages.size(); resized(); repaint(); };
            }
            void add (juce::Component& c) { addChildComponent (c); pages.back().push_back (&c); resized(); }
            void remove (juce::Component& c)
            {
                for (auto& pg : pages) pg.erase (std::remove (pg.begin(), pg.end(), &c), pg.end());
                removeChildComponent (&c);
                if (pages.size() > 1 && pages.back().empty()) { pages.pop_back(); page = juce::jmin (page, (int) pages.size() - 1); }
                resized();
            }
            void addButton (juce::Component& c) { addAndMakeVisible (c); btns.push_back (&c); resized(); }
            // opt-in: the rows added after this go on a second page (a button in the corner flips between them)
            void newPage() { if (! pages.back().empty()) pages.emplace_back(); resized(); }
            void paint (juce::Graphics& g) override
            {
                const auto& P = pal();
               #ifdef SK_GRIMOIRE
                g.fillAll (P.bg);
                sk::gm::panel (g, getLocalBounds().toFloat().reduced (0.5f), 12.0f, juce::Colour (sk::gm::theme().panel), 0.75f, 0.25f, {}, false);
               #else
                g.fillAll (P.bg.withAlpha (sk::lightmode::on() ? 1.0f : 0.97f));   // light mode: fully opaque, the dark card must not show through
                g.setColour (P.line);
                g.drawRect (getLocalBounds(), 1);
               #endif
                g.setColour (P.accent);
                g.setFont (cinzel (13.0f).withExtraKerningFactor (0.3f));
                if (pages.size() > 1)
                    g.drawText (juce::String (page + 1) + " / " + juce::String ((int) pages.size()), 20, 14, 200, 18, juce::Justification::centredLeft, false);
                // the settings are a card: chamfered corners, a diamond, a numeral, the name, a hairline
                const float x0 = 12.0f, x1 = (float) getWidth() - 12.0f, y0 = 44.0f, y1 = (float) cardBottom, k = 4.0f;
                juce::Path card;
                card.startNewSubPath (x0 + k, y0); card.lineTo (x1 - k, y0); card.lineTo (x1, y0 + k); card.lineTo (x1, y1 - k); card.lineTo (x1 - k, y1);
                card.lineTo (x0 + k, y1); card.lineTo (x0, y1 - k); card.lineTo (x0, y0 + k); card.closeSubPath();
               #ifdef SK_GRIMOIRE_KEEP
                const auto& CP = pal();   // the rows write in the window's ink, so the card stays parchment in light
               #else
                const auto& CP = cardOrPal();   // light mode: the settings card is a dark card
               #endif
                g.setGradientFill (juce::ColourGradient (CP.panel.brighter (0.1f), 0.0f, y0, CP.panel.darker (0.2f), 0.0f, y1, false));
                g.fillPath (card);
                g.setColour (CP.line);
                g.strokePath (card, juce::PathStrokeType (1.0f));
                juce::Path d;
                d.addQuadrilateral (x0 + 16.0f, y0 + 13.0f - 3.5f, x0 + 16.0f + 3.5f, y0 + 13.0f, x0 + 16.0f, y0 + 13.0f + 3.5f, x0 + 16.0f - 3.5f, y0 + 13.0f);
                g.setColour (P.accent);
                g.fillPath (d);
                g.setFont (cinzel (11.0f).withExtraKerningFactor (0.2f));
                g.drawText (juce::String (page == 0 ? "I   SETTINGS" : "II   MORE SETTINGS"), juce::Rectangle<float> (x0 + 28.0f, y0 + 4.0f, 240.0f, 18.0f), juce::Justification::centredLeft, false);
                g.setColour (P.accent.withAlpha (0.35f));
                g.fillRect (x0 + 8.0f, y0 + 25.0f, x1 - x0 - 16.0f, 1.0f);
            }
            void resized() override
            {
                close.setBounds (getWidth() - 40, 12, 26, 26);
                more.setVisible (pages.size() > 1);
                more.setButtonText (page + 1 < (int) pages.size() ? "MORE" : "BACK");
                more.setBounds (getWidth() - 40 - 8 - 84, 12, 84, 26);
                // the rows of this page, inside the card (a long page tightens its row spacing to fit)
                const int n = (int) pages[(size_t) page].size();
                const int bspace = (page == 0 && ! btns.empty()) ? 48 : 0;
                const int pitch = juce::jlimit (20, 30, (getHeight() - 44 - 26 - 10 - bspace) / juce::jmax (1, n)), rh = pitch >= 28 ? 24 : (pitch >= 22 ? 22 : 18);   // 1.x: floor 20 (was 23): 14 rows pushed the button row out of the drawer
                int y = 44 + 26;
                for (int pi = 0; pi < (int) pages.size(); ++pi)
                    for (auto* c : pages[(size_t) pi])
                    {
                        c->setVisible (pi == page);
                        if (pi == page) { c->setBounds (26, y, getWidth() - 52, rh); y += pitch; }
                    }
                cardBottom = y + 2;
                // the button row: narrower when there are many (four did not fit), and always inside the drawer
                const int nb = juce::jmax (1, (int) btns.size()), bw = juce::jmin (150, (getWidth() - 40 - 8 * (nb - 1)) / nb);
                const int by = juce::jmin (cardBottom + 8, getHeight() - 34 - 10);
                int x = 20;
                for (auto* b : btns) { b->setVisible (page == 0); b->setBounds (x, by, bw, 34); x += bw + 8; }
            }
            Glyph close { Glyph::close };
            RiteButton more { "MORE" };
            std::vector<std::vector<juce::Component*>> pages { {} };
            std::vector<juce::Component*> btns;
            int page = 0;
            int cardBottom = 100;
        };

        struct About : public juce::Component
        {
           #ifdef SK_GRIMOIRE
            static juce::Font aboutFont (float size) { return sk::gm::book (size * 0.93f); }
           #else
            static juce::Font aboutFont (float size) { return juce::Font (juce::FontOptions (size)); }
           #endif
            void paint (juce::Graphics& g) override
            {
                const auto& P = pal();
               #ifdef SK_GRIMOIRE
                g.fillAll (P.bg);
                sk::gm::panel (g, getLocalBounds().toFloat().reduced (0.5f), 12.0f, juce::Colour (sk::gm::theme().panel), 0.75f, 0.25f, {}, false);
               #else
                g.fillAll (P.bg.withAlpha (sk::lightmode::on() ? 1.0f : 0.97f));   // light mode: fully opaque, the dark card must not show through
                g.setColour (P.line);
                g.drawRect (getLocalBounds(), 1);
               #endif
                g.setColour (P.accent);
                g.setFont (cinzel (13.0f).withExtraKerningFactor (0.3f));
                g.drawText ("ABOUT THIS RITE", 20, 14, 300, 18, juce::Justification::centredLeft, false);
                g.setColour (P.ink);
                // the longest text that fits: start at the normal size and step down until it does (a long help text was cut off)
                const auto area = getLocalBounds().reduced (20).withTrimmedTop (30);
                float size = 14.5f * sk::kTextScale;
                for (; size > 9.0f; size -= 0.5f)
                {
                    juce::GlyphArrangement ga;
                    ga.addFittedText (aboutFont (size), text, (float) area.getX(), (float) area.getY(), (float) area.getWidth(), 10000.0f, juce::Justification::topLeft, 200, 1.0f);
                    if (ga.getBoundingBox (0, -1, true).getBottom() <= (float) area.getBottom()) break;
                }
                g.setFont (aboutFont (size));
                g.drawFittedText (text, area, juce::Justification::topLeft, 200, 1.0f);
            }
            void mouseDown (const juce::MouseEvent&) override { setVisible (false); }
            juce::String text;
        };

        Spec spec;
        LookAndFeel lnf;
        Chip chip;
        brand::Hook brandHook { *this };
        Glyph gear { Glyph::gear }, help { Glyph::help };
        std::function<void()> lightPalette;
        RiteButton* lightButton = nullptr;
        // (in the parchment Light mode the key is a raised cream key with the kit's lettering, not a system button)
        struct LicenseKey : juce::TextButton
        {
            using juce::TextButton::TextButton;
            void paintButton (juce::Graphics& g, bool over, bool down) override
            {
               #ifdef SK_GRIMOIRE
                {
                    sk::gm::key (g, getLocalBounds().toFloat().reduced (1.5f), false, over, down);
                    g.setColour (pal().ink); g.setFont (sk::gm::book (12.5f));
                    g.drawFittedText (getButtonText(), getLocalBounds().reduced (4, 0), juce::Justification::centred, 1, 0.75f);
                    return;
                }
               #endif
                if (! skc::parch()) { juce::TextButton::paintButton (g, over, down); return; }
                const auto& P = pal();
                const auto b = getLocalBounds().toFloat().reduced (1.5f);
                skc::raisedKey (g, b, 5.0f, false, over, down, P.accent, P.panel);
                g.setColour (P.ink);
                g.setFont (cinzel (11.0f).withExtraKerningFactor (0.14f));
                g.drawFittedText (getButtonText().toUpperCase(), b.toNearestInt().reduced (4, 0), juce::Justification::centred, 1, 0.75f);
            }
        } licenseButton { "ENTER KEY" };   // shown only while the plugin is unlicensed
        // 1.x: the tip is a window of its own (no parent): as a child of the scaled editor it was painted under or over its neighbours and left blocks (Reaver, Vessel, Slumber)
        struct SoftTip : sk::help::StyledTipWindow { using sk::help::StyledTipWindow::StyledTipWindow; };   // always on (no "?" gate), the kit's tip card
        SoftTip tips;
        Stage* stage = nullptr;
        DragSet* dragSet = nullptr;
        std::vector<int> mainParams;   // parameters already on the main page (see claimMain)
        std::vector<std::unique_ptr<Row>> rows;
        std::vector<std::unique_ptr<ToggleRow>> toggles;
        std::vector<std::unique_ptr<RiteButton>> dButtons;
        Drawer drawer;
        About about;
    };

    //==========================================================================
    // The window: scales smoothly (it is all vector).
    class Window : public juce::AudioProcessorEditor
    {
    public:
        Window (SkProcessorBase& p, std::unique_ptr<juce::Component> c)
            : juce::AudioProcessorEditor (&p), proc (p), content (std::move (c))
        {
            const float sc = juce::jlimit (0.7f, 2.5f, p.uiScale);
            baseW = content->getWidth() > 0 ? content->getWidth() : Editor::kW;     // the content's own size (a wide Rite sets its own)
            baseH = content->getHeight() > 0 ? content->getHeight() : Editor::kH;
            content->setBounds (0, 0, baseW, baseH);
            addAndMakeVisible (*content);
            setResizable (true, true);
            setResizeLimits ((int) (baseW * 0.7f), (int) (baseH * 0.7f), (int) (baseW * 2.5f), (int) (baseH * 2.5f));
            if (auto* cons = getConstrainer()) cons->setFixedAspectRatio ((double) baseW / (double) baseH);
            setSize (juce::roundToInt (baseW * sc), juce::roundToInt (baseH * sc));
            ready = true;
        }

        void parentHierarchyChanged() override { sk::useSoftwareRenderer (*this); }

        void resized() override
        {
            sk::useSoftwareRenderer (*this);   // see SkRenderer.h
            const float sc = (float) getWidth() / (float) baseW;
            content->setTransform (juce::AffineTransform::scale (sc));
            if (ready) proc.uiScale = sc;
        }

    private:
        SkProcessorBase& proc;
        std::unique_ptr<juce::Component> content;
        int baseW = Editor::kW, baseH = Editor::kH;
        bool ready = false;
    };

    template <class E, class P>
    juce::AudioProcessorEditor* makeEditor (P& p) { return new Window (p, std::make_unique<E> (p)); }
}
