#include "ForgedEditor.h"
#include <cmath>

using namespace fgd;
using namespace fgd::ui;

juce::AudioProcessorEditor* ForgedTraits::createEditor (sk::SkProcessorBase& p)
{
    auto content = std::make_unique<Window> (static_cast<ForgedProcessor&> (p));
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
        return juce::String (n[((m % 12) + 12) % 12]) + juce::String (m / 12 - 2);   // C3 = 60, so note 36 is C1
    }

    const juce::String deg = juce::String (juce::CharPointer_UTF8 ("\xc2\xb0"));

    // each generator type's colour on the ring and the type row
    juce::Colour typeColour (int t)
    {
        switch (t) { case tStrike: return c::accent; case tSwing: return c::fg; case tBrass: return c::accent3; default: return c::accent2; }
    }

    // the speakers of each output, in kit slot order L R C LFE Ls Rs Lsr Rsr (degrees, 0 = front, + = right; -999 = none)
    constexpr float kSpk[3][8] = { { -30, 30, -999, -999, -999, -999, -999, -999 },
                                   { -30, 30, 0, -999, -110, 110, -999, -999 },
                                   { -30, 30, 0, -999, -90, 90, -150, 150 } };
    const char* const kSpkName[8] = { "L", "R", "C", "LFE", "Ls", "Rs", "Lsr", "Rsr" };
    const char* const kFmtName[3] = { "Stereo", "5.1", "7.1" };

    juce::String takesText (const Pad& P)
    {
        if (P.takes <= 0) return "Takes: new every hit";
        if (P.takes == 1) return "Takes: the same every hit";
        return "Takes: cycle " + juce::String (P.takes);
    }

    juce::String beatsText (double b)
    {
        // quarter notes: 1/16 = 0.25, 1/8 = 0.5, a dotted 1/8 = 0.75 ...
        if (std::abs (b - std::round (b)) < 1e-6) return juce::String ((int) std::round (b)) + (std::abs (b - 1.0) < 1e-6 ? " beat" : " beats");
        return juce::String (b, 2) + " beats";
    }

    // where renders go: one folder per render inside the house's render folder; folders that were dragged out are kept
    juce::File renderRoot() { return sk::render::renderFolder ("Forged"); }
    void pruneRenderFolders (int keep)
    {
        auto dirs = renderRoot().findChildFiles (juce::File::findDirectories, false);
        std::sort (dirs.begin(), dirs.end(), [] (const juce::File& a, const juce::File& b) { return a.getLastModificationTime() > b.getLastModificationTime(); });
        int n = 0;
        for (auto& d : dirs)
        {
            if (d.getChildFile (".kept").existsAsFile()) continue;   // a DAW may still read these files
            if (++n > keep) d.deleteRecursively();
        }
    }
}

//==============================================================================
Look::Look()
{
    setColour (juce::PopupMenu::backgroundColourId, c::raised);
    setColour (juce::PopupMenu::textColourId, c::fg);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, c::accent.withAlpha (0.25f));
    setColour (juce::PopupMenu::highlightedTextColourId, c::fg);
    setColour (juce::TooltipWindow::backgroundColourId, c::raised);
    setColour (juce::TooltipWindow::textColourId, c::fg);
    setColour (juce::TooltipWindow::outlineColourId, c::line);
    setColour (juce::Label::textColourId, c::accent);
    setColour (juce::Label::textWhenEditingColourId, c::fg);
    setColour (juce::Label::backgroundWhenEditingColourId, c::bg);
    setColour (juce::Label::outlineWhenEditingColourId, c::accent);
    setColour (juce::TextEditor::highlightColourId, c::accent.withAlpha (0.35f));
    setColour (juce::TextEditor::highlightedTextColourId, c::fg);
    setColour (juce::CaretComponent::caretColourId, c::accent);
}

juce::Font Look::getPopupMenuFont() { return body (15.0f); }
juce::Font Look::getLabelFont (juce::Label&) { return disp (24.0f); }

void Look::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider& s)
{
    // a hairline track, the value in ember, and a diamond thumb
    const float cy = (float) y + (float) h * 0.5f;
    g.setColour (c::line);
    g.fillRect ((float) x, cy - 1.0f, (float) w, 2.0f);
    g.setColour (c::accent);
    const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
    const float zero = bipolar ? (float) x + (float) w * (float) (-s.getMinimum() / (s.getMaximum() - s.getMinimum())) : (float) x;
    g.fillRect (std::min (zero, pos), cy - 1.0f, std::abs (pos - zero), 2.0f);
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
    if ((style == small || style == mode) && text && text().isEmpty()) return;   // an unused mode slot draws nothing
    const auto r = getLocalBounds().toFloat();
    const bool on = (isOn && isOn()) || held;
    const bool dim = isDim && isDim();
    const bool hover = isMouseOver();
    const float gl = glowAmt ? glowAmt() : 0.0f;
    juce::Colour tc = c::fg, sc = c::muted;
    switch (style)
    {
        case plain: case small:
            if (on) { box (g, r, hover ? c::accentHi : c::accent, juce::Colours::transparentBlack); tc = c::ink; sc = c::ink.withAlpha (0.7f); }
            else box (g, r, hover ? c::accent.withAlpha (0.18f) : juce::Colours::transparentBlack, c::accent.withAlpha (dim ? 0.3f : (hover ? 1.0f : 0.75f)));
            if (dim && ! on) { tc = c::muted; }
            break;
        case tab:
            if (on) { box (g, r, c::glow, c::accent); }
            else box (g, r, hover ? c::glow : c::bg, dim ? c::line.withAlpha (0.6f) : c::line);
            if (dim) { tc = c::muted; sc = c::muted.withAlpha (0.6f); }
            break;
        case type:
        {
            // the generator types: a heavy block in the type's own colour, the chosen one filled
            const auto col = tint ? tint() : c::accent;
            if (on) { box (g, r, col, juce::Colours::transparentBlack); tc = c::ink; }
            else { box (g, r, hover ? col.withAlpha (0.16f) : c::bg, col.withAlpha (0.55f)); g.setColour (col); g.fillRect (r.getX() + 1.0f, r.getBottom() - 4.0f, r.getWidth() - 2.0f, 3.0f); }
            g.setColour (tc); g.setFont (disp (fontSize));
            g.drawFittedText (text ? text() : juce::String(), getLocalBounds().reduced (4, 2), juce::Justification::centred, 1, 0.8f);
            return;
        }
        case mode:
        {
            // the modes: plain text in the body face, an ember underline under the chosen one
            g.setColour (on ? c::accent : (hover ? c::fg : c::muted));
            g.setFont (grimoire::italic (fontSize));
            g.drawFittedText (text ? text() : juce::String(), getLocalBounds().reduced (2, 0).withTrimmedBottom (4), juce::Justification::centred, 1, 0.8f);
            if (on) { g.setColour (c::accent); g.fillRect (r.getCentreX() - r.getWidth() * 0.3f, r.getBottom() - 3.0f, r.getWidth() * 0.6f, 2.0f); }
            else if (hover) { g.setColour (c::line); g.fillRect (r.getCentreX() - r.getWidth() * 0.3f, r.getBottom() - 3.0f, r.getWidth() * 0.6f, 1.0f); }
            return;
        }
        case toggle:
        {
            const auto sq = juce::Rectangle<float> (14.0f, 14.0f).withCentre ({ r.getX() + 10.0f, r.getCentreY() });
            box (g, sq, on ? c::accent : c::bg, on ? c::accent : (hover ? c::accentHi : c::line.brighter (0.4f)));
            if (on) { g.setColour (c::ink); g.fillRect (sq.reduced (4.0f)); }
            g.setColour (dim ? c::muted : (on ? c::fg : (hover ? c::fg : c::muted)));
            g.setFont (disp (fontSize));
            g.drawFittedText (text ? text() : juce::String(), getLocalBounds().withTrimmedLeft (22), juce::Justification::centredLeft, 1, 0.8f);
            return;
        }
        case pad:
        {
            // a pad: soot with a hairline, old gold when chosen, lit by each hit
            const auto fill = c::bg.interpolatedWith (c::accent2, juce::jlimit (0.0f, 1.0f, gl) * 0.85f);
            box (g, r, hover && gl < 0.05f ? c::glow : fill, on ? c::accent2 : (hover ? c::accent2.withAlpha (0.7f) : c::line));
            if (on) { g.setColour (c::accent2); g.drawRoundedRectangle (r.reduced (1.5f), c::kRadius, 1.5f); }
            if (gl > 0.5f) { tc = c::ink; sc = c::ink.withAlpha (0.7f); }
            g.setColour (sc); g.setFont (body (12.0f));
            g.drawText (sub ? sub() : juce::String(), getLocalBounds().reduced (7, 4), juce::Justification::topRight, false);
            g.setColour (tc); g.setFont (disp (fontSize));
            g.drawFittedText (text ? text() : juce::String(), getLocalBounds().reduced (7, 6).withTrimmedTop (12), juce::Justification::bottomLeft, 2, 0.85f);
            return;
        }
    }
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
        g.drawText (t, 2, mid - 19, getWidth() - 4, 20, juce::Justification::centredBottom, false);
        g.setColour (sc); g.setFont (body (12.5f));
        g.drawText (s, 2, mid + 1, getWidth() - 4, 17, juce::Justification::centredTop, false);
    }
}

