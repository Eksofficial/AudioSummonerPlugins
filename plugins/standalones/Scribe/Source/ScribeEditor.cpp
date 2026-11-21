#include "ScribeEditor.h"
#include "Grimoire.h"
#include <cmath>

namespace
{
    using namespace grimoire::col;
    const juce::Colour kRibbonColours[] = { bone, fg, ember, emberHi, blood };

    void styleEditor (juce::Component& parent, juce::TextEditor& t, const juce::String& tip)
    {
        t.setColour (juce::TextEditor::backgroundColourId, bg);
        t.setColour (juce::TextEditor::textColourId, fg);
        t.setColour (juce::TextEditor::outlineColourId, line);
        t.setColour (juce::TextEditor::focusedOutlineColourId, ember);
        t.setColour (juce::TextEditor::highlightColourId, ember.withAlpha (0.35f));
        t.setColour (juce::CaretComponent::caretColourId, emberHi);
        t.setFont (grimoire::body (15.0f));
        t.setIndents (6, 4);
        t.setTooltip (tip);
        parent.addAndMakeVisible (t);
    }
}

void ScribeEditor::Btn::paintButton (juce::Graphics& g, bool over, bool down)
{
    auto r = getLocalBounds().toFloat();
    if (! isEnabled()) g.setOpacity (0.4f);
    if (lit) { g.setColour (ember.withAlpha (0.28f)); g.fillRoundedRectangle (r.reduced (0.5f), 2.0f); }
    grimoire::button (g, down ? r.translated (0, 1) : r, getButtonText(), primary, over || down, 14.0f);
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
        if (sel) { g.setColour (ember.withAlpha (0.22f)); g.fillRect (0, 0, w, h); }
        g.setColour (bone);
        g.setFont (grimoire::display (14.0f));
        g.drawText (e.id, 8, 0, 92, h, juce::Justification::centredLeft);
        g.setColour (fg);
        g.setFont (grimoire::body (13.0f));
        g.drawText (juce::String (e.category).toLowerCase() + "  /  " + juce::String (e.sub).toLowerCase(), 104, 0, w - 108, h, juce::Justification::centredLeft, true);
    }
    void selectedRowsChanged (int row) override
    {
        if (row < 0 || row >= (int) ed.catHits.size()) return;
        ed.proc.fields.catId = sk::ucs::kList[ed.catHits[(size_t) row]].id;
        ed.pushFields();
        ed.refreshPreview();
    }
};

ScribeEditor::ScribeEditor (ScribeAudioProcessor& p) : juce::AudioProcessorEditor (&p), proc (p)
{
    setSize (780, 620);
    catModel = std::make_unique<CatModel> (*this);

    for (auto* b : { &renameTab, &exportTab, &browseBtn, &folderBtn, &goBtn, &clearBtn }) addAndMakeVisible (*b);
    goBtn.primary = true;
    renameTab.onClick = [this] { setMode (0); };
    exportTab.onClick = [this] { setMode (1); };
    browseBtn.onClick = [this] { browse(); };
    folderBtn.onClick = [this] { pickFolder(); };
    goBtn.onClick = [this] { if (mode == 0) runRename(); else toggleRecord(); };
    clearBtn.onClick = [this] { files.clear(); fxOverride.clear(); fileList.updateContent(); refreshPreview(); };

    styleEditor (*this, search, "Type a word: gun, door, footstep, wind. Matches the CatID, category and sub-category.");
    styleEditor (*this, fx, "A short description of the sound. Double-click a file in the list to give it its own.");
    styleEditor (*this, creator, "Your short ID (initials or company). Remembered between sessions.");
    styleEditor (*this, source, "The library or project. Remembered between sessions.");
    styleEditor (*this, userCat, "Optional. Your own sub-category, written after the CatID with a hyphen.");
    styleEditor (*this, vendorCat, "Optional. A label before the FX name, with a hyphen.");
    styleEditor (*this, userData, "Optional. Anything extra at the end of the name.");
    styleEditor (*this, startNum, "Number of the first file (and the next take when recording).");
    startNum.setInputRestrictions (5, "0123456789");

    addAndMakeVisible (numbering);
    numbering.setColour (juce::ToggleButton::textColourId, fg);
    numbering.setColour (juce::ToggleButton::tickColourId, ember);
    numbering.setColour (juce::ToggleButton::tickDisabledColourId, muted);
    numbering.setTooltip ("Adds 01, 02, 03... to the FX name. A single file is not numbered. Recordings are always numbered.");

    for (auto* l : { &catList, &fileList })
    {
        l->setColour (juce::ListBox::backgroundColourId, bg);
        l->setColour (juce::ListBox::outlineColourId, line);
        l->setOutlineThickness (1);
        addAndMakeVisible (*l);
    }
    catList.setModel (catModel.get());
    catList.setRowHeight (24);
    fileList.setModel (this);
    fileList.setRowHeight (24);

    search.onTextChange = [this] { catHits = scribe::search (search.getText().toStdString()); catList.updateContent(); catList.repaint(); };
    auto changed = [this] { pullFields(); refreshPreview(); };
    for (auto* t : { &userCat, &vendorCat, &fx, &creator, &source, &userData, &startNum }) t->onTextChange = changed;
    numbering.onClick = changed;

    pushFields();
    catHits = scribe::search ("");
    catList.updateContent();
    setMode (proc.mode);
    startTimerHz (30);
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
    chosenText = i < 0 ? "No category yet. Search on the left and click one." : juce::String (sk::ucs::kList[i].category).toLowerCase() + "  /  " + juce::String (sk::ucs::kList[i].sub).toLowerCase();
    folderText = proc.outputFolder.isEmpty() ? "No output folder chosen" : proc.outputFolder;
    repaint();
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
    renameTab.lit = m == 0;
    exportTab.lit = m == 1;
    for (auto* b : { &browseBtn, &clearBtn }) b->setVisible (m == 0);
    fileList.setVisible (m == 0);
    refreshPreview();
    resized();
    repaint();
}

