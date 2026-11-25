#include "VesselEditor.h"
#include "SkCard.h"
#include <algorithm>
#include <cmath>

using namespace vsl;

// Vessel 2.1: the wide Hand (frame 3) with a taller plate: a bar (the liquids as flasks, Heat style, HEAR CHANGE, LEVEL IT) over the vessel, and four cards,
// TONE, ZONES, DYNAMICS and FINISH, so nothing needs the settings window for everyday work. Syntax-checked only (no JUCE here); not seen in a build yet.

namespace
{
    // black and gold, as the chalice has always been
    void vesselPalette()
    {
        skc::grimoireAccent() = { juce::Colour (0xffd9a441), juce::Colour (0xfff2d58a), juce::Colour (0xffb59a8f), juce::Colour (0xff1a1012) };
        skc::dimAtDefault = true;   // a value still at its default reads quiet; what you moved reads bright
    }

    juce::Font captionFont() { return (grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.1f); }

    // the colour of what is in the vessel
    juce::Colour liquidColour (int liquid)
    {
        static const juce::Colour c[kNumLiquids] = {
            juce::Colour (0xff6fd0e8),   // Font: holy water
            juce::Colour (0xffd9a441),   // Chrism: anointing oil
            juce::Colour (0xffe8b84a),   // Mead
            juce::Colour (0xffc9d3d8),   // Quicksilver
            juce::Colour (0xffb98cf0),   // Elixir
            juce::Colour (0xffa8283a),   // Ichor
            juce::Colour (0xff6b5a52) }; // Pitch
        return c[juce::jlimit (0, kNumLiquids - 1, liquid)];
    }

    using PV = std::function<float (int)>;

    // a small gold caption on the plate: paints text, takes no clicks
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

    // the rest of the old window: Range, Bands, Lift, the walls, the ceiling and lock
    class ExtrasPanel : public juce::Component
    {
    public:
        explicit ExtrasPanel (VesselProcessor& p)
            : range (p, pRange, "Range"), bands (p, pBands, 2), lift (p, pLift, "Lift cool bands"),
              wall3 (p, pWall3, "Extra wall"), walls (p, pWalls, "Walls in the vessel"), wallHeight (p, pWallHeight, "Wall height"),
              wallLeak (p, pWallLeak, "Wall leak"), ceiling (p, pCeiling, "Ceiling"), lock (p, p.lockParam(), "Lock Randomness (repeatable)")
        {
            for (juce::Component* c : all()) addAndMakeVisible (c);
            setSize (340, 10 + 26 * 9 + 10);
        }
        void resized() override
        {
            int y = 10;
            for (juce::Component* c : all()) { c->setBounds (10, y, getWidth() - 20, 22); y += 26; }
        }
        void paint (juce::Graphics& g) override { g.fillAll (skc::bg); }

    private:
        std::array<juce::Component*, 9> all() { return { &range, &bands, &lift, &wall3, &walls, &wallHeight, &wallLeak, &ceiling, &lock }; }
        sk::ui::Row range;
        sk::ui::ChoiceGrid bands;
        sk::ui::ToggleRow lift;
        sk::ui::Row wall3;
        sk::ui::ToggleRow walls;
        sk::ui::Row wallHeight, wallLeak, ceiling;
        sk::ui::ToggleRow lock;
    };

