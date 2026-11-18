#include "WhorlEditor.h"
#include "SkCard.h"
#include <algorithm>
#include <cmath>

using namespace whl;

// Whorl 1.0.0: the wide Hand on a card in rust. Syntax-checked only (no JUCE here); not seen in a build yet.

namespace
{
    constexpr float kTwoPi = juce::MathConstants<float>::twoPi;

    // rust and old iron, with verdigris for the second colour
    void whorlPalette()
    {
        skc::grimoireAccent() = { juce::Colour (0xffc8552a), juce::Colour (0xffee9a62), juce::Colour (0xff74b3a6), juce::Colour (0xff1c110c) };
    }

    juce::Font captionFont() { return (grimoire::on() ? grimoire::display (13.0f) : skc::title (10.5f)).withExtraKerningFactor (0.1f); }

    using PV = std::function<float (int)>;

    // a small caption on the plate: paints text, takes no clicks
    class Caption : public juce::Component
    {
    public:
        explicit Caption (const juce::String& t) : text (t) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override { g.setColour (skc::brass); g.setFont (captionFont()); g.drawText (text, getLocalBounds(), juce::Justification::centredLeft, false); }
    private:
        juce::String text;
    };

    const char* const kSrcLong[4] = { "LFO 1", "LFO 2", "ENVELOPE", "RANDOM" };

    //==========================================================================
    // card pictures: each follows its settings
    void artDelay (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const Dsp::View* v)
    {
        const float a = juce::jlimit (0.0f, 1.0f, std::abs (pv (pDelay)) * 0.01f), step = pv (pTime);
        const float gap = 8.0f + (9.0f - step) * 1.6f;
        const bool dirty = pv (pDelay) < 0.0f;
        const float mid = r.getBottom() - 8.0f;
        g.setColour (skc::border); g.drawLine (r.getX() + 6.0f, mid, r.getRight() - 6.0f, mid, 1.0f);
        float h = r.getHeight() - 14.0f, x = r.getX() + 12.0f;
        for (int k = 0; k < 9 && x < r.getRight() - 6.0f; ++k)
        {
            const float amp = k == 0 ? h : h * (0.15f + 0.85f * a) * std::pow (0.5f + 0.4f * a, (float) k);
            g.setColour ((k == 0 ? skc::text : skc::brass).withAlpha (k == 0 ? 0.9f : 0.9f - 0.07f * (float) k));
            if (dirty && k > 0) for (float y = mid; y > mid - amp; y -= 3.0f) g.fillRect (x - 1.0f + ((int) (y * 7.0f) % 3 - 1.0f), y, 2.0f, 1.5f);
            else g.fillRect (x - 1.0f, mid - amp, 2.0f, amp);
            x += gap;
        }
        if (v != nullptr) { g.setColour (skc::dim); g.setFont (skc::sans (9.5f, true)); g.drawText (juce::String (juce::roundToInt (v->delayMs)) + " ms", r.withTrimmedLeft (4.0f).withHeight (13.0f), juce::Justification::centredLeft, false); }
    }

    void artReverb (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const Dsp::View* v)
    {
        const float a = juce::jlimit (0.0f, 1.0f, std::abs (pv (pReverb)) * 0.01f), size = pv (pReverbSize) * 0.01f;
        const bool gated = pv (pReverb) < 0.0f;
        juce::Path p;
        const float x0 = r.getX() + 8.0f, w = r.getWidth() - 16.0f, base = r.getBottom() - 8.0f, top = r.getY() + 8.0f;
        const float lenF = gated ? 0.35f + 0.25f * size : 0.5f + 0.5f * size;
        p.startNewSubPath (x0, base);
        p.lineTo (x0 + 6.0f, top + (1.0f - a) * 16.0f);
        for (int i = 0; i <= 24; ++i)
        {
            const float u = (float) i / 24.0f, x = x0 + 6.0f + u * (w - 6.0f) * lenF;
            if (gated && u > 0.7f) { p.lineTo (x, base); break; }
            p.lineTo (x, base - (base - top - (1.0f - a) * 16.0f) * std::pow (1.0f - u, 1.6f));
        }
        g.setColour (skc::brass.withAlpha (0.25f + 0.6f * a)); g.strokePath (p, juce::PathStrokeType (1.6f));
        if (v != nullptr) { g.setColour (skc::spark.withAlpha (juce::jlimit (0.0f, 1.0f, v->reverbLevel * 3.0f))); g.fillEllipse (x0 + 2.0f, top + 2.0f, 5.0f, 5.0f); }
    }

