#include "VesselEditor.h"
#include "SkCard.h"
#include <algorithm>
#include <cmath>

using namespace vsl;

// Vessel 2.0: the wide Hand (frame 3) on a card: a plate (Liquid list, the vessel, Heat style and buttons) over four cards,
// TONE, ZONES, DYNAMICS and FINISH, so nothing needs the settings window for everyday work.

namespace
{
    // lilac on violet-black (was black and gold until 1.19.0)
    void vesselPalette()
    {
        skc::grimoireAccent() = { juce::Colour (0xffbf9df0), juce::Colour (0xffe4d4fb), juce::Colour (0xff9d8cc0), juce::Colour (0xff231a36) };
    }


    // the colour of what is in the vessel
    juce::Colour liquidColour (int liquid)
    {
        static const juce::Colour c[kNumLiquids] = {
            juce::Colour (0xff6fd0e8),   // Font: holy water
            juce::Colour (0xffd9a441),   // Chrism: anointing oil
            juce::Colour (0xffe8b84a),   // Mead
            juce::Colour (0xffc9d3d8),   // Quicksilver
            juce::Colour (0xffe07ac8),   // Elixir (pink-violet: the whole window is lilac now)
            juce::Colour (0xffa8283a),   // Ichor
            juce::Colour (0xff6b5a52) }; // Pitch
        return c[juce::jlimit (0, kNumLiquids - 1, liquid)];
    }

    // the colour of a material (earth tones)
    juce::Colour materialColour (int m)
    {
        static const juce::Colour c[kNumMaterials] = {
            juce::Colour (0xffd8c08a),   // Sand
            juce::Colour (0xff7a5a3a),   // Dirt
            juce::Colour (0xff9a948c),   // Gravel
            juce::Colour (0xffb8714a),   // Clay
            juce::Colour (0xff6c7078),   // Rock
            juce::Colour (0xff8892a8) }; // Iron filings
        return c[juce::jlimit (0, kNumMaterials - 1, m)];
    }

    using PV = std::function<float (int)>;

