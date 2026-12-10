#include "SanctumEditor.h"
#include <cmath>
#include <algorithm>

using namespace snc;
using namespace snc::ui;

juce::AudioProcessorEditor* SanctumTraits::createEditor (sk::SkProcessorBase& p)
{
    auto content = std::make_unique<Window> (static_cast<SanctumProcessor&> (p));
    return new sk::ui::ScaledEditor (p, std::move (content), Window::kW, Window::kH, 0.7f);
}

//==============================================================================
// Fonts (sizes are design sizes; the Grimoire helpers add sk::kTextScale)
juce::Font snc::ui::cinzel (float h)
{
   #if SK_HAS_CINZEL
    static const juce::Typeface::Ptr face = juce::Typeface::createSystemTypefaceFor (SkFonts::CinzelBold_ttf, (size_t) SkFonts::CinzelBold_ttfSize);
    if (face != nullptr) return juce::Font (juce::FontOptions (face).withHeight (h * sk::kTextScale));
   #endif
    return juce::Font (juce::FontOptions ("Georgia", h * sk::kTextScale, juce::Font::bold));
}
juce::Font snc::ui::sc (float h)    { return grimoire::display (h); }
juce::Font snc::ui::serif (float h) { return grimoire::body (h); }
juce::Font snc::ui::ital (float h)  { return grimoire::italic (h); }

namespace
{
    juce::Colour capDark() { return juce::Colour (0xff4a3a34); }
    const char* const kRoman[] = { "I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX", "X", "XI", "XII", "XIII", "XIV", "XV",
                                   "XVI", "XVII", "XVIII", "XIX", "XX", "XXI", "XXII", "XXIII", "XXIV" };
    juce::String roman (int n) { return juce::isPositiveAndBelow (n - 1, 24) ? juce::String (kRoman[n - 1]) : juce::String (n); }

    float dbToBar (float db) { return juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f); }

    void screw (juce::Graphics& g, float cx, float cy, bool light)
    {
        const juce::Rectangle<float> r (cx - 5.0f, cy - 5.0f, 10.0f, 10.0f);
        g.setGradientFill (juce::ColourGradient (light ? juce::Colour (0xfff0e8d8) : juce::Colour (0xff9a8a78), r.getX() + 3.0f, r.getY() + 3.0f,
                                                 light ? c::lMuted : c::lineSoft, r.getRight(), r.getBottom(), true));
        g.fillEllipse (r);
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillRect (r.getX() + 1.5f, cy - 1.0f, 7.0f, 2.0f);
    }

    // a ladder of cells, lit from the left (or the bottom); the top cells turn ember, then blood
    void ladder (juce::Graphics& g, juce::Rectangle<float> r, int n, float lit, bool vertical, bool light)
    {
        const float gap = 2.0f;
        const float cell = ((vertical ? r.getHeight() : r.getWidth()) - gap * (float) (n - 1)) / (float) n;
        for (int i = 0; i < n; ++i)
        {
            const bool on = (float) i < lit * (float) n;
            juce::Colour col = light ? c::lTrk : c::lineSoft;
            if (on) col = i >= n - 2 ? c::blood : (i >= n - 4 ? c::ember : (light ? c::lMuted : c::gold));
            g.setColour (col);
            const float o = (float) i * (cell + gap);
            if (vertical) g.fillRect (r.getX(), r.getBottom() - o - cell, r.getWidth(), cell);
            else          g.fillRect (r.getX() + o, r.getY(), cell, r.getHeight());
        }
    }
}

//==============================================================================
Look::Look()
{
    setColour (juce::PopupMenu::backgroundColourId, c::raised);
    setColour (juce::PopupMenu::textColourId, c::fg);
    setColour (juce::PopupMenu::headerTextColourId, c::gold);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, c::ember);
    setColour (juce::PopupMenu::highlightedTextColourId, c::bg);
}

void Look::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s)
{
    const auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (1.0f);
    const float size = juce::jmin (r.getWidth(), r.getHeight());
    const auto cen = r.getCentre();
    const float rad = size * 0.5f, thick = juce::jmax (3.0f, size * 0.11f);
    const bool light = (bool) s.getProperties()["light"];
    const juce::Colour cap ((juce::uint32) (juce::int64) s.getProperties()["cap"]);

    juce::Path track, val;
    track.addCentredArc (cen.x, cen.y, rad - thick * 0.5f, rad - thick * 0.5f, 0.0f, start, end, true);
    g.setColour (light ? c::lTrk : c::lineSoft);
    g.strokePath (track, juce::PathStrokeType (thick));
    const float ang = start + pos * (end - start);
    val.addCentredArc (cen.x, cen.y, rad - thick * 0.5f, rad - thick * 0.5f, 0.0f, start, ang, true);
    g.setColour (c::ember);
    g.strokePath (val, juce::PathStrokeType (thick));

    const float capR = rad - thick - 1.5f;
    const auto capBox = juce::Rectangle<float> (capR * 2.0f, capR * 2.0f).withCentre (cen);
    g.setGradientFill (juce::ColourGradient (cap, cen.x - capR * 0.35f, cen.y - capR * 0.45f, c::bg, cen.x + capR * 0.8f, cen.y + capR, true));
    g.fillEllipse (capBox);
    g.setColour (c::well);
    g.drawEllipse (capBox, 1.0f);

    const bool big = size >= 46.0f;
    const float r0 = capR * (big ? 0.18f : 0.30f), r1 = capR * 0.86f;
    g.setColour (c::fg);
    g.drawLine (cen.x + std::sin (ang) * r0, cen.y - std::cos (ang) * r0, cen.x + std::sin (ang) * r1, cen.y - std::cos (ang) * r1, big ? 2.4f : 2.0f);
    if (s.isMouseOverOrDragging())
    {
        g.setColour (c::emberHi.withAlpha (0.35f));
        g.drawEllipse (r.reduced (0.5f), 1.0f);
    }
}

