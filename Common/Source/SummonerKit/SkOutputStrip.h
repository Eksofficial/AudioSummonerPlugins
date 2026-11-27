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
//   setGlass (true)        a frosted-glass panel: it blurs what the parent draws behind it and lays a reflection over it (a small blurred picture, refreshed 8 times a second))

#include "SkUI.h"
#include <functional>
#include <memory>

namespace sk::ui
{
    // Frosted glass (opt-in look): the panel blurs whatever its parent draws behind it and lays a reflection over it. A GlassBackdrop keeps a blurred
    // picture of the parent's own painting (paint () without its child components) under the owner, refreshed about 8 times a second while it shows.
    class GlassBackdrop : private juce::Timer
    {
    public:
        explicit GlassBackdrop (juce::Component& ownerIn) : owner (ownerIn) { startTimerHz (8); }   // (it only works while the owner is showing)
        ~GlassBackdrop() override { stopTimer(); }
        void start() { startTimerHz (8); refresh(); }
        void stop() { stopTimer(); }
        const juce::Image& get() { if (! blurred.isValid()) refresh (false); return blurred; }   // (the first picture is made when first needed)

        void refresh (bool repaintOwner = true)
        {
            auto* parent = owner.getParentComponent();
            if (parent == nullptr || owner.getWidth() < 8 || owner.getHeight() < 8) return;
            const float scale = 0.5f;
            const auto b = owner.getBounds();
            juce::Image src (juce::Image::ARGB, juce::jmax (2, (int) (b.getWidth() * scale)), juce::jmax (2, (int) (b.getHeight() * scale)), true);
            {
                juce::Graphics g (src);
                g.addTransform (juce::AffineTransform::scale (scale).translated (-(float) b.getX() * scale, -(float) b.getY() * scale));
                g.setColour (skc::bg); g.fillRect (parent->getLocalBounds());
                g.reduceClipRegion (b);
                parent->paint (g);
            }
            blurred = juce::Image (juce::Image::ARGB, src.getWidth(), src.getHeight(), true);
            juce::ImageConvolutionKernel k (9);
            k.createGaussianBlur (3.5f);
            k.applyToImage (blurred, src, src.getBounds());
            if (repaintOwner) owner.repaint();
        }

    private:
        void timerCallback() override { if (owner.isShowing() && owner.getParentComponent() != nullptr) refresh(); }
        juce::Component& owner;
        juce::Image blurred;
    };

    // draws the glass: the blurred backdrop (if there is one) brightened a little, a frost, a diagonal reflection across the upper half, a bright rim, a
    // hairline highlight along the top and an inner shadow along the foot
    inline void drawGlass (juce::Graphics& g, juce::Rectangle<float> r, float radius = 8.0f, const juce::Image* backdrop = nullptr)
    {
        r = r.reduced (0.5f);
        juce::Path p; p.addRoundedRectangle (r, radius);
        {
            juce::Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (p);
            if (backdrop != nullptr && backdrop->isValid())
            {
                g.setOpacity (1.0f);
                g.drawImage (*backdrop, r, juce::RectanglePlacement::stretchToFit);
                g.setColour (skc::bg.withAlpha (0.68f)); g.fillRect (r);                     // smoked: the blurred picture stays readable behind light text
            }
            g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.14f), r.getX(), r.getY(), juce::Colours::white.withAlpha (0.04f), r.getX(), r.getBottom(), false));
            g.fillRect (r);                                                                // the frost
            // the reflection: a bright diagonal sheen over the upper half, fading to nothing
            juce::Path sheen;
            sheen.startNewSubPath (r.getX(), r.getY());
            sheen.lineTo (r.getX() + r.getWidth() * 0.62f, r.getY());
            sheen.lineTo (r.getX() + r.getWidth() * 0.34f, r.getY() + r.getHeight() * 0.52f);
            sheen.lineTo (r.getX(), r.getY() + r.getHeight() * 0.52f);
            sheen.closeSubPath();
            g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.34f), r.getX(), r.getY(), juce::Colours::white.withAlpha (0.0f), r.getX() + r.getWidth() * 0.5f, r.getY() + r.getHeight() * 0.5f, false));
            g.fillPath (sheen);
            // a second, thin streak
            g.setColour (juce::Colours::white.withAlpha (0.10f));
            juce::Path streak; streak.addQuadrilateral (r.getX() + r.getWidth() * 0.70f, r.getY(), r.getX() + r.getWidth() * 0.76f, r.getY(), r.getX() + r.getWidth() * 0.62f, r.getBottom(), r.getX() + r.getWidth() * 0.56f, r.getBottom());
            g.fillPath (streak);
            g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, r.getX(), r.getBottom() - 10.0f, juce::Colours::black.withAlpha (0.30f), r.getX(), r.getBottom(), false));
            g.fillRect (r.withTop (r.getBottom() - 10.0f));
        }
        g.setColour (juce::Colours::white.withAlpha (0.45f)); g.drawRoundedRectangle (r, radius, 1.2f);
        g.setColour (juce::Colours::white.withAlpha (0.65f)); g.drawLine (r.getX() + radius, r.getY() + 1.2f, r.getRight() - radius, r.getY() + 1.2f, 1.0f);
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
        void setGlass (bool on) { glass = on; if (on && backdrop == nullptr) backdrop = std::make_unique<GlassBackdrop> (*this); resized(); repaint(); }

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
            if (glass) drawGlass (g, getLocalBounds().toFloat(), 8.0f, backdrop != nullptr ? &backdrop->get() : nullptr);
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

        void visibilityChanged() override { if (isShowing()) { startTimerHz (30); if (backdrop != nullptr) backdrop->start(); } else { stopTimer(); if (backdrop != nullptr) backdrop->stop(); } }

    private:
        void timerCallback() override { update(); repaint(); }
        SkProcessorBase& proc;
        std::function<float()> limiterFn;
        std::unique_ptr<Row> ceiling;
        int ceilW = 0, lastFrame = 0;
        bool showMeter = true, stacked = false, glass = false, inlineLight = false;
        std::unique_ptr<GlassBackdrop> backdrop;
        float peak = 0.0f, gr = 0.0f;
    };
}