    void artPitchMod (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const Dsp::View* v)
    {
        const float pit = pv (pPitch) * 0.01f, mod = pv (pMod) * 0.01f;
        const float cx = r.getCentreX() - 22.0f, cy = r.getCentreY();
        g.setColour (skc::brass.withAlpha (0.25f + 0.7f * std::abs (pit)));
        juce::Path arr;
        if (pit >= 0.0f) { arr.addTriangle (cx - 7.0f, cy + 5.0f, cx + 7.0f, cy + 5.0f, cx, cy - 10.0f - 4.0f * pit); }
        else { arr.addTriangle (cx - 7.0f, cy - 5.0f, cx + 7.0f, cy - 5.0f, cx, cy + 10.0f + 4.0f * -pit); }
        g.fillPath (arr);
        // the two sides of the mod sweeping against each other
        const float a = std::abs (mod);
        for (int s = 0; s < 2; ++s)
        {
            juce::Path w;
            for (int i = 0; i <= 20; ++i)
            {
                const float u = (float) i / 20.0f, x = r.getCentreX() + 4.0f + u * (r.getWidth() * 0.5f - 12.0f);
                const float ph = u * kTwoPi * (mod < 0.0f ? 1.5f : 1.0f) + (s ? juce::MathConstants<float>::pi : 0.0f);
                const float y = r.getCentreY() + (s ? 7.0f : -7.0f) + std::sin (ph) * (2.0f + 6.0f * a);
                if (i == 0) w.startNewSubPath (x, y); else w.lineTo (x, y);
            }
            g.setColour ((mod < 0.0f ? skc::steel : skc::brass).withAlpha (0.2f + 0.7f * a)); g.strokePath (w, juce::PathStrokeType (1.3f));
        }
    }

    void artTexture (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const Dsp::View* v)
    {
        const float tx = pv (pTexture) * 0.01f, a = std::abs (tx);
        juce::Random rn (31);
        const int n = 10 + (int) (60.0f * a);
        const float live = v != nullptr ? juce::jlimit (0.0f, 1.0f, v->texLevel * 3.0f) : 0.0f;
        for (int i = 0; i < n; ++i)
        {
            const float x = r.getX() + 6.0f + rn.nextFloat() * (r.getWidth() - 12.0f), y = r.getY() + 5.0f + rn.nextFloat() * (r.getHeight() - 10.0f);
            g.setColour ((tx < 0.0f ? skc::brass : skc::text).withAlpha (0.12f + 0.5f * a + 0.3f * live * rn.nextFloat()));
            if (tx < 0.0f) g.fillEllipse (x - 2.0f, y - 1.5f, 5.0f + 5.0f * a, 3.0f + 2.0f * a); else g.fillRect (x, y, 1.4f, 1.4f);
        }
    }