juce::String ScribeEditor::nameFor (int index) const
{
    auto f = proc.fields;
    if (mode == 0 && index < (int) fxOverride.size() && fxOverride[(size_t) index].isNotEmpty())
        f.fxName = fxOverride[(size_t) index].toStdString();
    // a recording is a single file; with numbering on it still gets its take number (the count of 2 asks for one)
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
    else if (! clash.empty()) setStatus ("Two files would get the same name. Turn numbering on, or double-click one and give it its own FX name.", true);
    else if (mode == 1) setStatus (proc.isRecording() ? status : "Ready. The next take is the name above.");
    else setStatus (files.empty() ? "Nothing to scribe yet. Drop some WAVs." : juce::String ((int) files.size()) + (files.size() == 1 ? " file" : " files") + " ready to scribe.");
    goBtn.setEnabled (p.empty() && clash.empty() && (mode == 1 || ! files.empty()));
    fileList.setVisible (mode == 0 && ! files.empty());
    fileList.repaint();
    repaint();
}

void ScribeEditor::setStatus (const juce::String& s, bool b) { status = s; statusBad = b; repaint (0, getHeight() - 60, getWidth(), 24); }

void ScribeEditor::stamp (const juce::String& line) { stampLine = line; stampStart = juce::Time::getMillisecondCounterHiRes() * 0.001; }

void ScribeEditor::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (row >= (int) files.size()) return;
    if (selected) { g.setColour (ember.withAlpha (0.2f)); g.fillRect (0, 0, w, h); }
    g.setFont (grimoire::body (13.0f));
    g.setColour (muted);
    g.drawText (files[(size_t) row].getFileName(), 8, 0, w / 2 - 22, h, juce::Justification::centredLeft, true);
    g.setColour (ember);
    g.drawText (">", w / 2 - 14, 0, 12, h, juce::Justification::centred);
    g.setColour (fxOverride[(size_t) row].isNotEmpty() ? bone : fg);
    g.drawText (nameFor (row) + ".wav", w / 2, 0, w / 2 - 6, h, juce::Justification::centredLeft, true);
}

void ScribeEditor::listBoxItemDoubleClicked (int row, const juce::MouseEvent&)
{
    if (row < 0 || row >= (int) files.size()) return;
    auto* w = new juce::AlertWindow ("FX name for this file", files[(size_t) row].getFileName() + "  (empty = use the batch name)", juce::MessageBoxIconType::NoIcon);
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
    for (auto& s : f) if (juce::File (s).hasFileExtension ("wav;WAV;wave") || juce::File (s).isDirectory()) return true;
    return false;
}

void ScribeEditor::filesDropped (const juce::StringArray& f, int, int) { dragOver = false; addFiles (f); }

void ScribeEditor::addFiles (const juce::StringArray& list)
{
    for (auto& s : list)
    {
        juce::File f (s);
        if (f.isDirectory())
            for (auto& c : f.findChildFiles (juce::File::findFiles, false, "*.wav")) { files.push_back (c); fxOverride.emplace_back(); }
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
    setStatus (juce::String (done) + " copied" + (failed ? ", " + juce::String (failed) + " skipped (the name already exists, or the copy failed)." : ". The originals are untouched."), failed > 0);
    if (done > 0) stamp (juce::String (done) + (done == 1 ? " scribed" : " scribed"));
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
        const auto f = proc.stopRecording (nameFor (0));
        setStatus (f.existsAsFile() ? "Saved " + f.getFileName() : "Nothing was saved.", ! f.existsAsFile());
        if (f.existsAsFile()) stamp ("take saved");
    }
    setMode (1);
}

