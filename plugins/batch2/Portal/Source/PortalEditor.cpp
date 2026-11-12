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

    constexpr double kMaxM = 28.0;
}

juce::AudioProcessorEditor* PortalTraits::createEditor (sk::SkProcessorBase& p)
{
    portalPalette();
    return sk::ui::makeEditor<PortalEditor> (static_cast<PortalProcessor&> (p));
}

//==============================================================================
PortalMap::PortalMap (PortalProcessor& p)
    : MapBase (p), typed (p),
      shot (p, "Portal", cmdCross, Dsp::kMaxSeconds, [this] (std::vector<float>& v)
      {
          // the render is always a transition of Your sound (or the built-in drone), by the length, curve and direction set here
          v[(size_t) pMode] = 4.0f; v[(size_t) pSource] = 1.0f; v[(size_t) pStartHost] = 0.0f;
          if (v[(size_t) pTUnit] > 0.5f)   // bars: the host tempo, written down as seconds (the render has no host)
          {
              const double bpm = haveView && view.bpm > 1.0f ? (double) view.bpm : 120.0;
              v[(size_t) pTLen] = (float) juce::jmin (50.0, transitionSeconds (v[(size_t) pTLen], 1, v[(size_t) pTBars], bpm));
              v[(size_t) pTUnit] = 0.0f;
          }
          v[(size_t) pRenderBin] = typed.getOutputMode() == (int) sk::OutMode::binaural ? 1.0f : 0.0f;   // (the file is stereo: headphones render binaural)
      })
{
    crossButton.onClick = [this] { typed.sendCommand (cmdCross); };
    crossButton.setTooltip ("Cross the gate now: in Transition mode this plays the transition (length, curve and direction on the CROSSING page); in the other modes it teleports.");
    addAndMakeVisible (crossButton);
    shot.chip.readyText = "DRAG TRANSITION TO DAW";
    shot.chip.busyText = "OPENING THE GATE...";
    shot.chip.setTooltip ("Drag this onto a track in your DAW: Your sound (or the built-in drone) rendered through the gate with the transition. Right-click to save a copy.");
    addAndMakeVisible (shot.chip);
}

void PortalMap::resized()
{
    // one tidy row along the top: the sound card (left), the scroll to drag out, and CROSS in the corner
    const int cx = getWidth() - 12 - 96;
    crossButton.setBounds (cx, 10, 96, 54);
    shot.chip.setBounds (cx - 8 - 154, 10, 154, 54);
}

// the arena sits under the top row and above the transition strip, so nothing is drawn over it
juce::Rectangle<float> PortalMap::arenaRect() const { return { 12.0f, 72.0f, (float) getWidth() - 24.0f, (float) getHeight() - 72.0f - 62.0f }; }
juce::Rectangle<float> PortalMap::plotRect() const { return { 12.0f, (float) getHeight() - 56.0f, 232.0f, 46.0f }; }

juce::String PortalMap::soundLabel() const { return shot.hasSound() ? shot.soundName() : juce::String ("Built-in drone"); }

// (a gentle curve, so the space near you gets more room)
juce::Point<float> PortalMap::toScreen (double x, double y) const
{
    const auto a = arenaRect();
    const auto c = a.getCentre();
    const float R = juce::jmin (a.getWidth(), a.getHeight()) * 0.5f - 8.0f;
    const double d = std::hypot (x, y);
    if (d < 1.0e-6) return c;
    const float r = R * (float) std::pow (std::min (d, kMaxM * 1.2) / kMaxM, 0.7);
    return { c.x + r * (float) (x / d), c.y - r * (float) (y / d) };
}

juce::Point<double> PortalMap::toWorld (juce::Point<float> p) const
{
    const auto a = arenaRect();
    const auto c = a.getCentre();
    const float R = juce::jmin (a.getWidth(), a.getHeight()) * 0.5f - 8.0f;
    const double dx = p.x - c.x, dy = c.y - p.y, r = std::hypot (dx, dy);
    if (r < 1.0e-6) return { 0.0, 0.0 };
    const double d = kMaxM * std::pow (r / R, 1.0 / 0.7);
    return { dx / r * d, dy / r * d };
}

juce::Point<float> PortalMap::gatePos() const
{
    const double d = param (pGateDist), a = param (pGateDir) * sk::pi / 180.0;
    return toScreen (d * std::sin (a), d * std::cos (a));
}

juce::Point<float> PortalMap::homePos() const
{
    const double d = param (pDist), a = param (pDir) * sk::pi / 180.0;
    return toScreen (d * std::sin (a), d * std::cos (a));
}

