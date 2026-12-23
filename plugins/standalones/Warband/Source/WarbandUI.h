#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>
#include <cstring>
#include "WarbandParams.h"
#include "WarbandProcessor.h"
#include "Grimoire.h"
#include "SkText.h"
#include "SkMotion.h"
#include "SummonerKit/SkTactile.h"
#include "SummonerKit/SkAnim.h"
#include "SummonerKit/SkSigilUI.h"

#if __has_include ("BinaryData.h")
 #include "BinaryData.h"
 #define WB_HAS_CINZEL 1
#else
 #define WB_HAS_CINZEL 0
#endif

// Palette. Classic: the War Table (dark leather, brass, parchment text).
// Grimoire: the Audio Summoner soot / bone / ember look. Switched at run
// time by wt::applyStyle().
namespace wt
{
    inline juce::Colour bg, panel, mapBg, border, line, text, dim, brass, steel, rust;
    inline juce::Colour tree, spark, alert, menuBg, menuHi;
    inline juce::Colour edge, gold, ink, voice;   // edge: control outlines and slider tracks; gold: slider fill; ink: text on an ember fill; voice: the "Voice" dot on the map

    // The Light skin (GRIMOIRE_LIGHT, parchment): raised buttons, outlined sliders, paper grain and a double rule. Never true elsewhere.
    inline bool light()
    {
       #ifdef GRIMOIRE_LIGHT
        return ! grimoire::slate();
       #else
        return false;
       #endif
    }

    inline void applyStyle()
    {
       #ifdef GRIMOIRE_LIGHT
        if (! grimoire::slate())
        {
            // Light skin: parchment, dark ink, darkened accents (Grimoire.h, GRIMOIRE_LIGHT)
            namespace gc = grimoire::col;
            bg = gc::bg; panel = gc::bg2; mapBg = juce::Colour (0xffe7dcc2); border = gc::line;
            line = juce::Colour (0xffb9a780); text = gc::fg; dim = gc::muted; brass = gc::ember;
            steel = juce::Colour (0xff3d6580); rust = juce::Colour (0xffa83a2a); tree = juce::Colour (0xffa9b48a);
            spark = juce::Colour (0xff946a12); alert = gc::emberHi; menuBg = gc::bg2; menuHi = juce::Colour (0xffeadbb8);
            edge = juce::Colour (0xff8c7a58); gold = juce::Colour (0xffb98c2e); ink = gc::ink; voice = gc::ember;
            dim = juce::Colour (0xff5c4c38);   // a little darker than the shared muted brown: labels are small
        }
        else
       #endif
        if (grimoire::on())
        {
            namespace gc = grimoire::col;
            bg = gc::bg; panel = gc::bg2; mapBg = juce::Colour (0xff170f10); border = gc::line;
            line = juce::Colour (0xff4a3832); text = gc::fg; dim = gc::muted; brass = gc::ember;
            steel = gc::bone; rust = juce::Colour (0xffc0503f); tree = juce::Colour (0xff4a2e24);
            spark = juce::Colour (0xfff7e3c0); alert = gc::emberHi; menuBg = gc::bg2; menuHi = juce::Colour (0xff3a2219);
            edge = border; gold = brass; ink = gc::ink; voice = text;
        }
        else
        {
            bg = juce::Colour (0xff15120e); panel = juce::Colour (0xff1d1914); mapBg = juce::Colour (0xff241e15);
            border = juce::Colour (0xff3a3124); line = juce::Colour (0xff4a3f2e); text = juce::Colour (0xffe6dcc6);
            dim = juce::Colour (0xff9b8f78); brass = juce::Colour (0xffc8a15a); steel = juce::Colour (0xff8fa7b8);
            rust = juce::Colour (0xffc47a4a); tree = juce::Colour (0xff4a5634); spark = juce::Colour (0xfffff1c8);
            alert = juce::Colour (0xffd9773f); menuBg = juce::Colour (0xff1d1914); menuHi = juce::Colour (0xff4a3a22);
            edge = border; gold = brass; ink = bg; voice = text;
        }
    }

    inline juce::Font sans (float height, bool bold = false)
    {
        if (grimoire::on())
            return grimoire::body (height + 2.0f, bold);
        const juce::FontOptions opts (height * sk::kTextScale);
        const juce::Font f (opts);
        return bold ? f.boldened() : f;
    }

    // Cinzel (bundled, SIL Open Font License) for titles; falls back to a bold serif.
    inline juce::Font title (float height)
    {
        if (grimoire::on())
            return grimoire::display (height * 1.15f);
       #if WB_HAS_CINZEL
        static const juce::Typeface::Ptr face = juce::Typeface::createSystemTypefaceFor (BinaryData::CinzelBold_ttf,
                                                                                        (size_t) BinaryData::CinzelBold_ttfSize);
        if (face != nullptr)
            return juce::Font (juce::FontOptions (face).withHeight (height * sk::kTextScale));
       #endif
        const juce::FontOptions opts ("Georgia", height * sk::kTextScale, juce::Font::bold);
        return juce::Font (opts);
    }

