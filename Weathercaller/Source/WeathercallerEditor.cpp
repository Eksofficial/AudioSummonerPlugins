#include "WeathercallerEditor.h"

using namespace wth;

namespace
{
    void weatherPalette()
    {
        // Classic: slate, storm-blue and lightning
        skc::classic() = { juce::Colour (0xff0f1215), juce::Colour (0xff171b1f), juce::Colour (0xff161b20), juce::Colour (0xff2e353d),
                           juce::Colour (0xff3f4852), juce::Colour (0xffdfe5ea), juce::Colour (0xff8d98a3), juce::Colour (0xff8fb7d9),
                           juce::Colour (0xffb9c3cc), juce::Colour (0xffc76e4f), juce::Colour (0xff2c3a2c), juce::Colour (0xfff2f6ff),
                           juce::Colour (0xffe6d36a), juce::Colour (0xff171b1f), juce::Colour (0xff2a3a4c) };
        // Grimoire: this plugin's own colour (ember belongs to Warband)
        skc::grimoireAccent() = { juce::Colour (0xff4c9be0), juce::Colour (0xff84bdf2), juce::Colour (0xffd6e2ee), juce::Colour (0xff0f1a28) };
    }
}

juce::AudioProcessorEditor* WeathercallerTraits::createEditor (sk::SkProcessorBase& p)
{
    weatherPalette();
    return sk::ui::makeEditor<WeathercallerEditor> (static_cast<WeathercallerProcessor&> (p));
}

//==============================================================================
WeatherMap::WeatherMap (WeathercallerProcessor& p) : MapBase (p), typed (p)
{
    setMouseCursor (juce::MouseCursor::CrosshairCursor);
}

juce::Point<float> WeatherMap::centre() const { return { getWidth() * 0.5f, getHeight() * 0.54f }; }
float WeatherMap::maxR() const { return juce::jmin (getWidth(), getHeight()) * 0.46f; }

juce::Point<float> WeatherMap::stormPos (float bearing, float km) const
{
    const float r = maxR() * (0.3f + 0.7f * std::log (1.0f + km) / std::log (21.0f));
    return centre() + juce::Point<float> (std::sin (bearing) * r, -std::cos (bearing) * r);
}

void WeatherMap::tick()
{
    haveView = typed.copyView (view) || haveView;
    const float spd = view.windSpeed;
    const float dir = view.gustDir;
    const juce::Point<float> v (-std::sin (dir), std::cos (dir));   // the wind blows FROM dir
    const int want = (int) (streaks.size() * juce::jlimit (0.0f, 1.0f, param (pWind) / 100.0f));
    const auto b = getLocalBounds().toFloat();
    for (int i = 0; i < (int) streaks.size(); ++i)
    {
        auto& s = streaks[(size_t) i];
        if (s.life <= 0.0f)
        {
            if (i >= want) continue;
            s.x = rng.nextFloat() * b.getWidth();
            s.y = rng.nextFloat() * b.getHeight();
            s.life = 1.0f;
            s.len = 6.0f + 18.0f * rng.nextFloat();
        }
        const float k = 1.5f + 9.0f * spd;
        s.x += v.x * k; s.y += v.y * k;
        s.life -= 0.02f;
        if (s.x < -30.0f || s.y < -30.0f || s.x > b.getWidth() + 30.0f || s.y > b.getHeight() + 30.0f) s.life = 0.0f;
    }
}

void WeatherMap::drawCloud (juce::Graphics& g, juce::Point<float> p, float s)
{
    juce::Random r (3);
    for (int i = 0; i < 9; ++i)
    {
        const float ox = (r.nextFloat() - 0.5f) * 50.0f * s, oy = (r.nextFloat() - 0.5f) * 22.0f * s;
        const float rr = (12.0f + 12.0f * r.nextFloat()) * s;
        g.setColour (skc::steel.withAlpha (0.16f));
        g.fillEllipse (p.x + ox - rr, p.y + oy - rr, rr * 2.0f, rr * 2.0f);
    }
}

