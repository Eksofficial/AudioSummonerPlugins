#pragma once

// Rite 2.0: a compact Rite for tools you play while you mix (Trim, Scour). Opt-in: the Rite (SkRite.h) and every
// plugin on it are unchanged. The layout, from top to bottom:
//
//   - the family header: the mark, AUDIO SUMMONER . RITE 2.0, the name, the preset chip < name >, the gear and "?"
//   - the screen in the middle (the plugin draws it: a Stage), with three cells down each side. A cell has a name,
//     a small picture and its value; it drags a setting up and down, flips an on / off, opens a menu or runs an action
//   - three knobs under the screen, the middle one big with a lit ring
//   - a row with a segmented switch (a choice, or any pick the plugin keeps) and one or two pill buttons
//   - the foot: a slider on the left, a small knob in the middle, a slider on the right
//   - the status line, the footer and the credit, as on every Rite
// The settings drawer (gear) and the about page (?) cover the screen and the controls under it. Everything is vector
// and scales smoothly with sk::rite::Window. Cells, knobs and sliders can be rebound to another setting at any time
// (bind), so one set of controls can follow a picked module (Scour).
// The colours are sk::rite::pal(); slate() sets the Rite 2.0 greys with a plugin's own accent.

#include "SkRite.h"
#include <array>
#include <functional>
#include <memory>
#include <vector>

namespace sk::rite2
{
    using sk::rite::pal;
    using sk::rite::cinzel;
    using sk::rite::mono;
    using sk::rite::glow;
    using sk::rite::arc;
    using sk::rite::onCircle;
    using sk::rite::tickRing;
    constexpr float kPi2 = juce::MathConstants<float>::pi;

    // The Rite 2.0 greys (a cool slate) with the plugin's accent. Call it in createEditor before the window is made.
    inline juce::Colour& well() { static juce::Colour c { 0xff0d0f12 }; return c; }   // the screen's ground
    inline void slate (juce::Colour accent, juce::Colour accent2, juce::Colour glowCol, juce::Colour screen = juce::Colour (0xff0d0f12))
    {
        auto& P = pal();
        P.bg = juce::Colour (0xff15171b); P.panel = juce::Colour (0xff1f2228); P.line = juce::Colour (0xff363b44);
        P.ink = juce::Colour (0xffeceae6); P.dim = juce::Colour (0xff8e939d);
        P.accent = accent; P.accent2 = accent2; P.glow = glowCol;
        well() = screen;
    }

    //==========================================================================
    // Small pictures for the cells and the switch (drawn in a square, stroked in one colour).
    enum class Icon { none, power, polarity, clock, gain, lowcut, rings, autoGain, keep, ghost, order, print, learn, freeze,
                      output, swap, wave, tail, click, ess, hum, noise, width, dc, mix };

