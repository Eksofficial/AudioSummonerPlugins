#include "GurdyEditor.h"
#include <cmath>
#include <cstring>

using namespace gdy;
using namespace gdy::ui;

juce::AudioProcessorEditor* GurdyTraits::createEditor (sk::SkProcessorBase& p)
{
    auto content = std::make_unique<Window> (static_cast<GurdyProcessor&> (p));
    return new sk::ui::ScaledEditor (p, std::move (content), Window::kW, Window::kH, 0.7f);
}

namespace
{
    juce::Font body (float h, bool bold = false) { return grimoire::body (h, bold); }
    juce::Font disp (float h) { return grimoire::display (h); }

    // A nearly square box: a fill and a hairline border (borders, never shadows)
    void box (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour fill, juce::Colour border)
    {
        g.setColour (fill);
        g.fillRoundedRectangle (r, c::kRadius);
        if (border.getAlpha() > 0) { g.setColour (border); g.drawRoundedRectangle (r.reduced (0.5f), c::kRadius, 1.0f); }
    }

    juce::String noteName (int m)
    {
        static const char* const n[] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
        return juce::String (n[((m % 12) + 12) % 12]) + juce::String (m / 12 - 1);
    }

    juce::String lower (const char* s) { return juce::String (s).toLowerCase(); }
    juce::String patName (int p) { return juce::String::charToString ((juce::juce_wchar) ('A' + juce::jlimit (0, kPats - 1, p))); }

    // the melody row's values in order, low to high: a hold, a rest, the ten degrees
    constexpr int kMelOrder[] = { -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10 };
    int melIndex (int v) { for (int i = 0; i < 12; ++i) if (kMelOrder[i] == v) return i; return 1; }
}

bool gdy::ui::sameBank (const Bank& a, const Bank& b)
{
    if (a.cur != b.cur || a.chainOn != b.chainOn) return false;
    if (std::memcmp (a.chain, b.chain, sizeof (a.chain)) != 0) return false;
    for (int p = 0; p < kPats; ++p)
        if (std::memcmp (a.p[p].drums, b.p[p].drums, sizeof (a.p[p].drums)) != 0 || std::memcmp (a.p[p].mel, b.p[p].mel, sizeof (a.p[p].mel)) != 0
            || std::memcmp (a.p[p].macc, b.p[p].macc, sizeof (a.p[p].macc)) != 0) return false;
    return true;
}

//==============================================================================
Look::Look()
{
    setColour (juce::PopupMenu::backgroundColourId, c::raised);
    setColour (juce::PopupMenu::textColourId, c::fg);
    setColour (juce::PopupMenu::headerTextColourId, c::muted);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, c::accent.withAlpha (0.25f));
    setColour (juce::PopupMenu::highlightedTextColourId, c::fg);
    setColour (juce::TooltipWindow::backgroundColourId, c::raised);
    setColour (juce::TooltipWindow::textColourId, c::fg);
    setColour (juce::TooltipWindow::outlineColourId, c::line);
    setColour (juce::AlertWindow::backgroundColourId, c::raised);
    setColour (juce::AlertWindow::textColourId, c::fg);
    setColour (juce::AlertWindow::outlineColourId, c::line);
    setColour (juce::TextEditor::backgroundColourId, c::bg);
    setColour (juce::TextEditor::textColourId, c::fg);
    setColour (juce::TextEditor::outlineColourId, c::line);
    setColour (juce::TextEditor::focusedOutlineColourId, c::accent);
    setColour (juce::TextButton::buttonColourId, c::bg);
    setColour (juce::TextButton::textColourOffId, c::fg);
}

juce::Font Look::getPopupMenuFont() { return body (15.0f); }

void Look::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider& s)
{
    // a hairline track, the value in ember, and a diamond thumb
    const float cy = (float) y + (float) h * 0.5f;
    g.setColour (c::line);
    g.fillRect ((float) x, cy - 1.0f, (float) w, 2.0f);
    g.setColour (c::accent);
    g.fillRect ((float) x, cy - 1.0f, pos - (float) x, 2.0f);
    const float r = s.isMouseOverOrDragging() ? 8.0f : 7.0f;
    juce::Path d;
    d.addQuadrilateral (pos, cy - r, pos + r, cy, pos, cy + r, pos - r, cy);
    g.setColour (c::bg); g.fillPath (d);
    g.setColour (s.isMouseOverOrDragging() ? c::accentHi : c::accent);
    g.strokePath (d, juce::PathStrokeType (1.5f));
    g.fillEllipse (pos - 2.0f, cy - 2.0f, 4.0f, 4.0f);
}

//==============================================================================
void Btn::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    const bool on = (isOn && isOn()) || (flash && held);
    const bool hover = isMouseOver();
    const bool en = enabledNow();
    juce::Colour tc = c::fg, sc = c::muted;
    switch (style)
    {
        case plain: case clock: case inst:
            // the house button: an ember outline, filled ember when on
            if (on) { box (g, r, hover ? c::accentHi : c::accent, juce::Colours::transparentBlack); tc = c::ink; sc = c::ink.withAlpha (0.7f); }
            else box (g, r, hover && en ? c::accent.withAlpha (0.18f) : juce::Colours::transparentBlack, c::accent.withAlpha (! en ? 0.3f : hover ? 1.0f : 0.75f));
            break;
        case pad:
            // a pad: soot with a hairline, lit old gold while held
            if (on) { box (g, r, c::accent2, juce::Colours::transparentBlack); tc = c::ink; sc = c::ink.withAlpha (0.7f); }
            else box (g, r, hover ? c::glow : c::bg, hover ? c::accent2 : c::line);
            break;
        case punch:
            // the punch-ins wear the third accent
            if (on) { box (g, r, c::accent3, juce::Colours::transparentBlack); tc = c::fg; sc = c::fg.withAlpha (0.75f); }
            else box (g, r, hover ? c::accent3.withAlpha (0.18f) : juce::Colours::transparentBlack, c::accent3);
            break;
    }
    if (! en) tc = c::muted.withAlpha (0.6f);
    const auto t = text ? text() : juce::String();
    const auto s = sub ? sub() : juce::String();
    if (s.isEmpty())
    {
        g.setColour (tc); g.setFont (disp (fontSize));
        g.drawFittedText (t, getLocalBounds().reduced (6, 2), juce::Justification::centred, 2, 0.8f);
    }
    else
    {
        const int mid = getHeight() / 2;
        g.setColour (tc); g.setFont (disp (fontSize));
        g.drawText (t, 2, mid - 20, getWidth() - 4, 22, juce::Justification::centredBottom, false);
        g.setColour (sc); g.setFont (body (13.0f));
        g.drawText (s, 2, mid + 2, getWidth() - 4, 18, juce::Justification::centredTop, false);
    }
}

void Btn::mouseDown (const juce::MouseEvent& e)
{
    if (! enabledNow()) return;
    if (e.mods.isPopupMenu() && onRight) { onRight(); return; }
    held = true;
    // the pads play softer the lower they are pressed
    const float vel = juce::jlimit (0.25f, 1.0f, 1.0f - 0.75f * (float) e.y / (float) juce::jmax (1, getHeight() - 1));
    if (onDown) onDown (vel);
    repaint();
}