    // The output strip's meter, on the plate beside the Ceiling slider: the peak of each channel after the limiter (60 dB range, falling 20 dB a
    // second), the louder one as a number, and a light that comes on while the limiter is taking level off. Reads the map's snapshot.
    class OutputMeter : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit OutputMeter (const VesselMap& m) : map (m)
        {
            setTooltip ("Output level after the limiter (peak of each side, falling 20 dB a second). The light comes on while the limiter is taking level off: the Ceiling is where it holds.");
        }
        void paint (juce::Graphics& g) override
        {
            const bool have = map.hasView();
            const auto& v = map.currentView();
            auto dbOf = [] (float lin) { return lin > 1.0e-4f ? juce::Decibels::gainToDecibels (lin) : -100.0f; };
            auto fill = [] (float db) { return juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f); };
            const float bw = 72.0f;
            for (int ch = 0; ch < 2; ++ch)
            {
                const float y = 3.0f + 9.0f * (float) ch, db = have ? dbOf (ch == 0 ? v.peakL : v.peakR) : -100.0f;
                g.setColour (skc::bg);
                g.fillRoundedRectangle (0.0f, y, bw, 7.0f, 2.0f);
                g.setColour (db >= -1.0f ? skc::rust : (db >= -6.0f ? skc::alert : skc::brass));
                g.fillRoundedRectangle (0.0f, y, bw * fill (db), 7.0f, 2.0f);
                g.setColour (skc::border);
                g.drawRoundedRectangle (0.5f, y + 0.5f, bw - 1.0f, 6.0f, 2.0f, 1.0f);
            }
            g.setColour (skc::dim.withAlpha (0.8f));   // a tick at -6 dB
            g.fillRect (bw * fill (-6.0f) - 0.5f, 1.0f, 1.0f, 19.0f);
            const float pk = have ? juce::jmax (v.peakL, v.peakR) : 0.0f;
            g.setFont (skc::sans (11.0f));
            g.setColour (pk > 1.0e-3f ? skc::text : skc::dim);
            g.drawText (pk > 1.0e-3f ? juce::String (juce::Decibels::gainToDecibels (pk), 1) + " dB" : juce::String ("-inf"), 78, 0, 52, getHeight(), juce::Justification::centredLeft, false);
            const bool on = have && v.limGr > 0.1f;
            const juce::Rectangle<float> led (134.0f, 7.0f, 8.0f, 8.0f);
            if (on) { g.setColour (skc::rust.withAlpha (0.3f)); g.fillEllipse (led.expanded (3.0f)); }
            g.setColour (on ? skc::rust : skc::border);
            g.fillEllipse (led);
            g.setColour (on ? skc::text : skc::dim);
           #ifdef SK_GRIMOIRE_HAND
            g.drawFittedText ("Limiter", 146, 0, 46, getHeight(), juce::Justification::centredLeft, 1, 0.75f);
           #else
            g.drawText ("LIMITER", 148, 0, 44, getHeight(), juce::Justification::centredLeft, false);
           #endif
        }
    private:
        const VesselMap& map;
    };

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

    // the rest of the old window: the walls and lock (Range, Bands and Lift are on the TONE card, the Ceiling in the output strip)
    class ExtrasPanel : public juce::Component
    {
    public:
        explicit ExtrasPanel (VesselProcessor& p)
            : zs { { p, pZSplash, "Zone 1 Splash" }, { p, pZSplash + 1, "Zone 2 Splash" }, { p, pZSplash + 2, "Zone 3 Splash" } },
              zp { { p, pZPool, "Zone 1 Pool" }, { p, pZPool + 1, "Zone 2 Pool" }, { p, pZPool + 2, "Zone 3 Pool" } },
              mix (p, pMix, kParams[pMix].name), clip (p, pClip, kParams[pClip].name), walls (p, pWalls, kParams[pWalls].name), wallHeight (p, pWallHeight, kParams[pWallHeight].name),
              wallLeak (p, pWallLeak, kParams[pWallLeak].name), lock (p, p.lockParam(), "Lock Randomness")
        {
            for (juce::Component* c : all()) addAndMakeVisible (c);
            setSize (620, 10 + 26 * 6 + 10);
        }
        void resized() override
        {
            // two columns of six rows, so the callout fits under the window's top edge
            const int colW = (getWidth() - 30) / 2; int i = 0;
            for (juce::Component* c : all()) { c->setBounds (10 + (i / 6) * (colW + 10), 10 + (i % 6) * 26, colW, 22); ++i; }
        }
        void paint (juce::Graphics& g) override { g.fillAll (skc::bg); }

    private:
        std::array<juce::Component*, 12> all() { return { &zs[0], &zs[1], &zs[2], &zp[0], &zp[1], &zp[2], &mix, &clip, &walls, &wallHeight, &wallLeak, &lock }; }
        sk::ui::Row zs[3], zp[3];
        sk::ui::Row mix, clip;
        sk::ui::ToggleRow walls;
        sk::ui::Row wallHeight, wallLeak;
        sk::ui::ToggleRow lock;
    };

    //==========================================================================
    // card I, TONE: the EQ the liquid makes now (the gold line), on a dark strip
    void artTone (juce::Graphics& g, juce::Rectangle<float> r, const PV&, const Dsp::View* v)
    {
        const float mid = r.getCentreY(), amp = r.getHeight() * 0.5f - 6.0f;
        g.setColour (skc::border);
        g.drawLine (r.getX() + 6.0f, mid, r.getRight() - 6.0f, mid, 1.0f);
        if (v == nullptr) return;
        juce::Path eq;
        for (int i = 0; i < Dsp::kN; ++i)
        {
            const float x = r.getX() + 6.0f + ((float) i + 0.5f) / (float) Dsp::kN * (r.getWidth() - 12.0f);
            const float y = mid - juce::jlimit (-1.0f, 1.0f, v->curveDb[i] / 18.0f) * amp;
            if (i == 0) eq.startNewSubPath (x, y); else eq.lineTo (x, y);
        }
        g.setColour (skc::brass);
        g.strokePath (eq, juce::PathStrokeType (1.8f));
        g.setFont (skc::sans (11.0f));
        g.setColour (skc::dim);
        g.drawText ("+18", juce::Rectangle<float> (r.getX() + 6.0f, r.getY() + 1.0f, 40.0f, 14.0f), juce::Justification::centredLeft, false);
        g.drawText ("-18 dB", juce::Rectangle<float> (r.getX() + 6.0f, r.getBottom() - 15.0f, 60.0f, 14.0f), juce::Justification::centredLeft, false);
    }

    // card SHAPE: the four fixed bands as one curve
    void artShape (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv)
    {
        const float mid = r.getCentreY(), amp = r.getHeight() * 0.5f - 6.0f;
        g.setColour (skc::border);
        g.drawLine (r.getX() + 6.0f, mid, r.getRight() - 6.0f, mid, 1.0f);
        const float lo = pv (pShapeLow), bo = pv (pShapeBody), pr = pv (pShapePresence), ai = pv (pShapeAir);
        juce::Path p;
        const int n = 60;
        for (int i = 0; i <= n; ++i)
        {
            const float f = 20.0f * std::pow (1000.0f, (float) i / (float) n);   // 20 Hz .. 20 kHz
            auto bell = [f] (float fc, float db) { const float x = std::log2 (f / fc); return db * std::exp (-x * x / 1.2f); };
            const float lsh = lo / (1.0f + std::pow (f / 110.0f, 2.0f)), ash = ai / (1.0f + std::pow (9000.0f / f, 2.0f));
            const float db = lsh + bell (320.0f, bo) + bell (3000.0f, pr) + ash;
            const float x = r.getX() + 6.0f + (float) i / (float) n * (r.getWidth() - 12.0f), y = mid - juce::jlimit (-1.0f, 1.0f, db / 18.0f) * amp;
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        g.setColour (skc::brass);
        g.strokePath (p, juce::PathStrokeType (1.8f));
    }

    // card II, ZONES: the three zones between the crossovers, each with its gain now
    void artZones (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const Dsp::View* v)
    {
        const float c1 = juce::jlimit (60.0f, 1000.0f, pv (pCross1)), c2 = juce::jlimit (1000.0f, 10000.0f, juce::jmax (pv (pCross2), c1 * 1.5f));
        const float edges[4] = { 20.0f, c1, c2, 20000.0f };
        const float x0 = r.getX() + 6.0f, w = r.getWidth() - 12.0f;
        for (int z = 0; z < 3; ++z)
        {
            const float xa = x0 + std::log (edges[z] / 20.0f) / std::log (1000.0f) * w, xb = x0 + std::log (edges[z + 1] / 20.0f) / std::log (1000.0f) * w;
            const float gdb = v != nullptr ? v->zoneGain[z] : 0.0f;
            g.setColour (skc::brass.withAlpha (0.10f + 0.5f * juce::jlimit (0.0f, 1.0f, std::abs (gdb) / 8.0f)));
            g.fillRoundedRectangle (xa + 1.0f, r.getY() + 8.0f, xb - xa - 2.0f, r.getHeight() - 16.0f, 3.0f);
            static const char* names[3] = { "LOW", "MID", "HIGH" };
            juce::Rectangle<float> cell (xa, r.getY() + 8.0f, xb - xa, r.getHeight() - 16.0f);
            g.setFont (skc::sans (11.0f));
            g.setColour (skc::text.withAlpha (0.75f));
            g.drawText (names[z], cell.removeFromTop (cell.getHeight() * 0.42f), juce::Justification::centred, false);
            g.setColour (skc::text);
            g.setFont (skc::sans (12.5f, true));
            g.drawText (juce::String (gdb, 1) + " dB", cell, juce::Justification::centredTop, false);
        }
    }

    // card III, DYNAMICS: the squash pressing down, and how much of the sound Loudness, Splash and Pool are using
    void artDynamics (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const Dsp::View* v)
    {
        const float press = v != nullptr ? juce::jlimit (0.0f, 1.0f, -(v->zoneGain[0] + v->zoneGain[1] + v->zoneGain[2]) / 24.0f) : 0.0f;
        const float lid = r.getY() + 8.0f + press * (r.getHeight() * 0.35f);
        g.setColour (skc::brass);
        g.drawLine (r.getX() + 14.0f, lid, r.getRight() - 14.0f, lid, 2.4f);
        g.setColour (skc::border);
        g.drawRect (r.reduced (14.0f, 8.0f), 1.0f);
        const float amount = juce::jlimit (0.0f, 1.0f, (pv (pSquash) + pv (pLoudness)) * 0.005f);
        g.setColour (skc::brass.withAlpha (0.25f + 0.4f * amount));
        g.fillRect (juce::Rectangle<float> (r.getX() + 15.0f, lid + 2.0f, r.getWidth() - 30.0f, r.getBottom() - 9.0f - lid));
        // the most any zone is turned down right now, in dB
        const float gr = v != nullptr ? juce::jmin (0.0f, juce::jmin (v->zoneGain[0], juce::jmin (v->zoneGain[1], v->zoneGain[2]))) : 0.0f;
        g.setFont (skc::sans (12.5f, true));
        g.setColour (skc::text);
        g.drawText (juce::String (gr, 1) + " dB", r.reduced (14.0f, 8.0f), juce::Justification::centred, false);
    }

    // card IV, FINISH: the curve Heat draws (a straight line with no Heat), and the storm as rain
    void artFinish (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const Dsp::View* v)
    {
        const float heat = juce::jlimit (0.0f, 1.0f, pv (pHeat) * 0.01f), storm = v != nullptr ? v->storm : pv (pStorm) * 0.01f;
        const int style = juce::jlimit (0, 2, juce::roundToInt (pv (pHeatStyle)));
        const auto box = r.reduced (10.0f, 6.0f);
        const auto c = box.getCentre();
        juce::ColourGradient grad (skc::brass.withAlpha (0.12f + 0.45f * heat), c.x, r.getBottom(), skc::brass.withAlpha (0.0f), c.x, r.getY(), false);
        g.setGradientFill (grad);
        g.fillRect (box);
        g.setColour (skc::border);
        g.drawLine (box.getX(), c.y, box.getRight(), c.y, 1.0f);   // the axes
        g.drawLine (c.x, box.getY(), c.x, box.getBottom(), 1.0f);
        const float half = box.getHeight() * 0.5f - 2.0f, xr = 1.3f;   // input from -1.3 to 1.3
        juce::Path unity, curve;
        for (int i = 0; i <= 48; ++i)
        {
            const float x = -xr + 2.0f * xr * (float) i / 48.0f, px = c.x + x / xr * (box.getWidth() * 0.5f - 2.0f);
            const float yl = juce::jlimit (-1.0f, 1.0f, x), yc = juce::jlimit (-1.0f, 1.0f, (float) Dsp::heatCurve (style, (double) heat, (double) x));
            if (i == 0) { unity.startNewSubPath (px, c.y - yl * half); curve.startNewSubPath (px, c.y - yc * half); }
            else { unity.lineTo (px, c.y - yl * half); curve.lineTo (px, c.y - yc * half); }
        }
        g.setColour (skc::dim.withAlpha (0.55f));
        g.strokePath (unity, juce::PathStrokeType (1.0f));
        g.setColour (skc::brass);
        g.strokePath (curve, juce::PathStrokeType (2.0f));
        g.setColour (skc::text.withAlpha (0.45f));
        const int n = (int) (storm * 14.0f);
        for (int k = 0; k < n; ++k)
        {
            const float x = r.getX() + 12.0f + std::fmod ((float) k * 37.3f, r.getWidth() - 24.0f), y = r.getY() + 6.0f + std::fmod ((float) k * 19.7f, r.getHeight() - 20.0f);
            g.drawLine (x, y, x - 2.5f, y + 7.0f, 1.0f);
        }
    }
}

