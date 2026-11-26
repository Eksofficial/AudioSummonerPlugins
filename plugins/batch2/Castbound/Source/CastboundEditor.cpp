#include "CastboundEditor.h"
#include "SkOutputStrip.h"

using namespace cbd;

namespace
{
    void castPalette()
    {
        // Classic: night-sky indigo, spell blue, candle gold
        skc::classic() = { juce::Colour (0xff0f1018), juce::Colour (0xff171a26), juce::Colour (0xff131624), juce::Colour (0xff2c3247),
                           juce::Colour (0xff3d4560), juce::Colour (0xffe4e8f5), juce::Colour (0xff8e96ad), juce::Colour (0xff6f9bff),
                           juce::Colour (0xffffc66b), juce::Colour (0xffff6b6b), juce::Colour (0xff222a40), juce::Colour (0xfff6f8ff),
                           juce::Colour (0xff9fc0ff), juce::Colour (0xff171a26), juce::Colour (0xff2a3a66) };
    }

    // The window follows the Element: accent, bright accent, a second (complementary) colour and the dark glow.
    // The kit widgets read these through skc::applyStyle(), so a change re-tints knobs, buttons, tab, ribbon and map.
    struct ElementLook { juce::Colour accent, hi, second, glow; };

    ElementLook elementLook (int e)
    {
        static const ElementLook l[6] = {
            { juce::Colour (0xffa98aff), juce::Colour (0xffcfbcff), juce::Colour (0xff4fd3ff), juce::Colour (0xff1a1433) },   // Arcane: violet and cyan
            { juce::Colour (0xffff7a2e), juce::Colour (0xffffb26b), juce::Colour (0xffffd45c), juce::Colour (0xff331408) },   // Fire: ember and gold
            { juce::Colour (0xff6fd8ff), juce::Colour (0xffbaf0ff), juce::Colour (0xffc7a4ff), juce::Colour (0xff0e2433) },   // Frost: ice and lilac
            { juce::Colour (0xff8f7bff), juce::Colour (0xffc3a6ff), juce::Colour (0xffff62b8), juce::Colour (0xff1c1236) },   // Shadow: indigo and magenta
            { juce::Colour (0xfff2e45c), juce::Colour (0xfffff5ae), juce::Colour (0xffa57cff), juce::Colour (0xff2a2808) },   // Storm: yellow-white and violet
            { juce::Colour (0xffffd98a), juce::Colour (0xfffff0c9), juce::Colour (0xfff2a9c9), juce::Colour (0xff332a10) } }; // Holy: pale gold and rose
        return l[juce::jlimit (0, 5, e)];
    }

    juce::Colour elementColour (int e) { return elementLook (e).accent; }

    int elementIndex (float v) { return juce::jlimit (0, 5, (int) std::lround (v)); }

    // the shared colour globals: set for this element (several open editors just take turns)
    int& appliedEl() { static int e = -1; return e; }

    void applyElement (int e)
    {
        appliedEl() = e;
        const auto l = elementLook (e);
        skc::grimoireAccent() = { l.accent, l.hi, l.second, l.glow };
        skc::applyStyle();
    }

    void repaintAll (juce::Component& c)
    {
        c.repaint();
        for (auto* k : c.getChildren()) repaintAll (*k);
    }

    // a thin red-ish and cyan-ish ghost either side of a stroke: a cheap chromatic aberration
    const juce::Colour kWarmGhost (0xffff4d66), kCoolGhost (0xff35d2ff);
    constexpr float kGhostA = 0.2f;

    constexpr float kMaxM = 80.0f;

    // ---- the small pictures of the cards (the mockup's 150 x 46 drawings, scaled into the card's picture box)
    struct Art
    {
        juce::Rectangle<float> r; float sx, sy;
        Art (juce::Rectangle<float> box) : r (box), sx (box.getWidth() / 150.0f), sy (box.getHeight() / 46.0f) {}
        juce::Point<float> at (float x, float y) const { return { r.getX() + x * sx, r.getY() + y * sy }; }
        void dot (juce::Graphics& g, float x, float y, float rad) const { const auto p = at (x, y); g.fillEllipse (p.x - rad * sx, p.y - rad * sy, rad * 2.0f * sx, rad * 2.0f * sy); }
        void ring (juce::Graphics& g, float x, float y, float rx, float ry, float w = 1.0f) const
        { const auto p = at (x, y); g.drawEllipse (p.x - rx * sx, p.y - ry * sy, rx * 2.0f * sx, ry * 2.0f * sy, w); }
    };

    // Every picture reads the card's parameters live (pv (index) = the current value) and is deterministic:
    // the same values always draw the same picture.
    using PV = std::function<float (int)>;

    float norm (float v, float lo, float hi) { return juce::jlimit (0.0f, 1.0f, (v - lo) / (hi - lo)); }

    // Charge (level, time): grains gather in a spiral; more charge = more, bigger, brighter grains and a fuller core;
    // a longer charge pulls the spiral in tighter
    void artCharge (juce::Graphics& g, juce::Rectangle<float> box, juce::Colour c, const PV& pv)
    {
        const Art a (box);
        const float lv = pv (pCharge) / 100.0f, tn = std::sqrt (norm (pv (pChargeTime), 0.1f, 4.0f));
        const int n = 4 + (int) std::lround (lv * 14.0f);
        const float R = 38.0f - 16.0f * tn;
        g.setColour (c.withAlpha (0.3f + 0.7f * lv));
        a.ring (g, 75, 23, 3.0f + 4.0f * lv, 3.0f + 4.0f * lv, 1.0f + 0.6f * lv);
        for (int i = 0; i < n; ++i)
        {
            const float u = (float) i / (float) n;
            const float t = u * juce::MathConstants<float>::twoPi * 1.5f;
            const float k = 1.0f - 0.4f * u;
            g.setColour (c.withAlpha ((0.25f + 0.75f * lv) * (1.0f - 0.35f * u)));
            a.dot (g, 75.0f + R * k * std::cos (t), 23.0f + R * 0.55f * k * std::sin (t), 1.0f + 1.2f * lv);
        }
    }

