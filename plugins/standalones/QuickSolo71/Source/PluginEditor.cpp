#include "PluginEditor.h"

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

    addChildComponent (storeLink);
    storeLink.setVisible (juce::String (sk::extra::storeUrl()).isNotEmpty());
    setResizable (true, true);
    setResizeLimits (420, 200, 1400, 700);
    setSize (p.uiW, p.uiH);
    ready = true;
    setWantsKeyboardFocus (true);
    sk::motion::finishEditor (*this, ambient, "QuickSolo71");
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

juce::Rectangle<float> QuickSolo71AudioProcessorEditor::groupBounds (int i) const
{
    const auto cb = clearBounds();
    return { cb.getRight() + 6.0f + 70.0f * (float) i, cb.getY(), 64.0f, cb.getHeight() };
}

juce::Rectangle<float> QuickSolo71AudioProcessorEditor::helpBounds() const
{
    const auto gb = groupBounds (2);
    return { gb.getRight() + 6.0f, gb.getY(), 26.0f, gb.getHeight() };
}

juce::Rectangle<float> QuickSolo71AudioProcessorEditor::muteBounds (int ch) const
{
    const auto r = buttonBounds (ch);
    return { r.getX() + 5.0f, r.getBottom() - 25.0f, r.getWidth() - 22.0f, 20.0f };
}

juce::Rectangle<float> QuickSolo71AudioProcessorEditor::stripBounds (int ch) const
{
    const auto r = buttonBounds (ch);
    return { r.getRight() - 14.0f, r.getY(), 14.0f, r.getHeight() };   // the click target for the level strip
}

juce::Rectangle<float> QuickSolo71AudioProcessorEditor::nameArea (int ch) const
{
    return buttonBounds (ch).withTrimmedRight (12.0f);
}

int QuickSolo71AudioProcessorEditor::channelAt (juce::Point<float> p) const
{
    for (int ch = 0; ch < QuickSolo71AudioProcessor::numCh; ++ch)
        if (buttonBounds (ch).contains (p))
            return ch;
    return -1;
}

namespace
{
    const std::vector<int> frontSet { 0, 1, 2 }, sidesSet { 6, 7 }, backSet { 4, 5 };
    const char* groupNames[3] = { "FRONT", "SIDES", "BACK" };
    juce::Colour groupTint (int ch)
    {
        if (ch <= 2) return juce::Colour (0xff4f86d9);   // front
        if (ch == 3) return juce::Colour (0xff9a6ad9);   // LFE
        if (ch <= 5) return juce::Colour (0xff4fb98a);   // back
        return juce::Colour (0xff4fb0b9);                // sides
    }
}

void QuickSolo71AudioProcessorEditor::paintExtras (juce::Graphics& g, int ch, bool on)
{
    const bool gr = grimoire::on();
    const auto ink = on ? juce::Colour (0xff1a1a1a) : (gr ? grimoire::col::fg : juce::Colour (0xffe6e6f0));
    const auto r = buttonBounds (ch);
    const auto na = nameArea (ch);

    // trim readout under the name
    const float t = proc.getTrimDb (ch);
    g.setColour (ink.withAlpha (t == 0.0f ? 0.45f : 0.95f));
    g.setFont (13.0f);
    g.drawText ((t > 0 ? "+" : "") + juce::String (t, 1) + " dB",
                na.withY (na.getCentreY() + 22.0f).withHeight (16.0f), juce::Justification::centred, false);

    // mute chip
    const auto mb = muteBounds (ch);
    const bool m = proc.isMuted (ch);
    g.setColour (m ? juce::Colour (0xffd9483b) : ink.withAlpha (0.14f));
    g.fillRoundedRectangle (mb, 3.0f);
    g.setColour (m ? juce::Colours::white : ink.withAlpha (0.8f));
    g.setFont (12.0f);
    g.drawText (m ? "MUTED" : "MUTE", mb, juce::Justification::centred, false);

    // peak hold line and clip light on the level strip
    const auto strip = stripBounds (ch).withTrimmedLeft (4.0f).withTrimmedRight (4.0f)
                           .withTrimmedTop (6.0f).withTrimmedBottom (6.0f);
    const float hdb = juce::Decibels::gainToDecibels (proc.getPeakHold (ch), -60.0f);
    const float hf  = juce::jlimit (0.0f, 1.0f, (hdb + 60.0f) / 60.0f);
    if (hf > 0.0f)
    {
        g.setColour (ink.withAlpha (0.9f));
        g.fillRect (strip.getX() - 1.0f, strip.getBottom() - strip.getHeight() * hf, strip.getWidth() + 2.0f, 2.0f);
    }
    if (proc.isClipped (ch))
    {
        g.setColour (juce::Colour (0xffe8382c));
        g.fillRect (strip.getX() - 2.0f, r.getY() + 2.0f, strip.getWidth() + 4.0f, 4.0f);
    }
}

