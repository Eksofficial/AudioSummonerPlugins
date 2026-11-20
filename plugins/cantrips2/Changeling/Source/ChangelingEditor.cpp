#include "ChangelingEditor.h"
#include "SkCard.h"
#include <algorithm>
#include <cmath>
#include <functional>

using namespace chn;

// Changeling 1.10: the Rite Hand (wide). The wide Hand (frame 3) with the Rite's card as its plate: the roll disc in the middle, the
// Mode and Look-ahead lists on its left, Amount, DELTA SOLO and RESET ROLLS on its right, and four cards under it with every range.
// A test of the combination (a Rite scene on the plate of the wide Hand); syntax-checked only (no JUCE here), not seen in a build yet.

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


    using PV = std::function<float (int)>;

    // card I: four bars, how far each of a roll's pitch, tone, level and decay may go
    void artRanges (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv)
    {
        const float v[4] = { pv (pPitch) / 1200.0f, pv (pTone) / 12.0f, pv (pLevel) / 12.0f, pv (pDecay) / 100.0f };
        const float bw = (r.getWidth() - 20.0f) / 4.0f;
        for (int i = 0; i < 4; ++i)
        {
            const float x = r.getX() + 10.0f + (float) i * bw, h = juce::jlimit (0.04f, 1.0f, v[i]) * (r.getHeight() - 10.0f);
            g.setColour (skc::border); g.drawRect (x + 3.0f, r.getY() + 4.0f, bw - 6.0f, r.getHeight() - 8.0f, 1.0f);
            g.setColour (skc::brass.withAlpha (0.65f)); g.fillRect (x + 4.0f, r.getBottom() - 5.0f - h, bw - 8.0f, h);
        }
    }

    // card II: a stereo spread (two dots round the middle) over a timing smear (ticks)
    void artSpace (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv)
    {
        const float st = juce::jlimit (0.0f, 1.0f, pv (pStereo) * 0.01f), tm = juce::jlimit (0.0f, 1.0f, pv (pTiming) / 12.0f);
        const float cx = r.getCentreX(), y1 = r.getY() + r.getHeight() * 0.32f, y2 = r.getY() + r.getHeight() * 0.78f;
        g.setColour (skc::border); g.drawLine (r.getX() + 10.0f, y1, r.getRight() - 10.0f, y1, 1.0f);
        for (float s : { -1.0f, 1.0f }) { g.setColour (skc::brass); g.fillEllipse (cx + s * st * (r.getWidth() * 0.4f) - 3.5f, y1 - 3.5f, 7.0f, 7.0f); }
        g.setColour (skc::border); g.drawLine (r.getX() + 10.0f, y2, r.getRight() - 10.0f, y2, 1.0f);
        for (int i = 0; i < 5; ++i)
        {
            const float x = cx + ((float) i - 2.0f) * (6.0f + tm * 18.0f);
            g.setColour (skc::brass.withAlpha (0.8f)); g.drawLine (x, y2 - 6.0f, x, y2 + 6.0f, 1.6f);
        }
    }

    // card III: a row of hits with the holdoff gap after each, and a floor line
    void artHits (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv)
    {
        const float gap = 6.0f + juce::jlimit (0.0f, 1.0f, (pv (pHold) - 20.0f) / 480.0f) * 26.0f;
        const float base = r.getBottom() - 6.0f - juce::jlimit (0.0f, 1.0f, (pv (pFloor) + 70.0f) / 50.0f) * (r.getHeight() - 14.0f) * 0.6f;
        g.setColour (skc::border); g.drawLine (r.getX() + 6.0f, base, r.getRight() - 6.0f, base, 1.0f);
        for (float x = r.getX() + 12.0f; x < r.getRight() - 10.0f; x += gap + 6.0f)
        {
            g.setColour (skc::brass.withAlpha (0.8f)); g.fillRect (x, r.getY() + 6.0f, 3.0f, r.getHeight() - 14.0f);
            g.setColour (skc::brass.withAlpha (0.18f)); g.fillRect (x + 3.0f, r.getY() + 6.0f, gap, r.getHeight() - 14.0f);
        }
    }

    // card IV: the cycle, as many dots in a ring as its length
    void artLoop (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv)
    {
        const int n = juce::jlimit (2, 16, juce::roundToInt (pv (pCycle)));
        const auto c = r.getCentre(); const float rad = juce::jmin (r.getWidth(), r.getHeight()) * 0.38f;
        g.setColour (skc::border); g.drawEllipse (c.x - rad, c.y - rad, rad * 2.0f, rad * 2.0f, 1.0f);
        for (int i = 0; i < n; ++i)
        {
            const float a = (float) i / (float) n * 2.0f * kPi;
            g.setColour (skc::brass.withAlpha (i == 0 ? 1.0f : 0.6f));
            g.fillEllipse (c.x + std::sin (a) * rad - 3.0f, c.y - std::cos (a) * rad - 3.0f, 6.0f, 6.0f);
        }
    }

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
            d.size = (3.0f + 5.0f * juce::jlimit (0.0f, 1.0f, h.loud)) * 0.85f;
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
    if (! card.isValid()) card = sk::card::makeCard (860, 212, juce::Colour (0xff09100f), juce::Colour (0xff2f8f80), 7331u);
    g.drawImageTransformed (card, juce::AffineTransform::scale (0.5f));

    const juce::Point<float> c (kCx, kCy);
    const auto accent = skc::brass, light = skc::text, dim = skc::dim;

    glow (g, c, 120.0f, accent, 0.05f + 0.22f * levelSm + 0.2f * hitSm);
    g.setColour (skc::panel.withAlpha (0.8f));
    g.fillEllipse (c.x - 126.0f * kS, c.y - 126.0f * kS, 252.0f * kS, 252.0f * kS);
    for (float r : { 28.0f, 74.0f, 120.0f })
    {
        g.setColour (skc::border.withAlpha (r == 74.0f ? 0.9f : 0.55f));
        g.drawEllipse (c.x - r * kS, c.y - r * kS, r * kS * 2.0f, r * kS * 2.0f, 1.0f);
    }
    for (int k = -3; k <= 3; ++k)
    {
        const float a = (float) k * kPi * 0.25f;
        g.setColour (skc::border.withAlpha (k == 0 ? 0.9f : 0.4f));
        g.drawLine (juce::Line<float> (onCircle (c, 28.0f * kS, a), onCircle (c, 126.0f * kS, a)), 1.0f);
    }
    g.setColour (dim.withAlpha (0.8f));
    g.setFont (captionFont().withHeight (10.0f));
    g.drawText ("LOWER", juce::Rectangle<float> (c.x - 66.0f, c.y + 82.0f, 54.0f, 12.0f), juce::Justification::centredLeft, false);
    g.drawText ("HIGHER", juce::Rectangle<float> (c.x + 12.0f, c.y + 82.0f, 54.0f, 12.0f), juce::Justification::centredRight, false);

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
    g.setFont (captionFont().withHeight (18.0f));
    g.drawText (juce::String (juce::roundToInt (param (pAmount))) + " %", juce::Rectangle<float> (c.x - 40.0f, c.y - 20.0f, 80.0f, 20.0f), juce::Justification::centred, false);
    g.setColour (accent);
    g.setFont (captionFont().withHeight (9.5f));
    g.drawText ("AMOUNT", juce::Rectangle<float> (c.x - 40.0f, c.y + 1.0f, 80.0f, 12.0f), juce::Justification::centred, false);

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
                   "CHANGELING", "REPETITION KILLER", { "ROLL" }, sk::ui::Emblem::dice, 3, "BOOK III", 3, 4 }),
      typed (p), map (p)
{
    setMap (map);
    setTightRows();

    // ---- the plate (860 x 212): Mode and Look-ahead on the left, the disc in the middle, Amount and the two buttons on the right
    plate (std::make_unique<Caption> ("MODE"), { 16, 8, 120, 18 });
    {
        auto cg = std::make_unique<sk::ui::ChoiceGrid> (proc, pMode, 1);
        cg->setListStyle (true);
        plate (std::move (cg), { 12, 28, 130, 24 * 3 });
    }
    plate (std::make_unique<Caption> ("LOOK-AHEAD"), { 16, 112, 130, 18 });
    plate (std::make_unique<sk::ui::ChoiceGrid> (proc, pLook, 3), { 12, 132, 200, 50 });

    plate (std::make_unique<sk::ui::Knob> (proc, pAmount, "Amount"), { 660, 10, 100, 96 });
    {
        auto b = std::make_unique<sk::ui::TextButton> ("DELTA SOLO");
        b->setTooltip (proc.paramHelp (pDelta));
        b->onClick = [this]
        {
            if (auto* prm = typed.state->getParameter (typed.info (pDelta).id))
            {
                prm->beginChangeGesture();
                prm->setValueNotifyingHost (typed.getParam (pDelta) > 0.5f ? 0.0f : 1.0f);
                prm->endChangeGesture();
            }
        };
        deltaButton = plate (std::move (b), { 740, 120, 110, 28 });
    }
    {
        auto b = std::make_unique<sk::ui::TextButton> ("RESET ROLLS");
        b->setTooltip ("Start the hit count again from Seed + 0, as it does when playback starts.");
        b->onClick = [this] { typed.sendCommand (cmdReset); };
        plate (std::move (b), { 740, 154, 110, 28 });
    }

    // ---- the four cards: how far a roll may go, and the rest
    const PV pv = [this] (int i) { return typed.getParam (i); };
    auto art = [pv] (void (*fn) (juce::Graphics&, juce::Rectangle<float>, const PV&))
    {
        return std::function<void (juce::Graphics&, juce::Rectangle<float>)> ([pv, fn] (juce::Graphics& g, juce::Rectangle<float> box) { fn (g, box, pv); });
    };
    wideCard (0, "I PITCH AND TONE", "how far a roll may go", art (artRanges));
    row (0, pPitch, "Pitch");
    row (0, pTone, "Tone");
    row (0, pLevel, "Level");
    row (0, pDecay, "Decay");

    wideCard (0, "II SPACE AND TIME", "where and when", art (artSpace));
    row (0, pStereo, "Stereo");
    row (0, pTiming, "Timing");
    row (0, pAttack, "Attack");

    wideCard (0, "III THE HITS", "what counts, and how often", art (artHits));
    row (0, pSens, "Sensitivity");
    row (0, pHold, "Holdoff");
    row (0, pFloor, "Floor");
    row (0, pNoRepeat, "No-repeat");

    wideCard (0, "IV THE LOOP", "cycle, drift and the end", art (artLoop));
    row (0, pCycle, "Cycle length");
    row (0, pDrift, "Drift speed");
    row (0, pSeed, "Seed");
    row (0, pMix, "Mix");
    row (0, pOutput, "Output");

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
