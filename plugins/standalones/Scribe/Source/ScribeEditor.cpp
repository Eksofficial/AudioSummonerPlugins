#include "ScribeEditor.h"

namespace
{
    const juce::Colour bg (0xff15171c), panel (0xff1e2128), edge (0xff343a46), gold (0xffd9b45a), text (0xffe6e8ec), dim (0xff8a909c), bad (0xffe0605a);
}

// category results: "GUNRif   GUNS / RIFLE"
struct ScribeEditor::CatModel : juce::ListBoxModel
{
    ScribeEditor& ed;
    explicit CatModel (ScribeEditor& e) : ed (e) {}
    int getNumRows() override { return (int) ed.catHits.size(); }
    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool sel) override
    {
        if (row >= (int) ed.catHits.size()) return;
        const auto& e = sk::ucs::kList[ed.catHits[(size_t) row]];
        if (sel) { g.setColour (gold.withAlpha (0.25f)); g.fillRect (0, 0, w, h); }
        g.setColour (gold);
        g.setFont (juce::Font (juce::FontOptions (13.0f, juce::Font::bold)));
        g.drawText (e.id, 6, 0, 90, h, juce::Justification::centredLeft);
        g.setColour (text);
        g.setFont (juce::Font (juce::FontOptions (12.5f)));
        g.drawText (juce::String (e.category) + " / " + e.sub, 100, 0, w - 104, h, juce::Justification::centredLeft);
    }
    void selectedRowsChanged (int row) override
    {
        if (row < 0 || row >= (int) ed.catHits.size()) return;
        ed.proc.fields.catId = sk::ucs::kList[ed.catHits[(size_t) row]].id;
        ed.pushFields();
        ed.refreshPreview();
    }
};

static void setupField (juce::Component& parent, juce::TextEditor& t, juce::Label& l, const juce::String& name, const juce::String& tip)
{
    t.setColour (juce::TextEditor::backgroundColourId, panel);
    t.setColour (juce::TextEditor::textColourId, text);
    t.setColour (juce::TextEditor::outlineColourId, edge);
    t.setTooltip (tip);
    l.setText (name, juce::dontSendNotification);
    l.setColour (juce::Label::textColourId, dim);
    l.setFont (juce::Font (juce::FontOptions (12.0f)));
    parent.addAndMakeVisible (t);
    parent.addAndMakeVisible (l);
}

ScribeEditor::ScribeEditor (ScribeAudioProcessor& p) : juce::AudioProcessorEditor (&p), proc (p)
{
    setSize (760, 600);
    catModel = std::make_unique<CatModel> (*this);

    for (auto* b : { &renameTab, &exportTab, &browseBtn, &folderBtn, &goBtn, &clearBtn })
    {
        addAndMakeVisible (*b);
        b->setColour (juce::TextButton::buttonColourId, panel);
        b->setColour (juce::TextButton::textColourOffId, text);
    }
    renameTab.onClick = [this] { setMode (0); };
    exportTab.onClick = [this] { setMode (1); };
    browseBtn.onClick = [this] { browse(); };
    folderBtn.onClick = [this] { pickFolder(); };
    goBtn.onClick = [this] { if (mode == 0) runRename(); else toggleRecord(); };
    clearBtn.onClick = [this] { files.clear(); fxOverride.clear(); fileList.updateContent(); refreshPreview(); };

    setupField (*this, search, searchL, "Find a category", "Type a word: gun, door, footstep, wind. Matches the CatID, category and sub-category.");
    setupField (*this, userCat, userCatL, "User category (optional)", "Your own sub-category, written after the CatID with a hyphen.");
    setupField (*this, vendorCat, vendorCatL, "Vendor category (optional)", "A label before the FX name, with a hyphen.");
    setupField (*this, fx, fxL, "FX name", "A short description. Double-click a file in the list to give it its own.");
    setupField (*this, creator, creatorL, "Creator ID", "Your short ID (initials or company). Remembered between sessions.");
    setupField (*this, source, sourceL, "Source ID", "The library or project. Remembered between sessions.");
    setupField (*this, userData, userDataL, "User data (optional)", "Anything extra at the end of the name.");
    setupField (*this, startNum, startL, "First number", "Number of the first file (and of the next take when recording).");

    addAndMakeVisible (numbering);
    numbering.setColour (juce::ToggleButton::textColourId, text);
    numbering.setTooltip ("Adds 01, 02, 03... to the FX name. A single file is not numbered. Recordings are always numbered.");
    chosen.setColour (juce::Label::textColourId, gold);
    addAndMakeVisible (chosen);
    for (auto* l : { &folderL, &statusL, &dropL }) { addAndMakeVisible (*l); l->setColour (juce::Label::textColourId, dim); }
    dropL.setJustificationType (juce::Justification::centred);

    catList.setModel (catModel.get());
    catList.setRowHeight (20);
    catList.setColour (juce::ListBox::backgroundColourId, panel);
    addAndMakeVisible (catList);
    fileList.setModel (this);
    fileList.setRowHeight (22);
    fileList.setColour (juce::ListBox::backgroundColourId, panel);
    addAndMakeVisible (fileList);

    search.onTextChange = [this]
    {
        catHits = scribe::search (search.getText().toStdString());
        catList.updateContent();
        catList.repaint();
    };
    auto changed = [this] { pullFields(); refreshPreview(); };
    for (auto* t : { &userCat, &vendorCat, &fx, &creator, &source, &userData, &startNum }) t->onTextChange = changed;
    numbering.onClick = changed;

    pushFields();
    catHits = scribe::search ("");
    catList.updateContent();
    setMode (proc.mode);
    startTimerHz (4);
}

