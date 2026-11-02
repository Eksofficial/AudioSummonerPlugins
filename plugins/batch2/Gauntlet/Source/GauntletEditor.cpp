#include "GauntletEditor.h"

using namespace gnt;

namespace
{
    void gauntletPalette()
    {
        // Classic: the void, ash and a violet rune-light, with blood for danger
        skc::classic() = { juce::Colour (0xff07060a), juce::Colour (0xff100d15), juce::Colour (0xff0b0910), juce::Colour (0xff2a2433),
                           juce::Colour (0xff3a3245), juce::Colour (0xffb9b0c4), juce::Colour (0xff6e6680), juce::Colour (0xff9b7bff),
                           juce::Colour (0xffb9b0c4), juce::Colour (0xffc4142b), juce::Colour (0xff1c1626), juce::Colour (0xffe6e0f0),
                           juce::Colour (0xffff4d2e), juce::Colour (0xff100d15), juce::Colour (0xff2a2140) };
        // Grimoire: this plugin's own colour, a dim violet
        skc::grimoireAccent() = { juce::Colour (0xff8e74d9), juce::Colour (0xffb39cf0), juce::Colour (0xffc9a46a), juce::Colour (0xff17101f) };
    }

    // Line glyphs of each ritual for the cartridges.
    void gameIcon (juce::Graphics& g, int game, juce::Point<float> c, float s, float)
    {
        using namespace gk;
        const auto col = skc::brass;
        g.setColour (col);
        switch (game)
        {
            case gameRicochet:   // a circle and a struck spark
                g.drawEllipse (c.x - s * 0.45f, c.y - s * 0.45f, s * 0.9f, s * 0.9f, 1.2f);
                g.drawLine (c.x, c.y, c.x + s * 0.32f, c.y - s * 0.32f, 1.0f);
                g.fillRect (c.x + s * 0.28f, c.y - s * 0.36f, 3.0f, 3.0f);
                break;
            case gameFishing:    // the well and two eyes in it
                g.drawLine (c.x - s * 0.3f, c.y - s * 0.45f, c.x - s * 0.3f, c.y + s * 0.45f, 1.2f);
                g.drawLine (c.x + s * 0.3f, c.y - s * 0.45f, c.x + s * 0.3f, c.y + s * 0.45f, 1.2f);
                g.setColour (skc::rust.brighter (0.3f));
                g.fillEllipse (c.x - s * 0.17f, c.y + s * 0.15f, s * 0.12f, s * 0.06f);
                g.fillEllipse (c.x + s * 0.05f, c.y + s * 0.15f, s * 0.12f, s * 0.06f);
                break;
            case gameCauldron:   // the bowl and its flames
            {
                juce::Path bowl;
                bowl.addCentredArc (c.x, c.y, s * 0.4f, s * 0.28f, 0.0f, pi * 0.5f, pi * 1.5f, true);
                g.strokePath (bowl, juce::PathStrokeType (1.2f));
                g.drawLine (c.x - s * 0.4f, c.y, c.x + s * 0.4f, c.y, 1.2f);
                for (int k = -1; k <= 1; ++k) g.drawLine (c.x + (float) k * s * 0.18f, c.y - 2.0f, c.x + (float) k * s * 0.14f, c.y - s * (0.3f + 0.12f * (float) (1 - std::abs (k))), 1.0f);
                break;
            }
            case gameDice:       // two bones
            {
                g.drawRect (juce::Rectangle<float> (c.x - s * 0.42f, c.y - s * 0.1f, s * 0.36f, s * 0.36f), 1.2f);
                g.drawRect (juce::Rectangle<float> (c.x + s * 0.02f, c.y - s * 0.3f, s * 0.36f, s * 0.36f), 1.2f);
                g.fillRect (c.x - s * 0.26f, c.y + s * 0.06f, 2.5f, 2.5f);
                g.fillRect (c.x + s * 0.12f, c.y - s * 0.2f, 2.5f, 2.5f);
                g.fillRect (c.x + s * 0.24f, c.y - s * 0.08f, 2.5f, 2.5f);
                break;
            }
            case gameRune:       // the rune: a star in a ring
            {
                g.setColour (skc::rust.brighter (0.2f));
                g.drawEllipse (c.x - s * 0.45f, c.y - s * 0.45f, s * 0.9f, s * 0.9f, 1.2f);
                juce::Path star;
                for (int k = 0; k <= 7; ++k)
                {
                    const float a = (float) (k * 3 % 7) * twoPi / 7.0f - pi * 0.5f;
                    const juce::Point<float> q (c.x + std::cos (a) * s * 0.36f, c.y + std::sin (a) * s * 0.36f);
                    if (k == 0) star.startNewSubPath (q); else star.lineTo (q);
                }
                g.strokePath (star, juce::PathStrokeType (1.0f));
                break;
            }
            default:
                g.setColour (skc::dim.withAlpha (0.5f));
                g.drawLine (c.x - s * 0.3f, c.y, c.x + s * 0.3f, c.y, 1.0f);
                break;
        }
    }
}

