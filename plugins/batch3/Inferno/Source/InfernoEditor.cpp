#include "InfernoEditor.h"

using namespace inf;

namespace
{
    void infernoPalette()
    {
        // Classic: soot, ember, old bone
        skc::classic() = { juce::Colour (0xff120a09), juce::Colour (0xff1c100d), juce::Colour (0xff180d0b), juce::Colour (0xff3a211b),
                           juce::Colour (0xff52301f), juce::Colour (0xffecdcc8), juce::Colour (0xff9c8270), juce::Colour (0xffe0703a),
                           juce::Colour (0xff8fa0b0), juce::Colour (0xffc4452f), juce::Colour (0xff4a2a1e), juce::Colour (0xfffff0d0),
                           juce::Colour (0xffff8a3c), juce::Colour (0xff1c100d), juce::Colour (0xff4a2418) };
        // Grimoire: this plugin's own colour
        skc::grimoireAccent() = { juce::Colour (0xffd6542c), juce::Colour (0xffff8a4a), juce::Colour (0xffe0c080), juce::Colour (0xff3a0f08) };
    }

    // The Classic style is Italian, Grimoire English. The kit calls this each time it paints text.
    juce::String translateText (const juce::String& s)
    {
        if (grimoire::on()) return s;
        if (const char* it = italian (s.toRawUTF8())) return juce::String::fromUTF8 (it);
        return s;
    }

    juce::Colour circleColour (int i)
    {
        static const juce::Colour c[kCircles] = {
            juce::Colour (0xff8aa0b8), juce::Colour (0xffe07aa0), juce::Colour (0xffb0a050), juce::Colour (0xffe0b040), juce::Colour (0xffe03c2c),
            juce::Colour (0xffff8030), juce::Colour (0xffa01830), juce::Colour (0xff9a6cf0), juce::Colour (0xff8fd8ff) };
        return c[juce::jlimit (0, kCircles - 1, i)];
    }

    const char* const kRoman[kCircles] = { "I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX" };

    constexpr float kRing = 0.1f;      // each circle takes a tenth of the rim's radius
    constexpr float kAspect = 0.6f;    // seen at an angle
    constexpr float kShift = 9.0f;     // each circle lies this many pixels lower
}

juce::AudioProcessorEditor* InfernoTraits::createEditor (sk::SkProcessorBase& p)
{
    infernoPalette();
    skc::translate = &translateText;
    return sk::ui::makeEditor<InfernoEditor> (static_cast<InfernoProcessor&> (p));
}

//==============================================================================
InfernoMap::InfernoMap (InfernoProcessor& p) : MapBase (p), typed (p) {}

void InfernoMap::tick()
{
    haveView = typed.copyView (view) || haveView;
    const auto at = centreOf (view.depth);
    const float r = radiusOf (view.depth);
    const float a = (float) time * 1.1f;
    for (int k = (int) trail.size() - 1; k > 0; --k) trail[(size_t) k] = trail[(size_t) (k - 1)];
    trail[0] = { at.x + std::cos (a) * r, at.y + std::sin (a) * r * kAspect };
    trailN = juce::jmin ((int) trail.size(), trailN + 1);
}

// the pit is centred in the map; depth d is a ring of radius R (1 - 0.1 d), lying 9 d pixels lower
juce::Point<float> InfernoMap::centreOf (float d) const
{
    const auto c = getLocalBounds().toFloat().getCentre();
    return { c.x, c.y - 4.0f * kShift + d * kShift };
}

float InfernoMap::radiusOf (float d) const
{
    const float rim = juce::jmin ((float) getWidth() * 0.5f - 18.0f, ((float) getHeight() * 0.5f - 22.0f) / kAspect);
    return rim * (1.0f - kRing * d);
}

juce::Path InfernoMap::ringPath (int i) const
{
    juce::Path p;
    const auto c = centreOf ((float) i);
    const float r = radiusOf ((float) i);
    p.addEllipse (c.x - r, c.y - r * kAspect, r * 2.0f, r * 2.0f * kAspect);
    return p;
}