bool PortalMap::onPortal (juce::Point<float> p) const
{
    return p.getDistanceFrom (gatePos()) < 30.0f;
}

void PortalMap::tick()
{
    haveView = typed.copyView (view) || haveView;
    shot.poll (view.memVersion);
    if (haveView) shot.pollCaptures (view.captures);
    errorAge += 1.0f / 30.0f;
    // what the render depends on besides the parameters: the host tempo (Bars) and the headphones
    if (haveView)
    {
        const int out = typed.getOutputMode();
        const bool bars = param (pTUnit) > 0.5f;
        if (out != renderedOut || (bars && std::abs (view.bpm - renderedBpm) > 0.01f)) { renderedOut = out; renderedBpm = view.bpm; shot.touch(); }
    }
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
    const auto arena = arenaRect();
    const auto c = arena.getCentre();
    const int realm = juce::jlimit (0, 4, (int) std::lround (param (pRealm)));
    const int mode = juce::jlimit (0, 4, (int) std::lround (param (pMode)));
    const auto col = realmColour (realm);

    for (float m : { 2.0f, 5.0f, 10.0f, 20.0f })
    {
        const float r = toScreen (0.0, m).getDistanceFrom (c);
        dashedRing (g, c, r, 0.16f);
        ringLabel (g, { c.x + r * 0.71f + 3.0f, c.y - r * 0.71f }, juce::String ((int) m) + " m");
    }

    const auto gate = gatePos(), home = homePos();
    const float gateR = 28.0f;

    // Orbit: the ring it spins on; and the way across: home to the gate
    if (std::lround (param (pOrbit)) != 0)
        dashedRing (g, c, toScreen (0.0, param (pDist)).getDistanceFrom (c), 0.5f);
    {
        juce::Path way, dashed;
        way.startNewSubPath (home);
        way.lineTo (gate);
        const float dashes[] = { 4.0f, 5.0f };
        juce::PathStrokeType (1.2f).createDashedStroke (dashed, way, dashes, 2);
        g.setColour (col.withAlpha (mode == 1 || mode >= 2 || param (pCrossing) > 0.5f ? 0.5f : 0.15f));
        g.fillPath (dashed);
    }

    drawPortal (g, gate, gateR, realm, view.warp);
    drawListener (g, c, 0.0f, "YOU");

    // the sound and its trail
    const bool hidden = view.tpState == 2 || (view.trActive && view.trLeg == 1 && mode == 4);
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
        if (s.getDistanceFrom (home) > 9.0f)   // where it would rest: home
        {
            g.setColour (skc::dim);
            g.drawEllipse (home.x - 7.0f, home.y - 7.0f, 14.0f, 14.0f, 1.0f);
            g.drawLine (home.x - 10.0f, home.y, home.x + 10.0f, home.y, 0.8f);
            g.drawLine (home.x, home.y - 10.0f, home.x, home.y + 10.0f, 0.8f);
        }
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
        g.drawText ("ON THE OTHER SIDE", juce::Rectangle<float> (gate.x - 70.0f, gate.y - gateR - 20.0f, 140.0f, 12.0f), juce::Justification::centred, false);
    }

    // the transition: Crossing against time, with a playhead while it runs
    drawTransition (g, plotRect(), col);

    // Crossing: how far across you are, right now
    {
        const float bx = plotRect().getRight() + 16.0f;
        const juce::Rectangle<float> bar (bx, b.getBottom() - 26.0f, b.getRight() - 12.0f - bx, 6.0f);
        const float cx = juce::jlimit (0.0f, 1.0f, haveView ? view.cross : (float) param (pCrossing) / 100.0f);
        g.setColour (skc::border);
        g.fillRoundedRectangle (bar, 3.0f);
        g.setColour (col);
        g.fillRoundedRectangle (bar.withWidth (juce::jmax (6.0f, bar.getWidth() * cx)), 3.0f);
        g.setColour (skc::dim);
        g.setFont (skc::sans (9.0f, true));
        g.drawText ("OUR WORLD", juce::Rectangle<float> (bar.getX(), bar.getY() - 15.0f, 100.0f, 12.0f), juce::Justification::centredLeft, false);
        g.drawText (juce::String (kRealms[realm]).toUpperCase(), juce::Rectangle<float> (bar.getRight() - 100.0f, bar.getY() - 15.0f, 100.0f, 12.0f), juce::Justification::centredRight, false);
        g.drawText (juce::String ((int) std::lround (cx * 100.0f)) + " %", juce::Rectangle<float> (bar.getCentreX() - 30.0f, bar.getY() - 15.0f, 60.0f, 12.0f), juce::Justification::centred, false);
    }

    // the sound card (waveform, drop a file or click), and the recording status when armed
    sk::render::drawSoundCard (g, cardRect(), shot.wave(), shot.soundName(), shot.soundSeconds(), shot.hasSound(), cardHover, dropping, "Built-in drone");
    if (shot.hasSound())
    {
        const auto x = cardRect().removeFromRight (18.0f).removeFromTop (18.0f).reduced (4.0f);
        g.setColour (cardHover ? skc::text : skc::dim);
        g.drawLine (x.getX(), x.getY(), x.getRight(), x.getBottom(), 1.3f);
        g.drawLine (x.getRight(), x.getY(), x.getX(), x.getBottom(), 1.3f);
    }
    if (view.armed || view.recording)
    {
        const float al = 0.5f + 0.5f * std::sin ((float) time * 6.0f);
        const auto cr = cardRect();
        const auto lr = cr.reduced (2.0f).removeFromBottom (18.0f);
        g.setColour (skc::bg);
        g.fillRect (lr);
        g.setColour (skc::rust.withAlpha (0.4f + 0.6f * al));
        g.fillEllipse (lr.getX() + 6.0f, lr.getCentreY() - 4.0f, 8.0f, 8.0f);
        g.setColour (skc::text);
        g.setFont (skc::sans (11.5f, true));
        g.drawText (view.recording ? "RECORDING" : "ARMED: PLAY SOMETHING ON THE TRACK", lr.withTrimmedLeft (20.0f), juce::Justification::centredLeft, false);
        if (view.recording)
        {
            g.setColour (skc::rust.withAlpha (0.8f));
            g.fillRect (cr.getX(), cr.getBottom() + 2.0f, cr.getWidth() * view.recProgress, 2.0f);
        }
    }

    static const char* hints[5] = { "Drag the sound  -  drag the gate  -  automate Crossing", "Loop: the sound swings through the gate and back",
                                    "CROSS pulls it through, holds, throws it back", "Every hit of the input teleports the sound",
                                    "Transition: CROSS plays the curve below" };
    if (errorAge < 4.0f)
        infoBox (g, { cardRect().getX(), cardRect().getBottom() + 6.0f, 300.0f, 22.0f }, error, false);
    else
        infoBox (g, { arena.getX() + 2.0f, arena.getBottom() - 24.0f, 300.0f, 22.0f }, hints[mode], false);
    endClip (g);

    if (dropping)
    {
        g.setColour (skc::alert.withAlpha (0.08f));
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 3.0f);
    }
}