juce::AudioProcessorEditor* GauntletTraits::createEditor (sk::SkProcessorBase& p)
{
    gauntletPalette();
    return sk::ui::makeEditor<GauntletEditor> (static_cast<GauntletProcessor&> (p));
}

//==============================================================================
GauntletMap::GauntletMap (GauntletProcessor& p)
    : MapBase (p), typed (p), host { p, view, haveView }
{
    wisp    = std::make_unique<gk::WispCircle> (host);
    well    = std::make_unique<gk::DrownedWell> (host);
    brazier = std::make_unique<gk::Brazier> (host);
    bones   = std::make_unique<gk::BoneCasting> (host);
    rune    = std::make_unique<gk::HungeringRune> (host);
    for (int s = 0; s < 4; ++s)
        if ((int) std::lround (param (pSlot1 + s)) != gameOff) { focus = s; break; }
    setWantsKeyboardFocus (true);
    lastMs = juce::Time::getMillisecondCounterHiRes();
    startTimerHz (60);
}

GauntletMap::~GauntletMap()
{
    if (auto* g = game()) g->rest();
}

int GauntletMap::focusedGame() const { return juce::jlimit (0, numGames - 1, (int) std::lround (param (pSlot1 + focus))); }

gk::Game* GauntletMap::game() const
{
    switch (focusedGame())
    {
        case gameRicochet: return wisp.get();
        case gameFishing:  return well.get();
        case gameCauldron: return brazier.get();
        case gameDice:     return bones.get();
        case gameRune:     return rune.get();
        default:           return nullptr;
    }
}

void GauntletMap::setFocus (int slot)
{
    if (slot == focus) return;
    if (auto* g = game()) g->rest();
    focus = juce::jlimit (0, 3, slot);
    repaint();
}

juce::String GauntletMap::scoreLine() const
{
    if (auto* g = game()) return g->status();
    return {};
}

void GauntletMap::tick()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    const float dt = (float) juce::jlimit (0.0, 0.05, (now - lastMs) * 0.001);
    lastMs = now;
    haveView = typed.copyView (view) || haveView;

    // the slot's game changed (preset, automation): the old one stops playing
    const int gm = focusedGame();
    if (gm != lastGame)
    {
        if (lastGame == gameRicochet) wisp->rest();
        if (lastGame == gameFishing) well->rest();
        if (lastGame == gameCauldron) brazier->rest();
        if (lastGame == gameDice) bones->rest();
        if (lastGame == gameRune) rune->rest();
        lastGame = gm;
        if (onGameShown) onGameShown (gm);
    }

    if (auto* g = game())
    {
        g->update (dt);
        const auto h = g->hint();
        if (h != hintShown && h.isNotEmpty()) { hintShown = h; hintAlpha = 1.0f; }
        hintAlpha = gk::approach (hintAlpha, g->hint().isEmpty() ? 0.0f : 1.0f, 6.0f, dt);
    }
}

