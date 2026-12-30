#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <cmath>
#include "SummonerKit/SkSigilUI.h"
#include "SummonerKit/SkTactile.h"
#include "SummonerKit/SkAnim.h"
#include "SummonerKit/SkLicenseUI.h"
#include <functional>
#include "Grimoire.h"
#include "SkMotion.h"
#include "SkText.h"

// Palette: graphite "Classic" or the Audio Summoner "Grimoire" style.
// These are switched at run time by fab::applyStyle().
namespace fab
{
    inline juce::Colour bg, bar, strip, border, text, dim, blue, teal, violet, amber, solo;
    inline juce::Colour track, capOuter, capInner, capEdge, pillOff;
    inline juce::Colour displayTop, displayBot, faint, spoke, body, outline, dimBody, dimText;
    inline juce::Colour listenerFill, listenerLine, barBg;

    inline void refreshLnf();
    inline void applyStyle()
    {
        if (grimoire::on())
        {
            namespace gc = grimoire::col;
            bg = gc::bg; bar = gc::bg2; strip = gc::bg2; border = gc::line; text = gc::fg; dim = gc::muted;
            blue = gc::emberHi; teal = gc::bone; violet = juce::Colour (0xffc0503f); amber = gc::ember;
            solo = juce::Colour (0xfff2d39a);
            track = gc::lineSoft; capOuter = gc::bg2; capInner = gc::bg2; capEdge = gc::line; pillOff = gc::bg;
            displayTop = gc::bg2; displayBot = gc::bg; faint = gc::line; spoke = gc::lineSoft;
            body = juce::Colour (0xff1f1719); outline = juce::Colour (0xff4a3832);
            dimBody = juce::Colour (0xff160f11); dimText = juce::Colour (0xff5a4b40);
            listenerFill = juce::Colour (0xff2b1d1a); listenerLine = juce::Colour (0xff6b5547); barBg = juce::Colour (0xff241a1a);
           #if defined (GRIMOIRE_LIGHT) && defined (SK_GRIMOIRE_R2)
            barBg = gc::lineSoft.withAlpha (0.75f);   // an empty meter is a pale track on paper, not a black block
           #endif
        }
        else
        {
            bg = juce::Colour (0xff18191c); bar = juce::Colour (0xff202226); strip = juce::Colour (0xff1f2124);
            border = juce::Colour (0xff30333a); text = juce::Colour (0xffd5d8de); dim = juce::Colour (0xff8b909b);
            blue = juce::Colour (0xff6f9bd1); teal = juce::Colour (0xff5fb3a1); violet = juce::Colour (0xff9a88d0);
            amber = juce::Colour (0xffd29a4a); solo = juce::Colour (0xffe0992b);
            track = fab::pillOff; capOuter = fab::capOuter; capInner = fab::capInner;
            capEdge = fab::capEdge; pillOff = fab::pillOff;
            displayTop = juce::Colour (0xff1d1e22); displayBot = juce::Colour (0xff131417); faint = juce::Colour (0xff2a2c32);
            spoke = juce::Colour (0xff25272d); body = juce::Colour (0xff26282e); outline = juce::Colour (0xff3a3d46);
            dimBody = juce::Colour (0xff1f2024); dimText = juce::Colour (0xff5a5e68);
            listenerFill = juce::Colour (0xff2b2d34); listenerLine = juce::Colour (0xff4a4e59); barBg = juce::Colour (0xff24262b);
            for (auto* c : { &bg, &bar, &strip, &border, &text, &dim, &track, &capOuter, &capInner, &capEdge, &pillOff, &displayTop, &displayBot, &faint,
                             &spoke, &body, &outline, &dimBody, &dimText, &listenerFill, &listenerLine, &barBg })
                *c = grimoire::warm (*c);   // Dark: the cool greys a little warmer, nearer the Grimoire
        }
        refreshLnf();
    }