    // Cast (level), Pitch, Power: the rays are longer and thicker with Power, brighter with the level, more and finer
    // with a higher Pitch; the core swells with the level
    void artCast (juce::Graphics& g, juce::Rectangle<float> box, juce::Colour c, const PV& pv)
    {
        const Art a (box);
        const float lv = pv (pCast) / 100.0f, pw = pv (pPower) / 100.0f, pt = norm (pv (pPitch), -24.0f, 12.0f);
        const int n = 6 + (int) std::lround (pt * 10.0f);
        const float len = 14.0f + 26.0f * pw;
        g.setColour (c.withAlpha (0.25f + 0.75f * lv));
        for (int i = 0; i < n; ++i)
        {
            const float t = ((float) i + 0.5f) / (float) n * juce::MathConstants<float>::twoPi;
            const float cs = std::cos (t), sn = std::sin (t);
            g.drawLine (juce::Line<float> (a.at (75.0f + 7.0f * cs, 23.0f + 7.0f * sn), a.at (75.0f + len * cs, 23.0f + len * 0.6f * sn)), (1.7f - 0.7f * pt) * (0.7f + 0.8f * pw));
        }
        g.setColour (c.withAlpha (0.4f + 0.6f * lv));
        a.dot (g, 75, 23, 2.0f + 4.0f * lv);
    }

    // Projectile (level), Time, Curve: the arc bends up or down with the Curve (flat at 0) and runs longer with the Time;
    // the level sets the orb's size and the weight of the trail
    void artFlight (juce::Graphics& g, juce::Rectangle<float> box, juce::Colour c, const PV& pv)
    {
        const Art a (box);
        const float lv = pv (pFlight) / 100.0f, tn = norm (pv (pFlightTime), 0.1f, 3.0f), cv = pv (pCurve) / 100.0f;
        const float x0 = 16.0f, y0 = 36.0f, x1 = x0 + 118.0f * (0.35f + 0.65f * tn), y1 = 30.0f;
        juce::Path p, dashed;
        p.startNewSubPath (a.at (x0, y0));
        p.quadraticTo (a.at ((x0 + x1) * 0.5f, (y0 + y1) * 0.5f - 52.0f * cv), a.at (x1, y1));
        const float dashes[] = { 3.0f, 4.0f };
        juce::PathStrokeType (0.8f + 1.6f * lv).createDashedStroke (dashed, p, dashes, 2);
        g.saveState();
        g.reduceClipRegion (box.toNearestInt());
        g.setColour (c.withAlpha (0.4f + 0.6f * lv));
        g.fillPath (dashed);
        a.dot (g, x1, y1, 1.8f + 3.4f * lv);
        g.setColour (juce::Colour (0xffe8dfcd));
        a.dot (g, x0, y0, 3);
        g.restoreState();
    }

    // Impact (level), Size: the star grows, and gains spikes, with the Size; the level makes the outline heavier,
    // brighter and filled
    void artImpact (juce::Graphics& g, juce::Rectangle<float> box, juce::Colour c, const PV& pv)
    {
        const Art a (box);
        const float lv = pv (pImpact) / 100.0f, sz = pv (pImpactSize) / 100.0f;
        const int spikes = 6 + (int) std::lround (sz * 4.0f);
        const float ro = 10.0f + 30.0f * sz, ri = ro * 0.45f;
        juce::Path p;
        for (int i = 0; i < spikes * 2; ++i)
        {
            const float t = (float) i / (float) (spikes * 2) * juce::MathConstants<float>::twoPi - juce::MathConstants<float>::halfPi;
            const float r = (i & 1) ? ri : ro;
            const auto pt = a.at (75.0f + r * std::cos (t), 23.0f + r * 0.55f * std::sin (t) * 1.4f);
            if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
        }
        p.closeSubPath();
        g.setColour (c.withAlpha (0.45f * lv));
        g.fillPath (p);
        g.setColour (c.withAlpha (0.35f + 0.65f * lv));
        g.strokePath (p, juce::PathStrokeType (0.8f + 1.0f * lv, juce::PathStrokeType::curved));
    }

    // Aura (level), Time: ripples spread wider and more of them with the Time; the level sets how bright and thick they
    // are and how strong the centre is
    void artAura (juce::Graphics& g, juce::Rectangle<float> box, juce::Colour c, const PV& pv)
    {
        const Art a (box);
        const float lv = pv (pAura) / 100.0f, tn = std::sqrt (norm (pv (pAuraTime), 0.3f, 10.0f));
        const int n = 2 + (int) std::lround (tn * 3.0f);
        const float maxR = 24.0f + 48.0f * tn;
        for (int i = 0; i < n; ++i)
        {
            const float u = (float) (i + 1) / (float) n;
            g.setColour (c.withAlpha ((0.15f + 0.85f * lv) * (1.0f - 0.65f * (u - 1.0f / (float) n))));
            a.ring (g, 75, 23, 6.0f + (maxR - 6.0f) * u, (6.0f + (maxR - 6.0f) * u) * 0.45f, 0.8f + 0.8f * lv);
        }
        g.setColour (c.withAlpha (0.35f + 0.65f * lv));
        a.dot (g, 75, 23, 1.2f + 2.6f * lv);
    }

