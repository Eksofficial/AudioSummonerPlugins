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

    // each generator type's colour on the ring and the tabs
    juce::Colour typeColour (int t)
    {
        switch (t) { case tStrike: return c::accent; case tSwing: return c::fg; case tBrass: return c::accent3; default: return c::accent2; }
    }

    // the speakers of each output, in kit slot order L R C LFE Ls Rs Lsr Rsr (degrees, 0 = front, + = right; -999 = none)
    constexpr float kSpk[3][8] = { { -30, 30, -999, -999, -999, -999, -999, -999 },
                                   { -30, 30, 0, -999, -110, 110, -999, -999 },
                                   { -30, 30, 0, -999, -90, 90, -150, 150 } };
    const char* const kSpkName[8] = { "L", "R", "C", "LFE", "Ls", "Rs", "Lsr", "Rsr" };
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
}

juce::Font Look::getPopupMenuFont() { return body (15.0f); }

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
    if (style == small && text && text().isEmpty()) return;   // an unused mode slot draws nothing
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
    held = true;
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
    slider.onValueChange = [this] { repaint (0, 0, getWidth(), 16); if (! quiet && onChange) onChange (slider.getValue()); };
    addAndMakeVisible (slider);
}

void PadFader::resized() { slider.setBounds (0, 16, getWidth(), getHeight() - 16); }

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

    // the speakers, lit by their level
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
    g.drawText (fmt > 0 ? "LFE" : "LFE (none)", (int) r.getX() + 14, (int) by, 80, 14, juce::Justification::centredLeft, false);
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
    static const char* const fmtName[3] = { "Stereo", "5.1", "7.1" };
    g.drawText (juce::String (fmtName[fmt]) + ", following the track", (int) r.getX() + 14, (int) r.getY() + 8, 220, 16, juce::Justification::centredLeft, false);
    g.drawText (juce::String (view.v.voices) + (view.v.voices == 1 ? " layer sounding" : " layers sounding"), (int) r.getRight() - 174, (int) r.getY() + 8, 160, 16, juce::Justification::centredRight, false);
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

    // ---------------------------------------------------------------- the pads
    for (int i = 0; i < kPads; ++i)
    {
        auto& b = addBtn (Btn::pad, { 40 + (i % 4) * 95, 112 + (i / 4) * 72, 87, 64 });
        b.fontSize = 14.0f;
        b.text = [this, i] { return juce::String (bank.pads[i].name); };
        b.sub = [i] { return noteName (36 + i); };
        b.isOn = [this, i] { return sel == i; };
        b.glowAmt = [this, i]
        {
            if (flashPad != i) return 0.0f;
            return (float) juce::jlimit (0.0, 1.0, (flashUntil - juce::Time::getMillisecondCounterHiRes()) / 260.0);
        };
        b.onDown = [this, i]
        {
            proc.postEvent (Dsp::evPlay, (float) i, 0.9f);
            if (sel != i) { sel = i; layer = 0; showPad(); }
        };
        b.setTooltip ("Click to play and edit this pad. MIDI note " + juce::String (36 + i) + " plays it too.");
    }
    ring = std::make_unique<Ring> (view);
    addAndMakeVisible (*ring);
    ring->setBounds (40, 428, 372, 282);
    {
        auto& b = addBtn (Btn::plain, { 40, 724, 180, 36 });
        b.text = [] { return juce::String ("Silence all"); };
        b.onClick = [this] { proc.postEvent (Dsp::evPanic); };
        b.setTooltip ("Stops every sound at once, tails and all.");
        auto& r = addBtn (Btn::plain, { 232, 724, 180, 36 });
        r.text = [] { return juce::String ("Restore all pads"); };
        r.onClick = [this]
        {
            juce::PopupMenu m; m.setLookAndFeel (&look);
            m.addItem (1, "Put back all sixteen factory pads (your edits are lost)");
            juce::Component::SafePointer<Window> safe (this);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (btns.back().get()), [safe] (int res)
            {
                if (safe != nullptr && res == 1) { safe->bank = factoryBank(); safe->proc.postEvent (Dsp::evFactory, -1.0f); safe->showPad(); }
            });
        };
        r.setTooltip ("Puts back the factory pads.");
    }

    // ---------------------------------------------------------------- the chosen pad
    {
        auto& b = addBtn (Btn::plain, { 464, 146, 80, 34 });
        b.text = [] { return juce::String ("Play"); };
        b.onDown = [this] { proc.postEvent (Dsp::evPlay, (float) sel, 0.9f); };
        auto& minus = addBtn (Btn::small, { 552, 146, 34, 34 });
        minus.fontSize = 18.0f;
        minus.text = [] { return juce::String ("-"); };
        minus.isDim = [this] { return bank.pads[sel].n <= 1; };
        minus.onClick = [this]
        {
            auto& P = bank.pads[sel];
            if (P.n > 1) { --P.n; proc.postEvent (Dsp::evLayers, (float) sel, (float) P.n); layer = juce::jmin (layer, P.n - 1); showPad(); }
        };
        minus.setTooltip ("Removes the last layer of this pad.");
        auto& plus = addBtn (Btn::small, { 654, 146, 34, 34 });
        plus.fontSize = 18.0f;
        plus.text = [] { return juce::String ("+"); };
        plus.isDim = [this] { return bank.pads[sel].n >= kLayers; };
        plus.onClick = [this]
        {
            auto& P = bank.pads[sel];
            if (P.n < kLayers) { layer = P.n; ++P.n; proc.postEvent (Dsp::evLayers, (float) sel, (float) P.n); showPad(); }
        };
        plus.setTooltip ("Adds a layer to this pad (up to four).");
        auto& copy = addBtn (Btn::plain, { 696, 146, 66, 34 });
        copy.fontSize = 13.5f;
        copy.text = [] { return juce::String ("Copy to"); };
        copy.onClick = [this, &copy] { copyMenu (&copy); };
        copy.setTooltip ("Copies this pad, every layer of it, onto another pad.");
        auto& rst = addBtn (Btn::plain, { 770, 146, 66, 34 });
        rst.fontSize = 13.5f;
        rst.text = [] { return juce::String ("Restore"); };
        rst.onClick = [this]
        {
            bank.pads[sel] = factoryBank().pads[sel];
            proc.postEvent (Dsp::evFactory, (float) sel);
            layer = juce::jmin (layer, bank.pads[sel].n - 1); showPad();
        };
        rst.setTooltip ("Puts back this pad's factory sound.");
    }
    vary = std::make_unique<PadFader> (0.0, 100.0, 30.0, 1.0);
    addAndMakeVisible (*vary);
    vary->setBounds (464, 190, 372, 44);
    vary->onChange = [this] (double v) { edit (Dsp::kPadField, v / 100.0); };

    // the layer tabs
    for (int l = 0; l < kLayers; ++l)
    {
        auto& b = addBtn (Btn::tab, { 464 + l * 95, 266, 87, 44 });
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
            return L.on ? juce::String (typeInfo (L.type).modes[juce::jlimit (0, typeInfo (L.type).nModes - 1, L.mode)]) : juce::String ("off");
        };
        b.isOn = [this, l] { return layer == l; };
        b.isDim = [this, l] { return l >= bank.pads[sel].n || ! bank.pads[sel].L[l].on; };
        b.onClick = [this, l]
        {
            auto& P = bank.pads[sel];
            if (l >= P.n) { P.n = l + 1; proc.postEvent (Dsp::evLayers, (float) sel, (float) P.n); }
            layer = l; showPad();
        };
    }
    // the generator type and its modes
    for (int t = 0; t < kNumTypes; ++t)
    {
        auto& b = addBtn (Btn::small, { 464 + t * 95, 318, 87, 28 });
        b.fontSize = 14.0f;
        b.text = [t] { return juce::String (typeInfo (t).name); };
        b.isOn = [this, t] { return bank.pads[sel].L[layer].type == t; };
        b.onClick = [this, t] { edit (layer * Dsp::kFieldsPerLayer + Dsp::fType, t); showPad(); };
        b.setTooltip (typeInfo (t).how);
    }
    for (int m = 0; m < 8; ++m)
    {
        auto& b = addBtn (Btn::small, { 464 + (m % 4) * 95, 352 + (m / 4) * 30, 87, 26 });
        b.fontSize = 13.0f;
        b.text = [this, m] { const auto& T = typeInfo (bank.pads[sel].L[layer].type); return m < T.nModes ? juce::String (T.modes[m]) : juce::String(); };
        b.isOn = [this, m] { return bank.pads[sel].L[layer].mode == m; };
        b.onClick = [this, m] { if (m < typeInfo (bank.pads[sel].L[layer].type).nModes) edit (layer * Dsp::kFieldsPerLayer + Dsp::fMode, m); };
    }
    // the knobs of the type (up to nine, three across)
    for (int k = 0; k < kMaxKnobs; ++k)
    {
        knobs.push_back (std::make_unique<PadFader> (0.0, 100.0, 50.0, 1.0));
        auto& f = *knobs.back();
        addAndMakeVisible (f);
        f.setBounds (464 + (k % 3) * 128, 466 + (k / 3) * 48, 116, 44);
        f.onChange = [this, k] (double v) { edit (layer * Dsp::kFieldsPerLayer + Dsp::fKnob0 + k, v / 100.0); };
    }
    // where and when the layer plays
    struct PlaceSpec { int field; double lo, hi, def, step; const char* label; const char* help; };
    static const PlaceSpec ps[6] =
    {
        { Dsp::fLevel,  0, 150, 80, 1,   "Level",     "How loud this layer is in the pad." },
        { Dsp::fPitch,  -24, 24, 0, 0.1, "Pitch",     "Moves the layer up or down, in semitones." },
        { Dsp::fDelay,  0, 2000, 0, 1,   "Delay",     "How long after the pad is struck this layer starts." },
        { Dsp::fAz,     -180, 180, 0, 1, "Direction", "Where the layer sits around you: 0 is straight ahead, 90 is to your right." },
        { Dsp::fSpread, 0, 100, 10, 1,   "Spread",    "How wide the layer spreads from its direction." },
        { Dsp::fSend,   0, 100, 25, 1,   "Hall Send", "How much of this layer goes to the Hall." },
    };
    for (int i = 0; i < 6; ++i)
    {
        place.push_back (std::make_unique<PadFader> (ps[i].lo, ps[i].hi, ps[i].def, ps[i].step));
        auto& f = *place.back();
        addAndMakeVisible (f);
        f.setBounds (464 + (i % 3) * 128, 632 + (i / 3) * 48, 116, 44);
        const int field = ps[i].field;
        const bool pct = field == Dsp::fLevel || field == Dsp::fSpread || field == Dsp::fSend;
        f.onChange = [this, field, pct] (double v) { edit (layer * Dsp::kFieldsPerLayer + field, pct ? v / 100.0 : v); };
        if (field == Dsp::fPitch) f.format = [] (double v) { return (v > 0.04 ? "+" : "") + juce::String (v, 1) + " st"; };
        else if (field == Dsp::fDelay) f.format = [] (double v) { return juce::String (juce::roundToInt (v)) + " ms"; };
        else if (field == Dsp::fAz) f.format = [] (double v) { return juce::String (juce::roundToInt (v)) + deg; };
        f.set (ps[i].label, ps[i].def, ps[i].help);
    }
    {
        auto& m = addBtn (Btn::plain, { 464, 730, 248, 34 });
        m.fontSize = 14.0f;
        m.text = [this] { return juce::String ("Movement: ") + kMoves[juce::jlimit (0, kNumMoves - 1, bank.pads[sel].L[layer].move)]; };
        m.onClick = [this, &m] { moveMenu (&m); };
        m.setTooltip ("How the layer moves around you while it sounds.");
        moveBtn = &m;
        auto& on = addBtn (Btn::plain, { 724, 730, 112, 34 });
        on.fontSize = 14.0f;
        on.text = [this] { return juce::String (bank.pads[sel].L[layer].on ? "Layer on" : "Layer off"); };
        on.isOn = [this] { return bank.pads[sel].L[layer].on; };
        on.onClick = [this] { edit (layer * Dsp::kFieldsPerLayer + Dsp::fOn, bank.pads[sel].L[layer].on ? 0.0 : 1.0); };
        on.setTooltip ("Switches this layer off without losing its settings.");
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
    add (pTexMix, "Texture", xa, 230);        add (pTexDrive, "Drive", xb, 230);
    add (pTexTime, "Time", xa, 278);          add (pTexFb, "Feedback", xb, 278);
    add (pTexMotion, "Motion", xa, 326);      add (pTexTone, "Tone", xb, 326);
    add (pSmash, "Smash", xa, 454);           add (pGlue, "Punch", xb, 454);
    add (pDrive, "Drive", xa, 502);           add (pWidth, "Width", xb, 502);
    add (pCut, "Low Cut", xa, 550);           add (pGrit, "Layer Grit", xb, 550);
    add (pVelocity, "Velocity", xa, 598);     add (pVolume, "Volume", xb, 598);

    showPad();
    startTimerHz (30);
    timerCallback();
}

