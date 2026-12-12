#include "CarrionEditor.h"
#include <cmath>

using namespace crn;
using namespace crn::ui;

juce::AudioProcessorEditor* CarrionTraits::createEditor (sk::SkProcessorBase& p)
{
    auto content = std::make_unique<Window> (static_cast<CarrionProcessor&> (p));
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

    // the speakers of each output, in kit slot order L R C LFE Ls Rs Lsr Rsr (degrees, 0 = front, + = right; -999 = none)
    constexpr float kSpk[3][8] = { { -30, 30, -999, -999, -999, -999, -999, -999 },
                                   { -30, 30, 0, -999, -110, 110, -999, -999 },
                                   { -30, 30, 0, -999, -90, 90, -150, 150 } };
    const char* const kSpkName[8] = { "L", "R", "C", "LFE", "Ls", "Rs", "Lsr", "Rsr" };

    // the layer's knobs: field, range, default, step, label, help
    struct KnobSpec { int field; double lo, hi, def, step; const char* label; const char* help; };
    const KnobSpec kKnobs[10] =
    {
        { Dsp::fSize,   0, 100, 50, 1,   "Size",      "How big the creature is: bigger wings beat slower and lower, bigger claws and bones ring lower and heavier." },
        { Dsp::fEffort, 0, 100, 50, 1,   "Effort",    "How hard it works: a lazy stroke or a desperate one, a slow creep or a dash. Faster and harder is brighter and louder." },
        { Dsp::fWeight, 0, 100, 50, 1,   "Weight",    "How heavy the body is against the ground or the air: more weight, more low thump." },
        { Dsp::fWet,    0, 100, 0, 1,    "Wetness",   "How wet it is: dry scales and chitin at 0, slime, blood and bubbles toward 100." },
        { Dsp::fDist,   0, 100, 20, 1,   "Distance",  "How far away it is: far is quieter, darker, later and more in the Hall." },
        { Dsp::fVary,   0, 100, 30, 1,   "Variation", "How much each play differs from the last: timing, force, pitch and the surface's grain move a little." },
        { Dsp::fLevel,  0, 150, 80, 1,   "Level",     "How loud this layer is in the pad." },
        { Dsp::fPitch,  -12, 12, 0, 0.1, "Pitch",     "Moves the layer up or down, in semitones (the body sounds bigger or smaller)." },
        { Dsp::fDelay,  0, 2000, 0, 1,   "Delay",     "How long after the pad is played this layer starts." },
        { Dsp::fAz,     -180, 180, 0, 1, "Direction", "Where the layer sits around you: 0 is straight ahead, 90 is to your right. A movement starts from here." },
    };
    bool isPercent (int field) { return field != Dsp::fPitch && field != Dsp::fDelay && field != Dsp::fAz; }

    // "Effort" for a body that works (wings, bone, flesh), "Speed" for one that moves over the ground
    const char* effortLabel (int b) { return (b == bClaws || b == bScales || b == bChitin) ? "Speed" : "Effort"; }

    const char* const kExportModes[4] = { "Variations", "Loops", "Size", "Effort" };
    const char* const kExportHelp[4] =
    {
        "Renders the chosen pad again and again, each play new (as many as you ask for). A pad with a loop is held for three seconds and then let go, so its release is in the file.",
        "Renders the chosen pad's loop layers as seamless loops: a hovering wing is cut to whole strokes, any other loop is closed with a crossfade. Only for a pad with a loop.",
        "Renders the chosen pad five times, from smaller to bigger: every layer's Size moves by -30, -15, 0, +15 and +30.",
        "Renders the chosen pad five times, from calmer to harder: every layer's Effort moves by -30, -15, 0, +15 and +30.",
    };
}

//==============================================================================
juce::Colour crn::ui::bodyColour (int b)
{
    switch (b)
    {
        case bWings:  return c::fg;
        case bClaws:  return c::accent2;
        case bScales: return c::accent;
        case bChitin: return c::accentHi;
        case bBone:   return c::fg.interpolatedWith (c::accent2, 0.45f);
        default:      return c::accent3;
    }
}