ScribeEditor::~ScribeEditor() { proc.saveRemembered(); }

void ScribeEditor::pushFields()
{
    const auto& f = proc.fields;
    userCat.setText (f.userCategory, false);
    vendorCat.setText (f.vendorCategory, false);
    fx.setText (f.fxName, false);
    creator.setText (f.creatorId, false);
    source.setText (f.sourceId, false);
    userData.setText (f.userData, false);
    startNum.setText (juce::String (f.startNumber), false);
    numbering.setToggleState (f.numbering, juce::dontSendNotification);
    const int i = sk::ucs::find (f.catId);
    chosen.setText (i < 0 ? "No category picked" : juce::String (sk::ucs::kList[i].id) + "   " + sk::ucs::kList[i].category + " / " + sk::ucs::kList[i].sub, juce::dontSendNotification);
    folderL.setText (proc.outputFolder.isEmpty() ? "No output folder chosen" : "Output: " + proc.outputFolder, juce::dontSendNotification);
}

void ScribeEditor::pullFields()
{
    auto& f = proc.fields;
    f.userCategory = userCat.getText().toStdString();
    f.vendorCategory = vendorCat.getText().toStdString();
    f.fxName = fx.getText().toStdString();
    f.creatorId = creator.getText().toStdString();
    f.sourceId = source.getText().toStdString();
    f.userData = userData.getText().toStdString();
    f.startNumber = juce::jlimit (0, 99999, startNum.getText().getIntValue());
    f.numbering = numbering.getToggleState();
    proc.saveRemembered();
}

void ScribeEditor::setMode (int m)
{
    mode = proc.mode = m;
    renameTab.setToggleState (m == 0, juce::dontSendNotification);
    exportTab.setToggleState (m == 1, juce::dontSendNotification);
    renameTab.setColour (juce::TextButton::buttonColourId, m == 0 ? gold.withAlpha (0.35f) : panel);
    exportTab.setColour (juce::TextButton::buttonColourId, m == 1 ? gold.withAlpha (0.35f) : panel);
    browseBtn.setVisible (m == 0);
    clearBtn.setVisible (m == 0);
    fileList.setVisible (true);
    goBtn.setButtonText (m == 0 ? "WRITE RENAMED COPIES" : (proc.isRecording() ? "STOP AND SAVE" : "RECORD"));
    dropL.setText (m == 0 ? "Drop WAV files here, or press Browse..." : "Audio passing through this plugin is recorded as 24-bit WAV.", juce::dontSendNotification);
    refreshPreview();
    resized();
    repaint();
}

juce::String ScribeEditor::nameFor (int index) const
{
    auto f = proc.fields;
    if (mode == 0 && index < (int) fxOverride.size() && fxOverride[(size_t) index].isNotEmpty())
        f.fxName = fxOverride[(size_t) index].toStdString();
    if (mode == 1) { f.startNumber += proc.takeCounter; return juce::String (scribe::build (f, 0, f.numbering ? 2 : 1)); }
    return juce::String (scribe::build (f, index, (int) files.size()));
}

