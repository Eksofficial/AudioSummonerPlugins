#pragma once
// Pieces shared by the third ("GAME") page of the consoles: the 7.1 output meters, an animated clock and
// small drawing helpers for the graphs. Header only, no dependence on a console: the drawing functions are templates on a Style (lit(), text(), dim(), font (size))
// which each window supplies (SkGameKit.h has the one for the kit's Console and wrappers that use it).
#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>
#include <functional>

namespace sk::game
{
    // seconds, for animation (wraps rarely, fine for sin())
    inline float now() { return (float) std::fmod ((double) juce::Time::getMillisecondCounterHiRes() * 0.001, 3600.0); }

    // the output meters: one bar per speaker with a peak hold. update() is called from tick() with the processor's copyMeters().
    struct MeterState
    {
        float lvl[8] {}, hold[8] {}, age[8] {}, wet[8] {};
        int mask = 3; bool hasWet = false;
        void update (const float* in8, int m, const float* wet8 = nullptr)
        {
            mask = m; hasWet = wet8 != nullptr;
            if (wet8 != nullptr) for (int i = 0; i < 8; ++i) wet[i] = wet8[i];
            for (int i = 0; i < 8; ++i)
            {
                lvl[i] = in8[i];
                if (in8[i] >= hold[i]) { hold[i] = in8[i]; age[i] = 0.0f; }
                else if ((age[i] += 1.0f / 30.0f) > 0.8f) hold[i] *= 0.93f;
            }
        }
    };