void GauntletMap::paint (juce::Graphics& g)
{
    beginClip (g);
    const auto b = getLocalBounds().toFloat();
    auto* gm = game();

    // header: the game's name and its score
    g.setColour (skc::brass);
    g.setFont (gk::titleFont (19.0f));
    const juce::String title = gm != nullptr ? gm->title() : juce::String ("An Empty Slot");
    g.drawText (title, juce::Rectangle<float> (16.0f, 9.0f, 260.0f, 24.0f), juce::Justification::centredLeft, false);
    g.setColour (skc::dim);
    g.setFont (gk::italicFont (13.5f));
    g.drawText (juce::String ("slot ") + juce::String (focus + 1),
                juce::Rectangle<float> (16.0f + juce::GlyphArrangement::getStringWidth (gk::titleFont (19.0f), title) + 10.0f, 11.0f, 200.0f, 22.0f),
                juce::Justification::centredLeft, false);
    if (gm != nullptr)
    {
        g.setColour (skc::text);
        g.setFont (gk::bodyFont (12.5f));
        g.drawText (gm->status(), juce::Rectangle<float> (b.getRight() - 290.0f, 10.0f, 274.0f, 22.0f), juce::Justification::centredRight, false);
    }

    // the field
    const juce::Rectangle<float> field (fieldX, fieldY, gk::Game::W, gk::Game::H);
    {
        juce::Path clip;
        clip.addRoundedRectangle (field, 4.0f);
        g.saveState();
        g.reduceClipRegion (clip);
        g.addTransform (juce::AffineTransform::translation (fieldX, fieldY));
        {
            // Warband's dark map: a faint grid
            g.setColour (skc::brass.withAlpha (0.035f));
            for (float x = 0.0f; x < gk::Game::W; x += 26.0f) g.fillRect (x, 0.0f, 1.0f, gk::Game::H);
            for (float y = 0.0f; y < gk::Game::H; y += 26.0f) g.fillRect (0.0f, y, gk::Game::W, 1.0f);
        }
        if (gm != nullptr) gm->paint (g);
        else
        {
            g.setColour (skc::panel);
            g.fillRect (juce::Rectangle<float> (0.0f, 0.0f, gk::Game::W, gk::Game::H));
            g.setColour (skc::dim);
            g.setFont (gk::italicFont (16.0f));
            g.drawText ("This slot is empty. Choose a ritual for it with the arrow below.",
                        juce::Rectangle<float> (0.0f, 160.0f, gk::Game::W, 24.0f), juce::Justification::centred, false);
        }
        // the hint
        if (hintAlpha > 0.02f && hintShown.isNotEmpty())
        {
            const auto f = gk::italicFont (14.0f);
            const float w = juce::GlyphArrangement::getStringWidth (f, hintShown) + 28.0f;
            const juce::Rectangle<float> pill ((gk::Game::W - w) * 0.5f, gk::Game::H - 28.0f, w, 20.0f);
            g.setColour (skc::bg.withAlpha (0.8f * hintAlpha));
            g.fillRect (pill);
            g.setColour (skc::border.withAlpha (hintAlpha));
            g.drawRect (pill, 1.0f);
            g.setColour (skc::dim.withAlpha (hintAlpha));
            g.setFont (f);
            g.drawText (hintShown, pill, juce::Justification::centred, false);
        }
        g.restoreState();
        g.setColour (skc::border);
        g.drawRoundedRectangle (field.reduced (0.5f), 4.0f, 1.0f);
    }
    endClip (g);
}

void GauntletMap::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    if (auto* g = game())
    {
        g->mouseIsDown = ! e.mods.isPopupMenu();
        g->mouse = toField (e.position);
        g->down (toField (e.position), e.mods);
    }
}

void GauntletMap::mouseDrag (const juce::MouseEvent& e)
{
    if (auto* g = game()) { g->mouse = toField (e.position); g->drag (toField (e.position)); }
}

void GauntletMap::mouseUp (const juce::MouseEvent& e)
{
    if (auto* g = game()) { g->mouseIsDown = false; g->mouse = toField (e.position); g->up (toField (e.position)); }
}

void GauntletMap::mouseMove (const juce::MouseEvent& e)
{
    if (auto* g = game())
    {
        g->mouse = toField (e.position);
        g->move (toField (e.position));
        setMouseCursor (g->cursorAt (toField (e.position)));
    }
    else setMouseCursor (juce::MouseCursor::NormalCursor);
}

void GauntletMap::mouseExit (const juce::MouseEvent&)
{
    if (auto* g = game()) g->mouse = { -100.0f, -100.0f };
}

