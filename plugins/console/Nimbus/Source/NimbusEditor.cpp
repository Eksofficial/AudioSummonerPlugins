#include "NimbusEditor.h"
#include "NimbusAssets.h"
#include "NimbusSimple.h"
#include <algorithm>
#include <cmath>

using namespace nmb;
using namespace sk::con;

juce::AudioProcessorEditor* NimbusTraits::createEditor (sk::SkProcessorBase& p)
{
    sk::con::crt = true;                                                            // heavy scanlines and animated CRT artifacts on the screens in the dark look
    setColours (juce::Colour (0xffc8f0ff), juce::Colour (0xff6fc8ff), juce::Colour (0xff10181e), juce::Colour (0xffe8f4fa), juce::Colour (0xff8aa0ae));
    skc::grimoireAccent() = { juce::Colour (0xffc8f0ff), juce::Colour (0xffeaf8ff), juce::Colour (0xffd8d2c4), juce::Colour (0xff7fd0ff) };
    auto content = std::make_unique<NimbusConsole> (static_cast<NimbusProcessor&> (p));
    return new sk::ui::ScaledEditor (p, std::move (content), NimbusConsole::kW, NimbusConsole::kH, 0.7f);
}

//==============================================================================
// the mouse over the buffer: left and right set Position (the newest sound is on the right, so Position 0 is the right-hand edge), up and down set Size
class NimbusConsole::Hit : public juce::Component
{
public:
    Hit (NimbusConsole& o, sk::SkProcessorBase& p) : owner (o), proc (p) { setMouseCursor (juce::MouseCursor::UpDownLeftRightResizeCursor); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        pp = proc.state->getParameter (proc.info (pPosition).id); ps = proc.state->getParameter (proc.info (pSize).id);
        if (pp) pp->beginChangeGesture(); if (ps) ps->beginChangeGesture();
        set (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override { set (e); }
    void mouseUp (const juce::MouseEvent&) override { if (pp) pp->endChangeGesture(); if (ps) ps->endChangeGesture(); pp = ps = nullptr; }
    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        for (int p : { pPosition, pSize })
            if (auto* q = proc.state->getParameter (proc.info (p).id)) { q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 (proc.info (p).def)); q->endChangeGesture(); }
    }
private:
    void set (const juce::MouseEvent& e)
    {
        const float u = juce::jlimit (0.0f, 1.0f, e.position.x / std::max (1.0f, (float) getWidth())), v = juce::jlimit (0.0f, 1.0f, e.position.y / std::max (1.0f, (float) getHeight()));
        if (pp) pp->setValueNotifyingHost (pp->convertTo0to1 ((1.0f - u) * 100.0f));
        if (ps) ps->setValueNotifyingHost (ps->convertTo0to1 ((1.0f - v) * 100.0f));
    }
    NimbusConsole& owner; sk::SkProcessorBase& proc;
    juce::RangedAudioParameter *pp = nullptr, *ps = nullptr;
};

int NimbusConsole::mode() const { return haveView ? view.mode : juce::jlimit (0, 3, juce::roundToInt (typed.getParam (pMode))); }

