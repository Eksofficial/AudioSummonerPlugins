#include "LootEditor.h"

using namespace lot;

namespace
{
    void lootPalette()
    {
        // Classic: a treasure room - dark oak, coin gold, gem blue
        skc::classic() = { juce::Colour (0xff120f0a), juce::Colour (0xff1b1710), juce::Colour (0xff17130c), juce::Colour (0xff3a301e),
                           juce::Colour (0xff4d3f26), juce::Colour (0xfff2e8d2), juce::Colour (0xffa3957a), juce::Colour (0xffffc94a),
                           juce::Colour (0xff7fd7ff), juce::Colour (0xffff6b5b), juce::Colour (0xff2c2414), juce::Colour (0xfffffbe8),
                           juce::Colour (0xffffe08a), juce::Colour (0xff1b1710), juce::Colour (0xff4a3a18) };
        // Grimoire: this plugin's own colour
        skc::grimoireAccent() = { juce::Colour (0xffe8b33c), juce::Colour (0xffffd77a), juce::Colour (0xff7fc6ff), juce::Colour (0xff2a2010) };
    }

    // The window follows the Kind: accent, bright accent, a second colour and the dark glow.
    // The kit widgets read these through skc::applyStyle(), so a change re-tints knobs, buttons, tab, ribbon and map.
    struct KindLook { juce::Colour accent, hi, second, glow; };

    KindLook kindLook (int k)
    {
        static const KindLook l[8] = {
            { juce::Colour (0xffeab63a), juce::Colour (0xffffdf85), juce::Colour (0xffffe9b0), juce::Colour (0xff2b2008) },   // Coin: gold and cream
            { juce::Colour (0xff4fd3ff), juce::Colour (0xff9fe8ff), juce::Colour (0xffb78cff), juce::Colour (0xff0d2233) },   // Gem: cyan and violet
            { juce::Colour (0xff3fd69a), juce::Colour (0xff8cf0c4), juce::Colour (0xffd8f06a), juce::Colour (0xff0b2a1f) },   // Level Up: emerald and lime
            { juce::Colour (0xff8fb2e0), juce::Colour (0xffc7dcf5), juce::Colour (0xff6f8fff), juce::Colour (0xff141e2c) },   // Menu: silver-blue
            { juce::Colour (0xffff4fc8), juce::Colour (0xffff9be0), juce::Colour (0xffff9a3c), juce::Colour (0xff2e0f2a) },   // Power-Up: magenta and orange
            { juce::Colour (0xffff7fa0), juce::Colour (0xffffb5c8), juce::Colour (0xff7fe8b4), juce::Colour (0xff2e1119) },   // Heal: rose and mint
            { juce::Colour (0xffffb23a), juce::Colour (0xffffd88a), juce::Colour (0xff2fd1c0), juce::Colour (0xff2a1d08) },   // Unlock: amber and teal
            { juce::Colour (0xffff4b3e), juce::Colour (0xffff9a6b), juce::Colour (0xffff8a2a), juce::Colour (0xff2e0f0c) } }; // Error: red and orange
        return l[juce::jlimit (0, 7, k)];
    }

    int kindIndex (float v) { return juce::jlimit (0, 7, (int) std::lround (v)); }

    // the shared colour globals: set for this kind (several open editors just take turns)
    int& appliedKind() { static int k = -1; return k; }

