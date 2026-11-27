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

// Holds either window and swaps them (the CONSOLE / CLASSIC key in the header), the choice kept with the session.
class VesselHost : public juce::Component
{
public:
    explicit VesselHost (VesselProcessor& p) : proc (p) { build(); }
    float minScale() const { return 0.7f; }
    void resized() override { if (inner != nullptr) inner->setBounds (getLocalBounds()); if (toggle != nullptr) toggle->setBounds (684, 594, 110, 22); }
private:
    void build()
    {
        const auto swap = [this]
        {
            proc.state->state.setProperty ("layout", (int) proc.state->state.getProperty ("layout", 0) == 0 ? 1 : 0, nullptr);
            juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<VesselHost> (this)] { if (safe != nullptr) { safe->inner.reset(); safe->build(); } });
        };
        toggle.reset();
        if ((int) proc.state->state.getProperty ("layout", 0) == 1) inner = std::make_unique<VesselConsole> (proc, swap);
        else inner = std::make_unique<VesselEditor> (proc);
        addAndMakeVisible (*inner);
        inner->setBounds (getLocalBounds());
        if ((int) proc.state->state.getProperty ("layout", 0) == 0)
        {
            // the classic window's key to the console layout (the console has its own CLASSIC key in the header)
            toggle = std::make_unique<sk::ui::TextButton> ("CONSOLE");
            toggle->setTooltip ("Try the console layout (like Temper): the same controls, laid out as knobs and screens.");
            toggle->onClick = swap;
            addAndMakeVisible (*toggle);
            toggle->setBounds (684, 594, 110, 22);
        }
    }
    VesselProcessor& proc;
    std::unique_ptr<juce::Component> inner;
    std::unique_ptr<sk::ui::TextButton> toggle;
};

juce::AudioProcessorEditor* VesselTraits::createEditor (sk::SkProcessorBase& p)
{
    vesselPalette();
    skc::soft = true; skc::softTheme = 1; skc::softRadius = 10.0f;   // the soft skin, charcoal slate in Vessel's lilac (SkUI.h)
    return new sk::ui::ScaledEditor (p, std::make_unique<VesselHost> (static_cast<VesselProcessor&> (p)), VesselConsole::kW, VesselConsole::kH, 0.7f);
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
    const juce::Colour liquid = skc::soft ? skc::brass : liquidColour ((int) std::lround (param (pLiquid)));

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

    // ---- the plate (860 x 212): the two big knobs (Tame / Emphasize on the left, Remove / Add on the right) either side of the vessel, the
    // Liquid as a row of chips above it, and under the right knob the Hear Change and Level It buttons and the gear
    plate (std::make_unique<sk::ui::Knob> (proc, pAmount, juce::String()), { 14, 18, 160, 128 });
    plate (std::make_unique<sk::ui::Knob> (proc, pTake, juce::String()), { 698, 18, 148, 128 });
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
        gear->setTooltip ("More: the walls (on / off, height, leak) and lock randomness.");
        gear->onClick = [this] { openExtras(); };
        gearButton = plate (std::move (gear), { 820, 173, 24, 24 });
    }
    // the output strip, under the EQ strip: the Ceiling, the output level, the limiter light
    plate (std::make_unique<sk::ui::Row> (proc, pCeiling, juce::String()), { 188, 181, 294, 22 });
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

    wideCard (0, "TONE", "the water decides", art (0));
    row (0, pThreshold, kParams[pThreshold].name);
    row (0, pFocus, kParams[pFocus].name);
    row (0, pSpeed, kParams[pSpeed].name);
    row (0, pRange, kParams[pRange].name);
    choices (0, pBands, 2, 24);
    toggle (0, pLift, kParams[pLift].name);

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
    row (0, pMix, kParams[pMix].name);
    row (0, pOutput, kParams[pOutput].name);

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


//==============================================================================
VesselTank::VesselTank (VesselProcessor& p) : typed (p)
{
    setInterceptsMouseClicks (true, false);
    setMouseCursor (juce::MouseCursor::UpDownLeftRightResizeCursor);
    setTooltip ("Drag in the water to pour; Shift scoops; Alt or right-drag stirs; double-click levels it.");
    draw = [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawTank (g, r); };
}

