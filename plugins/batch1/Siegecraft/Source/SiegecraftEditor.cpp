#include "SiegecraftEditor.h"
#include "SkBank.h"

using namespace sgc;

namespace
{
    constexpr float maxMetres = 480.0f;

    const char* const kUnitNames[kUnits] = { "SHIELD WALL", "ARCHERS", "CAVALRY", "SIEGE" };
    const char* const kUnitInitial = "WACS";
    juce::Colour unitColour (int u)
    {
        switch (u) { case uWall: return skc::spark; case uArchers: return skc::text; case uCavalry: return skc::brass; default: return skc::rust; }
    }

    // where you are on your route, in metres from where you start (x to the right, y ahead)
    juce::Point<float> routePoint (int route, float reach, float u)
    {
        if (route == 0) return { 0.0f, reach * u };
        const float side = route == 1 ? -1.0f : 1.0f, a = u * juce::MathConstants<float>::halfPi;
        return { side * 0.7f * reach * (1.0f - std::cos (a)), reach * std::sin (a) };
    }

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
juce::Point<float> SiegeMap::youPos() const { return haveView ? toScreen (view.lx, view.ly) : listener(); }

SiegeMap::SiegeMap (SiegecraftProcessor& p) : MapBase (p), typed (p)
{
    lastType.fill (-1);
    setMouseCursor (juce::MouseCursor::UpDownLeftRightResizeCursor);
}

void SiegeMap::resized() {}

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
    const auto l = listener();               // where the route starts
    const auto you = youPos();               // where you are now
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

    // your route through the battlefield
    {
        const int route = juce::jlimit (0, 2, (int) std::lround (param (pRoute)));
        const float reach = param (pReach);
        juce::Path rp, dashed;
        for (int i = 0; i <= 40; ++i)
        {
            const auto q = routePoint (route, reach, (float) i / 40.0f);
            const auto s = toScreen (q.x, q.y);
            if (i == 0) rp.startNewSubPath (s); else rp.lineTo (s);
        }
        const float dashes[] = { 3.0f, 5.0f };
        juce::PathStrokeType (1.4f).createDashedStroke (dashed, rp, dashes, 2);
        g.setColour (skc::brass.withAlpha (0.45f));
        g.fillPath (dashed);
    }