void Btn::mouseDown (const juce::MouseEvent&)
{
    held = style == plain || style == small || style == pad;
    if (onDown) onDown();
    repaint();
}

void Btn::mouseUp (const juce::MouseEvent& e)
{
    held = false;
    if (onClick && getLocalBounds().contains (e.getPosition())) onClick();
    repaint();
}

void Btn::refresh()
{
    const bool on = isOn && isOn(), dim = isDim && isDim();
    const float gl = glowAmt ? glowAmt() : 0.0f;
    const auto t = text ? text() : juce::String(), s = sub ? sub() : juce::String();
    if (on != lastOn || dim != lastDim || std::abs (gl - lastGlow) > 0.02f || t != lastText || s != lastSub)
    { lastOn = on; lastDim = dim; lastGlow = gl; lastText = t; lastSub = s; repaint(); }
}

//==============================================================================
Fader::Fader (ForgedProcessor& p, int prm, const juce::String& l) : proc (p), param (prm), label (l)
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
    g.drawText (juce::String (juce::roundToInt (proc.getParam (param))), getWidth() - 40, 0, 40, 16, juce::Justification::centredRight, false);
}

void Fader::refresh()
{
    const float v = proc.getParam (param);
    if (std::abs (v - last) > 1.0e-4f) { last = v; repaint (0, 0, getWidth(), 16); }
}

//==============================================================================
PadFader::PadFader (double lo, double hi, double def, double step)
{
    slider.setSliderStyle (juce::Slider::LinearHorizontal);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRange (lo, hi, step);
    slider.setDoubleClickReturnValue (true, def);
    slider.onDragStart = [this] { dragging = true; firstOfDrag = true; };
    slider.onDragEnd = [this] { dragging = false; };
    slider.onValueChange = [this]
    {
        repaint (0, 0, getWidth(), 16);
        if (quiet || ! onChange) return;
        const bool newStep = ! dragging || firstOfDrag;   // a drag is one undo step
        firstOfDrag = false;
        onChange (slider.getValue(), newStep);
    };
    addAndMakeVisible (slider);
}

void PadFader::resized() { slider.setBounds (0, 16, getWidth(), getHeight() - 16); }

void PadFader::setRange (double lo, double hi, double def, double step)
{
    if (slider.getMinimum() == lo && slider.getMaximum() == hi && slider.getInterval() == step) return;
    quiet = true;
    slider.setRange (lo, hi, step);
    slider.setDoubleClickReturnValue (true, def);
    quiet = false;
}

void PadFader::set (const juce::String& l, double v, const juce::String& help)
{
    quiet = true; slider.setValue (v, juce::dontSendNotification); quiet = false;
    if (l != label) { label = l; }
    setTooltip (help); slider.setTooltip (help);
    repaint();
}

void PadFader::paint (juce::Graphics& g)
{
    const auto v = format ? format (slider.getValue()) : juce::String (juce::roundToInt (slider.getValue()));
    g.setFont (body (14.0f));
    const int vw = juce::jmax (30, (int) std::ceil (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), v)) + 2);
    g.setColour (c::fg);
    g.drawText (v, getWidth() - vw, 0, vw, 16, juce::Justification::centredRight, false);
    g.setFont (disp (14.0f));
    g.setColour (c::muted);
    g.drawText (label, 0, 0, getWidth() - vw - 4, 16, juce::Justification::centredLeft, true);
}

