#include "VesselEditor.h"
#include "SkOutputStrip.h"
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
            g.drawText ("LIMITER", 148, 0, 44, getHeight(), juce::Justification::centredLeft, false);
        }
    private:
        const VesselMap& map;
    };

    // a frosted-glass panel behind the Ceiling row and the output meter (put on the plate first, so the controls stand on it)
    class GlassBack : public juce::Component
    {
    public:
        GlassBack() : backdrop (*this) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override { sk::ui::drawGlass (g, getLocalBounds().toFloat(), 9.0f, &backdrop.get()); }
        void visibilityChanged() override { if (isShowing()) backdrop.start(); else backdrop.stop(); }
        void resized() override { backdrop.refresh(); }
    private:
        sk::ui::GlassBackdrop backdrop;   // the blurred water behind it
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
            : walls (p, pWalls, kParams[pWalls].name), wallHeight (p, pWallHeight, kParams[pWallHeight].name),
              wallLeak (p, pWallLeak, kParams[pWallLeak].name), extraWall (p, pWall3, kParams[pWall3].name), lift (p, pLift, kParams[pLift].name),
              lock (p, p.lockParam(), "Lock Randomness")
        {
            for (juce::Component* c : all()) addAndMakeVisible (c);
            setSize (340, 10 + 26 * 6 + 10);
        }
        void resized() override
        {
            int y = 10;
            for (juce::Component* c : all()) { c->setBounds (10, y, getWidth() - 20, 22); y += 26; }
        }
        void paint (juce::Graphics& g) override { g.fillAll (skc::bg); }

    private:
        std::array<juce::Component*, 6> all() { return { &walls, &wallHeight, &wallLeak, &extraWall, &lift, &lock }; }
        sk::ui::ToggleRow walls;
        sk::ui::Row wallHeight, wallLeak, extraWall;
        sk::ui::ToggleRow lift, lock;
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
    const auto tk = tank(), st = strip();
    const juce::Colour liquid = liquidColour ((int) std::lround (param (pLiquid)));
    const juce::Colour lilac = skc::brass;
    auto hzText = [] (float hz) { return hz >= 1000.0f ? juce::String (hz / 1000.0f, hz >= 10000.0f ? 0 : 1) + " kHz" : juce::String (juce::roundToInt (hz)) + " Hz"; };
    auto xOfHz = [&] (const juce::Rectangle<float>& r, float hz) { return r.getX() + std::log (hz / 20.0f) / std::log (1000.0f) * r.getWidth(); };

    // the two big dials' captions (the dials are components on the plate): the name, the value, and what it does
    {
        const struct { float cx; int p; const char* name; const char* sub; } d[2] = {
            { 62.0f, pAmount, "TAME / EMPHASIZE", "drains loud bands \xc2\xb7 fills them" },
            { 798.0f, pTake, "REMOVE / ADD", "tidy and quiet \xc2\xb7 lift and open" } };
        for (const auto& k : d)
        {
            const float v = param (k.p);
            g.setColour (skc::text); g.setFont (grimoire::on() ? grimoire::display (13.0f) : skc::title (10.0f));
            g.drawText (k.name, juce::Rectangle<float> (k.cx - 62.0f, 139.0f, 124.0f, 20.0f), juce::Justification::centred, false);
            g.setFont (grimoire::on() ? grimoire::display (23.0f) : skc::title (16.0f));
            g.drawText ((v > 0.5f ? "+" : (v < -0.5f ? juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x92")) : "")) + juce::String (juce::roundToInt (std::abs (v))) + " %", juce::Rectangle<float> (k.cx - 62.0f, 157.0f, 124.0f, 26.0f), juce::Justification::centred, false);
            g.setColour (skc::dim); g.setFont (grimoire::on() ? grimoire::italic (11.5f) : skc::sans (9.5f));
            g.drawText (juce::String (juce::CharPointer_UTF8 (k.sub)), juce::Rectangle<float> (k.cx - 62.0f, 186.0f, 124.0f, 16.0f), juce::Justification::centred, false);
        }
        g.setColour (skc::dim); g.setFont (grimoire::on() ? grimoire::display (12.0f) : skc::title (8.5f).withExtraKerningFactor (0.15f));
        g.drawText ("LIQUID", juce::Rectangle<float> (640.0f, 5.0f, 54.0f, 22.0f), juce::Justification::centredRight, false);
    }

    // the vessel's body: a dark rounded frame
    g.setColour (juce::Colour (0xff100d1d));
    g.fillRoundedRectangle (tk.expanded (2.0f), 10.0f);

    // the liquid
    {
        juce::Graphics::ScopedSaveState clipSave (g); juce::Path frame; frame.addRoundedRectangle (tk, 9.0f); g.reduceClipRegion (frame);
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

    }
    // the walls, each with its crossover tag
    if (haveView)
    {
        const float rimY = tk.getBottom() - juce::jlimit (0.0f, 1.0f, view.rim) * tk.getHeight();
        const float gap = param (pWallLeak) * 0.01f * 14.0f;
        for (int k = 0; k < view.nWalls; ++k)
        {
            const float x = tk.getX() + (float) view.walls[k] / (float) Dsp::kN * tk.getWidth();
            g.setColour (skc::text.withAlpha (0.85f));
            g.fillRect (x - 1.5f, juce::jmin (rimY, tk.getY() + 22.0f), 3.0f, tk.getBottom() - juce::jmin (rimY, tk.getY() + 22.0f) - gap);
            g.setColour (skc::text.withAlpha (0.3f));
            g.fillRect (x - 1.5f, tk.getBottom() - gap, 3.0f, gap);
            if (k < 2)   // the first two walls are the crossovers: a tag with the frequency
            {
                const juce::String tag = hzText (param (k == 0 ? pCross1 : pCross2));
                g.setFont (skc::sans (10.0f, true));
                const float tw = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), tag) + 12.0f;
                const juce::Rectangle<float> tr (x - tw * 0.5f, tk.getY() + 3.0f, tw, 16.0f);
                g.setColour (lilac); g.fillRoundedRectangle (tr, 4.0f);
                g.setColour (juce::Colour (0xff17122a)); g.drawText (tag, tr, juce::Justification::centred, false);
            }
        }
    }
    g.setColour (juce::Colour (0xff3a3452));
    g.drawRoundedRectangle (tk.expanded (2.0f), 10.0f, 1.2f);

    // under the vessel: what each of the three zones does now (the gain it applies)
    {
        const float c1 = juce::jlimit (60.0f, 1000.0f, param (pCross1)), c2 = juce::jlimit (1000.0f, 10000.0f, juce::jmax (param (pCross2), c1 * 1.5f));
        const float xs[4] = { tk.getX(), xOfHz (tk, c1), xOfHz (tk, c2), tk.getRight() };
        static const char* names[3] = { "LOW", "MID", "HIGH" };
        g.setFont (skc::sans (10.5f)); g.setColour (skc::dim);
        for (int z = 0; z < 3; ++z)
        {
            const float gdb = haveView ? view.zoneGain[z] : 0.0f;
            const juce::String txt = juce::String (names[z]) + " " + (gdb > 0.05f ? "+" : (gdb < -0.05f ? juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x92")) : "")) + juce::String (std::abs (gdb), 1) + " dB";
            g.drawText (txt, juce::Rectangle<float> (xs[z], tk.getBottom() + 4.0f, xs[z + 1] - xs[z], 14.0f), juce::Justification::centred, false);
        }
    }

    // the strip: the EQ applied (a line, +12 to -12 dB)
    g.setColour (juce::Colour (0xff100d1d)); g.fillRoundedRectangle (st, 8.0f);
    g.setColour (juce::Colour (0xff2d2742)); g.drawRoundedRectangle (st.reduced (0.5f), 8.0f, 1.0f);
    const float mid = st.getCentreY(), amp = st.getHeight() * 0.5f - 5.0f;
    g.setColour (skc::border); g.drawLine (st.getX() + 6.0f, mid, st.getRight() - 6.0f, mid, 0.8f);
    if (haveView)
    {
        juce::Path eq;
        for (int i = 0; i < Dsp::kN; ++i)
        {
            const float x = st.getX() + ((float) i + 0.5f) / (float) Dsp::kN * st.getWidth();
            const float y = mid - juce::jlimit (-1.0f, 1.0f, view.curveDb[i] / 12.0f) * amp;
            if (i == 0) eq.startNewSubPath (x, y); else eq.lineTo (x, y);
        }
        g.setColour (lilac); g.strokePath (eq, juce::PathStrokeType (1.8f));
    }
    g.setFont (skc::sans (9.0f)); g.setColour (skc::dim);
    g.drawText ("+12", juce::Rectangle<float> (st.getRight() + 5.0f, st.getY() + 1.0f, 30.0f, 11.0f), juce::Justification::centredLeft, false);
    g.drawText ("0", juce::Rectangle<float> (st.getRight() + 5.0f, mid - 5.5f, 30.0f, 11.0f), juce::Justification::centredLeft, false);
    g.drawText (juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x92")) + "12", juce::Rectangle<float> (st.getRight() + 5.0f, st.getBottom() - 12.0f, 30.0f, 11.0f), juce::Justification::centredLeft, false);
    static const struct { float hz; const char* label; } marks[5] = { { 20.0f, "20" }, { 100.0f, "100" }, { 1000.0f, "1k" }, { 10000.0f, "10k" }, { 20000.0f, "20k" } };
    for (const auto& m : marks)
    {
        const float x = xOfHz (st, m.hz);
        if (m.hz > 20.0f && m.hz < 20000.0f) { g.setColour (skc::border.withAlpha (0.6f)); g.drawLine (x, st.getY() + 4.0f, x, st.getBottom() - 4.0f, 0.7f); }
        g.setColour (skc::dim);
        g.drawText (m.label, juce::Rectangle<float> (x - 16.0f, st.getBottom() + 2.0f, 32.0f, 11.0f), m.hz <= 20.0f ? juce::Justification::centredLeft : (m.hz >= 20000.0f ? juce::Justification::centredRight : juce::Justification::centred), false);
    }
    g.setFont (grimoire::on() ? grimoire::italic (11.0f) : skc::sans (9.0f)); g.setColour (skc::dim.withAlpha (0.9f));
    g.drawText (juce::String (juce::CharPointer_UTF8 ("Drag pours \xc2\xb7 Shift scoops \xc2\xb7 Alt or right-drag stirs \xc2\xb7 Double-click levels \xc2\xb7 Drag a wall to move a crossover")), juce::Rectangle<float> (tk.getX(), 224.0f, tk.getWidth(), 13.0f), juce::Justification::centred, false);
}

//==============================================================================
namespace
{
    const juce::Colour kTeal (0xff8fd6c4), kLilac (0xffb79cf5), kAmber (0xfff0b36a), kRose (0xffef8fb1);
    const juce::String kMinus (juce::CharPointer_UTF8 ("\xe2\x88\x92"));

    // the Liquid names as pills across the top of the vessel
    class LiquidPills : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
    {
    public:
        explicit LiquidPills (VesselProcessor& p) : proc (p) { startTimerHz (10); setMouseCursor (juce::MouseCursor::PointingHandCursor); setTooltip ("The liquid the tank is made of: it decides how the water answers."); }
        void paint (juce::Graphics& g) override
        {
            const auto& info = proc.info (pLiquid);
            const int sel = juce::roundToInt (proc.getParam (pLiquid));
            g.setFont (skc::sans (12.5f));
            float x = 0.0f;
            for (int i = 0; i < info.numChoices; ++i)
            {
                const juce::String name = info.choices[i];
                const float w = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), name) + 26.0f;
                const juce::Rectangle<float> r (x, 1.0f, w, (float) getHeight() - 2.0f);
                if (i == sel) { g.setColour (skc::brass); g.fillRoundedRectangle (r, r.getHeight() * 0.5f); g.setColour (juce::Colour (0xff17122a)); }
                else { g.setColour (juce::Colour (0xff3a3452)); g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() * 0.5f, 1.0f); g.setColour (skc::text.withAlpha (0.85f)); }
                g.drawText (name, r, juce::Justification::centred, false);
                spans[(size_t) i] = { x, x + w }; x += w + 6.0f;
            }
        }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (! e.mouseWasClicked()) return;
            for (int i = 0; i < proc.info (pLiquid).numChoices; ++i)
                if ((float) e.x >= spans[(size_t) i].first && (float) e.x <= spans[(size_t) i].second)
                    if (auto* prm = proc.state->getParameter (proc.info (pLiquid).id))
                    { prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 ((float) i)); prm->endChangeGesture(); }
        }
    private:
        void timerCallback() override { repaint(); }
        VesselProcessor& proc; std::array<std::pair<float, float>, 8> spans {};
    };

    // "Bands" and its 32 / 64 switch on one line
    class BandsRow : public juce::Component
    {
    public:
        explicit BandsRow (VesselProcessor& p) : choice (p, pBands, 2) { addAndMakeVisible (choice); }
        void resized() override { choice.setBounds (getWidth() - 132, 1, 132, getHeight() - 2); }
        void paint (juce::Graphics& g) override { g.setColour (skc::text); g.setFont (skc::sans (12.5f)); g.drawText ("Bands", 0, 0, getWidth() - 140, getHeight(), juce::Justification::centredLeft, false); }
    private:
        sk::ui::ChoiceGrid choice;
    };

    // a name over a row of choices (the Heat style)
    class LabelledChoice : public juce::Component
    {
    public:
        LabelledChoice (VesselProcessor& p, int param, int cols, const juce::String& text) : choice (p, param, cols), label (text) { addAndMakeVisible (choice); }
        void resized() override { choice.setBounds (0, 18, getWidth(), getHeight() - 18); }
        void paint (juce::Graphics& g) override { g.setColour (skc::text); g.setFont (skc::sans (12.5f)); g.drawText (label, 0, 0, getWidth(), 16, juce::Justification::centredLeft, false); }
    private:
        sk::ui::ChoiceGrid choice; juce::String label;
    };

    // Hear Change and Level It side by side
    class ButtonPair : public juce::Component
    {
    public:
        ButtonPair (std::function<void()> hearClick, std::function<void()> levelClick)
        {
            hear = std::make_unique<sk::ui::TextButton> ("HEAR CHANGE"); level = std::make_unique<sk::ui::TextButton> ("LEVEL IT");
            hear->setTooltip ("Play only what Vessel adds or removes (processed minus original)."); level->setTooltip ("Level the liquid back to flat (or double-click the vessel).");
            hear->onClick = std::move (hearClick); level->onClick = std::move (levelClick);
            addAndMakeVisible (*hear); addAndMakeVisible (*level);
        }
        void resized() override { const int w = (getWidth() - 8) / 2; hear->setBounds (0, 0, w, getHeight()); level->setBounds (w + 8, 0, w, getHeight()); }
        std::unique_ptr<sk::ui::TextButton> hear, level;
    };

    // the three zones as tiles: the gain each applies now
    class ZoneTiles : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
    {
    public:
        explicit ZoneTiles (const VesselMap& m) : map (m) { startTimerHz (15); }
        void paint (juce::Graphics& g) override
        {
            static const char* names[3] = { "LOW", "MID", "HIGH" };
            const juce::Colour cols[3] = { kTeal, kLilac, kAmber };
            const float w = ((float) getWidth() - 12.0f) / 3.0f;
            for (int z = 0; z < 3; ++z)
            {
                const juce::Rectangle<float> r ((float) z * (w + 6.0f), 0.0f, w, (float) getHeight());
                g.setColour (juce::Colour (0xff100d1d)); g.fillRoundedRectangle (r, 8.0f);
                g.setColour (juce::Colour (0xff2d2742)); g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
                g.setColour (skc::dim); g.setFont (grimoire::on() ? grimoire::display (12.0f) : skc::title (8.5f).withExtraKerningFactor (0.15f));
                g.drawText (names[z], r.withHeight (17.0f).translated (0.0f, 3.0f), juce::Justification::centred, false);
                const float gdb = map.hasView() ? map.currentView().zoneGain[z] : 0.0f;
                g.setColour (cols[z]); g.setFont (skc::sans (21.0f).boldened());
                g.drawText ((gdb < -0.05f ? kMinus : juce::String()) + juce::String (std::abs (gdb), 1), r.withTrimmedTop (16.0f).withHeight (26.0f), juce::Justification::centred, false);
                g.setColour (skc::dim); g.setFont (skc::sans (9.5f));
                g.drawText ("dB now", r.withTrimmedTop (41.0f).withHeight (12.0f), juce::Justification::centred, false);
                g.setColour (cols[z]); g.fillRoundedRectangle (r.getX() + 12.0f, r.getBottom() - 8.0f, r.getWidth() - 24.0f, 3.0f, 1.5f);
            }
        }
    private:
        void timerCallback() override { repaint(); }
        const VesselMap& map;
    };

    // "Zone edges 250 Hz . 2.5 kHz (drag the walls)"
    class EdgesNote : public juce::Component, private juce::Timer
    {
    public:
        explicit EdgesNote (VesselProcessor& p) : proc (p) { startTimerHz (5); }
        void paint (juce::Graphics& g) override
        {
            auto hz = [] (float f) { return f >= 1000.0f ? juce::String (f / 1000.0f, 1) + " kHz" : juce::String (juce::roundToInt (f)) + " Hz"; };
            g.setColour (skc::dim); g.setFont (grimoire::on() ? grimoire::italic (11.5f) : skc::sans (9.5f));
            g.drawText ("Zone edges " + hz (proc.getParam (pCross1)) + juce::String (juce::CharPointer_UTF8 (" \xc2\xb7 ")) + hz (proc.getParam (pCross2)) + " (drag the walls)", getLocalBounds(), juce::Justification::centred, false);
        }
    private:
        void timerCallback() override { repaint(); }
        VesselProcessor& proc;
    };

    // the Output row under the cards: Mix, Output, Ceiling, the level of each side and the limiter's light
    class OutputBar : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
    {
    public:
        OutputBar (VesselProcessor& p, const VesselMap& m) : map (m), mix (p, pMix, "Mix"), output (p, pOutput, "Output"), ceiling (p, pCeiling, "Ceiling")
        {
            for (auto* r : { &mix, &output, &ceiling }) { r->setStacked (true); addAndMakeVisible (*r); }
            setTooltip ("Output level after the limiter (peak of each side, falling 20 dB a second). The light comes on while the limiter is taking level off.");
            startTimerHz (30);
        }
        void resized() override { mix.setBounds (91, 7, 140, 30); output.setBounds (255, 7, 139, 30); ceiling.setBounds (420, 7, 138, 30); }
        void paint (juce::Graphics& g) override
        {
            const auto r = getLocalBounds().toFloat();
            g.setColour (juce::Colour (0xff17142a)); g.fillRoundedRectangle (r, 10.0f);
            g.setColour (juce::Colour (0xff2d2742)); g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, 1.0f);
            g.setColour (skc::dim); g.setFont (grimoire::on() ? grimoire::display (13.0f) : skc::title (9.0f).withExtraKerningFactor (0.2f));
            g.drawText ("OUTPUT", 18, 0, 70, getHeight(), juce::Justification::centredLeft, false);
            const bool have = map.hasView(); const auto& v = map.currentView();
            auto fill = [] (float db) { return juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f); };
            auto dbOf = [] (float lin) { return lin > 1.0e-4f ? juce::Decibels::gainToDecibels (lin) : -100.0f; };
            g.setColour (skc::dim); g.setFont (skc::sans (10.0f));
            g.drawText ("L", 584, 8, 12, 12, juce::Justification::centred, false); g.drawText ("R", 584, 22, 12, 12, juce::Justification::centred, false);
            for (int ch = 0; ch < 2; ++ch)
            {
                const float y = 10.0f + 14.0f * (float) ch, db = have ? dbOf (ch == 0 ? v.peakL : v.peakR) : -100.0f, bw = 178.0f;
                g.setColour (juce::Colour (0xff100d1d)); g.fillRoundedRectangle (601.0f, y, bw, 7.0f, 3.5f);
                g.setColour (db >= -1.0f ? skc::rust : kTeal); g.fillRoundedRectangle (601.0f, y, bw * fill (db), 7.0f, 3.5f);
            }
            g.setColour (skc::dim.withAlpha (0.8f)); g.fillRect (601.0f + 178.0f * fill (-6.0f) - 0.5f, 8.0f, 1.0f, 22.0f);
            const float pk = have ? juce::jmax (v.peakL, v.peakR) : 0.0f;
            g.setColour (skc::dim); g.setFont (skc::sans (10.0f));
            g.drawText (pk > 1.0e-3f ? juce::String (juce::roundToInt (juce::Decibels::gainToDecibels (pk))) + " dBFS peak" : juce::String ("- dBFS peak"), 790, 6, 64, 14, juce::Justification::centredRight, false);
            const bool on = have && v.limGr > 0.1f;
            g.setColour (on ? skc::rust : juce::Colour (0xff2d2742)); g.fillEllipse (792.0f, 25.0f, 8.0f, 8.0f);
            g.setColour (on ? skc::text : skc::dim); g.drawText ("LIMITER", 802, 21, 52, 16, juce::Justification::centredLeft, false);
        }
    private:
        void timerCallback() override { repaint(); }
        const VesselMap& map; sk::ui::Row mix, output, ceiling;
    };
}

