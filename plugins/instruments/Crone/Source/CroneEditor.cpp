#include "CroneEditor.h"
#include <cmath>

using namespace crone;
namespace gm = sk::gm;

namespace
{
    constexpr float kPi = juce::MathConstants<float>::pi;

    void cronePalette() { sk::rite::grimoirePalette (juce::Colour (0xffc4607e), juce::Colour (0xffa84868)); }

    // the panels: where they stand and what they are called
    struct Panel { const char* name; juce::Rectangle<int> r; };
    const Panel kPanels[] = {
        { "Oscillators", { 16, 70, 308, 262 } }, { "Mixer",    { 332, 70, 108, 262 } },
        { "Filter",      { 448, 70, 196, 262 } }, { "Envelope", { 652, 70, 232, 262 } },
        { "Slow spirit", { 16, 342, 308, 284 } }, { "Hands",    { 332, 342, 152, 284 } },
        { "Spinning arp", { 492, 342, 392, 284 } }, { "Patch bay", { 900, 70, 244, 556 } },
        { "Step loom",    { 16, 634, 868, 116 } }, { "Spring", { 900, 634, 244, 116 } },
    };

    const Panel kThicketPanels[] = {
        { "Two roots", { 16, 70, 308, 262 } }, { "Fold and filter", { 332, 70, 316, 262 } }, { "Decay", { 656, 70, 228, 262 } },
        { "First path",  { 16, 342, 868, 152 } }, { "Second path", { 16, 502, 868, 152 } },
        { "Clockwork", { 16, 662, 868, 88 } }, { "Patch bay", { 900, 70, 244, 556 } }, { "Spring", { 900, 634, 244, 116 } },
    };
    const char* const kNoteNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

    // a spindle wound with thread
    void spindle (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        const auto at = [&] (float x, float y) { return juce::Point<float> (r.getX() + r.getWidth() * x, r.getY() + r.getHeight() * y); };
        g.setColour (c);
        g.drawLine ({ at (0.5f, -0.1f), at (0.5f, 1.1f) }, 1.4f);
        juce::Path body;
        body.startNewSubPath (at (0.5f, 0.12f));
        body.quadraticTo (at (1.05f, 0.5f), at (0.5f, 0.84f));
        body.quadraticTo (at (-0.05f, 0.5f), at (0.5f, 0.12f));
        g.strokePath (body, juce::PathStrokeType (1.3f));
        for (float y : { 0.36f, 0.5f, 0.64f }) g.drawLine ({ at (0.25f, y + 0.07f), at (0.75f, y - 0.07f) }, 1.0f);
        g.fillEllipse (juce::Rectangle<float> (3.4f, 3.4f).withCentre (at (0.5f, 1.04f)));
    }

    void waveShape (juce::Graphics& g, juce::Rectangle<float> r, int wave, juce::Colour c)
    {
        const float x = r.getX(), w = r.getWidth(), t = r.getY(), b = r.getBottom();
        juce::Path p;
        p.startNewSubPath (x, wave == triangle ? r.getCentreY() : b);
        if (wave == triangle) { p.lineTo (x + w * 0.25f, t); p.lineTo (x + w * 0.75f, b); p.lineTo (x + w, r.getCentreY()); }
        else if (wave == saw) { p.lineTo (x + w * 0.5f, t); p.lineTo (x + w * 0.5f, b); p.lineTo (x + w, t); p.lineTo (x + w, b); }
        else
        {
            const float d = wave == pulse ? 0.22f : 0.5f;
            p.lineTo (x, t); p.lineTo (x + w * d, t); p.lineTo (x + w * d, b); p.lineTo (x + w, b);
        }
        g.setColour (c);
        g.strokePath (p, juce::PathStrokeType (1.5f));
    }

    const char* const kAboutThicket =
        "Thicket is Crone's second machine: a percussion and pattern voice that plays itself.\n\n"
        "Press Run, play the project, or hold a key. A key also moves the whole pattern: middle C leaves it where it is.\n\n"
        "First path gives the oscillator its notes and strikes envelope A, which you hear. Second path gives the modulator its notes and strikes envelope B, which Decay sends to FM, pitch, cutoff and fold. Give the two paths different lengths and they drift against each other.\n\n"
        "Drag in a column for its note; click the mark under it to switch the step on or off. Shift moves the steps one on.\n\n"
        "Corrupt rewrites steps as they pass: up to the middle only the notes, past it the steps too. Keep writes what you hear into the steps, so it stays with your preset; Reset goes back.\n\n"
        "Fold and filter: the folder bends the wave back on itself, the filter runs from low-pass to band-pass, Order puts them in line or side by side, and Blend picks between their outputs.\n\n"
        "Patch bay: drag from a jack on the left to a jack on the right; double-click a cord to pull it.";