void crn::ui::drawSigil (juce::Graphics& g, int b, juce::Rectangle<float> r, juce::Colour col, float stroke)
{
    // drawn in a unit square, then fitted to r; every glyph sits inside a ring with four ticks, like a seal
    juce::Path p;
    p.addEllipse (0.04f, 0.04f, 0.92f, 0.92f);
    for (int k = 0; k < 4; ++k)
    {
        const float a = juce::MathConstants<float>::halfPi * (float) k;
        p.startNewSubPath (0.5f + std::sin (a) * 0.46f, 0.5f - std::cos (a) * 0.46f);
        p.lineTo (0.5f + std::sin (a) * 0.38f, 0.5f - std::cos (a) * 0.38f);
    }
    switch (b)
    {
        case bWings:
            for (int s = -1; s <= 1; s += 2)
            {
                const float m = (float) s;
                // the leading edge up and out, then the scalloped trailing edge back to the body
                p.startNewSubPath (0.5f, 0.46f);
                p.cubicTo (0.5f + m * 0.1f, 0.3f, 0.5f + m * 0.24f, 0.26f, 0.5f + m * 0.36f, 0.34f);
                p.quadraticTo (0.5f + m * 0.3f, 0.42f, 0.5f + m * 0.3f, 0.5f);
                p.quadraticTo (0.5f + m * 0.24f, 0.46f, 0.5f + m * 0.2f, 0.55f);
                p.quadraticTo (0.5f + m * 0.14f, 0.5f, 0.5f + m * 0.09f, 0.6f);
                p.quadraticTo (0.5f + m * 0.05f, 0.54f, 0.5f, 0.58f);
            }
            p.startNewSubPath (0.5f, 0.4f); p.lineTo (0.5f, 0.7f);
            break;
        case bClaws:
            p.startNewSubPath (0.28f, 0.3f); p.lineTo (0.72f, 0.3f);
            for (int k = 0; k < 3; ++k)
            {
                const float x = 0.34f + 0.16f * (float) k;
                p.startNewSubPath (x - 0.02f, 0.3f);
                p.quadraticTo (x + 0.1f, 0.48f, x - 0.03f, 0.76f);
            }
            break;
        case bScales:
            for (int row = 0; row < 3; ++row)
            {
                const float y = 0.33f + 0.15f * (float) row;
                const int n = row == 1 ? 2 : 3;
                for (int k = 0; k < n; ++k)
                {
                    const float x = row == 1 ? 0.41f + 0.18f * (float) k : 0.32f + 0.18f * (float) k;
                    p.addCentredArc (x, y, 0.09f, 0.09f, 0.0f, juce::MathConstants<float>::halfPi, juce::MathConstants<float>::pi * 1.5f, true);
                }
            }
            break;
        case bChitin:
            p.addEllipse (0.39f, 0.3f, 0.22f, 0.4f);
            p.startNewSubPath (0.5f, 0.38f); p.lineTo (0.5f, 0.7f);
            p.startNewSubPath (0.46f, 0.3f); p.quadraticTo (0.42f, 0.2f, 0.34f, 0.18f);
            p.startNewSubPath (0.54f, 0.3f); p.quadraticTo (0.58f, 0.2f, 0.66f, 0.18f);
            for (int k = 0; k < 3; ++k)
            {
                const float y = 0.4f + 0.11f * (float) k;
                for (int s = -1; s <= 1; s += 2)
                {
                    const float m = (float) s;
                    p.startNewSubPath (0.5f + m * 0.1f, y);
                    p.lineTo (0.5f + m * 0.2f, y - 0.05f + 0.04f * (float) k);
                    p.lineTo (0.5f + m * 0.27f, y + 0.04f + 0.03f * (float) k);
                }
            }
            break;
        case bBone:
            p.startNewSubPath (0.35f, 0.65f); p.lineTo (0.65f, 0.35f);
            p.addEllipse (0.21f, 0.6f, 0.12f, 0.12f);  p.addEllipse (0.28f, 0.67f, 0.12f, 0.12f);
            p.addEllipse (0.6f, 0.21f, 0.12f, 0.12f);  p.addEllipse (0.67f, 0.28f, 0.12f, 0.12f);
            break;
        default:   // flesh: a drop, and a drip falling from it
            p.startNewSubPath (0.5f, 0.22f);
            p.cubicTo (0.56f, 0.36f, 0.67f, 0.46f, 0.67f, 0.57f);
            p.cubicTo (0.67f, 0.68f, 0.59f, 0.74f, 0.5f, 0.74f);
            p.cubicTo (0.41f, 0.74f, 0.33f, 0.68f, 0.33f, 0.57f);
            p.cubicTo (0.33f, 0.46f, 0.44f, 0.36f, 0.5f, 0.22f);
            p.addEllipse (0.47f, 0.8f, 0.06f, 0.06f);
            break;
    }
    p.applyTransform (juce::AffineTransform::scale (r.getWidth(), r.getHeight()).translated (r.getX(), r.getY()));
    g.setColour (col);
    g.strokePath (p, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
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
    const auto r = getLocalBounds().toFloat();
    const bool on = (isOn && isOn()) || held;
    const bool dim = isDim && isDim();
    const bool hover = isMouseOver();
    const float gl = glowAmt ? glowAmt() : 0.0f;
    const int sg = sigil ? sigil() : -1;
    juce::Colour tc = c::fg, sc = c::muted;
    switch (style)
    {
        case plain: case small:
            if (on) { box (g, r, hover ? c::accentHi : c::accent, juce::Colours::transparentBlack); tc = c::ink; sc = c::ink.withAlpha (0.7f); }
            else box (g, r, hover ? c::accent.withAlpha (0.18f) : juce::Colours::transparentBlack, c::accent.withAlpha (dim ? 0.3f : (hover ? 1.0f : 0.75f)));
            if (dim && ! on) tc = c::muted;
            break;
        case tab:
            if (on) box (g, r, c::glow, c::accent);
            else box (g, r, hover ? c::glow : c::bg, dim ? c::line.withAlpha (0.6f) : c::line);
            if (dim) { tc = c::muted; sc = c::muted.withAlpha (0.6f); }
            if (sg >= 0) drawSigil (g, sg, { 6.0f, r.getCentreY() - 13.0f, 26.0f, 26.0f }, dim ? c::muted : bodyColour (sg), 1.3f);
            break;
        case bodyBtn:
        {
            if (on) box (g, r, c::glow, bodyColour (sg));
            else box (g, r, hover ? c::glow : juce::Colours::transparentBlack, hover ? c::line.brighter (0.3f) : c::line);
            if (sg >= 0) drawSigil (g, sg, juce::Rectangle<float> (24.0f, 24.0f).withCentre ({ r.getCentreX(), 15.0f }), on ? bodyColour (sg) : c::muted, 1.3f);
            g.setColour (on ? c::fg : c::muted); g.setFont (disp (fontSize));
            g.drawText (text ? text() : juce::String(), 0, getHeight() - 17, getWidth(), 15, juce::Justification::centred, false);
            return;
        }
        case pad:
        {
            // a pad: soot with a hairline, old gold when chosen, lit by each hit (and while its loop is held)
            const auto fill = c::bg.interpolatedWith (c::accent2, juce::jlimit (0.0f, 1.0f, gl) * 0.85f);
            box (g, r, hover && gl < 0.05f ? c::glow : fill, on ? c::accent2 : (hover ? c::accent2.withAlpha (0.7f) : c::line));
            if (on) { g.setColour (c::accent2); g.drawRoundedRectangle (r.reduced (1.5f), c::kRadius, 1.5f); }
            const bool inked = gl > 0.5f;
            if (inked) { tc = c::ink; sc = c::ink.withAlpha (0.7f); }
            if (sg >= 0) drawSigil (g, sg, { 6.0f, 5.0f, 20.0f, 20.0f }, inked ? c::ink : bodyColour (sg).withAlpha (0.9f), 1.2f);
            g.setColour (sc); g.setFont (body (12.0f));
            g.drawText (sub ? sub() : juce::String(), getLocalBounds().reduced (7, 4), juce::Justification::topRight, false);
            g.setColour (tc); g.setFont (disp (fontSize));
            g.drawFittedText (text ? text() : juce::String(), getLocalBounds().reduced (7, 6).withTrimmedTop (18), juce::Justification::bottomLeft, 2, 0.85f);
            return;
        }
    }
    const auto t = text ? text() : juce::String();
    const auto s = sub ? sub() : juce::String();
    const int left = (style == tab && sg >= 0) ? 30 : 0;
    if (s.isEmpty())
    {
        g.setColour (tc); g.setFont (disp (fontSize));
        g.drawFittedText (t, getLocalBounds().withTrimmedLeft (left).reduced (6, 2), juce::Justification::centred, 2, 0.8f);
    }
    else
    {
        const int mid = getHeight() / 2;
        g.setColour (tc); g.setFont (disp (fontSize));
        g.drawFittedText (t, left + 2, mid - 19, getWidth() - left - 4, 20, juce::Justification::centredBottom, 1, 0.8f);
        g.setColour (sc); g.setFont (body (12.5f));
        g.drawFittedText (s, left + 2, mid + 1, getWidth() - left - 4, 17, juce::Justification::centredTop, 1, 0.8f);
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
    const bool on = isOn && isOn(), dim = isDim && isDim();
    const float gl = glowAmt ? glowAmt() : 0.0f;
    const int sg = sigil ? sigil() : -1;
    const auto t = text ? text() : juce::String(), s = sub ? sub() : juce::String();
    if (on != lastOn || dim != lastDim || std::abs (gl - lastGlow) > 0.02f || sg != lastSigil || t != lastText || s != lastSub)
    { lastOn = on; lastDim = dim; lastGlow = gl; lastSigil = sg; lastText = t; lastSub = s; repaint(); }
}

//==============================================================================
Fader::Fader (CarrionProcessor& p, int prm, const juce::String& l) : proc (p), param (prm), label (l)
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
        const bool newStep = ! dragging || firstOfDrag;
        firstOfDrag = false;
        onChange (slider.getValue(), newStep);
    };
    addAndMakeVisible (slider);
}

