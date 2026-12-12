#include "PestilenceEditor.h"
#include <cmath>

using namespace pst;
using namespace pst::ui;

juce::AudioProcessorEditor* PestilenceTraits::createEditor (sk::SkProcessorBase& p)
{
    auto content = std::make_unique<Window> (static_cast<PestilenceProcessor&> (p));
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

    // A small drawing of each creature, seen from above, head up, in a box of side 1 (scaled into r)
    void drawKind (juce::Graphics& g, int kind, juce::Rectangle<float> r, juce::Colour col)
    {
        const float s = juce::jmin (r.getWidth(), r.getHeight());
        const float x0 = r.getCentreX() - s * 0.5f, y0 = r.getCentreY() - s * 0.5f;
        auto P = [&] (float x, float y) { return juce::Point<float> (x0 + x * s, y0 + y * s); };
        auto ell = [&] (float cx, float cy, float w, float h) { const auto p = P (cx - w * 0.5f, cy - h * 0.5f); g.fillEllipse (p.x, p.y, w * s, h * s); };
        auto ln = [&] (float ax, float ay, float bx, float by, float t) { g.drawLine ({ P (ax, ay), P (bx, by) }, t * s); };
        g.setColour (col);
        switch (kind)
        {
            case kRats:
            {
                ell (0.5f, 0.52f, 0.30f, 0.46f);                   // body
                ell (0.5f, 0.24f, 0.18f, 0.22f);                   // head
                ell (0.40f, 0.18f, 0.08f, 0.08f); ell (0.60f, 0.18f, 0.08f, 0.08f);   // ears
                juce::Path t; t.startNewSubPath (P (0.5f, 0.74f)); t.cubicTo (P (0.52f, 0.88f), P (0.72f, 0.86f), P (0.78f, 0.96f));
                g.strokePath (t, juce::PathStrokeType (0.035f * s, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                break;
            }
            case kFlies:
            {
                g.setColour (col.withAlpha (0.45f));
                ell (0.32f, 0.42f, 0.30f, 0.20f); ell (0.68f, 0.42f, 0.30f, 0.20f);   // wings
                g.setColour (col);
                ell (0.5f, 0.52f, 0.18f, 0.36f);                   // body
                ell (0.5f, 0.30f, 0.20f, 0.14f);                   // head and eyes
                break;
            }
            case kLocusts:
            {
                g.setColour (col.withAlpha (0.45f));
                juce::Path w; w.addTriangle (P (0.5f, 0.32f), P (0.32f, 0.92f), P (0.68f, 0.92f)); g.fillPath (w);
                g.setColour (col);
                ell (0.5f, 0.56f, 0.13f, 0.62f);                   // long body
                ell (0.5f, 0.20f, 0.14f, 0.14f);
                ln (0.44f, 0.52f, 0.20f, 0.36f, 0.03f); ln (0.20f, 0.36f, 0.16f, 0.78f, 0.03f);   // hind legs
                ln (0.56f, 0.52f, 0.80f, 0.36f, 0.03f); ln (0.80f, 0.36f, 0.84f, 0.78f, 0.03f);
                ln (0.47f, 0.14f, 0.36f, 0.04f, 0.02f); ln (0.53f, 0.14f, 0.64f, 0.04f, 0.02f);   // feelers
                break;
            }
            case kBeetles:
            {
                ell (0.5f, 0.56f, 0.46f, 0.56f);                   // shell
                ell (0.5f, 0.24f, 0.22f, 0.16f);                   // head
                g.setColour (c::bg); ln (0.5f, 0.32f, 0.5f, 0.82f, 0.025f);
                g.setColour (col);
                for (int i = 0; i < 3; ++i)
                {
                    const float y = 0.42f + 0.13f * (float) i;
                    ln (0.28f, y, 0.12f, y - 0.05f + 0.05f * (float) i, 0.025f); ln (0.72f, y, 0.88f, y - 0.05f + 0.05f * (float) i, 0.025f);
                }
                break;
            }
            case kSpiders:
            {
                ell (0.5f, 0.58f, 0.24f, 0.28f);                   // abdomen
                ell (0.5f, 0.38f, 0.16f, 0.16f);                   // head
                for (int i = 0; i < 4; ++i)
                {
                    const float y = 0.32f + 0.07f * (float) i, k = (float) i - 1.5f;
                    ln (0.45f, y, 0.22f, y - 0.10f + 0.04f * k, 0.022f); ln (0.22f, y - 0.10f + 0.04f * k, 0.08f, y + 0.08f * k, 0.022f);
                    ln (0.55f, y, 0.78f, y - 0.10f + 0.04f * k, 0.022f); ln (0.78f, y - 0.10f + 0.04f * k, 0.92f, y + 0.08f * k, 0.022f);
                }
                break;
            }
            case kBats:
            {
                juce::Path w;
                w.startNewSubPath (P (0.5f, 0.36f));
                w.lineTo (P (0.30f, 0.30f)); w.lineTo (P (0.06f, 0.40f)); w.lineTo (P (0.16f, 0.50f)); w.lineTo (P (0.26f, 0.48f));
                w.lineTo (P (0.34f, 0.60f)); w.lineTo (P (0.5f, 0.66f));
                w.lineTo (P (0.66f, 0.60f)); w.lineTo (P (0.74f, 0.48f)); w.lineTo (P (0.84f, 0.50f)); w.lineTo (P (0.94f, 0.40f));
                w.lineTo (P (0.70f, 0.30f)); w.closeSubPath();
                g.fillPath (w);
                ell (0.5f, 0.36f, 0.12f, 0.14f);
                juce::Path e; e.addTriangle (P (0.45f, 0.32f), P (0.47f, 0.22f), P (0.49f, 0.31f)); e.addTriangle (P (0.51f, 0.31f), P (0.53f, 0.22f), P (0.55f, 0.32f));
                g.fillPath (e);
                break;
            }
            case kMaggots:
            {
                for (int i = 0; i < 7; ++i)
                {
                    const float t = (float) i / 6.0f, a = -1.2f + 2.4f * t;
                    const float x = 0.5f + 0.28f * std::sin (a), y = 0.16f + 0.7f * t, w = 0.17f - 0.07f * std::abs (t - 0.35f);
                    ell (x, y, w, w * 0.9f);
                }
                break;
            }
            case kMoths:
            {
                g.setColour (col.withAlpha (0.55f));
                juce::Path w;
                w.addTriangle (P (0.5f, 0.34f), P (0.06f, 0.30f), P (0.20f, 0.66f));
                w.addTriangle (P (0.5f, 0.34f), P (0.94f, 0.30f), P (0.80f, 0.66f));
                w.addTriangle (P (0.5f, 0.50f), P (0.24f, 0.66f), P (0.40f, 0.82f));
                w.addTriangle (P (0.5f, 0.50f), P (0.76f, 0.66f), P (0.60f, 0.82f));
                g.fillPath (w);
                g.setColour (col);
                ell (0.5f, 0.52f, 0.11f, 0.42f);
                ln (0.48f, 0.32f, 0.36f, 0.16f, 0.02f); ln (0.52f, 0.32f, 0.64f, 0.16f, 0.02f);
                break;
            }
            default: break;
        }
    }

    juce::String formatParam (const sk::ParamInfo& p, float v)
    {
        if (p.choices != nullptr) return juce::String (p.choices[juce::jlimit (0, p.numChoices - 1, (int) std::lround (v))]);
        juce::String t = p.decimals > 0 ? juce::String (v, p.decimals) : juce::String (juce::roundToInt (v));
        const juce::String u (p.unit != nullptr ? p.unit : "");
        if (u.isEmpty()) return t;
        return u == "%" ? t + u : t + " " + u;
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
    const float gl = glowAmt ? juce::jlimit (0.0f, 1.0f, glowAmt()) : 0.0f;
    juce::Colour tc = c::fg, sc = c::muted;
    switch (style)
    {
        case bare: return;
        case plain:
            if (on) { box (g, r, hover ? c::accentHi : c::accent, juce::Colours::transparentBlack); tc = c::ink; sc = c::ink.withAlpha (0.7f); }
            else box (g, r, hover ? c::accent.withAlpha (0.18f) : juce::Colours::transparentBlack, c::accent.withAlpha (dim ? 0.3f : (hover ? 1.0f : 0.75f)));
            if (dim && ! on) { tc = c::muted; }
            break;
        case tab:
            if (on) { box (g, r, c::glow, c::accent); }
            else box (g, r, hover ? c::glow : c::bg, dim ? c::line.withAlpha (0.6f) : c::line);
            if (dim) { tc = c::muted; sc = c::muted.withAlpha (0.6f); }
            break;
        case action:
        {
            // an action: blood hairline, filled from the left while it runs
            box (g, r, hover ? c::glow : c::bg, on ? c::accent3 : (hover ? c::accent3.withAlpha (0.9f) : c::accent3.withAlpha (0.6f)));
            if (gl > 0.0f) { g.setColour (c::accent3.withAlpha (0.35f)); g.fillRect (r.reduced (1.0f).withWidth ((r.getWidth() - 2.0f) * (1.0f - gl))); }
            break;
        }
        case kind:
        {
            // a creature: its drawing over its name, lit in its colour when chosen
            box (g, r, on ? c::glow : (hover ? c::glow : c::bg), on ? tint : (hover ? tint.withAlpha (0.7f) : c::line));
            if (on) { g.setColour (tint); g.drawRoundedRectangle (r.reduced (1.5f), c::kRadius, 1.5f); }
            drawKind (g, icon, r.withTrimmedBottom (17.0f).reduced (4.0f, 4.0f), on ? tint : c::muted.withAlpha (hover ? 0.95f : 0.75f));
            g.setColour (on ? c::fg : c::muted); g.setFont (disp (13.0f));
            g.drawText (text ? text() : juce::String(), getLocalBounds().reduced (3, 2).removeFromBottom (16), juce::Justification::centred, false);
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
    if (on != lastOn || dim != lastDim || std::abs (gl - lastGlow) > 0.01f || t != lastText || s != lastSub)
    { lastOn = on; lastDim = dim; lastGlow = gl; lastText = t; lastSub = s; repaint(); }
}

//==============================================================================
Fader::Fader (PestilenceProcessor& p, int prm, const juce::String& l) : proc (p), param (prm), label (l)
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
    const auto v = formatParam (proc.info (param), proc.getParam (param));
    g.setFont (body (14.0f));
    const int vw = juce::jmax (30, (int) std::ceil (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), v)) + 2);
    g.setColour (c::fg);
    g.drawText (v, getWidth() - vw, 0, vw, 16, juce::Justification::centredRight, false);
    g.setFont (disp (14.0f));
    g.setColour (c::muted);
    g.drawText (label, 0, 0, getWidth() - vw - 4, 16, juce::Justification::centredLeft, true);
}

void Fader::refresh()
{
    const float v = proc.getParam (param);
    if (std::abs (v - last) > 1.0e-4f) { last = v; repaint (0, 0, getWidth(), 16); }
}

//==============================================================================
void Map::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    box (g, r, c::bg, c::line);
    const auto& v = view;
    const float cx = r.getCentreX(), cy = r.getCentreY();
    const float rad = r.getWidth() * 0.5f - 14.0f;

    // the scale follows the swarm (Distance and Spread), eased so a fader move does not jump the picture
    const float want = juce::jlimit (3.0f, 40.0f, (proc.getParam (pDistance) + 1.4f * proc.getParam (pSpread)) * 1.25f + 1.0f);
    range += (want - range) * 0.15f;
    const float k = rad / range;
    auto at = [&] (float x, float y) { return juce::Point<float> (cx + x * k, cy - y * k); };

    // distance rings at 1, 2, 5, 10, 20 m
    g.setFont (body (11.5f));
    for (float m : { 1.0f, 2.0f, 5.0f, 10.0f, 20.0f, 40.0f })
    {
        const float rr = m * k;
        if (rr > rad + 1.0f || rr < 14.0f) continue;
        g.setColour (c::line);
        g.drawEllipse (cx - rr, cy - rr, rr * 2.0f, rr * 2.0f, 1.0f);
        g.setColour (c::muted.withAlpha (0.7f));
        g.drawText (juce::String ((int) m) + " m", (int) (cx + rr * 0.707f) + 2, (int) (cy - rr * 0.707f) - 14, 40, 14, juce::Justification::centredLeft, false);
    }

    // the mass: a faint cloud per direction, as thick as the creatures it stands for
    for (int q = 0; q < kSectors; ++q)
    {
        const float n = v.cloudLvl[q];
        if (n < 0.05f) continue;
        const float a = v.cloudAz[q], d = juce::jlimit (0.3f, range, v.cloudDist[q]);
        const auto p = at (std::sin (a) * d, std::cos (a) * d);
        const float sz = juce::jlimit (18.0f, rad * 0.9f, (8.0f + 4.0f * std::sqrt (n)) * 0.5f + proc.getParam (pSpread) * k * 0.8f);
        const float al = juce::jlimit (0.0f, 0.32f, 0.05f + 0.035f * std::sqrt (n)) * juce::jlimit (0.0f, 1.0f, v.gate * 1.5f + 0.15f);
        juce::ColourGradient cg (c::accent2.withAlpha (al), p.x, p.y, c::accent2.withAlpha (0.0f), p.x + sz, p.y, true);
        g.setGradientFill (cg);
        g.fillEllipse (juce::Rectangle<float> (sz * 2.0f, sz * 2.0f).withCentre (p));
    }

    // where the behaviour puts the swarm's middle
    {
        const auto p = at (v.ax, v.ay);
        g.setColour (c::muted.withAlpha (0.6f));
        g.drawLine (p.x - 5.0f, p.y, p.x + 5.0f, p.y, 1.0f); g.drawLine (p.x, p.y - 5.0f, p.x, p.y + 5.0f, 1.0f);
    }

    // every agent: Kind A in ember, Kind B in old gold; a full voice is ringed
    const int ka = (int) std::lround (proc.getParam (pKindA));
    const float lit = juce::jlimit (0.25f, 1.0f, v.gate);
    for (int i = 0; i < v.n; ++i)
    {
        const float lv = juce::jlimit (0.0f, 1.0f, v.lv[i]);
        if (lv < 0.02f) continue;
        juce::Point<float> p = at (v.x[i], v.y[i]);
        p.x = juce::jlimit (r.getX() + 3.0f, r.getRight() - 3.0f, p.x); p.y = juce::jlimit (r.getY() + 3.0f, r.getBottom() - 3.0f, p.y);
        const juce::Colour col = v.kind[i] == ka ? c::accent : c::accent2;
        if (v.voiced[i])
        {
            g.setColour (col.withAlpha (lv * lit));
            g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre (p));
            g.setColour (col.withAlpha (0.6f * lv * lit));
            g.drawEllipse (juce::Rectangle<float> (10.0f, 10.0f).withCentre (p), 1.0f);
        }
        else
        {
            g.setColour (col.withAlpha (0.55f * lv * lit));
            g.fillEllipse (juce::Rectangle<float> (3.0f, 3.0f).withCentre (p));
        }
    }

    // you, facing up
    juce::Path head; head.addTriangle (cx, cy - 9.0f, cx - 6.0f, cy + 5.0f, cx + 6.0f, cy + 5.0f);
    g.setColour (c::fg); g.fillPath (head);

    // what is running
    g.setColour (c::muted); g.setFont (grimoire::italic (13.0f));
    g.drawText ("From above, you facing up", (int) r.getX() + 10, (int) r.getY() + 6, 180, 16, juce::Justification::centredLeft, false);
    g.drawText (juce::String (v.alive) + " creatures, " + juce::String (v.voices) + " voiced", (int) r.getRight() - 170, (int) r.getY() + 6, 160, 16, juce::Justification::centredRight, false);
    g.drawText (v.running ? juce::String ("Running") : juce::String ("Resting: Run, a held note or Hold wakes it"), (int) r.getX() + 10, (int) r.getBottom() - 22, (int) r.getWidth() - 20, 16, juce::Justification::centredLeft, false);
}