void Btn::mouseUp (const juce::MouseEvent& e)
{
    if (! held) return;
    held = false;
    if (onUp) onUp();
    if (onClick && getLocalBounds().contains (e.getPosition())) onClick();
    repaint();
}

void Btn::releaseIfHeld()
{
    if (! held) return;
    held = false;
    if (onUp) onUp();
    repaint();
}

void Btn::refresh()
{
    const bool on = isOn && isOn(), en = enabledNow();
    const auto t = text ? text() : juce::String(), s = sub ? sub() : juce::String();
    if (on != lastOn || en != lastEnabled || t != lastText || s != lastSub) { lastOn = on; lastEnabled = en; lastText = t; lastSub = s; repaint(); }
}

//==============================================================================
Fader::Fader (GurdyProcessor& p, int prm, const juce::String& l) : proc (p), param (prm), label (l)
{
    slider.setSliderStyle (juce::Slider::LinearHorizontal);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setDoubleClickReturnValue (true, proc.info (param).def);
    addAndMakeVisible (slider);
    if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (proc.state->getParameter (proc.info (param).id)))
        att = std::make_unique<juce::SliderParameterAttachment> (*rp, slider);
    setTooltip (proc.paramHelp (param));
    slider.setTooltip (proc.paramHelp (param));
}

void Fader::resized() { slider.setBounds (0, 16, getWidth(), getHeight() - 16); }

void Fader::paint (juce::Graphics& g)
{
    g.setFont (disp (14.0f));
    g.setColour (c::muted);
    g.drawText (label, 0, 0, getWidth() - 34, 16, juce::Justification::centredLeft, true);
    g.setFont (body (14.0f));
    g.setColour (c::fg);
    const auto& info = proc.info (param);
    juce::String v = juce::String (juce::roundToInt (proc.getParam (param)));
    if (juce::String (info.unit) == "st") v << " st";
    g.drawText (v, getWidth() - 44, 0, 44, 16, juce::Justification::centredRight, false);
}

void Fader::refresh()
{
    const float v = proc.getParam (param);
    if (std::abs (v - last) > 1.0e-4f) { last = v; repaint (0, 0, getWidth(), 16); }
}

//==============================================================================
Picker::Picker (GurdyProcessor& p, int prm, const juce::String& l, Look& lk) : proc (p), param (prm), label (l), look (lk)
{
    setTooltip (proc.paramHelp (param));
}

void Picker::paint (juce::Graphics& g)
{
    const auto& info = proc.info (param);
    const int i = juce::jlimit (0, info.numChoices - 1, juce::roundToInt (proc.getParam (param)));
    g.setFont (disp (14.0f)); g.setColour (c::muted);
    g.drawText (label, 0, 0, getWidth(), 16, juce::Justification::centredLeft, false);
    auto bx = getLocalBounds().withTop (18).toFloat();
    box (g, bx, isMouseOver() ? c::glow : c::bg, isMouseOver() ? c::accent : c::line);
    g.setColour (c::fg); g.setFont (body (16.0f));
    g.drawText (info.choices[i], bx.reduced (10.0f, 0.0f).withTrimmedRight (14.0f), juce::Justification::centredLeft, true);
    juce::Path tri; const float cx = bx.getRight() - 14.0f, cy = bx.getCentreY();
    tri.addTriangle (cx - 5.0f, cy - 2.5f, cx + 5.0f, cy - 2.5f, cx, cy + 3.5f);
    g.setColour (c::accent); g.fillPath (tri);
}

void Picker::mouseUp (const juce::MouseEvent&)
{
    const auto& info = proc.info (param);
    const int cur = juce::roundToInt (proc.getParam (param));
    juce::PopupMenu m;
    for (int i = 0; i < info.numChoices; ++i) m.addItem (i + 1, info.choices[i], true, i == cur);
    m.setLookAndFeel (&look);
    juce::Component::SafePointer<Picker> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe] (int r)
    {
        if (safe != nullptr && r > 0) safe->proc.setParamFromUi (safe->param, (float) (r - 1));
    });
}

void Picker::refresh()
{
    const int i = juce::roundToInt (proc.getParam (param));
    if (i != last) { last = i; repaint(); }
}

//==============================================================================
TempoBox::TempoBox (GurdyProcessor& p) : proc (p)
{
    setSliderStyle (juce::Slider::RotaryVerticalDrag);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    setMouseDragSensitivity (360);
    setDoubleClickReturnValue (true, 120.0);
    if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (proc.state->getParameter (proc.info (pTempo).id)))
        att = std::make_unique<juce::SliderParameterAttachment> (*rp, *this);
    setTooltip (proc.paramHelp (pTempo));
}

void TempoBox::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    const bool live = ! follow && isMouseOver();
    box (g, r, live ? c::glow : c::bg, live ? c::accent : c::line);
    g.setFont (disp (12.0f)); g.setColour (c::muted);
    g.drawText (follow ? "Tempo, host" : "Tempo", 10, 3, getWidth() - 14, 14, juce::Justification::centredLeft, false);
    g.setFont (body (19.0f, true)); g.setColour (follow ? c::muted : c::fg);
    const double v = follow ? bpm : getValue();
    g.drawText (juce::String (v, std::abs (v - std::round (v)) > 0.05 ? 1 : 0) + " bpm", 10, 17, getWidth() - 14, 22, juce::Justification::centredLeft, false);
}

void TempoBox::refresh (bool f, double hostBpm)
{
    if (f != follow)
    {
        follow = f;
        // following the host, the box only shows the host's tempo (the Tempo parameter waits for Free run)
        setEnabled (! f);
        setTooltip (f ? juce::String ("The host's tempo. Tempo is used in Free run.") : proc.paramHelp (pTempo));
        repaint();
    }
    if (f && std::abs (hostBpm - bpm) > 0.01) { bpm = hostBpm; repaint(); }
}

//==============================================================================
void Display::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    box (g, r, c::bg, c::line);
    // the scope
    const float w = r.getWidth(), h = r.getHeight();
    juce::Path wave;
    for (int i = 0; i < Dsp::kScope; ++i)
    {
        const float x = (float) i / (float) (Dsp::kScope - 1) * w;
        const float y = h * 0.52f - juce::jlimit (-1.2f, 1.2f, view.scope[i]) * h * 0.26f;
        if (i == 0) wave.startNewSubPath (x, y); else wave.lineTo (x, y);
    }
    g.setColour (c::fg.withAlpha (0.9f));
    g.strokePath (wave, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour (c::accent); g.setFont (disp (30.0f));
    g.drawText (kInstNames[juce::jlimit (0, kInst - 1, view.inst)], 16, 10, 300, 32, juce::Justification::centredLeft, false);
    g.setColour (c::fg); g.setFont (body (16.0f));
    const juce::String info = juce::String (kKeys[juce::jlimit (0, 11, view.root)]) + " " + kModesP[juce::jlimit (0, kModes - 1, view.mode)]
                            + "  \xc2\xb7  " + juce::String (juce::roundToInt (view.bpm)) + " bpm";
    g.drawText (info, getWidth() - 316, 12, 300, 22, juce::Justification::centredRight, false);

    juce::String hint;
    if (! playOn) hint = "Pattern off. The pads and MIDI notes still play";
    else if (view.followHost && ! view.hostPlaying) hint = "Pattern " + patName (view.bank.cur) + " waits for the host to play";
    else if (view.running)
    {
        hint = juce::String (view.followHost ? "Locked to the host" : "Free run") + ", pattern " + patName (view.bank.cur) + ", step " + juce::String (view.step + 1);
        if (view.queued >= 0) hint << ", " << patName (view.queued) << " next bar";
        else if (view.bank.chainOn) hint << ", chain";
        if (view.rec) hint << ", recording";
    }
    if (view.sustain) hint << (hint.isEmpty() ? "" : "  \xc2\xb7  ") << "pedal down";
    g.setColour (c::muted); g.setFont (grimoire::italic (14.0f));
    g.drawText (hint, 16, getHeight() - 28, getWidth() - 140, 20, juce::Justification::centredLeft, false);
    g.drawText (juce::String (view.voices) + (view.voices == 1 ? " voice" : " voices"), getWidth() - 136, getHeight() - 28, 120, 20, juce::Justification::centredRight, false);
}