void VesselTank::tick()
{
    t += 1.0f / 30.0f;
    if (typed.copyView (v)) have = true;
    levelSm += (v.level - levelSm) * 0.3f;
    if (dragging)
    {
        const float cells = dragX * (float) Dsp::kN / tank().getWidth();
        typed.postEvent (tool == 0 ? evPour : (tool == 1 ? evScoop : evStir), juce::jlimit (0.0f, 1.0f, (pos.x - tank().getX()) / tank().getWidth()), cells, 2.0f);
        dragX = 0.0f;
    }
    repaint();
}

void VesselTank::mouseDown (const juce::MouseEvent& e)
{
    if (! tank().expanded (10.0f).contains (e.position)) return;
    dragging = true;
    tool = e.mods.isShiftDown() ? 1 : (e.mods.isAltDown() || e.mods.isRightButtonDown() ? 2 : 0);
    pos = lastPos = e.position;
    dragX = 0.0f;
}

void VesselTank::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging) return;
    dragX += e.position.x - lastPos.x;
    lastPos = e.position; pos = e.position;
}

void VesselTank::drawTank (juce::Graphics& g, juce::Rectangle<float> scr)
{
    using namespace vcon;
    const auto tk = tank();
    const juce::Rectangle<float> st (12.0f, 140.0f, (float) getWidth() - 24.0f, 58.0f);
    g.setColour (kText); g.setFont (mono (11.0f));
    g.drawText (">> THE VESSEL: " + juce::String (kLiquidNames[juce::jlimit (0, kNumLiquids - 1, juce::roundToInt (typed.getParam (pLiquid)))]).toUpperCase(), juce::Rectangle<float> (12.0f, 4.0f, 260.0f, 20.0f), juce::Justification::centredLeft, false);
    g.setColour (kTextDim); g.setFont (mono (9.5f));
    g.drawText ("LOW  <->  HIGH", juce::Rectangle<float> (scr.getRight() - 150.0f, 4.0f, 138.0f, 20.0f), juce::Justification::centredRight, false);
    g.setColour (kTextDim.withAlpha (0.22f));
    for (int i = 0; i <= 3; ++i) g.fillRect (tk.getX(), tk.getY() + tk.getHeight() * (float) i / 3.0f, tk.getWidth(), 1.0f);

    auto height = [&] (int i)
    {
        const float h = (have ? v.h[i] : 0.5f) + 0.012f * levelSm * std::sin (t * 7.0f + (float) i * 0.45f);
        return juce::jlimit (0.0f, 1.0f, h);
    };
    juce::Path water;
    water.startNewSubPath (tk.getX(), tk.getBottom());
    for (int i = 0; i < Dsp::kN; ++i) water.lineTo (tk.getX() + ((float) i + 0.5f) / (float) Dsp::kN * tk.getWidth(), tk.getBottom() - height (i) * tk.getHeight());
    water.lineTo (tk.getRight(), tk.getBottom());
    water.closeSubPath();
    g.setGradientFill (juce::ColourGradient::vertical (kAc.withAlpha (0.8f), tk.getY(), kAc.darker (0.85f).withAlpha (0.9f), tk.getBottom()));
    g.fillPath (water);
    juce::Path surface;
    for (int i = 0; i < Dsp::kN; ++i)
    {
        const float x = tk.getX() + ((float) i + 0.5f) / (float) Dsp::kN * tk.getWidth(), y = tk.getBottom() - height (i) * tk.getHeight();
        if (i == 0) surface.startNewSubPath (x, y); else surface.lineTo (x, y);
    }
    g.setColour (kAcHi); g.strokePath (surface, juce::PathStrokeType (1.6f));
    if (have && v.storm > 0.02f)
    {
        g.setColour (kText.withAlpha (0.35f));
        const int n = (int) (v.storm * 14.0f) + 1;
        for (int k = 0; k < n; ++k)
        {
            const float ph = std::fmod (t * 1.7f + (float) k * 0.37f, 1.0f);
            const float x = tk.getX() + std::fmod ((float) k * 97.3f + std::floor (t * 1.7f + (float) k * 0.37f) * 53.1f, tk.getWidth());
            const float y0 = tk.getY() + ph * tk.getHeight() * 0.6f;
            g.drawLine (x, y0, x - 3.0f, y0 + 8.0f, 1.0f);
        }
    }
    if (have)
    {
        const float rimY = tk.getBottom() - juce::jlimit (0.0f, 1.0f, v.rim) * tk.getHeight();
        const float gap = typed.getParam (pWallLeak) * 0.01f * 14.0f;
        for (int k = 0; k < v.nWalls; ++k)
        {
            const float x = tk.getX() + (float) v.walls[k] / (float) Dsp::kN * tk.getWidth();
            g.setColour (kText.withAlpha (0.85f)); g.fillRect (x - 1.5f, rimY, 3.0f, tk.getBottom() - rimY - gap);
            g.setColour (kText.withAlpha (0.3f)); g.fillRect (x - 1.5f, tk.getBottom() - gap, 3.0f, gap);
        }
    }
    // the strip: how far each band is above / below, and the EQ applied
    g.setColour (juce::Colours::black.withAlpha (0.3f)); g.fillRoundedRectangle (st, 4.0f);
    const float mid = st.getCentreY(), amp = st.getHeight() * 0.5f - 3.0f;
    g.setColour (kTextDim.withAlpha (0.5f)); g.drawLine (st.getX(), mid, st.getRight(), mid, 0.8f);
    if (have)
    {
        for (int b = 0; b < v.bands; ++b)
        {
            const float val = juce::jlimit (-1.0f, 1.0f, v.rel[b] / 12.0f), bw = st.getWidth() / (float) v.bands;
            g.setColour (kTextDim.withAlpha (val >= 0.0f ? 0.4f : 0.22f));
            g.fillRect (st.getX() + (float) b * bw, val >= 0.0f ? mid - val * amp : mid, bw - 1.0f, std::abs (val) * amp);
        }
        juce::Path eq;
        for (int i = 0; i < Dsp::kN; ++i)
        {
            const float x = st.getX() + ((float) i + 0.5f) / (float) Dsp::kN * st.getWidth();
            const float y = mid - juce::jlimit (-1.0f, 1.0f, v.curveDb[i] / 24.0f) * amp;
            if (i == 0) eq.startNewSubPath (x, y); else eq.lineTo (x, y);
        }
        g.setColour (kAc); g.strokePath (eq, juce::PathStrokeType (1.8f));
    }
}

