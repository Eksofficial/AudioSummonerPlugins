#pragma once
// The game band: the top row of every console's GAME page (opt-in, the window calls it). Three parts:
//   THE GAME DIAL      the one control a game drives in this plugin (Health, Intensity, Menace...), always top left
//   THE GAME SENDS     that control's value, big, where it comes from (host automation, Puppeteer, the preview, by hand), its last 8 s,
//                      and a way to try it without a game: the slider moves the dial, SWEEP moves it up and down by itself (off puts it
//                      back), the time slider sets one round (seconds, or bars of the host's tempo with SYNC)
//   DISTANCE           the one game Distance (SkDistance.h) and its track link (SkTrackLink.h)
// The windows draw the dials and keys in their own look; this file holds the watching, the preview and the drawing of the readout.
#include <juce_gui_basics/juce_gui_basics.h>
#include "SkProcessor.h"
#include <functional>

namespace sk::band
{
    struct Look { juce::Colour text, dim, lit, grid; std::function<juce::Font (float, bool)> font; };

    enum Source { setByHand = 0, fromHost, fromPuppeteer, fromPreview, movingByHand };
    inline const char* sourceText (int s)
    {
        static const char* t[5] = { "AS SET . NOT MOVING", "FROM HOST AUTOMATION", "FROM PUPPETEER", "FROM THE SWEEP", "BY HAND" };
        return t[juce::jlimit (0, 4, s)];
    }

    // watches one parameter (30 times a second) and runs the sweep
    class Watch : private juce::Timer
    {
    public:
        static constexpr int kHist = 240;                         // 8 s at 30 a second
        static constexpr int kBars = 6;                           // the SYNC lengths of one round
        static int barsOf (int i) { static const int b[kBars] = { 1, 2, 4, 8, 16, 32 }; return b[juce::jlimit (0, kBars - 1, i)]; }
        Watch (sk::SkProcessorBase& p, int param) : proc (p), index (param) { for (auto& h : hist) h = norm(); last = proc.getParam (index); startTimerHz (30); }
        ~Watch() override { stopTimer(); if (sweeping) proc.setParamFromUi (index, restore); }
        std::function<void()> onTick;

        int param() const { return index; }
        float plain() const                                        // what the engine hears (Puppeteer included)
        {
            const auto& in = proc.info (index); auto* prm = proc.state->getParameter (in.id);
            if (prm == nullptr) return proc.getParam (index);
            return prm->convertFrom0to1 (effNorm());
        }
        float effNorm() const { return juce::jlimit (0.0f, 1.0f, norm() + (proc.linkOn() ? proc.linkOffset (index) : 0.0f)); }
        int source() const { return src; }
        float history (int ago) const { return hist[(size_t) ((head - 1 - ago + 2 * kHist) % kHist)]; }   // 0 = now

        // the slider moves the dial itself (ends a sweep where it is)
        void setNorm (float n) { sweeping = false; pv = juce::jlimit (0.0f, 1.0f, n); write(); }
        bool isSweeping() const { return sweeping; }
        // SWEEP: the dial moves up and down by itself; off puts it back where it was
        void toggleSweep()
        {
            if (sweeping) { sweeping = false; proc.setParamFromUi (index, restore); return; }
            restore = proc.getParam (index); pv = norm(); sweeping = true; phase = std::acos (juce::jlimit (-1.0, 1.0, 1.0 - 2.0 * pv));
        }
        // the length of one round: seconds (1 to 30) or, with SYNC, bars of the host's tempo (locked to the song while it plays)
        bool isSynced() const { return synced; }
        void setSynced (bool on) { synced = on; }
        float timeNorm() const { return synced ? (float) barIdx / (float) (kBars - 1) : (float) ((secs - 1.0) / 29.0); }
        void setTimeNorm (float n)
        {
            n = juce::jlimit (0.0f, 1.0f, n);
            if (synced) barIdx = juce::roundToInt (n * (float) (kBars - 1)); else secs = 1.0 + std::round (n * 29.0);
        }
        juce::String timeText() const { return synced ? juce::String (barsOf (barIdx)) + (barIdx == 0 ? " BAR" : " BARS") : juce::String ((int) secs) + " S"; }

