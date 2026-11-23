#include "SlumberEditor.h"
#include "SkCard.h"
#include <algorithm>
#include <cmath>

using namespace slm;

// Slumber 0.5: the wide Hand (frame 3) on its black-and-red card: a plate (the sleeper under 16 eyes, the echo Model
// and Spread, the Filter, FREEZE / LOOP REC / CLEAR LOOP) over four cards: DRONE AND LOOP, FILTER, ECHO, FOG.
// Every control of the old two-page gear is on the window now except three rarely used choices (Wobble Shape, Loop Source,
// Loop Position), which are in the gear. Syntax-checked only (no JUCE here); not seen in a build yet.

namespace
{
    const juce::Colour kRed (0xffc4241c);

    void slumberPalette()
    {
        skc::skin = 1;   // 0.11: the rune slider, the lantern and the iron button (and the rune ring knob), in this plugin's red
        skc::grimoireAccent() = { juce::Colour (0xffdc2b21), juce::Colour (0xfff0d8d2), juce::Colour (0xffa0716a), juce::Colour (0xff140a0a) };
    }

    juce::Font captionFont() { return (grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.1f); }

    using PV = std::function<float (int)>;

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

    class GearButton : public juce::Button
    {
    public:
        GearButton() : juce::Button ("extras") {}
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const auto b = getLocalBounds().toFloat().reduced (3.0f);
            const auto c = b.getCentre();
            const float r = b.getWidth() * 0.5f;
            g.setColour (down || over ? skc::text : skc::brass);
            for (int i = 0; i < 8; ++i)
            {
                const float a = (float) i / 8.0f * juce::MathConstants<float>::twoPi;
                g.drawLine (c.x + std::cos (a) * r * 0.7f, c.y + std::sin (a) * r * 0.7f, c.x + std::cos (a) * r, c.y + std::sin (a) * r, 2.2f);
            }
            g.drawEllipse (c.x - r * 0.68f, c.y - r * 0.68f, r * 1.36f, r * 1.36f, 1.4f);
            g.drawEllipse (c.x - r * 0.26f, c.y - r * 0.26f, r * 0.52f, r * 0.52f, 1.2f);
        }
    };

    // the three rarely used choices
    class ExtrasPanel : public juce::Component
    {
    public:
        explicit ExtrasPanel (SlumberProcessor& p)
            : wobble (p, pWobble, 2), loopSrc (p, pLoopSrc, 2), loopPost (p, pLoopPost, 2)
        {
            for (juce::Component* c : { (juce::Component*) &wobble, (juce::Component*) &loopSrc, (juce::Component*) &loopPost }) addAndMakeVisible (c);
            setSize (360, 10 + 3 * 66 + 10);
        }
        void resized() override
        {
            int y = 26;
            for (juce::Component* c : { (juce::Component*) &wobble, (juce::Component*) &loopSrc, (juce::Component*) &loopPost })
            {
                c->setBounds (10, y, getWidth() - 20, 40);
                y += 66;
            }
        }
        void paint (juce::Graphics& g) override
        {
            g.fillAll (skc::bg);
            g.setColour (skc::brass);
            g.setFont (captionFont());
            const char* names[3] = { "WOBBLE SHAPE", "THE LOOP RECORDS", "THE LOOP PLAYS" };
            for (int i = 0; i < 3; ++i) g.drawText (names[i], 10, 8 + i * 66, getWidth() - 20, 16, juce::Justification::centredLeft, false);
        }

    private:
        sk::ui::ChoiceGrid wobble, loopSrc, loopPost;
    };

    // Whorl, the second stage: everything of it that is not on its card (the other dials, the sources and the whole modulation matrix), in a scrolling list
    class WhorlPanel : public juce::Component
    {
    public:
        explicit WhorlPanel (SlumberProcessor& p)
        {
            addAndMakeVisible (vp);
            vp.setViewedComponent (&inner, false);
            vp.setScrollBarsShown (true, false);
            int y = 6;
            for (int i = 0; i < whl::kNumParams; ++i)
            {
                if (i == whl::pMix || i == whl::pDelay || i == whl::pReverb || i == whl::pPitch || i == whl::pMod || i == whl::pTexture || i == whl::pFreeze) continue;
                juce::String label (p.info (pW0 + i).name);
                if (label.startsWith ("Whorl ")) label = label.substring (6);
                rows.push_back (std::make_unique<sk::ui::Row> (p, pW0 + i, label));
                inner.addAndMakeVisible (*rows.back());
                rows.back()->setBounds (8, y, 424, 26);
                y += 28;
            }
            inner.setSize (440, y + 6);
            setSize (460, 560);
        }
        void resized() override { vp.setBounds (getLocalBounds().withTrimmedTop (26)); }
        void paint (juce::Graphics& g) override
        {
            g.fillAll (skc::bg);
            g.setColour (skc::brass);
            g.setFont (captionFont());
            g.drawText ("WHORL: THE REST (SOURCES AND THE MODULATION MATRIX)", 10, 6, getWidth() - 20, 16, juce::Justification::centredLeft, false);
        }
    private:
        juce::Viewport vp;
        juce::Component inner;
        std::vector<std::unique_ptr<sk::ui::Row>> rows;
    };

    //==========================================================================
    // small pictures for the cards
    void artDrone (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const Dsp::View* v)
    {
        const float amt = juce::jlimit (0.0f, 1.0f, pv (pDrone) * 0.01f);
        const float mid = r.getCentreY();
        juce::Path w;
        for (int i = 0; i <= 60; ++i)
        {
            const float x = r.getX() + 8.0f + (float) i / 60.0f * (r.getWidth() - 16.0f);
            const float y = mid + std::sin ((float) i * 0.5f) * (4.0f + 18.0f * amt) * std::sin ((float) i / 60.0f * 3.14159f);
            if (i == 0) w.startNewSubPath (x, y); else w.lineTo (x, y);
        }
        g.setColour (skc::brass.withAlpha (0.5f + 0.4f * amt));
        g.strokePath (w, juce::PathStrokeType (1.6f));
        if (v != nullptr && v->hasLoop)
        {
            const float x = r.getX() + 8.0f + juce::jlimit (0.0f, 1.0f, v->loopPos) * (r.getWidth() - 16.0f);
            g.setColour (skc::text);
            g.drawLine (x, r.getY() + 6.0f, x, r.getBottom() - 6.0f, 1.4f);
        }
    }

    void artFilter (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const Dsp::View* v)
    {
        const float tone = juce::jlimit (0.0f, 1.0f, pv (pTone) * 0.01f);
        const float x0 = r.getX() + 8.0f, w = r.getWidth() - 16.0f, base = r.getBottom() - 8.0f;
        const float reso = juce::jlimit (0.0f, 1.0f, pv (pReso) * 0.01f);
        juce::Path p;
        p.startNewSubPath (x0, base - 24.0f);
        const float cx = x0 + (v != nullptr && v->cutoffHz > 0.0f ? juce::jlimit (0.05f, 0.95f, std::log (v->cutoffHz / 30.0f) / std::log (600.0f)) : tone) * w;
        p.lineTo (cx - 14.0f, base - 24.0f);
        p.quadraticTo (cx, base - 24.0f - 22.0f * reso, cx + 14.0f, base - 6.0f);
        p.lineTo (x0 + w, base - 4.0f);
        g.setColour (skc::brass);
        g.strokePath (p, juce::PathStrokeType (1.8f));
    }

    void artEcho (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const Dsp::View* v)
    {
        const float fb = juce::jlimit (0.0f, 1.0f, pv (pEcho) * 0.01f);
        const float lvl = v != nullptr ? juce::jlimit (0.0f, 1.0f, v->echoLevel * 2.0f) : 0.0f;
        float h = 34.0f;
        for (int i = 0; i < 6; ++i)
        {
            const float x = r.getX() + 14.0f + (float) i * (r.getWidth() - 40.0f) / 5.0f;
            g.setColour (skc::brass.withAlpha (0.25f + 0.65f * (1.0f - (float) i / 6.0f) * (0.4f + 0.6f * lvl)));
            g.fillRect (x, r.getBottom() - 10.0f - h, 6.0f, h);
            h *= 0.55f + 0.4f * fb;
        }
    }

    // Whorl's card: a spiral that opens with its Mix and quickens with Motion
    void artWhorl (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const Dsp::View*)
    {
        const float mix = juce::jlimit (0.0f, 1.0f, pv (pW0 + whl::pMix) * 0.01f);
        const auto c = r.getCentre();
        juce::Path p;
        for (int i = 0; i <= 80; ++i)
        {
            const float u = (float) i / 80.0f, a = u * 9.0f, rad = 3.0f + u * (8.0f + 22.0f * mix);
            const juce::Point<float> q (c.x + std::cos (a) * rad * 1.4f, c.y + std::sin (a) * rad);
            if (i == 0) p.startNewSubPath (q); else p.lineTo (q);
        }
        g.setColour (skc::brass.withAlpha (0.35f + 0.6f * mix)); g.strokePath (p, juce::PathStrokeType (1.6f));
    }

    void artFog (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const Dsp::View* v)
    {
        const float fog = juce::jlimit (0.0f, 1.0f, pv (pFog) * 0.01f), lvl = v != nullptr ? juce::jlimit (0.0f, 1.0f, v->fogLevel * 2.0f) : 0.0f;
        for (int i = 0; i < 4; ++i)
        {
            const auto c = r.getCentre().translated ((float) (i - 2) * 22.0f, (float) ((i % 2) * 10 - 5));
            juce::ColourGradient grad (skc::brass.withAlpha ((0.05f + 0.35f * fog) * (0.5f + 0.5f * lvl)), c.x, c.y, skc::brass.withAlpha (0.0f), c.x + 40.0f, c.y, true);
            g.setGradientFill (grad);
            g.fillEllipse (c.x - 40.0f, c.y - 28.0f, 80.0f, 56.0f);
        }
    }
}

