#include "AcolyteEditor.h"
#include <cmath>

using namespace aco;
using sk::rite2::Icon;
using sk::rite2::mono;

namespace
{
    void acolytePalette()
    {
        sk::rite2::slate (juce::Colour (0xffd9622e), juce::Colour (0xffffd2b8), juce::Colour (0xfff08a52));
    }
    // the mark beside the title: a note
    void acolyteMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
       #ifdef SK_GRIMOIRE
    {
        const auto m = r.getCentre();
        const auto a = sk::rite::pal().accent, k = sk::gm::ink();
        g.setColour (k); g.fillRoundedRectangle (m.x - 1.6f, m.y - 2.0f, 3.2f, 9.0f, 1.2f);
        juce::Path flame; flame.startNewSubPath (m.x, m.y - 8.5f); flame.quadraticTo (m.x + 3.6f, m.y - 3.6f, m.x, m.y - 3.0f); flame.quadraticTo (m.x - 3.6f, m.y - 3.6f, m.x, m.y - 8.5f);
        g.setColour (a); g.fillPath (flame);
        return;
    }
       #endif
        g.setColour (c);
        const float x = r.getCentreX(), y = r.getCentreY();
        g.fillEllipse (x - 6.0f, y + 2.0f, 8.0f, 6.0f);
        g.drawLine (x + 1.5f, y + 5.0f, x + 1.5f, y - 8.0f, 1.4f);
        g.drawLine (x + 1.5f, y - 8.0f, x + 6.5f, y - 4.0f, 1.8f);
    }
    juce::String noteName (int n) { return juce::String (kKeyNames[n % 12]) + juce::String (n / 12 - 2); }   // C3 = 60, as in Cabal

    const char* const kAbout =
        "Acolyte plays the Cabal for you, so you can try its presets with no keyboard.\n\n"
        "Put it in front of Cabal (or any instrument) in the track's effect chain, pick the Style that matches the preset's type "
        "(the preset menu lists them too) and press Play. One Phrase plays a single phrase.\n\n"
        "Each style has four melodies (the numbered keys); Cycle plays all four in turn.\n\n"
        "Cells: Style, Key and Scale of the notes, Octave, Follow Host (the host's tempo, and only while it plays) and One Phrase. "
        "Dials: Space (time between phrases), Strength (velocity) and Length (how long keys are held). At the foot: Tempo "
        "(Pads, Basses, Keys) and Variation. The mod wheel's swell is under the gear.\n\n"
        "It does not know which preset is loaded: choose the Style yourself. Audio passes through unchanged.";
}

juce::AudioProcessorEditor* AcolyteTraits::createEditor (sk::SkProcessorBase& p)
{
    acolytePalette();
    return sk::rite2::makeEditor<AcolyteEditor> (static_cast<AcolyteProcessor&> (p));
}

