#include "DescentEditor.h"

using namespace dsc;
using namespace dsc::game;

namespace
{
    void descentPalette()
    {
        // Classic: soot, old blood, tarnished gilt
        skc::classic() = { juce::Colour (0xff0e0b0b), juce::Colour (0xff171213), juce::Colour (0xff120d0e), juce::Colour (0xff3a2a2a),
                           juce::Colour (0xff4e3434), juce::Colour (0xffeadcd0), juce::Colour (0xff9a8580), juce::Colour (0xffc8a15a),
                           juce::Colour (0xffd8c8a8), juce::Colour (0xffc0503f), juce::Colour (0xff2e1a1c), juce::Colour (0xfffff1d8),
                           juce::Colour (0xffe0443a), juce::Colour (0xff171213), juce::Colour (0xff4a2224) };
        // Grimoire: blood
        skc::grimoireAccent() = { juce::Colour (0xffc0392b), juce::Colour (0xffe86a5a), juce::Colour (0xffd8c8a8), juce::Colour (0xff2a0c0c) };
    }

    juce::Colour familyColour (int fam)
    {
        const juce::uint32 c[kNumFamilies] = { 0xff6a5a5a, 0xffe0663a, 0xffa070e0, 0xff3fbfb0, 0xff5a8ae0, 0xffe05aa0, 0xff6ac060, 0xffd8b040, 0xfff2ecc8 };
        return juce::Colour (c[juce::jlimit (0, kNumFamilies - 1, fam)]);
    }
    juce::Colour rarityColour (int r)
    {
        const juce::uint32 c[4] = { 0xffb8b0a0, 0xff4a8cff, 0xffb45aff, 0xffff9a2a };
        return juce::Colour (c[juce::jlimit (0, 3, r)]);
    }
    juce::String roman (int n) { static const char* r[4] = { "", "I", "II", "III" }; return r[juce::jlimit (0, 3, n)]; }

    juce::String statLine (int module)
    {
        switch (familyOf (module))
        {
            case famDrive: return "+4 power";
            case famTime: return "+2 power, +3 tempo";
            case famMotion: return "+1 power, +2 tempo, +1 ward";
            case famSpace: return "+4 ward";
            case famPitch: return "+3 power, +1 clarity";
            case famFilter: return "+3 clarity, +1 ward";
            case famDynamics: return "+1 power, +2 ward, +1 clarity";
            case famCurse: return "a curse in your chain";
            default: return {};
        }
    }

    // The look of the Pit: the room and its figures are pixels (DescentPixels.h);
    // on top of it, windows of deep blue glass in a thin gilt frame, and text
    // with a shadow so it reads over the light.
    const juce::Colour kInk (0xfff4ecd8), kInkDim (0xffaeb0c6), kGilt (0xffe2c07a);

    void window (juce::Graphics& g, juce::Rectangle<float> r, float alpha = 0.94f, bool hot = false, juce::Colour edge = kGilt, bool gems = true)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a3354).withAlpha (alpha), r.getX(), r.getY(),
                                                 juce::Colour (0xff0b0f21).withAlpha (alpha), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 3.0f);
        g.setColour (juce::Colours::white.withAlpha (0.045f * alpha));                       // a sheen on the glass
        g.fillRoundedRectangle (r.reduced (3.0f).withHeight (juce::jmax (0.0f, r.getHeight() * 0.38f - 3.0f)), 2.0f);
        if (hot) { g.setColour (edge.withAlpha (0.12f)); g.fillRoundedRectangle (r.reduced (2.0f), 2.0f); }
        g.setColour (juce::Colours::black.withAlpha (0.65f * alpha));
        g.drawRoundedRectangle (r.expanded (0.5f), 3.5f, 1.0f);
        g.setColour (edge.withAlpha ((hot ? 1.0f : 0.78f) * alpha));
        g.drawRoundedRectangle (r.reduced (1.5f), 2.5f, hot ? 1.6f : 1.0f);
        g.setColour (edge.withAlpha (0.22f * alpha));
        g.drawRoundedRectangle (r.reduced (3.5f), 2.0f, 0.8f);
        if (! gems || r.getWidth() < 24.0f || r.getHeight() < 16.0f) return;
        for (auto p : { r.getTopLeft(), r.getTopRight(), r.getBottomLeft(), r.getBottomRight() })
        {
            const juce::Point<float> c (p.x + (p.x < r.getCentreX() ? 2.0f : -2.0f), p.y + (p.y < r.getCentreY() ? 2.0f : -2.0f));
            juce::Path d;
            d.addQuadrilateral (c.x, c.y - 2.8f, c.x + 2.8f, c.y, c.x, c.y + 2.8f, c.x - 2.8f, c.y);
            g.setColour (edge.brighter (0.35f).withAlpha (alpha));
            g.fillPath (d);
        }
    }

    void say (juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r, juce::Justification j, juce::Colour c, int lines = 1)
    {
        g.setColour (juce::Colours::black.withAlpha (0.75f * c.getFloatAlpha()));
        if (lines > 1) g.drawFittedText (s, r.translated (1.0f, 1.0f).toNearestInt(), j, lines, 0.85f);
        else g.drawText (s, r.translated (1.0f, 1.0f), j, false);
        g.setColour (c);
        if (lines > 1) g.drawFittedText (s, r.toNearestInt(), j, lines, 0.85f);
        else g.drawText (s, r, j, false);
    }

    // big numbers in battle: an outline all round
    void outlined (juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (juce::Colour (0xff120a10).withAlpha (c.getFloatAlpha()));
        using P = juce::Point<float>;
        for (auto d : { P (-1.5f, 0.0f), P (1.5f, 0.0f), P (0.0f, -1.5f), P (0.0f, 1.5f), P (1.2f, 1.2f), P (-1.2f, 1.2f), P (1.2f, -1.2f), P (-1.2f, -1.2f) })
            g.drawText (s, r + d, juce::Justification::centred, false);
        g.setColour (c);
        g.drawText (s, r, juce::Justification::centred, false);
    }

    // a gauge in a gilt frame
    void gauge (juce::Graphics& g, juce::Rectangle<float> r, float frac, juce::Colour a, juce::Colour b)
    {
        g.setColour (juce::Colour (0xff070910).withAlpha (0.9f));
        g.fillRoundedRectangle (r, 2.0f);
        const auto fill = r.reduced (1.5f).withWidth ((r.getWidth() - 3.0f) * juce::jlimit (0.0f, 1.0f, frac));
        if (fill.getWidth() > 0.0f)
        {
            g.setGradientFill (juce::ColourGradient (a, fill.getX(), fill.getY(), b, fill.getX(), fill.getBottom(), false));
            g.fillRoundedRectangle (fill, 1.5f);
            g.setColour (juce::Colours::white.withAlpha (0.25f));
            g.fillRect (fill.withHeight (1.0f).translated (0.0f, 1.0f));
        }
        g.setColour (kGilt.withAlpha (0.8f));
        g.drawRoundedRectangle (r, 2.0f, 1.0f);
    }

    // a sprite as a picture (for the map and the windows), cached
    const juce::Image& spriteImage (int id)
    {
        static std::array<juce::Image, px::kNumSprites> cache;
        auto& img = cache[(size_t) juce::jlimit (0, px::kNumSprites - 1, id)];
        if (img.isNull())
        {
            const auto& s = px::sprite (id);
            img = juce::Image (juce::Image::ARGB, s.w, s.h, true, juce::SoftwareImageType());
            juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < s.h; ++y)
                for (int x = 0; x < s.w; ++x)
                    if (const auto c = s.px[(size_t) (y * s.w + x)]; c != 0)
                        bd.setPixelColour (x, y, juce::Colour (c));
        }
        return img;
    }

    void drawSprite (juce::Graphics& g, int id, juce::Point<float> centre, int scale, float alpha = 1.0f)
    {
        const auto& img = spriteImage (id);
        const int w = img.getWidth() * scale, h = img.getHeight() * scale;
        g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);
        g.setOpacity (alpha);
        g.drawImage (img, juce::roundToInt (centre.x - (float) w * 0.5f), juce::roundToInt (centre.y - (float) h * 0.5f), w, h, 0, 0, img.getWidth(), img.getHeight());
        g.setOpacity (1.0f);
    }

    const char* const kRoomNames[] = { "fight", "elite", "event", "Black Market", "altar", "boss" };

    juce::File userFolder()
    {
        auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
       #if JUCE_MAC
        base = base.getChildFile ("Application Support");
       #endif
        return base.getChildFile ("Audio Summoner").getChildFile ("Descent");
    }
}

juce::AudioProcessorEditor* DescentTraits::createEditor (sk::SkProcessorBase& p)
{
    descentPalette();
    return sk::ui::makeEditor<DescentEditor> (static_cast<DescentProcessor&> (p));
}