    // the four regiments: each stands where you put it, its arc showing how far it spreads
    const float iNow = haveView ? view.intensityNow : 0.5f;
    const float spread = param (pSpread) / 100.0f;
    for (int u = 0; u < kUnits; ++u)
    {
        const float lv = param (unitLevel (u)) / 100.0f;
        const float d = param (unitDist (u));
        const float bear = param (unitBear (u)) * juce::MathConstants<float>::pi / 180.0f;
        const auto c = unitColour (u);
        const float a = lv > 0.0f ? 1.0f : 0.35f;
        const float rr = radiusFor (d);
        const float half = 0.12f + 1.1f * spread;
        juce::Path arc;
        arc.addCentredArc (l.x, l.y, rr * 1.15f, rr, 0.0f, bear - half, bear + half, true);
        g.setColour (c.withAlpha (0.3f * a));
        g.strokePath (arc, juce::PathStrokeType (2.0f + 5.0f * lv));
        const auto p = toScreen (d * std::sin (bear), d * std::cos (bear));
        const float pulse = haveView ? view.pulse[(size_t) u] : 0.0f;
        glow (g, p, 12.0f + 18.0f * pulse + 8.0f * lv, c, (0.12f + 0.5f * pulse) * a);
        g.setColour (skc::bg);
        g.fillEllipse (p.x - 9.0f, p.y - 9.0f, 18.0f, 18.0f);
        g.setColour (c.withAlpha (a));
        g.drawEllipse (p.x - 9.0f, p.y - 9.0f, 18.0f, 18.0f, 1.6f);
        g.setFont (skc::sans (10.0f, true));
        g.drawText (juce::String::charToString ((juce::juce_wchar) kUnitInitial[u]), juce::Rectangle<float> (p.x - 9.0f, p.y - 9.0f, 18.0f, 18.0f), juce::Justification::centred, false);
        // the tide: the regiment's front is pushed toward you or pulled away from you
        const float tideS = haveView ? juce::jlimit (0.3f, 1.8f, 1.0f - 0.6f * view.tide) : 1.0f;
        if (lv > 0.0f && std::abs (tideS - 1.0f) > 0.04f)
        {
            const float ly0 = haveView ? view.ly : 0.0f, lx0 = haveView ? view.lx : 0.0f;
            const auto gp = toScreen (lx0 + (d * std::sin (bear) - lx0) * tideS, ly0 + (d * std::cos (bear) - ly0) * tideS);
            g.setColour (c.withAlpha (0.35f));
            g.drawLine (p.x, p.y, gp.x, gp.y, 1.0f);
            glow (g, gp, 9.0f, c, 0.45f);
            g.setColour (c.withAlpha (0.9f));
            g.fillEllipse (gp.x - 3.0f, gp.y - 3.0f, 6.0f, 6.0f);
        }
        g.setColour (skc::text.withAlpha (a));
        g.setFont (skc::sans (9.0f, true));
        g.drawText (juce::String (kUnitNames[u]) + (lv > 0.0f ? " " + juce::String (juce::roundToInt (d)) + " M" : " (off)"),
                    juce::Rectangle<float> (p.x - 60.0f, p.y + 11.0f, 120.0f, 12.0f), juce::Justification::centred, false);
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
            const float dist = std::hypot (f.x - view.lx, f.y - view.ly);
            const float travelled = f.age * 343.0f;
            if (travelled < dist + 20.0f)
            {
                const float frac = juce::jlimit (0.0f, 1.0f, travelled / juce::jmax (dist, 1.0f));
                const float pr = frac * p.getDistanceFrom (you);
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
                case Dsp::tShell:
                {
                    const auto d = shown[(size_t) i] - prev[(size_t) i];
                    const float len = d.getDistanceFromOrigin();
                    const auto dir = len > 0.01f ? d / len : juce::Point<float> (0.0f, 1.0f);
                    glow (g, p, 8.0f + 6.0f * en, skc::rust, 0.35f);
                    g.setColour (skc::rust.withAlpha (0.35f));
                    g.drawLine (p.x - dir.x * 22.0f, p.y - dir.y * 22.0f, p.x, p.y, 2.0f);
                    g.setColour (skc::spark.withAlpha (0.9f));
                    g.fillEllipse (p.x - 2.5f, p.y - 2.5f, 5.0f, 5.0f);
                    break;
                }
                case Dsp::tHoof:
                    glow (g, p, 5.0f + 8.0f * (en + fl), skc::brass, 0.2f + 0.4f * fl);
                    g.setColour (skc::brass.withAlpha (0.4f + 0.6f * juce::jmax (en, fl)));
                    g.fillEllipse (p.x - 2.5f, p.y - 2.5f, 5.0f, 5.0f);
                    break;
                case Dsp::tImpact:
                    g.setColour (skc::steel.withAlpha (0.3f + 0.7f * juce::jmax (en, fl)));
                    g.fillEllipse (p.x - 2.0f, p.y - 2.0f, 4.0f, 4.0f);
                    break;
                case Dsp::tBlast:
                    glow (g, p, 20.0f + 30.0f * en, skc::rust, 0.2f + 0.5f * en);
                    break;
                case Dsp::tVoice:   // a soldier's voice: a small ring opening out as it shouts
                {
                    const float r = 3.0f + 5.0f * juce::jmax (en, fl);
                    g.setColour (skc::text.withAlpha (0.25f + 0.6f * juce::jmax (en, fl)));
                    g.drawEllipse (p.x - r, p.y - r, r * 2.0f, r * 2.0f, 1.1f);
                    break;
                }
                case Dsp::tDrum:    // a drum: a square skin that thumps
                {
                    const float s = 3.0f + 4.0f * fl;
                    glow (g, p, 8.0f + 12.0f * fl, skc::rust, 0.15f + 0.4f * fl);
                    g.setColour (skc::rust.withAlpha (0.45f + 0.55f * juce::jmax (en, fl)));
                    g.fillRect (p.x - s * 0.5f, p.y - s * 0.5f, s, s);
                    break;
                }
                case Dsp::tHorn:    // a horn: its call spreading out in rings
                {
                    glow (g, p, 14.0f + 20.0f * en, skc::brass, 0.2f + 0.4f * en);
                    for (int k = 0; k < 3; ++k)
                    {
                        const float r = 6.0f + 9.0f * k + 6.0f * (float) std::fmod (time * 1.5 + k * 0.33, 1.0);
                        g.setColour (skc::brass.withAlpha (0.45f * (1.0f - k / 3.0f)));
                        g.drawEllipse (p.x - r, p.y - r, r * 2.0f, r * 2.0f, 1.0f);
                    }
                    break;
                }
                default:
                    g.setColour (skc::dim.withAlpha (0.15f + 0.4f * en));
                    g.fillEllipse (p.x - 1.5f, p.y - 1.5f, 3.0f, 3.0f);
                    break;
            }
        }

