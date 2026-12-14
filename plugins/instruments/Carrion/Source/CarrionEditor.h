#pragma once

// Carrion's window: the house editor (sk::ui::Editor, the wide Hand, EditorSpec::frame 3) in the soft skin, in Carrion's
// own dried blood with old bone.
//  - The plate: the sixteen pads (press to play, hold for a loop, and choose), "around you" (every speaker of the track,
//    every sounding layer where it is and how far, and the chosen layer's direction, which you can drag), and the chosen
//    pad: its name, Play, its layers (tabs with each layer's body and action, and an on switch), Copy to, Restore,
//    Silence all, Bank, and Velocity (how hard MIDI plays the pads).
//  - The cards follow the sound, left to right. Page "PAD AND LAYER": I the body (what makes the sound: the body, its
//    kind or surface, its action, a loop's release), II the creature (how big, how hard, how heavy, how wet, how each play
//    differs), III the place (its level and pitch in the pad, when it starts, how far, where and how it moves).
//    Page "MASTER AND EXPORT": I the hall, II the colour (tone, drive, low cut), III the finish (width, volume and the
//    limiter), IV the export.
// The pads live in the Dsp's message-thread bank (Dsp::uiBank): the window keeps a copy, applies each edit to it and hands
// the whole bank back (Dsp::uiEdit), which also keeps the pad undo steps. The header's Undo and Redo step through the pads
// and the master section as one history, in the order the changes were made.

#include "CarrionProcessor.h"
#include "CarrionRender.h"
#include "SkRender.h"
#include "SkUI.h"
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <vector>

namespace crn::ui
{
    // a body's sigil in a square (a ring and a glyph, drawn as strokes), and its colour on the ring and the tabs
    void drawSigil (juce::Graphics&, int body, juce::Rectangle<float> r, juce::Colour colour, float stroke = 1.4f);
    juce::Colour bodyColour (int body);

    //==========================================================================
    // The window's side of the pads: its copy of the bank and what is chosen.
    struct Model
    {
        explicit Model (CarrionProcessor& p) : proc (p) { bank = dsp().uiBank(); seenRev = dsp().uiRev(); }
        CarrionProcessor& proc;
        Bank bank;
        unsigned seenRev = 0;
        int sel = 0, layer = 0;
        Dsp::View view {};
        bool haveView = false;
        unsigned lastHits = 0; int flashPad = -1; double flashUntil = 0.0;

        const Dsp& dsp() const { return proc.engineForUi(); }
        Pad& pad() { return bank.pads[sel]; }
        Layer& lay() { return bank.pads[sel].L[juce::jlimit (0, kLayers - 1, layer)]; }
        // the window's bank to the Dsp (and the audio thread); newStep starts an undo step (a drag is one step)
        std::function<void (bool newStep)> commit;
        // the chosen pad or layer changed (or the bank changed from outside): every control reads it again
        std::function<void()> show;
    };

