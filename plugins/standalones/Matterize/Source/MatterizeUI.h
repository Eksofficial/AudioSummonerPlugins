#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>
#include <cstring>
#include <cmath>
#include "MatterizeParams.h"
#include "SkText.h"
#include "Grimoire.h"
#include "SkMotion.h"
#include "SummonerKit/SkTactile.h"
#include "SummonerKit/SkSigil.h"

// Palette. Classic: soft light panel on the left (white knobs, pale-blue arcs)
// and a graphite-to-navy panel on the right. Grimoire: the Audio Summoner
// soot / bone / ember look. Switched at run time by mzui::applyStyle().
namespace mzui
{
    inline juce::Colour frame, lightTop, lightBot, lightText, lightDim, lightTrack, lightAccent;
    inline juce::Colour navyTop, navyMid, navyBot, border, text, dim, ice, blue, teal, violet, amber;
    inline juce::Colour menuBg, menuHi, darkTrack, gripFill;

    inline void applyStyle()
    {
        if (grimoire::on())
        {
            namespace gc = grimoire::col;
            frame = gc::bg; lightTop = gc::bg2; lightBot = juce::Colour (0xff150e10); lightText = gc::fg;
            lightDim = gc::muted; lightTrack = gc::lineSoft; lightAccent = gc::ember;
            navyTop = juce::Colour (0xff221614); navyMid = gc::bg2; navyBot = gc::bg; border = gc::line;
            text = gc::fg; dim = gc::muted; ice = gc::emberHi; blue = gc::ember; teal = gc::bone;
            violet = juce::Colour (0xffc0503f); amber = juce::Colour (0xffe3a15a);
            menuBg = gc::bg2; menuHi = juce::Colour (0xff3a2219); darkTrack = gc::lineSoft; gripFill = gc::bg;
        }
        else
        {
            frame = juce::Colour (0xff141518); lightTop = juce::Colour (0xffeceef2); lightBot = juce::Colour (0xffdde0e6);
            lightText = juce::Colour (0xff2b2f37); lightDim = juce::Colour (0xff7a808b); lightTrack = juce::Colour (0xffc9ced7);
            lightAccent = juce::Colour (0xff5b9be0);
            navyTop = juce::Colour (0xff1f2a3d); navyMid = juce::Colour (0xff181c25); navyBot = juce::Colour (0xff131519);
            border = juce::Colour (0xff2c3341); text = juce::Colour (0xffd8dbe2); dim = juce::Colour (0xff8a909c);
            ice = juce::Colour (0xff86b9ee); blue = juce::Colour (0xff6f9bd1); teal = juce::Colour (0xff5fb3a1);
            violet = juce::Colour (0xff9a88d0); amber = juce::Colour (0xffd29a4a);
            menuBg = juce::Colour (0xff1f2229); menuHi = juce::Colour (0xff33425c); darkTrack = juce::Colour (0xff2e323c);
            gripFill = juce::Colour (0xff1b1f27);
            for (auto* c : { &frame, &lightTop, &lightBot, &lightText, &lightDim, &lightTrack, &navyTop, &navyMid, &navyBot, &border, &text, &dim, &menuBg, &menuHi, &darkTrack, &gripFill })
                *c = grimoire::warm (*c);   // Dark: the cool greys a little warmer, nearer the Grimoire
        }
    }

    inline juce::Font sans (float height, bool bold = false)
    {
        if (grimoire::on())
            return grimoire::body (height + 2.0f, bold);
        const juce::FontOptions opts (height * sk::kTextScale);
        const juce::Font f (opts);
        return bold ? f.boldened() : f;
    }

    // Labels: bold sans in Classic, engraved small caps in Grimoire
    inline juce::Font caps (float height)
    {
        if (grimoire::on())
            return grimoire::display (height + 3.5f);
        return sans (height, true);
    }

    inline juce::String formatValue (int idx, double v)
    {
        const auto& p = mz::kParams[idx];

        if (idx == mz::pTame && v >= 19500.0)
            return "OFF";

        if (std::strcmp (p.unit, "Hz") == 0 && v >= 1000.0)
            return juce::String (v / 1000.0, 1) + " kHz";

        juce::String s (v, p.decimals);
        if ((idx == mz::pLowLvl || idx == mz::pMidLvl || idx == mz::pHighLvl) && v > 0.04)
            s = "+" + s;

        return s + (p.unit[0] == '%' ? juce::String (" %") : juce::String (" ") + p.unit);
    }
}

