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
    constexpr float kShift = 5.0f;     // each circle lies this many pixels lower (the plate is only 212 high)
}

juce::AudioProcessorEditor* InfernoTraits::createEditor (sk::SkProcessorBase& p)
{
    infernoPalette();
    skc::translate = &translateText;
    return sk::ui::makeEditor<InfernoEditor> (static_cast<InfernoProcessor&> (p));
}

//==============================================================================
InfernoMap::InfernoMap (InfernoProcessor& p) : MapBase (p), typed (p)
{
    btnPit.onClick   = [this] { viewNow = View::pit;   pick = -1; };
    btnSpell.onClick = [this] { viewNow = View::spell; pick = -1; };
    btnMod.onClick   = [this] { viewNow = View::mod;   pick = -1; };
    btnAct.onClick   = [this] { runAction(); };
    for (auto* b : { &btnPit, &btnSpell, &btnMod }) addAndMakeVisible (*b);
    addChildComponent (btnAct);
}

void InfernoMap::resized()
{
    const int w = 64, h = 26, x0 = getWidth() - 12 - 3 * w;
    btnPit.setBounds (x0, 10, w, h);
    btnSpell.setBounds (x0 + w, 10, w, h);
    btnMod.setBounds (x0 + 2 * w, 10, w, h);
    btnAct.setBounds (getWidth() - 12 - 170, getHeight() - 12 - 26, 170, 26);
}

void InfernoMap::tick()
{
    btnPit.setToggleState (viewNow == View::pit, juce::dontSendNotification);
    btnSpell.setToggleState (viewNow == View::spell, juce::dontSendNotification);
    btnMod.setToggleState (viewNow == View::mod, juce::dontSendNotification);
    const bool spellMode = std::lround (param (pMode)) == 2;
    btnAct.setVisible (viewNow != View::pit);
    btnAct.setButtonText (viewNow == View::mod ? "CLEAR MOD" : (spellMode ? "CLEAR WIRES" : "EDIT AS SPELL"));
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
    return { c.x, c.y - 12.0f + d * kShift };
}

float InfernoMap::radiusOf (float d) const
{
    const float rim = juce::jmin ((float) getWidth() * 0.5f - 18.0f, ((float) getHeight() * 0.5f - 24.0f) / kAspect);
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
    switch (viewNow)
    {
        case View::spell: paintSpell (g); break;
        case View::mod:   paintMod (g);   break;
        default:          paintPit (g);   break;
    }
}

// the how-to, in the plate's left column (under the Mode list)
void InfernoMap::hint (juce::Graphics& g, const juce::String& text)
{
    const juce::Rectangle<float> r (10.0f, 104.0f, 186.0f, 58.0f);
    g.setColour (skc::bg.withAlpha (0.82f));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (skc::dim);
    g.setFont (skc::sans (10.0f));
    g.drawFittedText (text, r.toNearestInt().reduced (8, 2), juce::Justification::centredLeft, 4, 0.8f);
}

void InfernoMap::paintPit (juce::Graphics& g)
{
    beginClip (g);
    grid (g, 30.0f, 0.025f);
    const bool grim = grimoire::on();
    const auto b = getLocalBounds().toFloat();
    const float depth = haveView ? view.depth : (float) param (pDepth);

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
    g.drawText (skc::tr ("DEPTH") + "  " + juce::String (depth, 1), juce::Rectangle<float> (b.getX() + 12.0f, b.getBottom() - 22.0f, 160.0f, 12.0f), juce::Justification::centredLeft, false);
    g.drawText (skc::tr (kModes[juce::jlimit (0, 2, (int) std::lround (param (pMode)))]).toUpperCase(), juce::Rectangle<float> (b.getRight() - 172.0f, b.getBottom() - 22.0f, 160.0f, 12.0f), juce::Justification::centredRight, false);

    hint (g, grim ? "Drag to descend. Right-click (or Ctrl-click) a ring to switch its circle off."
                  : "Trascina per scendere. Clic destro su un anello per spegnere il cerchio.");
    endClip (g);
}

void InfernoMap::mouseDown (const juce::MouseEvent& e)
{
    if (viewNow == View::pit)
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
        return;
    }
    // SPELL and MOD: tap a node, then another
    const int hit = nodeAt (e.position);
    if (hit < 0) { pick = -1; return; }
    if (pick < 0) { pick = hit; return; }
    if (viewNow == View::spell)
    {
        if (std::lround (param (pMode)) == 2) toggleWire (pick, hit);
    }
    else
    {
        const int lo = juce::jmin (pick, hit), hi = juce::jmax (pick, hit);
        if (lo < 6 && hi >= 6) toggleRouting (lo, hi - 6);
    }
    pick = -1;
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

void InfernoMap::mouseDoubleClick (const juce::MouseEvent&)
{
    if (viewNow == View::pit) resetParams ({ pDepth });
}

//==============================================================================
// Spell and modulation: where the nodes stand, what the lines are, and the taps that change them.
InfernoMap::NodeSpot InfernoMap::spellSpot (int node) const
{
    // eleven places round the ellipse: the input at the top, the output at the bottom
    const int slot = node == 0 ? 0 : (node <= 5 ? node : (node == 10 ? 6 : node + 1));
    const float a = -juce::MathConstants<float>::halfPi + (float) slot * juce::MathConstants<float>::twoPi / 11.0f;
    const float rx = juce::jmin ((float) getWidth() * 0.30f, 170.0f), ry = (float) getHeight() * 0.31f;
    const float cx = (float) getWidth() * 0.5f, cy = (float) getHeight() * 0.52f;
    return { { cx + std::cos (a) * rx, cy + std::sin (a) * ry }, a };
}

