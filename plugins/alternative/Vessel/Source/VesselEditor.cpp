#include "VesselEditor.h"
#include "SkCard.h"
#include <algorithm>
#include <cmath>

using namespace vsl;

// Vessel 2.0: the wide Hand (frame 3) on a card: a plate (Liquid list, the vessel, Heat style and buttons) over four cards,
// TONE, ZONES, DYNAMICS and FINISH, so nothing needs the settings window for everyday work. Syntax-checked only (no JUCE here); not seen in a build yet.

namespace
{
    // black and gold, as the chalice has always been
    void vesselPalette()
    {
        skc::skin = 2;   // the flask skin (SkSkin.h), in this plugin's own colours
        skc::grimoireAccent() = { juce::Colour (0xffd9a441), juce::Colour (0xfff2d58a), juce::Colour (0xffb59a8f), juce::Colour (0xff1a1012) };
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

    // ---- Vessel 2.1: the stages. The plate lists the four stages in the order the sound passes through them; the big card
    // under it shows the controls of the one picked. A dot lights when that stage is doing something.
    constexpr int kStages = 4;
    const char* const kStageName[kStages] = { "TONE", "ZONES", "DYNAMICS", "FINISH" };
    const char* const kStageLine[kStages] = { "tame or lift", "three parts", "squash and splash", "heat, air, storm" };

    bool stageWorking (sk::SkProcessorBase& p, int s)
    {
        auto on = [&] (int param) { return std::abs (p.getParam (param)) > 1.0e-3f; };   // every one of these is neutral at 0
        switch (s)
        {
            case 0: return on (pAmount) || on (pTake);
            case 1: return on (pLow) || on (pMid) || on (pHigh) || on (pWall3);
            case 2: return on (pSquash) || on (pLoudness) || on (pSplash) || on (pPool) || on (pHush);
            default: return on (pHeat) || on (pSizzle) || on (pStorm);
        }
    }

    class StageChain : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        StageChain (sk::SkProcessorBase& p, std::function<void (int)> pick) : proc (p), onPick (std::move (pick))
        {
            setTooltip ("The four stages, in the order the sound passes through them. Click one to see its controls below. The dot lights when a stage is doing something.");
        }
        void setSelected (int s) { sel = s; repaint(); }
        void paint (juce::Graphics& g) override
        {
            const float h = (float) getHeight() / (float) kStages;
            for (int i = 0; i < kStages; ++i)
            {
                const auto r = juce::Rectangle<float> (0.0f, (float) i * h, (float) getWidth(), h).reduced (0.0f, 2.0f);
                const bool selected = i == sel, hot = i == hover;
                g.setColour (selected ? skc::brass.withAlpha (0.2f) : skc::panel.darker (0.2f));
                g.fillRoundedRectangle (r, 3.0f);
                g.setColour (selected ? skc::brass : (hot ? skc::dim : skc::border));
                g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, selected ? 1.6f : 1.0f);
                const bool working = stageWorking (proc, i);
                g.setColour (working ? skc::brass : skc::border);
                g.fillEllipse (r.getX() + 9.0f, r.getCentreY() - 3.0f, 6.0f, 6.0f);
                g.setColour (selected || hot ? skc::text : skc::dim);
                g.setFont (captionFont());
                g.drawText (juce::String (i + 1) + "  " + kStageName[i], r.withTrimmedLeft (22.0f).withTrimmedBottom (r.getHeight() * 0.42f), juce::Justification::centredLeft, false);
                g.setColour (skc::dim);
                g.setFont (skc::sans (8.5f));
                g.drawText (kStageLine[i], r.withTrimmedLeft (22.0f).withTrimmedTop (r.getHeight() * 0.5f), juce::Justification::centredLeft, false);
            }
        }
        void mouseMove (const juce::MouseEvent& e) override { setHover (indexAt (e.y)); }
        void mouseExit (const juce::MouseEvent&) override { setHover (-1); }
        void mouseDown (const juce::MouseEvent& e) override { const int i = indexAt (e.y); if (i >= 0 && onPick) onPick (i); }
    private:
        int indexAt (int y) const { return juce::jlimit (0, kStages - 1, y * kStages / juce::jmax (1, getHeight())); }
        void setHover (int i) { if (i != hover) { hover = i; repaint(); } }
        sk::SkProcessorBase& proc;
        std::function<void (int)> onPick;
        int sel = 0, hover = -1;
    };

    // a column of controls, stacked down the card
    class Col : public juce::Component
    {
    public:
        explicit Col (sk::SkProcessorBase& p) : proc (p) {}
        void slider (int param, const juce::String& label = {})
        {
            auto r = std::make_unique<sk::ui::Row> (proc, param, label);
            r->setStacked (true);
            add (std::move (r), 30, 33);
        }
        void choices (int param, int rows)
        {
            auto c = std::make_unique<sk::ui::ChoiceGrid> (proc, param, 1);
            c->setListStyle (true);
            add (std::move (c), 25 * rows, 25 * rows + 6);
        }
        void resized() override
        {
            int y = 0;
            for (auto& e : es) { e.c->setBounds (0, y, getWidth(), e.h); y += e.adv; }
        }
    private:
        struct E { std::unique_ptr<juce::Component> c; int h, adv; };
        void add (std::unique_ptr<juce::Component> c, int h, int adv) { addAndMakeVisible (*c); es.push_back ({ std::move (c), h, adv }); }
        sk::SkProcessorBase& proc;
        std::vector<E> es;
    };

    // the big card: one pane per stage, two columns, a one-line tip under them
    class StageCard : public juce::Component
    {
    public:
        explicit StageCard (sk::SkProcessorBase& p)
        {
            static const char* const tips[kStages] = {
                "Tame calms what sticks out, Emphasize lifts what hides. Focus is how narrow, Speed how fast, Threshold when it acts.",
                "The spectrum in three parts, each pushed up or down. The two crossovers say where one part ends.",
                "Threshold is where Squash starts. Splash and Pool shape the hits, Hush drains debris.",
                "Sizzle adds air, Storm adds movement. The Heat style is the flavour of the Heat dial." };
            for (int s = 0; s < kStages; ++s)
            {
                auto pane = std::make_unique<Pane> (p, tips[s]);
                auto &L = pane->left, &R = pane->right;
                switch (s)
                {
                    case 0: L.slider (pFocus); L.slider (pSpeed); L.slider (pThreshold); break;
                    case 1: L.slider (pCross1, "Zone 1 | 2"); L.slider (pLow, "Low push"); L.slider (pWall3, "Extra wall");
                            R.slider (pCross2, "Zone 2 | 3"); R.slider (pMid, "Mid push"); R.slider (pHigh, "High push"); break;
                    case 2: L.slider (pDynThresh, "Threshold"); L.slider (pSplash); L.slider (pPool); R.slider (pHush); break;
                    default: L.slider (pSizzle); L.slider (pStorm); R.choices (pHeatStyle, 3); break;
                }
                addChildComponent (*pane);
                panes.push_back (std::move (pane));
            }
            show (0);
        }
        void show (int s) { for (size_t i = 0; i < panes.size(); ++i) panes[i]->setVisible ((int) i == s); }
        void resized() override { for (auto& p : panes) p->setBounds (getLocalBounds()); }
    private:
        struct Pane : public juce::Component
        {
            Pane (sk::SkProcessorBase& p, const juce::String& tip) : left (p), right (p), note (tip) { addAndMakeVisible (left); addAndMakeVisible (right); addAndMakeVisible (note); }
            void resized() override
            {
                const int cw = (getWidth() - 13) / 2, nh = note.heightFor (getWidth());
                left.setBounds (0, 0, cw, 99);
                right.setBounds (cw + 13, 0, cw, 99);
                note.setBounds (0, 108, getWidth(), nh);
            }
            Col left, right;
            sk::ui::Note note;
        };
        std::vector<std::unique_ptr<Pane>> panes;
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
        if (! card.isValid()) card = sk::card::makeCard (860, 212, juce::Colour (0xff0c0809), juce::Colour (0xffb98a35), 7717u);
        g.drawImageTransformed (card, juce::AffineTransform::scale (0.5f));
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
    }
}

