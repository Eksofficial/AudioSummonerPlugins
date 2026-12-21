#include "OrbitEditor.h"
#include <algorithm>
#include <cmath>

using namespace orb;

namespace
{
    void orbitPalette()
    {
        // the wide Hand's look: a deep blue-black card with a pale blue accent
        skc::grimoireAccent() = { juce::Colour (0xff6fa8d8), juce::Colour (0xffe6eef6), juce::Colour (0xff8fa0b0), juce::Colour (0xff090c10) };
    }

    juce::Font captionFont() { return (grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.1f); }

    using PV = std::function<float (int)>;

    class Caption : public juce::Component
    {
    public:
        explicit Caption (const juce::String& t) : text (t) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override
        {
            g.setColour (skc::brass);
            g.setFont (captionFont());
            g.drawText (text, getLocalBounds(), juce::Justification::centredLeft, false);
        }
    private:
        juce::String text;
    };

    // a compass: the front at the top, + to the right; a dot at (right, front) in -1..1
    void drawCompass (juce::Graphics& g, juce::Rectangle<float> r, float right, float front, float spread, float up, juce::Colour ring, juce::Colour dot, bool labels)
    {
        const auto c = r.getCentre();
        const float rad = std::min (r.getWidth(), r.getHeight()) * 0.5f - 3.0f;
        g.setColour (ring.withAlpha (0.5f)); g.drawEllipse (c.x - rad, c.y - rad, rad * 2.0f, rad * 2.0f, 1.0f);
        g.setColour (ring.withAlpha (0.22f)); g.drawEllipse (c.x - rad * 0.5f, c.y - rad * 0.5f, rad, rad, 1.0f);
        g.drawLine (c.x - rad, c.y, c.x + rad, c.y, 1.0f); g.drawLine (c.x, c.y - rad, c.x, c.y + rad, 1.0f);
        if (labels)
        {
            g.setColour (ring.withAlpha (0.8f)); g.setFont (skc::title (9.5f));
            g.drawText ("FRONT", (int) (c.x - 30), (int) (c.y - rad - 1), 60, 12, juce::Justification::centred, false);
        }
        const float len = std::sqrt (right * right + front * front);
        const float k = len > 1.0f ? 1.0f / len : 1.0f;
        const float px = c.x + right * k * rad * 0.92f, py = c.y - front * k * rad * 0.92f;
        const float size = 5.0f + 7.0f * (1.0f - juce::jlimit (0.0f, 1.0f, spread));
        g.setColour (dot.withAlpha (0.25f)); g.fillEllipse (px - size * 1.8f, py - size * 1.8f, size * 3.6f, size * 3.6f);
        const auto col = dot.interpolatedWith (up > 0.0f ? juce::Colours::white : juce::Colours::black, 0.55f * juce::jlimit (0.0f, 1.0f, std::abs (up)));
        if (spread > 0.6f) { g.setColour (col); g.drawEllipse (px - size, py - size, size * 2.0f, size * 2.0f, 2.0f); }
        else { g.setColour (col); g.fillEllipse (px - size, py - size, size * 2.0f, size * 2.0f); }
    }

    //==========================================================================
    void artSource (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv)
    {
        const float az = pv (pAzimuth) * 3.14159265f / 180.0f, el = pv (pElevation) * 3.14159265f / 180.0f;
        const float d = juce::jlimit (0.5f, 100.0f, pv (pDistance)), far = std::log10 (d * 2.0f) / std::log10 (200.0f);
        drawCompass (g, r.reduced (4.0f), std::sin (az) * std::cos (el) * (0.25f + 0.75f * far), std::cos (az) * std::cos (el) * (0.25f + 0.75f * far),
                     pv (pSize) * 0.01f, std::sin (el), skc::brass, skc::brass, false);
    }

    void artTurn (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const Dsp::View* v)
    {
        // the scene's turn: an arc for yaw, a bar for pitch, a bar for roll
        const float yaw = v != nullptr ? v->yaw : pv (pYaw), pitch = v != nullptr ? v->pitch : pv (pPitch), roll = v != nullptr ? v->roll : pv (pRoll);
        const auto c = juce::Point<float> (r.getX() + r.getWidth() * 0.34f, r.getCentreY());
        const float rad = std::min (r.getWidth() * 0.3f, r.getHeight() * 0.5f - 4.0f);
        g.setColour (skc::brass.withAlpha (0.4f)); g.drawEllipse (c.x - rad, c.y - rad, rad * 2.0f, rad * 2.0f, 1.0f);
        const float a = -yaw * 3.14159265f / 180.0f;   // the scene turns clockwise for + yaw: the front mark moves right
        g.setColour (skc::brass);
        g.drawLine (c.x, c.y, c.x + std::sin (-a) * rad, c.y - std::cos (-a) * rad, 2.0f);
        g.fillEllipse (c.x + std::sin (-a) * rad - 3.0f, c.y - std::cos (-a) * rad - 3.0f, 6.0f, 6.0f);
        auto bar = [&] (float x, float v, float range)
        {
            const float h = r.getHeight() - 14.0f, mid = r.getCentreY();
            g.setColour (skc::brass.withAlpha (0.35f)); g.drawLine (x, mid - h * 0.5f, x, mid + h * 0.5f, 1.0f);
            g.setColour (skc::brass); g.fillEllipse (x - 4.0f, mid - juce::jlimit (-1.0f, 1.0f, v / range) * h * 0.5f - 4.0f, 8.0f, 8.0f);
        };
        bar (r.getX() + r.getWidth() * 0.68f, pitch, 90.0f);
        bar (r.getX() + r.getWidth() * 0.86f, roll, 90.0f);
    }