//==============================================================================
class MzLookAndFeel : public juce::LookAndFeel_V4
{
public:
    MzLookAndFeel() { refresh(); }

    void refresh()
    {
        setColour (juce::PopupMenu::backgroundColourId, mzui::menuBg);
        setColour (juce::PopupMenu::textColourId, mzui::text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, mzui::menuHi);
        setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    }

    juce::Font getPopupMenuFont() override { return mzui::sans (13.0f); }
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override   // the Wet Only button: JUCE's default size times sk::kTextScale
    { return juce::Font (juce::FontOptions (juce::jmin (16.0f, (float) buttonHeight * 0.6f) * sk::kTextScale)); }
};

//==============================================================================
// Rotary knob. Dark look for the right panel, light look for the left.
class MzKnob : public juce::Slider
{
public:
    enum class Look { dark, light };

    MzKnob (const juce::String& labelText, int paramIndex, const juce::Colour& accentColour,
            Look lookToUse, float diameter)
        : label (labelText), idx (paramIndex), accentRef (&accentColour), look (lookToUse), dia (diameter)
    {
        setSliderStyle (juce::Slider::RotaryVerticalDrag);
        setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        setRotaryParameters (startA, endA, true);
        setMouseDragSensitivity (180);
        setDoubleClickReturnValue (true, mz::kParams[paramIndex].def);
    }

    // Dims the knob and shows why it has no effect right now.
    void setInactive (bool shouldBeInactive, const juce::String& why = {})
    {
        if (shouldBeInactive != inactive || why != inactiveNote)
        {
            inactive = shouldBeInactive;
            inactiveNote = why;
            setAlpha (inactive ? grimoire::dimmed (0.42f) : 1.0f);
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        const juce::Colour accent = *accentRef;
        const bool light = look == Look::light;
        const auto mo = sk::motion::animate (*this, (float) valueToProportionOfLength (getValue()), 0.002f);   // glides, glows, rings

        // a dial at its maximum gives off a few small runes (SkTactile.h); drawn last, over whichever knob this is
        auto& tac = sk::tactile::of (*this);
        {
            const double steps = (getMaximum() - getMinimum()) / juce::jmax (1.0e-9, getInterval());
            tac.maxed (grimoire::on() && ! inactive && steps > 12.0 && valueToProportionOfLength (getValue()) >= 0.995);
        }
        struct RuneOverlay
        {
            juce::Graphics& g; sk::tactile::State& st; juce::Point<float> c; float r; juce::Colour col;
            ~RuneOverlay() { sk::tactile::drawRunes (g, st, c, r, startA, endA, 8.0f, col, mzui::text); }
        } runeOverlay { g, tac, { (float) getWidth() * 0.5f, 18.0f + dia * 0.5f + 5.0f }, dia * 0.5f + 5.0f, accent };

        if (grimoire::on())
        {
            const float w  = (float) getWidth();
            const float R  = dia * 0.5f + 5.0f;
            const float cy = 18.0f + R;
            g.setColour (mzui::dim);
            g.setFont (mzui::caps (10.0f));
            g.drawText (label, juce::Rectangle<float> (0.0f, 0.0f, w, 14.0f), juce::Justification::centred, false);
            sk::motion::drawHalo (g, { w * 0.5f, cy }, R - 2.0f, accent, mo.hot, mo.flash);
            grimoire::sigilKnob (g, { w * 0.5f, cy }, R - (light ? 6.0f : 3.0f),
                                 mo.v, isMouseOverOrDragging(), light, accent);
            g.setColour (mzui::text);
            g.setFont (light ? grimoire::display (17.0f) : mzui::sans (11.0f, true));
            g.drawText (inactive && inactiveNote.isNotEmpty() ? inactiveNote : mzui::formatValue (idx, getValue()),
                        juce::Rectangle<float> (0.0f, cy + R + 1.0f, w, 18.0f), juce::Justification::centred, false);
            return;
        }
        const float w  = (float) getWidth();
        const float cx = w * 0.5f;
        const float R  = dia * 0.5f + 5.0f;
        const float cy = 18.0f + R;
        const float capR = dia * 0.5f - 3.0f;

        g.setColour (light ? mzui::lightDim : mzui::dim);
        g.setFont (mzui::sans (10.0f, true));
        g.drawText (label, juce::Rectangle<float> (0.0f, 0.0f, w, 14.0f),
                    juce::Justification::centred, false);

        const float pos      = mo.v;
        const float endAngle = startA + pos * (endA - startA);
        const bool hot       = isMouseOverOrDragging();
        sk::motion::drawHalo (g, { cx, cy }, R + 2.0f, accent, mo.hot, mo.flash);
        const float stroke   = light ? 4.0f : 3.5f;

        juce::Path track;
        track.addCentredArc (cx, cy, R, R, 0.0f, startA, endA, true);
        g.setColour (light ? mzui::lightTrack : mzui::darkTrack);
        g.strokePath (track, juce::PathStrokeType (stroke, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));

        if (pos > 0.001f)
        {
            juce::Path val;
            val.addCentredArc (cx, cy, R, R, 0.0f, startA, endAngle, true);
            g.setColour (hot ? accent.brighter (0.2f) : accent);
            g.strokePath (val, juce::PathStrokeType (stroke, juce::PathStrokeType::curved,
                                                     juce::PathStrokeType::rounded));
        }

        const juce::Point<float> c (cx, cy);
        const auto capRect = juce::Rectangle<float> (capR * 2.0f, capR * 2.0f).withCentre (c);

        if (light)
        {
            juce::Path cap;
            cap.addEllipse (capRect);
            juce::DropShadow (juce::Colour (0x55303a4c), 9, { 0, 4 }).drawForPath (g, cap);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffdfdfe), cx, capRect.getY(),
                                                     juce::Colour (0xffe4e7ec), cx, capRect.getBottom(), false));
            g.fillEllipse (capRect);
            g.setColour (juce::Colour (0xfff7f8fa));
            g.drawEllipse (capRect.reduced (0.5f), 1.0f);

