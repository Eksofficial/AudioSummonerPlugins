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
//  - Page AFTERIMAGE (the first one in Ashes FX): the plate becomes the hall of mirrors (ImageView): the sound's tones as they
//    move, and beside them every repeat in a smaller, colder mirror with the tones it still remembers. Cards: I the snapshot,
//    II the tones, III the echo, IV the flesh (hits, noise, range), V the hands (what notes do, Mix).

#include "AshesProcessor.h"
#include "SkRender.h"
#include "SkUI.h"
#include <array>
#include <deque>
#include <functional>
#include <atomic>
#include <future>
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
        int toolAt (juce::Point<float> p) const;   // -1 none, 0..4 the tools, 5 the brush size
        float shareAt (juce::Point<float> p) const { return juce::jlimit (0.0f, 1.0f, (p.x - pic.getX()) / juce::jmax (1.0f, pic.getWidth())); }
        void say (const juce::String& m) { msg = m; msgTime = 3.0f; repaint(); }

        AshesProcessor& proc;
        AshesMap& map;
        const int slot;
        juce::Rectangle<float> pic, openHit, forgetHit;
        std::array<juce::Rectangle<float>, 6> toolHit {};
        int overTool = -1;
        bool scrubbing = false; float paintGain = 0.0f;
        juce::Image img, oldImg;
        int shownVersion = -2, shownCols = -1;
        float burn = 1.0f, quillWob = 0.0f, time = 0.0f, msgTime = 0.0f;
        bool dropping = false, painting = false, overOpen = false, overForget = false;
        juce::String msg;
        std::unique_ptr<juce::FileChooser> chooser;
        struct Ember { float x, y, vx, vy, life; int kind = 0; };   // kind: 0 ember, 1 soot, 2 gold, 3 dust, 4 smear
        std::vector<Ember> embers;
        float scrubX = 0.0f, headGlow = 0.0f; std::deque<juce::Point<float>> headTrail;
        void sprinkle (juce::Point<float> p, int kind, int n);
    };

    //==========================================================================
    // The plate of the AFTERIMAGE page: the hall of mirrors.
    class ImageView : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        ImageView (AshesProcessor& p, AshesMap& m);
        void step (float dt);
        void paint (juce::Graphics& g) override;
        void mouseDown (const juce::MouseEvent& e) override;
        void mouseDrag (const juce::MouseEvent& e) override;
        void mouseUp (const juce::MouseEvent& e) override;
        void mouseDoubleClick (const juce::MouseEvent& e) override;
    private:
        juce::Rectangle<float> mirror (int k) const;   // 0 the image, 1..8 the repeats
        static float yOf (float st, juce::Rectangle<float> r);
        void set (int param, float value, bool begin);
        AshesProcessor& proc; AshesMap& map;
        juce::Image trail; int trailAt = 0, lastSnaps = 0; float t = 0.0f, flash = 0.0f, shown = 0.0f, in = 0.0f;
        std::array<float, kIL> glow {};
        int drag = 0; float fromA = 0.0f, fromB = 0.0f;   // 1 on the image (Warp, Tones), 2 on the repeats (Echo, Loss)
    };

    //==========================================================================
    // The plate: the two pages and, between them, the illumination of the method.
    class AshesMap : public sk::ui::MapBase, public juce::SettableTooltipClient, public juce::FileDragAndDropTarget
    {
    public:
        explicit AshesMap (AshesProcessor& p);
        const Dsp::View& current() const { return view; }
        bool isLive() const { return live; }   // false until the host has played a block (the pages are read on the audio thread)

        void paint (juce::Graphics& g) override;
        bool isInterestedInFileDrag (const juce::StringArray& files) override;
        void filesDropped (const juce::StringArray& files, int, int) override { dropOver = false; loadDropped (files, -1); repaint(); }
        void fileDragEnter (const juce::StringArray&, int, int) override { dropOver = true; repaint(); }
        void fileDragExit (const juce::StringArray&) override { dropOver = false; repaint(); }
        // sounds dropped: with firstSlot -1 one file goes to a page still holding a built-in sound (A first); two files fill A then B;
        // dropped on a page, the first goes there and a second to the other page
        void loadDropped (const juce::StringArray& files, int firstSlot);
        bool dropOver = false;
        // export: what you hear (the sounds, the painting, the settings) rendered offline to a WAV file
        void exportMenu();
        void exportWav (int kind, juce::File file);
        juce::Rectangle<float> exportHit() const { return { scene.getX() + 4.0f, scene.getBottom() - 21.0f, 78.0f, 17.0f }; }
        std::future<void> exportJob; std::atomic<int> exportState { 0 };   // 0 idle, 1 rendering, 2 saved, 3 failed
        std::unique_ptr<juce::FileChooser> exportChooser;
        bool overExport = false; float exportShown = 0.0f;
        juce::Point<float> xyNow; std::deque<juce::Point<float>> xyTrail;
        void mouseMove (const juce::MouseEvent& e) override { const bool o = exportHit().contains (e.position); if (o != overExport) { overExport = o; repaint(); } }
        void mouseExit (const juce::MouseEvent&) override { if (overExport) { overExport = false; repaint(); } }
        void paintOverChildren (juce::Graphics& g) override;
        void mouseDown (const juce::MouseEvent& e) override;
        void mouseDrag (const juce::MouseEvent& e) override;
        void mouseUp (const juce::MouseEvent& e) override;

        // the pages' pointer tools: 0 PLAY (drag to scrub the sound and hear it there), 1 SOOT (cut), 2 GILD (raise), 3 RUB (undo the paint), 4 SMEAR (bleed the paint into its neighbours)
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
        ImageView* mirrors = nullptr; bool showImage = false;   // the AFTERIMAGE page is open: its plate covers this one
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
        // until the host plays a block the engine's pages are unread: a private engine reads the built-in sounds in the background
        std::unique_ptr<Dsp> preview; std::future<void> previewJob; int idleTicks = 0; bool previewDone = false;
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
    class AshesEditor : public sk::ui::Editor, private juce::ComponentListener
    {
    public:
        explicit AshesEditor (AshesProcessor& p);
        ~AshesEditor() override { if (imageHolder != nullptr) imageHolder->removeComponentListener (this); removeComponentListener (this); }

    private:
        void tick() override;
        void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
        void openSettings();

        AshesProcessor& typed;
        AshesMap map;
        juce::Component* gear = nullptr;
        sk::ui::TextButton* freezeButton = nullptr;
        void showImagePage (bool on);
        void componentMovedOrResized (juce::Component& c, bool, bool resizedToo) override { if (&c == this && resizedToo) showImagePage (imagePage); }   // (the frame shows every plate control again when it lays them out)
        // the kit calls onTab only in its other layouts: this window follows the visibility of the AFTERIMAGE page itself
        void componentVisibilityChanged (juce::Component& c) override { if (&c == imageHolder && c.isVisible() != imagePage) showImagePage (c.isVisible()); }
        juce::Component* imageHolder = nullptr; bool imagePage = AshesTraits::fx;
        std::vector<juce::Component*> plateSound, plateImage;   // what stands on the plate with the pages, and with the mirrors
        sk::ui::TextButton* imageButton = nullptr; sk::ui::TextButton* holdButton = nullptr;
        sk::ui::Row* rowSlice = nullptr; sk::ui::Row* rowFade = nullptr; sk::ui::Row* rowEchoTime = nullptr; std::array<sk::ui::Row*, 4> echoRows {}; std::array<sk::ui::Row*, 2> playRows {};
        std::array<juce::Component*, 3> pageAnchor {};   // a control on each page of cards: its page repaints the live pictures
        std::vector<sk::ui::Row*> dimRows;
        sk::ui::Row* rowStretch = nullptr; sk::ui::Row* rowScatter = nullptr;
        sk::ui::Row* rowThread = nullptr; sk::ui::Row* rowCarrier = nullptr; sk::ui::Row* rowGlide = nullptr; sk::ui::Row* rowLikeness = nullptr;
        sk::ui::Row* rowLoopFrom = nullptr; sk::ui::Row* rowLoopTo = nullptr;
        std::array<sk::ui::Row*, 8> gildRows {};
    };
}
