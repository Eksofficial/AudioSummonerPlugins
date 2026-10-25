#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>
#include <cstring>
#include "WarbandParams.h"
#include "Grimoire.h"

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

    inline void applyStyle()
    {
        if (grimoire::on())
        {
            namespace gc = grimoire::col;
            bg = gc::bg; panel = gc::bg2; mapBg = juce::Colour (0xff170f10); border = gc::line;
            line = juce::Colour (0xff4a3832); text = gc::fg; dim = gc::muted; brass = gc::ember;
            steel = gc::bone; rust = juce::Colour (0xffc0503f); tree = juce::Colour (0xff4a2e24);
            spark = juce::Colour (0xfff7e3c0); alert = gc::emberHi; menuBg = gc::bg2; menuHi = juce::Colour (0xff3a2219);
        }
        else
        {
            bg = juce::Colour (0xff15120e); panel = juce::Colour (0xff1d1914); mapBg = juce::Colour (0xff241e15);
            border = juce::Colour (0xff3a3124); line = juce::Colour (0xff4a3f2e); text = juce::Colour (0xffe6dcc6);
            dim = juce::Colour (0xff9b8f78); brass = juce::Colour (0xffc8a15a); steel = juce::Colour (0xff8fa7b8);
            rust = juce::Colour (0xffc47a4a); tree = juce::Colour (0xff4a5634); spark = juce::Colour (0xfffff1c8);
            alert = juce::Colour (0xffd9773f); menuBg = juce::Colour (0xff1d1914); menuHi = juce::Colour (0xff4a3a22);
        }
    }

    inline juce::Font sans (float height, bool bold = false)
    {
        if (grimoire::on())
            return grimoire::body (height + 2.0f, bold);
        const juce::FontOptions opts (height);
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
            return juce::Font (juce::FontOptions (face).withHeight (height));
       #endif
        const juce::FontOptions opts ("Georgia", height, juce::Font::bold);
        return juce::Font (opts);
    }

    inline juce::String formatValue (int idx, double v)
    {
        const auto& p = wb::kParams[idx];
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
        setColour (juce::PopupMenu::textColourId, wt::text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, wt::menuHi);
        setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    }

    juce::Font getPopupMenuFont() override { return wt::sans (13.0f); }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float sliderPos, float minPos, float,
                           juce::Slider::SliderStyle, juce::Slider& s) override
    {
        const float cy = (float) y + (float) h * 0.5f;
        const float x0 = minPos, x1 = (float) (x + w);
        juce::ignoreUnused (x1);

        g.setColour (wt::border);
        g.fillRoundedRectangle ((float) x, cy - 2.0f, (float) w, 4.0f, 2.0f);

        g.setColour (s.isMouseOverOrDragging() ? wt::brass.brighter (0.2f) : wt::brass);
        g.fillRoundedRectangle (x0, cy - 2.0f, juce::jmax (0.0f, sliderPos - x0), 4.0f, 2.0f);

        g.setColour (wt::text);
        g.fillEllipse (juce::Rectangle<float> (12.0f, 12.0f).withCentre ({ sliderPos, cy }));
    }

    int getSliderThumbRadius (juce::Slider&) override { return 6; }
};

//==============================================================================
// One labelled slider row: label, brass track, value.
class WtRow : public juce::Component
{
public:
    WtRow (juce::AudioProcessorValueTreeState& state, int paramIndex, const juce::String& labelText)
        : idx (paramIndex), label (labelText)
    {
        slider.setSliderStyle (juce::Slider::LinearHorizontal);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slider.onValueChange = [this] { repaint(); };
        addAndMakeVisible (slider);

        attachment = std::make_unique<juce::SliderParameterAttachment> (*state.getParameter (wb::kParams[paramIndex].id), slider, nullptr);
        slider.setDoubleClickReturnValue (true, wb::kParams[paramIndex].def);
    }

    void resized() override
    {
        slider.setBounds (labelW, 0, getWidth() - labelW - valueW - 6, getHeight());
    }

    void setLabel (const juce::String& text) { if (text != label) { label = text; repaint(); } }