    // 2.0: each recruit's colour (its shield on the muster roll and its soldiers on the map); deeper on the Light skin's parchment.
    inline juce::Colour recruit (int k)
    {
        static const juce::uint32 dark[8]  = { 0xffd9622e, 0xffded0b6, 0xff7092b0, 0xff809856, 0xffc9a042, 0xffb03a34, 0xff9270aa, 0xff4e928a };
        static const juce::uint32 lightC[8] = { 0xffc0501e, 0xff7a6a50, 0xff3d6580, 0xff5a7032, 0xff946a12, 0xff9a2a24, 0xff6a4a86, 0xff2e6e66 };
        k = juce::jlimit (0, 7, k);
        return juce::Colour (light() ? lightC[k] : dark[k]);
    }

    // Single-line text that squeezes horizontally (down to 80%) instead of being cut off in a fixed box.
    inline void fitText (juce::Graphics& g, const juce::String& t, juce::Rectangle<float> r, juce::Justification j)
    {
        g.drawFittedText (t, r.toNearestInt(), j, 1, 0.8f);
    }
    inline void fitText (juce::Graphics& g, const juce::String& t, int x, int y, int w, int h, juce::Justification j)
    {
        g.drawFittedText (t, x, y, w, h, j, 1, 0.8f);
    }

    // Gilt corners: small L-brackets with a diamond on each arm, at the four corners of a box (the wide Hand's frame, drawn here for Warband).
    inline void corners (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c, float len = 14.0f, float th = 1.5f)
    {
        g.setColour (c);
        const float x0 = r.getX(), y0 = r.getY(), x1 = r.getRight(), y1 = r.getBottom();
        g.fillRect (x0, y0, len, th);            g.fillRect (x0, y0, th, len);
        g.fillRect (x1 - len, y0, len, th);      g.fillRect (x1 - th, y0, th, len);
        g.fillRect (x0, y1 - th, len, th);       g.fillRect (x0, y1 - len, th, len);
        g.fillRect (x1 - len, y1 - th, len, th); g.fillRect (x1 - th, y1 - len, th, len);
        auto diamond = [&] (float cx, float cy)
        {
            juce::Path d;
            d.addQuadrilateral (cx, cy - 2.5f, cx + 2.5f, cy, cx, cy + 2.5f, cx - 2.5f, cy);
            g.fillPath (d);
        };
        diamond (x0 + len + 5.0f, y0 + th * 0.5f); diamond (x1 - len - 5.0f, y0 + th * 0.5f);
        diamond (x0 + len + 5.0f, y1 - th * 0.5f); diamond (x1 - len - 5.0f, y1 - th * 0.5f);
    }

    // Light skin: a raised key (soft shadow under it, a lit top edge, ember when on). `r` is the key's own rectangle.
    inline void raised (juce::Graphics& g, juce::Rectangle<float> r, float radius, bool on, bool over, bool down)
    {
        if (down) r = r.translated (0.0f, 1.0f);
        g.setColour (juce::Colours::black.withAlpha (down ? 0.05f : 0.12f));
        g.fillRoundedRectangle (r.translated (0.0f, 1.6f), radius);
        const auto top = on ? brass.brighter (over ? 0.25f : 0.12f) : panel.brighter (over ? 0.0f : 0.0f);
        const auto bot = on ? brass.darker (0.12f) : juce::Colour (0xffeee5cf);
        g.setGradientFill (juce::ColourGradient (top, 0.0f, r.getY(), bot, 0.0f, r.getBottom(), false));
        g.fillRoundedRectangle (r, radius);
        g.setColour (on ? brass.darker (0.35f) : (over ? brass : edge));
        g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
    }

    // Light skin: fine paper grain, tiled over the window
    inline const juce::Image& grain()
    {
        static const juce::Image img = []
        {
            juce::Image im (juce::Image::ARGB, 192, 192, true);
            juce::Random rnd (7);
            for (int y = 0; y < 192; ++y)
                for (int x = 0; x < 192; ++x)
                {
                    const float n = rnd.nextFloat();
                    if (n < 0.28f)      im.setPixelAt (x, y, juce::Colour (0xff6b5440).withAlpha (0.015f + 0.05f * rnd.nextFloat()));
                    else if (n > 0.93f) im.setPixelAt (x, y, juce::Colours::white.withAlpha (0.10f * rnd.nextFloat()));
                }
            return im;
        }();
        return img;
    }

    inline juce::String formatValue (int idx, double v)
    {
        const auto& p = wb::paramInfo (idx);
        if (p.kind == 1) return v > 0.5 ? "On" : "Off";
        if (p.kind == 2) return wb::kShapeNames[juce::jlimit (0, 5, (int) std::round (v))];

        juce::String s (v, p.decimals);
        if (idx == wb::pLevel || idx == wb::pVoiceSize)
            if (v > 0.04) s = "+" + s;

        if (p.unit[0] == 0) return s;
        if (std::strcmp (p.unit, "cents") == 0) return s + " ct";
        return s + (p.unit[0] == '%' ? " %" : juce::String (" ") + p.unit);
    }
}