//==============================================================================
juce::Rectangle<int> SeqGrid::cell (int r, int s) const
{
    const float cw = (float) (getWidth() - kLabelW) / 16.0f;
    const int y = kHeadH + (r < 12 ? r * 23 : 12 * 23);
    const int h = r < 12 ? 20 : 26;
    const int x0 = kLabelW + juce::roundToInt ((float) s * cw), x1 = kLabelW + juce::roundToInt ((float) (s + 1) * cw) - 3;
    return { x0, y, x1 - x0, h };
}

bool SeqGrid::hit (juce::Point<int> p, int& r, int& s) const
{
    for (r = 0; r < 13; ++r)
        for (s = 0; s < 16; ++s)
            if (cell (r, s).expanded (1).contains (p)) return true;
    return false;
}

void SeqGrid::paint (juce::Graphics& g)
{
    const Pattern& pt = pat();
    // step numbers, the beats brighter
    for (int s = 0; s < 16; ++s)
    {
        const auto rc = cell (0, s);
        g.setColour (s == step ? c::accentHi : s % 4 == 0 ? c::fg : c::muted);
        g.setFont (body (12.5f, s % 4 == 0));
        g.drawText (juce::String (s + 1), rc.getX(), 0, rc.getWidth(), kHeadH - 3, juce::Justification::centred, false);
    }
    g.setColour (c::accent); g.setFont (disp (14.0f));
    g.drawText ("Pattern " + patName (bank.cur), 0, 0, kLabelW - 6, kHeadH - 2, juce::Justification::centredLeft, false);

    for (int r = 0; r < 13; ++r)
    {
        const auto first = cell (r, 0);
        g.setColour (c::muted); g.setFont (disp (13.0f));
        g.drawText (r < 12 ? kKitNames[r] : "Melody", 0, first.getY(), kLabelW - 6, first.getHeight(), juce::Justification::centredLeft, true);
        for (int s = 0; s < 16; ++s)
        {
            const auto rc = cell (r, s).toFloat();
            const bool now = s == step;
            juce::Colour fill = c::bg; juce::String t; bool acc = false;
            if (r < 12) { if (pt.drums[r][s]) { fill = now ? c::accent : c::accent2; acc = pt.drums[r][s] == 2; } }
            else
            {
                const int v = pt.mel[s];
                if (v > 0) { fill = now ? c::accent : c::accent3; t = juce::String (v); acc = pt.macc[s] != 0; }
                else if (v == -1) fill = c::accent3.interpolatedWith (c::bg, 0.55f);
            }
            box (g, rc, fill, fill == c::bg ? c::line : juce::Colours::transparentBlack);
            if (s % 4 == 0) { g.setColour (c::line); g.fillRect (rc.withWidth (2.0f).reduced (0.0f, 2.0f)); }
            if (acc)
            {
                // an accent: a notch in the top corner
                juce::Path tri; tri.addTriangle (rc.getRight() - 9.0f, rc.getY(), rc.getRight(), rc.getY(), rc.getRight(), rc.getY() + 9.0f);
                g.setColour (r < 12 ? c::accent3 : c::fg); g.fillPath (tri);
            }
            if (now) { g.setColour (c::accentHi); g.drawRoundedRectangle (rc.reduced (0.5f), c::kRadius, 1.5f); }
            if (r == 12 && pt.mel[s] == -1) { g.setColour (c::fg.withAlpha (0.85f)); g.fillRect (rc.withSizeKeepingCentre (10.0f, 2.0f)); }   // a hold
            if (t.isNotEmpty()) { g.setColour (c::fg); g.setFont (body (13.0f, true)); g.drawText (t, rc, juce::Justification::centred, false); }
        }
    }
}

void SeqGrid::setDrum (int r, int s, int v)
{
    pat().drums[r][s] = (std::uint8_t) v;
    proc.postEvent (Dsp::evDrumCell, (float) (bank.cur * 16 + r), (float) s, (float) v);
}

void SeqGrid::setMel (int s, int v, bool accent)
{
    auto& p = pat();
    p.mel[s] = (std::int8_t) v; p.macc[s] = (accent && v > 0) ? 1 : 0;
    proc.postEvent (Dsp::evMelCell, (float) (bank.cur * 16 + s), (float) v, accent ? 1.0f : 0.0f);
}

void SeqGrid::mouseDown (const juce::MouseEvent& e)
{
    int r, s;
    dragRow = -1; melStep = -1;
    if (! hit (e.getPosition(), r, s)) return;
    if (r < 12)
    {
        if (beginEdit) beginEdit();
        if (e.mods.isPopupMenu())
        {
            // right-click: an accent on or off (an empty cell becomes an accented hit)
            setDrum (r, s, pat().drums[r][s] == 2 ? 1 : 2);
        }
        else
        {
            dragValue = pat().drums[r][s] ? 0 : 1;
            setDrum (r, s, dragValue);
            dragRow = r;
        }
    }
    else if (e.mods.isPopupMenu())
    {
        // the degree menu
        const int cur = pat().mel[s]; const bool acc = pat().macc[s] != 0;
        juce::PopupMenu m;
        m.addSectionHeader ("Step " + juce::String (s + 1));
        m.addItem (100, "Rest", true, cur == 0);
        m.addItem (99, "Hold the note before", true, cur == -1);
        m.addSeparator();
        for (int d = 1; d <= 10; ++d) m.addItem (100 + d, juce::String (d) + "   " + (noteOf ? noteName (noteOf (d)) : juce::String()), true, cur == d);
        m.addSeparator();
        m.addItem (200, "Accent", cur > 0, acc);
        m.setLookAndFeel (&look);
        juce::Component::SafePointer<SeqGrid> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (cell (12, s))), [safe, s] (int res)
        {
            if (safe == nullptr || res <= 0) return;
            if (safe->beginEdit) safe->beginEdit();
            const auto& p = safe->pat();
            if (res == 200) safe->setMel (s, p.mel[s], p.macc[s] == 0);
            else safe->setMel (s, res - 100, p.macc[s] != 0 && res > 100);
            safe->repaint();
        });
        return;
    }
    else
    {
        // a melody cell: a click steps on (shift: back), a drag up or down moves through the degrees
        melStep = s; melStart = pat().mel[s]; melLast = melStart; melDragged = false;
        if (beginEdit) beginEdit();
    }
    repaint();
}