void PadFader::resized() { slider.setBounds (0, 16, getWidth(), getHeight() - 16); }

void PadFader::set (const juce::String& l, double v, const juce::String& help)
{
    quiet = true; slider.setValue (v, juce::dontSendNotification); quiet = false;
    label = l;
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

    // every sounding layer, in its body's colour: near the middle when close, out at the ring when far
    for (int i = 0; i < juce::jmin (view.v.nv, kMaxActive); ++i)
    {
        const float lv = juce::jlimit (0.0f, 1.0f, view.v.vlvl[i]);
        const float d = juce::jlimit (0.0f, 1.0f, view.v.vdist[i]);
        const auto p = at (view.v.vaz[i], rad * (0.3f + 0.62f * d));
        const float s = 5.0f + 9.0f * lv;
        g.setColour (bodyColour (view.v.vbody[i]).withAlpha (0.35f + 0.65f * lv));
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
    const float grw = 150.0f * juce::jlimit (0.0f, 1.0f, -grDb / 12.0f);
    g.setColour (c::accent3); g.fillRect (r.getRight() - 14.0f - grw, by + 18.0f, grw, 6.0f);

    g.setColour (c::muted); g.setFont (grimoire::italic (13.0f));
    static const char* const fmtName[3] = { "Stereo", "5.1", "7.1" };
    g.drawText (juce::String (fmtName[fmt]) + ", following the track", (int) r.getX() + 14, (int) r.getY() + 8, 220, 16, juce::Justification::centredLeft, false);
    g.drawText (juce::String (view.v.nv) + (view.v.nv == 1 ? " layer sounding" : " layers sounding"), (int) r.getRight() - 174, (int) r.getY() + 8, 160, 16, juce::Justification::centredRight, false);
}

//==============================================================================
FilesChip::FilesChip()
{
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    setTooltip ("Drag this onto a track in your DAW: every file of the newest export goes at once. Right-click to save copies in a folder of your own.");
}

void FilesChip::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    const auto f = files ? files() : juce::StringArray();
    const bool ready = ! f.isEmpty();
    const bool hot = ready && (dragging || isMouseOver());
    box (g, r, hot ? c::glow : c::bg, ready ? (hot ? c::accentHi : c::accent) : c::line);

    // a rolled scroll
    const float sx = r.getX() + 14.0f, sy = r.getCentreY() - 11.0f;
    g.setColour ((ready ? c::accent2 : c::muted).withAlpha (ready ? 0.9f : 0.4f));
    g.fillRoundedRectangle (sx + 4.0f, sy + 3.0f, 16.0f, 16.0f, 1.5f);
    g.setColour (ready ? c::accent : c::line);
    g.fillRoundedRectangle (sx, sy, 4.5f, 22.0f, 1.5f);
    g.fillRoundedRectangle (sx + 19.5f, sy, 4.5f, 22.0f, 1.5f);
    g.setColour (c::bg.withAlpha (0.6f));
    for (int i = 0; i < 3; ++i) g.fillRect (sx + 7.0f, sy + 7.0f + 3.0f * (float) i, 10.0f, 1.0f);

    const juce::String s = ready ? (f.size() == 1 ? juce::String ("Drag 1 file to your DAW") : "Drag " + juce::String (f.size()) + " files to your DAW")
                                 : (status ? status() : juce::String());
    g.setColour (ready ? c::fg : c::muted); g.setFont (disp (16.0f));
    g.drawFittedText (s, getLocalBounds().withTrimmedLeft (50).reduced (6, 2), juce::Justification::centredLeft, 1, 0.8f);
}

