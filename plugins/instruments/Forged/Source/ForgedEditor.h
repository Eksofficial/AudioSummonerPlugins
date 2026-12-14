#pragma once

// Forged's window: the house editor (sk::ui::Editor, the wide Hand, EditorSpec::frame 3) in the soft skin, in Forged's own
// hot iron red with molten gold.
//  - The plate: the sixteen pads (play and choose), "around you" (every speaker of the track, every sounding layer, and the
//    chosen layer's direction, which you can drag), and the chosen pad: its name, Play, its layers (tabs with Mute and Solo),
//    Copy to, Restore, Silence all, Randomize, Bank, and the two switches Notes 36 to 51 only and Fold to stereo.
//  - The cards follow the sound, left to right. Page "PAD AND LAYER": I the pad (its level, variation, takes, choke),
//    II the source (the chosen layer's generator: type, model and its controls), III the place (where and when the layer
//    plays). Page "MASTER AND RENDER": I the texture, II the hall, III the finish (and the limiter), IV the render.
// The pads live in the Dsp's message-thread bank (Dsp::uiBank): the window keeps a copy, applies each edit to it and hands the
// whole bank back (Dsp::uiEdit), which also keeps the pad undo steps. The header's Undo and Redo step through the pads and the
// master section as one history, in the order the changes were made.

#include "ForgedProcessor.h"
#include "ForgedRender.h"
#include "SkRender.h"
#include "SkUI.h"
#include <array>
#include <functional>
#include <memory>
#include <mutex>
#include <vector>

namespace fgd::ui
{
    //==========================================================================
    // The window's side of the pads: its copy of the bank and what is chosen.
    struct Model
    {
        explicit Model (ForgedProcessor& p) : proc (p) { bank = dsp().uiBank(); seenRev = dsp().uiRev(); }
        ForgedProcessor& proc;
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
    // A value of the chosen pad or layer (not a host parameter) as a slider row in the house look: the label and the
    // value on one line, the slider under them. onChange gets the value and whether it starts a new undo step.
    class ValRow : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        ValRow (double lo, double hi, double def, double step);
        void resized() override;
        void paint (juce::Graphics&) override;
        void set (const juce::String& label, double value, const juce::String& help);   // without sending
        void setRange (double lo, double hi, double def, double step);
        double value() const { return slider.getValue(); }
        std::function<void (double, bool)> onChange;
        std::function<juce::String (double)> format;
        juce::Slider slider;
    private:
        juce::String label;
        bool quiet = false, dragging = false, firstOfDrag = false;
    };

    // A row of choices for a value that is not a host parameter (the generator types, the models)
    class Choices : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
        std::function<juce::StringArray()> names;
        std::function<int()> current;
        std::function<void (int)> onPick;
        float fontSize = 10.5f;
    private:
        juce::Rectangle<int> cell (int i, int n) const;
        int hover = -1;
    };

    // A label and, under it, a box with the value and a small arrow: opens a menu (Takes, Choke, Movement, Format)
    class Pick : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit Pick (const juce::String& l) : label (l) {}
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        std::function<juce::String()> text;
        std::function<void (juce::Component*)> onClick;
    private:
        juce::String label;
    };

    // A switch for a value that is not a host parameter (In beats, Land on end, Stems per layer), in the house pill look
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
    // A pad on the plate: its name and note, molten gold when chosen, lit by each hit
    class PadCell : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        PadCell (Model& m, int index);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
    private:
        Model& model;
        int i;
    };

    // A layer tab on the plate: its number, generator and model, with Mute and Solo; an empty one adds a layer
    class LayerTab : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        LayerTab (Model& m, int index);
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
    private:
        juce::Rectangle<int> muteBox() const { return { getWidth() - 33, getHeight() - 19, 15, 14 }; }
        juce::Rectangle<int> soloBox() const { return { getWidth() - 17, getHeight() - 19, 15, 14 }; }
        Model& model;
        int l;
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

    // The plate: the pads stand on it (as children); it draws "around you": every speaker of the track lit by its level, every
    // sounding layer as a dot where it plays, and the chosen layer's direction and spread, which a drag on the ring moves.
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

    // The newest render, to drag onto a track (every file of it at once)
    class RenderChip : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        RenderChip();
        void paint (juce::Graphics&) override;
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override { dragging = false; repaint(); }
        std::function<juce::StringArray()> files;
        std::function<bool()> busy;
        std::function<void()> onDragged;
    private:
        bool dragging = false;
        std::unique_ptr<juce::FileChooser> chooser;
        void showMenu();
    };
}

//==============================================================================
class ForgedEditor : public sk::ui::Editor
{
public:
    explicit ForgedEditor (ForgedProcessor& p);
    ~ForgedEditor() override;

private:
    void tick() override;
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    bool keyPressed (const juce::KeyPress&) override;

    void buildPlate();
    void buildPadPage();
    void buildMasterPage();
    void showPad();                     // the chosen pad and layer into every control
    void commit (bool newStep);
    void openSettings();
    void copyMenu (juce::Component*);
    void moveMenu (juce::Component*);
    void takesMenu (juce::Component*);
    void chokeMenu (juce::Component*);
    void bankMenu (juce::Component*);
    int kitIndex() const;
    void randomize (int pad);
    void formatMenu (juce::Component*);
    void saveBank();
    void loadBank();
    void startRender();
    void repaintPlate();
    void drawArt (int which, juce::Graphics& g, juce::Rectangle<float> box);

    // one Undo / Redo for the pads and the master section, in the order the changes were made
    void undoStep (bool back);
    void kitStep (bool back);
    std::vector<float> paramSnapshot() const;
    std::vector<char> undoKinds, redoKinds;   // 'P' a pad step, 'K' a master (parameter) step
    size_t kitSeenSize = 0; std::vector<float> kitSeenBack;
    juce::Button* undoBtn = nullptr; juce::Button* redoBtn = nullptr;

    ForgedProcessor& typed;
    fgd::ui::Model model;
    fgd::ui::Plate board;
    fgd::ui::Gear* gear = nullptr;
    juce::Label* nameLabel = nullptr;

    // page 1
    std::array<sk::ui::Knob*, fgd::kPads> padLevel {};
    fgd::ui::ValRow* vary = nullptr;
    std::vector<fgd::ui::ValRow*> knobs, place;
    juce::Component* sourceKnobs = nullptr;   // the grid that holds the source knobs (laid out by showPad)

    // render
    struct RenderOut { std::mutex m; juce::StringArray files; };
    std::shared_ptr<RenderOut> renderOut = std::make_shared<RenderOut>();
    sk::render::Renderer renderer;
    fgd::ui::ValRow* renderTakes = nullptr;
    int renderFmt = -1;                      // -1: the track's format
    bool renderStems = false;
    std::unique_ptr<juce::FileChooser> chooser;

    juce::int64 lastArtSig = 0;
};
