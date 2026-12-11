#include "VellumEditor.h"
#include <cmath>
#include <cstring>

using namespace vel;
using namespace vel::ui;

juce::AudioProcessorEditor* VellumTraits::createEditor (sk::SkProcessorBase& p)
{
    auto content = std::make_unique<Window> (static_cast<VellumProcessor&> (p));
    return new sk::ui::ScaledEditor (p, std::move (content), Window::kW, Window::kH, 0.7f);
}

namespace
{
    juce::Font body (float h, bool bold = false) { return grimoire::body (h, bold); }
    juce::Font disp (float h) { return grimoire::display (h); }

    void roundBox (juce::Graphics& g, juce::Rectangle<float> r, float radius, juce::Colour fill, juce::Colour bottom, float bottomH)
    {
        g.setColour (fill);
        g.fillRoundedRectangle (r, radius);
        if (bottomH > 0.0f)
        {
            juce::Graphics::ScopedSaveState s (g);
            juce::Path p; p.addRoundedRectangle (r, radius);
            g.reduceClipRegion (p);
            g.setColour (bottom);
            g.fillRect (r.withTop (r.getBottom() - bottomH));
        }
    }

    juce::String noteName (int m)
    {
        static const char* const n[] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
        return juce::String (n[((m % 12) + 12) % 12]) + juce::String (m / 12 - 1);
    }

    juce::String lower (const char* s) { return juce::String (s).toLowerCase(); }
}

//==============================================================================
Look::Look()
{
    setColour (juce::PopupMenu::backgroundColourId, c::plate);
    setColour (juce::PopupMenu::textColourId, c::ink);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, c::padh);
    setColour (juce::PopupMenu::highlightedTextColourId, c::ink);
    setColour (juce::TooltipWindow::backgroundColourId, c::plate);
    setColour (juce::TooltipWindow::textColourId, c::ink);
    setColour (juce::TooltipWindow::outlineColourId, c::line);
}

juce::Font Look::getPopupMenuFont() { return body (15.0f); }

void Look::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider&)
{
    const float cy = (float) y + (float) h * 0.5f;
    g.setColour (c::line);
    g.fillRoundedRectangle ((float) x, cy - 4.0f, (float) w, 8.0f, 4.0f);
    g.setColour (c::plate);
    g.fillEllipse (pos - 11.0f, cy - 11.0f, 22.0f, 22.0f);
    g.setColour (c::red);
    g.fillEllipse (pos - 8.0f, cy - 8.0f, 16.0f, 16.0f);
}

//==============================================================================
void Btn::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    const bool on = (isOn && isOn()) || (flash && held);
    const bool hover = isMouseOver();
    juce::Colour tc = c::ink, sc = c::mut;
    switch (style)
    {
        case plain: case clock:
            if (on && style == plain) { roundBox (g, r, 12.0f, c::red, c::red, 0.0f); tc = c::onRed; }
            else if (on)              { roundBox (g, r, 12.0f, c::ink, c::ink, 0.0f); tc = c::plate; }
            else roundBox (g, r, 12.0f, hover ? c::padh : c::pad, c::line, 3.0f);
            break;
        case inst:
            if (on) { roundBox (g, r, 12.0f, c::ink, c::ink, 0.0f); tc = c::plate; }
            else roundBox (g, r, 12.0f, hover ? c::padh : c::pad, c::line, 3.0f);
            break;
        case pad:
            if (on) { roundBox (g, r, 12.0f, c::gold, c::gold, 0.0f); tc = c::onGold; sc = juce::Colour (0xff3b2e14); }
            else roundBox (g, r, 12.0f, hover ? c::padh : c::pad, c::line, 4.0f);
            break;
        case punch:
            if (on) { roundBox (g, r, 12.0f, c::red, c::red, 0.0f); tc = c::onRed; sc = c::onRed.withAlpha (0.75f); }
            else
            {
                g.setColour (hover ? c::red.withAlpha (0.12f) : juce::Colours::transparentBlack);
                g.fillRoundedRectangle (r.reduced (1.0f), 12.0f);
                g.setColour (c::red); g.drawRoundedRectangle (r.reduced (1.0f), 11.0f, 2.0f);
                tc = c::red; sc = c::red.withAlpha (0.75f);
            }
            break;
    }
    const auto t = text ? text() : juce::String();
    const auto s = sub ? sub() : juce::String();
    if (s.isEmpty())
    {
        g.setColour (tc); g.setFont (body (fontSize, true));
        g.drawFittedText (t, getLocalBounds().reduced (6, 2), juce::Justification::centred, 2, 0.8f);
    }
    else
    {
        const int mid = getHeight() / 2;
        g.setColour (tc); g.setFont (body (fontSize, true));
        g.drawText (t, 2, mid - 20, getWidth() - 4, 22, juce::Justification::centredBottom, false);
        g.setColour (sc); g.setFont (body (13.0f));
        g.drawText (s, 2, mid + 2, getWidth() - 4, 18, juce::Justification::centredTop, false);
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
    if (onUp) onUp();
    if (onClick && getLocalBounds().contains (e.getPosition())) onClick();
    repaint();
}