InfernoMap::NodeSpot InfernoMap::modSpot (int node) const
{
    // sources down the left half, targets down the right half
    const bool src = node < 6;
    const int k = src ? node : node - 6;
    const float span = (juce::MathConstants<float>::pi - 0.7f) / (float) (src ? 5 : 4);
    const float a = src ? -juce::MathConstants<float>::halfPi - 0.35f - (float) k * span
                        : -juce::MathConstants<float>::halfPi + 0.35f + (float) k * span;
    const float rx = juce::jmin ((float) getWidth() * 0.27f, 150.0f), ry = (float) getHeight() * 0.31f;
    const float cx = (float) getWidth() * 0.5f, cy = (float) getHeight() * 0.52f;
    return { { cx + std::cos (a) * rx, cy + std::sin (a) * ry }, a };
}

int InfernoMap::nodeAt (juce::Point<float> p) const
{
    int best = -1;
    float bestD = 22.0f;
    for (int i = 0; i < 11; ++i)
    {
        const float d = p.getDistanceFrom (viewNow == View::spell ? spellSpot (i).p : modSpot (i).p);
        if (d < bestD) { bestD = d; best = i; }
    }
    return best;
}

std::vector<std::pair<int, int>> InfernoMap::wires() const
{
    std::vector<std::pair<int, int>> e;
    const int mode = (int) std::lround (param (pMode));
    if (mode == 2)
    {
        for (int c = 1; c <= kCircles; ++c)
        {
            const int mask = (int) std::lround (param (pWireIn (c - 1)));
            for (int a = 0; a <= kCircles; ++a)
                if (a != c && (mask & (1 << a))) e.push_back ({ a, c });
        }
        const int out = (int) std::lround (param (pWireOut));
        for (int a = 0; a <= kCircles; ++a)
            if (out & (1 << a)) e.push_back ({ a, 10 });
    }
    else if (mode == 1)   // Abyss: the input to every circle, every circle to the output
    {
        for (int c = 1; c <= kCircles; ++c) { e.push_back ({ 0, c }); e.push_back ({ c, 10 }); }
    }
    else                  // Descent: the chain
    {
        e.push_back ({ 0, 1 });
        for (int c = 1; c < kCircles; ++c) e.push_back ({ c, c + 1 });
        e.push_back ({ kCircles, 10 });
    }
    return e;
}

void InfernoMap::toggleWire (int from, int to)
{
    if (from == to || from == 10 || to == 0) return;
    if (to == 10)
    {
        const int mask = (int) std::lround (param (pWireOut)) ^ (1 << from);
        typed.setParamFromUi (pWireOut, (float) mask);
        return;
    }
    const int mask = (int) std::lround (param (pWireIn (to - 1))) ^ (1 << from);
    typed.setParamFromUi (pWireIn (to - 1), (float) mask);
}

void InfernoMap::toggleRouting (int src, int dst)
{
    int freeSlot = -1;
    for (int k = 0; k < kModSlots; ++k)
    {
        const int s = (int) std::lround (param (pModSrc (k))), d = (int) std::lround (param (pModDst (k)));
        if (s == src + 1 && d == dst)           // the same pair again: remove it
        {
            typed.setParamFromUi (pModSrc (k), 0.0f);
            typed.setParamFromUi (pModAmt (k), 0.0f);
            return;
        }
        if (s == 0 && freeSlot < 0) freeSlot = k;
    }
    if (freeSlot < 0) return;                   // all eight slots are in use
    typed.setParamFromUi (pModSrc (freeSlot), (float) (src + 1));
    typed.setParamFromUi (pModDst (freeSlot), (float) dst);
    typed.setParamFromUi (pModAmt (freeSlot), 50.0f);
}

void InfernoMap::runAction()
{
    if (viewNow == View::mod)
    {
        for (int k = 0; k < kModSlots; ++k) { typed.setParamFromUi (pModSrc (k), 0.0f); typed.setParamFromUi (pModAmt (k), 0.0f); }
        return;
    }
    if (std::lround (param (pMode)) == 2)       // CLEAR WIRES
    {
        for (int c = 0; c < kCircles; ++c) typed.setParamFromUi (pWireIn (c), 0.0f);
        typed.setParamFromUi (pWireOut, 0.0f);
        return;
    }
    // EDIT AS SPELL: start from the wiring the current mode implies
    int in[kCircles] = {}, out = 0;
    for (const auto& w : wires())
    {
        if (w.second == 10) out |= 1 << w.first;
        else in[w.second - 1] |= 1 << w.first;
    }
    for (int c = 0; c < kCircles; ++c) typed.setParamFromUi (pWireIn (c), (float) in[c]);
    typed.setParamFromUi (pWireOut, (float) out);
    typed.setParamFromUi (pMode, 2.0f);
}

