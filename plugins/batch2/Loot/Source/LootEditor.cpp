#include "LootEditor.h"
#include <algorithm>
#include <cmath>

using namespace lot;

// Loot 2.0: a Rite (it was a wide Hand). Nothing it could do is gone: the sound card's load / forget / drop are on the SOUND
// button and the stage, the three layer recorders and RESET LAYERS are on LAYERS, ARM INPUT, PLAY, the scroll to drag
// the result out, Trigger, Dry Input, Width and Ceiling (the gear), RESEED, binaural, LFE send and lock. What changed is the look and
// that the plate's note ladder is a compact row under the card. Syntax-checked only (no JUCE here); not seen in a build yet.

namespace
{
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

    juce::Colour rarityColour (int r)
    {
        const juce::Colour c[6] = { juce::Colour (0xffb9b4aa), juce::Colour (0xff62d36e), juce::Colour (0xff4f9dff),
                                    juce::Colour (0xffb763ff), juce::Colour (0xffffa63a), juce::Colour (0xffff4d66) };
        return c[juce::jlimit (0, 5, r)];
    }

    // a thin red-ish and cyan-ish ghost either side of a stroke: a cheap chromatic aberration
    const juce::Colour kWarmGhost (0xffff4d66), kCoolGhost (0xff35d2ff);
    constexpr float kGhostA = 0.2f;

