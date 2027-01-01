#include "PluginEditor.h"
#include "SkText.h"

namespace
{
    constexpr float margin  = 10.0f;
    constexpr float topY    = 32.0f;
    constexpr float footH   = 64.0f;
    constexpr int   switchW = 132;
}

QuickSolo71AudioProcessorEditor::QuickSolo71AudioProcessorEditor (QuickSolo71AudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    addAndMakeVisible (styleSwitch);
    styleSwitch.setWantsKeyboardFocus (false);
    addAndMakeVisible (presetKey);
    presetKey.setWantsKeyboardFocus (false);
    presetKey.setTooltip ("Save these solos, mutes and trims as a preset, or load one you saved.");
    presetKey.onClick = [this] { presetMenu(); };

    addChildComponent (storeLink);
    storeLink.setVisible (juce::String (sk::extra::storeUrl()).isNotEmpty());
    setResizable (true, true);
    setResizeLimits (420, 200, 1400, 700);
    setSize (p.uiW, p.uiH);
    ready = true;
    setWantsKeyboardFocus (true);
    sk::motion::finishEditor (*this, ambient);
    startTimerHz (30);
}

QuickSolo71AudioProcessorEditor::~QuickSolo71AudioProcessorEditor()
{
    stopTimer();
}

void QuickSolo71AudioProcessorEditor::resized()
{
    ambient.setBounds (getLocalBounds());
    styleSwitch.setBounds (getWidth() - (int) margin - switchW, getHeight() - 53, switchW, 24);
    presetKey.setBounds (getWidth() - (int) margin - switchW - 94, getHeight() - 53, 86, 24);
    storeLink.setBounds ((int) margin + 3, getHeight() - 21, 220, 16);
    if (ready) { proc.uiW = getWidth(); proc.uiH = getHeight(); }
}

juce::Rectangle<float> QuickSolo71AudioProcessorEditor::buttonBounds (int ch) const
{
    const float btnH  = juce::jmax ((float) getHeight() - topY - footH, 40.0f);
    const float slotW = ((float) getWidth() - 2.0f * margin) / (float) QuickSolo71AudioProcessor::numCh;
    return { margin + slotW * (float) ch + 3.0f, topY, slotW - 6.0f, btnH };
}

juce::Rectangle<float> QuickSolo71AudioProcessorEditor::clearBounds() const
{
    return { margin + 3.0f, (float) getHeight() - 54.0f, 90.0f, 26.0f };
}

juce::Rectangle<float> QuickSolo71AudioProcessorEditor::modeBounds() const
{
    return { (float) getWidth() - margin - 300.0f, 6.0f, 297.0f, 22.0f };
}

juce::Rectangle<float> QuickSolo71AudioProcessorEditor::helpBounds() const
{
    const auto cb = clearBounds();
    const float x = cb.getRight() + 14.0f;
    return { x, cb.getY(), juce::jmax (40.0f, (float) getWidth() - x - margin - (float) switchW - 106.0f), cb.getHeight() };
}

void QuickSolo71AudioProcessorEditor::presetMenu()
{
    juce::PopupMenu m;
    sk::extra::addUserPresetItems (m, userPresets, proc.userPreset, 1000);
    m.setLookAndFeel (&getLookAndFeel());
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetKey),
                     [safe = juce::Component::SafePointer<QuickSolo71AudioProcessorEditor> (this)] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        juce::StringArray ids;
        for (auto* p : safe->proc.getParameters())
            if (auto* q = dynamic_cast<juce::RangedAudioParameter*> (p)) ids.add (q->paramID);
        sk::extra::handleMenu (r, 1000, *safe, safe->userPresets, { safe->proc.apvts, ids }, safe->proc.userPreset, {});
    });
}

void QuickSolo71AudioProcessorEditor::paint (juce::Graphics& g)
{
    if (grimoire::on())
        paintGrimoire (g);
    else
        paintClassic (g);
}

