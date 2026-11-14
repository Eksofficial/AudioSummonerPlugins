#pragma once

#include "HeraldProcessor.h"
#include "SkUI.h"
#include "SkRender.h"
#include <array>
#include <atomic>
#include <memory>
#include <mutex>
#include <vector>

//==============================================================================
// The chip that carries the leveled take out to the DAW. It also takes a dropped audio file.
class HeraldChip : public sk::render::DragChip, public juce::FileDragAndDropTarget
{
public:
    std::function<void (const juce::File&)> onFile;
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
// The Character list on the plate: picking one writes the character with its Keep, Ride and Range (characterFix).
class HeraldCharacterList : public sk::ui::ChoiceGrid
{
public:
    explicit HeraldCharacterList (sk::SkProcessorBase& p) : ChoiceGrid (p, hrl::pCharacter, 1), proc2 (p) { setListStyle (true); }
    void mouseDown (const juce::MouseEvent& e) override;

private:
    sk::SkProcessorBase& proc2;
};

// The Anchor (Spec) box on the plate: the current spec; a click opens the list.
class HeraldSpecBox : public juce::Component, public juce::SettableTooltipClient,
                      private juce::AudioProcessorValueTreeState::Listener, private juce::AsyncUpdater
{
public:
    explicit HeraldSpecBox (sk::SkProcessorBase& p);
    ~HeraldSpecBox() override;
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override;
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }

private:
    void parameterChanged (const juce::String&, float) override { triggerAsyncUpdate(); }
    void handleAsyncUpdate() override { repaint(); }
    sk::SkProcessorBase& proc;
    bool hover = false;
};

//==============================================================================
// The plate (860 x 212): CHARACTER and ANCHOR (left; the list and the box are the editor's own components on top),
// THE LINES with the verdict and the HOW TO USE line under it (middle), MODE (Scan only in Scanned), DELAY,
// MATCH LINE, CLEAR MAP and the render chip (right).
// Drop an audio file on it and the take is leveled in the background (it follows the settings).
class HeraldMap : public sk::ui::MapBase, public juce::FileDragAndDropTarget
{
public:
    explicit HeraldMap (HeraldProcessor& p);
    ~HeraldMap() override;

    void paint (juce::Graphics& g) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropHover = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dropHover = false; repaint(); }

    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent&) override { hoverIdx = -1; }
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override;

    const hrl::View& currentView() const { return view; }
    bool hasView() const { return haveView; }
    const hrl::Verdict& currentVerdict() const { return verdict; }
    void loadTake (const juce::File& f);
    void forgetTake();
    bool hasTake() const { return take != nullptr; }
    void clearMap();
    void clearNudges();
    void resetAnalysis();
    int linesShown() const { return shownLines; }
    int linesFound() const { return haveView ? (hrl::viewUsesMap (view) ? view.mapCount : view.recentCount) : 0; }
    void setScanRow (juce::Component* c) { scanRow = c; }   // the Scan toggle: shown in Scanned only

private:
    struct Take { std::vector<std::vector<float>> ch; double sr = 44100.0; juce::String name; double seconds = 0.0; bool cut = false; };
    struct TakeLines { std::mutex m; std::vector<hrl::LineInfo> lines; std::atomic<uint32_t> serial { 0 }; };
    struct Block { juce::Rectangle<float> r; hrl::LineInfo li; };
    enum class Src { none, live, map, take };

    void tick() override;
    void paintLines (juce::Graphics& g);
    void paintVerdict (juce::Graphics& g);
    void paintRight (juce::Graphics& g);
    void paintHowTo (juce::Graphics& g);
    juce::String howTo() const;
    void buildBlocks();
    int blockAt (juce::Point<float> p) const;
    void postNudge (uint32_t id, float nudge);
    void showMenu (int idx);
    void requestRender();
    void applyFix (int line);
    float pendingFor (const hrl::LineInfo& li) const;

    HeraldProcessor& typed;
    hrl::View view {};
    bool haveView = false;
    hrl::VerdictKeeper keeper;
    hrl::Verdict verdict;
    std::array<float, hrl::kNumParams> lastParams {};
    bool dropHover = false;

    // THE LINES
    juce::Rectangle<float> strip { 176.0f, 22.0f, 474.0f, 80.0f };
    std::vector<Block> blocks;
    Src src = Src::none;
    int shownLines = 0;
    int hoverIdx = -1;
    uint32_t selectedId = 0;
    bool haveSelection = false;
    int64_t extent0 = 0, extent1 = 0;
    double extentSr = 48000.0;
    // a nudge sent and not yet seen back in the view (so the block follows the mouse at once)
    uint32_t pendId = 0;
    float pendNudge = 0.0f;
    double pendAt = -10.0;
    // dragging a block
    bool dragging = false;
    float dragY0 = 0.0f, dragNudge0 = 0.0f;

    // scan arm, MATCH LINE, CLEAR MAP
    bool haveScanSerial = false;
    uint32_t lastScanSerial = 0;
    bool awaitMatch = false;
    uint32_t matchBase = 0;
    double matchAt = 0.0;
    juce::String matchMsg;
    double matchMsgAt = -10.0;
    double clearArmedAt = -10.0;

    // the HOW TO USE line
    juce::Component* scanRow = nullptr;
    double playFor = 0.0, latChangedAt = -10.0, staleAt = -10.0;
    float lastLatParam = -1.0f;
    uint32_t lastStale = 0;

    std::vector<std::unique_ptr<sk::ui::TextButton>> fixButtons;
    sk::ui::TextButton matchBtn { "MATCH LINE" }, clearBtn { "CLEAR MAP" };
    HeraldChip chip;

    std::shared_ptr<const Take> take;
    std::shared_ptr<TakeLines> takeLines;
    uint32_t takeLinesSeen = 0;
    std::vector<hrl::LineInfo> takeShown;
    sk::render::Renderer renderer;
    std::atomic<bool> renderDirty { false };
    double dirtyAt = 0.0;
    juce::String takeError;
    float errorAge = 99.0f;
};

//==============================================================================
// The gear in the plate's corner: the map and analysis commands and the take.
class HeraldGear : public juce::Button
{
public:
    HeraldGear() : juce::Button ("More") { setTooltip ("Clear the map, clear the nudges, reset the analysis, forget the dropped take."); }
    void paintButton (juce::Graphics& g, bool over, bool down) override;
};

//==============================================================================
class HeraldEditor : public sk::ui::Editor
{
public:
    explicit HeraldEditor (HeraldProcessor& p);

private:
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    void openSettings();

    HeraldMap map;
    HeraldGear* gear = nullptr;
};