void Look::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider& s)
{
    const auto r = juce::Rectangle<float> ((float) x, (float) y + (float) h * 0.5f - 2.0f, (float) w, 4.0f);
    g.setColour (c::lineSoft);
    g.fillRect (r);
    g.setColour (s.isMouseOverOrDragging() ? c::emberHi : c::ember);
    g.fillRect (r.withRight (pos));
    // a diamond thumb (the house slider)
    juce::Path d;
    const float cx = pos, cy = r.getCentreY();
    d.addQuadrilateral (cx, cy - 5.0f, cx + 5.0f, cy, cx, cy + 5.0f, cx - 5.0f, cy);
    g.setColour (c::fg);
    g.fillPath (d);
}

//==============================================================================
Knob::Knob (SanctumProcessor& p, int prm, const juce::String& l, int d, juce::Colour cap, bool lt)
    : proc (p), param (prm), dial (d), label (l), light (lt)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    slider.setMouseDragSensitivity (220);
    slider.getProperties().set ("light", light);
    slider.getProperties().set ("cap", (juce::int64) cap.getARGB());
    slider.setPopupMenuEnabled (false);
    addAndMakeVisible (slider);
    if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (proc.state->getParameter (proc.info (param).id)))
    {
        att = std::make_unique<juce::SliderParameterAttachment> (*rp, slider);
        slider.setDoubleClickReturnValue (true, (double) proc.info (param).def);
    }
    slider.onValueChange = [this] { repaint(); };
}

void Knob::resized()
{
    slider.setBounds ((getWidth() - dial) / 2, 0, dial, dial);
}

juce::String Knob::format (const sk::ParamInfo& info, float v)
{
    const juce::String unit (info.unit);
    if (unit == "Hz")
    {
        if (v >= 1000.0f) return juce::String (v / 1000.0f, v >= 9950.0f ? 0 : 1) + " kHz";
        return juce::String (juce::roundToInt (v)) + " Hz";
    }
    if (unit == ":1") return juce::String (v, v >= 10.0f ? 0 : 1) + ":1";
    juce::String s = juce::String (v, info.decimals);
    if (info.signedDisplay && v > 0.0f) s = "+" + s;
    return unit.isEmpty() ? s : s + " " + unit;
}

void Knob::paint (juce::Graphics& g)
{
    const auto& info = proc.info (param);
    g.setColour (light ? c::lLab : c::muted);
    g.setFont (sc (9.5f));
    g.drawText (label, 0, dial + 1, getWidth(), 13, juce::Justification::centred, false);
    g.setColour (light ? c::lVal : c::fg);
    g.setFont (serif (9.0f));
    g.drawText (format (info, proc.getParam (param)), 0, dial + 13, getWidth(), 13, juce::Justification::centred, false);
}

//==============================================================================
Key::Key (const juce::String& t, bool lt, Style s) : text (t), light (lt), style (s)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void Key::paint (juce::Graphics& g)
{
    const bool on = isOn ? isOn() : false;
    const bool over = isMouseOver();
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    const juce::String t = textFn ? textFn() : text;
    if (style == inKey)
    {
        g.setColour (on ? c::ember : c::raised);
        g.fillRoundedRectangle (r, 2.0f);
        if (on) { g.setColour (c::emberHi.withAlpha (0.6f)); g.fillRect (r.reduced (2.0f).withHeight (2.0f)); }
        g.setColour (on ? c::ember : c::line);
        g.drawRoundedRectangle (r, 2.0f, 1.0f);
        g.setColour (on ? c::bg : c::muted);
    }
    else if (style == filled)
    {
        g.setColour (on ? c::ember : (over ? c::glow : c::raised));
        g.fillRoundedRectangle (r, 2.0f);
        g.setColour (on ? c::ember : c::line);
        g.drawRoundedRectangle (r, 2.0f, 1.0f);
        g.setColour (on ? c::bg : c::fg);
    }
    else
    {
        if (on) { g.setColour (c::ember.withAlpha (0.12f)); g.fillRoundedRectangle (r, 2.0f); }
        g.setColour (on ? c::ember : (over ? (light ? c::lMuted : c::muted) : (light ? juce::Colour (0xff9a8b74) : c::line)));
        g.drawRoundedRectangle (r, 2.0f, 1.0f);
        g.setColour (on ? (light ? juce::Colour (0xffb8451c) : c::emberHi) : (light ? c::lLab : c::muted));
    }
    g.setFont (sc (fontSize));
    g.drawText (t, getLocalBounds(), juce::Justification::centred, false);
}

void Key::mouseUp (const juce::MouseEvent& e)
{
    if (e.mouseWasClicked() && getLocalBounds().contains (e.getPosition()) && onClick) onClick();
    repaint();
}

void Key::refresh()
{
    const bool on = isOn ? isOn() : false;
    const juce::String t = textFn ? textFn() : text;
    if (on != lastOn || t != lastText) { lastOn = on; lastText = t; repaint(); }
}

//==============================================================================
Picker::Picker (SanctumProcessor& p, int prm, bool lt) : proc (p), param (prm), light (lt)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void Picker::paint (juce::Graphics& g)
{
    const auto& info = proc.info (param);
    const int i = juce::jlimit (0, info.numChoices - 1, juce::roundToInt (proc.getParam (param)));
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (light ? juce::Colour (0xff9a8b74) : c::line);
    g.drawRoundedRectangle (r, 2.0f, 1.0f);
    g.setColour (light ? c::lMuted : c::muted);
    g.setFont (serif (10.0f));
    g.drawText ("<", getLocalBounds().removeFromLeft (16), juce::Justification::centred, false);
    g.drawText (">", getLocalBounds().removeFromRight (16), juce::Justification::centred, false);
    g.setColour (light ? c::lVal : c::fg);
    g.drawText (info.choices[i], getLocalBounds().reduced (16, 0), juce::Justification::centred, false);
}

