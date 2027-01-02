#pragma once

#include "CroneProcessor.h"
#include "SkRite.h"
#include "SkStepsUI.h"
#include <memory>
#include <vector>

// Crone's window (grimoire look). Hearth: the voice along the top (oscillators, mixer, filter, envelope) and what moves it
// below (LFO, playing, arpeggiator). Thicket takes the same places. Dials are the kit's; choices are rows of keys.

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

// The word the arpeggiator spells: type it, and under each letter stands the note it plays (with C held).
class CroneWord : public juce::Component
{
public:
    explicit CroneWord (CroneProcessor& p);
    void paint (juce::Graphics& g) override;
    void resized() override { field.setBounds (0, 0, getWidth(), 28); }
    void poll (int playing);
    void refreshLook();

private:
    int letter (int i) const { return juce::roundToInt (proc.getParam (crone::pWord + i)); }
    juce::String spelled() const;
    void take();
    CroneProcessor& proc;
    juce::TextEditor field;
    juce::String shown;
    int lit = -1;
};

// The patch bay: drag from a jack to a jack of the other side. An input holds one cable; an output feeds as many as you like.
// Take a plugged input to move its cable; let go over nothing, double-click the cable or right-click the input to pull it.
class CroneBay : public juce::Component, public juce::TooltipClient
{
public:
    explicit CroneBay (CroneProcessor& p) : proc (p) {}
    void setMachine (int m) { if (m != machine) { machine = m; from = {}; over = {}; shown = -1; repaint(); } }
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent&) override { over = {}; repaint(); }
    juce::String getTooltip() override;
    void poll();

    static juce::Point<float> jack (bool out, int i) { return { out ? 80.0f : 156.0f, 12.0f + 33.0f * (float) i + (out ? 0.0f : 16.0f) }; }

private:
    struct Jack { bool out = false; int i = -1; };
    Jack hit (juce::Point<float> at) const;
    int numOut() const { return machine == 1 ? (int) crone::thk::numOuts : (int) crone::numOuts; }
    int numIn()  const { return machine == 1 ? (int) crone::thk::numIns : (int) crone::numIns; }
    int first() const { return machine == 1 ? (int) crone::tCable : (int) crone::pCable; }
    int cable (int input) const { return juce::roundToInt (proc.getParam (first() + input)) - 1; }
    void plug (int input, int output) { proc.setParamFromUi (first() + input, (float) (output + 1)); repaint(); }
    static juce::Path cord (juce::Point<float> a, juce::Point<float> b);
    int cordAt (juce::Point<float> at) const;

    CroneProcessor& proc;
    Jack over, from;                 // from: the end that stays put while a cable is dragged
    juce::Point<float> mouse;
    juce::int64 shown = 0;
    int machine = 0;
};

// One of Thicket's sequencers: eight steps. Drag in a column for its note, click the mark under it to switch the step on or off.
class ThicketSteps : public juce::Component, public juce::SettableTooltipClient
{
public:
    ThicketSteps (CroneProcessor& p, int sequencer);
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void poll (const crone::Dsp::View* view);
    float value (int i) const { return shown[i]; }
    int bits() const { return on; }

private:
    void set (const juce::MouseEvent& e);
    int length() const { return juce::roundToInt (proc.getParam (seq == 0 ? crone::tLengthA : crone::tLengthB)); }
    CroneProcessor& proc;
    int seq, on = 0, at = -1, held = -1;
    float shown[8] {};
    juce::int64 state = -1;
};

class CroneEditor : public juce::Component, private juce::Timer
{
public:
    explicit CroneEditor (CroneProcessor& p);
    ~CroneEditor() override;

    void paint (juce::Graphics& g) override;
    void resized() override;

    static constexpr int kW = 1160, kH = 768;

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
        bool thicket = false;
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
    CroneWord word;
    CroneBay bay;
    sk::steps::Strip strip;
    CroneKeys* machineKeys = nullptr;
    ThicketSteps stepsA, stepsB;
    sk::rite::RiteButton shiftA { "Shift" }, shiftB { "Shift" }, restore { "Reset" }, keep { "Keep" };
    std::vector<juce::Component*> hearthParts, thicketParts;
    sk::rite::Node* thicketTempo = nullptr;
    int machine = -1;
    void showMachine();
    sk::rite::Node *cutoff = nullptr, *tempo = nullptr, *lfoRate = nullptr;
    juce::Rectangle<float> noteR;
    int note = -1, presetSeen = -2;
    bool editedSeen = false;
    struct SoftTip : sk::help::StyledTipWindow { using sk::help::StyledTipWindow::StyledTipWindow; } tips;
};