juce::AudioProcessorEditor* SlumberTraits::createEditor (sk::SkProcessorBase& p)
{
    slumberPalette();
    return sk::ui::makeEditor<SlumberEditor> (static_cast<SlumberProcessor&> (p));
}

//==============================================================================
SlumberMap::SlumberMap (SlumberProcessor& p) : MapBase (p), typed (p) {}

void SlumberMap::build()
{
    built = true;
    card = sk::card::makeCard (860, 212, juce::Colour (0xff070404), kRed, 7331u);
    body = sk::card::stipple ((int) art::W, (int) art::H, art::makeDots(), juce::Colour (0xff4d0d0c), juce::Colour (0xffe8362c));
    eyes = art::makeEyes (kEyes);
    open.fill (0.0f); blink.fill (0.0f);
}

void SlumberMap::mouseDoubleClick (const juce::MouseEvent&)
{
    proc.setParamFromUi (pFreeze, param (pFreeze) < 0.5f ? 1.0f : 0.0f);
}

void SlumberMap::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    proc.setParamFromUi (pMix, juce::jlimit (0.0f, 100.0f, param (pMix) + w.deltaY * 20.0f));
}

void SlumberMap::tick()
{
    if (! built) build();
    const float dt = 1.0f / 30.0f;
    time += dt;
    waveT += dt * (1.0f - 0.9f * freezeSm);   // (frozen: the wave on the plate stops)
    if (typed.copyView (view)) haveView = true;

    // how big the bed is: the dials that make it, and what is coming out
    const float dials = 0.30f * param (pDrone) * 0.01f + 0.25f * param (pLoop) * 0.01f + 0.25f * param (pEcho) * 0.01f + 0.30f * param (pFog) * 0.01f;
    const float lvl = haveView ? juce::jlimit (0.0f, 1.0f, view.outLevel * 1.4f) : 0.0f;
    const float bed = juce::jlimit (0.0f, 1.0f, 0.25f * dials * (1.0f + param (pMix) * 0.01f) * 2.0f + 0.5f * lvl);
    bedSm += (bed - bedSm) * 0.05f;
    levelSm += (lvl - levelSm) * 0.25f;
    freezeSm += ((haveView ? view.freeze : (param (pFreeze) > 0.5f ? 1.0f : 0.0f)) - freezeSm) * 0.1f;

    const float want = juce::jlimit (0.0f, (float) kEyes, bedSm * (float) kEyes * 1.1f + freezeSm * (float) kEyes);
    for (int i = 0; i < kEyes; ++i)
    {
        const float target = juce::jlimit (0.0f, 1.0f, want - (float) i);
        open[(size_t) i] += (target - open[(size_t) i]) * (target > open[(size_t) i] ? 0.06f : 0.03f);
        blink[(size_t) i] = std::max (0.0f, blink[(size_t) i] - dt * 4.0f);
    }
    nextBlink -= dt;
    if (nextBlink <= 0.0f)
    {
        blinkEye = (blinkEye * 7 + 5) % kEyes;
        blink[(size_t) blinkEye] = 1.0f;
        nextBlink = 2.5f + 3.0f * (float) std::fmod (time * 1.618, 1.0);
    }
    repaint();
}