//==============================================================================
void Ring::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    box (g, r, c::bg, c::line);
    const int fmt = juce::jlimit (0, 2, view.v.fmt);
    const float cx = r.getCentreX(), cy = r.getY() + 20.0f + (r.getHeight() - 70.0f) * 0.5f;
    const float rad = juce::jmin (r.getWidth(), r.getHeight() - 70.0f) * 0.5f - 22.0f;

    // the ring and the listener
    g.setColour (c::line);
    g.drawEllipse (cx - rad, cy - rad, rad * 2.0f, rad * 2.0f, 1.0f);
    g.drawEllipse (cx - rad * 0.5f, cy - rad * 0.5f, rad, rad, 1.0f);
    juce::Path head; head.addTriangle (cx, cy - 9.0f, cx - 6.0f, cy + 5.0f, cx + 6.0f, cy + 5.0f);
    g.setColour (c::muted); g.fillPath (head);

    auto at = [&] (float az, float rr) { const float a = juce::degreesToRadians (az); return juce::Point<float> (cx + std::sin (a) * rr, cy - std::cos (a) * rr); };

    // the speakers, lit by their level (folded to stereo: only L and R carry sound)
    for (int k = 0; k < 8; ++k)
    {
        if (kSpk[fmt][k] < -900.0f) continue;
        const auto p = at (kSpk[fmt][k], rad);
        const float lv = juce::jlimit (0.0f, 1.0f, std::sqrt (view.v.peak[k]));
        const auto sq = juce::Rectangle<float> (16.0f, 16.0f).withCentre (p);
        box (g, sq, c::bg.interpolatedWith (c::accent, lv), lv > 0.02f ? c::accent : c::line);
        g.setColour (c::muted); g.setFont (body (11.5f));
        const auto lp = at (kSpk[fmt][k], rad + 17.0f);
        g.drawText (kSpkName[k], juce::Rectangle<float> (34.0f, 14.0f).withCentre (lp), juce::Justification::centred, false);
    }

    // every sounding layer
    for (int i = 0; i < view.v.nDots; ++i)
    {
        const float lv = juce::jlimit (0.0f, 1.0f, view.v.dotLvl[i]);
        const auto p = at (view.v.dotAz[i], rad * 0.78f);
        const float s = 5.0f + 9.0f * lv;
        g.setColour (typeColour (view.v.dotType[i]).withAlpha (0.35f + 0.65f * lv));
        g.fillEllipse (juce::Rectangle<float> (s, s).withCentre (p));
    }

    // the sub and the limiter
    const float by = r.getBottom() - 42.0f;
    const float lfe = fmt > 0 ? juce::jlimit (0.0f, 1.0f, std::sqrt (view.v.peak[3])) : 0.0f;
    g.setColour (c::muted); g.setFont (disp (13.0f));
    g.drawText (fmt > 0 ? (folded ? "LFE (folded out)" : "LFE") : "LFE (none)", (int) r.getX() + 14, (int) by, 120, 14, juce::Justification::centredLeft, false);
    box (g, { r.getX() + 14.0f, by + 18.0f, 150.0f, 6.0f }, c::bg, c::line);
    g.setColour (c::accent2); g.fillRect (r.getX() + 14.0f, by + 18.0f, 150.0f * lfe, 6.0f);
    const float grDb = view.v.gr > 0.0f ? 20.0f * std::log10 (view.v.gr) : -24.0f;
    g.setColour (c::muted);
    g.drawText ("Limiter", (int) r.getRight() - 164, (int) by, 80, 14, juce::Justification::centredLeft, false);
    g.setFont (body (13.0f)); g.setColour (c::fg);
    g.drawText (juce::String (grDb, 1) + " dB", (int) r.getRight() - 90, (int) by, 76, 14, juce::Justification::centredRight, false);
    box (g, { r.getRight() - 164.0f, by + 18.0f, 150.0f, 6.0f }, c::bg, c::line);
    g.setColour (c::accent3); g.fillRect (r.getRight() - 14.0f - 150.0f * juce::jlimit (0.0f, 1.0f, -grDb / 12.0f), by + 18.0f, 150.0f * juce::jlimit (0.0f, 1.0f, -grDb / 12.0f), 6.0f);

    g.setColour (c::muted); g.setFont (grimoire::italic (13.0f));
    const juce::String how = fmt > 0 && folded ? juce::String (kFmtName[fmt]) + ", folded to stereo" : juce::String (kFmtName[fmt]) + ", following the track";
    g.drawText (how, (int) r.getX() + 14, (int) r.getY() + 8, 220, 16, juce::Justification::centredLeft, false);
    g.drawText (juce::String (view.v.voices) + (view.v.voices == 1 ? " layer sounding" : " layers sounding"), (int) r.getRight() - 174, (int) r.getY() + 8, 160, 16, juce::Justification::centredRight, false);
}

//==============================================================================
RenderChip::RenderChip()
{
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    setTooltip ("Drag this onto a track in your DAW: every file of the newest render goes at once. Right-click to save a copy or open the folder.");
}

void RenderChip::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    const auto list = files ? files() : juce::StringArray();
    const bool ready = ! list.isEmpty(), isBusy = busy && busy();
    const bool hot = dragging || (ready && isMouseOver());
    box (g, r, hot ? c::glow : c::bg, ready ? (hot ? c::accentHi : c::accent2) : c::line);
    // a rolled scroll
    const float sx = r.getX() + 12.0f, sy = r.getCentreY() - 9.0f;
    g.setColour (c::accent2.withAlpha (ready ? 0.9f : 0.35f));
    g.fillRect (sx + 3.0f, sy + 2.0f, 13.0f, 14.0f);
    g.setColour (ready ? c::accent : c::line);
    g.fillRect (sx, sy, 3.5f, 18.0f); g.fillRect (sx + 15.5f, sy, 3.5f, 18.0f);
    g.setColour (c::bg.withAlpha (0.6f));
    for (int i = 0; i < 3; ++i) g.fillRect (sx + 6.0f, sy + 6.0f + 2.5f * (float) i, 7.0f, 1.0f);
    juce::String t;
    if (isBusy) t = "Rendering...";
    else if (ready) t = "Drag to your DAW: " + juce::String (list.size()) + (list.size() == 1 ? " file" : " files");
    else t = "Nothing rendered yet";
    g.setColour (ready || isBusy ? c::fg : c::muted);
    g.setFont (disp (14.5f));
    g.drawFittedText (t, getLocalBounds().withTrimmedLeft (42).reduced (4, 0), juce::Justification::centredLeft, 1, 0.8f);
}

void RenderChip::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) showMenu();
}

void RenderChip::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.mods.isPopupMenu() || e.getDistanceFromDragStart() < 5 || ! files) return;
    juce::StringArray list;
    for (const auto& f : files()) if (juce::File (f).existsAsFile()) list.add (f);
    if (list.isEmpty()) return;
    dragging = true;
    repaint();
    if (onDragged) onDragged();
    juce::DragAndDropContainer::performExternalDragDropOfFiles (list, false, this,
        [safe = juce::Component::SafePointer<RenderChip> (this)] { if (safe != nullptr) { safe->dragging = false; safe->repaint(); } });
}

void RenderChip::showMenu()
{
    const auto list = files ? files() : juce::StringArray();
    juce::PopupMenu m;
    m.setLookAndFeel (&getLookAndFeel());
    m.addItem (1, "Save copies in a folder...", ! list.isEmpty());
    m.addItem (2, "Show the files", ! list.isEmpty());
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe = juce::Component::SafePointer<RenderChip> (this), list] (int r)
    {
        if (safe == nullptr || r == 0 || list.isEmpty()) return;
        if (r == 2) { juce::File (list[0]).revealToUser(); return; }
        if (safe->onDragged) safe->onDragged();
        safe->chooser = std::make_unique<juce::FileChooser> ("Choose a folder for the render", juce::File::getSpecialLocation (juce::File::userDesktopDirectory));
        safe->chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [list] (const juce::FileChooser& fc)
        {
            const auto dir = fc.getResult();
            if (! dir.isDirectory()) return;
            for (const auto& f : list) { const juce::File src (f); src.copyFileTo (dir.getNonexistentChildFile (src.getFileNameWithoutExtension(), ".wav", false)); }
        });
    });
}

//==============================================================================
Btn& Window::addBtn (Btn::Style s, juce::Rectangle<int> r)
{
    btns.push_back (std::make_unique<Btn> (s));
    addAndMakeVisible (*btns.back());
    btns.back()->setBounds (r);
    return *btns.back();
}