Window::~Window()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void Window::edit (int field, double value)
{
    Dsp::setField (bank.pads[sel], field, (float) value);
    proc.postEvent (Dsp::evSet, (float) sel, (float) field, (float) value);
    for (auto& b : btns) b->refresh();
}

void Window::showPad()
{
    const auto& P = bank.pads[sel];
    layer = juce::jlimit (0, P.n - 1, layer);
    const auto& L = P.L[layer];
    const auto& T = typeInfo (L.type);
    vary->set ("Variation", P.vary * 100.0, "How much every hit of this pad differs from the last: each layer's knobs, level, timing, pitch and direction move a little.");
    for (int k = 0; k < kMaxKnobs; ++k)
    {
        auto& f = *knobs[(size_t) k];
        f.setVisible (k < T.nKnobs);
        if (k < T.nKnobs) f.set (T.knobs[k].name, L.p[k] * 100.0, T.knobs[k].help);
    }
    const double pv[6] = { L.lvl * 100.0, L.pitch, L.dly, L.az, L.spread * 100.0, L.send * 100.0 };
    static const char* const pl[6] = { "Level", "Pitch", "Delay", "Direction", "Spread", "Hall Send" };
    for (int i = 0; i < 6; ++i) place[(size_t) i]->set (pl[i], pv[i], place[(size_t) i]->getTooltip());
    for (auto& b : btns) b->refresh();
    repaint (444, 74, 412, 734);
}

