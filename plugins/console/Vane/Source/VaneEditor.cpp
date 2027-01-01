#include "VaneEditor.h"
#include "VaneAssets.h"
#include "VanePass.h"
#include "VaneCurve.h"
#include "VaneWords.h"
#include <algorithm>
#include <cmath>

using namespace vne;
using namespace sk::con;

//==============================================================================
juce::AudioProcessorEditor* VaneTraits::createEditor (sk::SkProcessorBase& p)
{
    sk::con::crt = true;                                                            // the CRT look on the screens in the dark skin
    setColours (juce::Colour (0xffa8e6c0), juce::Colour (0xff4fc08a), juce::Colour (0xff121a16), juce::Colour (0xffe4f0e8), juce::Colour (0xff7f9a8c));
    skc::grimoireAccent() = { juce::Colour (0xffa8e6c0), juce::Colour (0xffe0f8ea), juce::Colour (0xffd8d2c4), juce::Colour (0xff7fd6a4) };
    auto content = std::make_unique<VaneConsole> (static_cast<VaneProcessor&> (p));
    return new sk::ui::ScaledEditor (p, std::move (content), VaneConsole::kW, VaneConsole::kH, 0.7f);
}

//==============================================================================
// the mouse over the room: drag a dot up (brighter) or down (darker), double-click to reset, wheel to step.
// Anywhere else in the room: drag the Orbit's bright spot round by hand (it holds there: Orbit Hold), double-click an empty place to let it turn again.
class VaneConsole::Hit : public juce::Component
{
public:
    Hit (VaneConsole& o, sk::SkProcessorBase& p, bool smallRoom = false) : owner (o), proc (p), compact (smallRoom) { setMouseCursor (juce::MouseCursor::CrosshairCursor); }
    void mouseMove (const juce::MouseEvent& e) override { setMouseCursor (pick (e.position) >= 0 ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::CrosshairCursor); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        slot = pick (e.position); spin = false;
        if (slot < 0) { spin = grab (e.position, true); return; }
        prm = proc.state->getParameter (proc.info (pS0 + slot).id);
        if (prm == nullptr) return;
        start = proc.getParam (pS0 + slot); prm->beginChangeGesture();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (spin) { grab (e.position, false); return; }
        if (slot < 0 || prm == nullptr) return;
        const float v = juce::jlimit (-4.0f, 4.0f, start - (float) e.getDistanceFromDragStartY() / (e.mods.isShiftDown() ? 400.0f : 40.0f));
        prm->setValueNotifyingHost (prm->convertTo0to1 (v));
    }
    void mouseUp (const juce::MouseEvent&) override { if (slot >= 0 && prm != nullptr) prm->endChangeGesture(); slot = -1; prm = nullptr; spin = false; }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int s = pick (e.position);
        if (s < 0) { proc.setParamFromUi (pOrbHold, 0.0f); return; }
        if (auto* q = proc.state->getParameter (proc.info (pS0 + s).id)) { q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 (0.0f)); q->endChangeGesture(); }
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        const int s = pick (e.position);
        if (s < 0 || w.deltaY == 0.0f) return;
        if (auto* q = proc.state->getParameter (proc.info (pS0 + s).id))
        {
            q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 (juce::jlimit (-4.0f, 4.0f, proc.getParam (pS0 + s) + (w.deltaY > 0 ? 0.1f : -0.1f)))); q->endChangeGesture();
        }
    }
private:
    // put the Orbit's bright spot at the mouse's angle (Orbit Hold on; with Orbit at 0 the Orbit is opened to 2 octaves so it can be heard)
    bool grab (juce::Point<float> p, bool first)
    {
        const auto c = owner.roomCentre (getLocalBounds().toFloat().reduced (1.5f), compact);
        const float dx = p.x - c.x, dy = p.y - c.y;
        if (dx * dx + dy * dy < 100.0f) return first ? false : spin;
        if (first && proc.getParam (pOrbit) < 0.01f) proc.setParamFromUi (pOrbit, 2.0f);
        proc.setParamFromUi (pOrbHold, 1.0f);
        proc.setParamFromUi (pOrbAngle, std::round (std::atan2 (dx, -dy) * 57.29577951308232f));
        return true;
    }
    int pick (juce::Point<float> p) const
    {
        int best = -1; float bd = 22.0f;
        const auto r = getLocalBounds().toFloat().reduced (1.5f);
        for (int k = 0; k < 8; ++k)
        {
            const float d = p.getDistanceFrom (owner.speakerAt (r, k, compact));
            if (d < bd) { bd = d; best = k; }
        }
        return best;
    }
    VaneConsole& owner;
    sk::SkProcessorBase& proc;
    juce::RangedAudioParameter* prm = nullptr;
    bool compact = false, spin = false;
    int slot = -1;
    float start = 0.0f;
};

//==============================================================================
bool VaneConsole::active (int slot) const { return ! haveView || slot < view.slots; }

juce::Point<float> VaneConsole::roomCentre (juce::Rectangle<float> r, bool compact) const { (void) compact; return r.getCentre(); }
float VaneConsole::roomRadius (juce::Rectangle<float> r, bool compact) const { return std::min (r.getWidth() * 0.43f, r.getHeight() * (compact ? 0.25f : 0.35f)); }

juce::Point<float> VaneConsole::speakerAt (juce::Rectangle<float> r, int slot, bool compact) const
{
    const auto c = r.getCentre(); const float R = roomRadius (r, compact);
    const int slots = haveView && view.slots >= 6 ? view.slots : 8;                    // a stereo or mono track still shows the whole 7.1 room (BIN makes it audible)
    if (slot == 3) return { c.x + R * 0.0f, c.y - R * 0.40f };                       // the sub sits between the listener and the front
    const double a = Dsp::angleOf (slot, slots);
    return { c.x + R * (float) std::sin (a), c.y - R * (float) std::cos (a) };
}

