#pragma once

#include "ForsakenProcessor.h"
#include "ForsakenRender.h"
#include "SkRite2.h"
#include "SkRiteSound.h"
#include <array>
#include <memory>
#include <mutex>
#include <vector>

//==============================================================================
// What the render thread leaves for the screen: the first ending of every exit point, as peaks.
struct ForsakenPreview
{
    static constexpr double kStep = 0.004;   // seconds per peak
    std::mutex lock;
    std::array<std::vector<float>, fsk::kMaxPoints> peaks;
    int version = 0;
};

//==============================================================================
// The screen. SOUND: the kept sound's waveform, lit up to the chosen exit point, ashen after it, and the ending that takes over
// drawn in ember over the ashes; the exit points are blades you drag. LIVE: the last five seconds of the track, what was cut and
// what was made of it. Under either, the ten endings to choose from.
class ForsakenStage : public juce::Component, public juce::SettableTooltipClient, public juce::FileDragAndDropTarget
{
public:
    ForsakenStage (ForsakenProcessor& p, std::shared_ptr<ForsakenPreview> pre);

    bool isInterestedInFileDrag (const juce::StringArray& files) override { return sk::rite::wantsAudio (files); }
    void filesDropped (const juce::StringArray& files, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; }
    void fileDragExit (const juce::StringArray&) override { dropping = false; }

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent&) override { hoverEnding = hoverPoint = hoverWay = -1; hoverThrough = false; }
    juce::String getTooltip() override;

    void update();                                                   // from the editor's timer (30 a second)
    void setSound (std::vector<float> wavePeaks, double seconds);
    int points() const { return juce::jlimit (1, fsk::kMaxPoints, juce::roundToInt (typed.getParam (fsk::pPoints))); }
    float place (int i) const { return typed.getParam (fsk::pExit1 + i) * 0.01f; }          // 0..1 of the sound
    void setPlaces (const std::vector<float>& at);                                          // all of them (0..1)
    bool hasSound() const { return secs > 0.0; }
    double seconds() const { return secs; }
    int chosen() const { return juce::jlimit (0, points() - 1, sel); }
    void audition (float at, float runUp);                                                  // runUp < 0: from the start

    std::function<void (const juce::File&)> onFile;
    std::function<void()> onBrowse;
    std::function<void (const juce::String&)> onSay;
    fsk::Dsp::View view {};
    bool haveView = false, live = true;

private:
    struct Ash { float x = 0, y = 0, vx = 0, vy = 0, life = 0, size = 1; bool ember = false; };
    struct Frame { float in = 0, out = 0; bool cut = false; };
    static constexpr float kX0 = 8.0f, kX1 = 306.0f, kTop = 24.0f, kBottom = 150.0f, kMid = 87.0f, kHalf = 56.0f;
    static juce::Rectangle<float> endingBox (int e) { return { 6.0f + 60.6f * (float) (e % 5), 176.0f + 49.0f * (float) (e / 5), 58.6f, 46.0f }; }
    static juce::Rectangle<float> tab (int i) { return { 222.0f + 43.0f * (float) i, 5.0f, 41.0f, 14.0f }; }
    static juce::Rectangle<float> wayKey (int i) { static const float x[4] = { 8.0f, 54.0f, 117.0f, 176.0f }; return { x[i], 5.0f, x[i + 1] - x[i] - 3.0f, 14.0f }; }   // Exact, Best spot, By itself
    static juce::Rectangle<float> throughBox() { return { 180.0f, 152.0f, 128.0f, 16.0f }; }   // (By itself: the time let through, dragged)
    int way() const { return juce::roundToInt (typed.getParam (fsk::pWay)); }
    static int wayAt (juce::Point<float> p) { for (int i = 0; i < fsk::kNumWays; ++i) if (wayKey (i).contains (p)) return i; return -1; }
    static int endingAt (juce::Point<float> p) { for (int e = 0; e < fsk::kNumEndings; ++e) if (endingBox (e).contains (p)) return e; return -1; }
    bool inWave (juce::Point<float> p) const { return p.y > kTop - 4.0f && p.y < 170.0f; }
    float xOf (double seconds) const { return kX0 + (float) (seconds / juce::jmax (0.05, span)) * (kX1 - kX0); }
    float whereOf (float x) const { return secs <= 0.0 ? 0.0f : juce::jlimit (0.0f, 1.0f, (float) ((x - kX0) / (kX1 - kX0) * span / secs)); }
    int pointAt (juce::Point<float> p) const;
    void drawSound (juce::Graphics& g);
    void drawLive (juce::Graphics& g);
    void drawClose (juce::Graphics& g, juce::Rectangle<float> box);
    bool passing() const;
    void drawEndings (juce::Graphics& g);
    void shed (float x, float y, int n, bool ember);

    ForsakenProcessor& typed;
    std::shared_ptr<ForsakenPreview> preview;
    std::vector<float> wave;                      // the sound's peaks, 0..1
    std::array<std::vector<float>, fsk::kMaxPoints> ends;   // the endings' peaks on the same scale
    float waveTop = 1.0f;
    int previewVersion = -1;
    double secs = 0.0, span = 1.0, spanTo = 1.0, time = 0.0;
    int sel = 0, dragging = -1, hoverEnding = -1, hoverPoint = -1, hoverWay = -1, lastCuts = 0;
    float ghost = -1.0f, flash = 0.0f;            // the last place clicked; a cut just made
    std::array<Ash, 110> ash {};
    std::array<Frame, 150> frames {};
    int head = 0;
    bool dropping = false, moved = false, hoverThrough = false, dragThrough = false;
    float throughFrom = 0.6f;
    juce::Random rnd { 11 };
};

//==============================================================================
class ForsakenEditor : public sk::rite2::Editor
{
public:
    explicit ForsakenEditor (ForsakenProcessor& p);

protected:
    void tick() override;
    void status (juce::String& s) override;
    void footer (juce::String& left, juce::String& right) override;

private:
    void say (const juce::String& s) { msg = s; msgTicks = 60; }
    bool load (const juce::File& f);
    void browse();
    void readSound();
    void pointsMenu (juce::PopupMenu& m);
    void pickPoints (int r);

    ForsakenProcessor& typed;
    std::shared_ptr<ForsakenPreview> preview;
    ForsakenStage stage;
    sk::rite::SoundBox<ForsakenProcessor> sound;
    sk::rite::TakeSet<ForsakenProcessor> set;
    sk::rite::DragSet chip;
    sk::rite2::Pill* cancelPill = nullptr;
    sk::rite2::Pill* playPill = nullptr;
    sk::rite2::Cell* armCell = nullptr;
    std::unique_ptr<juce::FileChooser> chooser;
    std::vector<float> spotted;                   // where Move to the best spots last put the exit points
    std::vector<float> events;                    // where the sound's own events would cut it (0..1)
    int lastCaptures = -1;
    juce::String msg;
    int msgTicks = 0;
};
