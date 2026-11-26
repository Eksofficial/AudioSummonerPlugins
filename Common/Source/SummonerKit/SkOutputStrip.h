#pragma once

// Opt-in, JUCE: the output strip of a window: an optional Ceiling slider row, a peak meter of what the plugin sends out (a 60 dB bar, falling
// 20 dB a second, the number beside it) and a light for a limiter that is taking level off. The level comes from the processor's own output
// envelope (SkProcessorBase::getOutputEnv, kept by every kit plugin), so an engine needs no change. Put it on a plate or a card:
//
//     plate (std::make_unique<sk::ui::OutputStrip> (proc, pCeiling, [this] { return engineView().limGr; }), { x, y, 490, 22 });
//
// ceilingParam: the index of the Ceiling parameter (-1: no slider, the meter alone). limiterGainDb: optional, called on the message thread, the
// limiter's gain reduction in dB (>= 0) for the light. Text is 11 px by the design size, like the footer.
//
// Opt-in looks (all off by default; existing strips are unchanged), for a plugin that already has a Ceiling and a limiter and so needs no meter:
//   setMeterShown (false)  the meter and its number are left out: the Ceiling row and the limiter light with its reduction in dB
//   setStacked (true)      for a card: the Ceiling row on top at the full width, the light line under it (put it with custom (page, strip, 46))
//   setLightInline (true)  with setStacked: the light is a dot left of the Ceiling label (no line of its own, no text): a 35 px block instead of 54
//   setGlass (true)        a frosted panel behind the strip (a gradient, a hairline highlight and an inner shadow; drawn, no blur, no CPU to speak of)

#include "SkUI.h"
#include <functional>