//==============================================================================
VesselConsole::VesselConsole (VesselProcessor& p, std::function<void()> onSwitch) : typed (p)
{
    using namespace vcon;
    typed.recheckLicense();
    skc::applyStyle();
    lnf.refresh();
    setLookAndFeel (&lnf);
    setSize (kW, kH);

    auto dial = [this] (int param, const char* label, juce::Rectangle<int> b)
    {
        auto d = std::make_unique<Dial> (typed, param, label);
        dials.push_back (d.get());
        own (std::move (d), b);
    };
    auto seg = [this] (int param, std::vector<juce::String> names, juce::Rectangle<int> b, float font = 10.5f)
    {
        auto s = std::make_unique<Segment> (typed, param, names, font);
        segments.push_back (s.get());
        own (std::move (s), b);
    };

    // ---- header
    brand.draw = [] (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (kText); g.setFont (mono (17.0f)); g.drawText ("VESSEL", r.withTrimmedLeft (12.0f).withTrimmedBottom (8.0f), juce::Justification::centredLeft, false);
        g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawText ("EQ + COMPRESSOR + SHAPER", r.withTrimmedLeft (13.0f).withTrimmedTop (r.getHeight() - 11.0f), juce::Justification::centredLeft, false);
    };
    presetScreen.draw = [this] (juce::Graphics& g, juce::Rectangle<float> r)
    {
        const int i = typed.getPresetIndex();
        juce::String n = juce::isPositiveAndBelow (i, typed.numPresets()) ? typed.presetName (i) : juce::String ("Custom");
        if (typed.presetIsEdited()) n << " *";
        g.setColour (kTextDim); g.setFont (mono (10.0f)); g.drawText ("PRESET " + juce::String (i + 1).paddedLeft ('0', 2), r.withTrimmedLeft (10.0f), juce::Justification::centredLeft, false);
        g.setColour (kText); g.setFont (mono (12.0f)); g.drawText (n.toUpperCase(), r.withTrimmedLeft (84.0f).withTrimmedRight (10.0f), juce::Justification::centredLeft, true);
    };
    presetScreen.setInterceptsMouseClicks (true, false);
    presetScreen.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    presetScreen.addMouseListener (this, false);
    addAndMakeVisible (brand); addAndMakeVisible (presetScreen);
    prevKey.text = "<"; nextKey.text = ">"; prevKey.font = nextKey.font = 14.0f;
    prevKey.onClick = [this] { const int n = typed.numPresets(); if (n > 0) typed.applyPreset ((typed.getPresetIndex() + n - 1) % n); };
    nextKey.onClick = [this] { const int n = typed.numPresets(); if (n > 0) typed.applyPreset ((typed.getPresetIndex() + 1) % n); };
    bypassKey.text = "BYPASS"; bypassKey.red = true;
    bypassKey.isOn = [this] { auto* b = typed.state->getParameter ("bypass"); return b != nullptr && b->getValue() > 0.5f; };
    bypassKey.onClick = [this] { flip ("bypass"); };
    licenceKey.text = "ENTER KEY"; licenceKey.font = 10.5f; licenceKey.red = true; licenceKey.isOn = [] { return true; };
    licenceKey.setTooltip ("This copy isn't activated: every 50 seconds the sound goes silent for 5 seconds. Click to enter your key.");
    licenceKey.onClick = [this]
    {
        sk::lic::showDialog (*this, juce::String (typed.getName()), [this] (const juce::String& k) { return typed.activateLicense (k); }, [this] { licenceKey.setVisible (false); });
    };
    layoutKey.text = "CLASSIC"; layoutKey.font = 9.5f; layoutKey.setTooltip ("Back to the classic window: the same controls as sliders on cards.");
    layoutKey.onClick = onSwitch;
    helpButton.accent = [] { return kAc; }; helpButton.ink = [] { return kText; }; helpButton.edge = [] { return kInkDim; }; helpButton.fill = [] { return kScreen; };
    for (auto* k : { &prevKey, &nextKey, &bypassKey, &layoutKey }) addAndMakeVisible (k);
    addChildComponent (licenceKey); licenceKey.setVisible (! typed.licensed.load());
    addAndMakeVisible (helpButton);
    brand.setBounds (30, 19, 170, 30); prevKey.setBounds (214, 20, 34, 28); presetScreen.setBounds (252, 19, 290, 30); nextKey.setBounds (546, 20, 34, 28);
    helpButton.setBounds (592, 21, 26, 26); licenceKey.setBounds (632, 20, 96, 28); layoutKey.setBounds (734, 20, 50, 28); bypassKey.setBounds (790, 20, 80, 28);

    // ---- left: the status, the monitor, Hear Change, Level It, Bands, Lift
    statusScreen.draw = [this] (juce::Graphics& g, juce::Rectangle<float> r)
    {
        const int liq = juce::jlimit (0, kNumLiquids - 1, juce::roundToInt (typed.getParam (pLiquid)));
        const juce::String lines[] = { "VESSEL / LIQUID", ">> POURING...", "", ">> LIQUID  " + juce::String (kLiquidNames[liq]).toUpperCase(),
                                       ">> TAME " + skc::formatValue (typed.info (pAmount), typed.getParam (pAmount)) + "   ADD " + skc::formatValue (typed.info (pTake), typed.getParam (pTake)),
                                       ">> BANDS " + skc::formatValue (typed.info (pBands), typed.getParam (pBands)).toUpperCase() + "   CEIL " + skc::formatValue (typed.info (pCeiling), typed.getParam (pCeiling)) };
        float y = r.getY() + 9.0f;
        for (int i = 0; i < 6; ++i)
        {
            g.setColour (i == 1 ? kTextDim : kText); g.setFont (mono (i == 0 ? 11.5f : 10.0f));
            g.drawText (lines[i], juce::Rectangle<float> (r.getX() + 12.0f, y, r.getWidth() - 20.0f, 14.0f), juce::Justification::centredLeft, true);
            y += i == 2 ? 6.0f : 14.0f;
        }
    };
    monitorScreen.draw = [this] (juce::Graphics& g, juce::Rectangle<float> r)
    {
        const bool have = tankScreen != nullptr && tankScreen->haveView();
        const auto& v = tankScreen->view();
        auto dbOf = [] (float lin) { return lin > 1.0e-4f ? juce::Decibels::gainToDecibels (lin) : -100.0f; };
        g.setColour (kTextDim); g.setFont (mono (9.5f)); g.drawText (">> MONITOR", r.withTrimmedLeft (10.0f).withHeight (16.0f), juce::Justification::centredLeft, false);
        g.setColour (kText); g.setFont (mono (9.5f, false));
        const bool lim = have && v.limGr > 0.1f;
        g.drawText (lim ? "LIMITER: HOLDING AT THE CEILING" : "LIMITER: IDLE", r.withTrimmedLeft (10.0f).withTrimmedTop (16.0f).withHeight (14.0f), juce::Justification::centredLeft, false);
        for (int ch = 0; ch < 2; ++ch)
        {
            const float y = r.getY() + 32.0f + 8.0f * (float) ch, db = have ? dbOf (ch == 0 ? v.peakL : v.peakR) : -100.0f;
            const juce::Rectangle<float> bar (r.getX() + 12.0f, y, 150.0f, 5.0f);
            g.setColour (juce::Colours::white.withAlpha (0.08f)); g.fillRoundedRectangle (bar, 2.0f);
            g.setColour (db >= -1.0f ? kRed : kAc); g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f)), 2.0f);
        }
        const float pk = have ? juce::jmax (v.peakL, v.peakR) : 0.0f;
        g.setColour (kText); g.drawText (pk > 1.0e-3f ? juce::String (juce::Decibels::gainToDecibels (pk), 1) + " dB" : juce::String ("-inf"), juce::Rectangle<float> (r.getX() + 170.0f, r.getY() + 28.0f, 70.0f, 16.0f), juce::Justification::centredLeft, false);
    };
    addAndMakeVisible (statusScreen); addAndMakeVisible (monitorScreen);
    statusScreen.setBounds (28, 72, 246, 102); monitorScreen.setBounds (28, 198, 246, 54);
    hearKey.text = "HEAR CHANGE"; hearKey.font = 11.5f; hearKey.isOn = [this] { return typed.getParam (pListen) > 0.5f; };
    hearKey.setTooltip ("Play only what Vessel adds or removes (processed minus original).");
    hearKey.onClick = [this] { typed.setParamFromUi (pListen, typed.getParam (pListen) > 0.5f ? 0.0f : 1.0f); };
    levelKey.text = "LEVEL IT"; levelKey.font = 11.5f; levelKey.setTooltip ("Level the liquid back to flat (or double-click the vessel).");
    levelKey.onClick = [this] { typed.postEvent (evFlatten); };
    addAndMakeVisible (hearKey); addAndMakeVisible (levelKey);
    hearKey.setBounds (28, 258, 246, 26); levelKey.setBounds (28, 290, 246, 26);
    seg (pBands, { "32 BANDS", "64 BANDS" }, { 28, 322, 120, 24 }, 9.5f);
    seg (pLift, { "LIFT COOL" }, { 154, 322, 120, 24 }, 9.5f);

    // ---- centre: the vessel, the liquids
    tankScreen = std::make_unique<VesselTank> (typed);
    tankScreen->setBounds (298, 72, 414, 216); addAndMakeVisible (*tankScreen);
    seg (pLiquid, { "FONT", "CHRISM", "MEAD", "QUICKSILV", "ELIXIR", "ICHOR", "PITCH" }, { 298, 310, 414, 36 }, 9.0f);

    // ---- right: the two big knobs, the blend
    dial (pAmount, "Tame/Emph", { 736, 78, 68, 100 }); dial (pTake, "Remove/Add", { 804, 78, 68, 100 });
    dial (pMix, "Mix", { 736, 226, 68, 70 }); dial (pOutput, "Output", { 804, 226, 68, 70 });
    seg (pHeatStyle, { "EMBER", "BRAND", "CHALICE" }, { 736, 318, 136, 24 }, 8.5f);

    // ---- bottom: tone, zones, dynamics, finish (six knobs in two rows of three each)
    struct Item { int p; const char* l; };
    auto group = [&] (int x, std::vector<Item> items)
    {
        for (size_t i = 0; i < items.size(); ++i)
            dial (items[i].p, items[i].l, { x + (int) (i % 3) * 66, 386 + (int) (i / 3) * 98, 64, 90 });
    };
    group (30, { { pThreshold, "Threshold" }, { pFocus, "Focus" }, { pSpeed, "Speed" }, { pRange, "Range" } });
    group (234, { { pCross1, "Zone 1|2" }, { pCross2, "Zone 2|3" }, { pLow, "Low push" }, { pMid, "Mid push" }, { pHigh, "High push" }, { pWall3, "Extra wall" } });
    group (462, { { pDynThresh, "Squash th." }, { pSquash, "Squash" }, { pSplash, "Splash" }, { pPool, "Pool" }, { pHush, "Hush" }, { pLoudness, "Loudness" } });
    group (668, { { pHeat, "Heat" }, { pSizzle, "Sizzle" }, { pStorm, "Storm" }, { pCeiling, "Ceiling" } });
    moreKey.text = "MORE..."; moreKey.font = 10.5f; moreKey.setTooltip ("More: the walls (on / off, height, leak) and lock randomness.");
    moreKey.onClick = [this] { openExtras(); };
    addAndMakeVisible (moreKey); moreKey.setBounds (742, 520, 124, 28);

    startTimerHz (30);
}