void SeqGrid::mouseDrag (const juce::MouseEvent& e)
{
    if (melStep >= 0)
    {
        const int dy = e.getDistanceFromDragStartY();
        if (! melDragged && std::abs (dy) < 4) return;
        melDragged = true;
        const int i = juce::jlimit (0, 11, melIndex (melStart) - dy / 9);
        const int v = kMelOrder[i];
        if (v != melLast) { melLast = v; setMel (melStep, v, pat().macc[melStep] != 0); repaint(); }
        return;
    }
    if (dragRow < 0) return;
    int r, s;
    if (! hit (e.getPosition(), r, s) || r != dragRow || (pat().drums[r][s] != 0) == (dragValue != 0)) return;
    setDrum (r, s, dragValue);
    repaint();
}

void SeqGrid::mouseUp (const juce::MouseEvent& e)
{
    if (melStep >= 0 && ! melDragged)
    {
        static const int cycle[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, -1 };
        int i = 0; while (i < 12 && cycle[i] != pat().mel[melStep]) ++i;
        const bool back = e.mods.isShiftDown();
        setMel (melStep, cycle[(i + (back ? 11 : 1)) % 12], pat().macc[melStep] != 0);
        repaint();
    }
    melStep = -1; dragRow = -1;
}

void SeqGrid::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    int r, s;
    if (! hit (e.getPosition(), r, s) || r != 12 || std::abs (w.deltaY) < 1.0e-4f) return;
    // one undo step for a run of wheel moves on one cell
    const auto now = juce::Time::getMillisecondCounter();
    if (s != wheelStep || now - wheelTime > 700) { if (beginEdit) beginEdit(); }
    wheelStep = s; wheelTime = now;
    const int i = juce::jlimit (0, 11, melIndex (pat().mel[s]) + (w.deltaY > 0 ? 1 : -1));
    setMel (s, kMelOrder[i], pat().macc[s] != 0);
    repaint();
}

//==============================================================================
juce::Rectangle<int> ChainRow::slot (int k) const
{
    const float cw = (float) (getWidth() - SeqGrid::kLabelW) / 16.0f;
    const int x0 = SeqGrid::kLabelW + juce::roundToInt ((float) k * cw), x1 = SeqGrid::kLabelW + juce::roundToInt ((float) (k + 1) * cw) - 3;
    return { x0, 0, x1 - x0, getHeight() };
}

void ChainRow::paint (juce::Graphics& g)
{
    if (bank == nullptr) return;
    g.setColour (bank->chainOn ? c::accent : c::muted); g.setFont (disp (13.0f));
    g.drawText ("Chain", 0, 0, SeqGrid::kLabelW - 6, getHeight(), juce::Justification::centredLeft, false);
    // the place playing, counted over the filled slots
    int filled = -1;
    for (int k = 0; k < kChain; ++k)
    {
        const auto rc = slot (k).toFloat();
        const int v = bank->chain[k];
        if (v >= 0) ++filled;
        const bool now = bank->chainOn && v >= 0 && filled == playing;
        box (g, rc, v >= 0 ? (now ? c::accent : c::glow) : c::bg, v >= 0 ? (now ? juce::Colours::transparentBlack : c::accent.withAlpha (bank->chainOn ? 0.8f : 0.35f)) : c::line);
        if (v >= 0)
        {
            g.setColour (now ? c::ink : bank->chainOn ? c::fg : c::muted); g.setFont (disp (14.0f));
            g.drawText (patName (v), rc, juce::Justification::centred, false);
        }
    }
}

void ChainRow::set (int k, int v)
{
    if (bank == nullptr) return;
    if (beginEdit) beginEdit();
    bank->chain[k] = (std::int8_t) v;
    proc.postEvent (Dsp::evChainSlot, (float) k, (float) v);
    repaint();
}

void ChainRow::mouseDown (const juce::MouseEvent& e)
{
    if (bank == nullptr) return;
    for (int k = 0; k < kChain; ++k)
        if (slot (k).expanded (1).contains (e.getPosition()))
        {
            if (e.mods.isPopupMenu())
            {
                juce::PopupMenu m;
                m.addSectionHeader ("Chain slot " + juce::String (k + 1));
                for (int p = 0; p < kPats; ++p) m.addItem (p + 1, "Pattern " + patName (p), true, bank->chain[k] == p);
                m.addItem (10, "Empty", true, bank->chain[k] < 0);
                m.setLookAndFeel (&look);
                juce::Component::SafePointer<ChainRow> safe (this);
                m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (slot (k))), [safe, k] (int r)
                {
                    if (safe != nullptr && r > 0) safe->set (k, r == 10 ? -1 : r - 1);
                });
                return;
            }
            // a click steps empty, A, B, C, D, empty (shift: back)
            const int cur = bank->chain[k] + 1;   // 0 empty .. 4 D
            const int nx = (cur + (e.mods.isShiftDown() ? 4 : 1)) % 5;
            set (k, nx - 1);
            return;
        }
}

//==============================================================================
void DragOut::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    const bool ok = ! ready || ready();
    const bool hot = ok && (dragging || isMouseOver());
    box (g, r, hot ? c::accent.withAlpha (0.18f) : juce::Colours::transparentBlack, c::accent2.withAlpha (ok ? (hot ? 1.0f : 0.8f) : 0.3f));
    // a little scroll, the house's sign for "drag me out"
    const float sx = r.getX() + 9.0f, sy = r.getCentreY() - 8.0f;
    g.setColour (c::accent2.withAlpha (ok ? 0.9f : 0.3f));
    g.fillRoundedRectangle (sx + 3.0f, sy + 2.0f, 11.0f, 12.0f, 1.5f);
    g.fillRoundedRectangle (sx, sy, 3.0f, 16.0f, 1.5f);
    g.fillRoundedRectangle (sx + 14.0f, sy, 3.0f, 16.0f, 1.5f);
    g.setColour (ok ? c::fg : c::muted.withAlpha (0.6f)); g.setFont (disp (13.5f));
    g.drawFittedText (text ? text() : juce::String(), getLocalBounds().withTrimmedLeft (30).reduced (2, 2), juce::Justification::centredLeft, 2, 0.8f);
}

void DragOut::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu() || ! folder) return;
    juce::PopupMenu m;
    m.addItem (1, "Show the folder");
    m.setLookAndFeel (&getLookAndFeel());
    juce::Component::SafePointer<DragOut> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe] (int r)
    {
        if (safe == nullptr || r != 1) return;
        auto f = safe->folder(); f.createDirectory(); f.startAsProcess();
    });
}

void DragOut::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.mods.isPopupMenu() || e.getDistanceFromDragStart() < 5 || ! files) return;
    if (ready && ! ready()) return;
    const auto f = files();
    if (f.isEmpty()) return;
    dragging = true;
    repaint();
    juce::DragAndDropContainer::performExternalDragDropOfFiles (f, false, this, [safe = juce::Component::SafePointer<DragOut> (this)]
    {
        if (safe != nullptr) { safe->dragging = false; safe->repaint(); }
    });
}

