#include "FrayEditor.h"
#include <algorithm>
#include <cmath>

using namespace fry;
using namespace sk::con;

juce::AudioProcessorEditor* FrayTraits::createEditor (sk::SkProcessorBase& p)
{
    sk::con::crt = true;
    setColours (juce::Colour (0xfff0a0d8), juce::Colour (0xffe040a8), juce::Colour (0xff181016), juce::Colour (0xfffae4f2), juce::Colour (0xffb48aa8));
    skc::grimoireAccent() = { juce::Colour (0xfff0a0d8), juce::Colour (0xffffd0ee), juce::Colour (0xffd8d2c4), juce::Colour (0xffff60c0) };
    auto content = std::make_unique<FrayConsole> (static_cast<FrayProcessor&> (p));
    return new sk::ui::ScaledEditor (p, std::move (content), FrayConsole::kW, FrayConsole::kH, 0.7f);
}

static juce::Colour bandColour (int i)
{
    static const juce::uint32 c[3] = { 0xffff6a8a, 0xffffc46b, 0xff6fd0ff };       // low, mid, high
    return juce::Colour (c[juce::jlimit (0, 2, i)]);
}

//==============================================================================
void FrayConsole::drawTop (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour (kText); g.setFont (mono (11.0f));
    g.drawText (">> THE CURVE . WHAT THE DRIVE DOES TO A WAVE", r.withHeight (24.0f).withWidth (r.getWidth() * 0.5f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    g.drawText (">> THE TREMOLO . OVER TIME", r.withTrimmedLeft (r.getWidth() * 0.5f).withHeight (24.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    // the curves: a square, the wave in on the bottom, out on the side
    const float side = std::min (r.getHeight() - 36.0f, r.getWidth() * 0.5f - 40.0f);
    const juce::Rectangle<float> a (r.getX() + 20.0f, r.getY() + 28.0f, side, side);
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRect (a);
    g.setColour (kTextDim.withAlpha (0.3f));
    g.drawVerticalLine ((int) a.getCentreX(), a.getY(), a.getBottom()); g.drawHorizontalLine ((int) a.getCentreY(), a.getX(), a.getRight());
    g.drawRect (a, 1.0f);
    juce::Path diag; diag.startNewSubPath (a.getX(), a.getBottom()); diag.lineTo (a.getRight(), a.getY());
    g.setColour (kTextDim.withAlpha (0.35f)); g.strokePath (diag, juce::PathStrokeType (1.0f, juce::PathStrokeType::curved));
    if (haveView)
    {
        const int nb = view.bands;
        for (int b = nb - 1; b >= 0; --b)
        {
            juce::Path p;
            for (int i = 0; i < Dsp::kCurve; ++i)
            {
                const float x = a.getX() + a.getWidth() * (float) i / (float) (Dsp::kCurve - 1);
                const float y = a.getCentreY() - juce::jlimit (-1.0f, 1.0f, view.curve[b][i]) * a.getHeight() * 0.5f;
                if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
            }
            g.setColour (nb == 1 ? kLit : bandColour (b)); g.strokePath (p, juce::PathStrokeType (b == 0 || nb == 1 ? 2.2f : 1.6f));
        }
    }
    g.setColour (kTextDim); g.setFont (mono (8.0f));
    g.drawText ("IN", juce::Rectangle<float> (a.getRight() - 24.0f, a.getBottom() - 12.0f, 22.0f, 10.0f), juce::Justification::right, false);
    g.drawText ("OUT", juce::Rectangle<float> (a.getX() + 2.0f, a.getY() + 1.0f, 30.0f, 10.0f), juce::Justification::left, false);
    // the key to the colours, to the right of the curves
    const float kx = a.getRight() + 14.0f;
    if (haveView)
    {
        const char* nm[3] = { "LOW", "MID", "HIGH" };
        for (int b = 0; b < (view.bands == 1 ? 1 : 3); ++b)
        {
            const float y = a.getY() + 6.0f + 18.0f * (float) b;
            g.setColour (view.bands == 1 ? kLit : bandColour (b)); g.fillRect (kx, y + 3.0f, 8.0f, 8.0f);
            g.setColour (kText); g.setFont (mono (9.0f));
            g.drawText (view.bands == 1 ? "WHOLE SOUND" : nm[b], juce::Rectangle<float> (kx + 14.0f, y, 90.0f, 14.0f), juce::Justification::centredLeft, false);
        }
    }
    // the tremolo
    const auto t = r.withTrimmedLeft (r.getWidth() * 0.5f + 8.0f).reduced (8.0f, 28.0f).withTrimmedBottom (4.0f).withTrimmedRight (6.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRect (t);
    g.setColour (kTextDim.withAlpha (0.25f));
    for (int k = 0; k <= 4; ++k) g.drawHorizontalLine ((int) (t.getY() + t.getHeight() * (float) k / 4.0f), t.getX(), t.getRight());
    const float dx = t.getWidth() / (float) (kHist - 1);
    auto line = [&] (const float* src, juce::Colour c, float w)
    {
        juce::Path p;
        for (int i = 0; i < kHist; ++i)
        {
            const int h = (histPos + i) % kHist;
            const float x = t.getX() + i * dx, y = t.getBottom() - t.getHeight() * juce::jlimit (0.0f, 1.0f, src[h]);
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        g.setColour (c); g.strokePath (p, juce::PathStrokeType (w));
    };
    line (dropHist, juce::Colour (0xffff6a5a).withAlpha (0.8f), 1.2f);
    if (haveView && view.slots >= 2) line (hist[1], juce::Colour (0xff6fd0ff).withAlpha (0.9f), 1.4f);
    line (hist[0], kLit, 1.8f);
    g.setColour (kTextDim); g.setFont (mono (8.0f));
    g.drawText ("FULL", juce::Rectangle<float> (t.getX() + 2, t.getY() + 1, 60, 10), juce::Justification::left, false);
    g.drawText ("DIPPED", juce::Rectangle<float> (t.getX() + 2, t.getBottom() - 10, 60, 10), juce::Justification::left, false);
    g.setColour (kText);
    g.drawText ("L", juce::Rectangle<float> (t.getRight() - 90, t.getY() + 1, 24, 10), juce::Justification::right, false);
    g.setColour (juce::Colour (0xff6fd0ff)); g.drawText ("R", juce::Rectangle<float> (t.getRight() - 62, t.getY() + 1, 24, 10), juce::Justification::right, false);
    g.setColour (juce::Colour (0xffff6a5a)); g.drawText ("DROPOUT", juce::Rectangle<float> (t.getRight() - 52, t.getY() + 1, 50, 10), juce::Justification::right, false);
}

void FrayConsole::drawRoom (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour (kText); g.setFont (mono (11.0f));
    g.drawText (">> HOW HARD EACH BAND PLAYS", r.withHeight (22.0f).withWidth (260.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    g.drawText (">> THE TREMOLO AT EACH SPEAKER", r.withTrimmedLeft (290.0f).withHeight (22.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    const int nb = haveView ? view.bands : 1, sl = haveView ? view.slots : 2;
    const char* bn[3] = { "LOW", "MID", "HIGH" };
    for (int b = 0; b < 3; ++b)
    {
        const float y = r.getY() + 30.0f + 22.0f * (float) b, x = r.getX() + 12.0f, w = 220.0f;
        const bool on = b < nb;
        g.setColour (kTextDim); g.setFont (mono (9.0f));
        g.drawText (nb == 1 ? (b == 0 ? "ALL" : "") : bn[b], juce::Rectangle<float> (x, y, 40.0f, 14.0f), juce::Justification::centredLeft, false);
        if (! on) continue;
        g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillRect (x + 44.0f, y + 2.0f, w - 44.0f, 10.0f);
        g.setColour (nb == 1 ? kLit : bandColour (b)); g.fillRect (x + 44.0f, y + 2.0f, (w - 44.0f) * (haveView ? view.bandLevel[b] : 0.0f), 10.0f);
    }
    static const char* nm8[8] = { "L", "R", "C", "LFE", "LS", "RS", "LSR", "RSR" };
    const int n = sl >= 8 ? 8 : (sl >= 6 ? 6 : std::max (1, std::min (2, sl)));
    const float x0 = r.getX() + 300.0f, ww = r.getWidth() - 320.0f, bw = ww / 8.0f;
    for (int c = 0; c < 8; ++c)
    {
        const float x = x0 + bw * (float) c + 4.0f, h = r.getHeight() - 58.0f, y0 = r.getY() + 28.0f;
        const bool on = c < n;
        g.setColour (juce::Colours::black.withAlpha (on ? 0.5f : 0.2f)); g.fillRect (x, y0, bw - 8.0f, h);
        if (on && haveView) { g.setColour (kLit.withAlpha (0.9f)); const float m = juce::jlimit (0.0f, 1.0f, view.trM[c]); g.fillRect (x, y0 + h * (1.0f - m), bw - 8.0f, h * m); }
        g.setColour (on ? kText : kTextDim.withAlpha (0.4f)); g.setFont (mono (8.5f));
        g.drawText (nm8[c], juce::Rectangle<float> (x - 4.0f, y0 + h + 2.0f, bw, 12.0f), juce::Justification::centred, false);
    }
}


//==============================================================================
// the mode picker (opened from a mode key): a grid of the 24 drive modes with a picture of each one's transfer curve, and a larger picture and a line about the one chosen or under the mouse
namespace
{
    struct ModePicker : juce::Component
    {
        std::function<int()> current; std::function<float()> drive; std::function<void (int)> onPick;
        int hover = -1;
        static constexpr int cols = 6, cw = 66, chh = 58;
        static juce::Rectangle<float> cell (int i) { return { (float) ((i % cols) * cw + 2), (float) ((i / cols) * chh + 2), (float) cw - 4, (float) chh - 4 }; }
        static void curvePath (juce::Path& p, int mode, float d, juce::Rectangle<float> a)
        {
            const double g = std::pow (10.0, 1.7 * (double) d);
            for (int i = 0; i <= 64; ++i)
            {
                const double u = -1.0 + 2.0 * i / 64.0;
                const double y = mode == 21 ? u : shape (mode, u, g, (double) d) - shape (mode, 0.0, g, (double) d);
                const float x = a.getX() + a.getWidth() * (float) i / 64.0f, yy = a.getCentreY() - (float) std::clamp (y, -1.15, 1.15) / 1.15f * a.getHeight() * 0.5f;
                if (i == 0) p.startNewSubPath (x, yy); else p.lineTo (x, yy);
            }
        }
        static void axes (juce::Graphics& g, juce::Rectangle<float> a)
        {
            g.setColour (kTextDim.withAlpha (0.3f)); g.drawVerticalLine ((int) a.getCentreX(), a.getY(), a.getBottom()); g.drawHorizontalLine ((int) a.getCentreY(), a.getX(), a.getRight());
            g.drawLine (a.getX(), a.getBottom(), a.getRight(), a.getY(), 0.6f);
        }
        void paint (juce::Graphics& g) override
        {
            const int cur = current ? current() : 0, shown = hover >= 0 ? hover : cur;
            for (int i = 0; i < 24; ++i)
            {
                const auto c = cell (i);
                g.setColour (kScreen); g.fillRoundedRectangle (c, 4.0f);
                g.setColour (i == cur ? kLit : (i == hover ? kTextDim : kTextDim.withAlpha (0.25f))); g.drawRoundedRectangle (c, 4.0f, i == cur ? 2.0f : 1.0f);
                const auto a = c.reduced (8.0f, 4.0f).withTrimmedBottom (14.0f);
                axes (g, a);
                juce::Path p; curvePath (p, i, 0.4f, a);
                g.setColour (i == cur ? kLit : kText); g.strokePath (p, juce::PathStrokeType (1.4f));
                g.setColour (i == cur ? kLit : kTextDim); g.setFont (mono (7.5f));
                g.drawText (juce::String (kModeNames[i]).toUpperCase(), c.withTrimmedTop (c.getHeight() - 14.0f), juce::Justification::centred, true);
            }
            // the big one
            const auto big = juce::Rectangle<float> (414.0f, 2.0f, 164.0f, 124.0f);
            g.setColour (kScreen); g.fillRoundedRectangle (big, 5.0f);
            const auto a = big.reduced (12.0f, 10.0f);
            axes (g, a);
            const float d = juce::jmax (0.25f, drive ? drive() : 0.4f);
            juce::Path p; curvePath (p, shown, d, a);
            g.setColour (kLit); g.strokePath (p, juce::PathStrokeType (2.0f));
            g.setColour (kTextDim); g.setFont (mono (7.5f)); g.drawText ("IN", a.withTop (a.getBottom() - 10.0f).withTrimmedLeft (a.getWidth() - 20.0f), juce::Justification::right, false);
            g.drawText ("OUT AT " + juce::String (juce::roundToInt (d * 100.0f)) + "% DRIVE", big.reduced (6.0f, 3.0f).withHeight (10.0f), juce::Justification::left, false);
            g.setColour (kInk); g.setFont (mono (10.0f)); g.drawText (juce::String (kModeNames[shown]).toUpperCase() + (shown == cur ? "  (CHOSEN)" : ""), juce::Rectangle<float> (414.0f, 132.0f, 164.0f, 14.0f), juce::Justification::centredLeft, true);
            g.setColour (kInkDim); g.setFont (mono (8.0f, false));
            g.drawFittedText (kModeInfo[shown], juce::Rectangle<int> (414, 150, 164, 90), juce::Justification::topLeft, 9);
        }
        int cellAt (juce::Point<int> pt) const { for (int i = 0; i < 24; ++i) if (cell (i).contains (pt.toFloat())) return i; return -1; }
        void mouseMove (const juce::MouseEvent& e) override { const int h = cellAt (e.getPosition()); if (h != hover) { hover = h; repaint(); } }
        void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
        void mouseDown (const juce::MouseEvent& e) override { const int i = cellAt (e.getPosition()); if (i >= 0 && onPick) onPick (i); }
    };
}

//==============================================================================
sk::con::Key* FrayConsole::cycleKey (int param, juce::Rectangle<int> b)
{
    auto* k = key ({}, b, 9.0f, [] { return false; }, [this, param] { sk::slate::pickChoice (typed, param, cycles); }, typed.paramHelp (param) + (typed.info (param).numChoices > 2 ? " Click to choose." : " Click to change."));
    cycles.push_back ({ k, param }); markChoice (k, param); return k;
}

//==============================================================================
// PAGE 3
void FrayConsole::drawHealth (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace sk::game;
    title (g, r, "HEALTH . CLEAN TO BROKEN");
    const int kC = Dsp::kCurve;
    const float hv = typed.getParam (pHealth) * 0.01f, sev = haveView ? view.sev : 1.0f - hv, t = now();
    const auto f = juce::Rectangle<float> (r.getX() + 12.0f, r.getY() + 30.0f, 36.0f, r.getHeight() - 42.0f);
    g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (f, 4.0f);
    const auto col = juce::Colour (0xff6fe07a).interpolatedWith (juce::Colour (0xffff4a4a), juce::jlimit (0.0f, 1.0f, 1.0f - hv));
    g.setColour (col.withAlpha (0.85f)); g.fillRoundedRectangle (f.withTrimmedTop (f.getHeight() * (1.0f - hv)), 4.0f);
    g.setColour (kText); g.fillRect (f.getX() - 3.0f, f.getY() + f.getHeight() * (1.0f - hv) - 1.0f, f.getWidth() + 6.0f, 2.0f);
    const float beat = std::pow (juce::jmax (0.0f, std::sin (t * (3.0f + 9.0f * sev))), 6.0f);
    const auto hc = juce::Point<float> (f.getCentreX(), r.getY() + 20.0f);
    g.setColour (col.withAlpha (0.6f + 0.4f * beat)); g.fillEllipse (hc.x - 5.0f - 2.0f * beat, hc.y - 5.0f - 2.0f * beat, 10.0f + 4.0f * beat, 10.0f + 4.0f * beat);
    g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawText (juce::String (juce::roundToInt (hv * 100.0f)) + "%", f.withTrimmedTop (f.getHeight() - 14.0f), juce::Justification::centred, false);
    const auto cr = juce::Rectangle<float> (r.getX() + 66.0f, r.getY() + 30.0f, 150.0f, r.getHeight() - 42.0f);
    g.setColour (juce::Colours::black.withAlpha (0.4f)); g.fillRoundedRectangle (cr, 3.0f);
    grid (g, cr, 4, 4);
    g.setColour (kTextDim.withAlpha (0.5f)); g.drawLine (cr.getX(), cr.getBottom(), cr.getRight(), cr.getY(), 1.0f);
    if (haveView)
    {
        juce::Path p;
        for (int i = 0; i < kC; ++i)
        {
            const float x = cr.getX() + cr.getWidth() * (float) i / (float) (kC - 1), y = cr.getCentreY() - juce::jlimit (-1.0f, 1.0f, view.curve[0][i]) * cr.getHeight() * 0.5f;
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        g.setColour (col); g.strokePath (p, juce::PathStrokeType (2.0f));
        const float ph = std::fmod (t * 0.7f, 1.0f), xin = std::sin (ph * 6.2831853f);
        const int ix = juce::jlimit (0, kC - 1, (int) ((xin * 0.5f + 0.5f) * (kC - 1)));
        g.setColour (kText); g.fillEllipse (cr.getX() + cr.getWidth() * (xin * 0.5f + 0.5f) - 3.0f, cr.getCentreY() - juce::jlimit (-1.0f, 1.0f, view.curve[0][ix]) * cr.getHeight() * 0.5f - 3.0f, 6.0f, 6.0f);
    }
    g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawText ("THE CURVE NOW", cr.withHeight (12.0f).translated (4.0f, 2.0f), juce::Justification::topLeft, false);
    const auto br = juce::Rectangle<float> (r.getX() + 236.0f, r.getY() + 30.0f, r.getWidth() - 250.0f, r.getHeight() - 42.0f);
    const bool sm = r.getHeight() < 120.0f;   // the label sits on the bar when the panel is short
    const float lh = sm ? 0.0f : 12.0f;
    const char* nm[4] = { "DRIVE", "TREMOLO", "RATE", "LEVEL" };
    const float tgt[4] = { typed.getParam (pHDrive) * 0.01f, typed.getParam (pHTrem) * 0.01f, typed.getParam (pHRate) * 0.01f, juce::jlimit (0.0f, 1.0f, -typed.getParam (pHOut) / 12.0f) };
    for (int i = 0; i < 4; ++i)
    {
        const auto row = juce::Rectangle<float> (br.getX(), br.getY() + i * (br.getHeight() / 4.0f), br.getWidth(), br.getHeight() / 4.0f - 4.0f);
        g.setColour (juce::Colours::black.withAlpha (0.45f)); g.fillRoundedRectangle (row.withTrimmedTop (lh), 2.0f);
        g.setColour (col.withAlpha (0.25f)); g.fillRect (row.withTrimmedTop (lh).withWidth (row.getWidth() * tgt[i]));
        g.setColour (col); g.fillRect (row.withTrimmedTop (lh).withWidth (row.getWidth() * tgt[i] * sev));
        g.setColour (sm ? kText : kTextDim); g.setFont (mono (sm ? 8.0f : 8.5f)); g.drawText (nm[i], (sm ? row : row.withHeight (12.0f)).reduced (sm ? 4.0f : 0.0f, 0.0f), juce::Justification::centredLeft, false);
    }
}

void FrayConsole::drawHit (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace sk::game;
    title (g, r, "HIT REACTION");
    const auto a = r.reduced (12.0f, 28.0f).withTrimmedBottom (4.0f);
    g.setColour (juce::Colours::black.withAlpha (0.4f)); g.fillRoundedRectangle (a, 3.0f);
    grid (g, a, 4, 2);
    const int cv = juce::roundToInt (typed.getParam (pHitCurve)); const float amt = typed.getParam (pHitAmt) * 0.01f;
    auto shape = [cv] (float u) { return cv == 0 ? std::exp (-4.0f * u) : (cv == 1 ? 1.0f - u : (1.0f - u) * (0.55f + 0.45f * std::cos (6.2831853f * 3.0f * u))); };
    juce::Path p; p.startNewSubPath (a.getX(), a.getBottom());
    for (int i = 0; i <= 80; ++i) { const float u = (float) i / 80.0f; p.lineTo (a.getX() + a.getWidth() * u, a.getBottom() - a.getHeight() * 0.9f * amt * juce::jmax (0.0f, shape (u))); }
    p.lineTo (a.getRight(), a.getBottom()); p.closeSubPath();
    g.setColour (kLit.withAlpha (0.2f)); g.fillPath (p); g.setColour (kLit); g.strokePath (p, juce::PathStrokeType (1.6f));
    const float e = haveView ? view.hitEnv : 0.0f;
    if (e > 0.01f) { g.setColour (kText); g.fillRect (a.getX(), a.getBottom() - a.getHeight() * 0.9f * juce::jlimit (0.0f, 1.0f, e) - 1.0f, a.getWidth(), 2.0f); }
    if (flash > 0.0f) { g.setColour (juce::Colour (0xffffe08a).withAlpha (flash * 0.35f)); g.fillRoundedRectangle (a, 3.0f); }
    g.setColour (kTextDim); g.setFont (mono (8.5f));
    g.drawText (juce::String (juce::roundToInt (typed.getParam (pHitTime))) + " MS", a.withTrimmedTop (a.getHeight() - 12.0f).reduced (4.0f, 0.0f), juce::Justification::centredRight, false);
}

void FrayConsole::drawLive (juce::Graphics& g, juce::Rectangle<float> r)
{
    using namespace sk::game;
    title (g, r, "WHAT IT IS DOING . LAST 8 S");
    const float bandH = r.getHeight() < 150.0f ? 26.0f : 40.0f;
    const auto a = r.reduced (12.0f, 30.0f).withTrimmedBottom (bandH + 22.0f);
    g.setColour (juce::Colours::black.withAlpha (0.4f)); g.fillRoundedRectangle (a, 3.0f);
    grid (g, a, 8, 2);
    const float dx = a.getWidth() / (float) (kHist - 1);
    juce::Path l, rr, sv;
    for (int i = 0; i < kHist; ++i)
    {
        const int h = (histPos + i) % kHist; const float x = a.getX() + i * dx;
        const float yl = a.getBottom() - a.getHeight() * juce::jlimit (0.0f, 1.0f, hist[0][h]), yr = a.getBottom() - a.getHeight() * juce::jlimit (0.0f, 1.0f, hist[1][h]), ys = a.getBottom() - a.getHeight() * juce::jlimit (0.0f, 1.0f, sevHist[h]);
        if (i == 0) { l.startNewSubPath (x, yl); rr.startNewSubPath (x, yr); sv.startNewSubPath (x, ys); } else { l.lineTo (x, yl); rr.lineTo (x, yr); sv.lineTo (x, ys); }
        if (hitHist[h] > 0.05f) { g.setColour (juce::Colour (0xffffe08a).withAlpha (0.45f * hitHist[h])); g.fillRect (x, a.getY(), dx + 0.5f, a.getHeight()); }
    }
    juce::Path fill (sv); fill.lineTo (a.getRight(), a.getBottom()); fill.lineTo (a.getX(), a.getBottom()); fill.closeSubPath();
    g.setColour (juce::Colour (0xffff4a4a).withAlpha (0.14f)); g.fillPath (fill);
    g.setColour (juce::Colour (0xffff4a4a).withAlpha (0.7f)); g.strokePath (sv, juce::PathStrokeType (1.2f));
    g.setColour (bandColour (2)); g.strokePath (l, juce::PathStrokeType (1.5f));
    g.setColour (bandColour (0)); g.strokePath (rr, juce::PathStrokeType (1.5f));
    g.setColour (kTextDim); g.setFont (mono (8.5f));
    g.drawText ("TREMOLO LEVEL L / R . RED: HEALTH LOST . GOLD: HITS", a.withHeight (12.0f).translated (4.0f, 2.0f), juce::Justification::topLeft, false);
    const auto b = r.reduced (12.0f, 0.0f).withTop (a.getBottom() + 8.0f).withHeight (bandH);
    for (int i = 0; i < 3; ++i)
    {
        const float lv = haveView ? view.bandLevel[i] : 0.0f; const auto c = b.withTrimmedLeft (i * b.getWidth() / 3.0f).withWidth (b.getWidth() / 3.0f - 8.0f);
        g.setColour (juce::Colours::black.withAlpha (0.45f)); g.fillRoundedRectangle (c.withHeight (14.0f), 2.0f);
        g.setColour (bandColour (i).withAlpha (0.3f + 0.2f * std::sin (now() * 6.0f + (float) i))); g.fillRect (c.withHeight (14.0f).withWidth (c.getWidth() * lv));
        g.setColour (bandColour (i)); g.fillRect (c.withHeight (14.0f).withWidth (c.getWidth() * lv * 0.92f));
        g.setColour (kTextDim); g.drawText (i == 0 ? "LOW DRIVE" : (i == 1 ? "MID DRIVE" : "HIGH DRIVE"), c.withTrimmedTop (16.0f), juce::Justification::centredLeft, false);
    }
}

void FrayConsole::tick()
{
    if (typed.copyView (view))
    {
        haveView = true;
        hist[0][histPos] = view.trM[0]; hist[1][histPos] = view.slots >= 2 ? view.trM[1] : view.trM[0]; dropHist[histPos] = view.dropG;
        sevHist[histPos] = view.sev; hitHist[histPos] = view.hitEnv;
        histPos = (histPos + 1) % kHist;
        if (view.hitEnv > 0.5f && ! hitWas) flash = 1.0f;
        hitWas = view.hitEnv > 0.5f ? true : (view.hitEnv < 0.2f ? false : hitWas);
    }
    {
        float m8[8]; const int mask = typed.copyMeters (m8); float w8[8]; typed.copyWetMeters (w8); meters.update (m8, mask, w8);
        flash = juce::jmax (0.0f, flash - 0.06f);
        if (getPage() == 2) repaint();
        if (picker != nullptr && picker->isShowing()) picker->repaint();
    }
    for (auto& c : cycles)
    {
        const auto& pi = typed.info (c.second); const int i = juce::roundToInt (typed.getParam (c.second));
        const juce::String t = juce::isPositiveAndBelow (i, pi.numChoices) ? juce::String (pi.choices[i]).toUpperCase() : juce::String();
        if (c.first->text != t) { c.first->text = t; c.first->repaint(); }
    }
}

FrayConsole::FrayConsole (FrayProcessor& p) : Console (p, "Fray", "Drive . tremolo . damage", kW, kH), typed (p)
{
    for (int i = 0; i < kHist; ++i) { hist[0][i] = hist[1][i] = dropHist[i] = 1.0f; }
    panel ({ 20, 64, 860, 170 });
    screen ({ 28, 72, 844, 154 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawTop (g, r); });
    panel ({ 20, 242, 420, 280 }); panel ({ 448, 242, 300, 280 }); panel ({ 756, 242, 124, 280 });
    panel ({ 20, 530, 860, 112 });

    // the drive
    label ("DRIVE", { 34, 247, 200, 14 });
    // the mode keys open the picker (a grid of the 24 modes with a picture of each curve); Mid and High are greyed out in 1 Band
    auto threeBands = [this] { return typed.getParam (pBands) > 0.5f; };
    const int pickPop = popPanel ("DRIVE MODE", "Click a mode to choose it for this band. The small picture is its transfer curve at 40 % drive: the wave goes in along the bottom and comes out along the side. Click outside to close.", 600, 316, { 150, 150 });
    picker = std::make_unique<ModePicker>();
    {
        auto* mp = static_cast<ModePicker*> (picker.get());
        mp->current = [this] { return juce::roundToInt (typed.getParam (pMode0 + pickTarget)); };
        mp->drive = [this] { return typed.getParam (pDrv0 + pickTarget) * 0.01f; };
        mp->onPick = [this] (int i) { typed.setParamFromUi (pMode0 + pickTarget, (float) i); };
        mp->setBounds (10, 28, 584, 250);
        popPanels[(size_t) pickPop]->addAndMakeVisible (*mp);
    }
    for (int b = 0; b < 3; ++b)
    {
        auto* k = key ({}, { 28 + 100 * b, 266, 98, 26 }, 9.0f, [] { return false; }, [this, b, pickPop] { pickTarget = b; openPop (pickPop); }, typed.paramHelp (pMode0 + b));
        cycles.push_back ({ k, pMode0 + b });
        if (b > 0) k->enabledIf = [threeBands] { return threeBands(); };
    }
    cycleKey (pBands, { 330, 266, 102, 26 });
    dial (pDrv0, "Low Drive", { 28, 296, 98, 94 });
    dial (pDrv1, "Mid Drive", { 128, 296, 98, 94 })->enabledIf = [threeBands] { return threeBands(); };
    dial (pDrv2, "High Drive", { 228, 296, 98, 94 })->enabledIf = [threeBands] { return threeBands(); };
    dial (pTone, "Tone", { 330, 296, 100, 94 });
    dial (pMix, "Mix", { 28, 394, 98, 94 }); dial (pOutput, "Output", { 128, 394, 98, 94 });
    toggleKey (pOver, "OVERSAMPLE 2X", { 236, 402, 196, 26 }, 10.0f); toggleKey (pDelta, "DELTA LISTEN", { 236, 434, 196, 26 }, 10.0f);
    {
        auto* n = screen ({ 28, 494, 404, 22 }, [] (juce::Graphics& g, juce::Rectangle<float> r)
        { g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawFittedText ("Click a mode key to pick from the grid. In 1 Band only the first (Low) mode and drive count.", r.reduced (6.0f, 2.0f).toNearestInt(), juce::Justification::centredLeft, 1); });
        (void) n;
    }
    // the tremolo
    label ("TREMOLO", { 462, 247, 200, 14 });
    cycleKey (pTrMode, { 456, 266, 284, 26 });
    dial (pTrRate, "Rate", { 454, 296, 94, 94 }); dial (pTrDepth, "Depth", { 548, 296, 94, 94 }); dial (pTrShape, "Shape", { 642, 296, 94, 94 });
    dial (pTrSpread, "Spread", { 454, 394, 94, 94 }); dial (pTrToDrv, "To Drive", { 548, 394, 94, 94 });
    toggleKey (pTrSync, "SYNC", { 648, 402, 88, 26 }, 10.0f); cycleKey (pTrNote, { 648, 434, 88, 26 });
    cycleKey (pOrder, { 456, 492, 284, 26 });
    // damage
    label ("DAMAGE", { 770, 247, 100, 14 });
    dial (pDamage, "Damage", { 764, 296, 108, 94 });
    {   // what used to be page 2 (EXTRAS): two popovers
        const int psplit = popPanel ("SPLIT . 3 BANDS", "The two crossovers split the sound for 3 Bands: Low below the first, High above the second, Mid between. They do nothing in 1 Band.", 300, 190, { 560, 330 });
        popDial (psplit, pX1, "Crossover 1", { 12, 32, 132, 120 }); popDial (psplit, pX2, "Crossover 2", { 156, 32, 132, 120 });
        const int pmore = popPanel ("DRIVE EXTRAS", "Bias pushes the wave off centre before the drive for even harmonics (the DC is taken out). Follow lets the sound's own level move the drive: positive drives loud parts harder.", 400, 250, { 460, 280 });
        popDial (pmore, pBias, "Bias", { 12, 32, 120, 120 }); popDial (pmore, pFollow, "Follow", { 136, 32, 120, 120 }); popToggle (pmore, pLfe, "DRIVE THE LFE TOO", { 260, 60, 130, 44 }, 9.0f);
        key ("SPLIT...", { 764, 400, 108, 26 }, 10.0f, [] { return false; }, [this, psplit] { openPop (psplit); }, "The two crossovers for 3 Bands.");
        key ("MORE...", { 764, 432, 108, 26 }, 10.0f, [] { return false; }, [this, pmore] { openPop (pmore); }, "Bias, Follow and driving the LFE.");
    }

    // the bottom screen
    screen ({ 28, 536, 844, 100 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawRoom (g, r); });

    //==========================================================================
    // PAGE 2
    thirdPageKey ("GAME", "The GAME page: the controls a game can drive, with their graphs and the 7.1 meters.");
    auto topGraph = [this]
    {
        panel ({ 20, 64, 860, 126 });
        screen ({ 28, 72, 844, 110 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawTop (g, r); });
    };
    pageKey2.setVisible (false);                                              // no EXTRAS page: its settings are popovers on MAIN (the page numbers stay: 2 is GAME)

    //==========================================================================
    // PAGE 3: GAME. Health, Hit Reaction, what it is doing, the output meters
    beginPage (2);
    gameBand (pHealth, "Health");                                              // the game dial, THE GAME SENDS, Distance (SkGameBand.h)
    panel ({ 20, 198, 560, 222 }); panel ({ 588, 198, 292, 222 }); panel ({ 20, 428, 560, 214 }); panel ({ 588, 428, 292, 214 });
    label ("HEALTH", { 34, 202, 200, 14 }); label ("HIT REACTION", { 602, 202, 200, 14 }); label ("LIVE", { 34, 432, 200, 14 }); label ("OUTPUT", { 602, 432, 200, 14 });
    screen ({ 28, 218, 544, 100 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawHealth (g, r); });
    {
        fader.setBounds (28 + 12, 218 + 30, 36, 58);
        auto setH = [this] (juce::Point<float> p) { typed.setParamFromUi (pHealth, juce::jlimit (0.0f, 100.0f, std::round (100.0f * (1.0f - p.y / 58.0f)))); };
        fader.onDown = setH; fader.onDrag = setH;
        fader.onDouble = [this] (juce::Point<float>) { typed.setParamFromUi (pHealth, 100.0f); };
        fader.setTooltip ("Drag: the Health the sound has (100 is clean). Double-click: back to 100.");
        addAndMakeVisible (fader); reg (fader);
    }
    dial (pHDrive, "Drive", { 28, 322, 104, 92 }); dial (pHTrem, "Tremolo", { 136, 322, 104, 92 }); dial (pHRate, "Speed", { 244, 322, 104, 92 }); dial (pHOut, "Level", { 352, 322, 104, 92 }); dial (pHGlide, "Glide", { 460, 322, 104, 92 });
    screen ({ 596, 218, 276, 70 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawHit (g, r); });
    cycleKey (pHitCurve, { 596, 292, 136, 24 });
    key ("FIRE", { 736, 292, 136, 24 }, 11.0f, [this] { return flash > 0.1f; }, [this] { typed.sendCommand (0); }, "Start a burst now, to hear what it does (needs Hit Burst above 0).");
    toggleKey (pHitFollow, "LOUDER HIT, HARDER", { 596, 320, 276, 18 }, 9.0f);
    dial (pHitAmt, "Burst", { 596, 340, 69, 78 }); dial (pHitTime, "Time", { 665, 340, 69, 78 }); dial (pHitThr, "Level", { 734, 340, 69, 78 }); dial (pHitTrem, "Flick", { 803, 340, 69, 78 });
    screen ({ 28, 448, 544, 128 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawLive (g, r); });
    label ("TREMOLO WHEN HURT", { 34, 580, 200, 12 }, true);
    cycleKey (pHTrMode, { 28, 596, 544, 24 });
    screen ({ 596, 448, 276, 186 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { sk::game::title (g, r, "EVERY SPEAKER"); sk::game::drawMeters (g, r.withTrimmedTop (22.0f).reduced (6.0f, 4.0f), meters); });
    beginPage (0);
}