    void artColor (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const Dsp::View*)
    {
        const float c = pv (pColor) * 0.01f, q = pv (pColorReso) * 0.01f;
        const float x0 = r.getX() + 6.0f, w = r.getWidth() - 12.0f, base = r.getBottom() - 8.0f, top = r.getY() + 8.0f;
        const float u = std::pow (std::abs (c), 1.5f);
        juce::Path p;
        for (int i = 0; i <= 40; ++i)
        {
            const float f = (float) i / 40.0f;
            float gain = 1.0f;
            if (c < 0.0f) { const float fc = 1.0f - 0.9f * u; gain = f < fc ? 1.0f : std::pow (juce::jmax (0.0f, 1.0f - (f - fc) * 4.0f), 2.0f); gain += 0.5f * q * std::exp (-std::pow ((f - fc) * 14.0f, 2.0f)); }
            else if (c > 0.0f) { const float fc = 0.9f * u; gain = f > fc ? 1.0f : std::pow (juce::jmax (0.0f, 1.0f - (fc - f) * 4.0f), 2.0f); gain += 0.5f * q * std::exp (-std::pow ((f - fc) * 14.0f, 2.0f)); }
            const float x = x0 + f * w, y = base - juce::jlimit (0.0f, 1.3f, gain) * (base - top) * 0.75f;
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        g.setColour (skc::brass.withAlpha (0.4f + 0.5f * std::abs (c))); g.strokePath (p, juce::PathStrokeType (1.6f));
    }

    void artMix (juce::Graphics& g, juce::Rectangle<float> r, const PV& pv, const Dsp::View*)
    {
        const float m = pv (pMix) * 0.01f, add = pv (pMixMode) > 0.5f ? 1.0f : 0.0f;
        const float x0 = r.getX() + 8.0f, x1 = r.getRight() - 8.0f, top = r.getY() + 8.0f, bot = r.getBottom() - 8.0f;
        const float w = juce::jlimit (0.0f, 1.0f, m * 1.2f);
        const float dry = add > 0.5f ? 1.0f : std::cos (w * 1.5708f), wet = std::sin (w * 1.5708f);
        g.setColour (skc::text.withAlpha (0.8f)); g.fillRect (x0, bot - (bot - top) * dry, (x1 - x0) * 0.4f, (bot - top) * dry);
        g.setColour (skc::brass.withAlpha (0.9f)); g.fillRect (x0 + (x1 - x0) * 0.6f, bot - (bot - top) * wet, (x1 - x0) * 0.4f, (bot - top) * wet);
    }
}

juce::AudioProcessorEditor* WhorlTraits::createEditor (sk::SkProcessorBase& p)
{
    whorlPalette();
    return sk::ui::makeEditor<WhorlEditor> (static_cast<WhorlProcessor&> (p));
}

//==============================================================================
WhorlMap::WhorlMap (WhorlProcessor& p) : MapBase (p), typed (p) {}

bool WhorlMap::cellAt (juce::Point<float> p, int& s, int& d) const
{
    for (s = 0; s < kSources; ++s)
        for (d = 0; d < kDests; ++d)
            if (cell (s, d).expanded (1.0f).contains (p)) return true;
    s = d = -1;
    return false;
}

void WhorlMap::setCellFromX (float x)
{
    if (dragS < 0) return;
    const auto c = cell (dragS, dragD);
    const float a = juce::jlimit (-100.0f, 100.0f, (x - c.getCentreX()) / (c.getWidth() * 0.5f) * 100.0f);
    dragSet (matIndex (dragS, dragD), std::abs (a) < 3.0f ? 0.0f : std::round (a));
}

void WhorlMap::mouseDown (const juce::MouseEvent& e)
{
    if (hand != 1) return;
    int s, d;
    if (! cellAt (e.position, s, d)) return;
    dragS = s; dragD = d;
    dragBegin (matIndex (s, d), -1);
    setCellFromX (e.position.x);
}

void WhorlMap::mouseDrag (const juce::MouseEvent& e) { if (dragS >= 0) setCellFromX (e.position.x); }
void WhorlMap::mouseUp (const juce::MouseEvent&) { if (dragS >= 0) dragEnd(); dragS = dragD = -1; }
void WhorlMap::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (hand != 1) return;
    int s, d;
    if (cellAt (e.position, s, d)) resetParams ({ matIndex (s, d) });
}
void WhorlMap::mouseMove (const juce::MouseEvent& e)
{
    int s = -1, d = -1;
    if (hand == 1) cellAt (e.position, s, d);
    if (s != hoverS || d != hoverD) { hoverS = s; hoverD = d; repaint(); }
    setMouseCursor (s >= 0 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
}

void WhorlMap::tick()
{
    t += 1.0f / 30.0f;
    if (typed.copyView (view)) haveView = true;
    levelSm += (view.outLevel - levelSm) * 0.3f;
    const float frz = view.freeze;
    rot += (1.0f / 30.0f) * (0.18f + 0.5f * std::abs (view.motion) * std::abs (param (pMotion)) * 0.02f + 0.6f * view.inLevel) * (1.0f - frz) * (view.pitchEff < -0.02f ? -1.0f : 1.0f);
    repaint();
}

void WhorlMap::paint (juce::Graphics& g)
{
    beginClip (g);
    if (! card.isValid()) card = sk::card::makeCard (860, 212, juce::Colour (0xff0e0907), juce::Colour (0xffc8552a), 4417u);
    g.drawImageTransformed (card, juce::AffineTransform::scale (0.5f));
    if (hand == 1) paintMatrix (g); else paintScene (g);
}

//==============================================================================
// the whorl
void WhorlMap::paintScene (juce::Graphics& g)
{
    const auto c = juce::Point<float> (440.0f, 106.0f);
    const float R = 92.0f;
    const float pit = haveView ? view.pitchEff : param (pPitch) * 0.01f, rvb = haveView ? view.reverbEff : param (pReverb) * 0.01f;
    const float dly = haveView ? view.delayEff : param (pDelay) * 0.01f, tex = haveView ? view.texEff : param (pTexture) * 0.01f;
    const float col = haveView ? view.colorEff : param (pColor) * 0.01f, frz = haveView ? view.freeze : 0.0f;
    const float inL = juce::jlimit (0.0f, 1.0f, view.inLevel * 3.0f), echo = juce::jlimit (0.0f, 1.0f, view.echoLevel * 3.0f), rv = juce::jlimit (0.0f, 1.0f, view.reverbLevel * 3.0f);

    // the reverb: a halo (hard-edged and flashing with the gate when it is gated)
    {
        const float a = std::abs (rvb);
        const float rad = R * (0.65f + 0.45f * param (pReverbSize) * 0.01f);
        if (rvb >= 0.0f)
        {
            g.setGradientFill (juce::ColourGradient (skc::brass.withAlpha ((0.05f + 0.30f * a) * (0.5f + 0.5f * rv)), c.x, c.y, skc::brass.withAlpha (0.0f), c.x + rad * 1.25f, c.y, true));
            g.fillEllipse (c.x - rad * 1.25f, c.y - rad * 1.25f, rad * 2.5f, rad * 2.5f);
        }
        else
        {
            g.setColour (skc::spark.withAlpha (0.15f + 0.6f * view.gate * a));
            g.drawEllipse (c.x - rad, c.y - rad, rad * 2.0f, rad * 2.0f, 2.5f);
        }
    }
    // the echoes: rings spreading out, more of them with more repeats, broken when they are distorted
    {
        const float a = std::abs (dly);
        const int n = a < 0.01f ? 0 : 1 + (int) std::lround (6.0f * a);
        const float spacing = R / 7.5f * (0.7f + 0.6f * (haveView ? juce::jlimit (0.0f, 1.0f, view.delayMs / 1200.0f) : 0.3f));
        for (int k = 0; k < n; ++k)
        {
            const float rr = 14.0f + spacing * (float) (k + 1) + 4.0f * echo * std::sin (t * 2.0f - (float) k);
            g.setColour (skc::text.withAlpha ((0.55f - 0.07f * (float) k) * (0.4f + 0.6f * a)));
            if (dly < 0.0f)
            {
                juce::Path ring; ring.addEllipse (c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f);
                const float dash[] = { 5.0f, 3.0f + 3.0f * (float) k };
                juce::Path d; juce::PathStrokeType (1.2f).createDashedStroke (d, ring, dash, 2); g.fillPath (d);
            }
            else g.drawEllipse (c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f, 1.1f);
        }
    }
    // the spiral arms: they turn (not when frozen), counter-turning for an octave down, twisting tighter with the pitch
    {
        const float twist = 3.4f + 1.8f * std::abs (pit);
        for (int arm = 0; arm < 3; ++arm)
        {
            juce::Path p;
            for (int i = 0; i <= 48; ++i)
            {
                const float u = (float) i / 48.0f, r = 8.0f + u * (R - 8.0f);
                const float a = rot * 3.0f + (float) arm * kTwoPi / 3.0f + u * twist;
                const float x = c.x + std::cos (a) * r, y = c.y + std::sin (a) * r * 0.92f;
                if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
            }
            g.setColour (skc::brass.withAlpha ((0.35f + 0.5f * inL + 0.2f * std::abs (pit)) * (1.0f - 0.5f * frz)));
            g.strokePath (p, juce::PathStrokeType (1.6f + 1.4f * inL));
        }
    }
    // the texture: speckle (soft blobs for the rumble, fine points for the noise)
    if (std::abs (tex) > 0.01f)
    {
        juce::Random rn (91);
        const int n = (int) (30.0f + 110.0f * std::abs (tex));
        const float live = juce::jlimit (0.0f, 1.0f, view.texLevel * 3.0f);
        for (int i = 0; i < n; ++i)
        {
            const float a = rn.nextFloat() * kTwoPi, r = R * (0.2f + 1.15f * rn.nextFloat());
            const float x = c.x + std::cos (a) * r * 1.5f, y = c.y + std::sin (a) * r * 0.9f;
            const float flick = 0.4f + 0.6f * std::sin (t * (1.0f + 3.0f * rn.nextFloat()) + (float) i);
            g.setColour ((tex < 0.0f ? skc::brass : skc::text).withAlpha (juce::jlimit (0.0f, 1.0f, (0.1f + 0.35f * live) * std::abs (flick))));
            if (tex < 0.0f) g.fillEllipse (x - 3.0f, y - 2.0f, 6.0f, 4.0f); else g.fillRect (x, y, 1.5f, 1.5f);
        }
    }
    // the colour: a vignette for the low-pass, a haze for the high-pass
    if (std::abs (col) > 0.02f)
    {
        const float a = std::abs (col);
        if (col < 0.0f)
        {
            g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, c.x, c.y, skc::bg.withAlpha (0.75f * a), c.x + 330.0f, c.y, true));
            g.fillRect (0.0f, 0.0f, 860.0f, 212.0f);
        }
        else
        {
            g.setGradientFill (juce::ColourGradient (skc::text.withAlpha (0.12f * a), c.x, c.y, juce::Colours::transparentBlack, c.x + 160.0f, c.y, true));
            g.fillEllipse (c.x - 160.0f, c.y - 160.0f, 320.0f, 320.0f);
        }
    }
    // the input, in the middle
    g.setGradientFill (juce::ColourGradient (skc::spark.withAlpha (0.35f + 0.65f * inL), c.x, c.y, skc::spark.withAlpha (0.0f), c.x + 14.0f, c.y, true));
    g.fillEllipse (c.x - 14.0f, c.y - 14.0f, 28.0f, 28.0f);
    g.setColour (skc::text.withAlpha (0.6f + 0.4f * inL)); g.fillEllipse (c.x - 3.0f, c.y - 3.0f, 6.0f, 6.0f);
    if (frz > 0.05f) { g.setColour (skc::steel.withAlpha (0.6f * frz)); g.drawEllipse (c.x - R - 4.0f, c.y - R - 4.0f, (R + 4.0f) * 2.0f, (R + 4.0f) * 2.0f, 2.0f); }

    // the clock and the delay, at the foot
    g.setFont (skc::sans (10.5f, true));
    g.setColour (skc::dim);
    g.drawText (juce::String (juce::roundToInt (haveView ? view.bpm : 120.0f)) + " BPM   " + juce::String (juce::roundToInt (haveView ? view.delayMs : 0.0f)) + " MS",
                juce::Rectangle<float> (c.x - 120.0f, 190.0f, 240.0f, 16.0f), juce::Justification::centred, false);
}

