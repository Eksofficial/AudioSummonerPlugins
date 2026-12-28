#include "ReaverEditor.h"
#include "SpellEditor.h"
#include <algorithm>
#include <cmath>

using namespace rvr;

// Swing's window, and the one that shows Swing's or Spell's (SpellEditor.cpp).

namespace
{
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
            g.drawFittedText (text, getLocalBounds(), juce::Justification::centredLeft, 1, 0.7f);
        }
    private:
        juce::String text;
    };

    //==========================================================================
    // card I, TIMING: one swing's length, and the rest after it
    void artTiming (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const Dsp::View* v)
    {
        const float swing = juce::jlimit (0.05f, 1.0f, pv (pTime) / 4000.0f), rest = juce::jlimit (0.0f, 1.0f, pv (pRest) / 3000.0f);
        const float x0 = r.getX() + 10.0f, w = r.getWidth() - 20.0f, y = r.getCentreY();
        const float total = swing + rest * 0.8f + 0.05f, sw = w * swing / total;
        g.setColour (skc::brass.withAlpha (0.5f + (v != nullptr && v->active != 0 ? 0.4f : 0.0f)));
        g.fillRoundedRectangle (x0, y - 8.0f, sw, 16.0f, 3.0f);
        g.setColour (skc::border);
        g.drawLine (x0 + sw, y, x0 + w, y, 1.5f);
    }

    // card II, THE SOUND: a speed curve (kinetic) with the weight below and the edge above
    void artSound (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const Dsp::View* v)
    {
        const float kin = juce::jlimit (0.0f, 1.0f, pv (pKinetic) * 0.01f);
        const float x0 = r.getX() + 8.0f, w = r.getWidth() - 16.0f, base = r.getBottom() - 8.0f, hgt = r.getHeight() - 20.0f;
        juce::Path p;
        for (int i = 0; i <= 40; ++i)
        {
            const float t = (float) i / 40.0f, bell = std::sin (t * 3.14159f);
            const float y = base - hgt * ((1.0f - kin) * 0.5f + kin * bell * bell);
            if (i == 0) p.startNewSubPath (x0 + t * w, y); else p.lineTo (x0 + t * w, y);
        }
        g.setColour (skc::brass);
        g.strokePath (p, juce::PathStrokeType (1.8f));
        if (v != nullptr && v->active != 0)
        {
            g.setColour (skc::text);
            const float s = juce::jlimit (0.0f, 1.0f, v->speed);
            g.fillEllipse (x0 + w * 0.5f - 3.0f, base - hgt * (0.1f + 0.8f * s) - 3.0f, 6.0f, 6.0f);
        }
    }

    // card III, THE HIT: the sound swelling in (suction), the gap, then the hit
    void artHit (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const Dsp::View*)
    {
        const float suck = juce::jlimit (0.0f, 1.0f, pv (pSuck) / 1500.0f), gap = juce::jlimit (0.0f, 1.0f, pv (pGap) / 60.0f), depth = pv (pDepth) * 0.01f;
        const float x0 = r.getX() + 10.0f, w = r.getWidth() - 20.0f, base = r.getBottom() - 8.0f, hgt = r.getHeight() - 20.0f;
        juce::Path p;
        const float gx = x0 + w * 0.78f, gw = w * (0.03f + 0.12f * gap);
        p.startNewSubPath (x0, base);
        p.lineTo (x0 + w * (0.78f - 0.5f * suck), base - hgt * 0.2f);
        p.lineTo (gx, base - hgt * (0.2f + 0.5f * suck));
        p.lineTo (gx, base - hgt * 0.2f * (1.0f - depth * gap));
        p.lineTo (gx + gw, base - hgt * 0.2f * (1.0f - depth * gap));
        p.lineTo (gx + gw, base - hgt);
        p.lineTo (x0 + w, base);
        g.setColour (skc::brass);
        g.strokePath (p, juce::PathStrokeType (1.8f));
    }

    // card IV, MOMENTUM: five swings that get quicker and heavier (bars rise and narrow), lit up to the combo you are on,
    // and a tiredness bar underneath
    void artMomentum (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const Dsp::View* v)
    {
        const float mom = pv (pMomentum) * 0.01f, fat = pv (pFatigue) * 0.01f;
        const int combo = v != nullptr ? juce::jmin (5, v->combo) : 0;
        const float x0 = r.getX() + 10.0f, w = r.getWidth() - 20.0f, base = r.getBottom() - 18.0f, hgt = r.getHeight() - 32.0f;
        float x = x0;
        for (int i = 0; i < 5; ++i)
        {
            const float bw = w * (0.24f - 0.05f * mom * (float) i / 4.0f) * 0.78f, bh = hgt * (0.35f + 0.65f * mom * (float) i / 4.0f);
            const bool lit = v != nullptr && v->active != 0 && i <= combo;
            g.setColour (lit ? skc::brass : skc::brass.withAlpha (0.45f));
            g.fillRoundedRectangle (x, base - bh, bw, bh, 2.0f);
            x += bw + w * 0.04f;
        }
        const float tire = v != nullptr ? v->tire : 0.0f;
        g.setColour (skc::brass.withAlpha (0.35f));
        g.drawRect (x0, base + 6.0f, w, 6.0f, 1.0f);
        g.setColour (skc::brass.withAlpha (fat > 0.0f ? 0.9f : 0.3f));
        g.fillRect (x0, base + 6.0f, w * juce::jlimit (0.0f, 1.0f, tire), 6.0f);
    }

    //==========================================================================
    // how a swing starts now, and what the track does between swings
    class TrackNote : public juce::Component, private juce::Timer
    {
    public:
        explicit TrackNote (ReaverProcessor& p) : proc (p) { setInterceptsMouseClicks (false, false); timerCallback(); startTimerHz (10); }
        void paint (juce::Graphics& g) override { rvl::drawFieldNote (g, getLocalBounds().toFloat(), a, b); }
    private:
        void timerCallback() override
        {
            const int trig = juce::roundToInt (proc.getParam (pTrigger)), mix = juce::roundToInt (proc.getParam (pMix));
            const juce::String na = trig == tLoop ? "Live: your track is swung over and over as it plays."
                                  : (trig == tFire ? "Live: a hit on your track starts a swing." : "Live: press SWING NOW to swing your track.");
            const juce::String nb = mix >= 100 ? juce::String ("Between swings the track is silent (Mix 100 %).")
                                  : "Between swings you hear " + juce::String (100 - mix) + " % of your track (Mix " + juce::String (mix) + " %).";
            if (na != a || nb != b) { a = na; b = nb; repaint(); }
        }
        ReaverProcessor& proc;
        juce::String a, b;
    };

    // the gear: headphones, LFE send, lock randomness
    class ExtrasPanel : public rvl::PanelBase
    {
    public:
        explicit ExtrasPanel (ReaverProcessor& p) : PanelBase (p)
        {
            int y = 10;
            stack ({ &phones, &lfe, &lock }, y);
            setSize (320, y + 6);
            timerCallback();
            startTimerHz (5);
        }
    };
}

