#include "GurdyEditor.h"
#include <cmath>
#include <cstring>

using namespace gdy;
using namespace gdy::ui;

namespace
{
    void gurdyPalette()
    {
        // Gurdy's own colour: rose madder (the illuminator's red, not Siegecraft's blood or Conjure's orange), vellum for
        // the melody, a dark oak behind the window (the hurdy-gurdy's wood)
        skc::grimoireAccent() = { juce::Colour (0xffd0606e), juce::Colour (0xfff0a0aa), juce::Colour (0xffe6cf9e), juce::Colour (0xff261015) };
    }
}

juce::AudioProcessorEditor* GurdyTraits::createEditor (sk::SkProcessorBase& p)
{
    gurdyPalette();
    skc::useSoftSkin();            // the soft skin (SkUI.h), as Beastiary
    skc::softBackTint = true;      // the window fades to dark oak from halfway down
    skc::softBackColour = juce::Colour (0xff3e2617);
    return sk::ui::makeEditor<GurdyEditor> (static_cast<GurdyProcessor&> (p));
}

namespace
{
    juce::Font disp (float h) { return grimoire::on() ? grimoire::display (h) : skc::title (h * 0.85f); }
    juce::Font sans (float h, bool bold = false) { return skc::sans (h, bold); }
    juce::Font ital (float h) { return grimoire::on() ? grimoire::italic (h) : skc::sans (h * 0.85f); }
    juce::Colour vellum() { return skc::grimoireAccent().second; }

    juce::String noteName (int m)
    {
        static const char* const n[] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
        return juce::String (n[((m % 12) + 12) % 12]) + juce::String (m / 12 - 1);
    }

    juce::String patName (int p) { return juce::String::charToString ((juce::juce_wchar) ('A' + juce::jlimit (0, kPats - 1, p))); }

    // the melody row's values in order, low to high: a hold, a rest, the ten degrees
    constexpr int kMelOrder[] = { -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10 };
    int melIndex (int v) { for (int i = 0; i < 12; ++i) if (kMelOrder[i] == v) return i; return 1; }

    // a soft cell: rounded, a fill and a hairline
    juce::Colour keyFill() { return sk::lightmode::on() && skc::panel.getPerceivedBrightness() > 0.5f ? skc::panel.brighter (0.25f) : skc::panel.darker (0.25f); }   // (paper keys are lighter than their card, dark ones deeper)
    void cellBox (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour fill, juce::Colour edge, float rad = 2.5f)
    {
        g.setColour (fill);
        grimoire::fillBox (g, r, rad);
        if (edge.getAlpha() > 0) { g.setColour (edge); grimoire::drawBox (g, r.reduced (0.5f), rad, 1.0f); }
    }

    void caption (juce::Graphics& g, const juce::String& t, juce::Rectangle<int> r, juce::Justification j = juce::Justification::centredLeft)
    {
        g.setColour (skc::brass);
        g.setFont (disp (13.0f).withExtraKerningFactor (0.14f));
        g.drawText (t, r, j, false);
    }

    juce::PopupMenu::Options menuAt (juce::Component* c) { return juce::PopupMenu::Options().withTargetComponent (c); }
}

bool gdy::ui::sameBank (const Bank& a, const Bank& b)
{
    if (a.cur != b.cur || a.chainOn != b.chainOn) return false;
    if (std::memcmp (a.chain, b.chain, sizeof (a.chain)) != 0) return false;
    for (int p = 0; p < kPats; ++p)
        if (std::memcmp (a.p[p].drums, b.p[p].drums, sizeof (a.p[p].drums)) != 0 || std::memcmp (a.p[p].mel, b.p[p].mel, sizeof (a.p[p].mel)) != 0
            || std::memcmp (a.p[p].macc, b.p[p].macc, sizeof (a.p[p].macc)) != 0 || std::memcmp (a.p[p].dx, b.p[p].dx, sizeof (a.p[p].dx)) != 0
            || std::memcmp (a.p[p].mx, b.p[p].mx, sizeof (a.p[p].mx)) != 0 || a.p[p].len != b.p[p].len || a.p[p].rate != b.p[p].rate) return false;
    return true;
}

//==============================================================================
void HoldPad::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    const bool on = held || (isOn && isOn());
    const bool hover = isMouseOver();
    if (on)
    {
        g.setColour (skc::brass.withAlpha (0.18f)); grimoire::fillBox (g, r.expanded (1.5f), 4.0f);
        cellBox (g, r, skc::brass.withAlpha (0.85f), skc::alert, 3.0f);
    }
    else cellBox (g, r, hover ? skc::panel.brighter (0.12f) : keyFill(), hover ? skc::brass.withAlpha (0.8f) : skc::line, 3.0f);
    const auto t = text ? text() : juce::String();
    const auto s = sub ? sub() : juce::String();
    g.setColour (on ? skc::bg : skc::text);
    g.setFont (disp (fontSize));
    if (s.isEmpty()) { g.drawFittedText (t, getLocalBounds().reduced (3, 1), juce::Justification::centred, 1, 0.75f); return; }
    g.drawFittedText (t, getLocalBounds().reduced (3, 1).withTrimmedRight (12), juce::Justification::centred, 1, 0.75f);
    g.setColour (on ? skc::bg.withAlpha (0.7f) : skc::dim);
    g.setFont (sans (9.5f));
    g.drawText (s, getLocalBounds().reduced (3, 1), juce::Justification::topRight, false);
}

void HoldPad::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) return;
    held = true;
    // the pads play softer the lower they are pressed
    const float vel = juce::jlimit (0.25f, 1.0f, 1.0f - 0.75f * (float) e.y / (float) juce::jmax (1, getHeight() - 1));
    if (onDown) onDown (vel);
    repaint();
}

void HoldPad::mouseUp (const juce::MouseEvent&)
{
    if (! held) return;
    held = false;
    if (onUp) onUp();
    repaint();
}

void HoldPad::releaseIfHeld()
{
    if (! held) return;
    held = false;
    if (onUp) onUp();
    repaint();
}

void HoldPad::refresh()
{
    const bool on = isOn && isOn();
    const auto t = text ? text() : juce::String(), s = sub ? sub() : juce::String();
    if (on != lastOn || t != lastText || s != lastSub) { lastOn = on; lastText = t; lastSub = s; repaint(); }
}

//==============================================================================
ValueBox::ValueBox (GurdyProcessor& p, int prm, const juce::String& l) : proc (p), param (prm), label (l)
{
    setSliderStyle (juce::Slider::RotaryVerticalDrag);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    setMouseDragSensitivity (prm == pTempo ? 360 : 200);
    setDoubleClickReturnValue (true, proc.info (param).def);
    if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (proc.state->getParameter (proc.info (param).id)))
        att = std::make_unique<juce::SliderParameterAttachment> (*rp, *this);
    setTooltip (proc.paramHelp (param));
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
}

void ValueBox::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    const bool live = ! follow && (isMouseOverOrDragging());
    cellBox (g, r, skc::panel.darker (live ? 0.05f : 0.3f), live ? skc::brass : skc::line, 3.0f);
    g.setFont (sans (10.0f)); g.setColour (skc::dim);
    g.drawText (follow ? juce::String ("Host") : label, 6, 0, getWidth() - 8, getHeight(), juce::Justification::centredLeft, false);
    g.setFont (sans (11.5f, true)); g.setColour (follow ? skc::dim : skc::text);
    juce::String v;
    if (param == pTempo) { const double b = follow ? bpm : getValue(); v = juce::String (juce::roundToInt (b)); }
    else v = juce::String (juce::roundToInt (getValue())) + " %";
    g.drawText (v, 4, 0, getWidth() - 9, getHeight(), juce::Justification::centredRight, false);
}