void SlumberMap::paint (juce::Graphics& g)
{
    if (! built) build();
    beginClip (g);
    g.drawImageTransformed (card, juce::AffineTransform::scale (0.5f));

    constexpr float artX = 345.0f, artY = 4.0f;   // the sleeper on the plate (170 x 170 units), between the lists
    const juce::Point<float> mid (artX + 85.0f, artY + 100.0f);

    // a red breath behind the sleeper: it rises with the bed
    {
        const float a = 0.05f + 0.20f * bedSm + 0.10f * freezeSm;
        juce::ColourGradient grad (juce::Colour (0xffff4b3b).withAlpha (a), mid.x, mid.y, juce::Colour (0xffff4b3b).withAlpha (0.0f), mid.x + 150.0f, mid.y, true);
        g.setGradientFill (grad);
        g.fillEllipse (mid.x - 150.0f, mid.y - 150.0f, 300.0f, 300.0f);
    }

    // a slow wave along the foot of the plate, between the lists: it drifts with the bed and stops when frozen
    {
        const float amp = 3.0f + 9.0f * bedSm, y0 = 196.0f;
        juce::Path w;
        for (float x = 170.0f; x <= 690.0f; x += 4.0f)
        {
            const float env = std::exp (-std::pow ((x - 430.0f) / 190.0f, 2.0f));
            const float y = y0 + amp * env * std::sin (x * 0.045f + waveT * 2.2f);
            if (x == 170.0f) w.startNewSubPath (x, y); else w.lineTo (x, y);
        }
        g.setColour (juce::Colour (0xffdc2b21).withAlpha (0.22f)); g.strokePath (w, juce::PathStrokeType (4.0f));
        g.setColour (juce::Colour (0xfff0d8d2).withAlpha (0.55f)); g.strokePath (w, juce::PathStrokeType (1.2f));
    }

    // the sleeper breathes
    const float breath = 1.0f + 0.012f * std::sin (time * 0.7f);
    const auto xf = juce::AffineTransform::scale (breath, breath, 85.0f, 140.0f).translated (artX, artY);
    g.drawImageTransformed (body, juce::AffineTransform::scale (0.5f).followedBy (xf));

    // the eyes
    for (int i = 0; i < (int) eyes.size(); ++i)
    {
        const auto& e = eyes[(size_t) i];
        const auto c = juce::Point<float> (e.x, e.y).transformedBy (xf);
        const float o = open[(size_t) i] * (1.0f - 0.9f * blink[(size_t) i]);
        const float rr = e.r * breath;
        if (o < 0.08f)
        {
            juce::Path lid;
            lid.startNewSubPath (c.x - rr, c.y);
            lid.quadraticTo (c.x, c.y + rr * 0.5f, c.x + rr, c.y);
            g.setColour (juce::Colour (0xff8f1b16).withAlpha (0.9f));
            g.strokePath (lid, juce::PathStrokeType (1.1f));
            continue;
        }
        const float h = rr * (0.25f + 0.75f * o);
        const juce::Colour red = juce::Colour (0xffc9231c).interpolatedWith (juce::Colour (0xffff5646), 0.35f * freezeSm);
        if (o > 0.3f)
        {
            juce::ColourGradient grad (juce::Colour (0xffff4b3b).withAlpha (0.10f * o + 0.18f * freezeSm), c.x, c.y, juce::Colour (0xffff4b3b).withAlpha (0.0f), c.x + rr * 2.2f, c.y, true);
            g.setGradientFill (grad);
            g.fillEllipse (c.x - rr * 2.2f, c.y - rr * 2.2f, rr * 4.4f, rr * 4.4f);
        }
        juce::Path eye;
        eye.addRoundedRectangle (c.x - rr, c.y - h, rr * 2.0f, h * 2.0f, rr * 0.8f);
        g.setColour (red);
        g.fillPath (eye);
        g.setColour (juce::Colour (0xff1a0504));
        g.drawEllipse (c.x - rr, c.y - h, rr * 2.0f, h * 2.0f, 0.9f);
        const float pr = std::min (h, rr) * (0.45f + 0.28f * levelSm);
        g.setColour (juce::Colour (0xff060202));
        g.fillEllipse (c.x - pr, c.y - pr, pr * 2.0f, pr * 2.0f);
        g.setColour (juce::Colour (0xffffb3a8).withAlpha (0.8f * o));
        g.fillEllipse (c.x - pr * 0.55f, c.y - pr * 0.75f, pr * 0.45f, pr * 0.45f);
    }
}