void Picker::mouseUp (const juce::MouseEvent& e)
{
    if (! e.mouseWasClicked()) return;
    const auto& info = proc.info (param);
    const int n = info.numChoices;
    const int i = juce::jlimit (0, n - 1, juce::roundToInt (proc.getParam (param)));
    if (e.x < 18)                  proc.setParamFromUi (param, (float) ((i + n - 1) % n));
    else if (e.x > getWidth() - 18) proc.setParamFromUi (param, (float) ((i + 1) % n));
    else
    {
        juce::PopupMenu m;
        for (int k = 0; k < n; ++k) m.addItem (k + 1, info.choices[k], true, k == i);
        m.setLookAndFeel (&getLookAndFeel());
        juce::Component::SafePointer<Picker> safe (this);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe] (int r)
        {
            if (safe != nullptr && r > 0) safe->proc.setParamFromUi (safe->param, (float) (r - 1));
        });
    }
    refresh();
}

void Picker::refresh()
{
    const int i = juce::roundToInt (proc.getParam (param));
    if (i != last) { last = i; repaint(); }
}

//==============================================================================
Bar::Bar (SanctumProcessor& p, int prm, const juce::String& l) : proc (p), param (prm), label (l)
{
    slider.setSliderStyle (juce::Slider::LinearHorizontal);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setPopupMenuEnabled (false);
    addAndMakeVisible (slider);
    if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (proc.state->getParameter (proc.info (param).id)))
    {
        att = std::make_unique<juce::SliderParameterAttachment> (*rp, slider);
        slider.setDoubleClickReturnValue (true, (double) proc.info (param).def);
    }
    slider.onValueChange = [this] { repaint(); };
}

void Bar::resized() { slider.setBounds (0, 16, getWidth(), 16); }

void Bar::paint (juce::Graphics& g)
{
    g.setColour (c::muted);
    g.setFont (sc (9.5f));
    g.drawText (label, 0, 0, getWidth(), 14, juce::Justification::centredLeft, false);
    g.setColour (c::fg);
    g.setFont (serif (9.5f));
    g.drawText (Knob::format (proc.info (param), proc.getParam (param)), 0, 0, getWidth(), 14, juce::Justification::centredRight, false);
}

//==============================================================================
Bay::Bay (SanctumProcessor& p, juce::String n, juce::String f, juce::String num, Face fc, int inP)
    : proc (p), name (std::move (n)), function (std::move (f)), numeral (std::move (num)), face (fc), inParam (inP), inKey ("in", fc.light, Key::inKey)
{
    if (inParam >= 0)
    {
        inKey.isOn = [this] { return isIn(); };
        inKey.onClick = [this] { proc.setParamFromUi (inParam, isIn() ? 0.0f : 1.0f); };
        inKey.setTooltip ("Switches " + name + " in or out of the chain");
        addAndMakeVisible (inKey);
    }
}

bool Bay::isIn() const { return inParam < 0 || proc.getParam (inParam) > 0.5f; }

void Bay::resized() { inKey.setBounds ((kW - 56) / 2, kH - 32, 56, 20); }

Knob& Bay::knob (int param, const juce::String& label, int dial, int cx, int y, int cellW, juce::Colour cap)
{
    auto k = std::make_unique<Knob> (proc, param, label, dial, cap, face.light);
    const int h = k->preferredHeight();
    return add (std::move (k), { cx - cellW / 2, y, cellW, h });
}

Key& Bay::toggle (int param, const juce::String& text, juce::Rectangle<int> r)
{
    auto k = std::make_unique<Key> (text, face.light);
    k->isOn = [this, param] { return proc.getParam (param) > 0.5f; };
    k->onClick = [this, param] { proc.setParamFromUi (param, proc.getParam (param) > 0.5f ? 0.0f : 1.0f); };
    return add (std::move (k), r);
}

Key& Bay::option (int param, int index, const juce::String& text, juce::Rectangle<int> r)
{
    auto k = std::make_unique<Key> (text, face.light);
    k->isOn = [this, param, index] { return juce::roundToInt (proc.getParam (param)) == index; };
    k->onClick = [this, param, index] { proc.setParamFromUi (param, (float) index); };
    return add (std::move (k), r);
}

void Bay::refresh()
{
    const bool in = isIn();
    if (in != lastIn) { lastIn = in; setAlpha (in ? 1.0f : 0.42f); repaint(); }   // a bypassed module dims (the house rule for inactive controls)
    for (auto& k : kids)
    {
        if (auto* key = dynamic_cast<Key*> (k.get())) key->refresh();
        else if (auto* pk = dynamic_cast<Picker*> (k.get())) pk->refresh();
    }
    inKey.refresh();
}

