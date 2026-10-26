#include "GauntletEditor.h"

using namespace gnt;

namespace
{
    void gauntletPalette()
    {
        // Classic: an arcade at night - deep navy, cabinet teal, coin gold
        skc::classic() = { juce::Colour (0xff0e1116), juce::Colour (0xff151a21), juce::Colour (0xff111720), juce::Colour (0xff2a3341),
                           juce::Colour (0xff3a4556), juce::Colour (0xffe2e8f0), juce::Colour (0xff8d98a8), juce::Colour (0xff4fc3b4),
                           juce::Colour (0xffe8b84a), juce::Colour (0xffe0607e), juce::Colour (0xff23303a), juce::Colour (0xfff4fffd),
                           juce::Colour (0xffffd166), juce::Colour (0xff151a21), juce::Colour (0xff22413f) };
        // Grimoire: this plugin's own colour (ember belongs to Warband)
        skc::grimoireAccent() = { juce::Colour (0xff3fae9f), juce::Colour (0xff76dccd), juce::Colour (0xffd9ad4f), juce::Colour (0xff0f2320) };
    }

    const juce::Colour kIngredient[5] = { juce::Colour (0xffe8743a), juce::Colour (0xffe8dcc0), juce::Colour (0xff7fd6ef),
                                          juce::Colour (0xff8fd14f), juce::Colour (0xff7d8f4a) };

    const char* effectName (int e)
    {
        static const char* n[5] = { "Repeat", "Reverse", "Half Speed", "Double Speed", "Fading Stutter" };
        return n[juce::jlimit (0, 4, e)];
    }

    juce::String beatsText (float b)
    {
        if (std::abs (b - 1.0f / 3.0f) < 0.01f) return "1/3 beat";
        if (std::abs (b - 1.0f / 6.0f) < 0.01f) return "1/6 beat";
        if (b < 1.0f) return "1/" + juce::String (juce::roundToInt (1.0f / b)) + " beat";
        return juce::String (b, b == std::floor (b) ? 0 : 1) + (b == 1.0f ? " beat" : " beats");
    }
}

juce::AudioProcessorEditor* GauntletTraits::createEditor (sk::SkProcessorBase& p)
{
    gauntletPalette();
    return sk::ui::makeEditor<GauntletEditor> (static_cast<GauntletProcessor&> (p));
}

//==============================================================================
GauntletMap::GauntletMap (GauntletProcessor& p) : MapBase (p), typed (p)
{
    for (int s = 0; s < 4; ++s)
        if ((int) std::lround (param (pSlot1 + s)) != gameOff) { focus = s; break; }
}

int GauntletMap::focusedGame() const { return juce::jlimit (0, numGames - 1, (int) std::lround (param (pSlot1 + focus))); }

juce::Rectangle<float> GauntletMap::arena() const
{
    return { 12.0f, 12.0f, (float) getWidth() - 24.0f, (float) getHeight() - 128.0f };
}

juce::Rectangle<float> GauntletMap::slotBox (int s) const
{
    const float y = (float) getHeight() - 106.0f, h = 94.0f;
    const float x0 = 44.0f, x1 = (float) getWidth() - 44.0f, gap = 18.0f;
    const float w = (x1 - x0 - gap * 3.0f) / 4.0f;
    return { x0 + (float) s * (w + gap), y, w, h };
}

juce::Rectangle<float> GauntletMap::slotArrow (int s) const
{
    const auto b = slotBox (s);
    return { b.getRight() - 24.0f, b.getY() + 4.0f, 20.0f, 18.0f };
}

void GauntletMap::tick()
{
    haveView = typed.copyView (view) || haveView;
    if (! haveView) return;

    // ball trails (screen space)
    const auto box = ricochetBox (arena());
    for (int i = 0; i < Dsp::NB; ++i)
    {
        auto& t = trail[(size_t) i];
        if (view.ballE[(size_t) i] <= 0.0f) { trailN[(size_t) i] = 0; continue; }
        const juce::Point<float> p (box.getX() + view.ball[(size_t) (i * 2)] * box.getWidth(), box.getY() + view.ball[(size_t) (i * 2 + 1)] * box.getHeight());
        if (trailN[(size_t) i] > 0 && t[0].getDistanceFrom (p) > box.getWidth() * 0.3f) trailN[(size_t) i] = 0;   // a new ball
        for (int k = (int) t.size() - 1; k > 0; --k) t[(size_t) k] = t[(size_t) (k - 1)];
        t[0] = p;
        trailN[(size_t) i] = juce::jmin ((int) t.size(), trailN[(size_t) i] + 1);
    }

    for (auto& j : jarFlash) j *= 0.88f;

    // cauldron bubbles
    if (focusedGame() == gameCauldron)
    {
        const auto pot = potRect (arena());
        const int newPops = view.pops - lastPops;
        int spawn = juce::jlimit (0, 6, newPops) + (rnd.nextFloat() < view.boil * 1.5f + 0.08f * view.heat ? 1 : 0);
        for (auto& b : bubbles)
        {
            if (b.life > 0.0f)
            {
                b.y -= 0.6f + b.r * 0.15f;
                b.x += std::sin ((float) time * 3.0f + b.r) * 0.3f;
                b.life -= 0.03f;
                continue;
            }
            if (spawn <= 0) continue;
            --spawn;
            b.x = pot.getCentreX() + (rnd.nextFloat() - 0.5f) * pot.getWidth() * 0.7f;
            b.y = pot.getY() + 6.0f;
            b.r = 2.0f + rnd.nextFloat() * 5.0f * (0.4f + view.boil);
            b.life = 1.0f;
        }
    }
    lastPops = view.pops;

    // dice tumbling for a moment after each roll
    rollAge += 1.0f / 30.0f;
    if (view.rollCount != lastRoll) { lastRoll = view.rollCount; rollAge = 0.0f; }
    if (rollAge < 0.28f) for (auto& f : tumble) f = 1 + rnd.nextInt (6);
}