//==============================================================================
Btn& Window::addBtn (Btn::Style s, juce::Rectangle<int> r)
{
    btns.push_back (std::make_unique<Btn> (s));
    auto& b = *btns.back();
    addAndMakeVisible (b);
    b.setBounds (r);
    return b;
}

int Window::deg2midi (int d) const
{
    const int root = juce::roundToInt (proc.getParam (pKey)), mode = juce::jlimit (0, kModes - 1, juce::roundToInt (proc.getParam (pMode)));
    const int oct = juce::roundToInt (proc.getParam (pOctave)) - 1;
    return xport::degreeToMidi (d, root, mode, oct);
}

void Window::beginEdit() { proc.pushUndo (seq->bank); }

void Window::undo (bool redo)
{
    Bank b;
    if (! (redo ? proc.redo (seq->bank, b) : proc.undo (seq->bank, b))) return;
    // the pattern playing stays where it is; an undo counts as an edit (a preset asks before replacing it)
    b.cur = seq->bank.cur;
    proc.stageBank (b, true, (std::uint8_t) (view.edited | (1u << seq->bank.cur)));
    seq->bank = b; seq->repaint(); chain->repaint();
}

void Window::releaseAll() { for (auto& b : btns) b->releaseIfHeld(); }

double Window::stemBpm() const
{
    return stemHostTempo ? view.hostBpm : (double) proc.getParam (pTempo);
}

