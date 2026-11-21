#pragma once

#include "ScribeProcessor.h"

// Scribe's window: category search, name fields, a live list of output names, a drop zone (RENAME) and a recorder (EXPORT).
class ScribeEditor : public juce::AudioProcessorEditor,
                     public juce::FileDragAndDropTarget,
                     private juce::ListBoxModel,
                     private juce::Timer
{
public:
    explicit ScribeEditor (ScribeAudioProcessor&);
    ~ScribeEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int, int) override;

private:
    struct CatModel;                                   // the category result list

    // ListBoxModel for the file list
    int getNumRows() override { return files.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
    void deleteKeyPressed (int row) override;

    void timerCallback() override;
    void pullFields();                // text boxes -> processor fields
    void pushFields();
    void setMode (int m);
    void addFiles (const juce::StringArray&);
    void browse();
    void pickFolder();
    void runRename();
    void toggleRecord();
    juce::String nameFor (int index) const;         // output name for file index (no extension)
    void refreshPreview();
    void setStatus (const juce::String&, bool bad = false);

    ScribeAudioProcessor& proc;
    std::vector<juce::File> files;
    std::vector<juce::String> fxOverride;           // per-file FX name, empty = use the batch one

    juce::TextButton renameTab { "RENAME FILES" }, exportTab { "EXPORT (RECORD)" };
    juce::TextEditor search, userCat, vendorCat, fx, creator, source, userData, startNum;
    juce::Label searchL, userCatL, vendorCatL, fxL, creatorL, sourceL, userDataL, startL, chosen;
    juce::ToggleButton numbering { "Number files" };
    juce::ListBox catList, fileList;
    std::unique_ptr<CatModel> catModel;
    std::vector<int> catHits;
    juce::TextButton browseBtn { "Browse..." }, folderBtn { "Output folder..." }, goBtn { "WRITE RENAMED COPIES" }, clearBtn { "Clear list" };
    juce::Label folderL, statusL, dropL;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String status;
    bool statusBad = false;
    int mode = 0;
};