//==============================================================================
DescentGame::DescentGame (DescentProcessor& p) : proc (p)
{
    meta.load (progressFile().loadFileAsString().toStdString());
    const auto saved = proc.state->state.getProperty ("run", "").toString().toStdString();
    if (! saved.empty() && ! run.load (saved)) run = Run();
    difficulty = run.started ? run.difficulty : 1;
    written.fill (-1.0f);
    // the chain may have changed while the window was closed (a preset, automation): don't overwrite it
    if (run.started && ! run.sandbox)
    {
        std::array<float, kNumParams> want {};
        for (int i = 0; i < kNumParams; ++i) want[(size_t) i] = proc.getParam (i);
        run.toParams (want.data());
        for (int i = 0; i < kNumParams; ++i)
            if ((i < pPreviewT || (i >= pFifthBell && i <= pBlackCandle)) && std::abs (proc.getParam (i) - want[(size_t) i]) > 1.01f)
            {
                run.sandbox = true;
                outsideNote = "The chain was changed while the window was closed (a preset or automation), so you are in Sandbox. RESUME RUN brings your run's chain back.";
                break;
            }
        if (! run.sandbox) { for (int i = 0; i < kNumParams; ++i) written[(size_t) i] = proc.getParam (i); haveWritten = true; }
    }
}

DescentGame::~DescentGame()
{
    audition (nullptr);
    proc.state->state.setProperty ("run", juce::String (run.save()), nullptr);
}

juce::File DescentGame::progressFile() const { return userFolder().getChildFile ("progress.txt"); }

void DescentGame::changed()
{
    syncParams();
    if (run.screen == scDead || run.screen == scVictory) claimInsight();
    proc.state->state.setProperty ("run", juce::String (run.save()), nullptr);
}

void DescentGame::syncParams()
{
    if (run.sandbox || ! run.started) return;
    std::array<float, kNumParams> want {};
    for (int i = 0; i < kNumParams; ++i) want[(size_t) i] = proc.getParam (i);
    run.toParams (want.data());
    for (int i = 0; i < kNumParams; ++i)
    {
        if (i == pPreviewT || i == pPreviewA) continue;
        const bool isSlotOrRelic = i < pPreviewT || (i >= pFifthBell && i <= pBlackCandle);
        if (! isSlotOrRelic) continue;
        if (std::abs (proc.getParam (i) - want[(size_t) i]) > 0.5f) proc.setParamFromUi (i, want[(size_t) i]);
        written[(size_t) i] = proc.getParam (i);
    }
    haveWritten = true;
}

// A preset, automation or undo changed the chain behind the run's back: the
// run steps aside (Sandbox) instead of fighting the host for the parameters.
void DescentGame::watchOutside()
{
    if (run.sandbox || ! run.started || ! haveWritten) return;
    for (int i = 0; i < kNumParams; ++i)
    {
        const bool isSlotOrRelic = i < pPreviewT || (i >= pFifthBell && i <= pBlackCandle);
        if (! isSlotOrRelic) continue;
        if (std::abs (proc.getParam (i) - written[(size_t) i]) > 1.01f)
        {
            outsideNote = "The chain was changed from outside the run (a preset, automation or undo), so you are in Sandbox. RESUME RUN brings your run's chain back.";
            run.sandbox = true;
            proc.state->state.setProperty ("run", juce::String (run.save()), nullptr);
            return;
        }
    }
}

void DescentGame::tick()
{
    proc.copyView (view);
    const long b = (long) std::floor (view.beats);
    if (run.screen == scFight && ! run.sandbox)
    {
        if (lastBeat < 0 || b < lastBeat) lastBeat = b;
        int steps = 0;
        bool any = false;
        while (lastBeat < b && steps < 2 && run.screen == scFight) { ++lastBeat; ++steps; run.fightBeat (meta); any = true; }
        lastBeat = b;
        if (any) changed();
    }
    else lastBeat = b;
    watchOutside();
}

void DescentGame::newRun (bool daily)
{
    claimInsight();
    uint32_t seed = (uint32_t) juce::Random::getSystemRandom().nextInt (0x7fffffff) | 1u;
    if (daily)
    {
        const auto now = juce::Time::getCurrentTime();
        seed = (uint32_t) (now.getYear() * 10000 + (now.getMonth() + 1) * 100 + now.getDayOfMonth()) * 2654435761u;
    }
    run.begin (seed, difficulty, daily, meta);
    ++meta.runs;
    progressFile().getParentDirectory().createDirectory();
    progressFile().replaceWithText (meta.save());
    outsideNote.clear();
    haveWritten = false;
    changed();
}

void DescentGame::setSandbox (bool on)
{
    run.sandbox = on;
    if (! on) { outsideNote.clear(); haveWritten = false; }
    changed();
}

void DescentGame::audition (const Rite* r)
{
    const int want = r != nullptr ? r->module : mEmpty;
    if (want == auditioning || (r == nullptr && auditioning < 0)) return;
    if (r == nullptr || run.sandbox)
    {
        if (proc.getParam (pPreviewT) > 0.5f) { proc.setParamFromUi (pPreviewT, 0.0f); proc.setParamFromUi (pPreviewA, 0.0f); }
        auditioning = -1;
        return;
    }
    proc.setParamFromUi (pPreviewT, (float) r->module);
    proc.setParamFromUi (pPreviewA, riteAmount (*r) * 100.0f);
    auditioning = r->module;
}

void DescentGame::claimInsight()
{
    if (! run.started || run.insightClaimed || (run.screen != scDead && run.screen != scVictory)) return;
    run.insightClaimed = true;
    run.insightGained = run.insightEarned();
    meta.insight += run.insightGained;
    if (run.screen == scVictory) ++meta.wins;
    if (run.act > meta.bestAct || (run.act == meta.bestAct && run.floor > meta.bestFloor)) { meta.bestAct = run.act; meta.bestFloor = run.floor; }
    progressFile().getParentDirectory().createDirectory();
    progressFile().replaceWithText (meta.save());
}

//==============================================================================
DescentPit::DescentPit (DescentProcessor& p, DescentGame& g) : MapBase (p), typed (p), game (g) {}

void DescentPit::tick()
{
    game.tick();
    auto& run = game.run;
    // what happened since the last frame becomes floating numbers and flashes
    const float ex = 400.0f, ey = 150.0f, yx = 120.0f, yy = 160.0f;
    for (auto& f : run.fx)
    {
        switch (f.kind)
        {
            case fxHit:   floaters.push_back ({ juce::String (f.value), skc::text, ex + rnd.nextFloat() * 30.0f - 15.0f, ey, 0.0f }); hitFlash = 1.0f; break;
            case fxCrit:  floaters.push_back ({ juce::String (f.value) + "!", juce::Colour (0xffffd040), ex, ey - 10.0f, 0.0f }); hitFlash = 1.0f; break;
            case fxHurt:  floaters.push_back ({ f.value > 0 ? "-" + juce::String (f.value) : juce::String ("WARDED"), juce::Colour (0xffff5a4a), yx, yy, 0.0f }); hurtFlash = 1.0f; break;
            case fxSurge: floaters.push_back ({ "SURGE -" + juce::String (f.value), juce::Colour (0xffff3a2a), yx, yy - 14.0f, 0.0f }); hurtFlash = 1.0f; break;
            case fxWard:  floaters.push_back ({ "+" + juce::String (f.value) + " ward", juce::Colour (0xff7ab0ff), yx - 30.0f, yy + 30.0f, 0.0f }); break;
            case fxEnemyHeal: floaters.push_back ({ "+" + juce::String (f.value), juce::Colour (0xff7ad070), ex, ey + 10.0f, 0.0f }); break;
            case fxBless: floaters.push_back ({ juce::String ("BLESSED: ") + juce::String (kModuleNames[f.value]).fromFirstOccurrenceOf (": ", false, false), juce::Colour (0xfffff0b0), 270.0f, 110.0f, 0.0f }); blessFlash = 1.0f; break;
            case fxSacrifice: floaters.push_back ({ "SACRIFICE -" + juce::String (f.value), juce::Colour (0xffe0443a), yx, yy - 30.0f, 0.0f }); sacrificeFlash = 1.0f; break;
            default: break;
        }
    }
    run.fx.clear();
    const float dt = 1.0f / 30.0f;
    for (auto& f : floaters) { f.age += dt; f.y -= 22.0f * dt; }
    floaters.erase (std::remove_if (floaters.begin(), floaters.end(), [] (const Floater& f) { return f.age > 1.4f; }), floaters.end());
    hurtFlash = juce::jmax (0.0f, hurtFlash - dt * 3.0f);
    hitFlash = juce::jmax (0.0f, hitFlash - dt * 4.0f);
    sacrificeFlash = juce::jmax (0.0f, sacrificeFlash - dt * 1.5f);
    blessFlash = juce::jmax (0.0f, blessFlash - dt * 1.2f);
    pulse = (float) (game.view.beats - std::floor (game.view.beats));
    if (run.screen != lastScreen)
    {
        if (run.screen != scReward && run.screen != scMarket) game.audition (nullptr);
        lastScreen = run.screen;
        floaters.clear();
    }
}

//------------------------------------------------------------------------------
void DescentPit::button (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, std::function<void()> act, bool enabled, bool primary)
{
    const bool over = enabled && r.contains (mouse);
    window (g, r, enabled ? 0.95f : 0.6f, over, primary ? kGilt.brighter (0.25f) : kGilt.withMultipliedSaturation (0.5f), r.getHeight() > 26.0f);
    if (primary && enabled)
    {
        g.setColour (kGilt.withAlpha (over ? 0.16f : 0.08f));
        g.fillRoundedRectangle (r.reduced (2.0f), 2.0f);
    }
    g.setFont (skc::sans (11.5f, true));
    say (g, text, r.reduced (6.0f, 2.0f), juce::Justification::centred, enabled ? kInk : kInkDim.withAlpha (0.55f), 2);
    if (enabled) hots.push_back ({ r, std::move (act), {} });
}