void ScribeEditor::timerCallback()
{
    const auto want = mode == 0 ? "WRITE COPIES" : (proc.isRecording() ? "STOP AND SAVE" : "RECORD");
    if (goBtn.getButtonText() != want) goBtn.setButtonText (want);
    const bool stamping = juce::Time::getMillisecondCounterHiRes() * 0.001 - stampStart < 1.6;
    if (mode == 1 && proc.isRecording()) setStatus ("Recording " + juce::String (proc.recordedSeconds(), 1) + " s");
    if (stamping || dragOver || (mode == 1 && proc.isRecording())) repaint();
    else if (mode == 1) repaint (zoneR);     // the meter falls back
}

// the next file name, each field in its own colour, shrunk to fit
void ScribeEditor::drawRibbon (juce::Graphics& g, juce::Rectangle<float> r)
{
    grimoire::panel (g, r, 3.0f);
    const bool ok = scribe::problem (proc.fields).empty();
    auto name = ok ? nameFor (0) : juce::String();
    if (! ok)
    {
        g.setColour (muted);
        g.setFont (grimoire::italic (17.0f));
        g.drawText ("Pick a category and fill in the fields: the name builds itself here.", r.reduced (14, 0), juce::Justification::centredLeft);
        return;
    }
    juce::StringArray parts;
    parts.addTokens (name, "_", "");
    float size = 24.0f, total = 0.0f;
    auto width = [&] (float s)
    {
        float w = 0;
        for (int i = 0; i < parts.size(); ++i)
            w += juce::GlyphArrangement::getStringWidth (grimoire::display (s), parts[i]) + (i + 1 < parts.size() ? juce::GlyphArrangement::getStringWidth (grimoire::display (s), "_") : 0)
                 + 0.0f;
        return w + juce::GlyphArrangement::getStringWidth (grimoire::display (s), ".wav");
    };
    while (size > 12.0f && (total = width (size)) > r.getWidth() - 28.0f) size -= 1.0f;
    auto font = grimoire::display (size);
    g.setFont (font);
    float x = r.getX() + 14.0f;
    const float y = r.getY(), h = r.getHeight();
    for (int i = 0; i < parts.size(); ++i)
    {
        const float w = juce::GlyphArrangement::getStringWidth (font, parts[i]);
        g.setColour (kRibbonColours[juce::jmin (i, 4)]);
        g.drawText (parts[i], juce::Rectangle<float> (x, y, w + 2, h), juce::Justification::centredLeft, false);
        x += w;
        if (i + 1 < parts.size())
        {
            g.setColour (line.brighter (0.4f));
            g.drawText ("_", juce::Rectangle<float> (x, y, 30, h), juce::Justification::centredLeft, false);
            x += juce::GlyphArrangement::getStringWidth (font, "_");
        }
    }
    g.setColour (muted);
    g.drawText (".wav", juce::Rectangle<float> (x, y, 80, h), juce::Justification::centredLeft, false);
}

