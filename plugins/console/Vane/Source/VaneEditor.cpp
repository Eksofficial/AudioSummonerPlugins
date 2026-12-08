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
    auto* k = key ({}, b, 9.5f, [] { return false; }, [this, param] { sk::slate::pickChoice (typed, param, cycles); }, typed.paramHelp (param) + (typed.info (param).numChoices > 2 ? " Click to choose." : " Click to change."));
    cycles.push_back ({ k, param }); return k;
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
    { float m8[8]; const int mk = typed.copyMeters (m8); meters.update (m8, mk); }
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
    const int lat = d.getLatencySamples(), tail = (int) (0.4 * s.rate), N = len + lat + tail;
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
        g.drawFittedText ("Drop a sound file here, or press ARM INPUT and play the sound on the track. The pass is made from it.", w.toNearestInt(), juce::Justification::centred, 3);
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
    toggleKey (pSync, "ORBIT SYNC", { 28, 264, 246, 24 }, 10.0f);
    toggleKey (pLfe, "FILTER THE LFE TOO", { 28, 290, 246, 24 }, 10.0f);
    toggleKey (pPreview, "HEADPHONES (PREVIEW)", { 28, 316, 246, 24 }, 10.0f);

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
    thirdPageKey ("GAME", "The GAME page: the controls a game can drive, with their graphs and the 7.1 meters.");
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
        toggleKey (pPassBin, "HEADPHONES FILE TOO", { 536, 340, 164, 28 }, 9.0f);
        key ("EXPORT >", { 708, 340, 164, 28 }, 11.0f, [] { return false; }, [this] { setPage (2); }, "Make a pass or a sweep of your own sound through the filter, as a file for each speaker.");
        screen ({ 536, 374, 336, 28 }, [this] (juce::Graphics& g, juce::Rectangle<float> r)
        { g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawFittedText ("SOLO hears one speaker alone. EXPORT makes files from your own sound.", r.reduced (8.0f, 3.0f).toNearestInt(), juce::Justification::centredLeft, 2); });
    }
    screen ({ 28, 444, 380, 136 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawFollow (g, r); });
    dial (pFolAmt, "Amount", { 424, 446, 100, 100 }); dial (pFolAtk, "Attack", { 528, 446, 100, 100 }); dial (pFolRel, "Release", { 632, 446, 100, 100 });
    cycleKey (pFolWho, { 740, 462, 132, 28 });
    {
        auto* n = screen ({ 424, 552, 448, 28 }, [this] (juce::Graphics& g, juce::Rectangle<float> r)
        { g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawFittedText ("The level of the input moves the cutoffs (negative closes them). Moves: all speakers, the rear ones or the front ones.", r.reduced (8.0f, 3.0f).toNearestInt(), juce::Justification::topLeft, 2); }); (void) n;
    }
    key ("GAME >", { 20, 594, 860, 26 }, 11.0f, [] { return false; }, [this] { setPage (3); }, "A wall that muffles the speakers on one side (Occlusion), and a Fly-by: the sound passes you on a path with Doppler. One value each for a game to drive.");
    //==========================================================================
    // PAGE 3: EXPORT. Your sound through the filter with the orbit at work, one file per speaker (and a headphone fold)
    beginPage (2);
    panel ({ 20, 64, 430, 524 }); panel ({ 458, 64, 422, 250 }); panel ({ 458, 322, 422, 266 });
    label ("YOUR SOUND", { 34, 69, 200, 14 }); label ("THE PASS", { 472, 69, 200, 14 }); label ("FILES", { 472, 327, 200, 14 });
    screen ({ 28, 88, 414, 190 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawSound (g, r); });
    armKey = key ("ARM INPUT", { 28, 288, 200, 30 }, 11.5f, [this] { return haveView && (view.armed || view.recording); }, [this] { typed.sendCommand (0); },
                  "Arm, then play the sound on the track (or drop a file on the window): it is kept with the session.");
    key ("< EXTRAS", { 236, 288, 100, 30 }, 10.0f, [] { return false; }, [this] { setPage (1); }, "Back to the extras page.");
    key ("FORGET", { 342, 288, 100, 30 }, 10.0f, [] { return false; }, [this] { sound.forget(); }, "Throw the kept sound away.");
    screen ({ 28, 326, 414, 254 }, [this] (juce::Graphics& g, juce::Rectangle<float> r)
    { g.setColour (kTextDim); g.setFont (mono (9.0f));
      g.drawFittedText ("PASS: the sound goes through the filter once with the orbit standing still at its Phase; every speaker is saved as its own file.\n\nSWEEP: the orbit turns Turns times over the length of the sound, so each file holds the sound as that speaker hears it as the filter travels the room.\n\nFLY-BY: your sound flies past you once over its own length, on the path set on the GAME page (level, dullness and Doppler follow the distance), one file for each speaker.\n\nThe filter, the room and the extras are the ones you have set. The LFE file is the low channel only. HEADPHONES FILE TOO adds a stereo fold of the whole pass.", r.reduced (10.0f, 8.0f).toNearestInt(), juce::Justification::topLeft, 12); });
    choiceKeys (pPassKind, { "Pass", "Sweep", "Fly-by" }, { 466, 90, 96, 28 }, 100, 0, 10.0f);
    dial (pTurns, "Turns", { 776, 86, 90, 100 });
    cycleKey (pPassLayout, { 466, 150, 210, 28 });
    toggleKey (pPassBin, "HEADPHONES FILE TOO", { 466, 190, 210, 28 }, 9.5f);
    chip.monoFace = true; chip.readyText = "DRAG THE FILES"; chip.busyText = "RENDERING...";
    chip.files = [this] { return set.files(); };
    chip.busy = [this] { return sound.seconds() > 0.0f && set.busy(); };
    chip.onDragged = [this] (const std::vector<juce::File>& f) { set.keep (f); };
    chip.setTooltip ("Drag the files into your DAW or game project: one mono file for each speaker. Right-click to save a copy.");
    chip.setBounds (466, 262, 406, 40); addAndMakeVisible (chip); reg (chip);
    screen ({ 466, 352, 406, 228 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawFiles (g, r); });
    //==========================================================================
    // PAGE 4: GAME. The wall (Occlusion) and the fly-by
    beginPage (3);
    panel ({ 20, 64, 500, 346 }); panel ({ 528, 64, 352, 168 }); panel ({ 528, 242, 352, 168 }); panel ({ 20, 420, 860, 168 });
    label ("OCCLUSION", { 34, 69, 260, 14 }); label ("FLY-BY", { 542, 69, 260, 14 }); label ("THE PASS", { 542, 247, 200, 14 }); label ("THE SPEAKERS AND THE OUTPUT", { 34, 425, 360, 14 });
    screen ({ 28, 88, 290, 318 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawGameRoom (g, r); });
    {
        roomTouch.setBounds (28, 88, 290, 318);
        auto setSide = [this] (juce::Point<float> p)
        {
            const auto G = roomGeom ({ 0.0f, 0.0f, 290.0f, 318.0f }); const float dx = p.x - G.c.x, dy = p.y - G.c.y;
            if (dx * dx + dy * dy < 100.0f) return;
            typed.setParamFromUi (pOccSide, std::round (std::atan2 (dx, -dy) / kD2R));
        };
        roomTouch.onDown = setSide; roomTouch.onDrag = setSide;
        roomTouch.setTooltip ("Drag round the room: the wall goes to that side.");
        addAndMakeVisible (roomTouch); reg (roomTouch);
    }
    dial (pOcc, "Occlusion", { 326, 92, 90, 90 }); dial (pOccWidth, "Wall width", { 420, 92, 90, 90 });
    dial (pOccSide, "Wall side", { 326, 186, 90, 90 }); dial (pOccLeak, "Leak", { 420, 186, 90, 90 });
    screen ({ 326, 282, 186, 124 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawWall (g, r); });
    dial (pFlyTime, "Time", { 534, 88, 84, 86 }); dial (pFlyDist, "Closest", { 620, 88, 84, 86 }); dial (pFlyReach, "Reach", { 706, 88, 84, 86 }); dial (pFlyDopp, "Doppler", { 792, 88, 84, 86 });
    key ("FIRE", { 536, 190, 100, 30 }, 11.0f, [] { return false; }, [this] { typed.sendCommand (1); }, "Start the pass now (with Fly-by and Auto on): the source flies by over the Time.");
    toggleKey (pFly, "FLY-BY", { 642, 190, 110, 30 }, 10.5f); toggleKey (pFlyAuto, "AUTO", { 758, 190, 114, 30 }, 10.5f);
    screen ({ 536, 266, 236, 138 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawFlyGraph (g, r); });
    dial (pFlyAxis, "Pass side", { 776, 262, 96, 72 }); dial (pFlyPos, "Position", { 776, 336, 96, 72 });
    screen ({ 28, 444, 560, 138 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawSpeakers (g, r); });
    screen ({ 596, 444, 276, 138 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { sk::game::title (g, r, "EVERY SPEAKER"); sk::game::drawMeters (g, r.withTrimmedTop (20.0f).reduced (6.0f, 3.0f), meters); });
    key ("< EXTRAS", { 20, 594, 860, 26 }, 11.0f, [] { return false; }, [this] { setPage (1); }, "Back to the extras page.");
    beginPage (0);

    // ---- the path strip above every page; the status, the room and the hex are the shared graph
    PathSetup ps;
    ps.splitY = 183; ps.stretch = { statusScreen, roomScreen, hexScreen, hit.get() };
    ps.topDraw = [this] (juce::Graphics& g, juce::Rectangle<float> r)
    {
        drawStatus (g, r.withWidth (250.0f));
        drawRoom (g, r.withTrimmedLeft (258.0f));
    };
    ps.inLevel = [this] { return haveView ? view.inLevel : 0.0f; };
    ps.blocks = [this] { return pathBlocks(); };
    pathBits = { 0, 1, 1, 2 };                                                                       // main, extras, export (an extras page), game
    pathStrip (std::move (ps));
    beginPage (0);
}