//==============================================================================
VesselEditor::VesselEditor (VesselProcessor& p)
    : Editor (p, { "Ves", "sel", "EQ, compressor and transient shaper in one liquid",
                   "VESSEL", "TONE AND DYNAMICS", { "VESSEL" }, sk::ui::Emblem::gem, 3, "BOOK IV", 4, 5 }),
      typed (p), map (p)
{
    setMap (map);
    setTightRows();   // six rows (or a dial and three) fit a card only at 30 px apart

    // ---- the plate (860 x 212): Liquid on the left, the vessel in the middle, Heat style and the buttons on the right
    auto list = [this] (int param, juce::Rectangle<int> r)
    {
        auto cg = std::make_unique<sk::ui::ChoiceGrid> (proc, param, 1);
        cg->setListStyle (true);
        plate (std::move (cg), r);
    };
    const int rowH = 24;
    plate (std::make_unique<Caption> ("LIQUID"), { 16, 8, 130, 18 }); list (pLiquid, { 12, 28, 150, rowH * 7 });
    chain = plate (std::make_unique<StageChain> (proc, [this] (int i) { selectStage (i); }), { 704, 8, 150, 100 });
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
        hearButton = plate (std::move (b), { 704, 116, 140, 28 });
    }
    {
        auto b = std::make_unique<sk::ui::TextButton> ("LEVEL IT");
        b->setTooltip ("Level the liquid back to flat (or double-click the vessel).");
        b->onClick = [this] { typed.postEvent (evFlatten); };
        plate (std::move (b), { 704, 148, 108, 28 });
    }
    {
        auto gear = std::make_unique<GearButton>();
        gear->setTooltip ("More: Range, Bands, Lift Cool Bands, the walls (extra wall, height, leak), the ceiling and lock randomness.");
        gear->onClick = [this] { openExtras(); };
        gearButton = plate (std::move (gear), { 820, 150, 24, 24 });
    }

    // ---- the cards (five units): three always in view (what most people reach for), then a big card for the stage picked on the plate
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

    wideCard (0, "THE BLEND", "tame or lift", art (0));
    dial (0, pAmount, "Tame/Emphasize", 46);
    row (0, pTake, "Remove / Add");

    wideCard (0, "THE PRESS", "squash the loud", art (2));
    dial (0, pSquash, "Squash", 46);
    row (0, pLoudness, "Loudness");

    wideCard (0, "THE FIRE", "heat and the output", art (3));
    dial (0, pHeat, "Heat", 46);
    row (0, pMix, "Mix");
    row (0, pOutput, "Output");

    // the big card takes two units: the stage picked on the plate (its picture follows the pick)
    wideCard (0, "THE STAGE", "pick one on the plate", [this, pv] (juce::Graphics& g, juce::Rectangle<float> box)
    {
        const Dsp::View* v = map.hasView() ? &map.currentView() : nullptr;
        if (stage == 0) artTone (g, box, pv, v); else if (stage == 1) artZones (g, box, pv, v);
        else if (stage == 2) artDynamics (g, box, pv, v); else artFinish (g, box, pv, v);
    }, 2);
    stageCard = custom (0, std::make_unique<StageCard> (proc), 184);

    finish();
    selectStage (0);
}

void VesselEditor::selectStage (int s)
{
    stage = juce::jlimit (0, kStages - 1, s);
    if (auto* sc = dynamic_cast<StageCard*> (stageCard)) sc->show (stage);
    if (auto* ch = dynamic_cast<StageChain*> (chain)) ch->setSelected (stage);
    repaint (20, kPosterY + 26, 860, 46);
}

void VesselEditor::openExtras()
{
    if (gearButton == nullptr) return;
    juce::CallOutBox::launchAsynchronously (std::make_unique<ExtrasPanel> (typed), getLocalArea (gearButton, gearButton->getLocalBounds()), this);
}

void VesselEditor::tick()
{
    if (chain != nullptr) chain->repaint();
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