// Crossing against time for the chosen length, curve and direction (what CROSS plays and the drag-out chip renders).
void PortalMap::drawTransition (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour col)
{
    const int mode = juce::jlimit (0, 4, (int) std::lround (param (pMode)));
    const int unit = param (pTUnit) > 0.5f ? 1 : 0;
    const int curve = juce::jlimit (0, 4, (int) std::lround (param (pTCurve)));
    const int dir = juce::jlimit (0, 2, (int) std::lround (param (pTDir)));
    const double bpm = haveView && view.bpm > 1.0f ? (double) view.bpm : 120.0;
    const double lenS = transitionSeconds (param (pTLen), unit, std::round (param (pTBars)), bpm);
    const double holdF = transitionHoldFrac (param (pHold), lenS);
    const bool live = mode == 4;
    const float ia = live ? 1.0f : 0.5f;   // (outside Transition mode it only shows what the drag-out chip renders)

    g.setColour (skc::bg.withAlpha (0.8f));
    g.fillRoundedRectangle (r, 3.0f);
    g.setColour (skc::border);
    g.drawRoundedRectangle (r.reduced (0.5f), 3.0f, 1.0f);

    const auto plot = r.reduced (9.0f, 6.0f).withTrimmedBottom (13.0f);
    const auto xAt = [&] (double u) { return plot.getX() + (float) u * plot.getWidth(); };
    const auto yAt = [&] (double s) { return plot.getBottom() - (float) s * plot.getHeight(); };

    // our world (0) and the far side (1)
    g.setColour (skc::dim.withAlpha (0.35f * ia));
    for (double lv : { 0.0, 1.0 })
        for (float x = plot.getX(); x < plot.getRight(); x += 6.0f)
            g.drawLine (x, yAt (lv), juce::jmin (plot.getRight(), x + 3.0f), yAt (lv), 1.0f);

    juce::Path line, fill;
    constexpr int N = 64;
    for (int i = 0; i <= N; ++i)
    {
        const double u = (double) i / N, s = transitionShape (dir, curve, u, holdF).s;
        const juce::Point<float> pt (xAt (u), yAt (s));
        if (i == 0) { line.startNewSubPath (pt); fill.startNewSubPath (pt.x, plot.getBottom()); fill.lineTo (pt); }
        else { line.lineTo (pt); fill.lineTo (pt); }
    }
    fill.lineTo (xAt (1.0), plot.getBottom());
    fill.closeSubPath();
    g.setColour (col.withAlpha (0.14f * ia));
    g.fillPath (fill);
    g.setColour (col.withAlpha (0.95f * ia));
    g.strokePath (line, juce::PathStrokeType (1.7f, juce::PathStrokeType::curved));

    // the playhead
    if (view.trActive && live)
    {
        const double u = juce::jlimit (0.0, 1.0, (double) view.trU), s = transitionShape (dir, curve, u, holdF).s;
        g.setColour (skc::spark);
        g.fillRect (xAt (u) - 1.0f, plot.getY() - 2.0f, 2.0f, plot.getHeight() + 4.0f);
        glow (g, { xAt (u), yAt (s) }, 10.0f, skc::spark, 0.6f);
        g.fillEllipse (xAt (u) - 3.0f, yAt (s) - 3.0f, 6.0f, 6.0f);
    }

    g.setFont (skc::sans (9.0f, true));
    g.setColour (skc::dim);
    const juce::String lenText = unit == 1 ? juce::String ((int) std::lround (param (pTBars))) + (std::lround (param (pTBars)) == 1 ? " bar  (" : " bars  (") + juce::String (lenS, 1) + " s)"
                                           : juce::String (lenS, 1) + " s";
    const auto lab = r.reduced (9.0f, 0.0f).removeFromBottom (14.0f);
    g.drawText (lenText, lab, juce::Justification::centredLeft, false);
    static const char* dirs[3] = { "TO", "BACK", "THERE AND BACK" };
    g.drawText (juce::String (kCurves[curve]).toUpperCase() + "  -  " + dirs[dir], lab, juce::Justification::centredRight, false);
}