void VesselConsole::flip (const char* id)
{
    if (auto* prm = typed.state->getParameter (id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->getValue() < 0.5f ? 1.0f : 0.0f);
        prm->endChangeGesture();
    }
}

void VesselConsole::presetMenu()
{
    juce::PopupMenu m;
    const int cur = typed.getPresetIndex();
    for (int i = 0; i < typed.numPresets(); ++i) m.addItem (i + 1, typed.presetName (i), true, i == cur);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetScreen).withMaximumNumColumns (3), [this] (int r) { if (r > 0) typed.applyPreset (r - 1); });
}

void VesselConsole::openExtras()
{
    juce::CallOutBox::launchAsynchronously (std::make_unique<ExtrasPanel> (typed), getLocalArea (&moreKey, moreKey.getLocalBounds()), this);
}

void VesselConsole::timerCallback()
{
    tankScreen->tick();
    for (auto* k : { &prevKey, &nextKey, &bypassKey, &licenceKey, &hearKey, &levelKey, &moreKey, &layoutKey }) k->refresh();
    for (auto* d : dials) d->refresh();
    for (auto* s : segments) s->refresh();
    for (vcon::Screen* s : { &presetScreen, &statusScreen, &monitorScreen }) s->repaint();
    if (licenceKey.isVisible() && typed.licensed.load()) licenceKey.setVisible (false);
}

