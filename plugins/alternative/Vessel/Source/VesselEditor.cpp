#include "VesselEditor.h"
#include <algorithm>
#include <cmath>

using namespace vsl;
using sk::rite::kPi;

namespace
{
    // a cult chalice in black and gold
    void vesselPalette()
    {
        auto& P = sk::rite::pal();
        P.bg = grimoire::col::bg;   // the shared ground (docs/design-system); the rest of this palette stays unique
        P.panel = juce::Colour (0xff1a1012);
        P.line = juce::Colour (0xff3f2b2b);
        P.ink = juce::Colour (0xfff3e6dd);
        P.dim = juce::Colour (0xffb59a8f);
        P.accent = juce::Colour (0xffd9a441);
        P.accent2 = juce::Colour (0xfff2d58a);
        P.glow = juce::Colour (0xffe0b04f);
    }

    // the little mark beside the title: a cup on a stem
    void drawMark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
    {
        g.setColour (c);
        juce::Path cup;
        cup.startNewSubPath (r.getX() + 1.0f, r.getY() + 2.0f);
        cup.lineTo (r.getRight() - 1.0f, r.getY() + 2.0f);
        cup.quadraticTo (r.getRight() - 2.0f, r.getCentreY() + 1.0f, r.getCentreX(), r.getCentreY() + 2.0f);
        cup.quadraticTo (r.getX() + 2.0f, r.getCentreY() + 1.0f, r.getX() + 1.0f, r.getY() + 2.0f);
        cup.closeSubPath();
        g.fillPath (cup);
        g.drawLine (r.getCentreX(), r.getCentreY() + 2.0f, r.getCentreX(), r.getBottom() - 2.0f, 1.5f);
        g.drawLine (r.getCentreX() - 4.0f, r.getBottom() - 1.5f, r.getCentreX() + 4.0f, r.getBottom() - 1.5f, 1.5f);
    }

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

    const char* const kAbout =
        "Vessel is an EQ, a compressor and a transient shaper that share one vessel of liquid. Use all three, or turn the others to zero and use just one.\n\n"
        "The vessel is the spectrum: low frequencies on the left, high on the right. The height of the liquid is the gain at that frequency. "
        "Under it the bars show how far each band sits above or below what it is compared with, and the gold line is the EQ the liquid applies.\n\n"
        "TONE (Tame / Emphasize) lets the sound decide where the liquid goes: it drains the bands that are too loud, or fills them. Focus chooses what too loud means: "
        "low, against the whole sound (it evens out the tone); high, against its neighbours (only narrow spikes and ringing move). Speed is the tide.\n\n"
        "The sound is also split into three zones. LOUDNESS pushes each zone into SQUASH (compression), SPLASH and POOL (a transient shaper: the front of each hit and its tail) and HUSH "
        "(quiet debris drains away). HEAT adds grit without adding volume; SIZZLE adds air to the highs. The ceiling holds the top.\n\n"
        "LIQUID is what fills the vessel and decides how everything moves and breathes: Font (quick, clean), Chrism (smooth), Mead (thick glue), Quicksilver (hard and instant), "
        "Elixir (light and quick), Ichor (narrow spikes) and Pitch (barely moves).\n\n"
        "REMOVE / ADD is one control for the direction: left takes things away (tames what is too loud, drains debris, a little squash), right adds them (emphasizes, lifts the quiet bands, loudness and air). The middle does nothing.\n\n"
        "STORM pushes everything at once, and the sound's changes whip up waves on the surface.\n\n"
        "Play it by hand: drag in the water to pour, hold Shift to scoop, hold Alt (or right-drag) to stir, double-click to level it. "
        "Walls split the vessel into buckets that keep their own level; set them in the settings.";
}

juce::AudioProcessorEditor* VesselTraits::createEditor (sk::SkProcessorBase& p)
{
    vesselPalette();
    return sk::rite::makeEditor<VesselEditor> (static_cast<VesselProcessor&> (p));
}

