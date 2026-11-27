#pragma once

// Vessel 1.26: the console layout (an alternative window, after Temper 2.5): flat charcoal panels, dark terminal screens, black knobs with Vessel's
// lilac, lit keys. The parts below are Vessel's own copies of Temper's (no kit change).

#include "SkUI.h"
#include <functional>
#include <memory>
#include <vector>

namespace vcon
{
    inline juce::Colour col (juce::uint32 v) { return juce::Colour (v); }
    inline const juce::Colour kBack = col (0xff131519), kPanel = col (0xff1f2328), kPanelHi = col (0xff2a3036), kPanelLo = col (0xff15181c), kWell = col (0xff191c20),
                              kInk = col (0xffc9ced4), kInkDim = col (0xff7d848c), kScreen = col (0xff1a1d1f), kText = col (0xffe8f0e4), kTextDim = col (0xff86948b),
                              kAc = col (0xffbf9df0), kAcHi = col (0xffe4d4fb), kRed = col (0xffe0786b);

    inline juce::Font mono (float h, bool bold = true)
    {
        return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), h, bold ? juce::Font::bold : juce::Font::plain));
    }

    inline void panel (juce::Graphics& g, juce::Rectangle<float> r, bool well = false)
    {
        if (well)
        {
            g.setColour (kWell); g.fillRoundedRectangle (r, 10.0f);
            g.setColour (juce::Colours::black.withAlpha (0.45f)); g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, 1.2f);
            return;
        }
        for (int i = 3; i >= 1; --i) { g.setColour (juce::Colours::black.withAlpha (0.12f)); g.fillRoundedRectangle (r.expanded ((float) i * 1.4f).translated (0.0f, 2.0f + (float) i), 10.0f + (float) i * 1.4f); }
        g.setGradientFill (juce::ColourGradient (kPanelHi, r.getX(), r.getY(), kPanel, r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 10.0f);
        g.setColour (juce::Colours::white.withAlpha (0.07f)); g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, 1.0f);
    }
    inline void caption (juce::Graphics& g, const juce::String& t, juce::Rectangle<float> r, juce::Colour c = kInkDim, juce::Justification j = juce::Justification::centredLeft)
    {
        g.setColour (c); g.setFont (mono (9.5f)); g.drawText (t, r, j, false);
    }

    //==========================================================================
    class Key : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        juce::String text;
        std::function<bool()> isOn;
        std::function<void()> onClick;
        bool red = false;
        float font = 11.0f;

        explicit Key (juce::String t = {}) : text (std::move (t)) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat().reduced (1.0f);
            const bool on = isOn && isOn();
            const juce::Colour lit = red ? kRed : kAc;
            g.setColour (kPanelLo.darker (0.5f)); g.fillRoundedRectangle (b, 6.5f);
            const auto face = b.withTrimmedBottom (down ? 1.0f : 4.0f).withTrimmedTop (down ? 3.0f : 0.0f);
            if (on) { g.setColour (lit.withAlpha (0.28f)); g.fillRoundedRectangle (b.expanded (1.0f), 7.5f); }
            const juce::Colour top = on ? lit.brighter (0.35f) : (over ? kPanelHi.brighter (0.15f) : kPanelHi), bot = on ? lit : kPanel;
            g.setGradientFill (juce::ColourGradient (top, face.getX(), face.getY(), bot, face.getX(), face.getBottom(), false));
            g.fillRoundedRectangle (face, 6.0f);
            if (! on) { g.setColour (juce::Colours::white.withAlpha (0.07f)); g.drawRoundedRectangle (face, 6.0f, 1.0f); }
            g.setColour (on ? col (0xff2a1d40) : kInk);
            g.setFont (mono (font));
            g.drawText (text, face.reduced (2.0f, 0.0f), juce::Justification::centred, true);
        }
        void mouseDown (const juce::MouseEvent&) override { down = true; repaint(); }
        void mouseUp (const juce::MouseEvent& e) override
        {
            const bool hit = down && contains (e.getPosition());
            down = false; repaint();
            if (hit && onClick) onClick();
        }
        void mouseEnter (const juce::MouseEvent&) override { over = true; repaint(); }
        void mouseExit (const juce::MouseEvent&) override { over = false; repaint(); }
        void refresh() { const bool o = isOn && isOn(); if (o != last) { last = o; repaint(); } }
    private:
        bool down = false, over = false, last = false;
    };

    //==========================================================================
    class Dial : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        Dial (sk::SkProcessorBase& p, int idx, juce::String lbl, bool bigKnob = false) : proc (p), index (idx), label (std::move (lbl)), big (bigKnob)
        {
            prm = proc.state->getParameter (proc.info (idx).id);
            setTooltip (proc.paramHelp (idx));
            setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
        }
        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            const float valueH = 14.0f, labelH = 11.0f;
            const float s = juce::jmin (b.getWidth(), b.getHeight() - valueH - labelH - 2.0f);
            const float cx = b.getCentreX(), cy = b.getY() + s * 0.5f, R = s * 0.5f;
            const float n = norm();
            auto dir = [] (float t) { const float a = juce::degreesToRadians (-135.0f + 270.0f * t); return juce::Point<float> (std::sin (a), -std::cos (a)); };
            const float ringR = R * 0.86f, capR = R * 0.68f;
            juce::Path track, arc;
            track.addCentredArc (cx, cy, ringR, ringR, 0.0f, juce::degreesToRadians (-135.0f), juce::degreesToRadians (135.0f), true);
            g.setColour (juce::Colours::white.withAlpha (0.10f)); g.strokePath (track, juce::PathStrokeType (2.4f));
            if (n > 0.002f)
            {
                arc.addCentredArc (cx, cy, ringR, ringR, 0.0f, juce::degreesToRadians (-135.0f), juce::degreesToRadians (-135.0f + 270.0f * n), true);
                g.setColour (kAc); g.strokePath (arc, juce::PathStrokeType (2.8f));
            }
            g.setColour (juce::Colours::black.withAlpha (0.45f)); g.fillEllipse (cx - capR, cy - capR + 2.5f, capR * 2.0f, capR * 2.0f);
            g.setGradientFill (juce::ColourGradient (col (0xff33363c), cx - capR * 0.5f, cy - capR, col (0xff0c0d0f), cx + capR * 0.5f, cy + capR, false));
            g.fillEllipse (cx - capR, cy - capR, capR * 2.0f, capR * 2.0f);
            const auto d = dir (n);
            g.setColour (kAcHi);
            g.drawLine (cx + d.x * capR * 0.18f, cy + d.y * capR * 0.18f, cx + d.x * capR * 0.86f, cy + d.y * capR * 0.86f, 2.6f);
            vcon::caption (g, label.toUpperCase(), { 0.0f, cy + R + 1.0f, b.getWidth(), labelH }, kInk, juce::Justification::centred);
            const float vw = juce::jmin (b.getWidth(), 66.0f);
            const juce::Rectangle<float> vr (b.getCentreX() - vw * 0.5f, b.getBottom() - valueH, vw, valueH);
            g.setColour (kScreen); g.fillRoundedRectangle (vr, 3.0f);
            g.setColour (kText); g.setFont (mono (9.5f));
            g.drawText (skc::formatValue (proc.info (index), proc.getParam (index)), vr, juce::Justification::centred, true);
            juce::ignoreUnused (big);
        }
        void mouseDown (const juce::MouseEvent&) override { if (prm == nullptr) return; dragging = true; startNorm = norm(); prm->beginChangeGesture(); }
        void mouseDrag (const juce::MouseEvent& e) override { if (dragging) setNorm (startNorm - (float) e.getDistanceFromDragStartY() / (e.mods.isShiftDown() ? 700.0f : 170.0f)); }
        void mouseUp (const juce::MouseEvent&) override { if (dragging && prm != nullptr) prm->endChangeGesture(); dragging = false; }
        void mouseDoubleClick (const juce::MouseEvent&) override
        {
            if (prm == nullptr) return;
            prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 (proc.info (index).def)); prm->endChangeGesture();
        }
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
        {
            if (prm == nullptr) return;
            prm->beginChangeGesture(); setNorm (norm() + (w.deltaY > 0 ? 0.03f : -0.03f)); prm->endChangeGesture();
        }
        void refresh() { const float v = proc.getParam (index); if (v != lastValue) { lastValue = v; repaint(); } }
    private:
        float norm() const { return prm != nullptr ? prm->convertTo0to1 (proc.getParam (index)) : 0.0f; }
        void setNorm (float n) { if (prm != nullptr) prm->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, n)); }
        sk::SkProcessorBase& proc;
        int index;
        juce::String label;
        bool big;
        juce::RangedAudioParameter* prm = nullptr;
        float lastValue = -1.0e9f, startNorm = 0.0f;
        bool dragging = false;
    };

    //==========================================================================
    // a choice (one key each, the chosen one lit) or an on / off setting (one key)
    class Segment : public juce::Component
    {
    public:
        Segment (sk::SkProcessorBase& p, int idx, const std::vector<juce::String>& names, float fontSize = 10.5f) : proc (p), index (idx)
        {
            const bool toggle = p.info (idx).kind == 1;
            for (size_t i = 0; i < names.size(); ++i)
            {
                auto k = std::make_unique<Key> (names[i]);
                k->font = fontSize;
                const int v = (int) i;
                k->isOn = [this, toggle, v] { return toggle ? proc.getParam (index) > 0.5f : juce::roundToInt (proc.getParam (index)) == v; };
                k->onClick = [this, toggle, v] { proc.setParamFromUi (index, toggle ? (proc.getParam (index) > 0.5f ? 0.0f : 1.0f) : (float) v); };
                k->setTooltip (p.paramHelp (idx));
                addAndMakeVisible (*k);
                keys.push_back (std::move (k));
            }
        }
        void resized() override
        {
            const int n = (int) keys.size();
            for (int i = 0; i < n; ++i) keys[(size_t) i]->setBounds (i * getWidth() / n, 0, getWidth() / n, getHeight());
        }
        void refresh() { for (auto& k : keys) k->refresh(); }
    private:
        sk::SkProcessorBase& proc;
        int index;
        std::vector<std::unique_ptr<Key>> keys;
    };

    //==========================================================================
    class Screen : public juce::Component
    {
    public:
        std::function<void (juce::Graphics&, juce::Rectangle<float>)> draw;
        Screen() { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            const float rad = juce::jmin (10.0f, b.getHeight() * 0.35f);
            g.setColour (col (0xff0a0d0c)); g.fillRoundedRectangle (b, rad);
            const auto in = b.reduced (1.5f);
            g.setColour (kScreen); g.fillRoundedRectangle (in, rad - 1.5f);
            juce::Graphics::ScopedSaveState ss (g);
            juce::Path clip; clip.addRoundedRectangle (in, rad - 1.5f);
            g.reduceClipRegion (clip);
            if (draw) draw (g, in);
            g.setColour (juce::Colours::black.withAlpha (0.09f));
            for (float y = in.getY() + 1.0f; y < in.getBottom(); y += 3.0f) g.fillRect (in.getX(), y, in.getWidth(), 1.0f);
            g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, in.getCentreX(), in.getCentreY(), juce::Colours::black.withAlpha (0.45f), in.getX(), in.getY(), true));
            g.fillRect (in);
        }
    };
}