//==============================================================================
// the matrix
void WhorlMap::paintMatrix (juce::Graphics& g)
{
    g.setFont (captionFont());
    g.setColour (skc::brass);
    g.drawText ("WHO MOVES WHAT", juce::Rectangle<float> (16.0f, 8.0f, 200.0f, 18.0f), juce::Justification::centredLeft, false);
    g.setFont (skc::sans (10.0f));
    g.setColour (skc::dim);
    g.drawFittedText ("Drag across a cell to send a source to a destination (left lowers, right raises). Double-click clears it.",
                      juce::Rectangle<int> (16, 32, 150, 66), juce::Justification::topLeft, 6, 0.9f);
    // the sources, live
    for (int s = 0; s < kSources; ++s)
    {
        const float x = 256.0f + (float) s * 124.0f;
        g.setFont (captionFont()); g.setColour (skc::brass);
        g.drawText (kSrcLong[s], juce::Rectangle<float> (x, 6.0f, 120.0f, 16.0f), juce::Justification::centredLeft, false);
        const float v = haveView ? view.src[(size_t) s] : 0.0f;
        const float u = s == sEnv ? juce::jlimit (0.0f, 1.0f, v) : juce::jlimit (0.0f, 1.0f, 0.5f + 0.5f * v);
        g.setColour (skc::border); g.fillRect (x, 24.0f, 120.0f, 3.0f);
        g.setColour (skc::spark); g.fillRect (x + u * 120.0f - 2.0f, 21.0f, 4.0f, 9.0f);
    }
    // the destinations
    for (int d = 0; d < kDests; ++d)
    {
        const float y = 36.0f + (float) d * 21.0f;
        g.setFont (skc::sans (11.0f, true)); g.setColour (skc::text);
        g.drawText (kDestNames[d], juce::Rectangle<float> (176.0f, y, 76.0f, 19.0f), juce::Justification::centredRight, false);
        for (int s = 0; s < kSources; ++s)
        {
            const auto cr = cell (s, d);
            const float a = param (matIndex (s, d)) * 0.01f;
            const bool hot = (s == dragS && d == dragD) || (s == hoverS && d == hoverD);
            g.setColour (skc::panel.withAlpha (0.9f)); g.fillRoundedRectangle (cr, 2.0f);
            g.setColour (hot ? skc::brass : skc::border); g.drawRoundedRectangle (cr, 2.0f, hot ? 1.4f : 1.0f);
            if (std::abs (a) > 0.004f)
            {
                const float cx = cr.getCentreX(), w = std::abs (a) * cr.getWidth() * 0.5f;
                g.setColour ((a > 0.0f ? skc::brass : skc::steel).withAlpha (0.85f));
                g.fillRect (a > 0.0f ? cx : cx - w, cr.getY() + 2.0f, w, cr.getHeight() - 4.0f);
                g.setColour (skc::text); g.setFont (skc::sans (9.5f, true));
                g.drawText ((a > 0.0f ? "+" : "") + juce::String (juce::roundToInt (a * 100.0f)), cr.reduced (4.0f, 0.0f), a > 0.0f ? juce::Justification::centredLeft : juce::Justification::centredRight, false);
            }
            g.setColour (skc::border); g.fillRect (cr.getCentreX() - 0.5f, cr.getY() + 3.0f, 1.0f, cr.getHeight() - 6.0f);
        }
        // what is moving it now
        const float m = haveView ? view.mod[(size_t) d] : 0.0f;
        const float bx = 760.0f, bw = 88.0f;
        g.setColour (skc::panel.withAlpha (0.7f)); g.fillRoundedRectangle (bx, y, bw, 19.0f, 2.0f);
        g.setColour (skc::spark.withAlpha (0.9f));
        if (m >= 0.0f) g.fillRect (bx + bw * 0.5f, y + 4.0f, m * bw * 0.5f, 11.0f); else g.fillRect (bx + bw * 0.5f + m * bw * 0.5f, y + 4.0f, -m * bw * 0.5f, 11.0f);
        g.setColour (skc::border); g.fillRect (bx + bw * 0.5f - 0.5f, y + 2.0f, 1.0f, 15.0f);
    }
    g.setFont (skc::sans (9.5f)); g.setColour (skc::dim);
    g.drawText ("MOVING IT NOW", juce::Rectangle<float> (760.0f, 22.0f, 88.0f, 12.0f), juce::Justification::centred, false);
}

