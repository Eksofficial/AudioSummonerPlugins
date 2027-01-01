#include "ApothecaryEditor.h"

using namespace apo;

namespace
{
    constexpr int kW = ApothecaryAudioProcessorEditor::designW;

    // window plan (design pixels): the doctor above, the six tabs, one section below
    const juce::Rectangle<float> topR  (14.0f, 48.0f, 972.0f, 322.0f);
    const juce::Rectangle<float> plotR (506.0f, 86.0f, 468.0f, 230.0f);
    const juce::Rectangle<float> pageR (14.0f, 436.0f, 972.0f, 310.0f);
    constexpr int kTabY = 378, kTabW = 157, kTabStep = 163;
    constexpr float kRowX = 26.0f, kRowW = 412.0f, kRowTop = 122.0f, kFixW = 146.0f, kCardH = 54.0f;
    constexpr float kGlueX = 512.0f, kGroupRowY = 520.0f, kGroupPitch = 42.0f;   // GLUE's table of speaker groups

    // why each issue matters, short enough for the doctor's second line (kExplain has the whole story, on hover)
    const char* const kWhyShort[] = {
        "Clipped before this plugin. It cannot be taken out again.",
        "Peaks above 0 dBFS distort at conversion and in lossy codecs.",
        "It wastes headroom and clicks when sounds start or stop.",
        "It uses up headroom, and nobody hears it.",
        "Boomy on every system, and the limiter works for the bass.",
        "The mix sounds thick and instruments blur into each other.",
        "A closed-in, cardboard sound.",
        "Tiring and hard on the ears at volume.",
        "Hissy S and T sounds.",
        "Less bass than the rest of the mix: small and weak.",
        "Less top end than the rest of the mix: dark and lifeless.",
        "Peaks barely stand out: over-compressed, no punch.",
        "Voices or bass can vanish on phones and smart speakers.",
        "Part of the surround mix vanishes in stereo.",
        "Thin, hollow, and gone in mono.",
        "Boomy on a subwoofer, absent on everything else.",
        "The sub rattles and can be located by ear.",
        "It can clip the subwoofer path.",
        "The words are hard to follow.",
        "No platform takes it that loud.",
        "The level landed away from the target.",
        "The target cannot be reached under the ceiling.",
        "The quiet and loud parts are further apart than allowed.",
        "The image leans to one side.",
        "The room feels lopsided.",
        "The whole mix breathes with the loudest hits.",
        "Listeners reach for the volume." };
    static_assert (sizeof (kWhyShort) / sizeof (kWhyShort[0]) == (unsigned) kNumIssueKinds, "short reasons and issue kinds disagree");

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

    // "1.2" of a fold that cancels, "0.0" of one that does not
    float lossDb (float foldDb) { return juce::jmax (0.0f, -foldDb); }