void ValueBox::refresh (bool f, double hostBpm)
{
    if (param != pTempo) return;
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
float SeqGrid::pitch() const
{
    // twelve drum rows and a melody row half as tall again
    return (float) (getHeight() - headH - 2) / 13.5f;
}

juce::Rectangle<int> SeqGrid::cell (int r, int s) const
{
    // s is the column on the page (0 to 15)
    const float cw = (float) (getWidth() - labelW) / 16.0f, p = pitch();
    const float y0 = (float) headH + (r < 12 ? (float) r * p : 12.0f * p + 2.0f);
    const float h = r < 12 ? p : p * 1.5f;
    const int x0 = labelW + juce::roundToInt ((float) s * cw), x1 = labelW + juce::roundToInt ((float) (s + 1) * cw) - 2;
    const int gap = p > 20.0f ? 3 : 2;
    return { x0, juce::roundToInt (y0), x1 - x0, juce::jmax (4, juce::roundToInt (h) - gap) };
}

juce::Rectangle<int> SeqGrid::pageTab (int k) const
{
    // four page tabs in the corner above the row names
    const int w = juce::jmax (12, (labelW - 8) / 4);
    return { k * w, 0, w - 2, juce::jmax (8, headH - 1) };
}

bool SeqGrid::hit (juce::Point<int> p, int& r, int& s) const
{
    // r: the row (12 the melody); s: the step in the pattern (the page's column plus the page)
    for (r = 0; r < 13; ++r)
        for (int c = 0; c < 16; ++c)
            if (cell (r, c).expanded (1).contains (p)) { s = page * 16 + c; return true; }
    return false;
}

void SeqGrid::followStep()
{
    if (step < 0 || isMouseOver (true) || juce::Time::getMillisecondCounter() - pagePicked < 4000) return;
    const int pg = juce::jlimit (0, 3, step / 16);
    if (pg != page) { page = pg; repaint(); }
}

void SeqGrid::paint (juce::Graphics& g)
{
    const Pattern& pt = pat();
    const float p = pitch();
    const float fs = juce::jlimit (10.5f, 15.0f, p * 0.92f);
    const int len = pt.length(), spb = stepsPerBeat (pt.stepRate()), used = pagesUsed();
    if (page >= 4) page = 3;
    // the column playing: a soft light down the whole grid
    if (step >= 0 && step / 16 == page)
    {
        const auto top = cell (0, step % 16), bot = cell (12, step % 16);
        g.setColour (skc::brass.withAlpha (0.12f));
        grimoire::fillBox (g, juce::Rectangle<int> (top.getX() - 1, 0, top.getWidth() + 2, bot.getBottom() + 1).toFloat(), 3.0f);
    }
    // the pages: the one on show lit, the one playing marked, the ones past the length faint
    for (int k = 0; k < 4; ++k)
    {
        const auto rc = pageTab (k).toFloat();
        const bool on = k == page, live = k < used, playing = step >= 0 && step / 16 == k;
        cellBox (g, rc, on ? skc::brass : playing ? skc::spark.withAlpha (0.35f) : skc::bg.withAlpha (0.4f), live ? skc::brass.withAlpha (on ? 1.0f : 0.6f) : skc::line.withAlpha (0.5f), 2.0f);
        g.setColour (on ? skc::bg : live ? skc::text : skc::dim.withAlpha (0.6f));
        g.setFont (sans (juce::jlimit (9.0f, 13.0f, rc.getHeight() * 0.85f), true));
        g.drawText (juce::String (k + 1), rc, juce::Justification::centred, false);
    }
    // step numbers, the beats brighter
    for (int c = 0; c < 16; ++c)
    {
        const int s = page * 16 + c;
        const auto rc = cell (0, c);
        g.setColour (s == step ? skc::spark : s >= len ? skc::dim.withAlpha (0.45f) : s % spb == 0 ? skc::text : skc::dim);
        g.setFont (sans (juce::jlimit (10.0f, 13.0f, fs - 0.5f), s % spb == 0));
        g.drawText (juce::String (s + 1), rc.getX(), 0, rc.getWidth(), headH, juce::Justification::centred, false);
    }

    const auto melCol = vellum();
    for (int r = 0; r < 13; ++r)
    {
        const auto first = cell (r, 0);
        g.setColour (r < 12 ? skc::dim : melCol);
        g.setFont (disp (r < 12 ? fs : fs + 1.0f));
        g.drawFittedText (r < 12 ? juce::String (kKitNames[r]) : juce::String ("Melody"), 0, first.getY() - 2, labelW - 6, first.getHeight() + 4,
                          juce::Justification::centredLeft, 1, 0.8f);
        for (int c = 0; c < 16; ++c)
        {
            const int s = page * 16 + c;
            const bool past = s >= len;   // past the length: kept, not played
            const auto rc = cell (r, c).toFloat();
            const bool now = s == step;
            const juce::Colour empty = (s / spb) % 2 == 0 ? skc::bg.withAlpha (past ? 0.2f : 0.55f) : skc::panel.withAlpha (past ? 0.2f : 0.55f);
            juce::Colour fill = empty; juce::String t; bool acc = false, lit = false;
            const std::uint8_t x = r < 12 ? pt.dx[r][s] : pt.mx[s];
            if (r < 12) { if (pt.drums[r][s]) { lit = true; acc = pt.drums[r][s] == 2; fill = now ? skc::spark : acc ? skc::alert : skc::brass; } }
            else
            {
                const int v = pt.mel[s];
                if (v > 0) { lit = true; fill = now ? skc::spark : melCol; t = juce::String (v); acc = pt.macc[s] != 0; }
                else if (v == -1) fill = melCol.withAlpha (0.28f);
            }
            // a hit that may not play is drawn paler, as likely as it is
            if (lit && sx::chance (x) != 0) fill = fill.withMultipliedAlpha ((float) (0.35 + 0.65 * sx::chanceOf (x)));
            if (past) fill = fill.withMultipliedAlpha (0.4f);
            cellBox (g, rc, fill, lit ? juce::Colours::transparentBlack : skc::line.withAlpha (past ? 0.3f : 0.7f), p > 20.0f ? 3.0f : 2.0f);
            if (acc)
            {
                // an accent: a notch in the top corner
                const float n = juce::jmin (8.0f, rc.getHeight() * 0.6f);
                juce::Path tri; tri.addTriangle (rc.getRight() - n, rc.getY(), rc.getRight(), rc.getY(), rc.getRight(), rc.getY() + n);
                g.setColour (skc::bg.withAlpha (0.85f)); g.fillPath (tri);
            }
            if (lit)
            {
                // repeats: a tick for each hit along the foot; an octave: a bar at the top (up) or the foot (down)
                const int rep = sx::repeats (x);
                g.setColour (skc::bg.withAlpha (0.85f));
                if (rep > 1)
                {
                    const float tw = juce::jmax (1.5f, rc.getWidth() / 12.0f), th = juce::jmax (2.0f, rc.getHeight() * 0.22f);
                    for (int k = 0; k < rep; ++k) g.fillRect (rc.getX() + 2.0f + (float) k * tw * 2.0f, rc.getBottom() - th - 1.0f, tw, th);
                }
                if (r == 12 && sx::octave (x) != 0)
                {
                    const float bw = rc.getWidth() * 0.5f;
                    g.fillRect (rc.getX() + 1.0f, sx::octave (x) > 0 ? rc.getY() + 1.0f : rc.getBottom() - 3.0f, bw, 2.0f);
                }
            }
            if (r == 12 && pt.mel[s] == -1) { g.setColour (melCol.withAlpha (past ? 0.4f : 0.9f)); g.fillRect (rc.withSizeKeepingCentre (juce::jmin (12.0f, rc.getWidth() * 0.4f), 2.0f)); }   // a hold
            if (t.isNotEmpty()) { g.setColour (skc::bg); g.setFont (sans (juce::jmin (13.0f, rc.getHeight() * 0.8f), true)); g.drawText (t, rc, juce::Justification::centred, false); }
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
    proc.postEvent (Dsp::evMelCell, (float) (bank.cur * kMaxSteps + s), (float) v, accent ? 1.0f : 0.0f);
}

void SeqGrid::setExtra (int r, int s, std::uint8_t x)
{
    if (r < 12) pat().dx[r][s] = x; else pat().mx[s] = x;
    proc.postEvent (Dsp::evStepX, (float) (bank.cur * kMaxSteps + s), (float) (r < 12 ? r : -1), (float) x);
}

// A step's menu: the melody's degree or the drum's hit, the accent, and how it plays (chance, repeats, octave)
void SeqGrid::stepMenu (int r, int s)
{
    const Pattern& pt = pat();
    const std::uint8_t x = r < 12 ? pt.dx[r][s] : pt.mx[s];
    juce::PopupMenu m;
    m.addSectionHeader ((r < 12 ? juce::String (kKitNames[r]) : juce::String ("Melody")) + ", step " + juce::String (s + 1));
    if (r < 12)
    {
        m.addItem (1, "Off", true, pt.drums[r][s] == 0);
        m.addItem (2, "Hit", true, pt.drums[r][s] == 1);
        m.addItem (3, "Accented hit", true, pt.drums[r][s] == 2);
    }
    else
    {
        const int cur = pt.mel[s]; const bool acc = pt.macc[s] != 0;
        m.addItem (100, "Rest", true, cur == 0);
        m.addItem (99, "Hold the note before", true, cur == -1);
        juce::PopupMenu deg;
        for (int d = 1; d <= 10; ++d) deg.addItem (100 + d, juce::String (d) + "   " + (noteOf ? noteName (noteOf (d)) : juce::String()), true, cur == d);
        m.addSubMenu ("Degree", deg);
        m.addItem (200, "Accent", cur > 0, acc);
    }
    m.addSeparator();
    juce::PopupMenu ch, rp;
    static const char* const chances[4] = { "Always", "75 %", "50 %", "25 %" };
    for (int k = 0; k < 4; ++k) ch.addItem (300 + k, chances[k], true, sx::chance (x) == k);
    for (int k = 1; k <= 4; ++k) rp.addItem (310 + k, k == 1 ? juce::String ("Once") : juce::String (k) + " times", true, sx::repeats (x) == k);
    m.addSubMenu ("Chance", ch);
    m.addSubMenu ("Repeats", rp);
    if (r == 12)
    {
        juce::PopupMenu oc;
        oc.addItem (320, "As written", true, sx::octave (x) == 0);
        oc.addItem (321, "An octave up", true, sx::octave (x) > 0);
        oc.addItem (322, "An octave down", true, sx::octave (x) < 0);
        m.addSubMenu ("Octave", oc);
    }
    juce::Component::SafePointer<SeqGrid> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (cell (r, s % 16))), [safe, r, s] (int res)
    {
        if (safe == nullptr || res <= 0) return;
        if (safe->beginEdit) safe->beginEdit();
        const auto& p = safe->pat();
        const std::uint8_t cx = r < 12 ? p.dx[r][s] : p.mx[s];
        if (res >= 300)
        {
            int c = sx::chance (cx), n = sx::repeats (cx), o = sx::octave (cx);
            if (res < 310) c = res - 300; else if (res < 320) n = res - 310; else o = res == 321 ? 1 : res == 322 ? -1 : 0;
            safe->setExtra (r, s, sx::make (c, n, o));
            // a chance or a repeat on an empty drum step makes it a hit
            if (r < 12 && p.drums[r][s] == 0) safe->setDrum (r, s, 1);
        }
        else if (r < 12) safe->setDrum (r, s, res - 1);
        else if (res == 200) safe->setMel (s, p.mel[s], p.macc[s] == 0);
        else safe->setMel (s, res - 100, p.macc[s] != 0 && res > 100);
        safe->repaint();
    });
}

void SeqGrid::mouseDown (const juce::MouseEvent& e)
{
    int r, s;
    dragRow = -1; melStep = -1;
    for (int k = 0; k < 4; ++k)
        if (pageTab (k).expanded (1).contains (e.getPosition()))
        {
            page = k; pagePicked = juce::Time::getMillisecondCounter();
            repaint();
            return;
        }
    if (! hit (e.getPosition(), r, s)) return;
    if (e.mods.isPopupMenu()) { stepMenu (r, s); return; }
    if (r < 12)
    {
        if (beginEdit) beginEdit();
        dragValue = pat().drums[r][s] ? 0 : 1;
        setDrum (r, s, dragValue);
        if (dragValue == 0 && pat().dx[r][s] != 0) setExtra (r, s, 0);   // an emptied step forgets how it played
        dragRow = r;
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
    if (dragValue == 0 && pat().dx[r][s] != 0) setExtra (r, s, 0);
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
    const float cw = (float) (getWidth() - labelW) / 16.0f;
    const int x0 = labelW + juce::roundToInt ((float) k * cw), x1 = labelW + juce::roundToInt ((float) (k + 1) * cw) - 2;
    return { x0, 0, x1 - x0, getHeight() };
}

void ChainRow::paint (juce::Graphics& g)
{
    if (bank == nullptr) return;
    g.setColour (bank->chainOn ? skc::brass : skc::dim);
    g.setFont (disp (juce::jlimit (11.0f, 15.0f, (float) getHeight() * 0.8f)));
    g.drawText ("Chain", 0, 0, labelW - 6, getHeight(), juce::Justification::centredLeft, false);
    // the place playing, counted over the filled slots
    int filled = -1;
    for (int k = 0; k < kChain; ++k)
    {
        const auto rc = slot (k).toFloat();
        const int v = bank->chain[k];
        if (v >= 0) ++filled;
        const bool now = bank->chainOn && v >= 0 && filled == playing;
        if (v < 0) cellBox (g, rc, skc::bg.withAlpha (0.4f), skc::line.withAlpha (0.6f));
        else cellBox (g, rc, now ? skc::spark : skc::brass.withAlpha (bank->chainOn ? 0.35f : 0.15f), now ? juce::Colours::transparentBlack : skc::brass.withAlpha (bank->chainOn ? 0.8f : 0.4f));
        if (v >= 0)
        {
            g.setColour (now ? skc::bg : bank->chainOn ? skc::text : skc::dim);
            g.setFont (sans (juce::jlimit (10.0f, 14.0f, rc.getHeight() * 0.8f), true));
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
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    const bool ok = ! ready || ready();
    const bool hot = ok && (dragging || isMouseOver());
    cellBox (g, r, hot ? skc::brass.withAlpha (0.2f) : keyFill(), skc::brass.withAlpha (ok ? (hot ? 1.0f : 0.7f) : 0.25f), 3.0f);
    // a little scroll, the house's sign for "drag me out"
    const float sx = r.getX() + 7.0f, sy = r.getCentreY() - 7.0f;
    g.setColour (vellum().withAlpha (ok ? 0.9f : 0.3f));
    g.fillRoundedRectangle (sx + 3.0f, sy + 2.0f, 9.0f, 10.0f, 1.5f);
    g.fillRoundedRectangle (sx, sy, 3.0f, 14.0f, 1.5f);
    g.fillRoundedRectangle (sx + 12.0f, sy, 3.0f, 14.0f, 1.5f);
    g.setColour (ok ? skc::text : skc::dim.withAlpha (0.6f)); g.setFont (disp (12.5f));
    g.drawFittedText (text ? text() : juce::String(), getLocalBounds().withTrimmedLeft (26).reduced (2, 1), juce::Justification::centredLeft, 1, 0.75f);
}

void DragOut::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu() || ! folder) return;
    juce::PopupMenu m;
    m.addItem (1, "Show the folder");
    juce::Component::SafePointer<DragOut> safe (this);
    m.showMenuAsync (menuAt (this), [safe] (int r)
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
namespace
{
    // The gear on the plate's strip
    class GearButton : public juce::Button
    {
    public:
        GearButton() : juce::Button ("Playing settings") { setTooltip ("Pitch bend range, what the mod wheel moves, and the MIDI map."); }
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const auto c = getLocalBounds().toFloat().getCentre();
            g.setColour (down ? skc::text : (over ? skc::text.withAlpha (0.9f) : skc::brass));
            for (int i = 0; i < 8; ++i)
            {
                const float a = (float) i / 8.0f * juce::MathConstants<float>::twoPi;
                g.drawLine (c.x + 5.0f * std::sin (a), c.y - 5.0f * std::cos (a), c.x + 7.5f * std::sin (a), c.y - 7.5f * std::cos (a), 2.0f);
            }
            g.drawEllipse (c.x - 5.0f, c.y - 5.0f, 10.0f, 10.0f, 1.4f);
            g.drawEllipse (c.x - 2.0f, c.y - 2.0f, 4.0f, 4.0f, 1.1f);
        }
    };

    // The gear's pop-up: how the instrument plays from MIDI
    class PlayingPanel : public juce::Component
    {
    public:
        explicit PlayingPanel (sk::SkProcessorBase& p)
        {
            bend = std::make_unique<sk::ui::Row> (p, pBendRange, "Pitch bend range");
            bend->setStacked (true);
            addAndMakeVisible (*bend);
            wheel = std::make_unique<sk::ui::ChoiceGrid> (p, pWheel, 5);
            addAndMakeVisible (*wheel);
            midi = std::make_unique<sk::ui::Note> (
                "Channel 10 plays the kit from note 36 (the twelve pads, again every octave; 35 to 32 are General MIDI's kick, bell and clicks), "
                "notes 24 to 31 hold the punch-ins and 12 to 15 choose pattern A to D. Every other channel plays the instrument, with pitch bend, "
                "the mod wheel and the sustain pedal.");
            addAndMakeVisible (*midi);
            const int w = 330;
            bend->setBounds (14, 30, w - 28, 30);
            wheel->setBounds (14, 92, w - 28, 26);
            const int nh = midi->heightFor (w - 28);
            midi->setBounds (14, 152, w - 28, nh);
            setSize (w, 152 + nh + 12);
            sk::motion::decorateSliders (*this);
        }
        void paint (juce::Graphics& g) override
        {
            g.fillAll (skc::panel);
            caption (g, "PLAYING", { 14, 8, 300, 16 });
            caption (g, "MOD WHEEL MOVES", { 14, 70, 300, 16 });
            caption (g, "MIDI", { 14, 130, 300, 16 });
        }
    private:
        std::unique_ptr<sk::ui::Row> bend;
        std::unique_ptr<sk::ui::ChoiceGrid> wheel;
        std::unique_ptr<sk::ui::Note> midi;
    };

    // Pads in a grid (the melody's degrees, the kit, the punch-ins), laid out to the component's size
    class PadGrid : public juce::Component
    {
    public:
        PadGrid (int c, int r, int g = 3) : cols (c), rows (r), gap (g) {}
        HoldPad& add()
        {
            pads.push_back (std::make_unique<HoldPad>());
            addAndMakeVisible (*pads.back());
            return *pads.back();
        }
        void resized() override
        {
            const float cw = (float) (getWidth() + gap) / (float) cols, rh = (float) (getHeight() + gap) / (float) rows;
            for (int i = 0; i < (int) pads.size(); ++i)
            {
                const int c = i % cols, r = i / cols;
                const int x0 = juce::roundToInt ((float) c * cw), x1 = juce::roundToInt ((float) (c + 1) * cw) - gap;
                const int y0 = juce::roundToInt ((float) r * rh), y1 = juce::roundToInt ((float) (r + 1) * rh) - gap;
                pads[(size_t) i]->setBounds (x0, y0, x1 - x0, y1 - y0);
            }
        }
        std::vector<std::unique_ptr<HoldPad>> pads;
    private:
        int cols, rows, gap;
    };

    // The four shape controls of every instrument, stacked in four places (only the chosen instrument's show)
    class ShapeBox : public juce::Component
    {
    public:
        explicit ShapeBox (sk::SkProcessorBase& p)
        {
            for (int i = 0; i < 32; ++i)
            {
                rows.push_back (std::make_unique<sk::ui::Row> (p, pMacro0 + i, kMacroNames[i / 4][i % 4]));
                rows.back()->setStacked (true);
                addChildComponent (*rows.back());
            }
        }
        void resized() override
        {
            for (int i = 0; i < 32; ++i) rows[(size_t) i]->setBounds (0, (i % 4) * 30, getWidth(), 27);
        }
        void show (int inst)
        {
            for (int i = 0; i < 32; ++i) rows[(size_t) i]->setVisible (i / 4 == inst);
        }
    private:
        std::vector<std::unique_ptr<sk::ui::Row>> rows;
    };

    // The out card's lower half: the MIDI file and the stems
    class ExportBox : public juce::Component
    {
    public:
        ExportBox()
        {
            for (auto* c : { (juce::Component*) &midi, (juce::Component*) &bars, (juce::Component*) &tempo, (juce::Component*) &render, (juce::Component*) &stems, (juce::Component*) &note })
                addAndMakeVisible (*c);
        }
        void resized() override
        {
            const int w = getWidth(), half = (w - 4) / 2;
            midi.setBounds (0, 0, w, 25);
            bars.setBounds (0, 31, half, 22);
            tempo.setBounds (w - half, 31, half, 22);
            render.setBounds (0, 59, w, 24);
            stems.setBounds (0, 89, w, 25);
            note.setBounds (0, 118, w, juce::jmax (0, getHeight() - 118));
        }
        DragOut midi, stems;
        sk::ui::TextButton bars { "4 BARS" }, tempo { "HOST" }, render { "RENDER STEMS" };
        sk::ui::Note note { "Mix, drums, melody, drone, effects." };
    };

    //==========================================================================
    // The small pictures at the top of the cards
    void artVoice (juce::Graphics& g, juce::Rectangle<float> box, sk::SkProcessorBase& p)
    {
        // the instrument's name, and a wave the four shape controls bend
        const int inst = juce::jlimit (0, kInst - 1, juce::roundToInt (p.getParam (pInst)));
        float m[4];
        for (int k = 0; k < 4; ++k) m[k] = p.getParam (pMacro0 + inst * 4 + k) / 100.0f;
        const auto b = box.reduced (8.0f, 5.0f);
        juce::Path w;
        for (int i = 0; i <= 80; ++i)
        {
            const float t = (float) i / 80.0f, ph = t * juce::MathConstants<float>::twoPi * 2.0f;
            float y = std::sin (ph) + (0.15f + 0.5f * m[0]) * std::sin (ph * 2.0f + m[1] * 3.0f) * 0.6f
                    + 0.35f * m[2] * std::sin (ph * 5.0f) + 0.25f * m[3] * std::sin (ph * 9.0f + 1.0f);
            y *= 0.45f;
            const float x = b.getX() + t * b.getWidth(), yy = b.getCentreY() + 5.0f - y * b.getHeight() * 0.32f;
            if (i == 0) w.startNewSubPath (x, yy); else w.lineTo (x, yy);
        }
        g.setColour (skc::brass.withAlpha (0.75f));
        g.strokePath (w, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (skc::text);
        g.setFont (disp (13.0f).withExtraKerningFactor (0.08f));
        g.drawText (juce::String (kInstNames[inst]), b.withHeight (14.0f).translated (0.0f, -2.0f), juce::Justification::centred, false);
    }

    void artHall (juce::Graphics& g, juce::Rectangle<float> box, sk::SkProcessorBase& p)
    {
        // the crypt's arches (Reverb and Size), the well's echoes (Echo and Repeats) as fading arcs, Drive as a glow
        auto n = [&p] (int i) { const auto& in = p.info (i); return juce::jlimit (0.0f, 1.0f, (p.getParam (i) - in.lo) / (in.hi - in.lo)); };
        const float rv = n (pReverb), sz = n (pSize), ec = n (pEcho), rp = n (pRepeats), dr = n (pDrive), co = n (pConsort);
        const float base = box.getBottom() - 4.0f, cx = box.getX() + box.getWidth() * 0.32f;
        const float aw = 14.0f + 16.0f * sz, ah = 18.0f + 14.0f * sz;
        for (int k = 0; k < 3; ++k)
        {
            const float x = cx + ((float) k - 1.0f) * (aw * 0.9f);
            juce::Path a;
            a.startNewSubPath (x - aw * 0.4f, base);
            a.lineTo (x - aw * 0.4f, base - ah * 0.45f);
            a.quadraticTo (x - aw * 0.4f, base - ah, x, base - ah);
            a.quadraticTo (x + aw * 0.4f, base - ah, x + aw * 0.4f, base - ah * 0.45f);
            a.lineTo (x + aw * 0.4f, base);
            g.setColour (skc::brass.withAlpha (0.3f + 0.6f * rv * (k == 1 ? 1.0f : 0.7f)));
            g.strokePath (a, juce::PathStrokeType (1.2f));
        }
        const float ex = box.getX() + box.getWidth() * 0.74f, ey = box.getCentreY() + 4.0f;
        const int echoes = 1 + juce::roundToInt (5.0f * rp);
        for (int k = 0; k < echoes; ++k)
        {
            const float r = 4.0f + 4.0f * (float) k;
            juce::Path arc;
            arc.addCentredArc (ex, ey, r, r, 0.0f, 0.4f, 2.7f, true);
            g.setColour (vellum().withAlpha ((0.15f + 0.8f * ec) * std::pow (0.72f, (float) k)));
            g.strokePath (arc, juce::PathStrokeType (1.1f));
        }
        g.setColour (vellum().withAlpha (0.4f + 0.5f * co));
        g.fillEllipse (ex - 2.5f, ey - 2.5f, 5.0f, 5.0f);
        if (dr > 0.02f)
        {
            g.setGradientFill (juce::ColourGradient (skc::brass.withAlpha (0.35f * dr), cx, base, skc::brass.withAlpha (0.0f), cx, base - 24.0f, false));
            g.fillRect (box.withTop (base - 24.0f).withBottom (base));
        }
    }

    void artOut (juce::Graphics& g, juce::Rectangle<float> box, const Dsp::View& v, float volume)
    {
        // what leaves: the scope of the output
        const auto b = box.reduced (6.0f, 4.0f);
        juce::Path wave;
        const float gain = 0.5f + 0.5f * volume;
        for (int i = 0; i < Dsp::kScope; i += 4)
        {
            const float x = b.getX() + (float) i / (float) (Dsp::kScope - 1) * b.getWidth();
            const float y = b.getCentreY() - juce::jlimit (-1.0f, 1.0f, v.scope[i] * gain) * b.getHeight() * 0.45f;
            if (i == 0) wave.startNewSubPath (x, y); else wave.lineTo (x, y);
        }
        g.setColour (skc::line);
        g.drawHorizontalLine (juce::roundToInt (b.getCentreY()), b.getX(), b.getRight());
        g.setColour (skc::brass.withAlpha (0.85f));
        g.strokePath (wave, juce::PathStrokeType (1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

//==============================================================================
PatternPlate::PatternPlate (GurdyProcessor& p, GurdyEditor& ed) : MapBase (p), typed (p), editor (ed)
{
    enableExpand();

    seq = std::make_unique<SeqGrid> (p);
    addAndMakeVisible (*seq);
    seq->beginEdit = [this] { editor.beginEdit(); };
    seq->noteOf = [this] (int d) { return editor.deg2midi (d); };
    seq->setTooltip ("Click a cell to set it; drag along a row. A melody cell: click to step through the degrees (shift: back), drag up or down or use the wheel. "
                     "Right-click any step for its menu: accent, chance, repeats and (melody) octave. The numbers in the corner are the pages of a long pattern.");
    chain = std::make_unique<ChainRow> (p);
    addAndMakeVisible (*chain);
    chain->bank = &seq->bank;
    chain->beginEdit = [this] { editor.beginEdit(); };
    chain->setTooltip ("The chain's slots: click to step through A to D and empty (shift: back), or right-click.");

    for (int i = 0; i < kPats; ++i)
    {
        pats[(size_t) i] = std::make_unique<sk::ui::TextButton> (patName (i));
        auto& b = *pats[(size_t) i];
        b.setTooltip ("Pattern " + patName (i) + ": shown and played at once when stopped, at the next bar while playing. MIDI notes 12 to 15 on channel 10 choose A to D.");
        b.onClick = [this, i] { typed.postEvent (Dsp::evSelect, (float) i); };
        addAndMakeVisible (b);
    }
    chainBtn = std::make_unique<sk::ui::TextButton> ("CHAIN");
    chainBtn->setTooltip ("Plays the chain's patterns in turn, a bar each. Following the host, the chain follows the bar number, so loops and jumps land on the right pattern.");
    chainBtn->onClick = [this]
    {
        editor.beginEdit();
        seq->bank.chainOn = ! seq->bank.chainOn;
        typed.postEvent (Dsp::evChain, seq->bank.chainOn ? 1.0f : 0.0f);
        chain->repaint();
    };
    copyBtn = std::make_unique<sk::ui::TextButton> ("COPY TO");
    copyBtn->setTooltip ("Copies the pattern on show over another.");
    copyBtn->onClick = [this] { editor.copyMenu (*copyBtn); };
    recBtn = std::make_unique<sk::ui::TextButton> ("RECORD");
    recBtn->setTooltip ("While the pattern plays, the pads and MIDI notes are written into the pattern on show, on the nearest step "
                        "(channel 10 into the drum rows, other channels into the melody as the nearest degree). A hard hit is an accent.");
    recBtn->onClick = [this]
    {
        const bool rec = editor.currentView().rec;
        if (! rec) editor.beginEdit();
        typed.postEvent (Dsp::evRecord, rec ? 0.0f : 1.0f);
    };
    clearBtn = std::make_unique<sk::ui::TextButton> ("CLEAR");
    clearBtn->setTooltip ("Clears the pattern on show (the arrows beside PATTERN bring it back).");
    clearBtn->onClick = [this]
    {
        editor.beginEdit();
        typed.postEvent (Dsp::evClear, (float) seq->bank.cur);
        auto& pt = seq->bank.p[seq->bank.cur];
        const auto len = pt.len, rate = pt.rate;
        pt = Pattern(); pt.len = len; pt.rate = rate;   // the length and step stay
        seq->repaint();
    };
    playBtn = std::make_unique<sk::ui::TextButton> ("ON");
    playBtn->setTooltip (p.paramHelp (pPlay));
    playBtn->onClick = [this] { typed.setParamFromUi (pPlay, typed.getParam (pPlay) > 0.5f ? 0.0f : 1.0f); };
    genBtn = std::make_unique<sk::ui::TextButton> ("GENERATE");
    genBtn->setTooltip ("Writes a new riff, drums or melody into the pattern on show in a style, varies it, or writes a whole song: A to D and a chain. Undo brings back what was there.");
    genBtn->onClick = [this] { editor.generateMenu (*genBtn); };
    lenBtn = std::make_unique<sk::ui::TextButton> ("LENGTH 16");
    lenBtn->setTooltip ("How many steps the pattern on show plays, 1 to 64. Steps past the length are kept for when it grows again. Double copies the steps into the new half.");
    lenBtn->onClick = [this] { editor.lengthMenu (*lenBtn); };
    rateBtn = std::make_unique<sk::ui::TextButton> ("STEP 1/16");
    rateBtn->setTooltip ("How long each step of the pattern on show is: an eighth, a sixteenth, a sixteenth triplet or a thirty-second. Each pattern keeps its own.");
    rateBtn->onClick = [this] { editor.rateMenu (*rateBtn); };
    for (auto* b : { chainBtn.get(), copyBtn.get(), recBtn.get(), clearBtn.get(), playBtn.get(), genBtn.get(), lenBtn.get(), rateBtn.get() }) addAndMakeVisible (*b);

    clock = std::make_unique<sk::ui::ChoiceGrid> (p, pSync, 2);
    addAndMakeVisible (*clock);
    tempo = std::make_unique<ValueBox> (p, pTempo, "Tempo");
    swing = std::make_unique<ValueBox> (p, pSwing, "Swing");
    addAndMakeVisible (*tempo);
    addAndMakeVisible (*swing);

    undoBtn = std::make_unique<sk::ui::ArrowButton> (false);
    redoBtn = std::make_unique<sk::ui::ArrowButton> (true);
    undoBtn->setTooltip ("Undoes the last pattern edit, Clear, copy, chain change or recording. Up to 100 steps.");
    redoBtn->setTooltip ("Redoes the pattern edit Undo took back.");
    undoBtn->onClick = [this] { editor.undoPattern (false); };
    redoBtn->onClick = [this] { editor.undoPattern (true); };
    addAndMakeVisible (*undoBtn);
    addAndMakeVisible (*redoBtn);
    gear = std::make_unique<GearButton>();
    gear->onClick = [this] { editor.openGear (*gear); };
    addAndMakeVisible (*gear);
}

void PatternPlate::tick() { editor.poll(); }

juce::Rectangle<int> PatternPlate::expandSpot() const { return { 10 + stripW() - 19, 8, 19, 19 }; }

void PatternPlate::resized()
{
    MapBase::resized();
    const int x = 10, w = stripW();
    const int big = isExpanded() ? 1 : 0;
    // the strip's icons beside the caption: undo, redo, gear (the expand button is at expandSpot)
    undoBtn->setBounds (x + w - 84, 8, 19, 19);
    redoBtn->setBounds (x + w - 63, 8, 19, 19);
    gear->setBounds (x + w - 41, 8, 19, 19);

    int y = 32;
    const int rowH = big ? 30 : 20, gap = big ? 8 : 3;   // (0.5.0: 20 and 3, for the Length and Step row)
    const int bw = (w - 3 * 4) / 4;
    for (int i = 0; i < kPats; ++i) pats[(size_t) i]->setBounds (x + i * (bw + 4), y, bw, rowH + 2);
    y += rowH + 2 + gap;
    const int half = (w - 4) / 2;
    chainBtn->setBounds (x, y, half, rowH); copyBtn->setBounds (x + w - half, y, half, rowH); y += rowH + gap;
    recBtn->setBounds (x, y, half, rowH); clearBtn->setBounds (x + w - half, y, half, rowH); y += rowH + gap;
    genBtn->setBounds (x, y, half, rowH + 2); playBtn->setBounds (x + w - half, y, half, rowH + 2); y += rowH + 2 + gap;
    lenBtn->setBounds (x, y, half, rowH); rateBtn->setBounds (x + w - half, y, half, rowH); y += rowH + gap;
    clock->setBounds (x, y, w, rowH); y += rowH + gap;
    tempo->setBounds (x, y, half, rowH); swing->setBounds (x + w - half, y, half, rowH);

    // the grid and the chain beside the strip
    const int gx = x + w + 14, gw = getWidth() - gx - 10;
    const int chainH = big ? 26 : 13;
    const int labelW = big ? 110 : 76;
    seq->labelW = labelW; chain->labelW = labelW;
    seq->headH = big ? 20 : 12;
    seq->setBounds (gx, 5, gw, getHeight() - 5 - chainH - (big ? 14 : 7));
    chain->setBounds (gx, getHeight() - chainH - (big ? 8 : 4), gw, chainH);
}

void PatternPlate::refresh (const Dsp::View& v)
{
    const bool sync = typed.getParam (pSync) < 0.5f;
    const bool on = typed.getParam (pPlay) > 0.5f;
    const juce::String playText = sync ? juce::String (on ? "ON" : "OFF") : juce::String (on ? "STOP" : "PLAY");
    {
        static const char* const rates[kRates] = { "1/8", "1/16", "1/16T", "1/32" };
        const auto& pt = seq->bank.p[juce::jlimit (0, kPats - 1, seq->bank.cur)];
        const juce::String lt = "LENGTH " + juce::String (pt.length()), rt = juce::String ("STEP ") + rates[pt.stepRate()];
        if (lenBtn->getButtonText() != lt) lenBtn->setButtonText (lt);
        if (rateBtn->getButtonText() != rt) rateBtn->setButtonText (rt);
    }
    if (playBtn->getButtonText() != playText) playBtn->setButtonText (playText);
    playBtn->setToggleState (on, juce::dontSendNotification);
    recBtn->setToggleState (v.rec, juce::dontSendNotification);
    chainBtn->setToggleState (seq->bank.chainOn, juce::dontSendNotification);
    // the pattern on show; one waiting for the next bar blinks
    const bool blink = (juce::Time::getMillisecondCounter() / 250) % 2 == 0;
    for (int i = 0; i < kPats; ++i) pats[(size_t) i]->setToggleState (seq->bank.cur == i || (v.queued == i && blink), juce::dontSendNotification);
    undoBtn->setEnabled (typed.canUndo());
    redoBtn->setEnabled (typed.canRedo());
    tempo->refresh (sync, v.hostBpm);

    juce::String s;
    if (! on) s = "Pattern off: pads and MIDI play";
    else if (v.followHost && ! v.hostPlaying) s = "Waits for the host to play";
    else if (v.running)
    {
        s = "Step " + juce::String (v.step + 1) + " of " + juce::String (v.bank.p[juce::jlimit (0, kPats - 1, v.bank.cur)].length());
        if (v.queued >= 0) s << ", " << patName (v.queued) << " next bar";
        else if (v.bank.chainOn) s << ", chain";
        if (v.rec) s << ", recording";
    }
    if (v.sustain) s << (s.isEmpty() ? "" : ", ") << "pedal";
    status = s;
}

void PatternPlate::paint (juce::Graphics& g)
{
    beginClip (g);
    const int x = 10, w = stripW();
    // a faint panel behind the strip, a hairline between it and the grid
    g.setColour (skc::bg.withAlpha (0.25f));
    grimoire::fillBox (g, juce::Rectangle<float> (4.0f, 4.0f, (float) w + 12.0f, (float) getHeight() - 8.0f), 8.0f);
    g.setColour (skc::line.withAlpha (0.6f));
    g.drawVerticalLine (x + w + 7, 12.0f, (float) getHeight() - 12.0f);

    g.setColour (skc::brass);
    g.setFont (disp (12.5f).withExtraKerningFactor (0.1f));
    g.drawFittedText ("PATTERN", juce::Rectangle<int> (x + 2, 8, w - 88, 19), juce::Justification::centredLeft, 1, 0.85f);

    // what the pattern is doing, at the foot of the strip
    g.setColour (skc::dim);
    g.setFont (ital (isExpanded() ? 12.0f : 11.5f));
    const int sy = swing->getBottom() + 2;
    g.drawFittedText (status, juce::Rectangle<int> (x + 2, sy, w - 2, getHeight() - sy - 4), juce::Justification::centredLeft, 1, 0.8f);
    endClip (g);
}

//==============================================================================
namespace
{
    sk::ui::EditorSpec gurdySpec()
    {
        sk::ui::EditorSpec s { "Gur", "dy", "a medieval groovebox", "GURDY", "MEDIEVAL GROOVEBOX", { "PATTERN" }, sk::ui::Emblem::bell, 3, "BOOK II", 2, 6 };
        s.minScale = 0.85f;   // the grid's names stay 11 px or more
        return s;
    }
}

GurdyEditor::GurdyEditor (GurdyProcessor& p)
    : Editor (p, gurdySpec()), gp (p), plateView (p, *this)
{
    setTightRows();
    setPosterArtHeight (43);   // (44 touches the first row by a pixel)
    setMap (plateView);

    // ---- I  the voice: which instrument, and its four shape controls
    wideCard (0, "THE VOICE", "the instrument, its shape",
              [this] (juce::Graphics& g, juce::Rectangle<float> b) { artVoice (g, b, proc); });
    row (0, pInst, "Instrument");
    {
        auto box = std::make_unique<ShapeBox> (proc);
        auto* raw = custom (0, std::move (box), 117);
        raw->show (juce::jlimit (0, kInst - 1, juce::roundToInt (proc.getParam (pInst))));
        shapeBox = raw;
    }
    bellRow = row (0, pBellDamp, "Damping");

    // ---- II  the mode: key, mode, octave and the drone, and the ten degrees to play
    wideCard (0, "THE MODE", "key, mode, the drone");
    {
        auto grid = std::make_unique<PadGrid> (5, 2);
        for (int d = 1; d <= 10; ++d)
        {
            auto& b = grid->add();
            b.fontSize = 12.0f;
            b.text = [this, d] { return noteName (deg2midi (d)); };
            b.onDown = [this, d] (float v) { gp.postEvent (Dsp::evNoteOn, (float) d, (float) (200 + d), v); };
            b.onUp = [this, d] { gp.postEvent (Dsp::evNoteOff, (float) (200 + d)); };
            b.setTooltip ("Degree " + juce::String (d) + " of the mode, played on the instrument. Press near the top to play loud, near the foot to play soft.");
            pads.push_back (&b);
        }
        custom (0, std::move (grid), 46);
    }
    row (0, pKey);
    row (0, pMode);
    row (0, pOctave);
    toggle (0, pDrone, "Drone");
    row (0, pDroneLvl, "Drone level");

    // ---- III  the kit: twelve drums and foley to play, and the kit's pitch, decay and level
    wideCard (0, "THE KIT", "twelve drums and foley");
    {
        auto grid = std::make_unique<PadGrid> (2, 6);
        for (int k = 0; k < kKit; ++k)
        {
            auto& b = grid->add();
            b.fontSize = 11.5f;
            b.text = [k] { return juce::String (kKitNames[k]); };
            b.onDown = [this, k] (float v) { gp.postEvent (Dsp::evDrum, (float) k, v); };
            b.setTooltip ("Press near the top to hit hard, near the foot to hit softly.");
            pads.push_back (&b);
        }
        custom (0, std::move (grid), 128);
    }
    row (0, pKitPitch, "Kit pitch");
    row (0, pKitDecay, "Kit decay");
    row (0, pKitLevel, "Kit level");

    // ---- IV  the hall: the ensemble on the melody, the crypt's reverb, the well's echo, the hearth's drive
    wideCard (0, "THE HALL", "where it rings",
              [this] (juce::Graphics& g, juce::Rectangle<float> b) { artHall (g, b, proc); });
    row (0, pConsort, "Consort");
    row (0, pReverb, "Reverb");
    row (0, pSize, "Size");
    row (0, pEcho, "Echo");
    row (0, pRepeats, "Repeats");
    row (0, pDrive, "Drive");

    // ---- V  the punch-ins: held effects on everything, after the drive
    wideCard (0, "THE PUNCH-INS", "hold one to bend the beat");
    {
        auto grid = std::make_unique<PadGrid> (1, 8, 4);
        for (int i = 0; i < kPunch; ++i)
        {
            auto& b = grid->add();
            b.fontSize = 12.5f;
            b.text = [i] { return juce::String (kPunchNames[i]); };
            b.sub = [i] { return juce::String (i + 1); };
            b.isOn = [this, i] { return view.punch[i]; };
            b.onDown = [this, i] (float) { gp.postEvent (Dsp::evPunch, (float) i, 1.0f); };
            b.onUp = [this, i] { gp.postEvent (Dsp::evPunch, (float) i, 0.0f); };
            b.setTooltip ("Held: on while you press. MIDI note " + juce::String (24 + i) + " on channel 10 holds it too.");
            pads.push_back (&b);
        }
        custom (0, std::move (grid), 216);
    }

    // ---- VI  the out: the volume, and the pattern to drag out as MIDI or stems
    wideCard (0, "THE OUT", "level, MIDI and stems",
              [this] (juce::Graphics& g, juce::Rectangle<float> b) { artOut (g, b, view, proc.getParam (pVolume) / 150.0f); });
    row (0, pVolume, "Volume");
    {
        auto ex = std::make_unique<ExportBox>();
        auto* e = custom (0, std::move (ex), 146);
        midiOut = &e->midi; stemsOut = &e->stems;
        barsBtn = &e->bars; tempoSrcBtn = &e->tempo; renderBtn = &e->render;
        midiOut->text = [this] { return juce::String (plateView.seq->bank.chainOn && plateView.seq->bank.chainLen() > 0 ? "Drag chain MIDI" : "Drag MIDI"); };
        midiOut->files = [this]
        {
            const auto f = gp.writeMidi (view.bpm);
            return f.existsAsFile() ? juce::StringArray (f.getFullPathName()) : juce::StringArray();
        };
        midiOut->folder = [] { return GurdyProcessor::exportFolder(); };
        midiOut->setTooltip ("Drag the pattern on show (or the chain, if it is on) to a MIDI track: the melody on channel 1 in the key set now, "
                             "the kit on channel 10 from note 36 (as Gurdy plays it), accents at velocity 127, swing included. Right-click: show the folder.");
        barsBtn->setTooltip ("How long the stems are: 1, 2, 4 or 8 bars (click to change).");
        barsBtn->onClick = [this] { stemBars = stemBars >= 8 ? 1 : stemBars * 2; };
        tempoSrcBtn->setTooltip ("The stems' tempo: the host's (as last seen) or the Tempo box's (click to change).");
        tempoSrcBtn->onClick = [this] { stemHostTempo = ! stemHostTempo; };
        renderBtn->setTooltip ("Renders the patterns (the chain, if it is on) offline, in the background, as five stereo stems: "
                               "the full mix, drums, melody, drone and the effect returns, looped so the tails wrap round. The pads and punch-ins are left out. "
                               "Gurdy has no separate outputs.");
        renderBtn->onClick = [this]
        {
            if (gp.stemState() == GurdyProcessor::StemState::running) gp.cancelStems();
            else gp.startStems (stemBars, stemBpm());
        };
        stemsOut->ready = [this] { return gp.stemState() == GurdyProcessor::StemState::done && gp.stemFiles().size() > 0; };
        stemsOut->text = [this]
        {
            if (gp.stemState() == GurdyProcessor::StemState::failed) return juce::String ("Failed");
            return juce::String ("Drag stems");
        };
        stemsOut->files = [this] { return gp.stemFiles(); };
        stemsOut->folder = [] { return GurdyProcessor::exportFolder(); };
        stemsOut->setTooltip ("Drag the five rendered stems onto your tracks. Right-click: show the folder.");
    }

    enableLightMode();   // the light mode key (SkLight.h)
    finish();
    // card effects: on at Calm unless its own ON / OFF switch in the gear says OFF; a card shows them only while the pointer is on it
    // (or one of its controls is turned), then they fade
    sk::fx::useOwnSwitch ("gurdy");
    cardFxWakeOnPointer();
    enableCardFx (true);

    // the kit's preset bar asks before a preset replaces patterns you have edited
    for (auto* c : getChildren())
        if (auto* pb = dynamic_cast<sk::ui::PresetBar*> (c))
        {
            presetBarComp = pb;
            pb->onSelect = [this] (int i) { presetChosen (i); };
        }

    // the grid shows the engine's patterns from the start, even before the audio runs
    lastEngineBank = gp.bankSnapshot();
    plateView.seq->bank = lastEngineBank; view.bank = lastEngineBank;
    poll();
    tick();
}

GurdyEditor::~GurdyEditor()
{
    releaseAll();   // a held pad or punch-in never sticks when the window closes
}

void GurdyEditor::visibilityChanged()
{
    if (! isShowing()) releaseAll();
}

void GurdyEditor::releaseAll() { for (auto* b : pads) b->releaseIfHeld(); }

int GurdyEditor::deg2midi (int d) const
{
    const int root = juce::roundToInt (proc.getParam (pKey)), mode = juce::jlimit (0, kModes - 1, juce::roundToInt (proc.getParam (pMode)));
    const int oct = juce::roundToInt (proc.getParam (pOctave)) - 1;
    return xport::degreeToMidi (d, root, mode, oct);
}

double GurdyEditor::stemBpm() const { return stemHostTempo ? view.hostBpm : (double) proc.getParam (pTempo); }

void GurdyEditor::beginEdit()
{
    gp.pushUndo (plateView.seq->bank);
    lastPatternEdit = juce::Time::getMillisecondCounter();
}

void GurdyEditor::undoPattern (bool redo)
{
    auto& seq = *plateView.seq;
    Bank b;
    if (! (redo ? gp.redo (seq.bank, b) : gp.undo (seq.bank, b))) return;
    // the pattern playing stays where it is; an undo counts as an edit (a preset asks before replacing it)
    b.cur = seq.bank.cur;
    gp.stageBank (b, true, (std::uint8_t) (view.edited | (1u << seq.bank.cur)));
    seq.bank = b; seq.repaint(); plateView.chain->repaint();
    lastUndoWasPattern = true;
}

void GurdyEditor::copyMenu (juce::Component& target)
{
    auto& seq = *plateView.seq;
    juce::PopupMenu m;
    m.addSectionHeader ("Copy pattern " + patName (seq.bank.cur) + " over");
    for (int k = 0; k < kPats; ++k) if (k != seq.bank.cur) m.addItem (k + 1, "Pattern " + patName (k));
    juce::Component::SafePointer<GurdyEditor> safe (this);
    m.showMenuAsync (menuAt (&target), [safe] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        safe->beginEdit();
        auto& s = *safe->plateView.seq;
        const int from = s.bank.cur, to = r - 1;
        s.bank.p[to] = s.bank.p[from];
        safe->gp.postEvent (Dsp::evCopy, (float) from, (float) to);
    });
}

void GurdyEditor::applyBank (const Bank& b, std::uint8_t editedMask)
{
    auto& seq = *plateView.seq;
    gp.stageBank (b, true, (std::uint8_t) (view.edited | editedMask));
    seq.bank = b; seq.repaint(); plateView.chain->repaint();
}

void GurdyEditor::lengthMenu (juce::Component& target)
{
    auto& seq = *plateView.seq;
    const Pattern& pt = seq.bank.p[seq.bank.cur];
    const int len = pt.length();
    juce::PopupMenu m, other;
    m.addSectionHeader ("Pattern " + patName (seq.bank.cur) + ": how many steps");
    for (int n : { 4, 8, 12, 16, 24, 32, 48, 64 }) m.addItem (n, juce::String (n) + " steps", true, len == n);
    for (int n = 1; n <= kMaxSteps; ++n) other.addItem (n, juce::String (n), true, len == n);
    m.addSubMenu ("Other", other);
    m.addSeparator();
    m.addItem (200, "Double it (copies the steps into the new half)", len <= kMaxSteps / 2);
    m.addItem (201, "Halve it", len >= 2);
    juce::Component::SafePointer<GurdyEditor> safe (this);
    m.showMenuAsync (menuAt (&target), [safe] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        auto& sq = *safe->plateView.seq;
        Bank b = sq.bank; Pattern& p = b.p[b.cur];
        const int l = p.length();
        if (r == 200)
        {
            for (int s = 0; s < l; ++s)
            {
                for (int k = 0; k < kKit; ++k) { p.drums[k][l + s] = p.drums[k][s]; p.dx[k][l + s] = p.dx[k][s]; }
                p.mel[l + s] = p.mel[s]; p.macc[l + s] = p.macc[s]; p.mx[l + s] = p.mx[s];
            }
            p.len = (std::uint8_t) (2 * l);
        }
        else if (r == 201) p.len = (std::uint8_t) juce::jmax (1, l / 2);
        else p.len = (std::uint8_t) juce::jlimit (1, kMaxSteps, r);
        if (p.len == sq.bank.p[b.cur].len && r != 200) return;
        safe->beginEdit();
        safe->applyBank (b, (std::uint8_t) (1u << b.cur));
        if (sq.page >= sq.pagesUsed()) { sq.page = sq.pagesUsed() - 1; sq.repaint(); }
    });
}

void GurdyEditor::rateMenu (juce::Component& target)
{
    auto& seq = *plateView.seq;
    const int rate = seq.bank.p[seq.bank.cur].stepRate();
    juce::PopupMenu m;
    m.addSectionHeader ("Pattern " + patName (seq.bank.cur) + ": each step is");
    static const char* const names[kRates] = { "An eighth (1/8)", "A sixteenth (1/16)", "A sixteenth triplet (1/16T)", "A thirty-second (1/32)" };
    for (int k = 0; k < kRates; ++k) m.addItem (k + 1, names[k], true, rate == k);
    juce::Component::SafePointer<GurdyEditor> safe (this);
    m.showMenuAsync (menuAt (&target), [safe] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        auto& sq = *safe->plateView.seq;
        if (r - 1 == sq.bank.p[sq.bank.cur].stepRate()) return;
        safe->beginEdit();
        Bank b = sq.bank; b.p[b.cur].rate = (std::uint8_t) (r - 1);
        safe->applyBank (b, (std::uint8_t) (1u << b.cur));
    });
}

void GurdyEditor::generateMenu (juce::Component& target)
{
    auto& seq = *plateView.seq;
    juce::PopupMenu m, dr, ml, busy;
    m.addSectionHeader ("Pattern " + patName (seq.bank.cur));
    m.addItem (1, "A new riff (drums and melody)");
    for (int k = 0; k < gen::kDrumStyles; ++k) dr.addItem (100 + k, gen::kDrumStyleNames[k]);
    for (int k = 0; k < gen::kMelStyles; ++k) ml.addItem (200 + k, gen::kMelStyleNames[k]);
    m.addSubMenu ("New drums", dr);
    m.addSubMenu ("New melody", ml);
    m.addItem (2, "Vary it");
    m.addItem (3, "Thin it into a break");
    m.addSeparator();
    m.addSectionHeader ("All four");
    m.addItem (4, "A new song: A to D and a chain");
    m.addSeparator();
    busy.addItem (300, "Calm", true, genBusy < 0.45);
    busy.addItem (301, "Lively", true, genBusy >= 0.45 && genBusy < 0.75);
    busy.addItem (302, "Wild", true, genBusy >= 0.75);
    m.addSubMenu ("How busy", busy);
    juce::Component::SafePointer<GurdyEditor> safe (this);
    m.showMenuAsync (menuAt (&target), [safe] (int r)
    {
        if (safe == nullptr || r <= 0) return;
        if (r >= 300) { safe->genBusy = r == 300 ? 0.3 : r == 301 ? 0.6 : 0.9; return; }
        auto& sq = *safe->plateView.seq;
        auto& rnd = juce::Random::getSystemRandom();
        gen::Gen g ((std::uint32_t) rnd.nextInt());
        Bank b = sq.bank; Pattern& p = b.p[b.cur];
        const double cx = safe->genBusy;
        std::uint8_t mask = (std::uint8_t) (1u << b.cur);
        if (r == 1) { gen::drums (p, rnd.nextInt (gen::kDrumStyles), g, cx); gen::melody (p, rnd.nextInt (gen::kMelStyles), g, cx); }
        else if (r >= 100 && r < 100 + gen::kDrumStyles) gen::drums (p, r - 100, g, cx);
        else if (r >= 200 && r < 200 + gen::kMelStyles) gen::melody (p, r - 200, g, cx);
        else if (r == 2) gen::vary (p, g, 0.35);
        else if (r == 3) gen::thin (p, g);
        else if (r == 4)
        {
            static const char* const orders[] = { "AABACABD", "ABACABAD", "AABBCDDD", "AABACCBD", "ABABCDAD" };
            const int spb = stepsPerBeat (p.stepRate());
            gen::Song sg { rnd.nextInt (gen::kDrumStyles), rnd.nextInt (gen::kMelStyles), juce::jmax (1, (int) std::lround (p.length() / (4.0 * spb))), p.stepRate(),
                           (std::uint32_t) rnd.nextInt(), (float) cx, orders[rnd.nextInt (5)], -1 };
            gen::makeSong (sg, b);
            mask = 0x0f;
        }
        else return;
        safe->beginEdit();
        safe->applyBank (b, mask);
    });
}

void GurdyEditor::openGear (juce::Component& target)
{
    juce::CallOutBox::launchAsynchronously (withFxSwitch (std::make_unique<PlayingPanel> (proc)), getLocalArea (&target, target.getLocalBounds()), this);
}

juce::Button* GurdyEditor::kitArrow (bool redo)
{
    for (auto* c : getChildren())
        if (auto* a = dynamic_cast<sk::ui::ArrowButton*> (c))
            if (a->getName() == (redo ? "Redo" : "Undo")) return a;
    return nullptr;
}

bool GurdyEditor::keyPressed (const juce::KeyPress& k)
{
    const auto m = k.getModifiers();
    if (! m.isCommandDown()) return false;
    const int ch = juce::CharacterFunctions::toLowerCase (k.getTextCharacter() != 0 ? k.getTextCharacter() : (juce::juce_wchar) k.getKeyCode());
    const bool isZ = ch == 'z', isY = ch == 'y';
    if (! isZ && ! isY) return false;
    const bool redo = isY || m.isShiftDown();
    // whichever came last: a pattern edit (the plate's arrows) or a control's move (the header's arrows)
    if (! redo)
    {
        const bool pattern = gp.canUndo() && (lastPatternEdit >= lastParamEdit || proc.undoStack.empty());
        if (pattern) undoPattern (false);
        else if (auto* a = kitArrow (false)) { if (a->onClick) a->onClick(); lastUndoWasPattern = false; }
    }
    else
    {
        const bool pattern = gp.canRedo() && (lastUndoWasPattern || proc.redoStack.empty());
        if (pattern) undoPattern (true);
        else if (auto* a = kitArrow (true)) { if (a->onClick) a->onClick(); lastUndoWasPattern = false; }
    }
    return true;
}

void GurdyEditor::presetChosen (int index)
{
    // A preset that would replace patterns with your edits in them asks first: replace them, or keep them and take
    // only the preset's sound. (A factory preset sets the pattern on show; a user preset all four.)
    const bool user = gp.isUserPreset (index);
    const bool all = user || gp.presetIsSong (index);   // a user preset or a song sets all four
    const std::uint8_t mask = all ? (std::uint8_t) 0x0f : (std::uint8_t) (1u << plateView.seq->bank.cur);
    const bool sets = gp.presetSetsPattern (index);
    if (! sets || (view.edited & mask) == 0)
    {
        if (sets) beginEdit();   // the plate's Undo brings the patterns back
        gp.applyPreset (index);
        return;
    }
    juce::PopupMenu m;
    m.addSectionHeader (all ? juce::String ("Your patterns have edits") : "Pattern " + patName (plateView.seq->bank.cur) + " has your edits");
    m.addItem (1, all ? juce::String ("Load the preset's patterns") : juce::String ("Load the preset's pattern"));
    m.addItem (2, "Keep my patterns, load the sound only");
    m.addItem (3, "Cancel");
    juce::Component::SafePointer<GurdyEditor> safe (this);
    m.showMenuAsync (menuAt (presetBarComp != nullptr ? presetBarComp : this), [safe, index] (int r)
    {
        if (safe == nullptr) return;
        if (r == 1) { safe->beginEdit(); safe->gp.applyPreset (index); }   // (Undo brings the patterns back)
        else if (r == 2) safe->gp.applyPresetKeepingPattern (index);
    });
}

void GurdyEditor::poll()
{
    // a pad or punch-in held while the mouse button is up (the window lost the mouse): let go
    if (! juce::ModifierKeys::getCurrentModifiersRealtime().isAnyMouseButtonDown())
        for (auto* b : pads) if (b->isHeld()) b->releaseIfHeld();

    auto& seq = *plateView.seq;
    auto& chain = *plateView.chain;
    if (gp.copyView (view))
    {
        // the engine's patterns replace what is drawn only when the engine changed them (a preset, a restore, a
        // recorded hit, a pattern change, or this window's own edits arriving), so an edit never flickers back
        if (! sameBank (view.bank, lastEngineBank))
        {
            lastEngineBank = view.bank;
            seq.bank = view.bank; seq.repaint(); chain.repaint();
        }
        if (seq.step != view.step) { seq.step = view.step; seq.repaint(); }
        seq.followStep();
        const int cp = view.running && view.bank.chainOn ? view.chainPos : -1;
        if (chain.playing != cp) { chain.playing = cp; chain.repaint(); }
    }
    plateView.refresh (view);
    for (auto* b : pads) b->refresh();
    // the out card's scope moves with the sound
    if (++scopeTick % 2 == 0) repaint (20 + 5 * (135 + kPosterGap), kPosterY + 20, 135, 60);
}

void GurdyEditor::tick()
{
    // the chosen instrument's four shape controls; Bells damping only means something for the bells
    const int inst = juce::jlimit (0, kInst - 1, juce::roundToInt (proc.getParam (pInst)));
    if (inst != shownInst)
    {
        shownInst = inst;
        if (auto* sb = dynamic_cast<ShapeBox*> (shapeBox)) sb->show (inst);
    }
    if (bellRow != nullptr) bellRow->setDimmed (inst != 7, "Bells only");

    // the out card's buttons
    const juce::String bars = juce::String (stemBars) + (stemBars == 1 ? " BAR" : " BARS");
    if (barsBtn->getButtonText() != bars) barsBtn->setButtonText (bars);
    const juce::String tsrc = (stemHostTempo ? "HOST " : "SET ") + juce::String (juce::roundToInt (stemBpm()));
    if (tempoSrcBtn->getButtonText() != tsrc) tempoSrcBtn->setButtonText (tsrc);
    const bool running = gp.stemState() == GurdyProcessor::StemState::running;
    const juce::String rtext = running ? "STOP " + juce::String (juce::roundToInt (gp.stemProgress() * 100.0f)) + " %" : juce::String ("RENDER STEMS");
    if (renderBtn->getButtonText() != rtext) renderBtn->setButtonText (rtext);
    renderBtn->setToggleState (running, juce::dontSendNotification);
    midiOut->repaint(); stemsOut->repaint();

    // a control moved (for Ctrl / Cmd + Z: which kind of edit came last)
    if (! proc.undoStack.empty() && proc.undoStack.back() != lastParamBack)
    {
        lastParamBack = proc.undoStack.back();
        lastParamEdit = juce::Time::getMillisecondCounter();
    }
}

void GurdyEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    labels.add ("PATTERN");
    values.add (patName (plateView.seq->bank.cur) + (plateView.seq->bank.chainOn ? ", chain" : ""));
    labels.add ("VOICE");
    values.add (fmt (pInst));
    labels.add ("KEY");
    values.add (fmt (pKey) + " " + fmt (pMode));
    rightLabel = "TEMPO";
    // the same figure as the plate's tempo box: the host's tempo when following, the Tempo setting in free run
    const bool follow = proc.getParam (pSync) < 0.5f;
    rightValue = juce::String (juce::roundToInt (follow ? view.hostBpm : (double) proc.getParam (pTempo))) + (follow ? " host" : " bpm");
}