juce::AudioProcessorEditor* VesselTraits::createEditor (sk::SkProcessorBase& p)
{
    vesselPalette();
    skc::soft = true; skc::softTheme = 1; skc::softRadius = 10.0f; skc::softBackTint = true;   // the soft skin, coral on charcoal slate (SkUI.h)
    return sk::ui::makeEditor<VesselEditor> (static_cast<VesselProcessor&> (p));
}

//==============================================================================
VesselMap::VesselMap (VesselProcessor& p) : MapBase (p), typed (p) {}

void VesselMap::mouseDown (const juce::MouseEvent& e)
{
    if (! tank().expanded (10.0f).contains (e.position)) return;
    dragging = true;
    tool = e.mods.isShiftDown() ? 1 : (e.mods.isAltDown() || e.mods.isRightButtonDown() ? 2 : 0);
    pos = lastPos = e.position;
    dragX = 0.0f;
}

void VesselMap::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging) return;
    dragX += e.position.x - lastPos.x;
    lastPos = e.position;
    pos = e.position;
}

void VesselMap::tick()
{
    t += 1.0f / 30.0f;
    if (typed.copyView (view)) haveView = true;
    levelSm += (view.level - levelSm) * 0.3f;
    if (dragging)
    {
        // water to the cells: the tank is 480 px for 96 cells
        const float cells = dragX * (float) Dsp::kN / tank().getWidth();
        typed.postEvent (tool == 0 ? evPour : (tool == 1 ? evScoop : evStir), xToUnit (pos.x), cells, 2.0f);
        dragX = 0.0f;
    }
    repaint();
}