Window::Window (GurdyProcessor& p) : proc (p)
{
    setLookAndFeel (&look);
    setSize (kW, kH);
    setWantsKeyboardFocus (true);

    display = std::make_unique<Display> (view);
    addAndMakeVisible (*display);
    display->setBounds (40, 92, 620, 144);

    // instruments, 4 x 2
    for (int i = 0; i < kInst; ++i)
    {
        auto& b = addBtn (Btn::inst, { 40 + (i % 4) * 157, 268 + (i / 4) * 46, 149, 38 });
        b.text = [i] { return juce::String (kInstNames[i]); };
        b.isOn = [this, i] { return juce::roundToInt (proc.getParam (pInst)) == i; };
        b.onClick = [this, i] { proc.setParamFromUi (pInst, (float) i); };
    }
    // the four shape controls of each instrument (only the chosen one's show)
    for (int i = 0; i < 32; ++i)
    {
        faders.push_back (std::make_unique<Fader> (proc, pMacro0 + i, kMacroNames[i / 4][i % 4]));
        auto& f = *faders.back();
        addChildComponent (f);
        f.setBounds (40 + (i % 4) * 159, 418, 143, 44);
        macro[i / 4].push_back (&f);
    }
    // playing: pitch bend range, the mod wheel's target, Bells damping
    faders.push_back (std::make_unique<Fader> (proc, pBendRange, "Bend range"));
    addAndMakeVisible (*faders.back()); faders.back()->setBounds (40, 502, 190, 44);
    pickers.push_back (std::make_unique<Picker> (proc, pWheel, "Mod wheel to", look));
    addAndMakeVisible (*pickers.back()); pickers.back()->setBounds (250, 494, 190, 52);
    faders.push_back (std::make_unique<Fader> (proc, pBellDamp, "Bells damping"));
    addAndMakeVisible (*faders.back()); faders.back()->setBounds (460, 502, 200, 44);
    bellDamp = faders.back().get();

    // melody pads, degrees 1 to 10 of the mode (softer the lower you press)
    for (int d = 1; d <= 10; ++d)
    {
        auto& b = addBtn (Btn::pad, { 40 + juce::roundToInt ((d - 1) * 62.6f), 576, 56, 60 });
        b.flash = true; b.fontSize = 18.0f;
        b.text = [this, d] { return noteName (deg2midi (d)); };
        b.sub = [d] { return juce::String (d); };
        b.onDown = [this, d] (float v) { proc.postEvent (Dsp::evNoteOn, (float) d, (float) (200 + d), v); };
        b.onUp = [this, d] { proc.postEvent (Dsp::evNoteOff, (float) (200 + d)); };
        b.setTooltip ("Press near the top to play loud, near the foot to play soft.");
    }
    // the kit, 6 x 2
    for (int k = 0; k < kKit; ++k)
    {
        auto& b = addBtn (Btn::pad, { 40 + juce::roundToInt ((k % 6) * 104.4f), 670 + (k / 6) * 46, 98, 40 });
        b.flash = true; b.fontSize = 14.0f;
        b.text = [k] { return juce::String (kKitNames[k]); };
        b.onDown = [this, k] (float v) { proc.postEvent (Dsp::evDrum, (float) k, v); };
        b.setTooltip ("Press near the top to hit hard, near the foot to hit softly.");
    }
    // punch-ins, 4 x 2, held
    for (int i = 0; i < kPunch; ++i)
    {
        auto& b = addBtn (Btn::punch, { 40 + (i % 4) * 157, 786 + (i / 4) * 44, 149, 38 });
        b.flash = true; b.fontSize = 14.0f;
        b.text = [i] { return juce::String (kPunchNames[i]); };
        b.isOn = [this, i] { return view.punch[i]; };
        b.onDown = [this, i] (float) { proc.postEvent (Dsp::evPunch, (float) i, 1.0f); };
        b.onUp = [this, i] { proc.postEvent (Dsp::evPunch, (float) i, 0.0f); };
    }

    // transport
    {
        auto& play = addBtn (Btn::plain, { 684, 92, 84, 44 });
        // Free run: Play and Stop. Following the host the host plays and stops it, so this turns the pattern on or off.
        play.fontSize = 14.0f;
        play.text = [this]
        {
            const bool on = proc.getParam (pPlay) > 0.5f;
            if (proc.getParam (pSync) < 0.5f) return juce::String (on ? "Pattern on" : "Pattern off");
            return juce::String (on ? "Stop" : "Play");
        };
        play.isOn = [this] { return proc.getParam (pPlay) > 0.5f; };
        play.onClick = [this] { proc.setParamFromUi (pPlay, proc.getParam (pPlay) > 0.5f ? 0.0f : 1.0f); };
        play.setTooltip (proc.paramHelp (pPlay));
        auto& rec = addBtn (Btn::plain, { 776, 92, 92, 44 });
        rec.text = [] { return juce::String ("Record"); };
        rec.isOn = [this] { return view.rec; };
        rec.onClick = [this] { if (! view.rec) beginEdit(); proc.postEvent (Dsp::evRecord, view.rec ? 0.0f : 1.0f); };
        rec.setTooltip ("While the pattern plays, the pads and MIDI notes are written into the pattern on show, on the nearest step "
                        "(channel 10 into the drum rows, other channels into the melody as the nearest degree). A hard hit is an accent.");
        auto& clr = addBtn (Btn::plain, { 876, 92, 76, 44 });
        clr.text = [] { return juce::String ("Clear"); };
        clr.onClick = [this] { beginEdit(); proc.postEvent (Dsp::evClear, (float) seq->bank.cur); seq->bank.p[seq->bank.cur] = Pattern(); seq->repaint(); };
        clr.setTooltip ("Clears the pattern on show (Undo brings it back).");
        tempo = std::make_unique<TempoBox> (proc);
        addAndMakeVisible (*tempo);
        tempo->setBounds (960, 92, 108, 44);
        for (int k = 0; k < 2; ++k)
        {
            auto& b = addBtn (Btn::clock, { 1076 + k * 84, 92, 80, 44 });
            b.fontSize = 13.0f;
            b.text = [k] { return juce::String (kSyncs[k]); };
            b.isOn = [this, k] { return juce::roundToInt (proc.getParam (pSync)) == k; };
            b.onClick = [this, k] { proc.setParamFromUi (pSync, (float) k); };
            b.setTooltip (proc.paramHelp (pSync));
        }
    }
    // swing, drone level, key, mode, octave, drone
    faders.push_back (std::make_unique<Fader> (proc, pSwing, "Swing"));
    addAndMakeVisible (*faders.back()); faders.back()->setBounds (684, 148, 270, 44);
    faders.push_back (std::make_unique<Fader> (proc, pDroneLvl, "Drone level"));
    addAndMakeVisible (*faders.back()); faders.back()->setBounds (970, 148, 270, 44);
    const std::pair<int, juce::Rectangle<int>> picks[] = { { pKey, { 684, 202, 100, 52 } }, { pMode, { 794, 202, 156, 52 } }, { pOctave, { 960, 202, 116, 52 } } };
    for (auto& [prm, r] : picks)
    {
        pickers.push_back (std::make_unique<Picker> (proc, prm, proc.info (prm).name, look));
        addAndMakeVisible (*pickers.back()); pickers.back()->setBounds (r);
    }
    {
        auto& dr = addBtn (Btn::plain, { 1088, 220, 152, 34 });
        dr.text = [] { return juce::String ("Drone"); };
        dr.isOn = [this] { return proc.getParam (pDrone) > 0.5f; };
        dr.onClick = [this] { proc.setParamFromUi (pDrone, proc.getParam (pDrone) > 0.5f ? 0.0f : 1.0f); };
    }

    // the patterns: A to D, the chain, copy, undo and redo
    for (int i = 0; i < kPats; ++i)
    {
        auto& b = addBtn (Btn::clock, { 684 + i * 44, 290, 40, 32 });
        b.fontSize = 17.0f;
        b.text = [i] { return patName (i); };
        // the pattern on show; one waiting for the next bar blinks
        b.isOn = [this, i] { return seq->bank.cur == i || (view.queued == i && (juce::Time::getMillisecondCounter() / 250) % 2 == 0); };
        b.onClick = [this, i] { proc.postEvent (Dsp::evSelect, (float) i); };
        b.setTooltip ("Pattern " + patName (i) + ": shown and played at once when stopped, at the next bar while playing. MIDI notes 12 to 15 on channel 10 choose A to D.");
    }
    {
        auto& ch = addBtn (Btn::plain, { 864, 290, 70, 32 });
        ch.fontSize = 14.0f;
        ch.text = [] { return juce::String ("Chain"); };
        ch.isOn = [this] { return seq->bank.chainOn; };
        ch.onClick = [this] { beginEdit(); seq->bank.chainOn = ! seq->bank.chainOn; proc.postEvent (Dsp::evChain, seq->bank.chainOn ? 1.0f : 0.0f); chain->repaint(); };
        ch.setTooltip ("Plays the chain's patterns in turn, a bar each. Following the host, the chain follows the bar number, so loops and jumps land on the right pattern.");
        auto& cp = addBtn (Btn::plain, { 940, 290, 86, 32 });
        cp.fontSize = 14.0f;
        cp.text = [] { return juce::String ("Copy to"); };
        cp.setTooltip ("Copies the pattern on show over another.");
        cp.onClick = [this, &cp]
        {
            juce::PopupMenu m;
            m.addSectionHeader ("Copy pattern " + patName (seq->bank.cur) + " over");
            for (int k = 0; k < kPats; ++k) if (k != seq->bank.cur) m.addItem (k + 1, "Pattern " + patName (k));
            m.setLookAndFeel (&look);
            juce::Component::SafePointer<Window> safe (this);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&cp), [safe] (int r)
            {
                if (safe == nullptr || r <= 0) return;
                safe->beginEdit();
                const int from = safe->seq->bank.cur, to = r - 1;
                safe->seq->bank.p[to] = safe->seq->bank.p[from];
                safe->proc.postEvent (Dsp::evCopy, (float) from, (float) to);
            });
        };
        auto& un = addBtn (Btn::plain, { 1032, 290, 100, 32 });
        un.fontSize = 14.0f;
        un.text = [] { return juce::String ("Undo"); };
        un.isEnabledFn = [this] { return proc.canUndo(); };
        un.onClick = [this] { undo (false); };
        un.setTooltip ("Undoes the last pattern edit, Clear, copy or recording (Ctrl or Cmd + Z). Up to 100 steps.");
        auto& re = addBtn (Btn::plain, { 1140, 290, 100, 32 });
        re.fontSize = 14.0f;
        re.text = [] { return juce::String ("Redo"); };
        re.isEnabledFn = [this] { return proc.canRedo(); };
        re.onClick = [this] { undo (true); };
        re.setTooltip ("Redoes what Undo took back (Ctrl or Cmd + Shift + Z).");
    }

    seq = std::make_unique<SeqGrid> (proc, look);
    addAndMakeVisible (*seq);
    seq->setBounds (684, 362, 556, SeqGrid::kHeadH + 12 * 23 + 26);
    seq->beginEdit = [this] { beginEdit(); };
    seq->noteOf = [this] (int d) { return deg2midi (d); };
    seq->setTooltip ("Click a cell to set it; drag along a row. Right-click a drum cell for an accent. "
                     "A melody cell: click to step through the degrees (shift: back), drag up or down, use the wheel, or right-click for the list.");
    chain = std::make_unique<ChainRow> (proc, look);
    addAndMakeVisible (*chain);
    chain->setBounds (684, 330, 556, 24);
    chain->bank = &seq->bank;
    chain->beginEdit = [this] { beginEdit(); };
    chain->setTooltip ("The chain's slots: click to step through A to D and empty (shift: back), or right-click.");

    // effects and mix, 5 x 2
    const std::pair<int, const char*> fx[] = { { pReverb, "Reverb" }, { pSize, "Size" }, { pEcho, "Echo" }, { pRepeats, "Repeats" }, { pConsort, "Consort" },
                                               { pDrive, "Drive" }, { pKitPitch, "Kit pitch" }, { pKitDecay, "Kit decay" }, { pKitLevel, "Kit level" }, { pVolume, "Volume" } };
    for (int i = 0; i < 10; ++i)
    {
        faders.push_back (std::make_unique<Fader> (proc, fx[i].first, fx[i].second));
        addAndMakeVisible (*faders.back());
        faders.back()->setBounds (684 + juce::roundToInt ((i % 5) * 113.6f), 714 + (i / 5) * 54, 101, 44);
    }

    // drag out: the pattern as MIDI, the stems
    midiOut = std::make_unique<DragOut>();
    addAndMakeVisible (*midiOut);
    midiOut->setBounds (684, 846, 120, 36);
    midiOut->text = [this] { return juce::String (seq->bank.chainOn && seq->bank.chainLen() > 0 ? "Drag chain MIDI" : "Drag MIDI"); };
    midiOut->files = [this]
    {
        const auto f = proc.writeMidi (view.bpm);
        return f.existsAsFile() ? juce::StringArray (f.getFullPathName()) : juce::StringArray();
    };
    midiOut->folder = [] { return GurdyProcessor::exportFolder(); };
    midiOut->setTooltip ("Drag the pattern on show (or the chain, if it is on) to a MIDI track: the melody on channel 1 in the key set now, "
                         "the kit on channel 10 from note 36 (as Gurdy plays it), accents at velocity 127, swing included.");
    {
        auto& bars = addBtn (Btn::plain, { 808, 846, 84, 36 });
        bars.fontSize = 14.0f;
        bars.text = [this] { return juce::String (stemBars) + (stemBars == 1 ? " bar" : " bars"); };
        bars.onClick = [this] { stemBars = stemBars >= 8 ? 1 : stemBars * 2; };
        bars.setTooltip ("How long the stems are: 1, 2, 4 or 8 bars (click to change).");
        auto& tp = addBtn (Btn::plain, { 896, 846, 130, 36 });
        tp.fontSize = 13.0f;
        tp.text = [this] { return (stemHostTempo ? "Host tempo " : "Tempo ") + juce::String (juce::roundToInt (stemBpm())); };
        tp.onClick = [this] { stemHostTempo = ! stemHostTempo; };
        tp.setTooltip ("The stems' tempo: the host's (as last seen) or the Tempo control's (click to change).");
        auto& rn = addBtn (Btn::plain, { 1030, 846, 110, 36 });
        rn.fontSize = 14.0f;
        rn.text = [this]
        {
            if (proc.stemState() == GurdyProcessor::StemState::running) return "Stop " + juce::String (juce::roundToInt (proc.stemProgress() * 100.0f)) + " %";
            return juce::String ("Render stems");
        };
        rn.isOn = [this] { return proc.stemState() == GurdyProcessor::StemState::running; };
        rn.onClick = [this]
        {
            if (proc.stemState() == GurdyProcessor::StemState::running) proc.cancelStems();
            else proc.startStems (stemBars, stemBpm());
        };
        rn.setTooltip ("Renders the patterns (the chain, if it is on) offline, in the background, as five stereo stems: "
                       "the full mix, drums, melody, drone and the effect returns, looped so the tails wrap round. The pads and punch-ins are left out.");
    }
    stemsOut = std::make_unique<DragOut>();
    addAndMakeVisible (*stemsOut);
    stemsOut->setBounds (1144, 846, 96, 36);
    stemsOut->ready = [this] { return proc.stemState() == GurdyProcessor::StemState::done && proc.stemFiles().size() > 0; };
    stemsOut->text = [this]
    {
        if (proc.stemState() == GurdyProcessor::StemState::failed) return juce::String ("Failed");
        return juce::String ("Drag stems");
    };
    stemsOut->files = [this] { return proc.stemFiles(); };
    stemsOut->folder = [] { return GurdyProcessor::exportFolder(); };
    stemsOut->setTooltip ("Drag the five rendered stems onto your tracks.");

    // the grid shows the engine's patterns from the start, even before the audio runs
    lastEngineBank = proc.bankSnapshot();
    seq->bank = lastEngineBank; view.bank = lastEngineBank;

    startTimerHz (30);
    timerCallback();
}