void DescentPit::riteCard (juce::Graphics& g, juce::Rectangle<float> r, const Rite& rite, const juce::String& footer, std::function<void()> act, bool enabled)
{
    const bool over = enabled && r.contains (mouse);
    const int fam = familyOf (rite.module);
    window (g, over ? r.translated (0.0f, -3.0f) : r, enabled ? 0.95f : 0.62f, over, over ? kGilt.brighter (0.3f) : rarityColour (rite.rarity).interpolatedWith (kGilt, 0.45f));
    if (over) r = r.translated (0.0f, -3.0f);
    auto in = r.reduced (9.0f, 9.0f);
    // the family's gem
    {
        const auto c = juce::Point<float> (r.getRight() - 13.0f, r.getY() + 13.0f);
        juce::Path d; d.addQuadrilateral (c.x, c.y - 5.0f, c.x + 5.0f, c.y, c.x, c.y + 5.0f, c.x - 5.0f, c.y);
        g.setColour (familyColour (fam)); g.fillPath (d);
        g.setColour (juce::Colours::white.withAlpha (0.5f)); g.fillEllipse (c.x - 2.0f, c.y - 3.0f, 2.0f, 2.0f);
        g.setColour (juce::Colours::black.withAlpha (0.6f)); g.strokePath (d, juce::PathStrokeType (1.0f));
    }
    const float a = enabled ? 1.0f : 0.55f;
    g.setFont (skc::sans (13.0f, true));
    say (g, kModuleNames[rite.module], in.removeFromTop (34.0f).withTrimmedRight (12.0f), juce::Justification::topLeft, kInk.withAlpha (a), 2);
    g.setFont (skc::sans (10.5f, true));
    say (g, juce::String (rite.module >= kFirstCurse ? "Blessing" : kRarityNames[rite.rarity]) + "  ·  " + kFamilyNames[fam], in.removeFromTop (16.0f),
         juce::Justification::left, rarityColour (rite.rarity).brighter (0.2f).withAlpha (a));
    g.setColour (kGilt.withAlpha (0.3f * a));
    g.fillRect (in.removeFromTop (5.0f).withHeight (1.0f).translated (0.0f, 2.0f));
    g.setFont (skc::sans (10.5f));
    say (g, moduleBlurb (rite.module), in.removeFromTop (30.0f), juce::Justification::topLeft, kInkDim.withAlpha (a), 2);
    say (g, statLine (rite.module), in.removeFromTop (16.0f), juce::Justification::left, familyColour (fam).brighter (0.25f).withAlpha (a));
    if (footer.isNotEmpty())
    {
        g.setFont (skc::sans (10.5f, true));
        say (g, footer, in.removeFromBottom (28.0f), juce::Justification::bottomLeft, kGilt.withAlpha (a), 2);
    }
    if (enabled) hots.push_back ({ r, std::move (act), [this, rite] { game.audition (&rite); } });
}

void DescentPit::relicCard (juce::Graphics& g, juce::Rectangle<float> r, int relic, const juce::String& footer, std::function<void()> act, bool enabled)
{
    const bool over = enabled && relic >= 0 && r.contains (mouse);
    if (over) r = r.translated (0.0f, -3.0f);
    window (g, r, enabled ? 0.95f : 0.62f, over, kGilt.brighter (over ? 0.3f : 0.0f));
    const float a = enabled ? 1.0f : 0.55f;
    auto in = r.reduced (9.0f, 9.0f);
    g.setFont (skc::title (12.5f));
    say (g, relic >= 0 ? kRelics[relic].name : "Sold out", in.removeFromTop (20.0f), juce::Justification::topLeft, kGilt.withAlpha (a));
    g.setColour (kGilt.withAlpha (0.3f * a));
    g.fillRect (in.removeFromTop (5.0f).withHeight (1.0f).translated (0.0f, 1.0f));
    g.setFont (skc::sans (10.5f));
    if (relic >= 0) say (g, kRelics[relic].text, in.removeFromTop (58.0f), juce::Justification::topLeft, kInkDim.withAlpha (a), 4);
    if (relic >= 0 && relic <= rCandle) say (g, "changes the sound", in.removeFromTop (14.0f), juce::Justification::left, juce::Colour (0xff8fc8ff).withAlpha (a));
    if (footer.isNotEmpty()) { g.setFont (skc::sans (10.5f, true)); say (g, footer, in.removeFromBottom (16.0f), juce::Justification::bottomLeft, kInk.withAlpha (a)); }
    if (enabled && relic >= 0) hots.push_back ({ r, std::move (act), {} });
}

void DescentPit::message (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto& m = game.run.message;
    if (m.empty()) return;
    g.setFont (skc::sans (11.0f));
    say (g, juce::String (m), r, juce::Justification::centredLeft, kInkDim);
}

void DescentPit::title (juce::Graphics& g, const juce::String& text, float y, float size, juce::Colour c)
{
    g.setFont (skc::title (size));
    // a soft halo behind the words, then the words
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    using P = juce::Point<float>;
    for (auto d : { P (0.0f, 2.0f), P (2.0f, 0.0f), P (-2.0f, 0.0f), P (0.0f, -1.0f) })
        g.drawText (text, juce::Rectangle<float> (0.0f, y, (float) getWidth(), size * 1.4f) + d, juce::Justification::centred, false);
    g.setColour (c);
    g.drawText (text, juce::Rectangle<float> (0.0f, y, (float) getWidth(), size * 1.4f), juce::Justification::centred, false);
}

void DescentPit::subtitle (juce::Graphics& g, const juce::String& text, float y)
{
    g.setFont (skc::sans (11.0f));
    say (g, text, { 0.0f, y, (float) getWidth(), 16.0f }, juce::Justification::centred, kInkDim);
}

//------------------------------------------------------------------------------
// The room behind every screen
void DescentPit::drawStage (juce::Graphics& g)
{
    auto& run = game.run;
    px::Scene s;
    std::vector<px::Actor> actors;
    s.act = run.started ? juce::jlimit (0, 2, run.act) : 0;
    s.seed = 11u + (uint32_t) s.act * 7u;
    const int screen = run.sandbox ? -1 : (run.started ? run.screen : -2);
    auto menu = [&s] (float dim) { s.kind = px::scnMenu; s.dim = dim; s.blurAll = true; };

    switch (screen)
    {
        case scFight:
        {
            if (run.enemy < 0) break;
            const auto& e = kEnemies[run.enemy];
            s.kind = px::scnFight;
            s.beat = pulse;   // the fight keeps time even when the song is stopped
            const float lungeYou = std::sin (hitFlash * juce::MathConstants<float>::pi) * 16.0f;
            const float lungeThem = std::sin (hurtFlash * juce::MathConstants<float>::pi) * 16.0f;
            px::Actor you;
            you.sprite = px::sprCultist; you.x = 130.0f + lungeYou; you.y = 252.0f; you.red = hurtFlash;
            if (run.frenzy > 0) { you.aura = (float) run.frenzy / 4.0f; you.auraCol = { 1.0f, 0.18f, 0.12f }; }
            actors.push_back (you);
            px::Actor them;
            them.sprite = px::sprEnemy0 + run.enemy;
            them.x = 400.0f - lungeThem + std::sin ((float) time * 60.0f) * 3.0f * hitFlash;
            them.y = 252.0f; them.flash = hitFlash * 0.85f; them.phase = 0.37f;
            if (e.tier > 0)
            {
                them.aura = e.tier == 2 ? 1.0f : 0.45f;
                them.auraCol = e.kind == kHero ? px::Rgb { 1.0f, 0.86f, 0.5f } : px::Rgb { 1.0f, 0.2f, 0.15f };
            }
            actors.push_back (them);
            break;
        }
        case scAltar:
        {
            s.kind = px::scnAltar; s.horizon = 132.0f; s.focusY = 172.0f;
            px::Actor a; a.sprite = px::sprAltar; a.x = 270.0f; a.y = 172.0f;
            actors.push_back (a);
            break;
        }
        case scMap: s.kind = px::scnMap; s.dim = 0.35f; s.blurAll = true; break;
        case scMarket:
        {
            menu (0.42f);
            px::Actor m; m.sprite = px::sprMerchant; m.x = 62.0f; m.y = 332.0f; m.phase = 0.2f;
            actors.push_back (m);
            break;
        }
        case scDead:    menu (0.4f); s.redGrade = 1.0f; break;
        case scVictory: menu (0.25f); s.act = 2; s.seed = 25u; s.goldGrade = 1.0f; break;
        case scEvent:   menu (0.45f); break;
        case -2:        // the start: the cultist at the top of the stairs
        {
            s.kind = px::scnStart; s.focusY = 268.0f; s.dim = 0.1f;
            px::Actor c; c.sprite = px::sprCultist; c.x = 270.0f; c.y = 268.0f;
            actors.push_back (c);
            break;
        }
        default:        menu (0.5f); break;
    }

    const int w = getWidth(), h = getHeight();
    if (w <= 0 || h <= 0) return;
    if (stageImg.getWidth() != w || stageImg.getHeight() != h)
        stageImg = juce::Image (juce::Image::ARGB, w, h, false, juce::SoftwareImageType());
    {
        juce::Image::BitmapData bd (stageImg, juce::Image::BitmapData::writeOnly);
        jassert (bd.pixelStride == 4);
        stage.render (s, std::move (actors), time, w, h, reinterpret_cast<uint32_t*> (bd.data), bd.lineStride / 4);
    }
    g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);
    g.drawImageAt (stageImg, 0, 0);
}

