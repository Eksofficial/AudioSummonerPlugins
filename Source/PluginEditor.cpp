#include "PluginEditor.h"

namespace
{
    constexpr float margin = 10.0f;
    constexpr float topY   = 28.0f;
    constexpr float footH  = 46.0f;
}

QuickSolo71AudioProcessorEditor::QuickSolo71AudioProcessorEditor (QuickSolo71AudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setSize (520, 220);
    setResizable (true, true);
    setResizeLimits (360, 170, 1400, 700);
    setWantsKeyboardFocus (true);
    startTimerHz (30);
}

QuickSolo71AudioProcessorEditor::~QuickSolo71AudioProcessorEditor()
{
    stopTimer();
}

juce::Rectangle<float> QuickSolo71AudioProcessorEditor::buttonBounds (int ch) const
{
    const float btnH  = juce::jmax ((float) getHeight() - topY - footH, 40.0f);
    const float slotW = ((float) getWidth() - 2.0f * margin) / (float) QuickSolo71AudioProcessor::numCh;
    return { margin + slotW * (float) ch + 3.0f, topY, slotW - 6.0f, btnH };
}

juce::Rectangle<float> QuickSolo71AudioProcessorEditor::clearBounds() const
{
    return { margin, (float) getHeight() - 36.0f, 90.0f, 26.0f };
}

juce::Rectangle<float> QuickSolo71AudioProcessorEditor::modeBounds() const
{
    return { (float) getWidth() - margin - 300.0f, 4.0f, 300.0f, 22.0f };
}

void QuickSolo71AudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour::fromFloatRGBA (0.09f, 0.09f, 0.11f, 1.0f));

    const bool any = proc.anySoloActive();

    // Title and mode text
    g.setColour (juce::Colour::fromFloatRGBA (0.85f, 0.85f, 0.90f, 1.0f));
    g.setFont (14.0f);
    g.drawText ("Quick Channel Solo", juce::Rectangle<float> (margin, 4.0f, 200.0f, 22.0f),
                juce::Justification::centredLeft, false);

    g.drawFittedText (proc.isExclusiveMode() ? "Mode: Exclusive (click to switch)"
                                             : "Mode: Multi (click to switch)",
                      modeBounds().toNearestInt(), juce::Justification::centredRight, 1, 0.7f);

    // Channel buttons
    for (int ch = 0; ch < QuickSolo71AudioProcessor::numCh; ++ch)
    {
        const auto r = buttonBounds (ch);
        const bool on = proc.isSoloed (ch);

        if (on)
            g.setColour (juce::Colour::fromFloatRGBA (1.0f, 0.65f, 0.10f, 1.0f));
        else if (any)
            g.setColour (juce::Colour::fromFloatRGBA (0.13f, 0.13f, 0.15f, 1.0f));
        else
            g.setColour (juce::Colour::fromFloatRGBA (0.22f, 0.24f, 0.30f, 1.0f));
        g.fillRoundedRectangle (r, 4.0f);

        // Level strip on the right edge
        const juce::Rectangle<float> strip (r.getRight() - 12.0f, r.getY() + 6.0f, 6.0f, r.getHeight() - 12.0f);
        g.setColour (juce::Colour::fromFloatRGBA (0.03f, 0.03f, 0.04f, 1.0f));
        g.fillRect (strip);

        const float db   = juce::Decibels::gainToDecibels (proc.getMeterLevel (ch), -60.0f);
        const float frac = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
        g.setColour (frac > 0.95f ? juce::Colour::fromFloatRGBA (0.95f, 0.25f, 0.20f, 1.0f)
                                  : juce::Colour::fromFloatRGBA (0.20f, 0.80f, 0.30f, 1.0f));
        g.fillRect (strip.withTop (strip.getBottom() - strip.getHeight() * frac));

        // Big channel name
        const auto textArea = r.withTrimmedRight (12.0f);
        g.setColour (on ? juce::Colour::fromFloatRGBA (0.10f, 0.10f, 0.10f, 1.0f)
                        : juce::Colour::fromFloatRGBA (0.90f, 0.90f, 0.95f, 1.0f));
        g.setFont (26.0f);
        g.drawText (QuickSolo71AudioProcessor::channelNames[ch], textArea,
                    juce::Justification::centred, false);

        // Key hint
        g.setFont (13.0f);
        g.drawText (juce::String (ch + 1), textArea.withTrimmedTop (textArea.getHeight() - 26.0f),
                    juce::Justification::centred, false);
    }

    // CLEAR button
    const auto cb = clearBounds();
    g.setColour (any ? juce::Colour::fromFloatRGBA (0.60f, 0.20f, 0.20f, 1.0f)
                     : juce::Colour::fromFloatRGBA (0.20f, 0.20f, 0.24f, 1.0f));
    g.fillRoundedRectangle (cb, 4.0f);
    g.setColour (juce::Colour::fromFloatRGBA (0.95f, 0.95f, 0.95f, 1.0f));
    g.setFont (14.0f);
    g.drawText ("CLEAR (0)", cb, juce::Justification::centred, false);

    // Help text
    g.setColour (juce::Colour::fromFloatRGBA (0.60f, 0.60f, 0.65f, 1.0f));
    const float helpX = cb.getRight() + 14.0f;
    g.drawFittedText ("Keys 1-8 solo, 0 clears, Shift+click inverts mode",
                      juce::Rectangle<float> (helpX, cb.getY(),
                                              juce::jmax (60.0f, (float) getWidth() - helpX - margin),
                                              cb.getHeight()).toNearestInt(),
                      juce::Justification::centredLeft, 1, 0.7f);
}

void QuickSolo71AudioProcessorEditor::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();

    const bool shift = e.mods.isShiftDown();

    for (int ch = 0; ch < QuickSolo71AudioProcessor::numCh; ++ch)
    {
        if (buttonBounds (ch).contains (e.position))
        {
            proc.pressChannel (ch, shift);
            return;
        }
    }

    if (clearBounds().contains (e.position))
        proc.clearAllSolos();
    else if (modeBounds().contains (e.position))
        proc.toggleMode();
}

bool QuickSolo71AudioProcessorEditor::keyPressed (const juce::KeyPress& key)
{
    const auto c = key.getTextCharacter();

    if (c >= '1' && c <= '8')
    {
        proc.pressChannel ((int) (c - '1'), false);
        return true;
    }

    if (c == '0' || c == ' ')
    {
        proc.clearAllSolos();
        return true;
    }

    return false;
}