    drawListener (g, you, haveView ? view.heading : 0.0f);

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
        const float tideV = haveView ? view.tide : 0.0f;
        g.setColour (tideV > 0.05f ? skc::spark : (tideV < -0.05f ? skc::steel : skc::dim));
        g.drawText ("TIDE " + juce::String (tideV > 0.0f ? "+" : "") + juce::String (juce::roundToInt (tideV * 100.0f)),
                    juce::Rectangle<float> (gauge.getX() - 22.0f, gauge.getBottom() + 4.0f, 52.0f, 12.0f), juce::Justification::centred, false);

        // the wave: where the battle is in its arc (Battle Flow: Waves), and the drums, horns and roar
        if (haveView && view.flow == 1)
        {
            const int ph = juce::jlimit (0, 4, view.phase);
            g.setColour (ph == phClash ? skc::spark : (ph == phLull ? skc::steel : skc::brass));
            g.drawText (kPhaseNames[ph], juce::Rectangle<float> (gauge.getX() - 30.0f, gauge.getBottom() + 18.0f, 68.0f, 12.0f), juce::Justification::centred, false);
            const juce::Rectangle<float> bar (gauge.getX() - 22.0f, gauge.getBottom() + 33.0f, 52.0f, 3.0f);
            g.setColour (skc::border);
            g.fillRect (bar);
            g.setColour (skc::brass);
            g.fillRect (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, view.phaseU)));
        }
        if (haveView)
        {
            const float y0 = gauge.getBottom() + 42.0f;
            const char* const labels[3] = { "DRUMS", "HORNS", "ROAR" };
            const float vals[3] = { view.drum, view.horn, view.roar };
            for (int k = 0; k < 3; ++k)
            {
                g.setColour ((k == 0 ? skc::rust : (k == 1 ? skc::brass : skc::text)).withAlpha (0.3f + 0.7f * juce::jlimit (0.0f, 1.0f, vals[k])));
                g.drawText (labels[k], juce::Rectangle<float> (gauge.getX() - 22.0f, y0 + 12.0f * k, 52.0f, 12.0f), juce::Justification::centred, false);
            }
        }
    }

    // your sounds, bank by bank
    {
        const juce::Rectangle<float> strip (12.0f, b.getBottom() - 46.0f, b.getWidth() - 24.0f, 36.0f);
        g.setColour (skc::bg.withAlpha (0.85f));
        g.fillRoundedRectangle (strip, 6.0f);
        int have = 0, built = 0;
        const float tw = (strip.getWidth() - 96.0f - 70.0f) / (float) Dsp::SLOTS;
        const juce::Colour bankColour[kBanks] = { skc::spark, skc::text, skc::steel, skc::brass, skc::rust, skc::alert, skc::rust, skc::brass, skc::steel };
        for (int bk = 0; bk < kBanks; ++bk)
            for (int k = 0; k < kBankCount[bk]; ++k)
            {
                const int s = kBankFirst[bk] + k;
                const float len = view.slotLen[(size_t) s];
                const auto tile = juce::Rectangle<float> (strip.getX() + 90.0f + s * tw, strip.getY() + 7.0f, tw - 2.0f, 22.0f);
                g.setColour (skc::panel);
                g.fillRoundedRectangle (tile, 2.0f);
                if (len > 0.001f)
                {
                    ++have;
                    if (view.slotFlag[(size_t) s] == 2) ++built;
                    const auto c = bankColour[bk].withAlpha (view.slotFlag[(size_t) s] == 2 ? 0.45f : 0.85f);   // built from your input: paler
                    const float h = tile.getHeight() * juce::jlimit (0.25f, 1.0f, len / 1.5f);
                    g.setColour (c);
                    g.fillRoundedRectangle (tile.withSizeKeepingCentre (tile.getWidth() - 4.0f, h), 1.5f);
                }
                g.setColour (skc::border);
                g.drawRoundedRectangle (tile, 2.0f, 1.0f);
            }
        g.setColour (skc::text);
        g.setFont (skc::title (10.5f));
        g.drawText ("YOUR SOUNDS", juce::Rectangle<float> (strip.getX() + 10.0f, strip.getY() + 4.0f, 80.0f, 14.0f), juce::Justification::centredLeft, false);
        g.setColour (skc::dim);
        g.setFont (skc::sans (8.5f));
        g.drawText (built > 0 ? juce::String (have - built) + " loaded, " + juce::String (built) + " input" : juce::String (have) + " of " + juce::String (Dsp::SLOTS) + " loaded",
                    juce::Rectangle<float> (strip.getX() + 10.0f, strip.getY() + 18.0f, 80.0f, 12.0f), juce::Justification::centredLeft, false);

        // Siegecraft makes no sounds of its own: say so until it has some
        if (have == 0 && view.fromInput)
            infoBox (g, { 12.0f, 44.0f, b.getWidth() - 60.0f, 84.0f },
                     "LISTENING. Play sound into Siegecraft's track and it builds the battle from what it hears: hits become "
                     "steel, impacts, hooves, drums and siege booms; voices become soldiers, horns and the crowd's roar; noise becomes "
                     "arrows in flight. Or load your own on the SOUNDS tab (they always come first). Then drag the regiments on the map "
                     "to place them and drag YOU along the dotted route.", false);
        else if (have == 0)
            infoBox (g, { 12.0f, 44.0f, b.getWidth() - 60.0f, 84.0f },
                     "BRING YOUR OWN SOUNDS (or turn Build From Input on, on the SOUNDS tab). Siegecraft makes none itself. Open the SOUNDS tab and load files into each bank: "
                     "Steel (sword and shield clashes), Flight (arrow whistles, shell rushes), Impacts, Hooves, Siege (cannon, trebuchet), "
                     "Voices (shouts, screams, grunts), Drums, Horns and Crowd (roars, battle ambience). Or just drop sound files on the "
                     "SOUNDS tab. A bank with nothing in it stays silent. Then drag the regiments on the map to place them "
                     "and drag YOU along the dotted route to walk through the battle.", false);
    }

    legend (g, { 12.0f, 12.0f }, { { skc::spark, 3.0f, false, "Steel" }, { skc::text, 1.5f, false, "Arrows" },
                                   { skc::brass, 3.0f, false, "Hooves" }, { skc::rust, 4.0f, false, "Siege fire" }, { skc::dim, 1.5f, false, "Clamor" } });
    infoBox (g, { b.getRight() - 250.0f, 12.0f, 210.0f, 24.0f }, "Drag a regiment, or YOU along the route (double-click: reset)");

    endClip (g);
}