void Window::copyMenu (juce::Component* from)
{
    juce::PopupMenu m; m.setLookAndFeel (&look);
    for (int i = 0; i < kPads; ++i) if (i != sel) m.addItem (i + 1, noteName (36 + i) + "  " + bank.pads[i].name);
    juce::Component::SafePointer<Window> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (from), [safe] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        const int to = r - 1;
        safe->bank.pads[to] = safe->bank.pads[safe->sel];
        safe->proc.postEvent (Dsp::evCopy, (float) safe->sel, (float) to);
        safe->sel = to; safe->showPad();
    });
}

void Window::moveMenu (juce::Component* from)
{
    juce::PopupMenu m; m.setLookAndFeel (&look);
    const int cur = bank.pads[sel].L[layer].move;
    for (int i = 0; i < kNumMoves; ++i) m.addItem (i + 1, kMoves[i], true, i == cur);
    juce::Component::SafePointer<Window> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (from), [safe] (int r)
    {
        if (safe != nullptr && r > 0) safe->edit (safe->layer * Dsp::kFieldsPerLayer + Dsp::fMove, r - 1);
    });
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

void Window::timerCallback()
{
    if (proc.copyView (view))
    {
        // the engine's pads replace the window's copy only when they changed from outside the window
        if (view.bankRev != seenRev) { seenRev = view.bankRev; bank = view.bank; showPad(); }
        if (view.hits != lastHits)
        {
            lastHits = view.hits;
            if (view.lastPad >= 0) { flashPad = view.lastPad; flashUntil = juce::Time::getMillisecondCounterHiRes() + 260.0; }
        }
    }
    ring->repaint();
    for (auto& b : btns) b->refresh();
    for (auto& f : faders) f->refresh();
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

    grimoire::panel (g, juce::Rectangle<float> (16.0f, 74.0f, 420.0f, 734.0f), c::kRadius);
    grimoire::panel (g, juce::Rectangle<float> (444.0f, 74.0f, 412.0f, 734.0f), c::kRadius);
    grimoire::panel (g, juce::Rectangle<float> (864.0f, 74.0f, 400.0f, 734.0f), c::kRadius);

    auto lab = [&g] (const juce::String& t, int x, int y, int w) { grimoire::heading (g, t, (float) x, (float) y, (float) w); };
    lab ("Pads", 40, 88, 372);
    lab ("Around you", 40, 404, 372);

    // the chosen pad
    const auto& P = bank.pads[sel];
    lab ("Pad " + juce::String (sel + 1), 464, 88, 372);
    g.setColour (c::accent); g.setFont (disp (26.0f));
    g.drawText (P.name, 464, 106, 260, 32, juce::Justification::centredLeft, true);
    g.setColour (c::muted); g.setFont (body (14.0f));
    g.drawText ("MIDI " + juce::String (36 + sel) + ", " + noteName (36 + sel), 716, 112, 120, 22, juce::Justification::centredRight, false);
    g.setColour (c::fg); g.setFont (body (14.0f));
    g.drawText (juce::String (P.n) + (P.n == 1 ? " layer" : " layers"), 586, 146, 68, 34, juce::Justification::centred, false);
    lab ("Layers", 464, 244, 372);
    const auto& L = P.L[juce::jlimit (0, P.n - 1, layer)];
    g.setColour (c::muted); g.setFont (grimoire::italic (13.0f));
    g.drawFittedText (typeInfo (L.type).how, 464, 412, 372, 50, juce::Justification::topLeft, 3, 0.9f);
    lab ("Where and when", 464, 610, 372);

    // the master section
    lab ("Hall", 884, 88, 360);
    lab ("Texture", 884, 210, 360);
    g.setColour (c::muted); g.setFont (grimoire::italic (13.0f));
    g.drawFittedText ("The sound is driven into two short delays that share one feedback loop and move against each other, after the Lyra-8 FX. "
                      "It gives weight and a metallic grain while the dry hit stays clean.",
                      884, 374, 360, 52, juce::Justification::topLeft, 3, 0.9f);
    lab ("Finish", 884, 434, 360);
    g.setColour (c::muted); g.setFont (grimoire::italic (13.0f));
    g.drawFittedText ("MIDI notes 36 to 51 (C1 to Eb2) play the sixteen pads, and again every 16 notes, on any channel. "
                      "Every hit is new: each pad varies by its own Variation. The output follows the track: stereo, 5.1 or 7.1; "
                      "the kit's LFE Send feeds the sub. Master presets leave the pads alone.",
                      884, 660, 360, 120, juce::Justification::topLeft, 7, 0.9f);

    grimoire::credit (g, juce::Rectangle<float> (16.0f, 814.0f, 1248.0f, 18.0f), c::muted, juce::Justification::centred);
}
