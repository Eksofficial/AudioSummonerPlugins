#include "AetherEditor.h"
#include <algorithm>
#include <cmath>

using namespace aet;
using sk::rite::kPi;
using sk::rite::kTwoPi;

namespace
{
    void aetherPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = grimoire::col::bg;   // the shared ground (docs/design-system); the rest of this palette stays unique
        P.panel = juce::Colour (0xff141a2a);
        P.line = juce::Colour (0xff2c3652);
        P.ink = juce::Colour (0xffe9edf8);
        P.dim = juce::Colour (0xff8d98b8);
        P.accent = juce::Colour (0xff7fb2ff);
        P.accent2 = juce::Colour (0xfff2e6c4);
        P.glow = juce::Colour (0xff9cc6ff);
        sk::rite::applyLight();   // light mode (SkLight.h), if the person has it on
    }

    // the mark beside the title: a rising arc of three
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        for (int i = 0; i < 3; ++i)
        {
            const float s = 0.5f + 0.25f * (float) i;
            g.drawEllipse (r.getCentreX() - r.getWidth() * s * 0.5f, r.getBottom() - r.getHeight() * s, r.getWidth() * s, r.getHeight() * s, 1.3f);
        }
    }

    const char* const kAbout =
        "Aether moves the pitch of any sound, live, and keeps it clean. It does not stretch: the sound keeps its length, and with Keep Formants on a voice keeps its own character, so it can sing higher without turning into a chipmunk.\n\n"
        "Under the hood every steady note is tracked as it moves, so its partials stay locked together as they shift (no phasiness, no warble). Hits are detected and kept sharp, everything above the Tonality Limit is left alone so cymbals and breath stay natural, and the two stereo channels are shifted together so the image does not smear.\n\n"
        "Drag the dial up and down to set the pitch; the small mark on the inner ring is where the formants sit. Quality trades delay for cleanliness: Live 21 ms, Balanced 43 ms, Ultra 85 ms, the one to use for low, close chords (Low Detail, in the settings, doubles the delay and keeps bass notes apart). The delay is reported to the host.\n\n"
        "MODE: Spectral for anything; Voice locks the harmonics of a single voice together; PSOLA cuts a single voice into grains at each period (the most natural for speech with Keep Formants, 33 ms at any Quality); Chord changes single notes inside a chord, even one that is already distorted. Body, in the settings, fills the gaps that pitching up leaves between the harmonics with the voice's own breath.";
}

juce::AudioProcessorEditor* AetherTraits::createEditor (sk::SkProcessorBase& p)
{
    aetherPalette();
    return sk::rite::makeEditor<AetherEditor> (static_cast<AetherProcessor&> (p));
}

//==============================================================================
AetherStage::AetherStage (AetherProcessor& p) : Stage (p), typed (p) {}

void AetherStage::update (float)
{
    if (typed.copyView (view)) haveView = true;
    inSm += (view.in - inSm) * 0.3f;
    outSm += (view.out - outSm) * 0.3f;
    transSm = juce::jmax (transSm * 0.88f, view.transient);
    const float semis = 12.0f * std::log2 (juce::jmax (0.05f, view.ratio));
    needle += (semis - needle) * 0.35f;
}

void AetherStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    const auto& P = cardOrPal();   // (light mode: the stage sits on a dark card)
    const auto c = centre();
    const auto angleOf = [] (float st) { return juce::jlimit (-24.0f, 24.0f, st) / 24.0f * kPi * 0.75f; };

    glow (g, c, 150.0f, P.glow, 0.05f + 0.2f * outSm + 0.15f * transSm);
    g.setColour (P.panel.withAlpha (0.8f));
    g.fillEllipse (c.x - 126.0f, c.y - 126.0f, 252.0f, 252.0f);
    for (float r : { 62.0f, 98.0f, 120.0f })
    {
        g.setColour (P.line.withAlpha (r == 98.0f ? 0.9f : 0.5f));
        g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.0f);
    }
    // semitone ticks, longer on the octaves
    for (int s = -24; s <= 24; ++s)
    {
        const bool oct = s % 12 == 0, fifth = s % 12 == 7 || s % 12 == -5;
        const float a = angleOf ((float) s);
        g.setColour ((oct ? P.ink : P.dim).withAlpha (oct ? 0.9f : fifth ? 0.55f : 0.3f));
        g.drawLine (juce::Line<float> (onCircle (c, oct ? 104.0f : 110.0f, a), onCircle (c, 120.0f, a)), oct ? 1.6f : 1.0f);
    }
    g.setFont (cinzel (9.0f).withExtraKerningFactor (0.15f));
    g.setColour (P.dim.withAlpha (0.9f));
    for (int s : { -24, -12, 0, 12, 24 })
    {
        const auto p = onCircle (c, std::abs (s) == 24 ? 84.0f : 132.0f, angleOf ((float) s));   // the range ends sit inside: outside they are under the knobs
        g.drawText (s > 0 ? "+" + juce::String (s) : juce::String (s), juce::Rectangle<float> (p.x - 14.0f, p.y - 6.0f, 28.0f, 12.0f), juce::Justification::centred, false);
    }

    // the set pitch (a faint wedge from 0) and the pitch now (the needle)
    const float setSt = param (pPitch) + param (pFine) * 0.01f;
    arc (g, c, 113.0f, 0.0f, angleOf (setSt), P.accent.withAlpha (0.5f), 5.0f);
    const float a = angleOf (needle);
    glow (g, onCircle (c, 113.0f, a), 14.0f, P.glow, 0.5f + 0.4f * transSm);
    g.setColour (P.accent2);
    g.drawLine (juce::Line<float> (onCircle (c, 70.0f, a), onCircle (c, 118.0f, a)), 2.2f);
    g.fillEllipse (onCircle (c, 118.0f, a).x - 3.5f, onCircle (c, 118.0f, a).y - 3.5f, 7.0f, 7.0f);

    // the formants, on the inner ring: where they sit now
    const bool lock = param (pLock) > 0.5f;
    const float formantSt = lock ? param (pFormant) : setSt + param (pFormant);
    const auto fp = onCircle (c, 98.0f, angleOf (formantSt));
    g.setColour (lock ? P.accent2 : P.dim);
    g.drawEllipse (fp.x - 5.0f, fp.y - 5.0f, 10.0f, 10.0f, 1.5f);
    g.fillEllipse (fp.x - 1.8f, fp.y - 1.8f, 3.6f, 3.6f);

    // level rings: in on the inside, out on the outside of the hub
    glow (g, c, 30.0f + 18.0f * inSm, P.dim, 0.18f + 0.3f * inSm);
    g.setColour (P.ink);
    g.setFont (cinzel (24.0f).withExtraKerningFactor (0.06f));
    juce::String t = (setSt > 0.004f ? "+" : "") + juce::String (setSt, 2);
    g.drawText (t, juce::Rectangle<float> (c.x - 56.0f, c.y - 24.0f, 112.0f, 26.0f), juce::Justification::centred, false);
    g.setColour (P.accent);
    g.setFont (cinzel (10.0f).withExtraKerningFactor (0.3f));
    g.drawText ("SEMITONES", juce::Rectangle<float> (c.x - 56.0f, c.y + 4.0f, 112.0f, 14.0f), juce::Justification::centred, false);
    g.setColour (P.dim);
    juce::String under = lock ? "FORMANTS KEPT" : "FORMANTS FOLLOW";
    if ((int) std::lround (param (pMode)) == 3)
    {
        // Chord mode: the notes that sound, and what they become
        juce::String from, to;
        for (int j = 0; j < 3; ++j)
        {
            const int m = noteMidi (param (pNote1 + j)); if (m == 0) continue;
            const int t = m + juce::roundToInt (param (pMove1 + j) + setSt);
            from << (from.isEmpty() ? "" : " ") << juce::MidiMessage::getMidiNoteName (m, true, true, 4);
            to << (to.isEmpty() ? "" : " ") << juce::MidiMessage::getMidiNoteName (juce::jlimit (0, 127, t), true, true, 4);
        }
        under = from.isEmpty() ? juce::String ("NO NOTES SET") : from;
        if (from.isNotEmpty()) g.drawText ("to " + to, juce::Rectangle<float> (c.x - 100.0f, c.y + 32.0f, 200.0f, 14.0f), juce::Justification::centred, false);
    }
    g.drawText (under, juce::Rectangle<float> (c.x - 100.0f, c.y + 20.0f, 200.0f, 14.0f), juce::Justification::centred, false);
}

void AetherStage::stageDown (juce::Point<float> p, const juce::MouseEvent&)
{
    const auto c = centre();
    if (std::hypot (p.x - c.x, p.y - c.y) < 135.0f)
    {
        dragging = true;
        startY = p.y;
        dragBegin (pPitch);
    }
}

void AetherStage::stageDrag (juce::Point<float> p, const juce::MouseEvent& e)
{
    if (! dragging) return;
    const float per = e.mods.isShiftDown() ? 40.0f : 5.0f;   // pixels per semitone
    dragSet (dragStartValue - (p.y - startY) / per);
}

void AetherStage::stageWheel (juce::Point<float>, const juce::MouseWheelDetails& w)
{
    setParam (pPitch, param (pPitch) + w.deltaY * 4.0f);
}