//==============================================================================
void GauntletMap::drawScreen (juce::Graphics& g, juce::Rectangle<float> a, const juce::String& title, const juce::String& hint)
{
    g.setColour (skc::bg.withAlpha (0.55f));
    g.fillRoundedRectangle (a, 8.0f);
    // scanlines
    g.setColour (skc::text.withAlpha (0.025f));
    for (float y = a.getY() + 2.0f; y < a.getBottom(); y += 3.0f) g.fillRect (a.getX(), y, a.getWidth(), 1.0f);
    g.setColour (skc::brass.withAlpha (0.45f));
    g.drawRoundedRectangle (a.reduced (0.5f), 8.0f, 1.2f);
    g.setColour (skc::brass);
    g.setFont (skc::title (13.0f));
    g.drawText (title, a.reduced (14.0f, 8.0f).withHeight (18.0f), juce::Justification::centredLeft, false);
    if (hint.isNotEmpty())
        infoBox (g, { a.getRight() - 210.0f, a.getY() + 8.0f, 200.0f, 22.0f }, hint);
}

juce::Rectangle<float> GauntletMap::ricochetBox (juce::Rectangle<float> a) const
{
    const float side = juce::jmin (a.getWidth() - 170.0f, a.getHeight() - 84.0f);
    return juce::Rectangle<float> (side, side).withCentre ({ a.getCentreX(), a.getCentreY() + 10.0f });
}

void GauntletMap::drawRicochet (juce::Graphics& g, juce::Rectangle<float> a)
{
    const bool drop = (int) std::lround (param (pRcMode)) == 1;
    drawScreen (g, a, "RICOCHET", drop ? "Click: drop a ball" : "Click: nudge the ball");
    const auto box = ricochetBox (a);

    // walls, flashing when hit (left, right, top, bottom)
    const juce::Line<float> walls[4] = { { box.getTopLeft(), box.getBottomLeft() }, { box.getTopRight(), box.getBottomRight() },
                                         { box.getTopLeft(), box.getTopRight() }, { box.getBottomLeft(), box.getBottomRight() } };
    for (int w = 0; w < 4; ++w)
    {
        const float f = view.wallFlash[(size_t) w];
        g.setColour (skc::line.interpolatedWith (skc::brass, juce::jlimit (0.0f, 1.0f, 0.2f + f)));
        g.drawLine (walls[w], 2.0f + 3.0f * f);
        if (f > 0.05f)
        {
            g.setColour (skc::brass.withAlpha (0.15f * f));
            g.drawLine (walls[w], 10.0f * f);
        }
    }
    const char* wallTone[4] = { "MID", "MID", "BRIGHT", "DARK" };
    g.setColour (skc::dim.withAlpha (0.6f));
    g.setFont (skc::sans (8.5f, true));
    g.drawText (wallTone[2], box.withHeight (12.0f).translated (0.0f, -14.0f), juce::Justification::centred, false);
    g.drawText (wallTone[3], box.withY (box.getBottom() + 2.0f).withHeight (12.0f), juce::Justification::centred, false);

    // bumper
    if (view.bumperR > 0.0f)
    {
        const float r = view.bumperR * box.getWidth();
        const auto c = box.getCentre();
        glow (g, c, r * 1.8f, skc::steel, 0.1f + 0.5f * view.bumperFlash);
        g.setColour (skc::steel.withAlpha (0.25f + 0.5f * view.bumperFlash));
        g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
        g.setColour (skc::steel);
        g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.5f);
    }

    // hit ripples
    for (int i = 0; i < Dsp::NHIT; ++i)
    {
        const float age = view.hits[(size_t) (i * 3 + 2)];
        if (age > 0.6f) continue;
        const juce::Point<float> p (box.getX() + view.hits[(size_t) (i * 3)] * box.getWidth(), box.getY() + view.hits[(size_t) (i * 3 + 1)] * box.getHeight());
        const float r = 4.0f + age * 50.0f;
        g.setColour (skc::spark.withAlpha (0.6f * (1.0f - age / 0.6f)));
        g.drawEllipse (p.x - r, p.y - r, r * 2.0f, r * 2.0f, 1.2f);
    }

    // balls with trails
    for (int i = 0; i < Dsp::NB; ++i)
    {
        const float e = view.ballE[(size_t) i];
        if (e <= 0.0f || trailN[(size_t) i] == 0) continue;
        const auto& t = trail[(size_t) i];
        for (int k = trailN[(size_t) i] - 1; k > 0; --k)
        {
            g.setColour (skc::brass.withAlpha (0.35f * (1.0f - (float) k / (float) t.size()) * e));
            g.drawLine (juce::Line<float> (t[(size_t) k], t[(size_t) (k - 1)]), 3.0f);
        }
        glow (g, t[0], 16.0f, skc::brass, 0.4f * e);
        g.setColour (skc::spark);
        g.fillEllipse (t[0].x - 5.0f, t[0].y - 5.0f, 10.0f, 10.0f);
    }

    // readouts
    g.setFont (skc::sans (10.5f));
    g.setColour (skc::dim);
    const auto side = a.withTrimmedTop (40.0f).reduced (14.0f, 6.0f);
    juce::String left = drop ? "DROP\nInput hits drop balls.\nEach bounce replays\nthat moment." : "PINBALL\nPattern " + juce::String (kPatterns[juce::jlimit (0, 6, view.pattern)]);
    if (! drop) left << (param (pRcSync) > 0.5f ? "\nSynced " + juce::String (kDivs[juce::jlimit (0, 5, (int) std::lround (param (pRcDiv)))]) : "\nFree " + juce::String (param (pRcRate), 2) + " Hz");
    g.drawFittedText (left, side.withWidth (120.0f).toNearestInt(), juce::Justification::topLeft, 6, 0.8f);
    juce::String right = "Echo " + juce::String (juce::roundToInt (param (pRcEcho))) + " ms\nGrain " + juce::String (juce::roundToInt (param (pRcGrain)))
                       + " ms\nFeedback " + juce::String (juce::roundToInt (param (pRcFeedback))) + " %";
    g.drawFittedText (right, side.withTrimmedLeft (side.getWidth() - 120.0f).toNearestInt(), juce::Justification::topRight, 6, 0.8f);
}