    inline float dbPos (float lin) { return juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (lin, -80.0f) + 60.0f) / 60.0f); }

    // 8 vertical bars with labels. Absent speakers are drawn dim.
    inline juce::Colour wetColour (juce::Colour lit) { return lit.withRotatedHue (0.42f).withSaturation (juce::jmax (0.55f, lit.getSaturation())).withBrightness (0.95f); }
    template <class S>
    inline void drawMetersT (juce::Graphics& g, juce::Rectangle<float> r, const MeterState& m)
    {
        const auto kLit = S::lit(), kText = S::text(), kTextDim = S::dim();
        static const char* nm[8] = { "L", "R", "C", "LFE", "Ls", "Rs", "Lsr", "Rsr" };
        g.setFont (S::font (8.5f));
        const float w = r.getWidth() / 8.0f, top = r.getY() + (m.hasWet ? 15.0f : 4.0f), bot = r.getBottom() - 16.0f;
        for (int i = 0; i < 8; ++i)
        {
            const bool on = (m.mask >> i) & 1;
            const auto col = juce::Rectangle<float> (r.getX() + w * (float) i + w * 0.22f, top, w * 0.56f, bot - top);
            g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (col, 2.0f);
            if (on)
            {
                const float p = dbPos (m.lvl[i]), h = (bot - top) * p;
                juce::ColourGradient gr (kLit.withAlpha (0.95f), col.getX(), bot, (p > 0.92f ? juce::Colour (0xffff6b5e) : kLit.brighter (0.5f)), col.getX(), top, false);
                g.setGradientFill (gr); g.fillRoundedRectangle (col.withTop (bot - h).withHeight (juce::jmax (0.0f, h)), 2.0f);
                const float hy = bot - (bot - top) * dbPos (m.hold[i]);
                g.setColour (kText); g.fillRect (col.getX(), hy - 1.0f, col.getWidth(), 2.0f);
                if (m.hasWet)                                                    // what the effect adds or removes (the output minus the dry), beside it
                {
                    const float pw = dbPos (m.wet[i]), hw = (bot - top) * pw;
                    const auto wc = wetColour (kLit);
                    const auto wr = juce::Rectangle<float> (col.getRight() + 1.0f, bot - hw, juce::jmax (3.0f, w * 0.14f), juce::jmax (0.0f, hw));
                    g.setColour (wc); g.fillRoundedRectangle (wr, 1.5f);
                }
            }
            g.setColour (on ? kText : kTextDim.withAlpha (0.5f));
            g.drawText (nm[i], juce::Rectangle<float> (r.getX() + w * (float) i, bot + 2.0f, w, 12.0f), juce::Justification::centred, false);
        }
        if (m.hasWet)
        {
            g.setFont (S::font (8.0f));
            g.setColour (kLit); g.drawText ("OUT", juce::Rectangle<float> (r.getX() + 2.0f, r.getY(), 30.0f, 12.0f), juce::Justification::centredLeft, false);
            g.setColour (wetColour (kLit)); g.drawText ("WET (THE CHANGE)", juce::Rectangle<float> (r.getX() + 30.0f, r.getY(), 120.0f, 12.0f), juce::Justification::centredLeft, false);
        }
        g.setColour (kTextDim.withAlpha (0.4f));
        for (float db : { -6.0f, -18.0f, -36.0f }) { const float y = bot - (bot - top) * dbPos (juce::Decibels::decibelsToGain (db)); g.drawHorizontalLine ((int) y, r.getX(), r.getRight()); }
    }

    // a faint grid in a screen
    template <class S>
    inline void gridT (juce::Graphics& g, juce::Rectangle<float> r, int nx, int ny)
    {
        g.setColour (S::dim().withAlpha (0.18f));
        for (int i = 1; i < nx; ++i) g.drawVerticalLine ((int) (r.getX() + r.getWidth() * (float) i / (float) nx), r.getY(), r.getBottom());
        for (int i = 1; i < ny; ++i) g.drawHorizontalLine ((int) (r.getY() + r.getHeight() * (float) i / (float) ny), r.getX(), r.getRight());
    }

    // y(x) over x in 0..1 drawn as a line in r (y in 0..1, 1 at the top)
    template <class S, typename F>
    inline void curveT (juce::Graphics& g, juce::Rectangle<float> r, F&& f, juce::Colour c, float thick = 1.6f, int steps = 96)
    {
        juce::Path p;
        for (int i = 0; i <= steps; ++i)
        {
            const float x = (float) i / (float) steps, y = juce::jlimit (-0.05f, 1.05f, (float) f (x));
            const float px = r.getX() + r.getWidth() * x, py = r.getBottom() - r.getHeight() * y;
            if (i == 0) p.startNewSubPath (px, py); else p.lineTo (px, py);
        }
        g.setColour (c); g.strokePath (p, juce::PathStrokeType (thick));
    }

    template <class S>
    inline void titleT (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& t)
    {
        g.setColour (S::text()); g.setFont (S::font (11.0f));
        g.drawText (">> " + t, r.withHeight (20.0f).reduced (8.0f, 0.0f), juce::Justification::centredLeft, false);
    }
    template <class S>
    inline void noteT (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& t, float size = 8.5f)
    {
        g.setColour (S::dim()); g.setFont (S::font (size));
        g.drawFittedText (t, r.reduced (8.0f, 4.0f).toNearestInt(), juce::Justification::topLeft, 6);
    }

    // a transparent layer over a screen that catches the mouse (a click or drag, the wheel, a double click)
    class Touch : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        std::function<void (juce::Point<float>)> onDown, onDrag;
        std::function<void()> onUp;
        std::function<void (juce::Point<float>, float)> onWheel;
        std::function<void (juce::Point<float>)> onDouble;
        Touch() { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void mouseDown (const juce::MouseEvent& e) override { if (onDown) onDown (e.position); }
        void mouseDrag (const juce::MouseEvent& e) override { if (onDrag) onDrag (e.position); }
        void mouseUp (const juce::MouseEvent&) override { if (onUp) onUp(); }
        void mouseDoubleClick (const juce::MouseEvent& e) override { if (onDouble) onDouble (e.position); }
        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override { if (onWheel) onWheel (e.position, w.deltaY); }
    };
}
