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
        { "Spinning arp", { 492, 342, 392, 284 } },
    };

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

    const char* const kAbout =
        "Crone is a one-voice synthesiser.\n\n"
        "Two oscillators and noise meet in the mixer, go through a four-stage ladder filter and out through the amp. The envelope shapes the amp and the filter; the slow spirit (an LFO) moves pitch, filter and pulse width.\n\n"
        "Play it from a MIDI track or keyboard. The last key wins. Overlapping keys glide without restarting the envelope unless Retrigger is on.\n\n"
        "Spinning arp: switch on Arp and hold a chord. With Latch the pattern runs on after you let go, and the next chord replaces it. With Host tempo it follows the project.\n\n"
        "Word: type one and the arp plays it, a note a letter: A to G are those notes, H is the next A, and on up. A space is a rest. Hold C to hear the letters as written; another key moves them all.\n\n"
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
void CroneEditor::Sheet::paint (juce::Graphics& g)
{
    const auto& P = sk::rite::pal();
    gm::panel (g, getLocalBounds().toFloat().reduced (0.5f), 12.0f, juce::Colour (gm::theme().panel), 0.75f, 0.25f, {}, false);
    g.setColour (P.accent); g.setFont (gm::book (18.0f));
    g.drawText ("What it does", 24, 14, 300, 24, juce::Justification::centredLeft, false);
    g.setColour (P.ink); g.setFont (gm::book (14.5f));
    g.drawFittedText (kAbout, getLocalBounds().reduced (24, 16).withTrimmedTop (34), juce::Justification::topLeft, 40, 1.0f);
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

CroneEditor::CroneEditor (CroneProcessor& p) : proc (p), chip (p), word (p), tips (this, 600)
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
    dial (pLfoRate, "Rate", 52, 438);
    dial (pLfoPitch, "Pitch", 216, 438);
    dial (pLfoCutoff, "Filter", 52, 528);
    dial (pLfoWidth, "Width", 216, 528);

    dial (pGlide, "Glide", 336, 392);
    dial (pBend, "Bend", 408, 392);
    dial (pVolume, "Volume", 372, 500);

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

    addAndMakeVisible (chip); addAndMakeVisible (light); addAndMakeVisible (help);
    addChildComponent (about);
    help.setTooltip ("What Crone does");
    help.onClick = [this] { about.setVisible (! about.isVisible()); about.toFront (false); };
    about.close.onClick = [this] { about.setVisible (false); };
    light.setTooltip ("The same window on parchment (kept for every Audio Summoner plugin that has it).");
    light.onClick = [this] { sk::lightmode::set (! sk::lightmode::on()); cronePalette(); refreshLook(); };

    refreshLook();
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
    about.setBounds (140, 78, kW - 280, 460);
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
    for (auto& k : keyRows) k->poll();

    crone::Dsp::View v; const bool have = proc.copyView (v);
    // the cutoff dial glows with the envelope
    const float lit = have ? v.env : 0.0f;
    if (std::abs (lit - cutoff->lit) > 0.02f) { cutoff->lit = lit; cutoff->repaint(); }
    word.poll (have ? v.arpLetter : -1);
    const int now = have ? v.arpNote : -1;
    if (now != note) { note = now; repaint (noteR.toNearestInt()); }
    const bool free = proc.getParam (pHostTempo) < 0.5f;
    if (tempo->isEnabled() != free) { tempo->setEnabled (free); tempo->setAlpha (free ? 1.0f : 0.4f); }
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

    for (const auto& panel : kPanels)
    {
        const auto r = panel.r.toFloat();
        gm::panel (g, r, 9.0f, juce::Colour (gm::theme().panel), 0.55f, 0.18f, {}, false);
        g.setColour (P.accent); g.setFont (gm::italic (14.0f));
        g.drawText (panel.name, r.withHeight (20.0f).translated (0.0f, 3.0f), juce::Justification::centred, false);
    }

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

    gm::footer (g, (float) kW, 642.0f, "Mono voice");
}