    void artListener (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv)
    {
        // a head from above with two ears, and the decoder's sharpness as the width of the lobe in front
        const auto c = r.getCentre();
        const float rad = std::min (r.getWidth(), r.getHeight()) * 0.28f;
        g.setColour (skc::brass); g.drawEllipse (c.x - rad, c.y - rad, rad * 2.0f, rad * 2.0f, 1.6f);
        g.fillEllipse (c.x - rad - 3.0f, c.y - 5.0f, 6.0f, 10.0f); g.fillEllipse (c.x + rad - 3.0f, c.y - 5.0f, 6.0f, 10.0f);
        g.drawLine (c.x - 5.0f, c.y - rad + 1.0f, c.x, c.y - rad - 6.0f, 1.6f); g.drawLine (c.x + 5.0f, c.y - rad + 1.0f, c.x, c.y - rad - 6.0f, 1.6f);
        const float sharp = 0.15f + 0.7f * pv (pSharp) * 0.01f;
        g.setColour (skc::brass.withAlpha (0.4f));
        juce::Path lobe; lobe.startNewSubPath (c.x, c.y);
        for (int i = -30; i <= 30; ++i)
        {
            const float th = (float) i / 30.0f * 1.2f, rr = (rad * 2.2f) * std::pow (std::max (0.0f, std::cos (th * (1.0f + (1.0f - sharp) * 0.0f))), 0.5f + 5.0f * sharp);
            lobe.lineTo (c.x + std::sin (th) * rr, c.y - std::cos (th) * rr);
        }
        lobe.closeSubPath();
        g.strokePath (lobe, juce::PathStrokeType (1.2f));
    }
}

juce::AudioProcessorEditor* OrbitTraits::createEditor (sk::SkProcessorBase& p)
{
    orbitPalette();
    skc::useSoftSkin();   // the soft skin (SkUI.h)
    return sk::ui::makeEditor<OrbitEditor> (static_cast<OrbitProcessor&> (p));
}

//==============================================================================
OrbitMap::OrbitMap (OrbitProcessor& p) : MapBase (p), typed (p) {}

void OrbitMap::tick()
{
    if (typed.copyView (view)) haveView = true;
    if (haveView)
    {
        fx += (-view.dirLeft - fx) * 0.3f; fy += (view.dirFront - fy) * 0.3f; fz += (view.dirUp - fz) * 0.3f;
        flevel += (view.level - flevel) * 0.3f;
    }
    repaint();
}

