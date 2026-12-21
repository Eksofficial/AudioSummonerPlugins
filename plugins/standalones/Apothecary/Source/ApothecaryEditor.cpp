#include "ApothecaryEditor.h"

using namespace apo;

namespace
{
    constexpr int kW = ApothecaryAudioProcessorEditor::designW;

    // window plan (design pixels)
    const juce::Rectangle<float> doctorR  (14.0f, 48.0f, 432.0f, 230.0f);
    const juce::Rectangle<float> balanceR (454.0f, 48.0f, 532.0f, 230.0f);
    const juce::Rectangle<float> metersR  (14.0f, 286.0f, 286.0f, 236.0f);
    const juce::Rectangle<float> macrosR  (308.0f, 286.0f, 424.0f, 236.0f);
    const juce::Rectangle<float> specR    (740.0f, 286.0f, 246.0f, 236.0f);
    const juce::Rectangle<float> glueR    (14.0f, 530.0f, 236.0f, 144.0f);
    const juce::Rectangle<float> stripsR  (258.0f, 530.0f, 728.0f, 144.0f);
    const juce::Rectangle<float> bottomR  (14.0f, 682.0f, 972.0f, 66.0f);

    constexpr float kIssueY = 62.0f, kIssuePitch = 27.0f;   // doctor rows (from the panel top)
    constexpr float kFixW = 140.0f;

    // fixed decimals (juce::String (float, 0) would print every digit)
    juce::String fixed (float v, int dp) { return juce::String::formatted ("%.*f", dp, (double) v); }
    juce::String signedStr (float v, int dp = 1) { return juce::String::formatted ("%+.*f", dp, (double) v); }
    juce::String dbStr (float v, int dp = 1) { return v <= -119.0f ? juce::String ("-inf") : fixed (v, dp); }
    juce::String lufsStr (float v) { return v <= -70.0f ? juce::String ("--") : juce::String (v, 1); }
    float frac01 (float v, float lo, float hi) { return juce::jlimit (0.0f, 1.0f, (v - lo) / (hi - lo)); }

    juce::Font hintFont (float h) { return grimoire::on() ? grimoire::italic (h + 3.0f) : fab::sans (h); }

    const char* channelName (int nCh, int c)
    {
        if (nCh == 1) return "M";
        static const char* n6[] = { "L", "R", "C", "LFE", "Ls", "Rs", "", "" };
        static const char* n8[] = { "L", "R", "C", "LFE", "Lss", "Rss", "Lsr", "Rsr" };
        return nCh == 8 ? n8[c] : n6[c];
    }

    juce::String layoutName (int n)
    {
        switch (n) { case 1: return "Mono"; case 2: return "Stereo"; case 6: return "5.1"; case 8: return "7.1"; default: return juce::String (n) + " ch"; }
    }

    // the band(s) a spectral issue points at (for marking the balance view)
    void issueBands (const Issue& is, bool* out)
    {
        auto bandOf = [] (float hz) { for (int b = 0; b < kNumBands; ++b) if (hz < kBandEdges[b + 1]) return b; return kNumBands - 1; };
        switch (is.kind)
        {
            case kIssueRumble:    out[bRumble] = true; break;
            case kIssueBoom:      out[is.freqHz > 0.0f ? bandOf (is.freqHz) : bBass] = true; break;
            case kIssueMud:       out[bMud] = true; break;
            case kIssueBoxy:      out[bBoxy] = true; break;
            case kIssueHarsh:     out[bHarsh] = true; break;
            case kIssueSibilance: out[bSibilance] = true; break;
            case kIssueThin:      out[bSub] = out[bBass] = true; break;
            case kIssueDull:      out[bBrilliance] = out[bAir] = true; break;
            default: break;
        }
    }
}

//==============================================================================
void apDrawEqCurve (juce::Graphics& g, juce::Rectangle<float> r, const ApothecaryAudioProcessor& proc, int group, float rangeDb, bool grid)
{
    const double fs = juce::jmax (44100.0, proc.getAnalysis().sampleRate);
    auto v = [&] (int f) { return (double) proc.value (gp (group, f)); };
    dsp::BQ bq[4]; bool on[4] = { v (gfLowDb) != 0.0, v (gfB1Db) != 0.0, v (gfB2Db) != 0.0, v (gfHighDb) != 0.0 };
    if (on[0]) bq[0] = dsp::lowShelf (fs, v (gfLowHz), v (gfLowDb));
    if (on[1]) bq[1] = dsp::peaking (fs, v (gfB1Hz), v (gfB1Q), v (gfB1Db));
    if (on[2]) bq[2] = dsp::peaking (fs, v (gfB2Hz), v (gfB2Q), v (gfB2Db));
    if (on[3]) bq[3] = dsp::highShelf (fs, v (gfHighHz), v (gfHighDb));
    const float trim = (float) v (gfTrim);

    auto xOf = [&] (double f) { return r.getX() + r.getWidth() * (float) (std::log (f / 20.0) / std::log (1000.0)); };
    auto yOf = [&] (float db) { return r.getCentreY() - r.getHeight() * 0.5f * juce::jlimit (-1.0f, 1.0f, db / rangeDb); };
    if (grid)
    {
        g.setColour (fab::faint);
        for (double f : { 100.0, 1000.0, 10000.0 }) g.drawVerticalLine ((int) xOf (f), r.getY(), r.getBottom());
        g.setFont (fab::sans (7.5f));
        g.setColour (fab::dim.withAlpha (0.7f));
        g.drawText ("100", juce::Rectangle<float> (xOf (100.0) + 2.0f, r.getBottom() - 12.0f, 30.0f, 12.0f), juce::Justification::left, false);
        g.drawText ("1k",  juce::Rectangle<float> (xOf (1000.0) + 2.0f, r.getBottom() - 12.0f, 30.0f, 12.0f), juce::Justification::left, false);
        g.drawText ("10k", juce::Rectangle<float> (xOf (10000.0) + 2.0f, r.getBottom() - 12.0f, 30.0f, 12.0f), juce::Justification::left, false);
    }
    g.setColour (fab::border);
    g.drawHorizontalLine ((int) r.getCentreY(), r.getX(), r.getRight());

    juce::Path p;
    for (int i = 0; i <= 120; ++i)
    {
        const double f = 20.0 * std::pow (1000.0, i / 120.0);
        double m = 1.0;
        for (int k = 0; k < 4; ++k) if (on[k]) m *= dsp::magSq (bq[k], fs, f);
        const float db = (float) (10.0 * std::log10 (juce::jmax (1.0e-12, m))) + trim;
        const float x = xOf (f), y = yOf (db);
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    g.setColour (apui::accent());
    g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved));
}

//==============================================================================
ApGroupPanel::ApGroupPanel (ApothecaryAudioProcessor& p, int g) : proc (p), group (g)
{
    struct F { int field; const char* label; const juce::Colour* acc; };
    const F fields[kGF] = {
        { gfTrim, "TRIM", &fab::blue }, { gfSens, "GLUE SENS", &fab::violet }, { gfDepth, "GLUE DEPTH", &fab::violet },
        { gfLowDb, "LOW SHELF", &fab::teal }, { gfLowHz, "LOW FREQ", &fab::teal }, { gfHighDb, "HIGH SHELF", &fab::teal }, { gfHighHz, "HIGH FREQ", &fab::teal },
        { gfB1Db, "LOW-MID", &fab::amber }, { gfB1Hz, "LOW-MID FREQ", &fab::amber }, { gfB1Q, "LOW-MID Q", &fab::amber },
        { gfB2Db, "HIGH-MID", &fab::amber }, { gfB2Hz, "HIGH-MID FREQ", &fab::amber }, { gfB2Q, "HIGH-MID Q", &fab::amber } };
    for (auto& f : fields)
    {
        const int pi = gp (group, f.field);
        auto m = std::make_unique<ApMini> (f.label, pi, *f.acc);
        atts.push_back (std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, kParams[pi].id, *m));
        m->setDoubleClickReturnValue (true, kParams[pi].def);
        m->setTooltip (proc.paramHelp (kParams[pi].id));
        addAndMakeVisible (*m);
        minis.push_back (std::move (m));
    }
    setSize (430, 334);
    startTimerHz (15);
}