//==============================================================================
VesselStage::VesselStage (VesselProcessor& p) : Stage (p), typed (p) {}

juce::Rectangle<float> VesselStage::tank() const
{
    const auto c = centre();
    return { c.x - 105.0f, c.y - 66.0f, 210.0f, 92.0f };
}

juce::Rectangle<float> VesselStage::strip() const
{
    const auto c = centre();
    return { c.x - 105.0f, c.y + 32.0f, 210.0f, 40.0f };
}

float VesselStage::xToUnit (float x) const
{
    const auto t = tank();
    return juce::jlimit (0.0f, 1.0f, (x - t.getX()) / t.getWidth());
}

void VesselStage::stageDown (juce::Point<float> p, const juce::MouseEvent& e)
{
    if (! tank().expanded (10.0f).contains (p)) return;
    dragging = true;
    tool = e.mods.isShiftDown() ? 1 : (e.mods.isAltDown() || e.mods.isRightButtonDown() ? 2 : 0);
    pos = lastPos = p;
    dragX = 0.0f;
}

void VesselStage::stageDrag (juce::Point<float> p, const juce::MouseEvent&)
{
    if (! dragging) return;
    dragX += p.x - lastPos.x;
    lastPos = p;
    pos = p;
}

void VesselStage::update (float)
{
    if (typed.copyView (view)) haveView = true;
    levelSm += (view.level - levelSm) * 0.3f;
    if (dragging)
    {
        // water to the cells: the tank is 210 px for 96 cells
        const float cells = dragX * (float) Dsp::kN / tank().getWidth();
        typed.postEvent (tool == 0 ? evPour : (tool == 1 ? evScoop : evStir), xToUnit (pos.x), cells, 2.0f);
        dragX = 0.0f;
    }
}