//------------------------------------------------------------------------------
void DescentPit::drawHeader (juce::Graphics& g)
{
    const auto& run = game.run;
    window (g, { 4.0f, 3.0f, (float) getWidth() - 8.0f, 25.0f }, 0.9f, false, kGilt, false);
    g.setFont (skc::title (12.0f));
    say (g, juce::String ("ACT ") + roman (run.act + 1) + "  ·  " + juce::String (kActNames[run.act]).toUpperCase(), { 14.0f, 6.0f, 270.0f, 18.0f },
         juce::Justification::centredLeft, kGilt);
    const juce::Rectangle<float> bar (300.0f, 10.0f, 120.0f, 11.0f);
    gauge (g, bar, (float) run.hp / (float) juce::jmax (1, run.maxHp), juce::Colour (0xffe8503c), juce::Colour (0xff8a1418));
    g.setFont (skc::sans (10.0f, true));
    say (g, juce::String (run.hp) + " / " + juce::String (run.maxHp) + " BLOOD", bar.withY (bar.getY() - 0.5f), juce::Justification::centred, kInk);
    g.setFont (skc::sans (10.5f, true));
    say (g, juce::String (run.souls) + " SOULS", { 430.0f, 6.0f, (float) getWidth() - 444.0f, 18.0f }, juce::Justification::centredRight, juce::Colour (0xff9fe0ff));
}

void DescentPit::drawMap (juce::Graphics& g)
{
    const auto& run = game.run;
    auto nodePos = [this] (int f, const Node& n) { return juce::Point<float> (40.0f + n.x * ((float) getWidth() - 80.0f), 52.0f + (float) f * 37.0f); };
    // the paths
    for (int f = 0; f + 1 < (int) run.map.size(); ++f)
        for (int k = 0; k < (int) run.map[(size_t) f].size(); ++k)
            for (int l : run.map[(size_t) f][(size_t) k].links)
            {
                const auto a = nodePos (f, run.map[(size_t) f][(size_t) k]), b = nodePos (f + 1, run.map[(size_t) f + 1][(size_t) l]);
                const bool taken = f + 1 < (int) run.path.size() && run.path[(size_t) f] == k && run.path[(size_t) f + 1] == l;
                juce::Path p; p.startNewSubPath (a); p.lineTo (b);
                if (taken)
                {
                    g.setColour (kGilt.withAlpha (0.25f)); g.strokePath (p, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                    g.setColour (kGilt); g.strokePath (p, juce::PathStrokeType (2.0f));
                }
                else
                {
                    juce::Path d; const float dash[] = { 2.0f, 5.0f };
                    juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded).createDashedStroke (d, p, dash, 2);
                    g.setColour (kInkDim.withAlpha (0.45f)); g.fillPath (d);
                }
            }
    // the rooms
    juce::String hoverName; juce::Point<float> hoverAt;
    for (int f = 0; f < (int) run.map.size(); ++f)
        for (int k = 0; k < (int) run.map[(size_t) f].size(); ++k)
        {
            const auto& n = run.map[(size_t) f][(size_t) k];
            const auto c = nodePos (f, n);
            const bool can = run.canGo (f, k);
            const bool here = f == run.floor && k == run.at;
            const bool visited = f < (int) run.path.size() && run.path[(size_t) f] == k;
            const float r = n.type == roomBoss ? 17.0f : 14.0f;
            const auto box = juce::Rectangle<float> (c.x - r, c.y - r, 2.0f * r, 2.0f * r);
            if (can)
            {
                const float p = 0.5f + 0.5f * std::sin ((float) time * 4.0f);
                g.setColour (kGilt.withAlpha (0.10f + 0.14f * p));
                g.fillEllipse (box.expanded (5.0f + 2.0f * p));
            }
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a3354), c.x, box.getY(), juce::Colour (0xff0b0f21), c.x, box.getBottom(), false));
            g.fillEllipse (box);
            g.setColour (juce::Colours::black.withAlpha (0.7f)); g.drawEllipse (box.expanded (0.5f), 1.0f);
            g.setColour (here ? juce::Colour (0xffff7a5a) : (can ? kGilt.brighter (0.3f) : (visited ? kGilt : kGilt.withAlpha (0.35f))));
            g.drawEllipse (box.reduced (1.0f), here || can ? 1.8f : 1.0f);
            drawSprite (g, px::sprIconFight + n.type, c, 2, can || here ? 1.0f : (visited ? 0.75f : 0.4f));
            if (can)
            {
                const auto rr = box.expanded (4.0f);
                hots.push_back ({ rr, [this, f, k] { game.run.go (f, k, game.meta); game.changed(); }, {} });
                if (rr.contains (mouse)) { hoverName = juce::String (kRoomNames[n.type]).toUpperCase(); hoverAt = c + juce::Point<float> (r + 6.0f, -10.0f); }
            }
        }
    if (hoverName.isNotEmpty())
    {
        g.setFont (skc::sans (11.0f, true));
        const float tw = (float) juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), hoverName) + 18.0f;
        auto r = juce::Rectangle<float> (hoverAt.x, hoverAt.y, tw, 20.0f);
        if (r.getRight() > (float) getWidth() - 4.0f) r.setX (hoverAt.x - tw - 2.0f * 20.0f);
        window (g, r, 0.95f, false, kGilt, false);
        say (g, hoverName, r, juce::Justification::centred, kInk);
    }
    g.setFont (skc::sans (10.0f));
    say (g, "you go down: pick a lit room", { (float) getWidth() - 180.0f, 34.0f, 170.0f, 14.0f }, juce::Justification::centredRight, kInkDim);
    message (g, { 12.0f, (float) getHeight() - 22.0f, (float) getWidth() - 24.0f, 18.0f });
}

