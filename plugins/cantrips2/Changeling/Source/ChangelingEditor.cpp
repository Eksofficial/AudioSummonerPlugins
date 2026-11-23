#include "ChangelingEditor.h"
#include "SkCard.h"
#include <algorithm>
#include <cmath>
#include <functional>

using namespace chn;

// Changeling 1.11: the Hand (frame 2: the codex with cards). The roll disc is the map on the right, the Amount, Cycle and Drift dials stand under it,
// and three pages of cards stand on the left: ROLL (Mode, Look-ahead, DELTA SOLO, RESET ROLLS), TONE (every range) and HITS (what counts, level, seed).

namespace
{
    constexpr float kPi = juce::MathConstants<float>::pi;

    void changelingPalette()
    {
        skc::grimoireAccent() = { juce::Colour (0xff3fd0b5), juce::Colour (0xffe6f2ea), juce::Colour (0xff86aaa2), juce::Colour (0xff58f0d0) };   // accent, accent hi, second, glow
    }

    juce::Font captionFont() { return (grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.1f); }

    class Caption : public juce::Component
    {
    public:
        explicit Caption (const juce::String& t) : text (t) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override
        {
            g.setColour (skc::brass);
            g.setFont (captionFont());
            g.drawText (text, getLocalBounds(), juce::Justification::centredLeft, false);
        }
    private:
        juce::String text;
    };


    juce::Point<float> onCircle (juce::Point<float> c, float r, float a) { return { c.x + std::sin (a) * r, c.y - std::cos (a) * r }; }
}

juce::AudioProcessorEditor* ChangelingTraits::createEditor (sk::SkProcessorBase& p)
{
    changelingPalette();
    return sk::ui::makeEditor<ChangelingEditor> (static_cast<ChangelingProcessor&> (p));
}

//==============================================================================
ChangelingMap::ChangelingMap (ChangelingProcessor& p) : MapBase (p), typed (p) {}

void ChangelingMap::tick()
{
    constexpr float dt = 1.0f / 30.0f;
    if (typed.copyView (view)) haveView = true;
    levelSm += (view.level - levelSm) * 0.35f;
    hitSm = juce::jmax (hitSm * 0.9f, view.hit);
    amtSm += (param (pAmount) * 0.01f - amtSm) * 0.2f;

    const float range = juce::jmax (1.0f, param (pPitch) * amtSm), lr = juce::jmax (0.5f, param (pLevel) * amtSm);
    auto place = [&] (float cents, float levelDb, float& x, float& y)
    {
        const float a = juce::jlimit (-1.0f, 1.0f, cents / range) * kPi * 0.75f;
        const float r = (74.0f + 46.0f * juce::jlimit (-1.0f, 1.0f, levelDb / lr)) * kS;
        const auto p = onCircle ({ kCx, kCy }, r, a);
        x = p.x; y = p.y;
    };

    if (! seqInit) { lastSeq = view.seq; seqInit = haveView; }
    else if (view.seq != lastSeq)
    {
        const int fresh = (int) juce::jmin<unsigned> (view.seq - lastSeq, (unsigned) view.count);
        for (int i = fresh - 1; i >= 0; --i)
        {
            const auto& h = view.dots[(size_t) i];
            Dot d {};
            place (h.cents, h.levelDb, d.x, d.y);
            d.size = 3.0f + 5.0f * juce::jlimit (0.0f, 1.0f, h.loud);
            d.warm = juce::jlimit (-1.0f, 1.0f, h.toneDb / juce::jmax (0.5f, param (pTone) * amtSm));
            d.age = 0.0f;
            dots.push_back (d);
        }
        lastSeq = view.seq;
        if (dots.size() > 40) dots.erase (dots.begin(), dots.begin() + (long) (dots.size() - 40));
    }
    for (auto& d : dots) d.age += dt;
    dots.erase (std::remove_if (dots.begin(), dots.end(), [] (const Dot& d) { return d.age > 9.0f; }), dots.end());

    float tx, ty;
    place (view.cents, view.levelDb, tx, ty);   // where the sound is being held right now
    trailX += (tx - trailX) * 0.2f; trailY += (ty - trailY) * 0.2f;
}