juce::AudioProcessorEditor* ReaverTraits::createEditor (sk::SkProcessorBase& p)
{
    skc::useSoftSkin();   // the soft skin (SkUI.h)
    return sk::ui::makeEditor<ReaverEditor> (static_cast<ReaverProcessor&> (p));
}

//==============================================================================
ReaverEditor::ReaverEditor (ReaverProcessor& p) : typed (p)
{
    build();
    startTimerHz (20);
}

void ReaverEditor::build()
{
    typed.followSide();
    shown = typed.side();
    const bool focus = inner != nullptr && inner->hasKeyboardFocus (true);
    inner.reset();                                       // (the old one first: both would write the undo history)
    if (shown == rvm::mSpell)
    {
        rvl::wear ({ rvm::mSpell, juce::roundToInt (typed.getParam (rvm::sp::pElement)) });
        inner = std::make_unique<SpellEditor> (typed);
    }
    else
    {
        rvl::wear ({ rvm::mSwing, 0 });
        inner = std::make_unique<SwingEditor> (typed);
    }
    addAndMakeVisible (*inner);
    resized();
    if (focus) inner->grabKeyboardFocus();
}

void ReaverEditor::timerCallback()
{
    typed.followSide();
    if (typed.side() == shown || juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown()) return;   // (not under a drag)
    build();
}