//==============================================================================
class WtLookAndFeel : public juce::LookAndFeel_V4
{
public:
    WtLookAndFeel() { refresh(); }

    void refresh()
    {
        setColour (juce::PopupMenu::backgroundColourId, wt::menuBg);
        setColour (juce::TooltipWindow::backgroundColourId, wt::menuBg);
        setColour (juce::TooltipWindow::textColourId, wt::text);
        setColour (juce::TooltipWindow::outlineColourId, wt::brass.withAlpha (0.6f));
        setColour (juce::PopupMenu::textColourId, wt::text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, wt::menuHi);
        setColour (juce::PopupMenu::highlightedTextColourId, grimoire::slate() ? juce::Colours::white : wt::text);
        setColour (juce::PopupMenu::headerTextColourId, wt::brass);
        // the save / delete preset dialogs
        setColour (juce::AlertWindow::backgroundColourId, wt::panel);
        setColour (juce::AlertWindow::textColourId, wt::text);
        setColour (juce::AlertWindow::outlineColourId, wt::brass);
        setColour (juce::TextEditor::backgroundColourId, wt::bg);
        setColour (juce::TextEditor::textColourId, wt::text);
        setColour (juce::TextEditor::outlineColourId, wt::border);
        setColour (juce::TextEditor::focusedOutlineColourId, wt::brass);
        setColour (juce::TextEditor::highlightColourId, wt::brass.withAlpha (0.35f));
        setColour (juce::CaretComponent::caretColourId, wt::brass);
        setColour (juce::TextButton::buttonColourId, wt::panel);
        setColour (juce::TextButton::textColourOffId, wt::text);
    }

    juce::Font getPopupMenuFont() override { return wt::sans (13.0f); }
    juce::Font getAlertWindowTitleFont() override { return wt::title (15.0f); }
    juce::Font getAlertWindowMessageFont() override { return wt::sans (12.5f); }
    juce::Font getAlertWindowFont() override { return wt::sans (12.5f); }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float sliderPos, float minPos, float,
                           juce::Slider::SliderStyle, juce::Slider& s) override
    {
        const float cy = (float) y + (float) h * 0.5f;
        const float x0 = minPos, x1 = (float) (x + w);
        juce::ignoreUnused (x1);
        {
            // glides to a new value, glows under the mouse, rings when it moved by itself (SkMotion.h)
            const auto mo = sk::motion::animate (s, sliderPos, 0.3f);
            sliderPos = mo.v;
            sk::motion::drawHalo (g, { sliderPos, cy }, 7.0f, wt::brass, mo.hot, mo.flash);
        }

        // ten detents: the one the thumb crosses flashes and the thumb gives a small bump (SkTactile.h)
        auto& tac = sk::tactile::of (s);
        tac.detents ((float) s.valueToProportionOfLength (s.getValue()), s.isMouseButtonDown());
        const float lift = tac.bump * 2.2f;

        if (wt::light())
        {
            // an outlined track with a gold fill and a cream diamond (no tick marks)
            const juce::Rectangle<float> track ((float) x, cy - 3.5f, (float) w, 7.0f);
            g.setColour (wt::panel.brighter (0.05f));
            g.fillRoundedRectangle (track, 3.5f);
            if (sliderPos - x0 > 0.5f)
            {
                g.setColour (s.isMouseOverOrDragging() ? wt::gold.brighter (0.15f) : wt::gold);
                g.fillRoundedRectangle (track.withRight (juce::jmax (track.getX() + 7.0f, sliderPos)).reduced (1.0f), 2.5f);
            }
            g.setColour (wt::edge);
            g.drawRoundedRectangle (track.reduced (0.5f), 3.5f, 1.0f);
            const float tx = sliderPos, ty = cy - lift, r = juce::jmin (8.0f, juce::jmax (3.0f, (float) h * 0.5f - 1.0f) - lift);   // (kept inside the slider's height, or it is cut off while moving)
            juce::Path d;
            d.addQuadrilateral (tx, ty - r, tx + r, ty, tx, ty + r, tx - r, ty);
            g.setColour (juce::Colours::black.withAlpha (0.14f));
            g.fillPath (d, juce::AffineTransform::translation (0.0f, 1.5f));
            g.setColour (wt::bg.brighter (0.3f));
            g.fillPath (d);
            g.setColour (wt::text);
            g.strokePath (d, juce::PathStrokeType (1.2f));
            return;
        }
        sk::tactile::drawDetents (g, tac, (float) x, (float) (x + w), cy, wt::dim, wt::brass.brighter (0.3f));

        g.setColour (wt::border);
        g.fillRoundedRectangle ((float) x, cy - 2.0f, (float) w, 4.0f, 2.0f);

        g.setColour (s.isMouseOverOrDragging() ? wt::brass.brighter (0.2f) : wt::brass);
        g.fillRoundedRectangle (x0, cy - 2.0f, juce::jmax (0.0f, sliderPos - x0), 4.0f, 2.0f);

        // notch at the default value (double-click returns there)
        if (s.isDoubleClickReturnEnabled())
        {
            const float dx = (float) s.getPositionOfValue (s.getDoubleClickReturnValue());
            g.setColour (wt::dim.withAlpha (0.9f));
            g.fillRect (juce::Rectangle<float> (dx - 0.75f, cy - 6.5f, 1.5f, 3.5f));
            g.fillRect (juce::Rectangle<float> (dx - 0.75f, cy + 3.0f, 1.5f, 3.5f));
        }

        g.setColour (wt::text);
        {
            const float tx = sliderPos, ty = cy - lift, r = juce::jmin (7.5f, juce::jmax (3.0f, (float) h * 0.5f - 1.0f) - lift);   // a diamond, as on the wide Hand's sliders
            juce::Path d;
            d.addQuadrilateral (tx, ty - r, tx + r, ty, tx, ty + r, tx - r, ty);
            g.fillPath (d);
        }
    }

    int getSliderThumbRadius (juce::Slider&) override { return wt::light() ? 9 : 8; }   // (room for the diamond at the ends of the track)
};