//==============================================================================
SetChip::SetChip()
{
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    setTooltip ("Drag this onto your DAW or a folder: all the files of the set go together. Right-click to save copies or show the folder.");
}

juce::Array<juce::File> SetChip::files() const
{
    juce::Array<juce::File> out;
    if (! folder) return out;
    const auto f = folder();
    if (! f.isDirectory()) return out;
    out = f.findChildFiles (juce::File::findFiles, false, "*.wav");
    out.sort();
    return out;
}

void SetChip::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    const bool isBusy = busy && busy();
    const auto fs = files();
    const bool ready = ! fs.isEmpty();
    const bool old = ready && stale && stale();
    const bool hover = isMouseOver() || dragging;
    box (g, r, hover && ready ? c::glow : c::bg, ready ? (hover ? c::accent2 : c::accent2.withAlpha (0.75f)) : c::line);

    // the progress of a render under way
    if (isBusy)
    {
        const float pr = progress ? juce::jlimit (0.0f, 1.0f, progress()) : 0.0f;
        g.setColour (c::accent2.withAlpha (0.18f));
        g.fillRect (r.reduced (1.0f).withWidth ((r.getWidth() - 2.0f) * pr));
    }

    // a small stack of sheets
    const float sx = r.getX() + 10.0f, sy = r.getCentreY() - 9.0f;
    for (int i = 2; i >= 0; --i)
    {
        const auto sh = juce::Rectangle<float> (sx + 3.0f * (float) i, sy + 3.0f * (float) (2 - i) - 2.0f, 12.0f, 15.0f);
        g.setColour (c::bg); g.fillRect (sh);
        g.setColour ((ready ? c::accent2 : c::muted).withAlpha (ready ? 0.9f : 0.5f)); g.drawRect (sh, 1.0f);
    }

    juce::String t;
    if (isBusy) t = "Rendering " + juce::String (juce::roundToInt (100.0f * (progress ? progress() : 0.0f))) + "%";
    else if (! ready) t = "Not rendered yet";
    else t = "Drag " + juce::String (fs.size()) + (fs.size() == 1 ? " file" : " files") + (old ? " (older settings)" : "");
    g.setColour (ready || isBusy ? c::fg : c::muted); g.setFont (body (14.0f));
    g.drawFittedText (t, getLocalBounds().withTrimmedLeft (34).withTrimmedRight (6), juce::Justification::centredLeft, 1, 0.8f);
}