void Btn::refresh()
{
    const bool on = isOn && isOn();
    const auto t = text ? text() : juce::String(), s = sub ? sub() : juce::String();
    if (on != lastOn || t != lastText || s != lastSub) { lastOn = on; lastText = t; lastSub = s; repaint(); }
}

//==============================================================================
Fader::Fader (VellumProcessor& p, int prm, const juce::String& l) : proc (p), param (prm), label (l)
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
    g.setFont (body (14.0f));
    g.setColour (c::mut);
    g.drawText (label, 0, 0, getWidth() - 30, 16, juce::Justification::centredLeft, true);
    g.setColour (c::ink);
    g.drawText (juce::String (juce::roundToInt (proc.getParam (param))), getWidth() - 40, 0, 40, 16, juce::Justification::centredRight, false);
}

void Fader::refresh()
{
    const float v = proc.getParam (param);
    if (std::abs (v - last) > 1.0e-4f) { last = v; repaint (0, 0, getWidth(), 16); }
}

//==============================================================================
Picker::Picker (VellumProcessor& p, int prm, const juce::String& l, Look& lk) : proc (p), param (prm), label (l), look (lk)
{
    setTooltip (proc.paramHelp (param));
}

void Picker::paint (juce::Graphics& g)
{
    const auto& info = proc.info (param);
    const int i = juce::jlimit (0, info.numChoices - 1, juce::roundToInt (proc.getParam (param)));
    g.setFont (body (14.0f)); g.setColour (c::mut);
    g.drawText (label, 0, 0, getWidth(), 16, juce::Justification::centredLeft, false);
    auto box = getLocalBounds().withTop (18).toFloat();
    roundBox (g, box, 10.0f, isMouseOver() ? c::padh : c::pad, c::pad, 0.0f);
    g.setColour (c::ink); g.setFont (body (16.0f));
    g.drawText (info.choices[i], box.reduced (10.0f, 0.0f).withTrimmedRight (14.0f), juce::Justification::centredLeft, true);
    juce::Path tri; const float cx = box.getRight() - 14.0f, cy = box.getCentreY();
    tri.addTriangle (cx - 5.0f, cy - 2.5f, cx + 5.0f, cy - 2.5f, cx, cy + 3.5f);
    g.setColour (c::mut); g.fillPath (tri);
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
TempoBox::TempoBox (VellumProcessor& p) : proc (p)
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
    roundBox (g, r, 12.0f, isMouseOver() ? c::padh : c::pad, c::line, 3.0f);
    g.setFont (body (12.0f)); g.setColour (c::mut);
    g.drawText (follow ? "Tempo, host" : "Tempo", 10, 3, getWidth() - 14, 14, juce::Justification::centredLeft, false);
    g.setFont (body (19.0f, true)); g.setColour (c::ink);
    const double v = follow ? bpm : getValue();
    g.drawText (juce::String (juce::roundToInt (v)) + " bpm", 10, 17, getWidth() - 14, 22, juce::Justification::centredLeft, false);
}