void PortalMap::mouseDown (const juce::MouseEvent& e)
{
    if (cardRect().contains (e.position))
    {
        const auto x = cardRect().removeFromRight (18.0f).removeFromTop (18.0f);
        if (shot.hasSound() && x.contains (e.position)) forget();
        else browse();
        return;
    }
    if (! arenaRect().contains (e.position)) return;
    if (onPortal (e.position))
    {
        dragging = dragGate;
        dragBegin (pGateDist, pGateDir);
    }
    else
    {
        dragging = dragSource;
        dragBegin (pDist, pDir);
    }
    mouseDrag (e);
}

void PortalMap::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging == dragNone) return;
    const auto w = toWorld (e.position);
    const float d = (float) std::hypot (w.x, w.y), a = (float) (std::atan2 (w.x, w.y) * 180.0 / sk::pi);
    if (dragging == dragGate) { dragSet (pGateDist, d); dragSet (pGateDir, a); }
    else                      { dragSet (pDist, d); dragSet (pDir, a); }
}

void PortalMap::mouseUp (const juce::MouseEvent&) { if (dragging != dragNone) dragEnd(); dragging = dragNone; }

void PortalMap::mouseMove (const juce::MouseEvent& e)
{
    const bool h = cardRect().contains (e.position);
    if (h != cardHover) { cardHover = h; repaint(); }
    setMouseCursor (h ? juce::MouseCursor::PointingHandCursor
                      : (! arenaRect().contains (e.position) ? juce::MouseCursor::NormalCursor
                         : (onPortal (e.position) ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::CrosshairCursor)));
}

void PortalMap::mouseExit (const juce::MouseEvent&) { cardHover = false; repaint(); }

//==============================================================================
void PortalMap::browse()
{
    shot.browse ([safe = juce::Component::SafePointer<PortalMap> (this)] (const juce::String& err)
    {
        if (safe != nullptr && err.isNotEmpty()) safe->showError (err);
    });
}

void PortalMap::forget() { shot.forget(); repaint(); }

bool PortalMap::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files) if (sk::render::isAudioFile (f)) return true;
    return false;
}

void PortalMap::filesDropped (const juce::StringArray& files, int, int)
{
    dropping = false;
    for (auto& f : files)
        if (sk::render::isAudioFile (f))
        {
            juce::String err;
            if (! shot.load (juce::File (f), err)) showError (err);
            break;
        }
    repaint();
}

void PortalMap::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! arenaRect().contains (e.position)) return;
    if (onPortal (e.position)) resetParams ({ pGateDist, pGateDir });
    else resetParams ({ pDist, pDir });
}