bool GauntletMap::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::spaceKey)
    {
        if (auto* g = game()) { g->action(); return true; }
    }
    return false;
}

//==============================================================================
GauntletTray::GauntletTray (GauntletProcessor& p, GauntletMap& m) : proc (p), map (m)
{
    startTimerHz (20);
}

juce::Rectangle<float> GauntletTray::slotBox (int s) const
{
    const float x0 = 40.0f, x1 = (float) getWidth() - 40.0f, gap = 16.0f;
    const float w = (x1 - x0 - gap * 3.0f) / 4.0f;
    return { x0 + (float) s * (w + gap), 12.0f, w, (float) getHeight() - 24.0f };
}

juce::Rectangle<float> GauntletTray::arrowBox (int s) const
{
    const auto b = slotBox (s);
    return { b.getRight() - 22.0f, b.getY() + 3.0f, 19.0f, 17.0f };
}

void GauntletTray::paint (juce::Graphics& g)
{
    time += 1.0f / 20.0f;
    const auto kr = getLocalBounds().toFloat();
    g.setColour (skc::panel);
    g.fillRoundedRectangle (kr, 3.0f);
    g.setColour (skc::border);
    g.drawRoundedRectangle (kr.reduced (0.5f), 3.0f, 1.0f);
    sk::ui::giltCorners (g, kr.reduced (1.0f), skc::brass.withAlpha (0.7f), 9.0f, 1.2f);

    const auto first = slotBox (0), last = slotBox (3);
    g.setColour (skc::dim);
    g.setFont (gk::italicFont (12.0f));
    g.drawText ("in", juce::Rectangle<float> (6.0f, first.getCentreY() - 8.0f, 30.0f, 16.0f), juce::Justification::centred, false);
    g.drawText ("out", juce::Rectangle<float> (last.getRight() + 4.0f, last.getCentreY() - 8.0f, 34.0f, 16.0f), juce::Justification::centred, false);

    gnt::Dsp::View v;
    const bool have = proc.copyView (v);
    bool seen[numGames] = {};
    for (int s = 0; s < 4; ++s)
    {
        const auto b = slotBox (s);
        const int gm = juce::jlimit (0, numGames - 1, (int) std::lround (proc.getParam (pSlot1 + s)));
        const bool dup = gm != gameOff && seen[gm];
        seen[gm] = true;
        const bool on = gm != gameOff && ! dup;
        const bool foc = s == map.focusedSlot();

        if (s < 3)
        {
            const float x0 = b.getRight() + 2.0f, x1 = slotBox (s + 1).getX() - 2.0f, y = b.getCentreY();
            g.setColour (skc::brass.withAlpha (0.5f));
            for (float x = x0; x < x1 - 5.0f; x += 4.0f) g.fillRect (x, y, 2.0f, 1.0f);
            juce::Path tri;
            tri.addTriangle (x1 - 5.0f, y - 3.5f, x1, y + 0.5f, x1 - 5.0f, y + 4.5f);
            g.fillPath (tri);
        }

        // the cartridge
        const auto body = foc ? b.translated (0.0f, -2.0f) : b;
        g.setColour (foc ? skc::brass.withAlpha (0.14f).overlaidWith (skc::panel.withAlpha (0.6f)) : skc::bg.withAlpha (0.6f));
        g.fillRoundedRectangle (body, 4.0f);
        g.setColour (foc ? skc::brass : (s == hover ? skc::dim : skc::border));
        g.drawRoundedRectangle (body.reduced (0.5f), 4.0f, foc ? 1.6f : 1.0f);
        if (foc) sk::ui::giltCorners (g, body.reduced (2.0f), skc::brass, 6.0f, 1.0f);

        g.setColour (skc::dim);
        g.setFont (gk::bodyFont (11.0f));
        g.drawText (juce::String (s + 1), body.reduced (7.0f, 3.0f).withHeight (14.0f), juce::Justification::centredLeft, false);
        const auto ar = arrowBox (s).translated (0.0f, foc ? -2.0f : 0.0f);
        juce::Path tri;
        tri.addTriangle (ar.getCentreX() - 4.0f, ar.getCentreY() - 2.0f, ar.getCentreX() + 4.0f, ar.getCentreY() - 2.0f, ar.getCentreX(), ar.getCentreY() + 3.0f);
        g.setColour (s == hover ? skc::text : skc::brass);
        g.fillPath (tri);

        gameIcon (g, on ? gm : gameOff, { body.getCentreX(), body.getY() + 30.0f }, 30.0f, foc ? time : 0.0f);
        g.setColour (on ? skc::text : skc::dim.withAlpha (0.7f));
        g.setFont (gk::titleFont (13.5f));
        g.drawFittedText (dup ? "(" + gnt::gameName (gm) + ")" : gnt::gameName (gm),
                          body.reduced (4.0f, 0.0f).withTrimmedTop (46.0f).withHeight (16.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
        // its level
        const auto meter = juce::Rectangle<float> (body.getX() + 10.0f, body.getBottom() - 9.0f, body.getWidth() - 20.0f, 3.0f);
        g.setColour (skc::bg);
        g.fillRoundedRectangle (meter, 1.5f);
        if (have && on)
        {
            g.setColour (skc::brass.withAlpha (0.8f));
            g.fillRoundedRectangle (meter.withWidth (meter.getWidth() * juce::jlimit (0.0f, 1.0f, v.slotLevel[(size_t) s])), 1.5f);
        }
    }
}

void GauntletTray::pickGame (int slot)
{
    juce::PopupMenu m;
    m.addSectionHeader ("Slot " + juce::String (slot + 1));
    const int cur = (int) std::lround (proc.getParam (pSlot1 + slot));
    for (int i = 0; i < numGames; ++i)
        if (i != gameRune || gnt::runeUnlocked() || cur == gameRune)
            m.addItem (i + 1, i == gameRune ? juce::String ("The Hungering Rune") : juce::String (kGames[i]), true, i == cur);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (slotBox (slot).toNearestInt())),
                     [safe = juce::Component::SafePointer<GauntletTray> (this), slot] (int r)
                     {
                         if (safe == nullptr || r <= 0) return;
                         safe->proc.setParamFromUi (pSlot1 + slot, (float) (r - 1));
                         safe->map.setFocus (slot);
                         safe->repaint();
                     });
}