void WeatherMap::drawShelter (juce::Graphics& g, int shelter)
{
    const auto c = centre();
    g.setColour (skc::line);
    switch (shelter)
    {
        case 0:
        {
            juce::Random r (8);
            g.setColour (skc::tree.withAlpha (0.7f));
            for (int i = 0; i < 80; ++i)
            {
                const float x = r.nextFloat() * getWidth(), y = r.nextFloat() * getHeight(), s = 3.0f + 3.0f * r.nextFloat();
                const float sway = std::sin ((float) time * 3.0f + x * 0.05f) * view.windSpeed * 3.0f;
                g.drawLine (x, y, x + sway - s * 0.3f, y - s, 1.0f);
                g.drawLine (x, y, x + sway + s * 0.3f, y - s, 1.0f);
            }
            break;
        }
        case 1:
        {
            juce::Random r (21);
            for (int i = 0; i < 26; ++i)
            {
                const float a = r.nextFloat() * juce::MathConstants<float>::twoPi, d = 50.0f + r.nextFloat() * maxR();
                const auto p = c + juce::Point<float> (std::sin (a) * d, -std::cos (a) * d);
                const float rr = 12.0f + 10.0f * r.nextFloat();
                g.setColour (skc::tree.withAlpha (0.75f));
                g.fillEllipse (p.x - rr, p.y - rr, rr * 2.0f, rr * 2.0f);
                g.setColour (skc::tree.brighter (0.2f).withAlpha (0.6f));
                g.drawEllipse (p.x - rr, p.y - rr, rr * 2.0f, rr * 2.0f, 1.0f);
            }
            break;
        }
        case 2:
        {
            const juce::Rectangle<float> t (c.x - 46.0f, c.y - 30.0f, 92.0f, 60.0f);
            const float flap = std::sin ((float) time * 9.0f) * 2.0f * view.gust;
            g.setColour (skc::steel.withAlpha (0.22f));
            g.fillRect (t.expanded (flap, 0.0f));
            g.setColour (skc::steel.withAlpha (0.7f));
            g.drawRect (t.expanded (flap, 0.0f), 1.5f);
            g.drawLine (t.getX(), t.getCentreY(), t.getRight(), t.getCentreY(), 1.0f);
            break;
        }
        case 3: case 4:
        {
            juce::Path rock;
            const float open = shelter == 3 ? 0.9f : 0.2f;
            rock.addCentredArc (c.x, c.y, 70.0f, 60.0f, 0.0f, open, juce::MathConstants<float>::twoPi - open, true);
            g.setColour (skc::line.withAlpha (0.9f));
            g.strokePath (rock, juce::PathStrokeType (shelter == 3 ? 14.0f : 24.0f));
            if (shelter == 4)
            {
                g.setColour (skc::bg.withAlpha (0.5f));
                g.fillEllipse (c.x - 160.0f, c.y - 150.0f, 320.0f, 300.0f);
            }
            break;
        }
        default:
        {
            const juce::Rectangle<float> h (c.x - 80.0f, c.y - 60.0f, 160.0f, 120.0f);
            g.setColour (skc::line);
            g.drawRect (h, 8.0f);
            g.setColour (skc::steel.withAlpha (0.6f));
            for (int k = 0; k < 3; ++k) g.fillRect (h.getRight() - 6.0f, h.getY() + 20.0f + (float) k * 34.0f, 4.0f, 14.0f);   // windows
            g.setColour (skc::bg);
            g.fillRect (h.getCentreX() - 12.0f, h.getBottom() - 8.0f, 24.0f, 8.0f);   // door gap
            break;
        }
    }
}

