#include "PortalEditor.h"

using namespace prt;

namespace
{
    void portalPalette()
    {
        // Classic: night stone, gate violet, old silver
        skc::classic() = { juce::Colour (0xff0d0c12), juce::Colour (0xff16141e), juce::Colour (0xff121019), juce::Colour (0xff2e2a3d),
                           juce::Colour (0xff403a55), juce::Colour (0xffe8e4f2), juce::Colour (0xff958fa8), juce::Colour (0xffa47cff),
                           juce::Colour (0xffd8c69a), juce::Colour (0xffe06a5a), juce::Colour (0xff221d33), juce::Colour (0xfff8f4ff),
                           juce::Colour (0xffc9b0ff), juce::Colour (0xff16141e), juce::Colour (0xff3a2a66) };
        // Grimoire: this plugin's own colour
        skc::grimoireAccent() = { juce::Colour (0xff9a6cf0), juce::Colour (0xffc3a6ff), juce::Colour (0xffd8c69a), juce::Colour (0xff1c1230) };
    }

    juce::Colour realmColour (int r)
    {
        const juce::Colour c[5] = { juce::Colour (0xff8a5cff), juce::Colour (0xff3fc8c0), juce::Colour (0xfff0e6b0),
                                    juce::Colour (0xffff6a2a), juce::Colour (0xffc8d2e0) };
        return c[juce::jlimit (0, 4, r)];
    }

    constexpr double kMaxM = 20.0;
}

juce::AudioProcessorEditor* PortalTraits::createEditor (sk::SkProcessorBase& p)
{
    portalPalette();
    return sk::ui::makeEditor<PortalEditor> (static_cast<PortalProcessor&> (p));
}

//==============================================================================
PortalMap::PortalMap (PortalProcessor& p) : MapBase (p), typed (p)
{
    tpButton.onClick = [this] { typed.sendCommand (cmdTeleport); };
    addChildComponent (tpButton);
}

void PortalMap::resized() { tpButton.setBounds (getWidth() - 12 - 110, 12, 110, 30); }

// (a gentle curve, so the space near you gets more room)
juce::Point<float> PortalMap::toScreen (double x, double y) const
{
    const auto c = getLocalBounds().toFloat().getCentre();
    const float R = juce::jmin ((float) getWidth(), (float) getHeight()) * 0.5f - 14.0f;
    const double d = std::hypot (x, y);
    if (d < 1.0e-6) return c;
    const float r = R * (float) std::pow (std::min (d, kMaxM * 1.2) / kMaxM, 0.7);
    return { c.x + r * (float) (x / d), c.y - r * (float) (y / d) };
}

juce::Point<double> PortalMap::toWorld (juce::Point<float> p) const
{
    const auto c = getLocalBounds().toFloat().getCentre();
    const float R = juce::jmin ((float) getWidth(), (float) getHeight()) * 0.5f - 14.0f;
    const double dx = p.x - c.x, dy = c.y - p.y, r = std::hypot (dx, dy);
    if (r < 1.0e-6) return { 0.0, 0.0 };
    const double d = kMaxM * std::pow (r / R, 1.0 / 0.7);
    return { dx / r * d, dy / r * d };
}

float PortalMap::portalPx() const
{
    const double px = param (pPortalX), py = param (pPortalY), s = param (pPortalSize);
    const auto c = toScreen (px, py);
    const auto e = toScreen (px + s, py);
    const auto f = toScreen (px, py + s);
    return juce::jmax (8.0f, 0.5f * (c.getDistanceFrom (e) + c.getDistanceFrom (f)));
}

bool PortalMap::onPortal (juce::Point<float> p) const
{
    return p.getDistanceFrom (toScreen (param (pPortalX), param (pPortalY))) < juce::jmax (14.0f, portalPx() * 0.6f);
}

void PortalMap::tick()
{
    haveView = typed.copyView (view) || haveView;
    tpButton.setVisible (std::lround (param (pMode)) == 2);
    for (int k = (int) trail.size() - 1; k > 0; --k) trail[(size_t) k] = trail[(size_t) (k - 1)];
    trail[0] = toScreen (view.x, view.y);
    trailN = juce::jmin ((int) trail.size(), trailN + 1);
}