void ApGroupPanel::resized()
{
    curveRect = { 14.0f, 30.0f, (float) getWidth() - 28.0f, 88.0f };
    const int colW = (getWidth() - 28 - 14) / 2;
    for (int i = 0; i < (int) minis.size(); ++i)
    {
        const bool left = i < 7;
        const int row = left ? i : i - 7;
        minis[(size_t) i]->setBounds (left ? 14 : 14 + colW + 14, 128 + row * 28, colW, 24);
    }
}

void ApGroupPanel::paint (juce::Graphics& g)
{
    g.fillAll (fab::bg);
    grimoire::backdropWash (g, getLocalBounds().toFloat());   // (Slate: the accent deepens toward the foot)
    g.setColour (apui::accent());
    g.setFont (fab::caps (10.0f));
    fab::fitText (g, juce::String (kGroupNames[group]).toUpperCase() + ": TONE AND GLUE", { 14.0f, 6.0f, (float) getWidth() - 28.0f, 20.0f }, juce::Justification::centredLeft, 0.7f);
    g.setColour (fab::displayBot);
    g.fillRoundedRectangle (curveRect, 4.0f);
    apDrawEqCurve (g, curveRect.reduced (2.0f, 4.0f), proc, group, 15.0f, true);
}

//==============================================================================
ApMorePanel::ApMorePanel (ApothecaryAudioProcessor& p)
    : proc (p), flip (p.apvts, "surFlip", { "NORMAL", "SIDES", "REARS", "BOTH" }, "POLARITY")
{
    const std::pair<int, const char*> items[] = { { pRumbleHp, "RUMBLE FILTER" }, { pTilt, "TILT" }, { pSurBalance, "SURROUND BALANCE" }, { pDlgDepth, "DIALOGUE DEPTH" } };
    for (auto& it : items)
    {
        auto m = std::make_unique<ApMini> (it.second, it.first, fab::teal);
        if (it.first == pRumbleHp) m->offAt = 0.0f;
        atts.push_back (std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, kParams[it.first].id, *m));
        m->setDoubleClickReturnValue (true, kParams[it.first].def);
        m->setTooltip (proc.paramHelp (kParams[it.first].id));
        addAndMakeVisible (*m);
        minis.push_back (std::move (m));
    }
    flip.setTooltip (proc.paramHelp ("surFlip"));
    flip.captionW = 84.0f;
    addAndMakeVisible (flip);
    setSize (320, 196);
}

void ApMorePanel::resized()
{
    for (int i = 0; i < (int) minis.size(); ++i) minis[(size_t) i]->setBounds (14, 30 + i * 30, getWidth() - 28, 24);
    flip.setBounds (14, 156, getWidth() - 28, 24);
}

void ApMorePanel::paint (juce::Graphics& g)
{
    g.fillAll (fab::bg);
    grimoire::backdropWash (g, getLocalBounds().toFloat());   // (Slate: the accent deepens toward the foot)
    g.setColour (apui::accent());
    g.setFont (fab::caps (10.0f));
    fab::fitText (g, "MORE: BED AND SPACE", { 14.0f, 6.0f, (float) getWidth() - 28.0f, 20.0f }, juce::Justification::centredLeft, 0.7f);
}