//==============================================================================
// One labelled slider row: label, brass track, value.
class WtRow : public juce::Component, public juce::SettableTooltipClient
{
public:
    WtRow (juce::AudioProcessorValueTreeState& apvts, int paramIndex, const juce::String& labelText)
        : state (apvts), idx (paramIndex), label (labelText)
    {
        setTooltip (wb::help (paramIndex));
        slider.setTooltip (getTooltip());
        slider.setTitle (wb::paramInfo (paramIndex).name);   // screen readers
        slider.setSliderStyle (juce::Slider::LinearHorizontal);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slider.onValueChange = [this] { repaint(); };
        addAndMakeVisible (slider);

        attachment = std::make_unique<juce::SliderParameterAttachment> (*state.getParameter (wb::paramInfo (paramIndex).id), slider, nullptr);
        slider.setDoubleClickReturnValue (true, wb::paramInfo (paramIndex).def);
        sk::motion::SliderFeel::attach (slider);   // shift = fine
    }

    // click the value to type it
    void mouseMove (const juce::MouseEvent& e) override
    {
        setMouseCursor (! dimmed && e.x >= getWidth() - valueW ? juce::MouseCursor::IBeamCursor : juce::MouseCursor::NormalCursor);
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! dimmed && e.x >= getWidth() - valueW && e.mouseWasClicked())
            {
            // a typed value is a change from the window, so Undo knows it
            state.getParameter (wb::paramInfo (idx).id)->beginChangeGesture();
            state.getParameter (wb::paramInfo (idx).id)->endChangeGesture();
            sk::motion::typeValue (*this, slider, label, [this] (double v) { return juce::String (v, wb::paramInfo (idx).decimals); });
        }
    }

    void resized() override
    {
        slider.setBounds (labelW, 0, getWidth() - labelW - valueW - 6 - reserveW, getHeight());
    }

    // Leaves room between the slider and the value for small buttons (solo, mute).
    void setReserve (int w) { reserveW = w; resized(); }
    static constexpr int valueWidth() { return valueW; }

    void setLabel (const juce::String& text) { if (text != label) { label = text; repaint(); } }
    void setLabelWidth (int w) { labelW = w; resized(); repaint(); }

    // Dims the row and shows why it has no effect right now.
    void setDimmed (bool shouldDim, const juce::String& why = {})
    {
        if (shouldDim != dimmed || why != note)
        {
            dimmed = shouldDim;
            note = why;
            setAlpha (dimmed ? grimoire::dimmed (0.4f) : 1.0f);
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        g.setFont (wt::sans (11.5f));
        g.setColour (wt::dim);
        wt::fitText (g, label, 0, 0, labelW - 6, getHeight(), juce::Justification::centredLeft);

        g.setColour (wt::text);
        g.setFont (wt::sans (11.5f, true));
        if (dimmed && note.isNotEmpty())
        {
            g.setFont (wt::sans (10.5f));
            g.drawFittedText (note, getWidth() - valueW - 20, 0, valueW + 20, getHeight(), juce::Justification::centredRight, 1, 0.7f);
        }
        else
        {
            wt::fitText (g, wt::formatValue (idx, slider.getValue()), getWidth() - valueW, 0, valueW, getHeight(),
                        juce::Justification::centredRight);
        }
    }

    juce::Slider slider;

private:
    static constexpr int valueW = 58;
    juce::AudioProcessorValueTreeState& state;
    int labelW = 96, reserveW = 0;
    int idx;
    juce::String label, note;
    bool dimmed = false;
    std::unique_ptr<juce::SliderParameterAttachment> attachment;
};