//==============================================================================
SwingMap::SwingMap (ReaverProcessor& p) : MapBase (p), typed (p) {}

void SwingMap::tick()
{
    if (rvm::Dsp::View all; typed.copyView (all) && all.mode == rvm::mSwing) { view = all.swing; haveView = true; }
    levelSm += (view.level - levelSm) * 0.3f;
    hitSm = juce::jmax (hitSm * 0.9f, view.hit);
    if (view.seq != lastSeq) { lastSeq = view.seq; trailN = 0; }
    if (view.active != 0 && trailN < (int) trail.size())
        trail[(size_t) trailN++] = toPx (view.x, view.y);
    else if (trailN > 0 && (view.active == 0 || trailN >= (int) trail.size()))
    {
        for (int i = 1; i < trailN; ++i) trail[(size_t) (i - 1)] = trail[(size_t) i];
        --trailN;
        if (view.active != 0 && trailN < (int) trail.size()) trail[(size_t) trailN++] = toPx (view.x, view.y);
    }
    repaint();
}

void SwingMap::paint (juce::Graphics& g)
{
    rvl::wear ({ rvm::mSwing, 0 });
    beginClip (g);
    const juce::Point<float> c (kCx, kCy);
    const auto accent = skc::brass, light = skc::text, dim = skc::dim;

    {
        juce::ColourGradient grad (accent.withAlpha (0.04f + 0.2f * levelSm + 0.15f * hitSm), c.x, c.y, accent.withAlpha (0.0f), c.x + 130.0f, c.y, true);
        g.setGradientFill (grad);
        g.fillEllipse (c.x - 130.0f, c.y - 130.0f, 260.0f, 260.0f);
    }
    g.setColour (skc::panel.withAlpha (0.8f));
    g.fillEllipse (c.x - 4.0f * kMetre - 6.0f, c.y - 4.0f * kMetre - 6.0f, 8.0f * kMetre + 12.0f, 8.0f * kMetre + 12.0f);
    for (float m : { 1.0f, 2.0f, 3.0f, 4.0f })
    {
        g.setColour (skc::border.withAlpha (m == 4.0f ? 0.9f : 0.5f));
        g.drawEllipse (c.x - m * kMetre, c.y - m * kMetre, m * kMetre * 2.0f, m * kMetre * 2.0f, 1.0f);
    }
    g.setColour (skc::border.withAlpha (0.6f));
    g.drawLine (c.x - 4.0f * kMetre - 6.0f, c.y, c.x + 4.0f * kMetre + 6.0f, c.y, 1.0f);
    g.drawLine (c.x, c.y - 4.0f * kMetre - 6.0f, c.x, c.y + 4.0f * kMetre + 6.0f, 1.0f);

    // the path
    const int swing = juce::roundToInt (param (pSwing));
    juce::Path path;
    if (isOrbit (swing))
    {
        const float rad = 0.7f + 0.25f * (std::hypot (param (pN1x), param (pN1y)) + std::hypot (param (pN2x), param (pN2y)));
        path.addEllipse (c.x - rad * kMetre, c.y - rad * kMetre, rad * 2.0f * kMetre, rad * 2.0f * kMetre);
    }
    else
    {
        float n[8];
        for (int i = 0; i < 8; ++i) n[i] = eff (i);
        for (int i = 0; i <= 48; ++i)
        {
            double x, y; Dsp::bezier (n, i / 48.0, x, y);
            const auto q = toPx ((float) x, (float) y);
            if (i == 0) path.startNewSubPath (q); else path.lineTo (q);
        }
    }
    g.setColour (accent.withAlpha (0.65f));
    g.strokePath (path, juce::PathStrokeType (2.0f));

    // the control polygon and the nodes
    if (! isOrbit (swing))
    {
        g.setColour (dim.withAlpha (0.35f));
        for (int i = 0; i < 3; ++i)
            g.drawLine (juce::Line<float> (toPx (eff (2 * i), eff (2 * i + 1)), toPx (eff (2 * i + 2), eff (2 * i + 3))), 1.0f);
        const char* const names[4] = { "START", "", "", "HIT" };
        for (int i = 0; i < 4; ++i)
        {
            const auto q = toPx (eff (2 * i), eff (2 * i + 1));
            const bool end = i == 0 || i == 3, hot = i == dragNode || i == hoverNode;
            const float ga = (hot ? 0.5f : 0.2f) + (i == 0 ? 0.5f * hitSm : 0.0f);
            const float gr = hot ? 16.0f : 9.0f;
            juce::ColourGradient grad (accent.withAlpha (ga), q.x, q.y, accent.withAlpha (0.0f), q.x + gr, q.y, true);
            g.setGradientFill (grad);
            g.fillEllipse (q.x - gr, q.y - gr, gr * 2.0f, gr * 2.0f);
            g.setColour (end ? light : dim);
            g.drawEllipse (q.x - 5.5f, q.y - 5.5f, 11.0f, 11.0f, hot ? 2.2f : 1.5f);
            if (end) g.fillEllipse (q.x - 2.0f, q.y - 2.0f, 4.0f, 4.0f);
            if (*names[i])
            {
                g.setFont (skc::sans (8.5f));
                g.setColour (dim.withAlpha (0.9f));
                g.drawText (names[i], juce::Rectangle<float> (q.x - 24.0f, q.y + 8.0f, 48.0f, 11.0f), juce::Justification::centred, false);
            }
        }
    }

    // you
    g.setColour (light);
    juce::Path tri; tri.addTriangle (c.x, c.y - 7.0f, c.x - 5.0f, c.y + 5.0f, c.x + 5.0f, c.y + 5.0f);
    g.fillPath (tri);

    // the sound: a trail and a bright dot
    for (int i = 0; i < trailN; ++i)
    {
        const float a = (float) (i + 1) / (float) juce::jmax (1, trailN);
        g.setColour (light.withAlpha (0.45f * a * a));
        const float r = 1.5f + 2.0f * a;
        g.fillEllipse (trail[(size_t) i].x - r, trail[(size_t) i].y - r, r * 2.0f, r * 2.0f);
    }
    if (view.active != 0)
    {
        const auto q = toPx (view.x, view.y);
        const float gr = 14.0f + 8.0f * view.speed;
        juce::ColourGradient grad (accent.withAlpha (0.5f + 0.4f * levelSm), q.x, q.y, accent.withAlpha (0.0f), q.x + gr, q.y, true);
        g.setGradientFill (grad);
        g.fillEllipse (q.x - gr, q.y - gr, gr * 2.0f, gr * 2.0f);
        g.setColour (light);
        g.fillEllipse (q.x - 4.0f, q.y - 4.0f, 8.0f, 8.0f);
    }
    endClip (g);   // (it was missing: whatever was drawn after the plate, the light mode key, landed 62 px too low)
}