//==============================================================================
void NimbusConsole::drawMain (juce::Graphics& g, juce::Rectangle<float> r, bool compact)
{
    const int md = mode();
    const auto lit = dark ? sk::slate::emberHi : kLit;
    const juce::String q = haveView ? juce::String (kQualityNames[juce::jlimit (0, kQualities - 1, view.quality)]).toUpperCase() : juce::String ("--");
    g.setColour (kText); g.setFont (mono (11.0f));
    g.drawText (">> " + juce::String (kModeNames[md]).toUpperCase() + " . " + q, r.withHeight (26.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    const bool fz = haveView ? view.frozen : typed.getParam (pFreeze) > 0.5f;
    g.setColour (fz ? lit : kTextDim); g.setFont (mono (10.0f));
    g.drawText (fz ? "FROZEN" : "RECORDING", r.withHeight (26.0f).reduced (12.0f, 0.0f), juce::Justification::centredRight, false);

    const auto area = compact ? areaC (r) : areaOf (r);
    g.setColour (juce::Colour (0xff0a0d0f).withAlpha (0.55f)); g.fillRoundedRectangle (area, 3.0f);
    // time scale along the bottom: how far back each tick is
    const float bufSec = haveView ? view.bufSec : 1.0f, availSec = haveView ? view.availSec : 0.0f;
    g.setFont (mono (8.5f)); g.setColour (kTextDim.withAlpha (0.85f));
    for (int i = 0; i <= 4; ++i)
    {
        const float x = area.getX() + area.getWidth() * (float) i / 4.0f;
        g.setColour (kTextDim.withAlpha (0.18f)); g.fillRect (x - 0.5f, area.getY(), 1.0f, area.getHeight());
    }
    g.setColour (kTextDim.withAlpha (0.9f));
    g.drawText ("OLDEST", juce::Rectangle<float> (area.getX(), area.getBottom() + 2.0f, 60.0f, 12.0f), juce::Justification::centredLeft, false);
    g.drawText ("NOW", juce::Rectangle<float> (area.getRight() - 60.0f, area.getBottom() + 2.0f, 60.0f, 12.0f), juce::Justification::centredRight, false);
    g.drawText (juce::String (juce::jmax (availSec, 0.0f), 1) + " S OF " + juce::String (bufSec, 0) + " S", juce::Rectangle<float> (area.getCentreX() - 60.0f, area.getBottom() + 2.0f, 120.0f, 12.0f), juce::Justification::centred, false);

    // the wet sound's spectrum, faint, behind the picture of the buffer
    if (haveView)
    {
        auto fx = [&] (double f) { return area.getX() + area.getWidth() * (float) (std::log (f / sk::SpecAnalyser::kFLo) / std::log (sk::SpecAnalyser::kFHi / sk::SpecAnalyser::kFLo)); };
        auto colY = [&] (float db) { return area.getBottom() - juce::jlimit (0.0f, 1.0f, (db + 100.0f) / 92.0f) * area.getHeight(); };
        juce::Path line;
        for (int c = 0; c < sk::SpecAnalyser::kCols; ++c)
        {
            const float x = fx (sk::SpecAnalyser::colHz (c)), y = colY (view.spec[(size_t) c]);
            if (c == 0) line.startNewSubPath (x, y); else line.lineTo (x, y);
        }
        const float x0 = fx (sk::SpecAnalyser::colHz (0)), x1 = fx (sk::SpecAnalyser::colHz (sk::SpecAnalyser::kCols - 1));
        juce::Path fill (line); fill.lineTo (x1, area.getBottom()); fill.lineTo (x0, area.getBottom()); fill.closeSubPath();
        const auto mint = juce::Colour (0xff9fe0b4), amber = juce::Colour (0xffffc46b);
        g.setGradientFill (juce::ColourGradient (mint.withAlpha (md == 3 ? 0.40f : 0.16f), 0.0f, area.getY(), amber.withAlpha (0.04f), 0.0f, area.getBottom(), false));
        g.fillPath (fill);
        g.setColour (mint.withAlpha (md == 3 ? 0.9f : 0.4f)); g.strokePath (line, juce::PathStrokeType (1.2f, juce::PathStrokeType::curved));
    }

    // the buffer: its peaks, mirrored about the middle, the oldest sound on the left
    const float midY = area.getCentreY();
    if (haveView)
    {
        juce::Path wave;
        const float cw = area.getWidth() / (float) kWave;
        for (int c = 0; c < kWave; ++c)
        {
            const float a = std::sqrt (juce::jlimit (0.0f, 1.0f, view.wave[(size_t) c] * 1.2f)) * area.getHeight() * 0.46f;
            wave.addRectangle (area.getX() + cw * (float) c, midY - a, std::max (1.0f, cw - 0.5f), std::max (1.0f, a * 2.0f));
        }
        g.setColour (juce::Colour (0xff7c869b).withAlpha (fz ? 0.65f : 0.4f)); g.fillPath (wave);
        // what has not been recorded yet is dark
        const float rec = bufSec > 0.0f ? juce::jlimit (0.0f, 1.0f, availSec / bufSec) : 1.0f;
        (void) rec;
    }
    g.setColour (kTextDim.withAlpha (0.4f)); g.fillRect (area.getX(), midY - 0.5f, area.getWidth(), 1.0f);

    // the Rhythm: its pulses along the top, the one playing lit, and the picture dims in the rests
    const bool rh = haveView && view.rhMode != 0;
    if (rh && ! compact)
    {
        g.setColour (juce::Colour (0xff0a0d0f).withAlpha (0.45f * (1.0f - view.rhOpen))); g.fillRect (area);
        const float w = 9.0f; float x = area.getCentreX() - w * (float) view.steps * 0.5f;
        for (int i = 0; i < view.steps; ++i, x += w)
        {
            const bool on = view.pattern[i], cur = view.step == i; const auto hot = juce::Colour (0xffffc46b);
            const juce::Rectangle<float> c (x + 1.0f, r.getY() + (on ? 7.0f : 11.0f), w - 2.5f, on ? 11.0f : 3.0f);
            g.setColour (cur ? hot : (on ? lit.withAlpha (0.7f) : kTextDim.withAlpha (0.5f))); g.fillRect (c);
        }
    }
    // the grains: a bar where each one is reading, as wide as the piece of the buffer it covers, as high as it is loud, fading with its window; colour is its pan
    if (haveView && md != 3)
    {
        for (const auto& gr : view.gr)
        {
            if (! gr.on) continue;
            const float x = area.getRight() - gr.lag * area.getWidth();
            const float w = std::max (2.5f, gr.len * area.getWidth());
            const float env = std::sin (juce::MathConstants<float>::pi * juce::jlimit (0.0f, 1.0f, gr.prog));
            const float h = area.getHeight() * (0.14f + 0.7f * juce::jlimit (0.0f, 1.0f, gr.amp)) * (0.4f + 0.6f * env);
            const auto col = juce::Colour (0xff4fd8ff).interpolatedWith (juce::Colour (0xffff6fb5), 0.5f + 0.5f * juce::jlimit (-1.0f, 1.0f, gr.pan));
            const juce::Rectangle<float> bar (juce::jlimit (area.getX(), area.getRight() - w, x - w * 0.5f), midY - h * 0.5f, w, h);
            g.setColour (col.withAlpha (0.10f + 0.28f * env)); g.fillRoundedRectangle (bar, 2.0f);
            g.setColour (col.withAlpha (0.35f + 0.55f * env)); g.drawRoundedRectangle (bar, 2.0f, 1.0f);
        }
    }
    // the scan marker: where Position points (or where the head is in Stretch and Looping Delay)
    {
        const float hf = haveView ? view.headFrac : typed.getParam (pPosition) * 0.01f;
        const float x = area.getRight() - hf * area.getWidth();
        const float szFrac = juce::jlimit (0.02f, 0.5f, 0.02f + 0.48f * (haveView ? view.live[1] : typed.getParam (pSize) * 0.01f));
        sk::slate::halo (g, { x, midY }, 22.0f, lit, 0.30f);
        g.setColour (lit.withAlpha (0.9f)); g.fillRect (x - 1.0f, area.getY(), 2.0f, area.getHeight());
        g.setColour (lit.withAlpha (0.14f)); g.fillRect (juce::Rectangle<float> (x, area.getY(), std::min (area.getRight() - x, szFrac * area.getWidth()), area.getHeight()));   // the size of a grain, to scale of the buffer
        g.setColour (juce::Colour (0xff0a0d0c)); g.fillEllipse (x - 6.0f, area.getY() - 6.0f, 12.0f, 12.0f); g.setColour (lit); g.fillEllipse (x - 4.0f, area.getY() - 4.0f, 8.0f, 8.0f);
    }
    if (compact) { if (dark) sk::slate::cracks (g, r); return; }
    g.setColour (kTextDim); g.setFont (mono (9.0f));
    const auto foot = r.withTrimmedTop (r.getHeight() - 18.0f).reduced (12.0f, 0.0f);
    g.drawText ("DRAG: LEFT/RIGHT = POSITION   UP/DOWN = SIZE", foot, juce::Justification::centredRight, false);
    g.drawText ("POSITION " + juce::String (juce::roundToInt (typed.getParam (pPosition))) + " %   PITCH " + (typed.getParam (pPitch) > 0.0f ? "+" : "") + juce::String (typed.getParam (pPitch), 1) + " ST", foot, juce::Justification::centredLeft, false);
    if (dark) sk::slate::cracks (g, r);
}

void NimbusConsole::drawStatus (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setFont (mono (12.0f)); g.setColour (kText);
    g.drawText ("NIMBUS / " + juce::String (kModeNames[mode()]).toUpperCase(), r.withTrimmedLeft (14.0f).withHeight (26.0f).translated (0.0f, 6.0f), juce::Justification::centredLeft, false);
    g.setFont (mono (10.5f, false));
    int active = 0; if (haveView) for (const auto& gr : view.gr) if (gr.on) ++active;
    const int qi = juce::jlimit (0, kQualities - 1, juce::roundToInt (typed.getParam (pQuality)));
    const juce::String third = mode() == 3 ? juce::String (">> FRAMES  1024 / 256  SIZE " + juce::String (juce::roundToInt (typed.getParam (pSize))) + " %")
                                            : juce::String (">> GRAINS  ") + juce::String (active) + "  OVERLAP " + juce::String (haveView ? view.overlap : 0.0f, 1);
    const juce::StringArray lines
    {
        ">> BUFFER  " + juce::String (kQualityNames[qi]).toUpperCase(),
        ">> TEXTURE " + juce::String (juce::roundToInt (typed.getParam (pTexture))) + " %   SCATTER " + juce::String (juce::roundToInt (typed.getParam (pScatter))) + " %",
        third
    };
    for (int i = 0; i < lines.size(); ++i)
        g.drawText (lines[i], r.withTrimmedLeft (14.0f).withTrimmedTop (36.0f + 16.0f * (float) i).withHeight (16.0f), juce::Justification::centredLeft, false);
    const float cx = promptLine (g, r.withTrimmedLeft (14.0f).withTrimmedTop (36.0f + 16.0f * 3.0f).withHeight (16.0f), mono (10.5f, false));
    if (blink < 18) { g.setColour (kTextDim); g.fillRect (cx, r.getY() + 36.0f + 16.0f * 3.0f + 3.0f, 7.0f, 11.0f); }
}

void NimbusConsole::drawHex (juce::Graphics& g, juce::Rectangle<float> r)
{
    const int md = mode();
    const auto c = juce::Point<float> (r.getCentreX(), r.getCentreY() + 4.0f);
    const float R = 36.0f;
    g.setColour (kTextDim); g.setFont (mono (9.5f));
    g.drawText (">> MODE", r.withTrimmedLeft (10.0f).withHeight (20.0f), juce::Justification::centredLeft, false);
    juce::Path hex;
    for (int i = 0; i < 6; ++i)
    {
        const float a = juce::degreesToRadians (30.0f + 60.0f * (float) i);
        const juce::Point<float> p (c.x + std::cos (a) * R * 0.92f, c.y + std::sin (a) * R);
        if (i == 0) hex.startNewSubPath (p); else hex.lineTo (p);
    }
    hex.closeSubPath();
    g.setColour (kText); g.strokePath (hex, juce::PathStrokeType (2.2f, juce::PathStrokeType::mitered));
    g.setFont (mono (22.0f)); g.drawText (juce::String (md + 1).paddedLeft ('0', 2), juce::Rectangle<float> (c.x - 30.0f, c.y - 15.0f, 60.0f, 30.0f), juce::Justification::centred, false);
    g.setColour (kTextDim); g.setFont (mono (9.0f));
    g.drawText (juce::String (kModeNames[md]).toUpperCase(), r.withTrimmedTop (r.getHeight() - 18.0f), juce::Justification::centred, false);
    if (hexScreen != nullptr) eyeIn (g, *hexScreen, { r.getRight() - 20.0f, r.getY() + 15.0f }, 24.0f);
}

// the reverb: the way it dies away (from the pre-delay, down 60 dB over the Reverb Time), and how much it is mixed in
void NimbusConsole::drawReverb (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto lit = dark ? sk::slate::emberHi : kLit;
    const float rt = typed.getParam (pRevTime), pre = typed.getParam (pRevPre) * 0.001f, amt = typed.getParam (pReverb) * 0.01f, damp = typed.getParam (pRevDamp) * 0.01f, md = typed.getParam (pRevMod) * 0.01f;
    g.setColour (kTextDim); g.setFont (mono (9.0f));
    g.drawText (">> REVERB " + juce::String (juce::roundToInt (amt * 100.0f)) + " %  " + juce::String (rt, 1) + " S", r.withTrimmedLeft (10.0f).withHeight (18.0f), juce::Justification::centredLeft, false);
    const auto a = r.reduced (12.0f, 22.0f).withTrimmedBottom (4.0f);
    const float span = std::max (1.0f, rt * 1.25f);                                   // the picture is a little longer than the reverb
    g.setColour (kTextDim.withAlpha (0.25f)); g.fillRect (a.getX(), a.getBottom() - 0.5f, a.getWidth(), 1.0f);
    juce::Path p; bool started = false;
    for (int i = 0; i <= 160; ++i)
    {
        const float t = span * (float) i / 160.0f, tt = t - pre;
        float v = tt < 0.0f ? 0.0f : std::max (0.0f, 1.0f - tt / rt);                       // drawn in dB: a straight line down to -60 dB at the Reverb Time
        v *= 1.0f - 0.35f * damp * std::min (1.0f, tt * 2.0f);                        // damping darkens it a little
        v = std::max (0.0f, v * (1.0f + md * 0.12f * std::sin (t * 38.0f)));                            // the shimmer ripples
        const float x = a.getX() + a.getWidth() * (float) i / 160.0f, y = a.getBottom() - a.getHeight() * juce::jlimit (0.0f, 1.0f, v) * (0.25f + 0.75f * amt);
        if (! started) { p.startNewSubPath (x, y); started = true; } else p.lineTo (x, y);
    }
    juce::Path f (p); f.lineTo (a.getRight(), a.getBottom()); f.lineTo (a.getX(), a.getBottom()); f.closeSubPath();
    g.setGradientFill (juce::ColourGradient (lit.withAlpha (0.35f), 0.0f, a.getY(), lit.withAlpha (0.03f), 0.0f, a.getBottom(), false)); g.fillPath (f);
    g.setColour (lit); g.strokePath (p, juce::PathStrokeType (1.5f));
    const float xr = a.getX() + a.getWidth() * rt / span;
    g.setColour (kText.withAlpha (0.6f)); g.fillRect (xr - 0.5f, a.getY(), 1.0f, a.getHeight());
    g.setFont (mono (8.5f)); g.setColour (kText); g.drawText ("-60 dB", juce::Rectangle<float> (xr - 50.0f, a.getY() - 2.0f, 48.0f, 11.0f), juce::Justification::centredRight, false);
}

//==============================================================================
// page 2
static juce::Point<float> speakerAt (juce::Point<float> c, float R, float angDeg) { const float a = juce::degreesToRadians (angDeg); return { c.x + std::sin (a) * R, c.y - std::cos (a) * R }; }

void NimbusConsole::drawRoom (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto lit = dark ? sk::slate::emberHi : kLit;
    const int slots = haveView ? view.slots : 2;
    g.setColour (kTextDim); g.setFont (mono (9.5f));
    g.drawText (">> " + juce::String (slots >= 8 ? "7.1" : (slots >= 6 ? "5.1" : (slots == 1 ? "MONO" : "STEREO"))) + " ROOM  (FROM THE TRACK)", r.withTrimmedLeft (10.0f).withHeight (18.0f), juce::Justification::centredLeft, false);
    const auto c = juce::Point<float> (r.getCentreX(), r.getCentreY() + 8.0f); const float R = std::min (r.getWidth() * 0.5f - 26.0f, r.getHeight() * 0.5f - 22.0f);
    g.setColour (kTextDim.withAlpha (0.25f));
    for (float f : { 0.4f, 0.7f, 1.0f }) g.drawEllipse (c.x - R * f, c.y - R * f, R * 2 * f, R * 2 * f, 1.0f);
    g.drawLine (c.x, c.y - R - 8, c.x, c.y + R + 8, 1.0f); g.drawLine (c.x - R - 8, c.y, c.x + R + 8, c.y, 1.0f);
    struct Sp { float a; const char* n; };
    std::vector<Sp> sp;
    if (slots >= 8) sp = { { -150, "Lsr" }, { -90, "Ls" }, { -30, "L" }, { 0, "C" }, { 30, "R" }, { 90, "Rs" }, { 150, "Rsr" } };
    else if (slots >= 6) sp = { { -110, "Ls" }, { -30, "L" }, { 0, "C" }, { 30, "R" }, { 110, "Rs" } };
    else sp = { { -30, "L" }, { 30, "R" } };
    const float dist = typed.getParam (pDistance) * 0.01f;
    float glow[8] = {};
    if (haveView)
        for (const auto& gr : view.gr) if (gr.on)
        {
            const auto p = speakerAt (c, R * dist, gr.ang), env = juce::Point<float> (0, 0); (void) env;
            const float a = juce::jlimit (0.0f, 1.0f, gr.amp) * (0.3f + 0.7f * std::sin (juce::MathConstants<float>::pi * juce::jlimit (0.0f, 1.0f, gr.prog)));
            g.setColour (lit.withAlpha (0.15f + 0.55f * a)); g.fillEllipse (p.x - 3.0f, p.y - 3.0f, 6.0f, 6.0f);
            for (size_t i = 0; i < sp.size(); ++i) { const float d = std::abs (juce::degreesToRadians ((float) sk::Place::wrap (sp[i].a - gr.ang))); glow[i] = std::max (glow[i], a * std::max (0.0f, std::cos (std::min (d, 1.5f)))); }
        }
    for (size_t i = 0; i < sp.size(); ++i)
    {
        const auto p = speakerAt (c, R, sp[i].a);
        g.setColour (juce::Colour (0xff14161a)); g.fillRoundedRectangle (p.x - 11.0f, p.y - 8.0f, 22.0f, 16.0f, 3.0f);
        g.setColour (lit.withAlpha (0.4f + 0.6f * glow[i])); g.drawRoundedRectangle (p.x - 11.0f, p.y - 8.0f, 22.0f, 16.0f, 3.0f, 1.2f);
        g.setFont (mono (8.5f)); g.setColour (kText); g.drawText (sp[i].n, juce::Rectangle<float> (p.x - 11.0f, p.y - 8.0f, 22.0f, 16.0f), juce::Justification::centred, false);
    }
    // the centre of the cloud
    const float ma = haveView ? view.motionAngle : 0.0f; const auto m = speakerAt (c, R * std::max (0.3f, dist), ma);
    sk::slate::halo (g, m, 16.0f, lit, 0.5f); g.setColour (lit); g.fillEllipse (m.x - 5.0f, m.y - 5.0f, 10.0f, 10.0f);
    g.setColour (kText); g.fillEllipse (c.x - 3.0f, c.y - 3.0f, 6.0f, 6.0f);
}

void NimbusConsole::liveCell (int which)
{
    glassCells.back().live = [this, which]() -> float { if (! haveView) return -1.0f; static const int ps[4] = { pPosition, pSize, pPitch, pDensity }; const float v = view.live[which]; return std::abs (v - typed.getParam (ps[which]) * 0.01f) < 0.004f ? -1.0f : v; };
}

void NimbusConsole::drawEuclid (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto lit = dark ? sk::slate::emberHi : kLit;
    const int steps = haveView ? view.steps : juce::roundToInt (typed.getParam (pRhSteps)), pulses = haveView ? view.pulses : juce::roundToInt (typed.getParam (pRhPulses));
    const int mode = juce::roundToInt (typed.getParam (pRhMode));
    g.setColour (kTextDim); g.setFont (mono (9.5f));
    g.drawText (">> " + juce::String (kRhModeNames[juce::jlimit (0, 3, mode)]).toUpperCase() + " . " + juce::String (kRhRateNames[juce::jlimit (0, 6, juce::roundToInt (typed.getParam (pRhRate)))]), r.withTrimmedLeft (10.0f).withHeight (18.0f), juce::Justification::centredLeft, false);
    const auto c = r.getCentre().translated (0.0f, 8.0f); const float R = std::min (r.getWidth(), r.getHeight() - 24.0f) * 0.5f - 12.0f;
    g.setColour (kTextDim.withAlpha (0.3f)); g.drawEllipse (c.x - R, c.y - R, R * 2, R * 2, 1.0f);
    for (int i = 0; i < steps; ++i)
    {
        const float a = (float) i / (float) steps * juce::MathConstants<float>::twoPi - juce::MathConstants<float>::halfPi;
        const juce::Point<float> p (c.x + std::cos (a) * R, c.y + std::sin (a) * R);
        const bool on = haveView ? view.pattern[i] : false, cur = haveView && mode != 0 && view.step == i;
        g.setColour (on ? lit : kTextDim.withAlpha (0.6f)); g.fillEllipse (p.x - (on ? 4.5f : 2.5f), p.y - (on ? 4.5f : 2.5f), on ? 9.0f : 5.0f, on ? 9.0f : 5.0f);
        if (cur) { g.setColour (kText); g.drawEllipse (p.x - 8.0f, p.y - 8.0f, 16.0f, 16.0f, 1.4f); }
    }
    g.setColour (kText); g.setFont (mono (12.0f)); g.drawText (juce::String (pulses) + " / " + juce::String (steps), juce::Rectangle<float> (c.x - 30.0f, c.y - 8.0f, 60.0f, 16.0f), juce::Justification::centred, false);
}

void NimbusConsole::drawFollow (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto lit = dark ? sk::slate::emberHi : kLit, hot = juce::Colour (0xffffc46b);
    const int t = juce::jlimit (0, 2, juce::roundToInt (typed.getParam (pFolTgt))), md = mode();
    static const int ps[3] = { pDensity, pSize, pPosition }, lv[3] = { 3, 1, 0 };
    const float amt = typed.getParam (pFolAmt) * 0.01f, knob = typed.getParam (ps[t]) * 0.01f, now = haveView ? view.live[lv[t]] : knob;
    const bool dead = t == 0 && md == 2 && typed.getParam (pCloudsTex) < 0.5f;
    g.setFont (mono (9.0f)); g.setColour (dead || amt <= 0.0f ? kTextDim : kText);
    const juce::String nm = juce::String (kFolTgtNames[t]).toUpperCase();
    g.drawText (dead ? ">> " + nm + " IDLE IN DELAY" : (amt <= 0.0f ? juce::String (">> AMOUNT IS 0") : ">> " + nm), r.withTrimmedLeft (8.0f).withHeight (17.0f), juce::Justification::centredLeft, false);
    if (amt > 0.0f && ! dead) { g.setColour (hot); g.setFont (mono (12.0f)); g.drawText (juce::String (juce::roundToInt (now * 100.0f)) + " %", r.withTrimmedRight (9.0f).withHeight (18.0f), juce::Justification::centredRight, false); }
    // the last seconds of the input, what counts as a hit, and what Follow made of it
    const auto a = r.reduced (9.0f, 0.0f).withTrimmedTop (18.0f).withHeight (34.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRect (a);
    const int n = (int) trIn.size(); juce::Path in, mv;
    for (int i = 0; i < n; ++i) { const float x = a.getRight() - a.getWidth() * (float) (n - 1 - i) / 119.0f, y = a.getBottom() - a.getHeight() * trIn[(size_t) i], z = a.getBottom() - a.getHeight() * trMove[(size_t) i]; if (i == 0) { in.startNewSubPath (x, a.getBottom()); mv.startNewSubPath (x, z); } in.lineTo (x, y); mv.lineTo (x, z); }
    if (n > 1) { in.lineTo (a.getRight(), a.getBottom()); in.closeSubPath(); g.setColour (lit.withAlpha (0.28f)); g.fillPath (in); if (amt > 0.0f && ! dead) { g.setColour (hot); g.strokePath (mv, juce::PathStrokeType (1.6f)); } }
    if (juce::roundToInt (typed.getParam (pTrig)) != 0) { const float ty = a.getBottom() - a.getHeight() * juce::jlimit (0.0f, 1.0f, (typed.getParam (pFolThr) + 60.0f) / 60.0f); g.setColour (kText.withAlpha (0.6f)); for (float x = a.getX(); x < a.getRight(); x += 6.0f) g.fillRect (x, ty, 3.0f, 1.0f); }
    // the target's own travel: the knob, how far Follow can take it, where it is now
    const juce::Rectangle<float> b (a.getX(), a.getBottom() + 10.0f, a.getWidth(), 5.0f); auto X = [&] (float v) { return b.getX() + b.getWidth() * juce::jlimit (0.0f, 1.0f, v); };
    const bool au = typed.getParam (pFolAuto) > 0.5f; const float lo = au ? knob - amt * 0.45f : knob, hi = au ? knob + amt * 0.45f : knob + amt * (t == 0 ? 0.6f : 0.5f);
    g.setColour (kTextDim.withAlpha (0.3f)); g.fillRoundedRectangle (b, 2.5f);
    if (! dead) { g.setColour (hot.withAlpha (0.38f)); g.fillRoundedRectangle (juce::Rectangle<float>::leftTopRightBottom (X (lo), b.getY(), X (hi), b.getBottom()), 2.5f); }
    g.setColour (kText); g.fillRect (X (knob) - 0.75f, b.getY() - 3.0f, 1.5f, 11.0f);
    if (amt > 0.0f && ! dead) { sk::slate::halo (g, { X (now), b.getCentreY() }, 10.0f, hot, 0.5f); g.setColour (hot); g.fillEllipse (X (now) - 4.0f, b.getCentreY() - 4.0f, 8.0f, 8.0f); }
}

void NimbusConsole::drawChord (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto lit = dark ? sk::slate::emberHi : kLit, hot = juce::Colour (0xffffc46b);
    static const unsigned olds[8] = { 0, 0x91, 0x89, 0x81, 0xa1, 0x891, 0x489, 0x49 }; const bool oc = oldChord(); const int och = juce::jlimit (0, 7, juce::roundToInt (typed.getParam (pChord)));
    static const unsigned sets[13] = { 0, 0xfff, 1, 0x81, 0x295, 0xab5, 0x5ad, 0x91, 0x89, 0xa1, 0x891, 0x489, 0x49 };
    const int q = juce::jlimit (0, 12, juce::roundToInt (typed.getParam (pQuant))); const bool key = typed.getParam (pFollowPitch) > 0.0f; const int root = key || oc ? juce::jlimit (0, 11, juce::roundToInt (typed.getParam (pRoot))) : 0;
    g.setColour (kText); g.setFont (mono (9.0f));
    const juce::String nm = (oc ? juce::String (kChordNames[och]) + " CHORD" : juce::String (kQuantNames[q])).toUpperCase();
    g.drawText (q == 0 && ! oc ? juce::String (">> OFF: ANY PITCH") : (key ? ">> " + juce::String (kRootNames[root]) + " " + nm : ">> " + nm + " ON EVERY NOTE YOU PLAY"), r.withTrimmedLeft (8.0f).withHeight (17.0f), juce::Justification::centredLeft, false);
    if (key) { g.setColour (hot); g.drawText (haveView && view.heard >= 0 ? "HEARS " + juce::String (kRootNames[view.heard]) : juce::String ("LISTENING"), r.withTrimmedRight (9.0f).withHeight (17.0f), juce::Justification::centredRight, false); }
    static const char* rel[12] = { "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11" };
    const float cw = (r.getWidth() - 16.0f) / 12.0f;
    for (int i = 0; i < 12; ++i)
    {
        const bool on = (q > 0 || oc) && (((oc ? olds[och] : sets[q]) >> ((i - root + 12) % 12)) & 1u) != 0;
        const juce::Rectangle<float> cell (r.getX() + 8.0f + cw * (float) i + 1.0f, r.getY() + 19.0f, cw - 2.0f, r.getHeight() - 26.0f);
        g.setColour (juce::Colour (0xff0a0d0c)); g.fillRoundedRectangle (cell, 2.0f);
        g.setColour (on ? lit.withAlpha (0.85f) : kTextDim.withAlpha (0.12f)); g.fillRoundedRectangle (cell.reduced (1.0f), 2.0f);
        g.setColour (on ? juce::Colour (0xff10120f) : kTextDim); g.setFont (mono (9.0f)); g.drawText (key ? kRootNames[i] : rel[i], cell, juce::Justification::centred, false);
    }
}

void NimbusConsole::drawRvRoom (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto lit = dark ? sk::slate::emberHi : kLit;
    const int pl = juce::roundToInt (typed.getParam (pRvPlace)); const float w = typed.getParam (pRvWidth) * 0.01f;
    g.setColour (kTextDim); g.setFont (mono (9.5f));
    g.drawText (">> REVERB " + juce::String (kPlaceNames[juce::jlimit (0, 2, pl)]).toUpperCase(), r.withTrimmedLeft (10.0f).withHeight (18.0f), juce::Justification::centredLeft, false);
    const auto c = r.getCentre().translated (0.0f, 8.0f); const float R = std::min (r.getWidth() * 0.5f, r.getHeight() - 24.0f) * 0.5f;
    g.setColour (kTextDim.withAlpha (0.3f)); g.drawEllipse (c.x - R, c.y - R, R * 2, R * 2, 1.0f);
    const float rear = std::pow (10.0f, typed.getParam (pRvRear) / 20.0f);
    for (int s = -1; s <= 1; s += 2)
    {
        auto lobe = [&] (float cy, float amt) { if (amt <= 0.0f) return; g.setColour (lit.withAlpha (0.2f + 0.3f * amt)); g.fillEllipse (c.x + (float) s * R * 0.5f * w - R * 0.32f * amt, c.y + cy - R * 0.32f * amt, R * 0.64f * amt, R * 0.64f * amt); };
        if (pl != 2) lobe (-R * 0.55f, 1.0f);
        if (pl != 0) lobe (R * 0.55f, std::min (1.0f, rear * (pl == 1 ? 0.8f : 1.0f)));
    }
    g.setColour (kText); g.fillEllipse (c.x - 3.0f, c.y - 3.0f, 6.0f, 6.0f);
}

sk::con::Key* NimbusConsole::cycleKey (int param, juce::Rectangle<int> b)
{
    auto* k = key ({}, b, 9.5f, [] { return false; }, [this, param] { sk::slate::pickChoice (typed, param, cycles); }, typed.paramHelp (param) + (typed.info (param).numChoices > 2 ? " Click to choose." : " Click to change."));
    cycles.push_back ({ k, param }); markChoice (k, param); return k;
}

void NimbusConsole::tick()
{
    if (notesKey != nullptr)
    {
        const juce::String t = oldChord() ? juce::String (kChordNames[juce::jlimit (0, 7, juce::roundToInt (typed.getParam (pChord)))]).toUpperCase() + " (OLD)" : juce::String (kQuantNames[juce::jlimit (0, 12, juce::roundToInt (typed.getParam (pQuant)))]).toUpperCase();
        if (notesKey->text != t) { notesKey->text = t; notesKey->repaint(); }
    }
    if (typed.copyView (view)) haveView = true;
    { float m8[8]; const int mk = typed.copyMeters (m8); float w8[8]; typed.copyWetMeters (w8); meters.update (m8, mk, w8); }
    if (haveView) { for (auto* v : { &trCharge, &trLevel, &trOver }) if (v->size() >= 240) v->erase (v->begin()); trCharge.push_back (view.charge); trLevel.push_back (view.outLevel); trOver.push_back (view.overlap); }
    if (haveView) { const int t = juce::jlimit (0, 2, juce::roundToInt (typed.getParam (pFolTgt))); static const int lv[3] = { 3, 1, 0 }; for (auto* v : { &trIn, &trMove }) if (v->size() >= 120) v->erase (v->begin()); trIn.push_back (juce::jlimit (0.0f, 1.0f, (20.0f * std::log10 (std::max (view.env * 0.5f, 1.0e-4f)) + 60.0f) / 60.0f)); trMove.push_back (view.live[lv[t]]); }
    if (getPage() == 2) repaint();
    for (auto& c : captions) { const auto t = c->say(); if (t != c->shown) { c->shown = t; c->repaint(); } }
    for (auto& c : cycles)
    {
        const auto& pi = typed.info (c.second); const int i = juce::roundToInt (typed.getParam (c.second));
        const juce::String t = juce::isPositiveAndBelow (i, pi.numChoices) ? juce::String (pi.choices[i]).toUpperCase() : juce::String();
        if (c.first->text != t) { c.first->text = t; c.first->repaint(); }
    }
}

//==============================================================================
// page 3 (GAME): the charge, the bed
void NimbusConsole::drawCharge (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace sk::game;
    title (g, r, "CHARGE");
    const float t = now(), ch = haveView ? view.charge : 0.0f, fl = haveView ? juce::jlimit (0.0f, 1.0f, view.discharge) : 0.0f;
    const bool on = haveView && view.chargeOn;
    const juce::Point<float> c (r.getCentreX(), r.getCentreY() + 10.0f); const float R = std::min (r.getWidth(), r.getHeight() - 24.0f) * 0.42f;
    const juce::Colour cold (0xff6fc8ff), hot (0xffffd070);
    const auto col = cold.interpolatedWith (hot, ch);
    // the ring: a gauge that fills clockwise
    juce::Path bg, fill; bg.addCentredArc (c.x, c.y, R, R, 0.0f, 0.0f, 6.2831853f, true);
    g.setColour (juce::Colours::white.withAlpha (0.08f)); g.strokePath (bg, juce::PathStrokeType (10.0f));
    fill.addCentredArc (c.x, c.y, R, R, 0.0f, 0.0f, 6.2831853f * ch, true);
    g.setColour (col.withAlpha (on ? 0.9f : 0.2f)); g.strokePath (fill, juce::PathStrokeType (10.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    // sparks that crawl round the full part of the ring and arcs that leap to the centre
    if (on)
    {
        for (int k = 0; k < 5; ++k)
        {
            const float a = 6.2831853f * ch * std::fmod (t * (0.3f + 0.1f * (float) k) + (float) k * 0.21f, 1.0f) - 1.5708f;
            sk::slate::halo (g, { c.x + std::cos (a) * R, c.y + std::sin (a) * R }, 7.0f, col, 0.8f * ch);
        }
        juce::Random rnd ((int) (t * 12.0f) * 7 + 3);
        const int arcs = (int) (ch * 7.0f);
        for (int k = 0; k < arcs; ++k)
        {
            const float a = rnd.nextFloat() * 6.2831853f; juce::Path z; juce::Point<float> p (c.x + std::cos (a) * R * 0.92f, c.y + std::sin (a) * R * 0.92f);
            z.startNewSubPath (p);
            for (int s = 1; s <= 5; ++s) { const float u = (float) s / 5.0f; p = { c.x + (p.x - c.x) * (1.0f - u * 0.55f) + (rnd.nextFloat() - 0.5f) * 12.0f, c.y + (p.y - c.y) * (1.0f - u * 0.55f) + (rnd.nextFloat() - 0.5f) * 12.0f }; z.lineTo (p); }
            g.setColour (col.withAlpha (0.55f * ch)); g.strokePath (z, juce::PathStrokeType (1.2f));
        }
    }
    sk::slate::halo (g, c, R * (0.3f + 0.7f * ch), col, (on ? 0.25f : 0.05f) + 0.4f * ch);
    // the discharge: a shock ring going out
    if (fl > 0.02f) { const float e = 1.0f - fl; g.setColour (hot.withAlpha (fl)); g.drawEllipse (c.x - R * (0.5f + 1.2f * e), c.y - R * (0.5f + 1.2f * e), R * (1.0f + 2.4f * e), R * (1.0f + 2.4f * e), 2.0f + 4.0f * fl); }
    g.setColour (on ? col : kTextDim); g.setFont (mono (20.0f));
    g.drawText (on ? juce::String (juce::roundToInt (ch * 100.0f)) + "%" : "OFF", juce::Rectangle<float> (c.x - 50.0f, c.y - 14.0f, 100.0f, 28.0f), juce::Justification::centred, false);
}

void NimbusConsole::drawBed (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace sk::game;
    title (g, r, "THE GRAINS ARRIVE");
    const float st = juce::jlimit (0.0f, 1.0f, typed.getParam (pStability) * 0.01f), t = now();
    const auto a = r.reduced (12.0f, 30.0f).withTrimmedBottom (12.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (a, 3.0f); grid (g, a, 6, 3);
    const juce::Colour cold (0xff6fc8ff);
    // three rows of grains on a moving timeline: random times at Stability 0, evenly spaced at 100
    for (int row = 0; row < 3; ++row)
    {
        const float y = a.getY() + a.getHeight() * (0.2f + 0.3f * (float) row);
        g.setColour (kTextDim.withAlpha (0.25f)); g.drawLine (a.getX() + 4.0f, y, a.getRight() - 4.0f, y, 1.0f);
        for (int k = 0; k < 14; ++k)
        {
            juce::Random rnd ((juce::int64) (row * 131 + k * 17 + 5) * 2654435761LL); rnd.nextFloat(); rnd.nextFloat();
            const float even = (float) k / 14.0f, rand = rnd.nextFloat(), u = std::fmod (even * (1.0f - st) + 0.0f + (rand * (1.0f - st) + even * st) * 0.0f, 1.0f);
            const float pos = std::fmod ((even * st + rand * (1.0f - st)) + t * 0.12f * (1.0f + (float) row * 0.2f), 1.0f); (void) u;
            const float x = a.getX() + 6.0f + (a.getWidth() - 12.0f) * pos, sz = 3.5f + 3.0f * (1.0f - st) * rnd.nextFloat();
            const float edge = std::min (pos, 1.0f - pos) * 8.0f;
            sk::slate::halo (g, { x, y }, sz + 3.0f, cold, 0.25f * std::min (1.0f, edge));
            g.setColour (cold.withAlpha (0.8f * std::min (1.0f, edge))); g.fillEllipse (x - sz * 0.5f, y - sz * 0.5f, sz, sz);
        }
    }
    g.setColour (kTextDim); g.setFont (mono (8.5f));
    g.drawText (st < 0.05f ? "A CLOUD: LUMPY" : (st > 0.8f ? "A BED: EVEN" : "STEADYING"), a.withTrimmedTop (a.getHeight() - 14.0f).withTrimmedLeft (6.0f), juce::Justification::centredLeft, false);
}

void NimbusConsole::drawTrace (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace sk::game;
    title (g, r, "THE LAST 8 SECONDS");
    const auto a = r.reduced (14.0f, 0.0f).withTrimmedTop (30.0f).withTrimmedBottom (18.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (a, 3.0f); grid (g, a, 8, 4);
    const int n = (int) trCharge.size(); if (n < 2) return;
    auto xat = [&] (int i) { return a.getRight() - a.getWidth() * (float) (n - 1 - i) / 240.0f; };
    juce::Path body; body.startNewSubPath (xat (0), a.getBottom());
    for (int i = 0; i < n; ++i) body.lineTo (xat (i), a.getBottom() - a.getHeight() * juce::jlimit (0.0f, 1.0f, trLevel[(size_t) i]));
    body.lineTo (xat (n - 1), a.getBottom()); body.closeSubPath();
    const juce::Colour cold (0xff6fc8ff), hot (0xffffd070);
    g.setColour (cold.withAlpha (0.25f)); g.fillPath (body);
    juce::Path cp, op;
    for (int i = 0; i < n; ++i) { const float x = xat (i), yc = a.getBottom() - a.getHeight() * trCharge[(size_t) i], yo = a.getBottom() - a.getHeight() * juce::jlimit (0.0f, 1.0f, trOver[(size_t) i] / 10.0f); if (i == 0) { cp.startNewSubPath (x, yc); op.startNewSubPath (x, yo); } else { cp.lineTo (x, yc); op.lineTo (x, yo); } }
    g.setColour (cold); g.strokePath (op, juce::PathStrokeType (1.4f)); g.setColour (hot); g.strokePath (cp, juce::PathStrokeType (1.8f));
    g.setFont (mono (8.5f)); g.setColour (hot); g.drawText ("CHARGE", a.withHeight (12.0f).translated (4.0f, 2.0f), juce::Justification::topLeft, false);
    g.setColour (cold); g.drawText ("GRAIN OVERLAP", a.withHeight (12.0f).translated (64.0f, 2.0f), juce::Justification::topLeft, false);
    g.setColour (kTextDim); g.drawText ("-8 S", a.withTrimmedTop (a.getHeight() + 2.0f).withHeight (11.0f), juce::Justification::centredLeft, false); g.drawText ("NOW", a.withTrimmedTop (a.getHeight() + 2.0f).withHeight (11.0f), juce::Justification::centredRight, false);
}

// the small status under the hex: the grains sounding and their overlap (or the frames in Spectral mode), and (dark) the prompt line with its cursor
void NimbusConsole::drawMini (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setFont (mono (9.0f, false)); g.setColour (kText);
    const auto row = [r] (int i) { return r.withTrimmedLeft (8.0f).withTrimmedTop (6.0f + 16.0f * (float) i).withHeight (16.0f); };
    int active = 0; if (haveView) for (const auto& gr : view.gr) if (gr.on) ++active;
    if (mode() == 3) { g.drawText (">> FRAMES", row (0), juce::Justification::centredLeft, false); g.drawText (">> 1024 / 256", row (1), juce::Justification::centredLeft, false); }
    else { g.drawText (">> GRAINS " + juce::String (active), row (0), juce::Justification::centredLeft, false); g.drawText (">> OVERLAP " + juce::String (haveView ? view.overlap : 0.0f, 1), row (1), juce::Justification::centredLeft, false); }
    g.drawText (">> " + juce::String ((haveView ? view.frozen : typed.getParam (pFreeze) > 0.5f) ? "FROZEN" : "RECORDING"), row (2), juce::Justification::centredLeft, false);
    const float cx = promptLine (g, row (3), mono (9.0f, false));
    if (blink < 18) { g.setColour (kTextDim); g.fillRect (cx, row (3).getY() + 3.0f, 6.0f, 9.0f); }
}

//==============================================================================
NimbusConsole::NimbusConsole (NimbusProcessor& p) : Console (p, "Nimbus", "Granular cloud . reverb", kW, kH), typed (p)
{
    footFaders (pMix, pOutput, 548, 80);
    undoKeys ({ 366, 556, 52, 24 }, { 422, 556, 52, 24 });
    abKeys ({ 480, 556, 26, 24 }, { 508, 556, 26, 24 });

    //==========================================================================
    // MAIN (1.27.0, the simple page): the buffer across the whole glass, five big dials that follow the mode, Freeze, Mode and Trigger.
    // ALL CONTROLS opens the full main page (page 3 below); which of the two was last open is kept with the project
    {
        const juce::Rectangle<int> G (30, 72, 840, 210);
        panel ({ 20, 64, 860, 226 });
        glass (G, [this] (juce::Graphics& g, juce::Rectangle<float> pad) { drawMain (g, pad); }, false, false);
        hit = std::make_unique<Hit> (*this, p);
        hit->setBounds (padRect (G, false, false).withTrimmedTop (40).withTrimmedBottom (30).reduced (14, 0));
        addAndMakeVisible (*hit); reg (*hit);
    }
    card ({ 20, 298, 860, 242 }, "THE CLOUD");
    for (int i = 0; i < kSimpleDials; ++i)
    {
        const auto now = [this, i] { return simpleDial (i, juce::roundToInt (typed.getParam (pMode)), typed.getParam (pSync) > 0.5f, typed.getParam (pFreeze) > 0.5f); };
        auto* d = dial (simpleDial (i, 0, false, false).param, simpleDial (i, 0, false, false).name, { 32 + i * 134, 326, 124, 170 });
        d->pick = [now] { return now().param; };
        d->pickLabel = [now] { return juce::String (now().name); };
        d->greyOn = [now] { return now().held; };
        auto c = std::make_unique<Caption>();
        c->say = [now] { return juce::String (now().says); };
        c->setBounds (26 + i * 134, 504, 136, 16);
        addAndMakeVisible (*c); reg (*c);
        captions.push_back (std::move (c));
    }
    toggleKey (pFreeze, "FREEZE", { 710, 330, 156, 58 }, 13.0f);
    cycleKey (pMode, { 710, 398, 156, 34 })->prefix = "MODE: ";
    key ("TRIGGER", { 710, 440, 156, 34 }, 11.0f, [] { return false; }, [this] { typed.sendCommand (Dsp::cmdFire); },
         "Fires a grain at once, from where the picture above is reading.")->enabledIf = [this] { return juce::roundToInt (typed.getParam (pMode)) != 3; };
    key ("ALL CONTROLS >", { 710, 492, 156, 34 }, 10.0f, [] { return false; }, [this] { showAll (true); },
         "Every dial of the main page: the cloud, the buffer and the reverb.");
    pageKey1.isOn = [this] { return getPage() == 0 || getPage() == 3; };
    pageKey1.onClick = [this] { setPage (wantsAll() ? 3 : 0); };
    pageKey1.setTooltip ("The main page: the few controls, or all of them, whichever you last chose.");

    //==========================================================================
    // PAGE 3: ALL CONTROLS (the full main page). A low glass: Mode, Position, Size | Pitch, Density, Quality round the buffer (drag across it: left and right is Position, up and down
    // is Size). Under it tall cards: the cloud, the mode, the buffer and the reverb.
    {
        const juce::Rectangle<int> G (30, 72, 840, 210);
        const auto P = padRect (G);
        beginPage (3);
        panel ({ 20, 64, 860, 226 });
        glass (G, [this] (juce::Graphics& g, juce::Rectangle<float> pad) { drawMain (g, pad); });
        choiceCell (cellRect (G, false, 0), "MODE", pMode);
        valueCell (cellRect (G, false, 1), "POSITION", pPosition); liveCell (0);
        valueCell (cellRect (G, false, 2), "SIZE", pSize); liveCell (1);
        valueCell (cellRect (G, true, 0), "PITCH", pPitch);
        valueCell (cellRect (G, true, 1), "DENSITY", pDensity); liveCell (3);
        choiceCell (cellRect (G, true, 2), "QUALITY", pQuality);
        auto full = std::make_unique<Hit> (*this, p);
        full->setBounds (P.withTrimmedTop (40).withTrimmedBottom (30).reduced (14, 0));
        addAndMakeVisible (*full); reg (*full); extraHits.push_back (std::move (full));
        key ("< SIMPLE", { 590, 78, 84, 18 }, 8.5f, [] { return false; }, [this] { showAll (false); },
             "Back to the simple page: five dials, Freeze, Mode and Trigger.")->screenStyle = true;
    }
    // the cloud
    card ({ 20, 298, 300, 242 }, "THE CLOUD");
    {
        const int ps[4] = { pTexture, pScatter, pSpread, pReverse };
        const char* nm[4] = { "Texture", "Scatter", "Spread", "Reverse" };
        for (int i = 0; i < 4; ++i) dial (ps[i], nm[i], { 26 + i * 72, 318, 72, 94 });
    }
    dial (pJitter, "Jitter", { 26, 418, 72, 94 });
    key ("TRIGGER", { 106, 426, 206, 34 }, 12.0f, [] { return false; }, [this] { typed.sendCommand (Dsp::cmdFire); },
         "Fires a grain at once, from the Position and Size you have set. With Density at 0, the trigger is how you play the cloud.");
    toggleKey (pFreeze, "FREEZE", { 106, 466, 176, 34 }, 12.0f);
    toggleKey (pCloudsTex, "CLOUDS TEXTURE", { 106, 506, 206, 28 }, 10.5f);
    {
        const int pf = popPanel ("FREEZE", "Now freezes at once; Next Beat or Next Bar waits for the song, so a frozen loop starts in time.", 340, 124, { 280, 330 });
        popCycle (pf, pFreezeQ, { 12, 32, 316, 24 });
        popOpener (pf, { 286, 466, 26, 34 }, 11.0f, "Freeze settings: when Freeze takes hold (now, or on the next beat or bar).");
    }
    // the mode: the hex and the small status
    card ({ 328, 298, 132, 242 }, "MODE");
    hexScreen = screen ({ 336, 320, 116, 124 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawHex (g, r); });
    statusScreen = screen ({ 336, 450, 116, 82 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawMini (g, r); });
    // the buffer
    card ({ 468, 298, 180, 242 }, "THE BUFFER");
    { auto* d = dial (pQuant, "Notes", { 474, 318, 84, 94 }); d->pick = [this] { return oldChord() ? (int) pChord : (int) pQuant; }; d->pickLabel = [] { return juce::String ("Notes"); }; } dial (pGain, "In Gain", { 558, 318, 84, 94 });
    dial (pFeedback, "Feedback", { 474, 418, 84, 94 }); dial (pCeiling, "Ceiling", { 558, 418, 84, 94 });
    // the reverb
    card ({ 656, 298, 224, 242 }, "THE REVERB");
    revScreen = screen ({ 664, 320, 208, 70 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawReverb (g, r); });
    {
        const int ps[6] = { pReverb, pRevTime, pRevDamp, pRevSize, pRevPre, pRevMod };
        const char* nm[6] = { "Reverb", "Time", "Damping", "Room Size", "Pre-Delay", "Shimmer" };
        for (int i = 0; i < 6; ++i) dial (ps[i], nm[i], { 662 + (i % 3) * 70, 396 + (i / 3) * 72, 70, 70 });
    }

    //==========================================================================
    // PAGE 2: EXTRAS. Six cards: the cloud in the room, modulation, rhythm, follow, pitch from a chord and the reverb in the room
    thirdPageKey ("GAME", "The GAME page: the controls a game can drive, with their graphs and the 7.1 meters.");
    beginPage (1);
    card ({ 20, 64, 560, 170 }, "THE CLOUD IN THE ROOM"); card ({ 588, 64, 292, 170 }, "MODULATION");
    card ({ 20, 242, 560, 154 }, "RHYTHM");               card ({ 588, 242, 292, 154 }, "FOLLOW");
    card ({ 20, 404, 430, 136 }, "NOTES");   card ({ 458, 404, 422, 136 }, "THE REVERB IN THE ROOM");
    // the room (the cloud's Spread is on the main page)
    screen ({ 28, 86, 226, 142 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawRoom (g, r); });
    cycleKey (pMotion, { 266, 88, 100, 28 })->prefix = "MOVE: ";
    dial (pMotionRate, "Rate", { 372, 84, 66, 84 }); dial (pDistance, "Radius", { 440, 84, 66, 84 }); dial (pRearLvl, "Rear", { 508, 84, 66, 84 });
    toggleKey (pSync, "SYNC", { 372, 174, 62, 24 }, 9.5f); cycleKey (pNote, { 438, 174, 134, 24 }); toggleKey (pFold, "FOLD ROOM IN", { 372, 204, 200, 24 }, 9.0f);
    dial (pDelGlide, "Delay Glide", { 270, 178, 92, 52 });
    screen ({ 266, 120, 100, 56 }, [this] (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (kTextDim); g.setFont (mono (8.5f));
        const int sl = haveView ? view.slots : 2;
        g.drawText (sl >= 6 ? "SURROUND TRACK:" : "STEREO TRACK:", r.withTrimmedLeft (4.0f).withHeight (16.0f), juce::Justification::centredLeft, false);
        g.setColour (kText);
        g.drawFittedText (sl >= 6 ? "Grains sit round you; Spread scatters them." : "Only the pan moves. Use a 5.1 or 7.1 track for the room.", r.reduced (4.0f).withTrimmedTop (18.0f).toNearestInt(), juce::Justification::topLeft, 7);
    });
    // modulation
    {
        const int tgt[3] = { pL1Tgt, pL2Tgt, pWkTgt }, shp[3] = { pL1Shape, pL2Shape, -1 }, rate[3] = { pL1Rate, pL2Rate, pWkSpeed }, dep[3] = { pL1Depth, pL2Depth, pWkDepth };
        const char* nm[3] = { "LFO 1", "LFO 2", "WALK" };
        for (int i = 0; i < 3; ++i)
        {
            const int y = 86 + i * 48;
            label (nm[i], { 600, (float) y, 40, 12 }, true);
            cycleKey (tgt[i], { 600, y + 14, 64, 24 });
            if (shp[i] >= 0) cycleKey (shp[i], { 668, y + 14, 56, 24 });
            dial (rate[i], "Rate", { 724, y - 4, 76, 48 }); dial (dep[i], "Depth", { 800, y - 4, 76, 48 });
        }
    }
    // rhythm
    screen ({ 28, 264, 200, 126 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawEuclid (g, r); });
    cycleKey (pRhMode, { 238, 264, 96, 26 })->prefix = "PULSE: "; cycleKey (pRhRate, { 338, 264, 70, 26 });
    toggleKey (pRhDry, "PULSE THE DRY TOO", { 412, 264, 162, 26 }, 9.0f);
    for (int i = 0; i < 6; ++i)
    {
        static const int rp[6] = { pRhSteps, pRhPulses, pRhRotate, pRhLen, pRhSwing, pRhSkip }; static const char* rn[6] = { "Steps", "Pulses", "Rotate", "Length", "Swing", "Skip" };
        dial (rp[i], rn[i], { 236 + i * 57, 294, 55, 62 });
    }
    screen ({ 238, 358, 336, 34 }, [this] (juce::Graphics& g, juce::Rectangle<float> r)
    {
        const auto lit = dark ? sk::slate::emberHi : kLit, hot = juce::Colour (0xffffc46b); const int m = juce::roundToInt (typed.getParam (pRhMode));
        const auto a = r.reduced (7.0f, 0.0f).withTrimmedTop (5.0f).withHeight (13.0f); const int n = haveView ? view.steps : 16; const float w = a.getWidth() / (float) n, len = juce::jlimit (0.08f, 1.0f, typed.getParam (pRhLen) * 0.01f);
        for (int i = 0; i < n; ++i)
        {
            const float x = a.getX() + w * (float) i; const bool on = haveView && view.pattern[i], cur = haveView && m != 0 && view.step == i;
            g.setColour (kTextDim.withAlpha (0.35f)); g.fillRect (x, a.getBottom() - 1.0f, w - 1.5f, 1.0f);
            if (on) { g.setColour (cur ? hot : lit.withAlpha (m != 0 ? 0.75f : 0.3f)); g.fillRect (x, a.getY(), (w - 1.5f) * len, a.getHeight() - 1.0f); }
            else if (cur) { g.setColour (hot); g.fillRect (x, a.getBottom() - 3.0f, w - 1.5f, 3.0f); }
        }
        const juce::String t = m == 0 ? "OFF" : ((m == 2 || (haveView && view.playing)) ? "PLAYING IN " + juce::String (kModeNames[mode()]).toUpperCase() : juce::String ("SONG STOPPED: RUNNING BY ITSELF"));
        g.setColour (m == 0 ? kTextDim : kText); g.setFont (mono (8.5f)); g.drawText (t, r.reduced (7.0f, 0.0f).withTrimmedTop (20.0f).withHeight (11.0f), juce::Justification::centredLeft, false);
        if (m != 0 && typed.getParam (pRhDry) > 0.5f) { g.setColour (kTextDim); g.drawText ("DRY DIPS IN THE RESTS", r.reduced (7.0f, 0.0f).withTrimmedTop (20.0f).withHeight (11.0f), juce::Justification::centredRight, false); }
    });
    // follow
    screen ({ 596, 264, 182, 76 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawFollow (g, r); });
    cycleKey (pFolTgt, { 784, 264, 88, 23 }); toggleKey (pFolAuto, "AUTO RANGE", { 784, 290, 88, 23 }, 9.0f); cycleKey (pTrig, { 784, 316, 88, 23 })->prefix = "HIT: ";
    dial (pFolAmt, "Amount", { 596, 342, 69, 50 }); dial (pFolThr, "Hit level", { 665, 342, 69, 50 }); dial (pFolAtk, "Attack", { 734, 342, 69, 50 }); dial (pFolRel, "Release", { 803, 342, 69, 50 });
    // chord
    screen ({ 28, 426, 306, 54 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawChord (g, r); });
    // (a session from before 1.26.0 can still hold the old chord control: the key and the picture show it, and a click carries it over into Notes)
    notesKey = key ({}, { 28, 486, 118, 26 }, 9.5f, [] { return false; }, [this]
    {
        if (oldChord()) { static const int to[8] = { 0, 7, 8, 3, 9, 10, 11, 12 }; const int c = juce::jlimit (0, 7, juce::roundToInt (typed.getParam (pChord))); typed.setParamFromUi (pChord, 0.0f); typed.setParamFromUi (pQuant, (float) to[c]); }
        std::vector<std::pair<sk::con::Key*, int>> at { { notesKey, pQuant } }; sk::slate::pickChoice (typed, pQuant, at);
    }, typed.paramHelp (pQuant) + " Click to choose.");
    markChoice (notesKey, pQuant);
    notesKey->prefix = "NOTES: ";                                               // (the same setting as MAIN's Notes dial)
    {
        auto* k = key ({}, { 150, 486, 116, 26 }, 9.0f, [this] { return typed.getParam (pFollowPitch) > 0.0f; }, [this] { typed.setParamFromUi (pFollowPitch, typed.getParam (pFollowPitch) > 0.0f ? 0.0f : 100.0f); }, typed.paramHelp (pFollowPitch));
        k->text = "IN A KEY";
    }
    cycleKey (pRoot, { 270, 486, 64, 26 })->enabledIf = [this] { return typed.getParam (pFollowPitch) > 0.0f || oldChord(); };
    dial (pChordSpread, "Octaves", { 342, 426, 100, 98 });
    // reverb in the room
    screen ({ 466, 426, 150, 108 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawRvRoom (g, r); });
    cycleKey (pRvPlace, { 624, 426, 248, 26 });
    dial (pRvWidth, "Width", { 624, 456, 80, 80 }); dial (pRvRear, "Rear", { 708, 456, 80, 80 }); dial (pRvDuck, "Duck", { 792, 456, 80, 80 });

    //==========================================================================
    // PAGE 3: GAME. The charge and the bed on the glass, with their controls as cells
    beginPage (2);
    gameBand (pStability, "Stability");                                              // the game dial, THE GAME SENDS, Distance (SkGameBand.h)
    {
        const juce::Rectangle<int> G (30, 206, 840, 190);
        panel ({ 20, 198, 860, 206 });
        glass (G, [this] (juce::Graphics& g, juce::Rectangle<float> pad)
        {
            const float split = 250.0f;
            drawCharge (g, pad.withWidth (split).reduced (2.0f, 2.0f));
            g.setColour (kTextDim.withAlpha (0.28f)); g.fillRect (pad.getX() + split, pad.getY() + 8.0f, 1.0f, pad.getHeight() - 16.0f);
            drawBed (g, pad.withTrimmedLeft (split + 1.0f).reduced (2.0f, 2.0f));
        });
        valueCell (cellRect (G, false, 0), "CHARGE TIME", pChargeTime);
        valueCell (cellRect (G, false, 1), "DISCHARGE", pDischarge);
        toggleCell (cellRect (G, false, 2), "AUTO DISCHARGE", pDischargeAuto);
        actionCell (cellRect (G, true, 0, 2), "DISCHARGE", [] { return juce::String ("FIRE"); }, [] { return juce::String ("RELEASE IT NOW"); }, [] { return false; },
                    [this] { typed.sendCommand (Dsp::cmdDischarge); }, "Releases the charge now: a burst of grains thrown wide in pitch and place, as big as the charge was. It fills while sound plays and leaks when quiet; a game can call Discharge on a hit.");
        valueCell (cellRect (G, true, 1, 2), "STABILITY", pStability);
    }
    card ({ 20, 412, 560, 128 }, {});
    screen ({ 28, 420, 544, 114 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawTrace (g, r); });
    card ({ 588, 412, 292, 128 }, "EVERY SPEAKER");
    screen ({ 596, 430, 276, 104 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { sk::game::drawMeters (g, r.reduced (6.0f, 4.0f), meters); });
    beginPage (0);
    enable3D (NimbusAssets::getNamedResource, "Nimbus");                       // the 3D look (a test, off by default): plates for every page in Assets/
    if (wantsAll()) setPage (3);
}

bool NimbusConsole::wantsAll() const { return (bool) typed.state->state.getProperty ("nimbusAll", false); }
void NimbusConsole::showAll (bool all) { typed.state->state.setProperty ("nimbusAll", all, nullptr); setPage (all ? 3 : 0); }