void InfernoMap::paintSpell (juce::Graphics& g)
{
    beginClip (g);
    grid (g, 30.0f, 0.025f);
    const bool grim = grimoire::on();
    const bool spellMode = std::lround (param (pMode)) == 2;
    const auto edges = wires();

    // which nodes the signal really passes through, and in what order
    bool fromIn[11] = {}, toOut[11] = {};
    fromIn[0] = true;
    toOut[10] = true;
    for (int pass = 0; pass < 11; ++pass)
        for (const auto& w : edges)
        {
            if (fromIn[w.first]) fromIn[w.second] = true;
            if (toOut[w.second]) toOut[w.first] = true;
        }
    auto live = [&] (int n) { return fromIn[n] && toOut[n]; };
    std::vector<int> order;
    {
        bool placed[11] = {};
        for (bool progress = true; progress;)
        {
            progress = false;
            for (int n = 1; n <= kCircles; ++n)
            {
                if (placed[n] || ! live (n)) continue;
                bool ready = true;
                for (const auto& w : edges)
                    if (w.second == n && w.first >= 1 && w.first <= kCircles && live (w.first) && ! placed[w.first]) ready = false;
                if (ready) { placed[n] = true; order.push_back (n); progress = true; }
            }
        }
        int liveCount = 0;
        for (int n = 1; n <= kCircles; ++n) if (live (n)) ++liveCount;
        if ((int) order.size() < liveCount) order.push_back (-1);   // -1: a loop
    }

    // lines first, with the signal moving along the live ones
    int k = 0;
    for (const auto& w : edges)
    {
        const auto A = spellSpot (w.first).p, B = spellSpot (w.second).p;
        const bool on = fromIn[w.first] && toOut[w.second];
        g.setColour ((on ? skc::brass : skc::dim).withAlpha (spellMode ? (on ? 0.9f : 0.5f) : 0.4f));
        if (on)
            g.drawLine (juce::Line<float> (A, B), 1.8f);
        else
        {
            juce::Path pa, dashed;
            pa.startNewSubPath (A);
            pa.lineTo (B);
            const float dashes[] = { 4.0f, 5.0f };
            juce::PathStrokeType (1.1f).createDashedStroke (dashed, pa, dashes, 2);
            g.fillPath (dashed);
        }
        if (on)
            for (int d = 0; d < 3; ++d)
            {
                const float u = std::fmod ((float) time * 0.5f + (float) d / 3.0f + (float) k * 0.13f, 1.0f);
                g.setColour (skc::spark.withAlpha (spellMode ? 1.0f : 0.5f));
                g.fillEllipse (A.x + (B.x - A.x) * u - 2.4f, A.y + (B.y - A.y) * u - 2.4f, 4.8f, 4.8f);
            }
        ++k;
    }

    // the nodes
    g.setFont (skc::sans (9.5f, true));
    for (int n = 0; n < 11; ++n)
    {
        const auto s = spellSpot (n);
        if (n == 0 || n == 10)
        {
            g.setColour (skc::bg);
            g.fillEllipse (s.p.x - 11.0f, s.p.y - 11.0f, 22.0f, 22.0f);
            g.setColour (skc::text);
            g.drawEllipse (s.p.x - 11.0f, s.p.y - 11.0f, 22.0f, 22.0f, 1.4f);
            if (n == 10)
            {
                g.setColour (skc::brass);
                g.fillEllipse (s.p.x - 6.0f, s.p.y - 6.0f, 12.0f, 12.0f);
            }
        }
        else
        {
            const int c = n - 1;
            const auto col = circleColour (c);
            const bool on = param (pOn (c)) > 0.5f, isLive = live (n);
            const float w = haveView ? view.w[(size_t) c] : 0.0f, act = haveView ? view.act[(size_t) c] : 0.0f;
            if (isLive && on) glow (g, s.p, 20.0f + 10.0f * act, col, 0.15f + 0.4f * w);
            g.setColour (col.withAlpha (isLive && on ? 0.35f + 0.55f * w : 0.18f));
            g.fillEllipse (s.p.x - 9.0f, s.p.y - 9.0f, 18.0f, 18.0f);
            g.setColour (isLive && on ? col : skc::line);
            g.drawEllipse (s.p.x - 9.0f, s.p.y - 9.0f, 18.0f, 18.0f, 1.4f);
        }
        if (pick == n)
        {
            g.setColour (skc::alert);
            g.drawEllipse (s.p.x - 15.0f, s.p.y - 15.0f, 30.0f, 30.0f, 1.2f);
        }
        const bool dimLabel = n >= 1 && n <= kCircles && ! live (n);
        g.setColour ((dimLabel ? skc::dim : skc::text).withAlpha (dimLabel ? 0.6f : 1.0f));
        const juce::String t = n == 0 ? skc::tr ("IN") : (n == 10 ? skc::tr ("OUT") : skc::tr (kCircleNames[n - 1]));
        const float lx = s.p.x + std::cos (s.angle) * 30.0f, ly = s.p.y + std::sin (s.angle) * 20.0f;
        g.drawText (t, juce::Rectangle<float> (lx - 45.0f, ly - 7.0f, 90.0f, 14.0f), juce::Justification::centred, false);
    }

    // what it does, in words
    {
        juce::String run;
        for (int n : order)
        {
            if (n < 0) { run << "  ~loop~"; break; }
            run << (run.isEmpty() ? "" : " > ") << skc::tr (kCircleNames[n - 1]);
        }
        if (order.empty())
            run = grim ? "nothing between the input and the output: the signal passes dry"
                       : "niente tra entrata e uscita: il segnale passa secco";
        g.setColour (skc::dim);
        g.setFont (skc::sans (9.0f, true));
        g.drawFittedText (run, juce::Rectangle<int> (12, getHeight() - 42, 200, 30), juce::Justification::centredLeft, 3, 0.8f);
    }
    hint (g, spellMode ? (grim ? "Tap a node, then another, to draw a line (again to erase it)."
                               : "Tocca un nodo, poi un altro, per tracciare una linea (di nuovo per cancellarla).")
                       : (grim ? "The wiring this mode implies. EDIT AS SPELL to draw your own."
                               : "Il percorso di questo modo. MODIFICA COME INCANTO per disegnarne uno tuo."));
    endClip (g);
}

