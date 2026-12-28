#pragma once

#include "MasqueradeProcessor.h"
#include "MasqueradeAnalysis.h"
#include "SkUI.h"
#include "SkRender.h"
#include <array>
#include <atomic>
#include <memory>
#include <vector>

//==============================================================================
// The Character list on the plate (two columns): picking one writes the character (characterFix), one undo step.
class MasqueradeCharacterList : public sk::ui::ChoiceGrid
{
public:
    explicit MasqueradeCharacterList (sk::SkProcessorBase& p) : ChoiceGrid (p, mum::pCharacter, 2), proc2 (p) { setListStyle (true); }
    void mouseDown (const juce::MouseEvent& e) override;

private:
    sk::SkProcessorBase& proc2;
};

// A button that is also a place to drop an audio file.
class MasqueradeDropButton : public sk::ui::TextButton, public juce::FileDragAndDropTarget
{
public:
    explicit MasqueradeDropButton (const juce::String& t) : TextButton (t) {}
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

// RENDER TAKES: a button that fills as the takes are made.
class MasqueradeRenderButton : public sk::ui::TextButton
{
public:
    MasqueradeRenderButton() : TextButton ("RENDER TAKES") {}
    float progress = -1.0f;   // < 0: idle
    void paintButton (juce::Graphics& g, bool over, bool down) override;
};

// The little die that rolls a new Seed.
class MasqueradeDice : public juce::Button
{
public:
    MasqueradeDice() : juce::Button ("Re-roll") {}
    void paintButton (juce::Graphics& g, bool over, bool down) override;
};

// The gear in the plate's corner.
class MasqueradeGear : public juce::Button
{
public:
    MasqueradeGear() : juce::Button ("More") {}
    void paintButton (juce::Graphics& g, bool over, bool down) override;
};

//==============================================================================
// The plate (860 x 212): CHARACTER (left; the list is the editor's own component on top), THE LINE with its pitch contour,
// THE TAKES as cards, and the verdict (middle), MODE, ARM INPUT, DROP A LINE, SEED and RENDER TAKES (right).
// Drop an audio file on the plate and it becomes the line. Takes are made in the background and follow the settings.
class MasqueradeMap : public sk::ui::MapBase, public juce::FileDragAndDropTarget, public juce::TooltipClient
{
public:
    explicit MasqueradeMap (MasqueradeProcessor& p);
    ~MasqueradeMap() override;

    void paint (juce::Graphics& g) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dropHover = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dropHover = false; repaint(); }

    void mouseMove (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent&) override { hoverCard = -1; hoverStrip = false; }
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent&) override { dragCard = -1; }
    juce::String getTooltip() override;

    const mum::Dsp::View& currentView() const { return view; }
    bool hasView() const { return haveView; }
    const mum::Verdict& currentVerdict() const { return verdict; }
    bool hasLine() const { return lineSeconds > 0.0; }
    int takesReady() const { return (int) infos.size(); }
    const mum::LineReport* currentReport() const { return report.get(); }

    // the gear and the plate's buttons
    void loadLine (const juce::File& f);
    void browse();
    void forgetLine();
    void clearTakes();
    void renderNow();
    void stop() { typed.sendCommand (mum::cmdStop); }
    void resetLive() { typed.sendCommand (mum::cmdResetLive); }
    void rollSeed();
    void armInput() { typed.sendCommand (mum::cmdArm); }
    std::function<void()> onArmChanged;

    static const char* about();

private:
    struct Session;
    void tick() override;
    void refreshLine();
    void requestAnalysis();
    void requestRender (bool playFirst);
    void applyFix (int line);
    void layoutVerdict();
    void showCardMenu (int i);

    void paintHeader (juce::Graphics& g);
    void paintStrip (juce::Graphics& g);
    void paintTakes (juce::Graphics& g);
    void paintVerdict (juce::Graphics& g);
    void paintRight (juce::Graphics& g);

    juce::Rectangle<float> stripRect() const { return { 238.0f, 24.0f, 410.0f, 40.0f }; }
    juce::Rectangle<float> cardRect (int i) const;
    int cardAt (juce::Point<float> p) const;
    int cardRows() const;
    float verdictTop() const;
    int verdictRows() const;
    bool takePlayable (int i) const;

    MasqueradeProcessor& typed;
    mum::Dsp::View view {};
    bool haveView = false;
    mum::Verdict verdict {};
    std::array<float, mum::kNumParams> lastParams {};
    bool dropHover = false;

    // the line
    double lineSeconds = 0.0;
    juce::uint64 lineStamp = 0;
    std::atomic<juce::uint64> lineGen { 1 };
    int lastMem = -1, lastCaptures = -1, lastDone = 0;
    juce::String lineName, status;
    double statusAt = -10.0;
    std::shared_ptr<const mum::LineReport> report;
    juce::uint32 reportSerialSeen = 0;

    // the takes
    std::vector<mum::TakeInfo> infos;
    std::vector<juce::File> files;
    juce::uint32 takesSerialSeen = 0;
    bool rendered = false, dirty = false, pendingPlay = false;
    double dirtyAt = 0.0;
    int selected = -1, hoverCard = -1, dragCard = -1;
    bool hoverStrip = false;
    juce::Point<float> lastMouse;
    int renderCount = 0;
    bool initialised = false;
    static constexpr float kVerdictRow = 20.0f;

    std::vector<std::unique_ptr<sk::ui::TextButton>> fixButtons;
    MasqueradeDropButton dropBtn { "DROP A LINE" };
    sk::ui::TextButton armBtn { "ARM INPUT" };
    MasqueradeRenderButton renderBtn;
    MasqueradeDice dice;

    sk::render::Renderer renderer, analyser;
    std::shared_ptr<Session> session;
    std::unique_ptr<juce::FileChooser> chooser;
};

//==============================================================================
class MasqueradeEditor : public sk::ui::Editor
{
public:
    explicit MasqueradeEditor (MasqueradeProcessor& p);

private:
    void footer (juce::StringArray& labels, juce::StringArray& values, juce::String& rightLabel, juce::String& rightValue) override;
    void openSettings();

    MasqueradeMap map;
    MasqueradeGear* gear = nullptr;
};