void TempoBox::refresh (bool f, double hostBpm)
{
    if (f != follow || (f && std::abs (hostBpm - bpm) > 0.01)) { follow = f; bpm = hostBpm; repaint(); }
}

//==============================================================================
void Display::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (c::pad);
    g.fillRoundedRectangle (r, 14.0f);
    // inner shadow at the top
    {
        juce::Graphics::ScopedSaveState s (g);
        juce::Path p; p.addRoundedRectangle (r, 14.0f); g.reduceClipRegion (p);
        juce::ColourGradient sh (juce::Colours::black.withAlpha (0.22f), 0.0f, 0.0f, juce::Colours::transparentBlack, 0.0f, 10.0f, false);
        g.setGradientFill (sh); g.fillRect (r.withHeight (10.0f));
    }
    // the scope
    const float w = r.getWidth(), h = r.getHeight();
    juce::Path wave;
    for (int i = 0; i < Dsp::kScope; ++i)
    {
        const float x = (float) i / (float) (Dsp::kScope - 1) * w;
        const float y = h * 0.52f - juce::jlimit (-1.2f, 1.2f, view.scope[i]) * h * 0.26f;
        if (i == 0) wave.startNewSubPath (x, y); else wave.lineTo (x, y);
    }
    g.setColour (c::ink);
    g.strokePath (wave, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour (c::red); g.setFont (disp (30.0f));
    g.drawText (kInstNames[juce::jlimit (0, kInst - 1, view.inst)], 16, 10, 300, 32, juce::Justification::centredLeft, false);
    g.setColour (c::ink); g.setFont (body (16.0f));
    const juce::String info = juce::String (kKeys[juce::jlimit (0, 11, view.root)]) + " " + kModesP[juce::jlimit (0, kModes - 1, view.mode)]
                            + "  \xc2\xb7  " + juce::String (juce::roundToInt (view.bpm)) + " bpm";
    g.drawText (info, getWidth() - 316, 12, 300, 22, juce::Justification::centredRight, false);

    juce::String hint;
    if (! playOn) hint = "Pattern off. The pads and MIDI notes still play";
    else if (view.followHost && ! view.hostPlaying) hint = "The pattern waits for the host to play";
    else if (view.running) hint = juce::String (view.followHost ? "Locked to the host" : "Free run") + ", step " + juce::String (view.step + 1) + (view.rec ? ", recording" : "");
    g.setColour (c::mut); g.setFont (body (14.0f));
    g.drawText (hint, 16, getHeight() - 28, getWidth() - 140, 20, juce::Justification::centredLeft, false);
    g.drawText (juce::String (view.voices) + (view.voices == 1 ? " voice" : " voices"), getWidth() - 136, getHeight() - 28, 120, 20, juce::Justification::centredRight, false);
}

//==============================================================================
juce::Rectangle<int> SeqGrid::cell (int r, int s) const
{
    const float cw = (float) (getWidth() - kLabelW) / 16.0f;
    const int y = r < 12 ? r * 23 : 12 * 23;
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
    for (int r = 0; r < 13; ++r)
    {
        const auto first = cell (r, 0);
        g.setColour (c::mut); g.setFont (body (13.0f));
        g.drawText (r < 12 ? kKitNames[r] : "Melody", 0, first.getY(), kLabelW - 6, first.getHeight(), juce::Justification::centredLeft, true);
        for (int s = 0; s < 16; ++s)
        {
            const auto rc = cell (r, s).toFloat();
            const bool now = s == step;
            juce::Colour fill = c::pad; juce::String t;
            if (r < 12) { if (pat.drums[r][s]) fill = now ? c::red : c::ink; }
            else
            {
                const int v = pat.mel[s];
                if (v > 0) { fill = c::lapis; t = juce::String (v); }
                else if (v == -1) fill = c::lapis.interpolatedWith (c::pad, 0.55f);
            }
            g.setColour (fill); g.fillRoundedRectangle (rc, 5.0f);
            if (s % 4 == 0) { g.setColour (c::line); g.fillRect (rc.withWidth (2.0f).reduced (0.0f, 2.0f)); }
            if (now) { g.setColour (c::gold); g.drawRoundedRectangle (rc.reduced (1.0f), 4.0f, 2.0f); }
            if (r == 12 && pat.mel[s] == -1) { g.setColour (juce::Colours::white.withAlpha (0.85f)); g.fillRoundedRectangle (rc.withSizeKeepingCentre (10.0f, 2.0f), 1.0f); }   // a hold
            if (t.isNotEmpty()) { g.setColour (juce::Colours::white); g.setFont (body (13.0f, true)); g.drawText (t, rc, juce::Justification::centred, false); }
        }
    }
}