    inline void drawIcon (juce::Graphics& g, Icon ic, juce::Rectangle<float> r, juce::Colour c, float th = 1.6f)
    {
        if (ic == Icon::none) return;
        const float s = juce::jmin (r.getWidth(), r.getHeight());
        const auto q = juce::Rectangle<float> (s, s).withCentre (r.getCentre());
        const float x0 = q.getX(), y0 = q.getY(), cx = q.getCentreX(), cy = q.getCentreY(), u = s / 24.0f;
        auto P = [&] (float x, float y) { return juce::Point<float> (x0 + x * u, y0 + y * u); };
        const juce::PathStrokeType st (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        g.setColour (c);
        juce::Path p;
        switch (ic)
        {
            case Icon::power:
                p.addCentredArc (cx, cy + u, 8.0f * u, 8.0f * u, 0.0f, 0.75f, kPi2 * 2.0f - 0.75f, true);
                p.startNewSubPath (P (12, 3)); p.lineTo (P (12, 12));
                break;
            case Icon::polarity:
                p.addEllipse (q.reduced (5.0f * u));
                p.startNewSubPath (P (5, 19)); p.lineTo (P (19, 5));
                break;
            case Icon::clock:
                p.addEllipse (q.reduced (3.5f * u));
                p.startNewSubPath (P (12, 6.5f)); p.lineTo (P (12, 12)); p.lineTo (P (16, 14.5f));
                break;
            case Icon::gain:
                p.startNewSubPath (P (3, 19)); p.lineTo (P (21, 19)); p.lineTo (P (21, 5)); p.closeSubPath();
                break;
            case Icon::lowcut:
                p.startNewSubPath (P (21, 8)); p.lineTo (P (11, 8)); p.quadraticTo (P (7, 8), P (5, 19));
                p.startNewSubPath (P (3, 21)); p.lineTo (P (21, 21));
                break;
            case Icon::rings:
                p.addEllipse (P (3, 6).x, P (3, 6).y, 12.0f * u, 12.0f * u);
                p.addEllipse (P (9, 6).x, P (9, 6).y, 12.0f * u, 12.0f * u);
                break;
            case Icon::autoGain:
                p.startNewSubPath (P (5, 19)); p.lineTo (P (12, 4)); p.lineTo (P (19, 19));
                p.startNewSubPath (P (8, 13.5f)); p.lineTo (P (16, 13.5f));
                p.startNewSubPath (P (2, 9)); p.lineTo (P (2, 15));
                p.startNewSubPath (P (22, 9)); p.lineTo (P (22, 15));
                break;
            case Icon::keep:
                p.addCentredArc (cx, P (0, 14).y, 8.0f * u, 9.0f * u, 0.0f, -kPi2 * 0.5f, kPi2 * 0.5f, true);
                p.addRoundedRectangle (P (3, 13).x, P (3, 13).y, 4.0f * u, 7.0f * u, 1.5f * u);
                p.addRoundedRectangle (P (17, 13).x, P (17, 13).y, 4.0f * u, 7.0f * u, 1.5f * u);
                break;
            case Icon::ghost:
                p.startNewSubPath (P (5, 20)); p.lineTo (P (5, 11));
                p.addCentredArc (cx, P (0, 11).y, 7.0f * u, 7.0f * u, 0.0f, -kPi2 * 0.5f, kPi2 * 0.5f, false);
                p.lineTo (P (19, 20)); p.lineTo (P (16.5f, 18)); p.lineTo (P (14, 20)); p.lineTo (P (12, 18)); p.lineTo (P (10, 20)); p.lineTo (P (7.5f, 18)); p.closeSubPath();
                g.fillEllipse (P (8.5f, 10).x, P (8.5f, 10).y, 2.2f * u, 2.6f * u);
                g.fillEllipse (P (13.3f, 10).x, P (13.3f, 10).y, 2.2f * u, 2.6f * u);
                break;
            case Icon::order:
                for (auto pt : { P (4, 17), P (12, 7), P (20, 17) }) p.addEllipse (pt.x - 2.5f * u, pt.y - 2.5f * u, 5.0f * u, 5.0f * u);
                p.startNewSubPath (P (5.6f, 15)); p.lineTo (P (10.4f, 9));
                p.startNewSubPath (P (13.6f, 9)); p.lineTo (P (18.4f, 15));
                break;
            case Icon::print:
                for (int i = 0; i < 3; ++i) p.addCentredArc (cx, P (0, 15).y, (4.0f + 3.5f * (float) i) * u, (4.0f + 3.5f * (float) i) * u, 0.0f, -1.2f, 1.2f, true);
                p.startNewSubPath (P (12, 15)); p.lineTo (P (12, 20));
                break;
            case Icon::learn:
                p.addEllipse (q.reduced (3.5f * u));
                g.fillEllipse (q.reduced (8.0f * u));
                break;
            case Icon::freeze:
                for (int i = 0; i < 3; ++i)
                {
                    const float a = kPi2 * (float) i / 3.0f;
                    const auto d = juce::Point<float> (std::sin (a), -std::cos (a)) * (9.0f * u);
                    p.startNewSubPath (q.getCentre() - d); p.lineTo (q.getCentre() + d);
                    for (float sg : { -1.0f, 1.0f })
                    {
                        const auto e = q.getCentre() + d * (0.6f * sg);
                        const auto n = juce::Point<float> (-d.y, d.x) * 0.22f;
                        p.startNewSubPath (e + n + d * (0.18f * sg)); p.lineTo (e); p.lineTo (e - n + d * (0.18f * sg));
                    }
                }
                break;
            case Icon::output:
                p.startNewSubPath (P (3, 12)); p.lineTo (P (15, 12));
                p.startNewSubPath (P (11, 7)); p.lineTo (P (16, 12)); p.lineTo (P (11, 17));
                p.startNewSubPath (P (20, 4)); p.lineTo (P (20, 20));
                break;
            case Icon::swap:
                p.startNewSubPath (P (4, 8)); p.lineTo (P (19, 8)); p.startNewSubPath (P (15, 4)); p.lineTo (P (19, 8)); p.lineTo (P (15, 12));
                p.startNewSubPath (P (20, 16)); p.lineTo (P (5, 16)); p.startNewSubPath (P (9, 12)); p.lineTo (P (5, 16)); p.lineTo (P (9, 20));
                break;
            case Icon::wave:
            case Icon::hum:
                p.startNewSubPath (P (2, 12));
                for (int i = 1; i <= 40; ++i) { const float t = (float) i / 40.0f; p.lineTo (P (2.0f + 20.0f * t, 12.0f - 6.5f * std::sin (t * kPi2 * 4.0f))); }
                if (ic == Icon::hum) { p.startNewSubPath (P (2, 21)); p.lineTo (P (22, 21)); for (int i = 0; i < 4; ++i) { p.startNewSubPath (P (4.5f + 5.0f * (float) i, 21)); p.lineTo (P (4.5f + 5.0f * (float) i, 19)); } }
                break;
            case Icon::tail:
                for (int i = 0; i < 6; ++i) { const float x = 3.0f + 3.6f * (float) i, h = 16.0f * std::pow (0.66f, (float) i); p.startNewSubPath (P (x, 20)); p.lineTo (P (x, 20.0f - h)); }
                p.startNewSubPath (P (2, 20)); p.lineTo (P (22, 20));
                break;
            case Icon::click:
                p.startNewSubPath (P (2, 14)); p.lineTo (P (9, 14)); p.lineTo (P (11, 3)); p.lineTo (P (13, 21)); p.lineTo (P (15, 14)); p.lineTo (P (22, 14));
                break;
            case Icon::ess:
                p.startNewSubPath (P (17, 6)); p.cubicTo (P (14, 3), P (6, 4), P (7, 9)); p.cubicTo (P (8, 13), P (17, 11), P (17, 16));
                p.cubicTo (P (17, 21), P (8, 21), P (6, 17));
                break;
            case Icon::noise:
            {
                const float ys[12] = { 12, 7, 15, 9, 18, 6, 14, 10, 17, 8, 13, 11 };
                p.startNewSubPath (P (2, 12));
                for (int i = 0; i < 12; ++i) p.lineTo (P (3.7f + 1.7f * (float) i, ys[i]));
                break;
            }
            case Icon::width:
                p.startNewSubPath (P (12, 5)); p.lineTo (P (12, 19));
                p.startNewSubPath (P (3, 12)); p.lineTo (P (9, 12)); p.startNewSubPath (P (6, 9)); p.lineTo (P (3, 12)); p.lineTo (P (6, 15));
                p.startNewSubPath (P (15, 12)); p.lineTo (P (21, 12)); p.startNewSubPath (P (18, 9)); p.lineTo (P (21, 12)); p.lineTo (P (18, 15));
                break;
            case Icon::dc:
                p.startNewSubPath (P (2, 12)); p.lineTo (P (22, 12));
                p.startNewSubPath (P (2, 17)); p.lineTo (P (22, 17));
                p.addEllipse (P (9, 2).x, P (9, 2).y, 6.0f * u, 7.0f * u);
                break;
            case Icon::mix:
                p.addEllipse (P (2, 6).x, P (2, 6).y, 12.0f * u, 12.0f * u);
                g.fillEllipse (P (10, 6).x, P (10, 6).y, 12.0f * u, 12.0f * u);
                break;
            case Icon::none: break;
        }
        g.strokePath (p, st);
    }

    //==========================================================================
    // A side cell: the name on top, a picture, the value under it. kind 0 settings drag up and down (and take the wheel),
    // on / off settings flip, choices open a menu; an action cell runs onClick. Double-click a dragged one for its default.
    class Cell : public juce::Slider
    {
    public:
        enum Mode { drag, toggle, menu, action };

        Cell (SkProcessorBase& p, juce::String label, Icon ic) : proc (p), name (std::move (label)), icon (ic)
        {
            setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            setMouseDragSensitivity (240);
        }

        // (re)bind to a setting; -1 makes it an action cell
        void bind (int param)
        {
            attachment.reset();
            index = param;
            if (param < 0) { mode = action; info = nullptr; return; }
            info = &proc.info (param);
            mode = info->kind == 0 ? drag : (info->kind == 1 ? toggle : menu);
            if (mode == drag)
            {
                attachment = std::make_unique<juce::SliderParameterAttachment> (*proc.state->getParameter (info->id), *this, nullptr);
                setDoubleClickReturnValue (true, info->def);
            }
            if (tip.isEmpty()) setTooltip (proc.paramHelp (param));
            sk::help::setTipTitle (*this, juce::String (info->name));
            repaint();
        }

        juce::String name, tip;
        Icon icon;
        std::function<juce::String()> labelFn;                         // opt-in: the name now (a cell that follows a pick)
        std::function<juce::String()> valueFn;                         // opt-in: the value text now
        std::function<juce::String()> subFn;                           // opt-in: a small line under the value
        std::function<bool()> litFn;                                   // opt-in: lit (an action cell, or a dragged one that is busy)
        std::function<bool()> greyFn;                                  // opt-in: drawn faint (still works)
        std::function<void (juce::PopupMenu&)> menuFn;                 // opt-in: a menu of its own (with pickFn)
        std::function<void (int)> pickFn;
        std::function<void (juce::Graphics&, juce::Rectangle<float>, juce::Colour)> iconFn;   // opt-in: a picture of its own
        std::function<void()> onClick;                                 // an action cell
        juce::Colour tint;                                             // opt-in: the cell's own accent (transparent = the palette's)
        int index = -1;
        Mode mode = action;

        bool on() const
        {
            if (litFn) return litFn();
            return info != nullptr && (mode == toggle) && proc.getParam (index) > 0.5f;
        }

        void paint (juce::Graphics& g) override
        {
            const auto& P = pal();
            const auto ac = tint.isTransparent() ? P.accent : tint;
            const auto b = getLocalBounds().toFloat().reduced (1.0f);
            const bool hot = isMouseOverOrDragging(), lit = on(), grey = greyFn && greyFn();
            const float fa = grey ? 0.45f : 1.0f;
            g.setColour ((lit ? ac.withAlpha (0.10f).overlaidWith (P.panel.withAlpha (0.85f)) : P.panel).brighter (hot ? 0.06f : 0.0f));
            g.fillRoundedRectangle (b, 7.0f);
            g.setColour (lit ? ac.withAlpha (0.75f) : (hot ? P.line.brighter (0.25f) : P.line));
            g.drawRoundedRectangle (b, 7.0f, 1.1f);
            if (lit) glow (g, b.getCentre().translated (0.0f, -6.0f), b.getWidth() * 0.45f, P.glow, 0.10f);

            // the name
            g.setColour ((lit ? ac : (hot ? P.ink : P.dim)).withMultipliedAlpha (fa));
            g.setFont (cinzel (9.5f).withExtraKerningFactor (0.14f));
            g.drawFittedText ((labelFn ? labelFn() : name).toUpperCase(), juce::Rectangle<int> (4, 6, getWidth() - 8, 13), juce::Justification::centred, 1, 0.7f);
            // the on / off light
            if (mode == toggle || (mode == action && litFn))
            {
                const juce::Rectangle<float> led (b.getRight() - 12.0f, b.getBottom() - 12.0f, 5.0f, 5.0f);   // (bottom right: the name keeps the top)
                if (lit) glow (g, led.getCentre(), 7.0f, P.glow, 0.7f);
                g.setColour (lit ? ac : P.line.brighter (0.1f));
                g.fillEllipse (led);
            }
            // the picture
            const juce::Rectangle<float> ir (b.getCentreX() - 13.0f, 23.0f, 26.0f, 26.0f);
            const auto icol = (lit ? ac : (hot ? P.ink : P.ink.withAlpha (0.62f))).withMultipliedAlpha (fa);
            if (iconFn) iconFn (g, ir, icol); else drawIcon (g, icon, ir, icol);

            // the value
            juce::String v;
            if (valueFn) v = valueFn();
            else if (info != nullptr)
            {
                const float x = proc.getParam (index);
                if (mode == drag) v = skc::formatValue (*info, getValue());
                else if (mode == toggle) v = x > 0.5f ? "ON" : "OFF";
                else { const int i = juce::jlimit (0, juce::jmax (0, info->numChoices - 1), (int) std::lround (x)); v = info->choices != nullptr ? juce::String (info->choices[i]) : juce::String (i); }
            }
            vtick.changed (v);
            g.setColour (vtick.colour ((hot ? P.ink : P.ink.withAlpha (0.9f)).withMultipliedAlpha (fa), P.ink));
            const bool hasSub = (bool) subFn;
            const float vy = hasSub ? b.getBottom() - 34.0f : b.getBottom() - 28.0f;
            g.setFont (mono (v.length() > 9 ? 9.0f : 10.5f, 0.02f));
            auto vr = juce::Rectangle<float> (b.getX() + 4.0f, vy + vtick.offset(), b.getWidth() - 8.0f, 14.0f);
            if (mode == menu || menuFn) vr = vr.withTrimmedRight (8.0f);
            g.drawFittedText (v.toUpperCase(), vr.toNearestInt(), juce::Justification::centred, 1, 0.7f);
            if (mode == menu || menuFn)
            {
                juce::Path t;
                const float tx = b.getRight() - 12.0f, ty = vy + 6.0f;
                t.addTriangle (tx - 3.0f, ty - 1.5f, tx + 3.0f, ty - 1.5f, tx, ty + 2.5f);
                g.setColour (P.dim.withMultipliedAlpha (fa));
                g.fillPath (t);
            }
            if (hasSub)
            {
                g.setColour (P.dim.withMultipliedAlpha (fa));
                g.setFont (mono (7.5f, 0.02f));
                g.drawFittedText (subFn().toUpperCase(), juce::Rectangle<float> (b.getX() + 3.0f, b.getBottom() - 19.0f, b.getWidth() - 6.0f, 10.0f).toNearestInt(), juce::Justification::centred, 1, 0.6f);
            }
            // a dragged setting's bar along the foot (signed ranges fill from the middle)
            if (mode == drag && info != nullptr)
            {
                const auto bar = juce::Rectangle<float> (b.getX() + 12.0f, b.getBottom() - 8.0f, b.getWidth() - 24.0f, 3.0f);
                g.setColour (P.line);
                g.fillRoundedRectangle (bar, 1.5f);
                const float n = (float) valueToProportionOfLength (getValue());
                const bool sgn = info->lo < 0.0f && info->hi > 0.0f;
                const float z = sgn ? (float) valueToProportionOfLength (0.0) : 0.0f;
                g.setColour (ac.withMultipliedAlpha (fa));
                const float a0 = bar.getX() + bar.getWidth() * juce::jmin (z, n), a1 = bar.getX() + bar.getWidth() * juce::jmax (z, n);
                g.fillRoundedRectangle (a0, bar.getY(), juce::jmax (2.0f, a1 - a0), bar.getHeight(), 1.5f);
            }
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            if (mode == drag) { juce::Slider::mouseDown (e); return; }
            if (menuFn || mode == menu) { showMenu(); return; }
            if (mode == toggle) { proc.setParamFromUi (index, proc.getParam (index) > 0.5f ? 0.0f : 1.0f); repaint(); return; }
            if (onClick) onClick();
            repaint();
        }
        void mouseDrag (const juce::MouseEvent& e) override { if (mode == drag) juce::Slider::mouseDrag (e); }
        void mouseUp (const juce::MouseEvent& e) override { if (mode == drag) juce::Slider::mouseUp (e); }
        void mouseDoubleClick (const juce::MouseEvent& e) override { if (mode == drag) juce::Slider::mouseDoubleClick (e); }
        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override { if (mode == drag) juce::Slider::mouseWheelMove (e, w); }
        void mouseEnter (const juce::MouseEvent& e) override { juce::Slider::mouseEnter (e); repaint(); }
        void mouseExit (const juce::MouseEvent& e) override { juce::Slider::mouseExit (e); repaint(); }

    private:
        void showMenu()
        {
            juce::PopupMenu m;
            if (menuFn) menuFn (m);
            else if (info != nullptr)
            {
                const int cur = (int) std::lround (proc.getParam (index));
                for (int i = 0; i < info->numChoices; ++i) m.addItem (i + 1, info->choices != nullptr ? juce::String (info->choices[i]) : juce::String (i), true, i == cur);
            }
            m.setLookAndFeel (&getLookAndFeel());
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                             [safe = juce::Component::SafePointer<Cell> (this)] (int r)
                             {
                                 if (safe == nullptr || r <= 0) return;
                                 if (safe->pickFn) safe->pickFn (r);
                                 else if (safe->info != nullptr) safe->proc.setParamFromUi (safe->index, (float) (r - 1));
                                 safe->repaint();
                             });
        }
        SkProcessorBase& proc;
        const ParamInfo* info = nullptr;
        std::unique_ptr<juce::SliderParameterAttachment> attachment;
        sk::anim::ValueTick vtick { *this };
    };