void VaneConsole::drawRoom (juce::Graphics& g, juce::Rectangle<float> r, bool compact)
{
    const auto c = r.getCentre(); const float R = roomRadius (r, compact);
    g.setColour (kText); g.setFont (mono (11.0f));
    g.drawText (">> THE ROOM . " + juce::String (haveView ? (view.slots >= 8 ? "7.1" : view.slots >= 6 ? "5.1" : view.slots == 2 ? "STEREO" : "MONO") : "7.1"),
                r.withHeight (26.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    g.setColour (kTextDim); g.setFont (mono (9.0f));
    // what the mouse does, and how to hear the other speakers, in the corners the circle leaves free
    const bool narrow = r.getWidth() < 400.0f, tone = juce::roundToInt (typed.getParam (pKind)) < 2 && juce::roundToInt (typed.getParam (pMode)) == 0;   // (see drawWords)
    if (narrow) g.drawText (tone ? "DRAG A SPEAKER UP TO MAKE IT BRIGHTER" : "DRAG A SPEAKER UP OR DOWN TO MOVE IT", r.withTrimmedTop (r.getHeight() - 20.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    else
    {
        const auto foot = r.withTrimmedTop (r.getHeight() - 48.0f).withTrimmedBottom (6.0f).reduced (12.0f, 0.0f);
        g.drawFittedText (tone ? "DRAG A SPEAKER UP: BRIGHTER.\nDOWN: DARKER." : "DRAG A SPEAKER UP: HIGHER.\nDOWN: LOWER.", foot.withWidth (190.0f).toNearestInt(), juce::Justification::bottomLeft, 2);
        g.drawFittedText ("DRAG THE ROOM TO PUT\nA BRIGHT SPOT THERE.", foot.withTrimmedLeft (foot.getWidth() - 190.0f).toNearestInt(), juce::Justification::bottomRight, 2);
    }
    if (haveView && view.slots <= 2 && ! typed.getBinaural())
    {
        g.setColour (kTextDim.withAlpha (0.8f));
        if (narrow) g.drawText ("MON PLAYS ALL 8", r.withHeight (26.0f).reduced (12.0f, 0.0f), juce::Justification::centredRight, false);
        else g.drawFittedText (view.slots == 2 ? "THIS TRACK HAS TWO SPEAKERS.\nMON LETS YOU HEAR ALL EIGHT." : "THIS TRACK HAS ONE SPEAKER.\nMON LETS YOU HEAR ALL EIGHT.", r.withTrimmedTop (28.0f).withHeight (26.0f).reduced (12.0f, 0.0f).toNearestInt(), juce::Justification::topLeft, 2);
    }
    // rings and the front mark
    for (float f : { 0.5f, 1.0f }) { g.setColour (kTextDim.withAlpha (0.22f)); g.drawEllipse (c.x - R * f, c.y - R * f, R * 2.0f * f, R * 2.0f * f, 1.0f); }
    if (! compact) { g.setColour (kTextDim.withAlpha (0.5f)); g.drawText ("FRONT", juce::Rectangle<float> (c.x - 30.0f, c.y - R - 24.0f, 60.0f, 12.0f), juce::Justification::centred, false); }
    // the bright spot of the Orbit
    const bool held = typed.getParam (pOrbHold) > 0.5f;
    if (haveView && (typed.getParam (pOrbit) > 0.01f || held))
    {
        const double a = held ? (double) typed.getParam (pOrbAngle) * 0.017453292519943295 : (double) view.spot;
        const juce::Point<float> tip (c.x + R * 1.12f * (float) std::sin (a), c.y - R * 1.12f * (float) std::cos (a));
        juce::Path wedge; wedge.startNewSubPath (c);
        for (int i = -6; i <= 6; ++i) { const double b = a + i * 0.06; wedge.lineTo (c.x + R * 1.05f * (float) std::sin (b), c.y - R * 1.05f * (float) std::cos (b)); }
        wedge.closeSubPath();
        g.setColour (sk::slate::ember.withAlpha (dark ? 0.16f : 0.0f)); g.fillPath (wedge);
        g.setColour ((dark ? sk::slate::emberHi : kLit).withAlpha (0.45f)); g.drawLine (c.x, c.y, tip.x, tip.y, 1.0f);
        sk::slate::halo (g, tip, 10.0f, dark ? sk::slate::glow : kLit, typed.getParam (pOrbit) > 0.01f ? 0.7f : 0.3f);
        if (held) { g.setColour ((dark ? sk::slate::emberHi : kLit).withAlpha (0.9f)); g.drawEllipse (tip.x - 6.0f, tip.y - 6.0f, 12.0f, 12.0f, 1.2f); }
    }
    g.setColour (kText.withAlpha (0.8f)); g.fillEllipse (c.x - 3.0f, c.y - 3.0f, 6.0f, 6.0f);                          // the listener
    static const char* const nm[8] = { "L", "R", "C", "LFE", "Ls", "Rs", "Lsr", "Rsr" };                       // the names the meters and the exported files use
    for (int k = 0; k < 8; ++k)
    {
        const bool on = active (k) && ! isIdle (pS0 + k);                                  // greyed: dragging it would change nothing
        const auto p = speakerAt (r, k, compact);
        const float lv = haveView ? juce::jlimit (0.0f, 1.0f, (20.0f * std::log10 (std::max (view.level[(size_t) k], 1.0e-4f)) + 54.0f) / 54.0f) : 0.0f;
        const double hz = haveView ? view.cutHz[(size_t) k] : (double) typed.getParam (pCut);
        const float pos = (float) juce::jlimit (0.0, 1.0, sk::Meridian::normOf (hz));
        const auto col = dark ? sk::slate::emberHi : kLit;
        const float al = on ? 1.0f : 0.4f;
        // the dot's gauge: where its cutoff is between 80 Hz and 20 kHz
        juce::Path track; track.addCentredArc (p.x, p.y, 13.0f, 13.0f, 0.0f, juce::degreesToRadians (-135.0f), juce::degreesToRadians (135.0f), true);
        g.setColour (kTextDim.withAlpha (0.35f * al)); g.strokePath (track, juce::PathStrokeType (2.0f));
        if (pos > 0.01f)
        {
            juce::Path arc; arc.addCentredArc (p.x, p.y, 13.0f, 13.0f, 0.0f, juce::degreesToRadians (-135.0f), juce::degreesToRadians (-135.0f + 270.0f * pos), true);
            g.setColour (col.withAlpha (0.95f * al)); g.strokePath (arc, juce::PathStrokeType (2.4f));
        }
        if (on && lv > 0.05f) sk::slate::halo (g, p, 16.0f, col, 0.55f * lv);
        g.setColour (juce::Colour (0xff0a0d0c)); g.fillEllipse (p.x - 7.0f, p.y - 7.0f, 14.0f, 14.0f);
        g.setColour (col.withAlpha ((0.35f + 0.65f * lv) * al)); g.fillEllipse (p.x - 5.0f, p.y - 5.0f, 10.0f, 10.0f);
        g.setColour (kText.withAlpha (0.85f * al)); g.setFont (mono (9.0f));
        g.drawText (nm[k], juce::Rectangle<float> (p.x - 18.0f, p.y + 15.0f, 36.0f, 11.0f), juce::Justification::centred, false);
        if (active (k) && ! compact)
        {
            const juce::String t = juce::roundToInt (typed.getParam (pKind)) == 3 ? juce::String (vowelAt (hz)) : hz >= 1000.0 ? juce::String (hz / 1000.0, hz >= 10000.0 ? 1 : 2) + "K" : juce::String (juce::roundToInt ((float) hz));
            g.setColour (kTextDim.withAlpha (0.9f)); g.setFont (mono (8.5f, false));
            g.drawText (t, juce::Rectangle<float> (p.x - 22.0f, p.y + 25.0f, 44.0f, 10.0f), juce::Justification::centred, false);
        }
    }
    if (dark) sk::slate::cracks (g, r);
}

// The mouse on the filter's shape (1.29.0): left and right sets the cutoff to the pitch under the mouse, up and down turns the resonance
class VaneConsole::ShapeDrag : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit ShapeDrag (VaneConsole& o) : owner (o)
    {
        setMouseCursor (juce::MouseCursor::UpDownLeftRightResizeCursor);
        setTooltip ("Drag on the picture: left and right moves the cutoff, up and down the resonance. Double-click puts both back.");
    }
    ~ShapeDrag() override { end(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) return;
        end();
        cut = owner.typed.state->getParameter (owner.typed.info (pCut).id); reso = owner.typed.state->getParameter (owner.typed.info (pReso).id);
        if (cut == nullptr || reso == nullptr) { cut = reso = nullptr; return; }
        cut->beginChangeGesture(); reso->beginChangeGesture();
        from = reso->getValue(); move (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override { move (e); }
    void mouseUp (const juce::MouseEvent&) override { end(); }
    void mouseDoubleClick (const juce::MouseEvent&) override { for (int i : { (int) pCut, (int) pReso }) owner.typed.setParamFromUi (i, owner.typed.info (i).def); }
private:
    void move (const juce::MouseEvent& e)
    {
        if (cut == nullptr) return;
        const float w = (float) getWidth() - 23.0f;                          // the curve runs from 30 Hz to 20 kHz, 11.5 in from each side (drawShape)
        const float hz = 30.0f * std::pow (20000.0f / 30.0f, juce::jlimit (0.0f, 1.0f, (e.position.x - 11.5f) / juce::jmax (1.0f, w)));
        const auto& info = owner.typed.info (pCut);
        cut->setValueNotifyingHost (cut->convertTo0to1 (juce::jlimit (info.lo, info.hi, hz)));
        reso->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, from - (float) e.getDistanceFromDragStartY() / 120.0f));
    }
    void end() { if (cut != nullptr) { cut->endChangeGesture(); reso->endChangeGesture(); } cut = reso = nullptr; }
    VaneConsole& owner; juce::RangedAudioParameter* cut = nullptr; juce::RangedAudioParameter* reso = nullptr; float from = 0.0f;
};

// the filter's shape (1.28.0): how loud each pitch comes through. Bright: the Cutoff dial; faint: where each speaker's filter is now
void VaneConsole::drawShape (juce::Graphics& g, juce::Rectangle<float> r)
{
    const int kd = juce::jlimit (0, 3, juce::roundToInt (typed.getParam (pKind))), md = juce::jlimit (0, 3, juce::roundToInt (typed.getParam (pMode)));
    const double cut = typed.getParam (pCut), reso = typed.getParam (pReso) * 0.01, phase = typed.getParam (pPhase) * 0.01;
    const double sr = typed.getSampleRate() > 1000.0 ? typed.getSampleRate() : 48000.0;
    const auto lit = dark ? sk::slate::emberHi : kLit;
    g.setColour (kTextDim); g.setFont (mono (9.5f));
    g.drawText (">> " + juce::String (modeWord (kd, md).big) + " . " + (kd == 3 ? juce::String (vowelAt (cut)) : juce::String (juce::roundToInt ((float) cut)) + " HZ"),
                r.withTrimmedLeft (10.0f).withHeight (20.0f), juce::Justification::centredLeft, false);
    const auto a = r.reduced (10.0f, 0.0f).withTrimmedTop (24.0f).withTrimmedBottom (16.0f);
    const float lo = 30.0f, hi = 20000.0f, top = 24.0f, floorDb = -36.0f;
    auto X = [&] (float f) { return a.getX() + a.getWidth() * std::log (f / lo) / std::log (hi / lo); };
    auto Y = [&] (float db) { return a.getY() + a.getHeight() * (top - db) / (top - floorDb); };
    g.setColour (kTextDim.withAlpha (0.35f)); g.fillRect (a.getX(), Y (0.0f), a.getWidth(), 1.0f);            // 0 dB: as loud as it went in
    g.setFont (mono (8.0f));
    for (float f : { 100.0f, 1000.0f, 10000.0f })
    {
        g.setColour (kTextDim.withAlpha (0.2f)); g.fillRect (X (f), a.getY(), 1.0f, a.getHeight());
        g.setColour (kTextDim.withAlpha (0.8f));
        g.drawText (f >= 1000.0f ? juce::String (juce::roundToInt (f / 1000.0f)) + "K" : juce::String (juce::roundToInt (f)),
                    juce::Rectangle<float> (X (f) - 16.0f, a.getBottom() + 2.0f, 32.0f, 10.0f), juce::Justification::centred, false);
    }
    const juce::Graphics::ScopedSaveState keep (g);
    g.reduceClipRegion (a.toNearestInt());                                                                  // a slope leaves the picture: it does not run along the floor
    auto curve = [&] (double hz)
    {
        juce::Path p;
        const int n = juce::jmax (2, juce::roundToInt (a.getWidth()));
        for (int i = 0; i <= n; ++i)
        {
            const float f = lo * std::pow (hi / lo, (float) i / (float) n);
            const float db = 20.0f * std::log10 ((float) std::max (1.0e-4, filterGain (kd, md, hz, reso, phase, f, sr)));
            if (i == 0) p.startNewSubPath (a.getX(), Y (db)); else p.lineTo (a.getX() + a.getWidth() * (float) i / (float) n, Y (db));
        }
        return p;
    };
    for (int k = 0; haveView && k < juce::jmin (view.slots, 8); ++k)
        if (k != 3 && std::abs (std::log2 (std::max (20.0, (double) view.cutHz[(size_t) k]) / cut)) > 0.05)
        { g.setColour (lit.withAlpha (0.3f)); g.strokePath (curve (view.cutHz[(size_t) k]), juce::PathStrokeType (1.0f)); }
    g.setColour (lit.withAlpha (0.95f)); g.strokePath (curve (cut), juce::PathStrokeType (1.8f));
}

// what the filter is doing, in a few plain sentences (1.28.0; it was the filter's number in a hexagon, the same news as the cell above)
void VaneConsole::drawWords (juce::Graphics& g, juce::Rectangle<float> r)
{
    const int kd = juce::jlimit (0, 3, juce::roundToInt (typed.getParam (pKind))), md = juce::jlimit (0, 3, juce::roundToInt (typed.getParam (pMode)));
    g.setColour (kTextDim); g.setFont (mono (9.5f));
    g.drawText (">> NOW", r.withTrimmedLeft (10.0f).withHeight (20.0f), juce::Justification::centredLeft, false);
    static const char* const pass[4] = { "Keeps the lows, dulls the highs.", "Keeps the highs, thins the lows.", "Keeps one band.", "Takes one band out." };
    juce::String t = kd == 2 ? "Rings at the pitch." : kd == 3 ? "Sings the vowel " + juce::String (vowelAt (typed.getParam (pCut))) + "." : juce::String (pass[md]);
    // where it differs from speaker to speaker: the Orbit first (it moves), then the larger of the two tilts
    const int n = haveView ? view.slots : 2; const bool pair = typed.getParam (pStereo) > 0.5f;
    const float fb = pair ? 0.0f : typed.getParam (pFrontBack), lr = isIdle (pLeftRight) ? 0.0f : typed.getParam (pLeftRight);
    bool own = false; for (int k = 0; k < 8; ++k) own = own || (! isIdle (pS0 + k) && std::abs (typed.getParam (pS0 + k)) > 0.04f);
    const bool tone = kd < 2 && md == 0;                                            // a low-pass is brighter or darker; the others only sit higher or lower
    const juce::String down (tone ? "Darker" : "Lower"), up (tone ? "Brighter" : "Higher");
    juce::String where;
    if (typed.getParam (pOrbit) > 0.005f) where = typed.getParam (pOrbHold) > 0.5f ? "The bright spot stands still." : "A bright spot moves round you.";
    else if (std::abs (fb) >= std::abs (lr) && std::abs (fb) > 0.04f) where = n < 6 ? juce::String ("No rear speakers here: Front/Back moves every side.") : (fb < 0.0f ? down : up) + " behind you.";
    else if (std::abs (lr) > 0.04f) where = down + (lr < 0.0f ? " on the right." : " on the left.");
    else where = own ? "Each speaker has its own setting." : n == 1 ? juce::String() : juce::String ("The same in every speaker. Turn up ORBIT and it moves.");
    g.setColour (kText); g.setFont (mono (9.0f, false));
    g.drawFittedText (t + (where.isNotEmpty() ? "\n\n" + where : juce::String()), r.reduced (9.0f, 0.0f).withTrimmedTop (22.0f).withTrimmedBottom (6.0f).toNearestInt(), juce::Justification::topLeft, 9, 1.0f);
    if (wordScreen != nullptr) eyeIn (g, *wordScreen, { r.getRight() - 20.0f, r.getY() + 15.0f }, 24.0f);
}

//==============================================================================
// page 2
void VaneConsole::drawCutoffs (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto lit = dark ? sk::slate::emberHi : kLit;
    g.setColour (kTextDim); g.setFont (mono (9.5f));
    g.drawText (">> CUTOFF OF EACH SPEAKER NOW", r.withTrimmedLeft (10.0f).withHeight (18.0f), juce::Justification::centredLeft, false);
    const int slots = haveView ? view.slots : 2;
    const auto a = r.reduced (14.0f, 26.0f).withTrimmedBottom (14.0f);
    auto Y = [&] (float hz) { return a.getBottom() - a.getHeight() * juce::jlimit (0.0f, 1.0f, std::log (std::max (hz, 40.0f) / 40.0f) / std::log (20000.0f / 40.0f)); };
    for (float f : { 100.0f, 1000.0f, 10000.0f })
    {
        g.setColour (kTextDim.withAlpha (0.2f)); g.fillRect (a.getX(), Y (f), a.getWidth(), 1.0f);
        g.setColour (kTextDim.withAlpha (0.8f)); g.setFont (mono (8.0f)); g.drawText (f >= 1000.0f ? juce::String ((int) (f / 1000.0f)) + "k" : juce::String ((int) f), juce::Rectangle<float> (a.getX() - 12.0f, Y (f) - 10.0f, 24.0f, 9.0f), juce::Justification::centredLeft, false);
    }
    const int n = std::max (1, slots); const float cw = a.getWidth() / (float) n;
    static const char* nm[8] = { "L", "R", "C", "LFE", "Ls", "Rs", "Lsr", "Rsr" };
    for (int k = 0; k < n; ++k)
    {
        const float hz = haveView ? view.cutHz[(size_t) k] : 1200.0f, lv = haveView ? view.level[(size_t) k] : 0.0f;
        const float x = a.getX() + cw * ((float) k + 0.5f), bw = std::min (34.0f, cw * 0.6f), top = Y (hz);
        g.setColour (kTextDim.withAlpha (0.12f)); g.fillRect (x - bw * 0.5f, a.getY(), bw, a.getHeight());
        g.setColour (lit.withAlpha (0.35f + 0.5f * juce::jlimit (0.0f, 1.0f, lv * 2.0f))); g.fillRect (x - bw * 0.5f, top, bw, a.getBottom() - top);
        g.setColour (kText); g.setFont (mono (8.5f)); g.drawText (nm[k], juce::Rectangle<float> (x - 20.0f, a.getBottom() + 1.0f, 40.0f, 12.0f), juce::Justification::centred, false);
        g.drawText (juce::String (juce::roundToInt (hz)), juce::Rectangle<float> (x - 22.0f, top - 11.0f, 44.0f, 10.0f), juce::Justification::centred, false);
    }
}

void VaneConsole::drawPath (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto lit = dark ? sk::slate::emberHi : kLit;
    const int path = juce::jlimit (0, 3, juce::roundToInt (typed.getParam (pPath)));
    g.setColour (kTextDim); g.setFont (mono (9.0f));
    g.drawText (">> " + juce::String (kPathNames[path]).toUpperCase(), r.withTrimmedLeft (8.0f).withHeight (16.0f), juce::Justification::centredLeft, false);
    const auto c = r.getCentre().translated (0.0f, 8.0f); const float R = std::min (r.getWidth(), r.getHeight() - 20.0f) * 0.5f - 8.0f;
    g.setColour (kTextDim.withAlpha (0.25f)); g.drawEllipse (c.x - R, c.y - R, R * 2, R * 2, 1.0f); g.drawEllipse (c.x - R * 0.5f, c.y - R * 0.5f, R, R, 1.0f);
    if (isIdle (pPath))
    {
        g.setColour (kText); g.setFont (mono (9.0f, false));
        g.drawFittedText ("The Orbit is off. Turn up ORBIT on MAIN to use this.", r.reduced (14.0f, 0.0f).withTrimmedTop (18.0f).toNearestInt(), juce::Justification::centred, 5, 1.0f);
        return;
    }
    // the brightness of the room at each angle, for the phase now: cos (a - phase) and the others
    const float ph = haveView ? view.orbit : 0.0f, sp = typed.getParam (pPhaseSpread) * 0.01f;
    juce::Path p;
    for (int i = 0; i <= 90; ++i)
    {
        const float a = (float) i / 90.0f * juce::MathConstants<float>::twoPi - juce::MathConstants<float>::pi, q = ph + sp * a;
        float v = path == 1 ? std::cos (2.0f * (a - q)) : (path == 2 && typed.getParam (pOrbHold) < 0.5f ? std::cos (a - 1.2f * std::sin (q)) : std::cos (a - q));
        if (path == 3) v = std::cos (a - (haveView ? view.spot : 0.0f));
        const float rr = R * (0.55f + 0.4f * v), x = c.x + std::sin (a) * rr, y = c.y - std::cos (a) * rr;
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    p.closeSubPath(); g.setColour (lit.withAlpha (0.8f)); g.strokePath (p, juce::PathStrokeType (1.6f));
    g.setColour (kText); g.fillEllipse (c.x - 3.0f, c.y - 3.0f, 6.0f, 6.0f);
}

void VaneConsole::drawFollow (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto lit = dark ? sk::slate::emberHi : kLit;
    g.setColour (kTextDim); g.setFont (mono (9.5f));
    const float amt = typed.getParam (pFolAmt);
    g.drawText (">> INPUT LEVEL TO CUTOFF  " + juce::String (amt, 2) + " OCT", r.withTrimmedLeft (10.0f).withHeight (18.0f), juce::Justification::centredLeft, false);
    const auto a = r.reduced (14.0f, 26.0f).withTrimmedBottom (6.0f);
    const float lv = haveView ? view.env : 0.0f;
    g.setColour (kTextDim.withAlpha (0.2f)); g.fillRect (a.getX(), a.getBottom() - 0.5f, a.getWidth(), 1.0f);
    const float w = a.getWidth() * 0.4f;
    g.setColour (kTextDim.withAlpha (0.7f)); g.fillRect (a.getX() + 10.0f, a.getBottom() - a.getHeight() * lv, w, a.getHeight() * lv);
    if (isIdle (pFolAtk))                                                            // nothing to shift: say why
    {
        g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawText ("INPUT", juce::Rectangle<float> (a.getX() + 10.0f, a.getY(), 60.0f, 10.0f), juce::Justification::centredLeft, false);
        g.setColour (kText); g.setFont (mono (9.0f, false));
        g.drawFittedText (isIdle (pFolAmt) ? "It moves the rear speakers only, and this track has none." : "Turn up Follow Amount, and a louder sound moves the cutoff.",
                          juce::Rectangle<float> (a.getX() + w + 24.0f, a.getY(), a.getRight() - a.getX() - w - 24.0f, a.getHeight()).toNearestInt(), juce::Justification::centredLeft, 6, 1.0f);
        return;
    }
    const float sh = juce::jlimit (-1.0f, 1.0f, amt * lv / 4.0f);
    g.setColour (lit.withAlpha (0.85f)); g.fillRect (a.getX() + w + 40.0f, a.getCentreY() - a.getHeight() * 0.5f * sh, w, std::max (1.5f, a.getHeight() * 0.5f * std::abs (sh)));
    g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawText ("INPUT", juce::Rectangle<float> (a.getX() + 10.0f, a.getY(), 60.0f, 10.0f), juce::Justification::centredLeft, false);
    g.drawText ("CUTOFF SHIFT", juce::Rectangle<float> (a.getX() + w + 40.0f, a.getY(), 100.0f, 10.0f), juce::Justification::centredLeft, false);
}

sk::con::Key* VaneConsole::cycleKey (int param, juce::Rectangle<int> b)
{
    auto* k = key ({}, b, 9.5f, [] { return false; }, [this, param] { sk::slate::pickChoice (typed, param, cycles); }, typed.paramHelp (param) + (typed.info (param).numChoices > 2 ? " Click to choose." : " Click to change."));
    cycles.push_back ({ k, param }); markChoice (k, param); return k;
}

// a choice cell that speaks plainly: big words on it, the sound engineer's name under them, and a full line for each in the menu
void VaneConsole::wordCell (juce::Rectangle<int> r, int param, std::function<juce::String()> title, std::function<Word (int)> word)
{
    auto* h = actionCell (r, {}, [this, param, word] { return juce::String (word (juce::roundToInt (typed.getParam (param))).big); },
                          [this, param, word] { return juce::String (word (juce::roundToInt (typed.getParam (param))).small); }, [] { return true; }, {}, typed.paramHelp (param) + " Click to choose.");
    glassCells.back().top = std::move (title);
    h->param = [param] { return param; };
    sk::help::setTipTitle (*h, juce::String (typed.info (param).name));
    h->onUp = [this, h, param, word] (const juce::MouseEvent& e)
    {
        if (! h->getLocalBounds().contains (e.getPosition())) return;
        const int cur = juce::roundToInt (typed.getParam (param));
        juce::PopupMenu m;
        for (int i = 0; i < typed.info (param).numChoices; ++i) m.addItem (i + 1, juce::String (word (i).menu), true, i == cur);
        m.setLookAndFeel (&getLookAndFeel());
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (h), [this, param] (int res) { if (res > 0) typed.setParamFromUi (param, (float) (res - 1)); });
    };
}
bool VaneConsole::isIdle (int param) const { return idle (param, [this] (int i) { return typed.getParam (i); }, haveView ? view.slots : 2); }
void VaneConsole::greyIdle (Dial* d, int param) { d->greyOn = [this, param] { return isIdle (param); }; }

void VaneConsole::tick()
{
    if (typed.copyView (view)) haveView = true;
    if (haveView)
    {
        const bool changed = sound.poll (view.memVersion);
        if (lastCaptures >= 0 && view.captures != lastCaptures) sound.captured();
        lastCaptures = view.captures;
        // the pass with Orbit Sync on follows the song's tempo: made again once a new tempo has stood still for a moment
        const double bpm = typed.hostBpm.load (std::memory_order_relaxed);
        if (std::abs (bpm - bpmSeen) > 0.01) { bpmSeen = bpm; bpmTicks = 15; }
        else if (bpmTicks > 0 && --bpmTicks == 0 && typed.getParam (pSync) > 0.5f && juce::roundToInt (typed.getParam (pPassKind)) == 0) set.renderNow();
        set.poll (changed, sound.hasSound());
        if (armKey) { const juce::String t = view.recording ? "RECORDING" : (view.armed ? "ARMED..." : "ARM INPUT"); if (armKey->text != t) { armKey->text = t; armKey->repaint(); } }
    }
    if (msgTicks > 0 && --msgTicks == 0) msg = {};
    if (getPage() == 2 || getPage() == 3) repaint();
    { float m8[8]; const int mk = typed.copyMeters (m8); float w8[8]; typed.copyWetMeters (w8); meters.update (m8, mk, w8); }
    for (auto& c : cycles)
    {
        const auto& pi = typed.info (c.second); const int i = juce::roundToInt (typed.getParam (c.second));
        const juce::String t = juce::isPositiveAndBelow (i, pi.numChoices) ? juce::String (pi.choices[i]).toUpperCase() : juce::String();
        if (c.first->text != t) { c.first->text = t; c.first->repaint(); }
    }
}


//==============================================================================
// the pass: your sound through the filter with the Orbit at work, once per speaker, and a headphone fold of the same
static bool passJob (const sk::rite::TakeSet<VaneProcessor>::Snapshot& s, double bpm, const std::atomic<bool>& cancel, sk::rite::TakeSet<VaneProcessor>::Out& out)
{
    const double ratio = s.meta[0] > 1000.0f ? s.meta[0] / s.rate : 1.0;
    const int srcLen = juce::jmin ((int) s.meta[2], (int) s.audio.size());
    const int len = juce::jmax (1, (int) (srcLen / ratio));
    std::vector<float> rs ((size_t) len);
    sk::resampleSinc (s.audio.data(), srcLen, ratio, rs.data(), len);
    PassOut p;                                                                          // the render itself: VanePass.h
    if (! renderPass (rs, s.params, s.rate, bpm, [&cancel] { return cancel.load(); }, p)) return false;
    if (! p.hpL.empty()) { out.labels.push_back ("Headphones"); out.L.push_back (std::move (p.hpL)); out.R.push_back (std::move (p.hpR)); }
    const int kindX = juce::jlimit (0, 2, juce::roundToInt (s.params[(size_t) pPassKind]));
    static const char* nm[8] = { "L", "R", "C", "LFE", "Ls", "Rs", "Lsr", "Rsr" };
    for (size_t c = 0; c < p.spk.size(); ++c)
    {
        out.labels.push_back (juce::String (kindX == 2 ? "Fly-by " : (kindX == 1 ? "Sweep " : "Pass ")) + nm[c]); out.L.push_back (std::move (p.spk[c])); out.R.emplace_back();
    }
    return true;
}

void VaneConsole::filesDropped (const juce::StringArray& files, int, int)
{
    for (auto& f : files)
        if (sk::render::isAudioFile (f))
        {
            juce::String err;
            msg = sound.load (juce::File (f), err) ? "KEPT " + juce::File (f).getFileNameWithoutExtension() : err;
            msgTicks = 90;
            return;
        }
}

void VaneConsole::drawSound (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour (kText); g.setFont (mono (11.0f));
    g.drawText (">> YOUR SOUND", r.withHeight (22.0f).reduced (10.0f, 0.0f), juce::Justification::centredLeft, false);
    const auto w = r.reduced (10.0f, 28.0f).withTrimmedBottom (4.0f);
    if (! sound.hasSound())
    {
        g.setColour (kTextDim); g.setFont (mono (9.5f));
        g.drawFittedText ("Drop a sound file here, or click RECORD and play the sound on the track. The files are made from it.", w.toNearestInt(), juce::Justification::centred, 3);
        return;
    }
    const auto& pk = sound.wave();
    g.setColour (kLit.withAlpha (0.85f));
    for (size_t i = 0; i < pk.size(); ++i)
    {
        const float x = w.getX() + w.getWidth() * (float) i / (float) pk.size(), h = juce::jlimit (1.0f, w.getHeight(), pk[i] * w.getHeight());
        g.fillRect (x, w.getCentreY() - h * 0.5f, juce::jmax (1.0f, w.getWidth() / (float) pk.size() - 1.0f), h);
    }
    g.setColour (kText); g.setFont (mono (9.0f));
    g.drawText (sound.soundName().toUpperCase() + "   " + juce::String (sound.seconds(), 1) + " S", r.reduced (10.0f, 0.0f).withTrimmedTop (r.getHeight() - 16.0f), juce::Justification::centredLeft, false);
}

void VaneConsole::drawFiles (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour (kText); g.setFont (mono (11.0f));
    g.drawText (">> WHAT YOU GET", r.withHeight (22.0f).reduced (10.0f, 0.0f), juce::Justification::centredLeft, false);
    g.setFont (mono (9.0f));
    const auto files = set.files();
    if (files.empty()) { g.setColour (kTextDim); g.drawFittedText (sound.hasSound() ? (set.busy() ? "Rendering the pass..." : "Nothing rendered yet.") : "A file for each speaker, once there is a sound.", r.reduced (10.0f, 26.0f).toNearestInt(), juce::Justification::topLeft, 2); return; }
    g.setColour (kTextDim);
    for (size_t i = 0; i < files.size() && i < 9; ++i)
    {
        auto nm = files[i].getFileNameWithoutExtension(); const auto k = nm.lastIndexOf (" - ");
        g.drawText (juce::String ((int) i + 1) + "  " + (k >= 0 ? nm.substring (k + 3) : nm), juce::Rectangle<float> (r.getX() + 10.0f, r.getY() + 26.0f + 12.0f * (float) i, r.getWidth() - 20.0f, 12.0f), juce::Justification::centredLeft, false);
    }
}

//==============================================================================
// page 4 (GAME): the wall, the fly-by
namespace
{
    constexpr float kD2R = 0.017453292519943295f;
    struct RoomGeom { juce::Point<float> c; float R; };
    RoomGeom roomGeom (juce::Rectangle<float> r) { return { { r.getCentreX(), r.getCentreY() + 8.0f }, std::min (r.getWidth() * 0.5f - 34.0f, r.getHeight() * 0.5f - 30.0f) }; }
    juce::Point<float> polar (const RoomGeom& g, float rad, float deg) { return { g.c.x + std::sin (deg * kD2R) * rad, g.c.y - std::cos (deg * kD2R) * rad }; }
    const juce::Colour kWall (0xffff8a6a), kFly (0xff7fe0c0);
}

void VaneConsole::drawGameRoom (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace sk::game;
    title (g, r, "THE WALL AND THE FLIGHT");
    const auto G = roomGeom (r); const float t = now();
    const int n = haveView ? view.slots : 2;
    g.setColour (kTextDim.withAlpha (0.25f));
    for (float f : { 0.5f, 1.0f }) g.drawEllipse (G.c.x - G.R * f, G.c.y - G.R * f, G.R * 2 * f, G.R * 2 * f, 1.0f);
    g.drawLine (G.c.x, G.c.y - G.R - 10, G.c.x, G.c.y + G.R + 10, 1.0f); g.drawLine (G.c.x - G.R - 10, G.c.y, G.c.x + G.R + 10, G.c.y, 1.0f);
    // the wall: an arc outside the speakers
    const float occ = typed.getParam (pOcc) * 0.01f, side = typed.getParam (pOccSide), wid = typed.getParam (pOccWidth);
    {
        juce::Path arc; const float a0 = (side - wid * 0.5f) * kD2R, a1 = (side + wid * 0.5f) * kD2R;
        arc.addCentredArc (G.c.x, G.c.y, G.R + 16.0f, G.R + 16.0f, 0.0f, a0, a1, true);
        g.setColour (kWall.withAlpha (0.15f + 0.7f * occ)); g.strokePath (arc, juce::PathStrokeType (3.0f + 7.0f * occ, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        const auto m = polar (G, G.R + 16.0f, side); g.setColour (kWall); g.fillEllipse (m.x - 3.5f, m.y - 3.5f, 7.0f, 7.0f);
    }
    // the speakers, lit by their level, tinted where the wall covers them
    for (int k = 0; k < 8; ++k)
    {
        if (k >= n || (k == 3)) continue;
        const float a = (float) vne::Dsp::angleOf (k, n) / kD2R; const auto p = polar (G, G.R, a);
        const float lv = haveView ? view.level[(size_t) k] : 0.0f, cov = haveView ? view.occW[(size_t) k] * occ : 0.0f;
        g.setColour (kLit.interpolatedWith (kWall, cov).withAlpha (0.25f + 0.7f * lv)); g.fillRoundedRectangle (p.x - 9.0f, p.y - 6.0f, 18.0f, 12.0f, 3.0f);
        g.setColour (kText.withAlpha (0.7f)); g.drawRoundedRectangle (p.x - 9.0f, p.y - 6.0f, 18.0f, 12.0f, 3.0f, 1.0f);
    }
    // the flight: a straight line at the closest distance, perpendicular to the Pass Side; the source dot runs along it
    const float axis = typed.getParam (pFlyAxis), reach = typed.getParam (pFlyReach) * kD2R, dist = typed.getParam (pFlyDist);
    const float Rp = G.R * (0.25f + 0.55f * std::sqrt (juce::jlimit (0.0f, 1.0f, (dist - 1.0f) / 59.0f)));
    const float half = Rp * std::tan (reach);
    const auto c0 = polar (G, Rp, axis); const float ux = std::cos (axis * kD2R), uy = std::sin (axis * kD2R);
    auto at = [&] (float s) { return juce::Point<float> (c0.x + ux * s, c0.y + uy * s); };
    const bool on = haveView && view.flyOn > 0.02f && typed.getParam (pFly) > 0.5f;
    g.setColour (kFly.withAlpha (on ? 0.45f : 0.2f)); g.drawLine (juce::Line<float> (at (-half), at (half)), 1.2f);
    for (int k = 0; k <= 10; ++k) { const auto q = at (-half + 2.0f * half * (float) k / 10.0f); g.fillEllipse (q.x - 1.2f, q.y - 1.2f, 2.4f, 2.4f); }
    const float pos = haveView ? view.flyPos : 0.0f, s = -half + 2.0f * half * pos; const auto sp = at (s);
    if (typed.getParam (pFly) > 0.5f)
    {
        for (int k = 5; k >= 1; --k) { const auto q = at (s - (typed.getParam (pFlyAuto) > 0.5f ? 1.0f : 0.0f) * 6.0f * (float) k); g.setColour (kFly.withAlpha (0.08f * (float) (6 - k) * (on ? 1.0f : 0.4f))); g.fillEllipse (q.x - 4.0f, q.y - 4.0f, 8.0f, 8.0f); }
        sk::slate::halo (g, sp, 14.0f, kFly, on ? 0.4f : 0.12f);
        g.setColour (kFly.withAlpha (on ? 1.0f : 0.5f)); g.fillEllipse (sp.x - 5.0f, sp.y - 5.0f, 10.0f, 10.0f);
        if (on) { const float ph = std::fmod (t * 1.2f, 1.0f); g.setColour (kFly.withAlpha (0.5f * (1.0f - ph))); g.drawEllipse (sp.x - 6.0f - 16.0f * ph, sp.y - 6.0f - 16.0f * ph, 12.0f + 32.0f * ph, 12.0f + 32.0f * ph, 1.0f); }
    }
    g.setColour (kText); g.fillEllipse (G.c.x - 3.0f, G.c.y - 3.0f, 6.0f, 6.0f);
    g.setColour (kTextDim); g.setFont (mono (8.5f));
    g.drawText ("DRAG THE WALL", r.withTrimmedTop (r.getHeight() - 14.0f).withTrimmedLeft (10.0f), juce::Justification::centredLeft, false);
    g.setColour (kWall); g.drawText ("WALL", r.withTrimmedTop (r.getHeight() - 14.0f).withTrimmedRight (50.0f), juce::Justification::centredRight, false);
    g.setColour (kFly); g.drawText ("FLIGHT", r.withTrimmedTop (r.getHeight() - 14.0f).withTrimmedRight (8.0f), juce::Justification::centredRight, false);
}

void VaneConsole::drawWall (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace sk::game;
    title (g, r, "BEHIND THE WALL");
    const auto a = r.reduced (12.0f, 30.0f).withTrimmedBottom (16.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (a, 3.0f);
    grid (g, a, 5, 4);
    const float occ = typed.getParam (pOcc) * 0.01f, leak = typed.getParam (pOccLeak) * 0.01f, t = now();
    const float fc = 20000.0f * std::pow (2.0f, -5.0f * occ);
    auto db = [&] (float f)
    {
        const float x = f / fc, lp = 1.0f / (1.0f + x * x);               // two one-poles: 12 dB/octave
        const float h = lp * (1.0f - leak) + leak, gain = 1.0f - 0.5f * occ * (1.0f - leak);
        return 20.0f * std::log10 (std::max (1.0e-4f, h * gain));
    };
    auto fx = [&] (float f) { return a.getX() + a.getWidth() * (std::log (f) - std::log (20.0f)) / (std::log (20000.0f) - std::log (20.0f)); };
    auto yd = [&] (float d) { return a.getBottom() - a.getHeight() * (juce::jlimit (-48.0f, 3.0f, d) + 48.0f) / 51.0f; };
    g.setColour (kTextDim.withAlpha (0.5f)); g.drawHorizontalLine ((int) yd (0.0f), a.getX(), a.getRight());
    juce::Path p; juce::Path fill;
    for (int k = 0; k <= 80; ++k) { const float f = 20.0f * std::pow (1000.0f, (float) k / 80.0f), x = fx (f), y = yd (db (f)); if (k == 0) { p.startNewSubPath (x, y); fill.startNewSubPath (x, a.getBottom()); fill.lineTo (x, y); } else { p.lineTo (x, y); fill.lineTo (x, y); } }
    fill.lineTo (a.getRight(), a.getBottom()); fill.closeSubPath();
    if (occ < 0.005f || ! wallCovers (typed.getParam (pOccSide), typed.getParam (pOccWidth), haveView ? view.slots : 2))      // nothing to draw: say what to do
    {
        g.setColour (kTextDim); g.setFont (mono (9.0f));
        g.drawFittedText (occ < 0.005f ? "No wall yet. Turn up Occlusion to put one between you and the sound." : "The wall is where this track has no speaker. Drag it in the room, or widen it.",
                          a.reduced (8.0f, 4.0f).toNearestInt(), juce::Justification::centred, 6, 1.0f);
        return;
    }
    g.setColour (kWall.withAlpha (0.18f)); g.fillPath (fill); g.setColour (kWall); g.strokePath (p, juce::PathStrokeType (1.8f));
    const float fm = 20.0f * std::pow (1000.0f, std::fmod (t * 0.25f, 1.0f)); g.setColour (kText); g.fillEllipse (fx (fm) - 3.0f, yd (db (fm)) - 3.0f, 6.0f, 6.0f);
    g.setColour (kTextDim); g.setFont (mono (8.0f));
    g.drawText ("20", a.withTrimmedTop (a.getHeight() + 2.0f).withHeight (11.0f), juce::Justification::centredLeft, false);
    g.drawText ("20K", a.withTrimmedTop (a.getHeight() + 2.0f).withHeight (11.0f), juce::Justification::centredRight, false);
    g.drawText ("DULL FROM " + juce::String (juce::roundToInt (fc)) + " HZ", a.withTrimmedTop (a.getHeight() + 2.0f).withHeight (11.0f), juce::Justification::centred, false);
}

void VaneConsole::drawFlyGraph (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace sk::game;
    title (g, r, "LEVEL AND PITCH IN FLIGHT");
    const auto a = r.reduced (12.0f, 30.0f).withTrimmedBottom (16.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (a, 3.0f);
    grid (g, a, 8, 4);
    const float D = typed.getParam (pFlyDist), h = typed.getParam (pFlyReach) * kD2R, T = typed.getParam (pFlyTime), dopp = typed.getParam (pFlyDopp) * 0.01f;
    const float v = 2.0f * D * std::tan (h) / std::max (0.1f, T);
    auto S = [&] (float p) { return std::tan (h) * (2.0f * p - 1.0f); };
    auto lvl = [&] (float p) { return 20.0f * std::log10 (1.0f / std::sqrt (1.0f + S (p) * S (p))); };
    auto pit = [&] (float p) { const float s = S (p); return -(v * s / std::sqrt (1.0f + s * s)) / 343.0f * dopp; };         // ratio - 1 (up while it comes, down once past)
    const float pmax = std::max (0.01f, std::abs (pit (0.0f)) * 1.1f);
    auto signedPct = [] (float q) { return (q > 0.0f ? "+" : "") + juce::String (q * 100.0f, 1) + "%"; };
    auto yl = [&] (float db) { return a.getBottom() - a.getHeight() * (juce::jlimit (-24.0f, 0.0f, db) + 24.0f) / 24.0f; };
    auto yp = [&] (float q) { return a.getCentreY() - a.getHeight() * 0.5f * q / pmax; };
    g.setColour (kTextDim.withAlpha (0.4f)); g.drawHorizontalLine ((int) a.getCentreY(), a.getX(), a.getRight());
    juce::Path pl, pp;
    for (int k = 0; k <= 60; ++k) { const float u = (float) k / 60.0f, x = a.getX() + a.getWidth() * u; if (k == 0) { pl.startNewSubPath (x, yl (lvl (u))); pp.startNewSubPath (x, yp (pit (u))); } else { pl.lineTo (x, yl (lvl (u))); pp.lineTo (x, yp (pit (u))); } }
    g.setColour (kLit); g.strokePath (pl, juce::PathStrokeType (1.8f)); g.setColour (kFly); g.strokePath (pp, juce::PathStrokeType (1.8f));
    const float pos = haveView ? view.flyPos : 0.0f, x = a.getX() + a.getWidth() * pos;
    g.setColour (kText.withAlpha (0.5f)); g.fillRect (x - 0.5f, a.getY(), 1.0f, a.getHeight());
    g.setColour (kLit); g.fillEllipse (x - 3.0f, yl (lvl (pos)) - 3.0f, 6.0f, 6.0f); g.setColour (kFly); g.fillEllipse (x - 3.0f, yp (pit (pos)) - 3.0f, 6.0f, 6.0f);
    g.setFont (mono (8.0f)); g.setColour (kLit); g.drawText ("LEVEL", a.withTrimmedTop (a.getHeight() + 2.0f).withHeight (11.0f), juce::Justification::centredLeft, false);
    g.setColour (kFly); g.drawText ("PITCH " + signedPct (pit (0.0f)) + " TO " + signedPct (pit (1.0f)), a.withTrimmedTop (a.getHeight() + 2.0f).withHeight (11.0f).withTrimmedLeft (38.0f), juce::Justification::centredLeft, false);
    g.setColour (kTextDim); g.drawText (juce::String (T, 1) + " S", a.withTrimmedTop (a.getHeight() + 2.0f).withHeight (11.0f), juce::Justification::centredRight, false);
}

void VaneConsole::drawSpeakers (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace sk::game;
    title (g, r, "WALL AND FLIGHT, BY SPEAKER");
    const int n = haveView ? view.slots : 2; const auto a = r.reduced (12.0f, 28.0f).withTrimmedBottom (6.0f);
    static const char* nm[8] = { "L", "R", "C", "LFE", "Ls", "Rs", "Lsr", "Rsr" };
    const float cw = a.getWidth() / 8.0f; const float occ = typed.getParam (pOcc) * 0.01f;
    for (int k = 0; k < 8; ++k)
    {
        const auto col = juce::Rectangle<float> (a.getX() + cw * (float) k + 3.0f, a.getY(), cw - 6.0f, a.getHeight());
        const bool on = k < n && ! (k == 3 && false);
        g.setColour (juce::Colours::black.withAlpha (0.4f)); g.fillRoundedRectangle (col, 3.0f);
        g.setColour (on ? kText : kTextDim.withAlpha (0.4f)); g.setFont (mono (9.0f)); g.drawText (nm[k], col.withHeight (14.0f), juce::Justification::centred, false);
        if (! on || ! haveView) continue;
        const float cov = view.occW[(size_t) k] * occ, fl = juce::jlimit (0.0f, 1.0f, view.flyK[(size_t) k]), hz = view.cutHz[(size_t) k];
        const float bh = col.getHeight() - 52.0f;
        // the wall (top bar, grows down) and the flight's share (bottom bar, grows up)
        g.setColour (kWall.withAlpha (0.8f)); g.fillRect (col.getX() + 4.0f, col.getY() + 18.0f, col.getWidth() * 0.5f - 6.0f, bh * cov);
        g.setColour (kFly.withAlpha (0.8f)); g.fillRect (col.getCentreX() + 2.0f, col.getY() + 18.0f + bh * (1.0f - fl), col.getWidth() * 0.5f - 6.0f, bh * fl);
        g.setColour (kLit.withAlpha (0.35f + 0.6f * view.level[(size_t) k])); g.fillRect (col.getX() + 3.0f, col.getBottom() - 30.0f, col.getWidth() - 6.0f, 3.0f);
        g.setColour (kTextDim); g.setFont (mono (8.0f)); g.drawText (hz >= 1000.0f ? juce::String (hz / 1000.0f, hz >= 10000.0f ? 0 : 1) + "K" : juce::String (juce::roundToInt (hz)), col.withTrimmedTop (col.getHeight() - 24.0f).withHeight (12.0f), juce::Justification::centred, false);
    }
    g.setColour (kWall); g.setFont (mono (8.0f)); g.drawText ("WALL", a.withTrimmedTop (a.getHeight() - 11.0f).withTrimmedLeft (4.0f), juce::Justification::bottomLeft, false);
    g.setColour (kFly); g.drawText ("FLIGHT", a.withTrimmedTop (a.getHeight() - 11.0f).withTrimmedLeft (44.0f), juce::Justification::bottomLeft, false);
}

//==============================================================================
VaneConsole::VaneConsole (VaneProcessor& p) : Console (p, "Vane", "Surround filter", kW, kH), typed (p), sound (p, Dsp::kMaxSeconds), set (p, "Vane", [&p] (const sk::rite::TakeSet<VaneProcessor>::Snapshot& s, const std::atomic<bool>& c, sk::rite::TakeSet<VaneProcessor>::Out& o)
                                                                                                                                       { return passJob (s, p.hostBpm.load (std::memory_order_relaxed), c, o); })
{
    footFaders (pMix, pOutput, 548, 80);                                            // Mix and Output, long faders at the foot of every page
    undoKeys ({ 366, 556, 52, 24 }, { 422, 556, 52, 24 });
    abKeys ({ 480, 556, 26, 24 }, { 508, 556, 26, 24 });
    // what has no effect just now is greyed: no Orbit depth, no Follow, or a speaker this track does not have
    // (the rule is in VaneWords.h, and tests/t_controls.cpp holds every control to it)
    auto grey = [this] (int param) { return [this, param] { return isIdle (param); }; };

    //==========================================================================
    // MAIN. A tall glass: the room in the middle (drag a dot for its cutoff, drag the room for the Orbit), the filter down the left (Filter,
    // Lets Through, Cutoff, Resonance), Drive, Phaser, Orbit and its speed down the right. Under it the room's place and the Orbit's keys, Vane's status and hex, the speakers.
    {
        const juce::Rectangle<int> G (30, 72, 840, 300);
        const auto P = padRect (G);
        panel ({ 20, 64, 860, 316 });
        roomScreen = glass (G, [this] (juce::Graphics& g, juce::Rectangle<float> pad) { drawRoom (g, pad.reduced (1.5f)); });
        const auto kind = [this] { return juce::jlimit (0, 3, juce::roundToInt (typed.getParam (pKind))); };
        wordCell (cellRect (G, false, 0, 4), pKind, [] { return juce::String ("FILTER"); }, [] (int i) { return kindWord (i); });
        wordCell (cellRect (G, false, 1, 4), pMode, [kind] { return juce::String (modeTitle (kind())); }, [kind] (int i) { return modeWord (kind(), i); });
        valueCell (cellRect (G, false, 2, 4), "CUTOFF", pCut);
        glassCells.back().top = [kind] { return juce::String (cutTitle (kind())); };
        glassCells.back().big = [this, kind] { return kind() == 3 ? juce::String (vowelAt (typed.getParam (pCut))) : skc::formatValue (typed.info (pCut), typed.getParam (pCut)).toUpperCase(); };
        valueCell (cellRect (G, false, 3, 4), "RESONANCE", pReso);
        valueCell (cellRect (G, true, 0, 4), "DRIVE", pDrive);
        valueCell (cellRect (G, true, 1, 4), "PHASER", pPhase);
        valueCell (cellRect (G, true, 2, 4), "ORBIT", pOrbit);
        valueCell (cellRect (G, true, 3, 4), "ORBIT SPEED", [this] { return typed.getParam (pSync) > 0.5f ? (int) pDiv : (int) pRate; },
                   [this] { return isIdle (typed.getParam (pSync) > 0.5f ? (int) pDiv : (int) pRate); });
        glassCells.back().top = [this] { return juce::String (typed.getParam (pSync) > 0.5f ? "ONE TURN LASTS" : "ORBIT SPEED"); };
        hit = std::make_unique<Hit> (*this, p);
        hit->setBounds (P);
        addAndMakeVisible (*hit); reg (*hit);
        auto* ex = key ("EXPORT >", { 676, 78, 84, 18 }, 8.5f, [] { return false; }, [this] { setPage (2); }, "Make a pass or a sweep of your own sound through the filter, as a file for each speaker.");
        ex->screenStyle = true;
    }
    // the room: where the filter sits in it, the Orbit's sync and hold, the LFE, the headphone preview
    card ({ 20, 388, 280, 152 }, "THE ROOM");
    dial (pFrontBack, "Front/Back", { 28, 408, 88, 82 })->greyOn = grey (pFrontBack); dial (pLeftRight, "Left/Right", { 116, 408, 88, 82 })->greyOn = grey (pLeftRight); dial (pOrbAngle, "Orbit Angle", { 204, 408, 88, 82 })->greyOn = grey (pOrbAngle);
    toggleKey (pSync, "ORBIT SYNC", { 28, 494, 130, 20 }, 9.0f); keys.back()->dimIf = grey (pSync); toggleKey (pOrbHold, "HOLD ORBIT", { 162, 494, 130, 20 }, 9.0f); keys.back()->dimIf = grey (pOrbHold);
    toggleKey (pLfe, "FILTER THE LFE", { 28, 516, 130, 20 }, 9.0f); keys.back()->dimIf = grey (pLfe); toggleKey (pPreview, "HEADPHONE MIX", { 162, 516, 130, 20 }, 9.0f);
    // the filter: its curve, and what it is doing in words
    card ({ 308, 388, 330, 152 }, "THE FILTER'S SHAPE");
    statusScreen = screen ({ 316, 410, 206, 122 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawShape (g, r); });
    shapeDrag = std::make_unique<ShapeDrag> (*this);
    shapeDrag->setBounds (316, 410, 206, 122); addAndMakeVisible (*shapeDrag); reg (*shapeDrag);
    wordScreen = screen ({ 526, 410, 104, 122 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawWords (g, r); });
    // the speakers, each its own cutoff (in octaves)
    card ({ 646, 388, 234, 152 }, "EACH SPEAKER", "IN OCTAVES");
    for (int i = 0; i < 8; ++i) dial (pS0 + i, kSpeaker[i], { 654 + (i % 4) * 56, 406 + (i / 4) * 66, 56, 64 })->greyOn = grey (pS0 + i);

    pathBits = { 0, 1, 1, 2 };                                                                       // main, extras, export (an extras page), game: the title key opens GAME

    //==========================================================================
    // PAGE 2 (EXTRAS). The glass: the room (it works here too) and every speaker's cutoff now, with Reso F/B, Smooth, Phase Spread | the follower's
    // Amount, Attack, Release. Cards: the speakers' keys and solos, the Orbit's path, movement from the sound.
    thirdPageKey ("GAME", "The GAME page: the controls a game can drive, with their graphs and the 7.1 meters.");
    beginPage (1);
    {
        const juce::Rectangle<int> G (30, 72, 840, 264);
        const auto P = padRect (G);
        const float split = 300.0f;
        panel ({ 20, 64, 860, 280 });
        glass (G, [this, split] (juce::Graphics& g, juce::Rectangle<float> pad)
        {
            drawRoom (g, pad.withWidth (split).reduced (1.5f));
            g.setColour (kTextDim.withAlpha (0.28f)); g.fillRect (pad.getX() + split, pad.getY() + 8.0f, 1.0f, pad.getHeight() - 16.0f);
            drawCutoffs (g, pad.withTrimmedLeft (split + 1.0f));
        });
        valueCell (cellRect (G, false, 0), "REAR RESONANCE", pResoFB, grey (pResoFB));
        valueCell (cellRect (G, false, 1), "GLIDE", pSmooth);
        valueCell (cellRect (G, false, 2), "ORBIT SPREAD", pPhaseSpread, grey (pPhaseSpread));
        valueCell (cellRect (G, true, 0), "FOLLOW AMOUNT", pFolAmt, grey (pFolAmt));
        valueCell (cellRect (G, true, 1), "FOLLOW ATTACK", pFolAtk, grey (pFolAtk));
        valueCell (cellRect (G, true, 2), "FOLLOW RELEASE", pFolRel, grey (pFolRel));
        auto h = std::make_unique<Hit> (*this, p);
        h->setBounds (P.withWidth ((int) split)); addAndMakeVisible (*h); reg (*h);
        extraHits.push_back (std::move (h));
    }
    card ({ 20, 352, 300, 188 }, "THE SPEAKERS");
    toggleKey (pLinkPairs, "LINK PAIRS", { 28, 374, 140, 24 }, 9.5f); toggleKey (pLfeFollow, "LFE FOLLOWS", { 172, 374, 140, 24 }, 9.5f); keys.back()->dimIf = grey (pLfeFollow);
    toggleKey (pLfeMute, "MUTE THE LFE", { 28, 402, 140, 24 }, 9.5f); keys.back()->dimIf = grey (pLfeMute); toggleKey (pStereo, "TREAT AS STEREO", { 172, 402, 140, 24 }, 9.5f);
    {
        static const char* nm[8] = { "L", "R", "C", "LFE", "Ls", "Rs", "Lsr", "Rsr" };
        label ("LISTEN TO ONE SPEAKER", { 28.0f, 432.0f, 220.0f, 11.0f }, true);
        for (int i = 0; i < 8; ++i)
        {
            toggleKey (pSolo0 + i, juce::String (nm[i]), { 28 + (i % 4) * 72, 446 + (i / 4) * 28, 68, 24 }, 9.5f);
            keys.back()->enabledIf = [this, i] { return active (i) || typed.getParam (pSolo0 + i) > 0.5f; };   // (a solo left on can still be taken off)
        }
        key ("EXPORT >", { 28, 504, 284, 28 }, 10.5f, [] { return false; }, [this] { setPage (2); }, "Make a pass or a sweep of your own sound through the filter, as a file for each speaker.");
    }
    card ({ 328, 352, 272, 188 }, "THE ORBIT'S PATH");
    cycleKey (pPath, { 336, 374, 256, 24 })->dimIf = grey (pPath);
    screen ({ 336, 402, 150, 130 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawPath (g, r); });
    dial (pOrbAngle, "Orbit Angle", { 492, 400, 100, 100 })->greyOn = grey (pOrbAngle);
    toggleKey (pOrbHold, "HOLD ORBIT", { 492, 506, 100, 26 }, 9.0f); keys.back()->dimIf = grey (pOrbHold);
    card ({ 608, 352, 272, 188 }, "MOVEMENT FROM THE SOUND");
    screen ({ 616, 374, 256, 124 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawFollow (g, r); });
    { auto* who = cycleKey (pFolWho, { 616, 504, 256, 28 }); who->prefix = "MOVES: "; who->dimIf = grey (pFolWho); }

    //==========================================================================
    // PAGE 3 (EXPORT). The glass: your sound and the files, with Pass, Layout, Turns | Headphones File, Input, Forget. Cards: what the pass does, the files to drag.
    beginPage (2);
    {
        const juce::Rectangle<int> G (30, 72, 840, 350);
        const float split = 330.0f;
        panel ({ 20, 64, 860, 366 });
        glass (G, [this, split] (juce::Graphics& g, juce::Rectangle<float> pad)
        {
            drawSound (g, pad.withWidth (split));
            g.setColour (kTextDim.withAlpha (0.28f)); g.fillRect (pad.getX() + split, pad.getY() + 8.0f, 1.0f, pad.getHeight() - 16.0f);
            drawFiles (g, pad.withTrimmedLeft (split + 1.0f));
        });
        choiceCell (cellRect (G, false, 0), "WHAT TO MAKE", pPassKind);
        choiceCell (cellRect (G, false, 1), "SPEAKERS", pPassLayout);
        valueCell (cellRect (G, false, 2), "ORBIT TURNS", pTurns, [this] { return juce::roundToInt (typed.getParam (pPassKind)) != 1; });
        toggleCell (cellRect (G, true, 0), "HEADPHONE FILE", pPassBin);
        actionCell (cellRect (G, true, 1), "RECORD THE TRACK", [this] { return juce::String (haveView && view.recording ? "RECORDING" : (haveView && view.armed ? "WAITING" : "RECORD")); },
                    [this] { return juce::String (haveView && view.armed && ! view.recording ? "PLAY THE SOUND" : "CLICK"); }, [this] { return haveView && (view.armed || view.recording); }, [this] { typed.sendCommand (0); },
                    "Click, then play the sound on the track (or drop a file on the window): it is kept with the session.");
        actionCell (cellRect (G, true, 2), "THE KEPT SOUND", [] { return juce::String ("FORGET"); }, [] { return juce::String ("CLICK"); }, [] { return false; }, [this] { sound.forget(); },
                    "Throw the kept sound away.");
        glassCells.back().grey = [this] { return ! sound.hasSound(); };
    }
    card ({ 20, 438, 560, 102 }, "WHAT IT MAKES");
    screen ({ 28, 460, 544, 72 }, [this] (juce::Graphics& g, juce::Rectangle<float> r)
    { g.setColour (kTextDim); g.setFont (mono (9.0f));
      const int k = juce::jlimit (0, 2, juce::roundToInt (typed.getParam (pPassKind)));
      static const char* const say[3] = { "PASS: your sound goes through the filter once. The Orbit turns at the speed set on MAIN.",
                                          "SWEEP: the Orbit makes exactly the number of turns set above, over the length of your sound.",
                                          "FLY-BY: your sound flies past you once, over its own length, on the path set on the GAME page." };
      juce::String t = juce::String (say[k]) + "\nEach speaker is saved as its own file. HEADPHONE FILE adds a stereo mix for headphones.";
      if (k != 2 && typed.getParam (pOrbit) <= 0.005f) t << "\nNothing will move round the room yet: turn up ORBIT on MAIN first.";
      g.drawFittedText (t, r.reduced (10.0f, 6.0f).toNearestInt(), juce::Justification::topLeft, 6); });
    card ({ 588, 438, 292, 102 }, "THE FILES");
    screen ({ 596, 504, 276, 28 }, [] (juce::Graphics& g, juce::Rectangle<float> r)
    { g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawFittedText ("One mono file for each speaker. Right-click to save a copy.", r.reduced (8.0f, 3.0f).toNearestInt(), juce::Justification::centredLeft, 2); });
    chip.monoFace = true; chip.readyText = "DRAG THE FILES"; chip.busyText = "RENDERING...";
    chip.files = [this] { return set.files(); };
    chip.busy = [this] { return sound.seconds() > 0.0f && set.busy(); };
    chip.onDragged = [this] (const std::vector<juce::File>& f) { set.keep (f); };
    chip.setTooltip ("Drag the files into your DAW or game project: one mono file for each speaker. Right-click to save a copy.");
    chip.setBounds (596, 460, 276, 40); addAndMakeVisible (chip); reg (chip);

    //==========================================================================
    // PAGE 4 (GAME). The band on top; the glass: the room with the wall and the flight (drag round it for the wall's side), behind the wall,
    // the level and pitch along the pass, with Occlusion, Wall Width, Leak | Time, Closest, Reach. Cards: the fly-by, each speaker, the meters.
    beginPage (3);
    gameBand (pOcc, "Occlusion"); for (auto& d : dials) if (d->currentIndex() == pOcc) greyIdle (d.get(), pOcc);                                               // the game dial, THE GAME SENDS, Distance (SkGameBand.h)
    {
        const juce::Rectangle<int> G (30, 206, 840, 190);
        const auto P = padRect (G);
        const float rw = 250.0f, ww = 176.0f;
        panel ({ 20, 198, 860, 206 });
        glass (G, [this, rw, ww] (juce::Graphics& g, juce::Rectangle<float> pad)
        {
            drawGameRoom (g, pad.withWidth (rw));
            g.setColour (kTextDim.withAlpha (0.28f));
            g.fillRect (pad.getX() + rw, pad.getY() + 8.0f, 1.0f, pad.getHeight() - 16.0f); g.fillRect (pad.getX() + rw + ww, pad.getY() + 8.0f, 1.0f, pad.getHeight() - 16.0f);
            drawWall (g, pad.withTrimmedLeft (rw + 1.0f).withWidth (ww - 1.0f));
            drawFlyGraph (g, pad.withTrimmedLeft (rw + ww + 1.0f));
        });
        valueCell (cellRect (G, false, 0), "WALL SIDE", pOccSide, grey (pOccSide));                 // (Occlusion itself is the game dial above)
        valueCell (cellRect (G, false, 1), "WALL WIDTH", pOccWidth, grey (pOccWidth));
        valueCell (cellRect (G, false, 2), "WALL LEAK", pOccLeak, grey (pOccLeak));
        valueCell (cellRect (G, true, 0), "FLIGHT TIME", pFlyTime, grey (pFlyTime));
        valueCell (cellRect (G, true, 1), "NEAREST POINT", pFlyDist);
        valueCell (cellRect (G, true, 2), "FLIGHT LENGTH", pFlyReach);
        roomTouch.setBounds (P.withWidth ((int) rw));
        auto setSide = [this] (juce::Point<float> pt)
        {
            const auto Gm = roomGeom (roomTouch.getLocalBounds().toFloat()); const float dx = pt.x - Gm.c.x, dy = pt.y - Gm.c.y;
            if (dx * dx + dy * dy < 100.0f) return;
            typed.setParamFromUi (pOccSide, std::round (std::atan2 (dx, -dy) / kD2R));
        };
        roomTouch.onDown = setSide; roomTouch.onDrag = setSide;
        roomTouch.setTooltip ("Drag round the room: the wall goes to that side (its Wall side).");
        addAndMakeVisible (roomTouch); reg (roomTouch);
    }
    card ({ 20, 412, 420, 128 }, "FLY-BY");
    {
        const int fp[3] = { pFlyDopp, pFlyAxis, pFlyPos }; const char* fn[3] = { "Doppler", "Pass side", "Position" };
        for (int i = 0; i < 3; ++i)
        {
            auto* d = dial (fp[i], fn[i], { 28 + i * 88, 432, 88, 100 });
            if (fp[i] == pFlyPos) greyIdle (d, pFlyPos);
        }
    }
    key ("FIRE", { 300, 434, 132, 28 }, 11.0f, [] { return false; },
         [this] { typed.setParamFromUi (pFly, 1.0f); typed.setParamFromUi (pFlyAuto, 1.0f); typed.sendCommand (1); },
         "Start the pass now: the source flies by over the Time (with LOOP on, again and again).");
    toggleKey (pFlyLoop, "LOOP", { 300, 468, 132, 28 }, 10.5f); keys.back()->dimIf = grey (pFlyLoop);
    const auto byHand = [this] { return typed.getParam (pFly) > 0.5f && typed.getParam (pFlyAuto) < 0.5f; };
    key ("PLACE BY HAND", { 300, 502, 132, 28 }, 10.5f, byHand,
         [this, byHand] { const bool was = byHand(); typed.setParamFromUi (pFly, 1.0f); typed.setParamFromUi (pFlyAuto, was ? 1.0f : 0.0f); },
         "On: the sound stays on the path where Position puts it, all the time (a game can drive Position). Off: it flies past when you press FIRE, for the Flight Time.");
    screen ({ 448, 412, 212, 128 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawSpeakers (g, r); });
    screen ({ 668, 412, 212, 128 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { sk::game::title (g, r, "HOW LOUD EACH SPEAKER IS"); sk::game::drawMeters (g, r.withTrimmedTop (20.0f).reduced (6.0f, 3.0f), meters); });
    beginPage (0);
    enable3D (VaneAssets::getNamedResource, "Vane");                       // the 3D look (a test, off by default): plates for every page in Assets/
}