    // the mark beside the title: a faceted gem
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        juce::Path p;
        p.startNewSubPath (r.getX() + 2.0f, r.getY() + 5.0f);
        p.lineTo (r.getCentreX() - 3.0f, r.getY() + 1.0f); p.lineTo (r.getCentreX() + 3.0f, r.getY() + 1.0f);
        p.lineTo (r.getRight() - 2.0f, r.getY() + 5.0f); p.lineTo (r.getCentreX(), r.getBottom() - 1.0f); p.closeSubPath();
        g.strokePath (p, juce::PathStrokeType (1.5f));
        g.drawLine (r.getX() + 2.0f, r.getY() + 5.0f, r.getRight() - 2.0f, r.getY() + 5.0f, 1.0f);
    }

    const char* const kAbout =
        "Loot turns any short sound into a pickup, a level-up, a menu blip, a power-up, a heal, an unlock or an error. It plays your sound (or a built-in tink) up a pattern of notes, with a chime, sparkle and shine layered on, a thump under it, and an 8-bit mode.\n\n"
        "The card in the ring shows what it is: the Kind (what the sound is for) sets the pattern and the colour of the whole window, the Rarity (Common to Mythic) sets how far the pattern goes and how big it gets, and Legendary and Mythic land on a chord. Under it the notes light up as they play. Click the card to hear it.\n\n"
        "The dials: Root (the key), Step (the time between notes), Your Sound (how much of your own sound), Thump, 8-Bit, and the three layers Chime, Sparkle and Shine, then Loot Level.\n\n"
        "Buttons: PLAY, ARM (arm the input, then hit your input: that hit is recorded as your sound), SOUND (load a sound file, or go back to the built-in tink; you can also drop a file on the card), and LAYERS (record or load your own chime, sparkle and shine, or reset them to the built-in ones). The scroll on the right is the finished loot: drag it into your DAW or game project.\n\n"
        "In the gear: Rarity blend (between two rarities), Flavour (what has touched the loot) and Flavour amount, Trigger (the Play button, or each hit on the input), Dry Input, Width, Ceiling, RESEED (another take), headphones and the lock.";

    //==========================================================================
    void drawKindIcon (juce::Graphics& g, int kind, juce::Rectangle<float> r, juce::Colour c)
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
            {
                juce::Path p;
                p.startNewSubPath (ctr.x - s * 0.7f, ctr.y - s * 0.2f); p.lineTo (ctr.x - s * 0.4f, ctr.y - s * 0.7f);
                p.lineTo (ctr.x + s * 0.4f, ctr.y - s * 0.7f); p.lineTo (ctr.x + s * 0.7f, ctr.y - s * 0.2f);
                p.lineTo (ctr.x, ctr.y + s * 0.8f); p.closeSubPath();
                g.fillPath (p);
                g.setColour (c.darker (0.6f));
                g.drawLine (ctr.x - s * 0.7f, ctr.y - s * 0.2f, ctr.x + s * 0.7f, ctr.y - s * 0.2f, 1.6f);
                g.drawLine (ctr.x - s * 0.2f, ctr.y - s * 0.7f, ctr.x - s * 0.35f, ctr.y - s * 0.2f, 1.2f);
                g.drawLine (ctr.x + s * 0.2f, ctr.y - s * 0.7f, ctr.x + s * 0.35f, ctr.y - s * 0.2f, 1.2f);
                break;
            }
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

    // LAYERS: the three recorders of the old plate (arm one, load one, forget one, reset them all), in a call-out
    class LayersPanel : public juce::Component, private juce::Timer
    {
    public:
        explicit LayersPanel (LootStage& s) : stage (&s)
        {
            static const char* names[4] = { "", "Chime", "Sparkle", "Shine" };
            for (int i = 1; i <= 3; ++i)
            {
                arm[(size_t) i] = std::make_unique<sk::rite::RiteButton> ("ARM");
                load[(size_t) i] = std::make_unique<sk::rite::RiteButton> ("LOAD...");
                forgetB[(size_t) i] = std::make_unique<sk::rite::RiteButton> ("BUILT-IN");
                arm[(size_t) i]->setTooltip (juce::String ("Arm, then hit the input: that hit is recorded and replaces the ") + juce::String (names[i]).toLowerCase() + " layer's built-in sound. Click again to cancel.");
                load[(size_t) i]->setTooltip ("Load a sound file as this layer.");
                forgetB[(size_t) i]->setTooltip ("Go back to the layer's built-in sound.");
                arm[(size_t) i]->onClick = [this, i] { if (stage != nullptr) stage->armLayer (i); };
                load[(size_t) i]->onClick = [this, i] { if (stage != nullptr) stage->browseSlot (i); };
                forgetB[(size_t) i]->onClick = [this, i] { if (stage != nullptr) stage->forgetSlot (i); };
                for (auto* b : { arm[(size_t) i].get(), load[(size_t) i].get(), forgetB[(size_t) i].get() }) addAndMakeVisible (b);
            }
            reset.setButtonText ("RESET ALL LAYERS");
            reset.setTooltip ("Remove the sounds you recorded or loaded into the Chime, Sparkle and Shine layers and go back to their built-in sounds.");
            reset.onClick = [this] { if (stage != nullptr) for (int i = 1; i <= 3; ++i) stage->forgetSlot (i); };
            addAndMakeVisible (reset);
            setSize (400, 16 + 3 * 40 + 8 + 30 + 12);
            timerCallback();
            startTimerHz (5);
        }
        void resized() override
        {
            int y = 16;
            for (int i = 1; i <= 3; ++i)
            {
                arm[(size_t) i]->setBounds (112, y, 80, 28);
                load[(size_t) i]->setBounds (198, y, 90, 28);
                forgetB[(size_t) i]->setBounds (294, y, 96, 28);
                y += 40;
            }
            reset.setBounds (10, y + 8, getWidth() - 20, 28);
        }
        void paint (juce::Graphics& g) override
        {
            const auto& P = sk::rite::pal();
            g.fillAll (P.bg);
            static const char* names[4] = { "", "CHIME", "SPARKLE", "SHINE" };
            for (int i = 1; i <= 3; ++i)
            {
                const bool own = stage != nullptr && stage->slotLoaded (i);
                g.setColour (own ? P.accent : P.line);
                juce::Path d;
                const float cx = 20.0f, cy = 16.0f + (float) (i - 1) * 40.0f + 14.0f;
                d.addQuadrilateral (cx, cy - 5.0f, cx + 4.0f, cy, cx, cy + 5.0f, cx - 4.0f, cy);
                if (own) g.fillPath (d); else g.strokePath (d, juce::PathStrokeType (1.0f));
                g.setColour (P.ink);
                g.setFont (sk::rite::cinzel (12.0f));
                g.drawText (names[i], 30, 16 + (i - 1) * 40, 78, 28, juce::Justification::centredLeft, false);
            }
        }

    private:
        void timerCallback() override
        {
            if (stage == nullptr) return;
            const int st = stage->armState(), slot = stage->armSlot();
            bool any = false;
            for (int i = 1; i <= 3; ++i)
            {
                const bool mine = st != 0 && slot == i;
                arm[(size_t) i]->setButtonText (mine ? (st == 2 ? "REC..." : "ARMED") : "ARM");
                arm[(size_t) i]->setToggleState (mine, juce::dontSendNotification);
                forgetB[(size_t) i]->setEnabled (stage->slotLoaded (i));
                any = any || stage->slotLoaded (i);
            }
            reset.setEnabled (any);
            repaint();
        }
        juce::Component::SafePointer<LootStage> stage;
        std::array<std::unique_ptr<sk::rite::RiteButton>, 4> arm, load, forgetB;
        sk::rite::RiteButton reset { "RESET ALL LAYERS" };
    };
}