    // Spell Level, Dry Input, Ceiling: the seal swells with the level, the lines on its left are the dry sound (longer =
    // more), and on its right three bars rise with the level and are cut flat at the ceiling line
    void artSeal (juce::Graphics& g, juce::Rectangle<float> box, const PV& pv)
    {
        const Art a (box);
        const float lv = norm (pv (pOutput), -24.0f, 12.0f), dry = pv (pDry) / 100.0f, ce = norm (pv (pCeiling), -12.0f, 0.0f);
        g.setColour (skc::brass);
        a.ring (g, 75, 23, 8.0f + 12.0f * lv, 8.0f + 12.0f * lv, 1.0f + 0.8f * lv);
        g.setColour (skc::border);
        g.drawLine (juce::Line<float> (a.at (63, 23), a.at (87, 23)), 1.0f);
        g.drawLine (juce::Line<float> (a.at (75, 11), a.at (75, 35)), 1.0f);
        // dry
        g.setColour (skc::dim.withAlpha (0.25f + 0.75f * dry));
        for (float y : { 14.0f, 22.0f, 30.0f })
            g.drawLine (juce::Line<float> (a.at (20, y), a.at (20.0f + 4.0f + 26.0f * dry, y)), 1.2f);
        // bars under the ceiling line (the line sits higher the nearer the ceiling is to 0 dB)
        const float base = 40.0f, cy = 40.0f - (8.0f + 28.0f * ce);
        for (int i = 0; i < 3; ++i)
        {
            const float h = (6.0f + 28.0f * lv) * (i == 1 ? 1.0f : (i == 0 ? 0.7f : 0.85f));
            const float top = juce::jmax (cy, base - h);
            const float x = 104.0f + (float) i * 9.0f;
            const auto p0 = a.at (x, top), p1 = a.at (x + 6.0f, base);
            g.setColour (skc::brass.withAlpha (base - h < cy ? 1.0f : 0.7f));
            g.fillRect (juce::Rectangle<float> (p0, p1));
        }
        g.setColour (skc::alert.withAlpha (0.8f));
        g.drawLine (juce::Line<float> (a.at (100, cy), a.at (134, cy)), 1.0f);
    }

    // a small gold caption on the plate (ELEMENT, DIRECTION, TRIGGER): paints text, takes no clicks
    class Caption : public juce::Component
    {
    public:
        explicit Caption (const juce::String& t) : text (t) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override
        {
            g.setColour (skc::brass);
            g.setFont (grimoire::on() ? grimoire::display (13.0f).withExtraKerningFactor (0.1f) : skc::title (10.5f));
            g.drawText (text, getLocalBounds(), juce::Justification::centredLeft, false);
        }
    private:
        juce::String text;
    };

    // the small gear in the plate's corner: opens the extras (output page of the old window)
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

    // what the old OUTPUT page held, in a call-out: headphones, LFE send, lock randomness, reseed, and the target's exact numbers
    class ExtrasPanel : public juce::Component, private juce::Timer
    {
    public:
        explicit ExtrasPanel (CastboundProcessor& p)
            : proc (p), distance (p, pDistance, "Distance"), angle (p, pAngle, "Angle"),
              phones (p, p.headphonesParam(), "Headphones (Binaural)"), lfe (p, p.lfeParam(), "LFE Send"),
              lock (p, p.lockParam(), "Lock Randomness (repeatable)"), reseed ("RESEED")
        {
            reseed.onClick = [&p] { p.reroll(); };
            reseed.setTooltip ("Roll new random grains and flutter for the spell.");
            for (juce::Component* c : { (juce::Component*) &distance, (juce::Component*) &angle, (juce::Component*) &phones,
                                        (juce::Component*) &lfe, (juce::Component*) &lock, (juce::Component*) &reseed })
                addAndMakeVisible (c);
            setSize (320, 10 + 26 * 5 + 28 + 10);
            timerCallback();
            startTimerHz (5);
        }
        void resized() override
        {
            int y = 10;
            for (juce::Component* c : { (juce::Component*) &distance, (juce::Component*) &angle, (juce::Component*) &phones,
                                        (juce::Component*) &lfe, (juce::Component*) &lock })
            {
                c->setBounds (10, y, getWidth() - 20, 22);
                y += 26;
            }
            reseed.setBounds (10, y, getWidth() - 20, 28);
        }
        void paint (juce::Graphics& g) override { g.fillAll (skc::bg); }

    private:
        void timerCallback() override
        {
            // the same rule as the kit's output section: LFE and Headphones only matter in some output modes
            const bool surround = proc.getOutputMode() >= 2;
            lfe.setDimmed (! surround, "5.1 / 7.1 only");
            phones.setAlpha (surround ? 0.4f : 1.0f);
            phones.setInterceptsMouseClicks (! surround, ! surround);
        }
        CastboundProcessor& proc;
        sk::ui::Row distance, angle;
        sk::ui::ToggleRow phones;
        sk::ui::Row lfe;
        sk::ui::ToggleRow lock;
        sk::ui::TextButton reseed;
    };
}

juce::AudioProcessorEditor* CastboundTraits::createEditor (sk::SkProcessorBase& p)
{
    castPalette();
    applyElement (elementIndex (static_cast<CastboundProcessor&> (p).getParam (pElement)));
    return sk::ui::makeEditor<CastboundEditor> (static_cast<CastboundProcessor&> (p));
}

//==============================================================================
CastMap::CastMap (CastboundProcessor& p)
    : MapBase (p), typed (p),
      shot (p, "Castbound", cmdCast, Dsp::kMaxSeconds, [] (std::vector<float>& v) { v[(size_t) pDry] = 0.0f; v[(size_t) pTrigger] = 0.0f; })
{
    castButton.onClick = [this] { typed.sendCommand (cmdCast); };
    castButton.setTooltip ("Cast the spell now.");
    addAndMakeVisible (castButton);
    armButton.onClick = [this] { typed.sendCommand (cmdArm); };
    armButton.setTooltip ("Arm, then play something on the track: it is recorded as your sound and cast. Click again to cancel.");
    addAndMakeVisible (armButton);
    loadButton.onClick = [this] { browse(); };
    loadButton.setTooltip ("Load a sound file as your sound (or drop one anywhere on the field).");
    addAndMakeVisible (loadButton);
    sparkButton.onClick = [this] { forget(); };
    sparkButton.setTooltip ("Forget your sound and use the built-in spark.");
    addAndMakeVisible (sparkButton);
    shot.chip.readyText = "DRAG SPELL TO DAW";
    shot.chip.busyText = "BINDING SPELL...";
    addAndMakeVisible (shot.chip);
}

