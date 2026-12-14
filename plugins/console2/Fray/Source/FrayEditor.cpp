#include "FrayEditor.h"
#include "FrayAssets.h"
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
    const float split = std::min (300.0f, r.getWidth() * 0.44f);                   // the bands on the left, the speakers on the right
    g.drawText (">> HOW HARD EACH BAND PLAYS", r.withHeight (22.0f).withWidth (split).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    g.drawText (">> THE TREMOLO AT EACH SPEAKER", r.withTrimmedLeft (split).withHeight (22.0f).reduced (12.0f, 0.0f), juce::Justification::centredLeft, false);
    const int nb = haveView ? view.bands : 1, sl = haveView ? view.slots : 2;
    const char* bn[3] = { "LOW", "MID", "HIGH" };
    for (int b = 0; b < 3; ++b)
    {
        const float y = r.getY() + 30.0f + 22.0f * (float) b, x = r.getX() + 12.0f, w = split - 30.0f;
        const bool on = b < nb;
        g.setColour (kTextDim); g.setFont (mono (9.0f));
        g.drawText (nb == 1 ? (b == 0 ? "ALL" : "") : bn[b], juce::Rectangle<float> (x, y, 40.0f, 14.0f), juce::Justification::centredLeft, false);
        if (! on) continue;
        g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillRect (x + 44.0f, y + 2.0f, w - 44.0f, 10.0f);
        g.setColour (nb == 1 ? kLit : bandColour (b)); g.fillRect (x + 44.0f, y + 2.0f, (w - 44.0f) * (haveView ? view.bandLevel[b] : 0.0f), 10.0f);
    }
    static const char* nm8[8] = { "L", "R", "C", "LFE", "LS", "RS", "LSR", "RSR" };
    const int n = sl >= 8 ? 8 : (sl >= 6 ? 6 : std::max (1, std::min (2, sl)));
    const float x0 = r.getX() + split, ww = r.getWidth() - split - 12.0f, bw = ww / 8.0f;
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
    const bool tiny = r.getHeight() < 140.0f;                                        // a small card: the graph alone (the main page shows the bands)
    const float bandH = r.getHeight() < 150.0f ? 26.0f : 40.0f;
    const auto a = tiny ? r.reduced (12.0f, 26.0f).withTrimmedBottom (2.0f) : r.reduced (12.0f, 30.0f).withTrimmedBottom (bandH + 22.0f);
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
    g.drawText (tiny ? "L / R . RED: HURT . GOLD: HITS" : "TREMOLO LEVEL L / R . RED: HEALTH LOST . GOLD: HITS", a.withHeight (12.0f).translated (4.0f, 2.0f), juce::Justification::topLeft, false);
    if (tiny) return;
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
    footFaders (pMix, pOutput);                                                     // Mix and Output, long faders at the foot of both pages
    auto threeBands = [this] { return typed.getParam (pBands) > 0.5f; };

    //==========================================================================
    // MAIN. The glass: the curve and the tremolo over time, with Bands, Tone, Damage down the left and the tremolo's mode, Depth and Rate down the right.
    // Under it the drive (a mode and a drive for each band, the splits, Bias, Follow), the rest of the tremolo, and how hard each band plays.
    {
        const juce::Rectangle<int> G (30, 72, 840, 198);
        panel ({ 20, 64, 860, 214 });
        glass (G, [this] (juce::Graphics& g, juce::Rectangle<float> pad) { drawTop (g, pad); });
        choiceCell (cellRect (G, false, 0), "BANDS", pBands);
        valueCell (cellRect (G, false, 1), "TONE", pTone);
        valueCell (cellRect (G, false, 2), "DAMAGE", pDamage);
        choiceCell (cellRect (G, true, 0), "TREMOLO", pTrMode);
        valueCell (cellRect (G, true, 1), "DEPTH", pTrDepth);
        valueCell (cellRect (G, true, 2), "RATE", [this] { return typed.getParam (pTrSync) > 0.5f ? (int) pTrNote : (int) pTrRate; });
    }
    // the drive: the mode keys open the picker (a grid of the 24 modes with a picture of each curve); Mid and High are greyed out in 1 Band
    card ({ 20, 286, 420, 254 }, "THE DRIVE");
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
    {
        const char* nm[3] = { "Low Drive", "Mid Drive", "High Drive" };
        for (int b = 0; b < 3; ++b)
        {
            auto* k = key ({}, { 28 + 100 * b, 308, 98, 26 }, 9.0f, [] { return false; }, [this, b, pickPop] { pickTarget = b; openPop (pickPop); }, typed.paramHelp (pMode0 + b) + " Click to pick from the grid.");
            cycles.push_back ({ k, pMode0 + b });
            auto* d = dial (pDrv0 + b, nm[b], { 28 + 100 * b, 338, 98, 96 });
            if (b > 0) { k->enabledIf = [threeBands] { return threeBands(); }; d->enabledIf = [threeBands] { return threeBands(); }; }
        }
    }
    toggleKey (pOver, "OVERSAMPLE", { 330, 308, 102, 26 }, 8.5f); toggleKey (pDelta, "DELTA", { 330, 338, 102, 26 }, 9.0f);
    toggleKey (pLfe, "DRIVE LFE", { 330, 368, 102, 26 }, 8.5f);
    label ("1 BAND: LOW ONLY", { 330.0f, 404.0f, 102.0f, 11.0f }, true, juce::Justification::centred);
    dial (pX1, "Split 1", { 28, 438, 100, 96 })->enabledIf = [threeBands] { return threeBands(); };
    dial (pX2, "Split 2", { 129, 438, 100, 96 })->enabledIf = [threeBands] { return threeBands(); };
    dial (pBias, "Bias", { 230, 438, 100, 96 }); dial (pFollow, "Follow", { 331, 438, 100, 96 });
    // the rest of the tremolo
    card ({ 448, 286, 432, 140 }, "THE TREMOLO");
    dial (pTrShape, "Shape", { 456, 306, 92, 112 }); dial (pTrSpread, "Spread", { 548, 306, 92, 112 }); dial (pTrToDrv, "To Drive", { 640, 306, 92, 112 });
    toggleKey (pTrSync, "SYNC", { 736, 310, 136, 26 }, 10.0f); cycleKey (pTrNote, { 736, 340, 136, 26 });
    cycleKey (pOrder, { 736, 370, 136, 26 });
    // how hard each band plays and the tremolo at each speaker
    screen ({ 448, 434, 432, 106 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawRoom (g, r); });

    //==========================================================================
    thirdPageKey ("GAME", "The GAME page: the controls a game can drive, with their graphs and the 7.1 meters.");
    pageKey2.setVisible (false);                                              // no EXTRAS page (the page numbers stay: 2 is GAME)

    //==========================================================================
    // PAGE 3: GAME. The band on top; the glass: Health (drag its bar) and the hit's shape, with Drive, Tremolo, Speed | Level, Glide and the tremolo
    // when hurt; cards for the hit reaction, what it is doing, and the meters.
    beginPage (2);
    gameBand (pHealth, "Health");                                              // the game dial, THE GAME SENDS, Distance (SkGameBand.h)
    {
        const juce::Rectangle<int> G (30, 206, 840, 190);
        const auto P = padRect (G);
        const float split = 380.0f;
        panel ({ 20, 198, 860, 206 });
        glass (G, [this, split] (juce::Graphics& g, juce::Rectangle<float> pad)
        {
            drawHealth (g, pad.withWidth (split));
            g.setColour (kTextDim.withAlpha (0.28f)); g.fillRect (pad.getX() + split, pad.getY() + 8.0f, 1.0f, pad.getHeight() - 16.0f);
            drawHit (g, pad.withTrimmedLeft (split + 1.0f));
        });
        valueCell (cellRect (G, false, 0), "DRIVE", pHDrive);
        valueCell (cellRect (G, false, 1), "TREMOLO", pHTrem);
        valueCell (cellRect (G, false, 2), "SPEED", pHRate);
        valueCell (cellRect (G, true, 0), "LEVEL", pHOut);
        valueCell (cellRect (G, true, 1), "GLIDE", pHGlide);
        choiceCell (cellRect (G, true, 2), "HURT TREMOLO", pHTrMode);
        const int fh = P.getHeight() - 42;
        fader.setBounds (P.getX() + 12, P.getY() + 30, 36, fh);
        auto setH = [this, fh] (juce::Point<float> pt) { typed.setParamFromUi (pHealth, juce::jlimit (0.0f, 100.0f, std::round (100.0f * (1.0f - pt.y / (float) fh)))); };
        fader.onDown = setH; fader.onDrag = setH;
        fader.onDouble = [this] (juce::Point<float>) { typed.setParamFromUi (pHealth, 100.0f); };
        fader.setTooltip ("Drag: the Health the sound has (100 is clean). Double-click: back to 100.");
        addAndMakeVisible (fader); reg (fader);
    }
    card ({ 20, 412, 420, 128 }, "THE HIT: SHAPE, FIRE, BURST");
    cycleKey (pHitCurve, { 28, 434, 130, 26 });
    key ("FIRE", { 28, 466, 130, 26 }, 11.0f, [this] { return flash > 0.1f; }, [this] { typed.sendCommand (0); }, "Start a burst now, to hear what it does (needs Hit Burst above 0).");
    toggleKey (pHitFollow, "LOUDER HIT, HARDER", { 28, 498, 130, 34 }, 8.0f);
    dial (pHitAmt, "Burst", { 164, 432, 68, 100 }); dial (pHitTime, "Time", { 232, 432, 68, 100 }); dial (pHitThr, "Level", { 300, 432, 68, 100 }); dial (pHitTrem, "Flick", { 368, 432, 68, 100 });
    screen ({ 448, 412, 250, 128 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { drawLive (g, r); });
    screen ({ 706, 412, 174, 128 }, [this] (juce::Graphics& g, juce::Rectangle<float> r) { sk::game::title (g, r, "EVERY SPEAKER"); sk::game::drawMeters (g, r.withTrimmedTop (22.0f).reduced (6.0f, 4.0f), meters); });
    beginPage (0);
    enable3D (FrayAssets::getNamedResource, "Fray");                       // the 3D look (a test, off by default): plates for every page in Assets/
}