    //==========================================================================
    // A value of the chosen layer (not a host parameter) as a slider row in the house look: the label and the value on
    // one line, the slider under them. onChange gets the value and whether it starts a new undo step.
    class ValRow : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        ValRow (double lo, double hi, double def, double step);
        void resized() override;
        void paint (juce::Graphics&) override;
        void set (const juce::String& label, double value, const juce::String& help);   // without sending
        double value() const { return slider.getValue(); }
        std::function<void (double, bool)> onChange;
        std::function<juce::String (double)> format;
        juce::Slider slider;
    private:
        juce::String label;
        bool quiet = false, dragging = false, firstOfDrag = false;
    };

    // A row of choices for a value that is not a host parameter (the kinds, the actions, the export modes)
    class Choices : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
        std::function<juce::StringArray()> names;
        std::function<int()> current;
        std::function<bool (int)> marked;    // a small loop mark on this choice (the actions that loop)
        std::function<bool (int)> dimmed;    // a choice that cannot be taken now (Loops for a pad with none)
        std::function<void (int)> onPick;
        float fontSize = 10.5f;
    private:
        juce::Rectangle<int> cell (int i, int n) const;
        int hover = -1;
    };

    // The six bodies, each its sigil over its name; the hover help says how the body is modelled
    class BodyPicker : public juce::Component, public juce::TooltipClient
    {
    public:
        explicit BodyPicker (Model& m) : model (m) {}
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
        juce::String getTooltip() override { return hover >= 0 ? juce::String (bodyInfo (hover).how) : juce::String(); }
        std::function<void (int)> onPick;
    private:
        juce::Rectangle<int> cell (int i) const;
        Model& model;
        int hover = -1;
    };

    // A label and, under it (or beside it), a box with the value and a small arrow: opens a menu (Release, Movement)
    class Pick : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit Pick (const juce::String& l) : label (l) {}
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        std::function<juce::String()> text;
        std::function<bool()> enabled;
        std::function<void (juce::Component*)> onClick;
    private:
        juce::String label;
    };

    // A switch for a value that is not a host parameter (Layer on), in the house pill look
    class Toggle : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit Toggle (const juce::String& l) : label (l) {}
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
        std::function<bool()> isOn;
        std::function<void()> onToggle;
    private:
        juce::String label;
    };

    // Two controls side by side on one line of a card
    class Pair : public juce::Component
    {
    public:
        Pair (std::unique_ptr<juce::Component> a, std::unique_ptr<juce::Component> b, float split = 0.5f)
            : left (std::move (a)), right (std::move (b)), at (split) { addAndMakeVisible (*left); addAndMakeVisible (*right); }
        void resized() override
        {
            const int w = juce::roundToInt ((float) getWidth() * at);
            left->setBounds (0, 0, w - 6, getHeight());
            right->setBounds (w + 6, 0, getWidth() - w - 6, getHeight());
        }
    private:
        std::unique_ptr<juce::Component> left, right;
        float at;
    };

    // One card's controls, in one or two columns, top to bottom
    class Body : public juce::Component
    {
    public:
        explicit Body (int columns = 1) : cols (columns) {}
        template <class C> C* add (std::unique_ptr<C> c, int col, int h, int adv)
        {
            auto* raw = c.get();
            addAndMakeVisible (*c);
            items.push_back ({ raw, col, h, adv });
            owned.push_back (std::unique_ptr<juce::Component> (c.release()));
            return raw;
        }
        void resized() override;
    private:
        struct Item { juce::Component* c; int col, h, adv; };
        int cols;
        std::vector<Item> items;
        std::vector<std::unique_ptr<juce::Component>> owned;
    };

    //==========================================================================
    // A pad on the plate: its first layer's sigil, its name and note; bone when chosen, lit by each hit, warm while a
    // loop is held. Press to play (a loop sounds until you let go) and to choose it.
    class PadCell : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        PadCell (Model& m, int index);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
    private:
        Model& model;
        int i;
    };

    // A layer tab on the plate: its number, body and action, with its sigil and an on switch; an empty one adds a layer
    class LayerTab : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        LayerTab (Model& m, int index);
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
    private:
        juce::Rectangle<int> onBox() const { return { getWidth() - 19, getHeight() - 19, 15, 14 }; }
        Model& model;
        int l;
    };

    // A plate button that plays while it is held (Play: a loop sounds until you let go)
    class HoldButton : public sk::ui::TextButton
    {
    public:
        explicit HoldButton (const juce::String& t) : sk::ui::TextButton (t) {}
        void mouseDown (const juce::MouseEvent& e) override { sk::ui::TextButton::mouseDown (e); if (onPress) onPress(); }
        void mouseUp (const juce::MouseEvent& e) override { sk::ui::TextButton::mouseUp (e); if (onRelease) onRelease(); }
        std::function<void()> onPress, onRelease;
    };

    // The gear in the plate's corner (the LFE send, the card effects)
    class Gear : public juce::Button
    {
    public:
        Gear() : juce::Button ("Output settings") { setTooltip ("The LFE Send for 5.1 and 7.1 tracks, and the card effects."); }
        void paintButton (juce::Graphics& g, bool over, bool down) override;
    };

    // A small caption on the plate (PADS, AROUND YOU)
    class Caption : public juce::Component
    {
    public:
        explicit Caption (const juce::String& t) : text (t) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override;
    private:
        juce::String text;
    };

    // The plate: the pads stand on it (as children); it draws "around you": every speaker of the track lit by its level,
    // every sounding layer as its body's dot (nearer the middle when it is close), and the chosen layer's direction and
    // distance, whose direction a drag on the ring moves.
    class Plate : public sk::ui::MapBase
    {
    public:
        explicit Plate (Model& m);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent&) override;
        static constexpr float kCx = 436.0f, kCy = 112.0f, kR = 60.0f;
    private:
        void tick() override;
        bool onRing (juce::Point<float> p) const { return p.getDistanceFrom ({ kCx, kCy }) < kR + 14.0f; }
        void aimAt (juce::Point<float> p, bool newStep);
        Model& model;
        bool aiming = false;
    };

    // The newest export, to drag onto a track (every file of it at once)
    class FilesChip : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        FilesChip();
        void paint (juce::Graphics&) override;
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override { dragging = false; repaint(); }
        std::function<juce::StringArray()> files;
        std::function<juce::String()> status;   // what the chip says when there is nothing to drag
        std::function<void()> onDragged;         // the files went to the DAW (or were saved): keep them
    private:
        bool dragging = false;
        std::unique_ptr<juce::FileChooser> chooser;
        void showMenu();
    };
}