void CastMap::resized()
{
    // plate coordinates (860 x 212). Left column: sound card (see cardRect), LOAD / SPARK under it.
    loadButton.setBounds (14, 162, 98, 22);
    sparkButton.setBounds (118, 162, 104, 22);
    // right column (x 686 to 850): the scroll to drag out, then CAST and ARM INPUT side by side
    shot.chip.setBounds (686, 148, 164, 24);
    castButton.setBounds (686, 178, 79, 26);
    armButton.setBounds (771, 178, 79, 26);
}

// the field: the top view ellipse in the middle of the plate; the timeline strip under it
juce::Rectangle<float> CastMap::arenaRect() const { return { 238.0f, 4.0f, 440.0f, 172.0f }; }
juce::Rectangle<float> CastMap::timelineRect() const { return { 238.0f, 180.0f, 440.0f, 26.0f }; }
float CastMap::radiusX() const { return arenaRect().getWidth() * 0.5f - 24.0f; }
float CastMap::radiusY() const { return arenaRect().getHeight() * 0.5f - 12.0f; }

juce::Point<float> CastMap::toScreen (double xm, double ym) const
{
    const auto c = arenaRect().getCentre();
    const double d = std::hypot (xm, ym);
    const double az = std::atan2 (xm, ym);
    const float f = (float) (std::log1p (d / 3.0) / std::log1p (kMaxM / 3.0));
    return { c.x + radiusX() * f * (float) std::sin (az), c.y - radiusY() * f * (float) std::cos (az) };
}

juce::String CastMap::soundLabel() const { return shot.hasSound() ? shot.soundName() : juce::String ("Built-in spark"); }

void CastMap::tick()
{
    haveView = typed.copyView (view) || haveView;
    shot.poll (view.memVersion);
    if (haveView) shot.pollCaptures (view.captures);
    errorAge += 1.0f / 30.0f;

    const int ast = armState();
    if (ast != lastArmState)
    {
        lastArmState = ast;
        armButton.setButtonText (ast == 2 ? "RECORDING" : (ast == 1 ? "DISARM" : "ARM INPUT"));
        armButton.setToggleState (ast != 0, juce::dontSendNotification);
    }

    // the orb's trail
    if (view.active && view.stage >= 1 && view.stage <= 2)
    {
        for (int k = (int) orbTrail.size() - 1; k > 0; --k) orbTrail[(size_t) k] = orbTrail[(size_t) (k - 1)];
        orbTrail[0] = toScreen (view.srcX, view.srcY);
        orbN = juce::jmin ((int) orbTrail.size(), orbN + 1);
    }
    else orbN = juce::jmax (0, orbN - 2);

    // the impact flash
    if (view.active && view.stage >= 3 && lastStage < 3) { impactAge = 0.0f; impactAt = toScreen (view.srcX, view.srcY); }
    lastStage = view.active ? view.stage : -1;
    impactAge += 1.0f / 30.0f;

    // motes gathering while it charges
    for (auto& m : motes)
    {
        if (m.life > 0.0f)
        {
            m.r *= 0.965f;
            m.a += m.spin;
            m.life -= 0.02f;
            continue;
        }
        if (view.active && view.stage == 0 && rnd.nextFloat() < 0.5f)
        {
            m.a = rnd.nextFloat() * juce::MathConstants<float>::twoPi;
            m.r = 40.0f + rnd.nextFloat() * 70.0f;
            m.spin = 0.04f + rnd.nextFloat() * 0.06f;
            m.life = 1.0f;
        }
    }
}