void FilesChip::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) showMenu();
}

void FilesChip::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.mods.isPopupMenu() || e.getDistanceFromDragStart() < 5 || ! files) return;
    juce::StringArray f;
    for (const auto& s : files()) if (juce::File (s).existsAsFile()) f.add (s);
    if (f.isEmpty()) return;
    dragging = true;
    repaint();
    if (onDragged) onDragged();
    juce::DragAndDropContainer::performExternalDragDropOfFiles (f, false, this,
        [safe = juce::Component::SafePointer<FilesChip> (this)]
        {
            if (safe != nullptr) { safe->dragging = false; safe->repaint(); }
        });
}

void FilesChip::showMenu()
{
    juce::PopupMenu m;
    const auto f = files ? files() : juce::StringArray();
    m.addItem (1, "Save copies in a folder...", ! f.isEmpty());
    m.addItem (2, "Show the files", ! f.isEmpty());
    m.setLookAndFeel (&getLookAndFeel());
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
        [safe = juce::Component::SafePointer<FilesChip> (this), f] (int r)
        {
            if (safe == nullptr || r == 0 || f.isEmpty()) return;
            if (r == 2) { juce::File (f[0]).revealToUser(); return; }
            safe->chooser = std::make_unique<juce::FileChooser> ("Choose a folder for the files",
                                                                 juce::File::getSpecialLocation (juce::File::userDesktopDirectory));
            safe->chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                [f] (const juce::FileChooser& fc)
                {
                    const auto dir = fc.getResult();
                    if (dir == juce::File() || ! dir.isDirectory()) return;
                    for (const auto& s : f)
                    {
                        const juce::File src (s);
                        if (src.existsAsFile()) src.copyFileTo (dir.getNonexistentChildFile (src.getFileNameWithoutExtension(), ".wav", false));
                    }
                });
            if (safe->onDragged) safe->onDragged();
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

Window::Window (CarrionProcessor& p) : proc (p)
{
    setLookAndFeel (&look);
    setSize (kW, kH);
    bank = dsp().uiBank();
    seenRev = dsp().uiRev();

    // ---------------------------------------------------------------- the pads
    for (int i = 0; i < kPads; ++i)
    {
        auto& b = addBtn (Btn::pad, { 40 + (i % 4) * 95, 112 + (i / 4) * 72, 87, 64 });
        b.fontSize = 14.0f;
        b.text = [this, i] { return juce::String (bank.pads[i].name); };
        b.sub = [i] { return noteName (36 + i); };
        b.sigil = [this, i] { const auto& P = bank.pads[i]; return P.n > 0 ? P.L[0].body : -1; };
        b.isOn = [this, i] { return sel == i; };
        b.glowAmt = [this, i]
        {
            if ((view.held >> i) & 1u) return 0.35f;   // a loop held down
            if (flashPad != i) return 0.0f;
            return (float) juce::jlimit (0.0, 1.0, (flashUntil - juce::Time::getMillisecondCounterHiRes()) / 260.0);
        };
        b.onDown = [this, i]
        {
            proc.postEvent (Dsp::evPlay, (float) i, 0.9f);
            if (sel != i) { sel = i; layer = 0; showPad(); }
        };
        b.onUp = [this, i] { proc.postEvent (Dsp::evRelease, (float) i); };
        b.setTooltip ("Click to play and edit this pad (hold it for a loop). MIDI note " + juce::String (36 + i) + " plays it too.");
    }
    ring = std::make_unique<Ring> (view);
    addAndMakeVisible (*ring);
    ring->setBounds (40, 428, 372, 282);
    {
        auto& b = addBtn (Btn::plain, { 40, 722, 180, 34 });
        b.text = [] { return juce::String ("Silence all"); };
        b.onClick = [this] { proc.postEvent (Dsp::evPanic); };
        b.setTooltip ("Stops every sound at once, loops, tails and all.");
        auto& r = addBtn (Btn::plain, { 232, 722, 180, 34 });
        r.text = [] { return juce::String ("Restore all pads"); };
        r.onClick = [this, &r]
        {
            juce::PopupMenu m; m.setLookAndFeel (&look);
            m.addItem (1, "Put back all sixteen factory pads (Undo brings yours back)");
            juce::Component::SafePointer<Window> safe (this);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&r), [safe] (int res)
            {
                if (safe != nullptr && res == 1) { safe->bank = factoryBank(); safe->commit (true); safe->showPad(); }
            });
        };
        r.setTooltip ("Puts back the factory pads.");

        auto& un = addBtn (Btn::small, { 40, 766, 87, 32 });
        un.fontSize = 14.0f;
        un.text = [] { return juce::String ("Undo"); };
        un.isDim = [this] { return ! dsp().canUndo(); };
        un.onClick = [this] { if (dsp().uiUndo()) proc.padsEdited(); };
        un.setTooltip ("Takes back the last change to the pads.");
        auto& re = addBtn (Btn::small, { 135, 766, 87, 32 });
        re.fontSize = 14.0f;
        re.text = [] { return juce::String ("Redo"); };
        re.isDim = [this] { return ! dsp().canRedo(); };
        re.onClick = [this] { if (dsp().uiRedo()) proc.padsEdited(); };
        re.setTooltip ("Does again what Undo took back.");
        auto& sv = addBtn (Btn::small, { 230, 766, 87, 32 });
        sv.fontSize = 14.0f;
        sv.text = [] { return juce::String ("Save bank"); };
        sv.onClick = [this] { saveBank(); };
        sv.setTooltip ("Saves all sixteen pads as a .carrion file (plain text), to load in any session.");
        auto& ld = addBtn (Btn::small, { 325, 766, 87, 32 });
        ld.fontSize = 14.0f;
        ld.text = [] { return juce::String ("Load bank"); };
        ld.onClick = [this] { loadBank(); };
        ld.setTooltip ("Loads sixteen pads from a .carrion file. The master section stays as it is.");
    }

    // ---------------------------------------------------------------- the chosen pad
    {
        auto& b = addBtn (Btn::plain, { 464, 146, 80, 34 });
        b.text = [] { return juce::String ("Play"); };
        b.onDown = [this] { proc.postEvent (Dsp::evPlay, (float) sel, 0.9f); };
        b.onUp = [this] { proc.postEvent (Dsp::evRelease, (float) sel); };
        b.setTooltip ("Plays the pad while you hold it (a loop sounds until you let go).");
        auto& minus = addBtn (Btn::small, { 552, 146, 34, 34 });
        minus.fontSize = 18.0f;
        minus.text = [] { return juce::String ("-"); };
        minus.isDim = [this] { return bank.pads[sel].n <= 1; };
        minus.onClick = [this]
        {
            auto& P = bank.pads[sel];
            if (P.n > 1) { Dsp::setLayers (P, P.n - 1); commit (true); layer = juce::jmin (layer, P.n - 1); showPad(); }
        };
        minus.setTooltip ("Removes the last layer of this pad.");
        auto& plus = addBtn (Btn::small, { 654, 146, 34, 34 });
        plus.fontSize = 18.0f;
        plus.text = [] { return juce::String ("+"); };
        plus.isDim = [this] { return bank.pads[sel].n >= kLayers; };
        plus.onClick = [this]
        {
            auto& P = bank.pads[sel];
            if (P.n < kLayers) { layer = P.n; Dsp::setLayers (P, P.n + 1); commit (true); showPad(); }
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
            commit (true);
            layer = juce::jmin (layer, bank.pads[sel].n - 1); showPad();
        };
        rst.setTooltip ("Puts back this pad's factory sound.");
    }

    // the layer tabs
    for (int l = 0; l < kLayers; ++l)
    {
        auto& b = addBtn (Btn::tab, { 464 + l * 95, 216, 87, 44 });
        b.fontSize = 14.0f;
        b.text = [this, l]
        {
            const auto& P = bank.pads[sel];
            return l < P.n ? juce::String (l + 1) + "  " + bodyInfo (P.L[l].body).name : juce::String ("+ Add");
        };
        b.sub = [this, l]
        {
            const auto& P = bank.pads[sel];
            if (l >= P.n) return juce::String();
            const auto& L = P.L[l];
            const auto& B = bodyInfo (L.body);
            return L.on ? juce::String (B.actions[juce::jlimit (0, B.nActions - 1, L.action)]) : juce::String ("off");
        };
        b.sigil = [this, l] { const auto& P = bank.pads[sel]; return l < P.n ? P.L[l].body : -1; };
        b.isOn = [this, l] { return layer == l; };
        b.isDim = [this, l] { return l >= bank.pads[sel].n || ! bank.pads[sel].L[l].on; };
        b.onClick = [this, l]
        {
            auto& P = bank.pads[sel];
            if (l >= P.n) { Dsp::setLayers (P, l + 1); commit (true); }
            layer = l; showPad();
        };
    }
    // the bodies
    for (int t = 0; t < kNumBodies; ++t)
    {
        auto& b = addBtn (Btn::bodyBtn, { 464 + t * 63, 270, 57, 44 });
        b.fontSize = 13.0f;
        b.text = [t] { return juce::String (bodyInfo (t).name); };
        b.sigil = [t] { return t; };
        b.isOn = [this, t] { return lay().body == t; };
        b.onClick = [this, t] { if (lay().body != t) { edit (layer * Dsp::kFields + Dsp::fBody, t, true); showPad(); } };
        b.setTooltip (bodyInfo (t).how);
    }
    // the kind (or surface) and the action
    for (int k = 0; k < kMaxKinds; ++k)
    {
        auto& b = addBtn (Btn::small, { 464 + k * 75, 338, 71, 26 });
        b.fontSize = 13.0f;
        b.text = [this, k] { const auto& B = bodyInfo (lay().body); return k < B.nKinds ? juce::String (B.kinds[k]) : juce::String(); };
        b.isOn = [this, k] { return lay().kind == k; };
        b.onClick = [this, k] { if (k < bodyInfo (lay().body).nKinds) edit (layer * Dsp::kFields + Dsp::fKind, k, true); };
    }
    for (int a = 0; a < kMaxActions; ++a)
    {
        auto& b = addBtn (Btn::small, { 464 + (a % 3) * 126, 390 + (a / 3) * 30, 120, 26 });
        b.fontSize = 13.5f;
        b.text = [this, a]
        {
            const auto& L = lay(); const auto& B = bodyInfo (L.body);
            if (a >= B.nActions) return juce::String();
            return juce::String (B.actions[a]) + (isLoop (L.body, a) ? " (loop)" : "");
        };
        b.isOn = [this, a] { return lay().action == a; };
        b.onClick = [this, a] { if (a < bodyInfo (lay().body).nActions) { edit (layer * Dsp::kFields + Dsp::fAction, a, true); showPad(); } };
    }
    {
        auto& r = addBtn (Btn::plain, { 464, 456, 180, 32 });
        r.fontSize = 13.5f;
        r.text = [this]
        {
            const auto& L = lay();
            if (! L.loop()) return juce::String ("Release: none");
            return juce::String ("Release: ") + (L.rel >= 0 ? bodyInfo (L.body).actions[L.rel] : "stop");
        };
        r.isDim = [this] { return ! lay().loop(); };
        r.onClick = [this, &r] { if (lay().loop()) releaseMenu (&r); };
        r.setTooltip ("What a loop does when you let go of its note: a hover can land, or it just stops. Only for a loop.");
        auto& m = addBtn (Btn::plain, { 652, 456, 184, 32 });
        m.fontSize = 13.5f;
        m.text = [this] { return juce::String (kMoves[juce::jlimit (0, kNumMoves - 1, lay().move)]); };
        m.onClick = [this, &m] { moveMenu (&m); };
        m.setTooltip ("How the layer moves around you while it sounds: a fly-by passes with the pitch drop of its speed, an orbit circles you.");
    }
    // the layer's knobs: three across, the body in two rows, where and when in two more
    for (int k = 0; k < 10; ++k)
    {
        const auto& s = kKnobs[k];
        knobs.push_back (std::make_unique<PadFader> (s.lo, s.hi, s.def, s.step));
        auto& f = *knobs.back();
        addAndMakeVisible (f);
        const int row = k < 6 ? k / 3 : 2 + (k - 6) / 3, col = k < 6 ? k % 3 : (k - 6) % 3;
        f.setBounds (464 + col * 128, (k < 6 ? 518 : 540) + row * 48, 116, 44);
        const int field = s.field;
        f.onChange = [this, field] (double v, bool newStep) { edit (layer * Dsp::kFields + field, isPercent (field) ? v / 100.0 : v, newStep); };
        if (field == Dsp::fPitch) f.format = [] (double v) { return (v > 0.04 ? "+" : "") + juce::String (v, 1) + " st"; };
        else if (field == Dsp::fDelay) f.format = [] (double v) { return juce::String (juce::roundToInt (v)) + " ms"; };
        else if (field == Dsp::fAz) f.format = [] (double v) { return juce::String (juce::roundToInt (v)) + deg; };
        f.set (s.label, s.def, s.help);
    }
    {
        auto& on = addBtn (Btn::plain, { 720, 692, 116, 32 });
        on.fontSize = 14.0f;
        on.text = [this] { return juce::String (lay().on ? "Layer on" : "Layer off"); };
        on.isOn = [this] { return lay().on; };
        on.onClick = [this] { edit (layer * Dsp::kFields + Dsp::fOn, lay().on ? 0.0 : 1.0, true); };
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
    add (pHall, "Hall", xa, 108);           add (pHallSize, "Hall Size", xb, 108);
    add (pDrive, "Drive", xa, 156);         add (pTone, "Tone", xb, 156);
    add (pCut, "Low Cut", xa, 204);         add (pWidth, "Width", xb, 204);
    add (pVelocity, "Velocity", xa, 252);   add (pVolume, "Volume", xb, 252);

    // ---------------------------------------------------------------- Export
    for (int m = 0; m < 4; ++m)
    {
        auto& b = addBtn (Btn::small, { xa + m * 92, 428, 86, 30 });
        b.fontSize = 14.0f;
        b.text = [m] { return juce::String (kExportModes[m]); };
        b.isOn = [this, m] { return exportMode == m; };
        b.isDim = [this, m] { return m == 1 && ! bank.pads[sel].hasLoop(); };
        b.onClick = [this, m] { exportMode = m; for (auto& x : btns) x->refresh(); repaint (864, 74, 400, 734); };
        b.setTooltip (kExportHelp[m]);
    }
    exCount = std::make_unique<PadFader> (1.0, 16.0, 4.0, 1.0);
    addAndMakeVisible (*exCount);
    exCount->setBounds (xa, 470, 172, 44);
    exCount->set ("Files", 4.0, "How many variations (or loops) to render, 1 to 16. A ladder is always five files.");
    exLoop = std::make_unique<PadFader> (2.0, 12.0, 4.0, 0.5);
    addAndMakeVisible (*exLoop);
    exLoop->setBounds (xb, 470, 172, 44);
    exLoop->format = [] (double v) { return juce::String (v, 1) + " s"; };
    exLoop->set ("Loop length", 4.0, "About how long each loop is. A hovering wing is cut to a whole number of strokes, so it comes out near this.");
    {
        auto& b = addBtn (Btn::plain, { xa, 526, 172, 36 });
        b.text = [this] { return juce::String (renderer.busy() ? "Rendering..." : "Render"); };
        b.isDim = [this] { return exportMode == 1 && ! bank.pads[sel].hasLoop(); };
        b.onClick = [this] { startExport(); };
        b.setTooltip ("Renders the chosen pad in the background, in stereo at the session's rate, through the master section as it is set now.");
    }
    chip = std::make_unique<FilesChip>();
    addAndMakeVisible (*chip);
    chip->setBounds (xa, 576, 360, 54);
    chip->files = [this] { return shown; };
    chip->status = [this]
    {
        if (renderer.busy()) return "Rendering " + juce::String (juce::jmin (out->done.load() + 1, juce::jmax (1, out->total.load()))) + " of " + juce::String (out->total.load()) + "...";
        { std::lock_guard<std::mutex> g (out->m); if (out->note.isNotEmpty()) return out->note; }
        return juce::String ("Render, then drag the files from here");
    };
    chip->onDragged = [this] { if (! shown.isEmpty()) kept.addIfNotAlreadyThere (juce::File (shown[0]).getParentDirectory().getFullPathName()); };

    showPad();
    startTimerHz (30);
    timerCallback();
}