    inline juce::Font sans (float height, bool bold = false)
    {
        if (grimoire::on())
            return grimoire::body (height + 2.0f, bold);
        const juce::FontOptions opts (height * sk::kTextScale);
        const juce::Font f (opts);
        return bold ? f.boldened() : f;
    }

    // Single-line text that squeezes horizontally (down to 80%) instead of being cut off in a fixed box.
    inline void fitText (juce::Graphics& g, const juce::String& t, juce::Rectangle<float> r, juce::Justification j, float minScale = 0.8f)
    {
        g.drawFittedText (t, r.toNearestInt(), j, 1, minScale);
    }

    // Small-caps labels: bold sans in Classic, engraved small caps in Grimoire
    inline juce::Font caps (float height)
    {
        if (grimoire::on())
            return grimoire::display (height + 4.0f);
        return sans (height, true);
    }

    // Look for the plain JUCE buttons and dialogs (MODE, ENTER KEY, the licence boxes): the window's palette and fonts.
    class Lnf : public juce::LookAndFeel_V4
    {
    public:
        void refresh()
        {
            const auto acc = grimoire::on() ? amber : blue;
            setColour (juce::AlertWindow::backgroundColourId, bar);
            setColour (juce::AlertWindow::textColourId, text);
            setColour (juce::AlertWindow::outlineColourId, acc);
            setColour (juce::TextEditor::backgroundColourId, bg);
            setColour (juce::TextEditor::textColourId, text);
            setColour (juce::TextEditor::outlineColourId, border);
            setColour (juce::TextEditor::focusedOutlineColourId, acc);
            setColour (juce::TextEditor::highlightColourId, acc.withAlpha (0.35f));
            setColour (juce::CaretComponent::caretColourId, acc);
            setColour (juce::Label::textColourId, text);
            setColour (juce::TextButton::buttonColourId, bar);
            setColour (juce::TextButton::textColourOffId, text);
            setColour (juce::TextButton::textColourOnId, text);
            setColour (juce::PopupMenu::backgroundColourId, bar);   // menus (presets, options) in the window's palette
            setColour (juce::PopupMenu::textColourId, text);
            setColour (juce::PopupMenu::headerTextColourId, acc);
            setColour (juce::PopupMenu::highlightedBackgroundColourId, acc.withAlpha (0.22f));
            setColour (juce::PopupMenu::highlightedTextColourId, text);
        }
        juce::Font getPopupMenuFont() override { return sans (12.5f); }
        juce::Font getAlertWindowTitleFont() override { return caps (13.0f); }
        juce::Font getAlertWindowMessageFont() override { return sans (11.5f); }
        juce::Font getAlertWindowFont() override { return sans (11.5f); }
        juce::Font getTextButtonFont (juce::TextButton&, int) override { return sans (10.0f, true); }
        juce::Font getLabelFont (juce::Label&) override { return sans (11.0f); }
        void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
        {
            const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
            const auto acc = grimoire::on() ? amber : blue;
            g.setColour (down ? acc.withAlpha (0.3f) : (over ? acc.withAlpha (0.14f) : juce::Colours::transparentBlack));
            grimoire::fillBox (g, r, 4.0f);
            g.setColour (acc);
            grimoire::drawBox (g, r, 4.0f, 1.0f);
        }
        void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool over, bool) override
        {
            const auto acc = grimoire::on() ? amber : blue;
            g.setColour (over ? text : acc.interpolatedWith (text, 0.3f));
            g.setFont (sans (10.0f, true));
            g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (3, 0), juce::Justification::centred, 1, 0.7f);
        }
    };
    inline Lnf& lnf() { static Lnf l; return l; }
    inline void refreshLnf() { lnf().refresh(); sk::lic::dialogLnf = &lnf(); }
}

//==============================================================================
// Rotary knob: thin track ring, colored value arc, dark cap with a pointer.
// Component size is expected to be about 104 x 120.
class FabKnob : public juce::Slider
{
public:
    FabKnob (const juce::String& labelText, const juce::String& suffixText,
             int decimalPlaces, const juce::Colour& accentColour)
        : label (labelText), suffix (suffixText), decimals (decimalPlaces), accentRef (&accentColour)
    {
        setSliderStyle (juce::Slider::RotaryVerticalDrag);
        setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        setRotaryParameters (startA, endA, true);
        setMouseDragSensitivity (180);
    }