//==============================================================================
ApothecaryAudioProcessorEditor::ApothecaryAudioProcessorEditor (ApothecaryAudioProcessor& p)
    : proc (p),
      kWeight ("WEIGHT", " %", 0, fab::amber),
      kAir    ("AIR",    " %", 0, fab::teal),
      kDepth  ("DEPTH",  " %", 0, fab::violet),
      kPunch  ("PUNCH",  " %", 0, fab::blue),
      sBypass   ("BYPASS", fab::amber),
      sAuto     ("AUTO DOCTOR", fab::teal),
      sSpecOn   ("", fab::blue),
      sHold     ("HOLD", fab::blue),
      sBusLimit ("BUS LIMIT", fab::blue),
      sLfeLimit ("LFE LIMIT", fab::violet),
      riderSeg  (p.apvts, "riderSpeed", { "SLOW", "MEDIUM", "FAST" }, "RIDER"),
      specMenu  (p.apvts, "spec", juce::StringArray::fromTokens (kSpecChoices, "|", "")),
      contextMenu (p.apvts, "context", juce::StringArray::fromTokens (kContextChoices, "|", "")),
      undo (*this, p.editorState, p.undoSet)
{
    fab::applyStyle();
    setWantsKeyboardFocus (true);
    layout = Layout::make (proc.engineChannels());
    shownChannels = proc.engineChannels();

    // ---- header ----
    undoButton.onClick = [this] { undo.step (true); };
    redoButton.onClick = [this] { undo.step (false); };
    undoButton.setTooltip ("Undo (Ctrl/Cmd + Z)");
    redoButton.setTooltip ("Redo (Ctrl/Cmd + Shift + Z)");
    undo.ignore (&undoButton); undo.ignore (&redoButton);
    addAndMakeVisible (undoButton);
    addAndMakeVisible (redoButton);
    licenseButton.onClick = [this]
    {
        sk::lic::showDialog (*this, "Apothecary", [this] (const juce::String& k) { return proc.gate.activateKey (k); },
                             [this] { licenseButton.setVisible (false); });
    };
    licenseButton.setTooltip ("This copy isn't activated: every 50 seconds the sound goes silent for 5 seconds. Click to enter your key.");
    licenseButton.setLookAndFeel (&fab::lnf());
    proc.gate.recheck();
    licenseButton.setVisible (! proc.gate.isOk());
    addChildComponent (licenseButton);
    addAndMakeVisible (styleSwitch);
    addAndMakeVisible (presetBar);
    helpButton.accent = [] { return fab::blue; };
    helpButton.ink    = [] { return fab::text; };
    helpButton.edge   = [] { return fab::border; };
    helpButton.fill   = [] { return fab::bar; };
    addAndMakeVisible (helpButton);
    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBar.names.add (proc.getProgramName (i));
    presetBar.onSelect = [this] (int i) { proc.applyPreset (i); presetBar.setState (i, false); };
    presetBar.setState (proc.getCurrentProgram(), presetEdited());
    presetBar.setTooltip ("Factory presets: click for the list, the arrows step through. Each sets only what it needs; bypass and Auto Doctor stay as they are.");
    addAndMakeVisible (sBypass);

    // ---- doctor ----
    addAndMakeVisible (sAuto);
    contextMenu.setTooltip (proc.paramHelp ("context"));
    addAndMakeVisible (contextMenu);
    for (int i = 0; i < 6; ++i) addAndMakeVisible (rowTip[i]);
    for (int i = 0; i < 6; ++i)
    {
        fixButton[i].fontH = 9.0f;
        fixButton[i].onClick = [this, i] { proc.applyFix (i); };
        fixButton[i].setTooltip ("Applies this fix (a few settings, one undo step). Pressing it twice does the same as once.");
        addChildComponent (fixButton[i]);
    }

    // ---- meters / spec / macros ----
    resetButton.fontH = 8.5f;
    resetButton.onClick = [this] { proc.resetMeters(); };
    resetButton.setTooltip ("Clears the meters, the loudness history and the doctor's verdict, and starts listening again.");
    addAndMakeVisible (resetButton);
    addAndMakeVisible (sSpecOn);
    addAndMakeVisible (specMenu);
    addAndMakeVisible (riderSeg);
    addAndMakeVisible (sHold);
    riderSeg.captionW = 52.0f;
    for (auto* k : { &kWeight, &kAir, &kDepth, &kPunch }) addAndMakeVisible (*k);

    mTarget  = &mini (pTarget, "TARGET", fab::blue);
    mCeiling = &mini (pCeiling, "CEILING", fab::blue);
    mMaxLra  = &mini (pMaxLra, "MAX LRA", fab::blue);
    mMaxLra->format = [] (double v) { return v < 0.05 ? juce::String ("none") : juce::String (v, 1) + " LU"; };
    mSpecLfe = &mini (pSpecLfeCeil, "LFE CEIL", fab::violet);
    mRange   = &mini (pRiderRange, "RANGE", fab::blue);
    mRange->format = [] (double v) { return "+/-" + juce::String (v, 1) + " dB"; };

    // ---- glue ----
    const std::pair<int, const char*> glue[7] = { { pGlueThresh, "THRESH" }, { pGlueRatio, "RATIO" }, { pGlueAttack, "ATTACK" },
                                                  { pGlueRelease, "RELEASE" }, { pGlueMakeup, "MAKEUP" }, { pGlueLink, "LINK" }, { pGlueMix, "MIX" } };
    for (int i = 0; i < 7; ++i) mGlue[i] = &mini (glue[i].first, glue[i].second, fab::violet);
    mGlue[1]->format = [] (double v) { return v < 1.005 ? juce::String ("off") : juce::String (v, 2) + ":1"; };

    // ---- strips ----
    for (int g = 0; g < kNumGroups; ++g)
    {
        mStrip[g][0] = &mini (gp (g, gfTrim), "TRIM", fab::blue);
        mStrip[g][1] = &mini (gp (g, gfLowDb), "LOW SHELF", fab::teal);
        mStrip[g][2] = &mini (gp (g, gfHighDb), "HIGH SHELF", fab::teal);
        mStrip[g][3] = &mini (gp (g, gfDepth), "GLUE DEPTH", fab::violet);
        editButton[g].fontH = 8.0f;
        editButton[g].onClick = [this, g] { openGroup (g); };
        editButton[g].setTooltip ("All of this group's controls: four tone bands (with their pitches and widths), trim, and how it pushes and takes the glue.");
        addChildComponent (editButton[g]);
    }

    // ---- bottom row ----
    mOutput   = &mini (pOutput, "OUTPUT", fab::blue);
    mBusCeil  = &mini (pBusCeiling, "BUS CEILING", fab::blue);
    mFrontW   = &mini (pFrontWidth, "FRONT WIDTH", fab::teal);
    mSurW     = &mini (pSurWidth, "SURROUND WIDTH", fab::teal);
    mDlg      = &mini (pDlgLift, "DIALOGUE LIFT", fab::amber);
    mLfeLp    = &mini (pLfeLowpass, "LFE LOW-PASS", fab::violet);
    mLfeCeil  = &mini (pLfeCeiling, "LFE CEILING", fab::violet);
    mRedirect = &mini (pBassRedirect, "BASS REDIRECT", fab::violet);
    mMonoBass = &mini (pMonoBass, "MONO BASS", fab::teal);
    for (auto* m : { mLfeLp, mRedirect, mMonoBass }) m->offAt = 0.0f;
    addAndMakeVisible (sBusLimit);
    addAndMakeVisible (sLfeLimit);
    moreButton.fontH = 9.5f;
    moreButton.onClick = [this] { openMore(); };
    moreButton.setTooltip ("More: Rumble Filter, Tilt, Surround Balance, Dialogue Depth and surround polarity.");
    addAndMakeVisible (moreButton);

    // ---- attachments and help ----
    auto& s = proc.apvts;
    auto sl = [&] (int pi, juce::Slider& c) { sliderAtts.push_back (std::make_unique<SliderAtt> (s, kParams[pi].id, c)); c.setDoubleClickReturnValue (true, kParams[pi].def); };
    auto bt = [&] (int pi, juce::Button& c) { buttonAtts.push_back (std::make_unique<ButtonAtt> (s, kParams[pi].id, c)); };
    sl (pWeight, kWeight); sl (pAir, kAir); sl (pDepth, kDepth); sl (pPunch, kPunch);
    bt (pBypass, sBypass); bt (pAuto, sAuto); bt (pSpecOn, sSpecOn); bt (pHold, sHold); bt (pBusLimit, sBusLimit); bt (pLfeLimit, sLfeLimit);

    const std::pair<juce::SettableTooltipClient*, int> helps[] = {
        { &kWeight, pWeight }, { &kAir, pAir }, { &kDepth, pDepth }, { &kPunch, pPunch },
        { &sBypass, pBypass }, { &sAuto, pAuto }, { &sSpecOn, pSpecOn }, { &sHold, pHold }, { &sBusLimit, pBusLimit }, { &sLfeLimit, pLfeLimit },
        { &riderSeg, pRiderSpeed }, { &specMenu, pSpec } };
    for (auto& h : helps) h.first->setTooltip (proc.paramHelp (kParams[h.second].id));

    for (auto* t : { &tipVerdict, &tipBalance, &tipLoud, &tipImage, &tipChannels, &tipReport, &tipMacroRead }) addAndMakeVisible (*t);
    tipVerdict.setTooltip ("The doctor judges what you hear (the output) every tenth of a second. A problem must last a second to show and a few seconds to go. FIX applies a safe change; nothing changes the sound until you press one (or turn on Auto Doctor).");
    tipBalance.setTooltip ("Tonal balance in ten bands against the target curve (dashed: a little fuller bass, gently falling above 1 kHz). Bars: the output's difference from the target. Line: the input. Marked bands are the ones the doctor flags. While the centre carries dialogue it is left out.");
    tipLoud.setTooltip ("Output loudness (BS.1770-4): momentary (400 ms), short-term (3 s), integrated (since reset), loudness range, true peak (held 2 s) and crest factor (peak vs RMS).");
    tipImage.setTooltip ("Image: L/R correlation (+1 mono, 0 wide, below 0 out of phase), width, how much a fold-down to stereo or mono loses (0 dB = nothing cancels), the LFE against the mains' low end, and the dialogue (centre speech band) against the rest.");
    tipChannels.setTooltip ("Level (RMS) of each output channel.");
    tipReport.setTooltip ("What the Spec Master changed: the rider's gain (and its slow correction for the limiter), the limiter's gain reduction, the output loudness against the target, and whether the mix needs more headroom to meet the spec.");
    tipMacroRead.setTooltip ("The macros keep the loudness the same: this is the gain they take back. Punch shows its current gain.");

    setSize (designW, designH);
    sk::motion::finishEditor (*this, ambient, "Apothecary");
    startTimerHz (20);
}

ApothecaryAudioProcessorEditor::~ApothecaryAudioProcessorEditor() { stopTimer(); }

ApMini& ApothecaryAudioProcessorEditor::mini (int pi, const juce::String& label, const juce::Colour& acc)
{
    auto m = std::make_unique<ApMini> (label, pi, acc);
    sliderAtts.push_back (std::make_unique<SliderAtt> (proc.apvts, kParams[pi].id, *m));
    m->setDoubleClickReturnValue (true, kParams[pi].def);
    m->setTooltip (proc.paramHelp (kParams[pi].id));
    addAndMakeVisible (*m);
    minis.push_back (std::move (m));
    return *minis.back();
}

bool ApothecaryAudioProcessorEditor::presetEdited() const
{
    float cur[kNumParams], v[kNumParams];
    for (int i = 0; i < kNumParams; ++i) cur[i] = proc.value (i);
    presetValues (proc.getCurrentProgram(), cur, v);
    for (int i = 0; i < kNumParams; ++i)
        if (! presetSkips (i) && std::abs (cur[i] - v[i]) > 1.0e-3f * juce::jmax (1.0f, std::abs (v[i]))) return true;
    return false;
}

void ApothecaryAudioProcessorEditor::openGroup (int g)
{
    juce::CallOutBox::launchAsynchronously (std::make_unique<ApGroupPanel> (proc, g), editButton[g].getBounds(), this);
}

void ApothecaryAudioProcessorEditor::openMore()
{
    juce::CallOutBox::launchAsynchronously (std::make_unique<ApMorePanel> (proc), moreButton.getBounds(), this);
}

void ApothecaryAudioProcessorEditor::styleChanged()
{
    fab::applyStyle();
    repaint();
    for (auto* c : getChildren()) c->repaint();
}

