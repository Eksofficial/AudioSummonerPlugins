#pragma once

#include "ShadeProcessor.h"
#include "SkRender.h"
#include "SkRiteWide.h"
#include "SkRitePick.h"
#include "SkRiteSound.h"
#include <memory>
#include <mutex>
#include <vector>

class ShadeEditor;

// What the window worked out about the grab, for drawing.
struct ShadeSeen
{
    shd::Dsp::View view;
    shd::Score score;                  // what was heard (quantized as it will play)
    std::vector<float> wave;           // the grab's peaks, left to right
    float waveSeconds = 0.0f;
    bool working = false, alive = true;
};

// The dark screen: the input as it passes, then the grab with what was heard in it.
class ShadeScreen : public juce::Component, public juce::SettableTooltipClient
{
public:
    ShadeScreen (ShadeProcessor& p, const ShadeSeen& s) : typed (p), seen (s) {}
    void paint (juce::Graphics&) override;
private:
    void drawLive (juce::Graphics&, juce::Rectangle<float>, bool big);
    void drawWave (juce::Graphics&, juce::Rectangle<float>);
    void drawNotes (juce::Graphics&, juce::Rectangle<float>);
    void drawDrums (juce::Graphics&, juce::Rectangle<float>);
    void drawMovement (juce::Graphics&, juce::Rectangle<float>);
    void drawHead (juce::Graphics&, juce::Rectangle<float>, float at, float length);
    ShadeProcessor& typed;
    const ShadeSeen& seen;
};

// Sixteen square keys, one for each slice.
class ShadeKeys : public juce::Component, public juce::SettableTooltipClient
{
public:
    ShadeKeys (ShadeProcessor& p, const ShadeSeen& s) : typed (p), seen (s) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
private:
    ShadeProcessor& typed;
    const ShadeSeen& seen;
    int held = -1;
};

// The big key that keeps what you just played.
class ShadeGrab : public juce::Button
{
public:
    explicit ShadeGrab (const ShadeSeen& s) : juce::Button ("GRAB"), seen (s) {}
    void paintButton (juce::Graphics&, bool over, bool down) override;
private:
    const ShadeSeen& seen;
};

class ShadeEditor : public sk::rite::wide::Window, public juce::FileDragAndDropTarget
{
public:
    explicit ShadeEditor (ShadeProcessor&);
    ~ShadeEditor() override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override { for (auto& f : files) if (isMidi (f)) return true; return sk::rite::wantsAudio (files); }
    void filesDropped (const juce::StringArray& files, int x, int y) override;

private:
    struct Out
    {
        std::mutex m;
        shd::Score score; bool ready = false;
        juce::File audio, midi, ghost;
        juce::uint64 ghostHash = 0;
        juce::StringArray written, dragged;
        // one file of each kind: the one before it is deleted, unless it went to the DAW (call with m locked)
        void replace (juce::File& which, const juce::File& with)
        {
            if (which.existsAsFile() && ! dragged.contains (which.getFullPathName())) which.deleteFile();
            which = with;
            written.add (with.getFullPathName());
        }
    };
    // click to render, drag to the host
    struct GhostChip : public sk::rite::DragSet
    {
        std::function<void()> onClick; bool wasDragged = false;
        void mouseDown (const juce::MouseEvent& e) override { wasDragged = false; sk::rite::DragSet::mouseDown (e); }
        void mouseDrag (const juce::MouseEvent& e) override { if (e.getDistanceFromDragStart() >= 5) wasDragged = true; sk::rite::DragSet::mouseDrag (e); }
        void mouseUp (const juce::MouseEvent& e) override { sk::rite::DragSet::mouseUp (e); if (! wasDragged && ! e.mods.isPopupMenu() && onClick) onClick(); }
    };

    void animate();                    // the screen and the keys, 30 times a second
    struct Ticker : public juce::Timer { std::function<void()> tick; void timerCallback() override { if (tick) tick(); } };
    void follow() override;
    void status (juce::String&) override;
    void footer (juce::String& left, juce::String& right) override;

    shd::GhostSettings ghostSettings() const;
    juce::uint64 ghostHash() const;
    void look();                       // starts the listening when the grab or the way of listening is new
    void readWave();
    void writeAudio();
    void writeMidi();
    void renderGhost();
    void browse (bool body);
    void loadTake (const juce::File&);
    void loadBody (const juce::File&);
    void loadMidi (const juce::File&);
    void putTake (const std::vector<float>& L, const std::vector<float>& R, double sr, float peak, unsigned number);
    static bool isMidi (const juce::String& path) { return path.endsWithIgnoreCase (".mid") || path.endsWithIgnoreCase (".midi"); }
    void say (const juce::String& t) { msg = t; msgTicks = 60; repaint(); }

    ShadeProcessor& typed;
    ShadeSeen seen;
    ShadeScreen screen;
    ShadeKeys keys;
    ShadeGrab grab;
    std::array<sk::rite::wide::Label, 4> heads { sk::rite::wide::Label { "Read as" }, sk::rite::wide::Label { "Keys play" }, sk::rite::wide::Label { "Reach" }, sk::rite::wide::Label { "Quantize" } };
    sk::rite::RiteButton* hearKey = nullptr;
    sk::rite::RiteButton* ghostKey = nullptr;
    sk::rite::RiteButton* loadKey = nullptr;
    sk::rite::RiteButton* bodyKey = nullptr;
    sk::rite::DragSet midiChip, audioChip;
    GhostChip ghostChip;
    std::shared_ptr<Out> out = std::make_shared<Out>();
    std::unique_ptr<juce::FileChooser> chooser;

    juce::uint64 asked = 0, midiHash = 0;
    unsigned waveTake = 0, lastBeat = 0, awaited = 0;   // awaited: the number of a file just dropped, until the engine has it
    int waveLen = -1, msgTicks = 0, still = 0, renderNo = 0, keptQuant = -1;
    unsigned keptTake = 0; int keptRead = -1, keptSense = -1;
    juce::String msg;
    Ticker ticker;
    sk::render::Renderer analyst, painter;   // last: they stop before anything they use goes away
};