juce::AudioProcessorEditor* LootTraits::createEditor (sk::SkProcessorBase& p)
{
    return sk::rite::makeEditor<LootEditor> (static_cast<LootProcessor&> (p));
}

//==============================================================================
LootStage::LootStage (LootProcessor& p)
    : Stage (p), typed (p),
      shot (p, "Loot", cmdPlay, Dsp::kMaxSeconds, [] (std::vector<float>& v) { v[(size_t) pDry] = 0.0f; v[(size_t) pTrigger] = 0.0f; })
{
}

void LootStage::browse()
{
    shot.browse ([safe = juce::Component::SafePointer<LootStage> (this)] (const juce::String& err)
    {
        if (safe != nullptr && err.isNotEmpty()) safe->showError (err);
    });
}

void LootStage::forget() { shot.forget(); repaint(); }

void LootStage::browseSlot (int slot)
{
    shot.browseSlot (slot, [safe = juce::Component::SafePointer<LootStage> (this)] (const juce::String& err)
    {
        if (safe != nullptr && err.isNotEmpty()) safe->showError (err);
    });
}

void LootStage::armLayer (int slot) { typed.sendCommand (cmdArmChime + slot - 1); }

bool LootStage::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (sk::render::isAudioFile (f)) return true;
    return false;
}

void LootStage::filesDropped (const juce::StringArray& files, int, int)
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

void LootStage::stageDown (juce::Point<float> p, const juce::MouseEvent&)
{
    if (cardRect().contains (p)) typed.sendCommand (cmdPlay);
}

void LootStage::update (float dt)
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
    errorAge += dt;

    if (view.playCount != lastPlay) { lastPlay = view.playCount; burst = 1.0f; }
    burst *= 0.92f;

    // sparkles fly off the card while it plays
    const auto card = cardRect();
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

void LootStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    const auto& P = screenOrPal();   // (light mode: the loot card is a dark screen on the paper)
    // the rarity it plays: the knob moved by Rarity blend, rounded as the engine rounds it (the notes change halfway)
    const double rarityF = juce::jlimit (0.0, 5.0, (double) std::lround (param (pRarity)) + param (pRarityBlend) / 100.0);
    const int kind = kindIndex (param (pKind)), rarity = juce::jlimit (0, 5, (int) std::lround (rarityF));
    const auto rc = rarityColour (rarity);
    const auto card = cardRect();

    glow (g, card.getCentre(), card.getWidth() * (1.2f + 0.5f * burst), rc, 0.08f + 0.35f * burst + 0.06f * (float) rarity);
    g.setColour (P.panel);
    g.fillRoundedRectangle (card, 8.0f);
    for (int sgn : { -1, 1 })
    {
        g.setColour ((sgn < 0 ? kWarmGhost : kCoolGhost).withAlpha (kGhostA));
        g.drawRoundedRectangle (card.reduced (1.0f).translated ((float) sgn, 0.0f), 8.0f, 2.0f + (float) rarity * 0.4f);
    }
    g.setColour (rc.withAlpha (cardHover ? 1.0f : 0.85f));
    g.drawRoundedRectangle (card.reduced (1.0f), 8.0f, 2.0f + (float) rarity * 0.4f);
    g.drawRoundedRectangle (card.reduced (6.0f), 5.0f, 0.8f);
    const auto iconR = juce::Rectangle<float> (56.0f, 56.0f).withCentre ({ card.getCentreX(), card.getY() + 52.0f });
    drawKindIcon (g, kind, iconR.translated (-1.0f, 0.0f), kWarmGhost.withAlpha (kGhostA));
    drawKindIcon (g, kind, iconR.translated (1.0f, 0.0f), kCoolGhost.withAlpha (kGhostA));
    drawKindIcon (g, kind, iconR, rc);
    g.setColour (P.ink);
    g.setFont (cinzel (13.0f));
    g.drawText (juce::String (kKinds[kind]).toUpperCase(), card.withTrimmedTop (92.0f).withHeight (18.0f), juce::Justification::centred, false);
    g.setColour (rc);
    g.setFont (mono (9.0f));
    g.drawText (juce::String (kRarities[rarity]).toUpperCase(), card.withTrimmedTop (112.0f).withHeight (13.0f), juce::Justification::centred, false);
    g.setColour (P.dim);
    g.setFont (mono (8.0f));
    g.drawText ("click to play", card.withTrimmedTop (136.0f).withHeight (13.0f), juce::Justification::centred, false);

    // the notes it will climb, lit as it plays (a compact ladder under the card)
    {
        const juce::Rectangle<float> lr (172.0f, 274.0f, 176.0f, 40.0f);
        std::array<float, Dsp::MAXN> notes {};
        bool chord = false;
        const int n = Dsp::pattern (kind, juce::jmin (4, rarity), notes, chord);
        float lo = 0.0f, hi = 12.0f;
        for (int i = 0; i < n; ++i) { lo = juce::jmin (lo, notes[(size_t) i]); hi = juce::jmax (hi, notes[(size_t) i]); }
        auto pos = [&] (int i)
        {
            const float x = lr.getX() + 8.0f + (lr.getWidth() - 16.0f) * (n + (chord ? 1 : 0) > 1 ? (float) i / (float) (n - (chord ? 0 : 1)) : 0.5f);
            const float y = lr.getY() + 6.0f + (lr.getHeight() - 14.0f) * (1.0f - (notes[(size_t) juce::jmin (i, n - 1)] - lo) / juce::jmax (1.0f, hi - lo));
            return juce::Point<float> (x, y);
        };
        juce::Path climb;
        for (int i = 0; i < n; ++i) { const auto p = pos (i); if (i == 0) climb.startNewSubPath (p); else climb.lineTo (p); }
        g.setColour (rc.withAlpha (0.35f));
        g.strokePath (climb, juce::PathStrokeType (1.2f));
        for (int i = 0; i < n; ++i)
        {
            const auto p = pos (i);
            const bool lit = view.active && i <= view.current;
            const float r = lit ? 5.5f : 4.0f;
            if (lit) glow (g, p, 14.0f, rc, 0.5f);
            juce::Path d;
            d.addQuadrilateral (p.x, p.y - r, p.x + r * 0.8f, p.y, p.x, p.y + r, p.x - r * 0.8f, p.y);
            g.setColour (lit ? rc : P.panel.brighter (0.3f));
            g.fillPath (d);
            g.setColour (rc);
            g.strokePath (d, juce::PathStrokeType (1.0f));
        }
        if (chord)
        {
            const auto p = pos (n);
            const bool lit = view.active && view.current >= n;
            for (int k = 0; k < 3; ++k)
            {
                g.setColour (lit ? rc : rc.withAlpha (0.4f));
                g.fillEllipse (p.x - 3.5f, p.y + (float) (k - 1) * 8.0f - 3.5f, 7.0f, 7.0f);
            }
        }
    }

    // sparkles
    for (auto& s : sparks)
        if (s.life > 0.0f)
            grimoire::star (g, s.x, s.y, 2.0f + 3.0f * s.life, rc.brighter (0.4f).withAlpha (s.life));

    if (view.armed || view.recording)
    {
        static const char* targets[4] = { "", " (CHIME)", " (SPARKLE)", " (SHINE)" };
        const float a = 0.5f + 0.5f * std::sin ((float) time * 6.0f);
        const juce::Rectangle<float> lr (160.0f, 322.0f, 200.0f, 18.0f);
        g.setColour (P.accent.withAlpha (0.4f + 0.6f * a));
        g.fillEllipse (lr.getX(), lr.getCentreY() - 4.0f, 8.0f, 8.0f);
        g.setColour (P.ink);
        g.setFont (mono (9.5f));
        g.drawText ((view.recording ? juce::String ("RECORDING") : juce::String ("ARMED: HIT THE INPUT")) + targets[juce::jlimit (0, 3, view.armSlot)],
                    lr.withTrimmedLeft (14.0f), juce::Justification::centredLeft, false);
    }
    if (dropping)
    {
        g.setColour (P.accent.withAlpha (0.12f));
        g.fillRoundedRectangle (card.expanded (20.0f), 10.0f);
    }
}