void QuickSolo71AudioProcessorEditor::paintHelp (juce::Graphics& g)
{
    auto box = juce::Rectangle<float> (margin, topY, (float) getWidth() - 2.0f * margin,
                                       juce::jmax (40.0f, (float) getHeight() - topY - footH));
    g.setColour (juce::Colour::fromFloatRGBA (0.04f, 0.04f, 0.06f, 0.94f));
    g.fillRoundedRectangle (box, 5.0f);
    g.setColour (juce::Colour::fromFloatRGBA (0.90f, 0.90f, 0.95f, 1.0f));
    g.setFont (14.0f);
    g.drawFittedText (
        "Click (or keys 1-8): solo. Shift+click: the other mode. 0 / CLEAR: no solos.\n"
        "FRONT (L R C), SIDES (Ls Rs), BACK (Lb Rb): solo that group; again clears; Shift adds. Keys F, S, B.\n"
        "MUTE chip: silence a channel, even when soloed. Mouse wheel over a channel: trim (0.5 dB, Shift 0.1). Alt+click: reset trim.\n"
        "Right-click a channel: mute, reset trim, rename. Click a level strip: clear clip lights.\n"
        "Ctrl/Cmd+Z undo, Ctrl/Cmd+Shift+Z or Ctrl+Y redo. Click here or press ? to close.",
        box.reduced (14.0f).toNearestInt(), juce::Justification::topLeft, 12, 0.7f);
}

void QuickSolo71AudioProcessorEditor::channelMenu (int ch)
{
    juce::PopupMenu m;
    m.addItem (1, proc.isMuted (ch) ? "Unmute" : "Mute");
    m.addItem (2, "Reset trim", proc.getTrimDb (ch) != 0.0f);
    m.addItem (3, "Rename...");
    m.addItem (4, "Reset name", proc.getLabel (ch) != QuickSolo71AudioProcessor::channelNames[ch]);
    juce::Component::SafePointer<QuickSolo71AudioProcessorEditor> self (this);
    m.showMenuAsync (juce::PopupMenu::Options(), [self, ch] (int id)
    {
        if (self == nullptr || id == 0) return;
        auto& p = self->proc;
        if (id == 1) p.toggleMute (ch);
        else if (id == 2) p.setTrimDb (ch, 0.0f);
        else if (id == 4) p.setLabel (ch, {});
        else if (id == 3)
        {
            auto* w = new juce::AlertWindow ("Rename channel", "Up to 8 characters.", juce::MessageBoxIconType::NoIcon);
            w->addTextEditor ("name", p.getLabel (ch));
            w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
            w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
            w->enterModalState (true, juce::ModalCallbackFunction::create ([self, ch, w] (int r)
            {
                if (r == 1 && self != nullptr)
                    self->proc.setLabel (ch, w->getTextEditorContents ("name"));
            }), true);
        }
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

    const bool any = proc.anySoloActive();

    // Title and mode text
    g.setColour (juce::Colour::fromFloatRGBA (0.85f, 0.85f, 0.90f, 1.0f));
    g.setFont (14.0f);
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
        g.fillRoundedRectangle (r, 4.0f);
        if (! on)
        {
            g.setColour (groupTint (ch).withAlpha (any ? 0.05f : 0.14f));
            g.fillRoundedRectangle (r, 4.0f);
        }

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
        g.drawFittedText (proc.getLabel (ch), textArea.toNearestInt(), juce::Justification::centred, 1, 0.5f);

        // Key hint
        g.setFont (13.0f);
        g.drawText (juce::String (ch + 1), textArea.withTrimmedTop (textArea.getHeight() - 52.0f).withHeight (22.0f),
                    juce::Justification::centred, false);
        paintExtras (g, ch, on);
    }

    // CLEAR button
    const auto cb = clearBounds();
    g.setColour (any ? juce::Colour::fromFloatRGBA (0.60f, 0.20f, 0.20f, 1.0f)
                     : juce::Colour::fromFloatRGBA (0.20f, 0.20f, 0.24f, 1.0f));
    g.fillRoundedRectangle (cb, 4.0f);
    g.setColour (juce::Colour::fromFloatRGBA (0.95f, 0.95f, 0.95f, 1.0f));
    g.setFont (14.0f);
    g.drawText ("CLEAR (0)", cb, juce::Justification::centred, false);

    for (int i = 0; i < 3; ++i)
    {
        g.setColour (juce::Colour::fromFloatRGBA (0.20f, 0.20f, 0.24f, 1.0f));
        g.fillRoundedRectangle (groupBounds (i), 4.0f);
        g.setColour (juce::Colour::fromFloatRGBA (0.95f, 0.95f, 0.95f, 1.0f));
        g.setFont (12.0f);
        g.drawText (groupNames[i], groupBounds (i), juce::Justification::centred, false);
    }
    g.setColour (juce::Colour::fromFloatRGBA (0.20f, 0.20f, 0.24f, 1.0f));
    g.fillRoundedRectangle (helpBounds(), 4.0f);
    g.setColour (juce::Colour::fromFloatRGBA (0.95f, 0.95f, 0.95f, 1.0f));
    g.setFont (14.0f);
    g.drawText ("?", helpBounds(), juce::Justification::centred, false);
    if (showHelp) paintHelp (g);
}

//==============================================================================
void QuickSolo71AudioProcessorEditor::paintGrimoire (juce::Graphics& g)
{
    namespace gc = grimoire::col;
    grimoire::background (g, getLocalBounds().toFloat());

    const bool any = proc.anySoloActive();

    grimoire::title (g, "Quick ", "Solo 7.1", juce::Rectangle<float> (margin + 3.0f, 4.0f, 220.0f, 26.0f), 20.0f);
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
            g.fillRoundedRectangle (r, 2.0f);
        }
        else
        {
            g.setColour (dimmed ? gc::bg : gc::bg2);
            g.fillRoundedRectangle (r, 2.0f);
            g.setColour (dimmed ? gc::lineSoft : gc::line);
            g.drawRoundedRectangle (r.reduced (0.5f), 2.0f, 1.0f);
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
        const juce::String name (proc.getLabel (ch));
        g.setFont (grimoire::display (name.length() > 2 ? 22.0f : 30.0f));
        if (! on)
        {
            g.setColour (groupTint (ch).withAlpha (dimmed ? 0.04f : 0.10f));
            g.fillRoundedRectangle (r, 2.0f);
            g.setColour (dimmed ? gc::muted.withAlpha (0.5f) : gc::fg);
        }
        g.drawFittedText (name, textArea.toNearestInt(), juce::Justification::centred, 1, 0.6f);

        g.setColour (on ? gc::ink.withAlpha (0.75f) : gc::muted);
        g.setFont (grimoire::italic (14.0f));
        g.drawText ("key " + juce::String (ch + 1), textArea.withTrimmedTop (textArea.getHeight() - 52.0f).withHeight (22.0f),
                    juce::Justification::centred, false);
        paintExtras (g, ch, on);
    }

    grimoire::button (g, clearBounds(), "Clear (0)", any, false, 14.0f);

    for (int i = 0; i < 3; ++i)
        grimoire::button (g, groupBounds (i), groupNames[i], false, false, 12.0f);
    grimoire::button (g, helpBounds(), "?", showHelp, false, 14.0f);
    if (showHelp) paintHelp (g);
}