void OrbitMap::paint (juce::Graphics& g)
{
    beginClip (g);
    const auto text = skc::text, dim = skc::dim, brass = skc::brass;

    // the scene from above
    {
        const juce::Rectangle<float> r (330.0f, 8.0f, 196.0f, 196.0f);
        g.setColour (skc::mapBg.withAlpha (0.9f)); g.fillRoundedRectangle (r, 3.0f);
        g.setColour (brass.withAlpha (0.4f)); g.drawRoundedRectangle (r, 3.0f, 1.0f);
        const float len = std::sqrt (fx * fx + fy * fy + fz * fz);
        drawCompass (g, r.reduced (8.0f), fx, fy, juce::jlimit (0.0f, 1.0f, 1.0f - len), fz, brass, text, true);
        if (haveView && view.needFour)
        {
            g.setColour (juce::Colour (0xffd9503a)); g.setFont (skc::title (10.5f));
            g.drawText ("NEEDS 4+ CHANNELS", r.reduced (8.0f, 8.0f), juce::Justification::centred, false);
        }
    }
    // how high, and how loud
    {
        const juce::Rectangle<float> r (534.0f, 8.0f, 22.0f, 196.0f);
        g.setColour (skc::mapBg.withAlpha (0.9f)); g.fillRoundedRectangle (r, 3.0f);
        g.setColour (brass.withAlpha (0.4f)); g.drawRoundedRectangle (r, 3.0f, 1.0f);
        g.setColour (brass.withAlpha (0.3f)); g.drawHorizontalLine (juce::roundToInt (r.getCentreY()), r.getX() + 3.0f, r.getRight() - 3.0f);
        const float y = r.getCentreY() - juce::jlimit (-1.0f, 1.0f, fz) * (r.getHeight() * 0.5f - 8.0f);
        g.setColour (text); g.fillEllipse (r.getCentreX() - 5.0f, y - 5.0f, 10.0f, 10.0f);
        g.setColour (dim); g.setFont (skc::title (9.0f));
        g.drawText ("UP", r.withHeight (12.0f).translated (0.0f, 2.0f), juce::Justification::centred, false);
        g.drawText ("DN", r.withTop (r.getBottom() - 14.0f), juce::Justification::centred, false);
    }
    // the words
    {
        const juce::Rectangle<float> r (570.0f, 8.0f, 84.0f, 196.0f);
        const auto mode = juce::jlimit (0, 3, juce::roundToInt (param (pMode)));
        static const char* const lines[4] = { "the speakers of the track become W Y Z X", "channel 1 is placed as one object", "the scene is turned in place", "W Y Z X become speakers or ears" };
        g.setColour (dim); g.setFont (skc::title (10.0f));
        g.drawFittedText (juce::String (lines[mode]) + "\n\nchannels 1 to 4 carry W, Y, Z, X", r.reduced (2.0f).toNearestInt(), juce::Justification::topLeft, 8);
    }
    endClip (g);
}

//==============================================================================
OrbitEditor::OrbitEditor (OrbitProcessor& p)
    : Editor (p, { "Or", "bit", "the scene, turned",
                   "ORBIT", "FIRST-ORDER AMBISONICS", { "SPHERE" }, sk::ui::Emblem::circles, 3, "BOOK III", 3, 3 }),
      typed (p), map (p)
{
    setMap (map);
    setTightRows();

    // ---- the plate (860 x 212)
    auto list = [this] (int param, int cols, juce::Rectangle<int> r)
    {
        auto cg = std::make_unique<sk::ui::ChoiceGrid> (proc, param, cols);
        cg->setListStyle (true);
        plate (std::move (cg), r);
    };
    const int rowH = 24;
    plate (std::make_unique<Caption> ("MODE"),      { 16, 6, 120, 18 });   list (pMode,   1, { 12, 24, 150, rowH * 4 });
    plate (std::make_unique<Caption> ("DECODE TO"), { 16, 124, 120, 18 }); list (pOutput, 1, { 12, 142, 150, rowH * 3 });

    // ---- the three cards
    const PV pv = [this] (int i) { return typed.getParam (i); };
    auto art = [this, pv] (int which)
    {
        return std::function<void (juce::Graphics&, juce::Rectangle<float>)> ([this, pv, which] (juce::Graphics& g, juce::Rectangle<float> box)
        {
            const orb::Dsp::View* v = map.hasView() ? &map.currentView() : nullptr;
            if (which == 0) artSource (g, box, pv);
            else if (which == 1) artTurn (g, box, pv, v);
            else artListener (g, box, pv);
        });
    };

    wideCard (0, "I THE SOURCE", "one sound, placed", art (0));
    row (0, pAzimuth, "Azimuth");
    row (0, pElevation, "Elevation");
    row (0, pDistance, "Distance");
    row (0, pSize, "Size");

    wideCard (0, "II THE TURN", "the whole scene", art (1));
    row (0, pYaw, "Yaw");
    row (0, pPitch, "Pitch");
    row (0, pRoll, "Roll");
    row (0, pSpin, "Spin");

    wideCard (0, "III THE LISTENER", "who hears it", art (2));
    row (0, pSharp, "Sharpness");
    row (0, pLfe, "Decode LFE");
    row (0, pGain, "Output");
    row (0, pCeiling, "Ceiling");

    enableLightMode();
    finish();
}

void OrbitEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    static const char* const modes[4] = { "encode", "object", "rotate", "decode" };
    labels.add ("MODE");
    values.add (modes[juce::jlimit (0, 3, juce::roundToInt (typed.getParam (pMode)))]);
    labels.add ("TURN");
    if (! map.hasView()) values.add ("0");
    else
    {
        const auto& v = map.currentView();
        values.add ("yaw " + juce::String (juce::roundToInt (v.yaw)) + "  pitch " + juce::String (juce::roundToInt (v.pitch)) + "  roll " + juce::String (juce::roundToInt (v.roll)));
    }
    rightLabel = "TRACK";
    if (! map.hasView()) rightValue = "-";
    else rightValue = map.currentView().needFour ? juce::String ("needs 4+ channels") : juce::String (map.currentView().channels) + " channels";
}
