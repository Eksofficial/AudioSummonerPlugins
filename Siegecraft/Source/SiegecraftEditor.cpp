#include "SiegecraftEditor.h"

using namespace sgc;

namespace
{
    constexpr float maxMetres = 480.0f;

    void siegePalette()
    {
        // Classic: iron, smoke and torchlight
        skc::classic() = { juce::Colour (0xff121314), juce::Colour (0xff1a1b1d), juce::Colour (0xff1f2023), juce::Colour (0xff35373b),
                           juce::Colour (0xff474a4f), juce::Colour (0xffe2e0da), juce::Colour (0xff9a978f), juce::Colour (0xffd88a3a),
                           juce::Colour (0xffaab3bd), juce::Colour (0xffc9503a), juce::Colour (0xff3a3c30), juce::Colour (0xfffff4d8),
                           juce::Colour (0xffe9a04a), juce::Colour (0xff1a1b1d), juce::Colour (0xff45392a) };
        // Grimoire: this plugin's own colour (ember belongs to Warband)
        skc::grimoireAccent() = { juce::Colour (0xffc8343e), juce::Colour (0xffe8565c), juce::Colour (0xffa9b7c4), juce::Colour (0xff2a1214) };
    }
}

juce::AudioProcessorEditor* SiegecraftTraits::createEditor (sk::SkProcessorBase& p)
{
    siegePalette();
    return sk::ui::makeEditor<SiegecraftEditor> (static_cast<SiegecraftProcessor&> (p));
}

//==============================================================================
SiegeMap::SiegeMap (SiegecraftProcessor& p) : MapBase (p), typed (p)
{
    lastType.fill (-1);
    setMouseCursor (juce::MouseCursor::UpDownLeftRightResizeCursor);
    clearButton.onClick = [this] { typed.sendCommand (sgc::cmdClearArsenal); };
    addAndMakeVisible (clearButton);
}

void SiegeMap::resized()
{
    // always there, at the end of the arsenal strip
    clearButton.setBounds (getWidth() - 12 - 68, getHeight() - 46 + 7, 60, 22);
}

juce::Point<float> SiegeMap::listener() const { return { getWidth() * 0.5f, getHeight() - 92.0f }; }

float SiegeMap::radiusFor (float m) const
{
    const float maxR = listener().y - 30.0f;
    return maxR * std::sqrt (juce::jlimit (0.0f, maxMetres, m) / maxMetres);
}

juce::Point<float> SiegeMap::toScreen (float xm, float ym) const
{
    const auto l = listener();
    const float r = std::hypot (xm, ym);
    if (r < 1.0e-4f) return l;
    const float rp = radiusFor (r);
    return { l.x + xm / r * rp * 1.15f, l.y - ym / r * rp };
}

void SiegeMap::tick()
{
    haveView = typed.copyView (view) || haveView;
    for (int i = 0; i < MAXE; ++i)
    {
        const auto& e = view.ev[(size_t) i];
        if (e.type < 0) { lastType[(size_t) i] = -1; flare[(size_t) i] *= 0.7f; continue; }
        const auto p = toScreen (e.x, e.y);
        if (lastType[(size_t) i] != e.type) { shown[(size_t) i] = prev[(size_t) i] = p; flare[(size_t) i] = 1.0f; }
        prev[(size_t) i] = shown[(size_t) i];
        shown[(size_t) i] = p;
        lastType[(size_t) i] = e.type;
        flare[(size_t) i] *= 0.88f;
    }
}