void InfernoMap::paintMod (juce::Graphics& g)
{
    beginClip (g);
    grid (g, 30.0f, 0.025f);
    const bool grim = grimoire::on();

    auto modText = [] (int d, float eff) -> juce::String
    {
        if (d == 0) return juce::String (eff * 9.0f, 1);
        if (d == 3) return juce::String ((int) std::lround (eff * 36.0f - 24.0f)) + " dB";
        return juce::String ((int) std::lround (eff * 100.0f)) + " %";
    };

    int used = 0;
    for (int k = 0; k < kModSlots; ++k)
    {
        const int s = (int) std::lround (param (pModSrc (k))), d = (int) std::lround (param (pModDst (k)));
        const float amt = param (pModAmt (k)) * 0.01f;
        if (s <= 0) continue;
        ++used;
        const auto A = modSpot (s - 1).p, B = modSpot (6 + juce::jlimit (0, kModDstCount - 1, d)).p;
        g.setColour ((amt >= 0.0f ? skc::brass : skc::steel).withAlpha (std::abs (amt) < 0.01f ? 0.3f : 0.95f));
        g.drawLine (juce::Line<float> (A, B), 1.0f + 3.0f * std::abs (amt));
        const float u = std::fmod ((float) time * 0.6f + (float) k * 0.17f, 1.0f);
        g.setColour (skc::spark);
        g.fillEllipse (A.x + (B.x - A.x) * u - 2.5f, A.y + (B.y - A.y) * u - 2.5f, 5.0f, 5.0f);
    }

    g.setFont (skc::sans (9.5f, true));
    for (int n = 0; n < 11; ++n)
    {
        const auto s = modSpot (n);
        if (n < 6)
        {
            const float v = haveView ? view.src[(size_t) n] : 0.0f;
            const float u = (n == 0 || n == 1 || n == 3) ? v * 0.5f + 0.5f : v;   // the bipolar ones sit in the middle
            g.setColour (skc::bg);
            g.fillEllipse (s.p.x - 10.0f, s.p.y - 10.0f, 20.0f, 20.0f);
            g.setColour (skc::steel);
            g.drawEllipse (s.p.x - 10.0f, s.p.y - 10.0f, 20.0f, 20.0f, 1.4f);
            const float r = 2.5f + 6.5f * juce::jlimit (0.0f, 1.0f, u);
            g.fillEllipse (s.p.x - r, s.p.y - r, 2.0f * r, 2.0f * r);
        }
        else
        {
            const float eff = haveView ? view.eff[(size_t) (n - 6)] : 0.5f;
            g.setColour (skc::bg);
            g.fillEllipse (s.p.x - 10.0f, s.p.y - 10.0f, 20.0f, 20.0f);
            g.setColour (skc::line);
            g.drawEllipse (s.p.x - 14.0f, s.p.y - 14.0f, 28.0f, 28.0f, 1.0f);
            juce::Path arc;
            arc.addCentredArc (s.p.x, s.p.y, 14.0f, 14.0f, 0.0f, 0.0f, juce::jlimit (0.02f, 1.0f, eff) * juce::MathConstants<float>::twoPi, true);
            g.setColour (skc::alert);
            g.strokePath (arc, juce::PathStrokeType (3.0f));
            g.setColour (skc::brass);
            g.fillEllipse (s.p.x - 7.0f, s.p.y - 7.0f, 14.0f, 14.0f);
        }
        if (pick == n)
        {
            g.setColour (skc::alert);
            g.drawEllipse (s.p.x - 18.0f, s.p.y - 18.0f, 36.0f, 36.0f, 1.2f);
        }
        g.setColour (skc::text);
        if (n < 6)
            g.drawText (skc::tr (kModSources[n + 1]), juce::Rectangle<float> (s.p.x - 78.0f, s.p.y - 7.0f, 64.0f, 14.0f), juce::Justification::centredRight, false);
        else
        {
            const int d = n - 6;
            const float eff = haveView ? view.eff[(size_t) d] : 0.5f;
            g.drawText (skc::tr (kModDests[d]) + "  " + modText (d, eff), juce::Rectangle<float> (s.p.x + 20.0f, s.p.y - 7.0f, 120.0f, 14.0f), juce::Justification::centredLeft, false);
        }
    }

    g.setColour (skc::dim);
    g.setFont (skc::sans (9.0f, true));
    g.drawText (juce::String (used) + " / " + juce::String (kModSlots), juce::Rectangle<float> (12.0f, (float) getHeight() - 22.0f, 120.0f, 12.0f), juce::Justification::centredLeft, false);
    hint (g, grim ? "Tap a source, then a target (again to remove). Set the amounts with ROUTINGS on THE WEB card."
                  : "Tocca una sorgente, poi un bersaglio (di nuovo per toglierlo). Le quantità: COLLEGAMENTI.");
    endClip (g);
}