void SeqGrid::mouseDown (const juce::MouseEvent& e)
{
    int r, s;
    dragRow = -1;
    if (! hit (e.getPosition(), r, s)) return;
    if (r < 12)
    {
        dragValue = pat.drums[r][s] ? 0 : 1;
        pat.drums[r][s] = (std::uint8_t) dragValue;
        proc.postEvent (Dsp::evDrumCell, (float) r, (float) s, (float) dragValue);
        dragRow = r;
    }
    else
    {
        static const int MEL[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, -1 };
        int i = 0; while (i < 12 && MEL[i] != pat.mel[s]) ++i;
        const bool back = e.mods.isShiftDown() || e.mods.isPopupMenu();
        const int v = MEL[(i + (back ? 11 : 1)) % 12];
        pat.mel[s] = (std::int8_t) v;
        proc.postEvent (Dsp::evMelCell, (float) s, (float) v);
    }
    repaint();
}

void SeqGrid::mouseDrag (const juce::MouseEvent& e)
{
    if (dragRow < 0) return;
    int r, s;
    if (! hit (e.getPosition(), r, s) || r != dragRow || pat.drums[r][s] == dragValue) return;
    pat.drums[r][s] = (std::uint8_t) dragValue;
    proc.postEvent (Dsp::evDrumCell, (float) r, (float) s, (float) dragValue);
    repaint();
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
    const int i = d - 1, o = (int) std::floor (i / 7.0), k = ((i % 7) + 7) % 7;
    return 48 + root + 12 * oct + 12 * o + MODES[mode][k];
}