Window::~Window()
{
    stopTimer();
    renderer.stop();
    // every export that never went to the DAW (or into a folder of your own) is deleted with the window
    for (const auto& d : made)
        if (! kept.contains (d)) juce::File (d).deleteRecursively();
    setLookAndFeel (nullptr);
}

void Window::edit (int field, double value, bool newStep)
{
    Dsp::setField (bank.pads[sel], field, (float) value);
    commit (newStep);
}

void Window::commit (bool newStep)
{
    dsp().uiEdit (bank, newStep);
    seenRev = dsp().uiRev();
    proc.padsEdited();
    for (auto& b : btns) b->refresh();
    repaint (444, 74, 412, 734);
}

void Window::showPad()
{
    const auto& P = bank.pads[sel];
    layer = juce::jlimit (0, juce::jmax (0, P.n - 1), layer);
    const auto& L = P.L[layer];
    const double v[10] = { L.size * 100.0, L.effort * 100.0, L.weight * 100.0, L.wet * 100.0, L.dist * 100.0, L.vary * 100.0,
                           L.lvl * 100.0, L.pitch, L.dly, L.az };
    for (int k = 0; k < 10; ++k)
        knobs[(size_t) k]->set (k == 1 ? juce::String (effortLabel (L.body)) : juce::String (kKnobs[k].label), v[k], kKnobs[k].help);
    for (auto& b : btns) b->refresh();
    repaint (444, 74, 412, 734);
    repaint (864, 380, 400, 60);
}