//==============================================================================
void QuickSolo71AudioProcessorEditor::paintClassic (juce::Graphics& g)
{
    g.fillAll (juce::Colour::fromFloatRGBA (0.09f, 0.09f, 0.11f, 1.0f));
    grimoire::backdropWash (g, getLocalBounds().toFloat());   // (Slate: the accent deepens toward the foot)

    const bool any = proc.anySoloActive();

    // Title and mode text
    g.setColour (juce::Colour::fromFloatRGBA (0.85f, 0.85f, 0.90f, 1.0f));
    g.setFont (14.0f * sk::kTextScale);
    g.drawText ("Quick Channel Solo 7.1", juce::Rectangle<float> (margin + 3.0f, 6.0f, 200.0f, 22.0f),
                juce::Justification::centredLeft, false);

    g.drawFittedText (proc.isExclusiveMode() ? "Mode: Exclusive (click to switch)"
                                             : "Mode: Multi (click to switch)",
                      modeBounds().toNearestInt(), juce::Justification::centredRight, 1, 0.7f);

    grimoire::credit (g, juce::Rectangle<float> (margin + 3.0f, (float) getHeight() - 20.0f, (float) getWidth() - 2.0f * margin - 6.0f, 14.0f),
                      juce::Colour::fromFloatRGBA (0.45f, 0.45f, 0.50f, 1.0f));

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
        grimoire::fillBox (g, r, 4.0f);

        // Level strip on the right edge
        const juce::Rectangle<float> strip (r.getRight() - 12.0f, r.getY() + 6.0f, 6.0f, r.getHeight() - 12.0f);
        g.setColour (juce::Colour::fromFloatRGBA (0.03f, 0.03f, 0.04f, 1.0f));
        g.fillRect (strip);

        const float db   = juce::Decibels::gainToDecibels (proc.getMeterLevel (ch), -60.0f);
        const float frac = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
        g.setColour (frac > 0.95f ? juce::Colour::fromFloatRGBA (0.95f, 0.25f, 0.20f, 1.0f)
                                  : juce::Colour::fromFloatRGBA (0.20f, 0.80f, 0.30f, 1.0f));
        g.fillRect (strip.withTop (strip.getBottom() - strip.getHeight() * frac));

        if (proc.isMuted (ch))
        {
            g.setColour (juce::Colour::fromFloatRGBA (0.85f, 0.20f, 0.20f, 0.35f));
            grimoire::fillBox (g, r, 4.0f);
            g.setColour (juce::Colour::fromFloatRGBA (0.95f, 0.30f, 0.25f, 1.0f));
            g.setFont (13.0f * sk::kTextScale);
            g.drawText ("MUTE", r.withTrimmedRight (12.0f).withHeight (22.0f).translated (0.0f, 4.0f), juce::Justification::centred, false);
        }

        // Big channel name
        const auto textArea = r.withTrimmedRight (12.0f);
        g.setColour (on ? juce::Colour::fromFloatRGBA (0.10f, 0.10f, 0.10f, 1.0f)
                        : juce::Colour::fromFloatRGBA (0.90f, 0.90f, 0.95f, 1.0f));
        g.setFont (26.0f * sk::kTextScale);
        g.drawFittedText (proc.defaultName (ch), textArea.reduced (5.0f, 0.0f).toNearestInt(),   // ("LFE" ran into the level strip)
                          
                          juce::Justification::centred, 1, 0.6f);

        // Key hint
        g.setFont (13.0f * sk::kTextScale);
        g.drawText (juce::String (ch + 1), textArea.withTrimmedTop (textArea.getHeight() - 26.0f),
                    juce::Justification::centred, false);
        if (ch >= proc.channelCount())   // a 5.1 track has no such channel
        {
            g.setColour (juce::Colour::fromFloatRGBA (0.0f, 0.0f, 0.0f, 0.7f));
            grimoire::fillBox (g, r, 4.0f);
        }
    }

    // CLEAR button
    const auto cb = clearBounds();
    g.setColour (any ? juce::Colour::fromFloatRGBA (0.60f, 0.20f, 0.20f, 1.0f)
                     : juce::Colour::fromFloatRGBA (0.20f, 0.20f, 0.24f, 1.0f));
    grimoire::fillBox (g, cb, 4.0f);
    g.setColour (juce::Colour::fromFloatRGBA (0.95f, 0.95f, 0.95f, 1.0f));
    g.setFont (14.0f * sk::kTextScale);
    g.drawText ("CLEAR (0)", cb, juce::Justification::centred, false);

    // Help text
    g.setColour (juce::Colour::fromFloatRGBA (0.60f, 0.60f, 0.65f, 1.0f));
    g.drawFittedText (proc.isExclusiveMode() ? "Keys 1-8 solo, 0 clears, Shift+click adds"
                                             : "Click adds, Shift+click solos one, 0 clears, right-click mutes",
                      helpBounds().toNearestInt(), juce::Justification::centredLeft, 2, 0.85f);
}