//==============================================================================
LootEditor::LootEditor (LootProcessor& p)
    : Editor (p, { "Loot", kAbout, drawMark }), typed (p), stage (p)
{
    setStage (stage);
    applyLook (kindIndex (p.getParam (pKind)));
    enableLightMode ([this] { applyLook (lastKind); });   // the Light mode row, first in the settings

    // eleven dials round the ring, clockwise from the top
    static const struct { int param; const char* label; } d[11] = {
        { pKind, "Kind" }, { pRarity, "Rarity" }, { pRoot, "Root" }, { pSpeed, "Step" }, { pSeed, "Your Sound" }, { pSub, "Thump" },
        { pRetro, "8-Bit" }, { pChime, "Chime" }, { pSparkle, "Sparkle" }, { pShimmer, "Shine" }, { pOutput, "Loot Level" } };
    for (int i = 0; i < 11; ++i) node (d[i].param, d[i].label, (360.0f / 11.0f) * (float) i);

    button ("PLAY", [this] { typed.sendCommand (cmdPlay); })->setTooltip ("Play the loot now (or click the card).");
    armButton = button ("ARM", [this] { typed.sendCommand (cmdArm); });
    armButton->setTooltip ("Arm, then hit the input: that hit is recorded as your sound. Click again to cancel. (Off while Lock Randomness is on.)");
    soundButton = button ("SOUND", [this] { soundMenu(); });
    soundButton->setTooltip ("Load a sound file as your sound (or drop one on the card), or go back to the built-in tink.");
    layersButton = button ("LAYERS", [this] { openLayers(); });
    layersButton->setTooltip ("Record or load your own chime, sparkle and shine layers, or go back to the built-in sounds.");

    drag.readyText = "DRAG LOOT TO DAW";
    drag.busyText = "MINTING...";
    drag.files = [this] { std::vector<juce::File> v; const auto f = stage.oneShot().latestRender(); if (f != juce::File()) v.push_back (f); return v; };
    drag.busy = [this] { return stage.oneShot().renderBusy(); };
    drag.onDragged = [this] (const std::vector<juce::File>& fs) { for (auto& f : fs) stage.oneShot().keepRender (f); };
    drag.setTooltip ("The finished loot, as a file: drag it onto a track in your DAW or into your game project.");
    setDragSet (drag);

    // the gear: what the old window kept off the plate
    setting (pRarityBlend, "Rarity blend");
    setting (pFlavour, "Flavour");
    setting (pFlavourAmt, "Flavour amount");
    setting (pTrigger, "Trigger");
    setting (pDry, "Dry input");
    setting (pWidth, "Width");
    setting (pCeiling, "Ceiling");
    settingButton ("RESEED", [this] { typed.reroll(); })->setTooltip ("Roll another take: new random grains and flutter for the loot.");
    outputSettings();
}