int SiegeMap::unitAt (juce::Point<float> pos) const
{
    int best = 0;
    float bd = 1.0e9f;
    for (int u = 0; u < kUnits; ++u)
    {
        const float d = param (unitDist (u));
        const float bear = param (unitBear (u)) * juce::MathConstants<float>::pi / 180.0f;
        const float dd = toScreen (d * std::sin (bear), d * std::cos (bear)).getDistanceFrom (pos);
        if (dd < bd) { bd = dd; best = u; }
    }
    return best;
}

void SiegeMap::mouseDown (const juce::MouseEvent& e)
{
    if (param (pWalk) < 0.5f && e.position.getDistanceFrom (youPos()) < 24.0f)
    {
        active = -2;   // you: slide along your route
        dragBegin (pJourney, -1);
    }
    else
    {
        active = unitAt (e.position);
        dragBegin (unitDist (active), unitBear (active));
    }
    mouseDrag (e);
}

void SiegeMap::mouseDrag (const juce::MouseEvent& e)
{
    if (active == -2)
    {
        const int route = juce::jlimit (0, 2, (int) std::lround (param (pRoute)));
        const float reach = param (pReach);
        float bu = 0.0f, bd = 1.0e9f;
        for (int i = 0; i <= 100; ++i)
        {
            const auto q = routePoint (route, reach, (float) i / 100.0f);
            const float d = toScreen (q.x, q.y).getDistanceFrom (e.position);
            if (d < bd) { bd = d; bu = (float) i / 100.0f; }
        }
        dragSet (pJourney, bu * 100.0f);
        return;
    }
    if (active < 0) return;
    const auto l = listener();
    const float x = (e.position.x - l.x) / 1.15f, y = l.y - e.position.y;
    const float maxR = listener().y - 30.0f;
    const float frac = juce::jlimit (0.0f, 1.0f, std::hypot (x, y) / maxR);
    dragSet (unitDist (active), maxMetres * frac * frac);
    dragSet (unitBear (active), std::atan2 (x, y) * 180.0f / juce::MathConstants<float>::pi);
}