float InfernoMap::depthAt (juce::Point<float> p) const
{
    const auto c = centreOf (4.5f);
    const float rim = radiusOf (0.0f);
    const float u = std::hypot ((p.x - c.x) / rim, (p.y - c.y) / (rim * kAspect));
    return juce::jlimit (0.0f, 9.0f, (1.0f - u) / kRing);
}

int InfernoMap::circleAt (juce::Point<float> p) const
{
    return juce::jlimit (0, kCircles - 1, (int) std::floor (depthAt (p)));
}

void InfernoMap::paint (juce::Graphics& g)
{
    beginClip (g);
    grid (g, 30.0f, 0.025f);
    const bool grim = grimoire::on();
    const auto b = getLocalBounds().toFloat();
    const float depth = haveView ? view.depth : (float) param (pDepth);
    const bool abyss = std::lround (param (pMode)) == 1;

    // the bands, outermost first: each glows with how much of its circle is blended in and how loud it is
    for (int i = 0; i < kCircles; ++i)
    {
        const auto col = circleColour (i);
        const bool on = param (pOn (i)) > 0.5f;
        const float w = haveView ? view.w[(size_t) i] : (on ? juce::jlimit (0.0f, 1.0f, depth - (float) i) : 0.0f);
        const float act = haveView ? view.act[(size_t) i] : 0.0f;

        juce::Path band = ringPath (i);
        if (i + 1 < kCircles) band.addPath (ringPath (i + 1));
        band.setUsingNonZeroWinding (false);
        g.setColour (col.withAlpha (on ? 0.05f + 0.34f * w + 0.28f * act * (0.3f + w) : 0.02f));
        g.fillPath (band);

        g.setColour ((on ? skc::line : skc::border).withAlpha (on ? 1.0f : 0.5f));
        g.strokePath (ringPath (i), juce::PathStrokeType (on ? 1.2f : 0.8f));
        if (on && w > 0.02f)
        {
            g.setColour (col.withAlpha (0.25f + 0.6f * w));
            g.strokePath (ringPath (i), juce::PathStrokeType (1.0f + 1.6f * w));
        }
    }

    // the frozen heart
    {
        const auto c = centreOf (9.0f);
        const float r = radiusOf (9.0f);
        const float w = haveView ? view.w[8] : 0.0f;
        glow (g, c, r * 1.5f, circleColour (8), 0.1f + 0.5f * w + 0.3f * (haveView ? view.ice : 0.0f));
    }

    // names, set in the back of each band (the language follows the style)
    g.setFont (skc::sans (9.5f, true));
    for (int i = 0; i < kCircles; ++i)
    {
        const bool on = param (pOn (i)) > 0.5f;
        const float w = haveView ? view.w[(size_t) i] : 0.0f;
        const auto c = centreOf ((float) i);
        const float top = c.y - radiusOf ((float) i) * kAspect;
        g.setColour ((on ? skc::text : skc::dim).withAlpha (on ? 0.55f + 0.45f * w : 0.4f));
        juce::String t = juce::String (kRoman[i]) + "  " + skc::tr (kCircleNames[i]);
        g.drawText (t, juce::Rectangle<float> (c.x - 90.0f, top + 5.0f, 180.0f, 13.0f), juce::Justification::centred, false);
        if (! on)
        {
            const float tw = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), t);
            g.setColour (skc::dim.withAlpha (0.7f));
            g.fillRect (c.x - tw * 0.5f, top + 11.0f, tw, 1.0f);
        }
    }

    // the ember: it spirals down to where you are (the shallower circles first)
    if (trailN > 1)
        for (int k = trailN - 1; k > 0; --k)
        {
            const float u = 1.0f - (float) k / (float) trail.size();
            g.setColour (skc::brass.withAlpha (0.45f * u));
            g.drawLine (juce::Line<float> (trail[(size_t) k], trail[(size_t) (k - 1)]), 0.8f + 3.2f * u);
        }
    {
        const auto p = trail[0];
        const float lv = haveView ? view.level : 0.0f;
        glow (g, p, 18.0f + 22.0f * lv, skc::brass, 0.35f + 0.5f * lv);
        g.setColour (skc::spark);
        g.fillEllipse (p.x - 4.5f, p.y - 4.5f, 9.0f, 9.0f);
        g.setColour (skc::bg);
        g.drawEllipse (p.x - 4.5f, p.y - 4.5f, 9.0f, 9.0f, 1.0f);
    }

    // readout: depth, and the mode
    g.setColour (skc::dim);
    g.setFont (skc::sans (9.0f, true));
    g.drawText (skc::tr ("DEPTH") + "  " + juce::String (depth, 1), juce::Rectangle<float> (b.getX() + 12.0f, b.getBottom() - 24.0f, 160.0f, 12.0f), juce::Justification::centredLeft, false);
    g.drawText (skc::tr (abyss ? "Abyss" : "Descent").toUpperCase(), juce::Rectangle<float> (b.getRight() - 172.0f, b.getBottom() - 24.0f, 160.0f, 12.0f), juce::Justification::centredRight, false);

    infoBox (g, { 12.0f, 10.0f, 330.0f, 22.0f },
             grim ? "Drag to descend  -  right-click a ring to switch its circle off"
                  : "Trascina per scendere  -  clic destro su un anello per spegnere il cerchio", false);
    endClip (g);
}