void GauntletTray::mouseDown (const juce::MouseEvent& e)
{
    for (int s = 0; s < 4; ++s)
    {
        if (! slotBox (s).expanded (2.0f).contains (e.position)) continue;
        if (e.mods.isPopupMenu() || arrowBox (s).expanded (5.0f).contains (e.position)) pickGame (s);
        else map.setFocus (s);
        repaint();
        return;
    }
}

void GauntletTray::mouseMove (const juce::MouseEvent& e)
{
    int h = -1;
    for (int s = 0; s < 4; ++s) if (slotBox (s).contains (e.position)) h = s;
    if (h != hover) { hover = h; repaint(); }
    setMouseCursor (h >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

//==============================================================================
GauntletEditor::GauntletEditor (GauntletProcessor& p)
    : Editor (p, { "Gaunt", "let", "four rites, four effects",
                   "GAUNTLET", "FOUR RITES, FOUR EFFECTS", { "WELL", "FIRE", "BONES", "WISP", "OUT" }, sk::ui::Emblem::rune, 1 }),
      typed (p), map (p), tray (p, map)
{
    setMap (map);
    addAndMakeVisible (tray);
    tray.setBounds (cxKnobs);   // the editor keeps its design size (the window scales it)

    heading (0, "THE DROWNED WELL");
    choices (0, pFsType, 3);
    row (0, pFsDepth);
    row (0, pFsRes, "Resonance");
    row (0, pFsFight, "Its Strength");
    choices (0, pFsGroove, 4);
    row (0, pFsMix, "Mix");
    heading (0, "THE RITE");
    note (0, "Hold to charge the cast, let go: the deeper, the darker. At the \"!\", click. Then keep the creature in your "
             "light (hold to lift, let go to sink): its height is the cutoff, and it darts on the beat.", 5);

    heading (1, "THE BRAZIER");
    row (1, pCdHeat);
    row (1, pCdBoil, "Hunger");
    row (1, pCdCool);
    row (1, pCdTone, "Tone");
    row (1, pCdMix, "Mix");
    heading (1, "THE RITE");
    note (1, "Click a sigil to offer it to the fire. Each is a drive: Ember tube, Bone fuzz, Frost fold, Venom "
             "an octave up, Moss tape. Hold and circle the bowl to stoke it. Right-click the bowl to smother it.", 5);

    heading (2, "BONE CASTING");
    choices (2, pDcLands, 4);
    toggle (2, pDcLoop, "Keep Playing (right-click stops)");
    row (2, pDcSmooth);
    row (2, pDcMix, "Mix");
    heading (2, "THE RITE");
    note (2, "Click the altar to cast. On the next beat the bones become a stutter: the first is the slice, the second "
             "the effect, the third how long it holds. Pairs reverse, runs ratchet, three alike stop the tape. Click a bone to keep it.", 6);

    heading (3, "THE WISP CIRCLE");
    toggle (3, pRcSync, "Sync to Tempo");
    choices (3, pRcDiv, 4);
    row (3, pRcEcho, "Echo (free)");
    choices (3, pRcQuant, 4);
    row (3, pRcGrain);
    row (3, pRcFeedback, "Feedback");
    row (3, pRcSpeed, "Wisp Speed");
    row (3, pRcTone, "Tone");
    row (3, pRcMix, "Mix");
    heading (3, "THE RITE");
    note (3, "Click inside the circle to cast a wisp. Each strike on the ring is an echo, on the beat. The top is "
             "brighter, the bottom warmer, a rune an octave up.", 4);

    heading (4, "OUTPUT");
    row (4, pWidth);
    row (4, pMix);
    row (4, pOutput);
    row (4, pCeiling);
    heading (4, "LISTENING");
    toggle (4, typed.headphonesParam(), "Headphones (Binaural)");
    row (4, typed.lfeParam(), "LFE Send");
    heading (4, "THE CHAIN");
    note (4, "Sound runs through the four slots, left to right. Click a slot to play its ritual; its settings open "
             "here. A ritual nobody plays rests and lets the sound through.", 4);
    runeRows.push_back (note (4, "The Hungering Rune", 1));
    runeRows.push_back (row (4, pRnDemand, "Its Hunger"));
    runeRows.push_back (choices (4, pRnBite, 4));
    runeRows.push_back (row (4, pRnEat, "Devour"));
    runeRows.push_back (row (4, pRnMix, "Mix"));
    showRuneSettings (gnt::runeUnlocked());

    // the seal by the title: six quick clicks wake something
    addAndMakeVisible (seal);
    seal.setBounds (21, 12, 42, 42);
    seal.onClick = [this]
    {
        const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
        sealClicks.push_back (now);
        sealClicks.erase (std::remove_if (sealClicks.begin(), sealClicks.end(), [now] (double c) { return now - c > 2.0; }), sealClicks.end());
        if (sealClicks.size() >= 6 && ! gnt::runeUnlocked())
        {
            gnt::unlockRune();
            sealClicks.clear();
            showRuneSettings (true);
            map.runeWakes();
        }
    };

    // the settings follow the ritual you're playing
    map.onGameShown = [this] (int gm)
    {
        const int tab = gm == gameFishing ? 0 : gm == gameCauldron ? 1 : gm == gameDice ? 2 : gm == gameRicochet ? 3 : 4;   // the rune's live on OUT
        selectTab (tab);
    };

    finish();
}

void GauntletEditor::showRuneSettings (bool show)
{
    for (auto* c : runeRows) c->setVisible (show);
}

void GauntletEditor::tick()
{
    // unlocked in another window (or another Gauntlet)
    if (gnt::runeUnlocked() && ! runeRows.empty() && ! runeRows.front()->isVisible()) showRuneSettings (true);
}

void GauntletEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    Dsp::View v;
    const bool have = typed.copyView (v);
    labels.add ("TEMPO");  values.add (have ? juce::String (juce::roundToInt (v.bpm)) + " BPM" : "-");
    labels.add ("RITE"); values.add (gnt::gameName (map.focusedGame()));
    rightLabel = "SLOT";
    rightValue = juce::String (map.focusedSlot() + 1);
}