//==============================================================================
void InfernoCaption::paint (juce::Graphics& g)
{
    g.setColour (skc::brass);
    g.setFont ((grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.15f));
    g.drawText (skc::tr (text), getLocalBounds(), juce::Justification::centredLeft, false);
}

void InfernoGear::paintButton (juce::Graphics& g, bool over, bool down)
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

//==============================================================================
namespace
{
    using sk::ui::Row;

    // The pictures and chips use the kit's colours only: the circles run from brass (the shallow ones) to rust (the deep ones).
    juce::Colour ringTint (int i) { return skc::brass.interpolatedWith (skc::rust, (float) juce::jlimit (0, kCircles - 1, i) / (float) (kCircles - 1)); }

    // Three on/off chips, one per circle of a card (the numerals; click to switch the circle on or off).
    class CircleChips : public juce::Component
    {
    public:
        CircleChips (sk::SkProcessorBase& p, int first) : c0 (first)
        {
            for (int k = 0; k < 3; ++k)
            {
                chips[(size_t) k] = std::make_unique<Chip> (c0 + k);
                chips[(size_t) k]->setTooltip (juce::String (kCircleNames[c0 + k]) + ": " + p.paramHelp (pOn (c0 + k)));
                chips[(size_t) k]->setClickingTogglesState (true);
                addAndMakeVisible (*chips[(size_t) k]);
                atts[(size_t) k] = std::make_unique<juce::ButtonParameterAttachment> (*p.state->getParameter (p.info (pOn (c0 + k)).id),
                                                                                       *chips[(size_t) k], nullptr);
                chips[(size_t) k]->onStateChange = [c = chips[(size_t) k].get()] { c->repaint(); };
            }
        }

        void resized() override
        {
            const int gap = 4, w = (getWidth() - 2 * gap) / 3;
            for (int k = 0; k < 3; ++k) chips[(size_t) k]->setBounds (k * (w + gap), 0, w, getHeight());
        }

    private:
        struct Chip : public juce::Button
        {
            explicit Chip (int circle) : juce::Button ("circle"), idx (circle) {}
            void paintButton (juce::Graphics& g, bool over, bool) override
            {
                const auto b = getLocalBounds().toFloat().reduced (0.5f);
                const bool on = getToggleState();
                const auto t = ringTint (idx);
                g.setColour (on ? t.withAlpha (over ? 0.5f : 0.35f) : skc::panel);
                g.fillRoundedRectangle (b, 4.0f);
                g.setColour (on ? t : (over ? skc::dim : skc::border));
                g.drawRoundedRectangle (b, 4.0f, 1.0f);
                g.setColour (on ? skc::text : skc::dim);
                g.setFont (skc::sans (11.5f, true));
                g.drawText (kRoman[idx], b, juce::Justification::centred, false);
                if (! on)
                {
                    g.setColour (skc::dim.withAlpha (0.8f));
                    g.fillRect (b.getCentreX() - 7.0f, b.getCentreY() + 1.0f, 14.0f, 1.0f);
                }
            }
            int idx;
        };

        int c0;
        std::array<std::unique_ptr<Chip>, 3> chips;
        std::array<std::unique_ptr<juce::ButtonParameterAttachment>, 3> atts;
    };