Window::Window (ForgedProcessor& p) : proc (p)
{
    setLookAndFeel (&look);
    setSize (kW, kH);
    setWantsKeyboardFocus (true);
    bank = dsp().uiBank(); seenRev = dsp().uiRev();

    // ---------------------------------------------------------------- the pads
    for (int i = 0; i < kPads; ++i)
    {
        auto& b = addBtn (Btn::pad, { 40 + (i % 4) * 95, 112 + (i / 4) * 72, 87, 64 });
        b.fontSize = 14.0f;
        b.text = [this, i] { return juce::String::fromUTF8 (bank.pads[i].name); };
        b.sub = [this, i]
        {
            const auto& P = bank.pads[i];
            return noteName (36 + i) + (P.choke > 0 ? "  C" + juce::String (P.choke) : juce::String());
        };
        b.isOn = [this, i] { return sel == i; };
        b.glowAmt = [this, i]
        {
            if (flashPad != i) return 0.0f;
            return (float) juce::jlimit (0.0, 1.0, (flashUntil - juce::Time::getMillisecondCounterHiRes()) / 260.0);
        };
        b.onDown = [this, i] { proc.postEvent (Dsp::evPlay, (float) i, 0.9f); selectPad (i); };
        b.setTooltip ("Click to play and edit this pad. MIDI note " + juce::String (36 + i) + " plays it too.");
    }
    ring = std::make_unique<Ring> (view);
    addAndMakeVisible (*ring);
    ring->setBounds (40, 418, 372, 290);
    {
        auto& s = addBtn (Btn::plain, { 40, 722, 118, 36 });
        s.text = [] { return juce::String ("Silence all"); };
        s.onClick = [this] { proc.postEvent (Dsp::evPanic); };
        s.setTooltip ("Stops every sound at once, tails and all.");
        auto& u = addBtn (Btn::plain, { 166, 722, 74, 36 });
        u.text = [] { return juce::String ("Undo"); };
        u.isDim = [this] { return ! dsp().canUndo(); };
        u.onClick = [this] { undo (true); };
        u.setTooltip ("Takes back the last change to the pads (Ctrl or Cmd + Z). The master section has the host's own undo.");
        auto& r = addBtn (Btn::plain, { 248, 722, 74, 36 });
        r.text = [] { return juce::String ("Redo"); };
        r.isDim = [this] { return ! dsp().canRedo(); };
        r.onClick = [this] { undo (false); };
        r.setTooltip ("Puts back the change you took back (Ctrl or Cmd + Shift + Z).");
        auto& bk = addBtn (Btn::plain, { 330, 722, 82, 36 });
        bk.text = [] { return juce::String ("Bank"); };
        bk.onClick = [this, &bk] { bankMenu (&bk); };
        bk.setTooltip ("Saves all sixteen pads as a bank file (.forged), loads one, or puts back the factory pads.");

        auto toggleParam = [this] (int prm, juce::Rectangle<int> r2, const juce::String& t, const juce::String& help)
        {
            auto& b = addBtn (Btn::toggle, r2);
            b.fontSize = 14.0f;
            b.text = [t] { return t; };
            b.isOn = [this, prm] { return proc.getParam (prm) > 0.5f; };
            b.onClick = [this, prm] { proc.setParamFromUi (prm, proc.getParam (prm) > 0.5f ? 0.0f : 1.0f); };
            b.setTooltip (help);
        };
        toggleParam (pNotesOnly, { 40, 770, 180, 28 }, "Notes 36 to 51 only", proc.paramHelp (pNotesOnly));
        toggleParam (pFold, { 232, 770, 180, 28 }, "Fold to stereo", proc.paramHelp (pFold));
    }

    // ---------------------------------------------------------------- the chosen pad
    name.setEditable (false, true, false);
    name.setJustificationType (juce::Justification::centredLeft);
    name.setBorderSize (juce::BorderSize<int> (0, 2, 0, 2));
    name.setTooltip ("Double-click to rename this pad.");
    name.onTextChange = [this]
    {
        const auto t = name.getText().trim();
        if (t.isEmpty() || t.toStdString() == bank.pads[sel].name) { name.setText (juce::String::fromUTF8 (bank.pads[sel].name), juce::dontSendNotification); return; }
        bank.pads[sel].setName (t.toRawUTF8());
        name.setText (juce::String::fromUTF8 (bank.pads[sel].name), juce::dontSendNotification);
        commit (true);
    };
    addAndMakeVisible (name);
    name.setBounds (464, 104, 250, 32);
    {
        auto& b = addBtn (Btn::plain, { 464, 142, 80, 32 });
        b.text = [] { return juce::String ("Play"); };
        b.onDown = [this] { proc.postEvent (Dsp::evPlay, (float) sel, 0.9f); };
        auto& minus = addBtn (Btn::small, { 552, 142, 32, 32 });
        minus.fontSize = 18.0f;
        minus.text = [] { return juce::String ("-"); };
        minus.isDim = [this] { return bank.pads[sel].n <= 1; };
        minus.onClick = [this]
        {
            auto& P = bank.pads[sel];
            if (P.n > 1) { --P.n; layer = juce::jmin (layer, P.n - 1); commit (true); showPad(); }
        };
        minus.setTooltip ("Removes the last layer of this pad.");
        auto& plus = addBtn (Btn::small, { 656, 142, 32, 32 });
        plus.fontSize = 18.0f;
        plus.text = [] { return juce::String ("+"); };
        plus.isDim = [this] { return bank.pads[sel].n >= kLayers; };
        plus.onClick = [this]
        {
            auto& P = bank.pads[sel];
            if (P.n < kLayers) { P.L[P.n] = Layer(); layer = P.n; ++P.n; commit (true); showPad(); }
        };
        plus.setTooltip ("Adds a layer to this pad (up to four), a Strike at its defaults.");
        auto& copy = addBtn (Btn::plain, { 696, 142, 66, 32 });
        copy.fontSize = 13.5f;
        copy.text = [] { return juce::String ("Copy to"); };
        copy.onClick = [this, &copy] { copyMenu (&copy); };
        copy.setTooltip ("Copies this pad, every layer of it, onto another pad, as a copy with its own name.");
        auto& rst = addBtn (Btn::plain, { 770, 142, 66, 32 });
        rst.fontSize = 13.5f;
        rst.text = [] { return juce::String ("Restore"); };
        rst.onClick = [this]
        {
            bank.pads[sel] = factoryBank().pads[sel];
            layer = juce::jmin (layer, bank.pads[sel].n - 1);
            commit (true); showPad();
        };
        rst.setTooltip ("Puts back this pad's factory sound (Undo takes it back).");
    }
    vary = std::make_unique<PadFader> (0.0, 100.0, 30.0, 1.0);
    addAndMakeVisible (*vary);
    vary->setBounds (464, 182, 176, 40);
    vary->onChange = [this] (double v, bool step) { bank.pads[sel].vary = (float) (v / 100.0); commit (step); };
    {
        auto& tk = addBtn (Btn::plain, { 464, 230, 176, 28 });
        tk.fontSize = 13.5f;
        tk.text = [this] { return takesText (bank.pads[sel]); };
        tk.onClick = [this, &tk] { takesMenu (&tk); };
        tk.setTooltip ("New every hit: Variation makes each hit new. The same every hit: one take, locked. Cycle: the pad steps through its own takes in turn (round robin).");
        auto& ch = addBtn (Btn::plain, { 660, 230, 176, 28 });
        ch.fontSize = 13.5f;
        ch.text = [this] { const int g = bank.pads[sel].choke; return g > 0 ? "Choke group " + juce::String (g) : juce::String ("Choke: none"); };
        ch.onClick = [this, &ch] { chokeMenu (&ch); };
        ch.setTooltip ("A hit of a pad stops the other pads of its choke group (a 10 ms fade): an open and a closed sound, or a riser that the hit cuts.");
    }

    // the layer tabs
    for (int l = 0; l < kLayers; ++l)
    {
        auto& b = addBtn (Btn::tab, { 464 + l * 95, 286, 87, 42 });
        b.text = [this, l]
        {
            const auto& P = bank.pads[sel];
            return l < P.n ? juce::String (l + 1) + "  " + typeInfo (P.L[l].type).name : juce::String ("+ Add");
        };
        b.sub = [this, l]
        {
            const auto& P = bank.pads[sel];
            if (l >= P.n) return juce::String();
            const auto& L = P.L[l];
            if (! L.on) return juce::String ("muted");
            juce::String s (typeInfo (L.type).modes[juce::jlimit (0, typeInfo (L.type).nModes - 1, L.mode)]);
            return L.solo ? s + ", solo" : s;
        };
        b.isOn = [this, l] { return layer == l; };
        b.isDim = [this, l]
        {
            const auto& P = bank.pads[sel];
            if (l >= P.n || ! P.L[l].on) return true;
            bool anySolo = false; for (int k = 0; k < P.n; ++k) anySolo = anySolo || P.L[k].solo;
            return anySolo && ! P.L[l].solo;
        };
        b.onClick = [this, l]
        {
            auto& P = bank.pads[sel];
            if (l >= P.n) { for (int k = P.n; k <= l; ++k) P.L[k] = Layer(); P.n = l + 1; commit (true); }
            layer = l; showPad();
        };
    }
    // the generator type, and its modes under it
    for (int t = 0; t < kNumTypes; ++t)
    {
        auto& b = addBtn (Btn::type, { 464 + t * 95, 338, 87, 30 });
        b.fontSize = 15.5f;
        b.text = [t] { return juce::String (typeInfo (t).name); };
        b.tint = [t] { return typeColour (t); };
        b.isOn = [this, t] { return lay().type == t; };
        b.onClick = [this, t]
        {
            auto& L = lay();
            if (L.type == t) return;
            L.type = t; L.mode = 0; L.defaults();   // a new type starts from its own defaults
            commit (true); showPad();
        };
        b.setTooltip (typeInfo (t).how);
    }
    for (int m = 0; m < 8; ++m)
    {
        auto& b = addBtn (Btn::mode, { 464 + (m % 4) * 95, 374 + (m / 4) * 26, 87, 26 });
        b.fontSize = 14.5f;
        b.text = [this, m] { const auto& T = typeInfo (lay().type); return m < T.nModes ? juce::String (T.modes[m]) : juce::String(); };
        b.isOn = [this, m] { return lay().mode == m; };
        b.onClick = [this, m] { if (m < typeInfo (lay().type).nModes && lay().mode != m) { lay().mode = m; commit (true); showPad(); } };
    }
    // the knobs of the type (up to ten, three across); a knob that does nothing in the mode is hidden
    for (int k = 0; k < kMaxKnobs; ++k)
    {
        knobs.push_back (std::make_unique<PadFader> (0.0, 100.0, 50.0, 1.0));
        auto& f = *knobs.back();
        addChildComponent (f);
        f.onChange = [this, k] (double v, bool step) { lay().p[k] = (float) (v / 100.0); commit (step); };
    }
    // where and when the layer plays
    struct PlaceSpec { double lo, hi, def, step; const char* label; const char* help; };
    static const PlaceSpec ps[6] =
    {
        { 0, 150, 80, 1,          "Level",     "How loud this layer is in the pad." },
        { -24, 24, 0, 0.1,        "Pitch",     "Moves the layer up or down, in semitones." },
        { 0, kMaxDelayMs, 0, 1,   "Delay",     "How long after the pad is struck this layer starts: 0 to 8000 ms, or in beats of the host's tempo. With Land on end, the time after the pad's riser ends." },
        { -180, 180, 0, 1,        "Direction", "Where the layer sits around you: 0 is straight ahead, 90 is to your right." },
        { 0, 100, 10, 1,          "Spread",    "How wide the layer spreads from its direction." },
        { 0, 100, 25, 1,          "Hall Send", "How much of this layer goes to the Hall." },
    };
    for (int i = 0; i < 6; ++i)
    {
        place.push_back (std::make_unique<PadFader> (ps[i].lo, ps[i].hi, ps[i].def, ps[i].step));
        auto& f = *place.back();
        addAndMakeVisible (f);
        f.setBounds (464 + (i % 3) * 128, 646 + (i / 3) * 46, 116, 40);
        f.set (ps[i].label, ps[i].def, ps[i].help);
    }
    place[0]->onChange = [this] (double v, bool step) { lay().lvl = (float) (v / 100.0); commit (step); };
    place[1]->onChange = [this] (double v, bool step) { lay().pitch = (float) v; commit (step); };
    place[2]->onChange = [this] (double v, bool step) { if (lay().sync) lay().beats = (float) v; else lay().dly = (float) v; commit (step); };
    place[3]->onChange = [this] (double v, bool step) { lay().az = (float) v; commit (step); };
    place[4]->onChange = [this] (double v, bool step) { lay().spread = (float) (v / 100.0); commit (step); };
    place[5]->onChange = [this] (double v, bool step) { lay().send = (float) (v / 100.0); commit (step); };
    place[1]->format = [] (double v) { return (v > 0.04 ? "+" : "") + juce::String (v, 1) + " st"; };
    place[2]->format = [this] (double v) { return lay().sync ? beatsText (v) : juce::String (juce::roundToInt (v)) + " ms"; };
    place[3]->format = [] (double v) { return juce::String (juce::roundToInt (v)) + deg; };
    {
        auto& m = addBtn (Btn::plain, { 464, 742, 248, 30 });
        m.fontSize = 14.0f;
        m.text = [this] { return juce::String ("Movement: ") + kMoves[juce::jlimit (0, kNumMoves - 1, lay().move)]; };
        m.onClick = [this, &m] { moveMenu (&m); };
        m.setTooltip ("How the layer moves around you while it sounds.");
        auto& sy = addBtn (Btn::toggle, { 724, 742, 112, 30 });
        sy.fontSize = 14.0f;
        sy.text = [] { return juce::String ("In beats"); };
        sy.isOn = [this] { return lay().sync; };
        sy.onClick = [this]
        {
            auto& L = lay();
            // switching keeps the time: ms to the nearest quarter of a beat, beats to ms at the host's tempo
            const double bpm = juce::jlimit (20.0, 999.0, view.bpm);
            if (! L.sync) L.beats = (float) juce::jlimit (0.0, (double) kMaxBeats, std::round (L.dly * bpm / 60000.0 * 4.0) / 4.0);
            else L.dly = (float) juce::jlimit (0.0, (double) kMaxDelayMs, L.beats * 60000.0 / bpm);
            L.sync = ! L.sync;
            commit (true); showPad();
        };
        sy.setTooltip ("Delay in beats of the host's tempo (a quarter note is one beat) instead of milliseconds.");

        auto& on = addBtn (Btn::toggle, { 464, 780, 112, 28 });
        on.fontSize = 14.0f;
        on.text = [] { return juce::String ("Mute"); };
        on.isOn = [this] { return ! lay().on; };
        on.onClick = [this] { lay().on = ! lay().on; commit (true); };
        on.setTooltip ("Mutes this layer without losing its settings.");
        auto& so = addBtn (Btn::toggle, { 584, 780, 112, 28 });
        so.fontSize = 14.0f;
        so.text = [] { return juce::String ("Solo"); };
        so.isOn = [this] { return lay().solo; };
        so.onClick = [this] { lay().solo = ! lay().solo; commit (true); };
        so.setTooltip ("Plays only the soloed layers of this pad (saved with the pad; a render follows it).");
        auto& la = addBtn (Btn::toggle, { 704, 780, 132, 28 });
        la.fontSize = 14.0f;
        la.text = [] { return juce::String ("Land on end"); };
        la.isOn = [this] { return lay().land; };
        la.onClick = [this] { lay().land = ! lay().land; commit (true); showPad(); };
        la.setTooltip ("Starts this layer where the pad's riser ends (else its swing), take by take, so a hit lands on the end of a rise. Its Delay is then added after that.");
    }

    // ---------------------------------------------------------------- the master section
    auto add = [this] (int prm, const juce::String& l, int x, int y)
    {
        faders.push_back (std::make_unique<Fader> (proc, prm, l));
        addAndMakeVisible (*faders.back());
        faders.back()->setBounds (x, y, 172, 44);
    };
    const int xa = 884, xb = 1072;
    add (pReverb, "Hall", xa, 108);           add (pSize, "Size", xb, 108);
    add (pPre, "Pre-delay", xa, 156);
    add (pTexMix, "Texture", xa, 226);        add (pTexDrive, "Drive", xb, 226);
    add (pTexTime, "Time", xa, 274);          add (pTexFb, "Feedback", xb, 274);
    add (pTexMotion, "Motion", xa, 322);      add (pTexTone, "Tone", xb, 322);
    add (pSmash, "Smash", xa, 418);           add (pGlue, "Punch", xb, 418);
    add (pDrive, "Drive", xa, 466);           add (pWidth, "Width", xb, 466);
    add (pCut, "Low Cut", xa, 514);           add (pGrit, "Layer Grit", xb, 514);
    add (pVelocity, "Velocity", xa, 562);     add (pVolume, "Volume", xb, 562);

    // ---------------------------------------------------------------- Render
    renderTakes = std::make_unique<PadFader> (1.0, (double) kMaxTakes, 1.0, 1.0);
    addAndMakeVisible (*renderTakes);
    renderTakes->setBounds (xa, 668, 172, 40);
    renderTakes->set ("Takes", 1.0, "How many takes of the pad to render, 1 to 16: each a new variation (or the pad's own takes when it cycles or is locked).");
    renderTakes->onChange = [] (double, bool) {};
    {
        auto& fm = addBtn (Btn::plain, { xb, 674, 172, 30 });
        fm.fontSize = 14.0f;
        fm.text = [this] { const int f = renderFmt < 0 ? juce::jlimit (0, 2, view.v.fmt) : renderFmt; return juce::String ("Format: ") + kFmtName[f] + (renderFmt < 0 ? " (track)" : ""); };
        fm.onClick = [this, &fm] { formatMenu (&fm); };
        fm.setTooltip ("Stereo, 5.1 or 7.1 files (5.1 and 7.1 carry their speaker layout). Track follows the track's own output.");
        auto& st = addBtn (Btn::toggle, { xa, 718, 172, 30 });
        st.fontSize = 14.0f;
        st.text = [] { return juce::String ("Stems per layer"); };
        st.isOn = [this] { return renderStems; };
        st.onClick = [this] { renderStems = ! renderStems; };
        st.setTooltip ("Also writes each layer alone, through the same Hall, Texture and finish, lined up with its take.");
        auto& go = addBtn (Btn::plain, { xb, 716, 172, 34 });
        go.text = [] { return juce::String ("Render the pad"); };
        go.isDim = [this] { return renderer.busy(); };
        go.onClick = [this] { startRender(); };
        go.setTooltip ("Renders the chosen pad, with the master section as it is now, from the hit to the end of its tail.");
    }
    chip = std::make_unique<RenderChip>();
    addAndMakeVisible (*chip);
    chip->setBounds (xa, 760, 360, 40);
    chip->files = [out = renderOut] { std::lock_guard<std::mutex> g (out->m); return out->files; };
    chip->busy = [this] { return renderer.busy(); };
    chip->onDragged = [out = renderOut]
    {
        std::lock_guard<std::mutex> g (out->m);
        if (! out->files.isEmpty()) juce::File (out->files[0]).getParentDirectory().getChildFile (".kept").create();
    };

    showPad();
    startTimerHz (30);
    timerCallback();
}