void LootEditor::applyLook (int kind)
{
    lastKind = kind;
    const auto l = kindLook (kind);
    auto& P = sk::rite::pal();
    P.bg = grimoire::col::bg;
    P.panel = juce::Colour (0xff17120c);
    P.line = l.accent.withMultipliedBrightness (0.35f);
    P.ink = juce::Colour (0xfff5ecd8);
    P.dim = juce::Colour (0xffa3957a);
    P.accent = l.accent;
    P.accent2 = l.hi;
    P.glow = l.accent;
    sk::rite::applyLight();   // light mode (SkLight.h), if the person has it on
}

void LootEditor::soundMenu()
{
    juce::PopupMenu m;
    m.addItem (3, stage.hasSound() ? "Your sound: " + stage.soundLabel() : juce::String ("Your sound: the built-in tink"), false);
    m.addSeparator();
    m.addItem (1, "Load a sound file...");
    m.addItem (2, "Use the built-in tink", stage.hasSound());
    m.setLookAndFeel (&getLookAndFeel());   // the menu takes the window's look (a menu has none of its own)
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (soundButton),
                     [safe = juce::Component::SafePointer<LootEditor> (this)] (int id)
                     {
                         if (safe == nullptr) return;
                         if (id == 1) safe->stage.browse();
                         else if (id == 2) safe->stage.forget();
                     });
}

void LootEditor::openLayers()
{
    if (layersButton == nullptr) return;
    juce::CallOutBox::launchAsynchronously (std::make_unique<LayersPanel> (stage), layersButton->getScreenBounds(), nullptr);
}

void LootEditor::tick()
{
    const int k = kindIndex (typed.getParam (pKind));
    if (k != lastKind) { applyLook (k); repaint(); for (auto* c : getChildren()) c->repaint(); }

    // the ARM INPUT button follows the capture
    const int st = stage.armState(), slot = stage.armSlot();
    int loaded = 0;
    for (int i = 0; i < 4; ++i) loaded |= (stage.slotLoaded (i) ? 1 : 0) << i;
    if (st != lastArm || slot != lastSlot || loaded != lastLoaded)
    {
        lastArm = st; lastSlot = slot; lastLoaded = loaded;
        const bool mainArm = st != 0 && slot == 0;
        if (armButton != nullptr)
        {
            armButton->setButtonText (mainArm ? (st == 2 ? "RECORDING" : "DISARM") : "ARM");
            armButton->setToggleState (mainArm, juce::dontSendNotification);
        }
        if (layersButton != nullptr)
        {
            const bool own = (loaded & 14) != 0 || (st != 0 && slot > 0);
            layersButton->setToggleState (own, juce::dontSendNotification);   // lit while a layer holds your own sound or is recording
        }
    }
}

void LootEditor::status (juce::String& s)
{
    const auto e = stage.errorText();
    if (e.isNotEmpty()) { s = e; return; }
    s = "Sound: " + stage.soundLabel() + "   .   click the card to hear it, or drop a sound on it";
}