    void paint (juce::Graphics& g) override
    {
        const juce::Colour accent = *accentRef;
        if (scale != 1.0f) g.addTransform (juce::AffineTransform::scale (scale));   // (compact strips)
        const float w  = (float) getWidth() / scale;
        const float cx = w * 0.5f;
        const float cy = 56.0f;
        const float R  = 36.0f;

        // Label
        g.setColour (fab::dim);
        g.setFont (fab::caps (10.0f));
        fab::fitText (g, label, juce::Rectangle<float> (0.0f, 0.0f, w, 20.0f).reduced (labelMinScale < 0.8f ? 5.0f : 0.0f, 0.0f),
                    juce::Justification::centred, labelMinScale);

        const auto mo        = sk::motion::animate (*this, (float) valueToProportionOfLength (getValue()), 0.002f);   // glides, glows, rings
        const float pos      = mo.v;
        const float endAngle = startA + pos * (endA - startA);
        const bool hot       = isMouseOverOrDragging();
        sk::motion::drawHalo (g, { cx, cy }, R + 2.0f, accent, mo.hot, mo.flash);

        // a dial at its maximum gives off a few small runes (SkTactile.h); drawn last, over whichever knob this is
        auto& tac = sk::tactile::of (*this);
        {
            const double steps = (getMaximum() - getMinimum()) / juce::jmax (1.0e-9, getInterval());
            tac.maxed (grimoire::on() && steps > 12.0 && valueToProportionOfLength (getValue()) >= 0.995);
        }
        struct RuneOverlay
        {
            juce::Graphics& g; sk::tactile::State& st; juce::Point<float> c; float r; juce::Colour col;
            ~RuneOverlay() { sk::tactile::drawRunes (g, st, c, r, startA, endA, 8.0f, col, fab::text); }
        } runeOverlay { g, tac, { cx, cy }, R, accent };

        if (grimoire::on())
        {
            grimoire::sigilKnob (g, { cx, cy }, R - 4.0f, pos, hot, false, accent);
            const auto vtxt = valueText ? valueText (getValue()) : juce::String (getValue(), decimals) + suffix;
            vtick.changed (vtxt);   // value tick (SkAnim.h)
            g.setColour (vtick.colour (fab::text, accent));
            g.setFont (fab::sans (11.0f, true));
            g.drawText (vtxt, juce::Rectangle<float> (0.0f, 98.0f + vtick.offset(), w, 20.0f), juce::Justification::centred, false);
            return;
        }

        // Track and value arc
        juce::Path track;
        track.addCentredArc (cx, cy, R, R, 0.0f, startA, endA, true);
        g.setColour (fab::track);
        g.strokePath (track, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));

        if (pos > 0.001f)
        {
            juce::Path val;
            val.addCentredArc (cx, cy, R, R, 0.0f, startA, endAngle, true);
            g.setColour (hot ? accent.brighter (0.25f) : accent);
            g.strokePath (val, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved,
                                                     juce::PathStrokeType::rounded));
        }

        // Cap
        const juce::Point<float> c (cx, cy);
        g.setColour (fab::capOuter);
        g.fillEllipse (juce::Rectangle<float> (56.0f, 56.0f).withCentre (c));
        g.setColour (fab::capInner);
        g.fillEllipse (juce::Rectangle<float> (50.0f, 50.0f).withCentre (c.translated (0.0f, -1.0f)));
        g.setColour (fab::capEdge);
        g.drawEllipse (juce::Rectangle<float> (56.0f, 56.0f).withCentre (c), 1.0f);

        // Pointer
        g.setColour (fab::text);
        g.drawLine (cx + 10.0f * std::sin (endAngle), cy - 10.0f * std::cos (endAngle),
                    cx + 22.0f * std::sin (endAngle), cy - 22.0f * std::cos (endAngle), 2.0f);

        // Value readout
        const auto vtxt = valueText ? valueText (getValue()) : juce::String (getValue(), decimals) + suffix;
        vtick.changed (vtxt);   // value tick (SkAnim.h)
        g.setColour (vtick.colour (fab::text, accent));
        g.setFont (fab::sans (11.0f, true));
        g.drawText (vtxt, juce::Rectangle<float> (0.0f, 98.0f + vtick.offset(), w, 20.0f),
                    juce::Justification::centred, false);
    }

    void setScale (float s) { scale = s; repaint(); }
    std::function<juce::String (double)> valueText;   // optional: the readout under the dial (default: the value and its suffix)