//==============================================================================
// A very small letter button on a bool parameter (S = solo, M = mute), placed beside a slider.
class WtMiniToggle : public juce::Button
{
public:
    WtMiniToggle (juce::AudioProcessorValueTreeState& state, int paramIndex, const juce::String& letter, bool isMute)
        : juce::Button (letter), mute (isMute)
    {
        setTitle (wb::paramInfo (paramIndex).name);
        setTooltip (wb::help (paramIndex));
        setClickingTogglesState (true);
        attachment = std::make_unique<juce::ButtonParameterAttachment> (*state.getParameter (wb::paramInfo (paramIndex).id), *this, nullptr);
    }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto b = getLocalBounds().toFloat().reduced (0.5f);
        const bool on = getToggleState();
        const auto c = mute ? wt::alert : wt::brass;
        if (wt::light())
        {
            wt::raised (g, b, 4.0f, on, over, down);
            g.setColour (on ? wt::ink : wt::text);
            g.setFont (wt::sans (10.0f, true));
            wt::fitText (g, getButtonText(), b, juce::Justification::centred);
            return;
        }
        g.setColour (on ? c.withAlpha (0.35f) : (down ? wt::brass.withAlpha (0.2f) : wt::panel));
        g.fillRoundedRectangle (b, 3.0f);
        g.setColour (on ? c : (over ? wt::dim : wt::border));
        g.drawRoundedRectangle (b, 3.0f, 1.0f);
        g.setColour (on ? c : wt::dim);
        g.setFont (wt::sans (10.0f, true));
        wt::fitText (g, getButtonText(), b, juce::Justification::centred);
    }

private:
    bool mute;
    std::unique_ptr<juce::ButtonParameterAttachment> attachment;
};

//==============================================================================
// Label plus a small pill switch (Chant Timing).
class WtToggleRow : public juce::Component, public juce::SettableTooltipClient
{
public:
    WtToggleRow (juce::AudioProcessorValueTreeState& state, const char* paramId, const juce::String& labelText)
        : label (labelText)
    {
        if (const int pi = wb::indexOf (paramId); pi >= 0) { setTooltip (wb::help (pi)); button.setTooltip (getTooltip()); }
        button.setTitle (labelText);
        button.setClickingTogglesState (true);
        addAndMakeVisible (button);
        attachment = std::make_unique<juce::ButtonParameterAttachment> (*state.getParameter (paramId), button, nullptr);
        button.onStateChange = [this] { repaint(); };
    }

    void resized() override { button.setBounds (getWidth() - 46, (getHeight() - 18) / 2, 46, 18); }

    void paint (juce::Graphics& g) override
    {
        g.setFont (wt::sans (11.5f));
        g.setColour (wt::dim);
        wt::fitText (g, label, 0, 0, getWidth() - 60, getHeight(), juce::Justification::centredLeft);
    }

private:
    struct Pill : public juce::Button
    {
        Pill() : juce::Button ("pill") {}
        void paintButton (juce::Graphics& g, bool over, bool) override
        {
            const auto b = getLocalBounds().toFloat().reduced (0.5f);
            const bool on = getToggleState();
            if (seen && on != wasOn) ring.fire();   // toggle snap (SkAnim.h)
            wasOn = on; seen = true;
            pos.to (on ? 1.0f : 0.0f);
            g.setColour (wt::light() ? (on ? wt::brass : wt::panel.brighter (0.05f)) : (on ? wt::brass.withAlpha (0.35f) : wt::panel));
            g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
            g.setColour (wt::light() ? (on ? wt::brass.darker (0.35f) : wt::edge) : (on ? wt::brass : (over ? wt::dim : wt::border)));
            g.drawRoundedRectangle (b, b.getHeight() * 0.5f, 1.0f);
            const float d = b.getHeight() - 6.0f;
            const float kx = b.getX() + 3.0f + (b.getWidth() - 6.0f - d) * pos.get();
            if (ring.get() > 0.01f)
            {
                const float rr = d * 0.5f + (1.0f - ring.get()) * 9.0f * sk::anim::k();
                g.setColour (wt::brass.withAlpha (0.6f * ring.get()));
                g.drawEllipse (kx + d * 0.5f - rr, b.getCentreY() - rr, rr * 2.0f, rr * 2.0f, 1.2f);
            }
            g.setColour (wt::light() ? (on ? wt::ink : wt::dim) : (on ? wt::brass : wt::dim));
            g.fillEllipse (kx, b.getY() + 3.0f, d, d);
        }
        sk::anim::Spring pos { *this };
        sk::anim::Pulse ring { *this, 0.55f };
        bool wasOn = false, seen = false;
    };

    juce::String label;
    Pill button;
    std::unique_ptr<juce::ButtonParameterAttachment> attachment;
};