void DescentPit::drawFight (juce::Graphics& g)
{
    auto& run = game.run;
    if (run.enemy < 0) return;
    const auto& e = kEnemies[run.enemy];
    if (blessFlash > 0.0f) { g.setColour (juce::Colour (0xfffff4c0).withAlpha (0.25f * blessFlash)); g.fillAll(); }
    if (sacrificeFlash > 0.0f) { g.setColour (juce::Colour (0xffb02020).withAlpha (0.25f * sacrificeFlash)); g.fillAll(); }

    // the enemy: name, health, what it will do
    const auto ew = juce::Rectangle<float> (312.0f, 36.0f, (float) getWidth() - 320.0f, 84.0f);
    window (g, ew, 0.9f, false, e.tier == 2 ? juce::Colour (0xffe0604a) : kGilt);
    auto in = ew.reduced (10.0f, 7.0f);
    g.setFont (skc::title (12.0f));
    say (g, juce::String (e.name).toUpperCase(), in.removeFromTop (15.0f), juce::Justification::centredLeft,
         e.tier == 2 ? juce::Colour (0xffff8a6a) : (e.tier == 1 ? kGilt : kInk));
    const auto hb = in.removeFromTop (11.0f).withTrimmedTop (1.0f);
    gauge (g, hb, (float) run.enemyHp / (float) juce::jmax (1, run.enemyMaxHp), juce::Colour (0xffe8503c), juce::Colour (0xff8a1418));
    g.setFont (skc::sans (9.5f, true));
    say (g, juce::String (juce::jmax (0, run.enemyHp)) + " / " + juce::String (run.enemyMaxHp), hb.translated (0.0f, -0.5f), juce::Justification::centred, kInk);
    g.setFont (skc::sans (10.5f));
    const int wait = run.beatsToAttack();
    const bool surge = e.special == spSurge && run.attacks % 4 == 3;
    say (g, (surge ? juce::String ("SURGE for ") : juce::String ("strikes for ")) + juce::String (run.enemyDamageNext())
            + (wait == 0 ? juce::String (" this beat") : " in " + juce::String (wait + 1) + " beats"),
         in.removeFromTop (15.0f).withTrimmedTop (2.0f), juce::Justification::centredLeft, surge ? juce::Colour (0xffff6a4a) : kInk);
    say (g, juce::String ("weak to ") + kFamilyNames[e.weak] + "  ·  resists " + kFamilyNames[e.resist], in.removeFromTop (13.0f), juce::Justification::centredLeft, kInkDim);
    say (g, e.line, in.removeFromTop (13.0f), juce::Justification::centredLeft, kInkDim.withAlpha (0.8f));

    // you
    const auto st = run.statsFor (e.kind, e.weak, e.resist);
    const auto yw = juce::Rectangle<float> (8.0f, 36.0f, 150.0f, 40.0f);
    window (g, yw, 0.9f);
    g.setFont (skc::title (12.0f));
    say (g, "THE CULTIST", { 18.0f, 41.0f, 140.0f, 15.0f }, juce::Justification::centredLeft, kInk);
    g.setFont (skc::sans (10.5f, true));
    say (g, "WARD " + juce::String (run.ward), { 18.0f, 56.0f, 140.0f, 14.0f }, juce::Justification::centredLeft, juce::Colour (0xff8fc0ff));
    if (! game.view.playing)
    {
        g.setFont (skc::sans (10.0f));
        say (g, "the song is stopped: keeping time at " + juce::String (juce::roundToInt (game.view.bpm)) + " BPM", { 12.0f, 80.0f, 280.0f, 14.0f },
             juce::Justification::centredLeft, kInkDim);
    }

    // floating numbers
    for (const auto& f : floaters)
    {
        g.setFont (skc::sans (f.text.length() > 4 ? 13.0f : 19.0f, true));
        const float a = juce::jlimit (0.0f, 1.0f, 1.4f - f.age);
        const float pop = 1.0f + 0.25f * juce::jmax (0.0f, 1.0f - f.age * 6.0f);
        outlined (g, f.text, juce::Rectangle<float> (f.x - 80.0f * pop, f.y - 11.0f, 160.0f * pop, 24.0f), f.c.withAlpha (a));
    }

    // the bar: your strength and SACRIFICE
    const auto bw = juce::Rectangle<float> (6.0f, 288.0f, (float) getWidth() - 12.0f, 60.0f);
    window (g, bw, 0.92f);
    g.setFont (skc::sans (11.0f, true));
    say (g, "POWER " + juce::String (juce::roundToInt (st.power)) + "   WARD +" + juce::String (juce::roundToInt (st.guard * 0.5)) + "/beat   TEMPO "
            + juce::String (juce::roundToInt (st.tempo)) + "   CLARITY " + juce::String (juce::roundToInt (st.clarity)),
         { 16.0f, 296.0f, 340.0f, 16.0f }, juce::Justification::centredLeft, kInk);
    g.setFont (skc::sans (10.0f));
    say (g, "your chain fights on the beat of your song", { 16.0f, 314.0f, 340.0f, 14.0f }, juce::Justification::centredLeft, kInkDim);
    for (int k = 0; k < 8; ++k)
    {
        const auto pr = juce::Rectangle<float> (370.0f + (float) k * 10.0f, 296.0f, 7.0f, 7.0f);
        juce::Path d; d.addQuadrilateral (pr.getCentreX(), pr.getY(), pr.getRight(), pr.getCentreY(), pr.getCentreX(), pr.getBottom(), pr.getX(), pr.getCentreY());
        g.setColour (k < run.charge ? juce::Colour (0xffe8403a) : juce::Colour (0xff2a2f48));
        g.fillPath (d);
        g.setColour (kGilt.withAlpha (k < run.charge ? 0.9f : 0.4f)); g.strokePath (d, juce::PathStrokeType (0.8f));
    }
    button (g, { 362.0f, 310.0f, 162.0f, 30.0f }, run.frenzy > 0 ? "FRENZY (" + juce::String (run.frenzy) + ")" : "SACRIFICE (" + juce::String (juce::jmax (4, run.maxHp / 10)) + " BLOOD)",
            [this] { game.run.sacrifice(); game.changed(); }, run.sacrificeReady() && run.hp > juce::jmax (4, run.maxHp / 10), true);
}

void DescentPit::drawReward (juce::Graphics& g)
{
    auto& run = game.run;
    title (g, "THE FALLEN LEAVE RITES BEHIND", 38.0f, 13.0f, kGilt);
    subtitle (g, "hover a rite to hear it on your track, click to take it", 58.0f);
    const int n = (int) run.offers.size();
    const float gap = 10.0f, w = ((float) getWidth() - 40.0f - gap * (float) (n - 1)) / (float) juce::jmax (1, n);
    for (int i = 0; i < n; ++i)
    {
        const auto& o = run.offers[(size_t) i];
        juce::String foot;
        for (auto& c : run.chain) if (c.module == o.module) foot = "you have it: empowers it to " + roman (juce::jmin (3, c.level + 1));
        if (foot.isEmpty() && (int) run.chain.size() >= kSlots) foot = "your chain is full: give one up";
        riteCard (g, { 20.0f + (float) i * (w + gap), 84.0f, w, 176.0f }, o, foot, [this, i] { game.run.chooseOffer (i); game.changed(); });
    }
    button (g, { (float) getWidth() / 2.0f - 80.0f, 272.0f, 160.0f, 28.0f }, "LEAVE THEM (+8 SOULS)", [this] { game.run.skipReward(); game.changed(); });
    message (g, { 12.0f, (float) getHeight() - 22.0f, (float) getWidth() - 24.0f, 18.0f });
}

void DescentPit::drawReplace (juce::Graphics& g, bool pick)
{
    auto& run = game.run;
    title (g, pick ? "EMPOWER WHICH RITE?" : "YOUR CHAIN IS FULL", 38.0f, 13.0f, kGilt);
    subtitle (g, pick ? juce::String ("it grows one level (III at most)") : juce::String ("give one up for ") + kModuleNames[run.pending.module] + " (blessings can only be purged)", 58.0f);
    const float w = ((float) getWidth() - 40.0f - 5.0f * 6.0f) / 6.0f;
    for (int i = 0; i < (int) run.chain.size(); ++i)
    {
        const auto& c = run.chain[(size_t) i];
        const bool ok = c.module < kFirstCurse && (! pick || c.level < 3);
        riteCard (g, { 20.0f + (float) i * (w + 6.0f), 84.0f, w, 176.0f }, c, "level " + roman (c.level), [this, i, pick]
        {
            if (pick) game.run.pickRite (i); else game.run.replaceSlot (i);
            game.changed();
        }, ok);
    }
    button (g, { (float) getWidth() / 2.0f - 80.0f, 272.0f, 160.0f, 28.0f }, pick ? "BACK" : "KEEP MY CHAIN", [this, pick]
    {
        if (pick) game.run.pickRite (-1); else game.run.replaceSlot (-1);
        game.changed();
    });
    message (g, { 12.0f, (float) getHeight() - 22.0f, (float) getWidth() - 24.0f, 18.0f });
}

void DescentPit::drawMarket (juce::Graphics& g)
{
    auto& run = game.run;
    title (g, "THE BLACK MARKET", 36.0f, 13.0f, kGilt);
    subtitle (g, "a demon spreads its wares on a slab: hover a rite to hear it", 56.0f);
    const float w = 118.0f;
    for (int i = 0; i < (int) run.offers.size(); ++i)
    {
        const auto& o = run.offers[(size_t) i];
        const juce::Rectangle<float> r (20.0f + (float) i * (w + 8.0f), 80.0f, w, 170.0f);
        if (o.module == mEmpty)
        {
            window (g, r, 0.45f, false, kGilt.withAlpha (0.5f));
            g.setFont (skc::sans (11.0f)); say (g, "sold", r, juce::Justification::centred, kInkDim);
            continue;
        }
        riteCard (g, r, o, juce::String (run.prices[(size_t) i]) + " souls", [this, i] { game.run.buyRite (i); game.changed(); }, run.souls >= run.prices[(size_t) i]);
    }
    relicCard (g, { 398.0f, 80.0f, 122.0f, 124.0f }, run.marketRelic, juce::String (run.relicPrice()) + " souls", [this] { game.run.buyRelic(); game.changed(); },
               run.marketRelic >= 0 && run.souls >= run.relicPrice());
    button (g, { 398.0f, 210.0f, 122.0f, 26.0f }, "PURGE A BLESSING (" + juce::String (run.purgePrice()) + ")", [this] { game.run.buyPurge(); game.changed(); },
            run.hasCurse() && ! run.marketPurgeUsed && run.souls >= run.purgePrice());
    button (g, { 398.0f, 240.0f, 122.0f, 26.0f }, "EMPOWER A RITE (" + juce::String (run.empowerPrice()) + ")", [this] { game.run.buyEmpower(); game.changed(); },
            ! run.marketEmpowerUsed && run.souls >= run.empowerPrice());
    button (g, { (float) getWidth() / 2.0f - 70.0f, 272.0f, 140.0f, 28.0f }, "LEAVE", [this] { game.run.leaveMarket(); game.changed(); });
    message (g, { 110.0f, (float) getHeight() - 22.0f, (float) getWidth() - 122.0f, 18.0f });
}

void DescentPit::drawEvent (juce::Graphics& g)
{
    auto& run = game.run;
    const auto& ev = Run::eventText (run.eventId);
    const auto box = juce::Rectangle<float> (40.0f, 44.0f, (float) getWidth() - 80.0f, 92.0f);
    window (g, box, 0.92f);
    title (g, juce::String (ev.title).toUpperCase(), 52.0f, 15.0f, kGilt);
    g.setFont (skc::sans (13.0f));
    say (g, ev.text, { 60.0f, 80.0f, (float) getWidth() - 120.0f, 50.0f }, juce::Justification::centred, kInk, 3);
    float y = 150.0f;
    for (int c = 0; c < 3; ++c)
    {
        if (ev.choice[c][0] == 0) continue;
        button (g, { 110.0f, y, (float) getWidth() - 220.0f, 32.0f }, ev.choice[c], [this, c] { game.run.eventChoice (c, game.meta); game.changed(); }, true, c == 0);
        y += 40.0f;
    }
}