//==============================================================================
PortalEditor::PortalEditor (PortalProcessor& p)
    : Editor (p, { "Por", "tal", "cross from our world into another",
                   "PORTAL", "SPATIAL PANNER", { "CROSSING", "PORTAL", "WORLD", "SOUND", "OUTPUT" }, sk::ui::Emblem::portal, 2, "BOOK II", 2 }),
      typed (p), map (p)
{
    setMap (map);

    knob (pCrossing);
    knob (pWarp);
    knob (pHeight);
    knob (pRoom, "Room");
    knob (pRate, "Loop");

    // ---- CROSSING: what moves it, and the transition ----
    heading (0, "MODE");
    choices (0, pMode, 2);
    heading (0, "THE TRANSITION");
    lenRow = row (0, pTLen, "Length");
    choices (0, pTUnit, 2);
    barsRow = row (0, pTBars);
    choices (0, pTCurve, 3);
    choices (0, pTDir, 2);
    holdRow = row (0, pHold, "Hold (Time Inside)");
    toggle (0, pStartHost);
    auto* crossBtn = button (0, "CROSS", [this] { typed.sendCommand (cmdCross); });
    crossBtn->setTooltip ("Cross the gate now: in Transition mode this plays the transition; in the other modes it teleports.");

    heading (1, "REALM");
    choices (1, pRealm, 3);
    heading (1, "THE SOUND");
    row (1, pDir);
    row (1, pDist);
    row (1, pHeight);
    heading (1, "THE GATE");
    row (1, pGateDir);
    row (1, pGateDist);
    heading (1, "MOTION");
    row (1, pOrbit);
    rateRow = row (1, pRate);
    choices (1, pSync, 3);

    heading (2, "OUR WORLD");
    toggle (2, pDoppler);
    row (2, pWidth);
    heading (2, "THE WORMHOLE");
    row (2, pWorm);
    row (2, pExitDir);
    row (2, pExitDist);
    heading (2, "THE CROSSING");
    row (2, pPull);
    row (2, pRise);

    // ---- SOUND: what goes through the gate, and the sound of your own ----
    heading (3, "WHAT CROSSES");
    choices (3, pSource, 2);
    toggle (3, pSoundLoop);
    heading (3, "YOUR SOUND");
    button (3, "LOAD SOUND...", [this] { map.browse(); });
    armPageButton = button (3, "ARM: RECORD FROM THE TRACK", [this] { typed.sendCommand (cmdArm); });
    armPageButton->setTooltip ("Arm, then play something on the track: it is recorded as your sound and crosses. Click again to cancel.");
    button (3, "USE THE BUILT-IN DRONE", [this] { map.forget(); });

    heading (4, "OUTPUT");
    row (4, pOutput);
    row (4, pCeiling);
    outputSection (4);
    button (4, "RESEED", [this] { typed.reroll(); });

    finish();
}

void PortalEditor::tick()
{
    const long mode = std::lround (proc.getParam (pMode));
    const bool bars = proc.getParam (pTUnit) > 0.5f;
    const long dir = std::lround (proc.getParam (pTDir));
    if (rateRow != nullptr) rateRow->setDimmed (mode != 1 && std::lround (proc.getParam (pOrbit)) == 0, "needs Orbit or Loop");
    if (lenRow != nullptr) lenRow->setDimmed (bars, "Length Unit is Bars");
    if (barsRow != nullptr) barsRow->setDimmed (! bars, "Length Unit is Seconds");
    if (holdRow != nullptr) holdRow->setDimmed (mode == 4 ? dir != 2 : mode < 2, mode == 4 ? "There and back only" : "needs Teleport or Transition");
    const int st = map.armState();
    if (st != lastArm && armPageButton != nullptr)
    {
        lastArm = st;
        armPageButton->setButtonText (st == 2 ? "RECORDING..." : (st == 1 ? "ARMED... CLICK TO CANCEL" : "ARM: RECORD FROM THE TRACK"));
        armPageButton->setToggleState (st != 0, juce::dontSendNotification);
    }
}

void PortalEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    labels.add ("MODE");  values.add (fmt (pMode));
    labels.add ("REALM"); values.add (fmt (pRealm));
    labels.add ("SOUND"); values.add (map.soundLabel().substring (0, 14));
    Dsp::View v;
    const bool have = typed.copyView (v);
    rightLabel = "CROSSING";
    rightValue = have ? juce::String ((int) std::lround (v.cross * 100.0f)) + " %" : juce::String ("-");
}