void SetChip::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) showMenu();
}

void SetChip::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.mods.isPopupMenu() || e.getDistanceFromDragStart() < 5) return;
    const auto fs = files();
    if (fs.isEmpty()) return;
    juce::StringArray paths;
    for (const auto& f : fs) paths.add (f.getFullPathName());
    dragging = true;
    repaint();
    if (onKept) onKept (fs.getFirst().getParentDirectory());
    juce::DragAndDropContainer::performExternalDragDropOfFiles (paths, false, this,
        [safe = juce::Component::SafePointer<SetChip> (this)]
        {
            if (safe != nullptr) { safe->dragging = false; safe->repaint(); }
        });
}

void SetChip::showMenu()
{
    juce::PopupMenu m;
    const bool ok = ! files().isEmpty();
    m.addItem (1, "Save copies to a folder...", ok);
    m.addItem (2, "Show the files", ok);
    m.setLookAndFeel (&getLookAndFeel());
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
        [safe = juce::Component::SafePointer<SetChip> (this)] (int r)
        {
            if (safe == nullptr || r == 0) return;
            const auto fs = safe->files();
            if (fs.isEmpty()) return;
            if (r == 2) { fs.getFirst().revealToUser(); return; }
            if (safe->onKept) safe->onKept (fs.getFirst().getParentDirectory());
            safe->chooser = std::make_unique<juce::FileChooser> ("Choose a folder for the files", juce::File::getSpecialLocation (juce::File::userDesktopDirectory));
            safe->chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                [fs] (const juce::FileChooser& fc)
                {
                    const auto dest = fc.getResult();
                    if (dest == juce::File() || ! dest.isDirectory()) return;
                    for (const auto& f : fs) f.copyFileTo (dest.getChildFile (f.getFileName()));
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

Window::Window (PestilenceProcessor& p) : proc (p)
{
    setLookAndFeel (&look);
    setSize (kW, kH);

    // ---------------------------------------------------------------- the header: undo, redo, the preset arrows
    {
        auto& u = addBtn (Btn::plain, { 756, 21, 68, 34 });
        u.text = [] { return juce::String ("Undo"); };
        u.isDim = [this] { return proc.undoStack.empty(); };
        u.onClick = [this] { stepUndo (true); };
        u.setTooltip ("Takes back the last change made in this window (Ctrl or Cmd + Z). Up to 100 steps.");
        auto& r = addBtn (Btn::plain, { 832, 21, 68, 34 });
        r.text = [] { return juce::String ("Redo"); };
        r.isDim = [this] { return proc.redoStack.empty(); };
        r.onClick = [this] { stepUndo (false); };
        r.setTooltip ("Puts back what Undo took (Ctrl or Cmd + Shift + Z).");
        auto& pv = addBtn (Btn::plain, { 908, 21, 26, 34 });
        pv.text = [] { return juce::String ("<"); };
        pv.onClick = [this] { stepPreset (-1); };
        pv.setTooltip ("The previous preset.");
        auto& nx = addBtn (Btn::plain, { 1238, 21, 26, 34 });
        nx.text = [] { return juce::String (">"); };
        nx.onClick = [this] { stepPreset (1); };
        nx.setTooltip ("The next preset.");
        for (auto* b : { &pv, &nx }) b->fontSize = 14.0f;
        auto& pm = addBtn (Btn::bare, presetArea);   // the preset bar itself is painted by the window
        pm.onClick = [this] { presetMenu(); };
        pm.setTooltip ("Choose a preset, or save your own.");
    }

    // ---------------------------------------------------------------- the swarm, the actions, Run
    map = std::make_unique<Map> (view, proc);
    addAndMakeVisible (*map);
    map->setBounds (40, 108, 372, 372);

    static const char* const actionHelp[kNumActions] =
    {
        "Scatter: the swarm bursts outward from its middle, flees and settles again.",
        "Swarm passes: they stream in from one side, sweep past you and away.",
        "Gather: they stream in from all round to the swarm's middle and close in.",
        "Burst out of a hole: they pour out of a hole or a crack in front of you and spread."
    };
    static const char* const actionLabel[kNumActions] = { "Scatter", "Swarm passes", "Gather", "Burst out" };
    for (int a = 0; a < kNumActions; ++a)
    {
        auto& b = addBtn (Btn::action, { 40 + (a % 2) * 192, 512 + (a / 2) * 52, 180, 44 });
        b.text = [a] { return juce::String (actionLabel[a]); };
        b.sub = [a] { return "MIDI " + juce::String (kNoteScatter + a) + ", " + noteName (kNoteScatter + a); };
        b.isOn = [this, a] { return view.action == a; };
        b.glowAmt = [this, a] { return view.action == a ? 1.0f - juce::jlimit (0.0f, 1.0f, view.actionProg) : 0.0f; };
        b.onDown = [this, a] { proc.postEvent (Dsp::evAction, (float) a, 1.0f); };
        b.setTooltip (juce::String (actionHelp[a]) + " The swarm runs while the action plays, even when Run is Off.");
    }

    for (int i = 0; i < 3; ++i)
    {
        auto& b = addBtn (Btn::tab, { 40 + i * 126, 644, 120, 34 });
        b.text = [i] { return juce::String (kRunChoices[i]); };
        b.isOn = [this, i] { return (int) std::lround (proc.getParam (pRun)) == i; };
        b.onClick = [this, i] { proc.setParamFromUi (pRun, (float) i); };
        b.setTooltip (proc.paramHelp (pRun));
    }
    {
        auto& h = addBtn (Btn::plain, { 40, 688, 180, 34 });
        h.text = [] { return juce::String ("Hold"); };
        h.isOn = [this] { return view.hold; };
        h.onClick = [this] { proc.postEvent (Dsp::evHold, view.hold ? 0.0f : 1.0f); };
        h.setTooltip ("Keeps the swarm running while it is lit, whatever Run says, like a held note. It is not saved with the session.");
        auto& s = addBtn (Btn::plain, { 232, 688, 180, 34 });
        s.text = [] { return juce::String ("Silence"); };
        s.onClick = [this] { proc.postEvent (Dsp::evPanic); };
        s.setTooltip ("Lets go of Hold, held notes and a running action; the swarm fades out unless Run keeps it going.");
    }

    // ---------------------------------------------------------------- the creatures
    for (int which = 0; which < 2; ++which)
    {
        const int prm = which == 0 ? pKindA : pKindB;
        for (int k = 0; k < kNumKinds; ++k)
        {
            auto& b = addBtn (Btn::kind, { 464 + (k % 4) * 95, (which == 0 ? 106 : 254) + (k / 4) * 62, 87, 56 });
            b.icon = k;
            b.tint = which == 0 ? c::accent : c::accent2;
            b.text = [k] { return juce::String (kKindChoices[k]); };
            b.isOn = [this, prm, k] { return (int) std::lround (proc.getParam (prm)) == k; };
            b.isDim = [this, which] { return which == 1 && proc.getParam (pBlend) < 0.5f; };
            b.onClick = [this, prm, k] { proc.setParamFromUi (prm, (float) k); };
            b.setTooltip (juce::String (kindInfo (k).name) + ": " + kindInfo (k).how);
        }
    }

    auto add = [this] (int prm, const juce::String& label, juce::Rectangle<int> r)
    {
        faders.push_back (std::make_unique<Fader> (proc, prm, label));
        addAndMakeVisible (*faders.back());
        faders.back()->setBounds (r);
    };
    add (pBlend, "Blend", { 464, 382, 178, 40 });         add (pCount, "Count", { 658, 382, 178, 40 });
    add (pAgitation, "Agitation", { 464, 430, 372, 40 });
    add (pSpeed, "Speed", { 464, 478, 178, 40 });         add (pSize, "Size", { 658, 478, 178, 40 });

    for (int i = 0; i < kNumBehaviours; ++i)
    {
        auto& b = addBtn (Btn::tab, { 464 + (i % 3) * 126, 596 + (i / 3) * 42, 120, 36 });
        b.text = [i] { return juce::String (kBehaviourChoices[i]); };
        b.isOn = [this, i] { return (int) std::lround (proc.getParam (pBehaviour)) == i; };
        b.onClick = [this, i] { proc.setParamFromUi (pBehaviour, (float) i); };
        b.setTooltip (proc.paramHelp (pBehaviour));
    }
    for (int i = 0; i < kNumSurfaces; ++i)
    {
        auto& b = addBtn (Btn::tab, { 464 + (i % 3) * 126, 714 + (i / 3) * 42, 120, 36 });
        b.text = [i] { return juce::String (kSurfaceChoices[i]); };
        b.isOn = [this, i] { return (int) std::lround (proc.getParam (pSurface)) == i; };
        b.onClick = [this, i] { proc.setParamFromUi (pSurface, (float) i); };
        b.setTooltip (proc.paramHelp (pSurface));
    }

    // ---------------------------------------------------------------- place, and the export
    add (pDistance, "Distance", { 884, 106, 172, 40 });   add (pSpread, "Spread", { 1072, 106, 172, 40 });
    add (pHeight, "Height", { 884, 154, 172, 40 });       add (pRoom, "Room", { 1072, 154, 172, 40 });
    add (pSeed, "Seed", { 884, 202, 172, 40 });           add (pVolume, "Volume", { 1072, 202, 172, 40 });

    add (pLoopLen, "Loop Length", { 884, 280, 172, 40 }); add (pVariations, "Variations", { 1072, 280, 172, 40 });
    add (proc.lfeParam(), "LFE Send", { 884, 756, 172, 40 });
    {
        auto& hp = addBtn (Btn::plain, { 1144, 656, 100, 24 });
        hp.text = [] { return juce::String ("Headphones"); };
        hp.fontSize = 13.0f;
        hp.isOn = [this] { return proc.getParam (proc.headphonesParam()) > 0.5f; };
        hp.isDim = [this] { return view.fmt > 0; };
        hp.onClick = [this] { proc.setParamFromUi (proc.headphonesParam(), proc.getParam (proc.headphonesParam()) > 0.5f ? 0.0f : 1.0f); };
        hp.setTooltip ("On a stereo track: binaural for headphones, every creature placed round your head. The exports follow it. A 5.1 or 7.1 track ignores it.");
    }

    static const char* const renderHelp[kGroups] =
    {
        "Renders the swarm as it is now into one seamless loop of Loop Length: the end crossfades into the start, so it repeats with no seam.",
        "Renders the same loop (same seed, same length) at five Agitation steps, 0 25 50 75 100, for a game to crossfade between.",
        "Renders Variations takes of each of the four actions (Scatter, Swarm passes, Gather, Burst out), each starting and ending in silence."
    };
    for (int gI = 0; gI < kGroups; ++gI)
    {
        const int y = 356 + gI * 76;
        auto& b = addBtn (Btn::plain, { 884, y + 22, 110, 36 });
        b.text = [] { return juce::String ("Render"); };
        b.isDim = [this, gI] { return renderers[(size_t) gI].busy(); };
        b.onClick = [this, gI] { startRender (gI); };
        b.setTooltip (renderHelp[gI]);

        chips.push_back (std::make_unique<SetChip>());
        auto& ch = *chips.back();
        addAndMakeVisible (ch);
        ch.setBounds (1004, y + 22, 240, 36);
        ch.folder = [this, gI] { return renderers[(size_t) gI].latest(); };
        ch.busy = [this, gI] { return renderers[(size_t) gI].busy(); };
        ch.progress = [this, gI] { return ex[(size_t) gI].progress.load(); };
        ch.stale = [this, gI]
        {
            const auto now = snapshot();
            const auto& was = ex[(size_t) gI].madeFrom;
            if (was.size() != now.size()) return true;
            for (int i = 0; i < kNumParams; ++i)
            {
                if (i == pRun) continue;
                if (i == pVariations && gI != gActions) continue;
                if (i == pLoopLen && gI == gActions) continue;
                if (std::abs (was[(size_t) i] - now[(size_t) i]) > 1.0e-5f) return true;
            }
            return std::abs (was.back() - now.back()) > 1.0e-5f;   // headphones
        };
        ch.onKept = [this, gI] (const juce::File& f) { ex[(size_t) gI].kept.addIfNotAlreadyThere (f.getFullPathName()); };
    }

    setWantsKeyboardFocus (true);
    addMouseListener (this, true);   // a click anywhere in the window starts an undo step
    proc.undoSnap = undoShot();
    startTimerHz (30);
    timerCallback();
}

Window::~Window()
{
    stopTimer();
    for (auto& r : renderers) r.stop();
    // renders this window made that never went to the DAW or a folder are removed; older sets beyond 24 too
    for (auto& e : ex)
        for (const auto& path : e.written)
            if (! e.kept.contains (path)) juce::File (path).deleteRecursively();
    {
        auto sets = sk::render::renderFolder ("Pestilence").findChildFiles (juce::File::findDirectories, false);
        std::sort (sets.begin(), sets.end(), [] (const juce::File& a, const juce::File& b) { return a.getLastModificationTime() > b.getLastModificationTime(); });
        for (int i = 24; i < sets.size(); ++i) sets.getReference (i).deleteRecursively();
    }
    setLookAndFeel (nullptr);
}

// what a render is made from: every parameter and the Headphones switch
std::vector<float> Window::snapshot() const
{
    std::vector<float> v ((size_t) kNumParams + 1);
    for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = proc.getParam (i);
    v[(size_t) kNumParams] = proc.getParam (proc.headphonesParam());
    return v;
}

void Window::startRender (int group)
{
    const auto snap = snapshot();
    auto& e = ex[(size_t) group];
    e.madeFrom = snap;
    e.progress.store (0.0f);
    const double sr = proc.engineSampleRate() > 1000.0 ? proc.engineSampleRate() : 48000.0;
    const sk::OutMode mode = snap.back() > 0.5f ? sk::OutMode::binaural : sk::OutMode::stereo;
    static const char* const groupName[kGroups] = { "Loop", "Ladder", "Actions" };
    const auto dir = sk::render::renderFolder ("Pestilence").getChildFile (
        juce::String (groupName[group]) + "-" + juce::Time::getCurrentTime().formatted ("%Y%m%d-%H%M%S") + "-" + juce::String (juce::Random::getSystemRandom().nextInt (9000) + 1000));
    e.written.add (dir.getFullPathName());
    std::atomic<float>* prog = &e.progress;

    renderers[(size_t) group].request ([snap, sr, mode, group, dir, prog] (juce::File& out, const std::atomic<bool>& cancel) -> bool
    {
        const float* v = snap.data();
        if (! dir.createDirectory()) return false;
        bool ok = true;
        Clip clip;
        if (group == gLoop)
        {
            ok = renderLoop (v, sr, v[pLoopLen], -1.0, mode, clip, &cancel)
              && sk::render::writeWav (dir.getChildFile (loopName (v, 0)), clip.L, clip.R, sr);
            prog->store (1.0f);
        }
        else if (group == gLadder)
        {
            for (int st = 0; st < 5 && ok; ++st)
            {
                ok = renderLoop (v, sr, v[pLoopLen], kLadder[st], mode, clip, &cancel)
                  && sk::render::writeWav (dir.getChildFile (loopName (v, st + 1)), clip.L, clip.R, sr);
                prog->store ((float) (st + 1) / 5.0f);
            }
        }
        else
        {
            const int n = juce::jlimit (1, 16, (int) std::lround (v[pVariations]));
            for (int a = 0; a < kNumActions && ok; ++a)
                for (int k = 0; k < n && ok; ++k)
                {
                    ok = renderAction (v, sr, a, k, mode, clip, &cancel)
                      && sk::render::writeWav (dir.getChildFile (actionName (v, a, k)), clip.L, clip.R, sr);
                    prog->store ((float) (a * n + k + 1) / (float) (kNumActions * n));
                }
        }
        if (! ok || cancel.load()) { dir.deleteRecursively(); return false; }
        out = dir;
        return true;
    });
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
    m.addItem (100001, "Save as new preset...");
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
        else { pr.applyPreset (r - 1); safe->touchTicks = 30; }
    });
}

void Window::askName()
{
    auto* w = new juce::AlertWindow ("Save preset", "Name your preset. It keeps the creatures, where they are and how they move; Run and the export settings are not part of it.",
                                     juce::MessageBoxIconType::NoIcon, this);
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

void Window::stepPreset (int dir)
{
    const int n = proc.numPresets();
    if (n <= 0) return;
    const int cur = proc.getPresetIndex();
    const int next = cur < 0 ? (dir > 0 ? 0 : n - 1) : ((cur + dir) % n + n) % n;
    proc.applyPreset (next);
    touchTicks = 30;
}

// Undo / Redo of what is done in this window (not host automation): snapshots of every parameter, the kit's way
std::vector<float> Window::undoShot() const
{
    std::vector<float> v ((size_t) proc.numParams() + 3);   // with Headphones, LFE Send and Lock Randomness, as the kit does
    for (int i = 0; i < (int) v.size(); ++i) v[(size_t) i] = proc.getParam (i);
    return v;
}

void Window::trackUndo()
{
    auto cur = undoShot();
    auto& snap = proc.undoSnap;
    if (snap.size() != cur.size()) snap = cur;
    if (juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown()) return;   // mid-gesture
    if (juce::ModalComponentManager::getInstance()->getNumModalComponents() > 0) { touchTicks = 30; return; }
    if (cur != snap)
    {
        if (touchTicks > 0)
        {
            proc.undoStack.push_back (snap);
            if (proc.undoStack.size() > 100) proc.undoStack.erase (proc.undoStack.begin());
            proc.redoStack.clear();
        }
        snap = cur;   // automation and host changes fold in silently
    }
    if (touchTicks > 0) --touchTicks;
}

void Window::stepUndo (bool back)
{
    auto& from = back ? proc.undoStack : proc.redoStack;
    auto& to = back ? proc.redoStack : proc.undoStack;
    if (from.empty()) return;
    const auto target = from.back();
    from.pop_back();
    to.push_back (undoShot());
    for (int i = 0; i < (int) target.size() && i < proc.numParams() + 3; ++i)
        if (target[(size_t) i] != proc.getParam (i)) proc.setParamFromUi (i, target[(size_t) i]);
    proc.undoSnap = undoShot();
    touchTicks = 0;
}

void Window::mouseDown (const juce::MouseEvent&) { touchTicks = 30; }

bool Window::keyPressed (const juce::KeyPress& k)
{
    const auto m = k.getModifiers();
    const auto ch = juce::CharacterFunctions::toLowerCase ((juce::juce_wchar) k.getKeyCode());
    if (m.isCommandDown() && ch == 'z') { stepUndo (! m.isShiftDown()); return true; }
    if (m.isCommandDown() && ch == 'y') { stepUndo (false); return true; }
    return false;
}



void Window::timerCallback()
{
    proc.copyView (view);
    trackUndo();
    map->repaint();
    for (auto& b : btns) b->refresh();
    for (auto& f : faders) f->refresh();
    for (auto& ch : chips) ch->repaint();
    const int pi = proc.getPresetIndex(); const bool ed = proc.presetIsEdited();
    if (pi != lastPreset || ed != lastEdited) { lastPreset = pi; lastEdited = ed; repaint (presetArea.expanded (4)); }
    const int ka = (int) std::lround (proc.getParam (pKindA));
    if (ka != lastKindA) { lastKindA = ka; repaint (444, 520, 412, 60); }
    repaint (864, 640, 400, 160);   // the output meters and the limiter
}

void Window::paint (juce::Graphics& g)
{
    grimoire::background (g, getLocalBounds().toFloat());

    // header
    grimoire::title (g, "Pestilence", "", juce::Rectangle<float> (40.0f, 12.0f, 260.0f, 52.0f), 44.0f);
    g.setColour (c::muted); g.setFont (grimoire::italic (16.0f));
    g.drawFittedText ("Swarms round the listener, every creature synthesized from how it moves: claws, wings, legs, calls, bubbles.",
                      290, 16, 452, 44, juce::Justification::centredLeft, 2, 0.95f);
    {
        const auto r = presetArea.toFloat();
        box (g, r, c::bg, c::line);
        const int i = proc.getPresetIndex();
        g.setFont (disp (13.0f)); g.setColour (c::muted);
        g.drawText ("Preset", presetArea.getX() + 12, presetArea.getY(), 52, presetArea.getHeight(), juce::Justification::centredLeft, false);
        g.setFont (disp (17.0f)); g.setColour (c::fg);
        g.drawText ((i >= 0 ? proc.presetName (i) : juce::String ("Your own")) + (proc.presetIsEdited() ? " *" : ""),
                    presetArea.getX() + 64, presetArea.getY(), presetArea.getWidth() - 94, presetArea.getHeight(), juce::Justification::centredLeft, true);
        juce::Path tri; const float cx = r.getRight() - 20.0f, cy = r.getCentreY();
        tri.addTriangle (cx - 6.0f, cy - 3.0f, cx + 6.0f, cy - 3.0f, cx, cy + 4.0f);
        g.setColour (c::accent); g.fillPath (tri);
    }

    grimoire::panel (g, juce::Rectangle<float> (16.0f, 74.0f, 420.0f, 734.0f), c::kRadius);
    grimoire::panel (g, juce::Rectangle<float> (444.0f, 74.0f, 412.0f, 734.0f), c::kRadius);
    grimoire::panel (g, juce::Rectangle<float> (864.0f, 74.0f, 400.0f, 734.0f), c::kRadius);

    auto lab = [&g] (const juce::String& t, int x, int y, int w) { grimoire::heading (g, t, (float) x, (float) y, (float) w); };

    // the swarm
    lab ("The swarm", 40, 88, 372);
    lab ("Actions", 40, 492, 372);
    lab ("Run", 40, 624, 372);
    g.setColour (c::muted); g.setFont (grimoire::italic (13.0f));
    g.drawFittedText ("MIDI on any channel: C1 to Eb1 (36 to 39) fire the actions, velocity how hard; a note from E1 (40) up "
                      "runs the swarm while held, velocity an Agitation burst; the mod wheel adds Agitation.",
                      40, 732, 372, 66, juce::Justification::topLeft, 4, 0.9f);

    // the creatures
    lab ("Kind A", 464, 88, 372);
    lab ("Kind B", 464, 236, 372);
    {
        const int ka = juce::jlimit (0, kNumKinds - 1, (int) std::lround (proc.getParam (pKindA)));
        g.setColour (c::muted); g.setFont (grimoire::italic (13.0f));
        g.drawFittedText (kindInfo (ka).how, 464, 526, 372, 48, juce::Justification::topLeft, 3, 0.9f);
    }
    lab ("Behaviour", 464, 576, 372);
    lab ("Surface", 464, 694, 372);

    // place and export
    lab ("Place", 884, 88, 360);
    lab ("Export for games", 884, 254, 360);
    static const char* const gTitle[kGroups] = { "Seamless loop", "Agitation ladder", "Actions" };
    static const char* const gSub[kGroups] = { "one loop, crossfaded end to start", "five loops, Agitation 0 to 100", "each action, Variations takes" };
    for (int gI = 0; gI < kGroups; ++gI)
    {
        const int y = 356 + gI * 76;
        g.setColour (c::fg); g.setFont (disp (15.0f));
        g.drawText (gTitle[gI], 884, y, 150, 20, juce::Justification::centredLeft, false);
        g.setColour (c::muted); g.setFont (body (13.0f));
        g.drawText (gSub[gI], 1034, y, 210, 20, juce::Justification::centredRight, true);
    }
    {
        const double sr = proc.engineSampleRate() > 1000.0 ? proc.engineSampleRate() : 48000.0;
        const bool bin = proc.getParam (proc.headphonesParam()) > 0.5f;
        g.setColour (c::muted); g.setFont (grimoire::italic (13.0f));
        g.drawFittedText ("24-bit WAV at " + juce::String (sr / 1000.0, 1) + " kHz, " + (bin ? "binaural" : "stereo")
                          + ", named like Pestilence_Rats_Loop_Agit3.wav. Renders run in the background; "
                          "sets never dragged out are removed when the window closes.",
                          884, 584, 360, 50, juce::Justification::topLeft, 3, 0.9f);
    }

    // output: every speaker of the track and the limiter
    lab ("Output", 884, 644, 360);
    {
        const int fmt = juce::jlimit (0, 2, view.fmt);
        static const char* const fmtName[3] = { "Stereo", "5.1", "7.1" };
        static const char* const spk[8] = { "L", "R", "C", "LFE", "Ls", "Rs", "Lsr", "Rsr" };
        const bool bin = fmt == 0 && proc.getParam (proc.headphonesParam()) > 0.5f;
        g.setColour (c::muted); g.setFont (grimoire::italic (13.0f));
        g.drawText (juce::String (bin ? "Binaural" : fmtName[fmt]) + ", following the track", 884, 660, 250, 16, juce::Justification::centredLeft, false);
        const int nch = fmt == 2 ? 8 : fmt == 1 ? 6 : 2;
        const float w = 360.0f / 8.0f;
        for (int ch = 0; ch < 8; ++ch)
        {
            const float x = 884.0f + w * (float) ch;
            const bool used = ch < nch;
            const float lv = used ? juce::jlimit (0.0f, 1.0f, std::sqrt (view.peak[ch])) : 0.0f;
            box (g, { x + 2.0f, 684.0f, w - 4.0f, 44.0f }, c::bg, used ? c::line : c::line.withAlpha (0.4f));
            g.setColour (ch == 3 ? c::accent2 : c::accent);
            g.fillRect (x + 3.0f, 727.0f - 42.0f * lv, w - 6.0f, 42.0f * lv);
            g.setColour (used ? c::muted : c::muted.withAlpha (0.4f)); g.setFont (body (12.0f));
            g.drawText (spk[ch], (int) x, 730, (int) w, 14, juce::Justification::centred, false);
        }
        // the limiter, laid out like a fader beside LFE Send: name left, the gain it takes off right, a bar under them
        const float grDb = view.gr > 0.0f ? 20.0f * std::log10 (view.gr) : -24.0f;
        g.setColour (c::muted); g.setFont (disp (14.0f));
        g.drawText ("Limiter", 1072, 756, 90, 16, juce::Justification::centredLeft, false);
        g.setFont (body (14.0f)); g.setColour (c::fg);
        g.drawText (juce::String (grDb, 1) + " dB", 1164, 756, 80, 16, juce::Justification::centredRight, false);
        box (g, { 1072.0f, 780.0f, 172.0f, 6.0f }, c::bg, c::line);
        const float gw = 172.0f * juce::jlimit (0.0f, 1.0f, -grDb / 12.0f);
        g.setColour (c::accent3); g.fillRect (1244.0f - gw, 780.0f, gw, 6.0f);
    }

    grimoire::credit (g, juce::Rectangle<float> (16.0f, 814.0f, 1248.0f, 18.0f), c::muted, juce::Justification::centred);
}
