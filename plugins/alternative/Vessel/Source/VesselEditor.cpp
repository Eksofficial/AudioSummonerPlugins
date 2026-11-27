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
              wallLeak (p, pWallLeak, kParams[pWallLeak].name), lock (p, p.lockParam(), "Lock Randomness")
        {
            for (juce::Component* c : all()) addAndMakeVisible (c);
            setSize (340, 10 + 26 * 4 + 10);
        }
        void resized() override
        {
            int y = 10;
            for (juce::Component* c : all()) { c->setBounds (10, y, getWidth() - 20, 22); y += 26; }
        }
        void paint (juce::Graphics& g) override { g.fillAll (skc::bg); }

    private:
        std::array<juce::Component*, 4> all() { return { &walls, &wallHeight, &wallLeak, &lock }; }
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
    // the plate is an old card with a worn gold border (the rites' card, in the chalice's black and gold)
    {
        if (! card.isValid()) card = sk::card::makeCard (860, 212, juce::Colour (0xff0b090f), juce::Colour (0xff9a7fcb), 7717u);
        g.drawImageTransformed (card, juce::AffineTransform::scale (0.5f));
    }
    {   // the plate as three modules: the dial that tames or emphasizes, the vessel, the dial that removes or adds
        const auto arc = sk::ui::arcAccents (skc::brass, 4);
        const juce::Rectangle<float> left (8.0f, 4.0f, 172.0f, 204.0f), mid (184.0f, 2.0f, 498.0f, 208.0f), right (686.0f, 4.0f, 166.0f, 204.0f);
        sk::ui::drawModuleBody (g, left, arc.front(), 5); sk::ui::drawModuleHeader (g, left, {}, "Tame / Emphasize", arc.front(), std::abs (param (pAmount)) > 0.5f, false);
        sk::ui::drawModuleBody (g, mid, skc::brass, 7);
        sk::ui::drawModuleBody (g, right, arc.back(), 6); sk::ui::drawModuleHeader (g, right, {}, "Remove / Add", arc.back(), std::abs (param (pTake)) > 0.5f, false);
    }

    const auto tk = tank(), st = strip();
    const juce::Colour liquid = liquidColour ((int) std::lround (param (pLiquid)));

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

}

