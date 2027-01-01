#pragma once

#include "ScribeProcessor.h"
#include "SummonerKit/SkTactile.h"
#include "SummonerKit/SkExtras.h"
#include "ScribeWav.h"

// Scribe's window, in the Grimoire look: category search, name fields, a colour-coded ribbon of the next file name,
// a drop zone (RENAME) and a recorder (EXPORT).
class ScribeEditor : public juce::AudioProcessorEditor,
                     public juce::FileDragAndDropTarget,
                     private juce::ListBoxModel,
                     private juce::Timer
{
public:
    explicit ScribeEditor (ScribeAudioProcessor&);
    ~ScribeEditor() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;     // the wax seal
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dragOver = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dragOver = false; repaint(); }
    void filesDropped (const juce::StringArray& files, int, int) override;

private:
    // a small button in the Grimoire style
    struct Btn : juce::Button
    {
        bool primary = false, lit = false;
        explicit Btn (const juce::String& t) : juce::Button (t) {}
        sk::tactile::CornerFx corners { *this };
        void paintButton (juce::Graphics&, bool over, bool down) override;
    };
    struct CatModel;

    int getNumRows() override { return (int) files.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
    void deleteKeyPressed (int row) override;
    void selectedRowsChanged (int) override { repaint(); }

    void timerCallback() override;
    void pullFields();
    void pushFields();
    void presetMenu();                                     // your own presets of the name fields
    void savePreset (const juce::String& name);
    void loadPreset (const juce::String& name);
    void setMode (int m);
    void addFiles (const juce::StringArray&);
    void browse();
    void pickFolder();
    void runRename();
    void toggleRecord();
    juce::String nameFor (int index) const;
    void refreshPreview();
    void setStatus (const juce::String&, bool bad = false);
    void stamp (const juce::String& line);
    void drawRibbon (juce::Graphics&, juce::Rectangle<float>);

    ScribeAudioProcessor& proc;
    std::vector<juce::File> files;
    std::vector<juce::String> fxOverride;

    Btn presetsBtn { "PRESETS" };
    sk::extra::UserPresets userPresets { "Scribe" };
    Btn renameTab { "RENAME" }, exportTab { "EXPORT" }, checkTab { "CHECK" }, fxFromBtn { "FX FROM FILES" }, browseBtn { "BROWSE" }, folderBtn { "FOLDER" }, goBtn { "WRITE COPIES" }, clearBtn { "CLEAR" };
    juce::TextEditor search, userCat, vendorCat, fx, creator, source, userData, startNum, description, keywords;
    juce::ToggleButton numbering { "Number the files" }, metaToggle { "Write the fields into the file (iXML)" };
    juce::ListBox catList, fileList;
    std::unique_ptr<CatModel> catModel;
    std::vector<int> catHits;
    std::unique_ptr<juce::FileChooser> chooser;

    std::vector<std::pair<juce::String, juce::Rectangle<int>>> captions;
    juce::Rectangle<int> ribbonR, zoneR, leftR, rightR;
    std::vector<scribe::Lint> lints;                           // CHECK tab, one per file
    std::vector<std::pair<int, juce::Rectangle<int>>> chipHits;   // category chips: list index, area
    void mouseDown (const juce::MouseEvent&) override;
    void pickCategory (int listIndex);
    void sendBadToRename();
    void applyMeta (const juce::File& wav);
    juce::String firstStem() const;
    juce::String status, folderText, chosenText;
    bool statusBad = false, dragOver = false;
    int mode = 0;
    double stampStart = -10.0;
    juce::String stampLine;
};