void GauntletMap::drawFishing (juce::Graphics& g, juce::Rectangle<float> a)
{
    static const char* states[7] = { "REELED IN", "CASTING", "WAITING FOR A BITE", "BITE!", "FIGHT!", "CAUGHT!", "LINE SNAPPED" };
    const bool autoFish = view.fsAuto;
    juce::String hint = autoFish ? "Auto fishing (click: cast or strike)" : "Click: cast, then strike on a bite";
    drawScreen (g, a, "FISHING", hint);
    auto in = a.reduced (6.0f).withTrimmedTop (30.0f);
    const float waterY = in.getY() + in.getHeight() * 0.22f;
    const float bottomY = in.getBottom() - 8.0f;

    // sky and water
    g.setGradientFill (juce::ColourGradient (skc::steel.withAlpha (0.18f), in.getX(), waterY, skc::bg.withAlpha (0.0f), in.getX(), bottomY, false));
    g.fillRect (juce::Rectangle<float> (in.getX(), waterY, in.getWidth(), bottomY - waterY));
    juce::Path wave;
    wave.startNewSubPath (in.getX(), waterY);
    for (float x = in.getX(); x <= in.getRight(); x += 8.0f)
        wave.lineTo (x, waterY + 2.0f * std::sin (x * 0.05f + (float) time * 2.0f));
    g.setColour (skc::steel.withAlpha (0.7f));
    g.strokePath (wave, juce::PathStrokeType (1.5f));

    // depth scale (the cutoff)
    const float depthPx = bottomY - waterY - 20.0f;
    auto yFor = [&] (float d) { return waterY + 8.0f + juce::jlimit (0.0f, 1.15f, d) / 1.15f * depthPx; };
    g.setFont (skc::sans (8.5f, true));
    for (int k = 0; k <= 4; ++k)
    {
        const float yy = yFor ((float) k / 4.0f * 1.15f);
        g.setColour (skc::line.withAlpha (0.5f));
        g.fillRect (in.getRight() - 46.0f, yy, 8.0f, 1.0f);
    }
    g.setColour (skc::dim);
    g.drawText ("BRIGHT", juce::Rectangle<float> (in.getRight() - 70.0f, waterY + 2.0f, 60.0f, 12.0f), juce::Justification::centredRight, false);
    g.drawText ("DARK", juce::Rectangle<float> (in.getRight() - 70.0f, bottomY - 18.0f, 60.0f, 12.0f), juce::Justification::centredRight, false);

    // rod and dock
    const juce::Point<float> dock (in.getX() + 18.0f, waterY - 8.0f);
    g.setColour (skc::tree.brighter (0.4f));
    g.fillRect (in.getX(), waterY - 6.0f, 70.0f, 6.0f);
    const juce::Point<float> tip (in.getX() + 96.0f, waterY - 62.0f - 10.0f * view.tension);
    g.setColour (skc::brass.darker (0.2f));
    g.drawLine (juce::Line<float> (dock, tip), 3.0f);

    // bobber: flies out on a cast, rides the water, jerks on a bite
    const float bx = in.getX() + in.getWidth() * (0.38f + 0.32f * view.castDepth);
    juce::Point<float> bob (bx, waterY - 3.0f + 3.0f * std::sin ((float) time * 2.2f));
    if (view.fsState == 1)
    {
        const float u = juce::jlimit (0.0f, 1.0f, view.stateTime / 0.5f);
        bob = { tip.x + (bx - tip.x) * u, tip.y + (waterY - tip.y) * u - 60.0f * std::sin (u * juce::MathConstants<float>::pi) };
    }
    if (view.fsState == 0 || view.fsState >= 5) bob = { tip.x + 4.0f, tip.y + 30.0f };
    if (view.fsState == 3) bob.y += 6.0f * std::abs (std::sin ((float) time * 40.0f));
    const juce::Point<float> hook (bob.x + (view.fsState == 4 ? 14.0f * std::sin ((float) time * 9.0f) : 0.0f), yFor (view.depth));

    // line: tip to bobber, sagging when slack; bobber to hook
    {
        juce::Path line;
        line.startNewSubPath (tip);
        const float slack = (1.0f - view.tension) * 30.0f;
        line.quadraticTo ((tip.x + bob.x) * 0.5f, juce::jmax (tip.y, bob.y) + slack, bob.x, bob.y);
        if (view.fsState >= 2 && view.fsState <= 4) line.lineTo (hook);
        const auto lc = skc::text.withAlpha (0.55f).interpolatedWith (skc::rust, view.tension);
        g.setColour (lc);
        g.strokePath (line, juce::PathStrokeType (1.0f + view.tension));
    }
    g.setColour (skc::rust);
    g.fillEllipse (bob.x - 5.0f, bob.y - 5.0f, 10.0f, 10.0f);
    g.setColour (skc::text);
    g.fillEllipse (bob.x - 5.0f, bob.y - 5.0f, 10.0f, 4.0f);

    // fish: a few lazy ones, or the one on the line
    auto fish = [&] (juce::Point<float> p, float s, float dir, float alpha)
    {
        juce::Path f;
        f.addEllipse (-s, -s * 0.45f, s * 2.0f, s * 0.9f);
        f.addTriangle (s * 0.8f, 0.0f, s * 1.6f, -s * 0.5f, s * 1.6f, s * 0.5f);
        g.setColour (skc::steel.withAlpha (alpha));
        g.fillPath (f, juce::AffineTransform::scale (dir, 1.0f).translated (p));
    };
    if (view.fsState == 3 || view.fsState == 4)
        fish (hook.translated (12.0f, 6.0f), 14.0f, std::sin ((float) time * 6.0f) > 0.0f ? 1.0f : -1.0f, 0.85f);
    else
        for (int k = 0; k < 3; ++k)
        {
            const float ph = (float) time * (0.08f + 0.03f * (float) k) + (float) k * 1.7f;
            const float x = in.getX() + 120.0f + (in.getWidth() - 220.0f) * (0.5f + 0.5f * std::sin (ph));
            const float y = yFor (0.35f + 0.25f * (float) k + 0.05f * std::sin (ph * 3.0f));
            fish ({ x, y }, 8.0f + 2.0f * (float) k, std::cos (ph) > 0.0f ? -1.0f : 1.0f, 0.3f);
        }

    // tension gauge
    {
        const juce::Rectangle<float> gauge (in.getRight() - 26.0f, waterY + 10.0f, 10.0f, depthPx - 10.0f);
        g.setColour (skc::panel);
        g.fillRoundedRectangle (gauge, 3.0f);
        g.setColour (skc::rust.withAlpha (0.35f));
        g.fillRect (gauge.withHeight (gauge.getHeight() * 0.1f));
        const float h = gauge.getHeight() * juce::jlimit (0.0f, 1.0f, view.tension);
        g.setColour (view.tension > 0.9f ? skc::rust : skc::brass);
        g.fillRoundedRectangle (gauge.withTrimmedTop (gauge.getHeight() - h), 3.0f);
        g.setColour (skc::dim);
        g.setFont (skc::sans (8.0f, true));
        g.drawText ("LINE", gauge.withY (gauge.getBottom() + 2.0f).withHeight (10.0f).expanded (10.0f, 0.0f), juce::Justification::centred, false);
    }

    // state, score and cutoff
    g.setColour (view.fsState == 5 ? skc::brass : (view.fsState == 6 ? skc::rust : skc::text));
    g.setFont (skc::title (15.0f));
    g.drawText (states[juce::jlimit (0, 6, view.fsState)], juce::Rectangle<float> (in.getX() + 120.0f, in.getY() + 4.0f, in.getWidth() - 240.0f, 20.0f),
                juce::Justification::centred, false);
    g.setFont (skc::sans (10.5f));
    g.setColour (skc::dim);
    const juce::String hz = view.cutoff >= 1000.0f ? juce::String (view.cutoff / 1000.0f, 1) + " kHz" : juce::String (juce::roundToInt (view.cutoff)) + " Hz";
    g.drawText ("Caught " + juce::String (view.caught) + "   Lost " + juce::String (view.lost) + "   Cutoff " + hz,
                juce::Rectangle<float> (in.getX() + 120.0f, in.getY() + 24.0f, in.getWidth() - 240.0f, 14.0f), juce::Justification::centred, false);
}