void SiegeMap::paint (juce::Graphics& g)
{
    beginClip (g);
    grid (g);
    const auto l = listener();
    const auto b = getLocalBounds().toFloat();

    // distance rings
    for (float m : { 25.0f, 60.0f, 120.0f, 240.0f, 400.0f })
    {
        const float r = radiusFor (m);
        juce::Path arc, dashed;
        arc.addCentredArc (l.x, l.y, r * 1.15f, r, 0.0f, -1.5f, 1.5f, true);
        const float dashes[] = { 4.0f, 5.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, arc, dashes, 2);
        g.setColour (skc::brass.withAlpha (0.2f - m / 3000.0f));
        g.fillPath (dashed);
        ringLabel (g, { l.x + std::sin (1.3f) * r * 1.15f + 4.0f, l.y - std::cos (1.3f) * r - 6.0f }, juce::String (juce::roundToInt (m)) + " M");
    }

    // the front line: a ragged line across the field; the enemy side is darker
    const float front = param (pFront), depth = param (pDepth), width = param (pWidth) / 100.0f;
    const float iNow = haveView ? view.intensityNow : 0.5f;
    {
        juce::Path line, enemy;
        const float rf = radiusFor (front);
        const float span = 1.15f * (0.35f + 0.65f * width);
        juce::Random jr (31);
        for (int k = 0; k <= 40; ++k)
        {
            const float a = -span + 2.0f * span * (float) k / 40.0f;
            const float jag = (jr.nextFloat() - 0.5f) * 6.0f + std::sin ((float) time * 0.7f + (float) k) * 2.0f * iNow;
            const float x = l.x + std::sin (a) * (rf + jag) * 1.15f, y = l.y - std::cos (a) * (rf + jag);
            if (k == 0) { line.startNewSubPath (x, y); enemy.startNewSubPath (b.getX(), y); enemy.lineTo (x, y); } else { line.lineTo (x, y); enemy.lineTo (x, y); }
            if (k == 40) enemy.lineTo (b.getRight(), y);
        }
        enemy.lineTo (b.getRight(), 0.0f); enemy.lineTo (b.getX(), 0.0f); enemy.closeSubPath();
        g.setColour (skc::rust.withAlpha (0.05f + 0.06f * iNow));
        g.fillPath (enemy);
        g.setColour (skc::rust.withAlpha (0.55f));
        g.strokePath (line, juce::PathStrokeType (1.6f));
        // battle depth band
        const float rd = radiusFor (front + depth);
        juce::Path back;
        back.addCentredArc (l.x, l.y, rd * 1.15f, rd, 0.0f, -span, span, true);
        g.setColour (skc::rust.withAlpha (0.18f));
        g.strokePath (back, juce::PathStrokeType (1.0f));
        g.setColour (skc::text);
        g.setFont (skc::sans (9.5f, true));
        g.drawText ("FRONT LINE " + juce::String (juce::roundToInt (front)) + " M",
                    juce::Rectangle<float> (l.x - 70.0f, l.y - rf - 22.0f, 140.0f, 12.0f), juce::Justification::centred, false);
    }

    // siege fire: flash on the horizon and the sound wave rolling toward you
    if (haveView)
        for (const auto& f : view.flash)
        {
            if (f.age > 3.0f) continue;
            const auto p = toScreen (f.x, f.y);
            const float a = juce::jmax (0.0f, 1.0f - f.age / 1.2f);
            glow (g, p, 18.0f + 30.0f * (1.0f - a), skc::brass, 0.7f * a);
            g.setColour (skc::spark.withAlpha (a));
            g.fillEllipse (p.x - 3.0f, p.y - 3.0f, 6.0f, 6.0f);
            const float dist = std::hypot (f.x, f.y);
            const float travelled = f.age * 343.0f;
            if (travelled < dist + 20.0f)
            {
                const float frac = juce::jlimit (0.0f, 1.0f, travelled / juce::jmax (dist, 1.0f));
                const float pr = frac * p.getDistanceFrom (l);
                g.setColour (skc::brass.withAlpha (0.45f * (1.0f - 0.6f * frac)));
                g.drawEllipse (p.x - pr, p.y - pr, pr * 2.0f, pr * 2.0f, 1.2f);
            }
        }

    // events
    if (haveView)
        for (int i = 0; i < MAXE; ++i)
        {
            const auto& e = view.ev[(size_t) i];
            if (e.type < 0) continue;
            const auto p = shown[(size_t) i];
            const float en = juce::jlimit (0.0f, 1.0f, e.energy);
            const float fl = flare[(size_t) i];
            switch (e.type)
            {
                case Dsp::tSteel:
                {
                    glow (g, p, 6.0f + 14.0f * (en + fl), skc::spark, 0.25f + 0.5f * fl);
                    g.setColour (skc::spark.withAlpha (0.4f + 0.6f * juce::jmax (en, fl)));
                    const float s = 2.0f + 4.0f * fl;
                    g.drawLine (p.x - s, p.y - s, p.x + s, p.y + s, 1.3f);
                    g.drawLine (p.x - s, p.y + s, p.x + s, p.y - s, 1.3f);
                    break;
                }
                case Dsp::tArrow:
                {
                    const auto d = shown[(size_t) i] - prev[(size_t) i];
                    const float len = d.getDistanceFromOrigin();
                    const auto dir = len > 0.01f ? d / len : juce::Point<float> (0.0f, 1.0f);
                    const auto tail = p - dir * 14.0f;
                    g.setColour (skc::text.withAlpha (0.25f));
                    g.drawLine (tail.x, tail.y, p.x, p.y, 1.0f);
                    g.setColour (skc::text.withAlpha (0.85f));
                    g.drawLine (p.x - dir.x * 5.0f, p.y - dir.y * 5.0f, p.x, p.y, 1.6f);
                    break;
                }
                case Dsp::tImpact:
                    g.setColour (skc::steel.withAlpha (0.3f + 0.7f * juce::jmax (en, fl)));
                    g.fillEllipse (p.x - 2.0f, p.y - 2.0f, 4.0f, 4.0f);
                    break;
                case Dsp::tBlast:
                    glow (g, p, 20.0f + 30.0f * en, skc::rust, 0.2f + 0.5f * en);
                    break;
                default:
                    g.setColour (skc::dim.withAlpha (0.15f + 0.4f * en));
                    g.fillEllipse (p.x - 1.5f, p.y - 1.5f, 3.0f, 3.0f);
                    break;
            }
        }

    drawListener (g, l);

    // surge gauge
    {
        const juce::Rectangle<float> gauge (b.getRight() - 26.0f, 54.0f, 8.0f, 150.0f);
        g.setColour (skc::bg.withAlpha (0.82f));
        g.fillRoundedRectangle (gauge.expanded (6.0f, 18.0f).withTrimmedBottom (-4.0f), 5.0f);
        g.setColour (skc::border);
        g.drawRoundedRectangle (gauge, 3.0f, 1.0f);
        const float h = gauge.getHeight() * juce::jlimit (0.0f, 1.0f, iNow / 1.4f);
        g.setColour (skc::brass);
        g.fillRoundedRectangle (gauge.withTop (gauge.getBottom() - h), 3.0f);
        g.setColour (skc::dim);
        g.setFont (skc::sans (8.5f, true));
        g.drawText ("FURY", juce::Rectangle<float> (gauge.getX() - 12.0f, gauge.getY() - 16.0f, 32.0f, 12.0f), juce::Justification::centred, false);
    }

    // the arsenal
    {
        const juce::Rectangle<float> strip (12.0f, b.getBottom() - 46.0f, b.getWidth() - 24.0f, 36.0f);
        g.setColour (skc::bg.withAlpha (0.85f));
        g.fillRoundedRectangle (strip, 6.0f);
        int captured = 0, starters = 0;
        const float tw = (strip.getWidth() - 96.0f - 70.0f) / (float) Dsp::SLOTS;
        for (int s = 0; s < Dsp::SLOTS; ++s)
        {
            const int flag = view.slotFlag[(size_t) s];
            const float len = view.slotLen[(size_t) s];
            const auto tile = juce::Rectangle<float> (strip.getX() + 90.0f + s * tw, strip.getY() + 7.0f, tw - 3.0f, 22.0f);
            g.setColour (skc::panel);
            g.fillRoundedRectangle (tile, 2.0f);
            if (len > 0.001f)
            {
                juce::Colour c = flag == 1 ? skc::brass : (flag == 3 ? skc::alert : skc::steel.withAlpha (0.5f));
                if (flag == 3) c = c.withAlpha (0.5f + 0.5f * std::abs (std::sin ((float) time * 8.0f)));
                // a little hit-shaped silhouette, longer hits wider
                juce::Path p;
                const float w = tile.getWidth() * juce::jlimit (0.2f, 1.0f, len / 1.5f);
                p.startNewSubPath (tile.getX() + 2.0f, tile.getCentreY());
                p.lineTo (tile.getX() + 4.0f, tile.getY() + 3.0f);
                p.quadraticTo (tile.getX() + 4.0f + w * 0.2f, tile.getCentreY() - 2.0f, tile.getX() + 2.0f + w, tile.getCentreY());
                p.quadraticTo (tile.getX() + 4.0f + w * 0.2f, tile.getCentreY() + 2.0f, tile.getX() + 4.0f, tile.getBottom() - 3.0f);
                p.closeSubPath();
                g.setColour (c);
                g.fillPath (p);
                if (flag == 1) ++captured; else if (flag == 2) ++starters;
            }
            g.setColour (skc::border);
            g.drawRoundedRectangle (tile, 2.0f, 1.0f);
        }
        g.setColour (skc::text);
        g.setFont (skc::title (10.5f));
        g.drawText ("ARSENAL", juce::Rectangle<float> (strip.getX() + 10.0f, strip.getY() + 4.0f, 80.0f, 14.0f), juce::Justification::centredLeft, false);
        g.setColour (view.recording > 0.5f ? skc::alert : skc::dim);
        g.setFont (skc::sans (8.5f));
        const bool listening = param (pListen) > 0.5f;
        g.drawText (view.recording > 0.5f ? "capturing..." : (listening ? juce::String (captured) + " yours, " + juce::String (starters) + " starter" : "capture off"),
                    juce::Rectangle<float> (strip.getX() + 10.0f, strip.getY() + 18.0f, 80.0f, 12.0f), juce::Justification::centredLeft, false);

        // how to feed it: in full until it has some of your own hits, then a reminder
        if (captured == 0)
            infoBox (g, { 12.0f, 44.0f, b.getWidth() - 60.0f, 70.0f },
                     "FEED IT HITS: play explosions, sword and shield clashes, gunshots, cannon fire, punches, "
                     "metal and wood impacts, door slams, debris. Every hit you play is captured into the Arsenal "
                     "below and becomes steel clashes, arrow impacts and slowed-down siege fire, never repeating. Then stop: the battle "
                     "rages on its own. CLEAR empties the Arsenal; the starter hits come back from the Arsenal page.", false);
        else if (listening)
            infoBox (g, { 12.0f, 44.0f, b.getWidth() - 60.0f, 24.0f },
                     "Keep feeding it: each new hit joins the Arsenal (16 slots, the oldest gets replaced).");
    }

    legend (g, { 12.0f, 12.0f }, { { skc::spark, 3.0f, false, "Steel" }, { skc::text, 1.5f, false, "Arrows" },
                                   { skc::rust, 4.0f, false, "Siege fire" }, { skc::dim, 1.5f, false, "Clamor" } });
    infoBox (g, { b.getRight() - 230.0f, 12.0f, 190.0f, 24.0f }, "Drag: up/down front line, sideways width");

    endClip (g);
}