            g.setColour (juce::Colour (0xff3a3f4a));
            g.drawLine (cx + capR * 0.52f * std::sin (endAngle), cy - capR * 0.52f * std::cos (endAngle),
                        cx + capR * 0.78f * std::sin (endAngle), cy - capR * 0.78f * std::cos (endAngle), 2.4f);
        }
        else
        {
            g.setColour (juce::Colour (0xff23262d));
            g.fillEllipse (capRect.expanded (2.0f));
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff383c46), cx, capRect.getY(),
                                                     juce::Colour (0xff25282f), cx, capRect.getBottom(), false));
            g.fillEllipse (capRect);
            g.setColour (juce::Colour (0xff434853));
            g.drawEllipse (capRect.reduced (0.5f), 1.0f);

            g.setColour (hot ? juce::Colours::white : mzui::text);
            g.drawLine (cx + capR * 0.38f * std::sin (endAngle), cy - capR * 0.38f * std::cos (endAngle),
                        cx + capR * 0.80f * std::sin (endAngle), cy - capR * 0.80f * std::cos (endAngle), 2.0f);
        }

        g.setColour (light ? mzui::lightText : mzui::text);
        g.setFont (mzui::sans (light ? 12.0f : 11.0f, true));
        g.drawText (inactive && inactiveNote.isNotEmpty() ? inactiveNote : mzui::formatValue (idx, getValue()),
                    juce::Rectangle<float> (0.0f, cy + R + 1.0f, w, 16.0f),
                    juce::Justification::centred, false);
    }

private:
    static constexpr float startA = juce::MathConstants<float>::pi * 1.2f;
    static constexpr float endA   = juce::MathConstants<float>::pi * 2.8f;

    juce::String label;
    int idx;
    const juce::Colour* accentRef;
    Look look;
    float dia;
    bool inactive = false;
    juce::String inactiveNote;
};

//==============================================================================
// Thin horizontal slider with a round white thumb (used for Ceiling).
class MzHSlider : public juce::Slider
{
public:
    MzHSlider (const juce::String& labelText, int paramIndex)
        : label (labelText), idx (paramIndex)
    {
        setSliderStyle (juce::Slider::LinearHorizontal);
        setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        setDoubleClickReturnValue (true, mz::kParams[paramIndex].def);
    }