namespace sk::ui
{
    // a frosted-glass panel (opt-in look): a gradient, a hairline highlight and an inner shadow; drawn, no blur
    inline void drawGlass (juce::Graphics& g, juce::Rectangle<float> r, float radius = 8.0f)
    {
        r = r.reduced (0.5f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.16f), r.getX(), r.getY(), juce::Colours::white.withAlpha (0.05f), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, radius);
        g.setColour (juce::Colours::white.withAlpha (0.26f)); g.drawRoundedRectangle (r, radius, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.34f)); g.drawLine (r.getX() + radius, r.getY() + 1.0f, r.getRight() - radius, r.getY() + 1.0f, 1.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, r.getX(), r.getBottom() - 10.0f, juce::Colours::black.withAlpha (0.28f), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r.withTop (r.getBottom() - 10.0f), radius);
    }

    class OutputStrip : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
    {
    public:
        static constexpr int kHeight = 22, kMeterWidth = 192;

        OutputStrip (SkProcessorBase& p, int ceilingParam = -1, std::function<float()> limiterGainDb = {}, int ceilingRowWidth = 294)
            : proc (p), limiterFn (std::move (limiterGainDb)), ceilW (ceilingParam >= 0 ? ceilingRowWidth : 0)
        {
            setTooltip ("Output level (peak, falling 20 dB a second). The light comes on while the limiter is taking level off.");
            if (ceilingParam >= 0) { ceiling = std::make_unique<Row> (p, ceilingParam, juce::String()); addAndMakeVisible (*ceiling); }
            lastFrame = proc.getEnvFrameCount();
        }

        // reads the frames written since the last call; the timer calls it at 30 Hz while the strip is showing
        void update()
        {
            const int now = proc.getEnvFrameCount();
            float m = 0.0f;
            for (int f = juce::jmax (lastFrame + 1, now - 64); f <= now; ++f) m = juce::jmax (m, proc.getOutputEnv (f));
            lastFrame = now;
            peak = juce::jmax (m, peak * 0.9261f);   // 20 dB a second at 30 Hz
            gr = limiterFn ? limiterFn() : 0.0f;
        }
        float peakLinear() const { return peak; }
        float limiterGr() const { return gr; }

        void setMeterShown (bool on) { showMeter = on; repaint(); }
        void setStacked (bool on) { stacked = on; if (ceiling != nullptr) ceiling->setStacked (on); resized(); repaint(); }
        void setLightInline (bool on) { inlineLight = on; resized(); repaint(); }
        void setGlass (bool on) { glass = on; resized(); repaint(); }

        int preferredWidth() const { return ceilW + (ceilW > 0 ? 8 : 0) + kMeterWidth; }

        void resized() override
        {
            if (ceiling != nullptr)
            {
                if (stacked) { const int l = (glass ? 7 : 0) + (inlineLight ? 14 : 0); ceiling->setBounds (l, glass ? 4 : 0, getWidth() - l - (glass ? 7 : 0), 27); }
                else ceiling->setBounds (0, 0, ceilW, getHeight());
            }
        }

        void paint (juce::Graphics& g) override
        {
            if (glass) drawGlass (g, getLocalBounds().toFloat());
            if (! showMeter)
            {
                if (limiterFn)
                {
                    const bool on = gr > 0.1f;
                    const float y = inlineLight ? 4.0f + 7.5f + (glass ? 0.0f : -3.0f) : (stacked ? 36.0f : (float) (getHeight() - 8) * 0.5f), x = stacked ? (inlineLight ? 8.0f : 12.0f) : (float) (ceilW + 14);
                    const juce::Rectangle<float> led (x, y, 8.0f, 8.0f);
                    if (on) { g.setColour (skc::rust.withAlpha (0.35f)); g.fillEllipse (led.expanded (4.0f)); g.setColour (skc::rust.withAlpha (0.25f)); g.fillEllipse (led.expanded (7.0f)); }
                    g.setColour (on ? skc::rust : skc::border); g.fillEllipse (led);
                    if (inlineLight) return;
                    g.setFont (skc::sans (11.0f)); g.setColour (on ? skc::text : skc::dim);
                    g.drawText (on ? "LIMITER  -" + juce::String (gr, 1) + " dB" : juce::String ("LIMITER"), (int) x + 14, (int) y - 4, getWidth() - (int) x - 18, 16, juce::Justification::centredLeft, false);
                }
                return;
            }
            const int x0 = ceilW > 0 ? ceilW + 8 : 0;
            auto fill = [] (float db) { return juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f); };
            const float db = peak > 1.0e-4f ? juce::Decibels::gainToDecibels (peak) : -100.0f, bw = 112.0f;
            const float y = (float) (getHeight() - 8) * 0.5f;
            g.setColour (skc::bg);
            g.fillRoundedRectangle ((float) x0, y, bw, 8.0f, 2.0f);
            g.setColour (db >= -1.0f ? skc::rust : (db >= -6.0f ? skc::alert : skc::brass));
            g.fillRoundedRectangle ((float) x0, y, bw * fill (db), 8.0f, 2.0f);
            g.setColour (skc::border);
            g.drawRoundedRectangle ((float) x0 + 0.5f, y + 0.5f, bw - 1.0f, 7.0f, 2.0f, 1.0f);
            g.setColour (skc::dim.withAlpha (0.8f));   // a tick at -6 dB
            g.fillRect ((float) x0 + bw * fill (-6.0f) - 0.5f, y - 2.0f, 1.0f, 12.0f);
            g.setFont (skc::sans (11.0f));
            g.setColour (peak > 1.0e-3f ? skc::text : skc::dim);
            g.drawText (peak > 1.0e-3f ? juce::String (db, 1) + " dB" : juce::String ("-inf"), x0 + 118, 0, 56, getHeight(), juce::Justification::centredLeft, false);
            if (limiterFn)
            {
                const bool on = gr > 0.1f;
                const juce::Rectangle<float> led ((float) x0 + 176.0f, (float) (getHeight() - 8) * 0.5f, 8.0f, 8.0f);
                if (on) { g.setColour (skc::rust.withAlpha (0.3f)); g.fillEllipse (led.expanded (3.0f)); }
                g.setColour (on ? skc::rust : skc::border);
                g.fillEllipse (led);
            }
        }

        void visibilityChanged() override { if (isShowing()) startTimerHz (30); else stopTimer(); }

    private:
        void timerCallback() override { update(); repaint(); }
        SkProcessorBase& proc;
        std::function<float()> limiterFn;
        std::unique_ptr<Row> ceiling;
        int ceilW = 0, lastFrame = 0;
        bool showMeter = true, stacked = false, glass = false, inlineLight = false;
        float peak = 0.0f, gr = 0.0f;
    };
}