//==============================================================================
AetherEditor::AetherEditor (AetherProcessor& p)
    : Editor (p, { "Aether", kAbout, drawMark, 0, 0, {}, {}, false, 0, "pitch and formants, kept clean", 280.0f, 272.0f, 196.0f }), typed (p), stage (p)
{
    setStage (stage);

    node (pFine,    "Fine",      0.0f);
    node (pFormant, "Formant",  45.0f);
    node (pTonal,   "Tonality", 90.0f);
    nodeTrans = node (pTrans, "Transients", 135.0f);
    node (pMix,     "Mix",     180.0f);
    node (pOutput,  "Output",  225.0f);
    node (pWeight,  "Weight",  270.0f);
    node (pPunch,   "Punch",   315.0f);

    lockButton = button ("KEEP FORMANTS: OFF", [this]
    {
        auto* prm = proc.state->getParameter (proc.info (pLock).id);
        if (prm == nullptr) return;
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (proc.getParam (pLock) > 0.5f ? 0.0f : 1.0f);
        prm->endChangeGesture();
    });
    lockButton->setTooltip ("On: a voice keeps its own character while the pitch moves. Off: the character moves with the pitch, like a tape.");
    linkButton = button ("STEREO LINK: ON", [this]
    {
        auto* prm = proc.state->getParameter (proc.info (pLink).id);
        if (prm == nullptr) return;
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (proc.getParam (pLink) > 0.5f ? 0.0f : 1.0f);
        prm->endChangeGesture();
    });
    linkButton->setTooltip ("On: both channels move together and the stereo image survives.");
    modeButton = button ("MODE: SPECTRAL", [this]
    {
        auto* prm = proc.state->getParameter (proc.info (pMode).id);
        if (prm == nullptr) return;
        const int next = ((int) std::lround (proc.getParam (pMode)) + 1) % 4;
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 ((float) next));
        prm->endChangeGesture();
    });
    modeButton->setTooltip ("Spectral: anything. Voice: the harmonics of one voice move as a locked set. PSOLA: one voice cut into grains at each period (33 ms). Chord: moves single notes inside a chord, distorted or not (set them in the settings; 181 ms).");

    sk::rite::dialsOnCard() = true;
    enableLightMode (aetherPalette);   // the Light mode row, first in the settings
    setting (pQuality, "Quality");
    setting (pOutput, "Output");
    setting (pBody, "Body");
    setting (pFTrack, "Formant tracking");
    setting (pLowDetail, "Low detail");
    setting (pNote1, "Chord note 1");
    setting (pMove1, "Move note 1");
    setting (pNote2, "Chord note 2");
    setting (pMove2, "Move note 2");
    setting (pNote3, "Chord note 3");
    setting (pMove3, "Move note 3");
    enableCardFx (sk::fx::calm, sk::fx::embersFx);   // card effects, always Calm with embers (no switch in the drawer; delete this line for the original window)
}

void AetherEditor::tick()
{
    const int lk = proc.getParam (pLock) > 0.5f ? 1 : 0, ln = proc.getParam (pLink) > 0.5f ? 1 : 0;
    if (lk != lastLock && lockButton != nullptr)
    {
        lastLock = lk;
        lockButton->setButtonText (lk ? "KEEP FORMANTS: ON" : "KEEP FORMANTS: OFF");
        lockButton->repaint();
    }
    if (ln != lastLink && linkButton != nullptr)
    {
        lastLink = ln;
        linkButton->setButtonText (ln ? "STEREO LINK: ON" : "STEREO LINK: OFF");
        linkButton->repaint();
    }
    const int md = juce::jlimit (0, 3, (int) std::lround (proc.getParam (pMode)));
    if (md != lastMode && modeButton != nullptr)
    {
        lastMode = md;
        modeButton->setButtonText ("MODE: " + juce::String (kModeNames[md]).toUpperCase());
        modeButton->repaint();
    }
    if (stage.haveView && nodeTrans != nullptr)
    {
        nodeTrans->lit = juce::jlimit (0.0f, 1.0f, stage.view.transient);
        nodeTrans->repaint();
    }
}

void AetherEditor::status (juce::String& s)
{
    const auto& v = stage.view;
    const int md = juce::jlimit (0, 3, v.mode);
    s = juce::String (kModeNames[md]) + (md >= 2 ? juce::String() : "   .   " + juce::String (kQualityNames[juce::jlimit (0, 2, v.quality)]))
        + "   .   latency " + juce::String ((double) v.latencyMs10 * 0.1, 1) + " ms";
    if (md == 3) s += "   .   set the chord in the settings";
    else if (md > 0) s += v.voiceHz > 0.0f ? "   .   voice " + juce::String (juce::roundToInt (v.voiceHz)) + " Hz" : juce::String ("   .   no voice heard");
    else s += "   .   drag the dial to set the pitch";
}