juce::Rectangle<float> GauntletMap::potRect (juce::Rectangle<float> a) const
{
    return juce::Rectangle<float> (200.0f, 120.0f).withCentre ({ a.getCentreX(), a.getY() + a.getHeight() * 0.5f });
}

juce::Rectangle<float> GauntletMap::jarBox (int i, juce::Rectangle<float> a) const
{
    const float w = 64.0f, gap = 16.0f, total = w * 5.0f + gap * 4.0f;
    return { a.getCentreX() - total * 0.5f + (float) i * (w + gap), a.getBottom() - 70.0f, w, 60.0f };
}

void GauntletMap::drawCauldron (juce::Graphics& g, juce::Rectangle<float> a)
{
    drawScreen (g, a, "ALCHEMY CAULDRON", "Click a jar: drop a dose. Drag the pot");
    const auto pot = potRect (a);

    // the brew's colour: the ingredients, by weight
    float sum = 0.0f;
    for (auto w : view.weights) sum += w;
    juce::Colour brew = skc::panel;
    if (sum > 0.001f)
    {
        float r = 0, gg = 0, b = 0;
        for (int i = 0; i < 5; ++i)
        {
            const float k = view.weights[(size_t) i] / sum;
            r += kIngredient[i].getFloatRed() * k; gg += kIngredient[i].getFloatGreen() * k; b += kIngredient[i].getFloatBlue() * k;
        }
        brew = juce::Colour::fromFloatRGBA (r, gg, b, 1.0f);
    }

    // fire under the pot
    const int flames = 3 + juce::roundToInt (view.heat * 9.0f);
    for (int k = 0; k < flames; ++k)
    {
        const float x = pot.getX() + 20.0f + (pot.getWidth() - 40.0f) * ((float) k + 0.5f) / (float) flames;
        const float h = (10.0f + 26.0f * view.heat) * (0.7f + 0.3f * std::sin ((float) time * 9.0f + (float) k * 1.3f));
        juce::Path f;
        f.startNewSubPath (x - 6.0f, pot.getBottom() + 22.0f);
        f.quadraticTo (x - 4.0f, pot.getBottom() + 22.0f - h * 0.6f, x, pot.getBottom() + 22.0f - h);
        f.quadraticTo (x + 4.0f, pot.getBottom() + 22.0f - h * 0.6f, x + 6.0f, pot.getBottom() + 22.0f);
        f.closeSubPath();
        g.setColour (kIngredient[0].withAlpha (0.7f));
        g.fillPath (f);
    }

    // the pot
    glow (g, pot.getCentre(), pot.getWidth() * 0.8f, brew, 0.08f + 0.25f * view.boil);
    juce::Path body;
    body.addRoundedRectangle (pot.getX(), pot.getY() + 10.0f, pot.getWidth(), pot.getHeight() - 10.0f, 50.0f);
    g.setColour (skc::panel.brighter (0.15f));
    g.fillPath (body);
    g.setColour (skc::line.brighter (0.3f));
    g.strokePath (body, juce::PathStrokeType (2.0f));
    // the brew's surface
    const auto surf = juce::Rectangle<float> (pot.getX() + 8.0f, pot.getY() + 2.0f, pot.getWidth() - 16.0f, 22.0f);
    g.setColour (brew.withAlpha (0.9f));
    g.fillEllipse (surf);
    g.setColour (brew.brighter (0.5f).withAlpha (0.5f));
    g.drawEllipse (surf, 1.0f);
    // the ladle stirs
    {
        const float ang = view.stirPhase * juce::MathConstants<float>::twoPi;
        const juce::Point<float> c = surf.getCentre();
        const juce::Point<float> e (c.x + std::cos (ang) * surf.getWidth() * 0.35f, c.y + std::sin (ang) * surf.getHeight() * 0.35f);
        g.setColour (skc::tree.brighter (0.6f));
        g.drawLine (e.x, e.y, e.x + 18.0f, e.y - 70.0f, 4.0f);
    }
    // bubbles
    for (auto& b : bubbles)
        if (b.life > 0.0f)
        {
            g.setColour (brew.brighter (0.6f).withAlpha (0.7f * b.life));
            g.drawEllipse (b.x - b.r, b.y - b.r, b.r * 2.0f, b.r * 2.0f, 1.2f);
        }
    // steam when it boils over
    if (view.boil > 0.05f)
        for (int k = 0; k < 4; ++k)
        {
            const float ph = std::fmod ((float) time * 0.4f + (float) k * 0.25f, 1.0f);
            const float x = pot.getCentreX() + std::sin (ph * 6.0f + (float) k) * 30.0f;
            const float y = pot.getY() - ph * 70.0f;
            g.setColour (skc::text.withAlpha (0.12f * view.boil * (1.0f - ph) * 3.0f));
            g.fillEllipse (x - 10.0f - ph * 10.0f, y - 6.0f, 20.0f + ph * 20.0f, 12.0f + ph * 6.0f);
        }

    // drive meter
    g.setColour (skc::dim);
    g.setFont (skc::sans (9.5f, true));
    g.drawText ("HEAT " + juce::String (juce::roundToInt (view.heat * 100.0f)) + " %   BOIL " + juce::String (juce::roundToInt (view.boil * 100.0f)) + " %",
                juce::Rectangle<float> (pot.getX() - 40.0f, pot.getY() - 34.0f, pot.getWidth() + 80.0f, 12.0f), juce::Justification::centred, false);

    // the jars
    for (int i = 0; i < 5; ++i)
    {
        const auto j = jarBox (i, a);
        const float fill = juce::jlimit (0.0f, 1.0f, (param (pCdEmber + i) / 100.0f + view.doses[(size_t) i]) / 1.5f);
        g.setColour (skc::panel);
        g.fillRoundedRectangle (j.withTrimmedTop (10.0f), 6.0f);
        g.setColour (kIngredient[i].withAlpha (0.75f));
        g.fillRoundedRectangle (j.withTrimmedTop (10.0f + (j.getHeight() - 14.0f) * (1.0f - fill)).reduced (3.0f, 2.0f), 4.0f);
        g.setColour (jarFlash[(size_t) i] > 0.05f ? skc::spark : skc::line.brighter (0.4f));
        g.drawRoundedRectangle (j.withTrimmedTop (10.0f), 6.0f, 1.2f + 2.0f * jarFlash[(size_t) i]);
        g.fillRoundedRectangle (j.withHeight (10.0f).reduced (14.0f, 1.0f), 2.0f);
        g.setColour (skc::text);
        g.setFont (skc::sans (9.0f, true));
        g.drawText (kIngredients[i], j.withY (j.getBottom() - 16.0f).withHeight (14.0f), juce::Justification::centred, false);
    }
}

