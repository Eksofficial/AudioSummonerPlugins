#pragma once

// The console: the retro control-room window of Temper and Prism, as a kit base class for the plugins that follow them (Vane, Chantry, Reckoner).
// Cream plastic and dark CRT screens with a DARK key that turns it into the family's slate (SkSlate.h: nails, runes, the haunting).
// A plugin derives from `Console`, adds panels and captions, makes keys, dials and screens, and overrides tick() and levels().
// Temper and Prism keep their own copies of these widgets for now.

#include "SkUI.h"
#include "SkHelp.h"
#include "SkSlate.h"
#include <functional>
#include <memory>
#include <vector>

namespace sk::con
{
    inline juce::Colour col (juce::uint32 v) { return juce::Colour (v); }

    // the skin: light (cream plastic) or dark (the slate); one window at a time uses it
    inline juce::Colour kBack = col (0xff25221f), kCream = col (0xffd8d2c4), kCreamHi = col (0xfff0ebe0), kCreamLo = col (0xffa8a192),
                        kWell = col (0xff9b988e), kInk = col (0xff4b473d), kInkDim = col (0xff6f6a5d), kRing = col (0xff141618), kTick = col (0xff62748a),
                        kScreen = col (0xff141a1f), kText = col (0xffe6eef5), kTextDim = col (0xff7f93a3);
    inline juce::Colour kLit = col (0xffb9d8ff), kArc = col (0xff5aa9ee);             // the plugin sets these in its own colour (a lit key; a dial's arc in LIGHT)
    inline const juce::Colour kRed = col (0xffff7a6a);
    inline bool dark = false;
    inline juce::Colour screenLight = kScreen, textLight = kText, textDimLight = kTextDim;
    inline void setColours (juce::Colour lit, juce::Colour arc, juce::Colour screen, juce::Colour text, juce::Colour textDim)
    {
        kLit = lit; kArc = arc; screenLight = screen; textLight = text; textDimLight = textDim;
    }
    inline void applySkin (bool d)
    {
        dark = d;
        if (d)
        {
            kBack = sk::slate::bg; kCream = col (0xff34363a); kCreamHi = col (0xff4a4d53); kCreamLo = col (0xff202226); kWell = col (0xff2a2c30);
            kInk = sk::slate::ink; kInkDim = sk::slate::dim; kRing = col (0xff08090a); kTick = sk::slate::line;
            kScreen = sk::slate::screen; kText = sk::slate::ink; kTextDim = sk::slate::dim;
        }
        else
        {
            kBack = col (0xff25221f); kCream = col (0xffd8d2c4); kCreamHi = col (0xfff0ebe0); kCreamLo = col (0xffa8a192); kWell = col (0xff9b988e);
            kInk = col (0xff4b473d); kInkDim = col (0xff6f6a5d); kRing = col (0xff141618); kTick = col (0xff62748a);
            kScreen = screenLight; kText = textLight; kTextDim = textDimLight;
        }
    }
    inline juce::Font mono (float h, bool bold = true)
    {
        return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), h, bold ? juce::Font::bold : juce::Font::plain));
    }

    //==========================================================================
    inline void cream (juce::Graphics& g, juce::Rectangle<float> r, float rad = 10.0f)
    {
        if (dark) { sk::slate::panel (g, r, rad); return; }
        g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (r.translated (0.0f, 3.0f), rad);
        g.setGradientFill (juce::ColourGradient (kCreamHi, r.getX(), r.getY(), kCreamLo, r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, rad);
        g.setColour (kCream); g.fillRoundedRectangle (r.reduced (1.5f), rad - 1.0f);
        g.setColour (kCreamHi.withAlpha (0.8f)); g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.0f);
        for (auto p : { juce::Point<float> (r.getX() + 8, r.getY() + 8), { r.getRight() - 8, r.getY() + 8 }, { r.getX() + 8, r.getBottom() - 8 }, { r.getRight() - 8, r.getBottom() - 8 } })
        {
            g.setColour (kCreamLo); g.fillEllipse (p.x - 2.5f, p.y - 2.5f, 5.0f, 5.0f);
            g.setColour (kInkDim); g.drawLine (p.x - 1.5f, p.y + 1.0f, p.x + 1.5f, p.y - 1.0f, 0.8f);
        }
    }
    inline void well (juce::Graphics& g, juce::Rectangle<float> r)
    {
        if (dark) { sk::slate::inset (g, r); return; }
        g.setColour (juce::Colours::black.withAlpha (0.3f)); g.fillRoundedRectangle (r.translated (0.0f, 2.0f), 9.0f);
        g.setGradientFill (juce::ColourGradient (kWell.darker (0.25f), r.getX(), r.getY(), kWell.brighter (0.08f), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 9.0f);
        g.setColour (kWell.brighter (0.3f).withAlpha (0.6f)); g.drawRoundedRectangle (r.reduced (0.5f), 9.0f, 1.0f);
    }
    inline void caption (juce::Graphics& g, const juce::String& t, juce::Rectangle<float> r, juce::Colour c, juce::Justification j = juce::Justification::centredLeft)
    {
        g.setColour (c); g.setFont (dark ? sk::slate::font (9.5f).withExtraKerningFactor (0.1f) : mono (9.5f)); g.drawText (dark ? t.toUpperCase() : t, r, j, false);
    }

    //==========================================================================
    // A lit keycap: off it is cream, on it glows.
    class Key : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        juce::String text;
        std::function<bool()> isOn;
        std::function<void()> onClick;
        juce::Colour lit = col (0);                                                    // 0: the plugin's colour (kLit)
        float font = 11.0f;

        explicit Key (juce::String t = {}) : text (std::move (t)) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat().reduced (1.0f);
            const bool on = isOn && isOn();
            const juce::Colour lc = lit.getARGB() == 0 ? kLit : lit;
            if (dark) { sk::slate::key (g, b, text, font, on, over, down, lit.getARGB() == 0 ? sk::slate::emberHi : lit); return; }
            g.setColour (kCreamLo.darker (0.35f)); g.fillRoundedRectangle (b, 5.0f);
            const auto face = b.withTrimmedBottom (down ? 1.0f : 4.0f).withTrimmedTop (down ? 3.0f : 0.0f);
            if (on) { g.setColour (lc.withAlpha (0.28f)); g.fillRoundedRectangle (b.expanded (1.0f), 6.0f); }
            const juce::Colour top = on ? lc.brighter (0.35f) : (over ? kCreamHi.brighter (0.1f) : kCreamHi), bot = on ? lc : kCream;
            g.setGradientFill (juce::ColourGradient (top, face.getX(), face.getY(), bot, face.getX(), face.getBottom(), false));
            g.fillRoundedRectangle (face, 4.5f);
            g.setColour (juce::Colours::black.withAlpha (0.18f)); g.drawRoundedRectangle (face, 4.5f, 1.0f);
            g.setColour (on ? lc.darker (0.9f) : kInk);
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
    // A grey knob on a printed scale, with its name and a small value window. Drag up and down; double-click resets; the wheel steps.
    class Dial : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
    {
    public:
        // opt-in: while altOn() is true the dial stands for another parameter (altIndex) under altLabel (Vane: Orbit Rate becomes One Turn when Sync is on)
        int altIndex = -1; juce::String altLabel; std::function<bool()> altOn;
        Dial (sk::SkProcessorBase& p, int idx, juce::String lbl) : proc (p), index (idx), baseIndex (idx), label (lbl), baseLabel (lbl)
        {
            prm = proc.state->getParameter (proc.info (idx).id);
            setTooltip (proc.paramHelp (idx));
            setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
        }
        ~Dial() override { stopTimer(); }
        void follow()
        {
            const bool a = altIndex >= 0 && altOn && altOn();
            const int want = a ? altIndex : baseIndex;
            if (want == index) return;
            if (dragging && prm != nullptr) prm->endChangeGesture();
            dragging = false; index = want; label = a ? altLabel : baseLabel;
            prm = proc.state->getParameter (proc.info (index).id); setTooltip (proc.paramHelp (index));
            lastValue = -1.0e9f; repaint();
        }
        void mouseDown (const juce::MouseEvent&) override { follow(); if (prm == nullptr) return; dragging = true; startNorm = norm(); prm->beginChangeGesture(); }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (! dragging) return;
            setNorm (startNorm - (float) e.getDistanceFromDragStartY() / (e.mods.isShiftDown() ? 700.0f : 170.0f));
        }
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
        void refresh()
        {
            follow();
            const float v = proc.getParam (index);
            if (v != lastValue) { lastValue = v; repaint(); atMax = dark && norm() >= 0.985f; if (atMax && ! isTimerRunning()) startTimer (40); }
        }
        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            const float valueH = 14.0f, labelH = 11.0f;
            const float s = juce::jmin (b.getWidth(), b.getHeight() - valueH - labelH - 2.0f);
            const juce::Rectangle<float> kb = juce::Rectangle<float> (s, s).withCentre ({ b.getCentreX(), b.getY() + s * 0.5f });
            const float cx = kb.getCentreX(), cy = kb.getCentreY(), R = s * 0.5f;
            const float n = norm();
            auto dir = [] (float t) { const float a = juce::degreesToRadians (-135.0f + 270.0f * t); return juce::Point<float> (std::sin (a), -std::cos (a)); };
            if (dark) grimoire::sigilKnob (g, { cx, cy }, R - 9.0f, n, false, false, sk::slate::ember);          // Matterize's knob
            else
            {
                const float ringR = R * 0.80f, ringW = R * 0.17f, capR = R * 0.62f;
                g.setColour (kTick);
                for (float t : { 0.0f, 0.5f, 1.0f })
                {
                    const auto d = dir (t);
                    g.drawLine (cx + d.x * R * 0.84f, cy + d.y * R * 0.84f, cx + d.x * R * 1.04f, cy + d.y * R * 1.04f, 2.2f);
                }
                g.setColour (kRing); g.drawEllipse (cx - ringR, cy - ringR, ringR * 2.0f, ringR * 2.0f, ringW);
                if (n > 0.002f)
                {
                    juce::Path arc;
                    arc.addCentredArc (cx, cy, ringR, ringR, 0.0f, juce::degreesToRadians (-135.0f), juce::degreesToRadians (-135.0f + 270.0f * n), true);
                    g.setColour (kArc); g.strokePath (arc, juce::PathStrokeType (ringW * 0.8f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
                }
                for (int i = 4; i >= 1; --i)
                {
                    const float e = (float) i * 1.6f;
                    g.setColour (juce::Colours::black.withAlpha (0.06f)); g.fillEllipse (cx - capR - e, cy - capR - e + 3.0f, (capR + e) * 2.0f, (capR + e) * 2.0f);
                }
                g.setGradientFill (juce::ColourGradient (col (0xfff6f9fd), cx - capR * 0.5f, cy - capR, col (0xffc3cfdf), cx + capR * 0.5f, cy + capR, false));
                g.fillEllipse (cx - capR, cy - capR, capR * 2.0f, capR * 2.0f);
                g.setColour (juce::Colours::white.withAlpha (0.8f)); g.drawEllipse (cx - capR + 0.5f, cy - capR + 0.5f, capR * 2.0f - 1.0f, capR * 2.0f - 1.0f, 1.0f);
                const auto d = dir (n);
                g.setColour (col (0xff4a5668));
                g.drawLine (cx + d.x * capR * 0.52f, cy + d.y * capR * 0.52f, cx + d.x * capR * 0.86f, cy + d.y * capR * 0.86f, 3.0f);
            }
            caption (g, label.toUpperCase(), { 0.0f, kb.getBottom() + 1.0f, b.getWidth(), labelH }, kInk, juce::Justification::centred);
            if (dark)
            {
                // a small rune before the name, and runes rising off the dial when it is at its maximum
                const float lw = sk::slate::font (9.5f).withExtraKerningFactor (0.1f).getStringWidthFloat (label.toUpperCase());
                const float rx = b.getCentreX() - lw * 0.5f - 7.0f;
                if (rx > 3.0f) sk::slate::rune (g, { rx, kb.getBottom() + 1.0f + labelH * 0.5f }, (int) label.hashCode() & 0x7fffffff, 0.45f, sk::slate::ember.withAlpha (0.6f));
                const auto tip = juce::Point<float> (cx + std::sin (juce::degreesToRadians (135.0f)) * (R - 8.0f), cy - std::cos (juce::degreesToRadians (135.0f)) * (R - 8.0f));
                for (const auto& ru : runes)
                {
                    const float u = ru.t / ru.life;
                    sk::slate::rune (g, { tip.x + ru.dx * u * 9.0f, tip.y - u * 20.0f }, ru.glyph, 0.55f, sk::slate::emberHi.withAlpha (0.7f * std::sin (juce::MathConstants<float>::pi * u)));
                }
            }
            const float vw = juce::jmin (b.getWidth(), 66.0f);
            const juce::Rectangle<float> vr (b.getCentreX() - vw * 0.5f, b.getBottom() - valueH, vw, valueH);
            if (! dark) { g.setColour (kScreen); g.fillRoundedRectangle (vr, 3.0f); }
            g.setColour (kText); g.setFont (mono (9.5f));
            g.drawText (skc::formatValue (proc.info (index), proc.getParam (index)), vr, juce::Justification::centred, true);
        }
    private:
        void timerCallback() override
        {
            const float dt = 0.04f;
            for (auto& r : runes) r.t += dt;
            runes.erase (std::remove_if (runes.begin(), runes.end(), [] (const Rune& r) { return r.t >= r.life; }), runes.end());
            if (atMax && dark)
            {
                spawnIn -= dt;
                if (spawnIn <= 0.0f && runes.size() < 3)
                {
                    static juce::Random rnd;
                    runes.push_back ({ 0.0f, 1.4f + 0.8f * rnd.nextFloat(), rnd.nextFloat() * 2.0f - 0.6f, rnd.nextInt (12) });
                    spawnIn = 0.5f + 0.5f * rnd.nextFloat();
                }
            }
            if (runes.empty() && ! atMax) stopTimer();
            repaint();
        }
        float norm() const { return prm != nullptr ? prm->convertTo0to1 (proc.getParam (index)) : 0.0f; }
        void setNorm (float n) { if (prm != nullptr) prm->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, n)); }
        struct Rune { float t, life, dx; int glyph; };
        std::vector<Rune> runes;
        bool atMax = false;
        float spawnIn = 0.0f;
        sk::SkProcessorBase& proc;
        int index, baseIndex;
        juce::String label, baseLabel;
        juce::RangedAudioParameter* prm = nullptr;
        float lastValue = -1.0e9f, startNorm = 0.0f;
        bool dragging = false;
    };

    //==========================================================================
    // A dark screen that draws itself with a function.
    class Screen : public juce::Component
    {
    public:
        std::function<void (juce::Graphics&, juce::Rectangle<float>)> draw;
        Screen() { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            const float rad = juce::jmin (11.0f, b.getHeight() * 0.35f);
            g.setColour (dark ? sk::slate::line : col (0xff090c10)); g.fillRoundedRectangle (b, rad);
            const auto in = b.reduced (1.5f);
            g.setColour (kScreen); g.fillRoundedRectangle (in, rad - 1.5f);
            juce::Graphics::ScopedSaveState ss (g);
            juce::Path clip; clip.addRoundedRectangle (in, rad - 1.5f);
            g.reduceClipRegion (clip);
            if (draw) draw (g, in);
            if (! dark)
            {
                g.setColour (juce::Colours::black.withAlpha (0.16f));
                for (float y = in.getY() + 1.0f; y < in.getBottom(); y += 3.0f) g.fillRect (in.getX(), y, in.getWidth(), 1.0f);
                g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, in.getCentreX(), in.getCentreY(),
                                                         juce::Colours::black.withAlpha (0.45f), in.getX(), in.getY(), true));
                g.fillRect (in);
                g.setColour (juce::Colours::white.withAlpha (0.025f));
                g.fillRoundedRectangle (in.reduced (3.0f).withHeight (in.getHeight() * 0.35f), rad * 0.6f);
            }
        }
    };

    //==========================================================================
    // The window. A plugin adds panels, captions, keys, dials and screens in its constructor and overrides tick() / levels().
    class Console : public juce::Component, private juce::Timer
    {
    public:
        static constexpr int kW = 900, kH = 624;

        Console (sk::SkProcessorBase& p, const juce::String& title, const juce::String& subtitle, int width = kW, int height = kH) : proc (p), name (title), sub (subtitle)
        {
            applySkin (proc.state->state.getProperty ("darkSkin", false));
            skc::applyStyle();
            lnf.refresh();
            setLookAndFeel (&lnf);
            setSize (width, height);
            setWantsKeyboardFocus (false);

            brand.draw = [this] (juce::Graphics& g, juce::Rectangle<float> r)
            {
                g.setColour (kText); g.setFont (mono (17.0f)); g.drawText (name.toUpperCase(), r.withTrimmedLeft (12.0f).withTrimmedBottom (8.0f), juce::Justification::centredLeft, false);
                g.setColour (kTextDim); g.setFont (mono (8.5f)); g.drawText (sub.toUpperCase(), r.withTrimmedLeft (13.0f).withTrimmedTop (r.getHeight() - 11.0f), juce::Justification::centredLeft, false);
            };
            addAndMakeVisible (brand);
            presetScreen.draw = [this] (juce::Graphics& g, juce::Rectangle<float> r)
            {
                const int i = proc.getPresetIndex();
                juce::String n = juce::isPositiveAndBelow (i, proc.numPresets()) ? proc.presetName (i) : juce::String ("Custom");
                if (proc.presetIsEdited()) n << " *";
                g.setColour (kTextDim); g.setFont (mono (10.0f)); g.drawText ("PRESET " + juce::String (i + 1).paddedLeft ('0', 2), r.withTrimmedLeft (10.0f), juce::Justification::centredLeft, false);
                g.setColour (kText); g.setFont (mono (12.0f)); g.drawText (n.toUpperCase(), r.withTrimmedLeft (84.0f).withTrimmedRight (10.0f), juce::Justification::centredLeft, true);
            };
            addAndMakeVisible (presetScreen);
            presetScreen.setInterceptsMouseClicks (true, false);
            presetScreen.setMouseCursor (juce::MouseCursor::PointingHandCursor);
            presetScreen.addMouseListener (this, false);
            prevKey.text = "<"; nextKey.text = ">"; prevKey.font = nextKey.font = 14.0f;
            prevKey.setTooltip ("Previous preset"); nextKey.setTooltip ("Next preset");
            prevKey.onClick = [this] { const int n = proc.numPresets(); if (n > 0) proc.applyPreset ((proc.getPresetIndex() + n - 1) % n); };
            nextKey.onClick = [this] { const int n = proc.numPresets(); if (n > 0) proc.applyPreset ((proc.getPresetIndex() + 1) % n); };
            addAndMakeVisible (prevKey); addAndMakeVisible (nextKey);
            bypassKey.text = "BYPASS"; bypassKey.lit = kRed; bypassKey.font = 11.0f;
            bypassKey.isOn = [this] { auto* b = proc.state->getParameter ("bypass"); return b != nullptr && b->getValue() > 0.5f; };
            bypassKey.onClick = [this] { flip ("bypass"); };
            bypassKey.setTooltip ("Pass the sound through untouched.");
            addAndMakeVisible (bypassKey);
            proc.recheckLicense();                                                 // a paid plugin: ENTER KEY until a key is given (the same dialog as the other paid plugins)
            licenceKey.text = "ENTER KEY"; licenceKey.font = 10.0f; licenceKey.lit = kRed;
            licenceKey.isOn = [] { return true; };
            licenceKey.setTooltip ("This copy isn't activated: every 50 seconds the sound goes silent for 5 seconds. Click to enter your key.");
            licenceKey.onClick = [this]
            {
                sk::lic::showDialog (*this, proc.getName(), [this] (const juce::String& k) { return proc.activateLicense (k); }, [this] { licenceKey.setVisible (false); });
            };
            addChildComponent (licenceKey);
            licenceKey.setVisible (! proc.licensed.load());
            skinKey.font = 9.5f; skinKey.isOn = [] { return dark; };
            skinKey.text = dark ? "LIGHT" : "DARK";
            skinKey.setTooltip ("Switch between the cream console and the dark one. Remembered with the session.");
            skinKey.onClick = [this]
            {
                applySkin (! dark);
                sk::slate::haunt().open(); panelCache = {};
                proc.state->state.setProperty ("darkSkin", dark, nullptr);
                skinKey.text = dark ? "LIGHT" : "DARK";
                repaint();
            };
            addAndMakeVisible (skinKey);
            helpButton.accent = [] { return kLit; };
            helpButton.ink = [] { return kText; };
            helpButton.edge = [] { return kInkDim; };
            helpButton.fill = [] { return kScreen; };
            addAndMakeVisible (helpButton);
            brand.setBounds (30, 19, 190, 30);
            prevKey.setBounds (234, 20, 34, 28); presetScreen.setBounds (272, 19, 290, 30); nextKey.setBounds (566, 20, 34, 28);
            helpButton.setBounds (612, 21, 26, 26);
            licenceKey.setBounds (648, 20, 80, 28);
            skinKey.setBounds (734, 20, 50, 28);
            bypassKey.setBounds (790, 20, 80, 28);
            panels.push_back ({ { 20, 14, 860, 40 }, false });                             // the header plate
            sk::slate::haunt().open();
            startTimerHz (30);
        }
        ~Console() override { stopTimer(); setLookAndFeel (nullptr); }

        // ---- building blocks for the derived window
        void panel (juce::Rectangle<float> r, bool isWell = false) { panels.push_back ({ r, isWell }); }
        void label (const juce::String& t, juce::Rectangle<float> r, bool dim = false, juce::Justification j = juce::Justification::centredLeft) { caps.push_back ({ t, r, dim, j }); }
        Key* key (const juce::String& text, juce::Rectangle<int> b, float font, std::function<bool()> on, std::function<void()> click, const juce::String& tip)
        {
            auto k = std::make_unique<Key> (text);
            k->font = font; k->isOn = std::move (on); k->onClick = std::move (click); k->setTooltip (tip); k->setBounds (b);
            addAndMakeVisible (*k); keys.push_back (std::move (k)); return keys.back().get();
        }
        Dial* dial (int param, const juce::String& lbl, juce::Rectangle<int> b)
        {
            auto d = std::make_unique<Dial> (proc, param, lbl);
            d->setBounds (b); addAndMakeVisible (*d); dials.push_back (std::move (d)); return dials.back().get();
        }
        Screen* screen (juce::Rectangle<int> b, std::function<void (juce::Graphics&, juce::Rectangle<float>)> draw)
        {
            auto s = std::make_unique<Screen>();
            s->draw = std::move (draw); s->setBounds (b); addAndMakeVisible (*s); screens.push_back (std::move (s)); return screens.back().get();
        }
        // a row of keys that choose a value of a choice parameter (or a toggle's two ends)
        void choiceKeys (int param, const juce::StringArray& names, juce::Rectangle<int> first, int stepX, int stepY, float font)
        {
            for (int i = 0; i < names.size(); ++i)
                key (names[i].toUpperCase(), first.translated (i * stepX, i * stepY), font,
                     [this, param, i] { return juce::roundToInt (proc.getParam (param)) == i; }, [this, param, i] { proc.setParamFromUi (param, (float) i); }, proc.paramHelp (param));
        }
        void toggleKey (int param, const juce::String& text, juce::Rectangle<int> b, float font = 11.0f)
        {
            key (text, b, font, [this, param] { return proc.getParam (param) > 0.5f; }, [this, param] { flip (proc.info (param).id); }, proc.paramHelp (param));
        }
        void flip (const char* id)
        {
            if (auto* prm = proc.state->getParameter (id))
            {
                prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->getValue() < 0.5f ? 1.0f : 0.0f); prm->endChangeGesture();
            }
        }

        // ---- what a derived window overrides
        virtual void tick() {}                                                            // every 1/30 s, before the repaint
        virtual void levels (float& level, bool& clipped) { level = 0.0f; clipped = false; }   // for the glow and the cracks (DARK)
        virtual void presetMenu()
        {
            juce::PopupMenu m;
            const int cur = proc.getPresetIndex();
            for (int i = 0; i < proc.numPresets(); ++i) m.addItem (i + 1, proc.presetName (i), true, i == cur);
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetScreen).withMaximumNumColumns (3),
                             [this] (int r) { if (r > 0) proc.applyPreset (r - 1); });
        }

        void mouseDown (const juce::MouseEvent& e) override { if (e.eventComponent == &presetScreen) presetMenu(); }

        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            auto draw = [this] (juce::Graphics& gg) { for (const auto& p : panels) { if (p.isWell) well (gg, p.r); else cream (gg, p.r); } };
            if (dark)
            {
                sk::slate::backdrop (g, b);                                       // the glow behind is live (it breathes); the panels and their nails are drawn once and kept
                const float sc = juce::jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
                const double nowS = sk::slate::Haunt::now();
                if (! panelCache.isValid() || panelCache.getWidth() != (int) std::ceil (b.getWidth() * sc) || nowS - panelCacheAt > 20.0)
                {
                    panelCache = juce::Image (juce::Image::ARGB, (int) std::ceil (b.getWidth() * sc), (int) std::ceil (b.getHeight() * sc), true);
                    juce::Graphics ig (panelCache); ig.addTransform (juce::AffineTransform::scale (sc));
                    draw (ig); sk::slate::windowNails (ig, b);
                    panelCacheAt = nowS;
                }
                g.drawImage (panelCache, b);
            }
            else
            {
                g.setGradientFill (juce::ColourGradient (kBack.brighter (0.08f), b.getCentreX(), 0.0f, kBack.darker (0.4f), b.getCentreX(), b.getBottom(), false));
                g.fillRect (b);
                draw (g);
            }
            for (const auto& c : caps) caption (g, c.text, c.r, c.dim ? kTextDim : kInk, c.j);
            grimoire::credit (g, juce::Rectangle<float> (20.0f, (float) getHeight() - 28.0f, (float) getWidth() - 40.0f, 18.0f), dark ? sk::slate::dim : col (0xff8a8272), juce::Justification::centred);
        }

    protected:
        sk::SkProcessorBase& proc;
        sk::ui::LookAndFeel lnf;
        std::vector<std::unique_ptr<Key>> keys;
        std::vector<std::unique_ptr<Dial>> dials;
        std::vector<std::unique_ptr<Screen>> screens;
        Screen brand, presetScreen;
        Key prevKey, nextKey, bypassKey, skinKey, licenceKey;
        sk::help::TooltipWindow tooltips { this, 650 };
        sk::help::Button helpButton;

        // DARK: the prompt line of a status screen (the cursor goes after it); returns the x where the cursor goes
        float promptLine (juce::Graphics& g, juce::Rectangle<float> line, juce::Font f)
        {
            float cx = line.getX();
            if (dark)
            {
                const juce::String w = sk::slate::haunt().prompt();
                if (w.isNotEmpty())
                {
                    const juce::String t = ">> " + w; g.setColour (kText); g.setFont (f);
                    g.drawText (t, line, juce::Justification::centredLeft, true);
                    cx += f.getStringWidthFloat (t) + 3.0f;
                }
            }
            return cx;
        }
        // DARK: an eye in a screen, looking away from the mouse
        void eyeIn (juce::Graphics& g, Screen& scr, juce::Point<float> ec, float w)
        {
            if (! dark) return;
            juce::Point<float> look (std::sin ((float) sk::slate::haunt().age() * 0.35f) * 0.3f, 0.0f);
            const auto m = scr.getMouseXYRelative().toFloat() - juce::Point<float> (1.5f, 1.5f);
            if (scr.getLocalBounds().expanded (30).contains (m.toInt()))
            {
                const auto d = m - ec; const float len = std::max (1.0f, std::sqrt (d.x * d.x + d.y * d.y));
                look = { -d.x / len, -d.y / len };
            }
            sk::slate::eye (g, ec, w, sk::slate::haunt().eyeOpen(), look);
        }
        int blink = 0;

    private:
        void timerCallback() override
        {
            blink = (blink + 1) % 30;
            tick();
            for (auto& k : keys) k->refresh();
            for (auto* k : { &prevKey, &nextKey, &bypassKey, &skinKey, &licenceKey }) k->refresh();
            if (licenceKey.isVisible() && proc.licensed.load()) licenceKey.setVisible (false);
            for (auto& d : dials) d->refresh();
            for (auto& s : screens) s->repaint();
            presetScreen.repaint();
            if (dark)
            {
                float lv = 0.0f; bool clip = false; levels (lv, clip);
                sk::slate::haunt().tick (lv, clip);
                if ((++hauntTick & 1) == 0) repaint();
            }
        }
        struct Panel { juce::Rectangle<float> r; bool isWell; };
        struct Cap { juce::String text; juce::Rectangle<float> r; bool dim; juce::Justification j; };
        std::vector<Panel> panels;
        std::vector<Cap> caps;
        juce::String name, sub;
        juce::Image panelCache; double panelCacheAt = 0.0; int hauntTick = 0;
    };
}