Window::Window (VellumProcessor& p) : proc (p)
{
    setLookAndFeel (&look);
    setSize (kW, kH);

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
    // melody pads, degrees 1 to 10 of the mode
    for (int d = 1; d <= 10; ++d)
    {
        auto& b = addBtn (Btn::pad, { 40 + juce::roundToInt ((d - 1) * 62.6f), 494, 56, 60 });
        b.flash = true; b.fontSize = 18.0f;
        b.text = [this, d] { return noteName (deg2midi (d)); };
        b.sub = [d] { return juce::String (d); };
        b.onDown = [this, d] { proc.postEvent (Dsp::evNoteOn, (float) d, (float) (200 + d)); };
        b.onUp = [this, d] { proc.postEvent (Dsp::evNoteOff, (float) (200 + d)); };
    }
    // the kit, 6 x 2
    for (int k = 0; k < kKit; ++k)
    {
        auto& b = addBtn (Btn::pad, { 40 + juce::roundToInt ((k % 6) * 104.4f), 588 + (k / 6) * 46, 98, 40 });
        b.flash = true; b.fontSize = 14.0f;
        b.text = [k] { return juce::String (kKitNames[k]); };
        b.onDown = [this, k] { proc.postEvent (Dsp::evDrum, (float) k); };
    }
    // punch-ins, 4 x 2, held
    for (int i = 0; i < kPunch; ++i)
    {
        auto& b = addBtn (Btn::punch, { 40 + (i % 4) * 157, 706 + (i / 4) * 44, 149, 38 });
        b.flash = true; b.fontSize = 14.0f;
        b.text = [i] { return juce::String (kPunchNames[i]); };
        b.isOn = [this, i] { return view.punch[i]; };
        b.onDown = [this, i] { proc.postEvent (Dsp::evPunch, (float) i, 1.0f); };
        b.onUp = [this, i] { proc.postEvent (Dsp::evPunch, (float) i, 0.0f); };
    }

    // transport
    {
        auto& play = addBtn (Btn::plain, { 684, 92, 84, 44 });
        play.text = [this] { return juce::String (proc.getParam (pPlay) > 0.5f ? "Stop" : "Play"); };
        play.isOn = [this] { return proc.getParam (pPlay) > 0.5f; };
        play.onClick = [this] { proc.setParamFromUi (pPlay, proc.getParam (pPlay) > 0.5f ? 0.0f : 1.0f); };
        auto& rec = addBtn (Btn::plain, { 776, 92, 92, 44 });
        rec.text = [] { return juce::String ("Record"); };
        rec.isOn = [this] { return view.rec; };
        rec.onClick = [this] { proc.postEvent (Dsp::evRecord, view.rec ? 0.0f : 1.0f); };
        auto& clr = addBtn (Btn::plain, { 876, 92, 76, 44 });
        clr.text = [] { return juce::String ("Clear"); };
        clr.onClick = [this] { proc.postEvent (Dsp::evClear); seq->pat = Pattern(); seq->repaint(); };
        tempo = std::make_unique<TempoBox> (proc);
        addAndMakeVisible (*tempo);
        tempo->setBounds (960, 92, 108, 44);
        for (int k = 0; k < 2; ++k)
        {
            auto& b = addBtn (Btn::clock, { 1068 + 8 + k * 82, 92, 82, 44 });
            b.fontSize = 13.0f;
            b.text = [k] { return juce::String (kSyncs[k]); };
            b.isOn = [this, k] { return juce::roundToInt (proc.getParam (pSync)) == k; };
            b.onClick = [this, k] { proc.setParamFromUi (pSync, (float) k); };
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

    seq = std::make_unique<SeqGrid> (proc);
    addAndMakeVisible (*seq);
    seq->setBounds (684, 290, 556, 12 * 23 + 26);

    // effects and mix, 5 x 2
    const std::pair<int, const char*> fx[] = { { pReverb, "Reverb" }, { pSize, "Size" }, { pEcho, "Echo" }, { pRepeats, "Repeats" }, { pConsort, "Consort" },
                                               { pDrive, "Drive" }, { pKitPitch, "Kit pitch" }, { pKitDecay, "Kit decay" }, { pKitLevel, "Kit level" }, { pVolume, "Volume" } };
    for (int i = 0; i < 10; ++i)
    {
        faders.push_back (std::make_unique<Fader> (proc, fx[i].first, fx[i].second));
        addAndMakeVisible (*faders.back());
        faders.back()->setBounds (684 + juce::roundToInt ((i % 5) * 113.6f), 626 + (i / 5) * 54, 101, 44);
    }

    startTimerHz (30);
    timerCallback();
}

Window::~Window()
{
    stopTimer();
    setLookAndFeel (nullptr);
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
        // the engine's pattern replaces what is drawn only when the engine changed it (a preset, a restore, a
        // recorded hit, or this window's own edits arriving), so an edit never flickers back
        if (! havePat || std::memcmp (&view.pat, &lastEnginePat, sizeof (Pattern)) != 0)
        {
            lastEnginePat = view.pat; havePat = true;
            seq->pat = view.pat; seq->repaint();
        }
        if (seq->step != view.step) { seq->step = view.step; seq->repaint(); }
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
    for (auto& b : btns) b->refresh();
    for (auto& f : faders) if (f->isVisible()) f->refresh();
    for (auto& pk : pickers) pk->refresh();
    tempo->refresh (proc.getParam (pSync) < 0.5f, view.bpm);

    const int pi = proc.getPresetIndex(); const bool ed = proc.presetIsEdited();
    if (pi != lastPreset || ed != lastEdited) { lastPreset = pi; lastEdited = ed; repaint (presetArea.expanded (4)); }
}

void Window::paint (juce::Graphics& g)
{
    g.fillAll (c::page);

    // header
    g.setColour (c::heading); g.setFont (disp (46.0f));
    g.drawText ("Vellum", 40, 12, 220, 52, juce::Justification::centredLeft, false);
    g.setColour (c::onPage); g.setFont (body (16.0f));
    g.drawText ("A medieval groovebox where every sound is synthesized: lute, hurdy-gurdy, reeds, chant, bells and battle drums.",
                236, 22, 640, 36, juce::Justification::centredLeft, true);
    {
        const auto r = presetArea.toFloat();
        g.setColour (c::heading); g.drawRoundedRectangle (r.reduced (1.0f), 19.0f, 2.0f);
        const int i = proc.getPresetIndex();
        g.setFont (body (13.0f)); g.setColour (c::onPage.withAlpha (0.75f));
        g.drawText ("Pattern", presetArea.getX() + 18, presetArea.getY(), 70, presetArea.getHeight(), juce::Justification::centredLeft, false);
        g.setFont (body (17.0f, true)); g.setColour (c::onPage);
        g.drawText ((i >= 0 ? proc.presetName (i) : juce::String ("Your own")) + (proc.presetIsEdited() ? " *" : ""),
                    presetArea.getX() + 84, presetArea.getY(), presetArea.getWidth() - 120, presetArea.getHeight(), juce::Justification::centredLeft, true);
        juce::Path tri; const float cx = r.getRight() - 22.0f, cy = r.getCentreY();
        tri.addTriangle (cx - 6.0f, cy - 3.0f, cx + 6.0f, cy - 3.0f, cx, cy + 4.0f);
        g.setColour (c::heading); g.fillPath (tri);
    }

    // the plate
    const juce::Rectangle<float> plate (16.0f, 74.0f, 1248.0f, 734.0f);
    g.setColour (c::plate); g.fillRoundedRectangle (plate, 22.0f);
    g.setColour (c::line); g.drawRoundedRectangle (plate.reduced (1.0f), 21.0f, 2.0f);

    auto lab = [&g] (const juce::String& t, int x, int y, int w)
    {
        g.setColour (c::mut); g.setFont (body (14.0f, true));
        g.drawText (t, x, y, w, 16, juce::Justification::centredLeft, true);
    };
    const int inst = juce::jlimit (0, kInst - 1, juce::roundToInt (proc.getParam (pInst)));
    lab ("Instrument", 40, 250, 300);
    g.setColour (c::mut); g.setFont (body (14.0f));
    g.drawFittedText (kInstHow[inst], 40, 358, 620, 36, juce::Justification::topLeft, 2, 0.9f);
    lab ("Shape the " + lower (kInstNames[inst]), 40, 400, 400);
    lab ("Melody, locked to the mode", 40, 476, 400);
    lab ("Percussion and foley", 40, 570, 400);
    lab ("Hold for punch-in effects", 40, 688, 400);
    lab ("Pattern: click cells to toggle; melody cells step through the degrees and a hold (shift steps back)", 684, 270, 556);
    lab ("Effects and mix", 684, 606, 400);

    g.setColour (c::mut); g.setFont (grimoire::italic (14.0f));
    g.drawFittedText ("MIDI: channel 10 plays the kit from note 36 (the twelve pads, again every octave) and notes 24 to 31 hold the punch-ins. "
                      "Every other channel plays the instrument. With the clock on Follow host, the pattern plays while the host plays, on its bar.",
                      684, 738, 556, 58, juce::Justification::topLeft, 4, 0.9f);

    grimoire::credit (g, juce::Rectangle<float> (16.0f, 814.0f, 1248.0f, 18.0f), c::onPage.withAlpha (0.7f), juce::Justification::centred);
}