void VesselConsole::paint (juce::Graphics& g)
{
    using namespace vcon;
    const auto b = getLocalBounds().toFloat();
    g.setGradientFill (juce::ColourGradient (kBack.brighter (0.07f), b.getCentreX(), 0.0f, kBack.darker (0.3f), b.getCentreX(), b.getBottom(), false));
    g.fillRect (b);
    panel (g, { 20, 14, 860, 40 }); panel (g, { 20, 64, 262, 118 }); panel (g, { 20, 190, 262, 162 });
    panel (g, { 290, 64, 430, 232 }); panel (g, { 290, 304, 430, 48 }); panel (g, { 728, 64, 152, 140 }); panel (g, { 728, 212, 152, 140 }, true);
    panel (g, { 20, 362, 424, 230 }); panel (g, { 452, 362, 428, 230 });
    caption (g, "BLEND", { 740, 215, 100, 12 }, kInk); caption (g, "HEAT STYLE", { 740, 303, 100, 12 }, kInk);
    caption (g, "I  TONE", { 34, 367, 120, 14 }, kInk); caption (g, "II  ZONES", { 244, 367, 120, 14 }, kInk);
    caption (g, "III  DYNAMICS", { 466, 367, 140, 14 }, kInk); caption (g, "IV  FINISH", { 672, 367, 120, 14 }, kInk);
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.fillRect (226.0f, 384.0f, 1.0f, 196.0f); g.fillRect (664.0f, 384.0f, 1.0f, 196.0f);
    grimoire::credit (g, juce::Rectangle<float> (20.0f, (float) kH - 28.0f, (float) kW - 40.0f, 18.0f), kInkDim, juce::Justification::centred);
}