void SiegeMap::mouseUp (const juce::MouseEvent&) { dragEnd(); active = -1; }

void SiegeMap::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (e.position.getDistanceFrom (youPos()) < 24.0f) { resetParams ({ pJourney }); return; }
    const int u = unitAt (e.position);
    resetParams ({ unitDist (u), unitBear (u) });
}

//==============================================================================
SiegecraftEditor::SiegecraftEditor (SiegecraftProcessor& p)
    : Editor (p, { "Siege", "craft", "a battle you walk through",
                   "SIEGECRAFT", "BATTLE GENERATOR", { "BATTLE", "HOST", "PLACES", "MARCH", "SOUNDS", "OUTPUT" }, sk::ui::Emblem::swords }),
      typed (p), map (p)
{
    setMap (map);

    // (Fury, Journey, Tide and Spread live on the big knobs only)
    knob (pFury);
    knob (pJourney);
    knob (pTide);
    knob (pSpread);

    heading (0, "REGIMENTS (0 = ABSENT)");
    row (0, pWall);
    row (0, pArchers);
    row (0, pCavalry);
    row (0, pSiege);
    heading (0, "THE FIGHT");
    row (0, pSwell);
    choices (0, pFlow, 2);
    waveRow = row (0, pWaveLen);
    note (0, "Drag a regiment on the map to place it. Fury is how fierce they all are; in Waves the battle musters, clashes, rages, falters and falls quiet, again and again.", 3);
    button (0, "NEW BATTLE (RESEED)", [this] { proc.reroll(); });

    heading (1, "THE HOST");
    row (1, pCries);
    row (1, pRoar);
    row (1, pDrums);
    row (1, pHorns);
    toggle (1, pDrumSync);
    heading (1, "EVERY PLAY IS DIFFERENT");
    row (1, pPitchSpread);
    row (1, pVariation);
    note (1, "All of it is made from the sounds you load on the SOUNDS tab: Voices, Crowd, Drums and Horns, each played from where it is on the field. An empty bank is silent.", 3);

    for (int u = 0; u < kUnits; ++u)
    {
        heading (2, kUnitNames[u]);
        row (2, unitDist (u));
        row (2, unitBear (u));
    }

    heading (3, "JOURNEY: YOU WALK THE BATTLE");
    choices (3, pRoute, 3);
    row (3, pReach);
    row (3, pWalk);
    journeyRow = row (3, pJourney);
    heading (3, "TIDE: THE FRONT MOVES");
    row (3, pTide);
    row (3, pEbb);
    note (3, "The regiments stay where they are and you walk past them: drag YOU along the dotted route, automate Journey, or set a Walk Time. Tide pushes the whole battle toward you (+) or away (-); Ebb lets it surge and fall back by itself.", 5);

    toggle (4, pFromInput);
    {
        std::vector<sk::ui::BankDef> defs;
        for (int bk = 0; bk < kBanks; ++bk) defs.push_back ({ kBankNames[bk], kBankFirst[bk], kBankCount[bk] });
        auto b = std::make_unique<sk::ui::SoundBank<SiegecraftProcessor>> (p, defs, kSlotSeconds);
        bank = b.get();
        custom (4, std::move (b), 9 * 24);
    }
    note (4, "Build From Input fills the empty slots from what plays into the track and keeps renewing them. Drop files on a row or a tile to use your own: they always come first.", 2);

    heading (5, "SPACE");
    row (5, pReverb);
    row (5, pDecay);
    heading (5, "OUTPUT");
    row (5, pLevel);
    row (5, pDry);
    row (5, pCeiling);

    outputSection (5);

    finish();
    if (sk::ui::memoryEmpty (p)) selectTab (4);   // nothing loaded yet: open on the SOUNDS tab
}