    juce::String joinNames (const juce::StringArray& a, int most)
    {
        if (a.size() <= most) return a.joinIntoString (", ");
        juce::StringArray first (a); first.removeRange (most, a.size());
        return first.joinIntoString (", ") + " +" + juce::String (a.size() - most);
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
    if (grid)
        for (float db : { 12.0f, -12.0f })
        {
            g.setFont (fab::sans (7.5f));
            g.setColour (fab::dim.withAlpha (0.7f));
            g.drawText ((db > 0.0f ? "+" : "") + juce::String ((int) db), juce::Rectangle<float> (r.getX() + 3.0f, yOf (db) - 6.0f, 26.0f, 12.0f), juce::Justification::left, false);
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

// The DAW keeps the parameter names of 1.0; on screen some controls have plainer ones.
static juce::String screenName (int p)
{
    switch (p)
    {
        case pSpecOn: return "Loudness target";     case pSpec: return "Deliver to";
        case pCeiling: return "Peak ceiling";       case pSpecLfeCeil: return "LFE ceiling";
        case pRiderSpeed: return "Ride speed";      case pRiderRange: return "Ride up to";
        case pHold: return "Hold ride";             case pAuto: return "Auto-Fix";
        case pBassRedirect: return "Send bass to the LFE below";
        case pDlgDepth: return "Dip at most";       case pMonoBass: return "Mono bass below";
        case pSurBalance: return "Surrounds back / forward";
        case pSurFlip: return "Flip polarity";      case pRumbleHp: return "Rumble filter";
        case pBusLimit: return "Bus limiter";       case pBusCeiling: return "Limiter ceiling";
        case pLfeLowpass: return "LFE low-pass";    case pLfeLimit: return "LFE limit";
        default: return kParams[p].name;
    }
}

//==============================================================================
ApothecaryAudioProcessorEditor::ApothecaryAudioProcessorEditor (ApothecaryAudioProcessor& p)
    : proc (p),
      kWeight ("WEIGHT", " %", 0, fab::amber),
      kAir    ("AIR",    " %", 0, fab::amber),
      kDepth  ("DEPTH",  " %", 0, fab::amber),
      kPunch  ("PUNCH",  " %", 0, fab::amber),
      sBypass   ("BYPASS", fab::amber),
      sAuto     ("AUTO-FIX", fab::amber),
      sSpecOn   ("", fab::amber),
      sHold     ("HOLD RIDE", fab::amber),
      sBusLimit ("", fab::amber),
      sLfeLimit ("LFE LIMIT", fab::amber),
      riderSeg  (p.apvts, "riderSpeed", { "SLOW", "MEDIUM", "FAST" }, "RIDE SPEED"),
      flipSeg   (p.apvts, "surFlip", { "NORMAL", "SIDES", "REARS", "BOTH" }, "FLIP POLARITY"),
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
    presetBar.addExtraItems = [this] (juce::PopupMenu& m) { sk::extra::addUserPresetItems (m, proc.userPresets, proc.editorState.userPreset, 1000); };
    presetBar.onExtra = [this] (int r)
    {
        proc.userPresetMenu (r, *this, [this] { presetBar.overrideName = proc.editorState.userPreset; presetBar.repaint(); });
    };
    presetBar.overrideName = proc.editorState.userPreset;
    presetBar.setState (proc.getCurrentProgram(), presetEdited());
    presetBar.setTooltip ("Click for the list and your own presets; the arrows step through. Each sets only what it needs; bypass and Auto-Fix stay as they are.");
    addAndMakeVisible (sBypass);

    // ---- doctor ----
    addAndMakeVisible (sAuto);
    addAndMakeVisible (contextMenu);
    for (int i = 0; i < 6; ++i) addAndMakeVisible (rowTip[i]);
    for (int i = 0; i < 6; ++i)
    {
        fixButton[i].fontH = 9.5f;
        fixButton[i].onClick = [this, i] { proc.applyFix (i); };
        fixButton[i].setTooltip ("Applies this fix (a few settings, one undo step). Pressing it twice does the same as once.");
        addChildComponent (fixButton[i]);
    }
    showButton.fontH = 9.0f;
    showButton.onClick = [this] { showLastFix(); };
    showButton.setTooltip ("Opens the section where the last fix made its change and outlines the controls it set.");
    addChildComponent (showButton);
    undo.ignore (&showButton);
    mOutput = &mini (pOutput, "OUTPUT", fab::amber, -1, -1, 8.5f, 10.0f);

    // ---- tabs ----
    const char* tabTips[kNumTabs] = {
        "Character: four one-knob flavours (Weight, Air, Depth, Punch), each at a matched level.",
        "Tone: level and four tone bands for each speaker group, the rumble filter and the tilt.",
        "Glue: one compressor for the whole mix, and how each speaker group takes part in it.",
        "Space: width, mono bass, polarity, dialogue lift and what the LFE gets.",
        "Loudness: a delivery target with its slow level ride, and the bus limiter.",
        "Meters: every reading of the output: loudness, peaks, image, surround and channel levels." };
    for (int t = 0; t < kNumTabs; ++t)
    {
        tabs[t].onClick = [this, t] { openTab (t); };
        tabs[t].setTooltip (tabTips[t]);
        addAndMakeVisible (tabs[t]);
        undo.ignore (&tabs[t]);
    }

    // ---- character ----
    for (auto* k : { &kWeight, &kAir, &kDepth, &kPunch }) { addAndMakeVisible (*k); onPage (*k, tCharacter); k->setScale (1.36f); }

    // ---- tone (and each group's part in the glue) ----
    const char* fieldNames[kGF] = { "TRIM (LEVEL)", "GAIN", "FREQUENCY", "GAIN", "FREQUENCY", "Q", "GAIN", "FREQUENCY", "Q", "GAIN", "FREQUENCY", "", "" };
    for (int g = 0; g < kNumGroups; ++g)
    {
        for (int f = 0; f < kGF; ++f)
        {
            const bool glue = f == gfSens || f == gfDepth;
            mGroup[g][f] = glue ? &mini (gp (g, f), "", fab::amber, tGlue, g, 9.0f, 10.0f) : &mini (gp (g, f), fieldNames[f], fab::amber, tTone, g, 8.5f, 9.5f);
        }
        groupKey[g].onClick = [this, g] { openTab (tTone, g); };
        groupKey[g].setTooltip (juce::String (kGroupNames[g]) + " speakers: click to shape this group. The bar is its level.");
        groupKey[g].setTitle (juce::String (kGroupNames[g]) + " speakers");
        addChildComponent (groupKey[g]);
        onPage (groupKey[g], tTone);
        undo.ignore (&groupKey[g]);
    }
    mRumble = &mini (pRumbleHp, "RUMBLE FILTER", fab::amber, tTone, -1, 8.5f, 9.5f);
    mTilt   = &mini (pTilt, "TILT", fab::amber, tTone, -1, 8.5f, 9.5f);

    // ---- glue ----
    const std::pair<int, const char*> glue[7] = { { pGlueRatio, "AMOUNT (RATIO)" }, { pGlueThresh, "THRESHOLD" }, { pGlueAttack, "ATTACK" }, { pGlueRelease, "RELEASE" },
                                                  { pGlueMakeup, "MAKEUP GAIN" }, { pGlueMix, "MIX" }, { pGlueLink, "LINK THE SPEAKERS" } };
    for (int i = 0; i < 7; ++i) mGlue[i] = &mini (glue[i].first, glue[i].second, fab::amber, tGlue);
    mGlue[0]->format = [] (double v) { return v < 1.005 ? juce::String ("off") : juce::String (v, 2) + ":1"; };

    // ---- space ----
    mFrontW   = &mini (pFrontWidth, "FRONT WIDTH", fab::amber, tSpace);
    mSurW     = &mini (pSurWidth, "SURROUND WIDTH", fab::amber, tSpace);
    mSurBal   = &mini (pSurBalance, "SURROUNDS BACK / FORWARD", fab::amber, tSpace);
    mMonoBass = &mini (pMonoBass, "MONO BASS BELOW", fab::amber, tSpace);
    mDlg      = &mini (pDlgLift, "DIALOGUE LIFT", fab::amber, tSpace);
    mDlgDepth = &mini (pDlgDepth, "DIP AT MOST", fab::amber, tSpace);
    mLfeLp    = &mini (pLfeLowpass, "LFE LOW-PASS", fab::amber, tSpace);
    mRedirect = &mini (pBassRedirect, "SEND BASS TO THE LFE BELOW", fab::amber, tSpace);
    mLfeCeil  = &mini (pLfeCeiling, "LFE CEILING", fab::amber, tSpace);
    for (auto* m : { mLfeLp, mRedirect, mMonoBass, mRumble }) m->offAt = 0.0f;
    flipSeg.captionW = 96.0f; flipSeg.pt = 9.0f;
    addAndMakeVisible (flipSeg);   onPage (flipSeg, tSpace);
    sLfeLimit.labelPt = 10.0f;
    addAndMakeVisible (sLfeLimit); onPage (sLfeLimit, tSpace);

    // ---- loudness ----
    addAndMakeVisible (sSpecOn);   onPage (sSpecOn, tLoudness);
    specMenu.pt = 11.0f;
    addAndMakeVisible (specMenu);  onPage (specMenu, tLoudness);
    mTarget  = &mini (pTarget, "TARGET", fab::amber, tLoudness, -1, 8.5f, 9.5f);
    mCeiling = &mini (pCeiling, "PEAK CEILING", fab::amber, tLoudness, -1, 8.5f, 9.5f);
    mMaxLra  = &mini (pMaxLra, "MAX LRA", fab::amber, tLoudness, -1, 8.5f, 9.5f);
    mMaxLra->format = [] (double v) { return v < 0.05 ? juce::String ("none") : juce::String (v, 1) + " LU"; };
    mSpecLfe = &mini (pSpecLfeCeil, "LFE CEILING", fab::amber, tLoudness, -1, 8.5f, 9.5f);
    mRange   = &mini (pRiderRange, "RIDE UP TO", fab::amber, tLoudness, -1, 8.5f, 9.5f);
    mRange->format = [] (double v) { return "+/-" + juce::String (v, 1) + " dB"; };
    sHold.labelPt = 8.5f;
    addAndMakeVisible (sHold);     onPage (sHold, tLoudness);
    riderSeg.captionW = 80.0f; riderSeg.pt = 9.0f;
    addAndMakeVisible (riderSeg);  onPage (riderSeg, tLoudness);
    addAndMakeVisible (sBusLimit); onPage (sBusLimit, tLoudness);
    mBusCeil = &mini (pBusCeiling, "CEILING", fab::amber, tLoudness);

    // ---- meters ----
    resetButton.fontH = 9.5f;
    resetButton.onClick = [this] { proc.resetMeters(); };
    resetButton.setTooltip ("Clears the meters, the loudness history and the doctor's verdict, and starts listening again.");
    addAndMakeVisible (resetButton); onPage (resetButton, tMeters);

    // ---- attachments and help ----
    auto& s = proc.apvts;
    auto sl = [&] (int pi, juce::Slider& c) { sliderAtts.push_back (std::make_unique<SliderAtt> (s, kParams[pi].id, c)); c.setDoubleClickReturnValue (true, kParams[pi].def); };
    auto bt = [&] (int pi, juce::Button& c) { buttonAtts.push_back (std::make_unique<ButtonAtt> (s, kParams[pi].id, c)); };
    sl (pWeight, kWeight); sl (pAir, kAir); sl (pDepth, kDepth); sl (pPunch, kPunch);
    bt (pBypass, sBypass); bt (pAuto, sAuto); bt (pSpecOn, sSpecOn); bt (pHold, sHold); bt (pBusLimit, sBusLimit); bt (pLfeLimit, sLfeLimit);

    auto named = [this] (auto& c, int pi) { byParam[pi] = &c; c.setTooltip (proc.paramHelp (kParams[pi].id)); c.setTitle (screenName (pi)); };
    named (kWeight, pWeight); named (kAir, pAir); named (kDepth, pDepth); named (kPunch, pPunch);
    named (sBypass, pBypass); named (sAuto, pAuto); named (sSpecOn, pSpecOn); named (sHold, pHold); named (sBusLimit, pBusLimit); named (sLfeLimit, pLfeLimit);
    named (riderSeg, pRiderSpeed); named (flipSeg, pSurFlip); named (specMenu, pSpec); named (contextMenu, pContext);

    for (auto* t : { &tipVerdict, &tipBalance, &tipFoot }) addAndMakeVisible (*t);
    for (auto* t : { &tipLoud, &tipPeaks, &tipImage, &tipSurround, &tipChannels }) { addAndMakeVisible (*t); onPage (*t, tMeters); }
    addAndMakeVisible (tipReport);    onPage (tipReport, tLoudness);
    addAndMakeVisible (tipMacroRead); onPage (tipMacroRead, tCharacter);
    tipVerdict.setTooltip ("The doctor judges what you hear (the output) every tenth of a second. A problem must last a second to show and a few seconds to go. A fix applies a safe change; nothing changes the sound until you press one (or turn on Auto-Fix).");
    tipBalance.setTooltip ("Tonal balance in ten bands against the target curve (dashed). Bars: how far your mix is from the target. Line: the input, before the plugin. Marked bands are the ones the doctor flags. While the centre carries dialogue it is left out.");
    tipFoot.setTooltip ("Loudness is the integrated loudness since the last reset. True peak turns red at the ceiling in force. Mono loss is how much cancels when the mix is folded to mono (0 is none).");
    tipLoud.setTooltip ("Output loudness (BS.1770-4): momentary (400 ms), short-term (3 s), integrated (since reset) and the loudness range (LRA).");
    tipPeaks.setTooltip ("True peak (held 2 s), the highest since reset (TP max), and the crest factor: how far the peaks stand above the average level.");
    tipImage.setTooltip ("Width of the front pair, how much a fold-down to mono or stereo loses (0 dB = nothing cancels), and L/R correlation (+1 mono, 0 wide, below 0 out of phase).");
    tipSurround.setTooltip ("The LFE against the mains' low end, and the dialogue (the centre's speech band) against the rest. 5.1 and 7.1 only.");
    tipChannels.setTooltip ("Level (RMS) of each output channel.");
    tipReport.setTooltip ("What the loudness target is doing: the level ride (and its slow correction for the limiter), the limiter's gain reduction, the output loudness against the target, and whether the mix needs more headroom to meet it.");
    tipMacroRead.setTooltip ("The flavours keep the loudness the same: Level match is the gain they add or take back. Punch now is what Punch is adding at this moment.");

    readView();
    updateVisibility();
    setSize (designW, designH);
    sk::motion::finishEditor (*this, ambient, "Apothecary");
    timerCallback();
    startTimerHz (20);
}

ApothecaryAudioProcessorEditor::~ApothecaryAudioProcessorEditor() { stopTimer(); }

ApMini& ApothecaryAudioProcessorEditor::mini (int pi, const juce::String& label, const juce::Colour& acc, int onTab, int group, float labelPt, float valuePt)
{
    auto m = std::make_unique<ApMini> (label, pi, acc);
    m->setText (labelPt, valuePt);
    sliderAtts.push_back (std::make_unique<SliderAtt> (proc.apvts, kParams[pi].id, *m));
    m->setDoubleClickReturnValue (true, kParams[pi].def);
    m->setTooltip (proc.paramHelp (kParams[pi].id));
    m->setTitle (screenName (pi));   // for screen readers
    addAndMakeVisible (*m);
    if (onTab >= 0) onPage (*m, onTab, group);
    byParam[pi] = m.get();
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

float ApothecaryAudioProcessorEditor::peakLimitDb() const
{
    float c = 0.0f;   // with both limiters on the lower ceiling wins, as in the engine
    if (proc.value (pSpecOn) > 0.5f)   c = juce::jmin (c, proc.value (pCeiling));
    if (proc.value (pBusLimit) > 0.5f) c = juce::jmin (c, proc.value (pBusCeiling));
    return c;
}

juce::String ApothecaryAudioProcessorEditor::groupName (int g) const
{
    return layout.nCh == 1 ? juce::String ("Main") : (layout.nCh == 2 ? juce::String ("Stereo") : juce::String (kGroupNames[g]));
}

void ApothecaryAudioProcessorEditor::styleChanged()
{
    fab::applyStyle();
    repaint();
    for (auto* c : getChildren()) c->repaint();
}

//==============================================================================
// Sections
int ApothecaryAudioProcessorEditor::tabOf (int p)
{
    if (p >= kFirstGroupParam)
    {
        const int f = (p - kFirstGroupParam) % kGF;
        return f == gfSens || f == gfDepth ? tGlue : tTone;
    }
    switch (p)
    {
        case pWeight: case pAir: case pDepth: case pPunch: return tCharacter;
        case pRumbleHp: case pTilt: return tTone;
        case pGlueThresh: case pGlueRatio: case pGlueAttack: case pGlueRelease: case pGlueMakeup: case pGlueLink: case pGlueMix: return tGlue;
        case pFrontWidth: case pSurWidth: case pSurBalance: case pMonoBass: case pSurFlip: case pDlgLift: case pDlgDepth:
        case pLfeLowpass: case pBassRedirect: case pLfeLimit: case pLfeCeiling: return tSpace;
        case pSpecOn: case pSpec: case pTarget: case pCeiling: case pMaxLra: case pSpecLfeCeil: case pRiderSpeed: case pRiderRange: case pHold:
        case pBusLimit: case pBusCeiling: return tLoudness;
        default: return -1;   // output, Auto-Fix, bypass, context: always in view
    }
}

void ApothecaryAudioProcessorEditor::openTab (int t, int group)
{
    proc.viewTab.store (t);
    if (group >= 0) proc.viewGroup.store (group);
    readView();
    updateVisibility();
}

void ApothecaryAudioProcessorEditor::readView()
{
    tab = juce::jlimit (0, (int) kNumTabs - 1, proc.viewTab.load());
    toneGroup = juce::jlimit (0, (int) kNumGroups - 1, proc.viewGroup.load());
    if (! layout.groupPresent[toneGroup]) toneGroup = gFront;
}

void ApothecaryAudioProcessorEditor::updateVisibility()
{
    for (auto& it : pageItems)
        it.c->setVisible (it.tab == tab && (it.group < 0 || (layout.groupPresent[it.group] && (it.tab != tTone || it.group == toneGroup))));
    for (int g = 0; g < kNumGroups; ++g)
    {
        groupKey[g].setVisible (tab == tTone && layout.groupPresent[g]);
        if (groupKey[g].picked != (g == toneGroup)) { groupKey[g].picked = g == toneGroup; groupKey[g].repaint(); }
    }
    for (int t = 0; t < kNumTabs; ++t)
    {
        tabs[t].open = t == tab;
        tabs[t].setBounds (14 + kTabStep * t, kTabY, kTabW, t == tab ? ApTab::kOpenH : ApTab::kH);
        tabs[t].repaint();
    }
    repaint();
}

std::vector<std::pair<int, int>> ApothecaryAudioProcessorEditor::fixPages() const
{
    std::vector<std::pair<int, int>> pages;
    for (const auto& c : proc.getLastFix())
    {
        const int t = tabOf (c.param);
        if (t < 0 || ! proc.setByDoctor (c.param)) continue;
        const std::pair<int, int> page (t, t == tTone && c.param >= kFirstGroupParam ? (c.param - kFirstGroupParam) / kGF : -1);
        if (std::find (pages.begin(), pages.end(), page) == pages.end()) pages.push_back (page);
    }
    return pages;
}

void ApothecaryAudioProcessorEditor::showLastFix()
{
    const auto pages = fixPages();
    if (pages.empty()) return;
    const auto& page = pages[showStep % pages.size()];
    openTab (page.first, page.second);
    showStep = (showStep + 1) % pages.size();
    flashUntil = juce::Time::getMillisecondCounterHiRes() + 2500.0;
    placeDoctor();   // the button names the next place
    repaint();
}

// "Front, Sides low-mid bell -6.0 dB at 245 Hz", only what still stands
juce::String ApothecaryAudioProcessorEditor::lastFixText() const
{
    std::vector<ParamChange> fix;
    for (const auto& c : proc.getLastFix()) if (proc.setByDoctor (c.param)) fix.push_back (c);
    if (fix.empty()) return "Its settings were changed or taken back since.";
    juce::StringArray items;
    const std::pair<int, const char*> fields[] = { { gfLowDb, "low shelf" }, { gfB1Db, "low-mid bell" }, { gfB2Db, "high-mid bell" }, { gfHighDb, "high shelf" }, { gfTrim, "trim" } };
    for (auto& f : fields)
    {
        std::vector<std::pair<juce::String, juce::StringArray>> same;   // speaker groups that got the same setting share an entry
        for (const auto& c : fix)
        {
            if (c.param < kFirstGroupParam || (c.param - kFirstGroupParam) % kGF != f.first) continue;
            const int g = (c.param - kFirstGroupParam) / kGF;
            juce::String t = juce::String (f.second) + " " + signedStr (c.value) + " dB";
            if (f.first != gfTrim)
            {
                const float hz = proc.value (gp (g, f.first + 1));
                t += " at " + (hz >= 1000.0f ? juce::String (hz / 1000.0f, 1) + " kHz" : juce::String (juce::roundToInt (hz)) + " Hz");
            }
            auto it = std::find_if (same.begin(), same.end(), [&t] (const auto& e) { return e.first == t; });
            if (it == same.end()) { same.push_back ({ t, {} }); it = same.end() - 1; }
            it->second.add (groupName (g));
        }
        for (const auto& e : same) items.add (e.second.joinIntoString (", ") + " " + e.first);
    }
    for (const auto& c : fix)
    {
        if (c.param >= kFirstGroupParam) continue;
        const auto& pi = kParams[c.param];
        if (pi.kind == kToggle) items.add (screenName (c.param) + (c.value > 0.5f ? " on" : " off"));
        else if (pi.kind == kChoice) items.add (screenName (c.param) + ": " + juce::StringArray::fromTokens (pi.choices, "|", "")[juce::roundToInt (c.value)]);
        else items.add (screenName (c.param) + " " + fixed (c.value, pi.decimals) + (juce::String (pi.unit) == ":1" ? "" : " ") + pi.unit);
    }
    return "Changed: " + items.joinIntoString (", ");
}

// What every section is doing now, in a few words.
void ApothecaryAudioProcessorEditor::updateTabs()
{
    const auto& A = proc.getAnalysis();
    auto v = [this] (int p) { return proc.value (p); };
    auto moved = [&] (int p) { return std::abs (v (p) - kParams[p].def) > 1.0e-3f * juce::jmax (1.0f, std::abs (kParams[p].def)); };

    {   // character
        juce::StringArray on; juce::String one;
        const std::pair<int, const char*> m[] = { { pWeight, "Weight" }, { pAir, "Air" }, { pDepth, "Depth" }, { pPunch, "Punch" } };
        for (auto& k : m)
            if (v (k.first) > 0.05f && ! (k.first == pDepth && layout.nCh == 1)) { on.add (k.second); one = juce::String (k.second) + " " + fixed (v (k.first), 0) + " %"; }
        tabs[tCharacter].setState (on.isEmpty() ? juce::String ("Unchanged") : (on.size() == 1 ? one : joinNames (on, 3)), on.isEmpty() ? 0 : 1);
    }
    {   // tone
        juce::StringArray on;
        for (int g = 0; g < kNumGroups; ++g)
            if (layout.groupPresent[g])
                for (int f : { (int) gfTrim, (int) gfLowDb, (int) gfB1Db, (int) gfB2Db, (int) gfHighDb })
                    if (std::abs (v (gp (g, f))) > 0.04f) { on.add (layout.nCh <= 2 ? juce::String ("EQ") : groupName (g)); break; }
        if (layout.nCh <= 2 && ! on.isEmpty() && std::abs (v (gp (gFront, gfTrim))) > 0.04f)
        {
            bool bands = false;
            for (int f : { (int) gfLowDb, (int) gfB1Db, (int) gfB2Db, (int) gfHighDb }) bands |= std::abs (v (gp (gFront, f))) > 0.04f;
            if (! bands) on.set (0, "Trim"); else on.add ("trim");
        }
        if (v (pRumbleHp) >= 10.0f) on.add (on.isEmpty() ? "Rumble filter" : "rumble");
        if (std::abs (v (pTilt)) > 0.04f) on.add (on.isEmpty() ? "Tilt" : "tilt");
        tabs[tTone].setState (on.isEmpty() ? juce::String ("Unchanged") : joinNames (on, 3), on.isEmpty() ? 0 : 1);
    }
    {   // glue (the makeup gain works at 1:1 too)
        float gr = 0.0f;
        for (int k = 0; k < kNumGroups; ++k) if (layout.groupPresent[k]) gr = juce::jmin (gr, A.dyn.glueGrDb[k]);
        const float ratio = v (pGlueRatio);
        if (ratio > 1.005f) tabs[tGlue].setState (juce::String (ratio, 1).trimCharactersAtEnd ("0").trimCharactersAtEnd (".") + ":1, taking " + fixed (-gr, 1) + " dB", 1);
        else if (v (pGlueMakeup) > 0.04f) tabs[tGlue].setState ("Off, makeup " + signedStr (v (pGlueMakeup)) + " dB", 1);
        else tabs[tGlue].setState ("Off", 0);
    }
    {   // space: only what this layout has
        const bool stereo = layout.nCh >= 2, sur = layout.groupPresent[gSides], lfe = layout.groupPresent[gLfe], ce = layout.groupPresent[gCentre];
        juce::StringArray on; juce::String one;
        auto add = [&] (bool use, const char* name, const juce::String& value) { if (use) { on.add (name); one = juce::String (name) + " " + value; } };
        add (stereo && moved (pFrontWidth), "Width", fixed (v (pFrontWidth), 0) + " %");
        add (sur && moved (pSurWidth), "Surr. width", fixed (v (pSurWidth), 0) + " %");
        add (sur && moved (pSurBalance), "Surrounds", signedStr (v (pSurBalance)) + " dB");
        add (stereo && v (pMonoBass) >= 20.0f, "Mono bass", fixed (v (pMonoBass), 0) + " Hz");
        const int flip = juce::roundToInt (v (pSurFlip));   // sides, rears, both
        add (sur && (flip == 1 || flip == 3 || (flip == 2 && layout.groupPresent[gRears])), "Polarity", "flipped");
        add (ce && v (pDlgLift) > 0.05f, "Dialogue", fixed (v (pDlgLift), 0) + " %");
        add (lfe && v (pLfeLowpass) >= 30.0f, "LFE filter", fixed (v (pLfeLowpass), 0) + " Hz");
        add (lfe && v (pBassRedirect) >= 30.0f, "Bass to LFE", fixed (v (pBassRedirect), 0) + " Hz");
        add (lfe && v (pLfeLimit) > 0.5f, "LFE limit", fixed (v (pLfeCeiling), 1) + " dB");
        tabs[tSpace].setState (on.isEmpty() ? juce::String ("Unchanged") : (on.size() == 1 ? one : joinNames (on, 2)), on.isEmpty() ? 0 : 1);
    }
    {   // loudness
        const auto& s = A.spec;
        const bool on = v (pSpecOn) > 0.5f, lim = v (pBusLimit) > 0.5f;
        if (! on) tabs[tLoudness].setState (lim ? "Limiter at " + fixed (v (pBusCeiling), 1) + " dBTP" : juce::String ("No target, no limiter"), lim ? 1 : 0);
        else if (s.headroomNeededDb >= 0.5f) tabs[tLoudness].setState ("Needs " + fixed (s.headroomNeededDb, 1) + " dB headroom", s.headroomNeededDb >= 2.0f ? 2 : 1);   // the doctor's own limits
        else if (s.state == kSpecHolding) tabs[tLoudness].setState ("Held, " + signedStr (s.riderGainDb) + " dB", 1);
        else if (s.state == kSpecListening) tabs[tLoudness].setState ("Listening", 1);
        else tabs[tLoudness].setState ((s.riderAtLimit ? "Ride at its range, " : (s.onTarget ? "On target, " : "Steering, ")) + signedStr (s.riderGainDb) + " dB", 1);
    }
    {   // meters
        const float over = A.post.truePeakDb - peakLimitDb();
        const bool hot = A.post.truePeakDb > -119.0f && over > -0.05f;
        tabs[tMeters].setState (hot ? (over > 0.05f ? "Peak over by " + fixed (over, 1) + " dB" : juce::String ("Peak at the ceiling"))
                                    : (A.post.truePeakDb > -119.0f ? juce::String ("No peaks over") : juce::String ("No sound yet")), hot ? 2 : 0);
    }
}

//==============================================================================
// The doctor's rows: with room to spare each problem brings its reason, with many they close up. The card for the last fix sits under
// them; with five or six problems its news takes the line under the verdict instead.
ApothecaryAudioProcessorEditor::DoctorPlan ApothecaryAudioProcessorEditor::doctorPlan() const
{
    DoctorPlan d;
    const Verdict& vd = proc.getVerdict();
    d.n = vd.listening ? 0 : vd.n;
    const bool news = ! vd.listening && (vd.outcome.pending || vd.outcome.state != 0);
    d.card = news && d.n <= 4;
    d.big = d.n + (d.card ? 1 : 0) <= 3;
    if (! d.big) { d.rowH = 29.0f; d.pitch = 32.0f; }
    d.cardY = kRowTop + d.pitch * (float) d.n + 4.0f;
    return d;
}

juce::Rectangle<float> ApothecaryAudioProcessorEditor::rowArea (const DoctorPlan& d, int i) const
{
    return { kRowX, kRowTop + d.pitch * (float) i, kRowW, d.rowH };
}

void ApothecaryAudioProcessorEditor::placeDoctor()
{
    const DoctorPlan d = doctorPlan();
    const Verdict& vd = proc.getVerdict();
    for (int i = 0; i < 6; ++i)
    {
        const auto r = rowArea (d, i);
        juce::String tip;
        const bool row = i < d.n, fix = row && vd.issue[i].hasFix;
        if (row) tip = juce::String (kExplain[vd.issue[i].kind].why) + "\n\nFix: " + kExplain[vd.issue[i].kind].fix;
        if (rowTip[i].getTooltip() != tip) rowTip[i].setTooltip (tip);
        rowTip[i].setVisible (row);
        rowTip[i].setBounds (r.withTrimmedRight (kFixW + 12.0f).toNearestInt());
        fixButton[i].setBounds (juce::Rectangle<float> (r.getRight() - kFixW - 8.0f, r.getCentreY() - 12.0f, kFixW, 24.0f).toNearestInt());
        fixButton[i].setVisible (fix);
        if (fix)
        {
            const juce::String label (vd.issue[i].fix.label);
            if (fixButton[i].getButtonText() != label) fixButton[i].setButtonText (label);
            const bool bad = vd.issue[i].level >= 2;
            fixButton[i].colour = [bad] { return bad ? apui::badColour() : apui::lookColour(); };
        }
    }
    const auto pages = fixPages();
    if (vd.outcome.pending != fixWasPending) { fixWasPending = vd.outcome.pending; if (fixWasPending) showStep = 0; }
    if (showStep >= pages.size()) showStep = 0;
    const juce::String show = pages.size() > 1 ? "SHOW ME " + juce::String ((int) showStep + 1) + "/" + juce::String ((int) pages.size()) : juce::String ("SHOW ME");
    if (showButton.getButtonText() != show) showButton.setButtonText (show);
    showButton.setVisible (d.card && ! pages.empty());
    showButton.setBounds (juce::Rectangle<float> (kRowX + kRowW - 98.0f, d.cardY + 27.0f, 90.0f, 21.0f).toNearestInt());
}

void ApothecaryAudioProcessorEditor::timerCallback()
{
    if (proc.engineChannels() != shownChannels)
    {
        shownChannels = proc.engineChannels();
        layout = Layout::make (shownChannels);
        readView();
        resized();
        updateVisibility();
    }
    {   // a session loaded, or another window of this plugin turned a page
        const int t = tab, g = toneGroup;
        readView();
        if (t != tab || g != toneGroup) updateVisibility();
    }
    undo.tick();
    undoButton.setEnabled (undo.canUndo());
    redoButton.setEnabled (undo.canRedo());
    presetBar.setState (proc.getCurrentProgram(), presetEdited());
    if (presetBar.overrideName != proc.editorState.userPreset) { presetBar.overrideName = proc.editorState.userPreset; presetBar.repaint(); }
    placeDoctor();
    updateTabs();

    const auto& A = proc.getAnalysis();
    for (int g = 0; g < kNumGroups; ++g)
    {
        float lvl = kSilenceDb;
        for (int c = 0; c < layout.nCh; ++c) if (layout.group[c] == g) lvl = juce::jmax (lvl, A.post.channelRmsDb[c]);
        const float t = proc.value (gp (g, gfTrim));
        groupKey[g].label = groupName (g).toUpperCase();
        groupKey[g].trim = std::abs (t) > 0.04f ? "trim " + signedStr (t) : juce::String();
        groupKey[g].levelDb = lvl;
    }

    // dim what the layout cannot use or what is switched off (never hidden)
    const bool mono = layout.nCh == 1, surround = layout.groupPresent[gCentre];
    const bool hasLfe = layout.groupPresent[gLfe], hasSur = layout.groupPresent[gSides];
    auto dim = [] (juce::Component& c, bool active) { c.setAlpha (active ? 1.0f : grimoire::dimmed (0.42f)); };
    dim (kDepth, ! mono);
    dim (*mFrontW, ! mono); dim (*mMonoBass, ! mono);
    dim (*mSurW, hasSur); dim (*mSurBal, hasSur); dim (flipSeg, hasSur);
    flipSeg.dimMask = hasSur && ! layout.groupPresent[gRears] ? 0b1100 : 0;
    dim (*mDlg, surround); dim (*mDlgDepth, surround && proc.value (pDlgLift) > 0.05f);
    dim (*mLfeLp, hasLfe); dim (sLfeLimit, hasLfe); dim (*mRedirect, hasLfe);
    dim (*mLfeCeil, hasLfe && proc.value (pLfeLimit) > 0.5f);
    const bool specOn = proc.value (pSpecOn) > 0.5f;
    for (juce::Component* c : { (juce::Component*) mTarget, (juce::Component*) mCeiling, (juce::Component*) mMaxLra, (juce::Component*) mRange,
                                (juce::Component*) &riderSeg, (juce::Component*) &sHold, (juce::Component*) &specMenu })
        dim (*c, specOn);
    dim (*mSpecLfe, hasLfe && specOn);
    dim (*mBusCeil, proc.value (pBusLimit) > 0.5f);
    const bool glueOn = proc.value (pGlueRatio) > 1.005f, makeup = proc.value (pGlueMakeup) > 0.04f;
    for (auto* m : { mGlue[1], mGlue[2], mGlue[3], mGlue[6] }) dim (*m, glueOn);
    dim (*mGlue[5], glueOn || makeup);   // the mix also blends the makeup gain, which works at 1:1
    for (int g = 0; g < kNumGroups; ++g) for (int f : { (int) gfSens, (int) gfDepth }) dim (*mGroup[g][f], glueOn);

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
    licenseButton.setBounds (562, 8, 72, 24);
    sBypass.setBounds (kW - 14 - 140 - 18 - 150, 8, 150, 24);
    styleSwitch.setBounds (kW - 14 - 140, 8, 140, 24);

    // doctor
    contextMenu.setBounds (326, 62, 112, 20);
    sAuto.setBounds (262, 90, 176, 20);
    tipVerdict.setBounds (26, 54, 232, 62);
    tipFoot.setBounds (26, 320, 298, 46);
    mOutput->setBounds (330, 325, 108, 34);
    tipBalance.setBounds (460, 52, 520, 312);
    placeDoctor();

    // character: four large dials (FabKnob draws a 104 x 120 cell, scaled)
    {
        FabKnob* k[4] = { &kWeight, &kAir, &kDepth, &kPunch };
        for (int i = 0; i < 4; ++i) k[i]->setBounds (40 + 196 * i, 482, 180, 164);
        tipMacroRead.setBounds (838, 486, 140, 200);
    }

    // tone
    for (int g = 0, row = 0; g < kNumGroups; ++g)
        if (layout.groupPresent[g]) groupKey[g].setBounds (30, 478 + 50 * row++, 168, 42);
    for (int g = 0; g < kNumGroups; ++g)
    {
        auto& m = mGroup[g];
        m[gfTrim]->setBounds (330, 474, 190, 26);
        const int cw = 116, step = 135, y = 630;
        const int cell[kGF][2] = { { -1, 0 }, { 0, 0 }, { 0, 1 }, { 1, 0 }, { 1, 1 }, { 1, 2 }, { 2, 0 }, { 2, 1 }, { 2, 2 }, { 3, 0 }, { 3, 1 }, { -1, 0 }, { -1, 0 } };
        for (int f = 0; f < kGF; ++f)
            if (cell[f][0] >= 0) m[f]->setBounds (216 + step * cell[f][0], y + 32 * cell[f][1], cw, 28);
    }
    mRumble->setBounds (768, 502, 202, 26);
    mTilt->setBounds (768, 560, 202, 26);

    // glue: two columns, and a row for every speaker group
    for (int i = 0; i < 7; ++i) mGlue[i]->setBounds (30 + 232 * (i % 2), 486 + 50 * (i / 2), 212, 30);
    for (int g = 0, row = 0; g < kNumGroups; ++g)
        if (layout.groupPresent[g])
        {
            const int y = (int) (kGroupRowY + kGroupPitch * (float) row++);
            mGroup[g][gfSens]->setBounds ((int) kGlueX + 80, y, 134, 28);
            mGroup[g][gfDepth]->setBounds ((int) kGlueX + 230, y, 134, 28);
        }

    // space
    {
        ApMini* a[4] = { mFrontW, mSurW, mSurBal, mMonoBass };
        for (int i = 0; i < 4; ++i) a[i]->setBounds (30, 506 + 42 * i, 290, 30);
        flipSeg.setBounds (30, 686, 290, 26);
        mDlg->setBounds (354, 506, 290, 30); mDlgDepth->setBounds (354, 548, 290, 30);
        mLfeLp->setBounds (678, 506, 290, 30); mRedirect->setBounds (678, 548, 290, 30);
        sLfeLimit.setBounds (678, 596, 290, 24); mLfeCeil->setBounds (678, 632, 290, 30);
    }

    // loudness
    sSpecOn.setBounds (238, 478, 82, 22);
    specMenu.setBounds (30, 506, 290, 26);
    mTarget->setBounds (30, 542, 140, 28);  mCeiling->setBounds (180, 542, 140, 28);
    mMaxLra->setBounds (30, 578, 140, 28);  mSpecLfe->setBounds (180, 578, 140, 28);
    mRange->setBounds (30, 614, 140, 28);   sHold.setBounds (180, 618, 140, 22);
    riderSeg.setBounds (30, 664, 290, 26);
    tipReport.setBounds (346, 476, 306, 254);
    sBusLimit.setBounds (886, 478, 82, 22);
    mBusCeil->setBounds (678, 508, 290, 30);

    // meters
    resetButton.setBounds (860, 450, 110, 24);
    tipLoud.setBounds (26, 480, 232, 176); tipPeaks.setBounds (268, 480, 232, 176); tipImage.setBounds (508, 480, 232, 176); tipSurround.setBounds (750, 480, 226, 176);
    tipChannels.setBounds (26, 664, 950, 60);
}

//==============================================================================
void ApothecaryAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (fab::bg);
    grimoire::backdropWash (g, getLocalBounds().toFloat());   // (Slate: the accent deepens toward the foot)
    grimoire::background (g, getLocalBounds().toFloat());
    g.setColour (fab::bar.withAlpha (0.6f));
    g.fillRect (0, 0, kW, 40);
    g.setColour (fab::border);
    g.fillRect (0, 40, kW, 1);
    grimoire::title (g, "Apothe", "cary", juce::Rectangle<float> (20.0f, 2.0f, 172.0f, 38.0f), 22.0f);

    apui::panel (g, topR, {});
    paintDoctor (g);
    g.setColour (fab::border);
    g.fillRect (452.0f, 60.0f, 1.0f, 298.0f);
    paintBalance (g);

    apui::panel (g, pageR, {});
    {   // the section's name and what it is for
        const std::pair<const char*, const char*> lead[kNumTabs] = {
            { "CHARACTER", "Four one-knob flavours. The level is matched, so you hear the change and not a louder mix." },
            { "TONE", layout.nCh > 2 ? "Pick a speaker group, then shape it. The doctor makes its cuts here." : "Shape the balance by hand. The doctor makes its cuts here." },
            { "GLUE", "One compressor across the whole mix. Raise Amount above 1:1 to start it." },
            { "SPACE", layout.nCh > 2 ? "How wide it sits, how clear the words are, and what the sub gets." : "How wide it sits. Dimmed controls need a 5.1 or 7.1 track." },
            { "LOUDNESS", "Lands the mix on a delivery level, or just catches the peaks." },
            { "METERS", "Everything measured at the output." } };
        const auto f = fab::caps (12.0f);
        g.setColour (apui::accent()); g.setFont (f);
        g.drawText (lead[tab].first, juce::Rectangle<float> (30.0f, 446.0f, 200.0f, 22.0f), juce::Justification::centredLeft, false);
        const float x = 42.0f + juce::GlyphArrangement::getStringWidth (f, lead[tab].first);
        g.setColour (fab::dim); g.setFont (hintFont (11.0f));
        fab::fitText (g, lead[tab].second, { x, 447.0f, (tab == tMeters ? 850.0f : 970.0f) - x, 22.0f }, juce::Justification::centredLeft, 0.75f);
    }
    switch (tab)
    {
        case tCharacter: paintCharacter (g); break;
        case tTone:      paintTone (g); break;
        case tGlue:      paintGlue (g); break;
        case tSpace:     paintSpace (g); break;
        case tLoudness:  paintLoudness (g); break;
        default:         paintMeters (g); break;
    }

    // footer: layout and latency left, the credit right
    const auto& A = proc.getAnalysis();
    g.setColour (fab::dim);
    g.setFont (fab::sans (9.0f));
    const double ms = 1000.0 * A.latencySamples / juce::jmax (1.0, A.sampleRate);
    fab::fitText (g, layoutName (layout.nCh) + "  |  latency " + juce::String (A.latencySamples) + " samples (" + juce::String (ms, 1) + " ms)",
                  { 16.0f, 751.0f, 330.0f, 16.0f }, juce::Justification::centredLeft);
    grimoire::credit (g, juce::Rectangle<float> (360.0f, 751.0f, (float) kW - 376.0f, 16.0f), fab::dim.withAlpha (0.8f));
}

// SHOW ME: an outline round the controls the last fix set
void ApothecaryAudioProcessorEditor::paintOverChildren (juce::Graphics& g)
{
    const double left = flashUntil - juce::Time::getMillisecondCounterHiRes();
    if (left <= 0.0) return;
    g.setColour (apui::okColour().withAlpha ((float) juce::jlimit (0.0, 1.0, left / 600.0)));
    for (const auto& c : proc.getLastFix())
        if (auto* k = byParam[c.param]; k != nullptr && k->isVisible() && tabOf (c.param) == tab && proc.setByDoctor (c.param))
            grimoire::drawBox (g, k->getBounds().toFloat().expanded (4.0f, 3.0f), 4.0f, 1.6f);
}

void ApothecaryAudioProcessorEditor::paintDoctor (juce::Graphics& g)
{
    const Verdict& vd = proc.getVerdict();
    const DoctorPlan d = doctorPlan();
    const bool bypassed = proc.value (pBypass) > 0.5f;

    juce::Colour hc = fab::dim;
    const juce::String head = vd.listening ? juce::String ("LISTENING...") : juce::String (vd.headline);
    if (! vd.listening) hc = vd.level == 0 ? apui::okColour() : (vd.level == 1 ? apui::lookColour() : apui::badColour());
    g.setColour (hc);
    g.setFont (fab::caps (22.0f));
    fab::fitText (g, head, { 28.0f, 56.0f, 226.0f, 40.0f }, juce::Justification::centredLeft, 0.7f);
    g.setColour (fab::dim);
    g.setFont (fab::caps (8.5f));
    fab::fitText (g, "JUDGE AS", { 258.0f, 62.0f, 62.0f, 20.0f }, juce::Justification::centredRight, 0.7f);

    // the line under the verdict: a message, how much there is to check, or (with a full list) the news of the last fix
    juce::String sub = bypassed ? "bypassed: judging the untouched input" : "judged on the output, what you hear";
    const int looks = vd.n - vd.problems;
    if (! vd.listening && vd.n > 0 && ! bypassed)
        sub = vd.problems == 0 ? juce::String (vd.n) + (vd.n == 1 ? " thing to check" : " things to check, worst first")
            : (looks > 0 ? "and " + juce::String (looks) + (looks == 1 ? " thing" : " things") + " worth a look, worst first" : juce::String (vd.n > 1 ? "worst first" : "in what you hear now"));
    juce::Colour sc = fab::dim;

    const Outcome& oc = vd.outcome;
    juce::String news; juce::Colour nc = apui::accent();
    if (oc.pending) news = juce::String ("Checking the ") + kRules[oc.kind].name + " fix: listening for 10 s...";
    else if (oc.state != 0)
    {
        news = oc.text;
        nc = oc.state <= 2 ? apui::okColour() : (oc.state == 3 ? apui::lookColour() : apui::badColour());
        if (oc.state >= 4) news += oc.fromAuto ? "  (taken back)" : "  (undo arrow reverts)";
    }
    const juce::String note = proc.getNotice();
    if (note.isNotEmpty()) { sub = note; sc = apui::accent(); }
    else if (news.isNotEmpty() && ! d.card && ! vd.listening) { sub = news; sc = nc; }
    g.setColour (sc);
    g.setFont (hintFont (note.isNotEmpty() || sc != fab::dim ? 9.5f : 11.0f));
    g.drawFittedText (sub, juce::Rectangle<float> (30.0f, 92.0f, 228.0f, 28.0f).toNearestInt(), juce::Justification::centredLeft, 2, 0.75f);

    if (d.n == 0)
    {
        g.setColour (fab::dim);
        g.setFont (hintFont (11.5f));
        const juce::String msg = vd.listening
            ? "Play the mix. The doctor listens for a few seconds before it judges, and nothing changes the sound until you press a fix (or turn on Auto-Fix)."
            : "Nothing stands out. The doctor keeps listening: problems show up here, one line each, with a fix where a safe one exists.";
        g.drawFittedText (msg, juce::Rectangle<float> (34.0f, d.card ? d.cardY + kCardH + 10.0f : 134.0f, 396.0f, 74.0f).toNearestInt(), juce::Justification::topLeft, 4, 0.9f);
    }

    for (int i = 0; i < d.n; ++i)
    {
        const Issue& is = vd.issue[i];
        const auto row = rowArea (d, i);
        g.setColour (fab::bg.withAlpha (0.45f));
        grimoire::fillBox (g, row, 4.0f);
        const juce::Colour c = is.level >= 2 ? apui::badColour() : apui::lookColour();
        // severity bar: 1..2 worth a look, 2..10 problem
        const juce::Rectangle<float> bar (row.getX() + 3.0f, row.getY() + 3.0f, 5.0f, row.getHeight() - 6.0f);
        g.setColour (fab::track);
        g.fillRoundedRectangle (bar, 1.0f);
        const float f = juce::jlimit (0.15f, 1.0f, is.severity / 6.0f);
        g.setColour (c);
        g.fillRoundedRectangle (bar.withTop (bar.getBottom() - bar.getHeight() * f), 1.0f);

        const float right = is.hasFix ? row.getRight() - kFixW - 14.0f : row.getRight() - 6.0f;
        const juce::Rectangle<float> tr (row.getX() + 16.0f, row.getY(), right - row.getX() - 16.0f, row.getHeight());
        g.setColour (fab::text);
        const auto tf = fab::sans (d.big ? 10.5f : 9.5f, d.big);
        g.setFont (tf);
        const juce::String text (is.text);
        // the reason goes under a problem that fits one line; a long problem takes both lines itself
        if (d.big && juce::GlyphArrangement::getStringWidth (tf, text) * 0.85f <= tr.getWidth())
        {
            fab::fitText (g, text, tr.withHeight (20.0f).translated (0.0f, 3.0f), juce::Justification::centredLeft, 0.8f);
            g.setColour (fab::dim);
            g.setFont (hintFont (9.5f));
            g.drawFittedText (kWhyShort[is.kind], tr.withTrimmedTop (22.0f).withTrimmedBottom (2.0f).toNearestInt(), juce::Justification::topLeft, 2, 0.85f);
        }
        else g.drawFittedText (text, tr.toNearestInt(), juce::Justification::centredLeft, d.big ? 3 : 2, 0.8f);
    }

    if (d.card)   // what the last fix did, and what it changed
    {
        const juce::Rectangle<float> card (kRowX, d.cardY, kRowW, kCardH);
        g.setColour (nc.withAlpha (0.07f)); grimoire::fillBox (g, card, 4.0f);
        g.setColour (nc.withAlpha (0.5f));  grimoire::drawBox (g, card.reduced (0.5f), 4.0f, 1.0f);
        g.setColour (nc);
        g.setFont (fab::sans (10.5f, true));
        fab::fitText (g, news, { card.getX() + 12.0f, card.getY() + 4.0f, card.getWidth() - 24.0f, 21.0f }, juce::Justification::centredLeft, 0.7f);
        if (! proc.getLastFix().empty())
        {
            g.setColour (fab::dim);
            g.setFont (fab::sans (9.0f));
            g.drawFittedText (lastFixText(), juce::Rectangle<float> (card.getX() + 12.0f, card.getY() + 25.0f, card.getWidth() - 122.0f, 26.0f).toNearestInt(), juce::Justification::centredLeft, 2, 0.8f);
        }
    }

    // always in view: loudness, true peak, mono loss (the output level is a slider beside them)
    g.setColour (fab::border);
    g.fillRect (28.0f, 318.0f, 410.0f, 1.0f);
    const TapAnalysis& t = proc.getAnalysis().post;
    const bool hot = t.truePeakDb > -119.0f && t.truePeakDb > peakLimitDb() - 0.05f;
    struct F { const char* label; juce::String value; const char* unit; juce::Colour col; };
    const F foot[3] = { { "LOUDNESS", lufsStr (t.integrated), "LUFS", fab::text },
                        { "TRUE PEAK", dbStr (t.truePeakDb), "dBTP", hot ? apui::badColour() : fab::text },
                        { "MONO LOSS", layout.nCh == 1 ? juce::String ("n/a") : (t.valid ? fixed (lossDb (t.foldMonoDb), 1) : juce::String ("--")), layout.nCh == 1 ? "" : "dB", layout.nCh == 1 ? fab::dim : fab::text } };
    for (int i = 0; i < 3; ++i)
    {
        const float x = 28.0f + 100.0f * (float) i;
        g.setColour (fab::dim); g.setFont (fab::caps (8.5f));
        fab::fitText (g, foot[i].label, { x, 322.0f, 94.0f, 18.0f }, juce::Justification::centredLeft, 0.7f);
        const auto vf = fab::sans (13.0f, true);
        g.setColour (foot[i].col); g.setFont (vf);
        g.drawText (foot[i].value, juce::Rectangle<float> (x, 340.0f, 60.0f, 22.0f), juce::Justification::centredLeft, false);
        g.setColour (fab::dim); g.setFont (fab::sans (8.5f));
        g.drawText (foot[i].unit, juce::Rectangle<float> (x + juce::GlyphArrangement::getStringWidth (vf, foot[i].value) + 4.0f, 342.0f, 34.0f, 20.0f), juce::Justification::centredLeft, false);
    }
}

void ApothecaryAudioProcessorEditor::paintBalance (juce::Graphics& g)
{
    const auto& A = proc.getAnalysis();
    const TapAnalysis& post = A.post;
    const TapAnalysis& pre = A.pre;
    const Verdict& vd = proc.getVerdict();
    const bool before = post.valid && vd.outcome.hasBand && (vd.outcome.pending || vd.outcome.state != 0);
    const juce::Colour quiet = fab::dim.withAlpha (0.55f);

    g.setColour (apui::accent());
    g.setFont (fab::caps (11.0f));
    fab::fitText (g, "TONE BALANCE", { 470.0f, 54.0f, 140.0f, 22.0f }, juce::Justification::centredLeft, 0.7f);
    {   // legend
        g.setFont (fab::sans (8.5f));
        auto item = [&] (float x, float w, const char* t, int kind)
        {
            const float cy = 65.0f;
            if (kind == 0) { g.setColour (quiet); g.fillRect (x + 1.0f, cy - 4.0f, 12.0f, 8.0f); }
            else if (kind == 1) { const float d[] = { 3.0f, 2.0f }; g.setColour (apui::okColour()); g.drawDashedLine ({ x, cy, x + 16.0f, cy }, d, 2, 1.4f); }
            else if (kind == 2) { g.setColour (fab::text.withAlpha (0.55f)); g.fillRect (x, cy - 0.7f, 15.0f, 1.4f); }
            else { const float d[] = { 2.0f, 3.0f }; g.setColour (apui::lookColour()); g.drawDashedLine ({ x, cy, x + 16.0f, cy }, d, 2, 1.8f); }
            g.setColour (fab::dim);
            fab::fitText (g, t, { x + 21.0f, 57.0f, w, 16.0f }, juce::Justification::centredLeft, 0.75f);
        };
        if (before) item (622.0f, 66.0f, "before the fix", 3);
        item (715.0f, 55.0f, "your mix", 0);
        item (794.0f, 44.0f, "target", 1);
        item (858.0f, 100.0f, "before the plugin", 2);
    }

    const auto plot = plotR;
    constexpr float lo = -18.0f, hi = 12.0f;
    auto tg = [&] (int b) { return post.valid ? post.target[b] : kContextCurve[kCtxMix][b]; };   // the context's curve
    auto yOf = [&] (float db) { return plot.getBottom() - plot.getHeight() * frac01 (db, lo, hi); };
    const float bw = plot.getWidth() / (float) kNumBands;
    auto xOf = [&] (int b) { return plot.getX() + bw * ((float) b + 0.5f); };

    // bands the doctor flags (1 look, 2 problem)
    int flag[kNumBands] = {};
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
            g.fillRoundedRectangle (juce::Rectangle<float> (plot.getX() + bw * (float) b + 1.0f, plot.getY(), bw - 2.0f, plot.getHeight() + 36.0f), 1.0f);
            juce::Path tri;
            const float cx = xOf (b), ty = plot.getY() + 2.0f;
            tri.addTriangle (cx - 5.0f, ty, cx + 5.0f, ty, cx, ty + 6.0f);
            g.setColour (c);
            g.fillPath (tri);
        }

    // grid
    g.setFont (fab::sans (8.0f));
    for (float db : { -12.0f, 0.0f, 12.0f })
    {
        g.setColour (fab::border.withMultipliedAlpha (db == 0.0f ? 1.0f : 0.6f));
        g.fillRect (plot.getX(), yOf (db) - 0.4f, plot.getWidth(), 0.8f);
        g.setColour (fab::dim.withAlpha (0.8f));
        g.drawText ((db > 0 ? "+" : "") + juce::String ((int) db), juce::Rectangle<float> (plot.getX() - 34.0f, yOf (db) - 7.0f, 30.0f, 14.0f), juce::Justification::centredRight, false);
    }

    // target curve
    {
        juce::Path tp;
        for (int b = 0; b < kNumBands; ++b) { if (b == 0) tp.startNewSubPath (xOf (b), yOf (tg (b))); else tp.lineTo (xOf (b), yOf (tg (b))); }
        juce::Path dashed;
        const float d[] = { 5.0f, 3.0f };
        juce::PathStrokeType (1.4f).createDashedStroke (dashed, tp, d, 2);
        g.setColour (apui::okColour());
        g.fillPath (dashed);
    }

    if (post.valid)
    {
        if (pre.valid)
        {
            juce::Path pp;
            for (int b = 0; b < kNumBands; ++b)
            {
                const float y = yOf (tg (b) + pre.bandDevDb[b]);
                if (b == 0) pp.startNewSubPath (xOf (b), y); else pp.lineTo (xOf (b), y);
            }
            g.setColour (fab::text.withAlpha (0.42f));
            g.strokePath (pp, juce::PathStrokeType (1.2f));
        }
        for (int b = 0; b < kNumBands; ++b)
        {
            const float dev = post.bandDevDb[b];
            const float y0 = yOf (tg (b)), y1 = yOf (tg (b) + dev);
            g.setColour (flag[b] >= 2 ? apui::badColour() : (flag[b] == 1 ? apui::lookColour() : quiet));
            g.fillRoundedRectangle (juce::Rectangle<float> (xOf (b) - bw * 0.28f, juce::jmin (y0, y1), bw * 0.56f, juce::jmax (2.0f, std::abs (y1 - y0))), 1.0f);
        }
        if (before)   // the spectrum as it was when the last fix was applied (shown until its result is old)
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
        for (int b = 0; b < kNumBands; ++b)   // over the lines
        {
            const float dev = post.bandDevDb[b];
            const float y0 = yOf (tg (b)), y1 = yOf (tg (b) + dev);
            if (flag[b] == 0 && std::abs (dev) < 3.0f) continue;   // numbers only where they matter
            g.setColour (fab::text);
            g.setFont (fab::sans (9.5f));
            const float ty = dev >= 0.0f ? juce::jmin (y0, y1) - 14.0f : juce::jmax (y0, y1) + 1.0f;
            fab::fitText (g, signedStr (dev, 0), { xOf (b) - bw * 0.5f, juce::jlimit (plot.getY() + 8.0f, plot.getBottom() - 13.0f, ty), bw, 13.0f }, juce::Justification::centred, 0.75f);
        }
    }
    else
    {
        g.setColour (fab::dim);
        g.setFont (hintFont (10.0f));
        fab::fitText (g, "listening: play a few seconds of the mix", plot.withSizeKeepingCentre (plot.getWidth(), 20.0f).translated (0.0f, 24.0f), juce::Justification::centred);
    }

    // band names and edges
    for (int b = 0; b < kNumBands; ++b)
    {
        const juce::Rectangle<float> cell (plot.getX() + bw * (float) b, plot.getBottom() + 4.0f, bw, 16.0f);
        g.setColour (flag[b] > 0 ? fab::text : fab::dim);
        g.setFont (fab::caps (7.5f));
        fab::fitText (g, juce::String (kBandNames[b]).toUpperCase(), cell.reduced (2.0f, 0.0f), juce::Justification::centred, 0.6f);
        const float c = bandCentreHz (b);
        g.setColour (fab::dim.withAlpha (0.75f));
        g.setFont (fab::sans (7.5f));
        fab::fitText (g, c >= 1000.0f ? juce::String::formatted (c >= 10000.0f ? "%.0fk" : "%.1fk", (double) c / 1000.0) : juce::String ((int) std::round (c)),
                      cell.translated (0.0f, 16.0f).withHeight (14.0f), juce::Justification::centred, 0.75f);
    }
}

//==============================================================================
// Shared pieces of the section pages
namespace
{
    void heading (juce::Graphics& g, const juce::String& t, float x, float y, float w, float pt = 11.5f)
    {
        g.setColour (fab::text);
        g.setFont (fab::caps (pt));
        fab::fitText (g, t, { x, y, w, 22.0f }, juce::Justification::centredLeft, 0.7f);
    }
    void hint (juce::Graphics& g, const juce::String& t, juce::Rectangle<float> r, float pt = 11.0f, juce::Justification j = juce::Justification::topLeft, int lines = 4)
    {
        g.setColour (fab::dim);
        g.setFont (hintFont (pt));
        g.drawFittedText (t, r.toNearestInt(), j, lines, 0.8f);
    }
    void rule (juce::Graphics& g, float x, float y = 484.0f, float h = 244.0f) { g.setColour (fab::border); g.fillRect (x, y, 1.0f, h); }
    void meterBar (juce::Graphics& g, juce::Rectangle<float> b, float f, juce::Colour c)
    {
        g.setColour (fab::track);
        g.fillRoundedRectangle (b, 1.0f);
        g.setColour (c);
        if (f > 0.0f) g.fillRoundedRectangle (b.withWidth (juce::jmax (2.0f, b.getWidth() * juce::jmin (1.0f, f))), 1.0f);
    }
    // name on the left, value on the right
    void reading (juce::Graphics& g, const juce::String& label, const juce::String& value, juce::Rectangle<float> r, float labelW, float labelPt, float valuePt, juce::Colour c)
    {
        g.setColour (fab::dim);
        g.setFont (fab::caps (labelPt));
        fab::fitText (g, label, r.withWidth (labelW), juce::Justification::centredLeft, 0.7f);
        g.setColour (c);
        g.setFont (fab::sans (valuePt, true));
        fab::fitText (g, value, r.withTrimmedLeft (labelW + 4.0f), juce::Justification::centredRight, 0.7f);
    }
}

void ApothecaryAudioProcessorEditor::paintCharacter (juce::Graphics& g)
{
    const char* hints[4] = { "more low-end body", "more openness on top", "wider and deeper, no reverb", "sharper attack" };
    for (int i = 0; i < 4; ++i)
        hint (g, i == 2 && layout.nCh == 1 ? juce::String ("needs stereo or more") : juce::String (hints[i]), { 32.0f + 196.0f * (float) i, 648.0f, 196.0f, 20.0f }, 11.5f, juce::Justification::centred, 1);
    rule (g, 834.0f, 486.0f, 200.0f);
    const auto& d = proc.getAnalysis().dyn;
    const char* names[2] = { "LEVEL MATCH", "PUNCH NOW" };
    const char* what[2] = { "added to stay level", "what Punch adds now" };
    const float v[2] = { d.macroCompDb, d.punchDb };
    for (int i = 0; i < 2; ++i)
    {
        const float y = 494.0f + 90.0f * (float) i;
        g.setColour (fab::dim); g.setFont (fab::caps (9.0f));
        fab::fitText (g, names[i], { 846.0f, y, 130.0f, 18.0f }, juce::Justification::centredLeft, 0.7f);
        g.setColour (fab::text); g.setFont (fab::sans (14.0f, true));
        fab::fitText (g, signedStr (v[i]) + " dB", { 846.0f, y + 18.0f, 130.0f, 26.0f }, juce::Justification::centredLeft, 0.7f);
        hint (g, what[i], { 846.0f, y + 44.0f, 134.0f, 18.0f }, 10.0f, juce::Justification::centredLeft, 1);
    }
}

void ApothecaryAudioProcessorEditor::paintTone (juce::Graphics& g)
{
    if (layout.nCh <= 2)
        hint (g, "Centre, LFE, Sides and Rears get their own tone here on a 5.1 or 7.1 track.", { 30.0f, 532.0f, 168.0f, 90.0f }, 10.0f);
    heading (g, groupName (toneGroup).toUpperCase(), 216.0f, 475.0f, 108.0f, 11.0f);

    const juce::Rectangle<float> curve (216.0f, 506.0f, 520.0f, 92.0f);
    g.setColour (fab::displayBot);
    grimoire::fillBox (g, curve, 4.0f);
    if (grimoire::lightOn()) { g.setColour (fab::border); grimoire::drawBox (g, curve.reduced (0.5f), 4.0f, 1.0f); }
    apDrawEqCurve (g, curve.reduced (2.0f, 2.0f), proc, toneGroup, 15.0f, true);

    const std::pair<const char*, int> bands[4] = { { "LOW SHELF", gfLowDb }, { "LOW-MID BELL", gfB1Db }, { "HIGH-MID BELL", gfB2Db }, { "HIGH SHELF", gfHighDb } };
    bool marked = false;
    for (int i = 0; i < 4; ++i)
    {
        const int p = gp (toneGroup, bands[i].second);
        const float x = 216.0f + 135.0f * (float) i;
        const bool live = std::abs (proc.value (p)) > 0.04f, mark = live && proc.setByDoctor (p);
        g.setColour (live ? fab::text : fab::dim);
        g.setFont (fab::caps (10.0f));
        fab::fitText (g, bands[i].first, { x, 608.0f, 104.0f, 20.0f }, juce::Justification::centredLeft, 0.7f);
        if (mark) { g.setColour (apui::okColour()); g.fillEllipse (x + 107.0f, 615.0f, 7.0f, 7.0f); marked = true; }
    }
    for (int p : { gp (toneGroup, gfTrim), (int) pRumbleHp })
        if (proc.setByDoctor (p) && std::abs (proc.value (p)) > 0.04f)
        {
            const auto b = byParam[p]->getBounds().toFloat();
            g.setColour (apui::okColour()); g.fillEllipse (b.getX() - 9.0f, b.getY() + 5.0f, 7.0f, 7.0f); marked = true;
        }
    if (marked)
    {
        g.setColour (apui::okColour()); g.fillEllipse (549.0f, 485.5f, 7.0f, 7.0f);
        hint (g, "set by the doctor", { 561.0f, 479.0f, 175.0f, 20.0f }, 10.5f, juce::Justification::centredLeft, 1);
    }

    rule (g, 752.0f, 480.0f, 248.0f);
    heading (g, layout.groupPresent[gLfe] ? "ALL SPEAKERS BUT THE LFE" : "WHOLE MIX", 768.0f, 475.0f, 206.0f, 10.5f);
    hint (g, "cuts what is below this", { 770.0f, 528.0f, 200.0f, 18.0f }, 10.5f, juce::Justification::centredLeft, 1);
    hint (g, "left is darker, right is brighter", { 770.0f, 586.0f, 200.0f, 18.0f }, 10.5f, juce::Justification::centredLeft, 1);
}

void ApothecaryAudioProcessorEditor::paintGlue (juce::Graphics& g)
{
    const auto& d = proc.getAnalysis().dyn;
    float gr = 0.0f;
    for (int k = 0; k < kNumGroups; ++k) if (layout.groupPresent[k]) gr = juce::jmin (gr, d.glueGrDb[k]);
    reading (g, "REDUCTION NOW", fixed (gr, 1) + " dB", { 264.0f, 634.0f, 208.0f, 20.0f }, 130.0f, 9.5f, 11.0f, fab::text);
    meterBar (g, { 266.0f, 658.0f, 206.0f, 7.0f }, frac01 (-gr, 0.0f, 12.0f), apui::accent());

    rule (g, 496.0f);
    heading (g, "PER SPEAKER GROUP", kGlueX, 475.0f, 200.0f, 10.5f);
    g.setColour (fab::dim); g.setFont (fab::caps (8.5f));
    const std::pair<const char*, float> cols[3] = { { "PUSHES THE GLUE", 82.0f }, { "TAKES THE GLUE", 232.0f }, { "REDUCTION", 380.0f } };
    for (auto& c : cols) fab::fitText (g, c.first, { kGlueX + c.second, 498.0f, 132.0f, 18.0f }, juce::Justification::centredLeft, 0.7f);
    int row = 0;
    for (int k = 0; k < kNumGroups; ++k)
    {
        if (! layout.groupPresent[k]) continue;
        const float y = kGroupRowY + kGroupPitch * (float) row++;
        g.setColour (fab::text); g.setFont (fab::caps (10.5f));
        fab::fitText (g, groupName (k).toUpperCase(), { kGlueX, y, 76.0f, 26.0f }, juce::Justification::centredLeft, 0.7f);
        g.setFont (fab::sans (10.0f, true));
        fab::fitText (g, fixed (d.glueGrDb[k], 1) + " dB", { kGlueX + 380.0f, y, 78.0f, 16.0f }, juce::Justification::centredRight, 0.7f);
        meterBar (g, { kGlueX + 380.0f, y + 20.0f, 78.0f, 6.0f }, frac01 (-d.glueGrDb[k], 0.0f, 12.0f), apui::accent());
    }
    if (row <= 2)
        hint (g, "Pushes: how strongly this group sets off the compressor. Takes: how much of the reduction it gets; at 0 it is left alone. "
                 "Centre, LFE, Sides and Rears get their own rows on a 5.1 or 7.1 track.", { kGlueX, kGroupRowY + 60.0f, 450.0f, 80.0f }, 11.0f);
}

void ApothecaryAudioProcessorEditor::paintSpace (juce::Graphics& g)
{
    const bool sur = layout.groupPresent[gCentre];
    heading (g, "WIDTH", 30.0f, 478.0f, 200.0f);
    heading (g, "DIALOGUE", 354.0f, 478.0f, 200.0f);
    heading (g, "LFE AND BASS", 678.0f, 478.0f, 200.0f);
    if (! sur)
        for (float x : { 354.0f, 678.0f }) hint (g, "needs 5.1 or 7.1", { x + 130.0f, 479.0f, 160.0f, 20.0f }, 10.0f, juce::Justification::centredRight, 1);
    hint (g, "When the centre speaks, this gently dips 1 to 4 kHz in the other speakers so the words come through.", { 354.0f, 592.0f, 284.0f, 74.0f }, 11.0f);
    if (sur && proc.value (pDlgLift) > 0.05f)
        reading (g, "DIPPING NOW", fixed (proc.getAnalysis().dyn.duckDb, 1) + " dB", { 354.0f, 672.0f, 286.0f, 20.0f }, 130.0f, 9.5f, 10.5f, fab::text);
    rule (g, 337.0f);
    rule (g, 661.0f);
}

void ApothecaryAudioProcessorEditor::paintLoudness (juce::Graphics& g)
{
    const auto& s = proc.getAnalysis().spec;
    const bool on = proc.value (pSpecOn) > 0.5f;
    heading (g, "LOUDNESS TARGET", 30.0f, 478.0f, 200.0f);

    // the report
    rule (g, 337.0f);
    constexpr float x = 354.0f, w = 290.0f;
    const juce::String big = lufsStr (s.outLoudness);
    const auto bf = fab::sans (28.0f, true);
    g.setColour (on ? fab::text : fab::dim); g.setFont (bf);
    g.drawText (big, juce::Rectangle<float> (x, 472.0f, 130.0f, 42.0f), juce::Justification::centredLeft, false);
    g.setColour (fab::dim); g.setFont (fab::sans (11.0f));
    g.drawText ("LUFS", juce::Rectangle<float> (x + juce::GlyphArrangement::getStringWidth (bf, big) + 6.0f, 484.0f, 60.0f, 24.0f), juce::Justification::centredLeft, false);
    static const char* states[] = { "OFF", "LISTENING", "RIDING", "HOLDING" };
    g.setFont (fab::caps (11.0f));
    fab::fitText (g, states[juce::jlimit (0, 3, s.state)], { x + w - 110.0f, 482.0f, 110.0f, 24.0f }, juce::Justification::centredRight, 0.7f);

    juce::String line; juce::Colour lc = fab::dim;
    if (! on)                           line = "TURN IT ON TO LAND THE TARGET";
    else if (s.headroomNeededDb >= 0.5f) { line = "NEEDS " + fixed (s.headroomNeededDb, 1) + " dB MORE HEADROOM"; lc = s.headroomNeededDb >= 2.0f ? apui::badColour() : apui::lookColour(); }
    else if (s.state == kSpecHolding)   line = "THE RIDE IS HELD";
    else if (s.riderAtLimit)            { line = "THE RIDE IS AT ITS RANGE"; lc = apui::lookColour(); }
    else if (s.onTarget)                { line = "ON TARGET"; lc = apui::okColour(); }
    else                                line = s.state == kSpecListening ? "LISTENING..." : "STEERING TO THE TARGET";
    g.setColour (lc); g.setFont (fab::caps (12.0f));
    fab::fitText (g, line, { x, 514.0f, w, 24.0f }, juce::Justification::centredLeft, 0.7f);

    // where the loudness is against the target and its tolerance
    {
        auto xo = [&] (float v) { return x + w * frac01 (v, -36.0f, -6.0f); };
        const float target = on ? s.target : proc.value (pTarget), tol = s.tolerance;
        g.setColour (fab::track); g.fillRoundedRectangle (x, 546.0f, w, 12.0f, 1.0f);
        const float a = on ? 1.0f : 0.45f;
        g.setColour (apui::okColour().withAlpha (0.35f * a)); g.fillRect (xo (target - tol), 542.0f, juce::jmax (2.0f, xo (target + tol) - xo (target - tol)), 20.0f);
        if (s.outLoudness > -70.0f) { g.setColour ((on ? apui::accent() : fab::dim).withAlpha (on ? 1.0f : 0.6f)); g.fillRoundedRectangle (x, 548.5f, juce::jmax (2.0f, xo (s.outLoudness) - x), 7.0f, 1.0f); }
        g.setColour (apui::okColour().withAlpha (a)); g.fillRect (xo (target) - 0.75f, 540.0f, 1.5f, 24.0f);
        g.setColour (fab::dim); g.setFont (fab::sans (9.0f));
        for (int v : { -36, -26, -16, -6 })
            g.drawText (juce::String (v), juce::Rectangle<float> (juce::jlimit (x, x + w - 24.0f, xo ((float) v) - 12.0f), 562.0f, 24.0f, 16.0f),
                        v == -36 ? juce::Justification::centredLeft : (v == -6 ? juce::Justification::centredRight : juce::Justification::centred), false);
    }
    const juce::Colour vc = on ? fab::text : fab::dim;
    const std::pair<const char*, juce::String> rows[5] = {
        { "RIDE NOW (CORRECTION)", signedStr (s.riderGainDb) + " dB (" + signedStr (s.correctionDb) + ")" },
        { "LIMITER NOW / AVERAGE", fixed (s.limiterGrDb, 1) + " / " + fixed (s.avgLimiterGrDb, 1) + " dB" },
        { layout.groupPresent[gLfe] ? "LFE LIMITER / TP MAX" : "TP MAX", (layout.groupPresent[gLfe] ? fixed (s.lfeLimiterGrDb, 1) + " dB / " : juce::String()) + dbStr (s.outMaxTpDb) + " dBTP" },
        { "INTEGRATED / TARGET", lufsStr (s.outIntegrated) + " / " + fixed (on ? s.target : proc.value (pTarget), 1) + " +/-" + fixed (s.tolerance, 1) },
        { s.maxLra > 0.0f ? "LRA / LIMIT" : "LRA", fixed (s.outLra, 1) + (s.maxLra > 0.0f ? " / " + fixed (s.maxLra, 0) : juce::String()) + " LU" } };
    for (int i = 0; i < 5; ++i)
        reading (g, rows[i].first, rows[i].second, { x, 582.0f + 29.0f * (float) i, w, 24.0f }, 156.0f, 9.5f, 10.5f, i == 1 || i == 2 ? fab::text : vc);

    rule (g, 661.0f);
    heading (g, "BUS LIMITER", 678.0f, 478.0f, 200.0f);
    hint (g, "Catches peaks with no target set. With both switched on, the lower ceiling wins.", { 678.0f, 550.0f, 284.0f, 56.0f }, 11.0f);
    hint (g, "The output level is always in reach, under the doctor.", { 678.0f, 616.0f, 284.0f, 56.0f }, 11.0f);
}

void ApothecaryAudioProcessorEditor::paintMeters (juce::Graphics& g)
{
    const TapAnalysis& t = proc.getAnalysis().post;
    const bool mono = layout.nCh == 1, sur = layout.groupPresent[gCentre];
    const juce::String na = "n/a", wait = "--";
    const bool hot = t.truePeakDb > -119.0f && t.truePeakDb > peakLimitDb() - 0.05f;
    struct R { const char* label; const char* what; juce::String value; bool live; juce::Colour col; };
    auto lu = [&] (float v) { const auto s = lufsStr (v); return s == "--" ? s : s + " LUFS"; };
    auto tp = [&] (float v) { return dbStr (v) + " dBTP"; };
    const juce::Colour c0 = fab::text;
    const std::vector<R> cols[4] = {
        { { "MOMENTARY", "now", lu (t.momentary), true, c0 }, { "SHORT-TERM", "last 3 s", lu (t.shortTerm), true, c0 },
          { "INTEGRATED", "since reset", lu (t.integrated), true, c0 }, { "LRA", "soft to loud", t.valid ? fixed (t.lra, 1) + " LU" : wait, true, c0 } },
        { { "TRUE PEAK", "now", tp (t.truePeakDb), true, hot ? apui::badColour() : c0 }, { "TP MAX", "since reset", tp (t.maxTruePeakDb), true, c0 },
          { "CREST", "peak to average", t.valid ? fixed (t.crestDb, 1) + " dB" : wait, true, c0 } },
        { { "WIDTH", sur ? "front pair" : "left and right", mono ? na : (t.valid ? juce::String (juce::roundToInt (t.frontWidthPct)) + " %" : wait), ! mono, c0 },
          { "MONO LOSS", "folded to mono", mono ? na : (t.valid ? fixed (lossDb (t.foldMonoDb), 1) + " dB" : wait), ! mono, c0 },
          sur ? R { "STEREO LOSS", "folded to stereo", t.valid ? fixed (lossDb (t.foldStereoDb), 1) + " dB" : wait, true, c0 }
              : R { "BASS CORR", "left / right lows", mono ? na : (t.valid ? signedStr (t.frontLowCorr, 2) : wait), ! mono, c0 } },
        { { "LFE", "against mains lows", sur ? (t.valid ? signedStr (t.lfeVsMainsDb) + " dB" : wait) : na, sur, c0 },
          { "DIALOGUE", "against the rest", sur ? (t.dialogueActive ? signedStr (t.dialogueDb) + " dB" : juce::String ("no speech")) : na, sur, c0 } } };
    const char* names[4] = { "LOUDNESS", "PEAKS", "IMAGE", "SURROUND" };
    for (int i = 0; i < 4; ++i)
    {
        const float x = 30.0f + 241.0f * (float) i;
        heading (g, names[i], x, 478.0f, 200.0f);
        if (i > 0) rule (g, x - 13.0f, 484.0f, 168.0f);
        for (int k = 0; k < (int) cols[i].size(); ++k)
        {
            const R& r = cols[i][(size_t) k];
            const float y = 502.0f + 37.0f * (float) k, a = r.live ? 1.0f : grimoire::dimmed (0.5f);
            g.setColour (fab::dim.withAlpha (a)); g.setFont (fab::caps (9.5f));
            fab::fitText (g, r.label, { x, y, 112.0f, 20.0f }, juce::Justification::centredLeft, 0.7f);
            g.setColour (fab::dim.withAlpha (0.85f * a)); g.setFont (hintFont (9.5f));
            fab::fitText (g, r.what, { x, y + 17.0f, 120.0f, 16.0f }, juce::Justification::centredLeft, 0.7f);
            g.setColour (r.live ? r.col : fab::dim.withAlpha (a)); g.setFont (fab::sans (11.5f, true));
            fab::fitText (g, r.value, { x + 104.0f, y + 2.0f, 108.0f, 26.0f }, juce::Justification::centredRight, 0.7f);
        }
    }

    {   // correlation: below 0 the two sides work against each other
        constexpr float x = 512.0f;
        const float c = mono ? 1.0f : juce::jlimit (-1.0f, 1.0f, t.frontCorr);
        reading (g, "CORRELATION", t.valid ? signedStr (c, 2) : wait, { x, 615.0f, 212.0f, 18.0f }, 110.0f, 9.5f, 10.5f, fab::text);
        const juce::Rectangle<float> bar (x, 638.0f, 212.0f, 8.0f);
        g.setColour (fab::track); g.fillRoundedRectangle (bar, 1.0f);
        g.setColour (fab::border); g.fillRect (bar.getCentreX() - 0.5f, bar.getY() - 2.0f, 1.0f, bar.getHeight() + 4.0f);
        if (t.valid)
        {
            const float xc = bar.getX() + bar.getWidth() * (c + 1.0f) * 0.5f;
            g.setColour (c < 0.0f ? apui::badColour() : (c < 0.2f ? apui::lookColour() : apui::okColour()));
            g.fillRoundedRectangle (juce::Rectangle<float> (juce::jmin (xc, bar.getCentreX()), bar.getY(), std::abs (xc - bar.getCentreX()) + 1.0f, bar.getHeight()), 1.0f);
            g.fillEllipse (xc - 4.0f, bar.getCentreY() - 4.0f, 8.0f, 8.0f);
        }
    }

    // channel levels
    const int n = layout.nCh;
    const float slot = 940.0f / (float) juce::jmax (n, 2);
    for (int c = 0; c < n; ++c)
    {
        const float x = 30.0f + slot * (float) c;
        meterBar (g, { x, 676.0f, slot - 8.0f, 10.0f }, frac01 (t.channelRmsDb[c], -60.0f, 0.0f), fab::dim);
        g.setColour (fab::dim); g.setFont (fab::sans (10.0f));
        fab::fitText (g, juce::String (channelName (n, c)) + "  " + dbStr (t.channelRmsDb[c], 0), { x, 692.0f, slot - 8.0f, 18.0f }, juce::Justification::centred, 0.7f);
    }
}
