#pragma once

#include "ScribeProcessor.h"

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
        void paintButton (juce::Graphics&, bool over, bool down) override;
    };
    struct CatModel;

    int getNumRows() override { return (int) files.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
    void deleteKeyPressed (int row) override;

    void timerCallback() override;
    void pullFields();
    void pushFields();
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

    Btn renameTab { "RENAME" }, exportTab { "EXPORT" }, browseBtn { "BROWSE" }, folderBtn { "FOLDER" }, goBtn { "WRITE COPIES" }, clearBtn { "CLEAR" };
    juce::TextEditor search, userCat, vendorCat, fx, creator, source, userData, startNum;
    juce::ToggleButton numbering { "Number the files" };
    juce::ListBox catList, fileList;
    std::unique_ptr<CatModel> catModel;
    std::vector<int> catHits;
    std::unique_ptr<juce::FileChooser> chooser;

    std::vector<std::pair<juce::String, juce::Rectangle<int>>> captions;
    juce::Rectangle<int> ribbonR, zoneR, leftR, rightR;
    juce::String status, folderText, chosenText;
    bool statusBad = false, dragOver = false;
    int mode = 0;
    double stampStart = -10.0;
    juce::String stampLine;
};