Window::~Window()
{
    stopTimer();
    renderer.stop();
    setLookAndFeel (nullptr);
}

void Window::commit (bool newStep)
{
    dsp().uiEdit (bank, newStep);
    seenRev = dsp().uiRev();
    proc.padsEdited();
    for (auto& b : btns) b->refresh();
}

void Window::undo (bool back)
{
    if (back ? dsp().uiUndo() : dsp().uiRedo())
    {
        bank = dsp().uiBank(); seenRev = dsp().uiRev();
        proc.padsEdited();
        showPad();
    }
}

void Window::selectPad (int i)
{
    if (sel == i) return;
    sel = i; layer = 0;
    showPad();
}

void Window::showPad()
{
    const auto& P = bank.pads[sel];
    layer = juce::jlimit (0, juce::jmax (0, P.n - 1), layer);
    const auto& L = P.L[layer];
    const auto& T = typeInfo (L.type);
    name.setText (juce::String::fromUTF8 (P.name), juce::dontSendNotification);
    vary->set ("Variation", P.vary * 100.0, "How much every hit of this pad differs from the last: each layer's knobs, level, timing, pitch and direction move a little.");
    // the type's knobs, without those its mode leaves unused, packed three across
    const unsigned hide = T.hide[juce::jlimit (0, 7, L.mode)];
    int slot = 0;
    for (int k = 0; k < kMaxKnobs; ++k)
    {
        auto& f = *knobs[(size_t) k];
        const bool show = k < T.nKnobs && ! ((hide >> k) & 1u);
        f.setVisible (show);
        if (! show) continue;
        f.setBounds (464 + (slot % 3) * 128, 430 + (slot / 3) * 46, 116, 40);
        f.set (T.knobs[k].name, L.p[k] * 100.0, T.knobs[k].help);
        ++slot;
    }
    if (L.sync) place[2]->setRange (0.0, (double) kMaxBeats, 0.0, 0.25);
    else place[2]->setRange (0.0, (double) kMaxDelayMs, 0.0, 1.0);
    const double pv[6] = { L.lvl * 100.0, L.pitch, L.sync ? L.beats : L.dly, L.az, L.spread * 100.0, L.send * 100.0 };
    const juce::String dl = L.land ? "Delay after rise" : "Delay";
    const juce::String pl[6] = { "Level", "Pitch", dl, "Direction", "Spread", "Hall Send" };
    for (int i = 0; i < 6; ++i) place[(size_t) i]->set (pl[i], pv[i], place[(size_t) i]->getTooltip());
    // the pad's own level is a host parameter (Pad N Level), so it can be automated
    if (padLevelFor != sel)
    {
        padLevel = std::make_unique<Fader> (proc, pPad1 + sel, "Pad level");
        addAndMakeVisible (*padLevel);
        padLevel->setBounds (660, 180, 176, 44);
        padLevelFor = sel;
    }
    for (auto& b : btns) b->refresh();
    repaint (444, 74, 412, 794);
}