private:
    sk::anim::ValueTick vtick { *this };
    float scale = 1.0f;
    static constexpr float startA = juce::MathConstants<float>::pi * 1.2f;
    static constexpr float endA   = juce::MathConstants<float>::pi * 2.8f;

    juce::String label, suffix;
public:
    float labelMinScale = 0.8f;   // a crowded strip lets its labels shrink further
private:
    int decimals;
    const juce::Colour* accentRef;   // follows the style switch
};

//==============================================================================
// Label plus a small pill switch (used for Mono Source).
class FabSwitch : public juce::Button
{
public:
    float pillW = 64.0f, pillHeight = 18.0f, labelPt = 9.0f;   // a rebuilt window sets 32 px high controls (setPill) and a larger label
    juce::String reason;                                       // when not empty the switch shows it instead of its label (set with the dimming)
    void setPill (float w, float h, float pt) { pillW = w; pillHeight = h; labelPt = pt; repaint(); }
    void setReason (const juce::String& r, bool dimmed)
    {
        if (reason != r) { reason = r; repaint(); }
        setAlpha (dimmed ? grimoire::dimmed (0.42f) : 1.0f);
    }
    FabSwitch (const juce::String& text, const juce::Colour& accentColour)
        : juce::Button (text), accentRef (&accentColour)
    {
        setButtonText (text);
        setClickingTogglesState (true);
    }

    void paintButton (juce::Graphics& g, bool isMouseOver, bool) override
    {
        const juce::Colour accent = *accentRef;
        const auto b = getLocalBounds().toFloat();
        const float pillH = pillHeight;
        const juce::Rectangle<float> pill (b.getRight() - pillW, b.getCentreY() - pillH * 0.5f, pillW, pillH);
        const bool on = getToggleState();
        if (seen && on != wasOn) ring.fire();   // toggle snap (SkAnim.h): both styles get a ring; the Classic knob springs
        wasOn = on; seen = true;
        pos.to (on ? 1.0f : 0.0f);

        g.setColour (fab::dim);
        if (reason.isNotEmpty())   // does not apply: say why, in the label's place (docs/design-system: dim to 42 %, reason in the value slot)
        {
            g.setFont (fab::sans (labelPt, false));
            fab::fitText (g, reason, b.withTrimmedRight (pillW + 12.0f), juce::Justification::centredRight);
        }
        else
        {
            g.setFont (fab::caps (labelPt));
            fab::fitText (g, getButtonText(), b.withTrimmedRight (pillW + 12.0f), juce::Justification::centredRight);
        }
        if (ring.get() > 0.01f)
        {
            g.setColour (accent.withAlpha (0.5f * ring.get()));
            grimoire::drawBox (g, pill.expanded ((1.0f - ring.get()) * 6.0f * sk::anim::k()), pillH * 0.5f + (1.0f - ring.get()) * 6.0f, 1.2f);
        }

        if (grimoire::on())
        {
            grimoire::button (g, pill, on ? "On" : "Off", on, isMouseOver, 12.0f);
            return;
        }

        g.setColour (on ? accent.withAlpha (0.30f) : fab::pillOff);
        grimoire::fillBox (g, pill, pillH * 0.5f);
        g.setColour (on ? accent : (isMouseOver ? fab::dim : fab::border));
        grimoire::drawBox (g, pill.reduced (0.5f), pillH * 0.5f, 1.0f);

        const float kd = pillH - 6.0f;
        const float kx = pill.getX() + 3.0f + (pill.getWidth() - 6.0f - kd) * pos.get();
        g.setColour (on ? accent : fab::dim);
        g.fillEllipse (kx, pill.getY() + 3.0f, kd, kd);
    }

private:
    sk::anim::Spring pos { *this };
    sk::anim::Pulse ring { *this, 0.55f };
    bool wasOn = false, seen = false;
    const juce::Colour* accentRef;   // follows the style switch
};