void CastMap::paint (juce::Graphics& g)
{
    beginClip (g);
    grid (g, 30.0f, 0.03f);
    const auto a = arenaRect();
    const auto c = a.getCentre();
    const float RX = radiusX(), RY = radiusY();
    const int el = elementIndex (param (pElement));
    const auto ec = elementColour (el);
    const bool incoming = param (pDirection) > 0.5f;

    // everything on the field stays inside it (the ripples and glows would run over the option lists)
    g.saveState();
    g.reduceClipRegion (a.toNearestInt());

    // distance rings (ellipses: it is the view from above, squashed like the mockup) and the cross hairs
    for (float m : { 5.0f, 20.0f, 80.0f })
    {
        const float f = (float) (std::log1p (m / 3.0) / std::log1p (kMaxM / 3.0));
        juce::Path ring, dashedRingPath;
        ring.addEllipse (c.x - RX * f, c.y - RY * f, RX * f * 2.0f, RY * f * 2.0f);
        const float rd[] = { 4.0f, 5.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dashedRingPath, ring, rd, 2);
        g.setColour (skc::brass.withAlpha (m > 50.0f ? 0.3f : 0.18f));
        g.fillPath (dashedRingPath);
        ringLabel (g, { c.x + RX * f * 0.71f + 3.0f, c.y - RY * f * 0.71f }, juce::String ((int) m) + " m");
    }
    g.setColour (skc::brass.withAlpha (0.12f));
    for (float x = c.x - RX; x <= c.x + RX; x += 7.0f) g.fillRect (x, c.y, 1.5f, 1.0f);
    for (float y = c.y - RY - 6.0f; y <= c.y + RY + 6.0f; y += 7.0f) g.fillRect (c.x, y, 1.0f, 1.5f);
    g.setColour (skc::dim);
    g.setFont (skc::sans (9.5f, true));
    g.drawText ("FRONT", juce::Rectangle<float> (c.x - 40.0f, a.getY() + 1.0f, 80.0f, 12.0f), juce::Justification::centred, false);

    // the path
    const double dist = param (pDistance), ang = param (pAngle), curve = param (pCurve) / 100.0;
    {
        juce::Path path, dashed;
        for (int i = 0; i <= 40; ++i)
        {
            double x, y;
            Dsp::pathAt (i / 40.0, dist, ang, curve, incoming, x, y);
            const auto p = toScreen (x, y);
            if (i == 0) path.startNewSubPath (p); else path.lineTo (p);
        }
        const float dashes[] = { 5.0f, 5.0f };
        juce::PathStrokeType (1.4f).createDashedStroke (dashed, path, dashes, 2);
        g.setColour (kWarmGhost.withAlpha (kGhostA));
        g.fillPath (dashed, juce::AffineTransform::translation (-1.0f, 0.0f));
        g.setColour (kCoolGhost.withAlpha (kGhostA));
        g.fillPath (dashed, juce::AffineTransform::translation (1.0f, 0.0f));
        g.setColour (ec.withAlpha (0.45f));
        g.fillPath (dashed);
        // an arrow head at the far end of the flight
        double x0, y0, x1, y1;
        Dsp::pathAt (0.94, dist, ang, curve, incoming, x0, y0);
        Dsp::pathAt (1.0, dist, ang, curve, incoming, x1, y1);
        const juce::Line<float> arrow (toScreen (x0, y0), toScreen (x1, y1));
        g.setColour (kWarmGhost.withAlpha (kGhostA));
        g.drawArrow (juce::Line<float> (arrow.getStart().translated (-1.0f, 0.0f), arrow.getEnd().translated (-1.0f, 0.0f)), 1.4f, 10.0f, 9.0f);
        g.setColour (kCoolGhost.withAlpha (kGhostA));
        g.drawArrow (juce::Line<float> (arrow.getStart().translated (1.0f, 0.0f), arrow.getEnd().translated (1.0f, 0.0f)), 1.4f, 10.0f, 9.0f);
        g.setColour (ec.withAlpha (0.45f));
        g.drawArrow (arrow, 1.4f, 10.0f, 9.0f);
    }

    // the target
    {
        const auto t = toScreen (dist * std::sin (ang * sk::pi / 180.0), dist * std::cos (ang * sk::pi / 180.0));
        for (int sgn : { -1, 1 })
        {
            const float o = (float) sgn;
            g.setColour ((sgn < 0 ? kWarmGhost : kCoolGhost).withAlpha (0.28f));
            g.drawEllipse (t.x - 11.0f + o, t.y - 11.0f, 22.0f, 22.0f, 1.5f);
            g.drawLine (t.x - 16.0f + o, t.y, t.x + 16.0f + o, t.y, 1.0f);
            g.drawLine (t.x + o, t.y - 16.0f, t.x + o, t.y + 16.0f, 1.0f);
        }
        for (int k = 3; k >= 1; --k) { g.setColour (ec.withAlpha (0.07f)); g.fillEllipse (t.x - 11.0f - 5.0f * (float) k, t.y - 11.0f - 5.0f * (float) k, 22.0f + 10.0f * (float) k, 22.0f + 10.0f * (float) k); }   // glow
        g.setColour (skc::steel.withAlpha (0.9f));
        g.drawEllipse (t.x - 11.0f, t.y - 11.0f, 22.0f, 22.0f, 1.5f);
        g.drawEllipse (t.x - 5.0f, t.y - 5.0f, 10.0f, 10.0f, 1.0f);
        g.drawLine (t.x - 16.0f, t.y, t.x + 16.0f, t.y, 1.0f);
        g.drawLine (t.x, t.y - 16.0f, t.x, t.y + 16.0f, 1.0f);
        g.setFont (skc::sans (11.5f, true));
        {   // on a dark backing: a distance ring's "5 m" no longer runs through the word
            const juce::String word = incoming ? "THE CASTER" : "TARGET";
            const float tw = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), word) + 10.0f;
            g.setColour (skc::bg.withAlpha (0.82f)); g.fillRoundedRectangle (t.x - tw * 0.5f, t.y + 14.0f, tw, 15.0f, 4.0f);
            g.setColour (skc::steel.withAlpha (0.9f));
            g.drawText (word, juce::Rectangle<float> (t.x - 55.0f, t.y + 14.0f, 110.0f, 15.0f), juce::Justification::centred, false);
        }
    }

    // charge motes gathering round you
    for (auto& m : motes)
        if (m.life > 0.0f)
        {
            const juce::Point<float> p (c.x + std::cos (m.a) * m.r, c.y + std::sin (m.a) * m.r * 0.6f);
            g.setColour (ec.withAlpha (0.8f * m.life));
            g.fillEllipse (p.x - 1.5f, p.y - 1.5f, 3.0f, 3.0f);
        }
    if (view.active && view.stage == 0)
        glow (g, c, 30.0f + 30.0f * view.stageLevel[0], ec, 0.25f + 0.5f * view.stageLevel[0]);

    drawListener (g, c, 0.0f, "YOU");

    // the orb in flight, with its trail
    if (orbN > 1)
    {
        for (int k = orbN - 1; k > 0; --k)
        {
            const float u = 1.0f - (float) k / (float) orbTrail.size();
            g.setColour (ec.withAlpha (0.5f * u));
            g.drawLine (juce::Line<float> (orbTrail[(size_t) k], orbTrail[(size_t) (k - 1)]), 1.0f + 6.0f * u);
        }
        glow (g, orbTrail[0], 22.0f, ec, 0.6f);
        g.setColour (kWarmGhost.withAlpha (0.4f));
        g.fillEllipse (orbTrail[0].x - 6.0f, orbTrail[0].y - 5.0f, 10.0f, 10.0f);
        g.setColour (kCoolGhost.withAlpha (0.4f));
        g.fillEllipse (orbTrail[0].x - 4.0f, orbTrail[0].y - 5.0f, 10.0f, 10.0f);
        g.setColour (skc::spark);
        g.fillEllipse (orbTrail[0].x - 5.0f, orbTrail[0].y - 5.0f, 10.0f, 10.0f);
    }

    // impact and aura
    if (impactAge < 3.0f)
    {
        const float k = juce::jlimit (0.0f, 1.0f, 1.0f - impactAge / 0.6f);
        for (int i = 0; i < 3; ++i)
        {
            const float r = 8.0f + (impactAge * 90.0f) * (1.0f + 0.4f * (float) i);
            g.setColour (kWarmGhost.withAlpha (0.3f * k));
            g.drawEllipse (impactAt.x - r - 1.0f, impactAt.y - r * 0.6f, r * 2.0f, r * 1.2f, 2.0f);
            g.setColour (kCoolGhost.withAlpha (0.3f * k));
            g.drawEllipse (impactAt.x - r + 1.0f, impactAt.y - r * 0.6f, r * 2.0f, r * 1.2f, 2.0f);
            g.setColour (ec.withAlpha (0.5f * k));
            g.drawEllipse (impactAt.x - r, impactAt.y - r * 0.6f, r * 2.0f, r * 1.2f, 2.0f);
        }
        if (view.active) glow (g, impactAt, 30.0f + 40.0f * view.stageLevel[4], ec, 0.15f + 0.45f * juce::jmax (view.stageLevel[3], view.stageLevel[4]));
    }
    if (! shot.hasSound() && ! view.active && errorAge >= 4.0f)
        infoBox (g, { a.getX() + 6.0f, a.getBottom() - 24.0f, 230.0f, 20.0f }, "Drag on the field to move the target", false);
    g.restoreState();

    // the sound card
    sk::render::drawSoundCard (g, cardRect(), shot.wave(), shot.soundName(), shot.soundSeconds(), shot.hasSound(), cardHover, dropping, "Built-in spark");
    if (shot.hasSound())
    {
        const auto x = cardRect().removeFromRight (18.0f).removeFromTop (18.0f).reduced (4.0f);
        g.setColour (cardHover ? skc::text : skc::dim);
        g.drawLine (x.getX(), x.getY(), x.getRight(), x.getBottom(), 1.3f);
        g.drawLine (x.getRight(), x.getY(), x.getX(), x.getBottom(), 1.3f);
    }
    if (view.armed || view.recording)
    {
        // the card's label line turns into the recording status
        const float a = 0.5f + 0.5f * std::sin ((float) time * 6.0f);
        const auto cr = cardRect();
        const auto lr = cr.reduced (2.0f).removeFromBottom (18.0f);
        g.setColour (skc::bg);
        g.fillRect (lr);
        g.setColour (skc::rust.withAlpha (0.4f + 0.6f * a));
        g.fillEllipse (lr.getX() + 6.0f, lr.getCentreY() - 4.0f, 8.0f, 8.0f);
        g.setColour (skc::text);
        g.setFont (skc::sans (11.5f, true));
        g.drawText (view.recording ? "RECORDING" : "ARMED: PLAY SOMETHING ON THE TRACK", lr.withTrimmedLeft (20.0f), juce::Justification::centredLeft, false);
        if (view.recording)
        {
            g.setColour (skc::rust.withAlpha (0.8f));
            g.fillRect (cr.getX(), cr.getBottom() + 2.0f, cr.getWidth() * view.recProgress, 2.0f);
        }
    }

    // the timeline strip: charge, cast, flight, impact, aura (to scale in time; the cast and the impact are the thin marks on top)
    {
        const auto tl = timelineRect();
        const float tc = param (pCharge) > 0.5f ? param (pChargeTime) : 0.0f;
        const float tf = param (pFlightTime), ta = param (pAuraTime);
        const float total = juce::jmax (0.1f, tc + tf + ta);
        auto xAt = [&] (float t) { return tl.getX() + tl.getWidth() * juce::jlimit (0.0f, 1.0f, t / total); };
        struct Seg { float t0, t1; const char* name; int stage; };
        const Seg segs[5] = { { 0.0f, tc, "CHARGE", 0 }, { tc, tc + juce::jmin (0.15f, tf), "CAST", 1 }, { tc, tc + tf, "FLIGHT", 2 },
                              { tc + tf, tc + tf + juce::jmin (0.4f, ta), "IMPACT", 3 }, { tc + tf, tc + tf + ta, "AURA", 4 } };
        g.setColour (skc::bg.withAlpha (0.85f));
        g.fillRect (tl);
        for (int i : { 0, 2, 4, 1, 3 })
        {
            const auto& s = segs[i];
            if (s.t1 - s.t0 <= 0.0001f) continue;
            const bool thin = i == 1 || i == 3;
            const juce::Rectangle<float> r (xAt (s.t0), tl.getY() + (thin ? 2.0f : 8.0f), juce::jmax (3.0f, xAt (s.t1) - xAt (s.t0)), thin ? 6.0f : 16.0f);
            const float lv = view.active ? view.stageLevel[(size_t) s.stage] : 0.0f;
            const float lvlParam = param (i == 0 ? pCharge : (i == 1 ? pCast : (i == 2 ? pFlight : (i == 3 ? pImpact : pAura)))) / 100.0f;
            juce::Colour tint = thin ? skc::steel : (i == 0 ? ec.darker (0.5f) : (i == 2 ? ec : ec.brighter (0.5f).withMultipliedSaturation (0.6f)));
            if (! stageTint[(size_t) s.stage].isTransparent()) tint = stageTint[(size_t) s.stage];   // the cards' own colours
            g.setColour (kWarmGhost.withAlpha (0.14f));
            g.fillRect (r.translated (-1.0f, 0.0f));
            g.setColour (kCoolGhost.withAlpha (0.14f));
            g.fillRect (r.translated (1.0f, 0.0f));
            g.setColour (tint.withAlpha (0.2f + 0.5f * lvlParam + 0.3f * lv));
            g.fillRect (r);
            if (! thin)
            {
                const auto f = skc::sans (10.5f, true);
                if (juce::GlyphArrangement::getStringWidth (f, s.name) + 8.0f < r.getWidth())
                {
                    g.setColour (skc::text.withAlpha (0.9f));
                    g.setFont (f);
                    g.drawText (s.name, r, juce::Justification::centred, false);
                }
            }
        }
        if (view.active)
        {
            const float x = xAt (view.t);
            g.setColour (skc::spark);
            g.fillRect (x - 1.0f, tl.getY() + 1.0f, 2.0f, tl.getHeight() - 2.0f);
        }
        g.setColour (skc::border);
        g.drawRect (tl, 1.0f);

        // the readout under the sound buttons: "Fire, 25.0 m at 15 deg, 4.5 s"
        const juce::String rd = juce::String (kElements[el]) + ", " + juce::String (param (pDistance), 1) + " m at " + juce::String ((int) std::lround (ang)) + " deg, " + juce::String (total, 1) + " s";
        g.setColour (skc::text);
        g.setFont (grimoire::on() ? grimoire::italic (12.5f) : skc::sans (10.5f));
        g.drawFittedText (rd, juce::Rectangle<int> (14, 188, 208, 18), juce::Justification::centredLeft, 1, 0.8f);
    }

    if (errorAge < 4.0f)
        infoBox (g, { a.getX() + 6.0f, a.getBottom() - 24.0f, 300.0f, 20.0f }, error, false);
    endClip (g);

    if (dropping)
    {
        g.setColour (skc::alert.withAlpha (0.08f));
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 3.0f);
    }
}