// one line a block: name, two short values, on / off, the pages its controls are on
std::vector<sk::path::Block> VaneConsole::pathBlocks() const
{
    using namespace sk::path;
    auto P = [this] (int i) { return typed.getParam (i); };
    auto oct = [] (float v) { return (v > 0.0f ? "+" : "") + juce::String (v, 1); };
    const int kd = juce::jlimit (0, 3, juce::roundToInt (P (pKind))), md = juce::jlimit (0, 3, juce::roundToInt (P (pMode)));
    float spread = 0.0f; for (int i = 0; i < 8; ++i) spread = juce::jmax (spread, std::abs (P (pS0 + i)));
    static const char* const modeAbbr[4] = { "LP", "HP", "BP", "NT" };
    auto hz = [] (float v) { return v >= 10000.0f ? juce::String (v / 1000.0f, 0) + "K" : (v >= 1000.0f ? juce::String (v / 1000.0f, 1) + "K" : juce::String (juce::roundToInt (v))); };
    const int pk = juce::jlimit (0, 2, juce::roundToInt (P (pPassKind))), pl = juce::jlimit (0, 2, juce::roundToInt (P (pPassLayout)));
    static const char* const passNames[3] = { "PASS", "SWEEP", "FLY-BY" };
    return {
        { "IN", "", "", true, 0, true },
        { "FILTER", juce::String (kKindNames[kd]).toUpperCase(), juce::String (modeAbbr[md]) + " " + hz (P (pCut)), true, pageMain | pageExtras },
        { "ROOM", "F/B " + oct (P (pFrontBack)), "L/R " + oct (P (pLeftRight)), std::abs (P (pFrontBack)) > 0.04f || std::abs (P (pLeftRight)) > 0.04f, pageMain },
        { "ORBIT", oct (P (pOrbit)) + " OCT", P (pSync) > 0.5f ? juce::String ("SYNC") : juce::String (juce::roundToInt (P (pRate))) + " RPM", P (pOrbit) > 0.04f, pageMain | pageExtras },
        { "SPEAKERS", spread > 0.04f ? "+-" + juce::String (spread, 1) + " OCT" : juce::String ("FLAT"), P (pLinkPairs) > 0.5f ? juce::String ("LINKED") : juce::String(), spread > 0.04f, pageMain | pageExtras },
        { "FOLLOW", oct (P (pFolAmt)) + " OCT", "ATK " + juce::String (juce::roundToInt (P (pFolAtk))), std::abs (P (pFolAmt)) > 0.04f, pageExtras },
        { "WALL", juce::String (juce::roundToInt (P (pOcc))) + "%", "LEAK " + juce::String (juce::roundToInt (P (pOccLeak))) + "%", P (pOcc) > 0.5f, pageGame },
        { "FLY-BY", P (pFly) > 0.5f ? juce::String ("ON") : juce::String ("OFF"), juce::String (P (pFlyTime), 1) + " S", P (pFly) > 0.5f, pageGame },
        { "EXPORT", passNames[pk], pk == 1 ? "x" + juce::String (juce::roundToInt (P (pTurns))) + " " + juce::String (kLayoutNames[pl]) : juce::String (kLayoutNames[pl]), sound.seconds() > 0.0f, pageExtras },
        { "MIX", juce::String (juce::roundToInt (P (pMix))) + "%", juce::String (P (pOutput), 1) + " DB", true, pageMain },
    };
}