//==============================================================================
VesselEditor::VesselEditor (VesselProcessor& p)
    : Editor (p, { "Ves", "sel", "EQ, compressor and transient shaper in one liquid",
                   "VESSEL", "TONE AND DYNAMICS", { "VESSEL" }, sk::ui::Emblem::gem, 3, "BOOK IV", 4, 4 }),
      typed (p), map (p)
{
    setMap (map);
    setTightRows();   // six rows (or a dial and three) fit a card only at 30 px apart
    setMatteKnobs();  // the dials: matte black discs in a black ring that carries the arc

    // ---- the plate (860 x 212): the two big knobs (Tame / Emphasize on the left, Remove / Add on the right) either side of the vessel, the
    // Liquid as a row of chips above it, and under the right knob the Hear Change and Level It buttons and the gear
    const auto arc = sk::ui::arcAccents (skc::brass, 4);   // each card its own tint, an arc of hues round Vessel's lilac
    {   // the two big knobs take the ends of the arc and glow a little
        auto* tame = plate (std::make_unique<sk::ui::Knob> (proc, pAmount, juce::String()), { 16, 46, 152, 124 });
        auto* take = plate (std::make_unique<sk::ui::Knob> (proc, pTake, juce::String()), { 696, 46, 150, 124 });
        sk::ui::setSigil (tame->slider, 1); sk::ui::setSigil (take->slider, 2);
        sk::ui::setAccent (*tame, arc.front()); sk::ui::setGlow (*tame, 0.7f);
        sk::ui::setAccent (*take, arc.back());  sk::ui::setGlow (*take, 0.7f);
    }
    plate (std::make_unique<sk::ui::ChoiceGrid> (proc, pLiquid, 7), { 188, 5, 480, 22 });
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
        hearButton = plate (std::move (b), { 694, 176, 88, 24 });
    }
    {
        auto b = std::make_unique<sk::ui::TextButton> ("LEVEL IT");
        b->setTooltip ("Level the liquid back to flat (or double-click the vessel).");
        b->onClick = [this] { typed.postEvent (evFlatten); };
        plate (std::move (b), { 786, 176, 62, 24 });
    }
    {
        auto gear = std::make_unique<GearButton>();
        gear->setTooltip ("More: the walls (on / off, height, leak) and lock randomness.");
        gear->onClick = [this] { openExtras(); };
        gearButton = plate (std::move (gear), { 822, 12, 22, 22 });
    }
    // the output strip, under the EQ strip: the Ceiling, the output level, the limiter light
    // (on glass under the vessel and its band strip, not over the liquid)
    plate (std::make_unique<GlassBack>(), { 182, 177, 506, 30 });
    plate (std::make_unique<sk::ui::Row> (proc, pCeiling, juce::String()), { 190, 181, 292, 22 });
    plate (std::make_unique<OutputMeter> (map), { 490, 181, 192, 22 });

    // ---- the four cards (a wide Hand of four: each 208 px, 78 px of picture)
    const PV pv = [this] (int i) { return typed.getParam (i); };
    auto art = [this, pv] (int which)
    {
        return std::function<void (juce::Graphics&, juce::Rectangle<float>)> ([this, pv, which] (juce::Graphics& g, juce::Rectangle<float> box)
        {
            const Dsp::View* v = map.hasView() ? &map.currentView() : nullptr;
            if (which == 0) artTone (g, box, pv, v);
            else if (which == 1) artZones (g, box, pv, v);
            else if (which == 2) artDynamics (g, box, pv, v);
            else artFinish (g, box, pv, v);
        });
    };

    setCardAccents (arc);
    setModuleCards();   // the cards are modules: ribbon title with a wax seal, the live picture, dials, a slider or two, three captioned values along the foot
    using VS = sk::ui::ValueStrip;
    wideCard (0, "Tone", "I", art (0));
    dials (0, { { pFocus, kParams[pFocus].name }, { pSpeed, kParams[pSpeed].name } }, 62, { 3, 4 });
    row (0, pThreshold, kParams[pThreshold].name);
    moduleFooter (0, std::make_unique<VS> (typed, std::vector<std::pair<int, juce::String>> { { pRange, "Range" }, { pBands, "Bands" }, { pLift, "Lift cool" } }), VS::kHeight);

    wideCard (0, "Zones", "II", art (1));
    dials (0, { { pCross1, kParams[pCross1].name }, { pCross2, kParams[pCross2].name } }, 62, { 5, 6 });
    row (0, pWall3, kParams[pWall3].name);
    moduleFooter (0, std::make_unique<VS> (typed, std::vector<std::pair<int, juce::String>> { { pLow, "Zone 1" }, { pMid, "Zone 2" }, { pHigh, "Zone 3" } }), VS::kHeight);

    wideCard (0, "Dynamics", "III", art (2));
    dials (0, { { pSquash, kParams[pSquash].name }, { pSplash, kParams[pSplash].name }, { pPool, kParams[pPool].name } }, 50, { 7, 8, 9 });
    row (0, pDynThresh, kParams[pDynThresh].name);
    moduleFooter (0, std::make_unique<VS> (typed, std::vector<std::pair<int, juce::String>> { { pHush, "Hush" }, { pLoudness, "Loudness" } }), VS::kHeight);

    wideCard (0, "Finish", "IV", art (3));
    sk::ui::setSigil (dial (0, pHeat, kParams[pHeat].name, 58)->slider, 10);
    choices (0, pHeatStyle, 3, 24);
    row (0, pOutput, kParams[pOutput].name);
    moduleFooter (0, std::make_unique<VS> (typed, std::vector<std::pair<int, juce::String>> { { pSizzle, "Sizzle" }, { pStorm, "Storm" }, { pMix, "Mix" } }), VS::kHeight);

    finish();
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
    // the cards with something going on light up, easing in and out: TONE while the EQ is moving the sound (the hottest band), DYNAMICS while the
    // limiter takes level off, FINISH with the Storm
    if (map.hasView())
    {
        const auto& v = map.currentView();
        const float target[4] = { juce::jlimit (0.0f, 1.0f, v.hotDb / 12.0f), 0.0f, v.limGr > 0.1f ? 1.0f : 0.0f, juce::jlimit (0.0f, 1.0f, v.storm) };
        for (int i = 0; i < 4; ++i)
        {
            cardGlow[(size_t) i] += (target[i] - cardGlow[(size_t) i]) * 0.3f;
            setCardGlow (0, i, cardGlow[(size_t) i] < 0.02f ? 0.0f : cardGlow[(size_t) i]);
        }
    }
}

void VesselEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    labels.add ("LIQUID");  values.add (fmt (pLiquid));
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