    private:
        float norm() const
        {
            const auto& in = proc.info (index); auto* prm = proc.state->getParameter (in.id);
            return prm != nullptr ? prm->convertTo0to1 (proc.getParam (index)) : 0.0f;
        }
        void write()
        {
            const auto& in = proc.info (index); auto* prm = proc.state->getParameter (in.id);
            if (prm != nullptr) proc.setParamFromUi (index, prm->convertFrom0to1 (pv));
        }
        void timerCallback() override
        {
            if (sweeping)
            {
                const double bpm = juce::jlimit (20.0, 400.0, proc.hostBpm.load (std::memory_order_relaxed));
                if (synced && proc.hostPlaying.load (std::memory_order_relaxed))          // locked to the song (4 beats a bar)
                    phase = juce::MathConstants<double>::twoPi * proc.hostPpq.load (std::memory_order_relaxed) / (4.0 * (double) barsOf (barIdx));
                else
                {
                    const double round = synced ? 4.0 * (double) barsOf (barIdx) * 60.0 / bpm : secs;
                    phase += juce::MathConstants<double>::twoPi / (round * 30.0);
                }
                pv = (float) (0.5 - 0.5 * std::cos (phase)); write();
            }
            const float v = proc.getParam (index), n = effNorm();
            hist[(size_t) head] = n; head = (head + 1) % kHist;
            const bool moved = std::abs (v - last) > 1.0e-5f; last = v;
            const double now = juce::Time::getMillisecondCounterHiRes();
            if (moved && ! sweeping) { if (juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown()) handMs = now; else hostMs = now; }
            if (sweeping) src = fromPreview;
            else if (proc.linkOn() && std::abs (proc.linkOffset (index)) > 0.001f) src = fromPuppeteer;
            else if (now - hostMs < 2000.0) src = fromHost;
            else if (now - handMs < 1500.0) src = movingByHand;
            else src = setByHand;
            if (onTick) onTick();
        }
        sk::SkProcessorBase& proc; int index;
        std::array<float, kHist> hist {}; int head = 0;
        float last = 0.0f, restore = 0.0f, pv = 0.0f; double hostMs = -1.0e9, handMs = -1.0e9, phase = 0.0, secs = 8.0;
        bool sweeping = false, synced = false; int barIdx = 2, src = setByHand;
    };

    // the readout, drawn into a screen; the bottom 30 px are left for the SYNC / SWEEP row (keys and the slider sit there)
    inline void draw (juce::Graphics& g, juce::Rectangle<float> r, const Watch& w, sk::SkProcessorBase& proc, const juce::String& name, const Look& lk)
    {
        auto f = lk.font;
        g.setColour (lk.text); g.setFont (f (11.0f, true));
        g.drawText ((sk::slate::brand ? juce::String ("THE GAME SENDS . ") : juce::String (">> THE GAME SENDS . ")) + name.toUpperCase(), r.reduced (12.0f, 6.0f).withHeight (16.0f), juce::Justification::centredLeft);
        g.setColour (lk.dim); g.setFont (f (8.5f, true));
        g.drawText ("LAST 8 S", r.reduced (12.0f, 8.0f).withHeight (14.0f), juce::Justification::centredRight);
        // the number
        const auto& in = proc.info (w.param());
        const float v = w.plain();
        juce::String num = juce::String (v, in.decimals), unit = juce::String (in.unit);
        if (in.kind == 2 && in.choices != nullptr) { num = in.choices[juce::jlimit (0, in.numChoices - 1, juce::roundToInt (v))]; unit = {}; }
        auto left = juce::Rectangle<float> (r.getX() + 12.0f, r.getY() + 26.0f, 124.0f, 50.0f);
        g.setColour (lk.lit); g.setFont (f (in.kind == 2 ? 18.0f : 38.0f, true));
        const float tw = juce::jmin (left.getWidth() - 20.0f, g.getCurrentFont().getStringWidthFloat (num));
        g.drawText (num, left.withWidth (tw + 2.0f), juce::Justification::centredLeft, false);
        g.setFont (f (14.0f, true)); g.drawText (unit, left.withTrimmedLeft (tw + 4.0f).withTrimmedTop (16.0f), juce::Justification::centredLeft, false);
        g.setColour (lk.dim); g.setFont (f (8.0f, true));
        const juce::String st = sourceText (w.source());
        g.drawFittedText (st.replace (" . ", "\n").replace ("FROM ", "FROM\n"), juce::Rectangle<int> ((int) r.getX() + 12, (int) r.getY() + 76, 124, 24), juce::Justification::topLeft, 2);
        // the last 8 s
        auto gr = juce::Rectangle<float> (r.getX() + 140.0f, r.getY() + 26.0f, r.getWidth() - 152.0f, r.getHeight() - 60.0f);
        g.setColour (lk.grid);
        for (int k = 0; k <= 4; ++k) g.drawHorizontalLine ((int) (gr.getY() + gr.getHeight() * (float) k / 4.0f), gr.getX(), gr.getRight());
        juce::Path p;
        for (int i = 0; i < Watch::kHist; ++i)
        {
            const float x = gr.getRight() - gr.getWidth() * (float) i / (float) (Watch::kHist - 1), y = gr.getBottom() - gr.getHeight() * w.history (i);
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        g.setColour (lk.lit); g.strokePath (p, juce::PathStrokeType (1.6f));
        g.fillEllipse (gr.getRight() - 4.0f, gr.getBottom() - gr.getHeight() * w.history (0) - 4.0f, 8.0f, 8.0f);
    }

    // the value slider: a drag moves the game dial (as if the game sent it)
    class Slider : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        Slider (Watch& wt, Look l) : w (wt), lk (std::move (l)) { setMouseCursor (juce::MouseCursor::PointingHandCursor); setTooltip ("Drag: move the game dial as if the game sent it (ends a sweep)."); }
        void paint (juce::Graphics& g) override
        {
            auto b = getLocalBounds().toFloat().reduced (7.0f, 0.0f);
            const float h = 6.0f, y = b.getCentreY() - h * 0.5f, n = w.effNorm();
            g.setColour (lk.grid); g.fillRoundedRectangle (b.getX(), y, b.getWidth(), h, h * 0.5f);
            g.setColour (lk.lit.withAlpha (w.isSweeping() ? 1.0f : 0.7f)); g.fillRoundedRectangle (b.getX(), y, b.getWidth() * n, h, h * 0.5f);
            const float x = b.getX() + b.getWidth() * n;
            g.setColour (lk.text); g.fillEllipse (x - 7.0f, b.getCentreY() - 7.0f, 14.0f, 14.0f);
        }
        void mouseDown (const juce::MouseEvent& e) override { mouseDrag (e); }
        void mouseDrag (const juce::MouseEvent& e) override { w.setNorm (((float) e.position.x - 7.0f) / (float) juce::jmax (1, getWidth() - 14)); repaint(); }
    private:
        Watch& w; Look lk;
    };

