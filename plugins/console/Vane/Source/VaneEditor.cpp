#include "VaneEditor.h"
#include "VaneAssets.h"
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
        if (s < 0) return;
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
    g.drawText ("DOT: DRAG UP/DOWN = CUTOFF . ROOM: DRAG = ORBIT", r.withTrimmedTop (r.getHeight() - 20.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    if (haveView && view.slots <= 2 && ! typed.getBinaural())
    {
        g.setColour (kTextDim.withAlpha (0.8f));
        if (r.getHeight() < 280.0f)                                                     // a short room (EXTRAS): the note goes on the title's line, clear of the rear speakers
            g.drawText ("MON PLAYS ALL 8", r.withHeight (26.0f).reduced (12.0f, 0.0f), juce::Justification::centredRight, false);
        else
            g.drawText ("STEREO TRACK: MON KEY PLAYS ALL 8", r.withTrimmedTop (r.getHeight() - 34.0f).withHeight (13.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    }
    // rings and the front mark
    for (float f : { 0.5f, 1.0f }) { g.setColour (kTextDim.withAlpha (0.22f)); g.drawEllipse (c.x - R * f, c.y - R * f, R * 2.0f * f, R * 2.0f * f, 1.0f); }
    if (! compact) { g.setColour (kTextDim.withAlpha (0.5f)); g.drawText ("FRONT", juce::Rectangle<float> (c.x - 30.0f, c.y - R - 24.0f, 60.0f, 12.0f), juce::Justification::centred, false); }
    // the bright spot of the Orbit
    const bool held = typed.getParam (pOrbHold) > 0.5f;
    if (haveView && (typed.getParam (pOrbit) > 0.01f || held))
    {
        const double a = held ? (double) typed.getParam (pOrbAngle) * 0.017453292519943295 : (double) view.orbit;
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
    static const char* const nm[8] = { "L", "R", "C", "LFE", "LS", "RS", "LB", "RB" };
    for (int k = 0; k < 8; ++k)
    {
        const bool on = active (k) || typed.getBinaural();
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
        if (on && ! compact)
        {
            const juce::String t = hz >= 1000.0 ? juce::String (hz / 1000.0, hz >= 10000.0 ? 1 : 2) + "K" : juce::String (juce::roundToInt ((float) hz));
            g.setColour (kTextDim.withAlpha (0.9f)); g.setFont (mono (8.5f, false));
            g.drawText (t, juce::Rectangle<float> (p.x - 22.0f, p.y + 25.0f, 44.0f, 10.0f), juce::Justification::centred, false);
        }
    }
    if (dark) sk::slate::cracks (g, r);
}

void VaneConsole::drawStatus (juce::Graphics& g, juce::Rectangle<float> r)
{
    const int kd = juce::jlimit (0, 3, juce::roundToInt (typed.getParam (pKind))), md = juce::jlimit (0, 3, juce::roundToInt (typed.getParam (pMode)));
    g.setFont (mono (12.0f)); g.setColour (kText);
    g.drawText ("VANE / " + juce::String (kKindNames[kd]).toUpperCase(), r.withTrimmedLeft (14.0f).withHeight (26.0f).translated (0.0f, 6.0f), juce::Justification::centredLeft, false);
    g.setFont (mono (10.5f, false));
    const int ch = haveView ? view.slots : 2;
    const juce::StringArray lines
    {
        juce::String (">> MODE   ") + kModeNames[md],
        juce::String (">> CUT    ") + juce::String (juce::roundToInt (typed.getParam (pCut))) + " HZ  RESO " + juce::String (juce::roundToInt (typed.getParam (pReso))) + " %",
        juce::String (">> ROOM   ") + juce::String (ch) + " CH  ORBIT " + juce::String (typed.getParam (pOrbit), 1) + " OCT"
    };
    for (int i = 0; i < lines.size(); ++i)
        g.drawText (lines[i], r.withTrimmedLeft (14.0f).withTrimmedTop (36.0f + 16.0f * (float) i).withHeight (16.0f), juce::Justification::centredLeft, false);
    const float cx = promptLine (g, r.withTrimmedLeft (14.0f).withTrimmedTop (36.0f + 16.0f * 3.0f).withHeight (16.0f), mono (10.5f, false));
    if (blink < 18) { g.setColour (kTextDim); g.fillRect (cx, r.getY() + 36.0f + 16.0f * 3.0f + 3.0f, 7.0f, 11.0f); }
}

void VaneConsole::drawHex (juce::Graphics& g, juce::Rectangle<float> r)
{
    const int kd = juce::jlimit (0, 3, juce::roundToInt (typed.getParam (pKind)));
    const auto c = juce::Point<float> (r.getCentreX(), r.getCentreY() + 2.0f);
    const float R = 34.0f;
    g.setColour (kTextDim); g.setFont (mono (9.5f));
    g.drawText (">> FILTER", r.withTrimmedLeft (10.0f).withHeight (20.0f), juce::Justification::centredLeft, false);
    juce::Path hex;
    for (int i = 0; i < 6; ++i)
    {
        const float a = juce::degreesToRadians (30.0f + 60.0f * (float) i);
        const juce::Point<float> p (c.x + std::cos (a) * R * 0.92f, c.y + std::sin (a) * R);
        if (i == 0) hex.startNewSubPath (p); else hex.lineTo (p);
    }
    hex.closeSubPath();
    g.setColour (kText); g.strokePath (hex, juce::PathStrokeType (2.2f, juce::PathStrokeType::mitered));
    g.setFont (mono (22.0f)); g.drawText (juce::String (kd + 1).paddedLeft ('0', 2), juce::Rectangle<float> (c.x - 30.0f, c.y - 15.0f, 60.0f, 30.0f), juce::Justification::centred, false);
    g.setColour (kTextDim); g.setFont (mono (9.5f));
    g.drawText (juce::String (kKindNames[kd]).toUpperCase(), r.withTrimmedTop (r.getHeight() - 18.0f), juce::Justification::centred, false);
    if (hexScreen != nullptr) eyeIn (g, *hexScreen, { r.getRight() - 20.0f, r.getY() + 15.0f }, 24.0f);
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
    // the brightness of the room at each angle, for the phase now: cos (a - phase) and the others
    const float ph = haveView ? view.orbit : 0.0f, sp = typed.getParam (pPhaseSpread) * 0.01f;
    juce::Path p;
    for (int i = 0; i <= 90; ++i)
    {
        const float a = (float) i / 90.0f * juce::MathConstants<float>::twoPi - juce::MathConstants<float>::pi, q = ph + sp * a;
        float v = path == 1 ? std::cos (2.0f * (a - q)) : (path == 2 ? std::cos (a - 1.2f * std::sin (q)) : std::cos (a - q));
        if (path == 3) v = std::cos (a - ph * 0.5f - std::sin (ph * 1.7f));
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

void VaneConsole::tick()
{
    if (typed.copyView (view)) haveView = true;
    if (haveView)
    {
        const bool changed = sound.poll (view.memVersion);
        if (lastCaptures >= 0 && view.captures != lastCaptures) sound.captured();
        lastCaptures = view.captures;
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
static bool passJob (const sk::rite::TakeSet<VaneProcessor>::Snapshot& s, const std::atomic<bool>& cancel, sk::rite::TakeSet<VaneProcessor>::Out& out)
{
    const double ratio = s.meta[0] > 1000.0f ? s.meta[0] / s.rate : 1.0;
    const int srcLen = juce::jmin ((int) s.meta[2], (int) s.audio.size());
    const int len = juce::jmax (1, (int) (srcLen / ratio));
    std::vector<float> rs ((size_t) len);
    sk::resampleSinc (s.audio.data(), srcLen, ratio, rs.data(), len);
    const int lay = juce::jlimit (0, 2, juce::roundToInt (s.params[(size_t) pPassLayout])), n = lay == 0 ? 2 : (lay == 1 ? 6 : 8);
    const int kindX = juce::jlimit (0, 2, juce::roundToInt (s.params[(size_t) pPassKind]));
    const bool sweep = kindX == 1, fly = kindX == 2;
    const double turns = juce::jmax (1.0, (double) s.params[(size_t) pTurns]);
    auto q = s.params; q[(size_t) pPreview] = 0.0f;
    Dsp d; d.prepare (s.rate); d.setParams (q.data());
    // 1.21.0: a fly-by's tail also covers the flight's delay at the far end of the path (a fixed 0.4 s could cut the flown sound off)
    double flyTail = 0.0;
    if (fly)
    {
        const double h = juce::jlimit (0.0, 89.0, (double) s.params[(size_t) pFlyReach]) * 0.017453292519943295, D = juce::jmax (1.0, (double) s.params[(size_t) pFlyDist]);
        flyTail = (D / std::cos (h) - D) / 343.0 * juce::jmax (0.0, (double) s.params[(size_t) pFlyDopp]) * 0.01;
    }
    const int lat = d.getLatencySamples(), tail = (int) ((0.4 + flyTail) * s.rate), N = len + lat + tail;
    std::vector<std::vector<float>> spk ((size_t) n);
    for (auto& v : spk) v.reserve ((size_t) len + (size_t) tail);
    sk::Biquad lfe; lfe.lowpass (s.rate, 120.0, 0.7071);
    double in[8] = {}, o[8];
    for (int i = 0; i < N; ++i)
    {
        if ((i & 1023) == 0 && cancel.load()) return false;
        const double x = i < len ? (double) rs[(size_t) i] : 0.0;
        if (sweep) d.setOrbitPhase (6.283185307179586 * turns * (double) juce::jmin (i, len) / (double) len, true);
        if (fly) d.setFlyPosition ((double) juce::jmin (i, len) / (double) len, true);
        for (int c = 0; c < n; ++c) in[c] = c == 3 ? lfe.process (x) : x;
        d.processMulti (in, n, o);
        if (i >= lat) for (int c = 0; c < n; ++c) spk[(size_t) c].push_back ((float) o[c]);
    }
    const size_t end = spk[0].size(), fade = juce::jmin (end, (size_t) (0.01 * s.rate));
    for (auto& v : spk) for (size_t i = 0; i < fade; ++i) v[end - 1 - i] *= (float) i / (float) fade;
    static const char* nm[8] = { "L", "R", "C", "LFE", "Ls", "Rs", "Lsr", "Rsr" };
    if (s.params[(size_t) pPassBin] > 0.5f)
    {
        Binaural b; b.prepare (s.rate);
        std::vector<float> L (end), R (end); double x[8] = {};
        for (size_t i = 0; i < end; ++i) { for (int c = 0; c < n; ++c) x[c] = spk[(size_t) c][i]; double l, r; b.process (x, n, l, r); L[i] = (float) l; R[i] = (float) r; }
        out.labels.push_back ("Headphones"); out.L.push_back (std::move (L)); out.R.push_back (std::move (R));
    }
    for (int c = 0; c < n; ++c)
    {
        if (c == 3 && s.params[(size_t) pLfe] < 0.5f && false) continue;
        out.labels.push_back (juce::String (fly ? "Fly-by " : (sweep ? "Sweep " : "Pass ")) + nm[c]); out.L.push_back (std::move (spk[(size_t) c])); out.R.emplace_back();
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
        g.drawFittedText ("Drop a sound file here, or click ARM under INPUT and play the sound on the track. The pass is made from it.", w.toNearestInt(), juce::Justification::centred, 3);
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
    g.drawText (">> FILES", r.withHeight (22.0f).reduced (10.0f, 0.0f), juce::Justification::centredLeft, false);
    g.setFont (mono (9.0f));
    const auto files = set.files();
    if (files.empty()) { g.setColour (kTextDim); g.drawFittedText (sound.hasSound() ? (set.busy() ? "Rendering the pass..." : "Nothing rendered yet.") : "Needs a sound first.", r.reduced (10.0f, 26.0f).toNearestInt(), juce::Justification::topLeft, 2); return; }
    g.setColour (kTextDim);
    for (size_t i = 0; i < files.size() && i < 8; ++i)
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
    title (g, r, "THE WALL . THE FLIGHT");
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
    g.setColour (kWall.withAlpha (0.18f)); g.fillPath (fill); g.setColour (kWall); g.strokePath (p, juce::PathStrokeType (1.8f));
    const float fm = 20.0f * std::pow (1000.0f, std::fmod (t * 0.25f, 1.0f)); g.setColour (kText); g.fillEllipse (fx (fm) - 3.0f, yd (db (fm)) - 3.0f, 6.0f, 6.0f);
    g.setColour (kTextDim); g.setFont (mono (8.0f));
    g.drawText ("20", a.withTrimmedTop (a.getHeight() + 2.0f).withHeight (11.0f), juce::Justification::centredLeft, false);
    g.drawText ("20K", a.withTrimmedTop (a.getHeight() + 2.0f).withHeight (11.0f), juce::Justification::centredRight, false);
    g.drawText (juce::String (juce::roundToInt (fc)) + " HZ", a.withHeight (11.0f).translated (3.0f, 1.0f), juce::Justification::topLeft, false);
}

void VaneConsole::drawFlyGraph (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace sk::game;
    title (g, r, "LEVEL AND PITCH ALONG THE PASS");
    const auto a = r.reduced (12.0f, 30.0f).withTrimmedBottom (16.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (a, 3.0f);
    grid (g, a, 8, 4);
    const float D = typed.getParam (pFlyDist), h = typed.getParam (pFlyReach) * kD2R, T = typed.getParam (pFlyTime), dopp = typed.getParam (pFlyDopp) * 0.01f;
    const float v = 2.0f * D * std::tan (h) / std::max (0.1f, T);
    auto S = [&] (float p) { return std::tan (h) * (2.0f * p - 1.0f); };
    auto lvl = [&] (float p) { return 20.0f * std::log10 (1.0f / std::sqrt (1.0f + S (p) * S (p))); };
    auto pit = [&] (float p) { const float s = S (p); return -(v * s / std::sqrt (1.0f + s * s)) / 343.0f * dopp; };         // ratio - 1 (up while it comes, down once past)
    const float pmax = std::max (0.01f, std::abs (pit (0.0f)) * 1.1f);
    auto yl = [&] (float db) { return a.getBottom() - a.getHeight() * (juce::jlimit (-24.0f, 0.0f, db) + 24.0f) / 24.0f; };
    auto yp = [&] (float q) { return a.getCentreY() - a.getHeight() * 0.5f * q / pmax; };
    g.setColour (kTextDim.withAlpha (0.4f)); g.drawHorizontalLine ((int) a.getCentreY(), a.getX(), a.getRight());
    juce::Path pl, pp;
    for (int k = 0; k <= 60; ++k) { const float u = (float) k / 60.0f, x = a.getX() + a.getWidth() * u; if (k == 0) { pl.startNewSubPath (x, yl (lvl (u))); pp.startNewSubPath (x, yp (pit (u))); } else { pl.lineTo (x, yl (lvl (u))); pp.lineTo (x, yp (pit (u))); } }
    g.setColour (kLit); g.strokePath (pl, juce::PathStrokeType (1.8f)); g.setColour (kFly); g.strokePath (pp, juce::PathStrokeType (1.8f));
    const float pos = haveView ? view.flyPos : 0.0f, x = a.getX() + a.getWidth() * pos;
    g.setColour (kText.withAlpha (0.5f)); g.fillRect (x - 0.5f, a.getY(), 1.0f, a.getHeight());
    g.setColour (kLit); g.fillEllipse (x - 3.0f, yl (lvl (pos)) - 3.0f, 6.0f, 6.0f); g.setColour (kFly); g.fillEllipse (x - 3.0f, yp (pit (pos)) - 3.0f, 6.0f, 6.0f);
    g.setFont (mono (8.0f)); g.setColour (kLit); g.drawText ("LEVEL", a.withHeight (11.0f).translated (3.0f, 1.0f), juce::Justification::topLeft, false);
    g.setColour (kFly); g.drawText ("PITCH " + juce::String (pit (0.0f) * 100.0f, 1) + "% TO " + juce::String (pit (1.0f) * 100.0f, 1) + "%", a.withTrimmedTop (a.getHeight() - 12.0f), juce::Justification::bottomLeft, false);
    g.setColour (kTextDim); g.drawText (juce::String (T, 1) + " S", a.withTrimmedTop (a.getHeight() + 2.0f).withHeight (11.0f), juce::Justification::centredRight, false);
}

void VaneConsole::drawSpeakers (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace sk::game;
    title (g, r, "WHAT EACH SPEAKER IS DOING");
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
        g.setColour (kTextDim); g.setFont (mono (8.0f)); g.drawText (hz >= 1000.0f ? juce::String (hz / 1000.0f, 1) + "K" : juce::String (juce::roundToInt (hz)), col.withTrimmedTop (col.getHeight() - 24.0f).withHeight (12.0f), juce::Justification::centred, false);
    }
    g.setColour (kWall); g.setFont (mono (8.0f)); g.drawText ("WALL", a.withTrimmedTop (a.getHeight() - 11.0f).withTrimmedLeft (4.0f), juce::Justification::bottomLeft, false);
    g.setColour (kFly); g.drawText ("FLIGHT", a.withTrimmedTop (a.getHeight() - 11.0f).withTrimmedLeft (44.0f), juce::Justification::bottomLeft, false);
}

//==============================================================================
VaneConsole::VaneConsole (VaneProcessor& p) : Console (p, "Vane", "Surround filter", kW, kH), typed (p), sound (p, Dsp::kMaxSeconds), set (p, "Vane", passJob)
{
    footFaders (pMix, pOutput);                                                     // Mix and Output, long faders at the foot of every page

    //==========================================================================
    // MAIN. A tall glass: the room in the middle (drag a dot for its cutoff, drag the room for the Orbit), Kind, Mode, Cutoff, Reso down the left
    // and Drive, Orbit, Orbit Rate, Orbit Angle down the right. Under it the room's place and the Orbit's keys, Vane's status and hex, the speakers.
    {
        const juce::Rectangle<int> G (30, 72, 840, 300);
        const auto P = padRect (G);
        panel ({ 20, 64, 860, 316 });
        roomScreen = glass (G, [this] (juce::Graphics& g, juce::Rectangle<float> pad) { drawRoom (g, pad.reduced (1.5f)); });
        choiceCell (cellRect (G, false, 0, 4), "KIND", pKind);
        choiceCell (cellRect (G, false, 1, 4), "MODE", pMode);
        valueCell (cellRect (G, false, 2, 4), "CUTOFF", pCut);
        valueCell (cellRect (G, false, 3, 4), "RESO", pReso);
        valueCell (cellRect (G, true, 0, 4), "DRIVE", pDrive);
        valueCell (cellRect (G, true, 1, 4), "ORBIT", pOrbit);
        valueCell (cellRect (G, true, 2, 4), "ORBIT RATE", [this] { return typed.getParam (pSync) > 0.5f ? (int) pDiv : (int) pRate; },
                   [this] { return typed.getParam (pOrbHold) > 0.5f && typed.getParam (pSync) < 0.5f; });
        valueCell (cellRect (G, true, 3, 4), "ORBIT ANGLE", pOrbAngle);
        hit = std::make_unique<Hit> (*this, p);
        hit->setBounds (P);
        addAndMakeVisible (*hit); reg (*hit);
    }
    // the room: where the filter sits in it, the Orbit's sync and hold, the LFE, the headphone preview
    card ({ 20, 388, 280, 152 }, "THE ROOM");
    dial (pFrontBack, "Front/Back", { 28, 408, 88, 82 }); dial (pLeftRight, "Left/Right", { 116, 408, 88, 82 }); dial (pPhase, "Phase", { 204, 408, 88, 82 });
    toggleKey (pSync, "ORBIT SYNC", { 28, 494, 130, 20 }, 9.0f); toggleKey (pOrbHold, "HOLD ORBIT", { 162, 494, 130, 20 }, 9.0f);
    toggleKey (pLfe, "LFE TOO", { 28, 516, 130, 20 }, 9.0f); toggleKey (pPreview, "HEADPHONES", { 162, 516, 130, 20 }, 9.0f);
    // Vane: what it is doing, and the filter's hex
    card ({ 308, 388, 330, 152 }, "VANE");
    statusScreen = screen ({ 316, 410, 206, 122 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawStatus (g, r); });
    hexScreen = screen ({ 526, 410, 104, 122 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawHex (g, r); });
    // the speakers, each its own cutoff (in octaves)
    card ({ 646, 388, 234, 152 }, "THE SPEAKERS (OCTAVES)");
    for (int i = 0; i < 8; ++i) dial (pS0 + i, kSpeaker[i], { 654 + (i % 4) * 56, 406 + (i / 4) * 66, 56, 64 });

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
        valueCell (cellRect (G, false, 0), "RESO F/B", pResoFB);
        valueCell (cellRect (G, false, 1), "SMOOTH", pSmooth);
        valueCell (cellRect (G, false, 2), "PHASE SPREAD", pPhaseSpread);
        valueCell (cellRect (G, true, 0), "FOLLOW AMOUNT", pFolAmt);
        valueCell (cellRect (G, true, 1), "FOLLOW ATTACK", pFolAtk);
        valueCell (cellRect (G, true, 2), "FOLLOW RELEASE", pFolRel);
        auto h = std::make_unique<Hit> (*this, p);
        h->setBounds (P.withWidth ((int) split)); addAndMakeVisible (*h); reg (*h);
        extraHits.push_back (std::move (h));
    }
    card ({ 20, 352, 300, 188 }, "THE SPEAKERS");
    toggleKey (pLinkPairs, "LINK PAIRS", { 28, 374, 140, 24 }, 9.5f); toggleKey (pLfeFollow, "LFE FOLLOWS", { 172, 374, 140, 24 }, 9.5f);
    toggleKey (pLfeMute, "MUTE THE LFE", { 28, 402, 140, 24 }, 9.5f); toggleKey (pStereo, "STEREO FIRST", { 172, 402, 140, 24 }, 9.5f);
    {
        static const char* nm[8] = { "L", "R", "C", "LFE", "Ls", "Rs", "Lsr", "Rsr" };
        label ("SOLO", { 28.0f, 432.0f, 100.0f, 11.0f }, true);
        for (int i = 0; i < 8; ++i) toggleKey (pSolo0 + i, juce::String (nm[i]), { 28 + (i % 4) * 72, 446 + (i / 4) * 28, 68, 24 }, 9.5f);
        key ("EXPORT >", { 28, 504, 284, 28 }, 10.5f, [] { return false; }, [this] { setPage (2); }, "Make a pass or a sweep of your own sound through the filter, as a file for each speaker.");
    }
    card ({ 328, 352, 272, 188 }, "THE ORBIT'S PATH");
    cycleKey (pPath, { 336, 374, 256, 24 });
    screen ({ 336, 402, 150, 130 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawPath (g, r); });
    dial (pOrbAngle, "Orbit Angle", { 492, 400, 100, 100 });
    toggleKey (pOrbHold, "HOLD ORBIT", { 492, 506, 100, 26 }, 9.0f);
    card ({ 608, 352, 272, 188 }, "MOVEMENT FROM THE SOUND");
    screen ({ 616, 374, 256, 124 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawFollow (g, r); });
    cycleKey (pFolWho, { 616, 504, 256, 28 });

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
        choiceCell (cellRect (G, false, 0), "PASS", pPassKind);
        choiceCell (cellRect (G, false, 1), "LAYOUT", pPassLayout);
        valueCell (cellRect (G, false, 2), "TURNS", pTurns, [this] { return juce::roundToInt (typed.getParam (pPassKind)) != 1; });
        toggleCell (cellRect (G, true, 0), "HEADPHONES FILE", pPassBin);
        actionCell (cellRect (G, true, 1), "INPUT", [this] { return juce::String (haveView && view.recording ? "RECORDING" : (haveView && view.armed ? "ARMED..." : "ARM")); },
                    [] { return juce::String ("CLICK"); }, [this] { return haveView && (view.armed || view.recording); }, [this] { typed.sendCommand (0); },
                    "Arm, then play the sound on the track (or drop a file on the window): it is kept with the session.");
        actionCell (cellRect (G, true, 2), "FORGET", [] { return juce::String ("FORGET"); }, [] { return juce::String ("THE SOUND"); }, [] { return false; }, [this] { sound.forget(); },
                    "Throw the kept sound away.");
    }
    card ({ 20, 438, 560, 102 }, "THE PASS");
    screen ({ 28, 460, 544, 72 }, [this] (juce::Graphics& g, juce::Rectangle<float> r)
    { g.setColour (kTextDim); g.setFont (mono (9.0f));
      g.drawFittedText ("PASS: the sound goes through the filter once with the orbit standing still at its Phase; every speaker is saved as its own file.\nSWEEP: the orbit turns Turns times over the length of the sound.\nFLY-BY: your sound flies past you once over its own length, on the path set on the GAME page.\nThe LFE file is the low channel only. HEADPHONES FILE adds a stereo fold of the whole pass.", r.reduced (10.0f, 6.0f).toNearestInt(), juce::Justification::topLeft, 8); });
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
    gameBand (pOcc, "Occlusion");                                               // the game dial, THE GAME SENDS, Distance (SkGameBand.h)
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
        valueCell (cellRect (G, false, 0), "OCCLUSION", pOcc);
        valueCell (cellRect (G, false, 1), "WALL WIDTH", pOccWidth);
        valueCell (cellRect (G, false, 2), "LEAK", pOccLeak);
        valueCell (cellRect (G, true, 0), "TIME", pFlyTime);
        valueCell (cellRect (G, true, 1), "CLOSEST", pFlyDist);
        valueCell (cellRect (G, true, 2), "REACH", pFlyReach);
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
            if (fp[i] == pFlyPos) d->greyOn = [this] { return typed.getParam (pFlyAuto) > 0.5f; };
        }
    }
    key ("FIRE", { 300, 434, 132, 28 }, 11.0f, [] { return false; },
         [this] { typed.setParamFromUi (pFly, 1.0f); typed.setParamFromUi (pFlyAuto, 1.0f); typed.sendCommand (1); },
         "Start the pass now: the source flies by over the Time (with LOOP on, again and again).");
    toggleKey (pFlyLoop, "LOOP", { 300, 468, 132, 28 }, 10.5f);
    key ("AUTO", { 300, 502, 132, 28 }, 10.5f, [this] { return typed.getParam (pFlyAuto) > 0.5f; },
         [this] { typed.setParamFromUi (pFly, 1.0f); typed.setParamFromUi (pFlyAuto, typed.getParam (pFlyAuto) > 0.5f ? 0.0f : 1.0f); },
         "On: FIRE starts the flight and it runs for the Time (a game fires it). Off: Position places the source on its path by hand, all the time (a game can drive that).");
    screen ({ 448, 412, 212, 128 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawSpeakers (g, r); });
    screen ({ 668, 412, 212, 128 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { sk::game::title (g, r, "EVERY SPEAKER"); sk::game::drawMeters (g, r.withTrimmedTop (20.0f).reduced (6.0f, 3.0f), meters); });
    beginPage (0);
    enable3D (VaneAssets::getNamedResource, "Vane");                       // the 3D look (a test, off by default): plates for every page in Assets/
}