Window::~Window()
{
    stopTimer();
    releaseAll();   // a held pad or punch-in never sticks when the window closes
    setLookAndFeel (nullptr);
}

void Window::visibilityChanged()
{
    if (! isShowing()) releaseAll();
}

bool Window::keyPressed (const juce::KeyPress& k)
{
    if (! k.getModifiers().isCommandDown()) return false;
    const int ch = juce::CharacterFunctions::toLowerCase (k.getTextCharacter() != 0 ? k.getTextCharacter() : (juce::juce_wchar) k.getKeyCode());
    if (ch == 'z') { undo (k.getModifiers().isShiftDown()); return true; }
    if (ch == 'y') { undo (true); return true; }
    return false;
}

void Window::presetMenu()
{
    juce::PopupMenu m;
    const int cur = proc.getPresetIndex(), nf = proc.numFactoryPresets(), n = proc.numPresets();
    m.addSectionHeader ("Factory");
    for (int i = 0; i < nf; ++i) m.addItem (i + 1, proc.presetName (i), true, i == cur);
    if (n > nf)
    {
        m.addSectionHeader ("Your presets");
        for (int i = nf; i < n; ++i) m.addItem (i + 1, proc.presetName (i), true, i == cur);
    }
    m.addSeparator();
    const bool onUser = proc.isUserPreset (cur);
    m.addItem (100001, "Save as new preset (with the patterns)...");
    if (onUser)
    {
        m.addItem (100002, "Save over \"" + proc.presetName (cur) + "\"");
        m.addItem (100003, "Delete \"" + proc.presetName (cur) + "\"...");
    }
    m.addItem (100004, "Show presets folder");
    m.setLookAndFeel (&look);
    juce::Component::SafePointer<Window> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (presetArea)), [safe, cur] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        auto& pr = safe->proc;
        if (r == 100001) safe->askName();
        else if (r == 100002) { pr.saveUserPreset (pr.presetName (cur)); safe->repaint(); }
        else if (r == 100003)
        {
            auto* w = new juce::AlertWindow ("Delete preset", "Delete \"" + pr.presetName (cur) + "\"? This can't be undone.", juce::MessageBoxIconType::NoIcon, safe.getComponent());
            w->setLookAndFeel (&safe->look);
            w->addButton ("Delete", 1, juce::KeyPress (juce::KeyPress::returnKey));
            w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
            w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, cur] (int res)
            {
                if (safe != nullptr && res == 1) { safe->proc.deleteUserPreset (cur); safe->repaint(); }
            }), true);
        }
        else if (r == 100004) { auto f = pr.userPresetFolder(); f.createDirectory(); f.startAsProcess(); }
        else safe->presetChosen (r - 1);
    });
}

void Window::askName()
{
    auto* w = new juce::AlertWindow ("Save preset", "Name your preset. It keeps the sound and all four patterns with the chain.", juce::MessageBoxIconType::NoIcon, this);
    w->setLookAndFeel (&look);
    const int cur = proc.getPresetIndex();
    w->addTextEditor ("name", proc.isUserPreset (cur) ? proc.presetName (cur) : juce::String ("My ") + proc.presetName (juce::jmax (0, cur)));
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<Window> (this), w] (int r)
    {
        if (safe == nullptr || r != 1) return;
        const auto name = w->getTextEditorContents ("name").trim();
        if (name.isEmpty()) return;
        if (! safe->proc.saveUserPreset (name))
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Couldn't save",
                                                    "The preset couldn't be written to " + safe->proc.userPresetFolder().getFullPathName());
        safe->repaint();
    }), true);
}