void Window::copyMenu (juce::Component* from)
{
    juce::PopupMenu m; m.setLookAndFeel (&look);
    for (int i = 0; i < kPads; ++i) if (i != sel) m.addItem (i + 1, noteName (36 + i) + "  " + juce::String (bank.pads[i].name));
    juce::Component::SafePointer<Window> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (from), [safe] (int r)
    {
        if (safe == nullptr || r <= 0 || r > kPads) return;
        const int to = r - 1;
        safe->bank.pads[to] = safe->bank.pads[safe->sel];
        safe->commit (true);
        safe->sel = to; safe->showPad();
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
        if (safe != nullptr && r > 0) safe->edit (safe->layer * Dsp::kFields + Dsp::fMove, r - 1, true);
    });
}

void Window::releaseMenu (juce::Component* from)
{
    juce::PopupMenu m; m.setLookAndFeel (&look);
    const auto& L = lay(); const auto& B = bodyInfo (L.body);
    m.addItem (1, "Stop (nothing after the loop)", true, L.rel < 0);
    for (int a = 0; a < B.nActions; ++a)
        if (! isLoop (L.body, a)) m.addItem (a + 2, B.actions[a], true, L.rel == a);
    juce::Component::SafePointer<Window> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (from), [safe] (int r)
    {
        if (safe != nullptr && r > 0) safe->edit (safe->layer * Dsp::kFields + Dsp::fRel, r - 2, true);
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

void Window::saveBank()
{
    chooser = std::make_unique<juce::FileChooser> ("Save the pads as a bank",
        juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("My creatures.carrion"), "*.carrion");
    juce::Component::SafePointer<Window> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
        [safe] (const juce::FileChooser& fc)
        {
            if (safe == nullptr) return;
            const auto f = fc.getResult();
            if (f == juce::File()) return;
            const std::string s = safe->dsp().saveExtra();
            f.withFileExtension ("carrion").replaceWithText (juce::String::fromUTF8 (s.c_str(), (int) s.size()));
        });
}

void Window::loadBank()
{
    chooser = std::make_unique<juce::FileChooser> ("Load a bank of pads",
        juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.carrion");
    juce::Component::SafePointer<Window> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe] (const juce::FileChooser& fc)
        {
            if (safe == nullptr) return;
            const auto f = fc.getResult();
            if (! f.existsAsFile()) return;
            const bool ok = f.getSize() < 1024 * 1024 && safe->dsp().uiLoadText (f.loadFileAsString().toStdString());
            if (ok) { safe->proc.padsEdited(); return; }
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Carrion",
                                                    "That file is not a Carrion bank. Your pads are as they were.");
        });
}