    void applyKind (int k)
    {
        appliedKind() = k;
        const auto l = kindLook (k);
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

    juce::Colour rarityColour (int r)
    {
        const juce::Colour c[5] = { juce::Colour (0xffb9b4aa), juce::Colour (0xff62d36e), juce::Colour (0xff4f9dff),
                                    juce::Colour (0xffb763ff), juce::Colour (0xffffa63a) };
        return c[juce::jlimit (0, 4, r)];
    }

    // ---- the small pictures of the cards (150 x 46 drawings, scaled into the card's picture box)
    struct Art
    {
        juce::Rectangle<float> r; float sx, sy;
        Art (juce::Rectangle<float> box) : r (box), sx (box.getWidth() / 150.0f), sy (box.getHeight() / 46.0f) {}
        juce::Point<float> at (float x, float y) const { return { r.getX() + x * sx, r.getY() + y * sy }; }
        void dot (juce::Graphics& g, float x, float y, float rad) const { const auto p = at (x, y); g.fillEllipse (p.x - rad * sx, p.y - rad * sy, rad * 2.0f * sx, rad * 2.0f * sy); }
        void ring (juce::Graphics& g, float x, float y, float rx, float ry, float w = 1.0f) const
        { const auto p = at (x, y); g.drawEllipse (p.x - rx * sx, p.y - ry * sy, rx * 2.0f * sx, ry * 2.0f * sy, w); }
        void diamond (juce::Graphics& g, float x, float y, float rad, bool fill) const
        {
            juce::Path d;
            d.addQuadrilateral (at (x, y - rad).x, at (x, y - rad).y, at (x + rad * 0.8f, y).x, at (x + rad * 0.8f, y).y,
                                at (x, y + rad).x, at (x, y + rad).y, at (x - rad * 0.8f, y).x, at (x - rad * 0.8f, y).y);
            if (fill) g.fillPath (d); else g.strokePath (d, juce::PathStrokeType (1.1f));
        }
    };

    float unit (float v, float lo, float hi) { return juce::jlimit (0.0f, 1.0f, (v - lo) / (hi - lo)); }

    // THE FIND (Rarity, Root, Step): the notes it climbs. More notes and bigger gems with rarity, the whole climb sits higher or lower
    // with the Root, and the notes spread wider with a slower Step.
    void artFind (juce::Graphics& g, juce::Rectangle<float> box, juce::Colour rc, int rarity, float root, float step)
    {
        const Art a (box);
        const int n = 2 + rarity;                                   // 2 to 6
        const float sp = 8.0f + 14.0f * unit (step, 20.0f, 220.0f);   // 8 to 22
        const float x0 = 75.0f - (float) (n - 1) * sp * 0.5f;
        const float lift = root * 0.9f;                             // +-12 semitones is about +-11 px
        g.setColour (skc::border);
        a.dot (g, 6, 23 - lift, 1.5f);                              // the root, as a mark at the edge
        g.setColour (skc::line.withAlpha (0.6f));
        g.drawLine (juce::Line<float> (a.at (8, 23 - lift), a.at (142, 23 - lift)), 1.0f);
        juce::Path climb;
        for (int i = 0; i < n; ++i)
        {
            const auto p = a.at (x0 + (float) i * sp, juce::jlimit (6.0f, 41.0f, 34.0f - lift - (float) i * (22.0f / (float) n)));
            if (i == 0) climb.startNewSubPath (p); else climb.lineTo (p);
        }
        g.setColour (rc.withAlpha (0.45f));
        g.strokePath (climb, juce::PathStrokeType (1.1f));
        for (int i = 0; i < n; ++i)
        {
            g.setColour (rc);
            a.diamond (g, x0 + (float) i * sp, juce::jlimit (6.0f, 41.0f, 34.0f - lift - (float) i * (22.0f / (float) n)), 3.0f + 0.5f * (float) rarity, i == n - 1);
        }
    }

    // THE BODY (Your Sound, Thump, 8-Bit): a wave that grows with your sound, squares off with 8-Bit, over a low thump disc
    void artBody (juce::Graphics& g, juce::Rectangle<float> box, juce::Colour c, juce::Colour c2, float seed, float sub, float retro)
    {
        const Art a (box);
        const float r = 3.0f + 14.0f * sub / 100.0f;
        g.setColour (c2.withAlpha (0.15f + 0.35f * sub / 100.0f));
        a.dot (g, 28, 23, r);
        const float amp = 3.0f + 17.0f * seed / 100.0f;
        const float q = retro / 100.0f;
        juce::Path w;
        for (int i = 0; i <= 60; ++i)
        {
            const float x = 8.0f + 134.0f * (float) i / 60.0f;
            const float s = std::sin ((float) i / 60.0f * juce::MathConstants<float>::twoPi * 2.5f) * std::exp (-1.4f * (float) i / 60.0f);
            const float steps = 3.0f;
            const float sq = std::round (s * steps) / steps;       // 3 steps each way: a chip-tune stairway
            const auto p = a.at (x, 23.0f - amp * (s + (sq - s) * q));
            if (i == 0) w.startNewSubPath (p); else w.lineTo (p);
        }
        g.setColour (c);
        g.strokePath (w, juce::PathStrokeType (1.3f));
    }

    // THE GLINT (Sparkle, Chime, Shine): stars come out with Sparkle, ripples ring out with Chime, a glow swells with Shine
    void artGlint (juce::Graphics& g, juce::Rectangle<float> box, juce::Colour c, juce::Colour c2, float sparkle, float chime, float shine)
    {
        const Art a (box);
        const float sh = shine / 100.0f;
        g.setColour (c2.withAlpha (0.10f + 0.40f * sh));
        a.dot (g, 75, 23, 5.0f + 15.0f * sh);
        const float ch = chime / 100.0f * 3.0f;
        for (int k = 0; k < 3; ++k)
        {
            const float al = juce::jlimit (0.0f, 1.0f, ch - (float) k);
            g.setColour (c.withAlpha (0.8f * al));
            a.ring (g, 75, 23, 12.0f + 14.0f * (float) k, 8.0f + 6.0f * (float) k, 1.0f);
        }
        static const float pos[8][2] = { { 75, 23 }, { 40, 12 }, { 110, 34 }, { 112, 11 }, { 38, 35 }, { 58, 38 }, { 94, 8 }, { 20, 23 } };
        const float sp = sparkle / 100.0f * 8.0f;
        for (int i = 0; i < 8; ++i)
        {
            const float al = juce::jlimit (0.0f, 1.0f, sp - (float) i);
            if (al <= 0.0f) continue;
            const auto p = a.at (pos[i][0], pos[i][1]);
            grimoire::star (g, p.x, p.y, (2.0f + 2.5f * sh + (i == 0 ? 1.5f : 0.0f)) * al + 0.5f, c.brighter (0.4f).withAlpha (0.4f + 0.6f * al));
        }
    }

    // THE SEAL (Loot Level, Dry Input, Ceiling): a level bar to the loot's level, the ceiling as a post (the part past it turns red),
    // and a thin bar for how much of your input stays
    void artSeal (juce::Graphics& g, juce::Rectangle<float> box, juce::Colour c, float level, float dry, float ceil)
    {
        const Art a (box);
        const float x0 = 12.0f, w = 126.0f;
        const float lx = x0 + w * unit (level, -24.0f, 12.0f);
        const float cx = x0 + w * unit (ceil, -24.0f, 12.0f);
        g.setColour (skc::bg.brighter (0.15f));
        g.fillRect (juce::Rectangle<float> (a.at (x0, 9), a.at (x0 + w, 23)));
        g.setColour (c.withAlpha (0.85f));
        g.fillRect (juce::Rectangle<float> (a.at (x0, 9), a.at (juce::jmin (lx, cx), 23)));
        if (lx > cx)
        {
            g.setColour (skc::alert.withAlpha (0.85f));
            g.fillRect (juce::Rectangle<float> (a.at (cx, 9), a.at (lx, 23)));
        }
        g.setColour (skc::brass);
        g.drawLine (juce::Line<float> (a.at (cx, 4), a.at (cx, 28)), 1.6f);
        g.setColour (skc::border);
        g.drawRect (juce::Rectangle<float> (a.at (x0, 9), a.at (x0 + w, 23)), 1.0f);
        g.setColour (skc::bg.brighter (0.15f));
        g.fillRect (juce::Rectangle<float> (a.at (x0, 35), a.at (x0 + w, 39)));
        g.setColour (skc::dim);
        g.fillRect (juce::Rectangle<float> (a.at (x0, 35), a.at (x0 + w * dry / 100.0f, 39)));
    }

    // a small gold caption on the plate (TRIGGER, OWN LAYERS): paints text, takes no clicks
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

    // the small gear in the plate's corner: opens the extras (the old OUTPUT page and the RESEED button)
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

    // what the old OUTPUT page held, in a call-out: Width, headphones, LFE send, lock randomness, plus RESEED
    class ExtrasPanel : public juce::Component, private juce::Timer
    {
    public:
        explicit ExtrasPanel (LootProcessor& p)
            : proc (p), width (p, pWidth, "Width"),
              phones (p, p.headphonesParam(), "Headphones (Binaural)"), lfe (p, p.lfeParam(), "LFE Send"),
              lock (p, p.lockParam(), "Lock Randomness (repeatable)"), reseed ("RESEED")
        {
            reseed.onClick = [&p] { p.reroll(); };
            reseed.setTooltip ("Roll another take: new random grains and flutter for the loot.");
            for (juce::Component* c : { (juce::Component*) &width, (juce::Component*) &phones, (juce::Component*) &lfe,
                                        (juce::Component*) &lock, (juce::Component*) &reseed })
                addAndMakeVisible (c);
            setSize (320, 10 + 26 * 4 + 28 + 10);
            timerCallback();
            startTimerHz (5);
        }
        void resized() override
        {
            int y = 10;
            for (juce::Component* c : { (juce::Component*) &width, (juce::Component*) &phones, (juce::Component*) &lfe, (juce::Component*) &lock })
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
        LootProcessor& proc;
        sk::ui::Row width;
        sk::ui::ToggleRow phones;
        sk::ui::Row lfe;
        sk::ui::ToggleRow lock;
        sk::ui::TextButton reseed;
    };
}

juce::AudioProcessorEditor* LootTraits::createEditor (sk::SkProcessorBase& p)
{
    lootPalette();
    applyKind (kindIndex (static_cast<LootProcessor&> (p).getParam (pKind)));
    return sk::ui::makeEditor<LootEditor> (static_cast<LootProcessor&> (p));
}

//==============================================================================
LootMap::LootMap (LootProcessor& p)
    : MapBase (p), typed (p),
      shot (p, "Loot", cmdPlay, Dsp::kMaxSeconds, [] (std::vector<float>& v) { v[(size_t) pDry] = 0.0f; v[(size_t) pTrigger] = 0.0f; })
{
    playButton.onClick = [this] { typed.sendCommand (cmdPlay); };
    playButton.setTooltip ("Play the loot now.");
    addAndMakeVisible (playButton);
    armButton.onClick = [this] { typed.sendCommand (cmdArm); };
    armButton.setTooltip ("Arm, then hit the input: that hit is recorded as your sound. Click again to cancel. (Off while Lock Randomness is on.)");
    addAndMakeVisible (armButton);
    loadButton.onClick = [this] { browse(); };
    loadButton.setTooltip ("Load a sound file as your sound (or drop one anywhere on the plate).");
    addAndMakeVisible (loadButton);
    tinkButton.onClick = [this] { forget(); };
    tinkButton.setTooltip ("Forget your sound and use the built-in tink.");
    addAndMakeVisible (tinkButton);
    resetLayersButton.onClick = [this] { for (int i = 1; i <= 3; ++i) forgetSlot (i); lastLoaded = -1; };
    resetLayersButton.setTooltip ("Remove the sounds you recorded or loaded into the Chime, Sparkle and Shine layers and go back to their built-in sounds.");
    addAndMakeVisible (resetLayersButton);
    static const char* names[4] = { "", "CHIME", "SPARKLE", "SHINE" };
    for (int i = 1; i <= 3; ++i)
    {
        layerButtons[(size_t) i] = std::make_unique<sk::ui::TextButton> (names[i]);
        auto& b = *layerButtons[(size_t) i];
        b.onClick = [this, i] { armLayer (i); };
        b.addMouseListener (&watcher, false);
        b.setTooltip (juce::String ("Arm, then hit the input: that hit is recorded and replaces the ") + juce::String (names[i]).toLowerCase()
                      + " layer's built-in sound. Click again to cancel. Right-click (or shift-click) goes back to the built-in sound.");
        addAndMakeVisible (b);
    }
    shot.chip.readyText = "DRAG LOOT TO DAW";
    shot.chip.busyText = "MINTING...";
    addAndMakeVisible (shot.chip);
}

void LootMap::resized()
{
    // plate coordinates (860 x 212). Left column: sound card (see cardRect), LOAD / TINK under it.
    loadButton.setBounds (14, 182, 98, 22);
    tinkButton.setBounds (118, 182, 104, 22);
    // right column (x 686 to 850): the scroll to drag out, PLAY and ARM INPUT, then the three layer recorders
    shot.chip.setBounds (686, 78, 164, 24);
    playButton.setBounds (686, 106, 79, 26);
    armButton.setBounds (771, 106, 79, 26);
    layerButtons[1]->setBounds (686, 154, 48, 24);
    layerButtons[2]->setBounds (737, 154, 62, 24);
    layerButtons[3]->setBounds (802, 154, 48, 24);
    resetLayersButton.setBounds (686, 192, 164, 18);
}

juce::Rectangle<float> LootMap::lootCard() const { return { 244.0f, 12.0f, 136.0f, 188.0f }; }

juce::Rectangle<float> LootMap::ladderRect() const { return { 398.0f, 8.0f, 276.0f, 196.0f }; }

juce::String LootMap::soundLabel() const { return shot.hasSound() ? shot.soundName() : juce::String ("Built-in tink"); }

void LootMap::tick()
{
    haveView = typed.copyView (view) || haveView;
    shot.poll (view.memVersion);
    if (haveView)
    {
        // a recording into a layer slot names that layer; one into slot 0 names the main sound
        if (lastCaps >= 0 && view.captures != lastCaps && view.lastCapSlot > 0)
        {
            typed.state->state.setProperty ("soundName" + juce::String (view.lastCapSlot), "Recorded", nullptr);
            layerCaps += view.captures - lastCaps;
        }
        lastCaps = view.captures;
        shot.pollCaptures (view.captures - layerCaps);
    }
    errorAge += 1.0f / 30.0f;

    // the buttons follow the capture
    const int st = armState(), slot = armSlot();
    int loaded = 0;
    for (int i = 0; i < 4; ++i) loaded |= (slotLoaded (i) ? 1 : 0) << i;
    if (st != lastArm || slot != lastArmSlot || loaded != lastLoaded)
    {
        lastArm = st; lastArmSlot = slot; lastLoaded = loaded;
        const bool mainArm = st != 0 && slot == 0;
        armButton.setButtonText (mainArm ? (st == 2 ? "RECORDING" : "DISARM") : "ARM INPUT");
        armButton.setToggleState (mainArm, juce::dontSendNotification);
        layerTexts (st);
        resetLayersButton.setEnabled ((loaded & 14) != 0);   // enabled while any layer holds your own sound
        repaint();
    }

    if (view.playCount != lastPlay) { lastPlay = view.playCount; burst = 1.0f; }
    burst *= 0.92f;

    // sparkles fly off the card while it plays
    const auto card = lootCard();
    const int want = view.active ? (int) (2.0f + 8.0f * view.sparkle + 6.0f * burst) : 0;
    int spawned = 0;
    for (auto& s : sparks)
    {
        if (s.life > 0.0f)
        {
            s.x += s.vx; s.y += s.vy; s.vy += 0.05f; s.life -= 0.025f;
            continue;
        }
        if (spawned >= want) continue;
        ++spawned;
        s.x = card.getCentreX() + (rnd.nextFloat() - 0.5f) * card.getWidth() * 0.6f;
        s.y = card.getCentreY() + (rnd.nextFloat() - 0.5f) * card.getHeight() * 0.4f;
        const float a = rnd.nextFloat() * juce::MathConstants<float>::twoPi;
        const float sp = 1.0f + rnd.nextFloat() * 3.0f;
        s.vx = std::cos (a) * sp; s.vy = std::sin (a) * sp - 1.0f;
        s.life = 1.0f;
    }
}

void LootMap::drawKindIcon (juce::Graphics& g, int kind, juce::Rectangle<float> r, juce::Colour c)
{
    const auto ctr = r.getCentre();
    const float s = r.getWidth() * 0.5f;
    g.setColour (c);
    switch (kind)
    {
        case 0:   // coin
            g.fillEllipse (r.reduced (s * 0.15f));
            g.setColour (c.darker (0.6f));
            g.drawEllipse (r.reduced (s * 0.32f), 2.0f);
            g.fillRect (ctr.x - 2.0f, ctr.y - s * 0.4f, 4.0f, s * 0.8f);
            break;
        case 1:   // gem
            sk::ui::drawEmblem (g, sk::ui::Emblem::gem, r.reduced (s * 0.12f), c);
            break;
        case 2:   // level up: an arrow climbing over a star
        {
            juce::Path a;
            a.addArrow (juce::Line<float> (ctr.x, ctr.y + s * 0.7f, ctr.x, ctr.y - s * 0.75f), s * 0.3f, s * 0.8f, s * 0.6f);
            g.fillPath (a);
            grimoire::star (g, ctr.x + s * 0.55f, ctr.y + s * 0.45f, s * 0.3f, c);
            break;
        }
        case 3:   // menu: a pointer
        {
            juce::Path p;
            p.addTriangle (ctr.x - s * 0.45f, ctr.y - s * 0.6f, ctr.x - s * 0.45f, ctr.y + s * 0.6f, ctr.x + s * 0.6f, ctr.y);
            g.fillPath (p);
            break;
        }
        case 4:   // power-up: a bolt
        {
            juce::Path b;
            b.startNewSubPath (ctr.x + s * 0.1f, ctr.y - s * 0.8f); b.lineTo (ctr.x - s * 0.45f, ctr.y + s * 0.1f);
            b.lineTo (ctr.x - s * 0.02f, ctr.y + s * 0.1f); b.lineTo (ctr.x - s * 0.15f, ctr.y + s * 0.85f);
            b.lineTo (ctr.x + s * 0.45f, ctr.y - s * 0.12f); b.lineTo (ctr.x + s * 0.02f, ctr.y - s * 0.12f); b.closeSubPath();
            g.fillPath (b);
            break;
        }
        case 5:   // heal: a flask
        {
            juce::Path f;
            f.addRectangle (ctr.x - s * 0.15f, ctr.y - s * 0.75f, s * 0.3f, s * 0.4f);
            f.addEllipse (ctr.x - s * 0.55f, ctr.y - s * 0.4f, s * 1.1f, s * 1.1f);
            g.fillPath (f);
            g.setColour (c.darker (0.6f));
            g.fillRect (ctr.x - s * 0.08f, ctr.y - s * 0.05f, s * 0.16f, s * 0.5f);
            g.fillRect (ctr.x - s * 0.25f, ctr.y + s * 0.12f, s * 0.5f, s * 0.16f);
            break;
        }
        case 6:   // unlock: a key
            g.drawEllipse (ctr.x - s * 0.7f, ctr.y - s * 0.3f, s * 0.6f, s * 0.6f, s * 0.14f);
            g.fillRect (ctr.x - s * 0.1f, ctr.y - s * 0.07f, s * 0.8f, s * 0.14f);
            g.fillRect (ctr.x + s * 0.45f, ctr.y, s * 0.12f, s * 0.3f);
            g.fillRect (ctr.x + s * 0.2f, ctr.y, s * 0.12f, s * 0.22f);
            break;
        default:  // error: a cross
            g.drawEllipse (r.reduced (s * 0.15f), s * 0.12f);
            g.drawLine (ctr.x - s * 0.35f, ctr.y - s * 0.35f, ctr.x + s * 0.35f, ctr.y + s * 0.35f, s * 0.14f);
            g.drawLine (ctr.x + s * 0.35f, ctr.y - s * 0.35f, ctr.x - s * 0.35f, ctr.y + s * 0.35f, s * 0.14f);
            break;
    }
}

void LootMap::paint (juce::Graphics& g)
{
    beginClip (g);
    grid (g, 30.0f, 0.03f);
    const int kind = juce::jlimit (0, 7, (int) std::lround (param (pKind)));
    const int rarity = juce::jlimit (0, 4, (int) std::lround (param (pRarity)));
    const auto rc = rarityColour (rarity);

    // the loot card, the ladder and the sparkles stay in the middle of the plate (the glow would run over the option lists)
    g.saveState();
    g.reduceClipRegion (juce::Rectangle<int> (232, 0, 448, getHeight()));
    const auto card = lootCard();
    glow (g, card.getCentre(), card.getWidth() * (0.7f + 0.5f * burst), rc, 0.1f + 0.35f * burst + 0.08f * (float) rarity);
    g.setColour (skc::panel);
    g.fillRoundedRectangle (card, 8.0f);
    for (int sgn : { -1, 1 })
    {
        g.setColour ((sgn < 0 ? kWarmGhost : kCoolGhost).withAlpha (kGhostA));
        g.drawRoundedRectangle (card.reduced (1.0f).translated ((float) sgn, 0.0f), 8.0f, 2.0f + (float) rarity * 0.4f);
    }
    g.setColour (rc.withAlpha (lootHover ? 1.0f : 0.85f));
    g.drawRoundedRectangle (card.reduced (1.0f), 8.0f, 2.0f + (float) rarity * 0.4f);
    g.drawRoundedRectangle (card.reduced (6.0f), 5.0f, 0.8f);
    sk::ui::giltCorners (g, card.reduced (10.0f), rc.withAlpha (0.8f), 10.0f, 1.2f);
    const auto iconR = juce::Rectangle<float> (64.0f, 64.0f).withCentre ({ card.getCentreX(), card.getY() + 64.0f });
    drawKindIcon (g, kind, iconR.translated (-1.0f, 0.0f), kWarmGhost.withAlpha (kGhostA));
    drawKindIcon (g, kind, iconR.translated (1.0f, 0.0f), kCoolGhost.withAlpha (kGhostA));
    drawKindIcon (g, kind, iconR, rc);
    g.setColour (skc::text);
    g.setFont (skc::title (14.0f));
    g.drawText (juce::String (kKinds[kind]).toUpperCase(), card.withTrimmedTop (108.0f).withHeight (20.0f), juce::Justification::centred, false);
    g.setColour (rc);
    g.setFont (skc::sans (10.0f, true).withExtraKerningFactor (0.15f));
    g.drawText (juce::String (kRarities[rarity]).toUpperCase(), card.withTrimmedTop (130.0f).withHeight (14.0f), juce::Justification::centred, false);
    g.setColour (skc::dim);
    g.setFont (skc::sans (9.0f));
    g.drawText ("click to play", card.withTrimmedTop (156.0f).withHeight (14.0f), juce::Justification::centred, false);

    // the note ladder: what it will climb, lit as it plays
    {
        const auto lr = ladderRect();
        std::array<float, Dsp::MAXN> notes {};
        bool chord = false;
        const int n = Dsp::pattern (kind, rarity, notes, chord);
        float lo = 0.0f, hi = 12.0f;
        for (int i = 0; i < n; ++i) { lo = juce::jmin (lo, notes[(size_t) i]); hi = juce::jmax (hi, notes[(size_t) i]); }
        const float root = param (pRoot);
        // staff lines
        g.setColour (skc::line.withAlpha (0.5f));
        for (int k = 0; k <= 4; ++k)
            g.fillRect (lr.getX(), lr.getY() + 18.0f + (lr.getHeight() - 60.0f) * (float) k / 4.0f, lr.getWidth(), 1.0f);
        auto pos = [&] (int i)
        {
            const float x = lr.getX() + 24.0f + (lr.getWidth() - 48.0f) * (n + (chord ? 1 : 0) > 1 ? (float) i / (float) (n - (chord ? 0 : 1)) : 0.5f);
            const float y = lr.getY() + 18.0f + (lr.getHeight() - 60.0f) * (1.0f - (notes[(size_t) juce::jmin (i, n - 1)] - lo) / juce::jmax (1.0f, hi - lo));
            return juce::Point<float> (x, y);
        };
        juce::Path climb;
        for (int i = 0; i < n; ++i) { const auto p = pos (i); if (i == 0) climb.startNewSubPath (p); else climb.lineTo (p); }
        g.setColour (kWarmGhost.withAlpha (kGhostA));
        g.strokePath (climb, juce::PathStrokeType (1.2f), juce::AffineTransform::translation (-1.0f, 0.0f));
        g.setColour (kCoolGhost.withAlpha (kGhostA));
        g.strokePath (climb, juce::PathStrokeType (1.2f), juce::AffineTransform::translation (1.0f, 0.0f));
        g.setColour (rc.withAlpha (0.35f));
        g.strokePath (climb, juce::PathStrokeType (1.2f));
        for (int i = 0; i < n; ++i)
        {
            const auto p = pos (i);
            const bool lit = view.active && i <= view.current;
            const float r = lit ? 9.0f : 7.0f;
            if (lit) glow (g, p, 22.0f, rc, 0.5f);
            juce::Path d;
            d.addQuadrilateral (p.x, p.y - r, p.x + r * 0.8f, p.y, p.x, p.y + r, p.x - r * 0.8f, p.y);
            g.setColour (lit ? rc : skc::panel.brighter (0.3f));
            g.fillPath (d);
            g.setColour (kWarmGhost.withAlpha (kGhostA));
            g.strokePath (d, juce::PathStrokeType (1.2f), juce::AffineTransform::translation (-1.0f, 0.0f));
            g.setColour (kCoolGhost.withAlpha (kGhostA));
            g.strokePath (d, juce::PathStrokeType (1.2f), juce::AffineTransform::translation (1.0f, 0.0f));
            g.setColour (rc);
            g.strokePath (d, juce::PathStrokeType (1.2f));
            static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
            const int semi = juce::roundToInt (notes[(size_t) i] + root);
            g.setColour (skc::dim);
            g.setFont (skc::sans (8.5f, true));
            g.drawText (names[((semi % 12) + 12) % 12], juce::Rectangle<float> (p.x - 12.0f, lr.getBottom() - 34.0f, 24.0f, 12.0f), juce::Justification::centred, false);
        }
        if (chord)
        {
            const auto p = pos (n);
            const bool lit = view.active && view.current >= n;
            for (int k = 0; k < 3; ++k)
            {
                const float y = p.y + (float) (k - 1) * 14.0f;
                g.setColour (lit ? rc : rc.withAlpha (0.4f));
                g.fillEllipse (p.x - 6.0f, y - 6.0f, 12.0f, 12.0f);
            }
            g.setColour (skc::dim);
            g.setFont (skc::sans (8.5f, true));
            g.drawText ("CHORD", juce::Rectangle<float> (p.x - 24.0f, lr.getBottom() - 34.0f, 48.0f, 12.0f), juce::Justification::centred, false);
        }
        g.setColour (skc::dim);
        g.setFont (skc::sans (9.5f));
        g.drawText (juce::String (n) + (n == 1 ? " note" : " notes") + (chord ? " + a chord" : "") + ", one every " + juce::String (juce::roundToInt (param (pSpeed))) + " ms",
                    lr.withTrimmedTop (lr.getHeight() - 16.0f), juce::Justification::centredLeft, false);
    }

    // sparkles
    for (auto& s : sparks)
        if (s.life > 0.0f)
        {
            grimoire::star (g, s.x, s.y, 2.0f + 3.0f * s.life, rc.brighter (0.4f).withAlpha (s.life));
        }
    g.restoreState();

    // which of the three layers hold your own sound: a lit diamond under its button
    for (int i = 1; i <= 3; ++i)
    {
        const auto bb = layerButtons[(size_t) i]->getBounds().toFloat();
        const bool on = slotLoaded (i);
        juce::Path d;
        d.addQuadrilateral (bb.getCentreX(), bb.getBottom() + 4.0f, bb.getCentreX() + 4.0f, bb.getBottom() + 8.0f,
                            bb.getCentreX(), bb.getBottom() + 12.0f, bb.getCentreX() - 4.0f, bb.getBottom() + 8.0f);
        if (on) { g.setColour (rc); g.fillPath (d); }
        else { g.setColour (skc::border); g.strokePath (d, juce::PathStrokeType (1.0f)); }
    }

    // the sound card
    sk::render::drawSoundCard (g, cardRect(), shot.wave(), shot.soundName(), shot.soundSeconds(), shot.hasSound(), cardHover, dropping, "Built-in tink");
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
        static const char* targets[4] = { "", " (CHIME)", " (SPARKLE)", " (SHINE)" };
        const float a = 0.5f + 0.5f * std::sin ((float) time * 6.0f);
        const auto cr = cardRect();
        const auto lr = cr.reduced (2.0f).removeFromBottom (18.0f);
        g.setColour (skc::bg);
        g.fillRect (lr);
        g.setColour (skc::rust.withAlpha (0.4f + 0.6f * a));
        g.fillEllipse (lr.getX() + 6.0f, lr.getCentreY() - 4.0f, 8.0f, 8.0f);
        g.setColour (skc::text);
        g.setFont (skc::sans (11.0f, true));
        g.drawFittedText ((view.recording ? juce::String ("RECORDING") : juce::String ("ARMED: HIT THE INPUT")) + targets[juce::jlimit (0, 3, view.armSlot)],
                          lr.withTrimmedLeft (20.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
    }

    if (errorAge < 4.0f)
        infoBox (g, { 398.0f, 6.0f, 276.0f, 22.0f }, error, false);
    endClip (g);

    if (dropping)
    {
        g.setColour (skc::alert.withAlpha (0.08f));
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 3.0f);
    }
}

//==============================================================================
void LootMap::armLayer (int slot)
{
    if (watcher.flag)   // right-click or shift-click: back to the built-in sound
    {
        watcher.flag = false;
        forgetSlot (slot);
        lastLoaded = -1;
        return;
    }
    typed.sendCommand (cmdArmChime + slot - 1);
}

void LootMap::layerTexts (int st)
{
    static const char* names[4] = { "", "CHIME", "SPARKLE", "SHINE" };
    for (int i = 1; i <= 3; ++i)
    {
        auto& b = *layerButtons[(size_t) i];
        const bool mine = st != 0 && armSlot() == i;
        const juce::String t = mine ? (st == 2 ? "REC..." : "ARMED") : juce::String (names[i]);
        if (b.getButtonText() != t) b.setButtonText (t);
        b.setToggleState (mine, juce::dontSendNotification);
    }
}

void LootMap::browse()
{
    shot.browse ([safe = juce::Component::SafePointer<LootMap> (this)] (const juce::String& err)
    {
        if (safe != nullptr && err.isNotEmpty()) safe->showError (err);
    });
}

void LootMap::forget() { shot.forget(); repaint(); }

void LootMap::browseSlot (int slot)
{
    shot.browseSlot (slot, [safe = juce::Component::SafePointer<LootMap> (this)] (const juce::String& err)
    {
        if (safe != nullptr && err.isNotEmpty()) safe->showError (err);
    });
}

bool LootMap::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (sk::render::isAudioFile (f)) return true;
    return false;
}

void LootMap::filesDropped (const juce::StringArray& files, int, int)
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

void LootMap::mouseDown (const juce::MouseEvent& e)
{
    if (cardRect().contains (e.position))
    {
        const auto x = cardRect().removeFromRight (18.0f).removeFromTop (18.0f);
        if (shot.hasSound() && x.contains (e.position)) forget();
        else browse();
        return;
    }
    if (lootCard().contains (e.position)) typed.sendCommand (cmdPlay);
}

void LootMap::mouseMove (const juce::MouseEvent& e)
{
    const bool h = cardRect().contains (e.position), l = lootCard().contains (e.position);
    if (h != cardHover || l != lootHover) { cardHover = h; lootHover = l; repaint(); }
    setMouseCursor (h || l ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void LootMap::mouseExit (const juce::MouseEvent&) { cardHover = lootHover = false; repaint(); }

//==============================================================================
LootEditor::LootEditor (LootProcessor& p)
    : Editor (p, { "Lo", "ot", "any short sound becomes loot",
                   "LOOT", "PICKUP AND UI SOUNDS", { "LOOT" }, sk::ui::Emblem::gem, 3, "BOOK II", 2, 4 }),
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
    plate (std::make_unique<Caption> ("KIND"),   { 18, 6, 200, 18 });
    list (pKind, 2, { 14, 24, 208, 104 });                                  // two columns of four: Coin Gem / Level Up Menu / Power-Up Heal / Unlock Error
    plate (std::make_unique<Caption> ("TRIGGER"), { 690, 6, 130, 18 });
    list (pTrigger, 1, { 686, 24, 164, 48 });
    plate (std::make_unique<Caption> ("OWN LAYERS"), { 690, 134, 150, 18 });
    {
        auto gear = std::make_unique<GearButton>();
        gear->setTooltip ("More: Width, headphones (binaural), LFE send, lock randomness and RESEED (another take).");
        gear->onClick = [this] { openExtras(); };
        gearButton = plate (std::move (gear), { 830, 5, 22, 22 });
    }

    // ---- the row of four cards (78 px header and picture, dial = diameter + 46, rows 33, 46 px foot, card 308)
    constexpr int d = 56;
    auto P = [this] (int i) { return typed.getParam (i); };
    auto kc = [this] { return kindLook (kindIndex (typed.getParam (pKind))); };

    wideCard (0, "THE FIND", "what it is worth", [P] (juce::Graphics& g, juce::Rectangle<float> r)
              { const int ra = juce::jlimit (0, 4, juce::roundToInt (P (pRarity))); artFind (g, r, rarityColour (ra), ra, P (pRoot), P (pSpeed)); });
    dial (0, pRarity, "Rarity", d);
    row (0, pRoot, "Root");
    row (0, pSpeed, "Step");

    wideCard (0, "THE BODY", "your sound", [P, kc] (juce::Graphics& g, juce::Rectangle<float> r)
              { const auto l = kc(); artBody (g, r, l.accent, l.second, P (pSeed), P (pSub), P (pRetro)); });
    dial (0, pSeed, "Your Sound", d);
    row (0, pSub, "Thump");
    row (0, pRetro, "8-Bit");

    wideCard (0, "THE GLINT", "chime and shine", [P, kc] (juce::Graphics& g, juce::Rectangle<float> r)
              { const auto l = kc(); artGlint (g, r, l.accent, l.second, P (pSparkle), P (pChime), P (pShimmer)); });
    dial (0, pSparkle, "Sparkle", d);
    row (0, pChime, "Chime");
    row (0, pShimmer, "Shine");

    wideCard (0, "THE SEAL", "what leaves", [P, kc] (juce::Graphics& g, juce::Rectangle<float> r)
              { artSeal (g, r, kc().accent, P (pOutput), P (pDry), P (pCeiling)); });
    dial (0, pOutput, "Loot Level", d);
    row (0, pDry, "Dry Input");
    row (0, pCeiling, "Ceiling");

    finish();
    lastEl = kindIndex (typed.getParam (pKind));
    applyKind (lastEl);
    repaintAll (*this);
}

void LootEditor::openExtras()
{
    if (gearButton == nullptr) return;
    juce::CallOutBox::launchAsynchronously (std::make_unique<ExtrasPanel> (typed), gearButton->getBounds(), this);
}

void LootEditor::tick()
{
    // the window follows the Kind
    const int k = kindIndex (typed.getParam (pKind));
    if (k != lastEl || k != appliedKind())
    {
        lastEl = k;
        applyKind (k);
        repaintAll (*this);
    }
}

void LootEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    labels.add ("KIND");   values.add (fmt (pKind));
    labels.add ("SOUND");  values.add (map.soundLabel().substring (0, 18));
    rightLabel = "RARITY";
    rightValue = fmt (pRarity);
}