void Bay::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    const juce::Colour fg = face.light ? c::lVal : c::fg, mu = face.light ? c::lMuted : c::muted, ln = face.light ? c::lLine : c::line;
    g.setGradientFill (juce::ColourGradient (face.top, 0.0f, 0.0f, face.bottom, 0.0f, r.getBottom(), false));
    g.fillRoundedRectangle (r, 2.0f);
    g.setColour (ln);
    g.drawRoundedRectangle (r.reduced (0.5f), 2.0f, 1.0f);

    screw (g, r.getCentreX(), 10.0f, face.light);
    screw (g, r.getCentreX(), r.getBottom() - 8.0f, face.light);

    const bool empty = name.isEmpty();
    if (empty)
    {
        if (extra) extra (g);
        g.setColour (mu);
        g.setFont (sc (10.0f));
        g.drawText (numeral, 10, kH - 32, 30, 20, juce::Justification::centredLeft, false);
        return;
    }
    // the grip (drag to move: comes with the module picker)
    g.setColour (mu);
    for (int i = 0; i < 6; ++i) g.fillRect (8.0f + (float) (i % 3) * 5.0f, 9.0f + (float) (i / 3) * 5.0f, 3.0f, 3.0f);
    if (tag.isNotEmpty())
    {
        auto t = juce::Rectangle<float> (r.getRight() - 46.0f, 6.0f, 40.0f, 13.0f);
        g.setColour (c::gold);
        g.fillRoundedRectangle (t, 2.0f);
        g.setColour (c::bg);
        g.setFont (sc (9.0f));
        g.drawText (tag, t, juce::Justification::centred, false);
    }

    // the power light
    const bool in = isIn();
    const auto led = juce::Rectangle<float> (r.getCentreX() - 5.0f, 20.0f, 10.0f, 10.0f);
    if (in) { g.setColour (c::ember.withAlpha (0.35f)); g.fillEllipse (led.expanded (3.0f)); }
    g.setColour (in ? c::emberHi : c::line);
    g.fillEllipse (led);

    g.setColour (fg);
    g.setFont (cinzel (14.0f));
    g.drawText (name, 0, 33, getWidth(), 18, juce::Justification::centred, false);
    g.setColour (mu);
    g.setFont (ital (10.0f));
    g.drawText (function, 0, 51, getWidth(), 13, juce::Justification::centred, false);
    g.setColour (ln);
    g.fillRect (8.0f, 68.0f, r.getWidth() - 16.0f, 1.0f);

    for (auto& [text, y] : labels)
    {
        g.setColour (ln);
        g.fillRect (8.0f, (float) y, r.getWidth() - 16.0f, 1.0f);
        g.fillRect (8.0f, (float) y + 15.0f, r.getWidth() - 16.0f, 1.0f);
        g.setColour (face.light ? c::lMuted : c::gold);
        g.setFont (sc (9.5f));
        g.drawText (text, 0, y + 1, getWidth(), 14, juce::Justification::centred, false);
    }

    if (extra) extra (g);

    // the bottom row: numeral, (the IN key), the module's own preset
    g.setColour (mu);
    g.setFont (sc (10.0f));
    g.drawText (numeral, 10, kH - 32, 30, 20, juce::Justification::centredLeft, false);
    g.drawText ("< >", kW - 40, kH - 32, 30, 20, juce::Justification::centredRight, false);
}

//==============================================================================
Window::Window (SanctumProcessor& p) : proc (p)
{
    setLookAndFeel (&look);
    setSize (kW, kH);
    history.fill (-120.0f);
    buildHeader();
    buildBays();
    blend = std::make_unique<Bar> (proc, pBlend, "blend");
    addAndMakeVisible (*blend);
    blend->setBounds (700, 627, 110, 32);
    startTimerHz (30);
}

Window::~Window()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void Window::buildHeader()
{
    auto addKey = [this] (std::unique_ptr<Key> k, juce::Rectangle<int> r) -> Key&
    {
        auto& ref = *k;
        addAndMakeVisible (ref);
        ref.setBounds (r);
        keys.push_back (&ref);
        header.push_back (std::move (k));
        return ref;
    };
    auto toggleKey = [this, addKey] (int param, const juce::String& text, juce::Rectangle<int> r, const juce::String& tip) -> Key&
    {
        auto k = std::make_unique<Key> (text, false, Key::filled);
        k->fontSize = 11.5f;
        k->isOn = [this, param] { return proc.getParam (param) > 0.5f; };
        k->onClick = [this, param] { proc.setParamFromUi (param, proc.getParam (param) > 0.5f ? 0.0f : 1.0f); };
        k->setTooltip (tip);
        return addKey (std::move (k), r);
    };

    auto in = std::make_unique<Bar> (proc, pInput, "input");
    addAndMakeVisible (*in); in->setBounds (214, 26, 96, 32); header.push_back (std::move (in));
    auto out = std::make_unique<Bar> (proc, pOutput, "output");
    addAndMakeVisible (*out); out->setBounds (780, 26, 96, 32); header.push_back (std::move (out));

    auto prev = std::make_unique<Key> ("<", false, Key::filled);
    prev->fontSize = 13.0f;
    prev->onClick = [this] { const int n = proc.numPresets(); if (n > 0) proc.applyPreset ((juce::jmax (0, proc.getPresetIndex()) + n - 1) % n); };
    addKey (std::move (prev), { 322, 28, 28, 28 });
    auto next = std::make_unique<Key> (">", false, Key::filled);
    next->fontSize = 13.0f;
    next->onClick = [this] { const int n = proc.numPresets(); if (n > 0) proc.applyPreset ((proc.getPresetIndex() + 1) % n); };
    addKey (std::move (next), { 738, 28, 28, 28 });

    toggleKey (pDelta, "Delta", { 890, 28, 56, 28 }, "Hear only what the chain changes");
    toggleKey (pMatch, "Match", { 950, 28, 58, 28 }, "Hold the output at the input's loudness");
    auto mon = std::make_unique<Key> ("Mon", false, Key::filled);
    mon->fontSize = 11.5f;
    mon->textFn = [this] { return "Mon " + juce::String (kMonitor[juce::jlimit (0, 4, juce::roundToInt (proc.getParam (pMonitor)))]); };
    mon->onClick = [this] { proc.setParamFromUi (pMonitor, (float) ((juce::roundToInt (proc.getParam (pMonitor)) + 1) % 5)); };
    addKey (std::move (mon), { 1012, 28, 76, 28 });
    toggleKey (pLowLat, "Low Latency", { 1092, 28, 80, 28 }, "Drop the look-ahead of Binding and Measure");
    auto byp = std::make_unique<Key> ("Bypass All", false, Key::filled);
    byp->fontSize = 11.5f;
    byp->isOn = [this] { auto* b = proc.state->getParameter ("bypass"); return b != nullptr && b->getValue() > 0.5f; };
    byp->onClick = [this] { if (auto* b = proc.state->getParameter ("bypass")) { b->beginChangeGesture(); b->setValueNotifyingHost (b->getValue() > 0.5f ? 0.0f : 1.0f); b->endChangeGesture(); } };
    addKey (std::move (byp), { 1176, 28, 78, 28 });
}