    // Dims the row and shows why it has no effect right now.
    void setDimmed (bool shouldDim, const juce::String& why = {})
    {
        if (shouldDim != dimmed || why != note)
        {
            dimmed = shouldDim;
            note = why;
            setAlpha (dimmed ? 0.4f : 1.0f);
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        g.setFont (wt::sans (11.5f));
        g.setColour (wt::dim);
        g.drawText (label, 0, 0, labelW - 6, getHeight(), juce::Justification::centredLeft, true);

        g.setColour (wt::text);
        g.setFont (wt::sans (11.5f, true));
        if (dimmed && note.isNotEmpty())
        {
            g.setFont (wt::sans (10.5f));
            g.drawFittedText (note, getWidth() - valueW - 20, 0, valueW + 20, getHeight(), juce::Justification::centredRight, 1, 0.7f);
        }
        else
        {
            g.drawText (wt::formatValue (idx, slider.getValue()), getWidth() - valueW, 0, valueW, getHeight(),
                        juce::Justification::centredRight, false);
        }
    }

    juce::Slider slider;

private:
    static constexpr int labelW = 96, valueW = 58;
    int idx;
    juce::String label, note;
    bool dimmed = false;
    std::unique_ptr<juce::SliderParameterAttachment> attachment;
};

//==============================================================================
// Label plus a small pill switch (Chant Timing).
class WtToggleRow : public juce::Component
{
public:
    WtToggleRow (juce::AudioProcessorValueTreeState& state, const char* paramId, const juce::String& labelText)
        : label (labelText)
    {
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
        g.drawText (label, 0, 0, getWidth() - 60, getHeight(), juce::Justification::centredLeft, true);
    }

private:
    struct Pill : public juce::Button
    {
        Pill() : juce::Button ("pill") {}
        void paintButton (juce::Graphics& g, bool over, bool) override
        {
            const auto b = getLocalBounds().toFloat().reduced (0.5f);
            const bool on = getToggleState();
            g.setColour (on ? wt::brass.withAlpha (0.35f) : wt::panel);
            g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
            g.setColour (on ? wt::brass : (over ? wt::dim : wt::border));
            g.drawRoundedRectangle (b, b.getHeight() * 0.5f, 1.0f);
            const float d = b.getHeight() - 6.0f;
            g.setColour (on ? wt::brass : wt::dim);
            g.fillEllipse (on ? b.getRight() - 3.0f - d : b.getX() + 3.0f, b.getY() + 3.0f, d, d);
        }
    };

    juce::String label;
    Pill button;
    std::unique_ptr<juce::ButtonParameterAttachment> attachment;
};

//==============================================================================
// Six buttons for Timing Shape.
class WtShapeGrid : public juce::Component
{
public:
    explicit WtShapeGrid (juce::AudioProcessorValueTreeState& s) : state (s) {}

    int current() const
    {
        return (int) std::round (state.getRawParameterValue (wb::kParams[wb::pShape].id)->load());
    }

    void setNote (const juce::String& text)
    {
        if (text != note)
        {
            note = text;
            setAlpha (note.isEmpty() ? 1.0f : 0.45f);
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
            g.setColour (on ? wt::brass : wt::panel);
            g.fillRoundedRectangle (r, 4.0f);
            g.setColour (on ? wt::brass : (i == hover ? wt::dim : wt::border));
            g.drawRoundedRectangle (r, 4.0f, 1.0f);
            g.setColour (on ? wt::bg : wt::dim);
            g.setFont (wt::sans (10.5f, on));
            g.drawText (wb::kShapeNames[i], r, juce::Justification::centred, false);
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
// Preset selector: arrows and a name that opens a menu.
class WtPresetBar : public juce::Component
{
public:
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

        juce::String name = juce::isPositiveAndBelow (index, wb::kNumPresets) ? juce::String (wb::kPresets[index].name) : "Custom";
        if (edited) name << " *";
        g.setColour (wt::text);
        g.setFont (wt::title (13.0f));
        g.drawText (name, mid.withTrimmedLeft (12.0f).withTrimmedRight (24.0f), juce::Justification::centredLeft, true);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int w = getWidth();
        if (e.x < 34 || e.x > w - 34)
        {
            const int step = e.x < 34 ? -1 : 1;
            if (onSelect) onSelect ((index + step + wb::kNumPresets) % wb::kNumPresets);
            return;
        }

        juce::PopupMenu menu;
        for (int i = 0; i < wb::kNumPresets; ++i)
            menu.addItem (i + 1, wb::kPresets[i].name, true, i == index);

        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMinimumWidth (getWidth() - 76),
                            [safe = juce::Component::SafePointer<WtPresetBar> (this)] (int result)
                            {
                                if (safe != nullptr && result > 0 && safe->onSelect)
                                    safe->onSelect (result - 1);
                            });
    }

private:
    int index = 0;
    bool edited = false;
};

//==============================================================================
// Small flat text button (tabs, Reroll, Bypass).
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
            g.drawText (getButtonText(), b, juce::Justification::centred, false);
            if (on)
                g.fillRect (b.getCentreX() - 14.0f, b.getBottom() - 2.0f, 28.0f, 2.0f);
            return;
        }

        g.setColour (down ? wt::brass.withAlpha (0.3f) : wt::panel);
        g.fillRoundedRectangle (b, 6.0f);
        g.setColour (on ? wt::alert : (over ? wt::brass : wt::line));
        g.drawRoundedRectangle (b, 6.0f, 1.0f);
        g.setColour (on ? wt::alert : wt::brass);
        g.setFont (wt::sans (11.0f, true));
        g.drawText (getButtonText(), b, juce::Justification::centred, false);
    }

private:
    bool tab;
};