int SwingMap::nodeAt (juce::Point<float> p) const
{
    int n = -1;
    float best = 14.0f;
    for (int i = 0; i < 4; ++i)
    {
        const float d = p.getDistanceFrom (toPx (eff (2 * i), eff (2 * i + 1)));
        if (d < best) { best = d; n = i; }
    }
    return n;
}

void SwingMap::gesture (int n, bool begin)
{
    for (int k = 0; k < 2; ++k)
        if (auto* p = typed.state->getParameter (typed.info (pN0x + 2 * n + k).id))
        {
            if (begin) p->beginChangeGesture(); else p->endChangeGesture();
        }
}

float SwingMap::eff (int i) const
{
    if (param (pPathMode) > 0.5f) return param (pN0x + i);
    return kWeaponPath[juce::jlimit (0, (int) kNumSwings - 1, juce::roundToInt (param (pSwing)))][i];
}

void SwingMap::setNode (int n, juce::Point<float> px)
{
    if (param (pPathMode) < 0.5f)   // dragging a point starts a custom path from the weapon's own
    {
        for (int i = 0; i < 8; ++i)
            if (auto* q = typed.state->getParameter (typed.info (pN0x + i).id)) q->setValueNotifyingHost (q->convertTo0to1 (eff (i)));
        if (auto* q = typed.state->getParameter (typed.info (pPathMode).id)) q->setValueNotifyingHost (1.0f);
    }
    const float x = juce::jlimit (-4.0f, 4.0f, (px.x - kCx) / kMetre), y = juce::jlimit (-4.0f, 4.0f, (kCy - px.y) / kMetre);
    for (int k = 0; k < 2; ++k)
        if (auto* p = typed.state->getParameter (typed.info (pN0x + 2 * n + k).id))
            p->setValueNotifyingHost (p->convertTo0to1 (k == 0 ? x : y));
}