    // the sweep time: a small slider with its value written on it (seconds, or bars with SYNC)
    class TimeSlider : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        TimeSlider (Watch& wt, Look l) : w (wt), lk (std::move (l))
        {
            setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
            setTooltip ("How long one round of SWEEP takes: 1 to 30 s, or with SYNC 1 to 32 bars of the host's tempo (locked to the song while it plays). Drag; double-click for 8 s / 4 bars.");
        }
        void paint (juce::Graphics& g) override
        {
            auto b = getLocalBounds().toFloat().reduced (0.5f);
            g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (b, 4.0f);
            g.setColour (lk.lit.withAlpha (0.55f)); g.fillRoundedRectangle (b.withWidth (juce::jmax (6.0f, b.getWidth() * w.timeNorm())), 4.0f);
            g.setColour (lk.grid.withAlpha (0.9f)); g.drawRoundedRectangle (b, 4.0f, 1.0f);
            g.setColour (lk.text); g.setFont (lk.font (9.5f, true));
            g.drawText (w.timeText(), b, juce::Justification::centred, false);
        }
        void mouseDown (const juce::MouseEvent& e) override { start = w.timeNorm(); juce::ignoreUnused (e); }
        void mouseDrag (const juce::MouseEvent& e) override { w.setTimeNorm (start + (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) / 160.0f); repaint(); }
        void mouseDoubleClick (const juce::MouseEvent&) override { w.setTimeNorm (w.isSynced() ? 0.4f : 7.0f / 29.0f); repaint(); }
    private:
        Watch& w; Look lk; float start = 0.0f;
    };

    inline juce::String linkText (sk::SkProcessorBase& proc)
    {
        auto* f = proc.distanceLink();
        if (f == nullptr) return {};
        if (! f->isOn()) return "THIS PLUGIN ONLY";
        const auto t = f->trackName();
        return t.isEmpty() ? "NO TRACK NAME" : "TRACK: " + t.toUpperCase();
    }
    inline juce::String distanceTip()
    {
        return "Distance, the same on every console: 0 untouched, 20 is 2 m, 40 is 4 m, 60 is 8 m, 80 is 16 m, 100 is 32 m (quieter and duller). "
               "TRACK LINK: every console on this track shares it (move one, the others follow). The host must give the plugin its track name.";
    }
}