//==============================================================================
void CastMap::browse()
{
    shot.browse ([safe = juce::Component::SafePointer<CastMap> (this)] (const juce::String& err)
    {
        if (safe != nullptr && err.isNotEmpty()) safe->showError (err);
    });
}

void CastMap::forget() { shot.forget(); repaint(); }

bool CastMap::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (sk::render::isAudioFile (f)) return true;
    return false;
}

void CastMap::filesDropped (const juce::StringArray& files, int, int)
{
    dropping = false;
    for (auto& f : files)
        if (sk::render::isAudioFile (f))
        {
            juce::String err;
            if (! shot.load (juce::File (f), err)) showError (err);
            break;
        }
    repaint();
}

void CastMap::mouseDown (const juce::MouseEvent& e)
{
    if (cardRect().contains (e.position))
    {
        const auto x = cardRect().removeFromRight (18.0f).removeFromTop (18.0f);
        if (shot.hasSound() && x.contains (e.position)) forget();
        else browse();
        return;
    }
    if (arenaRect().contains (e.position))
    {
        draggingTarget = true;
        dragBegin (pDistance, pAngle);
        mouseDrag (e);
    }
}

void CastMap::mouseDrag (const juce::MouseEvent& e)
{
    if (! draggingTarget) return;
    const auto c = arenaRect().getCentre();
    const float dx = (e.position.x - c.x) / radiusX(), dy = (c.y - e.position.y) / radiusY();   // the field is an ellipse: normalise
    const float f = juce::jlimit (0.0f, 1.0f, std::hypot (dx, dy));
    const double m = 3.0 * (std::exp ((double) f * std::log1p (kMaxM / 3.0)) - 1.0);
    dragSet (pDistance, (float) m);
    dragSet (pAngle, juce::radiansToDegrees (std::atan2 (dx, dy)));
}