void ScribeEditor::paint (juce::Graphics& g)
{
    grimoire::background (g, getLocalBounds().toFloat());
    grimoire::title (g, "Scribe, ", "the namer", juce::Rectangle<float> (18, 10, 300, 34), 26.0f);
    g.setColour (muted);
    g.setFont (grimoire::italic (14.0f));
    g.drawText ("Every sound gets its proper name.", 290, 14, 230, 26, juce::Justification::centredLeft);
    grimoire::ornament (g, 14, (float) getWidth() - 14, 52);

    drawRibbon (g, ribbonR.toFloat());

    grimoire::heading (g, "CATEGORY", (float) leftR.getX(), (float) leftR.getY() - 22, (float) leftR.getWidth());
    grimoire::heading (g, "THE NAME", (float) rightR.getX(), (float) rightR.getY() - 22, (float) rightR.getWidth(), bone);
    g.setFont (grimoire::italic (13.0f));
    g.setColour (chosenText.startsWith ("No") ? muted : bone);
    g.drawFittedText (chosenText, leftR.getX(), leftR.getBottom() + 4, leftR.getWidth(), 20, juce::Justification::centredLeft, 1);

    g.setColour (muted);
    g.setFont (grimoire::display (12.0f));
    for (auto& c : captions) g.drawText (c.first, c.second, juce::Justification::centredLeft, false);

    // the lower right: drop zone with the file list, or the recorder
    const auto z = zoneR.toFloat();
    const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
    if (mode == 0)
    {
        if (files.empty())
        {
            const float pulse = dragOver ? 1.0f : 0.5f + 0.5f * (float) std::sin (now * 2.0);
            g.setColour (ember.withAlpha (dragOver ? 0.20f : 0.04f + 0.04f * pulse));
            g.fillRoundedRectangle (z, 4.0f);
            juce::Path p; p.addRoundedRectangle (z.reduced (1.0f), 4.0f);
            juce::Path dashed; const float dl[] = { 7.0f, 5.0f };
            juce::PathStrokeType (1.5f).createDashedStroke (dashed, p, dl, 2);
            g.setColour (ember.withAlpha (dragOver ? 1.0f : 0.45f + 0.25f * pulse));
            g.fillPath (dashed);
            grimoire::star (g, z.getCentreX(), z.getCentreY() - 24, dragOver ? 14.0f : 10.0f + 2.0f * pulse, dragOver ? emberHi : ember);
            g.setColour (fg);
            g.setFont (grimoire::display (18.0f));
            g.drawText (dragOver ? "Let go. They are ours now." : "Drop your WAV files here", z.withTrimmedTop (z.getHeight() * 0.5f - 8).withHeight (26), juce::Justification::centred);
            g.setColour (muted);
            g.setFont (grimoire::italic (14.0f));
            g.drawText ("or a whole folder, or press BROWSE. Copies only: the originals are never touched.", z.withTrimmedTop (z.getHeight() * 0.5f + 20).withHeight (22), juce::Justification::centred);
        }
        else if (dragOver)
        {
            g.setColour (ember.withAlpha (0.12f)); g.fillRoundedRectangle (z, 4.0f);
        }
    }
    else
    {
        grimoire::panel (g, z, 4.0f);
        const bool rec = proc.isRecording();
        const auto c = z.getCentre().translated (-z.getWidth() * 0.25f, -8.0f);
        if (rec)
        {
            const float pulse = 0.5f + 0.5f * (float) std::sin (now * 5.0);
            for (int i = 3; i >= 1; --i)
            { g.setColour (blood.withAlpha (0.10f * pulse * (float) (4 - i))); g.fillEllipse (c.x - 22.0f - i * 6, c.y - 22.0f - i * 6, 44.0f + i * 12, 44.0f + i * 12); }
        }
        g.setColour (rec ? blood.brighter (0.2f) : line.brighter (0.3f));
        g.fillEllipse (c.x - 20, c.y - 20, 40, 40);
        g.setColour (rec ? fg : muted);
        g.setFont (grimoire::display (rec ? 34.0f : 20.0f));
        g.drawText (rec ? juce::String (proc.recordedSeconds(), 1) + " s" : "Ready", juce::Rectangle<float> (c.x + 36, c.y - 24, 200, 48), juce::Justification::centredLeft);
        // level meter
        const auto m = juce::Rectangle<float> (z.getX() + 24, z.getBottom() - 56, z.getWidth() - 48, 12);
        g.setColour (bg); g.fillRoundedRectangle (m, 2.0f);
        const float lvl = juce::jlimit (0.0f, 1.0f, std::pow (proc.peakLevel(), 0.5f));
        g.setGradientFill (juce::ColourGradient (bone, m.getX(), 0, blood, m.getRight(), 0, false));
        g.fillRoundedRectangle (m.withWidth (m.getWidth() * lvl), 2.0f);
        g.setColour (line); g.drawRoundedRectangle (m, 2.0f, 1.0f);
        g.setColour (muted); g.setFont (grimoire::italic (13.0f));
        g.drawText ("Whatever plays through this track is recorded as 24-bit WAV, and passes on untouched.", z.withTrimmedTop (z.getHeight() - 34).reduced (20, 0), juce::Justification::centredLeft);
    }

    // folder and status
    g.setColour (muted);
    g.setFont (grimoire::body (13.0f));
    const int folderRight = (mode == 0 ? browseBtn.getX() : goBtn.getX()) - 10;
    g.drawFittedText (folderText, 150, getHeight() - 92 + 3, folderRight - 150, 22, juce::Justification::centredLeft, 1);
    g.setColour (statusBad ? emberHi : fg.withAlpha (0.85f));
    g.setFont (grimoire::italic (15.0f));
    g.drawFittedText (status, 18, getHeight() - 58, getWidth() - 36, 22, juce::Justification::centredLeft, 1);
    g.setColour (muted.withAlpha (0.7f));
    g.setFont (grimoire::italic (12.0f));
    g.drawText ("Made by Audio Summoner  |  UCS v8.2.1 category list", 18, getHeight() - 26, getWidth() - 36, 18, juce::Justification::centredRight);
}