void WeatherMap::paint (juce::Graphics& g)
{
    beginClip (g);
    const auto b = getLocalBounds().toFloat();
    const auto c = centre();

    drawShelter (g, view.shelter);

    // rain
    const float rainK = view.rain;
    if (rainK > 0.01f)
    {
        juce::Random r ((juce::int64) (time * 30.0));
        const int n = (int) (160.0f * rainK);
        g.setColour (skc::steel.withAlpha (0.35f));
        for (int i = 0; i < n; ++i)
        {
            const float x = r.nextFloat() * b.getWidth(), y = r.nextFloat() * b.getHeight();
            g.fillRect (x, y, 1.0f, 2.0f);
        }
        const float k = maxR() / 25.0f;
        for (int i = 0; i < 12; ++i)
        {
            const float age = view.dropAge[(size_t) i];
            if (age > 0.5f) continue;
            const auto p = c + juce::Point<float> (view.dropX[(size_t) i] * k, -view.dropY[(size_t) i] * k);
            const float rr = 2.0f + age * 16.0f;
            g.setColour (skc::steel.withAlpha (0.5f * (1.0f - age / 0.5f)));
            g.drawEllipse (p.x - rr, p.y - rr * 0.6f, rr * 2.0f, rr * 1.2f, 1.0f);
        }
    }

    // wind streaks
    {
        const juce::Point<float> v (-std::sin (view.gustDir), std::cos (view.gustDir));
        for (auto& s : streaks)
        {
            if (s.life <= 0.0f) continue;
            const float len = s.len * (0.5f + 1.5f * view.windSpeed);
            g.setColour (skc::text.withAlpha (0.08f + 0.3f * s.life * view.windSpeed));
            g.drawLine (s.x, s.y, s.x - v.x * len, s.y - v.y * len, 1.0f);
        }
        // the direction the gusts come from
        const float rr = maxR() + 6.0f;
        const auto a = c + juce::Point<float> (std::sin (view.gustDir) * rr, -std::cos (view.gustDir) * rr);
        juce::Path arrow;
        arrow.addArrow (juce::Line<float> (a, a + (c - a) * 0.18f), 2.0f + 2.0f * view.gust, 12.0f, 10.0f);
        g.setColour (skc::brass.withAlpha (0.55f + 0.45f * view.gust));
        g.fillPath (arrow);
        g.setFont (skc::sans (9.0f, true));
        g.drawText ("GUSTS", juce::Rectangle<float> (a.x - 30.0f, a.y - 14.0f, 60.0f, 11.0f), juce::Justification::centred, false);
    }

    // the storm, its strikes and the thunder on its way
    {
        const auto sp = stormPos (view.stormBearing, view.stormDist);
        drawCloud (g, sp, 0.7f + 0.6f * param (pThunder) / 100.0f);
        g.setColour (skc::dim);
        g.setFont (skc::sans (9.0f, true));
        g.drawText ("STORM " + juce::String (view.stormDist, 1) + " KM", juce::Rectangle<float> (sp.x - 50.0f, sp.y + 20.0f, 100.0f, 11.0f), juce::Justification::centred, false);

        const bool trueDelay = param (pTrueDelay) > 0.5f;
        float nearestWait = 1.0e9f;
        for (int i = 0; i < Dsp::NFLASH; ++i)
        {
            const float age = view.flashAge[(size_t) i];
            const float km = view.flashDist[(size_t) i];
            const float travel = trueDelay ? km * 1000.0f / 343.0f : 0.3f + km * 0.15f;
            if (age > travel + 2.0f) continue;
            const auto fp = stormPos (view.flashBearing[(size_t) i], km);
            if (age < 0.3f)
            {
                const float a = 1.0f - age / 0.3f;
                g.setColour (skc::spark.withAlpha (0.18f * a));
                g.fillRect (b);
                juce::Path bolt;
                juce::Random br ((juce::int64) (km * 977.0f + (float) i));
                juce::Point<float> p = fp;
                bolt.startNewSubPath (p);
                for (int s = 0; s < 6; ++s) { p += juce::Point<float> ((br.nextFloat() - 0.5f) * 16.0f, 9.0f); bolt.lineTo (p); }
                g.setColour (skc::spark.withAlpha (a));
                g.strokePath (bolt, juce::PathStrokeType (2.0f));
            }
            if (age < travel)
            {
                const float frac = age / juce::jmax (0.01f, travel);
                const auto wp = fp + (c - fp) * frac;
                const float dir = std::atan2 (c.x - fp.x, -(c.y - fp.y));
                juce::Path arc;
                arc.addCentredArc (wp.x, wp.y, 14.0f, 14.0f, 0.0f, dir - 0.9f, dir + 0.9f, true);
                g.setColour (skc::brass.withAlpha (0.8f));
                g.strokePath (arc, juce::PathStrokeType (2.0f));
                nearestWait = juce::jmin (nearestWait, travel - age);
            }
        }
        if (nearestWait < 1.0e8f)
        {
            g.setColour (skc::brass);
            g.setFont (skc::sans (10.0f, true));
            g.drawText ("THUNDER IN " + juce::String (nearestWait, 1) + " S", juce::Rectangle<float> (c.x - 70.0f, c.y + 44.0f, 140.0f, 12.0f),
                        juce::Justification::centred, false);
        }
        if (view.thunder > 0.02f)
            glow (g, c, 60.0f + 80.0f * view.thunder, skc::brass, 0.25f * view.thunder);
    }

    drawListener (g, c);

    legend (g, { 12.0f, 12.0f }, { { skc::text, 2.0f, false, "Wind" }, { skc::steel, 2.0f, false, "Rain" }, { skc::brass, 3.0f, false, kShelters[juce::jlimit (0, 5, view.shelter)] } });
    infoBox (g, { b.getRight() - 236.0f, 12.0f, 224.0f, 24.0f }, "Drag: turn the gusts, or move the storm");
    endClip (g);
}