//==============================================================================
WhorlEditor::WhorlEditor (WhorlProcessor& p)
    : Editor (p, { "Who", "rl", "a delay, a reverb, a shimmer and a lot of motion",
                   "WHORL", "MULTI-EFFECT", { "SOUND", "MOTION" }, sk::ui::Emblem::circles, 3, "BOOK III", 3, 6 }),
      typed (p), map (p)
{
    setMap (map);
    hideTabStrip();   // the two Hands are switched from the plate
    setTightRows();

    // ---- the plate (860 x 212; map coordinates)
    auto keep = [this] (juce::Component* c) { soundOnly.push_back (c); return c; };
    keep (plate (std::make_unique<Caption> ("DELAY RANGE"), { 18, 8, 120, 18 }));
    {
        auto cg = std::make_unique<sk::ui::ChoiceGrid> (proc, pRange, 1);
        cg->setListStyle (true);
        keep (plate (std::move (cg), { 14, 28, 128, 72 }));
    }
    for (int h = 0; h < 2; ++h)
    {
        auto b = std::make_unique<sk::ui::TextButton> (h == 0 ? "SOUND" : "MOTION", true);
        b->setTooltip (h == 0 ? "The first Hand: the six effects." : "The second Hand: the modulation matrix and the sources' own settings.");
        b->onClick = [this, h] { switchHand (h); };
        handButton[h] = plate (std::move (b), { 14, 128 + 34 * h, 128, 28 });
    }
    handButton[0]->setToggleState (true, juce::dontSendNotification);
    {
        auto b = std::make_unique<sk::ui::TextButton> ("FREEZE", true);
        b->setTooltip (proc.paramHelp (pFreeze));
        b->onClick = [this]
        {
            if (auto* prm = typed.state->getParameter (typed.info (pFreeze).id))
            {
                prm->beginChangeGesture();
                prm->setValueNotifyingHost (typed.getParam (pFreeze) > 0.5f ? 0.0f : 1.0f);
                prm->endChangeGesture();
            }
        };
        freezeButton = plate (std::move (b), { 14, 102, 128, 22 });
    }

    // ---- the SOUND Hand: six cards with pictures
    const PV pv = [this] (int i) { return typed.getParam (i); };
    auto art = [this, pv] (int which)
    {
        return std::function<void (juce::Graphics&, juce::Rectangle<float>)> ([this, pv, which] (juce::Graphics& g, juce::Rectangle<float> box)
        {
            const Dsp::View* v = map.hasView() ? &map.currentView() : nullptr;
            switch (which)
            {
                case 0: artDelay (g, box, pv, v); break;
                case 1: artReverb (g, box, pv, v); break;
                case 2: artPitchMod (g, box, pv, v); break;
                case 3: artTexture (g, box, pv, v); break;
                case 4: artColor (g, box, pv, v); break;
                default: artMix (g, box, pv, v); break;
            }
        });
    };

    wideCard (0, "I DELAY", "tempo-synced echoes", art (0));
    row (0, pDelay, "Delay");
    row (0, pTime, "Time Step");
    row (0, pDelayTone, "Tone");
    row (0, pSpread, "Spread");

    wideCard (0, "II REVERB", "hall or gated", art (1));
    row (0, pReverb, "Reverb");
    row (0, pReverbSize, "Size");
    row (0, pReverbDamp, "Damping");

    wideCard (0, "III PITCH, MOD", "octaves and sweeps", art (2));
    row (0, pPitch, "Pitch");
    row (0, pMod, "Mod");
    choices (0, pModRate, 2);

    wideCard (0, "IV TEXTURE", "rumble or hiss", art (3));
    row (0, pTexture, "Texture");
    choices (0, pTexRoute, 2);

    wideCard (0, "V COLOR", "the DJ filter", art (4));
    row (0, pColor, "Color");
    row (0, pColorReso, "Resonance");
    choices (0, pColorMode, 1);

    wideCard (0, "VI MIX", "blend and motion", art (5));
    row (0, pMix, "Mix");
    choices (0, pMixMode, 2);
    row (0, pMotion, "Motion");
    row (0, pOutput, "Output");

    // ---- the MOTION Hand: the sources (no pictures: the plate shows them live)
    wideCard (1, "LFO 1", "a slow shape", {}, 2);
    choices (1, pL1Shape, 3);
    row (1, pL1Rate, "Rate");
    toggle (1, pL1Sync, "Sync to tempo");
    choices (1, pL1Div, 4);
    row (1, pL1Phase, "Phase");

    wideCard (1, "LFO 2", "another", {}, 2);
    choices (1, pL2Shape, 3);
    row (1, pL2Rate, "Rate");
    toggle (1, pL2Sync, "Sync to tempo");
    choices (1, pL2Div, 4);
    row (1, pL2Phase, "Phase");

    wideCard (1, "ENVELOPE", "follows your playing");
    row (1, pEnvAtk, "Attack");
    row (1, pEnvRel, "Release");
    row (1, pEnvGain, "Sensitivity");

    wideCard (1, "RANDOM, TEMPO", "steps and the clock");
    choices (1, pRndDiv, 2);
    row (1, pRndGlide, "Glide");
    toggle (1, pSync, "Host tempo");
    row (1, pTempo, "Free Tempo");

    finish();
}

void WhorlEditor::switchHand (int h)
{
    for (int i = 0; i < 2; ++i) if (handButton[i] != nullptr) handButton[i]->setToggleState (i == h, juce::dontSendNotification);
    for (auto* c : soundOnly) c->setVisible (h == 0);
    map.setHand (h);
    selectTab (h);
}

void WhorlEditor::tick()
{
    if (freezeButton != nullptr) freezeButton->setToggleState (typed.getParam (pFreeze) > 0.5f, juce::dontSendNotification);
}

void WhorlEditor::footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue)
{
    labels.add ("RANGE");  values.add (fmt (pRange));
    labels.add ("TIME");   values.add (map.hasView() ? juce::String (juce::roundToInt (map.currentView().delayMs)) + " ms" : juce::String ("-"));
    labels.add ("TEMPO");  values.add (map.hasView() ? juce::String (juce::roundToInt (map.currentView().bpm)) + " bpm" : juce::String ("-"));
    rightLabel = "MIX";
    rightValue = fmt (pMix) + (juce::roundToInt (typed.getParam (pMixMode)) == 1 ? " (add)" : "");
}
