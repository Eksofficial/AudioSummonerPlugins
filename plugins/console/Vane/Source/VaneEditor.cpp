#include "VaneEditor.h"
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
// the mouse over the room: drag a dot up (brighter) or down (darker), double-click to reset, wheel to step
class VaneConsole::Hit : public juce::Component
{
public:
    Hit (VaneConsole& o, sk::SkProcessorBase& p) : owner (o), proc (p) { setMouseCursor (juce::MouseCursor::UpDownResizeCursor); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        slot = pick (e.position);
        if (slot < 0) return;
        prm = proc.state->getParameter (proc.info (pS0 + slot).id);
        if (prm == nullptr) return;
        start = proc.getParam (pS0 + slot); prm->beginChangeGesture();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (slot < 0 || prm == nullptr) return;
        const float v = juce::jlimit (-4.0f, 4.0f, start - (float) e.getDistanceFromDragStartY() / (e.mods.isShiftDown() ? 400.0f : 40.0f));
        prm->setValueNotifyingHost (prm->convertTo0to1 (v));
    }
    void mouseUp (const juce::MouseEvent&) override { if (slot >= 0 && prm != nullptr) prm->endChangeGesture(); slot = -1; prm = nullptr; }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int s = pick (e.position);
        if (s < 0) return;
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
    int pick (juce::Point<float> p) const
    {
        int best = -1; float bd = 22.0f;
        const auto r = getLocalBounds().toFloat().reduced (1.5f);
        for (int k = 0; k < 8; ++k)
        {
            if (! owner.active (k)) continue;
            const float d = p.getDistanceFrom (owner.speakerAt (r, k));
            if (d < bd) { bd = d; best = k; }
        }
        return best;
    }
    VaneConsole& owner;
    sk::SkProcessorBase& proc;
    juce::RangedAudioParameter* prm = nullptr;
    int slot = -1;
    float start = 0.0f;
};

//==============================================================================
bool VaneConsole::active (int slot) const { return ! haveView || slot < view.slots; }

juce::Point<float> VaneConsole::speakerAt (juce::Rectangle<float> r, int slot) const
{
    const auto c = r.getCentre(); const float R = std::min (r.getWidth() * 0.43f, r.getHeight() * 0.40f);
    const int slots = haveView ? view.slots : 8;
    if (slot == 3) return { c.x + R * 0.0f, c.y - R * 0.40f };                       // the sub sits between the listener and the front
    const double a = Dsp::angleOf (slot, slots);
    return { c.x + R * (float) std::sin (a), c.y - R * (float) std::cos (a) };
}

