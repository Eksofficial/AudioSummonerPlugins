#pragma once

// Gurdy's window (0.3.0): the house's wide Hand (sk::ui::Editor, frame 3) in the soft skin, Gurdy's own rose-madder accent.
// 0.5.0 adds the pages of a long pattern, Length, Step, each step's menu (chance, repeats, octave) and Generate.
//  - The plate is the pattern: the A to D patterns, chain, copy, record, clear, Pattern on, the clock, tempo and swing in a
//    strip on the left, the 16-step grid (twelve kit rows and the melody row) and the chain's sixteen slots beside it. The
//    corner button blows the plate up over the whole window for a big grid. Pattern edits have their own undo arrows there.
//  - Six cards under it, in the order the sound is made: I the voice (instrument and its shape), II the mode (key, mode,
//    octave, drone, the melody pads), III the kit (twelve pads, pitch, decay, level), IV the hall (consort, reverb, echo,
//    drive), V the punch-ins (held), VI the out (volume, the MIDI file and the stems to drag out).
//  - The gear on the plate: pitch bend range, the mod wheel's target and the MIDI map.

#include "GurdyProcessor.h"
#include "SkUI.h"
#include <array>
#include <functional>
#include <memory>
#include <vector>

namespace gdy::ui
{
    bool sameBank (const Bank& a, const Bank& b);