void GauntletMap::drawDie (juce::Graphics& g, juce::Point<float> c, float size, int face, float rot, bool lit)
{
    const auto tr = juce::AffineTransform::rotation (rot, c.x, c.y);
    juce::Path d;
    d.addRoundedRectangle (c.x - size * 0.5f, c.y - size * 0.5f, size, size, size * 0.16f);
    g.setColour (lit ? skc::text : skc::text.withAlpha (0.45f));
    g.fillPath (d, tr);
    g.setColour (skc::line);
    g.strokePath (d, juce::PathStrokeType (1.5f), tr);
    static const float pip[7][6][2] = {
        {}, { { 0, 0 } }, { { -1, -1 }, { 1, 1 } }, { { -1, -1 }, { 0, 0 }, { 1, 1 } },
        { { -1, -1 }, { 1, -1 }, { -1, 1 }, { 1, 1 } }, { { -1, -1 }, { 1, -1 }, { 0, 0 }, { -1, 1 }, { 1, 1 } },
        { { -1, -1 }, { 1, -1 }, { -1, 0 }, { 1, 0 }, { -1, 1 }, { 1, 1 } } };
    face = juce::jlimit (1, 6, face);
    g.setColour (lit ? skc::bg : skc::bg.withAlpha (0.6f));
    for (int i = 0; i < face; ++i)
    {
        juce::Point<float> p (c.x + pip[face][i][0] * size * 0.26f, c.y + pip[face][i][1] * size * 0.26f);
        p.applyTransform (tr);
        g.fillEllipse (p.x - size * 0.08f, p.y - size * 0.08f, size * 0.16f, size * 0.16f);
    }
}