void VesselMap::paint (juce::Graphics& g)
{
    beginClip (g);
    // the plate is an old card with a worn gold border (the rites' card, in the chalice's black and gold)
    {
        if (skc::soft)
        {
            // the display: a dark red screen with a faint chevron texture, the vessel standing in it
            const juce::Rectangle<float> scr (178.0f, 4.0f, 500.0f, 204.0f);
            skc::softInset (g, scr, 10.0f);
            juce::Graphics::ScopedSaveState ss (g);
            juce::Path clip; clip.addRoundedRectangle (scr.reduced (1.0f), 9.0f); g.reduceClipRegion (clip);
            g.setGradientFill (juce::ColourGradient (skc::bg.interpolatedWith (skc::brass, 0.24f), scr.getCentreX(), scr.getCentreY(), skc::bg.interpolatedWith (skc::brass, 0.07f), scr.getX(), scr.getY(), true));
            g.fillRect (scr);
            g.setColour (skc::brass.withAlpha (0.07f));
            for (float x = scr.getX() - 200.0f; x < scr.getRight(); x += 14.0f) { g.drawLine (x, scr.getBottom(), x + 200.0f, scr.getY(), 1.0f); g.drawLine (x + 200.0f, scr.getBottom(), x, scr.getY(), 1.0f); }
        }
        else
        {
            if (! card.isValid()) card = sk::card::makeCard (860, 212, juce::Colour (0xff0b090f), juce::Colour (0xff9a7fcb), 7717u);
            g.drawImageTransformed (card, juce::AffineTransform::scale (0.5f));
        }
    }

    const auto tk = tank(), st = strip();
    const juce::Colour liquid = skc::soft ? skc::brass : (param (pMaterials) > 0.5f ? materialColour ((int) std::lround (param (pMaterial))) : liquidColour ((int) std::lround (param (pLiquid))));

    // the vessel's body
    g.setColour (skc::panel.withAlpha (0.92f));
    g.fillRoundedRectangle (tk.expanded (3.0f), 6.0f);

    // the liquid
    auto height = [&] (int i)
    {
        // (plus a live shimmer that follows the level, so the surface is never still while sound plays)
        const float h = (haveView ? view.h[i] : 0.5f) + 0.012f * levelSm * std::sin (t * 7.0f + (float) i * 0.45f);
        return juce::jlimit (0.0f, 1.0f, h);
    };
    juce::Path water;
    water.startNewSubPath (tk.getX(), tk.getBottom());
    for (int i = 0; i < Dsp::kN; ++i)
        water.lineTo (tk.getX() + ((float) i + 0.5f) / (float) Dsp::kN * tk.getWidth(), tk.getBottom() - height (i) * tk.getHeight());
    water.lineTo (tk.getRight(), tk.getBottom());
    water.closeSubPath();
    g.setGradientFill (juce::ColourGradient::vertical (liquid.withAlpha (0.78f), tk.getY(), liquid.darker (0.8f).withAlpha (0.9f), tk.getBottom()));
    g.fillPath (water);
    juce::Path surface;
    for (int i = 0; i < Dsp::kN; ++i)
    {
        const float x = tk.getX() + ((float) i + 0.5f) / (float) Dsp::kN * tk.getWidth(), y = tk.getBottom() - height (i) * tk.getHeight();
        if (i == 0) surface.startNewSubPath (x, y); else surface.lineTo (x, y);
    }
    g.setColour (liquid.brighter (0.6f));
    g.strokePath (surface, juce::PathStrokeType (1.6f));

    // what the liquid is doing to the sound (display only): the 0 dB line is the level surface (h = 0.5); liquid standing above it is
    // gain added (a bright band), a hollow below it is gain taken out (a faint tinted cavity), so a boost and a cut read at a glance
    {
        const float unityY = tk.getBottom() - 0.5f * tk.getHeight(), cw = tk.getWidth() / (float) Dsp::kN;
        for (int i = 0; i < Dsp::kN; ++i)
        {
            const float x = tk.getX() + (float) i * cw, y = tk.getBottom() - height (i) * tk.getHeight();
            if (y < unityY)
            {
                g.setColour (liquid.brighter (0.9f).withAlpha (0.30f));
                g.fillRect (x, y, cw + 0.5f, unityY - y);
            }
            else if (y > unityY)
            {
                g.setColour (liquid.withAlpha (0.13f));
                g.fillRect (x, unityY, cw + 0.5f, y - unityY);
            }
        }
        g.setColour (skc::text.withAlpha (0.35f));
        for (float x = tk.getX(); x < tk.getRight(); x += 8.0f) g.drawLine (x, unityY, juce::jmin (x + 4.0f, tk.getRight()), unityY, 0.8f);   // dashed
        g.setFont (skc::sans (8.5f));
        g.setColour (skc::text.withAlpha (0.55f));
        g.drawText ("0 dB", juce::Rectangle<float> (tk.getRight() - 34.0f, unityY - 11.0f, 32.0f, 10.0f), juce::Justification::centredRight, false);
    }

    if (haveView)
    {
        // the three zones: dividers at the crossovers and the gain each is carrying now
        const float c1 = juce::jlimit (60.0f, 1000.0f, param (pCross1)), c2 = juce::jlimit (1000.0f, 10000.0f, juce::jmax (param (pCross2), c1 * 1.5f));
        const float edges[4] = { 20.0f, c1, c2, 20000.0f };
        auto hzX = [&] (float hz) { return tk.getX() + std::log (hz / 20.0f) / std::log (1000.0f) * tk.getWidth(); };
        g.setFont (skc::sans (9.0f));
        for (int z = 0; z < 3; ++z)
        {
            const float xa = hzX (edges[z]), xb = hzX (edges[z + 1]);
            if (z > 0) { g.setColour (skc::text.withAlpha (0.18f)); g.drawLine (xa, tk.getY(), xa, tk.getBottom(), 0.8f); }
            g.setColour (skc::text.withAlpha (0.5f));
            g.drawText (juce::String (view.zoneGain[z], 1) + " dB", juce::Rectangle<float> (xa + 2.0f, tk.getBottom() - 11.0f, xb - xa - 4.0f, 10.0f), juce::Justification::centredLeft, false);
        }

        // the squash: a lid pressing down from the top by how much the zones are being turned down
        const float press = juce::jlimit (0.0f, 1.0f, -(view.zoneGain[0] + view.zoneGain[1] + view.zoneGain[2]) / 24.0f);
        if (press > 0.01f)
        {
            const float lidH = press * tk.getHeight() * 0.3f;
            g.setGradientFill (juce::ColourGradient (skc::bg.withAlpha (0.75f), 0.0f, tk.getY(), skc::bg.withAlpha (0.0f), 0.0f, tk.getY() + lidH, false));
            g.fillRect (tk.getX(), tk.getY(), tk.getWidth(), lidH);
            g.setColour (skc::brass.withAlpha (0.7f));
            g.drawLine (tk.getX(), tk.getY() + lidH * 0.5f, tk.getRight(), tk.getY() + lidH * 0.5f, 1.4f);
        }

        // foam on the surface where a band is standing above what it is compared with (the live spectrum), and a ring on the hottest one
        for (int b = 0; b < view.bands; ++b)
        {
            const float v = juce::jlimit (0.0f, 1.0f, view.rel[b] / 12.0f);
            if (v < 0.08f) continue;
            const float x = tk.getX() + ((float) b + 0.5f) / (float) view.bands * tk.getWidth();
            const int cell = juce::jlimit (0, Dsp::kN - 1, (int) (((float) b + 0.5f) / (float) view.bands * (float) Dsp::kN));
            const float y = tk.getBottom() - height (cell) * tk.getHeight();
            g.setColour (skc::text.withAlpha (0.25f + 0.5f * v));
            g.fillEllipse (x - 1.6f, y - 3.0f - 8.0f * v * (0.6f + 0.4f * std::sin (t * 6.0f + (float) b)), 3.2f, 3.2f);
        }
        if (view.hotDb > 1.0f)
        {
            const float x = hzX (juce::jlimit (20.0f, 20000.0f, view.hotHz));
            const int cell = juce::jlimit (0, Dsp::kN - 1, (int) ((x - tk.getX()) / tk.getWidth() * (float) Dsp::kN));
            const float y = tk.getBottom() - height (cell) * tk.getHeight();
            g.setColour (skc::text.withAlpha (0.8f));
            g.drawEllipse (x - 5.0f, y - 5.0f, 10.0f, 10.0f, 1.2f);
        }
    }

    // storm: rain slanting onto the surface
    if (haveView && view.storm > 0.02f)
    {
        g.setColour (skc::text.withAlpha (0.35f));
        const int n = (int) (view.storm * 14.0f) + 1;
        for (int k = 0; k < n; ++k)
        {
            const float ph = std::fmod (t * 1.7f + (float) k * 0.37f, 1.0f);
            const float x = tk.getX() + std::fmod ((float) k * 97.3f + std::floor (t * 1.7f + (float) k * 0.37f) * 53.1f, tk.getWidth());
            const float y0 = tk.getY() + ph * tk.getHeight() * 0.6f;
            g.drawLine (x, y0, x - 3.0f, y0 + 8.0f, 1.0f);
        }
    }

    // the walls: up to the rim, with a gap at the foot
    if (haveView)
    {
        const float rimY = tk.getBottom() - juce::jlimit (0.0f, 1.0f, view.rim) * tk.getHeight();
        const float gap = param (pWallLeak) * 0.01f * 14.0f;
        for (int k = 0; k < view.nWalls; ++k)
        {
            const float x = tk.getX() + (float) view.walls[k] / (float) Dsp::kN * tk.getWidth();
            g.setColour (skc::text.withAlpha (0.85f));
            g.fillRect (x - 1.5f, rimY, 3.0f, tk.getBottom() - rimY - gap);
            g.setColour (skc::text.withAlpha (0.3f));
            g.fillRect (x - 1.5f, tk.getBottom() - gap, 3.0f, gap);
        }
    }
    g.setColour (skc::border);
    g.drawRoundedRectangle (tk.expanded (3.0f), 6.0f, 1.2f);

    // the strip: how far each band is above / below, and the EQ applied
    g.setColour (skc::panel.withAlpha (0.6f));
    g.fillRoundedRectangle (st, 3.0f);
    const float mid = st.getCentreY(), amp = st.getHeight() * 0.5f - 3.0f;
    g.setColour (skc::border);
    g.drawLine (st.getX(), mid, st.getRight(), mid, 0.8f);
    if (haveView)
    {
        for (int b = 0; b < view.bands; ++b)
        {
            const float v = juce::jlimit (-1.0f, 1.0f, view.rel[b] / 12.0f);
            const float bw = st.getWidth() / (float) view.bands;
            g.setColour (skc::dim.withAlpha (v >= 0.0f ? 0.4f : 0.2f));
            g.fillRect (st.getX() + (float) b * bw, v >= 0.0f ? mid - v * amp : mid, bw - 1.0f, std::abs (v) * amp);
        }
        juce::Path eq;
        for (int i = 0; i < Dsp::kN; ++i)
        {
            const float x = st.getX() + ((float) i + 0.5f) / (float) Dsp::kN * st.getWidth();
            const float y = mid - juce::jlimit (-1.0f, 1.0f, view.curveDb[i] / 24.0f) * amp;
            if (i == 0) eq.startNewSubPath (x, y); else eq.lineTo (x, y);
        }
        g.setColour (skc::brass);
        g.strokePath (eq, juce::PathStrokeType (1.8f));
    }

    // frequency marks
    g.setFont (skc::sans (8.5f));
    static const struct { float hz; const char* label; } marks[3] = { { 100.0f, "100" }, { 1000.0f, "1k" }, { 10000.0f, "10k" } };
    for (const auto& m : marks)
    {
        const float x = st.getX() + std::log (m.hz / 20.0f) / std::log (1000.0f) * st.getWidth();
        g.setColour (skc::border.withAlpha (0.8f));
        g.drawLine (x, st.getY(), x, st.getBottom(), 0.7f);
        g.setColour (skc::dim);
        g.drawText (m.label, juce::Rectangle<float> (x - 14.0f, st.getBottom() + 1.0f, 28.0f, 11.0f), juce::Justification::centred, false);
    }
    endClip (g);   // (without it the light mode key was drawn inside the plate)
}