void VesselStage::draw (juce::Graphics& g)
{
    using namespace sk::rite;
    const auto& P = pal();
    const auto c = centre();
    const auto tk = tank();
    const auto st = strip();
    const float t = (float) time;
    const juce::Colour liquid = liquidColour ((int) std::lround (param (pLiquid)));

    // the vessel's body
    g.setColour (P.panel.withAlpha (0.92f));
    g.fillRoundedRectangle (tk.expanded (3.0f), 6.0f);
    glow (g, { c.x, tk.getCentreY() }, 120.0f, P.glow, 0.05f + 0.16f * levelSm);

    // the liquid
    juce::Path water;
    water.startNewSubPath (tk.getX(), tk.getBottom());
    for (int i = 0; i < Dsp::kN; ++i)
    {
        // (plus a live shimmer that follows the level, so the surface is never still while sound plays)
        const float h = (haveView ? view.h[i] : 0.5f) + 0.012f * levelSm * std::sin (t * 7.0f + (float) i * 0.45f);
        water.lineTo (tk.getX() + ((float) i + 0.5f) / (float) Dsp::kN * tk.getWidth(), tk.getBottom() - juce::jlimit (0.0f, 1.0f, h) * tk.getHeight());
    }
    water.lineTo (tk.getRight(), tk.getBottom());
    water.closeSubPath();
    g.setGradientFill (juce::ColourGradient::vertical (liquid.withAlpha (0.78f), tk.getY(), liquid.darker (0.8f).withAlpha (0.9f), tk.getBottom()));
    g.fillPath (water);
    juce::Path surface;
    for (int i = 0; i < Dsp::kN; ++i)
    {
        const float h = (haveView ? view.h[i] : 0.5f) + 0.012f * levelSm * std::sin (t * 7.0f + (float) i * 0.45f);
        const float x = tk.getX() + ((float) i + 0.5f) / (float) Dsp::kN * tk.getWidth();
        const float y = tk.getBottom() - juce::jlimit (0.0f, 1.0f, h) * tk.getHeight();
        if (i == 0) surface.startNewSubPath (x, y); else surface.lineTo (x, y);
    }
    g.setColour (liquid.brighter (0.6f));
    g.strokePath (surface, juce::PathStrokeType (1.6f));

    // storm: rain slanting onto the surface
    if (haveView && view.storm > 0.02f)
    {
        g.setColour (P.accent2.withAlpha (0.35f));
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
            g.setColour (P.ink.withAlpha (0.85f));
            g.fillRect (x - 1.5f, rimY, 3.0f, tk.getBottom() - rimY - gap);
            g.setColour (P.ink.withAlpha (0.3f));
            g.fillRect (x - 1.5f, tk.getBottom() - gap, 3.0f, gap);
        }
    }

    g.setColour (P.line);
    g.drawRoundedRectangle (tk.expanded (3.0f), 6.0f, 1.2f);

    // the strip: how far each band is above / below, and the EQ applied
    g.setColour (P.panel.withAlpha (0.6f));
    g.fillRoundedRectangle (st, 3.0f);
    const float mid = st.getCentreY(), amp = st.getHeight() * 0.5f - 3.0f;
    g.setColour (P.line);
    g.drawLine (st.getX(), mid, st.getRight(), mid, 0.8f);
    if (haveView)
    {
        for (int b = 0; b < view.bands; ++b)
        {
            const float v = juce::jlimit (-1.0f, 1.0f, view.rel[b] / 12.0f);
            const float bw = st.getWidth() / (float) view.bands;
            g.setColour (P.dim.withAlpha (v >= 0.0f ? 0.4f : 0.2f));
            g.fillRect (st.getX() + (float) b * bw, v >= 0.0f ? mid - v * amp : mid, bw - 1.0f, std::abs (v) * amp);
        }
        juce::Path eq;
        for (int i = 0; i < Dsp::kN; ++i)
        {
            const float x = st.getX() + ((float) i + 0.5f) / (float) Dsp::kN * st.getWidth();
            const float y = mid - juce::jlimit (-1.0f, 1.0f, view.curveDb[i] / 24.0f) * amp;
            if (i == 0) eq.startNewSubPath (x, y); else eq.lineTo (x, y);
        }
        g.setColour (P.accent);
        g.strokePath (eq, juce::PathStrokeType (1.8f));
    }

    // frequency marks
    g.setFont (mono (8.0f));
    static const struct { float hz; const char* label; } marks[3] = { { 100.0f, "100" }, { 1000.0f, "1k" }, { 10000.0f, "10k" } };
    for (const auto& m : marks)
    {
        const float x = st.getX() + std::log (m.hz / 20.0f) / std::log (1000.0f) * st.getWidth();
        g.setColour (P.line.withAlpha (0.8f));
        g.drawLine (x, st.getY(), x, st.getBottom(), 0.7f);
        g.setColour (P.dim);
        g.drawText (m.label, juce::Rectangle<float> (x - 14.0f, st.getBottom() + 1.0f, 28.0f, 10.0f), juce::Justification::centred, false);
    }

    // the three zones' gain
    if (haveView)
    {
        const float c1 = juce::jlimit (60.0f, 1000.0f, param (pCross1)), c2 = juce::jlimit (1000.0f, 10000.0f, juce::jmax (param (pCross2), c1 * 1.5f));
        const float edges[4] = { 20.0f, c1, c2, 20000.0f };
        for (int z = 0; z < 3; ++z)
        {
            const float xa = st.getX() + std::log (edges[z] / 20.0f) / std::log (1000.0f) * st.getWidth();
            const float xb = st.getX() + std::log (edges[z + 1] / 20.0f) / std::log (1000.0f) * st.getWidth();
            g.setColour (std::abs (view.zoneGain[z]) > 0.5f ? P.accent2 : P.dim.withAlpha (0.6f));
            g.drawText (juce::String (view.zoneGain[z], 1), juce::Rectangle<float> (xa, tk.getY() - 14.0f, xb - xa, 11.0f), juce::Justification::centred, false);
        }
    }
}