//==============================================================================
void AcolyteStage::paint (juce::Graphics& g)
{
    const auto& P = sk::rite::screenOrPal();
    const auto r = getLocalBounds().toFloat();
    sk::rite2::drawWell (g, r);
    const int style = juce::jlimit (0, kNumStyles - 1, view.style);
    g.setColour (P.ink); g.setFont (mono (11.0f));
    g.drawText (juce::String (kStyleNames[style]).toUpperCase(), juce::Rectangle<float> (12.0f, 10.0f, r.getWidth() - 24.0f, 14.0f), juce::Justification::centredLeft, false);
    if (haveView && view.lastNote >= 0)
    {
        g.setColour (P.accent2);
        g.drawText (noteName (view.lastNote), juce::Rectangle<float> (12.0f, 10.0f, r.getWidth() - 24.0f, 14.0f), juce::Justification::centredRight, false);
    }
    g.setColour (P.dim); g.setFont (mono (8.5f));
    const int mel = juce::jlimit (0, kMelodies - 1, view.melody);
    g.drawFittedText (juce::String (mel + 1) + ". " + kMelodyNames[style][mel] + (mel == 0 ? ": " + juce::String (kStyleAbout[style]) : juce::String()),
                      juce::Rectangle<int> (12, 26, getWidth() - 24, 26), juce::Justification::topLeft, 2);

    // the roll: the last eight seconds, keys C1 (36) to C6 (96) from the bottom
    const auto roll = juce::Rectangle<float> (34.0f, 58.0f, r.getWidth() - 46.0f, r.getHeight() - 70.0f);
    const float rowH = roll.getHeight() / 61.0f;
    auto yOf = [&] (int n) { return roll.getBottom() - rowH * (float) (juce::jlimit (36, 96, n) - 36 + 1); };
    for (int n = 36; n <= 96; n += 12)
    {
        g.setColour (P.line.withAlpha (n == 60 ? 1.0f : 0.5f)); g.fillRect (roll.getX(), yOf (n) + rowH, roll.getWidth(), 1.0f);
        g.setColour (P.dim); g.setFont (mono (7.5f));
        g.drawText (noteName (n), juce::Rectangle<float> (6.0f, yOf (n) - 3.0f, 24.0f, 10.0f), juce::Justification::centredRight, false);
    }
    if (! haveView) return;
    const float perSec = roll.getWidth() / 8.0f;
    for (int i = 0; i < view.count; ++i)
    {
        const auto& s = view.n[i];
        const float x0 = roll.getRight() - s.age * perSec, x1 = x0 + juce::jmax (2.0f, s.len * perSec);
        const float a = juce::jmax (roll.getX(), x0), b = juce::jmin (roll.getRight(), x1);
        if (b <= a) continue;
        g.setColour (P.accent.withAlpha (0.35f + 0.65f * (float) s.vel / 127.0f));
        g.fillRect (a, yOf (s.note), b - a, juce::jmax (3.0f, rowH));
    }
    g.setColour (P.ink.withAlpha (0.5f)); g.fillRect (roll.getRight(), roll.getY(), 1.0f, roll.getHeight());
}

//==============================================================================
AcolyteEditor::AcolyteEditor (AcolyteProcessor& p)
    : Editor (p, { "Acolyte", kAbout, acolyteMark, "plays test phrases into your instrument" }), typed (p)
{
    setStage (stage);

    cell (false, 0, pStyle, "Style", Icon::wave);
    cell (false, 1, pKey, "Key", Icon::rings);
    cell (false, 2, pScale, "Scale", Icon::order);
    cell (true, 0, pOctave, "Octave", Icon::swap).valueFn = [this]
    {
        const int o = juce::roundToInt (typed.getParam (pOctave));
        return o > 0 ? "+" + juce::String (o) : juce::String (o);
    };
    cell (true, 1, pFollow, "Follow Host", Icon::clock);
    actionCell (true, 2, "One Phrase", Icon::print, [this] { typed.sendCommand (0); }, "Plays one phrase of the style. Does nothing while Play is on.")
        .valueFn = [] { return juce::String ("Hit"); };

    knob (0, pSpace, "Space");
    knob (1, pStrength, "Strength");
    knob (2, pLength, "Length");

    segments ({ { "1", Icon::none }, { "2", Icon::none }, { "3", Icon::none }, { "4", Icon::none }, { "Cycle", Icon::none } }).bindChoice (p, pMelody);
    pill (pPlay, "Play");

    footRow (0, pTempo, "Tempo");
    footRow (1, pVary, "Variation");

    firstPageTitle ("Settings");
    setting (pWheel);
    enableLightMode (acolytePalette);
}

void AcolyteEditor::tick()
{
    if (typed.copyView (stage.view)) stage.haveView = true;
    stage.repaint();
}

void AcolyteEditor::status (juce::String& s)
{
    if (! stage.haveView) return;
    const bool follow = typed.getParam (pFollow) > 0.5f;
    if (typed.getParam (pPlay) > 0.5f && ! stage.view.playing) s = follow ? "Waiting for the host to play" : "Starting";
    else if (stage.view.playing) s = "Playing   .   " + juce::String (stage.view.held) + (stage.view.held == 1 ? " key down" : " keys down");
    else s = "Press Play, or One Phrase";
}

void AcolyteEditor::footer (juce::String& left, juce::String& right)
{
    Editor::footer (left, right);
    right = "MIDI out, channel 1";
}