//==============================================================================
VesselEditor::VesselEditor (VesselProcessor& p)
    : Editor (p, { "Ves", "sel", "EQ, compressor and transient shaper in one liquid",
                   "VESSEL", "TONE AND DYNAMICS", { "VESSEL" }, sk::ui::Emblem::gem, 3, "BOOK IV", 4, 5 }),
      typed (p), map (p)
{
    setMap (map);
    setTightRows();   // six rows (or a dial and three) fit a card only at 30 px apart

    // ---- the plate (860 x 212): the two big knobs (Tame / Emphasize on the left, Remove / Add on the right) either side of the vessel, the
    // Liquid as a row of chips above it, and under the right knob the Hear Change and Level It buttons and the gear
    plate (std::make_unique<sk::ui::Knob> (proc, pAmount, juce::String()), { 14, 18, 160, 128 });
    plate (std::make_unique<sk::ui::Knob> (proc, pTake, juce::String()), { 698, 18, 148, 128 });
    liquidGrid = plate (std::make_unique<sk::ui::ChoiceGrid> (proc, pLiquid, 7), { 188, 5, 480, 22 });
    materialGrid = plate (std::make_unique<sk::ui::ChoiceGrid> (proc, pMaterial, 6), { 188, 5, 480, 22 });
    {
        // 2.4.0: what fills the vessel, a liquid or a material (under the Tame / Emphasize knob)
        auto b = std::make_unique<sk::ui::TextButton> ("MATERIALS");
        b->setTooltip (typed.paramHelp (pMaterials));
        b->onClick = [this]
        {
            if (auto* prm = typed.state->getParameter (typed.info (pMaterials).id))
            {
                prm->beginChangeGesture();
                prm->setValueNotifyingHost (typed.getParam (pMaterials) > 0.5f ? 0.0f : 1.0f);
                prm->endChangeGesture();
            }
        };
        mediumButton = plate (std::move (b), { 14, 149, 160, 22 });
    }
    {
        auto b = std::make_unique<sk::ui::TextButton> ("HEAR CHANGE");
        b->setTooltip ("Play only what Vessel adds or removes (processed minus original).");
        b->onClick = [this]
        {
            if (auto* prm = typed.state->getParameter (typed.info (pListen).id))
            {
                prm->beginChangeGesture();
                prm->setValueNotifyingHost (typed.getParam (pListen) > 0.5f ? 0.0f : 1.0f);
                prm->endChangeGesture();
            }
        };
        hearButton = plate (std::move (b), { 698, 149, 148, 22 });
    }
    {
        auto b = std::make_unique<sk::ui::TextButton> ("LEVEL IT");
        b->setTooltip ("Level the liquid back to flat (or double-click the vessel).");
        b->onClick = [this] { typed.postEvent (evFlatten); };
        plate (std::move (b), { 698, 174, 112, 22 });
    }
    {
        auto gear = std::make_unique<GearButton>();
        gear->setTooltip ("More: Mix, Clip, the walls (on / off, height, leak) and lock randomness.");
        gear->onClick = [this] { openExtras(); };
        gearButton = plate (std::move (gear), { 820, 173, 24, 24 });
    }
    // the output strip, under the EQ strip: the Ceiling, the output level, the limiter light
    plate (std::make_unique<sk::ui::Row> (proc, pCeiling, juce::String()), { 188, 181, 144, 22 });
    plate (std::make_unique<sk::ui::Row> (proc, pOutput, juce::String()), { 338, 181, 144, 22 });
    plate (std::make_unique<OutputMeter> (map), { 490, 181, 192, 22 });

    // ---- the five cards (a wide Hand of five)
    const PV pv = [this] (int i) { return typed.getParam (i); };
    auto art = [this, pv] (int which)
    {
        return std::function<void (juce::Graphics&, juce::Rectangle<float>)> ([this, pv, which] (juce::Graphics& g, juce::Rectangle<float> box)
        {
            const Dsp::View* v = map.hasView() ? &map.currentView() : nullptr;
            if (which == 0) artTone (g, box, pv, v);
            else if (which == 1) artZones (g, box, pv, v);
            else if (which == 4) artShape (g, box, pv);
            else if (which == 2) artDynamics (g, box, pv, v);
            else artFinish (g, box, pv, v);
        });
    };

    wideCard (0, "TONE", "the water decides", art (0));
    row (0, pThreshold, kParams[pThreshold].name);
    row (0, pFocus, kParams[pFocus].name);
    row (0, pSpeed, kParams[pSpeed].name);
    row (0, pRange, kParams[pRange].name);
    choices (0, pBands, 2, 24);
    toggle (0, pLift, kParams[pLift].name);

    wideCard (0, "SHAPE", "a plain four-band EQ", art (4));
    row (0, pShapeLow, kParams[pShapeLow].name);
    row (0, pShapeBody, kParams[pShapeBody].name);
    row (0, pShapePresence, kParams[pShapePresence].name);
    row (0, pShapeAir, kParams[pShapeAir].name);

    wideCard (0, "ZONES", "three parts of the spectrum", art (1));
    row (0, pCross1, kParams[pCross1].name);
    row (0, pCross2, kParams[pCross2].name);
    row (0, pLow, kParams[pLow].name);
    row (0, pMid, kParams[pMid].name);
    row (0, pHigh, kParams[pHigh].name);
    row (0, pWall3, kParams[pWall3].name);

    wideCard (0, "DYNAMICS", "squash, splash, pool", art (2));
    row (0, pDynThresh, kParams[pDynThresh].name);
    row (0, pSquash, kParams[pSquash].name);
    row (0, pSplash, kParams[pSplash].name);
    row (0, pPool, kParams[pPool].name);
    row (0, pHush, kParams[pHush].name);
    row (0, pLoudness, kParams[pLoudness].name);

    wideCard (0, "FINISH", "heat, air, storm", art (3));
    row (0, pHeat, kParams[pHeat].name);
    choices (0, pHeatStyle, 3, 24);
    row (0, pSizzle, kParams[pSizzle].name);
    row (0, pStorm, kParams[pStorm].name);
    row (0, pPush, kParams[pPush].name);
    toggle (0, pMatch, kParams[pMatch].name);

    enableLightMode();   // the light mode key (SkLight.h)
    finish();
}