void ChangelingMap::paint (juce::Graphics& g)
{
    beginClip (g);
    if (! card.isValid()) card = sk::card::makeCard (540, 340, juce::Colour (0xff09100f), juce::Colour (0xff2f8f80), 7331u);
    g.drawImageTransformed (card, juce::AffineTransform::scale (0.5f));

    const juce::Point<float> c (kCx, kCy);
    const auto accent = skc::brass, light = skc::text, dim = skc::dim;

    g.setColour (accent);   // the card's title
    g.setFont (captionFont());
    g.drawText ("THE ROLL DISC", juce::Rectangle<float> (18.0f, 12.0f, 200.0f, 18.0f), juce::Justification::centredLeft, false);

    glow (g, c, 130.0f, accent, 0.08f + 0.22f * levelSm + 0.2f * hitSm);
    g.setGradientFill (juce::ColourGradient (skc::panel.brighter (0.12f).withAlpha (0.95f), c.x, c.y, skc::panel.withAlpha (0.9f), c.x + 126.0f * kS, c.y, true));
    g.fillEllipse (c.x - 126.0f * kS, c.y - 126.0f * kS, 252.0f * kS, 252.0f * kS);
    for (float r : { 28.0f, 74.0f, 120.0f })
    {
        g.setColour (skc::border.brighter (0.25f).withAlpha (r == 74.0f ? 1.0f : 0.75f));
        g.drawEllipse (c.x - r * kS, c.y - r * kS, r * kS * 2.0f, r * kS * 2.0f, 1.0f);
    }
    for (int k = -3; k <= 3; ++k)
    {
        const float a = (float) k * kPi * 0.25f;
        g.setColour (skc::border.brighter (0.25f).withAlpha (k == 0 ? 1.0f : 0.5f));
        g.drawLine (juce::Line<float> (onCircle (c, 28.0f * kS, a), onCircle (c, 126.0f * kS, a)), 1.0f);
    }
    {   // the pitch range at the two ends of the disc, and how to read it
        const int range = juce::roundToInt (juce::jmax (1.0f, param (pPitch) * amtSm));
        g.setColour (dim);
        g.setFont (skc::sans (10.5f, true));
        g.drawText (juce::String::fromUTF8 ("\xe2\x88\x92") + juce::String (range) + " ct", juce::Rectangle<float> (18.0f, c.y + 100.0f * kS, 96.0f, 14.0f), juce::Justification::centredLeft, false);
        g.drawText ("+" + juce::String (range) + " ct", juce::Rectangle<float> (426.0f, c.y + 100.0f * kS, 96.0f, 14.0f), juce::Justification::centredRight, false);
        g.setFont (skc::sans (9.5f).withExtraKerningFactor (0.06f));
        g.drawText ("AROUND: PITCH    OUT: LEVEL    COLOUR: TONE    SIZE: HIT", juce::Rectangle<float> (10.0f, 318.0f, 520.0f, 14.0f), juce::Justification::centred, false);
    }

    for (const auto& d : dots)   // the sigils, one per hit
    {
        const float a = juce::jlimit (0.0f, 1.0f, 1.0f - d.age / 9.0f);
        const auto col = d.warm >= 0.0f ? accent.interpolatedWith (juce::Colour (0xfff2c07a), d.warm) : accent.interpolatedWith (juce::Colour (0xff6a8cff), -d.warm);
        const float grow = 1.0f + 1.4f * juce::jmax (0.0f, 1.0f - d.age * 4.0f);
        glow (g, { d.x, d.y }, d.size * 3.0f * grow, col, 0.35f * a);
        g.setColour (col.withAlpha (0.25f + 0.7f * a));
        g.drawEllipse (d.x - d.size, d.y - d.size, d.size * 2.0f, d.size * 2.0f, 1.3f);
        g.fillEllipse (d.x - 1.6f, d.y - 1.6f, 3.2f, 3.2f);
        g.drawLine (d.x - d.size * 1.5f, d.y, d.x + d.size * 1.5f, d.y, 0.8f);
    }

    if (haveView && (view.mode == mDrift || hitSm > 0.02f || std::abs (view.cents) > 1.0f))   // what is held on the sound right now
    {
        g.setColour (light.withAlpha (0.7f));
        g.fillEllipse (trailX - 2.6f, trailY - 2.6f, 5.2f, 5.2f);
        glow (g, { trailX, trailY }, 10.0f, accent, 0.6f);
    }

    g.setColour (light);   // centre readout
    g.setFont (skc::sans (28.0f, true));
    g.drawText (juce::String (juce::roundToInt (param (pAmount))) + " %", juce::Rectangle<float> (c.x - 50.0f, c.y - 30.0f, 100.0f, 32.0f), juce::Justification::centred, false);
    g.setColour (accent);
    g.setFont (skc::sans (10.0f, true).withExtraKerningFactor (0.18f));
    g.drawText ("AMOUNT", juce::Rectangle<float> (c.x - 50.0f, c.y + 4.0f, 100.0f, 14.0f), juce::Justification::centred, false);

    // a heartbeat that ticks round the disc once every two seconds and jumps at a hit
    const float a = std::fmod ((float) time * 0.5f, 1.0f) * 2.0f * kPi;
    glow (g, onCircle (c, 134.0f * kS, a), 7.0f, accent, 0.3f + 0.5f * hitSm);
    endClip (g);
}