bool SiegecraftEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (sk::render::isAudioFile (f)) return true;
    return false;
}
void SiegecraftEditor::fileDragEnter (const juce::StringArray&, int, int) { selectTab (4); }

void SiegecraftEditor::tick()
{
    if (journeyRow != nullptr) journeyRow->setDimmed (proc.getParam (pWalk) >= 0.5f, "walking by itself");
    if (waveRow != nullptr) waveRow->setDimmed (proc.getParam (pFlow) < 0.5f, "Endless");
    if (bank != nullptr)
    {
        sgc::Dsp::View v;
        if (typed.copyView (v))
        {
            std::vector<float> lens ((size_t) Dsp::SLOTS);
            for (int i = 0; i < Dsp::SLOTS; ++i) lens[(size_t) i] = v.slotLen[(size_t) i];
            bank->setLengths (lens);
            std::vector<bool> forged ((size_t) Dsp::SLOTS);
            for (int i = 0; i < Dsp::SLOTS; ++i) forged[(size_t) i] = v.slotFlag[(size_t) i] == 2;
            bank->setForged (forged);
        }
    }
}

void SiegecraftEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    labels.add ("FURY");      values.add (fmt (pFury));
    labels.add ("JOURNEY");   values.add (fmt (pJourney));
    labels.add ("TIDE");      values.add (fmt (pTide));
    labels.add ("CEILING");   values.add (fmt (pCeiling));
    sgc::Dsp::View v;
    int n = 0;
    juce::String phase;
    if (typed.copyView (v))
    {
        for (auto& e : v.ev) if (e.type >= 0 && e.type != Dsp::tWash) ++n;
        if (v.flow == 1) phase = juce::String (kPhaseNames[juce::jlimit (0, 4, v.phase)]) + ": ";
    }
    rightLabel = "IN THE FRAY";
    rightValue = phase + juce::String (n) + " sounds";
}