void CastMap::mouseUp (const juce::MouseEvent&) { if (draggingTarget) dragEnd(); draggingTarget = false; }

void CastMap::mouseMove (const juce::MouseEvent& e)
{
    const bool h = cardRect().contains (e.position);
    if (h != cardHover) { cardHover = h; repaint(); }
    setMouseCursor (h ? juce::MouseCursor::PointingHandCursor
                      : (arenaRect().contains (e.position) ? juce::MouseCursor::CrosshairCursor : juce::MouseCursor::NormalCursor));
}

void CastMap::mouseExit (const juce::MouseEvent&) { cardHover = false; repaint(); }

void CastMap::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (arenaRect().contains (e.position) && ! cardRect().contains (e.position)) resetParams ({ pDistance, pAngle });
}

//==============================================================================
CastboundEditor::CastboundEditor (CastboundProcessor& p)
    : Editor (p, { "Cast", "bound", "one sound becomes a whole spell",
                   "CASTBOUND", "SPELL BUILDER", { "SPELL" }, sk::ui::Emblem::comet, 3, "BOOK II", 2, 6 }),
      typed (p), map (p)
{
    setMap (map);

    // ---- the plate: option lists and captions (plate coordinates, 860 x 212)
    auto list = [this] (int param, int cols, juce::Rectangle<int> r)
    {
        auto cg = std::make_unique<sk::ui::ChoiceGrid> (proc, param, cols);
        cg->setListStyle (true);
        plate (std::move (cg), r);
    };
    plate (std::make_unique<Caption> ("ELEMENT"),   { 18, 6, 200, 18 });
    list (pElement, 2, { 14, 24, 208, 84 });                              // two columns of three: Arcane Fire / Frost Shadow / Storm Holy
    plate (std::make_unique<Caption> ("DIRECTION"), { 690, 6, 130, 18 });
    list (pDirection, 1, { 686, 24, 164, 48 });
    plate (std::make_unique<Caption> ("TRIGGER"),   { 690, 78, 150, 18 });
    list (pTrigger, 1, { 686, 94, 164, 48 });
    {
        auto gear = std::make_unique<GearButton>();
        gear->setTooltip ("More: the target's exact distance and angle, headphones (binaural), LFE send, lock randomness and RESEED.");
        gear->onClick = [this] { openExtras(); };
        gearButton = plate (std::move (gear), { 830, 5, 22, 22 });
    }

    setCardAccents (sk::ui::arcAccents (elementColour (elementIndex (typed.getParam (pElement))), 6));   // each card its own tint, round the Element's colour
    // ---- the row of six cards (78 px header and picture, dial = diameter + 53, rows 36, notes measured, 46 px foot, card 308)
    constexpr int d = 46;
    auto el = [this] { return elementColour (elementIndex (typed.getParam (pElement))); };
    const PV pv = [this] (int i) { return typed.getParam (i); };
    // keeps a note out of the card's foot (the foot starts 46 px above the card's end)
    auto limited = [] (sk::ui::Note* n) { if (n != nullptr) n->setBounds (n->getBounds().withBottom (juce::jmin (n->getBottom(), 258))); };

    wideCard (0, "THE CHARGE", "gathering", [el, pv] (juce::Graphics& g, juce::Rectangle<float> r) { artCharge (g, r, el(), pv); });
    dial (0, pCharge, "Charge", d);
    row (0, pChargeTime, "Time");
    limited (note (0, "Grains of your sound gather round you, rising.", 3));

    wideCard (0, "THE CAST", "your sound, whole", [el, pv] (juce::Graphics& g, juce::Rectangle<float> r) { artCast (g, r, el(), pv); });
    dial (0, pCast, "Cast", d);
    row (0, pPitch, "Pitch");
    row (0, pPower, "Power");

    wideCard (0, "THE FLIGHT", "it flies", [el, pv] (juce::Graphics& g, juce::Rectangle<float> r) { artFlight (g, r, el(), pv); });
    dial (0, pFlight, "Projectile", d);
    row (0, pFlightTime, "Time");
    row (0, pCurve, "Curve");   // (no room for the mockup's note under two rows)

    wideCard (0, "THE IMPACT", "it lands", [el, pv] (juce::Graphics& g, juce::Rectangle<float> r) { artImpact (g, r, el(), pv); });
    dial (0, pImpact, "Impact", d);
    row (0, pImpactSize, "Size");
    limited (note (0, "Slowed and driven, with a body thump and a crack.", 3));

    wideCard (0, "THE AURA", "what lingers", [el, pv] (juce::Graphics& g, juce::Rectangle<float> r) { artAura (g, r, el(), pv); });
    dial (0, pAura, "Aura", d);
    row (0, pAuraTime, "Time");
    limited (note (0, "Shimmer and the element's texture, cut from your sound.", 3));

    wideCard (0, "THE SEAL", "what leaves", [pv] (juce::Graphics& g, juce::Rectangle<float> r) { artSeal (g, r, pv); });
    dial (0, pOutput, "Spell Level", d);
    row (0, pDry, "Dry Input");
    {   // the output block: the Ceiling row and the limiter's light (no meter: the limiter holds the level); glass
        auto os = std::make_unique<sk::ui::OutputStrip> (typed, pCeiling, [this] { Dsp::View v; return typed.copyView (v) ? v.limGr : 0.0f; });
        os->setMeterShown (false); os->setStacked (true); os->setGlass (true);
        custom (0, std::move (os), 54);
    }

    finish();
    lastEl = elementIndex (typed.getParam (pElement));
    applyElement (lastEl);
    applyArc (lastEl);
    repaintAll (*this);
}