void ApothecaryAudioProcessorEditor::timerCallback()
{
    if (proc.engineChannels() != shownChannels)
    {
        shownChannels = proc.engineChannels();
        layout = Layout::make (shownChannels);
        resized();
    }
    undo.tick();
    undoButton.setEnabled (undo.canUndo());
    redoButton.setEnabled (undo.canRedo());
    presetBar.setState (proc.getCurrentProgram(), presetEdited());

    const Verdict& vd = proc.getVerdict();
    for (int i = 0; i < 6; ++i)
    {
        juce::String tip;
        if (! vd.listening && i < vd.n)
        {
            const Issue& is = vd.issue[i];
            tip = juce::String (kExplain[is.kind].why) + "\n\nFix: " + kExplain[is.kind].fix;
        }
        if (rowTip[i].getTooltip() != tip) rowTip[i].setTooltip (tip);
    }
    for (int i = 0; i < 6; ++i)
    {
        const bool show = ! vd.listening && i < vd.n && vd.issue[i].hasFix;
        fixButton[i].setVisible (show);
        if (show)
        {
            const juce::String label (vd.issue[i].fix.label);
            if (fixButton[i].getButtonText() != label) fixButton[i].setButtonText (label);
            const bool bad = vd.issue[i].level >= 2;
            fixButton[i].colour = [bad] { return bad ? apui::badColour() : apui::lookColour(); };
        }
    }

    // dim what the layout cannot use (42 %, never hidden)
    const bool mono = layout.nCh == 1, surround = layout.groupPresent[gCentre];
    const bool hasLfe = layout.groupPresent[gLfe], hasSur = layout.groupPresent[gSides];
    auto dim = [] (juce::Component& c, bool active) { c.setAlpha (active ? 1.0f : 0.42f); };
    dim (kDepth, ! mono);
    dim (*mFrontW, ! mono); dim (*mMonoBass, ! mono);
    dim (*mSurW, hasSur);
    dim (*mDlg, surround);
    dim (*mLfeLp, hasLfe); dim (*mLfeCeil, hasLfe); dim (sLfeLimit, hasLfe); dim (*mRedirect, hasLfe); dim (*mSpecLfe, hasLfe);
    const bool specOn = proc.value (pSpecOn) > 0.5f;
    for (juce::Component* c : { (juce::Component*) mTarget, (juce::Component*) mCeiling, (juce::Component*) mMaxLra, (juce::Component*) mRange,
                                (juce::Component*) &riderSeg, (juce::Component*) &sHold, (juce::Component*) &specMenu })
        dim (*c, specOn);
    if (hasLfe) dim (*mSpecLfe, specOn);
    const bool glueOn = proc.value (pGlueRatio) > 1.005f;
    for (int i = 0; i < 7; ++i) if (i != 1) dim (*mGlue[i], glueOn);
    dim (*mBusCeil, proc.value (pBusLimit) > 0.5f);
    if (hasLfe) dim (*mLfeCeil, proc.value (pLfeLimit) > 0.5f);

    repaint();
}

void ApothecaryAudioProcessorEditor::resized()
{
    ambient.setBounds (getLocalBounds());

    // header
    presetBar.setBounds (196, 7, 260, 26);
    helpButton.setBounds (462, 8, 24, 24);
    undoButton.setBounds (494, 7, 28, 26);
    redoButton.setBounds (526, 7, 28, 26);
    licenseButton.setBounds (562, 8, 72, 24);   // (was 112 wide and ran 14 px under the BYPASS switch; Track mode took the room for MODE)
    sBypass.setBounds (kW - 14 - 140 - 18 - 150, 8, 150, 24);
    styleSwitch.setBounds (kW - 14 - 140, 8, 140, 24);

    // doctor
    {
        const auto r = doctorR.toNearestInt();
        sAuto.setBounds (r.getRight() - 12 - 186, r.getY() + 5, 186, 20);
        contextMenu.setBounds (r.getX() + 84, r.getY() + 5, 140, 20);
        for (int i = 0; i < 6; ++i)
            rowTip[i].setBounds (r.getX() + 12, r.getY() + (int) (kIssueY + kIssuePitch * (float) i), r.getWidth() - 24 - (int) kFixW - 8, (int) kIssuePitch - 1);
        for (int i = 0; i < 6; ++i)
            fixButton[i].setBounds (r.getRight() - 12 - (int) kFixW, r.getY() + (int) (kIssueY + kIssuePitch * (float) i) + 2, (int) kFixW, 22);
        tipVerdict.setBounds (r.getX(), r.getY() + 26, r.getWidth() - 200, 34);
    }
    tipBalance.setBounds (balanceR.toNearestInt());

    // meters
    {
        const auto r = metersR.toNearestInt();
        resetButton.setBounds (r.getRight() - 12 - 104, r.getY() + 5, 104, 19);
        tipLoud.setBounds (r.getX() + 8, r.getY() + 28, r.getWidth() - 16, 74);
        tipImage.setBounds (r.getX() + 8, r.getY() + 104, r.getWidth() - 16, 80);
        tipChannels.setBounds (r.getX() + 8, r.getY() + 188, r.getWidth() - 16, 44);
    }

    // macros
    {
        const auto r = macrosR.toNearestInt();
        const int x0 = r.getX() + (r.getWidth() - 4 * 104) / 2;
        FabKnob* k[4] = { &kWeight, &kAir, &kDepth, &kPunch };
        for (int i = 0; i < 4; ++i) k[i]->setBounds (x0 + 104 * i, r.getY() + 34, 104, 120);
        tipMacroRead.setBounds (r.getX() + 12, r.getY() + 186, r.getWidth() - 24, 40);
    }

    // spec master
    {
        const auto r = specR.toNearestInt();
        const int x = r.getX() + 12, w = r.getWidth() - 24, cw = (w - 8) / 2;
        sSpecOn.setBounds (r.getRight() - 12 - 70, r.getY() + 5, 70, 20);
        specMenu.setBounds (x, r.getY() + 28, w, 24);
        mTarget->setBounds (x, r.getY() + 56, cw, 24);
        mCeiling->setBounds (x + cw + 8, r.getY() + 56, cw, 24);
        mMaxLra->setBounds (x, r.getY() + 82, cw, 24);
        mSpecLfe->setBounds (x + cw + 8, r.getY() + 82, cw, 24);
        riderSeg.setBounds (x, r.getY() + 110, w, 20);
        mRange->setBounds (x, r.getY() + 134, cw, 24);
        sHold.setBounds (x + cw + 8, r.getY() + 136, cw, 20);
        tipReport.setBounds (x, r.getY() + 162, w, 70);
    }

    // glue: 2 columns x 4 rows (the eighth cell is the GR meter)
    {
        const auto r = glueR.toNearestInt();
        const int cw = (r.getWidth() - 24 - 8) / 2;
        for (int i = 0; i < 7; ++i)
            mGlue[i]->setBounds (r.getX() + 12 + (i % 2) * (cw + 8), r.getY() + 26 + (i / 2) * 29, cw, 24);
    }

    // strips: only the groups the layout has
    {
        int n = 0;
        for (int g = 0; g < kNumGroups; ++g) if (layout.groupPresent[g]) ++n;
        const float w = juce::jmin (200.0f, (stripsR.getWidth() - 8.0f * (float) (n - 1)) / (float) juce::jmax (1, n));
        float x = stripsR.getX();
        for (int g = 0; g < kNumGroups; ++g)
        {
            const bool on = layout.groupPresent[g];
            for (auto* m : mStrip[g]) m->setVisible (on);
            editButton[g].setVisible (on);
            if (! on) { stripRect[g] = {}; continue; }
            stripRect[g] = { x, stripsR.getY(), w, stripsR.getHeight() };
            const auto r = stripRect[g].toNearestInt();
            editButton[g].setBounds (r.getRight() - 10 - 52, r.getY() + 5, 52, 18);
            for (int k = 0; k < 4; ++k) mStrip[g][k]->setBounds (r.getX() + 8, r.getY() + 26 + 22 * k, r.getWidth() - 16, 22);
            x += w + 8.0f;
        }
    }

    // bottom row: 6 columns x 2 rows
    {
        const auto r = bottomR.toNearestInt();
        const int cols = 6, gap = 12, cw = (r.getWidth() - 24 - gap * (cols - 1)) / cols;
        auto cell = [&] (int c, int row) { return juce::Rectangle<int> (r.getX() + 12 + c * (cw + gap), r.getY() + 7 + row * 28, cw, 24); };
        mOutput->setBounds (cell (0, 0));   sBusLimit.setBounds (cell (1, 0).reduced (0, 2)); mBusCeil->setBounds (cell (2, 0));
        mFrontW->setBounds (cell (3, 0));   mSurW->setBounds (cell (4, 0));                    mDlg->setBounds (cell (5, 0));
        mLfeLp->setBounds (cell (0, 1));    sLfeLimit.setBounds (cell (1, 1).reduced (0, 2)); mLfeCeil->setBounds (cell (2, 1));
        mRedirect->setBounds (cell (3, 1)); mMonoBass->setBounds (cell (4, 1));                moreButton.setBounds (cell (5, 1).reduced (8, 1));
    }
}

