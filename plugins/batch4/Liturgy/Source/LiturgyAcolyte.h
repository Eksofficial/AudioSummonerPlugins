#pragma once

// Liturgy's "Acolyte" window: the Figma Make design, drawn natively with JUCE (no web view, no React).
// Design size 1320 x 720 (the export's own pixel sizes); the window scales it smoothly, like the Rites.
//
// Every control is wired (1.10.0): the seven knobs (SliderParameterAttachment, so automation, undo and presets work as
// before), the preset bar (arrows step, the name opens the list), BOUND / DORMANT (the bypass parameter), CAST ANEW
// (proc.reroll()) and the gear, whose panel holds every parameter the window does not show. The three rows are level
// indicators only (Vocoder, Cant, Rite Choir are set in the gear panel).
// 1.9.1: the three rows are level indicators; the waveform and the ACTIVITY meter follow the plugin's OUTPUT level.
//
// Animations are timers on the message thread (30 Hz) and read the clock, so their durations are the CSS ones:
//   orbit outer 42 s linear, orbit inner 29 s linear reversed, sigil breathe 4.8 s ease-in-out,
//   sigil glow 3 s ease-in-out, waveform flicker 2.7 s ease-in-out.
// The only audio the window reads is the kit's 10 ms output envelope (SkProcessorBase::envAgo), for the waveform and the meter.

#include "LiturgyProcessor.h"
#include "SkUI.h"
#include <cmath>

namespace ltg::acolyte
{
    constexpr float kW = 1320.0f, kH = 720.0f;
    constexpr float kPi = juce::MathConstants<float>::pi;

    // colours, straight from the export's CSS
    namespace col
    {
        const juce::Colour shell   { 0xff080806 }, ground { 0xff11110e }, border { 0xff4d3f27 };
        const juce::Colour text    { 0xffcdbb93 }, title { 0xffddc88f }, gold { 0xffd3aa55 }, goldDim { 0xff806b40 };
        const juce::Colour muted   { 0xff71664e }, label { 0xff8e8268 }, labelHi { 0xffb29d6e }, readout { 0xffa99770 };
        const juce::Colour line    { 0xff2d281d }, lineHi { 0xff382f20 }, lineFoot { 0xff3a3020 }, rowLine { 0xff2d281e };
        const juce::Colour ember   { 0xffbc5b31 }, emberGlow { 0xffa74728 }, sigilGlow { 0xffbb5b2b }, sigilEye { 0xffc65b30 };
        const juce::Colour knobIndicator { 0xffdfbd6b };
    }

    // --- fonts -------------------------------------------------------------------------------
    // Cinzel Bold is the export's heading face (the kit ships it); Spectral stands in for Inter.
    inline juce::Font cinzel (float h, float kern = 0.0f)
    {
       #if SK_HAS_CINZEL
        static const juce::Typeface::Ptr face = juce::Typeface::createSystemTypefaceFor (SkFonts::CinzelBold_ttf, (size_t) SkFonts::CinzelBold_ttfSize);
        if (face != nullptr)
            return juce::Font (juce::FontOptions (face).withHeight (h)).withExtraKerningFactor (kern);
       #endif
        return grimoire::display (h / sk::kTextScale).withExtraKerningFactor (kern);
    }
    inline juce::Font sans (float h, float kern = 0.0f) { return grimoire::body (h / sk::kTextScale, true).withExtraKerningFactor (kern); }

    // CSS ease-in-out between two keyframes (0..1 in, 0..1 out); close enough to cubic-bezier(.42,0,.58,1)
    inline float ease (float t) { t = juce::jlimit (0.0f, 1.0f, t); return t * t * (3.0f - 2.0f * t); }
    // 0 -> 1 -> 0 over `period` seconds, eased on each half (the 0% / 50% / 100% keyframes)
    inline float pingPong (double secs, double period)
    {
        const float p = (float) std::fmod (secs / period, 1.0);
        return ease (p < 0.5f ? p * 2.0f : (1.0f - p) * 2.0f);
    }
    inline double now() { return juce::Time::getMillisecondCounterHiRes() * 0.001; }

    inline juce::Point<float> polar (juce::Point<float> c, float r, float a) { return { c.x + std::sin (a) * r, c.y - std::cos (a) * r }; }

    inline void glowDot (juce::Graphics& g, juce::Point<float> p, float radius, juce::Colour c, float alpha)
    {
        g.setGradientFill (juce::ColourGradient (c.withAlpha (alpha), p.x, p.y, c.withAlpha (0.0f), p.x + radius, p.y, true));
        g.fillEllipse (p.x - radius, p.y - radius, radius * 2.0f, radius * 2.0f);
    }