//==============================================================================
// Six buttons for Timing Shape.
class WtShapeGrid : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit WtShapeGrid (juce::AudioProcessorValueTreeState& s) : state (s) { setTooltip (wb::help (wb::pShape)); }

    int current() const
    {
        return (int) std::round (state.getRawParameterValue (wb::kParams[wb::pShape].id)->load());
    }

    void setNote (const juce::String& text)
    {
        if (text != note)
        {
            note = text;
            setAlpha (note.isEmpty() ? 1.0f : grimoire::dimmed (0.45f));
            setInterceptsMouseClicks (note.isEmpty(), false);
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        const int sel = current();
        for (int i = 0; i < 6; ++i)
        {
            const auto r = cell (i).toFloat().reduced (2.0f);
            const bool on = i == sel;
            if (wt::light())
            {
                wt::raised (g, r, 5.0f, on, i == hover, false);
                g.setColour (on ? wt::ink : wt::text);
                g.setFont (wt::sans (10.5f, on));
                wt::fitText (g, wb::kShapeNames[i], r, juce::Justification::centred);
                continue;
            }
            g.setColour (on ? wt::brass : wt::panel);
            g.fillRoundedRectangle (r, 4.0f);
            g.setColour (on ? wt::brass : (i == hover ? wt::dim : wt::border));
            g.drawRoundedRectangle (r, 4.0f, 1.0f);
            g.setColour (on ? wt::bg : wt::dim);
            g.setFont (wt::sans (10.5f, on));
            wt::fitText (g, wb::kShapeNames[i], r, juce::Justification::centred);
        }

        if (note.isNotEmpty())
        {
            const auto b = getLocalBounds().toFloat().reduced (30.0f, 13.0f);
            g.setColour (wt::bg.withAlpha (0.92f));
            g.fillRoundedRectangle (b, 4.0f);
            g.setColour (wt::text);
            g.setFont (wt::sans (11.0f, true));
            g.drawFittedText (note, b.toNearestInt(), juce::Justification::centred, 1, 0.7f);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override { setHover (indexAt (e.getPosition())); }
    void mouseExit (const juce::MouseEvent&) override { setHover (-1); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int i = indexAt (e.getPosition());
        if (i < 0) return;
        if (auto* p = state.getParameter (wb::kParams[wb::pShape].id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 ((float) i));
            p->endChangeGesture();
        }
        repaint();
    }

private:
    juce::Rectangle<int> cell (int i) const
    {
        const int w = getWidth() / 3, h = getHeight() / 2;
        return { (i % 3) * w, (i / 3) * h, w, h };
    }

    int indexAt (juce::Point<int> p) const
    {
        for (int i = 0; i < 6; ++i)
            if (cell (i).contains (p)) return i;
        return -1;
    }

    void setHover (int i) { if (i != hover) { hover = i; repaint(); } }

    juce::AudioProcessorValueTreeState& state;
    int hover = -1;
    juce::String note;
};

//==============================================================================
// Preset selector: arrows and a name that opens a menu (factory presets, your
// own presets, and save / delete).
class WtPresetBar : public juce::Component
{
public:
    explicit WtPresetBar (WarbandAudioProcessor& p) : proc (p) {}
    std::function<void (int)> onSelect;

    void setState (int newIndex, bool isEdited)
    {
        if (newIndex != index || isEdited != edited) { index = newIndex; edited = isEdited; repaint(); }
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        const auto left = b.withWidth (30.0f).reduced (0.5f);
        const auto right = b.withTrimmedLeft (b.getWidth() - 30.0f).reduced (0.5f);
        const auto mid = b.withTrimmedLeft (38.0f).withTrimmedRight (38.0f).reduced (0.5f);

        if (wt::light())
        {
            // arrows raised in cream, the name on an ember key (like the mock-up's preset)
            wt::raised (g, left, 6.0f, false, false, false);
            wt::raised (g, right, 6.0f, false, false, false);
            wt::raised (g, mid, 6.0f, true, false, false);
            g.setColour (wt::text);
            juce::Path l, r;
            l.addTriangle (left.getCentreX() + 4, left.getCentreY() - 5, left.getCentreX() + 4, left.getCentreY() + 5, left.getCentreX() - 4, left.getCentreY());
            r.addTriangle (right.getCentreX() - 4, right.getCentreY() - 5, right.getCentreX() - 4, right.getCentreY() + 5, right.getCentreX() + 4, right.getCentreY());
            g.fillPath (l); g.fillPath (r);
            g.setColour (wt::ink);
            juce::Path d;
            d.addTriangle (mid.getRight() - 18, mid.getCentreY() - 3, mid.getRight() - 8, mid.getCentreY() - 3, mid.getRight() - 13, mid.getCentreY() + 3);
            g.fillPath (d);
            juce::String nm = juce::isPositiveAndBelow (index, proc.numPresets()) ? proc.presetName (index) : juce::String ("Custom");
            if (edited) nm << " *";
            const float iw = mid.getHeight() - 6.0f;
            sk::sigilui::draw (g, juce::isPositiveAndBelow (index, proc.numPresets()) ? proc.presetName (index) : juce::String ("Custom"),
                               { mid.getX() + 6.0f, mid.getY() + 3.0f, iw, iw }, wt::ink, 1.0f);
            g.setFont (wt::title (13.0f));
            wt::fitText (g, nm, mid.withTrimmedLeft (12.0f + iw).withTrimmedRight (24.0f), juce::Justification::centredLeft);
            return;
        }

        for (auto r : { left, right, mid })
        {
            g.setColour (wt::panel);
            g.fillRoundedRectangle (r, 6.0f);
            g.setColour (wt::line);
            g.drawRoundedRectangle (r, 6.0f, 1.0f);
        }

        g.setColour (wt::brass);
        juce::Path l, r, d;
        l.addTriangle (left.getCentreX() + 4, left.getCentreY() - 5, left.getCentreX() + 4, left.getCentreY() + 5, left.getCentreX() - 4, left.getCentreY());
        r.addTriangle (right.getCentreX() - 4, right.getCentreY() - 5, right.getCentreX() - 4, right.getCentreY() + 5, right.getCentreX() + 4, right.getCentreY());
        d.addTriangle (mid.getRight() - 18, mid.getCentreY() - 3, mid.getRight() - 8, mid.getCentreY() - 3, mid.getRight() - 13, mid.getCentreY() + 3);
        g.fillPath (l); g.fillPath (r); g.fillPath (d);

        juce::String name = juce::isPositiveAndBelow (index, proc.numPresets()) ? proc.presetName (index) : juce::String ("Custom");
        if (edited) name << " *";
        const float iconW = mid.getHeight() - 6.0f;   // the preset's sigil (the same pattern for the same name)
        sk::sigilui::draw (g, juce::isPositiveAndBelow (index, proc.numPresets()) ? proc.presetName (index) : juce::String ("Custom"),
                           { mid.getX() + 6.0f, mid.getY() + 3.0f, iconW, iconW }, wt::brass, 1.0f);
        g.setColour (wt::text);
        g.setFont (wt::title (13.0f));
        wt::fitText (g, name, mid.withTrimmedLeft (12.0f + iconW).withTrimmedRight (24.0f), juce::Justification::centredLeft);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int w = getWidth(), n = proc.numPresets();
        if (e.x < 34 || e.x > w - 34)
        {
            const int step = e.x < 34 ? -1 : 1;
            const int from = juce::isPositiveAndBelow (index, n) ? index : (step > 0 ? -1 : 0);
            { if (grimoire::on()) sk::motion::presetLoaded(); if (onSelect) onSelect ((from + step + n) % n); }
            return;
        }

        proc.refreshUserPresets();
        const int total = proc.numPresets(), cur = proc.getPresetIndex();
        juce::PopupMenu menu;
        menu.addSectionHeader ("Factory");
        for (int i = 0; i < wb::kNumPresets; ++i)
            sk::sigilui::menuItem (menu, i + 1, proc.presetName (i), i == cur, wt::brass);
        if (total > wb::kNumPresets)
        {
            menu.addSectionHeader ("Your presets");
            for (int i = wb::kNumPresets; i < total; ++i) sk::sigilui::menuItem (menu, i + 1, proc.presetName (i), i == cur, wt::brass);
        }
        menu.addSeparator();
        menu.addItem (kSaveAs, "Save as new preset...");
        if (proc.isUserPreset (cur))
        {
            menu.addItem (kSaveOver, "Save over \"" + proc.presetName (cur) + "\"");
            menu.addItem (kDelete, "Delete \"" + proc.presetName (cur) + "\"...");
        }
        menu.addItem (kReveal, "Show presets folder");

        menu.setLookAndFeel (&getLookAndFeel());   // the menu takes the window's look (a menu has none of its own)
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth() - 76),
                            [safe = juce::Component::SafePointer<WtPresetBar> (this)] (int result)
                            {
                                if (safe != nullptr && result > 0) safe->menuChosen (result);
                            });
    }

private:
    enum { kSaveAs = 100001, kSaveOver, kDelete, kReveal };

    void menuChosen (int result)
    {
        const int cur = proc.getPresetIndex();
        if (result == kSaveAs) askName();
        else if (result == kSaveOver) { proc.saveUserPreset (proc.presetName (cur)); repaint(); }
        else if (result == kDelete) confirmDelete (cur);
        else if (result == kReveal) { auto f = proc.userPresetFolder(); f.createDirectory(); f.startAsProcess(); }
        else { if (grimoire::on()) sk::motion::presetLoaded(); if (onSelect) onSelect (result - 1); }
    }

    void askName()
    {
        auto* w = new juce::AlertWindow ("Save preset", "Name your preset. It will appear under \"Your presets\".", juce::MessageBoxIconType::NoIcon, this);
        w->setLookAndFeel (&getLookAndFeel());
        const int cur = proc.getPresetIndex();
        w->addTextEditor ("name", proc.isUserPreset (cur) ? proc.presetName (cur) : "My " + proc.presetName (juce::jmax (0, cur)));
        w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        w->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<WtPresetBar> (this), w] (int r)
        {
            if (safe == nullptr || r != 1) return;
            const auto name = w->getTextEditorContents ("name").trim();
            if (name.isEmpty()) return;
            if (! safe->proc.saveUserPreset (name))
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Couldn't save",
                                                        "The preset couldn't be written to " + safe->proc.userPresetFolder().getFullPathName());
            safe->repaint();
        }), true);
    }

    void confirmDelete (int cur)
    {
        auto* w = new juce::AlertWindow ("Delete preset", "Delete \"" + proc.presetName (cur) + "\"? This can't be undone.", juce::MessageBoxIconType::NoIcon, this);
        w->setLookAndFeel (&getLookAndFeel());
        w->addButton ("Delete", 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        w->enterModalState (true, juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<WtPresetBar> (this), cur] (int r)
        {
            if (safe != nullptr && r == 1) { safe->proc.deleteUserPreset (cur); safe->repaint(); }
        }), true);
    }

    WarbandAudioProcessor& proc;
    int index = 0;
    bool edited = false;
};