//==============================================================================
class CarrionEditor : public sk::ui::Editor
{
public:
    explicit CarrionEditor (CarrionProcessor& p);
    ~CarrionEditor() override;

private:
    void tick() override;
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    bool keyPressed (const juce::KeyPress&) override;

    void buildPlate();
    void buildLayerPage();
    void buildMasterPage();
    void showPad();                                      // the chosen pad and layer into every control
    void edit (int field, double value, bool newStep);   // one value of the chosen layer, as the Dsp sets it
    void commit (bool newStep);
    void openSettings();
    void copyMenu (juce::Component*);
    void moveMenu (juce::Component*);
    void releaseMenu (juce::Component*);
    void bankMenu (juce::Component*);
    void saveBank();
    void loadBank();
    void startExport();
    crn::Master master() const;
    void repaintPlate();
    void drawArt (int which, juce::Graphics& g, juce::Rectangle<float> box);

    // one Undo / Redo for the pads and the master section, in the order the changes were made
    void undoStep (bool back);
    void kitStep (bool back);
    std::vector<float> paramSnapshot() const;
    std::vector<char> undoKinds, redoKinds;   // 'P' a pad step, 'K' a master (parameter) step
    size_t kitSeenSize = 0; std::vector<float> kitSeenBack;
    juce::Button* undoBtn = nullptr; juce::Button* redoBtn = nullptr;

    CarrionProcessor& typed;
    crn::ui::Model model;
    crn::ui::Plate board;
    crn::ui::Gear* gear = nullptr;
    juce::Label* nameLabel = nullptr;

    // page 1: Size, Effort, Weight, Wetness, Variation; Level, Pitch, Delay, Distance, Direction
    std::vector<crn::ui::ValRow*> creature, place;

    // export
    struct ExportOut
    {
        std::mutex m;
        juce::StringArray files;     // the newest finished export
        juce::String note;           // why the last one came out empty, if it did
        std::atomic<int> done { 0 }, total { 0 };
    };
    std::shared_ptr<ExportOut> out = std::make_shared<ExportOut>();
    sk::render::Renderer renderer;
    int exportMode = 0;                      // 0 variations, 1 loops, 2 Size ladder, 3 Effort ladder
    crn::ui::ValRow* exCount = nullptr;
    crn::ui::ValRow* exLoop = nullptr;
    crn::ui::FilesChip* chip = nullptr;
    std::unique_ptr<juce::FileChooser> chooser;

    juce::int64 lastArtSig = 0;
};