//==============================================================================
void ApothecaryAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (fab::bg);
    grimoire::backdropWash (g, getLocalBounds().toFloat());   // (Slate: the accent deepens toward the foot)
    if (grimoire::on())
    {
        grimoire::background (g, getLocalBounds().toFloat());
        g.setColour (fab::bar.withAlpha (0.6f));
        g.fillRect (0, 0, kW, 40);
        g.setColour (fab::border);
        g.fillRect (0, 40, kW, 1);
        grimoire::title (g, "Apothe", "cary", juce::Rectangle<float> (20.0f, 2.0f, 172.0f, 38.0f), 22.0f);
    }
    else
    {
        g.setColour (fab::bar);
        g.fillRect (0, 0, kW, 40);
        g.setColour (fab::border);
        g.fillRect (0, 40, kW, 1);
        juce::AttributedString title;
        title.setJustification (juce::Justification::centredLeft);
        title.append ("APOTHE", fab::sans (15.0f, true), fab::text);
        title.append ("CARY", fab::sans (15.0f, true), fab::blue);
        title.draw (g, juce::Rectangle<float> (20.0f, 0.0f, 172.0f, 40.0f));
    }

    paintDoctor (g, doctorR);
    paintBalance (g, balanceR);
    paintMeters (g, metersR);
    paintMacros (g, macrosR);
    paintSpec (g, specR);
    paintGlue (g, glueR);
    paintStrips (g);
    apui::panel (g, bottomR, {});

    // footer: layout and latency left, the credit right
    const auto& A = proc.getAnalysis();
    g.setColour (fab::dim);
    g.setFont (fab::sans (9.0f));
    const double ms = 1000.0 * A.latencySamples / juce::jmax (1.0, A.sampleRate);
    fab::fitText (g, layoutName (layout.nCh) + "  |  latency " + juce::String (A.latencySamples) + " samples (" + juce::String (ms, 1) + " ms)",
                  { 16.0f, 751.0f, 330.0f, 16.0f }, juce::Justification::centredLeft);
    grimoire::credit (g, juce::Rectangle<float> (360.0f, 751.0f, (float) kW - 376.0f, 16.0f), fab::dim.withAlpha (0.8f));
}

void ApothecaryAudioProcessorEditor::paintDoctor (juce::Graphics& g, juce::Rectangle<float> r)
{
    apui::panel (g, r, "DOCTOR");
    const Verdict& vd = proc.getVerdict();
    const bool bypassed = proc.value (pBypass) > 0.5f;

    juce::Colour hc = fab::dim;
    juce::String head = vd.listening ? juce::String ("LISTENING...") : juce::String (vd.headline);
    if (! vd.listening) hc = vd.level == 0 ? apui::okColour() : (vd.level == 1 ? apui::lookColour() : apui::badColour());
    const juce::Rectangle<float> hr (r.getX() + 12.0f, r.getY() + 26.0f, 230.0f, 32.0f);
    g.setColour (hc);
    g.setFont (fab::caps (19.0f));
    fab::fitText (g, head, hr, juce::Justification::centredLeft, 0.7f);

    g.setColour (fab::dim);
    g.setFont (hintFont (9.0f));
    juce::String sub = bypassed ? "bypassed: judging the untouched input" : "judged on the output, what you hear";
    if (! vd.listening && vd.n > 0) sub = juce::String (vd.n) + (vd.n == 1 ? " thing" : " things") + " to check, worst first";
    // the newest news: a message, a fix being checked, or what the last fix did
    const Outcome& oc = vd.outcome;
    juce::Colour sc = fab::dim;
    const juce::String note = proc.getNotice();
    if (note.isNotEmpty()) { sub = note; sc = apui::accent(); }
    else if (oc.pending) { sub = juce::String ("checking the ") + kRules[oc.kind].name + " fix: listening for 10 s..."; sc = apui::accent(); }
    else if (oc.state != 0)
    {
        sub = oc.text;
        sc = oc.state <= 2 ? apui::okColour() : (oc.state == 3 ? apui::lookColour() : apui::badColour());
        if (oc.state >= 4) sub += oc.fromAuto ? "  (taken back)" : "  (undo arrow reverts)";
    }
    g.setColour (sc);
    fab::fitText (g, sub, { r.getX() + 246.0f, r.getY() + 30.0f, r.getWidth() - 258.0f, 26.0f }, juce::Justification::centredRight, 0.6f);

    if (vd.listening || vd.n == 0)
    {
        g.setColour (fab::dim);
        g.setFont (hintFont (10.0f));
        const juce::String msg = vd.listening
            ? "Play the mix. The doctor listens for a few seconds before it judges, and nothing changes the sound until you press a fix (or turn on Auto Doctor)."
            : "Nothing stands out. The doctor keeps listening: problems show up here, one line each, with a FIX where a safe one exists.";
        g.drawFittedText (msg, juce::Rectangle<float> (r.getX() + 24.0f, r.getY() + kIssueY + 10.0f, r.getWidth() - 48.0f, 70.0f).toNearestInt(),
                          juce::Justification::topLeft, 4, 0.9f);
        return;
    }

    for (int i = 0; i < vd.n; ++i)
    {
        const Issue& is = vd.issue[i];
        const juce::Rectangle<float> row (r.getX() + 12.0f, r.getY() + kIssueY + kIssuePitch * (float) i, r.getWidth() - 24.0f, kIssuePitch - 1.0f);
        if (i % 2 == 0)
        {
            g.setColour (fab::bg.withAlpha (0.35f));
            g.fillRoundedRectangle (row, 3.0f);
        }
        const juce::Colour c = is.level >= 2 ? apui::badColour() : apui::lookColour();
        // severity bar: 1..2 worth a look, 2..10 problem
        const juce::Rectangle<float> bar (row.getX() + 3.0f, row.getY() + 3.0f, 5.0f, row.getHeight() - 6.0f);
        g.setColour (fab::track);
        g.fillRoundedRectangle (bar, 2.0f);
        const float f = juce::jlimit (0.15f, 1.0f, is.severity / 6.0f);
        g.setColour (c);
        g.fillRoundedRectangle (bar.withTop (bar.getBottom() - bar.getHeight() * f), 2.0f);

        const float textRight = is.hasFix ? row.getRight() - kFixW - 8.0f : row.getRight() - 4.0f;
        const juce::Rectangle<float> tr (row.getX() + 14.0f, row.getY(), textRight - row.getX() - 14.0f, row.getHeight());
        g.setColour (fab::text);
        g.setFont (fab::sans (9.5f));
        g.drawFittedText (juce::String (is.text), tr.toNearestInt(), juce::Justification::centredLeft, 2, 0.8f);
    }
}