void GauntletMap::drawDice (juce::Graphics& g, juce::Rectangle<float> a)
{
    drawScreen (g, a, "DICE TOWER", "Click: roll now");
    auto in = a.reduced (16.0f).withTrimmedTop (30.0f);

    // the tower
    const juce::Rectangle<float> tower (in.getX() + 10.0f, in.getY() + 10.0f, 90.0f, in.getHeight() - 70.0f);
    g.setColour (skc::panel.brighter (0.1f));
    g.fillRect (tower);
    g.setColour (skc::line.brighter (0.3f));
    g.drawRect (tower, 1.5f);
    for (int k = 0; k < 4; ++k)
        g.fillRect (tower.getX() + (float) k * 24.0f, tower.getY() - 10.0f, 16.0f, 10.0f);
    // baffles inside
    for (int k = 0; k < 4; ++k)
    {
        const float y = tower.getY() + 30.0f + (float) k * (tower.getHeight() - 50.0f) / 4.0f;
        const bool l = k % 2 == 0;
        g.drawLine (l ? tower.getX() : tower.getRight(), y, tower.getCentreX() + (l ? 14.0f : -14.0f), y + 16.0f, 2.0f);
    }
    // a chute out to the tray
    const juce::Rectangle<float> tray (tower.getRight() + 30.0f, in.getY() + 40.0f, in.getRight() - tower.getRight() - 40.0f, in.getHeight() - 120.0f);
    g.setColour (skc::bg.withAlpha (0.5f));
    g.fillRoundedRectangle (tray, 10.0f);
    g.setColour (skc::brass.withAlpha (0.4f));
    g.drawRoundedRectangle (tray, 10.0f, 1.5f);

    // the dice
    const int nd = juce::jlimit (1, 3, view.numDice);
    const char* role[3] = { "SLICE", "EFFECT", "HOLD" };
    for (int d = 0; d < nd; ++d)
    {
        const float x = tray.getX() + tray.getWidth() * ((float) d + 0.5f) / (float) nd;
        const bool rolling = rollAge < 0.28f;
        const float rot = rolling ? rnd.nextFloat() * 1.2f - 0.6f : 0.08f * (float) (d - 1);
        const float yOff = rolling ? -20.0f * (1.0f - rollAge / 0.28f) : 0.0f;
        const int face = rolling ? tumble[(size_t) d] : view.dice[(size_t) d];
        drawDie (g, { x, tray.getCentreY() - 8.0f + yOff }, 54.0f, face, rot, view.lucky || rolling);
        g.setColour (skc::dim);
        g.setFont (skc::sans (9.0f, true));
        g.drawText (role[d], juce::Rectangle<float> (x - 40.0f, tray.getCentreY() + 26.0f, 80.0f, 12.0f), juce::Justification::centred, false);
    }

    // result
    juce::String res;
    if (view.rollCount == 0) res = "Waiting for the first roll";
    else if (! view.lucky) res = "No luck this time";
    else
    {
        res = beatsText (view.sliceBeats) + "  -  ";
        res << (nd >= 2 ? effectName (view.effect) : juce::String ("Repeat")) << "  -  hold " << beatsText (view.holdBeats);
    }
    g.setColour (view.lucky ? skc::brass : skc::dim);
    g.setFont (skc::title (13.0f));
    g.drawText (res, juce::Rectangle<float> (tray.getX(), tray.getY() - 30.0f, tray.getWidth(), 20.0f), juce::Justification::centred, false);

    // the beat: where we are until the next roll, and the repeat's progress
    const juce::Rectangle<float> bar (tray.getX(), tray.getBottom() + 20.0f, tray.getWidth(), 8.0f);
    const float ph = view.every > 0.0f ? std::fmod (juce::jmax (0.0f, view.beat), view.every) / view.every : 0.0f;
    g.setColour (skc::panel);
    g.fillRoundedRectangle (bar, 4.0f);
    g.setColour (skc::steel.withAlpha (0.8f));
    g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * ph), 4.0f);
    if (view.active)
    {
        const auto pb = bar.translated (0.0f, 14.0f);
        g.setColour (skc::panel);
        g.fillRoundedRectangle (pb, 4.0f);
        g.setColour (skc::brass);
        g.fillRoundedRectangle (pb.withWidth (pb.getWidth() * view.progress), 4.0f);
    }
    g.setColour (skc::dim);
    g.setFont (skc::sans (9.5f));
    g.drawText ("Next roll   " + juce::String (juce::roundToInt (view.bpm)) + " BPM   Luck " + juce::String (juce::roundToInt (param (pDcLuck))) + " %",
                juce::Rectangle<float> (bar.getX(), bar.getBottom() + (view.active ? 18.0f : 4.0f), bar.getWidth(), 12.0f), juce::Justification::centredLeft, false);
}