//==============================================================================
// Small flat text button (tabs, Reroll, Bypass).
// Small curved-arrow button (Undo / Redo).
class WtArrowButton : public juce::Button
{
public:
    explicit WtArrowButton (bool redoArrow) : juce::Button (redoArrow ? "Redo" : "Undo"), redo (redoArrow) {}
    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto b = getLocalBounds().toFloat().reduced (0.5f);
        if (wt::light()) wt::raised (g, b, 6.0f, false, over, down);
        else
        {
        g.setColour (down ? wt::brass.withAlpha (0.3f) : (over ? wt::panel.brighter (0.1f) : wt::panel));
        g.fillRoundedRectangle (b, 6.0f);
        g.setColour (over ? wt::brass : wt::line);
        g.drawRoundedRectangle (b, 6.0f, 1.0f);
        }
        const auto c = b.getCentre();
        const float d = redo ? -1.0f : 1.0f;
        auto P = [&] (float x, float y) { return juce::Point<float> (c.x + d * x, c.y + y); };
        juce::Path arc;
        arc.startNewSubPath (P (-4.0f, -3.5f));
        arc.lineTo (P (1.5f, -3.5f));
        arc.quadraticTo (P (7.0f, -3.5f), P (7.0f, 1.5f));
        arc.quadraticTo (P (7.0f, 6.5f), P (1.5f, 6.5f));
        arc.lineTo (P (-3.0f, 6.5f));
        juce::Path head;
        head.addTriangle (P (-8.5f, -3.5f), P (-3.5f, -8.0f), P (-3.5f, 1.0f));
        g.setColour ((wt::light() ? wt::text : wt::brass).withAlpha (isEnabled() ? 1.0f : grimoire::dimmed (0.3f)));
        g.strokePath (arc, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.fillPath (head);
    }
private:
    bool redo;
};