void SwingMap::mouseDown (const juce::MouseEvent& e)
{
    dragNode = nodeAt (e.position);
    if (dragNode >= 0) gesture (dragNode, true);
}

void SwingMap::mouseDrag (const juce::MouseEvent& e)
{
    if (dragNode >= 0) setNode (dragNode, e.position);
}

void SwingMap::mouseUp (const juce::MouseEvent&)
{
    if (dragNode >= 0) gesture (dragNode, false);
    dragNode = -1;
}

void SwingMap::mouseMove (const juce::MouseEvent& e)
{
    const int h = nodeAt (e.position);
    if (h != hoverNode) { hoverNode = h; setMouseCursor (h >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor); }
}

void SwingMap::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int n = nodeAt (e.position);
    if (n >= 0) resetParams ({ pN0x + 2 * n, pN0y + 2 * n });
}

//==============================================================================
SwingEditor::SwingEditor (ReaverProcessor& p)
    : Editor (p, { "Rea", "ver", "",
                   "REAVER", "MELEE SWING DESIGNER", { "SWING" }, sk::ui::Emblem::sword, 3, "BOOK III", 3, 4 }),
      typed (p), map (p), modes (p)
{
    modes.setBounds (rvl::kSwitchX, rvl::kSwitchY, rvl::kSwitchW, rvl::kSwitchH);
    addAndMakeVisible (modes);
    setMap (map);
    setTightRows();   // six rows (or a dial and three) fit a card only at 30 px apart

    // ---- the plate (860 x 212): Swing and Trigger on the left, the arena in the middle, Note Length on the right
    auto list = [this] (int param, juce::Rectangle<int> r)
    {
        auto cg = std::make_unique<sk::ui::ChoiceGrid> (proc, param, 1);
        cg->setListStyle (true);
        plate (std::move (cg), r);
    };
    const int rowH = 24;
    plate (std::make_unique<Caption> ("WEAPON"),       { 16, 8, 120, 18 });
    {
        auto cg = std::make_unique<sk::ui::ChoiceGrid> (proc, pSwing, 2);   // ten swings, two columns
        cg->setListStyle (true);
        plate (std::move (cg), { 12, 28, 204, rowH * 5 });
    }
    plate (std::make_unique<Caption> ("TRIGGER"),     { 226, 8, 90, 18 });   list (pTrigger, { 222, 28, 100, rowH * 3 });
    {
        auto b = std::make_unique<sk::ui::TextButton> ("TEMPO SYNC");
        b->setTooltip (proc.paramHelp (pSync));
        b->onClick = [this]
        {
            if (auto* prm = typed.state->getParameter (typed.info (pSync).id))
            {
                prm->beginChangeGesture();
                prm->setValueNotifyingHost (typed.getParam (pSync) > 0.5f ? 0.0f : 1.0f);
                prm->endChangeGesture();
            }
        };
        syncButton = plate (std::move (b), { 222, 108, 100, 28 });
    }
    {
        auto b = std::make_unique<sk::ui::TextButton> ("SWING NOW");
        b->setTooltip ("Start one swing now (in Manual mode this is the only way a swing starts; in On Hit mode it adds one).");
        b->onClick = [this] { typed.sendCommand (rvm::cmdFire); };
        plate (std::move (b), { 222, 142, 100, 28 });
    }
    plate (std::make_unique<TrackNote> (typed), { 12, 176, 310, 31 });
    {
        auto gear = std::make_unique<rvl::GearButton>();
        gear->setTooltip ("More: headphones (binaural), LFE send and lock randomness.");
        gear->onClick = [this] { openExtras(); };
        gearButton = plate (std::move (gear), { 830, 5, 22, 22 });
    }
    divCaption = plate (std::make_unique<Caption> ("NOTE LENGTH"), { 712, 8, 112, 18 });
    {
        auto cg = std::make_unique<sk::ui::ChoiceGrid> (proc, pDiv, 1);
        cg->setListStyle (true);
        cg->setTooltip (proc.paramHelp (pDiv));
        divGrid = plate (std::move (cg), { 708, 28, 116, rowH * 6 });
    }

    // ---- the three cards
    const PV pv = [this] (int i) { return typed.getParam (i); };
    auto art = [this, pv] (int which)
    {
        return std::function<void (juce::Graphics&, juce::Rectangle<float>)> ([this, pv, which] (juce::Graphics& g, juce::Rectangle<float> box)
        {
            rvl::wear ({ rvm::mSwing, 0 });
            const Dsp::View* v = map.hasView() ? &map.currentView() : nullptr;
            if (which == 0) artTiming (g, box, pv, v);
            else if (which == 1) artSound (g, box, pv, v);
            else if (which == 2) artHit (g, box, pv, v);
            else artMomentum (g, box, pv, v);
        });
    };

    wideCard (0, "I TIMING", "when and how long", art (0));
    timeRow = row (0, pTime, "Swing time");
    row (0, pRest, "Rest");
    row (0, pPos, "Start offset");
    row (0, pSens, "Sensitivity");
    row (0, pHold, "Holdoff");

    wideCard (0, "II THE SOUND", "what the swing does to it", art (1));
    row (0, pDoppler, "Doppler");
    row (0, pKinetic, "Kinetic");
    row (0, pWeight, "Weight");
    row (0, pEdge, "Edge");
    row (0, pWhip, "Whip");
    row (0, pSweep, "Sweep");

    wideCard (0, "III THE HIT", "suction, gap and level", art (2));
    row (0, pSuck, "Suction");
    row (0, pGap, "Gap");
    row (0, pDepth, "Gap depth");
    row (0, pMix, "Mix");
    row (0, pOutput, "Output");
    row (0, pCeiling, "Ceiling");

    wideCard (0, "IV MOMENTUM", "a fight builds, and tires", art (3));
    row (0, pMomentum, "Momentum");
    row (0, pWindow, "Combo window");
    row (0, pFatigue, "Fatigue");
    row (0, pAlternate, "Alternate");

    enableLightMode();   // the light mode key (SkLight.h)
    finish();
}