void GauntletMap::drawChain (juce::Graphics& g)
{
    const auto first = slotBox (0), lastB = slotBox (3);
    g.setColour (skc::dim);
    g.setFont (skc::sans (9.5f, true));
    g.drawText ("IN", juce::Rectangle<float> (8.0f, first.getCentreY() - 8.0f, 30.0f, 16.0f), juce::Justification::centred, false);
    g.drawText ("OUT", juce::Rectangle<float> (lastB.getRight() + 4.0f, lastB.getCentreY() - 8.0f, 36.0f, 16.0f), juce::Justification::centred, false);

    bool seen[numGames] = {};
    for (int s = 0; s < 4; ++s)
    {
        const auto b = slotBox (s);
        const int gm = juce::jlimit (0, numGames - 1, (int) std::lround (param (pSlot1 + s)));
        const bool dup = gm != gameOff && seen[gm];
        seen[gm] = true;
        const bool on = gm != gameOff && ! dup;
        const bool foc = s == focus;

        if (s < 3)
        {
            const float x0 = b.getRight() + 3.0f, x1 = slotBox (s + 1).getX() - 3.0f, y = b.getCentreY();
            g.setColour (skc::line.brighter (0.3f));
            g.drawArrow (juce::Line<float> (x0, y, x1, y), 1.5f, 7.0f, 6.0f);
        }
        g.setColour (foc ? skc::brass.withAlpha (0.14f) : skc::panel);
        g.fillRoundedRectangle (b, 6.0f);
        g.setColour (foc ? skc::brass : (s == hoverSlot ? skc::dim : skc::border));
        g.drawRoundedRectangle (b.reduced (0.5f), 6.0f, foc ? 1.8f : 1.0f);

        g.setColour (skc::dim);
        g.setFont (skc::sans (9.0f, true));
        g.drawText (juce::String (s + 1), b.reduced (8.0f, 5.0f).withHeight (12.0f), juce::Justification::centredLeft, false);
        // the arrow that changes the game
        const auto ar = slotArrow (s);
        juce::Path tri;
        tri.addTriangle (ar.getCentreX() - 4.0f, ar.getCentreY() - 2.0f, ar.getCentreX() + 4.0f, ar.getCentreY() - 2.0f, ar.getCentreX(), ar.getCentreY() + 3.0f);
        g.setColour (skc::brass);
        g.fillPath (tri);

        g.setColour (on ? skc::text : skc::dim.withAlpha (0.7f));
        g.setFont (skc::title (12.0f));
        g.drawFittedText (dup ? juce::String ("(") + kGames[gm] + ")" : juce::String (kGames[gm]).toUpperCase(),
                          b.reduced (6.0f, 0.0f).withTrimmedTop (22.0f).withHeight (24.0f).toNearestInt(), juce::Justification::centred, 1, 0.7f);
        if (dup)
        {
            g.setFont (skc::sans (8.5f));
            g.drawText ("already in the chain", b.withTrimmedTop (46.0f).withHeight (12.0f), juce::Justification::centred, false);
        }
        // its level
        const auto meter = juce::Rectangle<float> (b.getX() + 10.0f, b.getBottom() - 16.0f, b.getWidth() - 20.0f, 5.0f);
        g.setColour (skc::bg);
        g.fillRoundedRectangle (meter, 2.5f);
        if (haveView && on)
        {
            g.setColour (skc::brass.withAlpha (0.8f));
            g.fillRoundedRectangle (meter.withWidth (meter.getWidth() * juce::jlimit (0.0f, 1.0f, view.slotLevel[(size_t) s])), 2.5f);
        }
    }
}

void GauntletMap::paint (juce::Graphics& g)
{
    beginClip (g);
    grid (g, 30.0f, 0.03f);
    const auto a = arena();
    switch (focusedGame())
    {
        case gameRicochet: drawRicochet (g, a); break;
        case gameFishing:  drawFishing (g, a);  break;
        case gameCauldron: drawCauldron (g, a); break;
        case gameDice:     drawDice (g, a);     break;
        default:
            drawScreen (g, a, "EMPTY SLOT", "Click the arrow below to pick a game");
            g.setColour (skc::dim);
            g.setFont (skc::title (18.0f));
            g.drawText ("INSERT COIN", a, juce::Justification::centred, false);
            break;
    }
    drawChain (g);
    endClip (g);
}

void GauntletMap::pickGame (int slot)
{
    juce::PopupMenu m;
    m.addSectionHeader ("Slot " + juce::String (slot + 1));
    const int cur = (int) std::lround (param (pSlot1 + slot));
    for (int i = 0; i < numGames; ++i) m.addItem (i + 1, kGames[i], true, i == cur);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (slotBox (slot).toNearestInt())),
                     [safe = juce::Component::SafePointer<GauntletMap> (this), slot] (int r)
                     {
                         if (safe == nullptr || r <= 0) return;
                         safe->proc.setParamFromUi (pSlot1 + slot, (float) (r - 1));
                         safe->focus = slot;
                         safe->repaint();
                     });
}