void ScribeEditor::refreshPreview()
{
    const auto p = scribe::problem (proc.fields);
    std::vector<std::string> names;
    for (int i = 0; i < (int) files.size(); ++i) names.push_back (nameFor (i).toStdString());
    const auto clash = scribe::clashes (names);
    if (! p.empty()) setStatus (p, true);
    else if (! clash.empty()) setStatus ("Some names are identical. Turn numbering on or give those files their own FX name (double-click).", true);
    else if (mode == 1) setStatus ("Next take: " + nameFor (0) + ".wav");
    else setStatus (files.empty() ? "Waiting for files." : juce::String ((int) files.size()) + " file(s) ready.");
    fileList.repaint();
    goBtn.setEnabled (p.empty() && clash.empty() && (mode == 1 || ! files.empty()));
}

void ScribeEditor::setStatus (const juce::String& s, bool b) { status = s; statusBad = b; statusL.setText (s, juce::dontSendNotification); statusL.setColour (juce::Label::textColourId, b ? bad : dim); }

void ScribeEditor::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (row >= (int) files.size()) return;
    if (selected) { g.setColour (gold.withAlpha (0.2f)); g.fillRect (0, 0, w, h); }
    g.setFont (juce::Font (juce::FontOptions (12.0f)));
    g.setColour (dim);
    g.drawText (files[(size_t) row].getFileName(), 6, 0, w / 2 - 12, h, juce::Justification::centredLeft, true);
    g.setColour (text);
    g.drawText (juce::String (juce::CharPointer_UTF8 ("\xe2\x86\x92 ")) + nameFor (row) + ".wav", w / 2, 0, w / 2 - 6, h, juce::Justification::centredLeft, true);
}

void ScribeEditor::listBoxItemDoubleClicked (int row, const juce::MouseEvent&)
{
    if (row < 0 || row >= (int) files.size()) return;
    auto* w = new juce::AlertWindow ("FX name for this file", files[(size_t) row].getFileName() + " (leave empty to use the batch name)", juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("fx", fxOverride[(size_t) row]);
    w->addButton ("OK", 1);
    w->addButton ("Cancel", 0);
    juce::Component::SafePointer<ScribeEditor> self (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([self, row, w] (int r)
    {
        if (r == 1 && self != nullptr && row < (int) self->fxOverride.size())
        { self->fxOverride[(size_t) row] = w->getTextEditorContents ("fx"); self->refreshPreview(); }
    }), true);
}

void ScribeEditor::deleteKeyPressed (int row)
{
    if (row < 0 || row >= (int) files.size()) return;
    files.erase (files.begin() + row);
    fxOverride.erase (fxOverride.begin() + row);
    fileList.updateContent();
    refreshPreview();
}

bool ScribeEditor::isInterestedInFileDrag (const juce::StringArray& f)
{
    if (mode != 0) return false;
    for (auto& s : f) if (juce::File (s).hasFileExtension ("wav;WAV;wave")) return true;
    return false;
}

void ScribeEditor::filesDropped (const juce::StringArray& f, int, int) { addFiles (f); }

void ScribeEditor::addFiles (const juce::StringArray& list)
{
    for (auto& s : list)
    {
        juce::File f (s);
        if (f.isDirectory())
        {
            for (auto& c : f.findChildFiles (juce::File::findFiles, false, "*.wav")) { files.push_back (c); fxOverride.emplace_back(); }
        }
        else if (f.hasFileExtension ("wav;WAV;wave")) { files.push_back (f); fxOverride.emplace_back(); }
    }
    fileList.updateContent();
    refreshPreview();
}

void ScribeEditor::browse()
{
    chooser = std::make_unique<juce::FileChooser> ("Choose WAV files", juce::File(), "*.wav");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectMultipleItems | juce::FileBrowserComponent::canSelectFiles,
        [this] (const juce::FileChooser& c)
        {
            juce::StringArray a;
            for (auto& f : c.getResults()) a.add (f.getFullPathName());
            addFiles (a);
        });
}

void ScribeEditor::pickFolder()
{
    chooser = std::make_unique<juce::FileChooser> ("Output folder", juce::File (proc.outputFolder));
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
        [this] (const juce::FileChooser& c)
        {
            if (c.getResult().isDirectory()) { proc.outputFolder = c.getResult().getFullPathName(); proc.saveRemembered(); pushFields(); }
        });
}