//==============================================================================
// Preset selector: arrows plus a name that opens a menu (both styles).
// Two-way mode switch (Upmix / Ambience Bed) bound to a choice parameter.
class FabModeSwitch : public juce::Component, public juce::SettableTooltipClient
{
public:
    // two or three options (the third is optional: Upmix71 has Upmix / Ambience Bed / Canopy)
    FabModeSwitch (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId,
                   const juce::String& a, const juce::String& b, const juce::String& c = juce::String())
        : names { a, b, c }, count (c.isEmpty() ? 2 : 3),
          attach (*apvts.getParameter (paramId), [this] (float v) { index = juce::jlimit (0, count - 1, (int) (v + 0.5f)); repaint(); })
    {
        attach.sendInitialUpdate();
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (0.5f);
        const bool grim = grimoire::on();
        const juce::Colour acc = grim ? grimoire::col::ember : fab::blue;
        const float corner = cutEnds ? 3.0f : b.getHeight() * 0.5f, selCorner = cutEnds ? 2.0f : (b.getHeight() - 3.0f) * 0.5f;
        g.setColour (fab::pillOff);
        grimoire::fillBox (g, b, corner);
        g.setColour (fab::border);
        grimoire::drawBox (g, b, corner, 1.0f);

        slide.to ((float) index);   // choice slide (SkAnim.h)
        const float at = juce::jlimit (0.0f, (float) (count - 1), slide.get());
        const int from = (int) at, next = juce::jmin (count - 1, from + 1);
        const auto pa = partBounds (from), pb = partBounds (next);
        const float k = at - (float) from;
        const juce::Rectangle<float> sel (pa.getX() + (pb.getX() - pa.getX()) * k, b.getY(), pa.getWidth() + (pb.getWidth() - pa.getWidth()) * k, b.getHeight());
        g.setColour (acc.withAlpha (0.30f));
        grimoire::fillBox (g, sel.reduced (1.5f), selCorner);
        g.setColour (acc);
        grimoire::drawBox (g, sel.reduced (1.5f), selCorner, 1.0f);

        g.setFont (fab::caps (9.0f));
        for (int i = 0; i < count; ++i)
        {
            g.setColour (i == index ? fab::text : fab::dim);
            fab::fitText (g, names[i], partBounds (i), juce::Justification::centred);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        int i = 0;
        while (i < count - 1 && e.position.x >= partBounds (i).getRight()) ++i;
        if (i != index)
        {
            attach.setValueAsCompleteGesture ((float) i);
            index = i;
            repaint();
        }
    }

    // opt-in: each name gets a part as wide as it needs (equal room round every name) instead of equal parts;
    // cut: the cut corners of the buttons beside it instead of round ends
    void setFitNames (bool cut) { fitNames = true; cutEnds = cut; repaint(); }

private:
    juce::Rectangle<float> partBounds (int i) const
    {
        const auto b = getLocalBounds().toFloat().reduced (0.5f);
        const float part = b.getWidth() / (float) count;
        if (! fitNames) return { b.getX() + part * (float) i, b.getY(), part, b.getHeight() };
        const auto font = fab::caps (9.0f);
        float w[3] = {}, sum = 0.0f, x = b.getX();
        for (int n = 0; n < count; ++n) sum += (w[n] = juce::GlyphArrangement::getStringWidth (font, names[n]));
        const float room = (b.getWidth() - sum) / (float) count;
        for (int n = 0; n < i; ++n) x += w[n] + room;
        return { x, b.getY(), w[i] + room, b.getHeight() };
    }

    bool fitNames = false, cutEnds = false;
    juce::String names[3];
    int count = 2;
    int index = 0;
    sk::anim::Spring slide { *this, 1.3f };
    juce::ParameterAttachment attach;
};

class FabPresetBar : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::function<void (int)> onSelect;
    juce::StringArray names;
    std::function<void (juce::PopupMenu&)> addExtraItems;   // user presets etc.
    std::function<void (int)> onExtra;                       // results >= 1000
    juce::String overrideName;                               // shown instead (a user preset)

