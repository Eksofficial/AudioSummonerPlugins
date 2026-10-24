#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>
#include <cstring>
#include <cmath>
#include "MatterizeParams.h"

// Palette: soft light panel on the left (white knobs, pale-blue arcs), graphite
// to deep-navy panel on the right. Muted, color-coded section accents.
namespace mzui
{
    inline const juce::Colour frame      { 0xff141518 };
    inline const juce::Colour lightTop   { 0xffeceef2 };
    inline const juce::Colour lightBot   { 0xffdde0e6 };
    inline const juce::Colour lightText  { 0xff2b2f37 };
    inline const juce::Colour lightDim   { 0xff7a808b };
    inline const juce::Colour lightTrack { 0xffc9ced7 };
    inline const juce::Colour navyTop    { 0xff1f2a3d };
    inline const juce::Colour navyMid    { 0xff181c25 };
    inline const juce::Colour navyBot    { 0xff131519 };
    inline const juce::Colour border     { 0xff2c3341 };
    inline const juce::Colour text       { 0xffd8dbe2 };
    inline const juce::Colour dim        { 0xff8a909c };
    inline const juce::Colour ice        { 0xff86b9ee };   // the pale blue from the reference
    inline const juce::Colour blue       { 0xff6f9bd1 };
    inline const juce::Colour teal       { 0xff5fb3a1 };
    inline const juce::Colour violet     { 0xff9a88d0 };
    inline const juce::Colour amber      { 0xffd29a4a };

    inline juce::Font sans (float height, bool bold = false)
    {
        const juce::FontOptions opts (height);
        const juce::Font f (opts);
        return bold ? f.boldened() : f;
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
    MzLookAndFeel()
    {
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1f2229));
        setColour (juce::PopupMenu::textColourId, mzui::text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff33425c));
        setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    }

    juce::Font getPopupMenuFont() override { return mzui::sans (13.0f); }
};

//==============================================================================
// Rotary knob. Dark look for the right panel, light look for the left.
class MzKnob : public juce::Slider
{
public:
    enum class Look { dark, light };

    MzKnob (const juce::String& labelText, int paramIndex, juce::Colour accentColour,
            Look lookToUse, float diameter)
        : label (labelText), idx (paramIndex), accent (accentColour), look (lookToUse), dia (diameter)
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
            setAlpha (inactive ? 0.42f : 1.0f);
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        const bool light = look == Look::light;
        const float w  = (float) getWidth();
        const float cx = w * 0.5f;
        const float R  = dia * 0.5f + 5.0f;
        const float cy = 18.0f + R;
        const float capR = dia * 0.5f - 3.0f;

        g.setColour (light ? mzui::lightDim : mzui::dim);
        g.setFont (mzui::sans (10.0f, true));
        g.drawText (label, juce::Rectangle<float> (0.0f, 0.0f, w, 14.0f),
                    juce::Justification::centred, false);

        const float pos      = (float) valueToProportionOfLength (getValue());
        const float endAngle = startA + pos * (endA - startA);
        const bool hot       = isMouseOverOrDragging();
        const float stroke   = light ? 4.0f : 3.5f;

        juce::Path track;
        track.addCentredArc (cx, cy, R, R, 0.0f, startA, endA, true);
        g.setColour (light ? mzui::lightTrack : juce::Colour (0xff2e323c));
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
    juce::Colour accent;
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
        g.setFont (mzui::sans (10.0f, true));
        g.drawText (label, juce::Rectangle<float> (0.0f, 0.0f, w * 0.5f, 14.0f),
                    juce::Justification::centredLeft, false);

        g.setColour (mzui::lightText);
        g.setFont (mzui::sans (11.0f, true));
        g.drawText (mzui::formatValue (idx, getValue()),
                    juce::Rectangle<float> (w * 0.5f, 0.0f, w * 0.5f, 14.0f),
                    juce::Justification::centredRight, false);

        const float x0 = (float) getPositionOfValue (getMinimum());
        const float x1 = (float) getPositionOfValue (getMaximum());
        const float x  = (float) getPositionOfValue (getValue());
        const float y  = 30.0f;

        g.setColour (mzui::lightTrack);
        g.fillRoundedRectangle (x0, y - 1.5f, x1 - x0, 3.0f, 1.5f);
        g.setColour (juce::Colour (0xff5b9be0));
        g.fillRoundedRectangle (x0, y - 1.5f, x - x0, 3.0f, 1.5f);

        const auto thumb = juce::Rectangle<float> (16.0f, 16.0f).withCentre ({ x, y });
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
// Outlined preset selector: name and drop-down on the left, prev / next on the right.
class MzPresetBar : public juce::Component
{
public:
    std::function<void (int)> onSelect;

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

        g.setColour (juce::Colour (0x22000000));
        g.fillRoundedRectangle (b, 7.0f);
        g.setColour (mzui::ice.withAlpha (0.85f));
        g.drawRoundedRectangle (b, 7.0f, 1.2f);
        g.drawLine (b.getRight() - arrowsW, b.getY(), b.getRight() - arrowsW, b.getBottom(), 1.2f);
        g.drawLine (b.getRight() - arrowsW * 0.5f, b.getY() + 7.0f, b.getRight() - arrowsW * 0.5f, b.getBottom() - 7.0f, 1.0f);

        juce::String name = juce::isPositiveAndBelow (index, mz::kNumPresets) ? juce::String (mz::kPresets[index].name) : "Custom";
        if (edited)
            name << " *";

        g.setColour (mzui::text);
        g.setFont (mzui::sans (13.0f, true));
        g.drawText (name, juce::Rectangle<float> (b.getX() + 14.0f, b.getY(), b.getWidth() - arrowsW - 44.0f, b.getHeight()),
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
            if (onSelect) onSelect (next);
            return;
        }

        juce::PopupMenu menu;
        for (int i = 0; i < mz::kNumPresets; ++i)
            menu.addItem (i + 1, mz::kPresets[i].name, true, i == index);

        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()),
                            [safe = juce::Component::SafePointer<MzPresetBar> (this)] (int result)
                            {
                                if (safe != nullptr && result > 0 && safe->onSelect)
                                    safe->onSelect (result - 1);
                            });
    }

private:
    int index = 0;
    bool edited = false;
};