    const char* const kAbout =
        "Crone is a one-voice synthesiser.\n\n"
        "Two oscillators and noise meet in the mixer, go through a four-stage ladder filter and out through the amp. The envelope shapes the amp and the filter; the slow spirit (an LFO) moves pitch, filter and pulse width.\n\n"
        "Play it from a MIDI track or keyboard. The last key wins. Overlapping keys glide without restarting the envelope unless Retrigger is on.\n\n"
        "Spinning arp: switch on Arp and hold a chord. With Latch the pattern runs on after you let go, and the next chord replaces it. With Host tempo it follows the project.\n\n"
        "Word: type one and the arp plays it, a note a letter: A to G are those notes, H is the next A, and on up. A space is a rest. Hold C to hear the letters as written; another key moves them all.\n\n"
        "Patch bay: drag from a jack on the left to a jack on the right. A cable replaces that input's usual connection. Take a plugged input to move its cable; drop it on nothing, double-click the cord or right-click the input to pull it.\n\n"
        "Step loom: click a step to switch it on, drag the little sliders for how hard it is struck, and use the wheel over a step to change its note. Play runs it by itself; while the project plays it follows the project. Right-click a step for slide, chance and repeats.\n\n"
        "Spring adds the tank. Sync locks the LFO to the tempo. The Vel dials let softer playing close the filter or drop the level.\n\n"
        "Drive pushes the mixer into the filter. Near the top of Resonance the filter sings by itself; with both mixer dials at zero and Key tracking on Full it plays in tune.";
}

juce::AudioProcessorEditor* CroneTraits::createEditor (sk::SkProcessorBase& p)
{
    cronePalette();
    return sk::rite::makeEditor<CroneEditor> (static_cast<CroneProcessor&> (p));
}