void PortalMap::drawPortal (juce::Graphics& g, juce::Point<float> c, float r, int realm, float warp)
{
    const auto col = realmColour (realm);
    glow (g, c, r * 1.6f, col, 0.18f + 0.4f * warp);
    // the gate: a standing ring of old stones
    for (int i = 0; i < 12; ++i)
    {
        const float a = (float) i / 12.0f * juce::MathConstants<float>::twoPi;
        const auto p = juce::Point<float> (c.x + std::cos (a) * r, c.y + std::sin (a) * r * 0.92f);
        g.setColour (skc::bg);
        g.fillRect (p.x - 3.5f, p.y - 3.5f, 7.0f, 7.0f);
        g.setColour (skc::text.withAlpha (0.8f));
        g.drawRect (p.x - 3.5f, p.y - 3.5f, 7.0f, 7.0f, 1.0f);
    }
    // the swirl inside
    g.setColour (col.withAlpha (0.75f));
    for (int arm = 0; arm < 3; ++arm)
    {
        juce::Path s;
        for (int i = 0; i <= 30; ++i)
        {
            const float t = (float) i / 30.0f;
            const float a = (float) time * (realm == 4 ? -0.8f : 1.1f) + (float) arm * 2.094f + t * 5.0f;
            const float rr = r * 0.82f * (1.0f - t);
            const auto q = juce::Point<float> (c.x + std::cos (a) * rr, c.y + std::sin (a) * rr * 0.92f);
            if (i == 0) s.startNewSubPath (q); else s.lineTo (q);
        }
        g.strokePath (s, juce::PathStrokeType (1.2f));
    }
    g.setColour (skc::dim);
    g.setFont (skc::sans (9.0f, true));
    g.drawText (juce::String (kRealms[realm]).toUpperCase(), juce::Rectangle<float> (c.x - 60.0f, c.y + r + 6.0f, 120.0f, 12.0f), juce::Justification::centred, false);
}

void PortalMap::paint (juce::Graphics& g)
{
    beginClip (g);
    grid (g, 30.0f, 0.03f);
    const auto b = getLocalBounds().toFloat();
    const auto c = b.getCentre();
    const int realm = juce::jlimit (0, 4, (int) std::lround (param (pRealm)));
    const int mode = juce::jlimit (0, 2, (int) std::lround (param (pMode)));
    const auto col = realmColour (realm);

    for (float m : { 2.0f, 5.0f, 10.0f, 20.0f })
    {
        const float r = toScreen (0.0, m).getDistanceFrom (c);
        dashedRing (g, c, r, 0.16f);
        ringLabel (g, { c.x + r * 0.71f + 3.0f, c.y - r * 0.71f }, juce::String ((int) m) + " m");
    }

    // the path it follows
    if (mode == 1)
    {
        const int path = juce::jlimit (0, 3, (int) std::lround (param (pPath)));
        const double R = param (pRadius), px = param (pPortalX), py = param (pPortalY);
        juce::Path pp;
        if (path == 3)
        {
            const float r = toScreen (0.0, R).getDistanceFrom (c);
            pp.addEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
        }
        else
            for (int i = 0; i <= 80; ++i)
            {
                const double a = sk::twoPi * i / 80.0;
                double x = 0, y = 0;
                if (path == 0) { x = R * std::sin (a); y = R * std::cos (a); }
                else if (path == 1) { x = R * std::sin (a); y = R * 0.6 * std::sin (2.0 * a); }
                else
                {
                    double dx = px, dy = py; const double dl = std::hypot (dx, dy);
                    if (dl < 0.5) { dx = 0.0; dy = 1.0; } else { dx /= dl; dy /= dl; }
                    const double u = 0.5 - 0.5 * std::cos (a);
                    x = px - dx * R * 0.8 + 2.0 * dx * R * 0.8 * u; y = py - dy * R * 0.8 + 2.0 * dy * R * 0.8 * u;
                }
                const auto q = toScreen (x, y);
                if (i == 0) pp.startNewSubPath (q); else pp.lineTo (q);
            }
        juce::Path dashed;
        const float dashes[] = { 4.0f, 5.0f };
        juce::PathStrokeType (1.2f).createDashedStroke (dashed, pp, dashes, 2);
        g.setColour (skc::brass.withAlpha (0.65f));
        g.fillPath (dashed);
    }

    // home (Teleport: where it's thrown back to)
    if (mode == 2)
    {
        const auto h = toScreen (param (pX), param (pY));
        g.setColour (skc::dim);
        g.drawEllipse (h.x - 7.0f, h.y - 7.0f, 14.0f, 14.0f, 1.0f);
        g.drawLine (h.x - 10.0f, h.y, h.x + 10.0f, h.y, 0.8f);
        g.drawLine (h.x, h.y - 10.0f, h.x, h.y + 10.0f, 0.8f);
    }

    drawPortal (g, toScreen (param (pPortalX), param (pPortalY)), portalPx(), realm, view.warp);
    drawListener (g, c, 0.0f, "YOU");

    // the sound and its trail
    const bool hidden = view.tpState == 2;
    if (trailN > 1 && ! hidden)
        for (int k = trailN - 1; k > 0; --k)
        {
            const float u = 1.0f - (float) k / (float) trail.size();
            g.setColour (skc::text.interpolatedWith (col, view.warp).withAlpha (0.35f * u));
            g.drawLine (juce::Line<float> (trail[(size_t) k], trail[(size_t) (k - 1)]), 1.0f + 4.0f * u);
        }
    const auto s = toScreen (view.x, view.y);
    if (! hidden)
    {
        glow (g, s, 16.0f + 18.0f * view.level, view.warp > 0.05f ? col : skc::brass, 0.3f + 0.5f * view.level);
        g.setColour (skc::spark.interpolatedWith (col, view.warp));
        g.fillEllipse (s.x - 6.0f, s.y - 6.0f, 12.0f, 12.0f);
        g.setColour (skc::bg);
        g.drawEllipse (s.x - 6.0f, s.y - 6.0f, 12.0f, 12.0f, 1.2f);
        const float h = (float) param (pHeight);
        if (std::abs (h) > 2.0f)   // a stem shows its height
        {
            g.setColour (skc::dim);
            g.drawLine (s.x, s.y + 7.0f, s.x, s.y + 7.0f + h * 0.25f, 1.0f);
        }
    }
    else
    {
        g.setColour (skc::dim);
        g.setFont (skc::sans (9.0f, true));
        const auto pc = toScreen (param (pPortalX), param (pPortalY));
        g.drawText ("ON THE OTHER SIDE", juce::Rectangle<float> (pc.x - 70.0f, pc.y - portalPx() - 20.0f, 140.0f, 12.0f), juce::Justification::centred, false);
    }

    static const char* hints[3] = { "Drag the sound  -  drag the gate to move it", "The sound follows its path  -  drag the gate", "Drag home  -  drag the gate  -  TELEPORT" };
    infoBox (g, { 12.0f, 10.0f, 270.0f, 22.0f }, hints[mode], false);
    endClip (g);
}