    void paint (juce::Graphics& g) override
    {
        const float w = (float) getWidth();

        g.setColour (mzui::lightDim);
        g.setFont (mzui::caps (10.0f));
        g.drawText (label, juce::Rectangle<float> (0.0f, 0.0f, w * 0.5f, 14.0f),
                    juce::Justification::centredLeft, false);

        g.setColour (mzui::lightText);
        g.setFont (mzui::sans (11.0f, true));
        g.drawText (mzui::formatValue (idx, getValue()),
                    juce::Rectangle<float> (w * 0.5f, 0.0f, w * 0.5f, 14.0f),
                    juce::Justification::centredRight, false);

        const float x0 = (float) getPositionOfValue (getMinimum());
        const float x1 = (float) getPositionOfValue (getMaximum());
        const auto mo = sk::motion::animate (*this, (float) getPositionOfValue (getValue()), 0.3f);
        const float x  = mo.v;
        const float y  = 30.0f;
        sk::motion::drawHalo (g, { x, y }, 9.0f, mzui::lightAccent, mo.hot, mo.flash);
        // ten detents: the one the thumb crosses flashes and the thumb gives a small bump (SkTactile.h)
        auto& tac = sk::tactile::of (*this);
        tac.detents ((float) valueToProportionOfLength (getValue()), isMouseButtonDown());
        sk::tactile::drawDetents (g, tac, x0, x1, y, mzui::lightDim, mzui::lightAccent);
        const float lift = tac.bump * 2.2f;

        if (grimoire::on())
        {
            g.setColour (mzui::lightTrack);
            g.fillRect (x0, y - 0.5f, x1 - x0, 1.0f);
            g.setColour (grimoire::col::ember);
            g.fillRect (x0, y - 1.0f, x - x0, 2.0f);
            juce::Path d;
            d.addQuadrilateral (x, y - lift - 8.0f, x + 6.0f, y - lift, x, y - lift + 8.0f, x - 6.0f, y - lift);
            g.setColour (isMouseOverOrDragging() ? grimoire::col::emberHi : grimoire::col::ember);
            g.fillPath (d);
            return;
        }

        g.setColour (mzui::lightTrack);
        g.fillRoundedRectangle (x0, y - 1.5f, x1 - x0, 3.0f, 1.5f);
        g.setColour (mzui::lightAccent);
        g.fillRoundedRectangle (x0, y - 1.5f, x - x0, 3.0f, 1.5f);

        const auto thumb = juce::Rectangle<float> (16.0f, 16.0f).withCentre ({ x, y - lift });
        juce::Path tp;
        tp.addEllipse (thumb);
        juce::DropShadow (juce::Colour (0x55303a4c), 6, { 0, 2 }).drawForPath (g, tp);
        g.setColour (juce::Colour (0xfffbfbfc));
        g.fillEllipse (thumb);
        g.setColour (juce::Colour (0xffc7ccd5));
        g.drawEllipse (thumb.reduced (0.5f), 1.0f);
    }

private:
    juce::String label;
    int idx;
};

//==============================================================================
// Power-style bypass toggle.
class MzPowerButton : public juce::Button
{
public:
    MzPowerButton() : juce::Button ("Bypass")
    {
        setClickingTogglesState (true);
    }

    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const bool bypassed = getToggleState();
        if (grimoire::on())
        {
            grimoire::button (g, getLocalBounds().toFloat().withWidth (110.0f), bypassed ? "Bypassed" : "Bypass", bypassed, over, 14.0f);
            return;
        }
        const auto col = bypassed ? mzui::amber : (over ? mzui::ice.brighter (0.2f) : mzui::ice);
        const auto b = getLocalBounds().toFloat();
        const auto icon = juce::Rectangle<float> (18.0f, 18.0f).withCentre ({ b.getX() + 14.0f, b.getCentreY() });

        juce::Path arc;
        arc.addCentredArc (icon.getCentreX(), icon.getCentreY(), 8.0f, 8.0f, 0.0f,
                           juce::MathConstants<float>::pi * 0.28f,
                           juce::MathConstants<float>::pi * 1.72f, true);
        g.setColour (col);
        g.strokePath (arc, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.drawLine (icon.getCentreX(), icon.getCentreY() - 10.0f, icon.getCentreX(), icon.getCentreY() - 1.0f, 2.0f);

        g.setFont (mzui::sans (12.0f, true));
        g.drawText (bypassed ? "Bypassed" : "Bypass",
                    juce::Rectangle<float> (b.getX() + 30.0f, b.getY(), b.getWidth() - 30.0f, b.getHeight()),
                    juce::Justification::centredLeft, false);
    }
};