//==============================================================================
SlumberEditor::SlumberEditor (SlumberProcessor& p)
    : Editor (p, { "Slum", "ber", "holds the room while you sleep",
                   "SLUMBER", "AMBIENCE BED", { "BED" }, sk::ui::Emblem::eye, 3, "BOOK III", 3, 5 }),
      typed (p), map (p)
{
    setMap (map);
    setTightRows();   // six rows fit a card only at 30 px apart

    // ---- the plate (860 x 212): the echo Model and Spread on the left, the sleeper in the middle, the Filter on the right
    auto list = [this] (int param, juce::Rectangle<int> r)
    {
        auto cg = std::make_unique<sk::ui::ChoiceGrid> (proc, param, 1);
        cg->setListStyle (true);
        plate (std::move (cg), r);
    };
    const int rowH = 24;
    plate (std::make_unique<Caption> ("ECHO MODEL"), { 16, 6, 130, 18 });    list (pModel,  { 12, 24, 140, rowH * 3 });
    plate (std::make_unique<Caption> ("ECHO SPREAD"), { 16, 104, 130, 18 }); list (pSpread, { 12, 122, 140, rowH * 3 });
    plate (std::make_unique<Caption> ("FILTER"),     { 712, 6, 130, 18 });   list (pFilter, { 708, 24, 140, rowH * 5 });
    {
        auto b = std::make_unique<sk::ui::TextButton> ("FREEZE");
        b->setTooltip ("Hold the echo and the fog where they are and let no new sound in. Press again to let go (double-click the card too).");
        b->onClick = [this] { flip (pFreeze); };
        freezeButton = plate (std::move (b), { 708, 150, 140, 26 });
    }
    {
        auto b = std::make_unique<sk::ui::TextButton> ("LOOP REC");
        b->setTooltip ("On: record into the loop (up to 5 s). Off: the recorded sound starts looping.");
        b->onClick = [this] { flip (pLoopRec); };
        recButton = plate (std::move (b), { 708, 180, 86, 26 });
    }
    {
        auto b = std::make_unique<sk::ui::TextButton> ("CLEAR");
        b->setTooltip ("Forget the recorded loop.");
        b->onClick = [this] { typed.sendCommand (Dsp::cmdClearLoop); };
        plate (std::move (b), { 798, 180, 50, 26 });
    }
    {
        auto gear = std::make_unique<GearButton>();
        gear->setTooltip ("More: Wobble Shape, what the loop records and where it plays, lock randomness.");
        gear->onClick = [this] { openExtras(); };
        gearButton = plate (std::move (gear), { 124, 182, 24, 24 });
    }
    {
        auto gear = std::make_unique<GearButton>();
        gear->setTooltip ("Whorl, the second stage: its details, its modulation sources (two LFOs, a follower, a random) and the whole modulation matrix.");
        gear->onClick = [this] { openWhorl(); };
        whorlButton = plate (std::move (gear), { 96, 182, 24, 24 });
    }

    // ---- the four cards
    const PV pv = [this] (int i) { return typed.getParam (i); };
    auto art = [this, pv] (int which)
    {
        return std::function<void (juce::Graphics&, juce::Rectangle<float>)> ([this, pv, which] (juce::Graphics& g, juce::Rectangle<float> box)
        {
            const Dsp::View* v = map.hasView() ? &map.currentView() : nullptr;
            if (which == 0) artDrone (g, box, pv, v);
            else if (which == 1) artFilter (g, box, pv, v);
            else if (which == 2) artEcho (g, box, pv, v);
            else if (which == 3) artFog (g, box, pv, v);
        else artWhorl (g, box, pv, v);
        });
    };

    wideCard (0, "I DRONE AND LOOP", "what is under the sound", art (0));
    row (0, pDrone, "Drone");
    row (0, pFollow, "Follow");
    row (0, pPitch, "Pitch");
    row (0, pDrift, "Drift");
    row (0, pLoop, "Loop");
    row (0, pSpeed, "Speed");

    wideCard (0, "II FILTER", "shape and ring", art (1));
    row (0, pTone, "Tone");
    row (0, pReso, "Resonance");
    row (0, pResMix, "Resonator");
    row (0, pResDecay, "Ring decay");
    row (0, pDrive, "Drive");

    wideCard (0, "III ECHO", "what comes back", art (2));
    row (0, pEcho, "Echo");
    row (0, pTime, "Time");
    row (0, pWobbleDepth, "Wobble depth");
    row (0, pWobbleRate, "Wobble rate");
    row (0, pNoise, "Noise");

    wideCard (0, "IV FOG", "the room and the level", art (3));
    row (0, pFog, "Fog");
    row (0, pEchoHp, "Echo high-pass");
    row (0, pEchoLp, "Echo low-pass");
    row (0, pMix, "Mix");
    row (0, pOutput, "Output");

    wideCard (0, "V WHORL", "a second stage", art (4));
    row (0, pW0 + whl::pMix, "Mix");
    row (0, pW0 + whl::pDelay, "Delay");
    row (0, pW0 + whl::pReverb, "Reverb");
    row (0, pW0 + whl::pPitch, "Pitch");
    row (0, pW0 + whl::pMod, "Mod");
    row (0, pW0 + whl::pTexture, "Texture");

    finish();
}