    //==========================================================================
    // A pad you hold (a melody degree, a kit sound, a punch-in): lit while held or on, softer the lower it is pressed
    class HoldPad : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        void refresh();          // repaint if the state changed
        void releaseIfHeld();    // the window closes or the mouse was lost: let go (a note-off, a punch-in off)
        bool isHeld() const { return held; }
        std::function<juce::String()> text, sub;
        std::function<bool()> isOn;
        std::function<void()> onUp;
        std::function<void (float)> onDown;   // the velocity from where it was pressed: 1 at the top, 0.25 at the foot
        float fontSize = 12.5f;
    private:
        bool held = false, lastOn = false;
        juce::String lastText, lastSub;
    };

    // A small box you drag up and down (or turn with the wheel) for a parameter: the tempo and swing on the plate
    class ValueBox : public juce::Slider
    {
    public:
        ValueBox (GurdyProcessor& p, int param, const juce::String& label);
        void paint (juce::Graphics&) override;
        void refresh (bool followHost, double hostBpm);   // (the tempo box only shows the host's tempo while it follows)
    private:
        GurdyProcessor& proc;
        int param;
        juce::String label;
        std::unique_ptr<juce::SliderParameterAttachment> att;
        bool follow = false; double bpm = 120.0;
    };

    //==========================================================================
    // The pattern on show, sixteen steps at a time (0.5.0: a page of a pattern up to 64 steps long): the pages and the
    // step numbers, twelve drum rows and the melody row (laid out to its own size)
    class SeqGrid : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit SeqGrid (GurdyProcessor& p) : proc (p) {}
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        Bank bank;      // what is drawn: the engine's patterns, with this window's edits on top until the engine has them
        int step = -1;
        int page = 0;   // which sixteen steps are on show (0 to 3)
        int pagesUsed() const { return (pat().length() + 15) / 16; }
        // while the pattern plays, the page follows the step, unless the mouse is on the grid or a page was just picked
        void followStep();
        std::function<void()> beginEdit;          // before each edit: the window keeps the undo history
        std::function<int (int degree)> noteOf;   // a degree's MIDI note now (for the menu)
        int labelW = 78, headH = 13;
        juce::Rectangle<int> cell (int r, int s) const;
        float pitch() const;
    private:
        GurdyProcessor& proc;
        int dragRow = -1, dragValue = 0, melStep = -1, melStart = 0, melLast = 0;
        bool melDragged = false;
        int wheelStep = -1; juce::uint32 wheelTime = 0;
        bool hit (juce::Point<int>, int& r, int& s) const;
        void setDrum (int r, int s, int v);
        void setMel (int s, int v, bool accent);
        void setExtra (int r, int s, std::uint8_t x);   // r 12: the melody
        void stepMenu (int r, int s);
        juce::Rectangle<int> pageTab (int k) const;
        juce::uint32 pagePicked = 0;
        Pattern& pat() { return bank.p[juce::jlimit (0, kPats - 1, bank.cur)]; }
        const Pattern& pat() const { return bank.p[juce::jlimit (0, kPats - 1, bank.cur)]; }
    };

    // The chain: sixteen slots under the same columns (a slot is a pattern, A to D, or empty)
    class ChainRow : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit ChainRow (GurdyProcessor& p) : proc (p) {}
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        Bank* bank = nullptr;
        int playing = -1;   // the chain's place while it plays
        int labelW = 78;
        std::function<void()> beginEdit;
    private:
        GurdyProcessor& proc;
        juce::Rectangle<int> slot (int k) const;
        void set (int k, int v);
    };

    // A chip you pick up and drop on a track (the MIDI file or the stems)
    class DragOut : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        DragOut() { setMouseCursor (juce::MouseCursor::DraggingHandCursor); }
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override { dragging = false; repaint(); }
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        std::function<juce::String()> text;
        std::function<bool()> ready;
        std::function<juce::StringArray()> files;   // made (or found) when the drag starts
        std::function<juce::File()> folder;         // right-click: show it
    private:
        bool dragging = false;
    };

    class GurdyEditor;

    //==========================================================================
    // The plate: the pattern strip on the left, the grid and the chain beside it
    class PatternPlate : public sk::ui::MapBase
    {
    public:
        PatternPlate (GurdyProcessor& p, GurdyEditor& ed);
        void paint (juce::Graphics&) override;
        void resized() override;
        void refresh (const Dsp::View& v);

        std::unique_ptr<SeqGrid> seq;
        std::unique_ptr<ChainRow> chain;
        std::unique_ptr<ValueBox> tempo, swing;
        std::array<std::unique_ptr<sk::ui::TextButton>, kPats> pats;
        std::unique_ptr<sk::ui::TextButton> chainBtn, copyBtn, recBtn, clearBtn, playBtn, genBtn, lenBtn, rateBtn;
        std::unique_ptr<sk::ui::ChoiceGrid> clock;
        std::unique_ptr<sk::ui::ArrowButton> undoBtn, redoBtn;
        std::unique_ptr<juce::Button> gear;
        juce::String status;

    protected:
        juce::Rectangle<int> expandSpot() const override;
        void tick() override;

    private:
        GurdyProcessor& typed;
        GurdyEditor& editor;
        int stripW() const { return isExpanded() ? 176 : 160; }
    };

    //==========================================================================
    class GurdyEditor : public sk::ui::Editor
    {
    public:
        explicit GurdyEditor (GurdyProcessor& p);
        ~GurdyEditor() override;

        // the pattern tools (the plate calls them)
        void beginEdit();     // the patterns as they are now go on the undo history
        void undoPattern (bool redo);
        void copyMenu (juce::Component& target);
        void lengthMenu (juce::Component& target);   // 0.5.0: the pattern's length, its step, the generator
        void rateMenu (juce::Component& target);
        void generateMenu (juce::Component& target);
        void applyBank (const Bank& b, std::uint8_t editedMask);   // a whole new set of patterns from the window
        void openGear (juce::Component& target);
        int deg2midi (int deg) const;
        const Dsp::View& currentView() const { return view; }
        void poll();          // 30 times a second (the plate's clock): the step, the patterns, the pads

    private:
        void tick() override;
        void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
        bool keyPressed (const juce::KeyPress&) override;
        void visibilityChanged() override;
        void presetChosen (int index);
        void releaseAll();
        double stemBpm() const;
        juce::Button* kitArrow (bool redo);

        GurdyProcessor& gp;
        Dsp::View view {};
        Bank lastEngineBank;
        PatternPlate plateView;
        std::vector<HoldPad*> pads;
        sk::ui::Row* bellRow = nullptr;
        juce::Component* shapeBox = nullptr;
        DragOut* midiOut = nullptr; DragOut* stemsOut = nullptr;
        sk::ui::TextButton* barsBtn = nullptr; sk::ui::TextButton* tempoSrcBtn = nullptr; sk::ui::TextButton* renderBtn = nullptr;
        juce::Component* presetBarComp = nullptr;
        int shownInst = -1;
        int stemBars = 4; bool stemHostTempo = true;
        double genBusy = 0.6;   // the generator's How busy
        // Ctrl / Cmd + Z: whichever kind of edit came last, a pattern edit or a control's move
        juce::uint32 lastPatternEdit = 0, lastParamEdit = 0;
        bool lastUndoWasPattern = false;
        int scopeTick = 0;
        std::vector<float> lastParamBack;
        std::array<float, 6> lastArt {};
    };
}