void Window::copyMenu (juce::Component* from)
{
    juce::PopupMenu m; m.setLookAndFeel (&look);
    for (int i = 0; i < kPads; ++i) if (i != sel) m.addItem (i + 1, noteName (36 + i) + "  " + juce::String::fromUTF8 (bank.pads[i].name));
    juce::Component::SafePointer<Window> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (from), [safe] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        auto& w = *safe;
        const int to = r - 1;
        // the copy gets a name of its own: "Name copy", then "Name copy 2" and so on, never one another pad has
        const juce::String base = juce::String::fromUTF8 (w.bank.pads[w.sel].name).upToLastOccurrenceOf (" copy", false, false).trim();
        auto taken = [&w, to] (const juce::String& n) { for (int i = 0; i < kPads; ++i) if (i != to && n == juce::String::fromUTF8 (w.bank.pads[i].name)) return true; return false; };
        juce::String nm = base + " copy";
        for (int k = 2; taken (nm) && k < 100; ++k) nm = base + " copy " + juce::String (k);
        w.bank.pads[to] = w.bank.pads[w.sel];
        w.bank.pads[to].setName (nm.toRawUTF8());
        w.commit (true);
        w.sel = to; w.showPad();
    });
}

void Window::moveMenu (juce::Component* from)
{
    juce::PopupMenu m; m.setLookAndFeel (&look);
    const int cur = lay().move;
    for (int i = 0; i < kNumMoves; ++i) m.addItem (i + 1, kMoves[i], true, i == cur);
    juce::Component::SafePointer<Window> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (from), [safe] (int r)
    {
        if (safe != nullptr && r > 0) { safe->lay().move = r - 1; safe->commit (true); }
    });
}