//==============================================================================
// WET ONLY, MATCH and ENTER KEY: drawn like BYPASS (the Grimoire button) instead of a plain JUCE TextButton.
class MzTextButton : public juce::Button
{
public:
    explicit MzTextButton (const juce::String& text) : juce::Button (text) {}

    void paintButton (juce::Graphics& g, bool over, bool) override
    {
        const auto b = getLocalBounds().toFloat();
        if (grimoire::on())
        {
            grimoire::button (g, b, getButtonText(), getToggleState(), over, 13.0f);
            return;
        }
        const bool on = getToggleState();
        g.setColour (on ? mzui::amber : (over ? mzui::navyMid.brighter (0.1f) : mzui::navyMid));
        g.fillRoundedRectangle (b.reduced (0.5f), 4.0f);
        g.setColour (on ? mzui::amber : mzui::ice.withAlpha (0.55f));
        g.drawRoundedRectangle (b.reduced (0.5f), 4.0f, 1.0f);
        g.setColour (on ? juce::Colours::black : mzui::text);
        g.setFont (mzui::sans (12.0f, true));
        g.drawText (getButtonText(), b, juce::Justification::centred, false);
    }
};

//==============================================================================
// A preset's sigil: its name drawn as a small pattern on a ring (a hub, spokes and chords, from
// SkSigil.h), the same every time. The ring's top gap holds a hollow start node.
inline juce::Colour sigilColour() { return grimoire::on() ? grimoire::col::ember : mzui::ice; }

inline void drawSigil (juce::Graphics& g, const juce::String& name, juce::Rectangle<float> r, juce::Colour c, float lineW)
{
    const auto s = sk::sigil::fromName (name.toRawUTF8());
    const float size = juce::jmin (r.getWidth(), r.getHeight());
    const float R = size * 0.40f, cx = r.getCentreX(), cy = r.getCentreY() + size * 0.04f;
    auto P = [&] (int i) { float x, y; sk::sigil::nodeAt (i, x, y); return juce::Point<float> (cx + x * R, cy + y * R); };
    const juce::Point<float> start (cx, cy - R);

    g.setColour (c.withAlpha (0.9f));
    g.drawLine (juce::Line<float> (start, P (s.hub)), lineW);
    for (int i = 0; i < s.spokeCount; ++i) g.drawLine (juce::Line<float> (P (s.hub), P (s.spokes[(size_t) i])), lineW);
    for (int i = 0; i < s.chordCount; ++i) g.drawLine (juce::Line<float> (P (s.chords[(size_t) i][0]), P (s.chords[(size_t) i][1])), lineW);
    for (int i = 0; i < sk::sigil::kNodes; ++i)
    {
        const bool used = (s.used & (1u << i)) != 0;
        const float nr = size * (used ? 0.065f : 0.04f);
        g.setColour (c.withAlpha (used ? 1.0f : 0.35f));
        g.fillEllipse (P (i).x - nr, P (i).y - nr, 2.0f * nr, 2.0f * nr);
    }
    g.setColour (c);
    const float sr = size * 0.08f;
    g.drawEllipse (start.x - sr, start.y - sr, 2.0f * sr, 2.0f * sr, lineW);
}

// the same, as a menu icon
inline std::unique_ptr<juce::Drawable> sigilIcon (const juce::String& name)
{
    const int px = 48;   // drawn large, the menu shows it at the row's height
    juce::Image img (juce::Image::ARGB, px, px, true);
    {
        juce::Graphics ig (img);
        drawSigil (ig, name, { 0.0f, 0.0f, (float) px, (float) px }, sigilColour(), 1.8f);
    }
    auto d = std::make_unique<juce::DrawableImage>();
    d->setImage (img);
    return d;
}