class WtTextButton : public juce::Button
{
public:
    explicit WtTextButton (const juce::String& text, bool isTab = false) : juce::Button (text), tab (isTab) {}

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        const auto b = getLocalBounds().toFloat().reduced (0.5f);
        const bool on = getToggleState();

        if (tab)
        {
            g.setColour (on ? wt::brass : (over ? wt::text : wt::dim));
            g.setFont (wt::title (11.5f));
            wt::fitText (g, getButtonText(), b, juce::Justification::centred);
            if (on)
                g.fillRect (b.getCentreX() - 14.0f, b.getBottom() - 2.0f, 28.0f, 2.0f);
            return;
        }

        if (wt::light())
        {
            wt::raised (g, b, 6.0f, on, over, down);
            g.setColour (on ? wt::ink : wt::text);
            g.setFont (wt::sans (11.0f, true));
            wt::fitText (g, getButtonText(), b, juce::Justification::centred);
            return;
        }
        if (grimoire::on()) corners.set (over, down);   // four small runes in the corners wake on hover, in Grimoire only (SkTactile.h); drawn last
        juce::ScopeGuard cornersLast { [&] { if (grimoire::on()) corners.paint (g, b, wt::dim, wt::brass, on); } };
        g.setColour (down ? wt::brass.withAlpha (0.3f) : wt::panel);
        g.fillRoundedRectangle (b, 6.0f);
        g.setColour (on ? wt::alert : (over ? wt::brass : wt::line));
        g.drawRoundedRectangle (b, 6.0f, 1.0f);
        g.setColour (on ? wt::alert : wt::brass);
        g.setFont (wt::sans (11.0f, true));
        wt::fitText (g, getButtonText(), b, juce::Justification::centred);
    }

private:
    bool tab;
    sk::tactile::CornerFx corners { *this };
};