void Window::takesMenu (juce::Component* from)
{
    juce::PopupMenu m; m.setLookAndFeel (&look);
    const auto& P = bank.pads[sel];
    m.addItem (1, "New every hit", true, P.takes == 0);
    m.addItem (2, "The same every hit (locked)", true, P.takes == 1);
    juce::PopupMenu cyc;
    for (int n = 2; n <= kMaxTakes; ++n) cyc.addItem (100 + n, juce::String (n) + " takes", true, P.takes == n);
    m.addSubMenu ("Cycle through takes (round robin)", cyc, true, juce::Image(), P.takes >= 2);
    m.addSeparator();
    m.addItem (3, "Other takes (a new seed)", P.takes > 0);
    juce::Component::SafePointer<Window> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (from), [safe] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        auto& Q = safe->bank.pads[safe->sel];
        if (r == 1) Q.takes = 0;
        else if (r == 2) Q.takes = 1;
        else if (r == 3) Q.seed = juce::Random::getSystemRandom().nextInt() | 1;
        else if (r >= 102) Q.takes = r - 100;
        safe->commit (true);
    });
}

void Window::chokeMenu (juce::Component* from)
{
    juce::PopupMenu m; m.setLookAndFeel (&look);
    const int cur = bank.pads[sel].choke;
    m.addItem (1, "None", true, cur == 0);
    for (int g = 1; g <= kChokeGroups; ++g)
    {
        juce::String who;
        for (int i = 0; i < kPads; ++i) if (i != sel && bank.pads[i].choke == g) who += (who.isEmpty() ? "  (with " : ", ") + juce::String::fromUTF8 (bank.pads[i].name);
        m.addItem (g + 1, "Group " + juce::String (g) + (who.isEmpty() ? juce::String() : who + ")"), true, cur == g);
    }
    juce::Component::SafePointer<Window> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (from), [safe] (int r)
    {
        if (safe != nullptr && r > 0) { safe->bank.pads[safe->sel].choke = r - 1; safe->commit (true); }
    });
}

void Window::bankMenu (juce::Component* from)
{
    juce::PopupMenu m; m.setLookAndFeel (&look);
    m.addItem (1, "Save the bank as...");
    m.addItem (2, "Load a bank...");
    m.addSeparator();
    m.addItem (3, "Put back all sixteen factory pads (Undo takes it back)");
    juce::Component::SafePointer<Window> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (from), [safe] (int r)
    {
        if (safe == nullptr) return;
        if (r == 1) safe->saveBank();
        else if (r == 2) safe->loadBank();
        else if (r == 3) { safe->bank = factoryBank(); safe->commit (true); safe->showPad(); }
    });
}

void Window::formatMenu (juce::Component* from)
{
    juce::PopupMenu m; m.setLookAndFeel (&look);
    m.addItem (1, "The track's own (" + juce::String (kFmtName[juce::jlimit (0, 2, view.v.fmt)]) + ")", true, renderFmt < 0);
    for (int f = 0; f < 3; ++f) m.addItem (f + 2, kFmtName[f], true, renderFmt == f);
    juce::Component::SafePointer<Window> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (from), [safe] (int r)
    {
        if (safe != nullptr && r > 0) { safe->renderFmt = r - 2; for (auto& b : safe->btns) b->refresh(); }
    });
}

void Window::saveBank()
{
    const auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
    chooser = std::make_unique<juce::FileChooser> ("Save the bank", dir.getChildFile ("Forged bank.forged"), "*.forged");
    juce::Component::SafePointer<Window> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [safe] (const juce::FileChooser& fc)
    {
        if (safe == nullptr) return;
        auto f = fc.getResult();
        if (f == juce::File()) return;
        f = f.withFileExtension ("forged");
        const std::string s = bankToText (safe->bank);
        if (! f.replaceWithData (s.data(), s.size()))
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Forged", "The bank could not be saved to " + f.getFullPathName() + ".");
    });
}

void Window::loadBank()
{
    const auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
    chooser = std::make_unique<juce::FileChooser> ("Load a bank", dir, "*.forged");
    juce::Component::SafePointer<Window> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe] (const juce::FileChooser& fc)
    {
        if (safe == nullptr) return;
        const auto f = fc.getResult();
        if (! f.existsAsFile()) return;
        juce::MemoryBlock mb;
        const bool read = f.getSize() < 4 * 1024 * 1024 && f.loadFileAsData (mb);
        const std::string s = read ? mb.toString().toStdString() : std::string();
        if (! read || ! safe->dsp().uiLoadText (s))
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Forged", f.getFileName() + " is not a Forged bank.");
            return;
        }
        safe->bank = safe->dsp().uiBank(); safe->seenRev = safe->dsp().uiRev();
        safe->proc.padsEdited();
        safe->showPad();
    });
}

void Window::startRender()
{
    if (renderer.busy()) return;
    render::Job j;
    j.bank = bank; j.pad = sel;
    float v[kNumParams];
    for (int i = 0; i < kNumParams; ++i) v[i] = proc.getParam (i);
    masterFromParams (v, j.master);
    j.master.lfe = juce::jlimit (0.0, 1.0, (double) proc.getParam (proc.lfeParam()) / 100.0);
    j.padLevel = v[pPad1 + sel] / 100.0;
    j.fmt = renderFmt < 0 ? juce::jlimit (0, 2, view.v.fmt) : renderFmt;
    j.takes = juce::jlimit (1, kMaxTakes, juce::roundToInt (renderTakes->value()));
    j.stems = renderStems;
    j.sr = proc.getSampleRate() > 8000.0 ? proc.getSampleRate() : 48000.0;
    j.bpm = view.bpm;
    j.seed = (std::uint32_t) juce::Random::getSystemRandom().nextInt() | 1u;
    {
        std::lock_guard<std::mutex> g (renderOut->m);
        renderOut->files.clear();
    }
    auto out = renderOut;
    renderer.request ([j, out] (juce::File& first, const std::atomic<bool>& cancel)
    {
        const auto takes = render::renderJob (j, &cancel);
        if (takes.empty() || cancel.load()) return false;
        const auto stamp = juce::Time::getCurrentTime().formatted ("%Y-%m-%d %H%M%S");
        const auto dir = renderRoot().getChildFile (juce::File::createLegalFileName ("Forged " + juce::String::fromUTF8 (j.bank.pads[j.pad].name) + " " + stamp));
        if (! dir.createDirectory()) return false;
        juce::StringArray list;
        for (const auto& t : takes)
        {
            const auto f = dir.getNonexistentChildFile (juce::File::createLegalFileName (juce::String::fromUTF8 (t.name.c_str())), ".wav", false);
            const auto bytes = render::wavBytes (t.audio, t.nc, j.sr);
            if (! f.replaceWithData (bytes.data(), bytes.size())) return false;
            list.add (f.getFullPathName());
        }
        first = juce::File (list[0]);
        {
            std::lock_guard<std::mutex> g (out->m);
            out->files = list;
        }
        pruneRenderFolders (24);
        return true;
    });
    for (auto& b : btns) b->refresh();
}