    //==========================================================================
    // the seven liquids as little flasks in their own colours (a choice, not a list of words)
    class FlaskPicker : public juce::Component, public juce::SettableTooltipClient,
                        private juce::AudioProcessorValueTreeState::Listener, private juce::AsyncUpdater
    {
    public:
        explicit FlaskPicker (VesselProcessor& p) : proc (p)
        {
            setTooltip (p.paramHelp (pLiquid));
            proc.state->addParameterListener (proc.info (pLiquid).id, this);
        }
        ~FlaskPicker() override { proc.state->removeParameterListener (proc.info (pLiquid).id, this); }

        void paint (juce::Graphics& g) override
        {
            const int sel = (int) std::lround (proc.getParam (pLiquid));
            for (int i = 0; i < kNumLiquids; ++i)
            {
                const auto r = cell (i).toFloat();
                const float cx = r.getCentreX(), y0 = r.getY() + 1.0f;
                juce::Path body;
                body.startNewSubPath (cx - 4.0f, y0 + 1.0f);
                body.lineTo (cx - 4.0f, y0 + 12.0f);
                body.lineTo (cx - 12.0f, y0 + 28.0f);
                body.quadraticTo (cx - 13.0f, y0 + 33.0f, cx - 8.0f, y0 + 33.0f);
                body.lineTo (cx + 8.0f, y0 + 33.0f);
                body.quadraticTo (cx + 13.0f, y0 + 33.0f, cx + 12.0f, y0 + 28.0f);
                body.lineTo (cx + 4.0f, y0 + 12.0f);
                body.lineTo (cx + 4.0f, y0 + 1.0f);
                body.closeSubPath();
                const bool on = i == sel;
                g.saveState();
                g.reduceClipRegion (body, {});
                g.setColour (liquidColour (i).withAlpha (on ? 0.95f : (i == hover ? 0.7f : 0.5f)));
                g.fillRect (r.getX(), y0 + 19.0f, r.getWidth(), 20.0f);
                g.restoreState();
                g.setColour (on ? skc::brass : (i == hover ? skc::dim : skc::border));
                g.strokePath (body, juce::PathStrokeType (on ? 1.8f : 1.3f, juce::PathStrokeType::curved));
            }
        }
        void mouseMove (const juce::MouseEvent& e) override { setHover (indexAt (e.getPosition())); }
        void mouseExit (const juce::MouseEvent&) override { setHover (-1); }
        void mouseDown (const juce::MouseEvent& e) override { const int i = indexAt (e.getPosition()); if (i >= 0) proc.setParamFromUi (pLiquid, (float) i); repaint(); }

    private:
        juce::Rectangle<int> cell (int i) const { return { i * (getWidth() / kNumLiquids), 0, getWidth() / kNumLiquids, getHeight() }; }
        int indexAt (juce::Point<int> pt) const { for (int i = 0; i < kNumLiquids; ++i) if (cell (i).contains (pt)) return i; return -1; }
        void setHover (int h) { if (h != hover) { hover = h; setTooltip (h >= 0 ? juce::String (kLiquidNames[h]) : proc.paramHelp (pLiquid)); repaint(); } }
        void parameterChanged (const juce::String&, float) override { triggerAsyncUpdate(); }
        void handleAsyncUpdate() override { repaint(); }
        VesselProcessor& proc;
        int hover = -1;
    };

    // the rest of a card's controls, in a small window of their own
    struct CardItem { int param; juce::String label; };

    class MoreList : public juce::Component
    {
    public:
        MoreList (VesselProcessor& p, const std::vector<CardItem>& items)
        {
            for (const auto& it : items) { rows.push_back (std::make_unique<sk::ui::Row> (p, it.param, it.label)); addAndMakeVisible (*rows.back()); }
            setSize (320, 12 + 28 * (int) rows.size());
        }
        void resized() override { int y = 8; for (auto& r : rows) { r->setBounds (10, y, getWidth() - 20, 22); y += 28; } }
        void paint (juce::Graphics& g) override { g.fillAll (skc::bg); }
    private:
        std::vector<std::unique_ptr<sk::ui::Row>> rows;
    };

