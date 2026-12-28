#pragma once

#include "ExorcistProcessor.h"
#include "SkUI.h"
#include "SkRender.h"
#include <array>
#include <atomic>
#include <memory>
#include <vector>

//==============================================================================
// The chip that carries the cleaned take out to the DAW. It also takes a dropped audio file.
class ExorcistChip : public sk::render::DragChip, public juce::FileDragAndDropTarget
{
public:
    std::function<void (const juce::File&)> onFile;
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() && file && onDragged) { const auto f = file(); if (f.existsAsFile()) onDragged (f); }   // the menu shows its folder: it may go to the DAW from there
        DragChip::mouseDown (e);
    }
    bool isInterestedInFileDrag (const juce::StringArray& files) override
    {
        for (auto& f : files) if (sk::render::isAudioFile (f)) return true;
        return false;
    }
    void filesDropped (const juce::StringArray& files, int, int) override
    {
        for (auto& f : files) if (sk::render::isAudioFile (f) && onFile) { onFile (juce::File (f)); return; }
    }
};

//==============================================================================
// The plate (860 x 212): WHAT IT HEARS (left), THE TAKE picture and the verdict (middle), the voice type,
// Listen and the render chip (right; the lists are the editor's own components on top of this one).
// Drop an audio file on it and the take is rendered clean in the background (it follows the settings).
class ExorcistMap : public sk::ui::MapBase, public juce::FileDragAndDropTarget
{
public:
    explicit ExorcistMap (ExorcistProcessor& p);
    ~ExorcistMap() override;

    void paint (juce::Graphics& g) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropHover = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dropHover = false; repaint(); }

    const exo::View& currentView() const { return view; }
    bool hasView() const { return haveView; }
    void loadTake (const juce::File& f);
    void forgetTake();
    std::function<void()> onNote;          // the line above the chip came or went (the editor makes room for it)
    bool hasNote() const { return take != nullptr || errorAge < kErrorSeconds; }
    bool hasTake() const { return take != nullptr; }
    int fixButtonCount() const { return (int) fixButtons.size(); }

private:
    static constexpr float kErrorSeconds = 6.0f;
    // What the render thread hands back. A clean file belongs to one take; one that went to the DAW is never written over or deleted.
    struct Rendered
    {
        juce::CriticalSection lock;
        int current = 0;                   // the take in the window (0 = none)
        juce::File file;                   // its newest clean file
        juce::StringArray kept;            // files that were dragged out or saved
        bool failed = false;
        void drop() { if (file != juce::File() && ! kept.contains (file.getFullPathName())) file.deleteFile(); file = juce::File(); }
    };
    struct Take { std::vector<std::vector<float>> ch; double sr = 44100.0; juce::String name; double seconds = 0.0, fullSeconds = 0.0; int id = 0; juce::AudioChannelSet layout; };

    void tick() override;
    void paintHears (juce::Graphics& g);
    void paintTake (juce::Graphics& g, juce::Rectangle<float> r);
    void paintVerdict (juce::Graphics& g);
    void requestRender();
    void applyFix (int line);

    ExorcistProcessor& typed;
    exo::View view {};
    bool haveView = false;
    exo::VerdictKeeper keeper;
    exo::Verdict verdict;
    std::array<float, exo::kNumParams> lastParams {};
    bool dropHover = false;

    std::vector<std::unique_ptr<sk::ui::TextButton>> fixButtons;
    ExorcistChip chip;

    std::shared_ptr<const Take> take;
    sk::render::Renderer renderer;
    std::atomic<bool> renderDirty { false };
    double dirtyAt = 0.0;
    juce::String takeError;
    float errorAge = 99.0f;
    bool noteShown = false, lastLicensed = false;
    int takeCount = 0;
    std::shared_ptr<Rendered> rendered = std::make_shared<Rendered>();
};

//==============================================================================
// The gear in the plate's corner: the analysis commands and the take.
class ExorcistGear : public juce::Button
{
public:
    ExorcistGear() : juce::Button ("More") { setTooltip ("Relearn the noise, reset the analysis, forget the dropped take."); }
    void paintButton (juce::Graphics& g, bool over, bool down) override;
};

//==============================================================================
class ExorcistEditor : public sk::ui::Editor
{
public:
    explicit ExorcistEditor (ExorcistProcessor& p);

private:
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    void openSettings();
    void placeClear();

    ExorcistMap map;
    ExorcistGear* gear = nullptr;
    sk::ui::TextButton* clear = nullptr;
    sk::ui::GearPopup popup;
};