void CastboundEditor::applyArc (int el)
{
    const auto arc = sk::ui::arcAccents (elementColour (el), 6);
    for (int i = 0; i < 6; ++i) setCardAccent (0, i, arc[(size_t) i]);
    for (int i = 0; i < 5; ++i) map.stageTint[(size_t) i] = arc[(size_t) i];
    map.repaint();
}

void CastboundEditor::openExtras()
{
    if (gearButton == nullptr) return;
    juce::CallOutBox::launchAsynchronously (std::make_unique<ExtrasPanel> (typed), getLocalArea (gearButton, gearButton->getLocalBounds()), this);
}

void CastboundEditor::tick()
{
    // the window follows the Element
    const int el = elementIndex (typed.getParam (pElement));
    if (el != lastEl || el != appliedEl())
    {
        lastEl = el;
        applyElement (el);
        applyArc (el);
        repaintAll (*this);
    }
    // the stage that is playing lights its card (CHARGE, CAST, FLIGHT, IMPACT, AURA = cards I to V), easing in and out
    Dsp::View v; const bool have = typed.copyView (v);
    for (int i = 0; i < 6; ++i)
    {
        const float target = (have && v.active && i < 5 && v.stage == i) ? 1.0f : 0.0f;
        cardGlow[(size_t) i] += (target - cardGlow[(size_t) i]) * 0.35f;
        setCardGlow (0, i, cardGlow[(size_t) i] < 0.02f ? 0.0f : cardGlow[(size_t) i]);
    }
}

void CastboundEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    labels.add ("ELEMENT"); values.add (fmt (pElement));
    labels.add ("SOUND");   values.add (map.soundLabel().substring (0, 18));
    Dsp::View v;
    const bool have = typed.copyView (v);
    rightLabel = "SPELL";
    static const char* stages[5] = { "charging", "cast!", "in flight", "impact!", "aura" };
    rightValue = have && v.active ? juce::String (stages[juce::jlimit (0, 4, v.stage)]) : juce::String ("ready");
}
