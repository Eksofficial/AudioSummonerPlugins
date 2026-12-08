#include "NimbusEditor.h"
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
void NimbusConsole::drawMain (juce::Graphics& g, juce::Rectangle<float> r)
{
    const int md = mode();
    const auto lit = dark ? sk::slate::emberHi : kLit;
    const juce::String q = haveView ? juce::String (kQualityNames[juce::jlimit (0, 3, view.quality)]).toUpperCase() : juce::String ("--");
    g.setColour (kText); g.setFont (mono (11.0f));
    g.drawText (">> " + juce::String (kModeNames[md]).toUpperCase() + " . " + q, r.withHeight (26.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    const bool fz = haveView ? view.frozen : typed.getParam (pFreeze) > 0.5f;
    g.setColour (fz ? lit : kTextDim); g.setFont (mono (10.0f));
    g.drawText (fz ? "FROZEN" : "RECORDING", r.withHeight (26.0f).reduced (12.0f, 0.0f), juce::Justification::centredRight, false);

    const auto area = areaOf (r);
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
        const float szFrac = juce::jlimit (0.02f, 0.5f, 0.02f + 0.48f * typed.getParam (pSize) * 0.01f);
        sk::slate::halo (g, { x, midY }, 22.0f, lit, 0.30f);
        g.setColour (lit.withAlpha (0.9f)); g.fillRect (x - 1.0f, area.getY(), 2.0f, area.getHeight());
        g.setColour (lit.withAlpha (0.14f)); g.fillRect (juce::Rectangle<float> (x, area.getY(), std::min (area.getRight() - x, szFrac * area.getWidth()), area.getHeight()));   // the size of a grain, to scale of the buffer
        g.setColour (juce::Colour (0xff0a0d0c)); g.fillEllipse (x - 6.0f, area.getY() - 6.0f, 12.0f, 12.0f); g.setColour (lit); g.fillEllipse (x - 4.0f, area.getY() - 4.0f, 8.0f, 8.0f);
    }
    g.setColour (kTextDim); g.setFont (mono (9.0f));
    const auto foot = r.withTrimmedTop (r.getHeight() - 18.0f).reduced (12.0f, 0.0f);
    if (r.getHeight() >= 140.0f)                                                      // the compact shared graph has no room for the footer
    {
    g.drawText ("DRAG: LEFT/RIGHT = POSITION   UP/DOWN = SIZE", foot, juce::Justification::centredRight, false);
    g.drawText ("POSITION " + juce::String (juce::roundToInt (typed.getParam (pPosition))) + " %   PITCH " + (typed.getParam (pPitch) > 0.0f ? "+" : "") + juce::String (typed.getParam (pPitch), 1) + " ST", foot, juce::Justification::centredLeft, false);
    }
    if (dark) sk::slate::cracks (g, r);
}

void NimbusConsole::drawStatus (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setFont (mono (12.0f)); g.setColour (kText);
    g.drawText ("NIMBUS / " + juce::String (kModeNames[mode()]).toUpperCase(), r.withTrimmedLeft (14.0f).withHeight (26.0f).translated (0.0f, 6.0f), juce::Justification::centredLeft, false);
    g.setFont (mono (10.5f, false));
    int active = 0; if (haveView) for (const auto& gr : view.gr) if (gr.on) ++active;
    const int qi = juce::jlimit (0, 3, juce::roundToInt (typed.getParam (pQuality)));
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
            for (size_t i = 0; i < sp.size(); ++i) { const float d = std::abs (juce::degreesToRadians (sp[i].a - gr.ang)); glow[i] = std::max (glow[i], a * std::max (0.0f, std::cos (std::min (d, 1.5f)))); }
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
    const auto lit = dark ? sk::slate::emberHi : kLit;
    g.setColour (kTextDim); g.setFont (mono (9.5f));
    g.drawText (">> INPUT LEVEL  " + juce::String (kTrigNames[juce::jlimit (0, 2, juce::roundToInt (typed.getParam (pTrig)))]).toUpperCase(), r.withTrimmedLeft (10.0f).withHeight (18.0f), juce::Justification::centredLeft, false);
    const auto a = r.reduced (12.0f, 24.0f).withTrimmedBottom (4.0f);
    const float thr = typed.getParam (pFolThr), lvl = haveView ? view.env : 0.0f;
    const float ty = a.getBottom() - a.getHeight() * juce::jlimit (0.0f, 1.0f, (thr + 60.0f) / 60.0f);
    g.setColour (kTextDim.withAlpha (0.3f)); g.fillRect (a.getX(), a.getBottom() - 0.5f, a.getWidth(), 1.0f);
    g.setColour (kText.withAlpha (0.5f)); g.fillRect (a.getX(), ty - 0.5f, a.getWidth(), 1.0f);
    const float db = 20.0f * std::log10 (std::max (lvl * 0.5f, 1.0e-4f)), h = a.getHeight() * juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
    const bool open = haveView ? view.gate : true;
    g.setColour ((db > thr ? lit : kTextDim).withAlpha (0.85f)); g.fillRect (a.getX() + a.getWidth() * 0.35f, a.getBottom() - h, a.getWidth() * 0.3f, h);
    g.setColour (kText); g.setFont (mono (8.5f)); g.drawText (juce::String (juce::roundToInt (thr)) + " dB", juce::Rectangle<float> (a.getRight() - 60.0f, ty - 12.0f, 58.0f, 11.0f), juce::Justification::centredRight, false);
    g.setColour (open ? lit : kTextDim); g.drawText (open ? "OPEN" : "SHUT", juce::Rectangle<float> (a.getX(), a.getY(), 50.0f, 12.0f), juce::Justification::centredLeft, false);
}

void NimbusConsole::drawChord (juce::Graphics& g, juce::Rectangle<float> r)
{
    const auto lit = dark ? sk::slate::emberHi : kLit;
    static const int iv[8][4] = { { 0, 0, 0, 0 }, { 0, 4, 7, 7 }, { 0, 3, 7, 7 }, { 0, 7, 12, 7 }, { 0, 5, 7, 7 }, { 0, 4, 7, 11 }, { 0, 3, 7, 10 }, { 0, 3, 6, 6 } };
    const int ch = juce::jlimit (0, 7, juce::roundToInt (typed.getParam (pChord))), root = juce::jlimit (0, 11, juce::roundToInt (typed.getParam (pRoot)));
    g.setColour (kTextDim); g.setFont (mono (9.5f));
    g.drawText (">> " + juce::String (kRootNames[root]) + " " + juce::String (kChordNames[ch]).toUpperCase(), r.withTrimmedLeft (10.0f).withHeight (18.0f), juce::Justification::centredLeft, false);
    bool on[12] = {}; if (ch > 0) for (int k = 0; k < 4; ++k) on[(root + iv[ch][k]) % 12] = true;
    const float cw = (r.getWidth() - 20.0f) / 12.0f;
    for (int i = 0; i < 12; ++i)
    {
        const juce::Rectangle<float> cell (r.getX() + 10.0f + cw * (float) i + 1.0f, r.getY() + 24.0f, cw - 2.0f, r.getHeight() - 32.0f);
        g.setColour (juce::Colour (0xff0a0d0c)); g.fillRoundedRectangle (cell, 2.0f);
        g.setColour (on[i] ? lit.withAlpha (0.85f) : kTextDim.withAlpha (0.12f)); g.fillRoundedRectangle (cell.reduced (1.0f), 2.0f);
        g.setColour (on[i] ? juce::Colour (0xff10120f) : kTextDim); g.setFont (mono (8.5f)); g.drawText (kRootNames[i], cell.withTrimmedTop (cell.getHeight() - 14.0f), juce::Justification::centred, false);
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
    cycles.push_back ({ k, param }); return k;
}

void NimbusConsole::tick()
{
    if (typed.copyView (view)) haveView = true;
    { float m8[8]; const int mk = typed.copyMeters (m8); meters.update (m8, mk); }
    if (haveView) { for (auto* v : { &trCharge, &trLevel, &trOver }) if (v->size() >= 240) v->erase (v->begin()); trCharge.push_back (view.charge); trLevel.push_back (view.outLevel); trOver.push_back (view.overlap); }
    if (getPage() == 2) repaint();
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
    const auto a = r.reduced (14.0f, 30.0f).withTrimmedBottom (16.0f);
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

//==============================================================================
NimbusConsole::NimbusConsole (NimbusProcessor& p) : Console (p, "Nimbus", "Granular cloud . reverb", kW, kH), typed (p)
{
    panel ({ 20, 64, 560, 288 });
    panel ({ 588, 64, 292, 140 });
    panel ({ 588, 212, 292, 140 });
    panel ({ 20, 362, 560, 230 });
    panel ({ 588, 362, 292, 230 });
    panel ({ 20, 602, 860, 88 });
    label ("THE CLOUD", { 34, 367, 200, 14 });
    label ("THE BUFFER", { 602, 367, 200, 14 });
    label ("THE REVERB", { 34, 606, 200, 14 });
    label ("MODE", { 740, 216, 100, 12 }, true);

    mainScreen = screen ({ 28, 72, 544, 272 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawMain (g, r); });
    hit = std::make_unique<Hit> (*this, p);
    hit->setBounds (juce::Rectangle<float> (28, 72, 544, 272).reduced (1.5f).toNearestInt().withTrimmedTop (40).withTrimmedBottom (30).reduced (14, 0));
    addAndMakeVisible (*hit); reg (*hit);
    statusScreen = screen ({ 596, 72, 276, 124 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawStatus (g, r); });
    hexScreen = screen ({ 596, 220, 124, 124 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawHex (g, r); });
    revScreen = screen ({ 628, 610, 244, 72 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawReverb (g, r); });

    // the four modes as keys
    for (int i = 0; i < 4; ++i)
        key (juce::String (kModeNames[i]).toUpperCase(), { 730, 234 + i * 27, 142, 24 }, i == 2 ? 9.5f : 10.5f, [this, i] { return mode() == i; },
             [this, i] { typed.setParamFromUi (pMode, (float) i); }, typed.paramHelp (pMode));

    // the cloud
    {
        const int ps[8] = { pPosition, pSize, pPitch, pDensity, pTexture, pScatter, pSpread, pReverse };
        const char* nm[8] = { "Position", "Size", "Pitch", "Density", "Texture", "Scatter", "Spread", "Reverse" };
        for (int i = 0; i < 8; ++i)
        {
            auto* d = dial (ps[i], nm[i], { 28 + (i % 4) * 104, 388 + (i / 4) * 100, 100, 94 });
            (void) d;
        }
    }
    dial (pMix, "Blend", { 446, 388, 62, 94 }); dial (pOutput, "Output", { 512, 388, 62, 94 });
    toggleKey (pFreeze, "FREEZE", { 450, 498, 120, 34 }, 12.0f);
    key ("TRIGGER", { 450, 538, 120, 34 }, 12.0f, [] { return false; }, [this] { typed.sendCommand (Dsp::cmdFire); },
         "Fires a grain at once, from the Position and Size you have set. With Density at 0, the trigger is how you play the cloud.");
    // the buffer
    dial (pJitter, "Pitch Jitter", { 596, 388, 90, 94 }); dial (pQuant, "Quantize", { 690, 388, 90, 94 }); dial (pQuality, "Quality", { 784, 388, 90, 94 });
    dial (pGain, "In Gain", { 596, 488, 90, 94 }); dial (pFeedback, "Feedback", { 690, 488, 90, 94 }); dial (pCeiling, "Ceiling", { 784, 488, 90, 94 });
    // the reverb
    {
        const int ps[6] = { pReverb, pRevTime, pRevDamp, pRevSize, pRevPre, pRevMod };
        const char* nm[6] = { "Reverb", "Time", "Damping", "Room Size", "Pre-Delay", "Shimmer" };
        for (int i = 0; i < 6; ++i) dial (ps[i], nm[i], { 34 + i * 98, 622, 94, 66 });
    }

    //==========================================================================
    // PAGE 2: the room, modulation, rhythm, follow, a chord and the reverb in the room
    thirdPageKey ("GAME", "The GAME page: the controls a game can drive, with their graphs and the 7.1 meters.");
    beginPage (1);
    panel ({ 20, 64, 560, 200 });  panel ({ 588, 64, 292, 200 });
    panel ({ 20, 274, 560, 200 }); panel ({ 588, 274, 292, 200 });
    panel ({ 20, 484, 430, 202 }); panel ({ 458, 484, 422, 202 });
    label ("THE CLOUD IN THE ROOM", { 34, 69, 260, 14 }); label ("MODULATION", { 602, 69, 200, 14 });
    label ("RHYTHM", { 34, 279, 200, 14 });               label ("FOLLOW", { 602, 279, 200, 14 });
    label ("PITCH FROM A CHORD", { 34, 489, 260, 14 });   label ("THE REVERB IN THE ROOM", { 472, 489, 260, 14 });
    // the room
    screen ({ 28, 88, 226, 168 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawRoom (g, r); });
    cycleKey (pMotion, { 266, 96, 100, 28 });
    dial (pMotionRate, "Rate", { 372, 92, 66, 84 }); dial (pDistance, "Distance", { 440, 92, 66, 84 }); dial (pRearLvl, "Rear", { 508, 92, 66, 84 });
    dial (pSpread, "Spread", { 372, 176, 66, 84 });
    toggleKey (pSync, "SYNC", { 446, 178, 62, 24 }, 9.5f); cycleKey (pNote, { 512, 178, 62, 24 }); cycleKey (pFreezeQ, { 446, 206, 128, 24 }); toggleKey (pFold, "FOLD ROOM IN", { 446, 234, 128, 24 }, 9.5f);
    {
        auto* n = screen ({ 266, 134, 100, 122 }, [this] (juce::Graphics& g, juce::Rectangle<float> r)
        {
            g.setColour (kTextDim); g.setFont (mono (8.5f));
            const int sl = haveView ? view.slots : 2;
            g.drawText (sl >= 6 ? "SURROUND TRACK:" : "STEREO TRACK:", r.withTrimmedLeft (8.0f).withHeight (16.0f).translated (0.0f, 4.0f), juce::Justification::centredLeft, false);
            g.setColour (kText);
            g.drawFittedText (sl >= 6 ? "Grains sit round you. Orbit and Sweep move the cloud's centre; Spread scatters grains round it." : "Only the pan moves. Open this on a 5.1 or 7.1 track to place the cloud round the room.", r.reduced (8.0f).withTrimmedTop (18.0f).toNearestInt(), juce::Justification::topLeft, 7);
        }); (void) n;
    }
    // modulation
    {
        const int tgt[3] = { pL1Tgt, pL2Tgt, pWkTgt }, shp[3] = { pL1Shape, pL2Shape, -1 }, rate[3] = { pL1Rate, pL2Rate, pWkSpeed }, dep[3] = { pL1Depth, pL2Depth, pWkDepth };
        const char* nm[3] = { "LFO 1", "LFO 2", "WALK" };
        for (int i = 0; i < 3; ++i)
        {
            const int y = 92 + i * 56;
            label (nm[i], { 600, (float) y + 2.0f, 40, 12 }, true);
            cycleKey (tgt[i], { 600, y + 16, 64, 24 });
            if (shp[i] >= 0) cycleKey (shp[i], { 668, y + 16, 56, 24 });
            dial (rate[i], "Rate", { 724, y - 4, 76, 56 }); dial (dep[i], "Depth", { 800, y - 4, 76, 56 });
        }
    }
    // rhythm
    screen ({ 28, 298, 200, 168 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawEuclid (g, r); });
    cycleKey (pRhMode, { 238, 304, 96, 26 }); cycleKey (pRhRate, { 338, 304, 70, 26 });
    dial (pRhSteps, "Steps", { 238, 334, 66, 62 }); dial (pRhPulses, "Pulses", { 306, 334, 66, 62 }); dial (pRhRotate, "Rotate", { 374, 334, 66, 62 });
    dial (pRhSwing, "Swing", { 442, 334, 66, 62 }); dial (pRhSkip, "Skip", { 510, 334, 66, 62 });
    {
        auto* n = screen ({ 238, 404, 336, 62 }, [this] (juce::Graphics& g, juce::Rectangle<float> r)
        {
            g.setColour (kTextDim); g.setFont (mono (9.0f));
            g.drawFittedText ("Grains play on the song's beats instead of by Density: Steps long, Pulses of them played, spread as evenly as possible. Sync follows the transport, Free runs at its tempo, On Play restarts with the song. Granular mode.", r.reduced (8.0f, 6.0f).toNearestInt(), juce::Justification::topLeft, 5);
        }); (void) n;
    }
    // follow
    screen ({ 596, 298, 130, 168 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawFollow (g, r); });
    cycleKey (pFolTgt, { 732, 302, 140, 24 }); cycleKey (pTrig, { 732, 330, 140, 24 });
    dial (pFolAmt, "Amount", { 732, 358, 70, 56 }); dial (pFolThr, "Threshold", { 804, 358, 70, 56 });
    dial (pFolAtk, "Attack", { 732, 414, 70, 56 }); dial (pFolRel, "Release", { 804, 414, 70, 56 });
    // chord
    screen ({ 28, 508, 414, 70 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawChord (g, r); });
    cycleKey (pChord, { 28, 590, 120, 26 }); cycleKey (pRoot, { 152, 590, 64, 26 });
    dial (pChordSpread, "Octaves", { 226, 584, 100, 98 }); dial (pFollowPitch, "Follow pitch", { 330, 584, 100, 98 });
    {
        auto* n = screen ({ 28, 622, 190, 58 }, [this] (juce::Graphics& g, juce::Rectangle<float> r)
        {
            g.setColour (kTextDim); g.setFont (mono (8.5f));
            g.drawFittedText ("Every grain takes a note of the chord. Follow pitch builds it over what you play.", r.reduced (8.0f, 5.0f).toNearestInt(), juce::Justification::topLeft, 4);
        }); (void) n;
    }
    // reverb in the room
    screen ({ 466, 508, 150, 170 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawRvRoom (g, r); });
    cycleKey (pRvPlace, { 624, 512, 248, 26 });
    dial (pRvWidth, "Width", { 624, 546, 80, 98 }); dial (pRvRear, "Rear", { 708, 546, 80, 98 }); dial (pRvDuck, "Duck", { 792, 546, 80, 98 });
    key ("GAME >", { 20, 692, 860, 26 }, 11.0f, [] { return false; }, [this] { setPage (2); }, "A steady bed, and a charge that builds while there is sound and discharges in a burst.");

    //==========================================================================
    // PAGE 3: GAME. The charge and the bed
    beginPage (2);
    panel ({ 20, 64, 560, 320 }); panel ({ 588, 64, 292, 320 }); panel ({ 20, 392, 560, 292 }); panel ({ 588, 392, 292, 292 });
    label ("CHARGE", { 34, 69, 200, 14 }); label ("BED", { 602, 69, 200, 14 }); label ("OVER TIME", { 34, 397, 200, 14 }); label ("OUTPUT", { 602, 397, 200, 14 });
    screen ({ 28, 88, 544, 196 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawCharge (g, r); });
    dial (pChargeTime, "Charge Time", { 28, 290, 100, 90 }); dial (pDischarge, "Discharge", { 132, 290, 100, 90 });
    toggleKey (pDischargeAuto, "AUTO", { 240, 296, 100, 32 }, 11.0f);
    key ("FIRE", { 348, 296, 224, 32 }, 13.0f, [] { return false; }, [this] { typed.sendCommand (Dsp::cmdDischarge); }, "Releases the charge now: a burst of grains thrown wide in pitch and place, as big as the charge was.");
    screen ({ 240, 332, 332, 48 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { sk::game::note (g, r, "It fills while sound plays and leaks when quiet. A game can call Discharge on a hit.", 8.0f); });
    screen ({ 596, 88, 276, 172 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawBed (g, r); });
    dial (pStability, "Stability", { 596, 264, 130, 116 });
    screen ({ 732, 264, 140, 116 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { sk::game::note (g, r, "Stability evens out the grains and thickens them: a cloud becomes a steady bed.", 8.0f); });
    screen ({ 28, 416, 544, 262 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawTrace (g, r); });
    screen ({ 596, 416, 276, 262 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { sk::game::title (g, r, "EVERY SPEAKER"); sk::game::drawMeters (g, r.withTrimmedTop (22.0f).reduced (6.0f, 4.0f), meters); });
    key ("< EXTRAS", { 20, 692, 860, 26 }, 11.0f, [] { return false; }, [this] { setPage (1); }, "Back to the extras page.");
    beginPage (0);

    // ---- the path strip above every page; the buffer picture and the status are the shared graph
    PathSetup ps;
    ps.splitY = 205; ps.stretch = { mainScreen, statusScreen, hit.get() };
    ps.topDraw = [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawMain (g, r.withTrimmedRight (284.0f)); drawStatus (g, r.withTrimmedLeft (r.getWidth() - 276.0f)); };
    ps.inLevel = [this] { return haveView ? view.inLevel : 0.0f; };
    ps.blocks = [this] { return pathBlocks(); };
    pathStrip (std::move (ps));
}

// one line a block: name, two short values, on / off, the pages its controls are on
std::vector<sk::path::Block> NimbusConsole::pathBlocks() const
{
    using namespace sk::path;
    auto P = [this] (int i) { return typed.getParam (i); };
    auto pct = [] (float v) { return juce::String (juce::roundToInt (v)) + "%"; };
    const int md = juce::jlimit (0, 3, juce::roundToInt (P (pMode))), mo = juce::jlimit (0, 2, juce::roundToInt (P (pMotion)));
    static const char* const kChordShort[8] = { "OFF", "MAJOR", "MINOR", "FIFTHS", "SUS4", "MAJ7", "MIN7", "DIM" };
    const bool mod = P (pL1Depth) > 0.5f || P (pL2Depth) > 0.5f || P (pWkDepth) > 0.5f || juce::roundToInt (P (pRhMode)) != 0;
    return {
        { "IN", "", "", true, 0, true },
        { "BUFFER", juce::String (kModeNames[md]).toUpperCase().upToFirstOccurrenceOf (" ", false, false), P (pFreeze) > 0.5f ? juce::String ("FROZEN") : "FB " + pct (P (pFeedback)), true, pageMain | pageExtras },       // mode, freeze, quality, gain, feedback (main); Sync, Freeze Quantize, Fold (extras)
        { "CLOUD", "POS " + pct (P (pPosition)), "SIZE " + pct (P (pSize)), true, pageMain },
        { "PITCH", (P (pPitch) > 0.0f ? "+" : "") + juce::String (P (pPitch), 1) + " ST", juce::roundToInt (P (pChord)) != 0 ? juce::String (kChordShort[juce::jlimit (0, 7, juce::roundToInt (P (pChord)))]) : "JIT " + pct (P (pJitter)), true, pageMain | pageExtras },
        { "MOTION", juce::roundToInt (P (pRhMode)) != 0 ? "RHY " + juce::String (juce::roundToInt (P (pRhPulses))) + "/" + juce::String (juce::roundToInt (P (pRhSteps))) : "LFO " + pct (juce::jmax (P (pL1Depth), P (pL2Depth))), "WALK " + pct (P (pWkDepth)), mod, pageExtras },
        { "FOLLOW", pct (P (pFolAmt)), juce::String (kFolTgtNames[juce::jlimit (0, 2, juce::roundToInt (P (pFolTgt)))]).toUpperCase(), P (pFolAmt) > 0.5f || juce::roundToInt (P (pTrig)) != 0, pageExtras },
        { "ROOM", juce::String (kMotionNames[mo]).toUpperCase(), "DIST " + pct (P (pDistance)), true, pageExtras },
        { "REVERB", pct (P (pReverb)), juce::String (P (pRevTime), 1) + " S", P (pReverb) > 0.5f, pageMain | pageExtras },
        { "CHARGE", "DIS " + pct (P (pDischarge)), "STAB " + pct (P (pStability)), P (pChargeTime) > 0.05f || P (pStability) > 0.5f, pageGame },
        { "MIX", pct (P (pMix)), juce::String (P (pOutput), 1) + " DB", true, pageMain },
    };
}