    // The small pictures at the top of the cards (viewBox 150 x 46). Each reads every parameter on its card.
    // Deterministic: the same values always draw the same picture.
    void drawArt (int which, juce::Graphics& g, juce::Rectangle<float> box, sk::SkProcessorBase& p)
    {
        const float s = juce::jmin (box.getWidth() / 150.0f, box.getHeight() / 46.0f);
        g.addTransform (juce::AffineTransform::scale (s).translated (box.getCentreX() - 75.0f * s, box.getCentreY() - 23.0f * s));
        const auto gold = skc::brass, dimGold = skc::brass.withAlpha (0.4f);
        constexpr float twoPi = juce::MathConstants<float>::twoPi;
        auto n01 = [&p] (int idx) { const auto& in = p.info (idx); return juce::jlimit (0.0f, 1.0f, (p.getParam (idx) - in.lo) / (in.hi - in.lo)); };
        auto hsh = [] (int i, float seed) { const float v = std::sin ((float) i * 12.9898f + seed) * 43758.5453f; return v - std::floor (v); };

        if (which == 0)   // the pit in miniature: Depth = how many rings are lit and where the ember is, Fall Time = its tail, Torment = ragged rims
        {
            const float dep = p.getParam (pDepth), fa = std::sqrt (n01 (pFall)), to = n01 (pTorment);
            auto ringAt = [] (float d, float& cy, float& rx) { rx = 56.0f * (1.0f - 0.1f * d); cy = 22.0f + 1.4f * d; };
            for (int i = 0; i < kCircles; ++i)
            {
                float cy, rx;
                ringAt ((float) i, cy, rx);
                juce::Path r;
                constexpr int seg = 28;
                for (int k = 0; k < seg; ++k)
                {
                    const float a = (float) k / (float) seg * twoPi;
                    const float j = 1.0f + to * 0.14f * (hsh (i * 31 + k, 3.0f) * 2.0f - 1.0f);
                    const auto pt = juce::Point<float> (75.0f + rx * j * std::cos (a), cy + rx * 0.34f * j * std::sin (a));
                    if (k == 0) r.startNewSubPath (pt); else r.lineTo (pt);
                }
                r.closeSubPath();
                const float lit = juce::jlimit (0.0f, 1.0f, dep - (float) i);
                g.setColour ((lit > 0.0f ? ringTint (i) : dimGold).withAlpha (lit > 0.0f ? 0.35f + 0.6f * lit : 0.25f));
                g.strokePath (r, juce::PathStrokeType (lit > 0.0f ? 1.3f : 0.8f));
            }
            const int tail = 2 + juce::roundToInt (9.0f * fa);
            for (int j = tail; j >= 0; --j)
            {
                const float d = juce::jlimit (0.0f, 9.0f, dep - 0.35f * (float) j);
                float cy, rx;
                ringAt (d, cy, rx);
                const float a = 1.1f - 0.55f * (float) j;
                const float u = 1.0f - (float) j / (float) (tail + 1);
                g.setColour (skc::spark.withAlpha (0.2f + 0.8f * u * u));
                const float rr = j == 0 ? 3.0f : 0.8f + 1.4f * u;
                g.fillEllipse (75.0f + rx * std::cos (a) - rr, cy + rx * 0.34f * std::sin (a) - rr, rr * 2.0f, rr * 2.0f);
            }
            if (to > 0.05f)   // sparks round the ember
            {
                float cy, rx;
                ringAt (juce::jlimit (0.0f, 9.0f, dep), cy, rx);
                const auto e = juce::Point<float> (75.0f + rx * std::cos (1.1f), cy + rx * 0.34f * std::sin (1.1f));
                g.setColour (skc::rust.withAlpha (0.4f + 0.5f * to));
                for (int k = 0; k < 2 + juce::roundToInt (6.0f * to); ++k)
                {
                    const float a = hsh (k, 8.0f) * twoPi, r = 5.0f + 6.0f * to * hsh (k, 2.0f);
                    g.fillRect (e.x + r * std::cos (a), e.y + r * std::sin (a) * 0.7f, 1.4f, 1.4f);
                }
            }
        }
        else if (which >= 1 && which <= 3)   // three circles: a flame in each bowl; the Level sets its height, the chip lights it or leaves it dead
        {
            const int c0 = (which - 1) * 3;
            for (int k = 0; k < 3; ++k)
            {
                const int i = c0 + k;
                const float lv = p.getParam (pLvl (i)) / 100.0f, x = 28.0f + 47.0f * (float) k;
                const bool on = p.getParam (pOn (i)) > 0.5f;
                const auto t = ringTint (i);
                g.setColour (on ? t.withAlpha (0.6f) : skc::dim.withAlpha (0.4f));
                g.drawEllipse (x - 19.0f, 36.0f, 38.0f, 8.0f, 1.0f);
                if (on)
                {
                    const float h = 4.0f + 28.0f * lv, tx = x + (hsh (i, 4.0f) - 0.5f) * 5.0f;
                    juce::Path f;
                    f.startNewSubPath (x - 10.0f, 40.0f);
                    f.quadraticTo (x - 13.0f, 40.0f - h * 0.55f, tx, 40.0f - h);
                    f.quadraticTo (x + 13.0f, 40.0f - h * 0.55f, x + 10.0f, 40.0f);
                    f.closeSubPath();
                    g.setColour (t.withAlpha (0.2f + 0.45f * lv));
                    g.fillPath (f);
                    g.setColour (t.withAlpha (0.55f + 0.45f * lv));
                    g.strokePath (f, juce::PathStrokeType (0.9f + 0.7f * lv));
                    g.setColour (skc::spark.withAlpha (0.3f + 0.6f * lv));
                    g.fillEllipse (x - 2.0f, 38.0f - h * 0.35f, 4.0f, 4.0f);
                }
                else
                {
                    juce::Path f;
                    f.startNewSubPath (x - 10.0f, 40.0f);
                    f.quadraticTo (x - 13.0f, 40.0f - 7.0f, x, 40.0f - 13.0f);
                    f.quadraticTo (x + 13.0f, 40.0f - 7.0f, x + 10.0f, 40.0f);
                    const float dashes[] = { 2.0f, 3.0f };
                    juce::Path d;
                    juce::PathStrokeType (0.9f).createDashedStroke (d, f, dashes, 2);
                    g.setColour (skc::dim.withAlpha (0.5f));
                    g.fillPath (d);
                    g.drawLine (x - 5.0f, 22.0f, x + 5.0f, 32.0f, 1.0f);
                }
            }
        }
        else if (which == 4)   // the web: LFO 1 (sine) and LFO 2 (triangle) faster with their rates; below, the eight routings as bars
        {
            const float r1 = n01 (pLfo1), r2 = n01 (pLfo2);
            const float c1 = 1.0f + 5.0f * std::sqrt (r1), c2 = 1.0f + 5.0f * std::sqrt (r2);
            juce::Path a, b;
            for (int i = 0; i <= 60; ++i)
            {
                const float u = (float) i / 60.0f, x = 8.0f + 134.0f * u;
                const float y1 = 9.0f - 5.0f * std::sin (u * c1 * twoPi);
                const float ph = std::fmod (u * c2, 1.0f), tri = ph < 0.5f ? 4.0f * ph - 1.0f : 3.0f - 4.0f * ph;
                const float y2 = 22.0f - 5.0f * tri;
                if (i == 0) { a.startNewSubPath (x, y1); b.startNewSubPath (x, y2); } else { a.lineTo (x, y1); b.lineTo (x, y2); }
            }
            g.setColour (gold);
            g.strokePath (a, juce::PathStrokeType (1.2f));
            g.setColour (skc::steel);
            g.strokePath (b, juce::PathStrokeType (1.2f));
            g.setColour (skc::border);
            g.drawLine (8.0f, 38.0f, 142.0f, 38.0f, 1.0f);
            const juce::Colour srcCol[] = { dimGold, gold, skc::steel, skc::text, skc::rust, skc::spark, skc::alert };
            for (int k = 0; k < kModSlots; ++k)
            {
                const int src = juce::jlimit (0, kModSrcCount, juce::roundToInt (p.getParam (pModSrc (k))));
                const int dst = juce::jlimit (0, kModDstCount - 1, juce::roundToInt (p.getParam (pModDst (k))));
                const float amt = p.getParam (pModAmt (k)) / 100.0f, x = 22.0f + 15.0f * (float) k;
                if (src == 0 || std::abs (amt) < 0.01f)
                {
                    g.setColour (skc::dim.withAlpha (0.5f));
                    g.fillRect (x - 3.0f, 37.5f, 6.0f, 1.0f);
                    continue;
                }
                g.setColour (srcCol[src].withAlpha (0.9f));
                const float h = 7.0f * std::abs (amt);
                g.fillRect (x - 3.0f, amt > 0.0f ? 38.0f - h : 38.0f, 6.0f, h);
                g.setColour (skc::text.withAlpha (0.8f));
                g.fillRect (x - 1.0f, 28.0f + 1.4f * (float) dst, 2.0f, 1.5f);   // the target, as a pip: higher = Depth, lower = Levels
            }
        }
        else   // the return: Output = how tall the bars stand, Mix = dry lines giving way to wet bars, Ceiling = the line that cuts them
        {
            const float lv = n01 (pOutput), mx = n01 (pMix), ce = n01 (pCeiling);
            g.setColour (skc::border);
            g.drawLine (75.0f, 8.0f, 75.0f, 40.0f, 1.0f);
            for (float y : { 14.0f, 22.0f, 30.0f })
            {
                g.setColour (skc::dim.withAlpha (0.2f + 0.8f * (1.0f - mx)));
                g.drawLine (22.0f, y, 22.0f + 4.0f + 36.0f * (1.0f - mx), y, 1.3f);
            }
            const float base = 41.0f, cy = 41.0f - (8.0f + 30.0f * ce);
            for (int i = 0; i < 4; ++i)
            {
                const float h = (5.0f + 30.0f * lv) * (i == 1 ? 1.0f : (i == 0 ? 0.65f : (i == 2 ? 0.85f : 0.5f)));
                const float top = juce::jmax (cy, base - h), x = 86.0f + 14.0f * (float) i;
                g.setColour (gold.withAlpha ((0.25f + 0.75f * mx) * (base - h < cy ? 1.0f : 0.75f)));
                g.fillRect (juce::Rectangle<float> (x, top, 8.0f, base - top));
            }
            g.setColour (skc::alert.withAlpha (0.85f));
            g.drawLine (82.0f, cy, 144.0f, cy, 1.0f);
        }
    }