//==============================================================================
CroneKeys::CroneKeys (CroneProcessor& p, int paramIndex, bool isWave)
    : proc (p), param (paramIndex), count (p.info (paramIndex).numChoices), wave (isWave)
{
    setTooltip (p.paramHelp (param));
    sk::help::setTipTitle (*this, juce::String (p.info (param).name));
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

int CroneKeys::at (int x) const { return juce::jlimit (0, count - 1, x * count / juce::jmax (1, getWidth())); }

void CroneKeys::mouseDown (const juce::MouseEvent& e)
{
    proc.setParamFromUi (param, (float) at (e.x));
    poll();
}

void CroneKeys::mouseMove (const juce::MouseEvent& e) { if (at (e.x) != over) { over = at (e.x); repaint(); } }

void CroneKeys::poll()
{
    const int now = juce::roundToInt (proc.getParam (param));
    if (now != shown) { shown = now; repaint(); }
}

void CroneKeys::paint (juce::Graphics& g)
{
    const int now = juce::roundToInt (proc.getParam (param));
    const float w = (float) getWidth() / (float) count;
    for (int i = 0; i < count; ++i)
    {
        const auto cell = juce::Rectangle<float> (w * (float) i, 0.0f, w, (float) getHeight()).reduced (1.5f, 1.0f);
        gm::key (g, cell, i == now, i == over, false);
        const auto c = gm::keyInk (i == now);
        if (wave) waveShape (g, cell.withSizeKeepingCentre (juce::jmin (26.0f, cell.getWidth() - 10.0f), cell.getHeight() - 12.0f), i, c);
        else
        {
            g.setColour (c);
            g.setFont (gm::book (12.5f));
            g.drawFittedText (proc.info (param).choices[i], cell.reduced (2.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
        }
    }
}

//==============================================================================
CroneWord::CroneWord (CroneProcessor& p) : proc (p)
{
    field.setInputRestrictions (16, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ ");
    field.setJustification (juce::Justification::centred);
    field.setTooltip ("Type a word and the arpeggiator plays it. Empty: it plays the keys you hold.");
    sk::help::setTipTitle (field, "Word");
    field.onTextChange = [this] { take(); };
    field.onReturnKey = [this] { field.giveAwayKeyboardFocus(); };
    addAndMakeVisible (field);
    refreshLook();
}

void CroneWord::refreshLook()
{
    const auto& P = sk::rite::pal();
    field.setFont (gm::book (17.0f));
    field.setColour (juce::TextEditor::backgroundColourId, juce::Colour (gm::theme().card));
    field.setColour (juce::TextEditor::outlineColourId, gm::gold (0.5f));
    field.setColour (juce::TextEditor::focusedOutlineColourId, gm::gold (0.95f));
    field.setColour (juce::CaretComponent::caretColourId, P.ink);
    field.applyColourToAllText (P.ink);
    field.setColour (juce::TextEditor::textColourId, P.ink);
    field.setTextToShowWhenEmpty ("type a word", P.dim);
    field.applyFontToAllText (gm::book (17.0f));
}

juce::String CroneWord::spelled() const
{
    juce::String s;
    for (int i = 0; i < 16; ++i)
    {
        const int l = letter (i);
        s += l >= 1 && l <= 26 ? juce::String::charToString ((juce::juce_wchar) ('A' + l - 1)) : juce::String (" ");
    }
    return s.trimEnd();
}

void CroneWord::take()
{
    const auto text = field.getText().toUpperCase();
    for (int i = 0; i < 16; ++i)
    {
        const auto c = i < text.length() ? text[i] : 0;
        const int value = c >= 'A' && c <= 'Z' ? (int) (c - 'A') + 1 : c == ' ' ? 27 : 0;
        if (value != letter (i)) proc.setParamFromUi (crone::pWord + i, (float) value);
    }
    shown = spelled();
    repaint();
}

void CroneWord::poll (int playing)
{
    // a preset, undo or a reopened project changed the word
    if (const auto now = spelled(); now != shown && ! field.hasKeyboardFocus (true))
    {
        shown = now;
        field.setText (now, false);
        repaint();
    }
    if (playing != lit) { lit = playing; repaint(); }
}

void CroneWord::paint (juce::Graphics& g)
{
    const auto& P = sk::rite::pal();
    static const char* notes[7] = { "a", "b", "c", "d", "e", "f", "g" };
    const float w = (float) getWidth() / 16.0f;
    for (int i = 0; i < 16; ++i)
    {
        const int l = letter (i);
        if (l < 1 || l > 27) continue;
        const auto cell = juce::Rectangle<float> (w * (float) i, 32.0f, w, 26.0f).reduced (1.0f, 0.0f);
        gm::key (g, cell, i == lit, false, false);
        g.setColour (gm::keyInk (i == lit));
        g.setFont (gm::book (14.0f));
        // the note's name, and a dot for each octave above the first
        g.drawText (l == 27 ? "-" : notes[(l - 1) % 7], cell.withTrimmedBottom (6.0f), juce::Justification::centred, false);
        if (l <= 26)
            for (int d = 0, n = (l - 1) / 7; d < n; ++d)
                gm::diamond (g, { cell.getCentreX() + 5.0f * ((float) d - 0.5f * (float) (n - 1)), cell.getBottom() - 5.0f }, 1.8f, gm::keyInk (i == lit));
    }
    if (shown.isEmpty())
    {
        g.setColour (P.dim); g.setFont (gm::italic (12.5f));
        g.drawText ("a to g are notes, h is the next a, and on up", juce::Rectangle<float> (0.0f, 34.0f, (float) getWidth(), 20.0f), juce::Justification::centred, false);
    }
}

//==============================================================================
CroneBay::Jack CroneBay::hit (juce::Point<float> at) const
{
    for (int i = 0; i < numOut(); ++i) if (jack (true, i).getDistanceFrom (at) < 13.0f) return { true, i };
    for (int i = 0; i < numIn(); ++i)  if (jack (false, i).getDistanceFrom (at) < 13.0f) return { false, i };
    return {};
}

juce::Path CroneBay::cord (juce::Point<float> a, juce::Point<float> b)
{
    // it leaves each jack sideways and sags, more the shorter it is
    const float reach = (b.x >= a.x ? 1.0f : -1.0f) * juce::jmax (24.0f, std::abs (b.x - a.x) * 0.45f);
    const float sag = juce::jlimit (6.0f, 34.0f, 44.0f - a.getDistanceFrom (b) * 0.12f);
    juce::Path p;
    p.startNewSubPath (a);
    p.cubicTo (a.translated (reach, sag), b.translated (-reach, sag), b);
    return p;
}

int CroneBay::cordAt (juce::Point<float> at) const
{
    for (int i = numIn() - 1; i >= 0; --i)
        if (const int o = cable (i); o >= 0)
        {
            const auto p = cord (jack (true, o), jack (false, i));
            juce::Point<float> closest;
            p.getNearestPoint (at, closest);
            if (closest.getDistanceFrom (at) < 6.0f) return i;
        }
    return -1;
}

void CroneBay::mouseDown (const juce::MouseEvent& e)
{
    from = {};
    mouse = e.position;
    const auto j = hit (e.position);
    if (j.i < 0) return;
    if (e.mods.isPopupMenu()) { if (! j.out && cable (j.i) >= 0) plug (j.i, -1); return; }
    from = j;
    if (! j.out)
        if (const int o = cable (j.i); o >= 0) { from = { true, o }; plug (j.i, -1); }
    repaint();
}

void CroneBay::mouseDrag (const juce::MouseEvent& e)
{
    mouse = e.position;
    over = hit (e.position);
    repaint();
}

void CroneBay::mouseUp (const juce::MouseEvent& e)
{
    const auto to = hit (e.position);
    if (from.i >= 0 && to.i >= 0 && to.out != from.out)
        plug (from.out ? to.i : from.i, from.out ? from.i : to.i);
    from = {};
    repaint();
}

void CroneBay::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (hit (e.position).i < 0)
        if (const int i = cordAt (e.position); i >= 0) plug (i, -1);
}

void CroneBay::mouseMove (const juce::MouseEvent& e)
{
    mouse = e.position;
    const auto now = hit (e.position);
    if (now.i != over.i || now.out != over.out) { over = now; repaint(); }
    setMouseCursor (now.i >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

juce::String CroneBay::getTooltip()
{
    static const char* outs[numOuts] = { "Oscillator I.", "Oscillator II.", "White noise.", "The mixer's sum.", "The filter's output.", "The high-pass's output.",
        "The envelope.", "The LFO.", "The key's pitch, 0 at middle C.", "On while a key is down.", "How hard the key was played.", "The mod wheel.", "The attenuator's output." };
    static const char* ins[numIns] = { "Moves oscillator I's pitch.", "Moves oscillator II's pitch.", "Moves the pulse width.", "Added to the mixer.", "Replaces the mixer into the filter.",
        "Moves the cutoff.", "Into the high-pass.", "Replaces the filter into the amp.", "Opens the amp instead of the envelope.", "Starts the envelope instead of the keys.",
        "Moves the LFO's speed.", "Into the attenuator." };
    static const char* tOuts[crone::thk::numOuts] = { "The oscillator.", "The modulator.", "The two multiplied.", "White noise.", "The filter's output.", "The folder's output.",
        "Envelope A.", "Envelope B.", "The first path's note.", "The second path's note.", "A pulse at each step of the first path.", "A pulse at each step of the second path." };
    static const char* tIns[crone::thk::numIns] = { "Moves the oscillator's pitch.", "Moves the modulator's pitch.", "Added to FM.", "Replaces the noise.", "Replaces what goes into the filter.",
        "Moves the cutoff.", "Added to Fold.", "Added to Bias.", "Added to Blend.", "Opens the amp instead of envelope A.", "Strikes envelope A instead of the first path.",
        "Strikes envelope B instead of the second path.", "Added to Corrupt." };
    if (from.i >= 0 || over.i < 0) return {};
    if (machine == 1) return over.out ? tOuts[over.i] : tIns[over.i];
    return over.out ? outs[over.i] : ins[over.i];
}

void CroneBay::poll()
{
    juce::int64 now = 0;
    for (int i = 0; i < numIn(); ++i) now = now * 16 + (cable (i) + 1);
    if (now != shown) { shown = now; repaint(); }
}

void CroneBay::paint (juce::Graphics& g)
{
    const auto& P = sk::rite::pal();
    static const juce::uint32 thread[] = { 0xffc4607e, 0xffbf9f5f, 0xff74a794, 0xffa892c8, 0xffd9824e, 0xff7c9cc4 };
    const auto colour = [] (int output) { return juce::Colour (thread[output % 6]); };

    g.setFont (gm::book (12.5f));
    for (int side = 0; side < 2; ++side)
    {
        const bool out = side == 0;
        for (int i = 0; i < (out ? numOut() : numIn()); ++i)
        {
            const auto c = jack (out, i);
            g.setColour (P.ink);
            g.drawText (machine == 1 ? (out ? kThicketOuts[i] : kThicketIns[i]) : (out ? kOutNames[i] : kInNames[i]), out ? juce::Rectangle<float> (0.0f, c.y - 9.0f, c.x - 13.0f, 18.0f) : juce::Rectangle<float> (c.x + 13.0f, c.y - 9.0f, 66.0f, 18.0f),
                        out ? juce::Justification::centredRight : juce::Justification::centredLeft, false);
        }
    }

    const auto drawCord = [&g] (const juce::Path& p, juce::Colour col)
    {
        const auto line = [&] (float w, float alpha) { g.setColour (col.withAlpha (alpha)); g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); };
        line (9.0f, 0.10f); line (5.0f, 0.22f); line (2.4f, 0.95f);
    };
    const auto drawJack = [&] (bool out, int i, int plugged)
    {
        const auto c = jack (out, i);
        const bool target = from.i >= 0 && out != from.out, hot = over.i == i && over.out == out;
        g.setColour (juce::Colour (gm::theme().card)); g.fillEllipse (c.x - 8.0f, c.y - 8.0f, 16.0f, 16.0f);
        g.setColour (gm::gold (hot || target ? 1.0f : 0.6f)); g.drawEllipse (c.x - 8.0f, c.y - 8.0f, 16.0f, 16.0f, hot ? 2.0f : 1.2f);
        g.setColour (plugged >= 0 ? colour (plugged) : juce::Colour (0xff0d0f13)); g.fillEllipse (c.x - 4.0f, c.y - 4.0f, 8.0f, 8.0f);
    };

    for (int i = 0; i < numIn(); ++i)
        if (const int o = cable (i); o >= 0) drawCord (cord (jack (true, o), jack (false, i)), colour (o));
    for (int o = 0; o < numOut(); ++o)
    {
        int used = -1;
        for (int i = 0; i < numIn(); ++i) if (cable (i) == o) used = o;
        drawJack (true, o, used);
    }
    for (int i = 0; i < numIn(); ++i) drawJack (false, i, cable (i));
    if (from.i >= 0) drawCord (cord (jack (from.out, from.i), mouse), from.out ? colour (from.i) : P.ink);
}

//==============================================================================
ThicketSteps::ThicketSteps (CroneProcessor& p, int sequencer) : proc (p), seq (sequencer)
{
    setTooltip ("Drag in a column for its note. Click the mark under a column to switch the step on or off.");
    sk::help::setTipTitle (*this, seq == 0 ? "First path" : "Second path");
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    poll (nullptr);
}

void ThicketSteps::poll (const crone::Dsp::View* view)
{
    int b = juce::roundToInt (proc.getParam (seq == 0 ? crone::tBitsA : crone::tBitsB)), here = -1;
    float v[8];
    for (int i = 0; i < 8; ++i) v[i] = proc.getParam ((seq == 0 ? crone::tStepA : crone::tStepB) + i) * 0.01f;
    // the engine's own copy is what plays (Corrupt may have moved it from the dials)
    if (view != nullptr) { b = view->bits[seq]; here = view->at[seq]; for (int i = 0; i < 8; ++i) v[i] = view->step[seq][i]; }
    juce::int64 now = b * 64 + here * 4096 + length() * 8;
    for (int i = 0; i < 8; ++i) now = now * 101 + juce::roundToInt (v[i] * 100.0f);
    for (int p : { (int) crone::tPitch, (int) crone::tModPitch, (int) crone::tRangeA, (int) crone::tRangeB, (int) crone::tScale })
        now = now * 131 + juce::roundToInt (proc.getParam (p));
    if (now == state) return;
    state = now; on = b; at = here;
    for (int i = 0; i < 8; ++i) shown[i] = v[i];
    repaint();
}

void ThicketSteps::set (const juce::MouseEvent& e)
{
    if (held < 0) return;
    const float v = juce::jlimit (0.0f, 1.0f, (92.0f - e.position.y) / 74.0f);
    const float whole = (float) juce::roundToInt (v * 100.0f);
    proc.setParamFromUi ((seq == 0 ? crone::tStepA : crone::tStepB) + held, whole);
    proc.postEvent (crone::Dsp::evStepValue, (float) seq, (float) held, whole * 0.01f);
    shown[held] = whole * 0.01f; state = -1;
    repaint();
}

void ThicketSteps::mouseDown (const juce::MouseEvent& e)
{
    const int i = juce::jlimit (0, 7, (int) (e.position.x * 8.0f / (float) getWidth()));
    held = -1;
    if (e.position.y < 96.0f) { held = i; set (e); return; }
    const bool now = ((on >> i) & 1) == 0;
    const int param = seq == 0 ? crone::tBitsA : crone::tBitsB;
    const int bits = juce::roundToInt (proc.getParam (param));
    proc.setParamFromUi (param, (float) (now ? bits | (1 << i) : bits & ~(1 << i)));
    proc.postEvent (crone::Dsp::evStepOn, (float) seq, (float) i, now ? 1.0f : 0.0f);
    on = now ? on | (1 << i) : on & ~(1 << i); state = -1;
    repaint();
}

void ThicketSteps::mouseDrag (const juce::MouseEvent& e) { set (e); }

void ThicketSteps::paint (juce::Graphics& g)
{
    const auto& P = sk::rite::pal();
    const float w = (float) getWidth() / 8.0f;
    const int n = length();
    const float base = proc.getParam (seq == 0 ? crone::tPitch : crone::tModPitch), range = proc.getParam (seq == 0 ? crone::tRangeA : crone::tRangeB);
    const int scale = juce::roundToInt (proc.getParam (crone::tScale));
    for (int i = 0; i < 8; ++i)
    {
        const bool used = i < n, lit = (on >> i) & 1, here = i == at;
        const float alpha = used ? 1.0f : 0.25f;
        const auto column = juce::Rectangle<float> (w * (float) i, 0.0f, w, (float) getHeight());
        const auto track = juce::Rectangle<float> (column.getCentreX() - 11.0f, 18.0f, 22.0f, 74.0f);
        g.setColour (juce::Colour (gm::theme().card)); g.fillRoundedRectangle (track, 5.0f);
        g.setColour (gm::gold ((here ? 1.0f : 0.35f) * alpha)); g.drawRoundedRectangle (track, 5.0f, here ? 2.0f : 1.0f);
        const float top = track.getBottom() - 4.0f - shown[i] * (track.getHeight() - 8.0f);
        g.setColour (P.accent.withAlpha ((lit ? 0.85f : 0.25f) * alpha));
        g.fillRoundedRectangle (track.reduced (4.0f).withTop (top), 2.0f);
        g.setColour ((lit ? P.ink : P.dim).withAlpha (alpha));
        g.fillRect (track.getX() + 2.0f, top - 1.0f, track.getWidth() - 4.0f, 2.0f);
        const int note = juce::roundToInt (base + (float) crone::thk::quantise (shown[i] * range, scale));
        g.setFont (gm::book (12.5f));
        g.drawText (juce::String (kNoteNames[((note % 12) + 12) % 12]) + juce::String (note / 12 - 1), column.withHeight (16.0f), juce::Justification::centred, false);
        const juce::Point<float> mark { column.getCentreX(), 106.0f };
        if (lit) gm::diamond (g, mark, 7.0f, P.accent.withAlpha (alpha));
        else { g.setColour (gm::gold (0.5f * alpha)); g.drawEllipse (mark.x - 4.0f, mark.y - 4.0f, 8.0f, 8.0f, 1.2f); }
    }
}

//==============================================================================
void CroneEditor::Sheet::paint (juce::Graphics& g)
{
    const auto& P = sk::rite::pal();
    gm::panel (g, getLocalBounds().toFloat().reduced (0.5f), 12.0f, juce::Colour (gm::theme().panel), 0.75f, 0.25f, {}, false);
    g.setColour (P.accent); g.setFont (gm::book (18.0f));
    g.drawText ("What it does", 24, 14, 300, 24, juce::Justification::centredLeft, false);
    g.setColour (P.ink); g.setFont (gm::book (14.5f));
    g.drawFittedText (thicket ? kAboutThicket : kAbout, getLocalBounds().reduced (24, 16).withTrimmedTop (34), juce::Justification::topLeft, 40, 1.0f);
}

//==============================================================================
sk::rite::Node* CroneEditor::dial (int param, const juce::String& label, int x, int y)
{
    dials.push_back (std::make_unique<sk::rite::Node> (proc, param, label));
    auto* d = dials.back().get();
    d->setBounds (x, y, 72, 80);
    d->gmCy = 31.0f; d->gmLabelY = 66.0f; d->gmNumber = true;
    addAndMakeVisible (d);
    return d;
}

CroneKeys* CroneEditor::keys (int param, juce::Rectangle<int> r, bool wave)
{
    keyRows.push_back (std::make_unique<CroneKeys> (proc, param, wave));
    keyRows.back()->setBounds (r);
    addAndMakeVisible (*keyRows.back());
    return keyRows.back().get();
}

void CroneEditor::toggle (int param, const juce::String& text, juce::Rectangle<int> r)
{
    toggles.push_back (std::make_unique<sk::rite::RiteButton> (text));
    auto& b = *toggles.back();
    b.setBounds (r);
    b.setClickingTogglesState (true);
    b.setTooltip (proc.paramHelp (param));
    sk::help::setTipTitle (b, juce::String (proc.info (param).name));
    addAndMakeVisible (b);
    attachments.push_back (std::make_unique<juce::ButtonParameterAttachment> (*proc.state->getParameter (proc.info (param).id), b, nullptr));
}

CroneEditor::CroneEditor (CroneProcessor& p) : proc (p), chip (p), word (p), bay (p), strip (p, p.engineForUi().pattern()), stepsA (p, 0), stepsB (p, 1), tips (this, 600)
{
    setLookAndFeel (&lnf);

    // oscillators: a wave row and an octave row for each, then what they share
    keys (pWave1,   { 44, 100, 128, 32 }, true);
    keys (pOctave1, { 176, 100, 140, 32 });
    keys (pWave2,   { 44, 150, 128, 32 }, true);
    keys (pOctave2, { 176, 150, 140, 32 });
    dial (pTune, "Tune", 28, 218);
    dial (pDetune, "Detune", 100, 218);
    dial (pDrift, "Drift", 172, 218);
    toggle (pSync, "Sync", { 250, 234, 62, 30 });

    dial (pMix1, "Osc I", 350, 90);
    dial (pMix2, "Osc II", 350, 170);
    dial (pNoise, "Noise", 350, 250);

    cutoff = dial (pCutoff, "Cutoff", 462, 90);
    dial (pResonance, "Resonance", 556, 90);
    dial (pDrive, "Drive", 462, 176);
    dial (pEnvAmount, "Env amount", 556, 176);
    keys (pKeyTrack, { 462, 288, 168, 28 });

    dial (pAttack, "Attack", 662, 90);
    dial (pDecay, "Decay", 736, 90);
    dial (pSustain, "Sustain", 662, 176);
    dial (pRelease, "Release", 736, 176);
    toggle (pRetrigger, "Retrig", { 814, 158, 60, 30 });
    keys (pVca, { 664, 288, 208, 28 });

    keys (pLfoShape, { 30, 386, 280, 32 });
    lfoRate = dial (pLfoRate, "Rate", 44, 438);
    dial (pLfoSync, "Sync", 134, 438);
    dial (pLfoPitch, "Pitch", 224, 438);
    dial (pLfoCutoff, "Filter", 88, 528);
    dial (pLfoWidth, "Width", 180, 528);

    dial (pGlide, "Glide", 336, 368);
    dial (pBend, "Bend", 408, 368);
    dial (pVelFilter, "Vel filter", 336, 452);
    dial (pVelVolume, "Vel volume", 408, 452);
    dial (pVolume, "Volume", 372, 536);

    // the step sequencer: the kit's strip, on the engine's pattern
    strip.setBounds (28, 656, 844, sk::steps::Strip::kHeight);
    strip.ownPattern = [this] { crone::presetPattern (proc.getPresetIndex(), proc.engineForUi().pattern()); };
    {
        std::vector<int> tunes;
        for (int i = 0; i < (int) crone::presets().size(); ++i)
        {
            sk::steps::Pattern t; t.tuned = true; crone::presetPattern (i, t);
            if (! t.empty()) { tunes.push_back (i); strip.patternNames.add (crone::presets()[(size_t) i].name); }
        }
        strip.patternOf = [this, tunes] (int i) { if (i >= 0 && i < (int) tunes.size()) crone::presetPattern (tunes[(size_t) i], proc.engineForUi().pattern()); };
    }
    addAndMakeVisible (strip);

    toggle (pArp, "Arp", { 504, 368, 70, 30 });
    toggle (pLatch, "Latch", { 580, 368, 70, 30 });
    keys (pArpOctaves, { 740, 369, 132, 28 });
    keys (pArpMode, { 504, 404, 368, 28 });
    keys (pArpRate, { 504, 438, 368, 28 });
    dial (pArpGate, "Gate", 504, 472);
    toggle (pHostTempo, "Host tempo", { 586, 492, 100, 30 });
    tempo = dial (pTempo, "Tempo", 698, 472);
    noteR = { 782.0f, 478.0f, 90.0f, 60.0f };
    word.setBounds (504, 558, 368, 60);
    addAndMakeVisible (word);

    dial (pHighPass, "High-pass", 934, 538);
    dial (pAttenuator, "Attenuator", 1038, 538);
    for (auto* child : getChildren()) hearthParts.push_back (child);

    // Thicket's controls, in the same places
    keys (tWave,    { 60, 98, 248, 28 });
    keys (tModWave, { 60, 132, 248, 28 });
    dial (tPitch, "Pitch", 28, 168);
    dial (tModPitch, "Mod pitch", 100, 168);
    dial (tFm, "FM", 172, 168);
    dial (tNoise, "Noise", 244, 168);
    dial (tOsc, "Osc", 64, 248);
    dial (tMod, "Mod", 136, 248);
    dial (tRing, "Ring", 208, 248);

    dial (tFold, "Fold", 344, 92);
    dial (tBias, "Bias", 422, 92);
    dial (tCutoff, "Cutoff", 500, 92);
    dial (tResonance, "Resonance", 574, 92);
    dial (tBand, "Low to band", 380, 184);
    dial (tBlend, "Blend", 538, 184);
    keys (tOrder, { 344, 288, 292, 28 });

    dial (tDecayA, "Decay A", 690, 90);
    dial (tDecayB, "Decay B", 778, 90);
    dial (tEnvFm, "To FM", 690, 170);
    dial (tEnvPitch, "To pitch", 778, 170);
    dial (tEnvCutoff, "To cutoff", 690, 250);
    dial (tEnvFold, "To fold", 778, 250);

    for (int s = 0; s < 2; ++s)
    {
        auto& row = s == 0 ? stepsA : stepsB;
        const int y = s == 0 ? 362 : 522;
        row.setBounds (28, y, 576, 120);
        addAndMakeVisible (row);
        dial (s == 0 ? tRangeA : tRangeB, "Range", 632, y + 20);
        dial (s == 0 ? tLengthA : tLengthB, "Length", 718, y + 20);
        auto& shift = s == 0 ? shiftA : shiftB;
        shift.setBounds (804, y + 36, 66, 30);
        shift.setTooltip ("Moves every step of this path one on.");
        shift.onClick = [this, s] { proc.sendCommand (s == 0 ? crone::Dsp::cmdShiftA : crone::Dsp::cmdShiftB); };
        addAndMakeVisible (shift);
    }

    toggle (tRun, "Run", { 28, 694, 70, 30 });
    toggle (pHostTempo, "Host tempo", { 104, 694, 100, 30 });
    thicketTempo = dial (pTempo, "Tempo", 208, 668);
    keys (tRate, { 286, 695, 288, 28 });
    dial (tScale, "Scale", 582, 668);
    dial (tCorrupt, "Corrupt", 656, 668);
    restore.setBounds (732, 684, 60, 26);
    restore.setTooltip ("Puts the steps back to what you last set, undoing Corrupt.");
    restore.onClick = [this] { proc.sendCommand (crone::Dsp::cmdRestore); };
    addAndMakeVisible (restore);
    keep.setBounds (732, 714, 60, 26);
    keep.setTooltip ("Writes what is playing into the steps, so a preset of yours keeps it and Reset returns to it.");
    keep.onClick = [this]
    {
        for (int s = 0; s < 2; ++s)
        {
            const auto& row = s == 0 ? stepsA : stepsB;
            for (int i = 0; i < 8; ++i) proc.setParamFromUi ((s == 0 ? tStepA : tStepB) + i, (float) juce::roundToInt (row.value (i) * 100.0f));
            proc.setParamFromUi (s == 0 ? tBitsA : tBitsB, (float) row.bits());
        }
    };
    addAndMakeVisible (keep);
    dial (tVolume, "Volume", 806, 668);
    for (auto* child : getChildren())
        if (std::find (hearthParts.begin(), hearthParts.end(), child) == hearthParts.end()) thicketParts.push_back (child);

    // what both machines have
    bay.setBounds (904, 96, 236, 434);
    addAndMakeVisible (bay);
    dial (pSpring, "Mix", 934, 656);
    dial (pSpringLength, "Length", 1038, 656);
    machineKeys = keys (pMachine, { 560, 16, 220, 28 });


    addAndMakeVisible (chip); addAndMakeVisible (light); addAndMakeVisible (help);
    addChildComponent (about);
    help.setTooltip ("What Crone does");
    help.onClick = [this] { about.setVisible (! about.isVisible()); about.toFront (false); };
    about.close.onClick = [this] { about.setVisible (false); };
    light.setTooltip ("The same window on parchment (kept for every Audio Summoner plugin that has it).");
    light.onClick = [this] { sk::lightmode::set (! sk::lightmode::on()); cronePalette(); refreshLook(); };

    refreshLook();
    showMachine();
    setSize (kW, kH);
    startTimerHz (24);
}

CroneEditor::~CroneEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void CroneEditor::resized()
{
    chip.setBounds (kW - 18 - 28 - 8 - 66 - 10 - 220, 16, 220, 28);
    light.setBounds (kW - 18 - 28 - 8 - 66, 16, 66, 28);
    help.setBounds (kW - 18 - 28, 16, 28, 28);
    about.setBounds (270, 78, kW - 540, 560);
}

void CroneEditor::showMachine()
{
    proc.followSide();
    const int now = juce::roundToInt (proc.getParam (pMachine));
    if (now == machine) return;
    machine = now;
    for (auto* child : hearthParts) child->setVisible (now == 0);
    for (auto* child : thicketParts) child->setVisible (now == 1);
    bay.setMachine (now);
    about.thicket = now == 1;
    presetSeen = -2;
    repaint();
}

void CroneEditor::refreshLook()
{
    lnf.refresh();
    word.refreshLook();
    light.setToggleState (sk::lightmode::on(), juce::dontSendNotification);
    std::function<void (juce::Component&)> all = [&] (juce::Component& c) { c.repaint(); for (auto* k : c.getChildren()) all (*k); };
    all (*this);
}

void CroneEditor::timerCallback()
{
    showMachine();
    for (auto& k : keyRows) k->poll();

    crone::Dsp::View v; const bool have = proc.copyView (v);
    // (before the engine has run, the dials are what there is to show)
    const bool sounding = have && (v.bits[0] | v.bits[1]) != 0;
    stepsA.poll (sounding ? &v : nullptr);
    stepsB.poll (sounding ? &v : nullptr);
    // the cutoff dial glows with the envelope
    const float lit = have ? v.env : 0.0f;
    if (std::abs (lit - cutoff->lit) > 0.02f) { cutoff->lit = lit; cutoff->repaint(); }
    word.poll (have ? v.arpLetter : -1);
    bay.poll();
    const int now = have ? v.arpNote : -1;
    if (now != note) { note = now; repaint (noteR.toNearestInt()); }
    const bool ownRate = proc.getParam (pLfoSync) < 0.5f;
    if (lfoRate->isEnabled() != ownRate) { lfoRate->setEnabled (ownRate); lfoRate->setAlpha (ownRate ? 1.0f : 0.4f); }
    const bool free = proc.getParam (pHostTempo) < 0.5f;
    for (auto* t : { tempo, thicketTempo }) if (t->isEnabled() != free) { t->setEnabled (free); t->setAlpha (free ? 1.0f : 0.4f); }
    if (proc.getPresetIndex() != presetSeen || proc.presetIsEdited() != editedSeen)
    {
        presetSeen = proc.getPresetIndex(); editedSeen = proc.presetIsEdited();
        chip.repaint();
    }
}

void CroneEditor::paint (juce::Graphics& g)
{
    const auto& P = sk::rite::pal();
    gm::ground (g, kW, kH, 1, [] (juce::Graphics&) {});
    gm::header (g, "Crone", "an old one-voice synthesiser", spindle, P.accent, 300.0f);
    brand::mark (brand::logo, { 16.0f, 10.0f, 42.0f, 40.0f }); brand::mark (brand::name, {}); brand::mark (brand::versionTag, {});
    gm::rule (g, 18.0f, (float) kW - 18.0f, 58.5f, 0.42f, 0.0f);

    const auto drawPanel = [&] (const Panel& panel)
    {
        const auto r = panel.r.toFloat();
        gm::panel (g, r, 9.0f, juce::Colour (gm::theme().panel), 0.55f, 0.18f, {}, false);
        g.setColour (P.accent); g.setFont (gm::italic (14.0f));
        g.drawText (panel.name, r.withHeight (20.0f).translated (0.0f, 3.0f), juce::Justification::centred, false);
    };
    if (machine == 1)
    {
        for (const auto& panel : kThicketPanels) drawPanel (panel);
        g.setColour (P.dim); g.setFont (gm::italic (12.0f));
        g.drawText ("osc", juce::Rectangle<int> (24, 98, 32, 28), juce::Justification::centred, false);
        g.drawText ("mod", juce::Rectangle<int> (24, 132, 32, 28), juce::Justification::centred, false);
        g.drawText ("order", juce::Rectangle<int> (344, 270, 292, 16), juce::Justification::centred, false);
        gm::footer (g, (float) kW, 758.0f, "Mono voice");
        return;
    }
    for (const auto& panel : kPanels) drawPanel (panel);

    g.setColour (P.dim); g.setFont (gm::book (17.0f));
    g.drawText ("I",  juce::Rectangle<int> (22, 100, 20, 32), juce::Justification::centred, false);
    g.drawText ("II", juce::Rectangle<int> (22, 150, 20, 32), juce::Justification::centred, false);
    g.setFont (gm::italic (12.0f));
    g.drawText ("key tracking", juce::Rectangle<int> (462, 270, 168, 16), juce::Justification::centred, false);
    g.drawText ("amp follows",  juce::Rectangle<int> (664, 270, 208, 16), juce::Justification::centred, false);

    // the note the arpeggiator holds
    static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    gm::panel (g, noteR, 7.0f, juce::Colour (gm::theme().card), note >= 0 ? 0.9f : 0.35f, 0.12f, {}, false);
    g.setColour (P.dim); g.setFont (gm::italic (11.5f));
    g.drawText ("note", noteR.withHeight (16.0f).translated (0.0f, 3.0f), juce::Justification::centred, false);
    g.setColour (note >= 0 ? P.ink : P.dim.withAlpha (0.5f));
    g.setFont (gm::book (22.0f));
    g.drawText (note >= 0 ? juce::String (names[note % 12]) + juce::String (note / 12 - 1) : juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x93")),
                noteR.withTrimmedTop (14.0f), juce::Justification::centred, false);

    gm::footer (g, (float) kW, 758.0f, "Mono voice");
}