void Window::presetMenu()
{
    juce::PopupMenu m;
    const int cur = proc.getPresetIndex();
    for (int i = 0; i < proc.numPresets(); ++i) m.addItem (i + 1, proc.presetName (i), true, i == cur);
    m.setLookAndFeel (&look);
    juce::Component::SafePointer<Window> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (presetArea)), [safe] (int r)
    {
        if (safe != nullptr && r > 0) safe->proc.applyPreset (r - 1);
    });
}

void Window::mouseUp (const juce::MouseEvent& e)
{
    if (presetArea.contains (e.getPosition())) presetMenu();
}

bool Window::keyPressed (const juce::KeyPress& k)
{
    const auto m = k.getModifiers();
    const int code = k.getKeyCode();
    if (m.isCommandDown() && (code == 'Z' || code == 'z')) { undo (! m.isShiftDown()); return true; }
    if (m.isCommandDown() && (code == 'Y' || code == 'y')) { undo (false); return true; }
    return false;
}

void Window::timerCallback()
{
    // the pads changed from outside the window (a session restore, a loaded bank)
    if (dsp().uiRev() != seenRev) { bank = dsp().uiBank(); seenRev = dsp().uiRev(); showPad(); }
    if (proc.copyView (view))
    {
        if (view.hits != lastHits)
        {
            lastHits = view.hits;
            if (view.lastPad >= 0) { flashPad = view.lastPad; flashUntil = juce::Time::getMillisecondCounterHiRes() + 260.0; }
        }
    }
    ring->folded = proc.getParam (pFold) > 0.5f;
    ring->repaint();
    chip->repaint();
    for (auto& b : btns) b->refresh();
    for (auto& f : faders) f->refresh();
    if (padLevel != nullptr) padLevel->refresh();
    const int pi = proc.getPresetIndex(); const bool ed = proc.presetIsEdited();
    if (pi != lastPreset || ed != lastEdited) { lastPreset = pi; lastEdited = ed; repaint (presetArea.expanded (4)); }
}

void Window::paint (juce::Graphics& g)
{
    grimoire::background (g, getLocalBounds().toFloat());

    // header
    grimoire::title (g, "Forged", "", juce::Rectangle<float> (40.0f, 12.0f, 200.0f, 52.0f), 44.0f);
    g.setColour (c::muted); g.setFont (grimoire::italic (16.0f));
    g.drawText ("Cinematic hits, swings, braams and risers, every one a physical model: objects that collide, air that tears, lips in brass.",
                214, 22, 670, 36, juce::Justification::centredLeft, true);
    {
        const auto r = presetArea.toFloat();
        box (g, r, c::bg, c::line);
        const int i = proc.getPresetIndex();
        g.setFont (disp (13.0f)); g.setColour (c::muted);
        g.drawText ("Master", presetArea.getX() + 16, presetArea.getY(), 70, presetArea.getHeight(), juce::Justification::centredLeft, false);
        g.setFont (disp (18.0f)); g.setColour (c::fg);
        g.drawText ((i >= 0 ? proc.presetName (i) : juce::String ("Your own")) + (proc.presetIsEdited() ? " *" : ""),
                    presetArea.getX() + 84, presetArea.getY(), presetArea.getWidth() - 120, presetArea.getHeight(), juce::Justification::centredLeft, true);
        juce::Path tri; const float cx = r.getRight() - 20.0f, cy = r.getCentreY();
        tri.addTriangle (cx - 6.0f, cy - 3.0f, cx + 6.0f, cy - 3.0f, cx, cy + 4.0f);
        g.setColour (c::accent); g.fillPath (tri);
    }

    const float ph = 794.0f;
    grimoire::panel (g, juce::Rectangle<float> (16.0f, 74.0f, 420.0f, ph), c::kRadius);
    grimoire::panel (g, juce::Rectangle<float> (444.0f, 74.0f, 412.0f, ph), c::kRadius);
    grimoire::panel (g, juce::Rectangle<float> (864.0f, 74.0f, 400.0f, ph), c::kRadius);

    auto lab = [&g] (const juce::String& t, int x, int y, int w) { grimoire::heading (g, t, (float) x, (float) y, (float) w); };
    lab ("Pads", 40, 88, 372);
    lab ("Around you", 40, 398, 372);
    g.setColour (c::muted); g.setFont (grimoire::italic (13.0f));
    g.drawFittedText ("MIDI notes 36 to 51 (C1 to Eb2) play the sixteen pads on any channel, and again every 16 notes unless Notes 36 to 51 only is on.",
                      40, 808, 372, 44, juce::Justification::topLeft, 3, 0.9f);

    // the chosen pad
    const auto& P = bank.pads[sel];
    lab ("Pad " + juce::String (sel + 1), 464, 88, 372);
    g.setColour (c::muted); g.setFont (body (14.0f));
    g.drawText ("MIDI " + juce::String (36 + sel) + ", " + noteName (36 + sel), 716, 108, 120, 22, juce::Justification::centredRight, false);
    g.setColour (c::fg); g.setFont (body (14.0f));
    g.drawText (juce::String (P.n) + (P.n == 1 ? " layer" : " layers"), 584, 142, 72, 32, juce::Justification::centred, false);
    lab ("Layers", 464, 266, 372);
    lab ("Where and when", 464, 624, 372);

    // the master section
    lab ("Hall", 884, 88, 360);
    lab ("Texture", 884, 206, 360);
    g.setColour (c::muted); g.setFont (grimoire::italic (13.0f));
    g.drawFittedText ("Two short delays that share one feedback loop and move against each other, after the Lyra-8 FX: weight and a metallic grain, the dry hit clean.",
                      884, 368, 360, 34, juce::Justification::topLeft, 2, 0.9f);
    lab ("Finish", 884, 400, 360);
    g.setColour (c::muted); g.setFont (grimoire::italic (13.0f));
    g.drawFittedText ("The limiter keeps true peaks under -1 dBTP. The output follows the track: stereo, 5.1 or 7.1; the kit's LFE Send feeds the sub. Master presets leave the pads alone.",
                      884, 610, 360, 34, juce::Justification::topLeft, 2, 0.9f);
    lab ("Render", 884, 648, 360);
    g.setColour (c::muted); g.setFont (grimoire::italic (13.0f));
    g.drawFittedText ("Files go to the Forged renders folder; the newest renders are kept, and every render you drag out stays.",
                      884, 808, 360, 44, juce::Justification::topLeft, 3, 0.9f);

    grimoire::credit (g, juce::Rectangle<float> (16.0f, 874.0f, 1248.0f, 18.0f), c::muted, juce::Justification::centred);
}