void ScribeEditor::runRename()
{
    pullFields();
    if (proc.outputFolder.isEmpty()) { setStatus ("Choose an output folder first.", true); return; }
    const juce::File out (proc.outputFolder);
    if (! out.isDirectory() && ! out.createDirectory().wasOk()) { setStatus ("Cannot use that output folder.", true); return; }
    int done = 0, failed = 0;
    for (int i = 0; i < (int) files.size(); ++i)
    {
        const auto target = out.getChildFile (nameFor (i) + ".wav");
        // the originals are never touched; an existing file is never replaced
        if (target.exists() || target == files[(size_t) i] || ! files[(size_t) i].copyFileTo (target)) ++failed; else ++done;
    }
    setStatus (juce::String (done) + " copied" + (failed ? ", " + juce::String (failed) + " skipped (name already exists or copy failed)." : "."), failed > 0);
}

void ScribeEditor::toggleRecord()
{
    pullFields();
    if (! proc.isRecording())
    {
        if (proc.outputFolder.isEmpty()) { setStatus ("Choose an output folder first.", true); return; }
        const auto err = proc.startRecording (juce::File (proc.outputFolder));
        if (err.isNotEmpty()) { setStatus (err, true); return; }
    }
    else
    {
        const auto name = nameFor (0);
        const auto f = proc.stopRecording (name);
        setStatus (f.existsAsFile() ? "Saved " + f.getFileName() : "Nothing was saved.", ! f.existsAsFile());
    }
    setMode (1);
}

void ScribeEditor::timerCallback()
{
    if (mode == 1 && proc.isRecording())
        setStatus ("Recording " + juce::String (proc.recordedSeconds(), 1) + " s  ->  " + nameFor (0) + ".wav");
    const auto want = mode == 0 ? "WRITE RENAMED COPIES" : (proc.isRecording() ? "STOP AND SAVE" : "RECORD");
    if (goBtn.getButtonText() != want) goBtn.setButtonText (want);
}

void ScribeEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    g.setColour (gold);
    g.setFont (juce::Font (juce::FontOptions (20.0f, juce::Font::bold)));
    g.drawText ("SCRIBE", 14, 8, 200, 28, juce::Justification::centredLeft);
    g.setColour (dim);
    g.setFont (juce::Font (juce::FontOptions (12.0f)));
    g.drawText ("UCS file names. Audio passes through untouched.", 110, 8, 400, 28, juce::Justification::centredLeft);
    if (mode == 0)
    {
        g.setColour (edge);
        g.drawRect (dropL.getBounds().expanded (2), 1);
    }
}

void ScribeEditor::resized()
{
    auto r = getLocalBounds().reduced (14);
    r.removeFromTop (30);
    auto tabs = r.removeFromTop (28);
    renameTab.setBounds (tabs.removeFromLeft (150));
    tabs.removeFromLeft (6);
    exportTab.setBounds (tabs.removeFromLeft (150));
    r.removeFromTop (8);

    auto left = r.removeFromLeft (300);
    r.removeFromLeft (12);
    searchL.setBounds (left.removeFromTop (16));
    search.setBounds (left.removeFromTop (24));
    left.removeFromTop (4);
    chosen.setBounds (left.removeFromBottom (22));
    catList.setBounds (left);

    auto row = [&r] (juce::Label& l, juce::Component& c)
    {
        l.setBounds (r.removeFromTop (15));
        c.setBounds (r.removeFromTop (24));
        r.removeFromTop (4);
    };
    row (fxL, fx);
    row (creatorL, creator);
    row (sourceL, source);
    row (userCatL, userCat);
    row (vendorCatL, vendorCat);
    row (userDataL, userData);
    auto nr = r.removeFromTop (24);
    numbering.setBounds (nr.removeFromLeft (150));
    startL.setBounds (nr.removeFromLeft (80));
    startNum.setBounds (nr.removeFromLeft (60));

    auto bottom = getLocalBounds().reduced (14);
    auto btns = bottom.removeFromBottom (32);
    statusL.setBounds (bottom.removeFromBottom (20));
    folderL.setBounds (bottom.removeFromBottom (20));
    folderBtn.setBounds (btns.removeFromLeft (130));
    btns.removeFromLeft (6);
    browseBtn.setBounds (btns.removeFromLeft (90));
    btns.removeFromLeft (6);
    clearBtn.setBounds (btns.removeFromLeft (90));
    goBtn.setBounds (btns.removeFromRight (220));
    bottom.removeFromBottom (6);
    const int listTop = 330;
    dropL.setBounds (bottom.removeFromTop (juce::jmax (0, listTop - bottom.getY() - 8)).withHeight (0));
    auto lst = bottom.withTop (listTop);
    if (mode == 0) { dropL.setBounds (lst.removeFromTop (22)); fileList.setBounds (lst); }
    else { dropL.setBounds (lst.removeFromTop (22)); fileList.setBounds (lst.withHeight (0)); }
}