    // The gear's pop-up: the options you rarely touch (render and repeatability).
    class SettingsPanel : public juce::Component
    {
    public:
        explicit SettingsPanel (InfernoProcessor& p) : proc (p), lock (p, p.lockParam(), "Lock Randomness (repeatable)"), reseed ("RESEED")
        {
            reseed.onClick = [this] { proc.reroll(); };
            reseed.setTooltip ("Draw new random timing for the circles.");
            lock.setBounds (14, 30, 272, 22);
            reseed.setBounds (14, 60, 272, 28);
            addAndMakeVisible (lock);
            addAndMakeVisible (reseed);
            setSize (300, 102);
            sk::motion::decorateSliders (*this);
        }
        void paint (juce::Graphics& g) override
        {
            g.fillAll (skc::panel);
            g.setColour (skc::brass);
            g.setFont ((grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.15f));
            g.drawText (skc::tr ("OUTPUT & RENDERING"), 14, 8, 272, 16, juce::Justification::centredLeft, false);
        }
    private:
        InfernoProcessor& proc;
        sk::ui::ToggleRow lock;
        sk::ui::TextButton reseed;
    };

    // The routings' amounts (the old MOD page): each row says what it connects, empty ones are dimmed.
    class RoutingsPanel : public juce::Component, private juce::Timer
    {
    public:
        explicit RoutingsPanel (InfernoProcessor& p) : proc (p)
        {
            for (int k = 0; k < kModSlots; ++k)
            {
                rows[(size_t) k] = std::make_unique<Row> (p, pModAmt (k), juce::String());
                rows[(size_t) k]->setBounds (14, 30 + 26 * k, 292, 22);
                addAndMakeVisible (*rows[(size_t) k]);
            }
            setSize (320, 30 + 26 * kModSlots + 10);
            update();
            sk::motion::decorateSliders (*this);
            startTimerHz (5);
        }
        ~RoutingsPanel() override { stopTimer(); }
        void paint (juce::Graphics& g) override
        {
            g.fillAll (skc::panel);
            g.setColour (skc::brass);
            g.setFont ((grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.15f));
            g.drawText (skc::tr ("ROUTINGS"), 14, 8, 292, 16, juce::Justification::centredLeft, false);
        }
    private:
        void timerCallback() override { update(); }
        void update()
        {
            for (int k = 0; k < kModSlots; ++k)
            {
                const int s = juce::jlimit (0, kModSrcCount, (int) std::lround (proc.getParam (pModSrc (k))));
                const int d = juce::jlimit (0, kModDstCount - 1, (int) std::lround (proc.getParam (pModDst (k))));
                rows[(size_t) k]->setLabel (s <= 0 ? skc::tr ("empty") : skc::tr (kModSources[s]) + ">" + skc::tr (kModDests[d]));
                rows[(size_t) k]->setDimmed (s <= 0);
            }
        }
        InfernoProcessor& proc;
        std::array<std::unique_ptr<Row>, kModSlots> rows;
    };
}