//==============================================================================
void QuickSolo71AudioProcessorEditor::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();

    const bool shift = e.mods.isShiftDown();

    if (showHelp) { showHelp = false; repaint(); return; }

    const int ch = channelAt (e.position);
    if (ch >= 0)
    {
        if (e.mods.isPopupMenu())                     { channelMenu (ch); return; }
        if (stripBounds (ch).contains (e.position))   { proc.resetClips(); return; }
        if (muteBounds (ch).contains (e.position))    { proc.toggleMute (ch); return; }
        if (e.mods.isAltDown())                       { proc.setTrimDb (ch, 0.0f); return; }
        proc.pressChannel (ch, shift);
        return;
    }

    for (int i = 0; i < 3; ++i)
        if (groupBounds (i).contains (e.position))
        {
            proc.soloGroup (i == 0 ? frontSet : i == 1 ? sidesSet : backSet, shift);
            return;
        }

    if (helpBounds().contains (e.position))
        { showHelp = ! showHelp; repaint(); }
    else if (clearBounds().contains (e.position))
        proc.clearAllSolos();
    else if (modeBounds().contains (e.position))
        proc.toggleMode();
}

void QuickSolo71AudioProcessorEditor::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const int ch = channelAt (e.position);
    if (ch < 0 || w.deltaY == 0.0f) return;
    const float step = e.mods.isShiftDown() ? 0.1f : 0.5f;
    proc.setTrimDb (ch, proc.getTrimDb (ch) + (w.deltaY > 0 ? step : -step));
}

bool QuickSolo71AudioProcessorEditor::keyPressed (const juce::KeyPress& key)
{
    const auto c = key.getTextCharacter();
    const auto m = key.getModifiers();

    if (m.isCommandDown() || m.isCtrlDown())
    {
        const auto lc = juce::CharacterFunctions::toLowerCase (c);
        const auto kc = key.getKeyCode();
        if (kc == 'Z' || lc == 'z') { if (m.isShiftDown()) proc.redo(); else proc.undo(); return true; }
        if (kc == 'Y' || lc == 'y') { proc.redo(); return true; }
        return false;
    }

    if (c == '?' || c == '/') { showHelp = ! showHelp; repaint(); return true; }

    {
        const auto lc = juce::CharacterFunctions::toLowerCase (c);
        if (lc == 'f') { proc.soloGroup (frontSet, m.isShiftDown()); return true; }
        if (lc == 's') { proc.soloGroup (sidesSet, m.isShiftDown()); return true; }
        if (lc == 'b') { proc.soloGroup (backSet,  m.isShiftDown()); return true; }
    }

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