Master Window::master() const
{
    Master m;
    m.hall = proc.getParam (pHall) / 100.0; m.hsize = proc.getParam (pHallSize) / 100.0;
    m.drive = proc.getParam (pDrive) / 100.0; m.tone = proc.getParam (pTone) / 100.0;
    m.cut = proc.getParam (pCut) / 100.0; m.width = proc.getParam (pWidth) / 100.0;
    m.vol = proc.getParam (pVolume) / 100.0;
    return m;
}

void Window::startExport()
{
    const Pad pad = bank.pads[sel];
    const int mode = exportMode;
    if (mode == 1 && ! pad.hasLoop())
    {
        { std::lock_guard<std::mutex> g (out->m); out->note = "This pad has no loop to export"; }
        chip->repaint();
        return;
    }
    const Master m = master();
    const double sr = (view.sampleRate >= 22050.0 && view.sampleRate <= 384000.0) ? view.sampleRate : 48000.0;
    const int n = mode >= 2 ? 5 : juce::jlimit (1, 16, juce::roundToInt (exCount->value()));
    const double loopSec = exLoop->value();
    const auto folder = sk::render::renderFolder ("Carrion")
                            .getNonexistentChildFile (juce::String (render::fileStem (pad.name)) + "_" + juce::Time::getCurrentTime().formatted ("%Y%m%d_%H%M%S"), "", false);
    made.add (folder.getFullPathName());
    const auto seed = (std::uint32_t) juce::Random::getSystemRandom().nextInt() | 1u;
    auto o = out;
    o->done.store (0); o->total.store (n);
    { std::lock_guard<std::mutex> g (o->m); o->note.clear(); }
    renderer.request ([o, pad, m, sr, mode, n, loopSec, folder, seed] (juce::File& res, const std::atomic<bool>& cancel) -> bool
    {
        auto e = std::make_unique<Engine>();
        e->prepare (sr);
        juce::StringArray files;
        std::vector<float> L, R;
        for (int k = 0; k < n; ++k)
        {
            if (cancel.load()) { folder.deleteRecursively(); return false; }
            const std::uint32_t s = mode >= 2 ? seed : seed + 0x9e3779b9u * (std::uint32_t) k;   // a ladder keeps one seed
            std::string tag; bool ok = false;
            if (mode == 0) { tag = render::twoDigits (k + 1); ok = render::renderShot (*e, pad, m, s, 1.0, 3.0, 30.0, L, R, &cancel); }
            else if (mode == 1) { tag = "Loop" + render::twoDigits (k + 1); ok = render::renderLoop (*e, pad, m, s, 1.0, loopSec, L, R, nullptr, &cancel); }
            else
            {
                tag = std::string (mode == 3 ? "Effort" : "Size") + std::to_string (k + 1);
                ok = render::renderShot (*e, render::ladderPad (pad, mode == 3, k), m, s, 1.0, 3.0, 30.0, L, R, &cancel);
            }
            if (cancel.load()) { folder.deleteRecursively(); return false; }
            if (ok && ! L.empty())
            {
                const auto f = folder.getChildFile (render::fileName (pad.name, tag));
                if (sk::render::writeWav (f, L, R, sr)) files.add (f.getFullPathName());
            }
            o->done.store (k + 1);
        }
        {
            std::lock_guard<std::mutex> g (o->m);
            o->files = files;
            o->note = files.isEmpty() ? juce::String ("Nothing came out: is every layer off?") : juce::String();
        }
        res = folder;
        return true;
    });
    exporting = true;
}