void ChangelingMap::mouseDown (const juce::MouseEvent& e)
{
    if (! onDisc (e.position)) return;
    dragging = true;
    startY = e.position.y;
    dragBegin (pAmount, -1);
    dragV0 = param (pAmount);
}

void ChangelingMap::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging) dragSet (pAmount, dragV0 - (e.position.y - startY) / 1.9f);
}

void ChangelingMap::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (! onDisc (e.position)) return;
    typed.setParamFromUi (pAmount, juce::jlimit (0.0f, 100.0f, param (pAmount) + w.deltaY * 25.0f));
}

void ChangelingMap::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (onDisc (e.position)) resetParams ({ pAmount });
}

//==============================================================================
ChangelingEditor::ChangelingEditor (ChangelingProcessor& p)
    : Editor (p, { "Change", "ling", "every hit, a different roll",
                   "CHANGELING", "REPETITION KILLER", { "ROLL", "TONE", "HITS" }, sk::ui::Emblem::dice, 2, "BOOK III", 3 }),
      typed (p), map (p)
{
    setMap (map);   // the roll disc (540 x 340)

    // ---- page 1, ROLL: Mode and Look-ahead, and the two buttons
    heading (0, "MODE");
    choices (0, pMode, 1)->setListStyle (true);
    heading (0, "LOOK-AHEAD");
    choices (0, pLook, 3);
    heading (0, "THE ROLL");
    deltaButton = button (0, "DELTA SOLO", [this]
    {
        if (auto* prm = typed.state->getParameter (typed.info (pDelta).id))
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (typed.getParam (pDelta) > 0.5f ? 0.0f : 1.0f);
            prm->endChangeGesture();
        }
    });
    deltaButton->setTooltip (proc.paramHelp (pDelta));
    button (0, "RESET ROLLS", [this] { typed.sendCommand (cmdReset); })->setTooltip ("Start the hit count again from Seed + 0, as it does when playback starts.");

    // ---- page 2, TONE: how far a roll may go, and where and when
    heading (1, "PITCH AND TONE");
    row (1, pPitch, "Pitch");
    row (1, pTone, "Tone");
    row (1, pLevel, "Level");
    row (1, pDecay, "Decay");
    heading (1, "SPACE AND TIME");
    row (1, pStereo, "Stereo");
    row (1, pTiming, "Timing");
    row (1, pAttack, "Attack");

    // ---- page 3, HITS: what counts, and the end
    heading (2, "THE HITS");
    row (2, pSens, "Sensitivity");
    row (2, pHold, "Holdoff");
    row (2, pFloor, "Floor");
    row (2, pNoRepeat, "No-repeat");
    heading (2, "THE END");
    row (2, pSeed, "Seed");
    row (2, pMix, "Mix");
    row (2, pOutput, "Output");

    // ---- the dials under the map
    knob (pAmount, "Amount");
    knob (pCycle, "Cycle length");
    knob (pDrift, "Drift speed");

    finish();
}

void ChangelingEditor::tick()
{
    if (deltaButton != nullptr) deltaButton->setToggleState (typed.getParam (pDelta) > 0.5f, juce::dontSendNotification);
}

void ChangelingEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    const auto& v = map.currentView();
    labels.add ("HITS");     values.add (juce::String (v.seq));
    labels.add ("LATENCY");  values.add (juce::String ((double) v.latencyMs10 * 0.1, 1) + " ms");
    rightLabel = "MODE";
    rightValue = fmt (pMode);
}