void Window::buildBays()
{
    const Face iron     { juce::Colour (0xff1a1517), juce::Colour (0xff0f0c0d), false };
    const Face oxblood  { juce::Colour (0xff2a1a1d), juce::Colour (0xff1a1013), false };
    const Face parch    { juce::Colour (0xffe6dcc8), juce::Colour (0xffcdc0a6), true };
    const Face brass    { juce::Colour (0xffc9a46a), juce::Colour (0xffa8854c), true };
    const Face violet   { juce::Colour (0xff1e1622), juce::Colour (0xff110d13), false };
    const Face soot     { juce::Colour (0xff171314), juce::Colour (0xff0d0a0b), false };
    const auto ember = juce::Colour (0xffe07a44), gold = juce::Colour (0xffd8b47a), bone = juce::Colour (0xffe8dfcd), blood = juce::Colour (0xffc0503f);
    constexpr int W = Bay::kW, mid = W / 2;

    auto place = [this] (std::unique_ptr<Bay> b, int slot)
    {
        addAndMakeVisible (*b);
        b->setBounds (42 + slot * 150, 98, Bay::kW, Bay::kH);
        bays.push_back (std::move (b));
        return bays.back().get();
    };

    { // I Veil
        auto b = std::make_unique<Bay> (proc, "VEIL", "Filter", "I", iron, vlIn);
        b->knob (vlHp, "HIGH PASS", 50, mid, 76, 120, ember);
        b->knob (vlLp, "LOW PASS", 50, mid, 160, 120, ember);
        b->engraved ("slope", 248);
        for (int i = 0; i < 3; ++i) b->option (vlSlope, i, kSlope[i], { 22 + i * 36, 270, 32, 18 });
        b->knob (vlDrive, "DRIVE", 32, mid, 302, 110, capDark());
        place (std::move (b), 0);
    }
    { // II Litany
        auto b = std::make_unique<Bay> (proc, "LITANY", "EQ", "II", oxblood, eqIn);
        const char* bands[] = { "high", "presence", "body", "low" };
        const int gains[] = { eqHg, eqPg, eqBg, eqLg }, freqs[] = { eqHf, eqPf, eqBf, eqLf };
        const juce::Colour caps[] = { ember, gold, bone, blood };
        for (int i = 0; i < 4; ++i)
        {
            const int y = 74 + i * 84;
            b->engraved (bands[i], y);
            b->knob (gains[i], "GAIN", 30, 40, y + 20, 64, caps[i]);
            b->knob (freqs[i], "FREQ", 30, W - 40, y + 20, 64, caps[i]);
        }
        b->option (eqShape, 0, "Bell", { 26, 434, 44, 18 });
        b->option (eqShape, 1, "Shelf", { 76, 434, 44, 18 });
        place (std::move (b), 1);
    }
    Bay* hush = nullptr;
    { // III Hush
        auto b = std::make_unique<Bay> (proc, "HUSH", "De-esser", "III", parch, hsIn);
        b->knob (hsFreq, "FREQ", 50, mid, 76, 120, bone);
        b->knob (hsAmt, "AMOUNT", 50, mid, 160, 120, bone);
        b->engraved ("s cut", 248);
        b->toggle (hsAuto, "Auto", { 22, 434, 48, 18 });
        b->toggle (hsListen, "Listen", { 76, 434, 50, 18 });
        hush = place (std::move (b), 2);
    }
    hush->extra = [this] (juce::Graphics& g)
    {
        const float cut = grDb * 0.6f * proc.getParam (hsAmt) / 100.0f;
        ladder (g, { 12.0f, 270.0f, 122.0f, 7.0f }, 10, juce::jlimit (0.0f, 1.0f, cut / 12.0f), false, true);
        g.setColour (c::lVal);
        g.setFont (serif (9.5f));
        g.drawText ("-" + juce::String (cut, 1) + " dB", 12, 280, 122, 14, juce::Justification::centredRight, false);
    };

    Bay* binding = nullptr;
    { // IV Binding
        auto b = std::make_unique<Bay> (proc, "BINDING", "Compressor", "IV", parch, cpIn);
        auto pk = std::make_unique<Picker> (proc, cpChar, true);
        b->add (std::move (pk), { 28, 150, 90, 18 });
        b->knob (cpThr, "THRESHOLD", 48, mid, 174, 120, capDark());
        b->knob (cpRatio, "RATIO", 30, 40, 252, 64, capDark());
        b->knob (cpAtt, "ATTACK", 30, W - 40, 252, 64, capDark());
        b->knob (cpRel, "RELEASE", 30, 40, 314, 64, capDark());
        b->knob (cpMake, "MAKEUP", 30, W - 40, 314, 64, capDark());
        b->toggle (cpAuto, "Auto", { 22, 434, 48, 18 });
        b->toggle (cpSchp, "SC HP", { 76, 434, 50, 18 });
        binding = place (std::move (b), 3);
    }
    binding->extra = [this] (juce::Graphics& g)
    {
        // the needle meter: a cream face, the scale, the needle swinging left with the gain taken off
        const juce::Rectangle<float> f (11.0f, 74.0f, 124.0f, 68.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff3e6c4), f.getCentreX(), f.getBottom(), juce::Colour (0xffd9c9a0), f.getCentreX(), f.getY(), false));
        g.fillRect (f);
        g.setColour (c::well);
        g.drawRect (f, 2.0f);
        const juce::Point<float> piv (f.getCentreX(), f.getBottom() + 22.0f);
        const float R = 72.0f;
        juce::Path arc;
        arc.addCentredArc (piv.x, piv.y, R, R, 0.0f, -0.75f, 0.75f, true);
        g.setColour (c::lVal);
        g.strokePath (arc, juce::PathStrokeType (1.5f));
        juce::Path red;
        red.addCentredArc (piv.x, piv.y, R, R, 0.0f, 0.42f, 0.75f, true);
        g.setColour (c::blood);
        g.strokePath (red, juce::PathStrokeType (3.0f));
        g.setFont (serif (7.5f));
        g.setColour (c::lVal);
        const char* marks[] = { "20", "10", "5", "3", "0" };
        for (int i = 0; i < 5; ++i)
        {
            const float a = -0.75f + (float) i * 0.375f;
            g.drawText (marks[i], juce::Rectangle<float> (16.0f, 9.0f).withCentre ({ piv.x + std::sin (a) * (R + 8.0f), piv.y - std::cos (a) * (R + 8.0f) }), juce::Justification::centred, false);
        }
        const float a = 0.75f - juce::jlimit (0.0f, 1.0f, grDb / 20.0f) * 1.5f;
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (f.reduced (2.0f).toNearestInt());
        g.setColour (c::bg);
        g.drawLine (piv.x, piv.y, piv.x + std::sin (a) * (R - 4.0f), piv.y - std::cos (a) * (R - 4.0f), 1.6f);
        g.setFont (sc (8.5f));
        g.setColour (c::lLab);
        g.drawText ("gain reduction", f.withTrimmedTop (f.getHeight() - 14.0f), juce::Justification::centred, false);
    };

    { // V Brand
        auto b = std::make_unique<Bay> (proc, "BRAND", "Saturator", "V", brass, brIn);
        for (int i = 0; i < 6; ++i) b->option (brType, i, kSatType[i], { 12 + (i % 2) * 63, 76 + (i / 2) * 22, 59, 18 });
        b->knob (brDrive, "DRIVE", 56, mid, 152, 120, blood);
        b->knob (brTone, "TONE", 34, 40, 250, 64, capDark());
        b->knob (brMix, "MIX", 34, W - 40, 250, 64, capDark());
        b->toggle (brAuto, "Auto Gain", { 30, 434, 86, 18 });
        place (std::move (b), 4);
    }
    { // VI: empty bay (the module picker comes with the engines)
        auto b = std::make_unique<Bay> (proc, "", "", "VI", Face { juce::Colour (0xff141011), juce::Colour (0xff110d0e), false }, -1);
        auto plus = std::make_unique<Key> ("+", false);
        plus->fontSize = 20.0f;
        plus->setTooltip ("Raise an altar: pick a module for this bay");
        auto* pp = plus.get();
        plus->onClick = [pp]
        {
            juce::PopupMenu m;
            m.addSectionHeader ("Raise an altar (the picker comes with the engines)");
            for (const char* n : { "Veil . Filter", "Litany . EQ", "Binding . Compressor", "Vigil . Gate", "Hush . De-esser", "Seal . Limiter",
                                   "Brand . Saturator", "Strike . Transient", "Undertow . Weight", "Choir . Chorus", "Echoes . Delay", "Apse . Reverb",
                                   "Gilding . Colour EQ", "Shackle . Character Comp", "Covenant . Bus Glue", "Scroll . Tape", "Shear . Clipper",
                                   "Wings . Width", "Absolve . Resonance Tamer", "Measure . Loudness Target", "Pilgrim . Distance" })
                m.addItem (n, false, false, nullptr);
            m.setLookAndFeel (&pp->getLookAndFeel());
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (pp));
        };
        b->add (std::move (plus), { mid - 22, 190, 44, 44 });
        auto* bay = place (std::move (b), 5);
        bay->extra = [] (juce::Graphics& g)
        {
            g.setColour (c::well.withAlpha (0.5f));
            for (int y = 72; y < Bay::kH - 40; y += 12) g.fillRect (6, y, Bay::kW - 12, 6);
            g.setColour (c::gold);
            g.setFont (sc (13.0f));
            g.drawText ("raise an altar", 0, 244, Bay::kW, 18, juce::Justification::centred, false);
            g.setColour (c::muted);
            g.setFont (ital (10.5f));
            g.drawText ("any of the 21", 0, 264, Bay::kW, 14, juce::Justification::centred, false);
            g.drawText ("drops in here", 0, 278, Bay::kW, 14, juce::Justification::centred, false);
        };
    }
    Bay* apse = nullptr;
    { // VII Apse (in the Side Chapel)
        auto b = std::make_unique<Bay> (proc, "APSE", "Reverb", "VII", violet, rvIn);
        b->tag = "chapel";
        b->add (std::make_unique<Picker> (proc, rvRoom, false), { 18, 190, 110, 18 });
        b->knob (rvSize, "SIZE", 34, 40, 216, 64, capDark());
        b->knob (rvDecay, "DECAY", 34, W - 40, 216, 64, capDark());
        b->knob (rvPre, "PRE", 34, 40, 282, 64, capDark());
        b->knob (rvMix, "MIX", 34, W - 40, 282, 64, capDark());
        b->toggle (rvDuck, "Duck", { 22, 434, 48, 18 });
        b->toggle (rvFreeze, "Freeze", { 76, 434, 50, 18 });
        apse = place (std::move (b), 6);
    }
    apse->extra = [this] (juce::Graphics& g)
    {
        // an arched window: the tail, longer with Decay, brighter while sound plays
        const juce::Rectangle<float> w (10.0f, 76.0f, 126.0f, 106.0f);
        juce::Path arch;
        arch.startNewSubPath (w.getX(), w.getBottom());
        arch.lineTo (w.getX(), w.getY() + 50.0f);
        arch.quadraticTo (w.getX(), w.getY(), w.getCentreX(), w.getY());
        arch.quadraticTo (w.getRight(), w.getY(), w.getRight(), w.getY() + 50.0f);
        arch.lineTo (w.getRight(), w.getBottom());
        arch.closeSubPath();
        g.setGradientFill (juce::ColourGradient (c::glow, 0.0f, w.getY(), c::well, 0.0f, w.getBottom(), false));
        g.fillPath (arch);
        g.saveState();
        g.reduceClipRegion (arch);
        const float decay = proc.getParam (rvDecay);
        const int n = 16;
        const float bw = (w.getWidth() - 16.0f) / (float) n;
        for (int i = 0; i < n; ++i)
        {
            const float t = (float) i / (float) n * 3.0f;
            const float h = std::exp (-t / juce::jmax (0.2f, decay)) * (0.55f + 0.45f * level) * (w.getHeight() - 10.0f);
            g.setColour (i % 4 == 0 ? c::gold : c::blood);
            g.fillRect (w.getX() + 8.0f + (float) i * bw, w.getBottom() - 5.0f - h, bw - 2.0f, h);
        }
        g.restoreState();
        g.setColour (c::gold);
        g.strokePath (arch, juce::PathStrokeType (2.0f));
    };

    Bay* measure = nullptr;
    { // VIII Measure
        auto b = std::make_unique<Bay> (proc, "MEASURE", "Loudness", "VIII", soot, lmIn);
        b->engraved ("target", 168);
        for (int i = 0; i < 4; ++i) b->option (lmTarget, i, kTarget[i], { 10 + i * 32, 188, 30, 18 });
        b->knob (lmGain, "GAIN", 44, 40, 214, 64, ember);
        b->knob (lmCeil, "CEILING", 44, W - 40, 214, 64, ember);
        b->knob (lmRel, "RELEASE", 30, 40, 292, 64, capDark());
        b->knob (lmLook, "LOOK", 30, W - 40, 292, 64, capDark());
        b->toggle (lmTp, "True Peak", { 30, 434, 86, 18 });
        measure = place (std::move (b), 7);
    }
    measure->extra = [this] (juce::Graphics& g)
    {
        const juce::Rectangle<float> s (8.0f, 74.0f, 130.0f, 86.0f);
        g.setColour (c::well);
        g.fillRect (s);
        g.setColour (c::line);
        g.drawRect (s, 1.0f);
        const float target = juce::String (kTarget[juce::jlimit (0, 3, juce::roundToInt (proc.getParam (lmTarget)))]).getFloatValue();
        auto toY = [&] (float db) { return s.getY() + 6.0f + (1.0f - dbToBar (db)) * 52.0f; };
        const float bw = (s.getWidth() - 10.0f) / (float) history.size();
        for (size_t i = 0; i < history.size(); ++i)
        {
            const float y = toY (history[i]);
            g.setColour (c::ember);
            g.fillRect (s.getX() + 5.0f + (float) i * bw, y, bw - 1.0f, s.getY() + 58.0f - y);
        }
        g.setColour (c::gold);
        const float ty = toY (target);
        for (float x = s.getX() + 5.0f; x < s.getRight() - 5.0f; x += 6.0f) g.drawLine (x, ty, x + 3.0f, ty, 1.0f);
        g.setColour (c::muted);
        g.setFont (sc (9.0f));
        g.drawText ("short term", juce::Rectangle<float> (s.getX() + 5.0f, s.getBottom() - 22.0f, 60.0f, 18.0f), juce::Justification::centredLeft, false);
        g.setColour (c::fg);
        g.setFont (serif (14.0f));
        g.drawText (levelDb > -70.0f ? juce::String (levelDb, 1) : juce::String ("-inf"), (int) s.getRight() - 72, (int) s.getBottom() - 24, 46, 20, juce::Justification::centredRight, false);
        g.setColour (c::muted);
        g.setFont (serif (8.0f));
        g.drawText ("LUFS", (int) s.getRight() - 26, (int) s.getBottom() - 21, 22, 16, juce::Justification::centredLeft, false);
    };
}