void ApothecaryAudioProcessorEditor::paintBalance (juce::Graphics& g, juce::Rectangle<float> r)
{
    apui::panel (g, r, "BALANCE");
    const auto& A = proc.getAnalysis();
    const TapAnalysis& post = A.post;
    const TapAnalysis& pre = A.pre;
    const juce::Colour acc = apui::accent();

    // legend
    {
        auto lg = juce::Rectangle<float> (r.getRight() - 372.0f, r.getY() + 6.0f, 360.0f, 16.0f);
        g.setFont (fab::sans (8.5f));
        auto item = [&] (const juce::String& t, int kind)
        {
            auto cell = lg.removeFromLeft (90.0f);
            const auto sw = cell.removeFromLeft (18.0f).withSizeKeepingCentre (14.0f, 8.0f);
            if (kind == 0) { g.setColour (acc.withAlpha (0.8f)); g.fillRect (sw); }
            else if (kind == 1) { g.setColour (fab::text.withAlpha (0.6f)); g.fillRect (sw.withSizeKeepingCentre (14.0f, 1.6f)); }
            else if (kind == 2) { const float d[] = { 3.0f, 2.0f }; g.setColour (fab::teal); g.drawDashedLine ({ sw.getX(), sw.getCentreY(), sw.getRight(), sw.getCentreY() }, d, 2, 1.4f); }
            else { const float d[] = { 1.5f, 2.0f }; g.setColour (apui::lookColour()); g.drawDashedLine ({ sw.getX(), sw.getCentreY(), sw.getRight(), sw.getCentreY() }, d, 2, 1.6f); }
            g.setColour (fab::dim);
            fab::fitText (g, t, cell.withTrimmedLeft (3.0f), juce::Justification::centredLeft, 0.75f);
        };
        item ("output", 0); item ("input", 1); item ("target", 2); item ("before fix", 3);
    }

    const auto plot = juce::Rectangle<float> (r.getX() + 40.0f, r.getY() + 30.0f, r.getWidth() - 52.0f, r.getHeight() - 30.0f - 40.0f);
    constexpr float lo = -18.0f, hi = 12.0f;
    auto tg = [&] (int b) { return post.valid ? post.target[b] : kContextCurve[kCtxMix][b]; };   // the context's curve
    auto yOf = [&] (float db) { return plot.getBottom() - plot.getHeight() * frac01 (db, lo, hi); };
    const float bw = plot.getWidth() / (float) kNumBands;
    auto xOf = [&] (int b) { return plot.getX() + bw * ((float) b + 0.5f); };

    // bands the doctor flags (1 look, 2 problem)
    int flag[kNumBands] = {};
    const Verdict& vd = proc.getVerdict();
    if (! vd.listening)
        for (int i = 0; i < vd.n; ++i)
        {
            bool hit[kNumBands] = {};
            issueBands (vd.issue[i], hit);
            for (int b = 0; b < kNumBands; ++b) if (hit[b]) flag[b] = juce::jmax (flag[b], vd.issue[i].level);
        }
    for (int b = 0; b < kNumBands; ++b)
        if (flag[b] > 0)
        {
            const juce::Colour c = flag[b] >= 2 ? apui::badColour() : apui::lookColour();
            g.setColour (c.withAlpha (0.12f));
            g.fillRoundedRectangle (juce::Rectangle<float> (plot.getX() + bw * (float) b + 1.0f, plot.getY(), bw - 2.0f, plot.getHeight() + 32.0f), 3.0f);
            juce::Path tri;
            const float cx = xOf (b), ty = plot.getY() + 2.0f;
            tri.addTriangle (cx - 5.0f, ty, cx + 5.0f, ty, cx, ty + 6.0f);
            g.setColour (c);
            g.fillPath (tri);
        }

    // grid
    g.setFont (fab::sans (8.0f));
    for (float db = -18.0f; db <= 12.0f; db += 6.0f)
    {
        g.setColour (db == 0.0f ? fab::border : fab::faint);
        g.drawHorizontalLine ((int) yOf (db), plot.getX(), plot.getRight());
        g.setColour (fab::dim.withAlpha (0.8f));
        g.drawText ((db > 0 ? "+" : "") + juce::String ((int) db), juce::Rectangle<float> (r.getX() + 6.0f, yOf (db) - 7.0f, 30.0f, 14.0f), juce::Justification::centredRight, false);
    }

    // target curve
    {
        juce::Path tp;
        for (int b = 0; b < kNumBands; ++b) { if (b == 0) tp.startNewSubPath (xOf (b), yOf (tg (b))); else tp.lineTo (xOf (b), yOf (tg (b))); }
        juce::Path dashed;
        const float d[] = { 5.0f, 3.0f };
        juce::PathStrokeType (1.4f).createDashedStroke (dashed, tp, d, 2);
        g.setColour (fab::teal);
        g.fillPath (dashed);
    }

    if (post.valid)
    {
        for (int b = 0; b < kNumBands; ++b)
        {
            const float dev = post.bandDevDb[b];
            const float y0 = yOf (tg (b)), y1 = yOf (tg (b) + dev);
            const juce::Colour c = flag[b] >= 2 ? apui::badColour() : (flag[b] == 1 ? apui::lookColour() : acc.withAlpha (0.75f));
            g.setColour (c);
            g.fillRoundedRectangle (juce::Rectangle<float> (xOf (b) - bw * 0.28f, juce::jmin (y0, y1), bw * 0.56f, juce::jmax (2.0f, std::abs (y1 - y0))), 2.0f);
            g.setColour (std::abs (dev) >= 3.0f ? fab::text : fab::dim);
            g.setFont (fab::sans (8.0f));
            const float ty = dev >= 0.0f ? juce::jmin (y0, y1) - 14.0f : juce::jmax (y0, y1) + 1.0f;
            fab::fitText (g, std::abs (dev) < 0.5f ? juce::String ("0") : signedStr (dev, 0), { xOf (b) - bw * 0.5f, juce::jlimit (plot.getY() + 6.0f, plot.getBottom() - 13.0f, ty), bw, 13.0f }, juce::Justification::centred, 0.75f);
        }
        if (pre.valid)
        {
            juce::Path pp;
            for (int b = 0; b < kNumBands; ++b)
            {
                const float y = yOf (tg (b) + pre.bandDevDb[b]);
                if (b == 0) pp.startNewSubPath (xOf (b), y); else pp.lineTo (xOf (b), y);
            }
            g.setColour (fab::text.withAlpha (0.55f));
            g.strokePath (pp, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved));
            for (int b = 0; b < kNumBands; ++b) g.fillEllipse (xOf (b) - 2.0f, yOf (tg (b) + pre.bandDevDb[b]) - 2.0f, 4.0f, 4.0f);
        }
        // the spectrum as it was when the last fix was applied (shown until its result is old)
        if (vd.outcome.hasBand && (vd.outcome.pending || vd.outcome.state != 0))
        {
            juce::Path bp;
            for (int b = 0; b < kNumBands; ++b)
            {
                const float y = yOf (tg (b) + vd.outcome.bandBefore[b]);
                if (b == 0) bp.startNewSubPath (xOf (b), y); else bp.lineTo (xOf (b), y);
            }
            juce::Path dashed; const float d[] = { 2.0f, 3.0f };
            juce::PathStrokeType (1.8f).createDashedStroke (dashed, bp, d, 2);
            g.setColour (apui::lookColour());
            g.fillPath (dashed);
        }
    }
    else
    {
        g.setColour (fab::dim);
        g.setFont (hintFont (10.0f));
        fab::fitText (g, "listening: play a few seconds of the mix", plot.withSizeKeepingCentre (plot.getWidth(), 20.0f).translated (0.0f, -24.0f), juce::Justification::centred);
    }

    // band names and edges
    for (int b = 0; b < kNumBands; ++b)
    {
        const juce::Rectangle<float> cell (plot.getX() + bw * (float) b, plot.getBottom() + 4.0f, bw, 16.0f);
        g.setColour (flag[b] > 0 ? fab::text : fab::dim);
        g.setFont (fab::caps (7.5f));
        fab::fitText (g, juce::String (kBandNames[b]).toUpperCase(), cell.reduced (3.0f, 0.0f), juce::Justification::centred, 0.6f);
        const float c = bandCentreHz (b);
        g.setColour (fab::dim.withAlpha (0.75f));
        g.setFont (fab::sans (7.5f));
        fab::fitText (g, c >= 1000.0f ? juce::String::formatted (c >= 10000.0f ? "%.0fk" : "%.1fk", (double) c / 1000.0) : juce::String ((int) std::round (c)),
                      cell.translated (0.0f, 16.0f).withHeight (14.0f), juce::Justification::centred, 0.75f);
    }
}