void SwingEditor::openExtras()
{
    if (gearButton == nullptr) return;
    popup.open (std::make_unique<ExtrasPanel> (typed), getLocalArea (gearButton, gearButton->getLocalBounds()), this);
}

void SwingEditor::tick()
{
    if (isMouseOver (true)) rvl::wear ({ rvm::mSwing, 0 });   // (menus and pop-ups take the colours that are on)
    const bool sync = typed.getParam (pSync) > 0.5f;
    if (syncButton != nullptr) syncButton->setToggleState (sync, juce::dontSendNotification);
    // Note Length only counts with Tempo Sync on; Swing Time only counts with it off
    if (divGrid != nullptr) divGrid->setAlpha (sync ? 1.0f : 0.35f);
    if (divCaption != nullptr) divCaption->setAlpha (sync ? 1.0f : 0.45f);
    if (timeRow != nullptr) timeRow->setDimmed (sync, "Tempo Sync is on: Note Length sets it");
}

void SwingEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    const auto& v = map.currentView();
    labels.add ("SWINGS");  values.add (juce::String (v.seq));
    labels.add ("STATE");   values.add (v.active != 0 ? "swinging" : "waiting");
    rightLabel = "SWING";
    rightValue = fmt (pSwing) + ", " + fmt (pTrigger);
}