void DescentPit::drawAltar (juce::Graphics& g)
{
    auto& run = game.run;
    title (g, "A BLACK ALTAR", 50.0f, 15.0f, kGilt);
    subtitle (g, "candles that never go out. Choose one gift.", 76.0f);
    button (g, { 120.0f, 186.0f, 145.0f, 44.0f }, "BLOOD OFFERING\n+" + juce::String (juce::jmax (1, run.maxHp * 3 / 10)) + " blood", [this] { game.run.altarHeal(); game.changed(); }, true, true);
    button (g, { 275.0f, 186.0f, 145.0f, 44.0f }, "EMPOWER A RITE\none level stronger", [this] { game.run.altarEmpower(); game.changed(); }, true, true);
}

void DescentPit::drawRelicChoice (juce::Graphics& g)
{
    auto& run = game.run;
    title (g, "THE BOSS FALLS. CLAIM A RELIC", 44.0f, 14.0f, kGilt);
    const int n = (int) run.relicOffers.size();
    const float w = 150.0f, gap = 12.0f, x0 = ((float) getWidth() - (float) n * w - (float) (n - 1) * gap) / 2.0f;
    for (int i = 0; i < n; ++i)
        relicCard (g, { x0 + (float) i * (w + gap), 86.0f, w, 140.0f }, run.relicOffers[(size_t) i], "take it", [this, i] { game.run.chooseRelic (i, game.meta); game.changed(); });
    if (n == 0) button (g, { (float) getWidth() / 2.0f - 70.0f, 140.0f, 140.0f, 30.0f }, "GO DEEPER", [this] { game.run.chooseRelic (-1, game.meta); game.changed(); });
    message (g, { 12.0f, (float) getHeight() - 22.0f, (float) getWidth() - 24.0f, 18.0f });
}

void DescentPit::drawEnd (juce::Graphics& g, bool won)
{
    auto& run = game.run;
    title (g, won ? "THE SURFACE IS YOURS" : "YOUR BLOOD RUNS OUT", 54.0f, 22.0f, won ? kGilt.brighter (0.2f) : juce::Colour (0xffff6a5a));
    const auto box = juce::Rectangle<float> (70.0f, 94.0f, (float) getWidth() - 140.0f, 94.0f);
    window (g, box, 0.92f);
    g.setFont (skc::sans (12.5f));
    say (g, juce::String (run.message), { 0.0f, 102.0f, (float) getWidth(), 18.0f }, juce::Justification::centred, kInk);
    say (g, "floors cleared " + juce::String (run.floorsCleared) + "  ·  elites " + juce::String (run.elitesKilled) + "  ·  bosses " + juce::String (run.bossesKilled),
         { 0.0f, 124.0f, (float) getWidth(), 18.0f }, juce::Justification::centred, kInk);
    say (g, "+" + juce::String (run.insightGained) + " insight  (" + juce::String (game.meta.insight) + " in all)", { 0.0f, 146.0f, (float) getWidth(), 18.0f },
         juce::Justification::centred, juce::Colour (0xff9fe0ff));
    g.setFont (skc::sans (10.5f));
    say (g, "the chain stays on your track: BIND THE BUILD (Run page) keeps it as a preset", { 0.0f, 166.0f, (float) getWidth(), 16.0f }, juce::Justification::centred, kInkDim);
    button (g, { 150.0f, 202.0f, 115.0f, 30.0f }, "NEW RUN", [this] { game.newRun (false); }, true, true);
    button (g, { 275.0f, 202.0f, 115.0f, 30.0f }, "DAILY DESCENT", [this] { game.newRun (true); });
}

void DescentPit::drawStart (juce::Graphics& g)
{
    title (g, "DESCENT", 50.0f, 34.0f, kGilt.brighter (0.15f));
    window (g, { 50.0f, 98.0f, (float) getWidth() - 100.0f, 64.0f }, 0.7f);   // backing, so the torch glow does not wash out the text
    g.setFont (skc::sans (13.0f));
    say (g, "You are a cultist going down. Every rite you take is an effect on your track, and the way you fight. "
            "Goblins and skeletons first; then the heroes come for you.", { 60.0f, 104.0f, (float) getWidth() - 120.0f, 52.0f }, juce::Justification::centred, kInk, 3);
    button (g, { 140.0f, 282.0f, 125.0f, 30.0f }, "BEGIN THE DESCENT", [this] { game.newRun (false); }, true, true);
    button (g, { 275.0f, 282.0f, 125.0f, 30.0f }, "DAILY DESCENT", [this] { game.newRun (true); });
    g.setFont (skc::sans (10.5f));
    say (g, juce::String ("difficulty: ") + kDifficulties[game.difficulty] + "  ·  or build freely in Sandbox (Run page)", { 0.0f, 320.0f, (float) getWidth(), 16.0f },
         juce::Justification::centred, kInkDim);
}

void DescentPit::drawSandbox (juce::Graphics& g)
{
    title (g, "SANDBOX", 66.0f, 16.0f, kGilt);
    const auto note = game.outsideNote.isNotEmpty() ? game.outsideNote
                    : juce::String ("Build freely on the CHAIN page: click a slot to choose a rite, drag its bar for the amount. Your run waits.");
    window (g, { 50.0f, 96.0f, (float) getWidth() - 100.0f, 76.0f }, 0.92f);
    g.setFont (skc::sans (12.5f));
    say (g, note, { 66.0f, 104.0f, (float) getWidth() - 132.0f, 60.0f }, juce::Justification::centred, kInk, 4);
    if (game.run.started && game.run.screen != scDead && game.run.screen != scVictory)
        button (g, { (float) getWidth() / 2.0f - 70.0f, 190.0f, 140.0f, 30.0f }, "RESUME RUN", [this] { game.setSandbox (false); }, true, true);
    else
        button (g, { (float) getWidth() / 2.0f - 70.0f, 190.0f, 140.0f, 30.0f }, "BEGIN A RUN", [this] { game.setSandbox (false); game.newRun (false); }, true, true);
}

//------------------------------------------------------------------------------
void DescentPit::paint (juce::Graphics& g)
{
    hots.clear();
    beginClip (g);
    drawStage (g);
    auto& run = game.run;
    if (run.sandbox) drawSandbox (g);
    else if (! run.started) drawStart (g);
    else
    {
        drawHeader (g);
        switch (run.screen)
        {
            case scMap: drawMap (g); break;
            case scFight: drawFight (g); break;
            case scReward: drawReward (g); break;
            case scReplace: drawReplace (g, false); break;
            case scPickRite: drawReplace (g, true); break;
            case scMarket: drawMarket (g); break;
            case scEvent: drawEvent (g); break;
            case scAltar: drawAltar (g); break;
            case scRelic: drawRelicChoice (g); break;
            case scDead: drawEnd (g, false); break;
            case scVictory: drawEnd (g, true); break;
            default: drawMap (g); break;
        }
    }
    endClip (g);
}

void DescentPit::mouseDown (const juce::MouseEvent& e)
{
    mouse = e.position;
    for (auto it = hots.rbegin(); it != hots.rend(); ++it)
        if (it->r.contains (e.position) && it->act) { auto act = it->act; act(); repaint(); return; }
}