void VesselEditor::openExtras()
{
    if (gearButton == nullptr) return;
    auto& box = juce::CallOutBox::launchAsynchronously (std::make_unique<ExtrasPanel> (typed), getLocalArea (gearButton, gearButton->getLocalBounds()), this);
    box.setAlwaysOnTop (true);   // above every card, the plate and the animated layers
    box.toFront (true);
}

void VesselEditor::tick()
{
    if (mediumButton != nullptr)
    {
        const bool mat = typed.getParam (pMaterials) > 0.5f;
        mediumButton->setToggleState (mat, juce::dontSendNotification);
        mediumButton->setButtonText (mat ? "MATERIALS" : "LIQUIDS");
        if (liquidGrid != nullptr) liquidGrid->setVisible (! mat);
        if (materialGrid != nullptr) materialGrid->setVisible (mat);
    }
    if (hearButton != nullptr)
    {
        const bool on = typed.getParam (pListen) > 0.5f;
        hearButton->setToggleState (on, juce::dontSendNotification);
        hearButton->setButtonText (on ? "HEARING CHANGE" : "HEAR CHANGE");
    }
}

void VesselEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    if (typed.getParam (pMaterials) > 0.5f) { labels.add ("MATERIAL"); values.add (fmt (pMaterial)); }
    else { labels.add ("LIQUID"); values.add (fmt (pLiquid)); }
    if (map.hasView())
    {
        const auto& v = map.currentView();
        labels.add ("HOTTEST");
        if (v.hotDb > 1.0f)
            values.add ((v.hotHz >= 1000.0f ? juce::String (v.hotHz / 1000.0f, 1) + " kHz" : juce::String (juce::roundToInt (v.hotHz)) + " Hz") + " +" + juce::String (juce::roundToInt (v.hotDb)) + " dB");
        else values.add ("-");
    }
    rightLabel = "HEAT";
    rightValue = fmt (pHeatStyle);
}