void ApothecaryAudioProcessorEditor::paintMeters (juce::Graphics& g, juce::Rectangle<float> r)
{
    apui::panel (g, r, "METERS");
    const auto& A = proc.getAnalysis();
    const TapAnalysis& t = A.post;
    const float spec = proc.value (pSpecOn) > 0.5f ? proc.value (pCeiling) : (proc.value (pBusLimit) > 0.5f ? proc.value (pBusCeiling) : 0.0f);

    // loudness grid: 3 x 2
    const float x0 = r.getX() + 12.0f, w = r.getWidth() - 24.0f, cw = w / 3.0f;
    struct Cell { const char* label; juce::String value; const char* unit; juce::Colour col; };
    const Cell cells[6] = {
        { "MOMENTARY", lufsStr (t.momentary), "LUFS", fab::text },
        { "SHORT-TERM", lufsStr (t.shortTerm), "LUFS", fab::text },
        { "INTEGRATED", lufsStr (t.integrated), "LUFS", apui::accent().interpolatedWith (fab::text, 0.3f) },
        { "LRA", t.valid ? juce::String (t.lra, 1) : juce::String ("--"), "LU", fab::text },
        { "TRUE PEAK", dbStr (t.truePeakDb), "dBTP", t.truePeakDb > spec - 0.05f && t.truePeakDb > -119.0f ? apui::badColour() : fab::text },
        { "CREST", t.valid ? juce::String (t.crestDb, 1) : juce::String ("--"), "dB", fab::text } };
    for (int i = 0; i < 6; ++i)
    {
        const juce::Rectangle<float> c (x0 + cw * (float) (i % 3), r.getY() + 28.0f + 37.0f * (float) (i / 3), cw, 36.0f);
        g.setColour (fab::dim);
        g.setFont (fab::caps (7.5f));
        fab::fitText (g, cells[i].label, c.withHeight (14.0f).reduced (2.0f, 0.0f), juce::Justification::centredLeft, 0.65f);
        const auto vr = c.withTrimmedTop (14.0f).reduced (2.0f, 0.0f);
        g.setFont (fab::sans (8.0f));
        const float uw = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), cells[i].unit) + 2.0f;
        g.setColour (fab::dim);
        fab::fitText (g, cells[i].unit, vr.withTrimmedLeft (vr.getWidth() - uw), juce::Justification::centredRight, 0.75f);
        g.setColour (cells[i].col);
        g.setFont (fab::sans (13.0f, true));
        fab::fitText (g, cells[i].value, vr.withTrimmedRight (uw + 2.0f), juce::Justification::centredLeft, 0.7f);
    }

    // correlation bar
    {
        const float y = r.getY() + 106.0f;
        g.setColour (fab::dim);
        g.setFont (fab::caps (7.5f));
        fab::fitText (g, "CORRELATION", { x0, y, 82.0f, 14.0f }, juce::Justification::centredLeft, 0.65f);
        const juce::Rectangle<float> bar (x0 + 86.0f, y + 3.0f, w - 86.0f - 42.0f, 8.0f);
        g.setColour (fab::track);
        g.fillRoundedRectangle (bar, 3.0f);
        g.setColour (fab::border);
        g.drawVerticalLine ((int) bar.getCentreX(), bar.getY() - 2.0f, bar.getBottom() + 2.0f);
        const float c = layout.nCh == 1 ? 1.0f : juce::jlimit (-1.0f, 1.0f, t.frontCorr);
        if (t.valid) {
        const float xc = bar.getX() + bar.getWidth() * (c + 1.0f) * 0.5f;
        const juce::Colour cc = c < 0.0f ? apui::badColour() : (c < 0.2f ? apui::lookColour() : apui::okColour());
        g.setColour (cc);
        g.fillRoundedRectangle (juce::Rectangle<float> (juce::jmin (xc, bar.getCentreX()), bar.getY(), std::abs (xc - bar.getCentreX()) + 1.0f, bar.getHeight()), 3.0f);
        g.fillEllipse (xc - 4.0f, bar.getCentreY() - 4.0f, 8.0f, 8.0f);
        }
        g.setColour (fab::text);
        g.setFont (fab::sans (9.0f, true));
        fab::fitText (g, t.valid ? signedStr (c, 2) : juce::String ("--"), { bar.getRight() + 4.0f, y, 38.0f, 14.0f }, juce::Justification::centredRight, 0.75f);
    }

    // image / LFE / dialogue: 3 x 2 small cells
    {
        const bool surround = layout.groupPresent[gCentre];
        const juce::String na = "n/a";
        struct Small { const char* label; juce::String value; bool live; };
        const Small sm[6] = {
            { "TP MAX", dbStr (t.maxTruePeakDb) + " dBTP", true },
            { "WIDTH", layout.nCh == 1 ? na : (t.valid ? juce::String ((int) std::round (t.frontWidthPct)) + " %" : juce::String ("--")), layout.nCh > 1 },
            { "FOLD MONO", t.valid && layout.nCh > 1 ? signedStr (t.foldMonoDb) + " dB" : (layout.nCh == 1 ? na : juce::String ("--")), layout.nCh > 1 },
            { surround ? "FOLD STEREO" : "BASS CORR", surround ? (t.valid ? signedStr (t.foldStereoDb) + " dB" : juce::String ("--"))
                                                              : (layout.nCh == 1 ? na : (t.valid ? signedStr (t.frontLowCorr, 2) : juce::String ("--"))), layout.nCh > 1 },
            { "LFE / MAINS", layout.groupPresent[gLfe] ? (t.valid ? signedStr (t.lfeVsMainsDb) + " dB" : juce::String ("--")) : na, layout.groupPresent[gLfe] },
            { "DIALOGUE", surround ? (t.dialogueActive ? signedStr (t.dialogueDb) + " dB" : juce::String ("no speech")) : na, surround } };
        for (int i = 0; i < 6; ++i)
        {
            const juce::Rectangle<float> c (x0 + cw * (float) (i % 3), r.getY() + 126.0f + 30.0f * (float) (i / 3), cw, 29.0f);
            g.setColour (fab::dim.withAlpha (sm[i].live ? 1.0f : 0.5f));
            g.setFont (fab::caps (7.0f));
            fab::fitText (g, sm[i].label, c.withHeight (13.0f).reduced (2.0f, 0.0f), juce::Justification::centredLeft, 0.65f);
            g.setColour (sm[i].live ? fab::text : fab::dim.withAlpha (0.5f));
            g.setFont (fab::sans (9.0f, true));
            fab::fitText (g, sm[i].value, c.withTrimmedTop (13.0f).withHeight (15.0f).reduced (2.0f, 0.0f), juce::Justification::centredLeft, 0.75f);
        }
    }

    // channel levels
    {
        const int n = layout.nCh;
        const float top = r.getY() + 190.0f, h = 26.0f;
        const float slot = w / (float) juce::jmax (n, 2);
        for (int c = 0; c < n; ++c)
        {
            const float xs = x0 + slot * (float) c;
            const juce::Rectangle<float> bar (xs + 2.0f, top + 4.0f, slot - 4.0f, 8.0f);
            g.setColour (fab::barBg);
            g.fillRoundedRectangle (bar, 2.0f);
            const float f = frac01 (t.channelRmsDb[c], -60.0f, 0.0f);
            g.setColour (layout.isLfe[c] ? fab::violet : (layout.group[c] == gFront || layout.group[c] == gCentre ? apui::accent() : fab::teal));
            if (f > 0.0f) g.fillRoundedRectangle (bar.withWidth (juce::jmax (2.0f, bar.getWidth() * f)), 2.0f);
            g.setColour (fab::dim);
            g.setFont (fab::sans (8.0f));
            fab::fitText (g, channelName (n, c), { xs, top + 14.0f, slot, h - 12.0f }, juce::Justification::centred, 0.75f);
        }
    }
}

void ApothecaryAudioProcessorEditor::paintSpec (juce::Graphics& g, juce::Rectangle<float> r)
{
    apui::panel (g, r, "SPEC MASTER");
    const auto& s = proc.getAnalysis().spec;
    const bool on = proc.value (pSpecOn) > 0.5f;
    const float x = r.getX() + 12.0f, w = r.getWidth() - 24.0f;
    float y = r.getY() + 164.0f;
    constexpr float lh = 13.5f;

    g.setColour (fab::border);
    g.fillRect (x, y - 4.0f, w, 1.0f);
    auto line = [&] (const juce::String& t, juce::Colour c, bool bold = false)
    {
        g.setColour (c);
        g.setFont (fab::sans (9.0f, bold));
        fab::fitText (g, t, { x, y, w, lh }, juce::Justification::centredLeft, 0.75f);
        y += lh;
    };
    static const char* states[] = { "OFF", "LISTENING", "RIDING", "HOLDING" };
    line (juce::String (states[juce::jlimit (0, 3, s.state)]) + (on ? "   rider " + signedStr (s.riderGainDb) + " dB (corr. " + signedStr (s.correctionDb) + ")"
                                                                       : "   the rider rests at 0 dB"), on ? fab::text : fab::dim, true);
    line ("limiter " + juce::String (s.limiterGrDb, 1) + " dB now, " + juce::String (s.avgLimiterGrDb, 1) + " avg"
          + (layout.groupPresent[gLfe] ? "   LFE " + juce::String (s.lfeLimiterGrDb, 1) : juce::String()), fab::text);
    line ("out " + lufsStr (s.outLoudness) + " LUFS   target " + juce::String (s.target, 1) + " +/-" + juce::String (s.tolerance, 1), fab::text);
    line ("int. " + lufsStr (s.outIntegrated) + "   LRA " + juce::String (s.outLra, 1) + (s.maxLra > 0.0f ? "/" + juce::String (juce::roundToInt (s.maxLra)) : juce::String())
          + "   TP " + dbStr (s.outMaxTpDb), fab::text);
    if (! on)                       line ("Turn it on to land the spec", fab::dim);
    else if (s.headroomNeededDb > 0.0f) line ("NEEDS " + juce::String (s.headroomNeededDb, 1) + " dB MORE HEADROOM", apui::badColour(), true);
    else if (s.riderAtLimit)        line ("RIDER AT ITS RANGE", apui::lookColour(), true);
    else if (s.onTarget)            line ("ON TARGET", apui::okColour(), true);
    else                            line (s.state == kSpecListening ? "listening..." : "steering to the target", fab::dim);
}