//==============================================================================
void QuickSolo71AudioProcessorEditor::paintGrimoire (juce::Graphics& g)
{
    namespace gc = grimoire::col;
    grimoire::background (g, getLocalBounds().toFloat());

    const bool any = proc.anySoloActive();

    grimoire::title (g, "Quick ", "Solo 7.1", juce::Rectangle<float> (margin + 3.0f, 4.0f, 220.0f, 26.0f), 20.0f);
   #ifdef GRIMOIRE_LIGHT
    grimoire::lightFrame (g, getLocalBounds().toFloat());
   #endif
    grimoire::credit (g, juce::Rectangle<float> (margin + 3.0f, (float) getHeight() - 21.0f, (float) getWidth() - 2.0f * margin - 6.0f, 16.0f), {});

    g.setColour (gc::muted);
    g.setFont (grimoire::italic (15.0f));
    g.drawFittedText (proc.isExclusiveMode() ? "Exclusive: one channel at a time (click to switch)"
                                             : "Multi: add channels freely (click to switch)",
                      modeBounds().toNearestInt(), juce::Justification::centredRight, 1, 0.7f);

    const char* roman[8] = { "I", "II", "III", "IV", "V", "VI", "VII", "VIII" };

    for (int ch = 0; ch < QuickSolo71AudioProcessor::numCh; ++ch)
    {
        const auto r = buttonBounds (ch);
        const bool on = proc.isSoloed (ch);
        const bool dimmed = any && ! on;

        if (on)
        {
            g.setColour (gc::ember);
            grimoire::fillBox (g, r, 2.0f);
        }
        else
        {
            g.setColour (dimmed ? gc::bg : gc::bg2);
            grimoire::fillBox (g, r, 2.0f);
            g.setColour (dimmed ? gc::lineSoft : gc::line);
            grimoire::drawBox (g, r.reduced (0.5f), 2.0f, 1.0f);
        }

        if (proc.isMuted (ch))
        {
            g.setColour (juce::Colour::fromFloatRGBA (0.80f, 0.20f, 0.15f, 0.30f));
            grimoire::fillBox (g, r, 2.0f);
            g.setColour (gc::emberHi);
            g.setFont (grimoire::italic (14.0f));
            g.drawText ("muted", r.withHeight (22.0f).translated (0.0f, 30.0f), juce::Justification::centred, false);
        }

        // Level strip: a thin ember line on the right
        const juce::Rectangle<float> strip (r.getRight() - 9.0f, r.getY() + 8.0f, 3.0f, r.getHeight() - 16.0f);
        g.setColour (on ? gc::ink.withAlpha (0.35f) : gc::lineSoft);
        g.fillRect (strip);
        const float db   = juce::Decibels::gainToDecibels (proc.getMeterLevel (ch), -60.0f);
        const float frac = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
        g.setColour (on ? gc::ink : (frac > 0.95f ? gc::emberHi : gc::ember));
        g.fillRect (strip.withTop (strip.getBottom() - strip.getHeight() * frac));

        const auto textArea = r.withTrimmedRight (10.0f);

        // Roman numeral at the top, like the site's numbered list
        g.setColour (on ? gc::ink : (dimmed ? gc::line : gc::ember));
        g.setFont (grimoire::display (14.0f));
        g.drawText (roman[ch], textArea.withHeight (24.0f).translated (0.0f, 4.0f), juce::Justification::centred, false);

        g.setColour (on ? gc::ink : (dimmed ? gc::muted.withAlpha (0.5f) : gc::fg));
        const juce::String name (proc.defaultName (ch));
        g.setFont (grimoire::display (name.length() > 2 ? 22.0f : 30.0f));
        g.drawFittedText (name, textArea.toNearestInt(), juce::Justification::centred, 1, 0.6f);

        g.setColour (on ? gc::ink.withAlpha (0.75f) : gc::muted);
        g.setFont (grimoire::italic (14.0f));
        g.drawText ("key " + juce::String (ch + 1), textArea.withTrimmedTop (textArea.getHeight() - 26.0f),
                    juce::Justification::centred, false);
        if (ch >= proc.channelCount())   // a 5.1 track has no such channel
        {
            g.setColour (gc::bg.withAlpha (0.75f));
            grimoire::fillBox (g, r, 2.0f);
        }
    }

    grimoire::button (g, clearBounds(), "Clear (0)", any, false, 14.0f);

    g.setColour (gc::muted);
    g.setFont (grimoire::italic (15.0f));
    g.drawFittedText (proc.isExclusiveMode() ? (juce::String ("Keys 1 to ") + juce::String (proc.channelCount()) + " solo, 0 clears, Shift+click adds, right-click mutes").toRawUTF8()
                                             : "Click adds, Shift+click solos one, 0 clears, right-click mutes",
                      helpBounds().toNearestInt(), juce::Justification::centredLeft, 2, 0.85f);
}

//==============================================================================
void QuickSolo71AudioProcessorEditor::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();

    const bool shift = e.mods.isShiftDown();
    const bool rightClick = e.mods.isPopupMenu();

    for (int ch = 0; ch < QuickSolo71AudioProcessor::numCh; ++ch)
    {
        if (ch < proc.channelCount() && buttonBounds (ch).contains (e.position))
        {
            if (rightClick) proc.toggleMute (ch);   // right-click only mutes
            else proc.pressChannel (ch, shift);
            return;
        }
    }

    if (rightClick)
        return;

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

    if (c == '0')
    {
        proc.clearAllSolos();
        return true;
    }

    return false;
}