void SlumberEditor::openWhorl()
{
    if (whorlButton == nullptr) return;
    juce::CallOutBox::launchAsynchronously (std::make_unique<WhorlPanel> (typed), getLocalArea (whorlButton, whorlButton->getLocalBounds()), this);
}

void SlumberEditor::openExtras()
{
    if (gearButton == nullptr) return;
    juce::CallOutBox::launchAsynchronously (std::make_unique<ExtrasPanel> (typed), getLocalArea (gearButton, gearButton->getLocalBounds()), this);
}

void SlumberEditor::flip (int param)
{
    if (auto* prm = typed.state->getParameter (typed.info (param).id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (typed.getParam (param) < 0.5f ? 1.0f : 0.0f);
        prm->endChangeGesture();
    }
}

void SlumberEditor::tick()
{
    if (freezeButton != nullptr) freezeButton->setToggleState (typed.getParam (pFreeze) > 0.5f, juce::dontSendNotification);
    if (recButton != nullptr) recButton->setToggleState (typed.getParam (pLoopRec) > 0.5f, juce::dontSendNotification);
}

void SlumberEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    labels.add ("STATE");
    if (! map.hasView()) values.add ("Listening");
    else
    {
        const auto& v = map.currentView();
        if (v.recording) values.add ("Recording the loop: " + juce::String (v.recSec, 1) + " s");
        else if (v.freeze > 0.5f) values.add ("Frozen");
        else if (v.hasLoop) values.add ("Loop " + juce::String (v.loopSec, 1) + " s");
        else values.add ("Listening");
    }
    rightLabel = "ECHO";
    rightValue = fmt (pModel);
}