//==============================================================================
// Outlined preset selector: name and drop-down on the left, prev / next on the right.
class MzPresetBar : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::function<void (int)> onSelect;
    std::function<void (juce::PopupMenu&)> addExtraItems;   // user presets etc.
    std::function<void (int)> onExtra;                       // results >= 1000
    juce::String overrideName;                               // shown instead (a user preset)

    void setState (int newIndex, bool isEdited)
    {
        if (newIndex != index || isEdited != edited)
        {
            index = newIndex;
            edited = isEdited;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f);
        const float arrowsW = 64.0f;

        const float rad = grimoire::on() ? 2.0f : 7.0f;
        g.setColour (grimoire::on() ? grimoire::col::bg2 : juce::Colour (0x22000000));
        g.fillRoundedRectangle (b, rad);
        g.setColour (grimoire::on() ? grimoire::col::ember : mzui::ice.withAlpha (0.85f));
        g.drawRoundedRectangle (b, rad, grimoire::on() ? 1.0f : 1.2f);
        if (grimoire::on()) g.setColour (grimoire::col::line);
        g.drawLine (b.getRight() - arrowsW, b.getY(), b.getRight() - arrowsW, b.getBottom(), 1.2f);
        g.drawLine (b.getRight() - arrowsW * 0.5f, b.getY() + 7.0f, b.getRight() - arrowsW * 0.5f, b.getBottom() - 7.0f, 1.0f);

        juce::String name = overrideName.isNotEmpty() ? overrideName
                          : (juce::isPositiveAndBelow (index, mz::kNumPresets) ? juce::String (mz::kPresets[index].name) : "Custom");
        // the sigil sits in the bar's left end, so the name starts a little further in
        const float iconW = b.getHeight() - 4.0f;
        drawSigil (g, name, { b.getX() + 6.0f, b.getY() + 2.0f, iconW, iconW }, sigilColour(), 1.0f);
        if (edited && overrideName.isEmpty())
            name << " *";

        g.setColour (mzui::text);
        g.setFont (grimoire::on() ? grimoire::display (16.0f) : mzui::sans (13.0f, true));
        g.drawText (name, juce::Rectangle<float> (b.getX() + 14.0f + iconW, b.getY(), b.getWidth() - arrowsW - 44.0f - iconW, b.getHeight()),
                    juce::Justification::centredLeft, true);

        g.setColour (mzui::ice);
        juce::Path tri;
        const float tx = b.getRight() - arrowsW - 18.0f, ty = b.getCentreY();
        tri.addTriangle (tx - 5.0f, ty - 3.0f, tx + 5.0f, ty - 3.0f, tx, ty + 4.0f);
        g.fillPath (tri);

        juce::Path left, right;
        const float lx = b.getRight() - arrowsW * 0.75f, rx = b.getRight() - arrowsW * 0.25f, cy = b.getCentreY();
        left.addTriangle (lx + 4.0f, cy - 5.0f, lx + 4.0f, cy + 5.0f, lx - 4.0f, cy);
        right.addTriangle (rx - 4.0f, cy - 5.0f, rx - 4.0f, cy + 5.0f, rx + 4.0f, cy);
        g.fillPath (left);
        g.fillPath (right);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const float arrowsW = 64.0f;
        const float x = (float) e.x;
        const float w = (float) getWidth();

        if (x > w - arrowsW)
        {
            const int step = (x < w - arrowsW * 0.5f) ? -1 : 1;
            const int next = (index + step + mz::kNumPresets) % mz::kNumPresets;
            { if (grimoire::on()) sk::motion::presetLoaded(); if (onSelect) onSelect (next); }
            return;
        }

        juce::PopupMenu menu;
        menu.addSectionHeader ("FACTORY PRESETS");
        for (int i = 0; i < mz::kNumPresets; ++i)
        {
            juce::PopupMenu::Item item (mz::kPresets[i].name);
            item.setID (i + 1).setTicked (i == index && overrideName.isEmpty()).setImage (sigilIcon (mz::kPresets[i].name));
            menu.addItem (std::move (item));
        }
        if (addExtraItems) addExtraItems (menu);

        menu.setLookAndFeel (&getLookAndFeel());   // the menu takes the window's look (a menu has none of its own)
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()),
                            [safe = juce::Component::SafePointer<MzPresetBar> (this)] (int result)
                            {
                                if (safe == nullptr || result <= 0) return;
                                if (result >= 1000) { if (safe->onExtra) safe->onExtra (result); return; }
                                { if (grimoire::on()) sk::motion::presetLoaded(); if (safe->onSelect) safe->onSelect (result - 1); }
                            });
    }

private:
    int index = 0;
    bool edited = false;
};
