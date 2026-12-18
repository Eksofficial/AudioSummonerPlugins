#pragma once

// Ashes's window, on the house editor (sk::ui::Editor, the wide Hand: EditorSpec::frame 3) in the soft skin with an ember-gold accent.
//  - The plate, an illuminated manuscript: page A on the left and page B on the right, each the picture of its sound as the
//    analysis wrote it (the scribe's quill moves across while it reads; dropping a new sound burns the old page). On each page:
//    a candle for every note playing, at the place in the sound it reads; the Start ribbon; the loop's bracket; frost when
//    frozen; your painting (drag: the knife cuts, right-drag or Shift-drag gilds, Alt-drag rubs it out).
//    In the middle the illumination of the method: gold leaf (Gilded), a loom (Tapestry), a stone mask (Voice), a turning
//    book (Pages), torn between A and B by Blend; above it the four methods, under it Blend, Freeze and the gear.
//    Press the illumination to hear the sound at its own pitch.
//  - Page LIKENESS: I the reading, II the pitch, III the gilding, IV the relic (harmonic surgery), V the craft (each method's
//    own control, the painting). Page BODY: I the breath (envelope), II the tone, III the hands (mono, glide), IV the drift,
//    V the output.

#include "AshesProcessor.h"
#include "SkRender.h"
#include "SkUI.h"
#include <array>
#include <deque>
#include <functional>
#include <memory>
#include <vector>

namespace ash::ui
{
    class AshesMap;

    //==========================================================================
    // One page of the manuscript: the picture of one sound (slot A or B), dropped on, painted on.
    class PageView : public juce::Component, public juce::FileDragAndDropTarget, public juce::SettableTooltipClient
    {
    public:
        PageView (AshesProcessor& p, AshesMap& m, int slot);

        void paint (juce::Graphics& g) override;
        void resized() override;
        void mouseDown (const juce::MouseEvent& e) override;
        void mouseDrag (const juce::MouseEvent& e) override;
        void mouseUp (const juce::MouseEvent& e) override;
        void mouseMove (const juce::MouseEvent& e) override;
        void mouseExit (const juce::MouseEvent& e) override;
        void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override;

        bool isInterestedInFileDrag (const juce::StringArray& files) override;
        void filesDropped (const juce::StringArray& files, int x, int y) override;
        void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; repaint(); }
        void fileDragExit (const juce::StringArray&) override { dropping = false; repaint(); }

        void step (float dt);          // the map's timer: the burn, the quill, the candles
        void browse();
        void forget();
        juce::String soundName() const;
        bool load (const juce::File& f);

        juce::Rectangle<float> picRect() const { return pic; }

    private:
        void rebuild();
        void paintAt (juce::Point<float> p, float gain);
        int toolAt (juce::Point<float> p) const;   // -1 none, 0..3 the tools, 4 the brush size
        float shareAt (juce::Point<float> p) const { return juce::jlimit (0.0f, 1.0f, (p.x - pic.getX()) / juce::jmax (1.0f, pic.getWidth())); }
        void say (const juce::String& m) { msg = m; msgTime = 3.0f; repaint(); }

        AshesProcessor& proc;
        AshesMap& map;
        const int slot;
        juce::Rectangle<float> pic, openHit, forgetHit;
        std::array<juce::Rectangle<float>, 5> toolHit {};
        int overTool = -1;
        bool scrubbing = false; float paintGain = 0.0f;
        juce::Image img, oldImg;
        int shownVersion = -2, shownCols = -1;
        float burn = 1.0f, quillWob = 0.0f, time = 0.0f, msgTime = 0.0f;
        bool dropping = false, painting = false, overOpen = false, overForget = false;
        juce::String msg;
        std::unique_ptr<juce::FileChooser> chooser;
        struct Ember { float x, y, vx, vy, life; };
        std::vector<Ember> embers;
    };

    //==========================================================================
    // The plate: the two pages and, between them, the illumination of the method.
    class AshesMap : public sk::ui::MapBase, public juce::SettableTooltipClient
    {
    public:
        explicit AshesMap (AshesProcessor& p);
        const Dsp::View& current() const { return view; }
        bool isLive() const { return live; }   // false until the host has played a block (the pages are read on the audio thread)

        void paint (juce::Graphics& g) override;
        void mouseDown (const juce::MouseEvent& e) override;
        void mouseDrag (const juce::MouseEvent& e) override;
        void mouseUp (const juce::MouseEvent& e) override;

        // the pages' pointer tools: 0 PLAY (drag to scrub the sound and hear it there), 1 SOOT (cut), 2 GILD (raise), 3 RUB (undo the paint)
        int tool = 0, brush = 1;
        void startScrub (float u);
        void moveScrub (float u);
        void endScrub();

        // the painting: what you painted, sent to the engine a little at a time (the event queue holds 512)
        void paintCell (int col, int band, float gain);
        void beginStroke() { undoStack.push_back (shadow); if (undoStack.size() > 24) undoStack.pop_front(); }
        void undoStroke();
        void restoreAll();
        float maskAt (int col, int band) const { return (float) shadow[(size_t) (col * kB + band)] / 128.0f; }

        std::array<PageView*, Dsp::SLOTS> pages {};
        static inline const juce::Rectangle<float> scene { 306.0f, 56.0f, 248.0f, 116.0f };   // in plate coordinates

    private:
        void tick() override;
        void drawGilded (juce::Graphics& g, juce::Rectangle<float> r, float amax);
        void drawLoom (juce::Graphics& g, juce::Rectangle<float> r, float amax);
        void drawMask (juce::Graphics& g, juce::Rectangle<float> r, float amax);
        void drawBook (juce::Graphics& g, juce::Rectangle<float> r);
        int auditionNote() const;

        AshesProcessor& typed;
        Dsp::View view {};
        bool live = false;
        std::array<std::uint8_t, kMaskCols * kB> shadow {};
        std::deque<std::array<std::uint8_t, kMaskCols * kB>> undoStack;
        juce::Point<float> pressAt; bool xyActive = false, xyGesture = false;
        int shadowVersion = -1;
        std::deque<std::array<float, 3>> queue;
        int auditioning = -1;
        float t = 0.0f, levelSm = 0.0f, flip = 1.0f;
        int lastPage = -1, flipFrom = 0;
        std::array<float, kPicTrk> liveSm {};
        struct Flake { float x, y, vx, vy, life, hue; };
        std::vector<Flake> flakes;
    };

    //==========================================================================
    class AshesEditor : public sk::ui::Editor
    {
    public:
        explicit AshesEditor (AshesProcessor& p);

    private:
        void tick() override;
        void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
        void openSettings();

        AshesProcessor& typed;
        AshesMap map;
        juce::Component* gear = nullptr;
        sk::ui::TextButton* freezeButton = nullptr;
        std::array<juce::Component*, 2> pageAnchor {};   // a control on each page of cards: its page repaints the live pictures
        std::vector<sk::ui::Row*> dimRows;
        sk::ui::Row* rowStretch = nullptr; sk::ui::Row* rowScatter = nullptr;
        sk::ui::Row* rowThread = nullptr; sk::ui::Row* rowCarrier = nullptr; sk::ui::Row* rowGlide = nullptr;
        sk::ui::Row* rowLoopFrom = nullptr; sk::ui::Row* rowLoopTo = nullptr;
        std::array<sk::ui::Row*, 8> gildRows {};
    };
}