void VaneConsole::drawRoom (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto c = r.getCentre(); const float R = std::min (r.getWidth() * 0.43f, r.getHeight() * 0.40f);
    g.setColour (kText); g.setFont (mono (11.0f));
    g.drawText (">> THE ROOM . " + juce::String (haveView ? (view.slots >= 8 ? "7.1" : view.slots >= 6 ? "5.1" : view.slots == 2 ? "STEREO" : "MONO") : "7.1"),
                r.withHeight (26.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    g.setColour (kTextDim); g.setFont (mono (9.0f));
    g.drawText ("DRAG A DOT UP OR DOWN: ITS OWN CUTOFF", r.withTrimmedTop (r.getHeight() - 20.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    // rings and the front mark
    for (float f : { 0.5f, 1.0f }) { g.setColour (kTextDim.withAlpha (0.22f)); g.drawEllipse (c.x - R * f, c.y - R * f, R * 2.0f * f, R * 2.0f * f, 1.0f); }
    g.setColour (kTextDim.withAlpha (0.5f)); g.drawText ("FRONT", juce::Rectangle<float> (c.x - 30.0f, c.y - R - 24.0f, 60.0f, 12.0f), juce::Justification::centred, false);
    // the bright spot of the Orbit
    if (haveView && typed.getParam (pOrbit) > 0.01f)
    {
        const double a = view.orbit;
        const juce::Point<float> tip (c.x + R * 1.12f * (float) std::sin (a), c.y - R * 1.12f * (float) std::cos (a));
        juce::Path wedge; wedge.startNewSubPath (c);
        for (int i = -6; i <= 6; ++i) { const double b = a + i * 0.06; wedge.lineTo (c.x + R * 1.05f * (float) std::sin (b), c.y - R * 1.05f * (float) std::cos (b)); }
        wedge.closeSubPath();
        g.setColour (sk::slate::ember.withAlpha (dark ? 0.16f : 0.0f)); g.fillPath (wedge);
        g.setColour ((dark ? sk::slate::emberHi : kLit).withAlpha (0.45f)); g.drawLine (c.x, c.y, tip.x, tip.y, 1.0f);
        sk::slate::halo (g, tip, 10.0f, dark ? sk::slate::glow : kLit, 0.7f);
    }
    g.setColour (kText.withAlpha (0.8f)); g.fillEllipse (c.x - 3.0f, c.y - 3.0f, 6.0f, 6.0f);                          // the listener
    static const char* const nm[8] = { "L", "R", "C", "LFE", "LS", "RS", "LB", "RB" };
    for (int k = 0; k < 8; ++k)
    {
        const bool on = active (k);
        const auto p = speakerAt (r, k);
        const float lv = haveView ? juce::jlimit (0.0f, 1.0f, (20.0f * std::log10 (std::max (view.level[(size_t) k], 1.0e-4f)) + 54.0f) / 54.0f) : 0.0f;
        const double hz = haveView ? view.cutHz[(size_t) k] : (double) typed.getParam (pCut);
        const float pos = (float) juce::jlimit (0.0, 1.0, sk::Meridian::normOf (hz));
        const auto col = dark ? sk::slate::emberHi : kLit;
        const float al = on ? 1.0f : 0.25f;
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
        if (on)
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
    auto* k = key ({}, b, 9.5f, [] { return false; }, [this, param] { const int n = typed.info (param).numChoices; if (n > 0) typed.setParamFromUi (param, (float) ((juce::roundToInt (typed.getParam (param)) + 1) % n)); }, typed.paramHelp (param) + " Click to change.");
    cycles.push_back ({ k, param }); return k;
}

void VaneConsole::tick()
{
    if (typed.copyView (view)) haveView = true;
    for (auto& c : cycles)
    {
        const auto& pi = typed.info (c.second); const int i = juce::roundToInt (typed.getParam (c.second));
        const juce::String t = juce::isPositiveAndBelow (i, pi.numChoices) ? juce::String (pi.choices[i]).toUpperCase() : juce::String();
        if (c.first->text != t) { c.first->text = t; c.first->repaint(); }
    }
}

//==============================================================================
VaneConsole::VaneConsole (VaneProcessor& p) : Console (p, "Vane", "Surround filter"), typed (p)
{
    // the plates
    panel ({ 20, 64, 262, 118 });
    panel ({ 20, 190, 262, 162 });
    panel ({ 290, 64, 430, 288 });
    panel ({ 728, 64, 152, 140 });
    panel ({ 728, 212, 152, 140 }, true);
    panel ({ 20, 362, 424, 230 });
    panel ({ 452, 362, 428, 230 });
    label ("BLEND", { 740, 215, 100, 12 });
    label ("THE FILTER AND THE ROOM", { 34, 367, 260, 14 });
    label ("THE SPEAKERS  (EACH ITS OWN CUTOFF, IN OCTAVES)", { 466, 367, 400, 14 });

    statusScreen = screen ({ 28, 72, 246, 102 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawStatus (g, r); });
    roomScreen = screen ({ 298, 72, 414, 272 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawRoom (g, r); });
    hexScreen = screen ({ 736, 72, 136, 124 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawHex (g, r); });
    hit = std::make_unique<Hit> (*this, p);
    hit->setBounds (roomScreen->getBounds());
    addAndMakeVisible (*hit); reg (*hit);

    // type, mode, the orbit's turn, the LFE
    choiceKeys (pKind, { "OTA", "Ladder", "Comb", "Formant" }, { 28, 198, 60, 26 }, 62, 0, 9.0f);
    choiceKeys (pMode, { "LP", "HP", "BP", "Notch" }, { 28, 232, 60, 26 }, 62, 0, 10.5f);
    toggleKey (pSync, "ORBIT SYNC", { 28, 266, 246, 26 }, 10.0f);
    toggleKey (pLfe, "FILTER THE LFE TOO", { 28, 300, 246, 26 }, 10.5f);

    // the filter and the room
    {
        const int ps[8] = { pCut, pReso, pDrive, pPhase, pFrontBack, pLeftRight, pOrbit, pRate };
        const char* nm[8] = { "Cutoff", "Reso", "Drive", "Phase", "Front/Back", "Left/Right", "Orbit", "Orbit Rate" };
        for (int i = 0; i < 8; ++i)
        {
            auto* d = dial (ps[i], nm[i], { 28 + (i % 4) * 102, 388 + (i / 4) * 100, 100, 94 });
            if (ps[i] == pRate) { d->altIndex = pDiv; d->altLabel = "One Turn"; d->altOn = [this] { return typed.getParam (pSync) > 0.5f; }; }
        }
    }
    // the speakers
    for (int i = 0; i < 8; ++i) dial (pS0 + i, kSpeaker[i], { 462 + (i % 4) * 104, 388 + (i / 4) * 100, 100, 94 });
    dial (pMix, "Mix", { 736, 228, 68, 70 }); dial (pOutput, "Output", { 804, 228, 68, 70 });

    //==========================================================================
    // PAGE 2: the speakers' cutoffs and links, the orbit path, a monitor, movement from the sound
    beginPage (1);
    panel ({ 20, 64, 500, 346 }); panel ({ 528, 64, 352, 168 }); panel ({ 528, 242, 352, 168 }); panel ({ 20, 420, 860, 168 });
    label ("THE SPEAKERS", { 34, 69, 260, 14 }); label ("THE ORBIT'S PATH", { 542, 69, 260, 14 }); label ("MONITOR", { 542, 247, 200, 14 }); label ("MOVEMENT FROM THE SOUND", { 34, 425, 300, 14 });
    screen ({ 28, 88, 484, 170 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawCutoffs (g, r); });
    toggleKey (pLinkPairs, "LINK PAIRS", { 28, 268, 150, 28 }, 10.0f); toggleKey (pLfeFollow, "LFE FOLLOWS", { 28, 300, 150, 28 }, 10.0f); toggleKey (pLfeMute, "MUTE THE LFE", { 28, 332, 150, 28 }, 10.0f); toggleKey (pStereo, "STEREO FIRST", { 28, 366, 150, 28 }, 10.0f);
    dial (pResoFB, "Reso F/B", { 188, 266, 96, 100 }); dial (pSmooth, "Smooth", { 290, 266, 96, 100 });
    {
        auto* n = screen ({ 392, 266, 120, 136 }, [this] (juce::Graphics& g, juce::Rectangle<float> r)
        { g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawFittedText ("Pairs share one offset; the LFE can follow the average. Reso F/B makes the rear more resonant. Smooth is how fast a cutoff glides.", r.reduced (8.0f, 6.0f).toNearestInt(), juce::Justification::topLeft, 8); }); (void) n;
    }
    cycleKey (pPath, { 536, 90, 336, 26 });
    screen ({ 536, 122, 190, 102 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawPath (g, r); });
    dial (pPhaseSpread, "Phase spread", { 736, 122, 130, 102 });
    {
        static const char* nm[8] = { "L", "R", "C", "LFE", "Ls", "Rs", "Lsr", "Rsr" };
        for (int i = 0; i < 8; ++i) toggleKey (pSolo0 + i, juce::String (nm[i]), { 536 + (i % 4) * 84, 272 + (i / 4) * 34, 78, 28 }, 10.0f);
        auto* n = screen ({ 536, 344, 336, 58 }, [this] (juce::Graphics& g, juce::Rectangle<float> r)
        { g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawFittedText ("SOLO: hear one speaker (or a few) alone to set its cutoff. With any soloed, the others are silent.", r.reduced (8.0f, 6.0f).toNearestInt(), juce::Justification::topLeft, 4); }); (void) n;
    }
    screen ({ 28, 444, 380, 136 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawFollow (g, r); });
    dial (pFolAmt, "Amount", { 424, 446, 100, 100 }); dial (pFolAtk, "Attack", { 528, 446, 100, 100 }); dial (pFolRel, "Release", { 632, 446, 100, 100 });
    cycleKey (pFolWho, { 740, 462, 132, 28 });
    {
        auto* n = screen ({ 424, 552, 448, 28 }, [this] (juce::Graphics& g, juce::Rectangle<float> r)
        { g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawFittedText ("The level of the input moves the cutoffs (negative closes them). Moves: all speakers, the rear ones or the front ones.", r.reduced (8.0f, 3.0f).toNearestInt(), juce::Justification::topLeft, 2); }); (void) n;
    }
    beginPage (0);
}