void Window::presetChosen (int index)
{
    // A preset that would replace patterns with your edits in them asks first: replace them, or keep them and take
    // only the preset's sound. (A factory preset sets the pattern on show; a user preset all four.)
    const bool user = proc.isUserPreset (index);
    const std::uint8_t mask = user ? (std::uint8_t) 0x0f : (std::uint8_t) (1u << seq->bank.cur);
    const bool sets = proc.presetSetsPattern (index);
    if (! sets || (view.edited & mask) == 0)
    {
        if (sets) beginEdit();   // Undo brings the patterns back
        proc.applyPreset (index);
        return;
    }
    juce::PopupMenu m;
    m.addSectionHeader (user ? juce::String ("Your patterns have edits") : "Pattern " + patName (seq->bank.cur) + " has your edits");
    m.addItem (1, user ? juce::String ("Load the preset's patterns") : juce::String ("Load the preset's pattern"));
    m.addItem (2, "Keep my patterns, load the sound only");
    m.addItem (3, "Cancel");
    m.setLookAndFeel (&look);
    juce::Component::SafePointer<Window> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (presetArea)), [safe, index] (int r)
    {
        if (safe == nullptr) return;
        if (r == 1) { safe->beginEdit(); safe->proc.applyPreset (index); }   // (Undo brings the patterns back)
        else if (r == 2) safe->proc.applyPresetKeepingPattern (index);
    });
}

void Window::mouseUp (const juce::MouseEvent& e)
{
    if (presetArea.contains (e.getPosition())) presetMenu();
}

void Window::timerCallback()
{
    // a pad or punch-in held while the mouse button is up (the window lost the mouse): let go
    if (! juce::ModifierKeys::getCurrentModifiersRealtime().isAnyMouseButtonDown())
        for (auto& b : btns) if (b->isHeld()) b->releaseIfHeld();

    if (proc.copyView (view))
    {
        // the engine's patterns replace what is drawn only when the engine changed them (a preset, a restore, a
        // recorded hit, a pattern change, or this window's own edits arriving), so an edit never flickers back
        if (! sameBank (view.bank, lastEngineBank))
        {
            lastEngineBank = view.bank;
            seq->bank = view.bank; seq->repaint(); chain->repaint();
        }
        if (seq->step != view.step) { seq->step = view.step; seq->repaint(); }
        const int cp = view.running && view.bank.chainOn ? view.chainPos : -1;
        if (chain->playing != cp) { chain->playing = cp; chain->repaint(); }
    }
    display->playOn = proc.getParam (pPlay) > 0.5f;
    display->repaint();

    const int inst = juce::jlimit (0, kInst - 1, juce::roundToInt (proc.getParam (pInst)));
    if (inst != shownInst)
    {
        for (int k = 0; k < kInst; ++k) for (auto* f : macro[k]) f->setVisible (k == inst);
        shownInst = inst;
        repaint (40, 352, 620, 66);
    }
    bellDamp->setAlpha (inst == 7 ? 1.0f : 0.5f);
    for (auto& b : btns) b->refresh();
    for (auto& f : faders) if (f->isVisible()) f->refresh();
    for (auto& pk : pickers) pk->refresh();
    tempo->refresh (proc.getParam (pSync) < 0.5f, view.hostBpm);
    midiOut->repaint(); stemsOut->repaint();

    const int pi = proc.getPresetIndex(); const bool ed = proc.presetIsEdited();
    if (pi != lastPreset || ed != lastEdited) { lastPreset = pi; lastEdited = ed; repaint (presetArea.expanded (4)); }
}

void Window::paint (juce::Graphics& g)
{
    grimoire::background (g, getLocalBounds().toFloat());

    // header
    grimoire::title (g, "Gurdy", "", juce::Rectangle<float> (40.0f, 12.0f, 200.0f, 52.0f), 44.0f);
    g.setColour (c::muted); g.setFont (grimoire::italic (16.0f));
    g.drawText ("A medieval groovebox where every sound is synthesized: lute, hurdy-gurdy, reeds, chant, bells and battle drums.",
                206, 22, 640, 36, juce::Justification::centredLeft, true);
    {
        // the preset bar
        const auto r = presetArea.toFloat();
        box (g, r, c::bg, c::line);
        const int i = proc.getPresetIndex();
        g.setFont (disp (13.0f)); g.setColour (c::muted);
        g.drawText ("Preset", presetArea.getX() + 16, presetArea.getY(), 70, presetArea.getHeight(), juce::Justification::centredLeft, false);
        g.setFont (disp (18.0f)); g.setColour (c::fg);
        g.drawText ((i >= 0 ? proc.presetName (i) : juce::String ("Your own")) + (proc.presetIsEdited() ? " *" : ""),
                    presetArea.getX() + 84, presetArea.getY(), presetArea.getWidth() - 120, presetArea.getHeight(), juce::Justification::centredLeft, true);
        juce::Path tri; const float cx = r.getRight() - 20.0f, cy = r.getCentreY();
        tri.addTriangle (cx - 6.0f, cy - 3.0f, cx + 6.0f, cy - 3.0f, cx, cy + 4.0f);
        g.setColour (c::accent); g.fillPath (tri);
    }

    // the two panels: the instrument on the left, the pattern and mix on the right
    grimoire::panel (g, juce::Rectangle<float> (16.0f, 74.0f, 656.0f, 854.0f), c::kRadius);
    grimoire::panel (g, juce::Rectangle<float> (676.0f, 74.0f, 588.0f, 854.0f), c::kRadius);

    auto lab = [&g] (const juce::String& t, int x, int y, int w) { grimoire::heading (g, t, (float) x, (float) y, (float) w); };
    const int inst = juce::jlimit (0, kInst - 1, juce::roundToInt (proc.getParam (pInst)));
    lab ("Instrument", 40, 250, 620);
    g.setColour (c::muted); g.setFont (grimoire::italic (14.0f));
    g.drawFittedText (kInstHow[inst], 40, 358, 620, 36, juce::Justification::topLeft, 2, 0.9f);
    lab ("Shape the " + lower (kInstNames[inst]), 40, 400, 620);
    lab ("Playing", 40, 476, 620);
    lab ("Melody, locked to the mode", 40, 556, 620);
    lab ("Percussion and foley", 40, 650, 620);
    lab ("Hold for punch-in effects", 40, 766, 620);
    g.setColour (c::muted); g.setFont (grimoire::italic (13.0f));
    g.drawFittedText ("MIDI: channel 10 plays the kit from note 36 (the twelve pads, again every octave; 35 to 32 are General MIDI's kick, bell and clicks), "
                      "notes 24 to 31 hold the punch-ins and 12 to 15 choose pattern A to D. Every other channel plays the instrument, with pitch bend, "
                      "the mod wheel and the sustain pedal.",
                      40, 876, 620, 48, juce::Justification::topLeft, 3, 0.9f);

    lab ("Patterns", 684, 270, 556);
    lab ("Effects and mix", 684, 694, 556);
    lab ("Drag out", 684, 826, 556);
    g.setColour (c::muted); g.setFont (grimoire::italic (13.0f));
    g.drawFittedText ("Stems: the mix, drums, melody, drone and effect returns, each a stereo file, rendered in the background. "
                      "Gurdy has no separate outputs.", 684, 888, 556, 36, juce::Justification::topLeft, 2, 0.9f);

    grimoire::credit (g, juce::Rectangle<float> (16.0f, 934.0f, 1248.0f, 18.0f), c::muted, juce::Justification::centred);
}
