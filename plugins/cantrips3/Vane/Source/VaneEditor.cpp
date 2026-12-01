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

void VaneConsole::tick() { if (typed.copyView (view)) haveView = true; }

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
    addAndMakeVisible (*hit);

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
}