    // The five rune glyphs the design uses, as paths in a -1..1 box (the kit fonts have no Elder Futhark).
    enum class Rune { algiz, ansuz, othala, raido, tiwaz };
    inline juce::Path runePath (Rune r)
    {
        juce::Path p;
        auto seg = [&p] (float x0, float y0, float x1, float y1) { p.startNewSubPath (x0, y0); p.lineTo (x1, y1); };
        switch (r)
        {
            case Rune::algiz:  seg (0, 1, 0, -1); seg (0, -0.1f, -0.6f, -0.9f); seg (0, -0.1f, 0.6f, -0.9f); break;
            case Rune::ansuz:  seg (-0.4f, -1, -0.4f, 1); seg (-0.4f, -1, 0.5f, -0.4f); seg (-0.4f, -0.3f, 0.5f, 0.3f); break;
            case Rune::othala: p.startNewSubPath (0, -1); p.lineTo (-0.7f, -0.35f); p.lineTo (0, 0.3f); p.lineTo (0.7f, -0.35f); p.closeSubPath();
                               seg (-0.35f, 0, -0.8f, 1); seg (0.35f, 0, 0.8f, 1); break;
            case Rune::raido:  seg (-0.4f, -1, -0.4f, 1); p.startNewSubPath (-0.4f, -1); p.lineTo (0.5f, -0.4f); p.lineTo (-0.4f, 0.1f);
                               seg (-0.4f, 0.1f, 0.5f, 1); break;
            case Rune::tiwaz:  seg (0, 1, 0, -1); p.startNewSubPath (-0.6f, -0.5f); p.lineTo (0, -1); p.lineTo (0.6f, -0.5f); break;
        }
        return p;
    }
    inline void drawRune (juce::Graphics& g, Rune r, juce::Point<float> c, float halfH, juce::Colour colour, float thick)
    {
        auto p = runePath (r);
        p.applyTransform (juce::AffineTransform::scale (halfH * 0.62f, halfH).translated (c.x, c.y));
        g.setColour (colour);
        g.strokePath (p, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    //==========================================================================
    // A knob: tick ring, dark body, a bar for the value, a small readout above, the name below.
    // Attached to a parameter it is live; given a fixed text it is only drawn (step 1).
    class Knob : public juce::Slider
    {
    public:
        Knob (const juce::String& labelText, bool emberAccent, bool largeSize, sk::SkProcessorBase* proc, int param,
              const juce::String& staticText = {}, double staticValue = 50.0)
            : label (labelText.toUpperCase()), ember (emberAccent), large (largeSize), fixedText (staticText)
        {
            setSliderStyle (juce::Slider::RotaryVerticalDrag);
            setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
            setMouseDragSensitivity (143);                       // the export: 0.7 of 100 per pixel
            if (proc != nullptr && param >= 0)
            {
                info = &proc->info (param);
                setTooltip (proc->paramHelp (param));
                attachment = std::make_unique<juce::SliderParameterAttachment> (*proc->state->getParameter (info->id), *this, nullptr);
                setDoubleClickReturnValue (true, info->def);
            }
            else
            {
                setRange (0.0, 100.0);
                setValue (staticValue, juce::dontSendNotification);
                setInterceptsMouseClicks (false, false);         // drawn only
            }
            setSize (largeSize ? 120 : 100, largeSize ? 152 : 130);
        }

        void paint (juce::Graphics& g) override
        {
            const float box = large ? 104.0f : 80.0f, bodyD = large ? 75.0f : 59.0f;
            const float R = box * 0.5f;
            const float cx = (float) getWidth() * 0.5f, cy = 25.0f + R;
            const juce::Point<float> c (cx, cy);
            const float norm = juce::jlimit (0.0f, 1.0f, (float) valueToProportionOfLength (getValue()));
            const auto accent = ember ? col::ember : col::knobIndicator;

            // readout above
            const auto txt = info != nullptr ? skc::formatValue (*info, getValue()) : fixedText;
            const juce::Rectangle<float> rb (cx - 29.0f, 0.0f, 58.0f, 17.0f);
            g.setColour (juce::Colour (0xff090a08)); g.fillRoundedRectangle (rb, 2.0f);
            g.setColour (juce::Colour (0xff302b20)); g.drawRoundedRectangle (rb.reduced (0.5f), 2.0f, 1.0f);
            g.setColour (col::readout); g.setFont (sans (9.0f));
            g.drawText (txt, rb, juce::Justification::centred, false);

            // 17 ticks from -138 deg in 17.25 deg steps; every third (1st, 4th ...) is longer and brighter
            for (int i = 0; i < 17; ++i)
            {
                const float a = juce::degreesToRadians (-138.0f + (float) i * 17.25f);
                const bool major = i % 3 == 0;
                g.setColour (major ? col::goldDim : juce::Colour (0xff4a4233));
                g.drawLine (juce::Line<float> (polar (c, R - 1.0f, a), polar (c, R - 1.0f - (major ? 7.0f : 5.0f), a)), 1.0f);
            }

            // body: soft drop shadow, two rings, the lit-from-the-top-left face
            const float br = bodyD * 0.5f;
            juce::Path body; body.addEllipse (cx - br, cy - br, bodyD, bodyD);
            juce::DropShadow (juce::Colour (0xff050504), 9, { 0, 7 }).drawForPath (g, body);
            g.setColour (juce::Colour (0xff090a08)); g.fillEllipse (cx - br - 4.0f, cy - br - 4.0f, bodyD + 8.0f, bodyD + 8.0f);
            g.setColour (juce::Colour (0xff3e3729)); g.drawEllipse (cx - br - 4.5f, cy - br - 4.5f, bodyD + 9.0f, bodyD + 9.0f, 1.0f);
            juce::ColourGradient face (juce::Colour (0xff3c3b35), cx - bodyD * 0.15f, cy - bodyD * 0.21f,
                                       juce::Colour (0xff0b0c0a), cx - bodyD * 0.15f + bodyD * 0.665f, cy - bodyD * 0.21f, true);
            face.addColour (0.52, juce::Colour (0xff181915));
            g.setGradientFill (face); g.fillPath (body);
            g.setColour (juce::Colour (0xff514b3f)); g.drawEllipse (cx - br, cy - br, bodyD, bodyD, 1.0f);
            g.setColour (juce::Colour (0xffac8e49).withAlpha (0.16f)); g.drawEllipse (cx - br + 7.0f, cy - br + 7.0f, bodyD - 14.0f, bodyD - 14.0f, 1.0f);
            {   // the soft highlight on the upper left rim
                juce::Path hl; hl.addCentredArc (cx, cy, br - 2.0f, br - 2.0f, 0.0f, juce::degreesToRadians (-130.0f), juce::degreesToRadians (-30.0f), true);
                g.setColour (juce::Colour (0xff48463e).withAlpha (0.55f));
                g.strokePath (hl, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
            drawRune (g, Rune::algiz, c, 6.5f, juce::Colour (0xff514c3f), 1.1f);

            // the value bar: -138 deg to +138 deg
            const float a = juce::degreesToRadians (-138.0f + norm * 100.0f * 2.76f);
            const float r0 = R - (large ? 7.0f : 5.0f), len = large ? 16.0f : 13.0f;
            const juce::Line<float> bar (polar (c, r0, a), polar (c, r0 - len, a));
            g.setColour (accent.withAlpha (0.25f)); g.drawLine (bar, 6.0f);
            g.setColour (accent);                  g.drawLine (bar, 2.0f);

            g.setColour (large ? col::labelHi : col::label);
            g.setFont (cinzel (9.0f, 0.14f));
            g.drawText (label, juce::Rectangle<float> (0.0f, cy + R + 10.0f, (float) getWidth(), 12.0f), juce::Justification::centred, false);
        }

    private:
        juce::String label;
        bool ember, large;
        juce::String fixedText;
        const sk::ParamInfo* info = nullptr;
        std::unique_ptr<juce::SliderParameterAttachment> attachment;
    };

    //==========================================================================
    // The altar: the arched centre with the turning orbits, the breathing sigil, the ember glow and four runes.
    class Altar : public juce::Component, private juce::Timer
    {
    public:
        Altar()
        {
            setInterceptsMouseClicks (false, false);
            sigil[0] = juce::Drawable::parseSVGPath ("M90 15v28M90 137v28M15 90h28M137 90h28M37 37l20 20M123 123l20 20M143 37l-20 20M57 123l-20 20");
            sigil[0].addEllipse (22.0f, 22.0f, 136.0f, 136.0f);   // r 68
            sigil[0].addEllipse (39.0f, 39.0f, 102.0f, 102.0f);   // r 51
            sigil[0].addPath (juce::Drawable::parseSVGPath ("m74 48-12-21M106 48l12-21M67 128l-15 20M113 128l15 20"));
            sigil[1] = juce::Drawable::parseSVGPath ("M90 36 122 94 90 144 58 94 90 36Zm0 26L72 94l18 27 18-27L90 62Z");
            sigil[2] = juce::Drawable::parseSVGPath ("M55 93q35-31 70 0-35 31-70 0Zm35-11a11 11 0 1 0 0 22 11 11 0 0 0 0-22Z");
        }

        static constexpr int kW = 474, kH = 542;   // the middle column of the body (1.12 of 3.12 of the window)

        void visibilityChanged() override { if (isShowing()) startTimerHz (30); else stopTimer(); }

        void paint (juce::Graphics& g) override
        {
            const double t = now();
            const float W = (float) getWidth();

            // radial wash behind the altar
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff7d541c).withAlpha (0.12f), W * 0.5f, kH * 0.40f,
                                                     juce::Colours::transparentBlack, W * 0.5f + W * 0.62f, kH * 0.40f, true));
            g.fillRect (getLocalBounds());

            // the big pale circle behind the sigil, top -105, 410 wide, with a second ring 22 px out
            const juce::Point<float> big (W * 0.5f, 100.0f);
            g.setColour (juce::Colour (0xff67512c).withAlpha (0.14f)); g.drawEllipse (big.x - 205.0f, big.y - 205.0f, 410.0f, 410.0f, 1.0f);
            g.setColour (juce::Colour (0xff5d4c2c).withAlpha (0.10f)); g.drawEllipse (big.x - 227.0f, big.y - 227.0f, 454.0f, 454.0f, 1.0f);

            const juce::Point<float> c (W * 0.5f, 20.0f + 150.0f);   // the arch: 306 x 300 at y 20

            // orbits: the outer one turns clockwise in 42 s, the inner one the other way in 29 s
            orbit (g, c, 304.0f, 298.0f, (float) (std::fmod (t / 42.0, 1.0) * 2.0 * kPi), false);
            orbit (g, c, 248.0f, 242.0f, (float) (-std::fmod (t / 29.0, 1.0) * 2.0 * kPi), true);

            // ember glow behind the sigil: 3 s, opacity .13 -> .29, scale .8 -> 1.15
            const float ep = pingPong (t, 3.0);
            const float eo = 0.13f + 0.16f * ep, es = 0.8f + 0.35f * ep;
            {
                juce::ColourGradient gr (col::sigilGlow.withAlpha (juce::jlimit (0.0f, 1.0f, eo * 2.2f)), c.x, c.y,
                                         col::sigilGlow.withAlpha (0.0f), c.x + 96.0f * es, c.y, true);
                gr.addColour (0.47, col::sigilGlow.withAlpha (juce::jlimit (0.0f, 1.0f, eo * 1.2f)));
                g.setGradientFill (gr);
                g.fillEllipse (c.x - 96.0f * es, c.y - 96.0f * es, 192.0f * es, 192.0f * es);
            }

            // the sigil: 198 px from a 180 box, breathing 4.8 s (opacity .74 -> 1, scale .99 -> 1.015)
            const float bp = pingPong (t, 4.8);
            const float bo = 0.74f + 0.26f * bp, bs = (198.0f / 180.0f) * (0.99f + 0.025f * bp);
            const auto tf = juce::AffineTransform::translation (-90.0f, -90.0f).scaled (bs).translated (c.x, c.y);
            auto stroke = [&] (const juce::Path& p, juce::Colour colour, float w)
            {
                g.setColour (colour.withAlpha (0.35f * bo * 0.6f)); g.strokePath (p, juce::PathStrokeType (w * 4.0f), tf);   // drop-shadow glow
                g.setColour (colour.withAlpha (bo));                 g.strokePath (p, juce::PathStrokeType (w), tf);
            };
            stroke (sigil[0], juce::Colour (0xff9d7a3e), 0.75f);
            stroke (sigil[1], juce::Colour (0xffc79a4c), 1.1f);
            stroke (sigil[2], col::sigilEye, 1.0f);

            // four runes
            const juce::Colour rc (0xff5d4e32);
            const juce::Point<float> o (W * 0.5f - 153.0f, 20.0f);
            drawRune (g, Rune::ansuz,  { o.x + 52.0f,  o.y + 30.0f },  7.5f, rc, 1.2f);
            drawRune (g, Rune::othala, { o.x + 269.0f, o.y + 83.0f },  7.5f, rc, 1.2f);
            drawRune (g, Rune::raido,  { o.x + 234.0f, o.y + 260.0f }, 7.5f, rc, 1.2f);
            drawRune (g, Rune::tiwaz,  { o.x + 36.0f,  o.y + 240.0f }, 7.5f, rc, 1.2f);
        }

    private:
        void timerCallback() override { repaint(); }

        // an ellipse orbit with two small diamonds (left 20% top 2%, right 10% bottom 15%), turned by `ang`
        static void orbit (juce::Graphics& g, juce::Point<float> c, float w, float h, float ang, bool dashed)
        {
            const auto rot = juce::AffineTransform::rotation (ang, c.x, c.y);
            juce::Path ring; ring.addEllipse (c.x - w * 0.5f, c.y - h * 0.5f, w, h);
            ring.applyTransform (rot);
            const auto colr = juce::Colour (0xff795e30).withAlpha (0.22f);
            g.setColour (colr);
            if (dashed)
            {
                juce::Path d; const float dash[] = { 3.0f, 3.0f };
                juce::PathStrokeType (1.0f).createDashedStroke (d, ring, dash, 2);
                g.fillPath (d);
            }
            else g.strokePath (ring, juce::PathStrokeType (1.0f));

            auto diamond = [&] (float x, float y)
            {
                juce::Point<float> p (x, y);
                p.applyTransform (rot);
                juce::Path d; d.addRectangle (-2.5f, -2.5f, 5.0f, 5.0f);
                d.applyTransform (juce::AffineTransform::rotation (kPi * 0.25f + ang).translated (p.x, p.y));
                g.setColour (juce::Colour (0xff15120c)); g.fillPath (d);
                g.setColour (juce::Colour (0xff8e6e36)); g.strokePath (d, juce::PathStrokeType (1.0f));
            };
            diamond (c.x - w * 0.5f + w * 0.20f + 2.5f, c.y - h * 0.5f + h * 0.02f + 2.5f);
            diamond (c.x + w * 0.5f - w * 0.10f - 2.5f, c.y + h * 0.5f - h * 0.15f - 2.5f);
        }

        juce::Path sigil[3];
    };

    //==========================================================================
    // The footer's waveform: the plugin's OUTPUT level over the last 1.9 s (the kit's 10 ms output envelope,
    // 48 points), drawn as a mirrored trace; silence is a flat dotted line. It flickers 2.7 s (opacity .55 -> .95).
    class WaveBox : public juce::Component, private juce::Timer
    {
    public:
        explicit WaveBox (sk::SkProcessorBase& p) : proc (p) { setInterceptsMouseClicks (false, false); }
        void visibilityChanged() override { if (isShowing()) startTimerHz (30); else stopTimer(); }

        void paint (juce::Graphics& g) override
        {
            g.setColour (col::muted); g.setFont (cinzel (8.0f, 0.21f));
            g.drawText ("LIVE DIVINATION", 0, 0, 86, getHeight(), juce::Justification::centredLeft, false);

            const auto area = juce::Rectangle<float> (86.0f, (float) getHeight() * 0.5f - 23.0f, (float) getWidth() - 86.0f, 46.0f);
            const float cy = area.getCentreY();
            g.setColour (juce::Colour (0xff2f2a20));
            for (float x = area.getX(); x < area.getRight(); x += 7.0f) g.fillRect (x, cy, 2.0f, 1.0f);

            juce::Path up, down;
            for (int i = 0; i < 48; ++i)
            {
                const float lvl = std::sqrt (juce::jlimit (0.0f, 1.0f, proc.envAgo ((float) (47 - i) * 40.0f, true)));   // output, newest at the right
                const float x = area.getX() + (float) i / 47.0f * area.getWidth();
                const float d = lvl * area.getHeight() * 0.5f;
                if (i == 0) { up.startNewSubPath (x, cy - d); down.startNewSubPath (x, cy + d); }
                else        { up.lineTo (x, cy - d);          down.lineTo (x, cy + d); }
            }
            const float flick = 0.55f + 0.40f * pingPong (now(), 2.7);
            juce::ColourGradient gr (juce::Colour (0xff806327), area.getX(), 0.0f, juce::Colour (0xff806327), area.getRight(), 0.0f, false);
            gr.addColour (0.5, juce::Colour (0xffe8c06b));
            for (auto* p : { &up, &down })
            {
                g.setGradientFill (gr); g.setOpacity (flick * 0.35f); g.strokePath (*p, juce::PathStrokeType (4.0f));
                g.setGradientFill (gr); g.setOpacity (flick);         g.strokePath (*p, juce::PathStrokeType (1.2f));
            }
        }

    private:
        void timerCallback() override { repaint(); }
        sk::SkProcessorBase& proc;
    };

    // ACTIVITY: eight segments lit by the plugin's output level (peak of the last 30 ms, -48 dB to 0 dB), falling smoothly.
    class Meter : public juce::Component, private juce::Timer
    {
    public:
        explicit Meter (sk::SkProcessorBase& p) : proc (p) { setInterceptsMouseClicks (false, false); }
        void visibilityChanged() override { if (isShowing()) startTimerHz (30); else stopTimer(); }

        void paint (juce::Graphics& g) override
        {
            g.setColour (col::muted); g.setFont (cinzel (8.0f, 0.21f));
            g.drawText ("ACTIVITY", 0, 0, 100, 12, juce::Justification::centredLeft, false);
            const int lit = (int) std::ceil (shown * 8.0f - 0.0001f);
            for (int i = 0; i < 8; ++i)
            {
                const juce::Rectangle<float> r ((float) i * 7.0f, 22.0f, 4.0f, 19.0f);
                if (i < lit)
                {
                    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffc39a4c), 0.0f, r.getY(), juce::Colour (0xff74481d), 0.0f, r.getBottom(), false));
                    g.fillRoundedRectangle (r, 1.0f);
                }
                else { g.setColour (juce::Colour (0xff2b2922)); g.fillRoundedRectangle (r, 1.0f); }
            }
        }

    private:
        void timerCallback() override
        {
            const float pk = juce::jmax (proc.envAgo (0.0f, true), proc.envAgo (10.0f, true), proc.envAgo (20.0f, true));
            const float db = juce::Decibels::gainToDecibels (pk, -48.0f);
            const float target = juce::jlimit (0.0f, 1.0f, (db + 48.0f) / 48.0f);
            shown = target > shown ? target : shown + (target - shown) * 0.18f;   // rises at once, falls in about 0.2 s
            if (std::abs (shown - last) > 0.004f) { last = shown; repaint(); }
        }
        sk::SkProcessorBase& proc;
        float shown = 0.0f, last = -1.0f;
    };

    // The three rows (Vocoder, Cant, Rite Choir) as LEVEL indicators: the voice's level (0 to 100 %) as a bar,
    // the name and glyph lit above 0. They only show the settings; they take no clicks.
    class Rows : public juce::Component, private juce::Timer
    {
    public:
        explicit Rows (sk::SkProcessorBase& p) : proc (p) { setInterceptsMouseClicks (false, false); }
        void visibilityChanged() override { if (isShowing()) startTimerHz (15); else stopTimer(); }

        void paint (juce::Graphics& g) override
        {
            struct Row { const char* name; const char* hint; int param; int glyph; };
            const Row rows[] = { { "VOCODER", "Speak through the machine", pVocoder, 0 }, { "CANT", "Invented machine speech", pCant, 1 },
                                 { "RITE CHOIR", "Copies on the scale", pChoir, 2 } };
            const float w = (float) getWidth();
            for (int i = 0; i < 3; ++i)
            {
                const float ry = (float) i * 62.0f;
                const float lvl = juce::jlimit (0.0f, 1.0f, proc.getParam (rows[i].param) / 100.0f);
                const bool on = lvl > 0.0f;
                g.setColour (col::rowLine); g.fillRect (0.0f, ry + 61.0f, w, 1.0f);

                const juce::Point<float> gc (11.0f, ry + 31.0f);
                g.setColour (on ? juce::Colour (0xffb89758) : juce::Colour (0xff514a3a));
                juce::Path gp;
                if (rows[i].glyph == 0)      { gp.addRectangle (gc.x - 6.0f, gc.y - 6.0f, 12.0f, 12.0f); gp.startNewSubPath (gc.x, gc.y - 6.0f); gp.lineTo (gc.x, gc.y + 6.0f); }
                else if (rows[i].glyph == 1) { gp.startNewSubPath (gc.x - 3.0f, gc.y - 7.0f); gp.lineTo (gc.x + 2.0f, gc.y - 1.0f); gp.lineTo (gc.x - 2.0f, gc.y + 1.0f); gp.lineTo (gc.x + 3.0f, gc.y + 7.0f); }
                else                         { gp.startNewSubPath (gc.x, gc.y - 7.0f); gp.lineTo (gc.x + 6.0f, gc.y); gp.lineTo (gc.x, gc.y + 7.0f); gp.lineTo (gc.x - 6.0f, gc.y); gp.closeSubPath(); }
                g.strokePath (gp, juce::PathStrokeType (1.2f));

                g.setColour (on ? juce::Colour (0xffb89758) : juce::Colour (0xff69604d)); g.setFont (cinzel (9.0f, 0.16f));
                g.drawText (rows[i].name, 36, (int) ry + 19, 200, 12, juce::Justification::centredLeft, false);
                g.setColour (juce::Colour (0xff49443a)); g.setFont (sans (8.0f));
                g.drawText (rows[i].hint, 36, (int) ry + 33, 200, 10, juce::Justification::centredLeft, false);

                // the level: a 56 x 5 trough on the right, filled to the setting, with its percentage under it
                const juce::Rectangle<float> tr (w - 56.0f, ry + 27.0f, 56.0f, 5.0f);
                g.setColour (juce::Colour (0xff090a08)); g.fillRoundedRectangle (tr, 2.5f);
                g.setColour (juce::Colour (0xff393328)); g.drawRoundedRectangle (tr.reduced (0.5f), 2.5f, 1.0f);
                if (on)
                {
                    const auto fill = tr.withWidth (juce::jmax (5.0f, tr.getWidth() * lvl));
                    glowDot (g, { fill.getRight() - 2.0f, tr.getCentreY() }, 8.0f, juce::Colour (0xffb27129), 0.45f);
                    g.setColour (juce::Colour (0xffd09543)); g.fillRoundedRectangle (fill, 2.5f);
                }
                g.setColour (juce::Colour (0xff6a604a)); g.setFont (sans (8.0f));
                g.drawText (juce::String (juce::roundToInt (lvl * 100.0f)) + " %", tr.withY (tr.getBottom() + 4.0f).withHeight (10.0f), juce::Justification::centredRight, false);
            }
        }

    private:
        void timerCallback() override
        {
            const float v = proc.getParam (pVocoder) + proc.getParam (pCant) * 1000.0f + proc.getParam (pChoir) * 1.0e6f;
            if (v != last) { last = v; repaint(); }
        }
        sk::SkProcessorBase& proc;
        float last = -1.0f;
    };

    //==========================================================================
    // A small flat button in the export's style (CAST ANEW): gold text, a hairline border, brighter on hover.
    class FlatButton : public juce::Button
    {
    public:
        FlatButton (const juce::String& t, juce::String tip) : juce::Button (t), text (t) { setTooltip (tip); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const auto b = getLocalBounds().toFloat();
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff191710), 0.0f, 0.0f, juce::Colour (0xff0d0d0a), 0.0f, b.getBottom(), false));
            g.fillRect (b);
            g.setColour (over || down ? juce::Colour (0xff806637) : juce::Colour (0xff4a3d26)); g.drawRect (b, 1.0f);
            g.setColour (over || down ? juce::Colour (0xffe0c47c) : juce::Colour (0xffa58f5f)); g.setFont (cinzel (8.0f, 0.15f));
            g.drawText (text, b, juce::Justification::centred, false);
        }
    private:
        juce::String text;
    };

    // The gear in the top bar: it opens the panel with every control the window does not show.
    class GearButton : public juce::Button
    {
    public:
        GearButton() : juce::Button ("More")
        {
            setTooltip ("Every other control: Root, Octave, Scale, the three voices, the chant stack, the cant, the metal, the glitch, "
                        "the room, Output, Ceiling, Shift, Formant, Delta Solo, headphones, LFE send and Lock Randomness.");
            setMouseCursor (juce::MouseCursor::PointingHandCursor);
        }
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            const auto c = getLocalBounds().toFloat().getCentre();
            juce::Path p;
            const int teeth = 8;
            for (int k = 0; k < teeth; ++k)
            {
                const float w = 2.0f * kPi / (float) teeth, a = (float) k * w;
                const auto q = { polar (c, 7.0f, a), polar (c, 10.0f, a + 0.15f * w), polar (c, 10.0f, a + 0.5f * w), polar (c, 7.0f, a + 0.65f * w) };
                bool first = true;
                for (auto pt : q) { if (k == 0 && first) p.startNewSubPath (pt); else p.lineTo (pt); first = false; }
            }
            p.closeSubPath();
            g.setColour (over || down ? juce::Colour (0xffefd584) : juce::Colour (0xff7b6946));
            g.strokePath (p, juce::PathStrokeType (1.2f));
            g.drawEllipse (c.x - 3.0f, c.y - 3.0f, 6.0f, 6.0f, 1.2f);
        }
    };

    // The gear's panel: every parameter that has no control in the window, in two columns, with the kit's own rows.
    class GearPanel : public juce::Component
    {
    public:
        explicit GearPanel (sk::SkProcessorBase& p)
        {
            struct Item { int kind; int param; const char* label; };   // kind 0 = heading, 1 = slider / choice row, 2 = switch
            const std::vector<Item> left =
            {
                { 0, 0, "THE NOTE" },      { 1, pRoot, "" }, { 1, pOctave, "" }, { 1, pScale, "" }, { 1, pVoice, "Voice Type" },
                { 0, 0, "YOUR VOICE" },    { 1, pShift, "" }, { 1, pFormant, "" },
                { 0, 0, "THE VOICES" },    { 1, pVocoder, "" }, { 1, pCant, "" }, { 1, pChoir, "Rite Choir" },
                { 0, 0, "THE CHANT" },     { 1, pCarrier, "" }, { 1, pDetune, "" }, { 1, pUnison, "" },
                { 0, 0, "THE CANT" },      { 1, pCadence, "" }, { 1, pGate, "" },
            };
            const std::vector<Item> right =
            {
                { 0, 0, "THE METAL" },     { 1, pDepth, "" }, { 1, pMetal, "" }, { 1, pCrush, "" }, { 1, pMight, "" },
                { 0, 0, "THE GLITCH" },    { 1, pGlitch, "" }, { 1, pGlitchRate, "Rate" }, { 1, pGlitchChance, "Chance" }, { 1, pGlitchSync, "Rate Sync" },
                { 0, 0, "THE VAULT" },     { 1, pRoom, "" }, { 1, pOutput, "" }, { 1, pCeiling, "" },
                { 0, 0, "OUTPUT" },        { 2, pDelta, "Delta Solo" }, { 2, p.headphonesParam(), "Headphones (Binaural)" },
                                           { 1, p.lfeParam(), "LFE Send" }, { 2, p.lockParam(), "Lock Randomness (repeatable)" },
            };
            int hMax = 0;
            auto build = [&] (const std::vector<Item>& items, int x)
            {
                int y = 12;
                for (const auto& it : items)
                {
                    if (it.kind == 0) { y += 4; headings.push_back ({ juce::String (it.label), x, y }); y += 20; continue; }
                    std::unique_ptr<juce::Component> c;
                    if (it.kind == 2) c = std::make_unique<sk::ui::ToggleRow> (p, it.param, it.label);
                    else
                    {
                        auto r = std::make_unique<sk::ui::Row> (p, it.param, it.label);
                        if (it.param == p.lfeParam()) lfe = r.get();
                        c = std::move (r);
                    }
                    c->setBounds (x, y, kColW, 22);
                    addAndMakeVisible (*c);
                    if (it.param == p.headphonesParam()) headphones = c.get();
                    rows.push_back (std::move (c));
                    y += 26;
                }
                hMax = juce::jmax (hMax, y);
            };
            build (left, 14);
            build (right, 14 + kColW + 16);
            setSize (14 + kColW * 2 + 16 + 14, hMax + 10);
            procRef = &p;
            update();
            sk::motion::decorateSliders (*this);
        }

        void paint (juce::Graphics& g) override
        {
            g.fillAll (skc::panel);
            g.setColour (skc::brass);
            g.setFont ((grimoire::on() ? grimoire::display (12.0f) : skc::title (10.0f)).withExtraKerningFactor (0.15f));
            for (const auto& h : headings)
                g.drawText (h.text, h.x, h.y, kColW, 16, juce::Justification::centredLeft, false);
        }

        // LFE send and headphones only matter for stereo / surround output (as in the old drawer)
        void update()
        {
            if (procRef == nullptr || lfe == nullptr || headphones == nullptr) return;
            const bool surround = procRef->getOutputMode() >= 2;
            static_cast<sk::ui::Row*> (lfe)->setDimmed (! surround, "5.1 / 7.1 only");
            headphones->setAlpha (surround ? 0.4f : 1.0f);
            headphones->setInterceptsMouseClicks (! surround, ! surround);
        }

    private:
        static constexpr int kColW = 280;
        struct Heading { juce::String text; int x, y; };
        std::vector<Heading> headings;
        std::vector<std::unique_ptr<juce::Component>> rows;
        juce::Component* lfe = nullptr;
        juce::Component* headphones = nullptr;
        sk::SkProcessorBase* procRef = nullptr;
    };

    // The preset section: the eyebrow, the two arrows and the name between two hairlines.
    // Arrows step through the presets (factory first, then yours); the name opens the full list.
    class PresetBar : public juce::Component, private juce::Timer
    {
    public:
        explicit PresetBar (sk::SkProcessorBase& p) : proc (p) { setMouseCursor (juce::MouseCursor::PointingHandCursor); startTimerHz (10); }
        ~PresetBar() override { stopTimer(); }

        void paint (juce::Graphics& g) override
        {
            const float W = (float) getWidth();
            g.setColour (col::muted); g.setFont (cinzel (8.0f, 0.21f));
            g.drawText ("INCANTATION", 0, 0, (int) W, 12, juce::Justification::centred, false);
            g.setColour (juce::Colour (0xff3b3323)); g.fillRect (0.0f, 17.0f, W, 1.0f); g.fillRect (0.0f, 51.0f, W, 1.0f);
            g.setColour (juce::Colour (0xff826230).withAlpha (0.08f)); g.fillRect (28.0f, 18.0f, W - 56.0f, 33.0f);
            const auto hot = juce::Colour (0xffefd584), dim = juce::Colour (0xff7b6946);
            g.setFont (cinzel (21.0f));
            g.setColour (hover == 1 ? hot : dim); g.drawText (juce::String::charToString (0x2039), 0, 17, 28, 35, juce::Justification::centred, false);
            g.setColour (hover == 3 ? hot : dim); g.drawText (juce::String::charToString (0x203a), (int) W - 28, 17, 28, 35, juce::Justification::centred, false);
            const int idx = juce::jmax (0, proc.getPresetIndex());
            g.setColour (juce::Colour (0xff685a3e)); g.setFont (sans (9.0f));
            g.drawText (juce::String (idx + 1).paddedLeft ('0', 2), 36, 17, 60, 35, juce::Justification::centredLeft, false);
            g.setColour (hover == 2 ? hot : juce::Colour (0xffd4c294)); g.setFont (cinzel (13.0f, 0.07f));
            const auto name = proc.getPresetIndex() < 0 ? juce::String ("Custom") : proc.presetName (idx);
            g.drawText (name + (proc.presetIsEdited() ? " *" : ""), 28, 17, (int) W - 56, 35, juce::Justification::centred, false);
        }

        void mouseMove (const juce::MouseEvent& e) override { setHover (zone (e.position)); }
        void mouseExit (const juce::MouseEvent&) override { setHover (0); }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (! getLocalBounds().contains (e.getPosition())) return;
            const int n = proc.numPresets(), z = zone (e.position);
            if (n <= 0) return;
            const int cur = juce::jmax (0, proc.getPresetIndex());
            if (z == 1) proc.applyPreset ((cur + n - 1) % n);
            else if (z == 3) proc.applyPreset ((cur + 1) % n);
            else if (z == 2) openMenu();
            repaint();
        }

    private:
        int zone (juce::Point<float> p) const { return p.y < 17.0f ? 0 : (p.x < 28.0f ? 1 : (p.x > (float) getWidth() - 28.0f ? 3 : 2)); }
        void setHover (int z) { if (z != hover) { hover = z; repaint(); } }
        void timerCallback() override { const int i = proc.getPresetIndex(); const bool ed = proc.presetIsEdited(); if (i != lastIdx || ed != lastEdited) { lastIdx = i; lastEdited = ed; repaint(); } }

        void openMenu()
        {
            juce::PopupMenu m;
            const int nf = proc.numFactoryPresets(), cur = proc.getPresetIndex();
            for (int i = 0; i < proc.numPresets(); ++i)
            {
                if (i == nf && i < proc.numPresets()) m.addSeparator();
                m.addItem (i + 1, proc.presetName (i), true, i == cur);
            }
            m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth()),
                             [this] (int r) { if (r > 0) { proc.applyPreset (r - 1); repaint(); } });
        }

        sk::SkProcessorBase& proc;
        int hover = 0, lastIdx = -2;
        bool lastEdited = false;
    };

    // BOUND / DORMANT: the plugin's bypass (on = not bypassed), through a ParameterAttachment so host automation of
    // Bypass moves it too. `onChange (bound)` lets the window dim itself.
    class PowerButton : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit PowerButton (sk::SkProcessorBase& p)
        {
            setMouseCursor (juce::MouseCursor::PointingHandCursor);
            setTooltip ("Bypass. BOUND is the effect on; DORMANT passes your voice through untouched.");
            if (auto* prm = p.state->getParameter ("bypass"))
            {
                attachment = std::make_unique<juce::ParameterAttachment> (*prm, [this] (float v) { bound = v < 0.5f; repaint(); if (onChange) onChange (bound); }, nullptr);
                attachment->sendInitialUpdate();
            }
        }
        std::function<void (bool)> onChange;
        bool isBound() const { return bound; }

        void paint (juce::Graphics& g) override
        {
            const juce::Point<float> c (16.0f, (float) getHeight() * 0.5f);
            if (bound) glowDot (g, c, 14.0f, juce::Colour (0xffd89336), 0.35f);
            g.setColour (juce::Colour (0xff14130f)); g.fillEllipse (c.x - 9.0f, c.y - 9.0f, 18.0f, 18.0f);
            g.setColour (bound ? juce::Colour (0xff5e4b27) : juce::Colour (0xff332d20)); g.drawEllipse (c.x - 9.5f, c.y - 9.5f, 19.0f, 19.0f, 1.0f);
            g.setColour (bound ? juce::Colour (0xffe3b356) : juce::Colour (0xff342f25)); g.fillEllipse (c.x - 4.5f, c.y - 4.5f, 9.0f, 9.0f);
            g.setColour (bound ? juce::Colour (0xffa69261) : juce::Colour (0xff655b48)); g.setFont (cinzel (8.0f, 0.15f));
            g.drawText (bound ? "BOUND" : "DORMANT", 34, 0, 80, getHeight(), juce::Justification::centredLeft, false);
        }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (attachment != nullptr && getLocalBounds().contains (e.getPosition()))
                attachment->setValueAsCompleteGesture (bound ? 1.0f : 0.0f);   // bound -> bypassed, and back
        }

    private:
        bool bound = true;
        std::unique_ptr<juce::ParameterAttachment> attachment;
    };

    // Over the body and the footer: when the plugin is bypassed everything there fades back (the export: saturate .25,
    // brightness .52, 0.5 s). A flat dark veil stands in for the filter. It takes no clicks.
    class Veil : public juce::Component, private juce::Timer
    {
    public:
        Veil() { setInterceptsMouseClicks (false, false); }
        void setAsleep (bool a) { target = a ? 0.52f : 0.0f; startTimerHz (30); }
        void paint (juce::Graphics& g) override { if (alpha > 0.002f) { g.setColour (juce::Colour (0xff0b0b09).withAlpha (alpha)); g.fillAll(); } }
    private:
        void timerCallback() override
        {
            const float step = 0.52f / 15.0f;   // 0.5 s at 30 Hz
            alpha = alpha < target ? juce::jmin (target, alpha + step) : juce::jmax (target, alpha - step);
            repaint();
            if (alpha == target) stopTimer();
        }
        float alpha = 0.0f, target = 0.0f;
    };

    // OUTPUT in the footer: the Output setting (changes from the gear panel or automation show at once).
    class OutputBox : public juce::Component, private juce::Timer
    {
    public:
        explicit OutputBox (sk::SkProcessorBase& p) : proc (p) { setInterceptsMouseClicks (false, false); startTimerHz (10); }
        ~OutputBox() override { stopTimer(); }
        void paint (juce::Graphics& g) override
        {
            g.setColour (juce::Colour (0xff332c20)); g.fillRect (0.0f, 26.0f, 1.0f, 34.0f);
            g.setColour (col::muted); g.setFont (cinzel (8.0f, 0.21f));
            g.drawText ("OUTPUT", 24, 27, 100, 11, juce::Justification::centredLeft, false);
            g.setColour (juce::Colour (0xffaf9e79)); g.setFont (cinzel (14.0f));
            g.drawText (skc::formatValue (proc.info (pOutput), proc.getParam (pOutput)), 24, 42, 130, 18, juce::Justification::centredLeft, false);
        }
    private:
        void timerCallback() override { const float v = proc.getParam (pOutput); if (v != last) { last = v; repaint(); } }
        sk::SkProcessorBase& proc;
        float last = -999.0f;
    };

    //==========================================================================
    // The window content, 1320 x 720. Layout numbers come from the export's CSS.
    class Content : public juce::Component
    {
    public:
        explicit Content (LiturgyProcessor& p)
            : proc (p),
              offering  ("Intone",      false, false, &p, pIntone),
              veil      ("Tuned Voice", false, false, &p, pLead),
              omen      ("Generated",   true,  false, &p, pSource),
              age       ("Robot",       false, false, &p, pRobot),
              awakening ("Awakening",   false, true,  &p, pAwakening),
              mix       ("Mix",         true,  true,  &p, pMix),
              chamber   ("Chamber",     false, false, &p, pChamber),
              presets (p), power (p), output (p),
              castAnew (juce::String::fromUTF8 ("\xe2\x9c\xa6  CAST ANEW"), "Draw new seeds for the made-up syllables of the Cant and the glitch."),
              rows (p), meter (p), wave (p)
        {
            addAndMakeVisible (altar);
            addAndMakeVisible (rows);
            addAndMakeVisible (meter);
            for (auto* k : { &offering, &veil, &omen, &age, &awakening, &mix, &chamber }) addAndMakeVisible (*k);
            addAndMakeVisible (wave);
            addAndMakeVisible (presets);
            addAndMakeVisible (power);
            addAndMakeVisible (gear);
            addAndMakeVisible (castAnew);
            addAndMakeVisible (output);
            addAndMakeVisible (veil2);   // last: it lies over everything below the top bar
            power.onChange = [this] (bool bound) { veil2.setAsleep (! bound); };
            gear.onClick = [this] { openGear(); };
            castAnew.onClick = [this] { proc.reroll(); };
            veil2.setAsleep (! power.isBound());
            setSize ((int) kW, (int) kH);
            setOpaque (true);
        }

        void resized() override
        {
            const float top = 92.0f, unit = (kW - 0.0f) / 3.12f;
            const float leftW = unit, midW = unit * 1.12f, rightX = leftW + midW;

            // left panel: 2 x 2 knobs, 28 px between rows, 12 between columns, under a heading 30 px
            const float cellW = (leftW - 68.0f - 12.0f) * 0.5f;
            const float gx0 = 34.0f + cellW * 0.5f, gx1 = 34.0f + cellW + 12.0f + cellW * 0.5f;
            const float gy0 = top + 36.0f + 28.0f + 18.0f + 30.0f, gy1 = gy0 + 130.0f + 28.0f;
            place (offering, gx0, gy0); place (veil, gx1, gy0);
            place (omen,     gx0, gy1); place (age,  gx1, gy1);

            altar.setBounds ((int) leftW, (int) top, (int) midW, (int) Altar::kH);
            const float my = top + 20.0f + 300.0f - 5.0f;
            place (awakening, leftW + midW * 0.5f - 75.0f, my);
            place (mix,       leftW + midW * 0.5f + 75.0f, my);

            // right panel: heading, three rows of 62 px, then a knob and the meter
            const float ry = top + 36.0f + 28.0f + 18.0f + 18.0f + 3.0f * 62.0f + 27.0f;
            place (chamber, rightX + 34.0f + 50.0f, ry);

            rows.setBounds ((int) (rightX + 34.0f), (int) (top + 36.0f + 28.0f + 18.0f + 18.0f), (int) (leftW - 68.0f), 3 * 62);
            meter.setBounds ((int) (rightX + 34.0f + 200.0f), (int) (ry + 52.0f), 120, 44);
            presets.setBounds ((int) (kW * 0.5f - 198.0f), 22, 396, 52);
            power.setBounds (1190, 30, 120, 32);
            gear.setBounds (1140, 34, 24, 24);
            veil2.setBounds (0, 92, (int) kW, (int) kH - 92);
            castAnew.setBounds (1003, (int) kH - 86 + 26, 125, 34);
            output.setBounds (1152, (int) kH - 86, 168, 86);
            wave.setBounds (38, (int) (kH - 86.0f + 16.0f), 550, 54);
        }

        void paint (juce::Graphics& g) override
        {
            const float unit = kW / 3.12f, leftW = unit, midW = unit * 1.12f, rightX = leftW + midW, top = 92.0f;

            // ground, a diagonal hairline and the soft centre glow
            g.fillAll (col::ground);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff593a16).withAlpha (0.12f), kW * 0.5f, kH * 0.35f,
                                                     juce::Colours::transparentBlack, kW * 0.5f + kW * 0.29f, kH * 0.35f, true));
            g.fillRect (getLocalBounds());
            g.setColour (juce::Colours::white.withAlpha (0.018f));
            g.drawLine (kW * 0.48f, 0.0f, kW * 0.5f, kH, 1.0f);

            // border and the two screws
            g.setColour (col::border); g.drawRect (getLocalBounds().toFloat(), 1.0f);
            for (auto p : { juce::Point<float> (16.0f, 16.0f), juce::Point<float> (kW - 16.0f, kH - 16.0f) })
            {
                g.setColour (juce::Colour (0xff17140e)); g.fillEllipse (p.x - 4.0f, p.y - 4.0f, 8.0f, 8.0f);
                g.setColour (juce::Colour (0xff68552f)); g.drawEllipse (p.x - 4.0f, p.y - 4.0f, 8.0f, 8.0f, 1.0f);
            }

            paintTopBar (g);

            // column dividers
            g.setColour (col::line);
            g.drawLine (leftW, top, leftW, kH - 86.0f, 1.0f);
            g.drawLine (rightX, top, rightX, kH - 86.0f, 1.0f);

            paintHeading (g, 34.0f, top + 36.0f, leftW - 68.0f, "I", "THE OFFERING", "YOUR VOICE");
            paintHeading (g, rightX + 34.0f, top + 36.0f, leftW - 68.0f, "II", "THE LITANY", "THE THREE VOICES");
            paintFooter (g);
        }

    private:
        static void place (juce::Component& c, float cx, float y) { c.setTopLeftPosition ((int) std::round (cx - c.getWidth() * 0.5f), (int) std::round (y)); }

        void paintTopBar (juce::Graphics& g)
        {
            g.setColour (juce::Colour (0xff080806).withAlpha (0.62f)); g.fillRect (0.0f, 0.0f, kW, 92.0f);
            g.setColour (col::lineHi); g.fillRect (0.0f, 91.0f, kW, 1.0f);

            // brand mark: a hexagon with a thin diagonal and the letter
            const juce::Rectangle<float> m (38.0f, 21.0f, 43.0f, 50.0f);
            juce::Path hex;
            auto pt = [&m] (float fx, float fy) { return juce::Point<float> (m.getX() + m.getWidth() * fx, m.getY() + m.getHeight() * fy); };
            hex.startNewSubPath (pt (0.5f, 0.0f)); hex.lineTo (pt (1.0f, 0.2f)); hex.lineTo (pt (0.89f, 0.79f));
            hex.lineTo (pt (0.5f, 1.0f)); hex.lineTo (pt (0.11f, 0.79f)); hex.lineTo (pt (0.0f, 0.2f)); hex.closeSubPath();
            g.setColour (juce::Colour (0xff15130e)); g.fillPath (hex);
            g.setColour (juce::Colour (0xff6a542b)); g.strokePath (hex, juce::PathStrokeType (1.0f));
            g.setColour (juce::Colour (0xff685229));
            g.drawLine (juce::Line<float> (polar (m.getCentre(), 16.5f, juce::degreesToRadians (34.0f)), polar (m.getCentre(), -16.5f, juce::degreesToRadians (34.0f))), 1.0f);
            g.setColour (col::gold); g.setFont (cinzel (19.0f));
            g.drawText ("L", m, juce::Justification::centred, false);

            g.setColour (col::title); g.setFont (cinzel (20.0f, 0.28f));
            g.drawText ("LITURGY", 95, 30, 260, 22, juce::Justification::centredLeft, false);
            g.setColour (col::muted); g.setFont (cinzel (8.0f, 0.21f));
            g.drawText ("A COLD MACHINE VOICE", 95, 55, 260, 12, juce::Justification::centredLeft, false);

        }

        // a numbered diamond and two lines of text, with a hairline under
        static void paintHeading (juce::Graphics& g, float x, float y, float w, const char* numeral, const char* title, const char* sub)
        {
            juce::Path d; d.addRectangle (-9.9f, -9.9f, 19.8f, 19.8f);   // 28 px diagonal
            d.applyTransform (juce::AffineTransform::rotation (kPi * 0.25f).translated (x + 14.0f, y + 14.0f));
            g.setColour (juce::Colour (0xff56462a)); g.strokePath (d, juce::PathStrokeType (1.0f));
            g.setColour (juce::Colour (0xffa38345)); g.setFont (cinzel (10.0f));
            g.drawText (numeral, juce::Rectangle<float> (x, y, 28.0f, 28.0f), juce::Justification::centred, false);
            g.setColour (juce::Colour (0xffbfa978)); g.setFont (cinzel (11.0f, 0.16f));
            g.drawText (title, (int) x + 41, (int) y + 1, 260, 14, juce::Justification::centredLeft, false);
            g.setColour (col::muted); g.setFont (cinzel (8.0f, 0.21f));
            g.drawText (sub, (int) x + 41, (int) y + 17, 260, 11, juce::Justification::centredLeft, false);
            g.setColour (juce::Colour (0xff322c20)); g.fillRect (x, y + 28.0f + 18.0f, w, 1.0f);
        }

        void paintFooter (juce::Graphics& g)
        {
            const float y = kH - 86.0f;
            g.setColour (juce::Colour (0xff070806).withAlpha (0.64f)); g.fillRect (0.0f, y, kW, 86.0f);
            g.setColour (col::lineFoot); g.fillRect (0.0f, y, kW, 1.0f);

            g.setColour (juce::Colour (0xff625945)); g.setFont (cinzel (10.0f));
            g.drawText (juce::String::fromUTF8 ("\xe2\x80\x9c" "What is given returns transformed." "\xe2\x80\x9d"), 612, (int) y, 367, 86, juce::Justification::centred, false);

        }

        void openGear()
        {
            juce::CallOutBox::launchAsynchronously (std::make_unique<GearPanel> (proc), gear.getBounds(), this);
        }

        LiturgyProcessor& proc;
        Altar altar;
        Knob offering, veil, omen, age, awakening, mix, chamber;
        PresetBar presets;
        PowerButton power;
        GearButton gear;
        OutputBox output;
        FlatButton castAnew;
        Rows rows;
        Meter meter;
        WaveBox wave;
        Veil veil2;
    };

    //==========================================================================
    // The editor window: the 1320 x 720 content scaled to fit, aspect fixed. Its width is 900 x the remembered
    // scale, the same footprint as the wide Hand it replaces, so a saved window size carries over.
    class Window : public juce::AudioProcessorEditor
    {
    public:
        explicit Window (LiturgyProcessor& p) : juce::AudioProcessorEditor (&p), proc (p), content (p)
        {
            addAndMakeVisible (content);
            setResizable (true, true);
            setResizeLimits ((int) (900 * 0.7f), (int) (900 * 0.7f * kH / kW), (int) (900 * 2.5f), (int) (900 * 2.5f * kH / kW));
            if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) kW / (double) kH);
            const float sc = juce::jlimit (0.7f, 2.5f, p.uiScale);
            setSize (juce::roundToInt (900.0f * sc), juce::roundToInt (900.0f * sc * kH / kW));
            ready = true;
        }

        void resized() override
        {
            content.setTransform (juce::AffineTransform::scale ((float) getWidth() / kW));
            if (ready) proc.uiScale = (float) getWidth() / 900.0f;
        }

    private:
        LiturgyProcessor& proc;
        Content content;
        bool ready = false;
    };
}