//==============================================================================
VesselEditor::VesselEditor (VesselProcessor& p)
    : Editor (p, { "Ves", "sel", "EQ, compressor and transient shaper in one liquid",
                   "VESSEL", "TONE AND DYNAMICS", { "VESSEL" }, sk::ui::Emblem::gem, 3, "", 4, 4, false, 4 }),
      typed (p), map (p)
{
    setMap (map);
    setTightRows();
    setPillSliders();   // slim sliders with a small rounded thumb

    // ---- the plate (860 x 238): the two big dials round the vessel, the Liquid as pills over it, the gear. The map draws the dials' names and values.
    {
        auto* tame = plate (std::make_unique<sk::ui::Knob> (proc, pAmount, juce::String()), { 5, 11, 114, 114 });
        auto* take = plate (std::make_unique<sk::ui::Knob> (proc, pTake, juce::String()), { 741, 11, 114, 114 });
        tame->setTextShown (false); take->setTextShown (false);
    }
    plate (std::make_unique<LiquidPills> (p), { 166, 3, 470, 24 });
    {
        auto gear = std::make_unique<GearButton>();
        gear->setTooltip ("More: the walls (on / off, height, leak, Extra Wall), Lift Cool Bands and lock randomness.");
        gear->onClick = [this] { openExtras(); };
        gearButton = plate (std::move (gear), { 832, 3, 24, 24 });
    }

    // ---- the four cards: flat panels with a coloured dot
    setModuleCards (true, true);
    setCardAccents ({ kLilac, kTeal, kAmber, kRose });
    wideCard (0, "Tone", {}, {});
    row (0, pThreshold, "Threshold");
    row (0, pFocus, kParams[pFocus].name);
    row (0, pSpeed, kParams[pSpeed].name);
    row (0, pRange, kParams[pRange].name);
    custom (0, std::make_unique<BandsRow> (p), 30);

    wideCard (0, "Zones", {}, {});
    custom (0, std::make_unique<ZoneTiles> (map), 58);
    custom (0, std::make_unique<EdgesNote> (p), 14);
    row (0, pLow, "Low push");
    row (0, pMid, "Mid push");
    row (0, pHigh, "High push");

    wideCard (0, "Dynamics", {}, {});
    row (0, pDynThresh, "Threshold");
    row (0, pSquash, kParams[pSquash].name);
    row (0, pSplash, kParams[pSplash].name);
    row (0, pPool, kParams[pPool].name);
    row (0, pHush, kParams[pHush].name);
    row (0, pLoudness, kParams[pLoudness].name);

    wideCard (0, "Finish", {}, {});
    row (0, pHeat, kParams[pHeat].name);
    custom (0, std::make_unique<LabelledChoice> (p, pHeatStyle, 3, "Heat style"), 44);
    row (0, pSizzle, kParams[pSizzle].name);
    row (0, pStorm, kParams[pStorm].name);
    {
        auto bp = std::make_unique<ButtonPair> ([this]
        {
            if (auto* prm = typed.state->getParameter (typed.info (pListen).id))
            { prm->beginChangeGesture(); prm->setValueNotifyingHost (typed.getParam (pListen) > 0.5f ? 0.0f : 1.0f); prm->endChangeGesture(); }
        }, [this] { typed.postEvent (evFlatten); });
        hearButton = bp->hear.get();
        custom (0, std::move (bp), 30);
    }

    finish();
    underCards (std::make_unique<OutputBar> (p, map), 42);
}


void VesselEditor::openExtras()
{
    if (gearButton == nullptr) return;
    juce::CallOutBox::launchAsynchronously (std::make_unique<ExtrasPanel> (typed), getLocalArea (gearButton, gearButton->getLocalBounds()), this);
}

void VesselEditor::tick()
{
    if (hearButton != nullptr)
    {
        const bool on = typed.getParam (pListen) > 0.5f;
        hearButton->setToggleState (on, juce::dontSendNotification);
        hearButton->setButtonText (on ? "HEARING CHANGE" : "HEAR CHANGE");
    }
}

void VesselEditor::footer (juce::StringArray&, juce::StringArray&, juce::String&, juce::String&) {}