void SiegeMap::mouseDown (const juce::MouseEvent& e) { dragStart = e.position; dragBegin (pFront, pWidth); }

void SiegeMap::mouseDrag (const juce::MouseEvent& e)
{
    dragSet (pFront, dragV0 + (dragStart.y - e.position.y) * 1.0f);
    dragSet (pWidth, dragH0 + (e.position.x - dragStart.x) * 0.3f);
}

void SiegeMap::mouseUp (const juce::MouseEvent&) { dragEnd(); }
void SiegeMap::mouseDoubleClick (const juce::MouseEvent&) { resetParams ({ pFront, pWidth }); }

//==============================================================================
SiegecraftEditor::SiegecraftEditor (SiegecraftProcessor& p)
    : Editor (p, { "Siege", "craft", "a few blows, summoned into a battle",
                   "SIEGECRAFT", "BATTLE BED GENERATOR", { "BATTLE", "ARMS", "ARSENAL", "OUTPUT" }, sk::ui::Emblem::swords }),
      typed (p), map (p)
{
    setMap (map);

    knob (pIntensity);
    knob (pFront, "Front Line");
    knob (pDensity);
    knob (pSurge);

    // (Intensity, Front Line, Density and Surge live on the big knobs only)
    heading (0, "THE FIELD");
    row (0, pDepth);
    row (0, pWidth);
    heading (0, "TEMPO");
    row (0, pVariation);

    heading (1, "WEAPONS");
    row (1, pSteel);
    row (1, pRing);
    row (1, pArrows);
    row (1, pBlasts);
    heading (1, "THE FAR FIELD");
    row (1, pClamor);

    heading (2, "CAPTURE");
    toggle (2, pListen, "Capture Hits From Input");
    sensRow = row (2, pSensitivity);
    button (2, "CLEAR ARSENAL", [this] { proc.sendCommand (cmdClearArsenal); });
    button (2, "RESTORE STARTER HITS", [this] { proc.sendCommand (cmdStarterHits); });
    heading (2, "FORTUNE");
    button (2, "NEW BATTLE (RESEED)", [this] { proc.reroll(); });

    heading (3, "SPACE");
    row (3, pReverb);
    row (3, pDecay);
    row (3, pAir);
    heading (3, "OUTPUT");
    row (3, pLevel);
    row (3, pDry);
    row (3, pCeiling);

    outputSection (3);

    finish();
}

void SiegecraftEditor::tick()
{
    if (sensRow != nullptr) sensRow->setDimmed (proc.getParam (pListen) < 0.5f || locked(), locked() ? "frozen (Lock)" : "capture off");
}

void SiegecraftEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    labels.add ("INTENSITY"); values.add (fmt (pIntensity));
    labels.add ("DENSITY");   values.add (fmt (pDensity));
    labels.add ("CEILING");   values.add (fmt (pCeiling));
    sgc::Dsp::View v;
    int n = 0;
    if (typed.copyView (v))
        for (auto& e : v.ev) if (e.type >= 0 && e.type != Dsp::tWash) ++n;
    rightLabel = "IN THE FRAY";
    rightValue = juce::String (n) + " clashes";
}