    void setState (int newIndex, bool isEdited)
    {
        if (newIndex != index || isEdited != edited) { index = newIndex; edited = isEdited; repaint(); }
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (0.5f);
        const bool grim = grimoire::on();
        const float arrowsW = 56.0f;

        if (grim)
        {
            g.setColour (grimoire::col::bg2);
            grimoire::fillBox (g, b, 2.0f);
            g.setColour (grimoire::col::ember);
            grimoire::drawBox (g, b, 2.0f, 1.0f);
        }
        else
        {
            g.setColour (fab::pillOff);
            grimoire::fillBox (g, b, b.getHeight() * 0.5f);
            g.setColour (fab::border);
            grimoire::drawBox (g, b, b.getHeight() * 0.5f, 1.0f);
        }

        g.setColour (grim ? grimoire::col::line : fab::border);
        g.fillRect (b.getRight() - arrowsW, b.getY() + 4.0f, 1.0f, b.getHeight() - 8.0f);

        const juce::Colour acc = grim ? grimoire::col::ember : fab::blue;
        juce::Path l, r;
        const float cy = b.getCentreY(), lx = b.getRight() - arrowsW * 0.72f, rx = b.getRight() - arrowsW * 0.28f;
        l.addTriangle (lx + 4.0f, cy - 5.0f, lx + 4.0f, cy + 5.0f, lx - 4.0f, cy);
        r.addTriangle (rx - 4.0f, cy - 5.0f, rx - 4.0f, cy + 5.0f, rx + 4.0f, cy);
        g.setColour (acc);
        g.fillPath (l);
        g.fillPath (r);

        juce::String name = overrideName.isNotEmpty() ? overrideName : names[index];
        if (edited && overrideName.isEmpty()) name << " *";
        const float iconW = b.getHeight() - 6.0f;   // the preset's sigil
        sk::sigilui::draw (g, overrideName.isNotEmpty() ? overrideName : names[index], { b.getX() + 6.0f, b.getY() + 3.0f, iconW, iconW }, acc, 1.0f);
        g.setColour (fab::text);
        g.setFont (grim ? grimoire::display (15.0f) : fab::sans (11.0f, true));
        g.drawFittedText (name, b.withTrimmedLeft (14.0f + iconW).withTrimmedRight (arrowsW + 8.0f).toNearestInt(),
                          juce::Justification::centredLeft, 1, 0.8f);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int n = names.size();
        if (n == 0) return;
        const float arrowsW = 56.0f;
        if ((float) e.x > (float) getWidth() - arrowsW)
        {
            const int step = (float) e.x < (float) getWidth() - arrowsW * 0.5f ? -1 : 1;
            { if (grimoire::on()) sk::motion::presetLoaded(); if (onSelect) onSelect ((index + step + n) % n); }
            return;
        }
        juce::PopupMenu m;
        m.addSectionHeader ("FACTORY PRESETS");
        for (int i = 0; i < n; ++i)
            sk::sigilui::menuItem (m, i + 1, names[i], i == index && overrideName.isEmpty(), grimoire::on() ? grimoire::col::ember : fab::blue);
        if (addExtraItems) addExtraItems (m);
        m.setLookAndFeel (&fab::lnf());   // the menu takes the window's look (a menu has none of its own)
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                         [safe = juce::Component::SafePointer<FabPresetBar> (this)] (int result)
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
