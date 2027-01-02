#pragma once

#include "CroneProcessor.h"
#include "SkRite.h"
#include <memory>
#include <vector>

// Crone's window (900 x 560, grimoire look): the voice along the top (oscillators, mixer, filter, envelope) and what moves it
// below (LFO, playing, arpeggiator). Dials are the kit's; choices are rows of keys.

// A choice parameter as a row of keys. With wave = true the keys show the four waveforms instead of words.
class CroneKeys : public juce::Component, public juce::SettableTooltipClient
{
public:
    CroneKeys (CroneProcessor& p, int param, bool wave = false);
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent&) override { over = -1; repaint(); }
    void poll();

private:
    int at (int x) const;
    CroneProcessor& proc;
    int param, count, shown = -1, over = -1;
    bool wave;
};

class CroneEditor : public juce::Component, private juce::Timer
{
public:
    explicit CroneEditor (CroneProcessor& p);
    ~CroneEditor() override;

    void paint (juce::Graphics& g) override;
    void resized() override;

    static constexpr int kW = 900, kH = 560;

private:
    void timerCallback() override;
    void refreshLook();
    sk::rite::Node* dial (int param, const juce::String& label, int x, int y);
    CroneKeys* keys (int param, juce::Rectangle<int> r, bool wave = false);
    void toggle (int param, const juce::String& text, juce::Rectangle<int> r);

    struct Sheet : public juce::Component
    {
        Sheet() { addAndMakeVisible (close); }
        void paint (juce::Graphics& g) override;
        void resized() override { close.setBounds (getWidth() - 38, 10, 26, 26); }
        sk::rite::Glyph close { sk::rite::Glyph::close };
    };

    CroneProcessor& proc;
    sk::rite::LookAndFeel lnf;
    brand::Hook brandHook { *this };
    sk::rite::Chip chip;
    sk::rite::Glyph help { sk::rite::Glyph::help };
    sk::rite::RiteButton light { "Light" };
    Sheet about;

    std::vector<std::unique_ptr<sk::rite::Node>> dials;
    std::vector<std::unique_ptr<CroneKeys>> keyRows;
    std::vector<std::unique_ptr<sk::rite::RiteButton>> toggles;
    std::vector<std::unique_ptr<juce::ButtonParameterAttachment>> attachments;
    sk::rite::Node *cutoff = nullptr, *tempo = nullptr;
    juce::Rectangle<float> noteR;
    int note = -1, presetSeen = -2;
    bool editedSeen = false;
    struct SoftTip : sk::help::StyledTipWindow { using sk::help::StyledTipWindow::StyledTipWindow; } tips;
};