// the wax seal that stamps down after a write
void ScribeEditor::paintOverChildren (juce::Graphics& g)
{
    const double t = juce::Time::getMillisecondCounterHiRes() * 0.001 - stampStart;
    if (t < 0 || t > 1.6) return;
    const float drop = t < 0.18 ? 1.0f + (float) (0.18 - t) * 5.0f : 1.0f;      // comes down from larger
    const float a = t < 1.1 ? 1.0f : (float) (1.0 - (t - 1.1) / 0.5);
    const auto c = zoneR.getCentre().toFloat();
    const float r = 54.0f * drop;
    g.setColour (juce::Colours::black.withAlpha (0.35f * a)); g.fillEllipse (c.x - r + 3, c.y - r + 5, r * 2, r * 2);
    g.setColour (blood.withAlpha (a)); g.fillEllipse (c.x - r, c.y - r, r * 2, r * 2);
    g.setColour (blood.brighter (0.4f).withAlpha (a)); g.drawEllipse (c.x - r * 0.82f, c.y - r * 0.82f, r * 1.64f, r * 1.64f, 2.0f);
    grimoire::star (g, c.x, c.y - 8 * drop, 20.0f * drop, bone.withAlpha (a));
    g.setColour (bone.withAlpha (a));
    g.setFont (grimoire::display (14.0f * drop));
    g.drawText (stampLine.toUpperCase(), juce::Rectangle<float> (c.x - r, c.y + 14 * drop, r * 2, 22), juce::Justification::centred);
}

void ScribeEditor::resized()
{
    const int W = getWidth(), H = getHeight(), m = 18;
    auto head = juce::Rectangle<int> (W - m - 230, 12, 230, 30);
    renameTab.setBounds (head.removeFromLeft (110));
    exportTab.setBounds (head.removeFromRight (110));

    ribbonR = { m, 64, W - 2 * m, 50 };

    leftR = { m, 150, 300, H - 150 - 112 };
    search.setBounds (leftR.getX(), leftR.getY(), leftR.getWidth(), 28);
    catList.setBounds (leftR.getX(), leftR.getY() + 34, leftR.getWidth(), leftR.getHeight() - 34 - 26);
    leftR.setHeight (leftR.getHeight() - 26);                       // the chosen-category line sits under the list

    rightR = { m + 300 + 18, 150, W - 2 * m - 300 - 18, 0 };
    captions.clear();
    int y = rightR.getY();
    const int x = rightR.getX(), w = rightR.getWidth(), half = (w - 10) / 2;
    auto cap = [this] (const juce::String& s, int cx, int cy, int cw) { captions.push_back ({ s, { cx, cy, cw, 14 } }); };
    cap ("FX NAME", x, y, w);                                  fx.setBounds (x, y + 15, w, 28);                    y += 50;
    cap ("CREATOR ID", x, y, half);                            creator.setBounds (x, y + 15, half, 28);
    cap ("SOURCE ID", x + half + 10, y, half);                 source.setBounds (x + half + 10, y + 15, half, 28);  y += 50;
    cap ("USER CATEGORY (OPTIONAL)", x, y, half);              userCat.setBounds (x, y + 15, half, 28);
    cap ("VENDOR CATEGORY (OPTIONAL)", x + half + 10, y, half); vendorCat.setBounds (x + half + 10, y + 15, half, 28); y += 50;
    cap ("USER DATA (OPTIONAL)", x, y, half);                  userData.setBounds (x, y + 15, half, 28);
    cap ("FIRST NUMBER", x + half + 10, y, 90);                startNum.setBounds (x + half + 10, y + 15, 70, 28);
    numbering.setBounds (x + half + 90, y + 15, half - 80, 28);
    y += 54;
    rightR.setHeight (y - rightR.getY());
    zoneR = { x, y, w, H - 112 - y - 6 };
    fileList.setBounds (mode == 0 ? zoneR : juce::Rectangle<int>());
    fileList.setVisible (mode == 0 && ! files.empty());

    auto row = juce::Rectangle<int> (m, H - 92, W - 2 * m, 28);
    folderBtn.setBounds (row.removeFromLeft (120));
    goBtn.setBounds (row.removeFromRight (190));
    browseBtn.setBounds (W - m - 190 - 8 - 90 - 8 - 80, H - 92, 80, 28);
    clearBtn.setBounds (W - m - 190 - 8 - 90, H - 92, 90, 28);
}
