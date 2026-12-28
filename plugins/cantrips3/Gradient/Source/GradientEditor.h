#pragma once

#include "GradientProcessor.h"
#include "GradientNotes.h"
#include "SkRite2.h"
#include "SkRiteSound.h"
#include <array>
#include <vector>

//==============================================================================
// The screen. Above, the ladder: left to right is the Intensity, bottom to top the spectrum of what is heard there, from cold to hot;
// over it the crossfades, a mark for each loop (a diamond for a layer, with its number while it is heard; a dot for a made step), the pitch curve and the playhead, which
// throws sparks. Drag anywhere on it to move the Intensity. Below, the five layers; the ones you hear are lit (solid, with a bar for their share). Drop or click to load, drag one sideways to move it,
// the dots (or a right-click) open its menu.
class GradientStage : public juce::Component, public juce::SettableTooltipClient, public juce::FileDragAndDropTarget
{
public:
    explicit GradientStage (GradientProcessor& p);

    bool isInterestedInFileDrag (const juce::StringArray& files) override { return sk::rite::wantsAudio (files); }
    void filesDropped (const juce::StringArray& files, int x, int y) override;
    void fileDragEnter (const juce::StringArray&, int x, int y) override { fileDragMove ({}, x, y); }
    void fileDragMove (const juce::StringArray&, int x, int y) override { dropping = true; dropAt = tileAt ({ (float) x, (float) y }); }
    void fileDragExit (const juce::StringArray&) override { dropping = false; }

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent&) override { hover = -1; }
    void update();                                                     // from the editor's timer (30 a second)

    std::function<void (int, const juce::StringArray&)> onFiles;       // the tile they were dropped on (-1 = the ladder)
    std::function<void (int)> onBrowse, onMenu;
    std::function<void (int, int)> onMove;
    grd::Dsp::View view {};
    std::shared_ptr<const grd::Set> set;
    unsigned lastSteps = 0; int stale = 0; bool haveView = false;

private:
    struct Spark { float x = 0, y = 0, vx = 0, vy = 0, life = 0, size = 1; };
    static juce::Rectangle<float> plot() { return { 8.0f, 8.0f, 298.0f, 184.0f }; }
    static juce::Rectangle<float> tile (int k) { return { 5.0f + (float) k * 61.2f, 206.0f, 58.4f, 67.0f }; }
    static int tileAt (juce::Point<float> p) { for (int k = 0; k < grd::kLayers; ++k) if (tile (k).contains (p)) return k; return -1; }
    static juce::Rectangle<float> dots (int k) { return tile (k).removeFromTop (15.0f).removeFromRight (17.0f); }

    float param (int i) const { return typed.getParam (i); }
    void buildPicture();
    void drawLadder (juce::Graphics& g);
    void drawTile (juce::Graphics& g, int k);
    void toIntensity (float x, bool begin);

    GradientProcessor& typed;
    juce::Image picture;
    juce::uint64 pictureKey = 0;
    grd::Ladder ladder;
    grd::Heard heard;
    grd::Marks marks;                                                  // which cards are lit (GradientDsp.h)
    int marksFor = -1;                                                 // the sounds the set was made of
    std::array<Spark, 90> sparks {};
    int hover = -1, held = -1, dropAt = -1;
    juce::Point<float> grab;
    bool dropping = false, scrubbing = false, moving = false;
    float glow = 0.0f;
    double time = 0.0;
    juce::Random rnd { 11 };
};

//==============================================================================
// Writes the ladder to files in the background, a moment after the last change, so they are there to drag: one folder per version with
// the loops, the sweep and the notes. What was dragged or saved stays; the rest goes when the window closes.
class GradientExport
{
public:
    explicit GradientExport (GradientProcessor& p) : proc (p) {}
    ~GradientExport();
    void poll (const std::shared_ptr<const grd::Set>& set);            // from the editor's timer
    std::vector<juce::File> files() const { const juce::ScopedLock sl (session->lock); return session->latest; }
    juce::File folder() const { const juce::ScopedLock sl (session->lock); return session->latest.empty() ? juce::File() : session->latest[0].getParentDirectory(); }
    bool busy() const { return dirty || renderer.busy(); }
    void keep() { const juce::ScopedLock sl (session->lock); if (! session->latest.empty()) session->kept.addIfNotAlreadyThere (session->latest[0].getParentDirectory().getFullPathName()); }
    int copyTo (const juce::File& dir);                                // how many files were copied; the notes come along

private:
    struct Session { juce::CriticalSection lock; juce::StringArray written, kept; std::vector<juce::File> latest; };
    juce::String baseName() const;
    GradientProcessor& proc;
    sk::render::Renderer renderer;
    std::shared_ptr<Session> session = std::make_shared<Session>();
    juce::uint64 last = 0;
    int quiet = 0, count = 0;
    bool dirty = false;
};

//==============================================================================
class GradientEditor : public sk::rite2::Editor
{
public:
    explicit GradientEditor (GradientProcessor& p);

protected:
    void tick() override;
    void status (juce::String& s) override;
    void footer (juce::String& left, juce::String& right) override;

private:
    void say (const juce::String& s) { msg = s; msgTicks = 45; }
    void load (int at, const juce::StringArray& files);
    void browse (int at);
    void clear (int k);
    void move (int from, int to);
    void menu (int k);
    void arm (int k);
    void saveSet();
    int firstEmpty() const { for (int i = 0; i < grd::kLayers; ++i) if (stage.view.length[(size_t) i] == 0) return i; return -1; }

    GradientProcessor& typed;
    GradientStage stage;
    GradientExport out;
    sk::rite::DragSet chip;
    sk::rite::RiteButton saveButton { "Save set" }, armButton { "Arm input" };
    sk::rite2::Pill* playPill = nullptr;
    std::unique_ptr<juce::FileChooser> chooser;
    int lastCaptures = -1;
    juce::String msg;
    int msgTicks = 0;
};