    // a card of the row: its name and what it is for, a dial (or a small picture), three sliders, and the rest behind a count
    class VesselCard : public juce::Component
    {
    public:
        VesselCard (VesselProcessor& p, const juce::String& nameText, const juce::String& capText, int dialParam, const juce::String& dialLabel,
                    std::function<void (juce::Graphics&, juce::Rectangle<float>)> artFn,
                    const std::vector<CardItem>& visible, const std::vector<CardItem>& more)
            : name (nameText), caption (capText), art (std::move (artFn))
        {
            if (dialParam >= 0) { knob = std::make_unique<sk::ui::Knob> (p, dialParam, dialLabel); addAndMakeVisible (*knob); }
            for (const auto& it : visible)
            {
                rows.push_back (std::make_unique<sk::ui::Row> (p, it.param, it.label));
                rows.back()->setStacked (true);
                addAndMakeVisible (*rows.back());
            }
            if (! more.empty())
            {
                moreBtn = std::make_unique<sk::ui::TextButton> ("+" + juce::String ((int) more.size()));
                juce::String names;
                for (const auto& it : more) names << (names.isEmpty() ? "" : ", ") << it.label;
                moreBtn->setTooltip ("More: " + names);
                moreBtn->onClick = [this, &p, more]
                {
                    juce::CallOutBox::launchAsynchronously (std::make_unique<MoreList> (p, more), getLocalArea (moreBtn.get(), moreBtn->getLocalBounds()), getParentComponent());
                };
                addAndMakeVisible (*moreBtn);
            }
        }
        void resized() override
        {
            const int w = getWidth();
            if (moreBtn != nullptr) moreBtn->setBounds (w - 12 - 34, 9, 34, 20);
            if (knob != nullptr) knob->setBounds (10, 38, w - 20, 122);
            int y = 166;
            for (auto& r : rows) { r->setBounds (14, y, w - 28, 32); y += 34; }
        }
        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            g.setColour (skc::panel);
            g.fillRoundedRectangle (b, 8.0f);
            g.setColour (skc::border);
            g.drawRoundedRectangle (b.reduced (0.5f), 8.0f, 1.0f);
            g.setColour (skc::text);
            g.setFont (grimoire::on() ? grimoire::display (16.0f) : skc::title (12.0f));
            g.drawText (name, 14, 8, 100, 22, juce::Justification::centredLeft, false);
            g.setColour (skc::dim);
            g.setFont (skc::sans (11.0f));
            g.drawText (caption, 14, 28, getWidth() - 28, 14, juce::Justification::centredLeft, true);
            if (art) art (g, juce::Rectangle<float> (14.0f, 52.0f, (float) getWidth() - 28.0f, 96.0f));
        }
    private:
        juce::String name, caption;
        std::function<void (juce::Graphics&, juce::Rectangle<float>)> art;
        std::unique_ptr<sk::ui::Knob> knob;
        std::vector<std::unique_ptr<sk::ui::Row>> rows;
        std::unique_ptr<sk::ui::TextButton> moreBtn;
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
            g.setColour (skc::text);
            g.setFont (skc::sans (10.0f));
            g.drawText (juce::String (gdb, 1), juce::Rectangle<float> (xa, r.getY() + 8.0f, xb - xa, r.getHeight() - 16.0f), juce::Justification::centred, false);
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
    }

    // card IV, FINISH: heat as a glow, the storm as rain
    void artFinish (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const Dsp::View* v)
    {
        const float heat = juce::jlimit (0.0f, 1.0f, pv (pHeat) * 0.01f), storm = v != nullptr ? v->storm : pv (pStorm) * 0.01f;
        const auto c = r.getCentre();
        juce::ColourGradient grad (skc::brass.withAlpha (0.15f + 0.6f * heat), c.x, r.getBottom(), skc::brass.withAlpha (0.0f), c.x, r.getY(), false);
        g.setGradientFill (grad);
        g.fillRect (r.reduced (10.0f, 4.0f));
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
        if (! card.isValid()) card = sk::card::makeCard (868, 236, juce::Colour (0xff0c0809), juce::Colour (0xffb98a35), 7717u);
        g.drawImageTransformed (card, juce::AffineTransform::scale (0.5f));
    }

    const auto tk = tank(), st = strip();
    const juce::Colour liquid = liquidColour ((int) std::lround (param (pLiquid)));

    // the liquid's name, beside the flasks
    g.setColour (skc::brass);
    g.setFont (grimoire::on() ? grimoire::display (16.0f) : skc::title (12.0f));
    g.drawText (kLiquidNames[juce::jlimit (0, kNumLiquids - 1, (int) std::lround (param (pLiquid)))], juce::Rectangle<float> (314.0f, 12.0f, 112.0f, 24.0f), juce::Justification::centredLeft, false);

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

    // how to play it
    g.setColour (skc::dim.withAlpha (0.8f));
    g.setFont (skc::sans (9.5f));
    g.drawText ("DRAG TO POUR   SHIFT SCOOPS   ALT STIRS   DOUBLE-CLICK LEVELS", juce::Rectangle<float> (st.getX(), st.getBottom() + 14.0f, st.getWidth(), 12.0f), juce::Justification::centredLeft, false);

    // the three zones' gain, above the tank
    if (haveView)
    {
        const float c1 = juce::jlimit (60.0f, 1000.0f, param (pCross1)), c2 = juce::jlimit (1000.0f, 10000.0f, juce::jmax (param (pCross2), c1 * 1.5f));
        const float edges[4] = { 20.0f, c1, c2, 20000.0f };
        for (int z = 0; z < 3; ++z)
        {
            const float xa = st.getX() + std::log (edges[z] / 20.0f) / std::log (1000.0f) * st.getWidth();
            const float xb = st.getX() + std::log (edges[z + 1] / 20.0f) / std::log (1000.0f) * st.getWidth();
            g.setColour (std::abs (view.zoneGain[z]) > 0.5f ? skc::text : skc::dim.withAlpha (0.6f));
            g.drawText (juce::String (view.zoneGain[z], 1), juce::Rectangle<float> (xa, tk.getY() - 15.0f, xb - xa, 12.0f), juce::Justification::centred, false);
        }
        // the two crossovers, as dotted lines down through the vessel and its strip
        g.setColour (skc::brass.withAlpha (0.45f));
        for (const float hz : { c1, c2 })
        {
            const float x = st.getX() + std::log (hz / 20.0f) / std::log (1000.0f) * st.getWidth();
            for (float y = tk.getY(); y < st.getBottom(); y += 6.0f) g.fillRect (x - 0.5f, y, 1.0f, 3.0f);
        }
    }
}