void PortalMap::mouseDown (const juce::MouseEvent& e)
{
    if (onPortal (e.position))
    {
        dragging = dragGate;
        dragBegin (pPortalY, pPortalX);
    }
    else
    {
        dragging = dragSource;
        dragBegin (pY, pX);
    }
    mouseDrag (e);
}

void PortalMap::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging == dragNone) return;
    const auto w = toWorld (e.position);
    if (dragging == dragGate) { dragSet (pPortalX, (float) w.x); dragSet (pPortalY, (float) w.y); }
    else                      { dragSet (pX, (float) w.x); dragSet (pY, (float) w.y); }
}

void PortalMap::mouseUp (const juce::MouseEvent&) { if (dragging != dragNone) dragEnd(); dragging = dragNone; }

void PortalMap::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (onPortal (e.position) ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::CrosshairCursor);
}

void PortalMap::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (onPortal (e.position)) resetParams ({ pPortalX, pPortalY });
    else resetParams ({ pX, pY });
}

//==============================================================================
PortalEditor::PortalEditor (PortalProcessor& p)
    : Editor (p, { "Por", "tal", "move a sound through our world, and out of it",
                   "PORTAL", "SPATIAL PANNER", { "MOTION", "PORTAL", "WORLD", "OUTPUT" }, sk::ui::Emblem::portal, 1 }),
      typed (p), map (p)
{
    setMap (map);

    knob (pWarp);
    knob (pPortalSize, "Gate Size");
    knob (pHeight);
    knob (pRoom, "Room");
    knob (pRate, "Loop");

    heading (0, "MODE");
    choices (0, pMode, 3);
    heading (0, "PLACE (DRAG / HOME)");
    row (0, pX, "Left / Right");
    row (0, pY, "Back / Front");
    heading (0, "PATH");
    choices (0, pPath, 2);
    row (0, pRadius, "Size");
    choices (0, pSync, 3);

    heading (1, "REALM");
    choices (1, pRealm, 3);
    heading (1, "THE GATE");
    row (1, pPortalX, "Position X");
    row (1, pPortalY, "Position Y");
    heading (1, "TELEPORT");
    row (1, pHold);
    choices (1, pTrigger, 2);
    button (1, "TELEPORT", [this] { typed.sendCommand (cmdTeleport); });

    heading (2, "OUR WORLD");
    toggle (2, pDoppler);
    row (2, pWidth);

    heading (3, "OUTPUT");
    row (3, pOutput);
    row (3, pCeiling);
    outputSection (3);
    button (3, "RESEED", [this] { typed.reroll(); });

    finish();
}

void PortalEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    labels.add ("MODE");  values.add (fmt (pMode));
    labels.add ("REALM"); values.add (fmt (pRealm));
    Dsp::View v;
    const bool have = typed.copyView (v);
    rightLabel = "WARP";
    rightValue = have ? juce::String ((int) std::lround (v.warp * 100.0f)) + " %" : juce::String ("-");
}