void InfernoMap::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() || e.mods.isCtrlDown() || e.mods.isCommandDown())
    {
        const int i = circleAt (e.position);
        typed.setParamFromUi (pOn (i), param (pOn (i)) > 0.5f ? 0.0f : 1.0f);
        return;
    }
    dragging = true;
    dragBegin (pDepth, -1);
    mouseDrag (e);
}

void InfernoMap::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging) dragSet (pDepth, depthAt (e.position));
}

void InfernoMap::mouseUp (const juce::MouseEvent&)
{
    if (dragging) dragEnd();
    dragging = false;
}

void InfernoMap::mouseDoubleClick (const juce::MouseEvent&) { resetParams ({ pDepth }); }

//==============================================================================
InfernoEditor::InfernoEditor (InfernoProcessor& p)
    : Editor (p, { "Inf", "erno", "nine circles, one descent",
                   "INFERNO", "I NOVE CERCHI DELLA DISCESA", { "DESCENT", "CIRCLES", "LEVELS", "OUTPUT" }, sk::ui::Emblem::circles, 1, "BOOK III" }),
      typed (p), map (p)
{
    setMap (map);

    knob (pDepth);
    knob (pFall);
    knob (pTorment);
    knob (pMix);
    knob (pOutput);

    heading (0, "THE FALL");
    choices (0, pMode, 2);
    row (0, pDepth);
    row (0, pFall);
    row (0, pTorment);
    row (0, pMix);
    heading (0, "TEMPO");
    choices (0, pSync, 3);

    heading (1, "THE NINE CIRCLES");
    for (int i = 0; i < kCircles; ++i) toggle (1, pOn (i));

    heading (2, "HOW MUCH OF EACH");
    for (int i = 0; i < kCircles; ++i) row (2, pLvl (i));

    heading (3, "OUTPUT");
    row (3, pOutput);
    row (3, pCeiling);
    heading (3, "OUTPUT & RENDERING");
    toggle (3, proc.lockParam(), "Lock Randomness (repeatable)");
    button (3, "RESEED", [this] { typed.reroll(); });

    finish();
}

void InfernoEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    labels.add (skc::tr ("MODE")); values.add (fmt (pMode));
    labels.add (skc::tr ("DEPTH")); values.add (juce::String (proc.getParam (pDepth), 1));
    Dsp::View v;
    const bool have = typed.copyView (v);
    const float d = have ? v.depth : proc.getParam (pDepth);
    rightLabel = skc::tr ("CIRCLE");
    rightValue = d < 0.05f ? skc::tr ("SURFACE") : skc::tr (kCircleNames[juce::jlimit (0, kCircles - 1, (int) std::ceil (d) - 1)]).toUpperCase();
}
