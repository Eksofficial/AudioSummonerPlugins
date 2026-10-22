#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <cmath>

// Graphite palette with muted, color-coded section accents.
namespace fab
{
    inline const juce::Colour bg     { 0xff18191c };
    inline const juce::Colour bar    { 0xff202226 };
    inline const juce::Colour strip  { 0xff1f2124 };
    inline const juce::Colour border { 0xff30333a };
    inline const juce::Colour text   { 0xffd5d8de };
    inline const juce::Colour dim    { 0xff8b909b };
    inline const juce::Colour blue   { 0xff6f9bd1 };
    inline const juce::Colour teal   { 0xff5fb3a1 };
    inline const juce::Colour violet { 0xff9a88d0 };
    inline const juce::Colour amber  { 0xffd29a4a };
    inline const juce::Colour solo   { 0xffe0992b };

    inline juce::Font sans (float height, bool bold = false)
    {
        juce::Font f { juce::FontOptions (height) };
        return bold ? f.boldened() : f;
    }
}

//==============================================================================
// Rotary knob: thin track ring, colored value arc, dark cap with a pointer.
// Component size is expected to be about 104 x 120.
class FabKnob : public juce::Slider
{
public:
    FabKnob (const juce::String& labelText,
             const juce::String& suffixText,
             int decimalPlaces,
             juce::Colour accentColour)
        : label (labelText),
          suffix (suffixText),
          decimals (decimalPlaces),
          accent (accentColour)
    {
        setSliderStyle (juce::Slider::RotaryVerticalDrag);
        setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        setRotaryParameters (startA, endA, true);
        setMouseDragSensitivity (180);
    }

    void paint (juce::Graphics& g) override
    {
        const float w  = static_cast<float> (getWidth());
        const float cx = w * 0.5f;
        const float cy = 56.0f;
        const float R  = 36.0f;

        // Label
        g.setColour (fab::dim);
        g.setFont (fab::sans (10.0f, true));
        g.drawText (label,
                    juce::Rectangle<float> (0.0f, 0.0f, w, 20.0f),
                    juce::Justification::centred, false);

        const float pos = static_cast<float> (
            valueToProportionOfLength (getValue()));

        const float endAngle = startA + pos * (endA - startA);
        const bool hot = isMouseOverOrDragging();

        // Track
        juce::Path track;
        track.addCentredArc (cx, cy, R, R, 0.0f, startA, endA, true);

        g.setColour (juce::Colour (0xff33353d));
        g.strokePath (
            track,
            juce::PathStrokeType (
                4.0f,
                juce::PathStrokeType::curved,
                juce::PathStrokeType::rounded));

        // Value arc
        if (pos > 0.001f)
        {
            juce::Path val;
            val.addCentredArc (cx, cy, R, R, 0.0f, startA, endAngle, true);

            g.setColour (hot ? accent.brighter (0.25f) : accent);
            g.strokePath (
                val,
                juce::PathStrokeType (
                    4.0f,
                    juce::PathStrokeType::curved,
                    juce::PathStrokeType::rounded));
        }

        // Cap
        const juce::Point<float> c (cx, cy);

        g.setColour (juce::Colour (0xff2a2c33));
        g.fillEllipse (
            juce::Rectangle<float> (56.0f, 56.0f).withCentre (c));

        g.setColour (juce::Colour (0xff2f3239));
        g.fillEllipse (
            juce::Rectangle<float> (50.0f, 50.0f)
                .withCentre (c.translated (0.0f, -1.0f)));

        g.setColour (juce::Colour (0xff3b3e47));
        g.drawEllipse (
            juce::Rectangle<float> (56.0f, 56.0f).withCentre (c),
            1.0f);

        // Pointer
        g.setColour (fab::text);
        g.drawLine (
            cx + 10.0f * std::sin (endAngle),
            cy - 10.0f * std::cos (endAngle),
            cx + 22.0f * std::sin (endAngle),
            cy - 22.0f * std::cos (endAngle),
            2.0f);

        // Value readout
        g.setColour (fab::text);
        g.setFont (fab::sans (11.0f, true));
        g.drawText (
            juce::String (getValue(), decimals) + suffix,
            juce::Rectangle<float> (0.0f, 98.0f, w, 20.0f),
            juce::Justification::centred, false);
    }

private:
    static constexpr float startA =
        juce::MathConstants<float>::pi * 1.2f;

    static constexpr float endA =
        juce::MathConstants<float>::pi * 2.8f;

    juce::String label;
    juce::String suffix;
    int decimals;
    juce::Colour accent;
};

//==============================================================================
// Label plus a small pill switch (used for Mono Source).
class FabSwitch : public juce::Button
{
public:
    FabSwitch (const juce::String& text,
               juce::Colour accentColour)
        : juce::Button (text),
          accent (accentColour)
    {
        setButtonText (text);
        setClickingTogglesState (true);
    }

    void paintButton (juce::Graphics& g,
                      bool isMouseOver,
                      bool) override
    {
        const auto b = getLocalBounds().toFloat();

        constexpr float pillW = 64.0f;
        constexpr float pillH = 18.0f;

        const juce::Rectangle<float> pill (
            b.getRight() - pillW,
            b.getCentreY() - pillH * 0.5f,
            pillW,
            pillH);

        const bool on = getToggleState();

        // Label
        g.setColour (fab::dim);
        g.setFont (fab::sans (9.0f, true));
        g.drawText (
            getButtonText(),
            b.withTrimmedRight (pillW + 12.0f),
            juce::Justification::centredRight, false);

        // Pill background and outline
        g.setColour (
            on ? accent.withAlpha (0.30f)
               : juce::Colour (0xff2c2e35));

        g.fillRoundedRectangle (pill, pillH * 0.5f);

        g.setColour (
            on ? accent
               : (isMouseOver ? fab::dim : fab::border));

        g.drawRoundedRectangle (pill.reduced (0.5f), pillH * 0.5f, 1.0f);

        // Toggle indicator
        const float kd = pillH - 6.0f;
        const float kx = on
            ? pill.getRight() - 3.0f - kd
            : pill.getX() + 3.0f;

        g.setColour (on ? accent : fab::dim);
        g.fillEllipse (kx, pill.getY() + 3.0f, kd, kd);
    }

private:
    juce::Colour accent;
};