void WeatherMap::handleDrag (juce::Point<float> p)
{
    const auto c = centre();
    const float ang = std::atan2 (p.x - c.x, -(p.y - c.y)) * 180.0f / juce::MathConstants<float>::pi;
    if (draggingStorm)
    {
        const float r = (p - c).getDistanceFromOrigin() / maxR();
        const float u = juce::jlimit (0.0f, 1.0f, (r - 0.3f) / 0.7f);
        dragSet (pStormBearing, ang);
        dragSet (pStormDist, std::exp (u * std::log (21.0f)) - 1.0f);
    }
    else
    {
        dragSet (pGustDir, ang);
    }
}

void WeatherMap::mouseDown (const juce::MouseEvent& e)
{
    draggingStorm = e.position.getDistanceFrom (stormPos (view.stormBearing, view.stormDist)) < 36.0f;
    if (draggingStorm) dragBegin (pStormDist, pStormBearing);
    else dragBegin (pGustDir, -1);
    handleDrag (e.position);
}

void WeatherMap::mouseDrag (const juce::MouseEvent& e) { handleDrag (e.position); }
void WeatherMap::mouseUp (const juce::MouseEvent&) { dragEnd(); }
void WeatherMap::mouseDoubleClick (const juce::MouseEvent&) { resetParams ({ pGustDir }); }

//==============================================================================
WeathercallerEditor::WeathercallerEditor (WeathercallerProcessor& p)
    : Editor (p, { "Weather", "caller", "wind and rain, summoned from nothing",
                   "WEATHERCALLER", "WIND, RAIN & STORM", { "WIND", "STORM", "SHELTER", "OUTPUT" }, sk::ui::Emblem::bolt }),
      map (p)
{
    setMap (map);

    knob (pWind);
    knob (pRain);
    knob (pThunder);
    knob (pStormDist, "Distance");

    // (Wind, Rain, Thunder and Storm Distance live on the big knobs only)
    heading (0, "WIND");
    row (0, pGust);
    row (0, pGustDir);
    row (0, pHowl);
    row (0, pWidth);
    heading (0, "SOURCE");
    row (0, pSource);

    heading (1, "RAIN");
    choices (1, pRainType, 3);
    row (1, pDrop);
    heading (1, "STORM");
    row (1, pStormBearing);
    toggle (1, pTrueDelay, "Speed of Sound (true delay)");
    button (1, "CALL LIGHTNING", [this] { proc.sendCommand (cmdStrike); });

    heading (2, "SHELTER");
    choices (2, pShelter, 3);
    row (2, pSpace);

    heading (3, "OUTPUT");
    row (3, pLevel);
    row (3, pDry);
    row (3, pCeiling);

    outputSection (3);

    finish();
}

void WeathercallerEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    labels.add ("WIND");    values.add (fmt (pWind));
    labels.add ("RAIN");    values.add (fmt (pRain));
    labels.add ("CEILING"); values.add (fmt (pCeiling));
    rightLabel = "SHELTER";
    rightValue = fmt (pShelter);
}