//==============================================================================
InfernoEditor::InfernoEditor (InfernoProcessor& p)
    : Editor (p, { "Inf", "erno", "nine circles, one descent",
                   "INFERNO", "I NOVE CERCHI DELLA DISCESA", { "DESCENT" }, sk::ui::Emblem::circles, 3, "BOOK III", 3, 6 }),
      typed (p), map (p)
{
    setMap (map);

    // ---- the plate (860 x 212): the Mode list on the left under the gear, the Tempo Sync list on the right
    auto list = [this] (int param, int cols, juce::Rectangle<int> r)
    {
        auto cg = std::make_unique<sk::ui::ChoiceGrid> (proc, param, cols);
        cg->setListStyle (true);
        plate (std::move (cg), r);
    };
    plate (std::make_unique<InfernoCaption> ("MODE"), { 18, 6, 120, 18 });
    list (pMode, 1, { 10, 26, 150, 66 });
    {
        auto gear = std::make_unique<InfernoGear>();
        gear->onClick = [this] { openSettings(); };
        gearButton = plate (std::move (gear), { 168, 5, 22, 22 });
    }
    plate (std::make_unique<InfernoCaption> ("TEMPO"), { 738, 42, 110, 18 });
    list (pSync, 1, { 734, 62, 116, 110 });

    // ---- the row of six cards (74 px header and picture, dial = diameter + 40, rows 33, 46 px foot, card 308)
    constexpr int d = 46;
    auto art = [this] (int which)
    {
        return std::function<void (juce::Graphics&, juce::Rectangle<float>)> ([this, which] (juce::Graphics& g, juce::Rectangle<float> box)
                                                                               { drawArt (which, g, box, proc); });
    };
    auto circles = [&] (int c0, const juce::String& name, const juce::String& sub, int which)
    {
        wideCard (0, name, sub, art (which));
        dial (0, pLvl (c0), kCircleNames[c0], d);
        custom (0, std::make_unique<CircleChips> (proc, c0), 24);
        row (0, pLvl (c0 + 1), kCircleNames[c0 + 1]);
        row (0, pLvl (c0 + 2), kCircleNames[c0 + 2]);
    };

    wideCard (0, "THE FALL", "how far down", art (0));
    dial (0, pDepth, "Depth", d);
    row (0, pFall, "Fall Time");
    row (0, pTorment, "Torment");

    circles (0, "UPPER CIRCLES", "Limbo to Gluttony", 1);
    circles (3, "MIDDLE CIRCLES", "Greed to Heresy", 2);
    circles (6, "LOWER CIRCLES", "Violence to Treachery", 3);

    wideCard (0, "THE WEB", "what moves it", art (4));
    dial (0, pLfo1, "LFO 1 Rate", d);
    row (0, pLfo2, "LFO 2 Rate");
    routingsButton = button (0, "ROUTINGS", [this] { openRoutings(); });
    routingsButton->setTooltip ("The eight modulation routings and how far each one moves its target. Draw the routings themselves on the map's MOD view.");

    wideCard (0, "THE RETURN", "what leaves", art (5));
    dial (0, pOutput, "Output", d);
    row (0, pMix, "Mix");
    row (0, pCeiling, "Ceiling");

    finish();
}

void InfernoEditor::openSettings()
{
    if (gearButton != nullptr)
        juce::CallOutBox::launchAsynchronously (std::make_unique<SettingsPanel> (typed), gearButton->getBounds(), this);
}

void InfernoEditor::openRoutings()
{
    if (routingsButton != nullptr)
        juce::CallOutBox::launchAsynchronously (std::make_unique<RoutingsPanel> (typed), getLocalArea (nullptr, routingsButton->getScreenBounds()), this);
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