//==============================================================================
VesselEditor::VesselEditor (VesselProcessor& p)
    : Editor (p, { "Vessel", kAbout, drawMark }), typed (p), stage (p)
{
    setStage (stage);

    static const struct { int param; const char* label; } d[11] = {
        { pAmount, "Tone" }, { pFocus, "Focus" }, { pLiquid, "Liquid" }, { pLoudness, "Loudness" }, { pSquash, "Squash" },
        { pSplash, "Splash" }, { pPool, "Pool" }, { pHush, "Hush" }, { pHeat, "Heat" }, { pStorm, "Storm" },
        { pTake, "Remove / Add" } };   // 1.5: the master: left removes, right adds
    for (int i = 0; i < 11; ++i) dials[(size_t) i] = node (d[i].param, d[i].label, (360.0f / 11.0f) * (float) i);

    hearButton = button ("HEAR CHANGE", [this]
    {
        if (auto* prm = typed.state->getParameter (typed.info (pListen).id))
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (typed.getParam (pListen) > 0.5f ? 0.0f : 1.0f);
            prm->endChangeGesture();
        }
    });
    hearButton->setTooltip ("Play only what Vessel adds or removes (processed minus original).");
    button ("LEVEL IT", [this] { typed.postEvent (evFlatten); })->setTooltip ("Level the liquid back to flat.");

    // first page of the settings
    setting (pMix, "Mix");
    setting (pOutput, "Output");
    setting (pCeiling, "Ceiling");
    setting (pSpeed, "Speed");
    setting (pRange, "Range");
    setting (pThreshold, "Tone threshold");
    setting (pBands, "Bands");
    setting (pLift, "Lift cool bands");
    setting (pDynThresh, "Squash threshold");
    setting (pLow, "Zone 1 push");
    setting (pMid, "Zone 2 push");
    setting (pHigh, "Zone 3 push");
    // second page
    settingsPage();
    setting (pHeatStyle, "Heat style");
    setting (pSizzle, "Sizzle");
    setting (pCross1, "Zone 1 | 2");
    setting (pCross2, "Zone 2 | 3");
    setting (pWall3, "Extra wall");
    setting (pWalls, "Walls in the vessel");
    setting (pWallHeight, "Wall height");
    setting (pWallLeak, "Wall leak");
    outputSettings();
}

void VesselEditor::tick()
{
    if (hearButton != nullptr)
        hearButton->setButtonText (typed.getParam (pListen) > 0.5f ? "HEARING CHANGE" : "HEAR CHANGE");
    if (stage.haveView)
    {
        const auto& v = stage.view;
        const float red = juce::jlimit (0.0f, 1.0f, -(v.zoneGain[0] + v.zoneGain[1] + v.zoneGain[2]) / 36.0f);
        dials[4]->lit = red;                                   // Squash glows as the zones press down
        dials[9]->lit = v.storm;                               // Storm
        dials[3]->lit = juce::jlimit (0.0f, 1.0f, v.dynMix);   // Loudness
        for (int i : { 3, 4, 9 }) dials[(size_t) i]->repaint();
    }
}

void VesselEditor::status (juce::String& s)
{
    if (! stage.haveView) { s = "Put it on a track and play something"; return; }
    const auto& v = stage.view;
    if (v.hotDb > 1.0f)
    {
        const float f = v.hotHz;
        s = "Hottest " + (f >= 1000.0f ? juce::String (f / 1000.0f, 1) + " kHz" : juce::String (juce::roundToInt (f)) + " Hz")
            + " +" + juce::String (juce::roundToInt (v.hotDb)) + " dB";
    }
    else s = "Drag in the liquid to pour. Shift scoops, Alt stirs, double-click levels";
}