void Window::timerCallback()
{
    // the pads changed outside the window (a restore, a loaded bank, undo): take them
    if (dsp().uiRev() != seenRev) { seenRev = dsp().uiRev(); bank = dsp().uiBank(); showPad(); }
    if (proc.copyView (view))
    {
        if (view.hits != lastHits)
        {
            lastHits = view.hits;
            if (view.lastPad >= 0) { flashPad = view.lastPad; flashUntil = juce::Time::getMillisecondCounterHiRes() + 260.0; }
        }
    }
    if (renderer.doneCount() != seenDone)
    {
        seenDone = renderer.doneCount();
        std::lock_guard<std::mutex> g (out->m);
        shown = out->files;
        exporting = false;
        repaint (864, 636, 400, 170);
    }
    ring->repaint();
    chip->repaint();
    for (auto& b : btns) b->refresh();
    for (auto& f : faders) f->refresh();
    const int pi = proc.getPresetIndex(); const bool ed = proc.presetIsEdited();
    if (pi != lastPreset || ed != lastEdited) { lastPreset = pi; lastEdited = ed; repaint (presetArea.expanded (4)); }
}

void Window::paint (juce::Graphics& g)
{
    grimoire::background (g, getLocalBounds().toFloat());

    // header
    grimoire::title (g, "Carrion", "", juce::Rectangle<float> (40.0f, 12.0f, 200.0f, 52.0f), 44.0f);
    g.setColour (c::muted); g.setFont (grimoire::italic (16.0f));
    g.drawText ("Creature bodies in motion, every sound a physical model: wings, claws, scales, chitin, bone and flesh.",
                226, 22, 660, 36, juce::Justification::centredLeft, true);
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
    lab ("Layers", 464, 194, 372);
    const auto& L = P.L[juce::jlimit (0, juce::jmax (0, P.n - 1), layer)];
    const auto& B = bodyInfo (L.body);
    g.setColour (c::muted); g.setFont (disp (13.0f));
    g.drawText (B.kindLabel, 464, 320, 200, 16, juce::Justification::centredLeft, false);
    g.drawText (L.loop() ? "Action (a loop sounds while held)" : "Action", 464, 372, 372, 16, juce::Justification::centredLeft, false);
    lab ("The body", 464, 498, 372);
    lab ("Where and when", 464, 618, 372);
    g.setColour (c::muted); g.setFont (grimoire::italic (13.0f));
    g.drawFittedText (B.how, 464, 740, 372, 62, juce::Justification::topLeft, 4, 0.9f);

    // the master section
    lab ("Master", 884, 88, 360);
    g.setColour (c::muted); g.setFont (grimoire::italic (13.0f));
    g.drawFittedText ("MIDI notes 36 to 51 (C1 to Eb2) play the sixteen pads, and again every 16 notes, on any channel. "
                      "A loop sounds while its note is held and does its release when you let go. The output follows the track: "
                      "stereo, 5.1 or 7.1; the kit's LFE Send feeds the sub. Master presets leave the pads alone.",
                      884, 304, 360, 70, juce::Justification::topLeft, 5, 0.9f);

    // Export
    lab ("Export the chosen pad", 884, 400, 360);
    g.setColour (c::fg); g.setFont (body (14.0f));
    g.drawFittedText (juce::String (P.name) + (exportMode == 1 && ! P.hasLoop() ? ": no loop on this pad" : ""),
                      1072, 526, 172, 36, juce::Justification::centredLeft, 2, 0.85f);
    g.setColour (c::muted); g.setFont (grimoire::italic (13.0f));
    if (shown.isEmpty())
        g.drawFittedText (kExportHelp[exportMode], 884, 640, 360, 70, juce::Justification::topLeft, 5, 0.9f);
    else
    {
        juce::String list;
        for (int i = 0; i < juce::jmin (5, shown.size()); ++i) list << juce::File (shown[i]).getFileName() << "\n";
        if (shown.size() > 5) list << "and " << (shown.size() - 5) << " more";
        g.setColour (c::fg); g.setFont (body (13.0f));
        g.drawFittedText (list, 884, 640, 360, 100, juce::Justification::topLeft, 6, 0.85f);
    }
    g.setColour (c::muted); g.setFont (grimoire::italic (12.5f));
    g.drawFittedText ("Stereo, 24-bit, at the session's rate. Files you do not drag out (or save) are deleted when the window closes.",
                      884, 752, 360, 40, juce::Justification::topLeft, 2, 0.9f);

    grimoire::credit (g, juce::Rectangle<float> (16.0f, 814.0f, 1248.0f, 18.0f), c::muted, juce::Justification::centred);
}
