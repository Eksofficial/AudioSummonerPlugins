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
    playButton.setTooltip ("Play the loot now. (ARM: NEXT INPUT HIT, to record your own sound, is on the LAYERS page.)");
    addAndMakeVisible (playButton);
    shot.chip.readyText = "DRAG LOOT TO DAW";
    shot.chip.busyText = "MINTING...";
    addAndMakeVisible (shot.chip);
}

void LootMap::resized()
{
    // one tidy row along the top: the sound card (left), the scroll to drag out, and PLAY in the corner
    const int px = getWidth() - 12 - 96;
    playButton.setBounds (px, 10, 96, 54);
    shot.chip.setBounds (px - 8 - 154, 10, 154, 54);
}

juce::Rectangle<float> LootMap::lootCard() const
{
    return juce::Rectangle<float> (150.0f, 188.0f).withCentre ({ 102.0f, (float) getHeight() * 0.5f + 34.0f });
}

juce::Rectangle<float> LootMap::ladderRect() const
{
    return { 200.0f, 82.0f, (float) getWidth() - 214.0f, (float) getHeight() - 96.0f };
}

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

    // the loot card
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
        g.drawText ((view.recording ? juce::String ("RECORDING") : juce::String ("ARMED: HIT THE INPUT")) + targets[juce::jlimit (0, 3, view.armSlot)],
                    lr.withTrimmedLeft (20.0f), juce::Justification::centredLeft, false);
    }

    if (errorAge < 4.0f)
        infoBox (g, { cardRect().getX(), cardRect().getBottom() + 6.0f, 300.0f, 22.0f }, error, false);
    endClip (g);

    if (dropping)
    {
        g.setColour (skc::alert.withAlpha (0.08f));
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 3.0f);
    }
}

//==============================================================================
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
                   "LOOT", "PICKUP AND UI SOUNDS", { "LOOT", "LAYERS", "OUTPUT" }, sk::ui::Emblem::gem, 2, "BOOK II", 2 }),
      typed (p), map (p)
{
    setMap (map);

    knob (pRarity);
    knob (pSpeed);
    knob (pChime);
    knob (pSparkle);
    knob (pShimmer);

    // LOOT: what it is, how it is tuned, how it is played, and a way to get another take
    heading (0, "KIND");
    choices (0, pKind, 4);
    // (Rarity, Speed, Chime, Sparkle and Shine live on the big knobs only)
    note (0, "Kind is what the pickup is. The big knobs under the map set how rare it feels (Rarity), how fast it plays (Speed), and how much "
             "Chime, Sparkle and Shimmer are in it.", 4);
    heading (0, "TUNING");
    row (0, pRoot);
    heading (0, "TRIGGER");
    choices (0, pTrigger, 2);
    button (0, "PLAY", [this] { typed.sendCommand (cmdPlay); });
    heading (0, "ANOTHER TAKE");
    row (0, pSeed);
    button (0, "RESEED", [this] { typed.reroll(); });

    // LAYERS: the extra layers, and your own sounds
    heading (1, "EXTRA LAYERS");
    row (1, pSub);
    row (1, pRetro);
    note (1, "Sub adds a low thump under the pickup. Retro turns it into an 8-bit chirp.", 2);
    heading (1, "YOUR SOUND");
    button (1, "LOAD SOUND...", [this] { map.browse(); });
    armPageButton = button (1, "ARM: NEXT INPUT HIT", [this] { typed.sendCommand (cmdArm); });
    armPageButton->setTooltip ("Arm, then hit the input: that hit is recorded as your sound. Click again to cancel. (Off while Lock Randomness is on.)");
    button (1, "USE THE BUILT-IN TINK", [this] { map.forget(); });
    heading (1, "YOUR OWN LAYERS");
    static const char* armNames[4] = { "", "ARM: CHIME", "ARM: SPARKLE", "ARM: SHINE" };
    for (int i = 1; i <= 3; ++i)
    {
        layerButtons[(size_t) i] = button (1, armNames[i], [this, i] { armLayer (i); });
        layerButtons[(size_t) i]->addMouseListener (&watcher, false);
        layerButtons[(size_t) i]->setTooltip ("Arm, then hit the input: that hit is recorded and replaces this layer's built-in sound. "
                                              "Click again to cancel. Right-click (or shift-click) goes back to the built-in sound.");
    }

    heading (2, "OUTPUT");
    row (2, pWidth);
    row (2, pDry);
    row (2, pOutput);
    row (2, pCeiling);
    outputSection (2);

    finish();
    lastEl = kindIndex (typed.getParam (pKind));
    applyKind (lastEl);
    repaintAll (*this);
}

void LootEditor::armLayer (int slot)
{
    if (watcher.flag)   // right-click or shift-click: back to the built-in sound
    {
        watcher.flag = false;
        map.forgetSlot (slot);
        lastLoaded = -1;
        return;
    }
    typed.sendCommand (cmdArmChime + slot - 1);
}

void LootEditor::layerTexts (int st)
{
    static const char* names[4] = { "", "CHIME", "SPARKLE", "SHINE" };
    for (int i = 1; i <= 3; ++i)
    {
        const bool mine = st != 0 && map.armSlot() == i;
        juce::String t;
        if (mine) t = st == 2 ? "RECORDING..." : "ARMED, PLAY A SOUND";
        else if (map.slotLoaded (i))
        {
            const auto n = map.slotName (i);
            t = juce::String (names[i]) + ": " + (n.isNotEmpty() && n != "Recorded" ? n.toUpperCase().substring (0, 18) : juce::String ("RECORDED"));
        }
        else t = juce::String ("ARM: ") + names[i];
        if (layerButtons[(size_t) i]->getButtonText() != t) layerButtons[(size_t) i]->setButtonText (t);
        layerButtons[(size_t) i]->setToggleState (mine, juce::dontSendNotification);
    }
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
    const int st = map.armState();
    const int slot = map.armSlot();
    int loaded = 0;
    for (int i = 0; i < 4; ++i) loaded |= (map.slotLoaded (i) ? 1 : 0) << i;
    if (st != lastArm || slot != lastArmSlot || loaded != lastLoaded)
    {
        lastArm = st; lastArmSlot = slot; lastLoaded = loaded;
        const bool main = st != 0 && slot == 0;
        armPageButton->setButtonText (st != 0 && main ? (st == 2 ? "RECORDING..." : "ARMED... CLICK TO CANCEL") : "ARM: NEXT INPUT HIT");
        armPageButton->setToggleState (main, juce::dontSendNotification);
    }
    layerTexts (st);
}

void LootEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    labels.add ("KIND");   values.add (fmt (pKind));
    labels.add ("SOUND");  values.add (map.soundLabel().substring (0, 18));
    rightLabel = "RARITY";
    rightValue = fmt (pRarity);
}