void ApothecaryAudioProcessorEditor::paintMacros (juce::Graphics& g, juce::Rectangle<float> r)
{
    apui::panel (g, r, "MACROS");
    g.setColour (fab::dim);
    g.setFont (hintFont (9.0f));
    fab::fitText (g, "each at the same loudness", { r.getCentreX() - 10.0f, r.getY() + 6.0f, r.getWidth() * 0.5f, 16.0f }, juce::Justification::centredRight, 0.75f);

    const int x0 = (int) r.getX() + ((int) r.getWidth() - 4 * 104) / 2;
    const char* hints[4] = { "low-end body", "openness on top", "space, no reverb", "attack and drive" };
    for (int i = 0; i < 4; ++i)
    {
        g.setColour (fab::dim.withAlpha (i == 2 && layout.nCh == 1 ? 0.45f : 1.0f));
        g.setFont (hintFont (9.0f));
        fab::fitText (g, i == 2 && layout.nCh == 1 ? juce::String ("needs stereo or more") : juce::String (hints[i]),
                      { (float) (x0 + 104 * i), r.getY() + 156.0f, 104.0f, 18.0f }, juce::Justification::centred, 0.75f);
    }

    const auto& d = proc.getAnalysis().dyn;
    const juce::Rectangle<float> rd (r.getX() + 24.0f, r.getY() + 188.0f, r.getWidth() - 48.0f, 34.0f);
    g.setColour (fab::bg.withAlpha (0.4f));
    g.fillRoundedRectangle (rd, 4.0f);
    const float half = rd.getWidth() * 0.5f;
    auto readout = [&] (juce::Rectangle<float> c, const juce::String& label, const juce::String& value)
    {
        g.setColour (fab::dim);
        g.setFont (fab::caps (7.5f));
        fab::fitText (g, label, c.withHeight (15.0f).reduced (8.0f, 0.0f), juce::Justification::centred, 0.65f);
        g.setColour (fab::text);
        g.setFont (fab::sans (9.5f, true));
        fab::fitText (g, value, c.withTrimmedTop (15.0f).reduced (8.0f, 0.0f), juce::Justification::centred, 0.75f);
    };
    readout (rd.withWidth (half), "LOUDNESS KEPT", signedStr (d.macroCompDb) + " dB");
    readout (rd.withTrimmedLeft (half), "PUNCH GAIN", signedStr (d.punchDb) + " dB");
}

void ApothecaryAudioProcessorEditor::paintGlue (juce::Graphics& g, juce::Rectangle<float> r)
{
    apui::panel (g, r, "GLUE");
    const auto& d = proc.getAnalysis().dyn;
    float gr = 0.0f;
    for (int k = 0; k < kNumGroups; ++k) if (layout.groupPresent[k]) gr = juce::jmin (gr, d.glueGrDb[k]);
    // the eighth cell: deepest gain reduction of the groups
    const float cw = (r.getWidth() - 24.0f - 8.0f) * 0.5f;
    const juce::Rectangle<float> c (r.getX() + 12.0f + cw + 8.0f, r.getY() + 26.0f + 3.0f * 29.0f, cw, 24.0f);
    g.setColour (fab::dim);
    g.setFont (fab::caps (8.0f));
    fab::fitText (g, "GR", c.withHeight (15.0f).reduced (2.0f, 0.0f), juce::Justification::centredLeft, 0.7f);
    g.setColour (fab::text);
    g.setFont (fab::sans (9.0f, true));
    fab::fitText (g, juce::String (gr, 1) + " dB", c.withHeight (15.0f).reduced (2.0f, 0.0f), juce::Justification::centredRight, 0.75f);
    const juce::Rectangle<float> bar (c.getX() + 5.0f, c.getBottom() - 7.0f, c.getWidth() - 10.0f, 4.0f);
    g.setColour (fab::track);
    g.fillRoundedRectangle (bar, 2.0f);
    g.setColour (fab::violet);
    g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * frac01 (-gr, 0.0f, 12.0f)), 2.0f);

    if (proc.value (pGlueRatio) <= 1.005f)
    {
        g.setColour (fab::dim);
        g.setFont (hintFont (8.5f));
        fab::fitText (g, "off at 1:1", { r.getX() + r.getWidth() * 0.5f, r.getY() + 6.0f, r.getWidth() * 0.5f - 12.0f, 16.0f }, juce::Justification::centredRight, 0.75f);
    }
}

void ApothecaryAudioProcessorEditor::paintStrips (juce::Graphics& g)
{
    const auto& A = proc.getAnalysis();
    float right = stripsR.getX();
    for (int gi = 0; gi < kNumGroups; ++gi)
    {
        if (! layout.groupPresent[gi] || stripRect[gi].isEmpty()) continue;
        const auto r = stripRect[gi];
        right = r.getRight();
        apui::panel (g, r, {});
        g.setColour (apui::accent().interpolatedWith (fab::dim, 0.25f));
        g.setFont (fab::caps (9.5f));
        fab::fitText (g, layout.nCh == 1 ? juce::String ("MAIN") : juce::String (kGroupNames[gi]).toUpperCase(), { r.getX() + 10.0f, r.getY() + 4.0f, r.getWidth() - 76.0f, 20.0f },
                      juce::Justification::centredLeft, 0.7f);

        // level (loudest channel of the group, RMS) and glue gain reduction
        float lvl = kSilenceDb;
        for (int c = 0; c < layout.nCh; ++c) if (layout.group[c] == gi) lvl = juce::jmax (lvl, A.post.channelRmsDb[c]);
        const float gr = A.dyn.glueGrDb[gi];
        const float y = r.getY() + 116.0f, half = (r.getWidth() - 16.0f - 8.0f) * 0.5f;
        auto meter = [&] (float x, const char* label, const juce::String& value, float frac, juce::Colour col)
        {
            g.setColour (fab::dim);
            g.setFont (fab::caps (7.0f));
            fab::fitText (g, label, { x, y, half * 0.45f, 13.0f }, juce::Justification::centredLeft, 0.65f);
            g.setColour (fab::text);
            g.setFont (fab::sans (8.0f, true));
            fab::fitText (g, value, { x + half * 0.45f, y, half * 0.55f, 13.0f }, juce::Justification::centredRight, 0.7f);
            const juce::Rectangle<float> bar (x, y + 15.0f, half, 6.0f);
            g.setColour (fab::barBg);
            g.fillRoundedRectangle (bar, 2.0f);
            g.setColour (col);
            if (frac > 0.0f) g.fillRoundedRectangle (bar.withWidth (juce::jmax (2.0f, bar.getWidth() * frac)), 2.0f);
        };
        meter (r.getX() + 8.0f, "LEVEL", dbStr (lvl, 0), frac01 (lvl, -60.0f, 0.0f), apui::accent());
        meter (r.getX() + 8.0f + half + 8.0f, "GR", juce::String (gr, 1), frac01 (-gr, 0.0f, 12.0f), fab::violet);
    }

    // the space the layout leaves empty says where the other groups went
    if (stripsR.getRight() - right > 160.0f)
    {
        const auto card = juce::Rectangle<float> (right + 12.0f, stripsR.getY(), stripsR.getRight() - right - 12.0f, stripsR.getHeight());
        g.setColour (grimoire::lightOn() ? fab::strip : fab::barBg.withAlpha (0.5f));   // (light: a paper card, not a grey block)
        g.fillRoundedRectangle (card, 8.0f);
        g.setColour (fab::border);
        g.drawRoundedRectangle (card.reduced (0.5f), 8.0f, 1.0f);
        g.setColour (apui::accent());
        g.setFont (fab::caps (9.0f));
        g.drawText (layoutName (layout.nCh).toUpperCase() + " BUS", card.reduced (14.0f, 10.0f).withHeight (16.0f), juce::Justification::centredLeft, false);
        g.setColour (fab::text.withAlpha (0.75f));
        g.setFont (hintFont (10.0f));
        g.drawFittedText ("One group on this layout. Centre, LFE, Sides and Rears get their own strips on a 5.1 or 7.1 track "
                          "(tone, glue depth, level and gain reduction; EDIT opens all of a group's controls).",
                          card.reduced (14.0f, 10.0f).withTrimmedTop (22.0f).toNearestInt(), juce::Justification::topLeft, 5, 0.9f);
    }
}