void GauntletMap::mouseDown (const juce::MouseEvent& e)
{
    draggingPot = false;
    for (int s = 0; s < 4; ++s)
    {
        if (! slotBox (s).contains (e.position)) continue;
        if (e.mods.isPopupMenu() || slotArrow (s).expanded (4.0f).contains (e.position)) pickGame (s);
        else focus = s;
        repaint();
        return;
    }
    const auto a = arena();
    if (! a.contains (e.position)) return;
    switch (focusedGame())
    {
        case gameRicochet: typed.sendCommand ((int) std::lround (param (pRcMode)) == 1 ? cmdDropBall : cmdNudge); break;
        case gameFishing:  typed.sendCommand (cmdFishAction); break;
        case gameDice:     typed.sendCommand (cmdRoll); break;
        case gameCauldron:
            for (int i = 0; i < 5; ++i)
                if (jarBox (i, a).contains (e.position)) { typed.sendCommand (cmdIngredient0 + i); jarFlash[(size_t) i] = 1.0f; return; }
            if (potRect (a).expanded (40.0f).contains (e.position))
            {
                draggingPot = true;
                dragStart = e.position;
                dragBegin (pCdHeat, pCdStir);
            }
            break;
        default: break;
    }
}

void GauntletMap::mouseDrag (const juce::MouseEvent& e)
{
    if (! draggingPot) return;
    dragSet (pCdHeat, dragV0 + (dragStart.y - e.position.y) * 0.4f);
    dragSet (pCdStir, dragH0 + (e.position.x - dragStart.x) * 0.4f);
}

void GauntletMap::mouseUp (const juce::MouseEvent&)
{
    if (draggingPot) dragEnd();
    draggingPot = false;
}

void GauntletMap::mouseMove (const juce::MouseEvent& e)
{
    int h = -1;
    for (int s = 0; s < 4; ++s) if (slotBox (s).contains (e.position)) h = s;
    if (h != hoverSlot) { hoverSlot = h; repaint(); }
    setMouseCursor (arena().contains (e.position) || h >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void GauntletMap::mouseExit (const juce::MouseEvent&) { hoverSlot = -1; repaint(); }

//==============================================================================
GauntletEditor::GauntletEditor (GauntletProcessor& p)
    : Editor (p, { "Gaunt", "let", "four effects, four games",
                   "GAUNTLET", "MINI-GAME MULTI-EFFECT", { "BALL", "FISH", "BREW", "DICE", "OUT" }, sk::ui::Emblem::dice }),
      typed (p), map (p)
{
    setMap (map);

    heading (0, "RICOCHET");
    choices (0, pRcMode, 2);
    toggle (0, pRcSync, "Sync to Tempo");
    row (0, pRcRate, "Rate (free)");
    choices (0, pRcDiv, 6);
    choices (0, pRcPattern, 4);
    row (0, pRcEcho);
    row (0, pRcGrain);
    row (0, pRcFeedback, "Feedback");
    row (0, pRcBounce);
    row (0, pRcGravity);
    row (0, pRcBumper);
    row (0, pRcTone, "Tone");
    row (0, pRcMix, "Mix");

    heading (1, "FISHING");
    toggle (1, pFsAuto);
    choices (1, pFsType, 3);
    row (1, pFsCast);
    row (1, pFsReel);
    row (1, pFsBite);
    row (1, pFsFight);
    row (1, pFsRes, "Resonance");
    row (1, pFsBob);
    row (1, pFsMix, "Mix");
    button (1, "CAST / STRIKE", [this] { typed.sendCommand (cmdFishAction); });

    heading (2, "CAULDRON");
    row (2, pCdHeat);
    heading (2, "INGREDIENTS");
    for (int i = 0; i < 5; ++i) row (2, pCdEmber + i);
    heading (2, "BREWING");
    row (2, pCdStir);
    row (2, pCdBoil);
    row (2, pCdDissolve);
    row (2, pCdTone, "Tone");
    row (2, pCdMix, "Mix");

    heading (3, "DICE TOWER");
    row (3, pDcDice);
    choices (3, pDcEvery, 5);
    row (3, pDcLuck);
    row (3, pDcHold, "Hold (1-2 dice)");
    row (3, pDcSmooth);
    row (3, pDcMix, "Mix");
    button (3, "ROLL NOW", [this] { typed.sendCommand (cmdRoll); });

    heading (4, "OUTPUT");
    row (4, pWidth);
    row (4, pMix);
    row (4, pOutput);
    row (4, pCeiling);
    outputSection (4);
    button (4, "NEW RUN (RESEED)", [this] { typed.reroll(); });

    finish();
}

void GauntletEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    Dsp::View v;
    const bool have = typed.copyView (v);
    labels.add ("TEMPO");  values.add (have ? juce::String (juce::roundToInt (v.bpm)) + " BPM" : "-");
    labels.add ("CATCH");  values.add (have ? juce::String (v.caught) + " / " + juce::String (v.caught + v.lost) : "-");
    labels.add ("ROLLS");  values.add (have ? juce::String (v.rollCount) : "-");
    rightLabel = "PLAYING";
    rightValue = kGames[map.focusedGame()];
}