juce::String Window::presetLine() const
{
    const int i = proc.getPresetIndex();
    const juce::String name = i >= 0 ? proc.presetName (i) : juce::String ("No preset");
    return roman (i + 1) + " / " + roman (proc.numPresets()) + "    " + name + (proc.presetIsEdited() ? " *" : "");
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

void Window::timerCallback()
{
    if (proc.copyView (view))
    {
        const float pk = juce::jmax (view.peak[0], view.peak[1]);
        level += 0.25f * (juce::jlimit (0.0f, 1.0f, pk) - level);
        levelDb = view.rmsDb;
        // a stand-in for gain reduction until Binding exists: how far the level sits over the threshold, through the ratio
        const float over = juce::jmax (0.0f, view.rmsDb - proc.getParam (cpThr));
        const float target = proc.getParam (cpIn) > 0.5f ? over * (1.0f - 1.0f / juce::jmax (1.0f, proc.getParam (cpRatio))) : 0.0f;
        grDb += (target > grDb ? 0.4f : 0.08f) * (target - grDb);
    }
    histAcc += 1.0f / 30.0f;
    if (histAcc >= 0.1f)
    {
        histAcc = 0.0f;
        std::rotate (history.begin(), history.begin() + 1, history.end());
        history.back() = levelDb;
    }
    for (auto* k : keys) k->refresh();
    for (auto& b : bays) b->refresh();
    if (proc.getPresetIndex() != lastPreset || proc.presetIsEdited() != lastEdited)
    {
        lastPreset = proc.getPresetIndex(); lastEdited = proc.presetIsEdited();
        repaint (presetArea);
    }
    // only the moving parts
    for (int i : { 2, 3, 6, 7 }) bays[(size_t) i]->repaint (0, 70, Bay::kW, 230);
    repaint (900, 624, 364, 36);
}

void Window::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (c::glow, (float) kW * 0.5f, -60.0f, c::bg, (float) kW * 0.5f, (float) kH * 0.6f, true));
    g.fillAll();

    // header
    const juce::Rectangle<float> hdr (16.0f, 14.0f, 1248.0f, 56.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1f1619), 0.0f, hdr.getY(), c::bg, 0.0f, hdr.getBottom(), false));
    g.fillRect (hdr);
    g.setColour (c::line);
    g.drawRect (hdr, 1.0f);
    g.setColour (c::gold);
    g.setFont (cinzel (21.0f));
    g.drawText ("SANCTUM", 28, 18, 180, 28, juce::Justification::centredLeft, false);
    g.setColour (c::muted);
    g.setFont (ital (11.0f));
    g.drawText ("the lunchbox", 30, 45, 160, 16, juce::Justification::centredLeft, false);

    // the chain preset
    const auto pa = presetArea.toFloat().withTrimmedLeft (24.0f).withTrimmedRight (24.0f);
    g.setColour (c::well);
    g.fillRect (pa);
    g.setColour (c::line);
    g.drawRect (pa, 1.0f);
    g.setColour (c::fg);
    g.setFont (sc (14.0f));
    g.drawText (presetLine(), pa.withHeight (24.0f).translated (0.0f, 2.0f), juce::Justification::centred, true);
    g.setColour (c::muted);
    g.setFont (serif (8.5f));
    g.drawText ("VEIL . LITANY . HUSH . BINDING . BRAND . APSE . MEASURE", pa.withTrimmedTop (24.0f), juce::Justification::centred, true);

    // the case: walnut end cheeks, engraved frames, the dark well behind the bays
    auto cheek = [&] (float x)
    {
        const juce::Rectangle<float> r (x, 78.0f, 26.0f, 540.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a170d), r.getX(), 0.0f, juce::Colour (0xff2a170d), r.getRight(), 0.0f, false));
        g.fillRoundedRectangle (r, 2.0f);
        g.setColour (juce::Colour (0xff4a2a17));
        g.fillRect (r.reduced (8.0f, 2.0f));
        g.setColour (juce::Colours::black.withAlpha (0.18f));
        for (float gx = r.getX() + 2.0f; gx < r.getRight(); gx += 5.0f) g.fillRect (gx, r.getY(), 2.0f, r.getHeight());
        g.setColour (c::line);
        g.drawRoundedRectangle (r.reduced (0.5f), 2.0f, 1.0f);
    };
    cheek (16.0f);
    cheek (1238.0f);
    g.setColour (juce::Colour (0xff070606));
    g.fillRect (42.0f, 98.0f, 1196.0f, 500.0f);
    auto frame = [&] (float y, const juce::String& text)
    {
        const juce::Rectangle<float> r (42.0f, y, 1196.0f, 20.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a302a), 0.0f, r.getY(), juce::Colour (0xff1a1412), 0.0f, r.getBottom(), false));
        g.fillRect (r);
        g.setColour (juce::Colour (0xff6b5a4a));
        g.fillRect (r.withHeight (1.0f));
        g.setColour (c::gold);
        g.setFont (sc (10.5f));
        g.drawText (text, r, juce::Justification::centred, false);
    };
    frame (78.0f, "s a n c t u m   .   e i g h t   b a y   l u n c h b o x");
    frame (598.0f, "drag a module by its grip   .   an empty bay takes any of the 21");

    // footer: the Side Chapel, the latency, the 7.1 out meter
    const juce::Rectangle<float> ft (16.0f, 626.0f, 880.0f, 32.0f);
    g.setColour (c::raised);
    g.fillRect (ft);
    g.setColour (c::line);
    g.drawRect (ft, 1.0f);
    g.setColour (c::gold);
    g.setFont (sc (13.0f));
    g.drawText ("The Side Chapel", 28, 626, 130, 32, juce::Justification::centredLeft, false);
    g.setColour (c::muted);
    g.setFont (serif (10.0f));
    g.drawText ("parallel: after III HUSH, through VII APSE, back before VIII MEASURE", 164, 626, 520, 32, juce::Justification::centredLeft, false);
    g.drawText ("latency 0.0 ms", 812, 626, 78, 32, juce::Justification::centredRight, false);

    const juce::Rectangle<float> mt (904.0f, 626.0f, 360.0f, 32.0f);
    g.setColour (c::raised);
    g.fillRect (mt);
    g.setColour (c::line);
    g.drawRect (mt, 1.0f);
    g.setColour (c::muted);
    g.setFont (sc (10.0f));
    const int ch = view.channels;
    g.drawText (ch >= 8 ? "out 7.1" : (ch >= 6 ? "out 5.1" : (ch == 1 ? "out mono" : "out stereo")), 914, 626, 64, 32, juce::Justification::centredLeft, false);
    for (int i = 0; i < 8; ++i)
    {
        const juce::Rectangle<float> cell (984.0f + (float) i * 22.0f, 634.0f, 18.0f, 16.0f);
        g.setColour (c::lineSoft);
        g.fillRect (cell);
        const float v = i < ch ? dbToBar (20.0f * std::log10 (juce::jmax (1.0e-6f, view.peak[i]))) : 0.0f;
        g.setGradientFill (juce::ColourGradient (c::emberHi, 0.0f, cell.getY(), c::ember, 0.0f, cell.getBottom(), false));
        g.fillRect (cell.withTrimmedTop (cell.getHeight() * (1.0f - v)));
    }
    g.setColour (c::fg);
    g.setFont (serif (10.0f));
    g.drawText (view.peakDb > -70.0f ? juce::String (view.peakDb, 1) + " dBTP" : juce::String ("-inf dBTP"), 1166, 626, 90, 32, juce::Justification::centredRight, false);

    grimoire::credit (g, juce::Rectangle<float> (16.0f, 666.0f, 1248.0f, 18.0f), c::muted, juce::Justification::centred);
}