void DescentPit::mouseMove (const juce::MouseEvent& e)
{
    mouse = e.position;
    bool any = false;
    for (auto& h : hots)
        if (h.r.contains (e.position))
        {
            any = true;
            if (h.hover) h.hover();
        }
    if (! any) game.audition (nullptr);
    setMouseCursor (any ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void DescentPit::mouseExit (const juce::MouseEvent&)
{
    mouse = { -100.0f, -100.0f };
    game.audition (nullptr);
}

//==============================================================================
ChainPanel::ChainPanel (DescentProcessor& p, DescentGame& g) : proc (p), game (g) { startTimerHz (10); }

void ChainPanel::paint (juce::Graphics& g)
{
    const auto& run = game.run;
    const bool sandbox = run.sandbox || ! run.started;
    g.setColour (skc::brass); g.setFont (skc::title (12.0f));
    g.drawText ("THE CHAIN", 0, 4, getWidth(), 16, juce::Justification::centredLeft, false);
    g.setColour (skc::dim); g.setFont (skc::sans (10.0f));
    g.drawText (sandbox ? "sandbox: click to choose, drag the bar" : "your track goes in at the top", 0, 4, getWidth(), 16, juce::Justification::centredRight, false);
    for (int s = 0; s < kSlots; ++s)
    {
        const auto r = slotRect (s);
        const int m = juce::jlimit (0, kNumModules - 1, juce::roundToInt (proc.getParam (slotType (s))));
        const float amt = proc.getParam (slotAmount (s)) / 100.0f;
        const int fam = familyOf (m);
        g.setColour (skc::panel.brighter (0.05f));
        g.fillRoundedRectangle (r, 3.0f);
        const float glow = game.view.slotLevel[(size_t) s];
        if (m != mEmpty && glow > 0.02f) { g.setColour (familyColour (fam).withAlpha (0.12f * glow)); g.fillRoundedRectangle (r, 3.0f); }
        g.setColour (m == mEmpty ? skc::line : familyColour (fam));
        g.fillRect (r.withWidth (5.0f));
        g.setColour (skc::line);
        g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
        g.setColour (m == mEmpty ? skc::dim : skc::text);
        g.setFont (skc::sans (13.0f, true));
        juce::String name = juce::String (s + 1) + "  " + (m == mEmpty ? juce::String ("empty") : juce::String (kModuleNames[m]));
        if (! sandbox && s < (int) run.chain.size() && run.chain[(size_t) s].module < kFirstCurse) name << "  " << roman (run.chain[(size_t) s].level);
        g.drawText (name, r.withTrimmedLeft (12.0f).withHeight (20.0f).translated (0.0f, 4.0f), juce::Justification::centredLeft, false);
        g.setFont (skc::sans (10.0f));
        g.setColour (skc::dim);
        juce::String sub = moduleBlurb (m);
        if (! sandbox && s < (int) run.chain.size() && m < kFirstCurse && m != mEmpty) sub = juce::String (kRarityNames[run.chain[(size_t) s].rarity]) + "  ·  " + sub;
        g.drawText (sub, r.withTrimmedLeft (12.0f).withTrimmedRight (70.0f).withY (r.getY() + 24.0f).withHeight (14.0f), juce::Justification::centredLeft, false);
        // the amount
        const auto bar = juce::Rectangle<float> (r.getX() + 12.0f, r.getBottom() - 12.0f, r.getWidth() - 90.0f, 5.0f);
        g.setColour (skc::bg); g.fillRect (bar);
        g.setColour (m == mEmpty ? skc::line : familyColour (fam).withAlpha (0.85f));
        g.fillRect (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, amt)));
        // up, down, cast out
        g.setColour (skc::dim); g.setFont (skc::sans (12.0f, true));
        g.drawText (juce::CharPointer_UTF8 ("\xe2\x96\xb2"), juce::Rectangle<float> (r.getRight() - 66.0f, r.getY() + 30.0f, 18.0f, 18.0f), juce::Justification::centred, false);
        g.drawText (juce::CharPointer_UTF8 ("\xe2\x96\xbc"), juce::Rectangle<float> (r.getRight() - 44.0f, r.getY() + 30.0f, 18.0f, 18.0f), juce::Justification::centred, false);
        g.drawText ("x", juce::Rectangle<float> (r.getRight() - 22.0f, r.getY() + 30.0f, 18.0f, 18.0f), juce::Justification::centred, false);
    }
    const int pm = juce::roundToInt (proc.getParam (pPreviewT));
    g.setFont (skc::sans (10.5f));
    g.setColour (pm > 0 ? skc::alert : skc::dim);
    g.drawText (pm > 0 ? juce::String ("auditioning: ") + kModuleNames[juce::jlimit (0, kNumModules - 1, pm)] : juce::String ("out to your track"),
                0, getHeight() - 22, getWidth(), 16, juce::Justification::centredLeft, false);
}

void ChainPanel::mouseDown (const juce::MouseEvent& e)
{
    auto& run = game.run;
    const bool sandbox = run.sandbox || ! run.started;
    for (int s = 0; s < kSlots; ++s)
    {
        const auto r = slotRect (s);
        if (! r.contains (e.position)) continue;
        const float bx = e.position.x - r.getX();
        const bool buttons = e.position.y > r.getY() + 28.0f && bx > r.getWidth() - 68.0f;
        if (buttons)
        {
            const int which = bx < r.getWidth() - 46.0f ? 0 : (bx < r.getWidth() - 24.0f ? 1 : 2);
            if (sandbox)
            {
                auto swapSlots = [this] (int a, int b)
                {
                    if (a < 0 || b < 0 || a >= kSlots || b >= kSlots) return;
                    const float ta = proc.getParam (slotType (a)), aa = proc.getParam (slotAmount (a));
                    proc.setParamFromUi (slotType (a), proc.getParam (slotType (b))); proc.setParamFromUi (slotAmount (a), proc.getParam (slotAmount (b)));
                    proc.setParamFromUi (slotType (b), ta); proc.setParamFromUi (slotAmount (b), aa);
                };
                if (which == 0) swapSlots (s, s - 1);
                else if (which == 1) swapSlots (s, s + 1);
                else { proc.setParamFromUi (slotType (s), 0.0f); proc.setParamFromUi (slotAmount (s), 0.0f); }
            }
            else if (s < (int) run.chain.size())
            {
                if (which == 0) run.moveRite (s, -1);
                else if (which == 1) run.moveRite (s, 1);
                else
                {
                    if (run.chain[(size_t) s].module >= kFirstCurse) { run.message = "A blessing can only be purged at the Black Market (or by a mirror)."; game.changed(); return; }
                    juce::PopupMenu m;
                    m.addItem (1, juce::String ("Cast out ") + kModuleNames[run.chain[(size_t) s].module] + " for good");
                    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [this, s] (int res)
                    {
                        if (res == 1 && game.run.removeRite (s)) game.changed();
                    });
                    return;
                }
                game.changed();
            }
            repaint();
            return;
        }
        if (! sandbox) return;
        // the amount bar
        if (e.position.y > r.getBottom() - 18.0f && bx > 8.0f && bx < r.getWidth() - 74.0f) { dragSlot = s; mouseDrag (e); return; }
        // choose a rite
        juce::PopupMenu menu, blessings;
        menu.addItem (1000, "Empty");
        for (int f = famDrive; f <= famDynamics; ++f)
        {
            juce::PopupMenu sub;
            for (int m = 1; m < kFirstCurse; ++m)
                if (familyOf (m) == f) sub.addItem (1000 + m, juce::String (kModuleNames[m]) + "  (" + moduleBlurb (m) + ")", game.meta.riteOpen (m),
                                                    juce::roundToInt (proc.getParam (slotType (s))) == m);
            menu.addSubMenu (kFamilyNames[f], sub);
        }
        for (int m = kFirstCurse; m < kNumModules; ++m) blessings.addItem (1000 + m, kModuleNames[m]);
        menu.addSubMenu ("Blessings (curses)", blessings);
        menu.addSeparator();
        menu.addItem (999, "(locked rites open with insight from runs)", false);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [this, s] (int res)
        {
            if (res < 1000) return;
            proc.setParamFromUi (slotType (s), (float) (res - 1000));
            if (res > 1000 && proc.getParam (slotAmount (s)) < 1.0f) proc.setParamFromUi (slotAmount (s), 40.0f);
            repaint();
        });
        return;
    }
}

void ChainPanel::mouseDrag (const juce::MouseEvent& e)
{
    if (dragSlot < 0) return;
    const auto r = slotRect (dragSlot);
    const float w = r.getWidth() - 90.0f;
    const float v = juce::jlimit (0.0f, 1.0f, (e.position.x - r.getX() - 12.0f) / w);
    if (auto* prm = proc.state->getParameter (proc.info (slotAmount (dragSlot)).id))
        prm->setValueNotifyingHost (prm->convertTo0to1 (v * 100.0f));
    repaint();
}

void ChainPanel::mouseUp (const juce::MouseEvent&) { dragSlot = -1; }

//==============================================================================
RelicPanel::RelicPanel (DescentProcessor& p, DescentGame& g) : proc (p), game (g) { startTimerHz (4); }

void RelicPanel::paint (juce::Graphics& g)
{
    const auto& run = game.run;
    const bool sandbox = run.sandbox || ! run.started;
    g.setColour (skc::brass); g.setFont (skc::title (12.0f));
    g.drawText (sandbox ? "RELICS THAT CHANGE THE SOUND" : "YOUR RELICS", 0, 4, getWidth(), 16, juce::Justification::centredLeft, false);
    float y = 28.0f;
    if (sandbox)
    {
        for (int i = 0; i <= rCandle; ++i)
        {
            const bool on = proc.getParam (pFifthBell + i) > 0.5f;
            const bool open = game.meta.relicOpen (i);
            const juce::Rectangle<float> r (0.0f, y, (float) getWidth(), 50.0f);
            g.setColour (on ? skc::brass.withAlpha (0.15f) : skc::panel);
            g.fillRoundedRectangle (r, 3.0f);
            g.setColour (on ? skc::brass : skc::line);
            g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);
            g.setColour (open ? skc::text : skc::dim);
            g.setFont (skc::sans (12.5f, true));
            g.drawText (juce::String (kRelics[i].name) + (open ? "" : "  (locked)"), r.reduced (8.0f, 4.0f).withHeight (18.0f), juce::Justification::centredLeft, false);
            g.setColour (skc::dim); g.setFont (skc::sans (10.0f));
            g.drawFittedText (kRelics[i].text, r.reduced (8.0f, 4.0f).withTrimmedTop (18.0f).toNearestInt(), juce::Justification::topLeft, 2, 0.85f);
            y += 55.0f;
        }
        return;
    }
    if (run.relics.empty())
    {
        g.setColour (skc::dim); g.setFont (skc::sans (12.0f));
        g.drawFittedText ("None yet. Elites carry them, bosses guard them, the Black Market sells them.", juce::Rectangle<int> (0, 30, getWidth(), 40), juce::Justification::topLeft, 3);
    }
    for (int rel : run.relics)
    {
        if (y > (float) getHeight() - 40.0f) break;
        g.setColour (skc::brass); g.setFont (skc::sans (12.5f, true));
        g.drawText (kRelics[rel].name, 0, (int) y, getWidth(), 16, juce::Justification::centredLeft, false);
        g.setColour (rel <= rCandle ? skc::steel : skc::dim); g.setFont (skc::sans (10.0f));
        g.drawFittedText (kRelics[rel].text, juce::Rectangle<int> (0, (int) y + 16, getWidth(), 26), juce::Justification::topLeft, 2, 0.85f);
        y += 44.0f;
    }
}