//==============================================================================
VesselEditor::VesselEditor (VesselProcessor& p)
    : Editor (p, { "Ves", "sel", "EQ, compressor and transient shaper in one liquid",
                   "VESSEL", "TONE AND DYNAMICS", { "VESSEL" }, sk::ui::Emblem::gem, 3, "BOOK IV", 4, 4 }),
      typed (p), map (p)
{
    skc::dimAtDefault = true;   // (also here: the screenshot program builds the editor without createEditor)
    setPlateArea ({ 16, 64, 868, 236 });   // a taller plate: the bar of liquids and tools on top, the vessel under it
    setMap (map);

    // ---- the plate (868 x 244): a bar across the top (the flasks, Heat style, the tools), the vessel and its strip under it
    plate (std::make_unique<Caption> ("LIQUID"), { 14, 14, 60, 18 });
    plate (std::make_unique<FlaskPicker> (typed), { 72, 4, 238, 38 });
    plate (std::make_unique<Caption> ("HEAT"), { 436, 14, 44, 18 });
    plate (std::make_unique<sk::ui::ChoiceGrid> (proc, pHeatStyle, 3), { 478, 10, 126, 26 });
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
        hearButton = plate (std::move (b), { 616, 8, 124, 28 });
    }
    {
        auto b = std::make_unique<sk::ui::TextButton> ("LEVEL IT");
        b->setTooltip ("Level the liquid back to flat (or double-click the vessel).");
        b->onClick = [this] { typed.postEvent (evFlatten); };
        plate (std::move (b), { 746, 8, 92, 28 });
    }
    {
        auto gear = std::make_unique<GearButton>();
        gear->setTooltip ("More: Range, Bands, Lift Cool Bands, the walls (extra wall, height, leak), the ceiling and lock randomness.");
        gear->onClick = [this] { openExtras(); };
        gearButton = plate (std::move (gear), { 842, 10, 24, 24 });
    }

    // ---- the row of four cards under the plate: each a dial (or a picture) and three sliders, the rest behind a count
    const PV pv = [this] (int i) { return typed.getParam (i); };
    auto zones = [this, pv] (juce::Graphics& g, juce::Rectangle<float> box)
    {
        const Dsp::View* v = map.hasView() ? &map.currentView() : nullptr;
        artZones (g, box, pv, v);
    };
    using VC = VesselCard;
    cardRow.push_back (std::make_unique<VC> (typed, "TONE", "tame or lift", pAmount, "Tame / Emphasize", nullptr,
        std::vector<CardItem> { { pFocus, "Focus" }, { pSpeed, "Speed" }, { pThreshold, "Threshold" } },
        std::vector<CardItem> { { pTake, "Remove / Add" } }));
    cardRow.push_back (std::make_unique<VC> (typed, "PRESS", "squash the loud", pSquash, "Squash", nullptr,
        std::vector<CardItem> { { pDynThresh, "Threshold" }, { pLoudness, "Loudness" }, { pSplash, "Splash" } },
        std::vector<CardItem> { { pPool, "Pool" }, { pHush, "Hush" } }));
    cardRow.push_back (std::make_unique<VC> (typed, "SHAPE", "three zones", -1, juce::String(), zones,
        std::vector<CardItem> { { pCross1, "Zone 1 | 2" }, { pCross2, "Zone 2 | 3" }, { pLow, "Low push" } },
        std::vector<CardItem> { { pMid, "Mid push" }, { pHigh, "High push" }, { pWall3, "Extra wall" } }));
    cardRow.push_back (std::make_unique<VC> (typed, "FIRE", "heat and the output", pHeat, "Heat", nullptr,
        std::vector<CardItem> { { pSizzle, "Sizzle" }, { pMix, "Mix" }, { pOutput, "Output" } },
        std::vector<CardItem> { { pStorm, "Storm" } }));
    for (size_t i = 0; i < cardRow.size(); ++i)
    {
        cardRow[i]->setBounds (16 + (int) i * 220, 310, 208, 274);
        addAndMakeVisible (*cardRow[i]);
        cardRow[i]->toBehind (&map);   // (behind the map in the paint order: the map's graphics state is not closed, see SkUI.h MapBase::beginClip)
    }

    finish();
}

void VesselEditor::openExtras()
{
    if (gearButton == nullptr) return;
    juce::CallOutBox::launchAsynchronously (std::make_unique<ExtrasPanel> (typed), getLocalArea (gearButton, gearButton->getLocalBounds()), this);
}

void VesselEditor::tick()
{
    if (cardRow.size() > 2) cardRow[2]->repaint();   // the zones' gains move with the sound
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