    //==========================================================================
    // A knob: an arc that fills with the value, the value in the middle, the name under it. big adds the lit ring of ticks.
    // Drag up and down, double-click for the default. Summoner Link shows Puppeteer's offset as an outer arc.
    class Knob : public juce::Slider
    {
    public:
        Knob (SkProcessorBase& p, float radius, bool bigKnob) : proc (p), R (radius), big (bigKnob)
        {
            if (p.linkOn()) ring.start (*this);
            setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            setMouseDragSensitivity (big ? 260 : 200);
        }
        void bind (int param, const juce::String& label = {})
        {
            attachment.reset();
            index = param;
            info = &proc.info (param);
            if (label.isNotEmpty()) name = label; else if (name.isEmpty()) name = info->name;
            attachment = std::make_unique<juce::SliderParameterAttachment> (*proc.state->getParameter (info->id), *this, nullptr);
            setDoubleClickReturnValue (true, info->def);
            setTooltip (proc.paramHelp (param));
            sk::help::setTipTitle (*this, juce::String (info->name));
            repaint();
        }

        juce::String name;
        std::function<juce::String()> labelFn;
        std::function<juce::String (double)> valueFn;
        std::function<bool()> greyFn;
        juce::Colour tint;
        int index = -1;

        void paint (juce::Graphics& g) override
        {
            if (info == nullptr) return;
            const auto& P = pal();
            const auto ac = tint.isTransparent() ? P.accent : tint;
            const auto b = getLocalBounds().toFloat();
            const float pad = big ? 16.0f : 9.0f;
            const juce::Point<float> c (b.getCentreX(), pad + R);
            const bool hot = isMouseOverOrDragging(), grey = greyFn && greyFn();
            const float fa = grey ? 0.4f : 1.0f;
            const float norm = juce::jlimit (0.0f, 1.0f, sk::motion::animate (*this, (float) valueToProportionOfLength (getValue()), 0.002f).v);
            const float from = -kPi2 * 0.75f, to = kPi2 * 0.75f, at = from + (to - from) * norm;
            const bool sgn = info->kind == 0 && info->lo < 0.0f && info->hi > 0.0f;
            const float zero = sgn ? from + (to - from) * (float) valueToProportionOfLength (0.0) : from;

            if (big)
            {
                // the ring: ticks all round, lit up to the value
                const int n = 41;
                for (int i = 0; i < n; ++i)
                {
                    const float a = from + (to - from) * (float) i / (float) (n - 1);
                    const bool litT = sgn ? (a >= juce::jmin (zero, at) - 0.001f && a <= juce::jmax (zero, at) + 0.001f) : a <= at + 0.001f;
                    g.setColour ((litT ? ac : P.line).withMultipliedAlpha (fa));
                    g.drawLine (juce::Line<float> (onCircle (c, R + 9.0f, a), onCircle (c, R + (i % 5 == 0 ? 15.0f : 13.0f), a)), litT ? 1.6f : 1.1f);
                }
            }
            // the body: a dark disc with a soft rim
            g.setGradientFill (juce::ColourGradient (P.panel.brighter (0.18f), c.x, c.y - R, P.bg.darker (0.3f), c.x, c.y + R, false));
            g.fillEllipse (c.x - R, c.y - R, R * 2.0f, R * 2.0f);
            g.setColour (P.line.brighter (hot ? 0.3f : 0.0f));
            g.drawEllipse (c.x - R, c.y - R, R * 2.0f, R * 2.0f, 1.0f);
            glow (g, c, R * 1.5f, P.glow, (hot ? 0.12f : 0.05f) * fa);
            const float ar = R - (big ? 7.0f : 5.0f);
            arc (g, c, ar, from, to, P.line, big ? 3.0f : 2.4f);
            if (info->kind == 2)
            {
                const int n = juce::jmax (2, info->numChoices), cur = (int) std::lround (getValue());
                for (int i = 0; i < n; ++i)
                {
                    const auto pt = onCircle (c, ar, from + (to - from) * (float) i / (float) (n - 1));
                    g.setColour ((i == cur ? ac : P.line.brighter (0.2f)).withMultipliedAlpha (fa));
                    const float d = i == cur ? 6.0f : 3.4f;
                    g.fillEllipse (pt.x - d * 0.5f, pt.y - d * 0.5f, d, d);
                }
            }
            else
            {
                arc (g, c, ar, juce::jmin (zero, at), juce::jmax (zero, at), ac.withAlpha (0.45f * fa), big ? 6.0f : 5.0f);
                arc (g, c, ar, juce::jmin (zero, at), juce::jmax (zero, at), ac.withMultipliedAlpha (fa), big ? 2.6f : 2.2f);
            }
            // the pointer
            {
                const auto p0 = onCircle (c, R * 0.30f, at), p1 = onCircle (c, ar - 1.0f, at);
                g.setColour (P.accent2.withMultipliedAlpha (fa));
                g.drawLine (juce::Line<float> (p0, p1), big ? 2.2f : 1.8f);
            }
            // Summoner Link: Puppeteer's offset
            if (ringOff != 0.0f)
            {
                const float a1 = from + (to - from) * juce::jlimit (0.0f, 1.0f, norm + ringOff);
                arc (g, c, R + 3.0f, juce::jmin (at, a1), juce::jmax (at, a1), P.accent2.withAlpha (0.85f), 2.0f);
            }
            // the value in the middle (a big knob) or under the name (a small one)
            const auto txt = valueFn ? valueFn (getValue()) : skc::formatValue (*info, getValue());
            vtick.changed (txt);
            g.setColour (vtick.colour ((hot ? P.ink : P.ink.withAlpha (0.9f)).withMultipliedAlpha (fa), P.ink));
            if (big)
            {
                g.setFont (mono (txt.length() > 7 ? 10.0f : 12.5f, 0.0f));
                g.drawFittedText (txt.toUpperCase(), juce::Rectangle<float> (c.x - R * 0.62f, c.y + R * 0.28f + vtick.offset(), R * 1.24f, 14.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
            }
            const float ly = c.y + R + (big ? 18.0f : 6.0f);
            g.setColour ((hot ? P.ink : P.dim).withMultipliedAlpha (fa));
            g.setFont (cinzel (big ? 11.0f : 9.5f).withExtraKerningFactor (0.14f));
            g.drawFittedText ((labelFn ? labelFn() : name).toUpperCase(), juce::Rectangle<float> (0.0f, ly, b.getWidth(), 13.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
            if (! big)
            {
                g.setColour (vtick.colour ((hot ? P.ink : P.ink.withAlpha (0.85f)).withMultipliedAlpha (fa), P.ink));
                g.setFont (mono (txt.length() > 8 ? 8.5f : 9.5f, 0.0f));
                g.drawFittedText (txt.toUpperCase(), juce::Rectangle<float> (0.0f, ly + 13.0f + vtick.offset(), b.getWidth(), 12.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
            }
        }

    private:
        struct Ring : juce::Timer
        {
            Knob* k = nullptr;
            void start (Knob& kn) { k = &kn; startTimerHz (30); }
            void timerCallback() override
            {
                if (k->index < 0) return;
                const float o = k->proc.linkOffset (k->index);
                if (std::abs (o - k->ringOff) > 0.002f || (o == 0.0f) != (k->ringOff == 0.0f)) { k->ringOff = o; k->repaint(); }
            }
        };
        SkProcessorBase& proc;
        const ParamInfo* info = nullptr;
        float R;
        bool big;
        float ringOff = 0.0f;
        Ring ring;
        std::unique_ptr<juce::SliderParameterAttachment> attachment;
        sk::anim::ValueTick vtick { *this };
    };

    //==========================================================================
    // A segmented switch: one of a few, each a word and (opt-in) a picture. Bound to a choice setting, or to a pick the
    // plugin keeps (get / set).
    class Segments : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        struct Seg { juce::String text; Icon icon = Icon::none; juce::Colour tint {}; };
        std::vector<Seg> segs;
        std::function<int()> get;
        std::function<void (int)> set;

        void bindChoice (SkProcessorBase& p, int param)
        {
            auto* pp = &p;
            get = [pp, param] { return (int) std::lround (pp->getParam (param)); };
            set = [pp, param] (int i) { pp->setParamFromUi (param, (float) i); };
            setTooltip (p.paramHelp (param));
            sk::help::setTipTitle (*this, juce::String (p.info (param).name));
        }

        void paint (juce::Graphics& g) override
        {
            const auto& P = pal();
            const auto b = getLocalBounds().toFloat().reduced (1.0f);
            const float rr = b.getHeight() * 0.5f;
            g.setColour (P.bg.darker (0.25f));
            g.fillRoundedRectangle (b, rr);
            g.setColour (P.line);
            g.drawRoundedRectangle (b, rr, 1.1f);
            const int n = juce::jmax (1, (int) segs.size()), cur = get ? get() : 0;
            const float w = b.getWidth() / (float) n;
            for (int i = 0; i < n && i < (int) segs.size(); ++i)
            {
                const auto& s = segs[(size_t) i];
                const auto ac = s.tint.isTransparent() ? P.accent : s.tint;
                const auto r = juce::Rectangle<float> (b.getX() + w * (float) i, b.getY(), w, b.getHeight()).reduced (3.0f, 3.0f);
                const bool sel = i == cur, hot = i == hover;
                if (sel)
                {
                    g.setColour (ac.withAlpha (0.20f).overlaidWith (P.panel.withAlpha (0.6f)));
                    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
                    g.setColour (ac.withAlpha (0.85f));
                    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.1f);
                }
                else if (i > 0 && cur != i - 1)
                {
                    g.setColour (P.line.withAlpha (0.7f));
                    g.fillRect (r.getX() - 3.0f, b.getY() + 8.0f, 1.0f, b.getHeight() - 16.0f);
                }
                const auto col = sel ? P.ink : (hot ? P.ink.withAlpha (0.85f) : P.dim);
                const bool hasIcon = s.icon != Icon::none;
                g.setFont (cinzel (9.5f).withExtraKerningFactor (0.12f));
                const float tw = s.text.isEmpty() ? 0.0f : juce::jmin (r.getWidth() - (hasIcon ? 22.0f : 4.0f), g.getCurrentFont().getStringWidthFloat (s.text.toUpperCase()) + 2.0f);
                const float iw = hasIcon ? 16.0f : 0.0f, gap = hasIcon && tw > 0.0f ? 4.0f : 0.0f;
                float x = r.getCentreX() - (iw + gap + tw) * 0.5f;
                if (hasIcon) { drawIcon (g, s.icon, { x, r.getCentreY() - 8.0f, 16.0f, 16.0f }, sel ? ac : col, 1.4f); x += iw + gap; }
                if (tw > 0.0f) { g.setColour (col); g.drawFittedText (s.text.toUpperCase(), juce::Rectangle<float> (x, r.getY(), tw, r.getHeight()).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f); }
            }
        }
        void mouseDown (const juce::MouseEvent& e) override
        {
            const int n = (int) segs.size();
            if (n == 0) return;
            const int i = juce::jlimit (0, n - 1, (int) ((float) e.x / (float) getWidth() * (float) n));
            if (set) set (i);
            repaint();
        }
        void mouseMove (const juce::MouseEvent& e) override
        {
            const int n = juce::jmax (1, (int) segs.size());
            const int h = juce::jlimit (0, n - 1, (int) ((float) e.x / (float) getWidth() * (float) n));
            if (h != hover) { hover = h; repaint(); }
        }
        void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }

    private:
        int hover = -1;
    };

    //==========================================================================
    // A pill: an on / off setting (or an action with litFn) as a rounded button with a small arrow.
    class Pill : public juce::Button
    {
    public:
        Pill (const juce::String& text) : juce::Button (text) {}
        void bind (SkProcessorBase& p, int param)
        {
            index = param;
            setClickingTogglesState (true);
            setTooltip (p.paramHelp (param));
            sk::help::setTipTitle (*this, juce::String (p.info (param).name));
            attachment = std::make_unique<juce::ButtonParameterAttachment> (*p.state->getParameter (p.info (param).id), *this, nullptr);
        }
        std::function<bool()> litFn;
        juce::Colour tint;
        int index = -1;

        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const auto& P = pal();
            const auto ac = tint.isTransparent() ? P.accent : tint;
            const auto b = getLocalBounds().toFloat().reduced (1.0f);
            const float rr = b.getHeight() * 0.5f;
            const bool on = litFn ? litFn() : getToggleState();
            g.setColour (on ? ac.withAlpha (0.22f).overlaidWith (P.panel.withAlpha (0.7f)) : (down ? P.panel.brighter (0.1f) : P.panel));
            g.fillRoundedRectangle (b, rr);
            g.setColour (on ? ac : (over ? P.line.brighter (0.3f) : P.line));
            g.drawRoundedRectangle (b, rr, on ? 1.5f : 1.1f);
            if (on) glow (g, b.getCentre(), b.getWidth() * 0.4f, P.glow, 0.10f);
            juce::Path t;
            const float tx = b.getX() + 16.0f, ty = b.getCentreY();
            t.addTriangle (tx - 3.0f, ty - 4.5f, tx - 3.0f, ty + 4.5f, tx + 4.5f, ty);
            g.setColour (on ? ac : P.dim);
            g.fillPath (t);
            g.setColour (on || over ? P.ink : P.ink.withAlpha (0.75f));
            g.setFont (cinzel (10.0f).withExtraKerningFactor (0.14f));
            g.drawFittedText (getButtonText().toUpperCase(), b.withTrimmedLeft (26.0f).withTrimmedRight (10.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
        }

    private:
        std::unique_ptr<juce::ButtonParameterAttachment> attachment;
    };

    //==========================================================================
    // A slider for the foot: the name and the value over a thin track with a round thumb.
    class Fader : public juce::Slider
    {
    public:
        Fader (SkProcessorBase& p) : proc (p)
        {
            setSliderStyle (juce::Slider::LinearHorizontal);
            setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            setSliderSnapsToMousePosition (false);
        }
        void bind (int param, const juce::String& label = {})
        {
            attachment.reset();
            index = param;
            info = &proc.info (param);
            if (label.isNotEmpty()) name = label; else if (name.isEmpty()) name = info->name;
            attachment = std::make_unique<juce::SliderParameterAttachment> (*proc.state->getParameter (info->id), *this, nullptr);
            setDoubleClickReturnValue (true, info->def);
            setTooltip (proc.paramHelp (param));
            sk::help::setTipTitle (*this, juce::String (info->name));
            repaint();
        }
        juce::String name;
        std::function<juce::String()> labelFn;
        std::function<juce::String (double)> valueFn;
        juce::Colour tint;
        int index = -1;

        void paint (juce::Graphics& g) override
        {
            if (info == nullptr) return;
            const auto& P = pal();
            const auto ac = tint.isTransparent() ? P.accent : tint;
            const auto b = getLocalBounds().toFloat();
            const bool hot = isMouseOverOrDragging();
            g.setColour (hot ? P.ink : P.dim);
            g.setFont (cinzel (9.5f).withExtraKerningFactor (0.14f));
            g.drawText ((labelFn ? labelFn() : name).toUpperCase(), juce::Rectangle<float> (8.0f, 2.0f, b.getWidth() * 0.6f, 14.0f), juce::Justification::centredLeft, false);
            const auto txt = valueFn ? valueFn (getValue()) : skc::formatValue (*info, getValue());
            vtick.changed (txt);
            g.setColour (vtick.colour (hot ? P.ink : P.ink.withAlpha (0.85f), P.ink));
            g.setFont (mono (10.0f, 0.0f));
            g.drawText (txt.toUpperCase(), juce::Rectangle<float> (b.getWidth() * 0.4f, 2.0f + vtick.offset(), b.getWidth() * 0.6f - 8.0f, 14.0f), juce::Justification::centredRight, false);
            const float ty = b.getBottom() - 14.0f, x0 = 10.0f, x1 = b.getWidth() - 10.0f;
            g.setColour (P.bg.darker (0.3f));
            g.fillRoundedRectangle (x0 - 4.0f, ty - 4.0f, x1 - x0 + 8.0f, 8.0f, 4.0f);
            g.setColour (P.line);
            g.drawRoundedRectangle (x0 - 4.0f, ty - 4.0f, x1 - x0 + 8.0f, 8.0f, 4.0f, 1.0f);
            const float n = (float) valueToProportionOfLength (getValue());
            const bool sgn = info->lo < 0.0f && info->hi > 0.0f;
            const float z = sgn ? (float) valueToProportionOfLength (0.0) : 0.0f;
            const float xa = x0 + (x1 - x0) * juce::jmin (z, n), xb = x0 + (x1 - x0) * juce::jmax (z, n), xt = x0 + (x1 - x0) * n;
            g.setColour (ac.withAlpha (0.85f));
            g.fillRoundedRectangle (xa, ty - 1.5f, juce::jmax (1.0f, xb - xa), 3.0f, 1.5f);
            glow (g, { xt, ty }, 12.0f, P.glow, hot ? 0.5f : 0.25f);
            g.setColour (P.accent2);
            g.fillEllipse (xt - 5.5f, ty - 5.5f, 11.0f, 11.0f);
            g.setColour (P.bg);
            g.drawEllipse (xt - 5.5f, ty - 5.5f, 11.0f, 11.0f, 1.2f);
        }
        // the track is where the thumb runs (the slider's own maths uses the whole width; keep it close)
        void resized() override { juce::Slider::resized(); }

    private:
        SkProcessorBase& proc;
        const ParamInfo* info = nullptr;
        std::unique_ptr<juce::SliderParameterAttachment> attachment;
        sk::anim::ValueTick vtick { *this };
    };

    //==========================================================================
    // The screen's ground: a dark well with a faint dot grid (a Stage can call it first).
    inline void drawWell (juce::Graphics& g, juce::Rectangle<float> r)
    {
        const auto& P = pal();
        g.setColour (well());
        g.fillRoundedRectangle (r, 9.0f);
        g.setColour (P.line.withAlpha (0.22f));
        for (float y = r.getY() + 14.0f; y < r.getBottom() - 6.0f; y += 20.0f)
            for (float x = r.getX() + 14.0f; x < r.getRight() - 6.0f; x += 20.0f)
                g.fillRect (x, y, 1.0f, 1.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, r.getCentreX(), r.getCentreY(), juce::Colours::black.withAlpha (0.35f), r.getX(), r.getY(), true));
        g.fillRoundedRectangle (r, 9.0f);
    }

    struct Spec
    {
        juce::String title;
        juce::String about;                                                               // shown when you press "?"
        std::function<void (juce::Graphics&, juce::Rectangle<float>, juce::Colour)> mark; // the little sigil beside the title
    };

    //==========================================================================
    // The whole Rite 2.0 window.
    class Editor : public juce::Component, private juce::Timer
    {
    public:
        static constexpr int kW = 560, kH = 660;
        static inline const juce::Rectangle<int> screenRect { 122, 64, 316, 280 };
        static inline const juce::Rectangle<int> coverRect { 14, 60, 532, 538 };   // the drawer and the about page

        Editor (SkProcessorBase& p, Spec s) : proc (p), spec (std::move (s)), chip (p), tips (this, 600)
        {
            setLookAndFeel (&lnf);
            addAndMakeVisible (chip);
            addAndMakeVisible (gear);
            addAndMakeVisible (help);
            gear.setTooltip ("More settings");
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
            setSize (kW, kH);
            startTimerHz (30);
        }
        ~Editor() override { stopTimer(); setLookAndFeel (nullptr); }

        // ---- building (call in the constructor) ----
        void setStage (juce::Component& s) { stage = &s; addAndMakeVisible (s); s.setBounds (screenRect.reduced (1)); s.toBack(); }

        // a side cell: right = the right column, row 0..2 from the top; param -1 for an action cell
        Cell& cell (bool right, int row, int param, const juce::String& label, Icon icon = Icon::none)
        {
            cells.push_back (std::make_unique<Cell> (proc, label, icon));
            auto& c = *cells.back();
            c.bind (param);
            addAndMakeVisible (c);
            c.setBounds (right ? 446 : 18, 64 + 96 * juce::jlimit (0, 2, row), 96, 88);
            return c;
        }
        Cell& actionCell (bool right, int row, const juce::String& label, Icon icon, std::function<void()> fn, const juce::String& tip = {})
        {
            auto& c = cell (right, row, -1, label, icon);
            c.onClick = std::move (fn);
            c.tip = tip;
            if (tip.isNotEmpty()) c.setTooltip (tip);
            return c;
        }
        // the knob row: slot 0 left, 1 the big one in the middle, 2 right
        Knob& knob (int slot, int param, const juce::String& label = {})
        {
            const bool big = slot == 1;
            knobs.push_back (std::make_unique<Knob> (proc, big ? 38.0f : 26.0f, big));
            auto& k = *knobs.back();
            k.bind (param, label);
            addAndMakeVisible (k);
            if (big) k.setBounds (200, 348, 160, 128);
            else k.setBounds (slot == 0 ? 44 : 396, 360, 120, 104);
            return k;
        }
        // the switch row: a segmented switch, then up to two pills on the right
        Segments& segments (std::vector<Segments::Seg> items)
        {
            seg = std::make_unique<Segments>();
            seg->segs = std::move (items);
            addAndMakeVisible (*seg);
            layoutRow();
            return *seg;
        }
        Pill& pill (int param, const juce::String& text)
        {
            pills.push_back (std::make_unique<Pill> (text));
            pills.back()->bind (proc, param);
            addAndMakeVisible (*pills.back());
            layoutRow();
            return *pills.back();
        }
        Pill& actionPill (const juce::String& text, std::function<bool()> lit, std::function<void()> fn, const juce::String& tip = {})
        {
            pills.push_back (std::make_unique<Pill> (text));
            auto& pl = *pills.back();
            pl.litFn = std::move (lit);
            pl.onClick = std::move (fn);
            pl.setTooltip (tip);
            addAndMakeVisible (pl);
            layoutRow();
            return pl;
        }
        // the foot
        Fader& footLeft (int param, const juce::String& label = {}) { return foot (0, param, label); }
        Fader& footRight (int param, const juce::String& label = {}) { return foot (1, param, label); }
        Knob& footKnob (int param, const juce::String& label = {})
        {
            knobs.push_back (std::make_unique<Knob> (proc, 17.0f, false));
            auto& k = *knobs.back();
            k.bind (param, label);
            addAndMakeVisible (k);
            k.setBounds (230, 520, 100, 70);
            return k;
        }

        // the settings drawer: a row you click or drag (on / off settings are two-step rows)
        sk::rite::Row& setting (int param, const juce::String& label = {})
        {
            rows.push_back (std::make_unique<sk::rite::Row> (proc, param, label));
            drawer.add (*rows.back());
            return *rows.back();
        }
        sk::rite::RiteButton* settingButton (const juce::String& text, std::function<void()> fn)
        {
            dButtons.push_back (std::make_unique<sk::rite::RiteButton> (text));
            dButtons.back()->onClick = std::move (fn);
            drawer.addButton (*dButtons.back());
            return dButtons.back().get();
        }
        void settingsPage (const juce::String& title = {}) { drawer.newPage (title); }
        void firstPageTitle (const juce::String& title) { drawer.titles[0] = title; }
        void menuSize (float font, int rowH) { lnf.menuFont = font; lnf.menuRowH = rowH; }
        // open the drawer at one of its pages (a cell's menu can lead there)
        void openSettingsPage (int page)
        {
            drawer.page = juce::jlimit (0, (int) drawer.pages.size() - 1, page);
            drawer.resized();
            about.setVisible (false);
            drawer.setVisible (true);
            drawer.toFront (false);
            drawer.repaint();
        }

        void resized() override
        {
            chip.setBounds (kW - 18 - 28 - 6 - 28 - 8 - 182, 14, 182, 28);
            gear.setBounds (kW - 18 - 28 - 6 - 28, 14, 28, 28);
            help.setBounds (kW - 18 - 28, 14, 28, 28);
            licenseButton.setBounds (screenRect.getRight() - 118, screenRect.getY() + 8, 108, 20);
            licenseButton.toFront (false);
            if (stage != nullptr) stage->setBounds (screenRect.reduced (1));
            drawer.setBounds (coverRect);
            about.setBounds (coverRect);
            layoutRow();
        }

        void paint (juce::Graphics& g) override
        {
            const auto& P = pal();
            g.fillAll (P.bg);
            g.setGradientFill (juce::ColourGradient (P.panel.withAlpha (0.55f), (float) kW * 0.5f, 220.0f, P.bg, 0.0f, (float) kH, true));
            g.fillRect (getLocalBounds());
            g.setColour (P.line.withAlpha (0.7f));
            g.drawRect (getLocalBounds(), 1);
            // the family's gilt corners with their dot
            {
                g.setColour (P.accent.withAlpha (0.8f));
                const float L = 16.0f, m = 6.0f, w = (float) kW, h = (float) kH;
                const float xs[2] = { m, w - m }, ys[2] = { m, h - m };
                for (int i = 0; i < 4; ++i)
                {
                    const float x = xs[i & 1], y = ys[i >> 1], dx = (i & 1) ? -1.0f : 1.0f, dy = (i >> 1) ? -1.0f : 1.0f;
                    g.drawLine (x, y, x + dx * L, y, 1.5f);
                    g.drawLine (x, y, x, y + dy * L, 1.5f);
                    g.fillRect (x + dx * 4.0f - 1.5f, y + dy * 4.0f - 1.5f, 3.0f, 3.0f);
                }
            }
            grimoire::credit (g, juce::Rectangle<float> (18.0f, (float) kH - 24.0f, (float) kW - 36.0f, 16.0f), P.dim.withAlpha (0.8f));

            // the mark, eyebrow and title
            const juce::Rectangle<float> markR (18.0f, 12.0f, 36.0f, 36.0f);
            g.setColour (P.accent.withAlpha (0.14f));
            g.fillEllipse (markR.reduced (1.0f));
            g.setColour (P.accent);
            g.drawEllipse (markR.reduced (1.0f), 1.3f);
            tickRing (g, markR.getCentre(), 15.5f, 24, 2.2f, P.accent.withAlpha (0.55f), 0.0f, 6, 0.9f);
            if (spec.mark) spec.mark (g, markR.reduced (9.0f), P.accent2);
            g.setColour (P.dim);
            g.setFont (cinzel (9.5f).withExtraKerningFactor (0.3f));
            g.drawFittedText ("AUDIO SUMMONER  .  RITE 2.0", juce::Rectangle<int> (64, 12, chip.getX() - 64 - 10, 12), juce::Justification::centredLeft, 1, 0.8f);
            brand::mark (brand::logo, markR.expanded (2.0f));
            brand::mark (brand::name, { 64.0f, 10.0f, 112.0f, 14.0f });
            {
                const auto vr = juce::Rectangle<float> ((float) kW - 18.0f - 64.0f, 1.0f, 64.0f, 11.0f);
                g.setFont (cinzel (8.5f));
                g.drawText (brand::versionLabel(), vr, juce::Justification::centredRight, false);
                brand::mark (brand::versionTag, vr);
            }
            g.setColour (P.ink);
            {
                const auto ttl = spec.title.toUpperCase();
                const float room = (float) juce::jmax (120, chip.getX() - 64 - 10);
                float fs = 22.0f;
                auto f = cinzel (fs).withExtraKerningFactor (0.12f);
                while (fs > 13.0f && f.getStringWidthFloat (ttl) > room) { fs -= 0.5f; f = cinzel (fs).withExtraKerningFactor (0.12f); }
                g.setFont (f);
                g.drawText (ttl, 64, 24, (int) room, 26, juce::Justification::centredLeft, false);
            }
            // the screen's frame (the stage draws inside it)
            {
                const auto sr = screenRect.toFloat();
                g.setColour (juce::Colours::black.withAlpha (0.35f));
                g.fillRoundedRectangle (sr.expanded (3.0f).translated (0.0f, 2.0f), 11.0f);
                g.setColour (well());
                g.fillRoundedRectangle (sr, 10.0f);
                g.setColour (P.line);
                g.drawRoundedRectangle (sr.expanded (0.5f), 10.0f, 1.2f);
            }
            // a hairline between the knobs and the foot
            g.setColour (P.line.withAlpha (0.6f));
            g.fillRect (18, 514, kW - 36, 1);

            juce::String st;
            status (st);
            g.setColour (P.dim);
            g.setFont (mono (10.0f));
            g.drawFittedText (st.toUpperCase(), juce::Rectangle<int> (18, kH - 69, kW - 36, 14), juce::Justification::centredLeft, 1, 0.75f);
            g.setColour (P.line);
            g.fillRect (18, kH - 46, kW - 36, 1);
            juce::String left, right;
            footer (left, right);
            g.setColour (P.dim);
            g.setFont (cinzel (10.0f).withExtraKerningFactor (0.12f));
            g.drawText (left.toUpperCase(), 18, kH - 42, 320, 16, juce::Justification::centredLeft, false);
            g.drawText (right.toUpperCase(), kW - 18 - 200, kH - 42, 200, 16, juce::Justification::centredRight, false);
        }

    protected:
        virtual void tick() {}
        virtual void status (juce::String&) {}
        virtual void footer (juce::String& left, juce::String& right)
        {
            const int idx = proc.getPresetIndex();
            left = "Preset: " + (juce::isPositiveAndBelow (idx, proc.numPresets()) ? proc.presetName (idx) : juce::String ("Custom"));
            right = {};
        }
        void repaintControls()
        {
            for (auto& c : cells) c->repaint();
            for (auto& k : knobs) k->repaint();
            for (auto& pl : pills) pl->repaint();
            if (seg != nullptr) seg->repaint();
            for (auto& f : faders) if (f != nullptr) f->repaint();
        }
        SkProcessorBase& proc;
        std::vector<std::unique_ptr<Cell>> cells;
        std::vector<std::unique_ptr<Knob>> knobs;
        std::vector<std::unique_ptr<Pill>> pills;
        std::unique_ptr<Segments> seg;
        std::array<std::unique_ptr<Fader>, 2> faders;

    private:
        Fader& foot (int side, int param, const juce::String& label)
        {
            faders[(size_t) side] = std::make_unique<Fader> (proc);
            auto& f = *faders[(size_t) side];
            f.bind (param, label);
            addAndMakeVisible (f);
            f.setBounds (side == 0 ? 18 : kW - 18 - 206, 530, 206, 44);
            return f;
        }
        void layoutRow()
        {
            const int y = 482, h = 30, x0 = 18, x1 = kW - 18;
            const int np = (int) pills.size(), pw = np >= 2 ? 116 : 140;
            int x = x1;
            for (int i = np - 1; i >= 0; --i) { x -= pw; pills[(size_t) i]->setBounds (x, y, pw, h); x -= 8; }
            if (seg != nullptr) seg->setBounds (x0, y, juce::jmax (120, x - x0), h);
        }
        void timerCallback() override
        {
            tick();
            if (stage != nullptr && stage->isVisible()) stage->repaint();
            if (++slow >= 3)
            {
                slow = 0;
                repaintControls();
                repaint (0, kH - 74, kW, 74);
                chip.repaint();
            }
        }

        // The settings drawer: a card of rows over the screen and the controls (pages flip with MORE / BACK).
        struct Drawer : public juce::Component
        {
            Drawer()
            {
                addAndMakeVisible (close);
                addChildComponent (more);
                more.onClick = [this] { page = (page + 1) % (int) pages.size(); resized(); repaint(); };
            }
            void add (juce::Component& c) { addChildComponent (c); pages.back().push_back (&c); resized(); }
            void addButton (juce::Component& c) { addAndMakeVisible (c); btns.push_back (&c); resized(); }
            void newPage (const juce::String& title) { if (! pages.back().empty()) { pages.emplace_back(); titles.push_back (title); } else titles.back() = title; resized(); }
            void paint (juce::Graphics& g) override
            {
                const auto& P = pal();
                g.setColour (P.bg);
                g.fillRoundedRectangle (getLocalBounds().toFloat(), 10.0f);
                g.setColour (P.line);
                g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 10.0f, 1.0f);
                g.setColour (P.accent);
                g.setFont (cinzel (13.0f).withExtraKerningFactor (0.3f));
                const auto t = titles[(size_t) page].isNotEmpty() ? titles[(size_t) page] : juce::String (page == 0 ? "SETTINGS" : "MORE SETTINGS");
                g.drawText (t.toUpperCase(), 20, 14, 300, 18, juce::Justification::centredLeft, false);
                if (pages.size() > 1)
                {
                    g.setColour (P.dim);
                    g.setFont (mono (10.0f));
                    g.drawText (juce::String (page + 1) + " / " + juce::String ((int) pages.size()), getWidth() - 40 - 8 - 84 - 60, 14, 52, 18, juce::Justification::centredRight, false);
                }
                g.setColour (P.accent.withAlpha (0.35f));
                g.fillRect (16.0f, 42.0f, (float) getWidth() - 32.0f, 1.0f);
            }
            void resized() override
            {
                close.setBounds (getWidth() - 40, 12, 26, 26);
                more.setVisible (pages.size() > 1);
                more.setButtonText (page + 1 < (int) pages.size() ? "MORE" : "BACK");
                more.setBounds (getWidth() - 40 - 8 - 84, 12, 84, 26);
                const int n = (int) pages[(size_t) page].size();
                const int bspace = (page == 0 && ! btns.empty()) ? 50 : 0;
                const int pitch = juce::jlimit (20, 30, (getHeight() - 56 - 12 - bspace) / juce::jmax (1, n)), rh = pitch >= 28 ? 24 : (pitch >= 22 ? 22 : 18);
                int y = 54;
                for (int pi = 0; pi < (int) pages.size(); ++pi)
                    for (auto* c : pages[(size_t) pi])
                    {
                        c->setVisible (pi == page);
                        if (pi == page) { c->setBounds (26, y, getWidth() - 52, rh); y += pitch; }
                    }
                const int nb = juce::jmax (1, (int) btns.size()), bw = juce::jmin (160, (getWidth() - 40 - 8 * (nb - 1)) / nb);
                const int by = juce::jmin (y + 10, getHeight() - 34 - 12);
                int x = 20;
                for (auto* b : btns) { b->setVisible (page == 0); b->setBounds (x, by, bw, 34); x += bw + 8; }
            }
            sk::rite::Glyph close { sk::rite::Glyph::close };
            sk::rite::RiteButton more { "MORE" };
            std::vector<std::vector<juce::Component*>> pages { {} };
            std::vector<juce::String> titles { juce::String() };
            std::vector<juce::Component*> btns;
            int page = 0;
        };

        struct About : public juce::Component
        {
            void paint (juce::Graphics& g) override
            {
                const auto& P = pal();
                g.setColour (P.bg);
                g.fillRoundedRectangle (getLocalBounds().toFloat(), 10.0f);
                g.setColour (P.line);
                g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 10.0f, 1.0f);
                g.setColour (P.accent);
                g.setFont (cinzel (13.0f).withExtraKerningFactor (0.3f));
                g.drawText ("ABOUT THIS RITE", 20, 14, 300, 18, juce::Justification::centredLeft, false);
                g.setColour (P.ink);
                const auto area = getLocalBounds().reduced (20).withTrimmedTop (30);
                float size = 14.5f * sk::kTextScale;
                for (; size > 9.0f; size -= 0.5f)
                {
                    juce::GlyphArrangement ga;
                    ga.addFittedText (juce::Font (juce::FontOptions (size)), text, (float) area.getX(), (float) area.getY(), (float) area.getWidth(), 10000.0f, juce::Justification::topLeft, 200, 1.0f);
                    if (ga.getBoundingBox (0, -1, true).getBottom() <= (float) area.getBottom()) break;
                }
                g.setFont (juce::Font (juce::FontOptions (size)));
                g.drawFittedText (text, area, juce::Justification::topLeft, 200, 1.0f);
            }
            void mouseDown (const juce::MouseEvent&) override { setVisible (false); }
            juce::String text;
        };

        Spec spec;
        sk::rite::LookAndFeel lnf;
        sk::rite::Chip chip;
        brand::Hook brandHook { *this };
        sk::rite::Glyph gear { sk::rite::Glyph::gear }, help { sk::rite::Glyph::help };
        juce::TextButton licenseButton { "ENTER KEY" };
        struct SoftTip : sk::help::StyledTipWindow { using sk::help::StyledTipWindow::StyledTipWindow; };
        SoftTip tips;
        juce::Component* stage = nullptr;
        std::vector<std::unique_ptr<sk::rite::Row>> rows;
        std::vector<std::unique_ptr<sk::rite::RiteButton>> dButtons;
        Drawer drawer;
        About about;
        int slow = 0;
    };

    template <class E, class P>
    juce::AudioProcessorEditor* makeEditor (P& p) { return new sk::rite::Window (p, std::make_unique<E> (p)); }
}