void RelicPanel::mouseDown (const juce::MouseEvent& e)
{
    const auto& run = game.run;
    if (! (run.sandbox || ! run.started)) return;
    const int i = (int) ((e.position.y - 28.0f) / 55.0f);
    if (i < 0 || i > rCandle || ! game.meta.relicOpen (i)) return;
    proc.setParamFromUi (pFifthBell + i, proc.getParam (pFifthBell + i) > 0.5f ? 0.0f : 1.0f);
    repaint();
}

//==============================================================================
RunPanel::RunPanel (DescentProcessor& p, DescentGame& g) : proc (p), game (g)
{
    for (auto* b : { &newRunB, &dailyB, &sandboxB, &bindB, &diffB }) addAndMakeVisible (*b);
    newRunB.onClick = [this] { game.newRun (false); };
    dailyB.onClick = [this] { game.newRun (true); };
    sandboxB.onClick = [this] { game.setSandbox (! game.run.sandbox); };
    diffB.onClick = [this] { game.difficulty = (game.difficulty + 1) % 3; repaint(); };
    bindB.onClick = [this]
    {
        auto* w = new juce::AlertWindow ("Bind the build", "Keep this chain as a preset of your own.", juce::MessageBoxIconType::NoIcon, this);
        w->addTextEditor ("name", game.run.started ? juce::String ("Act ") + roman (game.run.act + 1) + " build" : juce::String ("My build"));
        w->addButton ("Bind", 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        // made outside the callback: MSVC can't use `this` in a nested lambda's init-capture inside a constructor
        juce::Component::SafePointer<RunPanel> safe (this);
        w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int res)
        {
            if (safe == nullptr || res != 1) return;
            const auto name = w->getTextEditorContents ("name").trim();
            if (name.isNotEmpty()) safe->proc.saveUserPreset (name);
        }), true);
    };
    newRunB.setTooltip ("Start a new run (the one in progress is given up; its insight still counts).");
    dailyB.setTooltip ("Today's descent: everyone gets the same map and rewards.");
    sandboxB.setTooltip ("Build the chain freely, without the game. Your run waits.");
    bindB.setTooltip ("Save the chain you hear now as a preset of your own.");
    diffB.setTooltip ("How hard the next run is.");
    startTimerHz (4);
}

void RunPanel::resized()
{
    newRunB.setBounds (0, 196, 146, 28);
    dailyB.setBounds (152, 196, 146, 28);
    diffB.setBounds (0, 230, 146, 28);
    sandboxB.setBounds (152, 230, 146, 28);
    bindB.setBounds (0, 270, 298, 32);
}

void RunPanel::timerCallback()
{
    sandboxB.setButtonText (game.run.sandbox ? "RESUME RUN" : "SANDBOX");
    diffB.setButtonText (juce::String (kDifficulties[game.difficulty]).toUpperCase());
    repaint();
}

void RunPanel::paint (juce::Graphics& g)
{
    const auto& run = game.run;
    g.setColour (skc::brass); g.setFont (skc::title (12.0f));
    g.drawText ("THIS RUN", 0, 4, getWidth(), 16, juce::Justification::centredLeft, false);
    g.setFont (skc::sans (12.0f));
    juce::StringArray lines;
    if (! run.started) lines.add ("No run yet: begin one on the right.");
    else
    {
        lines.add (juce::String ("Act ") + roman (run.act + 1) + ", floor " + juce::String (run.floor + 1) + " of 8  ·  " + kActNames[run.act]);
        lines.add ("Blood " + juce::String (run.hp) + " / " + juce::String (run.maxHp) + "  ·  souls " + juce::String (run.souls));
        lines.add (juce::String (kDifficulties[run.difficulty]) + (run.daily ? "  ·  the daily descent" : "") + (run.sandbox ? "  ·  waiting (Sandbox)" : ""));
        lines.add ("Rites " + juce::String ((int) run.chain.size()) + " / 6  ·  relics " + juce::String ((int) run.relics.size()));
    }
    lines.add ({});
    lines.add ("Runs " + juce::String (game.meta.runs) + "  ·  escaped " + juce::String (game.meta.wins) + "  ·  deepest: act " + roman (game.meta.bestAct + 1)
               + ", floor " + juce::String (game.meta.bestFloor + 1));
    float y = 26.0f;
    for (auto& l : lines) { g.setColour (skc::text); g.drawText (l, 0, (int) y, getWidth(), 18, juce::Justification::centredLeft, false); y += 20.0f; }
    g.setColour (skc::dim); g.setFont (skc::sans (10.5f));
    g.drawFittedText ("Difficulty applies to the next run. Bind the build to keep the chain you hear as a preset.", juce::Rectangle<int> (0, 312, getWidth(), 32),
                      juce::Justification::topLeft, 2);
}

//==============================================================================
UnlockPanel::UnlockPanel (DescentGame& g) : game (g) { startTimerHz (2); }

void UnlockPanel::paint (juce::Graphics& g)
{
    const auto& meta = game.meta;
    g.setColour (skc::brass); g.setFont (skc::title (12.0f));
    g.drawText ("INSIGHT  " + juce::String (meta.insight), 0, 4, getWidth(), 16, juce::Justification::centredLeft, false);
    g.setColour (skc::dim); g.setFont (skc::sans (10.0f));
    g.drawText ("earned by every run, kept forever", 0, 4, getWidth(), 16, juce::Justification::centredRight, false);
    struct Item { juce::String name; int cost; bool rite; };
    std::vector<Item> items;
    for (auto& u : kRiteUnlocks) items.push_back ({ kModuleNames[u.module], u.cost, true });
    for (int i = 0; i < kNumRelics; ++i) if (kRelics[i].unlock > 0) items.push_back ({ kRelics[i].name, kRelics[i].unlock, false });
    std::sort (items.begin(), items.end(), [] (const Item& a, const Item& b) { return a.cost < b.cost; });
    float y = 26.0f;
    for (auto& it : items)
    {
        if (y > (float) getHeight() - 16.0f) break;
        const bool open = meta.insight >= it.cost;
        g.setColour (open ? skc::text : skc::dim);
        g.setFont (skc::sans (11.5f, open));
        g.drawText ((open ? juce::String ("+ ") : juce::String ("   ")) + it.name + (it.rite ? "" : "  (relic)"), 0, (int) y, getWidth() - 50, 15, juce::Justification::centredLeft, false);
        g.setColour (open ? skc::brass : skc::dim);
        g.drawText (open ? juce::String ("open") : juce::String (it.cost), getWidth() - 50, (int) y, 50, 15, juce::Justification::centredRight, false);
        y += 15.5f;
    }
}

//==============================================================================
DescentEditor::DescentEditor (DescentProcessor& p)
    : Editor (p, { "Des", "cent", "a roguelite: the chain you build on the way down is your effect",
                   "DESCENT", "ROGUELITE EFFECT CHAIN", { "CHAIN", "RELICS", "RUN", "UNLOCKS", "OUTPUT" }, sk::ui::Emblem::stairs, 1, "BOOK III" }),
      typed (p), game (p), pit (p, game)
{
    setMap (pit);
    knob (pMix);
    knob (pIntensity);
    knob (pTone);
    knob (pWidth);
    knob (pOutput);

    custom (0, std::make_unique<ChainPanel> (p, game), 436);
    custom (1, std::make_unique<RelicPanel> (p, game), 436);
    custom (2, std::make_unique<RunPanel> (p, game), 360);
    custom (3, std::make_unique<UnlockPanel> (game), 436);

    heading (4, "OUTPUT");
    row (4, pOutput);
    row (4, pCeiling);
    row (4, pMix);
    outputSection (4);
    finish();
}

void DescentEditor::tick() {}

void DescentEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    const auto& run = game.run;
    if (! run.started || run.sandbox)
    {
        labels.add ("MODE"); values.add (run.sandbox ? "Sandbox" : "No run");
        labels.add ("INSIGHT"); values.add (juce::String (game.meta.insight));
    }
    else
    {
        labels.add ("ACT"); values.add (roman (run.act + 1));
        labels.add ("FLOOR"); values.add (juce::String (run.floor + 1) + " / 8");
        labels.add ("BLOOD"); values.add (juce::String (run.hp));
        labels.add ("SOULS"); values.add (juce::String (run.souls));
    }
    rightLabel = "BPM";
    rightValue = juce::String (juce::roundToInt (game.view.bpm));
}
